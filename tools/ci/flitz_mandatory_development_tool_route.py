"""Pure mandatory development-tool routing intent; never a launcher or receipt.

The exact shared profile identifies provenance only. A receipt reference is a
syntax-checked locator, not evidence that an external producer was qualified.
No file I/O, network, tool invocation, installation or authority occurs here.
"""

from __future__ import annotations

import hashlib
import json
import re

PROFILE_BYTES = 12784
PROFILE_SHA256 = "1e24c485cd8ebb6e6dc6e4f2356aca24737c006f1e277b3737af40a7f75895e8"
PURPOSE_ROLES = {
    "TECHNICAL_COMPACTION": ("CAVEMAN_TEXT", "TEXT_ONLY_LOCAL_ADAPTED_RULE"),
    "BROAD_CODE_SEARCH": ("COCOINDEX_LOCAL", "LOCAL_CPU_EXTERNAL_MIRROR"),
    "PUBLIC_WEB_RESEARCH": ("CRAWL4AI_LOCAL", "SELF_HOSTED_PUBLIC_READ_ONLY"),
}
AVAILABILITY = frozenset({"MISSING", "SOURCE_ONLY", "ACTUAL_RECEIPT_PRESENT"})
FALLBACKS = {
    "TECHNICAL_COMPACTION": "PRESERVE_FULL_FACTS_AND_USER_FORMAT",
    "BROAD_CODE_SEARCH": "BOUNDED_CURRENT_REPOSITORY_SOURCE_READ",
    "PUBLIC_WEB_RESEARCH": "INDEPENDENT_APPROVED_PRIMARY_SOURCE_READ",
}


def _unique_pairs(pairs: list[tuple[str, object]]) -> dict[str, object]:
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("PROFILE_DUPLICATE_KEY")
        result[key] = value
    return result


def read_profile(raw: bytes) -> dict[str, object]:
    """Admit only the exact frozen common profile, never arbitrary tool data."""
    if type(raw) is not bytes or len(raw) != PROFILE_BYTES:
        raise ValueError("PROFILE_EXTENT")
    if hashlib.sha256(raw).hexdigest() != PROFILE_SHA256:
        raise ValueError("PROFILE_PIN")
    profile = json.loads(raw.decode("utf-8", errors="strict"), object_pairs_hook=_unique_pairs)
    if (
        type(profile) is not dict
        or profile.get("schema") != "flitz.mandatory-development-tools/1"
        or set(profile) != {"schema", "scope", "policy", "roles"}
        or type(profile.get("policy")) is not dict
        or type(profile.get("roles")) is not list
    ):
        raise ValueError("PROFILE_SHAPE")
    policy = profile["policy"]
    for key in ("mandatoryWhenRelevant", "zeroMandatoryFees", "preserveExistingTools"):
        if policy.get(key) is not True:
            raise ValueError("PROFILE_POLICY")
    for key in (
        "externalPaidApi",
        "automaticAcquisition",
        "thirdPartyBinaryRedistribution",
        "productEmbedding",
        "hostConfigurationMutation",
        "credentials",
    ):
        if policy.get(key) is not False:
            raise ValueError("PROFILE_POLICY")
    roles = profile["roles"]
    if len(roles) != len(PURPOSE_ROLES):
        raise ValueError("PROFILE_ROLE")
    for row, (purpose, (role, route)) in zip(roles, PURPOSE_ROLES.items(), strict=True):
        if (
            type(row) is not dict
            or row.get("purpose") != purpose
            or row.get("id") != role
            or row.get("route") != route
            or row.get("state") != "SOURCE_REFERENCE_ONLY"
            or type(row.get("version")) is not str
        ):
            raise ValueError("PROFILE_ROLE")
    return profile


def plan_route(
    raw: bytes,
    purpose: str,
    availability: str,
    receipt_reference: str | None = None,
) -> dict[str, object]:
    """Select a mandatory intent; external actual receipt review is separate."""
    profile = read_profile(raw)
    if type(purpose) is not str or purpose not in PURPOSE_ROLES:
        raise ValueError("PURPOSE_SCOPE")
    if type(availability) is not str or availability not in AVAILABILITY:
        raise ValueError("AVAILABILITY_SCOPE")
    if availability == "ACTUAL_RECEIPT_PRESENT":
        if (
            type(receipt_reference) is not str
            or re.fullmatch(r"[0-9a-f]{64}", receipt_reference) is None
            or receipt_reference == "0" * 64
        ):
            raise ValueError("RECEIPT_REFERENCE")
    elif receipt_reference is not None:
        raise ValueError("RECEIPT_REFERENCE")

    role, route = PURPOSE_ROLES[purpose]
    selected = next(row for row in profile["roles"] if row["id"] == role)
    if availability == "MISSING":
        status = "HOLD_TOOL_MISSING"
    elif availability == "SOURCE_ONLY":
        status = "HOLD_ACTUAL_UNQUALIFIED"
    else:
        status = "REVIEW_EXTERNAL_ACTUAL_RECEIPT"
    return {
        "schema": "flitz.mandatory-development-tool-intent/1",
        "profile_sha256": PROFILE_SHA256,
        "purpose": purpose,
        "role": role,
        "version": selected["version"],
        "route": route,
        "mandatory_when_relevant": True,
        "status": status,
        "fallback": FALLBACKS[purpose],
        "receipt_reference": receipt_reference,
        "receipt_authenticity_assessed": False,
        "actual_qualification_assessed": False,
        "tool_invoked": False,
        "execution_authorized": False,
        "network_authorized": False,
        "paid_api_authorized": False,
        "product_embedding_authorized": False,
        "third_party_redistribution_authorized": False,
        "preserve_existing_scanners_and_store_gates": True,
    }
