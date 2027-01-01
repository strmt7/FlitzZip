"""Pure authored Flitz coverage receipt controls. No Git/tool/scanner execution."""

import hashlib
import json
import os
import re
import stat
import sys
import types
import unittest
from collections import Counter
from pathlib import Path, PurePosixPath

# BEGIN FLITZ STATIC CORE
FORMATS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha1"}
MAX_ROWS = 20000
MAX_BLOB = 256 * 1024**2
MAX_UNIQUE_BYTES = 512 * 1024**2
MAX_PATH_BYTES = 2048
MAX_ROSTER_BYTES = 32 * 1024**2
MAX_OCCURRENCES = 20000
MODES = {b"040000": b"tree", b"100644": b"blob", b"100755": b"blob", b"120000": b"blob", b"160000": b"commit"}
NATIVE_SUFFIXES = {
    ".c",
    ".cc",
    ".cpp",
    ".cxx",
    ".h",
    ".hh",
    ".hpp",
    ".hxx",
    ".inl",
    ".inc",
    ".ipp",
    ".tpp",
    ".hip",
    ".cu",
    ".cuh",
    ".s",
    ".asm",
    ".rc",
}
SCRIPT_SUFFIXES = {".ps1", ".psm1", ".psd1", ".sh", ".bash", ".bat", ".cmd", ".cmake"}
DEPENDENCY_FILES = {
    "pyproject.toml",
    "poetry.lock",
    "uv.lock",
    "pipfile",
    "pipfile.lock",
    "package.json",
    "package-lock.json",
    "yarn.lock",
    "pnpm-lock.yaml",
    "vcpkg.json",
    "vcpkg-configuration.json",
    "conanfile.txt",
    "conanfile.py",
    "cargo.toml",
    "cargo.lock",
    "requirements.txt",
    "requirements.in",
}
CONFIG_FILES = {
    "cmakelists.txt",
    "cmakepresets.json",
    "cmakeuserpresets.json",
    "makefile",
    "meson.build",
    "meson_options.txt",
    ".gitattributes",
    ".gitmodules",
    "compile_commands.json",
    ".editorconfig",
    "directory.build.props",
    "directory.build.targets",
}
EXPLICIT_STATES = {"OBSERVED_REPORT", "HOLD", "UNASSESSED"}
SEMANTIC_STATES = {
    "ASSESSED_EXACT_SCOPE",
    "UNASSESSED_SYSTEM",
    "UNASSESSED_RULE",
    "UNASSESSED_GEOMETRY",
    "UNASSESSED_CONFIGURATION",
    "UNASSESSED_OTHER",
}


def need(ok):
    if not ok:
        raise ValueError("fixed Flitz security coverage admission HOLD")


def canonical(d):
    return (json.dumps(d, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode(
        "ascii"
    )


def sha256(b):
    return hashlib.sha256(b).hexdigest()


def native_hash(fmt, kind, size):
    # Git object identity, not a cryptographic security or password digest.
    need(fmt in ("sha1", "sha256") and kind in ("blob", "tree", "commit") and type(size) is int and size >= 0)
    h = hashlib.new(fmt, usedforsecurity=False)
    h.update((kind + " " + str(size)).encode("ascii") + b"\0")
    return h


def native(fmt, kind, b):
    need(type(b) is bytes)
    h = native_hash(fmt, kind, len(b))
    h.update(b)
    return h.hexdigest()


def oid(fmt, x):
    return type(x) is str and re.fullmatch(r"[a-f0-9]{" + ("40" if fmt == "sha1" else "64") + "}", x) is not None


def safe_path(b):
    # All current tracked source paths in the three exact public snapshots are
    # ASCII. Unsupported names stop the *complete* census; they are not omitted.
    need(
        type(b) is bytes
        and 0 < len(b) <= MAX_PATH_BYTES
        and all(32 <= v < 127 for v in b)
        and b"\\" not in b
        and not b.startswith(b"/")
        and not b.endswith(b"/")
    )
    parts = b.split(b"/")
    need(all(p and p not in (b".", b"..") and p.lower() != b".git" and p[-1:] not in (b".", b" ") for p in parts))
    need(
        all(
            b":" not in p
            and p.split(b".", 1)[0].upper()
            not in {
                b"CON",
                b"PRN",
                b"AUX",
                b"NUL",
                *(b"COM" + bytes([n]) for n in range(49, 58)),
                *(b"LPT" + bytes([n]) for n in range(49, 58)),
            }
            for p in parts
        )
    )
    return b.decode("ascii")


def snapshot_admission(event):
    need(
        type(event) is dict
        and set(event)
        == {
            "repository",
            "public",
            "ref",
            "head",
            "workflowSha",
            "event",
            "attempt",
            "expectedHead",
            "forced",
            "deleted",
        }
    )
    repo = event["repository"]
    need(repo in FORMATS and event["public"] is True and event["ref"] == "refs/heads/main")
    fmt = FORMATS[repo]
    head = event["head"]
    need(
        oid(fmt, head)
        and head != "0" * len(head)
        and head == event["workflowSha"]
        and type(event["attempt"]) is int
        and event["attempt"] == 1
    )
    need(
        event["event"] in ("push", "workflow_dispatch", "schedule")
        and event["forced"] is False
        and event["deleted"] is False
    )
    need(event["expectedHead"] == (head if event["event"] == "workflow_dispatch" else None))
    return {
        "repository": repo,
        "format": fmt,
        "head": head,
        "ref": "refs/heads/main",
        "event": event["event"],
        "attempt": event["attempt"],
    }


def commit_tree(fmt, head, raw):
    need(type(raw) is bytes and 0 < len(raw) <= 2 * 1024**2 and native(fmt, "commit", raw) == head)
    header, sep, _ = raw.partition(b"\n\n")
    need(bool(sep))
    lines = header.split(b"\n")
    need(lines and lines[0].startswith(b"tree "))
    found = [x[5:] for x in lines if x.startswith(b"tree ")]
    need(len(found) == 1 and found[0] == lines[0][5:])
    tree = found[0].decode("ascii")
    need(oid(fmt, tree))
    return tree


def parse_listing(fmt, raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_ROSTER_BYTES and raw.endswith(b"\0"))
    entries = raw[:-1].split(b"\0")
    need(0 < len(entries) <= MAX_ROWS)
    rows = {}
    fold = {}
    for entry in entries:
        fields, tab, path = entry.partition(b"\t")
        need(tab and b"\t" not in path)
        parts = fields.split(b" ")
        need(len(parts) == 3)
        mode, kind, object_id = parts
        need(mode in MODES and kind == MODES[mode])
        n = safe_path(path)
        h = object_id.decode("ascii")
        need(oid(fmt, h) and h != "0" * len(h) and n not in rows and fold.setdefault(n.casefold(), n) == n)
        rows[n] = (mode, kind, h)
    return rows


def verify_native_trees(fmt, root, rows):
    # Listing is expected from git ls-tree -r -t -z --full-tree, including
    # nested tree records. Rebuild exact direct native trees bottom-up.
    dirs = {"": []} | {n: [] for n, (m, k, _) in rows.items() if k == b"tree"}
    for n, (m, k, h) in rows.items():
        parent, _, leaf = n.rpartition("/")
        need(parent in dirs)
        dirs[parent].append((m, k, leaf.encode("ascii"), h))
    for directory, children in sorted(dirs.items(), key=lambda x: (-x[0].count("/"), -len(x[0]), x[0])):
        body = bytearray()
        for m, _kind, leaf, h in sorted(children, key=lambda x: x[2] + (b"/" if x[1] == b"tree" else b"")):
            body.extend((b"40000" if m == b"040000" else m) + b" " + leaf + b"\0" + bytes.fromhex(h))
        expected = root if directory == "" else rows[directory][2]
        need(native(fmt, "tree", bytes(body)) == expected)
    return len(dirs)


def read_blob(fmt, h, reader):
    # A separate exact observer returns a declared integer byte length and
    # a bounded byte-chunk iterator from native cat-file; no object shortcut.
    extent, chunks = reader(h)
    need(type(extent) is int and 0 <= extent <= MAX_BLOB)
    nh = native_hash(fmt, "blob", extent)
    sh = hashlib.sha256()
    n = 0
    for count, b in enumerate(chunks, start=1):
        need(type(b) is bytes and len(b) == min(1024**2, extent - n) and len(b) > 0)
        n += len(b)
        need(n <= extent and count <= (MAX_BLOB + 1024**2 - 1) // 1024**2)
        nh.update(b)
        sh.update(b)
    need(n == extent and nh.hexdigest() == h)
    return {"native": h, "bytes": n, "sha256": sh.hexdigest()}


def classes(path, mode):
    if mode in (b"120000", b"160000"):
        return ["special_tracked_unassessed"]
    q = PurePosixPath(path)
    name = q.name.lower()
    suffix = q.suffix.lower()
    parts = path.split("/")
    tags = set()
    if path.startswith(".github/workflows/") and suffix in (".yml", ".yaml"):
        tags.add("workflow")
    if path.startswith("third_party/") or path.startswith("vendor/") or path.startswith("external/"):
        tags.add("vendored")
    if (
        path in (".github/dependabot.yml", ".github/dependabot.yaml")
        or ("requirements" in parts[:-1] and suffix in (".txt", ".in", ".lock"))
        or name in DEPENDENCY_FILES
        or re.fullmatch(r"requirements(?:[-_.][a-z0-9_.-]+)?\.(?:txt|in)", name)
        or (parts[0] == "tools" and re.search(r"(?:^|[-_.])lock(?:[-_.]|$)", name))
    ):
        tags.add("dependency_input")
    if (
        name in CONFIG_FILES
        or path.startswith("cmake/")
        or suffix in (".sln", ".vcxproj", ".props", ".targets")
        or name.endswith(".cmake")
    ):
        tags.add("build_configuration")
    if suffix in NATIVE_SUFFIXES:
        tags.add("native_source")
    if suffix in (".py", ".pyi"):
        tags.add("python_source")
    if suffix in SCRIPT_SUFFIXES:
        tags.add("script_source")
    if parts[0] in ("tests", "test", "research", "benchmarks") or path.startswith("tools/research/"):
        tags.add("test_research")
    if parts[0] == "tools":
        tags.add("tooling")
    if name.startswith(("license", "copyright", "notice", "copying")) or path == "LICENSING.md":
        tags.add("rights_notice")
    if not tags:
        tags.add("other_tracked")
    return sorted(tags)


def census(event, commit_raw, listing, reader):
    return _census(snapshot_admission(event), commit_raw, listing, reader)


def verified_restore_census(proof, commit_raw, listing, reader):
    # The separate qualified actual Git observer, not this pure helper,
    # verifies physical restore custody and exact before/after main identity.
    # No synthetic provider event, workflow SHA, attempt, or remote claim.
    need(type(proof) is dict and set(proof) == {"repository", "format", "head", "ref", "origin", "backupReceiptSHA256"})
    repo = proof["repository"]
    need(
        repo in FORMATS
        and proof["format"] == FORMATS[repo]
        and proof["ref"] == "refs/heads/main"
        and proof["origin"] == "VERIFIED_LOCAL_RESTORE"
        and type(proof["backupReceiptSHA256"]) is str
        and re.fullmatch(r"[a-f0-9]{64}", proof["backupReceiptSHA256"]) is not None
    )
    fmt = proof["format"]
    need(oid(fmt, proof["head"]) and proof["head"] != "0" * len(proof["head"]))
    return _census(proof, commit_raw, listing, reader)


def _census(snap, commit_raw, listing, reader):
    fmt = snap["format"]
    root = commit_tree(fmt, snap["head"], commit_raw)
    rows = parse_listing(fmt, listing)
    trees = verify_native_trees(fmt, root, rows)
    unique = {}
    payload = 0
    rolebytes = 0
    records = []
    counts = Counter()
    for path, (mode, kind, h) in sorted(rows.items()):
        if kind == b"tree":
            continue
        row = {"path": path, "mode": mode.decode("ascii"), "native": h, "classes": classes(path, mode)}
        if kind == b"blob":
            if h not in unique:
                b = read_blob(fmt, h, reader)
                payload += b["bytes"]
                need(payload <= MAX_UNIQUE_BYTES)
                unique[h] = b
            b = unique[h]
            row |= {"bytes": b["bytes"], "sha256": b["sha256"]}
            rolebytes += b["bytes"]
            need(rolebytes <= 4 * MAX_UNIQUE_BYTES)
        else:
            row |= {"bytes": None, "sha256": None, "externalCommit": "UNASSESSED_NO_FETCH"}
        counts.update(row["classes"])
        records.append(row)
    body = {
        "schema": "flitz-native-source-census/1",
        **{k: snap[k] for k in ("repository", "format", "head", "ref")},
        "tree": root,
        "treeObjects": trees,
        "trackedLeaves": len(records),
        "uniqueBlobs": len(unique),
        "uniqueBytes": payload,
        "roleBytes": rolebytes,
        "classCounts": dict(sorted(counts.items())),
        "rows": records,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    return body | {"censusSHA256": sha256(canonical(body))}


def public_census(c):
    # No paths, source, argument vectors or supplier diagnostics in hosted logs.
    need(c.get("schema") == "flitz-native-source-census/1")
    body = {k: v for k, v in c.items() if k != "censusSHA256"}
    need(c["censusSHA256"] == sha256(canonical(body)))
    return {
        k: c[k]
        for k in (
            "schema",
            "repository",
            "format",
            "head",
            "tree",
            "treeObjects",
            "trackedLeaves",
            "uniqueBlobs",
            "uniqueBytes",
            "roleBytes",
            "classCounts",
            "censusSHA256",
            "analyzerCoverage",
            "rawTransport",
        )
    }


def profile_contract(scope, tool, version, policy, occurrences):
    # Expected occurrence keys originate from separately authenticated actual
    # configuration and source roles, not an arbitrary claimed complete list.
    need(
        all(type(v) is str and re.fullmatch(r"[A-Za-z0-9._/-]{1,128}", v) for v in (scope, tool, version))
        and type(policy) is str
        and re.fullmatch(r"[a-f0-9]{64}", policy)
    )
    need(
        type(occurrences) is list
        and 0 < len(occurrences) <= MAX_OCCURRENCES
        and len(set(occurrences)) == len(occurrences)
        and all(type(k) is str and re.fullmatch(r"[a-f0-9]{64}", k) for k in occurrences)
    )
    return {"scope": scope, "tool": tool, "version": version, "policySHA256": policy, "expected": sorted(occurrences)}


def coverage(c, contract, observed=None):
    need(
        c.get("schema") == "flitz-native-source-census/1"
        and c["censusSHA256"] == sha256(canonical({k: v for k, v in c.items() if k != "censusSHA256"}))
    )
    # New/non-enrolled class is explicitly unknown; zero expected is not
    # zero findings. No result has authority to publish remote alerts here.
    base = {
        "schema": "flitz-security-coverage-receipt/1",
        "repository": c["repository"],
        "head": c["head"],
        "tree": c["tree"],
        "censusSHA256": c["censusSHA256"],
        "sourceScope": None if contract is None else contract["scope"],
        "reportsComplete": False,
        "semanticCoverage": "UNASSESSED",
        "findings": None,
        "repositoryCoverage": "UNASSESSED",
        "uploadAuthorized": False,
    }
    if contract is None:
        return base | {"state": "UNASSESSED_NOT_ENROLLED"}
    need(
        profile_contract(
            contract["scope"], contract["tool"], contract["version"], contract["policySHA256"], contract["expected"]
        )
        == contract
    )
    if observed is None:
        return base | {"state": "ABSENT_CURRENT_RECEIPT"}
    need(type(observed) is dict)
    expected_binding = {
        "repository": c["repository"],
        "head": c["head"],
        "tree": c["tree"],
        "censusSHA256": c["censusSHA256"],
        "scope": contract["scope"],
        "tool": contract["tool"],
        "version": contract["version"],
        "policySHA256": contract["policySHA256"],
    }
    if any(observed.get(k) != v for k, v in expected_binding.items()):
        return base | {"state": "STALE_OR_FOREIGN_RECEIPT"}
    need(
        set(observed) == set(expected_binding) | {"knownPassed", "reports"}
        and type(observed.get("knownPassed")) is bool
        and type(observed.get("reports")) is list
    )
    need(len(observed["reports"]) <= MAX_OCCURRENCES)
    reports = observed["reports"]
    keys = [r["occurrence"] for r in reports]
    need(len(keys) == len(set(keys)) and set(keys) <= set(contract["expected"]))
    for r in reports:
        need(
            set(r) == {"occurrence", "state", "retired", "natural", "findings", "diagnostics", "semantic"}
            and r["state"] in EXPLICIT_STATES
            and type(r["retired"]) is bool
            and type(r["natural"]) is bool
            and r["semantic"] in SEMANTIC_STATES
        )
        for k in ("findings", "diagnostics"):
            need(type(r[k]) is int and 0 <= r[k] <= 25000 if r["state"] == "OBSERVED_REPORT" else r[k] is None)
    if (
        not observed["knownPassed"]
        or set(keys) != set(contract["expected"])
        or any(r["state"] != "OBSERVED_REPORT" or not r["retired"] or not r["natural"] for r in reports)
    ):
        return base | {
            "state": "HOLD_CURRENT_INCOMPLETE",
            "observedReports": len(reports),
            "expectedReports": len(contract["expected"]),
        }
    result = base | {
        "reportsComplete": True,
        "observedReports": len(reports),
        "expectedReports": len(contract["expected"]),
        "findings": sum(r["findings"] for r in reports),
        "diagnostics": sum(r["diagnostics"] for r in reports),
    }
    if any(r["semantic"] != "ASSESSED_EXACT_SCOPE" or r["diagnostics"] for r in reports):
        return result | {"state": "OBSERVED_REPORTS_WITH_LIMITATIONS"}
    return result | {
        "state": "OBSERVED_COMPLETE_WITH_FINDINGS"
        if result["findings"]
        else "OBSERVED_COMPLETE_ZERO_FINDINGS_EXACT_SCOPE",
        "semanticCoverage": "ASSESSED_EXACT_SCOPE",
    }


# END FLITZ STATIC CORE


def static_section(raw, name):
    start = b"\n# BEGIN FLITZ STATIC " + name + b"\n"
    end = b"\n# END FLITZ STATIC " + name + b"\n"
    need(raw.count(start) == raw.count(end) == 1)
    first = raw.index(start) + len(start)
    last = raw.index(end)
    need(first <= last)
    body = raw[first : last + 1]
    # The qualified formatter adds exactly two layout line feeds before END.
    need(body.endswith(b"\n\n\n") and not body.endswith(b"\n\n\n\n"))
    return body[:-2]


def core_definitions(raw):
    boundary = b"\nFORMATS = "
    need(raw.count(boundary) == 1)
    return raw[raw.index(boundary) + 1 :]


def stable_source(path, want=None):
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)

    def stamp(s):
        return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)

    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        need(stat.S_ISREG(a.st_mode) and a.st_nlink == 1 and 0 < a.st_size <= 1024 * 1024)
        raw = f.read(a.st_size + 1)
        z = os.fstat(f.fileno())
    c = path.lstat()
    pin = (len(raw), hashlib.sha256(raw).hexdigest())
    need(stamp(a) == stamp(z) == stamp(c) and len(raw) == a.st_size)
    need(want is None or pin == want)
    return raw, stamp(a)


def verify_projection(own, donor):
    need(static_section(own, b"CORE") == core_definitions(donor))


def projection_refusal_controls(own, donor):
    begin = b"\n# BEGIN FLITZ STATIC CORE\n"
    end = b"\n# END FLITZ STATIC CORE\n"
    for changed in (
        own.replace(begin, b"\n# INVALID STATIC BEGIN\n", 1),
        own.replace(end, b"\n# INVALID STATIC END\n", 1),
        own + begin,
        own.replace(begin, begin + b"# altered body\n", 1),
        own.replace(end, b"\n" + end, 1),
        own.replace(end, end[1:], 1),
    ):
        try:
            verify_projection(changed, donor)
        except ValueError:
            pass
        else:
            raise ValueError("fixed static projection negative HOLD")


SOURCE = None
m = None
FMT = {
    "sha1": ("strmt7/FlitzZip", "7fdb1da604c7984ff2f63fb0d1466a9262b8a7d0", "b18cc9659890df24fcde91ca8b80a6596c68935e"),
    "sha256": (
        "strmt7/FlitzRAM",
        "22b8e5f416bda207c4351fdf8c2ef46cfe6a8c31ab233706f17e956d74ab6690",
        "f5cafc734ef1a4f00121f4d98362474c2a295a2adae095a496b11da9673dbf41",
    ),
}
DATA = {
    "src/main.cpp": b"int value=7;\n",
    "src/twin.hpp": b"int value=7;\n",
    ".github/workflows/ci.yml": b"name: fixture\n",
    "foo.bar": b"x",
    "foo/a": b"y",
    "tools/requirements/dev.txt": b"example==1\n",
    "third_party/p.c": b"int vendor;\n",
    "link": b"src/main.cpp",
}


def digest(fmt, kind, b):
    # Independent authored fixture oracle, structural Git math only.
    h = hashlib.new(fmt, usedforsecurity=False)
    h.update(kind.encode() + b" " + str(len(b)).encode() + b"\0" + b)
    return h.hexdigest()


def fixture(fmt, repository=None):
    repo, root_golden, head_golden = FMT[fmt]
    if repository is not None:
        repo = repository
    blobs = {}
    entries = {}
    dirs = {""}
    for path, b in DATA.items():
        h = digest(fmt, "blob", b)
        blobs[h] = b
        entries[path] = ("120000" if path == "link" else "100644", "blob", h)
        ps = path.split("/")
        for i in range(1, len(ps)):
            dirs.add("/".join(ps[:i]))
    entries["sub"] = ("160000", "commit", "1" * (40 if fmt == "sha1" else 64))
    root = None
    for d in sorted(dirs, key=lambda x: (-len(x), x)):
        children = []
        for n, (mode, kind, h) in entries.items():
            parent, _, leaf = n.rpartition("/")
            if parent == d:
                children.append((leaf, mode, kind, h))
        raw = b"".join(
            (("40000" if mode == "040000" else mode) + " " + leaf).encode() + b"\0" + bytes.fromhex(h)
            for leaf, mode, kind, h in sorted(children, key=lambda x: x[0] + ("/" if x[2] == "tree" else ""))
        )
        h = digest(fmt, "tree", raw)
        if d:
            entries[d] = ("040000", "tree", h)
        else:
            root = h
    assert root == root_golden
    raw_commit = (
        "tree " + root + "\nauthor Fixture <fixture@example.invalid> 0 +0000\n"
        "committer Fixture <fixture@example.invalid> 0 +0000\n\nfixture\n"
    ).encode()
    head = digest(fmt, "commit", raw_commit)
    assert head == head_golden
    listing = (
        b"\0".join((mode + " " + kind + " " + h + "\t" + n).encode() for n, (mode, kind, h) in sorted(entries.items()))
        + b"\0"
    )
    event = {
        "repository": repo,
        "public": True,
        "ref": "refs/heads/main",
        "head": head,
        "workflowSha": head,
        "event": "push",
        "attempt": 1,
        "expectedHead": None,
        "forced": False,
        "deleted": False,
    }
    reads = []

    def reader(h):
        reads.append(h)
        b = blobs[h]
        return len(b), iter([b]) if b else iter([])

    return event, raw_commit, listing, reader, reads, blobs


class Tests(unittest.TestCase):
    def census(self, fmt="sha1"):
        e, c, ls_tree_listing, r, reads, b = fixture(fmt)
        return m.census(e, c, ls_tree_listing, r), reads, b

    def contract(self):
        return m.profile_contract("portable/selected-v1", "native-test", "2.23.0", "a" * 64, ["b" * 64, "c" * 64])

    def observation(self, c, k):
        return {
            "repository": c["repository"],
            "head": c["head"],
            "tree": c["tree"],
            "censusSHA256": c["censusSHA256"],
            "scope": k["scope"],
            "tool": k["tool"],
            "version": k["version"],
            "policySHA256": k["policySHA256"],
            "knownPassed": True,
            "reports": [
                {
                    "occurrence": h,
                    "state": "OBSERVED_REPORT",
                    "retired": True,
                    "natural": True,
                    "findings": 0,
                    "diagnostics": 0,
                    "semantic": "ASSESSED_EXACT_SCOPE",
                }
                for h in k["expected"]
            ],
        }

    def test_native_formats_complete_golden(self):
        cases = [("sha1", repo) for repo in FORMATS] + [("sha256", "strmt7/FlitzRAM")]
        for fmt, repo in cases:
            e, c, ls_tree_listing, r, reads, blobs = fixture(fmt, repo)
            if fmt == "sha256":
                # Preserve exact historical SHA256 object math, never current admission.
                with self.assertRaises(ValueError):
                    m.census(e, c, ls_tree_listing, r)
                self.assertEqual(reads, [])
                result = _census(
                    {k: e[k] for k in ("repository", "head", "ref")} | {"format": fmt}, c, ls_tree_listing, r
                )
            else:
                result = m.census(e, c, ls_tree_listing, r)
            self.assertEqual(result["head"], FMT[fmt][2])
            self.assertEqual(result["tree"], FMT[fmt][1])
            self.assertEqual(result["treeObjects"], 8)
            self.assertEqual(result["trackedLeaves"], 9)
            self.assertEqual(result["uniqueBlobs"], 7)
            self.assertEqual(len(reads), 7)
            self.assertEqual(set(reads), set(blobs))
            self.assertEqual(result["roleBytes"] - result["uniqueBytes"], len(DATA["src/main.cpp"]))
            paths = {x["path"]: x for x in result["rows"]}
            self.assertEqual(paths["src/main.cpp"]["native"], paths["src/twin.hpp"]["native"])
            self.assertEqual(paths["link"]["classes"], ["special_tracked_unassessed"])
            self.assertEqual(paths["sub"]["externalCommit"], "UNASSESSED_NO_FETCH")
            self.assertEqual(result["analyzerCoverage"], "UNASSESSED")

    def test_current_same_head_event_census_stable(self):
        e, c, ls_tree_listing, r, _, _ = fixture("sha1")
        a = m.census(e, c, ls_tree_listing, r)
        self.assertEqual(
            a, m.census(e | {"event": "workflow_dispatch", "expectedHead": e["head"]}, c, ls_tree_listing, r)
        )
        self.assertEqual(a, m.census(e | {"event": "schedule"}, c, ls_tree_listing, r))

    def test_verified_local_restore_is_not_provider_event(self):
        for repo in FORMATS:
            fmt = "sha1"
            e, c, ls_tree_listing, r, _, _ = fixture(fmt, repo)
            proof = {
                "repository": e["repository"],
                "format": fmt,
                "head": e["head"],
                "ref": "refs/heads/main",
                "origin": "VERIFIED_LOCAL_RESTORE",
                "backupReceiptSHA256": "9" * 64,
            }
            self.assertEqual(
                m.verified_restore_census(proof, c, ls_tree_listing, r), m.census(e, c, ls_tree_listing, r)
            )
            for patch in (
                {"attempt": 1},
                {"event": "push"},
                {"origin": "HOSTED"},
                {"backupReceiptSHA256": "bad"},
                {"head": "0" * len(e["head"])},
                {"format": "sha256" if fmt == "sha1" else "sha1"},
                {"ref": "refs/heads/other"},
            ):
                with self.assertRaises(ValueError):
                    m.verified_restore_census(proof | patch, c, ls_tree_listing, r)
            with self.assertRaises(ValueError):
                m.census(proof, c, ls_tree_listing, r)
        e, c, ls_tree_listing, r, reads, _ = fixture("sha256")
        proof = {
            "repository": e["repository"],
            "format": "sha256",
            "head": e["head"],
            "ref": "refs/heads/main",
            "origin": "VERIFIED_LOCAL_RESTORE",
            "backupReceiptSHA256": "9" * 64,
        }
        with self.assertRaises(ValueError):
            m.verified_restore_census(proof, c, ls_tree_listing, r)
        self.assertEqual(reads, [])

    def test_public_aggregate_does_not_export_paths(self):
        a, _, _ = self.census()
        b = m.public_census(a)
        s = json.dumps(b)
        for n in DATA:
            self.assertNotIn(n, s)
        self.assertNotIn("rows", b)
        self.assertEqual(b["rawTransport"], "NO")
        self.assertEqual(b["analyzerCoverage"], "UNASSESSED")
        with self.assertRaises(ValueError):
            m.public_census(a | {"trackedLeaves": 0})

    def test_invalid_event_ref_public_attempt(self):
        e, c, ls_tree_listing, r, _, _ = fixture("sha1")
        for patch in (
            {"repository": "strmt7/Other"},
            {"public": False},
            {"ref": "refs/heads/feature"},
            {"attempt": True},
            {"attempt": 2},
            {"forced": True},
            {"deleted": True},
            {"workflowSha": "a" * 40},
            {"head": "0" * 40, "workflowSha": "0" * 40},
            {"event": "pull_request"},
            {"event": "workflow_dispatch"},
            {"expectedHead": e["head"]},
        ):
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                m.census(e | patch, c, ls_tree_listing, r)

    def test_git_native_material_mismatches_refuse(self):
        e, c, ls_tree_listing, r, _, _ = fixture("sha1")
        for x in (
            ls_tree_listing[:-1],
            ls_tree_listing.replace(b"src/main.cpp", b"src/main2.cpp"),
            ls_tree_listing.replace(b"src/twin.hpp", b"src/main.cpp"),
            ls_tree_listing.replace(b"foo/a", b"foo/CON.txt"),
            ls_tree_listing.replace(b"foo/a", b"foo/.git/x"),
            ls_tree_listing.replace(b"foo/a", b"foo/a "),
            ls_tree_listing.replace(b"foo/a", b"foo/NaMe"),
            ls_tree_listing.replace(b"160000 commit", b"100644 commit"),
            ls_tree_listing.replace(b"src/twin.hpp", b"SRC/twin.hpp"),
        ):
            with self.subTest(blob=x[-24:]), self.assertRaises((ValueError, UnicodeError)):
                m.census(e, c, x, r)
        with self.assertRaises(ValueError):
            m.census(e, c + b"x", ls_tree_listing, r)
        parts = ls_tree_listing[:-1].split(b"\0")
        missing = b"\0".join(x for x in parts if not x.endswith(b"\tsrc")) + b"\0"
        with self.assertRaises(ValueError):
            m.census(e, c, missing, r)

    def test_blob_reader_payload_extent_and_native_refuse(self):
        def readers(blob_rows):
            def wrong(h):
                b = blob_rows[h]
                return len(b), iter([b[:-1] + bytes([b[-1] ^ 1])])

            def short(h):
                b = blob_rows[h]
                return len(b) + 1, iter([b])

            def extra(h):
                b = blob_rows[h]
                return len(b), iter([b, b"x"])

            return wrong, short, extra

        retained = []
        for fmt in ("sha1", "sha256"):
            e, c, ls_tree_listing, _, _, blobs = fixture(fmt, "strmt7/FlitzRAM")
            bad_readers = readers(blobs)
            retained.append((blobs, bad_readers))

            for f in bad_readers:
                with self.subTest(fmt=fmt, f=f.__name__), self.assertRaises(ValueError):
                    if fmt == "sha256":
                        _census(
                            {k: e[k] for k in ("repository", "head", "ref")} | {"format": fmt}, c, ls_tree_listing, f
                        )
                    else:
                        m.census(e, c, ls_tree_listing, f)

        # Both sets of callbacks still belong to their original fixture after
        # the loop. A late capture of the other fixture cannot pass.
        for blob_rows, (wrong, short, extra) in retained:
            h = next(key for key, body in blob_rows.items() if body)
            body = blob_rows[h]
            for reader, expected_size, expected_parts in (
                (wrong, len(body), [body[:-1] + bytes([body[-1] ^ 1])]),
                (short, len(body) + 1, [body]),
                (extra, len(body), [body, b"x"]),
            ):
                size, parts = reader(h)
                self.assertEqual((size, list(parts)), (expected_size, expected_parts))

    def test_path_taxonomy_overlap(self):
        a, _, _ = self.census()
        rows = {x["path"]: set(x["classes"]) for x in a["rows"]}
        self.assertEqual(rows[".github/workflows/ci.yml"], {"workflow"})
        self.assertEqual(rows["tools/requirements/dev.txt"], {"dependency_input", "tooling"})
        self.assertEqual(rows["third_party/p.c"], {"vendored", "native_source"})
        self.assertEqual(
            set(m.classes("tools/research/codec.cpp", b"100644")), {"native_source", "tooling", "test_research"}
        )
        self.assertEqual(set(m.classes("CMakeLists.txt", b"100644")), {"build_configuration"})
        self.assertEqual(set(m.classes("tools/cocoindex-code-lock.json", b"100644")), {"tooling", "dependency_input"})

    def test_absent_stale_unenrolled_not_clean(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        for got, state in (
            (m.coverage(c, None), "UNASSESSED_NOT_ENROLLED"),
            (m.coverage(c, k), "ABSENT_CURRENT_RECEIPT"),
            (m.coverage(c, k, obs | {"head": "d" * 40}), "STALE_OR_FOREIGN_RECEIPT"),
            (m.coverage(c, k, obs | {"policySHA256": "d" * 64}), "STALE_OR_FOREIGN_RECEIPT"),
        ):
            self.assertEqual(got["state"], state)
            self.assertIsNone(got["findings"])
            self.assertFalse(got["uploadAuthorized"])

    def test_known_partial_and_unknown_retirement(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        variants = [
            obs | {"knownPassed": False},
            obs | {"reports": obs["reports"][:1]},
            obs | {"reports": [obs["reports"][0] | {"retired": False}, obs["reports"][1]]},
            obs
            | {
                "reports": [
                    obs["reports"][0]
                    | {"state": "HOLD", "findings": None, "diagnostics": None, "retired": False, "natural": False},
                    obs["reports"][1],
                ]
            },
        ]
        for v in variants:
            got = m.coverage(c, k, v)
            self.assertEqual(got["state"], "HOLD_CURRENT_INCOMPLETE")
            self.assertFalse(got["reportsComplete"])
            self.assertIsNone(got["findings"])
            self.assertEqual(got["semanticCoverage"], "UNASSESSED")

    def test_complete_zero_nonzero_and_limited(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        zero = m.coverage(c, k, obs)
        self.assertEqual(zero["state"], "OBSERVED_COMPLETE_ZERO_FINDINGS_EXACT_SCOPE")
        self.assertEqual(zero["repositoryCoverage"], "UNASSESSED")
        self.assertFalse(zero["uploadAuthorized"])
        two = obs | {"reports": [obs["reports"][0] | {"findings": 2}, obs["reports"][1]]}
        got = m.coverage(c, k, two)
        self.assertEqual(got["state"], "OBSERVED_COMPLETE_WITH_FINDINGS")
        self.assertEqual(got["findings"], 2)
        limited = two | {
            "reports": [two["reports"][0] | {"diagnostics": 1, "semantic": "UNASSESSED_SYSTEM"}, two["reports"][1]]
        }
        got = m.coverage(c, k, limited)
        self.assertEqual(got["state"], "OBSERVED_REPORTS_WITH_LIMITATIONS")
        self.assertEqual(got["findings"], 2)
        self.assertTrue(got["reportsComplete"])
        self.assertEqual(got["semanticCoverage"], "UNASSESSED")

    def test_empty_duplicate_foreign_roster_refuse(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        for keys in ([], ["b" * 64, "b" * 64], ["x"]):
            with self.assertRaises(ValueError):
                m.profile_contract("scope", "tool", "1", "a" * 64, keys)
        for rows in (
            [obs["reports"][0], obs["reports"][0]],
            [obs["reports"][0] | {"occurrence": "e" * 64}],
            [obs["reports"][0] | {"findings": -1}],
        ):
            with self.assertRaises(ValueError):
                m.coverage(c, k, obs | {"reports": rows})


if __name__ == "__main__":
    assert (
        len(sys.argv) == 2
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
    )
    SOURCE = Path(sys.argv[1])
    assert SOURCE.resolve(strict=True) == SOURCE and SOURCE.name == "flitz_security_coverage.py"
    want = (17469, "79deb0c2a3f77213d72b1ee85652ea8a31de5ba7fbb5cb3457f5495ad3a90c95")
    own_path = Path(__file__).absolute()
    own, own_stamp = stable_source(own_path)
    raw, donor_stamp = stable_source(SOURCE, want)
    verify_projection(own, raw)
    projection_refusal_controls(own, raw)
    m = types.SimpleNamespace(
        census=census,
        classes=classes,
        coverage=coverage,
        profile_contract=profile_contract,
        public_census=public_census,
        verified_restore_census=verified_restore_census,
    )
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Tests))
    need(stable_source(own_path) == (own, own_stamp) and stable_source(SOURCE, want) == (raw, donor_stamp))
    verify_projection(own, raw)
    if not result.wasSuccessful() or result.testsRun != 12:
        raise SystemExit(78)
    print(
        "FLITZ_SECURITY_COVERAGE_PURE_R2 cases=12 current_native_sha1=YES historical_native_sha256=YES "
        "current_source=NO scanner=NO upload=NO static_projection=YES projection_refusals=6"
    )
