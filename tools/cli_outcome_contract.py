"""Original requirements-only synthetic CLI outcome relation for FlitzZip.

This separate model does not parse the product command line, select a backend,
authorize a paywall, run a worker, access a path, allocate logical data or issue
a real receipt. Native adapters must independently establish those facts.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from enum import StrEnum
from hashlib import sha256

SCHEMA = "flitzzip.cli-outcome-synthetic/1"
HEX = re.compile(r"[0-9a-f]{64}", re.ASCII)
MAX_LOGICAL = 1 << 43
MAX_CHUNK = 1 << 22
MIN_CHUNK = 1 << 12
MAX_WORKERS = 64
MAX_IN_FLIGHT = 128
MAX_GENERATION = (1 << 64) - 1


class Refusal(ValueError):
    """Fixed diagnostic only; no external data."""


class Mode(StrEnum):
    SYNTHETIC = "SYNTHETIC"
    REAL = "REAL"


class Operation(StrEnum):
    PLAN_MEMORY = "PLAN_MEMORY"
    FREE_READ = "FREE_READ"
    FREE_RECOVER = "FREE_RECOVER"
    PAID_WRITE = "PAID_WRITE"


class Backend(StrEnum):
    CPU = "CPU"
    HIP = "HIP"


class Availability(StrEnum):
    AVAILABLE = "AVAILABLE"
    UNAVAILABLE = "UNAVAILABLE"
    UNASSESSED = "UNASSESSED"


class Entitlement(StrEnum):
    CURRENT_SYNTHETIC = "CURRENT_SYNTHETIC"
    MISSING = "MISSING"
    EXPIRED = "EXPIRED"
    FOREIGN = "FOREIGN"
    UNASSESSED = "UNASSESSED"


class Outcome(StrEnum):
    PLAN_ONLY = "PLAN_ONLY"
    SUCCESS = "SUCCESS"
    REFUSED = "REFUSED"
    ENTITLEMENT_REQUIRED = "ENTITLEMENT_REQUIRED"
    BACKEND_UNAVAILABLE = "BACKEND_UNAVAILABLE"
    FAILED = "FAILED"
    CANCELLED = "CANCELLED"
    HOLD = "HOLD"


@dataclass(frozen=True)
class Request:
    mode: Mode
    operation: Operation
    backend: Backend
    availability: Availability
    entitlement: Entitlement
    conflicts: bool
    generation: int
    transaction_sha256: str
    logical_bytes: int
    chunk_bytes: int
    worker_cap: int
    in_flight_cap: int
    source_sha256: str | None
    expected_output_bytes: int
    expected_output_sha256: str | None


@dataclass(frozen=True)
class Geometry:
    logical_bytes: int
    chunk_bytes: int
    chunks: int
    last_chunk_bytes: int
    workers: int
    in_flight: int
    named_payload_window: int


@dataclass(frozen=True)
class Telemetry:
    request_sha256: str
    generation: int
    backend: Backend
    logical_bytes: int


@dataclass(frozen=True)
class Observation:
    request_sha256: str
    generation: int
    attempt: int
    outcome: Outcome
    exit_code: int
    retirement_known: bool
    source_opened: bool
    source_before_sha256: str | None
    source_after_sha256: str | None
    worker_started: bool
    backend_attempted: Backend | None
    workers: int
    in_flight: int
    plan: Geometry | None
    output_committed: bool
    output_bytes: int
    output_sha256: str | None
    cold_recovery_sha256: str | None
    plan_marker: bool
    success_marker: bool
    telemetry: Telemetry | None


@dataclass(frozen=True)
class Result:
    outcome: Outcome
    reason: str
    synthetic_consistent: bool
    request_sha256: str
    actual_coverage: str = "UNASSESSED"
    source_authority: bool = False
    backend_authority: bool = False
    entitlement_authority: bool = False
    execution_authorized: bool = False
    output_authorized: bool = False
    package_ready: bool = False
    release_authorized: bool = False


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def uint(value: object, low: int, high: int) -> bool:
    return type(value) is int and low <= value <= high


def strong(value: object) -> bool:
    return type(value) is str and HEX.fullmatch(value) is not None


def canonical(obj: object) -> bytes:
    return json.dumps(obj, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def check_request(req: Request) -> None:
    need(type(req) is Request, "REQUEST_TYPE")
    need(
        type(req.mode) is Mode
        and type(req.operation) is Operation
        and type(req.backend) is Backend
        and type(req.availability) is Availability
        and type(req.entitlement) is Entitlement
        and type(req.conflicts) is bool,
        "REQUEST_ENUM",
    )
    need(
        uint(req.generation, 1, MAX_GENERATION)
        and strong(req.transaction_sha256)
        and uint(req.logical_bytes, 1, MAX_LOGICAL)
        and uint(req.chunk_bytes, MIN_CHUNK, MAX_CHUNK)
        and req.chunk_bytes & (req.chunk_bytes - 1) == 0
        and uint(req.worker_cap, 1, MAX_WORKERS)
        and uint(req.in_flight_cap, 1, MAX_IN_FLIGHT),
        "REQUEST_GEOMETRY",
    )
    if req.operation is Operation.PLAN_MEMORY:
        need(req.source_sha256 is None, "PLAN_SOURCE_UNOBSERVED")
    else:
        need(strong(req.source_sha256), "SOURCE_EXPECTED")
    if req.operation in (Operation.FREE_RECOVER, Operation.PAID_WRITE):
        low = 0 if req.operation is Operation.FREE_RECOVER else 1
        need(
            uint(req.expected_output_bytes, low, MAX_LOGICAL) and strong(req.expected_output_sha256),
            "OUTPUT_EXPECTED",
        )
    else:
        need(
            uint(req.expected_output_bytes, 0, 0) and req.expected_output_sha256 is None,
            "OUTPUT_NOT_APPLICABLE",
        )


def request_sha256(req: Request) -> str:
    check_request(req)
    return sha256(
        canonical(
            {
                "schema": SCHEMA,
                "mode": req.mode.value,
                "operation": req.operation.value,
                "backend": req.backend.value,
                "availability": req.availability.value,
                "entitlement": req.entitlement.value,
                "conflicts": req.conflicts,
                "generation": req.generation,
                "transaction": req.transaction_sha256,
                "logicalBytes": req.logical_bytes,
                "chunkBytes": req.chunk_bytes,
                "workerCap": req.worker_cap,
                "inFlightCap": req.in_flight_cap,
                "source": req.source_sha256,
                "outputBytes": req.expected_output_bytes,
                "output": req.expected_output_sha256,
            }
        )
    ).hexdigest()


def geometry(req: Request) -> Geometry:
    check_request(req)
    # Logical geometry only: no allocation or claim about codec scratch,
    # physical RSS, throughput, queue depth or actual execution.
    chunks = (req.logical_bytes + req.chunk_bytes - 1) // req.chunk_bytes
    workers = min(req.worker_cap, req.in_flight_cap, chunks)
    in_flight = min(req.in_flight_cap, chunks)
    last = req.logical_bytes - (chunks - 1) * req.chunk_bytes
    return Geometry(
        req.logical_bytes,
        req.chunk_bytes,
        chunks,
        last,
        workers,
        in_flight,
        min(req.logical_bytes, in_flight * req.chunk_bytes),
    )


def no_source(obs: Observation) -> bool:
    return obs.source_opened is False and obs.source_before_sha256 is None and obs.source_after_sha256 is None


def no_worker(obs: Observation) -> bool:
    return (
        obs.worker_started is False
        and obs.backend_attempted is None
        and uint(obs.workers, 0, 0)
        and uint(obs.in_flight, 0, 0)
    )


def no_output(obs: Observation) -> bool:
    return (
        obs.output_committed is False
        and uint(obs.output_bytes, 0, 0)
        and obs.output_sha256 is None
        and obs.cold_recovery_sha256 is None
    )


def no_success(obs: Observation) -> bool:
    return obs.plan_marker is False and obs.success_marker is False and obs.telemetry is None and obs.plan is None


def check_observation(req: Request, obs: Observation, identity: str) -> None:
    need(type(obs) is Observation, "OBSERVATION_TYPE")
    need(
        strong(obs.request_sha256)
        and obs.request_sha256 == identity
        and uint(obs.generation, req.generation, req.generation)
        and uint(obs.attempt, 1, 1)
        and type(obs.outcome) is Outcome
        and uint(obs.exit_code, 0, 255),
        "OBSERVATION_CONTEXT",
    )
    need(
        all(
            type(v) is bool
            for v in (
                obs.retirement_known,
                obs.source_opened,
                obs.worker_started,
                obs.output_committed,
                obs.plan_marker,
                obs.success_marker,
            )
        ),
        "OBSERVATION_BOOLEAN",
    )
    need(
        obs.backend_attempted is None or type(obs.backend_attempted) is Backend,
        "OBSERVATION_BACKEND_TYPE",
    )
    need(
        uint(obs.workers, 0, MAX_WORKERS)
        and uint(obs.in_flight, 0, MAX_IN_FLIGHT)
        and uint(obs.output_bytes, 0, MAX_LOGICAL),
        "OBSERVATION_COUNT",
    )
    for value in (obs.source_before_sha256, obs.source_after_sha256, obs.output_sha256, obs.cold_recovery_sha256):
        need(value is None or strong(value), "OBSERVATION_DIGEST")
    need(obs.plan is None or type(obs.plan) is Geometry, "OBSERVATION_PLAN_TYPE")
    need(obs.telemetry is None or type(obs.telemetry) is Telemetry, "OBSERVATION_TELEMETRY_TYPE")


def exact_plan(observed: Geometry, wanted: Geometry) -> bool:
    return type(observed) is Geometry and all(
        type(getattr(observed, key)) is int and getattr(observed, key) == getattr(wanted, key)
        for key in (
            "logical_bytes",
            "chunk_bytes",
            "chunks",
            "last_chunk_bytes",
            "workers",
            "in_flight",
            "named_payload_window",
        )
    )


def prelaunch(req: Request) -> tuple[Outcome | None, str]:
    if req.conflicts:
        return Outcome.REFUSED, "CONFLICTING_REQUEST"
    # Free operations remain independent of paid entitlement. This is a
    # fixture policy, not the actual product feature map or Store API.
    if req.operation is Operation.PAID_WRITE and req.entitlement is not Entitlement.CURRENT_SYNTHETIC:
        return Outcome.ENTITLEMENT_REQUIRED, "PAID_WITNESS_NOT_CURRENT"
    if req.availability is Availability.UNASSESSED:
        return Outcome.HOLD, "BACKEND_AUTHORITY_UNASSESSED"
    if req.availability is Availability.UNAVAILABLE:
        return Outcome.BACKEND_UNAVAILABLE, "BACKEND_UNAVAILABLE"
    return None, "EXECUTION_OBSERVATION"


def resolve(req: Request, obs: Observation | None) -> Result:
    identity = request_sha256(req)
    if req.mode is Mode.REAL:
        need(obs is None, "REAL_OBSERVATION_UNADMITTED")
        return Result(Outcome.HOLD, "REAL_AUTHORITY_UNASSESSED", False, identity)
    if obs is None:
        return Result(Outcome.HOLD, "OBSERVATION_UNASSESSED", False, identity)
    check_observation(req, obs, identity)
    if not obs.retirement_known:
        return Result(Outcome.HOLD, "RETIREMENT_UNKNOWN", False, identity)

    early, reason = prelaunch(req)
    if early is not None:
        need(
            obs.outcome is early
            and obs.exit_code != 0
            and no_source(obs)
            and no_worker(obs)
            and no_output(obs)
            and no_success(obs),
            "PRELAUNCH_SIDE_EFFECT",
        )
        return Result(early, reason, True, identity)

    wanted = geometry(req)
    if req.operation is Operation.PLAN_MEMORY:
        need(
            obs.outcome is Outcome.PLAN_ONLY
            and obs.exit_code == 0
            and no_source(obs)
            and no_worker(obs)
            and no_output(obs)
            and obs.plan_marker is True
            and obs.success_marker is False
            and obs.telemetry is None
            and exact_plan(obs.plan, wanted),
            "PLAN_ONLY_EVIDENCE",
        )
        return Result(Outcome.PLAN_ONLY, "LOGICAL_GEOMETRY_ONLY", True, identity)

    need(obs.plan is None and obs.plan_marker is False, "EXECUTION_NOT_PLAN")
    if obs.source_opened:
        need(
            obs.source_before_sha256 == req.source_sha256 == obs.source_after_sha256,
            "SOURCE_BYTE_PARITY",
        )
    else:
        need(no_source(obs), "SOURCE_ABSENT")
    if obs.worker_started:
        need(
            obs.source_opened
            and obs.backend_attempted is req.backend
            and uint(obs.workers, 1, wanted.workers)
            and uint(obs.in_flight, obs.workers, wanted.in_flight),
            "BACKEND_OR_WORKER_SCOPE",
        )
    else:
        need(no_worker(obs), "WORKER_ABSENT")
    if obs.outcome in (Outcome.FAILED, Outcome.CANCELLED):
        need(
            obs.exit_code != 0 and no_output(obs) and no_success(obs),
            "UNSUCCESSFUL_COMMIT_OR_MARKER",
        )
        return Result(obs.outcome, "KNOWN_UNSUCCESSFUL", True, identity)
    need(
        obs.outcome is Outcome.SUCCESS
        and obs.exit_code == 0
        and obs.worker_started
        and obs.source_opened
        and obs.success_marker is True,
        "SUCCESS_TERMINAL",
    )
    if req.operation in (Operation.FREE_RECOVER, Operation.PAID_WRITE):
        # Recovery input may be an archive/carrier, unlike its exported bytes.
        # A paid write instead binds its cold-restored source bytes.
        expected_cold = req.expected_output_sha256 if req.operation is Operation.FREE_RECOVER else req.source_sha256
        need(
            obs.output_committed is True
            and obs.output_bytes == req.expected_output_bytes
            and obs.output_sha256 == req.expected_output_sha256
            and obs.cold_recovery_sha256 == expected_cold,
            "OUTPUT_AND_COLD_PARITY",
        )
    else:
        need(no_output(obs), "READ_ONLY_OUTPUT")
    if obs.telemetry is not None:
        t = obs.telemetry
        need(
            strong(t.request_sha256)
            and t.request_sha256 == identity
            and uint(t.generation, req.generation, req.generation)
            and type(t.backend) is Backend
            and t.backend is req.backend
            and uint(t.logical_bytes, req.logical_bytes, req.logical_bytes),
            "CURRENT_TELEMETRY",
        )
    return Result(Outcome.SUCCESS, "SYNTHETIC_OUTCOME_ONLY", True, identity)


class OneObservation:
    """One-use model latch; errors and unknown retirement consume it too."""

    def __init__(self, req: Request):
        self._identity = request_sha256(req)
        self._request = req
        self._used = False

    def observe(self, obs: Observation | None) -> Result:
        need(self._used is False, "OBSERVATION_ALREADY_CONSUMED")
        self._used = True
        need(request_sha256(self._request) == self._identity, "REQUEST_CHANGED")
        return resolve(self._request, obs)
