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
        4155,
        "c18978795be09f8a6d85a176cfa19bd76b99516def1c66301f552c84e57285ad",
        "1202011af9bfb86810a69714bb4827fb017af209",
        "5ecfc2c56bda9b6592daae7b51961a2c2c9071560e99af9910b5ef5aed3873f9",
    ),
    "README.md": (
        5425,
        "b760f2b6286f246b5c1857a074a9138c5037619535589f131438b8414e933a2a",
        "5ec9d0267af8122a14d12104572d8acc1c80da3f",
        "b7275b7ce86fa35dc118f07d2b3a938efac8fb2ef5ef5c0da3af1db33bb2b298",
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
        38615,
        "5c06f219cab4435bd1f074761e0cb6c8861c95b116b427f8f8b275d3e7865790",
        "0bc81a1b266dfab5685965686cec3f2af52edb1a",
        "85759e11c69e65bc83cc1d48d382b17e3cd98051414b932b7eb4f216075622d8",
    ),
    "flzip_raw_create_native_shape_contract.cpp": (
        43606,
        "8ae3640b4e7b8e82c025aa2f92d5866f4411f9ca9caa71abeeb783268804ed6c",
        "3811b0462e2545e19398e9753a4302bdf4025d97",
        "4e51784e3f7c1afdc64d319325a4c3779d7fc8c69e654532e09d9ff9b5809af6",
    ),
    "flzip_raw_create_win32_records.hpp": (
        9562,
        "aee5131971d2fe4e4d9994e27465f60a43cdf5506d37545e7ee5afba91e08262",
        "61deed082a1ed229f6764c15f6aa264ee640e326",
        "dbb58720a61c7509d1f40ac2a72694cc37473b4608c9a4684c72240df58caf23",
    ),
    "flzip_raw_create_win32_records_contract.cpp": (
        10771,
        "fcf0d80555c3d1505aba98a81658a5ef88d162584d6a80e472bd5c7240896139",
        "710f158df4cfacc80439b7462a25fcc4d9d7e197",
        "1bc3b6214483bcbe8caffbb4c3c9a8c295faa38a2aad19725ace0ec6b7dbf0c3",
    ),
    "flzip_raw_create_win32_owner_policy.hpp": (
        26120,
        "f3f2eeabec8896204099707c9274b6075201975c0830e372ef1d0f992cb57cfb",
        "ae285664dcc494ced20cd89b4ee997c38de3e013",
        "5d135ebbdc96aab3b75fea150218d098f9cd5f7e7867a4c76e3fffd6c4f05237",
    ),
    "flzip_raw_create_win32_owner_policy_contract.cpp": (
        24706,
        "1f74a20cd01c609a112e0b829a218c54d265ad46db756eb009a7018130b82ffa",
        "74a625988a025bcc9076eeda542a03971cadb06e",
        "02895ec110fd81079511e5331f86a24c348d12d822f4b7dcea36170aaa2ecc0f",
    ),
    "flzip_raw_create_win32_transport.hpp": (
        29462,
        "e6d819ed21bb1622ce583a028bdf24949cc2acc75c967316af6831973f91e482",
        "be89dc495ebd2516a3cb278f4d12dd62dd0a388a",
        "3553fd3d0ebbc26f407eeaf177e42bde1404774770f543305e734e6f7ea39b13",
    ),
    "flzip_raw_create_win32_transport_compile_contract.cpp": (
        1449,
        "24e9278b8d7e9f5e6be659ed6c8e9d25d2790decc77dac751af634349df94376",
        "5b2186d5ade863ec282dddbadd1f88b53c523c03",
        "97178ebd83709db9bd22c25f7284d6aa36a1717d0328f46a1f1c4cf5b9623edc",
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
        self.assertEqual(len(self.create), 13)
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
            "flzip_raw_create_win32_records.hpp": ["flzip_raw_create_native_shape.hpp"],
            "flzip_raw_create_win32_records_contract.cpp": ["flzip_raw_create_win32_records.hpp"],
            "flzip_raw_create_win32_owner_policy.hpp": ["flzip_raw_create_win32_records.hpp"],
            "flzip_raw_create_win32_owner_policy_contract.cpp": ["flzip_raw_create_win32_owner_policy.hpp"],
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
            [
                "flitzzip_clean_create_contract",
                "flitzzip_clean_create_native_shape_contract",
                "flitzzip_clean_create_win32_records_contract",
                "flitzzip_clean_create_win32_owner_policy_contract",
            ],
        )
        self.assertEqual(
            re.findall(r"^add_test\(NAME (\w+)", cmake, flags=re.MULTILINE),
            [
                "clean_archive_create_contract",
                "clean_archive_create_native_shape_contract",
                "clean_archive_create_win32_records_contract",
                "clean_archive_create_win32_owner_policy_contract",
            ],
        )
        self.assertIn("if(CMAKE_HOST_WIN32)\n  message(FATAL_ERROR", cmake)
        self.assertIn('"${create_raw}/flzip_raw_multi.cpp"', cmake)
        self.assertIn('"${create_raw}/flzip_raw_multi.hpp"', cmake)
        for target in ("win32_records", "win32_owner_policy"):
            self.assertIn(
                f"target_link_libraries(flitzzip_clean_create_{target}_contract PRIVATE\n"
                "  flitzzip_clean_create_raw_multi)",
                cmake,
            )
        self.assertNotIn("flzip_raw_create_win32_transport", cmake)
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
        self.assertEqual((source_calls + 30 + 3 * (chunks + 3), source_calls + 32 + 3 * (chunks + 3)), (4845, 4847))
        self.assertEqual(64 * 8 + 1, 513)
        self.assertEqual(3230052 + 1067364 + 4096, 4301512)
        header = self.create["flzip_raw_create_native_shape.hpp"].decode("utf-8", "strict")
        self.assertIn("transport_cap = 8192U", header)
        self.assertIn("prefix_cap == 448U && owner_slot_cap == 513U && staging_chunk_cap == 261U", header)
        self.assertIn("body_cap == 1071460U && max_named_body_bytes + body_cap == 4301512U", header)
        self.assertIn("published_ ? retire(stage_) : close_retained(stage_)", header)

    def test_win32_records_policy_and_inert_native_source_scope(self):
        probes = 64 * 8 + 16
        queries = probes * (16 + 1)
        self.assertEqual((probes, queries, queries * 65536), (528, 8976, 588251136))
        self.assertEqual((probes * 1024, 8192 * 48), (540672, 393216))
        self.assertEqual(4301512 + 65536 + 1024, 4368072)
        records = self.create["flzip_raw_create_win32_records.hpp"].decode("utf-8", "strict")
        self.assertIn("probe_cap == 528U && directory_query_cap == 8976U", records)
        self.assertIn("parsed_rows_cap == 540672U && primitive_cap == 393216U", records)
        self.assertIn("max_named_body_bytes + body_cap + directory_bytes + stream_bytes == 4368072U", records)
        policy = self.create["flzip_raw_create_win32_owner_policy.hpp"].decode("utf-8", "strict")
        self.assertIn("mark_close_pending()", policy)
        self.assertIn("mark_close_charged_", policy)
        expected = {
            "flzip_raw_create_win32_transport.hpp": (
                ["flzip_raw_create_win32_owner_policy.hpp"],
                [
                    "windows.h",
                    "winternl.h",
                    "array",
                    "atomic",
                    "bit",
                    "cstddef",
                    "cstdint",
                    "cstring",
                    "limits",
                    "string_view",
                ],
            ),
            "flzip_raw_create_win32_transport_compile_contract.cpp": (
                ["flzip_raw_create_win32_transport.hpp"],
                ["atomic", "memory", "new", "type_traits", "utility"],
            ),
        }
        for name, (quoted, angles) in expected.items():
            body = self.create[name].decode("utf-8", "strict")
            self.assertEqual(re.findall(r'^#include "([^"]+)"$', body, flags=re.MULTILINE), quoted)
            self.assertEqual(re.findall(r"^#include <([^>]+)>$", body, flags=re.MULTILINE), angles)
            for forbidden in ("LoadLibrary", "GetProcAddress", "<filesystem>", "<fstream>"):
                self.assertNotIn(forbidden, body)
            self.assertIsNone(re.search(r"\b(?:main|wmain|WinMain|wWinMain)\s*\(", body))
