"""Invented observations for high-impact locator projection. No API or files."""

import copy
import hashlib
import json
import urllib.parse


def verify(base, observe, canonical):
    current = "a" * 40
    prior = "b" * 40
    rows = [
        ["src/a.cpp", "100644", "1" * 40, 100],
        ["src/b.hpp", "100644", "2" * 40, 20],
        ["tests/c.cpp", "100644", "3" * 40, 0],
    ]
    manifest_sha = hashlib.sha256(canonical(rows)).hexdigest()

    def alert(number, rule, security, diag, path, commit=prior, tool="CodeQL", start=1, end=2, c1=3, c2=4):
        return {
            "number": number,
            "state": "open",
            "tool": {"name": tool},
            "rule": {"id": rule, "severity": diag, "security_severity_level": security},
            "most_recent_instance": {
                "ref": "refs/heads/main",
                "state": "open",
                "commit_sha": commit,
                "location": {"path": path, "start_line": start, "end_line": end, "start_column": c1, "end_column": c2},
                "message": {"text": "PRIVATE_DO_NOT_EMIT_SNIPPET"},
            },
            "html_url": "https://private-do-not-output.invalid/",
        }

    def raw(values):
        return json.dumps(values, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")

    def link(page):
        query = base["base_query"]("code")
        query["page"] = str(page)
        return (
            "<https://api.github.com/repos/strmt7/FlitzZip/code-scanning/alerts?"
            + urllib.parse.urlencode(query)
            + '>; rel="next"'
        )

    positives = 0
    refused = 0
    base_id = 900000001
    one = alert(base_id, "cpp/stack-address-escape", "high", "error", "src/a.cpp", current)
    two = alert(base_id + 1, "cpp/stack-address-escape", "high", "error", "src/a.cpp", current)
    three = alert(
        base_id + 2,
        "cpp/suspicious-add-sizeof",
        "medium",
        "warning",
        "src/b.hpp",
        prior,
        start=3,
        end=5,
        c1=None,
        c2=None,
    )
    four = alert(base_id + 3, "cpp/suspicious-add-sizeof", "critical", "error", "build/generated.cpp", prior)
    five = alert(base_id + 4, "private-other-rule-two", "high", "warning", "private-relative-path")
    six = alert(base_id + 5, "private-other-rule", None, "note", "unknown-other-path")

    def perform(pages, manifest=rows, sha=manifest_sha, commit=current, clock=None):
        calls = []

        def fetch(repo, lane, pagination, remaining, deadline):
            assert repo == "strmt7/FlitzZip" and lane == "code" and type(remaining) is int
            idx = len(calls)
            assert idx < len(pages)
            expected_pagination, data, next_header = pages[idx]
            assert pagination == expected_pagination
            calls.append(pagination)
            return data, next_header

        result = observe(base, manifest, sha, commit, fetch, (lambda: 0.0) if clock is None else clock)
        return result, calls

    def two_pass(first, second=None):
        return [(None, raw(first), None), (None, raw(first if second is None else second), None)]

    def checked(pages, reason, *, duplicate=None, calls_expected=None, **kwargs):
        nonlocal refused
        outcome, calls = perform(pages, **kwargs)
        assert outcome["state"] == "HOLD" and outcome["reason"] == reason, (reason, outcome)
        assert outcome["scope"] == "OPEN_MAIN_CODEQL_ONLY"
        expected = {
            "state",
            "scope",
            "reason",
            "alertWrites",
            "rawAlertIDsOutput",
            "rawPathOutput",
            "rawCommitOutput",
            "snippetsOutput",
            "messagesOutput",
            "credentialOutput",
        }
        if duplicate is not None:
            expected |= {"passOrdinal", "pageOrdinal"}
            assert (outcome["passOrdinal"], outcome["pageOrdinal"]) == duplicate
        assert set(outcome) == expected
        assert all(
            outcome[k] is False for k in expected if k not in ("state", "scope", "reason", "passOrdinal", "pageOrdinal")
        )
        if calls_expected is not None:
            assert len(calls) == calls_expected
        refused += 1

    order1 = [one, two, three]
    order2 = [four, five, six]
    result, calls = perform(
        [
            (None, raw(order1), link(2)),
            (("page", "2"), raw(order2), None),
            (None, raw(order1[::-1]), link(2)),
            (("page", "2"), raw(order2[::-1]), None),
        ]
    )
    assert calls == [None, ("page", "2"), None, ("page", "2")]
    assert result["state"] == "OBSERVED" and result["count"] == 6 and result["pages"] == [2, 2]
    assert result["scope"] == "OPEN_MAIN_CODEQL_ONLY"
    assert result["locatorRosterScope"] == "TRACKED_CONVENTIONAL_CPP_SOURCE"
    assert result["responseBytes"] == [len(raw(order1)) + len(raw(order2))] * 2
    assert result["targeted"] == [
        {"rule": "STACK_ADDRESS_ESCAPE", "count": 2},
        {"rule": "SUSPICIOUS_ADD_SIZEOF", "count": 2},
    ]
    assert len(result["trackedLocators"]) == 2 and len(result["outsideEligibleCounts"]) == 1
    assert result["trackedLocators"][0]["pathOrdinal"] == 0
    assert result["trackedLocators"][0]["scanRelation"] == "CURRENT_SCAN"
    assert result["trackedLocators"][0]["count"] == 2
    assert result["trackedLocators"][1]["pathOrdinal"] == 1
    assert result["trackedLocators"][1]["scanRelation"] == "PRIOR_SCAN"
    assert result["trackedLocators"][1]["startColumn"] is None
    assert result["outsideEligibleCounts"][0]["count"] == 1
    assert sum(x["count"] for x in result["securitySeverity"]) == 6
    assert sum(x["count"] for x in result["diagnosticSeverity"]) == 6
    assert all(
        result[k] is False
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
    encoded = canonical(result)
    for prohibited in (
        str(base_id).encode(),
        b"src/a.cpp",
        b"src/b.hpp",
        b"build/generated.cpp",
        b"PRIVATE_DO_NOT_EMIT",
        b"OTHER_PRIVATE_TOOL",
        b"private-other-rule",
        b"private-do-not-output",
        current.encode(),
        prior.encode(),
    ):
        assert prohibited not in encoded
    positives += 1

    result, calls = perform(two_pass([]))
    assert result["state"] == "OBSERVED" and result["count"] == 0 and result["trackedLocators"] == []
    positives += 1

    same = [dict(one, number=base_id + n) for n in range(64)]
    result, _ = perform(two_pass(same))
    assert result["state"] == "OBSERVED" and result["trackedLocators"][0]["count"] == 64
    positives += 1

    altered_message = copy.deepcopy(one)
    altered_message["most_recent_instance"]["message"] = {"text": "different-private-ignored-content"}
    result, _ = perform(two_pass([one], [altered_message]))
    assert result["state"] == "OBSERVED" and result["count"] == 1
    positives += 1

    # Printable unknown rule/severity text is classified OTHER, not rejected.
    printable = dict(one, rule={"id": "\\n", "severity": "bad"})
    result, _ = perform(two_pass([printable]))
    assert result["state"] == "OBSERVED" and result["count"] == 1 and result["trackedLocators"] == []
    assert {"tool": "CODEQL", "severity": "OTHER", "count": 1} in result["diagnosticSeverity"]
    assert all(x["count"] == 0 for x in result["targeted"])
    positives += 1

    checked([], "MANIFEST", sha="0" * 64)
    checked([], "MANIFEST", manifest=rows[::-1], sha=hashlib.sha256(canonical(rows[::-1])).hexdigest())
    duplicated = [rows[0], rows[0]]
    checked([], "MANIFEST", manifest=duplicated, sha=hashlib.sha256(canonical(duplicated)).hexdigest())
    wrong_mode = [["src/a.cpp", "120000", "1" * 40, 100]]
    checked([], "MANIFEST", manifest=wrong_mode, sha=hashlib.sha256(canonical(wrong_mode)).hexdigest())
    wrong_path = [["../a.cpp", "100644", "1" * 40, 100]]
    checked([], "MANIFEST", manifest=wrong_path, sha=hashlib.sha256(canonical(wrong_path)).hexdigest())
    wrong_size = [["src/a.cpp", "100644", "1" * 40, -1]]
    checked([], "MANIFEST", manifest=wrong_size, sha=hashlib.sha256(canonical(wrong_size)).hexdigest())
    for wrong in (["src/a.txt", "100644", "1" * 40, 100], ["src/a.cpp", "100755", "1" * 40, 100]):
        rejected_manifest = [wrong]
        checked(
            [], "MANIFEST", manifest=rejected_manifest, sha=hashlib.sha256(canonical(rejected_manifest)).hexdigest()
        )
    checked([], "AUTHORITY", commit="0" * 40)
    checked(two_pass([one, one]), "ALERT_DUPLICATE_IN_PAGE", duplicate=(1, 1), calls_expected=1)
    checked(
        [(None, raw([one]), link(2)), (("page", "2"), raw([one]), None)],
        "ALERT_DUPLICATE_BETWEEN_PAGES",
        duplicate=(1, 2),
        calls_expected=2,
    )
    checked(two_pass([one], [one, one]), "ALERT_DUPLICATE_IN_PAGE", duplicate=(2, 1), calls_expected=2)
    checked(
        [(None, raw([one]), None), (None, raw([one]), link(2)), (("page", "2"), raw([one]), None)],
        "ALERT_DUPLICATE_BETWEEN_PAGES",
        duplicate=(2, 2),
        calls_expected=3,
    )
    checked([(None, raw([one]), link(2).replace("&tool_name=CodeQL", ""))], "LINK", calls_expected=1)
    checked(
        [(None, raw([one]), link(2).replace("tool_name=CodeQL", "tool_name=Other"))],
        "LINK",
        calls_expected=1,
    )
    checked([(None, raw([one]), link(2)), (("page", "2"), raw([two]), link(2))], "PAGINATION")
    checked(two_pass([dict(one, state="fixed")]), "ALERT_SHAPE")
    wrong_ref = copy.deepcopy(one)
    wrong_ref["most_recent_instance"]["ref"] = "refs/heads/other"
    checked(two_pass([wrong_ref]), "MAIN_REF")
    checked(two_pass([dict(one, tool="unknown")]), "ALERT_CLASS")
    checked(two_pass([dict(one, rule={"id": "\n", "severity": "bad"})]), "ALERT_CLASS")
    checked(two_pass([dict(one, rule={"id": "x" * 1025})]), "ALERT_CLASS")
    for field, value in (("commit_sha", "0" * 40), ("state", "fixed"), ("location", None)):
        changed = copy.deepcopy(one)
        changed["most_recent_instance"][field] = value
        checked(two_pass([changed]), "LOCATOR_SHAPE")
    for field, value in (
        ("path", "../bad"),
        ("path", "a\\\\b"),
        ("start_line", 0),
        ("end_line", 0),
        ("start_column", None),
        ("start_line", 10000001),
        ("end_column", 1000001),
    ):
        changed = copy.deepcopy(one)
        changed["most_recent_instance"]["location"][field] = value
        checked(two_pass([changed]), "LOCATOR_SHAPE")
    wrong_columns = copy.deepcopy(one)
    wrong_columns["most_recent_instance"]["location"].update(
        {"start_line": 1, "end_line": 1, "start_column": 7, "end_column": 6}
    )
    checked(two_pass([wrong_columns]), "LOCATOR_SHAPE")
    checked(two_pass(same + [dict(one, number=base_id + 64)]), "SELECTED_LIMIT")
    changed = copy.deepcopy(three)
    changed["most_recent_instance"]["commit_sha"] = "c" * 40
    checked(two_pass([three], [changed]), "UNSTABLE")
    changed = copy.deepcopy(four)
    changed["most_recent_instance"]["location"]["path"] = "build/changed.cpp"
    checked(two_pass([four], [changed]), "UNSTABLE")
    changed = copy.deepcopy(five)
    changed["tool"]["name"] = "OTHER_PRIVATE_TOOL"
    checked(two_pass([five], [changed]), "TOOL_SCOPE", calls_expected=2)
    checked(two_pass([changed]), "TOOL_SCOPE", calls_expected=1)
    changed = copy.deepcopy(six)
    changed["rule"]["id"] = "different-other-rule"
    checked(two_pass([six], [changed]), "UNSTABLE")
    changed = copy.deepcopy(three)
    changed["rule"]["security_severity_level"] = "high"
    checked(two_pass([three], [changed]), "UNSTABLE")
    checked(two_pass([one], []), "UNSTABLE")
    ticks = iter([0.0, 0.0, 241.0])
    checked([(None, raw([one]), None)], "DEADLINE", clock=lambda: next(ticks))
    assert positives == 5 and refused == 41, (positives, refused)
    return {
        "positive": positives,
        "refused": refused,
        "actualHTTP": False,
        "actualToken": False,
        "actualManifest": False,
        "alertWrites": False,
        "rawIDsOutput": False,
        "rawPathsOutput": False,
        "rawSnippetsOutput": False,
    }
