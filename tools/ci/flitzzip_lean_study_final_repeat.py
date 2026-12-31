"""Original, default-off final source repeat for the private matched CPU study.

The existing first-tier fixture remains unchanged. This worker independently repeats
its exact owned bytes and roster, with strong raw and Git SHA-256 identity only.
No product invocation, user paths, fixture generation, deletion, timing or release.
"""

from __future__ import annotations

import hashlib
import json
import os
import re
import stat
import sys
from pathlib import Path

HOST_CHECKOUT = r"D:\a\FlitzZip\FlitzZip"
HOST_TEMP = r"D:\a\_temp"
SELF_NAME = "flitzzip_lean_study_final_repeat.py"
FIXTURE_NAME = "flitzzip_lean_real_workload_fixture.py"
MANIFEST_NAME = "flitzzip_lean_real_workload_manifest.json"
FILE_CAP = 1048576
SELF_CAP = 34561
READ_QUANTUM = 65536
MAX_FILES = 39
MAX_PASS_BYTES = 2275239
MAX_READ_ATTEMPTS = 4550556
MAX_EOFS = 78
MAX_SCANS = 5
WINDOWS = os.name == "nt"
FLAGS = getattr(os, "O_BINARY", 0) | getattr(os, "O_NOINHERIT", 0) | getattr(os, "O_CLOEXEC", 0)
if os.name == "posix":
    FLAGS |= os.O_NOFOLLOW

FIXTURE_PIN = (
    27417,
    "168609daf2b5198437a7faaba8a6fbb1dcb622c434091ac5bf22225ac8975d7e",
    "cd5725fd9fe9f0b59b231229cc2891ba4520342feba7b33d7c7dae237e8c1ff2",
)
RAW_MANIFEST_PIN = (
    856061,
    "4bb8e1dd098c7fed4af93c3f15d05cc3874b76bb79b9cb965fea4e2060def89b",
    "dfdb6ac96f5118705dad9404c5b1066c134e4b7a9c9186a2f0b4c7e47a003ceb",
)
MANIFEST_PIN = (
    832079,
    "4e0058af1ac8abab07efa24dda9039830d535b5174cf3f00b9138f182bebb783",
    "7656e4581710a77d9137168eaf0811ecc82c6a9f9df4fd66d2b2d0de420c4a4b",
)
LABELS = (
    "empty_and_metadata",
    "tiny_256",
    "small_4096",
    "duplicates_and_near_257",
    "mixed_structured_96",
    "exact_current_first_party_source_17",
)
COUNTS = (1, 3, 2, 4, 1, 1)
DONORS = (
    (
        "clean_product/flzip_raw_multi.cpp",
        (
            15362,
            "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
            "9d557de3b6bf542e33844526a5610e513a2976e7a23a1875ff621774e0d7633c",
        ),
    ),
    (
        "clean_product/flzip_raw_multi.hpp",
        (
            2451,
            "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
            "3bbec4ee53eed6b8215e58d3638ddf6d398ff54affdf2259345179d81a399ab7",
        ),
    ),
    (
        "clean_product_user_root/flzip_clean_cli.cpp",
        (
            25431,
            "0c668e7b614c1ff6954c7c3d85bc9100fbb01950513aa46be97ee2e64d82e220",
            "bc70f86873fbc5a6b0353906025791b592ba6b8b67607fb0103c7c86948569f6",
        ),
    ),
    (
        "clean_product_user_root/flzip_clean_cli.hpp",
        (
            9659,
            "edb5d5fb68091f94f7d6ae178a7b989c67bfa85de7cbefe42b2e37e3d3df4d78",
            "63295841b24210ca7cf5d375183b7aac65e2789f396789304375ba5b7167f79f",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.cpp",
        (
            30340,
            "d6acd7b31c0acf7b417276ed6f2dc264fead0086475f8b9daceb805881bc2de1",
            "ac5190677d4ea3347fb679194f98b10084ad4ebbda9af14aefad68e3611f8f68",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.hpp",
        (
            6279,
            "f9b9dae0cbfc765c3ed0a658ee31f3246ce3fde123a58217600115936fed32d8",
            "58af9b949d6dba3d7bd5a60ec05d0c1c8b3c1547a9abbf3ac3f43888f7b962c1",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        (
            12929,
            "cf0f060cb3fb89b6a3aa975fc5b2bc18061efc19870f5fddff443c27dd7b07e4",
            "97cc52b021e330c752c7ee57f847b34278b6c87c18045bffd6d71ffa8c0a74cb",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
        (
            30088,
            "91598c7cc44877643e1b31d22d90a17a11a79de6f1a8ac1745c7f56dd6a92570",
            "f74adb3fc810130b77062196cd9e85d86440b6d2ecde7a7b6f35730efe98fa5c",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
        (
            10633,
            "5116ac22663b4fe6fc6e180b46d8c45066c3b46e77e7495f9253fd0b7d00133b",
            "4c171454ff9fe6a6a4a170ae5f8986ec7ac47fef9752bb9bb23f779302590925",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot.cpp",
        (
            29915,
            "054d8e92c730fdee7a6c445066166f6dafc5bb0f1b826078dcf8e8da84abebaf",
            "4df19b3753b129a03286ba08542b347932a4d77b729034ca8c293dc813f5f66c",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot.hpp",
        (
            16277,
            "3f071a72e8c9c1d503b04a259d01a3445e767bd7c568dcd04f47a5478c8d104d",
            "225dc14576ab6772d3d5b1b737485d9e464f5bf97164548e510ae250abc24742",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.cpp",
        (
            11019,
            "d0796165a6359e3cfeec7b9099fc27d23f35c30c483af65cefdfa5831052ae8a",
            "363eeb4562419b5499d30d246afe26d9784eb16890462aad3d8dbfafb96f0600",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.hpp",
        (
            2729,
            "835b58dc4266151ce3806c55b6e5d9ad67772733211bbfbc2d1b275644b2f256",
            "7537f9a36e2caca86264b046bdf5fc01fd5ef857f47253ca4aa9c7cb5477b2f2",
        ),
    ),
    (
        "clean_product_user_root_win32/CMakeLists.txt",
        (
            14252,
            "618c55ee92f0182ce670631639bb07e4cc45b1cd0541efc48bcf292c554f300a",
            "5b61d09d488884251a9dfc2b5f4924dc968c0a346a09cc284960ff2d634331af",
        ),
    ),
    (
        "clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp",
        (
            12686,
            "a0bed49e2138b48390fcb499261fdfa9bd84be7aa50846f509c9c0e4a4cb3b28",
            "40a75c0fbd807d4cc713d902d7f63cb6060afd54df67bfadfc2ca6f8ca8c028a",
        ),
    ),
    (
        "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp",
        (
            14635,
            "ffc930d164ddb8953a4d0b6d03f751fd0b2aca8d6c3c56c848d458a834b7854c",
            "f71bc33e0f52ab2c5034593f3ac8e582415268f4cb4c7708a89859ae5395be7d",
        ),
    ),
    (
        "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp",
        (
            4167,
            "81d713d5f0094e4f42a261c8184cb008405f8d71ef453d135ff9f7dd6242204b",
            "f1c52754bb601ad3a806639925e9a304efd835766333380f173a6bc68be17adb",
        ),
    ),
)
DONOR_DIRS = ("clean_product", "clean_product_user_root", "clean_product_user_root_win32")
DONOR_ROSTERS = (
    ("clean_product", ("flzip_raw_multi.cpp", "flzip_raw_multi.hpp")),
    (
        "clean_product_user_root",
        (
            "flzip_clean_cli.cpp",
            "flzip_clean_cli.hpp",
            "flzip_user_root_archive_reader.cpp",
            "flzip_user_root_archive_reader.hpp",
            "flzip_user_root_native_adapter_backend.hpp",
            "flzip_user_root_native_adapter_records.cpp",
            "flzip_user_root_native_adapter_records.hpp",
            "flzip_user_root_snapshot.cpp",
            "flzip_user_root_snapshot.hpp",
            "flzip_user_root_win32_records.cpp",
            "flzip_user_root_win32_records.hpp",
        ),
    ),
    (
        "clean_product_user_root_win32",
        (
            "CMakeLists.txt",
            "flzip_clean_windows_readonly_main.cpp",
            "flzip_user_root_win32_archive_calls.cpp",
            "flzip_user_root_win32_archive_calls.hpp",
        ),
    ),
)
BASE_NAMES = ("manifest-prereg.json", "real-donor", "workload_fixture.py")

OPEN = []
SCANS = []
LEDGER = {"accepted_bytes": 0, "read_attempts": 0, "eofs": 0, "seeks": 0, "file_closed": 0, "scan_closed": 0}


class Hold(Exception):
    pass


class Unknown(Exception):
    pass


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def certain(ok, reason):
    if not ok:
        raise Unknown(reason)


def pin3(body):
    header = f"blob {len(body)}\0".encode("ascii")
    return len(body), hashlib.sha256(body).hexdigest(), hashlib.sha256(header + body).hexdigest()


def pin_shape(expected):
    return (
        type(expected) is tuple
        and len(expected) == 3
        and type(expected[0]) is int
        and 0 < expected[0] <= FILE_CAP
        and all(type(value) is str and re.fullmatch(r"[0-9a-f]{64}", value) is not None for value in expected[1:])
    )


def pair_reason(current, staged, expected):
    if type(current) is not bytes or type(staged) is not bytes:
        return "PAIR_TYPE"
    if not pin_shape(expected):
        return "PIN_TYPE"
    if pin3(current) != expected:
        return "PIN_MISMATCH"
    if staged != current:
        return "PAIR_MISMATCH"
    return "ACCEPT"


def manifest_reason(raw, staged, expected_raw, expected_canonical):
    if type(raw) is not bytes or not pin_shape(expected_raw) or pin3(raw) != expected_raw:
        return "MANIFEST_RAW_PIN"
    canonical = raw.replace(b"\r\n", b"\n")
    if b"\r" in canonical or canonical.replace(b"\n", b"\r\n") != raw:
        return "MANIFEST_INVERSE"
    if not pin_shape(expected_canonical) or pin3(canonical) != expected_canonical:
        return "MANIFEST_CANONICAL_PIN"
    if type(staged) is not bytes or staged != canonical:
        return "MANIFEST_STAGED"
    return "ACCEPT"


def valid_stage_names(names):
    if type(names) is not tuple or len(names) != 12 or not all(type(name) is str for name in names):
        return False
    if len(set(names)) != 12:
        return False
    for label, count in zip(LABELS, COUNTS, strict=True):
        matches = [name for name in names if re.fullmatch(r"case-" + re.escape(label) + r"-[a-z0-9_]{8}", name)]
        if len(matches) != count:
            return False
    return True


def fields(info):
    named = (
        "st_dev",
        "st_ino",
        "st_mode",
        "st_nlink",
        "st_uid",
        "st_gid",
        "st_size",
        "st_mtime_ns",
        "st_ctime_ns",
    )
    if WINDOWS:
        named += ("st_file_attributes", "st_reparse_tag", "st_birthtime_ns")
    result = tuple(getattr(info, key) for key in named)
    certain(all(type(value) is int for value in result), "MARK_TYPE")
    return result


def plain(info, directory):
    kind = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)
    if WINDOWS:
        kind = kind and (info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) == 0
        kind = kind and info.st_reparse_tag == 0
    return kind and (directory or info.st_nlink == 1) and info.st_ino != 0


def cross_mark(named, held):
    # Same qualified CPython Windows named/held ctime distinction as the prior source.
    return named == held if not WINDOWS else named[:8] + named[9:] == held[:8] + held[9:]


def chain(path):
    need(path.is_absolute(), "CANONICAL_PATH")
    for parent in (*reversed(path.parents), path):
        need(plain(parent.lstat(), True), "PLAIN_DIRECTORY")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_PATH")


def relative(root, rel):
    need(type(rel) is str and re.fullmatch(r"[A-Za-z0-9._/-]+", rel) is not None, "RELATIVE")
    parts = rel.split("/")
    need(all(part and part not in (".", "..") for part in parts), "RELATIVE_PARTS")
    return root.joinpath(*parts)


def read_pass(slot, size, ordinal):
    fd = slot["fd"]
    certain(LEDGER["seeks"] < MAX_EOFS, "SEEK_CAP")
    LEDGER["seeks"] += 1
    position = os.lseek(fd, 0, os.SEEK_SET)
    certain(type(position) is int and position == 0, "SEEK_RESULT")
    body = slot["passes"][ordinal]
    while len(body) < size:
        request = min(size - len(body), READ_QUANTUM)
        certain(LEDGER["read_attempts"] < MAX_READ_ATTEMPTS, "READ_ATTEMPTS")
        LEDGER["read_attempts"] += 1
        slot["pending"] = os.read(fd, request)
        block = slot["pending"]
        certain(type(block) is bytes and 0 < len(block) <= request, "FILE_READ")
        certain(LEDGER["accepted_bytes"] + len(block) <= 2 * MAX_PASS_BYTES, "READ_BYTE_CAP")
        body.extend(block)
        LEDGER["accepted_bytes"] += len(block)
        slot["pending"] = None
    certain(LEDGER["read_attempts"] < MAX_READ_ATTEMPTS and LEDGER["eofs"] < MAX_EOFS, "EOF_CAP")
    LEDGER["read_attempts"] += 1
    slot["pending"] = os.read(fd, 1)
    certain(type(slot["pending"]) is bytes and slot["pending"] == b"", "FILE_EOF")
    LEDGER["eofs"] += 1
    slot["pending"] = None


def read_regular(path, cap):
    chain(path.parent)
    initial = path.lstat()
    need(plain(initial, False) and type(initial.st_size) is int and 0 < initial.st_size <= cap, "FILE_ADMISSION")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_FILE")
    named = fields(initial)
    need(len(OPEN) < MAX_FILES, "HOST_DONOR_ROSTER")
    # Reserve the slot before calling a primitive that can acquire ownership.
    slot = {"active": True, "fd": None, "pending": None, "passes": (bytearray(), bytearray())}
    OPEN.append(slot)
    slot["fd"] = os.open(path, os.O_RDONLY | FLAGS)
    fd = slot["fd"]
    certain(type(fd) is int and fd >= 0, "FILE_OWNER")
    first = os.fstat(fd)
    held = fields(first)
    certain(plain(first, False) and cross_mark(named, held) and fields(path.lstat()) == named, "FILE_MARK")
    for ordinal in range(2):
        read_pass(slot, initial.st_size, ordinal)
        certain(fields(os.fstat(fd)) == held and fields(path.lstat()) == named, "FILE_MARK_REPEAT")
    certain(slot["passes"][0] == slot["passes"][1], "FILE_BODY_REPEAT")
    result = bytes(slot["passes"][0])
    certain(os.close(fd) is None, "FILE_CLOSE")
    certain(fields(path.lstat()) == named, "FILE_POST_CLOSE")
    slot["active"] = False
    slot["fd"] = None
    slot["passes"] = None
    LEDGER["file_closed"] += 1
    return result


def scan_exact(path, expected, cap):
    chain(path)
    before = fields(path.lstat())
    need(len(SCANS) < MAX_SCANS, "HOST_DONOR_ROSTER")
    owner = {"active": True, "iterator": None, "pending": None, "names": []}
    SCANS.append(owner)
    owner["iterator"] = os.scandir(path)
    while True:
        try:
            owner["pending"] = next(owner["iterator"])
        except StopIteration:
            break
        entry = owner["pending"]
        certain(type(entry) is os.DirEntry and type(entry.name) is str and len(owner["names"]) < cap, "SCAN_ENTRY")
        owner["names"].append(entry.name)
        owner["pending"] = None
    certain(owner["iterator"].close() is None and fields(path.lstat()) == before, "SCAN_CLOSE")
    observed = owner["names"]
    owner["active"] = False
    owner["iterator"] = None
    owner["names"] = None
    LEDGER["scan_closed"] += 1
    need(len(observed) == len(expected) and set(observed) == set(expected), "HOST_FINAL_ROSTER")


def hosted_root():
    runid = os.environ.get("GITHUB_RUN_ID")
    need(type(runid) is str and re.fullmatch(r"[1-9][0-9]{0,19}", runid) is not None, "HOST_RUN")
    keys = (
        "GITHUB_RUN_ATTEMPT",
        "GITHUB_ACTIONS",
        "GITHUB_REPOSITORY",
        "GITHUB_EVENT_NAME",
        "GITHUB_REF",
        "GITHUB_REPOSITORY_OWNER",
        "GITHUB_ACTOR",
        "GITHUB_TRIGGERING_ACTOR",
    )
    expected = ("1", "true", "strmt7/FlitzZip", "push", "refs/heads/main", "strmt7", "strmt7", "strmt7")
    need(
        WINDOWS
        and tuple(os.environ.get(key) for key in keys) == expected
        and os.environ.get("GITHUB_WORKSPACE") == HOST_CHECKOUT
        and os.environ.get("RUNNER_TEMP") == HOST_TEMP,
        "HOSTED_PROFILE",
    )
    return Path(HOST_TEMP + r"\flitzzip-lean-" + runid + "-1")


def hosted_repeat(names):
    need(valid_stage_names(names), "HOST_FINAL_ROSTER")
    arena = hosted_root()
    checkout = Path(HOST_CHECKOUT)
    source = checkout / "tools" / "ci"
    own_path = source / SELF_NAME
    need(str(Path(__file__).absolute()) == str(own_path), "HOSTED_SOURCE_ROOT")
    chain(source)
    chain(arena)
    arena_mark = fields(arena.lstat())
    expected_self = os.environ.get("FLITZZIP_LEAN_STUDY_REPEAT_SHA")
    need(
        type(expected_self) is str
        and re.fullmatch(r"[0-9a-f]{64}", expected_self) is not None
        and os.environ.get("FLITZZIP_LEAN_FIXTURE_SHA") == FIXTURE_PIN[1],
        "HOST_FIXTURE_PIN",
    )
    own_body = read_regular(own_path, SELF_CAP)
    need(hashlib.sha256(own_body).hexdigest() == expected_self, "HOST_FIXTURE_PIN")
    self_bytes = len(own_body)
    own_body = None
    fixture = read_regular(source / FIXTURE_NAME, FILE_CAP)
    stored = read_regular(arena / "workload_fixture.py", FILE_CAP)
    need(pair_reason(fixture, stored, FIXTURE_PIN) == "ACCEPT", "HOST_STAGED_FIXTURE")
    fixture = stored = None
    raw = read_regular(source / MANIFEST_NAME, FILE_CAP)
    staged = read_regular(arena / "manifest-prereg.json", FILE_CAP)
    manifest_status = manifest_reason(raw, staged, RAW_MANIFEST_PIN, MANIFEST_PIN)
    need(manifest_status != "MANIFEST_RAW_PIN", "HOST_MANIFEST_CRLF")
    need(manifest_status not in ("MANIFEST_INVERSE", "MANIFEST_CANONICAL_PIN"), "HOST_MANIFEST_INVERSE")
    need(manifest_status == "ACCEPT", "HOST_STAGED_MANIFEST")
    raw = staged = None
    donor_root = arena / "real-donor"
    for path, expected in DONORS:
        current = read_regular(relative(checkout, path), FILE_CAP)
        stored = read_regular(relative(donor_root, path), FILE_CAP)
        status = pair_reason(current, stored, expected)
        need(status != "PIN_MISMATCH", "HOST_DONOR_PIN")
        need(status == "ACCEPT", "HOST_DONOR_REPEAT")
        current = stored = None
    scan_exact(donor_root, DONOR_DIRS, len(DONOR_DIRS) + 1)
    for directory, expected in DONOR_ROSTERS:
        scan_exact(relative(donor_root, directory), expected, len(expected) + 1)
    for name in names:
        chain(arena / name)
    scan_exact(arena, BASE_NAMES + names, 16)
    certain(fields(arena.lstat()) == arena_mark, "ARENA_MARK_REPEAT")
    expected_bytes = 2 * (2239170 + self_bytes)
    certain(
        len(OPEN) == LEDGER["file_closed"] == MAX_FILES
        and len(SCANS) == LEDGER["scan_closed"] == MAX_SCANS
        and LEDGER["accepted_bytes"] == expected_bytes
        and LEDGER["eofs"] == LEDGER["seeks"] == MAX_EOFS
        and 0 < LEDGER["read_attempts"] <= expected_bytes + MAX_EOFS
        and not any(owner["active"] for owner in OPEN + SCANS),
        "REPEAT_OWNER_TERMINAL",
    )
    return {
        "state": "HOSTED_STUDY_SOURCE_REPEAT",
        "files": 17,
        "bytes": 248852,
        "fixtureSha256": FIXTURE_PIN[1],
        "manifestPin": list(MANIFEST_PIN[:2]),
        "caseCount": 12,
        "rootNames": 15,
    }


def profile_test():
    roster_rows = (
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-exact_current_first_party_source_17-00000000",
            ),
            True,
        ),
        (
            (
                "case-exact_current_first_party_source_17-00000000",
                "case-mixed_structured_96-00000000",
                "case-duplicates_and_near_257-00000003",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-small_4096-00000001",
                "case-small_4096-00000000",
                "case-tiny_256-00000002",
                "case-tiny_256-00000001",
                "case-tiny_256-00000000",
                "case-empty_and_metadata-00000000",
            ),
            True,
        ),
        (
            [
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-exact_current_first_party_source_17-00000000",
            ],
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-exact_current_first_party_source_17-00000000",
                "case-tiny_256-00000009",
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-empty_and_metadata-00000000",
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-tiny_256-00000009",
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-exact_current_first_party_source_17-0000000A",
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-exact_current_first_party_source_17-0000000/",
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                17,
            ),
            False,
        ),
        (
            (
                "case-empty_and_metadata-00000000",
                "case-tiny_256-00000000",
                "case-tiny_256-00000001",
                "case-tiny_256-00000002",
                "case-small_4096-00000000",
                "case-small_4096-00000001",
                "case-duplicates_and_near_257-00000000",
                "case-duplicates_and_near_257-00000001",
                "case-duplicates_and_near_257-00000002",
                "case-duplicates_and_near_257-00000003",
                "case-mixed_structured_96-00000000",
                "case-exact_current_first_party_source_17-\xad0000000",
            ),
            False,
        ),
    )
    pair_rows = (
        (
            b"abc\n",
            b"abc\n",
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "ACCEPT",
        ),
        (
            bytearray(b"abc\n"),
            b"abc\n",
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PAIR_TYPE",
        ),
        (
            b"abc\n",
            bytearray(b"abc\n"),
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PAIR_TYPE",
        ),
        (
            b"abc\n",
            b"abc\n",
            [
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ],
            "PIN_TYPE",
        ),
        (
            b"abc\n",
            b"abc\n",
            (
                True,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PIN_TYPE",
        ),
        (
            b"abc\n",
            b"abc\n",
            (
                5,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PIN_MISMATCH",
        ),
        (
            b"abc\n",
            b"abc\n",
            (
                4,
                "77f5bf317ee3d1d32fae58b90affd3217600d2f14d850ee2ef42ecdbe83c6a27",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PIN_MISMATCH",
        ),
        (
            b"abc\n",
            b"abc\n",
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "6d8e25fae96a79f5b19ca33d4ab8c8180b35be31cd2b1a59052204859c60e537",
            ),
            "PIN_MISMATCH",
        ),
        (
            b"abc\n",
            b"aBc\n",
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PAIR_MISMATCH",
        ),
        (
            b"aBc\n",
            b"aBc\n",
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PIN_MISMATCH",
        ),
        (
            b"abc\n",
            b"abc\n!",
            (
                4,
                "edeaaff3f1774ad2888673770c6d64097e391bc362d7d6fb34982ddf0efd18cb",
                "e0ef420a1a0d1453326d2a2f9ee85d802dd9e8a69162e8d8bfd7a43836b2430c",
            ),
            "PAIR_MISMATCH",
        ),
    )
    manifest_rows = (
        (
            b"A\r\nB\r\n",
            b"A\nB\n",
            (
                6,
                "7b359b528c3d0672038d49338e9988706350600ec5f6514ced57784d5bfa6bda",
                "a06c1a53bc6b09ad6726148cea8d4a4488fdef679be59c49ad51010cdb16887d",
            ),
            (
                4,
                "daee1cd25194ae952d046ad9b9c81d3c07dc5332440b58d6d7461b248be56712",
                "cb89db6895b3ad0f32a1dc46b4df2440175371ae4566ecd1104f8ee15ae79774",
            ),
            "ACCEPT",
        ),
        (
            b"A\r\nC\r\n",
            b"A\nB\n",
            (
                6,
                "7b359b528c3d0672038d49338e9988706350600ec5f6514ced57784d5bfa6bda",
                "a06c1a53bc6b09ad6726148cea8d4a4488fdef679be59c49ad51010cdb16887d",
            ),
            (
                4,
                "daee1cd25194ae952d046ad9b9c81d3c07dc5332440b58d6d7461b248be56712",
                "cb89db6895b3ad0f32a1dc46b4df2440175371ae4566ecd1104f8ee15ae79774",
            ),
            "MANIFEST_RAW_PIN",
        ),
        (
            b"A\nB\r\n",
            b"A\nB\n",
            (
                5,
                "0ba23ab5788bb2899b5437883b35ed49f2bf818eefcceae0aded41c2eea3a9ca",
                "604d5609158c054a271e541c77335314ca77ee5f3f1ab31d9336b9a051a92bbc",
            ),
            (
                4,
                "daee1cd25194ae952d046ad9b9c81d3c07dc5332440b58d6d7461b248be56712",
                "cb89db6895b3ad0f32a1dc46b4df2440175371ae4566ecd1104f8ee15ae79774",
            ),
            "MANIFEST_INVERSE",
        ),
        (
            b"A\rB\r\n",
            b"A\nB\n",
            (
                5,
                "819a9aeadd663b37c22707452c63a8c641714439512d823120081ed50e4096a6",
                "c87a86f38a34558dcad603fede73b422f6911ae1229d89bfbff0e2ac4290de0e",
            ),
            (
                4,
                "daee1cd25194ae952d046ad9b9c81d3c07dc5332440b58d6d7461b248be56712",
                "cb89db6895b3ad0f32a1dc46b4df2440175371ae4566ecd1104f8ee15ae79774",
            ),
            "MANIFEST_INVERSE",
        ),
        (
            b"A\r\nB\r\n",
            b"A\nB\n",
            (
                6,
                "7b359b528c3d0672038d49338e9988706350600ec5f6514ced57784d5bfa6bda",
                "a06c1a53bc6b09ad6726148cea8d4a4488fdef679be59c49ad51010cdb16887d",
            ),
            (
                4,
                "e184bae4ce7b4bf189edbb464a79196fe005e9bbe677fdf83927cee359d6569d",
                "e45955168930e77ce0659b64db654706f7a17175e55e1b3a4bc8d84460e677d4",
            ),
            "MANIFEST_CANONICAL_PIN",
        ),
        (
            b"A\r\nB\r\n",
            b"A\nC\n",
            (
                6,
                "7b359b528c3d0672038d49338e9988706350600ec5f6514ced57784d5bfa6bda",
                "a06c1a53bc6b09ad6726148cea8d4a4488fdef679be59c49ad51010cdb16887d",
            ),
            (
                4,
                "daee1cd25194ae952d046ad9b9c81d3c07dc5332440b58d6d7461b248be56712",
                "cb89db6895b3ad0f32a1dc46b4df2440175371ae4566ecd1104f8ee15ae79774",
            ),
            "MANIFEST_STAGED",
        ),
    )
    roster_pass = pair_pass = manifest_pass = 0
    for names, expected in roster_rows:
        need(valid_stage_names(names) is expected, "HOST_CONTROL")
        roster_pass += expected
    for current, staged, expected, why in pair_rows:
        need(pair_reason(current, staged, expected) == why, "HOST_CONTROL")
        pair_pass += why == "ACCEPT"
    for raw, staged, expected_raw, expected_canonical, why in manifest_rows:
        need(manifest_reason(raw, staged, expected_raw, expected_canonical) == why, "HOST_CONTROL")
        manifest_pass += why == "ACCEPT"
    need(
        (len(roster_rows), roster_pass, len(pair_rows), pair_pass, len(manifest_rows), manifest_pass)
        == (11, 2, 11, 1, 6, 1),
        "HOST_CONTROL",
    )
    need(not OPEN and not SCANS and not any(LEDGER.values()), "HOST_CONTROL")
    print(
        "ZIP_LEAN_STUDY_REPEAT_PURE_R1 roster=11 rosterPass=2 rosterRefused=9 pair=11 pairPass=1 "
        "pairRefused=10 manifest=6 manifestPass=1 manifestRefused=5 files=NO native=NO raw=NO"
    )


def main():
    if sys.argv[1:] == ["profile-test"]:
        profile_test()
        return
    need(len(sys.argv) == 14 and sys.argv[1] == "hosted-study-repeat", "ARGS")
    print(json.dumps(hosted_repeat(tuple(sys.argv[2:])), sort_keys=True))


if __name__ == "__main__":
    try:
        main()
    except Hold as exc:
        if any(owner["active"] for owner in OPEN + SCANS):
            print("ZIP_WORKLOAD UNKNOWN RETAINED_OWNER", file=sys.stderr)
            raise SystemExit(79) from None
        print("ZIP_WORKLOAD HOLD " + str(exc), file=sys.stderr)
        raise SystemExit(78) from None
    except BaseException:
        print("ZIP_WORKLOAD UNKNOWN RETAINED_OWNER", file=sys.stderr)
        raise SystemExit(79) from None
