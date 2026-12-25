"""Reproduce the two wimlib header edits without loading or extracting binaries."""

from __future__ import annotations

import gzip
import hashlib
import io
import stat
import tarfile
import unittest
import zipfile
from pathlib import Path

from tools.json_input import decode_json
from tools.vendor_imports import bounded_input

ROOT = Path(__file__).resolve().parents[1]
UPSTREAM = "third_party/upstream/wimlib/1.14.5/"
SOURCE = "wimlib-1.14.5.tar.gz"
BINARY = "wimlib-1.14.5-windows-x86_64-bin.zip"
HEADER = "third_party/wimlib/wimlib.h"
SOURCE_SHA = "84221a3abd5b91228f15f8e6065c335a336237b5738197b75bf419eea561a194"
BINARY_SHA = "2f446d6fa3866582175f1a22a7be198eeee0aec7aba5b4e04ad25c99eae2d265"
DLL_SHA = "ba853ee1e3fc5f5798581f02e8e066ba07a0a2375f0bf444fe981431fd508495"
PRISTINE = "3769368886f5efc0e62ae2ecd7270697c57e21639b35808f70def87cec9dadc6"
HISTORICAL = "76ff273fb0c89fd2fd084f0467b1146afb3228db9372d4193432f13c2871f67e"
CURRENT = "d5f8365b08397fcf5d84abceacf7a5e238ff3daad01a15da91e453399867d8d2"
FIXTURE_SHA = "10bb3b285dc2b9e4eca9f1dcb68a74873e9a7aaf096fa80b7f60977f6cd5366f"
LIMIT = 8 * 1024 * 1024


def checked(data: bytes, digest: str) -> bytes:
    """Check exact bytes before parsing the version-locked input."""
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError("wimlib provenance digest mismatch")
    return data


def source_header() -> bytes:
    """Read just the regular upstream header from the pinned source package."""
    package = checked(bounded_input(ROOT, UPSTREAM + SOURCE, LIMIT), SOURCE_SHA)
    with gzip.GzipFile(fileobj=io.BytesIO(package)) as compressed:
        payload = compressed.read(LIMIT + 1)
    if len(payload) > LIMIT:
        raise ValueError("oversized source")
    with tarfile.open(fileobj=io.BytesIO(payload), mode="r:") as source:
        (header,) = (m for m in source if m.name == "wimlib-1.14.5/include/wimlib.h")
        if not header.isfile() or header.size != 200492:
            raise ValueError("unexpected source header")
        stream = source.extractfile(header)
        if stream is None:
            raise ValueError("unreadable header")
        with stream:
            return checked(stream.read(header.size + 1), PRISTINE)


def member(package: zipfile.ZipFile, name: str, size: int) -> bytes:
    """Do not unpack the package or admit duplicate, linked or unexpected entries."""
    (entry,) = (m for m in package.infolist() if m.filename == name)
    if not stat.S_ISREG(entry.external_attr >> 16) or entry.file_size != size:
        raise ValueError("unexpected package member")
    return package.read(entry)


def replay(data: bytes, edits: list[dict], output_sha: str) -> bytes:
    """Only literal ordered byte ranges, no search, fuzzy patch or normalization."""
    cursor = 0
    result = bytearray()
    for edit in edits:
        offset = edit["offset"]
        before = edit["old"].encode("ascii")
        if offset < cursor or not before or not data.startswith(before, offset):
            raise ValueError("header preimage mismatch")
        result.extend(data[cursor:offset])
        if len(result) != edit["postOffset"]:
            raise ValueError("header postimage offset mismatch")
        result.extend(edit["replacement"].encode("ascii"))
        cursor = offset + len(before)
    result.extend(data[cursor:])
    return checked(bytes(result), output_sha)


class WimlibHeaderProvenance(unittest.TestCase):
    """No executable loading, signing decision or scanner exemption."""

    def test_source_binary_and_checked_in_header(self) -> None:
        original = source_header()
        package = checked(bounded_input(ROOT, UPSTREAM + BINARY, LIMIT), BINARY_SHA)
        with zipfile.ZipFile(io.BytesIO(package)) as archive:
            self.assertEqual(member(archive, "devel/wimlib.h", 200492), original)
            checked(member(archive, "libwim-15.dll", 497678), DLL_SHA)
        fixture = bounded_input(ROOT, "tools/fixtures/wimlib-header-v1.json", 8192)
        record = decode_json(checked(fixture.replace(b"\r\n", b"\n"), FIXTURE_SHA))
        if not isinstance(record, dict):
            raise ValueError("unexpected patch record")
        first = record["adaptation"]["edits"]
        second = record["brand"]["edits"]
        self.assertEqual((len(first), len(second)), (8, 1))
        historical = replay(original, first, HISTORICAL)
        current = replay(historical, second, CURRENT)
        self.assertEqual(current, bounded_input(ROOT, HEADER, 200664))
        self.assertEqual(historical[:58809] + b"Flitz" + historical[58814:], current)
        with self.assertRaises(ValueError):
            replay(original, first[:-1], HISTORICAL)
        with self.assertRaises(ValueError):
            replay(historical, [], CURRENT)

    def test_local_header_record_is_current_not_historical(self) -> None:
        checksums = bounded_input(ROOT, UPSTREAM + "SHA256SUMS", 1024)
        fixture = "73DBAEADD71D6A9A498D477FBEBF67A503A9A2C71F517C0E6765999D6FBDE05C"
        expected = (
            (BINARY, BINARY_SHA),
            (SOURCE, SOURCE_SHA),
            ("libwim-15.dll", DLL_SHA),
            (HEADER, CURRENT),
            ("tests/fixtures/wim/basic.wim", fixture),
        )
        lf = "".join(f"{name}  {digest.upper()}\n" for name, digest in expected).encode("ascii")
        self.assertIn(checksums, (lf, lf.replace(b"\n", b"\r\n")))

    def test_documented_active_header(self) -> None:
        lines = bounded_input(ROOT, "docs/third-party.md", 65536).decode("utf-8").splitlines()
        section = lines[lines.index("## wimlib 1.14.5") + 1 :]
        end = next((i for i, line in enumerate(section) if line.startswith("## ")), len(section))
        active = [line for line in section[:end] if line.startswith("- Active header SHA-256:")]
        self.assertEqual(active, [f"- Active header SHA-256: `{CURRENT}`"])
