"""Original second-tier private 100k-file fixture generation and independent readback.

No product invocation, user paths, overwrite, deletion, timing or release. The
first-tier native roundtrips must qualify before any T2 archive observation.
The ordinary path and same-view metadata primitives retain the exact T1 source.
"""

from __future__ import annotations

import errno
import hashlib
import json
import os
import re
import shutil
import stat
import struct
import sys
from pathlib import Path

BASE = Path(__file__).absolute().parent
STAGED_NAME = "workload_fixture_t2.py"
CASE_NAME = "case-tiny-varied-100k"
HOST_CHECKOUT = r"D:\a\FlitzZip\FlitzZip"
HOST_TEMP = r"D:\a\_temp"
SIZES = (0, 1, 7, 31, 63, 255, 512, 1024, 2048, 4096)
FILES = 100000
DIRECTORIES = 1100
LOGICAL = 80370000
WIRE_BYTES = 8861700
WIRE_SHA = "4a5a2bbfa59803af44fe153d014ffa9bc0ca8d12f6a5b0ae76eee4e2bcc0282e"
ARCHIVE_CAP = 134217728
RECEIPT_CAP = 65536
RESERVE = 2147483648
WINDOWS = os.name == "nt"
FLAGS = getattr(os, "O_CLOEXEC", 0) | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOINHERIT", 0)
if os.name == "posix":
    FLAGS |= os.O_NOFOLLOW
elif not WINDOWS:
    raise SystemExit(78)
ACTIVE = None
COUNTS = {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 0, "scansClosed": 0}


class Hold(Exception):
    pass


class Unknown(Exception):
    pass


def need(ok, label):
    if not ok:
        raise Hold(label)


def certain(ok, label):
    if not ok:
        raise Unknown(label)


def sha(body):
    return hashlib.sha256(body).hexdigest()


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
    certain(all(type(v) is int for v in result), "MARK_TYPE")
    return result


def plain(info, directory):
    kind = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode)
    if WINDOWS:
        kind = kind and (info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) == 0
        kind = kind and info.st_reparse_tag == 0
    return kind and (directory or info.st_nlink == 1) and info.st_ino != 0


def cross_mark(named, held):
    # CPython Windows named ctime is creation time; fd ctime is change time.
    # Preserve both same-view marks and exact birthtime cross-view.
    return named == held if not WINDOWS else named[:8] + named[9:] == held[:8] + held[9:]


def chain(path):
    need(path.is_absolute(), "CANONICAL_PATH")
    for parent in (*reversed(path.parents), path):
        need(plain(parent.lstat(), True), "PLAIN_DIRECTORY")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_PATH")


def reserve(kind, path, payload=None):
    global ACTIVE
    certain(ACTIVE is None, "OWNER_GRAPH")
    ACTIVE = {
        "kind": kind,
        "path": path,
        "attempted": False,
        "fd": None,
        "iterator": None,
        "payload": payload,
        "pending": None,
    }
    return ACTIVE


def retire(slot):
    global ACTIVE
    certain(ACTIVE is slot and slot["attempted"] and slot["fd"] is None and slot["iterator"] is None, "OWNER_GRAPH")
    slot["pending"] = None
    slot["payload"] = None
    ACTIVE = None


def close_fd(slot):
    fd = slot["fd"]
    certain(type(fd) is int and fd >= 0 and os.close(fd) is None, "FILE_CLOSE")
    try:
        os.fstat(fd)
    except OSError as exc:
        certain(exc.errno == errno.EBADF, "FILE_CLOSE")
    else:
        raise Unknown("FILE_CLOSE")
    slot["fd"] = None


def mkdir_new(path):
    chain(path.parent)
    slot = reserve("mkdir", path)
    slot["attempted"] = True
    certain(os.mkdir(path, 0o700) is None, "DIRECTORY_CREATE")
    chain(path)
    retire(slot)
    COUNTS["directoriesCreated"] += 1


def read_file(path, cap, expected=None, retain=False):
    chain(path.parent)
    initial = path.lstat()
    need(plain(initial, False) and 0 <= initial.st_size <= cap, "FILE_ADMISSION")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_FILE")
    if expected is not None:
        need(type(expected) is bytes and initial.st_size == len(expected), "FILE_EXTENT")
    need(not retain or cap <= RECEIPT_CAP, "RETAIN_CAP")
    named = fields(initial)
    slot = reserve("read", path, bytearray() if retain else None)
    slot["expected"] = expected
    slot["attempted"] = True
    slot["fd"] = os.open(path, os.O_RDONLY | FLAGS)
    fd = slot["fd"]
    first = os.fstat(fd)
    held = fields(first)
    certain(plain(first, False) and cross_mark(named, held) and fields(path.lstat()) == named, "FILE_MARK")
    digest = hashlib.sha256()
    position = 0
    matched = True
    while position < initial.st_size:
        request = min(65536, initial.st_size - position)
        slot["pending"] = os.read(fd, request)
        block = slot["pending"]
        certain(type(block) is bytes and 0 < len(block) <= request, "FILE_READ")
        digest.update(block)
        if expected is not None and block != expected[position : position + len(block)]:
            matched = False
        if retain:
            slot["payload"].extend(block)
        position += len(block)
        slot["pending"] = None
    slot["pending"] = os.read(fd, 1)
    certain(
        slot["pending"] == b"" and fields(os.fstat(fd)) == held and fields(path.lstat()) == named, "FILE_EOF_REPEAT"
    )
    close_fd(slot)
    certain(fields(path.lstat()) == named, "FILE_POST_CLOSE")
    result = bytes(slot["payload"]) if retain else None
    retire(slot)
    COUNTS["readsClosed"] += 1
    need(matched, "FILE_BODY")
    return {"bytes": position, "sha256": digest.hexdigest()}, named, result


def write_close_mark(before, after, windows):
    if type(before) is not tuple or type(after) is not tuple or type(windows) is not bool:
        return False
    if windows:
        # Win32 File Times: last-write time can finalize when the writing handle closes.
        # Only mtime (field 7) may change here; every other named field remains exact.
        return len(before) == len(after) == 12 and before[:7] + before[8:] == after[:7] + after[8:]
    return len(before) == len(after) == 9 and before == after


def write_file(path, body, cap):
    chain(path.parent)
    need(type(body) is bytes and len(body) <= cap <= RECEIPT_CAP, "WRITE_CAP")
    slot = reserve("write", path, body)
    slot["offset"] = 0
    slot["attempted"] = True
    slot["fd"] = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | FLAGS, 0o400)
    fd = slot["fd"]
    first = os.fstat(fd)
    named = path.lstat()
    certain(
        plain(first, False) and plain(named, False) and first.st_size == 0 and cross_mark(fields(named), fields(first)),
        "WRITE_CREATED",
    )
    while slot["offset"] < len(body):
        offset = slot["offset"]
        slot["pending"] = body[offset : offset + 65536]
        count = os.write(fd, slot["pending"])
        certain(type(count) is int and 0 < count <= len(slot["pending"]), "WRITE_PROGRESS")
        slot["offset"] += count
        slot["pending"] = None
    final = os.fstat(fd)
    named = path.lstat()
    certain(
        plain(final, False)
        and plain(named, False)
        and final.st_size == len(body)
        and final.st_dev == first.st_dev
        and final.st_ino == first.st_ino
        and cross_mark(fields(named), fields(final)),
        "WRITE_FINAL",
    )
    close_fd(slot)
    post = path.lstat()
    post_mark = fields(post)
    certain(plain(post, False) and write_close_mark(fields(named), post_mark, WINDOWS), "WRITE_POST_CLOSE")
    retire(slot)
    COUNTS["writesClosed"] += 1
    observed, readback_mark, _ = read_file(path, cap, expected=body)
    certain(readback_mark == post_mark, "WRITE_READBACK_MARK")
    need(observed == {"bytes": len(body), "sha256": sha(body)}, "WRITE_READBACK")


def names_exact(path, expected):
    chain(path)
    need(type(expected) is tuple and len(expected) <= 100 and len(set(expected)) == len(expected), "ROSTER_SHAPE")
    before = fields(path.lstat())
    slot = reserve("directory", path, [])
    slot["attempted"] = True
    slot["iterator"] = os.scandir(path)
    while True:
        try:
            slot["pending"] = next(slot["iterator"])
        except StopIteration:
            break
        leaf = slot["pending"].name
        certain(type(leaf) is str and 0 < len(leaf) <= 255 and len(slot["payload"]) < len(expected), "ROSTER_CAP")
        slot["payload"].append(leaf)
        slot["pending"] = None
    certain(slot["iterator"].close() is None and fields(path.lstat()) == before, "DIRECTORY_REPEAT")
    slot["iterator"] = None
    observed = tuple(sorted(slot["payload"]))
    retire(slot)
    COUNTS["scansClosed"] += 1
    need(observed == tuple(sorted(expected)), "DIRECTORY_ROSTER")
    return before


def random_body(tag, index, size):
    return b"".join(
        hashlib.sha256(b"FLITZZIP-T2-R0\0" + tag + struct.pack("<II", index, k)).digest()
        for k in range((size + 31) // 32)
    )[:size]


def file_body(group, shard, ordinal):
    index = (group * 10 + shard) * 100 + ordinal
    kind = ordinal % 10
    if kind == 0:
        return b""
    if kind == 1:
        return bytes([index & 255])
    if kind == 2:
        return bytes([(group * 17 + shard * 11) & 255]) * 7
    if kind == 3:
        return (f"g{group:03d}/s{shard:02d}/f{ordinal:03d}|".encode("ascii") * 3)[:31]
    if kind == 4:
        return bytes([group % 16]) * 63
    if kind == 5:
        return bytes((j + group * 13 + shard * 7) & 255 for j in range(255))
    if kind == 6:
        return random_body(b"R", index, 512)
    if kind == 7:
        return bytes(((group * 10 + shard) % 16 + j * 7) & 255 for j in range(16)) * 64
    if kind == 8:
        result = bytearray(random_body(b"N", group * 10 + shard, 2048))
        result[(index * 17) % 2048] ^= 1 + index % 255
        return bytes(result)
    return (f"row={group:03d}:{shard:02d};class=9\n".encode("ascii") * 128)[:2048] + random_body(b"M", index, 2048)


def group_names():
    return tuple(f"g{g:03d}" for g in range(100))


def shard_names():
    return tuple(f"s{s:02d}" for s in range(10))


def file_names():
    return tuple(f"f{f:03d}.bin" for f in range(100))


class Wire:
    def __init__(self):
        self.digest = hashlib.sha256()
        self.mark_digest = hashlib.sha256()
        self.files = 0
        self.directories = 0
        self.bytes = 0
        self.wire_bytes = 0

    def row(self, body):
        self.digest.update(body)
        self.wire_bytes += len(body)

    def mark(self, path, value):
        self.mark_digest.update(
            (json.dumps([path, list(value)], separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
        )

    def directory(self, path):
        self.directories += 1
        self.row(f"D\t{path}\n".encode("ascii"))

    def file(self, path, size, digest):
        self.files += 1
        self.bytes += size
        self.row(f"F\t{path}\t{size}\t{digest}\n".encode("ascii"))

    def summary(self):
        need(
            (self.files, self.directories, self.bytes, self.wire_bytes, self.digest.hexdigest())
            == (FILES, DIRECTORIES, LOGICAL, WIRE_BYTES, WIRE_SHA),
            "TREE_WIRE",
        )
        return {
            "files": self.files,
            "directories": self.directories,
            "bytes": self.bytes,
            "wireBytes": self.wire_bytes,
            "wireSha256": self.digest.hexdigest(),
            "sameViewMarkSha256": self.mark_digest.hexdigest(),
        }


def expected_wire():
    wire = Wire()
    for group, group_name in enumerate(group_names()):
        wire.directory(group_name)
        for shard, shard_name in enumerate(shard_names()):
            relative = group_name + "/" + shard_name
            wire.directory(relative)
            for ordinal, leaf in enumerate(file_names()):
                body = file_body(group, shard, ordinal)
                need(len(body) == SIZES[ordinal % 10], "FORMULA_SIZE")
                wire.file(relative + "/" + leaf, len(body), sha(body))
    return wire.summary()


def verify_tree(root):
    wire = Wire()
    start = names_exact(root, group_names())
    wire.mark("", start)
    for group, group_name in enumerate(group_names()):
        path = root / group_name
        group_mark = names_exact(path, shard_names())
        wire.directory(group_name)
        wire.mark(group_name, group_mark)
        for shard, shard_name in enumerate(shard_names()):
            directory = path / shard_name
            relative = group_name + "/" + shard_name
            shard_mark = names_exact(directory, file_names())
            wire.directory(relative)
            wire.mark(relative, shard_mark)
            for ordinal, leaf in enumerate(file_names()):
                expected = file_body(group, shard, ordinal)
                need(len(expected) == SIZES[ordinal % 10], "FORMULA_SIZE")
                actual, observed, _ = read_file(directory / leaf, 4096, expected=expected)
                rel = relative + "/" + leaf
                wire.file(rel, actual["bytes"], actual["sha256"])
                wire.mark(rel, observed)
            certain(fields(directory.lstat()) == shard_mark, "DIRECTORY_CHANGED")
        certain(fields(path.lstat()) == group_mark, "DIRECTORY_CHANGED")
    certain(fields(root.lstat()) == start, "DIRECTORY_CHANGED")
    return wire.summary()


def charge(unit):
    need(type(unit) is int and 512 <= unit <= 2097152 and unit & (unit - 1) == 0, "ALLOCATION_UNIT")
    allocated = 10000 * sum(max(1, (size + unit - 1) // unit) * unit for size in SIZES)
    allocated += (DIRECTORIES + 4) * unit
    return 2 * allocated + ARCHIVE_CAP + 16777216


def hosted_profile(run_id, attempt, actions, repo, owner, actor, trigger, event, ref, workspace, temp):
    return (
        type(run_id) is str
        and re.fullmatch(r"[1-9][0-9]{0,19}", run_id) is not None
        and all(
            type(value) is str for value in (attempt, actions, repo, owner, actor, trigger, event, ref, workspace, temp)
        )
        and (attempt, actions, repo, owner, actor, trigger, event, ref, workspace, temp)
        == (
            "1",
            "true",
            "strmt7/FlitzZip",
            "strmt7",
            "strmt7",
            "strmt7",
            "push",
            "refs/heads/main",
            HOST_CHECKOUT,
            HOST_TEMP,
        )
    )


def hosted_stage():
    # Separate exact Windows hosted carrier; the existing private fixture modes remain unchanged.
    need(WINDOWS and Path(__file__).name == "flitzzip_lean_t2_workload_fixture.py", "HOST_STAGE_SCOPE")
    need(sys.flags.isolated == 1 and sys.dont_write_bytecode, "SOURCE_SCOPE")
    keys = (
        "GITHUB_RUN_ID",
        "GITHUB_RUN_ATTEMPT",
        "GITHUB_ACTIONS",
        "GITHUB_REPOSITORY",
        "GITHUB_REPOSITORY_OWNER",
        "GITHUB_ACTOR",
        "GITHUB_TRIGGERING_ACTOR",
        "GITHUB_EVENT_NAME",
        "GITHUB_REF",
        "GITHUB_WORKSPACE",
        "RUNNER_TEMP",
    )
    values = tuple(os.environ.get(key) for key in keys)
    need(hosted_profile(*values), "HOSTED_PROFILE")
    need(str(BASE) == HOST_CHECKOUT + "\\tools\\ci", "HOST_STAGE_SCOPE")
    expected = os.environ.get("FLITZZIP_T2_FIXTURE_SHA")
    need(type(expected) is str and re.fullmatch(r"[0-9a-f]{64}", expected) is not None, "HOST_STAGE_PIN")
    source = BASE / "flitzzip_lean_t2_workload_fixture.py"
    first, mark, body = read_file(source, RECEIPT_CAP, retain=True)
    need(first == {"bytes": len(body), "sha256": expected} and len(body) > 0, "HOST_STAGE_PIN")
    arena = Path(HOST_TEMP + "\\flitzzip-lean-t2-" + values[0] + "-1")
    budget = capacity()
    mkdir_new(arena)
    write_file(arena / STAGED_NAME, body, RECEIPT_CAP)
    names_exact(arena, (STAGED_NAME,))
    repeated, current_mark, _ = read_file(source, RECEIPT_CAP, expected=body)
    certain(current_mark == mark, "HOST_STAGE_REPEAT")
    need(repeated == first, "HOST_STAGE_REPEAT")
    need(
        COUNTS == {"directoriesCreated": 1, "writesClosed": 1, "readsClosed": 3, "scansClosed": 1},
        "HOST_STAGE_DENOMINATOR",
    )
    print(
        json.dumps(
            {"state": "ZIP_T2_HOSTED_STAGE_READY", "source": first, "budget": budget, "owner": COUNTS}, sort_keys=True
        )
    )


def scope():
    need(Path(__file__).name == STAGED_NAME and sys.flags.isolated == 1 and sys.dont_write_bytecode, "SOURCE_SCOPE")
    if WINDOWS:
        values = tuple(
            os.environ.get(key)
            for key in (
                "GITHUB_RUN_ID",
                "GITHUB_RUN_ATTEMPT",
                "GITHUB_ACTIONS",
                "GITHUB_REPOSITORY",
                "GITHUB_REPOSITORY_OWNER",
                "GITHUB_ACTOR",
                "GITHUB_TRIGGERING_ACTOR",
                "GITHUB_EVENT_NAME",
                "GITHUB_REF",
                "GITHUB_WORKSPACE",
                "RUNNER_TEMP",
            )
        )
        need(hosted_profile(*values), "HOSTED_PROFILE")
        need(str(BASE) == HOST_TEMP + "\\flitzzip-lean-t2-" + values[0] + "-1", "HOSTED_ROOT")
    else:
        need(str(BASE) == "/arena" and os.environ.get("FLITZZIP_T2_PROTECTED") == "1", "CLOUD_SCOPE")
    chain(BASE)


def capacity():
    chain(BASE)
    if WINDOWS:
        import ctypes
        from ctypes import wintypes

        need(BASE.anchor == "D:\\", "WINDOWS_VOLUME")
        system = ctypes.WinDLL("kernel32.dll", winmode=0x800, use_last_error=True)
        drive_type = system.GetDriveTypeW
        drive_type.argtypes = [wintypes.LPCWSTR]
        drive_type.restype = wintypes.UINT
        need(drive_type(BASE.anchor) == 3, "FIXED_VOLUME")
        function = system.GetDiskFreeSpaceW
        function.argtypes = [wintypes.LPCWSTR] + [ctypes.POINTER(wintypes.DWORD)] * 4
        function.restype = wintypes.BOOL
        sectors, sector_bytes, free_clusters, total_clusters = (wintypes.DWORD() for _ in range(4))
        need(
            function(
                BASE.anchor,
                ctypes.byref(sectors),
                ctypes.byref(sector_bytes),
                ctypes.byref(free_clusters),
                ctypes.byref(total_clusters),
            )
            != 0,
            "VOLUME_GEOMETRY",
        )
        unit = sectors.value * sector_bytes.value
        free = min(free_clusters.value * unit, shutil.disk_usage(BASE).free)
    else:
        space = os.statvfs(BASE)
        unit, free = space.f_frsize, space.f_bavail * space.f_frsize
    cost = charge(unit)
    need(type(free) is int and free >= cost + RESERVE, "PRIVATE_FREE_RESERVE")
    return {"allocationUnit": unit, "conservativeCharge": cost, "freeBefore": free, "requiredReserve": RESERVE}


def stage_identity(path):
    chain(path)
    mark = fields(path.lstat())
    return [mark[0], mark[1]] + ([mark[-1]] if WINDOWS else [])


def closed_json(body):
    def pairs(xs):
        result = {}
        for key, value in xs:
            need(key not in result, "JSON_DUPLICATE")
            result[key] = value
        return result

    return json.loads(body, object_pairs_hook=pairs)


def generate():
    names_exact(BASE, (STAGED_NAME,))
    budget = capacity()
    stage = BASE / CASE_NAME
    mkdir_new(stage)
    root = stage / "source"
    mkdir_new(root)
    for group, group_name in enumerate(group_names()):
        path = root / group_name
        mkdir_new(path)
        for shard, shard_name in enumerate(shard_names()):
            directory = path / shard_name
            mkdir_new(directory)
            for ordinal, leaf in enumerate(file_names()):
                body = file_body(group, shard, ordinal)
                need(len(body) == SIZES[ordinal % 10], "FORMULA_SIZE")
                write_file(directory / leaf, body, 4096)
    observed = verify_tree(root)
    names_exact(stage, ("source",))
    receipt = {
        "schema": "ZIP_T2_GENERATED_R0",
        "stage": CASE_NAME,
        "stageIdentity": stage_identity(stage),
        "source": observed,
        "budget": budget,
        "formulaWire": [WIRE_BYTES, WIRE_SHA],
    }
    raw = (json.dumps(receipt, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    write_file(stage / "receipt.json", raw, RECEIPT_CAP)
    names_exact(BASE, (CASE_NAME, STAGED_NAME))
    need(
        COUNTS == {"directoriesCreated": 1102, "writesClosed": 100001, "readsClosed": 200001, "scansClosed": 1104},
        "GENERATE_DENOMINATOR",
    )
    print(
        json.dumps(
            {
                "state": "ZIP_T2_GENERATED",
                "stage": CASE_NAME,
                "receiptSha256": sha(raw),
                "source": observed,
                "budget": budget,
                "owner": COUNTS,
            },
            sort_keys=True,
        )
    )


def verified_stage(receipt_sha, expected):
    need(type(receipt_sha) is str and re.fullmatch(r"[0-9a-f]{64}", receipt_sha) is not None, "RECEIPT_SHA")
    names_exact(BASE, (CASE_NAME, STAGED_NAME))
    stage = BASE / CASE_NAME
    names_exact(stage, expected)
    pin, _, body = read_file(stage / "receipt.json", RECEIPT_CAP, retain=True)
    need(pin["sha256"] == receipt_sha, "RECEIPT_SHA")
    receipt = closed_json(body)
    need(
        type(receipt) is dict
        and set(receipt) == {"schema", "stage", "stageIdentity", "source", "budget", "formulaWire"}
        and receipt["schema"] == "ZIP_T2_GENERATED_R0"
        and receipt["stage"] == CASE_NAME
        and receipt["stageIdentity"] == stage_identity(stage)
        and receipt["formulaWire"] == [WIRE_BYTES, WIRE_SHA],
        "STAGE_RECEIPT",
    )
    source = verify_tree(stage / "source")
    need(source == receipt["source"], "SOURCE_PRE_POST")
    return stage, source


def verify_mode(mode, receipt_sha, archive_sha=None):
    expected = {
        "verify-source": ("receipt.json", "source"),
        "check-archive": ("archive.flzip", "receipt.json", "source"),
        "verify-extract": ("archive.flzip", "extract", "receipt.json", "source"),
    }[mode]
    stage, source = verified_stage(receipt_sha, expected)
    result = {"state": mode, "stage": CASE_NAME, "source": source}
    if mode == "verify-source":
        result["budget"] = capacity()
        need(
            COUNTS == {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 100001, "scansClosed": 1103},
            "VERIFY_DENOMINATOR",
        )
    else:
        archive, _, _ = read_file(stage / "archive.flzip", ARCHIVE_CAP)
        need(archive["bytes"] > 0, "ARCHIVE_EMPTY")
        result["archive"] = archive
        if mode == "check-archive":
            result["budget"] = capacity()
            need(
                COUNTS == {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 100002, "scansClosed": 1103},
                "ARCHIVE_DENOMINATOR",
            )
        else:
            need(
                type(archive_sha) is str
                and re.fullmatch(r"[0-9a-f]{64}", archive_sha) is not None
                and archive["sha256"] == archive_sha,
                "ARCHIVE_PRE_POST",
            )
            wrapper = stage / "extract"
            mark = names_exact(wrapper, ("source",))
            result["extract"] = verify_tree(wrapper / "source")
            certain(fields(wrapper.lstat()) == mark, "EXTRACT_WRAPPER_CHANGED")
            need(verify_tree(stage / "source") == source, "SOURCE_FINAL")
            final, _, _ = read_file(stage / "archive.flzip", ARCHIVE_CAP)
            need(final == archive, "ARCHIVE_PRE_POST")
            names_exact(stage, expected)
            certain(names_exact(wrapper, ("source",)) == mark, "EXTRACT_WRAPPER_CHANGED")
            need(
                COUNTS == {"directoriesCreated": 0, "writesClosed": 0, "readsClosed": 300003, "scansClosed": 3308},
                "EXTRACT_DENOMINATOR",
            )
    result["owner"] = COUNTS
    print(json.dumps(result, sort_keys=True))


def pure_test():
    result = expected_wire()
    need(result["wireSha256"] == WIRE_SHA, "FORMULA_WIRE")
    for unit, expected in ((512, 367165440), (4096, 979238912), (65536, 13402898432), (2097152, 424211906560)):
        need(charge(unit) == expected, "CHARGE_CONTROL")
    for unit in (0, 511, 513, 2097153, True):
        try:
            charge(unit)
        except Hold:
            continue
        raise Hold("CHARGE_CONTROL")
    good = (
        "42",
        "1",
        "true",
        "strmt7/FlitzZip",
        "strmt7",
        "strmt7",
        "strmt7",
        "push",
        "refs/heads/main",
        HOST_CHECKOUT,
        HOST_TEMP,
    )
    need(hosted_profile(*good), "HOST_CONTROL")
    for index, value in (
        (0, "042"),
        (0, 42),
        (1, "2"),
        (2, "false"),
        (3, "other/FlitzZip"),
        (4, "other"),
        (5, "other"),
        (6, "other"),
        (7, "pull_request"),
        (8, "refs/heads/other"),
        (9, r"C:\a\FlitzZip\FlitzZip"),
        (10, r"D:\a\other"),
    ):
        changed = list(good)
        changed[index] = value
        need(not hosted_profile(*changed), "HOST_CONTROL")
    win = tuple(range(12))
    posix = tuple(range(9))
    need(write_close_mark(win, win, True) and write_close_mark(posix, posix, False), "WRITE_CLOSE_CONTROL")
    changed = list(win)
    changed[7] += 1
    need(write_close_mark(win, tuple(changed), True), "WRITE_CLOSE_CONTROL")
    for index in (1, 8, 9, 11):
        other = list(changed)
        other[index] += 1
        need(not write_close_mark(win, tuple(other), True), "WRITE_CLOSE_CONTROL")
    changed = list(posix)
    changed[7] += 1
    need(not write_close_mark(posix, tuple(changed), False), "WRITE_CLOSE_CONTROL")
    print(
        f"ZIP_T2_PURE PASS files={FILES} dirs={DIRECTORIES} bytes={LOGICAL} wireBytes={WIRE_BYTES} "
        "charge=9 host=13 writeClose=8 writes=NO archive=NO native=NO raw=NO"
    )


def main():
    args = sys.argv[1:]
    if args == ["profile-test"]:
        pure_test()
        return
    if args == ["hosted-stage"]:
        hosted_stage()
        return
    scope()
    if args == ["generate"]:
        generate()
        return
    need(
        len(args) in (2, 3)
        and args[0] in ("verify-source", "check-archive", "verify-extract")
        and len(args) == (3 if args[0] == "verify-extract" else 2),
        "ARGS",
    )
    verify_mode(args[0], args[1], args[2] if len(args) == 3 else None)


if __name__ == "__main__":
    try:
        main()
    except Hold as exc:
        if ACTIVE is not None:
            print("ZIP_T2 UNKNOWN RETAINED_OWNER", file=sys.stderr)
            raise SystemExit(79) from None
        print("ZIP_T2 HOLD " + str(exc), file=sys.stderr)
        raise SystemExit(78) from None
    except BaseException:
        print("ZIP_T2 UNKNOWN RETAINED_OR_UNQUALIFIED", file=sys.stderr)
        raise SystemExit(79) from None
