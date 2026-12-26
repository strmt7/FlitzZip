"""Shared configured-graph shadow adapter for the three FLITZ repositories.

Pure authored source only. The caller must independently obtain native-source,
configuration, dependency and tool receipts before choosing exact pins. This
adapter checks their structure and joins; it never authenticates an external
producer, executes a tool, authorizes a skip, scans code or uploads a report.
"""

from __future__ import annotations

import re

import flitz_security_route as route

SCHEMA = "flitz-configured-graph-receipt/1"
OUTPUT = "flitz-configured-graph-shadow/1"
KEY_DOMAIN = "flitz-configured-occurrence-key/1"
PROFILES = {
    "ZIP_LINUX_CPU": ("strmt7/FlitzZip", 17),
    "FS_BASELINE_LINUX_CPU": ("strmt7/FlitzFS", 21),
    "FS_EXTENDED_LINUX_CPU": ("strmt7/FlitzFS", 21),
    "FS_RECEIPTS_EXTENDED_LINUX_CPU": ("strmt7/FlitzFS", 21),
    "RAM_FIXED7_LINUX_CPU": ("strmt7/FlitzRAM", 7),
    "RAM_EXISTING_TWO_LINUX_CPU": ("strmt7/FlitzRAM", 2),
}
C_SUFFIXES = frozenset({".c"})
CXX_SUFFIXES = frozenset({".cc", ".cpp", ".cxx", ".c++"})
CPU_SUFFIXES = C_SUFFIXES | CXX_SUFFIXES
MAX_FLAGS = 256
MAX_FLAG_BYTES = 16384
MAX_TARGET = 128
MAX_EXTERNAL = 100000
MAX_SHARDS = 256
CONTEXT_FIELDS = (
    "repository",
    "objectFormat",
    "head",
    "tree",
    "rosterSHA256",
    "sourceReceiptSHA256",
    "run",
    "attempt",
    "profile",
    "manifestSHA256",
    "compilerSHA256",
    "stockSHA256",
    "configAuthoritySHA256",
    "policySHA256",
    "candidateSHA256",
)
PIN_FIELDS = ("bytes", "sha256", "context", "configured", "distinctTU", "candidateCount", "shards")
SHARD_FIELDS = ("index", "jobRole", "start", "stop", "receiptSHA256")
UNIT_FIELDS = (
    "ordinal",
    "key",
    "tu",
    "target",
    "language",
    "object",
    "directory",
    "flags",
    "dependencies",
    "dependencyReceiptSHA256",
    "boundarySHA256",
    "generatedEdges",
    "protectedEdges",
    "vendorEdges",
    "naturalRetired",
    "dualEOF",
    "sourceRepeated",
    "toolRepeated",
)


class Hold(ValueError):
    """Fixed refusal reason, never an input pathname or value."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def shape(value, keys, reason):
    need(type(value) is dict and set(value) == set(keys), reason)
    return value


def integer(value, low, high):
    return type(value) is int and low <= value <= high


def strong(value):
    return route.strong(value)


def exact_raw(raw, pin, cap, reason):
    need(
        type(raw) is bytes
        and shape(pin, ("bytes", "sha256"), reason)
        and integer(pin["bytes"], 1, cap)
        and len(raw) == pin["bytes"]
        and strong(pin["sha256"])
        and route.digest(raw) == pin["sha256"],
        reason,
    )
    obj = route.decode(raw)
    need(route.canonical(obj) == raw, "GRAPH_CANONICAL")
    return obj


def target(value):
    return (
        type(value) is str
        and 0 < len(value) <= MAX_TARGET
        and re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.+-]*", value) is not None
    )


def flags(value):
    # No command line is executed or emitted. The producer must normalize its
    # already validated ordered flags into this finite typed vocabulary.
    # An otherwise unrepresentable validated token may be bound by its
    # canonical digest, never pasted as an executable string or a raw path.
    need(type(value) is list and 0 < len(value) <= MAX_FLAGS, "GRAPH_FLAGS")
    out = []
    cost = 0
    for row in value:
        need(type(row) is list and len(row) == 2, "GRAPH_FLAG_SHAPE")
        kind, data = row
        need(type(kind) is str and type(data) is str and data.isascii(), "GRAPH_FLAG_TYPE")
        if kind == "TOKEN_SHA256":
            good = strong(data)
        elif kind == "REPO_INCLUDE":
            good = route.safe_path(data)
        elif kind == "STOCK_ROLE":
            good = re.fullmatch(r"[A-Z][A-Z0-9_]{0,63}", data) is not None
        elif kind == "STANDARD":
            good = data in ("c11", "c17", "c23", "c++17", "c++20", "c++23", "c++26")
        elif kind == "SWITCH":
            good = re.fullmatch(r"-[A-Za-z][A-Za-z0-9_.+-]{0,95}", data) is not None
        elif kind == "DEFINE":
            good = re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]{0,95}(=[A-Za-z0-9_.+-]{1,128})?", data) is not None
        else:
            good = False
        need(good, "GRAPH_FLAG_VALUE")
        cost += len(kind) + len(data)
        need(cost <= MAX_FLAG_BYTES, "GRAPH_FLAG_CAP")
        out.append([kind, data])
    return out


def occurrence_key(repo, profile, unit):
    need(type(profile) is str and profile in PROFILES and PROFILES[profile][0] == repo, "GRAPH_PROFILE")
    tu, kind = unit["tu"], unit["language"]
    need(
        route.safe_path(tu)
        and type(kind) is str
        and ((kind == "C" and route.suffix(tu) in C_SUFFIXES) or (kind == "CXX" and route.suffix(tu) in CXX_SUFFIXES))
        and target(unit["target"])
        and route.safe_path(unit["object"])
        and (unit["directory"] == "." or route.safe_path(unit["directory"])),
        "GRAPH_OCCURRENCE_GEOMETRY",
    )
    # The key intentionally does not include head, run, absolute build root,
    # raw argv, dependency body or tool identity. Those are separately bound
    # by the graph context; an identical key is not proof of graph origin.
    return route.digest(
        route.canonical(
            {
                "schema": KEY_DOMAIN,
                "repository": repo,
                "profile": profile,
                "tu": tu,
                "target": unit["target"],
                "language": kind,
                "object": unit["object"],
                "directory": unit["directory"],
                "flags": flags(unit["flags"]),
            }
        )
    )


def context(value, repo, census, source_receipt, *, current_policy=None):
    shape(value, CONTEXT_FIELDS, "GRAPH_CONTEXT")
    fmt, width = route.PROFILES[repo]
    need(
        value["repository"] == repo
        and value["objectFormat"] == fmt
        and route.oid(value["head"], width)
        and route.oid(value["tree"], width)
        and all(value[k] == census[k] for k in ("head", "tree", "rosterSHA256"))
        and type(value["profile"]) is str
        and value["profile"] in PROFILES
        and PROFILES[value["profile"]][0] == repo
        and type(value["run"]) is str
        and re.fullmatch(r"[1-9][0-9]{0,31}", value["run"]) is not None
        and type(value["attempt"]) is int
        and value["attempt"] == 1
        and strong(source_receipt)
        and value["sourceReceiptSHA256"] == source_receipt
        and all(
            strong(value[k])
            for k in (
                "rosterSHA256",
                "manifestSHA256",
                "compilerSHA256",
                "stockSHA256",
                "configAuthoritySHA256",
                "policySHA256",
                "candidateSHA256",
            )
        )
        and (current_policy is None or value["policySHA256"] == current_policy),
        "GRAPH_CONTEXT_BINDING",
    )
    return value


def windows(ctx, count):
    width = PROFILES[ctx["profile"]][1]
    need(integer(count, 1, route.MAX_UNITS), "GRAPH_COUNT")
    if ctx["profile"] == "RAM_FIXED7_LINUX_CPU":
        need(count == 7, "GRAPH_FIXED7_COUNT")
    if ctx["profile"] == "RAM_EXISTING_TWO_LINUX_CPU":
        need(count == 2, "GRAPH_EXISTING_TWO_COUNT")
    out = [(start, min(start + width, count)) for start in range(0, count, width)]
    need(0 < len(out) <= MAX_SHARDS, "GRAPH_PARTITION_CAP")
    return out


def partitions(rows, expected, ctx, keys):
    count = len(keys)
    wanted = windows(ctx, count)
    need(
        type(rows) is list and type(expected) is list and len(rows) == len(expected) == len(wanted),
        "GRAPH_PARTITION_ROSTER",
    )
    jobs = set()
    joined = []
    for index, (row, pin, interval) in enumerate(zip(rows, expected, wanted, strict=True)):
        start, stop = interval
        shape(pin, SHARD_FIELDS, "GRAPH_SHARD_PIN")
        shape(
            row,
            SHARD_FIELDS + ("keys", "contextSHA256", "naturalRetired", "dualEOF", "sourceRepeated", "toolRepeated"),
            "GRAPH_SHARD",
        )
        need(
            type(pin["index"]) is int
            and pin["index"] == index
            and type(pin["start"]) is int
            and pin["start"] == start
            and type(pin["stop"]) is int
            and pin["stop"] == stop
            and type(pin["jobRole"]) is str
            and re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,79}", pin["jobRole"]) is not None
            and pin["jobRole"] not in jobs
            and strong(pin["receiptSHA256"])
            and all(type(row[k]) is type(pin[k]) and row[k] == pin[k] for k in SHARD_FIELDS)
            and row["contextSHA256"] == route.digest(route.canonical(ctx))
            and type(row["keys"]) is list
            and row["keys"] == keys[start:stop]
            and all(row[k] is True for k in ("naturalRetired", "dualEOF", "sourceRepeated", "toolRepeated")),
            "GRAPH_SHARD_BINDING",
        )
        jobs.add(pin["jobRole"])
        joined.extend(row["keys"])
    need(joined == keys and len(set(joined)) == count, "GRAPH_PARTITION_BIJECTION")


def checked_graph(raw, expected, repo, census, source_receipt, *, current_policy=None, run=None):
    shape(expected, PIN_FIELDS, "GRAPH_PIN")
    value = exact_raw(raw, {k: expected[k] for k in ("bytes", "sha256")}, route.MAX_BODY, "GRAPH_PIN")
    shape(value, ("schema", "context", "candidateTU", "units", "shards"), "GRAPH_SHAPE")
    need(value["schema"] == SCHEMA, "GRAPH_SCHEMA")
    ctx = context(value["context"], repo, census, source_receipt, current_policy=current_policy)
    need(
        ctx == expected["context"] and type(expected["context"]) is dict and (run is None or ctx["run"] == run),
        "GRAPH_CONTEXT_PIN",
    )
    # Comparing dictionaries alone would let bool equal integer. The pinned
    # context must itself satisfy the same strict type/profile checks.
    context(expected["context"], repo, census, source_receipt, current_policy=current_policy)
    fmt, width = route.PROFILES[repo]
    roster = route.census(census, width)
    candidate = value["candidateTU"]
    need(
        type(candidate) is list
        and integer(expected["candidateCount"], 1, route.MAX_ROWS)
        and len(candidate) == expected["candidateCount"]
        and all(
            route.safe_path(path)
            and path in roster
            and roster[path][0] in route.ORDINARY
            and route.suffix(path) in CPU_SUFFIXES
            for path in candidate
        )
        and candidate == sorted(set(candidate))
        and route.digest(route.canonical(candidate)) == ctx["candidateSHA256"],
        "GRAPH_CANDIDATE_ROSTER",
    )
    candidate_set = set(candidate)
    units = value["units"]
    need(
        type(units) is list
        and integer(expected["configured"], 1, route.MAX_UNITS)
        and len(units) == expected["configured"]
        and integer(expected["distinctTU"], 1, len(units)),
        "GRAPH_UNIT_COUNT",
    )
    by_key = {}
    objects = set()
    object_prefixes = {}
    tu_set = set()
    projection = []
    edge_count = 0
    external = dict.fromkeys(("generatedEdges", "protectedEdges", "vendorEdges"), 0)
    for ordinal, unit in enumerate(units):
        shape(unit, UNIT_FIELDS, "GRAPH_UNIT")
        need(
            type(unit["ordinal"]) is int
            and unit["ordinal"] == ordinal
            and route.safe_path(unit["tu"])
            and unit["tu"] in candidate_set
            and strong(unit["key"])
            and unit["key"] == occurrence_key(repo, ctx["profile"], unit)
            and unit["key"] not in by_key
            and unit["object"] not in objects
            and strong(unit["dependencyReceiptSHA256"])
            and strong(unit["boundarySHA256"])
            and all(unit[k] is True for k in ("naturalRetired", "dualEOF", "sourceRepeated", "toolRepeated")),
            "GRAPH_UNIT_BINDING",
        )
        deps = unit["dependencies"]
        need(
            type(deps) is list
            and 0 < len(deps) <= route.MAX_ROWS
            and edge_count <= route.MAX_EDGES - len(deps)
            and all(route.safe_path(path) and path in roster and roster[path][0] in route.ORDINARY for path in deps)
            and deps == sorted(set(deps))
            and unit["tu"] in deps,
            "GRAPH_DEPENDENCY_ROSTER",
        )
        edge_count += len(deps)
        for key in external:
            need(
                integer(unit[key], 0, MAX_EXTERNAL) and unit[key] <= MAX_EXTERNAL - external[key], "GRAPH_EXTERNAL_CAP"
            )
            external[key] += unit[key]
        # The producer's tracked vendor count is independently rejoined to
        # the conservative shared path policy; protected/generated details
        # stay in its separately selected boundary digest, never raw paths.
        vendor = sum(path.casefold().startswith(("third_party/", "vendor/", "external/")) for path in deps)
        need(unit["vendorEdges"] == vendor, "GRAPH_VENDOR_COUNT")
        # Even a Linux graph may later be compared with shared conservative
        # Win32 path policy. Reject case/file-directory aliases rather than
        # allowing two occurrence objects to collapse in a later adapter.
        parts = unit["object"].split("/")
        for depth in range(1, len(parts) + 1):
            prefix = "/".join(parts[:depth])
            identity = prefix.casefold()
            role = "file" if depth == len(parts) else "directory"
            expected_prefix = (prefix, role)
            if identity in object_prefixes:
                need(object_prefixes[identity] == expected_prefix and role != "file", "GRAPH_OBJECT_ALIAS")
            else:
                need(len(object_prefixes) < route.MAX_PREFIXES, "GRAPH_OBJECT_PREFIX_CAP")
                object_prefixes[identity] = expected_prefix
        by_key[unit["key"]] = unit
        objects.add(unit["object"])
        tu_set.add(unit["tu"])
        projection.append({"occurrence": unit["key"], "tu": unit["tu"], "dependencies": deps})
    need(len(tu_set) == expected["distinctTU"], "GRAPH_DISTINCT_TU")
    keys = [row["key"] for row in units]
    partitions(value["shards"], expected["shards"], ctx, keys)
    configured = {
        "head": ctx["head"],
        "tree": ctx["tree"],
        "rosterSHA256": ctx["rosterSHA256"],
        "manifestSHA256": ctx["manifestSHA256"],
        "toolSHA256": ctx["compilerSHA256"],
        "policySHA256": ctx["policySHA256"],
        "units": projection,
    }
    joined = route.configured(configured, census, width, roster)
    need(
        joined is not None
        and set(joined[0]) == set(by_key)
        and joined[3] == edge_count
        and len(set(candidate) - tu_set) == len(candidate) - len(tu_set),
        "GRAPH_CLASSIFIER_JOIN",
    )
    return {
        "context": ctx,
        "configured": configured,
        "units": units,
        "by_key": by_key,
        "reverse": joined[1],
        "projectedNativeUnconfigured": len(joined[2]),
        "candidateUnconfigured": len(candidate) - len(tu_set),
        "candidate": candidate,
        "distinctTU": len(tu_set),
        "edges": edge_count,
        "external": external,
        "graphSHA256": expected["sha256"],
        "shards": len(value["shards"]),
    }


def hold(reason):
    return {
        "schema": OUTPUT,
        "state": "HOLD_INPUT",
        "reason": reason,
        "broadConfiguredRequired": True,
        "actualCoverage": "UNASSESSED",
        "sourceAuthority": "UNASSESSED",
        "graphAuthority": "UNASSESSED",
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "scannerExecution": False,
        "existingMethodRetained": True,
    }


def adapt(source_raw, source_pin, current_raw, current_pin, prior_raw=None, prior_pin=None):
    """Return inert intent from independently pinned source and graph receipts.

    Source is the exact current classifier input with graph null, not a
    caller-supplied route result. A previous graph is never substituted for
    current dependency evidence. False or incomplete provenance is HOLD.
    """
    try:
        shape(
            source_pin,
            ("bytes", "sha256", "run", "attempt", "currentReceiptSHA256", "priorReceiptSHA256"),
            "SOURCE_PIN",
        )
        source = exact_raw(source_raw, {k: source_pin[k] for k in ("bytes", "sha256")}, route.MAX_BODY, "SOURCE_PIN")
        baseline = route.plan(source)
        need(
            source["configuration"] is None
            and baseline["state"] == "SHADOW_ROUTE_INTENT"
            and baseline["actualCoverage"] == "UNASSESSED"
            and baseline["invocationAuthorized"] is False
            and baseline["uploadAuthorized"] is False
            and baseline["newSkipAuthorized"] is False
            and baseline["existingMethodRetained"] is True
            and strong(source_pin["currentReceiptSHA256"])
            and type(source_pin["run"]) is str
            and re.fullmatch(r"[1-9][0-9]{0,31}", source_pin["run"]) is not None
            and type(source_pin["attempt"]) is int
            and source_pin["attempt"] == 1,
            "SOURCE_SHADOW_AUTHORITY",
        )
        repo, current, previous = source["repository"], source["current"], source["before"]
        width = route.PROFILES[repo][1]
        complete_pair = source["comparison"] == "COMPLETE_ANCESTOR"
        need(
            (complete_pair and previous is not None and strong(source_pin["priorReceiptSHA256"]))
            or (not complete_pair and source_pin["priorReceiptSHA256"] is None),
            "SOURCE_PRIOR_AUTHORITY",
        )
        need(current_raw is not None and current_pin is not None, "CURRENT_GRAPH_UNASSESSED")
        graph = checked_graph(
            current_raw,
            current_pin,
            repo,
            current,
            source_pin["currentReceiptSHA256"],
            current_policy=source["policySHA256"],
            run=source_pin["run"],
        )
        projected = {**source, "configuration": graph["configured"]}
        need(len(route.canonical(projected)) <= route.MAX_BODY, "GRAPH_PROJECTION_CAP")
        intent = route.plan(projected)
        need(
            intent["state"] == "SHADOW_ROUTE_INTENT"
            and intent["methods"]
            == {
                **baseline["methods"],
                "clang-configured": "REQUIRED_CURRENT"
                if source["methods"]["clang-configured"]["state"] == "ENROLLED"
                else "HOLD_UNQUALIFIED",
            }
            and intent["invocationAuthorized"] is False
            and intent["newSkipAuthorized"] is False
            and intent["uploadAuthorized"] is False,
            "GRAPH_CLASSIFIER_AUTHORITY",
        )
        reasons = set(intent["reasons"])
        old_graph = None
        union = set()
        current_keys = set(graph["by_key"])
        selected = set(intent["selectedOccurrences"])
        need(selected <= current_keys, "GRAPH_SELECTION_KEY")
        if not complete_pair:
            need(prior_raw is None and prior_pin is None, "PRIOR_GRAPH_UNEXPECTED")
            reasons.add("FULL_EVENT")
        elif prior_raw is None or prior_pin is None:
            need(prior_raw is None and prior_pin is None, "PRIOR_GRAPH_PARTIAL")
            reasons.add("PRIOR_GRAPH_UNASSESSED")
        else:
            old_graph = checked_graph(prior_raw, prior_pin, repo, previous, source_pin["priorReceiptSHA256"])
            old_context, now = old_graph["context"], graph["context"]
            comparable = (
                all(
                    old_context[k] == now[k]
                    for k in (
                        "profile",
                        "compilerSHA256",
                        "stockSHA256",
                        "configAuthoritySHA256",
                        "policySHA256",
                        "candidateSHA256",
                    )
                )
                and [row["key"] for row in old_graph["units"]] == [row["key"] for row in graph["units"]]
                and old_graph["candidate"] == graph["candidate"]
            )
            if not comparable:
                reasons.add("PRIOR_GRAPH_PROFILE_OR_OCCURRENCE_DRIFT")
            else:
                for key in current_keys:
                    prior_unit, current_unit = old_graph["by_key"][key], graph["by_key"][key]
                    if any(
                        prior_unit[k] != current_unit[k]
                        for k in ("boundarySHA256", "generatedEdges", "protectedEdges", "vendorEdges")
                    ):
                        reasons.add("PRIOR_GRAPH_BOUNDARY_DRIFT")
                old_rows = route.census(previous, width)
                new_rows = route.census(current, width)
                changed, exact, structural, _counts = route.changed_paths(old_rows, new_rows, source["diff"], width)
                if structural or not exact:
                    reasons.add("STRUCTURAL_OR_EMPTY_CHANGE")
                for path in changed:
                    previous_keys = old_graph["reverse"].get(path, set())
                    current_affected = graph["reverse"].get(path, set())
                    if not previous_keys <= current_keys:
                        reasons.add("PRIOR_ORPHAN_OCCURRENCE")
                    if not previous_keys and not current_affected:
                        reasons.add("OUTSIDE_BOTH_CONFIGURED_DEPENDENCIES")
                    union.update(previous_keys & current_keys)
                    union.update(current_affected)
                # Retain the current classifier's conservative result.
                # A prior-only edge can enlarge it, never narrow it.
                selected.update(union)
        if reasons or not selected:
            if not selected:
                reasons.add("NO_PROVEN_AFFECTED_OCCURRENCE")
            selected = current_keys
        ordered = [{"ordinal": row["ordinal"], "key": row["key"]} for row in graph["units"] if row["key"] in selected]
        need(
            len(ordered) == len(selected) and set(intent["selectedOccurrences"]) <= selected, "GRAPH_SELECTION_MONOTONE"
        )
        return {
            "schema": OUTPUT,
            "state": "CONFIGURED_SHADOW_INTENT",
            "repository": repo,
            "objectFormat": source["objectFormat"],
            "head": current["head"],
            "tree": current["tree"],
            "event": source["event"],
            "ref": source["ref"],
            "run": source_pin["run"],
            "attempt": 1,
            "sourceInputSHA256": source_pin["sha256"],
            "sourceReceiptSHA256": source_pin["currentReceiptSHA256"],
            "graphSHA256": graph["graphSHA256"],
            "priorGraphSHA256": None if old_graph is None else old_graph["graphSHA256"],
            "profile": graph["context"]["profile"],
            "manifestSHA256": graph["context"]["manifestSHA256"],
            "compilerSHA256": graph["context"]["compilerSHA256"],
            "stockSHA256": graph["context"]["stockSHA256"],
            "policySHA256": source["policySHA256"],
            "configuredOccurrences": len(graph["units"]),
            "distinctTU": graph["distinctTU"],
            "profileCandidateTU": len(graph["candidate"]),
            "profileUnconfiguredTU": graph["candidateUnconfigured"],
            "projectedNativeUnconfiguredTU": graph["projectedNativeUnconfigured"],
            "configuredEdges": graph["edges"],
            "boundaryCounts": graph["external"],
            "shards": graph["shards"],
            "baselineSelected": len(intent["selectedOccurrences"]),
            "priorCurrentReverseUnion": len(union),
            "selectedOccurrences": ordered,
            "broadConfiguredRequired": bool(reasons),
            "reasons": sorted(reasons),
            "methods": intent["methods"],
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "graphAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
            "scannerExecution": False,
            "existingMethodRetained": True,
        }
    except Hold as error:
        return hold(str(error))
    except (route.Hold, TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return hold("FIXED_GRAPH_REFUSAL")
