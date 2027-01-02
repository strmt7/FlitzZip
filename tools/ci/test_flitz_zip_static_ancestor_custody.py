"""Invented local-only analyzer source/ancestor custody controls."""

import hashlib
import os
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import flitz_python_static_analyzer as analyzer


class AncestorCustody(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="flitz-custody-analyzer-")
        self.addCleanup(self.temp.cleanup)
        self.outer = Path(self.temp.name).resolve()
        self.root = self.outer / "source"
        self.root.mkdir(mode=0o700)
        self.child = self.root / "nested"
        self.child.mkdir(mode=0o700)
        self.file = self.child / "item.py"
        self.raw = b"answer = 7\n"
        self.file.write_bytes(self.raw)
        self.file.chmod(0o400)
        self.child.chmod(0o500)
        self.root.chmod(0o500)
        self.addCleanup(self.unlock)
        self.patch = mock.patch.object(analyzer, "ROOT", self.root)
        self.patch.start()
        self.addCleanup(self.patch.stop)
        self.name = "nested/item.py"
        self.inventory = {
            self.name: {
                "bytes": len(self.raw),
                "sha256": hashlib.sha256(self.raw).hexdigest(),
                "pin4": analyzer.blob_pin(self.raw),
                "physical_lines": 1,
                "class": "maintained",
            }
        }

    def unlock(self):
        self.root.chmod(0o700)
        self.child.chmod(0o700)

    def test_exact_nested_snapshot_and_held_body(self):
        original = analyzer.source_check(self.inventory)
        self.assertEqual(set(original[2]), {self.root, self.child})
        got = analyzer.source_held(self.name, self.inventory[self.name], original)
        self.assertEqual(got, (self.inventory[self.name]["sha256"], self.raw, original[1][self.name]))
        self.assertEqual(analyzer.source_check(self.inventory, original), original)

    def test_replaced_leaf_refused_before_open(self):
        original = analyzer.source_check(self.inventory)
        self.child.chmod(0o700)
        self.file.unlink()
        self.file.write_bytes(self.raw)
        self.file.chmod(0o400)
        self.child.chmod(0o500)
        with mock.patch.object(os, "open", side_effect=AssertionError("unexpected body open")) as call:
            with self.assertRaises(ValueError):
                analyzer.source_held(self.name, self.inventory[self.name], original)
            call.assert_not_called()

    def test_original_outer_change_precedes_deeper_contact(self):
        original = analyzer.source_check(self.inventory)
        self.outer.chmod(0o755)
        actual = Path.lstat
        seen = []

        def observe(path):
            seen.append(path)
            return actual(path)

        with mock.patch.object(Path, "lstat", autospec=True, side_effect=observe):
            with self.assertRaises(ValueError):
                analyzer.source_check(self.inventory, original)
        self.assertIn(self.outer, seen)
        self.assertNotIn(self.root, seen)
        self.assertNotIn(self.child, seen)
        self.assertNotIn(self.file, seen)

    def test_original_bad_leaf_mark_precedes_open(self):
        original = analyzer.source_check(self.inventory)
        bad = list(original[1][self.name])
        bad[0] = True
        with mock.patch.object(Path, "lstat", side_effect=AssertionError("unexpected contact")) as call:
            with self.assertRaises(ValueError):
                analyzer.held(self.file, len(self.raw), None, original=tuple(bad))
            call.assert_not_called()

    def test_mutable_snapshot_refused_before_contact(self):
        original = analyzer.source_check(self.inventory)
        bad = (original[0], dict(original[1]), original[2], original[3])
        with mock.patch.object(Path, "lstat", side_effect=AssertionError("unexpected contact")) as call:
            with self.assertRaises(ValueError):
                analyzer.source_check(self.inventory, bad)
            call.assert_not_called()

    def test_extra_member_refused(self):
        self.child.chmod(0o700)
        extra = self.child / "foreign.py"
        extra.write_bytes(self.raw)
        extra.chmod(0o400)
        self.child.chmod(0o500)
        with self.assertRaises(ValueError):
            analyzer.source_check(self.inventory)

    def test_symlink_leaf_refused(self):
        self.child.chmod(0o700)
        self.file.unlink()
        target = self.outer / "target.py"
        target.write_bytes(self.raw)
        self.file.symlink_to(target)
        self.child.chmod(0o500)
        with self.assertRaises(ValueError):
            analyzer.source_check(self.inventory)

    def test_hardlinked_leaf_refused(self):
        os.link(self.file, self.outer / "alias.py")
        with self.assertRaises(ValueError):
            analyzer.source_check(self.inventory)

    def test_wrong_physical_line_count_refused(self):
        self.inventory[self.name]["physical_lines"] = 2
        with self.assertRaises(ValueError):
            analyzer.source_check(self.inventory)

    def test_wrong_blob_pin_refused(self):
        self.inventory[self.name]["pin4"] = analyzer.blob_pin(b"answer = 8\n")
        with self.assertRaises(ValueError):
            analyzer.source_check(self.inventory)
