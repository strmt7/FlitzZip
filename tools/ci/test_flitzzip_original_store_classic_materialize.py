"""Mock-only original-classic private materializer relation; no created files."""

from __future__ import annotations

import copy
import json
import stat
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import flitzzip_original_store_classic_materialize as driver
from flitzzip_original_store_classic_private_payload import (
    CAPABILITY,
    DENIED,
    FIXTURE,
    GRAPH_PE,
    PLAN_PIN,
    STATE,
    UNASSESSED,
    BuildBinding,
)
from flitzzip_original_store_stage_b import TARGETS, BodyPin, Refusal, sha
from test_flitzzip_original_store_stage_b import fixture

CHECKOUT = Path(__file__).resolve().parents[2]


def encode(value: dict[str, object]) -> bytes:
    return json.dumps(value, ensure_ascii=True, separators=(",", ":")).encode("ascii")


def pins_body(bodies: dict[str, bytes]) -> bytes:
    return encode({name: {"bytes": len(body), "sha256": sha(body)} for name, body in bodies.items()})


def refuse(code: str, action) -> None:
    try:
        action()
    except Refusal as exc:
        assert str(exc) == code, (str(exc), code)
    else:
        raise AssertionError(code)


def main() -> None:
    plan = (CHECKOUT / "resources/store/original-store-classic-candidate-payload-plan.json").read_bytes()
    assert (len(plan), sha(plan)) == PLAN_PIN
    docs = {
        "cli-doc.bin": (CHECKOUT / "resources/store/original-store-classic-candidate-cli.md").read_bytes(),
        "format-doc.bin": (
            CHECKOUT / "resources/store/original-store-classic-candidate-archive-format-support.md"
        ).read_bytes(),
    }
    svg = (CHECKOUT / "resources/brand/flitzzip-logo.svg").read_bytes()
    gui, cli, zstd, test = fixture(), fixture(delay=False), fixture(dll=True, delay=False), fixture()
    bodies = {name: ("synthetic source:" + name).encode("ascii") for name in driver.NAMES}
    bodies.update(
        {
            "gui.bin": gui,
            "cli.bin": cli,
            "zstd.bin": zstd,
            "mark.svg.bin": svg,
            "zstd-header.bin": f'#pragma once\n#define FLITZZIP_ZSTD_RUNTIME_DLL_SHA256 "{sha(zstd)}"\n'.encode(
                "ascii"
            ),
            **docs,
        }
    )
    graph_hash = sha(b"synthetic graph; not CMake")
    notice = BodyPin(7, sha(b"notices"))
    value = {
        "state": STATE,
        "stockRoles": 10,
        "sourceRoles": 55,
        "graph": {"targets": 19, "sources": 235, "replyFiles": 24, "graphSha256": graph_hash},
        "configure": 0,
        "build": 0,
        "fixture": 0,
        "exactMarker": FIXTURE,
        "peRoles": [
            {"role": name, "bytes": len(raw), "sha256": sha(raw)}
            for name, raw in zip(GRAPH_PE, (cli, gui, zstd, test), strict=True)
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
    graph = encode(value)
    binding = BuildBinding("a" * 40, "1234", graph_hash, sha(graph), notice)
    parent = CHECKOUT / "not-created-private-test-parent"
    root = parent / (driver.ROOT_PREFIX + binding.run)
    source = root / "input"
    payload = root / "payload"

    def case(data, plan_body, graph_body, build, code=None, alias=False, fail_write=False, expected_reads=None):
        members = {source / name: body for name, body in data.items()}
        members[source / driver.PIN_FILE] = pins_body(data)
        members[root / driver.PLAN] = plan_body
        members[root / driver.GRAPH] = graph_body
        witnesses = {
            path: (7, index + 10, stat.S_IFREG, len(body), 1, 31, 29)
            for index, (path, body) in enumerate(members.items())
        }
        if alias:
            witnesses[root / driver.GRAPH] = witnesses[source / "gui.bin"]
        directories: dict[Path, tuple[int, int, int]] = {}
        reads, mkdirs, writes, rosters, repeats, output_checks = [], [], [], [], [], []

        def dirsafe(path):
            if path not in directories:
                directories[path] = (7, len(directories) + 100, stat.S_IFDIR)
            return directories[path]

        def ordinary(path, directory):
            if directory:
                key = dirsafe(path)
                return SimpleNamespace(
                    st_dev=key[0],
                    st_ino=key[1],
                    st_mode=stat.S_IFDIR | 0o700,
                    st_size=0,
                    st_nlink=2,
                    st_mtime_ns=41,
                    st_ctime_ns=43,
                )
            return path

        def read_owned(path, cap, expected=None):
            reads.append(path)
            raw = members[path]
            if not 0 < len(raw) <= cap or (expected is not None and expected != BodyPin(len(raw), sha(raw))):
                raise Refusal("FILE_PIN")
            return raw, witnesses[path]

        def witness(path, reason):
            repeats.append((path, reason))
            return witnesses[path]

        def names(path, expected):
            rosters.append((path, set(expected)))

        def mkdir(path, *, mode, exist_ok):
            assert mode == 0o700 and exist_ok is False
            mkdirs.append(path)

        def write_owned(path, raw, pin):
            assert BodyPin(len(raw), sha(raw)) == pin
            writes.append((path, raw, pin))
            if fail_write:
                raise Refusal("SYNTHETIC_WRITE_HOLD")

        def output(path, pins, identity):
            assert path == payload and identity == dirsafe(payload)
            assert pins == {p.relative_to(payload).as_posix(): pin for p, _, pin in writes}
            output_checks.append(path)

        with (
            mock.patch.object(driver, "dirsafe", side_effect=dirsafe),
            mock.patch.object(driver, "ordinary", side_effect=ordinary),
            mock.patch.object(driver, "read_owned", side_effect=read_owned),
            mock.patch.object(driver, "file_witness", side_effect=witness),
            mock.patch.object(driver, "names_equal", side_effect=names),
            mock.patch.object(Path, "mkdir", autospec=True, side_effect=mkdir),
            mock.patch.object(driver, "write_owned", side_effect=write_owned),
            mock.patch.object(driver, "exact_output", side_effect=output),
        ):
            if code is None:
                receipt = driver.materialize_classic(root, parent, build)
                assert receipt["state"] == "PRIVATE_ORIGINAL_CLASSIC_PAYLOAD_MATERIALIZED_IMPORT_NAMES_UNRESOLVED"
                assert receipt["profile"] == "original-store-classic-candidate"
                assert receipt["graphSha256"] == build.graph_sha256
                assert len(receipt["roles"]) == 25 and len(receipt["pe"]) == 3
                assert receipt["inputRoles"] == 22 and receipt["wimEsdSwm"] == CAPABILITY
                assert receipt["loader"] == receipt["title"] == receipt["rights"] == "UNASSESSED"
                assert not any(
                    receipt[k] for k in ("releaseReady", "install", "package", "sign", "submit", "aclApply", "hip")
                )
                assert [p.relative_to(payload).as_posix() for p, _, _ in writes] == list(TARGETS)
                assert len(set(mkdirs)) == len(mkdirs) and mkdirs[0] == payload
                assert output_checks == [payload] and len(repeats) == 50
                assert rosters == [
                    (root, driver.ROOT_ROSTER),
                    (source, set(driver.NAMES) | {driver.PIN_FILE}),
                    (root, driver.ROOT_ROSTER),
                    (source, set(driver.NAMES) | {driver.PIN_FILE}),
                    (root, driver.ROOT_ROSTER | {"payload"}),
                    (source, set(driver.NAMES) | {driver.PIN_FILE}),
                ]
                runtime = json.loads(
                    dict((p.relative_to(payload).as_posix(), raw) for p, raw, _ in writes)[
                        "flitzzip-runtime-dependencies.json"
                    ]
                )
                assert runtime["wim_esd_swm"] == CAPABILITY and runtime["profile"] == receipt["profile"]
            else:
                refuse(code, lambda: driver.materialize_classic(root, parent, build))
                assert not output_checks
                if fail_write:
                    assert len(writes) == 1 and mkdirs[0] == payload
                else:
                    assert not writes and not mkdirs
        if expected_reads is not None:
            assert len(reads) == expected_reads

    case(bodies, plan, graph, binding, expected_reads=25)
    crlf = dict(bodies)
    for name in docs:
        crlf[name] = docs[name].replace(b"\n", b"\r\n")
    case(crlf, plan, graph, binding, expected_reads=25)
    stale = copy.deepcopy(value)
    stale["peRoles"][0]["sha256"] = "0" * 64
    stale_raw = encode(stale)
    case(bodies, plan, stale_raw, replace(binding, receipt_sha256=sha(stale_raw)), "CLASSIC_BUILD_PE", expected_reads=3)
    case({**bodies, "cli-doc.bin": b"wrong"}, plan, graph, binding, "CLASSIC_DOC_PIN", expected_reads=25)
    case(bodies, plan, graph, binding, "CLASSIC_INPUT_ALIAS", alias=True, expected_reads=25)
    case(bodies, plan + b"\n", graph, binding, "FILE_PIN", expected_reads=1)
    case(bodies, plan, graph, replace(binding, run="1235"), "CLASSIC_STAGE_PATH", expected_reads=0)
    case(bodies, plan, graph, binding, "SYNTHETIC_WRITE_HOLD", fail_write=True, expected_reads=25)
    for name in ("lz4-component.bin", "zstd-component-1.bin", "zstd-component-2.bin"):
        omitted = dict(bodies)
        omitted.pop(name)
        case(omitted, plan, graph, binding, "PIN_ROSTER", expected_reads=3)
    print(
        "FLITZ_STORE_CLASSIC_PRIVATE_DRIVER mocked_positive=2 roles=25 directed_refusals=9 "
        "early_stale_pe=BEFORE_BODY_READ firstparty_docs=LF_OR_CRLF writes=MOCK_ONLY "
        "physical=NO loader=UNASSESSED rights=UNASSESSED install=NO package=NO release=NO"
    )


if __name__ == "__main__":
    main()
