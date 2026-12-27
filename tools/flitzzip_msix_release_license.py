"""Release-only product-license byte relation for the original Store profile.

This checker does not materialize a payload, grant rights, approve customer
terms, or establish that a linked-closure/title decision is authoritative.
The release workflow remains held until a separate reviewed decision exists.
Historical application and component notice grants are distinct payload roles.
"""

from __future__ import annotations

import hashlib
import json
import re
from dataclasses import dataclass

from ci.flitzzip_original_store_stage_b import (
    PAYLOAD_CAP,
    PE_CAP,
    PE_ROLES,
    TARGETS,
    BodyPin,
)

PRODUCT_TERMS_SOURCE = "LICENSES/FlitzZip-Retail-Customer-Terms.txt"
HISTORICAL = "licenses/LICENSES/AGPL-3.0-historical-root.txt"
CATALOG = "licenses/license-notices.json"
NOTICE_ROLES = tuple(role for role in TARGETS if role.startswith("licenses/") and role != CATALOG)
DIGEST = re.compile(r"[0-9a-f]{64}\Z")
COMMIT = re.compile(r"[0-9a-f]{40}\Z")
DOCUMENT_CAP = 1024 * 1024
CATALOG_CAP = 16384


class Hold(ValueError):
    """Finite release relation predicate, with no private evidence text."""


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Hold(code)


@dataclass(frozen=True)
class ProductLicenseDecision:
    """Expected bytes from an independently reviewed, source-bound decision.

    Instantiating this class does not constitute that review or its approval.
    The current repository has no approved customer terms or title decision.
    """

    source_commit: str
    customer_terms_source: str
    customer_terms: BodyPin
    payload: tuple[tuple[str, BodyPin], ...]
    notice_catalog: BodyPin
    notices: tuple[tuple[str, BodyPin], ...]
    linked_closure: BodyPin | None
    title_review: BodyPin | None
    runtime_rights: BodyPin | None


@dataclass(frozen=True)
class LicenseRelation:
    payload_roles: int
    historical_and_component_notices: int
    customer_terms_sha256: str
    linked_closure_sha256: str
    title_review_sha256: str
    runtime_rights_sha256: str
    state: str = "EXACT_RELEASE_LICENSE_RELATION_ONLY"
    external_authority: str = "UNASSESSED"
    release_ready: bool = False
    materialized: bool = False
    package: bool = False
    publish: bool = False


def pin_shape(pin: BodyPin | None, cap: int, code: str) -> None:
    need(
        type(pin) is BodyPin
        and type(pin.extent) is int
        and 0 < pin.extent <= cap
        and type(pin.sha256) is str
        and DIGEST.fullmatch(pin.sha256) is not None,
        code,
    )


def check_body(raw: bytes | None, pin: BodyPin | None, cap: int, code: str) -> None:
    pin_shape(pin, cap, code)
    need(
        type(raw) is bytes and len(raw) == pin.extent and hashlib.sha256(raw).hexdigest() == pin.sha256,
        code,
    )


def ordered_pins(rows: tuple[tuple[str, BodyPin], ...], roles: tuple[str, ...], code: str) -> dict[str, BodyPin]:
    need(type(rows) is tuple and len(rows) == len(roles), code)
    result = {}
    for entry, role in zip(rows, roles, strict=True):
        need(
            type(entry) is tuple
            and len(entry) == 2
            and type(entry[0]) is str
            and entry[0] == role
            and type(entry[1]) is BodyPin,
            code,
        )
        pin_shape(entry[1], PAYLOAD_CAP, code)
        result[role] = entry[1]
    return result


def unique_pairs(values: list[tuple[str, object]]) -> dict[str, object]:
    result = {}
    for key, value in values:
        need(key not in result, "NOTICE_CATALOG")
        result[key] = value
    return result


def reject_number(_value: str) -> None:
    raise Hold("NOTICE_CATALOG")


def bounded_catalog_depth(raw: bytes) -> None:
    need(0 < len(raw) <= CATALOG_CAP, "NOTICE_CATALOG")
    depth = 0
    quoted = False
    escaped = False
    for value in raw:
        if quoted:
            if escaped:
                escaped = False
            elif value == 92:
                escaped = True
            elif value == 34:
                quoted = False
        elif value == 34:
            quoted = True
        elif value in (91, 123):
            depth += 1
            need(depth <= 8, "NOTICE_CATALOG")
        elif value in (93, 125):
            depth -= 1
            need(depth >= 0, "NOTICE_CATALOG")
    need(not quoted and not escaped and depth == 0, "NOTICE_CATALOG")


def check_catalog(raw: bytes) -> None:
    bounded_catalog_depth(raw)
    try:
        catalog = json.loads(
            raw.decode("utf-8", "strict"),
            object_pairs_hook=unique_pairs,
            parse_int=reject_number,
            parse_float=reject_number,
            parse_constant=reject_number,
        )
    except (UnicodeError, ValueError, RecursionError) as error:
        raise Hold("NOTICE_CATALOG") from error
    need(type(catalog) is dict and set(catalog) == {"notices"}, "NOTICE_CATALOG")
    rows = catalog["notices"]
    need(type(rows) is list and len(rows) == len(NOTICE_ROLES), "NOTICE_CATALOG")
    titles = set()
    for entry, role in zip(rows, NOTICE_ROLES, strict=True):
        need(type(entry) is dict and set(entry) == {"title", "group", "source"}, "NOTICE_CATALOG")
        title = entry["title"]
        need(
            type(title) is str
            and 0 < len(title) <= 128
            and title.casefold() not in titles
            and ((title == "FlitzZip") if role == HISTORICAL else title.casefold() != "flitzzip")
            and entry["group"] == ("FlitzZip" if role == HISTORICAL else "Other")
            and entry["source"] == role.removeprefix("licenses/"),
            "NOTICE_CATALOG",
        )
        titles.add(title.casefold())


def observe_release_license_binding(
    *,
    source_commit: str,
    decision: ProductLicenseDecision | None,
    payload: dict[str, bytes],
    customer_terms: bytes | None,
    linked_closure: bytes | None,
    title_review: bytes | None,
    runtime_rights: bytes | None,
) -> LicenseRelation:
    """Prove byte binding only; missing independent decision always refuses.

    Keep the existing private Stage B inventory and historical grant unchanged.
    A future materialized release needs a separate independently approved
    customer-terms, linked-closure, title and runtime-rights admission.
    """

    need(type(decision) is ProductLicenseDecision, "RELEASE_DECISION")
    need(
        type(source_commit) is str
        and COMMIT.fullmatch(source_commit) is not None
        and type(decision.source_commit) is str
        and decision.source_commit == source_commit
        and type(decision.customer_terms_source) is str
        and decision.customer_terms_source == PRODUCT_TERMS_SOURCE,
        "RELEASE_DECISION",
    )
    # Stop on missing authority evidence before touching any payload role.
    check_body(customer_terms, decision.customer_terms, DOCUMENT_CAP, "PRODUCT_TERMS")
    check_body(linked_closure, decision.linked_closure, DOCUMENT_CAP, "LINKED_CLOSURE")
    check_body(title_review, decision.title_review, DOCUMENT_CAP, "TITLE_REVIEW")
    check_body(runtime_rights, decision.runtime_rights, DOCUMENT_CAP, "RUNTIME_RIGHTS")
    expected = ordered_pins(decision.payload, TARGETS, "PAYLOAD_ROSTER")
    notices = ordered_pins(decision.notices, NOTICE_ROLES, "NOTICE_ROSTER")
    need(
        type(payload) is dict
        and all(type(role) is str for role in payload)
        and set(payload) == set(TARGETS)
        and all(type(body) is bytes for body in payload.values()),
        "PAYLOAD_ROSTER",
    )
    need(expected["LICENSE"] == decision.customer_terms and payload["LICENSE"] == customer_terms, "ROOT_TERMS")
    need(all(payload["LICENSE"] != payload[role] for role in NOTICE_ROLES), "ROOT_TERMS")
    check_body(payload[CATALOG], decision.notice_catalog, CATALOG_CAP, "NOTICE_CATALOG")
    need(expected[CATALOG] == decision.notice_catalog, "NOTICE_CATALOG")
    check_catalog(payload[CATALOG])
    for role, pin in notices.items():
        need(expected[role] == pin, "NOTICE_PIN")
        check_body(payload[role], pin, DOCUMENT_CAP, "NOTICE_PIN")
    total = 0
    for role in TARGETS:
        cap = PE_CAP if role in PE_ROLES else 2 * DOCUMENT_CAP
        check_body(payload[role], expected[role], cap, "PAYLOAD_PIN")
        need(len(payload[role]) <= PAYLOAD_CAP - total, "PAYLOAD_EXTENT")
        total += len(payload[role])
    return LicenseRelation(
        len(TARGETS),
        len(NOTICE_ROLES),
        decision.customer_terms.sha256,
        decision.linked_closure.sha256,
        decision.title_review.sha256,
        decision.runtime_rights.sha256,
    )
