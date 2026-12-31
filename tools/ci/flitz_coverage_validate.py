"""Validate one fresh native line/branch coverage profile before any upload.

The caller must independently obtain the complete maintained source inventory,
effective compile closure, exact executed test roster, and fresh empty/measured
reports from the same binaries.  This tool checks that evidence, not its origin.
It never runs a compiler, discovers reports, changes a test result, or uploads.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import stat
import sys
from dataclasses import dataclass, field
from pathlib import Path

SCHEMA = "flitz-native-coverage-scope-v1"
RECEIPT_SCHEMA = "flitz-native-coverage-receipt-v2"
PRODUCER_SCHEMA = "flitz-native-coverage-producer-v1"
SUMMARY_KEYS = ("LF", "LH", "BRF", "BRH")
REPORT_CAP = 64 * 1024 * 1024
SCOPE_CAP = 16 * 1024 * 1024
SOURCE_CAP = 128 * 1024 * 1024
OBJECT_CAP = 2 * 1024 * 1024 * 1024
ROLE_CAP = 32768
ROW_CAP = 2_000_000
U64 = (1 << 64) - 1
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
HEX_HEAD = re.compile(r"(?:[0-9a-f]{40}|[0-9a-f]{64})\Z")
PART = re.compile(r"[A-Za-z0-9_.+@-]{1,255}\Z")
LABEL = re.compile(r"[A-Za-z0-9_.+@-]{1,128}\Z")
NUMBER = re.compile(r"(?:0|[1-9][0-9]{0,19})\Z")
RESERVED = {"CON", "PRN", "AUX", "NUL", "CLOCK$"} | {f"{base}{n}" for base in ("COM", "LPT") for n in range(1, 10)}


class Refusal(ValueError):
    """Fixed safe reason only; do not emit source lines or input values."""


def require(condition, reason):
    if not condition:
        raise Refusal(reason)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode(
        "ascii"
    )


def unique_object(items):
    result = {}
    for key, value in items:
        require(key not in result, "duplicate-json-key")
        result[key] = value
    return result


def reject_constant(_):
    raise Refusal("json-constant")


def keys(obj, expected):
    require(isinstance(obj, dict) and set(obj) == set(expected), "schema-keys")


def uint(value, cap=U64):
    require(type(value) is int and 0 <= value <= cap, "integer-range")
    return value


def number(value, cap=U64):
    require(NUMBER.fullmatch(value) is not None, "integer-spelling")
    return uint(int(value), cap)


def label(value):
    require(isinstance(value, str) and LABEL.fullmatch(value) is not None, "label")
    return value


def sha(value):
    require(isinstance(value, str) and HEX64.fullmatch(value) is not None, "sha256")
    return value


def relative_name(value):
    require(isinstance(value, str) and 0 < len(value) <= 1024, "path")
    parts = value.split("/")
    require(
        all(
            PART.fullmatch(p)
            and p not in (".", "..")
            and not p.endswith(".")
            and p.split(".")[0].upper() not in RESERVED
            for p in parts
        ),
        "path",
    )
    return value


def safe_text(value, cap):
    require(isinstance(value, str) and 0 < len(value) <= cap and all(c.isprintable() for c in value), "text")
    return value


def sorted_unique(values, check):
    require(isinstance(values, list) and len(values) <= ROLE_CAP, "list")
    result = [check(value) for value in values]
    require(result == sorted(set(result)), "list-order-or-duplicate")
    return result


def sorted_paths(values):
    result = sorted_unique(values, relative_name)
    require(len({p.casefold() for p in result}) == len(result), "path-alias")
    return result


def parse_scope(raw):
    require(len(raw) <= SCOPE_CAP, "scope-cap")
    try:
        scope = json.loads(raw.decode("ascii"), object_pairs_hook=unique_object, parse_constant=reject_constant)
    except (UnicodeError, json.JSONDecodeError, RecursionError) as exc:
        raise Refusal("scope-json") from exc
    keys(
        scope,
        (
            "schema",
            "repo",
            "head",
            "lane",
            "run",
            "compiler",
            "source_files",
            "compiled_sources",
            "uncompiled_sources",
            "objects",
            "profile_inputs",
            "registered_tests",
            "passed_tests",
            "skipped_tests",
        ),
    )
    require(scope["schema"] == SCHEMA, "schema")
    require(scope["repo"] in ("FlitzZip", "FlitzFS", "FlitzRAM"), "repo")
    require(isinstance(scope["head"], str) and HEX_HEAD.fullmatch(scope["head"]), "head")
    require(len(scope["head"]) == (64 if scope["repo"] == "FlitzRAM" else 40), "head-native-width")
    label(scope["lane"])
    run = scope["run"]
    keys(run, ("id", "attempt", "job"))
    label(run["id"])
    require(uint(run["attempt"], (1 << 31) - 1) > 0, "run-attempt")
    label(run["job"])
    compiler = scope["compiler"]
    keys(compiler, ("id", "version", "flags_sha256", "toolchain_sha256"))
    require(compiler["id"] in ("clang", "clang-cl", "gcc"), "compiler-id")
    safe_text(compiler["version"], 128)
    sha(compiler["flags_sha256"])
    sha(compiler["toolchain_sha256"])
    sources = scope["source_files"]
    objects = scope["objects"]
    profiles = scope["profile_inputs"]
    require(isinstance(profiles, list) and 0 < len(profiles) <= ROLE_CAP, "profile-inputs")
    if compiler["id"] in ("clang", "clang-cl"):
        require(len(profiles) == 1, "llvm-profile-count")
    require(isinstance(sources, list) and 0 < len(sources) <= ROLE_CAP, "sources")
    require(isinstance(objects, list) and 0 < len(objects) <= ROLE_CAP, "objects")
    for row in sources:
        keys(row, ("path", "sha256", "bytes", "lines", "class"))
        relative_name(row["path"])
        sha(row["sha256"])
        uint(row["bytes"], SOURCE_CAP)
        uint(row["lines"], ROW_CAP)
        require(row["class"] == "maintained", "source-class")
    for row in objects + profiles:
        keys(row, ("path", "sha256", "bytes"))
        relative_name(row["path"])
        sha(row["sha256"])
        require(uint(row["bytes"], OBJECT_CAP) > 0, "empty-object")
    all_sources = sorted_paths([r["path"] for r in sources])
    object_paths = sorted_paths([r["path"] for r in objects])
    profile_paths = sorted_paths([r["path"] for r in profiles])
    require(not ({p.casefold() for p in object_paths} & {p.casefold() for p in profile_paths}), "profile-object-alias")
    require(sum(r["bytes"] for r in sources) <= SOURCE_CAP, "source-cap")
    require(sum(r["bytes"] for r in objects + profiles) <= OBJECT_CAP, "object-profile-cap")
    compiled = sorted_paths(scope["compiled_sources"])
    uncompiled = sorted_paths(scope["uncompiled_sources"])
    require(
        bool(compiled)
        and not (set(compiled) & set(uncompiled))
        and set(compiled) | set(uncompiled) == set(all_sources),
        "source-partition",
    )
    registered = sorted_unique(scope["registered_tests"], lambda x: safe_text(x, 512))
    passed = sorted_unique(scope["passed_tests"], lambda x: safe_text(x, 512))
    skipped = sorted_unique(scope["skipped_tests"], lambda x: safe_text(x, 512))
    require(
        bool(passed) and not (set(passed) & set(skipped)) and set(passed) | set(skipped) == set(registered),
        "test-partition",
    )
    require(raw == canonical(scope), "scope-canonical")
    return scope


def is_link(info):
    return stat.S_ISLNK(info.st_mode) or bool(
        getattr(info, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0)
    )


def mark(info):
    # Access time is not identity.  On Windows these are observational joins,
    # not an atomic namespace snapshot; the runner uses fresh isolated roots.
    return (info.st_dev, info.st_ino, info.st_mode, info.st_nlink, info.st_size, info.st_mtime_ns, info.st_ctime_ns)


def directory(path):
    path = Path(path).absolute()
    require(path.is_absolute() and path == path.resolve(strict=True), "directory-path")
    for segment in (*reversed(path.parents), path):
        info = segment.lstat()
        require(stat.S_ISDIR(info.st_mode) and not is_link(info), "directory-type")
    return path


def regular(path):
    path = Path(path).absolute()
    directory(path.parent)
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and not is_link(info), "file-type")
    return path, info


def regular_read(path, cap, retain=False):
    path, initial = regular(path)
    require(0 <= initial.st_size <= cap, "file-cap")
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_NONBLOCK", 0)
    fd = os.open(path, flags)
    try:
        require(mark(initial) == mark(os.fstat(fd)), "file-open-identity")
        h = hashlib.sha256()
        remaining = initial.st_size
        count_lines = 0
        last = b""
        data = bytearray() if retain else None
        while remaining:
            part = os.read(fd, min(65536, remaining))
            require(bool(part), "file-short")
            remaining -= len(part)
            h.update(part)
            count_lines += part.count(b"\n")
            last = part[-1:]
            if data is not None:
                data.extend(part)
        require(os.read(fd, 1) == b"", "file-extra")
        _, final = regular(path)
        require(mark(initial) == mark(os.fstat(fd)) == mark(final), "file-change")
    finally:
        os.close(fd)
    lines = count_lines + int(bool(last) and last != b"\n")
    return initial.st_size, h.hexdigest(), lines, bytes(data) if data is not None else None


def verify_roles(scope, source_root, build_root):
    source_root = directory(source_root)
    build_root = directory(build_root)
    require(
        source_root != build_root and source_root not in build_root.parents and build_root not in source_root.parents,
        "root-overlap",
    )
    for rows, base, is_source in (
        (scope["source_files"], source_root, True),
        (scope["objects"] + scope["profile_inputs"], build_root, False),
    ):
        for row in rows:
            n, observed, lines, _ = regular_read(base / row["path"], row["bytes"])
            require(n == row["bytes"] and observed == row["sha256"], "role-content")
            if is_source:
                require(lines == row["lines"], "source-line-extent")


@dataclass
class Record:
    lines: dict = field(default_factory=dict)
    branches: dict = field(default_factory=dict)
    functions: dict = field(default_factory=dict)
    calls: dict = field(default_factory=dict)
    summaries: dict = field(default_factory=dict)
    raw_records: list = field(default_factory=list)

    def geometry(self):
        return (set(self.lines), set(self.branches), self.functions, self.summaries.get("FNF"))


def put_unique(dest, key, value):
    require(key not in dest, "duplicate-record-key")
    dest[key] = value


def parts(text, count):
    values = text.split(",")
    require(len(values) == count, "record-fields")
    return values


def line_number(text, line_extent):
    value = number(text, line_extent)
    require(value > 0, "line-zero")
    return value


def function_parts(text):
    values = text.split(",", 1)
    require(len(values) == 2, "function-fields")
    safe_text(values[1], 8192)
    return values


def hit(count):
    return count is not None and count > 0


def detail_counts(rec):
    return {
        "LF": len(rec.lines),
        "LH": sum(map(hit, rec.lines.values())),
        "BRF": len(rec.branches),
        "BRH": sum(map(hit, rec.branches.values())),
    }


def native_denominator(rec):
    return tuple(rec.raw_records[0]["native"][key] for key in ("LF", "BRF"))


def finish_record(rec, compiler, empty):
    required = {"LF", "LH", "BRF", "BRH"}
    functions_present = bool(rec.functions or rec.calls or "FNF" in rec.summaries or "FNH" in rec.summaries)
    if functions_present:
        required.update(("FNF", "FNH"))
        require(rec.functions.keys() == rec.calls.keys(), "function-keyset")
        # LLVM summary counts logical functions while rows may enumerate
        # instantiations. Keep both; never substitute one for the other.
        require(rec.summaries.get("FNH", U64) <= rec.summaries.get("FNF", 0), "function-summary")
        require(rec.summaries.get("FNH", U64) <= sum(map(hit, rec.calls.values())), "function-hit-summary")
    require(set(rec.summaries) == required, "summary-fields")
    native = {key: rec.summaries[key] for key in SUMMARY_KEYS}
    detail = detail_counts(rec)
    require(native["LH"] <= native["LF"] and native["BRH"] <= native["BRF"], "native-summary-range")
    # LLVM native summaries count instantiations and individual unfolded branch
    # sides; LCOV detail has unique source lines and both sides of retained pairs.
    # Do not infer the missing branch identity. GCC normalized reports stay strict.
    if compiler == "gcc":
        require(native == detail, "summary-mismatch")
    if compiler in ("clang", "clang-cl"):
        pairs = {}
        for (line, pair, branch), count in rec.branches.items():
            pairs.setdefault(line, {}).setdefault(pair, {})[branch] = count
        for groups in pairs.values():
            require(set(groups) == set(range(len(groups))), "llvm-pair-order")
            for i, group in groups.items():
                require(set(group) == {2 * i, 2 * i + 1}, "llvm-pair-shape")
                a, b = group[2 * i], group[2 * i + 1]
                require(
                    (a is None and b is None) or (a is not None and b is not None and (a > 0 or b > 0)),
                    "llvm-pair-state",
                )
    if empty:
        require(
            not any(map(hit, rec.lines.values()))
            and not any(map(hit, rec.branches.values()))
            and not any(map(hit, rec.calls.values()))
            and rec.summaries.get("FNH", 0) == 0
            and native["LH"] == native["BRH"] == 0,
            "nonzero-baseline",
        )
    rec.raw_records.append({"native": native, "detail": detail})


def merge_record(old, new):
    # Duplicate records are admitted only for the same compiler profile and
    # identical geometry. Distinct branch sites cannot be identified across
    # separate exports merely by their local numeric ids.
    require(old.geometry() == new.geometry(), "duplicate-geometry")
    require(native_denominator(old) == native_denominator(new), "duplicate-native-denominator")
    old.raw_records.extend(new.raw_records)
    for key, count in new.lines.items():
        old.lines[key] = max(old.lines[key], count)
    for key, count in new.branches.items():
        previous = old.branches[key]
        if count is not None:
            old.branches[key] = count if previous is None else max(previous, count)
    for key, count in new.calls.items():
        old.calls[key] = max(old.calls[key], count)


def parse_lcov(raw, scope, empty):
    require(0 < len(raw) <= REPORT_CAP and raw.endswith(b"\n"), "report-extent")
    require(raw.count(b"\n") <= ROW_CAP and b"\r" not in raw and b"\x00" not in raw, "report-shape")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeError as exc:
        raise Refusal("report-utf8") from exc
    source_rows = {r["path"]: r for r in scope["source_files"]}
    compiled = set(scope["compiled_sources"])
    reports = {}
    rec = None
    path = None
    records = 0
    for row in text[:-1].split("\n"):
        require(0 < len(row) <= 16384 and all(c.isprintable() for c in row), "report-row")
        if row == "TN:" and rec is None:
            continue
        if row.startswith("SF:"):
            require(rec is None, "nested-record")
            path = relative_name(row[3:])
            require(path in compiled, "unapproved-source")
            rec = Record()
            continue
        require(rec is not None, "row-outside-record")
        if row == "end_of_record":
            finish_record(rec, scope["compiler"]["id"], empty)
            if path in reports:
                merge_record(reports[path], rec)
            else:
                reports[path] = rec
            records += 1
            rec = path = None
            continue
        tag, sep, payload = row.partition(":")
        require(bool(sep), "report-tag")
        extent = source_rows[path]["lines"]
        if tag == "DA":
            a, b = parts(payload, 2)
            put_unique(rec.lines, line_number(a, extent), number(b))
        elif tag == "BRDA":
            a, b, c, d = parts(payload, 4)
            key = (line_number(a, extent), number(b, (1 << 32) - 1), number(c, (1 << 32) - 1))
            put_unique(rec.branches, key, None if d == "-" else number(d))
        elif tag == "FN":
            a, name = function_parts(payload)
            put_unique(rec.functions, name, line_number(a, extent))
        elif tag == "FNDA":
            a, name = function_parts(payload)
            put_unique(rec.calls, name, number(a))
        elif tag in ("LF", "LH", "BRF", "BRH", "FNF", "FNH"):
            put_unique(rec.summaries, tag, number(payload, ROW_CAP))
        else:
            raise Refusal("unknown-report-tag")
    require(rec is None and bool(reports), "unclosed-or-empty-report")
    return reports, records


def verify_producer(scope, raw, empty_raw, measured_raw):
    require(0 < len(raw) <= SCOPE_CAP, "producer-cap")
    try:
        producer = json.loads(raw.decode("ascii"), object_pairs_hook=unique_object, parse_constant=reject_constant)
    except (UnicodeError, json.JSONDecodeError, RecursionError) as exc:
        raise Refusal("producer-json") from exc
    keys(
        producer,
        (
            "schema",
            "state",
            "repo",
            "head",
            "lane",
            "config_sha256",
            "tools",
            "profile_count",
            "profile_bytes",
            "profdata",
            "scope_sha256",
            "empty",
            "observed",
            "tests",
            "actual_mount",
            "physical_gpu",
            "upload",
        ),
    )
    require(raw == canonical(producer), "producer-canonical")
    require(
        producer["schema"] == PRODUCER_SCHEMA
        and producer["state"] == "CAPTURE_COMPLETE"
        and producer["actual_mount"] is False
        and producer["physical_gpu"] is False
        and producer["upload"] is False,
        "producer-state",
    )
    require(all(producer[key] == scope[key] for key in ("repo", "head", "lane")), "producer-scope")
    require(producer["scope_sha256"] == digest(canonical(scope)), "producer-scope-hash")
    sha(producer["config_sha256"])
    require(
        isinstance(producer["tools"], dict)
        and bool(producer["tools"])
        and digest(canonical(producer["tools"])) == scope["compiler"]["toolchain_sha256"],
        "producer-toolchain",
    )
    require(uint(producer["profile_count"], ROLE_CAP) > 0, "producer-profile-count")
    require(uint(producer["profile_bytes"], 512 * 1024 * 1024) > 0, "producer-profile-bytes")
    require(len(scope["profile_inputs"]) == 1, "producer-merged-profile-count")
    keys(producer["profdata"], ("bytes", "sha256"))
    uint(producer["profdata"]["bytes"], OBJECT_CAP)
    sha(producer["profdata"]["sha256"])
    require(
        producer["profdata"] == {k: scope["profile_inputs"][0][k] for k in ("bytes", "sha256")},
        "producer-profile-identity",
    )
    keys(producer["tests"], ("registered", "passed", "skipped"))
    for name in ("registered", "passed", "skipped"):
        require(uint(producer["tests"][name], ROLE_CAP) == len(scope[name + "_tests"]), "producer-test-count")
    for key, data in (("empty", empty_raw), ("observed", measured_raw)):
        keys(producer[key], ("bytes", "sha256"))
        uint(producer[key]["bytes"], REPORT_CAP)
        sha(producer[key]["sha256"])
        require(producer[key] == {"bytes": len(data), "sha256": digest(data)}, "producer-report-identity")


def validate_reports(scope, empty_raw, measured_raw, producer_raw):
    verify_producer(scope, producer_raw, empty_raw, measured_raw)
    empty, empty_records = parse_lcov(empty_raw, scope, True)
    measured, measured_records = parse_lcov(measured_raw, scope, False)
    require(empty.keys() == measured.keys(), "profile-source-roster")
    evidence = []
    discrepancy_paths = []
    mapped = set()
    for path in sorted(empty):
        before, after = empty[path], measured[path]
        require(before.geometry() == after.geometry(), "profile-geometry")
        require(native_denominator(before) == native_denominator(after), "profile-native-denominator")
        mismatch = any(row["native"] != row["detail"] for rec in (before, after) for row in rec.raw_records)
        if mismatch:
            discrepancy_paths.append(path)
        eu, mu = detail_counts(before), detail_counts(after)
        if mu["LF"] or mu["BRF"] or any(native_denominator(after)):
            mapped.add(path)
        evidence.append(
            {
                "path": path,
                "empty_records": before.raw_records,
                "measured_records": after.raw_records,
                "empty_unique": eu,
                "measured_unique": mu,
                "summary_discrepancy": mismatch,
            }
        )
    # Stable provider definition for every LLVM lane, not a conditional
    # change based on coverage score or native/detail agreement. Exact native
    # branch and raw detail scalars remain separate local evidence.
    branches_uploaded = scope["compiler"]["id"] == "gcc"
    output = []
    per_file = []
    without_lines = []
    for path in sorted(mapped):
        after = measured[path]
        detail = detail_counts(after)
        lf, lh = detail["LF"], detail["LH"]
        bf, bh = detail["BRF"], detail["BRH"]
        if not branches_uploaded and lf == 0:
            without_lines.append(path)
            continue
        output.append(f"SF:{path}")
        output.extend(f"DA:{line},{count}" for line, count in sorted(after.lines.items()))
        if branches_uploaded:
            output.extend(
                f"BRDA:{line},{pair},{branch},{'-' if count is None else count}"
                for (line, pair, branch), count in sorted(after.branches.items())
            )
            output.extend((f"BRF:{bf}", f"BRH:{bh}"))
        output.extend((f"LF:{lf}", f"LH:{lh}", "end_of_record"))
        per_file.append(
            {
                "path": path,
                "lines": lf,
                "lines_hit": lh,
                "branches": bf if branches_uploaded else None,
                "branches_hit": bh if branches_uploaded else None,
                "function_rows": len(after.functions),
                "function_rows_hit": sum(map(hit, after.calls.values())),
            }
        )
    totals = {
        key: sum(row[key] for row in per_file) for key in ("lines", "lines_hit", "function_rows", "function_rows_hit")
    }
    for key in ("branches", "branches_hit"):
        totals[key] = sum(row[key] for row in per_file) if branches_uploaded else None
    require(totals["lines"] > 0 and totals["lines_hit"] > 0, "no-executed-lines")
    contents = ("\n".join(output) + "\n").encode("ascii")
    require(len(contents) <= REPORT_CAP, "canonical-report-cap")
    profile = {
        k: v
        for k, v in scope.items()
        if k not in ("registered_tests", "passed_tests", "skipped_tests", "profile_inputs")
    }
    receipt = {
        "schema": RECEIPT_SCHEMA,
        "repo": scope["repo"],
        "head": scope["head"],
        "lane": scope["lane"],
        "run": scope["run"],
        "compiler": scope["compiler"],
        "profile_sha256": digest(canonical(profile)),
        "profile_inputs": scope["profile_inputs"],
        "profile_inputs_sha256": digest(canonical(scope["profile_inputs"])),
        "scope_sha256": digest(canonical(scope)),
        "producer_sha256": digest(producer_raw),
        "empty_sha256": digest(empty_raw),
        "empty_bytes": len(empty_raw),
        "measured_sha256": digest(measured_raw),
        "measured_bytes": len(measured_raw),
        "report_sha256": digest(contents),
        "report_bytes": len(contents),
        "empty_records": empty_records,
        "measured_records": measured_records,
        "coverage_mode": "line-branch" if branches_uploaded else "line-only-unique-da",
        "branches_uploaded": branches_uploaded,
        "summary_discrepancy_paths": discrepancy_paths,
        "native_and_detail_files": evidence,
        "files": per_file,
        "totals": totals,
        "compiled_without_mapping": sorted(set(scope["compiled_sources"]) - mapped),
        "mapped_without_uploaded_lines": without_lines,
        "uncompiled_sources": scope["uncompiled_sources"],
        "source_inventory_count": len(scope["source_files"]),
        "compiled_source_count": len(scope["compiled_sources"]),
        "registered_tests": scope["registered_tests"],
        "passed_tests": scope["passed_tests"],
        "skipped_tests": scope["skipped_tests"],
        "counts_scoped_to_one_profile": True,
        "carryforward_allowed": False,
        "freshness_verified_here": False,
        "functions_uploaded": False,
        "build_execution_verified_here": False,
        "upload_performed": False,
    }
    receipt_raw = canonical(receipt)
    require(len(receipt_raw) <= SCOPE_CAP, "receipt-cap")
    return contents, receipt_raw


def write_new(path, data):
    path = Path(path).absolute()
    directory(path.parent)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(path, flags, 0o600)
    try:
        offset = 0
        while offset < len(data):
            n = os.write(fd, data[offset : offset + 65536])
            require(n > 0, "output-short")
            offset += n
        os.fsync(fd)
    finally:
        os.close(fd)
    n, observed, _, _ = regular_read(path, len(data))
    require(n == len(data) and observed == digest(data), "output-content")


def run(args):
    _, _, _, scope_raw = regular_read(args.scope, SCOPE_CAP, True)
    scope = parse_scope(scope_raw)
    verify_roles(scope, args.source_root, args.build_root)
    _, _, _, empty = regular_read(args.empty, REPORT_CAP, True)
    _, _, _, measured = regular_read(args.measured, REPORT_CAP, True)
    _, _, _, producer = regular_read(args.producer, SCOPE_CAP, True)
    contents, receipt = validate_reports(scope, empty, measured, producer)
    out, evidence = Path(args.output).absolute(), Path(args.receipt).absolute()
    require(out.parent == evidence.parent and out != evidence, "output-paths")
    directory(out.parent)
    source_root = Path(args.source_root).absolute()
    require(
        out.parent != source_root
        and source_root not in out.parent.parents
        and not os.path.lexists(out)
        and not os.path.lexists(evidence),
        "output-exists",
    )
    # Receipt first, then report. The caller must upload only on successful
    # exit and exact receipt/report hashes. A failed write is never eligible.
    write_new(evidence, receipt)
    write_new(out, contents)
    result = json.loads(receipt)
    return result["coverage_mode"], len(result["summary_discrepancy_paths"])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("scope", "source-root", "build-root", "empty", "measured", "producer", "output", "receipt"):
        parser.add_argument("--" + name, required=True)
    args = parser.parse_args(argv)
    try:
        mode, discrepant = run(args)
    except Refusal as exc:
        print("FLITZ_NATIVE_COVERAGE HOLD " + str(exc), file=sys.stderr)
        return 2
    except (OSError, ValueError, OverflowError, TypeError, RecursionError):
        print("FLITZ_NATIVE_COVERAGE HOLD io-or-shape", file=sys.stderr)
        return 2
    print(f"FLITZ_NATIVE_COVERAGE PASS report-and-receipt=yes mode={mode} discrepant_files={discrepant} upload=no")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
