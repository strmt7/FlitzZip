"""Common private Store audit matrix and cumulative synthetic evidence model.

The policy complements the existing private Store shadow. A pure synthetic
pass is neither a qualified real package nor Microsoft Store certification.
No file, SDK, executable, provider API, signing, install or submission.
"""

from __future__ import annotations

import json
from dataclasses import dataclass
from enum import Enum, StrEnum
from hashlib import sha256

import flitz_private_store_evidence as shadow
import flitz_store_audit_contract as contract
from flitz_store_audit_security import validate_security

POLICY_BYTES = 24141
POLICY_SHA256 = "d0c5c203358a78bf5bfe4c8d2cf560c51752991c76e11ca68c907785f66c2098"
MATRIX_SCHEMA = "flitz.store-audit-matrix/1"
PLAN_SCHEMA = "flitz.store-audit-method-plan/1"
CONTENT_SCHEMA = "flitz.store-audit-synthetic-content-receipt/1"
SERVER_STATE = "SERVER_ONLY_UNOBSERVED"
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
PHASE_ORDER = tuple(shadow.Phase)
PRODUCT_ORDER = tuple(shadow.Product)
FACT_STATUSES = tuple(value.value for value in contract.Status if value is not contract.Status.NOT_APPLICABLE)


class Classification(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    REQUIRED = "REQUIRED"
    CONDITIONAL = "CONDITIONAL"
    MANUAL = "MANUAL"
    ADVISORY = "ADVISORY"
    SERVER_ONLY = "SERVER_ONLY"


class Scope(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    CURRENT = "CURRENT"
    FUTURE_PHASE = "FUTURE_PHASE"
    OTHER_PRODUCT = "OTHER_PRODUCT"
    SERVER_ONLY = "SERVER_ONLY"


@dataclass(frozen=True)
class PolicyRow:
    role: str
    phase: shadow.Phase
    classification: Classification
    producer: str
    products: tuple[shadow.Product, ...]
    method: str
    checks: tuple[str, ...]
    absence: tuple[str, ...]
    sources: tuple[str, ...]
    description: str


@dataclass(frozen=True)
class MethodPin:
    role: str
    method_sha256: str


@dataclass(frozen=True)
class RowResult:
    role: str
    classification: Classification
    scope: Scope
    method: str
    status: contract.Status
    reason: str
    blocking: bool
    method_sha256: str | None = None
    evidence_sha256: str | None = None


@dataclass(frozen=True)
class AuditResult:
    state: str
    context_sha256: str
    method_plan_sha256: str | None
    rows: tuple[RowResult, ...]
    shadow_state: str
    shadow_blockers: tuple[tuple[str, str], ...]
    server_status: str = SERVER_STATE
    local_required_model_complete: bool = False
    package_ready: bool = False
    package_created: bool = False
    install_authorized: bool = False
    rights_assessed: bool = False
    signing_authorized: bool = False
    submission_authorized: bool = False
    store_certified: bool = False


def strict_pairs(items: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in items:
        contract.need(type(key) is str and key not in result, "AUDIT_JSON_DUPLICATE")
        result[key] = value
    return result


def no_number(_text: str) -> object:
    raise contract.Refusal("AUDIT_JSON_NUMBER")


def decode_json(raw: bytes, *, depth_cap: int, arrays: bool) -> object:
    contract.need(type(raw) is bytes and 0 < len(raw) <= 65536, "AUDIT_JSON_EXTENT")
    contract.need(raw.isascii() and raw.endswith(b"\n") and b"\r" not in raw and b"\0" not in raw, "AUDIT_JSON_ASCII")
    # Both immutable policy and synthetic body use plain ASCII strings.
    # Bounded container scan precedes stdlib decode.
    stack = []
    in_string = False
    for octet in raw:
        if octet == 92:
            raise contract.Refusal("AUDIT_JSON_ESCAPE")
        if octet == 34:
            in_string = not in_string
        elif not in_string:
            if octet in (123, 91):
                contract.need(arrays or octet == 123, "AUDIT_JSON_ARRAY")
                stack.append(octet)
                contract.need(len(stack) <= depth_cap, "AUDIT_JSON_DEPTH")
            elif octet in (125, 93):
                contract.need(bool(stack) and stack.pop() == octet - 2, "AUDIT_JSON_DEPTH")
    contract.need(not in_string and not stack, "AUDIT_JSON_DEPTH")
    try:
        value = json.loads(
            raw.decode("ascii"),
            object_pairs_hook=strict_pairs,
            parse_int=no_number,
            parse_float=no_number,
            parse_constant=no_number,
        )
        contract.need(contract.canonical(value) == raw, "AUDIT_JSON_CANONICAL")
        return value
    except (UnicodeError, RecursionError, json.JSONDecodeError):
        raise contract.Refusal("AUDIT_JSON_PARSE") from None


def names(value: object, code: str, *, empty: bool = False) -> tuple[str, ...]:
    contract.need(type(value) is list and (empty or bool(value)) and len(value) <= 32, code)
    result = tuple(contract.name(item, code) for item in value)
    contract.need(len(set(result)) == len(result), code)
    return result


def read_policy(raw: bytes) -> tuple[PolicyRow, ...]:
    # The digest is selected in reviewed source, not a value supplied by the
    # received policy. A later policy change must update this source and tests.
    contract.need(
        type(raw) is bytes and len(raw) == POLICY_BYTES and sha256(raw).hexdigest() == POLICY_SHA256,
        "AUDIT_POLICY_PIN",
    )
    obj = decode_json(raw, depth_cap=4, arrays=True)
    contract.need(
        type(obj) is dict
        and set(obj) == {"schema", "policy_version", "policy_effective", "observed", "scope", "sources", "rows"}
        and obj["schema"] == MATRIX_SCHEMA
        and obj["policy_version"] == "7.20"
        and obj["policy_effective"] == "2026-10-22"
        and obj["observed"] == "2026-12-26"
        and obj["scope"] == "SYNTHETIC_PRIVATE_PRECERTIFICATION_SHADOW_ONLY",
        "AUDIT_POLICY_SCHEMA",
    )
    sources = obj["sources"]
    contract.need(type(sources) is dict and len(sources) == 27, "AUDIT_POLICY_SOURCES")
    for key, url in sources.items():
        contract.name(key, "AUDIT_POLICY_SOURCE_ID")
        contract.need(
            type(url) is str
            and (
                url.startswith("https://learn.microsoft.com/")
                or url.startswith("https://github.com/microsoft/winappCli/tree/")
            ),
            "AUDIT_POLICY_SOURCE_URL",
        )
    raw_rows = obj["rows"]
    contract.need(type(raw_rows) is list and len(raw_rows) == 47 <= contract.MAX_ROLES, "AUDIT_POLICY_ROWS")
    rows = []
    for item in raw_rows:
        contract.need(
            type(item) is dict
            and set(item)
            == {
                "role",
                "phase",
                "classification",
                "producer",
                "products",
                "method",
                "checks",
                "absence",
                "sources",
                "description",
            },
            "AUDIT_POLICY_ROW",
        )
        role = contract.name(item["role"], "AUDIT_POLICY_ROLE")
        method = contract.name(item["method"], "AUDIT_POLICY_METHOD")
        try:
            phase = shadow.Phase(item["phase"])
            classification = Classification(item["classification"])
            contract.need(type(item["products"]) is list and 0 < len(item["products"]) <= 3, "AUDIT_POLICY_PRODUCTS")
            products = tuple(shadow.Product(v) for v in item["products"])
        except (TypeError, ValueError):
            raise contract.Refusal("AUDIT_POLICY_ENUM") from None
        contract.need(
            tuple(v for v in PRODUCT_ORDER if v in products) == products,
            "AUDIT_POLICY_PRODUCTS",
        )
        producer = item["producer"]
        contract.need(
            type(producer) is str and producer in ("CONTENT", "SECURITY", "EXTERNAL"), "AUDIT_POLICY_PRODUCER"
        )
        checks = names(item["checks"], "AUDIT_POLICY_CHECKS", empty=True)
        absence = names(item["absence"], "AUDIT_POLICY_ABSENCE", empty=True)
        references = names(item["sources"], "AUDIT_POLICY_REFERENCES")
        contract.need(all(ref in sources for ref in references), "AUDIT_POLICY_REFERENCES")
        description = item["description"]
        contract.need(type(description) is str and 0 < len(description) <= 512, "AUDIT_POLICY_DESCRIPTION")
        contract.need(not set(checks).intersection(absence), "AUDIT_POLICY_CHECK_ALIAS")
        if producer == "CONTENT":
            contract.need(
                classification is not Classification.SERVER_ONLY
                and bool(checks)
                and bool(absence) == (classification is Classification.CONDITIONAL),
                "AUDIT_POLICY_CONTENT",
            )
        elif producer == "SECURITY":
            contract.need(
                role in SECURITY_ROLES
                and classification in (Classification.REQUIRED, Classification.CONDITIONAL)
                and not checks
                and not absence,
                "AUDIT_POLICY_SECURITY",
            )
        else:
            contract.need(
                classification is Classification.SERVER_ONLY and not checks and not absence, "AUDIT_POLICY_EXTERNAL"
            )
        rows.append(
            PolicyRow(role, phase, classification, producer, products, method, checks, absence, references, description)
        )
    contract.need(len({r.role for r in rows}) == len(rows), "AUDIT_POLICY_DUPLICATE")
    contract.need(
        tuple(r.role for r in rows if r.producer == "SECURITY") == SECURITY_ROLES,
        "AUDIT_POLICY_SECURITY_ROSTER",
    )
    contract.need(
        tuple(sum(r.classification is kind for r in rows) for kind in Classification) == (30, 5, 4, 2, 6),
        "AUDIT_POLICY_CLASS_COUNTS",
    )
    return tuple(rows)


def role_scope(ctx: contract.AuditContext, row: PolicyRow) -> Scope:
    if row.classification is Classification.SERVER_ONLY:
        return Scope.SERVER_ONLY
    if ctx.shadow.product not in row.products:
        return Scope.OTHER_PRODUCT
    if PHASE_ORDER.index(row.phase) > PHASE_ORDER.index(ctx.shadow.phase):
        return Scope.FUTURE_PHASE
    return Scope.CURRENT


def validate_method_plan(
    ctx: contract.AuditContext,
    rows: tuple[PolicyRow, ...],
    methods: tuple[MethodPin, ...],
    expected_sha256: str,
) -> str:
    # Method pins are from a separate reviewed plan in this synthetic model.
    # Neither a receipt body nor its hash can choose a method on its own.
    contract.digest(expected_sha256, "AUDIT_EXPECTED_PLAN")
    contract.need(type(methods) is tuple, "AUDIT_METHOD_PLAN_TYPE")
    active = tuple(r.role for r in rows if role_scope(ctx, r) is Scope.CURRENT)
    contract.need(len(methods) == len(active) <= contract.MAX_ROLES, "AUDIT_METHOD_PLAN_ROSTER")
    pairs = []
    for pin, role in zip(methods, active, strict=True):
        contract.need(type(pin) is MethodPin and type(pin.role) is str and pin.role == role, "AUDIT_METHOD_PLAN_ROLE")
        pairs.append({"role": role, "method_sha256": contract.digest(pin.method_sha256, "AUDIT_METHOD_PLAN_PIN")})
    actual_sha256 = sha256(
        contract.canonical(
            {
                "schema": PLAN_SCHEMA,
                "context": contract.context_dict(ctx),
                "methods": pairs,
            }
        )
    ).hexdigest()
    contract.need(actual_sha256 == expected_sha256, "AUDIT_METHOD_PLAN_DIGEST")
    return actual_sha256


GRAPHICS_SCHEMA = "flitz.store-audit-synthetic-hardware-receipt/1"
GRAPHICS_ROLE = "HARDWARE_OS_SCOPE"
GRAPHICS_LEVELS = ("9_1", "9_2", "9_3", "10_0", "10_1", "11_0", "11_1", "12_0", "12_1", "12_2")
GRAPHICS_FACTS = (
    "sourceFeatureCensus",
    "runtimeFeatureCensus",
    "launchProbe",
    "providerExplicit",
    "requirementsMessage",
    "cpuFallbackParity",
    "oldFeatureOutput",
    "oldFeatureMessage",
    "oldFeatureRetirement",
)
GRAPHICS_STATES = ("PASS", "FAIL", "HOLD", "UNASSESSED", "NOT_APPLICABLE")


def graphics_decision(value: object) -> tuple[contract.Status, str]:
    # This is an authored synthetic producer relation only. A fact is not
    # a real adapter, test machine, GPU dispatch, supported API or WACK result.
    fields = {
        *GRAPHICS_FACTS,
        "applicability",
        "declaredMinFeature",
        "hardwareFeature",
        "warpFeature",
        "provider",
        "oldFeatureScenario",
        "oldFeatureProvider",
    }
    contract.need(type(value) is dict and set(value) == fields, "AUDIT_GRAPHICS_FIELDS")

    def one(name, allowed):
        item = value[name]
        contract.need(type(item) is str and item in allowed, "AUDIT_GRAPHICS_ENUM")
        return item

    scope = one("applicability", ("APPLIES", "PROVEN_ABSENT", "UNASSESSED"))
    levels = (*GRAPHICS_LEVELS, "NONE", "UNASSESSED")
    minimum, hardware, warp = (one(name, levels) for name in ("declaredMinFeature", "hardwareFeature", "warpFeature"))
    provider = one("provider", ("HARDWARE_D3D", "WARP_D3D", "CPU_ONLY", "GRACEFUL_REFUSAL", "UNASSESSED"))
    old = one(
        "oldFeatureScenario", ("RENDERED_D3D", "CPU_FALLBACK", "GRACEFUL_REFUSAL", "NOT_APPLICABLE", "UNASSESSED")
    )
    old_provider = one("oldFeatureProvider", ("HARDWARE_D3D", "WARP_D3D", "CPU_ONLY", "NONE", "UNASSESSED"))
    facts = {name: one(name, GRAPHICS_STATES) for name in GRAPHICS_FACTS}
    bad = contract.Status.FAIL, "GRAPHICS_EXPLICIT_DEFECT"
    held = contract.Status.HOLD, "GRAPHICS_EVIDENCE_INCOMPLETE"
    good = contract.Status.PASS, "GRAPHICS_SYNTHETIC_PROFILE_PASS"
    if "FAIL" in facts.values():
        return bad
    if scope == "UNASSESSED":
        return held
    required = ("sourceFeatureCensus", "runtimeFeatureCensus")
    if scope == "PROVEN_ABSENT":
        # A required hardware row is not itself N/A. Both independent
        # complete feature censuses must support the narrowly absent D3D lane.
        if (minimum, hardware, warp, provider, old, old_provider) != (
            "NONE",
            "NONE",
            "NONE",
            "CPU_ONLY",
            "NOT_APPLICABLE",
            "NONE",
        ):
            return bad
        if any(facts[name] != "NOT_APPLICABLE" for name in GRAPHICS_FACTS if name not in required):
            return bad
        if any(facts[name] == "NOT_APPLICABLE" for name in required):
            return bad
        return good if all(facts[name] == "PASS" for name in required) else held
    if minimum == "NONE" or old == "NOT_APPLICABLE":
        return bad
    if "UNASSESSED" in (minimum, hardware, warp, provider, old, old_provider):
        return held
    required += ("launchProbe", "providerExplicit", "oldFeatureRetirement")
    optional = set()
    absent = set()
    if provider in ("HARDWARE_D3D", "WARP_D3D"):
        # The selected provider must itself meet the declared minimum. WARP
        # is independent of observed hardware, even if both are available.
        observed = hardware if provider == "HARDWARE_D3D" else warp
        if observed == "NONE" or GRAPHICS_LEVELS.index(observed) < GRAPHICS_LEVELS.index(minimum):
            return bad
        absent.add("cpuFallbackParity")
        if provider == "WARP_D3D" and (
            hardware == "NONE" or GRAPHICS_LEVELS.index(hardware) < GRAPHICS_LEVELS.index(minimum)
        ):
            required += ("requirementsMessage",)
        else:
            optional.add("requirementsMessage")
    elif provider == "CPU_ONLY":
        required += ("requirementsMessage", "cpuFallbackParity")
    elif provider == "GRACEFUL_REFUSAL":
        required += ("requirementsMessage",)
        absent.add("cpuFallbackParity")
    else:
        return held
    if old == "RENDERED_D3D":
        if minimum != "9_1" or old_provider not in ("HARDWARE_D3D", "WARP_D3D"):
            return bad
        required += ("oldFeatureOutput",)
        optional.add("oldFeatureMessage")
    elif old == "CPU_FALLBACK":
        if old_provider != "CPU_ONLY":
            return bad
        required += ("oldFeatureOutput", "oldFeatureMessage")
    elif old == "GRACEFUL_REFUSAL":
        if old_provider != "NONE":
            return bad
        required += ("oldFeatureMessage",)
        absent.add("oldFeatureOutput")
    else:
        return held
    contract.need(set(required) | optional | absent == set(GRAPHICS_FACTS), "AUDIT_GRAPHICS_FACT_PLAN")
    contract.need(
        not (set(required) & optional or set(required) & absent or optional & absent), "AUDIT_GRAPHICS_FACT_ALIAS"
    )
    if any(facts[name] != "NOT_APPLICABLE" for name in absent) or any(
        facts[name] == "NOT_APPLICABLE" for name in required
    ):
        return bad
    if any(facts[name] != "PASS" for name in required) or any(
        facts[name] not in ("PASS", "NOT_APPLICABLE") for name in optional
    ):
        return held
    return good


def content_decision(
    ctx: contract.AuditContext,
    row: PolicyRow,
    pin: contract.EvidencePin,
    entry: contract.EvidenceBody,
) -> contract.EvidenceDecision:
    # Only called with a row selected from the exact policy by resolve_audit.
    contract.check_evidence(ctx, pin, entry)
    contract.need(row.producer == "CONTENT" and row.role == pin.role, "AUDIT_CONTENT_ROLE")
    obj = decode_json(entry.raw, depth_cap=2, arrays=False)
    ordinary_fields = {"schema", "context", "role", "method_sha256", "origin", "applicability", "checks"}
    contract.need(type(obj) is dict, "AUDIT_CONTENT_CONTEXT")
    hardware = row.role == GRAPHICS_ROLE
    legacy = obj.get("schema") == CONTENT_SCHEMA and set(obj) == ordinary_fields
    typed_graphics = hardware and obj.get("schema") == GRAPHICS_SCHEMA and set(obj) == ordinary_fields | {"graphics"}
    contract.need(
        (legacy or typed_graphics)
        and obj["context"] == contract.context_dict(ctx)
        and obj["role"] == row.role
        and obj["method_sha256"] == pin.method_sha256
        and obj["origin"] == "authored-synthetic-control",
        "AUDIT_CONTENT_CONTEXT",
    )
    assessment = obj["applicability"]
    contract.need(
        type(assessment) is str and assessment in ("APPLIES", "PROVEN_ABSENT", "UNASSESSED"),
        "AUDIT_CONTENT_APPLICABILITY",
    )
    if row.classification is not Classification.CONDITIONAL:
        contract.need(assessment == "APPLIES", "AUDIT_CONTENT_REQUIRED")
    facts = obj["checks"]
    expected = row.checks if assessment == "APPLIES" else row.absence if assessment == "PROVEN_ABSENT" else ()
    contract.need(
        type(facts) is dict
        and set(facts) == set(expected)
        and all(type(value) is str and value in FACT_STATUSES for value in facts.values()),
        "AUDIT_CONTENT_FACTS",
    )
    if assessment == "UNASSESSED":
        status, reason = contract.Status.HOLD, "APPLICABILITY_UNASSESSED"
    elif assessment == "PROVEN_ABSENT":
        if all(value == "PASS" for value in facts.values()):
            status, reason = contract.Status.NOT_APPLICABLE, "ABSENCE_PROVEN_SYNTHETIC"
        else:
            status, reason = contract.Status.HOLD, "ABSENCE_NOT_PROVEN"
    elif "FAIL" in facts.values():
        status, reason = contract.Status.FAIL, "CHECK_FAILED"
    elif "HOLD" in facts.values():
        status, reason = contract.Status.HOLD, "CHECK_HELD"
    elif "UNASSESSED" in facts.values():
        status, reason = contract.Status.UNASSESSED, "CHECK_UNASSESSED"
    else:
        status, reason = contract.Status.PASS, "ALL_SYNTHETIC_CHECKS_PASS"
    if hardware:
        graphics_status, graphics_reason = (
            graphics_decision(obj["graphics"])
            if typed_graphics
            else (contract.Status.HOLD, "GRAPHICS_LEGACY_FACTS_ABSENT")
        )
        if status is not contract.Status.FAIL and (
            graphics_status is contract.Status.FAIL
            or (graphics_status is contract.Status.HOLD and status is not contract.Status.HOLD)
        ):
            status, reason = graphics_status, graphics_reason
    return contract.EvidenceDecision(
        row.role, status, reason, contract.context_sha256(ctx), pin.method_sha256, pin.sha256
    )


def resolve_audit(
    ctx: contract.AuditContext,
    policy_raw: bytes,
    methods: tuple[MethodPin, ...],
    expected_method_plan_sha256: str | None,
    pins: tuple[contract.EvidencePin, ...],
    receipts: tuple[contract.EvidenceBody, ...],
    shadow_pins: tuple[shadow.ReceiptPin, ...],
    shadow_receipts: tuple[shadow.ReceiptBody, ...],
) -> AuditResult:
    contract.check_context(ctx)
    contract.need(ctx.policy_sha256 == POLICY_SHA256, "AUDIT_CONTEXT_POLICY")
    rows = read_policy(policy_raw)
    for roster in (methods, pins, receipts):
        contract.need(type(roster) is tuple and len(roster) <= contract.MAX_ROLES, "AUDIT_ROSTER")
    # Never accept a caller-crafted old resolver Result. Re-run its pure
    # closed receipt resolver on the exact shared Context, unchanged.
    try:
        shadow_result = shadow.resolve(ctx.shadow, shadow_pins, shadow_receipts)
    except shadow.Refusal:
        raise contract.Refusal("AUDIT_SHADOW_RECEIPT") from None
    synthetic = ctx.shadow.mode is shadow.Mode.SYNTHETIC
    active_rows = tuple(r for r in rows if role_scope(ctx, r) is Scope.CURRENT)
    current_roles = tuple(r.role for r in active_rows)
    if synthetic:
        plan_digest = validate_method_plan(ctx, rows, methods, expected_method_plan_sha256)
    else:
        contract.need(
            not methods and expected_method_plan_sha256 is None and not pins and not receipts,
            "AUDIT_REAL_ADAPTER_REQUIRED",
        )
        plan_digest = None
    method_by_role = {pin.role: pin.method_sha256 for pin in methods}
    received_pins: dict[str, contract.EvidencePin] = {}
    received_bodies: dict[str, contract.EvidenceBody] = {}
    total = 0
    for pin in pins:
        contract.check_pin(pin)
        contract.need(pin.role in current_roles and pin.role not in received_pins, "AUDIT_PIN_ROLE")
        contract.need(pin.method_sha256 == method_by_role[pin.role], "AUDIT_PIN_PLAN")
        received_pins[pin.role] = pin
    for entry in receipts:
        contract.need(type(entry) is contract.EvidenceBody, "AUDIT_BODY_TYPE")
        contract.name(entry.role, "AUDIT_BODY_ROLE")
        contract.need(entry.role in received_pins and entry.role not in received_bodies, "AUDIT_BODY_AUTHORITY")
        contract.need(
            type(entry.raw) is bytes and 0 < len(entry.raw) <= contract.MAX_EVIDENCE_BYTES, "AUDIT_BODY_EXTENT"
        )
        contract.need(len(entry.raw) <= contract.MAX_AGGREGATE_BYTES - total, "AUDIT_BODY_AGGREGATE")
        total += len(entry.raw)
        received_bodies[entry.role] = entry
    results = []
    for row in rows:
        role = row.role
        scope = role_scope(ctx, row)
        method_sha256 = method_by_role.get(role)
        evidence_sha256 = None
        if scope is Scope.SERVER_ONLY:
            status, reason = contract.Status.UNASSESSED, SERVER_STATE
        elif scope is Scope.OTHER_PRODUCT:
            status, reason = contract.Status.NOT_APPLICABLE, "OTHER_PRODUCT"
        elif scope is Scope.FUTURE_PHASE:
            status, reason = contract.Status.UNASSESSED, "FUTURE_PHASE"
        elif not synthetic:
            status, reason = contract.Status.HOLD, "REAL_SCOPE_UNASSESSED"
        elif role not in received_pins or role not in received_bodies:
            status, reason = contract.Status.HOLD, "MISSING_EXACT_RECEIPT"
        else:
            pin, entry = received_pins[role], received_bodies[role]
            contract.check_evidence(ctx, pin, entry)
            if row.producer == "SECURITY":
                decision = validate_security(ctx, pin, entry)
            else:
                decision = content_decision(ctx, row, pin, entry)
            contract.check_decision(ctx, pin, decision)
            status, reason = decision.status, decision.reason
            contract.need(
                status is not contract.Status.NOT_APPLICABLE or row.classification is Classification.CONDITIONAL,
                "AUDIT_FALSE_NOT_APPLICABLE",
            )
            evidence_sha256 = pin.sha256
        blocking = scope is Scope.CURRENT and (
            status is contract.Status.FAIL
            or (
                row.classification is not Classification.ADVISORY
                and status not in (contract.Status.PASS, contract.Status.NOT_APPLICABLE)
            )
        )
        results.append(
            RowResult(
                role, row.classification, scope, row.method, status, reason, blocking, method_sha256, evidence_sha256
            )
        )
    complete = synthetic and not shadow_result.blockers and not any(r.blocking for r in results)
    if not synthetic:
        state = "REAL_REVIEW_REQUIRED"
    elif any(r.scope is Scope.CURRENT and r.status is contract.Status.FAIL for r in results):
        state = "SYNTHETIC_FAIL"
    elif complete:
        state = "SYNTHETIC_LOCAL_MODEL_COMPLETE"
    else:
        state = "SYNTHETIC_HOLD"
    return AuditResult(
        state,
        contract.context_sha256(ctx),
        plan_digest,
        tuple(results),
        shadow_result.state,
        shadow_result.blockers,
        local_required_model_complete=complete,
    )
