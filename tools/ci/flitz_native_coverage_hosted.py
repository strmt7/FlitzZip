"""Original shared genuine hosted native source receipt, separate from scanner.
No remote Git actions, no supplier download, no source execution, no SARIF,
no public raw path/report disclosure. Ordinary exact stock Git actor; no
kernel-level hostile-process or native network-confinement claim.
"""

import contextlib
import datetime
import hashlib
import json
import os
import pathlib
import re
import resource
import signal
import stat
import subprocess
import sys
import time
import types
from collections import Counter
from pathlib import PurePosixPath

# BEGIN FLITZ STATIC CORE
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


# END FLITZ STATIC CORE


# BEGIN FLITZ STATIC HOST_ADMISSION
MIB = 1024**2
RESERVE = 1024**3
MAX_PAYLOAD = 100 * MIB
MAX_CAPTURE = 128 * MIB
REPOS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha256"}
WORKFLOW = ".github/workflows/flitz-security-coverage-receipt.yml"
ACTOR = "tools/ci/flitz_native_coverage_hosted.py"
CORE = "tools/ci/flitz_security_coverage.py"
TEST_CORE = "tools/ci/test_flitz_security_coverage.py"
TEST_ACTOR = "tools/ci/test_flitz_native_coverage_hosted.py"
SOURCE_ROLES = (WORKFLOW, ACTOR, CORE, TEST_CORE, TEST_ACTOR)
GIT = pathlib.Path("/usr/bin/git")
GIT_PIN = (4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801")
PYTHON = pathlib.Path("/usr/bin/python3.12")
PYTHON_PIN = (8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f")
IMAGE = "20261129.29.1"
GIT_VERSION = "2.56.1"
PYTHON_VERSION = (3, 12, 3)
FIELD_NAMES = (
    "GITHUB_REPOSITORY",
    "GITHUB_REPOSITORY_OWNER",
    "GITHUB_REF",
    "GITHUB_REF_TYPE",
    "GITHUB_SHA",
    "GITHUB_WORKFLOW_SHA",
    "GITHUB_WORKFLOW_REF",
    "GITHUB_EVENT_NAME",
    "GITHUB_RUN_ATTEMPT",
    "GITHUB_RUN_ID",
    "GITHUB_SERVER_URL",
    "RUNNER_ENVIRONMENT",
    "RUNNER_OS",
    "RUNNER_ARCH",
    "ImageVersion",
    "FLITZ_EXPECTED_HEAD",
)
CURRENT_PHASE = "runtime"


def phase(s):
    global CURRENT_PHASE
    host_need(
        s in ("runtime", "provider", "source", "tools", "checkout", "listing", "sizes", "bodies", "reconcile", "final")
    )
    CURRENT_PHASE = s


def public_context(env, event):
    # Pure validation of the *actual* event file by main, not a way to mint
    # a real provider receipt from a synthetic test.
    host_need(
        type(env) is dict
        and set(env) == set(FIELD_NAMES)
        and all(type(v) is str and len(v) <= 4096 for v in env.values())
    )
    repo = env["GITHUB_REPOSITORY"]
    host_need(repo in REPOS and env["GITHUB_REPOSITORY_OWNER"] == "strmt7")
    host_need(
        env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env["ImageVersion"] == IMAGE
    )
    host_need(re.fullmatch(r"[0-9]{8}\.[0-9]{1,6}\.[0-9]{1,6}", env["ImageVersion"]) is not None)
    host_need(
        datetime.datetime.strptime(env["ImageVersion"][:8], "%Y%m%d").strftime("%Y%m%d") == env["ImageVersion"][:8]
    )
    head = env["GITHUB_SHA"]
    n = 40 if REPOS[repo] == "sha1" else 64
    host_need(
        re.fullmatch(r"[0-9a-f]{" + str(n) + r"}", head) is not None
        and head != "0" * n
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
    )
    host_need(type(event) is dict and type(event.get("repository")) is dict)
    r = event["repository"]
    host_need(
        r.get("full_name") == repo
        and r.get("private") is False
        and r.get("fork") is False
        and r.get("default_branch") == "main"
    )
    name = env["GITHUB_EVENT_NAME"]
    host_need(name in ("push", "workflow_dispatch"))
    if name == "push":
        host_need(
            event.get("ref") == "refs/heads/main"
            and event.get("after") == head
            and event.get("forced") is False
            and event.get("deleted") is False
            and env["FLITZ_EXPECTED_HEAD"] == ""
        )
        expected = None
    else:
        host_need(
            event.get("ref") in ("main", "refs/heads/main")
            and type(event.get("inputs")) is dict
            and set(event["inputs"]) == {"expected_head"}
            and event["inputs"]["expected_head"] == env["FLITZ_EXPECTED_HEAD"] == head
        )
        expected = head
    return {
        "repository": repo,
        "public": True,
        "ref": "refs/heads/main",
        "head": head,
        "workflowSha": head,
        "event": name,
        "attempt": 1,
        "expectedHead": expected,
        "forced": False,
        "deleted": False,
    }


def closed_git_argv(gitdir, workspace, fmt, head):
    # These are the only native Git operations. Exact trusted current commit,
    # explicit checkout, no shell, cloned repository or remote endpoint.
    host_need(
        type(gitdir) is str
        and type(workspace) is str
        and fmt in ("sha1", "sha256")
        and type(head) is str
        and re.fullmatch(r"[0-9a-f]{" + str(40 if fmt == "sha1" else 64) + r"}", head) is not None
        and head != "0" * len(head)
    )
    g = pathlib.PurePosixPath(gitdir)
    w = pathlib.PurePosixPath(workspace)
    host_need(
        g == w / ".git" and w.is_absolute() and ".." not in w.parts and "." not in w.parts and len(workspace) <= 4096
    )
    base = [str(GIT), "--git-dir=" + gitdir, "--work-tree=" + workspace, "--no-replace-objects", "--no-lazy-fetch"]
    return {
        "version": [str(GIT), "--version"],
        "format": base + ["rev-parse", "--show-object-format=storage"],
        "head": base + ["rev-parse", "--verify", "HEAD"],
        "top": base + ["rev-parse", "--show-toplevel"],
        "commit": base + ["cat-file", "commit", head],
        "listing": base + ["ls-tree", "-r", "-t", "-z", "--full-tree", head],
        "sizes": base + ["cat-file", "--batch-check"],
        "bodies": base + ["cat-file", "--batch"],
    }


def checkout_config(raw, repo, fmt):
    # This is the exact current checkout actor's small generated local config,
    # not a general Git config parser. Unknown, quoted, continued or included
    # entries HOLD before any Git process. No config value is printed.
    host_need(type(raw) is bytes and 0 < len(raw) <= 16384 and repo in REPOS and REPOS[repo] == fmt)
    s = raw.decode("ascii", "strict")
    host_need("\r" not in s and s.endswith("\n"))
    permitted = {
        "core": {
            "repositoryformatversion": {"1" if fmt == "sha256" else "0"},
            "filemode": {"true"},
            "bare": {"false"},
            "logallrefupdates": {"true"},
        },
        "extensions": {"objectformat": {"sha256"}} if fmt == "sha256" else {},
        'remote "origin"': {
            "url": {"https://github.com/" + repo, "https://github.com/" + repo + ".git"},
            "fetch": {"+refs/heads/*:refs/remotes/origin/*"},
        },
        "gc": {"auto": {"0"}},
        "advice": {"detachedhead": {"false"}},
    }
    section = None
    seen = {}
    for line in s.splitlines():
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1]
            host_need(section in permitted and section not in seen)
            seen[section] = {}
            continue
        host_need(section is not None)
        m = re.fullmatch(r"[ \t]+([A-Za-z][A-Za-z0-9]*)[ \t]*=[ \t]*([A-Za-z0-9:/+.*_-]+)", line)
        host_need(m is not None)
        key = m.group(1).lower()
        value = m.group(2)
        host_need(key in permitted[section] and key not in seen[section] and value in permitted[section][key])
        seen[section][key] = value
    host_need(
        "core" in seen
        and 'remote "origin"' in seen
        and set(seen["core"]) == set(permitted["core"])
        and set(seen['remote "origin"']) == {"url", "fetch"}
    )
    host_need(seen.get("gc") == {"auto": "0"})
    if fmt == "sha256":
        host_need(seen.get("extensions") == {"objectformat": "sha256"})
    else:
        host_need("extensions" not in seen)
    return {"core": True, "originPublic": True, "noIncludes": True, "credentialsInConfig": False, "format": fmt}


def clean_environment(home, tmp, tracking):
    host_need(
        type(home) is str
        and type(tmp) is str
        and home != tmp
        and home.startswith("/")
        and tmp.startswith("/")
        and type(tracking) is str
        and re.fullmatch(r"[A-Za-z0-9._-]{1,256}", tracking) is not None
    )
    return {
        "HOME": home,
        "TMPDIR": tmp,
        "PATH": "",
        "LC_ALL": "C",
        "LANG": "C",
        "RUNNER_TRACKING_ID": tracking,
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
        "GIT_OPTIONAL_LOCKS": "0",
        "GIT_ALLOW_PROTOCOL": "",
        "GIT_PROTOCOL_FROM_USER": "0",
    }


def decode_event(raw):
    host_need(type(raw) is bytes and 0 < len(raw) <= 2 * MIB)

    def unique(pairs):
        d = {}
        for k, v in pairs:
            host_need(k not in d)
            d[k] = v
        return d

    def nonfinite(_):
        raise ValueError("fixed event schema HOLD")

    return json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=unique, parse_constant=nonfinite)


CORE_PIN = (17471, "e5b42e9d781ad35b0fba3fa9285121875d368350692b5ec56867b19cefc4e668")


def host_need(ok):
    if not ok:
        raise ValueError("fixed native coverage observer HOLD")


# END FLITZ STATIC HOST_ADMISSION


def stamp(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def canon(p):
    host_need(p.is_absolute() and p.resolve(strict=True) == p and not p.is_symlink())


def stable(p, cap, want=None, data=False):
    canon(p)
    fd = os.open(p, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        host_need(stat.S_ISREG(a.st_mode) and a.st_nlink == 1 and 0 <= a.st_size <= cap)
        h = hashlib.sha256()
        n = 0
        out = bytearray()
        while True:
            b = f.read(MIB)
            if not b:
                break
            n += len(b)
            host_need(n <= a.st_size)
            h.update(b)
            if data:
                out.extend(b)
        z = os.fstat(f.fileno())
    c = p.lstat()
    host_need(stamp(a) == stamp(z) == stamp(c) and n == a.st_size)
    pin = (n, h.hexdigest())
    host_need(want is None or pin == tuple(want))
    return (bytes(out) if data else None), pin, stamp(a)


def private(p, b):
    with p.open("xb") as f:
        host_need(f.write(b) == len(b))
        f.flush()
        os.fsync(f.fileno())
    return stable(p, len(b), data=False)[1]


def write_json(p, value):
    return private(
        p, (json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    )


def static_section(raw, name):
    start = b"\n# BEGIN FLITZ STATIC " + name + b"\n"
    end = b"\n# END FLITZ STATIC " + name + b"\n"
    host_need(raw.count(start) == raw.count(end) == 1)
    first = raw.index(start) + len(start)
    last = raw.index(end)
    host_need(first <= last)
    body = raw[first : last + 1]
    # The qualified formatter adds exactly two layout line feeds before END.
    host_need(body.endswith(b"\n\n\n") and not body.endswith(b"\n\n\n\n"))
    return body[:-2]


def core_definitions(raw):
    boundary = b"\nFORMATS = "
    host_need(raw.count(boundary) == 1)
    return raw[raw.index(boundary) + 1 :]


def verify_static_core(actor, workspace, source_before):
    own, own_pin, own_stamp = stable(actor, 64 * MIB, data=True)
    donor, donor_pin, donor_stamp = stable(workspace / CORE, CORE_PIN[0], CORE_PIN, data=True)
    host_need(source_before[ACTOR] == (own_pin, own_stamp))
    host_need(source_before[CORE] == (donor_pin, donor_stamp))
    host_need(static_section(own, b"CORE") == core_definitions(donor))


def observer(work, records, tag, args, env, cap, stdin=None, small=False):
    host_need(re.fullmatch(r"[a-z0-9-]+", tag) is not None and len(records) < 20 and 0 <= cap <= 128 * MIB)
    out, err = work / (tag + ".stdout"), work / (tag + ".stderr")
    p = None
    rc = None
    why = None
    retired = False
    issues = []
    started = time.monotonic()
    pins = None
    input_before = None

    def child_setup():
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        resource.setrlimit(resource.RLIMIT_CPU, (60, 60))
        resource.setrlimit(resource.RLIMIT_AS, (2 * 1024**3, 2 * 1024**3))
        resource.setrlimit(resource.RLIMIT_FSIZE, (128 * MIB, 128 * MIB))

    def hold(reason):
        records.append(
            {
                "label": tag,
                "argv": args,
                "pid": None if p is None else p.pid,
                "rc": rc,
                "reason": reason,
                "issues": issues,
                "retired": retired,
                "stdout": "UNASSESSED",
                "stderr": "UNASSESSED",
            }
        )
        write_json(work / ("hold-" + tag + ".json"), records[-1])
        raise ValueError("native Git original child HOLD; no successor")

    try:
        with contextlib.ExitStack() as stack:
            if stdin is not None:
                _, ip, si = stable(stdin, 2 * MIB)
                input_before = (ip, si)
                inp = stack.enter_context(os.fdopen(os.open(stdin, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb"))
                if stamp(os.fstat(inp.fileno())) != si:
                    hold("stdin-fd-custody")
            else:
                inp = subprocess.DEVNULL
            of = stack.enter_context(out.open("xb"))
            ef = stack.enter_context(err.open("xb"))
            initial = [os.fstat(x.fileno()) for x in (of, ef)]
            try:
                p = subprocess.Popen(
                    args,
                    cwd=work,
                    env=env,
                    stdin=inp,
                    stdout=of,
                    stderr=ef,
                    close_fds=True,
                    start_new_session=True,
                    preexec_fn=child_setup,
                )
            except (OSError, ValueError, subprocess.SubprocessError) as e:
                why = "launch-unconfirmed"
                issues.append(type(e).__name__)
            if p is not None:
                while True:
                    try:
                        rc = p.wait(timeout=0.25)
                        break
                    except subprocess.TimeoutExpired:
                        try:
                            if (
                                time.monotonic() - started <= 90
                                and out.stat().st_size <= cap
                                and err.stat().st_size <= 65536
                            ):
                                continue
                            why = "time-or-stream-cap"
                        except OSError as e:
                            why = "stream-observation-unconfirmed"
                            issues.append(type(e).__name__)
                    except (OSError, ValueError, subprocess.SubprocessError) as e:
                        why = "wait-unconfirmed"
                        issues.append(type(e).__name__)
                    try:
                        rc = p.poll()
                    except (OSError, ValueError, subprocess.SubprocessError) as e:
                        rc = None
                        issues.append("poll:" + type(e).__name__)
                    else:
                        if rc is None:
                            try:
                                os.killpg(p.pid, signal.SIGKILL)
                            except ProcessLookupError:
                                issues.append("original-group-absent")
                            except OSError as e:
                                issues.append("signal:" + type(e).__name__)
                            try:
                                rc = p.wait(timeout=10)
                            except (OSError, ValueError, subprocess.SubprocessError) as e:
                                rc = None
                                issues.append("retirement:" + type(e).__name__)
                    break
                if type(rc) is int:
                    try:
                        os.killpg(p.pid, 0)
                    except ProcessLookupError:
                        retired = True
                    except OSError as e:
                        issues.append("group-query:" + type(e).__name__)
                    else:
                        issues.append("group-still-present")
            if why is not None or not retired or type(rc) is not int or issues:
                hold(why or "retirement-unconfirmed")
            last = [os.fstat(x.fileno()) for x in (of, ef)]
            if not (
                all(stat.S_ISREG(x.st_mode) for x in last)
                and len({(x.st_dev, x.st_ino) for x in last}) == 2
                and all((a.st_dev, a.st_ino) == (b.st_dev, b.st_ino) for a, b in zip(initial, last, strict=True))
            ):
                hold("retired-fd-custody")
            if stdin is not None and stamp(os.fstat(inp.fileno())) != input_before[1]:
                hold("retired-stdin-fd-custody")
            pins = [stamp(x) for x in last]
    except (OSError, subprocess.SubprocessError) as e:
        issues.append(type(e).__name__)
        hold(why or "fd-custody")
    if pins is None:
        hold("fd-custody")
    try:
        ob, oi, os_ = stable(out, cap, data=small)
        eb, ei, es = stable(err, 65536, data=True)
        host_need([os_, es] == pins)
        if stdin is not None:
            _, ip, si = stable(stdin, 2 * MIB, input_before[0])
            host_need((ip, si) == input_before)
    except (OSError, ValueError) as e:
        issues.append(type(e).__name__)
        hold("retired-stream-custody")
    row = {
        "label": tag,
        "argv": args,
        "pid": p.pid,
        "rc": rc,
        "reason": "natural",
        "issues": [],
        "retired": True,
        "stdout": oi,
        "stderr": ei,
        "stdoutStamp": os_,
        "stderrStamp": es,
        "stdin": None if stdin is None else input_before[0],
    }
    records.append(row)
    write_json(work / ("receipt-" + tag + ".json"), row)
    host_need(rc == 0 and eb == b"")
    return ob, out, oi


def read_objects(module, fmt, expected, body_path, body_pin):
    # Pre-admitted exact advertised sizes and order; never read more than the
    # already retired private capture. Native hash checked by pure core.
    canon(body_path)
    a = body_path.lstat()
    host_need(stat.S_ISREG(a.st_mode) and a.st_size == body_pin[0])
    f = os.fdopen(os.open(body_path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb")
    if stamp(os.fstat(f.fileno())) != stamp(a):
        f.close()
        raise ValueError("retired batch input HOLD")
    seen = []
    all_done = False

    def reader(h):
        k = len(seen)
        host_need(k < len(expected) and expected[k][0] == h)
        size = expected[k][1]
        header = (h + " blob " + str(size) + "\n").encode("ascii")
        host_need(f.read(len(header)) == header)
        seen.append(h)

        def chunks():
            remain = size
            while remain:
                n = min(MIB, remain)
                b = f.read(n)
                host_need(len(b) == n)
                remain -= n
                yield b
            host_need(f.read(1) == b"\n")

        return size, chunks()

    def finish():
        nonlocal all_done
        host_need(
            seen == [x[0] for x in expected]
            and f.read(1) == b""
            and stamp(os.fstat(f.fileno())) == stamp(a)
            and stamp(body_path.lstat()) == stamp(a)
        )
        f.close()
        stable(body_path, body_pin[0], body_pin)
        all_done = True

    return reader, finish, f


STATIC_CORE = types.SimpleNamespace(
    snapshot_admission=snapshot_admission,
    commit_tree=commit_tree,
    MAX_ROSTER_BYTES=MAX_ROSTER_BYTES,
    parse_listing=parse_listing,
    verify_native_trees=verify_native_trees,
    MAX_ROWS=MAX_ROWS,
    oid=oid,
    MAX_BLOB=MAX_BLOB,
    MAX_UNIQUE_BYTES=MAX_UNIQUE_BYTES,
    census=census,
    native=native,
    coverage=coverage,
    public_census=public_census,
)


def main():
    phase("runtime")
    host_need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
        and sys.version_info[:3] == PYTHON_VERSION
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and os.geteuid() != 0
        and len(sys.argv) == 1
        and pathlib.Path("/proc/self/exe").resolve(strict=True) == PYTHON
    )
    phase("provider")
    e = {k: os.environ.get(k, "") for k in FIELD_NAMES}
    workspace = pathlib.Path(os.environ["GITHUB_WORKSPACE"])
    temporary = pathlib.Path(os.environ["RUNNER_TEMP"])
    event_path = pathlib.Path(os.environ["GITHUB_EVENT_PATH"])
    for q in (workspace, temporary, event_path):
        canon(q)
    host_need(
        workspace.is_dir()
        and temporary.is_dir()
        and not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and event_path.is_relative_to(temporary)
        and workspace.stat().st_uid == os.geteuid()
    )
    event_raw, event_pin, event_stamp = stable(event_path, 2 * MIB, data=True)
    event = public_context(e, decode_event(event_raw))
    repo = event["repository"]
    fmt = REPOS[repo]
    head = event["head"]
    phase("source")
    actor = pathlib.Path(__file__).absolute()
    host_need(actor == workspace / ACTOR and actor.resolve(strict=True) == actor)
    source_before = {p: stable(workspace / p, 64 * MIB)[1:] for p in SOURCE_ROLES}
    verify_static_core(actor, workspace, source_before)
    module = STATIC_CORE
    host_need(module.snapshot_admission(event)["head"] == head)
    phase("tools")
    protected = {str(x): stable(x, pin[0], pin)[2] for x, pin in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN))}
    host_need(
        all(x.stat().st_uid == 0 and not x.stat().st_mode & 0o022 and not os.access(x, os.W_OK) for x in (GIT, PYTHON))
    )
    phase("checkout")
    gitdir = workspace / ".git"
    canon(gitdir)
    host_need(gitdir.is_dir() and gitdir.stat().st_uid == os.geteuid())
    host_need(
        not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        )
    )
    config_raw, config_pin, config_stamp = stable(gitdir / "config", 16384, data=True)
    config_shape = checkout_config(config_raw, repo, fmt)
    commands = closed_git_argv(str(gitdir), str(workspace), fmt, head)
    host_need(os.statvfs(temporary).f_bavail * os.statvfs(temporary).f_frsize >= RESERVE + MAX_CAPTURE + 16 * MIB)
    os.umask(0o077)
    work = temporary / ("flitz-native-source-receipt-" + e["GITHUB_RUN_ID"])
    host_need(not os.path.lexists(work))
    work.mkdir(mode=0o700)
    home = work / "home"
    home.mkdir(mode=0o700)
    tmp = work / "tmp"
    tmp.mkdir(mode=0o700)
    env = clean_environment(str(home), str(tmp), os.environ["RUNNER_TRACKING_ID"])
    records = []

    def run(label, which, cap, stdin=None, small=True):
        return observer(work, records, label, commands[which], env, cap, stdin, small)

    host_need(run("git-version", "version", 256)[0] == ("git version " + GIT_VERSION + "\n").encode())

    def checkout(which):
        host_need(run(which + "-format", "format", 32)[0] == fmt.encode() + b"\n")
        host_need(run(which + "-head", "head", 128)[0] == head.encode() + b"\n")
        host_need(run(which + "-top", "top", 4096)[0] == str(workspace).encode() + b"\n")

    checkout("before")
    phase("listing")
    commit = run("commit", "commit", 2 * MIB)[0]
    tree = module.commit_tree(fmt, head, commit)
    listing = run("listing", "listing", module.MAX_ROSTER_BYTES)[0]
    rows = module.parse_listing(fmt, listing)
    module.verify_native_trees(fmt, tree, rows)
    ids = list(dict.fromkeys(h for _, (_, kind, h) in sorted(rows.items()) if kind == b"blob"))
    host_need(0 < len(ids) <= module.MAX_ROWS and all(module.oid(fmt, h) for h in ids))
    raw = b"".join(h.encode() + b"\n" for h in ids)
    request = work / "objects.stdin"
    request_pin = private(request, raw)
    phase("sizes")
    check = run("batch-check", "sizes", 2 * MIB, request)[0]
    expected = []
    lines = check.splitlines()
    host_need(len(lines) == len(ids) and check.endswith(b"\n"))
    for h, line in zip(ids, lines, strict=True):
        match = re.fullmatch(re.escape(h.encode()) + b" blob (0|[1-9][0-9]{0,8})", line)
        host_need(match is not None)
        n = int(match.group(1))
        host_need(n <= module.MAX_BLOB)
        expected.append((h, n))
    total = sum(n for _, n in expected)
    host_need(0 <= total <= MAX_PAYLOAD and total <= module.MAX_UNIQUE_BYTES)
    extent = sum(len((h + " blob " + str(n) + "\n").encode()) + n + 1 for h, n in expected)
    host_need(
        extent <= MAX_CAPTURE
        and os.statvfs(temporary).f_bavail * os.statvfs(temporary).f_frsize >= RESERVE + extent + 8 * MIB
    )
    phase("bodies")
    _, bodypath, bodypin = run("batch", "bodies", extent, request, False)
    host_need(bodypin[0] == extent and stable(request, len(raw), request_pin, True)[0] == raw)
    reader, finish, f = read_objects(module, fmt, expected, bodypath, bodypin)
    try:
        census = module.census(event, commit, listing, reader)
        finish()
    finally:
        if not f.closed:
            f.close()
    phase("reconcile")
    host_need(
        census["head"] == head
        and census["tree"] == tree
        and census["uniqueBlobs"] == len(ids)
        and census["uniqueBytes"] == total
    )
    mat = {x["path"]: x for x in census["rows"]}
    for p in SOURCE_ROLES:
        b, pi, st = stable(workspace / p, 64 * MIB, data=True)
        x = mat[p]
        host_need(
            x["mode"] == "100644"
            and (x["bytes"], x["sha256"]) == pi
            and module.native(fmt, "blob", b) == x["native"]
            and source_before[p] == (pi, st)
        )
    coverage = module.coverage(census, None)
    host_need(
        coverage["state"] == "UNASSESSED_NOT_ENROLLED"
        and coverage["findings"] is None
        and coverage["repositoryCoverage"] == "UNASSESSED"
        and coverage["uploadAuthorized"] is False
    )
    checkout("after")
    phase("final")
    host_need(
        len(records) == 11
        and all(stable(x, pin[0], pin)[2] == protected[str(x)] for x, pin in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN)))
    )
    host_need(
        stable(event_path, len(event_raw), event_pin, True)[2] == event_stamp
        and event_raw == stable(event_path, len(event_raw), event_pin, True)[0]
    )
    host_need(public_context({k: os.environ.get(k, "") for k in FIELD_NAMES}, decode_event(event_raw)) == event)
    host_need(
        not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        )
    )
    config_last, last_pin, last_stamp = stable(gitdir / "config", 16384, config_pin, True)
    host_need(
        config_last == config_raw
        and last_pin == config_pin
        and last_stamp == config_stamp
        and checkout_config(config_last, repo, fmt) == config_shape
    )
    host_need(
        all(stable(workspace / p, 64 * MIB)[1:] == source_before[p] for p in SOURCE_ROLES)
        and not list(home.iterdir())
        and not list(tmp.iterdir())
    )
    verify_static_core(actor, workspace, source_before)
    provider = {
        "origin": "HOSTED_CURRENT_EVENT",
        "provider": "github-hosted",
        "os": "Linux",
        "arch": "X64",
        "image": IMAGE,
        "git": GIT_VERSION,
        "python": ".".join(str(x) for x in PYTHON_VERSION),
        "run": e["GITHUB_RUN_ID"],
        "attempt": 1,
        "event": event["event"],
        "workflowSha": head,
        "kernelEgress": "UNASSESSED",
        "gitTransportRequested": "NO",
    }
    write_json(work / "native-private-census.json", census)
    write_json(work / "coverage-private-status.json", coverage)
    write_json(
        work / "observer-private-receipt.json",
        {
            "provider": provider,
            "eventEvidence": {"bytes": event_pin[0], "sha256": event_pin[1]},
            "eventAdmission": event,
            "checkoutConfig": {"identity": config_pin, "shape": config_shape},
            "source": source_before,
            "tools": {str(x): pin for x, pin in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN))},
            "children": records,
            "census": module.public_census(census),
            "coverage": coverage,
            "scanner": "NO",
            "upload": "NO",
        },
    )
    aggregate = module.public_census(census) | {
        "sourceOrigin": "HOSTED_CURRENT_EVENT",
        "provider": provider,
        "coverageState": coverage["state"],
        "findings": None,
    }
    print(json.dumps(aggregate, sort_keys=True, separators=(",", ":")), flush=True)
    print(
        "FLITZ_NATIVE_HOSTED_SOURCE_RECEIPT_R1 state=OBSERVED_CURRENT_EVENT children=11 "
        "source=COMPLETE_EXACT_HEAD analyzer=UNASSESSED scanner=NO upload=NO",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(
            "FLITZ_NATIVE_HOSTED_SOURCE_RECEIPT_R1 state=HOLD phase="
            + CURRENT_PHASE
            + " analyzer=UNASSESSED scanner=NO upload=NO",
            flush=True,
        )
        raise SystemExit(78) from None
