"""Pure fixed-source loader controls; no file, network, or supplier access."""

import hashlib
import sys
import unittest
from unittest.mock import patch

from tools import flitz_private_held_source_loader as subject

NAME = "flitz_private_inert_wheel_stock"
RAW = b"VALUE = 7\n"


def pin(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


class FixedHeldSourceTests(unittest.TestCase):
    def tearDown(self):
        sys.modules.pop(NAME, None)

    def test_exact_held_standard_loader(self):
        module = subject.load_fixed_held_source(NAME, RAW, pin(RAW))
        self.assertEqual(module.VALUE, 7)
        self.assertTrue(module.__loader__.verified(module))
        self.assertIsNone(module.__spec__.origin)
        self.assertIs(module.__spec__.loader, module.__loader__)
        self.assertEqual(module.__loader__.requests, 1)
        self.assertFalse(hasattr(module, "__file__"))

    def test_one_source_and_no_alternative(self):
        loader = subject.ExactHeldSourceLoader(NAME, RAW, pin(RAW))
        with self.assertRaises(OSError):
            loader.path_stats(loader.path)
        self.assertEqual(loader.get_data(loader.path), RAW)
        with self.assertRaises(subject.HeldSourceError):
            loader.get_data(loader.path)
        self.assertTrue(loader.failed)

        for operation in (
            lambda value: value.get_data("/unexpected/cache.pyc"),
            lambda value: value.path_stats("/unexpected"),
            lambda value: value.set_data(value.path, b""),
            lambda value: value.source_to_code(b"other", value.path),
            lambda value: value.load_module(NAME),
        ):
            loader = subject.ExactHeldSourceLoader(NAME, RAW, pin(RAW))
            with self.assertRaises(subject.HeldSourceError):
                operation(loader)
            self.assertTrue(loader.failed)
            self.assertEqual(loader.requests, 0)
            with self.assertRaises(subject.HeldSourceError):
                loader.get_data(loader.path)

        loader = subject.ExactHeldSourceLoader(NAME, RAW, pin(RAW))
        self.assertIsNone(loader.get_resource_reader(NAME))

    def test_no_disk_fallback(self):
        base = subject.importlib.machinery.SourceFileLoader
        with (
            patch.object(base, "get_data", side_effect=AssertionError),
            patch.object(base, "path_stats", side_effect=AssertionError),
            patch.object(base, "set_data", side_effect=AssertionError),
        ):
            module = subject.load_fixed_held_source(NAME, RAW, pin(RAW))
        self.assertTrue(module.__loader__.verified(module))

    def test_wrong_role_digest_and_source_shape(self):
        invalid = (
            ("other", RAW, pin(RAW)),
            (NAME, RAW, (len(RAW), "0" * 64)),
            (NAME, RAW, (True, pin(RAW)[1])),
            (NAME, b"\r\n", pin(b"\r\n")),
            (NAME, b"VALUE=7", pin(b"VALUE=7")),
            (NAME, b"\xff\n", pin(b"\xff\n")),
        )
        for name, source, expected in invalid:
            with self.subTest(name=name, extent=len(source)), self.assertRaises(subject.HeldSourceError):
                subject.load_fixed_held_source(name, source, expected)
            self.assertNotIn(NAME, sys.modules)

    def test_duplicate_and_failed_import_not_admitted(self):
        invalid = b"VALUE =\n"
        with self.assertRaises(subject.HeldSourceError):
            subject.load_fixed_held_source(NAME, invalid, pin(invalid))
        self.assertNotIn(NAME, sys.modules)
        module = subject.load_fixed_held_source(NAME, RAW, pin(RAW))
        with self.assertRaises(subject.HeldSourceError):
            subject.load_fixed_held_source(NAME, RAW, pin(RAW))
        self.assertIs(sys.modules[NAME], module)

    def test_partial_definition_identity_failure(self):
        replaced = b"import sys\nsys.modules[__name__] = None\n"
        with self.assertRaises(subject.HeldSourceError):
            subject.load_fixed_held_source(NAME, replaced, pin(replaced))
        # The replacement is not ours to delete. The actor must terminate;
        # another attempt under the same name is also refused.
        self.assertIn(NAME, sys.modules)
        self.assertIsNone(sys.modules[NAME])
        with self.assertRaises(subject.HeldSourceError):
            subject.load_fixed_held_source(NAME, RAW, pin(RAW))
        self.assertIsNone(sys.modules[NAME])
        del sys.modules[NAME]

        mutated = b"__loader__.raw = b'changed'\n"
        with self.assertRaises(subject.HeldSourceError):
            subject.load_fixed_held_source(NAME, mutated, pin(mutated))
        self.assertNotIn(NAME, sys.modules)

    def test_metadata_repeat_refuses_change(self):
        module = subject.load_fixed_held_source(NAME, RAW, pin(RAW))
        loader = module.__loader__
        module.__spec__.origin = "/untrusted"
        self.assertFalse(loader.verified(module))
        module.__spec__.origin = None
        self.assertTrue(loader.verified(module))
        module.__package__ = "other"
        self.assertFalse(loader.verified(module))
        module.__package__ = ""
        self.assertTrue(loader.verified(module))


if __name__ == "__main__":
    unittest.main()
