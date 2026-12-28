"""Exact source-only contract for the isolated original Raw FLZIP seed.

No native compiler, package, legacy executable, scanner or installation runs.
The fixture is independently constructed from the existing documented v1 wire.
"""

import binascii
import hashlib
import os
import re
import stat
import struct
import unittest
from pathlib import Path

ROLES = {
    "flzip_raw_core.hpp": (
        1251,
        "92bb57438f81040e003359f8645c2451e0b4038f2b9c6d63ea17ad18bf547710",
        "a6ce34a8f29921b6e1506dec00dd4b3f35176100",
        "8ed944dddd4124338db37c7f271c1eadbc904ba9ad0ee86b737b256242e2b039",
    ),
    "flzip_raw_core.cpp": (
        5691,
        "75d6cca6777df646063ff74ce5dc1896236798827db46c2c520bf037aa1191dd",
        "aa592ac9b97c87a14cbfbaadf320754e9e5e3f1f",
        "5a60824a13424622ebdc16926cee29391b63486287507054da5e768b6461e8b2",
    ),
    "flzip_raw_contract.cpp": (
        5617,
        "66eee43a583df63d050f6a410af6a520e429e99d5a4705730f8ee270a2d2dd25",
        "b66056ccf32f6881dddb908b00be4e11890e1926",
        "5c20e7a1096d8a9b3fc95b6a4bfc62d448182bf4bef564fda6a1e5cc992f9bc1",
    ),
    "CMakeLists.txt": (
        1840,
        "c18cda4bb185f8f7a41d7650cab63b742fd491ee21f05c9d53e228320c617ec0",
        "7da9e68f5a1225fc9c50978ac5d54d42ee2b23ee",
        "9e6bae4fd0f409f86726f6f2cc5627e9328c9c2f009ad3e7217e2bcd70540eff",
    ),
    "README.md": (
        2057,
        "96de757a434b98ed946437bb90eaef9b818b5c2beb752656bc2eb25c9f43d371",
        "5de8091dc02f25f9eebc8f48c2ef8b628d0610a5",
        "03b024337286d6b56a34cd94a2bfb0586f441c361a8510281fdb41033717870d",
    ),
}
ROOT = Path(__file__).resolve().parents[1] / "clean_product"


def pin(body):
    frame = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return (
        len(body),
        hashlib.sha256(body).hexdigest(),
        hashlib.sha1(frame).hexdigest(),
        hashlib.sha256(frame).hexdigest(),
    )


def ordinary(st, directory=False):
    mode = stat.S_ISDIR(st.st_mode) if directory else stat.S_ISREG(st.st_mode)
    return mode and not (
        getattr(st, "st_file_attributes", 0)
        & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0)
    )


def mark(st):
    return (
        st.st_dev,
        st.st_ino,
        st.st_mode,
        st.st_size,
        st.st_nlink,
        st.st_mtime_ns,
        st.st_ctime_ns,
    )


def read_exact(fd, extent):
    data = bytearray()
    while len(data) < extent:
        block = os.read(fd, min(4096, extent - len(data)))
        if not block:
            raise ValueError("short clean source role")
        data.extend(block)
    if os.read(fd, 1):
        raise ValueError("long clean source role")
    return bytes(data)


def read_role(name, expected):
    path = ROOT / name
    before = path.lstat()
    if not ordinary(before) or before.st_nlink != 1 or before.st_size != expected[0]:
        raise ValueError("nonordinary clean source role")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(path, flags)
    try:
        if mark(os.fstat(fd)) != mark(before):
            raise ValueError("changed clean source role")
        first = read_exact(fd, expected[0])
        if mark(os.fstat(fd)) != mark(before) or os.lseek(fd, 0, os.SEEK_SET):
            raise ValueError("changed clean source role")
        second = read_exact(fd, expected[0])
        if first != second or mark(os.fstat(fd)) != mark(before):
            raise ValueError("changed clean source role")
    finally:
        os.close(fd)
    if mark(path.lstat()) != mark(before):
        raise ValueError("changed named clean source role")
    return first


def verify_roles(bodies):
    if set(bodies) != set(ROLES):
        raise ValueError("clean source roster")
    if any(pin(bodies[name]) != expected for name, expected in ROLES.items()):
        raise ValueError("clean source pin")


def fixture():
    body = bytes.fromhex("1020304050")
    name = b"fixture.bin"
    crc = binascii.crc32(body)
    index = (
        struct.pack("<4sIIH", b"SUZP", 1, 1, len(name))
        + name
        + struct.pack("<BQQQII", 0, len(body), 0, len(body), crc, 1)
        + struct.pack("<BBIQI", 0, 0, len(body), 0, len(body))
    )
    return body + index + struct.pack("<4sIQQ", b"SUZF", 1, len(body), len(index))


class CleanRawSeedContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        before = ROOT.lstat()
        if not ordinary(before, directory=True):
            raise ValueError("nonordinary clean source root")
        if {path.name for path in ROOT.iterdir()} != set(ROLES):
            raise ValueError("clean source roster")
        cls.bodies = {name: read_role(name, expected) for name, expected in ROLES.items()}
        if mark(ROOT.lstat()) != mark(before):
            raise ValueError("changed clean source root")
        verify_roles(cls.bodies)

    def test_exact_source_roster(self):
        verify_roles(self.bodies)
        self.assertEqual(len(self.bodies), 5)

    def test_refuse_missing_extra_tampered(self):
        missing = dict(self.bodies)
        del missing["flzip_raw_core.hpp"]
        extra = dict(self.bodies, foreign=b"")
        changed = dict(self.bodies)
        changed["flzip_raw_core.cpp"] += b"\n"
        for bad in (missing, extra, changed):
            with self.assertRaises(ValueError):
                verify_roles(bad)

    def test_isolated_static_target_shape(self):
        cmake = self.bodies["CMakeLists.txt"].decode("utf-8", "strict")
        flat = re.sub(r"\s+", " ", cmake)
        self.assertIn("add_library(flitzzip_clean_raw_v1 STATIC ", flat)
        self.assertIn("add_executable(flitzzip_clean_raw_v1_contract ", flat)
        self.assertIn(
            "target_link_libraries(flitzzip_clean_raw_v1_contract PRIVATE "
            "flitzzip_clean_raw_v1)",
            flat,
        )
        self.assertIn("add_test(NAME clean_raw_v1_contract ", flat)
        self.assertIsNone(re.search(r"(?im)^\s*(include|add_subdirectory|find_package|install)\s*\(", cmake))

    def test_exact_quoted_source_edges(self):
        pattern = rb'^#include "([^"]+)"$'
        expected = [b"flzip_raw_core.hpp"]
        for name in ("flzip_raw_core.cpp", "flzip_raw_contract.cpp"):
            self.assertEqual(re.findall(pattern, self.bodies[name], re.M), expected)
        self.assertEqual(re.findall(pattern, self.bodies["flzip_raw_core.hpp"], re.M), [])

    def test_independent_fixed_existing_wire(self):
        archive = fixture()
        self.assertEqual(len(archive), 105)
        self.assertEqual(binascii.crc32(archive[:5]), 0xB98934C0)
        self.assertEqual(
            hashlib.sha256(archive).hexdigest(),
            "9434c06b1db5db65bcfca96854e8daf96ade404297443492cb8e9a8252ebb30f",
        )


if __name__ == "__main__":
    unittest.main()
