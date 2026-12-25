"""Private DevSkim admission retaining the existing public shadow boundary.

Reuse the exact existing original profile/source types and helpers. Only this
private derivative retains the admitted partition in the same-job observer;
the existing public shadow module and known calibration remain unchanged.
"""

from __future__ import annotations

import devskim_lossless_sharder as shard
import devskim_package_metadata as package
import devskim_source_geometry as geo
from devskim_shadow_join import (
    GitContext,
    SourceSnapshot,
    compare_snapshots,
    exact_rule_profile,
    expected_provenance,
    make_profile,
    need,
)

from tools import devskim_report as normalizer


def _admitted_shadow(
    *,
    context_before: GitContext,
    context_after: GitContext,
    source_before: SourceSnapshot,
    source_after: SourceSnapshot,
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
) -> tuple[dict, shard.Profile, shard.Partition]:
    # No report may supply source names, rule templates, producer identity,
    # packaged resources or provenance permits. The caller must keep partition bytes private.
    expected_provenance(context_before)
    expected_provenance(context_after)
    need(context_before == context_after, "context-pre-post-parity")
    compare_snapshots(source_before, source_after)
    need(
        type(package_before) is bytes and type(package_after) is bytes and package_before == package_after,
        "package-pre-post-parity",
    )
    producer = package.inspect_package(package_before, embedded_profile, native_git)
    for mapping in (installed_before, installed_after):
        need(
            type(mapping) is dict
            and all(
                type(k) is str and type(pin) is package.BodyPin and type(pin.length) is int and type(pin.digest) is str
                for k, pin in mapping.items()
            ),
            "installed-snapshot-type",
        )
    installed_count = package.match_installed(producer, tfm, installed_before)
    need(
        package.match_installed(producer, tfm, installed_after) == installed_count
        and installed_before == installed_after,
        "installed-pre-post-parity",
    )
    rules = exact_rule_profile(rule_profile)
    geometry = geo.build_checkout_profile(
        source_before.roster,
        source_before.canonical,
        source_before.checkout,
        source_before.attrs,
        language_profile,
        native_git,
    )
    profile = make_profile(context_before, geometry, rules, producer)

    # Reuse the exact current normalizer replay, not an independent altered
    # publisher. It proves equality to normalized bytes, removing only the
    # already-authorized empty excerpts, not a result or metadata row.
    original = normalizer.observation_pair(raw, normalized)
    decoded = shard.decode_report(normalized)
    coordinates = geo.validate_results(decoded, geometry)
    partition = shard.partition(normalized, profile)
    counts = tuple(item.findings for item in partition.shards)
    need(
        len(counts) == 8
        and all(type(n) is int and 0 <= n <= shard.MAX_SHARD_RESULTS for n in counts)
        and sum(counts)
        == coordinates["exact_coordinate_rows"]
        == original["raw"]["results"]
        == original["normalized"]["results"]
        == partition.receipt["findings"],
        "shadow-conservation",
    )
    need(
        tuple(item.category for item in partition.shards) == tuple(f"devskim-lossless-v1-{i:02d}" for i in range(8)),
        "shadow-fixed-categories",
    )
    # The existing public receipt contains no content/payload, report digest,
    # path/rule/version identity, command output or exception text. The outer
    # renderer independently checks fixed keys, bounds and conservation.
    receipt = {
        "schema": "flitz-devskim-private-shadow/1",
        "state": "SEMANTIC_SHADOW_ONLY",
        "coverage": "UNASSESSED",
        "partition_authorized": False,
        "package_frameworks": producer.frameworks,
        "embedded_resource_roles": producer.embedded_roles,
        "installed_framework_roles": installed_count,
        "rule_permits": len(rules),
        "selected_public_roles": geometry.source_roles,
        "permitted_public_roles": geometry.permitted_sources,
        "unknown_language_roles": geometry.unknown_languages,
        "unsupported_text_roles": geometry.unsupported_text,
        "raw_findings": original["raw"]["results"],
        "normalized_findings": original["normalized"]["results"],
        "exact_coordinate_findings": coordinates["exact_coordinate_rows"],
        "shadow_findings": sum(counts),
        "shadow_category_counts": list(counts),
        "empty_excerpt_removals": original["removed_empty_excerpts"],
    }
    return receipt, profile, partition


def shadow_check(
    *,
    context_before: GitContext,
    context_after: GitContext,
    source_before: SourceSnapshot,
    source_after: SourceSnapshot,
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
) -> dict:
    # Private compatibility wrapper keeps the existing public aggregate shape.
    receipt, _, _ = _admitted_shadow(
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
    return receipt
