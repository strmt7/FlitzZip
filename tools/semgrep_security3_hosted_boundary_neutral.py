"""First-party hosted neutral capability only; no publisher, scanner, or network."""

# Only newly authored original expression owned by Efstratios Mitridis is
# designated under LICENSES/Flitz-Noncommercial-1.0.txt. Existing and derived
# material, standard interfaces, dependencies, data and historical grants
# retain their independently applicable terms. No title or release claim.

import contextlib
import ctypes
import errno
import fcntl
import hashlib
import json
import os
import re
import resource
import selectors
import signal
import stat
import subprocess
import sys
import time
from pathlib import Path

MIB = 1024 * 1024
PYTHON = Path("/usr/bin/python3.14")
SCHEMA = "FLITZ_SECURITY3_HOSTED_NEUTRAL_R1"
INPUT = b"Flitz neutral allowed input\n"
SENTINEL = b"Flitz neutral denied sentinel\n"
OUTPUT = b"Flitz neutral allowed output\n"
STOCK_TOOLS = tuple(
    Path("/usr/bin") / name
    for name in (
        "bash",
        "gnustat",
        "gnureadlink",
        "gnusha256sum",
        "git",
        "gnumktemp",
        "gnuenv",
        "gnumkdir",
        "gnurealpath",
        "python3.14",
    )
)
PHASES = frozenset(
    {
        "startup",
        "source",
        "synthetic-roster",
        "stock",
        "direct",
        "single-thread-fds",
        "abi",
        "landlock",
        "seccomp",
        "filesystem",
        "local-ipc",
        "repeat",
        "unassessed",
    }
)
REASONS = frozenset(
    {
        "guard",
        "unsupported-syscall",
        "unsupported-abi",
        "policy-refused",
        "unknown",
        "direct-gate-retired",
        "direct-terminal-unknown",
    }
)
LIMITS = (
    (resource.RLIMIT_AS, 768 * MIB),
    (resource.RLIMIT_CPU, 60),
    (resource.RLIMIT_FSIZE, MIB),
    (resource.RLIMIT_NOFILE, 128),
    (resource.RLIMIT_CORE, 0),
)
PHASE = "startup"
ABI_OBSERVED = 0
LANDLOCK_APPLIED = False
SECCOMP_APPLIED = False
DIRECT_PREDICATE = "not-entered"
DIRECT_RETIREMENT = "NOT_ESTABLISHED"
CHILD_STDERR_DIAGNOSTIC = None
CHILD_FD_PREDICATE = "not-entered"
CHILD_FD_ROSTER_CLASS = "UNASSESSED"
# These are fixed stock roles, not a path or identity from a live descriptor.
STOCK_FD_ROLES = {
    Path("/usr/lib/x86_64-linux-gnu/libffi.so.8.2.0"): "CAP_ONE_LIVE_CLOEXEC_STOCK_LIBFFI_RO",
    PYTHON: "CAP_ONE_LIVE_CLOEXEC_STOCK_INTERPRETER_RO",
}
CHILD_FD_ROSTER_CLASSES = frozenset(
    {
        "UNASSESSED",
        "DUPLICATE_ENTRY",
        "CAP_SHAPE_UNKNOWN",
        "CAP_QUERY_UNKNOWN",
        "CAP_ALL_EXTRAS_CLOSED",
        "CAP_ONE_LIVE_CLOEXEC",
        "CAP_ONE_LIVE_CLOEXEC_STOCK_LIBFFI_RO",
        "CAP_ONE_LIVE_CLOEXEC_STOCK_INTERPRETER_RO",
        "CAP_ONE_LIVE_CLOEXEC_ROLE_UNMATCHED",
        "CAP_ONE_LIVE_CLOEXEC_ROLE_QUERY_UNKNOWN",
        "CAP_ONE_LIVE_INHERITABLE",
        "CAP_BOTH_LIVE",
    }
)
CHILD_FD_PREDICATES = frozenset(
    {
        "not-entered",
        "boundary-platform",
        "boundary-version",
        "boundary-interpreter-identity",
        "boundary-proc-exe",
        "boundary-flags-isolation",
        "boundary-flags-bytecode",
        "boundary-stdlib",
        "boundary-user",
        "boundary-env-roster",
        "boundary-env-values",
        "boundary-python-alias",
        "boundary-python-alias-target",
        "boundary-proc-status-read",
        "boundary-proc-status-extent",
        "boundary-cap-inh",
        "boundary-cap-prm",
        "boundary-cap-eff",
        "boundary-cap-amb",
        "boundary-thread-count",
        "boundary-task-roster",
        "rlimit-as",
        "rlimit-cpu",
        "rlimit-fsize",
        "rlimit-nofile",
        "rlimit-core",
        "fd-roster-scan",
        "fd-roster-required",
        "fd-extra-name",
        "fd-extra-getfd",
        "fd-extra-ebadf",
        "fd-extra-open",
        "stdin-target",
        "stdin-type",
        "stdout-type",
        "stderr-type",
        "own-group",
        "own-session",
        "unknown",
    }
)
DIRECT_PREDICATES = frozenset(
    {
        "not-entered",
        "parent-boundary",
        "parent-sigchld",
        "launch",
        "pipe-roles",
        "pidfd",
        "owned-group",
        "capture-setup",
        "capture-read",
        "capture-deadline",
        "capture-limit",
        "capture-dual-eof",
        "direct-wait",
        "pipe-retirement",
        "group-absence-query",
        "post-owned",
        "post-dual-eof",
        "post-group-absence",
        "post-direct-code",
        "child-stderr-empty",
        "child-stdout-final-lf",
        "child-stdout-one-row",
        "child-json-decode",
        "child-canonical",
        "child-object-type",
        "unknown",
    }
)
DIRECT_RETIREMENTS = frozenset({"NOT_ESTABLISHED", "KNOWN_DIRECT_ONLY", "UNKNOWN", "NATURAL_COMPLETE"})


class Hold(ValueError):
    def __init__(self, reason="guard"):
        self.reason = reason if reason in REASONS else "unknown"


def need(ok):
    if not ok:
        raise Hold()


def mark(row):
    return (
        row.st_dev,
        row.st_ino,
        row.st_mode,
        row.st_uid,
        row.st_gid,
        row.st_nlink,
        row.st_size,
        row.st_mtime_ns,
        row.st_ctime_ns,
    )


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def bounded_names(path, cap):
    result = set()
    with os.scandir(path) as iterator:
        for entry in iterator:
            need(len(result) < cap and entry.name not in result)
            result.add(entry.name)
    return result


def same_dir(path, uid, mode):
    row = path.lstat()
    need(path.is_absolute() and path.resolve(strict=True) == path and stat.S_ISDIR(row.st_mode))
    need(row.st_uid == uid and stat.S_IMODE(row.st_mode) == mode)
    return row.st_dev, row.st_ino, row.st_uid, row.st_gid, row.st_mode


def protected_parent(path):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    for parent in (path, *path.parents):
        row = parent.lstat()
        need(stat.S_ISDIR(row.st_mode) and row.st_uid == 0 and not row.st_mode & 0o7022)


def held(path, owner, cap, deadline, mode=None, collect=False):
    row = path.lstat()
    need(path.is_absolute() and path.resolve(strict=True) == path and stat.S_ISREG(row.st_mode))
    need(row.st_uid == owner and row.st_nlink == 1 and not row.st_mode & 0o7022 and 0 <= row.st_size <= cap)
    if mode is not None:
        need(stat.S_IMODE(row.st_mode) == mode)
    digest = hashlib.sha256()
    parts = []
    count = 0
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    with os.fdopen(fd, "rb") as stream:
        need(mark(os.fstat(stream.fileno())) == mark(row))
        while True:
            need(time.monotonic() < deadline)
            data = stream.read(min(MIB, row.st_size + 1 - count))
            if not data:
                break
            count += len(data)
            need(count <= row.st_size)
            digest.update(data)
            if collect:
                parts.append(data)
        need(count == row.st_size and mark(os.fstat(stream.fileno())) == mark(row))
    need(mark(path.lstat()) == mark(row))
    return (mark(row), digest.hexdigest()), b"".join(parts) if collect else None


def protected(path, deadline):
    need(path.is_relative_to(Path("/usr")))
    protected_parent(path.parent)
    return held(path, 0, 64 * MIB, deadline)[0]


def boundary():
    global CHILD_FD_PREDICATE
    CHILD_FD_PREDICATE = "boundary-platform"
    need(sys.platform == "linux" and os.uname().machine == "x86_64")
    CHILD_FD_PREDICATE = "boundary-version"
    need(sys.version_info[:3] == (3, 14, 4) and sys.implementation.name == "cpython")
    CHILD_FD_PREDICATE = "boundary-interpreter-identity"
    need(sys.executable == str(PYTHON) and Path("/proc/self/exe").resolve(strict=True) == PYTHON)
    CHILD_FD_PREDICATE = "boundary-proc-exe"
    need(os.readlink("/proc/self/exe") == str(PYTHON))
    CHILD_FD_PREDICATE = "boundary-flags-isolation"
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.ignore_environment)
    CHILD_FD_PREDICATE = "boundary-flags-bytecode"
    need(sys.flags.dont_write_bytecode and sys.flags.optimize == 0)
    CHILD_FD_PREDICATE = "boundary-stdlib"
    need(sys.path == ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"])
    CHILD_FD_PREDICATE = "boundary-user"
    need(os.getuid() == os.geteuid() and os.getuid() != 0 and os.getgid() == os.getegid())
    CHILD_FD_PREDICATE = "boundary-env-roster"
    need(set(os.environ) == {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL"})
    CHILD_FD_PREDICATE = "boundary-env-values"
    need(os.environ["PATH"] == "/usr/bin:/bin" and os.environ["LANG"] == os.environ["LC_ALL"] == "C.UTF-8")
    alias = Path("/usr/bin/python3")
    CHILD_FD_PREDICATE = "boundary-python-alias"
    need(alias.is_symlink() and alias.lstat().st_uid == 0 and os.readlink(alias) == "python3.14")
    CHILD_FD_PREDICATE = "boundary-python-alias-target"
    need(alias.resolve(strict=True) == PYTHON)
    CHILD_FD_PREDICATE = "boundary-proc-status-read"
    with Path("/proc/self/status").open("rb") as stream:
        raw = stream.read(16385)
    CHILD_FD_PREDICATE = "boundary-proc-status-extent"
    need(len(raw) <= 16384)
    for name, label in (
        (b"CapInh", "boundary-cap-inh"),
        (b"CapPrm", "boundary-cap-prm"),
        (b"CapEff", "boundary-cap-eff"),
        (b"CapAmb", "boundary-cap-amb"),
    ):
        CHILD_FD_PREDICATE = label
        need(re.findall(rb"^" + name + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16])
    CHILD_FD_PREDICATE = "boundary-thread-count"
    need(re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"])
    CHILD_FD_PREDICATE = "boundary-task-roster"
    need(bounded_names(Path("/proc/self/task"), 1) == {str(os.getpid())})


# Stock-only libc entry; no candidate loaded. Resolve only after the actual
# protected loaded-role snapshot, and require the complete snapshot to repeat.
LIBC = None


def admit_libc():
    global LIBC
    need(LIBC is None)
    LIBC = ctypes.CDLL(None, use_errno=True)
    LIBC.syscall.restype = ctypes.c_long
    LIBC.prctl.restype = ctypes.c_int


def stock_snapshot(deadline, mapped_fd_roles=None):
    boundary()
    paths = set(STOCK_TOOLS)
    for entry in sys.path:
        path = Path(entry)
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for module in tuple(sys.modules.values()):
        spec = getattr(module, "__spec__", None)
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            path = Path(origin)
            need(path.is_absolute())
            paths.add(path.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16)
            for location in locations:
                protected_parent(Path(location).resolve(strict=True))
    with Path("/proc/self/maps").open("rb") as stream:
        maps = stream.read(MIB + 1)
    need(len(maps) <= MIB)
    for line in maps.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"))
            resolved = path.resolve(strict=True)
            paths.add(resolved)
            if mapped_fd_roles is not None and resolved in STOCK_FD_ROLES:
                mapped_fd_roles.add(str(resolved))
    need(1 <= len(paths) <= 256)
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected(path, deadline)
        total += row[0][6]
        need(total <= 160 * MIB)
        result[str(path)] = row
    return result


def snapshot_digest(rows):
    return hashlib.sha256(canonical(rows)).hexdigest()


def write_new(path, body, mode):
    fd = os.open(
        path,
        os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC,
        mode,
    )
    try:
        row = os.fstat(fd)
        need(stat.S_ISREG(row.st_mode) and row.st_uid == os.getuid() and row.st_nlink == 1)
        need(stat.S_IMODE(row.st_mode) == mode and row.st_size == 0)
        need(os.write(fd, body) == len(body) and os.fstat(fd).st_size == len(body))
    finally:
        os.close(fd)


def fixed_body(path, body, mode, deadline):
    row, observed = held(path, os.getuid(), len(body), deadline, mode, collect=True)
    need(observed == body)
    return row


def constrain_child():
    for role, limit in LIMITS:
        resource.setrlimit(role, (limit, limit))


def classify_live_cloexec(fd, stock, mapped_fd_roles):
    # Diagnostic only after the fifth-entry cap already failed. Query the
    # one still-live own descriptor, and at most two fixed stock roles already
    # protected, hashed, and observed in both loaded-map snapshots.
    unmatched = "CAP_ONE_LIVE_CLOEXEC_ROLE_UNMATCHED"
    unknown = "CAP_ONE_LIVE_CLOEXEC_ROLE_QUERY_UNKNOWN"
    try:
        if fcntl.fcntl(fd, fcntl.F_GETFD) != fcntl.FD_CLOEXEC:
            return unknown
        access = fcntl.fcntl(fd, fcntl.F_GETFL)
        first = mark(os.fstat(fd))
        matches = []
        if stat.S_ISREG(first[2]) and access & os.O_ACCMODE == os.O_RDONLY and not access & os.O_PATH:
            for path, label in STOCK_FD_ROLES.items():
                name = str(path)
                if name in mapped_fd_roles and name in stock and stock[name][0] == first:
                    protected_parent(path.parent)
                    if mark(path.lstat()) != first:
                        return unknown
                    matches.append((path, label))
        if (
            mark(os.fstat(fd)) != first
            or fcntl.fcntl(fd, fcntl.F_GETFD) != fcntl.FD_CLOEXEC
            or fcntl.fcntl(fd, fcntl.F_GETFL) != access
        ):
            return unknown
        if len(matches) > 1:
            return unknown
        if not matches:
            return unmatched
        path, label = matches[0]
        protected_parent(path.parent)
        return label if mark(path.lstat()) == first else unknown
    except Exception:
        return unknown


def classify_fd_overflow(found, extra, stock, mapped_fd_roles):
    # The original cap refusal is already determined. Only the exact own
    # stdio plus two observed extra entries may receive a query after the
    # scandir iterator is closed. No FD number, target, flag or count escapes.
    if len(found) != 4 or extra in found:
        return "CAP_SHAPE_UNKNOWN"
    observed = found | {extra}
    stdio = {"0", "1", "2"}
    if not stdio <= observed:
        return "CAP_SHAPE_UNKNOWN"
    extras = observed - stdio
    if len(extras) != 2 or not all(re.fullmatch(r"[3-9]|[1-9][0-9]+", name) for name in extras):
        return "CAP_SHAPE_UNKNOWN"
    states = []
    cloexec_fd = None
    for name in sorted(extras):
        try:
            flags = fcntl.fcntl(int(name), fcntl.F_GETFD)
        except OSError as error:
            if error.errno != errno.EBADF:
                return "CAP_QUERY_UNKNOWN"
            states.append("CLOSED")
        except Exception:
            return "CAP_QUERY_UNKNOWN"
        else:
            if flags == 0:
                states.append("INHERITABLE")
            elif flags == fcntl.FD_CLOEXEC:
                states.append("CLOEXEC")
                cloexec_fd = int(name)
            else:
                return "CAP_QUERY_UNKNOWN"
    if states == ["CLOSED", "CLOSED"]:
        return "CAP_ALL_EXTRAS_CLOSED"
    if "CLOSED" not in states:
        return "CAP_BOTH_LIVE"
    if "CLOEXEC" in states:
        return classify_live_cloexec(cloexec_fd, stock, mapped_fd_roles)
    return "CAP_ONE_LIVE_INHERITABLE"


def scan_fd_roster(stock, mapped_fd_roles):
    global CHILD_FD_ROSTER_CLASS
    found = set()
    overflow = None
    with os.scandir(Path("/proc/self/fd")) as iterator:
        for entry in iterator:
            if len(found) >= 4:
                # This same fifth observation failed the original cap guard.
                # Do not add it or iterate any further.
                overflow = entry.name
                break
            if entry.name in found:
                CHILD_FD_ROSTER_CLASS = "DUPLICATE_ENTRY"
                raise Hold()
            found.add(entry.name)
    if overflow is not None:
        CHILD_FD_ROSTER_CLASS = classify_fd_overflow(found, overflow, stock, mapped_fd_roles)
        raise Hold()
    return found


def close_fd_roster(stock, mapped_fd_roles):
    global CHILD_FD_PREDICATE
    limit_labels = {
        resource.RLIMIT_AS: "rlimit-as",
        resource.RLIMIT_CPU: "rlimit-cpu",
        resource.RLIMIT_FSIZE: "rlimit-fsize",
        resource.RLIMIT_NOFILE: "rlimit-nofile",
        resource.RLIMIT_CORE: "rlimit-core",
    }
    for role, limit in LIMITS:
        CHILD_FD_PREDICATE = limit_labels[role]
        need(resource.getrlimit(role) == (limit, limit))
    # The iterator may transiently open its own descriptor. It must be gone
    # after iteration. No enumeration of any other process or raw FD target.
    CHILD_FD_PREDICATE = "fd-roster-scan"
    found = scan_fd_roster(stock, mapped_fd_roles)
    CHILD_FD_PREDICATE = "fd-roster-required"
    need({"0", "1", "2"} <= found)
    for name in found - {"0", "1", "2"}:
        CHILD_FD_PREDICATE = "fd-extra-name"
        need(re.fullmatch(r"[3-9]|[1-9][0-9]+", name) is not None)
        CHILD_FD_PREDICATE = "fd-extra-getfd"
        try:
            fcntl.fcntl(int(name), fcntl.F_GETFD)
        except OSError as error:
            CHILD_FD_PREDICATE = "fd-extra-ebadf"
            need(error.errno == errno.EBADF)
        else:
            CHILD_FD_PREDICATE = "fd-extra-open"
            raise Hold()
    CHILD_FD_PREDICATE = "stdin-target"
    need(os.readlink("/proc/self/fd/0") == "/dev/null")
    CHILD_FD_PREDICATE = "stdin-type"
    need(stat.S_ISCHR(os.fstat(0).st_mode))
    CHILD_FD_PREDICATE = "stdout-type"
    need(stat.S_ISFIFO(os.fstat(1).st_mode))
    CHILD_FD_PREDICATE = "stderr-type"
    need(stat.S_ISFIFO(os.fstat(2).st_mode))
    CHILD_FD_PREDICATE = "own-group"
    need(os.getpgrp() == os.getpid())
    CHILD_FD_PREDICATE = "own-session"
    need(os.getsid(0) == os.getpid())


# Linux v6.18 x86_64 UAPI fixed scalar layout. No pointers inspected by BPF.
class RuleSet(ctypes.Structure):
    _fields_ = [
        ("handled_access_fs", ctypes.c_uint64),
        ("handled_access_net", ctypes.c_uint64),
        ("scoped", ctypes.c_uint64),
    ]


class PathBeneath(ctypes.Structure):
    # CPython 3.14 previously selected this exact packed layout implicitly.
    # Make the existing 12-byte Linux UAPI representation explicit, not filtered.
    _layout_ = "ms"
    _pack_ = 1
    _fields_ = [("allowed_access", ctypes.c_uint64), ("parent_fd", ctypes.c_int32)]


class Filter(ctypes.Structure):
    _fields_ = [
        ("code", ctypes.c_uint16),
        ("jt", ctypes.c_uint8),
        ("jf", ctypes.c_uint8),
        ("k", ctypes.c_uint32),
    ]


class Program(ctypes.Structure):
    _fields_ = [("length", ctypes.c_uint16), ("filters", ctypes.POINTER(Filter))]


def syscall(number, *args):
    need(LIBC is not None)
    ctypes.set_errno(0)
    result = LIBC.syscall(ctypes.c_long(number), *args)
    error = ctypes.get_errno()
    return int(result), error


def prctl(option, arg=0):
    need(LIBC is not None)
    ctypes.set_errno(0)
    result = LIBC.prctl(
        ctypes.c_int(option),
        ctypes.c_ulong(arg),
        ctypes.c_ulong(0),
        ctypes.c_ulong(0),
        ctypes.c_ulong(0),
    )
    error = ctypes.get_errno()
    return int(result), error


def query_abi():
    global ABI_OBSERVED
    value, error = syscall(444, ctypes.c_void_p(), ctypes.c_size_t(0), ctypes.c_uint(1))
    if value == -1:
        if error in (errno.ENOSYS, errno.EOPNOTSUPP, errno.EINVAL):
            raise Hold("unsupported-syscall")
        raise Hold("policy-refused")
    ABI_OBSERVED = value if 1 <= value <= 64 else 0
    if value not in (6, 7):
        raise Hold("unsupported-abi")
    return value


def install_landlock():
    global LANDLOCK_APPLIED
    need(ctypes.sizeof(RuleSet) == 24 and ctypes.sizeof(PathBeneath) == 12)
    need(RuleSet.scoped.offset == 16 and PathBeneath.parent_fd.offset == 8)
    need(prctl(38, 1)[0] == 0 and prctl(39)[0] == 1)  # PR_SET/GET_NO_NEW_PRIVS
    # Exact ABI6/7 handled FS bits 0..15, TCP rights and scope bits.
    # No ABI7 audit flag override (restrict_self flags=0).
    rules = RuleSet(0xFFFF, 3, 3)
    fd, _ = syscall(444, ctypes.byref(rules), ctypes.c_size_t(24), ctypes.c_uint(0))
    if fd < 0:
        raise Hold("policy-refused")
    try:
        directory = os.open("allowed", os.O_PATH | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
        try:
            # Read directory/file, write regular file, make regular file.
            # No execute, rename, delete, truncate or any lower privilege.
            rule = PathBeneath((1 << 1) | (1 << 2) | (1 << 3) | (1 << 8), directory)
            result, _ = syscall(445, ctypes.c_int(fd), ctypes.c_int(1), ctypes.byref(rule), ctypes.c_uint(0))
            if result != 0:
                raise Hold("policy-refused")
        finally:
            os.close(directory)
        result, _ = syscall(446, ctypes.c_int(fd), ctypes.c_uint(0))
        if result != 0:
            raise Hold("policy-refused")
        LANDLOCK_APPLIED = True
    finally:
        os.close(fd)


# Specific process-local neutral capability, not a general syscall sandbox.
# No child startup after policy, no network socket or address operation,
# no SCM_RIGHTS, namespace/mount/ptrace/process escape or new seccomp policy.
DENIED = (
    41,
    42,
    43,
    44,
    45,
    46,
    47,
    49,
    50,
    56,
    57,
    58,
    59,
    62,
    101,
    109,
    112,
    155,
    161,
    165,
    166,
    169,
    175,
    176,
    200,
    234,
    246,
    250,
    272,
    288,
    299,
    303,
    304,
    307,
    308,
    310,
    311,
    313,
    317,
    320,
    321,
    322,
    323,
    425,
    426,
    427,
    428,
    429,
    430,
    431,
    432,
    435,
    438,
    442,
    444,
    445,
    446,
)


def filter_rows():
    load = 0x20
    eq = 0x15
    ge = 0x35
    ret = 0x06
    kill = 0x80000000
    deny = 0x00050000 | errno.EPERM
    allow = 0x7FFF0000
    result = [
        (load, 0, 0, 4),
        (eq, 1, 0, 0xC000003E),
        (ret, 0, 0, kill),
        (load, 0, 0, 0),
        (ge, 0, 1, 0x40000000),
        (ret, 0, 0, kill),
    ]
    need(len(DENIED) == len(set(DENIED)) and 53 not in DENIED)
    for number in DENIED:
        result.extend(((eq, 0, 1, number), (ret, 0, 0, deny)))
    pair = []

    def require_word(at, values):
        pair.append((load, 0, 0, at))
        for index, value in enumerate(values):
            pair.append((eq, len(values) - index, 0, value))
        pair.append((ret, 0, 0, deny))

    # Full 64-bit argument words: AF_UNIX only, SOCK_STREAM with the finite
    # CLOEXEC/NONBLOCK bits, protocol zero. No pointer inspection or address.
    require_word(20, (0,))
    require_word(16, (1,))
    require_word(28, (0,))
    require_word(24, (1, 1 | 0x800, 1 | 0x80000, 1 | 0x80800))
    require_word(36, (0,))
    require_word(32, (0,))
    pair.append((ret, 0, 0, allow))
    result.append((eq, 0, len(pair), 53))
    result.extend(pair)
    result.append((ret, 0, 0, allow))
    need(len(result) <= 256 and all(0 <= jt <= 255 and 0 <= jf <= 255 for _, jt, jf, _ in result))
    return result


def evaluate_filter(rows, words):
    # Neutral authored interpreter for the four exact emitted instructions.
    # No actual syscall or policy is exercised by these arithmetic checks.
    at = 0
    value = 0
    for _ in range(len(rows)):
        need(0 <= at < len(rows))
        code, jt, jf, key = rows[at]
        if code == 0x20:
            need(key in words)
            value = words[key]
            at += 1
        elif code == 0x15:
            at += 1 + (jt if value == key else jf)
        elif code == 0x35:
            at += 1 + (jt if value >= key else jf)
        elif code == 0x06:
            return key
        else:
            raise Hold()
    raise Hold()


def check_filter(rows):
    deny = 0x00050000 | errno.EPERM
    allow = 0x7FFF0000
    kill = 0x80000000

    def decide(number, arch=0xC000003E, domain=1, kind=1, protocol=0):
        vars_by_offset = {0: number, 4: arch}
        for off, value in ((16, domain), (24, kind), (32, protocol)):
            vars_by_offset[off] = value & 0xFFFFFFFF
            vars_by_offset[off + 4] = value >> 32
        return evaluate_filter(rows, vars_by_offset)

    need(all(decide(number) == deny for number in DENIED))
    need(decide(0) == allow and decide(1) == allow)
    need(decide(0, arch=0x40000003) == kill and decide(0x40000000) == kill)
    need(all(decide(53, kind=value) == allow for value in (1, 0x801, 0x80001, 0x80801)))
    need(
        all(
            decide(53, domain=d, kind=k, protocol=p) == deny
            for d, k, p in (
                (2, 1, 0),
                (1, 2, 0),
                (1, 1, 1),
                ((1 << 32) | 1, 1, 0),
                (1, (1 << 32) | 1, 0),
                (1, 1, 1 << 32),
            )
        )
    )
    return len(DENIED) + 2 + 2 + 4 + 6


def install_seccomp():
    global SECCOMP_APPLIED
    need(ctypes.sizeof(ctypes.c_ulong) == 8 and ctypes.sizeof(Filter) == 8)
    need(ctypes.sizeof(Program) == 16 and Program.filters.offset == 8)
    rows = filter_rows()
    model_controls = check_filter(rows)
    array = (Filter * len(rows))(*(Filter(*row) for row in rows))
    program = Program(len(rows), array)
    # SECCOMP_SET_MODE_FILTER=1, flags=0. One verified thread, no TSYNC gap.
    result, _ = syscall(317, ctypes.c_uint(1), ctypes.c_uint(0), ctypes.byref(program))
    if result != 0:
        raise Hold("policy-refused")
    SECCOMP_APPLIED = True
    need(prctl(21)[0] == 2 and prctl(39)[0] == 1)
    return model_controls


def denied_open(path, flags):
    try:
        fd = os.open(path, flags | os.O_NOFOLLOW | os.O_CLOEXEC)
    except OSError as error:
        need(error.errno == errno.EACCES)
    else:
        os.close(fd)
        raise Hold()


def local_read(path, expected):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        need(os.read(fd, len(expected) + 1) == expected and not os.read(fd, 1))
    finally:
        os.close(fd)


def denied_socket(family):
    result, error = syscall(41, ctypes.c_ulong(family), ctypes.c_ulong(1), ctypes.c_ulong(0))
    if result >= 0:
        os.close(result)
        raise Hold()
    need(result == -1 and error == errno.EPERM)


def pair_control(domain, kind, protocol, accepted):
    fds = (ctypes.c_int * 2)(-1, -1)
    result, error = syscall(
        53,
        ctypes.c_ulong(domain),
        ctypes.c_ulong(kind),
        ctypes.c_ulong(protocol),
        ctypes.byref(fds),
    )
    if not accepted:
        if result == 0:
            os.close(fds[0])
            os.close(fds[1])
            raise Hold()
        need(result == -1 and error == errno.EPERM and tuple(fds) == (-1, -1))
        return
    need(result == 0 and fds[0] >= 3 and fds[1] >= 3 and fds[0] != fds[1])
    try:
        need(os.write(fds[0], b"N") == 1 and os.read(fds[1], 1) == b"N")
    finally:
        os.close(fds[0])
        os.close(fds[1])


def child(stage, source_sha, source_size, stock_sha):
    global PHASE
    boundary()
    PHASE = "source"
    need(Path.cwd().resolve(strict=True) == stage and Path(__file__) == stage / "child.py")
    deadline = time.monotonic() + 30
    source, _ = held(stage / "child.py", os.getuid(), source_size, deadline, 0o400)
    need(source[0][6] == source_size and source[1] == source_sha)
    mapped_fd_roles = set()
    stock = stock_snapshot(deadline, mapped_fd_roles)
    need(snapshot_digest(stock) == stock_sha)
    admit_libc()
    repeated_mapped_fd_roles = set()
    need(stock_snapshot(deadline, repeated_mapped_fd_roles) == stock)
    PHASE = "synthetic-roster"
    need(bounded_names(stage, 5) == {"allowed", "denied", "child.py", "home", "tmp"})
    need(os.environ["HOME"] == str(stage / "home") and os.environ["TMPDIR"] == str(stage / "tmp"))
    for name in ("allowed", "denied", "home", "tmp"):
        same_dir(stage / name, os.getuid(), 0o700)
    need(bounded_names(stage / "allowed", 1) == {"input.bin"})
    need(bounded_names(stage / "denied", 1) == {"sentinel.bin"})
    fixed_body(stage / "allowed/input.bin", INPUT, 0o600, deadline)
    fixed_body(stage / "denied/sentinel.bin", SENTINEL, 0o600, deadline)
    PHASE = "single-thread-fds"
    boundary()
    close_fd_roster(stock, mapped_fd_roles & repeated_mapped_fd_roles)
    PHASE = "abi"
    abi = query_abi()
    PHASE = "landlock"
    install_landlock()
    PHASE = "seccomp"
    model_controls = install_seccomp()
    PHASE = "filesystem"
    local_read("allowed/input.bin", INPUT)
    denied_open("denied/sentinel.bin", os.O_RDONLY)
    denied_open("denied/sentinel.bin", os.O_WRONLY)
    write_new("allowed/output.bin", OUTPUT, 0o600)
    local_read("allowed/output.bin", OUTPUT)
    PHASE = "local-ipc"
    for family in (2, 10, 1):
        denied_socket(family)
    for domain, kind, proto in (
        (2, 1, 0),
        (1, 2, 0),
        (1, 1, 1),
        ((1 << 32) | 1, 1, 0),
        (1, (1 << 32) | 1, 0),
        (1, 1, 1 << 32),
    ):
        pair_control(domain, kind, proto, False)
    pair_control(1, 1 | 0x80000, 0, True)
    row = {
        "schema": SCHEMA,
        "state": "PASS_NEUTRAL_ONLY",
        "abi": abi,
        "single_thread": True,
        "closed_fds": True,
        "no_new_privs": True,
        "landlock_applied": True,
        "seccomp_applied": True,
        "filesystem_controls": 5,
        "socket_refusals": 3,
        "socketpair_refusals": 6,
        "local_pair": 1,
        "filter_model_controls": model_controls,
        "network_requests": 0,
        "supplier_execution": "NO",
        "host_policy_mutated": "NO",
    }
    print(canonical(row).decode("ascii"), flush=True)
    return 0


def retire_failed_direct(process, pidfd):
    # The fresh parent is single-threaded, has default SIGCHLD, and has
    # installed no handler or other waiter. WNOWAIT proves this exact child
    # relationship without releasing its PID. On Linux exec clears signal
    # flags; SIGCHLD default does not automatically reap this direct child.
    # The only signal target is the held pidfd, or that unreaped direct child.
    # Never signal its group or claim complete capture on this failure path.
    deadline = time.monotonic() + 5
    flags = os.WEXITED | os.WNOHANG | os.WNOWAIT
    try:
        need(signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL)
        need(process.returncode is None)
        row = os.waitid(os.P_PID, process.pid, flags)
        if row is None:
            with contextlib.suppress(ProcessLookupError):
                if pidfd is not None:
                    signal.pidfd_send_signal(pidfd, signal.SIGKILL, None, 0)
                else:
                    # No other reaper can release this still-owned PID.
                    os.kill(process.pid, signal.SIGKILL)
        while row is None and time.monotonic() < deadline:
            time.sleep(0.01)
            row = os.waitid(os.P_PID, process.pid, flags)
        need(row is not None and row.si_pid == process.pid)
        need(row.si_code in (os.CLD_EXITED, os.CLD_KILLED, os.CLD_DUMPED))
        expected = row.si_status if row.si_code == os.CLD_EXITED else -row.si_status
        need(process.wait(timeout=max(0.01, deadline - time.monotonic())) == expected)
        return True
    except Exception:
        return False


def run_child(stage, source_sha, source_size, stock_sha):
    global DIRECT_PREDICATE, DIRECT_RETIREMENT
    # Only this newly created first-party direct child is authorized. No shell,
    # credentials, proxy, supplier or arbitrary executable / argv.
    env = dict(os.environ)
    command = [
        str(PYTHON),
        "-I",
        "-S",
        "-B",
        str(stage / "child.py"),
        "child",
        str(stage),
        str(source_size),
        source_sha,
        stock_sha,
    ]
    rows = {"stdout": bytearray(), "stderr": bytearray()}
    failure = False
    dual_eof = False
    owned = False
    direct = None
    pidfd = None
    DIRECT_PREDICATE = "parent-boundary"
    boundary()
    DIRECT_PREDICATE = "parent-sigchld"
    need(signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL)
    DIRECT_PREDICATE = "launch"
    process = subprocess.Popen(
        command,
        cwd=stage,
        env=env,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        start_new_session=True,
        close_fds=True,
        preexec_fn=constrain_child,
    )
    try:
        DIRECT_PREDICATE = "pipe-roles"
        need(process.stdout is not None and process.stderr is not None)
        DIRECT_PREDICATE = "pidfd"
        pidfd = os.pidfd_open(process.pid, 0)
        DIRECT_PREDICATE = "owned-group"
        owned = os.getpgid(process.pid) == process.pid
        need(owned)
        deadline = time.monotonic() + 45
        DIRECT_PREDICATE = "capture-setup"
        with selectors.DefaultSelector() as selector:
            for name, stream in (("stdout", process.stdout), ("stderr", process.stderr)):
                os.set_blocking(stream.fileno(), False)
                selector.register(stream, selectors.EVENT_READ, name)
            DIRECT_PREDICATE = "capture-read"
            while selector.get_map() and not failure:
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    DIRECT_PREDICATE = "capture-deadline"
                    failure = True
                    break
                for key, _ in selector.select(min(remaining, 0.25)):
                    try:
                        data = os.read(key.fileobj.fileno(), 4096)
                    except BlockingIOError:
                        continue
                    if not data:
                        selector.unregister(key.fileobj)
                        continue
                    target = rows[key.data]
                    if len(data) > 8192 - len(target):
                        DIRECT_PREDICATE = "capture-limit"
                        failure = True
                        break
                    target.extend(data)
            dual_eof = not selector.get_map()
        if not failure:
            DIRECT_PREDICATE = "capture-dual-eof"
        need(not failure and dual_eof)
        DIRECT_PREDICATE = "direct-wait"
        direct = process.wait(timeout=max(0.1, deadline - time.monotonic()))
        DIRECT_RETIREMENT = "KNOWN_DIRECT_ONLY"
        DIRECT_PREDICATE = "pipe-retirement"
    except Exception:
        terminal_known = retire_failed_direct(process, pidfd)
        DIRECT_RETIREMENT = "KNOWN_DIRECT_ONLY" if terminal_known else "UNKNOWN"
        raise Hold("direct-gate-retired" if terminal_known else "direct-terminal-unknown") from None
    finally:
        if pidfd is not None:
            os.close(pidfd)
        for stream in (process.stdout, process.stderr):
            if stream is not None:
                stream.close()
    DIRECT_PREDICATE = "group-absence-query"
    try:
        os.killpg(process.pid, 0)
    except ProcessLookupError:
        retired = True
    else:
        retired = False
    DIRECT_PREDICATE = "post-owned"
    need(owned)
    DIRECT_PREDICATE = "post-dual-eof"
    need(dual_eof)
    DIRECT_PREDICATE = "post-group-absence"
    need(retired)
    DIRECT_PREDICATE = "post-direct-code"
    need(direct in (0, 78))
    DIRECT_RETIREMENT = "NATURAL_COMPLETE"
    return direct, process.pid, {name: bytes(body) for name, body in rows.items()}


def child_stderr_diagnostic(raw, source_path, source_body):
    # Exact first-party warning shape only; no text, path or warning count
    # escapes. Unknown nonempty streams never become accepted evidence.
    known_line = b"class PathBeneath(ctypes.Structure):"
    source_lines = source_body.splitlines()
    known = False
    if source_lines.count(known_line) == 1:
        line_number = str(source_lines.index(known_line) + 1).encode("ascii")
        prefix = os.fsencode(source_path) + b":" + line_number + b": "
        known = (
            raw.startswith(prefix)
            and len(raw) == len(prefix) + 283
            and hashlib.sha256(raw[len(prefix) :]).hexdigest()
            == "cde343c6f19f1a3b9c8402d8e0503aae071685564ed58e31ca531e3233247443"
        )
    return {
        "child_stderr_bytes": len(raw),
        "child_stderr_sha256": hashlib.sha256(raw).hexdigest(),
        "child_stderr_class": "CPYTHON_PACK_LAYOUT_WARNING" if known else "OTHER_NONEMPTY",
    }


def parent(stage, expected_size, expected_sha, root, workspace):
    global PHASE, DIRECT_PREDICATE, CHILD_STDERR_DIAGNOSTIC
    boundary()
    need(root == Path("/home/runner/work/_temp") and root.resolve(strict=True) == root and root.is_dir())
    need(workspace == Path("/home/runner/work/FlitzZip/FlitzZip") and workspace.resolve(strict=True) == workspace)
    need(stage.parent == root and Path.cwd() == workspace)
    need(Path(__file__) == workspace / "tools/semgrep_security3_hosted_boundary_neutral.py")
    parent_mark = root.lstat()
    need(parent_mark.st_uid == os.getuid() and stat.S_ISDIR(parent_mark.st_mode) and not parent_mark.st_mode & 0o7022)
    deadline = time.monotonic() + 60
    PHASE = "source"
    source_path = Path(__file__)
    source, body = held(source_path, os.getuid(), expected_size, deadline, collect=True)
    need(body is not None and source[0][6] == expected_size and source[1] == expected_sha)
    PHASE = "synthetic-roster"
    stage_mark = same_dir(stage, os.getuid(), 0o700)
    need(bounded_names(stage, 2) == {"home", "tmp"})
    need(os.environ["HOME"] == str(stage / "home") and os.environ["TMPDIR"] == str(stage / "tmp"))
    for name in ("home", "tmp"):
        same_dir(stage / name, os.getuid(), 0o700)
        need(not bounded_names(stage / name, 0))
    os.umask(0o077)
    for name in ("allowed", "denied"):
        (stage / name).mkdir(mode=0o700)
    dir_marks = {name: same_dir(stage / name, os.getuid(), 0o700) for name in ("allowed", "denied", "home", "tmp")}
    write_new(stage / "child.py", body, 0o400)
    write_new(stage / "allowed/input.bin", INPUT, 0o600)
    write_new(stage / "denied/sentinel.bin", SENTINEL, 0o600)
    before_input = fixed_body(stage / "allowed/input.bin", INPUT, 0o600, deadline)
    before_denied = fixed_body(stage / "denied/sentinel.bin", SENTINEL, 0o600, deadline)
    before_child = fixed_body(stage / "child.py", body, 0o400, deadline)
    PHASE = "stock"
    stock = stock_snapshot(deadline)
    stock_sha = snapshot_digest(stock)
    PHASE = "direct"
    direct, direct_pid, raw = run_child(stage, expected_sha, expected_size, stock_sha)
    DIRECT_PREDICATE = "child-stderr-empty"
    if raw["stderr"]:
        CHILD_STDERR_DIAGNOSTIC = child_stderr_diagnostic(raw["stderr"], stage / "child.py", body)
    need(not raw["stderr"])
    DIRECT_PREDICATE = "child-stdout-final-lf"
    need(raw["stdout"].endswith(b"\n"))
    DIRECT_PREDICATE = "child-stdout-one-row"
    need(raw["stdout"].count(b"\n") == 1)
    DIRECT_PREDICATE = "child-json-decode"
    result = json.loads(raw["stdout"])
    DIRECT_PREDICATE = "child-canonical"
    need(canonical(result) + b"\n" == raw["stdout"])
    DIRECT_PREDICATE = "child-object-type"
    need(type(result) is dict)
    PHASE = "repeat"
    need(stock_snapshot(deadline) == stock)
    need(held(source_path, os.getuid(), expected_size, deadline, collect=True) == (source, body))
    need(same_dir(stage, os.getuid(), 0o700) == stage_mark)
    need(root.resolve(strict=True) == root and mark(root.lstat())[:6] == mark(parent_mark)[:6])
    need(all(same_dir(stage / name, os.getuid(), 0o700) == row for name, row in dir_marks.items()))
    need(fixed_body(stage / "child.py", body, 0o400, deadline) == before_child)
    need(fixed_body(stage / "allowed/input.bin", INPUT, 0o600, deadline) == before_input)
    need(fixed_body(stage / "denied/sentinel.bin", SENTINEL, 0o600, deadline) == before_denied)
    need(bounded_names(stage, 5) == {"allowed", "denied", "child.py", "home", "tmp"})
    for name in ("home", "tmp"):
        same_dir(stage / name, os.getuid(), 0o700)
        need(not bounded_names(stage / name, 0))
    need(bounded_names(stage / "denied", 1) == {"sentinel.bin"})
    if direct == 0:
        fixed = {
            "schema": SCHEMA,
            "state": "PASS_NEUTRAL_ONLY",
            "single_thread": True,
            "closed_fds": True,
            "no_new_privs": True,
            "landlock_applied": True,
            "seccomp_applied": True,
            "filesystem_controls": 5,
            "socket_refusals": 3,
            "socketpair_refusals": 6,
            "local_pair": 1,
            "filter_model_controls": len(DENIED) + 14,
            "network_requests": 0,
            "supplier_execution": "NO",
            "host_policy_mutated": "NO",
        }
        need(
            set(result) == set(fixed) | {"abi"}
            and all(type(result[k]) is type(v) and result[k] == v for k, v in fixed.items())
        )
        need(type(result["abi"]) is int and result["abi"] in (6, 7))
        need(bounded_names(stage / "allowed", 2) == {"input.bin", "output.bin"})
        fixed_body(stage / "allowed/output.bin", OUTPUT, 0o600, deadline)
    else:
        expected_keys = {
            "schema",
            "state",
            "phase",
            "reason",
            "abi_observed",
            "landlock_call_success",
            "seccomp_call_success",
        }
        if result.get("phase") == "single-thread-fds":
            expected_keys.add("child_fd_predicate")
            need(type(result.get("child_fd_predicate")) is str and result["child_fd_predicate"] in CHILD_FD_PREDICATES)
            if result["child_fd_predicate"] == "fd-roster-scan":
                expected_keys.add("child_fd_roster_class")
                need(
                    type(result.get("child_fd_roster_class")) is str
                    and result["child_fd_roster_class"] in CHILD_FD_ROSTER_CLASSES
                )
        need(set(result) == expected_keys and result["schema"] == SCHEMA)
        need(result["state"] == "HOLD" and type(result["phase"]) is str and result["phase"] in PHASES)
        need(type(result["reason"]) is str and result["reason"] in REASONS)
        need(type(result["abi_observed"]) is int and 0 <= result["abi_observed"] <= 64)
        need(type(result["landlock_call_success"]) is bool and type(result["seccomp_call_success"]) is bool)
        need(not result["seccomp_call_success"] or result["landlock_call_success"])
        need(not result["landlock_call_success"] or result["abi_observed"] in (6, 7))
        need(bounded_names(stage / "allowed", 2) in ({"input.bin"}, {"input.bin", "output.bin"}))
    typed = {
        "schema": SCHEMA,
        "state": result["state"],
        "child": result,
        "direct_rc": direct,
        "direct_pid": direct_pid,
        "natural_retired": True,
        "direct_group_absent": True,
        "dual_eof": True,
        "stock_roles": len(stock),
        "stock_roster_sha256": stock_sha,
        "stock_repeat": True,
        "source_sha256": expected_sha,
        "source_repeat": True,
        "input_repeat": True,
        "network_requests": 0,
        "supplier_execution": "NO",
        "stdout_bytes": len(raw["stdout"]),
        "stdout_sha256": hashlib.sha256(raw["stdout"]).hexdigest(),
        "stderr_bytes": len(raw["stderr"]),
        "stderr_sha256": hashlib.sha256(raw["stderr"]).hexdigest(),
    }
    print(canonical(typed).decode("ascii"), flush=True)
    return direct


def main():
    need(len(sys.argv) in (6, 7) and sys.argv[1] in ("parent", "child"))
    mode, raw_stage, raw_size, sha = sys.argv[1:5]
    stage = Path(raw_stage)
    need(stage.resolve(strict=True) == stage and stage.is_absolute())
    need(re.fullmatch(r"flitz-security3-hosted-neutral-[A-Za-z0-9_-]+", stage.name) is not None)
    need(re.fullmatch(r"[1-9][0-9]{0,5}", raw_size) is not None and 0 < int(raw_size) <= 65536)
    need(re.fullmatch(r"[0-9a-f]{64}", sha) is not None)
    if mode == "parent":
        need(len(sys.argv) == 7)
        return parent(stage, int(raw_size), sha, Path(sys.argv[5]), Path(sys.argv[6]))
    need(len(sys.argv) == 6 and re.fullmatch(r"[0-9a-f]{64}", sys.argv[5]) is not None)
    return child(stage, sha, int(raw_size), sys.argv[5])


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        reason = error.reason if isinstance(error, Hold) else "unknown"
        row = {
            "schema": SCHEMA,
            "state": "HOLD",
            "phase": PHASE if PHASE in PHASES else "unassessed",
            "reason": reason if reason in REASONS else "unknown",
            "abi_observed": ABI_OBSERVED,
            "landlock_call_success": LANDLOCK_APPLIED,
            "seccomp_call_success": SECCOMP_APPLIED,
        }
        # Parent direct and child descriptor HOLDs expose only closed first
        # predicate labels. Every prior success schema is unchanged.
        if PHASE == "single-thread-fds":
            row["child_fd_predicate"] = CHILD_FD_PREDICATE if CHILD_FD_PREDICATE in CHILD_FD_PREDICATES else "unknown"
            if CHILD_FD_PREDICATE == "fd-roster-scan":
                row["child_fd_roster_class"] = (
                    CHILD_FD_ROSTER_CLASS if CHILD_FD_ROSTER_CLASS in CHILD_FD_ROSTER_CLASSES else "UNASSESSED"
                )
        if PHASE == "direct":
            row["direct_predicate"] = DIRECT_PREDICATE if DIRECT_PREDICATE in DIRECT_PREDICATES else "unknown"
            row["direct_retirement"] = DIRECT_RETIREMENT if DIRECT_RETIREMENT in DIRECT_RETIREMENTS else "UNKNOWN"
            if (
                DIRECT_PREDICATE == "child-stderr-empty"
                and DIRECT_RETIREMENT == "NATURAL_COMPLETE"
                and CHILD_STDERR_DIAGNOSTIC is not None
            ):
                row.update(CHILD_STDERR_DIAGNOSTIC)
        print(canonical(row).decode("ascii"), flush=True)
        raise SystemExit(78) from None
