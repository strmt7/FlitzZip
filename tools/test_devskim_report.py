"""Offline regressions for lossless, excerpt-free DevSkim SARIF publication."""

from __future__ import annotations

import copy
import hashlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest.mock import patch

from tools import devskim_report as publication


# Purpose: Reproduce the pinned writer's empty rendered excerpt with identifiable finding metadata.
# Inputs: None; synthetic report is never submitted to GitHub code scanning.
# Outputs: New SARIF object with one finding, region, severity, message, and fingerprint.
def fixture() -> dict:
    return {
        "version": "2.1.0",
        "runs": [
            {
                "tool": {"driver": {"name": "devskim"}},
                "results": [
                    {
                        "ruleId": "test-rule",
                        "level": "warning",
                        "message": {"text": "Test finding"},
                        "partialFingerprints": {"identity": "fixture"},
                        "locations": [
                            {
                                "physicalLocation": {
                                    "artifactLocation": {"uri": "sample.c"},
                                    "region": {
                                        "startLine": 3,
                                        "startColumn": 2,
                                        "endColumn": 8,
                                        "snippet": {"text": "", "rendered": {"markdown": "``"}},
                                    },
                                }
                            }
                        ],
                    }
                ],
            }
        ],
        "properties": {"physicalLocation": {"region": {"snippet": "unrelated metadata"}}},
    }


class DevSkimReportTests(unittest.TestCase):
    # Purpose: Enforce the serialized publication budget after ASCII escaping expands otherwise admitted UTF-8 input.
    # Inputs: A tiny Unicode extension bag and a budget admitting the raw report but not its published serialization.
    # Outputs: Publication fails before a destination or staging file exists; raw source bytes remain intact.
    def test_serialized_report_expansion_is_bounded(self) -> None:
        report = fixture()
        report["properties"]["unicode_evidence"] = "λ" * 100
        raw = json.dumps(report, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        prepared = copy.deepcopy(report)
        publication.prepare_report(prepared)
        serialized = json.dumps(prepared, ensure_ascii=True, separators=(",", ":")).encode("utf-8")
        self.assertGreater(len(serialized), len(raw))
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source, output = root / "raw.json", root / "published.json"
            source.write_bytes(raw)
            with (
                patch.object(publication, "MAX_REPORT_BYTES", len(raw)),
                self.assertRaisesRegex(ValueError, "Published.*byte budget"),
            ):
                publication.publish_report(source, output)
            self.assertEqual(source.read_bytes(), raw)
            self.assertEqual(sorted(path.name for path in root.iterdir()), ["raw.json"])

    # Purpose: Qualify the real publisher entry point and its value-free finding-count status.
    # Inputs: An owned raw SARIF report with one finding and an empty optional excerpt.
    # Outputs: Exact finding metadata survives, source bytes remain intact and the CLI reports preserved counts.
    def test_real_cli_publishes_losslessly(self) -> None:
        checkout = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as temporary:
            source, output = Path(temporary) / "raw.json", Path(temporary) / "published.json"
            raw = json.dumps(fixture()).encode("utf-8")
            source.write_bytes(raw)
            result = subprocess.run(
                [sys.executable, "-m", "tools.devskim_report", str(source), str(output)],
                cwd=checkout,
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("1 findings preserved; 1 empty excerpts removed", result.stdout)
            expected = fixture()
            del expected["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["region"]["snippet"]
            self.assertEqual(json.loads(output.read_bytes()), expected)
            self.assertEqual(source.read_bytes(), raw)

    # Purpose: Prove exact finding and metadata parity, extension preservation, and idempotence.
    # Inputs: Two independently identified findings from the synthetic pinned-writer report.
    # Outputs: Assertions reject filtering or unrelated metadata changes.
    def test_preserves_all_finding_metadata(self) -> None:
        report = fixture()
        second = copy.deepcopy(report["runs"][0]["results"][0])
        second["partialFingerprints"]["identity"] = "second"
        report["runs"][0]["results"].append(second)
        expected = copy.deepcopy(report)
        for finding in expected["runs"][0]["results"]:
            del finding["locations"][0]["physicalLocation"]["region"]["snippet"]
        self.assertEqual(publication.prepare_report(report), 2)
        self.assertEqual(report, expected)
        self.assertEqual(publication.prepare_report(report), 0)

    # Purpose: Refuse unexpected content instead of silently stripping real excerpts.
    # Inputs: Malformed, binary, and nonempty snippet variants.
    # Outputs: Every variant fails publication before any output is created.
    def test_rejects_nonempty_and_unknown_snippets(self) -> None:
        cases = [
            None,
            [],
            {"text": None},
            {"text": "source"},
            {"binary": "encoded"},
            {"rendered": None},
            {"rendered": {"text": "source"}},
            {"rendered": {"markdown": "`source`"}},
            {"rendered": {"extra": ""}},
        ]
        for snippet in cases:
            with self.subTest(snippet=snippet), self.assertRaises(ValueError):
                report = fixture()
                report["runs"][0]["results"][0]["locations"][0]["physicalLocation"]["region"]["snippet"] = snippet
                publication.prepare_report(report)

    # Purpose: Cover optional empty forms in both SARIF physical-region fields.
    # Inputs: Empty snippets and the no-results scanner success case.
    # Outputs: Empty optional fields are removed while zero findings remain valid.
    def test_empty_variants_and_context_region(self) -> None:
        for snippet in ({}, {"text": ""}, {"rendered": {"text": "", "markdown": "``"}}):
            report = fixture()
            location = report["runs"][0]["results"][0]["locations"][0]["physicalLocation"]
            location["region"]["snippet"] = snippet
            location["contextRegion"] = {"startLine": 1, "snippet": copy.deepcopy(snippet)}
            self.assertEqual(publication.prepare_report(report), 2)
        report = fixture()
        report["runs"][0]["results"] = []
        self.assertEqual(publication.prepare_report(report), 0)

    # Purpose: Fail closed on producer drift, malformed root fields, and structure exhaustion.
    # Inputs: Invalid envelopes and reduced test-only resource budgets.
    # Outputs: ValueError for each incompatible or oversized structure.
    def test_report_shape_and_structure_budgets(self) -> None:
        cases = [
            [],
            {},
            {"version": "2.1.0", "runs": []},
            {"version": "2.1.0", "runs": [None]},
            {"version": "2.1.0", "runs": [{"tool": []}]},
            {"version": "2.1.0", "runs": [{"tool": {"driver": []}}]},
        ]
        bad = fixture()
        bad["runs"][0]["tool"]["driver"]["name"] = "another producer"
        cases.append(bad)
        bad = fixture()
        bad["runs"][0]["results"] = {}
        cases.append(bad)
        cases.append({"version": "2.1.0", "runs": fixture()["runs"] * 17})
        for report in cases:
            with self.subTest(report=report), self.assertRaises(ValueError):
                publication.prepare_report(report)
        for name in ("MAX_DEPTH", "MAX_NODES"):
            with patch.object(publication, name, 2), self.assertRaises(ValueError):
                publication.prepare_report(fixture())

    # Purpose: Verify bounded decoding, exclusive publication, and failed-link cleanup.
    # Inputs: Temporary report files with collisions, malformed JSON, and simulated I/O failure.
    # Outputs: Valid counts and complete bytes only; refused files remain unchanged.
    def test_file_publication_boundaries(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, destination = root / "raw.json", root / "published.json"
            source.write_text(json.dumps(fixture()), encoding="utf-8")
            self.assertEqual(publication.publish_report(source, destination), (1, 1))
            previous = destination.read_bytes()
            with self.assertRaises(FileExistsError):
                publication.publish_report(source, destination)
            self.assertEqual(destination.read_bytes(), previous)
            destination.unlink()
            with patch.object(publication.os, "link", side_effect=OSError), self.assertRaises(OSError):
                publication.publish_report(source, destination)
            self.assertFalse(destination.exists())
            self.assertEqual(sorted(path.name for path in root.iterdir()), ["raw.json"])
            for payload in ('{"version":"2.1.0","version":"2.1.0"}', "{", "NaN"):
                source.write_text(payload, encoding="utf-8")
                with self.assertRaises(ValueError):
                    publication.publish_report(source, destination)
                self.assertFalse(destination.exists())
            source.write_text(json.dumps(fixture()), encoding="utf-8")
            with patch.object(publication, "MAX_REPORT_BYTES", 2), self.assertRaises(ValueError):
                publication.publish_report(source, destination)

    # Purpose: Keep decoder failures from exposing private raw-report content in CI logs.
    # Inputs: Malformed private fixture and mocked CLI arguments.
    # Outputs: Fixed value-free error with nonzero status and no destination.
    def test_cli_errors_do_not_echo_content(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "raw.json"
            source.write_text('{"private fixture":', encoding="utf-8")
            destination = Path(directory) / "published.json"
            error = io.StringIO()
            with patch("sys.argv", ["devskim_report", str(source), str(destination)]), redirect_stderr(error):
                self.assertEqual(publication.main(), 2)
            self.assertNotIn("private fixture", error.getvalue())
            self.assertFalse(destination.exists())

    # Purpose: Prevent CI from bypassing the report boundary or restoring source excerpt collection.
    # Inputs: Canonical hosted security workflow source.
    # Outputs: Assertions enforce scan/publication/upload ordering and disabled suppression.
    def test_workflow_publishes_before_upload(self) -> None:
        root = Path(__file__).resolve().parents[1]
        workflow = (root / ".github/workflows/security-code-scanning.yml").read_text(encoding="utf-8")
        start = workflow.index("      - name: Run DevSkim")
        end = workflow.index("\n  osv-scanner:", start)
        steps = workflow[start:end]
        self.assertIn("--disable-supression --skip-excerpts", steps)
        self.assertIn('-O "$RUNNER_TEMP/devskim-raw.sarif"', steps)
        self.assertLess(steps.index("analyze -I"), steps.index("python -m tools.devskim_report"))
        self.assertLess(steps.index("python -m tools.devskim_report"), steps.index("Upload DevSkim SARIF"))


class DevSkimShapeObserverTests(unittest.TestCase):
    @staticmethod
    def encoded_pair():
        report = fixture()
        report["runs"][0]["columnKind"] = "utf16CodeUnits"
        row = report["runs"][0]["results"][0]
        row["ruleId"] = "DS123456"
        row["locations"][0]["physicalLocation"]["region"]["sourceLanguage"] = "c"
        row["fixes"] = [
            {"artifactChanges": [{"replacements": [{"insertedContent": {"text": "synthetic-private-dynamic-value"}}]}]}
        ]
        row["unknown-synthetic-field"] = "synthetic-private-dynamic-value"
        report["runs"][0]["results"].append(copy.deepcopy(row))
        report["properties"]["synthetic_numeric"] = 0.5
        report["$schema"] = "https://json.schemastore.org/sarif-2.1.0.json"
        report["runs"][0]["tool"]["driver"]["rules"] = [{"id": "DS123456", "properties": {"tags": ["synthetic"] * 11}}]
        raw = json.dumps(report, ensure_ascii=False).encode("utf-8")
        prepared = copy.deepcopy(report)
        publication.prepare_report(prepared)
        normalized = json.dumps(prepared, ensure_ascii=True, allow_nan=False, separators=(",", ":")).encode("utf-8")
        return raw, normalized

    def test_column_kind_census_is_fixed_and_value_free(self) -> None:
        for present, value, expected in (
            (False, None, (0, 0, 1)),
            (True, "utf16CodeUnits", (1, 0, 0)),
            (True, "unicodeCodePoints", (0, 1, 0)),
            (True, "synthetic-private-dynamic-value", (0, 1, 0)),
            (True, {"synthetic-private-dynamic-value": 1}, (0, 1, 0)),
            (True, None, (0, 1, 0)),
        ):
            report = fixture()
            run = report["runs"][0]
            if present:
                run["columnKind"] = value
            run["unrecognized-synthetic-field"] = "synthetic-private-dynamic-value"
            counts = publication.observation_shape(report)
            self.assertEqual(
                tuple(counts[k] for k in ("column_kind_expected", "column_kind_invalid", "column_kind_absent")),
                expected,
            )
            self.assertEqual(counts["unknown_run_fields"], 1)
            self.assertNotIn("synthetic-private-dynamic-value", json.dumps(counts))

    def test_exact_pair_and_public_counts_never_render_content(self) -> None:
        raw, normalized = self.encoded_pair()
        private = publication.observation_pair(raw, normalized)
        public = publication.observation_public(private)
        for side in ("raw", "normalized"):
            counts = public[side]
            self.assertEqual(counts["results"], 2)
            self.assertEqual(counts["driver_rules"], 1)
            self.assertEqual(counts["nonempty_fixes"], 2)
            self.assertEqual(counts["inserted_content_fields"], 2)
            self.assertEqual(counts["unknown_result_fields"], 2)
            self.assertEqual(counts["fingerprints_present"], 2)
            self.assertEqual(counts["source_language_fields"], 2)
            self.assertEqual(counts["largest_path_rule_group"], 2)
            self.assertEqual(counts["noninteger_numeric_fields"], 1)
            self.assertEqual(counts["column_kind_expected"], 1)
            self.assertEqual(counts["column_kind_invalid"], 0)
            self.assertEqual(counts["column_kind_absent"], 0)
            self.assertEqual(counts["rules_over_display_tag_cap"], 1)
        self.assertEqual(public["raw"]["snippet_fields"], 3)
        self.assertEqual(public["normalized"]["snippet_fields"], 1)
        self.assertEqual(public["removed_empty_excerpts"], 2)
        self.assertEqual(private["raw_sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual(private["normalized_sha256"], hashlib.sha256(normalized).hexdigest())
        self.assertEqual(public["coverage"], "UNASSESSED")
        self.assertIs(public["partition_authorized"], False)
        rendered = json.dumps(public)
        for forbidden in (
            "synthetic-private-dynamic-value",
            "unknown-synthetic-field",
            "sample.c",
            "DS123456",
            private["raw_sha256"],
            private["normalized_sha256"],
        ):
            self.assertNotIn(forbidden, rendered)

    def test_report_pair_and_public_boundaries(self) -> None:
        raw, normalized = self.encoded_pair()
        for bad in (normalized[:-1], normalized + b"\n", b"{}", raw):
            with self.subTest(bad_extent=len(bad)), self.assertRaises(ValueError):
                publication.observation_pair(raw, bad)
        for bad in (b'{"version":"2.1.0","version":"2.1.0"}', b'{"value":NaN}', b"{}", b"\xff"):
            with self.subTest(bad_extent=len(bad)), self.assertRaises(ValueError):
                publication.observation_pair(bad, normalized)
        for maximum in ("MAX_DEPTH", "MAX_NODES", "MAX_OBSERVED_RESULTS"):
            with patch.object(publication, maximum, 1), self.assertRaises(ValueError):
                publication.observation_pair(raw, normalized)
        receipt = publication.observation_pair(raw, normalized)
        for mutation in (
            {"results": True},
            {"results": -1},
            {"unknown-private-key": 1},
            {"results": "synthetic-private-value"},
        ):
            bad = copy.deepcopy(receipt)
            bad["raw"].update(mutation)
            with self.assertRaises(ValueError):
                publication.observation_public(bad)

    def test_owned_source_and_private_receipt_are_distinct(self) -> None:
        raw, normalized = self.encoded_pair()
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source, published, receipt = root / "raw", root / "normalized", root / "private"
            source.write_bytes(raw)
            published.write_bytes(normalized)
            public = publication.observe(source, published, receipt)
            private = json.loads(receipt.read_bytes())
            self.assertEqual(public, publication.observation_public(private))
            self.assertEqual(source.read_bytes(), raw)
            self.assertEqual(published.read_bytes(), normalized)
            exact = receipt.read_bytes()
            with self.assertRaises(FileExistsError):
                publication.observe(source, published, receipt)
            self.assertEqual(receipt.read_bytes(), exact)
            with self.assertRaisesRegex(ValueError, "observer-source-alias"):
                publication.observe(source, source, root / "new")
            self.assertFalse((root / "new").exists())
            with self.assertRaises(ValueError):
                publication.observation_read(root)
            if os.name == "posix":
                link = root / "linked"
                link.symlink_to(source)
                with self.assertRaises(ValueError):
                    publication.observation_read(link)

    def test_observer_cli_failure_has_no_raw_values(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            raw = root / "raw"
            raw.write_text('{"synthetic-private-dynamic-value":', encoding="utf-8")
            output = io.StringIO()
            args = [str(raw), str(raw), str(root / "private")]
            with redirect_stdout(output):
                self.assertEqual(publication.observe_main(args), 2)
            self.assertEqual(output.getvalue(), "DEVSKIM_SHAPE state=HOLD reason=observer-unqualified\n")
            self.assertFalse((root / "private").exists())

    def test_observer_workflow_is_independent_and_only_fixed_public_fields(self) -> None:
        root = Path(__file__).resolve().parents[1]
        workflow = (root / ".github/workflows/security-code-scanning.yml").read_text(encoding="utf-8")
        start = workflow.index("      - name: Observe DevSkim report shape")
        end = workflow.index("      - name: Upload DevSkim SARIF", start)
        step = workflow[start:end]
        self.assertIn("devskim_report --observe-shape", step)
        self.assertIn('>"$RUNNER_TEMP/devskim-shape.stdout"', step)
        self.assertIn('2>"$RUNNER_TEMP/devskim-shape.stderr"', step)
        self.assertNotIn("upload-artifact", step)
        self.assertNotIn("cat ", step)
        self.assertIn("DEVSKIM_SHAPE state=HOLD reason=observer-", step)
        self.assertIn("if: always() && hashFiles('devskim-results.sarif') != ''", workflow[end:])
        self.assertIn("category: devskim", workflow[end : workflow.index("  osv-scanner:", end)])
        marker = (
            "            python -I -B -S - \"$RUNNER_TEMP/devskim-shape.stdout\" <<'PY' "
            "|| printf '%s\\n' 'DEVSKIM_SHAPE state=HOLD reason=observer-render'\n"
        )
        begin = step.index(marker) + len(marker)
        finish = step.index("\n          PY", begin)
        source = "\n".join(line[10:] for line in step[begin:finish].splitlines()) + "\n"
        raw, normalized = self.encoded_pair()
        public = publication.observation_public(publication.observation_pair(raw, normalized))
        with tempfile.TemporaryDirectory() as temporary:
            capture = Path(temporary) / "shape"
            control = [sys.executable, "-I", "-B", "-S", "-", str(capture)]
            malformed = public | {"raw": public["raw"] | {"results": "synthetic-private-value"}}
            for data, accepted in (
                (json.dumps(public).encode("utf-8"), True),
                (json.dumps(public | {"raw_sha256": "synthetic-private-value"}).encode("utf-8"), False),
                (json.dumps(malformed).encode("utf-8"), False),
                (json.dumps(public | {"raw": public["raw"] | {"column_kind_expected": 2}}).encode("utf-8"), False),
                (
                    json.dumps(
                        public | {"raw": public["raw"] | {"column_kind_expected": 0, "column_kind_absent": 1}}
                    ).encode("utf-8"),
                    False,
                ),
                (b'{"raw":"synthetic-private-value","raw":{}}', False),
                (b"\xff", False),
                (b"x" * 16385, False),
            ):
                capture.write_bytes(data)
                child = subprocess.run(
                    control, input=source.encode("utf-8"), capture_output=True, timeout=15, check=False
                )
                self.assertEqual(child.stderr, b"")
                self.assertNotIn(b"synthetic-private-value", child.stdout)
                if accepted:
                    self.assertEqual(child.returncode, 0)
                    self.assertEqual(json.loads(child.stdout), public)
                else:
                    self.assertNotEqual(child.returncode, 0)
                    self.assertEqual(child.stdout, b"")


if __name__ == "__main__":
    unittest.main()
