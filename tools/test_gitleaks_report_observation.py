"""Synthetic private Gitleaks receipt fixtures only; no scanner or credentials."""

import contextlib
import io
import json
import os
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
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


def locator_finding(lane: str) -> dict:
    row = finding(lane)
    row["RuleID"] = "generic-api-key"
    row["File"] = "docs/fixture-source.txt"
    return row


class GitleaksLocatorTests(unittest.TestCase):
    EVENT = "b" * 40
    HISTORY = "a" * 40
    BLOB = b"c" * 40
    PATH = "docs/fixture-source.txt"
    CONFIG = (
        b"[core]\n\trepositoryformatversion = 0\n\tfilemode = true\n\tbare = false\n"
        b'\tlogallrefupdates = true\n[remote "origin"]\n'
        b"\turl = https://github.com/strmt7/FlitzZip\n"
        b"\tfetch = +refs/heads/*:refs/remotes/origin/*\n[gc]\n\tauto = 0\n"
    )

    def test_git_context_finite_guard_diagnostics(self) -> None:
        root = Path("/fixture-checkout")
        git = root / ".git"
        dirs = (root, git, git / "objects", git / "objects/info", git / "objects/pack", git / "refs")
        absent = tuple(
            git / item
            for item in (
                "commondir",
                "config.worktree",
                "shallow",
                "info/grafts",
                "objects/info/alternates",
                "objects/info/http-alternates",
                "index.lock",
            )
        )
        controls = (git / "HEAD", git / "index")
        uid = os.geteuid()

        def metadata(path, mode=None, owner=uid, links=1):
            default_mode = 0o40700 if path in dirs else 0o100600
            return SimpleNamespace(
                st_mode=default_mode if mode is None else mode,
                st_uid=owner,
                st_gid=uid,
                st_nlink=links,
                st_dev=1,
                st_ino=2,
                st_size=3,
                st_mtime_ns=4,
                st_ctime_ns=5,
            )

        def fixture(changed=None, override=None, alias=None, present=None, first_root_alias=False):
            root_calls = 0

            def fake_lstat(path):
                return override if path == changed else metadata(path)

            def fake_resolve(path, strict=False):
                self.assertTrue(strict)
                nonlocal root_calls
                if path == root:
                    root_calls += 1
                    if root_calls == 1:
                        return root / "alias" if first_root_alias else root
                return root / "alias" if path == alias else path

            with (
                mock.patch.object(type(root), "lstat", autospec=True, side_effect=fake_lstat),
                mock.patch.object(type(root), "resolve", autospec=True, side_effect=fake_resolve),
                mock.patch.object(observer.os.path, "lexists", side_effect=lambda path: path == present),
                mock.patch.object(observer, "private_config", return_value=((1,), b"private")),
                mock.patch.object(observer, "private_worktree_config", return_value=None) as residue,
            ):
                result = observer.git_context(root)
                residue.assert_called_once_with(git / "config.worktree")
                return result

        self.assertEqual(len(fixture()[0]), 8)
        with self.assertRaisesRegex(observer.LocatorRefusal, "^LOCATOR_GIT_CONTEXT_ROOT_ABSOLUTE$"):
            observer.git_context(Path("relative-fixture"))
        with self.assertRaisesRegex(observer.LocatorRefusal, "^LOCATOR_GIT_CONTEXT_ROOT_CANONICAL$"):
            fixture(first_root_alias=True)
        for ordinal, path in enumerate(dirs):
            for predicate, row in (
                ("KIND", metadata(path, mode=0o100600)),
                ("OWNER", metadata(path, owner=uid + 1)),
                ("MODE", metadata(path, mode=0o40720)),
            ):
                reason = f"LOCATOR_GIT_CONTEXT_D{ordinal}_{predicate}"
                with self.subTest(reason=reason), self.assertRaisesRegex(observer.LocatorRefusal, "^" + reason + "$"):
                    fixture(changed=path, override=row)
            reason = f"LOCATOR_GIT_CONTEXT_D{ordinal}_CANONICAL"
            with self.subTest(reason=reason), self.assertRaisesRegex(observer.LocatorRefusal, "^" + reason + "$"):
                fixture(alias=path)
        for ordinal, path in enumerate(absent):
            if ordinal == 1:
                self.assertEqual(len(fixture(present=path)[0]), 8)
                continue
            reason = f"LOCATOR_GIT_CONTEXT_A{ordinal}_PRESENT"
            with self.subTest(reason=reason), self.assertRaisesRegex(observer.LocatorRefusal, "^" + reason + "$"):
                fixture(present=path)
        for ordinal, path in enumerate(controls):
            for predicate, row in (
                ("KIND", metadata(path, mode=0o40700)),
                ("OWNER", metadata(path, owner=uid + 1)),
                ("LINK", metadata(path, links=2)),
                ("MODE", metadata(path, mode=0o100602)),
            ):
                reason = f"LOCATOR_GIT_CONTEXT_F{ordinal}_{predicate}"
                with self.subTest(reason=reason), self.assertRaisesRegex(observer.LocatorRefusal, "^" + reason + "$"):
                    fixture(changed=path, override=row)

    def test_git_context_repeat_diagnostic_privacy(self) -> None:
        root = Path("/fixture-checkout")
        rows = tuple((root / str(i), (i,)) for i in range(8))
        baseline = (rows, ((1,), b"private fixture", None))
        for phase in ("PRE", "POST", "FINAL"):
            with mock.patch.object(observer, "git_context", return_value=baseline) as observed:
                observer.git_context_repeat(root, baseline, phase)
                observed.assert_called_once_with(root)
            for ordinal in range(8):
                altered = list(rows)
                altered[ordinal] = (rows[ordinal][0], (999,))
                reason = f"LOCATOR_GIT_CONTEXT_{phase}_ROW{ordinal}"
                with (
                    self.subTest(reason=reason),
                    mock.patch.object(observer, "git_context", return_value=(tuple(altered), baseline[1])),
                    self.assertRaisesRegex(observer.LocatorRefusal, "^" + reason + "$"),
                ):
                    observer.git_context_repeat(root, baseline, phase)
            for predicate, changed in (
                ("CONFIG_MARK", (rows, ((2,), baseline[1][1], None))),
                ("CONFIG_BYTES", (rows, (baseline[1][0], b"private changed fixture", None))),
                ("WORKTREE_CONFIG", (rows, (*baseline[1][:2], ((3,), self.DISABLED_WORKTREE)))),
            ):
                reason = f"LOCATOR_GIT_CONTEXT_{phase}_{predicate}"
                with (
                    self.subTest(reason=reason),
                    mock.patch.object(observer, "git_context", return_value=changed),
                    self.assertRaisesRegex(observer.LocatorRefusal, "^" + reason + "$"),
                ):
                    observer.git_context_repeat(root, baseline, phase)
                self.assertNotIn("private", reason)
        self.assertEqual(observer.LocatorRefusal("LOCATOR_GIT_CONTEXT_A7_PRESENT").code, "LOCATOR_UNCLASSIFIED")
        self.assertEqual(observer.LocatorRefusal("LOCATOR_GIT_CONTEXT_PRE_ROW8").code, "LOCATOR_UNCLASSIFIED")

    DISABLED_WORKTREE = b"[core]\n\tsparseCheckout = false\n\tsparseCheckoutCone = false\n[index]\n\tsparse = false\n"

    def test_worktree_config_closed_disabled_shape(self) -> None:
        observer.worktree_config(self.DISABLED_WORKTREE)
        observer.worktree_config(b"[index]\nsparse=false\n[core]\nSPARSECHECKOUTCONE = false\nsparseCheckout = false\n")
        for raw in (
            b"",
            self.DISABLED_WORKTREE[:-1],
            self.DISABLED_WORKTREE.replace(b"false", b"true", 1),
            self.DISABLED_WORKTREE.replace(b"false", b"false\x00", 1),
            self.DISABLED_WORKTREE.replace(b"false", b"false\r", 1),
            self.DISABLED_WORKTREE.replace(b"false", b"false # comment", 1),
            self.DISABLED_WORKTREE.replace(b"sparseCheckoutCone", b"sparseCheckout", 1),
            self.DISABLED_WORKTREE.replace(b"\tsparseCheckoutCone = false\n", b"", 1),
            self.DISABLED_WORKTREE.replace(b"[index]", b"[core]", 1),
            self.DISABLED_WORKTREE.replace(b"[index]", b"[unknown]", 1),
            self.DISABLED_WORKTREE + b"[include]\npath=/private\n",
            self.DISABLED_WORKTREE + b'[http "https://github.com/"]\nextraheader=PRIVATE\n',
            self.DISABLED_WORKTREE.replace(b"[index]", b"\tbare=false\n[index]", 1),
            self.DISABLED_WORKTREE.replace(b"[index]", b"\tworktree=/private\n[index]", 1),
            self.DISABLED_WORKTREE + b"\n" * 20,
            self.DISABLED_WORKTREE + b" " * 512,
        ):
            with self.subTest(extent=len(raw)), self.assertRaises(observer.LocatorRefusal) as refused:
                observer.worktree_config(raw)
            self.assertTrue(refused.exception.code.startswith("LOCATOR_GIT_WORKTREE_CONFIG_"))
            self.assertNotIn("PRIVATE", refused.exception.code)

    def test_private_worktree_config_same_held_and_refusals(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            path = Path(name) / "config.worktree"
            self.assertIsNone(observer.private_worktree_config(path))
            path.write_bytes(self.DISABLED_WORKTREE)
            path.chmod(0o600)
            stamp, raw = observer.private_worktree_config(path)
            self.assertEqual(stamp, observer.mark(path.lstat()))
            self.assertEqual(raw, self.DISABLED_WORKTREE)
            path.chmod(0o622)
            with self.assertRaisesRegex(observer.LocatorRefusal, "^LOCATOR_GIT_WORKTREE_CONFIG_FILE$"):
                observer.private_worktree_config(path)
            path.chmod(0o600)
            alias = path.with_name("alias")
            os.link(path, alias)
            with self.assertRaisesRegex(observer.LocatorRefusal, "^LOCATOR_GIT_WORKTREE_CONFIG_FILE$"):
                observer.private_worktree_config(path)
            alias.unlink()
            alias.symlink_to(path)
            with self.assertRaisesRegex(observer.LocatorRefusal, "^LOCATOR_GIT_WORKTREE_CONFIG_FILE$"):
                observer.private_worktree_config(alias)
            alias.unlink()
            path.write_bytes(self.DISABLED_WORKTREE + b"[credential]\nhelper=PRIVATE\n")
            with self.assertRaisesRegex(observer.LocatorRefusal, "^LOCATOR_GIT_WORKTREE_CONFIG_SECTION$"):
                observer.private_worktree_config(path)

    def test_exact_closed_rule_and_locator_projection(self) -> None:
        self.assertEqual(len(observer.RULE_IDS), 222)
        self.assertIn("generic-api-key", observer.RULE_IDS)
        for lane in observer.REPORTS:
            row = locator_finding(lane)
            rows = observer.locator_rows(lane, json.dumps([row]).encode(), 1, self.EVENT)
            self.assertEqual(
                rows,
                [
                    {
                        "ruleId": "generic-api-key",
                        "path": self.PATH,
                        "nativeCommit": self.HISTORY if lane == "git" else self.EVENT,
                        "startLine": 1,
                        "endLine": 1,
                        "startColumn": 1,
                        "endColumn": 8,
                    }
                ],
            )
            output = json.dumps(rows)
            for value in ("REDACTED", "synthetic", "Fingerprint", "Match", "Description", "Author"):
                self.assertNotIn(value, output)
        self.assertEqual(observer.locator_path("./" + self.PATH), self.PATH)

    def test_hostile_locators_refused_without_projection(self) -> None:
        for key, value in (
            ("RuleID", "not-a-published-rule"),
            ("File", "../fixture.txt"),
            ("File", "/absolute.txt"),
            ("File", "docs/../fixture.txt"),
            ("File", "docs/.git/config"),
            ("File", "\\windows.txt"),
            ("File", "docs//fixture.txt"),
            ("File", "docs/secret\nvalue.txt"),
            ("File", "docs/unicode-λ.txt"),
            ("SymlinkFile", "alias.txt"),
            ("Commit", "0" * 40),
            ("StartLine", 0),
            ("StartColumn", 0),
            ("EndColumn", 0),
            ("StartColumn", 9),
        ):
            row = locator_finding("git")
            row[key] = value
            with self.subTest(field=key), self.assertRaises((observer.LocatorRefusal, observer.Refusal)):
                observer.locator_rows("git", json.dumps([row]).encode(), 1, self.EVENT)
        row = locator_finding("git")
        for count in (2, 17):
            with self.assertRaises(observer.LocatorRefusal):
                observer.locator_rows("git", json.dumps([row] * count).encode(), count, self.EVENT)
        with self.assertRaises(observer.LocatorRefusal):
            observer.locator_rows("git", json.dumps([row]).encode(), 1, "0" * 40)

    def test_closed_local_config_and_mutants(self) -> None:
        observer.git_config(self.CONFIG)
        observer.git_config(self.CONFIG + b'[branch "main"]\n\tremote = origin\n\tmerge = refs/heads/main\n')
        for raw in (
            self.CONFIG + b"[include]\n\tpath = /outside\n",
            self.CONFIG + b'[includeIf "gitdir:outside"]\n\tpath = /outside\n',
            self.CONFIG + b'[protocol "ext"]\n\tallow = always\n',
            self.CONFIG + b'[filter "fixture"]\n\tprocess = fixture\n',
            self.CONFIG.replace(b"\tbare = false", b"\tbare = true"),
            self.CONFIG.replace(b"\tfilemode = true", b"\tfilemode = true\n\tsshCommand = fixture"),
            self.CONFIG.replace(b"\turl = ", b"\tpromisor = true\n\turl = "),
            self.CONFIG.replace(b"repositoryformatversion = 0", b"repositoryformatversion = 1"),
            self.CONFIG.replace(b"\tfilemode = true", b"\tfilemode = true\n\tfilemode = false"),
            self.CONFIG.replace(b"https://github.com/", b"https://untrusted.invalid/"),
            self.CONFIG + b"[gc]\n\tauto = 0\n",
            self.CONFIG.replace(b"filemode = true", b"filemode = true\\\n"),
            self.CONFIG.replace(b"\tbare = false\n", b""),
        ):
            with self.assertRaises(observer.LocatorRefusal):
                observer.git_config(raw)

    def test_exact_tree_index_regular_blob_shapes(self) -> None:
        suffix = b"\t" + self.PATH.encode() + b"\0"
        tree = b"100644 blob " + self.BLOB + suffix
        idx = b"100644 " + self.BLOB + b" 0" + suffix
        expected = observer.tree_member(tree, self.PATH)
        self.assertEqual(expected, (b"100644", self.BLOB))
        observer.index_member(idx, self.PATH, expected)
        for body in (
            tree + tree,
            tree.replace(b"100644", b"120000"),
            tree.replace(b"blob", b"tree"),
            tree.replace(self.BLOB, b"0" * 40),
            tree.replace(b"fixture-source", b"other-source"),
            tree[:-1],
        ):
            with self.assertRaises(observer.LocatorRefusal):
                observer.tree_member(body, self.PATH)
        for body in (
            idx + idx,
            idx.replace(b" 0\t", b" 1\t"),
            idx.replace(self.BLOB, b"d" * 40),
            idx.replace(b"100644", b"100755"),
        ):
            with self.assertRaises(observer.LocatorRefusal):
                observer.index_member(body, self.PATH, expected)

    def test_native_command_closed_shapes(self) -> None:
        for args, expected in (
            (("rev-parse", "--verify", "HEAD^{commit}"), "HEAD_VERIFY"),
            (("rev-parse", "--show-object-format"), "OBJECT_FORMAT"),
            (("rev-parse", "--is-shallow-repository"), "SHALLOW_STATE"),
            (("rev-parse", "--verify", self.HISTORY + "^{commit}"), "HISTORY_VERIFY"),
            (("merge-base", "--is-ancestor", self.HISTORY, self.EVENT), "ANCESTRY"),
            (("ls-tree", "-r", "-z", "--full-tree", self.EVENT, "--", self.PATH), "TREE_MEMBER"),
            (("ls-files", "--stage", "-z", "--", self.PATH), "INDEX_MEMBER"),
        ):
            self.assertEqual(observer.git_args(args), expected)
        for args in (
            ("fetch",),
            ("show", self.EVENT),
            ("cat-file", "-p", self.EVENT),
            ("ls-files", "--stage", "-z", "--", "../escape"),
            ("ls-tree", "-r", "-z", "--full-tree", self.EVENT, "--", "./" + self.PATH),
            ("rev-parse", "--verify", "refs/heads/main^{commit}"),
            ("merge-base", "--is-ancestor", self.HISTORY, "HEAD"),
            ("ls-tree", "-r", "-z", "--full-tree", self.EVENT, "--", self.PATH, "extra"),
        ):
            with self.assertRaises(observer.LocatorRefusal):
                observer.git_args(args)

    def test_native_command_natural_exit_classes(self) -> None:
        categories = (
            (1, "EXIT_1"),
            (128, "EXIT_128"),
            (129, "EXIT_129"),
            (2, "EXIT_OTHER"),
            (255, "EXIT_OTHER"),
            (-9, "SIGNAL"),
            (256, "OTHER"),
            (-256, "OTHER"),
            (None, "OTHER"),
            (False, "OTHER"),
            (True, "OTHER"),
            (0.0, "OTHER"),
        )
        reasons = set()
        for role in observer.GIT_COMMAND_CLASSES:
            self.assertIsNone(observer.git_natural_reason(role, 0))
            for rc, category in categories:
                expected = f"LOCATOR_GIT_COMMAND_{role}_{category}"
                self.assertEqual(observer.git_natural_reason(role, rc), expected)
                self.assertEqual(observer.LocatorRefusal(expected).code, expected)
                reasons.add(expected)
        self.assertEqual(reasons, observer.GIT_COMMAND_REASONS)
        self.assertEqual(len(reasons), 42)
        with self.assertRaises(observer.LocatorRefusal):
            observer.git_natural_reason("PRIVATE_INVALID_CLASS", 1)

    def test_exact_native_query_sequence_and_history_refusals(self) -> None:
        for lane in observer.REPORTS:
            rows = observer.locator_rows(lane, json.dumps([locator_finding(lane)]).encode(), 1, self.EVENT)
            event = (self.EVENT + "\n").encode()
            head = ("rev-parse", "--verify", "HEAD^{commit}")
            commit = self.HISTORY if lane == "git" else self.EVENT
            spec = [
                (head, event),
                (("rev-parse", "--show-object-format"), b"sha1\n"),
                (("rev-parse", "--is-shallow-repository"), b"false\n"),
            ]
            if lane == "git":
                spec.extend(
                    [
                        (("rev-parse", "--verify", commit + "^{commit}"), (commit + "\n").encode()),
                        (("merge-base", "--is-ancestor", commit, self.EVENT), b""),
                    ]
                )
            suffix = b"\t" + self.PATH.encode() + b"\0"
            spec.append(
                (("ls-tree", "-r", "-z", "--full-tree", commit, "--", self.PATH), b"100644 blob " + self.BLOB + suffix)
            )
            if lane == "dir":
                spec.append((("ls-files", "--stage", "-z", "--", self.PATH), b"100644 " + self.BLOB + b" 0" + suffix))
            spec.append((head, event))
            seen = []

            def query(args, spec=spec, seen=seen):
                self.assertEqual(args, spec[len(seen)][0])
                seen.append(args)
                return spec[len(seen) - 1][1]

            observer.prove_rows(lane, self.EVENT, rows, query, lambda path: (path, "SAME"))
            self.assertEqual(seen, [args for args, _ in spec])
            with self.assertRaises(observer.LocatorRefusal):
                observer.prove_rows(lane, self.EVENT, rows, lambda _args: b"bad", lambda path: path)
            if lane == "git":
                changed = dict(spec)
                changed[("merge-base", "--is-ancestor", commit, self.EVENT)] = b"unexpected"
                with self.assertRaises(observer.LocatorRefusal):
                    observer.prove_rows(lane, self.EVENT, rows, changed.__getitem__, lambda path: path)

    def _public_count_expected(
        self, lane, rc, count, eligible, state, reason, commits=None, rules=None, paths=None, groups=None
    ):
        return {
            "schema": "GITLEAKS_LOCATOR_PUBLIC_COUNTS_R2",
            "lane": lane,
            "scannerRc": rc,
            "scannerExitPreserved": True,
            "reportedCount": count,
            "metadataEligibleCount": eligible,
            "distinctCommitCount": commits,
            "distinctRuleCount": rules,
            "distinctPathDigestCount": paths,
            "distinctPrivateGroupCount": groups,
            "state": state,
            "reason": reason,
            "coverage": "UNASSESSED",
            "credentialValidity": "UNASSESSED",
        }

    def _public_count_rows(self, lane):
        first, second = sorted(observer.RULE_IDS)[:2]
        row = {
            "ruleId": first,
            "path": "tests/invented-a.txt",
            "nativeCommit": "a" * 40,
            "startLine": 1,
            "endLine": 1,
            "startColumn": 1,
            "endColumn": 2,
        }
        return [
            row,
            dict(row, startLine=2, endLine=2),
            dict(
                row,
                ruleId=second,
                path="tools/invented-b.py",
                nativeCommit=("a" if lane == "dir" else "b") * 40,
            ),
        ]

    def test_public_locator_count_positive_and_no_reported_rows(self):
        for lane in ("git", "dir"):
            with self.subTest(lane=lane, case="three_rows_two_groups"):
                rows = self._public_count_rows(lane)
                report = observer.receipt(lane, 1, "REPORT_OBSERVED", 3, "RC1_REPORTED_MATCHES")
                locator = observer.locator_receipt(lane, 1, 3, "LOCATORS_OBSERVED", "TRACKED_PATH_METADATA_ONLY", rows)
                actual = observer.public_locator_counts(lane, 1, report, locator, event="a" * 40)
                self.assertEqual(
                    actual,
                    self._public_count_expected(
                        lane,
                        1,
                        3,
                        3,
                        "METADATA_COUNTS_OBSERVED",
                        "TRACKED_PATH_METADATA_ONLY",
                        1 if lane == "dir" else 2,
                        2,
                        2,
                        2,
                    ),
                )
                rendered = observer.canonical_token(actual)
                for row in rows:
                    for key in ("path", "ruleId", "nativeCommit"):
                        self.assertNotIn(row[key], rendered)
                    self.assertNotIn(observer.hashlib.sha256(row["path"].encode("ascii")).hexdigest(), rendered)
            with self.subTest(lane=lane, case="zero"):
                report = observer.receipt(lane, 0, "REPORT_OBSERVED", 0, "RC0_COUNT0")
                locator = observer.locator_receipt(lane, 0, 0, "NO_ROWS", "NO_REPORTED_ROWS")
                self.assertEqual(
                    observer.public_locator_counts(lane, 0, report, locator),
                    self._public_count_expected(lane, 0, 0, 0, "NO_REPORTED_ROWS", "NO_REPORTED_ROWS", 0, 0, 0, 0),
                )

    def test_public_locator_count_refusals_never_publish_private_fields(self):
        cases = [
            ("rc0-positive", 0, 1, "RC_COUNT_NOT_EXACT"),
            ("rc1-zero", 1, 0, "RC_COUNT_NOT_EXACT"),
            ("unexpected-rc", 78, 2, "RC_COUNT_NOT_EXACT"),
            ("report-unassessed", 1, None, "REPORT_UNASSESSED"),
            ("locator-cap-17", 1, 17, "LOCATOR_NOT_QUALIFIED"),
            ("locator-nonancestor", 1, 1, "LOCATOR_NOT_QUALIFIED"),
            ("locator-invalid-tree", 1, 1, "LOCATOR_NOT_QUALIFIED"),
            ("locator-unknown-retirement", 1, 1, "LOCATOR_NOT_QUALIFIED"),
            ("locator-repeat-close-unknown", 1, 1, "LOCATOR_NOT_QUALIFIED"),
            ("locator-duplicate-coordinates", 1, 2, "LOCATOR_NOT_QUALIFIED"),
            ("extra-key", 1, 1, "METADATA_SCHEMA"),
            ("wrong-type-bool-count", 1, None, "METADATA_SCHEMA"),
            ("bad-rule", 1, 1, "METADATA_SCHEMA"),
            ("bad-commit", 1, 1, "METADATA_SCHEMA"),
            ("noncanonical-path", 1, 1, "METADATA_SCHEMA"),
            ("wrong-coordinates", 1, 1, "METADATA_SCHEMA"),
            ("wrong-lane", 1, None, "METADATA_SCHEMA"),
            ("worktree-event-mismatch", 1, 1, "METADATA_SCHEMA"),
            ("report-locator-count-mismatch", 1, 1, "METADATA_SCHEMA"),
            ("digest-collision-distinct-canonical-path", 1, 2, "METADATA_SCHEMA"),
        ]
        for name, rc, expected_count, reason in cases:
            with self.subTest(case=name):
                lane = "dir" if name == "worktree-event-mismatch" else "git"
                rows = self._public_count_rows(lane)
                count = 1 if expected_count is None else expected_count
                relation = {
                    (0, 1): "RC0_POSITIVE_UNEXPECTED",
                    (1, 0): "RC1_NO_REPORTED_MATCHES",
                    (78, 2): "OTHER_EXIT",
                }.get((rc, count), "RC1_REPORTED_MATCHES")
                report = observer.receipt(lane, rc, "REPORT_OBSERVED", count, relation)
                locator = observer.locator_receipt(
                    lane, rc, count, "LOCATORS_OBSERVED", "TRACKED_PATH_METADATA_ONLY", rows[:count]
                )
                event = "a" * 40
                if name == "report-unassessed":
                    report = observer.receipt(lane, rc, "HOLD", None, "REPORT_ABSENT")
                elif name in {
                    "locator-cap-17",
                    "locator-nonancestor",
                    "locator-invalid-tree",
                    "locator-unknown-retirement",
                    "locator-repeat-close-unknown",
                }:
                    locator = observer.locator_receipt(lane, rc, count, "HOLD", "LOCATOR_UNCLASSIFIED")
                elif name == "locator-duplicate-coordinates":
                    locator["rows"] = [rows[0], dict(rows[0])]
                elif name == "extra-key":
                    locator["rows"][0]["unexpected"] = "invented"
                elif name == "wrong-type-bool-count":
                    report["reportedCount"] = True
                elif name == "bad-rule":
                    locator["rows"][0]["ruleId"] = "not-in-the-closed-roster"
                elif name == "bad-commit":
                    locator["rows"][0]["nativeCommit"] = "0" * 40
                elif name == "noncanonical-path":
                    locator["rows"][0]["path"] = "./tests/invented-a.txt"
                elif name == "wrong-coordinates":
                    locator["rows"][0]["endColumn"] = 0
                elif name == "wrong-lane":
                    report["lane"] = "dir"
                elif name == "worktree-event-mismatch":
                    event = "b" * 40
                elif name == "report-locator-count-mismatch":
                    locator["reportedCount"] = 2
                elif name == "digest-collision-distinct-canonical-path":
                    locator["rows"] = [rows[0], rows[2]]
                collision = name == "digest-collision-distinct-canonical-path"
                patch = (
                    mock.patch.object(
                        observer.hashlib, "sha256", return_value=SimpleNamespace(hexdigest=lambda: "f" * 64)
                    )
                    if collision
                    else contextlib.nullcontext()
                )
                with patch:
                    actual = observer.public_locator_counts(lane, rc, report, locator, event=event)
                self.assertEqual(actual, self._public_count_expected(lane, rc, expected_count, None, "HOLD", reason))
                self.assertNotIn("tests/invented-a.txt", observer.canonical_token(actual))
                self.assertNotIn("tools/invented-b.py", observer.canonical_token(actual))

    def test_locator_gate_preserves_count_and_scanner_exit(self) -> None:
        with tempfile.TemporaryDirectory() as name:
            root = Path(name).resolve(strict=True)
            folder = root / "reports" / "secrets"
            folder.mkdir(mode=0o700, parents=True)
            token = observer.before(root, "git")
            target = folder / observer.REPORTS["git"]
            target.write_bytes(json.dumps([locator_finding("git")]).encode())
            approved = observer.locator_rows("git", target.read_bytes(), 1, self.EVENT)
            accepted = observer.locator_receipt(
                "git", 1, 1, "LOCATORS_OBSERVED", "TRACKED_PATH_METADATA_ONLY", approved
            )
            with (
                mock.patch.object(observer, "observe_locator", return_value=accepted),
                mock.patch.object(observer.Path, "cwd", return_value=root),
            ):
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    self.assertEqual(observer.main(["after", "git", "1", token, "locators"]), 0)
            lines = out.getvalue().splitlines()
            self.assertEqual(len(lines), 2)
            self.assertEqual(
                json.loads(lines[0].removeprefix("GITLEAKS_REPORT_OBSERVATION ")),
                observer.receipt("git", 1, "REPORT_OBSERVED", 1, "RC1_REPORTED_MATCHES"),
            )
            self.assertEqual(
                json.loads(lines[1].removeprefix("GITLEAKS_LOCATOR_OBSERVATION ")),
                {
                    "schema": "GITLEAKS_LOCATOR_PUBLIC_COUNTS_R2",
                    "lane": "git",
                    "scannerRc": 1,
                    "scannerExitPreserved": True,
                    "reportedCount": 1,
                    "metadataEligibleCount": 1,
                    "distinctCommitCount": 1,
                    "distinctRuleCount": 1,
                    "distinctPathDigestCount": 1,
                    "distinctPrivateGroupCount": 1,
                    "state": "METADATA_COUNTS_OBSERVED",
                    "reason": "TRACKED_PATH_METADATA_ONLY",
                    "coverage": "UNASSESSED",
                    "credentialValidity": "UNASSESSED",
                },
            )
            self.assertNotIn(approved[0]["path"], out.getvalue())
            self.assertNotIn(approved[0]["nativeCommit"], out.getvalue())
            self.assertNotIn(approved[0]["ruleId"], out.getvalue())
            for value in ("REDACTED", "not-a-real-fingerprint", token, "synthetic"):
                self.assertNotIn(value, out.getvalue())
            with mock.patch.dict(os.environ, {}, clear=True):
                count, locator = observer.observe_pair(root, "git", 1, token, locators=True)
            self.assertEqual(count["reportedCount"], 1)
            self.assertEqual(locator["state"], "HOLD")
            self.assertEqual(locator["rows"], [])
            self.assertTrue(locator["scannerExitPreserved"])


if __name__ == "__main__":
    unittest.main()
