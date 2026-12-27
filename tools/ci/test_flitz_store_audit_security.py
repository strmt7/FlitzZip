"""Synthetic-only fixture producer and directed tests of Store security receipts."""

from __future__ import annotations

import json
import unittest
from dataclasses import replace
from hashlib import sha256

import flitz_store_audit_contract as audit
import flitz_store_audit_security as security

METHOD_PIN = "a" * 64
PRODUCTS = tuple(audit.shadow.Product)
PHASES = tuple(audit.shadow.Phase)
EXACT_ROLES = (
    "SEC_RELEASE_PE",
    "SEC_API_PRIVILEGE",
    "SEC_SIGNATURE",
    "SEC_DRIVER",
    "SEC_DEFENDER_STATIC",
    "SEC_RUNTIME_BEHAVIOR",
    "SEC_SAC",
    "SEC_WACK_TECHNICAL",
    "SEC_RESOURCE_ISOLATION",
    "SEC_SOURCE_COVERAGE",
)
SOURCE_METHODS = (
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
CURRENT_HOLDS = {
    "codeql-source",
    "greenbone",
    "vulnetix-supplier-hold",
    "deepsource-service-hold",
}
DESKTOP_TEST_NAMES = (
    "APP_CAPABILITIES",
    "APP_RESOURCES",
    "BRANDING",
    "MANIFEST",
    "APPLICATION_COUNT",
    "REGISTRY_SERVICES_DRIVERS",
    "PLATFORM_ARCH",
    "USER_ACCOUNT_CONTROL",
    "BANNED_FILES",
    "PRIVATE_SIGNING_KEYS",
)
UWP_TEST_NAMES = ("UWP_SUPPORTED_API", "WINRT_METADATA")


def context(
    product=audit.shadow.Product.ZIP,
    phase=audit.shadow.Phase.PRIVATE_TEST,
    arch="X64",
) -> audit.AuditContext:
    width = 64 if product is audit.shadow.Product.RAM else 40
    native = audit.shadow.Context(
        product,
        phase,
        audit.shadow.Mode.SYNTHETIC,
        "1" * width,
        "2" * width,
        "3" * 64,
        "4" * 64,
        "synthetic-store-security",
    )
    return audit.AuditContext(
        native,
        "5" * 64,
        "6" * 64,
        "UNPRODUCED" if phase is audit.shadow.Phase.PREPACK else "7" * 64,
        arch,
        "WIN11_" + arch,
    )


def flags(*names: str) -> dict[str, bool]:
    return dict.fromkeys(names, True)


def positive_security_facts(ctx: audit.AuditContext, role: str) -> dict:
    common = flags("scope_closed", "evidence_complete", "known_retirement", "method_rights_eligible")
    if role == "SEC_RELEASE_PE":
        return {
            **common,
            **flags(
                "arch_profile_match",
                "release_no_debug",
                "no_debug_dependencies",
                "dep_nx",
                "aslr",
                "high_entropy_aslr",
                "gs_compile",
                "cfg_compile",
                "cfg_link",
                "cfg_instrumented",
                "writable_executable_absent",
                "shared_writable_absent",
                "private_signing_key_absent",
            ),
            "pe_roster_count": 3,
            "pe_inspected_count": 3,
            "x86_pe_count": 0,
            "safe_seh_checked_count": 0,
            "safe_seh_all_pass": True,
            "cet_x64_state": "VERIFIED" if ctx.arch == "X64" else "NOT_APPLICABLE",
        }
    if role == "SEC_API_PRIVILEGE":
        return {
            **common,
            "desktop_components": 3,
            "uwp_components": 0,
            "uwp_api_checked": 0,
            "uwp_appcontainer_checked": 0,
            "privilege_scope_checked": 3,
            "unsupported_api_count": 0,
            "runtime_elevation_count": 0,
            "uiaccess_count": 0,
            "unapproved_settings_change_count": 0,
            "unapproved_external_code_count": 0,
            "registry_service_driver_creations": 0,
        }
    if role == "SEC_SIGNATURE":
        return {
            **common,
            "pe_expected": 3,
            "pe_verified": 3,
            "signature_profile": "PRODUCTION_TRUST",
            "ordinary_policy_valid": True,
            "chain_time_revocation_checked": True,
            "private_key_absent": True,
            "catalog_or_trust_store_mutated": False,
            "store_signature_claimed": False,
        }
    if role == "SEC_DRIVER":
        return {
            **common,
            "dependency_graph_complete": True,
            "non_microsoft_driver_count": 0,
            "non_microsoft_ntservice_count": 0,
            "kernel_policy_verified_count": 0,
            "whcp_verified_count": 0,
            "zero_fee_right_count": 0,
            "external_dependency_disclosed": False,
            "in_app_driver_service_acquisitions": 0,
            "registry_service_driver_creations": 0,
            "driver_install_attempts": 0,
        }
    if role == "SEC_DEFENDER_STATIC":
        return {
            **common,
            **flags(
                "same_unique_scan_id",
                "custom_scan",
                "engine_current",
                "security_intelligence_current",
                "real_time_protection_on",
                "behavior_protection_on",
                "artifact_repeat",
                "payload_repeat",
                "event_range_complete",
                "isolated_no_sample_export",
                "protective_settings_unchanged",
            ),
            "scope_expected": 10,
            "scope_scanned": 10,
            "exclusion_checked": 10,
            "excluded_count": 0,
            "event_1000_count": 1,
            "event_1001_count": 1,
            "event_1002_count": 0,
            "detection_count": 0,
            "remediation_count": 0,
            "engine_or_scan_errors": 0,
            "sample_submissions": 0,
            "exit_code": "NATURAL_0",
        }
    if role == "SEC_RUNTIME_BEHAVIOR":
        return {
            **common,
            **flags(
                "explicit_target_consent",
                "explicit_install_consent",
                "supported_settings_only",
                "clean_uninstall",
                "known_stop_cancel",
                "no_owner_or_system_path",
                "no_hidden_background_encryption",
                "no_unauthorized_network",
                "no_secondary_software",
                "user_data_outside_package",
                "package_cache_removed",
                "free_recovery_without_entitlement",
            ),
            "user_data_before_sha256": "8" * 64,
            "user_data_after_uninstall_sha256": "8" * 64,
            "user_data_after_reinstall_sha256": "8" * 64,
            "free_export_expected_sha256": "9" * 64,
            "free_export_actual_sha256": "9" * 64,
            "scenario_expected": 12,
            "scenario_completed": 12,
            "user_data_roles": 2,
        }
    if role == "SEC_SAC":
        return {
            **common,
            **flags(
                "event_range_complete",
                "all_loaded_roles_observed",
                "no_policy_or_bypass_change",
                "approved_reputation_scope",
            ),
            "mode_before": "ON",
            "mode_after": "ON",
            "codeintegrity_3076_count": 0,
            "codeintegrity_3077_count": 0,
            "scenario_expected": 12,
            "scenario_completed": 12,
        }
    if role == "SEC_WACK_TECHNICAL":
        return {
            **common,
            **flags(
                "required_catalog_bound",
                "optional_warnings_reviewed",
                "known_clean_test_session",
                "no_policy_settings_or_submission",
                "supported_windows11",
                "exact_sdk_and_wack_tool_held",
                "sdk_and_wack_rights_eligible",
                "admin_token_observed",
                "active_user_session",
                "session_zero_excluded",
                "development_enabled_in_disposable_test",
                "clean_disposable_host",
                "documented_prerequisites_only",
                "no_owner_or_trust_mutation",
            ),
            "host_schema": "flitz.store-audit-wack-synthetic-host/1",
            "observed_os_profile": ctx.os_profile,
            "host_profile_sha256": "8" * 64,
            "sdk_profile_sha256": "9" * 64,
            "wack_tool_sha256": "a" * 64,
            "package_sha256": ctx.artifact_sha256,
            "profile": "DESKTOP_BRIDGE",
            "uwp_component_count": 0,
            "actual_test_rows": [{"name": n, "state": "PASS"} for n in DESKTOP_TEST_NAMES],
            "optional_warning_count": 0,
            "registry_service_driver_creations": 0,
        }
    if role == "SEC_RESOURCE_ISOLATION":
        return {
            **common,
            **flags(
                "bounded_memory",
                "bounded_storage",
                "bounded_process_lifetime",
                "bounded_input_and_expansion",
                "no_crash_or_hang",
                "malformed_inputs_refused",
                "known_cancel_rollback",
                "cold_recovery_complete",
                "unsupported_gpu_graceful",
                "owner_data_untouched",
                "no_unapproved_provider",
            ),
            "test_expected": 27,
            "test_completed": 27,
        }
    if role == "SEC_SOURCE_COVERAGE":
        return {
            **common,
            **flags("current_native_census_bound", "prior_current_graph_bound"),
            "event": "MAIN_PUSH",
            "method_rows": [
                {
                    "method": m,
                    "status": "HOLD"
                    if m in CURRENT_HOLDS
                    else "NOT_APPLICABLE"
                    if m == "dependency-review"
                    else "PASS",
                    "complete": m not in CURRENT_HOLDS,
                }
                for m in SOURCE_METHODS
            ],
        }
    raise audit.Refusal("SEC_FIXTURE_ROLE")


def positive_security_body(ctx: audit.AuditContext, role: str, method_sha256: str) -> bytes:
    """Fixed synthetic role fixture; never a generator of actual evidence."""
    audit.check_context(ctx)
    audit.need(ctx.shadow.mode is audit.shadow.Mode.SYNTHETIC, "SEC_FIXTURE_SYNTHETIC")
    audit.digest(method_sha256, "SEC_FIXTURE_METHOD")
    return audit.canonical(
        {
            "schema": "flitz.store-audit-security/1",
            "role": role,
            "context_sha256": audit.context_sha256(ctx),
            "method_sha256": method_sha256,
            "observation": "COMPLETE",
            "facts": positive_security_facts(ctx, role),
        }
    )


def record(ctx: audit.AuditContext, role: str) -> dict:
    return json.loads(positive_security_body(ctx, role, METHOD_PIN))


def validate(ctx: audit.AuditContext, role: str, body: bytes | dict) -> audit.EvidenceDecision:
    raw = audit.canonical(body) if type(body) is dict else body
    pin = audit.EvidencePin(role, METHOD_PIN, len(raw), sha256(raw).hexdigest())
    return security.validate_security(ctx, pin, audit.EvidenceBody(role, raw))


class StoreSecurityTests(unittest.TestCase):
    def assert_status(self, role: str, changes: dict, status: audit.Status, reason: str | None = None):
        ctx = context()
        obj = record(ctx, role)
        obj["facts"].update(changes)
        got = validate(ctx, role, obj)
        self.assertIs(got.status, status)
        if reason is not None:
            self.assertEqual(got.reason, reason)
        return got

    def test_exact_common_roster_all_products_architectures_and_phases(self):
        self.assertEqual(security.SECURITY_ROLES, EXACT_ROLES)
        self.assertEqual(security.METHODS, SOURCE_METHODS)
        self.assertEqual(security.CURRENT_UNAVAILABLE, CURRENT_HOLDS)
        always_artifact = EXACT_ROLES[:4]
        private = EXACT_ROLES[4:9]
        seen = 0
        for product in PRODUCTS:
            for arch in ("X64", "ARM64"):
                for phase in PHASES:
                    ctx = context(product, phase, arch)
                    for role in EXACT_ROLES:
                        with self.subTest(product=product, arch=arch, phase=phase, role=role):
                            raw = positive_security_body(ctx, role, METHOD_PIN)
                            result = validate(ctx, role, raw)
                            expected = audit.Status.PASS
                            if (
                                role == "SEC_SOURCE_COVERAGE"
                                or role in always_artifact + private
                                and phase is audit.shadow.Phase.PREPACK
                                or role in private
                                and phase is audit.shadow.Phase.READBACK
                            ):
                                expected = audit.Status.HOLD
                            elif role == "SEC_DRIVER":
                                expected = audit.Status.NOT_APPLICABLE
                            self.assertIs(result.status, expected)
                            self.assertEqual(result.context_sha256, audit.context_sha256(ctx))
                            self.assertEqual(result.method_sha256, METHOD_PIN)
                            self.assertEqual(result.evidence_sha256, sha256(raw).hexdigest())
                            seen += 1
        self.assertEqual(seen, 180)

    def test_exact_envelope_context_method_and_body_pins(self):
        ctx = context()
        role = EXACT_ROLES[0]
        body = positive_security_body(ctx, role, METHOD_PIN)
        pin = audit.EvidencePin(role, METHOD_PIN, len(body), sha256(body).hexdigest())
        with self.assertRaises(audit.Refusal):
            security.validate_security(ctx, replace(pin, sha256="0" * 64), audit.EvidenceBody(role, body))
        with self.assertRaises(audit.Refusal):
            security.validate_security(ctx, pin, audit.EvidenceBody(EXACT_ROLES[1], body))
        for changed in (
            replace(ctx, payload_sha256="b" * 64),
            replace(ctx, artifact_sha256="b" * 64),
            replace(ctx, arch="ARM64", os_profile="WIN11_ARM64"),
            context(audit.shadow.Product.FS),
        ):
            with self.assertRaises(audit.Refusal):
                validate(changed, role, body)
        obj = record(ctx, role)
        for key, value in (("role", EXACT_ROLES[1]), ("schema", "other"), ("method_sha256", "0" * 64)):
            mutated = dict(obj, **{key: value})
            with self.assertRaises(audit.Refusal):
                validate(ctx, role, mutated)

    def test_canonical_duplicate_noninteger_and_shape_refused(self):
        ctx = context()
        role = EXACT_ROLES[0]
        raw = positive_security_body(ctx, role, METHOD_PIN)
        variants = (
            b" " + raw,
            raw[:-1],
            raw.replace(b'"schema":', b'"schema":"x","schema":', 1),
            raw.replace(b'"pe_roster_count":3', b'"pe_roster_count":3.0', 1),
            raw.replace(b'"pe_roster_count":3', b'"pe_roster_count":true', 1),
            raw.replace(b'"pe_roster_count":3', b'"pe_roster_count":10000000000', 1),
            raw.replace(b'"pe_roster_count":3', b'"pe_roster_count":NaN', 1),
            b'{"a":' + b"[" * 1500 + b"0" + b"]" * 1500 + b"}\n",
            b"\xff",
        )
        for body in variants:
            self.assertNotEqual(body, raw)
            with self.subTest(extent=len(body)), self.assertRaises(audit.Refusal):
                validate(ctx, role, body)
        obj = record(ctx, role)
        obj["facts"]["unknown"] = True
        with self.assertRaises(audit.Refusal):
            validate(ctx, role, obj)

    def test_unobserved_never_passes_or_carries_facts(self):
        ctx = context()
        for role in EXACT_ROLES:
            for label, status in (
                ("UNASSESSED", audit.Status.UNASSESSED),
                ("NOT_RUN", audit.Status.HOLD),
                ("INCOMPLETE", audit.Status.HOLD),
            ):
                obj = dict(record(ctx, role), observation=label, facts={})
                self.assertIs(validate(ctx, role, obj).status, status)
                obj["facts"] = {"pass": True}
                with self.assertRaises(audit.Refusal):
                    validate(ctx, role, obj)

    def test_release_pe_mitigation_coverage_and_arch(self):
        role = "SEC_RELEASE_PE"
        for field in (
            "cfg_compile",
            "cfg_link",
            "cfg_instrumented",
            "dep_nx",
            "aslr",
            "no_debug_dependencies",
            "private_signing_key_absent",
        ):
            self.assert_status(role, {field: False}, audit.Status.FAIL, "SEC_PE_HARDENING_DEFECT")
        self.assert_status(role, {"pe_inspected_count": 2}, audit.Status.HOLD)
        self.assert_status(role, {"x86_pe_count": 1}, audit.Status.HOLD)
        self.assert_status(role, {"x86_pe_count": 1, "safe_seh_checked_count": 1}, audit.Status.PASS)
        self.assert_status(role, {"cet_x64_state": "UNASSESSED"}, audit.Status.HOLD)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"safe_seh_checked_count": 1}, audit.Status.PASS)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"cet_x64_state": "NOT_APPLICABLE"}, audit.Status.PASS)

    def test_api_applicability_and_unapproved_changes(self):
        role = "SEC_API_PRIVILEGE"
        for field in (
            "unsupported_api_count",
            "runtime_elevation_count",
            "uiaccess_count",
            "unapproved_settings_change_count",
            "unapproved_external_code_count",
            "registry_service_driver_creations",
        ):
            self.assert_status(role, {field: 1}, audit.Status.FAIL)
        self.assert_status(role, {"uwp_components": 1}, audit.Status.HOLD)
        self.assert_status(
            role,
            {"uwp_components": 1, "uwp_api_checked": 1, "uwp_appcontainer_checked": 1, "privilege_scope_checked": 4},
            audit.Status.PASS,
        )
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"uwp_api_checked": 1}, audit.Status.PASS)

    def test_signature_developer_test_is_not_product_trust(self):
        role = "SEC_SIGNATURE"
        for profile in ("UNSIGNED_PRE_STORE", "LOCAL_TEST_ONLY", "UNASSESSED"):
            self.assert_status(role, {"signature_profile": profile}, audit.Status.HOLD)
        self.assert_status(role, {"signature_profile": "INVALID"}, audit.Status.FAIL)
        self.assert_status(role, {"chain_time_revocation_checked": False}, audit.Status.HOLD)
        self.assert_status(role, {"pe_verified": 2}, audit.Status.HOLD)
        self.assert_status(role, {"ordinary_policy_valid": False}, audit.Status.FAIL)
        self.assert_status(role, {"catalog_or_trust_store_mutated": True}, audit.Status.FAIL)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"store_signature_claimed": True}, audit.Status.PASS)

    def test_driver_absence_and_case_by_case_server_hold(self):
        role = "SEC_DRIVER"
        self.assert_status(role, {}, audit.Status.NOT_APPLICABLE)
        self.assert_status(role, {"dependency_graph_complete": False}, audit.Status.HOLD)
        self.assert_status(role, {"non_microsoft_ntservice_count": 1}, audit.Status.HOLD)
        self.assert_status(role, {"non_microsoft_driver_count": 1}, audit.Status.HOLD)
        self.assert_status(
            role,
            {
                "non_microsoft_driver_count": 1,
                "kernel_policy_verified_count": 1,
                "whcp_verified_count": 1,
                "zero_fee_right_count": 1,
                "external_dependency_disclosed": True,
            },
            audit.Status.HOLD,
            "SEC_DRIVER_STORE_EXCEPTION_UNOBSERVED",
        )
        for field in (
            "in_app_driver_service_acquisitions",
            "registry_service_driver_creations",
            "driver_install_attempts",
        ):
            self.assert_status(role, {field: 1}, audit.Status.FAIL)

    def test_defender_exit_zero_remediation_is_fail(self):
        role = "SEC_DEFENDER_STATIC"
        self.assert_status(role, {"detection_count": 1}, audit.Status.FAIL)
        self.assert_status(role, {"remediation_count": 1}, audit.Status.FAIL)
        self.assert_status(
            role,
            {"detection_count": 1, "remediation_count": 1},
            audit.Status.FAIL,
            "SEC_DEFENDER_DETECTED_OR_REMEDIATED",
        )
        self.assert_status(role, {"sample_submissions": 1}, audit.Status.FAIL)
        self.assert_status(role, {"protective_settings_unchanged": False}, audit.Status.FAIL)
        self.assert_status(role, {"exit_code": "NATURAL_2"}, audit.Status.HOLD)

    def test_defender_scope_cancellation_exclusion_stale_and_event_join(self):
        role = "SEC_DEFENDER_STATIC"
        for changes in (
            {"scope_scanned": 9},
            {"exclusion_checked": 9},
            {"excluded_count": 1},
            {"event_1000_count": 0},
            {"event_1001_count": 2},
            {"event_1002_count": 1},
            {"same_unique_scan_id": False},
            {"engine_or_scan_errors": 1},
            {"security_intelligence_current": False},
            {"real_time_protection_on": False},
            {"isolated_no_sample_export": False},
            {"event_range_complete": False},
            {"artifact_repeat": False},
        ):
            self.assert_status(role, changes, audit.Status.HOLD)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"scope_scanned": True}, audit.Status.PASS)

    def test_runtime_independent_user_data_survives_uninstall_and_reinstall(self):
        role = "SEC_RUNTIME_BEHAVIOR"
        for field in (
            "user_data_after_uninstall_sha256",
            "user_data_after_reinstall_sha256",
            "free_export_actual_sha256",
        ):
            self.assert_status(role, {field: "c" * 64}, audit.Status.FAIL)
        for field in (
            "explicit_target_consent",
            "clean_uninstall",
            "user_data_outside_package",
            "package_cache_removed",
            "free_recovery_without_entitlement",
            "no_hidden_background_encryption",
            "no_unauthorized_network",
        ):
            self.assert_status(role, {field: False}, audit.Status.FAIL)
        self.assert_status(role, {"scenario_completed": 11}, audit.Status.HOLD)

    def test_sac_off_evaluation_and_enforcement(self):
        role = "SEC_SAC"
        for mode in ("OFF", "EVALUATION", "UNKNOWN"):
            self.assert_status(role, {"mode_before": mode}, audit.Status.HOLD)
            self.assert_status(role, {"mode_after": mode}, audit.Status.HOLD)
        self.assert_status(role, {"codeintegrity_3077_count": 1}, audit.Status.FAIL)
        self.assert_status(role, {"codeintegrity_3076_count": 1}, audit.Status.HOLD)
        self.assert_status(role, {"no_policy_or_bypass_change": False}, audit.Status.FAIL)
        self.assert_status(role, {"all_loaded_roles_observed": False}, audit.Status.HOLD)
        self.assert_status(role, {"approved_reputation_scope": False}, audit.Status.HOLD)

    def test_wack_required_catalog_and_profile_specific_check(self):
        role = "SEC_WACK_TECHNICAL"
        ctx = context()
        complete = record(ctx, role)["facts"]
        rows = complete["actual_test_rows"]
        self.assert_status(role, {"required_catalog_bound": False}, audit.Status.HOLD)
        self.assert_status(
            role,
            {"actual_test_rows": [dict(row, state="FAIL") if i == 5 else row for i, row in enumerate(rows)]},
            audit.Status.FAIL,
        )
        self.assert_status(role, {"registry_service_driver_creations": 1}, audit.Status.FAIL)
        self.assert_status(role, {"optional_warning_count": 1, "optional_warnings_reviewed": False}, audit.Status.HOLD)
        self.assert_status(
            role,
            {
                "profile": "DESKTOP_BRIDGE_WITH_UWP",
                "uwp_component_count": 1,
                "actual_test_rows": rows + [{"name": n, "state": "PASS"} for n in UWP_TEST_NAMES],
            },
            audit.Status.PASS,
        )
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"actual_test_rows": rows[:-1]}, audit.Status.PASS)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"actual_test_rows": list(reversed(rows))}, audit.Status.PASS)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"uwp_component_count": 1}, audit.Status.PASS)

        # Explicit independent isolated session preconditions. Legacy valid
        # records still report defects but cannot pass on one generic flag.
        for field in (
            "supported_windows11",
            "exact_sdk_and_wack_tool_held",
            "sdk_and_wack_rights_eligible",
            "admin_token_observed",
            "active_user_session",
            "session_zero_excluded",
            "development_enabled_in_disposable_test",
            "clean_disposable_host",
            "documented_prerequisites_only",
        ):
            self.assert_status(role, {field: False}, audit.Status.HOLD, "SEC_WACK_HOST_PRECONDITIONS_INCOMPLETE")
        self.assert_status(
            role, {"no_owner_or_trust_mutation": False}, audit.Status.FAIL, "SEC_WACK_OWNER_OR_TRUST_MUTATION"
        )
        for field, value in (
            ("host_schema", "unexpected"),
            ("observed_os_profile", "WIN11_ARM64"),
            ("package_sha256", "0" * 64),
            ("host_profile_sha256", "not-a-digest"),
            ("sdk_profile_sha256", "not-a-digest"),
            ("wack_tool_sha256", "not-a-digest"),
            ("active_user_session", "yes"),
        ):
            with self.subTest(field=field), self.assertRaises(audit.Refusal):
                self.assert_status(role, {field: value}, audit.Status.PASS)
        legacy = record(ctx, role)
        for field in security.WACK_HOST_FIELDS:
            del legacy["facts"][field]
        got = validate(ctx, role, legacy)
        self.assertIs(got.status, audit.Status.HOLD)
        self.assertEqual(got.reason, "SEC_WACK_EXPLICIT_HOST_FACTS_ABSENT")
        legacy["facts"]["registry_service_driver_creations"] = 1
        self.assertIs(validate(ctx, role, legacy).status, audit.Status.FAIL)
        incomplete = record(ctx, role)
        del incomplete["facts"]["session_zero_excluded"]
        with self.assertRaises(audit.Refusal):
            validate(ctx, role, incomplete)

        prepack = context(phase=audit.shadow.Phase.PREPACK)
        pending = record(prepack, role)
        self.assertEqual(pending["facts"]["package_sha256"], "UNPRODUCED")
        got = validate(prepack, role, pending)
        self.assertIs(got.status, audit.Status.HOLD)
        self.assertEqual(got.reason, "SEC_ARTIFACT_UNPRODUCED")
        for fake in ("UNASSESSED", "0" * 64, None):
            refused = record(prepack, role)
            refused["facts"]["package_sha256"] = fake
            with self.assertRaises(audit.Refusal):
                validate(prepack, role, refused)
        pending["facts"]["no_owner_or_trust_mutation"] = False
        self.assertIs(validate(prepack, role, pending).status, audit.Status.FAIL)
        pending = record(prepack, role)
        pending["facts"]["registry_service_driver_creations"] = 1
        self.assertIs(validate(prepack, role, pending).status, audit.Status.FAIL)

    def test_resource_limits_and_retirement(self):
        role = "SEC_RESOURCE_ISOLATION"
        for field in (
            "bounded_memory",
            "bounded_storage",
            "bounded_process_lifetime",
            "bounded_input_and_expansion",
            "no_crash_or_hang",
            "cold_recovery_complete",
            "unsupported_gpu_graceful",
            "owner_data_untouched",
        ):
            self.assert_status(role, {field: False}, audit.Status.FAIL)
        self.assert_status(role, {"test_completed": 26}, audit.Status.HOLD)
        self.assert_status(role, {"known_retirement": False}, audit.Status.HOLD)

    def test_source_full_roster_required_holds_not_skip(self):
        ctx = context()
        role = "SEC_SOURCE_COVERAGE"
        rows = record(ctx, role)["facts"]["method_rows"]
        self.assert_status(role, {}, audit.Status.HOLD, "SEC_SOURCE_REQUIRED_METHOD_HOLD")
        self.assert_status(role, {"current_native_census_bound": False}, audit.Status.HOLD)
        self.assert_status(role, {"prior_current_graph_bound": False}, audit.Status.HOLD)
        for method in CURRENT_HOLDS:
            forged = [dict(row, status="PASS", complete=True) if row["method"] == method else row for row in rows]
            with self.assertRaises(audit.Refusal):
                self.assert_status(role, {"method_rows": forged}, audit.Status.PASS)
        for method in ("semgrep", "clang-configured"):
            failed = [dict(row, status="FAIL") if row["method"] == method else row for row in rows]
            self.assert_status(role, {"method_rows": failed}, audit.Status.FAIL)
            skipped = [dict(row, status="NOT_APPLICABLE") if row["method"] == method else row for row in rows]
            with self.assertRaises(audit.Refusal):
                self.assert_status(role, {"method_rows": skipped}, audit.Status.PASS)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"event": "PULL_REQUEST"}, audit.Status.PASS)
        with self.assertRaises(audit.Refusal):
            self.assert_status(role, {"method_rows": rows[:-1]}, audit.Status.PASS)

    def test_common_scope_or_rights_incomplete_holds(self):
        for role in EXACT_ROLES:
            for f in ("scope_closed", "evidence_complete", "known_retirement", "method_rights_eligible"):
                self.assert_status(role, {f: False}, audit.Status.HOLD)

    def test_real_mode_and_unknown_role_refused(self):
        ctx = context()
        role = EXACT_ROLES[0]
        body = positive_security_body(ctx, role, METHOD_PIN)
        real = replace(ctx, shadow=replace(ctx.shadow, mode=audit.shadow.Mode.REAL, transaction="real-unassessed"))
        with self.assertRaises(audit.Refusal):
            validate(real, role, body)
        with self.assertRaises(audit.Refusal):
            positive_security_body(real, role, METHOD_PIN)
        with self.assertRaises(audit.Refusal):
            positive_security_body(ctx, "OTHER", METHOD_PIN)
        with self.assertRaises(audit.Refusal):
            validate(ctx, "OTHER", body)


if __name__ == "__main__":
    unittest.main()
