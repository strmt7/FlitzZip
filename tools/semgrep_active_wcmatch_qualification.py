"""Pure bounded inert derivative of the exact existing active Semgrep wheel.

Development security qualification only. No path, network, extraction, import of
supplier code, install, process, scanner, publication, or activation. The caller
must independently hold both ordinary distinct source/output objects and enforce
custody, time, resource and terminal boundaries. Partial output is unadmitted.
"""

from __future__ import annotations

import base64
import csv
import hashlib
import io
import re
import struct
import zipfile
from email.parser import BytesParser
from typing import BinaryIO

MIB = 1024 * 1024
CAP = 512 * MIB
MEMBER_CAP = 4096
CENTRAL_CAP = MEMBER_CAP * (46 + 1024)
BLOCK = 65536
METADATA_CAP = 2 * MIB
WHEEL_CAP = BLOCK
RECORD_CAP = 2 * MIB
PUBLISHER_NOTICE_BYTES = 26526
PUBLISHER_NOTICE_SHA256 = "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331"
ACTIVE_VERSION = "1.185.0+flitzzip.security1"
CANDIDATE_VERSION = "1.185.0+flitzzip.security5"
ACTIVE_SHA = "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
TARGET_PYTHON = "3.14.8"
OLD_PYTHON = ">=3.10"
NEW_PYTHON = "==" + TARGET_PYTHON
OLD_REQUIREMENT = "wcmatch~=8.3"
NEW_REQUIREMENT = "wcmatch==13.0.2"
BRACEX = "3.4"
PLATFORM = "manylinux_2_34_x86_64"
OLD_TAGS = frozenset(f"{kind}{minor}-none-{PLATFORM}" for kind in ("cp", "py") for minor in range(310, 315))
NEW_TAG = "cp314-none-" + PLATFORM
ACTIVE_INFO = f"semgrep-{ACTIVE_VERSION}.dist-info/"
NEW_INFO = f"semgrep-{CANDIDATE_VERSION}.dist-info/"
ACTIVE_DATA = "semgrep-1.185.0.data/purelib/semgrep/"
NEW_DATA = f"semgrep-{CANDIDATE_VERSION}.data/purelib/semgrep/"
ACTIVE_SEMDEP = "semgrep-1.185.0.data/purelib/semdep/"
NEW_SEMDEP = f"semgrep-{CANDIDATE_VERSION}.data/purelib/semdep/"
PACKAGE_ROOTS = frozenset(("semgrep", "semdep"))
PATH_CLASSES = frozenset(
    (
        "unassessed",
        "data-shape",
        "data-scheme-purelib-semdep",
        "data-scheme-purelib-semgrep",
        "data-scheme-purelib-other",
        "data-scheme-platlib",
        "data-scheme-headers",
        "data-scheme-scripts",
        "data-scheme-data",
        "data-scheme-other",
        "data-root",
        "direct-shape",
        "info-shape",
        "path-shape",
    )
)
CANDIDATE_FILENAME = f"semgrep-{CANDIDATE_VERSION}-{NEW_TAG}.whl"
DATE = (2020, 1, 1, 0, 0, 0)
DATE_BITS = (2020 - 1980) * 512 + 32 + 1
ORDINARY = frozenset((0o100644, 0o100755))
ENGINE = "semgrep/bin/semgrep-core"
PATH_PART = re.compile(r"[A-Za-z0-9._+@-]{1,120}")


class Hold(ValueError):
    """Fixed source predicate; never include vendor body/path/exception text."""


def need(ok: bool, label: str) -> None:
    if not ok:
        raise Hold(label)


class MemberHold(Hold):
    """Finite exact normalized-member refusal, with no member name or body."""

    def __init__(self, lane: str, ordinal: int, field: int, path_class: str = "unassessed"):
        super().__init__("exact normalized member")
        self.lane = lane
        self.ordinal = ordinal
        self.field = field
        self.path_class = path_class


class NoticeHold(Hold):
    """Finite missing-notice diagnosis only; no member paths, bytes or acceptance."""

    def __init__(self, lane: str, mask: int, count: int, expression: str, license_file: str):
        super().__init__("retained notice role")
        self.lane = lane
        self.mask = mask
        self.count = count
        self.expression = expression
        self.license_file = license_file


def member_field(ok: bool, info_prefix: str, ordinal: int, field: int, path_class: str = "unassessed") -> bool:
    if not ok:
        if (
            info_prefix in (ACTIVE_INFO, NEW_INFO)
            and type(ordinal) is int
            and 0 <= ordinal < MEMBER_CAP
            and type(field) is int
            and 0 <= field <= 13
            and type(path_class) is str
            and path_class in PATH_CLASSES
            and (field == 0 or path_class == "unassessed")
        ):
            raise MemberHold("input" if info_prefix == ACTIVE_INFO else "output", ordinal, field, path_class)
        raise Hold("exact normalized member")
    return True


def file_extent(stream: BinaryIO) -> int:
    stream.seek(0, io.SEEK_END)
    extent = stream.tell()
    need(type(extent) is int and 0 <= extent <= CAP, "bounded stream extent")
    stream.seek(0)
    return extent


def stream_pin(stream: BinaryIO, extent: int) -> str:
    need(type(extent) is int and 0 < extent <= CAP and file_extent(stream) == extent, "exact pinned extent")
    digest = hashlib.sha256()
    remaining = extent
    while remaining:
        block = stream.read(min(BLOCK, remaining))
        need(type(block) is bytes and 0 < len(block) <= min(BLOCK, remaining), "bounded source read")
        digest.update(block)
        remaining -= len(block)
    need(stream.read(1) == b"" and file_extent(stream) == extent, "exact source EOF")
    return digest.hexdigest()


def data_prefix(info_prefix: str) -> str:
    if info_prefix == ACTIVE_INFO:
        return ACTIVE_DATA
    if info_prefix == NEW_INFO:
        return NEW_DATA
    return ""


def data_prefixes(info_prefix: str) -> tuple[str, ...]:
    if info_prefix == ACTIVE_INFO:
        return ACTIVE_DATA, ACTIVE_SEMDEP
    if info_prefix == NEW_INFO:
        return NEW_DATA, NEW_SEMDEP
    return ()


def package_engine(rows: dict, info_prefix: str) -> str:
    prefixes = data_prefixes(info_prefix)
    spread = any(name.startswith(prefixes) for name in rows)
    direct = any(name.split("/", 1)[0].casefold() in PACKAGE_ROOTS for name in rows)
    if spread and direct:
        return ""
    return data_prefix(info_prefix) + "bin/semgrep-core" if spread else ENGINE


def ordinary_name(name: str, info_prefix: str) -> bool:
    if type(name) is not str or not 1 <= len(name) <= 1024 or not name.isascii():
        return False
    parts = name.split("/")
    prefixes = data_prefixes(info_prefix)
    return (
        2 <= len(parts) <= 16
        and all(PATH_PART.fullmatch(x) and x not in (".", "..") and not x.endswith(".") for x in parts)
        and (parts[0].casefold() not in PACKAGE_ROOTS or parts[0] in PACKAGE_ROOTS)
        and (not parts[0].casefold().endswith(".dist-info") or name.startswith(info_prefix))
        and (not parts[0].casefold().endswith(".data") or name.startswith(prefixes))
    )


def refused_path_class(name: str, info_prefix: str) -> str:
    if type(name) is not str or not 1 <= len(name) <= 1024 or not name.isascii():
        return "path-shape"
    head = name.split("/", 1)[0].casefold()
    spread = data_prefix(info_prefix)
    if head.endswith(".data"):
        if name.startswith(data_prefixes(info_prefix)):
            return "data-shape"
        if spread and head == spread.split("/", 1)[0].casefold():
            parts = name.split("/", 3)
            if len(parts) >= 2 and parts[1] == "purelib":
                if len(parts) >= 3 and parts[2] in ("semdep", "semgrep"):
                    return "data-scheme-purelib-" + parts[2]
                return "data-scheme-purelib-other"
            if len(parts) >= 2 and parts[1] in ("platlib", "headers", "scripts", "data"):
                return "data-scheme-" + parts[1]
            return "data-scheme-other"
        return "data-root"
    if head in PACKAGE_ROOTS:
        return "direct-shape"
    if head.endswith(".dist-info"):
        return "info-shape"
    return "path-shape"


def member_name(name: str, info_prefix: str, ordinal: int) -> bool:
    if ordinary_name(name, info_prefix):
        return True
    return member_field(False, info_prefix, ordinal, 0, refused_path_class(name, info_prefix))


def read_exact(stream: BinaryIO, count: int) -> bytes:
    data = stream.read(count)
    need(type(data) is bytes and len(data) == count, "exact structural read")
    return data


def directory_geometry(stream: BinaryIO) -> tuple[int, int, int]:
    extent = file_extent(stream)
    need(extent >= 22, "ordinary no-comment wheel")
    stream.seek(extent - 22)
    sig, disk, disk_start, disk_count, count, central_len, central_at, comment = struct.unpack(
        "<4s4H2IH", read_exact(stream, 22)
    )
    need(
        sig == b"PK\x05\x06"
        and disk == disk_start == comment == 0
        and disk_count == count
        and 0 < count <= MEMBER_CAP
        and 0 < central_at < extent - 22
        and 0 < central_len <= CENTRAL_CAP
        and central_len == extent - 22 - central_at,
        "contiguous ordinary central directory",
    )
    return count, central_len, central_at


def roster(
    stream: BinaryIO, archive: zipfile.ZipFile, info_prefix: str, *, repair_notice: bool = False
) -> dict[str, zipfile.ZipInfo]:
    need(
        type(repair_notice) is bool and (not repair_notice or info_prefix == ACTIVE_INFO),
        "exact notice repair premise",
    )
    count, central_len, central_at = directory_geometry(stream)
    need(archive.comment == b"", "ordinary archive comment")
    entries = archive.infolist()
    need(len(entries) == count, "bounded central entries")
    rows: dict[str, zipfile.ZipInfo] = {}
    folded: set[str] = set()
    prefixes: dict[str, str] = {}
    total = 0
    local_at = 0
    for ordinal, row in enumerate(entries):
        name = row.filename
        mode = row.external_attr >> 16
        need(
            member_name(name, info_prefix, ordinal)
            and member_field(row.orig_filename == name, info_prefix, ordinal, 1)
            and member_field(name.casefold() not in folded, info_prefix, ordinal, 2)
            and member_field(row.create_system == 3, info_prefix, ordinal, 3)
            and member_field(mode in ORDINARY, info_prefix, ordinal, 4)
            and member_field(row.external_attr == mode << 16, info_prefix, ordinal, 5)
            and member_field(row.date_time == DATE, info_prefix, ordinal, 6)
            and member_field(row.flag_bits == 0, info_prefix, ordinal, 7)
            and member_field(row.compress_type == zipfile.ZIP_STORED, info_prefix, ordinal, 8)
            and member_field(row.compress_size == row.file_size, info_prefix, ordinal, 9)
            and member_field(not row.is_dir(), info_prefix, ordinal, 10)
            and member_field(row.extra == row.comment == b"", info_prefix, ordinal, 11)
            and member_field(0 <= row.file_size <= CAP - total, info_prefix, ordinal, 12)
            and member_field(row.header_offset == local_at, info_prefix, ordinal, 13),
            "exact normalized member",
        )
        folded.add(name.casefold())
        rows[name] = row
        parts = name.split("/")
        for i in range(1, len(parts) + 1):
            prefix = "/".join(parts[:i])
            key = prefix.casefold()
            need(prefixes.get(key, prefix) == prefix, "no case-alias member prefix")
            prefixes[key] = prefix
        need(local_at <= central_at - 30 - len(name), "bounded local header extent")
        stream.seek(local_at)
        header = struct.unpack("<4s5H3I2H", read_exact(stream, 30))
        need(
            header
            == (
                b"PK\x03\x04",
                row.extract_version,
                row.flag_bits,
                row.compress_type,
                0,
                DATE_BITS,
                row.CRC,
                row.compress_size,
                row.file_size,
                len(name),
                0,
            )
            and read_exact(stream, len(name)) == name.encode("ascii"),
            "same exact local member",
        )
        local_at += 30 + len(name) + row.file_size
        need(local_at <= central_at, "bounded local member extent")
        total += row.file_size
    need(
        local_at == central_at and list(rows) == sorted(rows) and central_len == sum(46 + len(name) for name in rows),
        "exact sorted local and central roster",
    )
    for name in rows:
        parts = name.split("/")
        need(all("/".join(parts[:i]) not in rows for i in range(1, len(parts))), "no file ancestor")
    required = {info_prefix + leaf for leaf in ("METADATA", "WHEEL", "RECORD")}
    engine = package_engine(rows, info_prefix)
    need(
        required <= rows.keys() and engine in rows and rows[engine].external_attr >> 16 == 0o100755,
        "required scanner engine and metadata roles",
    )
    has_notice = any(
        name.startswith(info_prefix) and name.rsplit("/", 1)[-1].startswith(("LICENSE", "COPYING")) for name in rows
    )
    if repair_notice:
        # Only the measured old pinned wheel may enter explicit notice addition.
        # No existing or alternate notice-like member can be replaced or ignored.
        need(not has_notice, "exact notice repair premise")
        observed = notice_refusal(archive, rows, info_prefix)
        need(
            type(observed) is NoticeHold
            and (observed.lane, observed.mask, observed.count, observed.expression, observed.license_file)
            == ("input", 0, 0, "lgpl21", "absent"),
            "exact notice repair premise",
        )
    elif not has_notice:
        raise notice_refusal(archive, rows, info_prefix)
    return rows


def notice_refusal(archive: zipfile.ZipFile, rows: dict[str, zipfile.ZipInfo], info_prefix: str) -> Hold:
    """Describe only finite notice-like location/declaration classes on a HOLD."""
    if info_prefix not in (ACTIVE_INFO, NEW_INFO):
        return Hold("retained notice role")
    lane = "input" if info_prefix == ACTIVE_INFO else "output"
    semgrep_prefix, semdep_prefix = data_prefixes(info_prefix)
    mask = count = 0
    for name in rows:
        leaf = name.rsplit("/", 1)[-1].casefold()
        if not leaf.startswith(("license", "licence", "copying", "notice", "copyright")):
            continue
        count += 1
        if name == info_prefix + "licenses/LICENSE":
            mask |= 1
        elif name.startswith(info_prefix):
            mask |= 2
        elif name.startswith((semgrep_prefix, "semgrep/")):
            mask |= 4
        elif name.startswith((semdep_prefix, "semdep/")):
            mask |= 8
        else:
            mask |= 16
    expression = license_file = "unassessed"
    try:
        # Exact already-required METADATA member only, bounded by the original
        # metadata read/parser limits. No unknown member body is opened.
        message = parsed(read_small(archive, rows[info_prefix + "METADATA"], METADATA_CAP))
        expr = message.get_all("License-Expression", [])
        legacy = message.get_all("License", [])
        declarations = message.get_all("License-File", [])
        if expr == ["LGPL-2.1-or-later"] and not legacy:
            expression = "lgpl21"
        elif not expr and legacy == ["LGPL-2.1-or-later"]:
            expression = "legacy-lgpl21"
        elif not expr and not legacy:
            expression = "absent"
        else:
            expression = "other"
        license_file = "license" if declarations == ["LICENSE"] else "other" if declarations else "absent"
    except (ValueError, KeyError, OSError, RecursionError, OverflowError, zipfile.BadZipFile):
        # The original missing-notice refusal remains terminal if the optional
        # bounded metadata diagnosis itself cannot be established.
        expression = license_file = "unassessed"
    if 0 <= mask <= 31 and 0 <= count <= MEMBER_CAP and (mask == 0) == (count == 0):
        return NoticeHold(lane, mask, count, expression, license_file)
    return Hold("retained notice role")


def digest_token(raw: bytes) -> str:
    return "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(raw).digest()).rstrip(b"=").decode("ascii")


def member_pin(archive: zipfile.ZipFile, row: zipfile.ZipInfo) -> tuple[str, int, int]:
    digest = hashlib.sha256()
    remaining = row.file_size
    with archive.open(row, "r") as stream:
        while remaining:
            block = stream.read(min(BLOCK, remaining))
            need(type(block) is bytes and 0 < len(block) <= min(BLOCK, remaining), "bounded member read")
            digest.update(block)
            remaining -= len(block)
        need(stream.read(1) == b"", "exact member EOF")
    token = "sha256=" + base64.urlsafe_b64encode(digest.digest()).rstrip(b"=").decode("ascii")
    return token, row.file_size, row.external_attr >> 16


def read_small(archive: zipfile.ZipFile, row: zipfile.ZipInfo, cap: int) -> bytes:
    need(0 < row.file_size <= cap, "bounded metadata role")
    with archive.open(row, "r") as stream:
        raw = read_exact(stream, row.file_size)
        need(stream.read(1) == b"", "exact metadata EOF")
    return raw


def canonical_record(pins: dict[str, tuple[str, int, int]], record_name: str) -> bytes:
    need(record_name not in pins and len(pins) < MEMBER_CAP, "exact RECORD self role")
    out = io.StringIO(newline="")
    writer = csv.writer(out, lineterminator="\n")
    for name, (digest, size, _mode) in sorted(pins.items()):
        writer.writerow((name, digest, size))
    writer.writerow((record_name, "", ""))
    raw = out.getvalue().encode("ascii")
    need(0 < len(raw) <= RECORD_CAP, "bounded canonical RECORD")
    return raw


def observed_pins(
    archive: zipfile.ZipFile, rows: dict[str, zipfile.ZipInfo], info_prefix: str
) -> dict[str, tuple[str, int, int]]:
    record_name = info_prefix + "RECORD"
    pins = {name: member_pin(archive, row) for name, row in rows.items() if name != record_name}
    # The existing active distribution wrote its own canonical CSV.
    raw = read_small(archive, rows[record_name], RECORD_CAP)
    need(raw == canonical_record(pins, record_name), "complete exact active RECORD")
    return pins


def parsed(raw: bytes):
    need(b"\0" not in raw, "ordinary metadata bytes")
    message = BytesParser().parsebytes(raw)
    need(not message.defects, "ordinary metadata header")
    return message


def one(message, key: str, value: str) -> None:
    need(message.get_all(key) == [value], "exact singleton metadata header")


def replace_headers(raw: bytes, substitutions: tuple[tuple[str, str], ...]) -> bytes:
    first = raw.find(b"\n")
    need(first > 0, "ordinary metadata line ending")
    newline = b"\r\n" if raw[first - 1 : first] == b"\r" else b"\n"
    head, sep, body = raw.partition(newline + newline)
    rows = head.split(newline)
    for old, new in substitutions:
        old_bytes, new_bytes = old.encode("ascii"), new.encode("ascii")
        need(rows.count(old_bytes) == 1, "unique exact metadata line")
        rows[rows.index(old_bytes)] = new_bytes
    return newline.join(rows) + sep + body


def publisher_notice_identity(raw: bytes) -> bool:
    return (
        type(raw) is bytes
        and len(raw) == PUBLISHER_NOTICE_BYTES
        and hashlib.sha256(raw).hexdigest() == PUBLISHER_NOTICE_SHA256
    )


def with_notice_declaration(raw: bytes) -> bytes:
    """Insert one PEP 639 declaration into exact Metadata-Version 2.4 headers only."""
    message = parsed(raw)
    need(message.get_all("Metadata-Version") == ["2.4"], "exact notice metadata version")
    need(
        message.get_all("License-Expression") == ["LGPL-2.1-or-later"]
        and not message.get_all("License")
        and not message.get_all("License-File"),
        "exact notice repair premise",
    )
    first = raw.find(b"\n")
    need(first > 0, "ordinary metadata line ending")
    newline = b"\r\n" if raw[first - 1 : first] == b"\r" else b"\n"
    head, sep, body = raw.partition(newline + newline)
    rows = head.split(newline)
    anchor = b"License-Expression: LGPL-2.1-or-later"
    declaration = b"License-File: LICENSE"
    need(sep == newline + newline and rows.count(anchor) == 1, "exact notice repair premise")
    position = rows.index(anchor) + 1
    rows.insert(position, declaration)
    selected = newline.join(rows) + sep + body
    updated = parsed(selected)
    need(
        updated.get_all("Metadata-Version") == ["2.4"]
        and updated.get_all("License-Expression") == ["LGPL-2.1-or-later"]
        and updated.get_all("License-File") == ["LICENSE"]
        and updated.get_all("License") is None,
        "exact notice repair premise",
    )
    need(rows.pop(position) == declaration and newline.join(rows) + sep + body == raw, "exact notice repair premise")
    return selected


def candidate_metadata(raw: bytes) -> bytes:
    old = parsed(raw)
    one(old, "Name", "semgrep")
    one(old, "Version", ACTIVE_VERSION)
    one(old, "Requires-Python", OLD_PYTHON)
    dependencies = old.get_all("Requires-Dist", [])
    need(
        [value for value in dependencies if re.match(r"(?i)^\s*wcmatch(?=[\s\[<>=!~;@]|$)", value)]
        == [OLD_REQUIREMENT],
        "exact old wcmatch requirement",
    )
    selected = replace_headers(
        raw,
        (
            ("Version: " + ACTIVE_VERSION, "Version: " + CANDIDATE_VERSION),
            ("Requires-Python: " + OLD_PYTHON, "Requires-Python: " + NEW_PYTHON),
            ("Requires-Dist: " + OLD_REQUIREMENT, "Requires-Dist: " + NEW_REQUIREMENT),
        ),
    )
    new = parsed(selected)
    one(new, "Name", "semgrep")
    one(new, "Version", CANDIDATE_VERSION)
    one(new, "Requires-Python", NEW_PYTHON)
    need(
        new.get_all("Requires-Dist", []) == [NEW_REQUIREMENT if x == OLD_REQUIREMENT else x for x in dependencies],
        "only exact dependency replacement",
    )
    return selected


def candidate_wheel(raw: bytes, *, spread: bool = False) -> bytes:
    old = parsed(raw)
    one(old, "Wheel-Version", "1.0")
    pure = old.get_all("Root-Is-Purelib")
    need(pure in (["true"], ["false"]) and (not spread or pure == ["false"]), "exact wheel install-root field")
    tags = old.get_all("Tag", [])
    need(len(tags) == len(OLD_TAGS) and set(tags) == OLD_TAGS, "exact existing tag roster")
    lines = raw.splitlines(keepends=True)
    tag_lines = [line for line in lines if line.startswith(b"Tag: ")]
    newline = b"\r\n" if tag_lines and tag_lines[0].endswith(b"\r\n") else b"\n"
    expected = {b"Tag: " + tag.encode("ascii") + newline for tag in OLD_TAGS}
    need(len(tag_lines) == len(expected) and set(tag_lines) == expected, "exact tag physical rows")
    result: list[bytes] = []
    inserted = False
    for line in lines:
        if line in expected:
            if not inserted:
                result.append(b"Tag: " + NEW_TAG.encode("ascii") + newline)
                inserted = True
        else:
            result.append(line)
    selected = b"".join(result)
    message = parsed(selected)
    one(message, "Wheel-Version", "1.0")
    need(message.get_all("Root-Is-Purelib") == pure and message.get_all("Tag") == [NEW_TAG], "exact private target tag")
    return selected


def mapped(name: str) -> str:
    if name.startswith(ACTIVE_INFO):
        return NEW_INFO + name[len(ACTIVE_INFO) :]
    if name.startswith(ACTIVE_DATA):
        return NEW_DATA + name[len(ACTIVE_DATA) :]
    if name.startswith(ACTIVE_SEMDEP):
        return NEW_SEMDEP + name[len(ACTIVE_SEMDEP) :]
    return name


def inverse_mapped(name: str) -> str:
    if name.startswith(NEW_INFO):
        return ACTIVE_INFO + name[len(NEW_INFO) :]
    if name.startswith(NEW_DATA):
        return ACTIVE_DATA + name[len(NEW_DATA) :]
    if name.startswith(NEW_SEMDEP):
        return ACTIVE_SEMDEP + name[len(NEW_SEMDEP) :]
    return name


def output_info(name: str, mode: int, size: int) -> zipfile.ZipInfo:
    item = zipfile.ZipInfo(name, DATE)
    item.create_system = 3
    item.external_attr = mode << 16
    item.compress_type = zipfile.ZIP_STORED
    item.file_size = size
    return item


def copy_member(source: zipfile.ZipFile, row: zipfile.ZipInfo, destination: BinaryIO) -> None:
    with source.open(row, "r") as incoming:
        remaining = row.file_size
        while remaining:
            block = incoming.read(min(BLOCK, remaining))
            need(type(block) is bytes and 0 < len(block) <= min(BLOCK, remaining), "bounded unchanged copy")
            need(destination.write(block) == len(block), "exact unchanged write")
            remaining -= len(block)
        need(incoming.read(1) == b"", "exact unchanged EOF")


def same_member(old: zipfile.ZipFile, a: zipfile.ZipInfo, new: zipfile.ZipFile, b: zipfile.ZipInfo) -> None:
    need(a.file_size == b.file_size and a.external_attr == b.external_attr, "unchanged member extent and mode")
    with old.open(a, "r") as left, new.open(b, "r") as right:
        remaining = a.file_size
        while remaining:
            count = min(BLOCK, remaining)
            need(read_exact(left, count) == read_exact(right, count), "unchanged member bytes")
            remaining -= count
        need(left.read(1) == right.read(1) == b"", "unchanged member EOF")


def _derive(
    source: BinaryIO, destination: BinaryIO, publisher_notice: bytes | None = None
) -> dict[str, int | str]:
    """Synthetic core only; production caller must enter derive_exact_active."""
    need(source is not destination and file_extent(destination) == 0, "fresh distinct output stream")
    repair_notice = publisher_notice is not None
    if repair_notice:
        need(publisher_notice_identity(publisher_notice), "exact publisher notice identity")
    directory_geometry(source)  # Bound the central-directory read before opening ZIP metadata.
    with zipfile.ZipFile(source, "r") as old:
        rows = roster(source, old, ACTIVE_INFO, repair_notice=repair_notice)
        before = observed_pins(old, rows, ACTIVE_INFO)
        original_engine = package_engine(rows, ACTIVE_INFO)
        old_meta, old_wheel, old_record = (ACTIVE_INFO + x for x in ("METADATA", "WHEEL", "RECORD"))
        new_record = NEW_INFO + "RECORD"
        metadata = read_small(old, rows[old_meta], METADATA_CAP)
        if repair_notice:
            metadata = with_notice_declaration(metadata)
        edited = {
            mapped(old_meta): candidate_metadata(metadata),
            mapped(old_wheel): candidate_wheel(
                read_small(old, rows[old_wheel], WHEEL_CAP), spread=original_engine != ENGINE
            ),
        }
        if repair_notice:
            selected_metadata = parsed(edited[mapped(old_meta)])
            need(
                selected_metadata.get_all("Metadata-Version") == ["2.4"]
                and selected_metadata.get_all("License-Expression") == ["LGPL-2.1-or-later"]
                and selected_metadata.get_all("License-File") == ["LICENSE"]
                and not selected_metadata.get_all("License"),
                "exact notice repair premise",
            )
        need(
            len(edited[mapped(old_meta)]) <= METADATA_CAP and len(edited[mapped(old_wheel)]) <= WHEEL_CAP,
            "bounded selected metadata",
        )
        expected: dict[str, tuple[str, int, int]] = {}
        original: dict[str, str] = {}
        for name, pin in before.items():
            target = mapped(name)
            need(
                target not in original and ordinary_name(target, NEW_INFO) and inverse_mapped(target) == name,
                "unique mapped member",
            )
            original[target] = name
            expected[target] = (digest_token(edited[target]), len(edited[target]), pin[2]) if target in edited else pin
        added: dict[str, bytes] = {}
        if repair_notice:
            added_name = NEW_INFO + "licenses/LICENSE"
            need(
                ordinary_name(added_name, NEW_INFO) and added_name not in original,
                "exact notice repair premise",
            )
            # Preserve the old file/ancestor and case-alias boundary before writing the new member.
            prefixes: dict[str, str] = {}
            for name in (*original, new_record, added_name):
                parts = name.split("/")
                for i in range(1, len(parts) + 1):
                    prefix = "/".join(parts[:i])
                    key = prefix.casefold()
                    need(prefixes.get(key, prefix) == prefix, "no case-alias member prefix")
                    prefixes[key] = prefix
            need(
                all("/".join(added_name.split("/")[:i]) not in original for i in range(1, len(added_name.split("/"))))
                and not any(name.startswith(added_name + "/") for name in original),
                "no file ancestor",
            )
            added[added_name] = publisher_notice
            expected[added_name] = (digest_token(publisher_notice), PUBLISHER_NOTICE_BYTES, 0o100644)
        need(new_record not in original and inverse_mapped(new_record) == old_record, "unique new RECORD")
        edited[new_record] = canonical_record(expected, new_record)
        record_pin = (digest_token(edited[new_record]), len(edited[new_record]), rows[old_record].external_attr >> 16)
        original[new_record] = old_record
        need(set(original.values()) == set(rows) and not set(added) & set(original), "exact selected member roster")
        complete = dict(expected)
        complete[new_record] = record_pin
        predicted = 22 + sum(76 + 2 * len(name) + size for name, (_digest, size, _mode) in complete.items())
        need(
            0 < predicted <= CAP
            and len(complete) <= 4096
            and sum(row[1] for row in complete.values()) <= CAP,
            "bounded output geometry",
        )
        with zipfile.ZipFile(destination, "w", compression=zipfile.ZIP_STORED, allowZip64=False) as out:
            for name in sorted(complete):
                _digest, size, mode = complete[name]
                with out.open(output_info(name, mode, size), "w") as stream:
                    if name in edited:
                        need(stream.write(edited[name]) == size, "exact edited metadata write")
                    elif name in added:
                        need(stream.write(added[name]) == size, "exact edited metadata write")
                    else:
                        copy_member(old, rows[original[name]], stream)
        need(file_extent(destination) == predicted, "exact output extent")
        directory_geometry(destination)
        with zipfile.ZipFile(destination, "r") as new:
            selected_rows = roster(destination, new, NEW_INFO)
            need(
                set(selected_rows) == set(complete)
                and package_engine(selected_rows, NEW_INFO) == mapped(original_engine),
                "exact selected member roster",
            )
            need(observed_pins(new, selected_rows, NEW_INFO) == expected, "exact selected RECORD and members")
            for name, pin in complete.items():
                selected = selected_rows[name]
                need(
                    selected.external_attr >> 16 == pin[2] and selected.file_size == pin[1],
                    "selected extent and unchanged mode",
                )
                if name in edited:
                    cap = RECORD_CAP if name == new_record else WHEEL_CAP if name.endswith("/WHEEL") else METADATA_CAP
                    need(read_small(new, selected, cap) == edited[name], "exact edited byte receipt")
                elif name in added:
                    payload = read_small(new, selected, PUBLISHER_NOTICE_BYTES)
                    need(
                        payload == added[name] and publisher_notice_identity(payload),
                        "exact publisher notice identity",
                    )
                else:
                    same_member(old, rows[original[name]], new, selected)
        engine = before[original_engine]
        return {
            "candidate_filename": CANDIDATE_FILENAME,
            "candidate_bytes": predicted,
            "members": len(complete),
            "unchanged_members": len(complete) - len(edited) - len(added),
            "edited_metadata_members": len(edited),
            "added_notice_members": len(added),
            "publisher_notice_bytes": PUBLISHER_NOTICE_BYTES if added else 0,
            "publisher_notice_sha256": PUBLISHER_NOTICE_SHA256 if added else "",
            "engine_bytes": engine[1],
            "engine_record_digest": engine[0],
            "engine_mode": engine[2],
        }


def derive_exact_active(
    source: BinaryIO, destination: BinaryIO, expected_extent: int, publisher_notice: bytes
) -> dict[str, int | str]:
    """Exact active identity and publisher notice gate; no caller-supplied digest or wheel selection."""
    need(stream_pin(source, expected_extent) == ACTIVE_SHA, "exact active derived wheel identity")
    need(publisher_notice_identity(publisher_notice), "exact publisher notice identity")
    receipt = _derive(source, destination, publisher_notice)
    need(stream_pin(source, expected_extent) == ACTIVE_SHA, "active input repeat")
    extent = file_extent(destination)
    digest = stream_pin(destination, extent)
    need(stream_pin(destination, extent) == digest and receipt["candidate_bytes"] == extent, "candidate full repeat")
    return dict(
        receipt,
        candidate_sha256=digest,
        source_bytes=expected_extent,
        source_sha256=ACTIVE_SHA,
        wcmatch="13.0.2",
        bracex=BRACEX,
        target_python=TARGET_PYTHON,
        supplier_execution="NO",
        install="NO",
        activation="NO",
        successor="NO",
    )
