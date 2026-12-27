"""Distinct same-build original-classic private materializer.

Only an independently owned disposable runner build may call this entry.
Neither byte relation nor private output authorizes package, install,
loader execution, commercial title, signing, or Store submission.
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

from flitzzip_original_store_classic_private_payload import (
    CAPABILITY,
    GRAPH_CAP,
    PLAN_PIN,
    PROFILE,
    RUN,
    BuildBinding,
    classic_runtime_identity,
    observe_classic_private_payload,
    read_graph,
)
from flitzzip_original_store_stage_b import PE_ROLES, TARGETS, BodyPin, Refusal, sha
from flitzzip_original_store_stage_b_materialize import (
    INPUTS,
    LOGOS,
    NAMES,
    PIN_FILE,
    dirsafe,
    exact_output,
    file_witness,
    mark,
    names_equal,
    ordinary,
    pins_from_json,
    read_owned,
    write_owned,
)
from flitzzip_original_store_stage_b_producers import Refusal as ProducerRefusal
from flitzzip_original_store_stage_b_producers import render_mark

PLAN = "classic-plan.json"
GRAPH = "classic-graph.json"
ROOT_ROSTER = {"input", PLAN, GRAPH}
ROOT_PREFIX = "flitzzip-original-store-classic-private-"
DOC_PINS = {
    "cli-doc.bin": (
        (2128, "8114112ceeb951bf1ddb126c96a62dd3cfb3d854084e5f7cdff9212fbff338da"),
        (2178, "27fac6b31bff144a772f69ab4417bde68fc5eeab6ba9f52e009001385b2969ec"),
    ),
    "format-doc.bin": (
        (1832, "cef0d1b7954ce87185cec7933a74288a643e098e219336153f17863c03feb3e1"),
        (1867, "3d391a4e0e2d9f44f1cdc5445ec01ce1b7d75c441980b6695836cb1057231a6e"),
    ),
}


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def materialize_classic(root: Path, expected_parent: Path, build: BuildBinding) -> dict[str, object]:
    need(
        type(build) is BuildBinding
        and type(build.run) is str
        and RUN.fullmatch(build.run) is not None
        and type(root) is type(expected_parent)
        and isinstance(root, Path)
        and root.is_absolute()
        and expected_parent.is_absolute()
        and str(root.parent) == str(expected_parent)
        and root.name == ROOT_PREFIX + build.run,
        "CLASSIC_STAGE_PATH",
    )
    parent_mark = dirsafe(expected_parent)
    root_mark = dirsafe(root)
    names_equal(root, ROOT_ROSTER)
    source = root / "input"
    source_mark = mark(ordinary(source, True))
    names_equal(source, set(NAMES) | {PIN_FILE})
    plan, plan_mark = read_owned(root / PLAN, PLAN_PIN[0], BodyPin(*PLAN_PIN))
    graph, graph_mark = read_owned(root / GRAPH, GRAPH_CAP)
    graph_rows = read_graph(graph, build)
    data, pin_mark = read_owned(source / PIN_FILE, 16384)
    pins = pins_from_json(data)
    for name, target in INPUTS.items():
        if target in PE_ROLES:
            need(pins[name] == graph_rows[target.rsplit("/", 1)[-1]], "CLASSIC_BUILD_PE")
    marks = {PIN_FILE: pin_mark}
    source_inputs: dict[str, bytes] = {}
    for name in NAMES:
        body, witness = read_owned(source / name, pins[name].extent, pins[name])
        marks[name] = witness
        source_inputs[name] = body
    all_marks = (*marks.values(), plan_mark, graph_mark)
    need(len({w[:2] for w in all_marks}) == len(all_marks), "CLASSIC_INPUT_ALIAS")
    for name, exact in DOC_PINS.items():
        raw = source_inputs[name]
        need((len(raw), sha(raw)) in exact, "CLASSIC_DOC_PIN")
        canonical = raw if len(raw) == exact[0][0] else raw.replace(b"\r\n", b"\n")
        need((len(canonical), sha(canonical)) == exact[0], "CLASSIC_DOC_PIN")

    bodies = {role: source_inputs[name] for name, role in INPUTS.items()}
    bodies["licenses/LICENSES/AGPL-3.0-historical-root.txt"] = source_inputs["root-license.bin"]
    bodies["flitzzip-runtime-dependencies.json"] = classic_runtime_identity(
        source_inputs["zstd.bin"], source_inputs["zstd-header.bin"]
    )
    logos = []
    for size, name in LOGOS:
        logo = render_mark(source_inputs["mark.svg.bin"], size)
        bodies["resources/brand/msix/" + name] = logo.png
        logos.append((size, logo.scanline_sha256, sha(logo.png)))
    target_pins = {k: BodyPin(len(v), sha(v)) for k, v in bodies.items()}
    for name, role in INPUTS.items():
        need(target_pins[role] == pins[name], "CLASSIC_INPUT_BINDING")
    need(
        target_pins["licenses/LICENSES/AGPL-3.0-historical-root.txt"] == pins["root-license.bin"],
        "CLASSIC_INPUT_BINDING",
    )
    observed = observe_classic_private_payload(
        plan, graph, build, bodies, target_pins, source_inputs["zstd-header.bin"]
    )
    relation = observed.relation
    receipt = {
        "state": "PRIVATE_ORIGINAL_CLASSIC_PAYLOAD_MATERIALIZED_IMPORT_NAMES_UNRESOLVED",
        "profile": PROFILE,
        "head": observed.binding.head,
        "run": observed.binding.run,
        "graphSha256": observed.binding.graph_sha256,
        "graphReceiptSha256": observed.binding.receipt_sha256,
        "noticeHeaderBytes": observed.binding.notice_pin.extent,
        "noticeHeaderSha256": observed.binding.notice_pin.sha256,
        "roles": [{"path": k, "bytes": p.extent, "sha256": p.sha256} for k, p in relation.rows],
        "pe": [
            {
                "role": role,
                "direct": [{"name": i.name, "symbols": i.symbols, "ordinals": i.ordinals} for i in value.direct],
                "delay": [{"name": i.name, "symbols": i.symbols, "ordinals": i.ordinals} for i in value.delayed],
                "manifest_sha256": value.manifest_sha256,
            }
            for role, value in relation.pe
        ],
        "localImports": relation.local_imports,
        "externalImports": relation.external_imports,
        "logos": logos,
        "bytes": relation.total_bytes,
        "inputRoles": len(NAMES),
        "wimEsdSwm": CAPABILITY,
        "aclApply": False,
        "hip": False,
        "loader": "UNASSESSED",
        "nativeFileId": "UNASSESSED",
        "effectiveAcl": "UNASSESSED",
        "rights": "UNASSESSED",
        "title": "UNASSESSED",
        "releaseReady": False,
        "install": False,
        "package": False,
        "sign": False,
        "submit": False,
    }
    need(len(json.dumps(receipt, ensure_ascii=True, separators=(",", ":")).encode("ascii")) <= 262144, "RECEIPT_CAP")

    def repeat_inputs(expected: set[str]) -> None:
        need(
            dirsafe(root) == root_mark
            and dirsafe(expected_parent) == parent_mark
            and mark(ordinary(source, True)) == source_mark,
            "CLASSIC_INPUT_REPEAT",
        )
        names_equal(root, expected)
        names_equal(source, set(NAMES) | {PIN_FILE})
        for name, witness in marks.items():
            need(
                file_witness(ordinary(source / name, False), "CLASSIC_INPUT_REPEAT") == witness, "CLASSIC_INPUT_REPEAT"
            )
        for name, witness in ((PLAN, plan_mark), (GRAPH, graph_mark)):
            need(file_witness(ordinary(root / name, False), "CLASSIC_INPUT_REPEAT") == witness, "CLASSIC_INPUT_REPEAT")

    # No payload directory/file before graph, three same-build PE bindings,
    # manifest, exact docs, notices, one DLL identity and original logos.
    repeat_inputs(ROOT_ROSTER)
    payload = root / "payload"
    payload.mkdir(mode=0o700, exist_ok=False)
    payload_mark = dirsafe(payload)
    created = {""}
    for target in TARGETS:
        components = target.split("/")
        relative = ""
        for part in components[:-1]:
            relative = (relative + "/" + part).lstrip("/")
            directory = payload / relative
            if relative not in created:
                directory.mkdir(mode=0o700, exist_ok=False)
                created.add(relative)
            dirsafe(directory)
        write_owned(payload / target, bodies[target], target_pins[target])
    exact_output(payload, target_pins, payload_mark)
    repeat_inputs(ROOT_ROSTER | {"payload"})
    return receipt


def main() -> int:
    try:
        # Exact parent-issued relation arguments, not a copied old log or a
        # receipt self-attestation. A separate owner proves same-build source.
        need(len(sys.argv) == 9, "CLASSIC_ARGV")
        _, root, parent, head, run, graph_sha, receipt_sha, notice_n, notice_sha = sys.argv
        need(re.fullmatch(r"[1-9][0-9]{0,6}", notice_n) is not None, "CLASSIC_ARGV")
        binding = BuildBinding(head, run, graph_sha, receipt_sha, BodyPin(int(notice_n), notice_sha))
        receipt = materialize_classic(Path(root), Path(parent), binding)
        print("FLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD " + json.dumps(receipt, ensure_ascii=True, separators=(",", ":")))
        return 0
    except (Refusal, ProducerRefusal) as exc:
        reason = str(exc)
        safe = reason if re.fullmatch(r"[A-Z_]{1,80}", reason) is not None else "CLASSIC_UNKNOWN"
        print("FLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD_HOLD " + safe + " successor=NO package=NO")
        return 78
    except (OSError, ValueError):
        print("FLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD_HOLD CLASSIC_IO successor=NO package=NO")
        return 78


if __name__ == "__main__":
    sys.exit(main())
