"""Exact source-only contract for the isolated original Raw FLZIP seed.

No native compiler, package, legacy executable, scanner or installation runs.
The v1 and fixed ordinary v3 fixtures follow the existing documented wire.
"""

import binascii
import hashlib
import os
import re
import stat
import struct
import unittest
from pathlib import Path
from types import SimpleNamespace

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
        2190,
        "a46af9e8556d7cf9ac20f69d6541d6cc23dfb088d4c35adebaa67c9ea5ed5ed3",
        "78510f56fcda729ac56c6e37a32cce72e78c4bc8",
        "ea7e0a348c406acabc582f511f9fd48e1a5e2c761dab2fb54030de34f6e4ccad",
    ),
    "README.md": (
        3136,
        "c9b055e0b2a37bd5228980499567d12b3a3096898c4b262dc42bf6de0747a529",
        "17c8cc49fa1e72f444813182d35b1d3235d5acdb",
        "a5f34454eeb190616d5f3300e96d2ce7d7539b1232e5f9006320e1a07bd16847",
    ),
    "flzip_raw_v3_fixture_restore.hpp": (
        2738,
        "7e60eb3aedb69afd9e0e7000913557769e8758a4cacb953b2128610c539f2a9b",
        "f40701bab1edb3418c80d267143f0ac63b632cbb",
        "300d8b8c37788e38206eaa8f251f8c5da113f7d1557fce04680a71bce105b124",
    ),
    "flzip_raw_cross_contract.cpp": (
        7675,
        "743e5c4219303609fff44be9d1b71f25d2aeb5a296449061f0639fecb74c6607",
        "e5af3a218e4fc7737cce0c55a64c7fadb46939b2",
        "67e7ab415cafd398bd9ca72ae434117a50984c724645412195612d12650c02bd",
    ),
}
ROOT = Path(__file__).resolve().parents[1] / "clean_product"


def pin(body):
    frame = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return (
        len(body),
        hashlib.sha256(body).hexdigest(),
        hashlib.sha1(frame, usedforsecurity=False).hexdigest(),
        hashlib.sha256(frame).hexdigest(),
    )


def ordinary(st, directory=False):
    mode = stat.S_ISDIR(st.st_mode) if directory else stat.S_ISREG(st.st_mode)
    return mode and not (getattr(st, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0))


MARK_FIELDS = (
    "st_dev",
    "st_ino",
    "st_mode",
    "st_size",
    "st_nlink",
    "st_mtime_ns",
    "st_ctime_ns",
)
WINDOWS_MARK_FIELDS = ("st_birthtime_ns", "st_file_attributes", "st_reparse_tag")


def mark(st, windows=False):
    fields = MARK_FIELDS + (WINDOWS_MARK_FIELDS if windows else ())
    return tuple(getattr(st, field) for field in fields)


def cross_view(named, held, windows):
    # CPython 3.13 on Windows returns birthtime in named lstat().st_ctime_ns
    # but FILE_BASIC_INFO.ChangeTime for held fstat().st_ctime_ns. Compare the
    # explicit birthtime and every other exact field across those API views;
    # the complete mark, including ctime, is still compared within each view.
    a, b = mark(named, windows), mark(held, windows)
    equal = sum(1 << i for i, (x, y) in enumerate(zip(a, b, strict=True)) if x == y)
    full = (1 << len(a)) - 1
    required = full ^ (1 << MARK_FIELDS.index("st_ctime_ns")) if windows else full
    admitted = (equal & required) == required and ordinary(named) and ordinary(held)
    if windows:
        admitted = admitted and named.st_dev != 0 and named.st_ino != 0 and named.st_ctime_ns == named.st_birthtime_ns
    return admitted, equal, full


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
    windows = os.name == "nt"
    named_mark = mark(before, windows)
    fd = os.open(path, flags)
    try:
        held = os.fstat(fd)
        admitted, equal, full = cross_view(before, held, windows)
        if equal != full or not admitted:
            print(
                f"FLITZ_CLEAN_SOURCE_CROSS_VIEW role={tuple(ROLES).index(name)} "
                f"fields={full.bit_length()} equal_mask={equal} windows={int(windows)} admitted={int(admitted)}"
            )
        if not admitted:
            raise ValueError("changed clean source role")
        held_mark = mark(held, windows)
        first = read_exact(fd, expected[0])
        if mark(os.fstat(fd), windows) != held_mark or os.lseek(fd, 0, os.SEEK_SET):
            raise ValueError("changed clean source role")
        second = read_exact(fd, expected[0])
        if first != second or mark(os.fstat(fd), windows) != held_mark or mark(path.lstat(), windows) != named_mark:
            raise ValueError("changed clean source role")
    finally:
        os.close(fd)
    if mark(path.lstat(), windows) != named_mark:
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
        if mark(ROOT.lstat(), os.name == "nt") != mark(before, os.name == "nt"):
            raise ValueError("changed clean source root")
        verify_roles(cls.bodies)

    def test_exact_source_roster(self):
        verify_roles(self.bodies)
        self.assertEqual(len(self.bodies), 7)

    def test_refuse_missing_extra_tampered(self):
        missing = dict(self.bodies)
        del missing["flzip_raw_core.hpp"]
        extra = dict(self.bodies, foreign=b"")
        changed = dict(self.bodies)
        changed["flzip_raw_core.cpp"] += b"\n"
        changed_cross = dict(self.bodies)
        changed_cross["flzip_raw_v3_fixture_restore.hpp"] += b"\n"
        for bad in (missing, extra, changed, changed_cross):
            with self.assertRaises(ValueError):
                verify_roles(bad)

    def test_exact_windows_cross_view_and_posix_marks(self):
        values = {
            "st_dev": 17,
            "st_ino": 29,
            "st_mode": stat.S_IFREG | 0o600,
            "st_size": 5,
            "st_nlink": 1,
            "st_mtime_ns": 10,
            "st_ctime_ns": 11,
            "st_birthtime_ns": 11,
            "st_file_attributes": 0,
            "st_reparse_tag": 0,
        }
        named = SimpleNamespace(**values)
        held = SimpleNamespace(**dict(values, st_ctime_ns=13))
        self.assertEqual(cross_view(named, held, True), (True, 959, 1023))
        self.assertEqual(cross_view(named, held, False), (False, 63, 127))
        self.assertNotEqual(mark(named, True), mark(held, True))
        inconsistent_named = SimpleNamespace(**dict(values, st_ctime_ns=13))
        self.assertFalse(cross_view(inconsistent_named, held, True)[0])
        self.assertEqual(cross_view(named, named, False), (True, 127, 127))
        self.assertEqual(cross_view(named, named, True), (True, 1023, 1023))
        for field in MARK_FIELDS + WINDOWS_MARK_FIELDS:
            if field == "st_ctime_ns":
                continue
            changed = SimpleNamespace(**dict(values, **{field: values[field] + 1}))
            self.assertFalse(cross_view(named, changed, True)[0], field)
        for field in ("st_dev", "st_ino"):
            unknown = SimpleNamespace(**dict(values, **{field: 0}))
            self.assertFalse(cross_view(unknown, unknown, True)[0], field)
        reparse = SimpleNamespace(**dict(values, st_file_attributes=stat.FILE_ATTRIBUTE_REPARSE_POINT))
        self.assertFalse(cross_view(reparse, reparse, True)[0])

    def test_isolated_static_target_shape(self):
        cmake = self.bodies["CMakeLists.txt"].decode("utf-8", "strict")
        flat = re.sub(r"\s+", " ", cmake)
        self.assertIn("add_library(flitzzip_clean_raw_v1 STATIC ", flat)
        self.assertIn("add_executable(flitzzip_clean_raw_v1_contract ", flat)
        self.assertIn(
            "target_link_libraries(flitzzip_clean_raw_v1_contract PRIVATE flitzzip_clean_raw_v1)",
            flat,
        )
        self.assertIn("add_test(NAME clean_raw_v1_contract ", flat)
        self.assertIn(
            "add_executable(flitzzip_clean_raw_v3_cross_contract flzip_raw_cross_contract.cpp "
            "flzip_raw_v3_fixture_restore.hpp)",
            flat,
        )
        self.assertIn(
            "target_link_libraries(flitzzip_clean_raw_v3_cross_contract PRIVATE flitzzip_clean_raw_v1)",
            flat,
        )
        self.assertIn(
            "add_test(NAME clean_raw_v3_cross_contract COMMAND flitzzip_clean_raw_v3_cross_contract --neutral)",
            flat,
        )
        self.assertIsNone(re.search(r"(?im)^\s*(include|add_subdirectory|find_package|install)\s*\(", cmake))

    def test_exact_quoted_source_edges(self):
        pattern = rb'^#include "([^"]+)"$'
        expected = [b"flzip_raw_core.hpp"]
        for name in ("flzip_raw_core.cpp", "flzip_raw_contract.cpp"):
            self.assertEqual(re.findall(pattern, self.bodies[name], re.M), expected)
        self.assertEqual(re.findall(pattern, self.bodies["flzip_raw_core.hpp"], re.M), [])
        self.assertEqual(re.findall(pattern, self.bodies["flzip_raw_v3_fixture_restore.hpp"], re.M), expected)
        self.assertEqual(
            re.findall(pattern, self.bodies["flzip_raw_cross_contract.cpp"], re.M),
            [b"flzip_raw_core.hpp", b"flzip_raw_v3_fixture_restore.hpp"],
        )

    def test_independent_fixed_existing_wire(self):
        archive = fixture()
        self.assertEqual(len(archive), 105)
        self.assertEqual(binascii.crc32(archive[:5]), 0xB98934C0)
        self.assertEqual(
            hashlib.sha256(archive).hexdigest(),
            "9434c06b1db5db65bcfca96854e8daf96ade404297443492cb8e9a8252ebb30f",
        )


    def test_independent_fixed_existing_v3_wire(self):
        old = fixture()
        ordinary_v3 = bytearray(old)
        struct.pack_into("<I", ordinary_v3, 9, 3)
        struct.pack_into("<I", ordinary_v3, 85, 3)
        self.assertEqual(len(ordinary_v3), 105)
        self.assertEqual(ordinary_v3[63:65], b"\0\0")
        self.assertEqual([i for i, (a, b) in enumerate(zip(old, ordinary_v3, strict=True)) if a != b], [9, 85])
        self.assertEqual(
            hashlib.sha256(ordinary_v3).hexdigest(),
            "39267b6d045ed98d7d12d8fefd4eea9c6061bc39c4587e951a89d6c4d5db624b",
        )


if __name__ == "__main__":
    unittest.main()
