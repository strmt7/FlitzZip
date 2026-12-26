"""Original pure relation validator for the existing same-job native receipt.

No file, process, Git, scanner, publisher, network or upload operation. The
outer must separately establish held source, provider and capture authority.
"""

import re
import stat
from pathlib import PurePosixPath

import flitz_native_coverage_hosted as host
import flitz_security_coverage as coverage
import flitz_security_event_route as event_route
import flitz_security_route as route

SCHEMA = "flitz-native-current-receipt-relation/1"
SOURCE_ROLES = (
    ".github/workflows/flitz-security-coverage-receipt.yml",
    "tools/ci/flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_coverage.py",
    "tools/ci/test_flitz_security_coverage.py",
    "tools/ci/test_flitz_native_coverage_hosted.py",
)
LABELS = (
    "git-version",
    "before-format",
    "before-head",
    "before-top",
    "commit",
    "listing",
    "batch-check",
    "batch",
    "after-format",
    "after-head",
    "after-top",
)
COMMANDS = ("version", "format", "head", "top", "commit", "listing", "sizes", "bodies", "format", "head", "top")
CAPS = (256, 32, 128, 4096, 2 * 1024**2, coverage.MAX_ROSTER_BYTES, 2 * 1024**2, host.MAX_CAPTURE, 32, 128, 4096)
TOOL_PINS = {
    "/usr/bin/git": [4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801"],
    "/usr/bin/python3.12": [8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f"],
}
EMPTY = [0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"]
MAX_META = 4 * 1024**2
MAX_CHILD = 65536
MAX_REQUEST = 2 * 1024**2
MAX_U64 = (1 << 64) - 1


class Hold(ValueError):
    """Fixed refusal label, never input data."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def integer(value, cap=MAX_U64):
    return type(value) is int and 0 <= value <= cap


def keys(value, expected, reason):
    need(type(value) is dict and set(value) == set(expected), reason)
    return value


def pin(raw):
    need(type(raw) is bytes, "RAW_TYPE")
    return [len(raw), coverage.sha256(raw)]


def strong_pin(value, cap):
    need(
        type(value) is list and len(value) == 2 and integer(value[0], cap) and route.strong(value[1]),
        "PIN_SHAPE",
    )
    return value


def json_record(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap, "META_EXTENT")
    value = route.decode(raw)
    need(type(value) is dict and coverage.canonical(value) == raw, "META_CANONICAL")
    return value


def stamp(value, owner, length, capture):
    # Old native observer stamp order is ctime then mtime. The pure tuple
    # never authenticates an inode, ACL or process; the outer re-observes.
    need(
        type(value) is list
        and len(value) == 9
        and all(integer(x) for x in value)
        and value[1] > 0
        and stat.S_ISREG(value[2])
        and value[3:5] == list(owner)
        and value[5] == 1
        and value[6] == length,
        "STAMP_SHAPE",
    )
    expected_mode = stat.S_IFREG | (0o600 if capture else 0o644)
    need(value[2] == expected_mode, "STAMP_MODE")
    return tuple(value[:2])


def context(event_raw, env, workspace, owner):
    need(
        type(event_raw) is bytes
        and 0 < len(event_raw) <= 2 * 1024**2
        and type(owner) is tuple
        and len(owner) == 2
        and all(integer(x, (1 << 31) - 1) and x > 0 for x in owner)
        and type(workspace) is str
        and 0 < len(workspace) <= 4096,
        "CONTEXT_SHAPE",
    )
    w = PurePosixPath(workspace)
    need(
        w.is_absolute()
        and str(w) == workspace
        and workspace.startswith("/")
        and not workspace.startswith("//")
        and ".." not in w.parts
        and "." not in w.parts
        and "\\" not in workspace
        and all(32 <= ord(ch) < 127 for ch in workspace),
        "CONTEXT_PATH",
    )
    # Calls only the existing exact pure functions, never host.main/observer.
    raw_event = host.decode_event(event_raw)
    admitted = host.public_context(env, raw_event)
    repo = admitted["repository"]
    fmt, width = route.PROFILES[repo]
    name = admitted["event"]
    need(name in ("push", "workflow_dispatch"), "CONTEXT_EVENT")
    event = {
        "schema": event_route.EVENT,
        "repository": repo,
        "format": fmt,
        "head": admitted["head"],
        "workflowSHA": admitted["workflowSha"],
        "ref": admitted["ref"],
        "event": name,
        "run": env["GITHUB_RUN_ID"],
        "attempt": 1,
        "public": True,
        "forced": False,
        "deleted": False,
        "created": raw_event.get("created") if name == "push" else None,
        "before": raw_event.get("before") if name == "push" else None,
        "after": raw_event.get("after") if name == "push" else None,
        "expectedHead": admitted["expectedHead"],
    }
    encoded = route.canonical(event)
    need(event_route.event_record(encoded) == (event, fmt, width), "CONTEXT_PROJECTION")
    return admitted, event, fmt, width


def expected_provider(event):
    return {
        "origin": "HOSTED_CURRENT_EVENT",
        "provider": "github-hosted",
        "os": "Linux",
        "arch": "X64",
        "image": "20261129.29.1",
        "git": "2.56.1",
        "python": "3.12.3",
        "run": event["run"],
        "attempt": 1,
        "event": event["event"],
        "workflowSha": event["head"],
        "kernelEgress": "UNASSESSED",
        "gitTransportRequested": "NO",
    }


def child_relation(observer, child_raws, streams, request, workspace, fmt, head, owner):
    keys(child_raws, LABELS, "CHILD_ROSTER")
    keys(streams, LABELS, "STREAM_ROSTER")
    entries = observer["children"]
    need(type(entries) is list and len(entries) == len(LABELS), "CHILD_COUNT")
    commands = host.closed_git_argv(workspace + "/.git", workspace, fmt, head)
    need(type(request) is bytes and 0 < len(request) <= MAX_REQUEST, "REQUEST_EXTENT")
    request_pin = strong_pin(pin(request), MAX_REQUEST)
    ids = set()
    for label, command, cap, entry in zip(LABELS, COMMANDS, CAPS, entries, strict=True):
        keys(
            entry,
            (
                "label",
                "argv",
                "pid",
                "rc",
                "reason",
                "issues",
                "retired",
                "stdout",
                "stderr",
                "stdoutStamp",
                "stderrStamp",
                "stdin",
            ),
            "CHILD_SHAPE",
        )
        need(
            entry["label"] == label
            and type(entry["argv"]) is list
            and entry["argv"] == commands[command]
            and integer(entry["pid"], (1 << 31) - 1)
            and entry["pid"] > 0
            and type(entry["rc"]) is int
            and entry["rc"] == 0
            and entry["reason"] == "natural"
            and type(entry["issues"]) is list
            and not entry["issues"]
            and entry["retired"] is True,
            "CHILD_RETIREMENT",
        )
        need(
            json_record(child_raws[label], MAX_CHILD) == entry and child_raws[label] == coverage.canonical(entry),
            "CHILD_RECORD_JOIN",
        )
        stream = keys(streams[label], ("stdout", "stderr"), "STREAM_SHAPE")
        stdout, stderr = stream["stdout"], stream["stderr"]
        need(type(stdout) is bytes and len(stdout) <= cap and type(stderr) is bytes and not stderr, "STREAM_EXTENT")
        need(
            strong_pin(entry["stdout"], cap) == pin(stdout) and strong_pin(entry["stderr"], 65536) == EMPTY,
            "STREAM_PIN",
        )
        expected_stdin = request_pin if label in ("batch-check", "batch") else None
        need(
            entry["stdin"] is None
            if expected_stdin is None
            else strong_pin(entry["stdin"], MAX_REQUEST) == expected_stdin,
            "CHILD_STDIN",
        )
        for value, length in ((entry["stdoutStamp"], len(stdout)), (entry["stderrStamp"], 0)):
            identity = stamp(value, owner, length, True)
            need(identity not in ids, "STREAM_ALIAS")
            ids.add(identity)
    short = {
        "git-version": b"git version 2.56.1\n",
        "before-format": fmt.encode("ascii") + b"\n",
        "after-format": fmt.encode("ascii") + b"\n",
        "before-head": head.encode("ascii") + b"\n",
        "after-head": head.encode("ascii") + b"\n",
        "before-top": workspace.encode("utf-8") + b"\n",
        "after-top": workspace.encode("utf-8") + b"\n",
    }
    need(all(streams[label]["stdout"] == expected for label, expected in short.items()), "CHECKOUT_OBSERVATION")
    return ids


def packet_plan(fmt, width, root, listing, request, sizes, body):
    need(
        type(request) is bytes
        and 0 < len(request) <= MAX_REQUEST
        and type(sizes) is bytes
        and 0 < len(sizes) <= 2 * 1024**2
        and type(body) is bytes
        and 0 < len(body) <= host.MAX_CAPTURE,
        "PACKET_EXTENT",
    )
    rows = coverage.parse_listing(fmt, listing)
    nodes = coverage.verify_native_trees(fmt, root, rows)
    # Exact same order as the observed old native reader: sorted tracked path,
    # distinct native blob OID. External gitlinks are never fetched.
    ids = list(dict.fromkeys(h for _, (_, kind, h) in sorted(rows.items()) if kind == b"blob"))
    need(0 < len(ids) <= coverage.MAX_ROWS and all(route.oid(h, width) for h in ids), "PACKET_IDS")
    need(request == b"".join(h.encode("ascii") + b"\n" for h in ids), "PACKET_REQUEST")
    need(sizes.endswith(b"\n"), "PACKET_SIZES")
    lines = sizes[:-1].split(b"\n")
    need(len(lines) == len(ids), "PACKET_SIZES")
    expected = []
    total = 0
    extent = 0
    for oid, line in zip(ids, lines, strict=True):
        match = re.fullmatch(re.escape(oid.encode("ascii")) + b" blob (0|[1-9][0-9]{0,8})", line)
        need(match is not None, "PACKET_SIZE_ROW")
        n = int(match.group(1))
        need(n <= coverage.MAX_BLOB and n <= host.MAX_PAYLOAD - total, "PACKET_BODY_CAP")
        header = (oid + " blob " + str(n) + "\n").encode("ascii")
        need(len(header) + n + 1 <= host.MAX_CAPTURE - extent, "PACKET_CAPTURE_CAP")
        total += n
        extent += len(header) + n + 1
        expected.append((oid, n, header))
    need(extent == len(body) and total <= coverage.MAX_UNIQUE_BYTES, "PACKET_FRAMING_EXTENT")
    return expected, nodes, total


def packet_reader(expected, body):
    # Pure bounded bytes only. No path, descriptor, supplier callback or IO.
    # Return only a fixed iterator to the previously qualified pure census.
    index = 0
    cursor = 0

    def reader(oid):
        nonlocal index, cursor
        need(index < len(expected) and oid == expected[index][0], "PACKET_ORDER")
        _, n, header = expected[index]
        need(len(header) <= len(body) - cursor and body[cursor : cursor + len(header)] == header, "PACKET_HEADER")
        start = cursor + len(header)
        need(n < len(body) - start and body[start + n : start + n + 1] == b"\n", "PACKET_BODY_END")
        cursor = start + n + 1
        index += 1

        def chunks():
            for at in range(start, start + n, 1024**2):
                yield body[at : min(at + 1024**2, start + n)]

        return n, chunks()

    def finish():
        need(index == len(expected) and cursor == len(body), "PACKET_EOF")

    return reader, finish


def validate_current(
    event_raw, env, workspace, owner, config_raw, observer_raw, census_raw, coverage_raw, child_raws, streams, request
):
    """Pure current receipt relation; actual same-held origin remains external."""
    try:
        admitted, event, fmt, width = context(event_raw, env, workspace, owner)
        repo, head = event["repository"], event["head"]
        observer = json_record(observer_raw, MAX_META)
        keys(
            observer,
            (
                "provider",
                "eventEvidence",
                "eventAdmission",
                "checkoutConfig",
                "source",
                "tools",
                "children",
                "census",
                "coverage",
                "scanner",
                "upload",
            ),
            "OBSERVER_SHAPE",
        )
        need(
            coverage.canonical(observer["provider"]) == coverage.canonical(expected_provider(event))
            and coverage.canonical(observer["eventEvidence"])
            == coverage.canonical(
                {
                    "bytes": len(event_raw),
                    "sha256": coverage.sha256(event_raw),
                }
            )
            and coverage.canonical(observer["eventAdmission"]) == coverage.canonical(admitted)
            and observer["scanner"] == observer["upload"] == "NO",
            "OBSERVER_CONTEXT",
        )
        need(
            type(observer["provider"]["attempt"]) is int
            and type(observer["eventAdmission"]["attempt"]) is int
            and type(observer["eventAdmission"]["public"]) is bool
            and type(observer["eventEvidence"]["bytes"]) is int,
            "OBSERVER_CONTEXT_TYPES",
        )
        need(type(config_raw) is bytes and 0 < len(config_raw) <= 16384, "CONFIG_EXTENT")
        cfg = host.checkout_config(config_raw, repo, fmt)
        need(
            coverage.canonical(observer["checkoutConfig"])
            == coverage.canonical({"identity": pin(config_raw), "shape": cfg}),
            "CONFIG_JOIN",
        )
        need(coverage.canonical(observer["tools"]) == coverage.canonical(TOOL_PINS), "TOOL_PINS")
        keys(observer["source"], SOURCE_ROLES, "SOURCE_ROSTER")
        ids = child_relation(observer, child_raws, streams, request, workspace, fmt, head, owner)
        # Reconstruct the actual source census from captured exact native
        # commit/listing/objects. No successful workflow status alone counts.
        commit = streams["commit"]["stdout"]
        listing = streams["listing"]["stdout"]
        sizes = streams["batch-check"]["stdout"]
        body = streams["batch"]["stdout"]
        root = coverage.commit_tree(fmt, head, commit)
        need(event_route.commit_identity(fmt, width, head, commit)[0] == root, "COMMIT_JOIN")
        expected, nodes, payload = packet_plan(fmt, width, root, listing, request, sizes, body)
        reader, finish = packet_reader(expected, body)
        rebuilt = coverage.census(admitted, commit, listing, reader)
        finish()
        need(
            rebuilt["tree"] == root
            and rebuilt["treeObjects"] == nodes
            and rebuilt["uniqueBlobs"] == len(expected)
            and rebuilt["uniqueBytes"] == payload,
            "REBUILT_COUNTS",
        )
        need(
            json_record(census_raw, MAX_META) == rebuilt and census_raw == coverage.canonical(rebuilt), "REBUILT_CENSUS"
        )
        aggregate = coverage.public_census(rebuilt)
        status = coverage.coverage(rebuilt, None)
        need(
            coverage.canonical(observer["census"]) == coverage.canonical(aggregate)
            and coverage.canonical(observer["coverage"]) == coverage.canonical(status)
            and json_record(coverage_raw, MAX_META) == status
            and coverage_raw == coverage.canonical(status)
            and status["state"] == "UNASSESSED_NOT_ENROLLED"
            and status["findings"] is None
            and status["repositoryCoverage"] == "UNASSESSED"
            and status["uploadAuthorized"] is False,
            "REBUILT_SCOPE",
        )
        material = {row["path"]: row for row in rebuilt["rows"]}
        for role in SOURCE_ROLES:
            value = observer["source"][role]
            need(type(value) is list and len(value) == 2, "SOURCE_PIN_SHAPE")
            cp = strong_pin(value[0], 64 * 1024**2)
            observed = material.get(role)
            need(
                observed is not None and observed["mode"] == "100644" and [observed["bytes"], observed["sha256"]] == cp,
                "SOURCE_BODY_JOIN",
            )
            identity = stamp(value[1], owner, cp[0], False)
            need(identity not in ids, "SOURCE_ALIAS")
            ids.add(identity)
        # Future outer must separately verify exact approved source bytes and
        # every held stamp/receipt again, then feed the R1 projection.
        return {
            "schema": SCHEMA,
            "state": "CURRENT_RECEIPT_RELATION",
            "event": event,
            "repository": repo,
            "objectFormat": fmt,
            "head": head,
            "tree": root,
            "run": event["run"],
            "attempt": 1,
            "receiptSHA256": coverage.sha256(observer_raw),
            "censusSHA256": rebuilt["censusSHA256"],
            "leaves": rebuilt["trackedLeaves"],
            "nodes": nodes,
            "uniqueBlobs": len(expected),
            "uniqueBytes": payload,
            "children": len(LABELS),
            "sourceRoles": len(SOURCE_ROLES),
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
    except Hold as error:
        return refusal(str(error))
    except (event_route.Hold, route.Hold, TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return refusal("FIXED_RELATION_REFUSAL")


def refusal(reason):
    return {
        "schema": SCHEMA,
        "state": "HOLD_INPUT",
        "reason": reason,
        "sourceAuthority": "UNASSESSED",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }
