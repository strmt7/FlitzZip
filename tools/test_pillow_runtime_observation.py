"""Offline contracts for the value-free Pillow private runtime diagnostic."""

import ast
import json
import unittest
from pathlib import Path
from unittest.mock import patch

from tools import pillow_security_wheel_qualification as actor


def fixture(predicate="integer-mod", index=9, rc=1, *, stdout=None, stderr=b"private diagnostic\n"):
    if stdout is None:
        stdout = f"PILLOW_CANDIDATE_RUNTIME_HOLD predicate={predicate} index={index}\n".encode("ascii")
    terminal = (
        f"PILLOW_SECURITY_WHEEL_CHILD_HOLD phase=candidate-runtime rc={rc} "
        f"stdout_bytes={len(stdout)} stderr_bytes={len(stderr)}\n"
    ).encode("ascii")
    receipt = {
        "label": "candidate-runtime",
        "rc": rc,
        "stdout": actor.pin(stdout),
        "stderr": actor.pin(stderr),
    }
    receipt_raw = (json.dumps(receipt, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()
    return terminal, stdout, stderr, receipt_raw


class RuntimeObservationTest(unittest.TestCase):
    def test_exact_closed_roles(self):
        for roles, first, last in (
            (actor.RUNTIME_ZERO, 0, 0),
            ({"module-missing", "feature-missing"}, 1, 6),
            ({"codec-missing"}, 1, 4),
            ({"version-query"}, 1, 16),
            ({"dependency-version"}, 1, 8),
            (actor.RUNTIME_INTEGER, 1, 9),
            (actor.RUNTIME_CODEC - {"codec-lossless"}, 1, 6),
            ({"codec-lossless"}, 1, 4),
        ):
            for predicate in sorted(roles):
                for index in {first, last}:
                    with self.subTest(predicate=predicate, index=index):
                        data = fixture(predicate, index)
                        self.assertEqual(
                            actor.runtime_failure_observation(*data),
                            (predicate, index, 1, len(data[1]), len(data[2])),
                        )

    def test_out_of_scope_markers(self):
        for predicate, index in (
            ("import-image", 1),
            ("module-missing", 0),
            ("module-missing", 7),
            ("codec-missing", 5),
            ("feature-missing", 7),
            ("feature-extra", 1),
            ("version-query", 0),
            ("version-query", 17),
            ("dependency-version", 9),
            ("integer-div", 0),
            ("integer-mod", 10),
            ("codec-open", 0),
            ("codec-format", 7),
            ("codec-lossless", 5),
            ("unknown", 0),
        ):
            with self.subTest(predicate=predicate, index=index):
                data = fixture(predicate, index)
                self.assertEqual(
                    actor.runtime_failure_observation(*data),
                    ("unassessed", 0, 1, len(data[1]), len(data[2])),
                )
        for stdout in (
            b"",
            b"arbitrary\n",
            b"PILLOW_CANDIDATE_RUNTIME_HOLD predicate=integer-mod index=09\n",
            b"PILLOW_CANDIDATE_RUNTIME_HOLD predicate=integer-mod index=9\r\n",
            b"PILLOW_CANDIDATE_RUNTIME_HOLD predicate=integer-mod index=9\nextra\n",
            b"PILLOW_CANDIDATE_RUNTIME_HOLD predicate=integer-mod index=9\n" * 2,
        ):
            with self.subTest(stdout_bytes=len(stdout)):
                data = fixture(stdout=stdout)
                self.assertEqual(
                    actor.runtime_failure_observation(*data),
                    ("unassessed", 0, 1, len(data[1]), len(data[2])),
                )

    def test_terminal_and_receipt_join(self):
        terminal, stdout, stderr, receipt = fixture()
        observed = actor.runtime_failure_observation(terminal, stdout, stderr, receipt)
        self.assertEqual(observed, ("integer-mod", 9, 1, len(stdout), len(stderr)))
        for bad in (
            (terminal + terminal, stdout, stderr, receipt),
            (
                terminal + b"PILLOW_SECURITY_WHEEL_CHILD_HOLD phase=candidate-runtime malformed\n",
                stdout,
                stderr,
                receipt,
            ),
            (terminal.replace(b"rc=1", b"rc=001"), stdout, stderr, receipt),
            (terminal[:-1], stdout, stderr, receipt),
            (terminal.replace(b"rc=1", b"rc=2"), stdout, stderr, receipt),
            (terminal.replace(b"candidate-runtime", b"candidate-install"), stdout, stderr, receipt),
            (terminal, stdout, b"private diagnostic!", receipt),
            (terminal, stdout, stderr, receipt[:-1]),
            (terminal, stdout, stderr, receipt.replace(b'"rc":1', b'"rc":1,"rc":1')),
            (terminal, stdout, stderr, receipt.replace(b"candidate-runtime", b"candidate-install")),
        ):
            self.assertIsNone(actor.runtime_failure_observation(*bad))
        self.assertIsNone(actor.runtime_failure_observation(*fixture(rc=0)))
        self.assertIsNone(actor.runtime_failure_observation(*fixture(rc=256)))
        for rc in (-11, -255, 2, 255):
            data = fixture(rc=rc)
            self.assertEqual(
                actor.runtime_failure_observation(*data),
                ("unassessed", 0, rc, len(data[1]), len(data[2])),
            )

    def test_stream_caps(self):
        data = fixture()
        with patch.object(actor, "LOG_CAP", len(data[0]) - 1):
            self.assertIsNone(actor.runtime_failure_observation(*data))
        with patch.object(actor, "RUNTIME_STREAM_CAP", len(data[1]) - 1):
            self.assertIsNone(actor.runtime_failure_observation(*data))
        self.assertIsNone(actor.runtime_failure_observation(*data[:3], b"x" * 4097))

    def test_only_fixed_tuple_leaves_private(self):
        raw = fixture("dependency-version", 8, stderr=b"private arbitrary byte: \xff\x00")
        self.assertEqual(
            actor.runtime_failure_observation(*raw),
            ("dependency-version", 8, 1, len(raw[1]), len(raw[2])),
        )

    def test_runtime_program_predicate_roster(self):
        # Parse authored source without importing the Linux-only build actor or
        # any Pillow code. The actual candidate runtime remains a hosted gate.
        source = Path(__file__).with_name("pillow_security_wheel_build.py").read_text(encoding="utf-8")
        assignments = [
            node
            for node in ast.parse(source).body
            if isinstance(node, ast.Assign)
            and any(isinstance(target, ast.Name) and target.id == "RUNTIME_PROGRAM" for target in node.targets)
        ]
        self.assertEqual(len(assignments), 1)
        value = assignments[0].value
        self.assertIsInstance(value, ast.Constant)
        self.assertIsInstance(value.value, str)
        program = ast.parse(value.value)
        predicates = {
            node.value.value
            for node in ast.walk(program)
            if isinstance(node, ast.Assign)
            and any(isinstance(target, ast.Name) and target.id == "predicate" for target in node.targets)
            and isinstance(node.value, ast.Constant)
            and isinstance(node.value.value, str)
        }
        self.assertEqual(
            predicates,
            actor.RUNTIME_ZERO
            | actor.RUNTIME_INTEGER
            | actor.RUNTIME_CODEC
            | set(actor.RUNTIME_ROSTER_MISSING)
            | {"version-query", "dependency-version"},
        )
        self.assertEqual(sum(isinstance(node, ast.Assert) for node in ast.walk(program)), 15)
        self.assertEqual(sum(isinstance(node, ast.Raise) for node in ast.walk(program)), 1)


if __name__ == "__main__":
    unittest.main()
