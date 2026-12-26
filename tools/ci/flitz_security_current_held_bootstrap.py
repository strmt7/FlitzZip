"""Original same-job held current native receipt bootstrap.

Run as an exact reviewed inline source body in a closed workflow step. It
does not run Git, an analyzer, supplier, subprocess, network or upload. The
stock-only mode uses trivial original in-memory source, not a checkout.
The current-only mode observes the existing producer's same-job captures.
Unknown authority or lifetime is a typed HOLD; no security method is skipped.
"""

import __future__

import _imp
import _strptime
import binascii
import calendar
import collections
import contextlib
import datetime
import encodings.cp437
import errno
import fcntl
import hashlib
import importlib.machinery as machinery
import io
import json
import locale
import os
import pathlib
import re
import resource
import signal
import stat
import struct
import subprocess
import sys
import time
import types
import zipfile
import zipimport
from pathlib import Path

MIB = 1024**2
PYTHON = Path("/usr/bin/python3.12")
GIT = Path("/usr/bin/git")
PYTHON_PIN = (8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f")
GIT_PIN = (4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801")
IMAGE = "20261129.29.1"
IMAGE_VERSION_ENV = "ImageVersion"
STOCK_PATH = ["/usr/lib/python312.zip", "/usr/lib/python3.12", "/usr/lib/python3.12/lib-dynload"]
EMPTY_INIT = Path("/usr/lib/python3.12/urllib/__init__.py")
EMPTY_SHA = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
BASE_ENV = {
    "PATH": "/usr/bin:/bin",
    "LANG": "C.UTF-8",
    "LC_ALL": "C.UTF-8",
    "HOME": "/nonexistent",
    "TMPDIR": "/nonexistent",
}
FIELD_NAMES = (
    "GITHUB_REPOSITORY",
    "GITHUB_REPOSITORY_OWNER",
    "GITHUB_REF",
    "GITHUB_REF_TYPE",
    "GITHUB_SHA",
    "GITHUB_WORKFLOW_SHA",
    "GITHUB_WORKFLOW_REF",
    "GITHUB_EVENT_NAME",
    "GITHUB_RUN_ATTEMPT",
    "GITHUB_RUN_ID",
    "GITHUB_SERVER_URL",
    "RUNNER_ENVIRONMENT",
    "RUNNER_OS",
    "RUNNER_ARCH",
    IMAGE_VERSION_ENV,
    "FLITZ_EXPECTED_HEAD",
)
OUTER_ENV = (
    "GITHUB_WORKSPACE",
    "RUNNER_TEMP",
    "GITHUB_EVENT_PATH",
    "FLITZ_HELD_BOOTSTRAP_BYTES",
    "FLITZ_HELD_BOOTSTRAP_SHA256",
)
WORKFLOW = ".github/workflows/flitz-security-coverage-receipt.yml"
BOOTSTRAP = "tools/ci/flitz_security_current_held_bootstrap.py"
SOURCE_ROLES = (
    WORKFLOW,
    "tools/ci/flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_coverage.py",
    "tools/ci/test_flitz_security_coverage.py",
    "tools/ci/test_flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_route.py",
    "tools/ci/flitz_security_event_route.py",
    "tools/ci/flitz_security_current_receipt.py",
    "tools/ci/flitz_security_current_held.py",
    BOOTSTRAP,
)
PINS = {
    "tools/ci/flitz_native_coverage_hosted.py": (
        47191,
        "ffdef1d472a22ac5ed7bded2cacce2f85cb36d106585c92e8b8d83c80d4d3e8e",
    ),
    "tools/ci/flitz_security_coverage.py": (17471, "e5b42e9d781ad35b0fba3fa9285121875d368350692b5ec56867b19cefc4e668"),
    "tools/ci/test_flitz_security_coverage.py": (
        34542,
        "55d1cf41c8855ee14b084500fc6ddb7e1144ebdb1b951dd2925d311db8313bb5",
    ),
    "tools/ci/test_flitz_native_coverage_hosted.py": (
        22306,
        "67e559d2eb31dc7fab113bbf739c3da5fff2780fdea33c3006561ea0cd3147d1",
    ),
    "tools/ci/flitz_security_route.py": (20753, "ce73c9cf5decc002100120b613c58de775a9496a694bade541348b4df928d551"),
    "tools/ci/flitz_security_event_route.py": (
        24514,
        "0324cedbe4b081070d74c05550a5355086d45aeae54a3847bedef9cca66249a3",
    ),
    "tools/ci/flitz_security_current_receipt.py": (
        17786,
        "3dab32037e420c403db1b599a1de0c6876459fea88b28b32f1b6dd8ab9136424",
    ),
    "tools/ci/flitz_security_current_held.py": (
        10416,
        "2ecee9b726453d3612c70167c530b9d9119b4cb2013db53c97b84b3bd578f22c",
    ),
}
LABELS = (
    "git-version",
    "before-format",
    "before-head",
    "before-top",
    "commit",
    "listing",
    "batch-check",
    "batch",
    "after-format",
    "after-head",
    "after-top",
)
STDOUT_CAPS = (256, 32, 128, 4096, 2 * MIB, 32 * MIB, 2 * MIB, 128 * MIB, 32, 128, 4096)
PRIVATE_CAPS = {
    "objects.stdin": 2 * MIB,
    "native-private-census.json": 4 * MIB,
    "coverage-private-status.json": 4 * MIB,
    "observer-private-receipt.json": 4 * MIB,
} | {
    key: cap
    for label, stdout_cap in zip(LABELS, STDOUT_CAPS, strict=True)
    for key, cap in (
        ("receipt-" + label + ".json", 65536),
        (label + ".stdout", stdout_cap),
        (label + ".stderr", 65536),
    )
}
DIRECTORY_NAMES = {"receipt": sorted([*PRIVATE_CAPS, "home", "tmp"]), "home": [], "tmp": []}
MODULE_NAMES = (
    "flitz_security_coverage",
    "flitz_native_coverage_hosted",
    "flitz_security_route",
    "flitz_security_event_route",
    "flitz_security_current_receipt",
    "flitz_security_current_held",
)
MODULES = set(MODULE_NAMES)
SYNTHETIC_ROWS = (
    ("flitz_security_coverage.py", b"VALUE = 7\n"),
    ("flitz_native_coverage_hosted.py", b"import flitz_security_coverage as coverage\nVALUE = coverage.VALUE + 11\n"),
    ("flitz_security_route.py", b"VALUE = 13\n"),
    (
        "flitz_security_event_route.py",
        b"import flitz_security_coverage as coverage\n"
        b"import flitz_security_route as route\n"
        b"VALUE = coverage.VALUE + route.VALUE\n",
    ),
    (
        "flitz_security_current_receipt.py",
        b"import flitz_native_coverage_hosted as host\n"
        b"import flitz_security_coverage as coverage\n"
        b"import flitz_security_event_route as event_route\n"
        b"import flitz_security_route as route\n"
        b"VALUE = host.VALUE + coverage.VALUE + event_route.VALUE + route.VALUE\n",
    ),
    (
        "flitz_security_current_held.py",
        b"import flitz_security_current_receipt as current\n"
        b"import flitz_security_route as route\n"
        b"VALUE = current.VALUE + route.VALUE\n",
    ),
)
ACTUAL_ARCHIVE_PIN = (138953, "3c53e9e5f49fc65feeab053644342fa7cb1d14ccd1ecdf2bdd282873efb6b126")
SYNTHETIC_ARCHIVE_PIN = (1396, "77975ee57b0af09a75c9651b0bfaa002ff1a49957e0532142fc67e0de5d263c0")
ARCHIVE_CAP = MIB
SOURCE_CAP = 2 * MIB
STOCK_CAP = 64 * MIB
DIR_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
READ_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK
MFD_NOEXEC_SEAL = 0x8
F_SEAL_EXEC = 0x20
SEALS = 0x2F
ANON_NAME = "flitz-current-held-source-r2c"
PHASE = "startup"
STICKY = False
AUDIT_PROBE_COUNT = 0
FORBIDDEN = {
    "os.chdir",
    "os.chmod",
    "os.chown",
    "os.exec",
    "os.fork",
    "os.forkpty",
    "os.kill",
    "os.link",
    "os.mkdir",
    "os.posix_spawn",
    "os.remove",
    "os.rename",
    "os.rmdir",
    "os.symlink",
    "os.system",
    "os.truncate",
    "os.utime",
    "os.setxattr",
    "os.removexattr",
    "shutil.copyfile",
    "shutil.copymode",
    "shutil.copystat",
    "shutil.rmtree",
    "tempfile.mkstemp",
    "tempfile.mkdtemp",
}
# All fixed stock imports are loaded before archive-only path selection.
PRELOADED = (
    ("__future__", __future__),
    ("_imp", _imp),
    ("_strptime", _strptime),
    ("calendar", calendar),
    ("collections", collections),
    ("contextlib", contextlib),
    ("datetime", datetime),
    ("encodings.cp437", encodings.cp437),
    ("hashlib", hashlib),
    ("importlib.machinery", machinery),
    ("io", io),
    ("json", json),
    ("locale", locale),
    ("os", os),
    ("pathlib", pathlib),
    ("re", re),
    ("resource", resource),
    ("signal", signal),
    ("stat", stat),
    ("subprocess", subprocess),
    ("sys", sys),
    ("time", time),
    ("types", types),
    ("zipfile", zipfile),
    ("zipimport", zipimport),
)


class Hold(ValueError):
    """Fixed refusal; no raw path, body or exception is emitted."""


def need(ok):
    if not ok:
        raise Hold()


def live(deadline):
    need(time.monotonic() <= deadline and not STICKY)


def mark(row):
    # Same exact ctime then mtime order as the original hosted producer.
    return [
        row.st_dev,
        row.st_ino,
        row.st_mode,
        row.st_uid,
        row.st_gid,
        row.st_nlink,
        row.st_size,
        row.st_ctime_ns,
        row.st_mtime_ns,
    ]


def pin(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


def strong(value):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def canonical_path(value):
    need(type(value) is str and 0 < len(value) <= 4096 and all(32 <= ord(ch) < 127 for ch in value))
    path = Path(value)
    need(
        path.is_absolute()
        and str(path) == value
        and not value.startswith("//")
        and "\\" not in value
        and "." not in path.parts
        and ".." not in path.parts
        and len(path.parts) <= 12
    )
    need(path.resolve(strict=True) == path)
    return path


def bounded_names(path_or_fd, cap):
    names = set()
    with os.scandir(path_or_fd) as entries:
        for entry in entries:
            need(len(names) < cap and entry.name not in names)
            names.add(entry.name)
    return names


def fd_roster(expected):
    need(len(expected) <= 120 and {0, 1, 2} <= expected)
    names = bounded_names("/proc/self/fd", len(expected) + 1)
    need(all(re.fullmatch(r"0|[1-9][0-9]{0,2}", name) for name in names))
    observed = set()
    vanished = 0
    for name in names:
        fd = int(name)
        try:
            flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        except OSError as error:
            need(error.errno == errno.EBADF and fd not in expected)
            vanished += 1
        else:
            need(type(flags) is int and (fd < 3 or flags == fcntl.FD_CLOEXEC))
            observed.add(fd)
    need(observed == expected and vanished <= 1)


def audit(event, args):
    global STICKY, AUDIT_PROBE_COUNT
    if event == "flitz.current_held.audit_probe":
        if (
            type(args) is not tuple
            or len(args) != 2
            or type(args[0]) is not str
            or type(args[1]) is not int
            or args != ("fixed-current-held-registration", 1)
            or AUDIT_PROBE_COUNT != 0
        ):
            STICKY = True
            raise Hold()
        AUDIT_PROBE_COUNT = 1
        return
    forbidden = event in FORBIDDEN or event.startswith(("socket.", "ctypes.", "subprocess."))
    if event == "open":
        mode = args[1] if len(args) > 1 else None
        flags = args[2] if len(args) > 2 else None
        forbidden |= isinstance(mode, str) and any(ch in mode for ch in "wax+")
        forbidden |= type(flags) is int and bool(
            flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
        )
    if forbidden:
        STICKY = True
        raise Hold()


def boundary(mode):
    need(sys.platform == "linux" and os.uname().machine == "x86_64")
    need(sys.implementation.name == "cpython" and sys.version_info[:3] == (3, 12, 3))
    need(sys.executable == str(PYTHON) and Path("/proc/self/exe").resolve(strict=True) == PYTHON)
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.ignore_environment
        and sys.flags.dont_write_bytecode
        and sys.flags.optimize == 0
    )
    need(sys.path == STOCK_PATH and os.getuid() == os.geteuid() > 0 and os.getgid() == os.getegid() > 0)
    need(sys.argv == ["-", mode] and mode in ("stock-only", "current-only"))
    expected = set(BASE_ENV) if mode == "stock-only" else set(BASE_ENV) | set(FIELD_NAMES) | set(OUTER_ENV)
    need(set(os.environ) == expected and all(os.environ[k] == v for k, v in BASE_ENV.items()))
    if mode == "current-only":
        need(os.environ[IMAGE_VERSION_ENV] == IMAGE)
    with Path("/proc/self/status").open("rb") as stream:
        raw = stream.read(16385)
    need(len(raw) <= 16384)
    for name in (b"CapInh", b"CapPrm", b"CapEff", b"CapAmb"):
        need(re.findall(rb"^" + name + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16])
    need(re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"])
    need(bounded_names("/proc/self/task", 1) == {str(os.getpid())})


def protected_parent(path):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    for parent in (path, *path.parents):
        row = parent.lstat()
        need(
            stat.S_ISDIR(row.st_mode)
            and row.st_uid == row.st_gid == 0
            and not row.st_mode & 0o7022
            and not os.access(parent, os.W_OK)
        )


def read_digest(fd, expected, deadline, *, collect):
    size = expected[6]
    need(mark(os.fstat(fd)) == expected)
    h = hashlib.sha256()
    out = bytearray() if collect else None
    at = 0
    while at < size:
        live(deadline)
        chunk = os.pread(fd, min(65536, size - at), at)
        need(type(chunk) is bytes and 0 < len(chunk) <= size - at)
        at += len(chunk)
        h.update(chunk)
        if out is not None:
            out.extend(chunk)
    need(os.pread(fd, 1, size) == b"" and mark(os.fstat(fd)) == expected)
    return (size, h.hexdigest()), bytes(out) if out is not None else None


def protected_file(path, deadline):
    need(path.is_relative_to(Path("/usr")) and path.resolve(strict=True) == path)
    protected_parent(path.parent)
    row = path.lstat()
    need(
        stat.S_ISREG(row.st_mode)
        and row.st_uid == row.st_gid == 0
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and not os.access(path, os.W_OK)
        and ((path == EMPTY_INIT and row.st_size == 0) or (path != EMPTY_INIT and 0 < row.st_size <= STOCK_CAP))
    )
    expected = mark(row)
    fd = os.open(path, READ_FLAGS)
    try:
        p, _ = read_digest(fd, expected, deadline, collect=False)
    finally:
        os.close(fd)
    need(mark(path.lstat()) == expected)
    need(path != EMPTY_INIT or p == (0, EMPTY_SHA))
    return expected, p


def stock_snapshot(mode, deadline):
    boundary(mode)
    need(
        len({name for name, module in PRELOADED}) == len(PRELOADED)
        and all(
            type(module) is types.ModuleType and module.__name__ == name and sys.modules.get(name) is module
            for name, module in PRELOADED
        )
    )
    paths = {PYTHON, GIT}
    for path in map(Path, sys.path):
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for name, module in tuple(sys.modules.items()):
        if name in MODULES:
            continue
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
            paths.add(path.resolve(strict=True))
    need(1 <= len(paths) <= 256)
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected_file(path, deadline)
        total += row[0][6]
        need(total <= 160 * MIB)
        result[str(path)] = row
    need(result[str(PYTHON)][1] == PYTHON_PIN and result[str(GIT)][1] == GIT_PIN)
    return result


class Custody:
    """Fixed no-follow read-only held role owner; never mutates named files."""

    def __init__(self, owner, deadline):
        self.owner = owner
        self.deadline = deadline
        self.owned = {0, 1, 2}
        self.order = []
        self.dirs = {}
        self.files = {}
        self.identities = set()
        self.closed = False
        self.unknown = False

    def remember(self, fd):
        if fd < 3 or fd in self.owned:
            self.unknown = True
            raise Hold()
        self.owned.add(fd)
        self.order.append(fd)
        need(len(self.owned) <= 120)
        need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
        return fd

    def identity(self, stamp):
        identity = tuple(stamp[:2])
        need(identity not in self.identities)
        self.identities.add(identity)

    def directory(self, path):
        live(self.deadline)
        path = canonical_path(str(path))
        if path in self.dirs:
            return self.dirs[path][0]
        if path == Path("/"):
            parent = None
            need(len(self.owned) < 120)
            fd = self.remember(os.open("/", DIR_FLAGS))
        else:
            parent = self.directory(path.parent)
            need(path.name not in (".", "..") and "/" not in path.name)
            need(len(self.owned) < 120)
            fd = self.remember(os.open(path.name, DIR_FLAGS, dir_fd=parent))
        row = os.fstat(fd)
        expected = mark(row)
        need(
            stat.S_ISDIR(row.st_mode)
            and (row.st_uid, row.st_gid) in ((0, 0), self.owner)
            and not row.st_mode & 0o7022
            and expected[:6] == mark(path.lstat())[:6]
        )
        if parent is not None:
            need(expected[:6] == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))[:6])
        self.identity(expected)
        self.dirs[path] = (fd, expected, parent)
        return fd

    def file(self, path, cap, owner, modes, *, collect):
        live(self.deadline)
        path = canonical_path(str(path))
        need(path not in self.files)
        parent = self.directory(path.parent)
        need(len(self.owned) < 120)
        fd = self.remember(os.open(path.name, READ_FLAGS, dir_fd=parent))
        row = os.fstat(fd)
        expected = mark(row)
        need(
            stat.S_ISREG(row.st_mode)
            and stat.S_IMODE(row.st_mode) in modes
            and (row.st_uid, row.st_gid) == owner
            and row.st_nlink == 1
            and 0 <= row.st_size <= cap
            and mark(path.lstat()) == expected
            and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == expected
        )
        self.identity(expected)
        actual, raw = read_digest(fd, expected, self.deadline, collect=collect)
        need(
            mark(path.lstat()) == expected
            and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == expected
        )
        self.files[path] = (fd, expected, parent, actual)
        if collect:
            need(type(raw) is bytes and pin(raw) == actual)
            return {"raw": raw, "mark": expected}
        return {"pin": list(actual), "mark": expected}

    def private_dir(self, path, names):
        fd = self.directory(path)
        row = os.fstat(fd)
        expected = self.dirs[path][1]
        need(
            mark(row) == expected
            and (row.st_uid, row.st_gid) == self.owner
            and stat.S_IMODE(row.st_mode) == 0o700
            and row.st_nlink > 0
            and row.st_size <= MIB
            and bounded_names(fd, len(names)) == set(names)
        )
        return expected

    def absent(self, parent, leaf):
        need(leaf not in (".", "..") and "/" not in leaf)
        fd = self.directory(parent)
        try:
            os.stat(leaf, dir_fd=fd, follow_symlinks=False)
        except FileNotFoundError:
            return
        raise Hold()

    def repeat(self):
        for path, (fd, expected, parent) in self.dirs.items():
            live(self.deadline)
            need(mark(os.fstat(fd))[:6] == expected[:6] == mark(path.lstat())[:6])
            if parent is not None:
                need(mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))[:6] == expected[:6])
        for path, (fd, expected, parent, actual) in self.files.items():
            live(self.deadline)
            p, _ = read_digest(fd, expected, self.deadline, collect=False)
            need(
                p == actual
                and mark(path.lstat()) == expected
                and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == expected
            )
        fd_roster(self.owned)

    def close(self):
        if self.closed:
            return False
        self.closed = True
        ok = not self.unknown
        for fd in reversed(self.order):
            # Clear ownership before the single close. Never retry a close
            # whose originating descriptor retirement is uncertain.
            self.owned.discard(fd)
            try:
                os.close(fd)
            except OSError:
                ok = False
            try:
                fcntl.fcntl(fd, fcntl.F_GETFD)
            except OSError as error:
                if error.errno != errno.EBADF:
                    ok = False
            else:
                ok = False
        self.order.clear()
        if self.owned != {0, 1, 2}:
            ok = False
        try:
            fd_roster({0, 1, 2})
        except (Hold, OSError):
            ok = False
        return ok


def current_paths():
    workspace = canonical_path(os.environ["GITHUB_WORKSPACE"])
    temporary = canonical_path(os.environ["RUNNER_TEMP"])
    event = canonical_path(os.environ["GITHUB_EVENT_PATH"])
    need(
        Path.cwd().resolve(strict=True) == workspace
        and not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and event.is_relative_to(temporary)
        and event != temporary
    )
    env = {name: os.environ[name] for name in FIELD_NAMES}
    repo = env["GITHUB_REPOSITORY"]
    widths = {"strmt7/FlitzZip": 40, "strmt7/FlitzFS": 40, "strmt7/FlitzRAM": 64}
    need(repo in widths and env["GITHUB_REPOSITORY_OWNER"] == "strmt7")
    head = env["GITHUB_SHA"]
    need(
        re.fullmatch(r"[a-f0-9]{" + str(widths[repo]) + r"}", head) is not None
        and head != "0" * widths[repo]
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
        and env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env[IMAGE_VERSION_ENV] == IMAGE
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None
        and env["GITHUB_EVENT_NAME"] in ("push", "workflow_dispatch")
        and env["FLITZ_EXPECTED_HEAD"] == ("" if env["GITHUB_EVENT_NAME"] == "push" else head)
    )
    work = temporary / ("flitz-native-source-receipt-" + env["GITHUB_RUN_ID"])
    need(work.parent == temporary and canonical_path(str(work)) == work)
    extent = os.environ["FLITZ_HELD_BOOTSTRAP_BYTES"]
    sha = os.environ["FLITZ_HELD_BOOTSTRAP_SHA256"]
    need(re.fullmatch(r"[1-9][0-9]{0,6}", extent) is not None and 0 < int(extent) <= SOURCE_CAP and strong(sha))
    # These two values are fixed literals in the independently reviewed
    # workflow containing the exact inline body. They are not event inputs.
    expected = PINS | {BOOTSTRAP: (int(extent), sha)}
    need(set(expected) == set(SOURCE_ROLES) - {WORKFLOW})
    return workspace, temporary, event, work, env, expected


def absence_receipt(custody, gitdir):
    custody.absent(gitdir / "objects" / "info", "alternates")
    custody.absent(gitdir / "objects" / "info", "http-alternates")
    custody.absent(gitdir, "commondir")
    custody.absent(gitdir / "info", "grafts")


def held_sources(custody, workspace, expected):
    fd = custody.directory(workspace)
    need((os.fstat(fd).st_uid, os.fstat(fd).st_gid) == custody.owner)
    results = {}
    total = 0
    for role in SOURCE_ROLES:
        entry = custody.file(workspace / role, SOURCE_CAP, custody.owner, (0o644,), collect=True)
        raw = entry["raw"]
        need(raw and (role == WORKFLOW or pin(raw) == expected[role]))
        total += len(raw)
        need(total <= 8 * MIB)
        results[role] = entry
    return results


def held_snapshot(custody, workspace, event, work, source, stock):
    gitdir = workspace / ".git"
    absence_receipt(custody, gitdir)
    # Private source material is already captured by the existing, separately
    # qualified producer. No new Git or supplier read/action is performed.
    dirs = {"receipt": work, "home": work / "home", "tmp": work / "tmp"}
    dir_marks = {role: custody.private_dir(path, DIRECTORY_NAMES[role]) for role, path in dirs.items()}
    names = {
        role: sorted(bounded_names(custody.dirs[path][0], len(DIRECTORY_NAMES[role]))) for role, path in dirs.items()
    }
    private = {}
    total = 0
    need(len(PRIVATE_CAPS) == 37 and sum(PRIVATE_CAPS.values()) == 188097088)
    for name, cap in PRIVATE_CAPS.items():
        entry = custody.file(work / name, cap, custody.owner, (0o600,), collect=True)
        total += len(entry["raw"])
        need(total <= 192 * MIB)
        private[name] = entry
    tools = {}
    for path, want in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN)):
        entry = custody.file(path, want[0], (0, 0), (0o755,), collect=False)
        need(entry["pin"] == list(want) and (entry["mark"], tuple(entry["pin"])) == stock[str(path)])
        tools[str(path)] = entry
    event_entry = custody.file(event, 2 * MIB, custody.owner, (0o600, 0o644), collect=True)
    config_entry = custody.file(gitdir / "config", 16384, custody.owner, (0o600, 0o644), collect=True)
    return {
        "private": private,
        "source": source,
        "event": event_entry,
        "config": config_entry,
        "tools": tools,
        "directories": dir_marks,
        "directoryNames": names,
    }


def repeat_private(custody, work, gitdir, snapshot):
    for role, path in (("receipt", work), ("home", work / "home"), ("tmp", work / "tmp")):
        need(custody.private_dir(path, DIRECTORY_NAMES[role]) == snapshot["directories"][role])
    absence_receipt(custody, gitdir)


def canonical_zip(rows):
    # Independent byte geometry for the exact closed ASCII source-only ZIP.
    local = bytearray()
    central = bytearray()
    need(len(rows) == 6)
    for name, body in rows:
        key = name.encode("ascii")
        need(1 <= len(key) <= 64 and 1 <= len(body) <= SOURCE_CAP)
        crc = binascii.crc32(body)
        offset = len(local)
        local += struct.pack("<4s5H3I2H", b"PK\x03\x04", 20, 0, 0, 0, 33, crc, len(body), len(body), len(key), 0)
        local += key + body
        central += struct.pack(
            "<4s6H3I5H2I",
            b"PK\x01\x02",
            0x0314,
            20,
            0,
            0,
            0,
            33,
            crc,
            len(body),
            len(body),
            len(key),
            0,
            0,
            0,
            0,
            0o100400 << 16,
            offset,
        )
        central += key
    ending = struct.pack("<4s4H2IH", b"PK\x05\x06", 0, 0, len(rows), len(rows), len(central), len(local), 0)
    return bytes(local + central + ending)


def stock_zip(rows):
    need(len(rows) == 6)
    bio = io.BytesIO()
    with zipfile.ZipFile(bio, "w", compression=zipfile.ZIP_STORED, allowZip64=False) as archive:
        for name, body in rows:
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.create_version = 20
            info.extract_version = 20
            info.compress_type = zipfile.ZIP_STORED
            info.flag_bits = 0
            info.external_attr = 0o100400 << 16
            info.internal_attr = 0
            info.comment = b""
            info.extra = b""
            archive.writestr(info, body)
    return bio.getvalue()


def validate_zip(raw, rows):
    need(type(raw) is bytes and 0 < len(raw) <= ARCHIVE_CAP)
    need(raw == canonical_zip(rows))
    with zipfile.ZipFile(io.BytesIO(raw), "r") as archive:
        need(archive.comment == b"" and archive.namelist() == [name for name, body in rows])
        for info, (name, body) in zip(archive.infolist(), rows, strict=True):
            need(
                info.filename == name
                and not info.is_dir()
                and info.compress_type == zipfile.ZIP_STORED
                and info.flag_bits == 0
                and not info.extra
                and not info.comment
                and info.file_size == len(body)
                and info.compress_size == len(body)
                and binascii.crc32(body) == info.CRC
                and archive.read(info) == body
            )
    return hashlib.sha256(raw).hexdigest()


def identity_roster():
    expected = (machinery.BuiltinImporter, machinery.FrozenImporter, machinery.PathFinder)
    need(len(sys.meta_path) == 3 and all(a is b for a, b in zip(sys.meta_path, expected, strict=True)))
    need(len(sys.path_hooks) == 2 and sys.path_hooks[0] is zipimport.zipimporter)
    hook = sys.path_hooks[1]
    need(
        type(hook) is types.FunctionType
        and hook.__module__ == "_frozen_importlib_external"
        and hook.__qualname__ == "FileFinder.path_hook.<locals>.path_hook_for_FileFinder"
        and hook.__code__.co_filename == "<frozen importlib._bootstrap_external>"
        and hook.__code__.co_freevars == ("cls", "loader_details")
        and hook.__closure__ is not None
        and len(hook.__closure__) == 2
    )
    cls, details = (cell.cell_contents for cell in hook.__closure__)
    need(cls is machinery.FileFinder and type(details) is tuple and len(details) == 3)
    loader_roles = (
        (machinery.ExtensionFileLoader, machinery.EXTENSION_SUFFIXES),
        (machinery.SourceFileLoader, machinery.SOURCE_SUFFIXES),
        (machinery.SourcelessFileLoader, machinery.BYTECODE_SUFFIXES),
    )
    for (loader, suffixes), (want, want_suffixes) in zip(details, loader_roles, strict=True):
        need(loader is want and suffixes == want_suffixes)
    suffixes = machinery.EXTENSION_SUFFIXES
    need(
        type(suffixes) is list
        and suffixes == _imp.extension_suffixes()
        and 3 <= len(suffixes) <= 4
        and len(set(suffixes)) == len(suffixes)
        and suffixes[0] == ".cpython-312-x86_64-linux-gnu.so"
        and suffixes[-1] == ".so"
        and set(suffixes[1:-1]) <= {".abi3.so", ".abi3-x86_64-linux-gnu.so"}
        and ".abi3.so" in suffixes
        and machinery.SOURCE_SUFFIXES == [".py"]
        and machinery.BYTECODE_SUFFIXES == [".pyc"]
    )
    need(zipimport.__spec__.origin == "frozen")
    need(sys.path == STOCK_PATH)
    return tuple(sys.meta_path), tuple(sys.path_hooks)


def stock_cache():
    cache = dict(sys.path_importer_cache)
    for path, loader in cache.items():
        need(
            type(path) is str
            and (path == STOCK_PATH[0] or path == STOCK_PATH[1] or path.startswith(STOCK_PATH[1] + "/"))
            and (loader is None or (type(loader) is machinery.FileFinder and loader.path == path))
        )
    need(type(zipimport._zip_directory_cache) is dict and not zipimport._zip_directory_cache)
    return cache


def cache_matches(before):
    return set(sys.path_importer_cache) == set(before) and all(
        sys.path_importer_cache[k] is v for k, v in before.items()
    )


def source_entry(spec, name, importer, path):
    return (
        spec is not None
        and spec.name == name
        and spec.loader is importer
        and spec.has_location
        and spec.origin == path + "/" + name + ".py"
        and spec.submodule_search_locations is None
    )


def no_collisions(names, path, modules, importers, zipdirs):
    return not any(name in modules for name in names) and path not in importers and path not in zipdirs


def read_exact(fd, length):
    need(0 < length <= ARCHIVE_CAP)
    out = bytearray()
    while len(out) < length:
        data = os.pread(fd, length - len(out), len(out))
        need(data)
        out.extend(data)
    need(os.pread(fd, 1, length) == b"")
    return bytes(out)


def write_exact(fd, raw):
    at = 0
    while at < len(raw):
        count = os.write(fd, raw[at:])
        need(0 < count <= len(raw) - at)
        at += count


def verify_sealed(fd, raw, expected_mark, path, owned):
    row = os.fstat(fd)
    need(
        stat.S_ISREG(row.st_mode)
        and not row.st_mode & 0o111
        and row.st_nlink == 0
        and row.st_uid == os.getuid()
        and row.st_gid == os.getgid()
        and mark(row) == expected_mark
        and row.st_size == len(raw)
    )
    need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS)
    need(
        read_exact(fd, len(raw)) == raw
        and os.readlink(path) == "/memfd:" + ANON_NAME + " (deleted)"
        and mark(os.stat(path)) == expected_mark
    )
    duplicate = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NONBLOCK)
    try:
        fd_roster(owned | {duplicate})
        need(
            duplicate not in owned
            and mark(os.fstat(duplicate)) == expected_mark
            and fcntl.fcntl(duplicate, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
            and fcntl.fcntl(duplicate, fcntl.F_GET_SEALS) == SEALS
            and read_exact(duplicate, len(raw)) == raw
        )
    finally:
        os.close(duplicate)
    need(
        mark(os.fstat(fd)) == expected_mark
        and mark(os.stat(path)) == expected_mark
        and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS
    )
    fd_roster(owned)


def sealed_archive(custody, raw):
    need(
        fcntl.F_SEAL_SEAL == 1
        and fcntl.F_SEAL_SHRINK == 2
        and fcntl.F_SEAL_GROW == 4
        and fcntl.F_SEAL_WRITE == 8
        and os.MFD_CLOEXEC == 1
        and os.MFD_ALLOW_SEALING == 2
        and len(custody.owned) < 120
    )
    fd = custody.remember(os.memfd_create(ANON_NAME, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | MFD_NOEXEC_SEAL))
    initial = os.fstat(fd)
    need(
        stat.S_ISREG(initial.st_mode)
        and not initial.st_mode & 0o111
        and initial.st_nlink == 0
        and (initial.st_uid, initial.st_gid) == custody.owner
        and initial.st_size == 0
        and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
        and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == F_SEAL_EXEC
    )
    custody.identity(mark(initial))
    fd_roster(custody.owned)
    write_exact(fd, raw)
    need(read_exact(fd, len(raw)) == raw)
    need(fcntl.fcntl(fd, fcntl.F_ADD_SEALS, 0x0F) == 0 and fcntl.fcntl(fd, fcntl.F_GET_SEALS) == SEALS)
    archive_mark = mark(os.fstat(fd))
    archive_path = "/proc/self/fd/" + str(fd)
    verify_sealed(fd, raw, archive_mark, archive_path, custody.owned)
    return fd, archive_mark, archive_path


def stock_modules_match(before):
    return set(sys.modules) >= set(before) and all(sys.modules[k] is v for k, v in before.items())


def selected_imports(path, cached, modules_before, hooks):
    need(
        no_collisions(MODULES, path, sys.modules, sys.path_importer_cache, zipimport._zip_directory_cache)
        and stock_modules_match(modules_before)
    )
    importer = zipimport.zipimporter(path)
    need(type(importer) is zipimport.zipimporter and importer.archive == path and importer.prefix == "")
    need(set(zipimport._zip_directory_cache) == {path})
    sys.path_importer_cache[path] = importer
    for role in MODULE_NAMES:
        need(machinery.BuiltinImporter.find_spec(role) is None and machinery.FrozenImporter.find_spec(role) is None)
        need(source_entry(importer.find_spec(role), role, importer, path))
        need(source_entry(machinery.PathFinder.find_spec(role, [path]), role, importer, path))
    need(
        importer.find_spec("flitz_current_held_missing") is None
        and machinery.PathFinder.find_spec("flitz_current_held_missing", [path]) is None
        and identity_roster() == hooks
        and set(sys.modules) == set(modules_before)
        and stock_modules_match(modules_before)
        and set(sys.path_importer_cache) == set(cached) | {path}
        and all(sys.path_importer_cache[k] is v for k, v in cached.items())
        and not STICKY
    )
    sys.path[:] = [path]
    try:
        # Ordinary static imports only; the fixed immutable archive is the
        # sole import path and every role's exact stock spec was preflighted.
        import flitz_native_coverage_hosted as producer
        import flitz_security_coverage as coverage
        import flitz_security_current_held as held
        import flitz_security_current_receipt as current
        import flitz_security_event_route as event
        import flitz_security_route as route

        resolved = (coverage, producer, route, event, current, held)
        for role, module in zip(MODULE_NAMES, resolved, strict=True):
            need(
                sys.modules[role] is module
                and module.__file__ == path + "/" + role + ".py"
                and module.__package__ == ""
                and source_entry(module.__spec__, role, importer, path)
            )
        need(
            event.coverage is coverage
            and event.route is route
            and current.host is producer
            and current.coverage is coverage
            and current.event_route is event
            and current.route is route
            and held.current is current
            and held.route is route
            and set(sys.modules) == set(modules_before) | MODULES
            and stock_modules_match(modules_before)
            and sys.path == [path]
            and not STICKY
        )
    finally:
        sys.path[:] = STOCK_PATH
    need(identity_roster() == hooks and sys.path_importer_cache[path] is importer)
    return resolved, importer


def import_repeat(resolved, importer, path, cached, modules_before, hooks):
    need(
        identity_roster() == hooks
        and set(sys.modules) == set(modules_before) | MODULES
        and stock_modules_match(modules_before)
        and not STICKY
        and set(sys.path_importer_cache) == set(cached) | {path}
        and all(sys.path_importer_cache[k] is v for k, v in cached.items())
        and sys.path_importer_cache[path] is importer
        and set(zipimport._zip_directory_cache) == {path}
    )
    for role, module in zip(MODULE_NAMES, resolved, strict=True):
        need(
            sys.modules[role] is module
            and module.__file__ == path + "/" + role + ".py"
            and module.__package__ == ""
            and source_entry(module.__spec__, role, importer, path)
        )
    coverage, producer, route, event, current, held = resolved
    need(
        event.coverage is coverage
        and event.route is route
        and current.host is producer
        and current.coverage is coverage
        and current.event_route is event
        and current.route is route
        and held.current is current
        and held.route is route
    )


def closed_result(result):
    expected = {
        "schema",
        "state",
        "repository",
        "objectFormat",
        "head",
        "tree",
        "run",
        "attempt",
        "receiptSHA256",
        "censusSHA256",
        "privateLeaves",
        "privateBytes",
        "sourceLeaves",
        "sourceBytes",
        "declaredDistinctObjects",
        "physicalAuthority",
        "sourceAuthority",
        "actualCoverage",
        "scannerExecution",
        "invocationAuthorized",
        "uploadAuthorized",
        "newSkipAuthorized",
    }
    need(type(result) is dict and set(result) == expected)
    need(
        result["schema"] == "flitz-native-current-held-snapshot/1"
        and result["state"] == "HELD_SNAPSHOT_RELATION"
        and type(result["attempt"]) is int
        and result["attempt"] == 1
        and all(type(result[k]) is int for k in ("privateLeaves", "sourceLeaves", "declaredDistinctObjects"))
        and result["privateLeaves"] == 37
        and result["sourceLeaves"] == 10
        and result["declaredDistinctObjects"] == 54
        and type(result["privateBytes"]) is int
        and 0 <= result["privateBytes"] <= 192 * MIB
        and type(result["sourceBytes"]) is int
        and 0 < result["sourceBytes"] <= 8 * MIB
        and strong(result["receiptSHA256"])
        and strong(result["censusSHA256"])
        and result["physicalAuthority"] == result["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and result["actualCoverage"] == "UNASSESSED"
        and all(
            result[k] is False
            for k in ("scannerExecution", "invocationAuthorized", "uploadAuthorized", "newSkipAuthorized")
        )
    )
    return result


def perform(mode, custody):
    global PHASE
    PHASE = "stock-before"
    deadline = custody.deadline
    boundary(mode)
    # Fixed date operation warms the stock-only lazy date parser before the
    # closed archive path is selected. Nothing is imported from a checkout.
    need(datetime.datetime.strptime("20261129", "%Y%m%d").strftime("%Y%m%d") == "20261129")
    hooks = identity_roster()
    cached = stock_cache()
    modules_before = dict(sys.modules)
    need(not MODULES & set(modules_before))
    stock = stock_snapshot(mode, deadline)
    fd_roster(custody.owned)
    source = None
    if mode == "current-only":
        PHASE = "source-admission"
        workspace, temporary, event, work, env, expected = current_paths()
        need(custody.directory(temporary) >= 3)
        source = held_sources(custody, workspace, expected)
        rows = tuple((name + ".py", source["tools/ci/" + name + ".py"]["raw"]) for name in MODULE_NAMES)
        archive_pin = ACTUAL_ARCHIVE_PIN
    else:
        rows = SYNTHETIC_ROWS
        archive_pin = SYNTHETIC_ARCHIVE_PIN
    PHASE = "archive"
    need(tuple(name for name, body in rows) == tuple(name + ".py" for name in MODULE_NAMES))
    need(all(type(body) is bytes and 0 < len(body) <= SOURCE_CAP for name, body in rows))
    raw = stock_zip(rows)
    archive_sha = validate_zip(raw, rows)
    need(
        len(raw) == sum(76 + 2 * len(name) + len(body) for name, body in rows) + 22
        and (len(raw), archive_sha) == archive_pin
    )
    custody.repeat()
    PHASE = "sealed-source"
    fd, archive_mark, archive_path = sealed_archive(custody, raw)
    # The only writes were to the newly allocated private memfd before the
    # immutable seal. There is no named-file write or executable mmap.
    resource.setrlimit(resource.RLIMIT_FSIZE, (0, 0))
    PHASE = "audit-registration"
    sys.addaudithook(audit)
    sys.audit("flitz.current_held.audit_probe", "fixed-current-held-registration", 1)
    need(AUDIT_PROBE_COUNT == 1 and not STICKY)
    PHASE = "import-preflight"
    resolved, importer = selected_imports(archive_path, cached, modules_before, hooks)
    import_repeat(resolved, importer, archive_path, cached, modules_before, hooks)
    coverage, producer, route, event_module, current, held = resolved
    if mode == "stock-only":
        PHASE = "synthetic"
        need(tuple(module.VALUE for module in resolved) == (7, 18, 13, 20, 58, 71))
        need(producer.coverage is coverage and held.current is current)
        result = {
            "schema": "flitz-native-current-held-stock/1",
            "state": "STOCK_SEALED_STATIC_PURE",
            "source": "NO_CHECKOUT_BODY",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
    else:
        PHASE = "current-held"
        need(
            source is not None
            and producer.FIELD_NAMES == FIELD_NAMES
            and producer.IMAGE == IMAGE
            and producer.WORKFLOW == WORKFLOW
            and current.LABELS == LABELS
            and current.CAPS == STDOUT_CAPS
            and held.SOURCE_ROLES == SOURCE_ROLES
            and held.PRIVATE_CAPS == PRIVATE_CAPS
            and held.DIRECTORY_NAMES == DIRECTORY_NAMES
            and event_module.EVENT == "flitz-native-route-event/1"
            and {name: profile[0] for name, profile in route.PROFILES.items()} == coverage.FORMATS
        )
        snapshot = held_snapshot(custody, workspace, event, work, source, stock)
        PHASE = "current-relation"
        result = closed_result(
            held.validate_held(
                snapshot, {key: list(v) for key, v in expected.items()}, env, str(workspace), custody.owner
            )
        )
        PHASE = "held-repeat"
        repeat_private(custody, work, workspace / ".git", snapshot)
        result = result | {
            "state": "CURRENT_HELD_OBSERVATION",
            "physicalAuthority": "OBSERVED_SAME_JOB_HELD_BYTES",
            "sourceAuthority": "OBSERVED_CURRENT_NATIVE_SOURCE_RELATION",
        }
    PHASE = "repeat"
    import_repeat(resolved, importer, archive_path, cached, modules_before, hooks)
    verify_sealed(fd, raw, archive_mark, archive_path, custody.owned)
    custody.repeat()
    if mode == "current-only":
        repeat_private(custody, work, workspace / ".git", snapshot)
    need(stock_snapshot(mode, deadline) == stock)
    import_repeat(resolved, importer, archive_path, cached, modules_before, hooks)
    verify_sealed(fd, raw, archive_mark, archive_path, custody.owned)
    # No later archive import. Remove only the exact known cache entries,
    # and keep the held archive descriptor until final reverse retirement.
    need(sys.path_importer_cache.pop(archive_path) is importer)
    need(type(zipimport._zip_directory_cache.pop(archive_path)) is dict)
    need(cache_matches(cached) and not zipimport._zip_directory_cache and not STICKY)
    need(AUDIT_PROBE_COUNT == 1 and stock_modules_match(modules_before) and time.monotonic() <= deadline)
    stock_bytes = sum(item[0][6] for item in stock.values())
    stock_sha = hashlib.sha256(
        json.dumps(stock, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    ).hexdigest()
    return result | {
        "protectedStockFiles": len(stock),
        "protectedStockBytes": stock_bytes,
        "protectedStockSHA256": stock_sha,
        "archiveBytes": len(raw),
        "archiveSHA256": archive_sha,
        "seals": SEALS,
        "staticImports": len(MODULE_NAMES),
        "auditRegistration": AUDIT_PROBE_COUNT,
        "stockRepeat": True,
        "successor": "NO",
    }


def main():
    global PHASE
    result = None
    custody = None
    PHASE = "startup"
    try:
        need(len(sys.argv) == 2)
        mode = sys.argv[1]
        boundary(mode)
        fd_roster({0, 1, 2})
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        resource.setrlimit(resource.RLIMIT_AS, (512 * MIB, 512 * MIB))
        resource.setrlimit(resource.RLIMIT_CPU, (120, 120))
        custody = Custody((os.getuid(), os.getgid()), time.monotonic() + 120)
        result = perform(mode, custody)
    except Exception:
        result = None
    finally:
        if custody is not None:
            try:
                closed = custody.close()
            except Exception:
                closed = False
            if not closed:
                PHASE = "close"
                result = None
    if result is None or STICKY:
        print("FLITZ_COMMON_CURRENT_HELD_R2C HOLD phase=" + PHASE + " scanner=NO upload=NO successor=NO", flush=True)
        return 78
    result = result | {"knownClose": True}
    payload = json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
    if len(payload) > 4096 or not payload.isascii():
        print("FLITZ_COMMON_CURRENT_HELD_R2C HOLD phase=report scanner=NO upload=NO successor=NO", flush=True)
        return 78
    print("FLITZ_COMMON_CURRENT_HELD_R2C " + payload, flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
