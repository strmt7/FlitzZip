"""Original bounded PE import/manifest and private payload receipt.

This inert reader accepts already-owned bytes. It does not open a file, load
a module, resolve an API set, execute a producer, stage a directory or certify
a package. A passing relation is not Windows loader or commercial authority.
"""

from __future__ import annotations

import hashlib
import re
import struct
import xml.etree.ElementTree as ET
from dataclasses import dataclass

PE_CAP = 32 * 1024 * 1024
PAYLOAD_CAP = 64 * 1024 * 1024
TABLE_CAP = 1024 * 1024
THUNK_CAP = 16384
MANIFEST_CAP = 65536
PE_ROLES = ("bin/FlitzZip.exe", "bin/flitzzip_cli.exe", "bin/libzstd.dll")
TARGETS = (
    *PE_ROLES,
    "flitzzip-runtime-dependencies.json",
    "licenses/license-notices.json",
    "LICENSE",
    "SECURITY.md",
    "docs/cli.md",
    "docs/archive-format-support.md",
    "resources/brand/msix/StoreLogo.png",
    "resources/brand/msix/Square44x44Logo.png",
    "resources/brand/msix/Square150x150Logo.png",
    "licenses/LICENSES/AGPL-3.0-historical-root.txt",
    "licenses/third_party/miniz/LICENSE",
    "licenses/third_party/miniz/COMPONENT-NOTICES.txt",
    "licenses/third_party/bzip2/LICENSE",
    "licenses/third_party/xz_embedded/COPYING",
    "licenses/third_party/lzma_sdk/LICENSE",
    "licenses/third_party/lz4/LICENSE",
    "licenses/third_party/lz4/COMPONENT-NOTICES.txt",
    "licenses/third_party/zstd/LICENSE",
    "licenses/third_party/zstd/COMPONENT-NOTICES-1.txt",
    "licenses/third_party/zstd/COMPONENT-NOTICES-2.txt",
    "licenses/third_party/lhasa/COPYING.md",
    "licenses/third_party/lhasa/COMPONENT-NOTICES.txt",
)
MODULE_NAME = re.compile(rb"[A-Za-z0-9][A-Za-z0-9_.-]{0,123}\.[dD][lL][lL]\Z")
API_SET = re.compile(r"(?:api|ext)-ms-[a-z0-9-]+-l[0-9]+-[0-9]+-[0-9]+\.dll\Z")
DIGEST = re.compile(r"[0-9a-f]{64}\Z")
FORBIDDEN = frozenset(("libwim-15.dll", "wimlib.dll", "amdhip64.dll", "hiprtc.dll", "flitzzip_hip_kernel.dll"))
ASSEMBLY = "{urn:schemas-microsoft-com:asm.v1}"
TRUST = "{urn:schemas-microsoft-com:asm.v3}"


class Refusal(ValueError):
    """Finite source-level predicate; never includes input bytes."""


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def checked(data: bytes, offset: int, count: int, code: str) -> bytes:
    need(
        type(offset) is int and type(count) is int and 0 <= offset <= len(data) and 0 <= count <= len(data) - offset,
        code,
    )
    return data[offset : offset + count]


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def number(data: bytes, offset: int, width: int, code: str) -> int:
    return int.from_bytes(checked(data, offset, width, code), "little")


@dataclass(frozen=True)
class Section:
    address: int
    virtual: int
    raw: int
    extent: int


@dataclass(frozen=True)
class Import:
    name: str
    symbols: int
    ordinals: int


@dataclass(frozen=True)
class PeReceipt:
    extent: int
    sha256: str
    dll: bool
    direct: tuple[Import, ...]
    delayed: tuple[Import, ...]
    manifest_sha256: str | None


class Image:
    def __init__(self, data: bytes, dll: bool) -> None:
        need(type(data) is bytes and type(dll) is bool and 128 <= len(data) <= PE_CAP, "PE_EXTENT")
        self.data = data
        need(data[:2] == b"MZ", "DOS")
        pe = number(data, 60, 4, "DOS")
        need(64 <= pe <= 65536 and checked(data, pe, 4, "PE_HEADER") == b"PE\0\0", "PE_HEADER")
        need(number(data, pe + 4, 2, "PE_HEADER") == 0x8664, "AMD64")
        count = number(data, pe + 6, 2, "PE_HEADER")
        opt_size = number(data, pe + 20, 2, "PE_HEADER")
        characteristics = number(data, pe + 22, 2, "PE_HEADER")
        need(
            1 <= count <= 96
            and 240 <= opt_size <= 512
            and characteristics & 2 != 0
            and bool(characteristics & 0x2000) is dll,
            "PE_HEADER",
        )
        opt = pe + 24
        checked(data, opt, opt_size, "OPTIONAL")
        need(number(data, opt, 2, "OPTIONAL") == 0x20B, "PE32_PLUS")
        image_size = number(data, opt + 56, 4, "OPTIONAL")
        headers = number(data, opt + 60, 4, "OPTIONAL")
        alignment = number(data, opt + 32, 4, "OPTIONAL")
        file_alignment = number(data, opt + 36, 4, "OPTIONAL")
        need(
            512 <= file_alignment <= 65536
            and file_alignment & (file_alignment - 1) == 0
            and alignment >= file_alignment
            and alignment & (alignment - 1) == 0
            and alignment <= 65536
            and headers % file_alignment == 0
            and headers <= len(data)
            and 0 < image_size <= 0x7FFFFFFF
            and image_size % alignment == 0
            and headers < image_size,
            "ALIGNMENT",
        )
        need(number(data, opt + 108, 4, "DIRECTORY") == 16, "DIRECTORY_COUNT")
        self.directories = tuple(
            (number(data, opt + 112 + 8 * i, 4, "DIRECTORY"), number(data, opt + 116 + 8 * i, 4, "DIRECTORY"))
            for i in range(16)
        )
        begin = opt + opt_size
        need(begin <= headers and count * 40 <= headers - begin, "SECTION_TABLE")
        sections: list[Section] = []
        raw_ranges: list[tuple[int, int]] = []
        virtual_ranges: list[tuple[int, int]] = []
        for i in range(count):
            at = begin + 40 * i
            logical = number(data, at + 8, 4, "SECTION")
            address = number(data, at + 12, 4, "SECTION")
            extent = number(data, at + 16, 4, "SECTION")
            raw = number(data, at + 20, 4, "SECTION")
            virtual = max(logical, extent)
            need(
                virtual > 0
                and address >= headers
                and address % alignment == 0
                and address <= image_size
                and virtual <= image_size - address,
                "SECTION_RVA",
            )
            if extent:
                need(
                    raw >= headers
                    and raw % file_alignment == 0
                    and extent % file_alignment == 0
                    and raw <= len(data)
                    and extent <= len(data) - raw,
                    "SECTION_RAW",
                )
                raw_ranges.append((raw, raw + extent))
            else:
                need(raw == 0, "SECTION_RAW")
            virtual_ranges.append((address, address + virtual))
            sections.append(Section(address, virtual, raw, extent))
        for ranges in (raw_ranges, virtual_ranges):
            ordered = sorted(ranges)
            need(all(a[1] <= b[0] for a, b in zip(ordered[:-1], ordered[1:], strict=True)), "SECTION_OVERLAP")
        self.sections = tuple(sections)
        self.image_size = image_size
        self.symbols = 0

    def span(self, rva: int, size: int, code: str) -> bytes:
        need(0 < rva < self.image_size and 0 < size <= self.image_size - rva, code)
        matches = [
            s
            for s in self.sections
            if s.address <= rva and rva - s.address < s.extent and size <= s.extent - (rva - s.address)
        ]
        need(len(matches) == 1, code)
        s = matches[0]
        return checked(self.data, s.raw + rva - s.address, size, code)

    def virtual_span(self, rva: int, size: int, code: str) -> None:
        need(
            0 < rva < self.image_size
            and 0 < size <= self.image_size - rva
            and sum(
                s.address <= rva and rva - s.address < s.virtual and size <= s.virtual - (rva - s.address)
                for s in self.sections
            )
            == 1,
            code,
        )

    def directory(self, i: int, cap: int, code: str) -> bytes | None:
        rva, size = self.directories[i]
        if rva == size == 0:
            return None
        need(0 < size <= cap, code)
        return self.span(rva, size, code)

    def string(self, rva: int, limit: int, code: str) -> bytes:
        need(0 < rva < self.image_size, code)
        allowed = [s for s in self.sections if s.address <= rva and rva - s.address < s.extent]
        need(len(allowed) == 1, code)
        s = allowed[0]
        extent = min(limit + 1, s.extent - (rva - s.address))
        raw = self.span(rva, extent, code)
        end = raw.find(b"\0")
        need(0 < end <= limit, code)
        return raw[:end]

    def module(self, rva: int) -> str:
        value = self.string(rva, 128, "MODULE_NAME")
        need(MODULE_NAME.fullmatch(value) is not None, "MODULE_NAME")
        name = value.decode("ascii").lower()
        need(".." not in name, "MODULE_NAME")
        return name

    def thunk(self, lookup: int, iat: int) -> tuple[int, int]:
        # The IAT is geometrically checked, including its terminal entry;
        # its content is not a loader, relocation or symbol-equivalence proof.
        need(lookup > 0 and iat > 0 and lookup % 8 == 0 and iat % 8 == 0, "THUNK")
        count = ordinal_count = 0
        while count <= THUNK_CAP:
            entry = int.from_bytes(self.span(lookup + 8 * count, 8, "THUNK"), "little")
            if entry == 0:
                need(count > 0 and self.span(iat + 8 * count, 8, "IAT") == b"\0" * 8, "IAT_TERMINATOR")
                self.span(lookup, 8 * (count + 1), "THUNK")
                self.span(iat, 8 * (count + 1), "IAT")
                return count, ordinal_count
            need(count < THUNK_CAP and self.symbols < THUNK_CAP, "THUNK_CAP")
            if entry & (1 << 63):
                need(entry & 0x7FFFFFFFFFFF0000 == 0 and entry & 0xFFFF != 0, "ORDINAL")
                ordinal_count += 1
            else:
                need(entry <= 0x7FFFFFFF and entry % 2 == 0, "HINT_NAME")
                self.span(entry, 2, "HINT_NAME")
                value = self.string(entry + 2, 512, "HINT_NAME")
                need(all(32 <= x <= 126 for x in value), "HINT_NAME")
            self.symbols += 1
            count += 1
        raise Refusal("THUNK_CAP")

    def imports(self, delay: bool) -> tuple[Import, ...]:
        data = self.directory(13 if delay else 1, TABLE_CAP, "IMPORT_DIRECTORY")
        if data is None:
            return ()
        stride = 32 if delay else 20
        need(len(data) >= stride, "IMPORT_DIRECTORY")
        names: set[str] = set()
        result: list[Import] = []
        for at in range(0, len(data) - stride + 1, stride):
            row = data[at : at + stride]
            if not any(row):
                need(not any(data[at:]), "IMPORT_TRAILING")
                return tuple(result)
            need(len(result) < 128, "IMPORT_CAP")
            if delay:
                attr, name_rva, hmod, iat, lookup, bound, unload, stamp = struct.unpack("<8I", row)
                need(attr == 1 and hmod != 0, "DELAY_RVA")
                self.virtual_span(hmod, 8, "DELAY_HMOD")
            else:
                lookup, stamp, forward, name_rva, iat = struct.unpack("<5I", row)
                need(stamp == 0 and forward in (0, 0xFFFFFFFF), "BOUND_IMPORT")
                lookup = lookup or iat
                bound = unload = 0
            name = self.module(name_rva)
            need(name not in names, "IMPORT_DUPLICATE")
            names.add(name)
            n, o = self.thunk(lookup, iat)
            if bound:
                self.span(bound, (n + 1) * 8, "DELAY_BOUND")
            if unload:
                self.span(unload, (n + 1) * 8, "DELAY_UNLOAD")
            need(not delay or (stamp == 0 if bound == 0 else True), "DELAY_BOUND")
            result.append(Import(name, n, o))
        raise Refusal("IMPORT_TERMINATOR")

    def manifest(self) -> bytes:
        root = self.directory(2, TABLE_CAP, "RESOURCE_DIRECTORY")
        need(root is not None, "MANIFEST_MISSING")
        assert root is not None

        def entries(at: int) -> dict[int, tuple[int, bool]]:
            checked(root, at, 16, "RESOURCE_TABLE")
            named, numeric = struct.unpack("<2H", root[at + 12 : at + 16])
            count = named + numeric
            need(0 < count <= 512, "RESOURCE_CAP")
            checked(root, at + 16, 8 * count, "RESOURCE_TABLE")
            result: dict[int, tuple[int, bool]] = {}
            strings: set[str] = set()
            for i in range(count):
                key, location = struct.unpack_from("<2I", root, at + 16 + 8 * i)
                dest = location & 0x7FFFFFFF
                child = bool(location & 0x80000000)
                checked(root, dest, 16, "RESOURCE_OFFSET")
                if i < named:
                    need(key & 0x80000000 != 0, "RESOURCE_ORDER")
                    off = key & 0x7FFFFFFF
                    n = number(root, off, 2, "RESOURCE_NAME")
                    need(0 < n <= 256, "RESOURCE_NAME")
                    try:
                        value = checked(root, off + 2, 2 * n, "RESOURCE_NAME").decode("utf-16-le", "strict")
                    except UnicodeError as exc:
                        raise Refusal("RESOURCE_NAME") from exc
                    need(value not in strings and "\0" not in value, "RESOURCE_DUPLICATE")
                    strings.add(value)
                else:
                    need(key <= 0xFFFF and key not in result, "RESOURCE_DUPLICATE")
                    result[key] = (dest, child)
            # Named rows in the selected type/name/language table are not aliases
            # for numeric IDs. The caller still requires exact total cardinality.
            if named:
                result[-1] = (named, False)
            return result

        types = entries(0)
        need(24 in types and types[24][1], "MANIFEST_TYPE")
        type_at = types[24][0]
        need(type_at != 0, "RESOURCE_CYCLE")
        names = entries(type_at)
        need(set(names) == {1} and names[1][1], "MANIFEST_ID")
        name_at = names[1][0]
        need(name_at not in (0, type_at), "RESOURCE_CYCLE")
        langs = entries(name_at)
        need(len(langs) == 1 and -1 not in langs, "MANIFEST_LANG")
        leaf, child = next(iter(langs.values()))
        need(not child and leaf not in (0, type_at, name_at), "RESOURCE_CYCLE")
        rva, size, _codepage, reserved = struct.unpack("<4I", checked(root, leaf, 16, "RESOURCE_LEAF"))
        need(reserved == 0 and 0 < size <= MANIFEST_CAP, "MANIFEST_EXTENT")
        return self.span(rva, size, "MANIFEST_EXTENT")


def manifest_as_invoker(raw: bytes) -> str:
    need(type(raw) is bytes and 0 < len(raw) <= MANIFEST_CAP, "MANIFEST_EXTENT")
    try:
        text = raw.decode("utf-8-sig", "strict")
    except UnicodeError as exc:
        raise Refusal("MANIFEST_ENCODING") from exc
    need(
        "\ufeff" not in text
        and "\0" not in text
        and re.search(r"<!\s*(?:DOCTYPE|ENTITY)\b", text, re.IGNORECASE) is None,
        "MANIFEST_DTD",
    )
    try:
        top = ET.fromstring(text)
    except ET.ParseError as exc:
        raise Refusal("MANIFEST_XML") from exc
    need(top.tag == ASSEMBLY + "assembly" and top.get("manifestVersion") == "1.0", "MANIFEST_ROOT")
    stack = [(top, 0)]
    count = 0
    levels = []
    while stack:
        node, depth = stack.pop()
        count += 1
        need(count <= 256 and depth <= 16 and len(node.attrib) <= 32, "MANIFEST_CAP")
        if node.tag.rsplit("}", 1)[-1] == "requestedExecutionLevel":
            levels.append(node)
        stack.extend((child, depth + 1) for child in node)
    expected = top.findall(
        f"./{TRUST}trustInfo/{TRUST}security/{TRUST}requestedPrivileges/{TRUST}requestedExecutionLevel"
    )
    need(
        len(levels) == 1
        and expected == levels
        and levels[0].tag == TRUST + "requestedExecutionLevel"
        and levels[0].attrib == {"level": "asInvoker", "uiAccess": "false"}
        and len(levels[0]) == 0
        and not (levels[0].text or "").strip(),
        "MANIFEST_LEVEL",
    )
    return sha(raw)


def observe_pe(data: bytes, dll: bool) -> PeReceipt:
    image = Image(data, dll)
    direct = image.imports(False)
    delayed = image.imports(True)
    # Bound-import descriptor relocation is not resolved by this inert profile.
    need(image.directory(11, TABLE_CAP, "BOUND_IMPORT") is None, "BOUND_IMPORT")
    manifest = None if dll else manifest_as_invoker(image.manifest())
    return PeReceipt(len(data), sha(data), dll, direct, delayed, manifest)


@dataclass(frozen=True)
class BodyPin:
    extent: int
    sha256: str


@dataclass(frozen=True)
class StageReceipt:
    rows: tuple[tuple[str, BodyPin], ...]
    pe: tuple[tuple[str, PeReceipt], ...]
    local_imports: tuple[tuple[str, str, str], ...]
    external_imports: tuple[tuple[str, str, str, str], ...]
    total_bytes: int
    loader: str = "UNASSESSED"
    rights: str = "UNASSESSED"
    materialized: bool = False
    package: bool = False


def observe_private_payload(bodies: dict[str, bytes], pins: dict[str, BodyPin]) -> StageReceipt:
    """Check exact closed byte relation after producer/source pre-admission.

    The caller must independently own and pin source/producer bytes in the
    same build. Caller-provided pins do not authorize any physical write.
    """
    need(
        type(bodies) is dict
        and type(pins) is dict
        and all(type(key) is str for key in bodies)
        and all(type(key) is str for key in pins)
        and set(bodies) == set(pins) == set(TARGETS),
        "ROLE_ROSTER",
    )
    rows = []
    total = 0
    for target in TARGETS:
        raw = bodies[target]
        sealed = pins[target]
        cap = PE_CAP if target in PE_ROLES else 2 * 1024 * 1024
        need(type(raw) is bytes and 0 < len(raw) <= cap and len(raw) <= PAYLOAD_CAP - total, "ROLE_EXTENT")
        need(
            type(sealed) is BodyPin
            and type(sealed.extent) is int
            and sealed.extent == len(raw)
            and type(sealed.sha256) is str
            and DIGEST.fullmatch(sealed.sha256) is not None
            and sha(raw) == sealed.sha256,
            "ROLE_PIN",
        )
        total += len(raw)
        rows.append((target, sealed))
    need(bodies["LICENSE"] == bodies["licenses/LICENSES/AGPL-3.0-historical-root.txt"], "LICENSE_REPEAT")
    pe = tuple((target, observe_pe(bodies[target], target.endswith(".dll"))) for target in PE_ROLES)
    local: list[tuple[str, str, str]] = []
    external: list[tuple[str, str, str, str]] = []
    for role, receipt in pe:
        for kind, selected in (("direct", receipt.direct), ("delay", receipt.delayed)):
            for item in selected:
                name = item.name
                need(name not in FORBIDDEN and "wimlib" not in name, "FORBIDDEN_IMPORT")
                if name == "libzstd.dll":
                    need(role != PE_ROLES[2], "LOCAL_CYCLE")
                    local.append((role, kind, PE_ROLES[2]))
                else:
                    category = "API_SET_UNRESOLVED" if API_SET.fullmatch(name) else "EXTERNAL_UNRESOLVED"
                    external.append((role, kind, name, category))
    return StageReceipt(tuple(rows), pe, tuple(local), tuple(external), total)
