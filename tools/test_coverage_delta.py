"""Public coverage comparison over a Git range, independent artifact bytes and retained GitHub metadata."""

import hashlib
import json
import subprocess
import tempfile
import unittest
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

from tools.coverage_delta import compare


class CoverageDeltaTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.src = self.root / "src"
        self.src.mkdir()
        (self.root / ".gitattributes").write_bytes(b"* text eol=lf\n*.ps1 text eol=crlf\n")
        script = self.root / "tools" / "build.ps1"
        script.parent.mkdir()
        script.write_bytes(b"Write-Output fixture\r\n")
        self.file = self.src / "value [2] ü.cpp"
        self.header = self.src / "added.hpp"
        comment = self.src / "comment.cpp"
        cleanup = self.src / "cleanup.cpp"
        cleanup.write_bytes(b"int kept;\nint obsolete;\n")
        removed = self.src / "removed.cpp"
        self.file.write_text(
            "int keep;\nint old;\n// retained\nint drop;\nint final;\n", encoding="utf-8", newline="\n"
        )
        comment.write_text("int other;\n// old\n", encoding="utf-8", newline="\n")
        removed.write_text("int removed;\n", encoding="utf-8", newline="\n")
        self.git("init", "--quiet")
        self.base = self.commit("baseline")
        self.file.write_text(
            "int keep;\nint changed;\nint unseen;\n// retained\nint final;\n", encoding="utf-8", newline="\n"
        )
        comment.write_text("int other;\n// new\n", encoding="utf-8", newline="\n")
        self.header.write_text("#pragma once\n", encoding="utf-8", newline="\n")
        cleanup.write_bytes(b"int kept;\n")
        removed.unlink()
        self.head = self.commit("candidate")
        expected = {
            p.relative_to(self.root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in [*self.src.iterdir(), script, self.root / ".gitattributes"]
        }
        without_checkout_policy = {path: digest for path, digest in expected.items() if path != ".gitattributes"}
        self.digest_without_checkout_policy = hashlib.sha256(
            json.dumps(without_checkout_policy, sort_keys=True, separators=(",", ":")).encode("ascii")
        ).hexdigest()
        manifest = json.dumps(expected, sort_keys=True, separators=(",", ":")).encode("ascii")
        self.file.write_text("int unrelated_working_copy;\n", encoding="utf-8", newline="\n")
        self.name = self.file.relative_to(self.root).as_posix()
        report = ET.Element("coverage")
        classes = ET.SubElement(ET.SubElement(ET.SubElement(report, "packages"), "package"), "classes")
        for path, observations in (
            (self.name, [(1, 1), (2, 0), (3, 0)]),
            (self.name, [(2, 1)]),
            ("src/comment.cpp", [(1, 1)]),
            ("src/cleanup.cpp", [(1, 1)]),
        ):
            lines = ET.SubElement(ET.SubElement(classes, "class", filename=path), "lines")
            for number, hits in observations:
                ET.SubElement(lines, "line", number=str(number), hits=str(hits))
        self.xml = ET.tostring(report, encoding="utf-8")
        self.summary = {
            "native_inputs_sha256": hashlib.sha256(manifest).hexdigest(),
            "report_sha256": hashlib.sha256(self.xml).hexdigest(),
            "files": sorted([self.name, "src/cleanup.cpp", "src/comment.cpp"]),
            "lines_covered": 4,
            "lines_valid": 5,
        }
        self.artifact = self.root / "coverage.zip"

    def git(self, *args):
        return subprocess.check_output(["git", "-C", str(self.root), *args], text=True).strip()

    def commit(self, message):
        self.git("add", "--all")
        self.git(
            "-c",
            "user.name=Coverage Fixture",
            "-c",
            "user.email=fixture@example.invalid",
            "-c",
            "commit.gpgsign=false",
            "commit",
            "--quiet",
            "-m",
            message,
        )
        return self.git("rev-parse", "HEAD")

    def pack(self):
        with ZipFile(self.artifact, "w") as archive:
            archive.writestr("native.xml", self.xml)
            archive.writestr("summary.json", json.dumps(self.summary))
        return {
            "name": "native-cpu-coverage",
            "id": 29,
            "workflow_run": {"head_sha": self.head},
            "digest": "sha256:" + hashlib.sha256(self.artifact.read_bytes()).hexdigest(),
        }

    def test_exact_source_and_sparse_lines_across_classes(self):
        metadata = self.pack()
        result = compare(self.src, self.base, self.artifact, metadata, details=True)
        self.assertEqual((result["source"], result["changedCovered"], result["changedMeasured"]), (self.head, 1, 2))
        self.assertEqual(
            result["files"][self.name], {"status": "M", "added": 2, "reported": True, "measured": 2, "uncovered": [3]}
        )
        self.assertEqual(result["withoutMeasuredChange"], ["src/cleanup.cpp", "src/comment.cpp"])
        self.assertEqual(result["unreportedChangedFiles"], ["src/added.hpp"])
        self.assertEqual(result["files"]["src/cleanup.cpp"]["added"], 0)
        self.assertEqual(result["deletedFiles"], ["src/removed.cpp"])
        same = compare(self.root, self.head, self.artifact, metadata, details=False)
        self.assertEqual((same["changedCovered"], same["changedMeasured"]), (0, 0))
        self.assertNotIn("files", same)

    def test_merge_checkout_overrides_a_different_workflow_head_only_when_inputs_match(self):
        metadata = self.pack()
        metadata["workflow_run"]["head_sha"] = self.base
        with self.assertRaisesRegex(ValueError, "measured native inputs"):
            compare(self.root, self.base, self.artifact, metadata, details=False)
        result = compare(self.root, self.base, self.artifact, metadata, source=self.head, details=False)
        self.assertEqual(
            (result["workflowHead"], result["source"], result["changedCovered"]), (self.base, self.head, 1)
        )

    def test_checkout_attributes_must_be_in_measured_native_inputs(self):
        self.summary["native_inputs_sha256"] = self.digest_without_checkout_policy
        with self.assertRaisesRegex(ValueError, "measured native inputs"):
            compare(self.root, self.base, self.artifact, self.pack(), details=False)

    def test_mismatched_download_xml_and_counts_are_reported(self):
        metadata = self.pack()
        metadata["digest"] = "sha256:" + "0" * 64
        with self.assertRaisesRegex(ValueError, "ZIP digest"):
            compare(self.root, self.base, self.artifact, metadata, details=False)
        self.xml += b"\n"
        with self.assertRaisesRegex(ValueError, "Coverage XML differs"):
            compare(self.root, self.base, self.artifact, self.pack(), details=False)
        self.summary["report_sha256"] = hashlib.sha256(self.xml).hexdigest()
        self.summary["lines_covered"] = 5
        with self.assertRaisesRegex(ValueError, "collector totals"):
            compare(self.root, self.base, self.artifact, self.pack(), details=False)
