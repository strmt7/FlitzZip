"""Invented controls for same-run coverage summary; no network, Git or compiler launched."""

import copy
import io
import tempfile
import unittest
import zipfile
from pathlib import Path

import flitz_coverage_summary as cs
from flitz_coverage_produce import wire

CTX = {
    "repo": "strmt7/FlitzRAM",
    "head": "a" * 40,
    "run": 51,
    "attempt": 2,
    "repo_id": 88,
    "build": "failure",
}
ALLOWED = {
    "src/a.cpp": {"lines": 4},
    "src/b.hpp": {"lines": 6},
}
FIRST = b"SF:src/a.cpp\nDA:1,2\nDA:2,0\nLF:2\nLH:1\nend_of_record\n"
SECOND = b"SF:src/a.cpp\nDA:1,1\nDA:2,5\nLF:2\nLH:2\nend_of_record\n"


def metadata(lane="one"):
    return {
        "total_count": 1,
        "artifacts": [
            {
                "name": cs.artifact_name(CTX, lane),
                "expired": False,
                "id": 101,
                "size_in_bytes": 100,
                "digest": "sha256:" + "b" * 64,
                "workflow_run": {
                    "id": CTX["run"],
                    "repository_id": CTX["repo_id"],
                    "head_repository_id": CTX["repo_id"],
                    "head_branch": "main",
                    "head_sha": CTX["head"],
                },
            }
        ],
    }


def zipped(files):
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, body in files:
            archive.writestr(name, body)
    return stream.getvalue()


def bundle(lane, report):
    inv = {
        p: {"path": p, "class": "maintained", "language": "native", "lines": row["lines"]}
        for p, row in ALLOWED.items()
    }
    run = {"id": str(CTX["run"]), "attempt": CTX["attempt"], "job": "build"}
    identity = {"repo": "FlitzRAM", "head": CTX["head"], "lane": lane}
    profile = {"path": "merged.profdata", "bytes": 1, "sha256": "c" * 64}
    pin = {k: profile[k] for k in ("bytes", "sha256")}
    producer = identity | {
        "schema": "flitz-native-coverage-producer-v1",
        "state": "CAPTURE_COMPLETE",
        "config_sha256": "d" * 64,
        "scope_sha256": "e" * 64,
        "tools": {},
        "profdata": pin,
        "empty": pin,
        "observed": pin,
        "tests": {"registered": 2, "passed": 1, "skipped": 1},
        "upload": False,
        "actual_mount": False,
        "physical_gpu": False,
    }
    inventory = identity | {
        "schema": "flitz-coverage-source-inventory-v1",
        "run": run,
        "files": [inv[p] for p in sorted(inv)],
        "compiled_maintained_native": ["src/a.cpp"],
        "uncompiled_maintained_native": ["src/b.hpp"],
        "all_other_languages_and_platforms_not_counted": True,
    }
    data = cs.report_lines(report, inv)
    hits, lines = cs.fraction(data)
    totals = {
        "lines": lines,
        "lines_hit": hits,
        "branches": None,
        "branches_hit": None,
        "function_rows": 1,
        "function_rows_hit": 1,
    }
    receipt = identity | {
        "schema": "flitz-native-coverage-receipt-v2",
        "run": run,
        "producer_sha256": cs.digest(wire(producer)),
        "scope_sha256": producer["scope_sha256"],
        "compiler": {"id": "clang", "toolchain_sha256": cs.digest(wire(producer["tools"]))},
        "coverage_mode": "line-only-unique-da",
        "branches_uploaded": False,
        "counts_scoped_to_one_profile": True,
        "carryforward_allowed": False,
        "functions_uploaded": False,
        "upload_performed": False,
        "report_bytes": len(report),
        "report_sha256": cs.digest(report),
        "source_inventory_count": 2,
        "compiled_source_count": 1,
        "uncompiled_sources": ["src/b.hpp"],
        "profile_inputs": [profile],
        "profile_inputs_sha256": cs.digest(wire([profile])),
        "empty_bytes": 1,
        "empty_sha256": profile["sha256"],
        "measured_bytes": 1,
        "measured_sha256": profile["sha256"],
        "registered_tests": ["pass", "skip"],
        "passed_tests": ["pass"],
        "skipped_tests": ["skip"],
        "compiled_without_mapping": [],
        "mapped_without_uploaded_lines": [],
        "files": [{"path": "src/a.cpp", **totals}],
        "totals": totals,
        "summary_discrepancy_paths": [],
    }
    return inv, {
        "coverage.lcov": report,
        "coverage.receipt.json": wire(receipt),
        "coverage-inventory.json": wire(inventory),
        "producer.json": wire(producer),
    }


class SummaryControls(unittest.TestCase):
    def test_exact_native_artifact(self):
        value = cs.select_artifact(CTX, "one", metadata())
        self.assertEqual(value, {"lane": "one", "id": 101, "bytes": 100, "sha256": "b" * 64})
        self.assertIsNone(cs.select_artifact(CTX, "one", {"total_count": 0, "artifacts": []}))

    def test_artifact_refusals(self):
        for mutate in (
            lambda v: v.update(total_count=2),
            lambda v: v["artifacts"][0].update(name="other-run"),
            lambda v: v["artifacts"][0].update(expired=True),
            lambda v: v["artifacts"][0].update(id=True),
            lambda v: v["artifacts"][0].update(size_in_bytes=cs.ARCHIVE_CAP + 1),
            lambda v: v["artifacts"][0].update(digest="sha256:" + "b" * 40),
            lambda v: v["artifacts"][0]["workflow_run"].update(id=52),
            lambda v: v["artifacts"][0]["workflow_run"].update(head_sha="a" * 64),
            lambda v: v["artifacts"][0]["workflow_run"].update(head_repository_id=87),
        ):
            value = metadata()
            mutate(value)
            with self.assertRaises(cs.Refusal):
                cs.select_artifact(CTX, "one", value)

    def test_manifest_distinguishes_missing(self):
        row = cs.select_artifact(CTX, "one", metadata())
        result = cs.manifest(CTX, "c" * 64, ["one", "two"], ["unused"], [row])
        self.assertEqual(result["artifacts"], [row])
        with self.assertRaises(cs.Refusal):
            cs.manifest(CTX | {"build": "success"}, "c" * 64, ["one", "two"], [], [row])
        with self.assertRaises(cs.Refusal):
            cs.manifest(CTX, "c" * 64, ["one", "two"], [], [row, row | {"lane": "two"}])

    def test_zip_owned_four_exact_members(self):
        values = [(name, b"fixture") for name in cs.CAPS]
        self.assertEqual(cs.unpack(zipped(values)), dict(values))
        for bad in (
            zipped(values[:-1]),
            zipped(values[:-1] + [("../producer.json", b"x")]),
            zipped(values[:-1] + [("producer.json/sub", b"x")]),
            zipped(values) + b"trailing",
            b"PK\x05\x06" + b"\x00" * 18,
        ):
            with self.assertRaises(cs.Refusal):
                cs.unpack(bad)

    def test_archive_digest_and_distinct_paths(self):
        values = [(name, b"fixture") for name in cs.CAPS]
        raw = zipped(values)
        row = {"lane": "one", "id": 101, "bytes": len(raw), "sha256": cs.digest(raw)}
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve(strict=True)
            p = root / "archive.zip"
            p.write_bytes(raw)
            self.assertEqual(list(cs.raw_archives(root, [row])), [("one", dict(values))])
            with self.assertRaises(cs.Refusal):
                list(cs.raw_archives(root, [row | {"sha256": "b" * 64}]))
            (root / "second.zip").write_bytes(raw)
            with self.assertRaises(cs.Refusal):
                list(cs.raw_archives(root, [row]))

    def test_lcov_shape_and_cap(self):
        self.assertEqual(cs.report_lines(FIRST, ALLOWED), {"src/a.cpp": {1: 2, 2: 0}})
        for bad in (
            FIRST.replace(b"DA:2,0", b"DA:1,0"),
            FIRST.replace(b"DA:2,0", b"DA:5,0"),
            FIRST.replace(b"LH:1", b"LH:2"),
            FIRST.replace(b"src/a.cpp", b"unknown.cpp"),
            FIRST + FIRST,
            FIRST.replace(b"LF:2", b"BRF:2\nLF:2"),
            FIRST.replace(b"DA:1,2", b"DA:1,18446744073709551616"),
            FIRST[:-1],
        ):
            with self.assertRaises(cs.Refusal):
                cs.report_lines(bad, ALLOWED)

    def test_exact_receipt_and_dedup(self):
        inv, one = bundle("one", FIRST)
        _, two = bundle("two", SECOND)
        result = {
            "one": cs.verify_bundle(CTX, "d" * 64, "one", inv, inv, one),
            "two": cs.verify_bundle(CTX, "d" * 64, "two", inv, inv, two),
        }
        summary = cs.render(CTX, ["one", "three", "two"], ["unused"], inv, result).decode()
        self.assertIn("Deduplicated measured lines: **2/2 (100.00%)", summary)
        self.assertNotIn("3/4", summary)
        self.assertIn("NO VALIDATED ARTIFACT", summary)
        self.assertIn("Not enabled: unused", summary)
        self.assertIn("Provider upload and processing are not asserted", summary)
        self.assertEqual(cs.chart(2, 3).split()[1], "(66.66%)")

    def test_no_artifact_no_percentage(self):
        summary = cs.render(CTX, ["one"], [], ALLOWED, {}).decode()
        self.assertIn("not measured", summary)
        self.assertNotIn("0.00%", summary)

    def test_wrong_bundle_identity_and_counts(self):
        inv, original = bundle("one", FIRST)
        for file, mutate in (
            ("coverage.receipt.json", lambda o: o.update(head="a" * 64)),
            ("coverage.receipt.json", lambda o: o.update(lane="two")),
            ("coverage.receipt.json", lambda o: o["run"].update(attempt=1)),
            ("coverage.receipt.json", lambda o: o.update(report_sha256="b" * 64)),
            ("coverage.receipt.json", lambda o: o.update(upload_performed=True)),
            ("coverage.receipt.json", lambda o: o["totals"].update(lines_hit=2)),
            ("coverage-inventory.json", lambda o: o["files"][0].update(lines=9)),
            ("producer.json", lambda o: o.update(state="HOLD")),
        ):
            changed = copy.deepcopy(original)
            obj = cs.decode(changed[file], canonical=True)
            mutate(obj)
            changed[file] = wire(obj)
            with self.assertRaises(cs.Refusal):
                cs.verify_bundle(CTX, "d" * 64, "one", inv, inv, changed)


if __name__ == "__main__":
    unittest.main()
