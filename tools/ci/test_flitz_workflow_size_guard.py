"""Invented Git tree records for the workflow platform byte guard."""

from __future__ import annotations

import unittest

from flitz_workflow_size_guard import MAX_TREE_WIRE, MAX_WORKFLOW_BYTES, Hold, parse_tree, violations


def row(name: str, size: int, mode: str = "100644", kind: str = "blob", oid: str = "a" * 40) -> bytes:
    return f"{mode} {kind} {oid} {size}\t.github/workflows/{name}\0".encode("ascii")


class WorkflowPlatformLimits(unittest.TestCase):
    def assert_hold(self, wire: bytes, code: str) -> None:
        with self.assertRaisesRegex(Hold, f"^{code}$"):
            parse_tree(wire)

    def test_exact_conservative_boundary_and_full_inventory(self):
        rows = parse_tree(row("b.yml", MAX_WORKFLOW_BYTES + 1) + row("a.yaml", MAX_WORKFLOW_BYTES))
        self.assertEqual([x.path for x in rows], [".github/workflows/a.yaml", ".github/workflows/b.yml"])
        self.assertEqual([x.path for x in violations(rows)], [".github/workflows/b.yml"])

    def test_r4_regression_sizes(self):
        rows = parse_tree(row("old.yml", 474462) + row("oversized.yml", 630106) + row("compact.yml", 489272))
        self.assertEqual([x.size for x in violations(rows)], [630106])

    def test_truncated_oversized_and_empty_tree_refused(self):
        self.assert_hold(row("good.yml", 1)[:-1], "TREE_WIRE")
        self.assert_hold(b"x" * (MAX_TREE_WIRE + 1), "TREE_WIRE")
        self.assert_hold(b"", "TREE_WIRE")

    def test_role_path_and_native_refused(self):
        self.assert_hold(row("bad.yml", 1, mode="120000"), "WORKFLOW_ROLE")
        self.assert_hold(row("nested/bad.yml", 1), "WORKFLOW_PATH")
        self.assert_hold(row("bad.YML", 1), "WORKFLOW_PATH")
        self.assert_hold(row("bad.yml", 1, oid="x" * 40), "TREE_ID_SIZE")
        self.assert_hold(row("bad.yml", -1), "TREE_ID_SIZE")

    def test_duplicate_and_case_alias_refused(self):
        x = row("good.yml", 1)
        self.assert_hold(x + x, "DUPLICATE_PATH")
        self.assert_hold(x + row("GOOD.yml", 1), "WORKFLOW_CASE_ALIAS")

    def test_all_other_records_are_explicitly_outside_workflow_set(self):
        self.assert_hold(row("README.md", 1), "NO_WORKFLOWS")
        self.assertEqual(len(parse_tree(row("README.md", 1) + row("good.yml", 1))), 1)

    def test_tree_count_is_bounded_before_record_allocation(self):
        wire = b"".join(row(f"w{i}.yml", 1) for i in range(513))
        self.assert_hold(wire, "TREE_COUNT")


if __name__ == "__main__":
    unittest.main()
