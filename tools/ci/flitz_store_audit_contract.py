"""Shared Store pre-certification audit values and strict synthetic envelope.

Original source-only control. No tool, filesystem, Store, package, entitlement
or OS operation. Caller-selected pins are synthetic inputs, not authority to
authenticate a real receipt.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from enum import Enum, StrEnum
from hashlib import sha256

import flitz_private_store_evidence as shadow

AUDIT_SCHEMA = "flitz.store-audit-context/1"
MAX_EVIDENCE_BYTES = 16384
MAX_AGGREGATE_BYTES = 1048576
MAX_ROLES = 64
HEX = re.compile(r"[0-9a-f]{64}", re.ASCII)
NAME = re.compile(r"[A-Z][A-Z0-9_]{0,63}", re.ASCII)


class Refusal(ValueError):
    """Fixed diagnostic only; never includes external strings."""


class Status(StrEnum):
    __str__ = Enum.__str__
    __format__ = Enum.__format__

    PASS = "PASS"
    FAIL = "FAIL"
    HOLD = "HOLD"
    NOT_APPLICABLE = "NOT_APPLICABLE"
    UNASSESSED = "UNASSESSED"


@dataclass(frozen=True)
class AuditContext:
    shadow: shadow.Context
    policy_sha256: str
    payload_sha256: str
    artifact_sha256: str
    arch: str
    os_profile: str


@dataclass(frozen=True)
class EvidencePin:
    role: str
    method_sha256: str
    bytes: int
    sha256: str


@dataclass(frozen=True)
class EvidenceBody:
    role: str
    raw: bytes


@dataclass(frozen=True)
class EvidenceDecision:
    role: str
    status: Status
    reason: str
    context_sha256: str
    method_sha256: str
    evidence_sha256: str


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def canonical(obj: object) -> bytes:
    return (
        json.dumps(obj, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")
        + b"\n"
    )


def digest(value: object, code: str) -> str:
    need(type(value) is str and HEX.fullmatch(value) is not None, code)
    return value


def name(value: object, code: str) -> str:
    need(type(value) is str and NAME.fullmatch(value) is not None, code)
    return value


def check_context(ctx: AuditContext) -> None:
    need(type(ctx) is AuditContext, "AUDIT_CONTEXT_TYPE")
    try:
        shadow.check_context(ctx.shadow)
    except shadow.Refusal:
        raise Refusal("AUDIT_SHADOW_CONTEXT") from None
    digest(ctx.policy_sha256, "AUDIT_POLICY")
    digest(ctx.payload_sha256, "AUDIT_PAYLOAD")
    if ctx.shadow.phase is shadow.Phase.PREPACK:
        need(type(ctx.artifact_sha256) is str and ctx.artifact_sha256 == "UNPRODUCED", "AUDIT_PREPACK_ARTIFACT")
    else:
        digest(ctx.artifact_sha256, "AUDIT_ARTIFACT")
    need(type(ctx.arch) is str and ctx.arch in ("X64", "ARM64"), "AUDIT_ARCH")
    need(type(ctx.os_profile) is str and ctx.os_profile == "WIN11_" + ctx.arch, "AUDIT_OS_PROFILE")


def context_dict(ctx: AuditContext) -> dict[str, str]:
    check_context(ctx)
    return {
        **shadow.context_dict(ctx.shadow),
        "audit_schema": AUDIT_SCHEMA,
        "policy_sha256": ctx.policy_sha256,
        "payload_sha256": ctx.payload_sha256,
        "artifact_sha256": ctx.artifact_sha256,
        "arch": ctx.arch,
        "os_profile": ctx.os_profile,
    }


def context_sha256(ctx: AuditContext) -> str:
    return sha256(canonical(context_dict(ctx))).hexdigest()


def check_pin(pin: EvidencePin) -> None:
    need(type(pin) is EvidencePin, "AUDIT_PIN_TYPE")
    name(pin.role, "AUDIT_PIN_ROLE")
    digest(pin.method_sha256, "AUDIT_METHOD_PIN")
    need(type(pin.bytes) is int and 0 < pin.bytes <= MAX_EVIDENCE_BYTES, "AUDIT_PIN_EXTENT")
    digest(pin.sha256, "AUDIT_RECEIPT_PIN")


def check_evidence(ctx: AuditContext, pin: EvidencePin, entry: EvidenceBody) -> None:
    check_context(ctx)
    need(ctx.shadow.mode is shadow.Mode.SYNTHETIC, "AUDIT_REAL_ADAPTER_REQUIRED")
    check_pin(pin)
    need(type(entry) is EvidenceBody, "AUDIT_BODY_TYPE")
    name(entry.role, "AUDIT_BODY_ROLE")
    need(entry.role == pin.role, "AUDIT_BODY_ROLE")
    need(type(entry.raw) is bytes and 0 < len(entry.raw) <= MAX_EVIDENCE_BYTES, "AUDIT_BODY_EXTENT")
    need(len(entry.raw) == pin.bytes and sha256(entry.raw).hexdigest() == pin.sha256, "AUDIT_BODY_PIN")


def check_decision(ctx: AuditContext, pin: EvidencePin, value: EvidenceDecision) -> None:
    check_context(ctx)
    check_pin(pin)
    need(type(value) is EvidenceDecision and type(value.role) is str and value.role == pin.role, "AUDIT_DECISION_ROLE")
    need(type(value.status) is Status, "AUDIT_DECISION_STATUS")
    name(value.reason, "AUDIT_DECISION_REASON")
    need(
        digest(value.context_sha256, "AUDIT_DECISION_CONTEXT") == context_sha256(ctx)
        and digest(value.method_sha256, "AUDIT_DECISION_METHOD") == pin.method_sha256
        and digest(value.evidence_sha256, "AUDIT_DECISION_EVIDENCE") == pin.sha256,
        "AUDIT_DECISION_BINDING",
    )
