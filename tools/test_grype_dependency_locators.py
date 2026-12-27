"""Only authored synthetic Grype JSON and local private file controls."""

import contextlib
import hashlib
import io
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from tools import grype_dependency_locators as observer

RULE = "CVE-1999-9999-synthetic-package"
OTHER_RULE = "GHSA-2345-6789-cfgh-other-package"
PATH = ".github/requirements/requirements-semgrep-linux.txt"
OTHER_PATH = "third_party/lhasa"
PRIVATE = "PRIVATE synthetic metadata not for projection"


def rule(rule_id=RULE):
    return {
        "id": rule_id,
        "name": PRIVATE,
        "shortDescription": {"text": PRIVATE},
        "fullDescription": {"text": PRIVATE},
        "helpUri": PRIVATE,
        "help": {"text": PRIVATE, "markdown": PRIVATE},
        "properties": {"security-severity": "5.9", "purls": [PRIVATE]},
    }


def result(rule_id=RULE, path=PATH):
    return {
        "ruleId": rule_id,
        "level": "warning",
        "message": {"text": PRIVATE},
        "locations": [
            {
                "physicalLocation": {
                    "artifactLocation": {"uri": path},
                    "region": {"startLine": 1, "startColumn": 1, "endLine": 1, "endColumn": 1},
                }
            }
        ],
        "partialFingerprints": {"primaryLocationLineHash": "a" * 64 + ":1"},
    }


def document(rules=None, results=None):
    if rules is None:
        rules = [rule()]
    if results is None:
        results = [result()]
    return {
        "version": "2.1.0",
        "$schema": observer.SCHEMA,
        "runs": [
            {
                "tool": {
                    "driver": {
                        "name": "grype",
                        "version": observer.VERSION,
                        "informationUri": "https://github.com/anchore/grype",
                        "rules": rules,
                    }
                },
                "results": results,
            }
        ],
    }


def encoded(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii")


class GrypeDependencyLocatorTests(unittest.TestCase):
    ROOT = Path("/private-synthetic-checkout")

    def parse(self, value):
        rules, results = observer.report_body(encoded(value))
        return observer.project_rows(rules, results, self.ROOT)

    def test_exact_two_rows_no_private_fields(self):
        rows = self.parse(
            document(
                [rule(), rule(OTHER_RULE)],
                [result(), result(OTHER_RULE, OTHER_PATH)],
            )
        )
        self.assertEqual(
            rows,
            [
                {"advisory": "CVE-1999-9999", "path": PATH, "line": 1},
                {"advisory": "GHSA-2345-6789-cfgh", "path": OTHER_PATH, "line": 1},
            ],
        )
        projected = json.dumps(rows)
        for secret in (PRIVATE, "synthetic-package", "other-package", "a" * 64, "message", "purls"):
            self.assertNotIn(secret, projected)

    def test_empty_and_repeated_result_rows(self):
        self.assertEqual(self.parse(document([], [])), [])
        value = document([], [])
        del value["runs"][0]["tool"]["driver"]["rules"]
        self.assertEqual(self.parse(value), [])
        rows = self.parse(document([rule()], [result(), result()]))
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0], rows[1])

    def test_closed_report_shape_and_bounds(self):
        for raw in (
            b"",
            b"[",
            b'{"a":1,"a":2}',
            b"[" * 13 + b"]" * 13,
            b'{"x":NaN}',
            b"false",
            b"x" * (observer.MAX_REPORT + 1),
        ):
            with self.subTest(extent=len(raw)), self.assertRaises(observer.Refusal):
                observer.report_body(raw)
        value = document()
        value["version"] = "2.0"
        with self.assertRaises(observer.Refusal):
            self.parse(value)
        value = document()
        value["runs"].append(value["runs"][0])
        with self.assertRaises(observer.Refusal):
            self.parse(value)
        value = document()
        value["runs"][0]["tool"]["driver"]["version"] = "9.0.0"
        with self.assertRaises(observer.Refusal):
            self.parse(value)
        value = document()
        value["unexpected"] = PRIVATE
        with self.assertRaises(observer.Refusal):
            self.parse(value)

    def test_exact_rule_result_join_and_locator_cap(self):
        for value in (
            document([rule(), rule()], [result(), result()]),
            document([rule()], [result(OTHER_RULE)]),
            document([rule(), rule(OTHER_RULE)], [result(), result()]),
            document([rule("unknown-private-package")], [result("unknown-private-package")]),
            document([rule()], [result()] * (observer.MAX_LOCATORS + 1)),
        ):
            with self.subTest(count=len(value["runs"][0]["results"])), self.assertRaises(observer.Refusal):
                self.parse(value)

    def test_unknown_path_finite_shapes_and_archive_roles(self):
        for ordinal, path in enumerate(observer.ARCHIVE_ROLE_PATHS):
            for value, prefix, kind in (
                (path, "RELATIVE", "DIRECT"),
                ("./" + path, "RELATIVE", "DIRECT"),
                (str(self.ROOT / path), "RELATIVE", "DIRECT"),
                ("/" + path, "LEADING_SLASH", "DIRECT"),
                (path + "!/fixture/member.txt", "RELATIVE", "MEMBER"),
                ("/" + path + "!/fixture/member.txt", "LEADING_SLASH", "MEMBER"),
            ):
                reason = f"ROLE_PATH_ARCHIVE_{prefix}_{kind}_{ordinal}"
                with self.subTest(reason=reason), self.assertRaisesRegex(observer.Refusal, "^" + reason + "$"):
                    observer.role_path(value, self.ROOT)
        for ordinal, path in enumerate(observer.DIRECT_ROLE_PATHS):
            self.assertEqual(observer.role_path(path, self.ROOT), path)
            reason = f"ROLE_PATH_LEADING_SLASH_DIRECT_{ordinal}"
            with self.subTest(reason=reason), self.assertRaisesRegex(observer.Refusal, "^" + reason + "$"):
                observer.role_path("/" + path, self.ROOT)
        for value, reason in (
            ("other.zip!/fixture.txt", "ROLE_PATH_ARCHIVE_OTHER"),
            (observer.ARCHIVE_ROLE_PATHS[0] + "!/../bad", "ROLE_PATH_ARCHIVE_MALFORMED"),
            ("/unknown/fixture.txt", "ROLE_PATH_ABSOLUTE_OTHER"),
            ("tools/requirements/unknown.txt", "ROLE_PATH_REQUIREMENTS_OTHER"),
            ("third_party/unknown.txt", "ROLE_PATH_VENDOR_OTHER"),
            ("unknown/fixture.txt", "ROLE_PATH_OTHER"),
            ("../fixture.txt", "ROLE_PATH_MALFORMED"),
            ("unknown\\fixture.txt", "ROLE_PATH_MALFORMED"),
        ):
            with self.subTest(reason=reason), self.assertRaisesRegex(observer.Refusal, "^" + reason + "$"):
                observer.role_path(value, self.ROOT)

    def test_measured_chroot_alias_requires_exact_held_body_and_retirement(self):
        alias = "/" + PATH
        self.assertEqual(observer.role_path(alias, self.ROOT, observed_alias=True), PATH)
        for path in observer.DIRECT_ROLE_PATHS:
            if path != PATH:
                with self.assertRaises(observer.Refusal):
                    observer.role_path("/" + path, self.ROOT, observed_alias=True)
        for wrong in ("//" + PATH, ".//" + PATH, alias + "!/x", alias + "/", alias + "?x"):
            with self.assertRaises(observer.Refusal):
                observer.role_path(wrong, self.ROOT, observed_alias=True)
        data = b"synthetic fixture only\n"
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            manifest = root / PATH
            manifest.parent.mkdir(parents=True)
            report = root / observer.REPORT
            report.write_bytes(encoded(document([rule()], [result(path=alias)])))
            report.chmod(0o600)
            manifest.write_bytes(data)
            held = observer.observe(root, "failure")
            self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "ROLE_BODY", []))
            self.assertTrue(held["knownLocalClose"])
            exact = {
                len(data): hashlib.sha256(data).hexdigest(),
                len(data) + 1: hashlib.sha256(data.replace(b"\n", b"\r\n")).hexdigest(),
            }
            with mock.patch.object(observer, "OBSERVED_ALIAS_BODIES", exact):
                for selected in (data, data.replace(b"\n", b"\r\n")):
                    manifest.write_bytes(selected)
                    observed = observer.observe(root, "failure")
                    self.assertEqual(
                        (observed["state"], observed["rows"], observed["knownLocalClose"]),
                        ("LOCATORS_OBSERVED", [{"advisory": "CVE-1999-9999", "path": PATH, "line": 1}], True),
                    )
                manifest.write_bytes(b"X" + data[1:])
                held = observer.observe(root, "failure")
                self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "ROLE_BODY", []))
                manifest.write_bytes(data)
                actual_body = observer.observed_alias_body
                calls = []

                def changed_repeat(fd, stamp):
                    raw = actual_body(fd, stamp)
                    calls.append(fd)
                    return raw if len(calls) == 1 else b"different"

                with mock.patch.object(observer, "observed_alias_body", side_effect=changed_repeat):
                    held = observer.observe(root, "failure")
                self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "ROLE_BODY", []))
                self.assertEqual(len(calls), 2)
                self.assertEqual(calls[0], calls[1])
                actual_close = observer.close_known
                closed = []

                def close_and_refuse(fd):
                    closed.append(fd)
                    actual_close(fd)
                    return len(closed) != 1

                with mock.patch.object(observer, "close_known", side_effect=close_and_refuse):
                    held = observer.observe(root, "failure")
                self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "CLOSE", []))
                self.assertFalse(held["knownLocalClose"])
                self.assertEqual(len(set(closed)), 3)

    def test_closed_role_path_and_placeholder(self):
        self.assertEqual(observer.role_path("./" + PATH, self.ROOT), PATH)
        self.assertEqual(observer.role_path(str(self.ROOT / PATH), self.ROOT), PATH)
        for path in (
            "../" + PATH,
            "/private/outside/" + PATH,
            "file://" + PATH,
            ".github/requirements/../requirements/requirements-semgrep-linux.txt",
            "deep/" + PRIVATE,
            "tools/requirements/private.txt",
            "a\x00b",
        ):
            with self.subTest(extent=len(path)), self.assertRaises(observer.Refusal):
                self.parse(document([rule()], [result(path=path)]))
        for bad in (0, 2, True, "1"):
            value = document()
            physical = value["runs"][0]["results"][0]["locations"][0]["physicalLocation"]
            physical["region"]["startLine"] = bad
            with self.assertRaises(observer.Refusal):
                self.parse(value)
        value = document()
        value["runs"][0]["results"][0]["locations"].append(value["runs"][0]["results"][0]["locations"][0])
        with self.assertRaises(observer.Refusal):
            self.parse(value)

    def test_private_held_file_and_metadata(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            manifest = root / PATH
            manifest.parent.mkdir(parents=True)
            manifest.write_bytes(b"synthetic fixture only\n")
            report = root / observer.REPORT
            report.write_bytes(encoded(document()))
            report.chmod(0o600)
            observed = observer.observe(root, "failure")
            self.assertEqual(observed["state"], "LOCATORS_OBSERVED")
            self.assertEqual(observed["reportedCount"], 1)
            self.assertEqual(observed["scannerOutcome"], "failure")
            self.assertTrue(observed["scannerOutcomePreserved"])
            self.assertTrue(observed["knownLocalClose"])
            self.assertEqual(observed["regionScope"], "GRYPE_PRESENTER_LINE_PLACEHOLDER_ONLY")
            self.assertEqual(observed["coverage"], "UNASSESSED")
            self.assertNotIn(PRIVATE, json.dumps(observed))
            self.assertEqual(report.read_bytes(), encoded(document()))
            report.write_bytes(encoded(document([rule()], [result(path="unknown/private.txt")])))
            held = observer.observe(root, "failure")
            self.assertEqual(
                (held["state"], held["reason"], held["reportedCount"], held["rows"]), ("HOLD", "ROLE_PATH_OTHER", 1, [])
            )
            self.assertTrue(held["knownLocalClose"])
            report.write_bytes(encoded(document()))
            manifest.unlink()
            manifest.symlink_to(report)
            held = observer.observe(root, "failure")
            self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "ROLE_METADATA", []))

    def test_absence_symlink_mode_and_close(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            report = root / observer.REPORT
            absent = observer.observe(root, "failure")
            self.assertEqual((absent["state"], absent["reason"]), ("HOLD", "REPORT_ABSENT"))
            self.assertTrue(absent["knownLocalClose"])
            target = root / "synthetic-private-target"
            target.write_bytes(encoded(document()))
            report.symlink_to(target)
            self.assertEqual(observer.observe(root, "failure")["reason"], "REPORT_FILE")
            report.unlink()
            report.write_bytes(encoded(document()))
            report.chmod(0o622)
            self.assertEqual(observer.observe(root, "failure")["reason"], "REPORT_FILE")
            report.chmod(0o600)
            actual_close = observer.close_known

            def close_and_refuse(fd):
                actual_close(fd)
                return False

            with mock.patch.object(observer, "close_known", side_effect=close_and_refuse):
                held = observer.observe(root, "failure")
            self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "CLOSE", []))
            self.assertFalse(held["knownLocalClose"])

            closed = []

            def close_and_raise(fd):
                actual_close(fd)
                closed.append(fd)
                if len(closed) == 1:
                    raise RuntimeError(PRIVATE)
                return True

            with mock.patch.object(observer, "close_known", side_effect=close_and_raise):
                held = observer.observe(root, "failure")
            self.assertEqual(len(closed), 2)
            self.assertEqual(len(set(closed)), 2)
            self.assertEqual((held["state"], held["reason"], held["rows"]), ("HOLD", "CLOSE", []))
            self.assertFalse(held["knownLocalClose"])

    def test_main_finite_event_receipt(self):
        output = io.StringIO()
        with (
            mock.patch.dict(os.environ, {"GRYPE_SCAN_OUTCOME": "failure"}, clear=True),
            contextlib.redirect_stdout(output),
        ):
            self.assertEqual(observer.main(), 0)
        lines = output.getvalue().splitlines()
        self.assertEqual(len(lines), 1)
        result_value = json.loads(lines[0].removeprefix("GRYPE_DEPENDENCY_LOCATOR_OBSERVATION "))
        self.assertEqual((result_value["state"], result_value["reason"], result_value["rows"]), ("HOLD", "EVENT", []))
        self.assertTrue(result_value["scannerOutcomePreserved"])

    def test_main_unknown_observer_retirement(self):
        env = {
            "GRYPE_SCAN_OUTCOME": "failure",
            "GITHUB_REPOSITORY": observer.REPOSITORY,
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_SHA": "a" * 40,
            "GITHUB_WORKSPACE": "/synthetic-checkout",
        }
        for exc in (RuntimeError(PRIVATE), observer.Refusal("REPORT_REPEAT")):
            output = io.StringIO()
            with (
                mock.patch.dict(os.environ, env, clear=True),
                mock.patch.object(observer, "observe", side_effect=exc),
                contextlib.redirect_stdout(output),
            ):
                self.assertEqual(observer.main(), 0)
            result_value = json.loads(output.getvalue().removeprefix("GRYPE_DEPENDENCY_LOCATOR_OBSERVATION "))
            self.assertEqual(
                (result_value["state"], result_value["reason"], result_value["rows"]), ("HOLD", "UNCLASSIFIED", [])
            )
            self.assertFalse(result_value["knownLocalClose"])
            self.assertNotIn(PRIVATE, output.getvalue())


if __name__ == "__main__":
    unittest.main()
