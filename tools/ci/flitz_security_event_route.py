"""Original pure adapter for common FLITZ event and native source evidence.

No I/O, Git, process, scanner, network, upload or permission. Matching identity
and complete pure arithmetic cannot establish external source/receipt origin.
"""

import re
from collections import Counter

import flitz_security_coverage as coverage
import flitz_security_route as route

EVENT = "flitz-native-route-event/1"
OUTPUT = "flitz-native-route-shadow/1"
GATE = "flitz-native-route-terminal-evidence/1"
MAX_EVENT_BYTES = 16384
MAX_PARENT = 64
MAX_COMMIT = 2 * 1024**2
CURRENT_ROLES = {
    # Extent, SHA256, native SHA1, native SHA256. The hosted outer must
    # independently re-observe the actual held source, not trust this table.
    "tools/ci/flitz_security_coverage.py": (
        17471,
        "e5b42e9d781ad35b0fba3fa9285121875d368350692b5ec56867b19cefc4e668",
        "23854ba3d88333c5247cffab01a7570545c3fd43",
        "66f3e67ad4dbb27868b872572d5c4c5ce3c11f906b7fec3b80ff6cdcc238ef75",
    ),
    "tools/ci/flitz_native_coverage_hosted.py": (
        47191,
        "ffdef1d472a22ac5ed7bded2cacce2f85cb36d106585c92e8b8d83c80d4d3e8e",
        "3613cbd541a3e3fc78133168b967f090b6babb0a",
        "42278268a19a89b8babeae46ae1e442c73b9b13cfb02c126750e429f9b1485fd",
    ),
    "tools/ci/flitz_security_route.py": (
        20753,
        "ce73c9cf5decc002100120b613c58de775a9496a694bade541348b4df928d551",
        "831cd27452f15f906626b6b01c2728dc0746bbf8",
        "7e41451f5d8b780b9bbf3af308c3c92a8f332fffefc2a9ea9f087fbbc65f65ab",
    ),
    "tools/ci/test_flitz_security_route.py": (
        21656,
        "418163b03bfd7c2b1420b1c0243344b5389481152e19f405df1d868dff18c597",
        "79a4b8014703c1fffb685e748c1bcc4a57bfbfd6",
        "5fdee50c27fd27408fa7ac9e7c5581a2267666239269f84a5eabae2ccde0da9d",
    ),
}
POLICY = {
    "schema": "flitz-common-shadow-source-policy/1",
    "methods": list(route.METHODS),
    "enrolled": ["source-census"],
    "sourcePinsSHA256": route.digest(route.canonical(CURRENT_ROLES)),
    "graph": "UNASSESSED",
    "source": "EXTERNAL_PRECONDITION",
    "scanner": False,
    "upload": False,
    "newSkip": False,
}
POLICY_SHA256 = route.digest(route.canonical(POLICY))
CENSUS_KEYS = (
    "schema",
    "repository",
    "format",
    "head",
    "ref",
    "tree",
    "treeObjects",
    "trackedLeaves",
    "uniqueBlobs",
    "uniqueBytes",
    "roleBytes",
    "classCounts",
    "rows",
    "analyzerCoverage",
    "rawTransport",
    "censusSHA256",
)


class Hold(ValueError):
    """Fixed refusal label, never input data."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def integer(value, cap):
    return type(value) is int and 0 <= value <= cap


def exact_keys(obj, keys, reason):
    need(type(obj) is dict and set(obj) == set(keys), reason)
    return obj


def event_record(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_EVENT_BYTES, "EVENT_EXTENT")
    event = route.decode(raw)
    exact_keys(
        event,
        (
            "schema",
            "repository",
            "format",
            "head",
            "workflowSHA",
            "ref",
            "event",
            "run",
            "attempt",
            "public",
            "forced",
            "deleted",
            "created",
            "before",
            "after",
            "expectedHead",
        ),
        "EVENT_SHAPE",
    )
    repo = event["repository"]
    need(type(repo) is str and repo in route.PROFILES, "EVENT_REPOSITORY")
    fmt, width = route.PROFILES[repo]
    head = event["head"]
    need(
        event["schema"] == EVENT
        and event["format"] == fmt
        and route.oid(head, width)
        and event["workflowSHA"] == head
        and event["ref"] == "refs/heads/main"
        and event["public"] is True
        and event["forced"] is False
        and event["deleted"] is False
        and type(event["attempt"]) is int
        and event["attempt"] == 1
        and type(event["run"]) is str
        and re.fullmatch(r"[1-9][0-9]{0,31}", event["run"]) is not None,
        "EVENT_AUTHORITY",
    )
    name = event["event"]
    need(type(name) is str and name in ("push", "workflow_dispatch", "schedule"), "EVENT_KIND")
    if name == "push":
        before = event["before"]
        need(
            type(before) is str
            and re.fullmatch(r"[0-9a-f]{" + str(width) + r"}", before) is not None
            and type(event["created"]) is bool
            and event["created"] == (before == "0" * width)
            and before != head
            and event["after"] == head
            and event["expectedHead"] is None,
            "EVENT_PUSH",
        )
    else:
        need(
            event["created"] is None
            and event["before"] is None
            and event["after"] is None
            and event["expectedHead"] == (head if name == "workflow_dispatch" else None),
            "EVENT_FULL",
        )
    return event, fmt, width


def commit_identity(fmt, width, head, raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_COMMIT and route.oid(head, width), "COMMIT_EXTENT")
    need(coverage.native(fmt, "commit", raw) == head, "COMMIT_NATIVE")
    header, separator, _message = raw.partition(b"\n\n")
    need(bool(separator) and b"\0" not in header and b"\r" not in header, "COMMIT_HEADER")
    lines = header.split(b"\n")
    need(0 < len(lines) <= 16384 and lines[0].startswith(b"tree "), "COMMIT_TREE")
    tree = lines[0][5:].decode("ascii", "strict")
    need(route.oid(tree, width), "COMMIT_TREE")
    parents = []
    tail = False
    for line in lines[1:]:
        # Only the normal consecutive parent records immediately following
        # the tree can establish the first-parent relation. Other headers
        # (including signature continuations) remain opaque.
        if line.startswith(b"parent "):
            parent = line[7:].decode("ascii", "strict")
            need(not tail and route.oid(parent, width) and parent not in parents, "COMMIT_PARENT")
            need(len(parents) < MAX_PARENT, "COMMIT_PARENT_CAP")
            parents.append(parent)
        else:
            need(
                not line.startswith((b"tree ", b"tree\t", b"parent\t")) and line not in (b"tree", b"parent"),
                "COMMIT_HEADER",
            )
            tail = True
    need(coverage.commit_tree(fmt, head, raw) == tree, "COMMIT_TREE")
    return tree, tuple(parents)


def native_tree(rows, fmt, width):
    # The route validator has already closed path/prefix aliases and modes.
    # Empty native directories cannot be reconstructed from leaf rows; their
    # missing identity is an explicit HOLD, never a partial native proof.
    dirs = {"": {}}
    for path, mode, native, _size in rows:
        need(route.safe_path(path) and mode in route.MODES and route.oid(native, width), "TREE_ROW")
        parts = path.split("/")
        parent = ""
        for part in parts[:-1]:
            child = part if not parent else parent + "/" + part
            kids = dirs[parent]
            row = ("40000", child)
            need(part not in kids or kids[part] == row, "TREE_PREFIX")
            kids[part] = row
            if child not in dirs:
                need(len(dirs) < route.MAX_PREFIXES, "TREE_CAP")
                dirs[child] = {}
            parent = child
        need(parts[-1] not in dirs[parent], "TREE_DUPLICATE")
        dirs[parent][parts[-1]] = (mode, native)
    hashes = {}
    for parent in sorted(dirs, key=lambda x: (x.count("/") + bool(x), x), reverse=True):
        kids = dirs[parent]
        need(bool(kids), "TREE_EMPTY")
        order = sorted(kids, key=lambda x: (x + ("/" if kids[x][0] == "40000" else "")).encode("ascii"))
        body = bytearray()
        for name in order:
            mode, value = kids[name]
            native = hashes[value] if mode == "40000" else value
            body.extend((mode + " " + name).encode("ascii") + b"\0" + bytes.fromhex(native))
        hashes[parent] = coverage.native(fmt, "tree", bytes(body))
    return hashes[""], len(dirs)


def project_census(raw, repo, fmt, width, head, tree, current):
    need(type(current) is bool and type(raw) is bytes and 0 < len(raw) <= route.MAX_BODY, "CENSUS_EXTENT")
    c = route.decode(raw)
    exact_keys(c, CENSUS_KEYS, "CENSUS_SHAPE")
    need(
        raw == coverage.canonical(c)
        and c["schema"] == "flitz-native-source-census/1"
        and c["repository"] == repo
        and c["format"] == fmt
        and c["head"] == head
        and c["ref"] == "refs/heads/main"
        and c["tree"] == tree
        and c["analyzerCoverage"] == "UNASSESSED"
        and c["rawTransport"] == "NO",
        "CENSUS_IDENTITY",
    )
    body = {k: v for k, v in c.items() if k != "censusSHA256"}
    need(
        route.strong(c["censusSHA256"]) and coverage.sha256(coverage.canonical(body)) == c["censusSHA256"],
        "CENSUS_DIGEST",
    )
    rows = c["rows"]
    need(
        type(rows) is list
        and 0 < len(rows) <= route.MAX_ROWS
        and integer(c["trackedLeaves"], route.MAX_ROWS)
        and c["trackedLeaves"] == len(rows)
        and integer(c["treeObjects"], route.MAX_PREFIXES)
        and c["treeObjects"] > 0
        and integer(c["uniqueBlobs"], route.MAX_ROWS)
        and integer(c["uniqueBytes"], coverage.MAX_UNIQUE_BYTES)
        and integer(c["roleBytes"], 4 * coverage.MAX_UNIQUE_BYTES),
        "CENSUS_COUNT",
    )
    projected = []
    by_path = {}
    unique = {}
    counts = Counter()
    role_bytes = 0
    unique_bytes = 0
    previous = ""
    for row in rows:
        need(type(row) is dict, "CENSUS_ROW")
        mode = row.get("mode")
        keys = ("path", "mode", "native", "bytes", "sha256", "classes")
        exact_keys(row, keys + ("externalCommit",) if mode == "160000" else keys, "CENSUS_ROW")
        path, mode, native, size = route.row_value([row["path"], mode, row["native"], row["bytes"]], width)
        need(path > previous and path not in by_path, "CENSUS_ORDER")
        previous = path
        need(
            type(row["classes"]) is list and row["classes"] == coverage.classes(path, mode.encode("ascii")),
            "CENSUS_CLASSES",
        )
        counts.update(row["classes"])
        if mode == "160000":
            need(
                size is None and row["sha256"] is None and row["externalCommit"] == "UNASSESSED_NO_FETCH",
                "CENSUS_EXTERNAL",
            )
        else:
            need(integer(size, coverage.MAX_BLOB) and route.strong(row["sha256"]), "CENSUS_BLOB")
            pin = (size, row["sha256"])
            if native in unique:
                need(unique[native] == pin, "CENSUS_OBJECT_ALIAS")
            else:
                need(size <= coverage.MAX_UNIQUE_BYTES - unique_bytes, "CENSUS_UNIQUE_CAP")
                unique[native] = pin
                unique_bytes += size
            need(size <= 4 * coverage.MAX_UNIQUE_BYTES - role_bytes, "CENSUS_ROLE_CAP")
            role_bytes += size
        by_path[path] = row
        projected.append([path, mode, native, size])
    need(
        type(c["classCounts"]) is dict
        and all(integer(v, route.MAX_ROWS) for v in c["classCounts"].values())
        and c["classCounts"] == dict(counts)
        and (len(unique), unique_bytes, role_bytes) == (c["uniqueBlobs"], c["uniqueBytes"], c["roleBytes"]),
        "CENSUS_COUNT",
    )
    roster_sha = route.digest(route.canonical(projected))
    route.census_rows(projected, width, roster_sha)
    need(native_tree(projected, fmt, width) == (tree, c["treeObjects"]), "CENSUS_NATIVE_TREE")
    if current:
        native_index = 2 if width == 40 else 3
        for path, pin in CURRENT_ROLES.items():
            row = by_path.get(path)
            need(
                row is not None
                and row["mode"] == "100644"
                and (row["bytes"], row["sha256"], row["native"]) == (pin[0], pin[1], pin[native_index]),
                "CENSUS_CURRENT_SOURCE_ROLE",
            )
    return {"head": head, "tree": tree, "rosterSHA256": roster_sha, "rows": projected}, unique


def prior_record(prior):
    exact_keys(prior, ("state", "receiptSHA256"), "PRIOR_SHAPE")
    state, receipt = prior["state"], prior["receiptSHA256"]
    need(type(state) is str and state in ("NOT_REQUESTED", "KNOWN_MISSING", "COMPLETE_HELD"), "PRIOR_STATE")
    need(receipt is None if state == "NOT_REQUESTED" else route.strong(receipt), "PRIOR_RECEIPT")
    return state


def delta(old, new, width):
    a = route.census(old, width)
    b = route.census(new, width)
    records = []
    for path in sorted(a.keys() | b.keys()):
        left, right = a.get(path), b.get(path)
        if left == right:
            continue
        need(len(records) < route.MAX_DIFF, "DELTA_CAP")
        records.append(
            {
                "status": "A" if left is None else "D" if right is None else "M",
                "old": None if left is None else [path, *left],
                "new": None if right is None else [path, *right],
            }
        )
    route.changed_paths(a, b, records, width)
    return records


def method_profiles(repo):
    need(type(repo) is str and repo in route.PROFILES, "METHOD_REPOSITORY")
    return {
        method: {
            "state": "ENROLLED" if method == "source-census" else "HOLD_UNQUALIFIED",
            "profileSHA256": route.digest(
                route.canonical(
                    {
                        "schema": "flitz-shadow-method-profile/1",
                        "repository": repo,
                        "method": method,
                        "policySHA256": POLICY_SHA256,
                        "authority": "EXTERNAL_PRECONDITION_SHADOW_ONLY",
                    }
                )
            ),
        }
        for method in route.METHODS
    }


def derive(event_raw, commit_raw, census_raw, current_receipt, prior, prior_commit=None, prior_census=None):
    """Build conservative route intent only from externally authenticated inputs."""
    try:
        event, fmt, width = event_record(event_raw)
        repo, head = event["repository"], event["head"]
        need(route.strong(current_receipt), "CURRENT_RECEIPT")
        tree, parents = commit_identity(fmt, width, head, commit_raw)
        current, current_unique = project_census(census_raw, repo, fmt, width, head, tree, True)
        state = prior_record(prior)
        before = None
        records = None
        name = event["event"]
        if name != "push":
            comparison = "MANUAL" if name == "workflow_dispatch" else "PERIODIC"
            reason = "FULL_EVENT"
        elif event["created"]:
            comparison, reason = "INITIAL", "INITIAL_EVENT"
        elif not parents or parents[0] != event["before"]:
            comparison, reason = "UNAVAILABLE", "BEFORE_NOT_IMMEDIATE_FIRST_PARENT"
        elif state == "KNOWN_MISSING":
            comparison, reason = "UNAVAILABLE", "KNOWN_IMMEDIATE_PARENT_MISSING"
        else:
            need(state == "COMPLETE_HELD", "PRIOR_IMMEDIATE_UNOBSERVED")
            comparison, reason = "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT"
            old_head = event["before"]
            old_tree, _ = commit_identity(fmt, width, old_head, prior_commit)
            before, old_unique = project_census(prior_census, repo, fmt, width, old_head, old_tree, False)
            for native in current_unique.keys() & old_unique.keys():
                need(current_unique[native] == old_unique[native], "PAIR_OBJECT_ALIAS")
            records = delta(before, current, width)
        if comparison != "COMPLETE_ANCESTOR":
            expected = "KNOWN_MISSING" if reason == "KNOWN_IMMEDIATE_PARENT_MISSING" else "NOT_REQUESTED"
            need(state == expected and prior_commit is None and prior_census is None, "PRIOR_UNEXPECTED_INPUT")
        profiles = method_profiles(repo)
        doc = {
            "schema": route.SCHEMA,
            "repository": repo,
            "objectFormat": fmt,
            "event": name,
            "ref": "refs/heads/main",
            "comparison": comparison,
            "policySHA256": POLICY_SHA256,
            "current": current,
            "before": before,
            "diff": records,
            "configuration": None,
            "methods": profiles,
        }
        raw = route.canonical(doc)
        need(len(raw) <= route.MAX_BODY, "ROUTE_INPUT_CAP")
        result = route.route(raw)
        need(
            result["state"] == "SHADOW_ROUTE_INTENT"
            and result["broadConfiguredRequired"] is True
            and result["sourceAuthority"] == "EXTERNAL_PRECONDITION"
            and result["actualCoverage"] == "UNASSESSED"
            and result["uploadAuthorized"] is False
            and result["invocationAuthorized"] is False
            and result["newSkipAuthorized"] is False
            and result["existingMethodRetained"] is True,
            "ROUTE_REFUSAL",
        )
        return {
            "schema": OUTPUT,
            "state": "SHADOW_ROUTE_INTENT",
            "reason": reason,
            "repository": repo,
            "objectFormat": fmt,
            "head": head,
            "tree": tree,
            "run": event["run"],
            "attempt": 1,
            "currentReceiptSHA256": current_receipt,
            "priorReceiptSHA256": prior["receiptSHA256"],
            "currentLeaves": len(current["rows"]),
            "priorLeaves": None if before is None else len(before["rows"]),
            "inputSHA256": route.digest(raw),
            "route": result,
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
    except Hold as error:
        return hold_result(str(error))
    except (route.Hold, TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return hold_result("FIXED_SOURCE_REFUSAL")


def hold_result(reason):
    return {
        "schema": OUTPUT,
        "state": "HOLD_INPUT",
        "reason": reason,
        "broadConfiguredRequired": True,
        "sourceAuthority": "UNASSESSED",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }


def terminal_gate(intent, receipts):
    """Status is not coverage; explicit independent complete method receipts are required."""
    try:
        need(
            type(intent) is dict and intent.get("schema") == OUTPUT and intent.get("state") == "SHADOW_ROUTE_INTENT",
            "GATE_INTENT",
        )
        repo = intent["repository"]
        profiles = method_profiles(repo)
        fmt, width = route.PROFILES[repo]
        head, tree = intent["head"], intent["tree"]
        need(intent["objectFormat"] == fmt and route.oid(head, width) and route.oid(tree, width), "GATE_NATIVE")
        routed = intent["route"]
        need(
            type(routed) is dict
            and routed.get("state") == "SHADOW_ROUTE_INTENT"
            and routed.get("repository") == repo
            and routed.get("head") == head
            and routed.get("tree") == tree
            and routed.get("policySHA256") == POLICY_SHA256
            and intent.get("sourceAuthority") == "EXTERNAL_PRECONDITION"
            and route.strong(intent.get("currentReceiptSHA256"))
            and intent.get("actualCoverage") == "UNASSESSED"
            and intent.get("invocationAuthorized") is False
            and intent.get("uploadAuthorized") is False
            and intent.get("newSkipAuthorized") is False,
            "GATE_SUBJECT",
        )
        methods = routed["methods"]
        exact_keys(methods, route.METHODS, "GATE_METHODS")
        # This fixed graph-null R1 policy is closed, not a bypass by a supplied intent.
        expected = dict.fromkeys(route.METHODS, "HOLD_UNQUALIFIED")
        expected.update(
            {
                "source-census": "REQUIRED_CURRENT",
                "dependency-review": "NOT_EVENT_APPLICABLE",
                "clang-configured": "HOLD_GRAPH_UNASSESSED",
                "greenbone": "HOLD_TARGET_AUTHORITY",
                "vulnetix-supplier-hold": "HOLD_SUPPLIER_AUTHORITY",
                "deepsource-service-hold": "HOLD_SERVICE_QUOTA_AUTHORITY",
            }
        )
        need(methods == expected, "GATE_METHOD_POLICY")
        need(type(receipts) is list and len(receipts) <= len(route.METHODS), "GATE_RECEIPT_CAP")
        by_method = {}
        for receipt in receipts:
            exact_keys(
                receipt,
                (
                    "method",
                    "jobState",
                    "receiptState",
                    "head",
                    "tree",
                    "profileSHA256",
                    "receiptSHA256",
                    "knownRetired",
                ),
                "GATE_RECEIPT",
            )
            method = receipt["method"]
            need(type(method) is str and method in expected and method not in by_method, "GATE_RECEIPT_ROSTER")
            need(
                type(receipt["jobState"]) is str
                and receipt["jobState"] in ("success", "failure", "cancelled", "skipped", "pending", "unknown")
                and type(receipt["receiptState"]) is str
                and receipt["receiptState"] in ("COMPLETE_QUALIFIED_EXTERNAL", "PARTIAL", "ABSENT", "UNKNOWN")
                and type(receipt["knownRetired"]) is bool
                and (receipt["head"] is None or route.oid(receipt["head"], width))
                and (receipt["tree"] is None or route.oid(receipt["tree"], width))
                and (receipt["profileSHA256"] is None or route.strong(receipt["profileSHA256"]))
                and (receipt["receiptSHA256"] is None or route.strong(receipt["receiptSHA256"])),
                "GATE_RECEIPT_TYPES",
            )
            by_method[method] = receipt
        states = {}
        for method in route.METHODS:
            row = by_method.get(method)
            if expected[method] == "NOT_EVENT_APPLICABLE":
                states[method] = "NOT_EVENT_APPLICABLE" if row is None else "HOLD_UNEXPECTED_RECEIPT"
            elif row is None:
                states[method] = "HOLD_EXPECTED_RECEIPT_ABSENT"
            elif row["jobState"] == "skipped":
                states[method] = "HOLD_JOB_SKIPPED"
            elif row["jobState"] != "success":
                states[method] = "HOLD_JOB_NOT_SUCCESS"
            elif expected[method] != "REQUIRED_CURRENT":
                states[method] = "HOLD_METHOD_POLICY"
            elif row["receiptState"] != "COMPLETE_QUALIFIED_EXTERNAL" or not row["knownRetired"]:
                states[method] = "HOLD_INCOMPLETE_RECEIPT"
            elif (
                row["head"] != head
                or row["tree"] != tree
                or row["profileSHA256"] != profiles[method]["profileSHA256"]
                or row["receiptSHA256"] != intent["currentReceiptSHA256"]
            ):
                states[method] = "HOLD_STALE_RECEIPT"
            else:
                states[method] = "OBSERVED_METHOD_SCOPE_EXTERNAL_PRECONDITION"
        return {
            "schema": GATE,
            "state": "HOLD_EXPECTED_METHODS",
            "expectedMethods": len(route.METHODS),
            "methods": states,
            "observedMethodScopes": sum(x == "OBSERVED_METHOD_SCOPE_EXTERNAL_PRECONDITION" for x in states.values()),
            "heldMethods": sum(x.startswith("HOLD_") for x in states.values()),
            "notEventApplicable": sum(x == "NOT_EVENT_APPLICABLE" for x in states.values()),
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
    except (Hold, route.Hold, TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return {
            "schema": GATE,
            "state": "HOLD_INPUT",
            "expectedMethods": len(route.METHODS),
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
