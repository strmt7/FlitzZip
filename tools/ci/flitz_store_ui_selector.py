"""Common Store private UI selector and apartment receipt, synthetic only.

Exact owned-root, sibling-path and lifetime relations. No UI Automation, COM,
keyboard, filesystem, process, package or entitlement operation. The externally
selected fixture pins are not real UI or Store authority.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from enum import StrEnum
from hashlib import sha256

import flitz_private_store_evidence as shadow
import flitz_store_audit_contract as contract

SCHEMA = "flitz.private-ui-selector/1"
MAX_ROWS = 256
MAX_DEPTH = 12
MAX_CHILDREN = 32
MAX_RUNTIME_ID = 16
MAX_SNAPSHOT_BYTES = 131072
MAX_LIFECYCLE_BYTES = 8192
ID = re.compile(r"[A-Za-z0-9_.:-]{1,64}", re.ASCII)


class Refusal(ValueError):
    """Fixed diagnostic only; no element, path or external strings."""


class Control(StrEnum):
    WINDOW = "WINDOW"
    PANE = "PANE"
    BUTTON = "BUTTON"
    EDIT = "EDIT"
    TEXT = "TEXT"
    LIST = "LIST"
    LIST_ITEM = "LIST_ITEM"
    CHECK_BOX = "CHECK_BOX"
    COMBO_BOX = "COMBO_BOX"
    STATUS_BAR = "STATUS_BAR"
    PROGRESS_BAR = "PROGRESS_BAR"


class Pattern(StrEnum):
    INVOKE = "INVOKE"
    VALUE = "VALUE"
    TOGGLE = "TOGGLE"
    SELECTION_ITEM = "SELECTION_ITEM"
    EXPAND_COLLAPSE = "EXPAND_COLLAPSE"
    SCROLL_ITEM = "SCROLL_ITEM"
    RANGE_VALUE = "RANGE_VALUE"


class Phase(StrEnum):
    NEW = "NEW"
    COM_MTA_READY = "COM_MTA_READY"
    ROOT_HELD = "ROOT_HELD"
    EVENT_REGISTERED = "EVENT_REGISTERED"
    ACTION_OBSERVATION = "ACTION_OBSERVATION"
    EVENT_REMOVED = "EVENT_REMOVED"
    ELEMENTS_RELEASED = "ELEMENTS_RELEASED"
    APARTMENT_RETIRED = "APARTMENT_RETIRED"


class Outcome(StrEnum):
    SYNTHETIC_SELECTOR_RELATION = "SYNTHETIC_SELECTOR_RELATION"
    HOLD = "HOLD"


@dataclass(frozen=True)
class WindowScope:
    context_sha256: str
    launch_sha256: str
    desktop_sha256: str
    process_birth_sha256: str
    pid: int
    hwnd: int
    root_generation: int
    capture_generation: int
    apartment_generation: int
    origin_thread: int
    worker_generation: int


@dataclass(frozen=True)
class Element:
    ordinal: int
    parent: int | None
    pid: int
    hwnd: int | None
    runtime_id: tuple[int, ...]
    automation_id: str
    control: Control
    patterns: tuple[Pattern, ...]
    enabled: bool
    offscreen: bool


@dataclass(frozen=True)
class Snapshot:
    window: WindowScope
    sample: int
    rows: tuple[Element, ...]
    complete: bool
    unique_owned_root: bool


@dataclass(frozen=True)
class Step:
    automation_id: str
    control: Control


@dataclass(frozen=True)
class SelectorRequest:
    window: WindowScope
    steps: tuple[Step, ...]
    pattern: Pattern
    before_sha256: str
    after_sha256: str
    lifecycle_sha256: str


@dataclass(frozen=True)
class LifecycleStep:
    phase: Phase
    origin_thread: int
    apartment_generation: int
    worker_generation: int
    capture_generation: int


@dataclass(frozen=True)
class Lifecycle:
    window: WindowScope
    steps: tuple[LifecycleStep, ...]
    mta: bool
    windowless: bool
    handlers_serial: bool
    handler_generation_current: bool
    compare_succeeded: bool
    compare_same: bool
    handler_removed: bool
    elements_released: bool
    worker_retired: bool


@dataclass(frozen=True)
class Evidence:
    before: Snapshot
    after: Snapshot
    lifecycle: Lifecycle


@dataclass(frozen=True)
class Result:
    state: Outcome
    reason: str
    context_sha256: str
    before_rows: int = 0
    after_rows: int = 0
    selector_depth: int = 0
    actual_ui_authority: bool = False
    action_authorized: bool = False
    keyboard_assessed: bool = False
    narrator_assessed: bool = False
    accessibility_certified: bool = False
    package_authorized: bool = False
    store_certified: bool = False


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def uint(value: object, maximum: int, code: str) -> None:
    need(type(value) is int and 1 <= value <= maximum, code)


def flag(value: object, code: str) -> None:
    need(type(value) is bool, code)


def hex_digest(value: object, code: str) -> str:
    try:
        return contract.digest(value, code)
    except contract.Refusal:
        raise Refusal(code) from None


def check_window(window: WindowScope) -> None:
    need(type(window) is WindowScope, "UI_WINDOW_TYPE")
    for value in (window.context_sha256, window.launch_sha256, window.desktop_sha256, window.process_birth_sha256):
        hex_digest(value, "UI_WINDOW_DIGEST")
    uint(window.pid, 2**32 - 1, "UI_PID")
    uint(window.hwnd, 2**64 - 1, "UI_HWND")
    uint(window.origin_thread, 2**32 - 1, "UI_THREAD")
    for value in (
        window.root_generation,
        window.capture_generation,
        window.apartment_generation,
        window.worker_generation,
    ):
        uint(value, 2**64 - 1, "UI_GENERATION")


def window_dict(window: WindowScope) -> dict[str, object]:
    check_window(window)
    return {
        "context": window.context_sha256,
        "launch": window.launch_sha256,
        "desktop": window.desktop_sha256,
        "process_birth": window.process_birth_sha256,
        "pid": window.pid,
        "hwnd": window.hwnd,
        "root_generation": window.root_generation,
        "capture_generation": window.capture_generation,
        "apartment_generation": window.apartment_generation,
        "origin_thread": window.origin_thread,
        "worker_generation": window.worker_generation,
    }


def check_id(value: object, optional: bool) -> None:
    need(type(value) is str and (optional and value == "" or ID.fullmatch(value) is not None), "UI_AUTOMATION_ID")


def check_element(row: Element, ordinal: int, window: WindowScope) -> None:
    need(type(row) is Element and type(row.ordinal) is int and row.ordinal == ordinal, "UI_ROW_ORDER")
    need(type(row.control) is Control, "UI_CONTROL")
    uint(row.pid, 2**32 - 1, "UI_ELEMENT_PID")
    need(row.pid == window.pid, "UI_FOREIGN_PID")
    if row.hwnd is not None:
        uint(row.hwnd, 2**64 - 1, "UI_ELEMENT_HWND")
    if ordinal == 0:
        need(row.parent is None and row.hwnd == window.hwnd and row.control is Control.WINDOW, "UI_ROOT")
    else:
        need(type(row.parent) is int and 0 <= row.parent < ordinal, "UI_PARENT")
    need(type(row.runtime_id) is tuple and 1 <= len(row.runtime_id) <= MAX_RUNTIME_ID, "UI_RUNTIME_ID")
    need(all(type(v) is int and -(2**31) <= v < 2**31 for v in row.runtime_id), "UI_RUNTIME_ID")
    check_id(row.automation_id, True)
    need(type(row.patterns) is tuple and len(row.patterns) <= len(Pattern), "UI_PATTERNS")
    need(all(type(p) is Pattern for p in row.patterns), "UI_PATTERNS")
    need(tuple(sorted(set(row.patterns), key=lambda p: p.value)) == row.patterns, "UI_PATTERNS")
    flag(row.enabled, "UI_ELEMENT_FLAG")
    flag(row.offscreen, "UI_ELEMENT_FLAG")


def checked_tree(snapshot: Snapshot) -> tuple[tuple[int, ...], ...]:
    need(type(snapshot) is Snapshot, "UI_SNAPSHOT_TYPE")
    check_window(snapshot.window)
    need(type(snapshot.sample) is int and snapshot.sample in (1, 2), "UI_SAMPLE")
    flag(snapshot.complete, "UI_COMPLETENESS")
    flag(snapshot.unique_owned_root, "UI_COMPLETENESS")
    need(snapshot.complete and snapshot.unique_owned_root, "UI_INCOMPLETE_TREE")
    need(type(snapshot.rows) is tuple and 1 <= len(snapshot.rows) <= MAX_ROWS, "UI_ROW_CAP")
    children: list[list[int]] = [[] for _ in snapshot.rows]
    depths: list[int] = []
    runtime_ids: set[tuple[int, ...]] = set()
    sibling_ids: set[tuple[int, str]] = set()
    for ordinal, row in enumerate(snapshot.rows):
        check_element(row, ordinal, snapshot.window)
        need(row.runtime_id not in runtime_ids, "UI_DUPLICATE_RUNTIME_ID")
        runtime_ids.add(row.runtime_id)
        if ordinal == 0:
            depths.append(0)
            continue
        parent = row.parent
        # The strict row validator established a preceding integer parent.
        need(type(parent) is int, "UI_PARENT")
        need(len(children[parent]) < MAX_CHILDREN, "UI_CHILD_CAP")
        children[parent].append(ordinal)
        depth = depths[parent] + 1
        need(depth <= MAX_DEPTH, "UI_DEPTH_CAP")
        depths.append(depth)
        if row.automation_id:
            key = parent, row.automation_id
            # Duplicate ID is ambiguous even if control types differ.
            need(key not in sibling_ids, "UI_DUPLICATE_SIBLING_ID")
            sibling_ids.add(key)
    return tuple(tuple(items) for items in children)


def snapshot_sha256(snapshot: Snapshot) -> str:
    checked_tree(snapshot)
    body = contract.canonical(
        {
            "schema": SCHEMA,
            "window": window_dict(snapshot.window),
            "sample": snapshot.sample,
            "complete": snapshot.complete,
            "unique_owned_root": snapshot.unique_owned_root,
            "rows": [
                {
                    "ordinal": r.ordinal,
                    "parent": r.parent,
                    "pid": r.pid,
                    "hwnd": r.hwnd,
                    "runtime_id": list(r.runtime_id),
                    "automation_id": r.automation_id,
                    "control": r.control.value,
                    "patterns": [p.value for p in r.patterns],
                    "enabled": r.enabled,
                    "offscreen": r.offscreen,
                }
                for r in snapshot.rows
            ],
        }
    )
    need(0 < len(body) <= MAX_SNAPSHOT_BYTES, "UI_SNAPSHOT_BYTES")
    return sha256(body).hexdigest()


def check_selector(request: SelectorRequest) -> None:
    need(type(request) is SelectorRequest, "UI_REQUEST_TYPE")
    check_window(request.window)
    need(type(request.steps) is tuple and 1 <= len(request.steps) <= MAX_DEPTH, "UI_SELECTOR_DEPTH")
    for step in request.steps:
        need(type(step) is Step and type(step.control) is Control, "UI_STEP_TYPE")
        check_id(step.automation_id, False)
    need(type(request.pattern) is Pattern, "UI_SELECTOR_PATTERN")
    for value in (request.before_sha256, request.after_sha256, request.lifecycle_sha256):
        hex_digest(value, "UI_RECEIPT_PIN")


def selected_element(snapshot: Snapshot, request: SelectorRequest) -> Element:
    check_selector(request)
    children = checked_tree(snapshot)
    need(snapshot.window == request.window, "UI_FOREIGN_WINDOW")
    current = 0
    need(snapshot.rows[current].enabled and not snapshot.rows[current].offscreen, "UI_SELECTOR_ANCESTOR")
    for ordinal, step in enumerate(request.steps, 1):
        candidates = tuple(i for i in children[current] if snapshot.rows[i].automation_id == step.automation_id)
        need(len(candidates) == 1, "UI_SELECTOR_MISSING_OR_AMBIGUOUS")
        current = candidates[0]
        need(snapshot.rows[current].control is step.control, "UI_SELECTOR_CONTROL")
        if ordinal < len(request.steps):
            ancestor = snapshot.rows[current]
            need(ancestor.enabled and not ancestor.offscreen, "UI_SELECTOR_ANCESTOR")
    row = snapshot.rows[current]
    need(row.enabled and not row.offscreen and request.pattern in row.patterns, "UI_SELECTOR_UNAVAILABLE")
    return row


def check_lifecycle(life: Lifecycle) -> None:
    need(type(life) is Lifecycle, "UI_LIFECYCLE_TYPE")
    check_window(life.window)
    need(type(life.steps) is tuple and len(life.steps) == len(Phase), "UI_LIFECYCLE_ROSTER")
    for step, expected in zip(life.steps, Phase, strict=True):
        need(type(step) is LifecycleStep and type(step.phase) is Phase and step.phase is expected, "UI_LIFECYCLE_ORDER")
        uint(step.origin_thread, 2**32 - 1, "UI_LIFECYCLE_THREAD")
        for value in (step.apartment_generation, step.worker_generation, step.capture_generation):
            uint(value, 2**64 - 1, "UI_LIFECYCLE_GENERATION")
        need(
            step.origin_thread == life.window.origin_thread
            and step.apartment_generation == life.window.apartment_generation
            and step.worker_generation == life.window.worker_generation
            and step.capture_generation == life.window.capture_generation,
            "UI_LIFECYCLE_FOREIGN_THREAD",
        )
    for value in (
        life.mta,
        life.windowless,
        life.handlers_serial,
        life.handler_generation_current,
        life.compare_succeeded,
        life.compare_same,
        life.handler_removed,
        life.elements_released,
        life.worker_retired,
    ):
        flag(value, "UI_LIFECYCLE_FLAG")


def lifecycle_sha256(life: Lifecycle) -> str:
    check_lifecycle(life)
    body = contract.canonical(
        {
            "schema": SCHEMA,
            "window": window_dict(life.window),
            "steps": [
                {
                    "phase": s.phase.value,
                    "origin_thread": s.origin_thread,
                    "apartment_generation": s.apartment_generation,
                    "worker_generation": s.worker_generation,
                    "capture_generation": s.capture_generation,
                }
                for s in life.steps
            ],
            "mta": life.mta,
            "windowless": life.windowless,
            "handlers_serial": life.handlers_serial,
            "handler_generation_current": life.handler_generation_current,
            "compare_succeeded": life.compare_succeeded,
            "compare_same": life.compare_same,
            "handler_removed": life.handler_removed,
            "elements_released": life.elements_released,
            "worker_retired": life.worker_retired,
        }
    )
    need(0 < len(body) <= MAX_LIFECYCLE_BYTES, "UI_LIFECYCLE_BYTES")
    return sha256(body).hexdigest()


def resolve(ctx: contract.AuditContext, request: SelectorRequest | None, evidence: Evidence | None) -> Result:
    try:
        identity = contract.context_sha256(ctx)
    except contract.Refusal:
        raise Refusal("UI_AUDIT_CONTEXT") from None
    if ctx.shadow.mode is shadow.Mode.REAL:
        need(request is None and evidence is None, "UI_REAL_ADAPTER_REQUIRED")
        return Result(Outcome.HOLD, "UI_REAL_UNASSESSED", identity)
    if ctx.shadow.phase is not shadow.Phase.PRIVATE_TEST:
        need(request is None and evidence is None, "UI_PHASE_UNADMITTED")
        return Result(Outcome.HOLD, "UI_PHASE_UNASSESSED", identity)
    if request is None or evidence is None:
        # A partial receipt cannot stand in for its absent counterpart.
        return Result(Outcome.HOLD, "UI_EVIDENCE_UNASSESSED", identity)
    check_selector(request)
    need(request.window.context_sha256 == identity, "UI_CONTEXT_BINDING")
    need(type(evidence) is Evidence, "UI_EVIDENCE_TYPE")
    before, after, life = evidence.before, evidence.after, evidence.lifecycle
    need(snapshot_sha256(before) == request.before_sha256, "UI_BEFORE_PIN")
    need(snapshot_sha256(after) == request.after_sha256, "UI_AFTER_PIN")
    need(lifecycle_sha256(life) == request.lifecycle_sha256, "UI_LIFECYCLE_PIN")
    need(before.sample == 1 and after.sample == 2, "UI_SAMPLE_ORDER")
    need(before.window == after.window == life.window == request.window, "UI_FOREIGN_WINDOW")
    if not (life.mta and life.windowless and life.handlers_serial and life.handler_generation_current):
        return Result(Outcome.HOLD, "UI_APARTMENT_UNASSESSED", identity)
    if not (life.handler_removed and life.elements_released and life.worker_retired):
        return Result(Outcome.HOLD, "UI_RETIREMENT_UNKNOWN", identity)
    first, last = selected_element(before, request), selected_element(after, request)
    # Runtime identifiers are opaque and this comparison is only inside a
    # matched synthetic capture scope. It is not a real CompareElements call.
    if not (life.compare_succeeded and life.compare_same and first.runtime_id == last.runtime_id):
        return Result(Outcome.HOLD, "UI_ELEMENT_IDENTITY_UNASSESSED", identity)
    return Result(
        Outcome.SYNTHETIC_SELECTOR_RELATION,
        "UI_SYNTHETIC_PATH_AND_LIFETIME",
        identity,
        len(before.rows),
        len(after.rows),
        len(request.steps),
    )


class OneObservation:
    """Single-use fixture gate, not a concurrent process or COM lease."""

    def __init__(self) -> None:
        self._used = False

    def consume(self, ctx: contract.AuditContext, request: SelectorRequest | None, evidence: Evidence | None) -> Result:
        need(not self._used, "UI_OBSERVATION_CONSUMED")
        self._used = True
        return resolve(ctx, request, evidence)
