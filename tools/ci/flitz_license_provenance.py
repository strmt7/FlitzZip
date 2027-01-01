"""Original bounded source-provenance relation, not legal or release authority.

The exact same-job native receipt and external approval remain preconditions.
No acquisition, scanning, build, archive, signing, or distribution is performed.
"""

from __future__ import annotations

import hashlib
import json
import re
from collections import Counter
from dataclasses import dataclass

FORMATS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha1"}
ROLES = {
    "strmt7/FlitzZip": {
        "LICENSE": "ROOT_LICENSE",
        "LICENSING.md": "SCOPE_NOTICE",
        "CMakeLists.txt": "BUILD_MANIFEST",
        "docs/third-party.md": "PRODUCT_DEPENDENCY_REFERENCE",
        "tools/license_inventory.py": "NOTICE_INVENTORY_SOURCE",
        "docs/licenses/development-notices.json": "DEVELOPMENT_NOTICE_INVENTORY",
        "docs/licenses/Caveman-licensing-scope.md": "HISTORICAL_DEVELOPMENT_REFERENCE",
        "docs/licenses/Caveman-5.1.0-provenance.json": "PROSPECTIVE_DEVELOPMENT_REFERENCE",
        "tools/requirements/crawl4ai.in": "DEVELOPMENT_TOOL_INPUT",
        "tools/requirements/requirements-cocoindex-code.in": "DEVELOPMENT_TOOL_INPUT",
        ".github/requirements/semgrep-distribution.json": "DEVELOPMENT_TOOL_INPUT",
        "resources/licenses/license-notices.json": "PRODUCT_NOTICE_INVENTORY",
    },
    "strmt7/FlitzFS": {
        "LICENSE": "ROOT_LICENSE",
        "LICENSING.md": "SCOPE_NOTICE",
        "CMakeLists.txt": "BUILD_MANIFEST",
        "docs/DEPENDENCY_AUDIT.md": "PRODUCT_DEPENDENCY_REFERENCE",
        "tools/ci/dependency_audit.py": "DEPENDENCY_INVENTORY_SOURCE",
        "third_party/blake3/provenance.json": "COMPONENT_PROVENANCE",
        "tools/winfsp-sdk-lock.json": "HISTORICAL_PROVIDER_INPUT",
        "tools/winfsp-retirement-sdk-lock.json": "HISTORICAL_PROVIDER_INPUT",
        "tools/cocoindex-code-lock.json": "DEVELOPMENT_TOOL_INPUT",
        "tools/rocm-sdk-lock.json": "BUILD_TOOL_INPUT",
    },
    "strmt7/FlitzRAM": {
        "LICENSE": "ROOT_LICENSE",
        "LICENSING.md": "SCOPE_NOTICE",
        "LICENSES/AGPL-3.0.txt": "HISTORICAL_GRANT_TEXT",
        "RELEASE-DEPENDENCIES.md": "PRODUCT_DEPENDENCY_REFERENCE",
    },
}
# Separate exact current mixed-license profile. The historical source-only
# roster remains usable only for a census before the archive boundary.
MIXED_PROFILE = "MIXED_LICENSE_BOUNDARY_SOURCE_EVIDENCE_ONLY"
MIXED_ROLES = {
    "strmt7/FlitzZip": {
        **ROLES["strmt7/FlitzZip"],
        "LICENSE": "MIXED_LICENSE_INDEX",
        "LICENSES/AGPL-3.0.txt": "HISTORICAL_GRANT_TEXT",
        "LICENSES/AGPL-3.0-historical-root.txt": "HISTORICAL_ROOT_GRANT_COPY",
        "LICENSES/Flitz-Noncommercial-1.0.txt": "OWNER_ORIGINAL_TERMS",
    },
    "strmt7/FlitzFS": {
        **ROLES["strmt7/FlitzFS"],
        "LICENSE": "MIXED_LICENSE_INDEX",
        "LICENSES/AGPL-3.0.txt": "HISTORICAL_GRANT_TEXT",
        "LICENSES/Flitz-Noncommercial-1.0.txt": "OWNER_ORIGINAL_TERMS",
    },
    "strmt7/FlitzRAM": {
        **ROLES["strmt7/FlitzRAM"],
        "LICENSE": "MIXED_LICENSE_INDEX",
        "LICENSES/Flitz-Noncommercial-1.0.txt": "OWNER_ORIGINAL_TERMS",
    },
}
# Exact current root index, canonical archived AGPL, original-owner terms,
# and the distinct ZIP former root with its historical example attribution.
# Legacy profile is limited to the exact independently known former root
# bodies. An unknown root with missing archives is not a historical snapshot.
LEGACY_ROOT_PINS = {
    "strmt7/FlitzZip": (
        34495,
        "30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237",
        "7d84c29129c775713b228afaeba677cba5becfd1",
    ),
    "strmt7/FlitzFS": (
        34523,
        "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
        "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
    ),
}
# RAM had an exact owner-original root and an existing historical AGPL archive
# before moving the unchanged owner terms to their separately named path.
# Historical native SHA-256 identity retained as provenance, not current admission.
RAM_LEGACY_SHA256_PINS = {
    "LICENSE": (
        5540,
        "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
        "243d5c5e28f2e95678596d21cfaf97e1ad1f3815f7e75ee7257f690869b1336a",
    ),
    "LICENSES/AGPL-3.0.txt": (
        34523,
        "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
        "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966",
    ),
}
# Exact SHA-1 projection of the same raw license blobs in the migrated Git graph.
RAM_LEGACY_PINS = {
    "LICENSE": (
        5540,
        "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
        "7dafd828d1f94866e424e72f33587d9e8c20cb66",
    ),
    "LICENSES/AGPL-3.0.txt": (
        34523,
        "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
        "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
    ),
}
MIXED_BOUNDARY_PINS = {
    "strmt7/FlitzZip": {
        "LICENSE": (
            2413,
            "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
            "129ec85614fa8c7303afb4bf4cd14c599a160091",
        ),
        "LICENSES/AGPL-3.0.txt": (
            34523,
            "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
            "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
        ),
        "LICENSES/Flitz-Noncommercial-1.0.txt": (
            5540,
            "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
            "7dafd828d1f94866e424e72f33587d9e8c20cb66",
        ),
        "LICENSES/AGPL-3.0-historical-root.txt": (
            34495,
            "30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237",
            "7d84c29129c775713b228afaeba677cba5becfd1",
        ),
    },
    "strmt7/FlitzFS": {
        "LICENSE": (
            2413,
            "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
            "129ec85614fa8c7303afb4bf4cd14c599a160091",
        ),
        "LICENSES/AGPL-3.0.txt": (
            34523,
            "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
            "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
        ),
        "LICENSES/Flitz-Noncommercial-1.0.txt": (
            5540,
            "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
            "7dafd828d1f94866e424e72f33587d9e8c20cb66",
        ),
    },
    "strmt7/FlitzRAM": {
        "LICENSE": (
            2413,
            "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
            "129ec85614fa8c7303afb4bf4cd14c599a160091",
        ),
        "LICENSES/AGPL-3.0.txt": (
            34523,
            "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
            "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
        ),
        "LICENSES/Flitz-Noncommercial-1.0.txt": (
            5540,
            "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
            "7dafd828d1f94866e424e72f33587d9e8c20cb66",
        ),
    },
}
# Immutable source-era SHA-256 license identities, never used for current admission.
RAM_MIXED_SHA256_PINS = {
    "LICENSE": (
        2413,
        "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
        "99997b40fdb0003cc77f75994e3e4c199ff9a35e37bc7c13a573d8b93f7ebdda",
    ),
    "LICENSES/AGPL-3.0.txt": RAM_LEGACY_SHA256_PINS["LICENSES/AGPL-3.0.txt"],
    "LICENSES/Flitz-Noncommercial-1.0.txt": RAM_LEGACY_SHA256_PINS["LICENSE"],
}
MIXED_ARCHIVE_PATHS = frozenset({"LICENSES/AGPL-3.0.txt", "LICENSES/AGPL-3.0-historical-root.txt"})
MAX_DOCUMENT = 4 * 1024**2
MAX_BODY = 2 * 1024**2
MAX_HELD = 32 * 1024**2
MAX_LEAVES = 20_000
MAX_PATH = 512
MAX_DEPTH = 10
SCHEMA = "flitz-license-source-provenance/1"
RESULT = "flitz-license-source-provenance-result/1"
CENSUS = "flitz-native-source-census/1"
RELATION = "flitz-native-current-receipt-relation/1"
PROFILE = "CURRENT_SOURCE_EVIDENCE_ONLY"
EVENTS = ("push", "workflow_dispatch")
MODES = ("100644", "100755", "120000", "160000")


class Hold(ValueError):
    """Fixed refusal label, never a caller-controlled path or source."""


def need(ok, code):
    if not ok:
        raise Hold(code)


def canonical(obj):
    return (json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode(
        "ascii"
    )


def strong(raw):
    return hashlib.sha256(raw).hexdigest()


def hex_id(value, width):
    return type(value) is str and len(value) == width and re.fullmatch(r"[a-f0-9]+", value) is not None


def number(value, cap):
    return type(value) is int and 0 <= value <= cap


def keys(obj, names, code):
    need(type(obj) is dict and set(obj) == set(names), code)


def valid_path(path):
    if type(path) is not str or not 1 <= len(path) <= MAX_PATH or not path.isascii():
        return False
    if any(ord(ch) < 32 or ord(ch) > 126 for ch in path) or "\\" in path or ":" in path:
        return False
    pieces = path.split("/")
    reserved = {"CON", "PRN", "AUX", "NUL"} | {f"{kind}{n}" for kind in ("COM", "LPT") for n in range(1, 10)}
    return all(
        piece
        and piece not in (".", "..")
        and piece.casefold() != ".git"
        and not piece.endswith((".", " "))
        and piece.split(".", 1)[0].upper() not in reserved
        for piece in pieces
    )


def _depth(raw, cap):
    # JSON lexical depth is bounded before decoding nested input.
    depth = 0
    in_string = False
    escaped = False
    for ch in raw:
        if in_string:
            if escaped:
                escaped = False
            elif ch == 92:
                escaped = True
            elif ch == 34:
                in_string = False
        elif ch == 34:
            in_string = True
        elif ch in (91, 123):
            depth += 1
            need(depth <= cap, "JSON_DEPTH")
        elif ch in (93, 125):
            depth -= 1
            need(depth >= 0, "JSON_DEPTH")
    need(not in_string and depth == 0, "JSON_DEPTH")


def _pairs(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "JSON_DUPLICATE")
        out[key] = value
    return out


def _integer(raw):
    need(len(raw) <= 21, "JSON_INTEGER")
    value = int(raw)
    need(-(2**63) <= value <= 2**64 - 1, "JSON_INTEGER")
    return value


def _no_number(_):
    raise Hold("JSON_NUMBER")


def decoded(raw, expected_pin, cap=MAX_DOCUMENT):
    need(type(raw) is bytes and 0 < len(raw) <= cap, "DOCUMENT_EXTENT")
    need(
        type(expected_pin) is tuple
        and len(expected_pin) == 2
        and number(expected_pin[0], cap)
        and hex_id(expected_pin[1], 64)
        and expected_pin == (len(raw), strong(raw)),
        "DOCUMENT_PIN",
    )
    _depth(raw, MAX_DEPTH)
    value = json.loads(
        raw.decode("ascii"),
        object_pairs_hook=_pairs,
        parse_int=_integer,
        parse_float=_no_number,
        parse_constant=_no_number,
    )
    need(canonical(value) == raw, "DOCUMENT_CANONICAL")
    return value


@dataclass(frozen=True)
class SourceApproval:
    kind: str
    repository: str
    object_format: str
    head: str
    tree: str
    event: str
    run: str
    attempt: int
    profile_pin: tuple[int, str]
    relation_pin: tuple[int, str]
    census_pin: tuple[int, str]


@dataclass(frozen=True)
class SourceBody:
    path: str
    raw: bytes


def _admission(a):
    need(type(a) is SourceApproval and a.kind in ("SYNTHETIC", "SAME_JOB_EXTERNAL"), "APPROVAL_KIND")
    need(
        type(a.repository) is str and a.repository in FORMATS and a.object_format == FORMATS[a.repository], "REPOSITORY"
    )
    width = 40 if a.object_format == "sha1" else 64
    need(
        hex_id(a.head, width) and hex_id(a.tree, width) and a.head != "0" * width and a.tree != "0" * width, "NATIVE_ID"
    )
    need(
        a.event in EVENTS
        and type(a.run) is str
        and re.fullmatch(r"[1-9][0-9]{0,19}", a.run) is not None
        and type(a.attempt) is int
        and a.attempt == 1,
        "EVENT_ID",
    )
    return width


def _relation(a, relation):
    keys(
        relation,
        (
            "schema",
            "state",
            "event",
            "repository",
            "objectFormat",
            "head",
            "tree",
            "run",
            "attempt",
            "receiptSHA256",
            "censusSHA256",
            "leaves",
            "nodes",
            "uniqueBlobs",
            "uniqueBytes",
            "children",
            "sourceRoles",
            "sourceAuthority",
            "actualCoverage",
            "scannerExecution",
            "invocationAuthorized",
            "uploadAuthorized",
            "newSkipAuthorized",
        ),
        "RELATION_SHAPE",
    )
    need(
        relation["schema"] == RELATION
        and relation["state"] == "CURRENT_RECEIPT_RELATION"
        and relation["repository"] == a.repository
        and relation["objectFormat"] == a.object_format
        and relation["head"] == a.head
        and relation["tree"] == a.tree
        and relation["run"] == a.run
        and type(relation["attempt"]) is int
        and relation["attempt"] == a.attempt
        and hex_id(relation["receiptSHA256"], 64)
        and hex_id(relation["censusSHA256"], 64),
        "RELATION_CONTEXT",
    )
    need(
        relation["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and relation["actualCoverage"] == "UNASSESSED"
        and all(
            relation[k] is False
            for k in ("scannerExecution", "invocationAuthorized", "uploadAuthorized", "newSkipAuthorized")
        ),
        "RELATION_AUTHORITY",
    )
    need(
        number(relation["leaves"], MAX_LEAVES)
        and number(relation["nodes"], MAX_LEAVES)
        and number(relation["uniqueBlobs"], MAX_LEAVES)
        and number(relation["uniqueBytes"], 512 * 1024**2)
        and type(relation["children"]) is int
        and relation["children"] == 11
        and type(relation["sourceRoles"]) is int
        and relation["sourceRoles"] == 5,
        "RELATION_COUNTS",
    )
    event = relation["event"]
    keys(
        event,
        (
            "schema",
            "repository",
            "format",
            "head",
            "workflowSHA",
            "ref",
            "event",
            "run",
            "attempt",
            "public",
            "forced",
            "deleted",
            "created",
            "before",
            "after",
            "expectedHead",
        ),
        "EVENT_SHAPE",
    )
    need(
        event["schema"] == "flitz-native-route-event/1"
        and event["repository"] == a.repository
        and event["format"] == a.object_format
        and event["head"] == event["workflowSHA"] == a.head
        and event["ref"] == "refs/heads/main"
        and event["event"] == a.event
        and event["run"] == a.run
        and type(event["attempt"]) is int
        and event["attempt"] == 1
        and event["public"] is True
        and event["forced"] is False
        and event["deleted"] is False,
        "EVENT_JOIN",
    )
    width = len(a.head)
    if a.event == "push":
        need(
            type(event["created"]) is bool
            and hex_id(event["before"], width)
            and event["after"] == a.head
            and event["created"] == (event["before"] == "0" * width)
            and event["expectedHead"] is None,
            "EVENT_PUSH",
        )
    else:
        need(
            event["created"] is None
            and event["before"] is None
            and event["after"] is None
            and event["expectedHead"] == a.head,
            "EVENT_MANUAL",
        )


def _census(a, relation, census, width):
    keys(
        census,
        (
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
        ),
        "CENSUS_SHAPE",
    )
    need(
        census["schema"] == CENSUS
        and census["repository"] == a.repository
        and census["format"] == a.object_format
        and census["head"] == a.head
        and census["tree"] == a.tree
        and census["ref"] == "refs/heads/main"
        and census["analyzerCoverage"] == "UNASSESSED"
        and census["rawTransport"] == "NO",
        "CENSUS_CONTEXT",
    )
    need(
        census["censusSHA256"] == relation["censusSHA256"]
        and strong(canonical({k: v for k, v in census.items() if k != "censusSHA256"})) == census["censusSHA256"],
        "CENSUS_DIGEST",
    )
    need(
        type(census["rows"]) is list
        and 0 < len(census["rows"]) <= MAX_LEAVES
        and type(census["trackedLeaves"]) is int
        and len(census["rows"]) == census["trackedLeaves"] == relation["leaves"]
        and census["treeObjects"] == relation["nodes"]
        and type(census["treeObjects"]) is int
        and census["uniqueBlobs"] == relation["uniqueBlobs"]
        and type(census["uniqueBlobs"]) is int
        and census["uniqueBytes"] == relation["uniqueBytes"]
        and type(census["uniqueBytes"]) is int
        and number(census["roleBytes"], 2 * 1024**3),
        "CENSUS_COUNTS",
    )
    need(
        type(census["classCounts"]) is dict
        and len(census["classCounts"]) <= 64
        and all(
            type(k) is str and 0 < len(k) <= 80 and number(v, MAX_LEAVES) for k, v in census["classCounts"].items()
        ),
        "CENSUS_CLASSES",
    )
    rows = {}
    folded = set()
    unique = {}
    counted = Counter()
    role_bytes = 0
    prior = ""
    for row in census["rows"]:
        need(type(row) is dict and row.get("mode") in MODES, "CENSUS_ROW")
        expected = ("path", "mode", "native", "classes", "bytes", "sha256")
        if row["mode"] == "160000":
            expected += ("externalCommit",)
        keys(row, expected, "CENSUS_ROW")
        path = row["path"]
        need(
            valid_path(path) and prior < path and path.casefold() not in folded and hex_id(row["native"], width),
            "CENSUS_PATH",
        )
        need(
            type(row["classes"]) is list
            and len(row["classes"]) <= 64
            and all(type(x) is str and 0 < len(x) <= 80 for x in row["classes"])
            and len(set(row["classes"])) == len(row["classes"]),
            "CENSUS_ROW_CLASSES",
        )
        if row["mode"] == "160000":
            need(
                row["bytes"] is None and row["sha256"] is None and row["externalCommit"] == "UNASSESSED_NO_FETCH",
                "CENSUS_GITLINK",
            )
        else:
            need(number(row["bytes"], 256 * 1024**2) and hex_id(row["sha256"], 64), "CENSUS_BLOB")
            value = (row["bytes"], row["sha256"])
            need(unique.setdefault(row["native"], value) == value, "CENSUS_DUPLICATE_NATIVE")
            role_bytes += row["bytes"]
        counted.update(row["classes"])
        prior = path
        folded.add(path.casefold())
        rows[path] = row
    need(
        dict(sorted(counted.items())) == census["classCounts"]
        and len(unique) == census["uniqueBlobs"]
        and sum(n for n, _ in unique.values()) == census["uniqueBytes"]
        and role_bytes == census["roleBytes"],
        "CENSUS_AGGREGATE",
    )
    return rows


def _boundary_pin(row, want):
    return (
        type(row) is dict
        and row.get("mode") == "100644"
        and (row.get("bytes"), row.get("sha256"), row.get("native")) == want
    )


def boundary_profile(repo, rows, requested=None):
    """Select a finite exact old or mixed source-grant boundary; never grant rights."""
    need(repo in MIXED_ROLES and type(rows) is dict, "PROFILE_CONTEXT")
    fixed = MIXED_BOUNDARY_PINS[repo]
    root = rows.get("LICENSE", {})
    need(type(root) is dict, "LEGACY_ROOT_PIN")
    mixed_marker = root.get("sha256") == fixed["LICENSE"][1]
    observed_archives = MIXED_ARCHIVE_PATHS.intersection(rows)
    legacy = not mixed_marker and not observed_archives
    if repo == "strmt7/FlitzRAM":
        # The canonical AGPL archive already existed under the prior NC root.
        # Its presence alone must neither force nor authorize a mixed profile.
        legacy = (
            not mixed_marker
            and "LICENSES/Flitz-Noncommercial-1.0.txt" not in rows
            and "LICENSES/AGPL-3.0-historical-root.txt" not in rows
        )
    if legacy:
        need(requested is None or requested == PROFILE, "PROFILE_CONTEXT")
        if repo == "strmt7/FlitzRAM":
            need(_boundary_pin(root, RAM_LEGACY_PINS["LICENSE"]), "LEGACY_ROOT_PIN")
            archive = "LICENSES/AGPL-3.0.txt"
            need(_boundary_pin(rows.get(archive), RAM_LEGACY_PINS[archive]), "LEGACY_ARCHIVE_PIN")
        else:
            need(_boundary_pin(root, LEGACY_ROOT_PINS[repo]), "LEGACY_ROOT_PIN")
        return PROFILE
    need(requested is None or requested == MIXED_PROFILE, "MIXED_PROFILE_REQUIRED")
    need(
        observed_archives == MIXED_ARCHIVE_PATHS.intersection(fixed) and set(fixed).issubset(rows),
        "MIXED_LICENSE_ROSTER",
    )
    for path, want in fixed.items():
        need(_boundary_pin(rows[path], want), "MIXED_LICENSE_PIN")
    return MIXED_PROFILE


def _profile_roster(a, document, rows):
    profile_name = document["profile"]
    need(type(profile_name) is str, "PROFILE_CONTEXT")
    selected = boundary_profile(a.repository, rows, profile_name)
    return MIXED_ROLES[a.repository] if selected == MIXED_PROFILE else ROLES[a.repository]


def _profile(a, document, rows, width):
    keys(document, ("schema", "profile", "repository", "format", "head", "tree", "roles", "authority"), "PROFILE_SHAPE")
    need(
        document["schema"] == SCHEMA
        and document["repository"] == a.repository
        and document["format"] == a.object_format
        and document["head"] == a.head
        and document["tree"] == a.tree,
        "PROFILE_CONTEXT",
    )
    authority = document["authority"]
    fields = ("ownerTitle", "feeClearance", "commercialization", "sourceDistribution", "binaryDistribution")
    keys(authority, fields, "PROFILE_AUTHORITY")
    need(all(authority[k] == "UNASSESSED" for k in fields), "PROFILE_AUTHORITY")
    expected = _profile_roster(a, document, rows)
    need(type(document["roles"]) is list and len(document["roles"]) == len(expected), "PROFILE_ROSTER")
    roles = {}
    prior = ""
    for row in document["roles"]:
        keys(row, ("path", "role", "mode", "bytes", "sha256", "native", "review"), "PROFILE_ROW")
        path = row["path"]
        need(
            valid_path(path)
            and prior < path
            and path in expected
            and row["role"] == expected[path]
            and row["review"] == "SOURCE_ONLY_UNASSESSED",
            "PROFILE_ROLE",
        )
        need(
            row["mode"] == "100644"
            and number(row["bytes"], MAX_BODY)
            and hex_id(row["sha256"], 64)
            and hex_id(row["native"], width),
            "PROFILE_PIN",
        )
        actual = rows.get(path)
        need(
            actual is not None and all(row[k] == actual[k] for k in ("mode", "bytes", "sha256", "native")),
            "PROFILE_CENSUS_JOIN",
        )
        prior = path
        roles[path] = row
    need(tuple(roles) == tuple(sorted(expected)), "PROFILE_ROSTER")
    return roles


def _held(a, roles, held):
    need(type(held) is tuple and len(held) == len(roles), "HELD_ROSTER")
    total = 0
    for item, path in zip(held, roles, strict=True):
        need(type(item) is SourceBody and item.path == path and type(item.raw) is bytes, "HELD_ROLE")
        raw = item.raw
        total += len(raw)
        need(len(raw) <= MAX_BODY and total <= MAX_HELD, "HELD_EXTENT")
        row = roles[path]
        need(len(raw) == row["bytes"] and strong(raw) == row["sha256"], "HELD_STRONG")
        # Git compatibility identity; independently join SHA-256 body above.
        git = hashlib.new(a.object_format, usedforsecurity=False)
        git.update(b"blob " + str(len(raw)).encode("ascii") + b"\0")
        git.update(raw)
        need(git.hexdigest() == row["native"], "HELD_NATIVE")
    return total


def _result(state, reason):
    return {
        "schema": RESULT,
        "state": state,
        "reason": reason,
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "ownerTitle": "UNASSESSED",
        "feeClearance": "UNASSESSED",
        "commercialization": "UNASSESSED",
        "sourceDistribution": "HOLD_UNASSESSED",
        "binaryDistribution": "HOLD_UNASSESSED",
        "archiveAuthorized": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "productActivation": False,
        "newSkipAuthorized": False,
    }


def evaluate(profile_raw, approved, relation_raw, census_raw, held):
    """Evaluate closed source evidence, never authority or product distribution."""
    try:
        width = _admission(approved)
        relation = decoded(relation_raw, approved.relation_pin)
        _relation(approved, relation)
        census = decoded(census_raw, approved.census_pin)
        rows = _census(approved, relation, census, width)
        profile = decoded(profile_raw, approved.profile_pin)
        roles = _profile(approved, profile, rows, width)
        total = _held(approved, roles, held)
        result = _result("SOURCE_EVIDENCE_COHERENT", "SOURCE_ONLY_UNASSESSED")
        return result | {
            "kind": approved.kind,
            "repository": approved.repository,
            "head": approved.head,
            "tree": approved.tree,
            "roles": len(roles),
            "heldBytes": total,
            "profileSHA256": approved.profile_pin[1],
            "censusSHA256": census["censusSHA256"],
        }
    except Hold as exc:
        return _result("HOLD", str(exc))
    except (TypeError, ValueError, KeyError, OverflowError, UnicodeError, RecursionError):
        return _result("HOLD", "FIXED_REFUSAL")
