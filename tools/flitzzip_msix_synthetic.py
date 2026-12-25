"""Generate and inspect the six-file synthetic MSIX qualification fixture.

This deliberately does not package, sign, register, install or execute programs.
The generated PE files are original inert test data, not the FlitzZip product.
Use a fresh private destination, and run qualified MakeAppx separately.
"""

import argparse
import base64
import hashlib
import io
import json
import os
import struct
import xml.etree.ElementTree as ET
import zipfile
import zlib
from pathlib import Path

import flitzzip_msix as builder

IDENTITY = {
    "schema": "flitz-msix-identity/1",
    "origin": "synthetic-test",
    "name": "Example.FlitzZip.Synthetic",
    "publisher": "CN=NotARealStoreIdentity, O=Example & Test",
    "publisher_display_name": "Synthetic Publisher",
    "display_name": "Synthetic FlitzZip & Archive",
    "package_version": "0.8.0",
    "min_version": "10.0.22000.0",
    "max_version_tested": "10.0.26100.0",
}
LOGOS = {
    "resources/brand/msix/StoreLogo.png": 50,
    "resources/brand/msix/Square44x44Logo.png": 44,
    "resources/brand/msix/Square150x150Logo.png": 150,
}
EXES = {"bin/FlitzZip.exe": 2, "bin/flitzzip_cli.exe": 3}
PE_PINS = {
    2: "7ccd6d2f1e828f778ba500ea6582dfe846d78e9fe6fb38d57f170ed05acb5c91",
    3: "8e83f29cee4509d29df71b0f2460fcf1fba15cd0ba25c7afdffb6c44f514ad71",
}
PNG_PINS = {
    44: "c8cdb39731bbbb83608ee2f78461e461cc09033b0f2f05380be8922d57fa6638",
    50: "c7d0cfa9d2199c666f4a6a2f8fe08250d0e0134488178112abeb666b7b326783",
    150: "34806baa1339db1ca15db09e09437574c0c0f3868d0f4bae0918863f08267397",
}
BASE = 0x140000000
ENTRY = 0x1000
SECTION_ALIGNMENT = 4096
FILE_ALIGNMENT = 512
MAX_PACKAGE = 1024 * 1024


def need(value):
    if not value:
        raise ValueError("synthetic package-input HOLD")


def pin(body):
    return {"bytes": len(body), "sha256": hashlib.sha256(body).hexdigest()}


def pe(subsystem):
    # Fresh original complete PE32+ image, not a header-only metadata stub.
    # A return-only entry point and an actual DIR64 relocation of a pointer
    # to the entry point; no external imports, resources or executable launch.
    need(subsystem in (2, 3))
    body = bytearray(1536)
    body[0:2] = b"MZ"
    struct.pack_into("<13H", body, 2, 128, 1, 0, 4, 16, 0xFFFF, 0, 0xB8, 0, 0, 0, 0x40, 0)
    struct.pack_into("<I", body, 0x3C, 0x80)
    body[0x40:0x45] = b"\xb8\x00\x4c\xcd\x21"  # inert DOS terminate stub
    body[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", body, 0x84, 0x8664, 2, 0, 0, 0, 240, 0x22)
    opt = 0x98
    struct.pack_into(
        "<HBBIIIIIQIIHHHHHHIIIIHHQQQQII",
        body,
        opt,
        0x20B,
        1,
        0,
        512,
        512,
        0,
        ENTRY,
        ENTRY,
        BASE,
        SECTION_ALIGNMENT,
        FILE_ALIGNMENT,
        6,
        0,
        0,
        0,
        6,
        0,
        0,
        0x3000,
        512,
        0,
        subsystem,
        0x8160,
        0x100000,
        0x1000,
        0x100000,
        0x1000,
        0,
        16,
    )
    struct.pack_into("<II", body, opt + 112 + 5 * 8, 0x2000, 12)
    header = opt + 240
    struct.pack_into("<8sIIIIIIHHI", body, header, b".text", 40, 0x1000, 512, 512, 0, 0, 0, 0, 0x60000020)
    struct.pack_into("<8sIIIIIIHHI", body, header + 40, b".reloc", 12, 0x2000, 512, 1024, 0, 0, 0, 0, 0x42000040)
    code = b"\xb8\x00\x00\x00\x00\xc3" if subsystem == 2 else b"\x31\xc0\xc3"
    body[512 : 512 + len(code)] = code
    struct.pack_into("<Q", body, 0x220, BASE + ENTRY)
    struct.pack_into("<IIHH", body, 1024, 0x1000, 12, 0xA020, 0)
    return bytes(body)


def pe_geometry(body, subsystem):
    # Independent offset-based readback of claimed image geometry.
    def u16(at):
        return int.from_bytes(body[at : at + 2], "little")

    def u32(at):
        return int.from_bytes(body[at : at + 4], "little")

    def u64(at):
        return int.from_bytes(body[at : at + 8], "little")

    need(len(body) == 1536 and body[:2] == b"MZ" and u32(60) == 128)
    need(body[128:132] == b"PE\0\0" and (u16(132), u16(134), u16(148), u16(150)) == (0x8664, 2, 240, 0x22))
    need(
        (u16(152), u32(168), u64(176), u32(184), u32(188), u32(208), u32(212))
        == (0x20B, 0x1000, 0x140000000, 4096, 512, 0x3000, 512)
    )
    need(u16(220) == subsystem and u16(222) == 0x8160 and u32(260) == 16)
    for i in range(16):
        expected = (0x2000, 12) if i == 5 else (0, 0)
        need((u32(264 + 8 * i), u32(268 + 8 * i)) == expected)
    for at, name, size, address, raw, flags in (
        (392, b".text\0\0\0", 40, 0x1000, 512, 0x60000020),
        (432, b".reloc\0\0", 12, 0x2000, 1024, 0x42000040),
    ):
        need(
            body[at : at + 8] == name
            and (u32(at + 8), u32(at + 12), u32(at + 16), u32(at + 20), u32(at + 36))
            == (size, address, 512, raw, flags)
        )
    code = b"\xb8\x00\x00\x00\x00\xc3" if subsystem == 2 else b"\x31\xc0\xc3"
    need(body[512 : 512 + len(code)] == code and not any(body[512 + len(code) : 0x220]))
    need(u64(0x220) == BASE + ENTRY and not any(body[0x228:1024]))
    need((u32(1024), u32(1028), u16(1032), u16(1034)) == (0x1000, 12, 0xA020, 0))
    need(not any(body[1036:]) and 0x1000 + (u16(1032) & 0x0FFF) == 0x1020)
    return {
        "machine": "AMD64",
        "subsystem": subsystem,
        "entryRva": 4096,
        "imageBytes": 12288,
        "fileBytes": 1536,
        "sections": 2,
        "relocationRva": 4128,
        "payloadExecution": False,
    }


def png(size):
    need(size in (44, 50, 150))

    def part(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = (b"\0" + b"\x18\x39\x5a\xff" * size) * size
    return (
        b"\x89PNG\r\n\x1a\n"
        + part(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
        + part(b"IDAT", zlib.compress(rows))
        + part(b"IEND", b"")
    )


def manifest_geometry(body):
    f = "{http://schemas.microsoft.com/appx/manifest/foundation/windows10}"
    u = "{http://schemas.microsoft.com/appx/manifest/uap/windows10}"
    u3 = "{http://schemas.microsoft.com/appx/manifest/uap/windows10/3}"
    u10 = "{http://schemas.microsoft.com/appx/manifest/uap/windows10/10}"
    desktop = "{http://schemas.microsoft.com/appx/manifest/desktop/windows10}"
    root = ET.fromstring(body)
    need(
        root.tag == f + "Package"
        and root.find(f + "Identity").attrib
        == {
            "Name": IDENTITY["name"],
            "Publisher": IDENTITY["publisher"],
            "Version": "0.8.0.0",
            "ProcessorArchitecture": "x64",
        }
    )
    (app,) = root.find(f + "Applications")
    need(
        app.attrib
        == {
            "Id": "FlitzZip",
            "Executable": "bin\\FlitzZip.exe",
            u10 + "RuntimeBehavior": "packagedClassicApp",
            u10 + "TrustLevel": "mediumIL",
        }
    )
    need([x.tag for x in app] == [u + "VisualElements", f + "Extensions"])
    (extension,) = app[1]
    need(
        extension.tag == u3 + "Extension"
        and extension.attrib
        == {
            "Category": "windows.appExecutionAlias",
            "Executable": "bin\\flitzzip_cli.exe",
            "EntryPoint": "Windows.FullTrustApplication",
        }
    )
    (alias,) = extension
    (execution,) = alias
    need(
        alias.tag == u3 + "AppExecutionAlias"
        and execution.tag == desktop + "ExecutionAlias"
        and execution.attrib == {"Alias": "flitzzip_cli.exe"}
        and not len(execution)
    )


def payloads():
    """Return six bounded immutable fixture bodies from the maintained builder."""
    bodies = {"AppxManifest.xml": builder.render_manifest(builder.identity(IDENTITY))}
    manifest_geometry(bodies["AppxManifest.xml"])
    need(
        hashlib.sha256(bodies["AppxManifest.xml"]).hexdigest()
        == "6f33af2d6515f36ed8793838028cb20649bc8d51a50fdb01b85ff4388a65df9d"
    )
    for name, subsystem in EXES.items():
        data = pe(subsystem)
        need(hashlib.sha256(data).hexdigest() == PE_PINS[subsystem])
        pe_geometry(data, subsystem)
        bodies[name] = data
    for name, size in LOGOS.items():
        data = png(size)
        builder.png_geometry(data, size)
        need(hashlib.sha256(data).hexdigest() == PNG_PINS[size])
        bodies[name] = data
    need(set(bodies) == {"AppxManifest.xml", *EXES, *LOGOS})
    return bodies


def create_fixture(destination):
    """Create only the closed six-role fixture in a new caller-private directory."""
    need(destination.is_absolute())
    builder.canonical(destination.parent, True)
    need(not os.path.lexists(destination))
    destination.mkdir(mode=0o700)
    builder.canonical(destination, True)
    bodies = payloads()
    for name, data in sorted(bodies.items()):
        path = destination / name
        path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        builder.canonical(path.parent, True)
        flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
        with os.fdopen(os.open(path, flags, 0o600), "wb") as stream:
            need(stream.write(data) == len(data))
        need(builder.read_control(path, len(data)) == data)
    directories = {
        "": {"AppxManifest.xml", "bin", "resources"},
        "bin": {"FlitzZip.exe", "flitzzip_cli.exe"},
        "resources": {"brand"},
        "resources/brand": {"msix"},
        "resources/brand/msix": {"Square150x150Logo.png", "Square44x44Logo.png", "StoreLogo.png"},
    }
    for name, entries in directories.items():
        current = destination / name
        builder.canonical(current, True)
        need({entry.name for entry in current.iterdir()} == entries)
    for name, data in bodies.items():
        need(builder.read_control(destination / name, len(data)) == data)
    return {name: pin(data) for name, data in sorted(bodies.items())}


def inspect_package(body):
    """Validate the bounded unsigned synthetic pack, not a general MSIX parser."""
    need(type(body) is bytes and 22 <= len(body) <= MAX_PACKAGE)
    bodies = payloads()
    names = set(bodies) | {"AppxBlockMap.xml", "[Content_Types].xml"}
    need(len(body) >= 98)
    terminal = struct.unpack_from("<IHHHHIIH", body, len(body) - 22)
    need(terminal == (0x06054B50, 65535, 65535, 65535, 65535, 0xFFFFFFFF, 0xFFFFFFFF, 0))
    locator = struct.unpack_from("<IIQI", body, len(body) - 42)
    need(locator == (0x07064B50, 0, len(body) - 98, 1))
    eocd = struct.unpack_from("<IQHHIIQQQQ", body, locator[2])
    need(eocd[:8] == (0x06064B50, 44, 45, 45, 0, 0, 8, 8))
    central_bytes, central = eocd[8:]
    need(central + central_bytes == locator[2] and central < len(body))
    central_rows = []
    pos = central
    for _ in range(8):
        need(pos <= locator[2] - 46)
        h = struct.unpack_from("<IHHHHHHIIIHHHHHII", body, pos)
        need(h[0] == 0x02014B50 and h[2] == 45 and h[3] == 8 and h[4] in (0, 8))
        need(h[8:10] == (0xFFFFFFFF, 0xFFFFFFFF) and h[11] == 28 and h[12:14] == (0, 0))
        need(h[16] == 0xFFFFFFFF and 0 < h[10] <= 128 and pos + 46 + h[10] + 28 <= locator[2])
        name = body[pos + 46 : pos + 46 + h[10]].decode("ascii")
        ext = struct.unpack_from("<HHQQQ", body, pos + 46 + h[10])
        need(ext[:2] == (1, 24))
        central_rows.append((name, ext[2], ext[3], ext[4], h[4], h[7]))
        pos += 46 + h[10] + 28
    need(pos == locator[2] and {row[0] for row in central_rows} == names)
    expected = {}
    local = {}
    with zipfile.ZipFile(io.BytesIO(body), "r") as pack:
        rows = pack.infolist()
        need(len(rows) == len(names) and {row.filename for row in rows} == names and not pack.comment)
        need(pack.start_dir == central)
        need(
            [
                (row.filename, row.file_size, row.compress_size, row.header_offset, row.compress_type, row.CRC)
                for row in rows
            ]
            == central_rows
        )
        next_offset = 0
        for row in rows:
            name = row.filename
            need(row.header_offset == next_offset and row.flag_bits == 8 and row.compress_type in (0, 8))
            need(0 < row.file_size <= 65536 and 0 < row.compress_size <= MAX_PACKAGE)
            need(not row.comment and not row.is_dir())
            offset = row.header_offset
            need(offset <= len(body) - 30)
            h = struct.unpack_from("<IHHHHHIIIHH", body, offset)
            need(h[:9] == (0x04034B50, 45, 8, row.compress_type, h[4], h[5], 0, 0, 0) and h[10] == 0)
            start = offset + 30 + h[9]
            end = start + row.compress_size
            need(end <= len(body) - 24 and body[offset + 30 : start] == name.encode("ascii"))
            need(struct.unpack_from("<IIQQ", body, end) == (0x08074B50, row.CRC, row.compress_size, row.file_size))
            next_offset = end + 24
            if name in bodies:
                need(row.file_size == len(bodies[name]))
            with pack.open(row, "r") as stream:
                data = stream.read(row.file_size + 1)
                need(len(data) == row.file_size and not stream.read(1))
            need(zlib.crc32(data) == row.CRC)
            raw = body[start:end]
            if row.compress_type == 0:
                need(raw == data)
            else:
                reader = zlib.decompressobj(-15)
                need(reader.decompress(raw, row.file_size + 1) == data)
                need(reader.eof and not reader.unconsumed_tail and not reader.unused_data)
            expected[name] = data
            local[name] = (start - offset, row.compress_type, raw)
        need(next_offset == pack.start_dir)
    need(all(expected[name] == data for name, data in bodies.items()))
    for name in ("AppxManifest.xml", "AppxBlockMap.xml", "[Content_Types].xml"):
        need(b"<!" not in expected[name])
    ns = "{http://schemas.microsoft.com/appx/2010/blockmap}"
    root = ET.fromstring(expected["AppxBlockMap.xml"])
    need(
        root.tag == ns + "BlockMap"
        and root.attrib == {"IgnorableNamespaces": "b4", "HashMethod": "http://www.w3.org/2001/04/xmlenc#sha256"}
    )
    seen = set()
    for file in root:
        need(file.tag == ns + "File" and set(file.attrib) == {"Name", "Size", "LfhSize"})
        name = file.attrib["Name"].replace("\\", "/")
        need(name in bodies and name not in seen and len(file) == 1)
        seen.add(name)
        data = bodies[name]
        lfh, method, raw = local[name]
        need(file.attrib["Size"] == str(len(data)) and file.attrib["LfhSize"] == str(lfh))
        block = file[0]
        need(block.tag == ns + "Block" and not len(block))
        need(block.attrib.get("Hash") == base64.b64encode(hashlib.sha256(data).digest()).decode("ascii"))
        if method == 0:
            need(set(block.attrib) == {"Hash"})
        else:
            need(set(block.attrib) == {"Hash", "Size"})
            extent = len(raw) - 2
            need(extent > 0 and block.attrib["Size"] == str(extent) and raw[extent:] == b"\x03\x00")
            reader = zlib.decompressobj(-15)
            need(reader.decompress(raw[:extent], len(data) + 1) == data)
            need(not reader.eof and not reader.unconsumed_tail and not reader.unused_data)
            need(
                reader.decompress(raw[extent:], 1) == b""
                and reader.eof
                and not reader.unconsumed_tail
                and not reader.unused_data
            )
    need(seen == set(bodies))
    ns = "{http://schemas.openxmlformats.org/package/2006/content-types}"
    root = ET.fromstring(expected["[Content_Types].xml"])
    need(root.tag == ns + "Types" and not root.attrib and len(root) == 4)
    content_types = {
        ("Default", "exe"): "application/x-msdownload",
        ("Default", "png"): "image/png",
        ("Default", "xml"): "application/vnd.ms-appx.manifest+xml",
        ("Override", "/AppxBlockMap.xml"): "application/vnd.ms-appx.blockmap+xml",
    }
    for child in root:
        name = child.tag.removeprefix(ns)
        key = "Extension" if name == "Default" else "PartName"
        need(child.tag.startswith(ns) and not len(child) and set(child.attrib) == {key, "ContentType"})
        need(content_types.pop((name, child.attrib[key]), None) == child.attrib["ContentType"])
    need(not content_types)
    return {
        "package": pin(body),
        "roles": {name: pin(data) for name, data in sorted(expected.items())},
        "syntheticPayloads": 6,
        "verifiedBlockMapEntries": 6,
        "unsigned": True,
        "nativeExecution": False,
        "installed": False,
        "productReady": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    command = parser.add_subparsers(dest="activity", required=True)
    command.add_parser("create").add_argument("destination", type=Path)
    command.add_parser("inspect").add_argument("package", type=Path)
    args = parser.parse_args()
    if args.activity == "create":
        observed = {
            "syntheticInput": create_fixture(args.destination),
            "packageCreated": False,
            "nativeExecution": False,
            "installed": False,
            "productReady": False,
        }
    else:
        observed = inspect_package(builder.read_control(args.package, MAX_PACKAGE))
    print(json.dumps(observed, sort_keys=True))


if __name__ == "__main__":
    main()
