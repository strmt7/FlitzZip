"""ZIP supplemental CPython 3.14.4 current-event measured authority.

Source-only adapter. Every event owner must independently hold the exact
reviewed template, full current native/source manifest, current static
producer artifact and fresh measured runtime neutral proof. This module
does not fetch data, run tests, install suppliers, upload or ship profiles.
The existing ZIP ordinary script is run under its own separately admitted
CP314.4 reporter runtime, not the ordinary CP315
variant; all unreviewed route/fixture slots stay explicitly untraced.
"""

import re

REPO = "strmt7/FlitzZip"
IMAGE = "20261220.41.1"
PYTHON = "cpython-3.14.4"
STATIC_AUTH = "flitz-hosted-python-static-denominator-authority-v1"
STATIC_REPORT = "flitz-hosted-python-static-denominator-observed-v1"
STATIC_RECEIPT = "flitz-hosted-python-static-LCOV-receipt-v1"
TEMPLATE = "flitz-ZIP-hosted-CP3144-supplemental-ordinary-authority-template-v1"
REVIEW = "flitz-ZIP-hosted-supplemental-fixed-direct-route-review-v1"
REVIEW_INTENT = "SAME_EVENT_CP3144_MEASUREMENT_OF_EXISTING_WHOLE_ORDINARY_SCRIPT_NOT_ORDINARY_CP315_EQUIVALENCE"
NEUTRAL = "flitz-hosted-CP3144-supplemental-runtime-neutral-observation-v1"
RUNTIME = "flitz-hosted-CP3144-supplemental-runtime-qualification-v1"
DIRECT = {
    "ci-coverage-validate-whole15": ("tools/ci/test_flitz_coverage_validate.py", 15, "plan", 32),
    "zip-2d82449c5f3318d7fae4": ("tools/ci/test_flitz_coverage_summary.py", 9, "summarize", 421),
    "zip-13dd57dd5b84c81f2663": ("tools/test_cli_outcome_contract.py", 12, "summarize", 423),
}
DIRECT_DEPENDENCIES = {
    "ci-coverage-validate-whole15": ["tools/ci/flitz_coverage_validate.py"],
    "zip-2d82449c5f3318d7fae4": [
        "tools/ci/flitz_coverage_produce.py",
        "tools/ci/flitz_coverage_summary.py",
        "tools/ci/flitz_coverage_validate.py",
    ],
    "zip-13dd57dd5b84c81f2663": ["tools/cli_outcome_contract.py"],
}
APPROVED_ACTIVE_SETS = (
    frozenset(("ci-coverage-validate-whole15",)),
    frozenset(("zip-2d82449c5f3318d7fae4",)),
    frozenset(("zip-13dd57dd5b84c81f2663", "zip-2d82449c5f3318d7fae4")),
)
STOCK = {
    "/usr/bin/python3.14": {
        "bytes": 7468968,
        "sha256": "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd",
    },
    "/usr/bin/git": {"bytes": 4771424, "sha256": "8fb7c4c2a0e5ec847626098c2a375ff01d6a9e5f81352e3ae56f30b41ec850cd"},
    "/usr/bin/gh": {"bytes": 41722016, "sha256": "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba"},
}
PUBLISHER = "5e23de7c3db27eaead6e140f96b8f6e6d4a3c6c7"
SAMPLE = b"def choose(flag):\n    if flag:\n        return 1\n    return 0\n"
SAMPLE_TEST = (
    b"import unittest\nfrom sample import choose\n"
    b"class Example(unittest.TestCase):\n"
    b"    def test_true(self):\n        self.assertEqual(choose(True),1)\n"
    b"if __name__ == '__main__':\n    unittest.main()\n"
)


def need(ok):
    if ok is not True:
        raise ValueError("ZIP-supplemental-measured-authority-hold")


def exact_fields(value, names):
    need(type(value) is dict and set(value) == set(names.split()))


def same(normal, a, b):
    return normal.wire(a) == normal.wire(b)


def pinned(normal, raw, approved, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap and normal.pin_ok(approved) and normal.pin4(raw) == approved)
    return normal.parse(raw, cap)


def expected_tool(normal):
    return {
        "name": "coverage.py",
        "python": "CPython 3.14.4",
        "version": "7.18.1",
        "wheel_bytes": normal.WHEEL_PIN4[0],
        "wheel_sha256": normal.WHEEL_PIN4[1],
        "branch_semantics": "COVERAGE_7_18_1_REPORTER_TRANSLATED_ARCS",
    }


def neutral_fixture(normal):
    return {
        "schema": "flitz-hosted-CP3144-runtime-neutral-fixture-v1",
        "source": [
            {"path": "sample.py", "class": "maintained", "pin4": normal.pin4(SAMPLE), "physical_lines": 4},
            {"path": "test_sample.py", "class": "test", "pin4": normal.pin4(SAMPLE_TEST), "physical_lines": 7},
        ],
        "entry": "test_sample.py",
        "tests": ["Example.test_true"],
        "argv": [],
        "invented_only": True,
        "profile": False,
        "project": False,
        "provider": False,
    }


def neutral_expected(normal, event, actor_pin):
    n = neutral_fixture(normal)
    return {
        "schema": NEUTRAL,
        "event": event,
        "actor_pin4": actor_pin,
        "fixture_pin4": normal.pin4(normal.wire(n)),
        "source_roles_closed": 2,
        "ledger_counts": {
            "registered": 1,
            "started": 1,
            "passed": 1,
            "skipped": 0,
            "failed": 0,
            "error": 0,
            "expected_failure": 0,
            "unexpected_success": 0,
            "not_run": 0,
        },
        "sample_statements": [1, 2, 3, 4],
        "sample_hits": [1, 2, 3],
        "sample_missing": [4],
        "sample_possible_arcs": [[2, 3], [2, 4]],
        "sample_observed_arcs": [[2, 3]],
        "sample_missing_arcs": [[2, 4]],
        "sample_exempt_arcs": [],
        "trace_guard": {"starts": 1, "retires": 1, "denied": 0, "single_thread_closed": True},
        "memory_guard": {
            "registered": 2,
            "opens": 2,
            "handles": 2,
            "retired": 2,
            "denied": 0,
            "active": False,
            "pending": False,
            "disk_profile": False,
        },
        "intended_exit": 0,
        "actual_project": False,
        "profile": False,
        "provider": False,
    }


def event_identity(event, template):
    exact_fields(event, "repo repository_id head tree run_id run_attempt")
    need(
        event["repo"] == "FlitzZip"
        and event["repository_id"] == "1269047288"
        and event["head"] == template["head"]
        and event["tree"] == template["tree"]
        and type(event["run_id"]) is str
        and re.fullmatch(r"[1-9][0-9]{0,18}", event["run_id"]) is not None
        and event["run_attempt"] == "1"
    )


def template_from_review(normal, review_raw, approved_review, workflow_raw, event, authority, manifest_pin):
    """Build a live template from reviewed roles and independent same-event static authority.

    The reviewed source anchor is historical only. No fixed future tree/hash
    in the publication source and no self-hash or inherited execution.
    """
    r = pinned(normal, review_raw, approved_review, normal.MAX_DOCUMENT_BYTES)
    exact_fields(
        r, "schema repo historicalSourceHead workflow workflow_pin4 fixedDirectRoles role_partition slots intent"
    )
    need(
        r["schema"] == REVIEW
        and r["repo"] == REPO
        and normal.oid_ok(r["historicalSourceHead"])
        and r["workflow"] == ".github/workflows/flitz-coverage.yml"
        and r["intent"] == REVIEW_INTENT
        and normal.pin_ok(r["workflow_pin4"])
        and type(workflow_raw) is bytes
        and 0 < len(workflow_raw) <= 2 * 1024 * 1024
        and r["workflow_pin4"][0] == len(workflow_raw)
        and normal.pin4(workflow_raw) == r["workflow_pin4"]
        and normal.pin_ok(manifest_pin)
    )
    exact_fields(authority, "schema repo head tree scope authority_kind native_pin4 tool roles metadata_only")
    need(
        authority["schema"] == STATIC_AUTH
        and authority["repo"] == "FlitzZip"
        and authority["scope"] == "CURRENT_TRACKED_PYTHON"
        and authority["authority_kind"] == "EXACT_REVIEWED_CURRENT_ROLE_MANIFEST"
        and authority["metadata_only"] == []
        and normal.pin_ok(authority["native_pin4"])
        and same(normal, authority["tool"], expected_tool(normal))
    )
    event_identity(event, authority)
    kinds = r["role_partition"]
    need(type(kinds) is list)
    expected = []
    for row in kinds:
        exact_fields(row, "path class role")
        need(
            normal.path_ok(row["path"])
            and row["class"] in ("maintained", "test")
            and row["role"] in ("MAINTAINED", "ENTRY", "HELPER")
            and (row["class"] == "maintained") == (row["role"] == "MAINTAINED")
        )
        expected.append(row["path"])
    need(
        expected == sorted(set(expected)) and type(authority["roles"]) is list and len(authority["roles"]) == len(kinds)
    )
    inventory = []
    for kind, actual in zip(kinds, authority["roles"], strict=True):
        exact_fields(actual, "path class pin4 physical_lines")
        need(kind["path"] == actual["path"] and kind["class"] == actual["class"])
        inventory.append({**actual, "role": kind["role"]})
    roles = normal.validate_inventory(inventory)
    need(type(r["slots"]) is list and type(r["fixedDirectRoles"]) is dict)
    direct = set()
    slots = []
    for old in r["slots"]:
        exact_fields(
            old,
            "slot_id entry_path helper_paths kind source_route_id expected_registered expected_skipped tests "
            "source_dependencies ordinary_job ordinary_line ordinary_command fixture_mode",
        )
        p = old["entry_path"]
        need(p is None or p in roles)
        slots.append({**old, "entry_pin4": None if p is None else roles[p]["pin4"]})
        if old["kind"] == "UNITTEST_SCRIPT":
            need(old["slot_id"] in DIRECT and p is not None and type(old["source_dependencies"]) is list)
            direct.update([p, *old["source_dependencies"]])
    need(
        direct == set(r["fixedDirectRoles"])
        and all(
            p in roles
            and normal.pin_ok(r["fixedDirectRoles"][p])
            and same(normal, roles[p]["pin4"], r["fixedDirectRoles"][p])
            for p in direct
        )
    )
    t = {
        "schema": TEMPLATE,
        "repo": REPO,
        "head": event["head"],
        "tree": event["tree"],
        "native_pin4": authority["native_pin4"],
        "manifest_pin4": manifest_pin,
        "workflow": r["workflow"],
        "workflow_pin4": r["workflow_pin4"],
        "inventory": inventory,
        "slots": slots,
        "neutral_fixture_pin4": normal.pin4(normal.wire(neutral_fixture(normal))),
        "source_scope": "CURRENT_COMPLETE_TRACKED_PYTHON_WITH_EXPLICIT_SEPARATE_SLOTS",
    }
    raw = normal.wire(t)
    verify_template(normal, raw, normal.pin4(raw), workflow_raw)
    return t, raw


def verify_template(normal, template_raw, approved_template, workflow_raw):
    t = pinned(normal, template_raw, approved_template, normal.MAX_DOCUMENT_BYTES)
    exact_fields(
        t,
        "schema repo head tree native_pin4 manifest_pin4 workflow workflow_pin4 inventory slots "
        "neutral_fixture_pin4 source_scope",
    )
    need(
        t["schema"] == TEMPLATE
        and t["repo"] == REPO
        and normal.oid_ok(t["head"])
        and normal.oid_ok(t["tree"])
        and normal.pin_ok(t["native_pin4"])
        and normal.pin_ok(t["manifest_pin4"])
        and t["workflow"] == ".github/workflows/flitz-coverage.yml"
        and normal.pin_ok(t["workflow_pin4"])
        and type(workflow_raw) is bytes
        and len(workflow_raw) <= 2 * 1024 * 1024
        and normal.pin4(workflow_raw) == t["workflow_pin4"]
        and t["source_scope"] == "CURRENT_COMPLETE_TRACKED_PYTHON_WITH_EXPLICIT_SEPARATE_SLOTS"
        and t["neutral_fixture_pin4"] == normal.pin4(normal.wire(neutral_fixture(normal)))
    )
    roles = normal.validate_inventory(t["inventory"])
    need(type(t["slots"]) is list and 1 <= len(t["slots"]) <= normal.MAX_SLOTS)
    need([x["slot_id"] for x in t["slots"]] == sorted({x["slot_id"] for x in t["slots"]}))
    entries = [x["entry_path"] for x in t["slots"] if x["entry_path"] is not None]
    helpers = [p for x in t["slots"] for p in x["helper_paths"]]
    need(
        len(entries) == len(set(entries))
        and set(entries) == {p for p, v in roles.items() if v["role"] == "ENTRY"}
        and len(helpers) == len(set(helpers))
        and set(helpers) == {p for p, v in roles.items() if v["role"] == "HELPER"}
    )
    by_id = {s["slot_id"]: s for s in t["slots"]}
    active = {s["slot_id"] for s in t["slots"] if s["kind"] == "UNITTEST_SCRIPT"}
    # One shared reviewed plan with the two current routes; each runs in
    # its own fixed job. Retain the two earlier single-route test contracts.
    need(frozenset(active) in APPROVED_ACTIVE_SETS and active <= set(by_id))
    lines = workflow_raw.decode("utf-8", "strict").splitlines()
    for slot in t["slots"]:
        exact_fields(
            slot,
            "slot_id entry_path entry_pin4 helper_paths kind source_route_id expected_registered "
            "expected_skipped tests "
            "source_dependencies ordinary_job ordinary_line ordinary_command fixture_mode",
        )
        p = slot["entry_path"]
        sid = slot["slot_id"]
        hs = slot["helper_paths"]
        need(
            type(sid) is str
            and normal.ID.fullmatch(sid) is not None
            and type(slot["source_route_id"]) is str
            and normal.ID.fullmatch(slot["source_route_id"]) is not None
            and type(hs) is list
            and hs == sorted(set(hs))
            and all(h in roles and roles[h]["role"] == "HELPER" for h in hs)
        )
        if p is None:
            need(bool(hs) and slot["kind"] == "EXTERNAL_CONSUMER" and slot["entry_pin4"] is None)
        else:
            need(
                p in roles
                and roles[p]["role"] == "ENTRY"
                and hs == []
                and normal.pin_ok(slot["entry_pin4"])
                and same(normal, slot["entry_pin4"], roles[p]["pin4"])
            )
        if sid in active:
            entry, count, job, line = DIRECT[sid]
            cmd = "python -B " + entry
            need(
                p == entry
                and slot["kind"] == "UNITTEST_SCRIPT"
                and type(slot["expected_registered"]) is int
                and slot["expected_registered"] == count
                and type(slot["expected_skipped"]) is int
                and slot["expected_skipped"] == 0
                and slot["ordinary_job"] == job
                and type(slot["ordinary_line"]) is int
                and slot["ordinary_line"] == line
                and slot["ordinary_command"] == cmd
                and 0 < line <= len(lines)
                and lines[line - 1].strip() == ("run: " + cmd if job == "summarize" else cmd)
                and slot["fixture_mode"] == "INVENTED_PRIVATE_TMP_ONLY_ORIGINAL_WHOLE_SCRIPT"
            )
            deps = slot["source_dependencies"]
            tests = slot["tests"]
            need(
                type(deps) is list
                and deps == DIRECT_DEPENDENCIES[sid]
                and all(x in roles and x != p and roles[x]["role"] == "MAINTAINED" for x in deps)
                and type(tests) is list
                and tests == sorted(set(tests))
                and len(tests) == count
                and all(
                    type(x) is str and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*\.test_[A-Za-z0-9_]+", x) is not None
                    for x in tests
                )
            )
        else:
            need(
                slot["kind"] in normal.SEPARATE
                and slot["expected_registered"]
                is slot["expected_skipped"]
                is slot["ordinary_job"]
                is slot["ordinary_line"]
                is slot["ordinary_command"]
                is None
                and slot["tests"] == slot["source_dependencies"] == []
                and slot["fixture_mode"] == "NOT_ADMITTED"
            )
    return t


def verify_static(normal, t, event, receipt_raw, authority_raw, baseline_raw, lcov_raw, approved_receipt):
    event_identity(event, t)
    r = pinned(normal, receipt_raw, approved_receipt, normal.MAX_DOCUMENT_BYTES)
    exact_fields(
        r,
        "schema identity image tool qualification producer_stock manifest_pin4 native_pin4 "
        "authority_pin4 baseline_pin4 "
        "lcov_pin4 neutral_pin4 neutral_controls environment_controls bounds_controls totals "
        "complete_maintained_test_mapping scope source_execution test_execution accepted_profiles provider "
        "whole_project_coverage",
    )
    need(
        r["schema"] == STATIC_RECEIPT
        and same(normal, r["identity"], event)
        and r["image"] == IMAGE
        and same(normal, r["tool"], expected_tool(normal))
        and same(normal, r["producer_stock"], STOCK)
        and r["manifest_pin4"] == t["manifest_pin4"]
        and r["native_pin4"] == t["native_pin4"]
        and r["scope"] == "STATIC_NO_TARGET_EXECUTION"
        and r["complete_maintained_test_mapping"] is True
        and r["provider"] is r["source_execution"] is r["test_execution"] is r["whole_project_coverage"] is False
        and type(r["accepted_profiles"]) is int
        and r["accepted_profiles"] == 0
        and r["neutral_controls"] == 22
        and r["environment_controls"] == 6
        and r["bounds_controls"] == 10
        and all(type(r[k]) is int for k in ("neutral_controls", "environment_controls", "bounds_controls"))
        and normal.pin_ok(r["neutral_pin4"])
    )
    qual = r["qualification"]
    exact_fields(qual, "bundle_sha256 gh_sha256 provenance_sha256 publisher_commit verified_attestation wheel_sha256")
    need(
        qual["verified_attestation"] is True
        and qual["publisher_commit"] == PUBLISHER
        and qual["wheel_sha256"] == normal.WHEEL_PIN4[1]
        and qual["gh_sha256"] == STOCK["/usr/bin/gh"]["sha256"]
        and all(normal.hash_ok(qual[k]) for k in ("bundle_sha256", "provenance_sha256"))
    )
    auth = pinned(normal, authority_raw, r["authority_pin4"], normal.MAX_DOCUMENT_BYTES)
    b = pinned(normal, baseline_raw, r["baseline_pin4"], normal.MAX_DOCUMENT_BYTES)
    need(
        type(lcov_raw) is bytes
        and 0 < len(lcov_raw) <= normal.MAX_DOCUMENT_BYTES
        and normal.pin4(lcov_raw) == r["lcov_pin4"]
    )
    exact_fields(auth, "schema repo head tree scope authority_kind native_pin4 tool roles metadata_only")
    need(
        auth["schema"] == STATIC_AUTH
        and auth["repo"] == "FlitzZip"
        and auth["head"] == t["head"]
        and auth["tree"] == t["tree"]
        and auth["scope"] == "CURRENT_TRACKED_PYTHON"
        and auth["authority_kind"] == "EXACT_REVIEWED_CURRENT_ROLE_MANIFEST"
        and auth["native_pin4"] == t["native_pin4"]
        and same(normal, auth["tool"], expected_tool(normal))
        and auth["metadata_only"] == []
    )
    # The observed static authority is independent of the reviewed route template.
    need(
        same(
            normal,
            auth["roles"],
            [{k: v[k] for k in ("path", "class", "pin4", "physical_lines")} for v in t["inventory"]],
        )
    )
    need(
        b["schema"] == STATIC_REPORT
        and b["head"] == t["head"]
        and b["tree"] == t["tree"]
        and b["authority_sha256"] == normal.digest(authority_raw)
        and b["native_pin4"] == t["native_pin4"]
        and same(normal, b["tool"], expected_tool(normal))
        and same(normal, b["totals"], r["totals"])
    )
    return r, auth, b


def verify_runtime(
    normal,
    t,
    event,
    static_receipt_raw,
    static_receipt,
    runtime_raw,
    approved_runtime,
    neutral_raw,
    approved_neutral_actor,
):
    r = pinned(normal, runtime_raw, approved_runtime, normal.MAX_RECORD_BYTES)
    exact_fields(
        r,
        "schema event image python stock wheel_pin4 supplier_qualification static_receipt_pin4 "
        "neutral_observation_pin4 "
        "neutral_actor_pin4 neutral_fixture_pin4 neutral_natural_rc neutral_group_closed "
        "source_closed profile provider",
    )
    need(
        r["schema"] == RUNTIME
        and same(normal, r["event"], event)
        and r["image"] == IMAGE
        and r["python"] == PYTHON
        and same(normal, r["stock"], STOCK)
        and same(normal, r["wheel_pin4"], normal.WHEEL_PIN4)
        and same(normal, r["supplier_qualification"], static_receipt["qualification"])
        and r["static_receipt_pin4"] == normal.pin4(static_receipt_raw)
        and normal.pin_ok(approved_neutral_actor)
        and r["neutral_actor_pin4"] == approved_neutral_actor
        and r["neutral_fixture_pin4"] == t["neutral_fixture_pin4"]
        and type(r["neutral_natural_rc"]) is int
        and r["neutral_natural_rc"] == 0
        and r["neutral_group_closed"] is r["source_closed"] is True
        and r["profile"] is r["provider"] is False
    )
    n = pinned(normal, neutral_raw, r["neutral_observation_pin4"], normal.MAX_RECORD_BYTES)
    need(same(normal, n, neutral_expected(normal, event, approved_neutral_actor)))
    return r


def _construct(normal, t, event, auth, runtime_raw):
    event_identity(event, t)
    identity = {
        "repo": REPO,
        "head": t["head"],
        "tree": t["tree"],
        "run_id": int(event["run_id"]),
        "run_attempt": 1,
        "runner_image": IMAGE,
        "python": PYTHON,
        "wheel_pin4": normal.WHEEL_PIN4,
        "mode": normal.MODE,
        "tool_qualification_sha256": normal.digest(runtime_raw),
    }
    normal.identity(identity)
    roles = normal.validate_inventory(t["inventory"])
    need(
        same(
            normal,
            auth["roles"],
            [{k: v[k] for k in ("path", "class", "pin4", "physical_lines")} for v in t["inventory"]],
        )
    )
    rows = []
    contracts = {}
    fixture_contracts = {}
    source_contracts = {}
    for s in t["slots"]:
        sid = s["slot_id"]
        entry = s["entry_path"]
        base = {
            "schema": "flitz-ZIP-hosted-supplemental-entry-source-closure-v1",
            "identity": identity,
            "slot_id": sid,
            "entry": None if entry is None else {"path": entry, "pin4": roles[entry]["pin4"]},
            "helpers": [{"path": p, "pin4": roles[p]["pin4"]} for p in s["helper_paths"]],
            "dependencies": [{"path": p, "pin4": roles[p]["pin4"]} for p in s["source_dependencies"]],
        }
        source_raw = normal.wire(base)
        source_contracts[sid] = source_raw
        fixture_raw = normal.wire(
            {
                "schema": "flitz-ZIP-hosted-supplemental-private-fixture-contract-v1",
                "identity": identity,
                "slot_id": sid,
                "mode": s["fixture_mode"],
                "external_fixture_roles": [],
                "child_process_credit": False,
                "provider": False,
            }
        )
        fixture_contracts[sid] = fixture_raw
        if s["kind"] == "UNITTEST_SCRIPT":
            need(sid in DIRECT)
            doc = {
                "schema": "flitz-hosted-existing-ordinary-direct-script-contract-v1",
                "identity": identity,
                "slot_id": sid,
                "entry": entry,
                "entry_pin4": roles[entry]["pin4"],
                "argv": [],
                "tests": s["tests"],
                "expected_skipped": s["expected_skipped"],
                "workflow": t["workflow"],
                "workflow_pin4": t["workflow_pin4"],
                "ordinary_command": s["ordinary_command"],
                "ordinary_job": s["ordinary_job"],
                "ordinary_line": s["ordinary_line"],
                "source_contract_pin4": normal.pin4(source_raw),
                "source_dependencies": s["source_dependencies"],
            }
        else:
            doc = {
                "schema": "flitz-ZIP-hosted-supplemental-explicit-separate-entry-v1",
                "identity": identity,
                "slot_id": sid,
                "entry": entry,
                "entry_pin4": None if entry is None else roles[entry]["pin4"],
                "reason": "SEPARATE_OWNER_NOT_ADMITTED",
                "helper_paths": s["helper_paths"],
                "source_contract_pin4": normal.pin4(source_raw),
                "source_route_id": s["source_route_id"],
            }
        contract = normal.wire(doc)
        contracts[sid] = contract
        rows.append(
            {
                "slot_id": sid,
                "entry_path": entry,
                "helper_paths": s["helper_paths"],
                "kind": s["kind"],
                "source_route_id": s["source_route_id"],
                "entry_contract_pin4": normal.pin4(contract),
                "fixture_contract_pin4": normal.pin4(fixture_raw),
                "expected_registered": s["expected_registered"],
                "expected_skipped": s["expected_skipped"],
                "expected_custom_checks": None,
                "expected_marker_sha256": None,
            }
        )
    # Two independent source witnesses: reviewed template role classification,
    # and same-event static producer's complete actual tracked authority.
    plan_rows = [{**a, "role": roles[a["path"]]["role"]} for a in auth["roles"]]
    plan = {"schema": normal.PLAN, "identity": identity, "inventory": plan_rows, "slots": rows}
    reviewed = {"schema": normal.AUTHORITY, "identity": identity, "inventory": t["inventory"], "slots": rows}
    normal.validate_plan(plan, reviewed)
    active = {s["slot_id"] for s in rows if s["kind"] in normal.SUPPORT}
    need(
        frozenset(active) in APPROVED_ACTIVE_SETS
        and len(rows) == len(t["slots"])
        and sum(s["expected_registered"] or 0 for s in rows) == sum(DIRECT[k][1] for k in active)
    )
    return plan, reviewed, contracts, fixture_contracts, source_contracts


def admit(
    normal,
    template_raw,
    approved_template,
    workflow_raw,
    event,
    static_receipt_raw,
    static_authority_raw,
    static_baseline_raw,
    static_lcov_raw,
    approved_static_receipt,
    runtime_raw,
    approved_runtime,
    neutral_raw,
    approved_neutral_actor,
):
    # Independently held immutable references are supplied by the exact hosted
    # parent; none of these documents are minted from a test result supplied
    # by the measured child. No target execution until complete current source,
    # same-event static and distinct runtime neutral closure all agree.
    t = verify_template(normal, template_raw, approved_template, workflow_raw)
    receipt, auth, baseline = verify_static(
        normal,
        t,
        event,
        static_receipt_raw,
        static_authority_raw,
        static_baseline_raw,
        static_lcov_raw,
        approved_static_receipt,
    )
    verify_runtime(
        normal,
        t,
        event,
        static_receipt_raw,
        receipt,
        runtime_raw,
        approved_runtime,
        neutral_raw,
        approved_neutral_actor,
    )
    plan, reviewed, contracts, fixtures, sources = _construct(normal, t, event, auth, runtime_raw)
    return {
        "plan": plan,
        "reviewed": reviewed,
        "contracts": contracts,
        "fixtures": fixtures,
        "source_contracts": sources,
        "static_baseline_pin4": receipt["baseline_pin4"],
        "static_baseline_raw": static_baseline_raw,
        "runtime_qualification_pin4": approved_runtime,
    }
