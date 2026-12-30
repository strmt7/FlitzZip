"""Owner-manual Linux CPU compile graph and private Clang analyzer observation.

No CodeQL engine, production build/install, Windows/HIP claim, raw report export,
or security alert disposition. CMake configuration performs its ordinary probes.
"""

from __future__ import annotations

import contextlib
import hashlib
import json
import os
import re
import resource
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import time
from pathlib import Path, PurePosixPath

MIB = 1024**2
GIB = 1024**3
MAX_SOURCE = 64 * MIB
MAX_SOURCE_TOTAL = 512 * MIB
MAX_SOURCE_ROLES = 4096
MAX_NATIVE_HASH_ROLES = 8192 + MAX_SOURCE_ROLES
NATIVE_HASH_SECONDS = 240
MAX_STREAM = 16 * MIB
MAX_ANALYSIS_PRIVATE = 1 * GIB
ANALYSIS_DISK_FLOOR = 4 * GIB
MAX_ANALYSIS_RECEIPTS = 32 * MIB
ANALYSIS_COMMAND_RESERVE = 3 * MAX_STREAM + 4 * MIB
MAX_PRIVATE_ENTRIES = 65536
NATIVE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".hxx", ".inc", ".inl", ".ipp", ".tcc", ".def"}
ROOTS = {"src", "tests", "include", "third_party", "cmake", "fuzz"}
PROFILE_PLAN_SELECTION = "profile-plan"
PROFILE_PLAN_TUS = {".c", ".cc", ".cpp", ".cxx"}
PROFILE_PLAN_HEADERS = {".h", ".hpp", ".hxx", ".inc", ".inl", ".ipp", ".tcc"}
PROFILE_PLAN_SHARD_ROWS = 12
# Exact maintained test target sources; research-only siblings stay excluded.
RESEARCH_TEST_TUS = (
    "tools/research/literal_columns_tests.cpp",
    "tools/research/marker_codec_tests.cpp",
    "tools/research/numeric_decimal_tests.cpp",
    "tools/research/numeric_transform_tests.cpp",
    "tools/research/palette_codec_tests.cpp",
    "tools/research/scratch_archive.cpp",
    "tools/research/structured_codec_tests.cpp",
    "tools/research/structured_policy.cpp",
)
RESEARCH_TEST_HEADERS = (
    "tools/research/scratch_archive.hpp",
    "tools/research/structured_codec_tests.hpp",
)
RESEARCH_TEST_MATERIAL = RESEARCH_TEST_TUS + RESEARCH_TEST_HEADERS
GIT = Path("/usr/bin/git")
GCC_ROOTS = (Path("/usr/include"), Path("/usr/lib/gcc/x86_64-linux-gnu"))
PHASE = "host"
SHARD_SELECTION = "shard00"
SHARD_GEOMETRY = (14, 13, 272, 270, 794, 18)
SHARD_INDICES = tuple(range(17))
BZIP_RECHECK_SELECTION = "bzip-recheck00"
BZIP_RECHECK_R2_SELECTION = "bzip-recheck01"
BZIP_RECHECK_R3_SELECTION = "bzip-recheck02"
BZIP_RECHECK_GEOMETRY = (14, 13, 273, 271, 796, 18)
BZIP_RECHECK_SELECTIONS = (BZIP_RECHECK_SELECTION, BZIP_RECHECK_R2_SELECTION, BZIP_RECHECK_R3_SELECTION)
FIXED_SHARD_SELECTIONS = (SHARD_SELECTION, *BZIP_RECHECK_SELECTIONS)
BZIP_RECHECK_ROLES = (
    "third_party/bzip2/blocksort.c",
    "third_party/bzip2/bz_internal_error.c",
    "third_party/bzip2/bzlib.c",
    "third_party/bzip2/compress.c",
    "third_party/bzip2/crctable.c",
    "third_party/bzip2/decompress.c",
    "third_party/bzip2/huffman.c",
    "third_party/bzip2/randtable.c",
)
BZIP_RECHECK_SOURCE_PINS = {
    "third_party/bzip2/bzlib.c": (
        46084,
        "24e814b810dd5794ad6bebf5d95e5f31df6eef9b8506ca41e75bd612d54d5827",
        "7df4bc9929ca24118b851628b0ee4ab2ea87ac54",
    ),
    "third_party/bzip2/compress.c": (
        21090,
        "df948628ee263a4834fa534a06d93068caf24628e09030189832640c814d0a7e",
        "0888f5e9bbfe18537a720e7c0f373ea4be171815",
    ),
    "third_party/bzip2/decompress.c": (
        24043,
        "2d66a9b636e1cb45fdf219f9cd9f03f2bbedf98ebeadec4bc209a004dbc14e3e",
        "e30b275347c4d7499b4a26c9fa0cc7d14145ae5e",
    ),
}
ANALYSIS_PREDICATES = (
    "shard-geometry",
    "shard-manifest",
    "bzip-recheck-roles",
    "unit-admission",
    "unit-directory",
    "dependency-command",
    "dependency-exit",
    "dependency-file",
    "dependency-token-grammar",
    "dependency-path",
    "dependency-role-read",
    "dependency-role-authority",
    "dependency-binding-join",
    "dependency-before-analysis",
    "analyzer-command",
    "analyzer-exit",
    "report-read",
    "report-envelope",
    "report-artifacts",
    "report-location-join",
    "dependency-after-analysis",
    "unit-receipt",
    "finding-route",
    "shard-completion",
)
ANALYSIS_PREDICATE = None
ANALYSIS_UNIT = -1
ANALYSIS_ITEM = -1
ANALYSIS_RC = None
ANALYSIS_DIAGNOSTIC = "UNASSESSED"
ANALYSIS_DEPENDENCY_CONTEXT = None
# Diagnostic presence only; these strings are from pinned Clang 23.1.8
# DiagnosticLexKinds.td, DiagnosticDriverKinds.td and DiagnosticFrontendKinds.td.
ANALYSIS_DIRECT_SIGNATURES = (
    ("include-file-not-found", b"' file not found"),
    ("driver-no-such-file", b"error: no such file or directory: '"),
    ("driver-unsupported-option", b"error: unsupported option '"),
    ("driver-unknown-argument", b"error: unknown argument"),
    ("driver-no-input-files", b"error: no input files"),
    ("driver-command-failure", b"error: unable to execute command:"),
    ("invalid-value", b"error: invalid value '"),
    ("frontend-output-open", b"error: unable to open output file '"),
)
ANALYSIS_DIRECT_DIAGNOSTICS = (
    "UNASSESSED",
    "unclassified",
    "multiple-known-signatures",
    "unexpected-stdout",
    "unexpected-stderr",
    "direct-signal",
    *(role for role, _ in ANALYSIS_DIRECT_SIGNATURES),
)
CONFIGURE_PREDICATES = (
    "build-absent",
    "build-create",
    "file-api-query-directory",
    "file-api-query-codemodel",
    "file-api-query-toolchains",
    "configure-direct",
    "configure-exit",
    "generated-directory",
    "generated-roster",
    "generated-read",
    "generated-digest",
    "configuration-capture",
    "configuration-graph",
    "project-pin-join",
    "configured-source-relative",
    "configured-source-material-join",
    "configured-research-test-context",
    "configured-generated-membership",
    "configuration-receipt",
)
CONFIGURE_CLOSED_REASONS = (
    "CMake actor changed",
    "CMake path",
    "FileAPI schema",
    "absolute path spelling",
    "actor identity",
    "actual CMake version",
    "actual object identity shape",
    "actual output field",
    "actual reply descriptor",
    "actual selected CMake actor",
    "actual selected generator",
    "aggregate configuration extent",
    "approved CMake role",
    "argument list",
    "argument syntax",
    "argv closure",
    "array extent",
    "canonical absolute path",
    "canonical path",
    "closed compiler roster",
    "closed reply filename",
    "closed target count",
    "codemodel roots",
    "command syntax",
    "command tokenization",
    "compile directory",
    "compile identity",
    "compile row census",
    "compile source index",
    "compiled checked-out source",
    "compiler identity field",
    "compiler language",
    "compiler profile",
    "compiler role",
    "compiler roles",
    "complete selected admission",
    "complete target reply roster",
    "complete target/source census",
    "configuration profile",
    "configuration read refused",
    "configuration role changed",
    "database extent",
    "database grammar",
    "database output scope",
    "database roster count",
    "database row",
    "dependency argument",
    "dependency output role",
    "duplicate JSON key",
    "duplicate expected output",
    "duplicate target file",
    "duplicate target/source role",
    "empty compile group",
    "exact FileAPI requests",
    "exact JSON extent",
    "exact ZIP configured quoted macro role",
    "exact ZIP separately admitted generated encoder source",
    "exact configured machine flags",
    "exact object descriptor join",
    "exact staged compiler",
    "expected role",
    "expected roster",
    "external approved actor shape",
    "extra input operand",
    "fixed process retirement HOLD",
    "fixed process timeout HOLD",
    "include argument",
    "include role",
    "include roster",
    "incomplete selected coverage",
    "index producer path",
    "index roster changed",
    "index shape",
    "language standard mismatch",
    "machine flag role",
    "macro argument",
    "macro spelling",
    "matched source group",
    "name",
    "no missing CMake compiled role",
    "no redirected configuration role",
    "object argument",
    "object role",
    "object target ownership",
    "one actual configuration",
    "one actual current FileAPI index",
    "ordinary directory",
    "output identity",
    "path field",
    "path spelling",
    "regular bounded reply",
    "relative CMake role",
    "relative path spelling",
    "role fields",
    "role mismatch",
    "selected config",
    "selected ordinary ZIP build role",
    "source language",
    "source operand",
    "source role",
    "stable exact reply bytes",
    "stage root roles",
    "standard role",
    "subject shape",
    "target descriptor",
    "target identity",
    "target path roles",
    "target root",
    "unapproved include",
    "unique bounded configuration role",
    "unique object identity",
    "unique target",
    "unmatched compile group",
    "unsupported compile language",
    "unsupported compiler argument",
)
CONFIGURE_DIAGNOSTIC_SIGNATURES = (
    ("compiler-probe", b"is not able to compile a simple test program"),
    ("package-not-found", b"Could NOT find"),
    ("package-config-not-found", b"Could not find a package configuration file"),
    ("zstd-pinned-runtime", b"Bundled Zstandard runtime package"),
    ("zstd-pinned-source", b"Pinned Zstandard source was not found"),
    ("wim-pinned-runtime", b"Bundled wimlib runtime"),
    ("license-manifest", b"License manifest must have nonempty notices"),
    ("license-source", b"Invalid or missing license source"),
    ("msi-identity", b"FLITZZIP_MSI_PRODUCT_IDENTITY must contain only"),
)
CONFIGURE_PREDICATE = None
CONFIGURE_ITEM = -1
CONFIGURE_RC = None
CONFIGURE_DIAGNOSTIC = "UNASSESSED"


def configure_checkpoint(label, item=-1):
    global CONFIGURE_PREDICATE, CONFIGURE_ITEM
    if PHASE != "configure":
        return
    need(type(label) is str and label in CONFIGURE_PREDICATES)
    need(type(item) is int and -1 <= item < 18)
    CONFIGURE_PREDICATE, CONFIGURE_ITEM = label, item


def configure_diagnostic(out, err):
    # Presence of exact fixed strings only, never raw lines, paths or values.
    if type(out) is not bytes or type(err) is not bytes or max(len(out), len(err)) > MAX_STREAM:
        return "UNASSESSED"
    observed = [role for role, marker in CONFIGURE_DIAGNOSTIC_SIGNATURES if marker in out or marker in err]
    if len(observed) > 1:
        return "multiple-known-signatures"
    if observed:
        return observed[0]
    return "cmake-error" if b"CMake Error" in out or b"CMake Error" in err else "unclassified"


def analysis_direct_diagnostic(process, out, err):
    # No raw stream, path, diagnostic argument, or inferred acceptance leaves this join.
    if (
        type(process) is not dict
        or process.get("retired") is not True
        or type(process.get("rc")) is not int
        or not -255 <= process["rc"] <= 255
        or type(out) is not bytes
        or type(err) is not bytes
        or max(len(out), len(err)) > MAX_STREAM
        or process.get("stdout") != identity(out)
        or process.get("stderr") != identity(err)
    ):
        return "UNASSESSED"
    if process["rc"] < 0:
        return "direct-signal"
    if out:
        return "unexpected-stdout"
    observed = [role for role, marker in ANALYSIS_DIRECT_SIGNATURES if marker in err]
    if len(observed) > 1:
        return "multiple-known-signatures"
    if observed:
        return observed[0]
    if process["rc"] == 0 and err:
        return "unexpected-stderr"
    return "unclassified"


def diagnostic_role_name(value):
    return (
        type(value) is str
        and re.fullmatch(r"[A-Za-z0-9._+/-]{1,255}", value) is not None
        and all(part not in ("", ".", "..") for part in value.split("/"))
    )


def dependency_failure_context(unit, roots, source, generated, llvm, process, out, err):
    # The current configured row already passed the source/target/object graph join.
    # Only the exact public role identity enters a typed diagnostic, never a raw path.
    if analysis_direct_diagnostic(process, out, err) == "UNASSESSED" or process["rc"] == 0:
        return None
    try:
        name = graph_relative(unit["source"], roots["project"])
        target = unit["target"]
        material = source["roles"]
        if (
            not diagnostic_role_name(name)
            or type(target) is not str
            or re.fullmatch(r"[A-Za-z0-9_.+-]{1,128}", target) is None
            or type(material) is not dict
            or type(generated) is not dict
            or type(llvm) is not dict
            or len(material) > MAX_SOURCE_ROLES
            or len(generated) > MAX_SOURCE_ROLES
            or len(llvm) > 100001
            or set(material).intersection(generated)
        ):
            return None
        scope, names = ("material", material) if name in material else ("generated", generated)
        if name not in names:
            return None
        role_index = sorted(names).index(name)
    except (ValueError, KeyError, TypeError):
        return None
    missing_kind, missing_role = "UNASSESSED", "UNASSESSED"
    # Bound diagnostic parsing separately; source admission and the failing rc remain unchanged.
    if analysis_direct_diagnostic(process, out, err) == "include-file-not-found" and len(err) <= 256 * 1024:
        lines = err.splitlines()
        if len(lines) <= 1024 and all(len(line) <= 4096 for line in lines):
            tokens = {
                match.group(1).decode("ascii")
                for line in lines
                if (match := re.search(rb"(?:^|: )fatal error: '([A-Za-z0-9._+/-]{1,255})' file not found$", line))
            }
            if len(tokens) == 1:
                token = next(iter(tokens))
                if diagnostic_role_name(token):
                    # A unique inventoried suffix is only a candidate, not an include-search or cause proof.
                    matches = []
                    for kind, inventory in (("material", material), ("generated", generated), ("llvm", llvm)):
                        for role in inventory:
                            if diagnostic_role_name(role) and (role == token or role.endswith("/" + token)):
                                matches.append((kind, role))
                                if len(matches) > 1:
                                    break
                        if len(matches) > 1:
                            break
                    if len(matches) == 1:
                        missing_kind, missing_role = matches[0]
                    elif len(matches) > 1:
                        missing_kind = "AMBIGUOUS"
            elif len(tokens) > 1:
                missing_kind = "AMBIGUOUS"
    return (scope, role_index, name, target, missing_kind, missing_role)


def dependency_context_marker(value):
    if type(value) is not tuple or len(value) != 6:
        return ""
    scope, index, name, target, missing_kind, missing_role = value
    if (
        scope not in ("material", "generated")
        or type(index) is not int
        or not 0 <= index < MAX_SOURCE_ROLES
        or not diagnostic_role_name(name)
        or type(target) is not str
        or re.fullmatch(r"[A-Za-z0-9_.+-]{1,128}", target) is None
        or missing_kind not in ("material", "generated", "llvm", "AMBIGUOUS", "UNASSESSED")
        or (
            not diagnostic_role_name(missing_role)
            if missing_kind in ("material", "generated", "llvm")
            else missing_role != "UNASSESSED"
        )
    ):
        return ""
    return (
        f" source_kind={scope} source_index={index} source_role={name} target={target}"
        f" missing_candidate={missing_kind} missing_role={missing_role}"
    )


def analysis_checkpoint(label, unit=-1, item=-1, process=None, streams=None):
    global ANALYSIS_PREDICATE, ANALYSIS_UNIT, ANALYSIS_ITEM, ANALYSIS_RC, ANALYSIS_DIAGNOSTIC
    global ANALYSIS_DEPENDENCY_CONTEXT
    if PHASE != "analysis":
        return
    need(type(label) is str and label in ANALYSIS_PREDICATES)
    need(type(unit) is int and -1 <= unit <= 4095 and type(item) is int and -1 <= item < 16384)
    ANALYSIS_PREDICATE, ANALYSIS_UNIT, ANALYSIS_ITEM, ANALYSIS_RC = label, unit, item, None
    ANALYSIS_DIAGNOSTIC = "UNASSESSED"
    ANALYSIS_DEPENDENCY_CONTEXT = None
    if (
        type(process) is dict
        and process.get("retired") is True
        and type(process.get("rc")) is int
        and -255 <= process["rc"] <= 255
    ):
        ANALYSIS_RC = process["rc"]
        if label in ("dependency-exit", "analyzer-exit") and type(streams) is tuple and len(streams) == 2:
            ANALYSIS_DIAGNOSTIC = analysis_direct_diagnostic(process, *streams)


def analysis_hold_marker(base, error):
    predicate = ANALYSIS_PREDICATE if ANALYSIS_PREDICATE in ANALYSIS_PREDICATES else "unclassified"
    unit = ANALYSIS_UNIT if type(ANALYSIS_UNIT) is int and -1 <= ANALYSIS_UNIT <= 4095 else -1
    item = ANALYSIS_ITEM if type(ANALYSIS_ITEM) is int and -1 <= ANALYSIS_ITEM < 16384 else -1
    rc = str(ANALYSIS_RC) if type(ANALYSIS_RC) is int and -255 <= ANALYSIS_RC <= 255 else "UNASSESSED"
    reason = "contract-or-shape"
    if isinstance(error, PermissionError):
        reason = "permission"
    elif isinstance(error, (TimeoutError, subprocess.TimeoutExpired)):
        reason = "timeout"
    elif isinstance(error, OSError):
        reason = "os-error"
    diagnostic = ""
    if predicate in ("dependency-exit", "analyzer-exit"):
        role = ANALYSIS_DIAGNOSTIC if ANALYSIS_DIAGNOSTIC in ANALYSIS_DIRECT_DIAGNOSTICS else "UNASSESSED"
        diagnostic = f" diagnostic={role}"
        if predicate == "dependency-exit" and rc != "UNASSESSED":
            diagnostic += dependency_context_marker(ANALYSIS_DEPENDENCY_CONTEXT)
    return f"{base} predicate={predicate} unit={unit} item={item} direct_rc={rc}{diagnostic} reason={reason}"


def configure_hold_marker(error):
    base = f"CLANG_ZIP_CPU state=HOLD phase={PHASE} repository_coverage=UNASSESSED"
    if PHASE == "analysis":
        return analysis_hold_marker(base, error)
    if PHASE != "configure":
        return base
    predicate = CONFIGURE_PREDICATE if CONFIGURE_PREDICATE in CONFIGURE_PREDICATES else "unclassified"
    item = CONFIGURE_ITEM if type(CONFIGURE_ITEM) is int and -1 <= CONFIGURE_ITEM < 18 else -1
    rc = str(CONFIGURE_RC) if type(CONFIGURE_RC) is int and -255 <= CONFIGURE_RC <= 255 else "UNASSESSED"
    signatures = {role for role, _ in CONFIGURE_DIAGNOSTIC_SIGNATURES}
    allowed = signatures | {"UNASSESSED", "multiple-known-signatures", "cmake-error", "unclassified"}
    diagnostic = (
        CONFIGURE_DIAGNOSTIC if type(CONFIGURE_DIAGNOSTIC) is str and CONFIGURE_DIAGNOSTIC in allowed else "UNASSESSED"
    )
    reason = "contract-or-shape"
    if type(error) is ValueError and len(error.args) == 1 and type(error.args[0]) is str:
        value = error.args[0]
        if value in CONFIGURE_CLOSED_REASONS:
            reason = value.lower().replace(" ", "-").replace("/", "-")
    elif isinstance(error, PermissionError):
        reason = "permission"
    elif isinstance(error, (TimeoutError, subprocess.TimeoutExpired)):
        reason = "timeout"
    elif isinstance(error, OSError):
        reason = "os-error"
    return f"{base} predicate={predicate} item={item} direct_rc={rc} diagnostic={diagnostic} reason={reason}"


def need(ok):
    if not ok:
        raise ValueError("fixed ZIP Clang CPU admission")


def strict_json(raw):
    def pairs(items):
        result = {}
        for key, value in items:
            need(key not in result)
            result[key] = value
        return result

    def refuse(_):
        raise ValueError("fixed ZIP Clang JSON value")

    return json.loads(raw, object_pairs_hook=pairs, parse_constant=refuse)


def identity(body):
    return {"bytes": len(body), "sha256": hashlib.sha256(body).hexdigest()}


def stamp(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_size,
        info.st_mode,
        info.st_nlink,
        info.st_uid,
        info.st_gid,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def read_role(path, cap, *, single=True):
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    prior = path.lstat()
    need(stat.S_ISREG(prior.st_mode) and (not single or prior.st_nlink == 1) and 0 <= prior.st_size <= cap)
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(prior))
        raw = stream.read(prior.st_size + 1)
        need(stamp(os.fstat(stream.fileno())) == stamp(prior))
    need(len(raw) == prior.st_size and stamp(path.lstat()) == stamp(prior))
    return raw, stamp(prior)


def write(path, raw):
    need(path.parent.resolve(strict=True) == path.parent)
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
    with os.fdopen(os.open(path, flags, 0o600), "wb") as stream:
        need(stream.write(raw) == len(raw))


def json_record(value, maximum=MAX_STREAM):
    raw = (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()
    need(len(raw) <= maximum)
    return raw


def save(path, value, maximum=MAX_STREAM):
    raw = json_record(value, maximum)
    write(path, raw)
    return identity(raw)


def closed_dir(path):
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    info = path.lstat()
    need(stat.S_ISDIR(info.st_mode) and info.st_uid == os.geteuid() and stat.S_IMODE(info.st_mode) & 0o022 == 0)


def fixed_host_tool(path):
    need(path.resolve(strict=True) == path and path.is_file() and not path.is_symlink())
    info = path.lstat()
    need(info.st_uid == 0 and not info.st_mode & 0o7022 and info.st_mode & 0o111 and not os.access(path, os.W_OK))
    for parent in path.parents:
        need(not os.access(parent, os.W_OK))
    data, state = read_role(path, 256 * MIB)
    return identity(data), state


def child_cap():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_CPU, (240, 240))
    resource.setrlimit(resource.RLIMIT_FSIZE, (MAX_STREAM, MAX_STREAM))


def direct(argv, cwd, env, location, timeout, *, stdin=None, cap=MAX_STREAM):
    need(location.parent.resolve(strict=True) == location.parent and not os.path.lexists(location))
    location.mkdir(mode=0o700)
    out, err = location / "stdout", location / "stderr"
    with out.open("xb") as stdout, err.open("xb") as stderr:
        proc = subprocess.Popen(
            list(map(str, argv)),
            cwd=cwd,
            env=env,
            stdin=subprocess.DEVNULL if stdin is None else subprocess.PIPE,
            stdout=stdout,
            stderr=stderr,
            close_fds=True,
            start_new_session=True,
            preexec_fn=child_cap,
        )
        try:
            proc.communicate(input=stdin, timeout=timeout)
        except subprocess.TimeoutExpired:
            if proc.poll() is None:
                with contextlib.suppress(ProcessLookupError):
                    os.killpg(proc.pid, signal.SIGKILL)
            try:
                proc.communicate(timeout=10)
            except subprocess.TimeoutExpired:
                save(location / "hold.json", {"state": "UNKNOWN_RETIREMENT"})
                raise ValueError("fixed process retirement HOLD") from None
            try:
                os.killpg(proc.pid, 0)
            except ProcessLookupError:
                save(location / "hold.json", {"state": "TIMEOUT_RETIRED_NO_SUCCESSOR"})
                raise ValueError("fixed process timeout HOLD") from None
            save(location / "hold.json", {"state": "UNKNOWN_RETIREMENT"})
            raise ValueError("fixed process retirement HOLD") from None
    try:
        os.killpg(proc.pid, 0)
    except ProcessLookupError:
        retired = True
    else:
        retired = False
    need(retired)
    body = read_role(out, cap)[0]
    diagnostic = read_role(err, cap)[0]
    row = {"rc": proc.returncode, "retired": retired, "stdout": identity(body), "stderr": identity(diagnostic)}
    save(location / "receipt.json", row)
    return row, body, diagnostic


def git_read(root, env, args, expected_cap, *, data=None):
    # The fixed trusted stock Git is never asked to apply a filter, write an object or contact a remote.
    def limits():
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        resource.setrlimit(resource.RLIMIT_CPU, (20, 20))
        resource.setrlimit(resource.RLIMIT_FSIZE, (max(expected_cap + 1, 1024), max(expected_cap + 1, 1024)))

    with tempfile.TemporaryFile() as output, tempfile.TemporaryFile() as errors:
        proc = subprocess.Popen(
            [str(GIT), "-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", *args],
            cwd=root,
            env=env,
            stdin=subprocess.DEVNULL if data is None else subprocess.PIPE,
            stdout=output,
            stderr=errors,
            start_new_session=True,
            close_fds=True,
            preexec_fn=limits,
        )
        try:
            proc.communicate(input=data, timeout=20)
        except subprocess.TimeoutExpired:
            if proc.poll() is None:
                with contextlib.suppress(ProcessLookupError):
                    os.killpg(proc.pid, signal.SIGKILL)
            proc.communicate(timeout=10)
            raise ValueError("fixed Git timeout HOLD") from None
        try:
            os.killpg(proc.pid, 0)
        except ProcessLookupError:
            retired = True
        else:
            retired = False
        need(retired and proc.returncode == 0)
        output.seek(0)
        errors.seek(0)
        raw = output.read(expected_cap + 1)
        need(len(raw) <= expected_cap and not errors.read(1))
        return raw


def relative_path(value):
    need(
        type(value) is str
        and 0 < len(value.encode("utf-8")) <= 4096
        and not value.startswith("/")
        and not any(ord(ch) < 32 or ord(ch) == 127 for ch in value)
        and "\\" not in value
    )
    path = PurePosixPath(value)
    need(str(path) == value and all(part not in (".", "..") for part in path.parts))
    return value


def git_tree(raw):
    need(raw.endswith(b"\0"))
    roster = {}
    for value in raw.split(b"\0")[:-1]:
        fields, separator, path = value.partition(b"\t")
        need(separator == b"\t")
        match = re.fullmatch(rb"(100644|100755) blob ([a-f0-9]{40}) +([0-9]{1,12})", fields)
        need(match is not None)
        name = relative_path(path.decode("utf-8"))
        need(name not in roster)
        roster[name] = (match[1].decode(), match[2].decode(), int(match[3]))
    need(0 < len(roster) <= 8192)
    return roster


def git_native_object(root, env, kind, raw):
    # Standard read-only Git native object compatibility. Canonical bytes
    # independently carry SHA-256; a native Git identity is not authentication.
    need(
        type(raw) is bytes
        and ((kind in ("blob", "tree") and len(raw) <= MAX_SOURCE) or (kind == "commit" and 0 < len(raw) <= 512))
    )
    output = git_read(root, env, ["hash-object", "-t", kind, "--stdin", "--no-filters"], 41, data=raw)
    need(re.fullmatch(rb"[a-f0-9]{40}\n", output) is not None)
    return output[:-1].decode("ascii")


def native_object(kind, raw, native):
    need(kind in ("blob", "tree") and type(raw) is bytes)
    result = native(kind, raw)
    need(type(result) is str and re.fullmatch(r"[a-f0-9]{40}", result) is not None)
    return result


def native_full_tree(raw, expected_root, native):
    need(raw.endswith(b"\0") and re.fullmatch(r"[a-f0-9]{40}", expected_root))
    entries, blobs = {}, {}
    for value in raw.split(b"\0")[:-1]:
        fields, separator, path_bytes = value.partition(b"\t")
        need(separator == b"\t")
        match = re.fullmatch(rb"(040000|100644|100755) (tree|blob) ([a-f0-9]{40}) +(-|[0-9]{1,12})", fields)
        need(match is not None)
        mode, kind, oid, size = (x.decode("ascii") for x in match.groups())
        path = relative_path(path_bytes.decode("utf-8", "strict"))
        need(path not in entries and len(entries) < 8192)
        need((mode == "040000") == (kind == "tree") == (size == "-"))
        entries[path] = (mode, kind, oid)
        if kind == "blob":
            blobs[path] = (mode, oid, int(size))
    need(entries and blobs)
    direct = {"": []}
    for path, (mode, kind, oid) in entries.items():
        parent, _, name = path.rpartition("/")
        if kind == "tree":
            direct.setdefault(path, [])
        direct.setdefault(parent, []).append((name, mode, kind, oid))
        need(not parent or parent in entries and entries[parent][1] == "tree")
    tree_pins = {}
    for path in sorted(direct, key=lambda x: (-x.count("/"), -len(x), x)):
        rows = sorted(direct[path], key=lambda v: v[0].encode("utf-8") + (b"/" if v[2] == "tree" else b""))
        body = b"".join(
            mode.lstrip("0").encode("ascii") + b" " + name.encode("utf-8") + b"\0" + bytes.fromhex(oid)
            for name, mode, _, oid in rows
        )
        observed = native_object("tree", body, native)
        need(observed == (entries[path][2] if path else expected_root))
        for name, _, kind, oid in rows:
            if kind == "tree":
                child = (path + "/" if path else "") + name
                need(child in tree_pins and tree_pins[child]["native"] == oid)
        tree_pins[path] = {"native": observed, **identity(body), "direct_rows": len(rows)}
    need(set(tree_pins) == {""} | {path for path, role in entries.items() if role[1] == "tree"})
    return blobs, tree_pins


def material_roster(tree):
    material = {}
    for name, value in tree.items():
        p = PurePosixPath(name)
        if (
            name
            in (
                "CMakeLists.txt",
                ".gitattributes",
                "LICENSE",
                "LICENSING.md",
                "resources/licenses/license-notices.json",
                "third_party/upstream/lzma-sdk/26.06/lzma2606.7z",
                "third_party/upstream/lzma-sdk/26.06/SHA256SUMS",
            )
            or name in RESEARCH_TEST_MATERIAL
            or p.parts[0] in ROOTS
            and (p.suffix in NATIVE_SUFFIXES or p.suffix == ".cmake" or p.name == "CMakeLists.txt")
        ):
            material[name] = value
    need(0 < len(material) <= MAX_SOURCE_ROLES and sum(v[2] for v in material.values()) <= MAX_SOURCE_TOTAL)
    return material


def require_research_test_material(roster):
    need(all(name in roster and roster[name][0] == "100644" for name in RESEARCH_TEST_MATERIAL))


ATTRS = ("text", "eol", "filter", "working-tree-encoding", "ident")


def attributes(raw, names):
    need(raw.endswith(b"\0"))
    parts = raw.split(b"\0")[:-1]
    need(len(parts) == len(names) * len(ATTRS) * 3)
    result = {}
    i = 0
    for name in names:
        values = {}
        for expected in ATTRS:
            file, field, value = (part.decode("utf-8") for part in parts[i : i + 3])
            i += 3
            need(file == name and field == expected)
            values[field] = value
        need(values["filter"] == values["working-tree-encoding"] == values["ident"] == "unspecified")
        need(
            values["text"] in ("set", "unset", "auto", "unspecified") and values["eol"] in ("lf", "crlf", "unspecified")
        )
        result[name] = values
    return result


def checkout_body(canonical, actual, attr):
    # Trust no configured filters: permit only the explicit committed line-ending contract.
    if canonical == actual:
        return "IDENTICAL"
    need(attr["text"] in ("set", "auto") and attr["eol"] in ("lf", "crlf") and b"\0" not in canonical)
    normalized = canonical.replace(b"\r\n", b"\n")
    need(b"\r" not in normalized)
    expected = normalized if attr["eol"] == "lf" else normalized.replace(b"\n", b"\r\n")
    need(expected == actual)
    return "EXACT_EOL_" + attr["eol"].upper()


def material_snapshot(root, head, git_env):
    need(git_read(root, git_env, ["rev-parse", "--verify", "HEAD"], 128) == (head + "\n").encode())
    need(git_read(root, git_env, ["status", "--porcelain=v1", "--untracked-files=no", "-z"], 1 * MIB) == b"")
    tree_oid_raw = git_read(root, git_env, ["rev-parse", "--verify", "HEAD^{tree}"], 128)
    need(re.fullmatch(rb"[a-f0-9]{40}\n", tree_oid_raw) is not None)
    tree_oid = tree_oid_raw[:-1].decode("ascii")
    tree_raw = git_read(root, git_env, ["ls-tree", "-r", "-t", "-z", "-l", "--full-tree", "HEAD"], 8 * MIB)
    native_calls = 0
    native_deadline = time.monotonic() + NATIVE_HASH_SECONDS

    def native(kind, raw):
        nonlocal native_calls
        need(native_calls < MAX_NATIVE_HASH_ROLES and time.monotonic() < native_deadline)
        native_calls += 1
        result = git_native_object(root, git_env, kind, raw)
        need(time.monotonic() < native_deadline)
        return result

    tree, native_trees = native_full_tree(tree_raw, tree_oid, native)
    roster = material_roster(tree)
    require_research_test_material(roster)
    paths = sorted(roster)
    attr_raw = git_read(
        root,
        git_env,
        ["check-attr", "-z", "--stdin", *ATTRS],
        8 * MIB,
        data=b"".join(name.encode("utf-8") + b"\0" for name in paths),
    )
    attr = attributes(attr_raw, paths)
    records = {}
    total = 0
    for name in paths:
        mode, oid, size = roster[name]
        need(size <= MAX_SOURCE)
        canonical = git_read(root, git_env, ["cat-file", "blob", oid], size)
        need(len(canonical) == size and native_object("blob", canonical, native) == oid)
        actual, observed = read_role(root / name, MAX_SOURCE)
        total += len(actual)
        need(total <= MAX_SOURCE_TOTAL)
        policy = checkout_body(canonical, actual, attr[name])
        records[name] = {
            "mode": mode,
            "native": oid,
            "canonical": identity(canonical),
            "checkout": identity(actual),
            "line_endings": policy,
            "stamp": list(observed),
        }
    need(git_read(root, git_env, ["rev-parse", "--verify", "HEAD^{tree}"], 128) == tree_oid_raw)
    need(git_read(root, git_env, ["ls-tree", "-r", "-t", "-z", "-l", "--full-tree", "HEAD"], 8 * MIB) == tree_raw)
    need(native_calls == len(native_trees) + len(records))
    return {
        "tree": identity(tree_raw),
        "native_root": tree_oid,
        "native_trees": native_trees,
        "native_hash_provider": "fixed-stock-git-hash-object-read-only",
        "native_hash_calls": native_calls,
        # Native tree membership only: no body or analysis authority for unselected roles.
        "tracked_tus": sorted(name for name in tree if PurePosixPath(name).suffix.lower() in PROFILE_PLAN_TUS),
        "tracked_headers": sorted(name for name in tree if PurePosixPath(name).suffix.lower() in PROFILE_PLAN_HEADERS),
        "attributes": identity(attr_raw),
        "roles": records,
        "bytes": total,
    }


GENERATED_SHA = {
    "Lzma2Enc.c": "dde44e4ec42bda44d595012bbf0d7de9c414f088a7d99b4b167cd36654a2f5f0",
    "LzmaEnc.c": "ed1dd46205e3e55c39a2d3daaece5786492a11875150dc6df9dbf1101a244a50",
    "LzFind.c": "546a2732ef38443ff308f52fb48f9d910886de2a5331622657894617f17efd35",
    "LzFindOpt.c": "1bc3b1d789e310e0f2e8436a112245808e28f05b8c4a8813919215e9c4552ae4",
    "Lzma2Enc.h": "525df865592a974e249810eb23e63ab9ae7a6a4a0f4d583fb97849fb0c983ac5",
    "LzmaEnc.h": "07735dae37dd441c4a65dd4747fe3b8ec2606978494c90547703feb031bc49fc",
    "LzFind.h": "8851874557d312f0ead5d499fe19d72fe93f020028f1ff8ad9690d166329b1e4",
    "LzHash.h": "0b62b556951fe8448963dc8facc0f3c9ae9e0d00141e23133017c18a40a622f4",
    "CpuArch.h": "207f823fe5c7c0e3b13349f27f6e53946844da1dd4bcfa3abc72bd1357b833c5",
    "Precomp.h": "88acadbc12902012872fa29337c86564bb8f9198d6be416aad6119bb537425d1",
    "Compiler.h": "cfafaa89ba98a7f4f38cc589533fc03facb98ae1176dfe29d58217767ed5f149",
    "7zTypes.h": "126c3ce886391042443fcc82764d26be7aacda2298588c6ec9bb7ce8c7b47732",
    "7zWindows.h": "228be01470e87c8cee44ee2e6c1cc2a431ed26ec3a325edfbaa166b7ef4f492e",
    "Lzma2Dec.h": "9f91dc1124b0767ceb77dd084259899bd4bcf88182dba906cdd182ab674fe31c",
    "LzmaDec.h": "3a3b0ece1ba58601a8265a421a91b9720b39ee92ce898fadecb22f052bc3011f",
    "Ppmd7.h": "dbb8572208a5670dd01be9121c3a65870ccc50d82b47dd959f5f811be7f0e459",
    "Ppmd.h": "0356e2eb0258e3723bf49355d97e52a712a9abfdda60f177410a406353e056dd",
    "Ppmd7Enc-flitz-r1.c": "8bc29fe4451d16016fa5844c2531b8eb1ce5ac60e6d83bd38476e3e68db4ec3b",
}


def generated_snapshot(src, build):
    directory = build / "lzma-sdk-26.06-encoder/C"
    configure_checkpoint("generated-directory")
    need(directory.resolve(strict=True) == directory and directory.is_dir())
    configure_checkpoint("generated-roster")
    need({p.name for p in directory.iterdir()} == set(GENERATED_SHA))
    rows = {}
    for ordinal, (name, expected) in enumerate(GENERATED_SHA.items()):
        path = directory / name
        configure_checkpoint("generated-read", ordinal)
        raw, state = read_role(path, 2 * MIB)
        actual = identity(raw)
        configure_checkpoint("generated-digest", ordinal)
        need(actual["sha256"] == expected)
        rows[path.relative_to(src).as_posix()] = {"checkout": actual, "stamp": list(state)}
    return rows


def project_pins(source, generated):
    result = {name: row["checkout"] for name, row in source["roles"].items() if row["checkout"]["bytes"] <= 16 * MIB}
    need(not set(result).intersection(generated))
    result.update({name: row["checkout"] for name, row in generated.items()})
    return result


def configured_source_closure(src, rows, project, generated):
    configure_checkpoint("configured-source-relative")
    relative = [(Path(row["source"]).relative_to(src).as_posix(), row["target"]) for row in rows]
    unique_sources = {name for name, _ in relative}
    configure_checkpoint("configured-source-material-join")
    need(unique_sources <= set(project))
    configure_checkpoint("configured-research-test-context")
    research = [(name, target) for name, target in relative if name in RESEARCH_TEST_MATERIAL]
    need(
        len(research) == len(RESEARCH_TEST_TUS)
        and {name for name, _ in research} == set(RESEARCH_TEST_TUS)
        and all(target == "flitzzip_test_objects" for _, target in research)
    )
    configure_checkpoint("configured-generated-membership")
    need(all(name in unique_sources for name in generated if name.endswith(".c")))
    return unique_sources


def graph_relative(value, root, *, allow_root=False):
    # Configuration admission already resolved physical roles. Identity uses only exact lexical relative roles.
    need(type(value) is str and type(root) is str)
    path, base = PurePosixPath(value), PurePosixPath(root)
    need(
        path.is_absolute()
        and base.is_absolute()
        and str(path) == value
        and str(base) == root
        and not value.startswith("//")
        and not root.startswith("//")
        and ".." not in path.parts
        and ".." not in base.parts
        and path.is_relative_to(base)
    )
    relative = path.relative_to(base).as_posix()
    need(relative != "." or allow_root)
    return relative


def fixed_shard_job(selection, event, job):
    # The host admission and its directed controls share this exact closed route.
    need(
        type(selection) is str
        and selection in FIXED_SHARD_SELECTIONS
        and type(event) is str
        and event == "push"
        and type(job) is str
    )
    expected = {
        SHARD_SELECTION: "qualify-linux-cpu-shard0",
        BZIP_RECHECK_SELECTION: "qualify-linux-cpu-bzip-recheck0",
        BZIP_RECHECK_R2_SELECTION: "qualify-linux-cpu-bzip-recheck1",
        BZIP_RECHECK_R3_SELECTION: "qualify-linux-cpu-bzip-recheck2",
    }
    need(job == expected[selection])
    return job


def shard_indices(selection, geometry):
    need(
        selection in FIXED_SHARD_SELECTIONS
        and type(geometry) is tuple
        and all(type(value) is int for value in geometry)
        and geometry == (SHARD_GEOMETRY if selection == SHARD_SELECTION else BZIP_RECHECK_GEOMETRY)
    )
    return SHARD_INDICES


def bzip_recheck_roles(rows, indices, source, src):
    # Re-observe the actual configured Bzip2 target and global ordinals; none
    # of the three changed vendor TUs can silently leave the selected shard.
    need(
        type(rows) is list
        and len(rows) == BZIP_RECHECK_GEOMETRY[2]
        and type(indices) is tuple
        and all(type(i) is int for i in indices)
        and indices == SHARD_INDICES
    )
    actual = tuple(
        (graph_relative(rows[i]["source"], str(src)), rows[i]["target"]) for i in range(len(BZIP_RECHECK_ROLES))
    )
    need(actual == tuple((role, "bzip2") for role in BZIP_RECHECK_ROLES))
    need(type(source) is dict and type(source.get("roles")) is dict)
    for role, (size, sha, native) in BZIP_RECHECK_SOURCE_PINS.items():
        pin = source["roles"].get(role)
        need(
            type(pin) is dict
            and pin.get("mode") == "100644"
            and pin.get("native") == native
            and pin.get("canonical") == {"bytes": size, "sha256": sha}
        )
    return tuple(i for i, role in enumerate(BZIP_RECHECK_ROLES) if role in BZIP_RECHECK_SOURCE_PINS)


def graph_pin(pin):
    need(
        type(pin) is dict
        and set(pin) == {"bytes", "sha256"}
        and type(pin["bytes"]) is int
        and 0 <= pin["bytes"] <= 768 * MIB
        and type(pin["sha256"]) is str
        and re.fullmatch(r"[a-f0-9]{64}", pin["sha256"]) is not None
    )
    return pin


def shard_graph_identity(graph, source, generated, compiler, cmake_actor, llvm_root, llvm_files, src, build, reports):
    # Digest-only, no paths or raw configured commands leave this private actor.
    src, build, reports, llvm_root = map(str, (src, build, reports, llvm_root))
    need(graph_relative(build, src) == "build-portable")
    need(set(compiler) == {"c", "cxx"} and len(set(compiler.values())) == 2)
    compiler_roles = {}
    for language, path in compiler.items():
        relative = graph_relative(path, llvm_root)
        role = llvm_files[relative]
        if set(role) == {"link", "resolved"}:
            need(type(role["link"]) is str and type(role["resolved"]) is str)
            compiler_roles[language] = [relative, role, graph_pin(llvm_files[role["resolved"]])]
        else:
            compiler_roles[language] = [relative, graph_pin(role)]
    compiler_by_path = {path: language for language, path in compiler.items()}
    roles = source["roles"]
    need(type(source["native_root"]) is str and re.fullmatch(r"[a-f0-9]{40}", source["native_root"]))
    material = [
        [path, row["mode"], row["native"], graph_pin(row["canonical"]), graph_pin(row["checkout"]), row["line_endings"]]
        for path, row in sorted(roles.items())
    ]
    made = [[path, graph_pin(row["checkout"])] for path, row in sorted(generated.items())]
    need(not set(roles).intersection(generated))
    rows = graph["admission"]["rows"]
    need(type(rows) is list and graph["selected_units"] == graph["admission"]["selected_units"] == len(rows))
    projected = []
    objects = []
    for ordinal, row in enumerate(rows):
        need(set(row) == {"source", "target", "object", "directory", "report", "argv"})
        name = graph_relative(row["source"], src)
        obj = graph_relative(row["object"], build)
        directory = graph_relative(row["directory"], build, allow_root=True)
        report = graph_relative(row["report"], reports)
        need(name in roles or name in generated)
        need(report == f"unit-{ordinal:05d}.sarif" and obj.endswith(".o"))
        need(
            type(row["target"]) is str
            and 0 < len(row["target"]) <= 255
            and all(32 <= ord(ch) <= 126 for ch in row["target"])
        )
        argv = row["argv"]
        need(type(argv) is list and len(argv) >= 7 and all(type(arg) is str for arg in argv))
        need(argv[0] in compiler_by_path)
        need(argv[-6:] == ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", row["report"], row["source"]])
        flags = []
        middle = argv[1:-6]
        at = 0
        while at < len(middle):
            arg = middle[at]
            at += 1
            if arg in ("-I", "-isystem", "-iquote"):
                need(at < len(middle))
                path = middle[at]
                at += 1
                if PurePosixPath(path).is_relative_to(PurePosixPath(build)):
                    flags.append(["include", arg, "build", graph_relative(path, build, allow_root=True)])
                else:
                    flags.append(["include", arg, "source", graph_relative(path, src, allow_root=True)])
            elif arg == f'-DFLITZZIP_TEST_FIXTURES_DIR="{src}/tests/fixtures"':
                flags.append(["fixture-macro", "tests/fixtures"])
            else:
                # The existing admission owns flags. Preserve every non-path token without rewriting.
                need(arg.startswith("-") and all(root not in arg for root in (src, build, reports, llvm_root)))
                flags.append(["argument", arg])
        objects.append(obj)
        projected.append([ordinal, name, row["target"], obj, directory, report, compiler_by_path[argv[0]], flags])
    need(objects == sorted(set(objects)))
    return identity(
        json_record(
            {
                "schema": "flitz-zip-linux-cpu-shard-graph/1",
                "native_root": source["native_root"],
                "material": material,
                "generated": made,
                "compiler_roles": compiler_roles,
                "cmake": graph_pin({"bytes": cmake_actor["bytes"], "sha256": cmake_actor["sha256"]}),
                "targets": [graph["all_configured_targets"], graph["selected_targets"]],
                "rows": projected,
            }
        )
    )


def profile_plan_job(event, job):
    need(
        type(event) is str
        and type(job) is str
        and (event, job) in (("workflow_dispatch", "qualify-linux-cpu"), ("push", "qualify-linux-cpu-profile-plan"))
    )


def planning_ranges(row_count):
    # A proposed shard is a finite plan, not an execution or a coverage receipt.
    # 12 * (90s dependency + 240s analyzer) = 3960s, below the existing
    # 5100s analysis deadline with 1140s overhead reserve; actual costs remain unknown.
    need(type(row_count) is int and 0 < row_count <= 4096)
    return [
        [start, min(start + PROFILE_PLAN_SHARD_ROWS, row_count)]
        for start in range(0, row_count, PROFILE_PLAN_SHARD_ROWS)
    ]


def configured_profile_plan(graph, source, generated, src, graph_identity, environment, git_pin, make_pin):
    """Describe the exact admitted current graph without running an analyzer."""
    rows = graph["admission"]["rows"]
    row_count = graph["selected_units"]
    need(type(rows) is list and type(row_count) is int and row_count == len(rows))
    need(type(graph["admission"]["selected_units"]) is int and graph["admission"]["selected_units"] == row_count)
    ranges = planning_ranges(row_count)
    need(
        type(graph["all_configured_targets"]) is int
        and type(graph["selected_targets"]) is int
        and 0 < graph["selected_targets"] <= graph["all_configured_targets"] <= 4096
    )
    tracked = source["tracked_tus"]
    headers = source["tracked_headers"]
    for names, suffixes in ((tracked, PROFILE_PLAN_TUS), (headers, PROFILE_PLAN_HEADERS)):
        need(type(names) is list and len(names) <= 8192 and names == sorted(set(names)))
        need(all(relative_path(name) == name and PurePosixPath(name).suffix.lower() in suffixes for name in names))
    tracked_set, header_set = set(tracked), set(headers)
    need(not tracked_set.intersection(header_set))
    material = set(source["roles"])
    material_tus = {name for name in material if PurePosixPath(name).suffix.lower() in PROFILE_PLAN_TUS}
    material_headers = {name for name in material if PurePosixPath(name).suffix.lower() in PROFILE_PLAN_HEADERS}
    need(material_tus <= tracked_set and material_headers <= header_set)
    generated_tus = {name for name in generated if PurePosixPath(name).suffix.lower() in PROFILE_PLAN_TUS}
    need(not tracked_set.intersection(generated))
    configured = {graph_relative(row["source"], src) for row in rows}
    need(configured <= material_tus | generated_tus and generated_tus <= configured)
    configured_tracked = configured & tracked_set
    configured_generated = configured & generated_tus
    need(len(configured_tracked) + len(configured_generated) == len(configured))
    image_os, image_version = environment.get("ImageOS"), environment.get("ImageVersion")
    need(
        image_os == "ubuntu24"
        and type(image_version) is str
        and re.fullmatch(r"[0-9]{8}\.[0-9]{1,6}\.[0-9]{1,6}", image_version) is not None
    )
    need(re.fullmatch(r"[a-f0-9]{40}", source["native_root"]) is not None)
    return {
        "schema": "flitz-zip-linux-cpu-profile-plan/1",
        "source_native_root": source["native_root"],
        "graph": graph_pin(graph_identity),
        "image": {"os": image_os, "version": image_version},
        "host_tools": {"git": graph_pin(git_pin), "make": graph_pin(make_pin)},
        "configured_targets": graph["all_configured_targets"],
        "compile_targets": graph["selected_targets"],
        "compile_rows": row_count,
        "configured_unique_tu": len(configured),
        "configured_tracked_tu": len(configured_tracked),
        "configured_generated_tu": len(configured_generated),
        "tracked_tu": len(tracked_set),
        "material_tu": len(material_tus),
        "unconfigured_material_tu": len(material_tus - configured_tracked),
        "outside_material_tu": len(tracked_set - material_tus),
        "tracked_headers": len(header_set),
        "material_headers": len(material_headers),
        "outside_material_headers": len(header_set - material_headers),
        "shard_rows": PROFILE_PLAN_SHARD_ROWS,
        "ranges": ranges,
        "system_dependencies": "UNASSESSED",
        "analysis": "NOT_RUN",
        "upload": "NO",
        "windows": "HELD",
        "hip": "HELD",
        "repository_coverage": "UNASSESSED",
    }


def compiler_dependency(raw, label, unit, roots, project, llvm, dep):
    ordinal = ANALYSIS_UNIT
    analysis_checkpoint("dependency-token-grammar", ordinal)
    tokens = dep.parse_dependencies(raw, label)
    occurrences, roles, bodies = [], {}, {}
    cwd = unit["directory"]
    for item, token in enumerate(tokens):
        analysis_checkpoint("dependency-path", ordinal, item)
        requested = token if token.startswith("/") else cwd + "/" + token
        path = Path(requested).resolve(strict=True)
        canonical = str(path)
        if canonical not in roles:
            analysis_checkpoint("dependency-role-read", ordinal, item)
            data, _ = read_role(path, 16 * MIB, single=False)
            pin = identity(data)
            analysis_checkpoint("dependency-role-authority", ordinal, item)
            if path.is_relative_to(Path(roots["project"])):
                relative = path.relative_to(Path(roots["project"])).as_posix()
                need(project.get(relative) == pin)
                kind = "project"
            elif path.is_relative_to(Path(roots["llvm"])):
                relative = path.relative_to(Path(roots["llvm"])).as_posix()
                need(llvm.get(relative) == pin)
                kind = "llvm"
            else:
                need(
                    any(path.is_relative_to(folder) for folder in GCC_ROOTS)
                    and path.stat().st_uid == 0
                    and not os.access(path, os.W_OK)
                    and not path.stat().st_mode & 0o7022
                )
                kind = "system"
            roles[canonical] = {"kind": kind, "identity": pin}
            bodies[canonical] = data
            need(sum(len(body) for body in bodies.values()) <= 128 * MIB)
        occurrences.append({"token": token, "requested": requested, "resolved": canonical})
    analysis_checkpoint("dependency-binding-join", ordinal)
    receipt = dep.dependency_join(raw, label, unit["source"], cwd, roots, occurrences, roles, project, llvm)
    return receipt, bodies


def check_dependencies(bodies):
    for name, previous in bodies.items():
        need(read_role(Path(name), max(len(previous), 1), single=False)[0] == previous)


def private_analysis_usage(root):
    # Private report/receipt filesystem only, not a hard full-machine quota.
    need(root.resolve(strict=True) == root and root.is_dir())
    total, entries = 0, 0
    for path in root.rglob("*"):
        entries += 1
        need(entries <= MAX_PRIVATE_ENTRIES and not path.is_symlink())
        info = path.lstat()
        need(
            info.st_uid == os.geteuid()
            and (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode) and info.st_nlink == 1)
        )
        if stat.S_ISREG(info.st_mode):
            total += info.st_size
            need(0 <= total <= MAX_ANALYSIS_PRIVATE)
    return total, entries


def analysis_budget(root, reserve, temporary):
    total, entries = private_analysis_usage(root)
    temp_bytes, temp_entries = private_analysis_usage(temporary)
    total += temp_bytes
    entries += temp_entries
    need(
        type(reserve) is int
        and 0 <= reserve <= ANALYSIS_COMMAND_RESERVE
        and total + reserve <= MAX_ANALYSIS_PRIVATE
        and entries <= MAX_PRIVATE_ENTRIES
        and shutil.disk_usage(root).free >= ANALYSIS_DISK_FLOOR + reserve
        and shutil.disk_usage(temporary).free >= ANALYSIS_DISK_FLOOR + reserve
    )
    return total, entries


def partial_finding_route(row):
    # The caller admits these fields only after the producer/location join.
    fields = {key: row[key] for key in ("unit", "result", "rule", "path", "line", "column")}
    return "CLANG_ZIP_CPU_FIRST_PARTY_PARTIAL repository_coverage=UNASSESSED " + json.dumps(
        fields, sort_keys=True, separators=(",", ":"), ensure_ascii=True
    )


FINDING_ORIGINS = (
    "FIRST_PARTY_TRACKED",
    "FIRST_PARTY_RESEARCH",
    "TRACKED_VENDOR_UNASSESSED",
    "TRACKED_OTHER_UNASSESSED",
    "GENERATED_UNASSESSED",
    "PROTECTED_EXTERNAL_UNASSESSED",
    "UNROUTED_PROJECT_UNASSESSED",
    "HELD_LOCATION_INDEX_UNASSESSED",
)


def finding_origin(canonical, project_root, roles, generated):
    # The producer/location join is prior authority; this only classifies the exact admitted locator.
    if not canonical.is_relative_to(project_root):
        return "PROTECTED_EXTERNAL_UNASSESSED", None
    path = canonical.relative_to(project_root).as_posix()
    if path in generated:
        return "GENERATED_UNASSESSED", None
    if path not in roles:
        return "UNROUTED_PROJECT_UNASSESSED", None
    if path in RESEARCH_TEST_MATERIAL:
        return "FIRST_PARTY_RESEARCH", path
    if PurePosixPath(path).parts[0] in ("src", "tests", "include"):
        return "FIRST_PARTY_TRACKED", path
    if PurePosixPath(path).parts[0] == "third_party":
        return "TRACKED_VENDOR_UNASSESSED", path
    return "TRACKED_OTHER_UNASSESSED", None


def vendor_finding_route(row):
    fields = {key: row[key] for key in ("unit", "result", "rule", "path", "line", "column")}
    return "CLANG_ZIP_CPU_TRACKED_VENDOR_PARTIAL repository_coverage=UNASSESSED " + json.dumps(
        fields, sort_keys=True, separators=(",", ":"), ensure_ascii=True
    )


def analysis_indices(selection, indices, row_count):
    need(type(selection) is str and type(row_count) is int and 0 < row_count <= 4096)
    if selection == "all":
        need(indices is None)
        return range(row_count)
    need(
        selection in FIXED_SHARD_SELECTIONS
        and type(indices) is tuple
        and all(type(i) is int for i in indices)
        and indices == SHARD_INDICES
    )
    geometry = SHARD_GEOMETRY if selection == SHARD_SELECTION else BZIP_RECHECK_GEOMETRY
    need(row_count == geometry[2])
    return indices


def analyze_all(
    configuration, reports, source, generated, llvm_root, llvm_files, banner, env, dep, sarif, selection, indices=None
):
    global ANALYSIS_DEPENDENCY_CONTEXT
    project = project_pins(source, generated)
    llvm = {
        name: row for name, row in llvm_files.items() if set(row) == {"bytes", "sha256"} and row["bytes"] <= 16 * MIB
    }
    roots = {"project": configuration["configuration"]["subject"]["source_root"], "llvm": str(llvm_root)}
    rows = configuration["configuration"]["admission"]["rows"]
    complete = []
    deadline = time.monotonic() + 85 * 60
    total_findings = 0
    held = 0
    routes = []
    first_party_total = 0
    origin_counts = dict.fromkeys(FINDING_ORIGINS, 0)
    vendor_routes = []
    receipt_bytes = 0
    temporary = Path(env["TMPDIR"])
    fixed_shard = indices is not None
    indices = analysis_indices(selection, indices, len(rows))
    for i in indices:
        analysis_checkpoint("unit-admission", i)
        need(time.monotonic() < deadline and i <= 4095)
        unit = rows[i]
        stem = f"flitz_clang_unit_{i:04d}"
        work = reports / stem
        analysis_checkpoint("unit-directory", i)
        work.mkdir(mode=0o700)
        argv = unit["argv"]
        need(argv[-6:] == ["--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", unit["report"], unit["source"]])
        depfile = work / "dependencies.d"
        command = [*argv[:-6], "-M", "-MF", str(depfile), "-MT", stem, unit["source"]]
        analysis_checkpoint("dependency-command", i)
        analysis_budget(reports, ANALYSIS_COMMAND_RESERVE, temporary)
        remaining = deadline - time.monotonic()
        need(remaining > 0)
        process, out, err = direct(command, Path(unit["directory"]), env, work / "dependency", min(90, remaining))
        analysis_checkpoint("dependency-exit", i, process=process, streams=(out, err))
        if fixed_shard and process["rc"] != 0:
            ANALYSIS_DEPENDENCY_CONTEXT = dependency_failure_context(
                unit, roots, source, generated, llvm, process, out, err
            )
        analysis_budget(reports, 0, temporary)
        need(process["rc"] == 0 and not out and not err)
        analysis_checkpoint("dependency-file", i)
        raw = read_role(depfile, 4 * MIB)[0]
        receipt, bodies = compiler_dependency(raw, stem, unit, roots, project, llvm, dep)
        analysis_checkpoint("dependency-before-analysis", i)
        check_dependencies(bodies)
        analysis_checkpoint("analyzer-command", i)
        analysis_budget(reports, ANALYSIS_COMMAND_RESERVE, temporary)
        remaining = deadline - time.monotonic()
        need(remaining > 0)
        process, out, err = direct(argv, Path(unit["directory"]), env, work / "analyze", min(240, remaining))
        analysis_checkpoint("analyzer-exit", i, process=process, streams=(out, err))
        analysis_budget(reports, 0, temporary)
        need(process["rc"] == 0 and not out)
        analysis_checkpoint("report-read", i)
        report = read_role(Path(unit["report"]), 16 * MIB)[0]
        analysis_checkpoint("report-envelope", i)
        summary = sarif.report(report, banner)
        doc = strict_json(report)
        analysis_checkpoint("report-artifacts", i)
        artifact_paths = [dep.file_uri(row["location"]["uri"]) for row in doc["runs"][0]["artifacts"]]
        selected_bodies = {name: bodies[name] for name in artifact_paths}
        analysis_checkpoint("report-location-join", i)
        joined = dep.report_join(report, banner, receipt, selected_bodies, sarif.report)
        analysis_checkpoint("dependency-after-analysis", i)
        check_dependencies(bodies)
        need(read_role(depfile, 4 * MIB)[0] == raw)
        analysis_checkpoint("unit-receipt", i)
        row = {
            "unit": i,
            "source": unit["source"],
            "target": unit["target"],
            "dependency": receipt,
            "report": identity(report),
            "summary": summary,
            "joined": joined,
            "diagnostic": identity(err),
        }
        unit_raw = json_record(row, 8 * MIB)
        analysis_budget(reports, len(unit_raw), temporary)
        write(work / "private-unit.json", unit_raw)
        committed = {
            "unit": i,
            "unit_receipt": identity(unit_raw),
            "report": identity(report),
            "state": joined["state"],
        }
        receipt_bytes += len(json_record(committed, 4096))
        need(receipt_bytes <= MAX_ANALYSIS_RECEIPTS)
        complete.append(committed)
        analysis_budget(reports, 0, temporary)
        need(time.monotonic() < deadline)
        total_findings += summary["findings"]
        state = joined["state"]
        need(state in ("OBSERVED_PRODUCER_LOCATION_JOIN", "HOLD_INDEX_ORDER_DISAGREEMENT"))
        held += int(state == "HOLD_INDEX_ORDER_DISAGREEMENT")
        if fixed_shard and state == "HOLD_INDEX_ORDER_DISAGREEMENT":
            origin_counts["HELD_LOCATION_INDEX_UNASSESSED"] += summary["findings"]
        if state == "OBSERVED_PRODUCER_LOCATION_JOIN":
            analysis_checkpoint("finding-route", i)
            for ordinal, result in enumerate(doc["runs"][0]["results"]):
                location = result["locations"][0]["physicalLocation"]
                canonical = Path(dep.file_uri(location["artifactLocation"]["uri"]))
                if fixed_shard:
                    origin, path = finding_origin(canonical, Path(roots["project"]), source["roles"], generated)
                    origin_counts[origin] += 1
                    if path is None:
                        continue
                else:
                    if not canonical.is_relative_to(Path(roots["project"])):
                        continue
                    path = canonical.relative_to(Path(roots["project"])).as_posix()
                    if PurePosixPath(path).parts[0] not in ("src", "tests", "include") or path not in source["roles"]:
                        continue
                    origin = "FIRST_PARTY_TRACKED"
                rule = result["ruleId"]
                region = location["region"]
                need(type(rule) is str and re.fullmatch(r"[A-Za-z0-9_.-]{1,128}", rule))
                vendor = origin == "TRACKED_VENDOR_UNASSESSED"
                if not vendor:
                    first_party_total += 1
                if len(routes) + len(vendor_routes) < 256:
                    route = {
                        "unit": i,
                        "result": ordinal,
                        "rule": rule,
                        "path": path,
                        "line": region["startLine"],
                        "column": region["startColumn"],
                    }
                    if vendor:
                        vendor_routes.append(route)
                        print(vendor_finding_route(route), flush=True)
                    else:
                        routes.append(route)
                        if fixed_shard:
                            print(partial_finding_route(route), flush=True)
        print(
            f"CLANG_ZIP_CPU_UNIT state={state} ordinal={i} selected={len(rows)} findings={summary['findings']}",
            flush=True,
        )
    if fixed_shard:
        need(sum(origin_counts.values()) == total_findings)
    return complete, total_findings, held, routes, first_party_total, origin_counts, vendor_routes


def main():
    global PHASE, CONFIGURE_RC, CONFIGURE_DIAGNOSTIC
    PHASE = "host"
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and sys.version_info[:3] == (3, 15, 3)
        and os.uname().machine == "x86_64"
    )
    env0 = os.environ
    need(
        env0.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and env0.get("RUNNER_OS") == "Linux"
        and env0.get("RUNNER_ARCH") == "X64"
        and env0.get("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
        and env0.get("GITHUB_REF") == "refs/heads/main"
        and env0.get("GITHUB_EVENT_NAME") in ("workflow_dispatch", "push")
        and env0.get("GITHUB_RUN_ATTEMPT") == "1"
        and env0.get("GITHUB_ACTOR") == "strmt7"
        and env0.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and env0.get("FLITZ_CALIBRATION_PUBLIC") == "public:false"
        and env0.get("GITHUB_WORKFLOW_REF")
        == "strmt7/FlitzZip/.github/workflows/clang-zip-linux-cpu.yml@refs/heads/main"
        and "GH_TOKEN" not in env0
        and "GITHUB_TOKEN" not in env0
    )
    head, run_id = env0["GITHUB_SHA"], env0["GITHUB_RUN_ID"]
    need(
        re.fullmatch(r"[a-f0-9]{40}", head)
        and head == env0["EXPECTED_HEAD"] == env0["GITHUB_WORKFLOW_SHA"]
        and re.fullmatch(r"[0-9]{1,32}", run_id)
    )
    selection = env0["ANALYSIS_SELECTION"]
    need(selection in ("off", "all", PROFILE_PLAN_SELECTION, *FIXED_SHARD_SELECTIONS))
    if selection == PROFILE_PLAN_SELECTION:
        profile_plan_job(env0["GITHUB_EVENT_NAME"], env0.get("GITHUB_JOB"))
    if selection in FIXED_SHARD_SELECTIONS:
        fixed_shard_job(selection, env0.get("GITHUB_EVENT_NAME"), env0.get("GITHUB_JOB"))
    src, temporary = Path(env0["GITHUB_WORKSPACE"]).resolve(strict=True), Path(env0["RUNNER_TEMP"]).resolve(strict=True)
    need(not src.is_relative_to(temporary) and not temporary.is_relative_to(src))
    closed_dir(src)
    closed_dir(temporary)
    source_dir = src / "tools/ci"
    need(Path(__file__).resolve(strict=True).parent == source_dir)
    sys.path.insert(0, str(source_dir))
    import clang_cmake_roster as roster
    import clang_compile_admission as guard
    import clang_configuration_capture as capture
    import clang_known_calibration as calibration
    import clang_l0_dependency_report as dep
    import clang_sarif_observation as sarif
    import clang_zip_publisher_tools as stock

    pulse_receipt = calibration.pulse_admission(env0, src, temporary, head)
    stock.hosted()
    work = temporary / ("flitz-clang-zip-linux-cpu-" + run_id)
    need(not os.path.lexists(work) and shutil.disk_usage(temporary).free >= 8 * GIB)
    work.mkdir(mode=0o700)
    for name in ("home", "tmp", "reports"):
        (work / name).mkdir(mode=0o700)
    child_env = {
        "HOME": str(work / "home"),
        "TMPDIR": str(work / "tmp"),
        "PATH": "/usr/bin:/bin",
        "LC_ALL": "C",
        "LANG": "C",
        "RUNNER_TRACKING_ID": env0["RUNNER_TRACKING_ID"],
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": os.devnull,
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_OPTIONAL_LOCKS": "0",
    }
    PHASE = "calibration"
    calibrated = temporary / ("flitz-clang-calibration-" + run_id)
    receipt_raw = read_role(calibrated / "private-receipt.json", 16 * MIB)[0]
    receipt = strict_json(receipt_raw)
    need(
        receipt["schema"] == "flitz-clang-calibration-private/2"
        and receipt["head"] == head
        and receipt["run"] == run_id
        and receipt["attempt"] == 1
        and receipt["coverage"] == "UNASSESSED"
        and receipt["push_admission"] == pulse_receipt
    )
    need(
        receipt["reports"]["summary"]["selected"] == receipt["reports"]["summary"]["completed_reports"] == 6
        and receipt["reports"]["summary"]["reported_findings"] == 3
        and receipt["reports"]["summary"]["failed_or_held"] == 0
    )
    llvm_root = calibrated / "llvm" / receipt["extraction"]["package_prefix"]
    need(llvm_root.resolve(strict=True) == llvm_root and llvm_root.is_relative_to(calibrated))
    llvm_files = calibration.inventory(llvm_root, receipt["extraction"])
    need(llvm_files == receipt["llvm_files"])
    compiler = {
        "c": str(calibration.actor_path(llvm_root, "clang", llvm_files)),
        "cxx": str(calibration.actor_path(llvm_root, "clang++", llvm_files)),
    }
    banners = []
    for i, value in enumerate(compiler.values()):
        row, out, err = direct([value, "--version"], work, child_env, work / ("clang-version-" + str(i)), 20)
        need(row["rc"] == 0 and not err)
        banners.append(out.decode("utf-8").splitlines()[0])
    need(banners[0] == banners[1] and re.fullmatch(r"clang version 23\.1\.8(?: [\x20-\x7e]+)?", banners[0]))
    PHASE = "source-material"
    git_pin, make_pin = fixed_host_tool(GIT), fixed_host_tool(Path("/usr/bin/make"))
    before = material_snapshot(src, head, child_env)
    save(work / "source-material.json", before)
    PHASE = "cmake-publisher"
    cmake_release = stock.ARTIFACTS[("cmake", "linux")]
    archive, download = stock.download_with_retry(cmake_release[1], work / "cmake.tar.gz", *cmake_release[2:])
    cmake_root, cmake_extraction = stock.extract_tar(archive, work / "cmake", "cmake")
    cmake = cmake_root / "bin/cmake"
    cmake_body, cmake_stamp = read_role(cmake, 256 * MIB)
    need(cmake.stat().st_mode & 0o111 != 0)
    cmake_actor = {"path": str(cmake), **identity(cmake_body)}
    cmake_version, out, err = direct([cmake, "--version"], work, child_env, work / "cmake-version", 20)
    need(cmake_version["rc"] == 0 and not err and out.splitlines()[0] == b"cmake version 4.5.2")
    PHASE = "configure"
    CONFIGURE_RC = None
    CONFIGURE_DIAGNOSTIC = "UNASSESSED"
    build = src / "build-portable"
    configure_checkpoint("build-absent")
    need(not os.path.lexists(build))
    configure_checkpoint("build-create")
    build.mkdir(mode=0o700)
    query = build / ".cmake/api/v1/query"
    configure_checkpoint("file-api-query-directory")
    query.mkdir(mode=0o700, parents=True)
    for name, predicate in (
        ("codemodel-v2", "file-api-query-codemodel"),
        ("toolchains-v1", "file-api-query-toolchains"),
    ):
        configure_checkpoint(predicate)
        write(query / name, b"")
    config = [
        cmake,
        "-S",
        src,
        "-B",
        build,
        "-G",
        "Unix Makefiles",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_C_COMPILER=" + compiler["c"],
        "-DCMAKE_CXX_COMPILER=" + compiler["cxx"],
        "-DCMAKE_MAKE_PROGRAM=/usr/bin/make",
        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        "-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON",
        "-DFLITZZIP_ENABLE_HIP=OFF",
        "-DFLITZZIP_BUILD_GUI=OFF",
        "-DFLITZZIP_BUILD_TESTS=ON",
        "-DFLITZZIP_BUILD_CPU_RESEARCH=OFF",
        "-DFLITZZIP_BUILD_FUZZERS=OFF",
        "-DFLITZZIP_MSI_PRODUCT_IDENTITY=clang-analysis-" + head[:12],
    ]
    configure_checkpoint("configure-direct")
    row, out, err = direct(config, work, child_env, work / "configure", 240)
    configure_checkpoint("configure-exit")
    if type(row.get("rc")) is int and -255 <= row["rc"] <= 255 and row.get("retired") is True:
        CONFIGURE_RC = row["rc"]
        if CONFIGURE_RC != 0:
            CONFIGURE_DIAGNOSTIC = configure_diagnostic(out, err)
    need(row["rc"] == 0)
    generated = generated_snapshot(src, build)
    profile = {
        "source_root": str(src),
        "build_root": str(build),
        "report_root": str(work / "reports"),
        "compiler": compiler,
        "include_roots": [str(src), str(build)],
        "generator": "Unix Makefiles",
        "configuration": "Release",
    }
    configure_checkpoint("configuration-capture")
    configuration = capture.capture(profile, cmake_actor, guard, roster)
    configure_checkpoint("configuration-graph")
    graph = configuration["configuration"]
    configure_checkpoint("project-pin-join")
    project = project_pins(before, generated)
    unique_sources = configured_source_closure(src, graph["admission"]["rows"], project, generated)
    configure_checkpoint("configuration-receipt")
    config_receipt = save(
        work / "private-configuration.json",
        {
            "configuration": configuration,
            "generated": generated,
            "source_material": identity(read_role(work / "source-material.json", 16 * MIB)[0]),
            "cmake_download": download,
            "cmake_extraction": cmake_extraction,
        },
    )
    print(
        f"CLANG_ZIP_CPU_GRAPH state=OBSERVED configured_targets={graph['all_configured_targets']} "
        f"compile_targets={graph['selected_targets']} compile_rows={graph['selected_units']} "
        f"unique_tu={len(unique_sources)} material_roles={len(before['roles'])} generated_roles={len(generated)} "
        "configuration=Linux_CPU_Release product_build=NO windows=HELD hip=HELD repository_coverage=UNASSESSED",
        flush=True,
    )
    PHASE = "analysis"
    complete, findings, held, routes, first_party_total = [], 0, 0, [], 0
    origin_counts, vendor_routes = {}, []
    shard_manifest = None
    profile_manifest, profile_receipt = None, None
    if selection == PROFILE_PLAN_SELECTION:
        graph_id = shard_graph_identity(
            graph, before, generated, compiler, cmake_actor, llvm_root, llvm_files, src, build, work / "reports"
        )
        profile_manifest = configured_profile_plan(
            graph, before, generated, str(src), graph_id, env0, git_pin[0], make_pin[0]
        )
        profile_receipt = save(work / "private-profile-plan.json", profile_manifest)
    if selection in FIXED_SHARD_SELECTIONS:
        analysis_checkpoint("shard-geometry")
        selected_indices = shard_indices(
            selection,
            (
                graph["all_configured_targets"],
                graph["selected_targets"],
                graph["selected_units"],
                len(unique_sources),
                len(before["roles"]),
                len(generated),
            ),
        )
        if selection in BZIP_RECHECK_SELECTIONS:
            analysis_checkpoint("bzip-recheck-roles")
            affected = bzip_recheck_roles(graph["admission"]["rows"], selected_indices, before, src)
            need(affected == (2, 3, 5))
            print(
                "CLANG_ZIP_CPU_BZIP_RECHECK_ROLE_PLAN state=ADMITTED affected=3 ordinals=2,3,5 all_bzip=8 "
                "upload=NO repository_coverage=UNASSESSED",
                flush=True,
            )
        analysis_checkpoint("shard-manifest")
        shard_manifest = shard_graph_identity(
            graph, before, generated, compiler, cmake_actor, llvm_root, llvm_files, src, build, work / "reports"
        )
        print(
            f"CLANG_ZIP_CPU_FIXED_SHARD_PLAN state=ADMITTED graph_sha256={shard_manifest['sha256']} "
            f"selection={selection} start=0 stop=17 graph_rows={graph['selected_units']} "
            f"unique_tu={len(unique_sources)} selected=17 upload=NO "
            "repository_coverage=UNASSESSED",
            flush=True,
        )
        complete, findings, held, routes, first_party_total, origin_counts, vendor_routes = analyze_all(
            configuration,
            work / "reports",
            before,
            generated,
            llvm_root,
            llvm_files,
            banners[0],
            child_env,
            dep,
            sarif,
            selection,
            selected_indices,
        )
        analysis_checkpoint("shard-completion")
        need(tuple(row["unit"] for row in complete) == selected_indices)
    elif selection == "all":
        complete, findings, held, routes, first_party_total, origin_counts, vendor_routes = analyze_all(
            configuration,
            work / "reports",
            before,
            generated,
            llvm_root,
            llvm_files,
            banners[0],
            child_env,
            dep,
            sarif,
            selection,
        )
        need(len(complete) == graph["selected_units"])
    PHASE = "final-custody"
    need(
        material_snapshot(src, head, child_env) == before
        and generated_snapshot(src, build) == generated
        and capture.capture(profile, cmake_actor, guard, roster) == configuration
        and calibration.inventory(llvm_root, receipt["extraction"]) == llvm_files
        and read_role(cmake, 256 * MIB) == (cmake_body, cmake_stamp)
        and fixed_host_tool(GIT) == git_pin
        and fixed_host_tool(Path("/usr/bin/make")) == make_pin
        and calibration.pulse_admission(env0, src, temporary, head) == pulse_receipt
    )
    if selection in ("all", *FIXED_SHARD_SELECTIONS):
        analysis_budget(work / "reports", 0, Path(child_env["TMPDIR"]))
    if selection in FIXED_SHARD_SELECTIONS:
        need(
            shard_graph_identity(
                graph, before, generated, compiler, cmake_actor, llvm_root, llvm_files, src, build, work / "reports"
            )
            == shard_manifest
        )
    if profile_manifest is not None:
        graph_id = shard_graph_identity(
            graph, before, generated, compiler, cmake_actor, llvm_root, llvm_files, src, build, work / "reports"
        )
        need(
            configured_profile_plan(graph, before, generated, str(src), graph_id, env0, git_pin[0], make_pin[0])
            == profile_manifest
            and read_role(work / "private-profile-plan.json", MAX_STREAM)[0] == json_record(profile_manifest)
            and profile_receipt == identity(json_record(profile_manifest))
            and not complete
            and findings == held == 0
        )
    save(
        work / "private-summary.json",
        {
            "head": head,
            "configuration_receipt": config_receipt,
            "reported": findings,
            "completed": len(complete),
            "held_index_order": held,
            "units": complete,
            "routes": routes,
            "first_party_total": first_party_total,
            **({"finding_origins": origin_counts, "vendor_routes": vendor_routes} if shard_manifest else {}),
            **({"shard_manifest": shard_manifest, "shard_indices": list(SHARD_INDICES)} if shard_manifest else {}),
            **({"profile_plan_receipt": profile_receipt} if profile_manifest is not None else {}),
            "production_build": False,
            "repository_coverage": "UNASSESSED",
        },
    )
    if profile_manifest is not None:
        print(
            "CLANG_ZIP_CPU_PROFILE_PLAN state=CONFIGURATION_ONLY "
            f"graph_sha256={profile_manifest['graph']['sha256']} plan_sha256={profile_receipt['sha256']} "
            f"rows={profile_manifest['compile_rows']} unique={profile_manifest['configured_unique_tu']} "
            f"tracked={profile_manifest['tracked_tu']} configured_tracked={profile_manifest['configured_tracked_tu']} "
            f"unconfigured_material={profile_manifest['unconfigured_material_tu']} "
            f"outside_material={profile_manifest['outside_material_tu']} "
            f"tracked_headers={profile_manifest['tracked_headers']} "
            f"ranges={len(profile_manifest['ranges'])} max_rows={PROFILE_PLAN_SHARD_ROWS} "
            "system_dependencies=UNASSESSED analysis=NO upload=NO windows=HELD hip=HELD repository_coverage=UNASSESSED",
            flush=True,
        )
    if selection in ("all", *FIXED_SHARD_SELECTIONS):
        print(
            "CLANG_ZIP_CPU_FIRST_PARTY_ROUTES "
            + json.dumps(
                {
                    "total": first_party_total,
                    "retained": len(routes),
                    "omitted": first_party_total - len(routes),
                    "held_index_order": held,
                    "routes": routes,
                },
                sort_keys=True,
                separators=(",", ":"),
            ),
            flush=True,
        )
    if selection in FIXED_SHARD_SELECTIONS:
        print(
            "CLANG_ZIP_CPU_FIXED_SHARD_FINDING_ORIGINS "
            + json.dumps(
                {
                    "counts": origin_counts,
                    "vendor_retained": len(vendor_routes),
                    "vendor_omitted": origin_counts["TRACKED_VENDOR_UNASSESSED"] - len(vendor_routes),
                    "vendor_routes": vendor_routes,
                    "repository_coverage": "UNASSESSED",
                },
                sort_keys=True,
                separators=(",", ":"),
            ),
            flush=True,
        )
        print(
            f"CLANG_ZIP_CPU_FIXED_SHARD state={'HOLD' if held else 'OBSERVED'} "
            f"graph_sha256={shard_manifest['sha256']} selection={selection} start=0 stop=17 "
            f"graph_rows={graph['selected_units']} "
            f"selected=17 complete={len(complete)} producer_findings={findings} held_index_order={held} "
            "windows=HELD hip=HELD upload=NO repository_coverage=UNASSESSED",
            flush=True,
        )
    else:
        print(
            "CLANG_ZIP_CPU_ANALYSIS "
            f"state={'OBSERVED' if selection == 'all' and not held else 'HOLD' if held else 'CONFIGURATION_ONLY'} "
            f"selected={graph['selected_units']} complete={len(complete)} producer_findings={findings} "
            f"held_index_order={held} windows=HELD hip=HELD upload=NO repository_coverage=UNASSESSED",
            flush=True,
        )
    return 78 if held else 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, RuntimeError, TypeError, KeyError, UnicodeError, subprocess.SubprocessError) as error:
        print(configure_hold_marker(error), flush=True)
        raise SystemExit(78) from None
