"""Exact source-only contract for the independent original archive-create graph.

No CMake/native execution, filesystem creation, package, legacy linkage, or
retail/default claim. Existing clean Raw source helpers are deliberately reused.
Role pins use their exact extent, body SHA-256, and framed Git SHA-256;
this held-byte test does not assert legacy Git object addresses.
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
        4191,
        "8db099353f6c68b4d5be2d073930b72c4bbedfed284e5b1dc9827fe2fea99f42",
        "2b2bd5be3eadaa19010184f976821b35804588ecf30e114c9cd922e6ef97bd08",
    ),
    "README.md": (
        5425,
        "b760f2b6286f246b5c1857a074a9138c5037619535589f131438b8414e933a2a",
        "b7275b7ce86fa35dc118f07d2b3a938efac8fb2ef5ef5c0da3af1db33bb2b298",
    ),
    "flzip_raw_create.hpp": (
        8078,
        "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3",
        "9e986a0106e4729d9f06e8ffffadce984f6bb0217ca93e7c9feab489a96048bc",
    ),
    "flzip_raw_create.cpp": (
        2195,
        "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd",
        "a92ec03b0d352131e691536b107584e678d7c0704ab2d5fd2baed6f53d27f567",
    ),
    "flzip_raw_create_controller.hpp": (
        20703,
        "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8",
        "3b2c00088031930b3bd3891f98573ac2fb85b532f79bcf1141d2bef49e2e050e",
    ),
    "flzip_raw_create_contract.cpp": (
        27402,
        "1132b2ddeeba4a0252d6ea65e6d42c1a56adc70a1a83f1c04f2cf1c20066ac4f",
        "0a4f02a2bab8e9f14e28ca075efc370e5d81e76e27cb551b4155c5dfb52b70e5",
    ),
    "flzip_raw_create_native_shape.hpp": (
        38615,
        "5c06f219cab4435bd1f074761e0cb6c8861c95b116b427f8f8b275d3e7865790",
        "85759e11c69e65bc83cc1d48d382b17e3cd98051414b932b7eb4f216075622d8",
    ),
    "flzip_raw_create_native_shape_contract.cpp": (
        43606,
        "8ae3640b4e7b8e82c025aa2f92d5866f4411f9ca9caa71abeeb783268804ed6c",
        "4e51784e3f7c1afdc64d319325a4c3779d7fc8c69e654532e09d9ff9b5809af6",
    ),
    "flzip_raw_create_win32_records.hpp": (
        9562,
        "aee5131971d2fe4e4d9994e27465f60a43cdf5506d37545e7ee5afba91e08262",
        "dbb58720a61c7509d1f40ac2a72694cc37473b4608c9a4684c72240df58caf23",
    ),
    "flzip_raw_create_win32_records_contract.cpp": (
        10771,
        "fcf0d80555c3d1505aba98a81658a5ef88d162584d6a80e472bd5c7240896139",
        "1bc3b6214483bcbe8caffbb4c3c9a8c295faa38a2aad19725ace0ec6b7dbf0c3",
    ),
    "flzip_raw_create_win32_owner_policy.hpp": (
        26120,
        "f3f2eeabec8896204099707c9274b6075201975c0830e372ef1d0f992cb57cfb",
        "5d135ebbdc96aab3b75fea150218d098f9cd5f7e7867a4c76e3fffd6c4f05237",
    ),
    "flzip_raw_create_win32_owner_policy_contract.cpp": (
        24706,
        "1f74a20cd01c609a112e0b829a218c54d265ad46db756eb009a7018130b82ffa",
        "02895ec110fd81079511e5331f86a24c348d12d822f4b7dcea36170aaa2ecc0f",
    ),
    "flzip_raw_create_win32_transport.hpp": (
        29462,
        "e6d819ed21bb1622ce583a028bdf24949cc2acc75c967316af6831973f91e482",
        "3553fd3d0ebbc26f407eeaf177e42bde1404774770f543305e734e6f7ea39b13",
    ),
    "flzip_raw_create_win32_transport_compile_contract.cpp": (
        1449,
        "24e9278b8d7e9f5e6be659ed6c8e9d25d2790decc77dac751af634349df94376",
        "97178ebd83709db9bd22c25f7284d6aa36a1717d0328f46a1f1c4cf5b9623edc",
    ),
}
RAW_ROLES = {
    "flzip_raw_multi.hpp": (
        2451,
        "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
        "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7",
    ),
    "flzip_raw_multi.cpp": (
        15362,
        "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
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
        self.assertEqual(len(self.create), 14)
        self.assertEqual(len(self.raw), 2)
        for malformed in (
            {**self.create, "extra.cpp": b""},
            {name: value for name, value in self.create.items() if name != "README.md"},
            {**self.create, "README.md": self.create["README.md"] + b"x"},
            {**self.create, "README.md": bytes((self.create["README.md"][0] ^ 1,)) + self.create["README.md"][1:]},
        ):
            with self.assertRaises(ValueError):
                verify_role_set(malformed, CREATE_ROLES)

    def test_exact_quoted_edges(self):
        expected = {
            "flzip_raw_create.hpp": ["flzip_raw_multi.hpp"],
            "flzip_raw_create.cpp": ["flzip_raw_create_controller.hpp"],
            "flzip_raw_create_controller.hpp": ["flzip_raw_create.hpp"],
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


COMPRESSION_ROOT = REPO / "research" / "clean_archive_compression"
COMPRESSION_ROLES = {
    "flzip_compression_plan.hpp": (
        4302,
        "93706ca6813699f5f9ab7b1b14de2866af77ed6322bae7ab4ca8daa1e59f46dc",
        "aa899d63de6bf15bdf9c4234d72a8246fed00c432144bb69f9ba52d74f9b680f",
    ),
    "flzip_compression_plan.cpp": (
        17692,
        "eb6d6a524eed6a0e830868609bf256b7e67c6da836aa2474fa0c04a04fcc3c15",
        "48bb2d60c483eec238a830399def553167eeae6c79c67b14f76c524882cca6df",
    ),
    "flzip_compression_plan_contract.cpp": (
        21058,
        "a9af7c57ba0fbf28fbeb0d8b329ae69e7126a3d14c8880202549802804e7db26",
        "83f1866cfbede1843e0239574bb44ac13c3a41c701cdc5c234e2ca7ca8842868",
    ),
    "CMakeLists.txt": (
        12114,
        "fd9f79e0d0f48198d9da69d4667a89c40f419d71a289e670a4b7b3830ea941ae",
        "4806484a694d45a017fc8521ddb95d870b8a0057f7e5ac6c168ce372b5cc6d0c",
    ),
    "README.md": (
        3730,
        "d4da7aa55a4ff4854e1919419f1c530839a68f8817af92c255ed62e4d499e5c7",
        "4abe3011faad5d1273547ebb62666ec17762f81ee11041de2c0cc1560e1cd001",
    ),
}
COMPRESSION_COMMON_ROLES = {
    "research/common_cpu_block/block_codec_v1.cpp": (
        27906,
        "c8a5ae8e77ea326d8fbf3b2270e1ca9cc3a4f4473634a8f5633ed457424e088f",
        "cfc52ed7d29de11450405189352965fd579170651d26008b656b2efe2420f19a",
    ),
    "research/common_cpu_block/block_codec_v1.hpp": (
        3194,
        "4f141e3f81a536f1ab9c6c5969e69758e8d1ac2bc55883c8608578b6fd771dbe",
        "bf49ec46d0591f331bd946991e1625e3698860a21952ffd1f7a1e4a5e00eda4f",
    ),
    "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": (
        837,
        "0426453b861402b385ca0fb3972e9e6c2b84d29890923a495c37c0a7bd51bdee",
        "5a1951eea3c941355bd0baddf64bc3c8cdd3b1e40006a51c187865f85281ae13",
    ),
    "research/common_cpu_block/block_codec_v1_wire.hpp": (
        9047,
        "870c1c8ffda16a3132810133a09bc1bbe2fe3ea167637c98a5805dd4be3aa908",
        "fe22d2fd27d83cfc4f6fd488b58709a764a99537645bb7fe1d914cc92dfc3344",
    ),
    "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": (
        11466,
        "467eb3d021385715954c74b1a15427eb105045836ded53ef49e6c869bac44214",
        "636a138aa7185fd6d1c1d6071addeaeb02ed4ac19448a552b9e764e1812471ee",
    ),
    "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": (
        8623,
        "3bd7c03ced28c426d79825a7c0524b01f21dafafa47c945238728f420feb48fa",
        "8192ba81c672b07f8171ff423832ceaee3209a5fc87d19e633fe91bb1ddc3b00",
    ),
    "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": (
        12733,
        "50f78e3cb3cd75c565a781cab3207ef5433b2b7d672f05e6eb2c2fb6b7340e3b",
        "d4064749dc04d91160684ce8be26b1514033b672c76634a9ddebf5d9bb863614",
    ),
    "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": (
        1308,
        "5add6c1f5de679dbb35c6751b99e6519162eac5ecc17c6c338f1f1a9d5e604e6",
        "4e67baed39020dee4f3d570fc1541088cfc0c1f87f63f751f60807d2e097b26e",
    ),
    "research/decimal_lane/context_rank/context_rank_frame.hpp": (
        11003,
        "60b9be936defadd2d1d7ee661ea2566c2d5a98881ca7d74c39fc14fe4badc18d",
        "21117d058b8319ee4c906dc181a2070c73e9dcb96e5dfc77f1a7ae55780957d5",
    ),
    "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": (
        11312,
        "11a83e720194730cdadcb663fbaab2a4d1a0126ffaab94787c63077f49e80575",
        "9ce9e805c621d807cb8fbd1674ccc334e4f5b564cda377c1adcf60653e3de59e",
    ),
    "research/decimal_lane/context_rank/context_rank_oracle.hpp": (
        12302,
        "a73e03dd90074ee96255c77852af45619d378ea64d17ec934ac9e1a99ab9d1c3",
        "9c248ca1a158b33fc1d732f13bd5bb9b1b82c0a55d9fc69fc85fb5cfbbc83bdf",
    ),
    "research/decimal_lane/context_rank/context_rank_reference.hpp": (
        15402,
        "b12de86c4eaccb9c9565152076715a7a15ab3f2e31d926319eba2366404ad5a2",
        "449deeb512eb8b23126d5475cf9056d50bc8b816f4d9576db6b4cd122e297a3a",
    ),
    "research/decimal_lane/context_rank/cr_jl_oracle.hpp": (
        16867,
        "f8c4de6038ecd04def57cae534dd03bf226981d128b78ba7fbd39062a7890627",
        "5c4592dad3ca8f029594a2a4fffe4ddf364294c3fe01a062fedba924a84f01e7",
    ),
    "research/decimal_lane/context_rank/cr_jl_reference.hpp": (
        16576,
        "0a02a766ab47697089be0a8257287a8171c74a096cd7a6af5646e80bc815e6b2",
        "859e337c8350a6c0d56a0f463ba645da47934ebf61cec186f26366a40a44f56e",
    ),
    "research/decimal_lane/context_rank/cr_jl_types.hpp": (
        1579,
        "2dd255743f43df0829cea98c5f6f7d8a72c53c4537b5059cd71f4072c3cd1c65",
        "26bf9ad8df58681be6b2544357375f4a56d14b669083c90f82dbcf63322f2024",
    ),
    "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": (
        18753,
        "150b662c71824f8af544997ab4b92112c220cb6f37c96ccecbc589609bc3d4d5",
        "40e0ad5342b32aa2dc9d35995f6073f8ba7b8b3541aa7caef37bdd8daa9afea0",
    ),
    "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": (
        19065,
        "1906b22e3c34689169e1af19bae66f89792ca60594aa744efbcc41844eadffc0",
        "607d3d3f53556e309146f5270b100ca62ad91bc2f4a35bfe3637e126533b4a44",
    ),
    "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": (
        16072,
        "975b2d7e8d346ccd777a895a7ca09af1737a14b7f68871af45c23b3d8fb641eb",
        "be075053e5e675621782b61cc4475f7e5bdac2d7c1da0a46bca673f732413b45",
    ),
    "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": (
        15647,
        "120e1a5268f1e3e64d852db0bc355f41ffd8a6e8c8b90819bc32fbc0d5bc0b7e",
        "ed624706eb71186e0ebd2201601421feb49322ae210efadb8547c4fdcc678ebb",
    ),
    "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": (
        18893,
        "c1838a4b1eb2a56ae37c7802cd6410f4c0c346be40aaa8a9534558f3c01e308a",
        "495ef6ac6d4c2f294e7935307c10b361b92c1a985cf7ef75741bb358061343bc",
    ),
    "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": (
        18339,
        "cf3a81814f4e09a87a4280496140b16541ecb1bdb034b8a36e050fb2ddf45423",
        "808d6eef9657dc09b082cc588fcb3576602eba7bf17662400290e9390216c68d",
    ),
    "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": (
        11826,
        "85afb195a08e614ca8ddc85006812766903dfbaf899404fa783b71e49fee26ec",
        "7aa96ec9e35a33cc2d5ce0760fe5304dd573ff95be7794899c99810f34f3b120",
    ),
    "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": (
        11509,
        "10352a4984b359c54a795e29a96dc165e082831e8b15e9854592fcf334469480",
        "18ca04d87ed9d2cac96844896431d27c1c5ce65d0695f74e3261011d24036264",
    ),
    "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": (
        17566,
        "7344c479f733d233decfe773fca762060b9bacb741f296e6c61cbee0d94bbc5e",
        "099cd7ca3ca0279a9b1949dd5442149d6c5da3cc48dbca5174bf024a8fed8cec",
    ),
    "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": (
        17894,
        "45b95d0d02a15a779cf4e6d2a8dd38b846a0aafc6d07d5b127fd3fde71474e09",
        "0c8a98a11f6b99a95f09c295fb643452023b353ef76ed305f4144b3c748d900e",
    ),
    "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": (
        18646,
        "fa8e60e1313a32b5970ae3d57400d16f0917765a618e73f838962af657504eeb",
        "56cdfb168efb8c821f5006af52e5c7da0e529cf7eb3c9be78c36408c395823e7",
    ),
    "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": (
        17087,
        "c06db97dcbfdaf3d1bdfbba8be804112e042c190ee6ff06e150ccc27dd5733ab",
        "cea7485fba3df72c724373488d2330c2de99b685d3a418c959857c323a4fbc00",
    ),
    "research/decimal_lane/context_rank/cr_jt_oracle.hpp": (
        13366,
        "36993df8a686b4aea41e0b28083de69997fe33bc1871a21825acd5937b8c7575",
        "5cb037e05785ca8a1ec5e49503f6570354191ac674466a4b2807bd8144328aae",
    ),
    "research/decimal_lane/context_rank/cr_jt_reference.hpp": (
        14102,
        "64a8bf7bdb47c9cd4c6726b72aa2fb0e967b275242d5234b7a0e1676db40be45",
        "4c664660f7ea196586e2fe2ca23a3470278da3c9846129de95f659e2e0c7c51a",
    ),
    "research/decimal_lane/context_rank/cr_jt_types.hpp": (
        2258,
        "0ba6b7b001d4ff8b79fe9fdb742ff551c9761a977a12d5285eaea7d72e3bdff9",
        "08f5bf72579cea35853d7edb4ee8baf5cdd99e271053e996a7fd7199fbaf4795",
    ),
    "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": (
        22230,
        "cf21ef973b481e3ff59ebf24a4a97cfc4a92f23048836ea511fb22c6e8df673b",
        "7207802f4af0f124bb51effae16684b85f36cc5ff8f2d9d17d56757826083aac",
    ),
    "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": (
        4031,
        "a8674defbd19a3b5844d5347af5ad4194b38a0c205cea64d3280956e4277553d",
        "b38a79303135418e632584b5b9bf5b21cec8888c08416e53d4b4c6cc646427c0",
    ),
    "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": (
        2199,
        "9e2cb1dde3919306bb7dedcd53ff7d7bc8517b92964607aead5f2224a94e77e9",
        "069c78fd712076b4b321217f4469be3bf1e06665f4a1de04cb2c3c55a806b28f",
    ),
}


class CleanArchiveCompressionContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.plan = read_roster(COMPRESSION_ROOT, COMPRESSION_ROLES, exact=True)
        cls.raw = read_roster(RAW_ROOT, RAW_ROLES, exact=False)
        cls.common = read_roster(REPO, COMPRESSION_COMMON_ROLES, exact=False)

    def test_exact_original_source_rosters(self):
        verify_role_set(self.plan, COMPRESSION_ROLES)
        verify_role_set(self.raw, RAW_ROLES)
        verify_role_set(self.common, COMPRESSION_COMMON_ROLES)
        self.assertEqual((len(self.plan), len(self.raw), len(self.common)), (5, 2, 33))
        for malformed in (
            {**self.plan, "extra.cpp": b""},
            {name: body for name, body in self.plan.items() if name != "README.md"},
            {**self.plan, "README.md": self.plan["README.md"] + b"x"},
        ):
            with self.assertRaises(ValueError):
                verify_role_set(malformed, COMPRESSION_ROLES)

    def test_exact_plan_quoted_edges(self):
        expected = {
            "flzip_compression_plan.hpp": ["flzip_raw_multi.hpp", "block_codec_v1.hpp"],
            "flzip_compression_plan.cpp": ["flzip_compression_plan.hpp"],
            "flzip_compression_plan_contract.cpp": ["flzip_compression_plan.hpp"],
        }
        for name, edges in expected.items():
            body = self.plan[name].decode("utf-8", "strict")
            self.assertEqual(re.findall(r'^#include "([^"]+)"$', body, flags=re.MULTILINE), edges)
            for forbidden in ("<filesystem>", "<windows.h>", "<Windows.h>", "<fstream>"):
                self.assertNotIn(forbidden, body)

    def test_separate_default_off_graph(self):
        graph = self.plan["CMakeLists.txt"].decode("utf-8", "strict")
        self.assertEqual(
            re.findall(r"^add_library\((\w+) STATIC$", graph, flags=re.MULTILINE),
            [
                "flitzzip_clean_compression_raw",
                "flitzzip_clean_compression_common",
                "flitzzip_clean_compression_plan",
            ],
        )
        self.assertEqual(
            re.findall(r"^add_executable\((\w+)$", graph, flags=re.MULTILINE),
            ["flitzzip_clean_compression_contract"],
        )
        self.assertEqual(
            re.findall(r"^add_test\(NAME (\w+)$", graph, flags=re.MULTILINE),
            ["clean_archive_compression_contract"],
        )
        self.assertIn("option(FLITZ_ENABLE_CLEAN_ARCHIVE_COMPRESSION_DEV\n", graph)
        self.assertIn('"Admit separate original archive compression planning controls" OFF)', graph)
        self.assertIn("if(CMAKE_HOST_WIN32 OR NOT CMAKE_HOST_SYSTEM_NAME", graph)
        self.assertEqual(graph.count("FLITZ_RAM_CLEAN_PHRASE_PROFILE=1"), 1)
        self.assertIn("target_compile_definitions(flitzzip_clean_compression_common PRIVATE", graph)
        pins = re.findall(r'require_exact_role\(\n  "([^"]+)"\n  (\d+) "([0-9a-f]{64})"\)', graph)
        expected = {
            **{f"clean_product/{name}": pin for name, pin in RAW_ROLES.items()},
            **{
                f"research/clean_archive_compression/{name}": pin
                for name, pin in COMPRESSION_ROLES.items()
                if name.endswith((".cpp", ".hpp"))
            },
            **COMPRESSION_COMMON_ROLES,
        }
        self.assertEqual(len(pins), 38)
        self.assertEqual(
            {name: (int(size), digest) for name, size, digest in pins},
            {name: pin[:2] for name, pin in expected.items()},
        )
        for forbidden in (
            "add_subdirectory(",
            "include(",
            "find_package(",
            "FetchContent",
            "install(",
            "execute_process(",
        ):
            self.assertNotIn(forbidden, graph)

    def test_complete_comparison_budget(self):
        roster = (("a/empty.bin", 0), ("b/periodic.bin", 8192), ("c/tiny.bin", 3), ("z/raw.bin", 5))
        logical = sum(extent for _, extent in roster)
        overhead = 12 + 24 + sum(35 + len(path) + (18 if extent else 0) for path, extent in roster)
        self.assertEqual((logical, overhead, logical + overhead, 194 + overhead), (8200, 274, 8474, 468))
        self.assertEqual(1067364 + 1048576 + 65600 + 65536 + 21141308, 23388384)
        self.assertEqual(1048576 + 18764 + 24 + 10131260, 11198624)
        header = self.plan["flzip_compression_plan.hpp"].decode("utf-8", "strict")
        self.assertIn("paid >= common::fixed && paid < logical", header)
        self.assertIn("plan_named == 23388384U && restore_named == 11198624U", header)


RAW_FILL_ROOT = REPO / "research" / "clean_raw_fill"
RAW_FILL_ROLES = {
    "CMakeLists.txt": (
        5800,
        "8c758a9d5a77bd920297998b0b2b9d1171ae07b805c1afc605037a73cce05762",
        "9f5a4196e65e7dbd244730759a4f9a94b1d32e879adae807b3bd0ca6d3db6cca",
    ),
    "README.md": (
        3611,
        "5f9ddc40ceb2d03c6fe66adb4a4c8ab97738e2c54db2c8e0be33fbdf476ef759",
        "68170b72fbdff6324ff1516ae52b90a650d7fdd5308ca9c2678289a9656b8a84",
    ),
    "flzip_raw_fill.cpp": (
        21559,
        "d41eace81612acaae4e5efeeced6128a53b537d89d0bdcccef62bff09a1e0736",
        "9407e60dcb3696df6e25f71fb2b9a8fa517c9cb7e4aeb542a1ea154ff5019ed7",
    ),
    "flzip_raw_fill.hpp": (
        3852,
        "b33d4e6c9ea7753a01ad71f3fd3b0d7a7843480d63f1947cbefe7e3aa8fdbdf1",
        "955b926bb7505f1c186f300da8335b0bd2bed55f9a76a1488ec7192d497bea2c",
    ),
    "flzip_raw_fill_contract.cpp": (
        22784,
        "8cea56cd36a5f6e857488c0fe78b1e1475c1df3f5229e22fc61458b77e08c4cb",
        "5af7d41e10b06f43f8bcc42030e76c1d1230e954374e843ee3e15258159731eb",
    ),
}


class CleanRawFillContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.fill = read_roster(RAW_FILL_ROOT, RAW_FILL_ROLES, exact=True)
        cls.raw = read_roster(RAW_ROOT, RAW_ROLES, exact=False)

    def test_exact_original_source_rosters(self):
        verify_role_set(self.fill, RAW_FILL_ROLES)
        verify_role_set(self.raw, RAW_ROLES)
        self.assertEqual((len(self.fill), len(self.raw)), (5, 2))
        for malformed in (
            {**self.fill, "extra.cpp": b""},
            {name: body for name, body in self.fill.items() if name != "README.md"},
            {**self.fill, "README.md": self.fill["README.md"] + b"x"},
        ):
            with self.assertRaises(ValueError):
                verify_role_set(malformed, RAW_FILL_ROLES)

    def test_exact_fill_quoted_edges(self):
        expected = {
            "flzip_raw_fill.hpp": ["flzip_raw_multi.hpp"],
            "flzip_raw_fill.cpp": ["flzip_raw_fill.hpp"],
            "flzip_raw_fill_contract.cpp": ["flzip_raw_fill.hpp"],
        }
        for name, edges in expected.items():
            body = self.fill[name].decode("utf-8", "strict")
            self.assertEqual(re.findall(r'^#include "([^"]+)"$', body, flags=re.MULTILINE), edges)
            for forbidden in ("<filesystem>", "<windows.h>", "<Windows.h>", "<fstream>"):
                self.assertNotIn(forbidden, body)
        body = self.fill["flzip_raw_fill.cpp"].decode("utf-8", "strict")
        for literal in ("raw_method = 0U", "fill_method = 1U", "version_one = 1U", "version_three = 3U"):
            self.assertEqual(body.count(literal), 1)

    def test_separate_default_off_graph(self):
        graph = self.fill["CMakeLists.txt"].decode("utf-8", "strict")
        self.assertEqual(
            re.findall(r"^add_library\((\w+) STATIC$", graph, flags=re.MULTILINE),
            ["flitzzip_clean_fill_raw", "flitzzip_clean_fill_facade"],
        )
        self.assertEqual(
            re.findall(r"^add_executable\((\w+) ", graph, flags=re.MULTILINE),
            ["flitzzip_clean_fill_contract"],
        )
        self.assertEqual(
            re.findall(r"^add_test\(NAME (\w+) COMMAND ", graph, flags=re.MULTILINE),
            ["clean_raw_fill_contract"],
        )
        self.assertIn("option(FLITZ_ENABLE_CLEAN_RAW_FILL_DEV\n", graph)
        self.assertIn('"Admit separate original ordinary Raw/Fill wire controls" OFF)', graph)
        self.assertIn("if(CMAKE_HOST_WIN32 OR NOT CMAKE_HOST_SYSTEM_NAME", graph)
        pins = re.findall(r'require_exact_role\(\n  "([^"]+)"\n  (\d+) "([0-9a-f]{64})"\)', graph)
        expected = {
            **{f"clean_product/{name}": pin for name, pin in RAW_ROLES.items()},
            **{
                f"research/clean_raw_fill/{name}": pin
                for name, pin in RAW_FILL_ROLES.items()
                if name.endswith((".cpp", ".hpp"))
            },
        }
        self.assertEqual(len(pins), 5)
        self.assertEqual(
            {name: (int(size), digest) for name, size, digest in pins},
            {name: pin[:2] for name, pin in expected.items()},
        )
        for forbidden in (
            "add_subdirectory(",
            "include(",
            "find_package(",
            "FetchContent",
            "install(",
            "execute_process(",
        ):
            self.assertNotIn(forbidden, graph)

    def test_independent_ordinary_wire_and_bounds(self):
        entries = ((b"a", b"", None), (b"b", b"\xa7" * 3, 1), (b"c", b"\x10\x33", 0))
        expected = {
            1: "e0f3c946de0553f756cea25d77ff5d9beaf095dac396be10ab3b3353e3a1d55d",
            3: "a6598d1bbbd5b101a73030f9a5b72f97f4479998db19943aaa6042dcd0bc82be",
        }
        for version, digest in expected.items():
            payload = bytearray()
            index = bytearray(struct.pack("<4sII", b"SUZP", version, len(entries)))
            for path, logical, method in entries:
                stored = len(logical) if method == 0 else 0
                index.extend(struct.pack("<H", len(path)))
                index.extend(path)
                index.extend(
                    struct.pack(
                        "<BQQQII", 0, len(logical), len(payload), stored, binascii.crc32(logical), bool(logical)
                    )
                )
                if logical:
                    index.extend(
                        struct.pack("<BBIQI", method, logical[0] if method == 1 else 0, len(logical), 0, stored)
                    )
                if method == 0:
                    payload.extend(logical)
            wire = payload + index + struct.pack("<4sIQQ", b"SUZF", version, len(payload), len(index))
            self.assertEqual((len(wire), hashlib.sha256(wire).hexdigest()), (182, digest))
            self.assertEqual(len(wire) + len(entries[1][1]), 185)
        self.assertEqual(12 + 16 * 56 + 48 * 38 + 24, 2756)
        self.assertEqual(2 * 1067364 + 18788, 2153516)
        header = self.fill["flzip_raw_fill.hpp"].decode("utf-8", "strict")
        self.assertIn("inspect_named == 18788U && pack_named == 2153516U", header)


TRANSACTION_ROOT = REPO / "research" / "clean_archive_transactions"
TRANSACTION_ROLES = {
    "CMakeLists.txt": (
        10612,
        "8b47fcec999765554c04d1cdc6f5b55021ed4c787861b1bf3f156ea002fe4531",
        "278035542526db39fde336dc4aaab5b5410fac246ee651fcaaf106b7f5b54f2e",
    ),
    "README.md": (
        3429,
        "51d3515f8ee2875b63261fa4a2915b3d739d1982d590438fcc28be2b8116eaf0",
        "17acd4fa8f2fde223e1f88279c94c406f525a5d9d439edc46c02939cb9ec0ee3",
    ),
    "flzip_fill_transactions.cpp": (
        7119,
        "10d37b350d77dbe25cc4e0a1711ce9361f36a3d37068edd38c43c670d4441b4d",
        "858c526790fb770935e6e078dccb25820d0507a9efacc32d227f52259477e83d",
    ),
    "flzip_fill_transactions.hpp": (
        2608,
        "7a70fc789f2e0947f4b58b6f4d0621fe59dd92da4f3765b22b2414ed4cc2b08e",
        "494c8ec803daedacf986bdc49cebfd86367cca5e50ab1989a053e6c1232fb78f",
    ),
    "flzip_fill_transactions_contract.cpp": (
        34353,
        "a0a0b20ce9c89de59823afcdd36b063d913253609d58245c76a6b9000e15d8fd",
        "31154387d503b4ad63a1ae7bc0d11c00b0c67e25fdfde3c8a190a3b0dc9f1e9b",
    ),
    "flzip_decoded_roster.cpp": (
        8535,
        "e9dc00d0fef9a6e8ebdb407552f06dfad5daf488115ca5029f259e90a80a69d3",
        "6181d022ef9b3437362ab09a4592a3a0a04028807561b86b9bc7c363611782ec",
    ),
    "flzip_decoded_roster.hpp": (
        4296,
        "69a4749fc67306691e8c5e361ca34532b456f923aa3dd9226cb646e99b99a9ce",
        "ceb72ea2ba46fc88405649450f52173e28a99307bf750a0f23360afe5e18c10c",
    ),
    "flzip_decoded_roster_contract.cpp": (
        18571,
        "656806cda3a978e5a44e6745424dff08089527eecbed0d94ea178d5252399b49",
        "ceada02bbb3e2178016c6cb6d151f7dae3ddc728aa2224b72d09a9e573df25df",
    ),
}
TRANSACTION_DONORS = {
    "clean_product_create/flzip_raw_create.cpp": (
        2195,
        "f758e1873c906c23d2cfef1180876f7e90e9a60ad3cde0bb3fc6eccf0e1d91cd",
        "a92ec03b0d352131e691536b107584e678d7c0704ab2d5fd2baed6f53d27f567",
    ),
    "clean_product_create/flzip_raw_create.hpp": (
        8078,
        "11ad06eda9417c64e32fd64509d517d0d040e0d648f67e494786f224cf1586f3",
        "9e986a0106e4729d9f06e8ffffadce984f6bb0217ca93e7c9feab489a96048bc",
    ),
    "clean_product_create/flzip_raw_create_contract.cpp": (
        27402,
        "1132b2ddeeba4a0252d6ea65e6d42c1a56adc70a1a83f1c04f2cf1c20066ac4f",
        "0a4f02a2bab8e9f14e28ca075efc370e5d81e76e27cb551b4155c5dfb52b70e5",
    ),
    "clean_product_create/flzip_raw_create_controller.hpp": (
        20703,
        "951ce679e74d1311b5c12d0e136ade23a825b9dc8d77d63f45f7d53f98bcf6d8",
        "3b2c00088031930b3bd3891f98573ac2fb85b532f79bcf1141d2bef49e2e050e",
    ),
    "clean_product/flzip_raw_extract.cpp": (
        2073,
        "249f7a95501837711020050d5a8b84667e6a9bdea6c6794b56c78f3a246d8841",
        "b566572ee2c6b6900d9ddf3cff43f81b0ac6c0d2907e43bd417e657cf538ce3a",
    ),
    "clean_product/flzip_raw_extract.hpp": (
        6808,
        "9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22",
        "aea6fc9e910b9e54a8971eabd47f3e5102a0000dc81468654b69c5aa82b96fa4",
    ),
    "clean_product/flzip_raw_extract_contract.cpp": (
        35994,
        "d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac",
        "a4548c77b9b40ebda787f384da9191a470161a6524173abf16e7cf5a9d353296",
    ),
    "clean_product/flzip_raw_extract_controller.hpp": (
        16608,
        "390c6b427771116163eba67d14eae21a7d7a9c45d395661e427610bb7ad8a872",
        "4fd7275713e1c882c05851d5de602b2dc0cc3ee58c45d534e57b87ef52cbba40",
    ),
    "clean_product/flzip_raw_multi.cpp": (
        15362,
        "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
        "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c",
    ),
    "clean_product/flzip_raw_multi.hpp": (
        2451,
        "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
        "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7",
    ),
    "research/clean_raw_fill/flzip_raw_fill.cpp": (
        21559,
        "d41eace81612acaae4e5efeeced6128a53b537d89d0bdcccef62bff09a1e0736",
        "9407e60dcb3696df6e25f71fb2b9a8fa517c9cb7e4aeb542a1ea154ff5019ed7",
    ),
    "research/clean_raw_fill/flzip_raw_fill.hpp": (
        3852,
        "b33d4e6c9ea7753a01ad71f3fd3b0d7a7843480d63f1947cbefe7e3aa8fdbdf1",
        "955b926bb7505f1c186f300da8335b0bd2bed55f9a76a1488ec7192d497bea2c",
    ),
}


class CleanArchiveTransactionContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.transaction = read_roster(TRANSACTION_ROOT, TRANSACTION_ROLES, exact=True)
        cls.donors = read_roster(REPO, TRANSACTION_DONORS, exact=False)

    def test_exact_transaction_source_roster(self):
        verify_role_set(self.transaction, TRANSACTION_ROLES)
        verify_role_set(self.donors, TRANSACTION_DONORS)
        self.assertEqual((len(self.transaction), len(self.donors)), (8, 12))
        for malformed in (
            {**self.transaction, "foreign.cpp": b""},
            {name: value for name, value in self.transaction.items() if name != "flzip_decoded_roster.hpp"},
            {**self.transaction, "README.md": self.transaction["README.md"] + b"x"},
        ):
            with self.assertRaises(ValueError):
                verify_role_set(malformed, TRANSACTION_ROLES)

    def test_exact_quoted_transaction_edges(self):
        expected = {
            "flzip_decoded_roster.hpp": ["flzip_raw_multi.hpp"],
            "flzip_decoded_roster.cpp": ["flzip_decoded_roster.hpp", "flzip_raw_fill.hpp"],
            "flzip_decoded_roster_contract.cpp": ["flzip_decoded_roster.hpp", "flzip_raw_fill.hpp"],
            "flzip_fill_transactions.hpp": ["flzip_raw_create.hpp", "flzip_raw_extract.hpp"],
            "flzip_fill_transactions.cpp": [
                "flzip_fill_transactions.hpp",
                "flzip_decoded_roster.hpp",
                "flzip_raw_create_controller.hpp",
                "flzip_raw_extract_controller.hpp",
                "flzip_raw_fill.hpp",
            ],
            "flzip_fill_transactions_contract.cpp": ["flzip_fill_transactions.hpp"],
            "clean_product/flzip_raw_extract.cpp": ["flzip_raw_extract_controller.hpp"],
            "clean_product/flzip_raw_extract_controller.hpp": ["flzip_raw_extract.hpp"],
            "clean_product_create/flzip_raw_create.cpp": ["flzip_raw_create_controller.hpp"],
            "clean_product_create/flzip_raw_create_controller.hpp": ["flzip_raw_create.hpp"],
        }
        bodies = {**self.transaction, **self.donors}
        for name, edges in expected.items():
            body = bodies[name].decode("utf-8", "strict")
            self.assertEqual(re.findall(r'^#include "([^"]+)"$', body, flags=re.MULTILINE), edges)
            for forbidden in ("<filesystem>", "<windows.h>", "<Windows.h>", "<fstream>"):
                self.assertNotIn(forbidden, body)

    def test_exact_transaction_graph(self):
        graph = self.transaction["CMakeLists.txt"].decode("utf-8", "strict")
        self.assertEqual(
            re.findall(r"^add_library\((\w+) STATIC$", graph, flags=re.MULTILINE),
            [
                "flitzzip_clean_tx_raw",
                "flitzzip_clean_tx_raw_create",
                "flitzzip_clean_tx_raw_extract",
                "flitzzip_clean_tx_fill",
                "flitzzip_clean_tx_roster",
                "flitzzip_clean_tx_facade",
            ],
        )
        self.assertEqual(
            re.findall(r"^add_executable\((\w+)$", graph, flags=re.MULTILINE),
            [
                "flitzzip_clean_tx_raw_create_contract",
                "flitzzip_clean_tx_raw_extract_contract",
                "flitzzip_clean_tx_roster_contract",
                "flitzzip_clean_tx_contract",
            ],
        )
        self.assertEqual(
            re.findall(r"^add_test\(NAME (\w+)$", graph, flags=re.MULTILINE),
            [
                "clean_tx_raw_create_contract",
                "clean_tx_raw_extract_contract",
                "clean_tx_decoded_roster_contract",
                "clean_tx_fill_contract",
            ],
        )
        self.assertIn("option(FLITZ_ENABLE_CLEAN_ARCHIVE_TRANSACTIONS_DEV\n", graph)
        self.assertIn('"Admit separate original archive transactions" OFF)', graph)
        self.assertIn("if(CMAKE_HOST_WIN32 OR NOT CMAKE_HOST_SYSTEM_NAME", graph)
        pins = re.findall(r'require_exact_role\(\n  "([^"]+)"\n  (\d+) "([0-9a-f]{64})"\)', graph)
        expected = {
            **TRANSACTION_DONORS,
            **{
                f"research/clean_archive_transactions/{name}": value
                for name, value in TRANSACTION_ROLES.items()
                if name.endswith((".cpp", ".hpp"))
            },
        }
        self.assertEqual(len(pins), 18)
        self.assertEqual(
            {name: (int(size), digest) for name, size, digest in pins},
            {name: value[:2] for name, value in expected.items()},
        )
        for forbidden in (
            "add_subdirectory(",
            "include(",
            "find_package(",
            "FetchContent",
            "install(",
            "execute_process(",
        ):
            self.assertNotIn(forbidden, graph)
        self.assertTrue(all(len(line) <= 80 for line in graph.splitlines()))

    def test_fixed_transaction_policy_and_named_budgets(self):
        for name in (
            "clean_product/flzip_raw_extract_controller.hpp",
            "clean_product_create/flzip_raw_create_controller.hpp",
        ):
            body = self.donors[name].decode("utf-8", "strict")
            self.assertIn("std::is_same_v<Codec, detail::RawCodec>", body)
            self.assertIn("std::is_same_v<Codec, detail::FillCodec>", body)
            self.assertNotIn("std::function", body)
        for name in ("clean_product/flzip_raw_extract.cpp", "clean_product_create/flzip_raw_create.cpp"):
            body = self.donors[name].decode("utf-8", "strict")
            self.assertNotIn("clean_raw_fill", body)
            self.assertNotIn("clean_decoded_roster", body)
        body = self.transaction["flzip_fill_transactions.cpp"].decode("utf-8", "strict")
        self.assertIn("decoded::Purpose::create_v1", body)
        self.assertIn("decoded::Purpose::restore_ordinary", body)
        self.assertIn("entry->logical_offset()", body)
        self.assertNotIn("raw::pack", body)
        self.assertEqual(2 * 1048576 + 65536 + 2 * 1067364 + 18788, 4316204)
        self.assertEqual(3230052 + 18788, 3248840)
        self.assertEqual(1048576 + 18788, 1067364)

    def test_independent_transaction_wire_vectors(self):
        entries = (
            (b"a/zero", b"", False),
            (b"b/constant", b"\xa7" * 5, True),
            (b"c/raw", b"\x01\x02\x03", False),
            (b"d/constant", b"\x00" * 257, True),
            (b"e/raw", b"\x10\x33", False),
            (b"f/zero", b"", False),
        )

        def wire(values, version, compressed):
            payload = bytearray()
            index = bytearray(struct.pack("<4sII", b"SUZP", version, len(values)))
            logical_offsets = []
            stored_offsets = []
            logical_cursor = 0
            for name, logical, use_fill in values:
                use_fill = compressed and use_fill and bool(logical)
                stored = 0 if use_fill else len(logical)
                logical_offsets.append(logical_cursor)
                stored_offsets.append(len(payload))
                logical_cursor += len(logical)
                index.extend(struct.pack("<H", len(name)) + name)
                index.extend(
                    struct.pack(
                        "<BQQQII", 0, len(logical), len(payload), stored, binascii.crc32(logical), bool(logical)
                    )
                )
                if logical:
                    index.extend(
                        struct.pack("<BBIQI", int(use_fill), logical[0] if use_fill else 0, len(logical), 0, stored)
                    )
                if not use_fill:
                    payload.extend(logical)
            return (
                bytes(payload + index + struct.pack("<4sIQQ", b"SUZF", version, len(payload), len(index))),
                logical_offsets,
                stored_offsets,
            )

        mixed, logical, stored = wire(entries, 1, True)
        ordinary_v3, _, _ = wire(entries, 3, True)
        raw, _, _ = wire(entries, 1, False)
        all_raw = list(entries)
        all_raw[1] = (b"b/constant", bytes((0xA7, 0xA6, 0xA7, 0xA6, 0xA7)), False)
        all_raw[3] = (b"d/constant", bytes(i % 251 for i in range(257)), False)
        nonconstant, _, _ = wire(all_raw, 1, True)
        self.assertEqual((len(mixed), len(ordinary_v3), len(raw), len(nonconstant)), (365, 365, 627, 627))
        self.assertEqual(logical, [0, 0, 5, 8, 265, 267])
        self.assertEqual(stored, [0, 0, 0, 3, 3, 5])
        self.assertEqual(
            tuple(hashlib.sha256(value).hexdigest() for value in (mixed, ordinary_v3, raw, nonconstant)),
            (
                "7341087c7037323ea2c13932ca6efc20bfa3e2c24c6fa44154d7aff067770d0a",
                "3c691ad59737d4737367fa7914f010d8aa51098c5fe4a5f2b413eb6866901ff2",
                "391b36f1cb1ac82e4d60eff9e887f0bdc3a2c58724b9caae1330394fbb37c48d",
                "cc84240da9ad0a428e48188b08c25e66bab3f0bdcb71d297cd4fa34c83614521",
            ),
        )
        self.assertEqual(nonconstant, wire(all_raw, 1, False)[0])
