"""Prove explicitly admitted upstream text imports without excluding scanner input.

Only the registered LZ4 component can receive this classification. Schema 1
retains complete archive/member proof. Schema 2 supports only a separately pinned
official Git source identity and all three exact library bodies; it never
asserts archive equivalence. Malformed or adapted Git input fails closed.
Local adaptations of the legacy archive import retain the ordinary function gates.
No source classification excludes any scanner input.
"""

from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import json
import os
import re
import stat
import sys
import tarfile
import zlib
from pathlib import Path, PurePosixPath

if __package__:
    from .json_input import decode_json
    from .native_build_provenance import input_path
else:
    from json_input import decode_json
    from native_build_provenance import input_path

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = "third_party/lz4/upstream.json"
SOURCE_ROOT = "third_party/lz4/"
SOURCE_NAMES = frozenset(("lz4.c", "lz4.h", "LICENSE"))
MAX_ARCHIVE_BYTES = 8 * 1024 * 1024
MAX_EXPANDED_BYTES = 32 * 1024 * 1024
MAX_SOURCE_BYTES = 2 * 1024 * 1024
MAX_MEMBERS = 4096
GIT_ROOT = "third_party/upstream/lz4/1.12.0/"


def bounded_input(root: Path, name: str, maximum: int) -> bytes:
    """Read one regular, contained input; reject size drift and concurrent writes."""
    path = input_path(root, name)
    before = path.stat()
    if before.st_size > maximum:
        raise ValueError("Vendor import input exceeds its byte budget")
    with path.open("rb") as stream:
        result = stream.read(maximum + 1)
    after = path.stat()
    if len(result) > maximum or (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
        raise ValueError("Vendor import input changed during reading")
    return result


def expected_git_manifest() -> dict:
    """Return the sole closed Git-source manifest, not an authority supplied by a caller."""
    return {
        "schema_version": 2,
        "component": "lz4",
        "version": "1.12.0",
        "proof_kind": "immutable-git-source",
        "repository": "lz4/lz4",
        "tag": "v1.12.0",
        "commit": "36f36d0f3e59668936da3d2b3a48e85cd1613062",
        "root": "101bba2a69186ae16d4e9cf900821f57c049a336",
        "origin": GIT_ROOT + "git-origin.json",
        "commit_body": GIT_ROOT + "git-commit.raw",
        "listing": GIT_ROOT + "git-tree-listing.json",
        "files": ["LICENSE", "lz4.c", "lz4.h"],
    }


def admit_git_manifest(value: object) -> dict:
    expected = expected_git_manifest()
    if (
        type(value) is not dict
        or set(value) != set(expected)
        or any(type(value[key]) is not type(wanted) or value[key] != wanted for key, wanted in expected.items())
        or any(type(name) is not str for name in value["files"])
    ):
        raise ValueError("Git source manifest is not exact")
    return value


def _git_proof_module():
    if __package__:
        from . import lz4_git_source_receipt as proof
    else:
        import lz4_git_source_receipt as proof

    return proof


def _git_file_stamp(info: os.stat_result) -> tuple:
    """Ordinary path/held file metadata, not a native Windows FileId or ACL attestation."""
    attributes = getattr(info, "st_file_attributes", 0)
    if not stat.S_ISREG(info.st_mode) or info.st_ino <= 0 or info.st_nlink != 1 or attributes & 0x451640:
        raise ValueError("Git source proof ordinary file required")
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
        attributes,
    )


def _git_windows_views() -> bool:
    return os.name == "nt"


def _git_file_view(info: os.stat_result, windows: bool) -> tuple[tuple, int | None]:
    stamp = _git_file_stamp(info)
    if not windows:
        return stamp, None
    birthtime = getattr(info, "st_birthtime_ns", None)
    if type(birthtime) is not int or type(stamp[8]) is not int:
        raise ValueError("Git source proof Windows birthtime metadata required")
    return stamp, birthtime


def _git_view_relation(named: tuple, held: tuple, windows: bool) -> str:
    """Compare exact common fields without conflating Windows time views."""
    if not windows:
        return "match" if named == held else "stamp"
    named_stamp, named_birth = named
    held_stamp, held_birth = held
    # CPython Windows path stat exposes birthtime as ctime, whereas held
    # fstat retains ChangeTime. Both independently expose CreationTime.
    if (
        type(named_birth) is not int
        or type(held_birth) is not int
        or type(named_stamp[8]) is not int
        or type(held_stamp[8]) is not int
        or named_birth != held_birth
        or named_stamp[8] != named_birth
    ):
        return "birthtime"
    if named_stamp[:8] != held_stamp[:8] or named_stamp[9] != held_stamp[9]:
        return "stamp"
    return "match"


def git_exact_input(root: Path, name: str, extent: int, expected_sha256: str) -> bytes:
    """Bound and repeat one exact held body; never normalize Git bytes or execute them.

    The caller supplies only the independently frozen role extent/hash. Windows
    named and held ctime are distinct observed views, each repeated in full.
    Path/CRT metadata is not native FileId or adversarial namespace/loader custody.
    """
    if (
        type(extent) is not int
        or not 0 < extent <= 262144
        or type(expected_sha256) is not str
        or re.fullmatch(r"[a-f0-9]{64}", expected_sha256) is None
    ):
        raise ValueError("Git source proof input pin invalid")
    path = input_path(root, name)
    windows = _git_windows_views()
    named_view = _git_file_view(path.lstat(), windows)
    before = named_view[0]
    if before[6] != extent:
        raise ValueError("Git source proof input extent differs")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_CLOEXEC", 0)
    flags |= getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
    fd = os.open(path, flags)
    try:
        if os.get_inheritable(fd):
            raise ValueError("Git source proof held identity differs class=inheritable")
        held_view = _git_file_view(os.fstat(fd), windows)
        held = held_view[0]
        relation = _git_view_relation(named_view, held_view, windows)
        if relation == "birthtime":
            raise ValueError("Git source proof held identity differs class=birthtime")
        if relation != "match":
            # Bits follow the exact stamp order: dev, ino, mode, uid, gid,
            # nlink, size, mtime_ns, ctime_ns, attributes. No values are emitted.
            mask = sum(
                1 << ordinal
                for ordinal, (named, opened) in enumerate(zip(before, held, strict=True))
                if named != opened
            )
            raise ValueError(f"Git source proof held identity differs class=stamp mask={mask:03x}")
        result = bytearray()
        while len(result) < extent:
            part = os.read(fd, min(65536, extent - len(result)))
            if not part:
                raise ValueError("Git source proof incomplete body")
            result.extend(part)
        if os.read(fd, 1) or _git_file_view(os.fstat(fd), windows) != held_view:
            raise ValueError("Git source proof held extent changed")
        if hashlib.sha256(result).hexdigest() != expected_sha256:
            raise ValueError("Git source proof body digest mismatch")
        if windows and (input_path(root, name) != path or _git_file_view(path.lstat(), windows) != named_view):
            raise ValueError("Git source proof first named identity changed")
        if os.lseek(fd, 0, os.SEEK_SET) != 0:
            raise ValueError("Git source proof repeat position")
        at = 0
        while at < extent:
            part = os.read(fd, min(65536, extent - at))
            if not part or part != result[at : at + len(part)]:
                raise ValueError("Git source proof repeat differs")
            at += len(part)
        if os.read(fd, 1) or _git_file_view(os.fstat(fd), windows) != held_view:
            raise ValueError("Git source proof repeat extent changed")
        if input_path(root, name) != path or _git_file_view(path.lstat(), windows) != named_view:
            raise ValueError("Git source proof named identity changed")
        return bytes(result)
    finally:
        os.close(fd)


def _git_projection(result: object) -> dict:
    """Accept the one exact official relation result, not a caller-declared source hash.

    The separately qualified pure validator must already have checked the actual
    immutable origin, commit, full native tree and actual three role bodies.
    """
    proof = _git_proof_module()
    a = proof.OFFICIAL
    expected = proof.Result(
        "OFFICIAL_PINNED_GIT_SOURCE_RELATION",
        a.repository,
        a.tag,
        a.commit,
        a.root,
        a.rows,
        a.tree_nodes,
        a.blobs,
        a.tree_raw_bytes,
        "8df6e98afdd6739e03462da1a81a5aeb5e20c42430c5acc48cab6d6de925a4da",
        3,
        195517,
        "b5ab1521d87792ad409d79ec3e89adbf6d729cd0dedf6e9d98a54081a27be459",
        "OFFICIAL_API_OBSERVATION_EXTERNAL_TRUST",
    )
    if type(result) is not proof.Result or result != expected:
        raise ValueError("Git source proof relation is not exact")
    # Explicit bool identity, never equate a numeric zero with a false authority.
    if any(
        getattr(result, field) is not False
        for field in (
            "local_signature_verified",
            "archive_equivalent",
            "vendor_execution_authorized",
            "build_authorized",
            "runtime_qualified",
            "rights_assessed",
            "distribution_authorized",
            "title_authority",
            "store_certified",
        )
    ):
        raise ValueError("Git source proof authority differs")
    hashes = {SOURCE_ROOT + role.path.removeprefix("lib/"): role.body.sha256 for role in a.roles}
    return {
        "schema_version": 2,
        "component": "lz4",
        "version": "1.12.0",
        "proof_kind": "immutable-git-source",
        "repository": a.repository,
        "tag": a.tag,
        "commit": a.commit,
        "root": a.root,
        "tree_ledger_sha256": result.tree_ledger_sha256,
        "selected_ledger_sha256": result.selected_ledger_sha256,
        "selected_bytes": result.selected_bytes,
        "publisher_origin": result.publisher_origin,
        "archive_equivalent": False,
        "local_signature_verified": False,
        "canonical_paths": sorted(hashes),
        "adapted_paths": [],
        "source_sha256": hashes,
    }


def classify_git(root: Path, manifest: dict) -> dict:
    """Join independently pinned metadata and three exact current source bodies.

    Import the qualified proof only for schema 2; historical standalone archive
    fixtures and their existing v1 classifier do not need this new module.
    """
    admit_git_manifest(manifest)
    proof = _git_proof_module()
    a = proof.OFFICIAL
    if (a.repository, a.tag, a.commit, a.root) != (
        manifest["repository"],
        manifest["tag"],
        manifest["commit"],
        manifest["root"],
    ):
        raise ValueError("Git source authority differs")
    origin = git_exact_input(root, manifest["origin"], a.origin.bytes, a.origin.sha256)
    commit = git_exact_input(root, manifest["commit_body"], a.commit_body.bytes, a.commit_body.sha256)
    listing = git_exact_input(root, manifest["listing"], a.listing.bytes, a.listing.sha256)
    bodies = tuple(
        proof.Body(
            role.path,
            git_exact_input(root, SOURCE_ROOT + role.path.removeprefix("lib/"), role.body.bytes, role.body.sha256),
        )
        for role in a.roles
    )
    result = proof.resolve(a, proof.Evidence(origin, commit, listing, bodies))
    # Reobserve the exact provenance and selected bodies after the immutable
    # relation check. This is bounded content observation, not loader custody.
    for name, pin, body in (
        (manifest["origin"], a.origin, origin),
        (manifest["commit_body"], a.commit_body, commit),
        (manifest["listing"], a.listing, listing),
    ):
        if git_exact_input(root, name, pin.bytes, pin.sha256) != body:
            raise ValueError("Git source proof metadata changed")
    for role, body in zip(a.roles, bodies, strict=True):
        if (
            git_exact_input(root, SOURCE_ROOT + role.path.removeprefix("lib/"), role.body.bytes, role.body.sha256)
            != body.raw
        ):
            raise ValueError("Git source proof selected body changed")
    return _git_projection(result)


def import_manifest(root: Path) -> dict:
    """Admit only the fixed publisher, complete member set and canonical provenance layout."""
    value = decode_json(bounded_input(root, MANIFEST, 65536))
    if type(value) is dict and type(value.get("schema_version")) is int and value["schema_version"] == 2:
        return admit_git_manifest(value)
    fields = {"schema_version", "component", "version", "url", "archive", "files"}
    if not isinstance(value, dict) or set(value) != fields:
        raise ValueError("Vendor import manifest has an unknown schema")
    version = value["version"]
    if type(value["schema_version"]) is not int or value["schema_version"] != 1 or value["component"] != "lz4":
        raise ValueError("Vendor import component or schema is not admitted")
    if not isinstance(version, str) or re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version) is None:
        raise ValueError("Vendor import release identity is invalid")
    files = value["files"]
    if not isinstance(files, list) or len(files) != len(SOURCE_NAMES) or any(type(name) is not str for name in files):
        raise ValueError("Vendor import member inventory is incomplete")
    if set(files) != SOURCE_NAMES:
        raise ValueError("Vendor import member inventory is outside its admitted scope")
    if value["archive"] != f"third_party/upstream/lz4/{version}/lz4-{version}.tar.gz":
        raise ValueError("Vendor import archive path differs from its version")
    admitted_urls = {
        f"https://github.com/lz4/lz4/releases/download/v{version}/lz4-{version}.tar.gz",
        f"https://github.com/lz4/lz4/archive/refs/tags/v{version}.tar.gz",
    }
    if not isinstance(value["url"], str) or value["url"] not in admitted_urls:
        raise ValueError("Vendor import publisher differs from its admitted origin")
    return value


def release_sources(root: Path, manifest: dict) -> tuple[str, dict[str, bytes]]:
    """Authenticate the complete archive, then read bounded regular members without extraction."""
    archive = manifest["archive"]
    checksum_path = PurePosixPath(archive).with_name("SHA256SUMS").as_posix()
    checksums = bounded_input(root, checksum_path, 1024).decode("ascii")
    match = re.fullmatch(r"([a-f0-9]{64})  " + re.escape(PurePosixPath(archive).name) + r"\r?\n?", checksums)
    if match is None:
        raise ValueError("Vendor import checksum inventory is not exact")
    compressed = bounded_input(root, archive, MAX_ARCHIVE_BYTES)
    digest = hashlib.sha256(compressed).hexdigest()
    if digest != match[1]:
        raise ValueError("Vendor import archive digest mismatch")
    with gzip.GzipFile(fileobj=io.BytesIO(compressed)) as stream:
        decoded = stream.read(MAX_EXPANDED_BYTES + 1)
    if len(decoded) > MAX_EXPANDED_BYTES:
        raise ValueError("Vendor import archive expansion exceeds its byte budget")
    wanted = {f"lz4-{manifest['version']}/lib/{name}": name for name in SOURCE_NAMES}
    selected: dict[str, bytes] = {}
    seen: set[str] = set()
    with tarfile.open(fileobj=io.BytesIO(decoded), mode="r:") as source:
        for count, member in enumerate(source, 1):
            if count > MAX_MEMBERS:
                raise ValueError("Vendor import archive exceeds its member budget")
            path = PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or ":" in member.name or "\\" in member.name:
                raise ValueError("Vendor import archive contains an unsafe member path")
            if member.name in seen:
                raise ValueError("Vendor import archive contains duplicate members")
            seen.add(member.name)
            if member.name not in wanted:
                continue
            if not member.isfile() or not 0 <= member.size <= MAX_SOURCE_BYTES:
                raise ValueError("Vendor import source member is linked or oversized")
            with source.extractfile(member) as stream:
                payload = stream.read(MAX_SOURCE_BYTES + 1)
            if len(payload) != member.size:
                raise ValueError("Vendor import source member is incomplete")
            selected[wanted[member.name]] = payload.replace(b"\r\n", b"\n")
    if set(selected) != SOURCE_NAMES:
        raise ValueError("Vendor import archive lacks an exact source member")
    return digest, selected


def classify(root: Path = ROOT) -> dict:
    """Classify the complete component; malformed provenance fails instead of granting admission.

    Local adaptations are reported separately and receive no numeric-gate
    exemption. All source files and security findings remain scanner inputs.
    """
    manifest = import_manifest(root)
    if manifest["schema_version"] == 2:
        return classify_git(root, manifest)
    archive_digest, upstream = release_sources(root, manifest)
    hashes, adapted = {}, []
    for name in sorted(SOURCE_NAMES):
        path = SOURCE_ROOT + name
        current = bounded_input(root, path, MAX_SOURCE_BYTES).replace(b"\r\n", b"\n")
        hashes[path] = hashlib.sha256(current).hexdigest()
        if current != upstream[name]:
            adapted.append(path)
    return {
        "schema_version": 1,
        "component": "lz4",
        "version": manifest["version"],
        "archive": manifest["archive"],
        "archive_sha256": archive_digest,
        "canonical_paths": [] if adapted else sorted(hashes),
        "adapted_paths": adapted,
        "source_sha256": hashes,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument(
        "--require-canonical", action="store_true", help="Reject local adaptations during import qualification"
    )
    args = parser.parse_args()
    result = classify(args.root)
    if args.require_canonical and result["adapted_paths"]:
        raise ValueError("Vendor import has local adaptations; ordinary function gates remain required")
    print(json.dumps(result, sort_keys=True, allow_nan=False))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, EOFError, ValueError, RecursionError, tarfile.TarError, zlib.error) as error:
        print(f"Vendor import proof failed: {error}", file=sys.stderr)
        raise SystemExit(1) from error
