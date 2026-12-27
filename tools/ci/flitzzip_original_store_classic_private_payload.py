"""Original-classic private payload relation, without file or package action.

Use only after an exact native graph/fixture succeeds in the same disposable
build. A caller has to own the current build, independently retain the graph
receipt, and hold the three PE source files through both reads. Byte equality
is not native custody, loader closure, title, or retail readiness.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass

from flitzzip_original_store_stage_b import (
    PE_ROLES,
    TARGETS,
    BodyPin,
    Refusal,
    StageReceipt,
    need,
    observe_private_payload,
    sha,
)
from flitzzip_original_store_stage_b_producers import Refusal as ProducerRefusal
from flitzzip_original_store_stage_b_producers import make_runtime_identity

PROFILE = "original-store-classic-candidate"
STATE = "OBSERVED_ORIGINAL_STORE_CLASSIC_GRAPH_AND_SYNTHETIC_FIXTURE"
CAPABILITY = "BOUNDED_CLASSIC_WIM_ONLY_NOT_PARITY"
PLAN_PIN = (3861, "f3de03b44e30d92d7ee94a826a6a1e1ee203da7d34f95acf10ca3ca4a35d7f31")
GRAPH_CAP = 65536
DIGEST = re.compile(r"[0-9a-f]{64}\Z")
HEAD = re.compile(r"[0-9a-f]{40}\Z")
RUN = re.compile(r"[1-9][0-9]{0,19}\Z")
GRAPH_PE = (
    "flitzzip_cli.exe",
    "FlitzZip.exe",
    "libzstd.dll",
    "flitzzip_wim_store_classic_candidate_tests.exe",
)
UNASSESSED = (
    "toolRights",
    "completeLinkOrImportClosure",
    "title",
    "nativeFileIdentity",
    "effectiveAcl",
    "sac",
    "store",
)
DENIED = ("install", "package", "sign", "submit")
FIXTURE = (
    "FLITZ_WIM_ORIGINAL_STORE_CLASSIC_CANDIDATE state=PASS positive_archives=5 "
    "ordinary_inspect=5 generic_inspect=5 explicit_inspect=5 ordinary_verify=5 "
    "generic_verify=5 explicit_verify=5 ordinary_extract=5 generic_extract=5 "
    "explicit_extract=5 refused_archives=4 ordinary_generic_refusals=24 aliases=4 "
    "alias_refusals=28 alias_callbacks=0 alias_metadata=8 legacy_disabled_refusals=3 "
    "legacy_module=ABSENT parity=NO acl_apply=NO install=NO shipping=NO"
)
GRAPH_KEYS = {
    "state",
    "stockRoles",
    "sourceRoles",
    "graph",
    "configure",
    "build",
    "fixture",
    "exactMarker",
    "peRoles",
    "noticeRoles",
    "noticeHeaderBytes",
    "noticeHeaderSha256",
    "wimEsdSwm",
    "hip",
    "legacyRuntime",
    *UNASSESSED,
    *DENIED,
}


@dataclass(frozen=True)
class BuildBinding:
    head: str
    run: str
    graph_sha256: str
    receipt_sha256: str
    notice_pin: BodyPin


@dataclass(frozen=True)
class ClassicReceipt:
    binding: BuildBinding
    relation: StageReceipt
    profile: str = PROFILE
    wim_esd_swm: str = CAPABILITY
    loader: str = "UNASSESSED"
    title: str = "UNASSESSED"
    rights: str = "UNASSESSED"
    native_custody: str = "UNASSESSED"
    release_ready: bool = False
    materialized: bool = False
    package: bool = False
    install: bool = False
    sign: bool = False
    submit: bool = False


def checked_pairs(values: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in values:
        need(key not in result, "GRAPH_DUPLICATE")
        result[key] = value
    return result


def valid_digest(value: object) -> bool:
    return type(value) is str and DIGEST.fullmatch(value) is not None


def read_graph(raw: bytes, binding: BuildBinding) -> dict[str, BodyPin]:
    # The binding is the parent-owned receipt from THIS build, not a row
    # supplied by a package, historical log, or untrusted receipt itself.
    need(
        type(binding) is BuildBinding
        and type(binding.head) is str
        and HEAD.fullmatch(binding.head) is not None
        and binding.head != "0" * 40
        and type(binding.run) is str
        and RUN.fullmatch(binding.run) is not None
        and valid_digest(binding.graph_sha256)
        and valid_digest(binding.receipt_sha256)
        and type(binding.notice_pin) is BodyPin
        and type(binding.notice_pin.extent) is int
        and 0 < binding.notice_pin.extent <= 2 * 1024 * 1024
        and valid_digest(binding.notice_pin.sha256),
        "BUILD_BINDING",
    )
    need(type(raw) is bytes and 0 < len(raw) <= GRAPH_CAP and sha(raw) == binding.receipt_sha256, "GRAPH_PIN")
    try:
        value = json.loads(raw.decode("utf-8"), object_pairs_hook=checked_pairs)
    except (UnicodeError, json.JSONDecodeError, RecursionError, ValueError) as exc:
        # Keep the typed duplicate refusal separate from parse errors.
        if type(exc) is Refusal:
            raise
        raise Refusal("GRAPH_JSON") from exc
    need(type(value) is dict and set(value) == GRAPH_KEYS, "GRAPH_KEYS")
    need(
        value["state"] == STATE
        and value["wimEsdSwm"] == CAPABILITY
        and value["hip"] == "DISABLED"
        and value["legacyRuntime"] == "ABSENT_FIXED_BUILD_PATHS_AND_FIXTURE_MODULE"
        and all(value[key] == "UNASSESSED" for key in UNASSESSED)
        and all(value[key] is False for key in DENIED),
        "GRAPH_PROFILE",
    )
    need(
        all(
            type(value[key]) is int and value[key] == count
            for key, count in (("stockRoles", 10), ("sourceRoles", 52), ("noticeRoles", 10))
        )
        and all(type(value[key]) is int and value[key] == 0 for key in ("configure", "build", "fixture"))
        and type(value["exactMarker"]) is str
        and value["exactMarker"] == FIXTURE,
        "GRAPH_ACTUAL",
    )
    graph = value["graph"]
    need(type(graph) is dict and set(graph) == {"targets", "sources", "replyFiles", "graphSha256"}, "GRAPH_SHAPE")
    need(
        all(
            type(graph[key]) is int and 0 < graph[key] <= cap
            for key, cap in (("targets", 128), ("sources", 4096), ("replyFiles", 133))
        )
        and graph["replyFiles"] == graph["targets"] + 5
        and graph["graphSha256"] == binding.graph_sha256,
        "GRAPH_RELATION",
    )
    need(
        type(value["noticeHeaderBytes"]) is int
        and value["noticeHeaderBytes"] == binding.notice_pin.extent
        and value["noticeHeaderSha256"] == binding.notice_pin.sha256,
        "GRAPH_NOTICE",
    )
    rows = value["peRoles"]
    need(type(rows) is list and len(rows) == len(GRAPH_PE), "GRAPH_PE_ROSTER")
    result: dict[str, BodyPin] = {}
    for name, row in zip(GRAPH_PE, rows, strict=True):
        need(type(row) is dict and set(row) == {"role", "bytes", "sha256"} and row["role"] == name, "GRAPH_PE_ROSTER")
        need(
            type(row["bytes"]) is int and 128 <= row["bytes"] <= 32 * 1024 * 1024 and valid_digest(row["sha256"]),
            "GRAPH_PE_PIN",
        )
        result[name] = BodyPin(row["bytes"], row["sha256"])
    return result


def classic_runtime_identity(zstd: bytes, generated_header: bytes) -> bytes:
    # Reuse the exact existing one-DLL producer and same-build header check;
    # only the profile/capability identity changes. All prior rows retained.
    try:
        baseline = json.loads(make_runtime_identity(zstd, generated_header))
    except ProducerRefusal as exc:
        raise Refusal("CLASSIC_RUNTIME_HEADER") from exc
    baseline["schema"] = "flitzzip-original-store-classic-private-runtime-v1"
    baseline["profile"] = PROFILE
    baseline["wim_esd_swm"] = CAPABILITY
    baseline["classic_scope"] = {
        "standalone_wim": "ASCII_SUFFIX_ONLY",
        "source_extent_cap": 33554432,
        "inspect": True,
        "verify": True,
        "extract": True,
        "create": False,
        "individual_member_extract": False,
        "arbitrary_multi_image_restore": False,
        "integrity_tables": False,
        "security_descriptor_application": False,
        "esd": False,
        "swm": False,
        "acl_apply": False,
        "hip": False,
    }
    baseline["release_ready"] = False
    return (json.dumps(baseline, ensure_ascii=True, indent=2) + "\n").encode("ascii")


def observe_classic_private_payload(
    plan: bytes,
    graph_receipt: bytes,
    build: BuildBinding,
    bodies: dict[str, bytes],
    pins: dict[str, BodyPin],
    generated_header: bytes,
) -> ClassicReceipt:
    need(type(plan) is bytes and (len(plan), sha(plan)) == PLAN_PIN, "CLASSIC_PLAN")
    graph = read_graph(graph_receipt, build)
    # This reuses the established exact 22-role roster, historical private
    # license repeat and closed PE import/manifest parser. No loader action.
    relation = observe_private_payload(bodies, pins)
    need(len(relation.rows) == len(TARGETS) == 22, "CLASSIC_ROSTER")
    for role in PE_ROLES:
        need(pins[role] == graph[role.rsplit("/", 1)[-1]], "CLASSIC_BUILD_PE")
    need(
        bodies["flitzzip-runtime-dependencies.json"]
        == classic_runtime_identity(bodies["bin/libzstd.dll"], generated_header),
        "CLASSIC_RUNTIME",
    )
    return ClassicReceipt(build, relation)
