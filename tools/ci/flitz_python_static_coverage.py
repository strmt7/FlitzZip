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
import ssl
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import time
import types
import urllib.parse
import urllib.request
import zipfile
import zlib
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
    ssl,
    stat,
    struct,
    subprocess,
    sys,
    tarfile,
    tempfile,
    time,
    types,
    urllib.parse,
    urllib.request,
    zipfile,
    zlib,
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
IMAGE_STOCK = "20261220.41.1"
IMAGE_PRIVATE = "20261214.36.1"
# Independently reconciled same-image metadata only (no supplier or execution proof).
# The private route still re-admits the exact current CA/resolver and runtime in this job.
IMAGE36_CA_PIN = (167431, "27d413297de224e5934b43bc8232649295c8987ba71679f0259de8c665790698")
IMAGE36_PROFILE_SHA = "6feca5d02d065cc3855baa2f9574f559cf6aa74e0413e4352abf3d5348efbd9a"
IMAGE36_STOCK_EXTENTS = {"/usr/bin/python3.14": 7468968, "/usr/bin/git": 4771424}


def image36_profile_admitted():
    return (
        type(IMAGE36_CA_PIN) is tuple
        and len(IMAGE36_CA_PIN) == 2
        and type(IMAGE36_CA_PIN[0]) is int
        and 0 < IMAGE36_CA_PIN[0] <= 2 * 1024**2
        and type(IMAGE36_CA_PIN[1]) is str
        and re.fullmatch(r"[0-9a-f]{64}", IMAGE36_CA_PIN[1]) is not None
        and type(IMAGE36_PROFILE_SHA) is str
        and re.fullmatch(r"[0-9a-f]{64}", IMAGE36_PROFILE_SHA) is not None
    )


def image_allowed(image):
    return image == IMAGE_STOCK or (image == IMAGE_PRIVATE and image36_profile_admitted())


def producer_stock_paths(image):
    need(image_allowed(image))
    base = ("/usr/bin/python3.14", "/usr/bin/git")
    # Old stock GH in .36 is intentionally not even an observed role.
    return base if image == IMAGE_PRIVATE else (*base, "/usr/bin/gh")


def producer_stock_extent(image, path, extent):
    if type(extent) is not int or not 0 < extent <= 64 * 1024 * 1024:
        return False
    if path not in producer_stock_paths(image):
        return False
    if image == IMAGE_PRIVATE:
        return extent == IMAGE36_STOCK_EXTENTS[path]
    return path != "/usr/bin/gh" or extent == 41722016


def event(mode):
    global PHASE
    PHASE = "EVENT_FLAGS"
    need(sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1 and sys.flags.optimize == 0)
    PHASE = "EVENT_CONTEXT"
    need(
        os.environ.get("GITHUB_ACTIONS") == "true"
        and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and os.environ.get("GITHUB_EVENT_NAME") == "push"
        and os.environ.get("GITHUB_REF") == "refs/heads/main"
        and os.environ.get("GITHUB_RUN_ATTEMPT") == "1"
    )
    PHASE = "EVENT_CREDENTIAL_ABSENCE"
    need(not any(k in os.environ for k in ("GITHUB_TOKEN", "GH_TOKEN", "CODECOV_TOKEN")))
    PHASE = "EVENT_REPOSITORY"
    repo = os.environ.get("GITHUB_REPOSITORY", "").removeprefix("strmt7/")
    need(
        repo in REPOSITORIES
        and os.environ.get("GITHUB_REPOSITORY") == "strmt7/" + repo
        and os.environ.get("GITHUB_REPOSITORY_ID") == REPOSITORIES[repo]
        and os.environ.get("GITHUB_REPOSITORY_OWNER_ID") == "28989754"
    )
    PHASE = "EVENT_HEAD_RUN"
    head = os.environ.get("GITHUB_SHA", "")
    run = os.environ.get("GITHUB_RUN_ID", "")
    need(
        re.fullmatch(r"[0-9a-f]{40}", head)
        and os.environ.get("GITHUB_WORKFLOW_SHA") == head
        and re.fullmatch(r"[1-9][0-9]{0,20}", run)
    )
    PHASE = "EVENT_FILE_CUSTODY"
    raw = owned(Path(os.environ["GITHUB_EVENT_PATH"]), 1024 * 1024)
    PHASE = "EVENT_FILE_JSON"
    j = tool.strict_json(raw)
    PHASE = "EVENT_PAYLOAD"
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
    PHASE = "EVENT_WORKSPACE"
    workspace = Path(os.environ["GITHUB_WORKSPACE"])
    temp = Path(os.environ["RUNNER_TEMP"])
    need(
        workspace.is_absolute()
        and workspace.resolve() == workspace == Path.cwd()
        and temp.is_absolute()
        and temp.resolve() == temp
        and not temp.is_relative_to(workspace)
    )
    PHASE = "EVENT_HELPER_ORIGIN"
    need(
        workspace / "tools/ci" == HERE
        and analyzer.__file__ == str(HERE / "flitz_python_static_analyzer.py")
        and tool.__file__ == str(HERE / "flitz_python_static_wheel.py")
    )
    if mode == "produce":
        PHASE = "EVENT_IMAGE_OS"
        need(os.environ.get(IMAGE_OS_ENV) == "ubuntu26")
        PHASE = "EVENT_IMAGE_VERSION"
        need(image_allowed(os.environ.get(IMAGE_VERSION_ENV)))
        PHASE = "EVENT_PYTHON_RUNTIME"
        need(sys.version_info[:3] == (3, 14, 4) and sys.executable == "/usr/bin/python3.14")
        PHASE = "EVENT_JOB"
        need(os.environ.get("GITHUB_JOB") == "python-static")
    else:
        PHASE = "EVENT_JOB"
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
    image = os.environ.get(IMAGE_VERSION_ENV)
    paths = producer_stock_paths(image)
    private = image == IMAGE_PRIVATE
    stock_parent(paths)
    need(tool.environment_controls(work) == 6 and bounds_controls() == 10)
    stock = {p: tool.stock_observation(Path(p)) for p in paths}
    need(all(v[1] == PRODUCER_STOCK[p] and producer_stock_extent(image, p, v[0][5]) for p, v in stock.items()))
    stock_scalar = {p: {"bytes": v[0][5], "sha256": v[1]} for p, v in stock.items()}
    PHASE = "CURRENT_NATIVE_BEFORE"
    tree, native = current(workspace, work, "before", identity["head"])
    # The tool is acquired in the private wheel subdirectory, not installed or imported by the owner.
    wheel_dir = work / "wheel"
    wheel_dir.mkdir(mode=0o700)
    PHASE = "WHEEL_QUALIFICATION"
    if private:
        wheel, qualification = tool.qualify(
            wheel_dir, private_ca_pin=IMAGE36_CA_PIN, private_profile_sha=IMAGE36_PROFILE_SHA
        )
    else:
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
        "image": image,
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


def verify_tool_qualification(receipt):
    need(type(receipt) is dict and {"image", "producer_stock", "qualification"} <= set(receipt))
    need(image_allowed(receipt["image"]))
    private = receipt["image"] == IMAGE_PRIVATE
    observed = receipt["producer_stock"]
    need(
        type(observed) is dict
        and set(observed) == set(producer_stock_paths(receipt["image"]))
        and all(
            type(v) is dict
            and set(v) == {"bytes", "sha256"}
            and producer_stock_extent(receipt["image"], p, v["bytes"])
            and v["sha256"] == PRODUCER_STOCK[p]
            for p, v in observed.items()
        )
    )
    q = receipt["qualification"]
    qualified_extra = (
        {
            "gh_origin",
            "private_gh",
            "private_runtime_verified",
            "private_profile_sha256",
            "private_ca_pin",
            "trusted_root",
        }
        if private
        else set()
    )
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
        | qualified_extra
        and q["wheel_sha256"] == tool.WHEEL_SHA
        and q["bundle_sha256"] == tool.BUNDLE_SHA
        and q["provenance_sha256"] == tool.PROV_SHA
        and q["publisher_commit"] == tool.SOURCE
        and q["verified_attestation"] is True
        and q["gh_sha256"] == "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba"
    )
    if private:
        need(
            q["gh_origin"] == "PRIVATE_PINNED_OFFICIAL_DEB"
            and q["private_runtime_verified"] is True
            and q["private_profile_sha256"] == IMAGE36_PROFILE_SHA
            and wire(q["private_ca_pin"]) == wire(list(IMAGE36_CA_PIN))
        )
        gh = q["private_gh"]
        need(
            type(gh) is dict
            and set(gh) == {"source", "deb", "binary", "elf", "tar_roles", "installed", "executed"}
            and gh["source"] == "PRIVATE_PINNED_OFFICIAL_DEB"
            and wire(gh["deb"]) == wire([tool.GH_DEB_EXTENT, tool.GH_DEB_SHA])
            and wire(gh["binary"]) == wire([tool.GH_BINARY_EXTENT, tool.GH_BINARY_SHA])
            and wire(gh["elf"]) == wire([2, 62, 6, 3])
            and type(gh["tar_roles"]) is int
            and 0 < gh["tar_roles"] <= 4096
            and gh["installed"] is gh["executed"] is False
        )
        trust = q["trusted_root"]
        need(
            type(trust) is dict
            and set(trust) == {"sha256", "extent", "scopes"}
            and type(trust["sha256"]) is str
            and re.fullmatch(r"[0-9a-f]{64}", trust["sha256"])
            and type(trust["extent"]) is int
            and 0 < trust["extent"] <= tool.ROOT_CAP
            and type(trust["scopes"]) is list
            and len(trust["scopes"]) == 2
            and all(
                type(row) is list
                and len(row) == 4
                and all(type(n) is int and 0 <= n <= 128 for n in row)
                and row[1] > 0
                and row[0] + row[3] > 0
                for row in trust["scopes"]
            )
            and trust["scopes"][0][0] > 0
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
        and image_allowed(receipt["image"])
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
    verify_tool_qualification(receipt)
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


class PrivateMetadataDiagnosticStop(Exception):
    pass


def private_metadata_access(path, mark, directory):
    # Refuse the wrong lstat type without following a normal or dangling symlink.
    need(type(directory) is bool and type(mark) is tuple and len(mark) == 9)
    type_ok = stat.S_ISDIR(mark[2]) if directory else stat.S_ISREG(mark[2])
    if not type_ok:
        return True
    need(os.access in os.supports_follow_symlinks and os.access in os.supports_effective_ids)
    return os.access(path, os.W_OK, effective_ids=True, follow_symlinks=False)


def private_metadata_shape(mark, directory, cap, expected_extent, writable):
    need(type(mark) is tuple and len(mark) == 9 and all(type(n) is int for n in mark))
    need(type(directory) is bool and type(writable) is bool)
    need(type(cap) is int and cap >= 0 and (expected_extent is None or type(expected_extent) is int))
    return {
        "type_ok": stat.S_ISDIR(mark[2]) if directory else stat.S_ISREG(mark[2]),
        "owner_ok": mark[4] == mark[5] == 0,
        "mode_ok": not bool(mark[2] & 0o7022),
        "nonwrite": not writable,
        "link_ok": directory or mark[3] == 1,
        "extent_ok": directory or (0 < mark[6] <= cap and (expected_extent is None or mark[6] == expected_extent)),
    }


def private_metadata_observed_shape(path, mark, directory, cap, expected_extent):
    flags = private_metadata_shape(
        mark, directory, cap, expected_extent, private_metadata_access(path, mark, directory)
    )
    # Never resolve an unadmitted symlink or an unadmitted ancestor.
    flags["canonical"] = (
        flags["type_ok"]
        and flags["owner_ok"]
        and flags["mode_ok"]
        and flags["nonwrite"]
        and path.resolve(strict=True) == path
    )
    return flags


def private_metadata_service_identity(passwd, group):
    # Local files only; never NSS or getpwnam/getgrnam. No other account field leaves this function.
    def records(raw, count):
        need(type(raw) is bytes and 0 < len(raw) <= 65536)
        need(raw.endswith(b"\n") and b"\r" not in raw and b"\0" not in raw)
        rows = [line.split(b":") for line in raw[:-1].split(b"\n")]
        need(0 < len(rows) <= 2048 and all(len(row) == count and row[0] for row in rows))
        return rows

    def number(field):
        need(re.fullmatch(rb"(?:0|[1-9][0-9]{0,9})", field) is not None)
        value = int(field)
        need(0 <= value < 2**32 - 1)
        return value

    users = records(passwd, 7)
    groups = records(group, 4)
    name = b"systemd-resolve"
    user = [row for row in users if row[0] == name]
    named_group = [row for row in groups if row[0] == name]
    need(len(user) == len(named_group) == 1)
    uid, gid = number(user[0][2]), number(user[0][3])
    need(number(named_group[0][2]) == gid and 0 < uid < 1000 and 0 < gid < 1000)
    need(sum(number(row[2]) == uid for row in users) == 1)
    need(sum(number(row[2]) == gid for row in groups) == 1)
    return uid, gid


def private_metadata_account_body(path, fd, mark, rejoin):
    # This is the entire bounded account-metadata-body exception; never read CA, resolver or any other body.
    need(path in (Path("/etc/passwd"), Path("/etc/group")) and type(fd) is int and fd >= 0)
    need(type(mark) is tuple and len(mark) == 9 and all(type(n) is int for n in mark))
    need(all(private_metadata_shape(mark, False, 65536, None, False).values()))
    rejoin()
    need(tool.identity(os.fstat(fd)) == mark == tool.identity(path.lstat()))
    need(not private_metadata_access(path, mark, False))
    raw = os.pread(fd, mark[6] + 1, 0)
    need(len(raw) == mark[6] and os.pread(fd, 1, mark[6]) == b"")
    need(tool.identity(os.fstat(fd)) == mark == tool.identity(path.lstat()))
    rejoin()
    need(os.pread(fd, mark[6] + 1, 0) == raw and os.pread(fd, 1, mark[6]) == b"")
    need(tool.identity(os.fstat(fd)) == mark == tool.identity(path.lstat()))
    rejoin()
    return raw


def private_metadata_service_directory_shape(path, mark, owner):
    # Exact observed .36 role ONLY, never a generic root-owner exception or live verifier admission.
    need(path == Path("/run/systemd/resolve"))
    need(type(owner) is tuple and len(owner) == 2 and all(type(n) is int for n in owner))
    need(owner == (989, 989))
    need(type(mark) is tuple and len(mark) == 9 and all(type(n) is int for n in mark))
    flags = {
        "type_ok": stat.S_ISDIR(mark[2]),
        "owner_ok": (mark[4], mark[5]) == owner,
        "mode_ok": stat.S_IMODE(mark[2]) == 0o755,
        "link_ok": mark[3] == 2,
    }
    admitted = all(flags.values())
    flags["nonwrite"] = admitted and not private_metadata_access(path, mark, True)
    flags["canonical"] = admitted and flags["nonwrite"] and path.resolve(strict=True) == path
    return flags


def private_metadata_resolver_target(target, alias_mark, link, observe, rejoin, emit):
    # The caller already admitted the exact fixed parents and lexical alias.
    # Admit and rejoin the ordinary held target before any alias resolution.
    need(target in tool.RESOLVER_TARGETS and tool.resolver_target(link) == target)
    target_role = "stub" if target == tool.RESOLVER_TARGETS[0] else "uplink"
    observe("resolver-" + target_role + "-file", target, False, 65536)
    rejoin()
    need(tool.identity(tool.RESOLVER_ALIAS.lstat()) == alias_mark and os.readlink(tool.RESOLVER_ALIAS) == link)
    if not emit("resolver-target-" + target_role, {"canonical": tool.RESOLVER_ALIAS.resolve(strict=True) == target}):
        raise PrivateMetadataDiagnosticStop()
    rejoin()
    need(tool.identity(tool.RESOLVER_ALIAS.lstat()) == alias_mark and os.readlink(tool.RESOLVER_ALIAS) == link)
    return (alias_mark, link, target)


def private_metadata_diagnostic(work):
    # This one-shot diagnostic never reads a CA/resolver body, starts a child, or loads a certificate.
    # Only the two bounded local account files are read, solely for the fixed systemd-resolve identity.
    # A refused ancestor is not traversed. Only two exact documented resolver alias targets are considered.
    need(os.environ.get(IMAGE_VERSION_ENV) == IMAGE_PRIVATE and image36_profile_admitted())
    held_roles = {}
    observed_rows = []
    account_metadata_body_reads = 0
    alias = None

    def emit(role, checks, mark=None):
        row = {"role": role, "checks": checks}
        if mark is not None:
            row.update(
                mode=stat.S_IMODE(mark[2]),
                uid=mark[4] if 0 <= mark[4] < 1000 else "NON_SYSTEM",
                gid=mark[5] if 0 <= mark[5] < 1000 else "NON_SYSTEM",
                links=mark[3],
                extent=mark[6] if not stat.S_ISDIR(mark[2]) else None,
            )
        observed_rows.append(row)
        print("FLITZ_PRIVATE_METADATA_ROW " + wire(row).decode("ascii").rstrip("\n"), flush=True)
        return all(checks.values())

    def observe(role, path, directory, cap=0, expected_extent=None, service_owner=None):
        rejoin()
        if not path.is_absolute():
            raise ValueError("metadata-path")
        try:
            mark = tool.identity(path.lstat())
        except FileNotFoundError:
            emit(role, {"present": False})
            raise PrivateMetadataDiagnosticStop() from None
        except OSError:
            emit(role, {"metadata_read": False})
            raise
        if service_owner is not None:
            need(role == "run-resolve" and directory is True and cap == 0 and expected_extent is None)
            flags = private_metadata_service_directory_shape(path, mark, service_owner)
        else:
            flags = private_metadata_observed_shape(path, mark, directory, cap, expected_extent)
        if not emit(role, flags, mark):
            raise PrivateMetadataDiagnosticStop()
        if path in held_roles:
            fd, first = held_roles[path]
            need(mark == first == tool.identity(os.fstat(fd)))
            return
        flags_open = os.O_DIRECTORY if directory else os.O_NONBLOCK
        try:
            fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | flags_open)
        except OSError:
            emit(role, {"held_open": False})
            raise
        held_roles[path] = (fd, mark)
        need(tool.identity(os.fstat(fd)) == mark == tool.identity(path.lstat()))

    def rejoin():
        for path, (fd, before) in held_roles.items():
            need(tool.identity(path.lstat()) == before == tool.identity(os.fstat(fd)))
        if alias is not None:
            before, link, target = alias
            need(tool.identity(tool.RESOLVER_ALIAS.lstat()) == before and os.readlink(tool.RESOLVER_ALIAS) == link)
            need(tool.RESOLVER_ALIAS.resolve(strict=True) == target)

    def retire(known):
        uncertain = False
        for path in reversed(tuple(held_roles)):
            fd, before = held_roles.pop(path)
            try:
                os.close(fd)
            except OSError:
                uncertain = True
            if known and not uncertain:
                try:
                    need(tool.identity(path.lstat()) == before)
                except (OSError, ValueError):
                    uncertain = True
        need(not uncertain)

    known = False
    try:
        # Exact same owned directory shape as the production entry, no CA staging file.
        wheel = work / "wheel"
        wheel.mkdir(mode=0o700)
        work_mark = tool.identity(wheel.lstat())
        parent_mark = tool.identity(work.lstat())
        owners = all(
            stat.S_ISDIR(mark[2]) and mark[4] == os.geteuid() and stat.S_IMODE(mark[2]) == 0o700
            for mark in (work_mark, parent_mark)
        )
        if not emit(
            "owned-work",
            {
                "owner_mode": owners,
                "canonical": wheel.resolve(strict=True) == wheel,
                "empty": not any(wheel.iterdir()),
                "name": wheel.name == "wheel" and work.name.startswith("flitz-python-static-produce-"),
            },
        ):
            raise PrivateMetadataDiagnosticStop()
        for role, path in (
            ("root", Path("/")),
            ("etc", Path("/etc")),
            ("ssl", Path("/etc/ssl")),
            ("certs", Path("/etc/ssl/certs")),
        ):
            observe(role, path, True)
        observe("ca", tool.CA_PATH, False, 2 * 1024**2, IMAGE36_CA_PIN[0])
        observe("hosts", Path("/etc/hosts"), False, 65536)
        observe("nsswitch", Path("/etc/nsswitch.conf"), False, 65536)
        try:
            alias_mark = tool.identity(tool.RESOLVER_ALIAS.lstat())
        except FileNotFoundError:
            emit("resolver-alias", {"present": False})
            raise PrivateMetadataDiagnosticStop() from None
        except OSError:
            emit("resolver-alias", {"metadata_read": False})
            raise
        if stat.S_ISLNK(alias_mark[2]):
            checks = {"owner_ok": alias_mark[4] == alias_mark[5] == 0, "link_ok": alias_mark[3] == 1}
            if not all(checks.values()):
                emit("resolver-alias", checks, alias_mark)
                raise PrivateMetadataDiagnosticStop()
            link = os.readlink(tool.RESOLVER_ALIAS)
            try:
                target = tool.resolver_target(link)
            except tool.Hold:
                emit("resolver-alias", checks | {"lexical_target": False}, alias_mark)
                raise PrivateMetadataDiagnosticStop() from None
            target_role = "stub" if target == tool.RESOLVER_TARGETS[0] else "uplink"
            if not emit("resolver-alias-" + target_role, checks | {"lexical_target": True}, alias_mark):
                raise PrivateMetadataDiagnosticStop()
            for role, path in (("run", Path("/run")), ("run-systemd", Path("/run/systemd"))):
                observe(role, path, True)
            account_raw = []
            for role, path in (("local-passwd", Path("/etc/passwd")), ("local-group", Path("/etc/group"))):
                observe(role, path, False, 65536)
                fd, mark = held_roles[path]
                account_raw.append(private_metadata_account_body(path, fd, mark, rejoin))
                account_metadata_body_reads += 1
            try:
                owner = private_metadata_service_identity(*account_raw)
            except ValueError:
                emit("resolver-service-account", {"unique_local_user_group": False})
                raise PrivateMetadataDiagnosticStop() from None
            finally:
                account_raw.clear()
            if not emit(
                "resolver-service-account",
                {"unique_local_user_group": True, "matches_observed_tuple": owner == (989, 989)},
            ):
                raise PrivateMetadataDiagnosticStop()
            observe("run-resolve", Path("/run/systemd/resolve"), True, service_owner=owner)
            rejoin()
            alias = private_metadata_resolver_target(target, alias_mark, link, observe, rejoin, emit)
        else:
            observe("resolver-file", tool.RESOLVER_ALIAS, False, 65536)
        rejoin()
        child = wheel / "private-gh-tls"
        child.mkdir(mode=0o700)
        try:
            tool.check_work_birth(
                work_mark,
                tool.identity(wheel.lstat()),
                parent_mark,
                tool.identity(work.lstat()),
                set(),
                {p.name for p in wheel.iterdir()},
            )
            stage_ok = True
        except tool.Hold:
            stage_ok = False
        if not emit("owned-stage-birth", {"exact_change": stage_ok}):
            raise PrivateMetadataDiagnosticStop()
        known = True
    except PrivateMetadataDiagnosticStop:
        known = True
    finally:
        if known:
            try:
                rejoin()
            except BaseException:
                retire(False)
                raise
            retire(True)
        else:
            retire(False)
    print(
        "FLITZ_PRIVATE_METADATA_COMPLETE "
        + wire(
            {
                "rows": len(observed_rows),
                "all_shape_checks": all(all(r["checks"].values()) for r in observed_rows),
                "body": False,
                "body_scope": "CA_RESOLVER",
                "account_metadata_body_reads": account_metadata_body_reads,
                "crypto": False,
                "cli": False,
                "network": False,
                "provider": False,
            }
        )
        .decode("ascii")
        .rstrip("\n"),
        flush=True,
    )
    raise PrivateMetadataDiagnosticStop()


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
        if os.environ.get(IMAGE_VERSION_ENV) == IMAGE_PRIVATE:
            PHASE = "PRIVATE_METADATA_DIAGNOSTIC"
            private_metadata_diagnostic(work)
        produce(ident, workspace, temp, work, artifact)
    else:
        verify(ident, workspace, temp, work, artifact)


if __name__ == "__main__":
    try:
        main()
    except PrivateMetadataDiagnosticStop:
        print("FLITZ_PRIVATE_METADATA_STOP provider=NO successor=NO", flush=True)
        raise SystemExit(78) from None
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
