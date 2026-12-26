"""Original pure relation for same-job held native source evidence.

The caller supplies snapshots of fixed held objects. This pure module never
opens a path, authenticates an inode, observes a process, runs a scanner, or
grants any invocation, upload, skip, rights, or security coverage authority.
"""

from __future__ import annotations

import hashlib
import stat

import flitz_security_current_receipt as current
import flitz_security_route as route

SCHEMA = "flitz-native-current-held-snapshot/1"
MIB = 1024**2
PRIVATE_LIMIT = 192 * MIB
SOURCE_LIMIT = 2 * MIB
SOURCE_TOTAL_LIMIT = 8 * MIB
WORKFLOW = current.SOURCE_ROLES[0]
SOURCE_ROLES = current.SOURCE_ROLES + (
    "tools/ci/flitz_security_route.py",
    "tools/ci/flitz_security_event_route.py",
    "tools/ci/flitz_security_current_receipt.py",
    "tools/ci/flitz_security_current_held.py",
    "tools/ci/flitz_security_current_held_bootstrap.py",
)
# The workflow contains the future root-reviewed source pin plan, so its native
# current-tree/body/old-observer relation is checked without a recursive hash.
APPROVED_SOURCE_ROLES = tuple(path for path in SOURCE_ROLES if path != WORKFLOW)
PRIVATE_CAPS = {
    "objects.stdin": current.MAX_REQUEST,
    "native-private-census.json": current.MAX_META,
    "coverage-private-status.json": current.MAX_META,
    "observer-private-receipt.json": current.MAX_META,
} | {
    key: cap
    for label, stdout_cap in zip(current.LABELS, current.CAPS, strict=True)
    for key, cap in (
        ("receipt-" + label + ".json", current.MAX_CHILD),
        (label + ".stdout", stdout_cap),
        (label + ".stderr", 65536),
    )
}
DIRECTORIES = ("receipt", "home", "tmp")
DIRECTORY_NAMES = {
    "receipt": sorted([*PRIVATE_CAPS, "home", "tmp"]),
    "home": [],
    "tmp": [],
}


class Hold(ValueError):
    """Fixed refusal label, never input data."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def keys(value, expected, reason):
    need(type(value) is dict and set(value) == set(expected), reason)
    return value


def integer(value, cap=(1 << 64) - 1):
    return type(value) is int and 0 <= value <= cap


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def pin(raw):
    return [len(raw), digest(raw)]


def native(fmt, raw):
    return hashlib.new(fmt, ("blob " + str(len(raw)) + "\0").encode("ascii") + raw, usedforsecurity=False).hexdigest()


def admitted_pin(value, cap):
    need(
        type(value) is list and len(value) == 2 and integer(value[0], cap) and route.strong(value[1]),
        "APPROVED_PIN_SHAPE",
    )
    return value


def add_identity(mark, identities):
    identity = tuple(mark[:2])
    need(identity not in identities, "HELD_ALIAS")
    identities.add(identity)


def mark_shape(mark):
    need(
        type(mark) is list and len(mark) == 9 and all(integer(x) for x in mark) and mark[1] > 0,
        "HELD_STAMP_SHAPE",
    )
    return mark


def file_mark(mark, length, owner, modes, identities):
    mark_shape(mark)
    need(
        mark[2] in tuple(stat.S_IFREG | mode for mode in modes)
        and mark[3:5] == list(owner)
        and mark[5] == 1
        and mark[6] == length,
        "HELD_FILE_PROFILE",
    )
    add_identity(mark, identities)


def file_body(entry, cap, owner, modes, identities):
    keys(entry, ("raw", "mark"), "HELD_FILE_SHAPE")
    raw = entry["raw"]
    need(type(raw) is bytes and len(raw) <= cap, "HELD_FILE_EXTENT")
    file_mark(entry["mark"], len(raw), owner, modes, identities)
    return raw


def directory_profile(mark, owner, identities):
    mark_shape(mark)
    need(
        mark[2] == stat.S_IFDIR | 0o700 and mark[3:5] == list(owner) and mark[5] > 0 and mark[6] <= MIB,
        "HELD_DIRECTORY_PROFILE",
    )
    add_identity(mark, identities)


def refusal(reason):
    return {
        "schema": SCHEMA,
        "state": "HOLD_INPUT",
        "reason": reason,
        "physicalAuthority": "UNASSESSED",
        "sourceAuthority": "UNASSESSED",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }


def validate_held(snapshot, approved_source_pins, env, workspace, owner):
    """Join declared physical snapshots to the exact pure current relation.

    A future fixed same-job outer must hold/repeat all files, verify the
    independently approved source pins and protected stock, and close every
    object before publishing its own observation. In particular no Python
    value here can establish physical custody or actual provider admission.
    """
    try:
        need(
            type(owner) is tuple and len(owner) == 2 and all(integer(x, (1 << 31) - 1) and x > 0 for x in owner),
            "HELD_OWNER",
        )
        keys(
            snapshot,
            ("private", "source", "event", "config", "tools", "directories", "directoryNames"),
            "HELD_ROSTER",
        )
        keys(snapshot["private"], PRIVATE_CAPS, "HELD_PRIVATE_ROSTER")
        keys(snapshot["source"], SOURCE_ROLES, "HELD_SOURCE_ROSTER")
        keys(approved_source_pins, APPROVED_SOURCE_ROLES, "HELD_APPROVED_ROSTER")
        keys(snapshot["tools"], current.TOOL_PINS, "HELD_TOOL_ROSTER")
        keys(snapshot["directories"], DIRECTORIES, "HELD_DIR_ROSTER")
        keys(snapshot["directoryNames"], DIRECTORIES, "HELD_DIR_NAME_ROSTER")
        identities = set()
        for role in DIRECTORIES:
            directory_profile(snapshot["directories"][role], owner, identities)
            names = snapshot["directoryNames"][role]
            need(
                type(names) is list and all(type(name) is str for name in names) and names == DIRECTORY_NAMES[role],
                "HELD_DIR_NAMES",
            )
        private = {
            name: file_body(snapshot["private"][name], cap, owner, (0o600,), identities)
            for name, cap in PRIVATE_CAPS.items()
        }
        total_private = sum(len(raw) for raw in private.values())
        need(total_private <= PRIVATE_LIMIT, "HELD_PRIVATE_TOTAL")
        source = {
            path: file_body(snapshot["source"][path], SOURCE_LIMIT, owner, (0o644,), identities)
            for path in SOURCE_ROLES
        }
        total_source = sum(len(raw) for raw in source.values())
        need(all(source.values()) and total_source <= SOURCE_TOTAL_LIMIT, "HELD_SOURCE_TOTAL")
        for path in APPROVED_SOURCE_ROLES:
            want = admitted_pin(approved_source_pins[path], SOURCE_LIMIT)
            need(want == pin(source[path]), "HELD_APPROVED_PIN")
        event_raw = file_body(snapshot["event"], 2 * MIB, owner, (0o600, 0o644), identities)
        config_raw = file_body(snapshot["config"], 16384, owner, (0o600, 0o644), identities)
        for path, want in current.TOOL_PINS.items():
            entry = keys(snapshot["tools"][path], ("pin", "mark"), "HELD_TOOL_SHAPE")
            need(admitted_pin(entry["pin"], 32 * MIB) == want, "HELD_TOOL_PIN")
            file_mark(entry["mark"], want[0], (0, 0), (0o755,), identities)
        child_raws = {label: private["receipt-" + label + ".json"] for label in current.LABELS}
        streams = {
            label: {"stdout": private[label + ".stdout"], "stderr": private[label + ".stderr"]}
            for label in current.LABELS
        }
        result = current.validate_current(
            event_raw,
            env,
            workspace,
            owner,
            config_raw,
            private["observer-private-receipt.json"],
            private["native-private-census.json"],
            private["coverage-private-status.json"],
            child_raws,
            streams,
            private["objects.stdin"],
        )
        need(result["state"] == "CURRENT_RECEIPT_RELATION", "HELD_CURRENT_RELATION")
        observer = current.json_record(private["observer-private-receipt.json"], current.MAX_META)
        for row in observer["children"]:
            label = row["label"]
            need(
                row["stdoutStamp"] == snapshot["private"][label + ".stdout"]["mark"]
                and row["stderrStamp"] == snapshot["private"][label + ".stderr"]["mark"],
                "HELD_CHILD_STAMP",
            )
        for path in current.SOURCE_ROLES:
            need(
                observer["source"][path] == [pin(source[path]), snapshot["source"][path]["mark"]],
                "HELD_PRODUCER_SOURCE_STAMP",
            )
        census = current.json_record(private["native-private-census.json"], current.MAX_META)
        material = {row["path"]: row for row in census["rows"]}
        fmt = result["objectFormat"]
        for path, raw in source.items():
            row = material.get(path)
            need(
                row is not None
                and row["mode"] == "100644"
                and row["native"] == native(fmt, raw)
                and [row["bytes"], row["sha256"]] == pin(raw),
                "HELD_NATIVE_SOURCE",
            )
        # No raw names, paths, stamps, command reports or source bodies in the
        # result. The previous validator's event relation is not exported here.
        return {
            "schema": SCHEMA,
            "state": "HELD_SNAPSHOT_RELATION",
            "repository": result["repository"],
            "objectFormat": fmt,
            "head": result["head"],
            "tree": result["tree"],
            "run": result["run"],
            "attempt": 1,
            "receiptSHA256": result["receiptSHA256"],
            "censusSHA256": result["censusSHA256"],
            "privateLeaves": len(private),
            "privateBytes": total_private,
            "sourceLeaves": len(source),
            "sourceBytes": total_source,
            "declaredDistinctObjects": len(identities),
            "physicalAuthority": "EXTERNAL_PRECONDITION",
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
    except Hold as error:
        return refusal(str(error))
    except (
        current.Hold,
        route.Hold,
        ValueError,
        TypeError,
        KeyError,
        OverflowError,
        UnicodeError,
        RecursionError,
    ):
        return refusal("FIXED_HELD_REFUSAL")
