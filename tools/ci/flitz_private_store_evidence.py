"""First-party, common Store private-development evidence resolver (shadow-only).

This module resolves only fixed, authored synthetic control receipts. Real
native or Store receipts must have a separately reviewed authoritative
adapter. Neither a digest nor a complete synthetic roster grants authority.
No file, SDK, package, entitlement API, installation or submission is invoked.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from enum import Enum, StrEnum
from hashlib import sha256

SCHEMA = "flitz.private-store-shadow-receipt/1"
POLICY = "flitz.private-store-evidence/1"
MAX_RECEIPT_BYTES = 16384
MAX_TOTAL_BYTES = 262144
HEX = re.compile(r"[0-9a-f]{64}", re.ASCII)


class Refusal(ValueError):
    """Fixed diagnostic only; contains no external data."""


class Product(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    ZIP = "FlitzZip"
    FS = "FlitzFS"
    RAM = "FlitzRAM"


class Phase(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    PREPACK = "PREPACK"
    READBACK = "READBACK"
    PRIVATE_TEST = "PRIVATE_TEST"


class Mode(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    SYNTHETIC = "SYNTHETIC_CONTROL"
    REAL = "REAL_ADAPTER_REQUIRED"


class Outcome(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    OBSERVED = "OBSERVED"
    HOLD = "HOLD"
    UNASSESSED = "UNASSESSED"


# Same method policy for all three products. The product adapter supplies only
# the genuinely distinct evidence requirements, not a bypass for shared ones.
COMMON = (
    "CURRENT_SOURCE",
    "SHARED_METHOD_ROSTER",
    "OWNER_TITLE",
    "ACTIVE_COMPONENT_RIGHTS",
    "SDK_TOOL_USE_RIGHTS",
    "LINKED_RUNTIME_RIGHTS",
    "PROTECTED_MAKEAPPX",
    "NATIVE_STAGE_CUSTODY",
    "PRIVATE_TEST_IDENTITY",
    "INPUT_PAYLOAD",
    "NOTICE_PARITY",
    "ENTITLEMENT_ISOLATION",
)
PRODUCT_ROLES = {
    Product.ZIP: ("ZIP_ORIGINAL_ONLY_GRAPH", "ZIP_WIM_PARITY"),
    Product.FS: ("FS_COLD_RECOVERY_PARITY", "FS_LOCAL_PROVIDER_RIGHTS"),
    Product.RAM: ("RAM_APP_PARITY", "RAM_OS_BOUNDARY"),
}
READBACK = ("UNSIGNED_PACKAGE", "BLOCKMAP_AND_FOOTPRINT", "UNPACK_READBACK")
PRIVATE_TEST = (
    "AUTHORIZED_LOCAL_TEST_SCOPE",
    "SECURITY_POLICY_COMPATIBILITY",
    "WACK_APPLICABILITY_AND_RESULT",
    "PRIVATE_FUNCTIONAL_RECOVERY",
    "TEST_RETIREMENT_AND_CUSTODY",
)


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def required_roles(product: Product, phase: Phase) -> tuple[str, ...]:
    need(type(product) is Product and type(phase) is Phase, "CONTEXT_ENUM")
    roles = COMMON + PRODUCT_ROLES[product]
    if phase in (Phase.READBACK, Phase.PRIVATE_TEST):
        roles += READBACK
    if phase is Phase.PRIVATE_TEST:
        roles += PRIVATE_TEST
    return roles


def canonical(obj: object) -> bytes:
    return (
        json.dumps(obj, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")
        + b"\n"
    )


def strict_pairs(items: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in items:
        need(type(key) is str and key not in result, "RECEIPT_DUPLICATE")
        result[key] = value
    return result


def no_number(_text: str) -> object:
    raise Refusal("RECEIPT_NUMBER")


def digest(value: object, code: str) -> str:
    need(type(value) is str and HEX.fullmatch(value) is not None, code)
    return value


@dataclass(frozen=True)
class Context:
    product: Product
    phase: Phase
    mode: Mode
    commit: str
    tree: str
    actor_sha256: str
    plan_sha256: str
    transaction: str


@dataclass(frozen=True)
class ReceiptPin:
    # Only an independently selected exact expected receipt body belongs here.
    # This pure control does not obtain or authenticate such authority.
    role: str
    bytes: int
    sha256: str


@dataclass(frozen=True)
class ReceiptBody:
    role: str
    raw: bytes


@dataclass(frozen=True)
class Result:
    state: str
    roles: tuple[str, ...]
    observed: tuple[str, ...]
    blockers: tuple[tuple[str, str], ...]
    package_ready: bool = False
    package_created: bool = False
    install_authorized: bool = False
    rights_assessed: bool = False
    signing_authorized: bool = False
    submission_authorized: bool = False


def check_context(ctx: Context) -> None:
    need(type(ctx) is Context, "CONTEXT_TYPE")
    need(type(ctx.product) is Product and type(ctx.phase) is Phase and type(ctx.mode) is Mode, "CONTEXT_ENUM")
    width = 64 if ctx.product is Product.RAM else 40
    for value in (ctx.commit, ctx.tree):
        need(
            type(value) is str and re.fullmatch(rf"[0-9a-f]{{{width}}}", value, re.ASCII) is not None, "CONTEXT_NATIVE"
        )
    digest(ctx.actor_sha256, "CONTEXT_ACTOR")
    digest(ctx.plan_sha256, "CONTEXT_PLAN")
    need(
        type(ctx.transaction) is str and re.fullmatch(r"[a-z0-9-]{1,48}", ctx.transaction, re.ASCII) is not None,
        "CONTEXT_TRANSACTION",
    )
    if ctx.mode is Mode.SYNTHETIC:
        # Distinct fixed authored test domain; never a real commit or identity
        # proof. The actual source authority must be supplied by a future adapter.
        need(ctx.transaction.startswith("synthetic-"), "CONTEXT_SYNTHETIC")


def context_dict(ctx: Context) -> dict[str, str]:
    return {
        "policy": POLICY,
        "product": ctx.product.value,
        "phase": ctx.phase.value,
        "mode": ctx.mode.value,
        "commit": ctx.commit,
        "tree": ctx.tree,
        "actor_sha256": ctx.actor_sha256,
        "plan_sha256": ctx.plan_sha256,
        "transaction": ctx.transaction,
    }


def synthetic_object(ctx: Context, role: str, outcome: Outcome) -> dict[str, object]:
    check_context(ctx)
    need(ctx.mode is Mode.SYNTHETIC and role in required_roles(ctx.product, ctx.phase), "SYNTHETIC_ROLE")
    need(type(outcome) is Outcome, "SYNTHETIC_OUTCOME")
    return {
        "schema": SCHEMA,
        "context": context_dict(ctx),
        "role": role,
        "outcome": outcome.value,
        "origin": "authored-synthetic-control",
        "rights": "UNASSESSED",
        "package_created": False,
        "installed": False,
        "submitted": False,
    }


def read_receipt(ctx: Context, role: str, raw: bytes, pin: ReceiptPin) -> Outcome:
    # The externally chosen pin is checked before decoding. The supplied body
    # cannot select its own authority. Synthetic only, canonical ASCII.
    need(type(pin) is ReceiptPin and pin.role == role, "RECEIPT_AUTHORITY")
    need(type(raw) is bytes and 0 < len(raw) <= MAX_RECEIPT_BYTES, "RECEIPT_EXTENT")
    need(pin.bytes == len(raw) and sha256(raw).hexdigest() == pin.sha256, "RECEIPT_PIN")
    try:
        # Closed shallow object with fixed one-level context. Reject escaped
        # or deeply nested forms before decoding; exact canonical join follows.
        need(raw.isascii() and raw.endswith(b"\n") and b"\r" not in raw and b"\0" not in raw, "RECEIPT_ASCII")
        depth = 0
        string = False
        for octet in raw:
            if octet == 92:
                raise Refusal("RECEIPT_ESCAPE")
            if octet == 34:
                string = not string
            elif not string:
                if octet == 123:
                    depth += 1
                    need(depth <= 2, "RECEIPT_DEPTH")
                elif octet == 125:
                    depth -= 1
                    need(depth >= 0, "RECEIPT_DEPTH")
                elif octet in (91, 93):
                    raise Refusal("RECEIPT_ARRAY")
        need(not string and depth == 0, "RECEIPT_DEPTH")
        value = json.loads(
            raw.decode("ascii"),
            object_pairs_hook=strict_pairs,
            parse_int=no_number,
            parse_float=no_number,
            parse_constant=no_number,
        )
        need(type(value) is dict and type(value.get("outcome")) is str, "RECEIPT_SCHEMA")
        try:
            outcome = Outcome(value["outcome"])
        except ValueError:
            raise Refusal("RECEIPT_OUTCOME") from None
        expected = synthetic_object(ctx, role, outcome)
        # Compare canonical bytes, not Python equality (bool/int alias).
        need(raw == canonical(expected) and canonical(value) == raw, "RECEIPT_CONTEXT_OR_SCHEMA")
        return outcome
    except (UnicodeError, json.JSONDecodeError, RecursionError):
        raise Refusal("RECEIPT_PARSE") from None


def resolve(ctx: Context, pins: tuple[ReceiptPin, ...], receipts: tuple[ReceiptBody, ...]) -> Result:
    check_context(ctx)
    roles = required_roles(ctx.product, ctx.phase)
    need(type(pins) is tuple and type(receipts) is tuple, "ROSTER_TYPE")
    need(len(pins) <= len(roles) and len(receipts) <= len(roles), "ROSTER_CAP")
    # Real qualification must use actual held, role-specific native or
    # authenticated provider receipts. A synthetic schema cannot qualify them.
    if ctx.mode is Mode.REAL:
        need(not pins and not receipts, "REAL_ADAPTER_UNAVAILABLE")
        return Result(
            "REAL_REVIEW_REQUIRED",
            roles,
            (),
            tuple((role, "REAL_SCOPE_UNASSESSED") for role in roles),
        )
    seen_pins: dict[str, ReceiptPin] = {}
    for pin in pins:
        need(type(pin) is ReceiptPin and type(pin.role) is str and pin.role in roles, "PIN_ROLE")
        need(pin.role not in seen_pins, "PIN_DUPLICATE")
        need(type(pin.bytes) is int and 0 < pin.bytes <= MAX_RECEIPT_BYTES, "PIN_EXTENT")
        digest(pin.sha256, "PIN_SHA")
        seen_pins[pin.role] = pin
    seen_bodies: dict[str, bytes] = {}
    total = 0
    for entry in receipts:
        need(type(entry) is ReceiptBody and type(entry.role) is str and entry.role in roles, "BODY_ROLE")
        need(entry.role not in seen_bodies and entry.role in seen_pins, "BODY_AUTHORITY")
        need(type(entry.raw) is bytes and 0 < len(entry.raw) <= MAX_RECEIPT_BYTES, "BODY_EXTENT")
        need(len(entry.raw) <= MAX_TOTAL_BYTES - total, "BODY_AGGREGATE")
        total += len(entry.raw)
        seen_bodies[entry.role] = entry.raw
    observed = []
    blockers = []
    for role in roles:
        if role not in seen_pins or role not in seen_bodies:
            blockers.append((role, "MISSING_EXACT_RECEIPT"))
            continue
        outcome = read_receipt(ctx, role, seen_bodies[role], seen_pins[role])
        if outcome is Outcome.OBSERVED:
            observed.append(role)
        else:
            blockers.append((role, outcome.value))
    return Result(
        "SYNTHETIC_EVIDENCE_MODEL_ONLY" if not blockers else "SYNTHETIC_HOLD",
        roles,
        tuple(observed),
        tuple(blockers),
    )
