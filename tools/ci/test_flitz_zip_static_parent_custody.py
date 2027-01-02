"""Invented bounded work/stage/control custody; no real Git command or child."""

import os
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import flitz_zip_hosted_measured_parent as parent


class ParentCustody(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="flitz-custody-parent-")
        self.addCleanup(self.temp.cleanup)
        self.base = Path(self.temp.name).resolve()
        self.workspace = self.base / "workspace"
        self.workspace.mkdir(mode=0o700)
        self.work_path = self.base / "work"
        self.work_path.mkdir(mode=0o700)
        self.git_path = self.work_path / "git-control"
        self.git_path.mkdir(mode=0o700)
        self.capture_path = self.work_path / "capture-control"
        self.capture_path.mkdir(mode=0o700)
        for label in parent.CHILD_ROUTE_LABELS:
            (self.capture_path / label).mkdir(mode=0o700)
        self.work = parent.WorkDirectory(
            self.work_path,
            parent.stamp(self.work_path.lstat()),
            parent.parent_ancestors(self.work_path),
            "zip-2d82449c5f3318d7fae4",
        )
        self.caps = []
        self.addCleanup(self.close_caps)
        self.frozen = []
        self.addCleanup(self.thaw)
        self.commands = []

    def thaw(self):
        for path in self.frozen:
            path.chmod(0o700)

    def close_caps(self):
        for _, fd, _ in self.caps:
            if fd is not None:
                os.close(fd)

    def stage(self):
        path = self.work_path / "wheel"
        self.work.begin_birth("wheel")
        path.mkdir(mode=0o700)
        self.work.accept_birth("wheel")
        return parent.StageDirectory(path, self.work)

    @staticmethod
    def exclusive(path, body):
        with path.open("xb") as stream:
            stream.write(body)
            os.fchmod(stream.fileno(), 0o400)

    def git_control(self):
        ref = (parent.parent_ancestors(self.workspace), parent.stamp(self.workspace.lstat()))
        return parent.GitControlDirectory(self.git_path, self.work, ref)

    def fake_git(self, workspace, directory, name, args):
        self.assertEqual(workspace, self.workspace)
        self.assertEqual(directory, self.git_path)
        self.commands.append((name, args))
        for suffix in ("-stdout", "-stderr"):
            with (directory / (name + suffix)).open("xb") as stream:
                os.fchmod(stream.fileno(), 0o600)
        return b"fake-output"

    def capture_control(self):
        fixed = (self.capture_path, parent.stamp(self.capture_path.lstat()))
        return parent.CaptureDirectory(self.capture_path / parent.CHILD_ROUTE_LABELS[0], self.work, fixed)

    def capture_pair(self, control):
        self.caps.append(control.birth("stdout", self.caps))
        self.caps.append(control.birth("stderr", self.caps))
        control.ready(self.caps)

    def test_work_birth_exact_order(self):
        for name in ("wheel", "neutral", parent.CHILD_ROUTE_LABELS[1]):
            self.work.begin_birth(name)
            (self.work_path / name).mkdir(mode=0o700)
            self.work.accept_birth(name)
        self.assertEqual(self.work.completed, 3)
        self.assertEqual(self.work.join()[-1][1], self.work.mark)

        cli = self.base / "cli-work"
        cli.mkdir(mode=0o700)
        for name in ("git-control", "capture-control"):
            (cli / name).mkdir(mode=0o700)
        owned = parent.WorkDirectory(
            cli, parent.stamp(cli.lstat()), parent.parent_ancestors(cli), "zip-13dd57dd5b84c81f2663"
        )
        for name in ("wheel", "neutral"):
            owned.begin_birth(name)
            (cli / name).mkdir(mode=0o700)
            owned.accept_birth(name)
        with self.assertRaises(ValueError):
            owned.begin_birth("zip-2d82449c5f3318d7fae4")
        self.assertEqual(owned.completed, 2)
        self.assertIsNone(owned.pending)
        name = "zip-13dd57dd5b84c81f2663"
        owned.begin_birth(name)
        (cli / name).mkdir(mode=0o700)
        owned.accept_birth(name)
        self.assertEqual(owned.completed, 3)
        self.assertEqual(owned.join()[-1][1], owned.mark)

    def test_work_out_of_order_before_mutation(self):
        with self.assertRaises(ValueError):
            self.work.begin_birth("neutral")
        self.assertIsNone(self.work.pending)
        self.assertEqual(self.work.completed, 0)
        self.assertFalse((self.work_path / "neutral").exists())

    def test_work_foreign_birth_refused(self):
        self.work.begin_birth("wheel")
        (self.work_path / "wheel").mkdir(mode=0o700)
        (self.work_path / "foreign").mkdir(mode=0o700)
        with self.assertRaises(ValueError):
            self.work.accept_birth("wheel")
        self.assertEqual(self.work.pending, "wheel")
        self.assertEqual(self.work.completed, 0)

    def test_stage_nested_write_and_freeze(self):
        stage = self.stage()
        child = stage.path / "source"
        stage.mkdir(child)
        prod = SimpleNamespace(tool=SimpleNamespace(exclusive=self.exclusive))
        leaf = child / "item.py"
        stage.write(prod, leaf, b"invented")
        self.frozen.append(child)
        stage.freeze(child)
        stage.finish()
        self.assertEqual(leaf.read_bytes(), b"invented")
        self.assertEqual(stage.files[leaf], parent.stamp(leaf.lstat()))
        self.assertEqual(stage.dirs[child][2] & 0o777, 0o500)

    def test_stage_duplicate_write_before_writer(self):
        stage = self.stage()
        writer = mock.Mock(side_effect=self.exclusive)
        prod = SimpleNamespace(tool=SimpleNamespace(exclusive=writer))
        leaf = stage.path / "item.py"
        stage.write(prod, leaf, b"a")
        with self.assertRaises(ValueError):
            stage.write(prod, leaf, b"b")
        self.assertEqual(writer.call_count, 1)
        self.assertEqual(leaf.read_bytes(), b"a")

    def test_stage_extra_birth_refused(self):
        stage = self.stage()
        (stage.path / "foreign").mkdir(mode=0o700)
        with self.assertRaises(ValueError):
            stage.finish()

    def test_stage_replaced_leaf_refused(self):
        stage = self.stage()
        leaf = stage.path / "item.py"
        stage.write(SimpleNamespace(tool=SimpleNamespace(exclusive=self.exclusive)), leaf, b"a")
        leaf.unlink()
        self.exclusive(leaf, b"a")
        with self.assertRaises(ValueError):
            stage.finish()

    def test_git_exact_seven_rounds_and_no_eighth(self):
        control = self.git_control()
        prod = SimpleNamespace(git=self.fake_git)
        head = "1" * 40
        kinds = ("head", "format", "status", "tree", "native", "parent")
        for index in range(7):
            label = "measured-current" if index == 0 else f"rejoin-{index}"
            for kind in kinds:
                self.assertEqual(control.command(prod, self.workspace, label, head, kind), b"fake-output")
        self.assertEqual((control.round, control.step, len(control.files), len(self.commands)), (7, 0, 84, 42))
        self.assertEqual(self.commands[5][0], "measured-parent")
        self.assertEqual(self.commands[-1][0], "rejoin-6-parent")
        with self.assertRaises(ValueError):
            control.command(prod, self.workspace, "rejoin-7", head, "head")
        self.assertEqual(len(self.commands), 42)

    def test_git_wrong_kind_before_callback(self):
        control = self.git_control()
        prod = SimpleNamespace(git=mock.Mock(side_effect=AssertionError))
        with self.assertRaises(ValueError):
            control.command(prod, self.workspace, "measured-current", "1" * 40, "tree")
        prod.git.assert_not_called()

    def test_git_replaced_capture_before_next_callback(self):
        control = self.git_control()
        prod = SimpleNamespace(git=self.fake_git)
        control.command(prod, self.workspace, "measured-current", "1" * 40, "head")
        victim = self.git_path / "measured-current-head-stdout"
        victim.unlink()
        victim.touch(mode=0o600)
        with self.assertRaises(ValueError):
            control.command(prod, self.workspace, "measured-current", "1" * 40, "format")
        self.assertEqual(len(self.commands), 1)

    def test_capture_exact_pair_closure(self):
        control = self.capture_control()
        self.capture_pair(control)
        os.write(self.caps[0][1], b"one")
        os.write(self.caps[1][1], b"two")
        raw, receipt = parent.captures_close(self.caps, control)
        self.assertEqual(raw, [b"one", b"two"])
        self.assertEqual([row["pin4"] for row in receipt], [parent.pin(b"one"), parent.pin(b"two")])
        self.assertEqual([row[1] for row in self.caps], [None, None])

    def test_capture_stderr_first_no_birth(self):
        control = self.capture_control()
        with mock.patch.object(os, "open", side_effect=AssertionError) as call:
            with self.assertRaises(ValueError):
                control.birth("stderr", self.caps)
            call.assert_not_called()

    def test_capture_second_extent_refused_before_any_body(self):
        control = self.capture_control()
        self.capture_pair(control)
        os.write(self.caps[0][1], b"one")
        os.ftruncate(self.caps[1][1], 1024 * 1024 + 1)
        with mock.patch.object(os, "pread", side_effect=AssertionError("unexpected body")) as call:
            with self.assertRaises(ValueError):
                parent.captures_close(self.caps, control)
            call.assert_not_called()

    def test_capture_replaced_name_refused_before_body(self):
        control = self.capture_control()
        self.capture_pair(control)
        victim = self.caps[1][0]
        victim.unlink()
        self.exclusive(victim, b"")
        with mock.patch.object(os, "pread", side_effect=AssertionError("unexpected body")) as call:
            with self.assertRaises(ValueError):
                parent.captures_close(self.caps, control)
            call.assert_not_called()
