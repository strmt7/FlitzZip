"""Original synthetic Store security sub-receipt validator.

This is the security producer for the shared Store audit contract. It validates
closed, explicitly synthetic evidence only. It never performs or authenticates
a scan, packages or installs software, invokes stock tools, confers rights, or
claims Microsoft Store certification.
"""

from __future__ import annotations

import json

import flitz_store_audit_contract as audit

SCHEMA = "flitz.store-audit-security/1"
SECURITY_ROLES = (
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
PRIVATE_ROLES = frozenset(
    {
        "SEC_DEFENDER_STATIC",
        "SEC_RUNTIME_BEHAVIOR",
        "SEC_SAC",
        "SEC_WACK_TECHNICAL",
        "SEC_RESOURCE_ISOLATION",
    }
)
COMMON_FACTS = (
    "scope_closed",
    "evidence_complete",
    "known_retirement",
    "method_rights_eligible",
)
METHODS = (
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
CURRENT_UNAVAILABLE = frozenset({"codeql-source", "greenbone", "vulnetix-supplier-hold", "deepsource-service-hold"})
WACK_NAMES = (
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
WACK_UWP_NAMES = ("UWP_SUPPORTED_API", "WINRT_METADATA")


def shape(value: object, keys: tuple[str, ...], code: str) -> dict:
    audit.need(type(value) is dict and set(value) == set(keys), code)
    return value


def boolean(value: object) -> bool:
    audit.need(type(value) is bool, "SEC_BOOLEAN")
    return value


def count(value: object, maximum: int = 100000) -> int:
    audit.need(type(value) is int and 0 <= value <= maximum, "SEC_COUNT")
    return value


def enum(value: object, allowed: tuple[str, ...]) -> str:
    audit.need(type(value) is str and value in allowed, "SEC_ENUM")
    return value


def positive(value: object, maximum: int = 100000) -> int:
    n = count(value, maximum)
    audit.need(n > 0, "SEC_COUNT_POSITIVE")
    return n


def bool_fields(facts: dict, keys: tuple[str, ...]) -> tuple[bool, ...]:
    return tuple(boolean(facts[key]) for key in keys)


def strict_pairs(pairs: list) -> dict:
    result: dict = {}
    for key, value in pairs:
        audit.need(type(key) is str and key not in result, "SEC_DUPLICATE_KEY")
        result[key] = value
    return result


def no_number(_raw: str):
    raise audit.Refusal("SEC_NONINTEGER")


def parse_integer(raw: str) -> int:
    audit.need(len(raw) <= 10, "SEC_INTEGER_EXTENT")
    return int(raw)


def decode(raw: bytes) -> dict:
    try:
        value = json.loads(
            raw.decode("ascii", "strict"),
            object_pairs_hook=strict_pairs,
            parse_int=parse_integer,
            parse_float=no_number,
            parse_constant=no_number,
        )
        audit.need(type(value) is dict, "SEC_RECORD_TYPE")
        audit.need(audit.canonical(value) == raw, "SEC_CANONICAL")
    except audit.Refusal:
        raise
    except (UnicodeError, ValueError, TypeError, RecursionError, OverflowError):
        raise audit.Refusal("SEC_RECORD_PARSE") from None
    return value


def check_common(facts: object, fields: tuple[str, ...]) -> tuple[dict, bool]:
    obj = shape(facts, COMMON_FACTS + fields, "SEC_FACT_FIELDS")
    common = bool_fields(obj, COMMON_FACTS)
    return obj, all(common)


def verdict(status: audit.Status, reason: str) -> tuple[audit.Status, str]:
    return status, reason


def fail(reason: str) -> tuple[audit.Status, str]:
    return verdict(audit.Status.FAIL, reason)


def hold(reason: str) -> tuple[audit.Status, str]:
    return verdict(audit.Status.HOLD, reason)


def passed(reason: str) -> tuple[audit.Status, str]:
    return verdict(audit.Status.PASS, reason)


def release_pe(ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    requirements = (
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
    )
    obj, common = check_common(
        facts,
        requirements
        + (
            "pe_roster_count",
            "pe_inspected_count",
            "x86_pe_count",
            "safe_seh_checked_count",
            "safe_seh_all_pass",
            "cet_x64_state",
        ),
    )
    flags = bool_fields(obj, requirements)
    expected = positive(obj["pe_roster_count"], 4096)
    inspected = count(obj["pe_inspected_count"], 4096)
    x86 = count(obj["x86_pe_count"], 4096)
    safe = count(obj["safe_seh_checked_count"], 4096)
    safe_pass = boolean(obj["safe_seh_all_pass"])
    cet = enum(obj["cet_x64_state"], ("VERIFIED", "NOT_APPLICABLE", "UNASSESSED", "FAILED"))
    audit.need(inspected <= expected and x86 <= inspected and safe <= x86, "SEC_PE_COUNTS")
    audit.need(safe == 0 or x86 > 0, "SEC_PE_SAFESEH")
    audit.need(
        (ctx.arch == "X64" and cet != "NOT_APPLICABLE") or (ctx.arch == "ARM64" and cet == "NOT_APPLICABLE"),
        "SEC_PE_CET_PROFILE",
    )
    if not all(flags) or not safe_pass or cet == "FAILED":
        return fail("SEC_PE_HARDENING_DEFECT")
    if not common or inspected != expected or safe != x86 or cet == "UNASSESSED":
        return hold("SEC_PE_COVERAGE_INCOMPLETE")
    return passed("SEC_PE_LOCAL_HARDENING")


def api_privilege(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    obj, common = check_common(
        facts,
        (
            "desktop_components",
            "uwp_components",
            "uwp_api_checked",
            "uwp_appcontainer_checked",
            "privilege_scope_checked",
            "unsupported_api_count",
            "runtime_elevation_count",
            "uiaccess_count",
            "unapproved_settings_change_count",
            "unapproved_external_code_count",
            "registry_service_driver_creations",
        ),
    )
    desktop = positive(obj["desktop_components"], 4096)
    uwp = count(obj["uwp_components"], 4096)
    api = count(obj["uwp_api_checked"], 4096)
    container = count(obj["uwp_appcontainer_checked"], 4096)
    privilege = count(obj["privilege_scope_checked"], 8192)
    audit.need(api <= uwp and container <= uwp and privilege <= desktop + uwp, "SEC_API_COUNTS")
    defects = (
        "unsupported_api_count",
        "runtime_elevation_count",
        "uiaccess_count",
        "unapproved_settings_change_count",
        "unapproved_external_code_count",
        "registry_service_driver_creations",
    )
    bad = tuple(count(obj[k]) for k in defects)
    if any(bad):
        return fail("SEC_API_OR_PRIVILEGE_DEFECT")
    if not common or api != uwp or container != uwp or privilege != desktop + uwp:
        return hold("SEC_API_COVERAGE_INCOMPLETE")
    return passed("SEC_API_LOCAL_PROFILE")


def signatures(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    obj, common = check_common(
        facts,
        (
            "pe_expected",
            "pe_verified",
            "signature_profile",
            "ordinary_policy_valid",
            "chain_time_revocation_checked",
            "private_key_absent",
            "catalog_or_trust_store_mutated",
            "store_signature_claimed",
        ),
    )
    expected = positive(obj["pe_expected"], 4096)
    verified = count(obj["pe_verified"], 4096)
    audit.need(verified <= expected, "SEC_SIGNATURE_COUNTS")
    profile = enum(
        obj["signature_profile"],
        ("PRODUCTION_TRUST", "UNSIGNED_PRE_STORE", "LOCAL_TEST_ONLY", "INVALID", "UNASSESSED"),
    )
    valid, chain, no_key, mutation, store_claim = bool_fields(
        obj,
        (
            "ordinary_policy_valid",
            "chain_time_revocation_checked",
            "private_key_absent",
            "catalog_or_trust_store_mutated",
            "store_signature_claimed",
        ),
    )
    audit.need(not store_claim, "SEC_SERVER_SIGNATURE_CLAIM")
    if not no_key or mutation or profile == "INVALID" or (profile == "PRODUCTION_TRUST" and verified > 0 and not valid):
        return fail("SEC_SIGNATURE_DEFECT")
    if profile != "PRODUCTION_TRUST":
        return hold("SEC_SIGNATURE_NOT_RELEASE_TRUST")
    if not common or verified != expected or not chain:
        return hold("SEC_SIGNATURE_COVERAGE_INCOMPLETE")
    if not valid:
        return fail("SEC_SIGNATURE_DEFECT")
    return passed("SEC_SIGNATURE_LOCAL_TRUST_ONLY")


def driver(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    obj, common = check_common(
        facts,
        (
            "dependency_graph_complete",
            "non_microsoft_driver_count",
            "non_microsoft_ntservice_count",
            "kernel_policy_verified_count",
            "whcp_verified_count",
            "zero_fee_right_count",
            "external_dependency_disclosed",
            "in_app_driver_service_acquisitions",
            "registry_service_driver_creations",
            "driver_install_attempts",
        ),
    )
    graph = boolean(obj["dependency_graph_complete"])
    drivers = count(obj["non_microsoft_driver_count"], 128)
    services = count(obj["non_microsoft_ntservice_count"], 128)
    kernel = count(obj["kernel_policy_verified_count"], 128)
    whcp = count(obj["whcp_verified_count"], 128)
    rights = count(obj["zero_fee_right_count"], 256)
    disclosed = boolean(obj["external_dependency_disclosed"])
    acquisition = count(obj["in_app_driver_service_acquisitions"])
    registry = count(obj["registry_service_driver_creations"])
    installs = count(obj["driver_install_attempts"])
    audit.need(kernel <= drivers and whcp <= drivers and rights <= drivers + services, "SEC_DRIVER_COUNTS")
    if acquisition or registry or installs:
        return fail("SEC_DRIVER_ACQUISITION_OR_REGISTRATION")
    if not common or not graph:
        return hold("SEC_DRIVER_GRAPH_UNASSESSED")
    if drivers + services == 0:
        audit.need(kernel == whcp == rights == 0 and not disclosed, "SEC_DRIVER_FALSE_DISCLOSURE")
        return verdict(audit.Status.NOT_APPLICABLE, "SEC_DRIVER_PROVEN_NO_EXTERNAL_DEPENDENCY")
    if not disclosed or kernel != drivers or whcp != drivers or rights != drivers + services:
        return hold("SEC_DRIVER_RIGHTS_OR_WHCP_UNASSESSED")
    # Even an independently qualified existing driver is not a Store exception.
    return hold("SEC_DRIVER_STORE_EXCEPTION_UNOBSERVED")


def defender(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    numbers = (
        "scope_expected",
        "scope_scanned",
        "exclusion_checked",
        "excluded_count",
        "event_1000_count",
        "event_1001_count",
        "event_1002_count",
        "detection_count",
        "remediation_count",
        "engine_or_scan_errors",
        "sample_submissions",
    )
    flags = (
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
    )
    obj, common = check_common(facts, numbers + flags + ("exit_code",))
    vals = {k: count(obj[k]) for k in numbers}
    expected = positive(vals["scope_expected"])
    audit.need(
        vals["scope_scanned"] <= expected
        and vals["exclusion_checked"] <= expected
        and vals["excluded_count"] <= vals["exclusion_checked"],
        "SEC_DEFENDER_SCOPE",
    )
    bits = dict(zip(flags, bool_fields(obj, flags), strict=True))
    exit_code = enum(obj["exit_code"], ("NATURAL_0", "NATURAL_2", "OTHER", "UNKNOWN"))
    # Exit 0 is also documented for malware found and successfully remediated.
    if vals["detection_count"] or vals["remediation_count"]:
        return fail("SEC_DEFENDER_DETECTED_OR_REMEDIATED")
    if vals["sample_submissions"] or not bits["protective_settings_unchanged"]:
        return fail("SEC_DEFENDER_PRIVACY_OR_PROTECTION")
    if (
        not common
        or not all(bits.values())
        or vals["scope_scanned"] != expected
        or vals["exclusion_checked"] != expected
        or vals["excluded_count"]
        or vals["event_1000_count"] != 1
        or vals["event_1001_count"] != 1
        or vals["event_1002_count"]
        or vals["engine_or_scan_errors"]
        or exit_code != "NATURAL_0"
    ):
        return hold("SEC_DEFENDER_SCAN_UNASSESSED")
    return passed("SEC_DEFENDER_LOCAL_NO_DETECTION")


def runtime_behavior(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    flags = (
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
    )
    digests = (
        "user_data_before_sha256",
        "user_data_after_uninstall_sha256",
        "user_data_after_reinstall_sha256",
        "free_export_expected_sha256",
        "free_export_actual_sha256",
    )
    obj, common = check_common(facts, flags + digests + ("scenario_expected", "scenario_completed", "user_data_roles"))
    bits = bool_fields(obj, flags)
    hashes = tuple(audit.digest(obj[k], "SEC_RUNTIME_DIGEST") for k in digests)
    expected = positive(obj["scenario_expected"], 4096)
    completed = count(obj["scenario_completed"], 4096)
    positive(obj["user_data_roles"], 4096)
    audit.need(completed <= expected, "SEC_RUNTIME_COUNTS")
    if not all(bits) or not (hashes[0] == hashes[1] == hashes[2]) or hashes[3] != hashes[4]:
        return fail("SEC_RUNTIME_CONSENT_OR_RECOVERY_DEFECT")
    if not common or completed != expected:
        return hold("SEC_RUNTIME_COVERAGE_INCOMPLETE")
    return passed("SEC_RUNTIME_LOCAL_LIFECYCLE")


def sac(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    obj, common = check_common(
        facts,
        (
            "mode_before",
            "mode_after",
            "event_range_complete",
            "codeintegrity_3076_count",
            "codeintegrity_3077_count",
            "scenario_expected",
            "scenario_completed",
            "all_loaded_roles_observed",
            "no_policy_or_bypass_change",
            "approved_reputation_scope",
        ),
    )
    modes = ("ON", "OFF", "EVALUATION", "UNKNOWN")
    mode1 = enum(obj["mode_before"], modes)
    mode2 = enum(obj["mode_after"], modes)
    log, loaded, protected, scope = bool_fields(
        obj,
        (
            "event_range_complete",
            "all_loaded_roles_observed",
            "no_policy_or_bypass_change",
            "approved_reputation_scope",
        ),
    )
    audit_events = count(obj["codeintegrity_3076_count"])
    blocks = count(obj["codeintegrity_3077_count"])
    expected = positive(obj["scenario_expected"], 4096)
    completed = count(obj["scenario_completed"], 4096)
    audit.need(completed <= expected, "SEC_SAC_COUNTS")
    if blocks or not protected:
        return fail("SEC_SAC_BLOCK_OR_POLICY_CHANGE")
    if (
        not common
        or mode1 != "ON"
        or mode2 != "ON"
        or not log
        or not loaded
        or not scope
        or audit_events
        or completed != expected
    ):
        return hold("SEC_SAC_ON_UNASSESSED")
    return passed("SEC_SAC_LOCAL_ON_SCENARIOS")


WACK_HOST_SCHEMA = "flitz.store-audit-wack-synthetic-host/1"
WACK_HOST_FLAGS = (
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
)
WACK_HOST_FIELDS = (
    "host_schema",
    "observed_os_profile",
    "host_profile_sha256",
    "sdk_profile_sha256",
    "wack_tool_sha256",
    "package_sha256",
    *WACK_HOST_FLAGS,
)


def wack(ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    prior_fields = (
        "profile",
        "uwp_component_count",
        "actual_test_rows",
        "required_catalog_bound",
        "optional_warning_count",
        "optional_warnings_reviewed",
        "registry_service_driver_creations",
        "known_clean_test_session",
        "no_policy_settings_or_submission",
    )
    legacy = type(facts) is dict and set(facts) == set(COMMON_FACTS + prior_fields)
    obj, common = check_common(facts, prior_fields if legacy else prior_fields + WACK_HOST_FIELDS)
    profile = enum(obj["profile"], ("DESKTOP_BRIDGE", "DESKTOP_BRIDGE_WITH_UWP"))
    uwp = count(obj["uwp_component_count"], 4096)
    audit.need((profile == "DESKTOP_BRIDGE") == (uwp == 0), "SEC_WACK_PROFILE")
    expected = WACK_NAMES + (WACK_UWP_NAMES if uwp else ())
    rows = obj["actual_test_rows"]
    audit.need(type(rows) is list and len(rows) == len(expected), "SEC_WACK_TEST_ROSTER")
    results = []
    for row, name in zip(rows, expected, strict=True):
        shape(row, ("name", "state"), "SEC_WACK_TEST_FIELDS")
        audit.need(type(row["name"]) is str and row["name"] == name, "SEC_WACK_TEST_ROSTER")
        results.append(enum(row["state"], ("PASS", "FAIL", "HOLD", "UNASSESSED")))
    catalogue, optional_review, session, protected = bool_fields(
        obj,
        (
            "required_catalog_bound",
            "optional_warnings_reviewed",
            "known_clean_test_session",
            "no_policy_settings_or_submission",
        ),
    )
    warnings = count(obj["optional_warning_count"], 128)
    registry = count(obj["registry_service_driver_creations"])
    if "FAIL" in results or registry or not protected:
        return fail("SEC_WACK_POLICY_OR_TEST_DEFECT")
    # Legacy synthetic WACK records can report a defect, but the general
    # clean-session boolean alone cannot qualify even a synthetic host.
    if legacy:
        return hold("SEC_WACK_EXPLICIT_HOST_FACTS_ABSENT")
    audit.need(
        obj["host_schema"] == WACK_HOST_SCHEMA
        and type(obj["observed_os_profile"]) is str
        and obj["observed_os_profile"] == ctx.os_profile,
        "SEC_WACK_HOST_CONTEXT",
    )
    if ctx.shadow.phase is audit.shadow.Phase.PREPACK:
        # A typed PREPACK body can only bind the exact unproduced sentinel.
        # The outer phase gate still returns SEC_ARTIFACT_UNPRODUCED HOLD
        # on any nonfailure. Never substitute a fictitious package digest.
        audit.need(
            type(obj["package_sha256"]) is str and obj["package_sha256"] == ctx.artifact_sha256 == "UNPRODUCED",
            "SEC_WACK_PREPACK_ARTIFACT",
        )
    else:
        audit.need(
            audit.digest(obj["package_sha256"], "SEC_WACK_PACKAGE_DIGEST") == ctx.artifact_sha256,
            "SEC_WACK_HOST_CONTEXT",
        )
    # The producer's fixed synthetic digests are bound by the held evidence
    # envelope. They are not authentication of a real machine or SDK.
    for field in ("host_profile_sha256", "sdk_profile_sha256", "wack_tool_sha256"):
        audit.digest(obj[field], "SEC_WACK_STOCK_DIGEST")
    host = bool_fields(obj, WACK_HOST_FLAGS)
    if not obj["no_owner_or_trust_mutation"]:
        return fail("SEC_WACK_OWNER_OR_TRUST_MUTATION")
    if not all(host):
        return hold("SEC_WACK_HOST_PRECONDITIONS_INCOMPLETE")
    if (
        not common
        or not catalogue
        or not session
        or (warnings and not optional_review)
        or any(item != "PASS" for item in results)
    ):
        return hold("SEC_WACK_LOCAL_REPORT_INCOMPLETE")
    return passed("SEC_WACK_LOCAL_INFORMATIONAL_ONLY")


def resource_isolation(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    flags = (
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
    )
    obj, common = check_common(facts, flags + ("test_expected", "test_completed"))
    bits = bool_fields(obj, flags)
    expected = positive(obj["test_expected"])
    completed = count(obj["test_completed"])
    audit.need(completed <= expected, "SEC_RESOURCE_COUNTS")
    if not all(bits):
        return fail("SEC_RESOURCE_OR_RECOVERY_DEFECT")
    if not common or completed != expected:
        return hold("SEC_RESOURCE_COVERAGE_INCOMPLETE")
    return passed("SEC_RESOURCE_LOCAL_SAFETY")


def source_coverage(_ctx: audit.AuditContext, facts: object) -> tuple[audit.Status, str]:
    obj, common = check_common(
        facts, ("event", "current_native_census_bound", "prior_current_graph_bound", "method_rows")
    )
    event = enum(obj["event"], ("MAIN_PUSH", "PULL_REQUEST", "SCHEDULED", "MANUAL"))
    census, graph = bool_fields(obj, ("current_native_census_bound", "prior_current_graph_bound"))
    rows = obj["method_rows"]
    audit.need(type(rows) is list and len(rows) == len(METHODS), "SEC_SOURCE_METHOD_ROSTER")
    statuses = []
    for row, method in zip(rows, METHODS, strict=True):
        shape(row, ("method", "status", "complete"), "SEC_SOURCE_METHOD_FIELDS")
        audit.need(type(row["method"]) is str and row["method"] == method, "SEC_SOURCE_METHOD_ROSTER")
        status = enum(row["status"], ("PASS", "FAIL", "HOLD", "UNASSESSED", "NOT_APPLICABLE"))
        done = boolean(row["complete"])
        if status == "PASS":
            audit.need(done and method not in CURRENT_UNAVAILABLE, "SEC_SOURCE_UNSUPPORTED_PASS")
        elif status == "NOT_APPLICABLE":
            audit.need(method == "dependency-review" and event != "PULL_REQUEST" and done, "SEC_SOURCE_NA")
        if method in CURRENT_UNAVAILABLE:
            audit.need(status in ("HOLD", "UNASSESSED", "FAIL"), "SEC_SOURCE_REQUIRED_HOLD")
        statuses.append(status)
    if "FAIL" in statuses:
        return fail("SEC_SOURCE_METHOD_DEFECT")
    if not common or not census or not graph:
        return hold("SEC_SOURCE_COVERAGE_INCOMPLETE")
    if any(item not in ("PASS", "NOT_APPLICABLE") for item in statuses):
        return hold("SEC_SOURCE_REQUIRED_METHOD_HOLD")
    # The current explicit unavailable methods mean this branch is unreachable
    # until a separately reviewed, versioned eligibility policy changes.
    return passed("SEC_SOURCE_LOCAL_METHOD_SCOPE")


VALIDATORS = {
    "SEC_RELEASE_PE": release_pe,
    "SEC_API_PRIVILEGE": api_privilege,
    "SEC_SIGNATURE": signatures,
    "SEC_DRIVER": driver,
    "SEC_DEFENDER_STATIC": defender,
    "SEC_RUNTIME_BEHAVIOR": runtime_behavior,
    "SEC_SAC": sac,
    "SEC_WACK_TECHNICAL": wack,
    "SEC_RESOURCE_ISOLATION": resource_isolation,
    "SEC_SOURCE_COVERAGE": source_coverage,
}


def validate_security(
    ctx: audit.AuditContext, pin: audit.EvidencePin, entry: audit.EvidenceBody
) -> audit.EvidenceDecision:
    # Contract rejects real mode and verifies the externally supplied role/body
    # pin before any parsing. Synthetic evidence is not an actual observation.
    audit.check_evidence(ctx, pin, entry)
    audit.need(pin.role in SECURITY_ROLES, "SEC_ROLE")
    obj = shape(
        decode(entry.raw),
        ("schema", "role", "context_sha256", "method_sha256", "observation", "facts"),
        "SEC_RECORD_FIELDS",
    )
    audit.need(type(obj["schema"]) is str and obj["schema"] == SCHEMA, "SEC_RECORD_SCHEMA")
    audit.need(type(obj["role"]) is str and obj["role"] == pin.role, "SEC_RECORD_ROLE")
    ch = audit.context_sha256(ctx)
    audit.need(audit.digest(obj["context_sha256"], "SEC_CONTEXT") == ch, "SEC_CONTEXT")
    audit.need(audit.digest(obj["method_sha256"], "SEC_METHOD") == pin.method_sha256, "SEC_METHOD")
    observed = enum(obj["observation"], ("COMPLETE", "NOT_RUN", "UNASSESSED", "INCOMPLETE"))
    if observed == "COMPLETE":
        status, reason = VALIDATORS[pin.role](ctx, obj["facts"])
        if (
            status is not audit.Status.FAIL
            and pin.role != "SEC_SOURCE_COVERAGE"
            and ctx.shadow.phase is audit.shadow.Phase.PREPACK
        ):
            status, reason = hold("SEC_ARTIFACT_UNPRODUCED")
        elif (
            status is not audit.Status.FAIL
            and pin.role in PRIVATE_ROLES
            and ctx.shadow.phase is not audit.shadow.Phase.PRIVATE_TEST
        ):
            status, reason = hold("SEC_PRIVATE_TEST_REQUIRED")
    else:
        shape(obj["facts"], (), "SEC_NO_UNOBSERVED_FACTS")
        status, reason = (
            verdict(audit.Status.UNASSESSED, "SEC_UNASSESSED")
            if observed == "UNASSESSED"
            else hold("SEC_NOT_RUN" if observed == "NOT_RUN" else "SEC_EVIDENCE_INCOMPLETE")
        )
    decision = audit.EvidenceDecision(pin.role, status, reason, ch, pin.method_sha256, pin.sha256)
    audit.check_decision(ctx, pin, decision)
    return decision
