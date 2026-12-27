"""Independent synthetic release-only license relation controls; no package."""

from __future__ import annotations

import hashlib
import json
import unittest
from dataclasses import replace

from ci.flitzzip_original_store_stage_b import TARGETS, BodyPin
from flitzzip_msix_release_license import (
    CATALOG,
    HISTORICAL,
    NOTICE_ROLES,
    PRODUCT_TERMS_SOURCE,
    Hold,
    ProductLicenseDecision,
    observe_release_license_binding,
)

SOURCE = "1" * 40
TERMS = b"synthetic product/customer terms fixture; no real grant\n"
CLOSURE = b"synthetic linked-closure review fixture; no native authority\n"
TITLE = b"synthetic title review fixture; no title\n"
RUNTIME = b"synthetic runtime review fixture; no runtime rights\n"


def pin(raw: bytes) -> BodyPin:
    return BodyPin(len(raw), hashlib.sha256(raw).hexdigest())


def cohort() -> tuple[dict[str, bytes], ProductLicenseDecision]:
    # Independent exact roles; no third-party body or product executable.
    bodies = {role: ("synthetic retained role: " + role + "\n").encode() for role in TARGETS}
    bodies["LICENSE"] = TERMS
    bodies[CATALOG] = json.dumps(
        {
            "notices": [
                {
                    "title": "FlitzZip" if role == HISTORICAL else f"synthetic notice {index}",
                    "group": "FlitzZip" if role == HISTORICAL else "Other",
                    "source": role.removeprefix("licenses/"),
                }
                for index, role in enumerate(NOTICE_ROLES)
            ]
        },
        separators=(",", ":"),
    ).encode()
    return bodies, ProductLicenseDecision(
        SOURCE,
        PRODUCT_TERMS_SOURCE,
        pin(TERMS),
        tuple((role, pin(bodies[role])) for role in TARGETS),
        pin(bodies[CATALOG]),
        tuple((role, pin(bodies[role])) for role in NOTICE_ROLES),
        pin(CLOSURE),
        pin(TITLE),
        pin(RUNTIME),
    )


def observe(bodies, decision, **updates):
    values = {
        "source_commit": SOURCE,
        "decision": decision,
        "payload": bodies,
        "customer_terms": TERMS,
        "linked_closure": CLOSURE,
        "title_review": TITLE,
        "runtime_rights": RUNTIME,
    }
    values.update(updates)
    return observe_release_license_binding(**values)


class ReleaseLicenseTests(unittest.TestCase):
    def assert_hold(self, reason, bodies, decision, **updates):
        with self.assertRaisesRegex(Hold, f"^{reason}$"):
            observe(bodies, decision, **updates)

    def test_exact_product_and_independent_notice_relation_is_not_release_authority(self):
        bodies, decision = cohort()
        result = observe(bodies, decision)
        self.assertEqual(result.state, "EXACT_RELEASE_LICENSE_RELATION_ONLY")
        self.assertEqual((result.payload_roles, result.historical_and_component_notices), (25, 13))
        self.assertEqual(result.customer_terms_sha256, pin(TERMS).sha256)
        self.assertEqual(result.external_authority, "UNASSESSED")
        self.assertFalse(result.release_ready or result.materialized or result.package or result.publish)

    def test_missing_decision_and_review_bodies_stop_before_payload(self):
        bodies, decision = cohort()
        self.assert_hold("RELEASE_DECISION", {}, None)
        for key, code in (
            ("customer_terms", "PRODUCT_TERMS"),
            ("linked_closure", "LINKED_CLOSURE"),
            ("title_review", "TITLE_REVIEW"),
            ("runtime_rights", "RUNTIME_RIGHTS"),
        ):
            with self.subTest(key=key):
                self.assert_hold(code, {}, decision, **{key: None})
                self.assert_hold(code, {}, decision, **{key: b"altered"})
        for key, code in (
            ("linked_closure", "LINKED_CLOSURE"),
            ("title_review", "TITLE_REVIEW"),
            ("runtime_rights", "RUNTIME_RIGHTS"),
        ):
            self.assert_hold(code, bodies, replace(decision, **{key: None}))

    def test_current_source_and_product_decision_are_exact(self):
        bodies, decision = cohort()
        self.assert_hold("RELEASE_DECISION", bodies, decision, source_commit="2" * 40)
        self.assert_hold("RELEASE_DECISION", bodies, replace(decision, customer_terms_source="LICENSE"))
        self.assert_hold(
            "RELEASE_DECISION", bodies, replace(decision, customer_terms_source=HISTORICAL.removeprefix("licenses/"))
        )
        self.assert_hold("PRODUCT_TERMS", bodies, replace(decision, customer_terms=pin(b"unapproved terms")))
        changed = dict(bodies, LICENSE=b"unapproved terms")
        self.assert_hold("ROOT_TERMS", changed, decision)
        for notice in (HISTORICAL, NOTICE_ROLES[1]):
            old = bodies[notice]
            old_root = dict(bodies, LICENSE=old)
            old_decision = replace(
                decision,
                customer_terms=pin(old),
                payload=tuple((role, pin(old_root[role])) for role in TARGETS),
            )
            self.assert_hold("ROOT_TERMS", old_root, old_decision, customer_terms=old)

    def test_notice_roster_and_bytes_are_separate_from_customer_terms(self):
        bodies, decision = cohort()
        self.assert_hold("NOTICE_ROSTER", bodies, replace(decision, notices=decision.notices[:-1]))
        self.assert_hold("NOTICE_ROSTER", bodies, replace(decision, notices=tuple(reversed(decision.notices))))
        for role in (
            "licenses/third_party/lz4/COMPONENT-NOTICES.txt",
            "licenses/third_party/zstd/COMPONENT-NOTICES-1.txt",
            "licenses/third_party/zstd/COMPONENT-NOTICES-2.txt",
        ):
            with self.subTest(omitted=role):
                self.assertIn(role, NOTICE_ROLES)
                omitted = tuple((name, notice_pin) for name, notice_pin in decision.notices if name != role)
                self.assert_hold("NOTICE_ROSTER", bodies, replace(decision, notices=omitted))
                missing_body = dict(bodies)
                missing_body.pop(role)
                self.assert_hold("PAYLOAD_ROSTER", missing_body, decision)
        for role in NOTICE_ROLES:
            changed = dict(bodies)
            changed[role] = b"unapproved altered grant"
            # Even a new payload pin cannot overwrite the separate notice decision.
            replacement = replace(decision, payload=tuple((name, pin(changed[name])) for name in TARGETS))
            with self.subTest(role=role):
                self.assert_hold("NOTICE_PIN", changed, decision)
                self.assert_hold("NOTICE_PIN", changed, replacement)

    def test_catalog_cannot_hide_a_notice_or_change_its_role(self):
        bodies, decision = cohort()
        good = json.loads(bodies[CATALOG])
        bad_catalogs = (
            b'{"notices":[],"notices":[]}',
            b'{"notices":[]}',
            json.dumps({"notices": list(reversed(good["notices"]))}).encode(),
            json.dumps({"notices": [dict(good["notices"][0], group="Other"), *good["notices"][1:]]}).encode(),
            json.dumps(
                {"notices": [good["notices"][0], dict(good["notices"][1], title="flitzzip"), *good["notices"][2:]]}
            ).encode(),
            b'{"notices":1}',
            b'{"notices":' + b"[" * 9 + b"]" * 9 + b"}",
        )
        for raw in bad_catalogs:
            changed = dict(bodies)
            changed[CATALOG] = raw
            revised = replace(
                decision,
                notice_catalog=pin(raw),
                payload=tuple((role, pin(changed[role])) for role in TARGETS),
            )
            self.assert_hold("NOTICE_CATALOG", changed, revised)

    def test_exact_complete_payload_identity_is_required(self):
        bodies, decision = cohort()
        changed = dict(bodies)
        changed.pop(HISTORICAL)
        self.assert_hold("PAYLOAD_ROSTER", changed, decision)
        changed = dict(bodies, **{"bin/extra.dll": b"synthetic extra"})
        self.assert_hold("PAYLOAD_ROSTER", changed, decision)
        changed = dict(bodies, **{"bin/FlitzZip.exe": b"synthetic different linked image"})
        self.assert_hold("PAYLOAD_PIN", changed, decision)
        changed = dict(bodies, **{"SECURITY.md": b"synthetic changed source"})
        self.assert_hold("PAYLOAD_PIN", changed, decision)


if __name__ == "__main__":
    unittest.main()
