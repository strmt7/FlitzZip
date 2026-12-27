"""Read-only, one-event original-classic candidate formatting observation.

Only the already used pinned lint wheel is eligible. XML and byte output are
observations, not source acceptance, product tests, or distribution authority.
"""

import base64
import contextlib
import csv
import ctypes
import hashlib
import json
import os
import re
import stat
import subprocess
import sys
import sysconfig
import threading
import time
import xml.etree.ElementTree as ET
from pathlib import Path
from unittest.mock import Mock, patch

if os.name == "nt":
    import msvcrt

PARENT = "fe2fe0db2fce65b905830764f00d6d4834c802fd"
ROLES = (
    ("src/core/archive_format.cpp", 38318, "f690cd6ac6fc640003bd79ee219a8948210d6fd8f3af66d8a144fa4d4cfad6ce"),
    ("src/core/archive_format.hpp", 4992, "fb1e1745a457495caff4fc49038e445bd77d3cd94cdba7576667fd92154547c2"),
    ("src/core/archive_operations.cpp", 21468, "a2f1e89fb80aceb1754da6ab3b27f86d094e4b34801017030ee8a664247e2c8c"),
    ("src/core/archive_inspection.cpp", 11888, "fccc04565099c07581c4bf6a9072d29c885e62568ca7acdaac2c5c1efd05c55a"),
    ("src/cli/main.cpp", 68411, "0fd2709bac5df60dfee3ea0e5a44ccc0ec929d9f1ea12ea25fab52bdcd6c9de2"),
    ("src/app/main_window_extract_jobs.cpp", 30896, "470195ac16a9f493dcd0bb3ad229dde647e7d0a2d516bfb3ecf0973d59b8a9fc"),
    ("src/app/main_window_page_clicks.cpp", 25945, "a6b11843c59874268ac8c023a5c2c87843d093ce3ea60bc9c70c96f12896026c"),
    (
        "src/app/main_window_archive_support.cpp",
        45868,
        "64ac2d37b822ec13b36ba94bc788b7d5c1418d8d6c67b3b1fdcec83ed273b3ba",
    ),
    ("src/wim/wim_adapter.cpp", 170915, "b5378553ab95c63c934b554d6ca4e1906b8253ff3461c424bf75af16824602ad"),
    ("tests/cpp/test_wim_original_only.cpp", 21527, "781d920f3680d0f5f8e4731c428ea415cd8e052814dbc7f99593a409bba87660"),
)
STYLE = (".clang-format", 297, "0da498037e2eaea2a293671e35f269a125ed1f741ae80ed85ad2309a6e970d91")
REQUIREMENTS = (
    ".github/requirements/requirements-lint-windows.txt",
    33779,
    "ec828b83e1cfc776a10a9f93274bae886766ef8514dd4d846c44c1a8c933b959",
)
MAX_SOURCE = 192 * 1024
MAX_XML = 64 * 1024
MAX_XML_ALL = 64 * 1024
MAX_TOOL = 32 * 1024 * 1024
STYLE_CRLF = (308, "2b2d008edc83378df1b8940eff648c688837b2d556f8d163f3b2d72c0e34e3ef")
ATTRIBUTES = (".gitattributes", 1595, "39c51c879a33ed5345fe86aa50e63fbdcbd1c7bc753f38f0afd25a671ada9a90")
TOOL_PIN = (3331072, "c419360a7818db9b4d561fa553f74e9e65dbb15161d75128a1890126565c71db")
RECORD_PIN = (1550, "5b2a7591d52d55d99e7328ab35d62e0408355b5592508ba5825f8cd5ba42db8f")
RECORD_DIAGNOSTIC_ONLY = True
UNSAFE = 0x451640
PHASE, ROLE = 0, -1
ROOT_ATTRS = {"{http://www.w3.org/XML/1998/namespace}space": "preserve", "incomplete_format": "false"}
DECIMAL = re.compile(r"(?:0|[1-9][0-9]{0,5})")


class Refusal(ValueError):
    """Finite private observation failure."""

    def __init__(self, reason, code=0, mask=0):
        super().__init__(reason)
        self.reason, self.code, self.mask = reason, code, mask


def need(condition, reason):
    if not condition:
        raise Refusal(reason)


def context(phase, role):
    global PHASE, ROLE
    PHASE, ROLE = phase, role


def require(value, code, mask=0):
    if not value:
        raise Refusal("TOOL_NATIVE", code, mask)


def bitmask(values):
    return sum(1 << i for i, value in enumerate(values) if value)


def stamp(value):
    return (value.st_dev, value.st_ino, value.st_mode, value.st_size, value.st_mtime_ns, value.st_ctime_ns)


def stamp_mask(left, right):
    return bitmask(a == b for a, b in zip(stamp(left), stamp(right), strict=True))


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def inspect_parents(path):
    need(path.is_absolute() and ".." not in path.parts, "PATH")
    for entry in reversed(path.parents):
        info = entry.lstat()
        need(stat.S_ISDIR(info.st_mode) and not info.st_file_attributes & UNSAFE, "PARENT")


def file_stamp(info):
    need(
        stat.S_ISREG(info.st_mode)
        and info.st_dev > 0
        and info.st_ino > 0
        and info.st_nlink == 1
        and not info.st_file_attributes & UNSAFE
        and info.st_reparse_tag == 0,
        "ORDINARY",
    )
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
        info.st_birthtime_ns,
        info.st_file_attributes,
        info.st_reparse_tag,
    )


def compare_views(named, held, path):
    # CPython 3.14.8 on Windows: named ctime is creation time; fstat ctime
    # retains change time, and only the named view adds executable suffix bits.
    # Each complete view must remain identical to itself across the read.
    execute = 0o111 if path.suffix.casefold() in (".exe", ".bat", ".cmd", ".com") else 0
    expected = stat.S_IFREG | (0o444 if held[10] & 1 else 0o666)
    need(
        named[:2] == held[:2]
        and held[2] == expected
        and named[2] == expected | execute
        and named[3:8] == held[3:8]
        and named[8] == named[9]
        and named[9:] == held[9:],
        "VIEW",
    )


def read_role(path, cap, expected=None):
    inspect_parents(path)
    named = file_stamp(path.lstat())
    extent = named[6]
    need(0 < extent <= cap and (expected is None or extent == expected[0]), "EXTENT")
    flags = os.O_RDONLY | os.O_BINARY | getattr(os, "O_NOINHERIT", 0)
    fd = os.open(path, flags)
    try:
        need(not os.get_inheritable(fd), "INHERIT")
        held = file_stamp(os.fstat(fd))
        compare_views(named, held, path)
        data = bytearray()
        while len(data) < extent:
            part = os.read(fd, min(65536, extent - len(data)))
            need(bool(part), "SHORT")
            data.extend(part)
        need(not os.read(fd, 1) and file_stamp(os.fstat(fd)) == held, "HELD_REPEAT")
        strong = digest(data)
        need(expected is None or strong == expected[1], "DIGEST")
        inspect_parents(path)
        need(file_stamp(path.lstat()) == named, "FIRST_NAMED_REPEAT")
        need(os.lseek(fd, 0, os.SEEK_SET) == 0, "SEEK")
        cursor = 0
        while cursor < extent:
            part = os.read(fd, min(65536, extent - cursor))
            need(bool(part) and part == data[cursor : cursor + len(part)], "BODY_REPEAT")
            cursor += len(part)
        need(not os.read(fd, 1) and file_stamp(os.fstat(fd)) == held, "HELD_REPEAT")
        inspect_parents(path)
        need(file_stamp(path.lstat()) == named, "NAMED_REPEAT")
        return bytes(data)
    finally:
        os.close(fd)


class FileId(ctypes.Structure):
    _fields_ = [("VolumeSerialNumber", ctypes.c_uint64), ("Identifier", ctypes.c_ubyte * 16)]


class BasicInfo(ctypes.Structure):
    _fields_ = [
        ("CreationTime", ctypes.c_int64),
        ("LastAccessTime", ctypes.c_int64),
        ("LastWriteTime", ctypes.c_int64),
        ("ChangeTime", ctypes.c_int64),
        ("FileAttributes", ctypes.c_uint32),
    ]


class StandardInfo(ctypes.Structure):
    _fields_ = [
        ("AllocationSize", ctypes.c_int64),
        ("EndOfFile", ctypes.c_int64),
        ("NumberOfLinks", ctypes.c_uint32),
        ("DeletePending", ctypes.c_ubyte),
        ("Directory", ctypes.c_ubyte),
    ]


def native_api():
    require(sys.platform == "win32" and sys.version_info[:3] == (3, 14, 8), 201)
    require(
        ctypes.sizeof(ctypes.c_void_p) == 8
        and (ctypes.sizeof(FileId), ctypes.sizeof(BasicInfo), ctypes.sizeof(StandardInfo)) == (24, 40, 24),
        202,
    )
    require(
        (
            FileId.Identifier.offset,
            BasicInfo.FileAttributes.offset,
            StandardInfo.NumberOfLinks.offset,
            StandardInfo.DeletePending.offset,
            StandardInfo.Directory.offset,
        )
        == (8, 32, 16, 20, 21),
        203,
    )
    # LOAD_LIBRARY_SEARCH_SYSTEM32: stock inbox API only, not a path
    # selected from the checkout or Python package.
    api = ctypes.WinDLL("kernel32.dll", use_last_error=True, winmode=0x800)
    api.CreateFileW.argtypes = [
        ctypes.c_wchar_p,
        ctypes.c_uint32,
        ctypes.c_uint32,
        ctypes.c_void_p,
        ctypes.c_uint32,
        ctypes.c_uint32,
        ctypes.c_void_p,
    ]
    api.CreateFileW.restype = ctypes.c_void_p
    api.CloseHandle.argtypes = [ctypes.c_void_p]
    api.CloseHandle.restype = ctypes.c_int
    api.GetFileType.argtypes = [ctypes.c_void_p]
    api.GetFileType.restype = ctypes.c_uint32
    api.GetFileInformationByHandleEx.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_uint32]
    api.GetFileInformationByHandleEx.restype = ctypes.c_int
    return api


def open_native_handle(api, path):
    # GENERIC_READ, FILE_SHARE_READ only, OPEN_EXISTING and
    # FILE_FLAG_OPEN_REPARSE_POINT: no data or metadata writes,
    # no delete-sharing or reparse traversal of the final element.
    handle = api.CreateFileW(str(path), 0x80000000, 1, None, 3, 0x00200000, None)
    require(handle is not None and handle != ctypes.c_void_p(-1).value, 204)
    return handle


def close_native_handle(api, handle):
    require(api.CloseHandle(handle) != 0, 205)


def native_stamp(api, handle, maximum):
    require(api.GetFileType(handle) == 1, 206)
    identity, basic, standard = FileId(), BasicInfo(), StandardInfo()
    # Exact documented FILE_INFO_BY_HANDLE_CLASS values.
    for info, kind, gate in ((identity, 18, 207), (basic, 0, 208), (standard, 1, 209)):
        require(api.GetFileInformationByHandleEx(handle, kind, ctypes.byref(info), ctypes.sizeof(info)) != 0, gate)
    oid = int.from_bytes(bytes(identity.Identifier), "little")
    attrs = basic.FileAttributes
    require(identity.VolumeSerialNumber != 0 and oid != 0, 210)
    require(not standard.DeletePending and not standard.Directory and not attrs & (0x10 | 0x40 | 0x400), 211)
    require(0 < standard.EndOfFile <= maximum and standard.AllocationSize >= 0 and standard.NumberOfLinks > 0, 212)
    # LastAccessTime is intentionally excluded as ongoing reads may
    # update it. Creation, last-write and change all remain exact.
    return (
        identity.VolumeSerialNumber,
        oid,
        standard.EndOfFile,
        standard.AllocationSize,
        standard.NumberOfLinks,
        basic.CreationTime,
        basic.LastWriteTime,
        basic.ChangeTime,
        attrs,
    )


def ns_from_filetime(value):
    require(value >= 116444736000000000, 213)
    return (value - 116444736000000000) * 100


def native_python_cross(path_stat, fd_stat, held, role):
    vol, oid, extent, _, links, creation, write, change, attrs = held
    require(
        path_stat.st_dev == fd_stat.st_dev == vol
        and path_stat.st_ino == fd_stat.st_ino == oid
        and path_stat.st_size == fd_stat.st_size == extent
        and path_stat.st_nlink == fd_stat.st_nlink == links,
        214,
    )
    expected_fd_mode = stat.S_IFREG | (0o444 if attrs & 1 else 0o666)
    # CPython applies path execute bits only to the exact .exe
    # role, never the fixed RECORD filename. Both retain their
    # exact independent path/held mode and metadata projections.
    expected_path_mode = expected_fd_mode | (0o111 if role == 10 else 0)
    require(
        fd_stat.st_mode == expected_fd_mode
        and path_stat.st_mode == expected_path_mode
        and path_stat.st_file_attributes == fd_stat.st_file_attributes == attrs,
        215,
    )
    born, modified, changed = (ns_from_filetime(v) for v in (creation, write, change))
    require(
        path_stat.st_birthtime_ns == fd_stat.st_birthtime_ns == born
        and path_stat.st_mtime_ns == fd_stat.st_mtime_ns == modified
        and path_stat.st_ctime_ns == born
        and fd_stat.st_ctime_ns == changed,
        216,
    )


def native_path_repeat(api, path, path_stat, held, maximum):
    require(path.resolve(strict=True) == path, 217)
    current = path.stat(follow_symlinks=False)
    require(
        stamp(current) == stamp(path_stat)
        and current.st_birthtime_ns == path_stat.st_birthtime_ns
        and current.st_file_attributes == path_stat.st_file_attributes
        and current.st_nlink == path_stat.st_nlink
        and not path.is_symlink(),
        218,
        stamp_mask(current, path_stat),
    )
    reopened = open_native_handle(api, path)
    try:
        require(native_stamp(api, reopened, maximum) == held, 219)
    finally:
        close_native_handle(api, reopened)


@contextlib.contextmanager
def held_native(path, role):
    # Exactly the two measured package roles, never source/config
    # roles or arbitrary caller paths. Keep the prior 1 MiB RECORD
    # bound and the separate 32 MiB native executable bound.
    require((role == 10 and path.name == "clang-format.exe") or (role == 11 and path.name == "RECORD"), 225)
    maximum = MAX_TOOL if role == 10 else 1024 * 1024
    require(path.resolve(strict=True) == path, 217)
    path_stat = path.stat(follow_symlinks=False)
    require(stat.S_ISREG(path_stat.st_mode) and not path.is_symlink(), 101)
    require(not path_stat.st_file_attributes & 0x400, 102)
    require(0 < path_stat.st_size <= maximum, 103)
    api = native_api()
    raw = open_native_handle(api, path)
    fd = None
    try:
        held = native_stamp(api, raw, maximum)
        fd = msvcrt.open_osfhandle(raw, os.O_RDONLY | os.O_BINARY | os.O_NOINHERIT)
        original_handle = raw
        raw = None  # Ownership transferred once to the CRT descriptor.
        require(not os.get_inheritable(fd), 220)
        stream = os.fdopen(fd, "rb")
        fd = None  # Ownership transferred once to the Python file.
        with stream:
            handle = msvcrt.get_osfhandle(stream.fileno())
            require(handle == original_handle and native_stamp(api, handle, maximum) == held, 221)
            opened = os.fstat(stream.fileno())
            native_python_cross(path_stat, opened, held, role)
            native_path_repeat(api, path, path_stat, held, maximum)
            original = stream.read(maximum + 1)
            require(len(original) == held[2] and not stream.read(1), 105)
            require(native_stamp(api, handle, maximum) == held, 222)
            after = os.fstat(stream.fileno())
            require(
                stamp(after) == stamp(opened)
                and after.st_birthtime_ns == opened.st_birthtime_ns
                and after.st_file_attributes == opened.st_file_attributes
                and after.st_nlink == opened.st_nlink,
                223,
                stamp_mask(after, opened),
            )
            native_python_cross(path_stat, after, held, role)
            native_path_repeat(api, path, path_stat, held, maximum)
            # The original write/delete-excluding handle remains
            # live during all direct version/formatter invocations.
            yield original
            context(7, role)
            stream.seek(0)
            repeated = stream.read(maximum + 1)
            require(repeated == original and not stream.read(1), 224)
            require(native_stamp(api, handle, maximum) == held, 222)
            after = os.fstat(stream.fileno())
            require(
                stamp(after) == stamp(opened)
                and after.st_birthtime_ns == opened.st_birthtime_ns
                and after.st_file_attributes == opened.st_file_attributes
                and after.st_nlink == opened.st_nlink,
                223,
                stamp_mask(after, opened),
            )
            native_python_cross(path_stat, after, held, role)
            native_path_repeat(api, path, path_stat, held, maximum)
    finally:
        if fd is not None:
            os.close(fd)
        if raw is not None:
            close_native_handle(api, raw)


@contextlib.contextmanager
def native_formatter():
    platlib = Path(sysconfig.get_path("platlib")).resolve(strict=True)
    member = "clang_format/data/bin/clang-format.exe"
    exe = platlib / member
    record = platlib / "clang_format-23.1.5.dist-info/RECORD"
    context(PHASE, 10)
    require(exe.resolve(strict=True) == exe, 117)
    context(PHASE, 11)
    require(record.resolve(strict=True) == record, 191)
    context(PHASE, 10)
    with held_native(exe, 10) as original:
        context(PHASE, 11)
        with held_native(record, 11) as manifest:
            context(PHASE, 10)
            require(original[:2] == b"MZ" and len(original) >= 64, 118)
            pe = int.from_bytes(original[60:64], "little")
            require(64 <= pe <= len(original) - 24 and original[pe : pe + 4] == b"PE\0\0", 119)
            require(int.from_bytes(original[pe + 4 : pe + 6], "little") == 0x8664, 120)
            flags = int.from_bytes(original[pe + 22 : pe + 24], "little")
            require(flags & 0x0002 and not flags & 0x2000, 121)
            context(PHASE, 11)
            rows = list(csv.reader(manifest.decode("utf-8").splitlines(), strict=True))
            require(0 < len(rows) <= 4096 and all(len(row) == 3 for row in rows), 122)
            matches = [row for row in rows if row[0].replace("\\", "/").casefold() == member.casefold()]
            digest = base64.urlsafe_b64encode(hashlib.sha256(original).digest()).decode("ascii").rstrip("=")
            require(matches == [[member, "sha256=" + digest, str(len(original))]], 123)
            yield exe, original, record, manifest


def record_observation(manifest):
    need(type(manifest) is bytes and 0 < len(manifest) <= 1024 * 1024, "RECORD_DIAG_EXTENT")
    try:
        rows = list(csv.reader(manifest.decode("utf-8", "strict").splitlines(), strict=True))
    except (UnicodeError, csv.Error) as exc:
        raise Refusal("RECORD_DIAG_CSV") from exc
    need(0 < len(rows) <= 4096 and all(len(row) == 3 for row in rows), "RECORD_DIAG_CSV")
    member = "clang_format/data/bin/clang-format.exe"
    selected = [row for row in rows if row[0].replace("\\", "/").casefold() == member.casefold()]
    tool_hash = base64.urlsafe_b64encode(bytes.fromhex(TOOL_PIN[1])).decode("ascii").rstrip("=")
    need(selected == [[member, "sha256=" + tool_hash, str(TOOL_PIN[0])]], "RECORD_DIAG_MEMBER")
    own_record = "clang_format-23.1.5.dist-info/RECORD"
    self_rows = [row for row in rows if row[0].replace("\\", "/").casefold() == own_record.casefold()]
    crlf = manifest.count(b"\r\n")
    return {
        "recordBytes": len(manifest),
        "recordSha256": digest(manifest),
        "oldPinMatch": (len(manifest), digest(manifest)) == RECORD_PIN,
        "rows": len(rows),
        "emptyHash": sum(not row[1] for row in rows),
        "emptySize": sum(not row[2] for row in rows),
        "pycRows": sum(row[0].casefold().endswith(".pyc") for row in rows),
        "selfRows": len(self_rows),
        "selfEmpty": sum(not row[1] and not row[2] for row in self_rows),
        "crlf": crlf,
        "lfOnly": manifest.count(b"\n") - crlf,
        "strayCr": manifest.count(b"\r") - crlf,
        "memberExact": True,
    }


def record_controls():
    member = "clang_format/data/bin/clang-format.exe"
    tool_hash = base64.urlsafe_b64encode(bytes.fromhex(TOOL_PIN[1])).decode("ascii").rstrip("=")
    row = f"{member},sha256={tool_hash},{TOOL_PIN[0]}\n".encode("ascii")
    extra = b"clang_format/a.pyc,,\nclang_format-23.1.5.dist-info/RECORD,,\n"
    body = row + extra
    observed = record_observation(body)
    need(
        observed["recordBytes"] == len(body)
        and observed["recordSha256"] == digest(body)
        and not observed["oldPinMatch"]
        and (observed["rows"], observed["emptyHash"], observed["emptySize"]) == (3, 2, 2)
        and (observed["pycRows"], observed["selfRows"], observed["selfEmpty"]) == (1, 1, 1)
        and (observed["crlf"], observed["lfOnly"], observed["strayCr"]) == (0, 3, 0)
        and observed["memberExact"],
        "RECORD_CONTROL",
    )
    observed = record_observation(body.replace(b"\n", b"\r\n"))
    need((observed["crlf"], observed["lfOnly"], observed["strayCr"]) == (3, 0, 0), "RECORD_CONTROL")
    for raw, reason in (
        (b"", "RECORD_DIAG_EXTENT"),
        (row + b"bad,row\n", "RECORD_DIAG_CSV"),
        (row + row, "RECORD_DIAG_MEMBER"),
        (extra, "RECORD_DIAG_MEMBER"),
        (row.replace(str(TOOL_PIN[0]).encode("ascii"), b"1"), "RECORD_DIAG_MEMBER"),
    ):
        try:
            record_observation(raw)
        except Refusal as error:
            need(error.reason == reason, "RECORD_CONTROL")
        else:
            raise Refusal("RECORD_CONTROL_ACCEPT")


def invoke(executable, arguments, source, output_cap, cwd):
    # Direct wheel binary, not its Python console-script wrapper. Three bounded
    # independent streams. Unknown direct/pipe retirement never accepts output.
    process = subprocess.Popen(
        [str(executable), *arguments],
        cwd=cwd,
        shell=False,
        close_fds=True,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        bufsize=0,
    )
    bad = threading.Event()
    sent = [0]
    eof = [False, False]
    buffers = [bytearray(), bytearray()]
    streams = (process.stdout, process.stderr)
    caps = (output_cap, 4096)

    def send():
        try:
            while sent[0] < len(source):
                count = process.stdin.write(memoryview(source)[sent[0] : sent[0] + 65536])
                need(type(count) is int and count > 0, "STDIN")
                sent[0] += count
        except (OSError, ValueError):
            bad.set()
        finally:
            try:
                process.stdin.close()
            except OSError:
                bad.set()

    def receive(index):
        stream = streams[index]
        output = buffers[index]
        cap = caps[index]
        try:
            while True:
                data = stream.read(min(65536, cap - len(output) + 1))
                need(type(data) is bytes, "PIPE")
                if not data:
                    eof[index] = True
                    break
                if len(data) > cap - len(output):
                    bad.set()
                    break
                output.extend(data)
        except (OSError, ValueError):
            bad.set()
        finally:
            try:
                stream.close()
            except OSError:
                bad.set()

    workers = (
        threading.Thread(target=send, daemon=True),
        threading.Thread(target=receive, args=(0,), daemon=True),
        threading.Thread(target=receive, args=(1,), daemon=True),
    )
    started = []
    limit = time.monotonic() + 60
    try:
        for worker in workers:
            worker.start()
            started.append(worker)
    except RuntimeError:
        bad.set()
    while not bad.is_set() and time.monotonic() < limit:
        if process.poll() is not None and not any(worker.is_alive() for worker in workers):
            break
        bad.wait(0.01)
    natural = (
        not bad.is_set()
        and time.monotonic() < limit
        and process.poll() is not None
        and not any(worker.is_alive() for worker in workers)
    )
    if not natural:
        # Only the exact directly owned Popen handle; no process-tree claim.
        if process.poll() is None:
            try:
                process.kill()
            except OSError:
                bad.set()
        retirement = time.monotonic() + 5
        with contextlib.suppress(OSError, subprocess.TimeoutExpired):
            process.wait(timeout=max(0.01, retirement - time.monotonic()))
        for worker in started:
            worker.join(timeout=max(0, retirement - time.monotonic()))
        # On failed thread startup close only streams for which no worker
        # acquired retirement responsibility. No output is accepted.
        for worker, stream in zip(workers, (process.stdin, *streams), strict=True):
            if worker not in started:
                with contextlib.suppress(OSError):
                    stream.close()
        raise Refusal("DIRECT_OR_PIPE_HOLD")
    need(
        process.returncode == 0 and sent[0] == len(source) and all(eof) and not buffers[1],
        "DIRECT_RESULT",
    )
    return bytes(buffers[0])


def apply_xml(raw, xml):
    need(
        0 < len(xml) <= MAX_XML
        and xml.startswith(b"<?xml version='1.0'?>")
        and b"<!DOCTYPE" not in xml
        and b"<!ENTITY" not in xml
        and b"<!--" not in xml
        and b"<?" not in xml[len(b"<?xml version='1.0'?>") :]
        and b"\0" not in xml,
        "XML",
    )
    try:
        root = ET.fromstring(xml)
    except ET.ParseError as exc:
        raise Refusal("XML") from exc
    need(root.tag == "replacements" and root.attrib == ROOT_ATTRS and root.text in (None, "\n"), "XML_ROOT")
    output = bytearray()
    cursor = 0
    last = -1
    count = 0
    for node in root:
        need(
            count < 4096
            and node.tag == "replacement"
            and set(node.attrib) == {"offset", "length"}
            and len(node) == 0
            and node.tail in (None, "\n")
            and DECIMAL.fullmatch(node.attrib["offset"]) is not None
            and DECIMAL.fullmatch(node.attrib["length"]) is not None,
            "XML_ROW",
        )
        offset = int(node.attrib["offset"])
        length = int(node.attrib["length"])
        need(last < offset and cursor <= offset <= len(raw) and length <= len(raw) - offset, "XML_SPAN")
        replacement = (node.text or "").encode("utf-8", "strict")
        need(offset - cursor + len(replacement) <= MAX_SOURCE - len(output), "FORMAT_EXTENT")
        output.extend(raw[cursor:offset])
        output.extend(replacement)
        cursor = offset + length
        last = offset
        count += 1
    need(len(raw) - cursor <= MAX_SOURCE - len(output), "FORMAT_EXTENT")
    output.extend(raw[cursor:])
    return bytes(output), count


def first_named_controls():
    # Entirely synthetic descriptor views: no real source open or body read.
    data = b"abc"
    named = (1, 2, stat.S_IFREG | 0o666, 0, 0, 1, len(data), 10, 20, 20, 0, 0)
    held = (*named[:8], 30, *named[9:])
    for changed in ((*named[:8], 21, *named[9:]), (*named[:9], 21, *named[10:])):
        parent_checks = Mock()
        stamps = Mock(side_effect=[named, held, held, changed])
        with (
            patch.dict(read_role.__globals__, {"inspect_parents": parent_checks, "file_stamp": stamps}),
            patch.object(Path, "lstat", return_value=None),
            patch.object(os, "O_BINARY", 0, create=True),
            patch.object(os, "open", return_value=123),
            patch.object(os, "get_inheritable", return_value=False),
            patch.object(os, "fstat", return_value=None),
            patch.object(os, "read", side_effect=[data, b""]) as reads,
            patch.object(os, "lseek", side_effect=AssertionError("unexpected second read")) as seeks,
            patch.object(os, "close", return_value=None) as closed,
        ):
            try:
                read_role(Path("fixture.cpp"), len(data), (len(data), digest(data)))
            except Refusal as error:
                need(error.reason == "FIRST_NAMED_REPEAT", "CONTROL")
            else:
                raise Refusal("CONTROL_ACCEPT")
            need(
                parent_checks.call_count == 2
                and stamps.call_count == 4
                and reads.call_count == 2
                and seeks.call_count == 0
                and closed.call_count == 1,
                "CONTROL",
            )


def controls():
    first_named_controls()
    begin = b"<?xml version='1.0'?>\n<replacements xml:space='preserve' incomplete_format='false'>\n"
    end = b"</replacements>\n"
    row = b"<replacement offset='1' length='1'>&#10;</replacement>\n"
    extra = b"<replacement offset='3' length='0'>!</replacement>\n"
    need(apply_xml(b"a b", begin + row + extra + end) == (b"a\nb!", 2), "CONTROL")
    need(apply_xml(b"abc", begin + end) == (b"abc", 0), "CONTROL")
    bad = (
        begin.replace(b"'false'", b"'true'") + end,
        begin + row + row + end,
        begin + row.replace(b"offset='1'", b"offset='4'") + end,
        begin + row.replace(b"length='1'", b"length='3'") + end,
        begin + row.replace(b"length='1'", b"length='01'") + end,
        begin + row.replace(b"offset='1'", b"offset='1' extra='0'") + end,
        begin + b"<!DOCTYPE x []>" + end,
        begin + b"<!-- ignored -->" + end,
    )
    for specimen in bad:
        try:
            apply_xml(b"a b", specimen)
        except Refusal:
            continue
        raise Refusal("CONTROL_ACCEPT")


def main():
    phase = "environment"
    ordinal = 0
    try:
        need(
            os.name == "nt"
            and sys.version_info[:3] == (3, 14, 8)
            and os.environ.get("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
            and os.environ.get("GITHUB_EVENT_NAME") == "push"
            and os.environ.get("GITHUB_REF") == "refs/heads/main"
            and os.environ.get("GITHUB_ACTOR") == "strmt7"
            and os.environ.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
            and os.environ.get("GITHUB_RUN_ATTEMPT") == "1"
            and os.environ.get("FORMAT_BEFORE") == PARENT
            and os.environ.get("FORMAT_CREATED") == "false"
            and os.environ.get("FORMAT_DELETED") == "false"
            and os.environ.get("FORMAT_FORCED") == "false"
            and os.environ.get("FORMAT_PUBLIC") == "true"
            and os.environ.get("FORMAT_AFTER") == os.environ.get("GITHUB_SHA")
            and os.environ.get("GITHUB_WORKFLOW_SHA") == os.environ.get("GITHUB_SHA")
            and os.environ.get("GITHUB_WORKFLOW_REF")
            == "strmt7/FlitzZip/.github/workflows/wim-original-store-classic-format.yml@refs/heads/main"
            and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
            and os.environ.get("RUNNER_OS") == "Windows"
            and os.environ.get("RUNNER_ARCH") == "X64",
            "EVENT",
        )
        repo = Path.cwd()
        need(repo == Path(os.environ["GITHUB_WORKSPACE"]), "WORKSPACE")
        phase = "pure-controls"
        controls()
        phase = "source"
        inputs = {}
        for role, extent, strong in (*ROLES, REQUIREMENTS, ATTRIBUTES):
            raw = read_role(repo / role, MAX_SOURCE, (extent, strong))
            need(b"\r" not in raw and b"\0" not in raw and raw.endswith(b"\n"), "SOURCE_EOL")
            raw.decode("utf-8", "strict")
            inputs[role] = raw
        style = read_role(repo / STYLE[0], STYLE_CRLF[0])
        style_pin = (len(style), digest(style))
        need(style_pin in (STYLE[1:], STYLE_CRLF), "STYLE_PIN")
        canonical_style = style.replace(b"\r\n", b"\n")
        need((len(canonical_style), digest(canonical_style)) == STYLE[1:], "STYLE_LF")
        inputs[STYLE[0]] = style
        need(len(inputs) == 13 and sum(len(inputs[row[0]]) for row in ROLES) == 440228, "ROSTER")
        phase = "tool"
        context(3, 10)
        receipts = []
        xml_rows = []
        xml_total = 0
        if RECORD_DIAGNOSTIC_ONLY:
            record_controls()
            with native_formatter() as (_executable, tool, _record, manifest):
                need((len(tool), digest(tool)) == TOOL_PIN, "TOOL_PIN")
                candidate = record_observation(manifest)
            # Both native held contexts returned naturally and independently
            # repeated their full bytes and identity before known close.
            candidate["toolBytes"] = TOOL_PIN[0]
            candidate["toolSha256"] = TOOL_PIN[1]
            candidate["knownHeldRepeat"] = True
            candidate["controls"] = 7
            candidate["direct"] = 0
            candidate["successor"] = False
            candidate["oldRecordGate"] = "UNCHANGED"
            candidate["state"] = "OBSERVED_RECORD_DIAGNOSTIC_ONLY"
            print("FLITZ_CLASSIC_FORMAT_RECORD_DIAG " + json.dumps(candidate, ensure_ascii=True, separators=(",", ":")))
            return 78
        with native_formatter() as (executable, tool, _record, manifest):
            need((len(tool), digest(tool)) == TOOL_PIN, "TOOL_PIN")
            need((len(manifest), digest(manifest)) == RECORD_PIN, "RECORD_PIN")
            version = invoke(executable, ["--version"], b"", 512, repo)
            need(
                re.fullmatch(rb"clang-format version 23\.1\.5(?: \([^\r\n]{1,160}\))?\r?\n", version) is not None,
                "VERSION",
            )
            phase = "format"
            for ordinal, (role, extent, strong) in enumerate(ROLES):
                raw = inputs[role]
                argv = [
                    "--assume-filename=" + str(repo / role),
                    "--style=file:" + str(repo / STYLE[0]),
                    "--fallback-style=none",
                    "--Werror",
                    "--fail-on-incomplete-format",
                ]
                xml = invoke(executable, [*argv, "--output-replacements-xml"], raw, MAX_XML, repo)
                expected, replacements = apply_xml(raw, xml)
                first = invoke(executable, argv, raw, MAX_SOURCE, repo)
                need(
                    first == expected and first.endswith(b"\n") and b"\r" not in first and b"\0" not in first,
                    "XML_JOIN",
                )
                first.decode("utf-8", "strict")
                second = invoke(executable, argv, first, MAX_SOURCE, repo)
                need(second == first, "IDEMPOTENCE")
                need(len(xml) <= MAX_XML_ALL - xml_total, "XML_TOTAL")
                xml_total += len(xml)
                receipts.append(
                    {
                        "ordinal": ordinal,
                        "role": role,
                        "inputBytes": extent,
                        "inputSha256": strong,
                        "firstBytes": len(first),
                        "firstSha256": digest(first),
                        "secondBytes": len(second),
                        "secondSha256": digest(second),
                        "xmlBytes": len(xml),
                        "xmlSha256": digest(xml),
                        "replacements": replacements,
                    }
                )
                xml_rows.append(xml)
            phase = "repeat"
            for role, extent, strong in (*ROLES, REQUIREMENTS, ATTRIBUTES):
                need(read_role(repo / role, MAX_SOURCE, (extent, strong)) == inputs[role], "SOURCE_REPEAT")
            need(read_role(repo / STYLE[0], STYLE_CRLF[0], style_pin) == style, "STYLE_REPEAT")
        # Both exact native held package roles repeated and retired before receipt.
        phase = "receipt"
        for ordinal, xml in enumerate(xml_rows):
            encoded = base64.b64encode(xml).decode("ascii")
            for part, offset in enumerate(range(0, len(encoded), 2048)):
                print(f"FLITZ_CLASSIC_FORMAT_XML {ordinal:02d} {part:03d} {encoded[offset : offset + 2048]}")
        receipt = {
            "state": "OBSERVED_EXACT_TEN_FORMAT_OUTPUTS",
            "rows": receipts,
            "toolBytes": TOOL_PIN[0],
            "toolSha256": TOOL_PIN[1],
            "recordBytes": RECORD_PIN[0],
            "recordSha256": RECORD_PIN[1],
            "styleBytes": style_pin[0],
            "styleSha256": style_pin[1],
            "versionSha256": digest(version),
            "direct": 31,
            "controls": 12,
            "xmlTotal": xml_total,
            "dualEof": True,
            "directNaturalTerminal": True,
            "sourceRepeat": True,
            "idempotent": True,
            "sourceMutation": False,
            "lexicalAcceptance": "UNASSESSED",
            "product": "UNASSESSED",
            "loader": "UNASSESSED",
            "rights": "UNASSESSED",
            "install": False,
            "package": False,
            "submit": False,
        }
        print("FLITZ_CLASSIC_FORMAT " + json.dumps(receipt, ensure_ascii=True, separators=(",", ":")))
        return 0
    except Refusal as error:
        print(
            f"FLITZ_CLASSIC_FORMAT_HOLD phase={phase} ordinal={ordinal:02d} "
            f"reason={error.reason} code={error.code} mask={error.mask} "
            f"nativePhase={PHASE} nativeRole={ROLE} successor=NO"
        )
        return 78
    except (OSError, ValueError, KeyError, AttributeError, RuntimeError, subprocess.SubprocessError, csv.Error):
        print(f"FLITZ_CLASSIC_FORMAT_HOLD phase={phase} ordinal={ordinal:02d} reason=EXCEPTION successor=NO")
        return 78


if __name__ == "__main__":
    raise SystemExit(main())
