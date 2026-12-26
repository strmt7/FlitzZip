"""Original protected common Store preflight host route, source-only candidate.

The existing qualified native Git stock observer is used for read-only native
metadata, never a scanner or a product/package/installation operation.
Only a separate owner-reviewed exact workflow may invoke this actor.
"""

from __future__ import annotations

import _imp
import _strptime
import binascii
import calendar
import collections
import contextlib
import copy
import dataclasses
import datetime
import difflib
import encodings.cp437
import enum
import errno
import fcntl
import hashlib
import importlib
import importlib.machinery
import io
import json
import linecache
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
import tokenize
import traceback
import types
import typing
import unittest
import zipfile
import zipimport
import zlib

WORKFLOW = ".github/workflows/flitz-store-preflight.yml"
ACTOR = "tools/ci/flitz_store_preflight_hosted.py"
HOST_TEST = "tools/ci/test_flitz_store_preflight_hosted.py"
IMAGE = "20261129.29.1"
GIT_VERSION = "2.56.1"
SCHEDULE = "17 2 * * *"
MIB = 1024**2
REPOS = {"strmt7/FlitzZip": ("sha1", 40), "strmt7/FlitzFS": ("sha1", 40), "strmt7/FlitzRAM": ("sha256", 64)}
FIELDS = (
    "GITHUB_REPOSITORY",
    "GITHUB_REPOSITORY_OWNER",
    "GITHUB_REF",
    "GITHUB_REF_TYPE",
    "GITHUB_SERVER_URL",
    "GITHUB_SHA",
    "GITHUB_WORKFLOW_SHA",
    "GITHUB_WORKFLOW_REF",
    "GITHUB_RUN_ID",
    "GITHUB_RUN_ATTEMPT",
    "RUNNER_ENVIRONMENT",
    "RUNNER_OS",
    "RUNNER_ARCH",
    "ImageVersion",
    "GITHUB_EVENT_NAME",
    "FLITZ_EXPECTED_HEAD",
)
SHARED = tuple(
    sorted(
        (
            "flitz_private_store_evidence.py",
            "test_flitz_private_store_evidence.py",
            "flitz_store_audit_matrix.json",
            "flitz_store_audit_contract.py",
            "flitz_store_audit_policy.py",
            "flitz_store_audit_security.py",
            "test_flitz_store_audit_policy.py",
            "test_flitz_store_audit_security.py",
            "flitz_store_ui_selector.py",
            "test_flitz_store_ui_selector.py",
            "flitz_configured_route_adapter.py",
            "test_flitz_configured_route_adapter.py",
            "flitz_security_route.py",
            "test_flitz_security_route.py",
            "flitz_security_event_route.py",
            "test_flitz_security_event_route.py",
            "flitz_security_current_receipt.py",
            "test_flitz_security_current_receipt.py",
        )
    )
)
SUPPORT = (
    "flitz_security_coverage.py",
    "flitz_native_coverage_hosted.py",
    "flitz_store_preflight_native_route.py",
    "test_flitz_store_preflight_native_route.py",
    "flitz_store_preflight.py",
    "test_flitz_store_preflight.py",
)
ROLES = tuple(sorted({*("tools/ci/" + n for n in SHARED + SUPPORT), ACTOR, HOST_TEST}))
MODULE_ORDER = (
    "flitz_security_coverage",
    "flitz_native_coverage_hosted",
    "flitz_security_route",
    "flitz_security_event_route",
    "flitz_security_current_receipt",
    "flitz_configured_route_adapter",
    "flitz_private_store_evidence",
    "flitz_store_audit_contract",
    "flitz_store_audit_security",
    "flitz_store_audit_policy",
    "flitz_store_ui_selector",
    "flitz_store_preflight_native_route",
    "flitz_store_preflight",
    "test_flitz_private_store_evidence",
    "test_flitz_store_audit_security",
    "test_flitz_store_audit_policy",
    "test_flitz_store_ui_selector",
    "test_flitz_configured_route_adapter",
    "test_flitz_store_preflight_native_route",
    "test_flitz_store_preflight",
    "test_flitz_store_preflight_hosted",
)
TEST_COUNTS = {
    "test_flitz_private_store_evidence": 11,
    "test_flitz_store_audit_security": 17,
    "test_flitz_store_audit_policy": 13,
    "test_flitz_store_ui_selector": 14,
    "test_flitz_configured_route_adapter": 16,
    "test_flitz_store_preflight_native_route": 12,
    "test_flitz_store_preflight": 12,
    "test_flitz_store_preflight_hosted": 10,
}
PYTHON = pathlib.Path("/usr/bin/python3.12")
GIT = pathlib.Path("/usr/bin/git")
PYTHON_PIN = (8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f")
GIT_PIN = (4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801")
POLICY = "d0c5c203358a78bf5bfe4c8d2cf560c51752991c76e11ca68c907785f66c2098"
STOCK_PATH = ["/usr/lib/python312.zip", "/usr/lib/python3.12", "/usr/lib/python3.12/lib-dynload"]
ARCHIVE_NAME = "flitz-store-preflight-source-r2"
SEALS = 0x2F
PHASE = "runtime"


class Hold(ValueError):
    """Fixed refusal label, never supplied data."""


def need(ok, reason="HOSTED_PREFLIGHT"):
    if not ok:
        raise Hold(reason)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def native_blob(fmt, raw):
    return hashlib.new(fmt, b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw, usedforsecurity=False).hexdigest()


def strong(value):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def oid(value, width, zero=False):
    return (
        type(value) is str
        and re.fullmatch("[a-f0-9]{" + str(width) + "}", value) is not None
        and (zero or value != "0" * width)
    )


def normalize(env, obj):
    need(
        type(env) is dict and set(env) == set(FIELDS) and all(type(v) is str and len(v) <= 4096 for v in env.values()),
        "ENV_SHAPE",
    )
    repo = env["GITHUB_REPOSITORY"]
    need(repo in REPOS and env["GITHUB_REPOSITORY_OWNER"] == "strmt7", "REPOSITORY")
    fmt, width = REPOS[repo]
    head = env["GITHUB_SHA"]
    need(
        env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env["ImageVersion"] == IMAGE
        and oid(head, width)
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None,
        "PROVIDER_METADATA",
    )
    need(type(obj) is dict and type(obj.get("repository")) is dict, "EVENT_SHAPE")
    r = obj["repository"]
    need(
        r.get("full_name") == repo
        and r.get("private") is False
        and r.get("fork") is False
        and r.get("default_branch") == "main",
        "EVENT_REPOSITORY",
    )
    name = env["GITHUB_EVENT_NAME"]
    before = after = created = expected = None
    if name == "push":
        before, after, created = obj.get("before"), obj.get("after"), obj.get("created")
        need(
            obj.get("ref") == "refs/heads/main"
            and after == head
            and oid(before, width, zero=True)
            and before != after
            and type(created) is bool
            and created == (before == "0" * width)
            and obj.get("forced") is False
            and obj.get("deleted") is False
            and env["FLITZ_EXPECTED_HEAD"] == "",
            "EVENT_PUSH",
        )
    elif name == "schedule":
        need(obj.get("schedule") == SCHEDULE and env["FLITZ_EXPECTED_HEAD"] == "", "EVENT_SCHEDULE")
    elif name == "workflow_dispatch":
        need(
            obj.get("ref") in ("main", "refs/heads/main")
            and type(obj.get("inputs")) is dict
            and set(obj["inputs"]) == {"expected_head"}
            and obj["inputs"]["expected_head"] == env["FLITZ_EXPECTED_HEAD"] == head,
            "EVENT_MANUAL",
        )
        expected = head
    else:
        raise Hold("EVENT_UNTRUSTED")
    return {
        "schema": "flitz-native-route-event/1",
        "repository": repo,
        "format": fmt,
        "head": head,
        "workflowSHA": head,
        "ref": "refs/heads/main",
        "event": name,
        "run": env["GITHUB_RUN_ID"],
        "attempt": 1,
        "public": True,
        "forced": False,
        "deleted": False,
        "created": created,
        "before": before,
        "after": after,
        "expectedHead": expected,
    }


def check_expected(expected):
    need(type(expected) is dict and set(expected) == set(ROLES), "SOURCE_PIN_ROSTER")
    for _p, q in expected.items():
        need(
            type(q) is list
            and len(q) == 4
            and type(q[0]) is int
            and 0 < q[0] <= 2 * MIB
            and strong(q[1])
            and oid(q[2], 40)
            and oid(q[3], 64),
            "SOURCE_PIN_SHAPE",
        )


def stamp(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def canonical_path(p):
    need(p.is_absolute() and p.resolve(strict=True) == p and not p.is_symlink(), "PATH_IDENTITY")


def held(p, cap, expected=None, source=False):
    canonical_path(p)
    fd = os.open(p, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        need(stat.S_ISREG(a.st_mode) and a.st_nlink == 1 and 0 < a.st_size <= cap, "HELD_REGULAR")
        if source:
            need(a.st_uid == os.geteuid() and not a.st_mode & 0o022, "HELD_SOURCE_OWNER")
        raw = f.read(a.st_size + 1)
        z = os.fstat(f.fileno())
    need(stamp(a) == stamp(z) == stamp(p.lstat()) and len(raw) == a.st_size, "HELD_REPEAT")
    actual = [len(raw), digest(raw), native_blob("sha1", raw), native_blob("sha256", raw)]
    need(expected is None or actual == expected, "HELD_PIN")
    return raw, stamp(a), actual


def protected_parent(path):
    need(path.is_absolute() and path.resolve(strict=True) == path, "STOCK_PARENT")
    for parent in (path, *path.parents):
        row = parent.lstat()
        need(
            stat.S_ISDIR(row.st_mode)
            and row.st_uid == row.st_gid == 0
            and not row.st_mode & 0o7022
            and not os.access(parent, os.W_OK),
            "STOCK_PARENT",
        )


def protected_file(path):
    need(path.is_relative_to(pathlib.Path("/usr")) and path.resolve(strict=True) == path, "STOCK_PATH")
    protected_parent(path.parent)
    a = path.lstat()
    empty = pathlib.Path("/usr/lib/python3.12/urllib/__init__.py")
    need(
        stat.S_ISREG(a.st_mode)
        and a.st_uid == a.st_gid == 0
        and a.st_nlink == 1
        and not a.st_mode & 0o7022
        and not os.access(path, os.W_OK)
        and ((path == empty and a.st_size == 0) or (path != empty and 0 < a.st_size <= 64 * MIB)),
        "STOCK_FILE",
    )
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    with os.fdopen(fd, "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(a), "STOCK_OPEN")
        total = 0
        h = hashlib.sha256()
        while total < a.st_size:
            b = stream.read(min(MIB, a.st_size - total))
            need(0 < len(b) <= a.st_size - total, "STOCK_READ")
            h.update(b)
            total += len(b)
        need(stream.read(1) == b"" and stamp(os.fstat(stream.fileno())) == stamp(a), "STOCK_REPEAT")
    need(stamp(path.lstat()) == stamp(a), "STOCK_REPEAT")
    result = (total, h.hexdigest())
    need(
        path != empty or result == (0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        "STOCK_EMPTY",
    )
    return stamp(a), result


def protected_runtime():
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and sys.flags.optimize == 0
        and sys.version_info[:3] == (3, 12, 3)
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and pathlib.Path("/proc/self/exe").resolve(strict=True) == PYTHON
        and pathlib.Path(sys.executable) == PYTHON
        and os.geteuid() == os.getuid() > 0
        and os.getegid() == os.getgid() > 0
        and sys.path == STOCK_PATH,
        "RUNTIME",
    )
    paths = {PYTHON, GIT}
    for path in map(pathlib.Path, STOCK_PATH):
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for name, module in tuple(sys.modules.items()):
        if name == "flitz_store_preflight_hosted" or name in MODULE_ORDER:
            continue
        spec = getattr(module, "__spec__", None)
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            path = pathlib.Path(origin)
            need(path.is_absolute(), "STOCK_ORIGIN")
            paths.add(path.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16, "STOCK_LOCATIONS")
            for location in locations:
                protected_parent(pathlib.Path(location).resolve(strict=True))
    with pathlib.Path("/proc/self/maps").open("rb") as stream:
        raw = stream.read(MIB + 1)
    need(len(raw) <= MIB, "STOCK_MAP_CAP")
    for line in raw.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = pathlib.Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"), "STOCK_MAP_PATH")
            paths.add(path.resolve(strict=True))
    need(1 <= len(paths) <= 256, "STOCK_ROLE_CAP")
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected_file(path)
        total += row[0][6]
        need(total <= 160 * MIB, "STOCK_BYTE_CAP")
        result[str(path)] = row
    need(result[str(PYTHON)][1] == PYTHON_PIN and result[str(GIT)][1] == GIT_PIN, "STOCK_TOOL")
    return result


def copy_fixtures(work, source):
    directory = work / "fixtures"
    directory.mkdir(mode=0o700)
    marked = {}
    for name in SHARED:
        path = "tools/ci/" + name
        raw, _stamp, actual = source[path]
        p = directory / name
        with p.open("xb") as f:
            os.fchmod(f.fileno(), 0o400)
            need(f.write(raw) == len(raw), "PRIVATE_FIXTURE_WRITE")
            f.flush()
            os.fsync(f.fileno())
        mark = held(p, len(raw), actual)
        need(mark[0] == raw and stat.S_IMODE(mark[1][2]) == 0o400, "PRIVATE_FIXTURE_REPEAT")
        marked[p] = mark
    return directory, marked


class Guard:
    """Process-local sticky audit boundary for already pinned original source.

    This does not claim a kernel sandbox. Native operations are limited to
    the current exact stock observer's finite command/output roles; imports
    and pure tests cannot create processes or write named files.
    """

    DENY = {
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

    def __init__(self, work):
        self.work = work
        self.phase = "import"
        self.sticky = False
        self.probes = 0
        self.argv = None
        self.env = None
        self.write_paths = set()
        self.pending = False
        self.launches = 0
        self.directs = 0
        sys.addaudithook(self.audit)
        sys.audit("flitz.preflight.guard", "fixed-original-source")
        self.clean()
        need(self.probes == 1, "PURE_AUDIT_ACTIVE")

    def refuse(self):
        self.sticky = True
        raise Hold("SOURCE_AUDIT_REFUSAL")

    def clean(self):
        need(not self.sticky, "SOURCE_AUDIT_STICKY")

    def audit(self, name, args):
        if name == "flitz.preflight.guard":
            if self.probes or args != ("fixed-original-source",):
                self.refuse()
            self.probes = 1
            return
        if name == "subprocess.Popen":
            if (
                self.phase != "native"
                or not self.pending
                or self.launches != 0
                or type(args) is not tuple
                or len(args) != 4
                or args[0] != str(GIT)
                or args[1] != self.argv
                or not isinstance(args[2], (str, pathlib.Path))
                or os.fspath(args[2]) != str(self.work)
                or args[3] != self.env
            ):
                self.refuse()
            self.launches = 1
            self.directs += 1
            return
        if name == "os.killpg":
            # The exact prior stock observer owns its original child/group.
            # Only its bounded timeout/absence probes in this operation apply.
            if (
                self.phase != "native"
                or not self.pending
                or self.launches != 1
                or len(args) != 2
                or type(args[0]) is not int
                or args[0] <= 0
                or args[1] not in (0, signal.SIGKILL)
            ):
                self.refuse()
            return
        if name in self.DENY or name.startswith(("socket.", "ctypes.", "subprocess.")):
            self.refuse()
        if name == "open" and len(args) == 3:
            path, mode, flags = args
            writing = (type(mode) is str and any(ch in mode for ch in "wax+")) or (
                type(flags) is int and flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
            )
            if writing:
                if self.phase != "native" or type(path) is not str or type(flags) is not int:
                    self.refuse()
                exact_create = flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_TRUNC | os.O_APPEND)
                allowed = path in self.write_paths and exact_create == (os.O_WRONLY | os.O_CREAT | os.O_EXCL)
                devnull = self.pending and path == "/dev/null" and exact_create == os.O_RDWR
                if not (allowed or devnull):
                    self.refuse()

    def native(self):
        self.clean()
        need(self.phase == "import", "AUDIT_PHASE")
        self.phase = "native"

    def request(self, path, operation):
        self.clean()
        need(
            self.phase == "native"
            and not self.pending
            and not self.write_paths
            and path.parent == self.work
            and path.name in ("current.stdin", "prior.stdin"),
            "AUDIT_REQUEST",
        )
        self.write_paths = {str(path)}
        try:
            return operation()
        finally:
            self.write_paths.clear()
            self.clean()

    def observe(self, label, argv, env, operation):
        self.clean()
        need(
            self.phase == "native"
            and not self.pending
            and not self.write_paths
            and self.directs < 13
            and re.fullmatch(r"[a-z0-9-]+", label) is not None,
            "AUDIT_NATIVE",
        )
        self.argv, self.env = list(argv), dict(env)
        self.pending = True
        self.launches = 0
        self.write_paths = {
            str(self.work / (label + ".stdout")),
            str(self.work / (label + ".stderr")),
            str(self.work / ("receipt-" + label + ".json")),
            str(self.work / ("hold-" + label + ".json")),
        }
        try:
            result = operation()
            need(self.launches == 1, "AUDIT_NATIVE_COUNT")
            return result
        finally:
            self.pending = False
            self.argv = self.env = None
            self.write_paths.clear()
            self.clean()

    def pure(self, count):
        self.clean()
        need(
            self.phase == "native"
            and self.directs == count
            and count in (10, 13)
            and not self.pending
            and not self.write_paths,
            "AUDIT_PURE_PHASE",
        )
        self.phase = "pure"


def archive_bytes(source):
    names = tuple(name + ".py" for name in MODULE_ORDER)
    need(len(names) == len(set(names)) == 21, "ARCHIVE_ROLES")
    stream = io.BytesIO()
    with zipfile.ZipFile(stream, "w", compression=zipfile.ZIP_STORED, allowZip64=False) as archive:
        for name in names:
            body = source["tools/ci/" + name][0]
            info = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            archive.writestr(info, body)
    raw = stream.getvalue()
    need(0 < len(raw) <= 2 * MIB, "ARCHIVE_CAP")
    with zipfile.ZipFile(io.BytesIO(raw), "r") as archive:
        need(tuple(archive.namelist()) == names and archive.comment == b"", "ARCHIVE_NAMES")
        for info in archive.infolist():
            need(
                info.compress_type == zipfile.ZIP_STORED
                and not info.flag_bits
                and not info.extra
                and not info.comment
                and info.file_size == info.compress_size
                and archive.read(info) == source["tools/ci/" + info.filename][0],
                "ARCHIVE_BODY",
            )
    return raw


def exact_read(fd, extent):
    data = bytearray()
    while len(data) < extent:
        b = os.pread(fd, min(65536, extent - len(data)), len(data))
        need(0 < len(b) <= extent - len(data), "ARCHIVE_READ")
        data.extend(b)
    need(os.pread(fd, 1, extent) == b"", "ARCHIVE_TAIL")
    return bytes(data)


def identity_roster():
    expected = (importlib.machinery.BuiltinImporter, importlib.machinery.FrozenImporter, importlib.machinery.PathFinder)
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
    need(cls is importlib.machinery.FileFinder and type(details) is tuple and len(details) == 3)
    loader_roles = (
        (importlib.machinery.ExtensionFileLoader, importlib.machinery.EXTENSION_SUFFIXES),
        (importlib.machinery.SourceFileLoader, importlib.machinery.SOURCE_SUFFIXES),
        (importlib.machinery.SourcelessFileLoader, importlib.machinery.BYTECODE_SUFFIXES),
    )
    for (loader, suffixes), (want, want_suffixes) in zip(details, loader_roles, strict=True):
        need(loader is want and suffixes == want_suffixes)
    suffixes = importlib.machinery.EXTENSION_SUFFIXES
    need(
        type(suffixes) is list
        and suffixes == _imp.extension_suffixes()
        and 3 <= len(suffixes) <= 4
        and len(set(suffixes)) == len(suffixes)
        and suffixes[0] == ".cpython-312-x86_64-linux-gnu.so"
        and suffixes[-1] == ".so"
        and set(suffixes[1:-1]) <= {".abi3.so", ".abi3-x86_64-linux-gnu.so"}
        and ".abi3.so" in suffixes
        and importlib.machinery.SOURCE_SUFFIXES == [".py"]
        and importlib.machinery.BYTECODE_SUFFIXES == [".pyc"]
    )
    need(zipimport.__spec__.origin == "frozen")
    need(sys.path == STOCK_PATH)
    return tuple(sys.meta_path), tuple(sys.path_hooks)


def archive_spec(spec, name, importer, path):
    return (
        spec is not None
        and spec.name == name
        and spec.loader is importer
        and spec.has_location
        and spec.origin == path + "/" + name + ".py"
        and spec.submodule_search_locations is None
    )


def source_cache():
    outer = sys.modules["flitz_store_preflight_hosted"].__spec__
    importer = outer.loader
    need(
        type(importer) is zipimport.zipimporter
        and importer.prefix == ""
        and archive_spec(outer, "flitz_store_preflight_hosted", importer, importer.archive)
        and outer.origin == importer.archive + "/flitz_store_preflight_hosted.py",
        "OUTER_ARCHIVE",
    )
    cache = dict(sys.path_importer_cache)
    for path, loader in cache.items():
        if path == importer.archive:
            need(loader is importer, "OUTER_CACHE")
        else:
            need(
                type(path) is str
                and (path == STOCK_PATH[0] or path == STOCK_PATH[1] or path.startswith(STOCK_PATH[1] + "/"))
                and (loader is None or (type(loader) is importlib.machinery.FileFinder and loader.path == path)),
                "STOCK_CACHE",
            )
    need(
        type(zipimport._zip_directory_cache) is dict and set(zipimport._zip_directory_cache) == {importer.archive},
        "OUTER_ZIPCACHE",
    )
    return cache, dict(zipimport._zip_directory_cache)


def source_modules_match(before):
    return set(sys.modules) >= set(before) and all(sys.modules[k] is v for k, v in before.items())


class SealedModules:
    """A fixed ordinary zipimport archive from held source, no source exec/eval."""

    def __init__(self, source):
        self.raw = archive_bytes(source)
        self.fd = None
        self.importer = None
        self.path = None
        self.modules = {}
        self.cache_before = None
        self.zipcache_before = None
        self.modules_before = None
        self.hooks = None
        self.fixtures = None
        self.mark = None
        need(
            os.MFD_CLOEXEC == 1
            and os.MFD_ALLOW_SEALING == 2
            and fcntl.F_SEAL_WRITE == 8
            and fcntl.F_SEAL_SEAL == 1
            and fcntl.F_SEAL_SHRINK == 2
            and fcntl.F_SEAL_GROW == 4,
            "ARCHIVE_CONSTANTS",
        )
        self.fd = os.memfd_create(ARCHIVE_NAME, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | 0x8)
        try:
            initial = os.fstat(self.fd)
            need(
                self.fd >= 3
                and stat.S_ISREG(initial.st_mode)
                and not initial.st_mode & 0o111
                and initial.st_nlink == 0
                and initial.st_size == 0
                and (initial.st_uid, initial.st_gid) == (os.getuid(), os.getgid())
                and fcntl.fcntl(self.fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
                and fcntl.fcntl(self.fd, fcntl.F_GET_SEALS) == 0x20,
                "ARCHIVE_BIRTH",
            )
            offset = 0
            while offset < len(self.raw):
                n = os.write(self.fd, self.raw[offset:])
                need(type(n) is int and 0 < n <= len(self.raw) - offset, "ARCHIVE_WRITE")
                offset += n
            need(
                exact_read(self.fd, len(self.raw)) == self.raw and fcntl.fcntl(self.fd, fcntl.F_ADD_SEALS, 0x0F) == 0,
                "ARCHIVE_SEAL",
            )
            self.mark = stamp(os.fstat(self.fd))
            self.path = "/proc/self/fd/" + str(self.fd)
            self.repeat()
        except BaseException:
            self.close()
            raise

    def repeat(self):
        need(self.fd is not None and self.mark is not None and self.path is not None, "ARCHIVE_HELD")
        need(
            stamp(os.fstat(self.fd)) == self.mark == stamp(os.stat(self.path))
            and fcntl.fcntl(self.fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
            and fcntl.fcntl(self.fd, fcntl.F_GET_SEALS) == SEALS
            and os.readlink(self.path) == "/memfd:" + ARCHIVE_NAME + " (deleted)"
            and exact_read(self.fd, len(self.raw)) == self.raw,
            "ARCHIVE_REPEAT",
        )
        if self.importer is not None:
            need(
                sys.path == STOCK_PATH
                and identity_roster() == self.hooks
                and set(sys.path_importer_cache) == set(self.cache_before) | {self.path}
                and all(sys.path_importer_cache[k] is v for k, v in self.cache_before.items())
                and sys.path_importer_cache.get(self.path) is self.importer
                and set(zipimport._zip_directory_cache) == set(self.zipcache_before) | {self.path}
                and all(zipimport._zip_directory_cache[k] is v for k, v in self.zipcache_before.items())
                and type(zipimport._zip_directory_cache.get(self.path)) is dict
                and set(sys.modules) == set(self.modules_before) | set(MODULE_ORDER)
                and source_modules_match(self.modules_before)
                and all(
                    sys.modules.get(name) is module
                    and archive_spec(module.__spec__, name, self.importer, self.path)
                    and module.__package__ == ""
                    and module.__file__
                    == (
                        str(self.fixtures / (name + ".py"))
                        if name in ("test_flitz_store_audit_policy", "test_flitz_store_preflight")
                        else self.path + "/" + name + ".py"
                    )
                    for name, module in self.modules.items()
                ),
                "ARCHIVE_IMPORT_REPEAT",
            )

    def load(self, work, fixtures):
        need(
            sys.path == STOCK_PATH
            and self.path not in sys.path_importer_cache
            and self.path not in zipimport._zip_directory_cache
            and not set(MODULE_ORDER) & set(sys.modules)
            and sys.modules.get("flitz_store_preflight_hosted") is sys.modules[__name__]
            and sys.meta_path
            == [
                importlib.machinery.BuiltinImporter,
                importlib.machinery.FrozenImporter,
                importlib.machinery.PathFinder,
            ],
            "ARCHIVE_IMPORT_STATE",
        )
        warm = (
            sys.modules["__future__"],
            _imp,
            _strptime,
            binascii,
            calendar,
            collections,
            contextlib,
            copy,
            dataclasses,
            datetime,
            difflib,
            encodings.cp437,
            enum,
            linecache,
            locale,
            resource,
            signal,
            struct,
            subprocess,
            tokenize,
            traceback,
            typing,
            unittest,
            zlib,
        )
        need(
            all(type(module) is types.ModuleType and sys.modules.get(module.__name__) is module for module in warm),
            "STOCK_IMPORTS",
        )
        self.hooks = identity_roster()
        self.cache_before, self.zipcache_before = source_cache()
        self.modules_before = dict(sys.modules)
        self.fixtures = fixtures
        guard = Guard(work)
        self.importer = zipimport.zipimporter(self.path)
        need(
            type(self.importer) is zipimport.zipimporter
            and self.importer.archive == self.path
            and self.importer.prefix == "",
            "ARCHIVE_IMPORTER",
        )
        sys.path_importer_cache[self.path] = self.importer
        # Every selected role is preflighted before any ordinary source import,
        # including a role that may be imported transitively by an earlier one.
        for name in MODULE_ORDER:
            need(
                importlib.machinery.BuiltinImporter.find_spec(name) is None
                and importlib.machinery.FrozenImporter.find_spec(name) is None
                and archive_spec(self.importer.find_spec(name), name, self.importer, self.path)
                and archive_spec(
                    importlib.machinery.PathFinder.find_spec(name, [self.path]), name, self.importer, self.path
                ),
                "ARCHIVE_IMPORT_SPEC",
            )
        need(
            self.importer.find_spec("flitz_store_preflight_missing") is None
            and importlib.machinery.PathFinder.find_spec("flitz_store_preflight_missing", [self.path]) is None
            and identity_roster() == self.hooks
            and set(sys.modules) == set(self.modules_before)
            and source_modules_match(self.modules_before)
            and set(sys.path_importer_cache) == set(self.cache_before) | {self.path}
            and all(sys.path_importer_cache[k] is v for k, v in self.cache_before.items())
            and set(zipimport._zip_directory_cache) == set(self.zipcache_before) | {self.path}
            and all(zipimport._zip_directory_cache[k] is v for k, v in self.zipcache_before.items()),
            "ARCHIVE_PREFLIGHT_REPEAT",
        )
        guard.clean()

        def admit(name, module):
            need(
                len(self.modules) < len(MODULE_ORDER)
                and tuple(self.modules) == MODULE_ORDER[: len(self.modules)]
                and name == MODULE_ORDER[len(self.modules)],
                "ARCHIVE_IMPORT_ORDER",
            )
            need(
                type(module) is types.ModuleType
                and sys.modules.get(name) is module
                and archive_spec(module.__spec__, name, self.importer, self.path)
                and module.__package__ == ""
                and module.__file__ == self.path + "/" + name + ".py",
                "ARCHIVE_IMPORT_IDENTITY",
            )
            self.modules[name] = module
            for role in set(sys.modules) & set(MODULE_ORDER):
                loaded = sys.modules[role]
                need(
                    type(loaded) is types.ModuleType
                    and archive_spec(loaded.__spec__, role, self.importer, self.path)
                    and loaded.__package__ == ""
                    and loaded.__file__ == self.path + "/" + role + ".py",
                    "ARCHIVE_TRANSITIVE_IDENTITY",
                )
            need(
                set(sys.modules) <= set(self.modules_before) | set(MODULE_ORDER)
                and source_modules_match(self.modules_before),
                "ARCHIVE_UNPLANNED_IMPORT",
            )

        oldpath = list(sys.path)
        try:
            sys.path[:] = [self.path]
            # Keep all imports literal and ordered; each goes through the same sealed identity checks.
            admit("flitz_security_coverage", importlib.import_module("flitz_security_coverage"))
            admit("flitz_native_coverage_hosted", importlib.import_module("flitz_native_coverage_hosted"))
            admit("flitz_security_route", importlib.import_module("flitz_security_route"))
            admit("flitz_security_event_route", importlib.import_module("flitz_security_event_route"))
            admit("flitz_security_current_receipt", importlib.import_module("flitz_security_current_receipt"))
            admit("flitz_configured_route_adapter", importlib.import_module("flitz_configured_route_adapter"))
            admit("flitz_private_store_evidence", importlib.import_module("flitz_private_store_evidence"))
            admit("flitz_store_audit_contract", importlib.import_module("flitz_store_audit_contract"))
            admit("flitz_store_audit_security", importlib.import_module("flitz_store_audit_security"))
            admit("flitz_store_audit_policy", importlib.import_module("flitz_store_audit_policy"))
            admit("flitz_store_ui_selector", importlib.import_module("flitz_store_ui_selector"))
            admit("flitz_store_preflight_native_route", importlib.import_module("flitz_store_preflight_native_route"))
            admit("flitz_store_preflight", importlib.import_module("flitz_store_preflight"))
            admit("test_flitz_private_store_evidence", importlib.import_module("test_flitz_private_store_evidence"))
            admit("test_flitz_store_audit_security", importlib.import_module("test_flitz_store_audit_security"))
            admit("test_flitz_store_audit_policy", importlib.import_module("test_flitz_store_audit_policy"))
            admit("test_flitz_store_ui_selector", importlib.import_module("test_flitz_store_ui_selector"))
            admit("test_flitz_configured_route_adapter", importlib.import_module("test_flitz_configured_route_adapter"))
            admit(
                "test_flitz_store_preflight_native_route",
                importlib.import_module("test_flitz_store_preflight_native_route"),
            )
            admit("test_flitz_store_preflight", importlib.import_module("test_flitz_store_preflight"))
            admit("test_flitz_store_preflight_hosted", importlib.import_module("test_flitz_store_preflight_hosted"))
            need(tuple(self.modules) == MODULE_ORDER, "ARCHIVE_IMPORT_ORDER")
        finally:
            sys.path[:] = oldpath
        for name in ("test_flitz_store_audit_policy", "test_flitz_store_preflight"):
            # Existing pure fixture readers locate exact held data siblings
            # using __file__. Import origin remains the immutable archive spec.
            self.modules[name].__file__ = str(fixtures / (name + ".py"))
        guard.clean()
        self.repeat()
        return dict(self.modules), guard

    def close(self):
        ok = True
        if self.importer is not None:
            if sys.path_importer_cache.pop(self.path, None) is not self.importer:
                ok = False
            if type(zipimport._zip_directory_cache.pop(self.path, None)) is not dict:
                ok = False
            self.importer = None
            if self.cache_before is not None and (
                set(sys.path_importer_cache) != set(self.cache_before)
                or not all(sys.path_importer_cache[k] is v for k, v in self.cache_before.items())
                or set(zipimport._zip_directory_cache) != set(self.zipcache_before)
                or not all(zipimport._zip_directory_cache[k] is v for k, v in self.zipcache_before.items())
            ):
                ok = False
        fd = self.fd
        self.fd = None
        if fd is not None:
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
        need(ok, "ARCHIVE_CLOSE")


def safe_test_suite(modules, guard):
    class Cap(io.StringIO):
        def __init__(self):
            super().__init__()
            self.extent = 0

        def write(self, text):
            need(type(text) is str and len(text) <= 65536 - self.extent, "PURE_STREAM_CAP")
            self.extent += len(text)
            return super().write(text)

    capture_out, capture_err = Cap(), Cap()
    need(guard.phase == "pure", "PURE_AUDIT_PHASE")
    for n, count in TEST_COUNTS.items():
        need(type(count) is int and count > 0 and n in modules, "PURE_FIXED_ROSTER")
    with contextlib.redirect_stdout(capture_out), contextlib.redirect_stderr(capture_err):
        for name, count in TEST_COUNTS.items():
            suite = unittest.defaultTestLoader.loadTestsFromModule(modules[name])
            need(suite.countTestCases() == count, "PURE_COUNT")
            result = unittest.TextTestRunner(verbosity=2).run(suite)
            need(
                result.testsRun == count
                and result.wasSuccessful()
                and not result.skipped
                and not result.expectedFailures
                and not result.unexpectedSuccesses,
                "PURE_RESULT",
            )
            guard.clean()
    need(sum(TEST_COUNTS.values()) == 105, "PURE_TOTAL")
    return 105


def source_native_join(source, raw_doc, route, fmt, width):
    need(type(source) is dict and set(source) == set(ROLES) | {WORKFLOW}, "SOURCE_NATIVE_ROSTER")
    by_path = route.census(raw_doc["current"], width)
    for path, (body, _stamp, actual) in source.items():
        row = by_path.get(path)
        need(row is not None and row == ("100644", native_blob(fmt, body), actual[0]), "SOURCE_NATIVE_JOIN")


def run(expected, actor_path):
    global PHASE
    check_expected(expected)
    stock = protected_runtime()
    PHASE = "provider"
    workspace = pathlib.Path(os.environ["GITHUB_WORKSPACE"])
    temporary = pathlib.Path(os.environ["RUNNER_TEMP"])
    event_path = pathlib.Path(os.environ["GITHUB_EVENT_PATH"])
    for p in (workspace, temporary, event_path):
        canonical_path(p)
    need(
        workspace.is_dir()
        and temporary.is_dir()
        and workspace.stat().st_uid == os.geteuid()
        and not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and event_path.is_relative_to(temporary),
        "WORKSPACE",
    )
    event_raw, event_stamp, event_pin = held(event_path, 2 * MIB)

    def unique(pairs):
        q = {}
        for k, v in pairs:
            need(k not in q, "EVENT_DUPLICATE")
            q[k] = v
        return q

    def nonfinite(_value):
        raise Hold("EVENT_NONFINITE")

    provider = json.loads(event_raw.decode("utf-8", "strict"), object_pairs_hook=unique, parse_constant=nonfinite)
    e = normalize({k: os.environ.get(k, "") for k in FIELDS}, provider)
    repo, head = e["repository"], e["head"]
    fmt, width = REPOS[repo]
    PHASE = "source"
    need(type(actor_path) is str and pathlib.Path(actor_path) == workspace / ACTOR, "ACTOR_PATH")
    canonical_path(pathlib.Path(actor_path))
    source = {p: held(workspace / p, expected[p][0], expected[p], source=True) for p in ROLES}
    source[WORKFLOW] = held(workspace / WORKFLOW, 2 * MIB, source=True)
    need(len({x[1][:2] for x in source.values()}) == len(source), "SOURCE_ALIAS")
    need(os.statvfs(temporary).f_bavail * os.statvfs(temporary).f_frsize >= 1024**3 + 64 * MIB, "STORAGE")
    os.umask(0o077)
    work = temporary / ("flitz-store-preflight-" + e["run"])
    need(not os.path.lexists(work), "WORK_EXISTS")
    work.mkdir(mode=0o700)
    home, tmp = work / "home", work / "tmp"
    home.mkdir(mode=0o700)
    tmp.mkdir(mode=0o700)
    directory, fixture_marks = copy_fixtures(work, source)
    archive = SealedModules(source)
    try:
        modules, guard = archive.load(work, directory)
        need(protected_runtime() == stock, "STOCK_IMPORT_REPEAT")
        guard.native()
        result = observe_and_test(
            modules,
            guard,
            archive,
            fixture_marks,
            workspace,
            temporary,
            event_path,
            event_raw,
            event_stamp,
            event_pin,
            provider,
            e,
            repo,
            head,
            fmt,
            width,
            stock,
            source,
            work,
            home,
            tmp,
        )
        guard.clean()
        archive.repeat()
        return result
    finally:
        archive.close()


def observe_and_test(
    modules,
    guard,
    archive,
    fixture_marks,
    workspace,
    temporary,
    event_path,
    event_raw,
    event_stamp,
    event_pin,
    provider,
    e,
    repo,
    head,
    fmt,
    width,
    stock,
    source,
    work,
    home,
    tmp,
):
    global PHASE
    host = modules["flitz_native_coverage_hosted"]
    coverage = modules["flitz_security_coverage"]
    route = modules["flitz_security_route"]
    native = modules["flitz_store_preflight_native_route"]
    event = modules["flitz_security_event_route"]
    preflight = modules["flitz_store_preflight"]
    PHASE = "checkout"
    gitdir = workspace / ".git"
    canonical_path(gitdir)
    need(gitdir.is_dir() and gitdir.stat().st_uid == os.geteuid(), "GIT_DIRECTORY")
    need(
        not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        ),
        "GIT_ALTERNATE",
    )
    config_raw, config_stamp, config_pin = held(gitdir / "config", 16384)
    host.checkout_config(config_raw, repo, fmt)
    env = host.clean_environment(str(home), str(tmp), os.environ["RUNNER_TRACKING_ID"])
    records = []
    commands = host.closed_git_argv(str(gitdir), str(workspace), fmt, head)

    def observe(label, argv, cap, stdin=None):
        body, output, pin = guard.observe(
            label,
            argv,
            env,
            lambda: host.observer(work, records, label, argv, env, cap, stdin, True),
        )
        need(type(body) is bytes and pin == (len(body), digest(body)) and output.parent == work, "NATIVE_CAPTURE")
        return body

    need(observe("version", commands["version"], 256) == ("git version " + GIT_VERSION + "\n").encode(), "GIT_VERSION")

    def checkout(label):
        need(observe(label + "-format", commands["format"], 32) == fmt.encode() + b"\n", "GIT_FORMAT")
        need(observe(label + "-head", commands["head"], 128) == head.encode() + b"\n", "GIT_HEAD")
        need(observe(label + "-top", commands["top"], 4096) == str(workspace).encode() + b"\n", "GIT_TOP")

    checkout("before")

    def snapshot(label, oid_value):
        cmd = host.closed_git_argv(str(gitdir), str(workspace), fmt, oid_value)
        commit = observe(label + "-commit", cmd["commit"], event.MAX_COMMIT)
        tree, parents = event.commit_identity(fmt, width, oid_value, commit)
        listing = observe(label + "-listing", cmd["listing"], native.MAX_LISTING)
        rows = coverage.parse_listing(fmt, listing)
        coverage.verify_native_trees(fmt, tree, rows)
        ids = sorted({h for _path, (_mode, kind, h) in rows.items() if kind == b"blob"})
        need(0 < len(ids) <= route.MAX_ROWS and all(route.oid(h, width) for h in ids), "NATIVE_OBJECTS")
        request = work / (label + ".stdin")
        raw = b"".join(h.encode("ascii") + b"\n" for h in ids)
        need(
            len(raw) <= 2 * MIB
            and guard.request(request, lambda: host.private(request, raw)) == (len(raw), digest(raw)),
            "SIZES_REQUEST",
        )
        sizes = observe(label + "-batch-check", cmd["sizes"], native.MAX_SIZES, request)
        native.size_rows(sizes, set(ids), width)
        return {"commit": commit, "listing": listing, "sizes": sizes}, parents

    PHASE = "native-metadata"
    current, parents = snapshot("current", head)
    previous = None
    if e["event"] == "push" and not e["created"] and parents and parents[0] == e["before"]:
        previous, _ = snapshot("prior", e["before"])
    checkout("after")
    need(
        all(
            row["rc"] == 0 and row["reason"] == "natural" and row["retired"] is True and not row["issues"]
            for row in records
        )
        and len(records) == (13 if previous is not None else 10),
        "NATIVE_RETIREMENT",
    )
    need(
        protected_runtime() == stock
        and held(event_path, 2 * MIB) == (event_raw, event_stamp, event_pin)
        and held(gitdir / "config", 16384) == (config_raw, config_stamp, config_pin),
        "AUTHORITY_REPEAT",
    )
    event_bytes = route.canonical(e)

    def pins(value):
        return None if value is None else {k: [len(v), digest(v)] for k, v in value.items()}

    approved = {"event": [len(event_bytes), digest(event_bytes)], "current": pins(current), "before": pins(previous)}
    relation, source_raw = native.derive(event_bytes, current, previous, approved, POLICY)
    need(type(source_raw) is bytes and relation["state"] == "NATIVE_METADATA_RELATION", "METADATA_RELATION")
    doc = route.decode(source_raw)
    source_native_join(source, doc, route, fmt, width)
    relation_raw = route.canonical(relation)
    shared = tuple(preflight.SharedRole("tools/ci/" + n, source["tools/ci/" + n][0]) for n in SHARED)
    matrix = source["tools/ci/flitz_store_audit_matrix.json"][0]
    # The pure preflight SourcePin/entrypoint exact interface is fixed
    # after its source freeze; no caller-crafted route result is accepted.
    pin = preflight.SourcePin(
        kind={
            "push": "PUSH_NATIVE_METADATA",
            "schedule": "SCHEDULE_NATIVE_METADATA",
            "workflow_dispatch": "MANUAL_NATIVE_METADATA",
        }[e["event"]],
        repository=repo,
        object_format=fmt,
        head=head,
        tree=doc["current"]["tree"],
        event=e["event"],
        ref=e["ref"],
        run=e["run"],
        attempt=1,
        event_before=e["before"],
        comparison_before=relation["comparisonBefore"],
        source_bytes=len(source_raw),
        source_sha256=digest(source_raw),
        native_relation_bytes=len(relation_raw),
        native_relation_sha256=digest(relation_raw),
        event_sha256=digest(event_bytes),
    )
    PHASE = "pure"
    guard.pure(len(records))
    count = safe_test_suite(modules, guard)
    result = preflight.preflight(source_raw, relation_raw, matrix, shared, pin)
    need(
        type(result) is dict
        and result["state"] == "SOURCE_PREFLIGHT_RELATION"
        and result["sourceSHA256"] == digest(source_raw)
        and result["nativeRelationSHA256"] == digest(relation_raw)
        and result["policySHA256"] == POLICY
        and result["sharedRoles"] == 18
        and result["sharedBytes"] == 361605
        and result["physicalAuthority"] == result["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and result["graphState"] == "UNASSESSED_NO_CURRENT"
        and result["actualCoverage"] == "UNASSESSED"
        and result["broadConfiguredRequired"] is True
        and result["existingMethodRetained"] is True
        and all(
            result[k] is False
            for k in (
                "scannerExecution",
                "packageExecution",
                "livePackage",
                "packageReady",
                "releaseAuthorized",
                "signing",
                "installation",
                "submission",
                "invocationAuthorized",
                "uploadAuthorized",
                "newSkipAuthorized",
            )
        ),
        "PREFLIGHT_RESULT",
    )
    PHASE = "repeat"
    need(all(held(workspace / p, len(v[0]), v[2], source=True) == v for p, v in source.items()), "SOURCE_REPEAT")
    need(all(held(p, len(v[0]), v[2]) == v for p, v in fixture_marks.items()), "PRIVATE_FIXTURE_REPEAT")
    guard.clean()
    archive.repeat()
    need(
        protected_runtime() == stock
        and held(event_path, 2 * MIB) == (event_raw, event_stamp, event_pin)
        and held(gitdir / "config", 16384) == (config_raw, config_stamp, config_pin)
        and normalize({k: os.environ.get(k, "") for k in FIELDS}, provider) == e
        and not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        )
        and not os.listdir(home)
        and not os.listdir(tmp),
        "FINAL_REPEAT",
    )
    return {
        "schema": "flitz-store-preflight-hosted-source/1",
        "state": "SOURCE_PREFLIGHT_OBSERVED",
        "repository": repo,
        "objectFormat": fmt,
        "head": head,
        "tree": doc["current"]["tree"],
        "event": e["event"],
        "run": e["run"],
        "attempt": 1,
        "eventSHA256": event_pin[1],
        "normalizedEventSHA256": digest(event_bytes),
        "nativeRelationSHA256": digest(relation_raw),
        "sourceSHA256": digest(source_raw),
        "tests": count,
        "comparison": relation["comparison"],
        "changedRows": relation["routeIntent"]["changedRows"],
        "sourceRepeat": True,
        "stockRepeat": True,
        "nativeCommands": len(records),
        "graph": "UNASSESSED",
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "physicalAuthority": "EXTERNAL_PRECONDITION",
        "existingMethodRetained": True,
        "kernelEgress": "UNASSESSED",
        "gitTransportRequested": "NO",
        "sourceModelTests": "OBSERVED",
        "storeCertification": "UNASSESSED",
        "packageReady": False,
        "protectedStockFiles": len(stock),
        "protectedStockBytes": sum(row[0][6] for row in stock.values()),
        "protectedStockSHA256": digest(
            json.dumps(stock, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
        ),
        "staticImports": len(archive.modules),
        "sourceArchiveBytes": len(archive.raw),
        "sourceArchiveSHA256": digest(archive.raw),
        "auditRegistration": guard.probes,
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "packageExecution": False,
        "install": False,
        "sign": False,
        "submit": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }
