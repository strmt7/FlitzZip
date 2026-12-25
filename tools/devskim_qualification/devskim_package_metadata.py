"""Private inert metadata observer for the already pinned DevSkim package.

This is not a loader, CLI verifier, signature verifier, or scanner. No output
contains member names, attribute values, resource hashes, or report contents.
An unsupported PE/CLI layout is a hold, not a finding exclusion.
"""

from __future__ import annotations

import hashlib
import io
import re
import stat
import struct
import zipfile
from dataclasses import dataclass

PACKAGE_BYTES = 58_204_542
PACKAGE_SHA = "11a08ca73ef1020c4dd8efaf4e34ce0d59df75eed4fcef478724bc6be28f04fd"
CANONICAL_EMBEDDED_SHA = "532aee5b5d018a8f48e2d11790bb86be8e9dfee4a3cb576f8be5a7aeb8075867"
EMBEDDED_BYTES = 27426
EMBEDDED_SHA = "2d7a5ab16883fbb64ce25e6574950bad1123a9cde39ae9fcfb1ab7939ecf119b"
TFMS = ("net8.0", "net9.0", "net10.0")
MAX_PE = 32 * 1024 * 1024
MAX_META = 8 * 1024 * 1024
MAX_RESOURCE = 8 * 1024 * 1024


class Hold(ValueError):
    """Fixed local assertion failure, never an input-derived diagnostic."""


def need(test: bool, label: str) -> None:
    if not test:
        raise Hold(label)


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def native_blob(data: bytes, native_git) -> str:
    # Actual native Git identity of independently SHA256-pinned bytes.
    need(type(data) is bytes and callable(native_git), "native-git-context")
    native = native_git("blob", data)
    need(type(native) is str and re.fullmatch(r"[a-f0-9]{40}", native) is not None, "native-git-identity")
    return native


def span(data: bytes, pos: int, length: int) -> bytes:
    need(
        type(pos) is int and type(length) is int and 0 <= pos <= len(data) and 0 <= length <= len(data) - pos, "extent"
    )
    return data[pos : pos + length]


def integer(data: bytes, pos: int, width: int) -> int:
    return int.from_bytes(span(data, pos, width), "little")


def disjoint(ranges: list[tuple[int, int]]) -> None:
    prior = 0
    for start, end in sorted(ranges):
        need(start >= prior and end > start, "overlap")
        prior = end


def compressed(data: bytes, pos: int) -> tuple[int, int]:
    first = integer(data, pos, 1)
    if first < 0x80:
        return first, pos + 1
    if first < 0xC0:
        value = ((first & 0x3F) << 8) | integer(data, pos + 1, 1)
        need(value >= 0x80, "compressed")
        return value, pos + 2
    need(first < 0xE0, "compressed")
    value = ((first & 0x1F) << 24) | int.from_bytes(span(data, pos + 1, 3), "big")
    need(value >= 0x4000, "compressed")
    return value, pos + 4


def text(data: bytes) -> str:
    try:
        value = data.decode("utf-8", "strict")
    except UnicodeError:
        raise Hold("utf8") from None
    need(len(value) <= 1024 and all(32 <= ord(ch) < 127 for ch in value), "text")
    return value


# ECMA-335 II.22/24 table layouts, not an IL interpreter. A column is a
# primitive width, heap selector, simple table index or coded-index selector.
# Unoptimized #-, nonstandard tables and unsupported heap flags hold.
CODED = {
    "ResolutionScope": (2, (0, 26, 35, 1)),
    "TypeDefOrRef": (2, (2, 1, 27)),
    "MemberRefParent": (3, (2, 1, 26, 6, 27)),
    "HasConstant": (2, (4, 8, 23)),
    "HasCustomAttribute": (5, (6, 4, 1, 2, 8, 9, 10, 0, 14, 23, 20, 17, 26, 27, 32, 35, 38, 39, 40, 42, 44, 43)),
    "CustomAttributeType": (3, (6, 10)),
    "HasFieldMarshal": (1, (4, 8)),
    "HasDeclSecurity": (2, (2, 6, 32)),
    "HasSemantics": (1, (20, 23)),
    "MethodDefOrRef": (1, (6, 10)),
    "MemberForwarded": (1, (4, 6)),
    "Implementation": (2, (38, 35, 39)),
    "TypeOrMethodDef": (1, (2, 6)),
}
SCHEMAS = (
    (2, "S", "G", "G", "G"),  # Module
    ("ResolutionScope", "S", "S"),
    (4, "S", "S", "TypeDefOrRef", "t4", "t6"),
    ("t4",),
    (2, "S", "B"),
    ("t6",),
    (4, 2, 2, "S", "B", "t8"),
    ("t8",),
    (2, 2, "S"),
    ("t2", "TypeDefOrRef"),
    ("MemberRefParent", "S", "B"),
    (2, "HasConstant", "B"),
    ("HasCustomAttribute", "CustomAttributeType", "B"),
    ("HasFieldMarshal", "B"),
    (2, "HasDeclSecurity", "B"),
    (2, 4, "t2"),
    (4, "t4"),
    ("B",),
    ("t2", "t20"),
    ("t20",),
    (2, "S", "TypeDefOrRef"),
    ("t2", "t23"),
    ("t23",),
    (2, "S", "B"),
    (2, "t6", "HasSemantics"),
    ("t2", "MethodDefOrRef", "MethodDefOrRef"),
    ("S",),
    ("B",),
    (2, "MemberForwarded", "S", "t26"),
    (4, "t4"),
    (4, 4),
    (4,),
    (4, 2, 2, 2, 2, 4, "B", "S", "S"),  # Assembly
    (4,),
    (4, 4, 4),
    (2, 2, 2, 2, 4, "B", "S", "S", "B"),
    (4, "t35"),
    (4, 4, 4, "t35"),
    (4, "S", "B"),
    (4, 4, "S", "S", "Implementation"),
    (4, 4, "S", "Implementation"),  # ManifestResource
    ("t2", "t2"),
    (2, 2, "TypeOrMethodDef", "S"),
    ("MethodDefOrRef", "B"),
    ("t42", "TypeDefOrRef"),
)


class Tables:
    def __init__(self, streams: dict[str, bytes]):
        self.strings = streams["#Strings"]
        self.blobs = streams["#Blob"]
        self.raw = streams["#~"]
        need(self.strings[:1] == self.blobs[:1] == b"\0", "heap-zero")
        need(
            len(self.raw) >= 24
            and integer(self.raw, 0, 4) == 0
            and self.raw[4:6] == b"\x02\x00"
            and self.raw[6] & ~7 == 0
            and self.raw[7] == 1,
            "table-header",
        )
        self.heaps = {key: 4 if self.raw[6] & bit else 2 for key, bit in (("S", 1), ("G", 2), ("B", 4))}
        valid = integer(self.raw, 8, 8)
        need(valid >> len(SCHEMAS) == 0, "table-mask")
        self.counts = [0] * len(SCHEMAS)
        cursor = 24
        for tid in range(len(SCHEMAS)):
            if valid & (1 << tid):
                self.counts[tid] = integer(self.raw, cursor, 4)
                cursor += 4
        need(sum(self.counts) <= 500_000 and self.counts[0] == 1 and self.counts[32] == 1, "table-count")
        # Pointer tables and EnC are not a supported compiled assembly shape.
        need(not any(self.counts[n] for n in (3, 5, 7, 19, 22, 30, 31)), "table-kind")
        self.widths: list[tuple[int, ...]] = []
        self.starts: list[int] = []
        for tid, schema in enumerate(SCHEMAS):
            widths = tuple(self.width(item) for item in schema)
            self.widths.append(widths)
            self.starts.append(cursor)
            cursor += sum(widths) * self.counts[tid]
            need(cursor <= len(self.raw), "table-extent")
        # The pinned .NET metadata writer appends a mandatory zero byte,
        # then aligns the table stream to four bytes. An already aligned row
        # extent therefore has four zero bytes, not no padding.
        need(len(self.raw) == ((cursor + 4) & ~3) and not any(self.raw[cursor:]), "table-end")

    def width(self, item: int | str) -> int:
        if type(item) is int:
            return item
        if item in self.heaps:
            return self.heaps[item]
        if item.startswith("t"):
            return 2 if self.counts[int(item[1:])] < 65536 else 4
        bits, targets = CODED[item]
        return 2 if max(self.counts[n] for n in targets) < (1 << (16 - bits)) else 4

    def row(self, table: int, rid: int) -> tuple[int, ...]:
        need(0 < rid <= self.counts[table], "table-row")
        widths = self.widths[table]
        p = self.starts[table] + (rid - 1) * sum(widths)
        values = []
        for width in widths:
            values.append(integer(self.raw, p, width))
            p += width
        return tuple(values)

    def string(self, pos: int) -> str:
        need(0 <= pos < len(self.strings), "string-index")
        end = self.strings.find(b"\0", pos, min(pos + 1025, len(self.strings)))
        need(end >= pos, "string-end")
        return text(self.strings[pos:end])

    def blob(self, pos: int) -> bytes:
        need(0 <= pos < len(self.blobs), "blob-index")
        size, start = compressed(self.blobs, pos)
        need(size <= 4096, "blob-size")
        return span(self.blobs, start, size)


def metadata(data: bytes) -> tuple[Tables, bytes]:
    need(type(data) is bytes and 128 <= len(data) <= MAX_PE, "pe-size")
    need(data[:2] == b"MZ", "dos")
    pe = integer(data, 0x3C, 4)
    need(pe >= 64 and span(data, pe, 4) == b"PE\0\0", "pe")
    num = integer(data, pe + 6, 2)
    optional_size = integer(data, pe + 20, 2)
    opt = pe + 24
    magic = integer(data, opt, 2)
    need(magic in (0x10B, 0x20B) and 1 <= num <= 32, "optional")
    dd = 96 if magic == 0x10B else 112
    need(optional_size >= dd + 15 * 8 and integer(data, opt + dd - 4, 4) >= 15, "dirs")
    section_start = opt + optional_size
    header_end = section_start + 40 * num
    span(data, 0, header_end)
    sections = []
    for i in range(num):
        p = section_start + 40 * i
        virtual_size, virtual_address, raw_size, raw_position = struct.unpack("<4I", span(data, p + 8, 16))
        need(virtual_address and virtual_size and raw_size and raw_position >= header_end, "section")
        span(data, raw_position, raw_size)
        need(virtual_address + max(virtual_size, raw_size) <= 1 << 32, "rva-overflow")
        sections.append((virtual_address, virtual_size, raw_position, raw_size))
    disjoint([(p, p + n) for _, _, p, n in sections])
    disjoint([(a, a + max(v, n)) for a, v, _, n in sections])

    def rva(address: int, size: int) -> tuple[int, bytes]:
        need(address and size, "rva")
        matches = [
            (p + address - a, n) for a, v, p, n in sections if a <= address and size <= min(v, n) - (address - a)
        ]
        need(len(matches) == 1, "rva")
        p, _ = matches[0]
        return p, span(data, p, size)

    cli_address = integer(data, opt + dd + 14 * 8, 4)
    cli_size = integer(data, opt + dd + 14 * 8 + 4, 4)
    need(cli_size == 72, "cli-size")
    cli_pos, cli = rva(cli_address, cli_size)
    need(integer(cli, 0, 4) == 72 and integer(cli, 16, 4) & 1, "cli-header")
    meta_address, meta_size = struct.unpack("<II", span(cli, 8, 8))
    need(32 <= meta_size <= MAX_META, "meta-size")
    mp, md = rva(meta_address, meta_size)
    resource_address, resource_size = struct.unpack("<II", span(cli, 24, 8))
    ranges = [(cli_pos, cli_pos + cli_size), (mp, mp + meta_size)]
    resources = b""
    if resource_address or resource_size:
        need(4 <= resource_size <= MAX_RESOURCE, "resource-size")
        rp, resources = rva(resource_address, resource_size)
        ranges.append((rp, rp + resource_size))
    disjoint(ranges)
    need(
        md[:4] == b"BSJB" and integer(md, 4, 2) == 1 and integer(md, 6, 2) == 1 and integer(md, 8, 4) == 0,
        "meta-header",
    )
    vlen = integer(md, 12, 4)
    need(4 <= vlen <= 128 and vlen % 4 == 0, "meta-version")
    version = span(md, 16, vlen)
    need(b"\0" in version and not any(version[version.index(b"\0") :]), "meta-version")
    p = 16 + vlen
    need(integer(md, p, 2) == 0, "meta-flags")
    count = integer(md, p + 2, 2)
    need(3 <= count <= 5, "stream-count")
    p += 4
    descriptors = {}
    for _ in range(count):
        off, size = struct.unpack("<II", span(md, p, 8))
        p += 8
        end = md.find(b"\0", p, min(p + 32, len(md)))
        need(end > p, "stream-name")
        name = text(md[p:end])
        aligned_end = (end + 4) & ~3
        need(not any(span(md, end, aligned_end - end)), "stream-padding")
        p = aligned_end
        need(
            name in ("#~", "#Strings", "#Blob", "#GUID", "#US") and name not in descriptors and off % 4 == 0,
            "stream-role",
        )
        descriptors[name] = (off, size)
    need({"#~", "#Strings", "#Blob"} <= descriptors.keys(), "stream-required")
    actual_ranges = []
    streams = {}
    for name, (off, size) in descriptors.items():
        need(off >= p, "stream-header-overlap")
        streams[name] = span(md, off, size)
        if size:
            actual_ranges.append((off, off + size))
    disjoint(actual_ranges)
    return Tables(streams), resources


@dataclass(frozen=True)
class Assembly:
    name: str
    product: str | None
    version: str | None
    resources: dict[str, bytes]


def read_assembly(data: bytes) -> Assembly:
    tables, body = metadata(data)
    assembly = tables.row(32, 1)
    name = tables.string(assembly[-2])
    need(name != "", "assembly-name")
    wanted = {"AssemblyProductAttribute": None, "AssemblyInformationalVersionAttribute": None}
    for rid in range(1, tables.counts[12] + 1):
        parent, constructor, value = tables.row(12, rid)
        if parent != (1 << 5) | 14:
            continue
        if constructor & 7 != 3:
            # Unsupported assembly-level attribute constructor. Do not infer
            # identity from an unrecognized local method definition.
            raise Hold("attribute-constructor")
        clazz, member, signature = tables.row(10, constructor >> 3)
        if clazz & 7 != 1:
            raise Hold("attribute-class")
        scope, type_name, ns = tables.row(1, clazz >> 3)
        ns_name, type_value = tables.string(ns), tables.string(type_name)
        if ns_name != "System.Reflection" or type_value not in wanted:
            continue
        need(scope & 3 == 2, "attribute-scope")
        scope_name = tables.string(tables.row(35, scope >> 2)[6])
        need(scope_name in ("System.Runtime", "System.Private.CoreLib", "mscorlib", "netstandard"), "attribute-scope")
        need(
            wanted[type_value] is None
            and tables.string(member) == ".ctor"
            and tables.blob(signature) == b"\x20\x01\x01\x0e",
            "attribute-type",
        )
        raw = tables.blob(value)
        need(raw[:2] == b"\x01\x00", "attribute-prolog")
        count, start = compressed(raw, 2)
        need(0 < count <= 1024 and start + count + 2 == len(raw) and raw[-2:] == b"\0\0", "attribute-value")
        wanted[type_value] = text(span(raw, start, count))
    ranges = []
    resources = {}
    need(tables.counts[40] <= 128, "resource-count")
    for rid in range(1, tables.counts[40] + 1):
        offset, flags, name_index, implementation = tables.row(40, rid)
        resource_name = tables.string(name_index)
        need(
            implementation == 0 and flags in (1, 2) and resource_name and resource_name not in resources,
            "resource-role",
        )
        length = integer(body, offset, 4)
        need(0 < length <= MAX_RESOURCE, "resource-length")
        resources[resource_name] = span(body, offset + 4, length)
        ranges.append((offset, offset + 4 + length))
    disjoint(ranges)
    return Assembly(
        name, wanted["AssemblyProductAttribute"], wanted["AssemblyInformationalVersionAttribute"], resources
    )


@dataclass(frozen=True)
class BodyPin:
    length: int
    digest: str


@dataclass(frozen=True)
class PackageProjection:
    selected: dict[str, bytes]
    closures: dict[str, dict[str, BodyPin]]


def package_members(data: bytes) -> PackageProjection:
    """Hash every framework role, select exact six assemblies and tool manifests.

    The archive pin is independent. No extracted bytes or observed names are
    printed, written or treated as a newly approved package.
    """
    need(type(data) is bytes and len(data) == PACKAGE_BYTES and sha(data) == PACKAGE_SHA, "package-pin")
    wanted = {
        f"tools/{tfm}/any/{leaf}"
        for tfm in TFMS
        for leaf in ("devskim.dll", "Microsoft.DevSkim.dll", "DotnetToolSettings.xml")
    }
    output = {}
    closures: dict[str, dict[str, BodyPin]] = {tfm: {} for tfm in TFMS}
    try:
        with zipfile.ZipFile(io.BytesIO(data), "r") as archive:
            members = archive.infolist()
            need(9 <= len(members) <= 8192, "package-count")
            seen = set()
            total = 0
            for member in members:
                name = member.filename
                need(
                    member.orig_filename == name
                    and type(name) is str
                    and re.fullmatch(r"[A-Za-z0-9._%+\-/\[\]]{1,512}", name) is not None
                    and all(part not in ("", ".", "..") for part in name.split("/"))
                    and name.lower() not in seen,
                    "package-member",
                )
                seen.add(name.lower())
                mode = (member.external_attr >> 16) & 0xFFFF
                need(
                    stat.S_IFMT(mode) in (0, stat.S_IFREG)
                    and not member.is_dir()
                    and not member.flag_bits & 1
                    and member.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED),
                    "package-kind",
                )
                total += member.file_size
                need(0 <= member.file_size <= 64 * 1024 * 1024 and total <= 512 * 1024 * 1024, "package-budget")
                if not name.startswith("tools/"):
                    continue
                pieces = name.split("/")
                need(len(pieces) >= 4 and pieces[1] in TFMS and pieces[2] == "any", "package-framework")
                tfm, relative = pieces[1], "/".join(pieces[3:])
                with archive.open(member, "r") as stream:
                    body = stream.read(member.file_size + 1)
                need(len(body) == member.file_size, "package-member-size")
                closures[tfm][relative] = BodyPin(len(body), sha(body))
                if name in wanted:
                    need(0 < member.file_size <= MAX_PE and name not in output, "package-selection")
                    output[name] = body
            need(output.keys() == wanted, "package-selection")
    except (OSError, EOFError, RuntimeError, zipfile.BadZipFile):
        raise Hold("package-format") from None
    return PackageProjection(output, closures)


def unique_pairs(items: list[tuple[str, object]]) -> dict[str, object]:
    result = {}
    for key, value in items:
        need(key not in result, "profile-duplicate")
        result[key] = value
    return result


def profile_resources(data: bytes) -> dict[str, tuple[int, str, str]]:
    """Only independent exact source-derived raw rendered pins are admitted.

    The canonical original independent profile is reconstructed and pinned
    separately. No normalization is performed on actual assembly resources.
    """
    import json

    need(type(data) is bytes and len(data) == EMBEDDED_BYTES and sha(data) == EMBEDDED_SHA, "profile-pin")
    try:
        decoded = json.loads(data, object_pairs_hook=unique_pairs)
    except (ValueError, UnicodeError):
        raise Hold("profile-format") from None
    need(
        type(decoded) is dict
        and decoded.keys()
        == {"schema", "revision", "sourceProject", "canonicalProfileSHA256", "rendering", "resources"}
        and decoded["schema"] == "flitz-devskim-embedded-rendered-source/1"
        and decoded["revision"] == "ea92e6f3cc1a1482c39afbe2060aba7f77b74c48"
        and decoded["canonicalProfileSHA256"] == CANONICAL_EMBEDDED_SHA
        and decoded["rendering"] == "uniform-exact-crlf-from-canonical-utf8-json"
        and type(decoded["resources"]) is list
        and len(decoded["resources"]) == 55,
        "profile-shape",
    )
    rows = {}
    canonical = []
    original_total = newline_total = existing_total = same_count = 0

    def resource_pin(value: dict) -> tuple[int, str, str]:
        need(
            type(value) is dict
            and value.keys() == {"bytes", "sha256", "git"}
            and type(value["bytes"]) is int
            and 0 < value["bytes"] <= MAX_RESOURCE
            and type(value["sha256"]) is str
            and re.fullmatch("[0-9a-f]{64}", value["sha256"])
            and type(value["git"]) is str
            and re.fullmatch("[0-9a-f]{40}", value["git"]),
            "profile-role-pin",
        )
        return value["bytes"], value["sha256"], value["git"]

    prior_name = ""
    for row in decoded["resources"]:
        need(
            type(row) is dict
            and row.keys() == {"name", "path", "canonical", "rendered", "conversion", "lfCount", "existingCRLF"}
            and type(row["name"]) is str
            and type(row["path"]) is str
            and row["name"] > prior_name
            and row["name"] not in rows
            and type(row["lfCount"]) is int
            and type(row["existingCRLF"]) is int
            and 0 <= row["existingCRLF"] <= row["lfCount"]
            and type(row["conversion"]) is str
            and row["conversion"] in ("identity", "crlf"),
            "profile-role",
        )
        name, path = row["name"], row["path"]
        old = resource_pin(row["canonical"])
        rendered = resource_pin(row["rendered"])
        extra = row["lfCount"] - row["existingCRLF"]
        need(
            row["lfCount"] <= old[0]
            and rendered[0] == old[0] + extra
            and (
                (extra == 0 and row["conversion"] == "identity" and rendered == old)
                or (extra > 0 and row["conversion"] == "crlf" and rendered != old)
            ),
            "profile-rendered-relation",
        )
        prior_name = name
        rows[name] = rendered
        canonical.append({"name": name, "path": path, "bytes": old[0], "sha256": old[1], "git": old[2]})
        original_total += old[0]
        newline_total += row["lfCount"]
        existing_total += row["existingCRLF"]
        same_count += row["conversion"] == "identity"
    canonical_doc = {"revision": decoded["revision"], "sourceProject": decoded["sourceProject"], "resources": canonical}
    canonical_bytes = (json.dumps(canonical_doc, ensure_ascii=True, separators=(",", ":")) + "\n").encode()
    need(len(canonical_bytes) == 15358 and sha(canonical_bytes) == CANONICAL_EMBEDDED_SHA, "profile-canonical-pair")
    need(
        (original_total, sum(row[0] for row in rows.values()), newline_total, existing_total, same_count)
        == (290370, 298869, 8638, 139, 1),
        "profile-extent",
    )
    return rows


def tool_manifest(data: bytes) -> None:
    import xml.etree.ElementTree as ET

    need(type(data) is bytes and 0 < len(data) <= 8192 and b"<!" not in data, "manifest-shape")
    try:
        root = ET.fromstring(data.decode("utf-8-sig", "strict"))
    except (UnicodeError, ET.ParseError):
        raise Hold("manifest-format") from None
    need(root.tag == "DotNetCliTool" and root.attrib == {"Version": "1"} and len(root) == 1, "manifest-root")
    commands = root[0]
    need(commands.tag == "Commands" and not commands.attrib and len(commands) == 1, "manifest-commands")
    command = commands[0]
    need(
        command.tag == "Command"
        and command.attrib == {"Name": "devskim", "EntryPoint": "devskim.dll", "Runner": "dotnet"}
        and not len(command),
        "manifest-command",
    )
    need(all(not (node.text or "").strip() and not (node.tail or "").strip() for node in root.iter()), "manifest-text")


def verify_resource_bytes(actual: dict[str, bytes], expected: dict[str, tuple[int, str, str]], native_git) -> None:
    need(actual.keys() == expected.keys(), "embedded-role-set")
    for name, body in actual.items():
        pin = expected[name]
        need((len(body), sha(body), native_blob(body, native_git)) == pin, "embedded-pin")


@dataclass(frozen=True)
class ProducerProjection:
    driver: tuple[str, str, str]
    closures: dict[str, dict[str, BodyPin]]
    frameworks: int
    embedded_roles: int


def inspect_package(data: bytes, independent_profile: bytes, native_git) -> ProducerProjection:
    expected = profile_resources(independent_profile)
    members = package_members(data)
    drivers = []
    for tfm in TFMS:
        prefix = f"tools/{tfm}/any/"
        cli = read_assembly(members.selected[prefix + "devskim.dll"])
        library = read_assembly(members.selected[prefix + "Microsoft.DevSkim.dll"])
        need(
            cli.name == "devskim"
            and cli.product == "Microsoft DevSkim Command Line Interface"
            and type(cli.version) is str
            and re.fullmatch(r"1\.0\.100(?:[.+-][A-Za-z0-9.+-]{1,128})?", cli.version) is not None,
            "producer-identity",
        )
        need(library.name == "Microsoft.DevSkim", "library-identity")
        verify_resource_bytes(library.resources, expected, native_git)
        tool_manifest(members.selected[prefix + "DotnetToolSettings.xml"])
        drivers.append((cli.name, cli.product, cli.version))
    need(all(driver == drivers[0] for driver in drivers), "producer-variant")
    return ProducerProjection(drivers[0], members.closures, len(TFMS), len(expected))


def match_installed(projection: ProducerProjection, tfm: str, observed: dict[str, BodyPin]) -> int:
    """Only for externally held, fully enumerated same-job selected tool tree.

    Does not authenticate the CLI shim, host runtime or actual process identity.
    Such authority must precede any shadow partition attempt.
    """
    need(type(tfm) is str and tfm in TFMS and type(observed) is dict, "installed-profile")
    expected = projection.closures[tfm]
    need(observed.keys() == expected.keys(), "installed-role-set")
    for key, pin in observed.items():
        need(
            type(pin) is BodyPin and type(pin.length) is int and type(pin.digest) is str and pin == expected[key],
            "installed-pin",
        )
    return len(expected)
