"""Validate and normalize measured Cobertura paths without changing line-hit evidence."""

from __future__ import annotations

import hashlib
import json
import os
import re
import stat
import subprocess
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path, PurePosixPath

MAX_REPORT_BYTES = 32 * 1024 * 1024


# Purpose: Read the collector's bounded UTF-8 XML without accepting entity declarations or alternate encodings.
# Inputs: Owned report path. Outputs: Parsed tree; oversized, encoded or entity-bearing documents fail closed.
def read_report(source: Path) -> ET.Element:
    with source.open("rb") as stream:
        return parse_report(stream.read(MAX_REPORT_BYTES + 1))


def parse_report(raw: bytes) -> ET.Element:
    """Read bounded XML from either a local collector or its retained artifact."""
    if len(raw) > MAX_REPORT_BYTES:
        raise ValueError("Coverage XML exceeds the report contract")
    text = raw.decode("utf-8-sig")
    if "\x00" in text or "<!ENTITY" in text.upper():
        raise ValueError("Coverage XML must be UTF-8 without entity declarations")
    return ET.fromstring(text)


# Purpose: Locate a reported source using Cobertura's sources roots and reject foreign or ambiguous files.
# Inputs: Class filename, declared roots and checkout. Outputs: Existing first-party repository-relative source path.
def source_path(filename: str, sources: list[str], root: Path) -> str:
    root = root.resolve(strict=True)
    name = Path(filename.replace("\\", "/"))
    # OpenCppCoverage exports a bare drive (for example D:) as a source root.
    # Cobertura joins that root to its relative filenames; Windows Path("D:")
    # instead means the drive's current directory. Make the document root explicit.
    roots = [base + "/" if re.fullmatch(r"[A-Za-z]:", base) else base for base in sources]
    candidates = [name] if name.is_absolute() else [Path(base.replace("\\", "/")) / name for base in roots]
    resolved = set()
    for candidate in candidates:
        if not candidate.is_absolute():
            candidate = root / candidate
        candidate = candidate.resolve()
        if candidate.is_relative_to(root / "src") and candidate.is_file():
            resolved.add(candidate.relative_to(root).as_posix())
    if len(resolved) != 1:
        raise ValueError("Coverage source is foreign, missing or ambiguous")
    return resolved.pop()


# Purpose: Normalize portable report paths while preserving every measured class, line and hit.
# Inputs: Collector XML, output path and checkout. Outputs: Cobertura and independently counted unique line coverage.
def normalize_report(source: Path, destination: Path, root: Path) -> dict:
    report = read_report(source)
    if report.tag != "coverage":
        raise ValueError("Expected a Cobertura coverage report")
    sources = [item.text for item in report.findall("./sources/source") if item.text] or [str(root)]
    measured: dict[tuple[str, int], bool] = {}
    source_lines: dict[str, int] = {}
    classes = report.findall("./packages/package/classes/class")
    if not classes:
        raise ValueError("Coverage contains no measured native classes")
    for item in classes:
        relative = source_path(item.attrib.get("filename", ""), sources, root)
        if relative not in source_lines:
            with (root / relative).open("rb") as stream:
                source_lines[relative] = sum(1 for _ in stream)
        item.set("filename", relative)
        lines = item.findall("./lines/line")
        if not lines:
            raise ValueError("Coverage class contains no executable line evidence")
        for line in lines:
            number, hits = line.attrib.get("number", ""), line.attrib.get("hits", "")
            if not re.fullmatch(r"[1-9][0-9]*", number) or not re.fullmatch(r"[0-9]+", hits):
                raise ValueError("Coverage line numbers and hits must be nonnegative integers")
            if int(number) > source_lines[relative]:
                raise ValueError("Coverage line exceeds its current source file")
            identity = (relative, int(number))
            measured[identity] = measured.get(identity, False) or int(hits) > 0
    covered = sum(measured.values())
    if not covered:
        raise ValueError("Coverage recorded no executed source lines")
    roots = report.find("sources")
    if roots is None:
        roots = ET.SubElement(report, "sources")
    roots.clear()
    ET.SubElement(roots, "source").text = "."
    ET.ElementTree(report).write(destination, encoding="utf-8", xml_declaration=True)
    uncovered: dict[str, list[int]] = {}
    for (path, line), hit in sorted(measured.items()):
        if not hit:
            uncovered.setdefault(path, []).append(line)
    return {
        "files": sorted({path for path, _ in measured}),
        "lines_valid": len(measured),
        "lines_covered": covered,
        "uncovered_lines": uncovered,
    }


# The legacy collector remains unchanged. This second traversal independently
# joins its raw and normalized class-level evidence to the current source
# roster. It does not derive unique source lines from a native XML aggregate.
MAX_VERIFY_ROWS = 1000000
MAX_VERIFY_SOURCE_BYTES = 8 * 1024 * 1024
MAX_VERIFY_SOURCE_TOTAL = 128 * 1024 * 1024
NATIVE_SOURCE_SUFFIXES = {".c", ".cpp", ".h", ".hpp"}


def _verify_name(name: str) -> str:
    if (
        not isinstance(name, str)
        or not name
        or not name.isascii()
        or any(ord(char) < 33 or ord(char) > 126 for char in name)
        or "\\" in name
        or ":" in name
    ):
        raise ValueError("Invalid native coverage source name")
    path = PurePosixPath(name)
    if path.is_absolute() or path.as_posix() != name or any(part in (".", "..", ".git") for part in path.parts):
        raise ValueError("Noncanonical native coverage source name")
    return name


def native_src_tree(raw: bytes) -> dict[str, str]:
    """Decode the exact current Git src tree without executing any source."""
    if not raw or len(raw) > MAX_REPORT_BYTES or not raw.endswith(b"\x00"):
        raise ValueError("Invalid native source tree extent")
    paths = {}
    for entry in raw[:-1].split(b"\x00"):
        match = re.fullmatch(rb"(100644|100755) blob ([0-9a-f]{40})\t([^\x00]+)", entry)
        if not match:
            raise ValueError("Invalid native source tree record")
        name = _verify_name(match[3].decode("ascii"))
        if not name.startswith("src/") or name in paths:
            raise ValueError("Unexpected or duplicate native source tree role")
        paths[name] = match[2].decode("ascii")
    if len(paths) > 20000:
        raise ValueError("Native source tree count exceeds bound")
    return paths


def _windows_drive_anchor(anchor: str) -> str:
    # Reject UNC, device and extended namespaces lexically, without opening
    # or probing any external location. The trusted hosted checkout is a drive.
    if re.fullmatch(r"[A-Za-z]:\\", anchor) is None:
        raise ValueError("Unsupported Windows native coverage drive anchor")
    return anchor


def _windows_verified_read(root: Path, path: Path, limit: int) -> tuple[bytes, str]:
    """Use full Win32 held file identity, not cross-API Python stat equivalence.

    This is trusted CI on a local NTFS or ReFS volume. The independently opened
    same-name handle must agree before and after the bounded read. Ancestor
    reparse checks are repeated but are not an atomic namespace snapshot.
    Caller independently verifies the resulting exact raw Git/source identity.
    """
    import ctypes
    from ctypes import wintypes

    if os.name != "nt" or not 0 <= limit <= MAX_REPORT_BYTES:
        raise ValueError("Invalid Windows native coverage extent")
    drive = _windows_drive_anchor(root.anchor)
    relative = path.relative_to(root)
    if not relative.parts or any(part in ("", ".", "..") or ":" in part for part in relative.parts):
        raise ValueError("Invalid Windows native coverage path")

    class FileIdInfo(ctypes.Structure):
        _fields_ = [("volume", ctypes.c_uint64), ("file_id", ctypes.c_ubyte * 16)]

    class StandardInfo(ctypes.Structure):
        _fields_ = [
            ("allocation", ctypes.c_int64),
            ("extent", ctypes.c_int64),
            ("links", ctypes.c_uint32),
            ("delete_pending", ctypes.c_ubyte),
            ("directory", ctypes.c_ubyte),
        ]

    class BasicInfo(ctypes.Structure):
        _fields_ = [
            ("creation", ctypes.c_int64),
            ("access", ctypes.c_int64),
            ("write", ctypes.c_int64),
            ("change", ctypes.c_int64),
            ("attributes", ctypes.c_uint32),
        ]

    class AttributeTagInfo(ctypes.Structure):
        _fields_ = [("attributes", ctypes.c_uint32), ("tag", ctypes.c_uint32)]

    if [ctypes.sizeof(t) for t in (FileIdInfo, StandardInfo, BasicInfo, AttributeTagInfo)] != [24, 24, 40, 8]:
        raise ValueError("Unsupported Windows native coverage identity ABI")
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.CreateFileW.argtypes = [
        wintypes.LPCWSTR,
        wintypes.DWORD,
        wintypes.DWORD,
        wintypes.LPVOID,
        wintypes.DWORD,
        wintypes.DWORD,
        wintypes.HANDLE,
    ]
    kernel.CreateFileW.restype = wintypes.HANDLE
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.CloseHandle.restype = wintypes.BOOL
    kernel.GetFileType.argtypes = [wintypes.HANDLE]
    kernel.GetFileType.restype = wintypes.DWORD
    kernel.GetDriveTypeW.argtypes = [wintypes.LPCWSTR]
    kernel.GetDriveTypeW.restype = wintypes.UINT
    kernel.GetFileInformationByHandleEx.argtypes = [
        wintypes.HANDLE,
        ctypes.c_int,
        wintypes.LPVOID,
        wintypes.DWORD,
    ]
    kernel.GetFileInformationByHandleEx.restype = wintypes.BOOL
    kernel.GetVolumeInformationByHandleW.argtypes = [
        wintypes.HANDLE,
        wintypes.LPWSTR,
        wintypes.DWORD,
        ctypes.POINTER(wintypes.DWORD),
        ctypes.POINTER(wintypes.DWORD),
        ctypes.POINTER(wintypes.DWORD),
        wintypes.LPWSTR,
        wintypes.DWORD,
    ]
    kernel.GetVolumeInformationByHandleW.restype = wintypes.BOOL
    kernel.ReadFile.argtypes = [
        wintypes.HANDLE,
        wintypes.LPVOID,
        wintypes.DWORD,
        ctypes.POINTER(wintypes.DWORD),
        wintypes.LPVOID,
    ]
    kernel.ReadFile.restype = wintypes.BOOL

    def checked(ok, reason):
        if not ok:
            # Native error number only. Never expose a foreign path or handle value.
            raise ValueError(f"Windows native coverage {reason} error {ctypes.get_last_error()}")

    def fixed_drive():
        if kernel.GetDriveTypeW(drive) != 3:  # DRIVE_FIXED; no network/removable/unknown fallback.
            raise ValueError("Windows native coverage drive type refused")

    def opening():
        fixed_drive()
        current = root
        for index, part in enumerate(relative.parts):
            current /= part
            state = current.lstat()
            if stat.S_ISLNK(state.st_mode) or getattr(state, "st_file_attributes", 0) & 0x400:
                raise ValueError("Redirected native coverage verification path")
            if index != len(relative.parts) - 1 and not stat.S_ISDIR(state.st_mode):
                raise ValueError("Invalid Windows native coverage ancestor")
        # GENERIC_READ, FILE_SHARE_READ only, OPEN_EXISTING,
        # FILE_FLAG_OPEN_REPARSE_POINT. No new write/delete sharing while held.
        handle = kernel.CreateFileW(str(path), 0x80000000, 1, None, 3, 0x00200000, None)
        checked(handle not in (None, ctypes.c_void_p(-1).value), "open")
        return handle

    def close(handle):
        checked(kernel.CloseHandle(handle), "close")

    def info(handle, kind, layout):
        data = layout()
        checked(kernel.GetFileInformationByHandleEx(handle, kind, ctypes.byref(data), ctypes.sizeof(data)), "identity")
        return data

    def identity(handle):
        fixed_drive()
        if kernel.GetFileType(handle) != 1:  # FILE_TYPE_DISK
            raise ValueError("Windows native coverage non-disk input")
        file_id = info(handle, 18, FileIdInfo)  # FileIdInfo, full 128-bit identifier plus 64-bit volume
        standard = info(handle, 1, StandardInfo)  # FileStandardInfo
        basic = info(handle, 0, BasicInfo)  # FileBasicInfo
        attributes = info(handle, 9, AttributeTagInfo)  # FileAttributeTagInfo
        volume_name = ctypes.create_unicode_buffer(32)
        checked(
            kernel.GetVolumeInformationByHandleW(handle, None, 0, None, None, None, volume_name, len(volume_name)),
            "filesystem",
        )
        filesystem = volume_name.value.casefold()
        identifier = bytes(file_id.file_id)
        if (
            filesystem not in ("ntfs", "refs")
            or not any(identifier)
            or not file_id.volume
            or standard.delete_pending
            or standard.directory
            or standard.links != 1
            or not 0 <= standard.extent <= limit
            or standard.allocation < 0
            or basic.attributes != attributes.attributes
            or attributes.attributes & (0x10 | 0x40 | 0x400)
            or attributes.tag != 0
        ):
            raise ValueError("Windows native coverage identity or extent refused")
        # LastAccessTime is deliberately excluded: reading may update it. Full
        # creation, change and write FILETIME, allocation/EOF extent, links,
        # attributes, tag and file-ID/volume are compared between native handles.
        return (
            filesystem,
            file_id.volume,
            identifier,
            standard.extent,
            standard.allocation,
            standard.links,
            basic.creation,
            basic.write,
            basic.change,
            basic.attributes,
            attributes.tag,
        )

    def name_join(expected):
        other = opening()
        try:
            if identity(other) != expected:
                raise ValueError("Windows native coverage name identity changed")
        finally:
            close(other)

    def read_exact(handle, count):
        buffer = ctypes.create_string_buffer(1024 * 1024)
        result = bytearray()
        while len(result) < count:
            wanted = min(len(buffer), count - len(result))
            got = wintypes.DWORD()
            checked(kernel.ReadFile(handle, buffer, wanted, ctypes.byref(got), None), "read")
            if not 0 < got.value <= wanted:
                raise ValueError("Windows native coverage short read")
            result.extend(buffer.raw[: got.value])
        got = wintypes.DWORD()
        checked(kernel.ReadFile(handle, buffer, 1, ctypes.byref(got), None), "eof")
        if got.value:
            raise ValueError("Windows native coverage trailing extent")
        return bytes(result)

    handle = opening()
    try:
        before = identity(handle)
        name_join(before)
        data = read_exact(handle, before[3])
        if len(data) != before[3] or identity(handle) != before:
            raise ValueError("Windows native coverage held identity changed")
        name_join(before)
    finally:
        close(handle)
    return data, before[0]


def _verified_read(root: Path, path: Path, limit: int) -> bytes:
    """Bound held regular reads and reject redirected names and reparse points."""
    if os.name == "nt":
        _windows_drive_anchor(root.anchor)
    root = root.resolve(strict=True)
    if os.name == "nt":
        return _windows_verified_read(root, path, limit)[0]
    relative = path.relative_to(root)
    current = root
    for part in relative.parts:
        current /= part
        state = current.lstat()
        if stat.S_ISLNK(state.st_mode) or getattr(state, "st_file_attributes", 0) & 0x400:
            raise ValueError("Redirected native coverage verification path")
    before = path.lstat()

    def identity(state):
        return (
            state.st_dev,
            state.st_ino,
            state.st_mode,
            state.st_nlink,
            state.st_size,
            state.st_mtime_ns,
            state.st_ctime_ns,
        )

    if not stat.S_ISREG(before.st_mode) or before.st_nlink != 1 or before.st_size > limit:
        raise ValueError("Native coverage verification input extent")
    with path.open("rb") as stream:
        if identity(os.fstat(stream.fileno())) != identity(before):
            raise ValueError("Native coverage verification input replaced")
        data = stream.read(before.st_size)
        if (
            len(data) != before.st_size
            or stream.read(1)
            or identity(os.fstat(stream.fileno())) != identity(before)
            or identity(path.lstat()) != identity(before)
        ):
            raise ValueError("Native coverage verification input changed")
    return data


def _raw_member_path(filename: str, roots: list[str], root: Path, roster: dict) -> str:
    # Cobertura joins a bare Windows drive source root as a drive-absolute path.
    name = Path(filename.replace("\\", "/"))
    candidates = (
        [name]
        if name.is_absolute()
        else [
            Path(base + "/" if re.fullmatch(r"[A-Za-z]:", base) else base.replace("\\", "/")) / name for base in roots
        ]
    )
    accepted = set()
    for candidate in candidates:
        try:
            actual = (root / candidate if not candidate.is_absolute() else candidate).resolve(strict=True)
            relative = actual.relative_to(root).as_posix()
        except (OSError, ValueError):
            continue
        if relative in roster and actual.is_file():
            accepted.add(relative)
    if len(accepted) != 1:
        raise ValueError("Raw native coverage source is foreign or ambiguous")
    return accepted.pop()


def _class_records(data: bytes, root: Path, roster: dict, normalized: bool) -> Counter:
    # Independent parse/traversal, not normalize_report or its path helper.
    if len(data) > MAX_REPORT_BYTES:
        raise ValueError("Native coverage verification XML exceeds bound")
    text = data.decode("utf-8-sig")
    if "\x00" in text or "<!ENTITY" in text.upper():
        raise ValueError("Native coverage verification XML contains entities")
    report = ET.fromstring(text)
    if report.tag != "coverage":
        raise ValueError("Native coverage verification XML root")
    roots = [source.text for source in report.findall("./sources/source") if source.text]
    if normalized and roots != ["."]:
        raise ValueError("Normalized native coverage source root differs")
    if not roots:
        roots = [str(root)]
    classes = report.findall("./packages/package/classes/class")
    if not classes or len(classes) > MAX_VERIFY_ROWS:
        raise ValueError("Native coverage class roster is empty or excessive")
    records = Counter()
    count = 0
    for item in classes:
        filename = item.attrib.get("filename", "")
        name = _verify_name(filename) if normalized else _raw_member_path(filename, roots, root, roster)
        if name not in roster:
            raise ValueError("Coverage mapped outside exact current source roster")
        lines = item.findall("./lines/line")
        if not lines:
            raise ValueError("Coverage class without executable line records")
        for line in lines:
            number, hits = line.attrib.get("number", ""), line.attrib.get("hits", "")
            if not re.fullmatch(r"[1-9][0-9]{0,8}", number) or not re.fullmatch(r"[0-9]{1,20}", hits):
                raise ValueError("Invalid native coverage line record")
            ordinal, hit = int(number), int(hits)
            if ordinal > roster[name]["lines"]:
                raise ValueError("Coverage line outside current source extent")
            records[name, ordinal, hit] += 1
            count += 1
            if count > MAX_VERIFY_ROWS:
                raise ValueError("Native coverage line record count exceeds bound")
    return records


def verify_native_evidence(
    raw: bytes, normalized: bytes, summary: dict, root: Path, roster: dict[str, dict]
) -> tuple[bytes, dict]:
    """Reconstruct complete unique source-line evidence without inventing line hits."""
    if not roster or len(roster) > 20000:
        raise ValueError("Native coverage verification source roster")
    for name, row in roster.items():
        if (
            _verify_name(name) != name
            or not name.startswith("src/")
            or PurePosixPath(name).suffix not in NATIVE_SOURCE_SUFFIXES
            or type(row.get("lines")) is not int
            or row["lines"] < 0
            or not re.fullmatch(r"[0-9a-f]{64}", row.get("sha256", ""))
        ):
            raise ValueError("Invalid native coverage source authority")
    root = root.resolve(strict=True)
    first = _class_records(raw, root, roster, False)
    second = _class_records(normalized, root, roster, True)
    if first != second:
        raise ValueError("Native coverage raw and normalized evidence differs")
    unique: dict[str, dict[int, bool]] = {}
    for name, ordinal, hits in first:
        lines = unique.setdefault(name, {})
        lines[ordinal] = lines.get(ordinal, False) or hits > 0
    valid = sum(len(lines) for lines in unique.values())
    covered = sum(sum(lines.values()) for lines in unique.values())
    uncovered = {
        name: [ordinal for ordinal, hit in sorted(lines.items()) if not hit]
        for name, lines in sorted(unique.items())
        if not all(lines.values())
    }
    mapped = sorted(unique)
    unmeasured = sorted(set(roster) - set(mapped))
    expected = {
        "files": mapped,
        "lines_valid": valid,
        "lines_covered": covered,
        "uncovered_lines": uncovered,
        "unmeasured_source_files": unmeasured,
        "report_sha256": hashlib.sha256(normalized).hexdigest(),
    }
    if not covered or any(summary.get(name) != value for name, value in expected.items()):
        raise ValueError("Native coverage summary does not match unique evidence")
    records = []
    for name, lines in sorted(unique.items()):
        records.append(f"SF:{name}\n")
        records.extend(f"DA:{ordinal},{int(hit)}\n" for ordinal, hit in sorted(lines.items()))
        records.extend((f"LF:{len(lines)}\n", f"LH:{sum(lines.values())}\n", "end_of_record\n"))
    lcov = "".join(records).encode("ascii")
    line_records = sum(first.values())
    return lcov, {
        **expected,
        "raw_report_sha256": hashlib.sha256(raw).hexdigest(),
        "unique_line_lcov_sha256": hashlib.sha256(lcov).hexdigest(),
        "raw_line_records": line_records,
        "duplicate_line_records": line_records - valid,
        "branch_coverage": None,
        "compiled_or_uncompiled": "not established by legacy line collector",
    }


def _verified_json(raw: bytes):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ValueError("Duplicate native coverage summary field")
            result[key] = value
        return result

    def refuse_constant(_value):
        raise ValueError("Nonfinite native coverage summary field")

    return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs, parse_constant=refuse_constant)


def _git_output(root: Path, arguments: list[str], cap: int, data: bytes = b"") -> bytes:
    result = subprocess.run(
        ["git", "-C", str(root), *arguments], input=data, check=True, capture_output=True, timeout=30
    )
    if result.stderr or len(result.stdout) > cap:
        raise ValueError("Native coverage Git authority refused")
    return result.stdout


def _verify_held_native_blob(root: Path, data: bytes, expected: str) -> None:
    # Git itself frames the exact held bytes from stdin; do not assume that a
    # separate hash of the current path names describes these returned bytes.
    if re.fullmatch(r"[0-9a-f]{40}", expected) is None:
        raise ValueError("Invalid native source held blob authority")
    raw = _git_output(root, ["hash-object", "--stdin", "--no-filters"], 128, data)
    wire = (expected + "\n").encode("ascii")
    if raw not in (wire, wire.replace(b"\n", b"\r\n")):
        raise ValueError("Held native source differs from its current Git blob")


def verify_native_blob_wire(tree: dict[str, str], names: list[str], raw: bytes) -> None:
    if names != sorted(set(names)) or any(name not in tree for name in names):
        raise ValueError("Invalid native source blob roster")
    expected = ("\n".join(tree[name] for name in names) + "\n").encode("ascii")
    if raw not in (expected, expected.replace(b"\n", b"\r\n")):
        raise ValueError("Physical native source differs from its current Git blob")


NATIVE_PROVIDER_FLAG = "native_cpu_unique_line_v2"
NATIVE_VERIFIED_SCHEMA = "flitz-native-cpu-same-run-unique-line-verification-v1"
NATIVE_VERIFIED_SCOPE = "legacy CPU Debug src-only, unique measured lines; no GUI scenario or device coverage"
_NATIVE_RECEIPT_KEYS = {
    "schema",
    "head",
    "run_id",
    "run_attempt",
    "native_inputs_sha256",
    "native_receipt_sha256",
    "summary_sha256",
    "source_roster",
    "src_git_tree_wire_sha256",
    "src_git_blob_wire_sha256",
    "tracked_src_nonline_roles",
    "other_native_build_input_source_files",
    "scope",
    "files",
    "lines_valid",
    "lines_covered",
    "uncovered_lines",
    "unmeasured_source_files",
    "report_sha256",
    "raw_report_sha256",
    "unique_line_lcov_sha256",
    "raw_line_records",
    "duplicate_line_records",
    "branch_coverage",
    "compiled_or_uncompiled",
}


def _provider_source_name(value: str) -> str:
    name = _verify_name(value)
    if not name.startswith("src/") or PurePosixPath(name).suffix not in NATIVE_SOURCE_SUFFIXES:
        raise ValueError("Provider projection source is outside the native line roster")
    return name


def _provider_hash(value: object, size: int = 64) -> bool:
    return type(value) is str and re.fullmatch(r"[a-f0-9]{" + str(size) + r"}", value) is not None


def _provider_nonnegative(value: object, maximum: int = MAX_VERIFY_ROWS) -> bool:
    return type(value) is int and 0 <= value <= maximum


def verify_unique_line_provider_projection(lcov: bytes, receipt: dict) -> dict:
    """Independently parse the full canonical line-only wire and exact same-run receipt."""
    if type(receipt) is not dict or set(receipt) != _NATIVE_RECEIPT_KEYS:
        raise ValueError("Provider projection receipt shape")
    if (
        receipt["schema"] != NATIVE_VERIFIED_SCHEMA
        or receipt["scope"] != NATIVE_VERIFIED_SCOPE
        or receipt["branch_coverage"] is not None
        or receipt["compiled_or_uncompiled"] != "not established by legacy line collector"
        or not _provider_hash(receipt["head"], 40)
        or type(receipt["run_id"]) is not str
        or re.fullmatch(r"[1-9][0-9]{0,19}", receipt["run_id"]) is None
        or type(receipt["run_attempt"]) is not str
        or re.fullmatch(r"[1-9][0-9]{0,9}", receipt["run_attempt"]) is None
        or any(
            not _provider_hash(receipt[key])
            for key in (
                "native_inputs_sha256",
                "native_receipt_sha256",
                "summary_sha256",
                "src_git_tree_wire_sha256",
                "src_git_blob_wire_sha256",
                "report_sha256",
                "raw_report_sha256",
                "unique_line_lcov_sha256",
            )
        )
    ):
        raise ValueError("Provider projection receipt identity")
    roster = receipt["source_roster"]
    if type(roster) is not dict or not 0 < len(roster) <= 20000:
        raise ValueError("Provider projection source roster")
    for name, row in roster.items():
        _provider_source_name(name)
        if (
            type(row) is not dict
            or set(row) != {"sha256", "native_git_blob", "lines"}
            or not _provider_hash(row["sha256"])
            or not _provider_hash(row["native_git_blob"], 40)
            or not _provider_nonnegative(row["lines"], MAX_VERIFY_SOURCE_BYTES)
        ):
            raise ValueError("Provider projection source row")
    if len({name.casefold() for name in roster}) != len(roster):
        raise ValueError("Provider projection source alias")
    for key in (
        "files",
        "unmeasured_source_files",
        "tracked_src_nonline_roles",
        "other_native_build_input_source_files",
    ):
        values = receipt[key]
        if type(values) is not list or any(type(name) is not str or _verify_name(name) != name for name in values):
            raise ValueError("Provider projection role roster")
        if values != sorted(set(values)):
            raise ValueError("Provider projection role order")
    if any(
        not name.startswith("src/") or PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES
        for name in receipt["tracked_src_nonline_roles"]
    ):
        raise ValueError("Provider projection nonline role")
    if any(
        name.startswith("src/") or PurePosixPath(name).suffix not in NATIVE_SOURCE_SUFFIXES
        for name in receipt["other_native_build_input_source_files"]
    ):
        raise ValueError("Provider projection other native role")
    uncovered = receipt["uncovered_lines"]
    if type(uncovered) is not dict or any(
        name not in roster
        or type(values) is not list
        or not values
        or any(type(value) is not int or not 0 < value <= roster[name]["lines"] for value in values)
        or values != sorted(set(values))
        for name, values in uncovered.items()
    ):
        raise ValueError("Provider projection uncovered line roster")
    if (
        type(lcov) is not bytes
        or not 0 < len(lcov) <= MAX_REPORT_BYTES
        or not lcov.endswith(b"\n")
        or b"\r" in lcov
        or b"\x00" in lcov
        or hashlib.sha256(lcov).hexdigest() != receipt["unique_line_lcov_sha256"]
    ):
        raise ValueError("Provider projection wire identity")
    lines = lcov[:-1].split(b"\n")
    mapped = []
    observed_uncovered = {}
    valid = covered = offset = 0
    while offset < len(lines):
        line = lines[offset]
        if not line.startswith(b"SF:"):
            raise ValueError("Provider projection expected source record")
        name = _provider_source_name(line[3:].decode("ascii"))
        if name not in roster or (mapped and name <= mapped[-1]):
            raise ValueError("Provider projection duplicate or unbound source")
        mapped.append(name)
        offset += 1
        previous = count = hits = 0
        misses = []
        while offset < len(lines) and lines[offset].startswith(b"DA:"):
            match = re.fullmatch(rb"DA:([1-9][0-9]{0,7}),(0|1)", lines[offset])
            if not match:
                raise ValueError("Provider projection noncanonical line detail")
            ordinal = int(match[1])
            if not previous < ordinal <= roster[name]["lines"]:
                raise ValueError("Provider projection line extent or duplicate")
            count += 1
            if match[2] == b"1":
                hits += 1
            else:
                misses.append(ordinal)
            previous = ordinal
            offset += 1
            if valid + count > MAX_VERIFY_ROWS:
                raise ValueError("Provider projection too many lines")
        if not count or lines[offset : offset + 3] != [
            f"LF:{count}".encode("ascii"),
            f"LH:{hits}".encode("ascii"),
            b"end_of_record",
        ]:
            raise ValueError("Provider projection summary/detail mismatch")
        if misses:
            observed_uncovered[name] = misses
        valid += count
        covered += hits
        offset += 3
    if (
        any(
            not _provider_nonnegative(receipt[key])
            for key in ("lines_valid", "lines_covered", "raw_line_records", "duplicate_line_records")
        )
        or not covered
        or valid != receipt["lines_valid"]
        or covered != receipt["lines_covered"]
        or receipt["raw_line_records"] != valid + receipt["duplicate_line_records"]
        or mapped != receipt["files"]
        or sorted(set(roster) - set(mapped)) != receipt["unmeasured_source_files"]
        or observed_uncovered != uncovered
    ):
        raise ValueError("Provider projection full line or scope mismatch")
    return {
        "native_unique_provider_verified": True,
        "flag": NATIVE_PROVIDER_FLAG,
        "head": receipt["head"],
        "run_id": receipt["run_id"],
        "run_attempt": receipt["run_attempt"],
        "lcov_bytes": len(lcov),
        "lcov_sha256": receipt["unique_line_lcov_sha256"],
        "source_roster_count": len(roster),
        "mapped": len(mapped),
        "unmeasured": len(roster) - len(mapped),
        "lines_valid": valid,
        "lines_covered": covered,
        "branches_uploaded": False,
    }


def verify_native_provider_readback(root: Path, output: Path, lcov: bytes, receipt: dict) -> dict:
    """Require the actual owned output pair to match newly verified native evidence before upload."""
    receipt_raw = (json.dumps(receipt, sort_keys=True, ensure_ascii=True) + "\n").encode("ascii")
    actual_receipt = _verified_read(root, output / "native-verified.json", MAX_REPORT_BYTES)
    actual_lcov = _verified_read(root, output / "native-unique-lines.lcov", MAX_REPORT_BYTES)
    if actual_receipt != receipt_raw or actual_lcov != lcov or _verified_json(actual_receipt) != receipt:
        raise ValueError("Native provider output pair differs from current verified evidence")
    result = verify_unique_line_provider_projection(actual_lcov, _verified_json(actual_receipt))
    if (
        _verified_read(root, output / "native-verified.json", MAX_REPORT_BYTES) != actual_receipt
        or _verified_read(root, output / "native-unique-lines.lcov", MAX_REPORT_BYTES) != actual_lcov
    ):
        raise ValueError("Native provider output pair changed during verification")
    return {**result, "verified_receipt_sha256": hashlib.sha256(actual_receipt).hexdigest()}


def reconcile_provider_line_report(report: dict, evidence: dict, *, queried_head: str, queried_flag: str) -> dict:
    """Pure independent equality check for a same-SHA, same-versioned-flag provider API report."""
    if (
        type(evidence) is not dict
        or evidence.get("native_unique_provider_verified") is not True
        or evidence.get("flag") != NATIVE_PROVIDER_FLAG
        or evidence.get("branches_uploaded") is not False
        or not _provider_hash(evidence.get("head"), 40)
        or queried_head != evidence["head"]
        or queried_flag != NATIVE_PROVIDER_FLAG
        or not _provider_hash(evidence.get("lcov_sha256"))
        or not _provider_nonnegative(evidence.get("lcov_bytes"), MAX_REPORT_BYTES)
        or any(
            not _provider_nonnegative(evidence.get(key))
            for key in ("mapped", "unmeasured", "source_roster_count", "lines_valid", "lines_covered")
        )
        or evidence["source_roster_count"] != evidence["mapped"] + evidence["unmeasured"]
        or not 0 < evidence["lines_covered"] <= evidence["lines_valid"]
        or type(report) is not dict
        or type(report.get("files")) is not list
        or type(report.get("totals")) is not dict
        or len(report["files"]) > 20000
    ):
        raise ValueError("Provider API report authority")
    files = {}
    valid = covered = 0
    for row in report["files"]:
        if type(row) is not dict or type(row.get("totals")) is not dict or type(row.get("line_coverage")) is not list:
            raise ValueError("Provider API file row")
        name = _provider_source_name(row.get("name"))
        if name in files or not row["line_coverage"]:
            raise ValueError("Provider API duplicate or empty file")
        values = {}
        for pair in row["line_coverage"]:
            if (
                type(pair) is not list
                or len(pair) != 2
                or type(pair[0]) is not int
                or not 0 < pair[0] <= MAX_VERIFY_SOURCE_BYTES
                or type(pair[1]) is not int
                or pair[1] not in (0, 1)
                or pair[0] in values
            ):
                raise ValueError("Provider API non-line-only or duplicate detail")
            # Codecov report status 0 is hit, 1 is miss; LCOV DA uses the opposite bool.
            values[pair[0]] = int(pair[1] == 0)
            if valid + len(values) > MAX_VERIFY_ROWS:
                raise ValueError("Provider API line bound")
        count = len(values)
        hits = sum(values.values())
        expected = {"lines": count, "hits": hits, "misses": count - hits, "partials": 0, "branches": 0}
        if any(
            type(row["totals"].get(key)) is not int or row["totals"][key] != value for key, value in expected.items()
        ):
            raise ValueError("Provider API file totals differ")
        files[name] = values
        valid += count
        covered += hits
    expected = {
        "files": len(files),
        "lines": valid,
        "hits": covered,
        "misses": valid - covered,
        "partials": 0,
        "branches": 0,
    }
    if any(
        type(report["totals"].get(key)) is not int or report["totals"][key] != value for key, value in expected.items()
    ):
        raise ValueError("Provider API aggregate totals differ")
    records = []
    for name, values in sorted(files.items()):
        records.append(f"SF:{name}\n")
        records.extend(f"DA:{ordinal},{hit}\n" for ordinal, hit in sorted(values.items()))
        records.extend((f"LF:{len(values)}\n", f"LH:{sum(values.values())}\n", "end_of_record\n"))
    lcov = "".join(records).encode("ascii")
    if (
        len(lcov) > MAX_REPORT_BYTES
        or len(lcov) != evidence.get("lcov_bytes")
        or hashlib.sha256(lcov).hexdigest() != evidence["lcov_sha256"]
        or len(files) != evidence.get("mapped")
        or valid != evidence.get("lines_valid")
        or covered != evidence.get("lines_covered")
    ):
        raise ValueError("Provider API canonical unique-line report differs")
    return {
        "provider_exact_native_unique_lines": True,
        **expected,
        "lcov_bytes": len(lcov),
        "lcov_sha256": hashlib.sha256(lcov).hexdigest(),
        "flag": NATIVE_PROVIDER_FLAG,
    }


def verify_hosted_native_run(*, provider_check: bool = False) -> None:
    # Import the existing actual build/measurement identity gates, not the
    # collector execution path. These independently revalidate the same run.
    from tools.native_build_receipt import validate_current
    from tools.native_coverage import ROOT, measurement_identity, owned_path

    if os.name == "nt":
        _windows_drive_anchor(ROOT.anchor)
    root = ROOT.resolve(strict=True)
    head = os.environ.get("GITHUB_SHA", "")
    run = os.environ.get("GITHUB_RUN_ID", "")
    attempt = os.environ.get("GITHUB_RUN_ATTEMPT", "")
    if (
        not re.fullmatch(r"[0-9a-f]{40}", head)
        or not re.fullmatch(r"[1-9][0-9]{0,19}", run)
        or not re.fullmatch(r"[1-9][0-9]{0,9}", attempt)
    ):
        raise ValueError("Native coverage run identity differs")
    head_wire = _git_output(root, ["rev-parse", "--verify", "HEAD"], 128)
    if head_wire not in ((head + "\n").encode("ascii"), (head + "\r\n").encode("ascii")):
        raise ValueError("Current checkout is not the native coverage event head")
    before = validate_current(root, "Debug", False)
    if before["recipe"]["FLITZZIP_ENABLE_HIP"] != "OFF":
        raise ValueError("Native coverage verification requires CPU Debug build")
    input_files = before["receipt"]["inputs"]["files"]
    tree_wire = _git_output(root, ["ls-tree", "-r", "-z", "--full-tree", "HEAD", "--", "src"], MAX_REPORT_BYTES)
    tree = native_src_tree(tree_wire)
    source_names = {name for name in tree if PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES}
    declared = {
        name for name in input_files if name.startswith("src/") and PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES
    }
    if source_names != declared:
        raise ValueError("Current tracked src and native build input roster differ")
    names = sorted(source_names)
    name_wire = ("\n".join(names) + "\n").encode("ascii")
    hash_arguments = ["hash-object", "--no-filters", "--stdin-paths"]
    blob_wire = _git_output(root, hash_arguments, MAX_REPORT_BYTES, name_wire)
    verify_native_blob_wire(tree, names, blob_wire)
    roster = {}
    total = 0
    for name in names:
        path = owned_path(root, root / name)
        data = _verified_read(root, path, MAX_VERIFY_SOURCE_BYTES)
        _verify_held_native_blob(root, data, tree[name])
        total += len(data)
        digest = hashlib.sha256(data).hexdigest()
        if total > MAX_VERIFY_SOURCE_TOTAL or digest != input_files[name]:
            raise ValueError("Native coverage source authority differs")
        roster[name] = {
            "sha256": digest,
            "native_git_blob": tree[name],
            "lines": data.count(b"\n") + bool(data and not data.endswith(b"\n")),
        }
    output = owned_path(root, root / "out" / "coverage")
    raw = _verified_read(root, output / "native-raw.xml", MAX_REPORT_BYTES)
    normalized = _verified_read(root, output / "native.xml", MAX_REPORT_BYTES)
    summary_raw = _verified_read(root, output / "summary.json", MAX_REPORT_BYTES)
    summary = _verified_json(summary_raw)
    identities = measurement_identity(False)
    lock_path = owned_path(root, root / "tools" / "native-coverage-toolchain.json")
    lock_raw = _verified_read(root, lock_path, MAX_REPORT_BYTES)
    lock = _verified_json(lock_raw)
    if not isinstance(summary, dict) or (
        summary.get("scope") != "native-cpu-first-party-lines"
        or summary.get("configuration") != "Debug"
        or summary.get("gpu_device_coverage") is not False
        or summary.get("gui_host_coverage") is not False
        or summary.get("native_inputs_sha256") != before["inputs_sha256"]
        or summary.get("native_receipt_sha256") != before["receipt_sha256"]
        or summary.get("measurement_inputs") != identities
        or summary.get("test_pdb_sha256") != identities["build/Debug/flitzzip_tests.pdb"]
        or summary.get("test_binary_sha256") != identities["build/Debug/flitzzip_tests.exe"]
        or summary.get("toolchain_sha256") != identities["tools/native-coverage-toolchain.json"]
        or summary.get("toolchain_sha256") != hashlib.sha256(lock_raw).hexdigest()
        or summary.get("collector_version") != lock["version"]
    ):
        raise ValueError("Native coverage summary is not the selected actual CPU run")
    lcov, details = verify_native_evidence(raw, normalized, summary, root, roster)
    if (
        validate_current(root, "Debug", False) != before
        or measurement_identity(False) != summary["measurement_inputs"]
        or _git_output(root, ["rev-parse", "--verify", "HEAD"], 128) != head_wire
        or _git_output(root, hash_arguments, MAX_REPORT_BYTES, name_wire) != blob_wire
        or _verified_read(root, lock_path, MAX_REPORT_BYTES) != lock_raw
        or _git_output(root, ["ls-tree", "-r", "-z", "--full-tree", "HEAD", "--", "src"], MAX_REPORT_BYTES) != tree_wire
        or _verified_read(root, output / "native-raw.xml", MAX_REPORT_BYTES) != raw
        or _verified_read(root, output / "native.xml", MAX_REPORT_BYTES) != normalized
        or _verified_read(root, output / "summary.json", MAX_REPORT_BYTES) != summary_raw
    ):
        raise ValueError("Native coverage actual inputs changed during verification")
    receipt = {
        "schema": "flitz-native-cpu-same-run-unique-line-verification-v1",
        "head": head,
        "run_id": run,
        "run_attempt": attempt,
        "native_inputs_sha256": before["inputs_sha256"],
        "native_receipt_sha256": before["receipt_sha256"],
        "summary_sha256": hashlib.sha256(summary_raw).hexdigest(),
        "source_roster": roster,
        "src_git_tree_wire_sha256": hashlib.sha256(tree_wire).hexdigest(),
        "src_git_blob_wire_sha256": hashlib.sha256(blob_wire).hexdigest(),
        "tracked_src_nonline_roles": sorted(set(tree) - source_names),
        "other_native_build_input_source_files": sorted(
            name
            for name in input_files
            if not name.startswith("src/") and PurePosixPath(name).suffix in NATIVE_SOURCE_SUFFIXES
        ),
        "scope": "legacy CPU Debug src-only, unique measured lines; no GUI scenario or device coverage",
        **details,
    }
    lcov_path = owned_path(root, output / "native-unique-lines.lcov")
    receipt_path = owned_path(root, output / "native-verified.json")
    if provider_check:
        print(json.dumps(verify_native_provider_readback(root, output, lcov, receipt), sort_keys=True))
        return
    if lcov_path.exists() or receipt_path.exists():
        raise ValueError("Native coverage verification output already exists")
    with lcov_path.open("xb") as stream:
        stream.write(lcov)
    with receipt_path.open("xb") as stream:
        stream.write((json.dumps(receipt, sort_keys=True, ensure_ascii=True) + "\n").encode("ascii"))
    print(
        json.dumps(
            {
                "native_unique_lines_verified": True,
                "mapped": len(details["files"]),
                "unmeasured": len(details["unmeasured_source_files"]),
                "lines_valid": details["lines_valid"],
                "lines_covered": details["lines_covered"],
                "duplicate_records": details["duplicate_line_records"],
                "branches_in_unique_projection": False,
            },
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    if sys.argv[1:] == ["--verify-provider-unique-lines-v2"]:
        verify_hosted_native_run(provider_check=True)
    elif len(sys.argv) == 1:
        verify_hosted_native_run()
    else:
        raise SystemExit("Native coverage verification accepts only its exact provider verification option")
