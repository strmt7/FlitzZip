"""Authored synthetic controls only, not DevSkim output or provider activity."""

import copy
import hashlib
import json
import unittest
from dataclasses import replace
from unittest import mock

import devskim_lossless_sharder as shard
import devskim_private_receipt as private
import devskim_private_shadow_join as shadow
import devskim_shadow_join as shared

from tools import devskim_report as normalizer

RULES = ("DS000001", "DS000002")
PATHS = ("src/a.cpp", "tests/b.cpp", "third_party/c.c", "docs/d.md", "root.txt")
DRIVER = {"name": "devskim", "version": "authored-synthetic"}
DESCRIPTORS = tuple({"id": rule, "name": f"synthetic-{index}"} for index, rule in enumerate(RULES))
TEMPLATES = (
    {"level": "warning", "message": {"text": "authored warning"}, "properties": {}},
    {"level": "error", "message": {"text": "authored error"}, "properties": {}},
)
ROWS = (
    (PATHS[0], RULES[0], 1),
    (PATHS[0], RULES[0], 1),
    (PATHS[0], RULES[0], 2),
    (PATHS[1], RULES[0], 1),
    (PATHS[2], RULES[1], 1),
    (PATHS[3], RULES[1], 1),
    (PATHS[4], RULES[0], 1),
)


def encoded(value):
    return json.dumps(value, ensure_ascii=True, allow_nan=False, separators=(",", ":")).encode("ascii")


def synthetic_profile():
    permits = tuple(
        shard.RulePermit(rule, shard.digest(shard.canonical(descriptor)), shard.digest(shard.canonical(template)))
        for rule, descriptor, template in zip(RULES, DESCRIPTORS, TEMPLATES, strict=True)
    )
    sources = []
    # Fixed independent native Git compatibility identities for exact synthetic path-label bytes.
    # Strong byte pins are the authority; the OIDs are fixture labels, not security hashes.
    native_fixtures = (
        (
            9,
            "855007862789351000bfda5e19b5964beff46ba535dd70d9cd50e6fa7b0d25c7",
            "adb0a4a0e11d0628e01b0429b25ede2eff290d13",
        ),
        (
            11,
            "a7cb5e01f81098279c74aa3276461978e38a732bc84482093b87300dd044efab",
            "449cbd768e42e67fdfc215b6f503ed8421102c3d",
        ),
        (
            15,
            "35f026a744a60e04152197a100257ea363a58292d8a544ab43d40a851500c0e1",
            "b9244af5856ac1bba765de5615442bae06e512cb",
        ),
        (
            9,
            "feb76f398f16b09d2a478d6fa3955dc0841931a57576b6290e4b7cf4e0eea280",
            "b53090ffa372a21396749ebad85d03323c280915",
        ),
        (
            8,
            "795d0f0bfaad937cb8e2d4ea9eaba7f64ce3882fa8c6e55e64652009d70bddae",
            "299266f7a61d8fe3d735c7c71f94e9f90e5d50a0",
        ),
    )
    for path, (size, digest, blob) in zip(PATHS, native_fixtures, strict=True):
        body = path.encode("ascii")
        if (len(body), hashlib.sha256(body).hexdigest()) != (size, digest):
            raise ValueError("fixed synthetic source identity")
        sources.append(shard.SourcePermit(path, path, blob, 8, 80, 512, ("cpp",)))
    return shard.Profile(
        "https://github.com/synthetic/private-receipt",
        "ab" * 20,
        shard.digest(shard.canonical(DRIVER)),
        shard.digest(shard.canonical(None)),
        permits,
        tuple(sources),
    )


def synthetic_report(rows=ROWS):
    driver = {**DRIVER, "rules": [copy.deepcopy(item) for item in DESCRIPTORS]}
    results = []
    for path, rule, line in rows:
        result = copy.deepcopy(TEMPLATES[RULES.index(rule)])
        result.update(
            {
                "ruleId": rule,
                "locations": [
                    {
                        "physicalLocation": {
                            "artifactLocation": {"uri": path},
                            "region": {
                                "startLine": line,
                                "endLine": line,
                                "startColumn": 1,
                                "endColumn": 3,
                                "sourceLanguage": "cpp",
                                "snippet": {"text": ""},
                            },
                        }
                    }
                ],
            }
        )
        results.append(result)
    return {
        "version": "2.1.0",
        "runs": [{"columnKind": "utf16CodeUnits", "tool": {"driver": driver}, "results": results}],
    }


def raw_normalized(report):
    raw = encoded(report)
    projected = copy.deepcopy(report)
    normalizer.prepare_report(projected)
    return raw, encoded(projected)


def build(rows=ROWS):
    profile = synthetic_profile()
    raw, normalized = raw_normalized(synthetic_report(rows))
    return private.build_private_bundle(raw, normalized, profile), profile


def manifest(bundle):
    return json.loads(bundle.manifest)


def slot_for(path, rule):
    # Independent reference, not a call to the production slot helper.
    return (
        hashlib.sha256(b"FlitzDevSkimShardV1\0" + path.encode("ascii") + b"\0" + rule.encode("ascii")).digest()[0] % 8
    )


class PrivateOccurrenceTests(unittest.TestCase):
    def test_exact_duplicate_order_source_scope_and_private_receipt(self):
        bundle, profile = build()
        private.verify_private_bundle(bundle, profile)
        obj = manifest(bundle)
        self.assertEqual(obj["raw"], {"bytes": len(bundle.raw), "sha256": hashlib.sha256(bundle.raw).hexdigest()})
        self.assertEqual(obj["normalized"]["sha256"], hashlib.sha256(bundle.normalized).hexdigest())
        self.assertEqual(obj["empty_excerpt_removals"], 7)
        self.assertEqual(obj["raw_findings"], 7)
        self.assertEqual(obj["normalized_findings"], 7)
        self.assertEqual(sum(row["results"] for row in obj["shards"]), 7)
        self.assertEqual(obj["fixed_categories"], [f"devskim-lossless-v1-{i:02d}" for i in range(8)])
        self.assertEqual(obj["bucket_totals"], dict(zip(private.BUCKETS, (3, 1, 0, 0, 1, 0, 0, 1, 1), strict=True)))
        self.assertEqual(sum(row[3] for row in obj["aggregate"]), 7)
        self.assertEqual(obj["occurrences"][0][4:], obj["occurrences"][1][4:])
        self.assertNotEqual(obj["occurrences"][0][:4], obj["occurrences"][1][:4])
        local = [0] * 8
        for ordinal, (path, rule, _) in enumerate(ROWS):
            slot = slot_for(path, rule)
            self.assertEqual(
                obj["occurrences"][ordinal][:4], [ordinal, ordinal, obj["fixed_categories"][slot], local[slot]]
            )
            local[slot] += 1
        self.assertEqual(local, [item["results"] for item in obj["shards"]])
        self.assertEqual(obj["coverage"], "UNASSESSED")
        self.assertIs(obj["public_upload_authorized"], False)
        self.assertIs(obj["legacy_category_mutation_authorized"], False)
        self.assertEqual(repr(bundle), "PrivateBundle()")

    def test_stable_category_across_line_movement_and_reordered_results(self):
        prior, profile = build()
        changed, changed_profile = build(tuple((p, r, 4) for p, r, _ in reversed(ROWS)))
        self.assertEqual(profile, changed_profile)
        self.assertEqual(
            [x[2] for x in manifest(changed)["occurrences"]],
            list(reversed([x[2] for x in manifest(prior)["occurrences"]])),
        )
        self.assertEqual(manifest(prior)["bucket_totals"], manifest(changed)["bucket_totals"])
        self.assertEqual(manifest(prior)["aggregate"], manifest(changed)["aggregate"])
        self.assertNotEqual(manifest(prior)["raw"]["sha256"], manifest(changed)["raw"]["sha256"])
        private.verify_private_bundle(changed, profile)
        self.assertEqual(private.path_bucket("src"), "root-or-other")

    def test_equal_count_altered_raw_or_normalized_row_holds(self):
        bundle, profile = build()
        changed = json.loads(bundle.raw)
        changed["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["region"]["startLine"] = 2
        with self.assertRaises(shard.Held):
            private.build_private_bundle(encoded(changed), bundle.normalized, profile)
        changed = json.loads(bundle.normalized)
        changed["runs"][0]["results"][0]["message"]["text"] = "altered"
        with self.assertRaises(shard.Held):
            private.build_private_bundle(bundle.raw, encoded(changed), profile)

    def test_manifest_missing_duplicate_wrong_category_and_local_ordinal_hold(self):
        bundle, profile = build()
        for change in ("missing", "duplicate", "category", "local", "digest", "authority"):
            with self.subTest(change=change):
                obj = manifest(bundle)
                if change == "missing":
                    obj["occurrences"].pop()
                elif change == "duplicate":
                    obj["occurrences"][1][0] = 0
                elif change == "category":
                    obj["occurrences"][0][2] = obj["fixed_categories"][(slot_for(PATHS[0], RULES[0]) + 1) % 8]
                elif change == "local":
                    obj["occurrences"][0][3] = 5
                elif change == "digest":
                    obj["occurrences"][0][4] = "0" * 64
                else:
                    obj["public_upload_authorized"] = True
                with self.assertRaises(shard.Held):
                    private.verify_private_bundle(replace(bundle, manifest=shard.canonical(obj)), profile)

    def test_equal_count_changed_shard_data_and_type_hold(self):
        bundle, profile = build()
        shards = list(bundle.partition.shards)
        index = next(i for i, item in enumerate(shards) if item.findings)
        body = json.loads(shards[index].payload)
        body["runs"][0]["results"][0]["message"]["text"] = "substitute"
        altered = replace(shards[index], payload=shard.canonical(body))
        for replacement in (
            altered,
            replace(shards[index], category="unapproved"),
            replace(shards[index], findings=True),
        ):
            changed = list(shards)
            changed[index] = replacement
            with self.assertRaises(shard.Held):
                private.verify_private_bundle(
                    replace(bundle, partition=replace(bundle.partition, shards=tuple(changed))), profile
                )

    def test_wrong_profile_descriptor_source_alias_rule_and_fingerprint_hold(self):
        bundle, profile = build()
        with self.assertRaises(shard.Held):
            private.build_private_bundle(bundle.raw, bundle.normalized, replace(profile, driver_header_sha256="0" * 64))
        for alias in ("src/../src/a.cpp", "src%2Fa.cpp", "src//a.cpp", "absent.cpp"):
            with self.subTest(alias=alias):
                doc = synthetic_report()
                doc["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["artifactLocation"]["uri"] = alias
                raw, normalized = raw_normalized(doc)
                with self.assertRaises(shard.Held):
                    private.build_private_bundle(raw, normalized, profile)
        doc = synthetic_report()
        doc["runs"][0]["results"][0]["ruleId"] = "DS999999"
        raw, normalized = raw_normalized(doc)
        with self.assertRaises(shard.Held):
            private.build_private_bundle(raw, normalized, profile)
        doc = synthetic_report()
        doc["runs"][0]["results"][0]["partialFingerprints"] = {"primaryLocationLineHash": "1234:1"}
        raw, normalized = raw_normalized(doc)
        with self.assertRaises(shard.Held):
            private.build_private_bundle(raw, normalized, profile)

    def test_disallowed_fixes_and_suppressions_are_not_removed(self):
        profile = synthetic_profile()
        for key, value in (
            ("fixes", [{"description": {"text": "not empty"}}]),
            ("suppressions", [{"kind": "inSource"}]),
        ):
            doc = synthetic_report()
            doc["runs"][0]["results"][0][key] = value
            raw, normalized = raw_normalized(doc)
            with self.assertRaises(shard.Held):
                private.build_private_bundle(raw, normalized, profile)

    def test_complete_zero_retains_all_eight_private_shards_without_upload_authority(self):
        bundle, profile = build(())
        private.verify_private_bundle(bundle, profile)
        obj = manifest(bundle)
        self.assertEqual(obj["raw_findings"], 0)
        self.assertEqual(obj["occurrences"], [])
        self.assertEqual(obj["aggregate"], [])
        self.assertEqual(list(obj["bucket_totals"].values()), [0] * len(private.BUCKETS))
        self.assertEqual([x["results"] for x in obj["shards"]], [0] * 8)
        self.assertIs(obj["public_upload_authorized"], False)
        self.assertIs(obj["legacy_category_mutation_authorized"], False)

    def test_fixed_category_overflow_holds_without_ranking_or_remap(self):
        rows = (ROWS[0],) * (shard.MAX_SHARD_RESULTS + 1)
        raw, normalized = raw_normalized(synthetic_report(rows))
        with self.assertRaises(shard.Held):
            private.build_private_bundle(raw, normalized, synthetic_profile())

    def test_duplicate_json_and_noninteger_payload_hold(self):
        bundle, profile = build()
        for bad in (b'{"version":"2.1.0","version":"2.1.0","runs":[]}', b'{"version":2.1,"runs":[]}'):
            with self.assertRaises(shard.Held):
                private.build_private_bundle(bundle.raw, bad, profile)

    def test_public_shadow_wrapper_unchanged_and_private_join_uses_exact_admission(self):
        self.assertIs(shadow.GitContext, shared.GitContext)
        self.assertIs(shadow.SourceSnapshot, shared.SourceSnapshot)
        self.assertIs(shadow.expected_provenance, shared.expected_provenance)
        self.assertIs(shadow.make_profile, shared.make_profile)
        # Mock only the pure admission boundary. No producer, source repository,
        # Git command, scanner, native tool, provider or real finding is used.
        bundle, profile = build()
        summary = {
            "raw_findings": 7,
            "normalized_findings": 7,
            "shadow_findings": 7,
            "coverage": "UNASSESSED",
            "partition_authorized": False,
        }
        args = {
            "context_before": None,
            "context_after": None,
            "source_before": None,
            "source_after": None,
            "package_before": b"",
            "package_after": b"",
            "embedded_profile": b"",
            "tfm": "",
            "installed_before": {},
            "installed_after": {},
            "rule_profile": b"",
            "language_profile": b"",
            "raw": bundle.raw,
            "normalized": bundle.normalized,
            "native_git": None,
        }
        with mock.patch.object(shadow, "_admitted_shadow", return_value=(summary, profile, bundle.partition)) as gate:
            self.assertIs(shadow.shadow_check(**args), summary)
            gate.assert_called_once_with(**args)
        with mock.patch.object(shadow, "_admitted_shadow", return_value=(summary, profile, bundle.partition)) as gate:
            observed = private.shadow_bundle(**args)
            gate.assert_called_once_with(**args)
            self.assertEqual(observed, bundle)
        denied = {**summary, "partition_authorized": True}
        with (
            mock.patch.object(shadow, "_admitted_shadow", return_value=(denied, profile, bundle.partition)),
            self.assertRaises(shard.Held),
        ):
            private.shadow_bundle(**args)


if __name__ == "__main__":
    unittest.main()
