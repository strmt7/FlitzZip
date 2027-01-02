"""Invented typed controls for ZIP same-event whole-module authority.

No project import, stock execution, profile, wheel, or provider contact.
"""

import copy
import unittest

import flitz_python_hosted_normalized_union as normal
import flitz_zip_hosted_measured_authority as adapter

ENTRY = "tools/ci/test_flitz_coverage_validate.py"
DEP = "tools/ci/flitz_coverage_validate.py"
OTHER = "tools/test_other.py"
HELPER = "tools/test_shared_helper.py"
RID = "ci-coverage-validate-whole15"
EVENT = {
    "repo": "FlitzZip",
    "repository_id": "1269047288",
    "head": "1" * 40,
    "tree": "2" * 40,
    "run_id": "3",
    "run_attempt": "1",
}
WORKFLOW = b"# invented\n" * 31 + ("          python -B " + ENTRY + "\n").encode()
TESTS = [f"Example.test_{i:02d}" for i in range(15)]


def inventory():
    rows = []
    for p, c, r in (
        (ENTRY, "test", "ENTRY"),
        (DEP, "maintained", "MAINTAINED"),
        (OTHER, "test", "ENTRY"),
        (HELPER, "test", "HELPER"),
    ):
        raw = ("x=" + repr(p) + "\n").encode()
        rows.append({"path": p, "class": c, "role": r, "pin4": normal.pin4(raw), "physical_lines": 1})
    return sorted(rows, key=lambda x: x["path"])


def slot(rid, p, hs, kind):
    direct = rid == RID
    return {
        "slot_id": rid,
        "entry_path": p,
        "helper_paths": hs,
        "kind": kind,
        "source_route_id": rid,
        "expected_registered": 15 if direct else None,
        "expected_skipped": 0 if direct else None,
        "tests": TESTS[:] if direct else [],
        "source_dependencies": [DEP] if direct else [],
        "ordinary_job": "plan" if direct else None,
        "ordinary_line": 32 if direct else None,
        "ordinary_command": "python -B " + ENTRY if direct else None,
        "fixture_mode": "INVENTED_PRIVATE_TMP_ONLY_ORIGINAL_WHOLE_SCRIPT" if direct else "NOT_ADMITTED",
    }


def review():
    rows = inventory()
    return {
        "schema": adapter.REVIEW,
        "repo": adapter.REPO,
        "historicalSourceHead": "f" * 40,
        "workflow": ".github/workflows/flitz-coverage.yml",
        "workflow_pin4": normal.pin4(WORKFLOW),
        "fixedDirectRoles": {r["path"]: r["pin4"] for r in rows if r["path"] in (ENTRY, DEP)},
        "role_partition": [{k: r[k] for k in ("path", "class", "role")} for r in rows],
        "slots": sorted(
            [
                slot(RID, ENTRY, [], "UNITTEST_SCRIPT"),
                slot("other", OTHER, [], "AST_CONTRACT"),
                slot("helper", None, [HELPER], "EXTERNAL_CONSUMER"),
            ],
            key=lambda s: s["slot_id"],
        ),
        "intent": adapter.REVIEW_INTENT,
    }


def authority():
    return {
        "schema": adapter.STATIC_AUTH,
        "repo": "FlitzZip",
        "head": EVENT["head"],
        "tree": EVENT["tree"],
        "scope": "CURRENT_TRACKED_PYTHON",
        "authority_kind": "EXACT_REVIEWED_CURRENT_ROLE_MANIFEST",
        "native_pin4": normal.pin4(b"invented native\n"),
        "tool": adapter.expected_tool(normal),
        "roles": [{k: r[k] for k in ("path", "class", "pin4", "physical_lines")} for r in inventory()],
        "metadata_only": [],
    }


def template(r=None, a=None, event=None, workflow=WORKFLOW, approved=None):
    raw = normal.wire(review() if r is None else r)
    return adapter.template_from_review(
        normal,
        raw,
        normal.pin4(raw) if approved is None else approved,
        workflow,
        EVENT if event is None else event,
        authority() if a is None else a,
        normal.pin4(b"invented manifest\n"),
    )


def static_inputs(t, auth):
    auth_raw = normal.wire(auth)
    baseline = {
        "schema": adapter.STATIC_REPORT,
        "head": t["head"],
        "tree": t["tree"],
        "authority_sha256": normal.digest(auth_raw),
        "native_pin4": t["native_pin4"],
        "tool": adapter.expected_tool(normal),
        "totals": {"invented": True},
    }
    baseline_raw = normal.wire(baseline)
    lcov = b"invented lcov only\n"
    qualification = {
        "bundle_sha256": "a" * 64,
        "gh_sha256": adapter.STOCK["/usr/bin/gh"]["sha256"],
        "provenance_sha256": "b" * 64,
        "publisher_commit": adapter.PUBLISHER,
        "verified_attestation": True,
        "wheel_sha256": normal.WHEEL_PIN4[1],
    }
    receipt = {
        "schema": adapter.STATIC_RECEIPT,
        "identity": EVENT,
        "image": adapter.IMAGE,
        "tool": adapter.expected_tool(normal),
        "qualification": qualification,
        "producer_stock": adapter.STOCK,
        "manifest_pin4": t["manifest_pin4"],
        "native_pin4": t["native_pin4"],
        "authority_pin4": normal.pin4(auth_raw),
        "baseline_pin4": normal.pin4(baseline_raw),
        "lcov_pin4": normal.pin4(lcov),
        "neutral_pin4": normal.pin4(b"invented static neutral"),
        "neutral_controls": 22,
        "environment_controls": 6,
        "bounds_controls": 10,
        "totals": baseline["totals"],
        "complete_maintained_test_mapping": True,
        "scope": "STATIC_NO_TARGET_EXECUTION",
        "source_execution": False,
        "test_execution": False,
        "accepted_profiles": 0,
        "provider": False,
        "whole_project_coverage": False,
    }
    return receipt, auth_raw, baseline_raw, lcov


def runtime_inputs(t, receipt):
    actor_pin = normal.pin4(b"invented actor\n")
    neutral = adapter.neutral_expected(normal, EVENT, actor_pin)
    neutral_raw = normal.wire(neutral)
    runtime = {
        "schema": adapter.RUNTIME,
        "event": EVENT,
        "image": adapter.IMAGE,
        "python": adapter.PYTHON,
        "stock": adapter.STOCK,
        "wheel_pin4": normal.WHEEL_PIN4,
        "supplier_qualification": receipt["qualification"],
        "static_receipt_pin4": normal.pin4(normal.wire(receipt)),
        "neutral_observation_pin4": normal.pin4(neutral_raw),
        "neutral_actor_pin4": actor_pin,
        "neutral_fixture_pin4": t["neutral_fixture_pin4"],
        "neutral_natural_rc": 0,
        "neutral_group_closed": True,
        "source_closed": True,
        "profile": False,
        "provider": False,
    }
    return runtime, neutral_raw, actor_pin


class AuthorityControls(unittest.TestCase):
    def test_exact_complete_partition_and_group_absence(self):
        t, tr = template()
        self.assertEqual(adapter.verify_template(normal, tr, normal.pin4(tr), WORKFLOW), t)
        self.assertEqual({x["entry_path"] for x in t["slots"]}, {ENTRY, OTHER, None})
        self.assertEqual([x["helper_paths"] for x in t["slots"] if x["entry_path"] is None], [[HELPER]])
        self.assertEqual(t["head"], EVENT["head"])
        self.assertNotEqual(t["head"], review()["historicalSourceHead"])

    def test_omitted_entry_and_helper_and_duplicate_rejected(self):
        for sid in ("other", "helper"):
            with self.subTest(sid=sid):
                r = review()
                r["slots"] = [x for x in r["slots"] if x["slot_id"] != sid]
                with self.assertRaises((ValueError, TypeError, KeyError)):
                    template(r)
        r = review()
        r["slots"].append(copy.deepcopy(r["slots"][-1]))
        with self.assertRaises((ValueError, TypeError, KeyError)):
            template(r)

    def test_wrong_role_partition_rejected(self):
        r = review()
        row = next(x for x in r["role_partition"] if x["path"] == HELPER)
        row["role"] = "ENTRY"
        with self.assertRaises(ValueError):
            template(r)
        a = authority()
        a["roles"].pop()
        with self.assertRaises(ValueError):
            template(a=a)

    def test_stale_direct_source_and_foreign_dependency_rejected(self):
        a = authority()
        next(x for x in a["roles"] if x["path"] == DEP)["pin4"] = normal.pin4(b"changed")
        with self.assertRaises(ValueError):
            template(a=a)
        r = review()
        s = next(x for x in r["slots"] if x["slot_id"] == RID)
        s["source_dependencies"] = [OTHER]
        r["fixedDirectRoles"] = {k: v for k, v in r["fixedDirectRoles"].items() if k != DEP}
        r["fixedDirectRoles"][OTHER] = next(x["pin4"] for x in inventory() if x["path"] == OTHER)
        with self.assertRaises(ValueError):
            template(r)

    def test_same_event_wrong_repo_and_attempt_refused(self):
        for k, v in (
            ("repo", "FlitzRAM"),
            ("repository_id", "1519938174"),
            ("run_attempt", "2"),
            ("head", "3" * 40),
            ("tree", "4" * 40),
        ):
            with self.subTest(k=k), self.assertRaises(ValueError):
                template(event=dict(EVENT, **{k: v}))

    def test_workflow_and_approved_review_binding(self):
        with self.assertRaises(ValueError):
            template(workflow=WORKFLOW + b"# changed\n")
        r = review()
        r["historicalSourceHead"] = "e" * 40
        with self.assertRaises(ValueError):
            template(r, approved=normal.pin4(normal.wire(review())))
        r = review()
        r["workflow_pin4"] = normal.pin4(WORKFLOW.replace(b"python -B", b"python -I"))
        with self.assertRaises(ValueError):
            template(r, workflow=WORKFLOW.replace(b"python -B", b"python -I"))

    def test_no_unavailable_route_gets_expected_tests(self):
        r = review()
        s = next(x for x in r["slots"] if x["slot_id"] == "other")
        s.update(expected_registered=1, expected_skipped=0, tests=["Another.test_x"])
        with self.assertRaises(ValueError):
            template(r)
        r = review()
        s = next(x for x in r["slots"] if x["slot_id"] == "helper")
        s["kind"] = "UNITTEST_SCRIPT"
        with self.assertRaises(ValueError):
            template(r)

    def test_synthetic_same_event_admission_and_no_execution_claim(self):
        t, tr = template()
        receipt, ar, br, lc = static_inputs(t, authority())
        runtime, nr, actor_pin = runtime_inputs(t, receipt)
        rr = normal.wire(receipt)
        rt = normal.wire(runtime)
        a = adapter.admit(
            normal,
            tr,
            normal.pin4(tr),
            WORKFLOW,
            EVENT,
            rr,
            ar,
            br,
            lc,
            normal.pin4(rr),
            rt,
            normal.pin4(rt),
            nr,
            actor_pin,
        )
        rows = normal.validate_plan(a["plan"], a["reviewed"])
        self.assertEqual({sid for sid, row in rows.items() if row["kind"] in normal.SUPPORT}, {RID})
        self.assertEqual(rows[RID]["expected_registered"], 15)
        self.assertEqual(rows["helper"]["entry_path"], None)
        self.assertEqual(rows["helper"]["helper_paths"], [HELPER])
        self.assertIsNone(rows["helper"]["expected_registered"])
        self.assertEqual(a["plan"]["identity"]["python"], "cpython-3.14.4")
        self.assertEqual(a["static_baseline_pin4"], normal.pin4(br))

    def test_static_role_and_event_and_wheel_refused(self):
        t, _ = template()
        receipt, ar, br, lc = static_inputs(t, authority())
        for k, v in (
            ("image", "20261214.36.1"),
            ("source_execution", True),
            ("accepted_profiles", 1),
            ("neutral_controls", True),
        ):
            with self.subTest(k=k):
                r = dict(receipt, **{k: v})
                raw = normal.wire(r)
                with self.assertRaises(ValueError):
                    adapter.verify_static(normal, t, EVENT, raw, ar, br, lc, normal.pin4(raw))
        r = copy.deepcopy(receipt)
        r["identity"]["run_id"] = "99"
        raw = normal.wire(r)
        with self.assertRaises(ValueError):
            adapter.verify_static(normal, t, EVENT, raw, ar, br, lc, normal.pin4(raw))

    def test_neutral_actual_custody_is_required(self):
        t, _ = template()
        receipt, ar, br, lc = static_inputs(t, authority())
        rt, nr, ap = runtime_inputs(t, receipt)
        rr = normal.wire(receipt)
        for k, v in (
            ("neutral_natural_rc", False),
            ("neutral_group_closed", False),
            ("source_closed", False),
            ("provider", True),
        ):
            with self.subTest(k=k):
                bad = dict(rt, **{k: v})
                raw = normal.wire(bad)
                with self.assertRaises(ValueError):
                    adapter.verify_runtime(normal, t, EVENT, rr, receipt, raw, normal.pin4(raw), nr, ap)
        bad = normal.parse(nr, normal.MAX_RECORD_BYTES)
        bad["sample_hits"] = [1]
        wrong = normal.wire(bad)
        bad_rt = dict(rt, neutral_observation_pin4=normal.pin4(wrong))
        raw = normal.wire(bad_rt)
        with self.assertRaises(ValueError):
            adapter.verify_runtime(normal, t, EVENT, rr, receipt, raw, normal.pin4(raw), wrong, ap)


class SummaryFirstControls(unittest.TestCase):
    def fixture(self, both=False):
        r = review()
        a = authority()
        summary = "tools/ci/test_flitz_coverage_summary.py"
        deps = ["tools/ci/flitz_coverage_produce.py", "tools/ci/flitz_coverage_summary.py", DEP]
        summary_id = "zip-2d82449c5f3318d7fae4"
        names = [f"Summary.test_{i:02d}" for i in range(9)]
        for p, c, k in [
            (summary, "test", "ENTRY"),
            (deps[0], "maintained", "MAINTAINED"),
            (deps[1], "maintained", "MAINTAINED"),
        ]:
            p4 = normal.pin4(("x=" + repr(p) + "\n").encode())
            r["role_partition"].append({"path": p, "class": c, "role": k})
            a["roles"].append({"path": p, "class": c, "pin4": p4, "physical_lines": 1})
        r["role_partition"].sort(key=lambda x: x["path"])
        a["roles"].sort(key=lambda x: x["path"])
        lookup = {x["path"]: x["pin4"] for x in a["roles"]}
        r["slots"].append(
            {
                "slot_id": summary_id,
                "entry_path": summary,
                "helper_paths": [],
                "kind": "UNITTEST_SCRIPT",
                "source_route_id": summary_id,
                "expected_registered": 9,
                "expected_skipped": 0,
                "tests": names,
                "source_dependencies": deps,
                "ordinary_job": "summarize",
                "ordinary_line": 421,
                "ordinary_command": "python -B " + summary,
                "fixture_mode": "INVENTED_PRIVATE_TMP_ONLY_ORIGINAL_WHOLE_SCRIPT",
            }
        )
        if not both:
            r["slots"] = [slot(RID, ENTRY, [], "AST_CONTRACT") if x["slot_id"] == RID else x for x in r["slots"]]
            v = next(x for x in r["slots"] if x["slot_id"] == RID)
            v.update(
                kind="AST_CONTRACT",
                expected_registered=None,
                expected_skipped=None,
                tests=[],
                source_dependencies=[],
                ordinary_job=None,
                ordinary_line=None,
                ordinary_command=None,
                fixture_mode="NOT_ADMITTED",
            )
            selected = [summary, *deps]
        else:
            selected = [ENTRY, summary, *deps]
        r["fixedDirectRoles"] = {p: lookup[p] for p in selected}
        r["slots"].sort(key=lambda x: x["slot_id"])
        workflow = WORKFLOW + b"# invented\n" * (420 - 32) + ("        run: python -B " + summary + "\n").encode()
        r["workflow_pin4"] = normal.pin4(workflow)
        return r, a, workflow, summary_id

    def test_summary_first_single_route_keeps_other_entries_untraced(self):
        r, a, w, sid = self.fixture()
        t, tr = template(r, a, workflow=w)
        self.assertEqual(adapter.verify_template(normal, tr, normal.pin4(tr), w), t)
        runtime_raw = normal.wire({"invented": True})
        p, reviewed, contracts, fixtures, sources = adapter._construct(normal, t, EVENT, a, runtime_raw)
        rows = normal.validate_plan(p, reviewed)
        self.assertEqual({k for k, v in rows.items() if v["kind"] in normal.SUPPORT}, {sid})
        self.assertEqual(rows[sid]["expected_registered"], 9)
        self.assertIsNone(rows[RID]["expected_registered"])
        self.assertEqual(rows["helper"]["helper_paths"], [HELPER])

    def test_two_active_owners_refused_even_with_new_pin(self):
        r, a, w, _ = self.fixture(both=True)
        with self.assertRaises(ValueError):
            template(r, a, workflow=w)

    def test_summary_wrong_ordinary_job_line_and_missing_dependency_refused(self):
        for k, v in (("ordinary_job", "summary"), ("ordinary_line", 420), ("source_dependencies", [DEP])):
            with self.subTest(k=k):
                r, a, w, sid = self.fixture()
                s = next(x for x in r["slots"] if x["slot_id"] == sid)
                s[k] = v
                if k == "source_dependencies":
                    r["fixedDirectRoles"] = {
                        p: pin for p, pin in r["fixedDirectRoles"].items() if p in (s["entry_path"], DEP)
                    }
                with self.assertRaises(ValueError):
                    template(r, a, workflow=w)


class SharedPlanControls(unittest.TestCase):
    def fixture(self):
        r, a, w, sid = SummaryFirstControls().fixture()
        cid = "zip-13dd57dd5b84c81f2663"
        entry = "tools/test_cli_outcome_contract.py"
        dep = "tools/cli_outcome_contract.py"
        for path, source_class, role in ((entry, "test", "ENTRY"), (dep, "maintained", "MAINTAINED")):
            p4 = normal.pin4(("x=" + repr(path) + "\n").encode())
            r["role_partition"].append({"path": path, "class": source_class, "role": role})
            a["roles"].append({"path": path, "class": source_class, "pin4": p4, "physical_lines": 1})
            r["fixedDirectRoles"][path] = p4
        r["role_partition"].sort(key=lambda row: row["path"])
        a["roles"].sort(key=lambda row: row["path"])
        r["slots"].append(
            {
                "slot_id": cid,
                "entry_path": entry,
                "helper_paths": [],
                "kind": "UNITTEST_SCRIPT",
                "source_route_id": cid,
                "expected_registered": 12,
                "expected_skipped": 0,
                "tests": [f"Cli.test_{i:02d}" for i in range(12)],
                "source_dependencies": [dep],
                "ordinary_job": "summarize",
                "ordinary_line": 423,
                "ordinary_command": "python -B " + entry,
                "fixture_mode": "INVENTED_PRIVATE_TMP_ONLY_ORIGINAL_WHOLE_SCRIPT",
            }
        )
        r["slots"].sort(key=lambda row: row["slot_id"])
        w += b"# invented\n" + ("        run: python -B " + entry + "\n").encode()
        r["workflow_pin4"] = normal.pin4(w)
        return r, a, w, sid, cid

    def test_exact_two_route_plan_binds_all_twenty_one_cases(self):
        r, a, w, sid, cid = self.fixture()
        t, tr = template(r, a, workflow=w)
        self.assertEqual(adapter.verify_template(normal, tr, normal.pin4(tr), w), t)
        p, reviewed, contracts, fixtures, sources = adapter._construct(
            normal, t, EVENT, a, normal.wire({"invented": True})
        )
        rows = normal.validate_plan(p, reviewed)
        self.assertEqual({k for k, v in rows.items() if v["kind"] in normal.SUPPORT}, {sid, cid})
        self.assertEqual((rows[sid]["expected_registered"], rows[cid]["expected_registered"]), (9, 12))
        self.assertEqual(set(contracts), set(fixtures))
        self.assertEqual(set(contracts), set(sources))
        self.assertEqual(set(contracts), set(rows))

    def test_shared_plan_wrong_cli_shape_refused(self):
        for key, value in (
            ("expected_registered", 11),
            ("ordinary_line", 422),
            ("ordinary_job", "plan"),
            ("source_dependencies", [DEP]),
            ("tests", [f"Cli.test_{i:02d}" for i in range(11)]),
        ):
            with self.subTest(key=key):
                r, a, w, _, cid = self.fixture()
                c = next(row for row in r["slots"] if row["slot_id"] == cid)
                c[key] = value
                if key == "source_dependencies":
                    del r["fixedDirectRoles"]["tools/cli_outcome_contract.py"]
                with self.assertRaises(ValueError):
                    template(r, a, workflow=w)

    def test_cli_alone_and_wrong_active_pair_refused(self):
        for replacement in (None, RID):
            with self.subTest(replacement=replacement):
                r, a, w, sid, _ = self.fixture()
                s = next(row for row in r["slots"] if row["slot_id"] == sid)
                s.update(
                    kind="AST_CONTRACT",
                    expected_registered=None,
                    expected_skipped=None,
                    tests=[],
                    source_dependencies=[],
                    ordinary_job=None,
                    ordinary_line=None,
                    ordinary_command=None,
                    fixture_mode="NOT_ADMITTED",
                )
                for path in (
                    "tools/ci/test_flitz_coverage_summary.py",
                    "tools/ci/flitz_coverage_produce.py",
                    "tools/ci/flitz_coverage_summary.py",
                    DEP,
                ):
                    del r["fixedDirectRoles"][path]
                if replacement == RID:
                    r["slots"] = [
                        slot(RID, ENTRY, [], "UNITTEST_SCRIPT") if x["slot_id"] == RID else x for x in r["slots"]
                    ]
                    for row in a["roles"]:
                        if row["path"] in (ENTRY, DEP):
                            r["fixedDirectRoles"][row["path"]] = row["pin4"]
                with self.assertRaises(ValueError):
                    template(r, a, workflow=w)


class WorkflowExtentControls(unittest.TestCase):
    def test_workflow_oversize_extent_refused_before_hash(self):
        from unittest import mock

        oversized = WORKFLOW + b"x" * (2 * 1024 * 1024 + 1 - len(WORKFLOW))
        for bad, pin_override in (
            (oversized, normal.pin4(oversized)),
            (b"", normal.pin4(b"")),
            (WORKFLOW, [len(WORKFLOW) + 1, *normal.pin4(WORKFLOW)[1:]]),
        ):
            with self.subTest(extent=len(bad)):
                r = review()
                r["workflow_pin4"] = pin_override
                real_pin = normal.pin4
                hashed = []

                def guard(raw, bad=bad, hashed=hashed, real_pin=real_pin):
                    if raw is bad:
                        hashed.append(True)
                        raise AssertionError("bounded workflow gate must precede hashing")
                    return real_pin(raw)

                with mock.patch.object(normal, "pin4", side_effect=guard), self.assertRaises(ValueError):
                    template(r, workflow=bad)
                self.assertEqual(hashed, [])


if __name__ == "__main__":
    unittest.main()
