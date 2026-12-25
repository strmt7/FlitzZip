"""Shared Flitz security evidence admission and coverage receipt, pure source/math.
No Git subprocess, supplier/tool invocation, network, token, repository mutation,
SARIF upload or alert disposition. Exact Git bytes supplied by separate qualified
read-only observer. Current HEAD never inherits a prior result implicitly."""

import hashlib
import json
import re
from collections import Counter
from pathlib import PurePosixPath

FORMATS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha256"}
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
