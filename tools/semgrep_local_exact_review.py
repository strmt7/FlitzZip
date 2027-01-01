"""Exact local Semgrep locator review contract; never GitHub alert dismissal.

Source-only candidate. A local locator identity is not a GitHub alert ID.
The reviewed historical receipt supplies provenance, never a future scan result.
"""

import hashlib
import json
import re

from tools.scanner_hosted_review import review_path

HISTORICAL_SCHEMA = "flitz.semgrep-local-exact-reviews/1"
PRIOR_SCHEMA = "flitz.semgrep-local-exact-reviews/2"
SCHEMA = "flitz.semgrep-local-exact-reviews/3"
LOCATOR_SCHEMA = "flitz.semgrep-local-locator/1"
REPOSITORY = "strmt7/FlitzZip"
TOOL = "Semgrep OSS"
VERSION = "1.185.0"
CATEGORY = "semgrep"
RULE = "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1"
OBSERVED_COMMIT = "85abc07261283b70ca3ffe606e427fdae9bc7eb8"
OBSERVED_RECEIPT_SHA256 = "b503604cd8daf49271c256f9c50cab94888f4943e89bc75fff864d2e1f46bebc"
OBSERVED_JOB = 163295771901
# Exact historical policy bytes and separately observed current raw relation.
HISTORICAL_POLICY_BYTES = 86125
HISTORICAL_POLICY_SHA256 = "e8dd70dea4314eaba521c82157d97a208a8843775a8dfb850752e744a7d13072"
CURRENT_OBSERVATION = {
    "commit": "c71e1983cf920f94fdaedce31c9d8095204f0658",
    "run": 52898334425,
    "job": 163766757994,
    "count": 9,
    "locator_sha256": "c559c87b4ba545c0bd68aae3e078f1458ff86326c303b1a75f3dab24e85326c9",
    "safe_log_sha256": "70f4a0a50958ac35fc45560575bdf571291f595a31dc8233082f47e466d37272",
    "safe_log_extent": 185350,
    "scanner_result": "COMPLETE_RAW_LOCATORS",
    "prior_local_gate_result": "REFUSED",
}
RETIRED_LOCAL_ID = "c6af7867ac061926e51bb9c05f427d4380ded774ef1f6a1cc0d098d7ff888125"
RETIRED_KEY = (RULE, "tools/ci/flitzzip_lean_real_workload_fixture.py", 145, 10, 145, 76)
REPLACED_LOCAL_ID = "644920a6cb17a8ae14ac37541817000e9f8c1e64d2dbfd07d533be59c2f0ab3b"
REPLACED_KEY = (RULE, "tools/ci/flitzzip_lean_real_workload_fixture.py", 80, 35, 80, 85)
REPLACEMENT_SOURCE_SHA256 = "168609daf2b5198437a7faaba8a6fbb1dcb622c434091ac5bf22225ac8975d7e"
REPLACEMENT_LOCAL_ID = "1a8cf21b968680658fc2287bb1aa0565027fab6f6ca16bcc16c6a769b91189e2"
# Forward observation is exact current raw locator metadata; no raw log is retained.
PRIOR_POLICY_BYTES = 165678
PRIOR_POLICY_SHA256 = "8c30cb72cf311c01a33f352862957ed93da5f301bf1d4fb45bd6bebac6745138"
FORWARD_OBSERVATION = {
    "commit": "880bfa6ec6fb77cbc3df3b808ff7289f6896c8a2",
    "run": 53080343599,
    "job": 164368367478,
    "count": 9,
    "locator_bytes": 2033,
    "locator_sha256": "031d83b4cf7e3b7f22b2530a62dfc87d74de5199a64f7c4ff32c7c65beb5119d",
    "scanner_result": "COMPLETE_RAW_LOCATORS",
    "prior_local_gate_result": "REFUSED",
    "coverage_result": "SUCCESS",
    "sarif_result": "SUCCESS",
}
# old local ID, new local ID, exact current coordinates, current source SHA256.
FORWARD_REPLACEMENTS = (
    (
        "0ee6a18db5c2280a1a260fc8a758ae9ea1d3c0ed0a501edc36a155450eb69c15",
        "d276985bef91f23f3a9752ab88e843011634ad73390ac2a568480ff1e73757bc",
        1395,
        9,
        1395,
        58,
        "0f1e2ba5016e3930902d1b85e94d89100d491adf921e1d7056c6bd70f4555bba",
    ),
    (
        "740ba958e2c0ffdbe377b99eb1d90458e7b9b02ddf35a0c1806a7e8643569c66",
        "42dfc573f239bdcb5dd0170dd0aaefc01ace01843ff52a3cb7dca8d1ee90b2cb",
        2167,
        14,
        2167,
        55,
        "2989e55664782f6823d931458ba1958a107acea905fa4074bb7564b560021769",
    ),
    (
        "b44fd64552364a1a66a7d59f8e51241e980c8a85c4058e95e6322f71e239a8bd",
        "84b30d5143c3390e6c4ad3938ef63b2ee139ff2db00c5556fe2d6c5916d76fdf",
        449,
        38,
        449,
        73,
        "6c3596069834323d0efa0fa8de23a1aa2df74adfe86526ea17e0258eaae82ef3",
    ),
    (
        "d85e21d213c357a41bcd066154ea4c86b383afcdde75dcf4d377a68fc77a0c32",
        "9bbcfed601cd2e1adcb9b9c752822504a966d83b9fb23a0c294ba3a9ab75114b",
        340,
        9,
        340,
        51,
        "ebecc7b9fbdf1a283bad885a0a3ef79011cae01a4422a7ee82318efe308a060b",
    ),
)
POLICY_PATH = ".github/scanner-local-exact-reviews.json"
EVIDENCE = "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md"
MAX_POLICY = 1024**2
MAX_CONTEXT = 32 * 1024**2
MAX_FILE = 2 * 1024**2
# Exact actual observed scope and current source witness; context roster is
# prospective source-only pending final current independent caller-context peer.
OBSERVED = (
    (
        "0ee6a18db5c2280a1a260fc8a758ae9ea1d3c0ed0a501edc36a155450eb69c15",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/flitz_clean_shipping_closure.py",
        1395,
        9,
        1395,
        58,
        "43e3be509377ae6d4eae8771a81733b1a5bd17cb47238ad01eb39a02b843cb57",
        None,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/flitz-store-preflight.yml",
            ".github/workflows/security-code-scanning.yml",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitz_clean_shipping_closure.py",
            "tools/ci/flitz_security_route.py",
            "tools/ci/flitz_store_audit_matrix.json",
            "tools/ci/flitz_store_audit_policy.py",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/flitz_store_preflight_native_route.py",
            "tools/ci/test_flitz_clean_shipping_closure.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight_native_route.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "b44fd64552364a1a66a7d59f8e51241e980c8a85c4058e95e6322f71e239a8bd",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/flitz_store_preflight.py",
        449,
        38,
        449,
        73,
        "b763f8a4ce3315ced518fc7458a0b319e3888300f0df81e446bde9e6b1b9f576",
        18973,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/flitz-store-preflight.yml",
            ".github/workflows/security-code-scanning.yml",
            "docs/security-reviews/semgrep-native-git-sha1-compatibility.md",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitz_clean_shipping_closure.py",
            "tools/ci/flitz_configured_route_adapter.py",
            "tools/ci/flitz_private_store_evidence.py",
            "tools/ci/flitz_security_coverage.py",
            "tools/ci/flitz_security_current_receipt.py",
            "tools/ci/flitz_security_event_route.py",
            "tools/ci/flitz_security_route.py",
            "tools/ci/flitz_store_audit_contract.py",
            "tools/ci/flitz_store_audit_matrix.json",
            "tools/ci/flitz_store_audit_policy.py",
            "tools/ci/flitz_store_audit_security.py",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/flitz_store_preflight_native_route.py",
            "tools/ci/flitz_store_ui_selector.py",
            "tools/ci/test_flitz_clean_shipping_closure.py",
            "tools/ci/test_flitz_configured_route_adapter.py",
            "tools/ci/test_flitz_private_store_evidence.py",
            "tools/ci/test_flitz_security_current_receipt.py",
            "tools/ci/test_flitz_security_event_route.py",
            "tools/ci/test_flitz_security_route.py",
            "tools/ci/test_flitz_store_audit_policy.py",
            "tools/ci/test_flitz_store_audit_security.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight_native_route.py",
            "tools/ci/test_flitz_store_ui_selector.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "fa6d135e3c7f267332658a682503d29c298e394c6db47a588dcbedbece65839a",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/flitzzip_clean_user_root_hosted.py",
        946,
        38,
        946,
        80,
        "835b087f5d351e42ecee49a5550714b0a5965976a60880345072fcaf490fc924",
        None,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/flitzzip-clean-user-root-hosted-engineering.yml",
            ".github/workflows/security-code-scanning.yml",
            "clean_product_user_root/CMakeLists.txt",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitzzip_clean_user_root_hosted.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_clean_user_root_graph_contract.py",
            "tools/test_clean_win32_readonly_graph_contract.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "644920a6cb17a8ae14ac37541817000e9f8c1e64d2dbfd07d533be59c2f0ab3b",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/flitzzip_lean_real_workload_fixture.py",
        80,
        35,
        80,
        85,
        "83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055",
        None,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/security-code-scanning.yml",
            ".github/workflows/windows-ci.yml",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitzzip_lean_real_workload_fixture.py",
            "tools/ci/flitzzip_lean_real_workload_hosted.ps1",
            "tools/ci/flitzzip_lean_real_workload_manifest.json",
            "tools/ci/flitzzip_lean_t2_workload_fixture.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "c6af7867ac061926e51bb9c05f427d4380ded774ef1f6a1cc0d098d7ff888125",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/flitzzip_lean_real_workload_fixture.py",
        145,
        10,
        145,
        76,
        "83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055",
        None,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/security-code-scanning.yml",
            ".github/workflows/windows-ci.yml",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitzzip_lean_real_workload_fixture.py",
            "tools/ci/flitzzip_lean_real_workload_hosted.ps1",
            "tools/ci/flitzzip_lean_real_workload_manifest.json",
            "tools/ci/flitzzip_lean_t2_workload_fixture.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "740ba958e2c0ffdbe377b99eb1d90458e7b9b02ddf35a0c1806a7e8643569c66",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/test_flitz_clean_shipping_closure.py",
        2167,
        14,
        2167,
        55,
        "7c4e2a1a452882c3e039e7a86f6a5052f9ee27473cf1dd6caa5c37f9203cb465",
        None,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/flitz-store-preflight.yml",
            ".github/workflows/security-code-scanning.yml",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitz_clean_shipping_closure.py",
            "tools/ci/flitz_security_route.py",
            "tools/ci/flitz_store_audit_matrix.json",
            "tools/ci/flitz_store_audit_policy.py",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/flitz_store_preflight_native_route.py",
            "tools/ci/test_flitz_clean_shipping_closure.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight_native_route.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "d85e21d213c357a41bcd066154ea4c86b383afcdde75dcf4d377a68fc77a0c32",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/ci/test_flitz_store_preflight_hosted.py",
        335,
        9,
        335,
        51,
        "ea46ce9ab849a324eeff77a7024d8683105296d7bfe28e8e5762d12621f203ba",
        None,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/flitz-store-preflight.yml",
            ".github/workflows/security-code-scanning.yml",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/ci/flitz_clean_shipping_closure.py",
            "tools/ci/flitz_security_route.py",
            "tools/ci/flitz_store_audit_matrix.json",
            "tools/ci/flitz_store_audit_policy.py",
            "tools/ci/flitz_store_preflight.py",
            "tools/ci/flitz_store_preflight_hosted.py",
            "tools/ci/flitz_store_preflight_native_route.py",
            "tools/ci/test_flitz_clean_shipping_closure.py",
            "tools/ci/test_flitz_store_preflight.py",
            "tools/ci/test_flitz_store_preflight_hosted.py",
            "tools/ci/test_flitz_store_preflight_native_route.py",
            "tools/executable_path.py",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "f20efc15589537a5a657c6be66a007d8d39f62dca3ef3d02c97c6d2ef4d310a3",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/flitz_semgrep_private_wheel_body_parent.py",
        491,
        12,
        491,
        103,
        "3bf3f40f4e55a1447afba0cfa34ef08438b8ffc417f869386a89c0f42b58ed66",
        18983,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/requirements/semgrep-security3-upstream-LICENSE.txt",
            ".github/workflows/component-contracts.yml",
            ".github/workflows/security-code-scanning.yml",
            "docs/security-reviews/semgrep-native-git-sha1-compatibility.md",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/executable_path.py",
            "tools/flitz_private_held_source_loader.py",
            "tools/flitz_semgrep_private_wheel_body_child.py",
            "tools/flitz_semgrep_private_wheel_body_parent.py",
            "tools/flitz_semgrep_private_wheel_inventory.py",
            "tools/flitz_semgrep_private_wheel_stock.py",
            "tools/flitzzip_verification.psm1",
            "tools/native_build_provenance.py",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_active_wcmatch_bootstrap.py",
            "tools/semgrep_active_wcmatch_held.py",
            "tools/semgrep_active_wcmatch_qualification.py",
            "tools/semgrep_active_wcmatch_qualification_pure_tests.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test_flitz_private_held_source_loader.py",
            "tools/test_flitz_semgrep_private_wheel_inventory.py",
            "tools/test_flitz_semgrep_private_wheel_stock.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
        ),
    ),
    (
        "4898234abe5292116477604ee6cfc52441e9c8c9ecbb6c723e3b89d34d92a070",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/lz4_git_source_receipt.py",
        175,
        12,
        175,
        85,
        "77b018c2f0dc24bba8a1c5713522544f0f8f7ac78e2f8f79f5b9fb535eee69ff",
        18976,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/component-contracts.yml",
            ".github/workflows/cpu-package-validation.yml",
            ".github/workflows/rocm-qualification.yml",
            ".github/workflows/security-code-scanning.yml",
            ".github/workflows/windows-ci.yml",
            "docs/security-reviews/lz4-current-validation.md",
            "docs/security-reviews/semgrep-native-git-sha1-compatibility.md",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/build.ps1",
            "tools/executable_path.py",
            "tools/flitzzip_verification.psm1",
            "tools/json_input.py",
            "tools/lz4_git_source_receipt.py",
            "tools/native_build_provenance.py",
            "tools/native_build_receipt.py",
            "tools/native_test_selection.ps1",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test.ps1",
            "tools/test_lz4_git_source_receipt.py",
            "tools/test_native_build_provenance.py",
            "tools/test_native_build_receipt.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
            "tools/vendor_imports.py",
        ),
    ),
    (
        "36660a73226a17f143a009af23d6a1af55fbb980b7ff8862cc379ceda2e760d2",
        "python.lang.security.insecure-hash-algorithms.insecure-hash-algorithm-sha1",
        "tools/test_lz4_git_source_receipt.py",
        21,
        12,
        23,
        6,
        "5096c6e4889b80cc99cb4b8348c11b02321ed4c366e915a3c86f31d0b35dc0d6",
        18977,
        (
            ".github/requirements/requirements-contracts.txt",
            ".github/requirements/requirements-semgrep-linux.in",
            ".github/requirements/requirements-semgrep-linux.txt",
            ".github/requirements/semgrep-distribution.json",
            ".github/workflows/component-contracts.yml",
            ".github/workflows/cpu-package-validation.yml",
            ".github/workflows/rocm-qualification.yml",
            ".github/workflows/security-code-scanning.yml",
            ".github/workflows/windows-ci.yml",
            "docs/security-reviews/lz4-current-validation.md",
            "docs/security-reviews/semgrep-native-git-sha1-compatibility.md",
            "docs/security-reviews/semgrep-native-git-sha1-local-exact-2026-12-30.md",
            "tools/build.ps1",
            "tools/executable_path.py",
            "tools/flitzzip_verification.psm1",
            "tools/json_input.py",
            "tools/lz4_git_source_receipt.py",
            "tools/native_build_provenance.py",
            "tools/native_build_receipt.py",
            "tools/native_test_selection.ps1",
            "tools/python_wheel.py",
            "tools/scanner_dependency_snapshot.py",
            "tools/scanner_hosted_review.py",
            "tools/scanner_requirements.py",
            "tools/semgrep_coverage.py",
            "tools/semgrep_distribution.py",
            "tools/semgrep_findings.py",
            "tools/semgrep_local_exact_review.py",
            "tools/test.ps1",
            "tools/test_lz4_git_source_receipt.py",
            "tools/test_native_build_provenance.py",
            "tools/test_native_build_receipt.py",
            "tools/test_python_wheel.py",
            "tools/test_scanner_dependency_snapshot.py",
            "tools/test_scanner_hosted_review.py",
            "tools/test_semgrep_coverage.py",
            "tools/test_semgrep_distribution.py",
            "tools/test_semgrep_findings.py",
            "tools/test_semgrep_installation.py",
            "tools/test_semgrep_local_exact_review.py",
            "tools/test_semgrep_runtime.py",
            "tools/vendor_imports.py",
        ),
    ),
)


def need(ok):
    if ok is not True:
        raise ValueError("Semgrep local exact locator review refused")


def canonical(value):
    return json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def strong(raw):
    return hashlib.sha256(raw).hexdigest()


def hexid(v, width):
    return type(v) is str and re.fullmatch(r"[a-f0-9]{" + str(width) + "}", v) is not None


def unique(rows):
    out = {}
    for k, v in rows:
        need(type(k) is str and k not in out)
        out[k] = v
    return out


def reject(_):
    raise ValueError("Semgrep local exact locator review refused")


def local_id(key, source_sha256):
    need(
        type(key) is tuple
        and len(key) == 6
        and key[0] == RULE
        and type(key[1]) is str
        and all(type(v) is int and 1 <= v <= 10**7 for v in key[2:])
        and key[2:4] <= key[4:6]
        and hexid(source_sha256, 64)
    )
    review_path(key[1])
    return strong(canonical([LOCATOR_SCHEMA, REPOSITORY, TOOL, VERSION, CATEGORY, *key, source_sha256]))


def observed_rows():
    result = {}
    for ident, rule, path, sl, sc, el, ec, source, legacy, paths in OBSERVED:
        key = (rule, path, sl, sc, el, ec)
        need(
            local_id(key, source) == ident
            and ident not in result
            and type(paths) is tuple
            and len(paths) <= 64
            and tuple(sorted(set(paths))) == paths
            and path in paths
            and EVIDENCE in paths
            and POLICY_PATH not in paths
        )
        result[ident] = (key, source, legacy, paths)
    need(
        len(result) == 10
        and len({v[0] for v in result.values()}) == 10
        and sum(v[2] is not None for v in result.values()) == 4
    )
    return result


def prior_active_rows():
    """Derive the exact nine keys of the preserved prior policy only."""
    history = observed_rows()
    need(RETIRED_LOCAL_ID != REPLACED_LOCAL_ID and RETIRED_LOCAL_ID in history and REPLACED_LOCAL_ID in history)
    retired = history[RETIRED_LOCAL_ID]
    replaced = history[REPLACED_LOCAL_ID]
    need(retired[0] == RETIRED_KEY and retired[2] is None and replaced[0] == REPLACED_KEY and replaced[2] is None)
    need(
        replaced[1] != REPLACEMENT_SOURCE_SHA256
        and local_id(REPLACED_KEY, REPLACEMENT_SOURCE_SHA256) == REPLACEMENT_LOCAL_ID
        and REPLACEMENT_LOCAL_ID not in history
    )
    result = {k: v for k, v in history.items() if k not in (RETIRED_LOCAL_ID, REPLACED_LOCAL_ID)}
    result[REPLACEMENT_LOCAL_ID] = (REPLACED_KEY, REPLACEMENT_SOURCE_SHA256, replaced[2], replaced[3])
    need(
        len(result) == 9
        and len({v[0] for v in result.values()}) == 9
        and RETIRED_KEY not in {v[0] for v in result.values()}
        and sum(v[2] is not None for v in result.values()) == 4
    )
    return result


def forward_relation():
    """Only exact four reviewed source transitions from the frozen prior relation."""
    prior = prior_active_rows()
    result = dict(prior)
    retired_keys = set()
    need(type(FORWARD_REPLACEMENTS) is tuple and len(FORWARD_REPLACEMENTS) == 4)
    old_ids = [r[0] for r in FORWARD_REPLACEMENTS]
    need(old_ids == sorted(set(old_ids)))
    for old_id, new_id, sl, sc, el, ec, source in FORWARD_REPLACEMENTS:
        need(old_id in prior and old_id in result and new_id not in prior and new_id not in result)
        key, old_source, legacy, paths = result.pop(old_id)
        new_key = (*key[:2], sl, sc, el, ec)
        need(source != old_source and local_id(new_key, source) == new_id)
        # A numbered historical association remains explanatory at its exact old key.
        need(new_key == key or legacy is None)
        if new_key != key:
            retired_keys.add(key)
        result[new_id] = (new_key, source, legacy, paths)
    need(len(result) == 9 and len({v[0] for v in result.values()}) == 9)
    need(not retired_keys.intersection(v[0] for v in result.values()))
    need(sum(v[2] is not None for v in result.values()) == 4)
    return result, retired_keys


def active_rows():
    return forward_relation()[0]


def forward_retired_keys():
    return forward_relation()[1]


ROW_FIELDS = {
    "id",
    "rule",
    "path",
    "start_line",
    "start_column",
    "end_line",
    "end_column",
    "source_sha256",
    "historical_ledger_id",
    "context_paths",
    "context_pins",
    "context_sha256",
    "reason",
    "evidence",
}


def key_of(row):
    return tuple(row[k] for k in ("rule", "path", "start_line", "start_column", "end_line", "end_column"))


def read_historical_policy(raw):
    """Validate historical grammar only; never use its rows for current admission."""
    need(type(raw) is bytes and 0 < len(raw) <= MAX_POLICY)
    try:
        value = json.loads(raw.decode("ascii"), object_pairs_hook=unique, parse_float=reject, parse_constant=reject)
    except (ValueError, UnicodeError, RecursionError):
        raise ValueError("Semgrep local exact locator review refused") from None
    need(
        type(value) is dict
        and set(value) == {"schema", "repository", "tool", "version", "category", "observed", "rows"}
        and canonical(value) + b"\n" == raw
        and value["schema"] == HISTORICAL_SCHEMA
        and value["repository"] == REPOSITORY
        and value["tool"] == TOOL
        and value["version"] == VERSION
        and value["category"] == CATEGORY
    )
    history = value["observed"]
    need(
        type(history) is dict
        and set(history) == {"commit", "receipt_sha256", "job", "count"}
        and history["commit"] == OBSERVED_COMMIT
        and history["receipt_sha256"] == OBSERVED_RECEIPT_SHA256
        and type(history["job"]) is int
        and history["job"] == OBSERVED_JOB
        and type(history["count"]) is int
        and history["count"] == 10
    )
    return validate_rows(value["rows"], observed_rows())


def validate_rows(rows, expected):
    need(
        type(rows) is list
        and len(rows) == len(expected)
        and all(type(r) is dict and set(r) == ROW_FIELDS for r in rows)
    )
    ids = [r["id"] for r in rows]
    need(all(hexid(x, 64) for x in ids) and ids == sorted(expected))
    for row in rows:
        key, source, legacy, paths = expected[row["id"]]
        need(
            key_of(row) == key
            and all(type(row[k]) is int for k in ("start_line", "start_column", "end_line", "end_column"))
            and row["source_sha256"] == source
            and local_id(key, source) == row["id"]
            and (
                (legacy is None and row["historical_ledger_id"] is None)
                or (
                    legacy is not None
                    and type(row["historical_ledger_id"]) is int
                    and row["historical_ledger_id"] == legacy
                )
            )
            and type(row["context_paths"]) is list
            and tuple(row["context_paths"]) == paths
            and row["reason"] == "NONSECURITY_GIT_NATIVE_ADDRESS"
            and row["evidence"] == EVIDENCE + "#local-" + row["id"]
        )
        pins = row["context_pins"]
        need(type(pins) is dict and set(pins) == set(paths) and hexid(row["context_sha256"], 64))
        for name in paths:
            review_path(name)
            item = pins[name]
            need(
                type(item) is list
                and len(item) == 4
                and item[0] in ("100644", "100755")
                and type(item[1]) is int
                and 0 < item[1] <= MAX_FILE
                and hexid(item[2], 64)
                and hexid(item[3], 40)
            )
        need(pins[key[1]][2] == source and strong(canonical(pins)) == row["context_sha256"])
    return rows


def read_prior_policy(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_POLICY)
    try:
        value = json.loads(raw.decode("ascii"), object_pairs_hook=unique, parse_float=reject, parse_constant=reject)
    except (ValueError, UnicodeError, RecursionError):
        raise ValueError("Semgrep local exact locator review refused") from None
    need(
        type(value) is dict
        and set(value)
        == {
            "schema",
            "repository",
            "tool",
            "version",
            "category",
            "observed",
            "historical_rows",
            "current_observation",
            "retired_local_ids",
            "replaced_local_id",
            "rows",
        }
        and canonical(value) + b"\n" == raw
        and value["schema"] == PRIOR_SCHEMA
        and value["repository"] == REPOSITORY
        and value["tool"] == TOOL
        and value["version"] == VERSION
        and value["category"] == CATEGORY
    )
    history = {
        "schema": HISTORICAL_SCHEMA,
        "repository": value["repository"],
        "tool": value["tool"],
        "version": value["version"],
        "category": value["category"],
        "observed": value["observed"],
        "rows": value["historical_rows"],
    }
    historical_raw = canonical(history) + b"\n"
    need(len(historical_raw) == HISTORICAL_POLICY_BYTES and strong(historical_raw) == HISTORICAL_POLICY_SHA256)
    read_historical_policy(historical_raw)
    observation = value["current_observation"]
    need(
        type(observation) is dict
        and observation == CURRENT_OBSERVATION
        and all(type(observation[k]) is int for k in ("run", "job", "count", "safe_log_extent"))
        and type(value["retired_local_ids"]) is list
        and value["retired_local_ids"] == [RETIRED_LOCAL_ID]
        and type(value["replaced_local_id"]) is dict
        and value["replaced_local_id"] == {"old": REPLACED_LOCAL_ID, "new": REPLACEMENT_LOCAL_ID}
    )
    return validate_rows(value["rows"], prior_active_rows())


def read_local_policy(raw):
    """Validate the live v3 policy; the frozen v2 relation never authorizes a scan."""
    need(type(raw) is bytes and 0 < len(raw) <= MAX_POLICY)
    try:
        value = json.loads(raw.decode("ascii"), object_pairs_hook=unique, parse_float=reject, parse_constant=reject)
    except (ValueError, UnicodeError, RecursionError):
        raise ValueError("Semgrep local exact locator review refused") from None
    need(
        type(value) is dict
        and set(value)
        == {
            "schema",
            "repository",
            "tool",
            "version",
            "category",
            "observed",
            "historical_rows",
            "current_observation",
            "retired_local_ids",
            "replaced_local_id",
            "prior_rows",
            "forward_observation",
            "forward_replacements",
            "rows",
        }
        and canonical(value) + b"\n" == raw
        and value["schema"] == SCHEMA
    )
    prior = {k: v for k, v in value.items() if k not in ("prior_rows", "forward_observation", "forward_replacements")}
    prior["schema"] = PRIOR_SCHEMA
    prior["rows"] = value["prior_rows"]
    prior_raw = canonical(prior) + b"\n"
    need(len(prior_raw) == PRIOR_POLICY_BYTES and strong(prior_raw) == PRIOR_POLICY_SHA256)
    read_prior_policy(prior_raw)
    observation = value["forward_observation"]
    need(
        type(observation) is dict
        and observation == FORWARD_OBSERVATION
        and all(type(observation[k]) is int for k in ("run", "job", "count", "locator_bytes"))
        and value["forward_replacements"] == [{"old": r[0], "new": r[1]} for r in FORWARD_REPLACEMENTS]
    )
    return validate_rows(value["rows"], active_rows())


def compare_local_scope(rows, keys, historic_rows, read_record, checkout_digest, current_commit):
    """No old receipt is future scan evidence. Call only after exact current joined JSON/SARIF and exit."""
    need(
        hexid(current_commit, 40)
        and type(rows) is list
        and len(rows) == 9
        and type(keys) is list
        and len(keys) <= 10000
        and all(type(k) is tuple and len(k) == 6 for k in keys)
        and len(set(keys)) == len(keys)
        and type(historic_rows) is list
    )
    expected = active_rows()
    need(RETIRED_KEY not in keys and not forward_retired_keys().intersection(keys))
    by_key = {v[0]: ident for ident, v in expected.items()}
    active = [k for k in keys if k in by_key]
    if not active:
        # No local authorization on an unrelated/zero-finding result.
        return {}
    need(len(active) == len(expected) and set(keys) == set(active) == set(by_key))
    cache = {}
    total = 0
    selected = {}

    def current(name):
        nonlocal total
        if name not in cache:
            record = read_record(name)
            need(type(record) is tuple and len(record) == 3)
            mode, native, raw = record
            need(
                mode in ("100644", "100755")
                and hexid(native, 40)
                and type(raw) is bytes
                and 0 < len(raw) <= MAX_FILE
                and len(raw) <= MAX_CONTEXT - total
            )
            total += len(raw)
            normalized = strong(raw.replace(b"\r\n", b"\n"))
            need(checkout_digest(name) == normalized)
            cache[name] = ([mode, len(raw), strong(raw), native], raw)
        return cache[name]

    for row in rows:
        key, source, legacy, paths = expected[row["id"]]
        # Historical association is explanatory only; current local evidence
        # must independently pass even when a historical decision is stale.
        historical = [
            r
            for r in historic_rows
            if (r["repository"], r["tool"], r["version"], r["category"]) == (REPOSITORY, TOOL, VERSION, CATEGORY)
            and (r["rule"], r["path"], *(int(r[k]) for k in ("start_line", "start_column", "end_line", "end_column")))
            == key
        ]
        need(
            (legacy is None and not historical)
            or (legacy is not None and len(historical) == 1 and historical[0]["alert"] == str(legacy))
        )
        pins = {name: current(name)[0] for name in paths}
        need(
            pins == row["context_pins"]
            and pins[key[1]][2] == source
            and strong(canonical(pins)) == row["context_sha256"]
        )
        try:
            evidence = current(EVIDENCE)[1].decode("utf-8", "strict")
        except UnicodeError:
            raise ValueError("Semgrep local exact locator review refused") from None
        need(evidence.splitlines().count("### Local locator " + row["id"]) == 1)
        selected[key] = row["id"]
    need(set(selected) == set(active))
    return selected
