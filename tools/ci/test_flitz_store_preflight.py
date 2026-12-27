"""Synthetic-only source preflight relation tests, with exact held prior sources."""

import copy
import json
import unittest
from dataclasses import replace
from hashlib import sha256
from pathlib import Path

import flitz_security_route as route
import flitz_store_preflight as preflight


def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


def strong(label):
    return sha256(label.encode("ascii")).hexdigest()


def digest(raw):
    return sha256(raw).hexdigest()


def method_profile(repo, method):
    return digest(
        canonical(
            {
                "schema": "flitz-store-preflight-metadata-method/1",
                "repository": repo,
                "method": method,
                "policySHA256": preflight.POLICY_SHA256,
                "authority": "EXTERNAL_PRECONDITION_METADATA_ONLY",
            }
        )
    )


def census(rows, head, tree):
    ordered = sorted(rows)
    return {"head": head, "tree": tree, "rosterSHA256": digest(canonical(ordered)), "rows": ordered}


def relation(doc, pin):
    current = {
        "currentCommitSHA256": strong("current-commit"),
        "currentListingSHA256": strong("current-listing"),
        "currentSizesSHA256": strong("current-sizes"),
    }
    prior = {
        "priorCommitSHA256": strong("prior-commit") if pin.comparison_before is not None else None,
        "priorListingSHA256": strong("prior-listing") if pin.comparison_before is not None else None,
        "priorSizesSHA256": strong("prior-sizes") if pin.comparison_before is not None else None,
    }
    return {
        "schema": "flitz-store-preflight-native-metadata/1",
        "state": "NATIVE_METADATA_RELATION",
        "repository": pin.repository,
        "objectFormat": pin.object_format,
        "head": pin.head,
        "tree": pin.tree,
        "event": pin.event,
        "ref": pin.ref,
        "run": pin.run,
        "attempt": 1,
        "eventBefore": pin.event_before,
        "comparisonBefore": pin.comparison_before,
        "comparison": doc["comparison"],
        "eventSHA256": pin.event_sha256,
        **current,
        **prior,
        "sourceBytes": pin.source_bytes,
        "sourceSHA256": pin.source_sha256,
        "routeIntent": route.plan(doc),
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "packageExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "existingMethodRetained": True,
    }


def packet(repo="strmt7/FlitzZip", comparison="COMPLETE_ANCESTOR"):
    fmt, width = route.PROFILES[repo]
    head = strong("head-" + repo)[:width]
    tree = strong("tree-" + repo)[:width]
    prior_head = strong("prior-head-" + repo)[:width]
    prior_tree = strong("prior-tree-" + repo)[:width]
    source_rows = [
        [path, "100644", native1 if width == 40 else native256, extent]
        for path, extent, _, native1, native256 in preflight.SHARED_ROLES
    ]
    old_row = ["src/synthetic.cpp", "100644", strong("old-source")[:width], 11]
    new_row = ["src/synthetic.cpp", "100644", strong("new-source")[:width], 12]
    now = census([*source_rows, new_row], head, tree)
    observed_before = None
    diff = None
    compare_before = None
    event_before = None
    if comparison in ("COMPLETE_ANCESTOR", "INITIAL", "UNAVAILABLE"):
        event = "push"
        kind = "PUSH_NATIVE_METADATA"
        event_before = "0" * width if comparison == "INITIAL" else prior_head
    elif comparison == "PERIODIC":
        event = "schedule"
        kind = "SCHEDULE_NATIVE_METADATA"
    else:
        event = "workflow_dispatch"
        kind = "MANUAL_NATIVE_METADATA"
    if comparison == "COMPLETE_ANCESTOR":
        observed_before = census([*source_rows, old_row], prior_head, prior_tree)
        compare_before = prior_head
        diff = [{"status": "M", "old": old_row, "new": new_row}]
    doc = {
        "schema": route.SCHEMA,
        "repository": repo,
        "objectFormat": fmt,
        "event": event,
        "ref": "refs/heads/main",
        "comparison": comparison,
        "policySHA256": preflight.POLICY_SHA256,
        "current": now,
        "before": observed_before,
        "diff": diff,
        "configuration": None,
        "methods": {
            name: {"state": "HOLD_UNQUALIFIED", "profileSHA256": method_profile(repo, name)} for name in route.METHODS
        },
    }
    source_raw = canonical(doc)
    pin = preflight.SourcePin(
        kind,
        repo,
        fmt,
        head,
        tree,
        event,
        "refs/heads/main",
        "101",
        1,
        strong("event-" + repo + "-" + comparison),
        event_before,
        compare_before,
        len(source_raw),
        digest(source_raw),
        1,
        strong("placeholder"),
    )
    native = relation(doc, pin)
    native_raw = canonical(native)
    pin = replace(pin, native_relation_bytes=len(native_raw), native_relation_sha256=digest(native_raw))
    return doc, native, source_raw, native_raw, pin


def coherent(doc, pin):
    source = canonical(doc)
    pin = replace(pin, source_bytes=len(source), source_sha256=digest(source))
    native = relation(doc, pin)
    raw = canonical(native)
    pin = replace(pin, native_relation_bytes=len(raw), native_relation_sha256=digest(raw))
    return doc, native, source, raw, pin


class PreflightTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # The outer provides these exact prior sources in one private flat
        # test stage or checked-in tools/ci folder. No candidate tool is run.
        root = Path(__file__).parent
        roles = []
        policy = None
        for path, extent, _, _, _ in preflight.SHARED_ROLES:
            leaf = path.rsplit("/", 1)[-1]
            with (root / leaf).open("rb") as stream:
                raw = stream.read(extent + 1)
            if len(raw) != extent:
                raise ValueError("FIXTURE_EXTENT")
            roles.append(preflight.SharedRole(path, raw))
            if path == preflight.MATRIX_PATH:
                policy = raw
        cls.roles = tuple(roles)
        cls.policy = policy

    def result(self, fixture=None, *, source=None, native=None, pin=None, roles=None, policy=None):
        _, _, source_raw, native_raw, expected = fixture or packet()
        return preflight.preflight(
            source_raw if source is None else source,
            native_raw if native is None else native,
            self.policy if policy is None else policy,
            self.roles if roles is None else roles,
            expected if pin is None else pin,
        )

    def assert_boundary(self, value):
        for key in ("actualCoverage", "storeCertification", "storeEntitlement", "sourceModelTests"):
            self.assertEqual(value[key], "UNASSESSED")
        for key in (
            "livePackage",
            "packageExecution",
            "packageReady",
            "releaseAuthorized",
            "scannerExecution",
            "signing",
            "installation",
            "uploadAuthorized",
            "submission",
            "invocationAuthorized",
            "newSkipAuthorized",
        ):
            self.assertIs(value[key], False)
        self.assertIs(value["existingMethodRetained"], True)
        self.assertIs(value["broadConfiguredRequired"], True)
        self.assertEqual(value["graphState"], "UNASSESSED_NO_CURRENT")

    def assert_hold(self, value, reason=None):
        self.assertEqual(value["state"], "HOLD")
        self.assertEqual(value["sourceAuthority"], "UNASSESSED")
        self.assertEqual(value["physicalAuthority"], "UNASSESSED")
        self.assert_boundary(value)
        if reason is not None:
            self.assertEqual(value["reason"], reason)

    def test_exact_three_products_five_native_contexts(self):
        for repo in route.PROFILES:
            for comparison in ("COMPLETE_ANCESTOR", "INITIAL", "UNAVAILABLE", "PERIODIC", "MANUAL"):
                with self.subTest(repo=repo, comparison=comparison):
                    fixture = packet(repo, comparison)
                    value = self.result(fixture)
                    self.assertEqual(value["state"], "SOURCE_PREFLIGHT_RELATION")
                    self.assertEqual(value["repository"], repo)
                    self.assertEqual(value["comparison"], comparison)
                    self.assertEqual(value["sourceAuthority"], "EXTERNAL_PRECONDITION")
                    self.assertEqual(value["physicalAuthority"], "EXTERNAL_PRECONDITION")
                    self.assertEqual(value["sharedRoles"], 18)
                    self.assertEqual(value["sharedBytes"], 379950)
                    self.assertEqual(value["policyRows"], 47)
                    self.assertEqual(value["policySHA256"], digest(self.policy))
                    self.assertEqual(value["sharedRosterSHA256"], digest(canonical(preflight.SHARED_ROLES)))
                    self.assertEqual(value["changedRows"], int(comparison == "COMPLETE_ANCESTOR"))
                    self.assertEqual(value["affectedIntent"], "FULL_CONFIGURED_SCOPE_UNASSESSED")
                    self.assertEqual(value["methods"], route.plan(fixture[0])["methods"])
                    self.assert_boundary(value)

    def test_pr_informational_hold_no_candidate(self):
        for repo in route.PROFILES:
            fmt, width = route.PROFILES[repo]
            pin = preflight.SourcePin(
                "PR_UNTRUSTED",
                repo,
                fmt,
                strong("pr-head")[:width],
                strong("pr-tree")[:width],
                "pull_request",
                "refs/pull/42/merge",
                "102",
                1,
                strong("pr-event"),
                None,
                None,
                0,
                None,
                0,
                None,
            )
            self.assert_hold(preflight.preflight(None, None, None, (), pin), "PR_TRUSTED_BASE_REQUIRED")
            self.assert_hold(preflight.preflight(b"{}", None, None, (), pin), "PR_CANDIDATE_INPUT_UNADMITTED")
            self.assert_hold(preflight.preflight(None, b"{}", None, (), pin), "PR_CANDIDATE_INPUT_UNADMITTED")
            self.assert_hold(preflight.preflight(None, None, self.policy, (), pin), "PR_CANDIDATE_INPUT_UNADMITTED")
            self.assert_hold(preflight.preflight(None, None, None, self.roles, pin), "PR_CANDIDATE_INPUT_UNADMITTED")
            self.assert_hold(preflight.preflight(None, None, None, (), replace(pin, ref="refs/heads/main")))

    def test_exact_source_pin_and_canonical_refusals(self):
        doc, _, raw, _, pin = packet()
        self.assert_hold(self.result(source=raw + b" "), "SOURCE_PIN")
        wrong = replace(pin, source_sha256=strong("foreign-source"))
        self.assert_hold(self.result(pin=wrong), "SOURCE_PIN")
        for changed in (
            raw + b"\n",
            raw.replace(b'"schema":', b'"schema":"foreign","schema":', 1),
            raw.replace(b'"configuration":null', b'"configuration":{}', 1),
        ):
            badpin = replace(pin, source_bytes=len(changed), source_sha256=digest(changed))
            self.assert_hold(self.result(source=changed, pin=badpin))
        bad = copy.deepcopy(doc)
        bad["current"]["head"] = strong("different-head")[:40]
        changed = canonical(bad)
        self.assert_hold(
            self.result(source=changed, pin=replace(pin, source_bytes=len(changed), source_sha256=digest(changed)))
        )

    def test_metadata_relation_context_and_intent_exact(self):
        doc, native, source, raw, pin = packet()
        self.assert_hold(self.result(native=raw + b" "), "RELATION_PIN")
        for mutation in (
            {"state": "OTHER"},
            {"head": strong("wrong")[:40]},
            {"eventSHA256": strong("different-event")},
            {"attempt": True},
            {"sourceBytes": True},
            {"sourceSHA256": strong("foreign-source")},
            {"currentCommitSHA256": "bad"},
            {"currentListingSHA256": "0" * 64},
            {"comparisonBefore": None},
            {"eventBefore": None},
            {"sourceAuthority": "ACTUAL"},
            {"physicalAuthority": "ACTUAL"},
            {"scannerExecution": True},
            {"packageExecution": True},
            {"invocationAuthorized": True},
            {"newSkipAuthorized": True},
            {"existingMethodRetained": False},
            {"unknown": "foreign"},
        ):
            changed = canonical({**native, **mutation})
            badpin = replace(pin, native_relation_bytes=len(changed), native_relation_sha256=digest(changed))
            self.assert_hold(self.result(native=changed, pin=badpin))
        forged = copy.deepcopy(native)
        self.assertEqual(forged["routeIntent"]["changedRows"], 1)
        forged["routeIntent"]["changedRows"] = True
        changed = canonical(forged)
        badpin = replace(pin, native_relation_bytes=len(changed), native_relation_sha256=digest(changed))
        self.assert_hold(self.result(native=changed, pin=badpin), "RELATION_INTENT")

    def test_prior_identity_requires_exact_present_or_absent(self):
        for comparison in ("COMPLETE_ANCESTOR", "UNAVAILABLE", "PERIODIC"):
            fixture = packet(comparison=comparison)
            native, pin = fixture[1], fixture[4]
            for key in ("priorCommitSHA256", "priorListingSHA256", "priorSizesSHA256"):
                value = None if comparison == "COMPLETE_ANCESTOR" else strong("unadmitted-prior")
                changed = canonical({**native, key: value})
                badpin = replace(pin, native_relation_bytes=len(changed), native_relation_sha256=digest(changed))
                self.assert_hold(self.result(fixture, native=changed, pin=badpin), "RELATION_PRIOR")

    def test_shared_body_roster_exact_and_no_path_leakage(self):
        first = self.roles[0]
        changed_body = bytes([first.body[0] ^ 1]) + first.body[1:]
        for roles in (
            (),
            self.roles[:-1],
            tuple(reversed(self.roles)),
            (first, *self.roles[:-1]),
            (replace(first, path="foreign.py"), *self.roles[1:]),
            (replace(first, body=changed_body), *self.roles[1:]),
            (replace(first, body=b""), *self.roles[1:]),
            list(self.roles),
        ):
            value = self.result(roles=roles)
            self.assert_hold(value)
            self.assertNotIn("foreign.py", json.dumps(value))
        for path in (
            "tools/ci/flitz_store_ui_selector.py",
            "tools/ci/test_flitz_store_ui_selector.py",
        ):
            index = next(i for i, item in enumerate(self.roles) if item.path == path)
            item = self.roles[index]
            self.assert_hold(self.result(roles=self.roles[:index] + self.roles[index + 1 :]), "SHARED_ROSTER")
            altered = replace(item, body=bytes([item.body[0] ^ 1]) + item.body[1:])
            self.assert_hold(self.result(roles=self.roles[:index] + (altered,) + self.roles[index + 1 :]))
        result = self.result()
        self.assertNotIn("src/synthetic.cpp", json.dumps(result))
        self.assertNotIn(first.path, json.dumps(result))

    def test_shared_current_census_exact_leaf_join(self):
        fixture = packet(comparison="PERIODIC")
        first = self.roles[0].path
        for kind in ("missing", "mode", "native", "extent"):
            doc = copy.deepcopy(fixture[0])
            rows = doc["current"]["rows"]
            row = next(item for item in rows if item[0] == first)
            if kind == "missing":
                rows.remove(row)
            elif kind == "mode":
                row[1] = "100755"
            elif kind == "native":
                row[2] = strong("foreign-body")[:40]
            else:
                row[3] += 1
            doc["current"]["rosterSHA256"] = digest(canonical(rows))
            changed = coherent(doc, fixture[4])
            self.assert_hold(self.result(changed), "SHARED_NATIVE_CENSUS")

    def test_policy_and_method_authority_never_promoted(self):
        self.assert_hold(self.result(policy=b"{}"), "POLICY_BODY_JOIN")
        fixture = packet()
        for mutation in (
            {"state": "ENROLLED"},
            {"profileSHA256": strong("wrong-method-profile")},
        ):
            doc = copy.deepcopy(fixture[0])
            doc["methods"]["clang-configured"].update(mutation)
            changed = coherent(doc, fixture[4])
            self.assert_hold(self.result(changed), "SOURCE_METHOD_AUTHORITY")
        doc = copy.deepcopy(fixture[0])
        doc["policySHA256"] = strong("other-matrix")
        changed = coherent(doc, fixture[4])
        self.assert_hold(self.result(changed), "SOURCE_CONTEXT")

    def test_event_before_distinct_from_comparison_before(self):
        complete = packet()
        init = packet(comparison="INITIAL")
        unavailable = packet(comparison="UNAVAILABLE")
        for fixture, mutation in (
            (complete, {"event_before": None}),
            (complete, {"comparison_before": strong("other-prior")[:40]}),
            (complete, {"comparison_before": None}),
            (init, {"event_before": strong("unexpected-before")[:40]}),
            (unavailable, {"event_before": unavailable[4].head}),
            (unavailable, {"comparison_before": unavailable[4].event_before}),
            (packet(comparison="PERIODIC"), {"event_before": strong("foreign")[:40]}),
        ):
            self.assert_hold(self.result(fixture, pin=replace(fixture[4], **mutation)))

    def test_pins_wrong_types_bounds_and_native_width(self):
        fixture = packet()
        pin = fixture[4]
        for mutation in (
            {"kind": "UNKNOWN"},
            {"repository": "foreign/repo"},
            {"object_format": "sha256"},
            {"head": "0" * 40},
            {"tree": "a" * 64},
            {"ref": "refs/heads/other"},
            {"run": "001"},
            {"attempt": True},
            {"attempt": 2},
            {"event_sha256": "0" * 64},
            {"source_bytes": True},
            {"source_bytes": route.MAX_BODY + 1},
            {"native_relation_bytes": preflight.MAX_RELATION + 1},
            {"source_sha256": None},
            {"native_relation_sha256": None},
        ):
            self.assert_hold(self.result(pin=replace(pin, **mutation)))
        self.assert_hold(preflight.preflight(None, None, None, (), {}), "PIN_TYPE")

    def test_missing_relation_never_passes(self):
        _, _, source, native, pin = packet()
        self.assert_hold(preflight.preflight(None, native, self.policy, self.roles, pin), "SOURCE_PIN")
        self.assert_hold(preflight.preflight(source, None, self.policy, self.roles, pin), "RELATION_PIN")
        self.assert_hold(preflight.preflight(source, native, None, self.roles, pin), "POLICY_BODY_JOIN")
        self.assert_hold(preflight.preflight(source, native, self.policy, (), pin), "SHARED_ROSTER")

    def test_prior_route_result_cannot_confer_graph_or_suite_authority(self):
        fixture = packet()
        doc = copy.deepcopy(fixture[0])
        doc["configuration"] = {
            "head": doc["current"]["head"],
            "tree": doc["current"]["tree"],
            "rosterSHA256": doc["current"]["rosterSHA256"],
            "manifestSHA256": strong("manifest"),
            "toolSHA256": strong("tool"),
            "policySHA256": doc["policySHA256"],
            "units": [],
        }
        changed = canonical(doc)
        self.assert_hold(
            self.result(
                source=changed, pin=replace(fixture[4], source_bytes=len(changed), source_sha256=digest(changed))
            )
        )
        value = self.result()
        self.assertEqual(value["sourceModelTests"], "UNASSESSED")
        self.assertEqual(value["storeCertification"], "UNASSESSED")
        self.assertIs(value["packageReady"], False)
        self.assertIs(value["newSkipAuthorized"], False)


if __name__ == "__main__":
    unittest.main()
