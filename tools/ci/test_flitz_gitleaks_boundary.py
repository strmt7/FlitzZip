"""Synthetic count-only shared Gitleaks policy; no report files, Docker or network."""

import json
import unittest
from dataclasses import replace
from unittest.mock import patch

from tools.ci import flitz_gitleaks_boundary as policy

FIXTURE = "SYNTHETIC_PRIVATE_NEVER_EXPORT"
PROOF_FIELDS = (
    "natural_client_exit",
    "direct_close_known",
    "container_spec_join",
    "container_id_join",
    "container_exit_join",
    "container_removed",
    "stock_repeat",
    "image_repeat",
    "source_repeat",
    "refs_repeat",
    "git_object_closure",
    "git_config_closed",
    "attribute_filters_closed",
    "source_roster_repeat",
    "supplier_lane_coverage",
    "supplier_consumer_retired",
    "config_repeat",
    "ignore_absent_repeat",
    "report_pre_absent",
    "report_roster_repeat",
    "stage_custody",
    "mount_recursive_readonly",
    "report_repeat",
    "report_close_known",
    "bounded_watchdog_retired",
    "nonroot_owner",
    "network_none",
    "no_pull",
    "no_attach_or_log",
)


def scope(repository="strmt7/FlitzFS", lane="git", native=None):
    if native is None:
        native = policy.REPO_NATIVE_FORMAT[repository]
    width = policy.NATIVE_WIDTH[native]
    return policy.Scope(repository, lane, native, "a" * width, "b" * width, "c" * 64)


def candidate(value=None):
    value = scope() if value is None else value
    return policy.intent_geometry(value, "Ab012345", 1001, 1002)


def proof(plan, rc=0):
    return policy.Proof(plan, rc, **dict.fromkeys(PROOF_FIELDS, True))


def finding(value):
    width = policy.NATIVE_WIDTH[value.native_format]
    return {
        "RuleID": "fixture",
        "Description": FIXTURE,
        "StartLine": 1,
        "EndLine": 2,
        "StartColumn": 3,
        "EndColumn": 4,
        "Match": FIXTURE,
        "Secret": "REDACTED",
        "File": FIXTURE,
        "SymlinkFile": "",
        "Commit": "d" * width if value.lane == "git" else "",
        "Entropy": 1.5,
        "Author": FIXTURE,
        "Email": FIXTURE,
        "Date": FIXTURE,
        "Message": FIXTURE,
        "Tags": ["fixture"],
        "Fingerprint": FIXTURE,
    }


def encoded(rows):
    return json.dumps(rows, separators=(",", ":"), ensure_ascii=True).encode("ascii")


class GitleaksBoundaryTests(unittest.TestCase):
    def assert_hold(self, operation, reason):
        with self.assertRaises(policy.Refusal) as error:
            operation()
        self.assertEqual(error.exception.reason, reason)
        self.assertNotIn(FIXTURE, str(error.exception))

    def test_exact_repo_lane_native_geometry(self):
        for repo in sorted(policy.REPOSITORIES):
            native = policy.REPO_NATIVE_FORMAT[repo]
            for lane in policy.LANES:
                with self.subTest(repo=repo, lane=lane, native=native):
                    value = scope(repo, lane, native)
                    plan = candidate(value)
                    self.assertTrue(policy.scope_ok(value))
                    self.assertTrue(policy.intent_ok(plan))
                    self.assertEqual(plan.authority, "NONE_SOURCE_INTENT_ONLY")
                    self.assertEqual(plan.report_leaf, f"gitleaks-{lane}.json")
                    self.assertEqual(plan.config_identity, policy.config_pin(repo))
                    self.assertEqual(policy.report_count(value, encoded([finding(value)])), 1)
                    foreign = "sha256" if native == "sha1" else "sha1"
                    self.assertFalse(policy.scope_ok(scope(repo, lane, foreign)))

    def test_scope_and_exact_owner_types(self):
        value = scope()
        for bad in (
            replace(value, repository="strmt7/Foreign"),
            replace(value, lane="all"),
            replace(value, native_format="other"),
            replace(value, head="A" * 40),
            replace(value, tree="0" * 40),
            replace(value, refs_sha256="0" * 64),
            replace(value, head=True),
        ):
            self.assertFalse(policy.scope_ok(bad))
            self.assert_hold(lambda bad=bad: candidate(bad), "SCOPE")
        for uid, gid in ((True, 1002), (1001, False), (0, 1002), (1001, -1), (2**31, 1)):
            self.assert_hold(lambda uid=uid, gid=gid: policy.intent_geometry(value, "Ab012345", uid, gid), "OWNER")
        for nonce in ("", "../escape", "Ab0123456", "Ab01234\n", True):
            self.assert_hold(lambda nonce=nonce: policy.intent_geometry(value, nonce, 1001, 1002), "STAGE")

    def test_default_no_allowlist_and_zip_existing_pin_only(self):
        self.assertEqual(policy.pin(policy.DEFAULT_CONFIG), policy.DEFAULT_CONFIG_PIN)
        self.assertEqual(policy.ZIP_CONFIG_PIN[0], 824)
        self.assertNotEqual(policy.ZIP_CONFIG_PIN, policy.DEFAULT_CONFIG_PIN)
        for repo in ("strmt7/FlitzFS", "strmt7/FlitzRAM"):
            policy.config_ok(repo, policy.DEFAULT_CONFIG)
            value = scope(repo)
            plan = policy.intent(value, policy.DEFAULT_CONFIG, "Ab012345", 1001, 1002, True)
            self.assertTrue(policy.intent_ok(plan))
            for bad in (policy.DEFAULT_CONFIG + b"\n[[rules.allowlists]]\n", b"", b"[extend]\nuseDefault=false\n"):
                self.assert_hold(lambda repo=repo, bad=bad: policy.config_ok(repo, bad), "CONFIG_PIN")
        self.assert_hold(lambda: policy.config_ok("strmt7/FlitzZip", policy.DEFAULT_CONFIG), "CONFIG_PIN")

    def test_closed_intent_no_acquisition_or_writable_source(self):
        value = scope("strmt7/FlitzRAM", "dir")
        plan = policy.intent(value, policy.DEFAULT_CONFIG, "Ab012345", 1001, 1002, True)
        args = plan.create_argv
        self.assertEqual(args[:2], ("/usr/bin/docker", "create"))
        self.assertEqual(args.count(policy.SUPPLIER_IMAGE), 1)
        self.assertEqual(args.count("--mount"), 2)
        self.assertIn(
            "type=bind,src=/home/runner/work/FlitzRAM/FlitzRAM,dst=/repo,readonly,bind-recursive=readonly", args
        )
        self.assertIn("type=bind,src=" + plan.stage + ",dst=/private-report,bind-recursive=disabled", args)
        for flag in (
            "--pull=never",
            "--network=none",
            "--read-only",
            "--cap-drop=ALL",
            "--security-opt=no-new-privileges",
            "--log-driver=none",
            "--memory=1g",
            "--memory-swap=1g",
            "--ignore-gitleaks-allow",
            "--redact=100",
            "--exit-code=1",
            "--report-format=json",
            "--max-target-megabytes=0",
            "--max-decode-depth=5",
            "--max-archive-depth=0",
            "--timeout=600",
        ):
            self.assertIn(flag, args)
        self.assertIn("--report-path=/private-report/gitleaks-dir.json", args)
        self.assertNotIn("--baseline-path", args)
        self.assertFalse(
            any(flag.startswith(("--privileged", "--device", "--pid=host", "--enable-rule")) for flag in args)
        )
        for bad in (False, None, 1):
            self.assert_hold(
                lambda bad=bad: policy.intent(value, policy.DEFAULT_CONFIG, "Ab012345", 1001, 1002, bad),
                "IGNORE_NOT_ABSENT",
            )

    def test_tampered_or_foreign_intent_is_not_evidence(self):
        plan = candidate()
        good = proof(plan)
        for bad in (
            replace(plan, uid=True),
            replace(plan, stage="/tmp/foreign"),
            replace(plan, config_identity=(True, policy.DEFAULT_CONFIG_PIN[1])),
            replace(plan, create_argv=plan.create_argv + ("--privileged",)),
            replace(plan, authority="ACTUAL"),
        ):
            self.assertFalse(policy.intent_ok(bad))
            self.assert_hold(lambda bad=bad: policy.receipt(bad, good, b"[]"), "PLAN")
        foreign = candidate(scope("strmt7/FlitzRAM"))
        row = policy.receipt(plan, proof(foreign, 1), b"[]")
        self.assertIsNone(row["scannerRc"])
        self.assertEqual((row["gateRc"], row["reason"], row["reportedCount"]), (78, "PROOF", None))
        self.assertFalse(row["externalEvidenceJoin"])

    def test_count_only_no_private_values(self):
        plan = candidate()
        raw = encoded([finding(plan.scope), finding(plan.scope)])
        result = policy.receipt(plan, proof(plan, 1), raw)
        self.assertEqual(
            (result["state"], result["reason"], result["reportedCount"], result["gateRc"]),
            ("HOLD_FINDINGS", "FINDINGS", 2, 1),
        )
        self.assertEqual(result["coverage"], "UNASSESSED")
        self.assertEqual(result["authority"], "NONE_REPORT_ONLY")
        self.assertFalse(result["rawExport"])
        self.assertNotIn(FIXTURE, json.dumps(result))
        self.assertNotIn(policy.pin(raw)[1], json.dumps(result))
        self.assertNotIn("File", result)
        self.assertNotIn("Secret", result)

    def test_exact_zero_and_contradictory_scanner_exit(self):
        plan = candidate()
        for raw in (b"[]", b"null"):
            result = policy.receipt(plan, proof(plan, 0), raw)
            self.assertEqual(
                (result["state"], result["reportedCount"], result["gateRc"]), ("REPORT_OBSERVED_CLEAR", 0, 0)
            )
            contradiction = policy.receipt(plan, proof(plan, 1), raw)
            self.assertEqual(
                (contradiction["reason"], contradiction["reportedCount"], contradiction["gateRc"]),
                ("RESULT_CONTRADICTION", None, 1),
            )
        raw = encoded([finding(plan.scope)])
        result = policy.receipt(plan, proof(plan, 0), raw)
        self.assertEqual(
            (result["reason"], result["reportedCount"], result["gateRc"]), ("RESULT_CONTRADICTION", None, 78)
        )
        with patch.object(policy, "report_count", side_effect=AssertionError) as count:
            result = policy.receipt(plan, proof(plan, 2), raw)
            self.assertEqual((result["reason"], result["reportedCount"], result["gateRc"]), ("SCANNER_EXIT", None, 2))
            count.assert_not_called()

    def test_all_evidence_gates_exact_before_report(self):
        plan = candidate()
        good = proof(plan)
        self.assertEqual(len(PROOF_FIELDS), 29)
        with patch.object(policy, "report_count", side_effect=AssertionError) as count:
            for field in PROOF_FIELDS:
                for bad in (False, 1, None):
                    with self.subTest(field=field, bad=bad):
                        row = policy.receipt(plan, replace(good, **{field: bad}), b"[]")
                        self.assertEqual(
                            (row["state"], row["reason"], row["gateRc"], row["reportedCount"]),
                            ("HOLD", "PROOF", 78, None),
                        )
            for bad in (None, True, -1, 256):
                row = policy.receipt(plan, replace(good, scanner_rc=bad), b"[]")
                self.assertEqual((row["scannerRc"], row["gateRc"], row["reason"]), (None, 78, "PROOF"))
            count.assert_not_called()

    def test_missing_or_unredacted_report_blocks(self):
        plan = candidate()
        result = policy.receipt(plan, proof(plan), None)
        self.assertEqual(
            (result["reason"], result["reportPresence"], result["gateRc"]), ("REPORT_ABSENT", "ABSENT", 78)
        )
        data = finding(plan.scope)
        data["Secret"] = FIXTURE
        result = policy.receipt(plan, proof(plan, 1), encoded([data]))
        self.assertEqual((result["reason"], result["reportedCount"], result["gateRc"]), ("REPORT_REDACTION", None, 1))
        self.assertNotIn(FIXTURE, json.dumps(result))

    def test_closed_report_shape_and_bounds(self):
        value = scope()
        for raw, reason in (
            (b"", "REPORT_EXTENT"),
            (b"[" * 13 + b"]" * 13, "REPORT_DEPTH"),
            (b'[{"Secret":"REDACTED","Secret":"REDACTED"}]', "REPORT_SHAPE"),
            (b"{}", "REPORT_SHAPE"),
            (b"[NaN]", "REPORT_SHAPE"),
            (b"[] trailing", "REPORT_SHAPE"),
        ):
            self.assert_hold(lambda raw=raw: policy.report_count(value, raw), reason)
        with patch.object(policy, "MAX_REPORT", 8):
            self.assert_hold(lambda: policy.report_count(value, b"[]" + b" " * 7), "REPORT_EXTENT")
        with patch.object(policy, "MAX_FINDINGS", 1):
            self.assert_hold(
                lambda: policy.report_count(value, encoded([finding(value), finding(value)])), "REPORT_SHAPE"
            )
        for field, bad in (
            ("StartLine", True),
            ("EndLine", -1),
            ("Entropy", True),
            ("Entropy", 101),
            ("Tags", [True]),
            ("Link", False),
            ("Fragment", []),
            ("Other", FIXTURE),
        ):
            data = finding(value)
            data[field] = bad
            self.assert_hold(lambda data=data: policy.report_count(value, encoded([data])), "REPORT_SHAPE")

    def test_exact_native_width_per_lane(self):
        for repo, native in (("strmt7/FlitzFS", "sha1"), ("strmt7/FlitzRAM", "sha1")):
            git = scope(repo, lane="git", native=native)
            directory = scope(repo, lane="dir", native=native)
            self.assertEqual(policy.report_count(git, encoded([finding(git)])), 1)
            self.assertEqual(policy.report_count(directory, encoded([finding(directory)])), 1)
            for value, bad in (
                (git, ""),
                (git, "0" * policy.NATIVE_WIDTH[native]),
                (git, "a" * (policy.NATIVE_WIDTH[native] - 1)),
                (git, "a" * 64),
                (directory, "a" * 40),
            ):
                data = finding(value)
                data["Commit"] = bad
                self.assert_hold(
                    lambda value=value, data=data: policy.report_count(value, encoded([data])), "NATIVE_WIDTH"
                )

    def test_optional_private_fields_never_exported(self):
        plan = candidate()
        data = finding(plan.scope)
        data["Link"] = FIXTURE
        data["Fragment"] = {"fixture": FIXTURE}
        result = policy.receipt(plan, proof(plan, 1), encoded([data]))
        self.assertEqual(result["reportedCount"], 1)
        self.assertNotIn(FIXTURE, json.dumps(result))


if __name__ == "__main__":
    unittest.main()
