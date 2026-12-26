"""Original ZIP CPU material and stock archive admission source-only controls."""

import hashlib
import io
import json
import os
import sys
import tarfile
import tempfile
import unittest
from contextlib import contextmanager
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

from tools.ci import clang_known_calibration as calibration
from tools.ci import clang_zip_linux_cpu as actor
from tools.ci import clang_zip_publisher_tools as publisher


class ZipClangCpuAdmissionTests(unittest.TestCase):
    def row(self, name, size=6, mode="100644"):
        return f"{mode} blob {'a' * 40} {size}\t{name}\0".encode()

    def test_owner_pulse_exact_event_and_native_roster(self):
        tree = "1" * 40
        newer = "2" * 40
        author = "author Fixture <fixture@example.invalid> 1 +0000\n"
        committer = "committer Fixture <fixture@example.invalid> 1 +0000\n\n"
        previous = ("tree " + tree + "\n" + author + committer + "old\n").encode("ascii")
        before = calibration.pulse_native_commit(previous)

        def commit(parents):
            return (
                "tree " + newer + "\n" + "".join("parent " + p + "\n" for p in parents)
                + author + committer + "new\n"
            ).encode("ascii")

        current = commit([before])
        head = calibration.pulse_native_commit(current)
        paths = calibration.PULSE_PATHS
        diff = b"".join(p.encode("ascii") + b"\0" for p in paths)
        event = {
            "repository": {"full_name": calibration.PULSE_REPO, "private": False, "visibility": "public"},
            "ref": "refs/heads/main", "before": before, "after": head,
            "created": False, "deleted": False, "forced": False,
            "commits": [{"id": head, "distinct": True}], "head_commit": {"id": head, "distinct": True},
        }
        def encoded(value):
            return json.dumps(value, separators=(",", ":")).encode("ascii")

        self.assertEqual(calibration.pulse_event(encoded(event), head, before),
                         {"head": head, "before": before, "commits": 1})
        expected = {"head": head, "before": before, "tree": newer, "before_tree": tree, "changed": list(paths)}
        self.assertEqual(calibration.pulse_join(current, previous, head, before, tree, diff), expected)
        reordered = b"".join(p.encode("ascii") + b"\0" for p in reversed(paths))
        self.assertEqual(calibration.pulse_join(current, previous, head, before, tree, reordered), expected)
        for key, value in (
            ("repository", {"full_name": "other/repo", "private": False, "visibility": "public"}),
            ("repository", {"full_name": calibration.PULSE_REPO, "private": True, "visibility": "private"}),
            ("ref", "refs/heads/another"), ("before", "3" * 40), ("after", "3" * 40),
            ("created", True), ("deleted", True), ("forced", True), ("forced", 0),
            ("commits", []), ("commits", [event["commits"][0]] * 2),
            ("head_commit", {"id": head, "distinct": False}),
        ):
            with self.subTest(key=key), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_event(encoded({**event, key: value}), head, before)
        for raw in (b"", b"[]", b'{"a":1,"a":2}', b'{"a":NaN}', b"\xff"):
            with self.subTest(raw=raw), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_event(raw, head, before)
        for bad in (diff[:-1], diff + b"foreign.py\0", diff + paths[0].encode("ascii") + b"\0",
                    diff[len(paths[0]) + 1:], diff + b"\0"):
            with self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_join(current, previous, head, before, tree, bad)
        for bad in (commit([before, "3" * 40]), commit(["3" * 40])):
            with self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_join(bad, previous, calibration.pulse_native_commit(bad), before, tree, diff)
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_join(current + b"x", previous, head, before, tree, diff)
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_join(current, previous, head, before, "3" * 40, diff)

    def test_owner_pulse_exact_push_context(self):
        head = "a" * 40
        env = {
            "GITHUB_EVENT_NAME": "push", "GITHUB_ACTIONS": "true", "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux", "RUNNER_ARCH": "X64", "GITHUB_REPOSITORY": calibration.PULSE_REPO,
            "GITHUB_REF": "refs/heads/main", "GITHUB_ACTOR": "strmt7", "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_JOB": "qualify-linux-cpu", "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_WORKFLOW_REF": (
                calibration.PULSE_REPO + "/.github/workflows/clang-zip-linux-cpu.yml@refs/heads/main"
            ),
            "FLITZ_CALIBRATION_PUBLIC": "public:false", "ANALYSIS_SELECTION": "off",
            "GITHUB_SHA": head, "GITHUB_WORKFLOW_SHA": head, "EXPECTED_HEAD": head,
        }
        self.assertTrue(calibration.pulse_context(env, head))
        self.assertFalse(calibration.pulse_context({"GITHUB_EVENT_NAME": "workflow_dispatch"}, head))
        for key, value in (
            ("ANALYSIS_SELECTION", "all"), ("GITHUB_ACTOR", "other"), ("GITHUB_TRIGGERING_ACTOR", "other"),
            ("GITHUB_JOB", "foreign"), ("GITHUB_RUN_ATTEMPT", "2"), ("FLITZ_CALIBRATION_PUBLIC", "private:true"),
            ("GITHUB_WORKFLOW_SHA", "b" * 40), ("EXPECTED_HEAD", "b" * 40), ("GH_TOKEN", "synthetic"),
            ("GITHUB_TOKEN", "synthetic"),
        ):
            with self.subTest(key=key), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context({**env, key: value}, head)

    def test_exact_configure_hold_diagnostics_are_closed(self):
        for out, err, want in (
            (b"", b"The compiler is not able to compile a simple test program", "compiler-probe"),
            (b"Could NOT find private synthetic detail", b"", "package-not-found"),
            (b"", b"Could NOT find X\\nCMake Error: Bundled Zstandard runtime package", "multiple-known-signatures"),
            (b"", b"CMake Error at private synthetic path", "cmake-error"),
            (b"private synthetic detail", b"", "unclassified"),
            ("not bytes", b"", "UNASSESSED"),
        ):
            with self.subTest(want=want):
                self.assertEqual(actor.configure_diagnostic(out, err), want)
        with (
            mock.patch.object(actor, "PHASE", "configure"),
            mock.patch.object(actor, "CONFIGURE_PREDICATE", None),
            mock.patch.object(actor, "CONFIGURE_ITEM", -1),
            mock.patch.object(actor, "CONFIGURE_RC", 1),
            mock.patch.object(actor, "CONFIGURE_DIAGNOSTIC", "compiler-probe"),
        ):
            actor.configure_checkpoint("configure-exit")
            marker = actor.configure_hold_marker(ValueError("actual selected generator"))
            self.assertEqual(
                marker,
                "CLANG_ZIP_CPU state=HOLD phase=configure repository_coverage=UNASSESSED "
                "predicate=configure-exit item=-1 direct_rc=1 diagnostic=compiler-probe "
                "reason=actual-selected-generator",
            )
            actor.configure_checkpoint("generated-digest", 17)
            marker = actor.configure_hold_marker(ValueError("private synthetic detail"))
            self.assertIn("predicate=generated-digest item=17", marker)
            self.assertNotIn("private synthetic detail", marker)
            self.assertIn("reason=contract-or-shape", marker)
            for label, item in (("foreign", -1), ("generated-read", True), ("generated-read", 18)):
                with self.assertRaises(ValueError):
                    actor.configure_checkpoint(label, item)
            with mock.patch.object(actor, "CONFIGURE_DIAGNOSTIC", "private synthetic detail"):
                marker = actor.configure_hold_marker(OSError("secret"))
                self.assertIn("diagnostic=UNASSESSED", marker)
                self.assertIn("reason=os-error", marker)
                self.assertNotIn("secret", marker)
        with mock.patch.object(actor, "PHASE", "analysis"):
            self.assertEqual(
                actor.configure_hold_marker(ValueError("private synthetic detail")),
                "CLANG_ZIP_CPU state=HOLD phase=analysis repository_coverage=UNASSESSED",
            )

    def test_exact_native_tree_and_material_roster(self):
        tree = actor.git_tree(self.row("src/a.cpp") + self.row("README.md") + self.row("cmake/x.cmake"))
        self.assertEqual(set(actor.material_roster(tree)), {"src/a.cpp", "cmake/x.cmake"})

    def test_tree_duplicate_untrusted_role_and_path_refused(self):
        for raw in (
            self.row("src/a.cpp") * 2,
            self.row("../outside.cpp"),
            self.row("src/link.cpp", mode="120000"),
            self.row("src/a.cpp")[:-1],
        ):
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                actor.git_tree(raw)

    def test_exact_checkout_eol_only(self):
        attr = {
            "text": "auto",
            "eol": "crlf",
            "filter": "unspecified",
            "working-tree-encoding": "unspecified",
            "ident": "unspecified",
        }
        self.assertEqual(actor.checkout_body(b"a\nb\n", b"a\r\nb\r\n", attr), "EXACT_EOL_CRLF")
        self.assertEqual(actor.checkout_body(b"a\nb\n", b"a\nb\n", attr), "IDENTICAL")
        for actual in (b"a\r\nc\r\n", b"a\r\nb", b"a\nb\r\n"):
            with self.assertRaises(ValueError):
                actor.checkout_body(b"a\nb\n", actual, attr)

    def test_external_filter_and_wrong_attribute_order_refused(self):
        name = "src/a.cpp"
        vals = ("set", "lf", "unspecified", "unspecified", "unspecified")
        fields = [f"{name}\0{k}\0{v}\0".encode() for k, v in zip(actor.ATTRS, vals, strict=True)]
        self.assertEqual(actor.attributes(b"".join(fields), [name])[name]["eol"], "lf")
        bad = fields.copy()
        bad[2] = f"{name}\0filter\0external\0".encode()
        with self.assertRaises(ValueError):
            actor.attributes(b"".join(bad), [name])
        with self.assertRaises(ValueError):
            actor.attributes(b"".join(reversed(fields)), [name])

    def test_publisher_selected_file_and_link_closure(self):
        entries = {
            "p/bin/clang": ("sym", 0, 0o777, "clang-23"),
            "p/bin/clang-23": ("file", 100, 0o755, ""),
            "p/bin/clang++": ("sym", 0, 0o777, "clang"),
            "p/share/unselected": ("file", 99, 0o644, ""),
        }
        selected, total = publisher.publisher_selection(entries, "p", "llvm")
        self.assertEqual(selected, {"p/bin/clang", "p/bin/clang-23", "p/bin/clang++"})
        self.assertEqual(total, 100)
        entries["p/bin/clang"] = ("sym", 0, 0o777, "../../outside")
        with self.assertRaises(ValueError):
            publisher.publisher_selection(entries, "p", "llvm")

    def test_archive_path_refusals(self):
        self.assertEqual(publisher.archive_name("p/bin/clang"), "p/bin/clang")
        for value in ("/outside", "p/../outside", "p/a\\b", "p/a:b"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                publisher.archive_name(value)

    def native_fixture(self):
        leaf_a = "f2ba8f84ab5c1bce84a7b441cb1959cfc7093b7f"
        leaf_b = "0c003832e7bfa9ca8b5c2035c9bd684a5f2623bc"
        child = "0abf42fb79d56cfd91a5fa40c23cf3a0e98f766a"
        root = "df716105b84a77db50054cd4684c07cf3125f6fd"
        rows = b"".join(
            (
                f"100644 blob {leaf_a} 3\ta.cpp\x00".encode(),
                f"040000 tree {child} -\tsrc\x00".encode(),
                f"100644 blob {leaf_b} 3\tsrc/b.cpp\x00".encode(),
            )
        )
        return rows, root, leaf_a, leaf_b, child

    @contextmanager
    def native_git_fixture(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            self.assertFalse(os.access(actor.GIT, os.W_OK))
            self.assertEqual(actor.GIT.resolve(strict=True), actor.GIT)
            before = actor.read_role(actor.GIT, 256 * actor.MIB)
            env = {
                "PATH": "/usr/bin:/bin",
                "HOME": str(root),
                "TMPDIR": str(root),
                "LC_ALL": "C",
                "LANG": "C",
                "GIT_CONFIG_NOSYSTEM": "1",
                "GIT_CONFIG_GLOBAL": os.devnull,
                "GIT_NO_LAZY_FETCH": "1",
                "GIT_TERMINAL_PROMPT": "0",
                "GIT_NO_REPLACE_OBJECTS": "1",
                "GIT_OPTIONAL_LOCKS": "0",
            }

            def native(kind, raw):
                return actor.git_native_object(root, env, kind, raw)

            yield native
            self.assertEqual(actor.read_role(actor.GIT, 256 * actor.MIB), before)
            self.assertEqual(list(root.iterdir()), [])

    def test_native_complete_tree_and_blob_reconstruction(self):
        rows, root, leaf_a, leaf_b, child = self.native_fixture()
        with self.native_git_fixture() as native:
            files, trees = actor.native_full_tree(rows, root, native)
            self.assertEqual(actor.native_object("blob", b"abc", native), leaf_a)
            self.assertEqual(actor.native_object("blob", b"def", native), leaf_b)
        self.assertEqual(files["a.cpp"], ("100644", leaf_a, 3))
        self.assertEqual(files["src/b.cpp"], ("100644", leaf_b, 3))
        self.assertEqual(trees["src"]["native"], child)
        self.assertEqual(trees[""]["native"], root)

    def test_native_wrong_root_child_or_absent_parent_refused(self):
        rows, root, leaf_a, _, child = self.native_fixture()
        for bad, claimed in (
            (rows, "a" * 40),
            (rows.replace(leaf_a.encode(), b"a" * 40), root),
            (rows.replace(child.encode(), b"a" * 40), root),
            (rows.replace(b"src/b.cpp", b"missing/b.cpp"), root),
            (rows + rows, root),
        ):
            with self.native_git_fixture() as native, self.assertRaises(ValueError):
                actor.native_full_tree(bad, claimed, native)

    def test_private_output_budget_and_symlink_refusal(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            reports, temp = root / "reports", root / "tmp"
            reports.mkdir()
            temp.mkdir()
            (reports / "one").write_bytes(b"abc")
            (temp / "two").write_bytes(b"defg")
            self.assertEqual(actor.private_analysis_usage(reports), (3, 1))
            self.assertEqual(actor.private_analysis_usage(temp), (4, 1))
            reserve = actor.ANALYSIS_COMMAND_RESERVE
            with mock.patch.object(
                actor.shutil, "disk_usage", return_value=SimpleNamespace(free=actor.ANALYSIS_DISK_FLOOR + reserve)
            ):
                self.assertEqual(actor.analysis_budget(reports, reserve, temp), (7, 2))
            with (
                mock.patch.object(
                    actor.shutil, "disk_usage", return_value=SimpleNamespace(free=actor.ANALYSIS_DISK_FLOOR - 1)
                ),
                self.assertRaises(ValueError),
            ):
                actor.analysis_budget(reports, 0, temp)
            (reports / "link").symlink_to(temp / "two")
            with self.assertRaises(ValueError):
                actor.private_analysis_usage(reports)

    def test_generated_encoder_roster_explicit(self):
        self.assertEqual(len(actor.GENERATED_SHA), 18)
        self.assertIn("Ppmd7Enc-flitz-r1.c", actor.GENERATED_SHA)
        self.assertNotIn("Ppmd7Enc.c", actor.GENERATED_SHA)
        self.assertTrue(all(len(item) == 64 for item in actor.GENERATED_SHA.values()))

    def test_exact_calibration_standard_import(self):
        name = "flitz_calibration_stock"
        body = b"calls = 1\n"
        pin = (len(body), hashlib.sha256(body).hexdigest())
        with tempfile.TemporaryDirectory() as work:
            ci = Path(work) / "tools" / "ci"
            ci.mkdir(parents=True)
            source = ci / "clang_zip_publisher_tools.py"
            source.write_bytes(body)
            with mock.patch.object(calibration, "STOCK", pin):
                try:
                    module = calibration.source_module(source, pin, name)
                    self.assertEqual(module.calls, 1)
                    self.assertIs(sys.modules[name], module)
                    self.assertEqual(module.__file__, str(source))
                    self.assertFalse((ci / "__pycache__").exists())
                    with self.assertRaises(ValueError):
                        calibration.source_module(source, pin, name)
                finally:
                    sys.modules.pop(name, None)
                with self.assertRaises(ValueError):
                    calibration.source_module(source, (pin[0], "0" * 64), name)
                cache = ci / "__pycache__"
                cache.mkdir()
                with self.assertRaises(ValueError):
                    calibration.source_module(source, pin, name)
                cache.rmdir()
                source.unlink()
                source.symlink_to(ci / "elsewhere.py")
                with self.assertRaises(ValueError):
                    calibration.source_module(source, pin, name)

    def test_exact_publisher_tuple_roster_and_measured_mismatch(self):
        expected = {
            calibration.LLVM[0]: calibration.LLVM[1:],
            calibration.LLVM_BUNDLE[0]: calibration.LLVM_BUNDLE[1:],
            calibration.GH[0]: calibration.GH[1:],
            "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz": (
                66999551,
                "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a",
            ),
        }
        self.assertEqual(publisher.EXACT, expected)
        self.assertEqual(len(expected), 4)
        self.assertTrue(
            all(
                type(size) is int and size > 0 and len(sha) == 64 and all(ch in "0123456789abcdef" for ch in sha)
                for size, sha in publisher.EXACT.values()
            )
        )
        url, size, sha = calibration.LLVM_BUNDLE
        self.assertEqual(sha, "ef3e55f5b900357a85d9bc39f62096d9079079573d32b7ae25dbfebbff7dae09")
        malformed = "ef3e55f5b900357a85d9bc39f62096d9079573d32b7ae25dbfebbff7dae09"
        with tempfile.TemporaryDirectory() as work:
            dest = Path(work).resolve(strict=True) / "bundle.jsonl"
            with (
                mock.patch.object(publisher.urllib.request, "build_opener") as opener,
                self.assertRaises(ValueError),
            ):
                publisher.download_with_retry(url, dest, size, malformed)
            opener.assert_not_called()
            self.assertFalse(dest.exists())

    def test_exact_gh_extract_closed_predicates(self):
        prefix = "gh_2.108.0_linux_amd64"
        elf = bytearray(64)
        elf[:6] = b"\x7fELF\x02\x01"
        elf[18:20] = (62).to_bytes(2, "little")
        notice = b"authored synthetic notice only\n"

        def archive(path, entries):
            with tarfile.open(path, "w:gz") as out:
                for name, body, mode in entries:
                    row = tarfile.TarInfo(name)
                    row.size = len(body)
                    row.mode = mode
                    out.addfile(row, io.BytesIO(body))

        good = [(prefix + "/bin/gh", bytes(elf), 0o755), (prefix + "/LICENSE", notice, 0o644)]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve(strict=True)
            selected = root / "good"
            selected.mkdir()
            source = root / "good.tar.gz"
            archive(source, good)
            actor_path, roles = calibration.extract_gh(publisher, source, selected)
            self.assertEqual(actor_path.read_bytes(), elf)
            self.assertEqual((selected / "gh-LICENSE").read_bytes(), notice)
            self.assertEqual(roles["gh"]["sha256"], hashlib.sha256(elf).hexdigest())
            self.assertEqual(calibration.CURRENT_GH_PREDICATE, "actor-elf")

            cases = (
                ("leading", [("/not-admitted", b"x", 0o644)], "archive-name-leading", "member-name"),
                ("duplicate", [*good, good[0]], "verifier-tar-role", "member-role"),
                ("mode", [(good[0][0], good[0][1], 0o4755), good[1]], "copy-mode", "member-copy"),
                ("missing", [good[0]], "verifier-role-census", "role-census"),
                ("elf", [(good[0][0], b"x" * 64, 0o755), good[1]], "verifier-elf64-x86", "actor-elf"),
            )
            for tag, rows, reason, predicate in cases:
                with self.subTest(tag=tag):
                    target = root / tag
                    target.mkdir()
                    candidate = root / (tag + ".tar.gz")
                    archive(candidate, rows)
                    with self.assertRaises(calibration.CalibrationHold) as held:
                        calibration.extract_gh(publisher, candidate, target)
                    marker = calibration.hold_marker("gh-extract", held.exception)
                    self.assertTrue(marker.endswith("reason=" + reason + " predicate=" + predicate))
                    self.assertNotIn(str(root), marker)

            for text, reason in (
                (None, "archive-name-type"),
                ("", "archive-name-extent"),
                ("p/../x", "archive-name-parent"),
                ("p/a:b", "archive-name-forbidden"),
            ):
                with self.subTest(reason=reason), self.assertRaises(publisher.PublisherArchiveHold) as held:
                    publisher.archive_name(text)
                self.assertEqual(held.exception.args, (reason,))
            for tag, data, size, mode, reason in (
                ("extent", b"x", -1, 0o644, "copy-extent"),
                ("read", b"", 1, 0o644, "copy-read"),
                ("tail", b"xx", 1, 0o644, "copy-tail"),
            ):
                with self.subTest(tag=tag), self.assertRaises(publisher.PublisherArchiveHold) as held:
                    publisher.copy_exact(io.BytesIO(data), root / ("direct-" + tag), size, mode)
                self.assertEqual(held.exception.args, (reason,))
            alias = root / "alias"
            alias.symlink_to(selected, target_is_directory=True)
            with self.assertRaises(publisher.PublisherArchiveHold) as held:
                publisher.copy_exact(io.BytesIO(b"x"), alias / "new", 1, 0o644)
            self.assertEqual(held.exception.args, ("copy-parent",))
            with (
                mock.patch.object(calibration.tarfile, "open", side_effect=ValueError("private synthetic detail")),
                self.assertRaises(ValueError) as held,
            ):
                calibration.extract_gh(publisher, source, selected)
            marker = calibration.hold_marker("gh-extract", held.exception)
            self.assertTrue(marker.endswith("reason=shape-or-stock-guard predicate=tar-open"))
            self.assertNotIn("private synthetic detail", marker)
            with (
                mock.patch.object(
                    publisher, "archive_name", side_effect=publisher.PublisherArchiveHold("private synthetic detail")
                ),
                self.assertRaises(calibration.CalibrationHold) as held,
            ):
                calibration.gh_stock_call(publisher, "member-name", prefix)
            self.assertNotIn("private synthetic detail", calibration.hold_marker("gh-extract", held.exception))
