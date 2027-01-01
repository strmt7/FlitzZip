"""Independent artifact and measurement-boundary regressions for native coverage."""

import copy
import hashlib
import io
import json
import os
import re
import runpy
import stat
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zipfile
from contextlib import redirect_stdout
from functools import partial
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlsplit
from urllib.request import Request

from tools import native_coverage as collector
from tools import native_coverage_report as reports
from tools.native_coverage_report import normalize_report, read_report, source_path


class CoverageTests(unittest.TestCase):
    # Purpose: Retain complete bounded local diagnostics without changing the MCP response default.
    # Inputs: A real owned Python child emitting more than the protocol response limit into a temporary log.
    # Outputs: Requires exact full text and truthful truncation metadata in both the result and saved artifact.
    @unittest.skipUnless(os.name == "nt", "The real process containment contract uses Windows Job Objects")
    def test_local_capture_preserves_complete_bounded_diagnostics(self):
        payload = "independent diagnostic line\n" * 1000
        log = self.root / "local-diagnostics.json"
        result = collector.run_checked(
            [
                sys.executable,
                "-c",
                "import sys;sys.stdout.buffer.write(('independent diagnostic line\\n' * 1000).encode('utf-8'))",
            ],
            10,
            log,
        )
        self.assertEqual(len(result["stdout"]), len(payload))
        self.assertEqual(result["stdout"], payload)
        self.assertFalse(result["output_truncated"])
        self.assertEqual(json.loads(log.read_text())["stdout"], payload)

    # Purpose: Reject unbounded keyboard waits and unacknowledged pointer input in an instrumented GUI scenario.
    # Inputs: Unmodified PowerShell helper definitions and an isolated native-transport fault fixture.
    # Outputs: Requires ordered bounded dispatch, DPI arguments, rejected acknowledgements and release cleanup.
    @unittest.skipUnless(os.name == "nt", "The GUI input helpers use Windows PowerShell and Win32")
    def test_gui_input_delivery_acknowledgement(self):
        result = subprocess.run(
            [
                "powershell.exe",
                "-NoProfile",
                "-NonInteractive",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(collector.ROOT / "tools/fixtures/gui_mouse_delivery_contract.ps1"),
                "-SourcePath",
                str(collector.ROOT / "tools/FlitzZip.GuiSmoke.Ui.psm1"),
            ],
            capture_output=True,
            text=True,
            timeout=20,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("GUI mouse delivery contracts passed", result.stdout)

    # Purpose: Reject false visual evidence from flat, short or ambiguous borders and off-content tooltip pixels.
    # Inputs: Actual observer definitions and independent images at multiple monitor DPIs and client offsets.
    # Outputs: Requires correct measured geometry, content selection and rejection through a bounded real child.
    @unittest.skipUnless(os.name == "nt", "GUI paint observers use Windows PowerShell and System.Drawing")
    def test_gui_hover_observation_boundaries(self):
        result = subprocess.run(
            [
                "powershell.exe",
                "-NoProfile",
                "-NonInteractive",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(collector.ROOT / "tools/fixtures/gui_hover_observation_contract.ps1"),
                "-SourcePath",
                str(collector.ROOT / "tools/FlitzZip.GuiSmoke.Hover.psm1"),
            ],
            capture_output=True,
            text=True,
            timeout=20,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("Actual hover paint helpers passed", result.stdout)

    @unittest.skipUnless(os.name == "nt", "The GUI lexical contract uses Windows PowerShell")
    def test_gui_terminology_checks_literals_without_flagging_documentation(self):
        """Purpose: Prevent source-policy false positives without allowing actual rejected UI strings.
        Inputs: Actual helpers extracted from the GUI driver. Outputs: Independent native lexical acceptance cases.
        """
        result = subprocess.run(
            [
                "powershell.exe",
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(collector.ROOT / "tools/fixtures/gui_text_contract.ps1"),
                "-SourcePath",
                str(collector.ROOT / "tools/gui_smoke.ps1"),
            ],
            capture_output=True,
            text=True,
            timeout=20,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("Actual GUI literal contracts passed", result.stdout)

    # Purpose: Enforce the coverage XML byte boundary on the opened stream with small real files.
    # Inputs: A complete document exactly at a reduced test budget, followed by one excess byte.
    # Outputs: Exact-boundary XML parses; excess input fails without publishing a normalized report.
    def test_xml_exact_stream_budget(self):
        payload = b"<coverage/>".ljust(64, b" ")
        with patch.object(reports, "MAX_REPORT_BYTES", len(payload)):
            self.raw.write_bytes(payload)
            self.assertEqual(read_report(self.raw).tag, "coverage")
            self.raw.write_bytes(payload + b" ")
            with self.assertRaisesRegex(ValueError, "report contract"):
                read_report(self.raw)
        self.assertFalse(self.output.exists())

    # Purpose: Preserve valid Cobertura default roots while rejecting classes without executable evidence.
    # Inputs: A source-root-free report with an exact repository-relative filename and a class lacking lines.
    # Outputs: Real source line hits normalize unchanged; an empty class never publishes a report.
    def test_default_roots_and_empty_class_evidence(self):
        xml = self.xml.replace("<sources><source>src</source></sources>", "")
        xml = xml.replace('filename="example.cpp"', 'filename="src/example.cpp"')
        self.raw.write_text(xml, encoding="utf-8")
        summary = normalize_report(self.raw, self.output, self.root)
        self.assertEqual(summary["lines_valid"], 2)
        self.assertEqual(summary["lines_covered"], 1)
        self.assertEqual(summary["uncovered_lines"], {"src/example.cpp": [2]})
        self.output.unlink()
        document = ET.fromstring(xml)
        document.find("./packages/package/classes/class").remove(document.find(".//lines"))
        self.raw.write_bytes(ET.tostring(document))
        with self.assertRaisesRegex(ValueError, "executable line evidence"):
            normalize_report(self.raw, self.output, self.root)
        self.assertFalse(self.output.exists())

    # Purpose: Reject an authentic-sized collector download whose final EOF crosses the transport deadline.
    # Inputs: Inert installer bytes, an offline response, owned output paths and an installer-execution double.
    # Outputs: Late EOF prevents installer execution; the same timely bytes reach normal installer admission.
    def test_collector_download_deadline_includes_eof(self):
        version = "0.9.9.0"
        payload = b"inert collector transport fixture"
        lock = {
            "version": version,
            "url": f"https://github.com/OpenCppCoverage/OpenCppCoverage/releases/download/release-{version}/"
            f"OpenCppCoverageSetup-x64-{version}.exe",
            "installer_bytes": len(payload),
            "installer_sha256": hashlib.sha256(payload).hexdigest(),
            "files": {},
        }
        output = self.root / "out/acquisition"
        output.mkdir(parents=True)
        for elapsed, accepted in ((2, True), (121, False)):
            response = io.BytesIO(payload)
            with (
                self.subTest(elapsed=elapsed),
                patch.object(collector, "ROOT", self.root),
                patch.object(collector, "build_opener") as opener,
                patch.object(collector.time, "monotonic", side_effect=[0, 1, elapsed]),
                patch.object(collector, "run_checked") as install,
                patch.object(collector, "verify_collector", return_value=self.root / "inert-collector.exe"),
            ):
                opener.return_value.open.return_value = response
                if accepted:
                    self.assertEqual(collector.provision(lock, output), self.root / "inert-collector.exe")
                    install.assert_called_once()
                else:
                    with self.assertRaisesRegex(TimeoutError, "deadline"):
                        collector.provision(lock, output)
                    install.assert_not_called()

    # Purpose: Own small source and binary fixtures. Inputs: None. Outputs: Cleanup-bound test directory.
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        (self.root / "src").mkdir()
        (self.root / "src/example.cpp").write_text("first\nsecond\nthird\n", encoding="utf-8")
        self.raw = self.root / "raw.xml"
        self.output = self.root / "native.xml"
        self.xml = '<coverage><sources><source>src</source></sources><packages><package name="native"><classes>'
        self.xml += '<class name="example" filename="example.cpp"><lines><line number="1" hits="2"/>'
        self.xml += '<line number="2" hits="0"/></lines></class></classes></package></packages></coverage>'

    # Purpose: Keep literal PowerShell helper imports in the measured GUI scenario's source closure.
    # Inputs: Actual scenario files and their PSScriptRoot-relative imports. Outputs: Missing helper identities fail.
    def test_gui_scenarios_bind_imported_tool_sources(self):
        pattern = r"""(?:Import-Module|\.)\s+\(Join-Path\s+\$PSScriptRoot\s+["']([^"']+)["']\)"""
        imports = set()
        for name in collector.GUI_SCENARIO_INPUTS:
            text = (collector.ROOT / name).read_text(encoding="utf-8-sig")
            imports.update((Path(name).parent / relative).as_posix() for relative in re.findall(pattern, text))
        self.assertTrue(imports, "The real GUI driver must expose its imported helper dependencies")
        self.assertLessEqual(imports, set(collector.GUI_SCENARIO_INPUTS))

    # Purpose: Keep instrumentation overhead from becoming a false Neutron failure while bounding every GUI wait.
    # Inputs: The actual GUI scenario source.
    # Outputs: A short default and one explicit bounded Neutron operation budget.
    def test_gui_neutron_wait_has_explicit_instrumentation_budget(self):
        source = (collector.ROOT / "tools/gui_smoke.ps1").read_text(encoding="utf-8-sig")
        self.assertIn("[ValidateRange(1, 300)][int]$TimeoutSeconds = 5", source)
        self.assertIn("while ($timer.Elapsed.TotalSeconds -lt $TimeoutSeconds)", source)
        self.assertIn(
            "Wait-GuiLogEvent -Path $logPath -PreviousLength $length -Message 'Compress: completed' -TimeoutSeconds 30",
            source,
        )

    # Purpose: Prove normalization retains executed and unexecuted lines rather than manufacturing coverage.
    # Inputs: Hand-authored source roots and line evidence.
    # Outputs: Portable paths, unchanged hits and independent totals.
    def test_report_preserves_hits_and_uncovered_lines(self):
        self.raw.write_text(self.xml, encoding="utf-8")
        summary = normalize_report(self.raw, self.output, self.root)
        self.assertEqual(
            summary,
            {
                "files": ["src/example.cpp"],
                "lines_valid": 2,
                "lines_covered": 1,
                "uncovered_lines": {"src/example.cpp": [2]},
            },
        )
        tree = read_report(self.output)
        self.assertEqual(tree.find("./sources/source").text, ".")
        self.assertEqual(tree.find(".//class").get("filename"), "src/example.cpp")
        self.assertEqual(
            [line.attrib for line in tree.findall(".//line")],
            [{"number": "1", "hits": "2"}, {"number": "2", "hits": "0"}],
        )

    # Purpose: Reject empty, foreign, malformed and stale-source measurements before publication.
    # Inputs: Independent invalid records. Outputs: Explicit failures with no published report.
    def test_invalid_evidence_never_publishes(self):
        fixtures = [
            self.xml.replace('hits="2"', 'hits="0"'),
            self.xml.replace('hits="2"', 'hits="-1"'),
            self.xml.replace('number="1"', 'number="4"'),
            self.xml.replace('number="1"', 'number="0"'),
            self.xml.replace('filename="example.cpp"', 'filename="missing.cpp"'),
            "<coverage><packages/></coverage>",
            "<invalid/>",
            '<!DOCTYPE coverage [<!ENTITY example "expanded">]>' + self.xml,
        ]
        for value in fixtures:
            with self.subTest(value=value):
                self.raw.write_text(value, encoding="utf-8")
                with self.assertRaises(ValueError):
                    normalize_report(self.raw, self.output, self.root)
                self.assertFalse(self.output.exists())

    # Purpose: Keep source identity inside first-party source even when XML supplies outside roots.
    # Inputs: Traversal, absolute foreign sources and conflicting source roots. Outputs: Refusal, never guessed mapping.
    def test_foreign_and_ambiguous_sources(self):
        (self.root / "foreign.cpp").write_text("outside\n", encoding="utf-8")
        for name, roots in [("../foreign.cpp", ["src"]), (str(self.root / "foreign.cpp"), ["src"])]:
            with self.subTest(name=name), self.assertRaises(ValueError):
                source_path(name, roots, self.root)
        (self.root / "src/second").mkdir()
        (self.root / "src/second/example.cpp").write_text("other\n", encoding="utf-8")
        with self.assertRaises(ValueError):
            source_path("example.cpp", ["src", "src/second"], self.root)

    # Purpose: Resolve the collector's actual Windows drive-root Cobertura representation.
    # Inputs: Owned source expressed relative to its drive. Outputs: Exact mapping without using the drive's cwd.
    @unittest.skipUnless(os.name == "nt", "The native collector and Windows drive paths require Windows")
    def test_collector_drive_root_is_absolute(self):
        source = self.root / "src/example.cpp"
        name = source.relative_to(source.anchor).as_posix()
        self.assertEqual(source_path(name, [source.drive], self.root), "src/example.cpp")
        with self.assertRaises(ValueError):
            source_path("unrelated-repository/src/example.cpp", [source.drive], self.root)

    # Purpose: Merge repeated header line evidence without counting duplicate declarations as extra lines.
    # Inputs: Two measured classes for one source. Outputs: Union of real line hits and untouched measured classes.
    def test_duplicate_source_lines_are_counted_once(self):
        element = ET.fromstring(self.xml)
        classes = element.find("./packages/package/classes")
        repeated = copy.deepcopy(classes[0])
        repeated.set("name", "another module")
        repeated.find("./lines/line[@number='2']").set("hits", "1")
        classes.append(repeated)
        self.raw.write_bytes(ET.tostring(element))
        summary = normalize_report(self.raw, self.output, self.root)
        self.assertEqual((summary["lines_valid"], summary["lines_covered"]), (2, 2))
        self.assertEqual(summary["uncovered_lines"], {})
        self.assertEqual(len(read_report(self.output).findall(".//class")), 2)

    # Purpose: Reject entity expansion independently of XML encoding and use the same reader for all consumers.
    # Inputs: Entity-bearing UTF-8/16/32 and ordinary UTF-16 documents. Outputs: Refusal before parsing expansion.
    def test_xml_reader_rejects_encoded_entities(self):
        entity = '<!DOCTYPE coverage [<!ENTITY repeated "payload">]><coverage>&repeated;</coverage>'
        for encoding in ("utf-8", "utf-16", "utf-16-le", "utf-32", "utf-32-le"):
            with self.subTest(encoding=encoding):
                self.raw.write_bytes(entity.encode(encoding))
                with self.assertRaises(ValueError):
                    read_report(self.raw)
        self.raw.write_bytes(self.xml.encode("utf-16-le"))
        with self.assertRaises(ValueError):
            read_report(self.raw)

    # Purpose: Exercise the normalization boundary with an entity disguised by UTF-16 byte layout.
    # Inputs: Otherwise valid source/hit evidence with an entity-valued hit count. Outputs: No report publication.
    def test_normalizer_rejects_encoded_entity_attribute(self):
        xml = '<!DOCTYPE coverage [<!ENTITY observed "2">]>' + self.xml.replace('hits="2"', 'hits="&observed;"')
        self.raw.write_bytes(xml.encode("utf-16-le"))
        with self.assertRaises(ValueError):
            normalize_report(self.raw, self.output, self.root)
        self.assertFalse(self.output.exists())

    # Purpose: Prove a trusted initial download cannot redirect to an unauthorized transport or host.
    # Inputs: Independent scheme, authority and credential mutations. Outputs: Every hostile hop fails before access.
    def test_installer_redirects_remain_on_official_https(self):
        initial = "https://github.com/OpenCppCoverage/OpenCppCoverage/releases/download/release-0.9.9.0/installer.exe"
        valid = "https://release-assets.githubusercontent.com/release-asset?signature=public-fixture"
        handler = collector.ReleaseRedirects()
        request = Request(initial)
        self.assertEqual(handler.redirect_request(request, None, 302, "Found", {}, valid).full_url, valid)
        parsed = urlsplit(valid)
        mutations = [
            parsed._replace(scheme="file"),
            parsed._replace(scheme="http"),
            parsed._replace(netloc="github.com.example.invalid"),
            parsed._replace(netloc="192.0.2.1"),  # RFC 5737 documentation address; IP hosts are never admitted.
            parsed._replace(netloc="user@github.com"),
            parsed._replace(netloc="github.com:444"),
            parsed._replace(fragment="unexpected"),
        ]
        for changed in mutations:
            with self.subTest(url=changed.geturl()), self.assertRaises(ValueError):
                handler.redirect_request(request, None, 302, "Found", {}, changed.geturl())

    # Purpose: Reject changed collector code and unexpected runtime libraries.
    # Inputs: A complete binary fixture and separate mutations. Outputs: Identity-bound acceptance or refusal.
    def test_collector_inventory_and_hashes(self):
        directory = self.root / "collector"
        directory.mkdir()
        files = {"OpenCppCoverage.exe": b"collector fixture", "runtime.dll": b"runtime fixture"}
        hashes = {name: hashlib.sha256(data).hexdigest() for name, data in files.items()}
        for name, data in files.items():
            (directory / name).write_bytes(data)
        with self.assertRaisesRegex(ValueError, "no executable"):
            collector.verify_collector(directory, {"runtime.dll": hashes["runtime.dll"]})
        invalid_hash = dict(hashes)
        invalid_hash["runtime.dll"] = "invalid"
        with self.assertRaisesRegex(ValueError, "Invalid collector runtime identity"):
            collector.verify_collector(directory, invalid_hash)
        self.assertEqual(collector.verify_collector(directory, hashes), directory / "OpenCppCoverage.exe")
        (directory / "runtime.dll").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            collector.verify_collector(directory, hashes)
        (directory / "runtime.dll").write_bytes(files["runtime.dll"])
        (directory / "unexpected.dll").write_bytes(b"extra")
        with self.assertRaises(ValueError):
            collector.verify_collector(directory, hashes)
        with self.assertRaises(ValueError):
            collector.owned_path(self.root, self.root / "../outside")

    # Purpose: Reject redirected output ancestry and retain the canonical process owner and successful diagnostics.
    # Inputs: Owned symlink, actual MCP loader, a missing import spec and one bounded successful result.
    # Outputs: Redirects/load failures stop; successful results are returned and written byte-for-byte as JSON.
    def test_path_and_process_ownership_boundaries(self):
        target = self.root / "target"
        target.mkdir()
        redirected = self.root / "redirected"
        try:
            redirected.symlink_to(target, target_is_directory=True)
        except OSError as error:
            self.skipTest(f"Host cannot create an owned directory symlink: {error}")
        with self.assertRaisesRegex(ValueError, "symbolic links or reparse points"):
            collector.owned_path(self.root, redirected / "report.json")
        self.assertTrue(callable(collector.process_owner().run_bounded_command))
        with (
            patch.object(collector.importlib.util, "spec_from_file_location", return_value=None),
            self.assertRaisesRegex(ValueError, "process containment contract"),
        ):
            collector.process_owner()
        result = {"exit_code": 0, "timed_out": False, "output_limit_exceeded": False, "stdout": "ok"}
        with patch.object(collector, "process_owner") as owner:
            owner.return_value.run_bounded_command.return_value = result
            self.assertEqual(collector.run_checked(["owned-command"], 2, self.root / "success.json"), result)
        self.assertEqual(json.loads((self.root / "success.json").read_text()), result)

    # Purpose: Fail closed across collector-lock, cache-reuse and every bounded transport failure.
    # Inputs: Inert reviewed-size bytes, controlled responses/clocks and independent lock mutations.
    # Outputs: Ambiguous locks and incomplete, late, excess or changed installers never execute.
    def test_collector_provision_admission_matrix(self):
        version = "0.9.9.0"
        payload = b"inert reviewed collector fixture"
        lock = {
            "version": version,
            "url": f"https://github.com/OpenCppCoverage/OpenCppCoverage/releases/download/release-{version}/"
            f"OpenCppCoverageSetup-x64-{version}.exe",
            "installer_bytes": len(payload),
            "installer_sha256": hashlib.sha256(payload).hexdigest(),
            "files": {"OpenCppCoverage.exe": "a" * 64},
        }
        output = self.root / "out/acquisition-matrix"
        output.mkdir(parents=True)
        for field, value, message in (
            ("version", "release", "Invalid collector version"),
            ("url", "https://github.com/OpenCppCoverage/wrong.exe", "URL differs"),
        ):
            invalid = dict(lock)
            invalid[field] = value
            with (
                self.subTest(field=field),
                patch.object(collector, "ROOT", self.root),
                self.assertRaisesRegex(ValueError, message),
            ):
                collector.provision(invalid, output)
        cached = self.root / f"out/tools/opencppcoverage-{version}"
        cached.mkdir(parents=True)
        expected = cached / "OpenCppCoverage.exe"
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "verify_collector", return_value=expected) as verify,
            patch.object(collector, "build_opener") as opener,
        ):
            self.assertEqual(collector.provision(lock, output), expected)
        verify.assert_called_once_with(cached, lock["files"])
        opener.assert_not_called()
        cached.rmdir()

        cases = (
            ("deadline", payload, [0, 121], lock, TimeoutError, "deadline"),
            ("incomplete", b"", [0, 1], lock, ValueError, "incomplete"),
            ("excess", payload + b"x", [0, 1], lock, ValueError, "exceeded"),
            ("digest", payload, [0, 1, 2], {**lock, "installer_sha256": "0" * 64}, ValueError, "SHA-256"),
        )
        for label, body, clock, selected_lock, exception, message in cases:
            response = io.BytesIO(body)
            opener = SimpleNamespace(open=lambda url, timeout, response=response: response)
            with (
                self.subTest(case=label),
                patch.object(collector, "ROOT", self.root),
                patch.object(collector, "build_opener", return_value=opener),
                patch.object(collector.time, "monotonic", side_effect=clock),
                patch.object(collector, "run_checked") as install,
                self.assertRaisesRegex(exception, message),
            ):
                collector.provision(selected_lock, output)
            install.assert_not_called()

    # Purpose: Preserve collector failures, deadlines and excess output as failed qualification.
    # Inputs: Controlled outcomes from the real shared process boundary. Outputs: Retained diagnostics and exception.
    def test_child_failures_remain_failures(self):
        outcome = {"exit_code": 0, "timed_out": False, "output_limit_exceeded": False}
        for field, value in [("exit_code", 9), ("timed_out", True), ("output_limit_exceeded", True)]:
            failure = {**outcome, field: value}
            with self.subTest(field=field), patch.object(collector, "process_owner") as owner:
                owner.return_value.run_bounded_command.return_value = failure
                with self.assertRaises(RuntimeError):
                    collector.run_checked(["owned-test-command"], 2, self.root / "process.json")
                self.assertEqual(json.loads((self.root / "process.json").read_text()), failure)

    # Purpose: Prevent a failed, truncated or successful CLI process from satisfying an expected rejection.
    # Inputs: Independent process outcomes. Outputs: Raw evidence is retained and every invalid outcome fails.
    def test_cli_admission_requires_complete_expected_failure(self):
        valid = {
            "exit_code": 1,
            "stdout": "",
            "stderr": "error: expected rejection\r\n",
            "timed_out": False,
            "output_truncated": False,
            "output_limit_exceeded": False,
        }
        changes = [
            {"exit_code": 0},
            {"exit_code": 2},
            {"stderr": "different failure"},
            {"stdout": "entries=1\n"},
            {"timed_out": True},
            {"output_truncated": True},
            {"output_limit_exceeded": True},
        ]
        log = self.root / "cli-case.json"
        case = (["invalid-input"], 1, "expected rejection")
        with patch.object(collector, "process_owner") as owner:
            for change in changes:
                outcome = {**valid, **change}
                owner.return_value.run_bounded_command.return_value = outcome
                with self.subTest(change=change), self.assertRaises(RuntimeError):
                    collector.run_cli_admission_case(self.root / "cli.exe", case, log)
                self.assertEqual(json.loads(log.read_text())["result"], outcome)
            owner.return_value.run_bounded_command.return_value = valid
            collector.run_cli_admission_case(self.root / "cli.exe", case, log)
            usage = {**valid, "exit_code": 2, "stderr": "", "stdout": "FlitzZip CLI\r\nUsage:\r\n"}
            owner.return_value.run_bounded_command.return_value = usage
            collector.run_cli_admission_case(self.root / "cli.exe", ([], 2, None), log)
            for field, value in (("stdout", ""), ("stderr", "unexpected error")):
                owner.return_value.run_bounded_command.return_value = {**usage, field: value}
                with self.assertRaises(RuntimeError):
                    collector.run_cli_admission_case(self.root / "cli.exe", ([], 2, None), log)

    def test_cli_inspection_requires_a_complete_typed_report(self):
        archive = self.root / "independent.zip"
        with zipfile.ZipFile(archive, "w") as fixture:
            fixture.writestr("item.txt", b"sample")
        destination = self.root / "existing-file"
        destination.write_bytes(b"preserve")
        report = {
            "schema_version": 1,
            "format": "zip",
            "metadata": "validated",
            "payload": "unchecked",
            "entries": 1,
            "archive_bytes": archive.stat().st_size,
            "declared_output_bytes": 6,
            "checked_member_payloads": 0,
            "compression_stream_validated": False,
            "source_sha256": None,
        }
        file_row = {"kind": "file", "path": "item.txt", "size": 6}
        clear_report = {
            **report,
            "source_sha256": hashlib.sha256(archive.read_bytes()).hexdigest(),
            "destination": {"root_status": "available", "blocked_members": 0, "has_conflicts": False},
            "members": [{**file_row, "destination_status": "available"}],
        }
        conflict_report = {
            **report,
            "destination": {"root_status": "conflicting-type", "blocked_members": 1, "has_conflicts": True},
            "members": [{**file_row, "destination_status": "blocked-parent"}],
        }
        clear = {
            "exit_code": 0,
            "stdout": json.dumps(clear_report) + "\n",
            "stderr": "",
            "timed_out": False,
            "output_truncated": False,
            "output_limit_exceeded": False,
        }
        blocked = {**clear, "exit_code": 1, "stdout": json.dumps(conflict_report) + "\r\n"}
        invalid = (
            {"exit_code": 0},
            {"stderr": "an unrelated diagnostic"},
            {"timed_out": True},
            {"output_truncated": True},
            {"output_limit_exceeded": True},
            {"stdout": json.dumps({**conflict_report, "entries": True})},
            {"stdout": json.dumps({**conflict_report, "destination": None})},
            {"stdout": '{"schema_version":1,' + blocked["stdout"][1:]},
            {"stdout": blocked["stdout"] + "{}"},
        )
        with patch.object(collector, "process_owner") as owner:
            process = owner.return_value.run_bounded_command
            process.side_effect = [clear, blocked]
            binary = self.root / "cli.exe"
            self.assertEqual(
                collector.run_cli_inspection_contracts(binary, archive, destination, 6),
                ["inspect-clear.json", "inspect-blocked.json"],
            )
            self.assertEqual(
                [call.args[0] for call in process.call_args_list],
                [
                    [
                        str(binary),
                        "inspect",
                        "--json",
                        "--output",
                        str(self.root / "inspect-absent"),
                        "--expect-sha256",
                        clear_report["source_sha256"].upper(),
                        str(archive),
                    ],
                    [str(binary), "inspect", "--json", "--output", str(destination), str(archive)],
                ],
            )
            for change in invalid:
                process.side_effect = [clear, {**blocked, **change}]
                with self.subTest(change=change), self.assertRaisesRegex(RuntimeError, "CLI inspection"):
                    collector.run_cli_inspection_contracts(binary, archive, destination, 6)
                self.assertEqual(
                    json.loads((self.root / "inspect-blocked.json").read_text())["result"], {**blocked, **change}
                )

    # Purpose: Detect rejection paths that modify caller bytes or leave publication debris despite correct errors.
    # Inputs: Controlled mutation after one case. Outputs: Immediate refusal; clean repeated cases remain admissible.
    def test_cli_rejection_checks_files_and_publication_debris(self):
        for mutation in (None, "input with spaces.txt", "preserved.zip", "independent.zip", "unexpected.tmp"):
            # Purpose: Model a CLI side effect independently from its exit status.
            # Inputs: Owned case paths. Outputs: A report and the selected unwanted write.
            def execute_case(binary, case, log, selected_mutation=mutation):
                log.write_text("{}\n")
                if selected_mutation:
                    (log.parent / selected_mutation).write_bytes(b"changed")

            with (
                self.subTest(mutation=mutation),
                patch.object(collector, "ROOT", self.root),
                patch.object(collector, "cli_admission_cases", return_value=[([], 2, None)] * 2),
                patch.object(collector, "run_cli_inspection_contracts", return_value=[]),
                patch.object(collector, "run_cli_capability_contracts", return_value=[]),
                patch.object(collector, "run_cli_admission_case", side_effect=execute_case) as run,
            ):
                if mutation:
                    with self.assertRaisesRegex(RuntimeError, "changed caller files"):
                        collector.run_cli_admission(self.root / "cli.exe", self.root)
                    self.assertEqual(run.call_count, 1)
                else:
                    collector.run_cli_admission(self.root / "cli.exe", self.root)
                    self.assertEqual(run.call_count, 2)

    # Purpose: Prove ZIP-only rejection cases reach format admission using an independently readable valid archive.
    # Inputs: Native collector fixture builder and no child execution. Outputs: Exact stored content and both readers.
    def test_compatibility_rejection_fixture_is_independent_and_valid(self):
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "cli_admission_cases", return_value=[]),
            patch.object(collector, "run_cli_inspection_contracts", return_value=[]),
            patch.object(collector, "run_cli_capability_contracts", return_value=[]),
        ):
            collector.run_cli_admission(self.root / "cli.exe", self.root)
        (directory,) = self.root.glob("cli-admission-*")
        with zipfile.ZipFile(io.BytesIO((directory / "independent.zip").read_bytes())) as archive:
            self.assertIsNone(archive.testzip())
            self.assertEqual(archive.namelist(), ["item.txt"])
            self.assertEqual(archive.read("item.txt"), b"Independent ZIP admission fixture\n")
        cases = collector.cli_admission_cases(
            directory / "input.txt", directory / "output.zip", directory / "independent.zip"
        )
        readers = {
            arguments[0]
            for arguments, code, message in cases
            if message and "compatibility does not support FLZIP GPU" in message and code == 1
        }
        self.assertEqual(readers, {"extract", "verify"})

    # Purpose: Supply independent native capability observations without starting a GPU during offline contracts.
    # Inputs: Explicit fixture role. Outputs: A complete process observation with legal zero checksum.
    @staticmethod
    def capability_result(kind):
        hip = kind != "cpu"
        fields = {
            "hip_compiled": str(hip).lower(),
            "hip_runtime_loadable": str(hip).lower(),
            "hip_kernel_loadable": str(hip).lower(),
            "available": str(hip).lower(),
            "dependency_status": "ready" if hip else "cpu_only_build",
        }
        if kind == "diagnostic":
            del fields["hip_kernel_loadable"]
            del fields["dependency_status"]
            fields.update(
                {
                    "gcn_arch": "gfx1201",
                    "diagnostic_bytes": str(16 * 1024**2),
                    "diagnostic_kernel_launches": "2",
                    "diagnostic_kernel_ms": "1.25",
                    "diagnostic_h2d_bytes": str(16 * 1024**2),
                    "diagnostic_d2h_bytes": "1024",
                    "diagnostic_device_allocation_bytes": str(16 * 1024**2 + 1024),
                    "diagnostic_checksum": "0",
                    "diagnostic_wall_seconds": "1.1",
                }
            )
        return {
            "stdout": "\n".join(key + "=" + value for key, value in fields.items()),
            "stderr": "",
            "exit_code": 0 if hip else 10,
            "timed_out": False,
            "output_limit_exceeded": False,
            "output_truncated": False,
        }

    # Purpose: Keep offline CPU status and actual-HIP diagnostics distinct and bound every external command.
    # Inputs: Independent successful observations. Outputs: Exact argv, private directory, limits and raw evidence.
    def test_capability_contracts_require_explicit_mode_and_bounded_commands(self):
        for hip in (False, True):
            directory = self.root / str(hip)
            directory.mkdir()
            results = [self.capability_result("hip" if hip else "cpu")]
            if hip:
                results.append(self.capability_result("diagnostic"))
            with self.subTest(hip=hip), patch.object(collector, "process_owner") as owner:
                runner = owner.return_value.run_bounded_command
                runner.side_effect = results
                names = collector.run_cli_capability_contracts(self.root / "cli.exe", directory, hip)
                self.assertEqual(names, ["dependency-check.json"] + (["gpu-diagnostic.json"] if hip else []))
                expected = [[str(self.root / "cli.exe"), "dependency-check"]]
                if hip:
                    expected.append(
                        [
                            str(self.root / "cli.exe"),
                            "gpu-diagnostic",
                            "--seconds",
                            "1",
                            "--buffer-mib",
                            "16",
                            "--inner-iterations",
                            "1",
                        ]
                    )
                self.assertEqual([call.args[0] for call in runner.call_args_list], expected)
                for call, name, result in zip(runner.call_args_list, names, results, strict=True):
                    self.assertEqual(
                        call.kwargs,
                        {
                            "timeout_seconds": 30,
                            "max_output_bytes": 65536,
                            "response_tail_bytes": 65536,
                            "working_directory": directory,
                        },
                    )
                    self.assertEqual(json.loads((directory / name).read_text())["result"], result)

    # Purpose: Reject ambiguous, interrupted and contradictory process evidence while preserving its raw contents.
    # Inputs: Independent transport failures, duplicate output and CPU/HIP mode contradictions.
    # Outputs: No diagnostic runs after a bad dependency result; each error has an exclusive raw log.
    def test_capability_contracts_fail_closed_on_process_and_mode_errors(self):
        valid = self.capability_result("hip")
        mutations = [{"exit_code": code} for code in (True, "0", 1, None)]
        mutations += [{key: True} for key in ("timed_out", "output_limit_exceeded", "output_truncated")]
        mutations += [
            {"stdout": value} for value in (None, "", "malformed", "=value", valid["stdout"] + "\navailable=true")
        ]
        mutations += [
            {"stdout": valid["stdout"].replace(key + "=true", key + "=false")}
            for key in ("hip_compiled", "hip_runtime_loadable", "hip_kernel_loadable", "available")
        ]
        mutations.append(
            {"stdout": valid["stdout"].replace("dependency_status=ready", "dependency_status=cpu_only_build")}
        )
        for number, mutation in enumerate(mutations):
            directory = self.root / str(number)
            directory.mkdir()
            result = {**valid, **mutation}
            with self.subTest(mutation=mutation), patch.object(collector, "process_owner") as owner:
                runner = owner.return_value.run_bounded_command
                runner.return_value = result
                with self.assertRaises((ValueError, RuntimeError)):
                    collector.run_cli_capability_contracts(self.root / "cli.exe", directory, True)
                self.assertEqual(runner.call_count, 1)
                self.assertEqual(json.loads((directory / "dependency-check.json").read_text())["result"], result)

    # Purpose: Reject telemetry that claims GPU execution without coherent measured transfers, timing and work.
    # Inputs: One-field mutations of independently specified successful observations.
    # Outputs: Every malformed result fails, retains both reports, and cannot qualify the measurement.
    def test_gpu_diagnostic_telemetry_refuses_missing_nonfinite_or_impossible_values(self):
        valid = self.capability_result("diagnostic")
        fields = dict(line.split("=", 1) for line in valid["stdout"].splitlines())
        mutations = [(key, None) for key in fields if key.startswith("diagnostic_")]
        mutations += [
            ("gcn_arch", ""),
            ("hip_runtime_loadable", "false"),
            ("diagnostic_bytes", "1024"),
            ("diagnostic_kernel_launches", "1"),
            ("diagnostic_h2d_bytes", "1024"),
            ("diagnostic_device_allocation_bytes", "1024"),
            ("diagnostic_d2h_bytes", "0"),
            ("diagnostic_kernel_launches", "2.5"),
            ("diagnostic_checksum", "-1"),
            ("diagnostic_checksum", str(2**64)),
        ]
        mutations += [
            (key, value)
            for key in ("diagnostic_kernel_ms", "diagnostic_wall_seconds")
            for value in ("0", "-1", "nan", "inf", "bad")
        ]
        for number, (key, value) in enumerate(mutations):
            directory = self.root / str(number)
            directory.mkdir()
            changed = dict(fields)
            if value is None:
                del changed[key]
            else:
                changed[key] = value
            result = {**valid, "stdout": "\n".join(key + "=" + value for key, value in changed.items())}
            with self.subTest(key=key, value=value), patch.object(collector, "process_owner") as owner:
                owner.return_value.run_bounded_command.side_effect = [self.capability_result("hip"), result]
                with self.assertRaises(ValueError):
                    collector.run_cli_capability_contracts(self.root / "cli.exe", directory, True)
                self.assertEqual(json.loads((directory / "gpu-diagnostic.json").read_text())["result"], result)

    # Purpose: Keep CLI admission a required consumer of the actual measured executable.
    # Inputs: Passing earlier scenarios and a failed CLI contract. Outputs: Collection fails with the original cause.
    def test_cli_admission_failure_prevents_coverage_acceptance(self):
        with (
            patch.object(collector, "coverage_build"),
            patch.object(collector, "run_checked"),
            patch.object(collector, "run_cli_admission", side_effect=RuntimeError("CLI defect")),
            self.assertRaisesRegex(RuntimeError, "CLI defect"),
        ):
            collector.run_scenarios(self.root)

    # Purpose: Prevent failed retries from presenting an older successful measurement as current.
    # Inputs: Independent old report bytes and failures at build admission, collection and report validation.
    # Outputs: Every failure preserves exact historical evidence and removes the old current qualification.
    def test_failed_retry_retires_previous_measurement(self):
        before = {"inputs_sha256": "a" * 64, "receipt_sha256": "b" * 64, "receipt": {"inputs": {"files": {}}}}
        for phase in ("build", "collection", "normalization", "required-consumers"):
            with self.subTest(phase=phase):
                output = self.root / phase
                output.mkdir()
                originals = {
                    "summary.json": b"previous qualified summary",
                    "native.xml": b"previous normalized report",
                    "native-raw.xml": b"previous raw report",
                    "native-process.json": b"previous process result",
                }
                for name, data in originals.items():
                    (output / name).write_bytes(data)
                unrelated = output / "unrelated-evidence.txt"
                unrelated.write_bytes(b"retain unrelated evidence")
                report = {"files": {}}
                with (
                    patch.object(collector, "ROOT", self.root),
                    patch.object(
                        collector,
                        "coverage_build",
                        return_value=before,
                        side_effect=RuntimeError("admission failed") if phase == "build" else None,
                    ),
                    patch.object(collector, "measurement_identity", return_value={}),
                    patch.object(
                        collector,
                        "run_checked",
                        side_effect=RuntimeError("collection failed") if phase == "collection" else None,
                    ),
                    patch.object(collector, "verify_collector"),
                    patch.object(
                        collector,
                        "normalize_report",
                        return_value=report,
                        side_effect=ValueError("normalization failed") if phase == "normalization" else None,
                    ),
                    self.assertRaises((RuntimeError, ValueError)),
                ):
                    collector.collect(self.root / "collector.exe", {"files": {}}, output)
                self.assertFalse((output / "summary.json").exists())
                archives = list(output.glob("previous-measurement-*"))
                self.assertEqual(len(archives), 1)
                self.assertEqual({p.name: p.read_bytes() for p in archives[0].iterdir()}, originals)
                self.assertEqual(unrelated.read_bytes(), b"retain unrelated evidence")

    # Purpose: Reject executable substitution even when its PDB and application receipt remain unchanged.
    # Inputs: A frozen test binary, matching symbols and a controlled mutation during the collector invocation.
    # Outputs: No accepted summary is published for the changed test executable.
    def test_collection_rejects_changed_test_executable(self):
        binary = self.root / "build/Debug"
        binary.mkdir(parents=True)
        for name in (
            "flitzzip_tests.exe",
            "flitzzip_tests.pdb",
            "flitzzip_cli.exe",
            "flitzzip_cli.pdb",
            "FlitzZip.exe",
            "FlitzZip.pdb",
        ):
            (binary / name).write_bytes(b"original native fixture")
        for name in (*collector.SCENARIO_INPUTS, *collector.GUI_SCENARIO_INPUTS):
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"original scenario fixture")
        before = {
            "recipe": {"FLITZZIP_ENABLE_HIP": "OFF"},
            "inputs_sha256": "a" * 64,
            "receipt_sha256": "b" * 64,
            "receipt": {"inputs": {"files": {}}},
        }

        # Purpose: Model external substitution after the collector captures its initial evidence identity.
        # Inputs: Collector boundary and current subtest path. Outputs: A changed binary, symbols or scenario.
        def substitute(*_args):
            target.write_bytes(b"substituted fixture")

        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "validate_current", return_value=before),
            patch.object(collector, "run_checked", side_effect=substitute),
            patch.object(collector, "verify_collector"),
            patch.object(collector, "normalize_report") as normalize,
        ):
            for include_gui, name in (
                (False, "build/Debug/flitzzip_tests.exe"),
                (False, "build/Debug/flitzzip_cli.exe"),
                (False, "build/Debug/flitzzip_cli.pdb"),
                (False, "tools/test_memory_benchmark_corpus.ps1"),
                (True, "build/Debug/FlitzZip.exe"),
                (True, "build/Debug/FlitzZip.pdb"),
                (True, "tools/gui_smoke.ps1"),
                (True, "tools/FlitzZip.GuiSmoke.Ui.psm1"),
                (True, "tools/FlitzZip.GuiSmoke.Pickers.psm1"),
                (True, "tools/FlitzZip.GuiSmoke.Hover.psm1"),
                (True, "tools/FlitzZip.GuiSmoke.Restore.psm1"),
                (True, "tools/process_environment.ps1"),
            ):
                target = self.root / name
                original = target.read_bytes()
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, "changed during coverage"):
                    collector.collect(self.root / "collector.exe", {"files": {}}, self.root, include_gui=include_gui)
                target.write_bytes(original)
            normalize.assert_not_called()
        self.assertFalse((self.root / "summary.json").exists())

    # Purpose: Keep GUI execution explicit and retain its failures through the canonical child-process runner.
    # Inputs: CPU and HIP selections, an admitted receipt and an independently injected GUI failure.
    # Outputs: Only requested GUI work opens windows; all-page arguments and failure propagation remain required.
    def test_gui_scenario_is_explicit_and_fail_closed(self):
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "coverage_build"),
            patch.object(collector, "require_hip_device"),
            patch.object(collector, "run_cli_admission"),
            patch.object(collector, "GUI_SCENARIO_TIMEOUT_SECONDS", 17),
        ):
            for hip_host in (False, True):
                with self.subTest(hip_host=hip_host), patch.object(collector, "run_checked") as run:
                    collector.run_scenarios(self.root, hip_host, False)
                    self.assertEqual(run.call_count, 6)
                    self.assertNotIn("gui-process.json", [call.args[2].name for call in run.call_args_list])
                with patch.object(
                    collector, "run_checked", side_effect=[None] * 6 + [RuntimeError("GUI failure")]
                ) as run:
                    with self.assertRaisesRegex(RuntimeError, "GUI failure"):
                        collector.run_scenarios(self.root, hip_host, True)
                    arguments, timeout, log = run.call_args.args
                    self.assertEqual(
                        arguments,
                        [
                            "powershell.exe",
                            "-NoProfile",
                            "-ExecutionPolicy",
                            "Bypass",
                            "-File",
                            str(self.root / "tools/gui_smoke.ps1"),
                            "-Configuration",
                            "Debug",
                            "-ScenarioTimeoutSeconds",
                            str(collector.GUI_SCENARIO_TIMEOUT_SECONDS),
                            "-ScreenshotPath",
                            str(self.root / "gui.png"),
                        ],
                    )
                    self.assertEqual(log, self.root / "gui-process.json")
                    self.assertEqual(timeout, collector.GUI_SCENARIO_TIMEOUT_SECONDS)
                    self.assertEqual(run.call_count, 7)

    # Purpose: Stop collection at every failed scenario without running later commands or rebuilding binaries.
    # Inputs: CPU Debug receipt and independent subprocess failures at each scenario boundary.
    # Outputs: The original failure propagates, only preceding scenarios run, and each has retained diagnostics.
    def test_scenario_failure_stops_collection(self):
        before = {"recipe": {"FLITZZIP_ENABLE_HIP": "OFF"}}
        expected = ("registry", "cli-help", "cli-version", "cli-plan", "cli-corpus", "cli-formats")
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "validate_current", return_value=before),
        ):
            for failure_at in range(len(expected)):
                outcomes = [None] * failure_at + [RuntimeError("scenario failure")]
                with patch.object(collector, "run_checked", side_effect=outcomes) as run:
                    with self.assertRaisesRegex(RuntimeError, "scenario failure"):
                        collector.run_scenarios(self.root)
                    self.assertEqual(run.call_count, failure_at + 1)
                    self.assertEqual(
                        [call.args[2].name for call in run.call_args_list],
                        [name + "-process.json" for name in expected[: failure_at + 1]],
                    )
                    for call in run.call_args_list[3:]:
                        self.assertEqual(call.args[0][0], "powershell.exe")
                        self.assertEqual(call.args[0][-2:], ["-Configuration", "Debug"])
                    if failure_at == 5:
                        self.assertEqual([call.args[1] for call in run.call_args_list], [900, 300, 300, 300, 300, 1800])
            before["recipe"]["FLITZZIP_ENABLE_HIP"] = "ON"
            with patch.object(collector, "run_checked") as run, self.assertRaisesRegex(ValueError, "HIP OFF"):
                collector.run_scenarios(self.root)
            run.assert_not_called()

    # Purpose: Keep CPU-only CI and actual HIP host collection distinct at the receipt and subprocess boundaries.
    # Inputs: Independently selected build modes and a deliberately conflicting receipt.
    # Outputs: Matching modes propagate; mismatches fail before any scenario launches.
    def test_host_modes_require_matching_build_and_real_gpu(self):
        for hip_host in (False, True):
            for configured in ("OFF", "ON"):
                before = {"recipe": {"FLITZZIP_ENABLE_HIP": configured}}
                with (
                    self.subTest(hip_host=hip_host, configured=configured),
                    patch.object(collector, "validate_current", return_value=before) as validate,
                    patch.object(collector, "require_hip_device") as require,
                    patch.object(collector, "run_checked") as run,
                    patch.object(collector, "run_cli_admission") as admission,
                ):
                    if hip_host != (configured == "ON"):
                        with self.assertRaisesRegex(ValueError, "selected measurement mode"):
                            collector.run_scenarios(self.root, hip_host)
                        run.assert_not_called()
                        require.assert_not_called()
                        admission.assert_not_called()
                    else:
                        collector.run_scenarios(self.root, hip_host)
                        self.assertEqual(run.call_count, 6)
                        self.assertEqual(require.call_count, int(hip_host))
                        admission.assert_called_once_with(
                            collector.ROOT / "build/Debug/flitzzip_cli.exe", self.root, hip_host=hip_host
                        )
                    validate.assert_called_once_with(collector.ROOT, "Debug", hip_host)

    # Purpose: Prevent unavailable, truncated or ambiguous device output from qualifying a HIP host run.
    # Inputs: Native capability fields and independent field, count, duplication and truncation failures.
    # Outputs: Each invalid report fails before the native registry; complete capability evidence is accepted.
    def test_hip_host_requires_complete_capability_evidence(self):
        fields = ("hip_compiled", "hip_runtime_loadable", "hip_kernel_loadable", "available")
        text = "\n".join([*(name + "=true" for name in fields), "device_count=1", "status=AMD HIP ready"])
        valid = {"stdout": text, "output_truncated": False}
        invalid = [
            {"stdout": text.replace(name + "=true", name + "=false"), "output_truncated": False} for name in fields
        ]
        invalid.extend(
            {"stdout": text.replace("device_count=1", "device_count=" + count), "output_truncated": False}
            for count in ("0", "-1", "", "unknown", "1.5")
        )
        invalid.extend(
            [
                {"stdout": text, "output_truncated": True},
                {"stdout": text + "\navailable=true", "output_truncated": False},
                {"stdout": text + "\nmalformed", "output_truncated": False},
            ]
        )
        for result in invalid:
            with (
                self.subTest(result=result),
                patch.object(collector, "run_checked", return_value=result),
                self.assertRaisesRegex(ValueError, "HIP host coverage (requires|contains duplicate fields)"),
            ):
                collector.require_hip_device(self.root)
        with patch.object(collector, "run_checked", return_value=valid) as run:
            collector.require_hip_device(self.root)
            self.assertEqual(run.call_args.args[0][-1], "gpu-info")
            self.assertEqual(run.call_args.args[2], self.root / "gpu-info-process.json")

    # Purpose: Reserve the optional GUI stage's budget without shortening the existing native/CLI transaction.
    # Inputs: CPU/HIP selections with and without GUI; the runner stops at its first profiled invocation.
    # Outputs: The outer deadline is explicit, bounded and mode-specific; the actual stage flags remain intact.
    def test_gui_collection_adds_its_stage_budget(self):
        for hip_host, include_gui, expected_timeout in (
            (False, False, 2700),
            (True, False, 2700),
            (False, True, 3600),
            (True, True, 3600),
        ):
            with (
                self.subTest(hip_host=hip_host, include_gui=include_gui),
                patch.object(collector, "ROOT", self.root),
                patch.object(collector, "coverage_build", return_value={}),
                patch.object(collector, "measurement_identity", return_value={}),
                patch.object(collector, "run_checked", side_effect=RuntimeError("captured invocation")) as run,
                self.assertRaisesRegex(RuntimeError, "captured invocation"),
            ):
                collector.collect(self.root / "collector.exe", {"files": {}}, self.root, hip_host, include_gui)
            arguments, timeout, log = run.call_args.args
            self.assertEqual(timeout, expected_timeout)
            self.assertEqual("--gui" in arguments, include_gui)
            self.assertEqual("--hip-host" in arguments, hip_host)
            self.assertEqual(log, self.root / "native-process.json")

    # Purpose: Never label debugger coverage of a HIP-enabled executable as measured device instructions.
    # Inputs: A source-bound host report and explicit HIP selection.
    # Outputs: The child uses HIP mode; summary retains host scope and leaves device measurement false.
    def test_hip_collection_preserves_host_only_scope(self):
        sources = [
            "src/core/archive_format.cpp",
            "src/core/path_safety.cpp",
            "src/zip/zip_adapter.cpp",
            "src/cli/main.cpp",
            "src/cli/memory_benchmark.cpp",
            "src/cli/memory_benchmark_source.cpp",
        ]
        before = {
            "inputs_sha256": "a" * 64,
            "receipt_sha256": "b" * 64,
            "receipt": {"inputs": {"files": sources + ["src/gpu/unmeasured.cpp"]}},
        }
        identities = {"build/Debug/flitzzip_tests.pdb": "c" * 64, "build/Debug/flitzzip_tests.exe": "d" * 64}
        report = {"files": sources, "lines_valid": 8, "lines_covered": 7, "uncovered_lines": {sources[0]: [1]}}
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "coverage_build", return_value=before) as build,
            patch.object(collector, "measurement_identity", return_value=identities),
            patch.object(collector, "run_checked") as run,
            patch.object(collector, "verify_collector"),
            patch.object(collector, "normalize_report", return_value=report),
            patch.object(collector, "digest", return_value="e" * 64),
        ):
            collector.collect(self.root / "collector.exe", {"files": {}, "version": "fixture"}, self.root, True)
        self.assertEqual([call.args for call in build.call_args_list], [(True,), (True,)])
        self.assertEqual(run.call_args.args[0][-2:], ["--run-scenarios", "--hip-host"])
        summary = json.loads((self.root / "summary.json").read_text())
        self.assertEqual(summary["scope"], "native-hip-host-first-party-lines")
        self.assertIs(summary["gpu_device_coverage"], False)
        self.assertEqual(summary["unmeasured_source_files"], ["src/gpu/unmeasured.cpp"])
        self.assertEqual(summary["uncovered_lines"], report["uncovered_lines"])

    # Purpose: Prevent a CLI-only report or omitted child option from being accepted as GUI coverage.
    # Inputs: Independent native/GUI source inventories and explicit GUI collection.
    # Outputs: Missing GUI consumers fail; accepted reports retain original hits, symbols and host-only scope.
    def test_gui_collection_requires_gui_source_evidence(self):
        native = [
            "src/core/archive_format.cpp",
            "src/core/path_safety.cpp",
            "src/zip/zip_adapter.cpp",
            "src/cli/main.cpp",
            "src/cli/memory_benchmark.cpp",
            "src/cli/memory_benchmark_source.cpp",
        ]
        gui = ["src/app/main.cpp", "src/app/main_window.cpp"]
        identities = {"build/Debug/flitzzip_tests.pdb": "c" * 64, "build/Debug/flitzzip_tests.exe": "d" * 64}
        before = {
            "inputs_sha256": "a" * 64,
            "receipt_sha256": "b" * 64,
            "receipt": {"inputs": {"files": native + gui + ["src/app/unmeasured.cpp"]}},
        }
        for measured_gui in (False, True):
            output = self.root / str(measured_gui)
            output.mkdir()
            report = {
                "files": native + (gui if measured_gui else []),
                "lines_valid": 12,
                "lines_covered": 9,
                "uncovered_lines": {"src/app/main_window.cpp": [42, 43, 44]},
            }
            with (
                self.subTest(measured_gui=measured_gui),
                patch.object(collector, "ROOT", self.root),
                patch.object(collector, "coverage_build", return_value=before),
                patch.object(collector, "measurement_identity", return_value=identities) as identity,
                patch.object(collector, "run_checked") as run,
                patch.object(collector, "verify_collector"),
                patch.object(collector, "normalize_report", return_value=report),
                patch.object(collector, "digest", return_value="e" * 64),
            ):
                if not measured_gui:
                    with self.assertRaisesRegex(ValueError, "missed required GUI consumers"):
                        collector.collect(self.root / "collector.exe", {"files": {}}, output, True, True)
                    self.assertFalse((output / "summary.json").exists())
                    continue
                collector.collect(self.root / "collector.exe", {"files": {}, "version": "fixture"}, output, True, True)
                self.assertEqual([call.args for call in identity.call_args_list], [(True,), (True,)])
                self.assertEqual(run.call_args.args[0][-3:], ["--run-scenarios", "--hip-host", "--gui"])
            summary = json.loads((output / "summary.json").read_text())
            self.assertIs(summary["gui_host_coverage"], True)
            self.assertIs(summary["gpu_device_coverage"], False)
            self.assertEqual(summary["measurement_inputs"], identities)
            self.assertEqual(summary["lines_covered"], 9)
            self.assertEqual(summary["lines_valid"], 12)
            self.assertEqual(summary["uncovered_lines"], report["uncovered_lines"])
            self.assertEqual(summary["unmeasured_source_files"], ["src/app/unmeasured.cpp"])

    # Purpose: Detect output debris created by capability probes after all CLI rejection fixtures remain intact.
    # Inputs: Owned admission directory with zero rejection cases and one simulated unexpected capability artifact.
    # Outputs: Final inventory validation rejects the extra file instead of accepting contaminated evidence.
    def test_cli_capability_debris_is_rejected(self):
        def leave_debris(_binary, directory, _hip_host):
            (directory / "unexpected.tmp").write_bytes(b"unexpected capability output")
            return set()

        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector.uuid, "uuid4", return_value=SimpleNamespace(hex="owned")),
            patch.object(collector, "cli_admission_cases", return_value=[]),
            patch.object(collector, "run_cli_inspection_contracts", return_value=[]),
            patch.object(collector, "run_cli_capability_contracts", side_effect=leave_debris),
            self.assertRaisesRegex(RuntimeError, "unexpected output files"),
        ):
            collector.run_cli_admission(self.root / "cli.exe", self.root)

    # Purpose: Require parser, filesystem, ZIP and memory-benchmark sources in every accepted native report.
    # Inputs: Stable build and identity evidence with a normalized report that omits all mandatory consumers.
    # Outputs: Collection fails before summary publication even though the collector command itself succeeded.
    def test_collection_requires_all_native_consumer_sources(self):
        output = self.root / "missing-native-consumers"
        output.mkdir()
        before = {
            "inputs_sha256": "a" * 64,
            "receipt_sha256": "b" * 64,
            "receipt": {"inputs": {"files": {"src/core/archive_format.cpp": "fixture"}}},
        }
        identities = {
            "build/Debug/flitzzip_tests.pdb": "c" * 64,
            "build/Debug/flitzzip_tests.exe": "d" * 64,
        }
        report = {"files": [], "lines_valid": 0, "lines_covered": 0, "uncovered_lines": {}}
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "coverage_build", return_value=before),
            patch.object(collector, "measurement_identity", return_value=identities),
            patch.object(collector, "run_checked"),
            patch.object(collector, "verify_collector"),
            patch.object(collector, "normalize_report", return_value=report),
            self.assertRaisesRegex(ValueError, "missed required native"),
        ):
            collector.collect(self.root / "collector.exe", {"files": {}}, output)
        self.assertFalse((output / "summary.json").exists())

    # Purpose: Keep public CLI modes explicit and prevent provisioning from silently ignoring measurement flags.
    # Inputs: Each parser route, an owned lock and controlled provision/scenario/collection boundaries.
    # Outputs: Exact mode propagation succeeds and irrelevant flags fail before side effects.
    def test_main_routes_modes_and_rejects_ambiguous_flags(self):
        self.enterContext(patch.object(collector, "ROOT", self.root))
        self.enterContext(patch.object(collector, "os", SimpleNamespace(name="nt", path=os.path)))
        lock = {"version": "fixture"}
        lock_path = self.root / "collector-lock.json"
        lock_path.write_text(json.dumps(lock), encoding="utf-8")
        with (
            patch("sys.argv", ["native_coverage", "--provision-only", "--gui"]),
            self.assertRaisesRegex(ValueError, "require coverage collection"),
        ):
            collector.main()
        self.assertFalse((self.root / "out/coverage-gui").exists())
        with (
            patch("sys.argv", ["native_coverage", "--run-scenarios", "--hip-host", "--gui"]),
            patch.object(collector, "run_scenarios") as scenarios,
        ):
            collector.main()
        scenarios.assert_called_once_with(self.root / "out/coverage-hip-host-gui", True, True)
        executable = self.root / "collector.exe"
        with (
            patch.object(collector, "LOCK", lock_path),
            patch("sys.argv", ["native_coverage", "--provision-only"]),
            patch.object(collector, "provision", return_value=executable) as provision,
            redirect_stdout(io.StringIO()) as output,
        ):
            collector.main()
        provision.assert_called_once_with(lock, self.root / "out/coverage")
        self.assertIn("Verified OpenCppCoverage fixture", output.getvalue())
        with (
            patch.object(collector, "LOCK", lock_path),
            patch("sys.argv", ["native_coverage", "--gui"]),
            patch.object(collector, "provision", return_value=executable),
            patch.object(collector, "collect") as collect,
        ):
            collector.main()
        collect.assert_called_once_with(executable, lock, self.root / "out/coverage-gui", False, True)

    def test_main_rejects_unsupported_host_before_creating_output(self):
        with (
            patch.object(collector, "ROOT", self.root),
            patch.object(collector, "os", SimpleNamespace(name="posix", path=os.path)),
            patch("sys.argv", ["native_coverage"]),
            self.assertRaisesRegex(ValueError, "Windows MSVC/PDB"),
        ):
            collector.main()
        self.assertFalse((self.root / "out").exists())

    # Purpose: Supply independent device-absence observations without borrowing the production status formatter.
    # Inputs: The CLI command. Outputs: A complete expected process record with no device or kernel availability.
    @staticmethod
    def absence_result(command):
        fields = {
            "hip_compiled": "true",
            "hip_runtime_loadable": "true",
            "hip_kernel_loadable": "false",
            "available": "false",
            "device_count": "0",
            "selected_device": "-1",
            "status": "No AMD HIP device is available",
        }
        if command == "dependency-check":
            fields["dependency_status"] = "missing_amd_gpu"
        return {
            "stdout": "\n".join(key + "=" + value for key, value in fields.items()),
            "stderr": "",
            "exit_code": 12 if command == "dependency-check" else 1,
            "timed_out": False,
            "output_limit_exceeded": False,
            "output_truncated": False,
        }

    # Purpose: Keep visibility changes scoped and require both no-device classification and Neutron refusal.
    # Inputs: Absent, empty and configured prior masks with independently controlled child observations.
    # Outputs: Exact restored environment, bounded status commands and the required-GPU rejection contract.
    def test_device_absence_restores_visibility_and_preserves_required_gpu_policy(self):
        for index, previous in enumerate((None, "", "0,2")):
            directory = self.root / f"absence-{index}"
            directory.mkdir()
            environment = {} if previous is None else {"HIP_VISIBLE_DEVICES": previous}
            with (
                self.subTest(previous=previous),
                patch.dict(os.environ, environment, clear=True),
                patch.object(collector, "process_owner") as owner,
                patch.object(collector, "run_cli_admission_case") as rejection,
            ):
                snapshot = dict(os.environ)
                observed_masks = []

                # Purpose: Observe actual child-launch conditions. Inputs: Fixed command. Outputs: Independent result.
                def child(command, *, masks, expected_directory, **limits):
                    masks.append(os.environ.get("HIP_VISIBLE_DEVICES"))
                    self.assertEqual(limits["timeout_seconds"], 30)
                    self.assertEqual(limits["working_directory"], expected_directory)
                    return self.absence_result(command[1])

                owner.return_value.run_bounded_command.side_effect = partial(
                    child, masks=observed_masks, expected_directory=directory
                )
                names = collector.run_cli_device_absence_contracts(
                    self.root / "cli.exe", directory, directory / "source", directory / "destination"
                )
                self.assertEqual(observed_masks, ["-1", "-1"])
                self.assertEqual(dict(os.environ), snapshot)
                self.assertEqual(
                    names, ["no-device-gpu-info.json", "no-device-dependency-check.json", "no-device-neutron.json"]
                )
                case = rejection.call_args.args[1]
                self.assertIn("--neutron-star", case[0])
                self.assertIn("--require-gpu", case[0])
                self.assertEqual(case[1:], (1, "No AMD HIP device is available"))

    # Purpose: Reject ambiguous absence observations and always restore subsequent commands' visibility.
    # Inputs: Wrong/unknown device counts, capability flags, exit status and incomplete or failed transport.
    # Outputs: No admission of the Neutron case; raw first-command evidence survives rejection.
    def test_device_absence_rejects_false_or_incomplete_status(self):
        mutations = [
            ("stdout", self.absence_result("gpu-info")["stdout"].replace("device_count=0", "device_count=-1")),
            ("stdout", self.absence_result("gpu-info")["stdout"].replace("available=false", "available=true")),
            (
                "stdout",
                self.absence_result("gpu-info")["stdout"].replace(
                    "hip_runtime_loadable=true", "hip_runtime_loadable=false"
                ),
            ),
            (
                "stdout",
                self.absence_result("gpu-info")["stdout"].replace(
                    "hip_kernel_loadable=false", "hip_kernel_loadable=true"
                ),
            ),
            ("stdout", self.absence_result("gpu-info")["stdout"] + "\ndevice_count=0"),
            ("exit_code", 13),
            ("stderr", "native failure"),
            ("timed_out", True),
            ("output_limit_exceeded", True),
            ("output_truncated", True),
        ]
        for index, (field, value) in enumerate(mutations):
            directory = self.root / f"invalid-absence-{index}"
            directory.mkdir()
            result = self.absence_result("gpu-info")
            result[field] = value
            with (
                self.subTest(field=field, index=index),
                patch.dict(os.environ, {"HIP_VISIBLE_DEVICES": "0"}),
                patch.object(collector, "process_owner") as owner,
                patch.object(collector, "run_cli_admission_case") as rejection,
            ):
                owner.return_value.run_bounded_command.return_value = result
                with self.assertRaises((ValueError, RuntimeError)):
                    collector.run_cli_device_absence_contracts(
                        self.root / "cli.exe", directory, directory / "source", directory / "destination"
                    )
                self.assertEqual(os.environ["HIP_VISIBLE_DEVICES"], "0")
                rejection.assert_not_called()
                retained = json.loads((directory / "no-device-gpu-info.json").read_text())
                self.assertEqual(retained["result"], result)

    # Purpose: Restore visibility when launch, dependency classification or the required-GPU rejection itself fails.
    # Inputs: Each controller failure stage and a pre-existing visibility selection.
    # Outputs: Original selection survives every exception; none of the failures is admitted as successful coverage.
    def test_device_absence_restores_environment_after_each_failed_stage(self):
        for stage in ("gpu-launch", "dependency-launch", "dependency-status", "neutron"):
            directory = self.root / stage
            directory.mkdir()
            results = [self.absence_result("gpu-info"), self.absence_result("dependency-check")]
            if stage == "gpu-launch":
                results[0] = OSError("controlled native launch failure")
            elif stage == "dependency-launch":
                results[1] = OSError("controlled native launch failure")
            elif stage == "dependency-status":
                results[1]["stdout"] = results[1]["stdout"].replace(
                    "missing_amd_gpu", "hip_initialization_or_kernel_failure"
                )
            with (
                self.subTest(stage=stage),
                patch.dict(os.environ, {"HIP_VISIBLE_DEVICES": "0,1"}),
                patch.object(collector, "process_owner") as owner,
                patch.object(
                    collector, "run_cli_admission_case", side_effect=RuntimeError("controlled Neutron failure")
                ),
            ):
                owner.return_value.run_bounded_command.side_effect = results
                with self.assertRaises((OSError, RuntimeError, ValueError)):
                    collector.run_cli_device_absence_contracts(
                        self.root / "cli.exe", directory, directory / "source", directory / "destination"
                    )
                self.assertEqual(os.environ["HIP_VISIBLE_DEVICES"], "0,1")

    # Purpose: Keep actual no-device checks in HIP qualification without assigning them to CPU-only builds.
    # Inputs: Both explicit measurement modes and the existing independent fixture builder.
    # Outputs: Only HIP routes the real source/destination through the absence consumer.
    def test_hip_admission_routes_device_absence_contracts(self):
        for hip in (False, True):
            with (
                self.subTest(hip=hip),
                patch.object(collector, "ROOT", self.root),
                patch.object(collector, "cli_admission_cases", return_value=[]),
                patch.object(collector, "run_cli_inspection_contracts", return_value=[]) as inspection,
                patch.object(collector, "run_cli_capability_contracts", return_value=[]),
                patch.object(collector, "run_cli_device_absence_contracts", return_value=[]) as absence,
            ):
                collector.run_cli_admission(self.root / "cli.exe", self.root, hip_host=hip)
                inspection.assert_called_once()
                self.assertEqual(absence.call_count, int(hip))
                if hip:
                    self.assertEqual(absence.call_args.args[2].name, "input with spaces.txt")
                    self.assertEqual(absence.call_args.args[3].name, "preserved.zip")

    # Purpose: Keep direct module execution connected to the same argparse contract as imported calls.
    # Inputs: The standard help option. Outputs: A clean zero-status SystemExit before host or artifact access.
    def test_direct_entrypoint_help(self):
        with (
            patch.object(sys, "argv", ["native_coverage.py", "--help"]),
            patch.object(sys, "stdout", io.StringIO()),
            self.assertRaises(SystemExit) as status,
        ):
            runpy.run_path(str(Path(collector.__file__).resolve()), run_name="__main__")
        self.assertEqual(status.exception.code, 0)


@unittest.skipUnless(os.name == "nt" and os.environ.get("GITHUB_ACTIONS") == "true", "Hosted Windows only")
class NativeCoverageWindowsCustodyTests(unittest.TestCase):
    """Qualify the prospective verifier's actual Windows input identity, not coverage."""

    fields = ("st_dev", "st_ino", "st_mode", "st_nlink", "st_size", "st_mtime_ns", "st_ctime_ns")

    def setUp(self):
        self.assertEqual(sys.platform, "win32")
        self.assertEqual(sys.version_info[:2], (3, 13))
        cache = Path(os.environ["RUNNER_TOOL_CACHE"]).resolve(strict=True)
        executable = Path(sys.executable).resolve(strict=True)
        self.assertTrue(executable.is_relative_to(cache / "Python"))
        runner_temp = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
        self.assertTrue(runner_temp.is_dir())
        self.fixture = tempfile.TemporaryDirectory(prefix="flitz-native-custody-", dir=runner_temp)
        self.addCleanup(self.fixture.cleanup)
        self.root = Path(self.fixture.name).resolve(strict=True)
        self.assertTrue(self.root.is_relative_to(runner_temp))

    def mark(self, state):
        return tuple(getattr(state, name) for name in self.fields)

    def join(self, expected, actual):
        changed = tuple(
            name for name, a, b in zip(self.fields, self.mark(expected), self.mark(actual), strict=True) if a != b
        )
        self.assertEqual(changed, (), "native named/held identity differs")

    def plain(self, state):
        return stat.S_ISREG(state.st_mode) and not state.st_file_attributes & 0x400

    def test_exact_named_held_identity_and_extent(self):
        for count in (0, 1, 4096):
            with self.subTest(count=count):
                leaf = self.root / f"stable-{count}.bin"
                data = bytes(index % 251 for index in range(count))
                with leaf.open("xb") as stream:
                    self.assertEqual(stream.write(data), count)
                before = leaf.lstat()
                self.assertTrue(self.plain(before))
                self.assertEqual(before.st_nlink, 1)
                self.assertEqual(before.st_size, count)
                with leaf.open("rb") as stream:
                    first = os.fstat(stream.fileno())
                    self.assertTrue(self.plain(first))
                    self.join(before, first)
                    self.assertEqual(stream.read(count), data)
                    self.assertEqual(stream.read(1), b"")
                    self.join(first, os.fstat(stream.fileno()))
                    self.join(before, leaf.lstat())
                self.join(before, leaf.lstat())
        print(f"ZIP_NATIVE_CUSTODY_WINDOWS stable=3 exact_fields=7 EOF=3 python={sys.version.split()[0]}")

    def test_exact_extent_and_hardlink_refusal_prerequisites(self):
        leaf = self.root / "unique.bin"
        alias = self.root / "alias.bin"
        with leaf.open("xb") as stream:
            self.assertEqual(stream.write(b"123"), 3)
        before = leaf.lstat()
        self.assertTrue(self.plain(before))
        self.assertEqual(before.st_nlink, 1)
        self.assertGreater(before.st_size, 2)
        os.link(leaf, alias)
        self.assertEqual(leaf.lstat().st_nlink, 2)
        self.assertEqual(alias.lstat().st_nlink, 2)
        self.assertTrue(self.plain(alias.lstat()))
        print("ZIP_NATIVE_CUSTODY_WINDOWS extent=1 linked_names=2 refusal_predicates=3 body_alias_read=0")

    def test_git_no_filter_raw_identity(self):
        # No inherited Git repository/config overrides, network, or global writes.
        environment = {key: value for key, value in os.environ.items() if not key.upper().startswith("GIT_")}
        environment.update({"GIT_CONFIG_NOSYSTEM": "1", "GIT_CONFIG_GLOBAL": os.devnull, "GIT_TERMINAL_PROMPT": "0"})

        def git(*args, data=b""):
            result = subprocess.run(
                ["git", "-C", str(self.root), *args],
                input=data,
                capture_output=True,
                env=environment,
                check=True,
                timeout=15,
            )
            self.assertEqual(result.stderr, b"")
            self.assertLessEqual(len(result.stdout), 4096)
            return result.stdout

        version = git("--version").decode("ascii").strip()
        self.assertRegex(version, r"^git version [0-9.]+(?:\.windows\.[0-9]+)?$")
        self.assertEqual(git("-c", "init.defaultBranch=main", "init", "--object-format=sha1", "--quiet"), b"")
        source = self.root / "src"
        source.mkdir()
        (self.root / ".gitattributes").write_bytes(b"*.cpp text eol=lf\n*.hpp text eol=lf\n")
        (source / "a.cpp").write_bytes(b"hello\n")
        (source / "b.hpp").write_bytes(b"world\n")
        names = b"src/a.cpp\nsrc/b.hpp\n"
        exact = b"ce013625030ba8dba906f756967f9e9ca394464a\ncc628ccd10742baea8241c5924df992b5c019f71\n"
        hashes = git("hash-object", "--no-filters", "--stdin-paths", data=names)
        self.assertIn(hashes, (exact, exact.replace(b"\n", b"\r\n")))
        (source / "a.cpp").write_bytes(b"hello\r\n")
        changed = git("hash-object", "--no-filters", "--stdin-paths", data=names)
        changed_exact = b"ef0493b275aa2080237f676d2ef6559246f56636\ncc628ccd10742baea8241c5924df992b5c019f71\n"
        self.assertIn(changed, (changed_exact, changed_exact.replace(b"\n", b"\r\n")))
        self.assertNotEqual(changed.splitlines(), hashes.splitlines())
        print(f"ZIP_NATIVE_CUSTODY_WINDOWS git_raw=2 CRLF_refused=1 {version}")

    def test_win32_handle_identity_and_actual_refusals(self):
        filesystems = set()
        for count in (0, 1, 4096):
            leaf = self.root / f"win32-{count}.bin"
            data = bytes(index % 251 for index in range(count))
            with leaf.open("xb") as stream:
                self.assertEqual(stream.write(data), count)
            actual, filesystem = reports._windows_verified_read(self.root, leaf, count)
            self.assertEqual(actual, data)
            self.assertIn(filesystem, ("ntfs", "refs"))
            filesystems.add(filesystem)
            self.assertEqual(reports._verified_read(self.root, leaf, count), data)
            if count:
                with self.assertRaises(ValueError):
                    reports._verified_read(self.root, leaf, count - 1)
        original = self.root / "win32-1.bin"
        alias = self.root / "win32-link.bin"
        os.link(original, alias)
        for leaf in (original, alias):
            with self.assertRaises(ValueError):
                reports._verified_read(self.root, leaf, 1)
        print(
            f"ZIP_NATIVE_WIN32_HANDLE_CUSTODY PASS fixture_files=3 extent_refusals=2 "
            f"hardlink_refusals=2 filesystem={','.join(sorted(filesystems))}"
        )

    def test_win32_actual_tracked_source_identity(self):
        # Use the actual hosted checkout, not RUNNER_TEMP (which may live on a
        # different filesystem). Read every native src role, exact no-filter
        # Git blob, from full current HEAD and independently hash held bytes.
        checkout = Path(os.environ["GITHUB_WORKSPACE"]).resolve(strict=True)
        head = os.environ["GITHUB_SHA"]
        self.assertRegex(head, r"^[0-9a-f]{40}$")
        wire = reports._git_output(checkout, ["rev-parse", "--verify", "HEAD"], 128)
        self.assertIn(wire, ((head + "\n").encode("ascii"), (head + "\r\n").encode("ascii")))
        tree = reports.native_src_tree(
            reports._git_output(
                checkout,
                ["ls-tree", "-r", "-z", "--full-tree", "HEAD", "--", "src"],
                reports.MAX_REPORT_BYTES,
            )
        )
        names = sorted(name for name in tree if Path(name).suffix in reports.NATIVE_SOURCE_SUFFIXES)
        self.assertGreater(len(names), 0)
        name_wire = ("\n".join(names) + "\n").encode("ascii")
        reports.verify_native_blob_wire(
            tree,
            names,
            reports._git_output(
                checkout,
                ["hash-object", "--no-filters", "--stdin-paths"],
                reports.MAX_REPORT_BYTES,
                name_wire,
            ),
        )
        total = 0
        filesystems = set()
        for name in names:
            data, filesystem = reports._windows_verified_read(
                checkout, checkout / name, reports.MAX_VERIFY_SOURCE_BYTES
            )
            total += len(data)
            self.assertLessEqual(total, reports.MAX_VERIFY_SOURCE_TOTAL)
            reports._verify_held_native_blob(checkout, data, tree[name])
            filesystems.add(filesystem)
        self.assertEqual(reports._git_output(checkout, ["rev-parse", "--verify", "HEAD"], 128), wire)
        print(
            f"ZIP_NATIVE_WIN32_TRACKED_CUSTODY PASS files={len(names)} bytes={total} "
            f"filesystem={','.join(sorted(filesystems))} full_git_blob_match=YES"
        )


class NativeSameRunEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        (self.root / "src").mkdir()
        self.roster = {}
        for name, body in (
            ("src/a.cpp", b"one\n two\nthree\n"),
            ("src/b.hpp", b"zero\nlast"),
            ("src/c.cpp", b"unused\n"),
        ):
            (self.root / name).write_bytes(body)
            self.roster[name] = {
                "sha256": hashlib.sha256(body).hexdigest(),
                "lines": body.count(b"\n") + bool(body and not body.endswith(b"\n")),
            }
        rows = (
            '<class filename="src/a.cpp"><lines><line number="1" hits="0"/>'
            '<line number="2" hits="0"/></lines></class>'
            '<class filename="src/a.cpp"><lines><line number="1" hits="3"/>'
            '<line number="2" hits="0"/></lines></class>'
            '<class filename="src/b.hpp"><lines><line number="2" hits="7"/></lines></class>'
        )
        self.raw = self.xml(str(self.root), rows)
        self.normalized = self.xml(".", rows)
        self.summary = {
            "files": ["src/a.cpp", "src/b.hpp"],
            "lines_valid": 3,
            "lines_covered": 2,
            "uncovered_lines": {"src/a.cpp": [2]},
            "unmeasured_source_files": ["src/c.cpp"],
            "report_sha256": hashlib.sha256(self.normalized).hexdigest(),
        }

    @staticmethod
    def xml(root, rows):
        element = ET.Element("source")
        element.text = root
        return (
            b"<coverage><sources>"
            + ET.tostring(element, encoding="utf-8")
            + b"</sources><packages><package><classes>"
            + rows.encode("ascii")
            + b"</classes></package></packages></coverage>"
        )

    def verify(self, raw=None, normalized=None, summary=None, roster=None):
        return reports.verify_native_evidence(
            self.raw if raw is None else raw,
            self.normalized if normalized is None else normalized,
            self.summary if summary is None else summary,
            self.root,
            self.roster if roster is None else roster,
        )

    def test_exact_duplicate_union_no_line_or_scope_inflation(self):
        lcov, receipt = self.verify()
        self.assertEqual(
            lcov,
            b"SF:src/a.cpp\nDA:1,1\nDA:2,0\nLF:2\nLH:1\nend_of_record\n"
            b"SF:src/b.hpp\nDA:2,1\nLF:1\nLH:1\nend_of_record\n",
        )
        self.assertEqual(receipt["raw_line_records"], 5)
        self.assertEqual(receipt["duplicate_line_records"], 2)
        self.assertEqual(receipt["raw_report_sha256"], hashlib.sha256(self.raw).hexdigest())
        self.assertEqual(receipt["unique_line_lcov_sha256"], hashlib.sha256(lcov).hexdigest())
        self.assertIsNone(receipt["branch_coverage"])
        self.assertEqual(receipt["unmeasured_source_files"], ["src/c.cpp"])
        self.assertEqual(receipt["compiled_or_uncompiled"], "not established by legacy line collector")

    def test_raw_normalized_multiplicity_and_hit_changes_refused(self):
        for changed in (
            self.normalized.replace(b'hits="3"', b'hits="1"'),
            self.normalized.replace(b'<line number="2" hits="0"/>', b"", 1),
            self.normalized.replace(b'<line number="2" hits="7"/>', b'<line number="1" hits="7"/>'),
        ):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                self.verify(normalized=changed)
        with self.assertRaises(ValueError):
            self.verify(raw=self.raw.replace(b'hits="7"', b'hits="0"'))

    def test_summary_and_complete_unmeasured_partition_refused(self):
        for key, value in (
            ("files", ["src/a.cpp"]),
            ("lines_valid", 5),
            ("lines_covered", 3),
            ("uncovered_lines", {}),
            ("unmeasured_source_files", []),
            ("report_sha256", "0" * 64),
        ):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.verify(summary={**self.summary, key: value})
        with self.assertRaises(ValueError):
            self.verify(roster={name: row for name, row in self.roster.items() if name != "src/b.hpp"})

    def test_foreign_alias_extent_and_xml_refused(self):
        for name in (b"src//a.cpp", b"src/../src/a.cpp", b"src/A.cpp", b"../foreign.cpp"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.verify(normalized=self.normalized.replace(b"src/a.cpp", name, 1))
        with self.assertRaises(ValueError):
            self.verify(raw=self.raw.replace(b"src/a.cpp", b"src/missing.cpp", 1))
        with self.assertRaises(ValueError):
            self.verify(normalized=self.normalized.replace(b'number="2" hits="7"', b'number="3" hits="7"'))
        with self.assertRaises(ValueError):
            self.verify(raw=b'<!DOCTYPE coverage [<!ENTITY x "x">]>' + self.raw)
        with self.assertRaises(ValueError):
            self.verify(normalized=self.normalized.replace(b"<source>.</source>", b"<source>src</source>"))

    def test_native_tree_exact_roles_and_typed_refusals(self):
        tree = b"100644 blob " + b"a" * 40 + b"\tsrc/a.cpp\x00"
        self.assertEqual(reports.native_src_tree(tree), {"src/a.cpp": "a" * 40})
        for malformed in (
            tree[:-1],
            tree + tree,
            tree.replace(b"100644", b"120000"),
            tree.replace(b"src/a.cpp", b"src/./a.cpp"),
            tree.replace(b"src/a.cpp", b"foreign/a.cpp"),
            tree.replace(b"a" * 40, b"g" * 40),
        ):
            with self.subTest(malformed=malformed), self.assertRaises(ValueError):
                reports.native_src_tree(malformed)

    def test_exact_native_git_blob_wire(self):
        tree = {"src/a.cpp": "a" * 40, "src/b.hpp": "b" * 40}
        names = sorted(tree)
        wire = ("\n".join(tree[name] for name in names) + "\n").encode("ascii")
        reports.verify_native_blob_wire(tree, names, wire)
        reports.verify_native_blob_wire(tree, names, wire.replace(b"\n", b"\r\n"))
        for changed in (wire[:-1], wire.replace(b"a" * 40, b"c" * 40), wire + b"\n"):
            with self.assertRaises(ValueError):
                reports.verify_native_blob_wire(tree, names, changed)
        with self.assertRaises(ValueError):
            reports.verify_native_blob_wire(tree, list(reversed(names)), wire)

    def test_windows_drive_anchor_lexical_refusal(self):
        for anchor in ("C:\\", "d:\\"):
            self.assertEqual(reports._windows_drive_anchor(anchor), anchor)
        for anchor in ("", "C:", "C:/", "\\\\example.invalid\\share\\", "\\\\?\\C:\\"):
            with self.subTest(anchor=anchor), self.assertRaises(ValueError):
                reports._windows_drive_anchor(anchor)

        def forbidden_resolve(**kwargs):
            self.fail("unsupported lexical anchor reached path resolution")

        untouched = SimpleNamespace(anchor="\\\\example.invalid\\share\\", resolve=forbidden_resolve)
        with patch.object(reports.os, "name", "nt"), self.assertRaisesRegex(ValueError, "drive anchor"):
            reports._verified_read(untouched, untouched, 1)

    def test_held_native_blob_exact_stdin_join(self):
        data = b"hello\n"
        native = "ce013625030ba8dba906f756967f9e9ca394464a"
        exact = (native + "\n").encode("ascii")
        for wire in (exact, exact.replace(b"\n", b"\r\n")):
            with patch.object(reports, "_git_output", return_value=wire) as git:
                reports._verify_held_native_blob(self.root, data, native)
                git.assert_called_once_with(self.root, ["hash-object", "--stdin", "--no-filters"], 128, data)
        for wire in (b"ef0493b275aa2080237f676d2ef6559246f56636\n", exact[:-1], exact + b"\n"):
            with patch.object(reports, "_git_output", return_value=wire), self.assertRaises(ValueError):
                reports._verify_held_native_blob(self.root, data, native)
        with patch.object(reports, "_git_output") as git, self.assertRaises(ValueError):
            reports._verify_held_native_blob(self.root, data, "bad")
        git.assert_not_called()

    def test_summary_json_and_bounded_source_read(self):
        self.assertEqual(reports._verified_json(b'{"x":1}'), {"x": 1})
        for malformed in (b'{"x":1,"x":2}', b'{"x":NaN}'):
            with self.assertRaises(ValueError):
                reports._verified_json(malformed)
        path = self.root / "src/c.cpp"
        self.assertEqual(reports._verified_read(self.root, path, 7), b"unused\n")
        with self.assertRaises(ValueError):
            reports._verified_read(self.root, path, 6)

    def provider_fixture(self):
        lcov, details = self.verify()
        roster = {
            name: {**row, "native_git_blob": letter * 40}
            for (name, row), letter in zip(self.roster.items(), "abc", strict=True)
        }
        receipt = {
            "schema": reports.NATIVE_VERIFIED_SCHEMA,
            "head": "a" * 40,
            "run_id": "17",
            "run_attempt": "1",
            "native_inputs_sha256": "b" * 64,
            "native_receipt_sha256": "c" * 64,
            "summary_sha256": "d" * 64,
            "source_roster": roster,
            "src_git_tree_wire_sha256": "e" * 64,
            "src_git_blob_wire_sha256": "f" * 64,
            "tracked_src_nonline_roles": ["src/app.rc"],
            "other_native_build_input_source_files": ["tools/probe.cpp"],
            "scope": reports.NATIVE_VERIFIED_SCOPE,
            **details,
        }
        return lcov, receipt

    def test_versioned_provider_projection_exact_complete_unique_line_scope(self):
        lcov, receipt = self.provider_fixture()
        observed = reports.verify_unique_line_provider_projection(lcov, receipt)
        self.assertEqual(
            observed,
            {
                "native_unique_provider_verified": True,
                "flag": "native_cpu_unique_line_v2",
                "head": "a" * 40,
                "run_id": "17",
                "run_attempt": "1",
                "lcov_bytes": len(lcov),
                "lcov_sha256": hashlib.sha256(lcov).hexdigest(),
                "source_roster_count": 3,
                "mapped": 2,
                "unmeasured": 1,
                "lines_valid": 3,
                "lines_covered": 2,
                "branches_uploaded": False,
            },
        )

    def test_versioned_provider_projection_rejects_rehashed_malformed_line_wire(self):
        lcov, receipt = self.provider_fixture()
        cases = (
            lcov[:-1],
            lcov.replace(b"\n", b"\r\n"),
            lcov + b"\n",
            lcov + lcov,
            lcov.replace(b"SF:src/a.cpp", b"SF:src/./a.cpp"),
            lcov.replace(b"SF:src/a.cpp", b"SF:src/c.cpp"),
            lcov.replace(b"SF:src/a.cpp", b"SF:other/a.cpp"),
            lcov.replace(b"DA:2,0\n", b"DA:1,0\n"),
            lcov.replace(b"DA:1,1", b"DA:0,1"),
            lcov.replace(b"DA:1,1", b"DA:01,1"),
            lcov.replace(b"DA:2,0", b"DA:4,0"),
            lcov.replace(b"DA:2,0", b"DA:2,2"),
            lcov.replace(b"DA:2,0", b"DA:2,0,deadbeef"),
            lcov.replace(b"DA:2,0\n", b"DA:2,0\nBRDA:2,0,0,1\n"),
            lcov.replace(b"LF:2", b"LF:02"),
            lcov.replace(b"LH:1", b"LH:2"),
            lcov.replace(b"end_of_record\n", b"end_of_record\nTN:foreign\n"),
            lcov.replace(b"DA:1,1\nDA:2,0", b"DA:2,0\nDA:1,1"),
            lcov.split(b"end_of_record\n")[1]
            + b"end_of_record\n"
            + lcov.split(b"end_of_record\n")[0]
            + b"end_of_record\n",
        )
        for changed in cases:
            candidate = {**receipt, "unique_line_lcov_sha256": hashlib.sha256(changed).hexdigest()}
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                reports.verify_unique_line_provider_projection(changed, candidate)

    def test_versioned_provider_projection_rejects_roster_native_and_summary_substitution(self):
        lcov, receipt = self.provider_fixture()
        for change in (
            {"schema": "wrong"},
            {"head": "g" * 40},
            {"run_id": "01"},
            {"run_attempt": True},
            {"branch_coverage": 0},
            {"compiled_or_uncompiled": True},
            {"lines_covered": True},
            {"raw_line_records": 3},
            {"duplicate_line_records": -1},
            {"files": ["src/a.cpp"]},
            {"unmeasured_source_files": []},
            {"uncovered_lines": {}},
            {"uncovered_lines": {"src/a.cpp": [True]}},
            {"tracked_src_nonline_roles": ["src/a.cpp"]},
            {"other_native_build_input_source_files": ["src/a.cpp"]},
            {"source_roster": {name: row for name, row in receipt["source_roster"].items() if name != "src/c.cpp"}},
            {"source_roster": {**receipt["source_roster"], "src/A.cpp": receipt["source_roster"]["src/a.cpp"]}},
            {"source_roster": {**receipt["source_roster"], "src/a.cpp": {"lines": 3, "sha256": "a" * 64}}},
            {"summary_sha256": "x" * 64},
            {"unique_line_lcov_sha256": "0" * 64},
        ):
            with self.subTest(change=change), self.assertRaises(ValueError):
                reports.verify_unique_line_provider_projection(lcov, {**receipt, **change})

    def test_versioned_provider_same_run_pair_readback_and_refuse_changed_output(self):
        lcov, receipt = self.provider_fixture()
        output = self.root / "output"
        output.mkdir()
        target = output / "native-unique-lines.lcov"
        marker = output / "native-verified.json"
        raw = (json.dumps(receipt, sort_keys=True, ensure_ascii=True) + "\n").encode("ascii")
        target.write_bytes(lcov)
        marker.write_bytes(raw)
        result = reports.verify_native_provider_readback(self.root, output, lcov, receipt)
        self.assertEqual(result["verified_receipt_sha256"], hashlib.sha256(raw).hexdigest())
        target.write_bytes(lcov.replace(b"DA:1,1", b"DA:1,0"))
        with self.assertRaisesRegex(ValueError, "output pair differs"):
            reports.verify_native_provider_readback(self.root, output, lcov, receipt)
        target.write_bytes(lcov)
        marker.write_bytes(raw.replace(b'"run_id": "17"', b'"run_id": "18"'))
        with self.assertRaisesRegex(ValueError, "output pair differs"):
            reports.verify_native_provider_readback(self.root, output, lcov, receipt)

    @staticmethod
    def provider_api_fixture():
        def row(name, values):
            hits = sum(status == 0 for _, status in values)
            return {
                "name": name,
                "line_coverage": values,
                "totals": {
                    "lines": len(values),
                    "hits": hits,
                    "misses": len(values) - hits,
                    "partials": 0,
                    "branches": 0,
                },
            }

        return {
            "files": [row("src/b.hpp", [[2, 0]]), row("src/a.cpp", [[2, 1], [1, 0]])],
            "totals": {"files": 2, "lines": 3, "hits": 2, "misses": 1, "partials": 0, "branches": 0},
        }

    def test_versioned_provider_api_exact_canonical_hash_not_rounded_percentage(self):
        lcov, receipt = self.provider_fixture()
        evidence = reports.verify_unique_line_provider_projection(lcov, receipt)
        result = reports.reconcile_provider_line_report(
            self.provider_api_fixture(),
            evidence,
            queried_head=receipt["head"],
            queried_flag=reports.NATIVE_PROVIDER_FLAG,
        )
        self.assertTrue(result["provider_exact_native_unique_lines"])
        self.assertEqual((result["lcov_bytes"], result["lcov_sha256"]), (len(lcov), hashlib.sha256(lcov).hexdigest()))
        self.assertEqual((result["files"], result["lines"], result["hits"], result["misses"]), (2, 3, 2, 1))

    def test_versioned_provider_api_rejects_partial_duplicate_and_same_total_different_lines(self):
        lcov, receipt = self.provider_fixture()
        evidence = reports.verify_unique_line_provider_projection(lcov, receipt)
        cases = []
        partial = self.provider_api_fixture()
        partial["files"][1]["line_coverage"][0][1] = 2
        cases.append(partial)
        duplicate = self.provider_api_fixture()
        duplicate["files"][1]["line_coverage"][1][0] = 2
        cases.append(duplicate)
        changed = self.provider_api_fixture()
        changed["files"][1]["line_coverage"][0][0] = 3
        cases.append(changed)
        foreign = self.provider_api_fixture()
        foreign["files"][1]["name"] = "tools/foreign.cpp"
        cases.append(foreign)
        wrong_total = self.provider_api_fixture()
        wrong_total["totals"]["hits"] = 1
        cases.append(wrong_total)
        for report in cases:
            with self.subTest(report=report), self.assertRaises(ValueError):
                reports.reconcile_provider_line_report(
                    report, evidence, queried_head=receipt["head"], queried_flag=reports.NATIVE_PROVIDER_FLAG
                )
        for head, flag in (("b" * 40, reports.NATIVE_PROVIDER_FLAG), (receipt["head"], "native_cpu")):
            with self.assertRaises(ValueError):
                reports.reconcile_provider_line_report(
                    self.provider_api_fixture(), evidence, queried_head=head, queried_flag=flag
                )


if __name__ == "__main__":
    unittest.main()
