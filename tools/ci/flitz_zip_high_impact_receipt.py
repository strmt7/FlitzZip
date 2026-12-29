"""Closed authority and privacy-only receipt for bounded FlitzZip locator observations."""

import http.client
import json
import os
import ssl
import time

REPO = "strmt7/FlitzZip"
WORKFLOW_REF = REPO + "/.github/workflows/flitz-zip-high-impact-locators.yml@refs/heads/main"
TOKEN_NAME = "FLITZ_HIGH_IMPACT_TOKEN"
PRIVATE_FLAGS = (
    "alertWrites",
    "rawAlertIDsOutput",
    "rawPathOutput",
    "rawCommitOutput",
    "snippetsOutput",
    "messagesOutput",
    "credentialOutput",
)
RULES = ("STACK_ADDRESS_ESCAPE", "SUSPICIOUS_ADD_SIZEOF")
HIGH_SELECTION = "HIGH_SECURITY_SEVERITY"
HIGH_SCOPE = "OPEN_MAIN_CODEQL_HIGH_SECURITY_ONLY"
HIGH_MAX_PAGES = 8
HIGH_MAX_PASS_BYTES = 8 * 1024 * 1024
TOOLS = ("CODEQL",)
SECURITY = ("CRITICAL", "HIGH", "MEDIUM", "LOW", "NONE", "OTHER")
DIAGNOSTIC = ("ERROR", "WARNING", "NOTE", "NONE", "OTHER")
RELATIONS = ("CURRENT_SCAN", "PRIOR_SCAN")
REASONS = frozenset(
    (
        "AUTHORITY",
        "TOKEN",
        "PATH",
        "LINK",
        "PAGINATION",
        "PAGE_LIMIT",
        "ALERT_LIMIT",
        "BYTE_LIMIT",
        "DEADLINE",
        "HTTP_AUTH",
        "HTTP_FORBIDDEN",
        "HTTP_NOT_FOUND",
        "HTTP_RATE",
        "HTTP_UNAVAILABLE",
        "HTTP_REDIRECT",
        "HTTP_OTHER",
        "HTTP_HEADER",
        "HTTP_LENGTH",
        "TRANSPORT",
        "CLOSE_UNKNOWN",
        "JSON",
        "JSON_DEPTH",
        "ALERT_SHAPE",
        "ALERT_DUPLICATE_IN_PAGE",
        "ALERT_DUPLICATE_BETWEEN_PAGES",
        "TOOL_SCOPE",
        "MAIN_REF",
        "UNSTABLE",
        "UNEXPECTED",
        "MANIFEST",
        "ALERT_CLASS",
        "LOCATOR_SHAPE",
        "SELECTED_LIMIT",
        "OUTPUT_LIMIT",
    )
)
HIGH_REASONS = REASONS | frozenset(("HIGH_SECURITY_SCOPE",))
DUPLICATE_REASONS = frozenset(("ALERT_DUPLICATE_IN_PAGE", "ALERT_DUPLICATE_BETWEEN_PAGES"))
BASE_CODE_QUERY = {
    "state": "open",
    "per_page": "100",
    "sort": "created",
    "direction": "asc",
    "ref": "refs/heads/main",
}
MAX_SELECTED = 64
MAX_LOCATOR_BODY = 32768


def job_authority(base, env):
    base["need"](
        env.get("GITHUB_REPOSITORY") == REPO
        and env.get("GITHUB_REPOSITORY_OWNER") == "strmt7"
        and env.get("GITHUB_REF") == "refs/heads/main"
        and env.get("GITHUB_REF_TYPE") == "branch"
        and env.get("GITHUB_API_URL") == "https://api.github.com"
        and env.get("GITHUB_SERVER_URL") == "https://github.com"
        and env.get("GITHUB_RUN_ATTEMPT") == "1"
        and env.get("GITHUB_EVENT_NAME") == "push"
        and env.get("GITHUB_ACTOR") == "strmt7"
        and env.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and env.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and env.get("RUNNER_OS") == "Linux"
        and env.get("RUNNER_ARCH") == "X64"
        and env.get("GITHUB_WORKFLOW_REF") == WORKFLOW_REF
        and env.get("FLITZ_HIGH_IMPACT_PUBLIC") == "true"
        and env.get("FLITZ_HIGH_IMPACT_CREATED") == "false"
        and env.get("FLITZ_HIGH_IMPACT_DELETED") == "false"
        and env.get("FLITZ_HIGH_IMPACT_FORCED") == "false",
        "AUTHORITY",
    )
    before = env.get("FLITZ_HIGH_IMPACT_BEFORE")
    required = env.get("FLITZ_HIGH_IMPACT_REQUIRED_PARENT")
    after = env.get("FLITZ_HIGH_IMPACT_AFTER")
    sha = env.get("GITHUB_SHA")
    workflow_sha = env.get("GITHUB_WORKFLOW_SHA")
    base["need"](
        all(
            type(value) is str
            and len(value) == 40
            and value != "0" * 40
            and all(char in "0123456789abcdef" for char in value)
            for value in (before, required, after, sha, workflow_sha)
        ),
        "AUTHORITY",
    )
    base["need"](before == required and after == sha == workflow_sha and before != after, "AUTHORITY")
    return sha


def bind_codeql_scope(base, *, high_only=False):
    # The loader owns one fresh namespace containing the exact pinned base
    # source. Both URL reconstruction and Link validation read this same query
    # function. The shared count actor's tracked source is not changed.
    original = base["base_query"]
    base["need"](
        type(high_only) is bool
        and all(
            base[name].__globals__ is base
            for name in ("base_query", "request_path", "link_page", "next_link", "fetch_page")
        )
        and original("code") == BASE_CODE_QUERY,
        "AUTHORITY",
    )

    def scoped_query(lane):
        base["need"](lane == "code", "PATH")
        query = original(lane)
        base["need"](query == BASE_CODE_QUERY, "AUTHORITY")
        query["tool_name"] = "CodeQL"
        if high_only:
            query["severity"] = "high"
        return query

    base["base_query"] = scoped_query


def hold(reason, *, high_only=False):
    reasons = HIGH_REASONS if high_only else REASONS
    return {
        "state": "HOLD",
        "scope": HIGH_SCOPE if high_only else "OPEN_MAIN_CODEQL_ONLY",
        "reason": reason if reason in reasons - DUPLICATE_REASONS else "UNEXPECTED",
        **dict.fromkeys(PRIVATE_FLAGS, False),
    }


def need(ok):
    if ok is not True:
        raise ValueError("fixed closed high-impact locator receipt")


def bounded_int(value, low, high):
    return type(value) is int and low <= value <= high


def exact_rows(values, key_fields, dimensions, max_each):
    need(type(values) is list)
    expected = [(a, b) for a in dimensions[0] for b in dimensions[1]]
    need(len(values) == len(expected))
    result = {}
    for value, key in zip(values, expected, strict=True):
        need(type(value) is dict and set(value) == {*key_fields, "count"})
        need(tuple(value[name] for name in key_fields) == key)
        need(bounded_int(value["count"], 0, max_each))
        result[key] = value["count"]
    return result


def group_class(row, fixed_fields, *, high_only=False):
    need(type(row) is dict and set(row) == fixed_fields)
    rule = row["selection" if high_only else "rule"]
    sec = row["securitySeverity"]
    diag = row["diagnosticSeverity"]
    relation = row["scanRelation"]
    rules = (HIGH_SELECTION,) if high_only else RULES
    need(rule in rules and sec in SECURITY and diag in DIAGNOSTIC and relation in RELATIONS)
    need(not high_only or sec == "HIGH")
    need(bounded_int(row["count"], 1, MAX_SELECTED))
    return rule, sec, diag, relation


def receipt(result, rc, manifest_sha, roster_size, *, high_only=False):
    need(type(high_only) is bool)
    scope = HIGH_SCOPE if high_only else "OPEN_MAIN_CODEQL_ONLY"
    reasons = HIGH_REASONS if high_only else REASONS
    page_limit = HIGH_MAX_PAGES if high_only else 80
    byte_limit = HIGH_MAX_PASS_BYTES if high_only else 67108864
    rules = (HIGH_SELECTION,) if high_only else RULES
    selection_key = "selection" if high_only else "rule"
    need(type(result) is dict and type(rc) is int and rc in (0, 78))
    need(all(result.get(key) is False for key in PRIVATE_FLAGS))
    need(bounded_int(roster_size, 1, 4000))
    need(
        type(manifest_sha) is str
        and len(manifest_sha) == 64
        and all(char in "0123456789abcdef" for char in manifest_sha)
    )
    if result.get("state") == "HOLD":
        need(
            rc == 78
            and result.get("scope") == scope
            and type(result.get("reason")) is str
            and result["reason"] in reasons
        )
        extra = {"passOrdinal", "pageOrdinal"} if result["reason"] in DUPLICATE_REASONS else set()
        need(set(result) == {"state", "scope", "reason", *PRIVATE_FLAGS} | extra)
        if extra:
            need(bounded_int(result["passOrdinal"], 1, 2) and bounded_int(result["pageOrdinal"], 1, page_limit))
            need(result["reason"] != "ALERT_DUPLICATE_BETWEEN_PAGES" or result["pageOrdinal"] >= 2)
        return
    need(result.get("state") == "OBSERVED" and rc == 0)
    need(
        set(result)
        == {
            "state",
            "repo",
            "scope",
            "snapshot",
            "count",
            "pages",
            "responseBytes",
            "passes",
            "http",
            "manifestSha256",
            "locatorRosterScope",
            "securitySeverity",
            "diagnosticSeverity",
            "targeted",
            "trackedLocators",
            "outsideEligibleCounts",
            "coverage",
            "dependabot",
            *PRIVATE_FLAGS,
        }
    )
    need(
        result["repo"] == "ZIP"
        and result["scope"] == scope
        and result["snapshot"] == "NON_ATOMIC_REPEATED_PRIVATE_CLASS_LOCATOR_MAP"
        and result["manifestSha256"] == manifest_sha
        and result["locatorRosterScope"] == "TRACKED_CONVENTIONAL_CPP_SOURCE"
        and result["coverage"] == result["dependabot"] == "UNASSESSED"
        and result["passes"] == 2
        and result["http"] == 200
        and type(result["passes"]) is type(result["http"]) is int
    )
    count = result["count"]
    need(bounded_int(count, 0, MAX_SELECTED if high_only else 8000))
    pages, sizes = result["pages"], result["responseBytes"]
    need(type(pages) is list and len(pages) == 2 and all(bounded_int(x, 1, page_limit) for x in pages))
    need(type(sizes) is list and len(sizes) == 2 and all(bounded_int(x, 2, byte_limit) for x in sizes))
    need(count <= 100 * min(pages))
    security = exact_rows(result["securitySeverity"], ("tool", "severity"), (TOOLS, SECURITY), count)
    diagnostic = exact_rows(result["diagnosticSeverity"], ("tool", "severity"), (TOOLS, DIAGNOSTIC), count)
    need(sum(security.values()) == sum(diagnostic.values()) == count)
    need(not high_only or security[("CODEQL", "HIGH")] == count)
    for tool in TOOLS:
        need(sum(security[(tool, sev)] for sev in SECURITY) == sum(diagnostic[(tool, sev)] for sev in DIAGNOSTIC))
    targets = result["targeted"]
    need(type(targets) is list and len(targets) == len(rules))
    target_counts = {}
    for row, rule in zip(targets, rules, strict=True):
        need(type(row) is dict and set(row) == {selection_key, "count"} and row[selection_key] == rule)
        need(bounded_int(row["count"], 0, MAX_SELECTED))
        target_counts[rule] = row["count"]
    need(sum(target_counts.values()) <= min(MAX_SELECTED, sum(security[("CODEQL", x)] for x in SECURITY)))
    need(not high_only or target_counts[HIGH_SELECTION] == count)

    tracked = result["trackedLocators"]
    outside = result["outsideEligibleCounts"]
    need(type(tracked) is list and type(outside) is list and len(tracked) + len(outside) <= MAX_SELECTED)
    counts = dict.fromkeys(rules, 0)
    sec_counts = dict.fromkeys(SECURITY, 0)
    diag_counts = dict.fromkeys(DIAGNOSTIC, 0)
    shared = {selection_key, "securitySeverity", "diagnosticSeverity", "scanRelation", "count"}
    for rows, is_tracked in ((tracked, True), (outside, False)):
        previous = None
        for row in rows:
            extra = {"pathOrdinal", "startLine", "endLine", "startColumn", "endColumn"} if is_tracked else set()
            key = group_class(row, shared | extra, high_only=high_only)
            rule, sec, diag, _relation = key
            if is_tracked:
                ordinal, l1, l2, c1, c2 = (
                    row["pathOrdinal"],
                    row["startLine"],
                    row["endLine"],
                    row["startColumn"],
                    row["endColumn"],
                )
                need(
                    bounded_int(ordinal, 0, roster_size - 1)
                    and bounded_int(l1, 1, 10000000)
                    and bounded_int(l2, l1, 10000000)
                )
                need(
                    (c1 is None and c2 is None)
                    or (bounded_int(c1, 1, 1000000) and bounded_int(c2, 1, 1000000) and (l1 < l2 or c1 <= c2))
                )
                key += (ordinal, l1, l2, c1 or 0, c2 or 0)
            need(previous is None or previous < key)
            previous = key
            n = row["count"]
            counts[rule] += n
            sec_counts[sec] += n
            diag_counts[diag] += n
    need(counts == target_counts)
    need(all(sec_counts[sev] <= security[("CODEQL", sev)] for sev in SECURITY))
    need(all(diag_counts[sev] <= diagnostic[("CODEQL", sev)] for sev in DIAGNOSTIC))
    if high_only:
        need(all(sec_counts[sev] == security[("CODEQL", sev)] for sev in SECURITY))
        need(all(diag_counts[sev] == diagnostic[("CODEQL", sev)] for sev in DIAGNOSTIC))
    need(
        len(
            json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode(
                "ascii"
            )
        )
        <= MAX_LOCATOR_BODY
    )


def run(base, locator, rows, manifest_sha, *, high_only=False):
    profile = high_only is True
    try:
        base["need"](type(high_only) is bool, "AUTHORITY")
        current = job_authority(base, os.environ)
        locator["manifest_bind"](base, rows, manifest_sha)
        bind_codeql_scope(base, high_only=profile)
        token = os.environ.pop(TOKEN_NAME, None)
        base["need"](base["token_ok"](token), "TOKEN")
        context = base["tls_context"](ssl)

        def connection_factory(host, timeout):
            base["need"](host == base["API_HOST"], "PATH")
            return http.client.HTTPSConnection(base["API_HOST"], port=443, timeout=timeout, context=context)

        def fetch(repo, lane, pagination, remaining, deadline):
            base["need"](repo == REPO and lane == "code", "AUTHORITY")
            return base["fetch_page"](
                repo, lane, pagination, remaining, deadline, token, connection_factory, time.monotonic
            )

        result = locator["observe"](base, rows, manifest_sha, current, fetch, time.monotonic, high_only=profile)
    except base["Hold"] as error:
        reason = error.args[0] if len(error.args) == 1 and type(error.args[0]) is str else "UNEXPECTED"
        result = hold(reason, high_only=profile)
    except BaseException:
        result = hold("UNEXPECTED", high_only=profile)
    rc = 0 if result["state"] == "OBSERVED" else 78
    try:
        receipt(result, rc, manifest_sha, len(rows), high_only=profile)
    except BaseException:
        result = hold("UNEXPECTED", high_only=profile)
        rc = 78
    print(
        "FLITZ_ZIP_HIGH_IMPACT_LOCATORS "
        + json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False),
        flush=True,
    )
    return rc
