"""Shared fixed Gitleaks source policy and private count-only receipt relation.

This module never acquires an image, creates/starts a container, reads a report,
executes a process or establishes stock/rights/scan authority. Its caller must
independently hold the exact source, configuration, local image and report,
prove the complete source/ref/stock/image/owner repetitions and retire every
container/client/file owner before a receipt can be considered. Existing
FlitzZip scans are separate and unchanged.
"""

from __future__ import annotations

import hashlib
import json
import math
import re
import tomllib
from dataclasses import dataclass

REPOSITORIES = frozenset({"strmt7/FlitzZip", "strmt7/FlitzFS", "strmt7/FlitzRAM"})
LANES = ("git", "dir")
# The current repo formats are fixed; actual supplier SHA-256 history support
# is separately unqualified. A 64-digit report row is only a pure relation.
NATIVE_WIDTH = {"sha1": 40, "sha256": 64}
REPO_NATIVE_FORMAT = {
    "strmt7/FlitzZip": "sha1",
    "strmt7/FlitzFS": "sha1",
    "strmt7/FlitzRAM": "sha256",
}
SUPPLIER_VERSION = "8.30.1"
SUPPLIER_IMAGE = (
    "ghcr.io/gitleaks/gitleaks:v8.30.1@sha256:b109bc5f8f76a38196a3e413704fc5b9e3c32360bce4e4b603bd6f45b3721dbb"
)
ZIP_CONFIG_PIN = (824, "763678e8329a5bcbf2fb5db18ac29bf44489e30ce0d3d7cd7fd61e0975df6e5b")
DEFAULT_CONFIG = b'title = "Flitz shared default secret scan"\n\n[extend]\nuseDefault = true\n'
DEFAULT_CONFIG_PIN = (71, "3f81ad71d0c42b252342804d81fe4c6f58673a7007ea90f138915760a94c9ee7")
MAX_REPORT = 16 * 1024 * 1024
MAX_FINDINGS = 10000
MAX_FIELDS = 128
MAX_DEPTH = 12

REASONS = frozenset(
    {
        "SCOPE",
        "CONFIG_PIN",
        "CONFIG_SHAPE",
        "IGNORE_NOT_ABSENT",
        "STAGE",
        "OWNER",
        "PLAN",
        "PROOF",
        "REPORT_ABSENT",
        "REPORT_EXTENT",
        "REPORT_DEPTH",
        "REPORT_SHAPE",
        "REPORT_REDACTION",
        "NATIVE_WIDTH",
        "SCANNER_EXIT",
        "RESULT_CONTRADICTION",
        "FINDINGS",
        "NO_FINDINGS",
        "UNCLASSIFIED",
    }
)


class Refusal(ValueError):
    """Finite refusal only; never carry a report field, raw stream or arbitrary path."""

    def __init__(self, reason: str) -> None:
        self.reason = reason if type(reason) is str and reason in REASONS else "UNCLASSIFIED"
        super().__init__(self.reason)


def need(ok: bool, reason: str) -> None:
    if not ok:
        raise Refusal(reason)


def pin(raw: bytes) -> tuple[int, str]:
    return len(raw), hashlib.sha256(raw).hexdigest()


def native_hex(value: object, width: int) -> bool:
    return type(value) is str and len(value) == width and re.fullmatch(r"[0-9a-f]+", value) is not None


@dataclass(frozen=True)
class Scope:
    repository: str
    lane: str
    native_format: str
    head: str
    tree: str
    refs_sha256: str


def scope_ok(scope: object) -> bool:
    return (
        type(scope) is Scope
        and type(scope.repository) is str
        and scope.repository in REPOSITORIES
        and type(scope.lane) is str
        and scope.lane in LANES
        and type(scope.native_format) is str
        and scope.native_format == REPO_NATIVE_FORMAT[scope.repository]
        and native_hex(scope.head, NATIVE_WIDTH[scope.native_format])
        and native_hex(scope.tree, NATIVE_WIDTH[scope.native_format])
        and native_hex(scope.refs_sha256, 64)
        and any(ch != "0" for ch in scope.head)
        and any(ch != "0" for ch in scope.tree)
        and any(ch != "0" for ch in scope.refs_sha256)
    )


def config_pin(repository: str) -> tuple[int, str]:
    need(type(repository) is str and repository in REPOSITORIES, "SCOPE")
    return ZIP_CONFIG_PIN if repository == "strmt7/FlitzZip" else DEFAULT_CONFIG_PIN


def config_ok(repository: str, raw: bytes) -> None:
    """Admit only the exact existing ZIP policy or the exact no-allowlist default."""
    expected = config_pin(repository)
    need(type(raw) is bytes and len(raw) == expected[0] and pin(raw) == expected, "CONFIG_PIN")
    try:
        value = tomllib.loads(raw.decode("ascii"))
    except (ValueError, RecursionError, OverflowError):
        raise Refusal("CONFIG_SHAPE") from None
    need(type(value) is dict and value.get("extend") == {"useDefault": True}, "CONFIG_SHAPE")
    need(type(value["extend"]["useDefault"]) is bool, "CONFIG_SHAPE")
    if repository != "strmt7/FlitzZip":
        need(raw == DEFAULT_CONFIG and set(value) == {"title", "extend"}, "CONFIG_SHAPE")
        need(value["title"] == "Flitz shared default secret scan", "CONFIG_SHAPE")
        return
    need(set(value) == {"title", "extend", "rules"}, "CONFIG_SHAPE")
    need(value["title"] == "FlitzZip reviewed public source checksums", "CONFIG_SHAPE")
    rules = value["rules"]
    need(type(rules) is list and len(rules) == 1, "CONFIG_SHAPE")
    rule = rules[0]
    need(type(rule) is dict and set(rule) == {"id", "allowlists"} and rule["id"] == "generic-api-key", "CONFIG_SHAPE")
    rows = rule["allowlists"]
    need(type(rows) is list and len(rows) == 2, "CONFIG_SHAPE")
    for row in rows:
        need(
            type(row) is dict and set(row) == {"description", "condition", "regexTarget", "paths", "regexes"},
            "CONFIG_SHAPE",
        )
        need(row["condition"] == "AND" and row["regexTarget"] == "line", "CONFIG_SHAPE")
        need(type(row["description"]) is str and bool(row["description"]), "CONFIG_SHAPE")
        for key in ("paths", "regexes"):
            need(type(row[key]) is list and len(row[key]) == 1 and type(row[key][0]) is str, "CONFIG_SHAPE")


@dataclass(frozen=True)
class Intent:
    scope: Scope
    nonce: str
    uid: int
    gid: int
    config_identity: tuple[int, str]
    stage: str
    container_name: str
    report_leaf: str
    create_argv: tuple[str, ...]
    authority: str = "NONE_SOURCE_INTENT_ONLY"


def owner_ok(uid: object, gid: object) -> bool:
    return type(uid) is int and type(gid) is int and 0 < uid <= 2147483647 and 0 < gid <= 2147483647


def nonce_ok(nonce: object) -> bool:
    return type(nonce) is str and re.fullmatch(r"[A-Za-z0-9]{8}", nonce) is not None


def intent_geometry(scope: Scope, nonce: str, uid: int, gid: int) -> Intent:
    need(scope_ok(scope), "SCOPE")
    need(nonce_ok(nonce), "STAGE")
    need(owner_ok(uid, gid), "OWNER")
    repo = scope.repository.split("/")[1]
    stage = "/home/runner/work/_temp/flitz-gitleaks-private-" + nonce
    root = f"/home/runner/work/{repo}/{repo}"
    container_name = "flitz-gitleaks-" + repo.lower() + "-" + scope.lane + "-" + nonce
    report_leaf = "gitleaks-" + scope.lane + ".json"
    create = (
        "/usr/bin/docker",
        "create",
        "--pull=never",
        "--network=none",
        "--read-only",
        "--cap-drop=ALL",
        "--security-opt=no-new-privileges",
        "--log-driver=none",
        "--pids-limit=128",
        "--memory=1g",
        "--memory-swap=1g",
        "--cpus=1",
        "--user",
        f"{uid}:{gid}",
        "--name",
        container_name,
        "--workdir=/repo",
        "--mount",
        f"type=bind,src={root},dst=/repo,readonly,bind-recursive=readonly",
        "--mount",
        f"type=bind,src={stage},dst=/private-report,bind-recursive=disabled",
        "--env=HOME=/nonexistent",
        "--env=GIT_CONFIG_NOSYSTEM=1",
        "--env=GIT_CONFIG_GLOBAL=/dev/null",
        "--env=GIT_OPTIONAL_LOCKS=0",
        "--env=GIT_TERMINAL_PROMPT=0",
        "--entrypoint=/usr/bin/gitleaks",
        SUPPLIER_IMAGE,
        scope.lane,
        ".",
        "--config=/repo/.github/gitleaks.toml",
        "--gitleaks-ignore-path=/private-report/.gitleaksignore-not-present",
        "--ignore-gitleaks-allow",
        "--redact=100",
        "--exit-code=1",
        "--no-banner",
        "--log-level=error",
        "--report-format=json",
        "--report-path=/private-report/" + report_leaf,
        "--max-target-megabytes=0",
        "--max-decode-depth=5",
        "--max-archive-depth=0",
        "--timeout=600",
    )
    return Intent(scope, nonce, uid, gid, config_pin(scope.repository), stage, container_name, report_leaf, create)


def intent(scope: Scope, config: bytes, nonce: str, uid: int, gid: int, ignore_absent: bool) -> Intent:
    """Generate an inert closed argv relation, not permission to call Docker."""
    need(scope_ok(scope), "SCOPE")
    config_ok(scope.repository, config)
    need(ignore_absent is True, "IGNORE_NOT_ABSENT")
    return intent_geometry(scope, nonce, uid, gid)


def intent_ok(plan: object) -> bool:
    if type(plan) is not Intent or not scope_ok(plan.scope):
        return False
    if not nonce_ok(plan.nonce) or not owner_ok(plan.uid, plan.gid):
        return False
    if (
        type(plan.config_identity) is not tuple
        or len(plan.config_identity) != 2
        or type(plan.config_identity[0]) is not int
        or type(plan.config_identity[1]) is not str
    ):
        return False
    if not all(type(value) is str for value in (plan.stage, plan.container_name, plan.report_leaf, plan.authority)):
        return False
    if type(plan.create_argv) is not tuple or not all(type(value) is str for value in plan.create_argv):
        return False
    return plan == intent_geometry(plan.scope, plan.nonce, plan.uid, plan.gid)


def strict_pairs(pairs: list[tuple[str, object]]) -> dict[str, object]:
    need(len(pairs) <= MAX_FIELDS, "REPORT_SHAPE")
    out: dict[str, object] = {}
    for key, value in pairs:
        need(key not in out, "REPORT_SHAPE")
        out[key] = value
    return out


def reject_constant(_value: str) -> object:
    raise Refusal("REPORT_SHAPE")


def bound_json(raw: bytes) -> None:
    need(type(raw) is bytes and 0 < len(raw) <= MAX_REPORT, "REPORT_EXTENT")
    depth = 0
    quoted = escaped = False
    for char in raw:
        if quoted:
            if escaped:
                escaped = False
            elif char == 92:
                escaped = True
            elif char == 34:
                quoted = False
        elif char == 34:
            quoted = True
        elif char in (91, 123):
            depth += 1
            need(depth <= MAX_DEPTH, "REPORT_DEPTH")
        elif char in (93, 125):
            depth -= 1
            need(depth >= 0, "REPORT_DEPTH")
    need(depth == 0 and not quoted and not escaped, "REPORT_DEPTH")


REQUIRED_FINDING = frozenset(
    {
        "RuleID",
        "Description",
        "StartLine",
        "EndLine",
        "StartColumn",
        "EndColumn",
        "Match",
        "Secret",
        "File",
        "SymlinkFile",
        "Commit",
        "Entropy",
        "Author",
        "Email",
        "Date",
        "Message",
        "Tags",
        "Fingerprint",
    }
)
OPTIONAL_FINDING = frozenset({"Link", "Fragment"})
COORDINATES = frozenset({"StartLine", "EndLine", "StartColumn", "EndColumn"})


def report_count(scope: Scope, raw: bytes) -> int:
    """Return only the row count, never a secret, path, identity, raw value or report hash."""
    need(scope_ok(scope), "SCOPE")
    bound_json(raw)
    try:
        report = json.loads(raw.decode("utf-8"), object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    except (ValueError, RecursionError, OverflowError):
        raise Refusal("REPORT_SHAPE") from None
    if report is None:  # Go nil slice. Positive scope/exit/lifetime is separately required.
        return 0
    need(type(report) is list and len(report) <= MAX_FINDINGS, "REPORT_SHAPE")
    for row in report:
        need(
            type(row) is dict and row.keys() >= REQUIRED_FINDING and row.keys() <= REQUIRED_FINDING | OPTIONAL_FINDING,
            "REPORT_SHAPE",
        )
        strings = REQUIRED_FINDING - COORDINATES - {"Tags", "Entropy"}
        need(all(type(row[k]) is str and len(row[k]) <= 1048576 for k in strings), "REPORT_SHAPE")
        need(row["Secret"] == "REDACTED", "REPORT_REDACTION")
        for key in COORDINATES:
            need(type(row[key]) is int and 0 <= row[key] <= 2147483647, "REPORT_SHAPE")
        need(row["StartLine"] <= row["EndLine"], "REPORT_SHAPE")
        entropy = row["Entropy"]
        need(type(entropy) in (int, float) and abs(entropy) <= 100 and math.isfinite(entropy), "REPORT_SHAPE")
        tags = row["Tags"]
        need(
            tags is None
            or (
                type(tags) is list
                and len(tags) <= MAX_FIELDS
                and all(type(value) is str and len(value) <= 4096 for value in tags)
            ),
            "REPORT_SHAPE",
        )
        commit = row["Commit"]
        if scope.lane == "git":
            need(
                native_hex(commit, NATIVE_WIDTH[scope.native_format]) and any(ch != "0" for ch in commit),
                "NATIVE_WIDTH",
            )
        else:
            need(commit == "", "NATIVE_WIDTH")
        if "Link" in row:
            need(type(row["Link"]) is str and len(row["Link"]) <= 1048576, "REPORT_SHAPE")
        if "Fragment" in row:
            need(type(row["Fragment"]) is dict, "REPORT_SHAPE")
    return len(report)


@dataclass(frozen=True)
class Proof:
    """Relation over caller-verified evidence, not a way to self-authorize a scan."""

    intent: Intent
    scanner_rc: int | None
    natural_client_exit: bool
    direct_close_known: bool
    container_spec_join: bool
    container_id_join: bool
    container_exit_join: bool
    container_removed: bool
    stock_repeat: bool
    image_repeat: bool
    source_repeat: bool
    refs_repeat: bool
    git_object_closure: bool
    git_config_closed: bool
    attribute_filters_closed: bool
    source_roster_repeat: bool
    supplier_lane_coverage: bool
    supplier_consumer_retired: bool
    config_repeat: bool
    ignore_absent_repeat: bool
    report_pre_absent: bool
    report_roster_repeat: bool
    stage_custody: bool
    mount_recursive_readonly: bool
    report_repeat: bool
    report_close_known: bool
    bounded_watchdog_retired: bool
    nonroot_owner: bool
    network_none: bool
    no_pull: bool
    no_attach_or_log: bool


def exact_rc(value: object) -> bool:
    return type(value) is int and 0 <= value <= 255


def receipt(plan: Intent, proof: Proof, raw: bytes | None) -> dict[str, object]:
    """Project a count-only typed receipt; all unknown or mismatched states remain blocking."""
    need(intent_ok(plan), "PLAN")
    scope = plan.scope
    joined = type(proof) is Proof and intent_ok(proof.intent) and proof.intent == plan
    observed_exit = joined and all(
        value is True
        for value in (
            proof.natural_client_exit,
            proof.direct_close_known,
            proof.container_id_join,
            proof.container_exit_join,
        )
    )
    rc = proof.scanner_rc if observed_exit and exact_rc(proof.scanner_rc) else None
    complete = (
        joined
        and rc is not None
        and all(
            value is True
            for value in (
                proof.natural_client_exit,
                proof.direct_close_known,
                proof.container_spec_join,
                proof.container_id_join,
                proof.container_exit_join,
                proof.container_removed,
                proof.stock_repeat,
                proof.image_repeat,
                proof.source_repeat,
                proof.refs_repeat,
                proof.git_object_closure,
                proof.git_config_closed,
                proof.attribute_filters_closed,
                proof.source_roster_repeat,
                proof.supplier_lane_coverage,
                proof.supplier_consumer_retired,
                proof.config_repeat,
                proof.ignore_absent_repeat,
                proof.report_pre_absent,
                proof.report_roster_repeat,
                proof.stage_custody,
                proof.mount_recursive_readonly,
                proof.report_repeat,
                proof.report_close_known,
                proof.bounded_watchdog_retired,
                proof.nonroot_owner,
                proof.network_none,
                proof.no_pull,
                proof.no_attach_or_log,
            )
        )
    )
    count = None
    reason, state = "PROOF", "HOLD"
    gate_rc = rc if rc is not None and rc != 0 else 78
    presence = "UNASSESSED"
    if complete:
        if rc not in (0, 1):
            reason = "SCANNER_EXIT"
        elif raw is None:
            reason, presence = "REPORT_ABSENT", "ABSENT"
        else:
            try:
                observed = report_count(scope, raw)
                if (rc == 0 and observed != 0) or (rc == 1 and observed == 0):
                    reason = "RESULT_CONTRADICTION"
                else:
                    count, presence = observed, "PRESENT"
                    if rc == 0:
                        reason, state, gate_rc = "NO_FINDINGS", "REPORT_OBSERVED_CLEAR", 0
                    else:
                        reason, state = "FINDINGS", "HOLD_FINDINGS"
            except Refusal as error:
                reason = error.reason
            except (TypeError, ValueError, OverflowError, RecursionError):
                reason = "UNCLASSIFIED"
    return {
        "schema": "FLITZ_GITLEAKS_COUNT_R1",
        "repository": scope.repository,
        "lane": scope.lane,
        "head": scope.head,
        "nativeFormat": scope.native_format,
        "scannerVersion": SUPPLIER_VERSION,
        "scannerRc": rc,
        "gateRc": gate_rc,
        "state": state,
        "reason": reason,
        "reportedCount": count,
        "reportPresence": presence,
        "coverage": "UNASSESSED",
        "scannerExitPreserved": True,
        "externalEvidenceJoin": complete,
        "authority": "NONE_REPORT_ONLY",
        "rawExport": False,
    }
