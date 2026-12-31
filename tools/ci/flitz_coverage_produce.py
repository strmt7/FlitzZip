"""Shared hosted Flitz coverage producer. Source/build jobs only; never uploads."""

import argparse
import errno
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path, PurePosixPath

MIB = 1024 * 1024
GIB = 1024 * MIB
NATIVE = set(
    [
        ".c",
        ".cc",
        ".cpp",
        ".cxx",
        ".h",
        ".hh",
        ".hpp",
        ".hxx",
        ".inc",
        ".ipp",
        ".inl",
        ".tpp",
        ".ixx",
        ".cppm",
        ".hip",
        ".cu",
        ".cuh",
        ".s",
        ".asm",
        ".rc",
        ".hlsl",
        ".cl",
        ".glsl",
        ".comp",
        ".slang",
    ]
)
PYTHON = {".py", ".pyw"}
OTHER = set(
    [".cs", ".rs", ".ps1", ".sh", ".bash", ".cmd", ".bat", ".js", ".ts", ".jsx", ".tsx", ".cmake", ".yml", ".yaml"]
)
CLASSES = {"maintained", "test", "vendor", "generated", "other"}
MAX_FILES = 12000
MAX_FILE = 16 * MIB
CMAKE_IMAGE_VERSIONS = {"20261214.36.1": "4.5.1", "20261220.41.1": "4.5.2"}


class Hold(ValueError):
    """Known precondition or metadata refusal; not a coverage claim."""


SAFE_HOLD_REASONS = frozenset(
    {
        "artifact-roster",
        "capture-after-child",
        "cmake-default-all",
        "default-artifact-missing",
        "default-input-alias",
        "default-input-wire",
        "nondefault-artifact-present",
        "nondefault-registered-target",
        "ninja-deps-nondefault",
        "ctest-command-directory",
        "graph-post",
        "child-nonzero",
        "class",
        "classes",
        "cmake-image",
        "cmake-version",
        "commit-bind",
        "compiler",
        "config-canonical",
        "config-git-role",
        "config-post",
        "config-role",
        "config-schema",
        "configuration",
        "coverage-exclusion-marker",
        "coverage-flag-roster",
        "ctest-count",
        "ctest-roster",
        "ctest-schema",
        "deadline",
        "definition",
        "direct-arguments",
        "direct-case-duplicate",
        "direct-dep-empty",
        "direct-dep-role",
        "direct-dep-root",
        "direct-dep-spelling",
        "direct-duplicate-target",
        "direct-empty",
        "direct-enabled-single-target",
        "direct-flags",
        "direct-link",
        "direct-macro",
        "direct-main-dep",
        "direct-name",
        "direct-platform",
        "direct-source-role",
        "direct-sources",
        "direct-targets",
        "disabled-registered-test",
        "disk-after-child",
        "disk-before-child",
        "disk-gate",
        "duplicate-class",
        "duplicate-key",
        "duplicate-object",
        "duplicate-target",
        "enabled-lanes-empty",
        "export-diagnostic",
        "file-api-index",
        "file-changed",
        "file-shape",
        "fresh-disk",
        "fresh-output",
        "git-attrs-eol",
        "git-attrs-roster",
        "git-attrs-text",
        "git-attrs-wire",
        "git-crlf-shape",
        "git-format",
        "git-index-stage",
        "git-roster",
        "hosted-required",
        "instrumented-empty",
        "junit-fail",
        "junit-incomplete",
        "junit-roster",
        "junit-status",
        "junit-unexpected-skip",
        "junit-unsafe",
        "lane",
        "lane-missing",
        "lane-not-admitted",
        "lane-platform",
        "lcov-alias-collision",
        "lcov-lines",
        "lcov-unbound-source",
        "maintained-compiled-empty",
        "matrix-options",
        "merge-diagnostic",
        "metadata-command",
        "missing-instrumentation",
        "model-root",
        "native-SDK-env",
        "native-lanes",
        "native-options",
        "ninja-deps-count",
        "ninja-deps-header",
        "ninja-deps-row",
        "ninja-version",
        "object-changed",
        "object-post",
        "object-profile-byte-cap",
        "object-shape",
        "object-short-read",
        "path-components",
        "path-identity",
        "path-syntax",
        "profile-byte-cap",
        "profile-count",
        "profile-name",
        "profile-post",
        "profile-runtime",
        "python-lane",
        "response-argument",
        "run-bind",
        "schema-fields",
        "source-dir",
        "source-empty",
        "source-mode",
        "source-post",
        "source-roster-cap",
        "stock-preflight",
        "stock-tool-missing",
        "stock-tool-shape",
        "stock-version",
        "string-list",
        "target-kind",
        "target-type",
        "tool",
        "tool-name",
        "tracked-source-byte-mismatch",
        "unclassified-code",
        "version",
        "write-readback",
    }
)


def diagnostic_reason(error):
    if isinstance(error, Hold):
        if len(error.args) == 1 and type(error.args[0]) is str and error.args[0] in SAFE_HOLD_REASONS:
            return error.args[0]
        return "hold-unclassified"
    if isinstance(error, subprocess.TimeoutExpired):
        return "stdlib-timeout"
    if isinstance(error, OSError):
        return "stdlib-os"
    if isinstance(error, ET.ParseError):
        return "stdlib-xml"
    if isinstance(error, ValueError):
        return "stdlib-value"
    if isinstance(error, TypeError):
        return "stdlib-type"
    if isinstance(error, KeyError):
        return "stdlib-key"
    if isinstance(error, IndexError):
        return "stdlib-index"
    return "stdlib-unclassified"


def require(ok, reason):
    if not ok:
        raise Hold(reason)


def json_pairs(items):
    result = {}
    for key, value in items:
        require(key not in result, "duplicate-key")
        result[key] = value
    return result


def decode(raw):
    return json.loads(raw, object_pairs_hook=json_pairs)


def wire(value):
    return (
        json.dumps(value, sort_keys=True, ensure_ascii=True, separators=(",", ":"), allow_nan=False).encode("ascii")
        + b"\n"
    )


def safe_name(value):
    require(
        type(value) is str and 0 < len(value) <= 1024 and re.fullmatch(r"[A-Za-z0-9._ +/@-]+", value) is not None,
        "path-syntax",
    )
    parts = value.split("/")
    require(all(p not in ("", ".", "..") and not p.endswith((" ", ".")) for p in parts), "path-components")
    return value


def inside(root, name):
    name = safe_name(name)
    p = root.joinpath(*name.split("/"))
    require(p.resolve(strict=True) == p and p.is_relative_to(root), "path-identity")
    return p


def immutable_file(path, cap=MAX_FILE):
    before = path.lstat()
    require(stat.S_ISREG(before.st_mode) and before.st_nlink == 1 and 0 <= before.st_size <= cap, "file-shape")
    with path.open("rb") as stream:
        raw = stream.read(before.st_size + 1)
        after = os.fstat(stream.fileno())
    require(
        len(raw) == before.st_size and identity(before) == identity(after) == identity(path.lstat()), "file-changed"
    )
    return raw


def identity(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_size, s.st_mtime_ns, s.st_ctime_ns)


def file_digest(path, cap=2 * GIB):
    before = path.lstat()
    require(stat.S_ISREG(before.st_mode) and 0 < before.st_size <= cap, "object-shape")
    digest = hashlib.sha256()
    total = 0
    with path.open("rb") as stream:
        while total < before.st_size:
            n = min(MIB, before.st_size - total)
            block = stream.read(n)
            require(len(block) == n, "object-short-read")
            digest.update(block)
            total += n
        require(stream.read(1) == b"" and identity(os.fstat(stream.fileno())) == identity(before), "object-changed")
    require(identity(path.lstat()) == identity(before), "object-changed")
    return {"bytes": total, "sha256": digest.hexdigest()}


def exclusive(path, data):
    with path.open("xb") as stream:
        stream.write(data)
        stream.flush()
    require(immutable_file(path, max(MAX_FILE, len(data))) == data, "write-readback")


def keyset(obj, names):
    require(type(obj) is dict and set(obj) == set(names.split()), "schema-fields")


def string_list(obj, cap=512):
    require(
        type(obj) is list
        and len(obj) <= cap
        and all(
            type(x) is str and 0 < len(x) <= 4096 and "\x00" not in x and "\n" not in x and "\r" not in x for x in obj
        ),
        "string-list",
    )
    return obj


def command_capture(argv, cwd, env, timeout=30, max_bytes=8 * MIB, input_bytes=None):
    # Only small metadata/catalog/version commands use memory capture.
    result = subprocess.run(
        argv,
        cwd=cwd,
        env=env,
        **({"stdin": subprocess.DEVNULL} if input_bytes is None else {"input": input_bytes}),
        capture_output=True,
        timeout=timeout,
        check=False,
    )
    require(
        result.returncode == 0 and len(result.stdout) <= max_bytes and len(result.stderr) <= MIB, "metadata-command"
    )
    return result.stdout


CHILD_PHASES = frozenset(
    {
        "configure",
        "build",
        "test",
        "direct-compile",
        "direct-link",
        "direct-run",
        "profdata",
        "export-empty",
        "export-measured",
    }
)


def child_diagnostic(raw):
    # Fixed categories only; no raw path, command, source excerpt, or diagnostic text.
    require(type(raw) is bytes and len(raw) <= 32 * MIB, "capture-after-child")
    names = (
        "cmake-error",
        "ninja-error",
        "compiler-missing-include",
        "compiler-fatal",
        "link-error",
        "compiler-error",
        "test-failure",
        "other",
    )
    counts = dict.fromkeys(names, 0)
    total = raw.count(b"\n") + bool(raw and not raw.endswith(b"\n"))
    rows = raw.split(b"\n", 256)[: min(total, 256)]
    first = None
    for line in rows:
        kind = "other"
        if 0 < len(line) <= 8192 and all(32 <= c < 127 or c == 9 for c in line):
            if line.startswith((b"CMake Error:", b"CMake Error at ")):
                kind = "cmake-error"
            elif line.startswith((b"ninja: error:", b"ninja: build stopped:")):
                kind = "ninja-error"
            elif b"fatal error:" in line and b"file not found" in line:
                kind = "compiler-missing-include"
            elif b"fatal error:" in line:
                kind = "compiler-fatal"
            elif b"undefined reference" in line or b"linker command failed" in line:
                kind = "link-error"
            elif b"error:" in line:
                kind = "compiler-error"
            elif b"tests failed" in line or line.startswith(b"The following tests FAILED:"):
                kind = "test-failure"
        if first is None:
            first = kind
        counts[kind] += 1
    return {
        "bytes": len(raw),
        "sha256": hashlib.sha256(raw).hexdigest(),
        "lines": total,
        "classified_lines": len(rows),
        "unclassified_tail_lines": total - len(rows),
        "first_category": first,
        "categories": counts,
    }


def tracked_compiler_diagnostic(raw, root, inventory):
    """Report only exact public tracked source locations and closed message shapes.

    The first 256 capture rows are bounded as in child_diagnostic. Never emit
    arbitrary compiler diagnostic text, external paths, command arguments,
    environment, notes, or source excerpts. A symbol is emitted only when
    it is a lexical token of the independently pinned public source body.
    """
    require(type(raw) is bytes and len(raw) <= 32 * MIB, "capture-after-child")
    result = []
    unbound = 0
    total = 0
    prefix = root.as_posix().encode("ascii") + b"/"
    patterns = (
        (b"use of undeclared identifier", "undeclared-identifier"),
        (b"unknown type name", "unknown-type"),
        (b"no member named", "missing-member"),
        (b"no matching function for call", "no-matching-call"),
        (b"no viable conversion", "no-viable-conversion"),
        (b"no viable overloaded", "no-viable-overload"),
        (b"cannot initialize", "cannot-initialize"),
        (b"cannot convert", "cannot-convert"),
        (b"invalid operands to binary expression", "invalid-operands"),
        (b"invalid conversion", "invalid-conversion"),
        (b"implicit conversion", "implicit-conversion"),
        (b"implicit instantiation", "implicit-instantiation"),
        (b"static assertion failed", "static-assertion"),
        (b"constexpr function never produces a constant expression", "constexpr-not-constant"),
        (b"constexpr evaluation hit maximum", "constexpr-budget"),
        (b"call to non-constexpr function", "non-constexpr-call"),
        (b"not a constant expression", "non-constant-expression"),
        (b"non-type template argument", "non-type-template-argument"),
        (b"template argument", "template-argument"),
        (b"candidate template ignored", "candidate-template"),
        (b"constraints not satisfied", "constraints"),
        (b"call to deleted", "deleted-call"),
        (b"call to implicitly-deleted", "deleted-call"),
        (b"call to", "invalid-call"),
        (b"reference to", "invalid-reference"),
        (b"expected ", "expected-syntax"),
        (b"invalid application of", "invalid-application"),
        (b"member access into incomplete type", "incomplete-type"),
        (b"incomplete type", "incomplete-type"),
        (b"variable has incomplete type", "incomplete-type"),
        (b"definition of", "invalid-definition"),
        (b"redefinition of", "redefinition"),
        (b"cannot use", "cannot-use"),
        (b"unsupported", "unsupported"),
        (b"coverage", "coverage-mapping"),
        (b"profile", "profile-instrumentation"),
        (b"file not found", "missing-include"),
    )
    for row in raw.split(b"\n", 256)[:256]:
        if not (b": error:" in row or b": fatal error:" in row):
            continue
        total += 1
        match = re.fullmatch(
            rb"([ -~]{1,2048}):([1-9][0-9]{0,8}):([1-9][0-9]{0,5}): (fatal )?error: ([ -~]{1,4096})", row
        )
        if match is None:
            unbound += 1
            continue
        path, line_raw, col_raw, fatal, message = match.groups()
        if path.startswith(prefix):
            path = path[len(prefix) :]
        if path.startswith(b"./"):
            path = path[2:]
        name = path.decode("ascii")
        entry = inventory.get(name)
        line, column = int(line_raw), int(col_raw)
        if (
            not isinstance(entry, dict)
            or entry.get("class") not in ("maintained", "test")
            or entry.get("language") != "native"
            or type(entry.get("lines")) is not int
            or type(entry.get("bytes")) is not int
            or not 0 < entry["bytes"] <= 16 * MIB
            or not isinstance(entry.get("sha256"), str)
            or re.fullmatch(r"[a-f0-9]{64}", entry["sha256"]) is None
            or not 1 <= line <= entry["lines"]
            or column > 4096
        ):
            unbound += 1
            continue
        if len(result) >= 16:
            continue
        try:
            source = immutable_file(inside(root, name), 16 * MIB)
            require(
                len(source) == entry["bytes"] and hashlib.sha256(source).hexdigest() == entry["sha256"],
                "source-post",
            )
        except (Hold, OSError, ValueError):
            unbound += 1
            continue
        category = "other-compiler-error"
        known_prefix = None
        for spelling, kind in patterns:
            if message.startswith(spelling):
                category, known_prefix = kind, spelling.decode("ascii").strip()
                break
        if category == "other-compiler-error" and b"cannot" in message and b"constexpr" in message:
            category = "constexpr-not-constant"
        option = re.search(rb" \[(-W(?:error,-W)?[a-z][a-z0-9-]{0,62})\]$", message)
        # A finite set of actual Clang warning groups, not an arbitrary token.
        # Unknown groups remain represented by the complete message hash.
        groups = (
            "sign-conversion",
            "conversion",
            "implicit-int-conversion",
            "shorten-64-to-32",
            "shadow",
            "deprecated",
            "deprecated-declarations",
            "uninitialized",
            "unused-private-field",
            "unused-variable",
            "unused-parameter",
            "format",
            "format-security",
            "return-type",
            "switch",
            "switch-enum",
            "pedantic",
            "extra-semi",
            "gnu-zero-variadic-macro-arguments",
        )
        admitted_options = {"-Werror"} | {prefix + group for group in groups for prefix in ("-W", "-Werror,-W")}
        candidate_option = option.group(1).decode("ascii") if option is not None else None
        warning = candidate_option if candidate_option in admitted_options else None
        symbol = None
        if category in ("undeclared-identifier", "unknown-type", "missing-member", "no-matching-call", "redefinition"):
            token = re.search(rb"'([A-Za-z_][A-Za-z0-9_]{0,63})'", message)
            if token is not None:
                candidate = token.group(1)
                if re.search(rb"(?<![A-Za-z0-9_])" + re.escape(candidate) + rb"(?![A-Za-z0-9_])", source):
                    symbol = candidate.decode("ascii")
        result.append(
            {
                "path": name,
                "line": line,
                "column": column,
                "fatal": fatal is not None,
                "category": category,
                "known_message_prefix": known_prefix,
                "public_source_symbol": symbol,
                "warning_option": warning,
                "message_bytes": len(message),
                "message_sha256": hashlib.sha256(message).hexdigest(),
            }
        )
    return {
        "potential_error_rows": total,
        "unbound_rows": unbound,
        "omitted_rows": total - unbound - len(result),
        "locations": result,
    }


def command_file(argv, cwd, env, stdout, stderr, timeout, min_free, phase, public_inventory=None):
    require(phase in CHILD_PHASES, "response-argument")
    # Dedicated disposable GitHub-hosted run, never an owner desktop. The job
    # timeout remains the outer bound; no successor on timeout or nonzero.
    require(shutil.disk_usage(stdout.parent).free >= min_free, "disk-before-child")
    with stdout.open("xb") as out, stderr.open("xb") as err:
        result = subprocess.run(
            argv, cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=err, timeout=timeout, check=False
        )
    if result.returncode != 0:
        details = {"phase": phase, "rc": result.returncode}
        for role, path in (("stderr", stderr), ("stdout", stdout)):
            try:
                # Fixed diagnostics plus optional normalized public tracked source locations.
                raw = immutable_file(path, 32 * MIB)
                details[role] = child_diagnostic(raw)
                if public_inventory is not None and phase in ("build", "direct-compile"):
                    details[role]["tracked_compiler"] = tracked_compiler_diagnostic(raw, cwd, public_inventory)
            except (Hold, OSError, ValueError):
                details[role] = {"unavailable": True}
        print("COVERAGE_CHILD_DIAGNOSTIC " + wire(details).decode("ascii").strip(), flush=True)
    require(result.returncode == 0, "child-nonzero")
    require(stdout.stat().st_size <= 128 * MIB and stderr.stat().st_size <= 32 * MIB, "capture-after-child")
    require(shutil.disk_usage(stdout.parent).free >= 2 * GIB, "disk-after-child")


def tool(name):
    require(type(name) is str and re.fullmatch(r"[A-Za-z0-9_.+-]+", name) is not None, "tool-name")
    found = shutil.which(name)
    require(found is not None, "stock-tool-missing")
    p = Path(found).absolute()
    require(p.resolve(strict=True).is_file(), "stock-tool-shape")
    # Preserve clang++ / clang-cl driver spelling; hash the resolved executable.
    return str(p)


def observed_version(raw, ninja=False):
    if ninja:
        values = [raw.decode("utf-8", "strict").strip()]
    else:
        banner = raw.decode("utf-8", "strict")
        values = re.findall(r"(?<![A-Za-z0-9.])(?:version\s+)(\d+\.\d+\.\d+)(?![.\d])", banner, re.I)
    if values and len(set(values)) == 1 and re.fullmatch(r"[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}", values[0]):
        return values[0]
    return None


def stock_preflight(opt, root, env):
    # Stock roles are fixed by the validated schema. Never echo executable paths or banners.
    roles = ("cc", "cxx", "cov", "profdata", "clang")
    expected = dict.fromkeys(roles, opt["llvm_version"])
    if opt["kind"] == "cmake":
        roles += ("cmake", "ctest", "ninja")
        expected["ninja"] = opt["ninja_version"]
        try:
            expected["cmake"] = expected["ctest"] = cmake_version(opt, env)
        except Hold:
            print("COVERAGE_STOCK role=cmake-image state=HOLD reason=cmake-image", flush=True)
    names = {}
    versions = {}
    for role in roles:
        actual = None
        try:
            names[role] = tool(opt["tools"][role])
            if role not in expected:
                raise Hold("cmake-image")
            raw = command_capture([names[role], "--version"], root, env, max_bytes=64 * 1024)
            actual = observed_version(raw, ninja=role == "ninja")
            if role == "ninja":
                require(actual == expected[role], "ninja-version")
            else:
                require(actual == expected[role], "stock-version")
            versions[role] = {
                "version": actual,
                "binary": file_digest(Path(names[role]).resolve(strict=True)),
            }
            if role != "ninja":
                versions[role]["banner_sha256"] = hashlib.sha256(raw).hexdigest()
        except (Hold, OSError, ValueError, TypeError, KeyError, IndexError, subprocess.TimeoutExpired) as error:
            print(
                f"COVERAGE_STOCK role={role} state=HOLD reason={diagnostic_reason(error)}"
                f" observed={actual or 'unassessed'}",
                flush=True,
            )
        else:
            print(f"COVERAGE_STOCK role={role} state=PASS observed={actual}", flush=True)
    require(set(versions) == set(roles), "stock-preflight")
    return names, versions


def config_read(path, admitted_raw=None):
    raw = immutable_file(path, MIB) if admitted_raw is None else admitted_raw
    cfg = decode(raw)
    require(wire(cfg) == raw, "config-canonical")
    keyset(cfg, "schema repo classes native_lanes python_lane")
    require(
        cfg["schema"] == "flitz-coverage-config-v1" and cfg["repo"] in ("FlitzZip", "FlitzFS", "FlitzRAM"),
        "config-schema",
    )
    require(type(cfg["classes"]) is list and 1 <= len(cfg["classes"]) <= 512, "classes")
    prefixes = set()
    for entry in cfg["classes"]:
        keyset(entry, "prefix class")
        require(entry["class"] in CLASSES, "class")
        prefix = entry["prefix"]
        safe_name(prefix[:-1] if prefix.endswith("/") else prefix)
        require(prefix not in prefixes, "duplicate-class")
        prefixes.add(prefix)
    require(type(cfg["native_lanes"]) is dict and 1 <= len(cfg["native_lanes"]) <= 64, "native-lanes")
    enabled_flags = set()
    for lane, options in cfg["native_lanes"].items():
        require(re.fullmatch(r"[a-z0-9][a-z0-9-]{0,62}", lane) is not None, "lane")
        keyset(
            options,
            "platform enabled kind compiler llvm_version cmake_version ninja_version tools definitions "
            "source_dir expected_skip_patterns min_free_gib timeout_seconds direct_targets",
        )
        require(options["platform"] in ("linux", "win32") and type(options["enabled"]) is bool, "lane-platform")
        if options["enabled"]:
            flag = lane if lane.endswith("-line-only") else lane + "-line-only"
            require(len(flag) <= 45 and flag not in enabled_flags, "coverage-flag-roster")
            enabled_flags.add(flag)
        require(options["compiler"] in ("clang", "clang-cl") and options["kind"] in ("cmake", "direct"), "compiler")
        require(type(options["direct_targets"]) is list and len(options["direct_targets"]) <= 64, "direct-targets")
        require(
            (options["kind"] == "cmake" and not options["direct_targets"])
            or (options["kind"] == "direct" and (options["direct_targets"] or not options["enabled"])),
            "target-kind",
        )
        if options["kind"] == "direct" and options["enabled"]:
            require(len(options["direct_targets"]) == 1, "direct-enabled-single-target")
        for target in options["direct_targets"]:
            keyset(target, "name sources link_flags arguments")
            require(re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,62}", target["name"]) is not None, "direct-name")
            require(type(target["sources"]) is list and 1 <= len(target["sources"]) <= 64, "direct-sources")
            for unit in target["sources"]:
                keyset(unit, "path includes defines flags")
                safe_name(unit["path"])
                for name in string_list(unit["includes"], 32):
                    if name != ".":
                        safe_name(name)
                for macro in string_list(unit["defines"], 32):
                    require(
                        re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*(=[A-Za-z0-9_.+-]+)?", macro) is not None, "direct-macro"
                    )
                require(
                    all(
                        x
                        in (
                            "-Wall",
                            "-Wextra",
                            "-Wpedantic",
                            "-Wconversion",
                            "-Wsign-conversion",
                            "-Wshadow",
                            "-Werror",
                            "-pthread",
                            "-fno-lto",
                        )
                        for x in string_list(unit["flags"], 16)
                    ),
                    "direct-flags",
                )
            require(all(x in ("-pthread", "-fno-lto") for x in string_list(target["link_flags"], 8)), "direct-link")
            require(type(target["arguments"]) is list and 1 <= len(target["arguments"]) <= 128, "direct-arguments")
            for args in target["arguments"]:
                string_list(args, 32)
        keyset(options["tools"], "cc cxx cov profdata cmake ctest ninja clang")
        for value in options["tools"].values():
            require(type(value) is str and re.fullmatch(r"[A-Za-z0-9_.+-]+", value) is not None, "tool")
        for k in ("llvm_version", "ninja_version"):
            require(type(options[k]) is str and re.fullmatch(r"\d+\.\d+\.\d+", options[k]) is not None, "version")
        cmake = options["cmake_version"]
        require(
            (type(cmake) is str and re.fullmatch(r"\d+\.\d+\.\d+", cmake) is not None)
            or (
                type(cmake) is dict
                and cmake == CMAKE_IMAGE_VERSIONS
                and options["platform"] == "linux"
                and options["kind"] == "cmake"
            ),
            "cmake-version",
        )
        require(options["source_dir"] == "." or safe_name(options["source_dir"]), "source-dir")
        string_list(options["definitions"], 128)
        for option in options["definitions"]:
            require(
                re.fullmatch(r"-D[A-Za-z0-9_]+=(?:ON|OFF|[A-Za-z0-9_.+-]+)", option) is not None
                and not option.startswith("-DCMAKE_"),
                "definition",
            )
        string_list(options["expected_skip_patterns"], 32)
        require(type(options["min_free_gib"]) is int and 8 <= options["min_free_gib"] <= 32, "disk-gate")
        require(type(options["timeout_seconds"]) is int and 60 <= options["timeout_seconds"] <= 7200, "deadline")
    # Python lane is separate package admission and an explicit tested script roster.
    keyset(cfg["python_lane"], "enabled version tested_scripts")
    require(type(cfg["python_lane"]["enabled"]) is bool and cfg["python_lane"]["version"] == "7.18.1", "python-lane")
    for path in string_list(cfg["python_lane"]["tested_scripts"], 256):
        safe_name(path)
    return cfg, hashlib.sha256(raw).hexdigest()


def cmake_version(options, env):
    value = options["cmake_version"]
    if type(value) is str:
        return value
    require(value == CMAKE_IMAGE_VERSIONS and env.get("ImageVersion") in value, "cmake-image")
    return value[env["ImageVersion"]]


def coverage_source_lists(inventory, candidates):
    maintained = sorted(p for p, r in inventory.items() if r["class"] == "maintained" and r["language"] == "native")
    compiled = sorted(set(candidates) & set(maintained))
    require(compiled, "maintained-compiled-empty")
    return maintained, compiled


def classify(name, config):
    p = PurePosixPath(name)
    suffix = p.suffix.lower()
    language = (
        "native"
        if suffix in NATIVE
        else "python"
        if suffix in PYTHON
        else ("other" if suffix in OTHER or p.name == "CMakeLists.txt" else None)
    )
    if language is None:
        return None
    matches = [
        row
        for row in config["classes"]
        if (name.startswith(row["prefix"]) if row["prefix"].endswith("/") else name == row["prefix"])
    ]
    require(matches, "unclassified-code")
    role = max(matches, key=lambda x: len(x["prefix"]))["class"]
    if language == "python" and role == "maintained" and (p.name.startswith("test_") or p.name.endswith("_test.py")):
        role = "test"
    return language, role


def parse_attributes(raw, paths):
    require(type(raw) is bytes and raw.endswith(b"\x00"), "git-attrs-wire")
    fields = raw[:-1].split(b"\x00")
    require(len(fields) == 6 * len(paths), "git-attrs-roster")
    result = {}
    for i, path in enumerate(paths):
        name = path.encode("ascii")
        got = fields[6 * i : 6 * i + 6]
        require(got[0] == got[3] == name and got[1] == b"text" and got[4] == b"eol", "git-attrs-roster")
        text, eol = got[2].decode("ascii"), got[5].decode("ascii")
        require(text in ("set", "unset", "auto", "unspecified"), "git-attrs-text")
        require(eol in ("lf", "crlf", "unset", "unspecified"), "git-attrs-eol")
        result[path] = {"text": text, "eol": eol}
    return result


def git_attributes(git, root, env, paths):
    require(paths and len(paths) == len(set(paths)) and len(paths) <= MAX_FILES, "git-attrs-roster")
    for path in paths:
        safe_name(path)
    raw = command_capture(
        [git, "check-attr", "--cached", "-z", "--stdin", "text", "eol"],
        root,
        env,
        max_bytes=16 * MIB,
        input_bytes=b"".join(path.encode("ascii") + b"\x00" for path in paths),
    )
    return parse_attributes(raw, paths)


def tracked_body(body, native, fmt, attrs):
    def oid(data):
        prefix = b"blob " + str(len(data)).encode("ascii") + b"\x00"
        return hashlib.new(fmt, prefix + data, usedforsecurity=False).hexdigest()

    canonical = body
    normalization = "raw"
    if oid(body) != native:
        require(attrs["text"] in ("set", "auto") and attrs["eol"] == "crlf", "tracked-source-byte-mismatch")
        canonical = body.replace(b"\r\n", b"\n")
        require(canonical != body and b"\r" not in canonical and b"\x00" not in body, "git-crlf-shape")
        require(canonical.replace(b"\n", b"\r\n") == body, "git-crlf-shape")
        require(oid(canonical) == native, "tracked-source-byte-mismatch")
        normalization = "explicit-crlf"
    return canonical, {
        "git_attributes": attrs,
        "normalization": normalization,
        "native_bytes": len(canonical),
        "native_sha256": hashlib.sha256(canonical).hexdigest(),
    }


def tracked_config(root, name, env):
    require(name == "tools/ci/flitz_coverage_config.json", "config-role")
    git = tool("git")
    fmt = command_capture([git, "rev-parse", "--show-object-format"], root, env).decode().strip()
    require(fmt == "sha1", "git-format")
    raw = command_capture([git, "ls-files", "--stage", "-z", "--", name], root, env)
    require(raw.count(b"\x00") == 1 and raw.endswith(name.encode("ascii") + b"\x00"), "config-git-role")
    info, path = raw[:-1].split(b"\t", 1)
    mode, digest, stage = info.decode("ascii").split(" ")
    require(
        path == name.encode("ascii")
        and mode == "100644"
        and stage == "0"
        and re.fullmatch(r"[a-f0-9]{40}", digest) is not None,
        "config-git-role",
    )
    attrs = git_attributes(git, root, env, [name])[name]
    body = immutable_file(inside(root, name), MIB)
    return tracked_body(body, digest, fmt, attrs)[0]


def source_inventory(root, cfg, env):
    git = tool("git")
    fmt = command_capture([git, "rev-parse", "--show-object-format"], root, env).decode().strip()
    require(fmt == "sha1", "git-format")
    head = command_capture([git, "rev-parse", "HEAD"], root, env).decode().strip()
    require(
        re.fullmatch(r"[a-f0-9]{40}", head) is not None
        and head == env.get("FLITZ_COVERAGE_HEAD", env.get("GITHUB_SHA")),
        "commit-bind",
    )
    raw = command_capture([git, "ls-files", "--stage", "-z"], root, env, max_bytes=16 * MIB)
    require(raw.endswith(b"\x00"), "git-roster")
    roles = {}
    names = set()
    for item in raw[:-1].split(b"\x00"):
        info, name_raw = item.split(b"\t", 1)
        mode, digest, stage = info.decode("ascii").split(" ")
        name = name_raw.decode("utf-8", "strict")
        require(
            stage == "0" and name not in names and re.fullmatch(r"[a-f0-9]{40}", digest) is not None,
            "git-index-stage",
        )
        names.add(name)
        role = classify(name, cfg)
        if role is None:
            continue
        safe_name(name)
        require(len(roles) < MAX_FILES, "source-roster-cap")
        roles[name] = (mode, digest, *role)
    require(roles, "source-empty")
    attributes = git_attributes(git, root, env, sorted(roles))
    source = {}
    for name, (mode, digest, language, classification) in roles.items():
        attrs = attributes[name]
        if classification in ("vendor", "generated"):
            # Native object ID and explicit class only; do not read vendor/generated body.
            source[name] = {
                "path": name,
                "git": digest,
                "class": classification,
                "language": language,
                "sha256": None,
                "bytes": None,
                "lines": None,
                "git_attributes": attrs,
                "normalization": None,
                "native_sha256": None,
                "native_bytes": None,
            }
            continue
        require(mode in ("100644", "100755"), "source-mode")
        body = immutable_file(inside(root, name))
        _, native_evidence = tracked_body(body, digest, fmt, attrs)
        if language == "native" and classification == "maintained":
            require(b"LCOV_EXCL_" not in body, "coverage-exclusion-marker")
        source[name] = {
            "path": name,
            "git": digest,
            "class": classification,
            "language": language,
            "sha256": hashlib.sha256(body).hexdigest(),
            "bytes": len(body),
            "lines": body.count(b"\n") + bool(body and not body.endswith(b"\n")),
            **native_evidence,
        }
    return head, source


PHASES = frozenset(
    {
        "stock",
        "source-inventory",
        "configure",
        "build",
        "ninja-default",
        "ctest-roster",
        "cmake-graph",
        "ninja-deps",
        "test",
        "junit",
        "profile-inventory",
        "profdata",
        "export-empty",
        "export-measured",
        "source-post",
        "config-post",
        "object-post",
    }
)
OS_ERRNOS = frozenset({"ENOENT", "ENOTDIR", "EACCES", "EPERM", "ENOSPC", "EMFILE", "ENFILE", "ELOOP", "EIO"})


def os_diagnostic(error, phase):
    require(phase in PHASES and isinstance(error, OSError), "response-argument")
    name = errno.errorcode.get(error.errno)
    return {"phase": phase, "errno": name if name in OS_ERRNOS else "OTHER"}


def phase_call(phase, fn, *args, **kwargs):
    require(phase in PHASES, "response-argument")
    print("COVERAGE_PHASE_BEGIN phase=" + phase, flush=True)
    try:
        result = fn(*args, **kwargs)
    except OSError as error:
        print("COVERAGE_OS_DIAGNOSTIC " + wire(os_diagnostic(error, phase)).decode("ascii").strip(), flush=True)
        raise
    print("COVERAGE_PHASE_DONE phase=" + phase, flush=True)
    return result


def build_relative(build, path, cwd=None):
    p = Path(path)
    if not p.is_absolute():
        p = (build if cwd is None else cwd) / p
    p = Path(os.path.normpath(p))
    if p == build or not p.is_relative_to(build):
        return None
    return p.relative_to(build).as_posix()


def ninja_default_inputs(raw, build):
    # Ninja 1.13.2: sorted transitive non-phony inputs with -E -0 all.
    require(type(raw) is bytes and 0 < len(raw) <= 64 * MIB and raw.endswith(b"\x00"), "default-input-wire")
    rows = raw[:-1].split(b"\x00")
    require(
        0 < len(rows) <= 200000
        and rows == sorted(set(rows))
        and all(row and b"\r" not in row and b"\n" not in row for row in rows),
        "default-input-wire",
    )
    inputs = set()
    for row in rows:
        rel = build_relative(build, row.decode("utf-8", "strict"))
        if rel is None:
            continue
        rel = safe_name(rel)
        require(rel not in inputs, "default-input-alias")
        inputs.add(rel)
    require(inputs, "default-input-wire")
    return inputs, {"input_count": len(rows), "input_sha256": hashlib.sha256(raw).hexdigest()}


def default_build_inputs(ninja, build, env):
    raw = immutable_file(inside(build, "build.ninja"), 64 * MIB)
    require(
        [line for line in raw.splitlines() if line.startswith(b"default ")] == [b"default all"], "cmake-default-all"
    )
    inputs = command_capture(
        [ninja, "-C", str(build), "-t", "inputs", "-E", "-0", "all"], build, env, timeout=120, max_bytes=64 * MIB
    )
    files, evidence = ninja_default_inputs(inputs, build)
    evidence["build_ninja_sha256"] = hashlib.sha256(raw).hexdigest()
    return files, evidence


def artifact_present(build, name):
    try:
        (build / name).lstat()
    except FileNotFoundError:
        return False
    return True


def graph_target_evidence(label, target_roles, artifacts, status):
    # No generated target path or label is published: name digest only.
    return {
        "target_sha256": hashlib.sha256(label.encode("utf-8", "strict")).hexdigest(),
        "source_roles": sorted(target_roles),
        "artifact_count": len(artifacts),
        "status": status,
    }


def graph_refusal(label, target_roles, artifacts, reason):
    row = graph_target_evidence(label, target_roles, artifacts, reason)
    print("COVERAGE_GRAPH_DIAGNOSTIC " + wire(row).decode("ascii").strip(), flush=True)
    raise Hold(reason)


def graph(build, source, root, default_inputs, registered_refs):
    reply = build / ".cmake" / "api" / "v1" / "reply"
    indexes = sorted(reply.glob("index-*.json"))
    require(len(indexes) == 1, "file-api-index")
    index = decode(immutable_file(indexes[0]))
    model = decode(immutable_file(inside(reply, index["reply"]["codemodel-v2"]["jsonFile"])))
    configs = model["configurations"]
    require(len(configs) == 1 and configs[0]["name"] == "Release", "configuration")
    model_source = Path(model["paths"]["source"]).resolve(strict=True)
    require(
        model_source.is_relative_to(root) and Path(model["paths"]["build"]).resolve(strict=True) == build, "model-root"
    )
    objects, compiled, targets, evidence = {}, set(), set(), []
    for row in configs[0]["targets"]:
        target = decode(immutable_file(inside(reply, row["jsonFile"])))
        label = target["name"]
        require(type(label) is str and 0 < len(label) <= 1024 and label not in targets, "duplicate-target")
        targets.add(label)
        target_roles = set()
        for item in target.get("sources", []):
            i = item.get("compileGroupIndex")
            if i is None:
                continue
            group = target["compileGroups"][i]
            if group["language"] not in ("C", "CXX"):
                continue
            path = Path(item["path"])
            # Configured unbuilt generated sources need not already exist.
            p = Path(os.path.normpath(path if path.is_absolute() else model_source / path))
            rel = p.relative_to(root).as_posix() if p.is_relative_to(root) else None
            if rel not in source or source[rel]["class"] not in ("maintained", "test"):
                continue
            inside(root, rel)
            flags = " ".join(x["fragment"] for x in group.get("compileCommandFragments", []))
            require("-fprofile-instr-generate" in flags and "-fcoverage-mapping" in flags, "missing-instrumentation")
            target_roles.add(rel)
        if not target_roles:
            continue
        if target["type"] == "OBJECT_LIBRARY":
            # Configured roles alone do not prove compilation; fresh Ninja
            # dependency records below prove actual default object inputs.
            evidence.append(graph_target_evidence(label, target_roles, [], "object-library-deps-only"))
            continue
        require(target["type"] in ("EXECUTABLE", "SHARED_LIBRARY", "MODULE_LIBRARY", "STATIC_LIBRARY"), "target-type")
        artifacts = sorted(
            safe_name(art["path"])
            for art in target.get("artifacts", [])
            if not (target["type"] in ("SHARED_LIBRARY", "MODULE_LIBRARY") and art["path"].endswith(".lib"))
        )
        require(artifacts and len(artifacts) == len(set(artifacts)), "artifact-roster")
        present = {name for name in artifacts if artifact_present(build, name)}
        if not (set(artifacts) & default_inputs):
            if set(artifacts) & registered_refs:
                graph_refusal(label, target_roles, artifacts, "nondefault-registered-target")
            if present:
                graph_refusal(label, target_roles, artifacts, "nondefault-artifact-present")
            evidence.append(graph_target_evidence(label, target_roles, artifacts, "configured-not-default"))
            continue
        if present != set(artifacts):
            graph_refusal(label, target_roles, artifacts, "default-artifact-missing")
        compiled.update(target_roles)
        for name in artifacts:
            require(name not in objects, "duplicate-object")
            objects[name] = {"path": name, **file_digest(inside(build, name))}
        evidence.append(graph_target_evidence(label, target_roles, artifacts, "default-built"))
    require(compiled and objects, "instrumented-empty")
    return sorted(compiled), objects, sorted(evidence, key=lambda row: row["target_sha256"])


def dependency_closure(raw, build, root, inventory, compiled, default_inputs=None):
    # Ninja -t deps prints one bounded block per object and the exact count.
    # Only current tracked known source paths join; system/vendor paths are
    # private build metadata, never emitted to the upload. No guessed header.
    lines = raw.decode("utf-8", "strict").splitlines()
    i = 0
    result = set(compiled)
    while i < len(lines):
        header = lines[i]
        i += 1
        if not header:
            continue
        m = re.fullmatch(r"(.+): #deps (\d+), deps mtime (\d+) \(VALID\)", header)
        require(m is not None, "ninja-deps-header")
        if default_inputs is not None:
            name = build_relative(build, m.group(1))
            require(name in default_inputs, "ninja-deps-nondefault")
            inside(build, name)
        n = int(m.group(2))
        require(0 <= n <= 20000 and i + n <= len(lines), "ninja-deps-count")
        for line in lines[i : i + n]:
            require(line.startswith("    "), "ninja-deps-row")
            dep = Path(line[4:])
            p = (build / dep).resolve(strict=True) if not dep.is_absolute() else dep.resolve(strict=True)
            if p.is_relative_to(root):
                name = p.relative_to(root).as_posix()
                if name in inventory and inventory[name]["class"] in ("maintained", "test"):
                    result.add(name)
        i += n
    return sorted(result)


def direct_closure(dep, root, inventory):
    # Fresh direct GNU-syntax Clang -MMD file; exact paths with no escaped whitespace
    # for the admitted maintained direct target. Any new unsupported spelling HOLD.
    raw = immutable_file(dep, MIB).decode("utf-8", "strict").replace("\\\n", " ")
    require(raw.count(":") == 1 and "\\" not in raw, "direct-dep-spelling")
    _, items = raw.split(":", 1)
    known = []
    for value in items.split():
        p = Path(value)
        p = (root / p).resolve(strict=True) if not p.is_absolute() else p.resolve(strict=True)
        require(p.is_relative_to(root), "direct-dep-root")
        key = p.relative_to(root).as_posix()
        require(key in inventory, "direct-dep-role")
        known.append(key)
    require(known, "direct-dep-empty")
    return known


def ctest_catalog(parsed, build, expected_skip_patterns):
    require(parsed["kind"] == "ctestInfo" and parsed["version"]["major"] == 1, "ctest-schema")
    roster, registered_refs = {}, set()
    for row in parsed["tests"]:
        name = row["name"]
        require(
            re.fullmatch(r"[A-Za-z0-9_.:+-]{1,256}", name) is not None and name not in roster and row.get("command"),
            "ctest-roster",
        )
        props = {p["name"]: p["value"] for p in row.get("properties", [])}
        require(not props.get("DISABLED", False), "disabled-registered-test")
        command = string_list(row["command"], 4096)
        cwd = props.get("WORKING_DIRECTORY", str(build))
        require(
            type(cwd) is str and cwd and not any(c in cwd for c in ("\x00", "\r", "\n")),
            "ctest-command-directory",
        )
        cwd = Path(cwd)
        cwd = Path(os.path.normpath(cwd if cwd.is_absolute() else build / cwd))
        for value in command:
            path = build_relative(build, value, cwd)
            if path is not None:
                registered_refs.add(path)
        pattern = props.get("SKIP_REGULAR_EXPRESSION", [])
        if isinstance(pattern, str):
            pattern = [pattern]
        expected = any(x in expected_skip_patterns for x in pattern)
        roster[name] = expected
    require(0 < len(roster) <= 2000, "ctest-count")
    return roster, registered_refs


def test_roster(ctest, build, env, expected_skip_patterns):
    parsed = decode(
        command_capture(
            [ctest, "--test-dir", str(build), "-C", "Release", "--show-only=json-v1"], build, env, max_bytes=16 * MIB
        )
    )
    return ctest_catalog(parsed, build, expected_skip_patterns)


def junit_results(path, roster):
    body = immutable_file(path, 64 * MIB)
    require(b"<!DOCTYPE" not in body and b"<!ENTITY" not in body, "junit-unsafe")
    root = ET.fromstring(body)
    passed, skipped, seen = [], [], set()
    for row in root.iter("testcase"):
        name = row.get("name")
        require(name in roster and name not in seen, "junit-roster")
        seen.add(name)
        require(row.find("failure") is None and row.find("error") is None, "junit-fail")
        if row.find("skipped") is not None:
            require(roster[name], "junit-unexpected-skip")
            skipped.append(name)
        else:
            require(row.get("status", "run") == "run", "junit-status")
            passed.append(name)
    require(seen == set(roster) and passed, "junit-incomplete")
    return sorted(passed), sorted(skipped)


def export_diagnostic(raw, phase):
    # LLVM 22.1.2 CodeCoverage.cpp known scalar warning forms only.
    # Never emit diagnostic text or path, even if it matches these forms.
    require(type(raw) is bytes and len(raw) <= 32 * MIB, "capture-after-child")
    require(phase in ("empty", "coverage.raw"), "response-argument")
    categories = {
        "mismatched-functions": 0,
        "profile-stale": 0,
        "source-missing": 0,
        "other-warning": 0,
        "other-error": 0,
        "unclassified": 0,
    }
    total = raw.count(b"\n") + bool(raw and not raw.endswith(b"\n"))
    rows = raw.split(b"\n", 256)[: min(total, 256)]
    first = None
    mismatched_functions = 0
    for line in rows:
        kind = "unclassified"
        if 0 < len(line) <= 4096 and all(32 <= c < 127 for c in line):
            match = re.fullmatch(rb"warning: ([1-9][0-9]{0,9}) functions have mismatched data", line)
            if match and int(match[1]) <= 0xFFFFFFFF:
                kind = "mismatched-functions"
                mismatched_functions += int(match[1])
            elif re.fullmatch(rb"warning: .+: profile data may be out of date - object is newer", line):
                kind = "profile-stale"
            elif re.fullmatch(rb"warning: .+: Source file doesn't exist, proceeded by ignoring it\.", line):
                kind = "source-missing"
            elif line.startswith(b"warning: "):
                kind = "other-warning"
            elif line.startswith(b"error: "):
                kind = "other-error"
        if first is None:
            first = kind
        categories[kind] += 1
    return {
        "phase": "empty" if phase == "empty" else "measured",
        "bytes": len(raw),
        "sha256": hashlib.sha256(raw).hexdigest(),
        "lines": total,
        "classified_lines": len(rows),
        "unclassified_tail_lines": total - len(rows),
        "first_category": first,
        "categories": categories,
        "mismatched_functions_in_classified_rows": mismatched_functions,
    }


def native(root, work, cfg, lane, config_pin, env):
    require(lane in cfg["native_lanes"], "lane-missing")
    opt = cfg["native_lanes"][lane]
    require(opt["enabled"] and sys.platform == opt["platform"], "lane-not-admitted")
    gate = opt["min_free_gib"] * GIB
    require(shutil.disk_usage(work).free >= gate, "fresh-disk")
    names, versions = phase_call("stock", stock_preflight, opt, root, env)
    head, inventory = phase_call("source-inventory", source_inventory, root, cfg, env)
    default_graph_evidence = None
    build = work / "build"
    build.mkdir()
    if opt["kind"] == "cmake":
        query = build / ".cmake" / "api" / "v1" / "query"
        query.mkdir(parents=True)
        exclusive(query / "codemodel-v2", b"")
    source_dir = root if opt["source_dir"] == "." else inside(root, opt["source_dir"])
    if opt["compiler"] == "clang-cl":
        require(env.get("INCLUDE") and env.get("LIB") and env.get("LIBPATH"), "native-SDK-env")
        resource = Path(command_capture([names["clang"], "--print-resource-dir"], root, env).decode().strip()).resolve(
            strict=True
        )
        runtime = resource / "lib" / "windows"
        require((runtime / "clang_rt.profile-x86_64.lib").is_file(), "profile-runtime")
        flags = "/clang:-fprofile-instr-generate /clang:-fcoverage-mapping"
        release = "/O1"
        link = '/LIBPATH:"' + str(runtime) + '"'
    else:
        flags = "-fprofile-instr-generate -fcoverage-mapping"
        release = "-O1"
        link = "-fprofile-instr-generate"
    deadline = opt["timeout_seconds"]
    profiles = work / "profiles"
    profiles.mkdir()
    testenv = dict(env, LLVM_PROFILE_FILE=str(profiles / "%m-%p.profraw"))
    if opt["kind"] == "cmake":
        configure = [
            names["cmake"],
            "-S",
            str(source_dir),
            "-B",
            str(build),
            "-G",
            "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_MAKE_PROGRAM=" + names["ninja"],
            "-DCMAKE_C_COMPILER=" + names["cc"],
            "-DCMAKE_CXX_COMPILER=" + names["cxx"],
            "-DCMAKE_C_FLAGS=" + flags,
            "-DCMAKE_CXX_FLAGS=" + flags,
            "-DCMAKE_C_FLAGS_RELEASE=" + release,
            "-DCMAKE_CXX_FLAGS_RELEASE=" + release,
            "-DCMAKE_EXE_LINKER_FLAGS=" + link,
            "-DCMAKE_SHARED_LINKER_FLAGS=" + link,
            "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
            *opt["definitions"],
        ]
        phase_call(
            "configure",
            command_file,
            configure,
            root,
            env,
            work / "configure.out",
            work / "configure.err",
            min(300, deadline),
            gate,
            "configure",
        )
        phase_call(
            "build",
            command_file,
            [names["cmake"], "--build", str(build), "--config", "Release", "--parallel", "2"],
            root,
            env,
            work / "build.out",
            work / "build.err",
            deadline,
            gate,
            "build",
            inventory,
        )
        default_inputs, default_graph_evidence = phase_call(
            "ninja-default", default_build_inputs, names["ninja"], build, env
        )
        roster, registered_refs = phase_call(
            "ctest-roster", test_roster, names["ctest"], build, env, opt["expected_skip_patterns"]
        )
        compiled, objects, graph_rows = phase_call(
            "cmake-graph", graph, build, inventory, root, default_inputs, registered_refs
        )
        default_graph_evidence["instrumented_targets"] = graph_rows
        default_graph_evidence["counts"] = {
            status: sum(row["status"] == status for row in graph_rows)
            for status in ("default-built", "configured-not-default", "object-library-deps-only")
        }
        print("COVERAGE_DEFAULT_GRAPH " + wire(default_graph_evidence["counts"]).decode("ascii").strip(), flush=True)
        deps = phase_call(
            "ninja-deps",
            command_capture,
            [names["ninja"], "-C", str(build), "-t", "deps"],
            build,
            env,
            timeout=120,
            max_bytes=64 * MIB,
        )
        compiled = phase_call("ninja-deps", dependency_closure, deps, build, root, inventory, compiled, default_inputs)
        junit = work / "junit.xml"
        phase_call(
            "test",
            command_file,
            [
                names["ctest"],
                "--test-dir",
                str(build),
                "-C",
                "Release",
                "--output-on-failure",
                "--output-junit",
                str(junit),
                "--timeout",
                "120",
                "--parallel",
                "1",
                "--no-tests=error",
            ],
            root,
            testenv,
            work / "test.out",
            work / "test.err",
            deadline,
            2 * GIB,
            "test",
        )
        passed, skipped = phase_call("junit", junit_results, junit, roster)
        after_inputs, after_graph = phase_call("ninja-default", default_build_inputs, names["ninja"], build, env)
        require(
            after_inputs == default_inputs and all(default_graph_evidence[k] == v for k, v in after_graph.items()),
            "graph-post",
        )
    else:
        require(sys.platform == "linux" and opt["compiler"] == "clang", "direct-platform")
        objects = {}
        compiled_set = set()
        roster = {}
        passed = []
        skipped = []
        for target in opt["direct_targets"]:
            name = target["name"]
            td = build / name
            require(not td.exists(), "direct-duplicate-target")
            td.mkdir()
            obj = []
            for i, unit in enumerate(target["sources"]):
                source = inside(root, unit["path"])
                require(
                    unit["path"] in inventory and inventory[unit["path"]]["class"] in ("maintained", "test"),
                    "direct-source-role",
                )
                out = td / f"tu{i}.o"
                dep = td / f"tu{i}.d"
                is_c = source.suffix.lower() == ".c"
                cmd = [
                    names["cc" if is_c else "cxx"],
                    "-std=c17" if is_c else "-std=c++20",
                    "-O1",
                    "-fno-lto",
                    "-fprofile-instr-generate",
                    "-fcoverage-mapping",
                    *unit["flags"],
                    *["-I" + str(root if p == "." else inside(root, p)) for p in unit["includes"]],
                    *["-D" + x for x in unit["defines"]],
                    "-MMD",
                    "-MF",
                    str(dep),
                    "-c",
                    str(source),
                    "-o",
                    str(out),
                ]
                command_file(
                    cmd,
                    root,
                    env,
                    td / f"compile{i}.out",
                    td / f"compile{i}.err",
                    min(deadline, 300),
                    2 * GIB,
                    "direct-compile",
                    inventory,
                )
                compiled_set.update(direct_closure(dep, root, inventory))
                require(unit["path"] in compiled_set, "direct-main-dep")
                obj.append(str(out))
            exe = td / "test"
            command_file(
                [names["cxx"], "-fprofile-instr-generate", "-fno-lto", *target["link_flags"], *obj, "-o", str(exe)],
                root,
                env,
                td / "link.out",
                td / "link.err",
                min(deadline, 300),
                2 * GIB,
                "direct-link",
            )
            path = exe.relative_to(build).as_posix()
            objects[path] = {"path": path, **file_digest(exe)}
            for i, args in enumerate(target["arguments"]):
                case = name + ":" + str(i)
                require(case not in roster, "direct-case-duplicate")
                roster[case] = False
                command_file(
                    [str(exe), *args],
                    root,
                    testenv,
                    td / f"case{i}.out",
                    td / f"case{i}.err",
                    min(deadline, 120),
                    2 * GIB,
                    "direct-run",
                )
                passed.append(case)
        require(objects and compiled_set and passed, "direct-empty")
        compiled = sorted(compiled_set)
    raws = phase_call("profile-inventory", lambda: sorted(profiles.iterdir()))
    require(0 < len(raws) <= 4000, "profile-count")
    profile_pins = {}
    total = 0
    for p in raws:
        require(re.fullmatch(r"[A-Za-z0-9_-]+\.profraw", p.name) is not None, "profile-name")
        profile_pins[p.name] = file_digest(p, 64 * MIB)
        total += profile_pins[p.name]["bytes"]
        require(total <= 512 * MIB, "profile-byte-cap")
    merged = build / "merged.profdata"
    # Profile list file avoids Windows command-length assumptions.
    exclusive(work / "profiles.list", ("\n".join(str(p) for p in raws) + "\n").encode("utf-8"))
    phase_call(
        "profdata",
        command_file,
        [
            names["profdata"],
            "merge",
            "-num-threads=1",
            "-failure-mode=any",
            "-f",
            str(work / "profiles.list"),
            "-o",
            str(merged),
        ],
        root,
        env,
        work / "merge.out",
        work / "merge.err",
        180,
        2 * GIB,
        "profdata",
    )
    require((work / "merge.err").stat().st_size == 0, "merge-diagnostic")
    require({p.name: file_digest(p, 64 * MIB) for p in raws} == profile_pins, "profile-post")
    merged_pin = file_digest(merged, 512 * MIB)
    # Scope includes all mapped maintained C/C++/GPU files but not other roles;
    # vendor/test/generated mapping is excluded by an explicit allowlist, not a heuristic.
    maintained, compiled = coverage_source_lists(inventory, compiled)
    # Explicit LLVM -sources may emit a zero record for every requested file,
    # even when no mapping exists. Ask only for dependency-proven compiled
    # maintained roles. Keep the entire maintained inventory and complement.
    files = [str(inside(root, p)) for p in compiled]
    obs = [str(inside(build, p)) for p in sorted(objects)]
    common = [
        names["cov"],
        "export",
        "-format=lcov",
        "-num-threads=1",
        "-debuginfod=false",
        obs[0],
        *[x for p in obs[1:] for x in ("-object", p)],
        "-sources",
        *files,
    ]

    # Response files are supported by LLVM command-line tooling. They avoid the
    # Windows 32767-character command limit; each quoted argument is exact.
    # On Windows LLVM uses Windows command-line tokenization: ordinary
    # backslashes are not doubled unless they precede a quote. Exact paths
    # here have no embedded quote or trailing slash.
    def export(label, extra):
        argv = common[1:3] + extra + common[3:]
        if sys.platform == "win32":
            require(
                all(not any(c in a for c in ('"', "\r", "\n")) and not a.endswith("\\") for a in argv),
                "response-argument",
            )
            path = work / (label + ".rsp")
            exclusive(path, ("\n".join('"' + a + '"' for a in argv) + "\n").encode("utf-8"))
            launch = [common[0], "@" + str(path)]
        else:
            launch = [common[0], *argv]
        rawfile = work / (label + ".absolute.lcov")
        command_file(
            launch,
            root,
            env,
            rawfile,
            work / (label + ".err"),
            180,
            2 * GIB,
            "export-empty" if label == "empty" else "export-measured",
        )
        diagnostic = immutable_file(work / (label + ".err"), 32 * MIB)
        if diagnostic:
            print(
                "COVERAGE_EXPORT_DIAGNOSTIC " + wire(export_diagnostic(diagnostic, label)).decode("ascii").strip(),
                flush=True,
            )
        require(not diagnostic, "export-diagnostic")
        raw = immutable_file(rawfile, 128 * MIB)
        names = {}
        for path in compiled:
            actual = inside(root, path)
            for spelling in {path, str(actual), actual.as_posix()}:
                require(names.setdefault(spelling, path) == path, "lcov-alias-collision")
        lines = raw.splitlines()
        require(lines and raw.endswith(b"\n"), "lcov-lines")
        projected = []
        for line in lines:
            if line.startswith(b"SF:"):
                key = line[3:].decode("utf-8", "strict")
                require(key in names, "lcov-unbound-source")
                line = b"SF:" + names[key].encode("ascii")
            projected.append(line)
        exclusive(work / (label + ".lcov"), b"\n".join(projected) + b"\n")

    phase_call("export-empty", export, "empty", ["-empty-profile"])
    phase_call("export-measured", export, "coverage.raw", ["-instr-profile=" + str(merged), "-check-binary-ids"])
    after_head, after_source = phase_call("source-post", source_inventory, root, cfg, env)
    require(after_head == head and after_source == inventory, "source-post")
    require(
        hashlib.sha256(
            phase_call("config-post", tracked_config, root, "tools/ci/flitz_coverage_config.json", env)
        ).hexdigest()
        == config_pin,
        "config-post",
    )

    def check_objects():
        for name, pin in objects.items():
            require(file_digest(inside(build, name)) == {k: v for k, v in pin.items() if k != "path"}, "object-post")

    phase_call("object-post", check_objects)
    run = {
        "id": env.get("GITHUB_RUN_ID"),
        "attempt": int(env.get("GITHUB_RUN_ATTEMPT", "0")),
        "job": env.get("GITHUB_JOB"),
    }
    require(
        type(run["id"]) is str and run["id"].isdigit() and run["attempt"] > 0 and type(run["job"]) is str, "run-bind"
    )
    compiler = {
        "id": opt["compiler"],
        "version": opt["llvm_version"],
        "flags_sha256": hashlib.sha256(
            wire({"flags": flags, "release": release, "link": link, "lane": opt})
        ).hexdigest(),
        "toolchain_sha256": hashlib.sha256(wire(versions)).hexdigest(),
    }
    scope = {
        "schema": "flitz-native-coverage-scope-v1",
        "repo": cfg["repo"],
        "head": head,
        "lane": lane,
        "run": run,
        "compiler": compiler,
        "source_files": [
            {k: inventory[p][k] for k in ("path", "sha256", "bytes", "lines", "class")} for p in maintained
        ],
        "compiled_sources": compiled,
        "uncompiled_sources": sorted(set(maintained) - set(compiled)),
        "objects": [objects[p] for p in sorted(objects)],
        "profile_inputs": [{"path": "merged.profdata", **merged_pin}],
        "registered_tests": sorted(roster),
        "passed_tests": passed,
        "skipped_tests": skipped,
    }
    require(sum(o["bytes"] for o in scope["objects"]) + merged_pin["bytes"] <= 2 * GIB, "object-profile-byte-cap")
    exclusive(work / "scope.json", wire(scope))
    exclusive(
        work / "coverage-inventory.json",
        wire(
            {
                "schema": "flitz-coverage-source-inventory-v1",
                "repo": cfg["repo"],
                "head": head,
                "lane": lane,
                "run": run,
                "files": [inventory[p] for p in sorted(inventory)],
                "compiled_maintained_native": compiled,
                "uncompiled_maintained_native": scope["uncompiled_sources"],
                "default_build_graph": default_graph_evidence,
                "all_other_languages_and_platforms_not_counted": True,
            }
        ),
    )
    # No build output/tokens/pathful raw stock profile are ever uploaded.
    detail = {
        "schema": "flitz-native-coverage-producer-v1",
        "state": "CAPTURE_COMPLETE",
        "repo": cfg["repo"],
        "head": head,
        "lane": lane,
        "config_sha256": config_pin,
        "tools": versions,
        "profile_count": len(raws),
        "profile_bytes": total,
        "profdata": merged_pin,
        "scope_sha256": hashlib.sha256(wire(scope)).hexdigest(),
        "empty": file_digest(work / "empty.lcov", 128 * MIB),
        "observed": file_digest(work / "coverage.raw.lcov", 128 * MIB),
        "tests": {"registered": len(roster), "passed": len(passed), "skipped": len(skipped)},
        "actual_mount": False,
        "physical_gpu": False,
        "upload": False,
    }
    exclusive(work / "producer.json", wire(detail))
    print("COVERAGE_PRODUCER CAPTURE_COMPLETE", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", required=True)
    parser.add_argument("--lane")
    parser.add_argument("--output")
    parser.add_argument("--matrix", action="store_true")
    args = parser.parse_args()
    # Dedicated hosted CI only; do not run on an owner machine.
    try:
        require(
            os.environ.get("GITHUB_ACTIONS") == "true"
            and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
            and os.environ.get("GITHUB_WORKSPACE")
            and os.environ.get("RUNNER_TEMP"),
            "hosted-required",
        )
        root = Path(os.environ["GITHUB_WORKSPACE"]).resolve(strict=True)
        raw_config = tracked_config(root, args.config, dict(os.environ))
        cfg, config_pin = config_read(inside(root, args.config), raw_config)
        if args.matrix:
            require(args.lane is None and args.output is None, "matrix-options")
            rows = [
                {"lane": name, "os": "ubuntu-26.04" if options["platform"] == "linux" else "windows-2025"}
                for name, options in sorted(cfg["native_lanes"].items())
                if options["enabled"]
            ]
            require(rows, "enabled-lanes-empty")
            sys.stdout.buffer.write(wire({"include": rows}))
            return 0
        require(args.lane is not None and args.output is not None, "native-options")
        temp = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
        work = Path(args.output)
        require(
            work.is_absolute()
            and work.parent.resolve(strict=True) == temp
            and re.fullmatch(r"flitz-coverage-[a-z0-9-]+", work.name) is not None
            and not work.exists(),
            "fresh-output",
        )
        work.mkdir(mode=0o700)
        env = dict(os.environ)
        # No tool discovery over network or extra inherited instrumentation.
        for key in (
            "LLVM_PROFILE_FILE",
            "DEBUGINFOD_URLS",
            "CFLAGS",
            "CXXFLAGS",
            "LDFLAGS",
            "CL",
            "_CL_",
            "LINK",
            "_LINK_",
            "CC",
            "CXX",
            "CODECOV_TOKEN",
            "CC_TOKEN",
            "ACTIONS_ID_TOKEN_REQUEST_TOKEN",
            "ACTIONS_ID_TOKEN_REQUEST_URL",
        ):
            env.pop(key, None)
        env["DEBUGINFOD_URLS"] = ""
        native(root, work, cfg, args.lane, config_pin, env)
        return 0
    except (
        Hold,
        OSError,
        ValueError,
        TypeError,
        KeyError,
        IndexError,
        ET.ParseError,
        subprocess.TimeoutExpired,
    ) as error:
        # Only the finite source-authored label or typed category is public.
        print("COVERAGE_PRODUCER HOLD reason=" + diagnostic_reason(error), flush=True)
        return 78


if __name__ == "__main__":
    raise SystemExit(main())
