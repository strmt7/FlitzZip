"""Bounded projection of whole-source Python coverage observations.

The producer must obtain executable statements using coverage.py analysis2 for EVERY
tracked maintained Python source, including files that were never imported. This
module does not infer executable lines from source text, and does not run coverage.
The independently verified source inventory is the authority for paths and extents.
"""

from __future__ import annotations

import hashlib
import json
import re
from pathlib import PurePosixPath

MAX_BYTES = 32 * 1024 * 1024
MAX_FILES = 4096
MAX_LINES = 2_000_000
HEX40 = re.compile(r"[0-9a-f]{40}\Z")
HEX64 = re.compile(r"[0-9a-f]{64}\Z")


class Hold(ValueError):
    """An incomplete or inconsistent report must not be uploaded."""


def need(ok: bool, label: str) -> None:
    if not ok:
        raise Hold(label)


def unique_pairs(pairs: list[tuple[str, object]]) -> dict[str, object]:
    out: dict[str, object] = {}
    for key, value in pairs:
        need(key not in out, "duplicate-key")
        out[key] = value
    return out


def reject_noninteger(_: str) -> object:
    raise Hold("noninteger")


def parse(raw: bytes) -> dict:
    need(type(raw) is bytes and 0 < len(raw) <= MAX_BYTES, "input-extent")
    try:
        data = json.loads(
            raw.decode("utf-8"),
            object_pairs_hook=unique_pairs,
            parse_constant=reject_noninteger,
            parse_float=reject_noninteger,
        )
    except (UnicodeError, RecursionError, ValueError) as error:
        raise Hold("json") from error
    need(type(data) is dict, "object")
    return data


def keys(value: object, names: str) -> None:
    need(type(value) is dict and set(value) == set(names.split()), "keys")


def safe_path(value: object) -> bool:
    if type(value) is not str or not 1 <= len(value) <= 1024:
        return False
    if not value.isascii() or any(ord(char) < 32 or ord(char) > 126 for char in value):
        return False
    if (
        "\\" in value
        or ":" in value
        or value.startswith("/")
        or PurePosixPath(value).suffix.lower() not in (".py", ".pyw")
    ):
        return False
    return all(x not in ("", ".", "..") for x in value.split("/")) and str(PurePosixPath(value)) == value


def number(value: object, limit: int) -> bool:
    return type(value) is int and 0 <= value <= limit


def lines(value: object, extent: int) -> set[int]:
    need(type(value) is list and len(value) <= extent, "lines-type")
    need(all(type(n) is int and 1 <= n <= extent for n in value), "line-range")
    need(value == sorted(set(value)), "line-order")
    return set(value)


def canonical_wire(data: object) -> bytes:
    return (json.dumps(data, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def project(inventory_raw: bytes, observation_raw: bytes) -> tuple[bytes, dict]:
    inventory = parse(inventory_raw)
    observed = parse(observation_raw)
    keys(inventory, "schema repo head run attempt job files")
    keys(observed, "schema repo head run attempt job coverage_version branch files")
    need(
        inventory["schema"] == "flitz-python-source-universe-v1"
        and observed["schema"] == "flitz-python-coverage-observed-v1",
        "schema",
    )
    need(inventory["repo"] in ("FlitzZip", "FlitzFS", "FlitzRAM") and observed["repo"] == inventory["repo"], "repo")
    head = inventory["head"]
    need(type(head) is str and HEX40.fullmatch(head) is not None and observed["head"] == head, "head")
    for key in ("run", "attempt"):
        need(
            number(inventory[key], 2**63 - 1)
            and inventory[key] > 0
            and type(observed[key]) is int
            and observed[key] == inventory[key],
            "same-run",
        )
    need(
        type(inventory["job"]) is str
        and re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,62}", inventory["job"]) is not None
        and observed["job"] == inventory["job"],
        "same-job",
    )
    need(observed["coverage_version"] == "7.18.1" and observed["branch"] is True, "coverage-tool")
    need(type(inventory["files"]) is list and 1 <= len(inventory["files"]) <= MAX_FILES, "inventory-count")
    need(type(observed["files"]) is list and len(observed["files"]) == len(inventory["files"]), "file-count")
    source: dict[str, dict] = {}
    for item in inventory["files"]:
        keys(item, "path sha256 physical_lines reviewed_exclusions")
        path = item["path"]
        need(safe_path(path) and path not in source, "inventory-path")
        need(type(item["sha256"]) is str and HEX64.fullmatch(item["sha256"]) is not None, "source-pin")
        need(number(item["physical_lines"], MAX_LINES), "source-extent")
        review = item["reviewed_exclusions"]
        need(type(review) is list and len(review) <= item["physical_lines"], "exclusion-review")
        reviewed = []
        for entry in review:
            keys(entry, "line reason evidence")
            need(type(entry["line"]) is int and 1 <= entry["line"] <= item["physical_lines"], "exclusion-line")
            need(
                entry["reason"] in ("type-only", "unreachable-by-design", "non-executable-structure"),
                "exclusion-reason",
            )
            need(
                type(entry["evidence"]) is str
                and 8 <= len(entry["evidence"]) <= 512
                and all(32 <= ord(ch) <= 126 for ch in entry["evidence"]),
                "exclusion-evidence",
            )
            reviewed.append(entry["line"])
        need(reviewed == sorted(set(reviewed)), "exclusion-order")
        source[path] = item
    need(list(source) == sorted(source), "inventory-order")
    need(sum(item["physical_lines"] for item in source.values()) <= MAX_LINES, "source-total")
    got: dict[str, dict] = {}
    out: list[str] = []
    hit_total = statement_total = excluded_total = branch_total = branch_hit = 0
    for item in observed["files"]:
        keys(item, "path sha256 statements missing excluded trace branch_total branch_hit branch_missing")
        path = item["path"]
        need(safe_path(path) and path in source and path not in got, "observed-path")
        expected = source[path]
        need(item["sha256"] == expected["sha256"], "observed-pin")
        extent = expected["physical_lines"]
        statements = lines(item["statements"], extent)
        missing = lines(item["missing"], extent)
        excluded = lines(item["excluded"], extent)
        trace = lines(item["trace"], extent)
        need(missing <= statements and not excluded & statements, "statement-partition")
        need(excluded == {entry["line"] for entry in expected["reviewed_exclusions"]}, "unreviewed-exclusions")
        covered = statements - missing
        # Coverage.py can trace non-statement/excluded physical locations. They do
        # not inflate the executable-line denominator. On statements its trace
        # must agree exactly with analysis2's observed versus missing partition.
        need(covered == trace & statements, "statement-trace")
        total, hits, misses = (item[k] for k in ("branch_total", "branch_hit", "branch_missing"))
        need(all(number(n, MAX_LINES) for n in (total, hits, misses)) and hits + misses == total, "branch-partition")
        need((not hits or bool(covered)) and (not total or bool(statements)), "branch-without-statements")
        got[path] = {
            "statements": len(statements),
            "hits": len(covered),
            "excluded": expected["reviewed_exclusions"],
            "branch_total": total,
            "branch_hit": hits,
            "unexecuted": bool(statements and not covered),
            "no_executable_statements": not statements,
        }
        if statements:
            out.extend(
                (
                    f"SF:{path}",
                    *(f"DA:{n},{int(n in covered)}" for n in sorted(statements)),
                    f"LF:{len(statements)}",
                    f"LH:{len(covered)}",
                    "end_of_record",
                )
            )
        statement_total += len(statements)
        hit_total += len(covered)
        excluded_total += len(excluded)
        branch_total += total
        branch_hit += hits
    need(set(got) == set(source) and list(got) == sorted(got), "complete-source-roster")
    # No cross-language or cross-platform branch-index fusion. This report is
    # line-only; branch totals are separately tied to the exact Python run.
    wire = ("\n".join(out) + "\n").encode("ascii") if out else b""
    need(bool(wire) and len(wire) <= MAX_BYTES, "empty-or-overlimit")
    return wire, {
        "schema": "flitz-python-coverage-projection-v1",
        "repo": inventory["repo"],
        "head": head,
        "run": inventory["run"],
        "attempt": inventory["attempt"],
        "job": inventory["job"],
        "inventory_sha256": hashlib.sha256(inventory_raw).hexdigest(),
        "observation_sha256": hashlib.sha256(observation_raw).hexdigest(),
        "lcov_sha256": hashlib.sha256(wire).hexdigest(),
        "files": got,
        "lines": statement_total,
        "hits": hit_total,
        "excluded_lines": excluded_total,
        "python_branches": branch_total,
        "python_branches_hit": branch_hit,
        "scope": "complete tracked maintained Python universe only; line-only provider projection",
    }
