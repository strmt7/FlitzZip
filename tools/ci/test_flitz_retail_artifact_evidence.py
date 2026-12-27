"""Synthetic exact artifact relation controls; no real source authority or package."""

import hashlib
import json
import unittest
from copy import deepcopy
from dataclasses import replace

import flitz_retail_artifact_evidence as gate
import flitz_retail_source_map as source_map_gate

HEAD = "1" * 40
TREE = "2" * 40
PROFILE = "STAGE_A_WINDOWS_X64_CPU_WIM_DISABLED_LEXICAL"
ROLE_OWNER = "OWNER_ALTERNATIVE_GRANT_REQUIRED"
ROLE_VENDOR = "PERMISSIVE_VENDOR_OR_ADAPTATION_REVIEW_REQUIRED"
ROLE_UNLINKED = "UNLINKED_AUTOMATION_REVIEW_REQUIRED"
HISTORICAL = "SOURCE_GRANT_HISTORY_ONLY"
TEXT = "TEXT_ONLY_TERMS_REVIEW_REQUIRED"


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"


def sha(value):
    return hashlib.sha256(value.encode("ascii")).hexdigest()


def pin(value):
    raw = canonical(value)
    return len(raw), hashlib.sha256(raw).hexdigest()


def native(value):
    # Synthetic native-width ID, not a purported Git hash.
    return sha("synthetic:" + value)[:40]


def source_row(path, role, notices):
    return {
        "path": path,
        "mode": "100644",
        "bytes": len(path),
        "sha256": sha(path),
        "native": native(path),
        "role": role,
        "noticeRefs": notices,
    }


def notice_row(path, review, fixed=None):
    if fixed is None:
        fixed = (len(path), sha(path), native(path))
    extent, digest, git_id = fixed
    return {
        "path": path,
        "mode": "100644",
        "bytes": extent,
        "sha256": digest,
        "native": git_id,
        "review": review,
    }


def graph_source(sid, row, kind, component):
    return {
        "id": sid,
        "path": row["path"],
        "kind": kind,
        "mode": row["mode"],
        "bytes": row["bytes"],
        "sha256": row["sha256"],
        "native": row["native"],
        "component": component,
        "origin": [],
    }


def unit(uid, kind, path, member, import_name, component, sources):
    return {
        "id": uid,
        "kind": kind,
        "path": path,
        "member": member,
        "importName": import_name,
        "bytes": len(uid),
        "sha256": sha(uid),
        "component": component,
        "sources": sources,
    }


def component(cid, kind, selected, sources, units, payload, notices):
    return {
        "id": cid,
        "kind": kind,
        "selectedLicense": selected,
        "sourceIds": sources,
        "unitIds": units,
        "payloadPaths": payload,
        "noticeSources": notices,
        "originEvidenceSHA256": sha("origin:" + cid),
    }


def file_payload(path, kind, source, component):
    return {
        "path": path,
        "kind": kind,
        "bytes": source["bytes"],
        "sha256": source["sha256"],
        "component": component,
        "source": source["id"],
        "target": "",
        "pe": None,
    }


def pe_payload(path, target, component, imports, delay=None):
    return {
        "path": path,
        "kind": "PE",
        "bytes": 128,
        "sha256": sha(path),
        "component": component,
        "source": "",
        "target": target,
        "pe": {
            "machine": "AMD64",
            "imports": imports,
            "delayImports": [] if delay is None else delay,
            "dynamicLoad": "OBSERVED_CLOSED",
        },
    }


def base_context(a, schema):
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


def make_rights(f):
    graph = f["graph"]
    components = {row["id"]: row for row in f["components"]["components"]}
    sources = {row["id"]: row for row in graph["sources"]}
    units = {row["id"]: row for row in graph["units"]}
    payload = {row["path"]: row for row in f["artifacts"]["payload"]}
    target_rows = graph["targets"]
    package = f["artifacts"]["package"]
    common = {"ZERO_MANDATORY_FEE_SCOPE", "PREVIOUS_GRANTS_PRESERVED"}
    required = {
        "BUILDER": common | {"BUILD_TOOL_USE", "NOT_SHIPPED"},
        "HISTORY": common | {"NOTICE_PRESERVATION"},
        "OWNER": common
        | {
            "COMPILE_LINK",
            "DISTRIBUTE",
            "STORE",
            "NOTICE_PRESERVATION",
            "OWNER_TITLE_REVIEW",
            "CUSTOMER_LICENSE",
            "EXTERNAL_CONTRIBUTOR_TITLE_REVIEW",
        },
        "SYSTEM": common | {"SYSTEM_API_USE", "NOT_SHIPPED"},
        "VENDOR": common
        | {"COMPILE_LINK", "DISTRIBUTE", "STORE", "NOTICE_PRESERVATION", "SOURCE_LICENSE", "ADAPTATION_SCOPE_REVIEW"},
    }
    if not any(row["role"] == ROLE_UNLINKED for row in f["source_map"]["sourceRows"]):
        required["OWNER"].remove("EXTERNAL_CONTRIBUTOR_TITLE_REVIEW")
    if components["SYSTEM"]["kind"] == "STORE_FRAMEWORK_NOT_SHIPPED":
        required["SYSTEM"] = common | {"STORE_FRAMEWORK_IDENTITY", "FRAMEWORK_VERSION_CLOSURE", "NOT_SHIPPED"}
    reviews = []
    for cid, c in components.items():
        # Independent simple source/target incidence and import projection.
        graph_sources = [sources[s] for s in c["sourceIds"]]
        graph_units = [units[u] for u in c["unitIds"]]
        associated = []
        import_rows = []
        for target in target_rows:
            if any(s in target["sources"] for s in c["sourceIds"]) or any(u in target["units"] for u in c["unitIds"]):
                associated.append(target)
        for binary in payload.values():
            if binary["kind"] != "PE":
                continue
            for lane in ("imports", "delayImports"):
                for entry in binary["pe"][lane]:
                    if entry["component"] == cid:
                        import_rows.append({"binary": binary["path"], "lane": lane, "edge": entry})
        closure = {
            "component": c,
            "sources": graph_sources,
            "units": graph_units,
            "targets": associated,
            "payload": [payload[p] for p in c["payloadPaths"]],
            "imports": import_rows,
            "frameworks": [row for row in f["artifacts"]["frameworks"] if row["component"] == cid],
            "package": package,
        }
        reviews.append(
            {
                "component": cid,
                "closureSHA256": pin(closure)[1],
                "evidenceSHA256": sha("review:" + cid),
                "status": "EXTERNAL_REVIEW_RECORDED",
                "fees": "NO_MANDATORY_FEE_EVIDENCE",
                "scopes": sorted(required[cid]),
            }
        )
    return {
        "reviews": reviews,
        "storeSalesShare": "OWNER_ACCEPTS_15_PERCENT_FROM_SALES_ONLY",
        "upfrontMandatoryFee": 0,
        "paidDriverOrSigner": False,
    }


def typed_source_result(doc):
    """Actual current source-map evaluator on a closed synthetic native relation."""
    provenance = source_map_gate.provenance
    repo = doc["repository"]
    head, tree = doc["head"], doc["tree"]
    fmt = provenance.FORMATS[repo]
    rows = []
    for row in doc["sourceRows"] + doc["notices"]:
        rows.append(
            {key: row[key] for key in ("path", "mode", "bytes", "sha256", "native")} | {"classes": ["SYNTHETIC_SOURCE"]}
        )
    rows.sort(key=lambda row: row["path"])
    total = sum(row["bytes"] for row in rows)
    census = {
        "schema": provenance.CENSUS,
        "repository": repo,
        "format": fmt,
        "head": head,
        "ref": "refs/heads/main",
        "tree": tree,
        "treeObjects": 3,
        "trackedLeaves": len(rows),
        "uniqueBlobs": len(rows),
        "uniqueBytes": total,
        "roleBytes": total,
        "classCounts": {"SYNTHETIC_SOURCE": len(rows)},
        "rows": rows,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    census["censusSHA256"] = pin(census)[1]
    event = {
        "schema": "flitz-native-route-event/1",
        "repository": repo,
        "format": fmt,
        "head": head,
        "workflowSHA": head,
        "ref": "refs/heads/main",
        "event": "push",
        "run": "17",
        "attempt": 1,
        "public": True,
        "forced": False,
        "deleted": False,
        "created": False,
        "before": "3" * len(head),
        "after": head,
        "expectedHead": None,
    }
    relation = {
        "schema": provenance.RELATION,
        "state": "CURRENT_RECEIPT_RELATION",
        "event": event,
        "repository": repo,
        "objectFormat": fmt,
        "head": head,
        "tree": tree,
        "run": "17",
        "attempt": 1,
        "receiptSHA256": sha("receipt"),
        "censusSHA256": census["censusSHA256"],
        "leaves": len(rows),
        "nodes": 3,
        "uniqueBlobs": len(rows),
        "uniqueBytes": total,
        "children": 11,
        "sourceRoles": 5,
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }
    approved = provenance.SourceApproval(
        "SYNTHETIC", repo, fmt, head, tree, "push", "17", 1, pin(doc), pin(relation), pin(census)
    )
    map_approval = source_map_gate.RetailMapApproval(
        approved, pin(doc), tuple(row["path"] for row in doc["sourceRows"])
    )
    result = source_map_gate.evaluate(canonical(doc), map_approval, canonical(relation), canonical(census))
    if result["state"] != "SOURCE_MAP_COHERENT":
        raise AssertionError("TYPED_SOURCE_MAP_HOLD")
    return result


def fixture(*, mixed=False):
    vendor_notice = "third_party/miniz/LICENSE"
    vendor_component_notice = "third_party/miniz/COMPONENT-NOTICES.txt"
    pending_runtime_notices = (
        "third_party/zstd/COMPONENT-NOTICES-1.txt",
        "third_party/zstd/COMPONENT-NOTICES-2.txt",
        "third_party/zstd/LICENSE",
    )
    repo = "strmt7/FlitzZip"
    # Exact published boundary identities in a synthetic metadata relation;
    # neither historical nor candidate package bodies are created or asserted.
    boundary = (
        source_map_gate.provenance.MIXED_BOUNDARY_PINS[repo]
        if mixed
        else {"LICENSE": source_map_gate.provenance.LEGACY_ROOT_PINS[repo]}
    )
    historic_paths = sorted({"LICENSE", "LICENSES/Flitz-Noncommercial-1.0.txt", "LICENSING.md"} | set(boundary))
    rows = [
        source_row("resources/icon.ico", ROLE_OWNER, []),
        source_row("src/cli/main.cpp", ROLE_UNLINKED, []),
        source_row("third_party/miniz/mz.c", ROLE_VENDOR, [vendor_component_notice, vendor_notice]),
    ]
    notices = [notice_row(path, HISTORICAL, boundary.get(path)) for path in historic_paths] + [
        notice_row(path, TEXT) for path in (vendor_component_notice, vendor_notice, *pending_runtime_notices)
    ]
    notices.sort(key=lambda row: row["path"])
    source_map = {
        "schema": "flitz-retail-source-map/1",
        "repository": "strmt7/FlitzZip",
        "head": HEAD,
        "tree": TREE,
        "profile": PROFILE,
        "sourceRows": rows,
        "notices": notices,
        "pendingRuntimeNotices": list(source_map_gate.PENDING_RUNTIME_NOTICES["strmt7/FlitzZip"]),
        "closureGaps": list(source_map_gate.GAPS["strmt7/FlitzZip"]),
        "authority": deepcopy(gate.MAP_AUTHORITY),
    }
    result = typed_source_result(source_map)
    by_notice = {row["path"]: row for row in notices}
    history_roles = {
        "N_AGPL": ("LICENSE", "licenses/ROOT.txt" if mixed else "licenses/AGPL.txt"),
        "N_FLITZ": ("LICENSES/Flitz-Noncommercial-1.0.txt", "licenses/Flitz.txt"),
        "N_LICENSING": ("LICENSING.md", "licenses/LICENSING.md"),
    }
    if mixed:
        history_roles.update(
            {
                "N_CANONICAL": ("LICENSES/AGPL-3.0.txt", "licenses/AGPL-3.0.txt"),
                "N_HISTORICAL": ("LICENSES/AGPL-3.0-historical-root.txt", "licenses/AGPL-historical-root.txt"),
            }
        )
    sources = [
        *(
            graph_source(sid, by_notice[parts[0]], "TRACKED_NOTICE", "HISTORY")
            for sid, parts in sorted(history_roles.items())
        ),
        graph_source("N_MINIZ", by_notice[vendor_notice], "TRACKED_NOTICE", "VENDOR"),
        graph_source("N_MINIZ_COMPONENT", by_notice[vendor_component_notice], "TRACKED_NOTICE", "VENDOR"),
        graph_source("S_ASSET", rows[0], "TRACKED", "OWNER"),
        graph_source("S_OWNER", rows[1], "TRACKED", "OWNER"),
        graph_source("S_VENDOR", rows[2], "TRACKED", "VENDOR"),
    ]
    units = [
        unit("U_KERNEL", "IMPORT_LIBRARY", "lib/kernel32.a", "", "kernel32.dll", "SYSTEM", []),
        unit("U_OWNER", "COMPILED_OBJECT", "obj/main.o", "", "", "OWNER", ["S_OWNER"]),
        unit("U_VENDOR", "STATIC_MEMBER", "obj/libminiz.a", "mz.o", "", "VENDOR", ["S_VENDOR"]),
    ]
    graph = {
        "sources": sources,
        "units": units,
        "targets": [
            {
                "name": "ZipExe",
                "artifact": "App.exe",
                "sources": ["S_OWNER", "S_VENDOR"],
                "units": ["U_KERNEL", "U_OWNER", "U_VENDOR"],
            },
        ],
        "buildTools": ["BUILDER"],
    }
    by_source = {row["id"]: row for row in sources}
    payload = [
        pe_payload(
            "App.exe",
            "ZipExe",
            "OWNER",
            [{"name": "kernel32.dll", "kind": "INBOX", "component": "SYSTEM", "target": ""}],
        ),
        file_payload("assets/icon.ico", "ASSET", by_source["S_ASSET"], "OWNER"),
        *(file_payload(parts[1], "NOTICE", by_source[sid], "HISTORY") for sid, parts in sorted(history_roles.items())),
        file_payload("licenses/miniz.txt", "NOTICE", by_source["N_MINIZ"], "VENDOR"),
        file_payload("licenses/miniz-component.txt", "NOTICE", by_source["N_MINIZ_COMPONENT"], "VENDOR"),
    ]
    payload.sort(key=lambda row: row["path"])
    artifacts = {
        "payload": payload,
        "frameworks": [],
        "package": {
            "format": "MSIX_CANDIDATE",
            "bytes": 1024,
            "sha256": sha("test-package"),
            "members": [row["path"] for row in payload],
            "signed": False,
            "installed": False,
        },
    }
    components = {
        "components": [
            component("BUILDER", "BUILD_ONLY", "BUILD_TOOL_TERMS_REVIEW", [], [], [], []),
            component(
                "HISTORY",
                "COPYLEFT_OR_HISTORICAL",
                "HISTORICAL_GRANT_ONLY",
                sorted(history_roles),
                [],
                sorted(parts[1] for parts in history_roles.values()),
                historic_paths,
            ),
            component(
                "OWNER",
                "OWNER_ORIGINAL",
                "OWNER_ALTERNATIVE_REVIEW",
                ["S_ASSET", "S_OWNER"],
                ["U_OWNER"],
                ["App.exe", "assets/icon.ico"],
                historic_paths,
            ),
            component("SYSTEM", "INBOX_SYSTEM_NOT_SHIPPED", "OS_API_EVIDENCE", [], ["U_KERNEL"], [], []),
            component(
                "VENDOR",
                "PERMISSIVE_SELECTED",
                "MIT",
                ["N_MINIZ", "N_MINIZ_COMPONENT", "S_VENDOR"],
                ["U_VENDOR"],
                ["licenses/miniz-component.txt", "licenses/miniz.txt"],
                [vendor_component_notice, vendor_notice],
            ),
        ]
    }
    f = {
        "source_map": source_map,
        "source_result": result,
        "graph": graph,
        "artifacts": artifacts,
        "components": components,
        "targets": ("ZipExe",),
        "payload": tuple(row["path"] for row in payload),
    }
    f["rights"] = make_rights(f)
    return f


def ram_fixture(*, mixed=False):
    """SHA256 native metadata and exact old/new RAM boundary, never real binaries."""
    repo = "strmt7/FlitzRAM"
    provenance = source_map_gate.provenance
    boundary = provenance.MIXED_BOUNDARY_PINS[repo] if mixed else provenance.RAM_LEGACY_PINS
    head, tree = "1" * 64, "2" * 64
    exact = {"LICENSE", "LICENSES/AGPL-3.0.txt"} | set(boundary)
    historic_paths = sorted(exact | {"LICENSING.md"})
    rows = [source_row("src/codec.cpp", ROLE_OWNER, [])]
    rows[0]["native"] = sha("synthetic:src/codec.cpp")
    notices = [notice_row(path, HISTORICAL, boundary.get(path)) for path in historic_paths]
    item(notices, "path", "LICENSING.md")["native"] = sha("synthetic:LICENSING.md")
    source_map = {
        "schema": "flitz-retail-source-map/1",
        "repository": repo,
        "head": head,
        "tree": tree,
        "profile": source_map_gate.PROFILE[repo],
        "sourceRows": rows,
        "notices": notices,
        "pendingRuntimeNotices": [],
        "closureGaps": list(source_map_gate.GAPS[repo]),
        "authority": deepcopy(gate.MAP_AUTHORITY),
    }
    source_result = typed_source_result(source_map)
    history_ids = [f"N_{i}" for i in range(len(notices))]
    history_payload = [f"licenses/notice-{i}.txt" for i in range(len(notices))]
    sources = [
        graph_source(sid, row, "TRACKED_NOTICE", "HISTORY") for sid, row in zip(history_ids, notices, strict=True)
    ]
    sources.append(graph_source("S_OWNER", rows[0], "TRACKED", "OWNER"))
    units = [
        unit("U_KERNEL", "IMPORT_LIBRARY", "lib/kernel32.a", "", "kernel32.dll", "SYSTEM", []),
        unit("U_OWNER", "COMPILED_OBJECT", "obj/main.o", "", "", "OWNER", ["S_OWNER"]),
    ]
    graph = {
        "sources": sources,
        "units": units,
        "targets": [
            {
                "name": "RamExe",
                "artifact": "App.exe",
                "sources": ["S_OWNER"],
                "units": ["U_KERNEL", "U_OWNER"],
            },
        ],
        "buildTools": ["BUILDER"],
    }
    payload = [
        pe_payload(
            "App.exe",
            "RamExe",
            "OWNER",
            [{"name": "kernel32.dll", "kind": "INBOX", "component": "SYSTEM", "target": ""}],
        ),
        *(
            file_payload(path, "NOTICE", source, "HISTORY")
            for path, source in zip(history_payload, sources[:-1], strict=True)
        ),
    ]
    artifacts = {
        "payload": payload,
        "frameworks": [],
        "package": {
            "format": "MSIX_CANDIDATE",
            "bytes": 1024,
            "sha256": sha("synthetic-ram-package"),
            "members": [row["path"] for row in payload],
            "signed": False,
            "installed": False,
        },
    }
    components = {
        "components": [
            component("BUILDER", "BUILD_ONLY", "BUILD_TOOL_TERMS_REVIEW", [], [], [], []),
            component(
                "HISTORY",
                "COPYLEFT_OR_HISTORICAL",
                "HISTORICAL_GRANT_ONLY",
                history_ids,
                [],
                history_payload,
                historic_paths,
            ),
            component(
                "OWNER",
                "OWNER_ORIGINAL",
                "OWNER_ALTERNATIVE_REVIEW",
                ["S_OWNER"],
                ["U_OWNER"],
                ["App.exe"],
                historic_paths,
            ),
            component("SYSTEM", "INBOX_SYSTEM_NOT_SHIPPED", "OS_API_EVIDENCE", [], ["U_KERNEL"], [], []),
        ]
    }
    f = {
        "source_map": source_map,
        "source_result": source_result,
        "graph": graph,
        "artifacts": artifacts,
        "components": components,
        "targets": ("RamExe",),
        "payload": tuple(row["path"] for row in payload),
    }
    f["rights"] = make_rights(f)
    return f


def binding(f, rights=True, source_only=False, refresh_rights=False):
    source_map = f["source_map"]
    repo = source_map["repository"]
    a = gate.ArtifactApproval(
        "SYNTHETIC",
        repo,
        source_map_gate.provenance.FORMATS[repo],
        source_map["head"],
        source_map["tree"],
        "push",
        "17",
        1,
        source_map["profile"],
        "AMD64",
        f["targets"],
        f["payload"],
        pin(f["source_map"]),
        pin(f["source_result"]),
    )
    raw_map = canonical(f["source_map"])
    raw_result = canonical(f["source_result"])
    if source_only:
        return a, (raw_map, raw_result)
    graph = base_context(a, "flitz-retail-artifact-graph/1") | f["graph"]
    artifacts = base_context(a, "flitz-retail-artifact-payload/1") | f["artifacts"]
    components = base_context(a, "flitz-retail-artifact-components/1") | f["components"]
    if refresh_rights:
        f["rights"] = make_rights(f)
    review = base_context(a, "flitz-retail-artifact-rights/1") | f["rights"] if rights else None
    a = replace(
        a,
        graph_pin=pin(graph),
        artifacts_pin=pin(artifacts),
        components_pin=pin(components),
        rights_pin=pin(review) if rights else None,
    )
    return a, (
        raw_map,
        raw_result,
        canonical(graph),
        canonical(artifacts),
        canonical(components),
        canonical(review) if rights else None,
    )


def evaluate(f, **kwargs):
    a, args = binding(f, **kwargs)
    return gate.evaluate_retail_candidate_evidence(a, *args)


def item(rows, key, value):
    return next(row for row in rows if row[key] == value)


def sync_payload(f):
    f["artifacts"]["payload"].sort(key=lambda row: row["path"])
    f["payload"] = tuple(row["path"] for row in f["artifacts"]["payload"])
    f["artifacts"]["package"]["members"] = list(f["payload"])


class RetailArtifactEvidence(unittest.TestCase):
    def assert_hold(self, result, reason):
        self.assertEqual((result["state"], result["reason"]), ("HOLD", reason))
        self.assertFalse(result["submissionAuthorized"])
        self.assertFalse(result["productActivation"])

    def test_exact_complete_synthetic_relation_not_authorization(self):
        result = evaluate(fixture())
        self.assertEqual(result["state"], "RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED")
        self.assertEqual(
            (result["sourceTitle"], result["commercialRights"], result["feeClearance"], result["distribution"]),
            ("UNASSESSED", "UNASSESSED", "UNASSESSED", "HOLD_UNASSESSED"),
        )
        self.assertEqual(
            (result["targets"], result["linkUnits"], result["payloadRoles"], result["components"]), (1, 3, 7, 5)
        )
        for field in (
            "invocationAuthorized",
            "productActivation",
            "signingAuthorized",
            "submissionAuthorized",
            "uploadAuthorized",
        ):
            self.assertIs(result[field], False)

    def test_exact_mixed_boundary_and_omission_refusals(self):
        f = fixture(mixed=True)
        result = evaluate(f)
        self.assertEqual(result["state"], "RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED")
        self.assertEqual(result["payloadRoles"], 9)
        self.assertEqual(result["sourceTitle"], "UNASSESSED")
        self.assertFalse(result["submissionAuthorized"])
        for archive in ("LICENSES/AGPL-3.0.txt", "LICENSES/AGPL-3.0-historical-root.txt"):
            # A caller can make a synthetic result internally consistent after
            # dropping a notice. Independent boundary checking must still HOLD.
            f = fixture(mixed=True)
            f["source_map"]["notices"] = [row for row in f["source_map"]["notices"] if row["path"] != archive]
            f["source_result"]["noticeRoles"] -= 1
            f["source_result"]["mapSHA256"] = pin(f["source_map"])[1]
            self.assert_hold(evaluate(f, source_only=True), "SOURCE_MAP_NOTICE_BOUNDARY")
            f = fixture(mixed=True)
            item(f["source_map"]["notices"], "path", archive)["review"] = TEXT
            f["source_result"]["mapSHA256"] = pin(f["source_map"])[1]
            self.assert_hold(evaluate(f, source_only=True), "SOURCE_MAP_NOTICE_BOUNDARY")
            f = fixture(mixed=True)
            item(f["source_map"]["notices"], "path", archive)["sha256"] = sha("wrong")
            f["source_result"]["mapSHA256"] = pin(f["source_map"])[1]
            self.assert_hold(evaluate(f, source_only=True), "SOURCE_MAP_NOTICE_BOUNDARY")
        f = fixture()
        item(f["source_map"]["notices"], "path", "LICENSE")["sha256"] = sha("wrong")
        f["source_result"]["mapSHA256"] = pin(f["source_map"])[1]
        self.assert_hold(evaluate(f, source_only=True), "SOURCE_MAP_NOTICE_BOUNDARY")

    def test_exact_ram_legacy_and_mixed_boundary(self):
        for mixed, payload_count in ((False, 4), (True, 5)):
            with self.subTest(mixed=mixed):
                f = ram_fixture(mixed=mixed)
                result = evaluate(f)
                self.assertEqual(result["state"], "RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED")
                self.assertEqual(result["payloadRoles"], payload_count)
                self.assertEqual(result["sourceTitle"], "UNASSESSED")
                self.assertFalse(result["submissionAuthorized"])
                paths = ["LICENSES/AGPL-3.0.txt"]
                if mixed:
                    paths.append("LICENSES/Flitz-Noncommercial-1.0.txt")
                for path in paths:
                    missing = ram_fixture(mixed=mixed)
                    missing["source_map"]["notices"] = [
                        row for row in missing["source_map"]["notices"] if row["path"] != path
                    ]
                    missing["source_result"]["noticeRoles"] -= 1
                    missing["source_result"]["mapSHA256"] = pin(missing["source_map"])[1]
                    self.assert_hold(evaluate(missing, source_only=True), "SOURCE_MAP_NOTICE_BOUNDARY")

    def test_exact_component_and_pending_runtime_notice_roster(self):
        for path, refs in (
            (
                "third_party/lz4/lib/lz4.c",
                ("third_party/lz4/COMPONENT-NOTICES.txt", "third_party/lz4/LICENSE"),
            ),
            (
                "third_party/zstd/lib/common/entropy_common.c",
                (
                    "third_party/zstd/COMPONENT-NOTICES-1.txt",
                    "third_party/zstd/COMPONENT-NOTICES-2.txt",
                    "third_party/zstd/LICENSE",
                ),
            ),
        ):
            f = fixture(mixed=True)
            mapping = f["source_map"]
            mapping["sourceRows"].append(source_row(path, ROLE_VENDOR, list(refs)))
            mapping["sourceRows"].sort(key=lambda row: row["path"])
            known = {row["path"] for row in mapping["notices"]}
            mapping["notices"].extend(notice_row(ref, TEXT) for ref in refs if ref not in known)
            mapping["notices"].sort(key=lambda row: row["path"])
            f["source_result"] = typed_source_result(mapping)
            self.assert_hold(evaluate(f, source_only=True), "ARTIFACT_UNASSESSED")
            # A complete-looking caller receipt cannot hide a selected source notice.
            item(mapping["sourceRows"], "path", path)["noticeRefs"].remove(refs[0])
            f["source_result"]["mapSHA256"] = pin(mapping)[1]
            self.assert_hold(evaluate(f, source_only=True), "SOURCE_MAP_ROLE")
        for path in (
            "third_party/zstd/COMPONENT-NOTICES-1.txt",
            "third_party/zstd/COMPONENT-NOTICES-2.txt",
            "third_party/zstd/LICENSE",
        ):
            f = fixture(mixed=True)
            mapping = f["source_map"]
            mapping["pendingRuntimeNotices"].remove(path)
            mapping["notices"] = [row for row in mapping["notices"] if row["path"] != path]
            f["source_result"]["noticeRoles"] -= 1
            f["source_result"]["mapSHA256"] = pin(mapping)[1]
            self.assert_hold(evaluate(f, source_only=True), "SOURCE_MAP_NOTICE_ROSTER")

    def test_source_only_never_product(self):
        self.assert_hold(evaluate(fixture(), source_only=True), "ARTIFACT_UNASSESSED")

    def test_wrong_external_pin_refused(self):
        a, args = binding(fixture())
        self.assert_hold(
            gate.evaluate_retail_candidate_evidence(replace(a, graph_pin=(1, sha("wrong"))), *args),
            "DOCUMENT_PIN_OR_CANONICAL",
        )

    def test_source_result_authority_no_upgrade(self):
        for field, value in (("ownerTitle", "APPROVED"), ("historicalGrantsPreserved", 1), ("productActivation", 1)):
            f = fixture()
            f["source_result"][field] = value
            self.assert_hold(evaluate(f), "SOURCE_RESULT_AUTHORITY")
        f = fixture()
        f["source_result"]["roleCounts"][ROLE_OWNER] = True
        self.assert_hold(evaluate(f), "SOURCE_RESULT_COUNTS")

    def test_route_extended_result_is_not_base_source_receipt(self):
        f = fixture()
        f["source_result"]["routeState"] = "SOURCE_POLICY_ONLY_UNASSESSED"
        self.assert_hold(evaluate(f), "SOURCE_RESULT")

    def test_wrong_current_tracked_source_pin(self):
        f = fixture()
        item(f["graph"]["sources"], "id", "S_OWNER")["sha256"] = sha("other")
        self.assert_hold(evaluate(f), "GRAPH_TRACKED_PIN")

    def test_missing_target_and_link_unit(self):
        f = fixture()
        f["graph"]["targets"] = []
        self.assert_hold(evaluate(f), "TARGET_ROSTER")
        f = fixture()
        f["graph"]["targets"][0]["units"].remove("U_VENDOR")
        self.assert_hold(evaluate(f), "TARGET_LINK_ROSTER")

    def test_generated_origin_required_and_consistent_synthetic(self):
        f = fixture()
        gen = {
            "id": "S_GENERATED",
            "path": "generated/header.hpp",
            "kind": "GENERATED",
            "mode": "GENERATED",
            "bytes": 4,
            "sha256": sha("gen"),
            "native": "",
            "component": "OWNER",
            "origin": ["unknown/path"],
        }
        f["graph"]["sources"].append(gen)
        f["graph"]["sources"].sort(key=lambda row: row["id"])
        f["graph"]["targets"][0]["sources"].append("S_GENERATED")
        f["graph"]["targets"][0]["sources"].sort()
        item(f["graph"]["units"], "id", "U_OWNER")["sources"] = ["S_GENERATED", "S_OWNER"]
        item(f["components"]["components"], "id", "OWNER")["sourceIds"] = ["S_ASSET", "S_GENERATED", "S_OWNER"]
        self.assert_hold(evaluate(f), "GENERATED_ORIGIN")
        gen["origin"] = ["src/cli/main.cpp"]
        result = evaluate(f, refresh_rights=True)
        self.assertEqual(result["state"], "RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED")

    def test_static_member_alias_refused(self):
        f = fixture()
        new = deepcopy(item(f["graph"]["units"], "id", "U_VENDOR"))
        new["id"] = "U_VENDOR2"
        new["member"] = "MZ.o"
        f["graph"]["units"].append(new)
        f["graph"]["targets"][0]["units"].append("U_VENDOR2")
        self.assert_hold(evaluate(f), "LINK_UNIT_ALIAS")

    def test_same_named_inbox_binary_copy_refused(self):
        f = fixture()
        item(f["artifacts"]["payload"], "path", "App.exe")["path"] = "kernel32.dll"
        f["graph"]["targets"][0]["artifact"] = "kernel32.dll"
        item(f["components"]["components"], "id", "OWNER")["payloadPaths"] = ["assets/icon.ico", "kernel32.dll"]
        sync_payload(f)
        self.assert_hold(evaluate(f), "PE_IMPORT")

    def test_package_unassessed_and_extra_member(self):
        f = fixture()
        f["artifacts"]["package"] = None
        self.assert_hold(evaluate(f), "PACKAGE_UNASSESSED")
        f = fixture()
        f["artifacts"]["package"]["members"].append("hidden.exe")
        self.assert_hold(evaluate(f), "PACKAGE_ROW")

    def test_build_only_asset_copy_refused(self):
        f = fixture()
        item(f["graph"]["sources"], "id", "S_ASSET")["component"] = "BUILDER"
        item(f["artifacts"]["payload"], "path", "assets/icon.ico")["component"] = "BUILDER"
        owner = item(f["components"]["components"], "id", "OWNER")
        owner["sourceIds"].remove("S_ASSET")
        owner["payloadPaths"].remove("assets/icon.ico")
        tool = item(f["components"]["components"], "id", "BUILDER")
        tool["sourceIds"] = ["S_ASSET"]
        tool["payloadPaths"] = ["assets/icon.ico"]
        self.assert_hold(evaluate(f), "RUNTIME_COMPONENT_HOLD")

    def test_notice_required_and_exact_bytes(self):
        f = fixture()
        f["artifacts"]["payload"] = [r for r in f["artifacts"]["payload"] if r["path"] != "licenses/miniz.txt"]
        item(f["components"]["components"], "id", "VENDOR")["payloadPaths"].remove("licenses/miniz.txt")
        sync_payload(f)
        self.assert_hold(evaluate(f), "COMPONENT_NOTICE")
        f = fixture()
        item(f["artifacts"]["payload"], "path", "licenses/miniz.txt")["sha256"] = sha("altered")
        self.assert_hold(evaluate(f), "PAYLOAD_SOURCE")
        f = fixture()
        f["artifacts"]["payload"] = [r for r in f["artifacts"]["payload"] if r["path"] != "licenses/AGPL.txt"]
        item(f["components"]["components"], "id", "HISTORY")["payloadPaths"].remove("licenses/AGPL.txt")
        sync_payload(f)
        self.assert_hold(evaluate(f), "HISTORICAL_NOTICE_ROSTER")

    def test_rights_missing_stale_and_contributor_scope(self):
        self.assert_hold(evaluate(fixture(), rights=False), "RIGHTS_UNASSESSED")
        f = fixture()
        item(f["rights"]["reviews"], "component", "OWNER")["closureSHA256"] = sha("stale")
        self.assert_hold(evaluate(f), "RIGHTS_STALE_CLOSURE")
        f = fixture()
        item(f["rights"]["reviews"], "component", "OWNER")["scopes"].remove("EXTERNAL_CONTRIBUTOR_TITLE_REVIEW")
        self.assert_hold(evaluate(f), "RIGHTS_SCOPE")

    def test_fee_and_unknown_rights_hold(self):
        f = fixture()
        f["rights"]["upfrontMandatoryFee"] = 1
        self.assert_hold(evaluate(f), "FEE_CLEARANCE_HOLD")
        f = fixture()
        item(f["rights"]["reviews"], "component", "VENDOR")["fees"] = "UNASSESSED"
        self.assert_hold(evaluate(f), "FEE_CLEARANCE_HOLD")
        f = fixture()
        item(f["rights"]["reviews"], "component", "OWNER")["status"] = "UNASSESSED"
        self.assert_hold(evaluate(f), "RIGHTS_UNASSESSED")

    def test_copyleft_runtime_and_unobserved_dynamic_hold(self):
        f = fixture()
        vendor = item(f["components"]["components"], "id", "VENDOR")
        vendor["kind"] = "COPYLEFT_OR_HISTORICAL"
        vendor["selectedLicense"] = "HISTORICAL_GRANT_ONLY"
        self.assert_hold(evaluate(f), "RUNTIME_COMPONENT_HOLD")
        f = fixture()
        item(f["artifacts"]["payload"], "path", "App.exe")["pe"]["dynamicLoad"] = "UNASSESSED"
        self.assert_hold(evaluate(f), "PE_CLOSURE")

    def test_import_library_must_match_actual_pe_edge(self):
        f = fixture()
        item(f["artifacts"]["payload"], "path", "App.exe")["pe"]["imports"] = []
        self.assert_hold(evaluate(f), "IMPORT_LIBRARY_SCOPE")

    def test_app_local_delay_import_closed_synthetic(self):
        f = fixture()
        target = {"name": "LibCodec", "artifact": "codec.dll", "sources": ["S_VENDOR"], "units": ["U_VENDOR"]}
        f["graph"]["targets"].insert(0, target)
        f["targets"] = ("LibCodec", "ZipExe")
        f["graph"]["units"].append(unit("U_CODEC", "IMPORT_LIBRARY", "obj/codec.dll.a", "", "codec.dll", "VENDOR", []))
        f["graph"]["units"].sort(key=lambda row: row["id"])
        item(f["graph"]["targets"], "name", "ZipExe")["units"].insert(0, "U_CODEC")
        exe = item(f["artifacts"]["payload"], "path", "App.exe")
        exe["pe"]["delayImports"] = [
            {"name": "codec.dll", "kind": "APP_LOCAL", "component": "VENDOR", "target": "codec.dll"}
        ]
        f["artifacts"]["payload"].append(pe_payload("codec.dll", "LibCodec", "VENDOR", []))
        vendor = item(f["components"]["components"], "id", "VENDOR")
        vendor["unitIds"].insert(0, "U_CODEC")
        vendor["payloadPaths"].insert(0, "codec.dll")
        sync_payload(f)
        result = evaluate(f, refresh_rights=True)
        self.assertEqual(result["state"], "RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED")
        f["artifacts"]["payload"][0]["pe"]["delayImports"][0]["target"] = "unknown.dll"
        self.assert_hold(evaluate(f), "PE_DELAY_IMPORT")

    def test_framework_package_vs_contained_crt_separate(self):
        f = fixture()
        runtime = item(f["components"]["components"], "id", "SYSTEM")
        runtime["kind"] = "STORE_FRAMEWORK_NOT_SHIPPED"
        runtime["selectedLicense"] = "STORE_FRAMEWORK_TERMS_REVIEW"
        item(f["graph"]["units"], "id", "U_KERNEL")["importName"] = "vcruntime140.dll"
        exe = item(f["artifacts"]["payload"], "path", "App.exe")
        exe["pe"]["imports"] = [
            {"name": "vcruntime140.dll", "kind": "STORE_FRAMEWORK", "component": "SYSTEM", "target": ""}
        ]
        self.assert_hold(evaluate(f), "FRAMEWORK_ROSTER")
        framework = {
            "component": "SYSTEM",
            "name": "Microsoft.VCLibs.140.00.UWPDesktop",
            "machine": "AMD64",
            "sdkManifestSHA256": sha("manifest"),
            "frameworkPackageSHA256": sha("framework"),
            "publisherEvidenceSHA256": sha("publisher"),
            "sdkMinimumVersion": [14, 0, 33728, 0],
            "packageDependencyMinimumVersion": [14, 0, 33728, 0],
            "frameworkPackageVersion": [14, 0, 33728, 0],
            "containedCRTVersion": [14, 40, 33810, 0],
            "compiledToolsetVersion": [14, 52, 37025, 0],
            "delivery": "STORE_FRAMEWORK_NOT_BUNDLED",
        }
        f["artifacts"]["frameworks"] = [framework]
        self.assert_hold(evaluate(f), "FRAMEWORK_CRT_VERSION_HOLD")
        framework["containedCRTVersion"] = [14, 52, 37025, 0]
        framework["packageDependencyMinimumVersion"] = [14, 0, 1, 0]
        self.assert_hold(evaluate(f), "FRAMEWORK_PACKAGE_VERSION")
        framework["packageDependencyMinimumVersion"] = [14, 0, 33728, 0]
        result = evaluate(f, refresh_rights=True)
        self.assertEqual(result["state"], "RELATION_COHERENT_EXTERNAL_AUTHORITY_REQUIRED")
        self.assertEqual(result["storeAcceptance"], "UNASSESSED")

    def test_package_path_case_alias_refused(self):
        f = fixture()
        f["payload"] = tuple(sorted((*f["payload"], "app.exe")))
        self.assert_hold(evaluate(f), "APPROVAL_PAYLOAD")


if __name__ == "__main__":
    unittest.main()
