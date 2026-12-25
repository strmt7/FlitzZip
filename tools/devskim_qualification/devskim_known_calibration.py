"""Fixed noncredential DevSkim known-calibration observer.

The outer actor independently verifies package, runtime, owned synthetic Git
revision, source and raw report custody and supplies its actual native Git
identity context. This function never starts a scanner, publishes reports,
authorizes categories or makes a product/security coverage claim.
"""

import hashlib
import re
from collections import Counter

import devskim_lossless_sharder as shard
import devskim_shadow_join as join
import devskim_source_geometry as geo

from tools import devskim_report as normalizer

DRIVER = ("devskim", "Microsoft DevSkim Command Line Interface", "1.0.100+ea92e6f3cc")
PUBLIC_DIGEST = hashlib.sha256(b"Flitz DevSkim known noncredential public calibration specimen v1\n").hexdigest()
assert PUBLIC_DIGEST == "07be4382c12193f95b741f948aa5f88a9d1477258011efacbc2b74b995f162c8"
MAX_CALIBRATION_REPORT = 1024 * 1024
ARMS = ("positive", "negative", "mixed")


def need(ok, label):
    if not ok:
        raise ValueError(label)


def fixture_sources(arm: str) -> dict[str, bytes]:
    """Original authored inert source specimens. No source is ever executed."""
    need(type(arm) is str and arm in ARMS, "calibration-arm")
    positive = {
        "src/hash.cpp": b"void sample() { MD5(); }\n",
        "tools/hash.py": b"value = md5.new()\n",
        "fixtures/digest.json": ('{"source_sha256":"' + PUBLIC_DIGEST + '"}\n').encode("ascii"),
    }
    negative = {
        "src/hash.cpp": b"void sample() { SHA256(); }\n",
        "tools/hash.py": b"value = hashlib.sha256()\n",
        "fixtures/digest.json": b'{"source_sha256":"not-a-digest"}\n',
    }
    if arm == "positive":
        return positive
    if arm == "negative":
        return negative
    return {**{"positive/" + k: v for k, v in positive.items()}, **{"negative/" + k: v for k, v in negative.items()}}


def expected_locations(arm: str) -> tuple[tuple, ...]:
    need(type(arm) is str and arm in ARMS, "calibration-arm")
    if arm == "negative":
        return ()
    prefix = "positive/" if arm == "mixed" else ""
    # Independently calculated from exact source literal and immutable rule
    # patterns, not from observed coordinates. Offsets/lengths are UTF16 units
    # (all specimens ASCII), columns checked separately by pinned geometry.
    return (
        (prefix + "src/hash.cpp", "DS126858", 16, 3, "cpp"),
        (prefix + "tools/hash.py", "DS196098", 8, 8, "python"),
        (prefix + "fixtures/digest.json", "DS173237", 17, 66, "json"),
    )


def observe_known(
    *,
    arm: str,
    synthetic_revision: str,
    driver: tuple,
    source_before: dict,
    source_after: dict,
    rule_profile: bytes,
    language_profile: bytes,
    raw: bytes,
    native_git,
) -> dict:
    expected_sources = fixture_sources(arm)
    expected_results = expected_locations(arm)
    need(
        type(synthetic_revision) is str
        and re.fullmatch(r"[a-f0-9]{40}", synthetic_revision) is not None
        and synthetic_revision != "0" * 40,
        "calibration-revision",
    )
    need(
        type(driver) is tuple and all(type(value) is str for value in driver) and driver == DRIVER,
        "calibration-producer",
    )
    for source in (source_before, source_after):
        need(
            type(source) is dict
            and all(type(k) is str and type(v) is bytes for k, v in source.items())
            and source == expected_sources,
            "calibration-source-parity",
        )
    need(type(raw) is bytes and 0 < len(raw) <= MAX_CALIBRATION_REPORT, "calibration-report-budget")
    report = shard.decode_report(raw)
    # Reuse the exact current excerpt normalizer, not a new scanner disposition.
    removed = normalizer.prepare_report(report)
    need(removed == len(expected_results), "calibration-empty-excerpts")
    shard.fields(report, {"version", "runs"}, {"version", "$schema", "runs"}, "calibration-envelope")
    need(
        report["version"] == "2.1.0"
        and report.get("$schema", shard.SCHEMA_URI) == shard.SCHEMA_URI
        and type(report["runs"]) is list
        and len(report["runs"]) == 1,
        "calibration-envelope",
    )
    run = shard.fields(
        report["runs"][0],
        {"tool", "columnKind", "versionControlProvenance"},
        {"tool", "columnKind", "versionControlProvenance", "results"},
        "calibration-run",
    )
    need(type(run["columnKind"]) is str and run["columnKind"] == "utf16CodeUnits", "calibration-column-kind")
    # Local synthetic repository has no origin/remote. Its true new commit is
    # admitted by the outer actor; this is never the product public SHA.
    need(
        run["versionControlProvenance"] == [{"branch": "calibration", "revisionId": synthetic_revision}],
        "calibration-provenance",
    )
    tool = shard.fields(run["tool"], {"driver"}, {"driver"}, "calibration-tool")
    header = dict(zip(("name", "fullName", "version"), DRIVER, strict=True))
    header["informationUri"] = "https://github.com/microsoft/DevSkim/"
    producer = tool["driver"]
    need(
        type(producer) is dict and {k: v for k, v in producer.items() if k != "rules"} == header,
        "calibration-static-driver",
    )
    permit_rows = join.exact_rule_profile(rule_profile)
    permits = {row.identity: row for row in permit_rows}
    descriptors = producer.get("rules", [])
    expected_rule_ids = {row[1] for row in expected_results}
    need(type(descriptors) is list and len(descriptors) == len(expected_rule_ids), "calibration-rule-count")
    ids = []
    for descriptor in descriptors:
        need(
            type(descriptor) is dict
            and type(descriptor.get("id")) is str
            and descriptor["id"] in expected_rule_ids
            and descriptor["id"] not in ids,
            "calibration-rule",
        )
        identity = descriptor["id"]
        permit = permits[identity]
        need(
            shard.digest(shard.canonical(descriptor)) in (permit.descriptor_sha256,) + permit.descriptor_alternates,
            "calibration-rule-descriptor",
        )
        ids.append(identity)
    need(set(ids) == expected_rule_ids, "calibration-rule-conservation")
    roster = tuple(
        geo.SourceIdentity(path, geo.native_blob(expected_sources[path], 40, native_git))
        for path in sorted(expected_sources)
    )
    profile = geo.build_profile(roster, expected_sources, language_profile, native_git)
    need(
        profile.source_roles == profile.permitted_sources == len(expected_sources)
        and profile.unknown_languages == profile.unsupported_text == 0,
        "calibration-source-profile",
    )
    sources = {}
    for geometry in profile.geometries:
        sources[geometry.path] = shard.SourcePermit(
            geometry.path,
            geometry.path,
            geometry.blob,
            geometry.max_line,
            max(1, geometry.max_column),
            geometry.units,
            (geometry.language,),
        )
    results = run.get("results", [])
    need(type(results) is list and len(results) == len(expected_results), "calibration-result-count")
    geo.validate_results(report, profile)
    actual = []
    for result in results:
        # Pure closed result/template check, no shard generation or publication.
        shard.result_slot(result, permits, ids, set(ids), sources, {})
        physical = result["locations"][0]["physicalLocation"]
        region = physical["region"]
        actual.append(
            (
                physical["artifactLocation"]["uri"],
                result["ruleId"],
                region["charOffset"],
                region["charLength"],
                region["sourceLanguage"],
            )
        )
    need(Counter(actual) == Counter(expected_results), "calibration-known-result-conservation")
    return {
        "schema": "flitz-devskim-known-calibration/1",
        "state": "KNOWN_FIXTURE_ONLY",
        "arm": arm,
        "source_roles": len(expected_sources),
        "results": len(results),
        "rule_descriptors": len(ids),
        "empty_excerpts_removed": removed,
        "coverage": "UNASSESSED",
        "partition_authorized": False,
    }


def public_receipt(value: dict) -> dict:
    need(
        type(value) is dict
        and set(value)
        == {
            "schema",
            "state",
            "arm",
            "source_roles",
            "results",
            "rule_descriptors",
            "empty_excerpts_removed",
            "coverage",
            "partition_authorized",
        },
        "calibration-receipt",
    )
    arm = value["arm"]
    need(
        type(arm) is str
        and arm in ARMS
        and all(type(value[key]) is str for key in ("schema", "state", "coverage"))
        and value["schema"] == "flitz-devskim-known-calibration/1"
        and value["state"] == "KNOWN_FIXTURE_ONLY"
        and value["coverage"] == "UNASSESSED"
        and value["partition_authorized"] is False,
        "calibration-receipt",
    )
    findings, roles = (0 if arm == "negative" else 3), (6 if arm == "mixed" else 3)
    for key, expected in (
        ("source_roles", roles),
        ("results", findings),
        ("rule_descriptors", findings),
        ("empty_excerpts_removed", findings),
    ):
        need(type(value[key]) is int and value[key] == expected, "calibration-receipt")
    return dict(value)
