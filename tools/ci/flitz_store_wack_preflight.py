"""Original Store WACK stock/session point preflight, not certification.

A trusted external caller owns the fixed Windows metadata observation. This
module validates only the closed value shape; it never authenticates the
producer, reads a path, invokes WACK, grants authority or certifies a package.
The existing source-preflight relation remains a separate unchanged method.
A developer machine, even under a fresh user, is not a clean-image dependency
proof. Future disposable-image package install/launch/runtime closure and a
separate local WACK package report with individual run/skip reasons are distinct
acceptance lanes; neither is observed or authorized by this point.
"""

from __future__ import annotations

import json
import re

SCHEMA = "flitz-store-wack-stock-session-preflight/1"
MAX_JSON = 16 * 1024
MAX_DEPTH = 8
MAX_ROLE_BYTES = 4 * 1024 * 1024
MAX_TOTAL_BYTES = 3 * MAX_ROLE_BYTES
MIN_FREE_KIB = 12 * 1024 * 1024
MAX_CPU = 40
ROLES = ("WACK_APP_CERT", "WACK_UI", "WACK_MAKEAPPX")
PE_KINDS = ("PE32_X86", "PE32_PLUS_X64", "PE32_PLUS_ARM64", "PE_OTHER_UNASSESSED")
UNKNOWN = "UNASSESSED"
UNKNOWN_FIELDS = ("activeWtsSession", "fileId", "authenticode", "runtimeClosure", "rights", "wackEligible")
SESSION_UNKNOWN = ("activeWtsSession", "effectiveElevation", "uac", "display")
NO_OPERATIONS = ("toolInvoked", "package", "install", "settings", "sign", "submission", "successor")
POINT_KEYS = {
    "state",
    "candidate",
    "roles",
    "session",
    "load",
    "knownManagedDispose",
    *UNKNOWN_FIELDS,
    *NO_OPERATIONS,
}
SESSION_KEYS = {"processSession", "userInteractive", "adminRole", *SESSION_UNKNOWN}
ROLE_KEYS = {"role", "state", "bytes", "sha256", "pe"}
LOAD_KEYS = {"phase", "cpuPercent", "freeKiB", "limit"}
BASE_PHASES = ("INITIAL", "IMMEDIATE", "PRE_SESSION", "PRE_PARENT")
ROLE_PHASES = ("PRE_ROLE_0", "PRE_ROLE_1", "PRE_ROLE_2")
UNRESOLVED = (
    "ACTIVE_WTS_SESSION_UNASSESSED",
    "EFFECTIVE_ELEVATION_UNASSESSED",
    "UAC_UNASSESSED",
    "DISPLAY_UNASSESSED",
    "STOCK_FILE_ID_UNASSESSED",
    "STOCK_AUTHENTICODE_UNASSESSED",
    "STOCK_RUNTIME_CLOSURE_UNASSESSED",
    "STOCK_RIGHTS_UNASSESSED",
    "PACKAGE_UNASSESSED",
    "CLEAN_IMAGE_DEPENDENCY_CLOSURE_UNASSESSED",
    "WACK_PACKAGE_REPORT_UNASSESSED",
    "WACK_INDIVIDUAL_TESTS_UNASSESSED",
)
HEX = re.compile(r"[0-9a-f]{64}")


class Refusal(ValueError):
    """Fixed typed shape refusal; no raw observer field is emitted."""


def need(ok: bool) -> None:
    if not ok:
        raise Refusal("WACK_POINT_SHAPE")


def exact_dict(value: object, keys: set[str]) -> dict:
    need(type(value) is dict and set(value) == keys)
    return value


def choice(value: object, allowed: tuple[str, ...]) -> str:
    need(type(value) is str and value in allowed)
    return value


def integer(value: object, low: int, high: int) -> int:
    need(type(value) is int and low <= value <= high)
    return value


def boolean(value: object) -> bool:
    need(type(value) is bool)
    return value


def duplicate_free(pairs: list[tuple[str, object]]) -> dict:
    result = {}
    for key, value in pairs:
        need(type(key) is str and key not in result)
        result[key] = value
    return result


def refuse_constant(_: str) -> None:
    raise Refusal("WACK_POINT_SHAPE")


def bounded_document(raw: bytes) -> dict:
    need(type(raw) is bytes and 0 < len(raw) <= MAX_JSON and raw.isascii())
    # Cap syntax depth before invoking the JSON decoder. Strings and escapes
    # are tracked so literal brace characters cannot alter the depth bound.
    depth = 0
    quoted = False
    escaped = False
    for byte in raw:
        if quoted:
            if escaped:
                escaped = False
            elif byte == 92:
                escaped = True
            elif byte == 34:
                quoted = False
        elif byte == 34:
            quoted = True
        elif byte in (91, 123):
            depth += 1
            need(depth <= MAX_DEPTH)
        elif byte in (93, 125):
            depth -= 1
            need(depth >= 0)
    need(depth == 0 and not quoted and not escaped)
    return exact_dict(
        json.loads(raw.decode("ascii"), object_pairs_hook=duplicate_free, parse_constant=refuse_constant),
        POINT_KEYS,
    )


def boundary() -> dict:
    """No metadata point can authorize a run, installation or claim."""
    return {
        "wackEligible": UNKNOWN,
        "storeCertification": UNKNOWN,
        "cleanImageDependencyClosure": UNKNOWN,
        "cleanImageAcceptance": UNKNOWN,
        "wackPackageReport": UNKNOWN,
        "wackIndividualTests": UNKNOWN,
        "cleanImageTestAuthorized": False,
        "packageReady": False,
        "invocationAuthorized": False,
        "toolInvoked": False,
        "packageExecution": False,
        "installation": False,
        "settingsChanged": False,
        "signing": False,
        "submission": False,
        "releaseAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "existingSourcePreflightRetained": True,
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "physicalAuthority": "EXTERNAL_PRECONDITION",
    }


def invalid() -> dict:
    return {
        "schema": SCHEMA,
        "state": "HOLD",
        "reason": "WACK_POINT_INVALID",
        "observationValidated": False,
        "stockStatus": UNKNOWN,
        "adminStatus": UNKNOWN,
        "processSession": UNKNOWN,
        "userInteractive": UNKNOWN,
        "blockers": ["WACK_POINT_INVALID"],
        **boundary(),
    }


def classify_point(raw: bytes) -> dict:
    """Validate a completed, read-only point; all results remain HOLD.

    Shape-valid input is not proof of actual Windows observation or trust.
    Admin-role membership is not effective elevation; a nonzero process
    session is not an active WTS session. Never infer eligibility.
    """
    try:
        doc = bounded_document(raw)
        choice(doc["state"], ("OBSERVED_INERT_ONLY",))
        candidate = choice(doc["candidate"], ("STOCK_PRESENT_CANDIDATE", "STOCK_INCOMPLETE"))
        for field in UNKNOWN_FIELDS:
            choice(doc[field], (UNKNOWN,))
        for field in NO_OPERATIONS:
            need(boolean(doc[field]) is False)
        rows = doc["roles"]
        need(type(rows) is list and len(rows) == len(ROLES))
        present = []
        missing = []
        ancestor_ordinals = []
        pe_unassessed = False
        total = 0
        for row, role in zip(rows, ROLES, strict=True):
            need(type(row) is dict and type(row.get("state")) is str)
            state = choice(row["state"], ("PRESENT_METADATA_ONLY", "ABSENT_LEAF", "ABSENT_ANCESTOR"))
            expected = ROLE_KEYS | ({"ancestorOrdinal"} if state == "ABSENT_ANCESTOR" else set())
            exact_dict(row, expected)
            choice(row["role"], (role,))
            if state == "PRESENT_METADATA_ONLY":
                extent = integer(row["bytes"], 1, MAX_ROLE_BYTES)
                digest = row["sha256"]
                need(type(digest) is str and HEX.fullmatch(digest) is not None and digest != "0" * 64)
                pe = choice(row["pe"], PE_KINDS)
                pe_unassessed |= pe == "PE_OTHER_UNASSESSED"
                need(extent <= MAX_TOTAL_BYTES - total)
                total += extent
                present.append(role)
            else:
                integer(row["bytes"], 0, 0)
                choice(row["sha256"], ("NONE",))
                choice(row["pe"], ("NONE",))
                missing.append(role)
                if state == "ABSENT_ANCESTOR":
                    ancestor_ordinals.append(integer(row["ancestorOrdinal"], 0, 4))
        # One missing fixed ancestor skips all leaf probes. Do not mix it
        # with per-leaf observations or allow conflicting ancestor ordinals.
        if ancestor_ordinals:
            need(len(ancestor_ordinals) == len(ROLES) and len(set(ancestor_ordinals)) == 1 and not present)
        need((candidate == "STOCK_PRESENT_CANDIDATE") == (len(present) == len(ROLES)))
        integer(doc["knownManagedDispose"], 2 + len(present), 2 + len(present))
        session = exact_dict(doc["session"], SESSION_KEYS)
        process_session = choice(session["processSession"], ("ZERO", "NONZERO"))
        interactive = boolean(session["userInteractive"])
        admin = boolean(session["adminRole"])
        for field in SESSION_UNKNOWN:
            choice(session[field], (UNKNOWN,))
        # The fixed actor has five admission/terminal observations when the
        # parent is missing, or eight once the three fixed leaves are entered.
        phases = BASE_PHASES + (() if ancestor_ordinals else ROLE_PHASES) + ("POST",)
        load = doc["load"]
        need(type(load) is list and len(load) == len(phases))
        for row, phase in zip(load, phases, strict=True):
            exact_dict(row, LOAD_KEYS)
            choice(row["phase"], (phase,))
            integer(row["limit"], MAX_CPU, MAX_CPU)
            integer(row["cpuPercent"], 0, MAX_CPU)
            integer(row["freeKiB"], MIN_FREE_KIB, (1 << 63) - 1)
        blockers = []
        if missing:
            blockers.append("STOCK_INCOMPLETE")
        if pe_unassessed:
            blockers.append("STOCK_PE_GEOMETRY_UNASSESSED")
        if process_session == "ZERO":
            blockers.append("SESSION_ZERO")
        if not interactive:
            blockers.append("NOT_INTERACTIVE")
        if not admin:
            blockers.append("NOT_ADMIN_ROLE")
        blockers.extend(UNRESOLVED)
        return {
            "schema": SCHEMA,
            "state": "HOLD",
            "reason": blockers[0],
            "observationValidated": True,
            "stockStatus": "INCOMPLETE" if missing else "COMPLETE_METADATA_ONLY",
            "presentRoles": present,
            "missingRoles": missing,
            "presentBytes": total,
            "adminStatus": "ADMIN_ROLE_PRESENT" if admin else "NOT_ADMIN_ROLE",
            "processSession": process_session,
            "userInteractive": interactive,
            "blockers": blockers,
            **boundary(),
        }
    except (ValueError, TypeError, KeyError, OverflowError, RecursionError):
        return invalid()
