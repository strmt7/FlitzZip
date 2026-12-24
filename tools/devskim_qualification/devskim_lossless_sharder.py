"""Lossless bounded DevSkim SARIF shard construction; no upload or filesystem access.

This profile admits only the pinned single-run producer's closed, independently
reviewed static rule/template and public source-location shapes. The report
cannot certify its own messages or path authority. A hold returns no shards.
The existing complete legacy analysis and raw custody are outside this module.
"""

from __future__ import annotations

import gzip
import hashlib
import json
import re
from collections import Counter
from dataclasses import dataclass
from urllib.parse import quote

CATEGORY_PREFIX = "devskim-lossless-v1-"
SHARD_COUNT = 8
MAX_REPORT_BYTES = 64 * 1024 * 1024
MAX_SHARD_BYTES = 16 * 1024 * 1024
MAX_COMPRESSED_SHARD_BYTES = 8_000_000
MAX_RESULTS = 25_000
MAX_SHARD_RESULTS = 4500
MAX_RULES = 2048
MAX_SOURCES = 25_000
MAX_NODES = 1_000_000
MAX_DEPTH = 128
SCHEMA_URI = "https://json.schemastore.org/sarif-2.1.0.json"


class Held(ValueError):
    """Fixed value-free failure; never interpolate report content."""


def need(ok: bool, label: str) -> None:
    if not ok:
        raise Held(label)


def digest(payload: bytes) -> str:
    return hashlib.sha256(payload).hexdigest()


def canonical(value: object) -> bytes:
    try:
        return json.dumps(value, ensure_ascii=True, sort_keys=True, allow_nan=False, separators=(",", ":")).encode(
            "ascii"
        )
    except (ValueError, TypeError, RecursionError, OverflowError):
        raise Held("canonical-json") from None


def unique_fields(pairs):
    result = {}
    for key, value in pairs:
        need(key not in result, "duplicate-json-field")
        result[key] = value
    return result


def reject_fractional_number(_value: str):
    # This pinned writer's admitted shape has only integers and static text.
    # Do not let binary-float rounding change arbitrary JSON number semantics.
    raise Held("noninteger-json-number")


def reject_constant(_value: str):
    raise Held("nonfinite-json-number")


def decode_report(payload: bytes) -> dict:
    need(type(payload) is bytes and 0 < len(payload) <= MAX_REPORT_BYTES, "report-byte-budget")
    try:
        report = json.loads(
            payload.decode("utf-8", "strict"),
            object_pairs_hook=unique_fields,
            parse_constant=reject_constant,
            parse_float=reject_fractional_number,
        )
    except Held:
        raise
    except (UnicodeError, ValueError, RecursionError, OverflowError):
        raise Held("invalid-report-json") from None
    pending = [(report, 0)]
    visited = 0
    while pending:
        value, depth = pending.pop()
        visited += 1
        need(visited <= MAX_NODES and depth <= MAX_DEPTH, "report-structure-budget")
        if type(value) is dict:
            need(len(value) <= MAX_NODES - visited - len(pending), "report-structure-budget")
            pending.extend((child, depth + 1) for child in value.values())
        elif type(value) is list:
            need(len(value) <= MAX_NODES - visited - len(pending), "report-structure-budget")
            pending.extend((child, depth + 1) for child in value)
    need(type(report) is dict, "report-envelope")
    return report


def fields(value: object, required: set[str], permitted: set[str], label: str) -> dict:
    need(type(value) is dict and required <= set(value) <= permitted, label)
    return value


def hash_pin(value: object, native: bool = False) -> bool:
    if type(value) is not str:
        return False
    return re.fullmatch(r"[a-f0-9]{40}|[a-f0-9]{64}" if native else r"[a-f0-9]{64}", value) is not None


def rule_id(value: object) -> bool:
    return type(value) is str and re.fullmatch(r"DS[0-9]{6}", value) is not None


def uri_for_path(path: str) -> str:
    need(type(path) is str and 0 < len(path) <= 2048, "source-path")
    try:
        encoded = path.encode("utf-8", "strict")
    except UnicodeError:
        raise Held("source-path") from None
    need(
        len(encoded) <= 4096
        and not any(ord(ch) < 32 or ord(ch) == 127 for ch in path)
        and not any(ch in path for ch in ("\\", ":", "?", "#"))
        and all(part not in ("", ".", "..") for part in path.split("/")),
        "source-path",
    )
    return quote(path, safe="/-._~", encoding="utf-8", errors="strict")


@dataclass(frozen=True)
class SourcePermit:
    # Produced independently from the exact selected public regular source
    # roster and its scanner-compatible text extent. A path from SARIF alone
    # must never populate this policy.
    path: str
    uri: str
    blob: str
    max_line: int
    max_column: int
    char_limit: int
    languages: tuple[str, ...]


@dataclass(frozen=True)
class RulePermit:
    # Independent reviewed static producer descriptor and exact result
    # template (message, level, properties); not learned from the report.
    identity: str
    descriptor_sha256: str
    result_template_sha256: str
    # Finite alternatives independently pinned from the same immutable rule source.
    # Never populated by inspecting a report. Primary pin behavior is unchanged.
    descriptor_alternates: tuple[str, ...] = ()
    template_alternates: tuple[str, ...] = ()


@dataclass(frozen=True)
class FingerprintPermit:
    # Only an independently checked fingerprint from the exact selected public
    # source may be retained when one exists. The pinned writer emits none.
    uri: str
    identity: str
    line: int
    value: str


@dataclass(frozen=True)
class Profile:
    repository: str
    revision: str
    driver_header_sha256: str
    provenance_sha256: str
    rules: tuple[RulePermit, ...]
    sources: tuple[SourcePermit, ...]
    fingerprints: tuple[FingerprintPermit, ...] = ()


@dataclass(frozen=True)
class Shard:
    category: str
    payload: bytes
    findings: int
    compressed_bytes: int


@dataclass(frozen=True)
class Partition:
    shards: tuple[Shard, ...]
    receipt: dict


def positive_int(value: object, maximum: int, allow_zero: bool = False) -> bool:
    return type(value) is int and (0 if allow_zero else 1) <= value <= maximum


def valid_alternates(primary: str, values: tuple[str, ...], limit: int) -> bool:
    return (
        type(values) is tuple
        and len(values) <= limit
        and all(hash_pin(value) and value != primary for value in values)
        and tuple(sorted(set(values))) == values
    )


def admit_profile(profile: Profile) -> tuple[dict, dict, dict]:
    need(
        type(profile) is Profile
        and type(profile.repository) is str
        and re.fullmatch(
            r"https://github[.]com/[A-Za-z0-9][A-Za-z0-9_.-]{0,99}/[A-Za-z0-9][A-Za-z0-9_.-]{0,99}", profile.repository
        )
        is not None
        and hash_pin(profile.revision, native=True)
        and profile.revision != "0" * len(profile.revision)
        and hash_pin(profile.driver_header_sha256)
        and hash_pin(profile.provenance_sha256)
        and type(profile.rules) is tuple
        and len(profile.rules) <= MAX_RULES
        and type(profile.sources) is tuple
        and len(profile.sources) <= MAX_SOURCES
        and type(profile.fingerprints) is tuple
        and len(profile.fingerprints) <= MAX_RESULTS,
        "unqualified-independent-profile",
    )
    rules = {}
    for row in profile.rules:
        need(
            type(row) is RulePermit
            and rule_id(row.identity)
            and hash_pin(row.descriptor_sha256)
            and hash_pin(row.result_template_sha256)
            and row.identity not in rules
            and valid_alternates(row.descriptor_sha256, row.descriptor_alternates, 1)
            and valid_alternates(row.result_template_sha256, row.template_alternates, 23),
            "rule-permit",
        )
        rules[row.identity] = row
    paths = {}
    for row in profile.sources:
        need(
            type(row) is SourcePermit
            and type(row.uri) is str
            and uri_for_path(row.path) == row.uri
            and row.uri not in paths
            and hash_pin(row.blob, native=True)
            and row.blob != "0" * len(row.blob)
            and positive_int(row.max_line, 100_000_000)
            and positive_int(row.max_column, 100_000_000)
            and positive_int(row.char_limit, 1_000_000_000, allow_zero=True)
            and type(row.languages) is tuple
            and 0 < len(row.languages) <= 16,
            "source-permit",
        )
        need(
            all(
                type(lang) is str and 0 < len(lang) <= 64 and not any(ord(ch) < 32 or ord(ch) == 127 for ch in lang)
                for lang in row.languages
            )
            and len(set(row.languages)) == len(row.languages),
            "source-language-permit",
        )
        paths[row.uri] = row
    fingerprints = {}
    for entry in profile.fingerprints:
        need(
            type(entry) is FingerprintPermit
            and type(entry.uri) is str
            and entry.uri in paths
            and rule_id(entry.identity)
            and entry.identity in rules
            and positive_int(entry.line, paths[entry.uri].max_line)
            and type(entry.value) is str
            and re.fullmatch(r"[a-f0-9]{1,16}:[1-9][0-9]{0,8}", entry.value) is not None,
            "independent-fingerprint-permit",
        )
        key = (entry.uri, entry.identity, entry.line)
        need(key not in fingerprints, "duplicate-fingerprint-permit")
        fingerprints[key] = entry.value
    return rules, paths, fingerprints


def category_for(path: str, identity: str) -> int:
    # Stable across line movement and reordered findings, independent of
    # scanner-provided fingerprints. A new scheme requires explicit migration.
    need(rule_id(identity), "result-rule")
    uri_for_path(path)
    return (
        hashlib.sha256(b"FlitzDevSkimShardV1\0" + path.encode("utf-8") + b"\0" + identity.encode("ascii")).digest()[0]
        % SHARD_COUNT
    )


def region_admitted(region: dict, source: SourcePermit) -> None:
    fields(
        region,
        {"startLine", "sourceLanguage"},
        {"startLine", "startColumn", "endLine", "endColumn", "charOffset", "charLength", "sourceLanguage"},
        "region-closed-shape",
    )
    need(type(region["sourceLanguage"]) is str and region["sourceLanguage"] in source.languages, "region-language")
    first = region["startLine"]
    last = region.get("endLine", first)
    need(positive_int(first, source.max_line) and positive_int(last, source.max_line) and last >= first, "region-line")
    start = region.get("startColumn", 1)
    end = region.get("endColumn", start)
    need(
        positive_int(start, source.max_column)
        and positive_int(end, source.max_column)
        and (last != first or end >= start),
        "region-column",
    )
    need(("charOffset" in region) == ("charLength" in region), "region-char-pair")
    if "charOffset" in region:
        offset, length = region["charOffset"], region["charLength"]
        need(
            positive_int(offset, source.char_limit, allow_zero=True)
            and positive_int(length, source.char_limit - offset),
            "region-char-bound",
        )


def result_slot(
    result: dict, rules: dict, reported_rules: list[str], reported_set: set[str], sources: dict, fingerprints: dict
) -> int:
    fields(
        result,
        {"ruleId", "level", "message", "properties", "locations"},
        {"ruleId", "ruleIndex", "level", "message", "properties", "locations", "partialFingerprints", "fixes"},
        "result-closed-shape",
    )
    identity = result["ruleId"]
    need(rule_id(identity) and identity in rules and identity in reported_set, "result-rule")
    if "ruleIndex" in result:
        index = result["ruleIndex"]
        need(
            type(index) is int and 0 <= index < len(reported_rules) and reported_rules[index] == identity,
            "result-rule-index",
        )
    # The pinned writer can synthesize fixes from Issue.TextSample. Nonempty
    # fixes require a separate exact static replacement proof, never dropping them.
    need("fixes" not in result or (type(result["fixes"]) is list and not result["fixes"]), "content-bearing-fix")
    need(type(result["level"]) is str and result["level"] in ("note", "warning", "error"), "result-level")
    fields(result["message"], {"text"}, {"text"}, "result-message-shape")
    need(type(result["message"]["text"]) is str, "result-message")
    need(type(result["properties"]) is dict, "result-properties")
    template = {key: result[key] for key in ("level", "message", "properties")}
    rule = rules[identity]
    need(
        digest(canonical(template)) in (rule.result_template_sha256,) + rule.template_alternates,
        "result-static-template",
    )
    # The pinned DevSkim writer emits none; existing known source fingerprints
    # may be preserved, not invented or used to select a shard. Actual GitHub
    # upload-action may populate this field after our shape admission.
    fingerprint_value = None
    if "partialFingerprints" in result:
        fingerprint = fields(
            result["partialFingerprints"],
            {"primaryLocationLineHash"},
            {"primaryLocationLineHash"},
            "fingerprint-closed-shape",
        )
        value = fingerprint["primaryLocationLineHash"]
        need(
            type(value) is str and re.fullmatch(r"[a-f0-9]{1,16}:[1-9][0-9]{0,8}", value) is not None,
            "fingerprint-shape",
        )
        fingerprint_value = value
    locs = result["locations"]
    need(type(locs) is list and len(locs) == 1, "location-count")
    location = fields(locs[0], {"physicalLocation"}, {"physicalLocation"}, "location-closed-shape")
    physical = fields(
        location["physicalLocation"],
        {"artifactLocation", "region"},
        {"artifactLocation", "region"},
        "physical-closed-shape",
    )
    artifact = fields(physical["artifactLocation"], {"uri"}, {"uri"}, "artifact-closed-shape")
    uri = artifact["uri"]
    need(type(uri) is str and uri in sources, "unqualified-public-location")
    source = sources[uri]
    region_admitted(physical["region"], source)
    if fingerprint_value is not None:
        key = (uri, identity, physical["region"]["startLine"])
        need(fingerprints.get(key) == fingerprint_value, "independent-fingerprint-mismatch")
    return category_for(source.path, identity)


def partition(payload: bytes, profile: Profile) -> Partition:
    permits, sources, fingerprints = admit_profile(profile)
    report = decode_report(payload)
    fields(report, {"version", "runs"}, {"version", "$schema", "runs"}, "report-closed-envelope")
    need(report["version"] == "2.1.0" and ("$schema" not in report or report["$schema"] == SCHEMA_URI), "sarif-version")
    need(type(report["runs"]) is list and len(report["runs"]) == 1, "single-pinned-run")
    run = fields(
        report["runs"][0],
        {"tool", "columnKind"},
        {"tool", "results", "versionControlProvenance", "columnKind"},
        "run-closed-shape",
    )
    # The pinned DevSkim writer calls SARIF SDK 4.5.4 Save, whose run
    # serializer always emits its unset-default column kind. No alternate
    # coordinate semantics or missing field is admitted by this profile.
    need(type(run["columnKind"]) is str and run["columnKind"] == "utf16CodeUnits", "run-column-kind")
    need(digest(canonical(run.get("versionControlProvenance"))) == profile.provenance_sha256, "independent-provenance")
    tool = fields(run["tool"], {"driver"}, {"driver"}, "tool-closed-shape")
    driver = tool["driver"]
    need(type(driver) is dict and driver.get("name") == "devskim", "producer-identity")
    header = {k: v for k, v in driver.items() if k != "rules"}
    need(digest(canonical(header)) == profile.driver_header_sha256, "driver-static-header")
    descriptors = driver.get("rules", [])
    need(type(descriptors) is list and len(descriptors) <= MAX_RULES, "rule-count")
    reported = []
    reported_set = set()
    for descriptor in descriptors:
        need(type(descriptor) is dict and rule_id(descriptor.get("id")), "rule-descriptor")
        key = descriptor["id"]
        need(
            key in permits
            and key not in reported_set
            and digest(canonical(descriptor)) in (permits[key].descriptor_sha256,) + permits[key].descriptor_alternates,
            "rule-static-descriptor",
        )
        # GitHub truncates tags beyond ten; do not promise complete display in
        # that case, nor silently remove any metadata to pass a new gate.
        props = descriptor.get("properties", {})
        need(type(props) is dict, "rule-properties")
        tags = props.get("tags", [])
        need(type(tags) is list and len(tags) <= 10, "rule-tag-display-budget")
        reported.append(key)
        reported_set.add(key)

    results = run.get("results", [])
    need(type(results) is list and len(results) <= MAX_RESULTS, "results-budget")
    buckets = [[] for _ in range(SHARD_COUNT)]
    ordinals = [[] for _ in range(SHARD_COUNT)]
    # Validate the entire input before constructing any result for publication.
    for index, result in enumerate(results):
        slot = result_slot(result, permits, reported, reported_set, sources, fingerprints)
        buckets[slot].append(result)
        ordinals[slot].append(index)
        need(len(buckets[slot]) <= MAX_SHARD_RESULTS, "fixed-shard-result-budget")
    rebuilt = sorted(
        (index, row) for ids, rows in zip(ordinals, buckets, strict=True) for index, row in zip(ids, rows, strict=True)
    )
    need(
        [index for index, _ in rebuilt] == list(range(len(results))) and [row for _, row in rebuilt] == results,
        "result-order-conservation",
    )
    original_multiset = Counter(canonical(row) for row in results)
    partitioned_multiset = Counter()
    shards = []
    counts = []
    total_bytes = 0
    for slot, bucket in enumerate(buckets):
        # Copy every admitted metadata value without deleting or reindexing any
        # rule/field/fingerprint. Only the results array changes; absent empty
        # results are represented explicitly for category lifecycle continuity.
        shard_run = dict(run)
        shard_run["results"] = bucket
        shard_report = dict(report)
        shard_report["runs"] = [shard_run]
        encoded = canonical(shard_report)
        total_bytes += len(encoded)
        need(len(encoded) <= MAX_SHARD_BYTES and total_bytes <= MAX_REPORT_BYTES, "partition-byte-budget")
        compressed = len(gzip.compress(encoded, compresslevel=6, mtime=0))
        need(compressed <= MAX_COMPRESSED_SHARD_BYTES, "partition-compressed-budget")
        # Independently reparse each immutable encoded shard before returning it.
        restored = decode_report(encoded)
        restored_run = restored["runs"][0]
        need(
            {k: v for k, v in restored.items() if k != "runs"} == {k: v for k, v in report.items() if k != "runs"}
            and {k: v for k, v in restored_run.items() if k != "results"}
            == {k: v for k, v in run.items() if k != "results"}
            and restored_run["results"] == bucket,
            "encoded-shard-parity",
        )
        partitioned_multiset.update(canonical(row) for row in restored_run["results"])
        category = CATEGORY_PREFIX + f"{slot:02d}"
        shards.append(Shard(category, encoded, len(bucket), compressed))
        counts.append(len(bucket))
    need(original_multiset == partitioned_multiset and sum(counts) == len(results), "result-multiset-conservation")
    # This digest binds the complete original input, not individual candidate
    # values; no row content, path, fingerprint, rule text or credential is logged.
    receipt = {
        "schema": "flitz.devskim-shard-shape/1",
        "repository": profile.repository,
        "revision": profile.revision,
        "original_bytes": len(payload),
        "original_sha256": digest(payload),
        "findings": len(results),
        "categories": list(zip((shard.category for shard in shards), counts, strict=True)),
        "original_results_field": "results" in run,
        "conservation": "exact-semantic-multiset-and-ordinal",
        "coverage": "unassessed",
        "origin_authentication": "not-established-by-parser",
        "public_upload_authorized": False,
    }
    return Partition(tuple(shards), receipt)


def shape_receipt(payload: bytes) -> dict:
    """Metadata-only observation for a future approved actor, never raw values.

    A digest/count does not qualify the report for publication or prove scanner
    coverage. Unknown field names and all source/path/fingerprint values
    remain local. The full parser above still independently checks the policy.
    """
    report = decode_report(payload)
    runs = report.get("runs")
    need(type(runs) is list and 1 <= len(runs) <= 16, "shape-run-count")
    counts = Counter()
    path_rules = Counter()
    value_stack = [report]
    # Count only fixed known content-bearing property names, never values.
    while value_stack:
        node = value_stack.pop()
        if type(node) is dict:
            for field in ("snippet", "contents", "insertedContent"):
                if field in node:
                    counts["any_" + field + "_fields"] += 1
            value_stack.extend(v for v in node.values() if type(v) in (dict, list))
        elif type(node) is list:
            value_stack.extend(v for v in node if type(v) in (dict, list))
    counts["unknown_root_fields"] = len(set(report) - {"version", "$schema", "runs"})
    known_result_fields = {
        "ruleId",
        "ruleIndex",
        "message",
        "level",
        "properties",
        "locations",
        "partialFingerprints",
        "fixes",
        "suppressions",
    }
    for run in runs:
        need(type(run) is dict and type(run.get("results", [])) is list, "shape-run-results")
        counts["unknown_run_fields"] += len(set(run) - {"tool", "results", "versionControlProvenance", "columnKind"})
        if "columnKind" not in run:
            counts["column_kind_absent"] += 1
        elif type(run["columnKind"]) is str and run["columnKind"] == "utf16CodeUnits":
            counts["column_kind_expected"] += 1
        else:
            counts["column_kind_invalid"] += 1
        tool = run.get("tool")
        driver = tool.get("driver") if type(tool) is dict else None
        if type(driver) is dict:
            counts["driver_rules"] += len(driver["rules"]) if type(driver.get("rules")) is list else 0
        else:
            counts["noncanonical_driver_shape"] += 1
        for row in run.get("results", []):
            counts["results"] += 1
            need(counts["results"] <= MAX_RESULTS, "shape-result-budget")
            if type(row) is not dict:
                counts["nonobject_results"] += 1
                continue
            counts["unknown_result_fields"] += len(set(row) - known_result_fields)
            counts["fixes_present"] += int("fixes" in row)
            counts["nonempty_fixes"] += int("fixes" in row and row["fixes"] != [])
            counts["fingerprints_present"] += int("partialFingerprints" in row)
            counts["suppressions_present"] += int("suppressions" in row)
            locations = row.get("locations")
            if type(locations) is not list or len(locations) != 1:
                counts["noncanonical_location_count"] += 1
                continue
            loc = locations[0]
            physical = loc.get("physicalLocation") if type(loc) is dict else None
            if type(physical) is not dict:
                counts["noncanonical_physical_shape"] += 1
                continue
            artifact = physical.get("artifactLocation")
            uri = artifact.get("uri") if type(artifact) is dict else None
            identity = row.get("ruleId")
            if type(uri) is str and 0 < len(uri) <= 4096 and rule_id(identity):
                path_rules[(uri, identity)] += 1
            else:
                counts["unqualified_path_rule_shape"] += 1
            region = physical.get("region")
            if type(region) is dict:
                counts["snippet_fields"] += int("snippet" in region)
                counts["source_language_fields"] += int("sourceLanguage" in region)
            else:
                counts["noncanonical_region_shape"] += 1
    counts["largest_path_rule_group"] = max(path_rules.values(), default=0)
    return {
        "schema": "flitz.devskim-shape-observation/2",
        "runs": len(runs),
        "original_bytes": len(payload),
        "original_sha256": digest(payload),
        "counts": dict(sorted(counts.items())),
        "coverage": "unassessed",
        "public_upload_authorized": False,
    }
