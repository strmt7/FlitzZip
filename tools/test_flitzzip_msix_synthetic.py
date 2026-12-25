"""Original bounded synthetic MSIX fixture tests; no native tools or install."""

import base64
import hashlib
import struct
import tempfile
import unittest
import zlib
from pathlib import Path

import flitzzip_msix_synthetic as fixture


def authored_archive(payloads, corrupt_block=False):
    """Independent all-stored ZIP64 fixture, not a MakeAppx invocation."""
    local = bytearray()
    central = bytearray()
    blocks = []
    data = dict(payloads)
    names = list(data)
    for name in names:
        body = data[name]
        h = base64.b64encode(hashlib.sha256(body).digest()).decode("ascii")
        if corrupt_block and name == names[0]:
            h = base64.b64encode(bytes(32)).decode("ascii")
        blocks.append(f'<File Name="{name}" Size="{len(body)}" LfhSize="{30 + len(name)}"><Block Hash="{h}"/></File>')
    data["AppxBlockMap.xml"] = (
        '<BlockMap xmlns="http://schemas.microsoft.com/appx/2010/blockmap" '
        'xmlns:b4="http://schemas.microsoft.com/appx/2021/blockmap" IgnorableNamespaces="b4" '
        'HashMethod="http://www.w3.org/2001/04/xmlenc#sha256">' + "".join(blocks) + "</BlockMap>"
    ).encode("ascii")
    data["[Content_Types].xml"] = (
        '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        '<Default Extension="exe" ContentType="application/x-msdownload"/>'
        '<Default Extension="png" ContentType="image/png"/>'
        '<Default Extension="xml" ContentType="application/vnd.ms-appx.manifest+xml"/>'
        '<Override PartName="/AppxBlockMap.xml" ContentType="application/vnd.ms-appx.blockmap+xml"/>'
        "</Types>"
    ).encode("ascii")
    for path, body in data.items():
        name = path.encode("ascii")
        crc = zlib.crc32(body)
        offset = len(local)
        local.extend(struct.pack("<IHHHHHIIIHH", 0x04034B50, 45, 8, 0, 0, 0, 0, 0, 0, len(name), 0))
        local.extend(name + body)
        local.extend(struct.pack("<IIQQ", 0x08074B50, crc, len(body), len(body)))
        central.extend(
            struct.pack(
                "<IHHHHHHIIIHHHHHII",
                0x02014B50,
                45,
                45,
                8,
                0,
                0,
                0,
                crc,
                0xFFFFFFFF,
                0xFFFFFFFF,
                len(name),
                28,
                0,
                0,
                0,
                0,
                0xFFFFFFFF,
            )
        )
        central.extend(name + struct.pack("<HHQQQ", 1, 24, len(body), len(body), offset))
    start = len(local)
    end = start + len(central)
    terminal = struct.pack("<IQHHIIQQQQ", 0x06064B50, 44, 45, 45, 0, 0, 8, 8, len(central), start)
    locator = struct.pack("<IIQI", 0x07064B50, 0, end, 1)
    eof = struct.pack("<IHHHHIIH", 0x06054B50, 65535, 65535, 65535, 65535, 0xFFFFFFFF, 0xFFFFFFFF, 0)
    return bytes(local + central + terminal + locator + eof)


class SyntheticMsixTests(unittest.TestCase):
    def test_exact_payload_and_pe(self):
        data = fixture.payloads()
        self.assertEqual(len(data), 6)
        self.assertEqual(sum(map(len, data.values())), 5901)
        self.assertEqual(
            hashlib.sha256(data["AppxManifest.xml"]).hexdigest(),
            "6f33af2d6515f36ed8793838028cb20649bc8d51a50fdb01b85ff4388a65df9d",
        )
        for name, subsystem in fixture.EXES.items():
            body = data[name]
            self.assertEqual(hashlib.sha256(body).hexdigest(), fixture.PE_PINS[subsystem])
            self.assertEqual(fixture.pe_geometry(body, subsystem)["relocationRva"], 4128)

    def test_closed_create_and_refuse_existing(self):
        with tempfile.TemporaryDirectory() as work:
            dest = Path(work).resolve() / "synthetic"
            records = fixture.create_fixture(dest)
            self.assertEqual(set(records), set(fixture.payloads()))
            self.assertTrue(all(set(row) == {"bytes", "sha256"} for row in records.values()))
            with self.assertRaises(ValueError):
                fixture.create_fixture(dest)
            self.assertEqual((dest / "AppxManifest.xml").read_bytes(), fixture.payloads()["AppxManifest.xml"])

    def test_independent_unsigned_structure_and_corruption(self):
        data = fixture.payloads()
        raw = authored_archive(data)
        receipt = fixture.inspect_package(raw)
        self.assertTrue(receipt["unsigned"])
        self.assertEqual(receipt["verifiedBlockMapEntries"], 6)
        self.assertFalse(receipt["productReady"])
        with self.assertRaises(ValueError):
            fixture.inspect_package(authored_archive(data, corrupt_block=True))
        for bad in (b"", raw[:-1], raw + b"\0", raw[:14] + b"\x01" + raw[15:]):
            with self.subTest(extent=len(bad)), self.assertRaises((ValueError, struct.error)):
                fixture.inspect_package(bad)


if __name__ == "__main__":
    unittest.main()
