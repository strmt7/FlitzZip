from __future__ import annotations

import copy
import unittest

from flitz_python_coverage_projection import Hold, canonical_wire, project


class ProjectionContract(unittest.TestCase):
    def setUp(self):
        self.inv = {
            "schema": "flitz-python-source-universe-v1",
            "repo": "FlitzFS",
            "head": "a" * 40,
            "run": 42,
            "attempt": 1,
            "job": "python-whole-linux",
            "files": [
                {
                    "path": "tools/a.py",
                    "sha256": "1" * 64,
                    "physical_lines": 5,
                    "reviewed_exclusions": [
                        {"line": 5, "reason": "type-only", "evidence": "fixture static type-only statement"}
                    ],
                },
                {"path": "tools/b.py", "sha256": "2" * 64, "physical_lines": 3, "reviewed_exclusions": []},
                {"path": "tools/empty.py", "sha256": "3" * 64, "physical_lines": 1, "reviewed_exclusions": []},
            ],
        }
        self.obs = {
            "schema": "flitz-python-coverage-observed-v1",
            "repo": "FlitzFS",
            "head": "a" * 40,
            "run": 42,
            "attempt": 1,
            "job": "python-whole-linux",
            "coverage_version": "7.18.1",
            "branch": True,
            "files": [
                {
                    "path": "tools/a.py",
                    "sha256": "1" * 64,
                    "statements": [1, 2, 4],
                    "missing": [2],
                    "excluded": [5],
                    "trace": [1, 3, 4, 5],
                    "branch_total": 4,
                    "branch_hit": 1,
                    "branch_missing": 3,
                },
                {
                    "path": "tools/b.py",
                    "sha256": "2" * 64,
                    "statements": [1, 3],
                    "missing": [1, 3],
                    "excluded": [],
                    "trace": [],
                    "branch_total": 2,
                    "branch_hit": 0,
                    "branch_missing": 2,
                },
                {
                    "path": "tools/empty.py",
                    "sha256": "3" * 64,
                    "statements": [],
                    "missing": [],
                    "excluded": [],
                    "trace": [],
                    "branch_total": 0,
                    "branch_hit": 0,
                    "branch_missing": 0,
                },
            ],
        }

    def run_projection(self, inv=None, obs=None):
        return project(
            canonical_wire(self.inv if inv is None else inv), canonical_wire(self.obs if obs is None else obs)
        )

    def test_complete_zero_execution_and_exclusions_are_not_hidden(self):
        output, receipt = self.run_projection()
        self.assertEqual(
            output,
            b"SF:tools/a.py\nDA:1,1\nDA:2,0\nDA:4,1\nLF:3\nLH:2\nend_of_record\n"
            b"SF:tools/b.py\nDA:1,0\nDA:3,0\nLF:2\nLH:0\nend_of_record\n",
        )
        self.assertEqual((receipt["lines"], receipt["hits"], receipt["excluded_lines"]), (5, 2, 1))
        self.assertEqual((receipt["python_branches"], receipt["python_branches_hit"]), (6, 1))
        self.assertTrue(receipt["files"]["tools/b.py"]["unexecuted"])
        self.assertTrue(receipt["files"]["tools/empty.py"]["no_executable_statements"])
        self.assertEqual(receipt["files"]["tools/a.py"]["excluded"], self.inv["files"][0]["reviewed_exclusions"])

    def test_omission_duplicate_and_unknown_cannot_shrink_denominator(self):
        for mutate in (
            lambda a: a["files"].pop(),
            lambda a: a["files"].__setitem__(1, copy.deepcopy(a["files"][0])),
            lambda a: a["files"][1].__setitem__("path", "tools/untracked.py"),
        ):
            with self.subTest(mutate=mutate):
                x = copy.deepcopy(self.obs)
                mutate(x)
                with self.assertRaises(Hold):
                    self.run_projection(obs=x)

    def test_identity_failures(self):
        for key, value in (
            ("head", "b" * 40),
            ("repo", "FlitzZip"),
            ("coverage_version", "7.18.0"),
            ("branch", False),
            ("run", 43),
            ("run", True),
            ("attempt", 2),
            ("job", "other-job"),
        ):
            with self.subTest(key=key):
                x = copy.deepcopy(self.obs)
                x[key] = value
                with self.assertRaises(Hold):
                    self.run_projection(obs=x)
        x = copy.deepcopy(self.obs)
        x["files"][0]["sha256"] = "0" * 64
        with self.assertRaises(Hold):
            self.run_projection(obs=x)

    def test_invalid_line_sets_and_branch_partitions(self):
        for key, value in (
            ("missing", [3]),
            ("excluded", [2]),
            ("trace", [1, 2, 4]),
            ("statements", [1, 1]),
            ("statements", [2, 1]),
            ("statements", [True]),
            ("trace", [6]),
            ("branch_hit", 3),
            ("branch_missing", True),
            ("branch_total", -1),
        ):
            with self.subTest(key=key, value=value):
                x = copy.deepcopy(self.obs)
                x["files"][0][key] = value
                with self.assertRaises(Hold):
                    self.run_projection(obs=x)

    def test_pyw_case_retained_and_branches_require_executed_statements(self):
        x = copy.deepcopy(self.inv)
        y = copy.deepcopy(self.obs)
        x["files"][2]["path"] = y["files"][2]["path"] = "tools/empty.PyW"
        _, receipt = self.run_projection(inv=x, obs=y)
        self.assertIn("tools/empty.PyW", receipt["files"])
        for index, total, hits, misses in ((1, 2, 1, 1), (2, 1, 0, 1)):
            z = copy.deepcopy(self.obs)
            z["files"][index].update(branch_total=total, branch_hit=hits, branch_missing=misses)
            with self.assertRaises(Hold):
                self.run_projection(obs=z)

    def test_unreviewed_or_stale_exclusion_refused(self):
        x = copy.deepcopy(self.inv)
        x["files"][0]["reviewed_exclusions"] = []
        with self.assertRaises(Hold):
            self.run_projection(inv=x)
        x = copy.deepcopy(self.inv)
        x["files"][0]["reviewed_exclusions"][0]["reason"] = "improve-score"
        with self.assertRaises(Hold):
            self.run_projection(inv=x)
        x = copy.deepcopy(self.obs)
        x["files"][0]["excluded"] = []
        with self.assertRaises(Hold):
            self.run_projection(obs=x)

    def test_path_escape_and_noncanonical_order(self):
        for path in ("../tools/a.py", "/tools/a.py", "tools\\a.py", "tools//a.py", "tools/./a.py", "tools/a.py\n"):
            with self.subTest(path=path):
                x = copy.deepcopy(self.inv)
                x["files"][0]["path"] = path
                with self.assertRaises(Hold):
                    self.run_projection(inv=x)
        x = copy.deepcopy(self.obs)
        x["files"].reverse()
        with self.assertRaises(Hold):
            self.run_projection(obs=x)

    def test_duplicate_json_and_nonfinite_refused(self):
        base = canonical_wire(self.obs)
        for raw in (
            base.replace(b'"branch":true', b'"branch":true,"branch":true'),
            base.replace(b'"branch":true', b'"branch":NaN'),
        ):
            with self.subTest(raw=raw[:90]), self.assertRaises(Hold):
                project(canonical_wire(self.inv), raw)


if __name__ == "__main__":
    unittest.main()
