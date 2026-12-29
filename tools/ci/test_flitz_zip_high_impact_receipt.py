"""Invented authority and closed receipt controls; no real token, network or filesystem."""

import copy


def verify(base, locator, carrier, manifest_sha):
    before = "a" * 40
    after = "b" * 40
    env = {
        "GITHUB_REPOSITORY": "strmt7/FlitzZip",
        "GITHUB_REPOSITORY_OWNER": "strmt7",
        "GITHUB_REF": "refs/heads/main",
        "GITHUB_REF_TYPE": "branch",
        "GITHUB_API_URL": "https://api.github.com",
        "GITHUB_SERVER_URL": "https://github.com",
        "GITHUB_RUN_ATTEMPT": "1",
        "GITHUB_EVENT_NAME": "push",
        "GITHUB_ACTOR": "strmt7",
        "GITHUB_TRIGGERING_ACTOR": "strmt7",
        "RUNNER_ENVIRONMENT": "github-hosted",
        "RUNNER_OS": "Linux",
        "RUNNER_ARCH": "X64",
        "GITHUB_WORKFLOW_REF": "strmt7/FlitzZip/.github/workflows/flitz-zip-high-impact-locators.yml@refs/heads/main",
        "FLITZ_HIGH_IMPACT_PUBLIC": "true",
        "FLITZ_HIGH_IMPACT_CREATED": "false",
        "FLITZ_HIGH_IMPACT_DELETED": "false",
        "FLITZ_HIGH_IMPACT_FORCED": "false",
        "FLITZ_HIGH_IMPACT_BEFORE": before,
        "FLITZ_HIGH_IMPACT_REQUIRED_PARENT": before,
        "FLITZ_HIGH_IMPACT_AFTER": after,
        "GITHUB_SHA": after,
        "GITHUB_WORKFLOW_SHA": after,
    }
    assert carrier["job_authority"](base, env) == after
    authorities = 0
    for key in env:
        changed = dict(env)
        changed[key] = "bad"
        try:
            carrier["job_authority"](base, changed)
        except base["Hold"] as error:
            assert error.args == ("AUTHORITY",)
        else:
            raise AssertionError("authority unexpectedly admitted")
        authorities += 1
    same = dict(env)
    for key in ("FLITZ_HIGH_IMPACT_AFTER", "GITHUB_SHA", "GITHUB_WORKFLOW_SHA"):
        same[key] = before
    for changed in (same, dict(env, FLITZ_HIGH_IMPACT_BEFORE="0" * 40, FLITZ_HIGH_IMPACT_REQUIRED_PARENT="0" * 40)):
        try:
            carrier["job_authority"](base, changed)
        except base["Hold"] as error:
            assert error.args == ("AUTHORITY",)
        else:
            raise AssertionError("authority unexpectedly admitted")
        authorities += 1

    def records(count=1):
        return (
            {
                1: (
                    "CODEQL",
                    "STACK_ADDRESS_ESCAPE",
                    "HIGH",
                    "ERROR",
                    ("CURRENT_SCAN", 0, 1, 2, 1, 2, b"private", after),
                ),
                2: (
                    "CODEQL",
                    "SUSPICIOUS_ADD_SIZEOF",
                    "MEDIUM",
                    "WARNING",
                    ("PRIOR_SCAN", None, 2, 3, None, None, b"private", before),
                ),
                3: ("CODEQL", None, "NONE", "NOTE", None),
            }
            if count
            else {}
        )

    good = locator["code_projection"](base, records(), 1, 1, 100, 100, manifest_sha)
    empty = locator["code_projection"](base, records(0), 1, 1, 2, 2, manifest_sha)
    carrier["receipt"](good, 0, manifest_sha, 3)
    carrier["receipt"](empty, 0, manifest_sha, 3)
    for reason in carrier["REASONS"]:
        value = carrier["hold"](reason)
        if reason in carrier["DUPLICATE_REASONS"]:
            value.update({"reason": reason, "passOrdinal": 2, "pageOrdinal": 2})
        carrier["receipt"](value, 78, manifest_sha, 3)
    assert carrier["REASONS"] == (base["REASON_CODES"] | locator["EXTRA_REASONS"]) - {"ALERT_DUPLICATE"}
    assert base["base_query"]("code") == {**carrier["BASE_CODE_QUERY"], "tool_name": "CodeQL"}
    request = base["request_path"]("strmt7/FlitzZip", "code", None)
    assert request == (
        "/repos/strmt7/FlitzZip/code-scanning/alerts?"
        "state=open&per_page=100&sort=created&direction=asc&ref=refs%2Fheads%2Fmain&tool_name=CodeQL"
    )
    cursor = ("after", "next-cursor")
    assert base["request_path"]("strmt7/FlitzZip", "code", cursor) == request + "&after=next-cursor"
    url = "https://api.github.com" + request.replace("/repos/strmt7/FlitzZip/", "/repositories/1269047288/")
    assert base["next_link"]("strmt7/FlitzZip", "code", "<" + url + '&after=next-cursor>; rel="next"') == cursor
    route_refusals = 0
    for invalid in (
        url.replace("&tool_name=CodeQL", "") + "&after=next-cursor",
        url.replace("tool_name=CodeQL", "tool_name=Other") + "&after=next-cursor",
        url + "&tool_guid=private&after=next-cursor",
        url + "&tool_name=CodeQL&after=next-cursor",
        url.replace("api.github.com/", "wrong.invalid/") + "&after=next-cursor",
    ):
        try:
            base["next_link"]("strmt7/FlitzZip", "code", "<" + invalid + '>; rel="next"')
        except base["Hold"] as error:
            assert error.args == ("LINK",)
            route_refusals += 1
        else:
            raise AssertionError("unscoped continuation unexpectedly admitted")

    failures = 0

    def reject(value, rc=0, sha=manifest_sha, extent=3):
        nonlocal failures
        try:
            carrier["receipt"](value, rc, sha, extent)
        except ValueError:
            failures += 1
        else:
            raise AssertionError("invalid closed receipt admitted")

    for key, value in (
        ("count", True),
        ("count", 8001),
        ("count", 4),
        ("passes", True),
        ("http", 201),
        ("pages", [81, 1]),
        ("pages", [True, 1]),
        ("responseBytes", [1, 1]),
        ("manifestSha256", "0" * 64),
        ("locatorRosterScope", "ALL_TRACKED"),
        ("coverage", "COMPLETE"),
        ("dependabot", "ZERO"),
        ("scope", "ALL_BRANCHES"),
        ("alertWrites", True),
        ("credentialOutput", True),
        ("rawPathOutput", True),
        ("snapshot", "ATOMIC"),
        ("unknownField", "private"),
    ):
        changed = dict(good)
        changed[key] = value
        reject(changed)
    for key in good:
        if key in (
            "state",
            "trackedLocators",
            "outsideEligibleCounts",
            "targeted",
            "securitySeverity",
            "diagnosticSeverity",
            "rawAlertIDsOutput",
            "manifestSha256",
        ):
            changed = dict(good)
            del changed[key]
            reject(changed)
    reject(good, 78)
    reject(good, sha="0" * 64)
    reject(good, extent=0)
    reject(carrier["hold"]("AUTHORITY"), 0)
    invalid_hold = carrier["hold"]("AUTHORITY")
    invalid_hold["reason"] = "PRIVATE_RAW_FAILURE"
    reject(invalid_hold, 78)
    duplicate = dict(carrier["hold"]("AUTHORITY"), reason="ALERT_DUPLICATE_BETWEEN_PAGES", passOrdinal=2, pageOrdinal=2)
    for field, invalid in (
        ("passOrdinal", 0),
        ("passOrdinal", True),
        ("pageOrdinal", 1),
        ("pageOrdinal", 81),
        ("scope", "OPEN_MAIN"),
        ("partialCount", 100),
    ):
        reject(dict(duplicate, **{field: invalid}), 78)
    reject(dict(carrier["hold"]("AUTHORITY"), reason="ALERT_DUPLICATE_IN_PAGE"), 78)
    reject(dict(carrier["hold"]("AUTHORITY"), passOrdinal=1, pageOrdinal=1), 78)
    reject(dict(carrier["hold"]("AUTHORITY"), reason="ALERT_DUPLICATE"), 78)

    for key, value in (
        ("pathOrdinal", 3),
        ("pathOrdinal", True),
        ("startLine", 0),
        ("endLine", 10000001),
        ("startColumn", None),
        ("count", 2),
        ("scanRelation", "UNKNOWN"),
        ("rule", "PRIVATE_RULE"),
        ("path", "private"),
    ):
        changed = copy.deepcopy(good)
        changed["trackedLocators"][0][key] = value
        reject(changed)
    changed = copy.deepcopy(good)
    changed["trackedLocators"].append(copy.deepcopy(changed["trackedLocators"][0]))
    reject(changed)
    changed = copy.deepcopy(good)
    changed["outsideEligibleCounts"][0]["count"] = 2
    reject(changed)
    changed = copy.deepcopy(good)
    changed["targeted"][0]["count"] = 0
    reject(changed)
    changed = copy.deepcopy(good)
    changed["securitySeverity"].reverse()
    reject(changed)
    changed = copy.deepcopy(good)
    changed["securitySeverity"][0]["count"] = 1
    reject(changed)
    changed = copy.deepcopy(good)
    changed["diagnosticSeverity"][0]["unknown"] = "private"
    reject(changed)
    changed = copy.deepcopy(good)
    changed["outsideEligibleCounts"][0]["pathOrdinal"] = 2
    reject(changed)
    changed = copy.deepcopy(good)
    changed["trackedLocators"][0]["securitySeverity"] = "CRITICAL"
    reject(changed)

    assert authorities == 25 and failures == 57 and route_refusals == 5, (authorities, failures, route_refusals)
    return {
        "authorityPositive": 1,
        "authorityRefusals": authorities,
        "receiptPositive": 2,
        "holdReasons": len(carrier["REASONS"]),
        "receiptRefusals": failures,
        "routeRefusals": route_refusals,
        "actualHTTP": False,
        "actualToken": False,
        "actualManifest": False,
        "alertWrites": False,
    }


def verify_high(base, locator, carrier, manifest_sha):
    """Independently verify the closed high-only route, aggregate and locator schema."""
    expected = {**carrier["BASE_CODE_QUERY"], "tool_name": "CodeQL", "severity": "high"}
    assert base["base_query"]("code") == expected
    request = base["request_path"]("strmt7/FlitzZip", "code", None)
    assert request == (
        "/repos/strmt7/FlitzZip/code-scanning/alerts?"
        "state=open&per_page=100&sort=created&direction=asc&ref=refs%2Fheads%2Fmain&tool_name=CodeQL&severity=high"
    )
    cursor = ("after", "next-cursor")
    assert base["request_path"]("strmt7/FlitzZip", "code", cursor) == request + "&after=next-cursor"
    url = "https://api.github.com" + request.replace("/repos/strmt7/FlitzZip/", "/repositories/1269047288/")
    assert base["next_link"]("strmt7/FlitzZip", "code", "<" + url + '&after=next-cursor>; rel="next"') == cursor
    route_refused = 0
    for invalid in (
        url.replace("&severity=high", ""),
        url.replace("severity=high", "severity=medium"),
        url + "&severity=high",
        url.replace("&tool_name=CodeQL", ""),
        url + "&tool_guid=private",
    ):
        try:
            base["next_link"]("strmt7/FlitzZip", "code", "<" + invalid + '&after=next-cursor>; rel="next"')
        except base["Hold"] as error:
            assert error.args == ("LINK",)
            route_refused += 1
        else:
            raise AssertionError("unscoped high-only continuation admitted")
    try:
        carrier["bind_codeql_scope"](base, high_only=True)
    except base["Hold"] as error:
        assert error.args == ("AUTHORITY",)
    else:
        raise AssertionError("already-bound private query unexpectedly rebound")
    route_refused += 1

    cls = "HIGH_SECURITY_SEVERITY"
    raw = {
        1: ("CODEQL", cls, "HIGH", "ERROR", ("CURRENT_SCAN", 0, 1, 2, 1, 2, b"private", "a" * 40)),
        2: ("CODEQL", cls, "HIGH", "WARNING", ("PRIOR_SCAN", None, 2, 3, None, None, b"private", "b" * 40)),
    }
    good = locator["code_projection"](base, raw, 1, 1, 100, 100, manifest_sha, high_only=True)
    empty = locator["code_projection"](base, {}, 1, 1, 2, 2, manifest_sha, high_only=True)
    carrier["receipt"](good, 0, manifest_sha, 3, high_only=True)
    carrier["receipt"](empty, 0, manifest_sha, 3, high_only=True)
    for reason in carrier["HIGH_REASONS"]:
        value = carrier["hold"](reason, high_only=True)
        if reason in carrier["DUPLICATE_REASONS"]:
            value.update({"reason": reason, "passOrdinal": 2, "pageOrdinal": 2})
        carrier["receipt"](value, 78, manifest_sha, 3, high_only=True)
    assert carrier["HIGH_REASONS"] == (base["REASON_CODES"] | locator["HIGH_EXTRA_REASONS"]) - {"ALERT_DUPLICATE"}

    failures = 0

    def reject(value, rc=0, profile=True):
        nonlocal failures
        try:
            carrier["receipt"](value, rc, manifest_sha, 3, high_only=profile)
        except ValueError:
            failures += 1
        else:
            raise AssertionError("invalid closed high-only receipt admitted")

    reject(good, profile=False)
    reject(good, profile=1)
    for key, value in (
        ("scope", "OPEN_MAIN_CODEQL_ONLY"),
        ("count", 65),
        ("pages", [9, 1]),
        ("responseBytes", [8 * 1024 * 1024 + 1, 2]),
        ("targeted", [{"rule": cls, "count": 2}]),
        ("targeted", [{"selection": cls, "count": 1}]),
        ("trackedLocators", []),
        ("outsideEligibleCounts", []),
        ("coverage", "COMPLETE"),
        ("rawPathOutput", True),
        ("rawAlertIDsOutput", True),
        ("unknown", "private"),
    ):
        reject(dict(good, **{key: value}))
    for key, value in (
        ("selection", "private-rule"),
        ("securitySeverity", "CRITICAL"),
        ("pathOrdinal", 3),
        ("path", "private"),
        ("rule", "private-rule"),
    ):
        changed = copy.deepcopy(good)
        changed["trackedLocators"][0][key] = value
        reject(changed)
    changed = copy.deepcopy(good)
    changed["trackedLocators"].append(copy.deepcopy(changed["trackedLocators"][0]))
    reject(changed)
    changed = copy.deepcopy(good)
    changed["outsideEligibleCounts"][0]["pathOrdinal"] = 1
    reject(changed)
    changed = copy.deepcopy(good)
    changed["securitySeverity"][0]["count"] = 1
    changed["securitySeverity"][1]["count"] = 1
    reject(changed)
    changed = copy.deepcopy(good)
    changed["diagnosticSeverity"][0]["count"] = 0
    changed["diagnosticSeverity"][2]["count"] = 1
    reject(changed)
    duplicate = dict(
        carrier["hold"]("AUTHORITY", high_only=True),
        reason="ALERT_DUPLICATE_BETWEEN_PAGES",
        passOrdinal=1,
        pageOrdinal=9,
    )
    reject(duplicate, 78)
    reject(dict(carrier["hold"]("AUTHORITY", high_only=True), count=1), 78)
    reject(carrier["hold"]("AUTHORITY"), 78)

    assert route_refused == 6 and failures == 26
    return {
        "highReceiptPositive": 2,
        "highHoldReasons": len(carrier["HIGH_REASONS"]),
        "highReceiptRefusals": failures,
        "highRouteRefusals": route_refused,
        "actualHTTP": False,
        "alertWrites": False,
    }
