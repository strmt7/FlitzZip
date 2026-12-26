"""Pure authored graph-join controls; no native tool or scanner invocation."""

import copy
import hashlib
import json
import unittest

import flitz_configured_route_adapter as adapter
import flitz_security_route as route

PROFILES = (
    ("strmt7/FlitzZip", "ZIP_LINUX_CPU", 273, 271, 17),
    ("strmt7/FlitzFS", "FS_BASELINE_LINUX_CPU", 166, 158, 21),
    ("strmt7/FlitzFS", "FS_EXTENDED_LINUX_CPU", 170, 162, 21),
    ("strmt7/FlitzFS", "FS_RECEIPTS_EXTENDED_LINUX_CPU", 172, 164, 21),
    ("strmt7/FlitzRAM", "RAM_FIXED7_LINUX_CPU", 7, 7, 7),
    ("strmt7/FlitzRAM", "RAM_EXISTING_TWO_LINUX_CPU", 2, 2, 2),
)


def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def strong(label):
    return digest(label.encode("ascii"))


def source_census(repo, rows, label):
    width = 64 if repo == "strmt7/FlitzRAM" else 40
    ordered = sorted(rows)
    return {
        "head": strong(label + "-head")[:width],
        "tree": strong(label + "-tree")[:width],
        "rosterSHA256": digest(canonical(ordered)),
        "rows": ordered,
    }


def independent_key(repo, profile, unit):
    # Independent canonical construction; no call to the production key.
    fields = {
        "schema": "flitz-configured-occurrence-key/1",
        "repository": repo,
        "profile": profile,
        "tu": unit["tu"],
        "target": unit["target"],
        "language": unit["language"],
        "object": unit["object"],
        "directory": unit["directory"],
        "flags": unit["flags"],
    }
    return digest(canonical(fields))


def source_pin(raw, current_receipt, prior_receipt, run="101"):
    return {
        "bytes": len(raw),
        "sha256": digest(raw),
        "run": run,
        "attempt": 1,
        "currentReceiptSHA256": current_receipt,
        "priorReceiptSHA256": prior_receipt,
    }


def graph_pin(doc):
    raw = canonical(doc)
    return raw, {
        "bytes": len(raw),
        "sha256": digest(raw),
        "context": copy.deepcopy(doc["context"]),
        "configured": len(doc["units"]),
        "distinctTU": len({row["tu"] for row in doc["units"]}),
        "candidateCount": len(doc["candidateTU"]),
        "shards": [
            {name: row[name] for name in ("index", "jobRole", "start", "stop", "receiptSHA256")}
            for row in doc["shards"]
        ],
    }


def graph_fixture(repo, profile, country, count, distinct, partition, census, source_receipt, policy, candidate, old):
    ctx = {
        "repository": repo,
        "objectFormat": "sha256" if repo == "strmt7/FlitzRAM" else "sha1",
        **{k: census[k] for k in ("head", "tree", "rosterSHA256")},
        "sourceReceiptSHA256": source_receipt,
        "run": "100" if old else "101",
        "attempt": 1,
        "profile": profile,
        "manifestSHA256": strong("manifest-" + country),
        "compilerSHA256": strong("compiler"),
        "stockSHA256": strong("stock"),
        "configAuthoritySHA256": strong("config"),
        "policySHA256": policy,
        "candidateSHA256": digest(canonical(candidate)),
    }
    units = []
    for ordinal in range(count):
        tu = f"src/unit{ordinal % distinct:03}.cpp"
        deps = [tu, "include/unchanged.hpp"]
        # The changed shared header disappears from the first prior
        # occurrence and enters the second current occurrence.
        if ordinal == (0 if old else 1):
            deps.append("include/changed.hpp")
        unit = {
            "ordinal": ordinal,
            "tu": tu,
            "target": "targetA" if ordinal < distinct else "targetB",
            "language": "CXX",
            "object": f"build/obj/unit{ordinal:03}.o",
            "directory": "build",
            "flags": [
                ["STANDARD", "c++20"],
                ["SWITCH", "-O2"],
                ["REPO_INCLUDE", "include"],
                ["STOCK_ROLE", "PROTECTED_CXX"],
                ["TOKEN_SHA256", strong("normalized-defined-token")],
            ],
            "dependencies": sorted(deps),
            "dependencyReceiptSHA256": strong(country + "-dep-" + str(ordinal)),
            "boundarySHA256": strong("boundary-" + str(ordinal)),
            "generatedEdges": 0,
            "protectedEdges": 2,
            "vendorEdges": 0,
            "naturalRetired": True,
            "dualEOF": True,
            "sourceRepeated": True,
            "toolRepeated": True,
        }
        unit["key"] = independent_key(repo, profile, unit)
        units.append(unit)
    shards = []
    ctx_sha = digest(canonical(ctx))
    for index, start in enumerate(range(0, count, partition)):
        stop = min(start + partition, count)
        shards.append(
            {
                "index": index,
                "jobRole": f"producer-shard-{index}",
                "start": start,
                "stop": stop,
                "receiptSHA256": strong(country + "-shard-" + str(index)),
                "keys": [row["key"] for row in units[start:stop]],
                "contextSHA256": ctx_sha,
                "naturalRetired": True,
                "dualEOF": True,
                "sourceRepeated": True,
                "toolRepeated": True,
            }
        )
    return {
        "schema": "flitz-configured-graph-receipt/1",
        "context": ctx,
        "candidateTU": candidate,
        "units": units,
        "shards": shards,
    }


def fixture(spec=None):
    repo, profile, count, distinct, partition = spec or ("strmt7/FlitzZip", "ZIP_LINUX_CPU", 5, 3, 17)
    width = 64 if repo == "strmt7/FlitzRAM" else 40
    candidate = sorted([f"src/unit{i:03}.cpp" for i in range(distinct)] + ["src/outside.cpp"])
    paths = sorted(candidate + ["include/changed.hpp", "include/unchanged.hpp", "research/unused.hlsl"])
    old_rows = [[path, "100644", strong(path)[:width], 11] for path in paths]
    new_rows = copy.deepcopy(old_rows)
    before = next(row for row in old_rows if row[0] == "include/changed.hpp")
    after = next(row for row in new_rows if row[0] == "include/changed.hpp")
    after[2] = strong("changed-content")[:width]
    after[3] = 12
    old = source_census(repo, old_rows, "old")
    now = source_census(repo, new_rows, "current")
    policy = strong("policy")
    current_receipt, prior_receipt = strong("current-source-producer"), strong("prior-source-producer")
    methods = {
        key: {
            "state": "ENROLLED" if key in ("source-census", "clang-configured") else "HOLD_UNQUALIFIED",
            "profileSHA256": strong("method-" + key),
        }
        for key in route.METHODS
    }
    source = {
        "schema": route.SCHEMA,
        "repository": repo,
        "objectFormat": "sha256" if width == 64 else "sha1",
        "event": "push",
        "ref": "refs/heads/main",
        "comparison": "COMPLETE_ANCESTOR",
        "policySHA256": policy,
        "current": now,
        "before": old,
        "diff": [{"status": "M", "old": before, "new": after}],
        "configuration": None,
        "methods": methods,
    }
    current = graph_fixture(
        repo, profile, "current", count, distinct, partition, now, current_receipt, policy, candidate, False
    )
    prior = graph_fixture(repo, profile, "old", count, distinct, partition, old, prior_receipt, policy, candidate, True)
    return source, current, prior, source_pin(canonical(source), current_receipt, prior_receipt)


def repin(shadow, *, refresh_keys=False, refresh_context=False):
    # Used only in directed authored controls to establish coherent mutated
    # bytes; the actual production pin must come from an independent outer.
    if refresh_keys:
        for unit in shadow["units"]:
            unit["key"] = independent_key(shadow["context"]["repository"], shadow["context"]["profile"], unit)
        for row in shadow["shards"]:
            row["keys"] = [unit["key"] for unit in shadow["units"][row["start"] : row["stop"]]]
    if refresh_context:
        for row in shadow["shards"]:
            row["contextSHA256"] = digest(canonical(shadow["context"]))
    return graph_pin(shadow)


class ConfiguredAdapterTests(unittest.TestCase):
    def intent(self, model=None, *, source=None, source_expected=None, current=None, prior=None):
        src, now, old, pin = model or fixture()
        return adapter.adapt(
            canonical(src) if source is None else source,
            pin if source_expected is None else source_expected,
            *graph_pin(now) if current is None else current,
            *graph_pin(old) if prior is None else prior,
        )

    def assert_shadow(self, result):
        self.assertEqual(result["state"], "CONFIGURED_SHADOW_INTENT")
        self.assertEqual(result["actualCoverage"], "UNASSESSED")
        self.assertEqual(result["graphAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        for key in ("invocationAuthorized", "uploadAuthorized", "newSkipAuthorized", "scannerExecution"):
            self.assertIs(result[key], False)
        self.assertIs(result["existingMethodRetained"], True)

    def assert_hold(self, result, reason=None):
        self.assertEqual(result["state"], "HOLD_INPUT")
        self.assertTrue(result["broadConfiguredRequired"])
        self.assertEqual(result["actualCoverage"], "UNASSESSED")
        self.assertIs(result["invocationAuthorized"], False)
        self.assertIs(result["newSkipAuthorized"], False)
        self.assertIs(result["uploadAuthorized"], False)
        if reason is not None:
            self.assertEqual(result["reason"], reason)

    def test_exact_profiles_occurrence_distinct_and_outside_separate(self):
        for spec in PROFILES:
            with self.subTest(profile=spec[1]):
                repo, _, count, distinct, partition = spec
                value = self.intent(fixture(spec))
                self.assert_shadow(value)
                self.assertEqual(value["repository"], repo)
                self.assertEqual(value["configuredOccurrences"], count)
                self.assertEqual(value["distinctTU"], distinct)
                self.assertEqual(value["profileCandidateTU"], distinct + 1)
                self.assertEqual(value["profileUnconfiguredTU"], 1)
                self.assertEqual(value["projectedNativeUnconfiguredTU"], 2)
                self.assertEqual(value["shards"], (count + partition - 1) // partition)
                self.assertEqual(value["baselineSelected"], 1)
                self.assertEqual(value["priorCurrentReverseUnion"], 2)
                self.assertEqual([x["ordinal"] for x in value["selectedOccurrences"]], [0, 1])
                self.assertIs(value["broadConfiguredRequired"], False)

    def test_stable_key_and_separation_of_occurrence_roles(self):
        src, current, prior, _ = fixture()
        one, old = current["units"][0], prior["units"][0]
        self.assertEqual(one["key"], old["key"])
        self.assertEqual(one["key"], adapter.occurrence_key(src["repository"], current["context"]["profile"], one))
        self.assertNotEqual(current["units"][0]["key"], current["units"][3]["key"])
        self.assertEqual(current["units"][0]["tu"], current["units"][3]["tu"])
        for field, value in (
            ("target", "different"),
            ("object", "build/other.o"),
            ("directory", "build/sub"),
            ("flags", [["STANDARD", "c++23"]]),
            ("tu", "src/other.cpp"),
        ):
            changed = copy.deepcopy(one)
            changed[field] = value
            self.assertNotEqual(
                one["key"], adapter.occurrence_key(src["repository"], current["context"]["profile"], changed)
            )
        changed = copy.deepcopy(one)
        changed["flags"].reverse()
        self.assertNotEqual(
            one["key"], adapter.occurrence_key(src["repository"], current["context"]["profile"], changed)
        )
        with self.assertRaises(adapter.Hold):
            adapter.occurrence_key(src["repository"], current["context"]["profile"], {**one, "language": "C"})

    def test_prior_absent_or_drift_never_prunes(self):
        model = fixture()
        value = self.intent(model, prior=(None, None))
        self.assert_shadow(value)
        self.assertIn("PRIOR_GRAPH_UNASSESSED", value["reasons"])
        self.assertEqual(len(value["selectedOccurrences"]), 5)
        for key in ("compilerSHA256", "stockSHA256", "configAuthoritySHA256", "policySHA256"):
            old = copy.deepcopy(model[2])
            old["context"][key] = strong("different-" + key)
            value = self.intent(model, prior=repin(old, refresh_context=True))
            self.assert_shadow(value)
            self.assertIn("PRIOR_GRAPH_PROFILE_OR_OCCURRENCE_DRIFT", value["reasons"])
            self.assertEqual(len(value["selectedOccurrences"]), 5)
        old = copy.deepcopy(model[2])
        old["units"][0]["target"] = "changedTarget"
        value = self.intent(model, prior=repin(old, refresh_keys=True))
        self.assert_shadow(value)
        self.assertEqual(len(value["selectedOccurrences"]), 5)

    def test_prior_boundary_drift_is_full(self):
        model = fixture()
        old = copy.deepcopy(model[2])
        old["units"][0]["boundarySHA256"] = strong("changed-generated-boundary")
        value = self.intent(model, prior=graph_pin(old))
        self.assert_shadow(value)
        self.assertIn("PRIOR_GRAPH_BOUNDARY_DRIFT", value["reasons"])
        self.assertEqual(len(value["selectedOccurrences"]), 5)

    def test_current_edge_disappears_completely_is_broad(self):
        model = fixture()
        current = copy.deepcopy(model[1])
        current["units"][1]["dependencies"].remove("include/changed.hpp")
        value = self.intent(model, current=graph_pin(current))
        self.assert_shadow(value)
        self.assertIn("CHANGE_OUTSIDE_CONFIGURED_DEPENDENCIES", value["reasons"])
        self.assertEqual(value["priorCurrentReverseUnion"], 1)
        self.assertEqual(len(value["selectedOccurrences"]), 5)

    def test_periodic_and_unknown_graph_never_narrow_or_authorize(self):
        src, now, old, pin = fixture()
        src.update(event="schedule", comparison="PERIODIC", before=None, diff=None)
        raw = canonical(src)
        expected = source_pin(raw, pin["currentReceiptSHA256"], None)
        value = self.intent((src, now, old, expected), prior=(None, None))
        self.assert_shadow(value)
        self.assertTrue(value["broadConfiguredRequired"])
        self.assertEqual(len(value["selectedOccurrences"]), 5)
        self.assert_hold(self.intent((src, now, old, expected)), "PRIOR_GRAPH_UNEXPECTED")
        self.assert_hold(
            self.intent((src, now, old, expected), current=(None, None), prior=(None, None)), "CURRENT_GRAPH_UNASSESSED"
        )

    def test_structural_and_non_native_changes_retain_all(self):
        src, now, old, pin = fixture()
        for kind in ("structural", "policy"):
            subject = copy.deepcopy(src)
            current = copy.deepcopy(now)
            width = 40
            path = "tools/new-policy.py" if kind == "policy" else "include/new.hpp"
            row = [path, "100644", strong(path)[:width], 8]
            subject["current"]["rows"].append(row)
            subject["current"]["rows"].sort()
            subject["current"]["rosterSHA256"] = digest(canonical(subject["current"]["rows"]))
            subject["diff"].append({"status": "A", "old": None, "new": row})
            current["context"]["rosterSHA256"] = subject["current"]["rosterSHA256"]
            value = self.intent(
                (
                    subject,
                    current,
                    old,
                    source_pin(canonical(subject), pin["currentReceiptSHA256"], pin["priorReceiptSHA256"]),
                ),
                current=repin(current, refresh_context=True),
            )
            self.assert_shadow(value)
            self.assertIn("STRUCTURAL_CHANGE", value["reasons"])
            self.assertEqual(len(value["selectedOccurrences"]), 5)

    def test_source_and_graph_exact_pin_refusals(self):
        src, now, old, pin = fixture()
        raw, expected = graph_pin(now)
        self.assert_hold(self.intent(source=canonical(src) + b" "))
        for change in (
            {"bytes": True},
            {"sha256": strong("foreign")},
            {"configured": True},
            {"distinctTU": expected["distinctTU"] + 1},
            {"candidateCount": 0},
        ):
            self.assert_hold(self.intent(current=(raw, {**expected, **change})))
        for key, value in (
            ("attempt", True),
            ("run", "001"),
            ("priorReceiptSHA256", None),
            ("currentReceiptSHA256", strong("foreign")),
        ):
            self.assert_hold(self.intent(source_expected={**pin, key: value}))
        self.assert_hold(self.intent(current=(raw + b"\n", expected)))
        self.assert_hold(self.intent(prior=(None, graph_pin(old)[1])), "PRIOR_GRAPH_PARTIAL")

    def test_context_native_tree_scope_and_producer_pin_refusals(self):
        model = fixture()
        current = model[1]
        for field, value in (
            ("repository", "strmt7/FlitzFS"),
            ("objectFormat", "sha256"),
            ("head", "a" * 40),
            ("tree", "b" * 40),
            ("rosterSHA256", strong("wrong")),
            ("sourceReceiptSHA256", strong("wrong")),
            ("attempt", True),
            ("run", "102"),
            ("policySHA256", strong("wrong")),
            ("profile", "RAM_FIXED7_LINUX_CPU"),
        ):
            with self.subTest(field=field):
                bad = copy.deepcopy(current)
                bad["context"][field] = value
                self.assert_hold(self.intent(model, current=repin(bad, refresh_context=True)))
        for field in ("manifestSHA256", "compilerSHA256", "configAuthoritySHA256"):
            bad = copy.deepcopy(current)
            bad["context"][field] = strong("wrong")
            raw, candidate = repin(bad, refresh_context=True)
            candidate["context"] = copy.deepcopy(current["context"])
            self.assert_hold(self.intent(model, current=(raw, candidate)), "GRAPH_CONTEXT_PIN")

    def test_unit_bijection_boundaries_and_path_refusals(self):
        model = fixture()
        for mutation in (
            {"ordinal": True},
            {"ordinal": 2},
            {"key": strong("wrong")},
            {"tu": "src/outside.cpp"},
            {"tu": "research/unused.hlsl"},
            {"tu": "../external.cpp"},
            {"target": "a;cmd"},
            {"object": "/abs/x.o"},
            {"directory": "C:\\foreign"},
            {"language": "HLSL"},
            {"dependencies": ["src/unit000.cpp", "src/unit000.cpp"]},
            {"dependencies": ["include/unchanged.hpp"]},
            {"dependencies": ["foreign.hpp", "src/unit000.cpp"]},
            {"dependencies": ["src/unit000.cpp", "../include/changed.hpp"]},
            {"generatedEdges": True},
            {"protectedEdges": -1},
            {"vendorEdges": 1},
            {"boundarySHA256": "bad"},
            {"naturalRetired": False},
            {"dualEOF": False},
            {"sourceRepeated": False},
            {"toolRepeated": False},
        ):
            bad = copy.deepcopy(model[1])
            bad["units"][0].update(mutation)
            with self.subTest(mutation=mutation):
                self.assert_hold(self.intent(model, current=graph_pin(bad)))
        for field, value in (("object", "BUILD/OBJ/UNIT001.O"), ("object", "build/obj/unit001.o/sub.o")):
            bad = copy.deepcopy(model[1])
            bad["units"][0][field] = value
            self.assert_hold(self.intent(model, current=repin(bad, refresh_keys=True)))
        bad = copy.deepcopy(model[1])
        bad["units"][0] = copy.deepcopy(bad["units"][1])
        bad["units"][0]["ordinal"] = 0
        self.assert_hold(self.intent(model, current=repin(bad, refresh_keys=True)))

    def test_flags_are_ordered_and_never_argv(self):
        model = fixture()
        for value in (
            [],
            [["ARGV", "python"]],
            [["SWITCH", "-f;cmd"]],
            [["REPO_INCLUDE", "../outside"]],
            [["STOCK_ROLE", "/usr/bin/cc"]],
            [["STANDARD", "c++999"]],
            [["TOKEN_SHA256", "abc"]],
            [["DEFINE", "X=$(cmd)"]],
            [["SWITCH", "-O2"]] * 257,
            [["DEFINE", "A=" + "a" * 129]],
        ):
            bad = copy.deepcopy(model[1])
            bad["units"][0]["flags"] = value
            self.assert_hold(self.intent(model, current=repin(bad, refresh_keys=True)))

    def test_exact_partitions_and_shards_never_merge_partial_or_alias(self):
        model = fixture(PROFILES[0])
        graph = model[1]
        self.assertEqual(len(graph["shards"]), 17)
        self.assertEqual([row["stop"] - row["start"] for row in graph["shards"]], [17] * 16 + [1])
        for mutation in (
            {"index": True},
            {"index": 1},
            {"start": 1},
            {"stop": 16},
            {"jobRole": "producer-shard-1"},
            {"receiptSHA256": "bad"},
            {"contextSHA256": strong("foreign")},
            {"keys": []},
            {"keys": graph["shards"][1]["keys"]},
            {"naturalRetired": False},
            {"dualEOF": False},
            {"sourceRepeated": False},
            {"toolRepeated": False},
        ):
            bad = copy.deepcopy(graph)
            bad["shards"][0].update(mutation)
            self.assert_hold(self.intent(model, current=graph_pin(bad)))
        for rows in (graph["shards"][:-1], list(reversed(graph["shards"])), graph["shards"] + [graph["shards"][0]]):
            bad = copy.deepcopy(graph)
            bad["shards"] = rows
            self.assert_hold(self.intent(model, current=graph_pin(bad)))

    def test_candidate_roster_cannot_omit_actual_unit_or_add_shader(self):
        model = fixture()
        for candidate in (
            [],
            ["src/unit001.cpp", "src/unit002.cpp", "src/outside.cpp"],
            ["research/unused.hlsl", *model[1]["candidateTU"]],
            list(reversed(model[1]["candidateTU"])),
            model[1]["candidateTU"] + [model[1]["candidateTU"][0]],
        ):
            bad = copy.deepcopy(model[1])
            bad["candidateTU"] = candidate
            bad["context"]["candidateSHA256"] = digest(canonical(candidate))
            self.assert_hold(self.intent(model, current=repin(bad, refresh_context=True)))

    def test_unknown_special_or_outside_role_never_reduces(self):
        model = fixture()
        src, now, old, pin = copy.deepcopy(model)
        before = next(row for row in src["before"]["rows"] if row[0] == "include/changed.hpp")
        after = copy.deepcopy(before)
        after[0] = "unknown.xyz"
        src["current"]["rows"] = sorted([row for row in src["before"]["rows"] if row[0] != before[0]] + [after])
        src["current"]["rosterSHA256"] = digest(canonical(src["current"]["rows"]))
        src["diff"] = [{"status": "R", "old": before, "new": after}]
        now["context"]["rosterSHA256"] = src["current"]["rosterSHA256"]
        for unit in now["units"]:
            unit["dependencies"] = [d for d in unit["dependencies"] if d != before[0]]
        expected = source_pin(canonical(src), pin["currentReceiptSHA256"], pin["priorReceiptSHA256"])
        result = self.intent((src, now, old, expected), current=repin(now, refresh_context=True))
        self.assert_shadow(result)
        self.assertTrue(result["broadConfiguredRequired"])
        self.assertEqual(len(result["selectedOccurrences"]), 5)

    def test_existing_method_hold_not_replaced_by_graph(self):
        src, now, old, pin = fixture()
        src["methods"]["clang-configured"]["state"] = "HOLD_UNQUALIFIED"
        expected = source_pin(canonical(src), pin["currentReceiptSHA256"], pin["priorReceiptSHA256"])
        result = self.intent((src, now, old, expected))
        self.assert_shadow(result)
        self.assertEqual(result["methods"]["clang-configured"], "HOLD_UNQUALIFIED")
        self.assertEqual(result["methods"]["greenbone"], "HOLD_TARGET_AUTHORITY")
        self.assertEqual(result["methods"]["vulnetix-supplier-hold"], "HOLD_SUPPLIER_AUTHORITY")
        self.assertEqual(result["methods"]["deepsource-service-hold"], "HOLD_SERVICE_QUOTA_AUTHORITY")

    def test_input_budget_and_unknown_types_fail_closed(self):
        self.assert_hold(self.intent(source=b"{" * (route.MAX_BODY + 1)))
        self.assert_hold(self.intent(source=b""))
        self.assert_hold(self.intent(current=(None, {})))
        model = fixture()
        raw = canonical(model[1])
        for value in (raw[:-1], raw + b"\n", raw.replace(b'"schema":', b'"schema":"x","schema":', 1)):
            pin = graph_pin(model[1])[1]
            pin.update(bytes=len(value), sha256=digest(value))
            self.assert_hold(self.intent(model, current=(value, pin)))


if __name__ == "__main__":
    unittest.main()
