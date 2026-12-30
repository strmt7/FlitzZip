"""Fail on every Semgrep finding except an exact, current individual review."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
from collections import Counter
from pathlib import Path

from tools import semgrep_local_exact_review as local_review
from tools.executable_path import executable_path
from tools.scanner_hosted_review import (
    CURRENT_POLICY,
    committed_review_blob,
    current_context_matches,
    read_current_reviews,
    source_digest,
)
from tools.semgrep_coverage import read_report, relative_path


# Purpose: Decode one native Semgrep JSON finding without accepting an ambiguous location.
# Inputs: One result object. Outputs: Rule, contained path and exact one-based range.
def json_finding_key(result: object) -> tuple[str, str, int, int, int, int]:
    if not isinstance(result, dict) or not isinstance(result.get("check_id"), str) or not result["check_id"]:
        raise ValueError("Semgrep JSON finding lacks a rule")
    start, end = result.get("start"), result.get("end")
    if not isinstance(start, dict) or not isinstance(end, dict):
        raise ValueError("Semgrep JSON finding lacks a complete range")
    coordinates = tuple(point.get(field) for point in (start, end) for field in ("line", "col"))
    if any(type(value) is not int or value < 1 for value in coordinates) or coordinates[:2] > coordinates[2:]:
        raise ValueError("Semgrep JSON finding has an invalid range")
    return result["check_id"], relative_path(result.get("path")), *coordinates


# Purpose: Decode the corresponding SARIF result that GitHub publishes.
# Inputs: One Semgrep SARIF result. Outputs: Rule, contained path and exact one-based range.
def sarif_finding_key(result: object) -> tuple[str, str, int, int, int, int]:
    if not isinstance(result, dict) or not isinstance(result.get("ruleId"), str) or not result["ruleId"]:
        raise ValueError("Semgrep SARIF finding lacks a rule")
    locations = result.get("locations")
    if not isinstance(locations, list) or len(locations) != 1 or not isinstance(locations[0], dict):
        raise ValueError("Semgrep SARIF finding lacks one location")
    physical = locations[0].get("physicalLocation")
    if not isinstance(physical, dict):
        raise ValueError("Semgrep SARIF finding lacks a physical location")
    artifact, region = physical.get("artifactLocation"), physical.get("region")
    if not isinstance(artifact, dict) or artifact.get("uriBaseId") != "%SRCROOT%" or not isinstance(region, dict):
        raise ValueError("Semgrep SARIF finding lacks a repository-relative range")
    coordinates = tuple(region.get(field) for field in ("startLine", "startColumn", "endLine", "endColumn"))
    if any(type(value) is not int or value < 1 for value in coordinates) or coordinates[:2] > coordinates[2:]:
        raise ValueError("Semgrep SARIF finding has an invalid range")
    return result["ruleId"], relative_path(artifact.get("uri")), *coordinates


# Purpose: Emit only bounded, validated finding locators from the already joined raw scanner outputs.
# Inputs: Exact analyzed repository, commit, version, and complete matched SARIF keys.
# Outputs: Canonical metadata-only JSON; no raw messages, snippets, fingerprints, or partial results.
def finding_locator_receipt(repository: str, commit: str, version: str, keys: list[tuple]) -> str:
    if (
        type(repository) is not str
        or re.fullmatch(r"[A-Za-z0-9_.-]{1,100}/[A-Za-z0-9_.-]{1,100}", repository) is None
        or type(commit) is not str
        or re.fullmatch(r"[0-9a-f]{40}", commit) is None
        or type(version) is not str
        or re.fullmatch(r"[0-9]{1,8}\.[0-9]{1,8}\.[0-9]{1,8}", version) is None
        or type(keys) is not list
        or len(keys) > 10000
    ):
        raise ValueError("Semgrep finding locator context is invalid")
    for key in keys:
        if type(key) is not tuple or len(key) != 6:
            raise ValueError("Semgrep finding locator tuple is invalid")
        rule, path, start_line, start_column, end_line, end_column = key
        if (
            type(rule) is not str
            or re.fullmatch(r"[A-Za-z0-9._/-]{1,256}", rule) is None
            or type(path) is not str
            or re.fullmatch(r"[A-Za-z0-9._/-]{1,512}", path) is None
            or relative_path(path) != path
            or any(type(value) is not int or not 1 <= value <= 10**7 for value in key[2:])
            or (start_line, start_column) > (end_line, end_column)
        ):
            raise ValueError("Semgrep finding locator fields are invalid")
    if len(set(keys)) != len(keys):
        raise ValueError("Semgrep finding locator duplicates are invalid")
    rows = [
        {
            "rule": rule,
            "path": path,
            "start_line": start_line,
            "start_column": start_column,
            "end_line": end_line,
            "end_column": end_column,
        }
        for rule, path, start_line, start_column, end_line, end_column in sorted(keys)
    ]
    text = json.dumps(
        {
            "schema": "flitz.semgrep-finding-locators/1",
            "repository": repository,
            "commit": commit,
            "tool": "Semgrep OSS",
            "version": version,
            "category": "semgrep",
            "count": len(rows),
            "rows": rows,
        },
        ensure_ascii=True,
        sort_keys=True,
        separators=(",", ":"),
        allow_nan=False,
    )
    if len(text) > 2 * 1024**2:
        raise ValueError("Semgrep finding locator receipt exceeds its byte budget")
    return text


# Purpose: Admit only committed, individually reviewed findings from a complete same-run scan.
# Inputs: Exact checkout/commit/repository, JSON and SARIF documents, scanner exit status.
# Outputs: Reviewed alert IDs; any new finding, report divergence or stale source raises ValueError.
def admit_scan(
    root: Path,
    commit: str,
    repository: str,
    report: dict,
    sarif: dict,
    scanner_exit: int,
    *,
    emit_locators: bool = False,
    local_review_receipt: list[str] | None = None,
) -> list[int]:
    results = report.get("results")
    runs = sarif.get("runs")
    version = report.get("version")
    if (
        not isinstance(repository, str)
        or not repository
        or not isinstance(version, str)
        or not version
        or not isinstance(results, list)
        or len(results) > 10000
        or sarif.get("version") != "2.1.0"
        or not isinstance(runs, list)
        or len(runs) != 1
        or not isinstance(runs[0], dict)
    ):
        raise ValueError("Semgrep scan identity or bounded result inventory is missing")
    driver = runs[0].get("tool", {}).get("driver", {})
    published = runs[0].get("results")
    if (
        not isinstance(driver, dict)
        or (driver.get("name"), driver.get("semanticVersion")) != ("Semgrep OSS", version)
        or not isinstance(published, list)
        or len(published) != len(results)
    ):
        raise ValueError("Semgrep JSON and SARIF scanner identities or counts differ")
    json_keys = [json_finding_key(item) for item in results]
    sarif_keys = [sarif_finding_key(item) for item in published]
    if Counter(json_keys) != Counter(sarif_keys) or len(set(sarif_keys)) != len(sarif_keys):
        raise ValueError("Semgrep JSON and SARIF findings differ or duplicate a location")
    if type(scanner_exit) is not int or scanner_exit != (1 if sarif_keys else 0):
        raise ValueError("Semgrep scanner exit does not match its complete findings")
    if type(emit_locators) is not bool:
        raise ValueError("Semgrep finding locator emission flag is invalid")
    if local_review_receipt is not None and (type(local_review_receipt) is not list or local_review_receipt):
        raise ValueError("Semgrep local review receipt slot is invalid")
    if emit_locators:
        print(
            "FLITZ_SEMGREP_FINDING_LOCATORS_R1 " + finding_locator_receipt(repository, commit, version, sarif_keys),
            flush=True,
        )

    policy = committed_review_blob(root, commit, CURRENT_POLICY)
    if source_digest(root, CURRENT_POLICY) != hashlib.sha256(policy.replace(b"\r\n", b"\n")).hexdigest():
        raise ValueError("Semgrep review ledger differs from the audited commit")
    rows = [
        row
        for row in read_current_reviews(policy)
        if (row["repository"], row["tool"], row["version"], row["category"])
        == (repository, "Semgrep OSS", version, "semgrep")
    ]
    cache: dict[str, bytes] = {}

    # Purpose: Read each committed context blob once, preserving Git's regular-file check.
    # Inputs: Validated ledger path. Outputs: Immutable bytes from the scanned revision.
    def blob(name: str) -> bytes:
        if name not in cache:
            cache[name] = committed_review_blob(root, commit, name)
        return cache[name]

    local_admitted = {}
    if local_review_receipt is not None:
        if repository != local_review.REPOSITORY:
            raise ValueError("Semgrep local review repository does not match")
        # This is the current checkout and same-run scan, never the older
        # reviewed observation commit. Local policy does not alter scanner output.
        git = executable_path("git")
        options = {"cwd": root, "capture_output": True, "timeout": 15}

        def current_head():
            raw = subprocess.run([git, "rev-parse", "--verify", "HEAD"], check=True, **options).stdout
            if raw != commit.encode("ascii") + b"\n":
                raise ValueError("Semgrep local review checkout differs from the analyzed commit")

        current_head()
        local_raw = blob(local_review.POLICY_PATH)
        if (
            source_digest(root, local_review.POLICY_PATH)
            != hashlib.sha256(local_raw.replace(b"\r\n", b"\n")).hexdigest()
        ):
            raise ValueError("Semgrep local review policy differs from the analyzed commit")
        decisions = local_review.read_local_policy(local_raw)
        if version != local_review.VERSION and any(key[0] == local_review.RULE for key in sarif_keys):
            raise ValueError("Semgrep local review scanner version differs")

        def committed_record(name):
            # Immutable current Git tree address, not SHA1 as a security hash.
            local_review.review_path(name)
            entry = subprocess.run([git, "ls-tree", "-l", "-z", commit, "--", name], check=True, **options).stdout
            metadata, separator, filename = entry.partition(b"\t")
            fields = metadata.split()
            if (
                not separator
                or filename != name.encode("utf-8") + b"\0"
                or len(fields) != 4
                or fields[0] not in (b"100644", b"100755")
                or fields[1] != b"blob"
                or re.fullmatch(rb"[0-9a-f]{40}", fields[2]) is None
                or not fields[3].isdigit()
            ):
                raise ValueError("Semgrep local review committed source metadata differs")
            raw = blob(name)
            if int(fields[3]) != len(raw) or len(raw) > local_review.MAX_FILE:
                raise ValueError("Semgrep local review committed source extent differs")
            return fields[0].decode("ascii"), fields[2].decode("ascii"), raw

        local_admitted = local_review.compare_local_scope(
            decisions, sarif_keys, rows, committed_record, lambda name: source_digest(root, name), commit
        )
        current_head()

    admitted = []
    for rule, path, start_line, start_column, end_line, end_column in sarif_keys:
        if (rule, path, start_line, start_column, end_line, end_column) in local_admitted:
            continue
        matching = [
            row
            for row in rows
            if (
                row["rule"],
                row["path"],
                *(int(row[key]) for key in ("start_line", "start_column", "end_line", "end_column")),
            )
            == (rule, path, start_line, start_column, end_line, end_column)
        ]
        if len(matching) != 1:
            raise ValueError(f"Semgrep finding has no unique exact review: {rule} at {path}:{start_line}")
        row = matching[0]
        if not current_context_matches(row, blob) or any(
            source_digest(root, name) != hashlib.sha256(blob(name).replace(b"\r\n", b"\n")).hexdigest()
            for name in row["context_paths"].split("|")
        ):
            raise ValueError(f"Semgrep review has stale source or scanner context: {row['alert']}")
        admitted.append(int(row["alert"]))
    if local_review_receipt is not None:
        local_review_receipt.extend(sorted(local_admitted.values()))
    return sorted(admitted)


# Purpose: Run the exact-source gate over the two raw outputs of one Semgrep process.
# Inputs: Paths to bounded reports, full commit/repository and preserved scanner exit.
# Outputs: Metadata-only receipt or a nonzero status with no raw source excerpt.
def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--json-report", type=Path, required=True)
    parser.add_argument("--sarif-report", type=Path, required=True)
    parser.add_argument("--scanner-exit", type=int, required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--repository", required=True)
    args = parser.parse_args()
    report, sarif = read_report(args.json_report), read_report(args.sarif_report)
    local_receipt = [] if args.repository == local_review.REPOSITORY else None
    admitted = admit_scan(
        args.root,
        args.commit,
        args.repository,
        report,
        sarif,
        args.scanner_exit,
        emit_locators=True,
        local_review_receipt=local_receipt,
    )
    receipt = {"scanner": "Semgrep OSS", "findings": len(report["results"]), "reviewed_alerts": admitted}
    if local_receipt is not None:
        receipt["reviewed_local_scan_locators"] = local_receipt
    print(json.dumps(receipt))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
