"""Invented output-original and guard controls; no real SQLite or trace."""

import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import flitz_python_measured_existing as core
import flitz_python_static_analyzer as analyzer
import flitz_zip_hosted_measured_runtime as runtime


class MemoryControls(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="flitz-custody-memory-")
        self.addCleanup(self.temp.cleanup)
        self.base = Path(self.temp.name).resolve()
        self.output = self.base / "output"
        self.output.mkdir(mode=0o700)
        chain = analyzer.ancestors(self.output)
        self.original = (analyzer.directory(self.output, False, original_ancestors=chain), chain)

    def test_original_empty_positive(self):
        self.assertTrue(core.original_output_empty(analyzer, self.output, self.original))

    def test_original_output_nonempty_refused(self):
        (self.output / "foreign").touch()
        with self.assertRaises(ValueError):
            core.original_output_empty(analyzer, self.output, self.original)

    def test_original_output_replacement_refused(self):
        self.output.rmdir()
        self.output.mkdir(mode=0o700)
        with self.assertRaises(ValueError):
            core.original_output_empty(analyzer, self.output, self.original)

    def test_original_output_malformed_before_directory_contact(self):
        with mock.patch.object(analyzer, "directory", side_effect=AssertionError) as call:
            with self.assertRaises(core.MeasureHold):
                core.original_output_empty(analyzer, self.output, (True, self.original[1]))
            call.assert_not_called()

    def test_memory_require_empty_marks_unknown(self):
        memory = object.__new__(core.MemoryCustody)
        memory.output = self.output
        memory.output_original = self.original
        memory.output_analyser = analyzer
        memory.never_path = self.output / ".never-created-profile"
        memory.denied = 0
        memory.unknown = False
        self.assertTrue(memory.require_empty())
        (self.output / "foreign").touch()
        with self.assertRaises(core.MeasureUnknown):
            memory.require_empty()
        self.assertTrue(memory.unknown)
        self.assertEqual(memory.denied, 1)

    def test_memory_scalar_joins_before_reporting(self):
        memory = SimpleNamespace(
            require_empty=mock.Mock(return_value=True),
            used={"a"},
            opens=1,
            handles=1,
            retired=1,
            denied=0,
            active=None,
            pending=None,
        )
        self.assertEqual(
            runtime.memory_scalar(memory),
            {
                "registered": 1,
                "opens": 1,
                "handles": 1,
                "retired": 1,
                "denied": 0,
                "active": False,
                "pending": False,
                "disk_profile": False,
            },
        )
        memory.require_empty.assert_called_once_with()

    @staticmethod
    def guard_memory(**changes):
        values = {"unknown": False, "active": None, "pending": None, "db": None, "handle": None}
        values.update(changes)
        return SimpleNamespace(**values)

    @staticmethod
    def fail(exception):
        raise exception

    def test_guard_known_failure_no_unknown(self):
        with (
            mock.patch.object(runtime, "no_trace", return_value=True),
            mock.patch.object(runtime, "hard_unknown", side_effect=AssertionError) as call,
        ):
            with self.assertRaises(core.MeasureHold):
                runtime.guarded(core, lambda: self.fail(core.MeasureHold()), self.guard_memory(), [None])
            call.assert_not_called()

    def test_guard_unknown_exception_no_successor(self):
        with mock.patch.object(runtime, "hard_unknown", side_effect=SystemExit(79)) as call:
            with self.assertRaises(SystemExit) as failure:
                runtime.guarded(core, lambda: self.fail(core.MeasureUnknown()), self.guard_memory(), [None])
            self.assertEqual(failure.exception.code, 79)
            call.assert_called_once_with()

    def test_guard_active_memory_no_successor(self):
        with mock.patch.object(runtime, "hard_unknown", side_effect=SystemExit(79)) as call:
            with self.assertRaises(SystemExit):
                runtime.guarded(core, lambda: self.fail(ValueError()), self.guard_memory(active=object()), [None])
            call.assert_called_once_with()

    def test_guard_unclosed_trace_no_successor(self):
        trace = SimpleNamespace(phase="RUNNING")
        with mock.patch.object(runtime, "hard_unknown", side_effect=SystemExit(79)) as call:
            with self.assertRaises(SystemExit):
                runtime.guarded(core, lambda: self.fail(ValueError()), self.guard_memory(), [trace])
            call.assert_called_once_with()
