"""Synthetic policy intent and exact shared profile pin tests; no tool invocation."""

import hashlib
import unittest
from pathlib import Path

from tools.ci import flitz_mandatory_development_tool_route as route


class MandatoryDevelopmentToolRouteTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.raw = Path(__file__).with_name("flitz_mandatory_development_tools.json").read_bytes()

    def test_exact_common_profile_pin_and_role_order(self):
        self.assertEqual(len(self.raw), route.PROFILE_BYTES)
        self.assertEqual(hashlib.sha256(self.raw).hexdigest(), route.PROFILE_SHA256)
        profile = route.read_profile(self.raw)
        self.assertEqual(
            tuple(row["id"] for row in profile["roles"]),
            ("CAVEMAN_TEXT", "COCOINDEX_LOCAL", "CRAWL4AI_LOCAL"),
        )
        self.assertEqual(
            tuple(row["version"] for row in profile["roles"]),
            ("5.1.0", "0.2.45", "0.9.5+flitzzip.portable2"),
        )

    def test_exact_extent_and_type_refusals(self):
        for value in (None, "", bytearray(self.raw), self.raw[:-1], self.raw + b"\n"):
            with self.subTest(value_type=type(value).__name__), self.assertRaisesRegex(ValueError, "PROFILE_EXTENT"):
                route.read_profile(value)

    def test_same_extent_profile_mutation_refused(self):
        value = self.raw.replace(b'"zeroMandatoryFees": true', b'"zeroMandatoryFees": null', 1)
        self.assertEqual(len(value), len(self.raw))
        self.assertNotEqual(value, self.raw)
        with self.assertRaisesRegex(ValueError, "PROFILE_PIN"):
            route.read_profile(value)

    def assert_no_authority(self, result):
        for key in (
            "receipt_authenticity_assessed",
            "actual_qualification_assessed",
            "tool_invoked",
            "execution_authorized",
            "network_authorized",
            "paid_api_authorized",
            "product_embedding_authorized",
            "third_party_redistribution_authorized",
        ):
            self.assertIs(result[key], False, key)
        self.assertIs(result["mandatory_when_relevant"], True)
        self.assertIs(result["preserve_existing_scanners_and_store_gates"], True)

    def test_three_mandatory_purposes_missing(self):
        for purpose, (role_id, route_name) in route.PURPOSE_ROLES.items():
            with self.subTest(purpose=purpose):
                result = route.plan_route(self.raw, purpose, "MISSING")
                self.assertEqual((result["role"], result["route"]), (role_id, route_name))
                self.assertEqual(result["status"], "HOLD_TOOL_MISSING")
                self.assertEqual(result["fallback"], route.FALLBACKS[purpose])
                self.assert_no_authority(result)

    def test_source_reference_not_actual(self):
        for purpose in route.PURPOSE_ROLES:
            with self.subTest(purpose=purpose):
                result = route.plan_route(self.raw, purpose, "SOURCE_ONLY")
                self.assertEqual(result["status"], "HOLD_ACTUAL_UNQUALIFIED")
                self.assert_no_authority(result)

    def test_receipt_locator_never_grants_authority(self):
        for purpose in route.PURPOSE_ROLES:
            with self.subTest(purpose=purpose):
                result = route.plan_route(self.raw, purpose, "ACTUAL_RECEIPT_PRESENT", "a" * 64)
                self.assertEqual(result["status"], "REVIEW_EXTERNAL_ACTUAL_RECEIPT")
                self.assertEqual(result["receipt_reference"], "a" * 64)
                self.assert_no_authority(result)

    def test_receipt_scope_is_finite(self):
        for value in (None, False, "a" * 63, "A" * 64, "https://example.invalid", "0" * 64, "0" * 65):
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, "RECEIPT_REFERENCE"):
                route.plan_route(self.raw, "BROAD_CODE_SEARCH", "ACTUAL_RECEIPT_PRESENT", value)
        for state in ("MISSING", "SOURCE_ONLY"):
            with self.subTest(state=state), self.assertRaisesRegex(ValueError, "RECEIPT_REFERENCE"):
                route.plan_route(self.raw, "PUBLIC_WEB_RESEARCH", state, "a" * 64)

    def test_unrelated_or_untrusted_purpose_refused(self):
        for value in (None, True, "", "SECURITY_SCAN", "PRODUCT_PACKAGE", "public_web_research"):
            with self.subTest(purpose=value), self.assertRaisesRegex(ValueError, "PURPOSE_SCOPE"):
                route.plan_route(self.raw, value, "MISSING")

    def test_untrusted_availability_refused(self):
        for value in (None, True, "", "INSTALLED", "VERIFIED_ACTUAL", "PASS"):
            with self.subTest(availability=value), self.assertRaisesRegex(ValueError, "AVAILABILITY_SCOPE"):
                route.plan_route(self.raw, "TECHNICAL_COMPACTION", value)

    def test_crawl4ai_candidate_remains_inactive(self):
        selected = route.read_profile(self.raw)["roles"][2]
        self.assertEqual(selected["prospective"]["version"], "0.9.7+flitzzip.portable3")
        self.assertEqual(selected["prospective"]["state"], "INACTIVE_PROSPECTIVE_SOURCE_ONLY")
        self.assertEqual(selected["activeReference"]["state"], "EXISTING_PIN_NOT_ACTUAL_AUTHORITY")

    def test_model_source_pin_is_not_model_body_authority(self):
        selected = route.read_profile(self.raw)["roles"][1]
        model = selected["model"]
        self.assertEqual(model["revision"], "d8c86521100d3556476a063fc2342036d45c106f")
        self.assertEqual(model["publisherWeightPointer"]["bytes"], 90272656)
        self.assertEqual(
            model["publisherWeightPointer"]["sha256"],
            "ee789e0b1d6ecbbd5ce37b474af556cc1a1319cee4417d9e3b11f82e90300706",
        )
        self.assertIs(model["publisherWeightPointer"]["bodyAcquired"], False)
        self.assertEqual(model["publisherLicense"]["name"], "Apache-2.0")
        self.assertEqual(model["bodyPins"], "UNASSESSED")
        self.assertEqual(model["licenseClosure"], "UNASSESSED")

    def test_profile_result_mutation_cannot_change_later_route(self):
        earlier = route.read_profile(self.raw)
        earlier["roles"][0]["version"] = "untrusted"
        result = route.plan_route(self.raw, "TECHNICAL_COMPACTION", "SOURCE_ONLY")
        self.assertEqual(result["version"], "5.1.0")
        self.assert_no_authority(result)


if __name__ == "__main__":
    unittest.main()
