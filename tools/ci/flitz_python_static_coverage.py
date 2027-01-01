"""Same-public-event full tracked Python static denominator; separate OIDC uploader validates exact artifact.
This producer never runs target source or tests. Static zero is not measured coverage. No kernel sandbox claim.
"""

import __future__

import base64
import csv
import datetime
import hashlib
import importlib
import io
import json
import os
import pathlib
import re
import resource
import stat
import subprocess
import sys
import tempfile
import time
import types
import urllib.request
import zipfile
from pathlib import Path

# Fixed first-party modules, exact current checkout source identities are joined by the owner.
HERE = Path(__file__).resolve().parent
STDLIB_PRELOADED = (
    __future__,
    base64,
    csv,
    datetime,
    hashlib,
    importlib,
    io,
    json,
    os,
    pathlib,
    re,
    resource,
    stat,
    subprocess,
    sys,
    tempfile,
    time,
    types,
    urllib.request,
    zipfile,
)
if str(HERE) in sys.path or any(sys.modules.get(m.__name__) is not m for m in STDLIB_PRELOADED):
    raise RuntimeError("static-stock-preload")
stock_path = tuple(sys.path)
sys.path.insert(0, str(HERE))
try:
    import flitz_python_static_analyzer as analyzer
    import flitz_python_static_wheel as tool
finally:
    if sys.path.pop(0) != str(HERE) or tuple(sys.path) != stock_path:
        raise RuntimeError("static-helper-path-retirement")
if (
    analyzer.__file__ != str(HERE / "flitz_python_static_analyzer.py")
    or tool.__file__ != str(HERE / "flitz_python_static_wheel.py")
    or any(sys.modules.get(m.__name__) is not m for m in STDLIB_PRELOADED)
):
    raise RuntimeError("static-helper-origin")
need = analyzer.need
wire = analyzer.wire
pin = analyzer.blob_pin
MAX = 16 * 1024 * 1024
TN = "TN:flitz-python-standard-observed-branches"
REPOSITORIES = {"FlitzSound": "1496313846", "FlitzFS": "1449269445", "FlitzRAM": "1519938174", "FlitzZip": "1269047288"}
MANIFEST = "tools/ci/flitz_python_static_roles.json"
PRODUCER_STOCK = {
    "/usr/bin/python3.14": "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd",
    "/usr/bin/git": "8fb7c4c2a0e5ec847626098c2a375ff01d6a9e5f81352e3ae56f30b41ec850cd",
    "/usr/bin/gh": "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba",
}
TOOL = {
    "name": "coverage.py",
    "version": "7.18.1",
    "wheel_bytes": 222806,
    "wheel_sha256": "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610",
    "python": "CPython 3.14.4",
    "branch_semantics": "COVERAGE_7_18_1_REPORTER_TRANSLATED_ARCS",
}


def bounded_lines(values, maximum):
    need(
        type(maximum) is int
        and maximum >= 0
        and type(values) is list
        and all(type(n) is int and 0 < n <= maximum for n in values)
        and values == sorted(set(values))
    )
    return set(values)


def bounded_arcs(values, maximum):
    need(
        type(maximum) is int
        and maximum >= 0
        and type(values) is list
        and all(
            type(a) is list
            and len(a) == 2
            and type(a[0]) is int
            and 0 < a[0] <= maximum
            and type(a[1]) is int
            and a[1] != 0
            and -maximum <= a[1] <= maximum
            for a in values
        )
    )
    pairs = {tuple(a) for a in values}
    need(values == [list(a) for a in sorted(pairs)])
    return pairs


def bounds_controls():
    need(bounded_lines([1], 1) == {1} and bounded_lines([2], 2) == {2})
    need(bounded_arcs([[2, -2], [2, 1]], 2) == {(2, -2), (2, 1)})
    for func, values, maximum in (
        (bounded_lines, [2], 1),
        (bounded_lines, [1], False),
        (bounded_lines, [1, 1], 1),
        (bounded_lines, [2, 1], 2),
        (bounded_arcs, [[2, -2]], 1),
        (bounded_arcs, [[1, 0]], 1),
        (bounded_arcs, [[1, True]], 1),
        (bounded_arcs, [[1, -2]], 1),
    ):
        try:
            func(values, maximum)
        except ValueError:
            continue
        raise ValueError("invented-bound-false-accept")
    return 10


def verify_report(doc, result):
    need(
        type(result) is dict
        and set(result)
        == {
            "schema",
            "repo",
            "head",
            "tree",
            "scope",
            "authority_sha256",
            "native_pin4",
            "tool",
            "files",
            "metadata_only",
            "complete_classified_tracked_python_inventory",
            "complete_maintained_test_python_static_mapping",
            "complete_all_tracked_python_static_mapping",
            "tracked_python_roles",
            "mapped_maintained_test_roles",
            "metadata_only_nonmaintained_roles",
            "neutral_only_controls",
            "source_execution",
            "source_import",
            "test_execution",
            "profile",
            "provider",
            "native_scope",
            "whole_project_coverage",
            "totals",
        }
    )
    need(
        result["schema"] == "flitz-hosted-python-static-denominator-observed-v1"
        and all(result[k] == doc[k] for k in ("repo", "head", "tree", "scope", "native_pin4", "tool", "metadata_only"))
        and result["authority_sha256"] == hashlib.sha256(wire(doc)).hexdigest()
        and result["complete_classified_tracked_python_inventory"] is True
        and result["complete_maintained_test_python_static_mapping"] is True
        and result["complete_all_tracked_python_static_mapping"] is (not doc["metadata_only"])
        and type(result["tracked_python_roles"])
        is type(result["mapped_maintained_test_roles"])
        is type(result["metadata_only_nonmaintained_roles"])
        is int
        and result["tracked_python_roles"] == len(doc["roles"]) + len(doc["metadata_only"])
        and result["mapped_maintained_test_roles"] == len(doc["roles"])
        and result["metadata_only_nonmaintained_roles"] == len(doc["metadata_only"])
        and type(result["neutral_only_controls"]) is int
        and result["neutral_only_controls"] == (22 if doc["scope"] == "INVENTED_NEUTRAL" else 0)
        and all(
            result[k] is False
            for k in (
                "source_execution",
                "source_import",
                "test_execution",
                "profile",
                "provider",
                "native_scope",
                "whole_project_coverage",
            )
        )
    )
    need(type(result["files"]) is list and len(result["files"]) == len(doc["roles"]))
    for row, role in zip(result["files"], doc["roles"], strict=True):
        need(
            type(row) is dict
            and set(row)
            == {
                "path",
                "class",
                "pin4",
                "physical_lines",
                "state",
                "statements",
                "possible_branch_arcs",
                "reporter_no_branch",
                "reporter_exempt_at_empty_data",
                "observed_statement_hits",
                "observed_branch_arcs",
                "trace_measured",
            }
            and all(wire(row[k]) == wire(role[k]) for k in ("path", "class", "pin4", "physical_lines"))
            and row["trace_measured"] is False
            and row["observed_statement_hits"] == row["observed_branch_arcs"] == []
        )
        maximum = role["physical_lines"]
        statements = bounded_lines(row["statements"], maximum)
        poss = bounded_arcs(row["possible_branch_arcs"], maximum)
        nonbranch = bounded_lines(row["reporter_no_branch"], maximum)
        exempt = bounded_arcs(row["reporter_exempt_at_empty_data"], maximum)
        need(
            row["state"] == ("MAPPED_STATIC" if statements else "NO_EXECUTABLE_STATEMENTS")
            and exempt <= poss
            and all(a in statements for a, b in poss)
            and all(a in nonbranch for a, b in exempt)
        )
    totals = {}
    for kind in ("maintained", "test"):
        rows = [r for r in result["files"] if r["class"] == kind]
        totals[kind] = {
            "roles": len(rows),
            "mapped_roles": sum(r["state"] == "MAPPED_STATIC" for r in rows),
            "no_executable_roles": sum(r["state"] == "NO_EXECUTABLE_STATEMENTS" for r in rows),
            "statements": sum(len(r["statements"]) for r in rows),
            "possible_branch_arcs": sum(len(r["possible_branch_arcs"]) for r in rows),
            "reporter_exempt_at_empty_data": sum(len(r["reporter_exempt_at_empty_data"]) for r in rows),
            "observed_statement_hits": 0,
            "observed_branch_arcs": 0,
        }
    need(wire(result["totals"]) == wire(totals))
    return totals


def file_path(path):
    if type(path) is not str or not path.isascii() or not 1 <= len(path) <= 1024 or path.strip() != path:
        return False
    parts = path.split("/")
    return (
        len(parts) <= 16
        and path.endswith(".py")
        and all(
            0 < len(p) <= 255
            and p not in (".", "..")
            and p.lower() != ".git"
            and p[-1] not in (" ", ".")
            and all(32 <= ord(c) <= 126 and c not in "\\:" for c in p)
            for p in parts
        )
    )


def canonical_lcov(rows, observed=None):
    need(type(rows) is list and rows and [r["path"] for r in rows] == sorted({r["path"] for r in rows}))
    need(observed is None or type(observed) is dict and set(observed) == {r["path"] for r in rows})
    pieces = []
    extent = 0

    def emit(line):
        nonlocal extent
        b = (line + "\n").encode("ascii")
        extent += len(b)
        need(extent <= MAX)
        pieces.append(b)

    for r in rows:
        path = r["path"]
        need(file_path(path))
        statements = r["statements"]
        arcs = [tuple(a) for a in r["possible_branch_arcs"]]
        h = set() if observed is None else set(observed[path]["hit"])
        o = set() if observed is None else {tuple(a) for a in observed[path]["arcs"]}
        need(h <= set(statements) and o <= set(arcs) and {a for a, _ in o} <= h)
        origins = {a for a, _ in o}
        positions = {}
        emit(TN)
        emit("SF:" + path)
        for line in statements:
            emit(f"DA:{line},{int(line in h)}")
        emit(f"LF:{len(statements)}")
        emit(f"LH:{len(h)}")
        for a, b in arcs:
            ordinal = positions.get(a, 0)
            positions[a] = ordinal + 1
            taken = "1" if (a, b) in o else "0" if a in origins else "-"
            emit(f"BRDA:{a},0,{ordinal},{taken}")
        emit(f"BRF:{len(arcs)}")
        emit(f"BRH:{len(o)}")
        emit("end_of_record")
    raw = b"".join(pieces)
    need(len(raw) == extent and extent > 0)
    return raw


def verify_lcov(rows, raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX and raw.endswith(b"\n") and b"\r" not in raw)
    # Strict exact common renderer grammar, complete roster, no extra records.
    lines = iter(raw.decode("ascii").splitlines())
    observed = {}
    effects = {}

    def take(expect):
        need(next(lines, None) == expect)

    for r in rows:
        path = r["path"]
        take(TN)
        take("SF:" + path)
        h = set()
        o = set()
        by_origin = {}
        pos = {}
        for line in r["statements"]:
            value = next(lines, None)
            need(value in (f"DA:{line},0", f"DA:{line},1"))
            if value.endswith(",1"):
                h.add(line)
        take(f"LF:{len(r['statements'])}")
        take(f"LH:{len(h)}")
        for a, b in r["possible_branch_arcs"]:
            i = pos.get(a, 0)
            pos[a] = i + 1
            prefix = f"BRDA:{a},0,{i},"
            value = next(lines, None)
            need(type(value) is str and value in (prefix + "1", prefix + "0", prefix + "-"))
            taken = value[-1]
            by_origin.setdefault(a, []).append(taken)
            if taken == "1":
                o.add((a, b))
        take(f"BRF:{len(r['possible_branch_arcs'])}")
        take(f"BRH:{len(o)}")
        take("end_of_record")
        need({a for a, b in o} <= h)
        for items in by_origin.values():
            need(all(v in ("0", "1") for v in items) if "1" in items else all(v == "-" for v in items))
        statuses = []
        for line in r["statements"]:
            if line in by_origin:
                v = by_origin[line]
                state = 0 if all(x == "1" for x in v) else 2 if "1" in v else 1
            else:
                state = 0 if line in h else 1
            statuses.append([line, state])
        observed[path] = {"hit": sorted(h), "arcs": [list(x) for x in sorted(o)]}
        effects[path] = statuses
    need(next(lines, None) is None and canonical_lcov(rows, observed) == raw)
    return observed, effects


NEUTRAL_SOURCE = {
    "comment_only.py": b"# No executable code.\n",
    "nested/never.py": b"def never(x):\n    if x:\n        return 1\n    return 0\n",
    "sample.py": (
        b"def choose(x):\n    if (\n        x > 0\n        and x < 5\n    ):\n        return 3\n    return 7\n"
        b"\ndef collect(flag):\n    return (\n        10 if flag\n        else 20\n    )\n"
    ),
    "tests/test_only.py": b"assert True\n",
    "trap.py": b'raise AssertionError("This source must never execute")\n',
}
NEUTRAL_NATIVE = (
    b"100644 blob 02ebc9c76d6c4d3e8024d1f3ba22be1c759c7b89\tcomment_only.py\x00"
    b"040000 tree 635aaaaa69490f01ff132236257ac5768a979b08\tnested\x00"
    b"100644 blob 72a0590a660bdf2af46f760b4b4018e54d0b96fa\tnested/never.py\x00"
    b"100644 blob 31690fd7d76ef1426c9acc61a6d254b6d335034a\tsample.py\x00"
    b"040000 tree 8ffdff88e48db23d4268d49f5437c57f52754888\ttests\x00"
    b"100644 blob f8cc332ed6e82f0271db0e36791c85d4d56133f0\ttests/test_only.py\x00"
    b"100644 blob d1c0a63f333266427fc8d53c69ec450b6e06ad05\ttrap.py\x00"
)
NEUTRAL_AUTHORITY = {
    "authority_kind": "INVENTED_NEUTRAL_ONLY",
    "head": "0000000000000000000000000000000000000000",
    "metadata_only": [],
    "native_pin4": [
        453,
        "7a12c35c2cb7767dae9bd6a4f93e640a4977a60eaa6939dc0975c5a29e6f03e3",
        "4a3c26e69323c2ce04e0c11e172d0652cdca28a6",
        "c6f8527e1cbfb5d3ec24a40afd1c1f777555ee18c525d263605847fd3395b6df",
    ],
    "repo": "FlitzSound",
    "roles": [
        {
            "class": "maintained",
            "path": "comment_only.py",
            "physical_lines": 1,
            "pin4": [
                22,
                "8e9554dfd38c6a892b5fb06797d594fff46640d1aa0922ff0017d52d2c7e8abb",
                "02ebc9c76d6c4d3e8024d1f3ba22be1c759c7b89",
                "79d34b44e79814e92812740d5a66c0a742f6d2daf5582b7b33d5b82d6be456f3",
            ],
        },
        {
            "class": "maintained",
            "path": "nested/never.py",
            "physical_lines": 4,
            "pin4": [
                54,
                "32ff8367d8621914f34385ba921020f9bcc6f6c3fc0a32875c0b95f710abbde3",
                "72a0590a660bdf2af46f760b4b4018e54d0b96fa",
                "b0d936b7bfe8bea566d23bdaf57a447690da47ad38fcaef2669a61b7c9a9484f",
            ],
        },
        {
            "class": "maintained",
            "path": "sample.py",
            "physical_lines": 13,
            "pin4": [
                167,
                "54cf7b7c0edf8e222061a5ae3afa94a13bde312901f77b0a5f62b8d8039b0e17",
                "31690fd7d76ef1426c9acc61a6d254b6d335034a",
                "16ccf7fb57470dd598a7da87928d42c0da15907200648b392842ee61ca52c4e9",
            ],
        },
        {
            "class": "test",
            "path": "tests/test_only.py",
            "physical_lines": 1,
            "pin4": [
                12,
                "03481a56daf9beb1a49e467a3e3ccd654ea68771567825a9745662410dc8a94c",
                "f8cc332ed6e82f0271db0e36791c85d4d56133f0",
                "4ff26cbf7b2946c60c9dbffb00674e5fa3c9d83238904d7bc37c23257447ec1d",
            ],
        },
        {
            "class": "maintained",
            "path": "trap.py",
            "physical_lines": 1,
            "pin4": [
                55,
                "3fa92dbd5653a89617a885ac56f79f0181cb0e7f62700dd60d4e9ec726d547e1",
                "d1c0a63f333266427fc8d53c69ec450b6e06ad05",
                "70e08fbdfb6f7ccacf38f3c18aebc91148e63d6e7f911ebfde8fa6257e6fed30",
            ],
        },
    ],
    "schema": "flitz-hosted-python-static-denominator-authority-v1",
    "scope": "INVENTED_NEUTRAL",
    "tool": {
        "branch_semantics": "COVERAGE_7_18_1_REPORTER_TRANSLATED_ARCS",
        "name": "coverage.py",
        "python": "CPython 3.14.4",
        "version": "7.18.1",
        "wheel_bytes": 222806,
        "wheel_sha256": "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610",
    },
    "tree": "adfc9cec0b4b0e0756422d567b931e1811201400",
}

PHASE = "PRE_ENTRY"


def owned(path, cap=MAX):
    need(isinstance(path, Path))
    need(path.is_absolute())
    before = analyzer.ancestors(path)
    s = path.lstat()
    m = tool.identity(s)
    need(
        stat.S_ISREG(s.st_mode)
        and s.st_nlink == 1
        and s.st_uid == os.geteuid()
        and not s.st_mode & 0o022
        and 0 <= s.st_size <= cap
        and path.resolve(strict=True) == path
        and analyzer.ancestors(path) == before
    )
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    try:
        need(tool.identity(os.fstat(fd)) == m == tool.identity(path.lstat()))
        raw = os.pread(fd, m[6] + 1, 0)
        need(
            len(raw) == m[6]
            and os.pread(fd, m[6] + 1, 0) == raw
            and os.pread(fd, 1, m[6]) == b""
            and tool.identity(os.fstat(fd)) == m == tool.identity(path.lstat())
            and analyzer.ancestors(path) == before
        )
    finally:
        os.close(fd)
    need(tool.identity(path.lstat()) == m and analyzer.ancestors(path) == before)
    return raw


IMAGE_OS_ENV = "ImageOS"
IMAGE_VERSION_ENV = "ImageVersion"


def event(mode):
    need(sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1 and sys.flags.optimize == 0)
    need(
        os.environ.get("GITHUB_ACTIONS") == "true"
        and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and os.environ.get("GITHUB_EVENT_NAME") == "push"
        and os.environ.get("GITHUB_REF") == "refs/heads/main"
        and os.environ.get("GITHUB_RUN_ATTEMPT") == "1"
    )
    need(not any(k in os.environ for k in ("GITHUB_TOKEN", "GH_TOKEN", "CODECOV_TOKEN")))
    repo = os.environ.get("GITHUB_REPOSITORY", "").removeprefix("strmt7/")
    need(
        repo in REPOSITORIES
        and os.environ.get("GITHUB_REPOSITORY") == "strmt7/" + repo
        and os.environ.get("GITHUB_REPOSITORY_ID") == REPOSITORIES[repo]
        and os.environ.get("GITHUB_REPOSITORY_OWNER_ID") == "28989754"
    )
    head = os.environ.get("GITHUB_SHA", "")
    run = os.environ.get("GITHUB_RUN_ID", "")
    need(
        re.fullmatch(r"[0-9a-f]{40}", head)
        and os.environ.get("GITHUB_WORKFLOW_SHA") == head
        and re.fullmatch(r"[1-9][0-9]{0,20}", run)
    )
    raw = owned(Path(os.environ["GITHUB_EVENT_PATH"]), 1024 * 1024)
    j = tool.strict_json(raw)
    need(
        j["after"] == head
        and j["ref"] == "refs/heads/main"
        and j["forced"] is False
        and j["repository"]["private"] is False
        and j["repository"]["full_name"] == "strmt7/" + repo
        and type(j["repository"]["id"]) is int
        and str(j["repository"]["id"]) == REPOSITORIES[repo]
        and j["repository"]["owner"]["id"] == 28989754
    )
    workspace = Path(os.environ["GITHUB_WORKSPACE"])
    temp = Path(os.environ["RUNNER_TEMP"])
    need(
        workspace.is_absolute()
        and workspace.resolve() == workspace == Path.cwd()
        and temp.is_absolute()
        and temp.resolve() == temp
        and not temp.is_relative_to(workspace)
    )
    need(
        workspace / "tools/ci" == HERE
        and analyzer.__file__ == str(HERE / "flitz_python_static_analyzer.py")
        and tool.__file__ == str(HERE / "flitz_python_static_wheel.py")
    )
    if mode == "produce":
        need(
            os.environ.get(IMAGE_OS_ENV) == "ubuntu26"
            and os.environ.get(IMAGE_VERSION_ENV) == "20261220.41.1"
            and sys.version_info[:3] == (3, 14, 4)
            and sys.executable == "/usr/bin/python3.14"
        )
        need(os.environ.get("GITHUB_JOB") == "python-static")
    else:
        need(os.environ.get("GITHUB_JOB") == "python-static-upload" and sys.executable == "/usr/bin/python3")
    return (
        {"repo": repo, "repository_id": REPOSITORIES[repo], "head": head, "run_id": run, "run_attempt": "1"},
        workspace,
        temp,
    )


def git(workspace, work, label, args):
    raw, err = tool.run_known(label, ["/usr/bin/git", "-C", str(workspace), *args], work, 30)
    need(not err)
    return raw


def current(workspace, work, label, head):
    need(
        git(workspace, work, label + "-head", ["rev-parse", "--verify", "HEAD"]) == (head + "\n").encode()
        and git(workspace, work, label + "-format", ["rev-parse", "--show-object-format"]) == b"sha1\n"
        and git(workspace, work, label + "-status", ["status", "--porcelain", "--untracked-files=no"]) == b""
    )
    tree = (
        git(workspace, work, label + "-tree", ["rev-parse", "--verify", "HEAD^{tree}"])
        .decode("ascii")
        .removesuffix("\n")
    )
    need(re.fullmatch(r"[0-9a-f]{40}", tree))
    native = git(workspace, work, label + "-native", ["ls-tree", "-r", "-t", "-z", "--full-tree", head])
    analyzer.native_rows(native, tree)
    return tree, native


def authority(identity, workspace, tree, native, copy_root=None):
    rows = analyzer.native_rows(native, tree)
    raw = owned(workspace / MANIFEST, 1024 * 1024)
    manifest = analyzer.parse(raw)
    need(
        type(manifest) is dict
        and set(manifest) == {"schema", "repo", "roles", "metadata_only"}
        and manifest["schema"] == "flitz-hosted-python-static-role-authority-v1"
        and manifest["repo"] == identity["repo"]
    )
    need(
        rows[MANIFEST.encode()]
        in ((b"100644", b"blob", pin(raw)[2].encode()), (b"100755", b"blob", pin(raw)[2].encode()))
    )
    need(
        type(manifest["roles"]) is list
        and 0 < len(manifest["roles"]) <= 4096
        and type(manifest["metadata_only"]) is list
    )
    actual = {p.decode("utf-8") for p, (m, k, oid) in rows.items() if k != b"tree" and p.endswith(b".py")}
    # Known current Python suffix is .py; future additional source formats must be deliberately classified.
    need(
        not any(
            p.lower().endswith((b".pyw", b".pyi", b".pyx", b".pyd", b".ipynb"))
            for p, (m, k, oid) in rows.items()
            if k != b"tree"
        )
    )
    roles = []
    meta = []
    seen = set()
    extent = 0
    for v in manifest["roles"]:
        need(
            type(v) is dict
            and set(v) == {"path", "class"}
            and analyzer.path_ok(v["path"])
            and v["path"].endswith(".py")
            and type(v["class"]) is str
            and v["class"] in ("maintained", "test")
        )
        p = v["path"]
        need(p in actual and p.casefold() not in seen)
        seen.add(p.casefold())
        m, k, oid = rows[p.encode()]
        need(m in (b"100644", b"100755") and k == b"blob")
        b = owned(workspace / p, min(MAX, 64 * 1024 * 1024 - extent))
        extent += len(b)
        need(extent <= 64 * 1024 * 1024 and pin(b)[2].encode() == oid)
        n = b.replace(b"\r\n", b"\n")
        need(b"\r" not in n)
        roles.append(
            {
                "path": p,
                "class": v["class"],
                "pin4": pin(b),
                "physical_lines": n.count(b"\n") + int(bool(n) and not n.endswith(b"\n")),
            }
        )
        if copy_root is not None:
            target = copy_root / p
            target.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            tool.exclusive(target, b)
    for v in manifest["metadata_only"]:
        need(
            v
            == {
                "path": "handoff/scratch/wave210/track5/g3_arith.py",
                "reason": "TRACKED_NONMAINTAINED_HANDOFF_EXACT_AUTHORITY",
            }
            and identity["repo"] == "FlitzSound"
        )
        p = v["path"]
        need(p in actual and p.casefold() not in seen)
        seen.add(p.casefold())
        m, k, oid = rows[p.encode()]
        need(m in (b"100644", b"100755") and k == b"blob")
        meta.append(dict(v, mode=m.decode(), native_git1=oid.decode()))
    need(
        [v["path"] for v in roles] == sorted({v["path"] for v in roles})
        and [v["path"] for v in meta] == sorted({v["path"] for v in meta})
        and {v["path"] for v in roles + meta} == actual
    )
    # The complete manifest includes this actor, the analysis actor, and wheel qualification source.
    for p in (
        str(Path(__file__).resolve().relative_to(workspace)),
        str(Path(analyzer.__file__).relative_to(workspace)),
        str(Path(tool.__file__).relative_to(workspace)),
    ):
        need(next(v["class"] for v in roles if v["path"] == p) == "maintained")
    doc = {
        "schema": analyzer.SCHEMA,
        "repo": identity["repo"],
        "head": identity["head"],
        "tree": tree,
        "scope": "CURRENT_TRACKED_PYTHON",
        "native_pin4": pin(native),
        "roles": roles,
        "metadata_only": meta,
        "tool": TOOL,
        "authority_kind": "EXACT_REVIEWED_CURRENT_ROLE_MANIFEST",
    }
    analyzer.verify_contract(doc, native)
    return doc, pin(raw)


def stage(root):
    root.mkdir(mode=0o700)
    for n in ("source", "actor", "out"):
        (root / n).mkdir(mode=0o700)
    return root / "source"


def freeze(root):
    for p in sorted([q for q in root.rglob("*") if q.is_dir()], key=lambda q: -len(q.parts)):
        p.chmod(0o500)
    root.chmod(0o500)


def inspect_result(root, doc):
    raw = owned(root / "out/baseline.json")
    report = analyzer.parse(raw)
    need(verify_report(doc, report) == report["totals"])
    return report, raw


def run_analyzer(root, wheel, doc, native, work, label):
    ap = root / "actor/authority.json"
    np = root / "actor/native.bin"
    tool.exclusive(ap, wire(doc))
    tool.exclusive(np, native)
    freeze(root / "source")
    freeze(root / "actor")
    out, err = tool.run_known(
        label,
        [
            sys.executable,
            "-I",
            "-S",
            "-B",
            str(Path(analyzer.__file__)),
            str(root),
            str(wheel),
            str(len(wire(doc))),
            pin(wire(doc))[1],
            str(len(native)),
            pin(native)[1],
        ],
        work,
        170,
    )
    report, raw = inspect_result(root, doc)
    need(
        err == b""
        and out == ("FLITZ_WHOLE_PYTHON_STATIC_DENOMINATOR " + str(len(raw)) + " " + pin(raw)[1] + "\n").encode()
    )
    return report, raw


def render(doc, report):
    rows = [r for r in report["files"] if r["class"] == "maintained"]
    raw = canonical_lcov(rows)
    observed, effect = verify_lcov(rows, raw)
    need(
        all(not v["hit"] and not v["arcs"] for v in observed.values())
        and all(s == 1 for v in effect.values() for _, s in v)
    )
    return raw


def stock_parent(paths):
    for path in paths:
        q = Path(path)
        s = q.lstat()
        need(
            stat.S_ISREG(s.st_mode)
            and not stat.S_ISLNK(s.st_mode)
            and s.st_uid == 0
            and not s.st_mode & 0o022
            and not os.access(q, os.W_OK)
        )
        for p in q.parents:
            m = p.lstat()
            need(
                stat.S_ISDIR(m.st_mode)
                and not stat.S_ISLNK(m.st_mode)
                and m.st_uid == 0
                and not m.st_mode & 0o022
                and not os.access(p, os.W_OK)
            )


def produce(identity, workspace, temp, work, artifact):
    global PHASE
    PHASE = "PRODUCER_STOCK"
    stock_parent(("/usr/bin/python3.14", "/usr/bin/git", "/usr/bin/gh"))
    need(tool.environment_controls(work) == 6 and bounds_controls() == 10)
    stock = {p: tool.stock_observation(Path(p)) for p in PRODUCER_STOCK}
    need(
        all(
            v[1] == PRODUCER_STOCK[p] and type(v[0][5]) is int and 0 < v[0][5] <= 64 * 1024 * 1024
            for p, v in stock.items()
        )
        and stock["/usr/bin/gh"][0][5] == 41722016
    )
    stock_scalar = {p: {"bytes": v[0][5], "sha256": v[1]} for p, v in stock.items()}
    PHASE = "CURRENT_NATIVE_BEFORE"
    tree, native = current(workspace, work, "before", identity["head"])
    # The tool is acquired in the private wheel subdirectory, not installed or imported by the owner.
    wheel_dir = work / "wheel"
    wheel_dir.mkdir(mode=0o700)
    PHASE = "WHEEL_QUALIFICATION"
    wheel, qualification = tool.qualify(wheel_dir)
    wheel_dir.chmod(0o500)
    PHASE = "NEUTRAL_STAGE"
    neutral = work / "neutral"
    ns = stage(neutral)
    for name, b in NEUTRAL_SOURCE.items():
        p = ns / name
        p.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        tool.exclusive(p, b)
    PHASE = "NEUTRAL_ANALYZER"
    neutral_report, neutral_raw = run_analyzer(
        neutral, wheel, NEUTRAL_AUTHORITY, NEUTRAL_NATIVE, work, "neutral-static"
    )
    PHASE = "NEUTRAL_RESULT"
    need(
        neutral_report["neutral_only_controls"] == 22
        and neutral_report["totals"]["maintained"]["roles"] == 4
        and neutral_report["totals"]["maintained"]["statements"] == 11
        and neutral_report["totals"]["maintained"]["possible_branch_arcs"] == 4
        and neutral_report["totals"]["test"]["roles"] == 1
        and neutral_report["totals"]["test"]["statements"] == 1
    )
    expected = {
        "comment_only.py": ([], []),
        "nested/never.py": ([1, 2, 3, 4], [[2, 3], [2, 4]]),
        "sample.py": ([1, 2, 6, 7, 9, 10], [[2, 6], [2, 7]]),
        "tests/test_only.py": ([1], []),
        "trap.py": ([1], []),
    }
    need({r["path"]: (r["statements"], r["possible_branch_arcs"]) for r in neutral_report["files"]} == expected)
    PHASE = "CURRENT_STAGE_AUTHORITY"
    current_root = work / "current"
    source = stage(current_root)
    doc, manifest_pin = authority(identity, workspace, tree, native, source)
    PHASE = "CURRENT_ANALYZER"
    report, report_raw = run_analyzer(current_root, wheel, doc, native, work, "current-static")
    need(report["neutral_only_controls"] == 0 and report["complete_maintained_test_python_static_mapping"] is True)
    PHASE = "CURRENT_RENDER"
    lcov = render(doc, report)
    PHASE = "CURRENT_SOURCE_STOCK_REJOIN"
    need(
        current(workspace, work, "after", identity["head"]) == (tree, native)
        and authority(identity, workspace, tree, native) == (doc, manifest_pin)
    )
    need(
        all(tool.stock_observation(Path(p)) == v for p, v in stock.items())
        and tool.exact_file(wheel, 222806, TOOL["wheel_sha256"])
    )
    receipt = {
        "schema": "flitz-hosted-python-static-LCOV-receipt-v1",
        "identity": dict(identity, tree=tree),
        "image": "20261220.41.1",
        "tool": TOOL,
        "qualification": qualification,
        "producer_stock": stock_scalar,
        "manifest_pin4": manifest_pin,
        "native_pin4": pin(native),
        "authority_pin4": pin(wire(doc)),
        "baseline_pin4": pin(report_raw),
        "lcov_pin4": pin(lcov),
        "neutral_pin4": pin(neutral_raw),
        "neutral_controls": 22,
        "environment_controls": 6,
        "bounds_controls": 10,
        "totals": report["totals"],
        "complete_maintained_test_mapping": True,
        "scope": "STATIC_NO_TARGET_EXECUTION",
        "source_execution": False,
        "test_execution": False,
        "accepted_profiles": 0,
        "provider": False,
        "whole_project_coverage": False,
    }
    PHASE = "ARTIFACT_PUBLICATION"
    need(not artifact.exists() and not artifact.is_symlink())
    artifact.mkdir(mode=0o700)
    for name, raw in (
        ("coverage.lcov", lcov),
        ("authority.json", wire(doc)),
        ("baseline.json", report_raw),
        ("coverage.receipt.json", wire(receipt)),
    ):
        tool.exclusive(artifact / name, raw)
    print(
        "FLITZ_HOSTED_PYTHON_STATIC_BASELINE PASS files="
        + str(report["totals"]["maintained"]["roles"])
        + " statements="
        + str(report["totals"]["maintained"]["statements"])
        + " possible_arcs="
        + str(report["totals"]["maintained"]["possible_branch_arcs"])
        + " observed=0 profile=NO provider=NO whole=NO",
        flush=True,
    )


def verify(identity, workspace, temp, work, artifact):
    global PHASE
    PHASE = "UPLOAD_STOCK"
    stock_parent(("/usr/bin/git", str(Path(sys.executable).resolve(strict=True))))
    stock = tool.stock_observation(Path("/usr/bin/git"))
    PHASE = "UPLOAD_CURRENT_NATIVE"
    tree, native = current(workspace, work, "verify-before", identity["head"])
    doc, manifest_pin = authority(identity, workspace, tree, native)
    PHASE = "UPLOAD_ARTIFACT_VALIDATION"
    need(
        artifact.is_dir()
        and artifact.resolve() == artifact
        and {p.name for p in artifact.iterdir()}
        == {"coverage.lcov", "authority.json", "baseline.json", "coverage.receipt.json"}
    )
    raw = {
        n: owned(artifact / n) for n in ("coverage.lcov", "authority.json", "baseline.json", "coverage.receipt.json")
    }
    receipt = analyzer.parse(raw["coverage.receipt.json"])
    report = analyzer.parse(raw["baseline.json"])
    need(
        raw["authority.json"] == wire(doc)
        and verify_report(doc, report) == report["totals"]
        and render(doc, report) == raw["coverage.lcov"]
    )
    need(
        type(receipt) is dict
        and set(receipt)
        == {
            "schema",
            "identity",
            "image",
            "tool",
            "qualification",
            "producer_stock",
            "manifest_pin4",
            "native_pin4",
            "authority_pin4",
            "baseline_pin4",
            "lcov_pin4",
            "neutral_pin4",
            "neutral_controls",
            "environment_controls",
            "bounds_controls",
            "totals",
            "complete_maintained_test_mapping",
            "scope",
            "source_execution",
            "test_execution",
            "accepted_profiles",
            "provider",
            "whole_project_coverage",
        }
    )
    need(
        receipt["schema"] == "flitz-hosted-python-static-LCOV-receipt-v1"
        and receipt["identity"] == dict(identity, tree=tree)
        and receipt["image"] == "20261220.41.1"
        and receipt["tool"] == TOOL
        and receipt["manifest_pin4"] == manifest_pin
        and receipt["native_pin4"] == pin(native)
        and receipt["authority_pin4"] == pin(raw["authority.json"])
        and receipt["baseline_pin4"] == pin(raw["baseline.json"])
        and receipt["lcov_pin4"] == pin(raw["coverage.lcov"])
        and analyzer.pin_ok(receipt["neutral_pin4"])
        and type(receipt["neutral_controls"]) is int
        and receipt["neutral_controls"] == 22
        and type(receipt["environment_controls"]) is int
        and receipt["environment_controls"] == 6
        and type(receipt["bounds_controls"]) is int
        and receipt["bounds_controls"] == 10
        and report["neutral_only_controls"] == 0
        and wire(receipt["totals"]) == wire(report["totals"])
        and receipt["scope"] == "STATIC_NO_TARGET_EXECUTION"
        and receipt["complete_maintained_test_mapping"] is True
        and type(receipt["accepted_profiles"]) is int
        and receipt["accepted_profiles"] == 0
        and all(
            receipt[k] is False for k in ("source_execution", "test_execution", "provider", "whole_project_coverage")
        )
    )
    observed = receipt["producer_stock"]
    need(
        type(observed) is dict
        and set(observed) == set(PRODUCER_STOCK)
        and all(
            type(v) is dict
            and set(v) == {"bytes", "sha256"}
            and type(v["bytes"]) is int
            and 0 < v["bytes"] <= 64 * 1024 * 1024
            and v["sha256"] == PRODUCER_STOCK[p]
            for p, v in observed.items()
        )
        and observed["/usr/bin/gh"]["bytes"] == 41722016
    )
    q = receipt["qualification"]
    need(
        type(q) is dict
        and set(q)
        == {
            "wheel_sha256",
            "bundle_sha256",
            "provenance_sha256",
            "publisher_commit",
            "verified_attestation",
            "gh_sha256",
        }
        and q["wheel_sha256"] == tool.WHEEL_SHA
        and q["bundle_sha256"] == tool.BUNDLE_SHA
        and q["provenance_sha256"] == tool.PROV_SHA
        and q["publisher_commit"] == tool.SOURCE
        and q["verified_attestation"] is True
        and q["gh_sha256"] == "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba"
    )
    PHASE = "UPLOAD_FINAL_REJOIN"
    need(
        current(workspace, work, "verify-after", identity["head"]) == (tree, native)
        and authority(identity, workspace, tree, native) == (doc, manifest_pin)
        and all(owned(artifact / n) == b for n, b in raw.items())
        and tool.stock_observation(Path("/usr/bin/git")) == stock
    )
    print(
        "FLITZ_HOSTED_PYTHON_STATIC_UPLOAD_ADMISSION PASS scope=STATIC_NO_TARGET_EXECUTION profile=NO whole=NO",
        flush=True,
    )


def main():
    global PHASE
    PHASE = "EVENT"
    need(len(sys.argv) == 2 and sys.argv[1] in ("produce", "verify"))
    mode = sys.argv[1]
    ident, workspace, temp = event(mode)
    os.umask(0o077)
    work = Path(tempfile.mkdtemp(prefix="flitz-python-static-" + mode + "-", dir=temp))
    artifact = temp / (
        "flitz-python-static-" + ("upload-" if mode == "produce" else "download-") + ident["run_id"] + "-1"
    )
    if mode == "produce":
        produce(ident, workspace, temp, work, artifact)
    else:
        verify(ident, workspace, temp, work, artifact)


if __name__ == "__main__":
    try:
        main()
    except tool.ChildTerminalHold as error:
        print(
            "FLITZ_HOSTED_PYTHON_STATIC STOP phase="
            + PHASE
            + " wheel_phase="
            + tool.QUALIFY_PHASE
            + " child="
            + error.label
            + " natural_rc="
            + str(error.rc)
            + " group_closed=YES provider=NO successor=NO",
            flush=True,
        )
        raise SystemExit(79) from None
    except BaseException:
        print(
            "FLITZ_HOSTED_PYTHON_STATIC STOP phase="
            + PHASE
            + " wheel_phase="
            + tool.QUALIFY_PHASE
            + " known_child_terminal=NO provider=NO successor=NO",
            flush=True,
        )
        raise SystemExit(79) from None
