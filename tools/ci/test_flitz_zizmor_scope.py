"""Synthetic tests of the exact shared zizmor scope/admission contract."""

import copy
import json
import runpy
import unittest
from pathlib import Path

if "G" not in globals():
    G = runpy.run_path(str(Path(__file__).with_name("flitz_zizmor_scope.py")))
OWN = G["OWN"]
OTHER = ".github/workflows/other.yaml"
SOURCES = {OWN: "name: example\non: push\n", OTHER: "name: other\non: push\n"}
RULE = "zizmor/example"
HOLD = G["Hold"]


def row(path, size=1, mode="100644", fmt="sha1"):
    width = 40 if fmt == "sha1" else 64
    return (mode + " blob " + "a" * width + "  " + str(size) + "\t" + path + "\0").encode()


def location(path=OWN):
    return {
        "logicalLocations": [{"properties": {"symbolic": {}}}],
        "message": {"text": "synthetic"},
        "physicalLocation": {
            "artifactLocation": {"uri": path},
            "region": {
                "startLine": 1,
                "endLine": 1,
                "startColumn": 1,
                "endColumn": 5,
                "snippet": {"text": "name"},
                "sourceLanguage": "yaml",
            },
        },
    }


def report(empty=False):
    driver = {
        "downloadUri": "https://github.com/zizmorcore/zizmor",
        "informationUri": "https://docs.zizmor.sh",
        "name": "zizmor",
        "version": G["VERSION"],
        "semanticVersion": G["VERSION"],
    }
    results = []
    if not empty:
        driver["rules"] = [{"id": RULE, "name": "example"}]
        results = [
            {
                "codeFlows": [
                    {
                        "threadFlows": [
                            {
                                "locations": [
                                    {"importance": "essential", "location": location()},
                                    {"importance": "important", "location": location(OTHER)},
                                ]
                            }
                        ]
                    }
                ],
                "kind": "fail",
                "level": "warning",
                "locations": [location()],
                "message": {"text": "synthetic"},
                "properties": {"zizmor/confidence": "High", "zizmor/severity": "Medium", "zizmor/persona": "Auditor"},
                "ruleId": RULE,
            }
        ]
    return {
        "$schema": G["SCHEMA"],
        "version": "2.1.0",
        "runs": [{"invocations": [{"executionSuccessful": True}], "results": results, "tool": {"driver": driver}}],
    }


def admit(value):
    return G["validate_sarif"](json.dumps(value).encode(), SOURCES)


class ScopeTest(unittest.TestCase):
    def test_native_and_tree_order(self):
        for fmt in ("sha1", "sha256"):
            rows = G["tree_rows"](row(OTHER, 2, fmt=fmt) + row(OWN, fmt=fmt), fmt)
            self.assertEqual(list(rows), sorted((OWN, OTHER)))
            self.assertEqual(rows[OTHER][1], 2)
            self.assertEqual(len(G["native"](b"source", fmt)), 40 if fmt == "sha1" else 64)
        self.assertEqual(G["REPOS"], {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha1"})
        repo = "strmt7/FlitzRAM"
        env = {
            "GITHUB_REPOSITORY": repo,
            "GITHUB_REF": "refs/heads/main",
            "FLITZ_PUBLIC": "false",
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_WORKFLOW_REF": repo + "/" + OWN + "@refs/heads/main",
            "GITHUB_SHA": "a" * 64,
            "GITHUB_WORKFLOW_SHA": "a" * 64,
        }
        # The old native width fails before any directory or tool observation.
        with self.assertRaises(HOLD) as error:
            G["bound_context"](env)
        self.assertEqual(str(error.exception), "SUBJECT")

    def test_tree_refusals(self):
        cases = (
            b"",
            row(OWN)[:-1],
            row(OTHER),
            row(OWN) * 2,
            row(OWN, mode="100755"),
            row(OWN, mode="120000"),
            row(OWN, size=0),
            row(OWN, size=G["FILE_CAP"] + 1),
            row(OWN, fmt="sha256"),
            row(OWN) + row(".github/workflows/nested/x.yml"),
            row(OWN) + row(".github/workflows/README.md"),
            row(OWN) + row(".github/workflows/-bad.yml"),
            row(OWN) + b"bad\0",
        )
        for raw in cases:
            with self.subTest(case=cases.index(raw)), self.assertRaises(HOLD):
                G["tree_rows"](raw, "sha1")
        with self.assertRaises(HOLD):
            G["tree_rows"](row(OWN), "invalid")

    def test_tree_count_and_total(self):
        many = row(OWN) + b"".join(row(f".github/workflows/a-{i}.yml") for i in range(256))
        with self.assertRaises(HOLD):
            G["tree_rows"](many, "sha1")
        large = row(OWN) + b"".join(row(f".github/workflows/b-{i}.yml", G["FILE_CAP"]) for i in range(16))
        with self.assertRaises(HOLD):
            G["tree_rows"](large, "sha1")

    def test_json_duplicate_and_constant(self):
        self.assertEqual(G["parse_json"](b'{"x":[1,true]}', 100), {"x": [1, True]})
        for raw in (b'{"x":1,"x":2}', b'{"x":NaN}', b'{"x":Infinity}', b""):
            with self.subTest(raw=raw), self.assertRaises(HOLD):
                G["parse_json"](raw, 100)
        with self.assertRaises(ValueError):
            G["parse_json"](b'{"x":', 100)
        with self.assertRaises(HOLD):
            G["parse_json"](b"{}", 1)

    def test_positive_and_zero(self):
        self.assertEqual(admit(report()), {"note": 0, "warning": 1, "error": 0})
        self.assertEqual(admit(report(empty=True)), {"note": 0, "warning": 0, "error": 0})

    def test_scope_and_coordinates(self):
        changes = (
            ("uri", "../outside.yml"),
            ("uri", "https://example.test/a.yml"),
            ("startLine", 0),
            ("endLine", 9),
            ("startColumn", True),
            ("endColumn", 99),
            ("endColumn", 0),
            ("snippet", {"text": "invented"}),
            ("sourceLanguage", "not-yaml"),
        )
        for key, value in changes:
            for flow in (False, True):
                candidate = report()
                result = candidate["runs"][0]["results"][0]
                loc = (
                    result["codeFlows"][0]["threadFlows"][0]["locations"][1]["location"]
                    if flow
                    else result["locations"][0]
                )
                physical = loc["physicalLocation"]
                if key == "uri":
                    physical["artifactLocation"]["uri"] = value
                else:
                    physical["region"][key] = value
                with self.subTest(key=key, flow=flow), self.assertRaises(HOLD):
                    admit(candidate)

    def test_report_and_join_refusals(self):
        def changed(fn):
            candidate = report()
            fn(candidate["runs"][0])
            return candidate

        cases = (
            changed(lambda run: run["invocations"][0].update(executionSuccessful=1)),
            changed(lambda run: run["invocations"].append({"executionSuccessful": True})),
            changed(lambda run: run["tool"]["driver"].update(version="0")),
            changed(lambda run: run["tool"]["driver"].update(downloadUri="https://invalid.test")),
            changed(lambda run: run["tool"]["driver"]["rules"].append({"id": RULE})),
            changed(lambda run: run["tool"]["driver"]["rules"].append({"id": "zizmor/unused"})),
            changed(lambda run: run["results"][0].update(ruleId="zizmor/unknown")),
            changed(lambda run: run["results"][0].update(kind="review", level="error")),
            changed(lambda run: run["results"][0].update(level="unknown")),
            changed(lambda run: run["results"][0].update(codeFlows=[])),
            changed(lambda run: run["results"][0].update(locations=[])),
            changed(lambda run: run["results"][0]["locations"][0].update(invented=True)),
            changed(lambda run: run["results"][0].update(properties={})),
        )
        for i, candidate in enumerate(cases):
            with self.subTest(i=i), self.assertRaises(HOLD):
                admit(candidate)
        self.assertEqual(admit(copy.deepcopy(report())), {"note": 0, "warning": 1, "error": 0})

    def test_closed_rule_family_catalog_and_privacy(self):
        names = G["KNOWN_RULE_FAMILIES"]
        self.assertEqual(len(names), 42)
        self.assertEqual(len(set(names)), 42)
        cases = [("zizmor/" + name, "review", "note", "Informational") for name in names]
        cases.append(("zizmor/invented-private", "fail", "note", "Low"))
        candidate = self.family_report(cases)
        raw = json.dumps(candidate).encode()
        count, summary = G["validate_sarif"](raw, SOURCES, with_families=True)
        self.assertEqual(count, {"note": 43, "warning": 0, "error": 0})
        self.assertEqual(G["validate_sarif"](raw, SOURCES), count)
        self.assertEqual(
            [row["family"] for row in summary["families"]],
            [name.upper().replace("-", "_") for name in names] + ["UNKNOWN"],
        )
        self.assertTrue(all(row["sarif"]["note"] == 1 for row in summary["families"]))
        self.assertEqual(summary["unknownRuleResults"], 1)
        self.assertEqual(summary["unknownNativeSeverityResults"], 0)
        self.assertEqual(summary["results"], 43)
        rendered = G["canonical"](summary)
        for private in (b"invented-private", b"zizmor/", b"synthetic", OWN.encode(), OTHER.encode()):
            self.assertNotIn(private, rendered)
        self.assertIs(summary["rawIdentifiersOutput"], False)
        self.assertIs(summary["rawMessagesOutput"], False)
        self.assertIs(summary["alertWrites"], False)

    @staticmethod
    def family_report(cases):
        value = report()
        run = value["runs"][0]
        template = run["results"][0]
        run["results"] = []
        ids = []
        for rule, kind, level, severity in cases:
            if rule not in ids:
                ids.append(rule)
            result = copy.deepcopy(template)
            result.update(ruleId=rule, kind=kind, level=level)
            result["properties"]["zizmor/severity"] = severity
            run["results"].append(result)
        run["tool"]["driver"]["rules"] = [{"id": rule, "name": "synthetic"} for rule in ids]
        return value

    def test_family_severity_dimensions_and_unknown(self):
        known = "zizmor/template-injection"
        cases = (
            (known, "review", "note", "Informational"),
            (known, "fail", "note", "Low"),
            (known, "fail", "warning", "Medium"),
            (known, "fail", "error", "High"),
            ("zizmor/unrecognized-private", "fail", "warning", "High"),
            ("zizmor/secrets-outside-env", "fail", "note", {"invented": "private-value"}),
        )
        raw = json.dumps(self.family_report(cases)).encode()
        count, summary = G["validate_sarif"](raw, SOURCES, with_families=True)
        self.assertEqual(count, {"note": 3, "warning": 2, "error": 1})
        self.assertEqual(G["validate_sarif"](raw, SOURCES), count)
        rows = {row["family"]: row for row in summary["families"]}
        self.assertEqual(set(rows), {"TEMPLATE_INJECTION", "SECRETS_OUTSIDE_ENV", "UNKNOWN"})
        self.assertEqual(rows["TEMPLATE_INJECTION"]["sarif"], {"note": 2, "warning": 1, "error": 1})
        self.assertEqual(
            rows["TEMPLATE_INJECTION"]["nativeSeverity"],
            {"informational": 1, "low": 1, "medium": 1, "high": 1, "unknown": 0},
        )
        self.assertEqual(rows["SECRETS_OUTSIDE_ENV"]["nativeSeverity"]["unknown"], 1)
        self.assertEqual(rows["UNKNOWN"]["nativeSeverity"]["unknown"], 1)
        self.assertEqual(summary["unknownRuleResults"], 1)
        self.assertEqual(summary["unknownNativeSeverityResults"], 2)
        self.assertEqual(summary["results"], 6)
        self.assertNotIn(b"private-value", G["canonical"](summary))
        count, summary = G["validate_sarif"](json.dumps(report(empty=True)).encode(), SOURCES, with_families=True)
        self.assertEqual(count, {"note": 0, "warning": 0, "error": 0})
        self.assertEqual([row["family"] for row in summary["families"]], ["UNKNOWN"])
        self.assertEqual(summary["results"], 0)
        self.assertEqual(summary["unknownNativeSeverityResults"], 0)


if __name__ == "__main__":
    unittest.main()
