"""Synthetic private Gitleaks receipt fixtures only; no scanner or credentials."""

import contextlib
import io
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from tools import gitleaks_report_observation as observer


def finding(lane: str) -> dict:
    return {
        "RuleID": "fixture",
        "Description": "synthetic",
        "StartLine": 1,
        "EndLine": 1,
        "StartColumn": 1,
        "EndColumn": 8,
        "Match": "fixture REDACTED",
        "Secret": "REDACTED",
        "File": "fixture.txt",
        "SymlinkFile": "",
        "Commit": "a" * 40 if lane == "git" else "",
        "Entropy": 1.5,
        "Author": "",
        "Email": "",
        "Date": "",
        "Message": "",
        "Tags": ["synthetic"],
        "Fingerprint": "not-a-real-fingerprint",
    }


def raw(lane: str, count: int) -> bytes:
    return json.dumps([finding(lane) for _ in range(count)]).encode("utf-8")


class GitleaksReportObservationTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve(strict=True)
        self.secrets = self.root / "reports" / "secrets"
        self.secrets.mkdir(parents=True, mode=0o700)

    def report(self, lane: str, body: bytes) -> Path:
        path = self.secrets / observer.REPORTS[lane]
        path.write_bytes(body)
        path.chmod(0o600)
        return path

    def test_exact_publisher_counts(self) -> None:
        for lane in observer.REPORTS:
            for body, count in ((b"null\n", 0), (b"[]\n", 0), (raw(lane, 1), 1), (raw(lane, 2), 2)):
                with self.subTest(lane=lane, count=count):
                    self.assertEqual(observer.report_count(lane, body), count)

    def test_report_shape_redaction_and_native_width_refused(self) -> None:
        base = finding("git")
        mutants = []
        for field, value in (
            ("Secret", "unredacted-fixture"),
            ("Commit", "a" * 64),
            ("Commit", ""),
            ("StartLine", True),
            ("EndLine", -1),
            ("StartColumn", 2**31),
            ("Entropy", "bad"),
            ("Entropy", 101),
            ("Tags", [1]),
            ("Fragment", []),
            ("Unexpected", "fixture"),
            ("Author", None),
        ):
            row = dict(base)
            row[field] = value
            mutants.append(json.dumps([row]).encode())
        missing = dict(base)
        del missing["RuleID"]
        mutants.append(json.dumps([missing]).encode())
        mutants.extend((b"{}", b"[1]", b"NaN", b"[]" + b"[" * 13 + b"]" * 13, b"\xff", b""))
        duplicate = raw("git", 1).replace(b'"RuleID": "fixture"', b'"RuleID": "fixture", "RuleID": "fixture"')
        mutants.append(duplicate)
        for body in mutants:
            with self.assertRaises(observer.Refusal):
                observer.report_count("git", body)
        with self.assertRaises(observer.Refusal):
            observer.report_count("dir", raw("git", 1))

    def test_exit_relations_preserve_scanner_state(self) -> None:
        for lane in observer.REPORTS:
            for scanner_rc, count, reason in (
                (0, 0, "RC0_COUNT0"),
                (0, 1, "RC0_POSITIVE_UNEXPECTED"),
                (1, 0, "RC1_NO_REPORTED_MATCHES"),
                (1, 2, "RC1_REPORTED_MATCHES"),
                (125, 1, "OTHER_EXIT"),
            ):
                token = observer.before(self.root, lane)
                path = self.report(lane, raw(lane, count))
                result = observer.observe(self.root, lane, scanner_rc, token)
                self.assertEqual(result, observer.receipt(lane, scanner_rc, "REPORT_OBSERVED", count, reason))
                self.assertEqual(result["coverage"], "UNASSESSED")
                self.assertEqual(result["reportPresence"], "PRESENT")
                self.assertTrue(result["scannerExitPreserved"])
                path.unlink()

    def test_absence_and_preexisting_report_never_counted(self) -> None:
        token = observer.before(self.root, "git")
        absent = observer.observe(self.root, "git", 1, token)
        self.assertEqual((absent["reason"], absent["reportPresence"]), ("REPORT_ABSENT", "ABSENT"))
        path = self.report("git", raw("git", 1))
        with self.assertRaises(observer.Refusal) as exc:
            observer.before(self.root, "git")
        self.assertEqual(exc.exception.code, "PREEXISTING_REPORT")
        result = observer.observe(self.root, "git", 1, "HOLD")
        self.assertEqual((result["state"], result["reportedCount"], result["reason"]), ("HOLD", None, "PRECHECK"))
        self.assertEqual(result["reportPresence"], "UNASSESSED")
        self.assertTrue(path.exists())

    def test_token_role_and_directory_replacement_refused(self) -> None:
        token = observer.before(self.root, "git")
        self.assertEqual(observer.observe(self.root, "dir", 1, token)["reason"], "PRECHECK")
        self.secrets.rename(self.secrets.with_name("old"))
        self.secrets.mkdir(mode=0o700)
        self.report("git", raw("git", 1))
        result = observer.observe(self.root, "git", 1, token)
        self.assertEqual((result["state"], result["reason"], result["reportedCount"]), ("HOLD", "PRECHECK", None))

    def test_report_symlink_hardlink_and_mode_refused(self) -> None:
        lane = "git"
        token = observer.before(self.root, lane)
        other = self.root / "fixture.json"
        other.write_bytes(raw(lane, 1))
        target = self.secrets / observer.REPORTS[lane]
        target.symlink_to(other)
        self.assertEqual(observer.observe(self.root, lane, 1, token)["reason"], "REPORT_FILE")
        target.unlink()
        os.link(other, target)
        self.assertEqual(observer.observe(self.root, lane, 1, token)["reason"], "REPORT_FILE")
        target.unlink()
        path = self.report(lane, raw(lane, 1))
        path.chmod(0o666)
        self.assertEqual(observer.observe(self.root, lane, 1, token)["reason"], "REPORT_FILE")

    def test_directory_symlink_and_non_private_mode_refused(self) -> None:
        self.secrets.chmod(0o777)
        with self.assertRaises(observer.Refusal):
            observer.before(self.root, "git")
        self.secrets.chmod(0o700)
        self.secrets.rename(self.secrets.with_name("old"))
        self.secrets.symlink_to(self.secrets.with_name("old"), target_is_directory=True)
        with self.assertRaises(observer.Refusal):
            observer.before(self.root, "git")

    def test_cli_emits_only_receipt_without_report_fields(self) -> None:
        with mock.patch.object(observer.Path, "cwd", return_value=self.root):
            pre = io.StringIO()
            with contextlib.redirect_stdout(pre):
                self.assertEqual(observer.main(["before", "git"]), 0)
            token = pre.getvalue().strip()
            self.report("git", raw("git", 1))
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                self.assertEqual(observer.main(["after", "git", "1", token]), 0)
        prefix = "GITLEAKS_REPORT_OBSERVATION "
        line = output.getvalue().strip()
        self.assertTrue(line.startswith(prefix))
        self.assertEqual(
            json.loads(line[len(prefix) :]), observer.receipt("git", 1, "REPORT_OBSERVED", 1, "RC1_REPORTED_MATCHES")
        )
        for value in ("fixture.txt", "REDACTED", "not-a-real-fingerprint", token, "a" * 40):
            self.assertNotIn(value, line)


if __name__ == "__main__":
    unittest.main()
