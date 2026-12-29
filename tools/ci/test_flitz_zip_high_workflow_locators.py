"""Invented observations for high-impact locator projection. No API or files."""

import copy
import hashlib
import json
import urllib.parse


def verify_high(base, observe, canonical):
    """Use a fresh high-security-only bound base namespace; no API, token or filesystem."""
    current, prior = "a" * 40, "b" * 40
    manifest = [[".github/workflows/Build.1.yml", "100644", "1" * 40, 100]]
    manifest_sha = hashlib.sha256(canonical(manifest)).hexdigest()

    def alert(number, path=".github/workflows/Build.1.yml", commit=prior):
        return {
            "number": number,
            "state": "open",
            "tool": {"name": "CodeQL"},
            "rule": {"id": "private-high-rule", "severity": "warning", "security_severity_level": "high"},
            "most_recent_instance": {
                "ref": "refs/heads/main",
                "state": "open",
                "commit_sha": commit,
                "location": {
                    "path": path,
                    "start_line": 1,
                    "end_line": 2,
                    "start_column": None,
                    "end_column": None,
                },
                "message": {"text": "PRIVATE_HIGH_DATA"},
            },
        }

    def raw(values):
        return json.dumps(values, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")

    def link(page):
        query = base["base_query"]("code")
        assert query["tool_name"] == "CodeQL" and query["severity"] == "high"
        query["page"] = str(page)
        return (
            "<https://api.github.com/repos/strmt7/FlitzZip/code-scanning/alerts?"
            + urllib.parse.urlencode(query)
            + '>; rel="next"'
        )

    def perform(pages, high_only=True):
        calls = []

        def fetch(repo, lane, pagination, remaining, deadline):
            assert repo == "strmt7/FlitzZip" and lane == "code" and 0 < remaining <= 8 * 1024 * 1024
            i = len(calls)
            assert i < len(pages) and pagination == pages[i][0]
            calls.append(pagination)
            return pages[i][1], pages[i][2]

        result = observe(base, manifest, manifest_sha, current, fetch, lambda: 0.0, high_only=high_only)
        return result, calls

    def two_pass(first, second=None):
        return [(None, raw(first), None), (None, raw(first if second is None else second), None)]

    positive, refused = 0, 0
    scope = "OPEN_MAIN_CODEQL_HIGH_SECURITY_ONLY"
    one = alert(900100001, commit=current)
    two = alert(900100002, "outside/generated.cpp")

    for pages, count in (
        (
            [
                (None, raw([one]), link(2)),
                (("page", "2"), raw([two]), None),
                (None, raw([one]), link(2)),
                (("page", "2"), raw([two]), None),
            ],
            2,
        ),
        (two_pass([]), 0),
        (two_pass([alert(900100001 + n) for n in range(64)]), 64),
    ):
        result, calls = perform(pages)
        assert len(calls) == len(pages)
        assert result["state"] == "OBSERVED" and result["scope"] == scope and result["count"] == count
        assert result["targeted"] == [{"selection": "HIGH_SECURITY_SEVERITY", "count": count}]
        assert {"tool": "CODEQL", "severity": "HIGH", "count": count} in result["securitySeverity"]
        assert sum(x["count"] for x in result["trackedLocators"] + result["outsideEligibleCounts"]) == count
        if count == 2:
            assert result["pages"] == [2, 2] and result["trackedLocators"][0]["pathOrdinal"] == 0
            assert result["trackedLocators"][0]["scanRelation"] == "CURRENT_SCAN"
            assert result["outsideEligibleCounts"] == [
                {
                    "selection": "HIGH_SECURITY_SEVERITY",
                    "securitySeverity": "HIGH",
                    "diagnosticSeverity": "WARNING",
                    "scanRelation": "PRIOR_SCAN",
                    "count": 1,
                }
            ]
        elif count == 64:
            assert len(result["trackedLocators"]) == 1 and result["trackedLocators"][0]["count"] == 64
        encoded = canonical(result)
        for prohibited in (
            b"900100001",
            b".github/workflows/Build.1.yml",
            b"outside/generated.cpp",
            b"private-high-rule",
            b"PRIVATE_HIGH_DATA",
            current.encode(),
            prior.encode(),
        ):
            assert prohibited not in encoded
        positive += 1

    altered_message = copy.deepcopy(one)
    altered_message["most_recent_instance"]["message"] = {"text": "private-different-message"}
    result, _ = perform(two_pass([one], [altered_message]))
    assert result["state"] == "OBSERVED" and result["count"] == 1
    positive += 1

    def rejects(pages, reason, calls_expected, duplicate=None):
        nonlocal refused
        outcome, calls = perform(pages)
        assert len(calls) == calls_expected
        assert outcome["state"] == "HOLD" and outcome["scope"] == scope and outcome["reason"] == reason
        assert "count" not in outcome and "trackedLocators" not in outcome
        assert all(
            outcome[k] is False
            for k in (
                "alertWrites",
                "rawAlertIDsOutput",
                "rawPathOutput",
                "rawCommitOutput",
                "snippetsOutput",
                "messagesOutput",
                "credentialOutput",
            )
        )
        if duplicate is not None:
            assert (outcome["passOrdinal"], outcome["pageOrdinal"]) == duplicate
        refused += 1

    for level in ("critical", "medium", "low", None, "HIGH"):
        changed = copy.deepcopy(one)
        changed["rule"]["security_severity_level"] = level
        rejects(two_pass([changed]), "HIGH_SECURITY_SCOPE", 1)
    changed = copy.deepcopy(one)
    changed["rule"]["id"] = None
    rejects(two_pass([changed]), "HIGH_SECURITY_SCOPE", 1)
    rejects(two_pass([dict(one, tool={"name": "Other"})]), "TOOL_SCOPE", 1)
    changed = copy.deepcopy(one)
    changed["most_recent_instance"]["location"] = None
    rejects(two_pass([changed]), "LOCATOR_SHAPE", 1)
    for invalid in (link(2).replace("&severity=high", ""), link(2).replace("severity=high", "severity=medium")):
        rejects([(None, raw([one]), invalid)], "LINK", 1)
    rejects(two_pass([one, one]), "ALERT_DUPLICATE_IN_PAGE", 1, (1, 1))
    rejects(
        [(None, raw([one]), link(2)), (("page", "2"), raw([one]), None)],
        "ALERT_DUPLICATE_BETWEEN_PAGES",
        2,
        (1, 2),
    )
    changed = copy.deepcopy(one)
    changed["rule"]["id"] = "different-private-high-rule"
    rejects(two_pass([one], [changed]), "UNSTABLE", 2)
    changed = copy.deepcopy(two)
    changed["most_recent_instance"]["location"]["path"] = "outside/changed.cpp"
    rejects(two_pass([two], [changed]), "UNSTABLE", 2)
    changed = copy.deepcopy(two)
    changed["most_recent_instance"]["commit_sha"] = "c" * 40
    rejects(two_pass([two], [changed]), "UNSTABLE", 2)
    rejects(two_pass([one], []), "UNSTABLE", 2)
    rejects(two_pass([alert(900100001 + n) for n in range(65)]), "SELECTED_LIMIT", 1)
    pages = [(None if i == 1 else ("page", str(i)), raw([alert(900100001 + i)]), link(i + 1)) for i in range(1, 9)]
    rejects(pages, "PAGE_LIMIT", 8)
    rejects([(None, b"x" * (8 * 1024 * 1024 + 1), None)], "BYTE_LIMIT", 1)
    invalid, calls = perform([], high_only=1)
    assert invalid["state"] == "HOLD" and invalid["reason"] == "AUTHORITY" and not calls
    refused += 1

    assert positive == 4 and refused == 20
    return {"highPositive": positive, "highRefused": refused, "actualHTTP": False, "actualToken": False}


PREREG = {'scope': 'Distinct privacy-only workflow/composite action YAML tracked ordinal; '
          'self carrier excluded exactly; '
          'no actual alert path or body; invented prereg before source',
 'carrier': '.github/workflows/flitz-zip-high-workflow-locators.yml',
 'scopeLabel': 'TRACKED_WORKFLOW_ACTION_YAML_EXCLUDING_CARRIER',
 'regularMode': '100644',
 'eligible': {'positive': ['.github/actions/x/action.yml',
                           '.github/actions/a/nested/action.yaml',
                           '.github/workflows/Build.1.yml',
                           '.github/workflows/z.yaml'],
              'negative': ['.github/workflows/flitz-zip-high-workflow-locators.yml',
                           '.github/workflows/sub/a.yml',
                           '.github/workflows/a.YML',
                           '.github/workflow/a.yml',
                           '.github/Workflows/a.yml',
                           '.github/workflows/a.txt',
                           '.github/workflows/.yml',
                           '.github/workflows/a b.yml',
                           '.github/workflows/../a.yml',
                           '.github/workflows/a\\b.yml',
                           '.github/actions/action.yml',
                           '.github/actions/x/Action.yml',
                           '.github/actions/x/a.yml',
                           '.github/actions/x/action.YML',
                           '.github/actions/../action.yml',
                           'action.yml',
                           'src/a.cpp',
                           'third_party/.github/workflows/a.yml',
                           '/.github/workflows/a.yml']},
 'manifest': {'rows': [['.github/actions/a/nested/action.yaml',
                        '100644',
                        '1111111111111111111111111111111111111111',
                        100],
                       ['.github/workflows/Build.1.yml',
                        '100644',
                        '2222222222222222222222222222222222222222',
                        200],
                       ['.github/workflows/z.yaml', '100644', '3333333333333333333333333333333333333333', 0]],
              'extent': 271,
              'sha': 'dc74692201ba0b6d634d22e2c74882ad4661ae4654aae606fd03017cab2ab5d7'},
 'cases': {'highPositive': {'alerts': [{'id': 900200001,
                                        'security': 'high',
                                        'diag': 'warning',
                                        'path': '.github/workflows/Build.1.yml',
                                        'scan': 'PRIOR_SCAN',
                                        'ordinal': 1,
                                        'start': 7,
                                        'end': 9,
                                        'c1': 2,
                                        'c2': 8},
                                       {'id': 900200002,
                                        'security': 'high',
                                        'diag': 'error',
                                        'path': '.github/actions/a/nested/action.yaml',
                                        'scan': 'CURRENT_SCAN',
                                        'ordinal': 0,
                                        'start': 1,
                                        'end': 1,
                                        'c1': None,
                                        'c2': None},
                                       {'id': 900200003,
                                        'security': 'high',
                                        'diag': 'warning',
                                        'path': '.github/workflows/flitz-zip-high-workflow-locators.yml',
                                        'scan': 'PRIOR_SCAN',
                                        'ordinal': None,
                                        'start': 4,
                                        'end': 4,
                                        'c1': None,
                                        'c2': None},
                                       {'id': 900200004,
                                        'security': 'high',
                                        'diag': 'warning',
                                        'path': 'src/a.cpp',
                                        'scan': 'PRIOR_SCAN',
                                        'ordinal': None,
                                        'start': 12,
                                        'end': 13,
                                        'c1': 1,
                                        'c2': 2}],
                            'current': 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa',
                            'prior': 'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb',
                            'expectedCount': 4,
                            'tracked': 2,
                            'outside': 2,
                            'trackedRows': [{'ordinal': 0,
                                             'scan': 'CURRENT_SCAN',
                                             'diagnostic': 'ERROR',
                                             'start': 1,
                                             'end': 1,
                                             'c1': None,
                                             'c2': None,
                                             'count': 1},
                                            {'ordinal': 1,
                                             'scan': 'PRIOR_SCAN',
                                             'diagnostic': 'WARNING',
                                             'start': 7,
                                             'end': 9,
                                             'c1': 2,
                                             'c2': 8,
                                             'count': 1}],
                            'outsideRows': [{'scan': 'PRIOR_SCAN', 'diagnostic': 'WARNING', 'count': 2}],
                            'securityHigh': 4,
                            'diagnosticError': 1,
                            'diagnosticWarning': 3,
                            'passes': 2,
                            'pages': [1, 1]},
           'noFallback': [False, 1],
           'manifestRefusals': ['self-carrier',
                                'wrong mode',
                                'duplicate path',
                                'unordered',
                                'wrong manifest digest',
                                'nested workflow',
                                'wrong composite basename'],
           'refusals': ['same count different outside path',
                        'same count different historical commit',
                        'non-high item',
                        'wrong tool',
                        'duplicate ID in page']},
 'actual': False}


def verify_workflow_scope(base, locator, canonical):
    """Use only the frozen invented workflow/composite ordinal source cases."""
    manifest = PREREG["manifest"]["rows"]
    manifest_sha = hashlib.sha256(canonical(manifest)).hexdigest()
    assert manifest_sha == PREREG["manifest"]["sha"]
    current = PREREG["cases"]["highPositive"]["current"]
    prior = PREREG["cases"]["highPositive"]["prior"]
    positives = PREREG["eligible"]["positive"]
    negatives = PREREG["eligible"]["negative"]
    assert all(locator["eligible_path"](path) is True for path in positives)
    assert all(locator["eligible_path"](path) is False for path in negatives)

    def alert(row):
        return {
            "number": row["id"],
            "state": "open",
            "tool": {"name": "CodeQL"},
            "rule": {"id": "invented-private-high", "severity": row["diag"], "security_severity_level": "high"},
            "most_recent_instance": {
                "ref": "refs/heads/main",
                "state": "open",
                "commit_sha": current if row["scan"] == "CURRENT_SCAN" else prior,
                "location": {
                    "path": row["path"],
                    "start_line": row["start"],
                    "end_line": row["end"],
                    "start_column": row["c1"],
                    "end_column": row["c2"],
                },
                "message": {"text": "PRIVATE-WORKFLOW-FIXTURE"},
            },
        }

    raw_alerts = [alert(row) for row in PREREG["cases"]["highPositive"]["alerts"]]

    def perform(first, second=None, rows=manifest, sha=manifest_sha, high_only=True):
        calls = []
        raw_pages = (canonical(first), canonical(first if second is None else second))

        def fetch(repo, lane, pagination, remaining, deadline):
            assert repo == "strmt7/FlitzZip" and lane == "code" and pagination is None
            assert 0 < remaining <= 8 * 1024 * 1024
            i = len(calls)
            assert i < 2
            calls.append(i)
            return raw_pages[i], None

        outcome = locator["observe"](base, rows, sha, current, fetch, lambda: 0.0, high_only=high_only)
        return outcome, calls

    result, calls = perform(raw_alerts, list(reversed(raw_alerts)))
    assert calls == [0, 1]
    assert result["state"] == "OBSERVED" and result["count"] == 4 and result["pages"] == [1, 1]
    assert result["scope"] == "OPEN_MAIN_CODEQL_HIGH_SECURITY_ONLY"
    assert result["locatorRosterScope"] == PREREG["scopeLabel"]
    assert result["targeted"] == [{"selection": "HIGH_SECURITY_SEVERITY", "count": 4}]
    expected = PREREG["cases"]["highPositive"]
    target = "HIGH_SECURITY_SEVERITY"
    assert result["trackedLocators"] == [
        {
            "selection": target,
            "securitySeverity": "HIGH",
            "diagnosticSeverity": row["diagnostic"],
            "scanRelation": row["scan"],
            "pathOrdinal": row["ordinal"],
            "startLine": row["start"],
            "endLine": row["end"],
            "startColumn": row["c1"],
            "endColumn": row["c2"],
            "count": row["count"],
        }
        for row in expected["trackedRows"]
    ]
    assert result["outsideEligibleCounts"] == [
        {
            "selection": target, "securitySeverity": "HIGH", "diagnosticSeverity": "WARNING",
            "scanRelation": "PRIOR_SCAN", "count": 2,
        }
    ]
    assert {"tool": "CODEQL", "severity": "ERROR", "count": 1} in result["diagnosticSeverity"]
    assert {"tool": "CODEQL", "severity": "WARNING", "count": 3} in result["diagnosticSeverity"]
    encoded = canonical(result)
    for row in expected["alerts"]:
        assert row["path"].encode() not in encoded and str(row["id"]).encode() not in encoded
    for private in (b"invented-private-high", b"PRIVATE-WORKFLOW-FIXTURE", current.encode(), prior.encode()):
        assert private not in encoded
    manifest_refused = 0

    def reject_manifest(rows, sha=None):
        nonlocal manifest_refused
        expected_sha = hashlib.sha256(canonical(rows)).hexdigest() if sha is None else sha
        outcome, used = perform(raw_alerts, rows=rows, sha=expected_sha)
        assert outcome["state"] == "HOLD" and outcome["reason"] == "MANIFEST" and not used
        manifest_refused += 1

    reject_manifest(sorted([*manifest, [PREREG["carrier"], "100644", "4" * 40, 100]]))
    bad = copy.deepcopy(manifest)
    bad[0][1] = "100755"
    reject_manifest(bad)
    reject_manifest([manifest[0], *manifest])
    reject_manifest(list(reversed(manifest)))
    reject_manifest(manifest, "0" * 64)
    reject_manifest(sorted([*manifest, [".github/workflows/nested/a.yml", "100644", "4" * 40, 1]]))
    reject_manifest(sorted([*manifest, [".github/actions/a/wrong.yml", "100644", "4" * 40, 1]]))
    authority_refused = 0
    for profile in PREREG["cases"]["noFallback"]:
        outcome, used = perform(raw_alerts, high_only=profile)
        assert outcome["state"] == "HOLD" and outcome["reason"] == "AUTHORITY" and not used
        assert outcome["scope"] == "OPEN_MAIN_CODEQL_HIGH_SECURITY_ONLY"
        authority_refused += 1
    direct_helper_refused = 0

    def unexpected_fetch(*_args):
        raise AssertionError("non-HIGH helper attempted a fetch")

    for name, args in (
        ("page_records", (base, b"not-json", {}, current)),
        ("pass_once", (base, {}, current, unexpected_fetch, 1.0, lambda: 0.0, [0, 0], 1)),
        ("code_projection", (base, {}, 1, 1, 2, 2, manifest_sha)),
    ):
        try:
            locator[name](*args, high_only=False)
        except base["Hold"] as error:
            assert error.args == ("AUTHORITY",)
        else:
            raise AssertionError("non-HIGH direct helper admitted")
        direct_helper_refused += 1
    assert direct_helper_refused == 3
    projection_refused = 0

    def reject_projection(first, second, reason, calls_expected):
        nonlocal projection_refused
        outcome, used = perform(first, second)
        assert outcome["state"] == "HOLD" and outcome["reason"] == reason and len(used) == calls_expected
        assert "count" not in outcome and "trackedLocators" not in outcome
        projection_refused += 1

    altered = copy.deepcopy(raw_alerts)
    altered[-1]["most_recent_instance"]["location"]["path"] = "outside/another.cpp"
    reject_projection(raw_alerts, altered, "UNSTABLE", 2)
    altered = copy.deepcopy(raw_alerts)
    altered[-1]["most_recent_instance"]["commit_sha"] = "c" * 40
    reject_projection(raw_alerts, altered, "UNSTABLE", 2)
    altered = copy.deepcopy(raw_alerts)
    altered[-1]["rule"]["security_severity_level"] = "medium"
    reject_projection(altered, altered, "HIGH_SECURITY_SCOPE", 1)
    altered = copy.deepcopy(raw_alerts)
    altered[-1]["tool"]["name"] = "Other"
    reject_projection(altered, altered, "TOOL_SCOPE", 1)
    altered = [*raw_alerts, raw_alerts[0]]
    reject_projection(altered, altered, "ALERT_DUPLICATE_IN_PAGE", 1)
    assert (manifest_refused, authority_refused, projection_refused) == (7, 2, 5)
    return {
        "workflowScopePositive": 1, "eligiblePositive": len(positives), "eligibleNegative": len(negatives),
        "manifestRefused": manifest_refused, "authorityRefused": authority_refused,
        "projectionRefused": projection_refused, "directHelperRefused": direct_helper_refused,
        "actualHTTP": False, "actualToken": False,
        "alertWrites": False, "rawPathOutput": False,
    }
