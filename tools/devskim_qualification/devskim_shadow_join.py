"""Private DevSkim same-job shadow semantics; no upload or logging.

The outer actor independently binds source/installed/producer/report custody
and supplies the qualified actual native Git identity context. This module
cannot establish actor identity, coverage or authorize native categories.
It never returns SARIF or digests.
"""

from __future__ import annotations

import hashlib
import json
import re
from dataclasses import dataclass

import devskim_lossless_sharder as shard
import devskim_package_metadata as package
import devskim_source_geometry as geo

from tools import devskim_report as normalizer

RULE_BYTES = 31952
RULE_SHA = "93b6df8ff152b2e8b2be7d92b0e567ca4f102139008f4c4869961d7e4ce43c03"
REPOSITORY = "https://github.com/strmt7/FlitzZip"


class Hold(ValueError):
    """Fixed diagnostic only; no source or report-derived text."""


def need(test, label):
    if not test:
        raise Hold(label)


@dataclass(frozen=True)
class GitContext:
    repository: str
    event: str
    ref: str
    revision: str
    head: str
    local_branch: str | None
    remote_url: str


@dataclass(frozen=True)
class SourceSnapshot:
    roster: tuple[geo.SourceIdentity, ...]
    canonical: dict[str, bytes]
    checkout: dict[str, bytes]
    attrs: tuple[geo.CheckoutPermit, ...]


def expected_provenance(context: GitContext) -> list[dict]:
    need(
        type(context) is GitContext
        and all(
            type(x) is str
            for x in (
                context.repository,
                context.event,
                context.ref,
                context.revision,
                context.head,
                context.remote_url,
            )
        )
        and context.repository == "strmt7/FlitzZip"
        and context.event == "push"
        and context.ref == "refs/heads/main"
        and re.fullmatch(r"[a-f0-9]{40}", context.revision) is not None
        and context.revision != "0" * 40
        and context.head == context.revision
        and (context.local_branch is None or (type(context.local_branch) is str and context.local_branch == "main"))
        and context.remote_url in (REPOSITORY, REPOSITORY + ".git"),
        "independent-current-git-context",
    )
    # Exact DevSkim AnalyzeCommand uses LibGit2Sharp repo.Head.FriendlyName,
    # first (outer requires unique origin) remote URL, and current HEAD commit.
    # DetachedHead in pinned LibGit2Sharp 0.31.0 explicitly names "(no branch)".
    return [
        {
            "branch": context.local_branch if context.local_branch is not None else "(no branch)",
            "repositoryUri": context.remote_url,
            "revisionId": context.revision,
        }
    ]


def exact_rule_profile(raw: bytes) -> tuple[shard.RulePermit, ...]:
    need(
        type(raw) is bytes and len(raw) == RULE_BYTES and hashlib.sha256(raw).hexdigest() == RULE_SHA,
        "independent-rules-pin",
    )
    body = json.loads(raw, object_pairs_hook=shard.unique_fields, parse_constant=shard.reject_constant)
    need(
        type(body) is dict
        and body.keys() == {"status", "ruleSourceTag", "sdkTag", "rules"}
        and body["status"] == "EXPECTED_STATIC_RULE_DIGESTS_ONLY_ACTUAL_PRODUCER_SHAPE_UNVERIFIED"
        and body["ruleSourceTag"] == "ea92e6f3cc1a1482c39afbe2060aba7f77b74c48"
        and body["sdkTag"] == "fd35e22bfeea1e8bb27a03195186305783638339"
        and type(body["rules"]) is list
        and len(body["rules"]) == 154,
        "independent-rules-shape",
    )
    permits = []
    descriptors = templates = 0
    last = ""
    for row in body["rules"]:
        need(
            type(row) is dict
            and row.keys() == {"id", "descriptorSHA256s", "templateSHA256s"}
            and shard.rule_id(row["id"])
            and row["id"] > last
            and type(row["descriptorSHA256s"]) is list
            and 1 <= len(row["descriptorSHA256s"]) <= 2
            and type(row["templateSHA256s"]) is list
            and 1 <= len(row["templateSHA256s"]) <= 24,
            "independent-rule-row",
        )
        last = row["id"]
        d, t = tuple(row["descriptorSHA256s"]), tuple(row["templateSHA256s"])
        need(
            all(shard.hash_pin(x) for x in d + t) and tuple(sorted(set(d))) == d and tuple(sorted(set(t))) == t,
            "independent-rule-pin",
        )
        descriptors += len(d)
        templates += len(t)
        permits.append(shard.RulePermit(last, d[0], t[0], d[1:], t[1:]))
    need((descriptors, templates) == (155, 181), "independent-rule-conservation")
    return tuple(permits)


def make_profile(
    context: GitContext,
    geometry: geo.Profile,
    rules: tuple[shard.RulePermit, ...],
    producer: package.ProducerProjection,
) -> shard.Profile:
    provenance = expected_provenance(context)
    need(
        type(producer) is package.ProducerProjection
        and producer.frameworks == 3
        and producer.embedded_roles == 55
        and type(producer.driver) is tuple
        and len(producer.driver) == 3
        and all(type(x) is str for x in producer.driver),
        "independent-producer-profile",
    )
    name, full_name, version = producer.driver
    need(
        name == "devskim" and full_name == "Microsoft DevSkim Command Line Interface" and version,
        "independent-producer-profile",
    )
    header = {
        "name": name,
        "fullName": full_name,
        "version": version,
        "informationUri": "https://github.com/microsoft/DevSkim/",
    }
    sources = []
    for row in geometry.geometries:
        uri = shard.uri_for_path(row.path)
        need(uri == row.path, "coordinate-uri-parity")
        sources.append(
            shard.SourcePermit(
                row.path, uri, row.blob, row.max_line, max(1, row.max_column), row.units, (row.language,)
            )
        )
    return shard.Profile(
        REPOSITORY,
        context.revision,
        shard.digest(shard.canonical(header)),
        shard.digest(shard.canonical(provenance)),
        rules,
        tuple(sources),
    )


def compare_snapshots(before: SourceSnapshot, after: SourceSnapshot) -> None:
    for value in (before, after):
        need(
            type(value) is SourceSnapshot
            and type(value.roster) is tuple
            and 0 < len(value.roster) <= geo.MAX_SOURCES
            and type(value.attrs) is tuple
            and len(value.attrs) == len(value.roster)
            and all(
                type(row) is geo.SourceIdentity and type(row.path) is str and type(row.blob) is str
                for row in value.roster
            )
            and all(
                type(row) is geo.CheckoutPermit
                and all(
                    type(attr) is str
                    for attr in (row.path, row.text, row.eol, row.filter, row.working_tree_encoding, row.ident)
                )
                for row in value.attrs
            ),
            "source-snapshot-type",
        )
        for mapping in (value.canonical, value.checkout):
            need(
                type(mapping) is dict
                and len(mapping) == len(value.roster)
                and all(
                    type(k) is str and type(raw) is bytes and len(raw) <= geo.MAX_FILE_BYTES
                    for k, raw in mapping.items()
                )
                and sum(map(len, mapping.values())) <= geo.MAX_TOTAL_BYTES,
                "source-snapshot-type",
            )
    need(
        before.roster == after.roster
        and before.canonical == after.canonical
        and before.checkout == after.checkout
        and before.attrs == after.attrs,
        "source-pre-post-parity",
    )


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
    # No report may supply source names, rule templates, producer identity,
    # packaged resources or provenance permits. No generated shard escapes.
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
    # No content/payload, report digest, path/rule/version identity, command
    # output or exception text leaves this boundary. The outer renderer
    # independently checks fixed keys, bounds, and conservation before printing.
    return {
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


def public_receipt(value: dict) -> dict:
    """Independent value-free shape renderer; caller may print only this."""
    integer_bounds = {
        "package_frameworks": 3,
        "embedded_resource_roles": 55,
        "installed_framework_roles": 8192,
        "rule_permits": 154,
        "selected_public_roles": geo.MAX_SOURCES,
        "permitted_public_roles": geo.MAX_SOURCES,
        "unknown_language_roles": geo.MAX_SOURCES,
        "unsupported_text_roles": geo.MAX_SOURCES,
        "raw_findings": shard.MAX_RESULTS,
        "normalized_findings": shard.MAX_RESULTS,
        "exact_coordinate_findings": shard.MAX_RESULTS,
        "shadow_findings": shard.MAX_RESULTS,
        "empty_excerpt_removals": normalizer.MAX_NODES,
    }
    fixed = {
        "schema": "flitz-devskim-private-shadow/1",
        "state": "SEMANTIC_SHADOW_ONLY",
        "coverage": "UNASSESSED",
        "partition_authorized": False,
    }
    need(
        type(value) is dict
        and all(type(k) is str for k in value)
        and value.keys() == set(integer_bounds) | set(fixed) | {"shadow_category_counts"},
        "public-shadow-shape",
    )
    for key, expected in fixed.items():
        need(type(value[key]) is type(expected) and value[key] == expected, "public-shadow-fixed")
    for key, maximum in integer_bounds.items():
        need(type(value[key]) is int and 0 <= value[key] <= maximum, "public-shadow-count")
    need(
        value["package_frameworks"] == 3
        and value["embedded_resource_roles"] == 55
        and value["rule_permits"] == 154
        and value["installed_framework_roles"] >= 3
        and value["selected_public_roles"] > 0
        and value["selected_public_roles"]
        == value["permitted_public_roles"] + value["unknown_language_roles"] + value["unsupported_text_roles"],
        "public-shadow-authority-count",
    )
    counts = value["shadow_category_counts"]
    need(
        type(counts) is list
        and len(counts) == 8
        and all(type(n) is int and 0 <= n <= shard.MAX_SHARD_RESULTS for n in counts)
        and sum(counts)
        == value["raw_findings"]
        == value["normalized_findings"]
        == value["exact_coordinate_findings"]
        == value["shadow_findings"],
        "public-shadow-conservation",
    )
    return {**fixed, **{key: value[key] for key in integer_bounds}, "shadow_category_counts": list(counts)}
