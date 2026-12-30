"""Source-only synchronization contract for the shared original CPU block research.

The fixed destination graph is a review boundary, not a native build, execution,
security scan, commercial-rights determination, or product dispatch. Named and
held metadata are point observations of a controlled checkout, not a claim about
a hostile concurrent namespace. Native repository object IDs remain independent
publication and receipt checks; this source-byte gate uses only SHA-256.
"""

import hashlib
import os
import stat
import unittest
from pathlib import Path
from types import SimpleNamespace

REPO = Path(__file__).absolute().parents[1]
ROLES = {
    "research/common_cpu_block/CMakeLists.txt": (
        19651,
        "e5c864b3c52bbc26b6f7e33bf32df980f9fd0f3316e4a5de3c11df81c5e882da",
        "7a44ea4a315340ae3436993b972d0fa0ede41760fa4a99cd60daa0c153df9195",
    ),
    "research/common_cpu_block/README.md": (
        4789,
        "ccd81fa58c55812a68ff0ac20313850c1a18ab29ab0d8074d9913fe3208de162",
        "bfeb6f641352c313f80f9545dce7db76354c2860e1b724caad9f98409d7e5112",
    ),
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
    "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp": (
        9711,
        "51bafa22e88261988090e46e838ed2fa44fbdea7ac5277ec054403bf8266434f",
        "371936c515c1a42f93e00e90f876f2cbf1c3f1f9cb08f2be6dca8a4fee20f743",
    ),
    "research/common_cpu_block/block_codec_v1_public_consumer.cpp": (
        570,
        "35404f3d3cb29b8d8694aa489be1e490aaed1e21598e5329595d66297fc838eb",
        "17b200015c8c9430efa444e30303d97cdb8589c162886427a61b7082715ee59c",
    ),
    "research/common_cpu_block/block_codec_v1_test_fixtures.hpp": (
        15165,
        "99abf6fdc1768725b5cd49017d6c0ef749005f9ba51cd3c25e7a498269db0f25",
        "172b74ae151e79437ea8e6d5469371e785331971667f925266507c62a2e69bfd",
    ),
    "research/common_cpu_block/block_codec_v1_tests.cpp": (
        32281,
        "0b26bc7d5dc900a13fa2846918cf20705dbd46750f660ef527c9b1b0b45b4138",
        "9c4c5600dad53862e900cf61f7dbb8635c9a66bf074b23711d2dc71c0a9c9a6f",
    ),
    "research/common_cpu_block/block_codec_v1_wire.hpp": (
        9047,
        "870c1c8ffda16a3132810133a09bc1bbe2fe3ea167637c98a5805dd4be3aa908",
        "fe22d2fd27d83cfc4f6fd488b58709a764a99537645bb7fe1d914cc92dfc3344",
    ),
    "research/common_cpu_block/owned_paid_record_lane_v1.cpp": (
        20227,
        "3c591ec7f2e2b0c707b4f0f5448425bc733d8953c4156825e261297173874444",
        "9036507215864918947bda1cd54c069663f8c4248ccd4c467f80eb6e5450c7f0",
    ),
    "research/common_cpu_block/owned_paid_record_lane_v1.hpp": (
        3671,
        "2ff5b5eea58cf13018c57ed5f60343f1bbc928fc03bab81cdda6e50dea6a6dcb",
        "b7d8b6e0dc89410e0d527b0fd498304d0ca427e64524f722216d4af35f6687e5",
    ),
    "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp": (
        22743,
        "b1e8d0fb0c6f009d0d56903e3820c2cb4b1b6de67ab63ac1398bf7144fc03838",
        "c26dee691e3ea69e0ab582d16be04f475bb29af724c97c4c057639cac5eab413",
    ),
    "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": (
        11466,
        "467eb3d021385715954c74b1a15427eb105045836ded53ef49e6c869bac44214",
        "636a138aa7185fd6d1c1d6071addeaeb02ed4ac19448a552b9e764e1812471ee",
    ),
    "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": (
        10869,
        "fd3f853b0642b07ad29f536b64e85c850066e17a882e05e95345fbfb914296af",
        "24cbe2388656d68ef39d853f0264d35e77164652a0bf13b22973d5824e65c668",
    ),
    "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": (
        14012,
        "3f65130e6f52121fde79b9981b2875cfe3f84a2cabc5ff4063f5eac34c86b6d5",
        "288daa9631a3a1c62480522f63552a72ed15c87eac80e969c810f6b0048de5ad",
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
MAX_ROLE = 65536
MAX_TOTAL = 551971
MAX_DIRS = 7
# These two separately qualified ZIP source roots are not shared codec roles.
# Only their exact ordinary directory names are admitted at the research root.
ZIP_OWNED_RESEARCH_SIBLINGS = frozenset(("clean_archive_compression", "clean_raw_fill", "clean_archive_transactions"))


def pin(body):
    """Return exact byte extent, raw SHA-256 and Git SHA-256."""
    git = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return (
        len(body),
        hashlib.sha256(body).hexdigest(),
        hashlib.sha256(git).hexdigest(),
    )


def roster():
    """Derive the exact bounded directory graph from the literal source roster."""
    result = {}
    for role in ROLES:
        parts = role.split("/")
        if parts[0] != "research" or any(part in ("", ".", "..") for part in parts):
            raise ValueError("invalid shared source role")
        for index in range(1, len(parts)):
            parent = "/".join(parts[:index])
            result.setdefault(parent, set()).add(parts[index])
    if len(result) != MAX_DIRS or len(ROLES) != 42:
        raise ValueError("shared source shape changed")
    if result["research"] & ZIP_OWNED_RESEARCH_SIBLINGS:
        raise ValueError("shared source sibling role collision")
    result["research"].update(ZIP_OWNED_RESEARCH_SIBLINGS)
    if any(not 0 < extent <= MAX_ROLE for extent, *_ in ROLES.values()):
        raise ValueError("shared source role cap")
    if sum(value[0] for value in ROLES.values()) > MAX_TOTAL:
        raise ValueError("shared source aggregate cap")
    return result


def verify_bodies(bodies):
    """Admit only the exact frozen 42-role byte set; never execute those bytes."""
    if type(bodies) is not dict or any(type(key) is not str for key in bodies):
        raise ValueError("shared source body shape")
    if set(bodies) != set(ROLES):
        raise ValueError("shared source body roster")
    for role, expected in ROLES.items():
        body = bodies[role]
        if type(body) is not bytes or len(body) != expected[0] or pin(body) != expected:
            raise ValueError("shared source pin")


def ordinary(info, *, directory):
    kind = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)
    reparse = getattr(info, "st_file_attributes", 0) & 0x400
    return kind and not reparse and (directory or info.st_nlink == 1)


def ordinary_clean_sibling(name, info):
    return name in ZIP_OWNED_RESEARCH_SIBLINGS and ordinary(info, directory=True)


MARK_FIELDS = (
    "st_dev",
    "st_ino",
    "st_mode",
    "st_size",
    "st_nlink",
    "st_mtime_ns",
    "st_ctime_ns",
)
WINDOWS_FIELDS = ("st_birthtime_ns", "st_file_attributes", "st_reparse_tag")


def mark(info, windows):
    fields = MARK_FIELDS + (WINDOWS_FIELDS if windows else ())
    return tuple(getattr(info, field) for field in fields)


def cross_view(named, held, windows):
    # The existing qualified clean-source CPython Windows relation compares
    # every field except ctime across named/held APIs. Named ctime must equal
    # explicit birthtime; both complete marks still repeat within their view.
    if not ordinary(named, directory=False) or not ordinary(held, directory=False):
        return False
    if not windows:
        return mark(named, False) == mark(held, False)
    fields = tuple(field for field in MARK_FIELDS + WINDOWS_FIELDS if field != "st_ctime_ns")
    return (
        named.st_dev != 0
        and named.st_ino != 0
        and named.st_ctime_ns == named.st_birthtime_ns
        and all(getattr(named, field) == getattr(held, field) for field in fields)
    )


class SourceReader:
    """Fixed read-only source test with retained owner on unknown retirement."""

    def __init__(self, base):
        self.base = base
        self.dirs = roster()
        self.slots = dict.fromkeys((*self.dirs, *ROLES))
        self.windows = os.name == "nt"
        self.held = False
        self.failed = False
        self.started = False
        self.complete = False

    def require_role(self, role):
        if (
            not self.started
            or self.complete
            or self.failed
            or self.held
            or role not in self.slots
            or self.slots[role] is not None
        ):
            raise ValueError("shared source owner state")

    def begin(self, role):
        self.require_role(role)
        self.held = True

    def retire(self, role, *, directory):
        if self.failed or role not in self.slots:
            raise ValueError("shared source retirement held")
        owner = self.slots[role]
        if not self.held or owner is None:
            self.failed = True
            raise ValueError("shared source owner absent")
        try:
            if directory:
                owner.close()
            else:
                os.close(owner)
        except BaseException:
            self.failed = True
            raise
        self.slots[role] = None
        self.held = False

    def read_directory(self, role, expected):
        self.require_role(role)
        if role not in self.dirs or expected != self.dirs[role]:
            raise ValueError("shared source directory admission")
        path = self.base / role
        before = path.lstat()
        if not ordinary(before, directory=True):
            raise ValueError("shared source directory role")
        self.begin(role)
        try:
            self.slots[role] = os.scandir(path)
        except BaseException:
            self.failed = True
            raise
        seen = set()
        try:
            for entry in self.slots[role]:
                if entry.name not in expected or entry.name in seen:
                    raise ValueError("shared source directory roster")
                if (
                    role == "research"
                    and entry.name in ZIP_OWNED_RESEARCH_SIBLINGS
                    and not ordinary_clean_sibling(entry.name, entry.stat(follow_symlinks=False))
                ):
                    raise ValueError("separate clean source directory role")
                seen.add(entry.name)
            if seen != expected:
                raise ValueError("shared source directory missing role")
        finally:
            self.retire(role, directory=True)
        if mark(path.lstat(), self.windows) != mark(before, self.windows):
            raise ValueError("shared source directory changed")
        return mark(before, self.windows)

    def read_file(self, role, expected):
        self.require_role(role)
        if role not in ROLES or expected != ROLES[role]:
            raise ValueError("shared source file admission")
        path = self.base / role
        before = path.lstat()
        extent = expected[0]
        if not ordinary(before, directory=False) or before.st_size != extent:
            raise ValueError("shared source ordinary role")
        flags = os.O_RDONLY | getattr(os, "O_BINARY", 0)
        flags |= getattr(os, "O_NONBLOCK", 0) | getattr(os, "O_NOFOLLOW", 0)
        self.begin(role)
        try:
            self.slots[role] = os.open(path, flags)
        except BaseException:
            self.failed = True
            raise
        fd = self.slots[role]
        try:
            info = os.fstat(fd)
            if not cross_view(before, info, self.windows):
                raise ValueError("shared source held role")
            held_mark = mark(info, self.windows)
            named_mark = mark(before, self.windows)
            first = self.read_exact(fd, extent)
            if mark(os.fstat(fd), self.windows) != held_mark or os.lseek(fd, 0, os.SEEK_SET):
                raise ValueError("shared source first read changed")
            second = self.read_exact(fd, extent)
            if first != second or mark(os.fstat(fd), self.windows) != held_mark:
                raise ValueError("shared source repeat changed")
            if mark(path.lstat(), self.windows) != named_mark:
                raise ValueError("shared source named role changed")
        finally:
            self.retire(role, directory=False)
        if mark(path.lstat(), self.windows) != named_mark or pin(first) != expected:
            raise ValueError("shared source terminal role pin")
        return first

    @staticmethod
    def read_exact(fd, extent):
        chunks = bytearray()
        while len(chunks) < extent:
            part = os.read(fd, min(4096, extent - len(chunks)))
            if not part:
                raise ValueError("shared source short read")
            chunks.extend(part)
        if os.read(fd, 1):
            raise ValueError("shared source trailing bytes")
        return bytes(chunks)

    def read(self):
        if self.started or self.failed or self.held:
            raise ValueError("shared source reader is one-shot")
        self.started = True
        try:
            bodies = self.read_selected()
        except BaseException:
            self.failed = True
            raise
        self.complete = True
        return bodies

    def read_selected(self):
        if not self.started or self.failed or self.held or self.complete:
            raise ValueError("shared source reader state")
        before = os.lstat(self.base)
        if not ordinary(before, directory=True):
            raise ValueError("shared source checkout root")
        observed = {role: self.read_directory(role, expected) for role, expected in self.dirs.items()}
        bodies = {role: self.read_file(role, expected) for role, expected in ROLES.items()}
        for role, initial in observed.items():
            if self.read_directory(role, self.dirs[role]) != initial:
                raise ValueError("shared source directory repeat")
        if (
            mark(os.lstat(self.base), self.windows) != mark(before, self.windows)
            or self.held
            or self.failed
            or any(owner is not None for owner in self.slots.values())
        ):
            raise ValueError("shared source checkout changed")
        verify_bodies(bodies)
        return bodies


class SharedCommonCpuBlockContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Keep the owner graph reachable on an exceptional/unknown retirement.
        cls.reader = SourceReader(REPO)
        cls.bodies = cls.reader.read()

    def test_exact_pins_and_shape(self):
        verify_bodies(self.bodies)
        self.assertEqual(
            pin(b"abc"),
            (
                3,
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
                "c1cf6e465077930e88dc5136641d402f72a229ddd996f627d60e9639eaba35a6",
            ),
        )
        self.assertEqual(len(self.bodies), 42)
        self.assertEqual(sum(len(body) for body in self.bodies.values()), MAX_TOTAL)
        self.assertEqual(len(roster()), 7)
        self.assertEqual(
            roster()["research"],
            {
                "common_cpu_block",
                "decimal_lane",
                "private_app_cpu",
                "clean_archive_compression",
                "clean_raw_fill",
                "clean_archive_transactions",
            },
        )
        directory = SimpleNamespace(st_mode=stat.S_IFDIR | 0o500, st_file_attributes=0)
        for sibling in ZIP_OWNED_RESEARCH_SIBLINGS:
            self.assertTrue(ordinary_clean_sibling(sibling, directory))
            self.assertFalse(ordinary_clean_sibling(sibling.upper(), directory))
            for mode, attributes in ((stat.S_IFREG, 0), (stat.S_IFLNK, 0), (stat.S_IFDIR, 0x400)):
                self.assertFalse(
                    ordinary_clean_sibling(sibling, SimpleNamespace(st_mode=mode, st_file_attributes=attributes))
                )
        self.assertFalse(ordinary_clean_sibling("foreign", directory))
        cpp = [role for role in self.bodies if role.endswith(".cpp")]
        headers = [role for role in self.bodies if role.endswith(".hpp")]
        self.assertEqual((len(cpp), len(headers)), (6, 34))

    def test_closed_body_refusals(self):
        first = next(iter(ROLES))
        variants = (
            {**self.bodies, "research/extra.hpp": b""},
            {role: body for role, body in self.bodies.items() if role != first},
            {**self.bodies, first: self.bodies[first] + b"x"},
            {**self.bodies, first: b"x" + self.bodies[first][1:]},
            {**self.bodies, first: bytearray(self.bodies[first])},
        )
        for malformed in variants:
            with self.assertRaises(ValueError):
                verify_bodies(malformed)
        for role in (
            "research/common_cpu_block/owned_paid_record_lane_v1.cpp",
            "research/common_cpu_block/owned_paid_record_lane_v1.hpp",
            "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp",
        ):
            with self.subTest(role=role):
                for malformed in (
                    {name: body for name, body in self.bodies.items() if name != role},
                    {**self.bodies, role: b"x" + self.bodies[role][1:]},
                ):
                    with self.assertRaises(ValueError):
                        verify_bodies(malformed)

    def test_standalone_graph_remains_opt_in(self):
        cmake = self.bodies["research/common_cpu_block/CMakeLists.txt"]
        self.assertNotIn(b"add_subdirectory", cmake)
        self.assertIn(b"FLITZ_RAM_CLEAN_PHRASE_PROFILE=1", cmake)
        self.assertTrue(cmake.startswith(b"cmake_minimum_required"))
        options = (
            b"FLITZ_ENABLE_COMMON_CPU_BLOCK_CODEC_V1_DEV",
            b"FLITZ_COMMON_CPU_BLOCK_CODEC_V1_MSVC_DEV",
            b"FLITZ_COMMON_CPU_BLOCK_CODEC_V1_SANITIZERS",
            b"FLITZ_ENABLE_COMMON_CPU_BLOCK_FAST_NOMATCH_DEV",
            b"FLITZ_ENABLE_COMMON_CPU_PAID_RECORD_LANE_DEV",
        )
        for name in options:
            start = b"option(" + name + b"\n"
            self.assertEqual(cmake.count(start), 1)
            option = cmake.split(start, 1)[1].split(b")\n", 1)[0]
            self.assertTrue(option.endswith(b" OFF"))
        self.assertLess(
            cmake.index(b"if(NOT FLITZ_ENABLE_COMMON_CPU_BLOCK_CODEC_V1_DEV)"),
            cmake.index(b"project(FlitzCommonCpuBlockCodecV1Dev"),
        )

    def test_windows_named_held_relation(self):
        fields = dict(
            st_dev=1,
            st_ino=2,
            st_mode=stat.S_IFREG | 0o400,
            st_size=3,
            st_nlink=1,
            st_mtime_ns=4,
            st_ctime_ns=5,
            st_birthtime_ns=5,
            st_file_attributes=0,
            st_reparse_tag=0,
        )
        named = SimpleNamespace(**fields)
        same = SimpleNamespace(**fields)
        self.assertTrue(cross_view(named, same, False))
        changed = SimpleNamespace(**{**fields, "st_ctime_ns": 6})
        self.assertTrue(cross_view(named, changed, True))
        self.assertFalse(cross_view(named, changed, False))
        self.assertFalse(cross_view(changed, same, True))
        for field in ("st_dev", "st_ino", "st_size", "st_mtime_ns", "st_birthtime_ns"):
            with self.subTest(field=field):
                other = SimpleNamespace(**{**fields, field: fields[field] + 1})
                self.assertFalse(cross_view(named, other, True))
        self.assertFalse(cross_view(named, SimpleNamespace(**{**fields, "st_file_attributes": 0x400}), True))

    def test_unknown_retirement_has_no_retry_or_successor(self):
        class FakeDirectory:
            def __init__(self, fails):
                self.fails = fails
                self.attempts = 0

            def close(self):
                self.attempts += 1
                if self.fails:
                    raise OSError("invented close refusal")

        role = "research"
        known = SourceReader(REPO)
        known.started = True
        known.begin(role)
        good = FakeDirectory(False)
        known.slots[role] = good
        known.retire(role, directory=True)
        self.assertEqual(good.attempts, 1)
        self.assertIsNone(known.slots[role])
        self.assertFalse(known.held)
        unknown = SourceReader(REPO)
        unknown.started = True
        unknown.begin(role)
        bad = FakeDirectory(True)
        unknown.slots[role] = bad
        with self.assertRaises(OSError):
            unknown.retire(role, directory=True)
        self.assertTrue(unknown.failed and unknown.held)
        self.assertIs(unknown.slots[role], bad)
        with self.assertRaises(ValueError):
            unknown.retire(role, directory=True)
        with self.assertRaises(ValueError):
            unknown.begin("research/common_cpu_block")
        self.assertEqual(bad.attempts, 1)


if __name__ == "__main__":
    unittest.main()
