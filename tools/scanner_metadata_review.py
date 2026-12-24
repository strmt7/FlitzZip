"""Retain raw reports and distinguish metadata, current false positives and historical reviews."""

from __future__ import annotations

import argparse
import csv
import hashlib
import io
import json
import re
import subprocess
from pathlib import Path

from tools.executable_path import executable_path
from tools.scanner_hosted_review import (
    match_current_false_positives,
    match_historical_hosted_alerts,
    read_hosted_policy,
)

POLICY = Path(".github/scanner-metadata-reviews.csv")
FIELDS = ("path", "rule", "input_sha256", "public_sha256", "evidence")
TYPED_FIELDS = ("path", "rule", "input_sha256", "public_value", "value_kind", "evidence")
MAX_POLICY_BYTES = 64 * 1024
MAX_REVIEWS = 256
METADATA_PATH = re.compile(
    r"(?:\.github/gitleaks\.toml|docs/benchmarks/corpora/[^/]+\.json"
    r"|tools/benchmark_permissions\.json|docs/licenses/development-notices\.json"
    r"|tools/native-coverage-toolchain\.json"
    r"|tools/hip-coverage-toolchain\.json"
    r"|\.github/requirements/semgrep-distribution\.json"
    r"|third_party/upstream/nltk/[0-9]+\.[0-9]+\.[0-9]+(?:-rc[1-9][0-9]*)?/distribution\.json"
    r"|\.github/scanner-secret-reviews(?:-crawl4ai(?:-tests)?)?\.json)"
)
COMMIT_METADATA_PATH = re.compile(r"third_party/upstream/nltk/([a-f0-9]{40})/build\.json")
CORPUS_COMMIT_PATHS = (
    "docs/benchmarks/corpora/neutron-public-corpora.json",
    "tools/benchmark_permissions.json",
)
TOOLCHAIN_COMMIT_PATH = "tools/hip-coverage-toolchain.json"
SOURCE_POLICY = Path(".github/scanner-source-reviews.csv")
SOURCE_FIELDS = ("path", "rule", "input_sha256", "startLine", "startColumn", "endLine", "endColumn", "evidence")
SOURCE_EVIDENCE = "docs/security-source-finding-review-2026-10-04.md"
SDK_SOURCE = "third_party/lzma_sdk/C/CpuArch.h"
SDK_EVIDENCE = "docs/security-sdk-finding-review-2026-10-04.md"
SOURCE_TOOL_VERSION = "1.0.100+ea92e6f3cc"
MAX_SOURCE_REVIEWS = 27
SOURCE_PATH = re.compile(
    r"(?:cmake/Zstd(?:CoverSelection|Legacy(?:StreamV0[567]|LiteralsV0[567]|HistoryV0[567]))\.c"
    r"|tests/zstd/sanitizers/asan_control\.cpp|third_party/lzma_sdk/C/CpuArch\.h)"
)


# Purpose: Load only the maintainer-approved source review ledger without following redirected paths.
# Inputs: Checkout root. Outputs: Validated bounded CSV bytes; missing or redirected policy fails closed.
def read_source_policy(root: Path) -> bytes:
    path = root
    for part in SOURCE_POLICY.parts:
        path /= part
        if path.is_symlink() or path.is_junction():
            raise ValueError("Scanner source review policy crosses a reparse point")
    with path.open("rb") as stream:
        payload = stream.read(MAX_POLICY_BYTES + 1)
    read_source_reviews(payload)
    return payload


# Purpose: Validate exact approved rule/source/region identities, with no wildcard or secret-rule admission.
# Inputs: Bounded CSV bytes. Outputs: At most 27 unique records; malformed or broader policy raises.
def read_source_reviews(payload: bytes) -> list[dict[str, str]]:
    if len(payload) > MAX_POLICY_BYTES:
        raise ValueError("Scanner source review policy exceeds its byte budget")
    reader = csv.DictReader(io.StringIO(payload.decode("utf-8")))
    if tuple(reader.fieldnames or ()) != SOURCE_FIELDS:
        raise ValueError("Scanner source review fields differ from the approved contract")
    rows, seen, counts = [], set(), {SOURCE_EVIDENCE: 0, SDK_EVIDENCE: 0}
    for row in reader:
        if (
            len(rows) >= MAX_SOURCE_REVIEWS
            or set(row) != set(SOURCE_FIELDS)
            or any(not value for value in row.values())
        ):
            raise ValueError("Scanner source review row is malformed or exceeds approved admission")
        if SOURCE_PATH.fullmatch(row["path"]) is None or row["rule"] not in ("DS121708", "DS161085", "DS154189"):
            raise ValueError("Source review path or rule is outside the maintainer-approved boundary")
        evidence = SDK_EVIDENCE if row["path"] == SDK_SOURCE else SOURCE_EVIDENCE
        counts[evidence] += 1
        if counts[evidence] > (6 if evidence == SDK_EVIDENCE else 21):
            raise ValueError("Source review exceeds the individually approved component counts")
        if row["path"] == SDK_SOURCE and row["rule"] != "DS121708":
            raise ValueError("SDK source review admits only the six approved fixed-width copy reports")
        if re.fullmatch(r"[0-9a-f]{64}", row["input_sha256"]) is None or row["evidence"] != evidence:
            raise ValueError("Source review requires an exact digest and approved evidence")
        if any(re.fullmatch(r"[1-9][0-9]{0,6}", row[key]) is None for key in SOURCE_FIELDS[3:7]):
            raise ValueError("Source review requires bounded positive region coordinates")
        if (int(row["endLine"]), int(row["endColumn"])) <= (int(row["startLine"]), int(row["startColumn"])):
            raise ValueError("Source review region must have a positive extent")
        identity = tuple(row[key] for key in SOURCE_FIELDS[:-1])
        if identity in seen:
            raise ValueError("Source review identity is duplicated")
        seen.add(identity)
        rows.append(row)
    return rows


# Purpose: Match one source finding to its approved normalized bytes and complete line/column region.
# Inputs: Frozen source root, raw finding and validated records. Outputs: Matching record or None; no report mutation.
def reviewed_source_finding(root: Path, finding: dict, rows: list[dict[str, str]]) -> dict | None:
    locations = finding.get("locations", [])
    if len(locations) != 1:
        return None
    physical = locations[0].get("physicalLocation", {})
    name = physical.get("artifactLocation", {}).get("uri", "").replace("\\", "/")
    region = physical.get("region", {})
    for row in rows:
        if row["path"] != name or row["rule"] != finding.get("ruleId"):
            continue
        if any(type(region.get(key)) is not int or region[key] != int(row[key]) for key in SOURCE_FIELDS[3:7]):
            continue
        path = root
        for part in Path(name).parts:
            path /= part
            if path.is_symlink() or path.is_junction():
                raise ValueError("Reviewed source crosses a reparse point")
        with path.open("rb") as stream:
            payload = stream.read(MAX_POLICY_BYTES + 1)
        if len(payload) > MAX_POLICY_BYTES:
            raise ValueError("Reviewed source exceeds its byte budget")
        if hashlib.sha256(payload.replace(b"\r\n", b"\n")).hexdigest() == row["input_sha256"]:
            return row
    return None


# Purpose: Bind admission to the published source bytes as well as the live checkout.
# Inputs: Root, full commit SHA and a validated exact review record. Outputs: True only for the bounded Git blob hash.
def committed_source_matches(root: Path, commit: str, row: dict[str, str]) -> bool:
    target = f"{commit}:{row['path']}"
    options = {"cwd": root, "capture_output": True, "timeout": 15}
    size = subprocess.run([executable_path("git"), "cat-file", "-s", target], check=True, **options).stdout.strip()
    if not size.isdigit() or int(size) > MAX_POLICY_BYTES:
        raise ValueError("Published reviewed source exceeds its byte budget")
    payload = subprocess.run([executable_path("git"), "show", target], check=True, **options).stdout
    return (
        len(payload) == int(size) and hashlib.sha256(payload.replace(b"\r\n", b"\n")).hexdigest() == row["input_sha256"]
    )


# Purpose: Match current hosted public metadata against its individually approved value and complete Git blob.
# Inputs: Validated alert inventory, full analyzed commit and the unchanged committed metadata ledger.
# Outputs: Exact metadata alert IDs only; source, tests, changed locations and stale identities are never admitted.
def match_current_metadata_alerts(root: Path, alerts: list[dict], commit: str, policy: bytes) -> list[int]:
    if re.fullmatch(r"[0-9a-f]{40}", commit) is None or len(alerts) > 20000:
        raise ValueError("Current metadata review requires a full commit and bounded inventory")
    rows = read_reviews(policy)
    ledger = {"path": POLICY.as_posix(), "input_sha256": hashlib.sha256(policy.replace(b"\r\n", b"\n")).hexdigest()}
    if not committed_source_matches(root, commit, ledger):
        raise ValueError("Metadata ledger differs from the requested commit")
    accepted, sources, seen = [], {}, set()
    for alert in alerts:
        number = alert.get("number")
        if type(number) is not int or number <= 0 or number in seen:
            raise ValueError("Current metadata review has an invalid or duplicate alert identity")
        seen.add(number)
        instance, tool = alert.get("most_recent_instance", {}), alert.get("tool", {})
        if (
            alert.get("state") not in ("open", "dismissed")
            or instance.get("state") != alert.get("state")
            or instance.get("commit_sha") != commit
            or instance.get("category") != "devskim"
            or tool.get("name") != "devskim"
            or tool.get("version") != SOURCE_TOOL_VERSION
        ):
            continue
        location = instance.get("location", {})
        name = location.get("path")
        candidates = [row for row in rows if row["path"] == name and row["rule"] == alert.get("rule", {}).get("id")]
        if not candidates:
            continue
        if name not in sources:
            options = {"cwd": root, "capture_output": True, "timeout": 15}
            size = subprocess.run(
                [executable_path("git"), "cat-file", "-s", f"{commit}:{name}"], check=True, **options
            ).stdout.strip()
            if not size.isdigit() or int(size) > MAX_POLICY_BYTES:
                raise ValueError("Current metadata source exceeds its byte budget")
            payload = subprocess.run([executable_path("git"), "show", f"{commit}:{name}"], check=True, **options).stdout
            if len(payload) != int(size):
                raise ValueError("Current metadata source has an inconsistent size")
            sources[name] = payload
        payload = sources[name]
        coordinates = [location.get(key) for key in ("start_line", "start_column", "end_line", "end_column")]
        if any(type(value) is not int for value in coordinates):
            continue
        start, column, end, end_column = coordinates
        lines = payload.decode("utf-8").splitlines(keepends=True)
        if start < 1 or start != end or start > len(lines):
            continue
        width = len(lines[start - 1].rstrip("\r\n").encode("utf-16-le")) // 2
        if not 0 <= column < end_column <= width:
            continue
        # This pinned DevSkim writer emits zero-based UTF-16 columns; GitHub retains them verbatim.
        offset = sum(len(line.encode("utf-16-le")) // 2 for line in lines[: start - 1]) + column
        region = {"charOffset": offset, "charLength": end_column - column}
        if any(public_value_matches(row, payload, region) for row in candidates):
            accepted.append(number)
    return accepted


# Purpose: Identify historical source review matches without establishing remediation or acceptance.
# Inputs: Root, complete alerts, historical analysis commit and ledger. Outputs: Informational matched IDs only.
def match_historical_source_alerts(root: Path, alerts: list[dict], commit: str, policy: bytes) -> list[int]:
    if re.fullmatch(r"[0-9a-f]{40}", commit) is None or len(alerts) > 20000:
        raise ValueError("Hosted source review requires a full commit and bounded inventory")
    rows = read_source_reviews(policy)
    accepted, identities = [], {}
    for alert in alerts:
        tool, instance = alert.get("tool", {}), alert.get("most_recent_instance", {})
        if alert.get("state") != "open" or tool.get("name") != "devskim" or tool.get("version") != SOURCE_TOOL_VERSION:
            continue
        if instance.get("commit_sha") != commit or instance.get("category") != "devskim":
            continue
        location = instance.get("location", {})
        finding = {
            "ruleId": alert.get("rule", {}).get("id"),
            "locations": [
                {
                    "physicalLocation": {
                        "artifactLocation": {"uri": location.get("path", "")},
                        "region": dict(
                            zip(
                                SOURCE_FIELDS[3:7],
                                (location.get(key) for key in ("start_line", "start_column", "end_line", "end_column")),
                                strict=True,
                            )
                        ),
                    }
                }
            ],
        }
        row = reviewed_source_finding(root, finding, rows)
        if row is None:
            continue
        identity = (row["path"], row["input_sha256"])
        if identity not in identities:
            identities[identity] = committed_source_matches(root, commit, row)
        if identities[identity] and type(alert.get("number")) is int and alert["number"] > 0:
            accepted.append(alert["number"])
    if len(set(accepted)) != len(accepted):
        raise ValueError("Hosted source review contains duplicate alert identities")
    return accepted


# Purpose: Report historical context or revalidate explicitly authorized current finding reviews.
# Inputs: A bounded raw alert snapshot and optional full commit.
# Outputs: Historical context or exact reviewed IDs; no disposition claims a production repair.
def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hosted-alerts", required=True, type=Path)
    parser.add_argument("--commit", default="")
    parser.add_argument("--current-metadata", action="store_true")
    parser.add_argument("--current-reviews", action="store_true")
    parser.add_argument("--repository", default="")
    arguments = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    with arguments.hosted_alerts.open("rb") as stream:
        payload = stream.read(16 * 1024**2 + 1)
    if len(payload) > 16 * 1024**2:
        raise ValueError("Hosted alert snapshot exceeds its byte budget")
    alerts = json.loads(payload.decode("utf-8-sig"))
    if not isinstance(alerts, list) or any(not isinstance(alert, dict) for alert in alerts):
        raise ValueError("Hosted source review requires a complete alert array")
    commit = arguments.commit
    if not commit:
        commit = subprocess.run(
            [executable_path("git"), "rev-parse", "HEAD"],
            cwd=root,
            check=True,
            capture_output=True,
            text=True,
            timeout=15,
        ).stdout.strip()
    if arguments.current_reviews:
        if re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", arguments.repository) is None:
            raise ValueError("Current finding review requires the audited repository")
        accepted = match_current_metadata_alerts(root, alerts, commit, read_policy(root))
        accepted += match_current_false_positives(root, alerts, commit, arguments.repository)
        if len(set(accepted)) != len(accepted):
            raise ValueError("Current finding reviews overlap")
        print(json.dumps({"reviewed_findings": sorted(accepted)}))
        return
    if arguments.current_metadata:
        accepted = match_current_metadata_alerts(root, alerts, commit, read_policy(root))
        print(json.dumps({"reviewed_metadata": sorted(accepted)}))
        return
    accepted = match_historical_source_alerts(root, alerts, commit, read_source_policy(root))
    accepted += match_historical_hosted_alerts(root, alerts, commit, read_hosted_policy(root))
    if len(set(accepted)) != len(accepted):
        raise ValueError("Hosted review ledgers contain overlapping alert identities")
    blocking = [alert["number"] for alert in alerts if alert.get("state") == "open"]
    print(
        json.dumps(
            {"historically_reviewed": sorted(accepted), "blocking": sorted(blocking), "unresolved_count": len(blocking)}
        )
    )


# Purpose: Freeze bounded review policy bytes without following filesystem redirects.
# Inputs: Checkout root. Outputs: Validated CSV bytes; reparse points, missing or malformed policy fail.
def read_policy(root: Path) -> bytes:
    path = root
    for part in POLICY.parts:
        path /= part
        if path.is_symlink() or path.is_junction():
            raise ValueError("Scanner metadata review policy crosses a reparse point")
    with path.open("rb") as stream:
        payload = stream.read(MAX_POLICY_BYTES + 1)
    read_reviews(payload)
    return payload


# Purpose: Admit exact reviewed public integrity records, never source/test code or general suppressions.
# Inputs: Bounded version-controlled CSV bytes. Outputs: Validated records; unknown fields, roles and values fail.
def read_reviews(payload: bytes) -> list[dict[str, str]]:
    if len(payload) > MAX_POLICY_BYTES:
        raise ValueError("Scanner metadata review policy exceeds its byte budget")
    reader = csv.DictReader(io.StringIO(payload.decode("utf-8")))
    fields = tuple(reader.fieldnames or ())
    if fields not in (FIELDS, TYPED_FIELDS):
        raise ValueError("Scanner metadata review fields differ from the explicit policy contract")
    reviews, seen = [], set()
    for row in reader:
        if len(reviews) >= MAX_REVIEWS or set(row) != set(fields) or any(not value for value in row.values()):
            raise ValueError("Scanner metadata review row is malformed or exceeds admission")
        if fields == FIELDS:
            row["public_value"] = row.pop("public_sha256")
            row["value_kind"] = "sha256"
        checksum = row["value_kind"] == "sha256" and METADATA_PATH.fullmatch(row["path"]) is not None
        commit_path = COMMIT_METADATA_PATH.fullmatch(row["path"])
        commit = row["value_kind"] == "git_commit" and (
            (commit_path is not None and commit_path[1] == row["public_value"])
            or row["path"] in (*CORPUS_COMMIT_PATHS, TOOLCHAIN_COMMIT_PATH)
        )
        if row["rule"] != "DS173237" or not (checksum or commit):
            raise ValueError("Only exact public integrity metadata can be reviewed; code and tests remain blocking")
        length = 64 if checksum else 40
        if (
            re.fullmatch(r"[0-9a-f]{64}", row["input_sha256"]) is None
            or re.fullmatch(r"[0-9a-f]{" + str(length) + r"}", row["public_value"]) is None
        ):
            raise ValueError("Scanner metadata review has an invalid digest")
        if row["evidence"] != "docs/security-code-scanning.md#finding-triage":
            raise ValueError("Scanner metadata review lacks the canonical provenance evidence")
        identity = (row["path"], row["rule"], row["public_value"])
        if identity in seen:
            raise ValueError("Scanner metadata review identity is duplicated")
        seen.add(identity)
        reviews.append(row)
    return reviews


def _benchmark_metadata_fields(pairs):
    """Reject duplicate JSON properties in an exact benchmark metadata source."""
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Duplicate benchmark metadata property")
        result[key] = value
    return result


def _benchmark_metadata_constant(_value):
    raise ValueError("Invalid benchmark metadata number")


def benchmark_public_value_matches(row: dict, payload: bytes, expected: str) -> bool:
    """Bind the existing active benchmark reviews to their exact public artifact roles."""
    try:
        text = payload.decode("utf-8")
        source = json.loads(
            text, object_pairs_hook=_benchmark_metadata_fields, parse_constant=_benchmark_metadata_constant
        )
    except ValueError:
        return False
    # The exact quoted value must be unique in the complete file, not also
    # present in an unrelated JSON field which could acquire the old review.
    if text.count(expected) != 1 or type(source) is not dict:
        return False
    if row["value_kind"] == "git_commit":
        return public_corpus_commit_matches(row, source)
    if row["value_kind"] != "sha256":
        return False
    subjects = source.get("subjects")
    seven_zip = subjects.get("7-Zip") if type(subjects) is dict else None
    if (
        type(seven_zip) is not dict
        or seven_zip.get("versions") != ["26.06"]
        or seven_zip.get("evidence")
        != ["https://www.7-zip.org/license.txt", "https://github.com/ip7z/7zip/releases/download/26.06/7z2606-extra.7z"]
    ):
        return False
    # These are the three existing independently reviewed public artifact
    # identities. Preserve their name→digest mapping, not just set membership:
    # a swapped executable/library must never inherit the old review.
    expected_binaries = {
        "7za.exe": "dd3757f31c97e33776f2590317d4fb12f2da075db3dbb1e3f94d0f2a01d84ffa",
        "7za.dll": "2fcf9cea76d55f16c8c9113b63ffb82c66e96bc679b22459436031c252916551",
        "7zxa.dll": "25b19512a0482bca7db4b3e000f41ebe25bed40225dee4ccb86417b7e35a4f57",
    }
    binaries = seven_zip.get("binaries")
    return (
        type(binaries) is dict and binaries == expected_binaries and row["public_value"] in expected_binaries.values()
    )


def public_value_matches(row: dict, payload: bytes, region: dict) -> bool:
    """Purpose: Bind public metadata to its exact role. Inputs: Approved row/source/region. Outputs: Exact match."""
    if hashlib.sha256(payload.replace(b"\r\n", b"\n")).hexdigest() != row["input_sha256"]:
        return False
    offset, length = region.get("charOffset"), region.get("charLength")
    expected = '"' + row["public_value"] + '"'
    if type(offset) is not int or offset < 0 or type(length) is not int or length != len(expected):
        return False
    units = payload.decode("utf-8").encode("utf-16-le")
    if units[offset * 2 : (offset + length) * 2].decode("utf-16-le") != expected:
        return False
    if row.get("path") == CORPUS_COMMIT_PATHS[1]:
        return benchmark_public_value_matches(row, payload, expected)
    if row.get("path") == TOOLCHAIN_COMMIT_PATH:
        from tools.hip_coverage_toolchain import parse_toolchain

        try:
            source = parse_toolchain(payload)
            value = source["revision"] if row["value_kind"] == "git_commit" else source["zlib"]["sha256"]
            return value == row["public_value"]
        except ValueError:
            return False
    if row["value_kind"] == "git_commit":
        try:
            source = json.loads(payload)
        except ValueError:
            return False
        value = row["public_value"]
        if row["path"] in CORPUS_COMMIT_PATHS:
            return public_corpus_commit_matches(row, source)
        return (
            isinstance(source, dict)
            and source.get("project") == "nltk"
            and source.get("commit") == value
            and source.get("source") == "nltk-source.zip"
            and source.get("url") == "https://codeload.github.com/nltk/nltk/zip/" + value
        )
    return True


def public_corpus_commit_matches(row: dict, source: dict) -> bool:
    """Purpose: Bind reviewed model provenance. Inputs: Exact row/JSON. Outputs: Official artifact role only."""
    if not isinstance(source, dict):
        return False
    value = row["public_value"]
    if row["path"] == CORPUS_COMMIT_PATHS[0]:
        model = source.get("Pythia14M")
        return (
            isinstance(model, dict)
            and model.get("revision") == value
            and model.get("source_kind") == "file"
            and model.get("file_name") == "model.safetensors"
            and model.get("url") == f"https://huggingface.co/EleutherAI/pythia-14m/resolve/{value}/model.safetensors"
        )
    subjects = source.get("subjects")
    model = subjects.get("Pythia14M") if isinstance(subjects, dict) else None
    return (
        row["path"] == CORPUS_COMMIT_PATHS[1]
        and isinstance(model, dict)
        and model.get("versions") == [value]
        and isinstance(model.get("evidence"), list)
        and "https://github.com/EleutherAI/pythia" in model["evidence"]
        and "https://huggingface.co/EleutherAI/pythia-14m" in model["evidence"]
    )


# Purpose: Retain historical source review context while keeping every source finding blocking.
# Inputs: Frozen input root, complete raw report and frozen review policy.
# Outputs: Metadata identities, informational source identities and unresolved count; raw SARIF is unchanged.
def review_findings(root: Path, report: Path, policy: bytes, source_policy: bytes | None = None) -> dict:
    reviews = read_reviews(policy)
    source_reviews = read_source_reviews(source_policy) if source_policy is not None else []
    data = json.loads(report.read_text(encoding="utf-8-sig"))
    reviewed, reviewed_source, unresolved = [], [], 0
    for run_index, run in enumerate(data["runs"]):
        for index, finding in enumerate(run["results"]):
            locations = finding.get("locations", [])
            physical = locations[0].get("physicalLocation", {}) if len(locations) == 1 else {}
            name = physical.get("artifactLocation", {}).get("uri", "").replace("\\", "/")
            candidates = [row for row in reviews if row["path"] == name and row["rule"] == finding.get("ruleId")]
            accepted = False
            if candidates:
                payload = (root / name).read_bytes()
                digest = hashlib.sha256(payload.replace(b"\r\n", b"\n")).hexdigest()
                region = physical.get("region", {})
                accepted = any(public_value_matches(row, payload, region) for row in candidates)
            if accepted:
                reviewed.append(
                    {
                        "path": name,
                        "rule": finding["ruleId"],
                        "run_index": run_index,
                        "result_index": index,
                        "input_sha256": digest,
                        "evidence": candidates[0]["evidence"],
                    }
                )
            elif (source_row := reviewed_source_finding(root, finding, source_reviews)) is not None:
                reviewed_source.append({**source_row, "run_index": run_index, "result_index": index})
                unresolved += 1
            else:
                unresolved += 1
    return {"reviewed_metadata": reviewed, "reviewed_source": reviewed_source, "unresolved_count": unresolved}


if __name__ == "__main__":
    main()
