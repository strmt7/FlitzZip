"""Pure authored controls for the prospective Crawl4AI 0.9.7 source qualification."""

import hashlib
import io
import tarfile
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from tools import crawl4ai_097_qualification as candidate


def fixture_tar(names):
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode="w:gz") as archive:
        for name, kind in names:
            item = tarfile.TarInfo(name)
            item.type = kind
            body = b"fixture" if kind == tarfile.REGTYPE else b""
            item.size = len(body)
            archive.addfile(item, io.BytesIO(body))
    return out.getvalue()


class Crawl097QualificationTests(unittest.TestCase):
    def test_exact_frozen_recipe_and_digests(self):
        data = candidate.recipe()
        self.assertEqual(data["upstream_version"], "0.9.7")
        self.assertEqual(data["version"], "0.9.7+flitzzip.portable3")
        self.assertEqual(data["source_bytes"], candidate.PUBLISHER[0])
        for changed in (
            {"source_bytes": candidate.PUBLISHER[0] + 1},
            {"source_url": "https://example.invalid/source.tar.gz"},
            {"version": "0.9.7"},
        ):
            with (
                self.subTest(changed=changed),
                patch.object(candidate.packaging, "read_recipe", return_value=data | changed),
                self.assertRaises(ValueError),
            ):
                candidate.recipe()

    def test_exact_external_input_and_bad_digest(self):
        with tempfile.TemporaryDirectory() as owned:
            path = Path(owned) / "fixture"
            body = b"fixture"
            path.write_bytes(body)
            good = (len(body), hashlib.sha256(body).hexdigest())
            self.assertEqual(candidate.stable_exact(path, good), body)
            for pin in ((len(body) + 1, good[1]), (len(body), "0" * 64)):
                with self.subTest(pin=pin), self.assertRaises(ValueError):
                    candidate.stable_exact(path, pin)

    def test_extraction_rejects_all_names_before_writing(self):
        root = "crawl4ai-0.9.7/"
        for names in (
            [(root + "safe", tarfile.REGTYPE), (root + "../unsafe", tarfile.REGTYPE)],
            [(root + "safe", tarfile.REGTYPE), (root + "safe", tarfile.REGTYPE)],
            [(root + "safe", tarfile.REGTYPE), (root + "SAFE", tarfile.REGTYPE)],
            [(root + "safe", tarfile.REGTYPE), (root + "alias", tarfile.SYMTYPE)],
            [(root + "safe", tarfile.REGTYPE), (root + "safe/child", tarfile.REGTYPE)],
            [(root + "bad.", tarfile.REGTYPE)],
            [("outside/file", tarfile.REGTYPE)],
        ):
            with tempfile.TemporaryDirectory() as owned:
                output = Path(owned) / "source"
                with self.subTest(names=names), self.assertRaises(ValueError):
                    candidate.extract_source(fixture_tar(names), output)
                self.assertFalse(output.exists())
        with tempfile.TemporaryDirectory() as owned:
            output = Path(owned) / "source"
            candidate.extract_source(fixture_tar([(root + "safe", tarfile.REGTYPE)]), output)
            self.assertEqual((output / "safe").read_bytes(), b"fixture")

    def test_version_refuses_changed_upstream(self):
        self.assertEqual(
            candidate.patched_version('__version__ = "0.9.7"', "0.9.7+flitzzip.portable3"),
            '__version__ = "0.9.7+flitzzip.portable3"',
        )
        for original in ('__version__ = "0.9.8"', '__version__ = "0.9.7"\n__version__ = "0.9.7"'):
            with self.subTest(original=original), self.assertRaises(ValueError):
                candidate.patched_version(original, "0.9.7+flitzzip.portable3")

    def test_portable_opener_refuses_unknown_source(self):
        with self.assertRaisesRegex(ValueError, "requires renewed review"):
            candidate.patched_strategy("unrelated source")


if __name__ == "__main__":
    unittest.main()
