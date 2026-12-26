"""Original shared FLITZ security routing intent. No scan, I/O or publication.

This pure shadow planner requires independently authenticated complete native
source and configuration receipts from its outer. A matching tuple is not a
proof of their origin, tool rights, analysis completion or repository coverage.
"""

import hashlib
import json
import re

SCHEMA = "flitz-security-route-input/1"
OUTPUT = "flitz-security-route-intent/1"
PROFILES = {
    "strmt7/FlitzZip": ("sha1", 40),
    "strmt7/FlitzFS": ("sha1", 40),
    "strmt7/FlitzRAM": ("sha256", 64),
}
METHODS = (
    "source-census",
    "dependency-input-inventory",
    "dependency-review",
    "actionlint",
    "zizmor",
    "gitleaks",
    "trufflehog",
    "scorecard",
    "sbom",
    "semgrep",
    "devskim",
    "trivy",
    "grype",
    "osv",
    "clang-configured",
    "codeql-source",
    "native-safety-tests",
    "verified-dependency-submission",
    "greenbone",
    "vulnetix-supplier-hold",
    "deepsource-service-hold",
)
NATIVE_SUFFIXES = frozenset(
    {
        ".c",
        ".cc",
        ".cpp",
        ".cxx",
        ".c++",
        ".h",
        ".hh",
        ".hpp",
        ".hxx",
        ".inl",
        ".ipp",
        ".tpp",
        ".hip",
        ".cu",
        ".cuh",
        ".hlsl",
        ".hlsli",
        ".s",
        ".asm",
        ".rc",
    }
)
TU_SUFFIXES = frozenset(
    {
        ".c",
        ".cc",
        ".cpp",
        ".cxx",
        ".c++",
        ".hip",
        ".cu",
        ".hlsl",
        ".s",
        ".asm",
        ".rc",
    }
)
POLICY_NAMES = frozenset(
    {
        "agents.md",
        "license",
        "licensing.md",
        "security.md",
        "contributing.md",
        "readme.md",
        ".gitattributes",
        ".gitignore",
        ".semgrepignore",
        "cmakelists.txt",
        "cmakepresets.json",
        "cmakeuserpresets.json",
        "pyproject.toml",
        "cargo.toml",
        "cargo.lock",
        "go.mod",
        "go.sum",
        "package.json",
        "package-lock.json",
        "uv.lock",
        "poetry.lock",
        "pipfile",
        "pipfile.lock",
        "vcpkg.json",
        "release-dependencies.md",
        ".ruff.toml",
    }
)
ORDINARY = frozenset({"100644", "100755"})
MODES = ORDINARY | {"120000", "160000"}
FULL_COMPARISONS = frozenset({"INITIAL", "NONANCESTOR", "UNAVAILABLE", "PERIODIC", "MANUAL", "PR_READ_ONLY"})
MAX_BODY = 4 * 1024 * 1024
MAX_ROWS = 10000
MAX_DIFF = 10000
MAX_UNITS = 4096
MAX_EDGES = 100000
MAX_PATH = 1024
MAX_PREFIXES = 100000
MAX_PREFIX_BYTES = 8 * 1024 * 1024
RESERVED_COMPONENT_BASES = frozenset(
    {
        "CON",
        "PRN",
        "AUX",
        "NUL",
        "CONIN$",
        "CONOUT$",
        *(f"COM{n}" for n in range(1, 10)),
        *(f"LPT{n}" for n in range(1, 10)),
    }
)
WINDOWS_RESERVED_CHARACTERS = frozenset('<>"|?*')


class Hold(ValueError):
    """Fixed refusal reason, never an input path or value."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def shape(obj, keys, reason):
    need(type(obj) is dict and set(obj) == set(keys), reason)
    return obj


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


def strong(value):
    return type(value) is str and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def oid(value, width):
    return (
        type(value) is str
        and len(value) == width
        and re.fullmatch(r"[0-9a-f]+", value) is not None
        and any(ch != "0" for ch in value)
    )


def safe_path(path):
    if type(path) is not str or not path or path.startswith("/") or "\\" in path or ":" in path:
        return False
    try:
        size = len(path.encode("ascii", "strict"))
    except UnicodeError:
        return False
    parts = path.split("/")
    return (
        size <= MAX_PATH
        and all(32 <= ord(ch) < 127 and ch not in WINDOWS_RESERVED_CHARACTERS for ch in path)
        and len(parts) <= 64
        and all(
            part not in ("", ".", "..")
            and part.casefold() != ".git"
            and part[0] != " "
            and part[-1] not in (".", " ")
            and part.split(".", 1)[0].rstrip(" ").upper() not in RESERVED_COMPONENT_BASES
            for part in parts
        )
    )


def suffix(path):
    name = path.rsplit("/", 1)[-1].casefold()
    at = name.rfind(".")
    return name[at:] if at > 0 else ""


def row_value(row, width):
    need(type(row) is list and len(row) == 4, "ROW_SHAPE")
    path, mode, native, size = row
    need(safe_path(path) and type(mode) is str and mode in MODES and oid(native, width), "ROW_IDENTITY")
    need(size is None if mode == "160000" else type(size) is int and 0 <= size <= (1 << 63) - 1, "ROW_EXTENT")
    return path, mode, native, size


def census_rows(rows, width, expected_digest):
    need(type(rows) is list and 0 < len(rows) <= MAX_ROWS and strong(expected_digest), "CENSUS_SHAPE")
    result = {}
    folded = set()
    prefixes = {}
    prefix_bytes = 0
    for row in rows:
        path, mode, native, size = row_value(row, width)
        key = path.casefold()
        need(path not in result and key not in folded, "CENSUS_DUPLICATE_OR_ALIAS")
        folded.add(key)
        parts = path.split("/")
        for depth in range(1, len(parts) + 1):
            prefix = "/".join(parts[:depth])
            identity = prefix.casefold()
            kind = "leaf" if depth == len(parts) else "directory"
            expected = (prefix, kind)
            if identity in prefixes:
                need(prefixes[identity] == expected, "CENSUS_PREFIX_ALIAS")
            else:
                cost = len(identity.encode("utf-8")) + len(prefix.encode("utf-8"))
                need(len(prefixes) < MAX_PREFIXES and cost <= MAX_PREFIX_BYTES - prefix_bytes, "CENSUS_PREFIX_CAP")
                prefixes[identity] = expected
                prefix_bytes += cost
        result[path] = (mode, native, size)
    # This digest binds the projected roster, not the native tree object.
    ordered = [[path, *result[path]] for path in sorted(result, key=lambda value: value.encode("utf-8"))]
    need(digest(canonical(ordered)) == expected_digest, "CENSUS_DIGEST")
    return result


def census(value, width):
    shape(value, ("head", "tree", "rosterSHA256", "rows"), "CENSUS_RECORD")
    need(oid(value["head"], width) and oid(value["tree"], width), "CENSUS_NATIVE")
    return census_rows(value["rows"], width, value["rosterSHA256"])


def changed_paths(old, new, records, width):
    need(type(records) is list and len(records) <= MAX_DIFF, "DIFF_SHAPE")
    exact = {path for path in old.keys() | new.keys() if old.get(path) != new.get(path)}
    seen = set()
    related = set()
    structural = False
    counts = dict.fromkeys(("A", "M", "D", "R", "C"), 0)
    for record in records:
        shape(record, ("status", "old", "new"), "DIFF_RECORD")
        status = record["status"]
        need(type(status) is str and status in counts, "DIFF_STATUS")
        left = None if record["old"] is None else row_value(record["old"], width)
        right = None if record["new"] is None else row_value(record["new"], width)
        lp = None if left is None else left[0]
        rp = None if right is None else right[0]
        need(left is None or old.get(lp) == left[1:], "DIFF_OLD_JOIN")
        need(right is None or new.get(rp) == right[1:], "DIFF_NEW_JOIN")
        if status == "A":
            need(left is None and right is not None and rp not in old, "DIFF_ADD")
            affected = {rp}
        elif status == "D":
            need(right is None and left is not None and lp not in new, "DIFF_DELETE")
            affected = {lp}
        elif status == "M":
            need(left is not None and right is not None and lp == rp and left != right, "DIFF_MODIFY")
            affected = {lp}
            structural |= left[1] != right[1]
        elif status == "R":
            need(left is not None and right is not None and lp != rp and lp not in new and rp not in old, "DIFF_RENAME")
            affected = {lp, rp}
        else:
            need(
                left is not None
                and right is not None
                and lp != rp
                and rp not in old
                and new.get(lp) == left[1:]
                and left[1:] == right[1:],
                "DIFF_COPY",
            )
            affected = {rp}
            related.add(lp)
        need(not seen & affected and affected <= exact, "DIFF_OVERLAP")
        seen.update(affected)
        structural |= status != "M"
        counts[status] += 1
    need(seen == exact, "DIFF_INCOMPLETE")
    return exact | related, exact, structural, counts


def classify(path, mode):
    if mode not in ORDINARY:
        return "SPECIAL"
    lower = path.casefold()
    name = lower.rsplit("/", 1)[-1]
    parts = lower.split("/")
    if (
        name in POLICY_NAMES
        or name.startswith(("license", "copying", "notice", "copyright"))
        or lower.startswith(
            (
                ".github/",
                "cmake/",
                "tools/",
                "third_party/",
                "vendor/",
                "external/",
                ".agents/",
                "fuzz/",
                ".clusterfuzzlite/",
            )
        )
        or "requirements" in parts
        or re.search(r"(?:^|[-_.])lock(?:[-_.]|$)", name)
        or suffix(lower) in {".cmake", ".sln", ".vcxproj", ".props", ".targets", ".toml"}
    ):
        return "POLICY_OR_DEPENDENCY"
    if suffix(lower) in NATIVE_SUFFIXES:
        return "NATIVE"
    if suffix(lower) in {".py", ".pyi", ".ps1", ".sh", ".bat", ".cmd", ".js", ".ts"}:
        return "SCRIPT"
    # Future exact role enrollment may distinguish docs after an independent
    # prior full receipt. R1 never treats an arbitrary other role as safe.
    return "UNKNOWN"


def configured(value, current, width, rows):
    if value is None:
        return None
    shape(
        value, ("head", "tree", "rosterSHA256", "manifestSHA256", "toolSHA256", "policySHA256", "units"), "GRAPH_SHAPE"
    )
    need(
        oid(value["head"], width)
        and oid(value["tree"], width)
        and all(value[k] == current[k] for k in ("head", "tree", "rosterSHA256"))
        and all(strong(value[k]) for k in ("manifestSHA256", "toolSHA256", "policySHA256")),
        "GRAPH_IDENTITY",
    )
    units = value["units"]
    need(type(units) is list and 0 < len(units) <= MAX_UNITS, "GRAPH_UNITS")
    by_occurrence = {}
    reverse = {}
    tu = set()
    edges = 0
    for unit in units:
        shape(unit, ("occurrence", "tu", "dependencies"), "GRAPH_UNIT")
        key, path, deps = unit["occurrence"], unit["tu"], unit["dependencies"]
        need(
            strong(key)
            and key not in by_occurrence
            and safe_path(path)
            and path in rows
            and rows[path][0] in ORDINARY
            and suffix(path) in TU_SUFFIXES,
            "GRAPH_UNIT_IDENTITY",
        )
        need(type(deps) is list and 0 < len(deps) <= MAX_ROWS and edges <= MAX_EDGES - len(deps), "GRAPH_EDGE_CAP")
        need(
            all(safe_path(dep) and dep in rows and rows[dep][0] in ORDINARY for dep in deps),
            "GRAPH_DEPENDENCY_IDENTITY",
        )
        need(len(set(deps)) == len(deps) and path in deps, "GRAPH_DEPENDENCY_ROSTER")
        edges += len(deps)
        by_occurrence[key] = path
        tu.add(path)
        for dep in deps:
            reverse.setdefault(dep, set()).add(key)
    candidate_tu = {p for p, r in rows.items() if r[0] in ORDINARY and suffix(p) in TU_SUFFIXES}
    return by_occurrence, reverse, candidate_tu - tu, edges


def method_profiles(value):
    shape(value, METHODS, "METHOD_ROSTER")
    result = {}
    for method in METHODS:
        row = shape(value[method], ("state", "profileSHA256"), "METHOD_PROFILE")
        need(
            type(row["state"]) is str
            and row["state"] in ("ENROLLED", "HOLD_UNQUALIFIED")
            and strong(row["profileSHA256"]),
            "METHOD_PROFILE",
        )
        result[method] = row["state"]
    return result


def preflight_json(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_BODY, "INPUT_EXTENT")
    depth = 0
    containers = 0
    quoted = False
    escape = False
    for ch in raw:
        if quoted:
            if escape:
                escape = False
            elif ch == 92:
                escape = True
            elif ch == 34:
                quoted = False
        elif ch == 34:
            quoted = True
        elif ch in (91, 123):
            depth += 1
            containers += 1
            need(depth <= 12 and containers <= 100000, "JSON_GEOMETRY")
        elif ch in (93, 125):
            depth -= 1
            need(depth >= 0, "JSON_GEOMETRY")
    need(not quoted and not escape and depth == 0, "JSON_GEOMETRY")


def distinct_pairs(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "JSON_DUPLICATE")
        out[key] = value
    return out


def reject_constant(_value):
    raise Hold("JSON_CONSTANT")


def reject_float(_value):
    raise Hold("JSON_FLOAT")


def decode(raw):
    preflight_json(raw)
    try:
        return json.loads(
            raw.decode("utf-8", "strict"),
            object_pairs_hook=distinct_pairs,
            parse_constant=reject_constant,
            parse_float=reject_float,
        )
    except Hold:
        raise
    except (UnicodeError, ValueError, RecursionError):
        raise Hold("JSON_SHAPE") from None


def plan(doc):
    shape(
        doc,
        (
            "schema",
            "repository",
            "objectFormat",
            "event",
            "ref",
            "comparison",
            "policySHA256",
            "current",
            "before",
            "diff",
            "configuration",
            "methods",
        ),
        "INPUT_SHAPE",
    )
    need(
        doc["schema"] == SCHEMA and type(doc["repository"]) is str and doc["repository"] in PROFILES, "INPUT_REPOSITORY"
    )
    fmt, width = PROFILES[doc["repository"]]
    need(doc["objectFormat"] == fmt and strong(doc["policySHA256"]), "INPUT_POLICY")
    event, ref, comparison = doc["event"], doc["ref"], doc["comparison"]
    need(type(event) is str and type(ref) is str and type(comparison) is str, "EVENT_SHAPE")
    if event == "pull_request":
        need(
            re.fullmatch(r"refs/pull/[1-9][0-9]{0,15}/merge", ref) is not None and comparison == "PR_READ_ONLY",
            "EVENT_PR",
        )
    else:
        need(ref == "refs/heads/main", "EVENT_REF")
        if event == "push":
            need(comparison in ("COMPLETE_ANCESTOR", "INITIAL", "NONANCESTOR", "UNAVAILABLE"), "EVENT_PUSH")
        elif event == "schedule":
            need(comparison == "PERIODIC", "EVENT_SCHEDULE")
        elif event == "workflow_dispatch":
            need(comparison == "MANUAL", "EVENT_MANUAL")
        else:
            raise Hold("EVENT_UNKNOWN")
    current = doc["current"]
    new = census(current, width)
    profiles = method_profiles(doc["methods"])
    graph = configured(doc["configuration"], current, width, new)
    need(doc["configuration"] is None or doc["configuration"]["policySHA256"] == doc["policySHA256"], "GRAPH_POLICY")
    reasons = set()
    counts = dict.fromkeys(("A", "M", "D", "R", "C"), 0)
    changed, exact, old = set(), set(), {}
    if comparison == "COMPLETE_ANCESTOR":
        old = census(doc["before"], width)
        need(doc["before"]["head"] != current["head"], "EQUAL_HEAD")
        changed, exact, structural, counts = changed_paths(old, new, doc["diff"], width)
        if structural:
            reasons.add("STRUCTURAL_CHANGE")
        if not exact:
            reasons.add("EMPTY_SUBJECT_DELTA")
    else:
        need(comparison in FULL_COMPARISONS and doc["diff"] is None, "UNKNOWN_DIFF_SHAPE")
        if doc["before"] is not None:
            census(doc["before"], width)
        reasons.add("FULL_" + comparison)
    classes = set()
    for path in changed:
        for roster in (old, new):
            if path in roster:
                classes.add(classify(path, roster[path][0]))
    if classes - {"NATIVE"}:
        reasons.add("NON_NATIVE_OR_UNKNOWN_CHANGE")
    if graph is None:
        reasons.add("GRAPH_NOT_ENROLLED")
        affected = set()
        expected = 0
        unconfigured = None
        edges = None
    else:
        by_occurrence, reverse, not_configured, edges = graph
        expected = len(by_occurrence)
        unconfigured = len(not_configured)
        for path in changed:
            if path not in reverse:
                reasons.add("CHANGE_OUTSIDE_CONFIGURED_DEPENDENCIES")
        affected = set(by_occurrence) if reasons else set().union(*(reverse[path] for path in changed))
        if not affected:
            reasons.add("NO_PROVEN_AFFECTED_OCCURRENCE")
            affected = set(by_occurrence)
    if any(row[0] not in ORDINARY for row in new.values()):
        reasons.add("SPECIAL_TRACKED_PRESENT")
        if graph is not None:
            affected = set(graph[0])
    # R1 is shadow-only: no new skip permission, no privilege escalation.
    method_states = {}
    for method in METHODS:
        status = "REQUIRED_CURRENT" if profiles[method] == "ENROLLED" else "HOLD_UNQUALIFIED"
        if method == "dependency-review" and event != "pull_request":
            status = "NOT_EVENT_APPLICABLE"
        elif method == "clang-configured" and graph is None:
            status = "HOLD_GRAPH_UNASSESSED"
        elif method == "greenbone":
            status = "HOLD_TARGET_AUTHORITY"
        elif method == "vulnetix-supplier-hold":
            status = "HOLD_SUPPLIER_AUTHORITY"
        elif method == "deepsource-service-hold":
            status = "HOLD_SERVICE_QUOTA_AUTHORITY"
        method_states[method] = status
    return {
        "schema": OUTPUT,
        "state": "SHADOW_ROUTE_INTENT",
        "repository": doc["repository"],
        "objectFormat": fmt,
        "head": current["head"],
        "tree": current["tree"],
        "policySHA256": doc["policySHA256"],
        "rosterSHA256": current["rosterSHA256"],
        "inputSHA256": digest(canonical(doc)),
        "event": event,
        "comparison": comparison,
        "broadConfiguredRequired": bool(reasons),
        "reasons": sorted(reasons),
        "changedRows": len(exact),
        "relatedPaths": len(changed),
        "statusCounts": counts,
        "changedClasses": sorted(classes),
        "configuredOccurrences": expected,
        "selectedOccurrences": sorted(affected),
        "unconfiguredTU": unconfigured,
        "configuredEdges": edges,
        "unconfiguredDisposition": (
            "UNASSESSED_NO_GRAPH"
            if unconfigured is None
            else "UNASSESSED_NOT_CONFIGURED"
            if unconfigured
            else "NONE_IN_PROJECTED_NATIVE_TU_ROSTER"
        ),
        "configuredScopeOnly": True,
        "methods": method_states,
        "unknownNeverSkip": True,
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "actualCoverage": "UNASSESSED",
        "uploadAuthorized": False,
        "invocationAuthorized": False,
        "existingMethodRetained": True,
        "newSkipAuthorized": False,
        "queueIntent": {
            "scope": "PER_HEAD_METHOD",
            "head": current["head"],
            "policySHA256": doc["policySHA256"],
            "cancelInProgress": False,
            "sharedPendingGroup": False,
            "actualQueue": "UNASSESSED",
        },
    }


def route(raw):
    """Only closed inert intent or a fixed refusal; no raw values in a failure."""
    try:
        return plan(decode(raw))
    except Hold as error:
        return {
            "schema": OUTPUT,
            "state": "HOLD_INPUT",
            "reason": str(error),
            "broadConfiguredRequired": True,
            "actualCoverage": "UNASSESSED",
            "methods": dict.fromkeys(METHODS, "HOLD_INPUT"),
            "uploadAuthorized": False,
            "invocationAuthorized": False,
            "newSkipAuthorized": False,
        }
    except (TypeError, ValueError, OverflowError, UnicodeError, RecursionError):
        return {
            "schema": OUTPUT,
            "state": "HOLD_INPUT",
            "reason": "UNCLASSIFIED_INPUT",
            "broadConfiguredRequired": True,
            "actualCoverage": "UNASSESSED",
            "methods": dict.fromkeys(METHODS, "HOLD_INPUT"),
            "uploadAuthorized": False,
            "invocationAuthorized": False,
            "newSkipAuthorized": False,
        }
