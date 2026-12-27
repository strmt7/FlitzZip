"""Prepare and audit a FlitzZip MSIX development manifest without packaging or signing.

The current installed runtime and all notices must stay visible. This tool
never establishes commercial rights, Store acceptance, or package readiness.

Use inventory --root ABSOLUTE-INSTALL-STAGE to record the full file roster.
Pass that exact JSON to validate --root ... --inventory ... --identity ...
--policy ... . Keep all controls outside the install stage. The identity
must state the actual Partner Center Name/Publisher or synthetic-test origin.
The policy lists every active binary and component, explicit no-fee claims,
rights evidence digests, host prerequisite claims and WIM parity evidence.
The version remains 0.8.0.0. Preview --xml prints development XML only.
No signing, installation, account creation, package creation or tool launch.
project-store-stage creates only an exclusive private synthetic payload projection
and a separate development manifest; real identity materialization remains held.
See test_flitzzip_msix.py for synthetic examples of all three inputs.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import stat
import struct
import sys
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path

PRODUCT = "FlitzZip"
APP_ID = "FlitzZip"
PRODUCT_VERSION = "0.8.0"
FOUNDATION = "http://schemas.microsoft.com/appx/manifest/foundation/windows10"
UAP = "http://schemas.microsoft.com/appx/manifest/uap/windows10"
UAP3 = UAP + "/3"
UAP10 = UAP + "/10"
DESKTOP = "http://schemas.microsoft.com/appx/manifest/desktop/windows10"
RESCAP = FOUNDATION + "/restrictedcapabilities"
MAX_ENTRIES = 8192
MAX_DEPTH = 16
MAX_FILE = 512 * 1024 * 1024
MAX_TOTAL = 2 * 1024 * 1024 * 1024
MAX_CONTROL = 4 * 1024 * 1024
MAX_METADATA = 65536
MAX_LOGO = 2 * 1024 * 1024
CHUNK = 1024 * 1024
SHA = re.compile(r"[0-9a-f]{64}")
NUMBER = re.compile(r"0|[1-9][0-9]{0,4}")
NAME = re.compile(r"[A-Za-z0-9.-]{3,50}")
RESERVED = {
    "CON",
    "PRN",
    "AUX",
    "NUL",
    "CLOCK$",
    "CONIN$",
    "CONOUT$",
    *(f"COM{i}" for i in range(1, 10)),
    *(f"LPT{i}" for i in range(1, 10)),
}
GENERATED = {"appxmanifest.xml", "appxblockmap.xml", "appxsignature.p7x", "[content_types].xml", "appxmetadata"}
LOGOS = {
    "resources/brand/msix/StoreLogo.png": 50,
    "resources/brand/msix/Square44x44Logo.png": 44,
    "resources/brand/msix/Square150x150Logo.png": 150,
}
RUNTIME = "flitzzip-runtime-dependencies.json"
NOTICES = "licenses/license-notices.json"
GUI = "bin/FlitzZip.exe"
CLI = "bin/flitzzip_cli.exe"
REQUIRED = {GUI, CLI, RUNTIME, NOTICES, "LICENSE", "README.md", "SECURITY.md", "CONTRIBUTING.md", *LOGOS}
# Separately scoped Store shipping roster. Engineering package and its recovery
# guides retain the existing broader REQUIRED and validation behavior.
STORE_USER_DOCUMENTS = {"SECURITY.md", "docs/cli.md", "docs/archive-format-support.md"}
STORE_REQUIRED = {GUI, CLI, RUNTIME, NOTICES, "LICENSE", *LOGOS, *STORE_USER_DOCUMENTS}
BINARY_SUFFIXES = {".exe", ".dll", ".sys", ".ocx", ".cpl"}
FORBIDDEN_SUFFIXES = {
    ".msi",
    ".msix",
    ".appx",
    ".msixbundle",
    ".appxbundle",
    ".bat",
    ".cmd",
    ".ps1",
    ".vbs",
    ".js",
    ".scr",
    ".com",
    ".reg",
    ".inf",
    ".sys",
    ".ocx",
    ".cpl",
}
APPLICATION_NOTICE_SOURCE = "LICENSES/AGPL-3.0-historical-root.txt"
NOTICE_SOURCES = {
    APPLICATION_NOTICE_SOURCE,
    "third_party/miniz/LICENSE",
    "third_party/miniz/COMPONENT-NOTICES.txt",
    "third_party/bzip2/LICENSE",
    "third_party/xz_embedded/COPYING",
    "third_party/lzma_sdk/LICENSE",
    "third_party/lz4/LICENSE",
    "third_party/lz4/COMPONENT-NOTICES.txt",
    "third_party/zstd/LICENSE",
    "third_party/zstd/COMPONENT-NOTICES-1.txt",
    "third_party/zstd/COMPONENT-NOTICES-2.txt",
    "third_party/lhasa/COPYING.md",
    "third_party/lhasa/COMPONENT-NOTICES.txt",
    "third_party/wimlib/COPYING.GPLv3.txt",
    "third_party/wimlib/COPYING.txt",
    "third_party/wimlib/COPYING.LGPL.txt",
    "third_party/wimlib/COPYING.libdivsufsort-lite.txt",
}
ALLOWED_LICENSES = {
    "0BSD",
    "Apache-2.0",
    "BSD-2-Clause",
    "BSD-3-Clause",
    "CC0-1.0",
    "ISC",
    "MIT",
    "Zlib",
    "bzip2-1.0.6",
    "LicenseRef-Public-Domain",
    "LicenseRef-Flitz-Owner-Original",
}


class AdmissionError(ValueError):
    """The candidate is not admitted; never produce a partial package result."""


def need(test: bool, reason: str) -> None:
    if not test:
        raise AdmissionError(reason)


def closed(value: object, names: set[str], reason: str) -> dict:
    need(type(value) is dict and set(value) == names, reason)
    return value


def bounded_text(value: object, maximum: int, reason: str) -> str:
    need(type(value) is str and 0 < len(value) <= maximum and value == value.strip(), reason)
    need(all(32 <= ord(ch) <= 126 for ch in value), reason)
    return value


def digest(value: object, reason: str) -> str:
    need(type(value) is str and SHA.fullmatch(value) is not None, reason)
    return value


def exact_int(value: object, lower: int, upper: int, reason: str) -> int:
    need(type(value) is int and lower <= value <= upper, reason)
    return value


def strict_json(data: bytes, limit: int = MAX_CONTROL) -> object:
    need(type(data) is bytes and 0 < len(data) <= limit, "JSON extent")

    def pairs(items: list[tuple[str, object]]) -> dict:
        value: dict = {}
        for key, item in items:
            need(key not in value, "duplicate JSON key")
            value[key] = item
        return value

    def reject_number(_text: str) -> None:
        raise AdmissionError("noninteger JSON number")

    try:
        return json.loads(
            data.decode("utf-8"), object_pairs_hook=pairs, parse_float=reject_number, parse_constant=reject_number
        )
    except AdmissionError:
        raise
    except (ValueError, RecursionError) as error:
        raise AdmissionError("invalid bounded JSON") from error


def json_bytes(value: object) -> bytes:
    return (
        json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False) + "\n"
    ).encode()


def stamp(info: os.stat_result) -> tuple:
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
        getattr(info, "st_file_attributes", 0),
    )


def require_opened_stamp(observed: tuple, expected: tuple) -> None:
    # Preserve the exact comparison; a finite field mask explains only refusal.
    if observed != expected:
        need(len(observed) == len(expected) == 8, "opened file changed")
        mask = 0
        for ordinal in range(8):
            if observed[ordinal] != expected[ordinal]:
                mask |= 1 << ordinal
        raise AdmissionError(f"opened file changed (stamp field mask 0x{mask:02x})")


def windows_file_views(
    name: str,
    named: tuple,
    held: tuple,
    named_birth: int,
    held_birth: int,
    reason: str,
    *,
    after_write: bool = False,
) -> None:
    # CPython Windows path stat adds executable suffix bits and reports birth
    # time as ctime; descriptor stat reports actual metadata change time.
    # Compare every common field and the exact two-view projections instead
    # of accepting an arbitrary subset of either stat result.
    need(
        type(named) is tuple
        and type(held) is tuple
        and len(named) == len(held) == 8
        and all(type(value) is int for value in named + held)
        and type(after_write) is bool,
        reason,
    )
    need(type(name) is str and name and not name.endswith((" ", ".")), reason)
    need(
        named[0] == held[0] > 0
        and named[1] == held[1] > 0
        and named[3] == held[3] == 1
        and named[4] == held[4] >= 0
        and named[7] == held[7]
        and not held[7] & (getattr(stat, "FILE_ATTRIBUTE_DIRECTORY", 0x10) | 0x400),
        reason,
    )
    base_mode = stat.S_IFREG | (0o444 if held[7] & getattr(stat, "FILE_ATTRIBUTE_READONLY", 1) else 0o666)
    extension = name[-4:]
    executable = extension.isascii() and extension.lower() in {".exe", ".bat", ".cmd", ".com"}
    named_mode = base_mode | (0o111 if executable else 0)
    need(held[2] == base_mode and named[2] == named_mode, reason)
    need(
        type(named_birth) is int
        and type(held_birth) is int
        and named_birth == held_birth > 0
        and named[6] == named_birth
        and held[6] > 0,
        reason,
    )
    # Only the existing newly written/closed output witness permits timestamp
    # finalization. Every read relation below requires exact last-write time.
    need(after_write or named[5] == held[5], reason)


def windows_birthtime(info: os.stat_result, reason: str) -> int:
    value = getattr(info, "st_birthtime_ns", None)
    need(type(value) is int and value > 0, reason)
    return value


def read_file_views(path: Path, named: os.stat_result, held: os.stat_result, reason: str) -> tuple:
    named_mark, held_mark = stamp(named), stamp(held)
    birth = None
    if os.name == "nt":
        birth = windows_birthtime(held, reason)
        windows_file_views(path.name, named_mark, held_mark, windows_birthtime(named, reason), birth, reason)
    elif reason == "opened file changed":
        require_opened_stamp(held_mark, named_mark)
    else:
        need(held_mark == named_mark, reason)
    return held_mark, birth


def require_repeat_stamp(
    observed: tuple, expected: tuple, observed_birth: int | None, expected_birth: int | None, reason: str
) -> None:
    need(observed == expected and observed_birth == expected_birth, reason)


def repeat_file_view(info: os.stat_result, expected: tuple, birth: int | None, reason: str) -> None:
    if birth is not None:
        ordinary(info, False)
    observed_birth = windows_birthtime(info, reason) if birth is not None else None
    require_repeat_stamp(stamp(info), expected, observed_birth, birth, reason)


def closed_write_view(path: Path, named: os.stat_result, held: os.stat_result, extent: int, reason: str) -> tuple:
    named_mark, held_mark = stamp(named), stamp(held)
    if os.name == "nt":
        windows_file_views(
            path.name,
            named_mark,
            held_mark,
            windows_birthtime(named, reason),
            windows_birthtime(held, reason),
            reason,
            after_write=True,
        )
    else:
        need(named_mark[:5] == held_mark[:5], reason)
    need(named_mark[4] == extent, reason)
    return named_mark


def ordinary(info: os.stat_result, directory: bool) -> None:
    reparse = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)
    need(not getattr(info, "st_file_attributes", 0) & reparse, "reparse point")
    if directory:
        need(stat.S_ISDIR(info.st_mode), "non-directory ancestor")
    else:
        need(stat.S_ISREG(info.st_mode) and info.st_nlink == 1, "non-regular or hard-linked file")


def canonical(path: Path, directory: bool) -> Path:
    need(path.is_absolute() and path.resolve(strict=True) == path, "noncanonical absolute input")
    for parent in path.parents:
        ordinary(parent.lstat(), True)
    ordinary(path.lstat(), directory)
    return path


def relative_name(name: object) -> str:
    value = bounded_text(name, 240, "package relative path")
    components = value.split("/")
    need(len(components) <= MAX_DEPTH and all(0 < len(part) <= 120 for part in components), "path depth or extent")
    for part in components:
        need(
            part not in {".", ".."}
            and part == part.strip()
            and not part.endswith(".")
            and not any(ch in part for ch in '\\<>:"|?*%')
            and part.split(".", 1)[0].rstrip().upper() not in RESERVED,
            "unsafe Windows package path",
        )
    need(all(part.casefold() not in GENERATED for part in components), "reserved generated package path")
    return value


def stable_read(path: Path, expected: tuple, limit: int, capture: int = 0) -> tuple[str, bytes]:
    before = path.lstat()
    ordinary(before, False)
    need(stamp(before) == expected and 0 <= before.st_size <= limit, "file identity or extent")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0) | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags)
    with os.fdopen(fd, "rb") as stream:
        opened = os.fstat(stream.fileno())
        ordinary(opened, False)
        held_mark, birth = read_file_views(path, before, opened, "opened file changed")
        remaining = before.st_size
        checksum = hashlib.sha256()
        head = bytearray()
        while remaining:
            block = stream.read(min(CHUNK, remaining))
            need(0 < len(block) <= remaining, "short package read")
            checksum.update(block)
            if len(head) < capture:
                head.extend(block[: capture - len(head)])
            remaining -= len(block)
        need(stream.read(1) == b"", "package file grew")
        repeat_file_view(os.fstat(stream.fileno()), held_mark, birth, "file changed during read")
        if birth is not None:
            repeat_file_view(path.lstat(), expected, birth, "first named file changed during read")
    repeat_file_view(path.lstat(), expected, birth, "file path changed during read")
    return checksum.hexdigest(), bytes(head)


def read_control(path: Path, limit: int = MAX_CONTROL) -> bytes:
    canonical(path, False)
    info = path.lstat()
    need(info.st_size <= limit, "control file extent")
    _, data = stable_read(path, stamp(info), limit, info.st_size)
    need(len(data) == info.st_size, "control capture extent")
    return data


def scan_tree(root: Path) -> tuple[dict[str, tuple], dict[str, tuple]]:
    canonical(root, True)
    files: dict[str, tuple] = {}
    directories = {"": stamp(root.lstat())}
    aliases: set[str] = set()
    work = [(root, "")]
    while work:
        directory, prefix = work.pop()
        ordinary(directory.lstat(), True)
        need(stamp(directory.lstat()) == directories[prefix], "directory changed")
        with os.scandir(directory) as entries:
            for entry in entries:
                name = relative_name(prefix + ("/" if prefix else "") + entry.name)
                key = name.casefold()
                need(key not in aliases and len(aliases) < MAX_ENTRIES, "package alias or entry cap")
                aliases.add(key)
                path = directory / entry.name
                info = path.lstat()
                if stat.S_ISDIR(info.st_mode):
                    ordinary(info, True)
                    directories[name] = stamp(info)
                    work.append((path, name))
                else:
                    ordinary(info, False)
                    files[name] = stamp(info)
        need(stamp(directory.lstat()) == directories[prefix], "directory changed during enumeration")
    implied = {""}
    for name in files:
        parts = name.split("/")
        implied.update("/".join(parts[:index]) for index in range(1, len(parts)))
    need(set(directories) == implied, "empty package directory is not a payload role")
    need(files and sum(info[4] for info in files.values()) <= MAX_TOTAL, "package aggregate extent")
    need(all(0 <= info[4] <= MAX_FILE for info in files.values()), "package member extent")
    return files, directories


def inventory_rows(value: object) -> dict[str, dict]:
    obj = closed(value, {"schema", "product", "scope", "files", "total_bytes"}, "inventory schema")
    need(
        obj["schema"] == "flitz-msix-inventory/1"
        and obj["product"] == PRODUCT
        and obj["scope"] == "OBSERVED_PREPACKAGE_ONLY",
        "inventory identity",
    )
    need(type(obj["files"]) is list and 0 < len(obj["files"]) <= MAX_ENTRIES, "inventory roster")
    result: dict[str, dict] = {}
    aliases: set[str] = set()
    total = 0
    for item in obj["files"]:
        row = closed(item, {"path", "bytes", "sha256"}, "inventory row")
        name = relative_name(row["path"])
        need(name.casefold() not in aliases, "inventory path alias")
        aliases.add(name.casefold())
        total += exact_int(row["bytes"], 0, MAX_FILE, "inventory member extent")
        need(total <= MAX_TOTAL, "inventory total")
        result[name] = {"path": name, "bytes": row["bytes"], "sha256": digest(row["sha256"], "inventory digest")}
    need(list(result) == sorted(result), "inventory order")
    need(exact_int(obj["total_bytes"], 0, MAX_TOTAL, "inventory aggregate") == total, "inventory total differs")
    return result


def observe(root: Path, expected: object | None = None) -> tuple[dict, dict[str, bytes]]:
    files, directories = scan_tree(root)
    rows = inventory_rows(expected) if expected is not None else None
    if rows is not None:
        need(set(rows) == set(files), "missing or unexpected package files")
        need(all(rows[name]["bytes"] == files[name][4] for name in files), "package member extent differs")
    measured: list[dict] = []
    captures: dict[str, bytes] = {}
    for name in sorted(files):
        extent = files[name][4]
        # A non-binary file beginning with MZ is not silently treated as data.
        capture = min(extent, 2)
        if name in {RUNTIME, NOTICES}:
            need(0 < extent <= MAX_METADATA, "package metadata extent")
            capture = extent
        elif name in LOGOS:
            need(0 < extent <= MAX_LOGO, "logo extent")
            capture = extent
        elif Path(name).suffix.lower() in BINARY_SUFFIXES:
            capture = min(extent, 4096)
        sha, data = stable_read(root / name, files[name], extent, capture)
        if rows is not None:
            need(sha == rows[name]["sha256"], "package member digest differs")
        measured.append({"path": name, "bytes": extent, "sha256": sha})
        if capture:
            captures[name] = data
    need(scan_tree(root) == (files, directories), "package tree changed after reading")
    result = {
        "schema": "flitz-msix-inventory/1",
        "product": PRODUCT,
        "scope": "OBSERVED_PREPACKAGE_ONLY",
        "files": measured,
        "total_bytes": sum(row["bytes"] for row in measured),
    }
    return result, captures


def version(value: object, count: int, reason: str) -> tuple[int, ...]:
    text = bounded_text(value, 24, reason)
    parts = text.split(".")
    need(len(parts) == count and all(NUMBER.fullmatch(part) is not None for part in parts), reason)
    numbers = tuple(int(part) for part in parts)
    need(all(part <= 65535 for part in numbers), reason)
    return numbers


def identity(value: object) -> dict:
    row = closed(
        value,
        {
            "schema",
            "origin",
            "name",
            "publisher",
            "publisher_display_name",
            "display_name",
            "package_version",
            "min_version",
            "max_version_tested",
        },
        "identity schema",
    )
    need(row["schema"] == "flitz-msix-identity/1", "identity schema version")
    need(row["origin"] in ("partner-center", "synthetic-test"), "explicit identity origin")
    name = bounded_text(row["name"], 50, "identity name")
    need(
        NAME.fullmatch(name) is not None and not name.startswith(".") and not name.endswith(".") and ".." not in name,
        "identity name",
    )
    publisher = bounded_text(row["publisher"], 1024, "publisher identity")
    need(publisher.startswith("CN=") and len(publisher) > 3, "publisher identity must be explicit CN")
    # Do not synthesize, reorder, normalize or assert X.500 authority.
    need("311729368913984317654407730594956997722" not in publisher, "unsigned identity marker forbidden")
    for field in ("publisher_display_name", "display_name"):
        text = bounded_text(row[field], 128, field)
        need("|" not in text and text.casefold() != "all", "manifest display text")
    need(row["package_version"] == PRODUCT_VERSION, "existing product version is fixed; no release or remap")
    numbers = version(row["package_version"], 3, "existing product numeric version")
    minimum = version(row["min_version"], 4, "minimum Windows version")
    tested = version(row["max_version_tested"], 4, "maximum tested Windows version")
    need(
        minimum >= (10, 0, 22000, 0) and tested >= minimum and minimum[:2] == tested[:2] == (10, 0),
        "Windows 11 version interval",
    )
    return dict(row, manifest_version=".".join(str(part) for part in (*numbers, 0)))


def store_policy(value: object) -> dict:
    row = closed(
        value,
        {"schema", "kind", "version_rule", "binary_components", "wim_compatibility", "host_prerequisites"},
        "readiness policy schema",
    )
    need(row["schema"] == "flitz-msix-readiness/1", "readiness policy schema version")
    need(
        (row["kind"] == "uwp" and row["version_rule"] == "uwp-major-nonzero-revision-zero")
        or (row["kind"] == "desktop-packed" and row["version_rule"] == "desktop-unassessed"),
        "separately reviewed Store version policy required",
    )
    need(
        type(row["binary_components"]) is list and len(row["binary_components"]) <= MAX_ENTRIES, "binary policy roster"
    )
    need(type(row["host_prerequisites"]) is list and len(row["host_prerequisites"]) <= 8, "host policy roster")
    wim = closed(row["wim_compatibility"], {"backend", "parity_receipt_sha256"}, "WIM compatibility policy")
    # Keep the existing feature surface visible. A claimed receipt must be
    # independently qualified before shipping; neither this digest nor missing DLLs prove replacement.
    if wim["backend"] == "unassessed":
        need(wim["parity_receipt_sha256"] is None, "unassessed WIM replacement has no parity receipt")
    else:
        need(wim["backend"] in ("first-party-original", "windows-inbox"), "compatible WIM replacement required")
        digest(wim["parity_receipt_sha256"], "WIM compatibility parity evidence")
    return row


def version_hold(who: dict, policy: dict) -> str:
    major, *_, revision = version(who["manifest_version"], 4, "manifest identity version")
    if policy["kind"] == "uwp":
        return "UWP_VERSION_RULE_HOLD" if major == 0 or revision != 0 else "UWP_VERSION_RULE_ONLY_PASSED"
    return "DESKTOP_STORE_VERSION_RULE_UNASSESSED"


def render_manifest(who: dict) -> bytes:
    ET.register_namespace("", FOUNDATION)
    ET.register_namespace("uap", UAP)
    ET.register_namespace("uap3", UAP3)
    ET.register_namespace("uap10", UAP10)
    ET.register_namespace("desktop", DESKTOP)
    ET.register_namespace("rescap", RESCAP)

    def tag(local: str, ns: str = FOUNDATION) -> str:
        return f"{{{ns}}}{local}"

    package = ET.Element(tag("Package"), {"IgnorableNamespaces": "uap uap3 uap10 desktop rescap"})
    ET.SubElement(
        package,
        tag("Identity"),
        {
            "Name": who["name"],
            "Publisher": who["publisher"],
            "Version": who["manifest_version"],
            "ProcessorArchitecture": "x64",
        },
    )
    props = ET.SubElement(package, tag("Properties"))
    for name, value in (
        ("DisplayName", who["display_name"]),
        ("PublisherDisplayName", who["publisher_display_name"]),
        ("Description", "FlitzZip archive application"),
        ("Logo", "resources\\brand\\msix\\StoreLogo.png"),
    ):
        ET.SubElement(props, tag(name)).text = value
    resources = ET.SubElement(package, tag("Resources"))
    ET.SubElement(resources, tag("Resource"), {"Language": "en-us"})
    dependencies = ET.SubElement(package, tag("Dependencies"))
    ET.SubElement(
        dependencies,
        tag("TargetDeviceFamily"),
        {"Name": "Windows.Desktop", "MinVersion": who["min_version"], "MaxVersionTested": who["max_version_tested"]},
    )
    capabilities = ET.SubElement(package, tag("Capabilities"))
    ET.SubElement(capabilities, tag("Capability", RESCAP), {"Name": "runFullTrust"})
    applications = ET.SubElement(package, tag("Applications"))
    app = ET.SubElement(
        applications,
        tag("Application"),
        {
            "Id": APP_ID,
            "Executable": "bin\\FlitzZip.exe",
            tag("RuntimeBehavior", UAP10): "packagedClassicApp",
            tag("TrustLevel", UAP10): "mediumIL",
        },
    )
    ET.SubElement(
        app,
        tag("VisualElements", UAP),
        {
            "DisplayName": who["display_name"],
            "Description": "FlitzZip archive application",
            "BackgroundColor": "transparent",
            "Square150x150Logo": "resources\\brand\\msix\\Square150x150Logo.png",
            "Square44x44Logo": "resources\\brand\\msix\\Square44x44Logo.png",
        },
    )
    # A separate desktop extension targets the already required CLI binary.
    # This declares a package alias; no registry write or activation occurs.
    extensions = ET.SubElement(app, tag("Extensions"))
    cli = ET.SubElement(
        extensions,
        tag("Extension", UAP3),
        {
            "Category": "windows.appExecutionAlias",
            "Executable": CLI.replace("/", "\\"),
            "EntryPoint": "Windows.FullTrustApplication",
        },
    )
    alias = ET.SubElement(cli, tag("AppExecutionAlias", UAP3))
    ET.SubElement(alias, tag("ExecutionAlias", DESKTOP), {"Alias": CLI.rsplit("/", 1)[-1]})
    ET.indent(package, space="  ")
    return ET.tostring(package, encoding="utf-8", xml_declaration=True) + b"\n"


def png_geometry(data: bytes, size: int) -> None:
    need(data.startswith(b"\x89PNG\r\n\x1a\n"), "PNG signature")
    offset = 8
    first = True
    seen_data = False
    while offset < len(data):
        need(len(data) - offset >= 12, "PNG chunk header")
        extent, kind = struct.unpack_from(">I4s", data, offset)
        need(extent <= len(data) - offset - 12, "PNG chunk extent")
        body = data[offset + 8 : offset + 8 + extent]
        checksum = struct.unpack_from(">I", data, offset + 8 + extent)[0]
        need(zlib.crc32(kind + body) == checksum, "PNG chunk checksum")
        offset += extent + 12
        if first:
            need(kind == b"IHDR" and extent == 13, "PNG first IHDR")
            width, height, depth, color, compression, filtering, interlace = struct.unpack(">IIBBBBB", body)
            need(
                width == height == size
                and depth == 8
                and color in (2, 6)
                and compression == filtering == interlace == 0,
                "PNG required base geometry",
            )
            first = False
        elif kind == b"IDAT":
            need(extent > 0, "PNG empty image data")
            seen_data = True
        elif kind == b"IEND":
            need(extent == 0 and seen_data and offset == len(data), "PNG terminal extent")
            return
        else:
            need(kind in (b"sRGB", b"gAMA", b"pHYs", b"cHRM"), "PNG unsupported chunk")
    raise AdmissionError("PNG missing terminal chunk")


def pe_geometry(data: bytes, suffix: str) -> None:
    need(len(data) >= 64 and data[:2] == b"MZ", "PE DOS header")
    offset = struct.unpack_from("<I", data, 60)[0]
    need(64 <= offset <= len(data) - 26 and data[offset : offset + 4] == b"PE\0\0", "PE header position")
    machine, sections = struct.unpack_from("<HH", data, offset + 4)
    optional, characteristics = struct.unpack_from("<HH", data, offset + 20)
    need(machine == 0x8664 and 0 < sections <= 96 and optional >= 112, "PE x64 geometry")
    need(offset + 24 + optional + 40 * sections <= len(data), "PE header capture extent")
    need(struct.unpack_from("<H", data, offset + 24)[0] == 0x20B and characteristics & 2 != 0, "PE image type")
    need(bool(characteristics & 0x2000) == (suffix == ".dll"), "PE DLL/executable type")


def runtime_identity(rows: dict[str, dict], captures: dict[str, bytes], who: dict, policy: dict) -> None:
    value = closed(
        strict_json(captures[RUNTIME], MAX_METADATA),
        {"product", "package_version", "platform", "gpu_backend", "packaged_runtime_files", "host_prerequisites"},
        "runtime manifest schema",
    )
    need(value["product"] == PRODUCT and value["platform"] == "windows-x64", "runtime product/platform")
    need(value["package_version"] == who["package_version"], "runtime existing version differs")
    gpu = closed(value["gpu_backend"], {"vendor", "api", "enabled", "arch"}, "runtime GPU schema")
    need(gpu["vendor"] == "AMD" and gpu["api"] == "HIP" and type(gpu["enabled"]) is bool, "runtime GPU identity")
    arch = bounded_text(gpu["arch"], 256, "runtime GPU architecture")
    if gpu["enabled"]:
        targets = arch.split(",")
        need(
            len(targets) <= 16
            and len(set(targets)) == len(targets)
            and all(re.fullmatch(r"gfx[0-9a-z]+", target) for target in targets),
            "runtime GPU target roster",
        )
    files = value["packaged_runtime_files"]
    need(type(files) is list and 0 < len(files) <= 32, "runtime roster")
    found: set[str] = set()
    for item in files:
        need(
            type(item) is dict
            and set(item)
            in (
                {"name", "version", "sha256", "source_package_sha256", "reason"},
                {"name", "version", "sha256", "source_kind", "reason"},
            ),
            "runtime file schema",
        )
        name = relative_name(item["name"])
        need("/" not in name and name.lower().endswith(".dll") and name.casefold() not in found, "runtime file name")
        found.add(name.casefold())
        path = "bin/" + name
        need(
            path in rows and digest(item["sha256"], "runtime digest") == rows[path]["sha256"],
            "runtime file digest differs",
        )
        bounded_text(item["version"], 128, "runtime file version")
        bounded_text(item["reason"], 512, "runtime file reason")
        if "source_package_sha256" in item:
            digest(item["source_package_sha256"], "runtime source package digest")
        else:
            need(item["source_kind"] == "first-party-native", "runtime source kind")
    actual_dlls = {name[4:].casefold() for name in rows if name.startswith("bin/") and name.lower().endswith(".dll")}
    need("libzstd.dll" in found and found == actual_dlls, "runtime DLL roster differs")
    hip = "flitzzip_hip_kernels.dll"
    need((hip in found) == gpu["enabled"], "GPU kernel module mismatch")
    prerequisites = value["host_prerequisites"]
    need(type(prerequisites) is list and len(prerequisites) == int(gpu["enabled"]), "host prerequisite roster")
    host_names: set[str] = set()
    for item in prerequisites:
        row = closed(
            item,
            {
                "name",
                "installed_by_flitzzip",
                "required_runtime_dll",
                "build_sdk_runtime_sha256",
                "build_sdk_runtime_size_bytes",
                "reason",
            },
            "host prerequisite schema",
        )
        need(row["installed_by_flitzzip"] is False, "host prerequisite must not be installed by app")
        name = relative_name(row["required_runtime_dll"])
        need(
            re.fullmatch(r"amdhip64(?:_[0-9]{1,3})?\.dll", name.casefold()) is not None
            and name.casefold() not in found,
            "host runtime identity or bundled",
        )
        host_names.add(name)
        digest(row["build_sdk_runtime_sha256"], "host build SDK digest")
        exact_int(row["build_sdk_runtime_size_bytes"], 1, MAX_FILE, "host build SDK extent")
        bounded_text(row["name"], 128, "host prerequisite name")
        bounded_text(row["reason"], 512, "host prerequisite reason")
    claimed: set[str] = set()
    for item in policy["host_prerequisites"]:
        row = closed(item, {"runtime_dll", "mandatory_fee", "rights_evidence_sha256"}, "host policy row")
        name = relative_name(row["runtime_dll"])
        need(name in host_names and name not in claimed, "host prerequisite evidence coverage")
        claimed.add(name)
        need(row["mandatory_fee"] is False, "host prerequisite fee or unassessed")
        digest(row["rights_evidence_sha256"], "host prerequisite rights evidence")
    need(claimed == host_names, "host prerequisite evidence missing")


def check_notices(rows: dict[str, dict], captures: dict[str, bytes]) -> None:
    obj = closed(strict_json(captures[NOTICES], MAX_METADATA), {"notices"}, "license notice schema")
    need(type(obj["notices"]) is list and 0 < len(obj["notices"]) <= 128, "license notice roster")
    seen: set[str] = set()
    for item in obj["notices"]:
        row = closed(item, {"title", "group", "source"}, "license notice row")
        bounded_text(row["title"], 128, "license title")
        bounded_text(row["group"], 128, "license group")
        name = relative_name(row["source"])
        need(name == APPLICATION_NOTICE_SOURCE or name.startswith("third_party/"), "license notice source path")
        need(name.casefold() not in seen, "duplicate license notice source")
        seen.add(name.casefold())
        installed = "licenses/" + name
        need(installed in rows and rows[installed]["bytes"] > 0, "license notice missing")
    need({name.casefold() for name in NOTICE_SOURCES} <= seen, "historical license notice roster changed")
    application_notice = rows["licenses/" + APPLICATION_NOTICE_SOURCE]
    need(
        rows["LICENSE"]["bytes"] == application_notice["bytes"] > 0
        and rows["LICENSE"]["sha256"] == application_notice["sha256"],
        "application notice differs",
    )


def check_components(rows: dict[str, dict], captures: dict[str, bytes], policy: dict) -> None:
    binaries = {name for name in rows if Path(name).suffix.lower() in BINARY_SUFFIXES}
    for path in rows:
        suffix = Path(path).suffix.lower()
        need(suffix not in FORBIDDEN_SUFFIXES, "non-application executable or driver")
        need(path in binaries or not captures.get(path, b"").startswith(b"MZ"), "undeclared PE-like file")
    for path in sorted(binaries):
        suffix = Path(path).suffix.lower()
        name = Path(path).name.casefold()
        need(
            path.startswith("bin/") and path.count("/") == 1 and suffix in {".exe", ".dll"},
            "non-application executable or driver",
        )
        need(suffix != ".exe" or path in (GUI, CLI), "unexpected executable")
        need(not (name.startswith("libwim") or "wimlib" in name), "active wimlib copyleft runtime forbidden")
        need(path in captures, "binary header missing")
        pe_geometry(captures[path], suffix)
    declared: set[str] = set()
    for item in policy["binary_components"]:
        row = closed(item, {"path", "sha256", "components"}, "binary policy row")
        path = relative_name(row["path"])
        need(path in binaries and path not in declared, "binary policy coverage")
        declared.add(path)
        need(digest(row["sha256"], "binary policy digest") == rows[path]["sha256"], "binary policy digest differs")
        need(type(row["components"]) is list and 0 < len(row["components"]) <= 256, "binary component roster")
        known: set[str] = set()
        for item_component in row["components"]:
            component = closed(
                item_component, {"name", "license", "mandatory_fee", "rights_evidence_sha256"}, "component policy row"
            )
            name = bounded_text(component["name"], 128, "component name")
            need(name.casefold() not in known, "duplicate component declaration")
            known.add(name.casefold())
            need(
                type(component["license"]) is str and component["license"] in ALLOWED_LICENSES,
                "forbidden or unassessed active component license",
            )
            need(
                "wimlib" not in name.casefold() and not name.casefold().startswith("libwim"),
                "active wimlib component forbidden regardless of declared license",
            )
            need(component["mandatory_fee"] is False, "component fee or unassessed")
            digest(component["rights_evidence_sha256"], "rights evidence identity")
    need(declared == binaries, "missing binary component policy")


def preview(who: dict, policy: dict) -> dict:
    return {
        "scope": "DEVELOPMENT_MANIFEST_ONLY_NO_PACKAGE",
        "product": PRODUCT,
        "package_ready": False,
        "partner_center_authority": "UNASSESSED",
        "native_schema_certification": "UNASSESSED",
        "commercial_title_and_runtime_rights": "UNASSESSED",
        "store_version_policy": version_hold(who, policy),
        "wim_compatibility": "UNASSESSED_EXTERNAL_PARITY_REQUIRED",
        "identity_origin": who["origin"],
        "manifest_xml": render_manifest(who).decode("utf-8"),
    }


def check_store_shipping_roster(rows: dict[str, dict], captures: dict[str, bytes], policy: dict) -> None:
    # Called only after the existing full component/runtime/notice checks.
    # The current historical fixed source-notice roster remains required.
    # Do not silently drop it on a claimed WIM replacement; a future reviewed
    # active-component notice disposition is separate from this path census.
    notices = closed(strict_json(captures[NOTICES], MAX_METADATA), {"notices"}, "license notice schema")
    sources = {
        relative_name(closed(item, {"title", "group", "source"}, "license notice row")["source"])
        for item in notices["notices"]
    }
    need(sources == NOTICE_SOURCES, "Store exact reviewed notice source roster differs")
    declared_binaries = {
        relative_name(closed(item, {"path", "sha256", "components"}, "binary policy row")["path"])
        for item in policy["binary_components"]
    }
    allowed = STORE_REQUIRED | declared_binaries | {"licenses/" + name for name in sources}
    need(set(rows) == allowed, "Store exact shipping payload roster differs")


def validate(root: Path, expected: object, who: dict, policy: dict, *, store_roster: bool = False) -> dict:
    need(policy["kind"] == "desktop-packed", "packaged classic application policy required")
    measured, captures = observe(root, expected)
    rows = inventory_rows(measured)
    required = STORE_REQUIRED if store_roster else REQUIRED
    need(set(rows) >= required, "required installed application or logo missing")
    # Refuse known forbidden active runtime before any candidate manifest is returned.
    check_components(rows, captures, policy)
    runtime_identity(rows, captures, who, policy)
    need(policy["wim_compatibility"]["backend"] != "unassessed", "WIM compatibility replacement evidence missing")
    check_notices(rows, captures)
    if store_roster:
        check_store_shipping_roster(rows, captures, policy)
    for path, size in LOGOS.items():
        png_geometry(captures[path], size)
    result = preview(who, policy)
    result["scope"] = "MATCHED_PRIVATE_DEVELOPMENT_INVENTORY_ONLY"
    if store_roster:
        result.update(
            scope="MATCHED_EXACT_STORE_PAYLOAD_ROSTER_ONLY",
            store_shipping_roster="EXACT_PATHS_AND_OBSERVED_BYTES",
            source_document_provenance="UNASSESSED_EXTERNAL_SOURCE_JOIN_REQUIRED",
            real_brand_png_provenance="UNASSESSED_EXTERNAL_SOURCE_AND_RIGHTS_REQUIRED",
            whole_linkage="UNASSESSED_EXTERNAL_SAME_LINK_AND_RUNTIME_CLOSURE_REQUIRED",
            active_component_notice_disposition="UNASSESSED_EXTERNAL_RIGHTS_REVIEW_REQUIRED",
            package_ready=False,
        )
    result["inventory_sha256"] = hashlib.sha256(json_bytes(measured)).hexdigest()
    result["file_count"] = len(rows)
    result["total_bytes"] = measured["total_bytes"]
    return result


def projection_directory_mark(path: Path) -> tuple:
    canonical(path, True)
    info = path.lstat()
    ordinary(info, True)
    # Directory size, timestamp and link count change when we add children.
    # This is an ordinary path/stat engineering check, not a Windows ACL or
    # native handle-based directory exclusion proof against another writer.
    return (info.st_dev, info.st_ino, info.st_mode, getattr(info, "st_file_attributes", 0))


def projection_directory_repeat(path: Path, expected: tuple) -> None:
    need(projection_directory_mark(path) == expected, "projection directory changed")


def projection_absent(path: Path) -> None:
    try:
        path.lstat()
    except FileNotFoundError:
        return
    raise AdmissionError("projection output must be absent")


def projection_copy_member(source: Path, destination: Path, source_stamp: tuple, row: dict) -> tuple:
    canonical(source, False)
    source_info = source.lstat()
    ordinary(source_info, False)
    need(stamp(source_info) == source_stamp and source_info.st_size == row["bytes"], "projection source identity")
    read_flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
    binary = getattr(os, "O_BINARY", 0)
    read_fd = os.open(source, read_flags | binary)
    with os.fdopen(read_fd, "rb") as source_stream:
        opened = os.fstat(source_stream.fileno())
        ordinary(opened, False)
        held_mark, birth = read_file_views(source, source_info, opened, "projection opened source identity")
        projection_absent(destination)
        flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0) | binary
        write_fd = os.open(destination, flags, 0o600)
        with os.fdopen(write_fd, "wb") as target_stream:
            target_info = os.fstat(target_stream.fileno())
            ordinary(target_info, False)
            need(
                target_info.st_size == 0 and (target_info.st_dev, target_info.st_ino) != (opened.st_dev, opened.st_ino),
                "projection source alias",
            )
            remaining = row["bytes"]
            checksum = hashlib.sha256()
            while remaining:
                block = source_stream.read(min(CHUNK, remaining))
                need(0 < len(block) <= remaining, "projection short source read")
                need(target_stream.write(block) == len(block), "projection short output write")
                checksum.update(block)
                remaining -= len(block)
            need(source_stream.read(1) == b"", "projection source grew")
            need(checksum.hexdigest() == row["sha256"], "projection source digest differs")
            repeat_file_view(os.fstat(source_stream.fileno()), held_mark, birth, "projection source changed")
            if birth is not None:
                repeat_file_view(source.lstat(), source_stamp, birth, "projection first named source changed")
            target_stream.flush()
            os.fsync(target_stream.fileno())
            target_held = os.fstat(target_stream.fileno())
        repeat_file_view(source.lstat(), source_stamp, birth, "projection source path changed")
    final = destination.lstat()
    ordinary(final, False)
    # Windows may finalize timestamps on close. The exact two-view identity
    # relation and extent still hold; repeat every mark/body from the closed path.
    final_mark = closed_write_view(destination, final, target_held, row["bytes"], "projection output identity")
    checksum, _ = stable_read(destination, final_mark, row["bytes"])
    need(checksum == row["sha256"], "projection output digest differs")
    return final_mark


def projection_write_manifest(path: Path, body: bytes) -> tuple[dict, tuple]:
    projection_absent(path)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags, 0o600)
    with os.fdopen(fd, "wb") as stream:
        ordinary(os.fstat(stream.fileno()), False)
        need(stream.write(body) == len(body), "projection short manifest write")
        stream.flush()
        os.fsync(stream.fileno())
        held = os.fstat(stream.fileno())
    final = path.lstat()
    ordinary(final, False)
    final_mark = closed_write_view(path, final, held, len(body), "projection manifest identity")
    checksum, repeated = stable_read(path, final_mark, MAX_METADATA, len(body))
    need(repeated == body and checksum == hashlib.sha256(body).hexdigest(), "projection manifest changed")
    return {"bytes": len(body), "sha256": checksum}, final_mark


def project_store_stage(root: Path, expected: object, who: dict, policy: dict, output: Path) -> dict:
    # Validate the ENTIRE engineering input first. In particular no executable
    # or forbidden active runtime may be made invisible by selecting a subset.
    admission = validate(root, expected, who, policy)
    need(not admission["package_ready"], "unexpected package readiness")
    measured, captures = observe(root, expected)
    files, directories = scan_tree(root)
    rows = inventory_rows(measured)
    need(set(rows) == set(files), "projection source roster differs")
    need(all(rows[name]["bytes"] == files[name][4] for name in rows), "projection source extent")
    notice_rows = strict_json(captures[NOTICES], MAX_METADATA)["notices"]
    sources = {relative_name(row["source"]) for row in notice_rows}
    binaries = {relative_name(row["path"]) for row in policy["binary_components"]}
    selected = STORE_REQUIRED | binaries | {"licenses/" + name for name in sources}
    need(selected <= set(rows), "Store projection required payload missing")
    projected_rows = {name: rows[name] for name in sorted(selected)}
    check_store_shipping_roster(projected_rows, captures, policy)
    need(who["origin"] == "synthetic-test", "real Store projection rights and native custody unassessed")
    # The generated manifest is a sibling, not a payload member. This keeps
    # the existing reserved-name and whole-payload validation unchanged.
    manifest = render_manifest(who)
    need(0 < len(manifest) <= MAX_METADATA, "projection manifest extent")
    root = canonical(root, True)
    need(output.is_absolute() and output.parent.resolve(strict=True) == output.parent, "projection output path")
    need(
        re.fullmatch(r"flitz-store-stage-[A-Za-z0-9_-]{1,48}", output.name) is not None
        and not output.is_relative_to(root)
        and not root.is_relative_to(output),
        "projection output role or overlap",
    )
    parent_mark = projection_directory_mark(output.parent)
    projection_absent(output)
    # Exclusive fresh stage only. Never delete or overwrite a prior stage,
    # including a partial failed stage. No package tool or generated appx is run.
    output.mkdir(mode=0o700)
    output_mark = projection_directory_mark(output)
    projection_directory_repeat(output.parent, parent_mark)
    payload = output / "payload"
    payload.mkdir(mode=0o700)
    marks = {"": projection_directory_mark(payload)}
    paths: set[str] = set()
    for name in selected:
        parts = name.split("/")
        paths.update("/".join(parts[:index]) for index in range(1, len(parts)))
    for name in sorted(paths, key=lambda value: (value.count("/"), value)):
        parent = name.rpartition("/")[0]
        projection_directory_repeat(payload / parent, marks[parent])
        path = payload / name
        projection_absent(path)
        path.mkdir(mode=0o700)
        marks[name] = projection_directory_mark(path)
        projection_directory_repeat(payload / parent, marks[parent])
    output_stamps: dict[str, tuple] = {}
    for name, row in projected_rows.items():
        parent = name.rpartition("/")[0]
        projection_directory_repeat(output, output_mark)
        projection_directory_repeat(payload / parent, marks[parent])
        output_stamps[name] = projection_copy_member(root / name, payload / name, files[name], row)
        projection_directory_repeat(payload / parent, marks[parent])
    for name, mark in marks.items():
        projection_directory_repeat(payload / name, mark)
    payload_custody = scan_tree(payload)
    need(
        payload_custody[0] == output_stamps and set(payload_custody[1]) == set(marks),
        "projection output member identity changed",
    )
    # Full source readback, not only selected members. A changed unselected
    # engineering file also invalidates the source-bound derivation.
    repeated, _ = observe(root, expected)
    need(repeated == measured and scan_tree(root) == (files, directories), "projection source changed during copy")
    projected = {
        "schema": "flitz-msix-inventory/1",
        "product": PRODUCT,
        "scope": "OBSERVED_PREPACKAGE_ONLY",
        "files": list(projected_rows.values()),
        "total_bytes": sum(row["bytes"] for row in projected_rows.values()),
    }
    result = validate(payload, projected, who, policy, store_roster=True)
    need(
        result["scope"] == "MATCHED_EXACT_STORE_PAYLOAD_ROSTER_ONLY" and not result["package_ready"],
        "projection payload validation differs",
    )
    projection_directory_repeat(output, output_mark)
    manifest_path = output / "AppxManifest.xml"
    need(scan_tree(payload) == payload_custody, "projection output member identity changed")
    manifest_pin, manifest_mark = projection_write_manifest(manifest_path, manifest)
    projection_directory_repeat(output, output_mark)
    projection_directory_repeat(output.parent, parent_mark)
    with os.scandir(output) as entries:
        names = []
        for entry in entries:
            need(len(names) < 2, "projection output roster differs")
            names.append(entry.name)
    need(set(names) == {"payload", "AppxManifest.xml"}, "projection output roster differs")
    need(scan_tree(root) == (files, directories), "projection source changed after manifest")
    need(scan_tree(payload) == payload_custody, "projection output member identity changed")
    verified, _ = observe(payload, projected)
    need(verified == projected, "projection final payload differs")
    final_sha, final_body = stable_read(manifest_path, manifest_mark, MAX_METADATA, len(manifest))
    need(final_body == manifest and final_sha == manifest_pin["sha256"], "projection final manifest differs")
    need(scan_tree(payload) == payload_custody, "projection output member identity changed")
    for name, mark in marks.items():
        projection_directory_repeat(payload / name, mark)
    projection_directory_repeat(output, output_mark)
    projection_directory_repeat(output.parent, parent_mark)
    return {
        "scope": "PRIVATE_SYNTHETIC_STORE_STAGE_ONLY",
        "source_inventory_sha256": hashlib.sha256(json_bytes(measured)).hexdigest(),
        "payload_inventory_sha256": hashlib.sha256(json_bytes(projected)).hexdigest(),
        "source_file_count": len(rows),
        "payload_file_count": len(selected),
        "excluded_nonbinary_files": len(rows) - len(selected),
        "payload_bytes": projected["total_bytes"],
        "development_manifest": manifest_pin,
        "package_ready": False,
        "commercial_title_and_runtime_rights": "UNASSESSED",
        "wim_compatibility": "UNASSESSED_EXTERNAL_PARITY_REQUIRED",
        "native_acl_and_handle_custody": "UNASSESSED",
        "store_submission": False,
        "tool_launch": False,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    subs = parser.add_subparsers(dest="action", required=True)
    scanner = subs.add_parser("inventory")
    scanner.add_argument("--root", required=True, type=Path)
    manifest = subs.add_parser("preview")
    manifest.add_argument("--identity", required=True, type=Path)
    manifest.add_argument("--policy", required=True, type=Path)
    manifest.add_argument("--xml", action="store_true", help="emit development manifest XML on stdout, not a package")
    for action in ("validate", "validate-store-roster", "project-store-stage"):
        validator = subs.add_parser(action)
        validator.add_argument("--root", required=True, type=Path)
        validator.add_argument("--inventory", required=True, type=Path)
        validator.add_argument("--identity", required=True, type=Path)
        validator.add_argument("--policy", required=True, type=Path)
        if action == "project-store-stage":
            validator.add_argument("--output", required=True, type=Path)
    args = parser.parse_args(argv)
    try:
        if args.action == "inventory":
            value, _ = observe(args.root)
        else:
            if args.action in {"validate", "validate-store-roster", "project-store-stage"}:
                root = canonical(args.root, True)
                controls = (args.identity, args.policy, args.inventory)
                need(
                    all(not canonical(path, False).is_relative_to(root) for path in controls),
                    "control inside package root",
                )
            who = identity(strict_json(read_control(args.identity)))
            policy = store_policy(strict_json(read_control(args.policy)))
            if args.action == "preview":
                value = preview(who, policy)
            elif args.action == "project-store-stage":
                value = project_store_stage(root, strict_json(read_control(args.inventory)), who, policy, args.output)
            else:
                value = validate(
                    root,
                    strict_json(read_control(args.inventory)),
                    who,
                    policy,
                    store_roster=args.action == "validate-store-roster",
                )
        if args.action == "preview" and args.xml:
            print("DEVELOPMENT MANIFEST ONLY; package readiness unassessed", file=sys.stderr)
            sys.stdout.buffer.write(value["manifest_xml"].encode("utf-8"))
        else:
            sys.stdout.buffer.write(json_bytes(value))
        return 0
    except (OSError, RuntimeError, ValueError, TypeError, KeyError) as error:
        # Keep the error diagnostic bounded, not raw user paths or document text.
        reason = str(error) if isinstance(error, AdmissionError) else type(error).__name__
        print("MSIX development admission HOLD: " + reason, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
