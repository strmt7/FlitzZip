"""Private first-party whole-Python observation adapter.

This actor must only be invoked after the tool, interpreter, source universe and
profile bundle have independent admission. It never acquires or installs a tool.
It does not run arbitrary source modules while determining their statement roster.
"""

from __future__ import annotations

import hashlib
import os
import stat
from pathlib import Path

from flitz_python_coverage_projection import MAX_FILES, canonical_wire, keys, need, parse, safe_path


def physical_line_count(raw: bytes) -> int:
    # The source gate admits Python text and canonical native bytes; support both
    # LF and CRLF, including a final non-newline-terminated source line.
    normal = raw.replace(b"\r\n", b"\n")
    need(b"\r" not in normal, "source-line-endings")
    return normal.count(b"\n") + int(bool(normal) and not normal.endswith(b"\n"))


def source_mark(value):
    return (
        value.st_dev,
        value.st_ino,
        value.st_mode,
        value.st_nlink,
        value.st_size,
        value.st_mtime_ns,
        value.st_ctime_ns,
    )


def read_source(root: Path, rel: str, expected: str, physical: int) -> tuple[Path, tuple]:
    need(safe_path(rel), "source-path")
    p = root.joinpath(*rel.split("/"))
    need(p.is_file() and not p.is_symlink() and p.resolve(strict=True) == p, "source-role")
    before = p.lstat()
    need(
        stat.S_ISREG(before.st_mode) and before.st_nlink == 1 and 0 <= before.st_size <= 16 * 1024 * 1024, "source-cap"
    )
    fd = os.open(p, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        need(source_mark(os.fstat(fd)) == source_mark(before), "source-mark")
        remaining = before.st_size
        chunks = []
        while remaining:
            part = os.read(fd, min(remaining, 65536))
            need(bool(part), "source-short")
            chunks.append(part)
            remaining -= len(part)
        need(os.read(fd, 1) == b"" and source_mark(os.fstat(fd)) == source_mark(before), "source-mark")
    finally:
        os.close(fd)
    need(source_mark(p.lstat()) == source_mark(before) and p.resolve(strict=True) == p, "source-name-join")
    raw = b"".join(chunks)
    need(
        len(raw) == before.st_size
        and hashlib.sha256(raw).hexdigest() == expected
        and physical_line_count(raw) == physical,
        "source-pin",
    )
    return p, source_mark(before)


def observe_complete(cov, root: Path, inventory_raw: bytes, trace_roster: list[str]) -> bytes:
    """Use coverage.py's public analysis2, branch_stats and CoverageData.lines.

    This is an analysis of ALL exact inventory rows, not coverage.py's discovery
    of files that happened to be imported. A missing trace is an empty trace,
    never a missing file. The caller has already verified the tracked universe.
    """
    inv = parse(inventory_raw)
    keys(inv, "schema repo head run attempt job files")
    need(
        os.name == "posix" and root.is_absolute() and root.is_dir() and root.resolve(strict=True) == root, "source-root"
    )
    need(
        type(trace_roster) is list
        and 1 <= len(trace_roster) <= MAX_FILES
        and all(safe_path(path) for path in trace_roster)
        and trace_roster == sorted(set(trace_roster)),
        "trace-roster",
    )
    need(type(inv["files"]) is list and 1 <= len(inv["files"]) <= MAX_FILES, "source-roster")
    data = cov.get_data()
    need(data.has_arcs() is True, "branch-profile")
    measured = data.measured_files()
    admitted = {}
    for rel in trace_roster:
        for alias in (str(root.joinpath(*rel.split("/"))), rel):
            need(alias not in admitted, "trace-alias-roster")
            admitted[alias] = rel
    need(
        type(measured) is set
        and all(type(key) is str and key in admitted for key in measured)
        and len({admitted[key] for key in measured}) == len(measured),
        "unbound-profile-file",
    )
    rows = []
    visited = set()
    for item in inv["files"]:
        keys(item, "path sha256 physical_lines reviewed_exclusions")
        rel = item["path"]
        need(safe_path(rel) and rel not in visited and rel in trace_roster, "duplicate-source")
        visited.add(rel)
        path, before = read_source(root, rel, item["sha256"], item["physical_lines"])
        reported, statements, excluded, missing, _ = cov.analysis2(str(path))
        need(type(reported) is str and reported in (str(path), rel), "analysis-path")
        # Profile files have either exact repository-relative or absolute paths,
        # but never aliases from both. The caller proves complete raw profile
        # custody and path namespace before passing this Coverage instance.
        actual_keys = [key for key in (str(path), rel) if key in measured]
        need(len(actual_keys) <= 1, "profile-alias")
        traced = data.lines(actual_keys[0]) if actual_keys else []
        need(traced is not None, "profile-lines")
        branch = cov.branch_stats(str(path))
        totals = 0
        covered = 0
        for line, pair in sorted(branch.items()):
            need(
                type(line) is int and 1 <= line <= item["physical_lines"] and type(pair) is tuple and len(pair) == 2,
                "branch-stat",
            )
            count, hits = pair
            need(type(count) is int and type(hits) is int and 0 <= hits <= count, "branch-stat")
            totals += count
            covered += hits
        # Join the exact source again after the library analysis. The outer actor
        # must also prove a pinned committed tree and index, no writes by tests,
        # exact held profile data and same event across this invocation.
        _, after = read_source(root, rel, item["sha256"], item["physical_lines"])
        need(after == before, "analysis-source-mark")
        rows.append(
            {
                "path": rel,
                "sha256": item["sha256"],
                "statements": sorted(statements),
                "missing": sorted(missing),
                "excluded": sorted(excluded),
                "trace": sorted(traced),
                "branch_total": totals,
                "branch_hit": covered,
                "branch_missing": totals - covered,
            }
        )
    return canonical_wire(
        {
            "schema": "flitz-python-coverage-observed-v1",
            "repo": inv["repo"],
            "head": inv["head"],
            "run": inv["run"],
            "attempt": inv["attempt"],
            "job": inv["job"],
            "coverage_version": "7.18.1",
            "branch": True,
            "files": rows,
        }
    )
