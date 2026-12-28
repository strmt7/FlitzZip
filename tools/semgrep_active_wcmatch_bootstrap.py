# Fixed inline first-party bootstrap. Before any sealed import it holds
# exact original source, producer and active objects, exclusive output and
# the protected stock interpreter. It reads no vendor body before audit.
import __future__

import _imp
import ast
import base64
import binascii
import csv
import dataclasses
import datetime
import email._encoded_words
import email.iterators
import email.message
import email.parser
import encodings.cp437
import enum
import errno
import fcntl
import hashlib
import importlib.machinery as machinery
import io
import itertools
import json
import os
import re
import resource
import stat
import struct
import sys
import time
import types
import typing
import unittest
import zipfile
import zipimport
from contextlib import ExitStack
from pathlib import Path

# Every fixed source dependency is imported through ordinary stock import
# machinery before the closed archive path is selected. Keep exact identities
# and repeat them inside every independently protected stock snapshot.
PRELOADED = (
    ("__future__", __future__),
    ("base64", base64),
    ("csv", csv),
    ("dataclasses", dataclasses),
    ("datetime", datetime),
    ("email._encoded_words", email._encoded_words),
    ("email.iterators", email.iterators),
    ("email.message", email.message),
    ("email.parser", email.parser),
    ("encodings.cp437", encodings.cp437),
    ("enum", enum),
    ("io", io),
    ("itertools", itertools),
    ("struct", struct),
    ("typing", typing),
    ("zipfile", zipfile),
    ("unittest", unittest),
)

MIB = 1024 * 1024
CAP = 512 * MIB
READ_CAP = 4096 * (46 + 1024)
STOCK_CAP = 64 * MIB
PYTHON = Path("/usr/bin/python3.14")
WORK = Path("/home/runner/work/FlitzZip/FlitzZip")
TEMP = Path("/home/runner/work/_temp")
EMPTY_INIT = Path("/usr/lib/python3.14/urllib/__init__.py")
COMPRESSION_EMPTY_INITS = frozenset(
    {
        Path("/usr/lib/python3.14/compression/__init__.py"),
        Path("/usr/lib/python3.14/compression/_common/__init__.py"),
    }
)
EMPTY_SHA = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
MODULE = "semgrep_active_wcmatch_qualification"
TEST = "semgrep_active_wcmatch_qualification_pure_tests"
ACTOR_LEAF = "tools/semgrep_active_wcmatch_held.py"
SOURCE = (
    (
        "tools/semgrep_active_wcmatch_qualification.py",
        33093,
        "d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d",
    ),
    (
        "tools/semgrep_active_wcmatch_qualification_pure_tests.py",
        27918,
        "65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db",
    ),
    (
        ".github/requirements/semgrep-distribution.json",
        1409,
        "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
    ),
    ("tools/semgrep_distribution.py", 12625, "6091fc7fa0c2355d46e186893aa3d74f80290fce371e3c90314f4675272fab2b"),
    (
        ".github/requirements/requirements-semgrep-linux.txt",
        80779,
        "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49",
    ),
    (
        ".github/requirements/semgrep-security3-upstream-LICENSE.txt",
        26526,
        "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331",
    ),
)
ACTIVE = (
    "semgrep-1.185.0+flitzzip.security1-"
    "cp310.cp311.cp312.cp313.cp314.py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl"
)
ACTIVE_SHA = "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
CANDIDATE = "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl"
ACTOR = "semgrep_active_wcmatch_held"
MODULES = frozenset({ACTOR, MODULE, TEST})
STOCK_PATH = ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"]
MFD_NOEXEC_SEAL = 0x0008
F_SEAL_EXEC = 0x0020
SEALS = 0x002F
ANON_NAME = "flitz-r3-held-original-source"
SOURCE_CAP = 131072
ARCHIVE_CAP = 262144
ARCHIVE_PIN = (71576, "082611801f1890615cbd2e6341df6ce552aeabc7187a7a3426e863b6bbd413e2")
PHASE = "bootstrap"
STOCK_DETAIL = "unentered"
STOCK_ORDINAL = -1
CANDIDATE_LABELS = (
    "bounded stream extent",
    "exact pinned extent",
    "bounded source read",
    "exact source EOF",
    "exact structural read",
    "ordinary no-comment wheel",
    "contiguous ordinary central directory",
    "ordinary archive comment",
    "bounded central entries",
    "exact normalized member",
    "no case-alias member prefix",
    "bounded local header extent",
    "same exact local member",
    "bounded local member extent",
    "exact sorted local and central roster",
    "no file ancestor",
    "required scanner engine and metadata roles",
    "retained notice role",
    "bounded member read",
    "exact member EOF",
    "bounded metadata role",
    "exact metadata EOF",
    "exact RECORD self role",
    "bounded canonical RECORD",
    "complete exact active RECORD",
    "ordinary metadata bytes",
    "ordinary metadata header",
    "exact singleton metadata header",
    "ordinary metadata line ending",
    "unique exact metadata line",
    "exact old wcmatch requirement",
    "only exact dependency replacement",
    "exact wheel install-root field",
    "exact existing tag roster",
    "exact tag physical rows",
    "exact private target tag",
    "bounded unchanged copy",
    "exact unchanged write",
    "exact unchanged EOF",
    "unchanged member extent and mode",
    "unchanged member bytes",
    "unchanged member EOF",
    "fresh distinct output stream",
    "bounded selected metadata",
    "unique mapped member",
    "unique new RECORD",
    "bounded output geometry",
    "exact edited metadata write",
    "exact output extent",
    "exact selected member roster",
    "exact selected RECORD and members",
    "selected extent and unchanged mode",
    "exact edited byte receipt",
    "exact active derived wheel identity",
    "active input repeat",
    "candidate full repeat",
    "exact publisher notice identity",
    "exact notice metadata version",
    "exact notice repair premise",
)
CANDIDATE_DETAIL = "unentered"
STICKY = False
AUDIT_PROBE_COUNT = 0
FORBIDDEN = frozenset(
    {
        "os.system",
        "os.exec",
        "os.posix_spawn",
        "os.spawn",
        "os.fork",
        "os.forkpty",
        "subprocess.Popen",
        "os.remove",
        "os.rename",
        "os.mkdir",
        "os.rmdir",
        "os.symlink",
        "os.link",
        "os.chmod",
        "os.chown",
        "os.utime",
        "os.truncate",
        "os.putenv",
        "os.unsetenv",
        "os.kill",
        "os.killpg",
        "os.chdir",
        "resource.setrlimit",
        "resource.prlimit",
    }
)
READ_FLAGS = os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK
DIR_FLAGS = READ_FLAGS | os.O_DIRECTORY


class Hold(ValueError):
    """Fixed typed source refusal."""


def need(ok):
    if not ok:
        raise Hold()


def live(deadline):
    need(time.monotonic() < deadline)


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


def audit(event, args):
    global STICKY, AUDIT_PROBE_COUNT
    if event == "flitz.held_sealed_source.audit_probe":
        if (
            type(args) is not tuple
            or len(args) != 2
            or type(args[0]) is not str
            or type(args[1]) is not int
            or args != ("fixed-held-registration", 1)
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


def boundary(stage):
    need(sys.platform == "linux" and os.uname().machine == "x86_64")
    need(sys.implementation.name == "cpython" and sys.version_info[:3] == (3, 14, 4))
    need(sys.executable == str(PYTHON) and os.readlink("/proc/self/exe") == str(PYTHON))
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.ignore_environment
        and sys.flags.dont_write_bytecode
        and sys.flags.optimize == 0
    )
    need(sys.path == ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"])
    need(os.getuid() == os.geteuid() and os.getuid() != 0 and os.getgid() == os.getegid())
    need(set(os.environ) == {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL"})
    need(os.environ["PATH"] == "/usr/bin:/bin" and os.environ["LANG"] == os.environ["LC_ALL"] == "C.UTF-8")
    need(stage.parent == TEMP and re.fullmatch(r"flitz-semgrep-wcmatch-held-[A-Za-z0-9]{8}", stage.name))
    need(os.environ["HOME"] == str(stage / "home") and os.environ["TMPDIR"] == str(stage / "tmp"))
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
        need(stat.S_ISDIR(row.st_mode) and row.st_uid == row.st_gid == 0 and not row.st_mode & 0o7022)


def compression_empty_shape(path, row):
    return (
        path in COMPRESSION_EMPTY_INITS
        and stat.S_ISREG(row.st_mode)
        and row.st_uid == row.st_gid == 0
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and row.st_size == 0
    )


def compression_empty_relation(path, row, held, named, relative, observed):
    expected = mark(row)
    return compression_empty_shape(path, row) and held == named == relative == expected and observed == EMPTY_SHA


def protected_compression_empty(path, deadline):
    global STOCK_DETAIL
    STOCK_DETAIL = "file-path"
    need(path in COMPRESSION_EMPTY_INITS and path.resolve(strict=True) == path)
    STOCK_DETAIL = "file-parent"
    protected_parent(path.parent)
    parents = path.parent.parts
    need(5 <= len(parents) <= 6 and parents[0] == "/")
    slots = [None] * (len(parents) + 1)
    marks = [None] * len(parents)
    names = [None] * len(parents)
    current = Path("/")
    result = None
    close_ok = True
    try:
        for index, name in enumerate(parents):
            live(deadline)
            if index == 0:
                slots[index] = os.open("/", DIR_FLAGS)
            else:
                need(name not in (".", "..") and "/" not in name)
                current = current / name
                slots[index] = os.open(name, DIR_FLAGS, dir_fd=slots[index - 1])
            row = os.fstat(slots[index])
            stamp = mark(row)
            need(
                stat.S_ISDIR(row.st_mode)
                and row.st_uid == row.st_gid == 0
                and not row.st_mode & 0o7022
                and stamp == mark(current.lstat())
                and fcntl.fcntl(slots[index], fcntl.F_GETFD) == fcntl.FD_CLOEXEC
            )
            if index:
                need(stamp == mark(os.stat(name, dir_fd=slots[index - 1], follow_symlinks=False)))
            marks[index] = stamp
            names[index] = current
        STOCK_DETAIL = "file-admission"
        prior = path.lstat()
        need(
            compression_empty_shape(path, prior)
            and mark(prior) == mark(os.stat(path.name, dir_fd=slots[-2], follow_symlinks=False))
        )
        STOCK_DETAIL = "file-open"
        slots[-1] = os.open(path.name, READ_FLAGS, dir_fd=slots[-2])
        need(mark(os.fstat(slots[-1])) == mark(prior) and fcntl.fcntl(slots[-1], fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
        STOCK_DETAIL = "file-eof-close"
        live(deadline)
        data = os.read(slots[-1], 1)
        need(type(data) is bytes and data == b"")
        observed = hashlib.sha256(data).hexdigest()
        STOCK_DETAIL = "file-repeat"
        need(
            compression_empty_relation(
                path,
                prior,
                mark(os.fstat(slots[-1])),
                mark(path.lstat()),
                mark(os.stat(path.name, dir_fd=slots[-2], follow_symlinks=False)),
                observed,
            )
        )
        for index, name in enumerate(parents):
            live(deadline)
            need(mark(os.fstat(slots[index])) == marks[index] and mark(names[index].lstat()) == marks[index])
            if index:
                need(mark(os.stat(name, dir_fd=slots[index - 1], follow_symlinks=False)) == marks[index])
        need(path.resolve(strict=True) == path)
        result = (mark(prior), observed)
    finally:
        for index in range(len(slots) - 1, -1, -1):
            fd = slots[index]
            slots[index] = None
            if fd is None:
                continue
            try:
                os.close(fd)
            except BaseException:
                close_ok = False
                continue
            try:
                fcntl.fcntl(fd, fcntl.F_GETFD)
            except OSError as error:
                if error.errno != errno.EBADF:
                    close_ok = False
            except BaseException:
                close_ok = False
            else:
                close_ok = False
        need(close_ok)
    need(result is not None and mark(path.lstat()) == result[0])
    protected_parent(path.parent)
    need(all(mark(name.lstat()) == stamp for name, stamp in zip(names, marks, strict=True)))
    return result


def protected_file(path, deadline):
    global STOCK_DETAIL
    if path in COMPRESSION_EMPTY_INITS:
        return protected_compression_empty(path, deadline)
    STOCK_DETAIL = "file-path"
    need(path.is_relative_to(Path("/usr")) and path.resolve(strict=True) == path)
    STOCK_DETAIL = "file-parent"
    protected_parent(path.parent)
    STOCK_DETAIL = "file-admission"
    row = path.lstat()
    need(
        stat.S_ISREG(row.st_mode)
        and row.st_uid == row.st_gid == 0
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and ((path == EMPTY_INIT and row.st_size == 0) or (path != EMPTY_INIT and 0 < row.st_size <= STOCK_CAP))
    )
    STOCK_DETAIL = "file-open"
    expected = mark(row)
    digest = hashlib.sha256()
    count = 0
    fd = os.open(path, READ_FLAGS)
    with os.fdopen(fd, "rb") as stream:
        need(mark(os.fstat(stream.fileno())) == expected)
        STOCK_DETAIL = "file-body"
        while count < row.st_size:
            live(deadline)
            data = stream.read(min(65536, row.st_size - count))
            need(type(data) is bytes and 0 < len(data) <= row.st_size - count)
            count += len(data)
            digest.update(data)
        STOCK_DETAIL = "file-eof-close"
        need(stream.read(1) == b"" and mark(os.fstat(stream.fileno())) == expected)
    STOCK_DETAIL = "file-repeat"
    need(mark(path.lstat()) == expected)
    observed = digest.hexdigest()
    need(path != EMPTY_INIT or observed == EMPTY_SHA)
    return expected, observed


def stock_snapshot(stage, deadline):
    global STOCK_DETAIL, STOCK_ORDINAL
    STOCK_ORDINAL = -1
    STOCK_DETAIL = "boundary-repeat"
    boundary(stage)
    STOCK_DETAIL = "preloaded-roster"
    need(
        len(PRELOADED) == 17
        and len({name for name, module in PRELOADED}) == 17
        and all(
            type(module) is types.ModuleType and module.__name__ == name and sys.modules.get(name) is module
            for name, module in PRELOADED
        )
    )
    STOCK_DETAIL = "path-roster"
    paths = {PYTHON}
    for path in map(Path, sys.path):
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    STOCK_DETAIL = "module-roster"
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
    STOCK_DETAIL = "map-roster"
    with Path("/proc/self/maps").open("rb") as stream:
        maps = stream.read(MIB + 1)
    need(len(maps) <= MIB)
    for line in maps.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"))
            paths.add(path.resolve(strict=True))
    STOCK_DETAIL = "file-roster"
    need(EMPTY_INIT in paths and paths >= COMPRESSION_EMPTY_INITS and 1 <= len(paths) <= 256)
    result = {}
    total = 0
    for ordinal, path in enumerate(sorted(paths)):
        STOCK_ORDINAL = ordinal
        row = protected_file(path, deadline)
        STOCK_DETAIL = "file-total"
        total += row[0][6]
        need(total <= 160 * MIB)
        result[str(path)] = row
    return result


class DirChain:
    def __init__(self, path, stack, owned):
        need(path.is_absolute() and len(path.parts) <= 12)
        self.rows = []
        self.path = path
        parent = None
        current = Path("/")
        for name in path.parts:
            if parent is None:
                fd = os.open("/", DIR_FLAGS)
            else:
                need(name not in (".", "..") and "/" not in name)
                fd = os.open(name, DIR_FLAGS, dir_fd=parent)
                current = current / name
            stack.callback(os.close, fd)
            owned.add(fd)
            row = os.fstat(fd)
            expected = mark(row)[:6]
            need(stat.S_ISDIR(row.st_mode) and row.st_uid in (0, os.getuid()) and not row.st_mode & 0o7022)
            need(mark(current.lstat())[:6] == expected)
            self.rows.append((fd, expected, parent, name, current))
            parent = fd
        self.fd = parent

    def repeat(self):
        for fd, expected, parent, name, current in self.rows:
            need(mark(os.fstat(fd))[:6] == expected and mark(current.lstat())[:6] == expected)
            if parent is not None:
                need(mark(os.stat(name, dir_fd=parent, follow_symlinks=False))[:6] == expected)


class HeldFile:
    def __init__(self, chain, name, stack, owned, identities, *, output=False):
        need(name and "/" not in name and name not in (".", ".."))
        self.chain = chain
        self.name = name
        self.output = output
        self.cap = CAP
        if output:
            fd = os.open(
                name,
                os.O_CREAT | os.O_EXCL | os.O_RDWR | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK,
                0o600,
                dir_fd=chain.fd,
            )
        else:
            prior = mark(os.stat(name, dir_fd=chain.fd, follow_symlinks=False))
            fd = os.open(name, READ_FLAGS, dir_fd=chain.fd)
        try:
            stream = os.fdopen(fd, "r+b" if output else "rb")
        except BaseException:
            os.close(fd)
            raise
        self.stream = stack.enter_context(stream)
        owned.add(fd)
        row = os.fstat(fd)
        self.initial = mark(row)
        need(
            stat.S_ISREG(row.st_mode)
            and row.st_uid == os.getuid()
            and row.st_gid == os.getgid()
            and row.st_nlink == 1
            and not row.st_mode & 0o7022
            and 0 <= row.st_size <= self.cap
        )
        need(self.initial[:2] not in identities)
        identities.add(self.initial[:2])
        if output:
            need(stat.S_IMODE(row.st_mode) == 0o600 and row.st_size == 0)
        else:
            need(self.initial == prior and row.st_size > 0)
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        self.repeat(self.initial)

    def verify_identity(self):
        self.chain.repeat()
        row = mark(os.fstat(self.stream.fileno()))
        path = mark(os.stat(self.name, dir_fd=self.chain.fd, follow_symlinks=False))
        need(row == path and row[:6] == self.initial[:6] and 0 <= row[6] <= self.cap)
        return row

    def repeat(self, expected):
        row = self.verify_identity()
        need(row == expected)
        return row

    def digest(self, expected, deadline, *, collect=False, cap=CAP):
        need(0 <= expected[6] <= cap)
        self.repeat(expected)
        self.stream.seek(0)
        digest = hashlib.sha256()
        content = bytearray()
        remaining = expected[6]
        while remaining:
            live(deadline)
            block = self.stream.read(min(65536, remaining))
            need(type(block) is bytes and 0 < len(block) <= remaining)
            digest.update(block)
            if collect:
                content.extend(block)
            remaining -= len(block)
        need(self.stream.read(1) == b"")
        self.repeat(expected)
        live(deadline)
        return digest.hexdigest(), bytes(content) if collect else None


def canonical_zip(rows):
    # Independent byte geometry for the exact closed ASCII source-only ZIP.
    local = bytearray()
    central = bytearray()
    need(len(rows) == 3)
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
    need(len(rows) == 3)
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
        and suffixes[0] == ".cpython-314-x86_64-linux-gnu.so"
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


def source_repeat(sources, bodies, pins, deadline):
    for source, body, (_, extent, digest) in zip(sources, bodies, pins, strict=True):
        need(
            type(source) is HeldFile
            and not source.output
            and source.initial[6] == extent
            and source.digest(source.initial, deadline, collect=True, cap=SOURCE_CAP) == (digest, body)
        )


def selected_imports(path, cached, module_names, hooks):
    need(no_collisions(MODULES, path, sys.modules, sys.path_importer_cache, zipimport._zip_directory_cache))
    importer = zipimport.zipimporter(path)
    need(type(importer) is zipimport.zipimporter and importer.archive == path and importer.prefix == "")
    need(set(zipimport._zip_directory_cache) == {path})
    sys.path_importer_cache[path] = importer
    for role in sorted(MODULES):
        need(machinery.BuiltinImporter.find_spec(role) is None and machinery.FrozenImporter.find_spec(role) is None)
        need(source_entry(importer.find_spec(role), role, importer, path))
        need(source_entry(machinery.PathFinder.find_spec(role, [path]), role, importer, path))
    need(
        importer.find_spec("flitz_held_r3_missing") is None
        and machinery.PathFinder.find_spec("flitz_held_r3_missing", [path]) is None
    )
    need(
        identity_roster() == hooks
        and set(sys.modules) == module_names
        and set(sys.path_importer_cache) == set(cached) | {path}
        and all(sys.path_importer_cache[k] is v for k, v in cached.items())
        and not STICKY
    )
    sys.path[:] = [path]
    try:
        import semgrep_active_wcmatch_held as actor
        import semgrep_active_wcmatch_qualification as module
        import semgrep_active_wcmatch_qualification_pure_tests as tests

        for role, selected in ((ACTOR, actor), (MODULE, module), (TEST, tests)):
            need(
                sys.modules[role] is selected
                and selected.__file__ == path + "/" + role + ".py"
                and selected.__package__ == ""
                and source_entry(selected.__spec__, role, importer, path)
            )
        need(
            actor.q is module
            and actor.tests is tests
            and tests.q is module
            and set(sys.modules) == module_names | MODULES
            and sys.path == [path]
            and not STICKY
        )
    finally:
        sys.path[:] = STOCK_PATH
    need(identity_roster() == hooks and sys.path_importer_cache[path] is importer)
    return actor, importer


def import_repeat(actor, importer, path, cached, module_names, hooks):
    need(
        identity_roster() == hooks
        and set(sys.modules) == module_names | MODULES
        and not STICKY
        and set(sys.path_importer_cache) == set(cached) | {path}
        and all(sys.path_importer_cache[k] is v for k, v in cached.items())
        and sys.path_importer_cache[path] is importer
        and set(zipimport._zip_directory_cache) == {path}
    )
    for role, selected in ((ACTOR, actor), (MODULE, actor.q), (TEST, actor.tests)):
        need(
            sys.modules[role] is selected
            and selected.__file__ == path + "/" + role + ".py"
            and selected.__package__ == ""
            and source_entry(selected.__spec__, role, importer, path)
        )
    need(actor.tests.q is actor.q)


def main():
    global PHASE, STOCK_DETAIL, STOCK_ORDINAL, CANDIDATE_DETAIL
    need(len(sys.argv) == 4 and sys.argv[0] == "-")
    stage = Path(sys.argv[1])
    extent = int(sys.argv[2])
    expected = sys.argv[3]
    need(0 < extent <= SOURCE_CAP and re.fullmatch(r"[0-9a-f]{64}", expected))
    boundary(stage)
    hooks = identity_roster()
    deadline = time.monotonic() + 120
    for role, ceiling in (
        (resource.RLIMIT_AS, 768 * MIB),
        (resource.RLIMIT_CPU, 20),
        (resource.RLIMIT_FSIZE, CAP),
        (resource.RLIMIT_NOFILE, 128),
        (resource.RLIMIT_CORE, 0),
    ):
        soft, hard = resource.getrlimit(role)
        target = min(value for value in (ceiling, soft, hard) if value != resource.RLIM_INFINITY)
        resource.setrlimit(role, (target, target))
        need(resource.getrlimit(role) == (target, target))
    fd_roster({0, 1, 2})
    PHASE = "stock-before"
    before = stock_snapshot(stage, deadline)
    STOCK_ORDINAL = -1
    STOCK_DETAIL = "cache-roster"
    cached = stock_cache()
    STOCK_DETAIL = "candidate-absence"
    module_names = set(sys.modules)
    need(not MODULES & module_names)
    pins = ((ACTOR_LEAF, extent, expected),) + SOURCE
    sources = []
    bodies = []
    owned = {0, 1, 2}
    identities = set()
    with ExitStack() as stack:
        PHASE = "source"
        for relative, n, expected_digest in pins:
            path = WORK / relative
            need(path.resolve(strict=True) == path)
            chain = DirChain(path.parent, stack, owned)
            source = HeldFile(chain, path.name, stack, owned, identities)
            need(source.initial[6] == n)
            actual, body = source.digest(source.initial, deadline, collect=True, cap=SOURCE_CAP)
            need(actual == expected_digest)
            sources.append(source)
            bodies.append(body)
        need(len(sources) == 7 and len(identities) == 7)
        PHASE = "archive"
        rows = tuple((name + ".py", body) for name, body in zip((ACTOR, MODULE, TEST), bodies[:3], strict=True))
        need(all(type(body) is bytes and 0 < len(body) <= SOURCE_CAP for _, body in rows))
        for name, body in rows:
            need(re.fullmatch(r"[a-z][a-z0-9_]{1,61}\.py", name))
            ast.parse(body)
        raw = stock_zip(rows)
        archive_sha = validate_zip(raw, rows)
        need(
            len(raw) == sum(76 + 2 * len(name) + len(body) for name, body in rows) + 22
            and (len(raw), archive_sha) == ARCHIVE_PIN
        )
        source_repeat(sources, bodies, pins, deadline)
        need(
            fcntl.F_SEAL_SEAL == 1
            and fcntl.F_SEAL_SHRINK == 2
            and fcntl.F_SEAL_GROW == 4
            and fcntl.F_SEAL_WRITE == 8
            and os.MFD_CLOEXEC == 1
            and os.MFD_ALLOW_SEALING == 2
        )
        PHASE = "sealed-source"
        archive_fd = os.memfd_create(ANON_NAME, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | MFD_NOEXEC_SEAL)
        try:
            need(archive_fd >= 3 and archive_fd not in owned)
            owned.add(archive_fd)
            fd_roster(owned)
            initial = os.fstat(archive_fd)
            need(
                stat.S_ISREG(initial.st_mode)
                and not initial.st_mode & 0o111
                and initial.st_nlink == 0
                and initial.st_uid == os.getuid()
                and initial.st_gid == os.getgid()
                and initial.st_size == 0
                and mark(initial)[:2] not in identities
                and fcntl.fcntl(archive_fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
                and fcntl.fcntl(archive_fd, fcntl.F_GET_SEALS) == F_SEAL_EXEC
            )
            write_exact(archive_fd, raw)
            need(read_exact(archive_fd, len(raw)) == raw)
            need(
                fcntl.fcntl(archive_fd, fcntl.F_ADD_SEALS, 0x0F) == 0
                and fcntl.fcntl(archive_fd, fcntl.F_GET_SEALS) == SEALS
            )
            archive_mark = mark(os.fstat(archive_fd))
            archive_path = "/proc/self/fd/" + str(archive_fd)
            verify_sealed(archive_fd, raw, archive_mark, archive_path, owned)
            PHASE = "stage"
            dist = DirChain(TEMP / "semgrep-distribution", stack, owned)
            need(bounded_names(dist.fd, 2) == {ACTIVE, "receipt.json"})
            producer = HeldFile(dist, "receipt.json", stack, owned, identities)
            active = HeldFile(dist, ACTIVE, stack, owned, identities)
            private = DirChain(stage, stack, owned)
            home = DirChain(stage / "home", stack, owned)
            tmp = DirChain(stage / "tmp", stack, owned)
            for item in (private, home, tmp):
                row = os.fstat(item.fd)
                need(row.st_uid == os.getuid() and row.st_gid == os.getgid() and stat.S_IMODE(row.st_mode) == 0o700)
            private_ids = {mark(os.fstat(item.fd))[:2] for item in (dist, private, home, tmp)}
            need(
                len(private_ids) == 4
                and not private_ids & identities
                and archive_mark[:2] not in private_ids | identities
            )
            need(
                bounded_names(private.fd, 2) == {"home", "tmp"}
                and not bounded_names(home.fd, 0)
                and not bounded_names(tmp.fd, 0)
            )
            # The sole prior exact create operation, before the permanent audit.
            candidate = HeldFile(private, CANDIDATE, stack, owned, identities, output=True)
            need(
                bounded_names(private.fd, 3) == {"home", "tmp", CANDIDATE}
                and len(identities) == 10
                and archive_mark[:2] not in identities
            )
            fd_roster(owned)
            PHASE = "audit-registration"
            sys.addaudithook(audit)
            sys.audit("flitz.held_sealed_source.audit_probe", "fixed-held-registration", 1)
            need(AUDIT_PROBE_COUNT == 1 and not STICKY)
            PHASE = "import-preflight"
            actor, importer = selected_imports(archive_path, cached, module_names, hooks)
            need(
                actor.MODULE == MODULE
                and actor.TEST == TEST
                and actor.SOURCE == SOURCE
                and actor.ACTIVE == ACTIVE
                and actor.ACTIVE_SHA == ACTIVE_SHA
                and actor.CANDIDATE == CANDIDATE
            )
            import_repeat(actor, importer, archive_path, cached, module_names, hooks)
            verify_sealed(archive_fd, raw, archive_mark, archive_path, owned)
            source_repeat(sources, bodies, pins, deadline)
            need(stock_snapshot(stage, deadline) == before and not STICKY)
            PHASE = "producer-receipt"
            producer_hash, producer_body = producer.digest(producer.initial, deadline, collect=True, cap=4096)
            actor.verify_producer(bodies[3], producer_body)
            PHASE = "pure-controls"
            publisher_notice = bodies[6]
            controls = actor.pure_controls(publisher_notice)
            need(type(controls) is int and controls == 19 and not STICKY)
            PHASE = "stock-pre-body"
            need(stock_snapshot(stage, deadline) == before and not STICKY)
            import_repeat(actor, importer, archive_path, cached, module_names, hooks)
            fd_roster(owned)
            PHASE = "active-identity"
            actual, _ = active.digest(active.initial, deadline)
            need(actual == ACTIVE_SHA and not STICKY)
            PHASE = "candidate-derivation"
            CANDIDATE_DETAIL = "outer-guard"
            need(
                type(active) is HeldFile
                and type(candidate) is HeldFile
                and active.chain is dist
                and candidate.chain is private
                and active.name == ACTIVE
                and candidate.name == CANDIDATE
                and not STICKY
            )
            CANDIDATE_DETAIL = "actor-observation"
            try:
                row, out_mark = actor.observe_candidate(active, candidate, publisher_notice, deadline)
            except actor.q.MemberHold as error:
                if (
                    type(error) is actor.q.MemberHold
                    and error.lane in ("input", "output")
                    and type(error.ordinal) is int
                    and 0 <= error.ordinal < 4096
                    and type(error.field) is int
                    and 0 <= error.field <= 13
                    and type(error.path_class) is str
                    and error.path_class
                    in (
                        "unassessed",
                        "data-shape",
                        "data-scheme-purelib-semdep",
                        "data-scheme-purelib-semgrep",
                        "data-scheme-purelib-other",
                        "data-scheme-platlib",
                        "data-scheme-headers",
                        "data-scheme-scripts",
                        "data-scheme-data",
                        "data-scheme-other",
                        "data-root",
                        "direct-shape",
                        "info-shape",
                        "path-shape",
                    )
                    and (error.field == 0 or error.path_class == "unassessed")
                ):
                    CANDIDATE_DETAIL = (
                        "q-9-member-" + error.lane + "-" + str(error.ordinal) + "-field-" + str(error.field)
                    )
                    if error.field == 0 and error.path_class != "unassessed":
                        CANDIDATE_DETAIL += "-class-" + error.path_class
                raise
            except actor.q.NoticeHold as error:
                if (
                    type(error) is actor.q.NoticeHold
                    and error.args == ("retained notice role",)
                    and type(error.lane) is str
                    and error.lane in ("input", "output")
                    and type(error.mask) is int
                    and 0 <= error.mask <= 31
                    and type(error.count) is int
                    and 0 <= error.count <= 4096
                    and (error.mask == 0) == (error.count == 0)
                    and type(error.expression) is str
                    and error.expression in ("lgpl21", "legacy-lgpl21", "absent", "other", "unassessed")
                    and type(error.license_file) is str
                    and error.license_file in ("license", "absent", "other", "unassessed")
                ):
                    CANDIDATE_DETAIL = (
                        f"q-17-notice-{error.lane}-mask-{error.mask:02x}-count-{error.count}"
                        f"-expr-{error.expression}-file-{error.license_file}"
                    )
                raise
            except actor.q.Hold as error:
                if (
                    type(error) is actor.q.Hold
                    and len(error.args) == 1
                    and type(error.args[0]) is str
                    and error.args[0] in CANDIDATE_LABELS
                ):
                    CANDIDATE_DETAIL = "q-" + str(CANDIDATE_LABELS.index(error.args[0]))
                raise
            except actor.Hold as error:
                if type(error) is actor.Hold:
                    CANDIDATE_DETAIL = "actor-hold"
                raise
            CANDIDATE_DETAIL = "returned-sticky"
            need(not STICKY)
            PHASE = "held-repeat"
            need(
                active.digest(active.initial, deadline)[0] == ACTIVE_SHA
                and producer.digest(producer.initial, deadline, collect=True, cap=4096)
                == (producer_hash, producer_body)
                and candidate.digest(out_mark, deadline)[0] == row["candidate_sha256"]
            )
            source_repeat(sources, bodies, pins, deadline)
            for item in (dist, private, home, tmp):
                item.repeat()
            need(
                bounded_names(dist.fd, 2) == {ACTIVE, "receipt.json"}
                and bounded_names(private.fd, 3) == {"home", "tmp", CANDIDATE}
                and not bounded_names(home.fd, 0)
                and not bounded_names(tmp.fd, 0)
            )
            fd_roster(owned)
            PHASE = "stock-after"
            after = stock_snapshot(stage, deadline)
            need(after == before and not STICKY and AUDIT_PROBE_COUNT == 1)
            active.repeat(active.initial)
            producer.repeat(producer.initial)
            candidate.repeat(out_mark)
            for source in sources:
                source.repeat(source.initial)
            for item in (dist, private, home, tmp):
                item.repeat()
            import_repeat(actor, importer, archive_path, cached, module_names, hooks)
            verify_sealed(archive_fd, raw, archive_mark, archive_path, owned)
            PHASE = "import-retire"
            for name in MODULES:
                del sys.modules[name]
            del sys.path_importer_cache[archive_path]
            del zipimport._zip_directory_cache[archive_path]
            need(set(sys.modules) == module_names and cache_matches(cached) and not zipimport._zip_directory_cache)
            del actor, importer
            verify_sealed(archive_fd, raw, archive_mark, archive_path, owned)
            need(not STICKY and AUDIT_PROBE_COUNT == 1 and time.monotonic() < deadline)
        finally:
            prior_phase = PHASE
            PHASE = "sealed-close"
            os.close(archive_fd)
            PHASE = prior_phase
        PHASE = "known-close"
        owned.remove(archive_fd)
        try:
            os.fstat(archive_fd)
        except OSError as error:
            need(error.errno == errno.EBADF)
        else:
            need(False)
        fd_roster(owned)
        source_repeat(sources, bodies, pins, deadline)
        active.repeat(active.initial)
        producer.repeat(producer.initial)
        candidate.repeat(out_mark)
        need(stock_snapshot(stage, deadline) == before and not STICKY and AUDIT_PROBE_COUNT == 1)
        for item in (dist, private, home, tmp):
            item.repeat()
        fd_roster(owned)
    fd_roster({0, 1, 2})
    for source, (relative, _, _) in zip(sources, pins, strict=True):
        need(mark((WORK / relative).lstat()) == source.initial)
    need(
        mark((TEMP / "semgrep-distribution" / ACTIVE).lstat()) == active.initial
        and mark((TEMP / "semgrep-distribution" / "receipt.json").lstat()) == producer.initial
        and mark((stage / CANDIDATE).lstat()) == out_mark
    )
    need(
        stock_snapshot(stage, deadline) == before
        and identity_roster() == hooks
        and set(sys.modules) == module_names
        and cache_matches(cached)
        and not zipimport._zip_directory_cache
        and not STICKY
        and AUDIT_PROBE_COUNT == 1
    )
    live(deadline)
    PHASE = "complete"
    receipt = dict(
        row,
        state="INERT_DERIVATIVE_OBSERVED_ACTIVATION_HOLD",
        controls=controls,
        stock_roles=len(after),
        stock_bytes=sum(item[0][6] for item in after.values()),
        source_and_stock_repeat=True,
        held_objects_repeated=True,
        known_inner_close=True,
        known_actor_close=True,
        first_party_source_roles=len(sources) - 1,
        publisher_notice_roles=1,
        held_source_roles=len(sources),
        sealed_source_bytes=len(raw),
        sealed_source_sha256=archive_sha,
        sealed_source_roles=3,
        source_seals=SEALS,
        ordinary_static_imports=3,
        audit_registration_probe=AUDIT_PROBE_COUNT,
        known_sealed_close=True,
        source_mutation_probe="NO",
        producer_receipt_bytes=producer.initial[6],
        producer_receipt_sha256=producer_hash,
        active_body_read="YES",
        candidate_actual_derived="YES",
        new_network="NO",
        artifact_upload="NO",
        scanner_change="NO",
        policy_applied="NO",
        distribution_rights="UNASSESSED",
    )
    need(receipt.get("successor") == "NO" and receipt.get("activation") == "NO")
    payload = json.dumps(receipt, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
    need(len(payload) <= 8192)
    print("FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R3 " + payload, flush=True)


try:
    main()
except BaseException:
    labels = {
        "bootstrap",
        "stock-before",
        "source",
        "archive",
        "sealed-source",
        "stage",
        "audit-registration",
        "import-preflight",
        "producer-receipt",
        "pure-controls",
        "stock-pre-body",
        "active-identity",
        "candidate-derivation",
        "held-repeat",
        "stock-after",
        "import-retire",
        "sealed-close",
        "known-close",
        "complete",
    }
    phase = PHASE if PHASE in labels else "internal"
    if phase == "stock-before":
        fixed_details = {
            "unentered",
            "boundary-repeat",
            "preloaded-roster",
            "path-roster",
            "module-roster",
            "map-roster",
            "file-roster",
            "file-path",
            "file-parent",
            "file-admission",
            "file-open",
            "file-body",
            "file-eof-close",
            "file-repeat",
            "file-total",
            "cache-roster",
            "candidate-absence",
        }
        detail = STOCK_DETAIL if STOCK_DETAIL in fixed_details else "unclassified"
        ordinal = STOCK_ORDINAL if type(STOCK_ORDINAL) is int and -1 <= STOCK_ORDINAL < 256 else -1
        phase += "-" + detail + "-" + str(ordinal)
    if phase == "candidate-derivation":
        detail = CANDIDATE_DETAIL
        fixed = {"unentered", "outer-guard", "actor-observation", "actor-hold", "returned-sticky"}
        member_pattern = (
            r"q-9-member-(?:input|output)-(?:0|[1-9][0-9]{0,2}|[1-3][0-9]{3}|"
            r"40[0-8][0-9]|409[0-5])-field-(?:0(?:-class-(?:data-shape|"
            r"data-scheme-(?:purelib-(?:semdep|semgrep|other)|platlib|headers|scripts|data|other)|"
            r"data-root|direct-shape|info-shape|path-shape))?|[1-9]|1[0-3])"
        )
        notice_pattern = (
            r"q-17-notice-(?:input|output)-mask-[01][0-9a-f]-count-(?:0|[1-9][0-9]{0,2}|"
            r"[1-3][0-9]{3}|40[0-8][0-9]|409[0-6])-expr-(?:lgpl21|legacy-lgpl21|absent|other|unassessed)"
            r"-file-(?:license|absent|other|unassessed)"
        )
        if type(detail) is str and (
            detail in fixed
            or re.fullmatch(r"q-(?:[0-9]|[1-4][0-9]|5[0-5])", detail)
            or re.fullmatch(member_pattern, detail)
            or re.fullmatch(notice_pattern, detail)
        ):
            phase += "-" + detail
    print("FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R3 HOLD phase=" + phase + " successor=NO", flush=True)
    raise SystemExit(78) from None
