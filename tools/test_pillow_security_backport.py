"""Offline contracts for exact source-only Pillow security overlay."""

from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from tools import pillow_security_backport as backport


class PillowSecurityBackportTests(unittest.TestCase):
    def test_exact_publisher_recipe_and_arithmetic_fixture(self):
        plan = backport.recipe()
        self.assertEqual(plan["upstreamVersion"], "13.0.0")
        self.assertEqual(plan["localVersion"], "13.0.0+flitzzip.security1")
        self.assertEqual(plan["fixCommit"], "f1d7ae17507a9131ee5f7599dd045a6ef4d40e08")
        self.assertEqual(plan["source"]["regularFiles"], 1728)
        self.assertEqual(plan["source"]["directories"], 54)
        self.assertEqual(plan["source"]["uncompressedBytes"], 73001167)
        license_path = backport.RECIPE.parent / "LICENSE.txt"
        self.assertEqual(
            backport.content_pin(license_path.read_bytes()), backport.expected_content_pin(plan["license"])
        )
        fixture = (backport.ROOT / "tools/research/pillow_backport_arithmetic.c").read_bytes()
        self.assertEqual(backport.content_pin(fixture), backport.expected_content_pin(plan["arithmeticFixture"]))
        self.assertEqual(set(backport.content_pin(fixture)), {"bytes", "sha256"})
        self.assertIn(b"INT32_MIN", fixture)
        self.assertIn(b"matrix_operations=131234", fixture)

    def test_unique_edit_preserves_every_other_byte(self):
        self.assertEqual(backport.apply_edit(b"prefix:old:suffix\n", b"old", b"new"), b"prefix:new:suffix\n")
        for body, old, new in (
            (b"nothing", b"old", b"new"),
            (b"old old", b"old", b"new"),
            (b"old new", b"old", b"new"),
            (b"old", b"", b"new"),
            (b"old", b"old", b""),
            (b"old", b"old", b"old"),
        ):
            with self.subTest(body=body, old=old, new=new), self.assertRaises(ValueError):
                backport.apply_edit(body, old, new)

    def test_exact_archive_namespace_and_refusals(self):
        self.assertEqual(backport.archive_name("pillow-13.0.0/src/_imagingmath.c"), "src/_imagingmath.c")
        for name in (
            "/pillow-13.0.0/src/a",
            "pillow-13.0.0/../a",
            "pillow-13.0.0//a",
            "pillow-13.0.0/./a",
            "pillow-13.0.0-other/src/a",
            "pillow-13.0.0/src/\0a",
        ):
            with self.subTest(name=name), self.assertRaises(ValueError):
                backport.archive_name(name)

    def test_wrong_archive_refused_without_writes(self):
        with self.assertRaises(ValueError):
            backport.source_overlay(b"not the admitted publisher archive", backport.recipe())

    def test_overlay_rejects_unadmitted_bodies_and_exclusive_write(self):
        plan = backport.recipe()
        roles = {row["path"]: b"authored test bytes" for row in plan["changes"]}
        roles["LICENSE"] = b"authored test notice"
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary).resolve() / "overlay"
            with self.assertRaises(ValueError):
                backport.write_overlay(output, roles, plan)
            self.assertFalse(output.exists())
            with self.assertRaises(ValueError):
                backport.write_overlay(output, {**roles, "../bad": b"bad"}, plan)
            self.assertFalse(output.exists())
            altered_plan = dict(plan, license=backport.content_pin(roles["LICENSE"]))
            with self.assertRaises(ValueError):
                backport.write_overlay(output, roles, altered_plan)
            self.assertFalse(output.exists())
            changed_git = dict(plan["license"], git="0" * 40)
            with self.assertRaises(ValueError):
                backport.write_overlay(output, roles, dict(plan, license=changed_git))
            self.assertFalse(output.exists())
            private = output.parent / "owned"
            backport.write_exclusive(private, b"authored test bytes")
            with self.assertRaises(FileExistsError):
                backport.write_exclusive(private, b"changed")
            self.assertEqual(private.read_bytes(), b"authored test bytes")


if __name__ == "__main__":
    unittest.main()
