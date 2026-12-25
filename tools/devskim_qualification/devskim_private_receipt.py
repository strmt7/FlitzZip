"""Private DevSkim aggregate and lossless occurrence receipt; no I/O or publication.

Only shadow_bundle() obtains the existing independently admitted source/producer
profile. The pure constructor is useful for synthetic controls and proves
semantic conservation, not origin authentication, coverage, or upload authority.
"""

from __future__ import annotations

import gzip
from collections import Counter
from copy import deepcopy
from dataclasses import asdict, dataclass, field

import devskim_lossless_sharder as shard
import devskim_package_metadata as package
import devskim_private_shadow_join as shadow

from tools import devskim_report as normalizer

MAX_MANIFEST_BYTES = 16 * 1024 * 1024
BUCKETS = (
    "production-src",
    "tests",
    "fuzz",
    "tools",
    "docs",
    "cmake",
    "github",
    "third-party",
    "root-or-other",
)
PREFIX_BUCKETS = {
    "src": "production-src",
    "tests": "tests",
    "fuzz": "fuzz",
    "tools": "tools",
    "docs": "docs",
    "cmake": "cmake",
    ".github": "github",
    "third_party": "third-party",
}


@dataclass(frozen=True)
class PrivateBundle:
    # Do not expose a report, manifest or occurrence digest through repr().
    raw: bytes = field(repr=False)
    normalized: bytes = field(repr=False)
    partition: shard.Partition = field(repr=False)
    manifest: bytes = field(repr=False)


def need(ok: bool, label: str) -> None:
    if not ok:
        raise shard.Held(label)


def body_pin(raw: bytes) -> dict:
    need(type(raw) is bytes, "private-body-type")
    return {"bytes": len(raw), "sha256": shard.digest(raw)}


def path_bucket(path: str) -> str:
    # Scope/navigation only; never classify severity, ownership or validity.
    shard.uri_for_path(path)
    first, separator, _ = path.partition("/")
    return PREFIX_BUCKETS.get(first, "root-or-other") if separator else "root-or-other"


def exact_normalization(raw_row: dict, row: dict) -> int:
    # Prove the complete one-to-one raw/normalized row mapping independently of
    # whole-report replay; the existing normalizer alone permits empty snippets.
    # The admitted normalized sharder shape requires exactly one physical region.
    need(type(raw_row) is dict and type(row) is dict, "private-row-type")
    copy = deepcopy(raw_row)
    try:
        region = copy["locations"][0]["physicalLocation"]["region"]
        present = "snippet" in region
        if present:
            normalizer.require_empty_snippet(region.pop("snippet"))
    except (ValueError, KeyError, TypeError, IndexError, AttributeError):
        raise shard.Held("private-raw-region") from None
    need(shard.canonical(copy) == shard.canonical(row), "private-row-normalization")
    return int(present)


def exact_report_parts(payload: bytes) -> tuple[dict, dict, list]:
    report = shard.decode_report(payload)
    need(type(report.get("runs")) is list and len(report["runs"]) == 1, "private-single-run")
    run = report["runs"][0]
    need(type(run) is dict and type(run.get("results", [])) is list, "private-result-roster")
    rows = run.get("results", [])
    need(len(rows) <= shard.MAX_RESULTS, "private-result-budget")
    return report, run, rows


def expected_categories() -> tuple[str, ...]:
    return tuple(f"{shard.CATEGORY_PREFIX}{slot:02d}" for slot in range(shard.SHARD_COUNT))


def _manifest(raw: bytes, normalized: bytes, profile: shard.Profile, partition: shard.Partition) -> bytes:
    # Whole replay establishes exact existing normalized bytes and explicitly
    # preserves the untouched raw body. It is not a new normalization policy.
    try:
        original = normalizer.observation_pair(raw, normalized)
    except (ValueError, TypeError, KeyError, IndexError, RecursionError, OverflowError):
        raise shard.Held("private-report-replay") from None
    raw_report, raw_run, raw_rows = exact_report_parts(raw)
    report, run, rows = exact_report_parts(normalized)
    del raw_report, raw_run
    need(
        len(raw_rows) == len(rows) == original["raw"]["results"] == original["normalized"]["results"],
        "private-row-conservation",
    )
    permits, sources, fingerprints = shard.admit_profile(profile)
    # The production caller already ran the complete existing sharder. Validate
    # every result again using the pinned permit, not a path or rule learned
    # from a supplied manifest or shard.
    driver = run["tool"]["driver"]
    reported = [item["id"] for item in driver.get("rules", [])]
    reported_set = set(reported)
    need(len(reported) == len(reported_set), "private-unique-reported-rules")
    need(type(partition) is shard.Partition and type(partition.shards) is tuple, "private-partition-type")
    cats = expected_categories()
    need(len(partition.shards) == len(cats) == 8, "private-category-roster")
    buckets = [[] for _ in cats]
    occurrences = []
    aggregate = Counter()
    raw_snippets = 0
    for ordinal, (raw_row, row) in enumerate(zip(raw_rows, rows, strict=True)):
        raw_snippets += exact_normalization(raw_row, row)
        slot = shard.result_slot(row, permits, reported, reported_set, sources, fingerprints)
        loc = row["locations"][0]["physicalLocation"]
        source = sources[loc["artifactLocation"]["uri"]]
        identity, level = row["ruleId"], row["level"]
        need(slot == shard.category_for(source.path, identity), "private-category-key")
        local = len(buckets[slot])
        need(local < shard.MAX_SHARD_RESULTS, "private-fixed-category-budget")
        buckets[slot].append(ordinal)
        occurrences.append(
            [
                ordinal,
                ordinal,
                cats[slot],
                local,
                shard.digest(shard.canonical(raw_row)),
                shard.digest(shard.canonical(row)),
                source.blob,
            ]
        )
        aggregate[(path_bucket(source.path), identity, level)] += 1
    need(raw_snippets == original["removed_empty_excerpts"], "private-raw-snippet-conservation")
    # Independent byte, metadata, ordinal and full-value parity with every
    # immutable shard; no row digest alone is treated as semantic equality.
    shard_rows = []
    rebuilt = []
    original_multiset = Counter(shard.canonical(row) for row in rows)
    restored_multiset = Counter()
    total_bytes = 0
    for slot, item in enumerate(partition.shards):
        need(
            type(item) is shard.Shard
            and type(item.category) is str
            and item.category == cats[slot]
            and type(item.payload) is bytes
            and type(item.findings) is int
            and type(item.compressed_bytes) is int
            and item.findings == len(buckets[slot]) <= shard.MAX_SHARD_RESULTS,
            "private-shard-role",
        )
        total_bytes += len(item.payload)
        need(
            0 < len(item.payload) <= shard.MAX_SHARD_BYTES
            and total_bytes <= shard.MAX_REPORT_BYTES
            and 0 < item.compressed_bytes <= shard.MAX_COMPRESSED_SHARD_BYTES
            and item.compressed_bytes == len(gzip.compress(item.payload, compresslevel=6, mtime=0)),
            "private-shard-byte-budget",
        )
        sr, sr_run, sr_rows = exact_report_parts(item.payload)
        need(
            shard.canonical({k: v for k, v in sr.items() if k != "runs"})
            == shard.canonical({k: v for k, v in report.items() if k != "runs"})
            and shard.canonical({k: v for k, v in sr_run.items() if k != "results"})
            == shard.canonical({k: v for k, v in run.items() if k != "results"})
            and "results" in sr_run
            and len(sr_rows) == item.findings,
            "private-shard-metadata",
        )
        for local, (ordinal, restored_row) in enumerate(zip(buckets[slot], sr_rows, strict=True)):
            expected = rows[ordinal]
            encoded = shard.canonical(restored_row)
            need(encoded == shard.canonical(expected), "private-shard-row-parity")
            occurrence = occurrences[ordinal]
            need(
                occurrence[:4] == [ordinal, ordinal, item.category, local] and occurrence[5] == shard.digest(encoded),
                "private-shard-ordinal",
            )
            restored_multiset[encoded] += 1
            rebuilt.append((ordinal, encoded))
        shard_rows.append(
            {
                "category": item.category,
                **body_pin(item.payload),
                "results": item.findings,
                "compressed_bytes": item.compressed_bytes,
            }
        )
    rebuilt.sort(key=lambda pair: pair[0])
    need(
        [i for i, _ in rebuilt] == list(range(len(rows)))
        and [row for _, row in rebuilt] == [shard.canonical(row) for row in rows]
        and restored_multiset == original_multiset,
        "private-exact-ordinal-multiset",
    )
    expected_receipt = {
        "schema": "flitz.devskim-shard-shape/1",
        "repository": profile.repository,
        "revision": profile.revision,
        "original_bytes": len(normalized),
        "original_sha256": shard.digest(normalized),
        "findings": len(rows),
        "categories": list(zip(cats, (row["results"] for row in shard_rows), strict=True)),
        "original_results_field": "results" in run,
        "conservation": "exact-semantic-multiset-and-ordinal",
        "coverage": "unassessed",
        "origin_authentication": "not-established-by-parser",
        "public_upload_authorized": False,
    }
    need(
        type(partition.receipt) is dict and shard.canonical(partition.receipt) == shard.canonical(expected_receipt),
        "private-partition-receipt",
    )
    bucket_totals = {name: 0 for name in BUCKETS}
    cells = []
    for (name, identity, level), count in sorted(aggregate.items()):
        bucket_totals[name] += count
        cells.append([name, identity, level, count])
    need(
        sum(bucket_totals.values())
        == sum(cell[3] for cell in cells)
        == sum(row["results"] for row in shard_rows)
        == len(occurrences)
        == len(rows),
        "private-aggregate-conservation",
    )
    manifest = {
        "schema": "flitz.devskim-private-lossless-occurrences/1",
        "state": "PRIVATE_SEMANTIC_CUSTODY_ONLY",
        "coverage": "UNASSESSED",
        "origin_authentication": "not-established-by-parser",
        "public_upload_authorized": False,
        "legacy_category_mutation_authorized": False,
        "scope_buckets_are_navigation_only": True,
        "repository": profile.repository,
        "revision": profile.revision,
        "independent_profile_sha256": shard.digest(shard.canonical(asdict(profile))),
        "raw": body_pin(raw),
        "normalized": body_pin(normalized),
        "empty_excerpt_removals": raw_snippets,
        "raw_findings": len(raw_rows),
        "normalized_findings": len(rows),
        "fixed_categories": list(cats),
        "shards": shard_rows,
        "occurrence_columns": [
            "raw_ordinal",
            "normalized_ordinal",
            "category",
            "local_ordinal",
            "raw_canonical_row_sha256",
            "normalized_canonical_row_sha256",
            "source_native_blob",
        ],
        "occurrences": occurrences,
        "bucket_totals": bucket_totals,
        "aggregate_columns": ["source_scope", "rule_id", "reported_level", "occurrences"],
        "aggregate": cells,
    }
    encoded = shard.canonical(manifest)
    need(len(encoded) <= MAX_MANIFEST_BYTES, "private-manifest-budget")
    return encoded


def build_private_bundle(raw: bytes, normalized: bytes, profile: shard.Profile) -> PrivateBundle:
    """Pure semantic constructor; caller-supplied profile is not origin trust."""
    partition = shard.partition(normalized, profile)
    return PrivateBundle(raw, normalized, partition, _manifest(raw, normalized, profile, partition))


def verify_private_bundle(bundle: PrivateBundle, profile: shard.Profile) -> None:
    """Repeat complete partition and independently rederive exact private manifest."""
    need(type(bundle) is PrivateBundle and type(bundle.manifest) is bytes, "private-bundle-type")
    need(0 < len(bundle.manifest) <= MAX_MANIFEST_BYTES, "private-manifest-budget")
    actual = shard.partition(bundle.normalized, profile)
    # Check the supplied private object with exact typed/canonical comparisons
    # before ordinary dataclass equality (which alone would conflate bool/int).
    supplied = _manifest(bundle.raw, bundle.normalized, profile, bundle.partition)
    need(supplied == bundle.manifest, "private-manifest-parity")
    need(actual == bundle.partition, "private-repeated-partition")
    need(_manifest(bundle.raw, bundle.normalized, profile, actual) == supplied, "private-repeat-manifest")


def shadow_bundle(
    *,
    context_before: shadow.GitContext,
    context_after: shadow.GitContext,
    source_before: shadow.SourceSnapshot,
    source_after: shadow.SourceSnapshot,
    package_before: bytes,
    package_after: bytes,
    embedded_profile: bytes,
    tfm: str,
    installed_before: dict[str, package.BodyPin],
    installed_after: dict[str, package.BodyPin],
    rule_profile: bytes,
    language_profile: bytes,
    raw: bytes,
    normalized: bytes,
    native_git,
) -> PrivateBundle:
    """Exact existing producer/source admission, private result only.

    The external same-job actor still must establish source/package/process
    custody independently. This function never authorizes upload or coverage.
    """
    summary, profile, partition = shadow._admitted_shadow(
        context_before=context_before,
        context_after=context_after,
        source_before=source_before,
        source_after=source_after,
        package_before=package_before,
        package_after=package_after,
        embedded_profile=embedded_profile,
        tfm=tfm,
        installed_before=installed_before,
        installed_after=installed_after,
        rule_profile=rule_profile,
        language_profile=language_profile,
        raw=raw,
        normalized=normalized,
        native_git=native_git,
    )
    manifest = _manifest(raw, normalized, profile, partition)
    need(
        summary["raw_findings"]
        == summary["normalized_findings"]
        == summary["shadow_findings"]
        == partition.receipt["findings"]
        and summary["coverage"] == "UNASSESSED"
        and summary["partition_authorized"] is False,
        "private-shadow-join",
    )
    return PrivateBundle(raw, normalized, partition, manifest)
