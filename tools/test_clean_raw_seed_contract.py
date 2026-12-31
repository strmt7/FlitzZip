"""Exact source-only contract for the isolated original Raw FLZIP seed.

No native compiler, package, legacy executable, scanner or installation runs.
The v1 and fixed ordinary v3 fixtures follow the existing documented wire.
Role pins bind exact extent, body SHA-256, and framed Git SHA-256 only;
this held-byte test does not assert legacy Git object addresses.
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
        "8ed944dddd4124338db37c7f271c1eadbc904ba9ad0ee86b737b256242e2b039",
    ),
    "flzip_raw_core.cpp": (
        5691,
        "75d6cca6777df646063ff74ce5dc1896236798827db46c2c520bf037aa1191dd",
        "5a60824a13424622ebdc16926cee29391b63486287507054da5e768b6461e8b2",
    ),
    "flzip_raw_contract.cpp": (
        5617,
        "66eee43a583df63d050f6a410af6a520e429e99d5a4705730f8ee270a2d2dd25",
        "5c20e7a1096d8a9b3fc95b6a4bfc62d448182bf4bef564fda6a1e5cc992f9bc1",
    ),
    "CMakeLists.txt": (
        5179,
        "f12a0999c8b2129234395265881a22821e6a28f7def434e97f3ec6b8fa104139",
        "fb9578de54bca74f154ded8241fea40b1fb52918ed49430f46070883a85d280f",
    ),
    "README.md": (
        8581,
        "caace664c76a21b4b0e63b235df1fb8cdeb4a1fcd2abbe4718edbb975ed17f0d",
        "9080d9a05165b25e2d548181807ff5a15bb28e06b2315a0338f92005c3494a33",
    ),
    "flzip_raw_v3_fixture_restore.hpp": (
        2738,
        "7e60eb3aedb69afd9e0e7000913557769e8758a4cacb953b2128610c539f2a9b",
        "300d8b8c37788e38206eaa8f251f8c5da113f7d1557fce04680a71bce105b124",
    ),
    "flzip_raw_cross_contract.cpp": (
        8744,
        "5603b08dcbb08f57021be7dc9d57042fe4cca31b7deaf871146a70d655e21bb9",
        "b59b1863c907b8fa9a99861788c33ad7855f464a279df34b3adb5b187df563c7",
    ),
    "flzip_raw_multi.cpp": (
        15362,
        "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
        "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c",
    ),
    "flzip_raw_multi.hpp": (
        2451,
        "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
        "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7",
    ),
    "flzip_raw_multi_contract.cpp": (
        19073,
        "218831d8c78fe772ddfd5d7478f682b639c6be3ad3e68bcd69b3e01492b179a4",
        "3ccb13e7baeb5bd43ca4202ec6be92daaec20dd9d66e32dd25b4c53f2381e1ca",
    ),
    "flzip_raw_extract.cpp": (
        2085,
        "a4a0fb76c9b7bac079ccc6f55452ed2d5e262c052397a5553d75baefe5f3eb09",
        "b50c96afb882cd7a3b3764160f907b837e7017653cb2c5f5563163454c2fb828",
    ),
    "flzip_raw_extract_controller.hpp": (
        16615,
        "493a614330711e429804be3a7fe37c6d509592dc410c087be3d57e90f931092d",
        "be7bd08cf8f73c0a6164ee05bc05e8f7e08ed7c31b94ff42b7302b2a96e46c88",
    ),
    "flzip_raw_extract.hpp": (
        6808,
        "9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22",
        "aea6fc9e910b9e54a8971eabd47f3e5102a0000dc81468654b69c5aa82b96fa4",
    ),
    "flzip_raw_extract_contract.cpp": (
        35994,
        "d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac",
        "a4548c77b9b40ebda787f384da9191a470161a6524173abf16e7cf5a9d353296",
    ),
    "flzip_raw_extract_native_tree.hpp": (
        32053,
        "8e407976b941c292cd03020fb0fa1d6f97d79853990e3f10bf5171f49add0eb6",
        "fb0bd03c4cf051845f69c10cd30ec0ba64f07f4d7c05563e83eda82544b47792",
    ),
    "flzip_raw_extract_native_tree_contract.cpp": (
        22362,
        "5224a2199408a621f03eeef3c87c2443d18965a42dd6d23fed9730596111b7ae",
        "91bc08fbe90b1420626d70b08dbd298aa2dc88fe9ad8ac1f6b5f8171988a013d",
    ),
    "flzip_raw_extract_win32_directory_records.hpp": (
        6856,
        "a1a6586a47b06b70a2a8b20075df6e4266dd23ddfc1e5ecf2b2ce7f536f5d912",
        "e37fb7250fa36139173ae89c25e02bafdeeff0b04ab196b8ad469e6bbb4c569e",
    ),
    "flzip_raw_extract_win32_directory_records_contract.cpp": (
        8155,
        "4d513b74744aab41c2e2b74fabbb48846845d78464825c8e17290005022a8eee",
        "c9a5d468b5d1b452494c5befdcffac8367821c75c22904337ac75bc41ada6839",
    ),
    "flzip_raw_extract_win32_transport.hpp": (
        22917,
        "d0f5c768f39be5ab1fafe2d80b1da71303b811e08adc8547e84af0a6bf3a7903",
        "52f503543b64f7feebf6fc0653ca0f6067de63d78c2afc904f95789788024d61",
    ),
    "flzip_raw_extract_win32_hosted_parent.hpp": (
        21558,
        "c2b0f054cc134c9d7e4c40886f4bff63b87cc422d398cb36244a03fd4eb1f9ed",
        "4f993fe98bde407f4faee8f710c9ade41d876e0b64764c2836db04266cc29dee",
    ),
    "flzip_raw_extract_win32_hosted_fixture.cpp": (
        13590,
        "dfc7bcd8784ca7cfd0bc1987f9c684f8dc80e9321e3eae0c028328377b94b345",
        "c583de9ebf4afc13a8782a2f0b2a61d5197f7af01da9465e9ab59e2f854ef3c1",
    ),
}
ROOT = Path(__file__).resolve().parents[1] / "clean_product"


def pin(body):
    frame = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return (
        len(body),
        hashlib.sha256(body).hexdigest(),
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
        self.assertEqual(len(self.bodies), 21)

    def test_strong_pin_known_answer(self):
        self.assertEqual(
            pin(b"abc"),
            (
                3,
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
                "c1cf6e465077930e88dc5136641d402f72a229ddd996f627d60e9639eaba35a6",
            ),
        )

    def test_refuse_missing_extra_tampered(self):
        missing = dict(self.bodies)
        del missing["flzip_raw_core.hpp"]
        extra = dict(self.bodies, foreign=b"")
        changed = dict(self.bodies)
        changed["flzip_raw_core.cpp"] += b"\n"
        changed_same = dict(self.bodies)
        body = changed_same["flzip_raw_core.cpp"]
        changed_same["flzip_raw_core.cpp"] = bytes((body[0] ^ 1,)) + body[1:]
        changed_cross = dict(self.bodies)
        changed_cross["flzip_raw_v3_fixture_restore.hpp"] += b"\n"
        changed_multi = dict(self.bodies)
        changed_multi["flzip_raw_multi.cpp"] += b"\n"
        changed_extract = dict(self.bodies)
        changed_extract["flzip_raw_extract.cpp"] += b"\n"
        changed_native = dict(self.bodies)
        changed_native["flzip_raw_extract_win32_transport.hpp"] += b"\n"
        for bad in (
            missing,
            extra,
            changed,
            changed_same,
            changed_cross,
            changed_multi,
            changed_extract,
            changed_native,
        ):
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
        self.assertIn("add_library(flitzzip_clean_raw_v1_multi STATIC flzip_raw_multi.cpp flzip_raw_multi.hpp)", flat)
        self.assertIn("add_executable(flitzzip_clean_raw_v1_multi_contract flzip_raw_multi_contract.cpp)", flat)
        self.assertIn(
            "target_link_libraries(flitzzip_clean_raw_v1_multi_contract PRIVATE flitzzip_clean_raw_v1_multi)",
            flat,
        )
        self.assertIn("add_test(NAME clean_raw_v1_multi_contract COMMAND flitzzip_clean_raw_v1_multi_contract)", flat)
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
        self.assertEqual(re.findall(pattern, self.bodies["flzip_raw_multi.hpp"], re.M), [])
        for name in ("flzip_raw_multi.cpp", "flzip_raw_multi_contract.cpp"):
            self.assertEqual(re.findall(pattern, self.bodies[name], re.M), [b"flzip_raw_multi.hpp"])
        self.assertEqual(re.findall(pattern, self.bodies["flzip_raw_extract.hpp"], re.M), [b"flzip_raw_multi.hpp"])
        self.assertEqual(
            re.findall(pattern, self.bodies["flzip_raw_extract.cpp"], re.M), [b"flzip_raw_extract_controller.hpp"]
        )
        for name in ("flzip_raw_extract_controller.hpp", "flzip_raw_extract_contract.cpp"):
            self.assertEqual(re.findall(pattern, self.bodies[name], re.M), [b"flzip_raw_extract.hpp"])
        native_edges = {
            "flzip_raw_extract_native_tree.hpp": [b"flzip_raw_extract.hpp"],
            "flzip_raw_extract_native_tree_contract.cpp": [b"flzip_raw_extract_native_tree.hpp"],
            "flzip_raw_extract_win32_directory_records.hpp": [b"flzip_raw_extract_native_tree.hpp"],
            "flzip_raw_extract_win32_directory_records_contract.cpp": [
                b"flzip_raw_extract_win32_directory_records.hpp",
            ],
            "flzip_raw_extract_win32_transport.hpp": [
                b"flzip_raw_extract_native_tree.hpp",
                b"flzip_raw_extract_win32_directory_records.hpp",
            ],
            "flzip_raw_extract_win32_hosted_parent.hpp": [b"flzip_raw_extract_win32_transport.hpp"],
            "flzip_raw_extract_win32_hosted_fixture.cpp": [b"flzip_raw_extract_win32_hosted_parent.hpp"],
        }
        for name, edges in native_edges.items():
            self.assertEqual(re.findall(pattern, self.bodies[name], re.M), edges)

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

    def test_fixed_native_cross_emitter_contract(self):
        archive = fixture()
        prefix = b"ZIP_CLEAN_RAW_CROSS_V1_EMIT state=PASS logical=5 wire_version=1 method=0 wire="
        line = prefix + archive.hex().encode("ascii") + b"\n"
        self.assertEqual(len(line), 289)
        self.assertEqual(
            hashlib.sha256(line).hexdigest(),
            "093eb1742a234a4d5523396285039857192b9904b72ccc7dd1186c01cad85936",
        )
        source = self.bodies["flzip_raw_cross_contract.cpp"]
        self.assertEqual(source.count(b'if (argc == 2 && mode == "--emit-v1")'), 1)
        self.assertEqual(source.count(prefix), 1)
        self.assertNotIn(b"<filesystem>", source)

    def test_independent_fixed_existing_multifile_wire(self):
        # Independent append-only ordinary v1 geometry, matching prereg C2/C4.
        def multi(members):
            body = bytearray()
            index = bytearray(struct.pack("<4sII", b"SUZP", 1, len(members)))
            for name, payload in sorted(members):
                extent = len(payload)
                index.extend(struct.pack("<H", len(name)) + name)
                index.extend(
                    struct.pack("<BQQQII", 0, extent, len(body), extent, binascii.crc32(payload), int(bool(payload)))
                )
                if payload:
                    index.extend(struct.pack("<BBIQI", 0, 0, extent, 0, extent))
                body.extend(payload)
            return bytes(body + index + struct.pack("<4sIQQ", b"SUZF", 1, len(body), len(index)))

        two = multi(((b"z.bin", b"\x00\xff"), (b"a.txt", b"\x01\x02\x03")))
        empty = multi(((b"empty.bin", b""), (b"data.bin", b"\x00\x01\x02\x03")))
        self.assertEqual(len(two), 157)
        self.assertEqual(len(empty), 145)
        self.assertEqual(
            hashlib.sha256(two).hexdigest(),
            "ae73755211b14675787e6e21d4914e171537cab81ce383b567c9a6a1bf61912e",
        )
        self.assertEqual(
            hashlib.sha256(empty).hexdigest(),
            "1b57f2f79aa763aa58491d03b9c15f11e4b2b1d4383c0e83d933f291ae0a8fae",
        )

    def test_isolated_extraction_owner_protocol_graph(self):
        cmake = self.bodies["CMakeLists.txt"].decode("utf-8", "strict")
        flat = re.sub(r"\s+", " ", cmake)
        self.assertIn(
            "add_library(flitzzip_clean_raw_v1_extract STATIC flzip_raw_extract.cpp "
            "flzip_raw_extract.hpp flzip_raw_extract_controller.hpp)",
            flat,
        )
        self.assertIn(
            "target_link_libraries(flitzzip_clean_raw_v1_extract PUBLIC flitzzip_clean_raw_v1_multi)",
            flat,
        )
        self.assertIn(
            "add_executable(flitzzip_clean_raw_v1_extract_contract flzip_raw_extract_contract.cpp)",
            flat,
        )
        self.assertIn(
            "target_link_libraries(flitzzip_clean_raw_v1_extract_contract PRIVATE flitzzip_clean_raw_v1_extract)",
            flat,
        )
        self.assertIn(
            "add_test(NAME clean_raw_v1_extract_contract COMMAND flitzzip_clean_raw_v1_extract_contract)",
            flat,
        )

    def test_isolated_native_shape_and_explicit_windows_compile_only_graph(self):
        cmake = self.bodies["CMakeLists.txt"].decode("utf-8", "strict")
        flat = re.sub(r"\s+", " ", cmake)
        for test, target in (
            ("clean_raw_v1_native_tree_contract", "flitzzip_clean_raw_v1_native_tree_contract"),
            ("clean_raw_directory_records_contract", "flitzzip_clean_raw_directory_records_contract"),
        ):
            self.assertIn(f"add_test(NAME {test} COMMAND {target})", flat)
            self.assertIn(f"target_link_libraries({target} PRIVATE flitzzip_clean_raw_v1_extract)", flat)
        gate = 'if(WIN32 AND MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_GENERATOR_PLATFORM STREQUAL "x64")'
        self.assertIn(gate, flat)
        target = "flitzzip_clean_raw_win32_native_compile_contract"
        self.assertIn(
            f"add_executable({target} EXCLUDE_FROM_ALL flzip_raw_extract_win32_transport.hpp "
            "flzip_raw_extract_win32_hosted_parent.hpp flzip_raw_extract_win32_hosted_fixture.cpp)",
            flat,
        )
        self.assertIn(
            f"target_link_libraries({target} PRIVATE flitzzip_clean_raw_v1_extract ntdll advapi32)",
            flat,
        )
        self.assertIn(f"target_compile_features({target} PRIVATE cxx_std_20)", flat)
        self.assertIn(f"target_compile_options({target} PRIVATE /W4 /WX /permissive- /sdl)", flat)
        self.assertNotRegex(flat, rf"add_test\([^)]*{target}")
        self.assertNotRegex(flat, r"(?i)(add_custom_command|add_custom_target|execute_process|install)\(")


if __name__ == "__main__":
    unittest.main()
