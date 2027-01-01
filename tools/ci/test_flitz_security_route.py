"""Original synthetic controls for the common FLITZ route intent, no I/O."""

import copy
import hashlib
import itertools
import unittest

import flitz_security_route as route

EXPECTED_PROFILES = {
    "strmt7/FlitzZip": ("sha1", 40),
    "strmt7/FlitzFS": ("sha1", 40),
    "strmt7/FlitzRAM": ("sha1", 40),
}
EXPECTED_METHODS = (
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


def token(width, ch):
    return ch * width


def row(path, width, ch="a", mode="100644", size=12):
    return [path, mode, token(width, ch), size]


def roster(rows):
    ordered = sorted(rows, key=lambda value: value[0].encode("utf-8"))
    return hashlib.sha256(route.canonical(ordered)).hexdigest()


def snapshot(rows, width, mark):
    return dict(
        head=token(width, mark), tree=token(width, "f" if mark == "b" else "e"), rosterSHA256=roster(rows), rows=rows
    )


def profiles():
    return {name: {"state": "ENROLLED", "profileSHA256": token(64, "a")} for name in EXPECTED_METHODS}


def row_map(rows):
    return {item[0]: item for item in rows}


def delta(old, new):
    a, b = row_map(old), row_map(new)
    result = []
    for path in sorted(a.keys() | b.keys()):
        if a.get(path) == b.get(path):
            continue
        result.append(
            dict(
                status="M" if path in a and path in b else "D" if path in a else "A",
                old=copy.deepcopy(a.get(path)),
                new=copy.deepcopy(b.get(path)),
            )
        )
    return result


def fixture(repository, changed=("src/a.cpp",), extra=(), remove=(), event="push", comparison="COMPLETE_ANCESTOR"):
    fmt, width = EXPECTED_PROFILES[repository]
    old = [
        row(path, width)
        for path in (
            "src/a.cpp",
            "src/b.cpp",
            "include/x.hpp",
            "include/y.hpp",
            "src/unconfigured.cpp",
            "docs/notes.md",
            ".github/workflows/ci.yml",
            "tools/dep-lock.json",
        )
    ]
    new = [row(item[0], width, "c") if item[0] in changed else item.copy() for item in old if item[0] not in remove]
    new.extend(row(path, width, "d") for path in extra)
    cur = snapshot(new, width, "b")
    prior = snapshot(old, width, "a")
    paths = row_map(new)
    units = [
        {"occurrence": token(64, "1"), "tu": "src/a.cpp", "dependencies": ["src/a.cpp", "include/x.hpp"]},
        {
            "occurrence": token(64, "2"),
            "tu": "src/b.cpp",
            "dependencies": ["src/b.cpp", "include/x.hpp", "include/y.hpp"],
        },
    ]
    units = [u for u in units if u["tu"] in paths and all(p in paths for p in u["dependencies"])]
    graph = (
        dict(
            head=cur["head"],
            tree=cur["tree"],
            rosterSHA256=cur["rosterSHA256"],
            manifestSHA256=token(64, "4"),
            toolSHA256=token(64, "5"),
            policySHA256=token(64, "6"),
            units=units,
        )
        if units
        else None
    )
    return dict(
        schema=route.SCHEMA,
        repository=repository,
        objectFormat=fmt,
        event=event,
        ref="refs/pull/42/merge" if event == "pull_request" else "refs/heads/main",
        comparison=comparison,
        policySHA256=token(64, "6"),
        current=cur,
        before=prior if comparison == "COMPLETE_ANCESTOR" else None,
        diff=delta(old, new) if comparison == "COMPLETE_ANCESTOR" else None,
        configuration=graph,
        methods=profiles(),
    )


def rebind(doc):
    doc["current"]["rosterSHA256"] = roster(doc["current"]["rows"])
    if doc["configuration"] is not None:
        doc["configuration"]["rosterSHA256"] = doc["current"]["rosterSHA256"]


def result(doc):
    return route.route(route.canonical(doc))


class CommonRouteTests(unittest.TestCase):
    def assert_hold(self, doc, reason):
        out = result(doc)
        self.assertEqual(out["state"], "HOLD_INPUT")
        self.assertEqual(out["reason"], reason)
        self.assertTrue(out["broadConfiguredRequired"])
        self.assertEqual(set(out["methods"].values()), {"HOLD_INPUT"})
        self.assertFalse(out["uploadAuthorized"])
        self.assertFalse(out["invocationAuthorized"])
        self.assertFalse(out["newSkipAuthorized"])
        return out

    def assert_intent(self, doc, selected, broad):
        out = result(doc)
        self.assertEqual(out["state"], "SHADOW_ROUTE_INTENT", out)
        self.assertEqual(out["selectedOccurrences"], sorted(selected))
        self.assertEqual(out["broadConfiguredRequired"], broad)
        self.assertEqual(out["actualCoverage"], "UNASSESSED")
        self.assertEqual(out["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertTrue(out["unknownNeverSkip"])
        self.assertTrue(out["existingMethodRetained"])
        self.assertFalse(out["uploadAuthorized"])
        self.assertFalse(out["invocationAuthorized"])
        self.assertFalse(out["newSkipAuthorized"])
        self.assertEqual(set(out["methods"]), set(EXPECTED_METHODS))
        self.assertEqual(out["queueIntent"]["head"], doc["current"]["head"])
        self.assertEqual(out["queueIntent"]["scope"], "PER_HEAD_METHOD")
        self.assertFalse(out["queueIntent"]["cancelInProgress"])
        self.assertFalse(out["queueIntent"]["sharedPendingGroup"])
        return out

    def test_closed_literal_method_and_profile_roster(self):
        self.assertEqual(route.PROFILES, EXPECTED_PROFILES)
        self.assertEqual(route.METHODS, EXPECTED_METHODS)
        self.assertEqual(len(route.METHODS), 21)
        self.assertEqual(len(set(route.METHODS)), 21)

    def test_exact_native_profiles_and_affected_dependencies(self):
        for repo, changed in itertools.product(
            EXPECTED_PROFILES, (("src/a.cpp",), ("src/b.cpp",), ("include/x.hpp",), ("include/y.hpp",))
        ):
            selected = {
                "src/a.cpp": ["1"],
                "src/b.cpp": ["2"],
                "include/x.hpp": ["1", "2"],
                "include/y.hpp": ["2"],
            }[changed[0]]
            doc = fixture(repo, changed)
            out = self.assert_intent(doc, [token(64, ch) for ch in selected], False)
            self.assertEqual(out["unconfiguredTU"], 1)
            self.assertEqual(out["unconfiguredDisposition"], "UNASSESSED_NOT_CONFIGURED")
            self.assertTrue(out["configuredScopeOnly"])
            self.assertEqual(out["configuredEdges"], 5)
            self.assertEqual(out["statusCounts"]["M"], 1)
            self.assertEqual(out["objectFormat"], route.PROFILES[repo][0])

    def test_all_broad_events_and_profiles(self):
        events = (
            ("push", "INITIAL"),
            ("push", "NONANCESTOR"),
            ("push", "UNAVAILABLE"),
            ("schedule", "PERIODIC"),
            ("workflow_dispatch", "MANUAL"),
            ("pull_request", "PR_READ_ONLY"),
        )
        for repo, (event, comparison) in itertools.product(EXPECTED_PROFILES, events):
            out = self.assert_intent(
                fixture(repo, event=event, comparison=comparison), [token(64, "1"), token(64, "2")], True
            )
            self.assertIn("FULL_" + comparison, out["reasons"])
            expected = "REQUIRED_CURRENT" if event == "pull_request" else "NOT_EVENT_APPLICABLE"
            self.assertEqual(out["methods"]["dependency-review"], expected)

    def test_unknown_policy_and_unconfigured_never_reduce(self):
        for repo, changed in itertools.product(
            EXPECTED_PROFILES,
            (
                ("docs/notes.md",),
                (".github/workflows/ci.yml",),
                ("tools/dep-lock.json",),
                ("src/unconfigured.cpp",),
                ("include/x.hpp", "docs/notes.md"),
                ("src/a.cpp", "tools/dep-lock.json"),
            ),
        ):
            out = self.assert_intent(fixture(repo, changed), [token(64, "1"), token(64, "2")], True)
            self.assertTrue(out["reasons"])

    def test_monotonic_shadow_delta_union(self):
        for repo in EXPECTED_PROFILES:
            base = self.assert_intent(fixture(repo, ("src/a.cpp",)), [token(64, "1")], False)
            for path in (
                "src/b.cpp",
                "include/x.hpp",
                "include/y.hpp",
                "docs/notes.md",
                ".github/workflows/ci.yml",
                "tools/dep-lock.json",
                "src/unconfigured.cpp",
            ):
                out = result(fixture(repo, ("src/a.cpp", path)))
                self.assertEqual(out["state"], "SHADOW_ROUTE_INTENT")
                self.assertLessEqual(set(base["selectedOccurrences"]), set(out["selectedOccurrences"]))
                self.assertEqual(out["methods"], base["methods"])
                self.assertFalse(out["newSkipAuthorized"])

    def test_full_permutations_preserve_semantic_intent(self):
        for repo in EXPECTED_PROFILES:
            doc = fixture(repo, ("src/a.cpp", "include/y.hpp", "docs/notes.md"))
            base = result(doc)
            for changed in itertools.permutations(doc["diff"]):
                altered = copy.deepcopy(doc)
                altered["diff"] = list(changed)
                altered["current"]["rows"].reverse()
                altered["before"]["rows"].reverse()
                altered["configuration"]["units"].reverse()
                for unit in altered["configuration"]["units"]:
                    unit["dependencies"].reverse()
                out = result(altered)
                self.assertEqual(
                    {k: v for k, v in out.items() if k != "inputSHA256"},
                    {k: v for k, v in base.items() if k != "inputSHA256"},
                )

    def test_add_delete_rename_copy_are_broad_and_exact(self):
        for repo in EXPECTED_PROFILES:
            doc = fixture(repo, (), extra=("src/new.cpp",), remove=("docs/notes.md",))
            out = self.assert_intent(doc, [token(64, "1"), token(64, "2")], True)
            self.assertEqual(out["statusCounts"]["A"], 1)
            self.assertEqual(out["statusCounts"]["D"], 1)
            rename = copy.deepcopy(doc)
            remove = next(r for r in rename["diff"] if r["status"] == "D")
            add = next(r for r in rename["diff"] if r["status"] == "A")
            rename["diff"] = [{"status": "R", "old": remove["old"], "new": add["new"]}]
            out = self.assert_intent(rename, [token(64, "1"), token(64, "2")], True)
            self.assertEqual(out["changedRows"], 2)
            self.assertEqual(out["statusCounts"]["R"], 1)
            copied = fixture(repo, (), extra=("src/new.cpp",))
            old = row_map(copied["before"]["rows"])["src/a.cpp"]
            new = row_map(copied["current"]["rows"])["src/new.cpp"]
            new[1:] = old[1:]
            rebind(copied)
            copied["diff"] = [{"status": "C", "old": old, "new": new}]
            out = self.assert_intent(copied, [token(64, "1"), token(64, "2")], True)
            self.assertEqual(out["changedRows"], 1)
            self.assertEqual(out["relatedPaths"], 2)
            self.assertEqual(out["statusCounts"]["C"], 1)

    def test_diff_incomplete_duplicate_and_foreign_endpoint(self):
        for repo in EXPECTED_PROFILES:
            d = fixture(repo, ("src/a.cpp", "include/y.hpp"))
            for case, reason in (
                ("missing", "DIFF_INCOMPLETE"),
                ("duplicate", "DIFF_OVERLAP"),
                ("foreign-old", "DIFF_OLD_JOIN"),
                ("foreign-new", "DIFF_NEW_JOIN"),
                ("status", "DIFF_STATUS"),
                ("bad-add", "DIFF_ADD"),
            ):
                x = copy.deepcopy(d)
                if case == "missing":
                    x["diff"].pop()
                elif case == "duplicate":
                    x["diff"].append(x["diff"][0])
                elif case == "foreign-old":
                    x["diff"][0]["old"][3] += 1
                elif case == "foreign-new":
                    x["diff"][0]["new"][3] += 1
                elif case == "status":
                    x["diff"][0]["status"] = "X"
                else:
                    x["diff"][0]["status"] = "A"
                self.assert_hold(x, reason)

    def test_wrong_native_identity_event_and_schema(self):
        for repo in EXPECTED_PROFILES:
            for field, value, reason in (
                ("repository", "strmt7/Other", "INPUT_REPOSITORY"),
                ("objectFormat", "wrong", "INPUT_POLICY"),
                ("objectFormat", "sha256", "INPUT_POLICY"),
                ("ref", "refs/heads/other", "EVENT_REF"),
                ("event", "workflow_run", "EVENT_UNKNOWN"),
                ("comparison", "MANUAL", "EVENT_PUSH"),
                ("policySHA256", "0", "INPUT_POLICY"),
                ("schema", "future", "INPUT_REPOSITORY"),
            ):
                x = fixture(repo)
                x[field] = value
                self.assert_hold(x, reason)
            x = fixture(repo)
            x["current"]["head"] = token(64 if x["objectFormat"] == "sha1" else 40, "a")
            self.assert_hold(x, "CENSUS_NATIVE")
            x = fixture(repo)
            x["current"]["head"] = "0" * route.PROFILES[repo][1]
            self.assert_hold(x, "CENSUS_NATIVE")

    def test_bad_path_modes_and_duplicate_rows(self):
        for repo in EXPECTED_PROFILES:
            for path in (
                "/a",
                "../a",
                "a//b",
                "a/./b",
                "a/.git/b",
                "a\\b",
                "C:a",
                "a\u0000b",
                "x" * 1025,
                "a/CON.txt",
                "a/LPT1",
                "a/foo.",
                "a/foo ",
                "\u03b1.cpp",
            ):
                x = fixture(repo)
                x["current"]["rows"][0][0] = path
                rebind(x)
                self.assert_hold(x, "ROW_IDENTITY")
            x = fixture(repo)
            x["current"]["rows"].append(x["current"]["rows"][0])
            rebind(x)
            self.assert_hold(x, "CENSUS_DUPLICATE_OR_ALIAS")
            x = fixture(repo)
            alias = x["current"]["rows"][0].copy()
            alias[0] = alias[0].upper()
            x["current"]["rows"].append(alias)
            rebind(x)
            self.assert_hold(x, "CENSUS_DUPLICATE_OR_ALIAS")
            x = fixture(repo)
            x["current"]["rows"][0][3] = True
            rebind(x)
            self.assert_hold(x, "ROW_EXTENT")
            x = fixture(repo)
            x["current"]["rows"][0][1] = "100000"
            rebind(x)
            self.assert_hold(x, "ROW_IDENTITY")

    def test_conservative_win32_reserved_chars_and_device_aliases(self):
        for repo in EXPECTED_PROFILES:
            for path in (
                "a/<b",
                "a/>b",
                'a/"b',
                "a/|b",
                "a/?b",
                "a/*b",
                "a/ lead",
                "a/CON .txt",
                "a/prn  .bin",
                "a/LPT1 .cpp",
                "a/CONIN$",
                "a/conout$.txt",
            ):
                x = fixture(repo)
                x["current"]["rows"][0][0] = path
                rebind(x)
                self.assert_hold(x, "ROW_IDENTITY")
            # Similar ordinary names remain admissible, without using any
            # path as a native filesystem name in this pure route.
            for path in ("a/CONx.txt", "a/LPT10.txt", "a/name with spaces.txt"):
                x = fixture(repo, (), extra=(path,))
                self.assert_intent(x, [token(64, "1"), token(64, "2")], True)

    def test_directory_prefix_casing_and_leaf_directory_collisions(self):
        for repo in EXPECTED_PROFILES:
            width = EXPECTED_PROFILES[repo][1]
            for paths in (
                ("Src/other.cpp",),
                ("foo", "foo/bar"),
                ("foo", "FOO/bar"),
                ("foo/bar", "foo"),
                ("foo/bar", "FOO"),
            ):
                x = fixture(repo)
                x["current"]["rows"].extend(row(path, width, "d") for path in paths)
                rebind(x)
                self.assert_hold(x, "CENSUS_PREFIX_ALIAS")

    def test_special_present_broad_without_following(self):
        for repo in EXPECTED_PROFILES:
            x = fixture(repo)
            width = route.PROFILES[repo][1]
            link = row("docs/special", width, "d", mode="120000", size=3)
            x["current"]["rows"].append(link)
            x["diff"].append({"status": "A", "old": None, "new": link})
            rebind(x)
            out = self.assert_intent(x, [token(64, "1"), token(64, "2")], True)
            self.assertIn("SPECIAL_TRACKED_PRESENT", out["reasons"])

    def test_graph_missing_stale_unknown_or_duplicate(self):
        for repo in EXPECTED_PROFILES:
            d = fixture(repo)
            x = copy.deepcopy(d)
            x["configuration"] = None
            out = self.assert_intent(x, [], True)
            self.assertEqual(out["methods"]["clang-configured"], "HOLD_GRAPH_UNASSESSED")
            self.assertEqual(out["unconfiguredDisposition"], "UNASSESSED_NO_GRAPH")
            for case, reason in (
                ("head", "GRAPH_IDENTITY"),
                ("policy", "GRAPH_POLICY"),
                ("foreign", "GRAPH_DEPENDENCY_IDENTITY"),
                ("duplicate", "GRAPH_DEPENDENCY_ROSTER"),
                ("occurrence", "GRAPH_UNIT_IDENTITY"),
            ):
                x = copy.deepcopy(d)
                graph = x["configuration"]
                if case == "head":
                    graph["head"] = token(route.PROFILES[repo][1], "d")
                elif case == "policy":
                    graph["policySHA256"] = token(64, "7")
                elif case == "foreign":
                    graph["units"][0]["dependencies"].append("src/unknown.cpp")
                elif case == "duplicate":
                    graph["units"][0]["dependencies"].append("src/a.cpp")
                else:
                    graph["units"][1]["occurrence"] = graph["units"][0]["occurrence"]
                self.assert_hold(x, reason)

    def test_methods_unqualified_independent_and_no_new_target(self):
        for repo in EXPECTED_PROFILES:
            d = fixture(repo)
            for method in ("semgrep", "codeql-source", "devskim"):
                d["methods"][method]["state"] = "HOLD_UNQUALIFIED"
            out = self.assert_intent(d, [token(64, "1")], False)
            for method in ("semgrep", "codeql-source", "devskim"):
                self.assertEqual(out["methods"][method], "HOLD_UNQUALIFIED")
            self.assertEqual(out["methods"]["gitleaks"], "REQUIRED_CURRENT")
            self.assertEqual(out["methods"]["greenbone"], "HOLD_TARGET_AUTHORITY")
            self.assertEqual(out["methods"]["vulnetix-supplier-hold"], "HOLD_SUPPLIER_AUTHORITY")
            self.assertEqual(out["methods"]["deepsource-service-hold"], "HOLD_SERVICE_QUOTA_AUTHORITY")
            x = copy.deepcopy(d)
            del x["methods"]["trivy"]
            self.assert_hold(x, "METHOD_ROSTER")
            x = copy.deepcopy(d)
            x["methods"]["trivy"]["state"] = "SKIP"
            self.assert_hold(x, "METHOD_PROFILE")

    def test_json_duplicate_shape_depth_and_constant(self):
        for raw, reason in (
            (b'{"schema":"x","schema":"y"}', "JSON_DUPLICATE"),
            (b'{"x":NaN}', "JSON_CONSTANT"),
            (b'{"x":1.0}', "JSON_FLOAT"),
            (b'{"x":1e309}', "JSON_FLOAT"),
            (b"[", "JSON_GEOMETRY"),
            (b"[" * 13 + b"]" * 13, "JSON_GEOMETRY"),
            (b"\xff", "JSON_SHAPE"),
            (b"", "INPUT_EXTENT"),
            (b"{}", "INPUT_SHAPE"),
        ):
            out = route.route(raw)
            self.assertEqual(out["state"], "HOLD_INPUT")
            self.assertEqual(out["reason"], reason)
            self.assertFalse(out["newSkipAuthorized"])

    def test_empty_or_missing_comparison_never_skip(self):
        for repo in EXPECTED_PROFILES:
            x = fixture(repo, ())
            out = self.assert_intent(x, [token(64, "1"), token(64, "2")], True)
            self.assertIn("EMPTY_SUBJECT_DELTA", out["reasons"])
            x = fixture(repo, comparison="UNAVAILABLE")
            x["diff"] = []
            self.assert_hold(x, "UNKNOWN_DIFF_SHAPE")

    def test_census_mutation_and_wrong_event_contract(self):
        for repo in EXPECTED_PROFILES:
            x = fixture(repo)
            x["current"]["rows"][0][3] += 1
            self.assert_hold(x, "CENSUS_DIGEST")
            x = fixture(repo)
            x["before"] = None
            self.assert_hold(x, "CENSUS_RECORD")
            x = fixture(repo)
            x["before"]["head"] = x["current"]["head"]
            self.assert_hold(x, "EQUAL_HEAD")
            x = fixture(repo, event="pull_request", comparison="PR_READ_ONLY")
            x["ref"] = "refs/heads/main"
            self.assert_hold(x, "EVENT_PR")
            x = fixture(repo, event="workflow_dispatch", comparison="MANUAL")
            x["comparison"] = "PERIODIC"
            self.assert_hold(x, "EVENT_MANUAL")
            x = fixture(repo, event="schedule", comparison="PERIODIC")
            x["comparison"] = "MANUAL"
            self.assert_hold(x, "EVENT_SCHEDULE")
