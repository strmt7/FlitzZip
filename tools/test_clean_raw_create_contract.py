"""Exact source-only contract for the independent original archive-create graph.

No CMake/native execution, filesystem creation, package, legacy linkage, or
retail/default claim. Existing clean Raw source helpers are deliberately reused.
"""

import binascii
import hashlib
import os
import re
import struct
import unittest
from pathlib import Path

from tools.test_clean_raw_seed_contract import cross_view, mark, ordinary, pin, read_exact

REPO = Path(__file__).resolve().parents[1]
CREATE_ROOT = REPO / "clean_product_create"
RAW_ROOT = REPO / "clean_product"
CREATE_ROLES = {
    "CMakeLists.txt": (
        3156,
        "0a8faef35fac69184520714a12ac44f32ba25327b75a5ff24ac314326f41054f",
        "ba228a1e2e412d45c01d822f729ecb5648d781cf",
        "50d8d3f6a55cdf9f3a7ecbc3b6212501d0332893adf1a5b850e99aef528ef565",
    ),
    "README.md": (
        3977,
        "cd039252c479fb557daa42726f32a458f2ee4d96876790bb51828ecea9176909",
        "0994d85f69c92ce1077733ec444ab63c8e48eb83",
        "8e7d3b707dfa3d3601d4e7c3caf221a9872b9d4ed2aab2c8664cc048c3f4c438",
    ),
    "flzip_raw_create.hpp": (
        8078,
        "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3",
        "017421fae232ea366bf83e86622f02f91c54fdae",
        "9e986a0106e4729d9f06e8ffffadce984f6bb0217ca93e7c9feab489a96048bc",
    ),
    "flzip_raw_create.cpp": (
        20359,
        "6eb0da9384e94f45d1d90a15e501cc1d84a4a47526affb5a618dcc17d677c43a",
        "0a761b06ac4328b7843bb80d1c80d1bddee6ad6c",
        "973058880f848fe9ca4fe8eebcb8a6fc1175a92f052c18df3b9b2d5646afa9ca",
    ),
    "flzip_raw_create_contract.cpp": (
        27402,
        "1132b2ddeeba4a0252d6ea65e6d42c1a56adc70a1a83f1c04f2cf1c20066ac4f",
        "19b8e7d0685e8ce222afbbc1a305acb789c51d61",
        "0a4f02a2bab8e9f14e28ca075efc370e5d81e76e27cb551b4155c5dfb52b70e5",
    ),
    "flzip_raw_create_native_shape.hpp": (
        37813,
        "3619d8265c57051605cde4195e397d2ac6e3669bceb1ae50a7d55885b5fd441c",
        "38e2313a6619768cccb57e864ef9dd1a1e7ed5b8",
        "e2ac91dc901f65746b7c4499f855937edfcb378344e8470d4cfc65d8850f9989",
    ),
    "flzip_raw_create_native_shape_contract.cpp": (
        38917,
        "af79415a282b4f3e6a1cf18cf46dfd4299df4691daea6d79c20cd490ca3b29c7",
        "8346c9b1b7e640a0e0e7be17edffc0dcd64ce2e6",
        "cc8c4a7175de29d90825719e6c1e72d55e8a57ec2a74a33ae2ffb44277cc7171",
    ),
}
RAW_ROLES = {
    "flzip_raw_multi.hpp": (
        2451,
        "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
        "a084e48f5dace8510504e98f32ebc8ebde205bac",
        "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7",
    ),
    "flzip_raw_multi.cpp": (
        15362,
        "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
        "246d2652aab1e5f1a209ce678f647595d4a6f3e8",
        "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c",
    ),
}


def read_fixed_role(root, name, expected):
    path = root / name
    before = path.lstat()
    windows = os.name == "nt"
    if not ordinary(before) or before.st_nlink != 1 or before.st_size != expected[0]:
        raise ValueError("nonordinary archive-create source role")
    named = mark(before, windows)
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(path, flags)
    try:
        held = os.fstat(fd)
        admitted, _, _ = cross_view(before, held, windows)
        if not admitted:
            raise ValueError("archive-create source custody")
        recorded = mark(held, windows)
        first = read_exact(fd, expected[0])
        if mark(os.fstat(fd), windows) != recorded or os.lseek(fd, 0, os.SEEK_SET):
            raise ValueError("changed archive-create source role")
        second = read_exact(fd, expected[0])
        if first != second or mark(os.fstat(fd), windows) != recorded or mark(path.lstat(), windows) != named:
            raise ValueError("changed archive-create source role")
    finally:
        os.close(fd)
    if mark(path.lstat(), windows) != named or pin(first) != expected:
        raise ValueError("archive-create source pin")
    return first


def verify_role_set(bodies, expected):
    if set(bodies) != set(expected) or any(pin(bodies[name]) != value for name, value in expected.items()):
        raise ValueError("archive-create closed source roster")


def read_roster(root, expected, *, exact):
    before = root.lstat()
    windows = os.name == "nt"
    if not ordinary(before, directory=True):
        raise ValueError("archive-create source root")
    if exact and {path.name for path in root.iterdir()} != set(expected):
        raise ValueError("archive-create source roster")
    bodies = {name: read_fixed_role(root, name, value) for name, value in expected.items()}
    if mark(root.lstat(), windows) != mark(before, windows):
        raise ValueError("changed archive-create source root")
    verify_role_set(bodies, expected)
    return bodies


class CleanArchiveCreateContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.create = read_roster(CREATE_ROOT, CREATE_ROLES, exact=True)
        cls.raw = read_roster(RAW_ROOT, RAW_ROLES, exact=False)

    def test_exact_closed_source_roles(self):
        verify_role_set(self.create, CREATE_ROLES)
        verify_role_set(self.raw, RAW_ROLES)
        self.assertEqual(len(self.create), 7)
        self.assertEqual(len(self.raw), 2)
        for malformed in (
            {**self.create, "extra.cpp": b""},
            {name: value for name, value in self.create.items() if name != "README.md"},
            {**self.create, "README.md": self.create["README.md"] + b"x"},
        ):
            with self.assertRaises(ValueError):
                verify_role_set(malformed, CREATE_ROLES)

    def test_exact_quoted_edges(self):
        expected = {
            "flzip_raw_create.hpp": ["flzip_raw_multi.hpp"],
            "flzip_raw_create.cpp": ["flzip_raw_create.hpp"],
            "flzip_raw_create_contract.cpp": ["flzip_raw_create.hpp"],
            "flzip_raw_create_native_shape.hpp": ["flzip_raw_create.hpp"],
            "flzip_raw_create_native_shape_contract.cpp": ["flzip_raw_create_native_shape.hpp"],
            "flzip_raw_multi.hpp": [],
            "flzip_raw_multi.cpp": ["flzip_raw_multi.hpp"],
        }
        bodies = {**self.create, **self.raw}
        for name, edges in expected.items():
            body = bodies[name].decode("utf-8", "strict")
            self.assertEqual(re.findall(r'^#include "([^"]+)"$', body, flags=re.MULTILINE), edges)
            for forbidden in ("<filesystem>", "<windows.h>", "<Windows.h>", "<fstream>"):
                self.assertNotIn(forbidden, body)

    def test_standalone_graph_without_legacy_or_native(self):
        cmake = self.create["CMakeLists.txt"].decode("utf-8", "strict")
        self.assertEqual(
            re.findall(r"^add_library\((\w+) STATIC$", cmake, flags=re.MULTILINE),
            ["flitzzip_clean_create_raw_multi", "flitzzip_clean_create_controller"],
        )
        self.assertEqual(
            re.findall(r"^add_executable\((\w+)", cmake, flags=re.MULTILINE),
            ["flitzzip_clean_create_contract", "flitzzip_clean_create_native_shape_contract"],
        )
        self.assertEqual(
            re.findall(r"^add_test\(NAME (\w+)", cmake, flags=re.MULTILINE),
            ["clean_archive_create_contract", "clean_archive_create_native_shape_contract"],
        )
        self.assertIn("if(CMAKE_HOST_WIN32)\n  message(FATAL_ERROR", cmake)
        self.assertIn('"${create_raw}/flzip_raw_multi.cpp"', cmake)
        self.assertIn('"${create_raw}/flzip_raw_multi.hpp"', cmake)
        for forbidden in (
            "add_subdirectory(",
            "include(",
            "find_package(",
            "FetchContent",
            "install(",
            "execute_process(",
        ):
            self.assertNotIn(forbidden, cmake)

    def test_independent_fixed105_wire(self):
        body = bytes.fromhex("00010203ff")
        name = b"fixture.bin"
        crc = binascii.crc32(body)
        index = (
            struct.pack("<4sIIH", b"SUZP", 1, 1, len(name))
            + name
            + struct.pack("<BQQQII", 0, len(body), 0, len(body), crc, 1)
            + struct.pack("<BBIQI", 0, 0, len(body), 0, len(body))
        )
        complete = body + index + struct.pack("<4sIQQ", b"SUZF", 1, len(body), len(index))
        self.assertEqual((len(complete), len(index), crc), (105, 76, 0x7B35F858))
        self.assertEqual(
            hashlib.sha256(complete).hexdigest(), "25ed4f633e6d08168ebc0c4c60c217afd56a312ddb91bfcaa5a2791e57c949e7"
        )

    def test_named_caps(self):
        self.assertEqual(4 * 64 + 9, 265)
        self.assertEqual(4 * 64 + 6, 262)
        self.assertEqual(2 * 1048576 + 65536 + 1067364, 3230052)
        header = self.create["flzip_raw_create.hpp"].decode("utf-8", "strict")
        self.assertIn("max_backend_calls == 265U", header)
        self.assertIn("max_stop_polls == 262U", header)
        self.assertIn("max_named_body_bytes == 3230052U", header)

    def test_native_shape_independent_maximum_geometry(self):
        paths = ["/".join([*(f"d{i}x{j}" for j in range(7)), "file.bin"]) for i in range(64)]
        prefixes = {"/".join(path.split("/")[:depth]) for path in paths for depth in range(1, 8)}
        path_bytes = sum(len(path) for path in paths)
        index = 12 + 64 * 53 + path_bytes
        complete = 1048576 + index + 24
        chunks = (complete + 4095) // 4096
        source_calls = 64 * (1 + 4 * 8 + 2 * (16384 // 4096 + 3) + 2 * 8)
        self.assertEqual((len(prefixes), path_bytes, index, complete, chunks), (448, 3130, 6534, 1055134, 258))
        self.assertEqual((source_calls + 30 + 3 * (chunks + 3), source_calls + 33 + 3 * (chunks + 3)), (4845, 4848))
        self.assertEqual(64 * 8 + 1, 513)
        self.assertEqual(3230052 + 1067364 + 4096, 4301512)
        header = self.create["flzip_raw_create_native_shape.hpp"].decode("utf-8", "strict")
        self.assertIn("transport_cap = 8192U", header)
        self.assertIn("prefix_cap == 448U && owner_slot_cap == 513U && staging_chunk_cap == 261U", header)
        self.assertIn("body_cap == 1071460U && max_named_body_bytes + body_cap == 4301512U", header)
