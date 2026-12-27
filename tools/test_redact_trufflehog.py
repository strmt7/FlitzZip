"""Offline regressions for the secret-report publication boundary."""

import ast
import copy
import gzip
import hashlib
import io
import json
import os
import re
import runpy
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import unittest
import warnings
import zipfile
from pathlib import Path
from unittest.mock import Mock, patch

from tools import redact_trufflehog as redactor
from tools.redact_trufflehog import (
    MAX_RECORD_BYTES,
    REVIEW_EVIDENCE_PATHS,
    PublicFixtureReview,
    read_complete_member,
    redact_finding,
    redact_stream,
    review_bytes,
    reviewed_member,
)

FIXTURE_PRIVATE = "synthetic-private-fixture-do-not-publish"


# Purpose: Locate native Bash without WSL. Inputs: Installed Git/tool paths. Outputs: Executable or explicit failure.
def native_bash() -> str:
    bash = shutil.which("bash") if os.name != "nt" else None
    if os.name == "nt" and (git := shutil.which("git")):
        binary = Path(git).resolve()
        candidates = [binary.with_name("bash.exe"), *(parent / "bin/bash.exe" for parent in binary.parents)]
        bash = next((str(path) for path in candidates if path.is_file()), None)
    if bash is None:
        raise AssertionError("Native Bash or Git for Windows Bash is required; WSL must not be used")
    return bash


# Purpose: Build a realistic finding without a live credential or personal identity.
# Inputs: None. Outputs: Fresh mutable TruffleHog Git JSON fixture.
def finding() -> dict:
    return {
        "SourceMetadata": {
            "Data": {
                "Git": {
                    "commit": "a" * 40,
                    "line": 7,
                    "file": "fixture/" + FIXTURE_PRIVATE,
                    "email": FIXTURE_PRIVATE,
                    "repository": FIXTURE_PRIVATE,
                }
            }
        },
        "DetectorType": 2,
        "DetectorName": "AWS",
        "Verified": False,
        "Raw": FIXTURE_PRIVATE,
        "RawV2": FIXTURE_PRIVATE,
        "Redacted": FIXTURE_PRIVATE,
        "VerificationError": FIXTURE_PRIVATE,
        "ExtraData": {"identity": FIXTURE_PRIVATE},
        "StructuredData": {"key": FIXTURE_PRIVATE},
        "FutureField": FIXTURE_PRIVATE,
    }


class ReportRedactionTests(unittest.TestCase):
    # Purpose: Prevent exact-source review metadata from being redirected through a real directory link.
    # Inputs: An owned Windows junction or POSIX link to an intact small review file outside the selected root.
    # Outputs: Review-byte admission refuses the link and leaves the original target untouched.
    def test_review_input_reparse_boundary(self):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            root, target = base / "root", base / "target"
            root.mkdir()
            target.mkdir()
            payload = b'{"schema":1,"reviews":[]}\n'
            source = target / "review.json"
            source.write_bytes(payload)
            link = root / "redirect"
            if os.name == "nt":
                subprocess.run(
                    ["cmd.exe", "/d", "/c", "mklink", "/J", str(link), str(target)],
                    check=True,
                    capture_output=True,
                    timeout=30,
                )
            else:
                link.symlink_to(target, target_is_directory=True)
            try:
                with self.assertRaisesRegex(ValueError, "reparse point"):
                    review_bytes(root, "redirect/review.json", MAX_RECORD_BYTES)
            finally:
                if os.name == "nt":
                    link.rmdir()
                else:
                    link.unlink()
            self.assertEqual(source.read_bytes(), payload)

    # Purpose: Refuse contradictory records before any finding or auxiliary secret data is published.
    # Inputs: Valid synthetic records with conflicting root/nested fields, nonfinite constants and exponent overflow.
    # Outputs: Every ambiguous record fails without output or review admission; the real CLI uses value-free errors.
    def test_ambiguous_records_are_not_published(self):
        raw = json.dumps(finding())
        invalid = (
            '{"Verified":true,' + raw[1:],
            raw.replace('"Git": {', '"Git": {"line": 1,', 1),
            '{"auxiliary":NaN,' + raw[1:],
            '{"auxiliary":1e999,' + raw[1:],
        )
        script = Path(__file__).with_name("redact_trufflehog.py")
        for payload in invalid:
            with self.subTest(payload_kind=payload[:25]):
                destination = io.StringIO()
                review = Mock()
                with self.assertRaises(ValueError):
                    redact_stream(io.BytesIO(payload.encode()), destination, review)
                self.assertEqual(destination.getvalue(), "")
                review.consider.assert_not_called()
                result = subprocess.run(
                    [sys.executable, str(script)], input=payload.encode(), capture_output=True, timeout=10, check=False
                )
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, b"")
                self.assertNotIn(FIXTURE_PRIVATE.encode(), result.stderr)
                self.assertNotIn(b"Traceback", result.stderr)

    # Purpose: Reject incomplete review arguments before loading a ledger or creating an output file.
    # Inputs: Each half of the CLI's scanner-identity/review-report pair, with an empty input stream.
    # Outputs: Both malformed invocations fail with no report, no findings and no private parser context.
    def test_review_cli_requires_both_arguments(self):
        script = Path(__file__).with_name("redact_trufflehog.py")
        with tempfile.TemporaryDirectory() as temporary:
            destination = Path(temporary) / "review.json"
            for arguments in (("--scanner-image", "owned-test-image"), ("--review-report", str(destination))):
                result = subprocess.run(
                    [sys.executable, str(script), *arguments], input=b"", capture_output=True, timeout=10, check=False
                )
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, b"")
                self.assertNotIn(b"Traceback", result.stderr)
                self.assertFalse(destination.exists())

    # Purpose: Verify imported CLI routing, review status codes and direct execution without exposing raw findings.
    # Inputs: One synthetic finding, incomplete and complete review states, and standard direct help.
    # Outputs: Redacted success, fixed failure diagnostics, exact review exit codes and zero-status help.
    def test_imported_cli_routes_redaction_and_review_statuses(self):
        payload = (json.dumps(finding()) + "\n").encode("utf-8")

        def invoke(arguments, data=payload, review=None):
            """Purpose: Exercise main in-process.
            Inputs: CLI args, scanner bytes, optional review. Outputs: Status/text.
            """
            stdout, stderr = io.StringIO(), io.StringIO()
            contexts = [
                patch.object(redactor.sys, "argv", ["redact_trufflehog.py", *arguments]),
                patch.object(redactor.sys, "stdin", Mock(buffer=io.BytesIO(data))),
                patch.object(redactor.sys, "stdout", stdout),
                patch.object(redactor.sys, "stderr", stderr),
            ]
            if review is not None:
                contexts.append(patch.object(redactor, "PublicFixtureReview", return_value=review))
            with contexts[0], contexts[1], contexts[2], contexts[3]:
                if review is None:
                    status = redactor.main()
                else:
                    with contexts[4]:
                        status = redactor.main()
            return status, stdout.getvalue(), stderr.getvalue()

        status, stdout, stderr = invoke([])
        self.assertEqual(status, 0)
        self.assertNotIn(FIXTURE_PRIVATE, stdout)
        self.assertIn("completed: 1 finding(s)", stderr)

        status, stdout, stderr = invoke(["--scanner-image", "owned-image"], b"")
        self.assertEqual((status, stdout), (2, ""))
        self.assertIn("details were not published", stderr)

        with tempfile.TemporaryDirectory() as temporary:
            report = Path(temporary) / "review.json"
            for reviewed, expected in ((0, 3), (1, 4)):
                review = Mock(total=1, reviewed=reviewed)
                status, stdout, stderr = invoke(
                    ["--scanner-image", "owned-image", "--review-report", str(report)], review=review
                )
                self.assertEqual(status, expected)
                self.assertNotIn(FIXTURE_PRIVATE, stdout + stderr)
                review.publish.assert_called_once_with(report)

        with (
            patch.object(sys, "argv", ["redact_trufflehog.py", "--help"]),
            patch.object(sys, "stdout", io.StringIO()),
            patch.object(sys, "path", [str(Path(redactor.__file__).resolve().parent), *sys.path]),
            self.assertRaises(SystemExit) as status,
        ):
            runpy.run_path(str(Path(redactor.__file__).resolve()), run_name="__main__")
        self.assertEqual(status.exception.code, 0)

    # Purpose: Exercise the real checkout's review references through the publication CLI before scanning.
    # Inputs: Tracked approval cohorts and their actual evidence files, with an empty scanner stream.
    # Outputs: Zero-finding success and a complete review receipt; missing relocated evidence fails the test.
    def test_checkout_review_evidence_is_available(self):
        root = Path(__file__).resolve().parents[1]
        ledger = json.loads((root / ".github/scanner-secret-reviews.json").read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory(prefix="flitzzip-review-admission-") as directory:
            report = Path(directory) / "review.json"
            result = subprocess.run(
                [
                    sys.executable,
                    "tools/redact_trufflehog.py",
                    "--scanner-image",
                    ledger["reviews"][0]["scanner_image"],
                    "--review-report",
                    str(report),
                ],
                cwd=root,
                input=b"",
                capture_output=True,
                timeout=20,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr.decode("utf-8", errors="replace"))
            self.assertEqual(result.stdout, b"")
            receipt = json.loads(report.read_text(encoding="utf-8"))
            self.assertEqual((receipt["total"], receipt["unresolved"]), (0, 0))
            self.assertEqual(len(receipt["ledger_sha256_by_path"]), 3)

    # Purpose: Prove secrets, auxiliary fields, paths, and identities cannot pass the allowlist.
    # Inputs: A realistic private-marker fixture. Outputs: Assertions on the exact public schema and location.
    def test_only_allowlisted_metadata_is_published(self):
        record = finding()
        before = copy.deepcopy(record)
        safe = redact_finding(record)
        self.assertEqual(record, before)
        self.assertNotIn(FIXTURE_PRIVATE, json.dumps(safe))
        self.assertEqual(
            safe,
            {
                "schema_version": 1,
                "detector_id": 2,
                "verified": False,
                "verification_error": True,
                "location": {
                    "commit": "a" * 40,
                    "line": 7,
                    "path_sha256": hashlib.sha256(("fixture/" + FIXTURE_PRIVATE).encode()).hexdigest(),
                },
            },
        )

    # Purpose: Preserve all valid records rather than stopping at the first finding.
    # Inputs: JSONL with varied verification states and blank lines. Outputs: Equal record count and distinct locations.
    def test_stream_preserves_each_finding(self):
        records = [finding() for _ in range(3)]
        for index, record in enumerate(records):
            record["Verified"] = bool(index % 2)
            record["SourceMetadata"]["Data"]["Git"]["line"] = index
        output = io.StringIO()
        count = redact_stream(io.BytesIO(("\n" + "\n\n".join(map(json.dumps, records))).encode()), output)
        self.assertEqual(count, 3)
        results = [json.loads(line) for line in output.getvalue().splitlines()]
        self.assertEqual([item["location"]["line"] for item in results], [0, 1, 2])
        self.assertEqual([item["verified"] for item in results], [False, True, False])

    # Purpose: Treat a successful empty scanner stream as zero findings, without fabricating records.
    # Inputs: Empty or whitespace-only streams. Outputs: Zero counts and empty artifacts.
    def test_empty_stream(self):
        for data in (b"", b"\n \r\n"):
            output = io.StringIO()
            self.assertEqual(redact_stream(io.BytesIO(data), output), 0)
            self.assertEqual(output.getvalue(), "")

    # Purpose: Reject invalid location and detector metadata without string coercion.
    # Inputs: Malformed scalar, compound, and out-of-range fixtures. Outputs: Value-free failures.
    def test_metadata_is_strict(self):
        record = finding()
        record["SourceMetadata"]["Data"]["Git"] = None
        with self.assertRaisesRegex(ValueError, "Missing Git"):
            redact_finding(record)
        for value in (None, True, -1, 1 << 63, "2", {}, []):
            for key in ("DetectorType", "line"):
                record = finding()
                container = record if key == "DetectorType" else record["SourceMetadata"]["Data"]["Git"]
                container[key] = value
                with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                    redact_finding(record)
        for value in (None, 1, "true", []):
            record = finding()
            record["Verified"] = value
            with self.assertRaises(ValueError):
                redact_finding(record)
        for key, value in (("commit", FIXTURE_PRIVATE), ("file", ""), ("file", "x" * 32768)):
            record = finding()
            record["SourceMetadata"]["Data"]["Git"][key] = value
            with self.assertRaises(ValueError):
                redact_finding(record)

    # Purpose: Enforce the per-record memory ceiling without discarding the valid boundary case.
    # Inputs: A valid record padded to the limit and oversized input. Outputs: Accepted exact limit; rejected excess.
    def test_record_limit(self):
        record = json.dumps(finding()).encode()
        padded = record + b" " * (MAX_RECORD_BYTES - len(record) - 1) + b"\n"
        self.assertEqual(redact_stream(io.BytesIO(padded), io.StringIO()), 1)
        with self.assertRaises(ValueError):
            redact_stream(io.BytesIO(b"x" * (MAX_RECORD_BYTES + 1)), io.StringIO())

    # Purpose: Verify the real CLI never prints malformed source or parser exceptions.
    # Inputs: Invalid UTF-8, JSON, nested data, and schema. Outputs: Nonzero exit and no private marker or traceback.
    def test_cli_fails_closed(self):
        script = Path(__file__).with_name("redact_trufflehog.py")
        for data in (FIXTURE_PRIVATE.encode(), b"\xff", b"null", b"{}", b"[" * 2000):
            result = subprocess.run(
                [sys.executable, str(script)], input=data, capture_output=True, timeout=10, check=False
            )
            self.assertEqual(result.returncode, 2)
            self.assertEqual(result.stdout, b"")
            self.assertNotIn(FIXTURE_PRIVATE.encode(), result.stderr)
            self.assertNotIn(b"Traceback", result.stderr)

    # Purpose: Verify the actual CLI preserves safe findings and reports a count on stderr.
    # Inputs: One valid synthetic finding. Outputs: Valid sanitized JSON and zero formatter exit.
    def test_cli_success(self):
        script = Path(__file__).with_name("redact_trufflehog.py")
        result = subprocess.run(
            [sys.executable, str(script)],
            input=json.dumps(finding()).encode(),
            capture_output=True,
            timeout=10,
            check=False,
        )
        self.assertEqual(result.returncode, 0)
        self.assertEqual(json.loads(result.stdout), redact_finding(finding()))
        self.assertNotIn(FIXTURE_PRIVATE.encode(), result.stdout + result.stderr)
        self.assertIn(b"1 finding(s)", result.stderr)

    # Purpose: Prove the actual CI pipeline reports both statuses and fails closed even with inherited errexit.
    # Inputs: Mock Docker stdout/status, real Bash and the real redactor; no network or Docker daemon is used.
    # Outputs: Preserved safe findings and diagnostics; unresolved findings or scanner errors cannot pass.
    def test_ci_pipeline_preserves_failures(self):
        bash = native_bash()
        script = Path(__file__).with_name("scan_trufflehog.sh").read_text(encoding="utf-8")
        prelude = 'docker() { printf "%s" "$SCANNER_FIXTURE"; return "$SCANNER_STATUS"; }\n'
        prelude += 'python() { "$PYTHON_FOR_TEST" "$REDACTOR_PATH" "${@:2}"; }\n'
        cases = [
            (0, "", 0, 0),
            (0, json.dumps(finding()), 3, 1),
            (183, json.dumps(finding()), 3, 1),
            (183, "", 0, 0),
            (182, "", 0, 0),
            (125, "", 0, 0),
            (0, FIXTURE_PRIVATE, 2, 0),
            (183, FIXTURE_PRIVATE, 2, 0),
        ]
        for scanner_status, fixture, redactor_status, count in cases:
            with (
                self.subTest(scanner_status=scanner_status, redactor_status=redactor_status),
                tempfile.TemporaryDirectory(prefix="flitzzip-scanner-test-") as directory,
            ):
                report = Path(directory) / "reports/secrets/trufflehog-git.jsonl"
                report.parent.mkdir(parents=True)
                ledger = Path(directory) / ".github/scanner-secret-reviews.json"
                ledger.parent.mkdir()
                ledger.write_text(json.dumps({"schema": 1, "reviews": []}), encoding="utf-8")
                environment = dict(
                    os.environ,
                    SCANNER_FIXTURE=fixture,
                    SCANNER_STATUS=str(scanner_status),
                    PYTHON_FOR_TEST=Path(sys.executable).as_posix(),
                    REDACTOR_PATH=Path(__file__).with_name("redact_trufflehog.py").resolve().as_posix(),
                )
                result = subprocess.run(
                    [bash, "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", prelude + script],
                    cwd=directory,
                    env=environment,
                    capture_output=True,
                    timeout=20,
                    check=False,
                )
                self.assertEqual(result.returncode, int(scanner_status != 0 or redactor_status != 0 or count != 0))
                self.assertIn(
                    f"TruffleHog exit code: {scanner_status}; report redaction exit code: {redactor_status}".encode(),
                    result.stdout,
                )
                self.assertNotIn(FIXTURE_PRIVATE.encode(), result.stdout + result.stderr)
                records = [json.loads(line) for line in report.read_text(encoding="utf-8").splitlines()]
                self.assertEqual(len(records), count)
                self.assertNotIn(FIXTURE_PRIVATE, json.dumps(records))
                joined = Path(directory) / "reports/secrets/trufflehog-unresolved-source.json"
                if redactor_status != 2:
                    payload = joined.read_text(encoding="utf-8")
                    self.assertNotIn(FIXTURE_PRIVATE, payload)
                    self.assertEqual(json.loads(payload)["total_unresolved"], count)


class PublicFixtureReviewTests(unittest.TestCase):
    # Purpose: Reuse an exact historical-source admission without re-reading Git while still checking current bytes.
    # Inputs: Two identical public findings followed by a changed current archive under the same review key.
    # Outputs: Both original findings are admitted, Git transport is reused and changed current bytes are refused.
    def test_review_cache_retains_current_source_check(self):
        reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
        with patch("tools.redact_trufflehog.subprocess.check_output", wraps=subprocess.check_output) as transport:
            self.assertTrue(reviewer.consider(self.record()))
            requests = transport.call_count
            self.assertGreater(requests, 0)
            self.assertTrue(reviewer.consider(self.record()))
            self.assertEqual(transport.call_count, requests)
            self.archive.write_bytes(self.archive_bytes + b"owned current-source mutation")
            self.assertFalse(reviewer.consider(self.record()))
            self.assertEqual(transport.call_count, requests)
        self.assertEqual((reviewer.total, reviewer.reviewed), (3, 2))

    # Purpose: Refuse invalid historical-object extents before reading or admitting the object.
    # Inputs: Owned current archive and bounded Git transport controls with nonnumeric/oversized or wrong-size data.
    # Outputs: Every invalid transport result refuses the finding; no object read follows invalid extent metadata.
    def test_historical_object_extent_contract(self):
        for size in (b"not-a-size", str(8 * 1024 * 1024 + 1).encode()):
            reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
            with patch("tools.redact_trufflehog.subprocess.check_output", return_value=size) as transport:
                self.assertFalse(reviewer.consider(self.record()))
                self.assertEqual(transport.call_count, 1)
        reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
        with patch(
            "tools.redact_trufflehog.subprocess.check_output",
            side_effect=[str(len(self.archive_bytes) + 1).encode(), self.archive_bytes],
        ):
            self.assertFalse(reviewer.consider(self.record()))

    # Purpose: Preserve the exact-source approval schema by refusing conflicting properties before interpretation.
    # Inputs: Original valid fixture ledger with duplicated schema or an individually reviewed identity field.
    # Outputs: Both root and nested ambiguity fail, even when the last field reproduces an otherwise valid review.
    def test_ambiguous_approval_ledgers_are_rejected(self):
        raw = json.dumps(self.ledger)
        for payload in ('{"schema":2,' + raw[1:], raw.replace('"id": ', '"id": "shadow", "id": ', 1)):
            (self.root / ".github/scanner-secret-reviews.json").write_text(payload, encoding="utf-8")
            with self.subTest(nested='"shadow"' in payload), self.assertRaisesRegex(ValueError, "duplicate fields"):
                PublicFixtureReview(self.root, self.review["scanner_image"])

    # Use the actual upstream archive and Git blobs without publishing their matched fixture.

    # Purpose: Prepare immutable Git evidence once. Inputs: Canonical review/archive. Outputs: Owned local Git fixture.
    @classmethod
    def setUpClass(cls):
        source_root = Path(__file__).resolve().parents[1]
        cls.ledger = json.loads((source_root / ".github/scanner-secret-reviews.json").read_text(encoding="utf-8"))
        cls.cohorts = {}
        for name in ("scanner-secret-reviews-crawl4ai.json", "scanner-secret-reviews-crawl4ai-tests.json"):
            cohort = json.loads((source_root / ".github" / name).read_text(encoding="utf-8"))
            cls.cohorts[name] = cohort
            cls.ledger["reviews"].extend(cohort["reviews"])
        cls.review = cls.ledger["reviews"][0]
        cls.directory = tempfile.TemporaryDirectory(prefix="flitzzip-public-fixture-")
        cls.root = Path(cls.directory.name)
        cls.archive = cls.root / cls.review["archive_path"]
        cls.archive_bytes = (source_root / cls.review["archive_path"]).read_bytes()
        for review in cls.ledger["reviews"]:
            archive_path = cls.root / review["archive_path"]
            archive_path.parent.mkdir(parents=True, exist_ok=True)
            archive_path.write_bytes((source_root / review["archive_path"]).read_bytes())
            evidence = cls.root / REVIEW_EVIDENCE_PATHS[review["evidence"]]
            evidence.parent.mkdir(parents=True, exist_ok=True)
            evidence.write_text("Isolated public fixture review evidence", encoding="utf-8")
        (cls.root / ".github").mkdir()
        with zipfile.ZipFile(cls.archive) as archive:
            line = archive.read(cls.review["member"]).decode().splitlines()[cls.review["line"] - 1]
        url, _ = ast.literal_eval(line.strip().rstrip(","))
        cls.value = url.rsplit("@", 1)[0]
        if hashlib.sha256(cls.value.encode()).hexdigest() != cls.review["raw_v2_sha256"]:
            raise AssertionError("Canonical public fixture match identity changed")
        environment = dict(
            os.environ,
            GIT_AUTHOR_NAME="Contract Fixture",
            GIT_COMMITTER_NAME="Contract Fixture",
            GIT_AUTHOR_EMAIL="fixture@example.invalid",
            GIT_COMMITTER_EMAIL="fixture@example.invalid",
        )
        for arguments in (
            ["init", "--quiet"],
            ["add", "."],
            ["-c", "commit.gpgsign=false", "commit", "--quiet", "-m", "Public fixture"],
        ):
            subprocess.run(
                ["git", *arguments], cwd=cls.root, env=environment, capture_output=True, check=True, timeout=15
            )
        cls.commit = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=cls.root, timeout=10).decode().strip()

    # Purpose: Remove only the owned temporary Git fixture. Inputs: Class-owned directory. Outputs: Closed fixture.
    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    # Purpose: Restore the exact review for independent controls. Inputs: Canonical ledger. Outputs: Clean owned
    # fixture.
    def setUp(self):
        self.archive.write_bytes(self.archive_bytes)
        self.write_ledger(self.ledger)

    # Purpose: Publish a fixture-local review. Inputs: Test ledger. Outputs: Exact JSON in the owned fixture.
    def write_ledger(self, ledger):
        (self.root / ".github/scanner-secret-reviews.json").write_text(json.dumps(ledger), encoding="utf-8")

    # Purpose: Construct the exact upstream scanner match privately. Inputs: Canonical review. Outputs: Fresh
    # scanner record.
    def record(self):
        return {
            "SourceMetadata": {
                "Data": {
                    "Git": {"commit": self.commit, "line": self.review["line"], "file": self.review["archive_path"]}
                }
            },
            "DetectorType": self.review["detector"],
            "RawV2": self.value,
            "Verified": False,
            "VerificationError": "fixture",
        }

    # Purpose: Preserve all records and separately count exact dispositions. Inputs: Reviewed plus unknown
    # finding. Outputs: Honest counts/raw report.
    def test_exact_review_and_mixed_findings(self):
        reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
        output = io.StringIO()
        records = [self.record(), finding()]
        self.assertEqual(redact_stream(io.BytesIO("\n".join(map(json.dumps, records)).encode()), output, reviewer), 2)
        self.assertEqual((reviewer.total, reviewer.reviewed), (2, 1))
        self.assertEqual(
            [json.loads(line) for line in output.getvalue().splitlines()], list(map(redact_finding, records))
        )
        reviewer.publish(self.root / "review.json")
        self.assertEqual(json.loads((self.root / "review.json").read_text())["unresolved"], 1)

    # Purpose: Reject nearby or newly verified matches. Inputs: Changed detector/location/value/status/scanner.
    # Outputs: No admission.
    def test_match_boundaries(self):
        for field, value in (
            ("DetectorType", 18),
            ("RawV2", self.value + "/changed"),
            ("Verified", True),
            ("VerificationError", ""),
        ):
            record = self.record()
            record[field] = value
            self.assertFalse(PublicFixtureReview(self.root, self.review["scanner_image"]).consider(record))
        for field, value in (("line", 301), ("file", "other/source.zip")):
            record = self.record()
            record["SourceMetadata"]["Data"]["Git"][field] = value
            self.assertFalse(PublicFixtureReview(self.root, self.review["scanner_image"]).consider(record))
        self.assertFalse(
            PublicFixtureReview(self.root, self.review["scanner_image"] + "-changed").consider(self.record())
        )

    # Purpose: Expire source changes even after an earlier match. Inputs: Altered current archive or member
    # commitment. Outputs: Rejection.
    def test_source_identity_and_cache_freshness(self):
        reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
        self.assertTrue(reviewer.consider(self.record()))
        self.archive.write_bytes(self.archive_bytes + b"changed")
        self.assertFalse(reviewer.consider(self.record()))
        self.archive.write_bytes(self.archive_bytes)
        for field in ("archive_sha256", "member_sha256"):
            ledger = copy.deepcopy(self.ledger)
            ledger["reviews"][0][field] = "0" * 64
            self.write_ledger(ledger)
            self.assertFalse(PublicFixtureReview(self.root, self.review["scanner_image"]).consider(self.record()))

    # Purpose: Require a real analyzed Git blob. Inputs: Missing immutable commit. Outputs: Explicit failure
    # rather than current-tree admission.
    def test_historical_git_blob_required(self):
        record = self.record()
        record["SourceMetadata"]["Data"]["Git"]["commit"] = "a" * 40
        with self.assertRaises(subprocess.CalledProcessError):
            PublicFixtureReview(self.root, self.review["scanner_image"]).consider(record)

    # Purpose: Reject broad or malformed reviews. Inputs: Wildcards, bad hashes, extra fields and duplicate ids.
    # Outputs: Schema failure.
    def test_ledger_rejections(self):
        for field, value in (
            ("archive_path", "third_party/**"),
            ("member", "../source"),
            ("line", True),
            ("raw_v2_sha256", "short"),
            ("evidence", "docs/missing.md"),
            ("unexpected", "extra"),
            ("id", "UPPERCASE"),
            ("scanner_image", 7),
        ):
            ledger = copy.deepcopy(self.ledger)
            ledger["reviews"][0][field] = value
            self.write_ledger(ledger)
            with self.assertRaises(ValueError):
                PublicFixtureReview(self.root, self.review["scanner_image"])
        ledger = copy.deepcopy(self.ledger)
        ledger["reviews"].append(copy.deepcopy(ledger["reviews"][0]))
        self.write_ledger(ledger)
        with self.assertRaises(ValueError):
            PublicFixtureReview(self.root, self.review["scanner_image"])
        for ledger in ([], {"schema": True, "reviews": []}, {"schema": 1, "reviews": [], "extra": 1}):
            self.write_ledger(ledger)
            with self.assertRaises(ValueError):
                PublicFixtureReview(self.root, self.review["scanner_image"])
        for format_name, source_line in (("unknown", 1), ("tar.gz", 0), ("zip", True)):
            ledger = copy.deepcopy(self.ledger)
            ledger["reviews"][0].update(archive_format=format_name, source_line=source_line)
            self.write_ledger(ledger)
            with self.assertRaisesRegex(ValueError, "format or source location"):
                PublicFixtureReview(self.root, self.review["scanner_image"])

    # Purpose: Verify review files are bounded before parsing. Inputs: Exact and excessive byte extents.
    # Outputs: Exact-limit bytes remain readable; excess bytes fail without publishing input.
    def test_review_input_byte_limit(self):
        path = self.root / "bounded-review-input"
        path.write_bytes(b"x" * 16)
        self.assertEqual(review_bytes(self.root, path.name, 16), b"x" * 16)
        with self.assertRaises(ValueError):
            review_bytes(self.root, path.name, 15)

    # Purpose: Exercise the real formatter and Bash gate together. Inputs: Private reviewed/unknown records and
    # scanner exits. Outputs: Exact admission only.
    def test_real_pipeline_review_and_error_states(self):
        script = Path(__file__).with_name("scan_trufflehog.sh").read_text(encoding="utf-8")
        prelude = 'docker() { printf "%s" "$SCANNER_FIXTURE"; return "$SCANNER_STATUS"; }\n'
        prelude += 'python() { "$PYTHON_FOR_TEST" "$REDACTOR_PATH" "${@:2}"; }\n'
        (self.root / "reports/secrets").mkdir(parents=True, exist_ok=True)
        for status, records, expected in (
            (183, [self.record()], 0),
            (0, [self.record()], 1),
            (182, [self.record()], 1),
            (183, [self.record(), finding()], 1),
        ):
            environment = dict(
                os.environ,
                SCANNER_FIXTURE="\n".join(map(json.dumps, records)),
                SCANNER_STATUS=str(status),
                PYTHON_FOR_TEST=Path(sys.executable).as_posix(),
                REDACTOR_PATH=Path(__file__).with_name("redact_trufflehog.py").resolve().as_posix(),
            )
            result = subprocess.run(
                [native_bash(), "--noprofile", "--norc", "-e", "-o", "pipefail", "-c", prelude + script],
                cwd=self.root,
                env=environment,
                capture_output=True,
                timeout=20,
                check=False,
            )
            self.assertEqual(result.returncode, expected, "Incorrect public fixture pipeline verdict")
            self.assertNotIn(self.value.encode(), result.stdout + result.stderr)
            raw = (self.root / "reports/secrets/trufflehog-git.jsonl").read_text()
            self.assertEqual(len(raw.splitlines()), len(records))
            self.assertNotIn(self.value, raw)
            # This repeated private test owns the prior exclusive diagnostic.
            joined = self.root / "reports/secrets/trufflehog-unresolved-source.json"
            self.assertTrue(joined.is_file())
            joined.unlink()

    # Purpose: Reproduce every approved public example from its original complete member, including attribution shifts.
    # Inputs: Canonical TAR archive and exact reported/source/hash commitments; no values reach test output.
    # Outputs: Only approved exact matches pass; adjacent locations, source lines and verified findings remain blocking.
    def test_public_archive_examples_and_location_boundaries(self):
        reviews = [row for row in self.ledger["reviews"] if row.get("archive_format") == "tar.gz"]
        self.assertEqual(len(reviews), 8)
        reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
        for review in reviews:
            with tarfile.open(self.root / review["archive_path"], "r:gz") as archive:
                source = archive.extractfile(review["member"]).read().decode("utf-8")
            line = source.splitlines()[review["source_line"] - 1]
            candidates = [
                line[start.start() : end]
                for start in re.finditer(r"https?://", line)
                for end in range(start.end(), len(line) + 1)
            ]
            values = [
                value for value in candidates if hashlib.sha256(value.encode()).hexdigest() == review["raw_v2_sha256"]
            ]
            self.assertEqual(len(values), 1, "Exact public example source match changed")
            record = self.record()
            record["RawV2"] = values[0]
            location = record["SourceMetadata"]["Data"]["Git"]
            location.update(file=review["archive_path"], line=review["line"])
            self.assertTrue(reviewer.consider(record), "Exact public example was not admitted")
            location["line"] += 1
            self.assertFalse(reviewer.consider(record), "Adjacent reported line was admitted")
            location["line"] = review["line"]
            record["Verified"] = True
            self.assertFalse(reviewer.consider(record), "Verified finding was admitted")
            changed = copy.deepcopy(self.ledger)
            changed["reviews"][changed["reviews"].index(review)]["source_line"] += 1
            self.write_ledger(changed)
            record["Verified"] = False
            self.assertFalse(PublicFixtureReview(self.root, self.review["scanner_image"]).consider(record))
            self.write_ledger(self.ledger)

    # Purpose: Keep independent approval cohorts and their complete hashes visible without resealing earlier data.
    # Inputs: Existing NLTK cohort and approved additional cohorts, including malformed mutations in an owned fixture.
    # Outputs: Exact cohort hashes preserve earlier bytes; malformed additional policy fails closed.
    def test_independent_review_cohort_binding(self):
        self.write_ledger({"schema": 1, "reviews": self.ledger["reviews"][:1]})
        primary = (self.root / ".github/scanner-secret-reviews.json").read_bytes()
        paths = [self.root / ".github" / name for name in self.cohorts]
        try:
            for path in paths:
                path.write_text(json.dumps(self.cohorts[path.name]), encoding="utf-8")
            reviewer = PublicFixtureReview(self.root, self.review["scanner_image"])
            self.assertEqual(len(reviewer.reviews), len(self.ledger["reviews"]))
            self.assertEqual(reviewer.ledger_sha256, hashlib.sha256(primary).hexdigest())
            reviewer.publish(self.root / "cohort-report.json")
            report = json.loads((self.root / "cohort-report.json").read_text())
            self.assertEqual(len(report["ledger_sha256_by_path"]), 3)
            self.assertEqual((self.root / ".github/scanner-secret-reviews.json").read_bytes(), primary)
            for path in paths:
                self.assertEqual(
                    report["ledger_sha256_by_path"][path.relative_to(self.root).as_posix()],
                    hashlib.sha256(path.read_bytes()).hexdigest(),
                )
                original = path.read_bytes()
                path.write_text('{"schema": true, "reviews": []}', encoding="utf-8")
                with self.assertRaises(ValueError):
                    PublicFixtureReview(self.root, self.review["scanner_image"])
                path.write_bytes(original)
        finally:
            for path in paths:
                path.unlink(missing_ok=True)


class ReviewedTarMemberTests(unittest.TestCase):
    # Purpose: Enforce cumulative TAR extents and exact decoded reads without allocating declared oversized payloads.
    # Inputs: Header-only oversized TAR metadata plus complete and short in-memory member streams.
    # Outputs: Both malformed extents fail closed while an exact stream remains byte-identical.
    def test_declared_tar_extents_and_complete_member_reads(self):
        info = tarfile.TarInfo("public.py")
        info.size = 1025
        data = gzip.compress(info.tobuf())
        review = {"archive_format": "tar.gz", "member": "public.py"}
        with (
            patch("tools.redact_trufflehog.MAX_REVIEW_EXPANDED_BYTES", 1024),
            self.assertRaisesRegex(ValueError, "expanded byte limit"),
        ):
            reviewed_member(data, review)
        self.assertEqual(read_complete_member(io.BytesIO(b"exact"), 5), b"exact")
        with self.assertRaisesRegex(ValueError, "member is incomplete"):
            read_complete_member(io.BytesIO(b"short"), 6)

    # Purpose: Require unambiguous ZIP member identity and enforce decoded member bounds without extraction.
    # Inputs: In-memory duplicate-name ZIPs and complete members at and beyond the existing one-MiB limit.
    # Outputs: Exact boundary bytes are readable; duplicates and oversized decoded members fail admission.
    def test_zip_member_identity_and_extent(self):
        buffer = io.BytesIO()
        with warnings.catch_warnings(record=True) as observed, zipfile.ZipFile(buffer, "w") as archive:
            warnings.simplefilter("always")
            archive.writestr("public.py", b"first owned fixture")
            archive.writestr("public.py", b"second owned fixture")
        self.assertEqual(len(observed), 1)
        with self.assertRaisesRegex(ValueError, "ambiguous member names"):
            reviewed_member(buffer.getvalue(), {"member": "public.py"})
        for size in (MAX_RECORD_BYTES, MAX_RECORD_BYTES + 1):
            buffer = io.BytesIO()
            with zipfile.ZipFile(buffer, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                archive.writestr("public.py", b"x" * size)
            if size == MAX_RECORD_BYTES:
                self.assertEqual(reviewed_member(buffer.getvalue(), {"member": "public.py"}), b"x" * size)
            else:
                with self.assertRaisesRegex(ValueError, "member exceeds"):
                    reviewed_member(buffer.getvalue(), {"member": "public.py"})

    # Purpose: Build owned in-memory archive controls without writing or extracting member payloads.
    # Inputs: Explicit names, types and bytes. Outputs: A complete gzip/TAR fixture.
    @staticmethod
    def archive(members):
        data = io.BytesIO()
        with tarfile.open(fileobj=data, mode="w:gz") as archive:
            for name, kind, payload in members:
                info = tarfile.TarInfo(name)
                info.type = kind
                info.size = len(payload)
                archive.addfile(info, io.BytesIO(payload))
        return data.getvalue()

    # Purpose: Bound decompression before TAR metadata parsing and reject ambiguous or redirected source members.
    # Inputs: Small regular, duplicate, linked, absent and over-limit owned archives.
    # Outputs: Exact bytes only; all malformed or excessive controls raise without extraction.
    def test_bounded_member_admission(self):
        review = {"archive_format": "tar.gz", "member": "public.py"}
        regular = [("public.py", tarfile.REGTYPE, b"owned public example")]
        data = self.archive(regular)
        self.assertEqual(reviewed_member(data, review), regular[0][2])
        for entries in (
            regular + regular,
            [("public.py", tarfile.SYMTYPE, b"")],
            [],
            [("public.py", tarfile.REGTYPE, b"x" * (MAX_RECORD_BYTES + 1))],
        ):
            with self.assertRaises(ValueError):
                reviewed_member(self.archive(entries), review)
        with patch("tools.redact_trufflehog.MAX_REVIEW_EXPANDED_BYTES", 512), self.assertRaises(ValueError):
            reviewed_member(data, review)
        with self.assertRaises(ValueError):
            reviewed_member(data, {**review, "archive_format": "unknown"})


class UnresolvedSourceReceiptTests(unittest.TestCase):
    def commit(self, root, message):
        environment = dict(
            os.environ,
            GIT_AUTHOR_NAME="Contract Fixture",
            GIT_COMMITTER_NAME="Contract Fixture",
            GIT_AUTHOR_EMAIL="fixture@example.invalid",
            GIT_COMMITTER_EMAIL="fixture@example.invalid",
        )
        for args in (["add", "-A"], ["-c", "commit.gpgsign=false", "commit", "--quiet", "-m", message]):
            subprocess.run(["git", *args], cwd=root, env=environment, capture_output=True, check=True, timeout=15)
        return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=root, timeout=10).decode().strip()

    def test_uri_literal_structure_and_path_shape(self):
        from urllib.parse import urlunsplit

        def uri(netloc, scheme="https"):
            return urlunsplit((scheme, netloc, "/synthetic", "", "")).encode()

        # Only inert authored syntax controls; no endpoint contact or credential use.
        for netloc, shape, host in (
            ("example.invalid", "HTTP_NO_USERINFO", "RESERVED_NAME"),
            ("fixture@sub.example.net", "HTTP_USER_ONLY", "RESERVED_NAME"),
            ("fixture:placeholder@127.0.0.1", "HTTP_USER_AND_PASSWORD", "LOOPBACK"),
            ("fixture:placeholder@[::1]:443", "HTTP_USER_AND_PASSWORD", "LOOPBACK"),
            ("fixture:placeholder@192.0.2.1", "HTTP_USER_AND_PASSWORD", "DOCUMENTATION_ADDRESS"),
            ("fixture:placeholder@[2001:db8::1]", "HTTP_USER_AND_PASSWORD", "DOCUMENTATION_ADDRESS"),
            ("fixture:@sub.localhost.", "HTTP_OTHER_USERINFO", "LOOPBACK"),
            ("fixture:placeholder@other-host", "HTTP_USER_AND_PASSWORD", "OTHER_HOST"),
        ):
            with self.subTest(shape=shape, host=host):
                self.assertEqual(redactor.uri_literal_structure(uri(netloc)), (shape, host))
        for value in (
            uri("example.invalid", "ftp"),
            uri("fixture@@example.invalid"),
            uri("example.invalid:0"),
            uri("example.invalid:65536"),
            uri("example.invalid:"),
            uri("example.invalid%40"),
            uri("[::1%25zone]"),
            uri("[::1]extra"),
            uri("bad_host"),
            uri("example.invalid") + b"\r",
            uri("example.invalid") + b"\\",
            uri("example.invalid") + b"%z0",
            b"\xff",
            b"",
        ):
            self.assertEqual(redactor.uri_literal_structure(value), ("MALFORMED_OR_UNSUPPORTED", "UNASSESSED"))
        for path, kind in (
            ("tests/fixture.py", "TEST_PATH_SHAPE"),
            ("tools/test_fixture.py", "TEST_PATH_SHAPE"),
            ("tools/Foo.Tests.ps1", "TEST_PATH_SHAPE"),
            ("tools/fixture.py", "TOOL_SOURCE_PATH_SHAPE"),
            ("docs/fixture.md", "OTHER_PATH_SHAPE"),
            ("../bad", "UNASSESSED"),
        ):
            self.assertEqual(redactor.uri_source_path_shape(path), kind)

    def test_exact_authored_uri_negative_control(self):
        # The selected original Semgrep test is read as inert bytes only.
        # Its synthetic URI is reconstructed privately from selected AST constants,
        # never copied as a raw literal into this test or emitted.
        path = Path(__file__).resolve().with_name(Path(redactor.URI_FIXTURE_PATH).name)
        self.assertTrue(path.resolve(strict=True) == path and not path.is_symlink())
        fd = os.open(path, os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0))

        def file_stamp(info):
            return (
                info.st_dev,
                info.st_ino,
                info.st_size,
                info.st_mode,
                info.st_nlink,
                info.st_mtime_ns,
                info.st_ctime_ns,
            )

        with os.fdopen(fd, "rb") as stream:
            before = os.fstat(stream.fileno())
            self.assertTrue(stat.S_ISREG(before.st_mode) and before.st_nlink == 1)
            body = stream.read(redactor.URI_FIXTURE_CONSTRUCTED_BODY[0] + 1)
            after = os.fstat(stream.fileno())
        self.assertTrue(file_stamp(before) == file_stamp(after) == file_stamp(path.stat()))
        self.assertTrue((len(body), hashlib.sha256(body).hexdigest()) == redactor.URI_FIXTURE_CONSTRUCTED_BODY)
        literal = redactor.constructed_fixture_literal(body)
        self.assertTrue(type(literal) is bytes and literal not in body)
        tree = ast.parse(body.decode("utf-8", "strict"))
        owner = next(
            node for node in tree.body if isinstance(node, ast.ClassDef) and node.name == "QualificationPureTests"
        )
        method = next(
            node
            for node in owner.body
            if isinstance(node, ast.FunctionDef) and node.name == "test_route_admission_without_network"
        )
        declaration = b"".join(body.splitlines(keepends=True)[method.body[2].lineno - 1 : method.body[5].end_lineno])
        import_line = b"from urllib.parse import urlunsplit\n"
        route_line = b'            {"https": credentialed_proxy},\n'
        self.assertTrue(all(body.count(part) == 1 for part in (declaration, import_line, route_line)))
        historic_route = b'            {"https": ' + json.dumps(literal.decode("ascii")).encode("ascii") + b"},\n"
        historic = body.replace(route_line, historic_route, 1).replace(declaration, b"", 1).replace(import_line, b"", 1)
        self.assertTrue((len(historic), hashlib.sha256(historic).hexdigest()) == redactor.URI_FIXTURE_BODY)
        line = next(index for index, value in enumerate(historic.splitlines(), 1) if literal in value)
        self.assertTrue(redactor.exact_fixture_literal(historic, literal, line))
        expected = redactor.URI_FIXTURE_STATE
        admit = redactor.authored_uri_fixture
        role = redactor.URI_FIXTURE_PATH
        self.assertEqual(admit(role, historic, body, literal, line), expected)
        self.assertEqual(admit(role, historic, historic, literal, line), expected)
        self.assertEqual(admit(role, b"# historical revision\n" + historic, body, literal, line + 1), expected)
        for args in (
            ("tools/test_other.py", historic, body, literal, line),
            (role, historic, body + b"\n", literal, line),
            (role, historic, body, literal[:-1], line),
            (role, historic, body, literal, line + 10),
            (role, historic + b"\n# " + literal + b"\n", body, literal, line),
            (role, historic.replace(b"validated_proxy_routes(bad)", b"other_control(bad)"), body, literal, line),
            (role, historic, body.replace(b"credentialed_proxy", b"other_control", 1), literal, line),
        ):
            self.assertEqual(admit(*args), "UNASSESSED")

    def test_exact_private_source_join(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            subprocess.run(["git", "init", "--quiet"], cwd=root, capture_output=True, check=True, timeout=15)
            docs = root / "docs"
            docs.mkdir()
            for name in ("same.txt", "changed.txt", "gone.txt"):
                (docs / name).write_text(FIXTURE_PRIVATE, encoding="utf-8")
            (docs / "encoded.txt").write_text("different encoded example", encoding="utf-8")
            historic = self.commit(root, "Original synthetic fixture")
            (docs / "changed.txt").write_text("new public example", encoding="utf-8")
            (docs / "gone.txt").unlink()
            (docs / "encoded.txt").write_text("different new example", encoding="utf-8")
            self.commit(root, "Current synthetic fixture")
            tree_oid = (
                subprocess.check_output(["git", "rev-parse", historic + "^{tree}"], cwd=root, timeout=10)
                .decode()
                .strip()
            )
            review = Mock(
                root=root,
                total=6,
                reviewed=0,
                reviews=[
                    {
                        "archive_path": "docs/same.txt",
                        "line": 7,
                        "raw_v2_sha256": hashlib.sha256(FIXTURE_PRIVATE.encode()).hexdigest(),
                        "evidence": "docs/security-nltk-ssrf-fixture-review-2026-10-05.md",
                    }
                ],
            )
            paths = ("docs/same.txt", "docs/changed.txt", "docs/gone.txt", "docs/encoded.txt", "../invalid")
            # Ambient PATH cannot select a different local command.
            with patch.dict(os.environ, {"PATH": str(root / "not-authority")}):
                joint = redactor.UnresolvedSourceReceipt(review)
                for path, revision in (*((path, historic) for path in paths), (paths[0], tree_oid)):
                    record = finding()
                    record["DetectorType"] = 17
                    record["SourceMetadata"]["Data"]["Git"].update({"commit": revision, "file": path})
                    joint.observe(record)
            report = root / "joined.json"
            joint.publish(report)
            raw = report.read_text(encoding="utf-8")
            result = json.loads(raw)
            self.assertEqual((result["total_unresolved"], result["omitted"]), (6, 0))
            expected = [
                ("SAME_BLOB", "BOTH_DIRECT"),
                ("CHANGED_BLOB", "HISTORICAL_ONLY_DIRECT"),
                ("ABSENT_PATH", "HISTORICAL_DIRECT_PATH_ABSENT"),
                ("CHANGED_BLOB", "NOT_DIRECT_IN_HISTORICAL"),
                ("UNASSESSED", "UNASSESSED"),
                ("UNASSESSED", "UNASSESSED"),
            ]
            if sys.platform == "linux":
                self.assertTrue(result["head_stable"])
            else:
                self.assertFalse(result["head_stable"])
                expected = [("UNASSESSED", "UNASSESSED")] * 6
            self.assertEqual([(row["current_state"], row["literal_state"]) for row in result["rows"]], expected)
            self.assertEqual(result["schema"], 3)
            self.assertTrue(all(row["uri_fixture_identity"] == "UNASSESSED" for row in result["rows"]))
            for i, row in enumerate(result["rows"]):
                if sys.platform == "linux" and i < 3:
                    shape, host = redactor.uri_literal_structure(FIXTURE_PRIVATE.encode())
                    self.assertEqual((row["uri_structure"], row["uri_host_class"]), (shape, host))
                    self.assertEqual(row["uri_source_path_shape"], "OTHER_PATH_SHAPE")
                else:
                    self.assertEqual(
                        (row["uri_structure"], row["uri_host_class"], row["uri_source_path_shape"]),
                        ("UNASSESSED", "UNASSESSED", "UNASSESSED"),
                    )
            first = result["rows"][0]
            self.assertEqual(first["known_review_cohort_mask"], 1)
            self.assertTrue(first["known_review_path"] and first["known_review_line"] and first["known_review_digest"])
            self.assertTrue(all(not row["reviewed"] and row["detector_id"] == 17 for row in result["rows"]))
            for value in (FIXTURE_PRIVATE, historic, tree_oid, *paths):
                self.assertNotIn(value, raw)
            with self.assertRaises(FileExistsError):
                joint.publish(report)

    def test_head_change_and_bounded_rows(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            subprocess.run(["git", "init", "--quiet"], cwd=root, capture_output=True, check=True, timeout=15)
            item = root / "fixture.txt"
            item.write_text(FIXTURE_PRIVATE, encoding="utf-8")
            historic = self.commit(root, "Original owned fixture")
            review = Mock(root=root, total=3, reviewed=0, reviews=[])
            joint = redactor.UnresolvedSourceReceipt(review)
            record = finding()
            record["SourceMetadata"]["Data"]["Git"].update({"commit": historic, "file": "fixture.txt"})
            with patch.object(redactor, "MAX_UNRESOLVED_SOURCE_ROWS", 2):
                for _ in range(3):
                    joint.observe(record)
            item.write_text("changed owned fixture", encoding="utf-8")
            self.commit(root, "Changed owned fixture")
            report = root / "joined.json"
            joint.publish(report)
            result = json.loads(report.read_text(encoding="utf-8"))
            self.assertFalse(result["head_stable"])
            self.assertEqual((result["total_unresolved"], result["omitted"], len(result["rows"])), (3, 1, 2))
            self.assertTrue(all(row["current_state"] == row["literal_state"] == "UNASSESSED" for row in result["rows"]))
            self.assertTrue(
                all(
                    row["uri_structure"] == row["uri_host_class"] == row["uri_source_path_shape"] == "UNASSESSED"
                    and row["uri_fixture_identity"] == "UNASSESSED"
                    for row in result["rows"]
                )
            )

    def test_only_unresolved_review_record_enters_join(self):
        records = [finding(), finding()]
        records[1]["DetectorType"] = 17
        review = Mock()
        review.consider.side_effect = [True, False]
        joint = Mock()
        destination = io.StringIO()
        source = io.BytesIO("\n".join(map(json.dumps, records)).encode())
        self.assertEqual(redact_stream(source, destination, review, joint), 2)
        joint.observe.assert_called_once_with(records[1])
        self.assertEqual(
            [json.loads(line) for line in destination.getvalue().splitlines()], list(map(redact_finding, records))
        )


if __name__ == "__main__":
    unittest.main()
