"""Original private real-file fixture generation and independent readback.

R1 is a fresh continuity reconstruction, not the lost R0d source.
No product invocation, user paths, overwrite, deletion, timing or release.
"""

from __future__ import annotations

import hashlib
import json
import os
import re
import shutil
import stat
import struct
import sys
import tempfile
from pathlib import Path

BASE = Path(__file__).absolute().parent
MANIFEST_PIN = (832079, "4e0058af1ac8abab07efa24dda9039830d535b5174cf3f00b9138f182bebb783")
RAW_MANIFEST_PIN = (856061, "4bb8e1dd098c7fed4af93c3f15d05cc3874b76bb79b9cb965fea4e2060def89b")
LABELS = (
    "empty_and_metadata",
    "tiny_256",
    "small_4096",
    "duplicates_and_near_257",
    "mixed_structured_96",
    "exact_current_first_party_source_17",
)
CASE_COUNTS = (
    (4, 3, 0),
    (256, 17, 8320),
    (4096, 65, 8390656),
    (257, 10, 1052672),
    (96, 18, 8388608),
    (17, 3, 248852),
)
FILE_CAP = 1048576
ARCHIVE_CAP = 134217728
OPEN = []
DIRECTORIES = []
WINDOWS = os.name == "nt"
FLAGS = getattr(os, "O_CLOEXEC", 0) | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOINHERIT", 0)
if os.name == "posix":
    FLAGS |= os.O_NOFOLLOW
elif not WINDOWS:
    raise SystemExit(78)

HOST_CHECKOUT = r"D:\a\FlitzZip\FlitzZip"
HOST_TEMP = r"D:\a\_temp"
HOST_FILE = "flitzzip_lean_real_workload_fixture.py"
HOST_MANIFEST = "flitzzip_lean_real_workload_manifest.json"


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


def fourpins(body):
    header = f"blob {len(body)}\0".encode("ascii")
    return [len(body), sha(body), hashlib.sha1(header + body, usedforsecurity=False).hexdigest(), sha(header + body)]


def strong_pin(body):
    framed = hashlib.sha256(f"blob {len(body)}\0".encode("ascii"))
    framed.update(body)
    return [len(body), sha(body), framed.hexdigest()]


def native_strong_projection(value):
    need(
        type(value) is list
        and len(value) == 4
        and type(value[0]) is int
        and 0 <= value[0] <= FILE_CAP
        and all(type(value[i]) is str and re.fullmatch(r"[0-9a-f]{64}", value[i]) is not None for i in (1, 3))
        and type(value[2]) is str
        and re.fullmatch(r"[0-9a-f]{40}", value[2]) is not None,
        "OWN_SOURCE_DONOR_PIN_SHAPE",
    )
    return [value[0], value[1], value[3]]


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


def relative(root, rel):
    need(type(rel) is str and re.fullmatch(r"[A-Za-z0-9._/-]+", rel) is not None, "RELATIVE")
    parts = rel.split("/")
    need(all(p and p not in (".", "..") for p in parts), "RELATIVE_PARTS")
    return root.joinpath(*parts)


def read_pin(path, cap, retain=False):
    chain(path.parent)
    initial = path.lstat()
    need(plain(initial, False) and 0 <= initial.st_size <= cap, "FILE_ADMISSION")
    need(str(path.resolve(strict=True)) == str(path), "CANONICAL_FILE")
    named = fields(initial)
    slot = {"path": path, "fd": None, "pending": None, "kept": bytearray() if retain else None}
    OPEN.append(slot)
    slot["fd"] = os.open(path, os.O_RDONLY | FLAGS)
    fd = slot["fd"]
    first = os.fstat(fd)
    held = fields(first)
    certain(plain(first, False) and cross_mark(named, held) and fields(path.lstat()) == named, "FILE_MARK")
    n = initial.st_size
    digest = hashlib.sha256()
    g2 = hashlib.sha256(f"blob {n}\0".encode("ascii"))
    remaining = n
    while remaining:
        req = min(65536, remaining)
        block = os.read(fd, req)
        slot["pending"] = block
        certain(type(block) is bytes and 0 < len(block) <= req, "FILE_READ")
        digest.update(block)
        g2.update(block)
        if retain:
            slot["kept"].extend(block)
        remaining -= len(block)
        slot["pending"] = None
    slot["pending"] = os.read(fd, 1)
    certain(
        slot["pending"] == b"" and fields(os.fstat(fd)) == held and fields(path.lstat()) == named, "FILE_EOF_REPEAT"
    )
    certain(os.close(fd) is None, "FILE_CLOSE")
    slot["fd"] = None
    slot["pending"] = None
    result = bytes(slot["kept"]) if retain else None
    slot["kept"] = None
    return [n, digest.hexdigest(), g2.hexdigest()], named, result


def new_dir(path):
    chain(path.parent)
    os.mkdir(path, 0o700)
    chain(path)


def write_new(path, body):
    chain(path.parent)
    need(type(body) is bytes and len(body) <= FILE_CAP, "WRITE_CAP")
    slot = {"path": path, "fd": None, "body": body, "offset": 0}
    OPEN.append(slot)
    slot["fd"] = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | FLAGS, 0o400)
    fd = slot["fd"]
    first = os.fstat(fd)
    named = path.lstat()
    certain(
        plain(first, False) and plain(named, False) and first.st_size == 0 and cross_mark(fields(named), fields(first)),
        "WRITE_CREATED",
    )
    while slot["offset"] < len(body):
        off = slot["offset"]
        size = os.write(fd, body[off : off + 65536])
        certain(type(size) is int and 0 < size <= min(len(body) - off, 65536), "WRITE_PROGRESS")
        slot["offset"] += size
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
    certain(os.close(fd) is None, "WRITE_CLOSE")
    slot["fd"] = None
    slot["body"] = None
    observed, _, _ = read_pin(path, FILE_CAP)
    certain(observed == strong_pin(body), "WRITE_READBACK")


def directory_names(path, cap):
    chain(path)
    before = fields(path.lstat())
    owner = {"path": path, "iterator": None, "pending": None, "names": []}
    DIRECTORIES.append(owner)
    owner["iterator"] = os.scandir(path)
    while True:
        try:
            entry = next(owner["iterator"])
        except StopIteration:
            break
        owner["pending"] = entry
        certain(type(entry.name) is str and len(owner["names"]) < cap, "DIRECTORY_ENTRY_CAP")
        owner["names"].append(entry.name)
        owner["pending"] = None
    certain(owner["iterator"].close() is None and fields(path.lstat()) == before, "DIRECTORY_REPEAT")
    owner["iterator"] = None
    names = owner["names"]
    owner["names"] = None
    return sorted(names)


def closed_json(body):
    def pairs(xs):
        result = {}
        for key, value in xs:
            need(key not in result, "JSON_DUPLICATE")
            result[key] = value
        return result

    return json.loads(body, object_pairs_hook=pairs)


def model_from_body(body):
    need((len(body), sha(body)) == MANIFEST_PIN, "MANIFEST_PIN")
    model = closed_json(body)
    need(
        model["schema"] == "ZIP_LEAN_SIX_R1_CONTINUITY_RECOVERY"
        and tuple(x["case"] for x in model["cases"]) == LABELS
        and (model["totalFiles"], model["totalDirectories"], model["totalLogicalBytes"]) == (4726, 116, 18089108),
        "CASE_ROSTER",
    )
    for i, case in enumerate(model["cases"]):
        counts = case["counts"]
        need((counts["files"], counts["directories"], counts["logicalBytes"]) == CASE_COUNTS[i], "CASE_COUNTS")
    return model


def manifest_case(label):
    need(label in LABELS, "CASE")
    _, _, body = read_pin(BASE / "manifest-prereg.json", FILE_CAP, True)
    return model_from_body(body)["cases"][LABELS.index(label)]


def stream(tag, index, n):
    seed = b"FlitzZip-original-workload-R0\0" + tag.encode("ascii") + b"\0" + struct.pack("<I", index)
    return b"".join(hashlib.sha256(seed + struct.pack("<I", i)).digest() for i in range((n + 31) // 32))[:n]


def repeat(motif, n):
    return (motif * ((n + len(motif) - 1) // len(motif)))[:n]


def small(tag, index, n):
    kind = index % 4
    if kind == 0:
        return b"\0" * n
    if kind == 1:
        return repeat(
            f'{{"row":{index},"label":"original-flitz-test","value":{(index * 17) % 65536}}}\n'.encode("ascii"), n
        )
    if kind == 2:
        return repeat(bytes(((index * 19 + j * 11) & 255) for j in range(17)), n)
    return stream(tag, index, n)


def mixed(index, n):
    variant = index % 6
    if variant == 4:
        return stream("mixed-binary", index, n)
    if variant == 5:
        rows = bytearray(n)
        for off in range(0, n, 4096):
            value = stream("mixed-burst", index * 32 + off // 4096, min(32, n - off))
            rows[off : off + len(value)] = value
        return bytes(rows)
    rows = bytearray()
    j = 0
    while len(rows) < n:
        value = (index * 17 + j * 31) % 65536
        tail = (index * 7 + j * j) & 0xFFFFFFFF
        if variant == 0:
            rows.extend(f"{index:04d} INFO original-flitz row={j:06d} value={value:04d}\n".encode("ascii"))
        elif variant == 1:
            rows.extend(f'{{"file":{index},"row":{j},"value":{value},"label":"flitz-original"}}\n'.encode("ascii"))
        elif variant == 2:
            rows.extend(f"{index},{j},{value},{tail}\n".encode("ascii"))
        else:
            rows.extend(struct.pack("<HHI", index, value, tail))
        j += 1
    return bytes(rows[:n])


def expected_body(case, row):
    label = case["case"]
    path, n = row["path"], row["bytes"]
    if label == LABELS[0]:
        body = b""
    elif label in LABELS[1:3]:
        tag = "tiny" if label == LABELS[1] else "small"
        match = re.fullmatch(rf"{tag}/d([0-9]{{2}})/f([0-9]{{4}})\.bin", path)
        need(match is not None, "SMALL_PATH")
        directory, index = map(int, match.groups())
        need(directory == index // (16 if tag == "tiny" else 64), "SMALL_GROUP")
        body = small(tag, index, index % 64 + 1 if tag == "tiny" else index + 1)
    elif label == LABELS[3]:
        match = re.fullmatch(r"dedup/g([0-9]{2})/f([0-9]{4})\.bin", path)
        need(match is not None, "DEDUP_PATH")
        group, index = map(int, match.groups())
        need(group == index // 32 and index < 257, "DEDUP_GROUP")
        data = bytearray(stream("duplicate-group", index % 8, 4096))
        if index >= 128:
            data[(index * 131) % 4096] ^= (index % 255) + 1
        body = bytes(data)
    elif label == LABELS[4]:
        match = re.fullmatch(r"mixed/d([0-9]{2})/f([0-9]{3})\.(log|jsonl|csv|records|bin|dat)", path)
        need(match is not None, "MIXED_PATH")
        group, index = map(int, match.groups()[:2])
        need(
            index < 96
            and group == index // 6
            and match.group(3) == ("log", "jsonl", "csv", "records", "bin", "dat")[index % 6],
            "MIXED_GROUP",
        )
        body = mixed(index, 87381 + (index < 32))
    else:
        expected = native_strong_projection(row["originFourPins"])
        pins, _, body = read_pin(relative(BASE / "real-donor", path), FILE_CAP, True)
        need(pins == expected, "OWN_SOURCE_DONOR")
    need(type(body) is bytes and len(body) == n and sha(body) == row["sha256"], "FIXTURE_BODY")
    return body


def hosted_profile(path, runid, attempt, actions, repo, event, ref, owner, actor, triggering):
    values = (path, runid, attempt, actions, repo, event, ref, owner, actor, triggering)
    return (
        all(type(v) is str for v in values)
        and re.fullmatch(r"[1-9][0-9]{0,19}", runid) is not None
        and path == HOST_TEMP + r"\flitzzip-lean-" + runid + "-1"
        and values[2:] == ("1", "true", "strmt7/FlitzZip", "push", "refs/heads/main", "strmt7", "strmt7", "strmt7")
    )


def hosted_root():
    runid = os.environ.get("GITHUB_RUN_ID")
    need(type(runid) is str, "HOST_RUN")
    path = HOST_TEMP + r"\flitzzip-lean-" + runid + "-1"
    values = tuple(
        os.environ.get(k)
        for k in (
            "GITHUB_RUN_ATTEMPT",
            "GITHUB_ACTIONS",
            "GITHUB_REPOSITORY",
            "GITHUB_EVENT_NAME",
            "GITHUB_REF",
            "GITHUB_REPOSITORY_OWNER",
            "GITHUB_ACTOR",
            "GITHUB_TRIGGERING_ACTOR",
        )
    )
    need(
        WINDOWS
        and hosted_profile(path, runid, *values)
        and os.environ.get("GITHUB_WORKSPACE") == HOST_CHECKOUT
        and os.environ.get("RUNNER_TEMP") == HOST_TEMP,
        "HOSTED_PROFILE",
    )
    return Path(path)


def hosted_profile_test():
    good = (
        HOST_TEMP + r"\flitzzip-lean-123-1",
        "123",
        "1",
        "true",
        "strmt7/FlitzZip",
        "push",
        "refs/heads/main",
        "strmt7",
        "strmt7",
        "strmt7",
    )
    need(hosted_profile(*good), "HOST_CONTROL")
    for ordinal, bad in (
        (0, r"C:\a\_temp\flitzzip-lean-123-1"),
        (0, r"D:\a\_temp\other\flitzzip-lean-123-1"),
        (0, r"D:\a\_temp\flitzzip-lean-123-2"),
        (0, r"d:\a\_temp\flitzzip-lean-123-1"),
        (0, HOST_TEMP + "\\" + "flitz\u00adzip-lean-123-1"),
        (1, "0123"),
        (1, 123),
        (2, "2"),
        (3, "false"),
        (4, "foreign/FlitzZip"),
        (5, "pull_request"),
        (6, "refs/heads/other"),
        (7, "foreign"),
        (8, "foreign"),
        (8, "strmt\u00ad7"),
        (9, "foreign"),
    ):
        changed = list(good)
        changed[ordinal] = bad
        need(not hosted_profile(*changed), "HOST_CONTROL")
    print("ZIP_LEAN_HOSTED_PROFILE_R1 cases=17 pass=1 refused=16 native=NO")


def hosted_input_check(arena, create):
    checkout = Path(HOST_CHECKOUT)
    expected_source = checkout / "tools" / "ci"
    want = expected_source if create else arena
    need(str(BASE) == str(want), "HOSTED_SOURCE_ROOT")
    chain(expected_source)
    chain(arena.parent)
    expected_sha = os.environ.get("FLITZZIP_LEAN_FIXTURE_SHA")
    need(type(expected_sha) is str and re.fullmatch(r"[0-9a-f]{64}", expected_sha) is not None, "HOST_FIXTURE_PIN")
    ownpins, _, own = read_pin(expected_source / HOST_FILE, FILE_CAP, True)
    need(ownpins[1] == expected_sha, "HOST_FIXTURE_PIN")
    raw_pin, _, raw = read_pin(expected_source / HOST_MANIFEST, FILE_CAP, True)
    need(tuple(raw_pin[:2]) == RAW_MANIFEST_PIN, "HOST_MANIFEST_CRLF")
    canonical = raw.replace(b"\r\n", b"\n")
    need(
        b"\r" not in canonical
        and canonical.replace(b"\n", b"\r\n") == raw
        and (len(canonical), sha(canonical)) == MANIFEST_PIN,
        "HOST_MANIFEST_INVERSE",
    )
    real = model_from_body(canonical)["cases"][-1]
    need(
        len(real["files"]) == 17
        and sum(r["bytes"] for r in real["files"]) == 248852
        and real["directories"] == ["clean_product", "clean_product_user_root", "clean_product_user_root_win32"],
        "HOST_DONOR_ROSTER",
    )
    if create:
        new_dir(arena)
        new_dir(arena / "real-donor")
        for directory in real["directories"]:
            new_dir(relative(arena / "real-donor", directory))
        write_new(arena / "manifest-prereg.json", canonical)
        write_new(arena / "workload_fixture.py", own)
    else:
        chain(arena)
        staged_pin, _, staged = read_pin(arena / "manifest-prereg.json", FILE_CAP, True)
        need(staged == canonical and staged_pin == strong_pin(canonical), "HOST_STAGED_MANIFEST")
        staged_pin, _, staged = read_pin(arena / "workload_fixture.py", FILE_CAP, True)
        need(staged == own and staged_pin == ownpins, "HOST_STAGED_FIXTURE")
    for row in real["files"]:
        expected = native_strong_projection(row["originFourPins"])
        observed, _, body = read_pin(relative(checkout, row["path"]), FILE_CAP, True)
        need(observed == expected and fourpins(body) == row["originFourPins"], "HOST_DONOR_PIN")
        target = relative(arena / "real-donor", row["path"])
        if create:
            write_new(target, body)
        else:
            staged_pin, _, stored = read_pin(target, FILE_CAP, True)
            need(staged_pin == observed and stored == body, "HOST_DONOR_REPEAT")
    base_roster = {"manifest-prereg.json", "real-donor", "workload_fixture.py"}
    if create:
        need(set(directory_names(arena, 4)) == base_roster, "HOST_STAGE_ROSTER")
    else:
        names = set(directory_names(arena, 10))
        cases = names - base_roster
        need(base_roster <= names and len(cases) == len(LABELS), "HOST_FINAL_ROSTER")
        for label in LABELS:
            matches = [n for n in cases if re.fullmatch(r"case-" + re.escape(label) + r"-[a-z0-9_]{8}", n)]
            need(len(matches) == 1, "HOST_FINAL_ROSTER")
    return {
        "state": "HOSTED_STAGE_READY" if create else "HOSTED_SOURCE_REPEAT",
        "files": 17,
        "bytes": 248852,
        "fixtureSha256": expected_sha,
        "manifestPin": list(MANIFEST_PIN),
    }


def capacity(case):
    chain(BASE)
    if not WINDOWS:
        space = os.statvfs(BASE)
        unit, free = space.f_frsize, space.f_bavail * space.f_frsize
    else:
        import ctypes
        from ctypes import wintypes

        need(BASE.anchor == "D:\\" and str(BASE) == str(hosted_root()), "WINDOWS_PRIVATE_VOLUME")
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
    need(
        type(unit) is int and 512 <= unit <= 2097152 and unit & (unit - 1) == 0 and type(free) is int and free >= 0,
        "ALLOCATION_UNIT",
    )
    allocated = sum(max(1, (r["bytes"] + unit - 1) // unit) * unit for r in case["files"])
    allocated += (len(case["directories"]) + 4) * unit
    charge = 2 * allocated + ARCHIVE_CAP + 16777216
    need(charge + 2147483648 <= free, "PRIVATE_FREE_RESERVE")
    return {"allocationUnit": unit, "conservativeCharge": charge, "freeBefore": free, "requiredReserve": 2147483648}


def verify_tree(root, case):
    chain(root)
    expected_files = {r["path"]: r for r in case["files"]}
    expected_dirs = set(case["directories"])
    expected = set(expected_files) | expected_dirs
    need(
        len(expected) == len(expected_files) + len(expected_dirs) <= 10000
        and len({p.casefold() for p in expected}) == len(expected),
        "EXPECTED_PATHS",
    )
    found, rows, marks = set(), [], []

    def walk(directory, prefix):
        chain(directory)
        before = fields(directory.lstat())
        for leaf in directory_names(directory, 10000):
            need(re.fullmatch(r"[A-Za-z0-9._-]+", leaf) is not None and leaf not in (".", ".."), "LEAF")
            path = directory / leaf
            rel = prefix + leaf
            need(rel in expected and rel not in found, "UNEXPECTED_PATH")
            found.add(rel)
            if rel in expected_dirs:
                need(plain(path.lstat(), True), "EXPECTED_DIRECTORY")
                rows.append((rel, f"D\t{rel}\n"))
                walk(path, rel + "/")
            else:
                r = expected_files[rel]
                pins, observed, _ = read_pin(path, FILE_CAP)
                need(pins[:2] == [r["bytes"], r["sha256"]], "EXPECTED_FILE")
                rows.append((rel, f"F\t{rel}\t{pins[0]}\t{pins[1]}\n"))
                marks.append((rel, observed))
        certain(fields(directory.lstat()) == before, "DIRECTORY_CHANGED")
        marks.append((prefix[:-1] if prefix else "", before))

    walk(root, "")
    need(found == expected, "MISSING_PATH")
    wire = "".join(v for _, v in sorted(rows)).encode("ascii")
    counts = case["counts"]
    need(len(wire) == counts["manifestWireBytes"] and sha(wire) == counts["manifestWireSha256"], "TREE_WIRE")
    mark_body = json.dumps(sorted(marks), separators=(",", ":"), ensure_ascii=True).encode("ascii")
    return {
        "files": counts["files"],
        "directories": counts["directories"],
        "bytes": counts["logicalBytes"],
        "wireBytes": len(wire),
        "wireSha256": sha(wire),
        "sameViewMarkSha256": sha(mark_body),
    }


def stage_identity(path):
    chain(path)
    mark = fields(path.lstat())
    return [mark[0], mark[1]] + ([mark[-1]] if WINDOWS else [])


def generate(case):
    budget = capacity(case)
    path = Path(tempfile.mkdtemp(prefix="case-" + case["case"] + "-", dir=BASE))
    chain(path)
    root = path / "source"
    new_dir(root)
    for rel in sorted(case["directories"], key=lambda p: (p.count("/"), p)):
        new_dir(relative(root, rel))
    for row in case["files"]:
        write_new(relative(root, row["path"]), expected_body(case, row))
    observed = verify_tree(root, case)
    need(directory_names(path, 4) == ["source"], "FRESH_STAGE")
    receipt = {
        "schema": "ZIP_WORKLOAD_GENERATED_R1",
        "case": case["case"],
        "stage": path.name,
        "stageIdentity": stage_identity(path),
        "manifestPin": list(MANIFEST_PIN),
        "source": observed,
        "budget": budget,
    }
    raw = (json.dumps(receipt, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    write_new(path / "receipt.json", raw)
    print(
        json.dumps(
            {
                "state": "FIXTURE_GENERATED",
                "stage": path.name,
                "receiptSha256": sha(raw),
                "source": observed,
                "budget": budget,
            },
            sort_keys=True,
        )
    )


def verified_stage(case, name, receipt_sha):
    need(
        re.fullmatch(r"case-" + re.escape(case["case"]) + r"-[a-z0-9_]{8}", name) is not None
        and re.fullmatch(r"[0-9a-f]{64}", receipt_sha) is not None,
        "STAGE_ARGUMENT",
    )
    path = BASE / name
    chain(path)
    pins, _, body = read_pin(path / "receipt.json", 65536, True)
    need(pins[1] == receipt_sha, "RECEIPT_SHA")
    receipt = closed_json(body)
    need(
        receipt["schema"] == "ZIP_WORKLOAD_GENERATED_R1"
        and receipt["case"] == case["case"]
        and receipt["stage"] == name
        and receipt["stageIdentity"] == stage_identity(path)
        and receipt["manifestPin"] == list(MANIFEST_PIN),
        "STAGE_RECEIPT",
    )
    source = verify_tree(path / "source", case)
    need(source == receipt["source"], "SOURCE_PRE_POST")
    entries = set(directory_names(path, 4))
    need(
        {"source", "receipt.json"} <= entries <= {"source", "receipt.json", "archive.flzip", "extract"}, "STAGE_ROSTER"
    )
    return path, source, sorted(entries)


def main():
    if sys.argv[1:] == ["host-profile-test"]:
        hosted_profile_test()
        return
    if sys.argv[1:] == ["hosted-stage"]:
        print(json.dumps(hosted_input_check(hosted_root(), True), sort_keys=True))
        return
    need(len(sys.argv) >= 3, "ARGS")
    mode, label = sys.argv[1:3]
    case = manifest_case(label)
    if mode == "generate":
        need(len(sys.argv) == 3, "ARGS")
        generate(case)
        return
    need(
        mode in ("verify-source", "check-archive", "verify-extract")
        and len(sys.argv) == (6 if mode == "verify-extract" else 5),
        "ARGS",
    )
    path, source, entries = verified_stage(case, sys.argv[3], sys.argv[4])
    result = {"state": mode, "stage": path.name, "source": source, "stageEntries": entries}
    expected = {
        "verify-source": ["receipt.json", "source"],
        "check-archive": ["archive.flzip", "receipt.json", "source"],
        "verify-extract": ["archive.flzip", "extract", "receipt.json", "source"],
    }
    need(entries == expected[mode], "MODE_ROSTER")
    if mode != "verify-source":
        pins, _, _ = read_pin(path / "archive.flzip", ARCHIVE_CAP)
        need(pins[0] > 0, "ARCHIVE_EMPTY")
        result["archivePinSchema"] = "ZIP_LEAN_PRIVATE_ARCHIVE_STRONG_R2"
        result["archive"] = pins
    if mode == "verify-extract":
        need(re.fullmatch(r"[0-9a-f]{64}", sys.argv[5]) is not None and pins[1] == sys.argv[5], "ARCHIVE_PRE_POST")
        extracted = path / "extract"
        chain(extracted)
        wrapper_mark = fields(extracted.lstat())
        need(directory_names(extracted, 2) == ["source"], "EXTRACT_WRAPPER")
        result["extract"] = verify_tree(extracted / "source", case)
        certain(fields(extracted.lstat()) == wrapper_mark, "EXTRACT_WRAPPER_CHANGED")
        need(verify_tree(path / "source", case) == source, "SOURCE_FINAL")
        final_archive, _, _ = read_pin(path / "archive.flzip", ARCHIVE_CAP)
        need(final_archive == pins and directory_names(path, 4) == entries, "ARCHIVE_STAGE_FINAL")
        need(directory_names(extracted, 2) == ["source"], "EXTRACT_WRAPPER_FINAL")
        certain(fields(extracted.lstat()) == wrapper_mark, "EXTRACT_WRAPPER_CHANGED")
        if WINDOWS and label == LABELS[-1]:
            result["hostSourceRepeat"] = hosted_input_check(hosted_root(), False)
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    try:
        main()
    except Hold as exc:
        # A known source refusal only if every acquisition already retired.
        if any(s["fd"] is not None for s in OPEN) or any(s["iterator"] is not None for s in DIRECTORIES):
            print("ZIP_WORKLOAD UNKNOWN RETAINED_OWNER", file=sys.stderr)
            raise SystemExit(79) from None
        print("ZIP_WORKLOAD HOLD " + str(exc), file=sys.stderr)
        raise SystemExit(78) from None
    except BaseException as exc:
        print("ZIP_WORKLOAD UNKNOWN " + type(exc).__name__, file=sys.stderr)
        raise SystemExit(79) from None
