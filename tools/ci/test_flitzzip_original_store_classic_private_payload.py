"""Synthetic only, no native build, PE loading, materialization or package."""

from __future__ import annotations

import copy
import json
from dataclasses import replace
from pathlib import Path

from flitzzip_original_store_classic_private_payload import (
    CAPABILITY,
    DENIED,
    FIXTURE,
    GRAPH_PE,
    PLAN_PIN,
    PROFILE,
    STATE,
    UNASSESSED,
    BuildBinding,
    classic_runtime_identity,
    observe_classic_private_payload,
)
from flitzzip_original_store_stage_b import BodyPin, Refusal, sha
from flitzzip_original_store_stage_b_producers import make_runtime_identity
from test_flitzzip_original_store_stage_b import cohort, fixture, sealed


def encode(value: dict[str, object]) -> bytes:
    return json.dumps(value, ensure_ascii=True, separators=(",", ":")).encode("ascii")


def refuse(code: str, action) -> None:
    try:
        action()
    except Refusal as exc:
        assert str(exc) == code, (str(exc), code)
    else:
        raise AssertionError(code)


def main() -> None:
    plan = (
        Path(__file__).resolve().parents[2] / "resources/store/original-store-classic-candidate-payload-plan.json"
    ).read_bytes()
    assert (len(plan), sha(plan)) == PLAN_PIN
    plan_value = json.loads(plan)
    assert plan_value["profile"] == PROFILE
    assert len(plan_value["payload"]) == 25
    assert plan_value["capabilities"]["esd"] is False
    assert plan_value["capabilities"]["swm"] is False
    assert plan_value["capabilities"]["acl_apply"] is False
    assert plan_value["capabilities"]["hip"] is False
    gui, cli, zstd, test = fixture(), fixture(delay=False), fixture(dll=True, delay=False), fixture()
    header = f'#pragma once\n#define FLITZZIP_ZSTD_RUNTIME_DLL_SHA256 "{sha(zstd)}"\n'.encode("ascii")
    bodies = cohort(gui, cli, zstd)
    bodies["flitzzip-runtime-dependencies.json"] = classic_runtime_identity(zstd, header)
    pins = sealed(bodies)
    notice = BodyPin(7, sha(b"notices"))
    graph_hash = sha(b"synthetic graph; not CMake")
    graph = {
        "state": STATE,
        "stockRoles": 10,
        "sourceRoles": 55,
        "graph": {"targets": 19, "sources": 235, "replyFiles": 24, "graphSha256": graph_hash},
        "configure": 0,
        "build": 0,
        "fixture": 0,
        "exactMarker": FIXTURE,
        "peRoles": [
            {"role": name, "bytes": len(body), "sha256": sha(body)}
            for name, body in zip(GRAPH_PE, (cli, gui, zstd, test), strict=True)
        ],
        "noticeRoles": 13,
        "noticeHeaderBytes": notice.extent,
        "noticeHeaderSha256": notice.sha256,
        "wimEsdSwm": CAPABILITY,
        "hip": "DISABLED",
        "legacyRuntime": "ABSENT_FIXED_BUILD_PATHS_AND_FIXTURE_MODULE",
        **dict.fromkeys(UNASSESSED, "UNASSESSED"),
        **dict.fromkeys(DENIED, False),
    }
    raw = encode(graph)
    binding = BuildBinding("a" * 40, "1234", graph_hash, sha(raw), notice)
    receipt = observe_classic_private_payload(plan, raw, binding, bodies, pins, header)
    assert receipt.binding == binding and receipt.profile == PROFILE and receipt.wim_esd_swm == CAPABILITY
    assert len(receipt.relation.rows) == 25 and len(receipt.relation.pe) == 3
    assert receipt.loader == receipt.title == receipt.rights == receipt.native_custody == "UNASSESSED"
    assert not any(
        (receipt.release_ready, receipt.materialized, receipt.package, receipt.install, receipt.sign, receipt.submit)
    )
    runtime = json.loads(bodies["flitzzip-runtime-dependencies.json"])
    assert runtime["profile"] == PROFILE and runtime["wim_esd_swm"] == CAPABILITY
    assert runtime["packaged_runtime_files"][0]["sha256"] == sha(zstd)
    assert len(runtime["packaged_runtime_files"]) == 1
    assert runtime["classic_scope"]["source_extent_cap"] == 33554432
    assert not any(runtime["classic_scope"][k] for k in ("create", "esd", "swm", "acl_apply", "hip"))
    assert json.loads(classic_runtime_identity(zstd, header.replace(b"\n", b"\r\n"))) == runtime
    count = 0

    def graph_refusal(code: str, value: dict[str, object]) -> None:
        nonlocal count
        changed = encode(value)
        revised = replace(binding, receipt_sha256=sha(changed))
        refuse(code, lambda: observe_classic_private_payload(plan, changed, revised, bodies, pins, header))
        count += 1

    for key, value, code in (
        ("state", "HOLD", "GRAPH_PROFILE"),
        ("wimEsdSwm", "DISABLED_NOT_PARITY", "GRAPH_PROFILE"),
        ("hip", "ENABLED", "GRAPH_PROFILE"),
        ("legacyRuntime", "PRESENT", "GRAPH_PROFILE"),
        ("title", "APPROVED", "GRAPH_PROFILE"),
        ("install", True, "GRAPH_PROFILE"),
        ("package", 0, "GRAPH_PROFILE"),
        ("stockRoles", 9, "GRAPH_ACTUAL"),
        ("sourceRoles", 54, "GRAPH_ACTUAL"),
        ("noticeRoles", 12, "GRAPH_ACTUAL"),
        ("configure", False, "GRAPH_ACTUAL"),
        ("build", 1, "GRAPH_ACTUAL"),
        ("fixture", 78, "GRAPH_ACTUAL"),
        ("exactMarker", FIXTURE + " ", "GRAPH_ACTUAL"),
        ("noticeHeaderBytes", 8, "GRAPH_NOTICE"),
        ("noticeHeaderSha256", "0" * 64, "GRAPH_NOTICE"),
    ):
        graph_refusal(code, {**graph, key: value})
    graph_refusal("GRAPH_KEYS", {**graph, "extra": False})
    for key, value in (("targets", 0), ("sources", 4097), ("replyFiles", 23), ("graphSha256", "0" * 64)):
        changed = copy.deepcopy(graph)
        changed["graph"][key] = value
        graph_refusal("GRAPH_RELATION", changed)
    changed = copy.deepcopy(graph)
    changed["peRoles"].reverse()
    graph_refusal("GRAPH_PE_ROSTER", changed)
    changed = copy.deepcopy(graph)
    changed["peRoles"][0]["sha256"] = "0" * 64
    graph_refusal("CLASSIC_BUILD_PE", changed)
    changed = copy.deepcopy(graph)
    changed["peRoles"][2]["bytes"] = True
    graph_refusal("GRAPH_PE_PIN", changed)

    duplicate = b'{"state":"HOLD",' + raw[1:]
    refuse(
        "GRAPH_DUPLICATE",
        lambda: observe_classic_private_payload(
            plan, duplicate, replace(binding, receipt_sha256=sha(duplicate)), bodies, pins, header
        ),
    )
    count += 1
    for code, p, r, b in (
        ("CLASSIC_PLAN", plan + b"\n", raw, binding),
        ("GRAPH_PIN", plan, raw + b" ", binding),
        ("BUILD_BINDING", plan, raw, replace(binding, head="0" * 40)),
    ):
        refuse(code, lambda p=p, r=r, b=b: observe_classic_private_payload(p, r, b, bodies, pins, header))
        count += 1
    altered = {**bodies, "bin/FlitzZip.exe": cli}
    refuse(
        "CLASSIC_BUILD_PE",
        lambda: observe_classic_private_payload(plan, raw, binding, altered, sealed(altered), header),
    )
    count += 1
    altered = {**bodies, "flitzzip-runtime-dependencies.json": make_runtime_identity(zstd, header)}
    refuse(
        "CLASSIC_RUNTIME",
        lambda: observe_classic_private_payload(plan, raw, binding, altered, sealed(altered), header),
    )
    count += 1
    refuse(
        "CLASSIC_RUNTIME_HEADER",
        lambda: observe_classic_private_payload(plan, raw, binding, bodies, pins, header + b"x"),
    )
    count += 1
    for target in (
        "licenses/third_party/lz4/COMPONENT-NOTICES.txt",
        "licenses/third_party/zstd/COMPONENT-NOTICES-1.txt",
        "licenses/third_party/zstd/COMPONENT-NOTICES-2.txt",
    ):
        omitted = dict(bodies)
        omitted.pop(target)
        refuse(
            "ROLE_ROSTER",
            lambda omitted=omitted: observe_classic_private_payload(
                plan, raw, binding, omitted, sealed(omitted), header
            ),
        )
        count += 1
    assert count == 34
    print(
        "FLITZ_STORE_CLASSIC_PRIVATE_RELATION synthetic=1 roles=25 pe=3 directed_refusals=34 "
        "wim=BOUNDED_CLASSIC_ONLY esd=NO swm=NO acl=NO hip=NO "
        "materialized=NO loader=UNASSESSED rights=UNASSESSED package=NO release=NO"
    )


if __name__ == "__main__":
    main()
