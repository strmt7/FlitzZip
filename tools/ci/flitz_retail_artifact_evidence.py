"""Pure additive current retail-artifact evidence relation.

The external current-source/build collector and an actual rights holder remain
separate. Consistency never authorizes a build, distribution, a paid tool, a
license grant, installation, signing or Store submission. Existing source-only
provenance and source-map evaluators are not changed.
"""

from __future__ import annotations

import hashlib
import re
from dataclasses import dataclass

import flitz_license_provenance as provenance
import flitz_retail_source_map as source_map_gate

MAX_DOC = 2 * 1024**2
MAX_TOTAL = 16 * 1024**2
MAX_ROWS = 4096
MAX_COMPONENTS = 256
MAX_TARGETS = 256
MAX_EDGES = 16384
MAX_BODY = 512 * 1024**2
FORMATS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha256"}
SOURCE_ROLES = frozenset(
    {
        "OWNER_ALTERNATIVE_GRANT_REQUIRED",
        "UNLINKED_AUTOMATION_REVIEW_REQUIRED",
        "PERMISSIVE_VENDOR_OR_ADAPTATION_REVIEW_REQUIRED",
    }
)
COMPONENT_LICENSES = {
    "OWNER_ORIGINAL": frozenset({"OWNER_ALTERNATIVE_REVIEW"}),
    "PERMISSIVE_SELECTED": frozenset(
        {
            "MIT",
            "BSD-2-Clause",
            "BSD-3-Clause",
            "BSD-3-Clause-Clear",
            "0BSD",
            "ISC",
            "Zlib",
            "Apache-2.0",
            "Apache-2.0 WITH LLVM-exception",
            "PUBLIC_DOMAIN_WAIVER",
            "BZIP2_BESPOKE_REVIEW",
        }
    ),
    "COPYLEFT_OR_HISTORICAL": frozenset({"HISTORICAL_GRANT_ONLY"}),
    "BUILD_ONLY": frozenset({"BUILD_TOOL_TERMS_REVIEW"}),
    "INBOX_SYSTEM_NOT_SHIPPED": frozenset({"OS_API_EVIDENCE"}),
    "STORE_FRAMEWORK_NOT_SHIPPED": frozenset({"STORE_FRAMEWORK_TERMS_REVIEW"}),
    "SUPPLIER_RUNTIME_SHIPPED": frozenset({"SUPPLIER_TERMS_REVIEW"}),
    "UNKNOWN": frozenset({"UNASSESSED"}),
}
INBOX_KINDS = frozenset({"INBOX_SYSTEM_NOT_SHIPPED", "STORE_FRAMEWORK_NOT_SHIPPED"})
BLOCKED_RUNTIME = INBOX_KINDS | {"BUILD_ONLY", "COPYLEFT_OR_HISTORICAL", "UNKNOWN"}
MAP_AUTHORITY = {
    "ownerTitle": "UNASSESSED",
    "feeClearance": "UNASSESSED",
    "commercialization": "UNASSESSED",
    "distribution": "HOLD_UNASSESSED",
    "coverage": "LEXICAL_ONLY",
    "historicalGrantsPreserved": True,
    "productActivation": False,
}
RESULT_AUTHORITY = {
    "schema": "flitz-retail-source-map-result/1",
    "state": "SOURCE_MAP_COHERENT",
    "reason": "SOURCE_ONLY_UNASSESSED",
    "coverage": "LEXICAL_ONLY",
    "ownerTitle": "UNASSESSED",
    "feeClearance": "UNASSESSED",
    "commercialization": "UNASSESSED",
    "sourceDistribution": "HOLD_UNASSESSED",
    "binaryDistribution": "HOLD_UNASSESSED",
    "productActivation": False,
    "historicalGrantsPreserved": True,
    "invocationAuthorized": False,
    "uploadAuthorized": False,
}
PATH_PART = re.compile(r"[A-Za-z0-9._+@-]{1,120}")
IDENTIFIER = re.compile(r"[A-Za-z][A-Za-z0-9_.+-]{0,79}")
DLL = re.compile(r"[A-Za-z0-9_.-]{1,120}\.dll", re.IGNORECASE)
HEX = re.compile(r"[a-f0-9]{64}")


class Hold(ValueError):
    """Fixed finite relation refusal."""


def need(ok, code):
    if not ok:
        raise Hold(code)


@dataclass(frozen=True, slots=True)
class ArtifactApproval:
    """Externally pinned relation, not evidence that the approval is genuine."""

    kind: str
    repository: str
    object_format: str
    head: str
    tree: str
    event: str
    run: str
    attempt: int
    profile: str
    machine: str
    expected_targets: tuple[str, ...]
    expected_payload: tuple[str, ...]
    source_map_pin: tuple[int, str]
    source_result_pin: tuple[int, str]
    graph_pin: tuple[int, str] | None = None
    artifacts_pin: tuple[int, str] | None = None
    components_pin: tuple[int, str] | None = None
    rights_pin: tuple[int, str] | None = None


def pin(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


def digest(value):
    return hashlib.sha256(provenance.canonical(value)).hexdigest()


def exact_fields(value, fields, code):
    need(type(value) is dict and set(value) == set(fields), code)
    return value


def fixed_fields(value, expected, code):
    need(all(k in value and type(value[k]) is type(v) and value[k] == v for k, v in expected.items()), code)


def valid_sha(value):
    return type(value) is str and HEX.fullmatch(value) is not None and value != "0" * 64


def valid_id(value):
    return type(value) is str and IDENTIFIER.fullmatch(value) is not None


def valid_path(value):
    return (
        provenance.valid_path(value)
        and len(value) <= 240
        and len(value.split("/")) <= 16
        and all(PATH_PART.fullmatch(piece) for piece in value.split("/"))
    )


def closed_list(values, check, code, cap=MAX_ROWS):
    need(type(values) is list and len(values) <= cap and all(check(v) for v in values), code)
    need(values == sorted(set(values)), code)
    return values


def closed_tuple(values, check, code):
    need(type(values) is tuple, code)
    closed_list(list(values), check, code)
    return values


def indexed(rows, key, check, code, cap=MAX_ROWS):
    need(type(rows) is list and len(rows) <= cap, code)
    need(all(type(row) is dict and key in row and check(row[key]) for row in rows), code)
    closed_list([row[key] for row in rows], check, code, cap)
    return {row[key]: row for row in rows}


def path_roster(paths, code):
    need(len(paths) == len(set(paths)), code)
    cases = {}
    leaves = {path.casefold() for path in paths}
    for path in paths:
        need(valid_path(path), code)
        pieces = path.split("/")
        for i in range(1, len(pieces) + 1):
            prefix = "/".join(pieces[:i])
            folded = prefix.casefold()
            need(cases.setdefault(folded, prefix) == prefix, code)
            if i != len(pieces):
                need(folded not in leaves, code)


def ordinary_pin(row, width):
    need(
        row["mode"] == "100644"
        and type(row["bytes"]) is int
        and 0 <= row["bytes"] <= MAX_DOC
        and valid_sha(row["sha256"])
        and provenance.hex_id(row["native"], width)
        and row["native"] != "0" * width,
        "SOURCE_PIN",
    )
    return row["mode"], row["bytes"], row["sha256"], row["native"]


def body_pin(row):
    need(type(row["bytes"]) is int and 0 <= row["bytes"] <= MAX_BODY and valid_sha(row["sha256"]), "BODY_PIN")
    return row["bytes"], row["sha256"]


def approval_context(a):
    need(type(a) is ArtifactApproval and a.kind in ("SYNTHETIC", "SAME_JOB_EXTERNAL"), "APPROVAL")
    need(
        type(a.repository) is str and a.repository in FORMATS and a.object_format == FORMATS[a.repository],
        "APPROVAL_REPOSITORY",
    )
    width = 64 if a.object_format == "sha256" else 40
    need(all(provenance.hex_id(v, width) and v != "0" * width for v in (a.head, a.tree)), "APPROVAL_NATIVE")
    need(
        a.event in ("push", "workflow_dispatch")
        and type(a.run) is str
        and re.fullmatch(r"[1-9][0-9]{0,19}", a.run) is not None
        and type(a.attempt) is int
        and a.attempt == 1,
        "APPROVAL_EVENT",
    )
    need(valid_id(a.profile) and a.machine in ("AMD64", "ARM64"), "APPROVAL_PROFILE")
    closed_tuple(a.expected_targets, valid_id, "APPROVAL_TARGETS")
    need(len(a.expected_targets) <= MAX_TARGETS, "APPROVAL_TARGETS")
    closed_tuple(a.expected_payload, valid_path, "APPROVAL_PAYLOAD")
    path_roster(a.expected_payload, "APPROVAL_PAYLOAD")
    return width


def context(a, schema):
    return {
        "schema": schema,
        "repository": a.repository,
        "objectFormat": a.object_format,
        "head": a.head,
        "tree": a.tree,
        "event": a.event,
        "run": a.run,
        "attempt": a.attempt,
        "profile": a.profile,
        "machine": a.machine,
        "sourceMapSHA256": a.source_map_pin[1],
        "sourceResultSHA256": a.source_result_pin[1],
    }


def document(raw, expected_pin):
    return provenance.decoded(raw, expected_pin, MAX_DOC)


def contextual(raw, expected_pin, a, schema, additional):
    value = document(raw, expected_pin)
    wanted = context(a, schema)
    exact_fields(value, set(wanted) | set(additional), "DOCUMENT_CONTEXT")
    fixed_fields(value, wanted, "DOCUMENT_CONTEXT")
    return value


def source_map(a, width, map_raw, result_raw):
    mapping = document(map_raw, a.source_map_pin)
    result = document(result_raw, a.source_result_pin)
    exact_fields(
        mapping,
        {
            "schema",
            "repository",
            "head",
            "tree",
            "profile",
            "sourceRows",
            "notices",
            "pendingRuntimeNotices",
            "closureGaps",
            "authority",
        },
        "SOURCE_MAP",
    )
    fixed_fields(
        mapping,
        {
            "schema": "flitz-retail-source-map/1",
            "repository": a.repository,
            "head": a.head,
            "tree": a.tree,
            "profile": a.profile,
        },
        "SOURCE_MAP",
    )
    exact_fields(mapping["authority"], MAP_AUTHORITY, "SOURCE_MAP_AUTHORITY")
    fixed_fields(mapping["authority"], MAP_AUTHORITY, "SOURCE_MAP_AUTHORITY")
    exact_fields(
        result,
        set(RESULT_AUTHORITY)
        | {
            "kind",
            "repository",
            "head",
            "tree",
            "censusSHA256",
            "mapSHA256",
            "sourceRoles",
            "sourceBytes",
            "noticeRoles",
            "roleCounts",
        },
        "SOURCE_RESULT",
    )
    fixed_fields(result, RESULT_AUTHORITY, "SOURCE_RESULT_AUTHORITY")
    fixed_fields(
        result,
        {"kind": a.kind, "repository": a.repository, "head": a.head, "tree": a.tree, "mapSHA256": a.source_map_pin[1]},
        "SOURCE_RESULT_CONTEXT",
    )
    need(valid_sha(result["censusSHA256"]), "SOURCE_RESULT_CONTEXT")
    rows = indexed(mapping["sourceRows"], "path", valid_path, "SOURCE_MAP_ROSTER")
    notices = indexed(mapping["notices"], "path", valid_path, "NOTICE_MAP_ROSTER", 64)
    need(rows and notices and not set(rows) & set(notices), "SOURCE_MAP_ROSTER")
    path_roster(tuple(rows) + tuple(notices), "SOURCE_MAP_PATHS")
    counts = {}
    total = 0
    for row in rows.values():
        exact_fields(row, {"path", "mode", "bytes", "sha256", "native", "role", "noticeRefs"}, "SOURCE_MAP_ROW")
        ordinary_pin(row, width)
        need(row["role"] in SOURCE_ROLES, "SOURCE_MAP_ROLE")
        refs = closed_list(row["noticeRefs"], valid_path, "SOURCE_MAP_NOTICE", 64)
        need(set(refs) <= set(notices), "SOURCE_MAP_NOTICE")
        counts[row["role"]] = counts.get(row["role"], 0) + 1
        total += row["bytes"]
        need(total <= 64 * 1024**2, "SOURCE_MAP_EXTENT")
    for row in notices.values():
        exact_fields(row, {"path", "mode", "bytes", "sha256", "native", "review"}, "NOTICE_MAP_ROW")
        ordinary_pin(row, width)
        need(row["review"] in ("SOURCE_GRANT_HISTORY_ONLY", "TEXT_ONLY_TERMS_REVIEW_REQUIRED"), "NOTICE_MAP_ROLE")
    # The source-map receipt is an external precondition, not permission to
    # omit a current historical boundary from a self-consistent caller map.
    try:
        anchors = source_map_gate.anchor_notices(a.repository, rows | notices)
    except source_map_gate.Hold:
        raise Hold("SOURCE_MAP_NOTICE_BOUNDARY") from None
    need(
        set(anchors) <= set(notices)
        and all(notices[path]["review"] == "SOURCE_GRANT_HISTORY_ONLY" for path in anchors),
        "SOURCE_MAP_NOTICE_BOUNDARY",
    )
    # Recheck the closed notice roster rather than trusting caller-authored
    # source receipts to omit a current component notice or pending runtime role.
    try:
        pending = source_map_gate.PENDING_RUNTIME_NOTICES[a.repository]
        expected_notices = set(anchors) | set(pending)
        need(
            mapping["profile"] == source_map_gate.PROFILE[a.repository]
            and mapping["closureGaps"] == list(source_map_gate.GAPS[a.repository])
            and mapping["pendingRuntimeNotices"] == list(pending),
            "SOURCE_MAP_NOTICE_ROSTER",
        )
        for path, row in rows.items():
            expected_role, refs = source_map_gate.expected_role(a.repository, path)
            need(
                row["role"] == expected_role and row["noticeRefs"] == list(refs),
                "SOURCE_MAP_ROLE",
            )
            expected_notices.update(refs)
    except source_map_gate.Hold:
        raise Hold("SOURCE_MAP_ROLE") from None
    need(
        set(notices) == expected_notices
        and all(
            row["review"] == ("SOURCE_GRANT_HISTORY_ONLY" if path in anchors else "TEXT_ONLY_TERMS_REVIEW_REQUIRED")
            for path, row in notices.items()
        ),
        "SOURCE_MAP_NOTICE_ROSTER",
    )
    fixed_fields(
        result,
        {"sourceRoles": len(rows), "sourceBytes": total, "noticeRoles": len(notices), "roleCounts": counts},
        "SOURCE_RESULT_COUNTS",
    )
    need(all(type(v) is int for v in result["roleCounts"].values()), "SOURCE_RESULT_COUNTS")
    return rows, notices


def graph_relation(a, width, graph, mapped, notices):
    sources = indexed(graph["sources"], "id", valid_id, "GRAPH_SOURCE_ROSTER")
    units = indexed(graph["units"], "id", valid_id, "LINK_UNIT_ROSTER")
    targets = indexed(graph["targets"], "name", valid_id, "TARGET_ROSTER", MAX_TARGETS)
    need(tuple(targets) == a.expected_targets and targets, "TARGET_ROSTER")
    path_roster(tuple(row.get("path", "") for row in sources.values()), "GRAPH_SOURCE_PATH")
    edges = 0
    for _sid, row in sources.items():
        exact_fields(
            row, {"id", "path", "kind", "mode", "bytes", "sha256", "native", "component", "origin"}, "GRAPH_SOURCE_ROW"
        )
        need(valid_id(row["component"]), "GRAPH_COMPONENT")
        body_pin(row)
        path = row["path"]
        kind = row["kind"]
        if kind in ("TRACKED", "TRACKED_NOTICE"):
            table = mapped if kind == "TRACKED" else notices
            need(
                path in table
                and ordinary_pin(row, width) == ordinary_pin(table[path], width)
                and type(row["origin"]) is list
                and not row["origin"],
                "GRAPH_TRACKED_PIN",
            )
        elif kind == "GENERATED":
            origins = closed_list(row["origin"], valid_path, "GENERATED_ORIGIN", 64)
            need(
                row["mode"] == "GENERATED"
                and row["native"] == ""
                and path not in mapped
                and path not in notices
                and origins
                and set(origins) <= set(mapped),
                "GENERATED_ORIGIN",
            )
            edges += len(origins)
            need(edges <= MAX_EDGES, "GRAPH_EDGE_CAP")
        elif kind == "SUPPLIER":
            origins = closed_list(row["origin"], valid_sha, "SUPPLIER_ORIGIN", 4)
            need(
                row["mode"] == "SUPPLIER"
                and row["native"] == ""
                and len(origins) == 1
                and path not in mapped
                and path not in notices,
                "SUPPLIER_ORIGIN",
            )
        else:
            raise Hold("GRAPH_SOURCE_KIND")
    unit_names = set()
    unit_paths = {}
    unit_kinds = {}
    archive_members = {}
    for _uid, row in units.items():
        exact_fields(
            row,
            {"id", "kind", "path", "member", "importName", "bytes", "sha256", "component", "sources"},
            "LINK_UNIT_ROW",
        )
        need(valid_path(row["path"]) and valid_id(row["component"]), "LINK_UNIT_ROW")
        body_pin(row)
        need(row["bytes"] > 0, "LINK_UNIT_ROW")
        kind = row["kind"]
        member = row["member"]
        need(
            type(member) is str
            and (
                kind == "STATIC_MEMBER"
                and valid_path(member)
                or kind in ("COMPILED_OBJECT", "IMPORT_LIBRARY")
                and member == ""
            ),
            "LINK_UNIT_KIND",
        )
        import_name = row["importName"]
        need(
            type(import_name) is str
            and (DLL.fullmatch(import_name) is not None if kind == "IMPORT_LIBRARY" else import_name == ""),
            "IMPORT_LIBRARY_SCOPE",
        )
        key = (row["path"].casefold(), member.casefold())
        need(
            key not in unit_names and unit_paths.setdefault(row["path"].casefold(), row["path"]) == row["path"],
            "LINK_UNIT_ALIAS",
        )
        unit_names.add(key)
        need(unit_kinds.setdefault(row["path"], kind) == kind, "LINK_UNIT_ALIAS")
        if kind == "STATIC_MEMBER":
            archive_members.setdefault(row["path"], []).append(member)
        used = closed_list(row["sources"], valid_id, "LINK_UNIT_SOURCE")
        need(
            set(used) <= set(sources)
            and all(
                sources[s]["component"] == row["component"] and sources[s]["kind"] != "TRACKED_NOTICE" for s in used
            ),
            "LINK_UNIT_SOURCE",
        )
        need(bool(used) == (kind != "IMPORT_LIBRARY"), "LINK_UNIT_SOURCE")
        edges += len(used)
        need(edges <= MAX_EDGES, "GRAPH_EDGE_CAP")
    path_roster(tuple(unit_paths.values()), "LINK_UNIT_PATHS")
    for members in archive_members.values():
        path_roster(tuple(members), "LINK_MEMBER_PATHS")
    used_units = set()
    target_sources = set()
    binary_paths = []
    for row in targets.values():
        exact_fields(row, {"name", "artifact", "sources", "units"}, "TARGET_ROW")
        need(valid_path(row["artifact"]), "TARGET_ARTIFACT")
        binary_paths.append(row["artifact"])
        ss = closed_list(row["sources"], valid_id, "TARGET_SOURCES")
        uu = closed_list(row["units"], valid_id, "TARGET_UNITS")
        need(ss and uu and set(ss) <= set(sources) and set(uu) <= set(units), "TARGET_GRAPH")
        need(
            all(sources[s]["kind"] != "TRACKED_NOTICE" for s in ss)
            and all(set(units[u]["sources"]) <= set(ss) for u in uu),
            "TARGET_GRAPH",
        )
        used_units.update(uu)
        target_sources.update(ss)
        edges += len(ss) + len(uu)
        need(edges <= MAX_EDGES, "GRAPH_EDGE_CAP")
    need(used_units == set(units) and edges <= MAX_EDGES, "TARGET_LINK_ROSTER")
    path_roster(binary_paths, "TARGET_BINARY_PATHS")
    build = closed_list(graph["buildTools"], valid_id, "BUILD_TOOL_ROSTER")
    return sources, units, targets, target_sources, build, edges


def import_rows(rows, payload, binary_path, components, pe_basenames, code):
    entries = indexed(rows, "name", lambda value: type(value) is str and DLL.fullmatch(value) is not None, code, 256)
    need(len({name.casefold() for name in entries}) == len(entries), code)
    used = set()
    for name, row in entries.items():
        exact_fields(row, {"name", "kind", "component", "target"}, code)
        cid = row["component"]
        need(cid in components, code)
        kind = components[cid]["kind"]
        if row["kind"] == "APP_LOCAL":
            path = row["target"]
            need(
                path != binary_path
                and path in payload
                and payload[path]["kind"] == "PE"
                and payload[path]["component"] == cid
                and path.rsplit("/", 1)[-1].casefold() == name.casefold(),
                code,
            )
        else:
            need(
                (row["kind"], kind)
                in (("INBOX", "INBOX_SYSTEM_NOT_SHIPPED"), ("STORE_FRAMEWORK", "STORE_FRAMEWORK_NOT_SHIPPED"))
                and row["target"] == "",
                code,
            )
            need(name.casefold() not in pe_basenames, code)
        used.add(cid)
    return used, len(entries)


def version(value):
    need(
        type(value) is list and len(value) == 4 and all(type(part) is int and 0 <= part <= 65535 for part in value),
        "FRAMEWORK_VERSION",
    )
    return tuple(value)


def framework_relation(a, frameworks, components, imported):
    rows = indexed(frameworks, "component", valid_id, "FRAMEWORK_ROSTER", 8)
    expected = {cid for cid, row in components.items() if row["kind"] == "STORE_FRAMEWORK_NOT_SHIPPED"}
    need(set(rows) == expected and expected <= imported, "FRAMEWORK_ROSTER")
    for row in rows.values():
        exact_fields(
            row,
            {
                "component",
                "name",
                "machine",
                "sdkManifestSHA256",
                "frameworkPackageSHA256",
                "publisherEvidenceSHA256",
                "sdkMinimumVersion",
                "packageDependencyMinimumVersion",
                "frameworkPackageVersion",
                "containedCRTVersion",
                "compiledToolsetVersion",
                "delivery",
            },
            "FRAMEWORK_ROW",
        )
        need(
            row["name"] == "Microsoft.VCLibs.140.00.UWPDesktop"
            and row["machine"] == a.machine
            and row["delivery"] == "STORE_FRAMEWORK_NOT_BUNDLED"
            and all(
                valid_sha(row[key])
                for key in ("sdkManifestSHA256", "frameworkPackageSHA256", "publisherEvidenceSHA256")
            ),
            "FRAMEWORK_ROW",
        )
        minimum = version(row["sdkMinimumVersion"])
        need(
            minimum == version(row["packageDependencyMinimumVersion"])
            and version(row["frameworkPackageVersion"]) >= minimum,
            "FRAMEWORK_PACKAGE_VERSION",
        )
        need(
            version(row["containedCRTVersion"]) >= version(row["compiledToolsetVersion"]), "FRAMEWORK_CRT_VERSION_HOLD"
        )


def artifact_relation(a, artifacts, sources, targets, components):
    payload = indexed(artifacts["payload"], "path", valid_path, "PACKAGE_PAYLOAD")
    need(tuple(payload) == a.expected_payload and payload, "PACKAGE_PAYLOAD")
    path_roster(tuple(payload), "PACKAGE_PAYLOAD")
    for row in payload.values():
        exact_fields(row, {"path", "kind", "bytes", "sha256", "component", "source", "target", "pe"}, "PAYLOAD_ROW")
        body_pin(row)
        need(row["component"] in components and row["kind"] in ("PE", "NOTICE", "ASSET"), "PAYLOAD_ROW")
    basenames = [p.rsplit("/", 1)[-1].casefold() for p, row in payload.items() if row["kind"] == "PE"]
    pe_basenames = set(basenames)
    need(len(basenames) == len(pe_basenames), "PAYLOAD_BINARY_ALIAS")
    package = artifacts["package"]
    need(package is not None, "PACKAGE_UNASSESSED")
    exact_fields(package, {"format", "bytes", "sha256", "members", "signed", "installed"}, "PACKAGE_ROW")
    body_pin(package)
    need(
        package["bytes"] > 0
        and package["format"] == "MSIX_CANDIDATE"
        and type(package["signed"]) is bool
        and not package["signed"]
        and type(package["installed"]) is bool
        and not package["installed"]
        and type(package["members"]) is list
        and package["members"] == list(payload),
        "PACKAGE_ROW",
    )
    binaries = set()
    payload_sources = set()
    imported = set()
    edges = 0
    for path, row in payload.items():
        if row["kind"] == "PE":
            target = row["target"]
            need(
                target in targets
                and targets[target]["artifact"] == path
                and target not in binaries
                and row["source"] == ""
                and row["bytes"] > 0,
                "PAYLOAD_TARGET",
            )
            binaries.add(target)
            pe = exact_fields(row["pe"], {"machine", "imports", "delayImports", "dynamicLoad"}, "PE_ROW")
            need(pe["machine"] == a.machine and pe["dynamicLoad"] == "OBSERVED_CLOSED", "PE_CLOSURE")
            one, count = import_rows(pe["imports"], payload, path, components, pe_basenames, "PE_IMPORT")
            two, delay = import_rows(pe["delayImports"], payload, path, components, pe_basenames, "PE_DELAY_IMPORT")
            imported.update(one | two)
            edges += count + delay
            need(edges <= MAX_EDGES, "GRAPH_EDGE_CAP")
        else:
            sid = row["source"]
            need(
                sid in sources
                and row["target"] == ""
                and row["pe"] is None
                and row["component"] == sources[sid]["component"]
                and body_pin(row) == body_pin(sources[sid]),
                "PAYLOAD_SOURCE",
            )
            need(
                (row["kind"] == "NOTICE" and sources[sid]["kind"] in ("TRACKED_NOTICE", "SUPPLIER"))
                or (row["kind"] == "ASSET" and sources[sid]["kind"] != "TRACKED_NOTICE"),
                "PAYLOAD_SOURCE",
            )
            payload_sources.add(sid)
    need(binaries == set(targets), "PAYLOAD_TARGET_ROSTER")
    framework_relation(a, artifacts["frameworks"], components, imported)
    return payload, payload_sources, imported, edges


def component_relation(a, components_doc, sources, units, targets, target_sources, build, artifacts, mapped, notices):
    components = indexed(components_doc["components"], "id", valid_id, "COMPONENT_ROSTER", MAX_COMPONENTS)
    need(components, "COMPONENT_ROSTER")
    for _cid, row in components.items():
        exact_fields(
            row,
            {
                "id",
                "kind",
                "selectedLicense",
                "sourceIds",
                "unitIds",
                "payloadPaths",
                "noticeSources",
                "originEvidenceSHA256",
            },
            "COMPONENT_ROW",
        )
        kind = row["kind"]
        need(
            kind in COMPONENT_LICENSES
            and row["selectedLicense"] in COMPONENT_LICENSES[kind]
            and valid_sha(row["originEvidenceSHA256"]),
            "COMPONENT_LICENSE",
        )
        closed_list(row["sourceIds"], valid_id, "COMPONENT_SOURCE")
        closed_list(row["unitIds"], valid_id, "COMPONENT_UNIT")
        closed_list(row["payloadPaths"], valid_path, "COMPONENT_PAYLOAD")
        closed_list(row["noticeSources"], valid_path, "COMPONENT_NOTICE", 64)
    need(all(row["component"] in components for row in (*sources.values(), *units.values())), "COMPONENT_JOIN")
    payload, payload_sources, imported, pe_edges = artifact_relation(a, artifacts, sources, targets, components)
    expected_notices = {path for path, row in notices.items() if row["review"] == "SOURCE_GRANT_HISTORY_ONLY"}
    notice_sources = {sources[row["source"]]["path"] for row in payload.values() if row["kind"] == "NOTICE"}
    need(expected_notices <= notice_sources, "HISTORICAL_NOTICE_ROSTER")
    used_comp = (
        {row["component"] for row in (*sources.values(), *units.values(), *payload.values())} | imported | set(build)
    )
    need(used_comp == set(components), "COMPONENT_ROSTER")
    linked = {sources[s]["component"] for s in target_sources}
    linked.update(row["component"] for row in units.values() if row["kind"] != "IMPORT_LIBRARY")
    linked.update(row["component"] for row in payload.values() if row["kind"] != "NOTICE")
    component_edges = len(build)
    for cid, row in components.items():
        source_ids = sorted(s for s, value in sources.items() if value["component"] == cid)
        unit_ids = sorted(u for u, value in units.items() if value["component"] == cid)
        paths = sorted(p for p, value in payload.items() if value["component"] == cid)
        need(
            row["sourceIds"] == source_ids and row["unitIds"] == unit_ids and row["payloadPaths"] == paths,
            "COMPONENT_JOIN",
        )
        component_edges += len(source_ids) + len(unit_ids) + len(paths) + len(row["noticeSources"])
        need(component_edges <= MAX_EDGES, "GRAPH_EDGE_CAP")
        kind = row["kind"]
        need((cid in build) == (kind == "BUILD_ONLY"), "BUILD_TOOL_ROSTER")
        need(cid not in linked or kind not in BLOCKED_RUNTIME, "RUNTIME_COMPONENT_HOLD")
        if kind in INBOX_KINDS or kind == "BUILD_ONLY":
            need(not paths, "UNSHIPPED_COMPONENT")
        need(set(row["noticeSources"]) <= notice_sources, "COMPONENT_NOTICE")
        required = set()
        for sid in source_ids:
            source = sources[sid]
            if source["kind"] == "SUPPLIER":
                need(source["origin"] == [row["originEvidenceSHA256"]], "SUPPLIER_ORIGIN_JOIN")
            if source["kind"] != "TRACKED":
                continue
            original = mapped[source["path"]]
            required.update(original["noticeRefs"])
            if original["role"] == "PERMISSIVE_VENDOR_OR_ADAPTATION_REVIEW_REQUIRED":
                need(kind in ("PERMISSIVE_SELECTED", "COPYLEFT_OR_HISTORICAL", "UNKNOWN"), "SOURCE_COMPONENT_KIND")
            else:
                need(kind in ("OWNER_ORIGINAL", "COPYLEFT_OR_HISTORICAL", "UNKNOWN"), "SOURCE_COMPONENT_KIND")
        need(required <= set(row["noticeSources"]), "COMPONENT_NOTICE")
        if cid in linked and kind in ("PERMISSIVE_SELECTED", "SUPPLIER_RUNTIME_SHIPPED"):
            need(row["noticeSources"], "COMPONENT_NOTICE")
    need(
        set(sources)
        == target_sources | payload_sources | {s for s, row in sources.items() if row["component"] in build},
        "GRAPH_SOURCE_USE",
    )
    for target in targets.values():
        pe = payload[target["artifact"]]["pe"]
        import_edges = {
            (row["name"].casefold(), row["component"]) for key in ("imports", "delayImports") for row in pe[key]
        }
        for uid in target["units"]:
            unit = units[uid]
            if unit["kind"] == "IMPORT_LIBRARY":
                need((unit["importName"].casefold(), unit["component"]) in import_edges, "IMPORT_LIBRARY_SCOPE")
    return components, payload, linked, imported, pe_edges + component_edges


def component_closure(cid, components, sources, units, targets, payload, package, frameworks):
    component = components[cid]
    imports = []
    for row in payload.values():
        if row["kind"] == "PE":
            for key in ("imports", "delayImports"):
                imports.extend(
                    {"binary": row["path"], "lane": key, "edge": edge}
                    for edge in row["pe"][key]
                    if edge["component"] == cid
                )
    return digest(
        {
            "component": component,
            "sources": [sources[s] for s in component["sourceIds"]],
            "units": [units[u] for u in component["unitIds"]],
            "targets": [
                row
                for row in targets.values()
                if set(row["sources"]) & set(component["sourceIds"]) or set(row["units"]) & set(component["unitIds"])
            ],
            "payload": [payload[p] for p in component["payloadPaths"]],
            "imports": imports,
            "frameworks": [row for row in frameworks if row["component"] == cid],
            "package": package,
        }
    )


def required_scopes(component, linked, sources, mapped):
    kind = component["kind"]
    cid = component["id"]
    need(kind != "UNKNOWN", "RIGHTS_UNASSESSED")
    common = {"ZERO_MANDATORY_FEE_SCOPE", "PREVIOUS_GRANTS_PRESERVED"}
    if kind == "BUILD_ONLY":
        return common | {"BUILD_TOOL_USE", "NOT_SHIPPED"}
    if kind == "INBOX_SYSTEM_NOT_SHIPPED":
        return common | {"SYSTEM_API_USE", "NOT_SHIPPED"}
    if kind == "STORE_FRAMEWORK_NOT_SHIPPED":
        return common | {"STORE_FRAMEWORK_IDENTITY", "FRAMEWORK_VERSION_CLOSURE", "NOT_SHIPPED"}
    if cid not in linked:
        return common | {"NOTICE_PRESERVATION"}
    scopes = common | {"COMPILE_LINK", "DISTRIBUTE", "STORE", "NOTICE_PRESERVATION"}
    if kind == "OWNER_ORIGINAL":
        scopes.update(("OWNER_TITLE_REVIEW", "CUSTOMER_LICENSE"))
        if any(
            sources[s]["kind"] == "TRACKED"
            and mapped[sources[s]["path"]]["role"] == "UNLINKED_AUTOMATION_REVIEW_REQUIRED"
            for s in component["sourceIds"]
        ):
            scopes.add("EXTERNAL_CONTRIBUTOR_TITLE_REVIEW")
    elif kind == "PERMISSIVE_SELECTED":
        scopes.update(("SOURCE_LICENSE", "ADAPTATION_SCOPE_REVIEW"))
    elif kind == "SUPPLIER_RUNTIME_SHIPPED":
        scopes.add("SUPPLIER_REDISTRIBUTION")
    else:
        raise Hold("RIGHTS_SCOPE")
    return scopes


def rights_relation(rights, components, sources, units, targets, payload, package, frameworks, linked, mapped):
    need(
        rights["storeSalesShare"] == "OWNER_ACCEPTS_15_PERCENT_FROM_SALES_ONLY"
        and type(rights["upfrontMandatoryFee"]) is int
        and rights["upfrontMandatoryFee"] == 0
        and type(rights["paidDriverOrSigner"]) is bool
        and not rights["paidDriverOrSigner"],
        "FEE_CLEARANCE_HOLD",
    )
    rows = indexed(rights["reviews"], "component", valid_id, "RIGHTS_ROSTER", MAX_COMPONENTS)
    need(set(rows) == set(components), "RIGHTS_ROSTER")
    rights_edges = 0
    for cid, row in rows.items():
        exact_fields(row, {"component", "closureSHA256", "evidenceSHA256", "status", "fees", "scopes"}, "RIGHTS_ROW")
        need(
            row["closureSHA256"]
            == component_closure(cid, components, sources, units, targets, payload, package, frameworks)
            and valid_sha(row["evidenceSHA256"]),
            "RIGHTS_STALE_CLOSURE",
        )
        need(row["status"] == "EXTERNAL_REVIEW_RECORDED", "RIGHTS_UNASSESSED")
        need(row["fees"] == "NO_MANDATORY_FEE_EVIDENCE", "FEE_CLEARANCE_HOLD")
        scopes = closed_list(row["scopes"], valid_id, "RIGHTS_SCOPE", 32)
        need(set(scopes) == required_scopes(components[cid], linked, sources, mapped), "RIGHTS_SCOPE")
        rights_edges += len(scopes)
    need(rights_edges <= MAX_EDGES, "RIGHTS_EDGE_CAP")


def outcome(state, reason):
    return {
        "schema": "flitz-retail-artifact-evidence-result/1",
        "state": state,
        "reason": reason,
        "scope": "RELATION_ONLY_EXTERNAL_AUTHORITY_REQUIRED",
        "sourceTitle": "UNASSESSED",
        "commercialRights": "UNASSESSED",
        "feeClearance": "UNASSESSED",
        "distribution": "HOLD_UNASSESSED",
        "storeAcceptance": "UNASSESSED",
        "historicalGrantsPreserved": True,
        "invocationAuthorized": False,
        "productActivation": False,
        "signingAuthorized": False,
        "submissionAuthorized": False,
        "uploadAuthorized": False,
    }


def evaluate_retail_candidate_evidence(
    a, map_raw, result_raw, graph_raw=None, artifacts_raw=None, components_raw=None, rights_raw=None
):
    """Pure relation; external current authority and genuine evidence remain prerequisites."""
    try:
        width = approval_context(a)
        all_raw = (map_raw, result_raw, graph_raw, artifacts_raw, components_raw, rights_raw)
        need(all(v is None or type(v) is bytes for v in all_raw), "DOCUMENT_EXTENT")
        need(sum(len(v) for v in all_raw if v is not None) <= MAX_TOTAL, "DOCUMENT_EXTENT")
        mapped, notices = source_map(a, width, map_raw, result_raw)
        evidence = ((graph_raw, a.graph_pin), (artifacts_raw, a.artifacts_pin), (components_raw, a.components_pin))
        need(all((raw is None) == (expected is None) for raw, expected in evidence), "DOCUMENT_PIN")
        need(all(raw is not None for raw, _ in evidence), "ARTIFACT_UNASSESSED")
        graph = contextual(
            graph_raw, a.graph_pin, a, "flitz-retail-artifact-graph/1", {"sources", "units", "targets", "buildTools"}
        )
        artifacts = contextual(
            artifacts_raw, a.artifacts_pin, a, "flitz-retail-artifact-payload/1", {"payload", "package", "frameworks"}
        )
        component_doc = contextual(
            components_raw, a.components_pin, a, "flitz-retail-artifact-components/1", {"components"}
        )
        sources, units, targets, target_sources, build, graph_edges = graph_relation(a, width, graph, mapped, notices)
        components, payload, linked, imported, pe_edges = component_relation(
            a, component_doc, sources, units, targets, target_sources, build, artifacts, mapped, notices
        )
        need(graph_edges + pe_edges <= MAX_EDGES, "GRAPH_EDGE_CAP")
        need((rights_raw is None) == (a.rights_pin is None), "DOCUMENT_PIN")
        need(rights_raw is not None, "RIGHTS_UNASSESSED")
        rights = contextual(
            rights_raw,
            a.rights_pin,
            a,
            "flitz-retail-artifact-rights/1",
            {"reviews", "storeSalesShare", "upfrontMandatoryFee", "paidDriverOrSigner"},
        )
        rights_relation(
            rights,
            components,
            sources,
            units,
            targets,
            payload,
            artifacts["package"],
            artifacts["frameworks"],
            linked,
            mapped,
        )
        return outcome("RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED", "NO_RETAIL_AUTHORIZATION") | {
            "repository": a.repository,
            "head": a.head,
            "tree": a.tree,
            "kind": a.kind,
            "sourceRoles": len(sources),
            "linkUnits": len(units),
            "targets": len(targets),
            "payloadRoles": len(payload),
            "components": len(components),
            "runtimeComponents": len(linked),
            "importComponents": len(imported),
            "edges": graph_edges + pe_edges,
        }
    except Hold as err:
        return outcome("HOLD", err.args[0])
    except provenance.Hold:
        return outcome("HOLD", "DOCUMENT_PIN_OR_CANONICAL")
    except (TypeError, ValueError, KeyError, AttributeError, OverflowError, UnicodeError, RecursionError):
        return outcome("HOLD", "FIXED_REFUSAL")
