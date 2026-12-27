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


# The first same-job adapter interprets only this exact FS profile.
FS_REPO = "strmt7/FlitzFS"
FS_V1 = "tools/ci/clang_public_push_route_policy.json"
FS_HELPER = OTHER_EXECUTION_ROLE[1]
FS_VERIFIER = "tools/ci/flitz_source_policy_v2.py"
FS_FIXED_BODIES = tuple(sorted((LICENSE, FS_V1, FS_HELPER, FS_VERIFIER)))
FS_PROBE = "tools/dev/flitz_m2_shadow_probe.txt"
FS_PROBE_BODY = b"FLITZ M2 PROJECTION ONLY\n"
FS_CENSUS_CAP = 16 * 1024 * 1024
FS_FIXED_CAP = 4 * 1024 * 1024
FS_BLOB_CAP = 256 * 1024 * 1024
FS_UNIQUE_CAP = 512 * 1024 * 1024
FS_CLASSES = frozenset(
    {
        "workflow",
        "vendored",
        "dependency_input",
        "build_configuration",
        "native_source",
        "python_source",
        "script_source",
        "test_research",
        "tooling",
        "rights_notice",
        "other_tracked",
    }
)
FS_RELATION_KEYS = (
    "schema",
    "state",
    "repository",
    "objectFormat",
    "head",
    "tree",
    "run",
    "attempt",
    "receiptSHA256",
    "censusSHA256",
    "privateLeaves",
    "privateBytes",
    "sourceLeaves",
    "sourceBytes",
    "declaredDistinctObjects",
    "physicalAuthority",
    "sourceAuthority",
    "actualCoverage",
    "scannerExecution",
    "invocationAuthorized",
    "uploadAuthorized",
    "newSkipAuthorized",
)
FS_CENSUS_KEYS = (
    "schema",
    "repository",
    "format",
    "head",
    "ref",
    "tree",
    "treeObjects",
    "trackedLeaves",
    "uniqueBlobs",
    "uniqueBytes",
    "roleBytes",
    "classCounts",
    "rows",
    "analyzerCoverage",
    "rawTransport",
    "censusSHA256",
)


@dataclass(frozen=True)
class FsShadowApproval:
    """Externally established current/immutable source approvals, not authority by type."""

    repository: str
    object_format: str
    head: str
    tree: str
    run: str
    attempt: int
    relation_sha256: str
    census_sha256: str
    census_body_sha256: str
    observer_sha256: str
    historical_sha256: str
    historical_proof_sha256: str
    source_pins: tuple
    expected_counts: tuple


def _fs_int(value, cap):
    return type(value) is int and 0 <= value <= cap


def _fs_path(path):
    return (
        type(path) is str
        and 0 < len(path) <= route.MAX_PATH
        and route.safe_path(path)
        and all(ch.isascii() and (ch.isalnum() or ch in "._/-") for ch in path)
    )


def _fs_json(raw, cap, code):
    need(type(raw) is bytes and 0 < len(raw) <= cap, code)
    try:
        return json.loads(
            raw.decode("ascii"),
            object_pairs_hook=_pairs,
            parse_float=_number_refused,
            parse_constant=_number_refused,
        )
    except (UnicodeError, RecursionError, OverflowError, TypeError, ValueError) as err:
        if isinstance(err, Hold):
            raise
        raise Hold(code) from None


def _fs_approval(a):
    need(type(a) is FsShadowApproval, "FS_APPROVAL")
    need(
        type(a.repository) is str
        and a.repository == FS_REPO
        and type(a.object_format) is str
        and a.object_format == "sha1"
        and route.oid(a.head, 40)
        and route.oid(a.tree, 40)
        and type(a.run) is str
        and 0 < len(a.run) <= 32
        and a.run.isascii()
        and a.run.isdigit()
        and not a.run.startswith("0")
        and type(a.attempt) is int
        and a.attempt == 1,
        "FS_CONTEXT",
    )
    need(
        all(
            route.strong(x)
            for x in (
                a.relation_sha256,
                a.census_sha256,
                a.census_body_sha256,
                a.observer_sha256,
                a.historical_sha256,
                a.historical_proof_sha256,
            )
        ),
        "FS_APPROVAL_PIN",
    )
    need(
        type(a.source_pins) is tuple
        and len(a.source_pins) == len(FS_FIXED_BODIES)
        and all(type(row) is tuple and len(row) == 4 for row in a.source_pins),
        "FS_FIXED_ROSTER",
    )
    need(
        all(type(row[0]) is str for row in a.source_pins) and tuple(row[0] for row in a.source_pins) == FS_FIXED_BODIES,
        "FS_FIXED_ROSTER",
    )
    for p, *value in a.source_pins:
        _pin_shape(value, 40)
        need(0 < value[0] <= (MAX_LICENSE if p == LICENSE else MAX_MANIFEST), "FS_FIXED_CAP")
    need(
        type(a.expected_counts) is tuple
        and len(a.expected_counts) == len(ROLES)
        and all(_fs_int(n, route.MAX_ROWS) for n in a.expected_counts)
        and 0 < sum(a.expected_counts) <= route.MAX_ROWS,
        "FS_EXPECTED_COUNTS",
    )


def _fs_relation(a, raw):
    doc = shape(_fs_json(raw, 16384, "FS_RELATION_JSON"), FS_RELATION_KEYS, "FS_RELATION_SHAPE")
    expected = {
        "schema": "flitz-native-current-held-snapshot/1",
        "state": "HELD_SNAPSHOT_RELATION",
        "repository": a.repository,
        "objectFormat": a.object_format,
        "head": a.head,
        "tree": a.tree,
        "run": a.run,
        "attempt": a.attempt,
        "receiptSHA256": a.observer_sha256,
        "censusSHA256": a.census_sha256,
        "privateLeaves": 37,
        "sourceLeaves": 10,
        "declaredDistinctObjects": 54,
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }
    need(
        _fs_int(doc["privateBytes"], MAX_SOURCE)
        and doc["privateBytes"] > 0
        and _fs_int(doc["sourceBytes"], 8 * 1024 * 1024)
        and doc["sourceBytes"] > 0,
        "FS_RELATION_CAP",
    )
    expected.update(privateBytes=doc["privateBytes"], sourceBytes=doc["sourceBytes"])
    # Compare against a closed bounded expected value before serializing input.
    need(canonical(expected) == raw and digest(raw) == a.relation_sha256, "FS_RELATION_BINDING")


def _fs_historical(a, raw):
    doc = shape(
        _fs_json(raw, 16384, "FS_HISTORY_JSON"),
        ("schema", "repository", "objectFormat", "head", "tree", "v1PolicySHA256", "recordSHA256"),
        "FS_HISTORY_SHAPE",
    )
    need(
        doc["schema"] == "flitz-fs-v1-historical-source-anchor/1"
        and doc["repository"] == a.repository
        and doc["objectFormat"] == a.object_format
        and route.oid(doc["head"], 40)
        and route.oid(doc["tree"], 40)
        and route.strong(doc["v1PolicySHA256"])
        and doc["recordSHA256"] == a.historical_proof_sha256,
        "FS_HISTORY_BINDING",
    )
    need(canonical(doc) == raw and digest(raw) == a.historical_sha256, "FS_HISTORY_BINDING")


def _fs_census(a, raw, commit):
    doc = shape(_fs_json(raw, FS_CENSUS_CAP, "FS_CENSUS_JSON"), FS_CENSUS_KEYS, "FS_CENSUS_SHAPE")
    expected = {
        "schema": "flitz-native-source-census/1",
        "repository": a.repository,
        "format": a.object_format,
        "head": a.head,
        "ref": "refs/heads/main",
        "tree": a.tree,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    need(all(doc[k] == v for k, v in expected.items()), "FS_CENSUS_CONTEXT")
    need(
        type(doc["rows"]) is list and 0 < len(doc["rows"]) <= route.MAX_ROWS,
        "FS_CENSUS_ROWS",
    )
    rows = []
    strong = {}
    unique = {}
    dirs = {""}
    counts = {}
    role_bytes = 0
    unique_bytes = 0
    for row in doc["rows"]:
        shape(row, ("path", "mode", "native", "classes", "bytes", "sha256"), "FS_CENSUS_ROW")
        p, mode, oid, size = (row[k] for k in ("path", "mode", "native", "bytes"))
        need(
            _fs_path(p)
            and p not in strong
            and type(mode) is str
            and mode in route.ORDINARY
            and route.oid(oid, 40)
            and _fs_int(size, FS_BLOB_CAP)
            and route.strong(row["sha256"]),
            "FS_CENSUS_ROW",
        )
        tags = row["classes"]
        need(
            type(tags) is list
            and 0 < len(tags) <= len(FS_CLASSES)
            and all(type(tag) is str and tag in FS_CLASSES for tag in tags)
            and tags == sorted(set(tags)),
            "FS_CENSUS_CLASS",
        )
        for tag in tags:
            counts[tag] = counts.get(tag, 0) + 1
        props = (size, row["sha256"])
        if oid in unique:
            need(unique[oid] == props, "FS_CENSUS_OBJECT")
        else:
            need(size <= FS_UNIQUE_CAP - unique_bytes, "FS_CENSUS_CAP")
            unique[oid] = props
            unique_bytes += size
        need(size <= 4 * FS_UNIQUE_CAP - role_bytes, "FS_CENSUS_CAP")
        role_bytes += size
        rows.append((p, mode, oid, size))
        strong[p] = row["sha256"]
        parts = p.split("/")
        dirs.update("/".join(parts[:i]) for i in range(1, len(parts)))
    need(list(strong) == sorted(strong), "FS_CENSUS_ORDER")
    native_rows = _safe_roles(tuple(rows), 40)
    need(_tree_id(native_rows, "sha1") == a.tree, "FS_CENSUS_TREE")
    _commit_parent(commit, "sha1", a.head, a.tree, True)
    summary = {
        "treeObjects": len(dirs),
        "trackedLeaves": len(rows),
        "uniqueBlobs": len(unique),
        "uniqueBytes": unique_bytes,
        "roleBytes": role_bytes,
    }
    need(all(type(doc[k]) is int and doc[k] == v for k, v in summary.items()), "FS_CENSUS_SUMMARY")
    need(
        type(doc["classCounts"]) is dict
        and doc["classCounts"].keys() == counts.keys()
        and all(type(doc["classCounts"][k]) is int and doc["classCounts"][k] == v for k, v in counts.items()),
        "FS_CENSUS_SUMMARY",
    )
    body_hash = digest(canonical({k: v for k, v in doc.items() if k != "censusSHA256"}))
    need(
        doc["censusSHA256"] == body_hash == a.census_sha256
        and canonical(doc) == raw
        and digest(raw) == a.census_body_sha256,
        "FS_CENSUS_BINDING",
    )
    need(MANIFEST not in native_rows, "FS_ACTUAL_MANIFEST_PRESENT")
    need(FS_PROBE not in native_rows, "FS_PROBE_PRESENT")
    return native_rows, strong, tuple(rows), len(dirs)


def _fs_fixed(a, fixed_bodies, rows, strong):
    need(
        type(fixed_bodies) is tuple
        and len(fixed_bodies) == len(FS_FIXED_BODIES)
        and all(type(row) is tuple and len(row) == 2 for row in fixed_bodies),
        "FS_FIXED_ROSTER",
    )
    need(
        all(type(row[0]) is str for row in fixed_bodies) and tuple(row[0] for row in fixed_bodies) == FS_FIXED_BODIES,
        "FS_FIXED_ROSTER",
    )
    bodies = {}
    seen = set()
    total = 0
    for (p, b), want in zip(fixed_bodies, a.source_pins, strict=True):
        need(
            type(b) is bytes
            and 0 < len(b) <= (MAX_LICENSE if p == LICENSE else MAX_MANIFEST)
            and len(b) <= FS_FIXED_CAP - total,
            "FS_FIXED_CAP",
        )
        total += len(b)
        observed = pin(b, "sha1")
        need(
            tuple(observed) == want[1:]
            and rows.get(p) == ("100644", observed[2], observed[0])
            and strong.get(p) == observed[1]
            and observed[2] not in seen,
            "FS_FIXED_BINDING",
        )
        seen.add(observed[2])
        bodies[p] = b
    # Fixed identities must be unambiguous in the full native path roster.
    need(sum(row[1] in seen for row in rows.values()) == len(bodies), "FS_FIXED_ALIAS")
    return bodies


def _fs_policy(a, raw, rows):
    doc = shape(_fs_json(raw, MAX_MANIFEST, "FS_V1_JSON"), ("schema", "rows", "transition"), "FS_V1_SHAPE")
    need(
        doc["schema"] == "flitz-fs-clang-public-push-route-policy/1"
        and type(doc["rows"]) is list
        and len(doc["rows"]) == len(rows),
        "FS_V1_SHAPE",
    )
    special = []
    roles = {}
    counts = dict.fromkeys(ROLES, 0)
    for (path, native_row), policy_row in zip(rows.items(), doc["rows"], strict=True):
        need(type(policy_row) is list and len(policy_row) == 3, "FS_V1_ROW")
        p, mode, role = policy_row
        need(
            p == path
            and mode == native_row[0]
            and type(role) is str
            and role in ("DOC_ONLY", "GATE_INPUT", "LOCKED_EXCLUDED", "MATERIAL", "OTHER_SELECTED"),
            "FS_V1_ROW",
        )
        role = "LOCKED" if role == "LOCKED_EXCLUDED" else role
        counts[role] += 1
        roles[p] = role
        if role in SPECIAL:
            special.append((p, mode, role))
    need(
        tuple(counts[r] for r in ROLES) == a.expected_counts
        and roles.get(LICENSE) == roles.get(FS_V1) == "GATE_INPUT"
        and roles.get(FS_HELPER) == roles.get(FS_VERIFIER) == "OTHER_SELECTED",
        "FS_V1_COUNTS",
    )
    trans = shape(
        doc["transition"],
        ("before_shape_sha256", "current_shape_sha256", "added", "removed", "mode_changes"),
        "FS_V1_TRANSITION",
    )
    added = trans["added"]
    need(
        route.strong(trans["before_shape_sha256"])
        and type(added) is list
        and len(added) <= len(rows)
        and all(_fs_path(p) and p in rows for p in added)
        and added == sorted(set(added))
        and type(trans["removed"]) is list
        and not trans["removed"]
        and type(trans["mode_changes"]) is list
        and not trans["mode_changes"],
        "FS_V1_TRANSITION",
    )
    current_shape = digest(canonical([[p, mode, "blob"] for p, (mode, _, _) in rows.items()]))
    need(trans["current_shape_sha256"] == current_shape, "FS_V1_TRANSITION")
    pretty = json.dumps(doc, indent=2, ensure_ascii=True, allow_nan=False).encode("ascii")
    need(pretty == raw, "FS_V1_CANONICAL")
    return tuple(special), counts, current_shape


def _fs_projection(rows, bodies, parent):
    # This identity never denotes an actual commit or worktree mutation.
    mode_rows = _safe_roles(tuple((p, *r) for p, r in sorted(rows.items())), 40)
    tree = _tree_id(mode_rows, "sha1")
    commit = (
        f"tree {tree}\nparent {parent}\n"
        "author Flitz Shadow <shadow@example.invalid> 0 +0000\n"
        "committer Flitz Shadow <shadow@example.invalid> 0 +0000\n\n"
        "Pure synthetic projection only\n"
    ).encode("ascii")
    return Snapshot(
        native(commit, "sha1", "commit"),
        tree,
        commit,
        tuple((p, *r) for p, r in mode_rows.items()),
        tuple(sorted(bodies.items())),
    )


def _fs_with_body(rows, bodies, path, raw):
    bodies[path] = raw
    rows[path] = ("100644", native(raw, "sha1"), len(raw))


def project_fs_v1_shadow(approved, relation_raw, census_raw, commit_raw, historical_raw, fixed_bodies):
    """Pure current FS roster relation and explicitly synthetic future V2 shape.

    Actual native observation and historical approval are outer preconditions.
    No source acquisition, new Git, scanner, rights, execution or real migration.
    """
    _fs_approval(approved)
    _fs_relation(approved, relation_raw)
    _fs_historical(approved, historical_raw)
    rows, strong, ordered, tree_count = _fs_census(approved, census_raw, commit_raw)
    fixed = _fs_fixed(approved, fixed_bodies, rows, strong)
    special, counts, current_shape = _fs_policy(approved, fixed[FS_V1], rows)
    anchor = Anchor(
        FS_REPO,
        "sha1",
        approved.head,
        approved.tree,
        digest(fixed[FS_V1]),
        approved.historical_sha256,
        digest(fixed[FS_VERIFIER]),
        tuple(pin(fixed[LICENSE], "sha1")),
        special,
        ((FS_HELPER, *pin(fixed[FS_HELPER], "sha1")),),
    )
    held = {p: fixed[p] for p in (LICENSE, FS_HELPER)}
    base = Snapshot(approved.head, approved.tree, commit_raw, ordered, tuple(sorted(held.items())))
    doc = {
        "schema": SCHEMA,
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "generation": 1,
        "previous": None,
        "genesis": _origin(anchor),
        "retained": _retained(anchor),
        "enrollment": _enrollment(),
        "notices": [],
        "lastTransition": _transition("GENESIS_SHADOW", [MANIFEST], None),
    }
    projected_rows = dict(rows)
    projected_bodies = dict(held)
    manifest1 = canonical(doc)
    _fs_with_body(projected_rows, projected_bodies, MANIFEST, manifest1)
    first = _fs_projection(projected_rows, projected_bodies, base.head)
    notice = render_notice([FS_PROBE])
    _fs_with_body(projected_rows, projected_bodies, LICENSE, held[LICENSE] + notice)
    _fs_with_body(projected_rows, projected_bodies, FS_PROBE, FS_PROBE_BODY)
    doc.update(
        generation=2,
        previous={
            "generation": 1,
            "blob": native(manifest1, "sha1"),
            "sha256": digest(manifest1),
            "commit": first.head,
            "tree": first.tree,
        },
        notices=[
            {
                "kind": KIND,
                "paths": [FS_PROBE],
                "noticePin": pin(notice, "sha1"),
                "sourcePins": [[FS_PROBE, *pin(FS_PROBE_BODY, "sha1")]],
            }
        ],
        lastTransition=_transition("APPEND_ORIGINAL_OTHER", [FS_PROBE], 0),
    )
    _fs_with_body(projected_rows, projected_bodies, MANIFEST, canonical(doc))
    second = _fs_projection(projected_rows, projected_bodies, first.head)
    result = check_shadow(anchor, base, (first, second))
    need(
        result["state"] == "BROAD_PENDING"
        and result["generation"] == 2
        and result["lastDiff"] == 3
        and result["commits"] == 2
        and result["counts"] == (counts | {"OTHER_SELECTED": counts["OTHER_SELECTED"] + 2})
        and result["invocationAuthorized"] is False
        and result["uploadAuthorized"] is False
        and result["newSkipAuthorized"] is False
        and result["historicalRearm"] is False,
        "FS_SYNTHETIC_PROJECTION",
    )
    missing = _fs_projection(rows, held, base.head)
    try:
        check_shadow(anchor, base, (missing,))
    except Hold as err:
        need(str(err) == "CONTROL_ROSTER", "FS_SYNTHETIC_REFUSAL")
    else:
        raise Hold("FS_SYNTHETIC_REFUSAL")
    return {
        "schema": "flitz-fs-native-v1-shadow-projection/1",
        "state": "CURRENT_V1_RELATION_SYNTHETIC_V2_ONLY",
        "repository": FS_REPO,
        "objectFormat": "sha1",
        "head": approved.head,
        "tree": approved.tree,
        "run": approved.run,
        "attempt": approved.attempt,
        "censusSHA256": approved.census_sha256,
        "heldRelationSHA256": approved.relation_sha256,
        "historicalSHA256": approved.historical_sha256,
        "v1PolicySHA256": digest(fixed[FS_V1]),
        "v1ShapeSHA256": current_shape,
        "verifierSHA256": digest(fixed[FS_VERIFIER]),
        "treeObjects": tree_count,
        "trackedLeaves": len(rows),
        "v1Counts": counts,
        "actualManifest": "V2_MANIFEST_ABSENT",
        "actualV2Authority": "HOLD",
        "syntheticGenesisTree": first.tree,
        "syntheticAppendTree": second.tree,
        "syntheticGeneration": result["generation"],
        "syntheticLastDiff": result["lastDiff"],
        "syntheticMissingManifest": "CONTROL_ROSTER",
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "coverage": "UNASSESSED",
        "rights": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
        "historicalRearm": False,
    }
