"""Publish DevSkim SARIF without empty excerpt objects or lost findings."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import stat
import sys
import tempfile
from collections import Counter
from pathlib import Path

from tools.devskim_provenance import unique_fields

MAX_REPORT_BYTES = 64 * 1024 * 1024
MAX_NODES = 1_000_000
MAX_DEPTH = 128
MAX_OBSERVED_RESULTS = 25_000
OBSERVATION_SCHEMA = "flitz-devskim-shape/2"
OBSERVATION_COUNTS = (
    "runs",
    "results",
    "driver_rules",
    "unknown_root_fields",
    "unknown_run_fields",
    "column_kind_expected",
    "column_kind_invalid",
    "column_kind_absent",
    "unknown_result_fields",
    "fixes_present",
    "nonempty_fixes",
    "fingerprints_present",
    "suppressions_present",
    "snippet_fields",
    "contents_fields",
    "inserted_content_fields",
    "single_physical_locations",
    "source_language_fields",
    "unqualified_path_rule_shapes",
    "backslash_uri_fields",
    "percent_uri_fields",
    "absolute_uri_fields",
    "dot_uri_fields",
    "rules_over_display_tag_cap",
    "largest_path_rule_group",
    "schema_published_uri",
    "noninteger_numeric_fields",
)


# Purpose: Reject source excerpts and unknown snippet fields at the publication boundary.
# Inputs: Optional region snippet produced while DevSkim excerpt collection is disabled.
# Outputs: None for empty known fields; unexpected content raises a value-free ValueError.
def require_empty_snippet(snippet: object) -> None:
    if not isinstance(snippet, dict) or set(snippet) - {"text", "rendered"}:
        raise ValueError("Unexpected DevSkim snippet shape")
    if snippet.get("text", "") != "":
        raise ValueError("Unexpected DevSkim source excerpt")
    if "rendered" in snippet:
        rendered = snippet["rendered"]
        if not isinstance(rendered, dict) or set(rendered) - {"text", "markdown"}:
            raise ValueError("Unexpected DevSkim rendered snippet shape")
        if rendered.get("text", "") != "" or rendered.get("markdown", "") not in ("", "``"):
            raise ValueError("Unexpected DevSkim rendered source excerpt")


# Purpose: Remove only empty optional physical-region excerpts from the pinned producer.
# Inputs: Decoded SARIF report; caller owns the object; no findings or extension bags are filtered.
# Outputs: Mutates empty snippet fields only and returns their count; malformed input fails closed.
def prepare_report(report: object) -> int:
    if not isinstance(report, dict) or report.get("version") != "2.1.0":
        raise ValueError("Unsupported DevSkim SARIF version")
    runs = report.get("runs")
    if not isinstance(runs, list) or not 1 <= len(runs) <= 16:
        raise ValueError("Invalid DevSkim SARIF runs")
    for run in runs:
        tool = run.get("tool") if isinstance(run, dict) else None
        driver = tool.get("driver") if isinstance(tool, dict) else None
        if not isinstance(driver, dict) or driver.get("name") != "devskim":
            raise ValueError("Unexpected SARIF producer")
        if not isinstance(run.get("results", []), list):
            raise ValueError("Invalid DevSkim SARIF results")
    stack = [(report, 0, 0)]
    visited = removed = 0
    while stack:
        node, depth, location_state = stack.pop()
        visited += 1
        if visited > MAX_NODES or len(stack) > MAX_NODES or depth > MAX_DEPTH:
            raise ValueError("DevSkim SARIF exceeds its structure budget")
        if isinstance(node, dict):
            if location_state == 2 and "snippet" in node:
                require_empty_snippet(node["snippet"])
                del node["snippet"]
                removed += 1
            for key, child in node.items():
                if key != "properties" and isinstance(child, (dict, list)):
                    child_state = 1 if key == "physicalLocation" else 0
                    if location_state == 1 and key in ("region", "contextRegion"):
                        child_state = 2
                    stack.append((child, depth + 1, child_state))
        elif isinstance(node, list):
            stack.extend((child, depth + 1, 0) for child in node if isinstance(child, (dict, list)))
    return removed


# Purpose: Reject non-JSON numeric constants before they enter a published report.
# Inputs: Decoder constant spelling; the value is never echoed to logs.
# Outputs: Always raises ValueError.
def reject_constant(_value: str) -> None:
    raise ValueError("Invalid DevSkim JSON numeric constant")


# Purpose: Publish validated bytes atomically without overwriting an existing report.
# Inputs: Bounded raw scanner file and trusted output path on the local filesystem.
# Outputs: Finding/snippet counts; all pre-publication failures leave the output absent.
def publish_report(source: Path, destination: Path) -> tuple[int, int]:
    with source.open("rb") as stream:
        payload = stream.read(MAX_REPORT_BYTES + 1)
    if len(payload) > MAX_REPORT_BYTES:
        raise ValueError("DevSkim SARIF exceeds its byte budget")
    report = json.loads(payload, object_pairs_hook=unique_fields, parse_constant=reject_constant)
    removed = prepare_report(report)
    published = json.dumps(report, ensure_ascii=True, allow_nan=False, separators=(",", ":")).encode("utf-8")
    if len(published) > MAX_REPORT_BYTES:
        raise ValueError("Published DevSkim SARIF exceeds its byte budget")
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=destination.parent, prefix=".devskim-report-", delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(published)
        # Linking the completed sibling preserves both atomic visibility and overwrite refusal.
        os.link(temporary, destination)
    finally:
        if temporary is not None:
            temporary.unlink()
    return sum(len(run.get("results", [])) for run in report["runs"]), removed


# Purpose: Observe fixed aggregate shape fields from the actual pinned report without publishing values.
# Inputs: Locally decoded report; no source-policy or credential classification is inferred.
# Outputs: Fixed integer-only census; unknown fields count but their names and values never escape.
def observation_shape(report: object) -> dict[str, int]:
    if type(report) is not dict or report.get("version") != "2.1.0":
        raise ValueError("observer-envelope")
    runs = report.get("runs")
    if type(runs) is not list or not 1 <= len(runs) <= 16:
        raise ValueError("observer-runs")
    counts = dict.fromkeys(OBSERVATION_COUNTS, 0)
    counts["runs"] = len(runs)
    counts["unknown_root_fields"] = len(set(report) - {"version", "$schema", "runs"})
    counts["schema_published_uri"] = int(report.get("$schema") == "https://json.schemastore.org/sarif-2.1.0.json")
    pending = [(report, 0)]
    visited = 0
    while pending:
        node, depth = pending.pop()
        visited += 1
        if visited > MAX_NODES or depth > MAX_DEPTH:
            raise ValueError("observer-structure")
        if type(node) is dict:
            counts["snippet_fields"] += int("snippet" in node)
            counts["contents_fields"] += int("contents" in node)
            counts["inserted_content_fields"] += int("insertedContent" in node)
            children = node.values()
        elif type(node) is list:
            children = node
        else:
            counts["noninteger_numeric_fields"] += int(type(node) is float)
            continue
        if len(children) > MAX_NODES - visited - len(pending):
            raise ValueError("observer-structure")
        pending.extend((child, depth + 1) for child in children)
    group_counts = Counter()
    known_fields = {
        "ruleId",
        "ruleIndex",
        "level",
        "message",
        "properties",
        "locations",
        "partialFingerprints",
        "fixes",
        "suppressions",
    }
    for run in runs:
        if type(run) is not dict or type(run.get("results", [])) is not list:
            raise ValueError("observer-results")
        counts["unknown_run_fields"] += len(set(run) - {"tool", "results", "versionControlProvenance", "columnKind"})
        # SARIF SDK 4.5.4 always serializes this run field. Report only fixed
        # occurrence counts, never the input value or an unknown field name.
        if "columnKind" not in run:
            counts["column_kind_absent"] += 1
        elif type(run["columnKind"]) is str and run["columnKind"] == "utf16CodeUnits":
            counts["column_kind_expected"] += 1
        else:
            counts["column_kind_invalid"] += 1
        tool = run.get("tool")
        driver = tool.get("driver") if type(tool) is dict else None
        if type(driver) is not dict or driver.get("name") != "devskim":
            raise ValueError("observer-producer")
        rules = driver.get("rules", [])
        if type(rules) is not list or len(rules) > 2048:
            raise ValueError("observer-rules")
        counts["driver_rules"] += len(rules)
        for rule in rules:
            if type(rule) is not dict:
                raise ValueError("observer-rule")
            props = rule.get("properties", {})
            tags = props.get("tags", []) if type(props) is dict else None
            if type(tags) is not list:
                raise ValueError("observer-rule-tags")
            counts["rules_over_display_tag_cap"] += int(len(tags) > 10)
        for row in run.get("results", []):
            counts["results"] += 1
            if counts["results"] > MAX_OBSERVED_RESULTS or type(row) is not dict:
                raise ValueError("observer-result-budget")
            counts["unknown_result_fields"] += len(set(row) - known_fields)
            counts["fixes_present"] += int("fixes" in row)
            counts["nonempty_fixes"] += int("fixes" in row and row["fixes"] != [])
            counts["fingerprints_present"] += int("partialFingerprints" in row)
            counts["suppressions_present"] += int("suppressions" in row)
            locations = row.get("locations")
            physical = None
            if type(locations) is list and len(locations) == 1 and type(locations[0]) is dict:
                physical = locations[0].get("physicalLocation")
            if type(physical) is not dict:
                counts["unqualified_path_rule_shapes"] += 1
                continue
            counts["single_physical_locations"] += 1
            region = physical.get("region")
            if type(region) is dict:
                counts["source_language_fields"] += int("sourceLanguage" in region)
            artifact = physical.get("artifactLocation")
            uri = artifact.get("uri") if type(artifact) is dict else None
            identity = row.get("ruleId")
            if (
                type(uri) is not str
                or not 0 < len(uri) <= 4096
                or type(identity) is not str
                or re.fullmatch(r"DS[0-9]{6}", identity) is None
            ):
                counts["unqualified_path_rule_shapes"] += 1
                continue
            counts["backslash_uri_fields"] += int("\\" in uri)
            counts["percent_uri_fields"] += int("%" in uri)
            counts["absolute_uri_fields"] += int(
                uri.startswith("/") or re.match(r"^[A-Za-z][A-Za-z0-9+.-]*:", uri) is not None
            )
            counts["dot_uri_fields"] += int(any(part in ("", ".", "..") for part in uri.replace("\\", "/").split("/")))
            group_counts[(uri, identity)] += 1
    counts["largest_path_rule_group"] = max(group_counts.values(), default=0)
    return counts


# Purpose: Read a bounded owned regular report while rejecting links and observed concurrent mutation.
# Inputs: Exact local path fixed by the scanner workflow; ancestor custody is independently required.
# Outputs: Complete bytes and same-file held identity, not proof against hostile same-user writers.
def observation_read(path: Path) -> tuple[bytes, tuple[int, int]]:
    def checked(info):
        if (
            not stat.S_ISREG(info.st_mode)
            or not info.st_ino
            or getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0)
        ):
            raise ValueError("observer-source-role")
        if not 0 < info.st_size <= MAX_REPORT_BYTES:
            raise ValueError("observer-byte-budget")
        return (info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, getattr(info, "st_birthtime_ns", None))

    first_path = path.lstat()
    path_key = checked(first_path)
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0) | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags)
    with os.fdopen(fd, "rb") as stream:
        first_fd = os.fstat(stream.fileno())
        if checked(first_fd) != path_key:
            raise ValueError("observer-source-identity")
        data = stream.read(first_fd.st_size + 1)
        if len(data) != first_fd.st_size or stream.read(1):
            raise ValueError("observer-source-extent")
        after_fd = os.fstat(stream.fileno())
        if checked(after_fd) != path_key or after_fd.st_ctime_ns != first_fd.st_ctime_ns:
            raise ValueError("observer-source-changed")
    # Windows path-stat and fd-stat ctime domains differ; compare same-API
    # ctime samples independently of the common identity tuple.
    after_path = path.lstat()
    if checked(after_path) != path_key or after_path.st_ctime_ns != first_path.st_ctime_ns:
        raise ValueError("observer-path-changed")
    return data, (first_fd.st_dev, first_fd.st_ino)


# Purpose: Reconcile complete raw and normalized bytes and retain private digest-only evidence.
# Inputs: Separate exact raw and published report bytes previously read under owned role custody.
# Outputs: Metadata-only private receipt; no authority, publication decision or report mutation.
def observation_pair(raw: bytes, normalized: bytes) -> dict:
    if (
        type(raw) is not bytes
        or type(normalized) is not bytes
        or not 0 < len(raw) <= MAX_REPORT_BYTES
        or not 0 < len(normalized) <= MAX_REPORT_BYTES
    ):
        raise ValueError("observer-byte-budget")
    source = json.loads(raw, object_pairs_hook=unique_fields, parse_constant=reject_constant)
    raw_shape = observation_shape(source)
    removed = prepare_report(source)
    # Exact current publication representation, no new filtering or serializer.
    replay = json.dumps(source, ensure_ascii=True, allow_nan=False, separators=(",", ":")).encode("utf-8")
    if replay != normalized:
        raise ValueError("observer-publication-parity")
    normalized_shape = observation_shape(source)
    if raw_shape["results"] != normalized_shape["results"]:
        raise ValueError("observer-finding-parity")
    return {
        "schema": OBSERVATION_SCHEMA,
        "state": "OBSERVED_ONLY",
        "raw": raw_shape,
        "normalized": normalized_shape,
        "removed_empty_excerpts": removed,
        "raw_bytes": len(raw),
        "normalized_bytes": len(normalized),
        "raw_sha256": hashlib.sha256(raw).hexdigest(),
        "normalized_sha256": hashlib.sha256(normalized).hexdigest(),
        "coverage": "UNASSESSED",
        "partition_authorized": False,
    }


# Purpose: Return only fixed numeric census fields, never raw report digest or row identity.
# Inputs: Locally constructed private receipt; type and complete fixed keys checked again.
# Outputs: Fixed public-safe shape summary, not proof of confidentiality or scan coverage.
def observation_public(receipt: dict) -> dict:
    if receipt.get("schema") != OBSERVATION_SCHEMA or receipt.get("state") != "OBSERVED_ONLY":
        raise ValueError("observer-receipt")
    result = {
        "schema": OBSERVATION_SCHEMA,
        "state": "OBSERVED_ONLY",
        "coverage": "UNASSESSED",
        "partition_authorized": False,
    }
    for side in ("raw", "normalized"):
        item = receipt.get(side)
        if (
            type(item) is not dict
            or set(item) != set(OBSERVATION_COUNTS)
            or any(type(value) is not int or not 0 <= value <= MAX_NODES for value in item.values())
        ):
            raise ValueError("observer-public-counts")
        column_keys = ("column_kind_expected", "column_kind_invalid", "column_kind_absent")
        if sum(item[key] for key in column_keys) != item["runs"]:
            raise ValueError("observer-public-counts")
        result[side] = {key: item[key] for key in OBSERVATION_COUNTS}
    if any(result["raw"][key] != result["normalized"][key] for key in column_keys):
        raise ValueError("observer-public-counts")
    count = receipt.get("removed_empty_excerpts")
    if type(count) is not int or not 0 <= count <= MAX_NODES:
        raise ValueError("observer-public-counts")
    result["removed_empty_excerpts"] = count
    return result


# Purpose: Independently observe current actual report shape without changing the existing scan or upload gate.
# Inputs: Fixed raw, normalized and fresh runner-private receipt paths; no external report output.
# Outputs: One aggregate-only log row or explicit fixed HOLD. A nonzero observation exit is not
#          a scanner finding, and the caller retains original scanner/native upload behavior.
def observe(raw_path: Path, normalized_path: Path, private_path: Path) -> dict:
    raw, a = observation_read(raw_path)
    normalized, b = observation_read(normalized_path)
    if a == b:
        raise ValueError("observer-source-alias")
    private = observation_pair(raw, normalized)
    public = observation_public(private)
    # Exclusive private job receipt. Do not overwrite or delete an unknown
    # output. Partial failure is not admitted and leaves owned diagnostic custody.
    fd = os.open(
        private_path,
        os.O_CREAT | os.O_EXCL | os.O_WRONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0),
        0o600,
    )
    with os.fdopen(fd, "wb") as stream:
        payload = json.dumps(private, ensure_ascii=True, sort_keys=True, separators=(",", ":")).encode("ascii")
        if stream.write(payload) != len(payload):
            raise OSError("observer-private-receipt-write")
        stream.flush()
    return public


# Purpose: Observer is an additive independent diagnostic; the existing publication CLI is unchanged.
# Inputs: A fixed three-path observer selector or original caller arguments.
# Outputs: Explicit fixed observation failure with rc2, or value-free aggregate on success.
def observe_main(arguments: list[str]) -> int:
    if len(arguments) != 3:
        print("DEVSKIM_SHAPE state=HOLD reason=observer-arguments")
        return 2
    try:
        result = observe(*(Path(arg) for arg in arguments))
    except (ValueError, TypeError, KeyError, AttributeError, OSError, RecursionError, OverflowError):
        print("DEVSKIM_SHAPE state=HOLD reason=observer-unqualified")
        return 2
    print(json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True))
    return 0


# Purpose: Supply CI's lossless publication boundary without logging raw report content.
# Inputs: Raw scanner report and destination CLI paths; GitHub validates the complete schema next.
# Outputs: Metadata-only status and exit zero; validation/I/O failures return two.
def main() -> int:
    if len(sys.argv) > 1 and sys.argv[1] == "--observe-shape":
        return observe_main(sys.argv[2:])
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    try:
        findings, removed = publish_report(args.source, args.destination)
    except (ValueError, TypeError, KeyError, AttributeError, OSError, RecursionError):
        print("DevSkim SARIF publication failed; raw report content was not logged.", file=sys.stderr)
        return 2
    print(f"DevSkim SARIF published: {findings} findings preserved; {removed} empty excerpts removed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
