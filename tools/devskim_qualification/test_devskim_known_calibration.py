"""Synthetic known fixture controls; these reports are intentionally not native scanner output."""

import copy
import hashlib
import json
import unittest
from pathlib import Path

import devskim_known_calibration as calibration

TEST_NATIVE = None
ROOT = Path(__file__).parent
RULES = (ROOT / "static_rule_profile.json").read_bytes()
LANGUAGES = (ROOT / "languages.json").read_bytes()
SYNTHETIC = (ROOT / "synthetic_rules.json").read_bytes()
assert len(SYNTHETIC) == 5151
assert hashlib.sha256(SYNTHETIC).hexdigest() == "7da9c995980e5d688d213e4ada14cd47ef367fcf2cf9e7dc907cf7eeab82126c"
METADATA = json.loads(SYNTHETIC)["rules"]
REVISION = "ab" * 20
DRIVER = ("devskim", "Microsoft DevSkim Command Line Interface", "1.0.100+ea92e6f3cc")
MATCHES = (
    ("src/hash.cpp", "DS126858", 16, 3, "cpp"),
    ("tools/hash.py", "DS196098", 8, 8, "python"),
    ("fixtures/digest.json", "DS173237", 17, 66, "json"),
)


def synthetic(arm, explicit_empty=False):
    matches = (
        MATCHES
        if arm == "positive"
        else (
            tuple(
                ("positive/" + path, rule, offset, length, language) for path, rule, offset, length, language in MATCHES
            )
            if arm == "mixed"
            else ()
        )
    )
    driver = {
        "name": DRIVER[0],
        "fullName": DRIVER[1],
        "version": DRIVER[2],
        "informationUri": "https://github.com/microsoft/DevSkim/",
    }
    run = {
        "columnKind": "utf16CodeUnits",
        "tool": {"driver": driver},
        "versionControlProvenance": [{"branch": "calibration", "revisionId": REVISION}],
    }
    if matches or explicit_empty:
        driver["rules"] = [copy.deepcopy(METADATA[row[1]]["descriptor"]) for row in matches]
        run["results"] = []
    for path, identity, offset, length, language in matches:
        item = copy.deepcopy(METADATA[identity]["template"])
        item.update(
            {
                "ruleId": identity,
                "locations": [
                    {
                        "physicalLocation": {
                            "artifactLocation": {"uri": path},
                            "region": {
                                "startLine": 1,
                                "endLine": 1,
                                "startColumn": offset,
                                "endColumn": offset + length,
                                "charOffset": offset,
                                "charLength": length,
                                "sourceLanguage": language,
                                "snippet": {},
                            },
                        }
                    }
                ],
            }
        )
        if identity != "DS173237":
            item["fixes"] = []
        run["results"].append(item)
    return {"version": "2.1.0", "runs": [run]}


def encoded(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def invoke(arm="positive", value=None, **changes):
    args = {
        "arm": arm,
        "synthetic_revision": REVISION,
        "driver": DRIVER,
        "source_before": calibration.fixture_sources(arm),
        "source_after": calibration.fixture_sources(arm),
        "rule_profile": RULES,
        "language_profile": LANGUAGES,
        "raw": encoded(synthetic(arm) if value is None else value),
        "native_git": TEST_NATIVE,
    }
    args.update(changes)
    return calibration.public_receipt(calibration.observe_known(**args))


class CalibrationFixture(unittest.TestCase):
    def test_known_independent_source_and_matches(self):
        positive = calibration.fixture_sources("positive")
        self.assertEqual(positive["src/hash.cpp"].index(b"MD5"), 16)
        self.assertEqual(positive["tools/hash.py"].index(b"md5.new("), 8)
        digest = hashlib.sha256(b"Flitz DevSkim known noncredential public calibration specimen v1\n").hexdigest()
        self.assertEqual(positive["fixtures/digest.json"].index(('"' + digest + '"').encode("ascii")), 17)
        self.assertEqual(calibration.expected_locations("positive"), MATCHES)
        self.assertEqual(calibration.expected_locations("negative"), ())
        self.assertEqual(len(calibration.fixture_sources("mixed")), 6)

    def test_three_intentionally_synthetic_cohorts(self):
        for arm, expected, sources in (("positive", 3, 3), ("negative", 0, 3), ("mixed", 3, 6)):
            receipt = invoke(arm)
            self.assertEqual(receipt["results"], expected)
            self.assertEqual(receipt["source_roles"], sources)
            self.assertEqual(receipt["coverage"], "UNASSESSED")
            self.assertIs(receipt["partition_authorized"], False)
        self.assertEqual(invoke("negative", synthetic("negative", explicit_empty=True))["results"], 0)

    def test_source_and_independent_identity_refusals(self):
        before = calibration.fixture_sources("positive")
        controls = (
            {"synthetic_revision": "0" * 40},
            {"synthetic_revision": 5},
            {"driver": DRIVER[:2] + ("other",)},
            {"driver": list(DRIVER)},
            {"source_before": dict(before, extra=b"x")},
            {"source_after": before | {"src/hash.cpp": b"changed"}},
            {"source_after": before | {"src/hash.cpp": bytearray(before["src/hash.cpp"])}},
            {"rule_profile": RULES + b" "},
            {"language_profile": LANGUAGES + b" "},
            {"raw": b'{"a":1,"a":1}'},
            {"raw": b""},
            {"raw": b"x" * (1024 * 1024 + 1)},
        )
        for changes in controls:
            with self.subTest(keys=tuple(changes)), self.assertRaises((ValueError, TypeError)):
                invoke(**changes)
        with self.assertRaises(ValueError):
            calibration.fixture_sources("unknown")

    def test_native_shape_and_known_result_refusals(self):
        def run(v):
            return v["runs"][0]

        def result(v):
            return run(v)["results"][0]

        def region(v):
            return result(v)["locations"][0]["physicalLocation"]["region"]

        def artifact(v):
            return result(v)["locations"][0]["physicalLocation"]["artifactLocation"]

        def descriptor(v):
            return run(v)["tool"]["driver"]["rules"][0]

        controls = (
            lambda v: v.update(extra=1),
            lambda v: run(v).pop("columnKind"),
            lambda v: run(v).update(columnKind="unicodeCodePoints"),
            lambda v: run(v)["versionControlProvenance"][0].update(repositoryUri="https://example.invalid"),
            lambda v: run(v)["versionControlProvenance"][0].update(revisionId="cd" * 20),
            lambda v: run(v)["tool"]["driver"].update(version="old"),
            lambda v: descriptor(v).update(name="altered"),
            lambda v: run(v)["tool"]["driver"]["rules"].pop(),
            lambda v: run(v)["tool"]["driver"]["rules"].append(copy.deepcopy(descriptor(v))),
            lambda v: run(v)["results"].pop(),
            lambda v: run(v)["results"].append(copy.deepcopy(result(v))),
            lambda v: result(v).update(ruleId="DS197836"),
            lambda v: result(v)["message"].update(text="altered"),
            lambda v: result(v).update(fixes=[{"changed": True}]),
            lambda v: result(v).update(partialFingerprints={"primaryLocationLineHash": "1:1"}),
            lambda v: artifact(v).update(uri="outside.cpp"),
            lambda v: region(v).update(charOffset=17, startColumn=17, endColumn=20),
            lambda v: region(v).update(startColumn=17),
            lambda v: region(v).update(sourceLanguage="python"),
            lambda v: region(v).update(snippet={"text": "not empty"}),
            lambda v: region(v).pop("snippet"),
            lambda v: region(v).update(charLength=True),
            lambda v: result(v).update(suppressions=[]),
            lambda v: run(v).update(invocations=[]),
        )
        for index, mutate in enumerate(controls):
            value = synthetic("positive")
            mutate(value)
            with self.subTest(index=index), self.assertRaises((ValueError, TypeError, KeyError)):
                invoke(value=value)
        with self.assertRaises((ValueError, TypeError)):
            invoke("negative", synthetic("positive"))

    def test_public_receipt_only_fixed_fields(self):
        receipt = invoke("positive")
        for changed in (
            receipt | {"raw": "private"},
            receipt | {"coverage": "COMPLETE"},
            receipt | {"partition_authorized": True},
            receipt | {"source_roles": True},
            receipt | {"results": 0},
            receipt | {"arm": "negative"},
            receipt | {"state": "PASS"},
            receipt | {"rule_descriptors": 2},
            receipt | {"empty_excerpts_removed": 1},
        ):
            with self.assertRaises(ValueError):
                calibration.public_receipt(changed)


if __name__ == "__main__":
    unittest.main()
