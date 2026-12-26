"""First-party inert observation of the existing active Linux Semgrep wheel.

This is a post-scan, metadata-only development qualification. No publisher
request, supplier import/exec, scanner, install, lock activation or upload.
Only newly authored owner-original expression is designated under the existing
Flitz noncommercial notice. Existing third-party and historical grants remain.
"""

from __future__ import annotations

import ast
import errno
import fcntl
import hashlib
import importlib
import json
import os
import re
import stat
import sys
import time
import types
import unittest
from contextlib import ExitStack
from pathlib import Path

MIB = 1024 * 1024
CAP = 512 * MIB
READ_CAP = 4096 * (46 + 1024)
STOCK_CAP = 64 * MIB
PYTHON = Path("/usr/bin/python3.14")
WORK = Path("/home/runner/work/FlitzZip/FlitzZip")
TEMP = Path("/home/runner/work/_temp")
EMPTY_INIT = Path("/usr/lib/python3.14/urllib/__init__.py")
EMPTY_SHA = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
MODULE = "semgrep_active_wcmatch_qualification"
TEST = "flitz_semgrep_active_wcmatch_qualification_pure_tests"
ACTOR_LEAF = "tools/semgrep_active_wcmatch_held.py"
SOURCE = (
    (
        "tools/semgrep_active_wcmatch_qualification.py",
        19142,
        "d89aeb1f2d6373a34ea4355d02355157a481b2dc2a26ce18783183588aaa16bf",
    ),
    (
        "tools/semgrep_active_wcmatch_qualification_pure_tests.py",
        12489,
        "70c1ce90b346f772fff514344e547a1d7c2cf233e7fa1963dd61e220f7babcfc",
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
)
ACTIVE = (
    "semgrep-1.185.0+flitzzip.security1-"
    "cp310.cp311.cp312.cp313.cp314.py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl"
)
ACTIVE_SHA = "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
CANDIDATE = "semgrep-1.185.0+flitzzip.security4-cp314-none-manylinux_2_34_x86_64.whl"
ACTIVE_RECEIPT_KEYS = frozenset({"manifest_sha256", "target", "source", "output", "sha256"})
SOURCE_PIN_KEYS = frozenset({"filename", "url", "bytes", "sha256", "derived_sha256"})
CANDIDATE_KEYS = frozenset(
    {
        "candidate_filename",
        "candidate_bytes",
        "members",
        "unchanged_members",
        "edited_metadata_members",
        "engine_bytes",
        "engine_record_digest",
        "engine_mode",
        "candidate_sha256",
        "source_bytes",
        "source_sha256",
        "wcmatch",
        "bracex",
        "target_python",
        "supplier_execution",
        "install",
        "activation",
        "successor",
    }
)
NAMES = (
    "test_exact_metadata_engine_and_all_unchanged_member_parity",
    "test_crlf_metadata_preserved_without_rewriting_description",
    "test_production_exact_active_hash_gate_refuses_synthetic",
    "test_fresh_distinct_output_gate",
    "test_wrong_version_and_requires_python",
    "test_missing_duplicate_or_second_wcmatch_requirement",
    "test_wheel_tag_missing_duplicate_unknown_or_layout",
    "test_wrong_metadata_name_and_repeated_python_header",
    "test_required_engine_and_notice",
    "test_member_alias_traversal_and_foreign_dist_info",
    "test_nonordinary_member_permissions",
    "test_nonstored_or_archive_comment_refused",
    "test_complete_record_digest_extent_self_and_order",
    "test_physical_prefix_suffix_and_local_header_disagree",
    "test_predicted_extent_and_structural_bound",
)
PRELOAD = (
    "__future__",
    "base64",
    "csv",
    "dataclasses",
    "datetime",
    "email._encoded_words",
    "email.iterators",
    "email.message",
    "email.parser",
    "encodings.cp437",
    "enum",
    "io",
    "itertools",
    "struct",
    "typing",
    "zipfile",
)
PHASES = frozenset(
    {
        "startup",
        "stock-before",
        "source",
        "stage",
        "producer-receipt",
        "pure-controls",
        "stock-pre-body",
        "active-identity",
        "candidate-derivation",
        "held-repeat",
        "stock-after",
        "known-close",
        "complete",
    }
)
PHASE = "startup"
STICKY = False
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
    global STICKY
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
            need(type(flags) is int and (fd < 3 or flags & fcntl.FD_CLOEXEC))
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


def protected_file(path, deadline):
    need(path.is_relative_to(Path("/usr")) and path.resolve(strict=True) == path)
    protected_parent(path.parent)
    row = path.lstat()
    need(
        stat.S_ISREG(row.st_mode)
        and row.st_uid == row.st_gid == 0
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and ((path == EMPTY_INIT and row.st_size == 0) or (path != EMPTY_INIT and 0 < row.st_size <= STOCK_CAP))
    )
    expected = mark(row)
    digest = hashlib.sha256()
    count = 0
    fd = os.open(path, READ_FLAGS)
    with os.fdopen(fd, "rb") as stream:
        need(mark(os.fstat(stream.fileno())) == expected)
        while count < row.st_size:
            live(deadline)
            data = stream.read(min(65536, row.st_size - count))
            need(type(data) is bytes and 0 < len(data) <= row.st_size - count)
            count += len(data)
            digest.update(data)
        need(stream.read(1) == b"" and mark(os.fstat(stream.fileno())) == expected)
    need(mark(path.lstat()) == expected)
    observed = digest.hexdigest()
    need(path != EMPTY_INIT or observed == EMPTY_SHA)
    return expected, observed


def stock_snapshot(stage, deadline):
    boundary(stage)
    paths = {PYTHON}
    for path in map(Path, sys.path):
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for name, module in tuple(sys.modules.items()):
        if name in (MODULE, TEST):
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
    need(EMPTY_INIT in paths and 1 <= len(paths) <= 256)
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected_file(path, deadline)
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


class GuardedStream:
    """Bound ZIP stream operations on already held source/output objects."""

    def __init__(self, held, deadline):
        self.held = held
        self.stream = held.stream
        self.deadline = deadline

    def tell(self):
        live(self.deadline)
        result = self.stream.tell()
        need(type(result) is int and 0 <= result <= CAP)
        return result

    def seek(self, offset, whence=os.SEEK_SET):
        live(self.deadline)
        need(type(offset) is int and -CAP <= offset <= CAP and whence in (os.SEEK_SET, os.SEEK_CUR, os.SEEK_END))
        result = self.stream.seek(offset, whence)
        need(type(result) is int and 0 <= result <= CAP)
        return result

    def read(self, count=-1):
        need(type(count) is int and -1 <= count <= READ_CAP)
        if count == -1:
            count = os.fstat(self.stream.fileno()).st_size - self.tell()
            need(0 <= count <= READ_CAP)
        live(self.deadline)
        data = self.stream.read(count)
        need(type(data) is bytes and len(data) <= count)
        live(self.deadline)
        return data

    def write(self, data):
        need(self.held.output and isinstance(data, (bytes, bytearray, memoryview)))
        extent = memoryview(data).nbytes
        need(0 <= extent <= READ_CAP and self.tell() <= CAP - extent)
        written = self.stream.write(data)
        need(written == extent)
        live(self.deadline)
        return written

    def flush(self):
        live(self.deadline)
        self.stream.flush()
        live(self.deadline)

    def seekable(self):
        return True

    def readable(self):
        return True

    def writable(self):
        return self.held.output


def strict_object(pairs):
    result = {}
    for key, value in pairs:
        need(type(key) is str and key not in result)
        result[key] = value
    return result


def decode_json(body):
    need(type(body) is bytes and 0 < len(body) <= 4096)
    return json.loads(body.decode("utf-8", "strict"), object_pairs_hook=strict_object)


def make_module(name, body):
    need(name in (MODULE, TEST) and name not in sys.modules)
    ast.parse(body)
    module = types.ModuleType(name)
    module.__file__ = "<fixed-original-held-qualification>"
    sys.modules[name] = module
    exec(compile(body, module.__file__, "exec", dont_inherit=True, optimize=0), module.__dict__)
    return module


def pure_controls(module, body):
    tests = make_module(TEST, body)
    cls = tests.ActiveMinimalDerivativeControls
    need(tests.q is module and set(NAMES) == {name for name in dir(cls) if name.startswith("test_")})
    suite = unittest.TestSuite(cls(name) for name in NAMES)
    result = unittest.TestResult()
    suite.run(result)
    need(
        result.wasSuccessful()
        and result.testsRun == len(NAMES)
        and not result.skipped
        and not result.expectedFailures
        and not result.unexpectedSuccesses
        and not STICKY
    )


def verify_producer(manifest, receipt):
    recipe = decode_json(manifest)
    need(
        type(recipe) is dict
        and set(recipe) == {"schema", "upstream_version", "version", "mcp_before", "mcp_after", "advisory", "wheels"}
        and recipe["version"] == "1.185.0+flitzzip.security1"
        and type(recipe["wheels"]) is dict
        and set(recipe["wheels"]) == {"linux", "windows"}
    )
    pin = recipe["wheels"]["linux"]
    need(
        type(pin) is dict
        and set(pin) == SOURCE_PIN_KEYS
        and pin["derived_sha256"] == ACTIVE_SHA
        and type(pin["bytes"]) is int
        and pin["bytes"] == 72302138
    )
    actual = decode_json(receipt)
    need(
        type(actual) is dict
        and set(actual) == ACTIVE_RECEIPT_KEYS
        and actual["target"] == "linux"
        and actual["source"] == pin
        and actual["manifest_sha256"] == SOURCE[2][2]
        and actual["output"] == ACTIVE
        and actual["sha256"] == ACTIVE_SHA
    )


def verify_candidate(row, input_extent, output_extent):
    need(type(row) is dict and set(row) == CANDIDATE_KEYS)
    for key in (
        "candidate_bytes",
        "members",
        "unchanged_members",
        "edited_metadata_members",
        "engine_bytes",
        "engine_mode",
        "source_bytes",
    ):
        need(type(row[key]) is int)
    need(
        row["candidate_filename"] == CANDIDATE
        and row["candidate_bytes"] == output_extent
        and 0 < output_extent <= CAP
        and row["source_bytes"] == input_extent
        and row["source_sha256"] == ACTIVE_SHA
        and 3 < row["members"] <= 4096
        and row["edited_metadata_members"] == 3
        and row["unchanged_members"] + 3 == row["members"]
        and 0 < row["engine_bytes"] <= CAP
        and row["engine_mode"] == 0o100755
        and re.fullmatch(r"sha256=[A-Za-z0-9_-]{43}", row["engine_record_digest"])
        and re.fullmatch(r"[0-9a-f]{64}", row["candidate_sha256"])
        and row["wcmatch"] == "13.0.2"
        and row["bracex"] == "3.4"
        and row["target_python"] == "3.14.8"
        and all(row[x] == "NO" for x in ("supplier_execution", "install", "activation", "successor"))
    )


def run(actor_fd, actor_mark, stage):
    global PHASE
    deadline = time.monotonic() + 120
    boundary(stage)
    need(type(actor_fd) is int and actor_fd >= 3 and type(actor_mark) is tuple and len(actor_mark) == 9)
    fd_roster({0, 1, 2, actor_fd})
    for name in PRELOAD:
        importlib.import_module(name)
    PHASE = "stock-before"
    before = stock_snapshot(stage, deadline)
    owned = {0, 1, 2, actor_fd}
    identities = {actor_mark[:2]}
    with ExitStack() as stack:
        PHASE = "source"
        sources = []
        bodies = []
        actor_parent = DirChain(WORK / "tools", stack, owned)
        need(
            mark(os.fstat(actor_fd)) == actor_mark
            and mark(os.stat("semgrep_active_wcmatch_held.py", dir_fd=actor_parent.fd, follow_symlinks=False))
            == actor_mark
        )
        for relative, extent, digest in SOURCE:
            path = WORK / relative
            chain = DirChain(path.parent, stack, owned)
            source = HeldFile(chain, path.name, stack, owned, identities)
            need(source.initial[6] == extent)
            actual, body = source.digest(source.initial, deadline, collect=True, cap=MIB)
            need(actual == digest)
            sources.append(source)
            bodies.append(body)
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
        need(len(private_ids) == 4 and not private_ids & identities)
        need(
            bounded_names(private.fd, 2) == {"home", "tmp"}
            and not bounded_names(home.fd, 0)
            and not bounded_names(tmp.fd, 0)
        )
        candidate = HeldFile(private, CANDIDATE, stack, owned, identities, output=True)
        need(bounded_names(private.fd, 3) == {"home", "tmp", CANDIDATE})
        fd_roster(owned)
        sys.addaudithook(audit)
        PHASE = "producer-receipt"
        producer_hash, producer_body = producer.digest(producer.initial, deadline, collect=True, cap=4096)
        verify_producer(bodies[2], producer_body)
        PHASE = "pure-controls"
        module = make_module(MODULE, bodies[0])
        pure_controls(module, bodies[1])
        PHASE = "stock-pre-body"
        need(stock_snapshot(stage, deadline) == before and not STICKY)
        fd_roster(owned)
        PHASE = "active-identity"
        actual, _ = active.digest(active.initial, deadline)
        need(actual == ACTIVE_SHA)
        PHASE = "candidate-derivation"
        row = module.derive_exact_active(
            GuardedStream(active, deadline), GuardedStream(candidate, deadline), active.initial[6]
        )
        candidate.stream.flush()
        out_mark = candidate.verify_identity()
        verify_candidate(row, active.initial[6], out_mark[6])
        actual, _ = candidate.digest(out_mark, deadline)
        need(actual == row["candidate_sha256"])
        PHASE = "held-repeat"
        need(
            active.digest(active.initial, deadline)[0] == ACTIVE_SHA
            and producer.digest(producer.initial, deadline, collect=True, cap=4096) == (producer_hash, producer_body)
            and candidate.digest(out_mark, deadline)[0] == row["candidate_sha256"]
        )
        for source, body, (_, extent, digest) in zip(sources, bodies, SOURCE, strict=True):
            need(
                source.initial[6] == extent
                and source.digest(source.initial, deadline, collect=True, cap=MIB) == (digest, body)
            )
        actor_parent.repeat()
        need(
            mark(os.fstat(actor_fd)) == actor_mark
            and mark(os.stat("semgrep_active_wcmatch_held.py", dir_fd=actor_parent.fd, follow_symlinks=False))
            == actor_mark
        )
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
        need(after == before and not STICKY)
        active.repeat(active.initial)
        producer.repeat(producer.initial)
        candidate.repeat(out_mark)
        for source in sources:
            source.repeat(source.initial)
        actor_parent.repeat()
        need(
            mark(os.fstat(actor_fd)) == actor_mark
            and mark(os.stat("semgrep_active_wcmatch_held.py", dir_fd=actor_parent.fd, follow_symlinks=False))
            == actor_mark
        )
        for item in (dist, private, home, tmp):
            item.repeat()
        fd_roster(owned)
        PHASE = "known-close"
    fd_roster({0, 1, 2, actor_fd})
    live(deadline)
    PHASE = "complete"
    return dict(
        row,
        state="INERT_DERIVATIVE_OBSERVED_ACTIVATION_HOLD",
        controls=len(NAMES),
        stock_roles=len(after),
        stock_bytes=sum(item[0][6] for item in after.values()),
        source_and_stock_repeat=True,
        held_objects_repeated=True,
        known_inner_close=True,
        first_party_source_roles=1 + len(SOURCE),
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
