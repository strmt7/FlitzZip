"""Read-only, bounded FlitzZip HIGH workflow/action YAML locator projection.

This is a distinct prospective source module. The qualified base transport and
trusted tracked manifest are supplied by a later, separately qualified carrier.
No API token, networking, files, subprocess, or alert mutation are available
to this module. The first successful public count-only actor remains unchanged.
"""

import hashlib
import json
import re

REPOSITORY = "strmt7/FlitzZip"
RULES = ("cpp/stack-address-escape", "cpp/suspicious-add-sizeof")
RULE_CLASSES = ("STACK_ADDRESS_ESCAPE", "SUSPICIOUS_ADD_SIZEOF")
HIGH_SELECTION = "HIGH_SECURITY_SEVERITY"
HIGH_SCOPE = "OPEN_MAIN_CODEQL_HIGH_SECURITY_ONLY"
WORKFLOW_CARRIER = ".github/workflows/flitz-zip-high-workflow-locators.yml"
ROSTER_SCOPE = "TRACKED_WORKFLOW_ACTION_YAML_EXCLUDING_CARRIER"
HIGH_MAX_PAGES = 8
HIGH_MAX_PASS_BYTES = 8 * 1024 * 1024
TOOLS = ("CODEQL",)
SECURITY = ("CRITICAL", "HIGH", "MEDIUM", "LOW", "NONE", "OTHER")
DIAGNOSTIC = ("ERROR", "WARNING", "NOTE", "NONE", "OTHER")
RELATIONS = ("CURRENT_SCAN", "PRIOR_SCAN")
MAX_FILES = 4000
MAX_PATH = 512
MAX_FIELD = 1024
MAX_LINE = 10000000
MAX_COLUMN = 1000000
MAX_SELECTED = 64
MAX_LOCATOR_BODY = 32768
MAX_MANIFEST_BODY = 2097152
HEX40 = re.compile(r"[0-9a-f]{40}\Z")
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
DUPLICATE_REASONS = frozenset(("ALERT_DUPLICATE_IN_PAGE", "ALERT_DUPLICATE_BETWEEN_PAGES"))
EXTRA_REASONS = DUPLICATE_REASONS | frozenset(
    ("MANIFEST", "ALERT_CLASS", "TOOL_SCOPE", "LOCATOR_SHAPE", "SELECTED_LIMIT", "OUTPUT_LIMIT")
)
HIGH_EXTRA_REASONS = EXTRA_REASONS | frozenset(("HIGH_SECURITY_SCOPE",))


def need(base, condition, reason):
    base["need"](bool(condition), reason)


def canonical(value):
    return json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def safe_path(value):
    if (
        type(value) is not str
        or not value
        or len(value) > MAX_PATH
        or value.startswith("/")
        or "\\" in value
        or ":" in value
        or any(ord(c) < 32 or ord(c) == 127 or 0xD800 <= ord(c) <= 0xDFFF for c in value)
    ):
        return False
    return len(value.encode("utf-8")) <= MAX_PATH and all(part not in ("", ".", "..") for part in value.split("/"))


def eligible_path(value):
    if not safe_path(value) or value == WORKFLOW_CARRIER:
        return False
    parts = value.split("/")
    if len(parts) == 3 and parts[:2] == [".github", "workflows"]:
        return re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*\.(?:yml|yaml)", parts[-1]) is not None
    if len(parts) >= 4 and parts[:2] == [".github", "actions"]:
        return parts[-1] in ("action.yml", "action.yaml") and all(
            re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]*", part) is not None for part in parts[2:-1]
        )
    return False


def native(value):
    return type(value) is str and HEX40.fullmatch(value) is not None and value != "0" * 40


def manifest_bind(base, rows, expected):
    need(base, type(expected) is str and HEX64.fullmatch(expected) is not None, "MANIFEST")
    need(base, type(rows) is list and 0 < len(rows) <= MAX_FILES, "MANIFEST")
    roster = {}
    previous = None
    size_sum = 0
    for ordinal, row in enumerate(rows):
        need(base, type(row) is list and len(row) == 4, "MANIFEST")
        path, mode, sha, size = row
        need(
            base,
            eligible_path(path)
            and type(mode) is str
            and mode == "100644"
            and native(sha)
            and type(size) is int
            and 0 <= size <= 134217728,
            "MANIFEST",
        )
        need(base, previous is None or previous < path, "MANIFEST")
        previous = path
        size_sum += size
        need(base, size_sum <= 3000000000, "MANIFEST")
        roster[path] = ordinal
    encoded = canonical(rows)
    need(base, len(encoded) <= MAX_MANIFEST_BODY and hashlib.sha256(encoded).hexdigest() == expected, "MANIFEST")
    return roster


def field(base, value):
    # Unknown text is compared only by a private digest. No external raw
    # rule/tool name can be emitted in a receipt.
    if value is None:
        return None, None
    need(
        base,
        type(value) is str
        and 0 < len(value) <= MAX_FIELD
        and all(ord(c) >= 32 and ord(c) != 127 and not 0xD800 <= ord(c) <= 0xDFFF for c in value),
        "ALERT_CLASS",
    )
    raw = value.encode("utf-8")
    need(base, len(raw) <= MAX_FIELD, "ALERT_CLASS")
    return value, hashlib.sha256(raw).digest()


def enum_class(value, accepted):
    if value is None:
        return "NONE"
    return value.upper() if value in accepted else "OTHER"


def location(base, instance, roster, current):
    recorded = instance.get("commit_sha")
    need(base, native(recorded) and instance.get("state") == "open", "LOCATOR_SHAPE")
    relation = "CURRENT_SCAN" if recorded == current else "PRIOR_SCAN"
    loc = instance.get("location")
    need(base, type(loc) is dict, "LOCATOR_SHAPE")
    path = loc.get("path")
    need(base, safe_path(path), "LOCATOR_SHAPE")
    start = loc.get("start_line")
    end = loc.get("end_line")
    c1 = loc.get("start_column")
    c2 = loc.get("end_column")
    need(base, type(start) is int and type(end) is int and 1 <= start <= end <= MAX_LINE, "LOCATOR_SHAPE")
    no_columns = c1 is None and c2 is None
    need(
        base,
        no_columns
        or (
            type(c1) is int
            and type(c2) is int
            and 1 <= c1 <= MAX_COLUMN
            and 1 <= c2 <= MAX_COLUMN
            and (start < end or c1 <= c2)
        ),
        "LOCATOR_SHAPE",
    )
    # Paths outside the eligible conventional source roster never appear in the
    # receipt. Their digest and scan commit remain private for pass comparison.
    # Eligible tracked source paths are represented by trusted manifest ordinal.
    ordinal = roster.get(path)
    private_path = hashlib.sha256(path.encode("utf-8")).digest()
    return (relation, ordinal, start, end, c1, c2, private_path, recorded)


def page_records(base, raw, roster, current, *, high_only=False):
    need(base, high_only is True, "AUTHORITY")
    # Preserve the already-qualified base ID/open/main-ref admission exactly.
    try:
        ids = base["alert_ids"]("code", raw)
    except base["Hold"] as error:
        if error.args == ("ALERT_DUPLICATE",):
            raise base["Hold"]("ALERT_DUPLICATE_IN_PAGE") from None
        raise
    try:
        # Same duplicate-free bounded JSON decoder as the live base actor.
        rows = json.loads(
            raw.decode("utf-8", "strict"),
            object_pairs_hook=base["unique_pairs"],
            parse_int=base["bounded_int"],
            parse_float=base["bounded_float"],
            parse_constant=base["bad_constant"],
        )
    except base["Hold"]:
        raise
    except (UnicodeError, ValueError, RecursionError, OverflowError):
        raise base["Hold"]("JSON") from None
    need(base, type(rows) is list and len(rows) == len(ids), "ALERT_SHAPE")
    projected = {}
    for row in rows:
        number = row["number"]
        need(base, number in ids and number not in projected, "ALERT_DUPLICATE_IN_PAGE")
        tool = row.get("tool")
        rule = row.get("rule")
        need(base, type(tool) is dict and type(rule) is dict, "ALERT_CLASS")
        tool_name, tool_digest = field(base, tool.get("name"))
        rule_id, rule_digest = field(base, rule.get("id"))
        severity, severity_digest = field(base, rule.get("severity"))
        security, security_digest = field(base, rule.get("security_severity_level"))
        need(base, tool_name == "CodeQL", "TOOL_SCOPE")
        tool_class = "CODEQL"
        diagnostic = enum_class(severity, ("error", "warning", "note"))
        sec = enum_class(security, ("critical", "high", "medium", "low"))
        if high_only:
            need(base, sec == "HIGH" and rule_id is not None, "HIGH_SECURITY_SCOPE")
            targeted = HIGH_SELECTION
        else:
            targeted = RULE_CLASSES[RULES.index(rule_id)] if rule_id in RULES else None
        located = location(base, row["most_recent_instance"], roster, current) if targeted is not None else None
        projected[number] = (
            tool_class,
            targeted,
            sec,
            diagnostic,
            located,
            tool_digest,
            rule_digest,
            severity_digest,
            security_digest,
        )
    need(base, frozenset(projected) == frozenset(ids), "ALERT_SHAPE")
    return projected


def pass_once(base, roster, current, fetch, deadline, clock, progress, pass_no, *, high_only=False):
    need(base, high_only is True, "AUTHORITY")
    repo = REPOSITORY
    lane = "code"
    base["repo_ok"](repo)
    base["lane_ok"](lane)
    pagination = None
    tokens = set()
    observed = {}
    selected_count = 0
    total_bytes = 0
    page_limit = HIGH_MAX_PAGES if high_only else base["MAX_PAGES"]
    byte_limit = HIGH_MAX_PASS_BYTES if high_only else base["MAX_PASS_BYTES"]
    for page in range(1, page_limit + 1):
        progress[:] = [pass_no, page]
        need(base, clock() < deadline, "DEADLINE")
        need(base, total_bytes < byte_limit, "BYTE_LIMIT")
        raw, link = fetch(repo, lane, pagination, byte_limit - total_bytes, deadline)
        need(base, type(raw) is bytes, "JSON")
        total_bytes += len(raw)
        need(base, total_bytes <= byte_limit, "BYTE_LIMIT")
        records = page_records(base, raw, roster, current, high_only=high_only)
        need(base, clock() < deadline, "DEADLINE")
        need(base, not (observed.keys() & records.keys()), "ALERT_DUPLICATE_BETWEEN_PAGES")
        observed.update(records)
        need(base, len(observed) <= base["MAX_ALERTS"], "ALERT_LIMIT")
        selected_count += sum(value[1] is not None for value in records.values())
        need(base, selected_count <= MAX_SELECTED, "SELECTED_LIMIT")
        next_page = base["next_link"](repo, lane, link)
        if next_page is None:
            return observed, page, total_bytes
        need(base, bool(records) and next_page not in tokens, "PAGINATION")
        if pagination is not None:
            need(base, next_page[0] == pagination[0], "PAGINATION")
            if next_page[0] == "page":
                need(base, int(next_page[1]) == int(pagination[1]) + 1, "PAGINATION")
        elif next_page[0] == "page":
            need(base, next_page[1] == "2", "PAGINATION")
        tokens.add(next_page)
        pagination = next_page
    raise base["Hold"]("PAGE_LIMIT")


def code_projection(base, rows, p1, p2, b1, b2, manifest_sha, *, high_only=False):
    need(base, high_only is True, "AUTHORITY")
    security = {}
    diagnostic = {}
    for tool in TOOLS:
        for sev in SECURITY:
            security[(tool, sev)] = 0
        for sev in DIAGNOSTIC:
            diagnostic[(tool, sev)] = 0
    selections = (HIGH_SELECTION,) if high_only else RULE_CLASSES
    selection_key = "selection" if high_only else "rule"
    targeted = dict.fromkeys(selections, 0)
    locators = {}
    unmatched = {}
    for info in rows.values():
        tool, target, sec, diag, located = info[:5]
        if high_only:
            need(base, tool == "CODEQL" and target == HIGH_SELECTION and sec == "HIGH", "HIGH_SECURITY_SCOPE")
            need(base, located is not None, "LOCATOR_SHAPE")
        security[(tool, sec)] += 1
        diagnostic[(tool, diag)] += 1
        if target is None:
            continue
        targeted[target] += 1
        relation, ordinal, l1, l2, c1, c2 = located[:6]
        if ordinal is None:
            key = (target, sec, diag, relation)
            unmatched[key] = unmatched.get(key, 0) + 1
        else:
            # Sort the explicit nullable columns by sentinel 0, not alert ID.
            key = (target, sec, diag, relation, ordinal, l1, l2, c1 or 0, c2 or 0)
            locators[key] = locators.get(key, 0) + 1
    selected = sum(targeted.values())
    need(
        base,
        selected <= MAX_SELECTED
        and selected == sum(locators.values()) + sum(unmatched.values())
        and (not high_only or selected == len(rows)),
        "SELECTED_LIMIT",
    )
    result = {
        "state": "OBSERVED",
        "repo": "ZIP",
        "scope": HIGH_SCOPE,
        "snapshot": "NON_ATOMIC_REPEATED_PRIVATE_CLASS_LOCATOR_MAP",
        "count": len(rows),
        "pages": [p1, p2],
        "responseBytes": [b1, b2],
        "passes": 2,
        "http": 200,
        "manifestSha256": manifest_sha,
        "locatorRosterScope": ROSTER_SCOPE,
        "securitySeverity": [
            {"tool": tool, "severity": sev, "count": security[(tool, sev)]} for tool in TOOLS for sev in SECURITY
        ],
        "diagnosticSeverity": [
            {"tool": tool, "severity": sev, "count": diagnostic[(tool, sev)]} for tool in TOOLS for sev in DIAGNOSTIC
        ],
        "targeted": [{selection_key: key, "count": targeted[key]} for key in selections],
        "trackedLocators": [
            {
                selection_key: rule,
                "securitySeverity": sec,
                "diagnosticSeverity": diag,
                "scanRelation": relation,
                "pathOrdinal": ordinal,
                "startLine": l1,
                "endLine": l2,
                "startColumn": c1 or None,
                "endColumn": c2 or None,
                "count": count,
            }
            for (rule, sec, diag, relation, ordinal, l1, l2, c1, c2), count in sorted(locators.items())
        ],
        "outsideEligibleCounts": [
            {
                selection_key: rule,
                "securitySeverity": sec,
                "diagnosticSeverity": diag,
                "scanRelation": relation,
                "count": count,
            }
            for (rule, sec, diag, relation), count in sorted(unmatched.items())
        ],
        "coverage": "UNASSESSED",
        "dependabot": "UNASSESSED",
        "alertWrites": False,
        "rawAlertIDsOutput": False,
        "rawPathOutput": False,
        "rawCommitOutput": False,
        "snippetsOutput": False,
        "messagesOutput": False,
        "credentialOutput": False,
    }
    need(base, len(canonical(result)) <= MAX_LOCATOR_BODY, "OUTPUT_LIMIT")
    return result


def observe(base, rows, manifest_sha, current, fetch, clock, *, high_only=False):
    progress = [0, 0]
    try:
        need(base, high_only is True and native(current), "AUTHORITY")
        roster = manifest_bind(base, rows, manifest_sha)
        deadline = clock() + base["MAX_SECONDS"]
        first, p1, b1 = pass_once(base, roster, current, fetch, deadline, clock, progress, 1, high_only=high_only)
        second, p2, b2 = pass_once(base, roster, current, fetch, deadline, clock, progress, 2, high_only=high_only)
        need(base, clock() < deadline, "DEADLINE")
        need(base, first == second, "UNSTABLE")
        result = code_projection(base, first, p1, p2, b1, b2, manifest_sha, high_only=high_only)
        need(base, clock() < deadline, "DEADLINE")
        return result
    except base["Hold"] as error:
        reason = error.args[0] if len(error.args) == 1 and type(error.args[0]) is str else "UNEXPECTED"
        reasons = HIGH_EXTRA_REASONS
        if reason == "ALERT_DUPLICATE" or reason not in base["REASON_CODES"] | reasons:
            reason = "UNEXPECTED"
    except BaseException:
        reason = "UNEXPECTED"
    duplicate = {"passOrdinal": progress[0], "pageOrdinal": progress[1]} if reason in DUPLICATE_REASONS else {}
    return {
        "state": "HOLD",
        "scope": HIGH_SCOPE,
        "reason": reason,
        **duplicate,
        "alertWrites": False,
        "rawAlertIDsOutput": False,
        "rawPathOutput": False,
        "rawCommitOutput": False,
        "snippetsOutput": False,
        "messagesOutput": False,
        "credentialOutput": False,
    }
