"""Original current-source policy manifest shadow, first narrow migration slice.

Pure only: no files, Git, process, scanner, authority, rights, or publication.
A native relation supplied by this caller is not proof of actual same-job
source custody. The outer must separately establish that authority.
"""

import hashlib
import json
from dataclasses import dataclass

import flitz_security_route as route

SCHEMA = "flitz-source-policy/2"
MANIFEST = "tools/ci/flitz_source_policy_v2.json"
LICENSE = "LICENSING.md"
MAX_MANIFEST = 1024 * 1024
MAX_LICENSE = 256 * 1024
MAX_CHAIN_BODY = 4 * 1024 * 1024
MAX_COMMIT = 1024 * 1024
MAX_COMMITS = 256
MAX_GENERATIONS = 64
MAX_FIXED = 512
MAX_SOURCE = 192 * 1024 * 1024
MAX_CHAIN_SOURCE = 192 * 1024 * 1024
MAX_NOTICE_PATHS = 64
ROLES = ("DOC_ONLY", "GATE_INPUT", "LOCKED", "MATERIAL", "OTHER_SELECTED")
SPECIAL = frozenset(ROLES[:-1])
# One exact existing FS helper may be externally pinned without changing its OTHER role.
OTHER_EXECUTION_ROLE = ("strmt7/FlitzFS", "tools/ci/build_windows_h10_local_bridge_stage_b2.ps1")
KIND = "ORIGINAL_ONLY_CONDITIONAL"
NEW_SUFFIXES = frozenset({".py", ".yml", ".yaml", ".json", ".md", ".txt"})
KEYS = (
    "schema",
    "repository",
    "objectFormat",
    "generation",
    "previous",
    "genesis",
    "retained",
    "enrollment",
    "notices",
    "lastTransition",
)


class Hold(ValueError):
    """Fixed scalar refusal, never raw input or path."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def shape(value, keys, reason):
    need(type(value) is dict and set(value) == set(keys), reason)
    return value


def digest(body):
    return hashlib.sha256(body).hexdigest()


def native(body, fmt, kind="blob"):
    need(type(body) is bytes and fmt in ("sha1", "sha256"), "NATIVE_TYPE")
    raw = kind.encode("ascii") + b" " + str(len(body)).encode("ascii") + b"\0" + body
    return hashlib.new(fmt, raw).hexdigest()


def canonical(value):
    return route.canonical(value) + b"\n"


def _pairs(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "JSON_DUPLICATE")
        out[key] = value
    return out


def _number_refused(_):
    raise Hold("JSON_NUMBER")


def decode(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_MANIFEST, "MANIFEST_CAP")
    try:
        value = json.loads(
            raw.decode("ascii"), object_pairs_hook=_pairs, parse_float=_number_refused, parse_constant=_number_refused
        )
        need(canonical(value) == raw, "MANIFEST_CANONICAL")
    except (UnicodeError, RecursionError, OverflowError, TypeError, ValueError) as err:
        if isinstance(err, Hold):
            raise
        raise Hold("MANIFEST_JSON") from None
    return shape(value, KEYS, "MANIFEST_SHAPE")


def pin(raw, fmt):
    return [len(raw), digest(raw), native(raw, fmt)]


def _pin_shape(value, width):
    need(
        type(value) is list
        and len(value) == 3
        and type(value[0]) is int
        and 0 <= value[0] <= MAX_SOURCE
        and route.strong(value[1])
        and route.oid(value[2], width),
        "PIN_SHAPE",
    )


def _safe_roles(rows, width):
    need(type(rows) is tuple and 0 < len(rows) <= route.MAX_ROWS, "CENSUS_CAP")
    need(all(type(row) is tuple and len(row) == 4 for row in rows), "CENSUS_SHAPE")
    try:
        listed = [list(row) for row in rows]
        for row in listed:
            need(type(row[0]) is str and len(row[0]) <= route.MAX_PATH, "CENSUS_SHAPE")
            route.row_value(row, width)
        result = route.census_rows(listed, width, digest(route.canonical(listed)))
    except (route.Hold, TypeError, ValueError, OverflowError, RecursionError):
        raise Hold("CENSUS_SHAPE") from None
    need(list(result) == sorted(result), "CENSUS_ORDER")
    need(all(mode in route.ORDINARY for mode, _, _ in result.values()), "CENSUS_NONREGULAR")
    return result


def _tree_id(rows, fmt):
    root = {}
    for path, (mode, oid, _) in rows.items():
        here = root
        parts = path.split("/")
        for p in parts[:-1]:
            here = here.setdefault(p, {})
            need(type(here) is dict, "TREE_ALIAS")
        need(parts[-1] not in here, "TREE_ALIAS")
        here[parts[-1]] = (mode, oid)

    def visit(node):
        encoded = []
        order = sorted(node, key=lambda p: p.encode("ascii") + (b"/" if type(node[p]) is dict else b""))
        for name in order:
            value = node[name]
            mode, oid = ("40000", visit(value)) if type(value) is dict else value
            encoded.append(mode.encode("ascii") + b" " + name.encode("ascii") + b"\0" + bytes.fromhex(oid))
        return native(b"".join(encoded), fmt, "tree")

    return visit(root)


def _commit_parent(raw, fmt, head, tree, base):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_COMMIT and native(raw, fmt, "commit") == head, "COMMIT_BODY")
    headers, sep, _ = raw.partition(b"\n\n")
    need(sep == b"\n\n" and b"\0" not in headers and b"\r" not in headers, "COMMIT_SHAPE")
    lines = headers.split(b"\n")
    expected = b"tree " + tree.encode("ascii")
    need(lines[0] == expected and sum(x.startswith(b"tree ") for x in lines) == 1, "COMMIT_TREE")
    parents = []
    for line in lines[1:]:
        if line.startswith(b"parent "):
            try:
                parent = line[7:].decode("ascii")
            except UnicodeError:
                raise Hold("COMMIT_PARENT") from None
            need(route.oid(parent, len(head)), "COMMIT_PARENT")
            parents.append(parent)
    consecutive = lines[1 : 1 + len(parents)]
    need(consecutive == [b"parent " + p.encode("ascii") for p in parents], "COMMIT_PARENT")
    if base:
        return None
    need(len(parents) == 1, "CHAIN_NONLINEAR")
    return parents[0]


@dataclass(frozen=True)
class Snapshot:
    head: str
    tree: str
    commit: bytes
    rows: tuple
    held_bodies: tuple


@dataclass(frozen=True)
class Anchor:
    repository: str
    object_format: str
    head: str
    tree: str
    v1_policy_sha256: str
    historical_sha256: str
    verifier_sha256: str
    license_pin: tuple
    special: tuple
    execution_pins: tuple


def _anchor(anchor):
    need(
        type(anchor) is Anchor and type(anchor.repository) is str and anchor.repository in route.PROFILES, "ANCHOR_REPO"
    )
    fmt, width = route.PROFILES[anchor.repository]
    need(
        anchor.object_format == fmt and route.oid(anchor.head, width) and route.oid(anchor.tree, width), "ANCHOR_NATIVE"
    )
    need(
        all(route.strong(x) for x in (anchor.v1_policy_sha256, anchor.historical_sha256, anchor.verifier_sha256)),
        "ANCHOR_POLICY",
    )
    need(type(anchor.license_pin) is tuple, "ANCHOR_LICENSE")
    _pin_shape(list(anchor.license_pin), width)
    need(0 < anchor.license_pin[0] <= MAX_LICENSE, "ANCHOR_LICENSE")
    need(type(anchor.special) is tuple and len(anchor.special) <= route.MAX_ROWS, "ANCHOR_SPECIAL")
    special = {}
    for row in anchor.special:
        need(type(row) is tuple and len(row) == 3, "ANCHOR_SPECIAL")
        p, mode, role = row
        need(
            route.safe_path(p)
            and p not in special
            and type(mode) is str
            and mode in route.ORDINARY
            and type(role) is str
            and role in SPECIAL
            and p != MANIFEST,
            "ANCHOR_SPECIAL",
        )
        special[p] = (mode, role)
    need(list(special) == sorted(special) and special.get(LICENSE) == ("100644", "GATE_INPUT"), "ANCHOR_ORDER")
    need(type(anchor.execution_pins) is tuple and len(anchor.execution_pins) <= MAX_FIXED, "ANCHOR_EXECUTION")
    fixed = {}
    for row in anchor.execution_pins:
        need(type(row) is tuple and len(row) == 4, "ANCHOR_EXECUTION")
        p, *value = row
        need(
            route.safe_path(p)
            and (p in special or (anchor.repository, p) == OTHER_EXECUTION_ROLE)
            and p not in fixed
            and p not in (LICENSE, MANIFEST),
            "ANCHOR_EXECUTION",
        )
        _pin_shape(value, width)
        fixed[p] = value
    need(list(fixed) == sorted(fixed), "ANCHOR_ORDER")
    return fmt, width, special, fixed


def _view(snap, fmt, width, chain_budget, *, base=False):
    need(type(chain_budget) is int and 0 <= chain_budget <= MAX_CHAIN_SOURCE, "CHAIN_SOURCE_CAP")
    need(type(snap) is Snapshot and route.oid(snap.head, width) and route.oid(snap.tree, width), "SNAPSHOT_NATIVE")
    rows = _safe_roles(snap.rows, width)
    need(_tree_id(rows, fmt) == snap.tree, "TREE_NATIVE")
    parent = _commit_parent(snap.commit, fmt, snap.head, snap.tree, base)
    need(
        type(snap.held_bodies) is tuple and len(snap.held_bodies) <= MAX_FIXED + MAX_GENERATIONS * MAX_NOTICE_PATHS + 2,
        "BODY_ROSTER",
    )
    bodies = {}
    total = 0
    for row in snap.held_bodies:
        need(type(row) is tuple and len(row) == 2, "BODY_ROSTER")
        p, b = row
        need(type(p) is str and p in rows and p not in bodies and type(b) is bytes, "BODY_ROSTER")
        cap = MAX_MANIFEST if p == MANIFEST else MAX_LICENSE if p == LICENSE else MAX_SOURCE
        need(len(b) <= cap and len(b) <= MAX_SOURCE - total, "BODY_CAP")
        need(len(b) <= chain_budget - total, "CHAIN_SOURCE_CAP")
        mode, oid, size = rows[p]
        need(mode in route.ORDINARY and size == len(b) and oid == native(b, fmt), "BODY_NATIVE")
        total += len(b)
        bodies[p] = b
    need(list(bodies) == sorted(bodies), "BODY_ORDER")
    return rows, bodies, parent, total


def _origin(anchor):
    return {
        "commit": anchor.head,
        "tree": anchor.tree,
        "v1PolicySHA256": anchor.v1_policy_sha256,
        "historicalSHA256": anchor.historical_sha256,
        "verifierSHA256": anchor.verifier_sha256,
        "licensePin": list(anchor.license_pin),
    }


def _retained(anchor):
    return {"special": [list(x) for x in anchor.special], "executionPins": [list(x) for x in anchor.execution_pins]}


def _enrollment():
    return {
        "authority": "SHADOW_ONLY",
        "default": "OTHER_SELECTED",
        "unknown": "HOLD_OR_FULL",
        "materialChange": False,
        "executionChange": False,
        "historicalRearm": False,
    }


def _transition(kind, paths, index):
    return {"kind": kind, "added": paths, "changed": [], "removed": [], "noticeIndex": index}


def _new_other(path, special):
    return (
        route.safe_path(path)
        and all(ch.isascii() and (ch.isalnum() or ch in "._/-") for ch in path)
        and path not in special
        and path not in (MANIFEST, LICENSE)
        and path.rsplit("/", 1)[-1].casefold() not in route.POLICY_NAMES
        and route.suffix(path) in NEW_SUFFIXES
    )


def render_notice(paths):
    need(
        type(paths) is list
        and 0 < len(paths) <= MAX_NOTICE_PATHS
        and all(route.safe_path(x) for x in paths)
        and paths == sorted(set(paths)),
        "NOTICE_PATHS",
    )
    # This is a fixed source-scope declaration, not a title or legal grant validator.
    text = "\n## Original-only source enrollment (conditional)\n\n"
    text += "The following newly enrolled original source paths are subject to the existing original-only terms, "
    text += "only to the extent the applicable copyright holder owns and may grant those rights:\n"
    text += "".join("- " + p + "\n" for p in paths)
    text += (
        "\nNo prior grant, third-party material, service, supplier binary, title, combined work, "
        "release, Store, commercial distribution, or execution authority is changed by this enrollment.\n"
    )
    return text.encode("ascii")


def _notices(doc, fmt, width, special, bodies, rows, license_base):
    notices = doc["notices"]
    need(type(notices) is list and len(notices) <= MAX_GENERATIONS - 1, "NOTICE_CAP")
    expected_body = license_base
    seen = set()
    for entry in notices:
        shape(entry, ("kind", "paths", "noticePin", "sourcePins"), "NOTICE_SHAPE")
        need(entry["kind"] == KIND, "NOTICE_KIND")
        paths = entry["paths"]
        raw = render_notice(paths)
        need(all(_new_other(p, special) and p not in seen and p in bodies for p in paths), "NOTICE_PATHS")
        seen.update(paths)
        _pin_shape(entry["noticePin"], width)
        need(entry["noticePin"] == pin(raw, fmt), "NOTICE_PIN")
        source_pins = entry["sourcePins"]
        need(type(source_pins) is list and len(source_pins) == len(paths), "NOTICE_SOURCE")
        for p, q in zip(paths, source_pins, strict=True):
            need(type(q) is list and len(q) == 4 and q[0] == p and rows[p][0] == "100644", "NOTICE_SOURCE")
            _pin_shape(q[1:], width)
            need(q[1:] == pin(bodies[p], fmt), "NOTICE_SOURCE")
        need(len(raw) <= MAX_LICENSE - len(expected_body), "LICENSE_CAP")
        expected_body += raw
    need(bodies.get(LICENSE) == expected_body, "LICENSE_APPEND_ONLY")
    return seen


def _source_guard(rows, bodies, special, fixed):
    for p, (mode, _) in special.items():
        need(p in rows and rows[p][0] == mode, "SPECIAL_MODE_OR_ABSENT")
    for p, expected in fixed.items():
        need(
            p in rows
            and (p in special or rows[p][0] == "100644")
            and p in bodies
            and expected[0] == len(bodies[p])
            and expected[1] == digest(bodies[p])
            and expected[2] == rows[p][1],
            "FIXED_EXECUTION_PIN",
        )


def check_shadow(anchor, base, chain):
    """Validate a bounded pure native witness; never authorize real execution."""
    fmt, width, special, fixed = _anchor(anchor)
    need(type(chain) is tuple and 0 < len(chain) <= MAX_COMMITS, "CHAIN_CAP")
    old, bodies, _, used_source = _view(base, fmt, width, MAX_CHAIN_SOURCE, base=True)
    need(base.head == anchor.head and base.tree == anchor.tree and MANIFEST not in old, "GENESIS_BASE")
    need(set(bodies) == set(fixed) | {LICENSE} and old[LICENSE][0] == "100644", "BASE_ROSTER")
    license_base = bodies[LICENSE]
    need(
        pin(license_base, fmt) == list(anchor.license_pin)
        and license_base.endswith(b"\n")
        and b"\r" not in license_base
        and b"\0" not in license_base,
        "ANCHOR_LICENSE",
    )
    _source_guard(old, bodies, special, fixed)
    latest_doc = None
    latest_raw = None
    checkpoint = None
    prior_head = base.head
    aggregate = len(license_base)
    generation = 0
    diff_count = 0
    seen_heads = {base.head}
    for snap in chain:
        rows, bodies, parent, used = _view(snap, fmt, width, MAX_CHAIN_SOURCE - used_source)
        used_source += used
        need(parent == prior_head and snap.head not in seen_heads, "CHAIN_PARENT")
        seen_heads.add(snap.head)
        need(
            MANIFEST in bodies and LICENSE in bodies and rows[MANIFEST][0] == rows[LICENSE][0] == "100644",
            "CONTROL_ROSTER",
        )
        raw = bodies[MANIFEST]
        need(len(raw) + len(bodies[LICENSE]) <= MAX_CHAIN_BODY - aggregate, "CHAIN_BODY_CAP")
        aggregate += len(raw) + len(bodies[LICENSE])
        doc = decode(raw)
        need(
            doc["schema"] == SCHEMA
            and doc["repository"] == anchor.repository
            and doc["objectFormat"] == fmt
            and type(doc["generation"]) is int
            and 1 <= doc["generation"] <= MAX_GENERATIONS,
            "MANIFEST_IDENTITY",
        )
        need(
            doc["genesis"] == _origin(anchor)
            and doc["retained"] == _retained(anchor)
            and doc["enrollment"] == _enrollment(),
            "IMMUTABLE_POLICY",
        )
        # Dict equality alone equates True with 1; canonical bytes make exact types distinct.
        need(
            route.canonical(doc["genesis"]) == route.canonical(_origin(anchor))
            and route.canonical(doc["retained"]) == route.canonical(_retained(anchor))
            and route.canonical(doc["enrollment"]) == route.canonical(_enrollment()),
            "IMMUTABLE_TYPES",
        )
        _source_guard(rows, bodies, special, fixed)
        noticed = _notices(doc, fmt, width, special, bodies, rows, license_base)
        need(not noticed & set(fixed), "NOTICE_FIXED_EXECUTION")
        need(set(bodies) == set(fixed) | noticed | {MANIFEST, LICENSE}, "CURRENT_BODY_ROSTER")
        delta = {p for p in old.keys() | rows.keys() if old.get(p) != rows.get(p)}
        diff_count = len(delta)
        if latest_doc is None:
            need(
                doc["generation"] == 1
                and doc["previous"] is None
                and doc["notices"] == []
                and delta == {MANIFEST}
                and doc["lastTransition"] == _transition("GENESIS_SHADOW", [MANIFEST], None),
                "GENESIS_TRANSITION",
            )
            generation = 1
        elif raw == latest_raw:
            need(
                doc["generation"] == generation and rows[LICENSE] == old[LICENSE] and rows[MANIFEST] == old[MANIFEST],
                "UNCHANGED_MANIFEST",
            )
            # An unrelated current change never creates authority or a skip.
        else:
            need(generation < MAX_GENERATIONS and doc["generation"] == generation + 1, "GENERATION_SEQUENCE")
            old_checkpoint, old_pin = checkpoint
            expected_previous = {
                "generation": generation,
                "blob": old_pin[2],
                "sha256": old_pin[1],
                "commit": old_checkpoint.head,
                "tree": old_checkpoint.tree,
            }
            need(route.canonical(doc["previous"]) == route.canonical(expected_previous), "PREVIOUS_MANIFEST")
            old_notices = latest_doc["notices"]
            need(
                len(doc["notices"]) == len(old_notices) + 1
                and route.canonical(doc["notices"][:-1]) == route.canonical(old_notices),
                "NOTICE_HISTORY",
            )
            paths = doc["notices"][-1]["paths"]
            need(delta == set(paths) | {MANIFEST, LICENSE} and all(p not in old for p in paths), "NARROW_DIFF")
            need(
                route.canonical(doc["lastTransition"])
                == route.canonical(_transition("APPEND_ORIGINAL_OTHER", paths, len(old_notices))),
                "TRANSITION_SHAPE",
            )
            generation += 1
        if raw != latest_raw:
            checkpoint = (snap, pin(raw, fmt))
            latest_raw = raw
            latest_doc = doc
        old = rows
        prior_head = snap.head
    counts = dict.fromkeys(ROLES, 0)
    for p in old:
        counts[special[p][1] if p in special else "OTHER_SELECTED"] += 1
    return {
        "schema": "flitz-source-policy-shadow/1",
        "state": "BROAD_PENDING",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "coverage": "UNASSESSED",
        "generation": generation,
        "commits": len(chain),
        "lastDiff": diff_count,
        "counts": counts,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
        "rights": "UNASSESSED",
    }
