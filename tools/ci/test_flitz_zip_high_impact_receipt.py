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
    for changed in (same, dict(env, FLITZ_HIGH_IMPACT_BEFORE="0" * 40,
                               FLITZ_HIGH_IMPACT_REQUIRED_PARENT="0" * 40)):
        try:
            carrier["job_authority"](base, changed)
        except base["Hold"] as error:
            assert error.args == ("AUTHORITY",)
        else:
            raise AssertionError("authority unexpectedly admitted")
        authorities += 1

    def records(count=1):
        return {
            1: ("CODEQL", "STACK_ADDRESS_ESCAPE", "HIGH", "ERROR",
                ("CURRENT_SCAN", 0, 1, 2, 1, 2, b"private", after)),
            2: ("CODEQL", "SUSPICIOUS_ADD_SIZEOF", "MEDIUM", "WARNING",
                ("PRIOR_SCAN", None, 2, 3, None, None, b"private", before)),
            3: ("OTHER", None, "NONE", "NOTE", None),
        } if count else {}

    good = locator["code_projection"](base, records(), 1, 1, 100, 100, manifest_sha)
    empty = locator["code_projection"](base, records(0), 1, 1, 2, 2, manifest_sha)
    carrier["receipt"](good, 0, manifest_sha, 3)
    carrier["receipt"](empty, 0, manifest_sha, 3)
    for reason in carrier["REASONS"]:
        carrier["receipt"](carrier["hold"](reason), 78, manifest_sha, 3)
    assert carrier["REASONS"] == base["REASON_CODES"] | locator["EXTRA_REASONS"]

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
        ("count", True), ("count", 8001), ("count", 4), ("passes", True), ("http", 201),
        ("pages", [81, 1]), ("pages", [True, 1]), ("responseBytes", [1, 1]),
        ("manifestSha256", "0" * 64), ("locatorRosterScope", "ALL_TRACKED"),
        ("coverage", "COMPLETE"), ("dependabot", "ZERO"), ("scope", "ALL_BRANCHES"),
        ("alertWrites", True), ("credentialOutput", True), ("rawPathOutput", True),
        ("snapshot", "ATOMIC"), ("unknownField", "private"),
    ):
        changed = dict(good)
        changed[key] = value
        reject(changed)
    for key in good:
        if key in ("state", "trackedLocators", "outsideEligibleCounts", "targeted", "securitySeverity",
                   "diagnosticSeverity", "rawAlertIDsOutput", "manifestSha256"):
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

    for key, value in (("pathOrdinal", 3), ("pathOrdinal", True), ("startLine", 0),
                       ("endLine", 10000001), ("startColumn", None), ("count", 2),
                       ("scanRelation", "UNKNOWN"), ("rule", "PRIVATE_RULE"), ("path", "private")):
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

    assert authorities == 25 and failures == 48, (authorities, failures)
    return {"authorityPositive": 1, "authorityRefusals": authorities, "receiptPositive": 2,
            "holdReasons": len(carrier["REASONS"]), "receiptRefusals": failures,
            "actualHTTP": False, "actualToken": False, "actualManifest": False, "alertWrites": False}
