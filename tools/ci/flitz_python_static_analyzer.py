"""Hosted static-only Python denominator, coverage.py 7.18.1, CPython 3.14.4. No product execution, tracing or profiles.
Staged owned read-only permissions and audit guard are not a kernel sandbox.
"""

import hashlib
import importlib
import json
import os
import re
import stat
import sys
import types
from pathlib import Path

ROOT = WHEEL = OUT = None  # fixed private owner stage populated in main
WHEEL_PIN = (222806, "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610")
HASH = re.compile(r"[0-9a-f]{64}\Z")
OID = re.compile(r"[0-9a-f]{40}\Z")
CAP = 64 * 1024 * 1024
MAX_ROLES = 4096


def need(ok):
    if not ok:
        raise ValueError("local-combine-hold")


def wire(data):
    return (json.dumps(data, sort_keys=True, ensure_ascii=True, separators=(",", ":"), allow_nan=False) + "\n").encode(
        "ascii"
    )


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def mark(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_uid, s.st_gid, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def path_ok(path):
    if type(path) is not str or not path.isascii() or not 0 < len(path) <= 1024:
        return False
    parts = path.split("/")
    return len(parts) <= 16 and all(
        0 < len(p) <= 255
        and p not in (".", "..")
        and p.lower() != ".git"
        and p[-1] not in (" ", ".")
        and all(32 <= ord(ch) <= 126 and ch not in "\\:" for ch in p)
        for p in parts
    )


def mark_shape(value):
    return type(value) is tuple and len(value) == 9 and all(type(v) is int and v >= 0 for v in value)


def ancestor_paths(path):
    need(type(path) is type(Path("/")) and path.is_absolute() and ".." not in path.parts and path != Path("/"))
    return tuple(reversed(path.parents))


def ancestor_shape(path, original):
    paths = ancestor_paths(path)
    need(
        type(original) is tuple
        and len(original) == len(paths)
        and all(
            type(row) is tuple
            and len(row) == 2
            and row[0] == p
            and mark_shape(row[1])
            and stat.S_ISDIR(row[1][2])
            for p, row in zip(paths, original, strict=True)
        )
    )


def ancestors(path, original=None):
    paths = ancestor_paths(path)
    if original is not None:
        ancestor_shape(path, original)
    rows = []
    for i, p in enumerate(paths):
        s = p.lstat()
        m = mark(s)
        need(stat.S_ISDIR(s.st_mode) and not stat.S_ISLNK(s.st_mode))
        need(original is None or m == original[i][1])
        rows.append((p, m))
    return tuple(rows)


def directory(path, readonly, *, original=None, original_ancestors=None):
    need(original is None or mark_shape(original) and stat.S_ISDIR(original[2]))
    before = ancestors(path, original_ancestors)
    s = path.lstat()
    m = mark(s)
    need(original is None or m == original)
    need(stat.S_ISDIR(s.st_mode) and not stat.S_ISLNK(s.st_mode))
    need(s.st_uid == os.geteuid() and stat.S_IMODE(s.st_mode) == (0o500 if readonly else 0o700))
    need(path.resolve(strict=True) == path)
    need(ancestors(path, before) == before and mark(path.lstat()) == m)
    return m


def joined_file_name(path, original, original_ancestors):
    need(mark_shape(original) and stat.S_ISREG(original[2]))
    need(ancestors(path, original_ancestors) == original_ancestors)
    need(mark(path.lstat()) == original)


def held(path, extent, expected, *, keep=False, limit=CAP, readonly=True, original=None, original_ancestors=None):
    need(
        type(extent) is int
        and 0 <= extent <= limit
        and (expected is None or type(expected) is str and HASH.fullmatch(expected))
        and (original is None or mark_shape(original) and stat.S_ISREG(original[2]))
    )
    before = ancestors(path, original_ancestors)
    s = path.lstat()
    m = mark(s)
    need(original is None or m == original)
    need(
        stat.S_ISREG(s.st_mode)
        and s.st_nlink == 1
        and s.st_size == extent
        and s.st_uid == os.geteuid()
        and stat.S_IMODE(s.st_mode) == 0o400
    )
    need(path.resolve(strict=True) == path)
    joined_file_name(path, m, before)
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:

        def join():
            joined_file_name(path, m, before)
            need(mark(os.fstat(fd)) == m)

        def read():
            join()
            h = hashlib.sha256()
            chunks = []
            remaining = extent
            while remaining:
                part = os.read(fd, min(remaining, 65536))
                need(bool(part))
                h.update(part)
                remaining -= len(part)
                if keep:
                    chunks.append(part)
            need(not os.read(fd, 1))
            join()
            return h.hexdigest(), b"".join(chunks) if keep else None

        h, raw = read()
        os.lseek(fd, 0, os.SEEK_SET)
        need(read() == (h, raw) and (expected is None or h == expected))
        join()
    finally:
        os.close(fd)
    joined_file_name(path, m, before)
    return h, raw, m


def parse(raw):
    def pairs(items):
        d = {}
        for k, v in items:
            need(k not in d)
            d[k] = v
        return d

    def refuse(_):
        raise ValueError("local-combine-number")

    d = json.loads(raw, object_pairs_hook=pairs, parse_float=refuse, parse_constant=refuse)
    need(wire(d) == raw)
    return d


def line_set(rows, maximum):
    need(type(rows) is list and all(type(x) is int and 0 < x <= maximum for x in rows) and len(rows) == len(set(rows)))
    return set(rows)


def arc_set(rows, maximum):
    need(
        type(rows) in (list, set)
        and all(
            type(a) is tuple and len(a) == 2 and all(type(n) is int and n != 0 and -maximum <= n <= maximum for n in a)
            for a in rows
        )
        and len(rows) == len(set(rows))
    )
    return set(rows)


def reporter_identity(reporter, path):
    # Version-specific private API: exact pinned 7.18.1 PythonFileReporter,
    # not a plugin or an arbitrary reporter. Public analysis2/branch_stats
    # are independently reconciled against this same primary mapping.
    mod = sys.modules.get("coverage.python")
    need(
        type(mod) is types.ModuleType
        and mod.__dict__.get("__file__") == str(WHEEL) + "/coverage/python.py"
        and type(reporter) is mod.__dict__["PythonFileReporter"]
        and reporter.filename == path
    )


def branch_pairs(mapping, maximum):
    need(isinstance(mapping, dict))
    pairs = []
    for a, ends in mapping.items():
        need(type(a) is int and 0 < a <= maximum and type(ends) is list)
        for b in ends:
            pairs.append((a, b))
    return arc_set(pairs, maximum)


def reporter_projection(cov, path, count, traced, raw_arcs, executable, absent):
    reporter = cov._get_file_reporter(path)
    reporter_identity(reporter, path)
    # coverage/results.py:analysis_from_file_reporter (7.18.1) translates
    # physical trace lines using PythonParser.first_lines before intersecting
    # its executable statement set. Preserve both, rather than assuming
    # that a multi-line statement necessarily traced its first physical row.
    need(traced == {n for a in raw_arcs for n in a if n > 0})
    translated = line_set(sorted(reporter.translate_lines(traced)), count)
    need(executable - absent == translated & executable)
    analysis = cov._analyze(path, reporter)
    need(
        analysis.filename == path
        and analysis.has_arcs is True
        and analysis.statements == executable
        and analysis.excluded == set()
        and analysis.executed == translated & executable
        and analysis.missing == absent
    )
    possibilities = arc_set(reporter.arcs(), count)
    need(analysis.arc_possibilities_set == possibilities and analysis.exit_counts == reporter.exit_counts())
    raw_translated = arc_set(reporter.translate_arcs(raw_arcs), count)
    dests = {}
    for a, b in possibilities:
        dests.setdefault(a, set()).add(b)
    single = {a: next(iter(v)) for a, v in dests.items() if len(v) == 1}
    repaired = {(a, b) if a != b else (a, single[a]) for a, b in raw_translated if a != b or a in single}
    # Exact supplier's second translation after repairing same-line arcs.
    normalized = arc_set(reporter.translate_arcs(repaired), count)
    need(analysis.arcs_executed_set == normalized)
    no_branch = line_set(sorted(reporter.no_branch_lines()), count)
    need(analysis.no_branch == no_branch)
    branch = cov.branch_stats(path)
    need(type(branch) is dict and branch == analysis.branch_stats())
    ran = branch_pairs(analysis.executed_branch_arcs(), count)
    missing = branch_pairs(analysis.missing_branch_arcs(), count)
    possible = {a for a in possibilities if a[0] in branch}
    need(ran <= normalized and ran | missing <= possible and not ran & missing)
    exempt = possible - ran - missing
    need(all(a in no_branch for a, _ in exempt))
    rows = []
    for line, pair in sorted(branch.items()):
        need(
            type(line) is int
            and line in executable
            and type(pair) is tuple
            and len(pair) == 2
            and all(type(n) is int for n in pair)
            and pair[0] > 0
            and 0 <= pair[1] <= pair[0]
        )
        n_ran = sum(a == line for a, _ in ran)
        n_missing = sum(a == line for a, _ in missing)
        n_exempt = sum(a == line for a, _ in exempt)
        need(
            pair[0] == n_ran + n_missing + n_exempt
            and pair[1] == n_ran + n_exempt
            and (not n_ran or line not in absent)
        )
        rows.append([line, pair[0], pair[1]])
    return {
        "statement_trace": sorted(translated),
        "raw_arcs": [list(a) for a in sorted(raw_arcs)],
        "normalized_arcs": [list(a) for a in sorted(normalized)],
        "branch_stats": rows,
        "branch_executed_arcs": [list(a) for a in sorted(ran)],
        "branch_missing_arcs": [list(a) for a in sorted(missing)],
        "branch_exempt_arcs": [list(a) for a in sorted(exempt)],
        "branch_reporter_no_branch": sorted(no_branch),
    }


def analyse(cov, inventory, source_snapshot):
    source_snapshot_shape(inventory, source_snapshot)
    data = cov.get_data()
    need(data.has_arcs() is True)
    allowed = {str(ROOT / p) for p in inventory}
    measured = data.measured_files()
    need(type(measured) is set and measured <= allowed)
    results = []
    for path, row in inventory.items():
        p = ROOT / path
        h, raw, before = source_held(path, row, source_snapshot)
        normal = raw.replace(b"\r\n", b"\n")
        need(
            b"\r" not in normal
            and normal.count(b"\n") + int(bool(normal) and not normal.endswith(b"\n")) == row["physical_lines"]
        )
        source_name(path, source_snapshot)
        reported, statements, excluded, missing, _ = cov.analysis2(str(p))
        source_name(path, source_snapshot)
        need(reported == str(p) and excluded == [])
        count = row["physical_lines"]
        executable = line_set(statements, count)
        absent = line_set(missing, count)
        traced = line_set(data.lines(str(p)) if str(p) in measured else [], count)
        need(absent <= executable)
        raw_arcs = arc_set(data.arcs(str(p)) if str(p) in measured else [], count)
        source_name(path, source_snapshot)
        evidence = reporter_projection(cov, str(p), count, traced, raw_arcs, executable, absent)
        source_name(path, source_snapshot)
        need(source_held(path, row, source_snapshot) == (h, raw, before))
        results.append(
            {
                "path": path,
                "class": row["class"],
                "sha256": h,
                "statements": sorted(executable),
                "hit": sorted(executable - absent),
                "missing": sorted(absent),
                "trace": sorted(traced),
                **evidence,
                "explicit_zero_hit": not (executable - absent),
                "trace_measured": str(p) in measured,
                "excluded": [],
            }
        )
    return results


def write_observation(path, raw):
    need(type(raw) is bytes and 0 < len(raw) <= 16 * 1024 * 1024)
    parent_before = directory(path.parent, False)
    fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_RDWR | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    try:
        s0 = os.fstat(fd)
        m0 = mark(s0)
        need(
            stat.S_ISREG(s0.st_mode)
            and s0.st_nlink == 1
            and s0.st_uid == os.getuid()
            and s0.st_size == 0
            and stat.S_IMODE(s0.st_mode) == 0o400
            and mark(path.lstat()) == m0
            and directory(path.parent, False)[:6] == parent_before[:6]
        )
        view = memoryview(raw)
        while view:
            written = os.write(fd, view)
            need(written > 0)
            view = view[written:]
        os.fsync(fd)
        os.fchmod(fd, 0o400)
        s = os.fstat(fd)
        m = mark(s)
        need(
            stat.S_ISREG(s.st_mode)
            and s.st_nlink == 1
            and s.st_uid == os.getuid()
            and s.st_size == len(raw)
            and mark(path.lstat()) == m
            and directory(path.parent, False)[:6] == parent_before[:6]
        )

        def one():
            b = bytearray()
            while len(b) < len(raw):
                part = os.pread(fd, min(65536, len(raw) - len(b)), len(b))
                need(bool(part))
                b.extend(part)
            need(not os.pread(fd, 1, len(raw)) and mark(os.fstat(fd)) == m == mark(path.lstat()))
            return bytes(b)

        need(one() == raw and one() == raw)
    finally:
        os.close(fd)
    need(mark(path.lstat()) == m and directory(path.parent, False)[:6] == parent_before[:6])


REPOS = {"FlitzZip", "FlitzFS", "FlitzRAM", "FlitzSound"}
SCHEMA = "flitz-hosted-python-static-denominator-authority-v1"
REPORT = "flitz-hosted-python-static-denominator-observed-v1"
AUTH = NATIVE = OUTPUT = None
MAX_NATIVE = 16 * 1024 * 1024
MAX_NATIVE_ROWS = 32768
MEM_URI = re.compile(
    r"file:coverage-[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}\?mode=memory&cache=shared\Z"
)


def blob_pin(raw):
    blob = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return [len(raw), digest(raw), hashlib.sha1(blob).hexdigest(), hashlib.sha256(blob).hexdigest()]


def pin_ok(value):
    return (
        type(value) is list
        and len(value) == 4
        and type(value[0]) is int
        and 0 <= value[0] <= CAP
        and all(type(value[i]) is str and pat.fullmatch(value[i]) for i, pat in ((1, HASH), (2, OID), (3, HASH)))
    )


def native_rows(raw, expected_tree):
    need(
        type(raw) is bytes
        and 0 < len(raw) <= MAX_NATIVE
        and raw.endswith(b"\0")
        and 1 <= raw.count(b"\0") <= MAX_NATIVE_ROWS
        and type(expected_tree) is str
        and OID.fullmatch(expected_tree)
    )
    rows = {}
    groups = {}
    for entry in raw[:-1].split(b"\0"):
        head, sep, path = entry.partition(b"\t")
        need(sep and path and b"\t" not in path and b"\0" not in path and b"\n" not in path and b"\r" not in path)
        path.decode("utf-8", "strict")
        parts = path.split(b"/")
        need(all(p and p not in (b".", b"..") for p in parts) and len(parts) <= 64 and len(path) <= 4096)
        fields = head.split(b" ")
        need(len(fields) == 3)
        mode, kind, oid = fields
        need(
            (mode, kind)
            in (
                (b"100644", b"blob"),
                (b"100755", b"blob"),
                (b"120000", b"blob"),
                (b"040000", b"tree"),
                (b"160000", b"commit"),
            )
            and re.fullmatch(rb"[0-9a-f]{40}", oid)
            and path not in rows
        )
        rows[path] = (mode, kind, oid)
        parent, _, name = path.rpartition(b"/")
        groups.setdefault(parent, []).append((name, mode, kind, oid, path))
    hashes = {}
    for parent in sorted(groups, key=lambda x: (-x.count(b"/"), -len(x), x)):
        if parent:
            need(parent in rows and rows[parent][1] == b"tree")
        members = []
        for name, mode, kind, oid, path in sorted(
            groups[parent], key=lambda x: x[0] + (b"/" if x[2] == b"tree" else b"")
        ):
            if kind == b"tree":
                need(path in hashes and hashes[path] == oid)
            members.append(mode.lstrip(b"0") + b" " + name + b"\0" + bytes.fromhex(oid.decode("ascii")))
        body = b"".join(members)
        hashes[parent] = (
            hashlib.sha1(b"tree " + str(len(body)).encode("ascii") + b"\0" + body).hexdigest().encode("ascii")
        )
    need(hashes.get(b"") == expected_tree.encode("ascii"))
    return rows


def role_prefixes(paths):
    prefixes = {}
    for path in paths:
        parts = path.split("/")
        for i in range(1, len(parts) + 1):
            logical = "/".join(parts[:i])
            folded = logical.casefold()
            need(folded not in prefixes or prefixes[folded] == logical)
            prefixes[folded] = logical


def verify_contract(doc, native):
    need(
        type(doc) is dict
        and set(doc)
        == {
            "schema",
            "repo",
            "head",
            "tree",
            "scope",
            "native_pin4",
            "roles",
            "metadata_only",
            "tool",
            "authority_kind",
        }
        and doc["schema"] == SCHEMA
        and type(doc["repo"]) is str
        and doc["repo"] in REPOS
        and type(doc["head"]) is str
        and OID.fullmatch(doc["head"])
        and type(doc["tree"]) is str
        and OID.fullmatch(doc["tree"])
        and doc["scope"] in ("CURRENT_TRACKED_PYTHON", "INVENTED_NEUTRAL")
        and doc["authority_kind"]
        == (
            "EXACT_REVIEWED_CURRENT_ROLE_MANIFEST"
            if doc["scope"] == "CURRENT_TRACKED_PYTHON"
            else "INVENTED_NEUTRAL_ONLY"
        )
        and pin_ok(doc["native_pin4"])
        and blob_pin(native) == doc["native_pin4"]
        and doc["tool"]
        == {
            "name": "coverage.py",
            "version": "7.18.1",
            "wheel_bytes": WHEEL_PIN[0],
            "wheel_sha256": WHEEL_PIN[1],
            "python": "CPython 3.14.4",
            "branch_semantics": "COVERAGE_7_18_1_REPORTER_TRANSLATED_ARCS",
        }
    )
    rows = native_rows(native, doc["tree"])
    all_python = {p.decode("utf-8") for p, (m, k, oid) in rows.items() if k != b"tree" and p.endswith(b".py")}
    need(
        type(doc["roles"]) is list
        and 0 < len(doc["roles"]) <= MAX_ROLES
        and type(doc["metadata_only"]) is list
        and len(doc["metadata_only"]) <= MAX_ROLES
    )
    inventory = {}
    used = set()
    for row in doc["roles"]:
        need(
            type(row) is dict
            and set(row) == {"path", "class", "pin4", "physical_lines"}
            and path_ok(row["path"])
            and row["path"].endswith(".py")
            and row["class"] in ("maintained", "test")
            and type(row["class"]) is str
            and pin_ok(row["pin4"])
            and type(row["physical_lines"]) is int
            and 0 <= row["physical_lines"] <= row["pin4"][0]
            and 0 <= row["pin4"][0] <= 16 * 1024 * 1024
        )
        path = row["path"]
        need(
            path.casefold() not in used
            and path not in inventory
            and path in all_python
            and rows[path.encode("utf-8")]
            in (
                (b"100644", b"blob", row["pin4"][2].encode("ascii")),
                (b"100755", b"blob", row["pin4"][2].encode("ascii")),
            )
        )
        used.add(path.casefold())
        inventory[path] = dict(row, bytes=row["pin4"][0], sha256=row["pin4"][1])
    excluded = set()
    for row in doc["metadata_only"]:
        need(
            type(row) is dict
            and set(row) == {"path", "mode", "native_git1", "reason"}
            and path_ok(row["path"])
            and row["path"].endswith(".py")
            and type(row["mode"]) is str
            and row["mode"] in ("100644", "100755")
            and type(row["native_git1"]) is str
            and OID.fullmatch(row["native_git1"])
            and row["reason"] == "TRACKED_NONMAINTAINED_HANDOFF_EXACT_AUTHORITY"
            and doc["repo"] == "FlitzSound"
            and doc["scope"] == "CURRENT_TRACKED_PYTHON"
            and row["path"] == "handoff/scratch/wave210/track5/g3_arith.py"
            and rows.get(row["path"].encode("ascii"))
            == (row["mode"].encode("ascii"), b"blob", row["native_git1"].encode("ascii"))
            and row["path"].casefold() not in used
        )
        used.add(row["path"].casefold())
        excluded.add(row["path"])
    need(
        set(inventory) | excluded == all_python
        and not (set(inventory) & excluded)
        and list(inventory) == sorted(inventory)
        and list(excluded) == sorted(excluded)
        and sum(v["bytes"] for v in inventory.values()) <= CAP
    )
    role_prefixes([*inventory, *excluded])
    return inventory


def source_directories(inventory):
    need(type(inventory) is dict and 0 < len(inventory) <= MAX_ROLES)
    expected = {ROOT}
    for path in inventory:
        need(path_ok(path))
        q = ROOT / path
        expected.update(x for x in q.parents if x.is_relative_to(ROOT))
        need(len(expected) + len(inventory) <= MAX_NATIVE_ROWS)
    need(not any(ROOT / path in expected for path in inventory))
    return expected


def source_snapshot_shape(inventory, original):
    expected_dirs = source_directories(inventory)
    need(
        type(original) is tuple
        and len(original) == 4
        and mark_shape(original[0])
        and type(original[1]) is types.MappingProxyType
        and type(original[2]) is types.MappingProxyType
        and set(original[1]) == set(inventory)
        and set(original[2]) == expected_dirs
        and original[0] == original[2][ROOT]
        and all(mark_shape(m) and stat.S_ISREG(m[2]) for m in original[1].values())
        and all(mark_shape(m) and stat.S_ISDIR(m[2]) for m in original[2].values())
    )
    ancestor_shape(ROOT, original[3])


def source_ancestors(path, dirs, outer):
    # Derive the exact nested chain from original per-directory marks, never
    # from a later successful resolve. These joins are not atomic dirfd custody.
    need(path.is_relative_to(ROOT) and path != ROOT)
    inside = tuple((p, dirs[p]) for p in reversed(path.parents) if p.is_relative_to(ROOT))
    chain = outer + inside
    ancestor_shape(path, chain)
    return chain


def source_name(path, original):
    need(path_ok(path) and path in original[1])
    p = ROOT / path
    joined_file_name(p, original[1][path], source_ancestors(p, original[2], original[3]))


def source_held(path, row, original):
    source_name(path, original)
    p = ROOT / path
    return held(
        p,
        row["bytes"],
        row["sha256"],
        keep=True,
        limit=16 * 1024 * 1024,
        original=original[1][path],
        original_ancestors=source_ancestors(p, original[2], original[3]),
    )


def source_check(inventory, original=None):
    expected_dirs = source_directories(inventory)
    if original is not None:
        source_snapshot_shape(inventory, original)
    outer = ancestors(ROOT, None if original is None else original[3])
    rootmark = directory(
        ROOT, True, original=None if original is None else original[0], original_ancestors=outer
    )
    found_files = {}
    found_dirs = {ROOT: rootmark}
    todo = [ROOT]
    while todo:
        current = todo.pop()
        chain = outer if current == ROOT else source_ancestors(current, found_dirs, outer)
        directory(current, True, original=found_dirs[current], original_ancestors=chain)
        with os.scandir(current) as children:
            for entry in children:
                need(len(found_files) + len(found_dirs) < MAX_NATIVE_ROWS)
                q = current / entry.name
                need(q.parent == current and (q in expected_dirs or q.relative_to(ROOT).as_posix() in inventory))
                child_chain = source_ancestors(q, found_dirs, outer)
                if q in expected_dirs:
                    need(q not in found_dirs)
                    found_dirs[q] = directory(
                        q,
                        True,
                        original=None if original is None else original[2][q],
                        original_ancestors=child_chain,
                    )
                    todo.append(q)
                else:
                    role = q.relative_to(ROOT).as_posix()
                    need(role in inventory and role not in found_files)
                    need(ancestors(q, child_chain) == child_chain)
                    m = mark(q.lstat())
                    need(original is None or m == original[1][role])
                    need(
                        stat.S_ISREG(m[2])
                        and stat.S_IMODE(m[2]) == 0o400
                        and m[3] == 1
                        and m[4] == os.geteuid()
                        and m[6] == inventory[role]["bytes"]
                    )
                    found_files[role] = m
        directory(current, True, original=found_dirs[current], original_ancestors=chain)
    need(set(found_files) == set(inventory) and set(found_dirs) == expected_dirs)
    snapshot = (rootmark, types.MappingProxyType(found_files), types.MappingProxyType(found_dirs), outer)
    source_snapshot_shape(inventory, snapshot)
    for path, row in inventory.items():
        h, raw, stamp = source_held(path, row, snapshot)
        need(blob_pin(raw) == row["pin4"] and h == row["sha256"] and stamp == found_files[path])
        normal = raw.replace(b"\r\n", b"\n")
        need(
            b"\r" not in normal
            and normal.count(b"\n") + int(bool(normal) and not normal.endswith(b"\n")) == row["physical_lines"]
        )
    for q in sorted(found_dirs, key=lambda p: (len(p.parts), str(p))):
        chain = outer if q == ROOT else source_ancestors(q, found_dirs, outer)
        directory(q, True, original=found_dirs[q], original_ancestors=chain)
    need(original is None or snapshot == original)
    return snapshot


def baseline_record(doc, inventory, results):
    need(type(results) is list and len(results) == len(inventory))
    files = []
    for (path, role), row in zip(inventory.items(), results, strict=True):
        need(
            row["path"] == path
            and row["class"] == role["class"]
            and row["sha256"] == role["sha256"]
            and row["trace_measured"] is False
            and row["explicit_zero_hit"] is True
            and row["statements"] == row["missing"]
            and all(
                row[k] == []
                for k in (
                    "hit",
                    "trace",
                    "statement_trace",
                    "raw_arcs",
                    "normalized_arcs",
                    "branch_executed_arcs",
                    "excluded",
                )
            )
        )
        lines = line_set(row["statements"], role["physical_lines"])
        missing = arc_set([tuple(a) for a in row["branch_missing_arcs"]], role["physical_lines"])
        exempt = arc_set([tuple(a) for a in row["branch_exempt_arcs"]], role["physical_lines"])
        no_branch = line_set(row["branch_reporter_no_branch"], role["physical_lines"])
        need(
            not missing & exempt
            and all(a in lines for a, b in missing | exempt)
            and all(a in no_branch for a, b in exempt)
        )
        branch_counts = {}
        for a, _ in missing | exempt:
            branch_counts[a] = branch_counts.get(a, 0) + 1
        need(
            all(type(k) is list and len(k) == 3 and all(type(v) is int for v in k) for k in row["branch_stats"])
            and row["branch_stats"]
            == [[a, n, sum(i == a for i, _ in exempt)] for a, n in sorted(branch_counts.items())]
        )
        files.append(
            {
                "path": path,
                "class": role["class"],
                "pin4": role["pin4"],
                "physical_lines": role["physical_lines"],
                "state": "MAPPED_STATIC" if lines else "NO_EXECUTABLE_STATEMENTS",
                "statements": sorted(lines),
                "possible_branch_arcs": [list(a) for a in sorted(missing | exempt)],
                "reporter_no_branch": sorted(no_branch),
                "reporter_exempt_at_empty_data": [list(a) for a in sorted(exempt)],
                "observed_statement_hits": [],
                "observed_branch_arcs": [],
                "trace_measured": False,
            }
        )
    return {
        "schema": REPORT,
        "repo": doc["repo"],
        "head": doc["head"],
        "tree": doc["tree"],
        "scope": doc["scope"],
        "authority_sha256": digest(wire(doc)),
        "native_pin4": doc["native_pin4"],
        "tool": doc["tool"],
        "files": files,
        "metadata_only": doc["metadata_only"],
        "complete_classified_tracked_python_inventory": True,
        "complete_maintained_test_python_static_mapping": True,
        "complete_all_tracked_python_static_mapping": not doc["metadata_only"],
        "tracked_python_roles": len(files) + len(doc["metadata_only"]),
        "mapped_maintained_test_roles": len(files),
        "metadata_only_nonmaintained_roles": len(doc["metadata_only"]),
        "source_execution": False,
        "source_import": False,
        "test_execution": False,
        "profile": False,
        "provider": False,
        "native_scope": False,
        "whole_project_coverage": False,
        "totals": {
            kind: {
                "roles": len(a := [r for r in files if r["class"] == kind]),
                "mapped_roles": sum(r["state"] == "MAPPED_STATIC" for r in a),
                "no_executable_roles": sum(r["state"] == "NO_EXECUTABLE_STATEMENTS" for r in a),
                "statements": sum(len(r["statements"]) for r in a),
                "possible_branch_arcs": sum(len(r["possible_branch_arcs"]) for r in a),
                "reporter_exempt_at_empty_data": sum(len(r["reporter_exempt_at_empty_data"]) for r in a),
                "observed_statement_hits": 0,
                "observed_branch_arcs": 0,
            }
            for kind in ("maintained", "test")
        },
    }


def neutral_contract_controls(doc, native):
    need(doc["scope"] == "INVENTED_NEUTRAL")
    seen = set()

    def refuse(test, *args):
        try:
            test(*args)
        except ValueError:
            return
        raise ValueError("neutral-contract-false-accept")

    for action in ("drop", "dup", "bool-extent", "wrong-native", "wrong-tree"):
        other = parse(wire(doc))
        if action == "drop":
            other["roles"].pop()
        elif action == "dup":
            other["roles"].append(other["roles"][0])
        elif action == "bool-extent":
            other["roles"][0]["pin4"][0] = True
        elif action == "wrong-native":
            other["roles"][0]["pin4"][2] = "0" * 40
        elif action == "wrong-tree":
            other["tree"] = "f" * 40
        identity = digest(wire(other))
        need(identity not in seen and wire(other) != wire(doc))
        refuse(verify_contract, other, native)
        seen.add(identity)
    need(len(seen) == 5)
    refuse(role_prefixes, ["a/sample.py", "A/other.py"])
    return 6


def neutral_report_controls(doc, inventory, results, report):
    need(
        report["complete_classified_tracked_python_inventory"] is True
        and report["complete_maintained_test_python_static_mapping"] is True
        and report["complete_all_tracked_python_static_mapping"] is True
        and report["metadata_only_nonmaintained_roles"] == 0
        and {x["path"]: x["state"] for x in report["files"]}["comment_only.py"] == "NO_EXECUTABLE_STATEMENTS"
        and {x["path"]: x["state"] for x in report["files"]}["trap.py"] == "MAPPED_STATIC"
    )
    # Pure projection control: independent authority would classify this
    # tracked nonmaintained handoff without reading its body. No new role is
    # inserted into the measured inventory and no executable line fabricated.
    other = parse(wire(doc))
    other["metadata_only"] = [
        {
            "path": "handoff/scratch/wave210/track5/g3_arith.py",
            "mode": "100644",
            "native_git1": "0" * 40,
            "reason": "TRACKED_NONMAINTAINED_HANDOFF_EXACT_AUTHORITY",
        }
    ]
    mock = baseline_record(other, inventory, results)
    need(
        mock["complete_classified_tracked_python_inventory"] is True
        and mock["complete_maintained_test_python_static_mapping"] is True
        and mock["complete_all_tracked_python_static_mapping"] is False
        and mock["metadata_only_nonmaintained_roles"] == 1
        and mock["tracked_python_roles"] == report["tracked_python_roles"] + 1
        and mock["mapped_maintained_test_roles"] == report["mapped_maintained_test_roles"]
        and mock["files"] == report["files"]
        and mock["totals"] == report["totals"]
    )
    return 2


def memory_uri_allowed(value, owner, no_disk):
    return (
        no_disk is True
        and type(value) is str
        and type(owner) is str
        and value == owner
        and bool(MEM_URI.fullmatch(owner))
    )


def neutral_memory_controls(uri):
    need(memory_uri_allowed(uri, uri, True))
    alternate = "file:coverage-00000000-0000-4000-8000-000000000001?mode=memory&cache=shared"
    if alternate == uri:
        alternate = alternate.replace("000000000001", "000000000002")
    version_offset = len("file:coverage-") + 8 + 1 + 4 + 1
    wrong_version = uri[:version_offset] + "3" + uri[version_offset + 1 :]
    need(wrong_version != uri)
    for value, owner, no_disk in (
        (alternate, uri, True),
        ("/out/profile", uri, True),
        (uri + "&other=1", uri, True),
        (wrong_version, wrong_version, True),
        (":memory:", ":memory:", True),
        (uri, uri, False),
        (uri, uri, 1),
        (uri.replace("file:", "file:/"), uri.replace("file:", "file:/"), True),
    ):
        need(not memory_uri_allowed(value, owner, no_disk))
    return 9


def no_target_module_files(modules, root):
    prefix = str(root)
    for module in modules:
        if module is None:
            continue
        if not isinstance(module, types.ModuleType):
            return False
        # Direct module dictionary: never call a target module's __getattr__.
        filename = object.__getattribute__(module, "__dict__").get("__file__")
        if type(filename) is str and (filename == prefix or filename.startswith(prefix + "/")):
            return False
    return True


def module_file_controls(root):
    calls = []

    def forbidden(name):
        calls.append(name)
        raise ValueError("invented-module-getattr")

    invented = types.ModuleType("invented-static-module")
    invented.__getattr__ = forbidden
    need(no_target_module_files((None, invented), root) and not calls)
    invented.__file__ = str(root / "trap.py")
    need(not no_target_module_files((invented,), root) and not calls)
    invented.__file__ = str(root)
    need(not no_target_module_files((invented,), root) and not calls)
    invented.__file__ = str(root) + "-unrelated/neutral.py"
    need(no_target_module_files((invented,), root) and not calls)
    need(not no_target_module_files((object(),), root) and not calls)
    return 5


def main(phase):
    global ROOT, WHEEL, OUT, AUTH, NATIVE, OUTPUT
    need(
        phase == {"name": "SETUP"}
        and sys.implementation.name == "cpython"
        and sys.executable == "/usr/bin/python3.14"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.platform == "linux"
        and sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1
        and sys.flags.optimize == 0
        and len(sys.argv) == 7
        and not any(k.startswith("COVERAGE_") or k in ("GH_TOKEN", "GITHUB_TOKEN", "CODECOV_TOKEN") for k in os.environ)
    )
    stage, wheel, size, sha, native_size, native_sha = sys.argv[1:]
    stage = Path(stage)
    WHEEL = Path(wheel)
    need(
        stage.is_absolute()
        and stage.resolve() == stage
        and stat.S_IMODE(stage.lstat().st_mode) == 0o700
        and stage.lstat().st_uid == os.geteuid()
        and WHEEL.is_absolute()
        and WHEEL.name == "coverage-7.18.1-py3-none-any.whl"
        and WHEEL.resolve() == WHEEL
        and WHEEL.parent.parent == stage.parent
    )
    ROOT = stage / "source"
    AUTH = stage / "actor/authority.json"
    NATIVE = stage / "actor/native.bin"
    OUT = stage / "out"
    OUTPUT = OUT / "baseline.json"
    need(
        all(s.isascii() and s.isdecimal() and len(s) <= 8 and str(int(s)) == s for s in (size, native_size))
        and HASH.fullmatch(sha)
        and HASH.fullmatch(native_sha)
    )
    ah, ar, am = held(AUTH, int(size), sha, keep=True, limit=8 * 1024 * 1024)
    nh, nr, nm = held(NATIVE, int(native_size), native_sha, keep=True, limit=MAX_NATIVE)
    doc = parse(ar)
    inventory = verify_contract(doc, nr)
    controls = neutral_contract_controls(doc, nr) if doc["scope"] == "INVENTED_NEUTRAL" else 0
    source_before = source_check(inventory)
    for p in (ROOT, AUTH.parent, WHEEL.parent):
        directory(p, True)
    out = directory(OUT, False)
    need(not any(OUT.iterdir()))
    wheel = held(WHEEL, *WHEEL_PIN)[2]
    need(not any(n == "coverage" or n.startswith("coverage.") for n in sys.modules))
    denied = []
    sqlite_authority = {}

    def audit(event, args):
        if event.startswith("socket.") or event in (
            "subprocess.Popen",
            "os.system",
            "os.exec",
            "os.posix_spawn",
            "os.fork",
            "os.forkpty",
            "os.kill",
            "os.killpg",
            "ctypes.dlopen",
            "os.remove",
            "os.rmdir",
            "os.rename",
            "os.symlink",
            "os.link",
            "os.truncate",
            "os.utime",
            "os.chdir",
        ):
            denied.append(event)
            raise ValueError("baseline-external-effect")
        if event == "exec" and args and isinstance(args[0], types.CodeType):
            filename = args[0].co_filename
            if type(filename) is str and (filename == str(ROOT) or filename.startswith(str(ROOT) + "/")):
                denied.append(event)
                raise ValueError("baseline-no-source-exec")
        if event == "sqlite3.connect" and not (
            phase["name"] == "STATIC_ANALYSIS"
            and len(args) == 1
            and memory_uri_allowed(args[0], sqlite_authority.get("uri"), sqlite_authority.get("no_disk"))
        ):
            denied.append(event)
            raise ValueError("baseline-no-profile")
        if (
            event == "open"
            and len(args) == 3
            and type(args[2]) is int
            and args[2] & (os.O_ACCMODE | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
            and not (
                phase["name"] == "PUBLISH"
                and args[0] == str(OUTPUT)
                and (args[2] & (os.O_CREAT | os.O_EXCL | os.O_RDWR)) == (os.O_CREAT | os.O_EXCL | os.O_RDWR)
                and not args[2] & (os.O_TRUNC | os.O_APPEND)
            )
        ):
            denied.append(event)
            raise ValueError("baseline-no-write")
        if event == "os.mkdir" and not (
            phase["name"] == "STATIC_ANALYSIS"
            and len(args) == 3
            and args[0] == str(OUT)
            and args[1] == 0o777
            and args[2] == -1
            and directory(OUT, False) == out
        ):
            denied.append(event)
            raise ValueError("baseline-no-mkdir")
        if event == "os.chmod" and not (
            phase["name"] == "PUBLISH"
            and len(args) == 3
            and type(args[0]) is int
            and args[1] == 0o400
            and mark(os.fstat(args[0])) == mark(OUTPUT.lstat())
        ):
            denied.append(event)
            raise ValueError("baseline-no-chmod")

    sys.addaudithook(audit)
    phase["name"] = "STATIC_ANALYSIS"
    sys.path.insert(0, str(WHEEL))
    package = importlib.import_module("coverage")
    need(package.__version__ == "7.18.1" and package.__file__ == str(WHEEL) + "/coverage/__init__.py")
    cov = package.Coverage(
        data_file=None, config_file=False, branch=True, timid=True, source_dirs=[str(ROOT)], data_suffix=False
    )
    cov.set_option("run:data_file", str(OUT / ".never-created-profile"))
    cov.set_option("report:include_namespace_packages", True)
    cov.clear_exclude()
    cov.clear_exclude("partial")
    need(
        cov.get_option("run:branch") is True
        and cov.get_option("run:timid") is True
        and cov.get_option("report:include_namespace_packages") is True
        and cov._no_disk is True
    )
    data = cov.get_data()
    need(type(data) is package.CoverageData and not data.measured_files() and data._no_disk is True)
    uri = data._filename
    need(memory_uri_allowed(uri, uri, data._no_disk))
    sqlite_authority.update(uri=uri, no_disk=data._no_disk)
    if doc["scope"] == "INVENTED_NEUTRAL":
        controls += neutral_memory_controls(uri)
    data.add_arcs({})
    need(data.has_arcs() is True and data.measured_files() == set())
    results = analyse(cov, inventory, source_before)
    need(data.measured_files() == set() and data.has_arcs() is True and not denied)
    data.close(force=True)
    need(
        source_check(inventory, original=source_before) == source_before
        and held(WHEEL, *WHEEL_PIN)[2] == wheel
        and held(AUTH, int(size), ah, keep=True, limit=8 * 1024 * 1024) == (ah, ar, am)
        and held(NATIVE, int(native_size), nh, keep=True, limit=MAX_NATIVE) == (nh, nr, nm)
        and directory(OUT, False) == out
        and not any(OUT.iterdir())
        and no_target_module_files(tuple(sys.modules.values()), ROOT)
        and all(
            isinstance(m, types.ModuleType)
            and type(m.__dict__.get("__file__")) is str
            and m.__dict__["__file__"].startswith(str(WHEEL) + "/coverage/")
            for n, m in tuple(sys.modules.items())
            if n == "coverage" or n.startswith("coverage.")
        )
    )
    report = baseline_record(doc, inventory, results)
    if doc["scope"] == "INVENTED_NEUTRAL":
        controls += neutral_report_controls(doc, inventory, results, report) + module_file_controls(ROOT)
    report["neutral_only_controls"] = controls
    raw = wire(report)
    phase["name"] = "PUBLISH"
    write_observation(OUTPUT, raw)
    need(
        not denied
        and sorted(q.name for q in OUT.iterdir()) == ["baseline.json"]
        and source_check(inventory, original=source_before) == source_before
        and held(WHEEL, *WHEEL_PIN)[2] == wheel
        and held(AUTH, int(size), ah, keep=True, limit=8 * 1024 * 1024) == (ah, ar, am)
        and held(NATIVE, int(native_size), nh, keep=True, limit=MAX_NATIVE) == (nh, nr, nm)
    )
    print("FLITZ_WHOLE_PYTHON_STATIC_DENOMINATOR " + str(len(raw)) + " " + digest(raw), flush=True)
    phase["name"] = "CLOSED"
    return 0


def failure_exit(phase):
    return 78 if type(phase) is dict and phase == {"name": "SETUP"} else 79


if __name__ == "__main__":
    phase = {"name": "SETUP"}
    try:
        rc = main(phase)
    except (OSError, ValueError, TypeError, KeyError, AttributeError, RuntimeError):
        os._exit(failure_exit(phase))
    except BaseException:
        os._exit(79)
    raise SystemExit(rc)
