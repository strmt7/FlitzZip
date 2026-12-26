"""First-party inert compile command admission. No compiler invocation or filesystem access.
Linux POSIX CMake command database only. Reject unknown flags or role gaps rather than skip.
External active codebase targets and actual report custody require separate holder evidence.
"""

from __future__ import annotations

import json
import re
import shlex
from pathlib import PurePosixPath

CAP_BYTES = 16 * 1024 * 1024
CAP_ROWS = 4096
MAX_ARGC = 512
MAX_ARG = 4096
FLAG = re.compile(r"-W(?:no-)?[A-Za-z0-9][A-Za-z0-9_-]*(?:=[A-Za-z0-9_+-]+)?\Z")
DEFINE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*(?:=[A-Za-z0-9_.+:/,=-]+)?\Z")
SIMPLE = {
    "-g",
    "-g0",
    "-g1",
    "-g2",
    "-g3",
    "-O0",
    "-O1",
    "-O2",
    "-O3",
    "-Og",
    "-Os",
    "-Oz",
    "-pedantic",
    "-pedantic-errors",
    "-pthread",
    "-fPIC",
    "-fPIE",
    "-fno-omit-frame-pointer",
    "-fno-exceptions",
    "-fno-rtti",
    "-fvisibility=hidden",
    "-fvisibility-inlines-hidden",
    "-fstrict-aliasing",
    "-fno-strict-aliasing",
    "-fno-common",
    "-ffunction-sections",
    "-fdata-sections",
    "-fno-fast-math",
    "-fstack-protector-strong",
    "-fstack-protector",
    "-fno-stack-protector",
}
MACHINE = {}  # No machine-specific flags are enrolled in the ZIP portable CPU profile.
ALL_MACHINE = {"-msse2", "-msse4.1", "-mavx2", "-mavx512f", "-mavx512vl"}

STD = {"c11", "c17", "c23", "gnu11", "gnu17", "gnu23", "c++17", "c++20", "c++23", "gnu++17", "gnu++20", "gnu++23"}


def need(condition, reason):
    if not condition:
        raise ValueError(reason)


def no_duplicates(pairs):
    result = {}
    for key, value in pairs:
        need(key not in result, "duplicate JSON key")
        result[key] = value
    return result


def decode(raw):
    need(type(raw) is bytes and 0 < len(raw) <= CAP_BYTES, "database extent")
    try:
        return json.loads(
            raw.decode("utf-8"),
            object_pairs_hook=no_duplicates,
            parse_constant=lambda _: (_ for _ in ()).throw(ValueError("nonfinite JSON value")),
        )
    except (UnicodeError, json.JSONDecodeError, RecursionError) as error:
        raise ValueError("database grammar") from error


def absolute(value):
    need(
        type(value) is str
        and 0 < len(value) <= MAX_ARG
        and not any(ord(ch) < 32 or ord(ch) > 126 for ch in value)
        and "\\" not in value,
        "path spelling",
    )
    q = PurePosixPath(value)
    need(
        q.is_absolute() and ".." not in q.parts and str(q) == value and value != "/" and not value.startswith("//"),
        "canonical absolute path",
    )
    return value


def resolve(value, directory):
    need(type(value) is str and len(value) <= MAX_ARG and value, "path field")
    if value.startswith("/"):
        return absolute(value)
    q = PurePosixPath(value)
    need(str(q) == value and ".." not in q.parts and not q.is_absolute() and value != ".", "relative path spelling")
    return absolute(directory + "/" + value)


def within(path, root):
    return path == root or path.startswith(root + "/")


def arguments(row):
    need(
        type(row) is dict
        and set(row).issubset({"directory", "file", "command", "arguments", "output"})
        and "directory" in row
        and "file" in row
        and ("command" in row) != ("arguments" in row),
        "database row",
    )
    if "arguments" in row:
        result = row["arguments"]
        need(type(result) is list, "argument list")
    else:
        text = row["command"]
        need(
            type(text) is str
            and 0 < len(text) <= MAX_ARGC * MAX_ARG
            and not any(ch in text for ch in ("\n", "\r", "\0", ";", "|", "&", "<", ">", "`", "$")),
            "command syntax",
        )
        try:
            result = shlex.split(text, posix=True)
        except ValueError as error:
            raise ValueError("command tokenization") from error
    need(
        3 <= len(result) <= MAX_ARGC
        and all(
            type(arg) is str
            and 0 < len(arg) <= MAX_ARG
            and not any(ord(ch) < 32 or ord(ch) > 126 for ch in arg)
            and not any(ch in arg for ch in ("\0", ";", "|", "&", "<", ">", "`", "$"))
            and not arg.startswith("@")
            for arg in result
        ),
        "argument syntax",
    )
    return result


def admit(raw, subject, *, cmake_makefile_output=False):
    """Return inert normalized analyzer argv only; caller binds file identities/actor and executes nothing here.
    subject must be independently derived from actual selected CMake codemodel/target ownership
    and approved trusted actor, never self-asserted from the untrusted database alone.
    Only the version-pinned Unix Makefiles caller may select top-build-relative
    output metadata; argv -o remains working-directory-relative in every mode.
    """
    need(type(cmake_makefile_output) is bool, "database output scope")
    need(
        type(subject) is dict
        and set(subject) == {"source_root", "build_root", "report_root", "compiler", "include_roots", "expected"},
        "subject shape",
    )
    src = absolute(subject["source_root"])
    build = absolute(subject["build_root"])
    reports = absolute(subject["report_root"])
    need(
        not within(src, build)
        and not within(reports, src)
        and not within(reports, build)
        and not within(build, reports)
        and not within(src, reports),
        "stage root roles",
    )
    compiler = subject["compiler"]
    need(type(compiler) is dict and set(compiler) == {"c", "cxx"}, "compiler roles")
    for path in compiler.values():
        absolute(path)
        need(not within(path, src) and not within(path, build) and not within(path, reports), "compiler role")
    inc = subject["include_roots"]
    need(
        type(inc) is list and 0 < len(inc) <= 128 and all(type(p) is str for p in inc) and len(set(inc)) == len(inc),
        "include roster",
    )
    for path in inc:
        absolute(path)
        need(not within(path, reports) and not within(reports, path), "include role")
    expected = subject["expected"]
    need(type(expected) is list and 0 < len(expected) <= CAP_ROWS, "expected roster")
    roster = {}
    for item in expected:
        need(type(item) is dict and set(item) == {"source", "output", "language", "target"}, "role fields")
        f = absolute(item["source"])
        o = absolute(item["output"])
        need(
            within(f, src)
            and f != src
            and within(o, build)
            and o != build
            and o.endswith(".o")
            and type(item["language"]) is str
            and item["language"] in compiler
            and type(item["target"]) is str
            and re.fullmatch(r"[A-Za-z0-9_.+-]{1,128}", item["target"]) is not None,
            "expected role",
        )
        ext = PurePosixPath(f).suffix
        need(
            (item["language"] == "c" and ext == ".c") or (item["language"] == "cxx" and ext in (".cc", ".cpp", ".cxx")),
            "source language",
        )
        need(o not in roster, "duplicate expected output")
        roster[o] = item
    db = decode(raw)
    need(type(db) is list and 0 < len(db) <= CAP_ROWS and len(db) == len(roster), "database roster count")
    result = []
    seen = set()
    for row in db:
        argv = arguments(row)
        directory = absolute(row["directory"])
        need(within(directory, build), "compile directory")
        file = resolve(row["file"], directory)
        need(within(file, src) and file != src, "source role")
        need(argv[0] in compiler.values(), "compiler identity field")
        command = []
        obj = None
        actual_source = None
        compile_count = 0
        std_count = 0
        standard = None
        machine = MACHINE.get(file[len(src) + 1 :], ())
        machine_seen = []
        quoted_seen = set()
        allowed_quoted = {
            '-DFLITZZIP_VERSION="0.8.0"',
            '-DFLITZZIP_WIMLIB_RUNTIME_DLL_SHA256="ba853ee1e3fc5f5798581f02e8e066ba07a0a2375f0bf444fe981431fd508495"',
            '-DFLITZZIP_ZSTD_RUNTIME_DLL_SHA256=""',
            f'-DFLITZZIP_TEST_FIXTURES_DIR="{src}/tests/fixtures"',
        }
        i = 1
        while i < len(argv):
            arg = argv[i]
            i += 1
            if arg == "-c":
                compile_count += 1
                continue
            if arg == "-o":
                need(i < len(argv) and obj is None, "object argument")
                obj = resolve(argv[i], directory)
                i += 1
                need(within(obj, build) and obj.endswith(".o"), "object role")
                continue
            if arg in ("-MD", "-MMD", "-MP"):
                # Analyzer output is distinct; do not write build dependency metadata.
                continue
            if arg in ("-MF", "-MT", "-MQ"):
                need(i < len(argv), "dependency argument")
                operand = argv[i]
                i += 1
                # CMake may use relative object names with -MT; operand remains a build role.
                dep = resolve(operand, directory)
                need(within(dep, build), "dependency output role")
                continue
            if arg in ("-I", "-isystem", "-iquote"):
                need(i < len(argv), "include argument")
                value = resolve(argv[i], directory)
                i += 1
                need(any(within(value, r) for r in inc), "unapproved include")
                command.extend((arg, value))
                continue
            if arg.startswith("-I") and len(arg) > 2:
                value = resolve(arg[2:], directory)
                need(any(within(value, r) for r in inc), "unapproved include")
                command.extend(("-I", value))
                continue
            if arg in ("-D", "-U"):
                need(i < len(argv), "macro argument")
                arg += argv[i]
                i += 1
            if arg in allowed_quoted:
                need(arg not in quoted_seen, "exact ZIP configured quoted macro role")
                quoted_seen.add(arg)
                command.append(arg)
                continue
            if arg.startswith(("-D", "-U")):
                need(
                    DEFINE.fullmatch(arg[2:]) is not None and (not arg.startswith("-U") or "=" not in arg),
                    "macro spelling",
                )
                command.append(arg)
                continue
            if arg.startswith("-std="):
                std_count += 1
                standard = arg[5:]
                need(std_count == 1 and standard in STD, "standard role")
                command.append(arg)
                continue
            if arg in ALL_MACHINE:
                need(arg in machine and arg not in machine_seen, "machine flag role")
                machine_seen.append(arg)
                command.append(arg)
                continue
            if arg in SIMPLE or (
                FLAG.fullmatch(arg) is not None
                and arg not in ("-Wa", "-Wl", "-Wp")
                and not arg.startswith(
                    ("-Wno-analyzer", "-Wno-static-analyzer", "-Wno-everything", "-Wa=", "-Wl=", "-Wp=")
                )
            ):
                command.append(arg)
                continue
            if not arg.startswith("-"):
                need(actual_source is None, "extra input operand")
                actual_source = resolve(arg, directory)
                need(actual_source == file, "source operand")
                continue
            raise ValueError("unsupported compiler argument")
        need(tuple(machine_seen) == machine, "exact configured machine flags")
        need(compile_count == 1 and actual_source == file and obj in roster and obj not in seen, "compile identity")
        if cmake_makefile_output:
            need(type(row.get("output")) is str and not row["output"].startswith("/"), "actual output field")
        if "output" in row:
            base = build if cmake_makefile_output else directory
            need(resolve(row["output"], base) == obj, "output identity")
        expected_role = roster[obj]
        need(file == expected_role["source"] and argv[0] == compiler[expected_role["language"]], "role mismatch")
        if standard is not None:
            need(("++" in standard) == (expected_role["language"] == "cxx"), "language standard mismatch")
        seen.add(obj)
        result.append(
            (
                obj,
                {
                    "source": file,
                    "target": expected_role["target"],
                    "language": expected_role["language"],
                    "directory": directory,
                    "arguments": command,
                },
            )
        )
    need(seen == set(roster), "incomplete selected coverage")
    result.sort(key=lambda t: t[0])
    rows = []
    for number, (obj, row) in enumerate(result):
        # This is controlled analyzer-only argv; never pass through the original executable or command string.
        out = reports + f"/unit-{number:05d}.sarif"
        rows.append(
            {
                "source": row["source"],
                "target": row["target"],
                "object": obj,
                "directory": row["directory"],
                "report": out,
                "argv": [
                    compiler[row["language"]],
                    *row["arguments"],
                    "--analyze",
                    "-Xanalyzer",
                    "-analyzer-output=sarif",
                    "-o",
                    out,
                    row["source"],
                ],
            }
        )
    return {
        "selected_units": len(rows),
        "rows": rows,
        "state": "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION",
        "whole_repository_coverage": "UNASSESSED",
    }
