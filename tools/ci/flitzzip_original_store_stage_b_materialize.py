"""Private original Store candidate materialization, no installation or package.

Authorized only inside the separately owned disposable runner stage.
Byte custody is an ordinary local same-held-file observation, not native
FileId/ACL, hostile-concurrency, Windows loader or commercial authority.
"""

from __future__ import annotations

import hashlib
import json
import os
import re
import stat
import sys
from pathlib import Path

from flitzzip_original_store_stage_b import (
    PE_ROLES,
    TARGETS,
    BodyPin,
    Refusal,
    observe_pe,
    observe_private_payload,
)
from flitzzip_original_store_stage_b_producers import (
    Refusal as ProducerRefusal,
)
from flitzzip_original_store_stage_b_producers import make_runtime_identity, render_mark

INPUTS = {
    "gui.bin": "bin/FlitzZip.exe",
    "cli.bin": "bin/flitzzip_cli.exe",
    "zstd.bin": "bin/libzstd.dll",
    "catalog.bin": "licenses/license-notices.json",
    "root-license.bin": "LICENSE",
    "security.bin": "SECURITY.md",
    "cli-doc.bin": "docs/cli.md",
    "format-doc.bin": "docs/archive-format-support.md",
    "miniz-license.bin": "licenses/third_party/miniz/LICENSE",
    "miniz-component.bin": "licenses/third_party/miniz/COMPONENT-NOTICES.txt",
    "bzip2-license.bin": "licenses/third_party/bzip2/LICENSE",
    "xz-license.bin": "licenses/third_party/xz_embedded/COPYING",
    "lzma-license.bin": "licenses/third_party/lzma_sdk/LICENSE",
    "lz4-license.bin": "licenses/third_party/lz4/LICENSE",
    "lz4-component.bin": "licenses/third_party/lz4/COMPONENT-NOTICES.txt",
    "zstd-license.bin": "licenses/third_party/zstd/LICENSE",
    "zstd-component-1.bin": "licenses/third_party/zstd/COMPONENT-NOTICES-1.txt",
    "zstd-component-2.bin": "licenses/third_party/zstd/COMPONENT-NOTICES-2.txt",
    "lhasa-license.bin": "licenses/third_party/lhasa/COPYING.md",
    "lhasa-component.bin": "licenses/third_party/lhasa/COMPONENT-NOTICES.txt",
}
EXTRA = ("mark.svg.bin", "zstd-header.bin")
NAMES = (*INPUTS, *EXTRA)
PIN_FILE = "input-pins.json"
LOGOS = ((50, "StoreLogo.png"), (44, "Square44x44Logo.png"), (150, "Square150x150Logo.png"))
STAGE_NAME = re.compile(r"flitzzip-original-store-stage-b-[0-9]{1,20}\Z")
DIGEST = re.compile(r"[0-9a-f]{64}\Z")
PE_CAP = 32 * 1024 * 1024
INPUT_CAP = 64 * 1024 * 1024
UNSAFE = 0x455E40
NATIVE_FLAGS = getattr(os, "O_BINARY", 0) | getattr(os, "O_NOINHERIT", 0) | getattr(os, "O_NOFOLLOW", 0)


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def sha(body: bytes) -> str:
    return hashlib.sha256(body).hexdigest()


def identity(row: os.stat_result) -> tuple[int, int, int]:
    return row.st_dev, row.st_ino, stat.S_IFMT(row.st_mode)


def mark(row: os.stat_result) -> tuple[int, ...]:
    return (*identity(row), row.st_size, row.st_nlink, row.st_mtime_ns, row.st_ctime_ns)


def windows_witness(row: os.stat_result, reason: str) -> tuple[int, ...]:
    # Reuse the already Windows-qualified MSIX birth-time predicate; the
    # exact first-party module is a separately pinned staged source role.
    from flitzzip_msix import AdmissionError, windows_birthtime

    attrs = getattr(row, "st_file_attributes", None)
    need(
        type(attrs) is int
        and attrs >= 0
        and not attrs & UNSAFE
        and stat.S_ISREG(row.st_mode)
        and row.st_nlink == 1
        and row.st_dev > 0
        and row.st_ino > 0
        and row.st_size >= 0,
        reason,
    )
    try:
        born = windows_birthtime(row, reason)
    except AdmissionError as exc:
        raise Refusal(reason) from exc
    # Keep old identity/extent positions for callers, plus complete mode,
    # attributes and birth time. Named and held tuples remain separate.
    return (*mark(row), row.st_mode, attrs, born)


def file_witness(row: os.stat_result, reason: str) -> tuple[int, ...]:
    if os.name == "nt":
        return windows_witness(row, reason)
    return mark(row)


def windows_relation(
    path: Path, named: os.stat_result, held: os.stat_result, reason: str, *, after_write: bool = False
) -> tuple[tuple[int, ...], tuple[int, ...]]:
    from flitzzip_msix import AdmissionError, stamp, windows_file_views

    named_mark = windows_witness(named, reason)
    held_mark = windows_witness(held, reason)
    try:
        windows_file_views(
            path.name,
            stamp(named),
            stamp(held),
            named_mark[-1],
            held_mark[-1],
            reason,
            after_write=after_write,
        )
    except AdmissionError as exc:
        raise Refusal(reason) from exc
    return named_mark, held_mark


def ordinary(path: Path, directory: bool) -> os.stat_result:
    row = path.lstat()
    attrs = getattr(row, "st_file_attributes", 0)
    need(attrs & UNSAFE == 0 and not stat.S_ISLNK(row.st_mode), "PATH_TYPE")
    need(stat.S_ISDIR(row.st_mode) if directory else stat.S_ISREG(row.st_mode) and row.st_nlink == 1, "PATH_TYPE")
    return row


def dirsafe(path: Path) -> tuple[int, int, int]:
    need(path.is_absolute() and ".." not in path.parts, "STAGE_PATH")
    chain = (path, *path.parents)
    need(len(chain) <= 32, "STAGE_DEPTH")
    for directory in reversed(chain):
        ordinary(directory, True)
    return identity(ordinary(path, True))


def names_equal(path: Path, expected: set[str]) -> None:
    before = mark(ordinary(path, True))
    seen: set[str] = set()
    with os.scandir(path) as entries:
        for entry in entries:
            need(len(seen) < len(expected) and entry.name in expected and entry.name not in seen, "ROLE_ROSTER")
            seen.add(entry.name)
    need(seen == expected, "ROLE_ROSTER")
    need(mark(ordinary(path, True)) == before, "DIRECTORY_REPEAT")


def read_fd(fd: int, n: int) -> bytes:
    os.lseek(fd, 0, os.SEEK_SET)
    result = bytearray()
    while len(result) < n:
        part = os.read(fd, min(65536, n - len(result)))
        need(0 < len(part) <= n - len(result), "FILE_EXTENT")
        result.extend(part)
    need(os.read(fd, 1) == b"", "FILE_EOF")
    return bytes(result)


def read_owned_posix(path: Path, cap: int, expected: BodyPin | None = None) -> tuple[bytes, tuple[int, ...]]:
    parent = dirsafe(path.parent)
    initial = mark(ordinary(path, False))
    extent = initial[3]
    need(0 < extent <= cap and (expected is None or expected.extent == extent), "FILE_EXTENT")
    fd = os.open(path, os.O_RDONLY | NATIVE_FLAGS)
    try:
        need(mark(os.fstat(fd)) == initial, "FILE_IDENTITY")
        data = read_fd(fd, extent)
        need(expected is None or sha(data) == expected.sha256, "FILE_PIN")
        need(read_fd(fd, extent) == data and mark(os.fstat(fd)) == initial, "FILE_REPEAT")
        need(mark(ordinary(path, False)) == initial and dirsafe(path.parent) == parent, "FILE_REPEAT")
    finally:
        os.close(fd)
    need(mark(ordinary(path, False)) == initial and dirsafe(path.parent) == parent, "FILE_REPEAT")
    return data, initial


def read_owned_windows(path: Path, cap: int, expected: BodyPin | None = None) -> tuple[bytes, tuple[int, ...]]:
    parent = dirsafe(path.parent)
    initial_info = ordinary(path, False)
    initial = windows_witness(initial_info, "FILE_IDENTITY")
    extent = initial[3]
    need(0 < extent <= cap and (expected is None or expected.extent == extent), "FILE_EXTENT")
    fd = os.open(path, os.O_RDONLY | NATIVE_FLAGS)
    try:
        named, held = windows_relation(path, initial_info, os.fstat(fd), "FILE_IDENTITY")
        need(named == initial, "FILE_IDENTITY")
        data = read_fd(fd, extent)
        need(expected is None or sha(data) == expected.sha256, "FILE_PIN")
        need(windows_witness(os.fstat(fd), "FILE_REPEAT") == held, "FILE_REPEAT")
        need(
            windows_witness(ordinary(path, False), "FILE_FIRST_NAMED") == initial and dirsafe(path.parent) == parent,
            "FILE_FIRST_NAMED",
        )
        need(read_fd(fd, extent) == data, "FILE_REPEAT")
        need(windows_witness(os.fstat(fd), "FILE_REPEAT") == held, "FILE_REPEAT")
        need(
            windows_witness(ordinary(path, False), "FILE_REPEAT") == initial and dirsafe(path.parent) == parent,
            "FILE_REPEAT",
        )
    finally:
        os.close(fd)
    need(
        windows_witness(ordinary(path, False), "FILE_REPEAT") == initial and dirsafe(path.parent) == parent,
        "FILE_REPEAT",
    )
    return data, initial


def read_owned(path: Path, cap: int, expected: BodyPin | None = None) -> tuple[bytes, tuple[int, ...]]:
    if os.name == "nt":
        return read_owned_windows(path, cap, expected)
    return read_owned_posix(path, cap, expected)


def pairs(values: list[tuple[str, object]]) -> dict[str, object]:
    result = {}
    for key, value in values:
        need(type(key) is str and key not in result, "PIN_DUPLICATE")
        result[key] = value
    return result


def pins_from_json(body: bytes) -> dict[str, BodyPin]:
    try:
        value = json.loads(body.decode("utf-8", "strict"), object_pairs_hook=pairs)
    except (UnicodeError, ValueError, RecursionError) as exc:
        if isinstance(exc, Refusal):
            raise
        raise Refusal("PIN_JSON") from exc
    need(type(value) is dict and set(value) == set(NAMES), "PIN_ROSTER")
    result = {}
    total = 0
    for name in NAMES:
        entry = value[name]
        need(type(entry) is dict and set(entry) == {"bytes", "sha256"}, "PIN_SCHEMA")
        n, digest = entry["bytes"], entry["sha256"]
        cap = PE_CAP if name in ("gui.bin", "cli.bin", "zstd.bin") else 2 * 1024 * 1024
        need(type(n) is int and 0 < n <= cap and n <= INPUT_CAP - total, "PIN_EXTENT")
        need(type(digest) is str and DIGEST.fullmatch(digest) is not None, "PIN_DIGEST")
        result[name] = BodyPin(n, digest)
        total += n
    return result


def write_owned_posix(path: Path, data: bytes, pin: BodyPin) -> None:
    parent = dirsafe(path.parent)
    need(pin.extent == len(data) and pin.sha256 == sha(data), "OUTPUT_PIN")
    fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_RDWR | NATIVE_FLAGS, 0o600)
    try:
        first = os.fstat(fd)
        need(
            stat.S_ISREG(first.st_mode)
            and first.st_nlink == 1
            and first.st_size == 0
            and identity(first) == identity(ordinary(path, False)),
            "OUTPUT_IDENTITY",
        )
        view = memoryview(data)
        offset = 0
        while offset < len(view):
            count = os.write(fd, view[offset : offset + 65536])
            need(0 < count <= min(65536, len(view) - offset), "OUTPUT_WRITE")
            offset += count
        os.fsync(fd)
        final = mark(os.fstat(fd))
        need(final[:3] == identity(first) and final[3] == len(data) and final[4] == 1, "OUTPUT_IDENTITY")
        need(read_fd(fd, len(data)) == data and read_fd(fd, len(data)) == data, "OUTPUT_REPEAT")
        need(
            mark(os.fstat(fd)) == final == mark(ordinary(path, False)) and dirsafe(path.parent) == parent,
            "OUTPUT_REPEAT",
        )
    finally:
        os.close(fd)
    need(mark(ordinary(path, False)) == final and dirsafe(path.parent) == parent, "OUTPUT_REPEAT")


def write_owned_windows(path: Path, data: bytes, pin: BodyPin) -> None:
    parent = dirsafe(path.parent)
    need(pin.extent == len(data) and pin.sha256 == sha(data), "OUTPUT_PIN")
    fd = os.open(path, os.O_CREAT | os.O_EXCL | os.O_RDWR | NATIVE_FLAGS, 0o600)
    try:
        first_named, first = windows_relation(path, ordinary(path, False), os.fstat(fd), "OUTPUT_IDENTITY")
        need(first[3] == first_named[3] == 0, "OUTPUT_IDENTITY")
        view = memoryview(data)
        offset = 0
        while offset < len(view):
            count = os.write(fd, view[offset : offset + 65536])
            need(0 < count <= min(65536, len(view) - offset), "OUTPUT_WRITE")
            offset += count
        os.fsync(fd)
        final_info = os.fstat(fd)
        final = windows_witness(final_info, "OUTPUT_IDENTITY")
        need(
            final[:3] == first[:3]
            and final[3] == len(data)
            and final[4] == 1
            and final[7] == first[7]
            and final[-1] == first[-1],
            "OUTPUT_IDENTITY",
        )
        # The only cross-view mtime exception is this newly created own
        # output after flush, just as in the admitted MSIX close relation.
        before_close, repeated_held = windows_relation(
            path, ordinary(path, False), final_info, "OUTPUT_IDENTITY", after_write=True
        )
        need(repeated_held == final, "OUTPUT_IDENTITY")
        need(read_fd(fd, len(data)) == data, "OUTPUT_REPEAT")
        need(windows_witness(os.fstat(fd), "OUTPUT_REPEAT") == final, "OUTPUT_REPEAT")
        need(
            windows_witness(ordinary(path, False), "OUTPUT_FIRST_NAMED") == before_close
            and dirsafe(path.parent) == parent,
            "OUTPUT_FIRST_NAMED",
        )
        need(read_fd(fd, len(data)) == data, "OUTPUT_REPEAT")
        need(windows_witness(os.fstat(fd), "OUTPUT_REPEAT") == final, "OUTPUT_REPEAT")
        need(
            windows_witness(ordinary(path, False), "OUTPUT_REPEAT") == before_close and dirsafe(path.parent) == parent,
            "OUTPUT_REPEAT",
        )
    finally:
        os.close(fd)
    # A close may finalize the named last-write time. Preserve every
    # other named field and the exact held cross-view identity.
    closed_info = ordinary(path, False)
    closed, repeated_held = windows_relation(path, closed_info, final_info, "OUTPUT_CLOSE_IDENTITY", after_write=True)
    need(
        repeated_held == final
        and closed[:5] == before_close[:5]
        and closed[6:] == before_close[6:]
        and dirsafe(path.parent) == parent,
        "OUTPUT_CLOSE_IDENTITY",
    )
    repeated, current = read_owned_windows(path, len(data), pin)
    need(repeated == data and current == closed, "OUTPUT_REPEAT")


def write_owned(path: Path, data: bytes, pin: BodyPin) -> None:
    if os.name == "nt":
        write_owned_windows(path, data, pin)
    else:
        write_owned_posix(path, data, pin)


def exact_output(payload: Path, target_pins: dict[str, BodyPin], root_identity: tuple[int, int, int]) -> None:
    expected: dict[str, set[str]] = {"": set()}
    for target in TARGETS:
        components = target.split("/")
        parent = ""
        for part in components[:-1]:
            expected[parent].add(part)
            parent = (parent + "/" + part).lstrip("/")
            expected.setdefault(parent, set())
        expected[parent].add(components[-1])
    need(dirsafe(payload) == root_identity, "OUTPUT_ROOT")
    for directory, children in expected.items():
        path = payload / directory
        dirsafe(path)
        names_equal(path, children)
    seen = set()
    for target in TARGETS:
        pin = target_pins[target]
        _, witness = read_owned(payload / target, pin.extent, pin)
        need(witness[:2] not in seen, "OUTPUT_ALIAS")
        seen.add(witness[:2])
    need(len(seen) == len(TARGETS) and dirsafe(payload) == root_identity, "OUTPUT_ROOT")
    for directory, children in expected.items():
        names_equal(payload / directory, children)


def materialize(root: Path, expected_parent: Path) -> dict[str, object]:
    """The caller authorizes this exact new private stage, never arbitrary paths."""
    need(
        type(root) is type(expected_parent)
        and isinstance(root, Path)
        and root.is_absolute()
        and expected_parent.is_absolute()
        and str(root.parent) == str(expected_parent)
        and STAGE_NAME.fullmatch(root.name) is not None,
        "STAGE_PATH",
    )
    parent_mark = dirsafe(expected_parent)
    root_mark = dirsafe(root)
    names_equal(root, {"input"})
    source = root / "input"
    source_mark = mark(ordinary(source, True))
    names_equal(source, set(NAMES) | {PIN_FILE})
    data, pin_mark = read_owned(source / PIN_FILE, 16384)
    pins = pins_from_json(data)
    marks = {PIN_FILE: pin_mark}
    bodies = {}
    source_inputs = {}
    for name in NAMES:
        raw, witness = read_owned(source / name, pins[name].extent, pins[name])
        marks[name] = witness
        source_inputs[name] = raw
    need(len({v[:2] for v in marks.values()}) == len(marks), "INPUT_ALIAS")
    for name, target in INPUTS.items():
        bodies[target] = source_inputs[name]
    bodies["licenses/LICENSES/AGPL-3.0-historical-root.txt"] = source_inputs["root-license.bin"]
    for target in PE_ROLES:
        observe_pe(bodies[target], target.endswith(".dll"))
    bodies["flitzzip-runtime-dependencies.json"] = make_runtime_identity(
        source_inputs["zstd.bin"], source_inputs["zstd-header.bin"]
    )
    logo_rows = []
    for size, name in LOGOS:
        logo = render_mark(source_inputs["mark.svg.bin"], size)
        bodies["resources/brand/msix/" + name] = logo.png
        logo_rows.append((size, logo.scanline_sha256, sha(logo.png)))
    target_pins = {k: BodyPin(len(v), sha(v)) for k, v in bodies.items()}
    for name, target in INPUTS.items():
        need(target_pins[target] == pins[name], "INPUT_BINDING")
    need(target_pins["licenses/LICENSES/AGPL-3.0-historical-root.txt"] == pins["root-license.bin"], "INPUT_BINDING")
    relation = observe_private_payload(bodies, target_pins)
    receipt = {
        "state": "PRIVATE_CANDIDATE_PAYLOAD_MATERIALIZED_IMPORT_NAMES_UNRESOLVED",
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
        "logos": logo_rows,
        "bytes": relation.total_bytes,
        "inputRoles": len(NAMES),
        "wimEsdSwm": "DISABLED_NOT_PARITY",
        "loader": "UNASSESSED",
        "nativeFileId": "UNASSESSED",
        "effectiveAcl": "UNASSESSED",
        "rights": "UNASSESSED",
        "install": False,
        "package": False,
        "sign": False,
        "submit": False,
    }
    need(len(json.dumps(receipt, ensure_ascii=True, separators=(",", ":")).encode("ascii")) <= 262144, "RECEIPT_CAP")
    # No physical payload directory or file is created before the full
    # closed byte relation, source/producer geometry and PE manifest pass.
    names_equal(root, {"input"})
    need(
        dirsafe(root) == root_mark
        and dirsafe(expected_parent) == parent_mark
        and mark(ordinary(source, True)) == source_mark,
        "INPUT_REPEAT",
    )
    for name, witness in marks.items():
        need(file_witness(ordinary(source / name, False), "INPUT_REPEAT") == witness, "INPUT_REPEAT")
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
    need(
        dirsafe(root) == root_mark
        and dirsafe(expected_parent) == parent_mark
        and mark(ordinary(source, True)) == source_mark,
        "INPUT_REPEAT",
    )
    names_equal(root, {"input", "payload"})
    names_equal(source, set(NAMES) | {PIN_FILE})
    for name, witness in marks.items():
        need(file_witness(ordinary(source / name, False), "INPUT_REPEAT") == witness, "INPUT_REPEAT")
    return receipt


def main() -> int:
    try:
        need(len(sys.argv) == 3, "ARGUMENT")
        receipt = materialize(Path(sys.argv[1]), Path(sys.argv[2]))
        print("FLITZ_STORE_STAGE_B_PRIVATE " + json.dumps(receipt, ensure_ascii=True, separators=(",", ":")))
        return 0
    except (Refusal, ProducerRefusal) as exc:
        # Both selected first-party modules emit fixed finite codes only.
        code = str(exc)
        if re.fullmatch(r"[A-Z_]{1,64}", code) is None:
            code = "UNCLASSIFIED"
    except (OSError, ValueError, TypeError, RecursionError, OverflowError):
        code = "IO_OR_CONTRACT"
    print(
        "FLITZ_STORE_STAGE_B_PRIVATE "
        + json.dumps(
            {
                "state": "HOLD",
                "predicate": code,
                "materialized": "UNASSESSED",
                "install": False,
                "package": False,
                "sign": False,
                "submit": False,
            },
            separators=(",", ":"),
        )
    )
    return 78


if __name__ == "__main__":
    raise SystemExit(main())
