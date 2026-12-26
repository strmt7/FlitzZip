"""LZ4 immutable Git-source evidence relation; no acquisition or vendor execution.

This is distinct from the existing archive-based verifier. A reviewed official
source pin is independent of the supplied bodies. Native Git SHA-1 is object
identity, not authenticity; strong digests are separate. No local signature,
archive-equivalence, runtime, distribution, or product authority is granted.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from enum import StrEnum
from hashlib import sha1, sha256

SCHEMA = "flitz.lz4-git-source-listing/1"
OFFICIAL_ORIGIN = "flitz.lz4-official-git-source-origin/1"
SYNTHETIC_ORIGIN = "flitz.synthetic-lz4-git-source-origin/1"
MAX_ORIGIN = 8192
MAX_COMMIT = 65536
MAX_LISTING = 262144
MAX_ROWS = 4096
MAX_TREE_BYTES = 1048576
MAX_BLOB_SIZE = 67108864
MAX_SELECTED_BODY = 262144
MAX_SELECTED_BYTES = 524288
HEX40 = re.compile(r"[a-f0-9]{40}", re.ASCII)
HEX64 = re.compile(r"[a-f0-9]{64}", re.ASCII)
COMPONENT = re.compile(r"[A-Za-z0-9._+-]{1,64}", re.ASCII)
ROLES = ("lib/LICENSE", "lib/lz4.c", "lib/lz4.h")


class Refusal(ValueError):
    """Fixed diagnostic only; no external strings or source bytes."""


class Mode(StrEnum):
    SYNTHETIC = "SYNTHETIC"
    OFFICIAL_PINNED = "OFFICIAL_PINNED"


@dataclass(frozen=True)
class Pin:
    bytes: int
    sha256: str


@dataclass(frozen=True)
class RolePin:
    path: str
    native: str
    body: Pin


@dataclass(frozen=True)
class Authority:
    mode: Mode
    repository: str
    tag: str
    commit: str
    root: str
    origin: Pin
    commit_body: Pin
    listing: Pin
    rows: int
    tree_nodes: int
    blobs: int
    tree_raw_bytes: int
    root_sha256: str
    roles: tuple[RolePin, ...]


@dataclass(frozen=True)
class Body:
    path: str
    raw: bytes


@dataclass(frozen=True)
class Evidence:
    origin: bytes
    commit: bytes
    listing: bytes
    bodies: tuple[Body, ...]


@dataclass(frozen=True)
class Row:
    path: str
    mode: str
    kind: str
    native: str
    size: int | None


@dataclass(frozen=True)
class Result:
    state: str
    repository: str
    tag: str
    commit: str
    root: str
    rows: int
    tree_nodes: int
    blobs: int
    tree_raw_bytes: int
    tree_ledger_sha256: str
    selected_roles: int
    selected_bytes: int
    selected_ledger_sha256: str
    publisher_origin: str
    local_signature_verified: bool = False
    archive_equivalent: bool = False
    vendor_execution_authorized: bool = False
    build_authorized: bool = False
    runtime_qualified: bool = False
    rights_assessed: bool = False
    distribution_authorized: bool = False
    title_authority: bool = False
    store_certified: bool = False


# Independently selected exact official source identities. The actual origin
# record is a separately retained official API observation, not a local
# cryptographic signer verification. It cannot grant archive equivalence.
OFFICIAL = Authority(
    Mode.OFFICIAL_PINNED,
    "lz4/lz4",
    "v1.12.0",
    "36f36d0f3e59668936da3d2b3a48e85cd1613062",
    "101bba2a69186ae16d4e9cf900821f57c049a336",
    Pin(932, "a80c96ed09fe38d905c63ed8e7c5689dc45fa0b1d05d94cd86e86bec9ed9dee4"),
    Pin(1141, "7a94b65d36101640e26b5fba02b06d00236773c162cfb631f8da07c9b954fd02"),
    Pin(35414, "7d43b123380ccb1df5a859499ac628613e42b82f8bc06bf7b9cedbb88261b1f6"),
    277,
    46,
    232,
    11356,
    "2ceeb16da208554ae68b96e31279d17a37f5b812fdccf455f79fbc560711e4cd",
    (
        RolePin(
            "lib/LICENSE",
            "488491695a6b6984aa3a49a8392b192ed2bcac1d",
            Pin(1311, "8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c"),
        ),
        RolePin(
            "lib/lz4.c",
            "470f3adebfa86035733984c141e4a558009c3870",
            Pin(147024, "65cbd7c7c6f5a5748ddd11696e3951c5b0552bea1487d716e330b04e3f9d55cd"),
        ),
        RolePin(
            "lib/lz4.h",
            "cabfd277edba1645f71a1e7825cc21bc92179eda",
            Pin(47182, "b91d321af29c09be42637a36eaecd84b23b29f7228ba063b88ef6bf1c1937e06"),
        ),
    ),
)


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def canonical(obj: object) -> bytes:
    return (
        json.dumps(obj, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")
        + b"\n"
    )


def native(kind: str, raw: bytes) -> str:
    # Git SHA-1 is only native object addressing in this fixed source profile.
    return sha1(f"{kind} {len(raw)}\0".encode("ascii") + raw, usedforsecurity=False).hexdigest()


def oid(value: object, code: str) -> str:
    need(type(value) is str and HEX40.fullmatch(value) is not None and value != "0" * 40, code)
    return value


def strong(value: object, code: str) -> str:
    need(type(value) is str and HEX64.fullmatch(value) is not None, code)
    return value


def integer(value: object, lo: int, hi: int, code: str) -> int:
    need(type(value) is int and lo <= value <= hi, code)
    return value


def check_pin(pin: Pin, cap: int, code: str) -> None:
    need(type(pin) is Pin, code)
    integer(pin.bytes, 1, cap, code)
    strong(pin.sha256, code)


def admission(authority: Authority) -> None:
    need(type(authority) is Authority and type(authority.mode) is Mode, "LZ4_AUTHORITY_TYPE")
    need(type(authority.repository) is str and type(authority.tag) is str, "LZ4_AUTHORITY_DOMAIN")
    oid(authority.commit, "LZ4_COMMIT_PIN")
    oid(authority.root, "LZ4_ROOT_PIN")
    check_pin(authority.origin, MAX_ORIGIN, "LZ4_ORIGIN_PIN")
    check_pin(authority.commit_body, MAX_COMMIT, "LZ4_COMMIT_PIN")
    check_pin(authority.listing, MAX_LISTING, "LZ4_LISTING_PIN")
    integer(authority.rows, 1, MAX_ROWS, "LZ4_ROW_PIN")
    integer(authority.tree_nodes, 1, authority.rows + 1, "LZ4_TREE_PIN")
    integer(authority.blobs, 1, authority.rows, "LZ4_BLOB_PIN")
    need(authority.tree_nodes + authority.blobs == authority.rows + 1, "LZ4_ROW_GEOMETRY")
    integer(authority.tree_raw_bytes, 1, MAX_TREE_BYTES, "LZ4_TREE_EXTENT_PIN")
    strong(authority.root_sha256, "LZ4_ROOT_STRONG_PIN")
    need(type(authority.roles) is tuple and len(authority.roles) == len(ROLES), "LZ4_ROLE_PIN_ROSTER")
    total = 0
    for role, name in zip(authority.roles, ROLES, strict=True):
        need(type(role) is RolePin and type(role.path) is str and role.path == name, "LZ4_ROLE_PIN_ROSTER")
        oid(role.native, "LZ4_ROLE_NATIVE_PIN")
        check_pin(role.body, MAX_SELECTED_BODY, "LZ4_ROLE_BODY_PIN")
        total += role.body.bytes
    need(total <= MAX_SELECTED_BYTES, "LZ4_SELECTED_CAP")
    if authority.mode is Mode.OFFICIAL_PINNED:
        need(authority == OFFICIAL, "LZ4_EXTERNAL_OFFICIAL_PIN")
    else:
        need(authority.repository == "synthetic/lz4" and authority.tag == "synthetic-v1", "LZ4_SYNTHETIC_DOMAIN")


def pinned(raw: bytes, pin: Pin, code: str) -> None:
    need(type(raw) is bytes and len(raw) == pin.bytes, code)
    need(sha256(raw).hexdigest() == pin.sha256, code)


def strict_pairs(pairs: list[tuple[str, object]]) -> dict[str, object]:
    result: dict[str, object] = {}
    for key, value in pairs:
        need(type(key) is str and key not in result, "LZ4_JSON_DUPLICATE")
        result[key] = value
    return result


def no_number(_text: str) -> object:
    raise Refusal("LZ4_JSON_NUMBER")


def bounded_int(text: str) -> int:
    need(len(text) <= 12, "LZ4_JSON_NUMBER")
    return int(text)


def strict_json(raw: bytes) -> object:
    need(type(raw) is bytes and 0 < len(raw) <= MAX_LISTING, "LZ4_JSON_EXTENT")
    need(raw.isascii() and raw.endswith(b"\n") and b"\r" not in raw and b"\0" not in raw, "LZ4_JSON_ASCII")
    depth = 0
    string = False
    for octet in raw:
        need(octet != 92, "LZ4_JSON_ESCAPE")
        if octet == 34:
            string = not string
        elif not string:
            if octet in (123, 91):
                depth += 1
                need(depth <= 4, "LZ4_JSON_DEPTH")
            elif octet in (125, 93):
                depth -= 1
                need(depth >= 0, "LZ4_JSON_DEPTH")
    need(not string and depth == 0, "LZ4_JSON_DEPTH")
    try:
        value = json.loads(
            raw, object_pairs_hook=strict_pairs, parse_int=bounded_int, parse_float=no_number, parse_constant=no_number
        )
    except Refusal:
        raise
    except (UnicodeError, ValueError, RecursionError):
        raise Refusal("LZ4_JSON_PARSE") from None
    need(canonical(value) == raw, "LZ4_JSON_CANONICAL")
    return value


def origin_check(authority: Authority, raw: bytes) -> str:
    pinned(raw, authority.origin, "LZ4_ORIGIN_BODY")
    value = strict_json(raw)
    need(type(value) is dict, "LZ4_ORIGIN_SCHEMA")
    base = {
        "repository": authority.repository,
        "tag": authority.tag,
        "commit": authority.commit,
        "tree": authority.root,
    }
    if authority.mode is Mode.SYNTHETIC:
        base |= {"schema": SYNTHETIC_ORIGIN, "synthetic": True}
        need(set(value) == set(base), "LZ4_ORIGIN_SCHEMA")
        need(all(type(value[k]) is type(v) and value[k] == v for k, v in base.items()), "LZ4_ORIGIN_BINDING")
        return "SYNTHETIC_ONLY"
    base |= {
        "schema": OFFICIAL_ORIGIN,
        "repositoryId": 18106269,
        "tagType": "commit",
        "tagObject": authority.commit,
        "commitVerificationReported": True,
        "verificationReason": "valid",
        "verifiedAt": "2026-12-24T23:56:42Z",
        "commitBodySHA256": authority.commit_body.sha256,
        "releaseId": 496742025,
        "publishedAt": "2026-12-25T00:02:38Z",
        "archiveEquivalence": False,
        "localSignatureVerified": False,
    }
    separate = {"verificationPayloadSHA256", "verificationSignatureSHA256", "releaseAsset"}
    need(set(value) == set(base) | separate, "LZ4_ORIGIN_SCHEMA")
    need(all(type(value[k]) is type(v) and value[k] == v for k, v in base.items()), "LZ4_ORIGIN_BINDING")
    for key in ("verificationPayloadSHA256", "verificationSignatureSHA256"):
        strong(value[key], "LZ4_ORIGIN_VERIFICATION_METADATA")
    asset = value["releaseAsset"]
    expected = {
        "id": 937539159,
        "bytes": 620526,
        "digest": "sha256:90da509d3f0e5d4c6457ab1046a32c986a8e0785ab899086df1cffbcc2220954",
        "acquired": False,
    }
    need(type(asset) is dict and set(asset) == set(expected), "LZ4_ARCHIVE_METADATA")
    need(all(type(asset[k]) is type(v) and asset[k] == v for k, v in expected.items()), "LZ4_ARCHIVE_METADATA")
    return "OFFICIAL_API_OBSERVATION_EXTERNAL_TRUST"


def commit_check(authority: Authority, raw: bytes) -> None:
    pinned(raw, authority.commit_body, "LZ4_COMMIT_BODY")
    need(raw.isascii() and b"\0" not in raw and b"\r" not in raw, "LZ4_COMMIT_ASCII")
    need(native("commit", raw) == authority.commit, "LZ4_COMMIT_NATIVE")
    header, separator, message = raw.partition(b"\n\n")
    need(bool(separator) and bool(message), "LZ4_COMMIT_HEADER")
    expected = b"tree " + authority.root.encode("ascii")
    lines = header.split(b"\n")
    need(lines[0] == expected and [r for r in lines if r.startswith(b"tree ")] == [expected], "LZ4_COMMIT_TREE")


def path_check(value: object) -> str:
    need(type(value) is str and 0 < len(value) <= 256, "LZ4_PATH")
    parts = value.split("/")
    need(1 <= len(parts) <= 16, "LZ4_PATH")
    need(
        all(COMPONENT.fullmatch(p) is not None and p not in (".", "..") and not p.endswith(".") for p in parts),
        "LZ4_PATH",
    )
    return value


def parse_listing(authority: Authority, raw: bytes) -> tuple[Row, ...]:
    pinned(raw, authority.listing, "LZ4_LISTING_BODY")
    value = strict_json(raw)
    need(
        type(value) is dict and set(value) == {"schema", "repository", "tag", "commit", "root", "rows"},
        "LZ4_LISTING_SCHEMA",
    )
    expected = {
        "schema": SCHEMA,
        "repository": authority.repository,
        "tag": authority.tag,
        "commit": authority.commit,
        "root": authority.root,
    }
    need(all(type(value[k]) is str and value[k] == v for k, v in expected.items()), "LZ4_LISTING_BINDING")
    need(type(value["rows"]) is list and len(value["rows"]) == authority.rows, "LZ4_LISTING_ROWS")
    rows: list[Row] = []
    folded: set[str] = set()
    for entry in value["rows"]:
        need(type(entry) is dict and set(entry) == {"path", "mode", "type", "oid", "size"}, "LZ4_ROW_SCHEMA")
        path = path_check(entry["path"])
        need(not rows or rows[-1].path < path, "LZ4_ROW_ORDER")
        need(path.casefold() not in folded, "LZ4_PATH_ALIAS")
        folded.add(path.casefold())
        mode, kind = entry["mode"], entry["type"]
        need(type(mode) is str and type(kind) is str, "LZ4_ROW_MODE")
        identity = oid(entry["oid"], "LZ4_ROW_NATIVE")
        size = entry["size"]
        if kind == "tree":
            need(mode == "040000" and size is None, "LZ4_ROW_MODE")
        else:
            need(kind == "blob" and mode in ("100644", "100755"), "LZ4_ROW_MODE")
            integer(size, 0, MAX_BLOB_SIZE, "LZ4_ROW_SIZE")
        rows.append(Row(path, mode, kind, identity, size))
    return tuple(rows)


def reconstruct(authority: Authority, rows: tuple[Row, ...]) -> tuple[str, int, int]:
    dirs: dict[str, list[Row]] = {"": []}
    index = {r.path: r for r in rows}
    for row in rows:
        if row.kind == "tree":
            dirs[row.path] = []
    blobs = sum(row.kind == "blob" for row in rows)
    need(len(dirs) == authority.tree_nodes and blobs == authority.blobs, "LZ4_TREE_COUNTS")
    for row in rows:
        parent, _, _name = row.path.rpartition("/")
        need(parent in dirs, "LZ4_TREE_PARENT")
        dirs[parent].append(row)
    ledger: list[dict[str, object]] = []
    aggregate = 0
    for path in sorted(dirs):
        entries = dirs[path]
        entries.sort(key=lambda r: r.path.rpartition("/")[2] + ("/" if r.kind == "tree" else ""))
        raw = bytearray()
        for row in entries:
            name = row.path.rpartition("/")[2].encode("ascii")
            mode = b"40000" if row.kind == "tree" else row.mode.encode("ascii")
            extent = len(mode) + len(name) + 22
            need(aggregate + len(raw) + extent <= MAX_TREE_BYTES, "LZ4_TREE_BYTES")
            raw.extend(mode + b" " + name + b"\0" + bytes.fromhex(row.native))
        node = bytes(raw)
        aggregate += len(node)
        native_id = native("tree", node)
        strong_id = sha256(node).hexdigest()
        expected = authority.root if path == "" else index[path].native
        need(native_id == expected, "LZ4_TREE_NATIVE")
        if path == "":
            need(strong_id == authority.root_sha256, "LZ4_ROOT_STRONG")
        ledger.append(
            {
                "path": path,
                "entries": len(entries),
                "bytes": len(node),
                "native": native_id,
                "sha256": strong_id,
                "git_sha256": sha256(f"tree {len(node)}\0".encode("ascii") + node).hexdigest(),
            }
        )
    need(aggregate == authority.tree_raw_bytes, "LZ4_TREE_EXTENT")
    return sha256(canonical(ledger)).hexdigest(), len(dirs), blobs


def selected(authority: Authority, rows: tuple[Row, ...], bodies: tuple[Body, ...]) -> tuple[str, int]:
    need(type(bodies) is tuple and len(bodies) == len(ROLES), "LZ4_BODY_ROSTER")
    index = {r.path: r for r in rows}
    total = 0
    ledger: list[dict[str, object]] = []
    # Reject every structural extent before hashing a selected body.
    for expected, body in zip(authority.roles, bodies, strict=True):
        need(type(body) is Body and type(body.path) is str and body.path == expected.path, "LZ4_BODY_ROSTER")
        need(type(body.raw) is bytes and len(body.raw) == expected.body.bytes, "LZ4_ROLE_BODY")
        total += len(body.raw)
        need(total <= MAX_SELECTED_BYTES, "LZ4_SELECTED_CAP")
        row = index.get(expected.path)
        need(
            row is not None
            and row.kind == "blob"
            and row.mode == "100644"
            and row.native == expected.native
            and row.size == expected.body.bytes,
            "LZ4_ROLE_LEAF",
        )
    for expected, body in zip(authority.roles, bodies, strict=True):
        pinned(body.raw, expected.body, "LZ4_ROLE_BODY")
        need(native("blob", body.raw) == expected.native, "LZ4_ROLE_NATIVE")
        ledger.append(
            {"path": body.path, "bytes": len(body.raw), "native": expected.native, "sha256": expected.body.sha256}
        )
    return sha256(canonical(ledger)).hexdigest(), total


def resolve(authority: Authority, evidence: Evidence) -> Result:
    admission(authority)
    need(type(evidence) is Evidence, "LZ4_EVIDENCE_TYPE")
    origin = origin_check(authority, evidence.origin)
    commit_check(authority, evidence.commit)
    rows = parse_listing(authority, evidence.listing)
    tree_ledger, nodes, blobs = reconstruct(authority, rows)
    source_ledger, source_bytes = selected(authority, rows, evidence.bodies)
    state = (
        "SYNTHETIC_GIT_SOURCE_RELATION" if authority.mode is Mode.SYNTHETIC else "OFFICIAL_PINNED_GIT_SOURCE_RELATION"
    )
    return Result(
        state,
        authority.repository,
        authority.tag,
        authority.commit,
        authority.root,
        len(rows),
        nodes,
        blobs,
        authority.tree_raw_bytes,
        tree_ledger,
        len(ROLES),
        source_bytes,
        source_ledger,
        origin,
    )
