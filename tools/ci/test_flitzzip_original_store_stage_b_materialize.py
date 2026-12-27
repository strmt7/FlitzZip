"""Synthetic private stage only, with the separate selected original PE fixture."""

from __future__ import annotations

import hashlib
import json
import os
import tempfile
from pathlib import Path

from flitzzip_original_store_stage_b import TARGETS, Refusal
from flitzzip_original_store_stage_b_materialize import (
    NAMES,
    PIN_FILE,
    materialize,
)
from flitzzip_original_store_stage_b_producers import Refusal as ProducerRefusal
from test_flitzzip_original_store_stage_b import MANIFEST, fixture


def digest(body: bytes) -> str:
    return hashlib.sha256(body).hexdigest()


def receipt(bodies: dict[str, bytes]) -> bytes:
    return json.dumps(
        {name: {"bytes": len(body), "sha256": digest(body)} for name, body in bodies.items()}, separators=(",", ":")
    ).encode("ascii")


def new_stage(parent: Path, num: int, bodies: dict[str, bytes]) -> Path:
    stage = parent / f"flitzzip-original-store-stage-b-{num}"
    stage.mkdir()
    inputs = stage / "input"
    inputs.mkdir()
    for name in NAMES:
        (inputs / name).write_bytes(bodies[name])
    (inputs / PIN_FILE).write_bytes(receipt(bodies))
    return stage


def refuse(code: str, action) -> None:
    try:
        action()
    except (Refusal, ProducerRefusal) as exc:
        assert str(exc) == code, (code, str(exc))
    else:
        raise AssertionError(("missing refusal", code))


def main(svg: bytes) -> None:
    bodies = {name: ("original synthetic source:" + name).encode("ascii") for name in NAMES}
    bodies["gui.bin"] = fixture()
    bodies["cli.bin"] = fixture(delay=False)
    bodies["zstd.bin"] = fixture(dll=True, delay=False)
    bodies["mark.svg.bin"] = svg
    bodies["zstd-header.bin"] = (
        f'#pragma once\n#define FLITZZIP_ZSTD_RUNTIME_DLL_SHA256 "{digest(bodies["zstd.bin"])}"\n'.encode("ascii")
    )
    with tempfile.TemporaryDirectory(prefix="flitz-stage-b-private-synthetic-") as name:
        parent = Path(name)
        stage = new_stage(parent, 1, bodies)
        result = materialize(stage, parent)
        payload = stage / "payload"
        paths = {p.relative_to(payload).as_posix() for p in payload.rglob("*") if p.is_file()}
        assert paths == set(TARGETS) and len(paths) == 25
        rows = {r["path"]: (r["bytes"], r["sha256"]) for r in result["roles"]}
        assert set(rows) == paths and sum(n for n, _ in rows.values()) == result["bytes"]
        for path, (n, expected) in rows.items():
            raw = (payload / path).read_bytes()
            assert len(raw) == n and digest(raw) == expected
        assert (
            (payload / "LICENSE").read_bytes()
            == bodies["root-license.bin"]
            == (payload / "licenses/LICENSES/AGPL-3.0-historical-root.txt").read_bytes()
        )
        assert len(result["pe"]) == 3 and len(result["localImports"]) == 2 and len(result["externalImports"]) == 4
        assert result["inputRoles"] == 22 and len(result["logos"]) == 3
        assert result["loader"] == result["rights"] == result["nativeFileId"] == result["effectiveAcl"] == "UNASSESSED"
        assert not any(result[field] for field in ("install", "package", "sign", "submit"))
        assert result["state"] == "PRIVATE_CANDIDATE_PAYLOAD_MATERIALIZED_IMPORT_NAMES_UNRESOLVED"
        # Existing successful stage is not reused or overwritten.
        refuse("ROLE_ROSTER", lambda: materialize(stage, parent))
        assert rows["LICENSE"] == (len((payload / "LICENSE").read_bytes()), digest((payload / "LICENSE").read_bytes()))
        refused = 1

        stage = new_stage(parent, 2, bodies)
        (stage / "input" / "security.bin").unlink()
        refuse("ROLE_ROSTER", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        stage = new_stage(parent, 3, bodies)
        (stage / "input" / "security.bin").write_bytes(b"X" + bodies["security.bin"][1:])
        refuse("FILE_PIN", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        stage = new_stage(parent, 4, bodies)
        (stage / "input" / PIN_FILE).write_bytes(b'{"gui.bin":{},"gui.bin":{}}')
        refuse("PIN_DUPLICATE", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        stage = new_stage(parent, 5, bodies)
        wrong = json.loads(receipt(bodies))
        wrong["gui.bin"]["bytes"] = True
        (stage / "input" / PIN_FILE).write_text(json.dumps(wrong), encoding="utf-8")
        refuse("PIN_EXTENT", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        stage = new_stage(parent, 6, bodies)
        (stage / "input" / "security.bin").unlink()
        (stage / "input" / "security.bin").symlink_to(stage / "input" / "root-license.bin")
        refuse("PATH_TYPE", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        stage = new_stage(parent, 7, bodies)
        (stage / "input" / "security.bin").unlink()
        os.link(stage / "input" / "root-license.bin", stage / "input" / "security.bin")
        refuse("PATH_TYPE", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        wrong_body = dict(bodies)
        wrong_body["gui.bin"] = fixture(manifest=MANIFEST.replace(b"asInvoker", b"requireAdministrator"))
        stage = new_stage(parent, 8, wrong_body)
        refuse("MANIFEST_LEVEL", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        wrong_body = dict(bodies)
        wrong_body["zstd-header.bin"] += b"x"
        stage = new_stage(parent, 9, wrong_body)
        refuse("RUNTIME_HEADER", lambda: materialize(stage, parent))
        assert not (stage / "payload").exists()
        refused += 1

        for index, name in enumerate(("lz4-component.bin", "zstd-component-1.bin", "zstd-component-2.bin"), start=10):
            stage = new_stage(parent, index, bodies)
            (stage / "input" / name).unlink()
            refuse("ROLE_ROSTER", lambda stage=stage: materialize(stage, parent))
            assert not (stage / "payload").exists()
            refused += 1

        refuse("STAGE_PATH", lambda: materialize(parent / "unrelated", parent))
        refused += 1
        assert not (parent / "unrelated").exists()
        assert refused == 13
    print(
        "FLITZ_STORE_STAGE_B_MATERIALIZATION_SYNTHETIC positive=1 input_roles=22 payload_roles=25 pe_roles=3 "
        "local=2 external_unresolved=4 logos=3 refused=13 no_overwrite=1 "
        "candidate_actual=NO native_identity=UNASSESSED loader=UNASSESSED rights=UNASSESSED package=NO"
    )


if __name__ == "__main__":
    main(Path(__file__).with_name("flitzzip-logo.svg").read_bytes())
