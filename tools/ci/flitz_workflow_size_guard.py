"""Reject oversized GitHub Actions workflow objects before a hosted run can disappear.

The input is an exact Git HEAD tree listing from `git ls-tree -r -l -z`.
This guard covers the platform workflow-file byte limit, not YAML syntax.
"""

from __future__ import annotations

import re
import sys
from dataclasses import dataclass

MAX_WORKFLOW_BYTES = 500_000
MAX_TREE_WIRE = 1_048_576
MAX_TRACKED_WORKFLOWS = 512
WORKFLOW_PATH = re.compile(rb"\.github/workflows/[A-Za-z0-9._-]+\.ya?ml\Z")
OID = re.compile(rb"[0-9a-f]{40}\Z")
SIZE = re.compile(rb"(?:0|[1-9][0-9]{0,15})\Z")


class Hold(ValueError):
    pass


@dataclass(frozen=True)
class Workflow:
    path: str
    native: str
    size: int


def require(condition: bool, code: str) -> None:
    if not condition:
        raise Hold(code)


def parse_tree(wire: bytes) -> list[Workflow]:
    require(type(wire) is bytes and 0 < len(wire) <= MAX_TREE_WIRE and wire.endswith(b"\0"), "TREE_WIRE")
    count = wire.count(b"\0")
    require(0 < count <= MAX_TRACKED_WORKFLOWS, "TREE_COUNT")
    paths: set[bytes] = set()
    workflows: list[Workflow] = []
    for row in wire[:-1].split(b"\0"):
        require(row.count(b"\t") == 1, "TREE_ROW")
        meta, path = row.split(b"\t", 1)
        require(0 < len(path) <= 1024 and path.startswith(b".github/workflows/"), "TREE_PATH")
        require(path not in paths, "DUPLICATE_PATH")
        paths.add(path)
        # GitHub consumes only YAML workflow files. A nested or aliased YAML
        # path is refused instead of being silently dropped.
        if not path.lower().endswith((b".yml", b".yaml")):
            continue
        require(WORKFLOW_PATH.fullmatch(path) is not None, "WORKFLOW_PATH")
        fields = meta.split()
        require(len(fields) == 4, "TREE_FIELDS")
        mode, kind, oid, size = fields
        require(mode in (b"100644", b"100755") and kind == b"blob", "WORKFLOW_ROLE")
        require(OID.fullmatch(oid) is not None and SIZE.fullmatch(size) is not None, "TREE_ID_SIZE")
        workflows.append(Workflow(path.decode("ascii"), oid.decode("ascii"), int(size)))
    require(bool(workflows), "NO_WORKFLOWS")
    require(len({x.path.casefold() for x in workflows}) == len(workflows), "WORKFLOW_CASE_ALIAS")
    return sorted(workflows, key=lambda x: x.path)


def violations(workflows: list[Workflow]) -> list[Workflow]:
    return [x for x in workflows if x.size > MAX_WORKFLOW_BYTES]


def main() -> int:
    try:
        # The producer's broken pipe remains a workflow failure via pipefail.
        wire = sys.stdin.buffer.read(MAX_TREE_WIRE + 1)
        workflows = parse_tree(wire)
    except Hold as exc:
        print("FLITZ_WORKFLOW_LIMIT_HOLD " + str(exc), file=sys.stderr)
        return 78
    failures = violations(workflows)
    for row in failures:
        print(f"FLITZ_WORKFLOW_LIMIT_EXCEEDED {row.path} {row.size} limit={MAX_WORKFLOW_BYTES}", file=sys.stderr)
    maximum = max(x.size for x in workflows)
    print(f"FLITZ_WORKFLOW_LIMIT files={len(workflows)} max_bytes={maximum} oversized={len(failures)}")
    return 78 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
