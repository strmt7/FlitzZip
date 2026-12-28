"""One private fixed public wheel child, held local pair/mirror and direct PIDFD retirement."""

import contextlib
import errno
import fcntl
import hashlib
import importlib.machinery
import json
import os
import re
import select
import signal
import stat
import subprocess
import sys
import time
import types
from pathlib import Path

MIB = 1024**2
PYTHON = Path("/usr/bin/python3.14")
PYTHON_PIN = (7468968, "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd")
BASE = Path("/home/runner/work/_temp")
SOURCE_PIN = (254631, "78686f93e2b8ca7497a6403d48f530333a8a177bd3d2f5b8dac7ec746a015d16")
SOURCE_NATIVE = "dc917cb91ec28e45f56bb4cac0f4b02847d4a4f9"
SOURCE_NAME = "source.py"
TRACKED_CHILD_FILE = Path("/home/runner/work/FlitzZip/FlitzZip/tools/flitz_semgrep_private_wheel_body_child.py")
TRACKED_PARENT_FILE = Path("/home/runner/work/FlitzZip/FlitzZip/tools/flitz_semgrep_private_wheel_body_parent.py")
INVENTORY_FILE = Path("/home/runner/work/FlitzZip/FlitzZip/tools/flitz_semgrep_private_wheel_inventory.py")
INVENTORY_PIN = (31884, "f02233b6c03f007f3fa0f30bec01d26f7ed1e2a2570aa62fc12b8f818d7683db")
INVENTORY_STOCK_FILE = Path("/home/runner/work/FlitzZip/FlitzZip/tools/flitz_semgrep_private_wheel_stock.py")
INVENTORY_STOCK_PIN = (11932, "c58e06c1f4af71914a7b3c27bde94b6c5ed5d27ec1626aec8d958de280ab0211")
STRUCT_FILE = Path("/usr/lib/python3.14/struct.py")
STRUCT_PIN = (285, "50c14e55f94957804c1e45e975fedbe8e86f7e1dbb745b150370ff681155370a")
LIBZ_PIN = (121272, "da78d3cbf7c96c9a8d2f6428c9e3e499488cb921673353a699478d12dea75e44")
STAGE = re.compile(r"flitz-private-wheel-body-source-[A-Za-z0-9]{8}")
READ = os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW
DIRECTORY = READ | os.O_DIRECTORY
ENV = {
    "PATH": "/usr/bin:/bin",
    "HOME": "/nonexistent",
    "TMPDIR": "/nonexistent",
    "LANG": "C.UTF-8",
    "LC_ALL": "C.UTF-8",
}
PREFIX = b"FLITZ_PRIVATE_WHEEL_BODY "
OUT_CAP = 8192
ERR_CAP = 4096
WALL_SECONDS = 1110
RETIRE_SECONDS = 5
WAIT_FLAGS = os.WEXITED | os.WNOHANG | os.WNOWAIT


class Hold(ValueError):
    """Fixed refusal; never carry caller text."""


class CloseHold(Hold):
    """Sticky unknown local close."""


class DirectUnknown(Hold):
    """Sticky unknown direct-child relationship or retirement."""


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


def closed(fd):
    try:
        fcntl.fcntl(fd, fcntl.F_GETFD)
    except OSError as error:
        return error.errno == errno.EBADF
    return False


def close_fd(fd):
    try:
        os.close(fd)
        return closed(fd)
    except OSError:
        return False


def close_pipe(stream):
    try:
        fd = stream.fileno()
        stream.close()
        return closed(fd)
    except (OSError, ValueError):
        return False


def enumerate_fds(cap):
    names = []
    with os.scandir("/proc/self/fd") as rows:
        for row in rows:
            need(len(names) < cap and re.fullmatch(r"0|[1-9][0-9]{0,2}", row.name))
            names.append(int(row.name))
    need(len(names) == len(set(names)))
    result = {}
    vanished = 0
    for fd in names:
        try:
            flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        except OSError as error:
            need(error.errno == errno.EBADF and fd >= 3)
            vanished += 1
        else:
            result[fd] = flags, mark(os.fstat(fd))
    need(vanished <= 1 and {0, 1, 2} <= result.keys())
    return result


def retire_inherited():
    rows = enumerate_fds(32)
    extra = {fd: value for fd, value in rows.items() if fd >= 3}
    counts = {"FIFO": 0, "REG": 0}
    for flags, stamp in extra.values():
        need(flags == 0)
        kind = stat.S_IFMT(stamp[2])
        need(kind in (stat.S_IFIFO, stat.S_IFREG))
        counts["FIFO" if kind == stat.S_IFIFO else "REG"] += 1
    need(not extra or counts in ({"FIFO": 2, "REG": 0}, {"FIFO": 2, "REG": 1}))
    need(enumerate_fds(32) == rows)
    for fd, (flags, stamp) in sorted(extra.items(), reverse=True):
        need(fcntl.fcntl(fd, fcntl.F_GETFD) == flags and mark(os.fstat(fd)) == stamp)
        if not close_fd(fd):
            raise CloseHold()
    need(set(enumerate_fds(4)) == {0, 1, 2})
    return counts


def startup():
    need(
        len(sys.argv) == 5
        and sys.argv[0] == "-"
        and Path.cwd() == Path("/")
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and sys.implementation.name == "cpython"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.ignore_environment
        and sys.flags.dont_write_bytecode
        and sys.flags.optimize == 0
        and sys.executable == str(PYTHON)
        and os.readlink("/proc/self/exe") == str(PYTHON)
        and dict(os.environ) == ENV
        and os.getuid() == os.geteuid()
        and os.getuid() != 0
        and os.getgid() == os.getegid()
        and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL
        and hasattr(os, "P_PIDFD")
        and hasattr(os, "pidfd_open")
        and hasattr(signal, "pidfd_send_signal")
    )
    need(sys.path == ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"])
    with Path("/proc/self/status").open("rb") as stream:
        raw = stream.read(16385)
    need(len(raw) <= 16384 and re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"])
    for name in (b"CapInh", b"CapPrm", b"CapEff", b"CapAmb"):
        need(re.findall(rb"^" + name + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16])
    with os.scandir("/proc/self/task") as rows:
        names = []
        for row in rows:
            need(len(names) < 1)
            names.append(row.name)
        need(names == [str(os.getpid())])
    path = fixed_stage(sys.argv[1], STAGE)
    mirror = fixed_stage(sys.argv[2], MIRROR_STAGE)
    q_stage = fixed_stage(sys.argv[3], Q_STAGE)
    q_marks = q_stage_marks(sys.argv[4])
    need(len({path, mirror, q_stage, BASE / ACTIVE_DIR}) == 4)
    return path, mirror, q_stage, q_marks


def chain(path, owner_allowed):
    result = []
    uidgid = (os.getuid(), os.getgid())
    for item in reversed((path, *path.parents)):
        st = item.lstat()
        need(
            stat.S_ISDIR(st.st_mode)
            and not st.st_mode & 0o7022
            and st.st_nlink >= 1
            and (st.st_uid, st.st_gid) in (((0, 0), uidgid) if owner_allowed else ((0, 0),))
            and item.resolve(strict=True) == item
            and os.access(item, os.X_OK, effective_ids=True)
            and (owner_allowed or not os.access(item, os.W_OK, effective_ids=True))
        )
        result.append((item, mark(st)[:5]))
    return tuple(result)


TRACKED_DIAGNOSTIC_STAGES = frozenset(
    {
        "NOT_ENTERED",
        "WITNESS",
        "ROLE_SHAPE",
        "ROLE_FIELDS",
        "CHILD_PIN",
        "CHAIN",
        "NAMED_STAT",
        "FILE_POLICY",
        "OWNER_ACQUIRE",
        "READ_MARK",
        "READ_BODY",
        "READ_EOF",
        "READ_STRONG",
        "REPEAT_NAME",
        "REPEAT_BODY",
        "WITNESS_MARK",
        "WITNESS_NATIVE",
        "CHILD_BODY",
        "LOADER_MODULE",
        "LOADER_TYPE",
        "LOADER_VERIFIED",
        "LOADER_NAME",
        "LOADER_PIN",
        "LOADER_BODY",
        "REPEAT_ROSTER",
        "REPEAT_CHILD",
        "COMPLETE",
    }
)


def tracked_stage(diagnostic, stage, ordinal=None):
    if diagnostic is not None:
        need(type(diagnostic) is dict and set(diagnostic) == {"ordinal", "stage"})
        need(stage in TRACKED_DIAGNOSTIC_STAGES)
        if ordinal is not None:
            need(type(ordinal) is int and ordinal in (-1, 0, 1))
            diagnostic["ordinal"] = ordinal
        diagnostic["stage"] = stage
    return True


def read_exact_fd(fd, stamp, pin, deadline, diagnostic=None):
    tracked_stage(diagnostic, "READ_MARK")
    need(mark(os.fstat(fd)) == stamp and stamp[6] == pin[0])
    body = bytearray()
    tracked_stage(diagnostic, "READ_BODY")
    while len(body) < stamp[6]:
        need(time.monotonic() < deadline)
        block = os.pread(fd, min(65536, stamp[6] - len(body)), len(body))
        need(type(block) is bytes and 0 < len(block) <= stamp[6] - len(body))
        body.extend(block)
    tracked_stage(diagnostic, "READ_EOF")
    need(os.pread(fd, 1, len(body)) == b"" and mark(os.fstat(fd)) == stamp)
    tracked_stage(diagnostic, "READ_STRONG")
    need(hashlib.sha256(body).hexdigest() == pin[1])
    return bytes(body)


def stock_python(deadline):
    parents = chain(PYTHON.parent, False)
    stamp = mark(PYTHON.lstat())
    need(
        stat.S_ISREG(stamp[2])
        and stamp[3:5] == (0, 0)
        and stamp[5] == 1
        and not stamp[2] & 0o7022
        and stamp[2] & 0o111
        and not os.access(PYTHON, os.W_OK, effective_ids=True)
        and PYTHON.resolve(strict=True) == PYTHON
        and stamp[6] == PYTHON_PIN[0]
    )
    fd = os.open(PYTHON, READ)
    try:
        need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
        read_exact_fd(fd, stamp, PYTHON_PIN, deadline)
        need(mark(PYTHON.lstat()) == stamp and chain(PYTHON.parent, False) == parents)
    finally:
        if not close_fd(fd):
            raise CloseHold()
    return parents, stamp


class InventoryHold(Hold):
    """Finite inert inventory refusal; no raw supplier path."""


def owner_take(owned, slot, path, flags, **options):
    need(type(slot) is int and 0 <= slot < len(owned) and owned[slot] is None)
    try:
        fd = os.open(path, flags, **options)
    except OSError:
        raise
    except BaseException:
        raise CloseHold() from None
    if type(fd) is not int or fd < 3 or fd in owned:
        raise CloseHold()
    owned[slot] = fd
    need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC and not os.get_inheritable(fd))
    return fd


def inventory_file(owned, slot, path, pin, stock, deadline, diagnostic=None):
    tracked_stage(diagnostic, "CHAIN")
    parents = chain(path.parent, not stock)
    tracked_stage(diagnostic, "NAMED_STAT")
    stamp = mark(path.lstat())
    tracked_stage(diagnostic, "FILE_POLICY")
    need(
        path.resolve(strict=True) == path
        and stat.S_ISREG(stamp[2])
        and stamp[5] == 1
        and stamp[3:5] == ((0, 0) if stock else (os.getuid(), os.getgid()))
        and not stamp[2] & 0o7022
        and stamp[6] == pin[0]
        and (not stock or not os.access(path, os.W_OK, effective_ids=True))
    )
    tracked_stage(diagnostic, "OWNER_ACQUIRE")
    fd = owner_take(owned, slot, path, READ | os.O_NONBLOCK)
    raw = read_exact_fd(fd, stamp, pin, deadline, diagnostic)
    row = (slot, path, pin, stock, parents, stamp, raw)
    inventory_repeat_file(owned, row, deadline, diagnostic)
    return row


def inventory_repeat_file(owned, row, deadline, diagnostic=None):
    slot, path, pin, stock, parents, stamp, raw = row
    tracked_stage(diagnostic, "REPEAT_NAME")
    need(
        chain(path.parent, not stock) == parents
        and path.resolve(strict=True) == path
        and mark(path.lstat()) == mark(os.fstat(owned[slot])) == stamp
    )
    repeated = read_exact_fd(owned[slot], stamp, pin, deadline, diagnostic)
    tracked_stage(diagnostic, "REPEAT_BODY")
    need(repeated == raw)


# Exact shared first-party loader definition; no filesystem/cache fallback.
FIXED_HELD_NAMES = frozenset(
    {
        "semgrep_private_registry_replay",
        "flitz_semgrep_private_wheel_mirror",
        "flitz_semgrep_private_wheel_selection",
        "flitz_semgrep_private_pypi_transport",
        "flitz_semgrep_private_metadata_replay",
        "flitz_semgrep_private_wheel_body_direct",
        "flitz_semgrep_private_wheel_custody",
        "flitz_private_inert_wheel_stock",
        "flitz_private_inert_wheel_inventory",
        "flitz_private_wheel_body_parent",
    }
)


class HeldSourceError(ValueError):
    """Fixed refusal, never raw source or an arbitrary path."""


def held_need(ok):
    if not ok:
        raise HeldSourceError("HELD_SOURCE")


class ExactHeldSourceLoader(importlib.machinery.SourceFileLoader):
    """Use only the caller's separately verified immutable first-party bytes."""

    def __init__(self, name, raw, expected):
        held_need(type(name) is str and name in FIXED_HELD_NAMES)
        held_need(
            type(raw) is bytes and 0 < len(raw) <= 262144 and raw.isascii() and raw.endswith(b"\n") and b"\r" not in raw
        )
        held_need(
            type(expected) is tuple
            and len(expected) == 2
            and type(expected[0]) is int
            and expected[0] == len(raw)
            and type(expected[1]) is str
            and hashlib.sha256(raw).hexdigest() == expected[1]
        )
        super().__init__(name, "<flitz-held-" + name + ">")
        self.raw = raw
        self.expected = expected
        self.requests = 0
        self.failed = False

    def demand(self, ok):
        if self.failed or not ok:
            self.failed = True
            raise HeldSourceError("HELD_SOURCE")

    def get_filename(self, fullname):
        self.demand(type(fullname) is str and fullname == self.name)
        return self.path

    def path_stats(self, path):
        # CPython SourceLoader.get_code catches this exact OSError. It leaves
        # source_mtime unset and does not read or write a bytecode cache.
        self.demand(type(path) is str and path == self.path)
        raise OSError("Fixed held source has no filesystem timestamp")

    def get_data(self, path):
        self.demand(type(path) is str and path == self.path and self.requests == 0)
        self.demand((len(self.raw), hashlib.sha256(self.raw).hexdigest()) == self.expected)
        self.requests = 1
        return self.raw

    def set_data(self, path, data, **kwargs):
        self.demand(False)

    def source_to_code(self, data, path, *, _optimize=-1):
        self.demand(
            type(path) is str
            and path == self.path
            and data is self.raw
            and self.requests == 1
            and type(_optimize) is int
            and _optimize == -1
        )
        return super().source_to_code(data, path, _optimize=_optimize)

    def get_resource_reader(self, fullname):
        self.demand(type(fullname) is str and fullname == self.name)
        return None

    def load_module(self, fullname):
        self.demand(False)

    def verified(self, module):
        spec = getattr(module, "__spec__", None)
        return (
            type(module) is types.ModuleType
            and module.__name__ == self.name
            and sys.modules.get(self.name) is module
            and type(spec) is importlib.machinery.ModuleSpec
            and spec.name == self.name
            and spec.loader is self
            and module.__loader__ is self
            and spec.origin is None
            and spec.has_location is False
            and spec.submodule_search_locations is None
            and module.__package__ == ""
            and not hasattr(module, "__file__")
            and self.requests == 1
            and self.failed is False
            and (len(self.raw), hashlib.sha256(self.raw).hexdigest()) == self.expected
        )


def load_fixed_held_source(name, raw, expected):
    # This is not a source authority. The exact fixed caller must independently
    # bind this role and digest to its trusted source before requesting import.
    held_need(type(name) is str and name in FIXED_HELD_NAMES and name not in sys.modules)
    loader = ExactHeldSourceLoader(name, raw, expected)
    module = types.ModuleType(name)
    module.__spec__ = importlib.machinery.ModuleSpec(name, loader, origin=None)
    module.__loader__ = loader
    module.__package__ = ""
    sys.modules[name] = module
    try:
        loader.exec_module(module)
        held_need(
            loader.verified(module)
            and loader.name == name
            and loader.raw is raw
            and loader.expected == expected
            and loader.path == "<flitz-held-" + name + ">"
        )
    except BaseException:
        if sys.modules.get(name) is module:
            del sys.modules[name]
        raise HeldSourceError("HELD_SOURCE") from None
    return module


def native_blob(raw):
    return hashlib.sha1(b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw, usedforsecurity=False).hexdigest()


def parent_loader_matches(row, diagnostic=None):
    tracked_stage(diagnostic, "LOADER_MODULE")
    module = sys.modules.get(__name__)
    carrier = sys.modules.get("__main__")
    loader = getattr(module, "__loader__", None)
    return (
        __name__ == "flitz_private_wheel_body_parent"
        and type(module) is types.ModuleType
        and type(carrier) is types.ModuleType
        and tracked_stage(diagnostic, "LOADER_TYPE")
        and type(loader) is getattr(carrier, "ExactHeldSourceLoader", None)
        and tracked_stage(diagnostic, "LOADER_VERIFIED")
        and loader.verified(module)
        and tracked_stage(diagnostic, "LOADER_NAME")
        and loader.name == __name__
        and tracked_stage(diagnostic, "LOADER_PIN")
        and loader.expected == row[2]
        and tracked_stage(diagnostic, "LOADER_BODY")
        and loader.raw == row[-1]
    )


def tracked_transport_sources(owned, witness, child_body, deadline, diagnostic=None):
    # Both first-party tracked roles were held, read twice, and retired by the
    # exact inline carrier before any parent definition was imported.
    tracked_stage(diagnostic, "WITNESS", -1)
    need(type(witness) is tuple and len(witness) == 2 and len(owned) == 9)
    rows = []
    for slot, path, prior in zip((7, 8), (TRACKED_CHILD_FILE, TRACKED_PARENT_FILE), witness, strict=True):
        tracked_stage(diagnostic, "ROLE_SHAPE", slot - 7)
        need(type(prior) is tuple and len(prior) == 5 and prior[0] == str(path))
        pin, native, parents, stamp = prior[1:]
        tracked_stage(diagnostic, "ROLE_FIELDS")
        need(
            type(pin) is tuple
            and len(pin) == 2
            and type(pin[0]) is int
            and 0 < pin[0] <= 262144
            and type(pin[1]) is str
            and re.fullmatch(r"[a-f0-9]{64}", pin[1])
            and type(native) is str
            and re.fullmatch(r"[a-f0-9]{40}", native)
            and type(parents) is tuple
            and type(stamp) is tuple
            and len(stamp) == 9
        )
        if slot == 7:
            tracked_stage(diagnostic, "CHILD_PIN")
            need(pin == SOURCE_PIN and native == SOURCE_NATIVE)
        row = inventory_file(owned, slot, path, pin, False, deadline, diagnostic)
        tracked_stage(diagnostic, "WITNESS_MARK")
        need(row[4] == parents and row[5] == stamp)
        tracked_stage(diagnostic, "WITNESS_NATIVE")
        need(native_blob(row[-1]) == native)
        if slot == 7:
            tracked_stage(diagnostic, "CHILD_BODY")
            need(row[-1] == child_body)
        else:
            need(parent_loader_matches(row, diagnostic))
        rows.append(row)
    result = tuple(rows)
    repeat_tracked_transport(owned, result, deadline, diagnostic)
    tracked_stage(diagnostic, "COMPLETE", -1)
    return result


def repeat_tracked_transport(owned, rows, deadline, diagnostic=None):
    tracked_stage(diagnostic, "REPEAT_ROSTER", -1)
    need(type(rows) is tuple and len(rows) == 2 and (rows[0][0], rows[1][0]) == (7, 8))
    tracked_stage(diagnostic, "REPEAT_CHILD", 0)
    need(
        rows[0][1] == TRACKED_CHILD_FILE
        and rows[1][1] == TRACKED_PARENT_FILE
        and rows[0][2] == SOURCE_PIN
        and native_blob(rows[0][-1]) == SOURCE_NATIVE
    )
    tracked_stage(diagnostic, "LOADER_MODULE", 1)
    need(parent_loader_matches(rows[1], diagnostic))
    for row in rows:
        tracked_stage(diagnostic, "REPEAT_NAME", row[0] - 7)
        inventory_repeat_file(owned, row, deadline, diagnostic)


def exact_loaded_namespace(namespace, name, raw, pin):
    module = sys.modules.get(name)
    loader = getattr(module, "__loader__", None)
    return (
        type(namespace) is dict
        and type(module) is types.ModuleType
        and module.__dict__ is namespace
        and type(loader) is ExactHeldSourceLoader
        and loader.name == name
        and loader.expected == pin
        and loader.raw == raw
        and loader.verified(module)
    )


def inventory_audit(gate):
    def hook(event, args):
        if event == "flitz.private.inventory.probe":
            need(args == ("fixed", 1) and gate["probe"] == 0)
            gate["probe"] = 1
        if not gate["active"]:
            return
        bad = event.startswith(("socket.", "http.client.", "subprocess.", "ctypes."))
        bad |= event in {
            "os.system",
            "os.exec",
            "os.posix_spawn",
            "os.fork",
            "os.forkpty",
            "os.kill",
            "os.mkdir",
            "os.rename",
            "os.remove",
            "os.rmdir",
            "os.link",
            "os.symlink",
            "os.chmod",
            "os.chown",
            "os.truncate",
        }
        if event == "open":
            bad |= (
                len(args) != 3
                or type(args[2]) is not int
                or bool(args[2] & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_APPEND | os.O_TRUNC))
            )
        if bad:
            gate["bad"] = True
            raise InventoryHold("INVENTORY_AUDIT")

    sys.addaudithook(hook)
    sys.audit("flitz.private.inventory.probe", "fixed", 1)
    need(gate["probe"] == 1 and not gate["bad"])


def prepare_inventory(owned, public, deadline):
    gate = {"active": True, "bad": False, "probe": 0}
    reason = "INVENTORY_SOURCE"
    stock = {}
    try:
        inventory_audit(gate)
        source = inventory_file(owned, 3, INVENTORY_FILE, INVENTORY_PIN, False, deadline)
        helper = inventory_file(owned, 6, INVENTORY_STOCK_FILE, INVENTORY_STOCK_PIN, False, deadline)
        # Import only the exact independently held first-party definitions,
        # never a supplier module or an arbitrary path.
        reason = "INVENTORY_STOCK"
        stock = load_fixed_held_source("flitz_private_inert_wheel_stock", helper[-1], INVENTORY_STOCK_PIN).__dict__
        reason = "INVENTORY_STRUCT_FILE"
        struct_source = inventory_file(owned, 4, STRUCT_FILE, STRUCT_PIN, True, deadline)
        reason = "INVENTORY_LIBZ_FILE"
        libz = inventory_file(owned, 5, stock["current_libz_path"](), LIBZ_PIN, True, deadline)
        reason = "INVENTORY_BINDINGS"
        bindings = stock["stock_bindings"]()
        reason = "INVENTORY_MODULE"
        namespace = load_fixed_held_source("flitz_private_inert_wheel_inventory", source[-1], INVENTORY_PIN).__dict__
        need(namespace["zlib"] is bindings[0] and namespace["struct"] is bindings[6])
        lane = namespace["FixedWheelInventory"](public)
        proof = (gate, (source, struct_source, libz, helper), bindings, namespace, lane, stock)
        repeat_inventory(owned, proof, deadline)
        gate["active"] = False
        return proof
    except (CloseHold, InventoryHold):
        raise
    except BaseException as error:
        if (
            type(error) is stock.get("StockHold")
            and len(error.args) == 1
            and error.args[0] in stock.get("STOCK_REASONS", ())
        ):
            reason = error.args[0]
        raise InventoryHold(reason) from None


def repeat_inventory(owned, proof, deadline):
    gate, rows, prior, namespace, _lane, stock = proof
    need(
        gate["probe"] == 1
        and not gate["bad"]
        and stock["current_libz_path"]() == rows[2][1]
        and exact_loaded_namespace(stock, "flitz_private_inert_wheel_stock", rows[3][-1], INVENTORY_STOCK_PIN)
        and exact_loaded_namespace(namespace, "flitz_private_inert_wheel_inventory", rows[0][-1], INVENTORY_PIN)
    )
    for row in rows:
        inventory_repeat_file(owned, row, deadline)
    current = stock["stock_bindings"]()
    need(
        len(current) == len(prior)
        and all(a is b for a, b in zip(current, prior, strict=True))
        and namespace["zlib"] is prior[0]
        and namespace["struct"] is prior[6]
    )


def extra_diagnostic(fields, ordinal, completed, failed):
    need(type(fields) is tuple and len(fields) == 3)
    central, kind, count = fields
    need(
        type(central) is bool
        and type(kind) is int
        and 0 <= kind <= 65535
        and kind not in (0x5455, 0x7875)
        and type(count) is int
        and 0 <= count <= 4092
        and type(ordinal) is int
        and 0 <= ordinal < 70
        and type(completed) is int
        and ordinal == completed
        and failed is True
    )
    if count == 0:
        size_class = "ZERO"
    elif count <= 16:
        size_class = "SMALL"
    elif count <= 256:
        size_class = "MEDIUM"
    else:
        size_class = "LARGE"
    return {
        "ordinal": ordinal,
        "header": "CENTRAL" if central else "LOCAL",
        "headerId": kind,
        "declaredExtent": count,
        "extentClass": size_class,
    }


def inspect_inventory_fd(proof, role, fd, stamp, deadline):
    gate, _rows, _bindings, namespace, lane, _stock = proof
    need(
        gate["active"] is True
        and not gate["bad"]
        and mark(os.fstat(fd)) == stamp
        and stamp[6] == role[1]
        and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
        and not os.get_inheritable(fd)
    )

    def read_at(at, count):
        need(
            type(at) is int
            and type(count) is int
            and 0 <= at <= role[1]
            and 0 < count <= 65536
            and (count <= role[1] - at or at == role[1] and count == 1)
        )
        return os.pread(fd, count, at)

    try:
        lane.observe_next(read_at, role, deadline)
    except BaseException as error:
        if type(error) is namespace["ExtraHold"]:
            try:
                need(type(error.args) is tuple and error.args == ("EXTRA_UNQUALIFIED",))
                diagnostic = extra_diagnostic(error.fields, lane.entered, len(lane.rows), lane.failed)
            except (Hold, AttributeError, TypeError):
                raise InventoryHold("INVENTORY_UNKNOWN") from None
            raise InventoryHold("EXTRA_UNQUALIFIED", diagnostic) from None
        if type(error) is namespace["Hold"] and len(error.args) == 1 and error.args[0] in _stock["INVENTORY_REASONS"]:
            raise InventoryHold(error.args[0]) from None
        raise InventoryHold("INVENTORY_UNKNOWN") from None
    need(mark(os.fstat(fd)) == stamp and not gate["bad"])


def source_stage(path, owned, deadline):
    parents = chain(BASE, True)
    base_stat = BASE.lstat()
    need((base_stat.st_uid, base_stat.st_gid) == (os.getuid(), os.getgid()))
    owner_take(owned, 0, BASE, DIRECTORY)
    need(mark(os.fstat(owned[0]))[:5] == mark(base_stat)[:5])
    owner_take(owned, 1, path.name, DIRECTORY, dir_fd=owned[0])
    stage_stamp = mark(os.fstat(owned[1]))
    need(
        stage_stamp == mark(path.lstat())
        and stat.S_IMODE(stage_stamp[2]) == 0o700
        and stage_stamp[3:5] == (os.getuid(), os.getgid())
        and stage_stamp[5] >= 1
    )
    with os.scandir(owned[1]) as rows:
        names = []
        for row in rows:
            need(len(names) < 1)
            names.append(row.name)
        need(names == [SOURCE_NAME])
    owner_take(owned, 2, SOURCE_NAME, READ, dir_fd=owned[1])
    stamp = mark(os.fstat(owned[2]))
    need(
        stat.S_ISREG(stamp[2])
        and stat.S_IMODE(stamp[2]) == 0o400
        and stamp[3:5] == (os.getuid(), os.getgid())
        and stamp[5] == 1
        and stamp == mark((path / SOURCE_NAME).lstat())
        and all(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC for fd in owned[:3])
    )
    body = read_exact_fd(owned[2], stamp, SOURCE_PIN, deadline)
    repeat_source(path, owned, parents, stage_stamp, stamp, body, deadline)
    return parents, stage_stamp, stamp, body


def repeat_source(path, owned, parents, stage_stamp, stamp, body, deadline):
    need(
        chain(BASE, True) == parents
        and mark(os.fstat(owned[0]))[:5] == mark(BASE.lstat())[:5]
        and mark(os.fstat(owned[1])) == stage_stamp == mark(path.lstat())
        and mark(os.stat(path.name, dir_fd=owned[0], follow_symlinks=False)) == stage_stamp
        and mark(os.fstat(owned[2])) == stamp == mark((path / SOURCE_NAME).lstat())
        and mark(os.stat(SOURCE_NAME, dir_fd=owned[1], follow_symlinks=False)) == stamp
    )
    with os.scandir(owned[1]) as rows:
        names = []
        for row in rows:
            need(len(names) < 1)
            names.append(row.name)
        need(names == [SOURCE_NAME])
    need(read_exact_fd(owned[2], stamp, SOURCE_PIN, deadline) == body)


def child_status(child, pidfd):
    try:
        value = os.waitid(os.P_PIDFD, pidfd, WAIT_FLAGS)
    except OSError:
        raise DirectUnknown() from None
    if value is not None and (
        value.si_pid != child.pid or value.si_code not in (os.CLD_EXITED, os.CLD_KILLED, os.CLD_DUMPED)
    ):
        raise DirectUnknown()
    return value


def reap_exact(child, value, deadline):
    if value is None or time.monotonic() >= deadline:
        raise DirectUnknown()
    expected = value.si_status if value.si_code == os.CLD_EXITED else -value.si_status
    if type(expected) is not int:
        raise DirectUnknown()
    try:
        rc = child.wait(timeout=max(0.001, deadline - time.monotonic()))
    except (OSError, subprocess.TimeoutExpired):
        raise DirectUnknown() from None
    if rc != expected:
        raise DirectUnknown()
    return rc


def await_status(child, pidfd, deadline):
    while time.monotonic() < deadline:
        status = child_status(child, pidfd)
        if status is not None:
            return status
        time.sleep(min(0.02, max(0, deadline - time.monotonic())))
    return None


def retire_direct(child, pidfd, force):
    """Known direct PIDFD only. No process group, numeric signal, or second attempt."""
    deadline = time.monotonic() + RETIRE_SECONDS
    status = child_status(child, pidfd)
    if status is None and force:
        with contextlib.suppress(ProcessLookupError):
            signal.pidfd_send_signal(pidfd, signal.SIGKILL)
    if status is None:
        status = await_status(child, pidfd, deadline)
    return reap_exact(child, status, deadline)


def direct(body, mirror, mirror_stamp):
    """One bounded child; capture is private and no candidate output is evaluated."""
    receipt = {
        "created": False,
        "retired": False,
        "dualEOF": False,
        "inputComplete": False,
        "knownClose": True,
        "cause": "NOT_ENTERED",
        "rc": None,
        "stdoutBytes": 0,
        "stderrBytes": 0,
    }
    child = None
    pidfd = None
    pipes = [None, None, None]
    out = bytearray()
    err = bytearray()
    sent = 0
    eof = set()
    known_close = True
    relationship = False
    reap_attempted = False
    deadline = time.monotonic() + WALL_SECONDS
    try:
        receipt["cause"] = "CREATE"
        child = subprocess.Popen(
            (
                str(PYTHON),
                "-I",
                "-S",
                "-B",
                "-u",
                "-",
                str(mirror),
                json.dumps(mirror_stamp[:6], separators=(",", ":"), ensure_ascii=True),
            ),
            cwd="/",
            env=ENV,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            shell=False,
            close_fds=True,
            bufsize=0,
        )
        receipt["created"] = True
        pipes[0] = child.stdin
        pipes[1] = child.stdout
        pipes[2] = child.stderr
        need(all(p is not None for p in pipes))
        pidfd = os.pidfd_open(child.pid, 0)
        need(fcntl.fcntl(pidfd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
        # A successful P_PIDFD waitid, even when returning no exited status,
        # establishes the direct-child relationship before any future signal.
        child_status(child, pidfd)
        relationship = True
        poller = select.poll()
        descriptors = {}
        for role, stream in enumerate(pipes):
            fd = stream.fileno()
            need(fd not in descriptors)
            descriptors[fd] = role
            os.set_blocking(fd, False)
            poller.register(fd, (select.POLLOUT if role == 0 else select.POLLIN) | select.POLLHUP | select.POLLERR)
        receipt["cause"] = "TRANSPORT"
        while descriptors:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                receipt["cause"] = "DEADLINE"
                break
            for fd, _event in poller.poll(max(1, min(250, int(remaining * 1000)))):
                need(fd in descriptors)
                role = descriptors[fd]
                finished = False
                if role == 0:
                    try:
                        count = os.write(fd, body[sent : sent + 65536])
                        need(type(count) is int and 0 < count <= len(body) - sent)
                        sent += count
                        finished = sent == len(body)
                    except BlockingIOError:
                        continue
                    except BrokenPipeError:
                        finished = True
                else:
                    target, cap = (out, OUT_CAP) if role == 1 else (err, ERR_CAP)
                    try:
                        data = os.read(fd, min(65536, cap + 1 - len(target)))
                    except BlockingIOError:
                        continue
                    if data:
                        target.extend(data)
                        if len(target) > cap:
                            receipt["cause"] = "OUTPUT_CAP"
                            raise Hold()
                    else:
                        eof.add(role)
                        finished = True
                if finished:
                    poller.unregister(fd)
                    del descriptors[fd]
                    stream, pipes[role] = pipes[role], None
                    known_close = close_pipe(stream) and known_close
                    need(known_close)
        receipt["inputComplete"] = sent == len(body)
        receipt["dualEOF"] = eof == {1, 2}
        status = await_status(child, pidfd, deadline)
        if status is None:
            receipt["cause"] = "DEADLINE"
        else:
            reap_attempted = True
            receipt["rc"] = reap_exact(child, status, deadline + RETIRE_SECONDS)
            receipt["retired"] = True
            if receipt["inputComplete"] and receipt["dualEOF"] and known_close:
                receipt["cause"] = "NATURAL"
    except DirectUnknown:
        relationship = False
        receipt["cause"] = "RETIRE_UNKNOWN"
    except (Hold, OSError, ValueError, subprocess.TimeoutExpired):
        if child is None:
            known_close = False
    except Exception:
        known_close = False
        receipt["cause"] = "TRANSPORT_UNKNOWN"
    finally:
        if child is not None and pidfd is not None and relationship and not receipt["retired"]:
            if reap_attempted:
                # A natural wait was already attempted. Never issue a later
                # signal/wait against an unknown direct-child retirement.
                receipt["cause"] = "RETIRE_UNKNOWN"
            else:
                reap_attempted = True
                try:
                    receipt["rc"] = retire_direct(child, pidfd, True)
                    receipt["retired"] = True
                except BaseException:
                    receipt["cause"] = "RETIRE_UNKNOWN"
        elif child is not None and not receipt["retired"]:
            receipt["cause"] = "RETIRE_UNKNOWN"
        for role in reversed(range(len(pipes))):
            stream, pipes[role] = pipes[role], None
            if stream is not None:
                known_close = close_pipe(stream) and known_close
        if pidfd is not None:
            known_close = close_fd(pidfd) and known_close
    receipt["knownClose"] = known_close
    receipt["inputComplete"] = sent == len(body)
    receipt["dualEOF"] = eof == {1, 2}
    receipt["stdoutBytes"] = len(out)
    receipt["stderrBytes"] = len(err)
    return receipt, bytes(out), bytes(err)


def strict_pairs(pairs):
    result = {}
    for key, value in pairs:
        need(type(key) is str and key not in result)
        result[key] = value
    return result


def reject_constant(_value):
    raise Hold()


def exact(row, fields):
    need(type(row) is dict and set(row) == set(fields))


STOCK_FIELDS = frozenset(
    {
        "state",
        "stock_roles",
        "stock_bytes",
        "stock_sha256",
        "stock_content_sha256",
        "python",
        "python_bytes",
        "python_sha256",
        "tags",
        "tag_sha256",
        "ca_bytes",
        "ca_sha256",
        "ca_count",
        "openssl",
        "source_and_stock_repeat",
        "known_local_close",
        "network",
        "supplier_execution",
        "successor",
    }
)
HOLD_FIELDS = frozenset(
    {
        "state",
        "phase",
        "reason",
        "ordinal",
        "network_attempted",
        "completed",
        "socket_close_known",
        "wheel_bytes",
        "custody_close_known",
        "supplier_execution",
        "successor",
    }
)
HOLD_PHASES = frozenset(
    {
        "bootstrap",
        "boundary",
        "stock-tag",
        "stock-ca",
        "stock-closure",
        "unknown",
        "body-before",
        "body-stage",
        "body-transfer",
        "body-final",
    }
)
HOLD_REASONS = frozenset(
    {
        "AUDIT",
        "AUDIT_PROBE",
        "CA_PIN",
        "CA_REPEAT",
        "CA_STORE",
        "ELF_EXTENT",
        "ELF_FD",
        "ELF_HEADER",
        "ELF_INTERP",
        "ELF_PIN",
        "ELF_RANGE",
        "ELF_READ",
        "ELF_REPEAT",
        "ELF_TABLE",
        "FD_ROSTER",
        "HOST_ABI",
        "HOST_FACTS",
        "HOST_GLIBC",
        "HOST_PLATFORM",
        "ROSTER",
        "STOCK_BOOTSTRAP",
        "STOCK_CLOSE",
        "STOCK_EOF",
        "STOCK_FILE",
        "STOCK_HOOKS",
        "STOCK_INTERPRETER",
        "STOCK_LOCATION",
        "STOCK_MAP",
        "STOCK_MODULE",
        "STOCK_OPEN",
        "STOCK_ORIGIN",
        "STOCK_PARENT",
        "STOCK_PATH",
        "STOCK_PRELOAD",
        "STOCK_PROCESS",
        "STOCK_READ",
        "STOCK_REPEAT",
        "STOCK_ROLE",
        "STOCK_ROSTER",
        "STOCK_TLS_MAP",
        "STOCK_TOTAL",
        "STOCK_UID",
        "STOCK_WALL",
        "TAG_MATH",
        "TAG_REPEAT",
        "TLS_VERSION",
        "UNEXPECTED",
    }
)
HEX = re.compile(r"[0-9a-f]{64}")
META_PREWARM_REASONS = frozenset(
    {
        "META_PRE_HOST",
        "META_PRE_CONTEXT",
        "META_PRE_ENCODE",
        "META_PRE_SSL",
        "META_PRE_DECODE",
        "META_PRE_MODULE_REMOVED",
        "META_PRE_MODULE_IDENTITY",
        "META_PRE_MODULE_ADDED_OTHER",
        "META_PRE_HTTP_SEND",
        "META_PRE_HTTP_REQUEST",
        "META_PRE_HTTP_MAKEFILE",
        "META_PRE_HTTP_STATUS",
        "META_PRE_HTTP_FRAMING",
        "META_PRE_HTTP_BODY",
        "META_PRE_HTTP_EOF",
        "META_PRE_HTTP_RESPONSE_CLOSE",
        "META_PRE_ZERO_STATE",
        "META_PRE_DIAGNOSTIC_COMPLETE",
        "META_PRE_IDNA_MISSING_0",
        "META_PRE_IDNA_TYPE_0",
        "META_PRE_IDNA_ORIGIN_BUILTIN_0",
        "META_PRE_IDNA_ORIGIN_FROZEN_0",
        "META_PRE_IDNA_ORIGIN_OTHER_0",
        "META_PRE_IDNA_CANONICAL_0",
        "META_PRE_IDNA_PARENT_0",
        "META_PRE_IDNA_MISSING_1",
        "META_PRE_IDNA_TYPE_1",
        "META_PRE_IDNA_ORIGIN_BUILTIN_1",
        "META_PRE_IDNA_ORIGIN_FROZEN_1",
        "META_PRE_IDNA_ORIGIN_OTHER_1",
        "META_PRE_IDNA_CANONICAL_1",
        "META_PRE_IDNA_PARENT_1",
        "META_PRE_IDNA_MISSING_2",
        "META_PRE_IDNA_TYPE_2",
        "META_PRE_IDNA_ORIGIN_BUILTIN_2",
        "META_PRE_IDNA_ORIGIN_FROZEN_2",
        "META_PRE_IDNA_ORIGIN_OTHER_2",
        "META_PRE_IDNA_CANONICAL_2",
        "META_PRE_IDNA_PARENT_2",
    }
)
META_EXTENSION_REASONS = frozenset(
    {
        "META_EXT_001_ADDED_IDNA",
        "META_EXT_001_ADDED_NSS",
        "META_EXT_001_ADDED_OTHER",
        "META_EXT_001_REMOVED",
        "META_EXT_001_REPLACED",
        "META_EXT_002_CONTENT",
        "META_EXT_004_MARK",
        "META_EXT_008_TOTAL",
        "META_EXT_010_PROBE",
        "META_EXT_020_MODULES_IDNA",
        "META_EXT_020_MODULES_OTHER",
        "META_EXT_040_IDENTITY",
        "META_EXT_080_HOOKS",
        "META_EXT_100_CACHE",
    }
)
META_HOLD_REASONS = frozenset(
    {
        "AUDIT",
        "META_BASE_PIN",
        "META_MODULE_ROLE",
        "META_LOCK",
        "META_PREWARM",
        "META_STOCK_EXTENSION",
        "META_SOCKET_CLOSE",
        "META_OUTPUT",
        "META_DIRECT_SCOPE",
        "META_SEQUENCE",
        "META_ROSTER",
        "META_TOTAL",
        "META_NAME",
        "META_JSON",
        "META_NODES",
        "META_SHAPE",
        "META_PROJECT",
        "META_FILES",
        "META_FILE",
        "META_DIGEST",
        "META_YANK",
        "META_WHEEL",
        "META_TAGS",
        "META_TAG_HOST",
        "META_TAG_TIE",
        "META_NO_LOCKED_WHEEL",
        "META_EXTENT",
        "META_URL",
        "TAG_HOST",
        "TAG_ORDER",
        "JSON_DEPTH",
        "JSON_SHAPE",
        "JSON_DUPLICATE",
        "JSON_CONSTANT",
        "JSON_NODES",
        "LOCK_PIN",
        "LOCK_ENCODING",
        "LOCK_HEADER",
        "LOCK_PACKAGE",
        "LOCK_HASH",
        "LOCK_HASH_ROSTER",
        "LOCK_ROSTER",
        "LOCK_RELATION",
        "TAG_ROSTER",
        "WALL",
        "RESPONSE_OWNERSHIP",
        "HTTP_STATUS",
        "HTTP_REDIRECT",
        "HTTP_CLIENT",
        "HTTP_SERVER",
        "HEADERS",
        "HEADER_CAP",
        "HEADER_DUPLICATE",
        "CONTENT_TYPE",
        "CONTENT_ENCODING",
        "FRAMING",
        "BODY_CAP",
        "BODY_EXTENT",
        "BODY_READ",
        "BODY_PIN",
        "TLS",
        "TIMEOUT",
        "HTTP",
        "IO",
        "CLOSE",
        "SEQUENCE",
        "CA",
        "TLS_CONTEXT",
        "BODY_REPEAT",
        "CA_REPEAT",
        "WHEEL_ROSTER",
        "UNEXPECTED",
    }
)
HOLD_REASONS |= META_HOLD_REASONS | META_EXTENSION_REASONS | META_PREWARM_REASONS


BODY_REASONS = frozenset(
    {
        "AUDIT",
        "BODY_STAGE_MARK",
        "BODY_STAGE_PATH",
        "BODY_STAGE_FD",
        "BODY_STAGE_DIRECTORY",
        "BODY_STAGE_REPEAT",
        "BODY_STAGE_ROSTER",
        "BODY_FILE_SCOPE",
        "BODY_CLOSE",
        "BODY_STOCK",
        "BODY_SEQUENCE",
        "BODY_RECEIPT",
        "BODY_LOCAL_REPLAY",
        "WHEEL_DIRECT_SCOPE",
        "WHEEL_CUSTODY",
        "WHEEL_CUSTODY_CLOSE",
        "REPLAY_RECEIPT_PIN",
        "REPLAY_RECEIPT_SHAPE",
        "REPLAY_ROW",
        "REPLAY_ROLE",
        "REPLAY_LOCK",
        "REPLAY_TAG_PIN",
        "REPLAY_UNIQUE",
        "REPLAY_ROSTER",
        "REPLAY_TOTALS",
        "WHEEL_ROSTER",
        "WHEEL_ROLE",
        "WHEEL_NAME",
        "WHEEL_PIN",
        "WHEEL_EXTENT",
        "CANDIDATE_WHEEL",
        "BASE_WHEEL",
        "UNCHANGED_WHEEL",
        "ROLE",
        "UNEXPECTED",
    }
)
BODY_STOCK_DIAGNOSTIC_REASONS = frozenset(
    {
        "BODY_STOCK_BASE_COUNT",
        "BODY_STOCK_BASE_BYTES",
        "BODY_STOCK_BASE_CONTENT",
        "BODY_STOCK_PYTHON_BYTES",
        "BODY_STOCK_PYTHON_DIGEST",
        "BODY_STOCK_TAG_COUNT",
        "BODY_STOCK_TAG_DIGEST",
        "BODY_STOCK_CA_BYTES",
        "BODY_STOCK_CA_DIGEST",
        "BODY_STOCK_CA_COUNTS",
        "BODY_STOCK_OPENSSL",
        "BODY_STOCK_CA_BODY",
        "BODY_STOCK_BASE_REPEAT",
        "BODY_STOCK_BASE_CLOSE",
        "BODY_STOCK_EXP_REPEAT_ROLES",
        "BODY_STOCK_EXP_REPEAT_BYTES",
        "BODY_STOCK_EXP_COUNT",
        "BODY_STOCK_EXP_BYTES",
        "BODY_STOCK_EXP_CONTENT",
        "BODY_STOCK_EXP_BASE_ROLES",
        "BODY_STOCK_EXP_EXEC_PRESENT",
        "BODY_STOCK_EXP_EXEC_PIN",
        "BODY_STOCK_EXP_IDNA",
        "BODY_STOCK_EXP_OWN_MODULES",
        "BODY_STOCK_EXP_MODULE_NAMES",
        "BODY_STOCK_EXP_MODULE_IDENTITY",
        "BODY_STOCK_EXP_HOOKS",
        "BODY_STOCK_EXP_CACHE",
        "BODY_STOCK_EXP_AUDIT",
    }
)

BODY_BASE_CLASS_LABELS = (
    "CP_BINARY",
    "STDLIB_SOURCE_ROOT",
    "STDLIB_NATIVE_ROOT",
    "OTHER_USR",
    "CA",
    "LOADER_CACHE",
    "OPENSSL_CONFIG",
)
BODY_BASE_CHECK_LABELS = (
    "BODY_STOCK_BASE_COUNT",
    "BODY_STOCK_BASE_BYTES",
    "BODY_STOCK_BASE_CONTENT",
    "BODY_STOCK_PYTHON_BYTES",
    "BODY_STOCK_PYTHON_DIGEST",
    "BODY_STOCK_TAG_COUNT",
    "BODY_STOCK_TAG_DIGEST",
    "BODY_STOCK_CA_BYTES",
    "BODY_STOCK_CA_DIGEST",
    "BODY_STOCK_CA_COUNTS",
    "BODY_STOCK_OPENSSL",
    "BODY_STOCK_CA_BODY",
    "BODY_STOCK_BASE_REPEAT",
    "BODY_STOCK_BASE_CLOSE",
)
BODY_BASE_DIAGNOSTIC_COMPLETE = "BODY_STOCK_BASE_DIAGNOSTIC_COMPLETE"
BODY_BASE_DIAGNOSTIC_SHAPE = "BODY_STOCK_BASE_DIAGNOSTIC_SHAPE"

HOLD_REASONS |= (
    BODY_REASONS | BODY_STOCK_DIAGNOSTIC_REASONS | {BODY_BASE_DIAGNOSTIC_COMPLETE, BODY_BASE_DIAGNOSTIC_SHAPE}
)

BODY_FIELDS = frozenset(
    {
        "state",
        "stock",
        "extended_stock_roles",
        "extended_stock_bytes",
        "extended_stock_content_sha256",
        "stock_repeat",
        "custody",
        "file_audit_events",
        "network_attempted",
        "socket_close_known",
        "metadata_gets",
        "local_semgrep_gets",
        "supplier_execution",
        "installer",
        "successor",
        "custody_close_known",
    }
)

LOCK_BASE = (80779, "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49")
LOCK_CANDIDATE = (80523, "583d920b16158b5932ce705317085d72d63137dd504e827f47bc4b6ee18f1435")
CHANGED = {
    "bracex": (
        "3.2.2",
        "3.4",
        "bracex-3.4-py3-none-any.whl",
        15320,
        "75f1957b8ce1f673f3d39adcf2706436a8e8a380b631fdf3f4485fe25623f86f",
    ),
    "semgrep": (
        "1.185.0+flitzzip.security1",
        "1.185.0+flitzzip.security5",
        "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl",
        286716565,
        "326b63955c896c86ff5f1eba80349c16f2cc2b71445c9bf2367c18711bb9cd4f",
    ),
    "wcmatch": (
        "8.5.2",
        "13.0.2",
        "wcmatch-13.0.2-py3-none-any.whl",
        59556,
        "e1ec0c2dd63ac766fdc8cedcc20786cb76593bdb7f6051665e756a07ef6d5cf9",
    ),
}
ACTIVE_SEMGREP = (
    "semgrep-1.185.0+flitzzip.security1-cp310.cp311.cp312.cp313.cp314."
    "py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl",
    286679378,
    "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab",
)
LOCK_NAME = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*")
LOCK_VERSION = re.compile(r"[A-Za-z0-9][A-Za-z0-9.+_]{0,127}")
WHEEL_TAG = re.compile(r"[a-z0-9_]{1,128}")
WHEEL_BUILD = re.compile(r"[0-9][A-Za-z0-9_]*")


def stock_projection(row):
    exact(row, STOCK_FIELDS)
    need(
        row["network"] is False
        and row["supplier_execution"] is False
        and row["successor"] is False
        and row["state"] == "STOCK_TAG_TLS_PREVIEW_ONLY"
        and row["python"] == "3.14.4"
        and type(row["python_bytes"]) is int
        and (row["python_bytes"], row["python_sha256"]) == PYTHON_PIN
        and row["source_and_stock_repeat"] is True
        and row["known_local_close"] is True
        and type(row["stock_roles"]) is int
        and row["stock_roles"] == 92
        and type(row["stock_bytes"]) is int
        and row["stock_bytes"] == 25101676
        and row["stock_content_sha256"] == "9afc528988e837bcc8cf567bc13936dc68811fb28a10e98f2584711a0d472560"
        and type(row["tags"]) is int
        and row["tags"] == 1350
        and row["tag_sha256"] == "19e44acea427165acc733d9000e86d3e6ad7ab377cfb165dd3fdc2b7caad53af"
        and type(row["ca_bytes"]) is int
        and row["ca_bytes"] == 167431
        and row["ca_sha256"] == "27d413297de224e5934b43bc8232649295c8987ba71679f0259de8c665790698"
        and all(
            type(row[key]) is str and HEX.fullmatch(row[key])
            for key in ("stock_sha256", "stock_content_sha256", "python_sha256", "tag_sha256", "ca_sha256")
        )
        and type(row["openssl"]) is str
        and row["openssl"] == "OpenSSL 3.5.5 27 Jan 2026"
    )
    counts = row["ca_count"]
    exact(counts, {"x509", "x509_ca", "crl"})
    need(all(type(value) is int for value in counts.values()) and counts == {"x509": 112, "x509_ca": 112, "crl": 0})


def render_lock(rows):
    out = ["--index-url https://pypi.org/simple", "--only-binary :all:", ""]
    for name in sorted(rows):
        version, hashes = rows[name]
        out.append(name + "==" + version + " \\")
        for index, digest in enumerate(hashes):
            out.append("    --hash=sha256:" + digest + (" \\" if index + 1 < len(hashes) else ""))
    return ("\n".join(out) + "\n").encode("ascii")


def parent_lock(source):
    begin = b'\nOLD_LOCK_TEXT = r"""'
    end = b'"""\nLOCK_EDITS = (\n'
    need(type(source) is bytes and source.count(begin) == 1 and source.count(end) == 1)
    raw = source.split(begin, 1)[1].split(end, 1)[0]
    need((len(raw), hashlib.sha256(raw).hexdigest()) == LOCK_BASE and raw.isascii() and raw.endswith(b"\n"))
    lines = raw.decode("ascii").splitlines()
    need(lines[:3] == ["--index-url https://pypi.org/simple", "--only-binary :all:", ""])
    rows = {}
    index = 3
    while index < len(lines):
        line = lines[index]
        need(line.endswith(" \\") and line.count("==") == 1)
        name, version = line[:-2].split("==")
        need(LOCK_NAME.fullmatch(name) and LOCK_VERSION.fullmatch(version) and name not in rows)
        index += 1
        hashes = []
        while index < len(lines):
            line = lines[index]
            suffix = line.endswith(" \\")
            value = line[:-2] if suffix else line
            need(value.startswith("    --hash=sha256:"))
            value = value.removeprefix("    --hash=sha256:")
            need(HEX.fullmatch(value))
            hashes.append(value)
            index += 1
            if not suffix:
                break
        need(hashes and not suffix and hashes == sorted(set(hashes)))
        rows[name] = (version, tuple(hashes))
    need(len(rows) == 67 and list(rows) == sorted(rows) and render_lock(rows) == raw)
    candidate = dict(rows)
    for name, (old, new, _, _, digest) in CHANGED.items():
        need(name in rows and rows[name][0] == old)
        candidate[name] = (new, (digest,))
    new = render_lock(candidate)
    need((len(new), hashlib.sha256(new).hexdigest()) == LOCK_CANDIDATE)
    need(ACTIVE_SEMGREP[2] in rows["semgrep"][1])
    return rows, candidate


def parent_tags():
    platforms = ["linux_x86_64"]
    alias = {17: "manylinux2014_x86_64", 12: "manylinux2010_x86_64", 5: "manylinux1_x86_64"}
    for minor in range(43, 4, -1):
        platforms.append("manylinux_2_" + str(minor) + "_x86_64")
        if minor in alias:
            platforms.append(alias[minor])
    generic = ["py314", "py3"] + ["py3" + str(minor) for minor in range(13, -1, -1)]
    heads = [("cp314", "cp314"), ("cp314", "abi3"), ("cp314", "none")]
    heads.extend(("cp3" + str(minor), "abi3") for minor in range(13, 1, -1))
    heads.extend((name, "none") for name in generic)
    tags = [(python, abi, platform) for python, abi in heads for platform in platforms]
    tags += [("cp314", "none", "any")] + [(name, "none", "any") for name in generic]
    raw = json.dumps(tags, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    need(
        len(tags) == len(set(tags)) == 1350
        and hashlib.sha256(raw).hexdigest() == "19e44acea427165acc733d9000e86d3e6ad7ab377cfb165dd3fdc2b7caad53af"
    )
    return frozenset(tags)


def wheel_role(name, version, filename, tags):
    need(type(filename) is str and 0 < len(filename) <= 256 and filename.isascii() and filename.endswith(".whl"))
    parts = filename[:-4].rsplit("-", 3)
    need(len(parts) == 4)
    prefix, python, abi, platform = parts
    fields = prefix.split("-")
    need(
        len(fields) in (2, 3)
        and fields[0].replace("_", "-") == name
        and fields[1] == version
        and (len(fields) == 2 or WHEEL_BUILD.fullmatch(fields[2]))
    )
    group = [value.split(".") for value in (python, abi, platform)]
    product = 1
    for values in group:
        need(0 < len(values) <= 64 and len(values) == len(set(values)) and all(WHEEL_TAG.fullmatch(v) for v in values))
        product *= len(values)
    need(product <= 512 and any((a, b, c) in tags for a in group[0] for b in group[1] for c in group[2]))


MIRROR_STAGE = re.compile(r"flitz-private-wheel-body-[A-Za-z0-9]{8}")
Q_STAGE = re.compile(r"flitz-semgrep-wcmatch-held-[A-Za-z0-9]{8}")
ACTIVE_DIR = "semgrep-distribution"
PUBLIC_LEAF = "public-wheels"
PUBLIC_BYTES = 15654236
PUBLIC_ROWS_PIN = (17091, "e2b11c922e150970e727e5b144f559439cd5bc25edaff70422aa4c791f8ad44b")
PUBLIC_ROSTER_SHA = "63a3d1934c49f5dda6239ef7f2e5c3f36e5d35a4f3eaa9636ee8b36ab6604d3e"


def bounded_names(fd, cap):
    result = set()
    with os.scandir(fd) as iterator:
        for entry in iterator:
            need(len(result) < cap and type(entry.name) is str and entry.name not in result)
            result.add(entry.name)
    return result


def same_file(fd, stamp, expected, deadline):
    need(
        type(expected) is tuple
        and len(expected) == 2
        and mark(os.fstat(fd)) == stamp
        and stamp[6] == expected[0]
        and 0 < stamp[6] <= 512 * MIB
        and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
        and not os.get_inheritable(fd)
    )
    digest = hashlib.sha256()
    offset = 0
    while offset < stamp[6]:
        need(time.monotonic() < deadline)
        want = min(65536, stamp[6] - offset)
        block = os.pread(fd, want, offset)
        need(type(block) is bytes and 0 < len(block) <= want)
        digest.update(block)
        offset += len(block)
    need(
        os.pread(fd, 1, offset) == b""
        and offset == stamp[6]
        and digest.hexdigest() == expected[1]
        and mark(os.fstat(fd)) == stamp
    )
    return expected


def fixed_stage(raw, pattern):
    need(type(raw) is str and raw.isascii() and len(raw) <= 128)
    path = Path(raw)
    need(
        str(path) == raw and path.parent == BASE and pattern.fullmatch(path.name) and path.resolve(strict=True) == path
    )
    return path


def q_stage_marks(raw):
    # Existing q prep MARK grammar is ctime,mtime; this parent's mark
    # grammar is mtime,ctime. Preserve root identity and both child full marks.
    need(type(raw) is str and raw.isascii() and len(raw) <= 1024)
    rows = json.loads(raw, object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    need(type(rows) is list and len(rows) == 3 and json.dumps(rows, separators=(",", ":"), ensure_ascii=True) == raw)
    converted = []
    for row in rows:
        need(type(row) is list and len(row) == 9 and all(type(value) is int and 0 <= value < 2**64 for value in row))
        need(stat.S_ISDIR(row[2]) and stat.S_IMODE(row[2]) == 0o700 and row[0] > 0 and row[1] > 0 and row[5] >= 2)
        converted.append(tuple(row[:7] + [row[8], row[7]]))
    need(len({row[:2] for row in converted}) == 3 and len({row[3:5] for row in converted}) == 1)
    return tuple(converted)


class BodyParentHeld:
    # Own only these additional descriptors; caller retains sole BASE/source
    # authority. No local Semgrep copy, no mirror body export or cleanup.
    def __init__(self, base_fd, mirror, q_stage, q_marks, source_owned):
        self.base_fd = base_fd
        self.source_owned = set(source_owned)
        self.mirror = mirror
        self.q_stage = q_stage
        self.owner = os.getuid(), os.getgid()
        self.owned = []
        self.ids = set()
        self.dirs = {}
        self.files = {}
        self.public_marks = {}
        self.known = True
        self.closed = False
        self.mirror_after = False
        try:
            need(base_fd in self.source_owned and len(self.source_owned) == 9)
            need(self.source_owned.isdisjoint({0, 1, 2}) and mark(os.fstat(base_fd))[:5] == mark(BASE.lstat())[:5])
            self.mirror_fd, self.mirror_before = self.directory(mirror, base_fd, True, set())
            need(self.mirror_before[5] == 2)
            need(type(q_marks) is tuple and len(q_marks) == 3 and all(mark[3:5] == self.owner for mark in q_marks))
            q_fd, q_now = self.directory(q_stage, base_fd, True, {"home", "tmp", CHANGED["semgrep"][2]})
            _, home_now = self.directory(q_stage / "home", q_fd, True, set())
            _, tmp_now = self.directory(q_stage / "tmp", q_fd, True, set())
            need(q_now[:6] == q_marks[0][:6] and home_now == q_marks[1] and tmp_now == q_marks[2])
            active_dir = BASE / ACTIVE_DIR
            active_fd, _ = self.directory(active_dir, base_fd, False, {ACTIVE_SEMGREP[0], "receipt.json"})
            self.local_file(active_dir / ACTIVE_SEMGREP[0], active_fd, ACTIVE_SEMGREP[1:], time.monotonic() + 90)
            self.local_file(q_stage / CHANGED["semgrep"][2], q_fd, CHANGED["semgrep"][3:], time.monotonic() + 90)
            need(len(self.files) == 2)
            self.repeat(time.monotonic() + 90, False, False)
        except BaseException:
            if not self.close():
                raise CloseHold() from None
            raise

    def acquire(self, name, flags, parent):
        # Reserve a nullable owner slot before the only acquisition.
        need(len(self.owned) < 12)
        slot = len(self.owned)
        self.owned.append(None)
        try:
            fd = os.open(name, flags, dir_fd=parent)
        except OSError:
            raise
        except BaseException:
            self.known = False
            raise CloseHold() from None
        try:
            if not (type(fd) is int and fd >= 3 and fd not in self.source_owned and fd not in self.owned):
                raise CloseHold()
            self.owned[slot] = fd
        except BaseException:
            self.known = False
            raise CloseHold() from None
        need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC and not os.get_inheritable(fd))
        return fd

    def bind_identity(self, stamp):
        need(tuple(stamp[:2]) not in self.ids)
        self.ids.add(tuple(stamp[:2]))

    def directory(self, path, parent, strict700, roster):
        need(path.resolve(strict=True) == path and path not in self.dirs)
        fd = self.acquire(path.name, DIRECTORY, parent)
        stamp = mark(os.fstat(fd))
        self.bind_identity(stamp)
        need(
            stat.S_ISDIR(stamp[2])
            and stamp[3:5] == self.owner
            and stamp[5] >= 2
            and stamp[0] > 0
            and stamp[1] > 0
            and not stamp[2] & 0o7022
            and (not strict700 or stat.S_IMODE(stamp[2]) == 0o700)
            and mark(path.lstat()) == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == stamp
            and bounded_names(fd, len(roster) + 1) == roster
        )
        self.dirs[path] = (fd, stamp, parent, roster)
        return fd, stamp

    def local_file(self, path, parent, wanted, deadline):
        need(path not in self.files and path.resolve(strict=True) == path)
        fd = self.acquire(path.name, READ | os.O_NONBLOCK, parent)
        stamp = mark(os.fstat(fd))
        self.bind_identity(stamp)
        need(
            stat.S_ISREG(stamp[2])
            and stamp[3:5] == self.owner
            and stamp[5] == 1
            and stamp[0] > 0
            and stamp[1] > 0
            and not stamp[2] & 0o7022
            and stamp[6] == wanted[0]
            and mark(path.lstat()) == stamp
            and mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == stamp
        )
        need(same_file(fd, stamp, wanted, deadline) == wanted)
        self.files[path] = (fd, stamp, parent, wanted)

    def fd_roster(self):
        current = enumerate_fds(32)
        need(
            all(type(fd) is int for fd in self.owned)
            and set(current) == {0, 1, 2} | self.source_owned | set(self.owned)
        )
        need(
            all(
                fd < 3 or (value[0] == fcntl.FD_CLOEXEC and not os.get_inheritable(fd)) for fd, value in current.items()
            )
        )

    def repeat(self, deadline, allow_mirror_leaf, hash_local):
        need(self.known and not self.closed and type(hash_local) is bool)
        need(mark(os.fstat(self.base_fd))[:5] == mark(BASE.lstat())[:5])
        for path, (fd, stamp, parent, roster) in self.dirs.items():
            current = mark(os.fstat(fd))
            named = mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))
            need(current == named == mark(path.lstat()) and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
            if path == self.mirror and allow_mirror_leaf and not self.mirror_after:
                need(current[:5] == stamp[:5] and current[5] == stamp[5] + 1)
                need(bounded_names(fd, 2) == {PUBLIC_LEAF})
            else:
                need(current == stamp and bounded_names(fd, len(roster) + 1) == roster)
        for path, (fd, stamp, parent, wanted) in self.files.items():
            need(mark(path.lstat()) == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == stamp)
            if hash_local:
                need(same_file(fd, stamp, wanted, deadline) == wanted)
            else:
                need(mark(os.fstat(fd)) == stamp)
            need(mark(path.lstat()) == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == stamp)
        self.fd_roster()

    def repeat_local_after_hold(self, deadline):
        # A failed/uncertain child may have a partial mirror. Do not inspect
        # its body or claim a roster. Local source pair remains independent.
        need(self.known and not self.closed)
        for path, (fd, stamp, parent, roster) in self.dirs.items():
            if path == self.mirror:
                continue
            need(
                mark(os.fstat(fd))
                == mark(path.lstat())
                == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))
                == stamp
                and bounded_names(fd, len(roster) + 1) == roster
            )
        for path, (fd, stamp, parent, wanted) in self.files.items():
            need(
                same_file(fd, stamp, wanted, deadline) == wanted
                and mark(path.lstat()) == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == stamp
            )
        self.fd_roster()

    def mirror_projection(self, public, deadline, inventory):
        need(type(public) is tuple and len(public) == 68 and sum(item[1] for item in public) == PUBLIC_BYTES)
        self.repeat(deadline, True, False)
        before = mark(os.fstat(self.mirror_fd))
        expected = {item[0] for item in public}
        leaf = self.mirror / PUBLIC_LEAF
        leaf_fd = self.acquire(PUBLIC_LEAF, DIRECTORY, self.mirror_fd)
        stamp = mark(os.fstat(leaf_fd))
        self.bind_identity(stamp)
        need(
            stat.S_ISDIR(stamp[2])
            and stat.S_IMODE(stamp[2]) == 0o700
            and stamp[3:5] == self.owner
            and stamp[5] == 2
            and stamp[0] > 0
            and stamp[1] > 0
            and stamp == mark(leaf.lstat()) == mark(os.stat(PUBLIC_LEAF, dir_fd=self.mirror_fd, follow_symlinks=False))
            and bounded_names(leaf_fd, len(expected) + 1) == expected
        )
        for name, extent, digest in public:
            fd = None
            try:
                path = leaf / name
                named = mark(os.stat(name, dir_fd=leaf_fd, follow_symlinks=False))
                need(
                    stat.S_ISREG(named[2])
                    and stat.S_IMODE(named[2]) == 0o400
                    and named[3:5] == self.owner
                    and named[5] == 1
                    and named[6] == extent
                    and named[0] > 0
                    and named[1] > 0
                    and tuple(named[:2]) not in self.ids
                    and named == mark(path.lstat())
                )
                # The local nullable FD slot is already reserved above.
                try:
                    opened = os.open(name, READ | os.O_NONBLOCK, dir_fd=leaf_fd)
                except OSError:
                    raise
                except BaseException:
                    self.known = False
                    raise CloseHold() from None
                try:
                    if not (
                        type(opened) is int
                        and opened >= 3
                        and opened not in self.source_owned
                        and opened not in self.owned
                    ):
                        raise CloseHold()
                    fd = opened
                except BaseException:
                    self.known = False
                    raise CloseHold() from None
                need(
                    same_file(fd, named, (extent, digest), deadline) == (extent, digest)
                    and named == mark(os.stat(name, dir_fd=leaf_fd, follow_symlinks=False)) == mark(path.lstat())
                )
                inspect_inventory_fd(inventory, (name, extent, digest), fd, named, deadline)
                need(named == mark(os.stat(name, dir_fd=leaf_fd, follow_symlinks=False)) == mark(path.lstat()))
                self.ids.add(tuple(named[:2]))
            finally:
                if fd is not None:
                    try:
                        retired = close_fd(fd)
                    except BaseException:
                        retired = False
                    if retired is not True:
                        self.known = False
                        raise CloseHold() from None
            need(named == mark(os.stat(name, dir_fd=leaf_fd, follow_symlinks=False)) == mark(path.lstat()))
            self.public_marks[name] = named
        need(
            set(self.public_marks) == expected
            and all(
                mark(os.stat(name, dir_fd=leaf_fd, follow_symlinks=False)) == value == mark((leaf / name).lstat())
                for name, value in self.public_marks.items()
            )
        )
        for role in (ACTIVE_SEMGREP, CHANGED["semgrep"][2:]):
            paths = [path for path in self.files if path.name == role[0]]
            need(len(paths) == 1)
            path = paths[0]
            fd, local_stamp, parent, wanted = self.files[path]
            need(
                wanted == role[1:]
                and local_stamp == mark(path.lstat()) == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False))
            )
            inspect_inventory_fd(inventory, role, fd, local_stamp, deadline)
            need(local_stamp == mark(path.lstat()) == mark(os.stat(path.name, dir_fd=parent, follow_symlinks=False)))
        need(
            bounded_names(leaf_fd, len(expected) + 1) == expected
            and mark(os.fstat(leaf_fd)) == stamp == mark(leaf.lstat())
            and mark(os.fstat(self.mirror_fd)) == before == mark(self.mirror.lstat())
        )
        # Parent retains leaf FD until sole final close; no file bodies retained.
        self.dirs[leaf] = (leaf_fd, stamp, self.mirror_fd, expected)
        self.dirs[self.mirror] = (self.mirror_fd, before, self.base_fd, {PUBLIC_LEAF})
        self.mirror_after = True
        self.repeat(deadline, False, True)
        need(
            all(
                mark(os.stat(name, dir_fd=leaf_fd, follow_symlinks=False)) == value == mark((leaf / name).lstat())
                for name, value in self.public_marks.items()
            )
        )
        try:
            receipt = inventory[4].finish()
            need(
                inventory[5]["exact_inventory_receipt"](
                    receipt, tuple(public) + (ACTIVE_SEMGREP, CHANGED["semgrep"][2:])
                )
            )
        except BaseException:
            raise InventoryHold("INVENTORY_RECEIPT") from None
        return receipt

    def final_named_repeat(self):
        need(self.closed and self.known and self.mirror_after and len(self.public_marks) == 68)
        need(mark(os.fstat(self.base_fd))[:5] == mark(BASE.lstat())[:5])
        for path, (_fd, stamp, parent, _roster) in self.dirs.items():
            need(path.resolve(strict=True) == path and mark(path.lstat()) == stamp)
            if parent == self.base_fd:
                need(mark(os.stat(path.name, dir_fd=self.base_fd, follow_symlinks=False)) == stamp)
        for path, (_fd, stamp, _parent, _wanted) in self.files.items():
            need(path.resolve(strict=True) == path and mark(path.lstat()) == stamp)
        leaf = self.mirror / PUBLIC_LEAF
        for name, value in self.public_marks.items():
            path = leaf / name
            need(path.resolve(strict=True) == path and mark(path.lstat()) == value)

    def close(self):
        if self.closed:
            return self.known
        self.closed = True
        for fd in reversed(self.owned):
            if fd is None:
                continue
            try:
                ok = close_fd(fd)
            except BaseException:
                ok = False
            self.known = ok is True and self.known
        self.owned.clear()
        return self.known


def parent_exact_rows(source):
    # Independent parse of the held child's exact immutable JSON string
    # literal block. Ruff's selected source uses three single-quoted Python
    # literals. No eval, source invocation or second metadata request.
    begin = b"\nEXACT_ROWS = (\n"
    end = b")\nBODY_ROSTER_SHA = "
    need(type(source) is bytes and source.count(begin) == 1 and source.count(end) == 1)
    section = source.split(begin, 1)[1]
    need(end in section)
    literal = section.split(end, 1)[0]
    lines = literal.splitlines(keepends=True)
    need(len(lines) == 3)
    chunks = []
    for ordinal, (line, extent) in enumerate(zip(lines, (8000, 8000, 1091), strict=True)):
        need(line.startswith(b"    '") and line.endswith(b"'\n") and line.isascii())
        chunk = line[5:-2]
        suffix = b""
        if ordinal == 2:
            need(chunk.endswith(b"\\n"))
            chunk = chunk[:-2]
            suffix = b"\n"
        need(
            len(chunk) + len(suffix) == extent
            and all(0x20 <= value <= 0x7E for value in chunk)
            and b"'" not in chunk
            and b"\\" not in chunk
        )
        chunks.append(chunk + suffix)
    raw = b"".join(chunks)
    need((len(raw), hashlib.sha256(raw).hexdigest()) == PUBLIC_ROWS_PIN)
    return raw


def parent_public_plan(source):
    raw = parent_exact_rows(source)
    rows = json.loads(raw.decode("ascii"), object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    need(
        type(rows) is list
        and len(rows) == 66
        and json.dumps(rows, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n" == raw
    )
    base, candidate = parent_lock(source)
    tags = parent_tags()
    names = [name for name in base if name != "semgrep"]
    need(len(names) == 66)
    public = []
    sizes = {}
    files, codes, metadata = set(), set(), set()
    for ordinal, (name, role) in enumerate(zip(names, rows, strict=True)):
        need(type(role) is list and len(role) == 6)
        position, name_on_disk, extent, digest, path_code, meta = role
        need(
            type(position) is int
            and position == ordinal
            and type(name_on_disk) is str
            and type(extent) is int
            and 0 < extent <= 256 * MIB
            and all(type(value) is str and HEX.fullmatch(value) for value in (digest, path_code, meta))
            and digest in base[name][1]
            and name_on_disk not in files
            and path_code not in codes
            and meta not in metadata
        )
        wheel_role(name, base[name][0], name_on_disk, tags)
        files.add(name_on_disk)
        codes.add(path_code)
        metadata.add(meta)
        sizes[name] = extent
        public.append((name_on_disk, extent, digest))
    need(len(sizes) == len(files) == len(codes) == len(metadata) == 66)
    wheel_role("semgrep", base["semgrep"][0], ACTIVE_SEMGREP[0], tags)
    for name, (_, new, name_on_disk, _extent, digest) in CHANGED.items():
        need(candidate[name] == (new, (digest,)))
        wheel_role(name, new, name_on_disk, tags)
    for name in ("bracex", "wcmatch"):
        public.append(CHANGED[name][2:])
    complete = tuple(public) + (ACTIVE_SEMGREP, CHANGED["semgrep"][2:])
    need(
        len(public) == 68
        and len(complete) == 70
        and len({role[0] for role in complete}) == len({role[2] for role in complete}) == 70
    )
    old_total = sum(sizes.values()) + ACTIVE_SEMGREP[1]
    new_total = sum(size for name, size in sizes.items() if name not in CHANGED) + sum(
        role[3] for role in CHANGED.values()
    )
    need(
        (old_total, new_total, sum(role[1] for role in public), sum(role[1] for role in complete))
        == (302258738, 302317253, PUBLIC_BYTES, 589050179)
    )
    canonical = json.dumps(public, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    need(hashlib.sha256(canonical).hexdigest() == PUBLIC_ROSTER_SHA)
    return tuple(public)


def validate_base_count_diagnostic(value, reason):
    exact(value, {"roles", "bytes", "classes", "checks"})
    roles, total = value["roles"], value["bytes"]
    rows, checks = value["classes"], value["checks"]
    need(
        type(roles) is int
        and 1 <= roles <= 256
        and type(total) is int
        and 0 < total <= 192 * 1024**2
        and type(rows) is list
        and len(rows) == len(BODY_BASE_CLASS_LABELS)
        and type(checks) is list
        and len(checks) == len(BODY_BASE_CHECK_LABELS)
        and all(type(check) is bool for check in checks)
        and type(reason) is str,
    )
    for row, label in zip(rows, BODY_BASE_CLASS_LABELS, strict=True):
        need(
            type(row) is list
            and len(row) == 3
            and type(row[0]) is str
            and row[0] == label
            and type(row[1]) is int
            and 0 <= row[1] <= roles
            and type(row[2]) is int
            and 0 <= row[2] <= total
            and (row[1] != 0 or row[2] == 0),
        )
    need(
        all(rows[i][1] == 1 and rows[i][2] > 0 for i in (0, 4, 5, 6))
        and sum(row[1] for row in rows) == roles
        and sum(row[2] for row in rows) == total
        and checks[0] is (roles == 92)
        and checks[1] is (total == 25101676)
        and checks[3] is (rows[0][2] == 7468968)
        and checks[7] is (rows[4][2] == 167431)
        and checks[12] is True
        and checks[13] is True,
    )
    first = next(
        (label for label, check in zip(BODY_BASE_CHECK_LABELS, checks, strict=True) if not check),
        BODY_BASE_DIAGNOSTIC_COMPLETE,
    )
    need(reason == first)
    return value


def child_projection(stdout, stderr, direct_result, public):
    need(
        type(public) is tuple
        and len(public) == 68
        and all(type(role) is tuple and len(role) == 3 and type(role[1]) is int and role[1] > 0 for role in public)
        and sum(role[1] for role in public) == PUBLIC_BYTES
    )
    exact(
        direct_result,
        {
            "created",
            "retired",
            "dualEOF",
            "inputComplete",
            "knownClose",
            "cause",
            "rc",
            "stdoutBytes",
            "stderrBytes",
        },
    )
    need(
        direct_result["created"] is True
        and direct_result["retired"] is True
        and direct_result["dualEOF"] is True
        and direct_result["inputComplete"] is True
        and direct_result["knownClose"] is True
        and direct_result["cause"] == "NATURAL"
        and type(direct_result["rc"]) is int
        and direct_result["rc"] == 78
        and type(direct_result["stdoutBytes"]) is int
        and type(direct_result["stderrBytes"]) is int
        and direct_result["stdoutBytes"] == len(stdout)
        and direct_result["stderrBytes"] == len(stderr) == 0
        and 0 < len(stdout) <= OUT_CAP
        and stdout.count(b"\n") == 1
        and stdout.endswith(b"\n")
        and stdout.startswith(PREFIX)
    )
    row = json.loads(
        stdout[len(PREFIX) : -1].decode("ascii"), object_pairs_hook=strict_pairs, parse_constant=reject_constant
    )
    need(type(row) is dict)
    need(
        row.get("supplier_execution") is False
        and row.get("successor") is False
        and type(row.get("network_attempted")) is bool
        and type(row.get("socket_close_known")) is bool
        and type(row.get("custody_close_known")) is bool
    )
    if direct_result["rc"] == 78:
        reason = row.get("reason")
        if reason in (*BODY_BASE_CHECK_LABELS, BODY_BASE_DIAGNOSTIC_COMPLETE):
            exact(row, HOLD_FIELDS | {"baseDiagnostic"})
            validate_base_count_diagnostic(row["baseDiagnostic"], reason)
        else:
            exact(row, HOLD_FIELDS)
        need(
            row["state"] == "HOLD"
            and row["phase"] in HOLD_PHASES
            and row["reason"] in HOLD_REASONS
            and type(row["ordinal"]) is int
            and -1 <= row["ordinal"] < 256
            and type(row["completed"]) is int
            and 0 <= row["completed"] <= 68
            and type(row["wheel_bytes"]) is int
            and row["wheel_bytes"] == sum(role[1] for role in public[: row["completed"]])
            and (row["network_attempted"] or row["completed"] == 0)
        )
        if row["reason"] in META_PREWARM_REASONS | BODY_STOCK_DIAGNOSTIC_REASONS | {
            BODY_BASE_DIAGNOSTIC_COMPLETE,
            BODY_BASE_DIAGNOSTIC_SHAPE,
        }:
            need(
                row["phase"] == "body-before"
                and row["ordinal"] == -1
                and row["completed"] == 0
                and row["network_attempted"] is False
                and row["socket_close_known"] is True
                and row["custody_close_known"] is True
            )
        if row["reason"] in META_EXTENSION_REASONS:
            need(
                row["phase"] == "body-transfer"
                and row["ordinal"] == 0
                and row["completed"] == 1
                and row["network_attempted"] is True
                and row["socket_close_known"] is True
                and row["custody_close_known"] is True
            )
        return row
    exact(row, BODY_FIELDS)
    stock_projection(row["stock"])
    need(
        row["state"] == "OBSERVED_PRIVATE_PUBLIC_WHEEL_CUSTODY_ONLY"
        and row["stock_repeat"] is True
        and row["network_attempted"] is True
        and row["socket_close_known"] is True
        and row["custody_close_known"] is True
        and type(row["extended_stock_roles"]) is int
        and type(row["extended_stock_bytes"]) is int
        and (row["extended_stock_roles"], row["extended_stock_bytes"], row["extended_stock_content_sha256"])
        == (95, 25133059, "31a4f9f60ae20728512eec85b0c17d473ac0b39124c29d5cca803f0ce041ebe1")
        and type(row["file_audit_events"]) is int
        and row["file_audit_events"] == 69
        and type(row["metadata_gets"]) is int
        and row["metadata_gets"] == 0
        and type(row["local_semgrep_gets"]) is int
        and row["local_semgrep_gets"] == 0
        and row["installer"] is False
    )
    custody = row["custody"]
    exact(
        custody,
        {
            "state",
            "count",
            "bytes",
            "roster_sha256",
            "knownLocalClose",
            "coldRepeat",
            "supplierExecution",
            "installer",
            "distribution",
            "successor",
        },
    )
    need(
        custody["state"] == "PUBLIC_WHEEL_CUSTODY_ONLY"
        and type(custody["count"]) is int
        and custody["count"] == 68
        and type(custody["bytes"]) is int
        and custody["bytes"] == PUBLIC_BYTES
        and custody["roster_sha256"] == PUBLIC_ROSTER_SHA
        and custody["knownLocalClose"] is True
        and custody["coldRepeat"] is True
        and all(custody[key] is False for key in ("supplierExecution", "installer", "distribution", "successor"))
    )
    return row


def public_custody_only(projection, transport, source_repeat, stock_repeat, known_close):
    if (
        type(projection) is not dict
        or set(projection) != BODY_FIELDS
        or type(projection.get("state")) is not str
        or projection["state"] != "OBSERVED_PRIVATE_PUBLIC_WHEEL_CUSTODY_ONLY"
        or type(transport) is not dict
        or transport.get("knownClose") is not True
        or transport.get("retired") is not True
        or transport.get("dualEOF") is not True
        or transport.get("inputComplete") is not True
        or transport.get("created") is not True
        or type(transport.get("cause")) is not str
        or transport["cause"] != "NATURAL"
        or type(transport.get("rc")) is not int
        or transport["rc"] != 0
        or source_repeat is not True
        or stock_repeat is not True
        or type(known_close) is not bool
        or projection["stock_repeat"] is not True
        or projection["network_attempted"] is not True
        or projection["socket_close_known"] is not True
        or projection["custody_close_known"] is not True
        or type(projection["metadata_gets"]) is not int
        or projection["metadata_gets"] != 0
        or type(projection["local_semgrep_gets"]) is not int
        or projection["local_semgrep_gets"] != 0
        or not all(projection[key] is False for key in ("supplier_execution", "installer", "successor"))
    ):
        return None
    custody = projection["custody"]
    if (
        type(custody) is not dict
        or set(custody)
        != {
            "state",
            "count",
            "bytes",
            "roster_sha256",
            "knownLocalClose",
            "coldRepeat",
            "supplierExecution",
            "installer",
            "distribution",
            "successor",
        }
        or type(custody["state"]) is not str
        or custody["state"] != "PUBLIC_WHEEL_CUSTODY_ONLY"
        or type(custody["count"]) is not int
        or custody["count"] != 68
        or type(custody["bytes"]) is not int
        or custody["bytes"] != PUBLIC_BYTES
        or type(custody["roster_sha256"]) is not str
        or custody["roster_sha256"] != PUBLIC_ROSTER_SHA
        or custody["knownLocalClose"] is not True
        or custody["coldRepeat"] is not True
        or not all(custody[key] is False for key in ("supplierExecution", "installer", "distribution", "successor"))
    ):
        return None
    # The complete child_projection has already admitted the exact full child
    # receipt. Retain its finite custody observation separately from inventory.
    return {
        "state": "PUBLIC_WHEEL_CUSTODY_ONLY",
        "count": custody["count"],
        "bytes": custody["bytes"],
        "knownChildClose": True,
        "knownDirectClose": True,
        "knownParentClose": known_close,
        "networkAttempted": True,
        "metadataGets": 0,
        "localSemgrepGets": 0,
        "supplierExecute": "NO",
        "installer": "NO",
        "rights": "UNASSESSED",
        "successor": "NO",
    }


def main(witness=None):
    phase = "startup"
    owned = [None] * 9
    tracked = None
    tracked_diagnostic = {"ordinal": -1, "stage": "NOT_ENTERED"}
    held = None
    inventory = None
    inventory_receipt = None
    inventory_repeat = False
    inventory_reason = None
    inventory_diagnostic = None
    transport = None
    projection = None
    source_repeat = False
    stock_repeat = False
    local_repeat = False
    mirror_repeat = False
    known_close = True
    inherited = None
    try:
        need(type(witness) is tuple and len(witness) == 2)
        path, mirror, q_stage, q_marks = startup()
        phase = "inherited-fds"
        inherited = retire_inherited()
        deadline = time.monotonic() + 30
        phase = "stock-before"
        stock = stock_python(deadline)
        phase = "source-before"
        parents, stage_stamp, stamp, body = source_stage(path, owned, deadline)
        phase = "tracked-source-before"
        tracked = tracked_transport_sources(owned, witness, body, time.monotonic() + 30, tracked_diagnostic)
        # The same exact tracked-source predicates must complete before the original plan.
        need(tracked_diagnostic == {"ordinal": -1, "stage": "COMPLETE"})
        public = parent_public_plan(body)
        phase = "inventory-preflight"
        inventory = prepare_inventory(owned, public, time.monotonic() + 30)
        phase = "held-local-pair"
        held = BodyParentHeld(owned[0], mirror, q_stage, q_marks, owned)
        phase = "direct"
        transport, stdout, stderr = direct(body, mirror, held.mirror_before)
        need(transport["retired"] is True and transport["knownClose"] is True)
        phase = "source-repeat"
        repeat_source(path, owned, parents, stage_stamp, stamp, body, time.monotonic() + 30)
        repeat_tracked_transport(owned, tracked, time.monotonic() + 30)
        source_repeat = True
        phase = "stock-repeat"
        stock_repeat = stock_python(time.monotonic() + 30) == stock
        need(stock_repeat)
        phase = "child-receipt"
        projection = child_projection(stdout, stderr, transport, public)
        inventory[0]["active"] = True
        phase = "inventory-repeat"
        repeat_inventory(owned, inventory, time.monotonic() + 30)
        if projection["state"] == "OBSERVED_PRIVATE_PUBLIC_WHEEL_CUSTODY_ONLY":
            phase = "mirror-independent-repeat"
            inventory_receipt = held.mirror_projection(public, time.monotonic() + 240, inventory)
            mirror_repeat = local_repeat = True
            phase = "inventory-final-repeat"
            repeat_inventory(owned, inventory, time.monotonic() + 30)
            repeat_tracked_transport(owned, tracked, time.monotonic() + 30)
            inventory_repeat = True
            phase = "complete"
        else:
            phase = "local-repeat-after-hold"
            held.repeat_local_after_hold(time.monotonic() + 90)
            local_repeat = True
            phase = "child-hold"
    except InventoryHold as error:
        inventory_reason = error.args[0]
        if inventory_reason == "EXTRA_UNQUALIFIED" and len(error.args) == 2:
            candidate = error.args[1]
            try:
                exact(candidate, {"ordinal", "header", "headerId", "declaredExtent", "extentClass"})
                need(type(candidate["header"]) is str and candidate["header"] in ("CENTRAL", "LOCAL"))
                lane = inventory[4]
                checked = extra_diagnostic(
                    (candidate["header"] == "CENTRAL", candidate["headerId"], candidate["declaredExtent"]),
                    lane.entered,
                    len(lane.rows),
                    lane.failed,
                )
                need(
                    type(candidate["ordinal"]) is int and type(candidate["extentClass"]) is str and checked == candidate
                )
                inventory_diagnostic = checked
            except (Hold, AttributeError, IndexError, TypeError):
                inventory_reason = "INVENTORY_UNKNOWN"
    except CloseHold:
        known_close = False
    except (Hold, OSError, ValueError, TypeError, KeyError, RecursionError, OverflowError):
        pass
    except Exception:
        known_close = False
    finally:
        if held is not None:
            try:
                local_known = held.close()
            except BaseException:
                local_known = False
            known_close = local_known is True and known_close
            if phase == "complete" and known_close:
                try:
                    held.final_named_repeat()
                except BaseException:
                    mirror_repeat = False
                    phase = "mirror-final-name-hold"
        for role in reversed(range(len(owned))):
            fd, owned[role] = owned[role], None
            if fd is not None:
                try:
                    local_known = close_fd(fd)
                except BaseException:
                    local_known = False
                known_close = local_known is True and known_close
        try:
            known_close = set(enumerate_fds(4)) == {0, 1, 2} and known_close
            if phase == "complete" and known_close:
                need(inventory is not None and tracked is not None)
                for _slot, path, _pin, stock, parents, stamp, _raw in (*inventory[1], *tracked):
                    need(chain(path.parent, not stock) == parents and mark(path.lstat()) == stamp)
        except BaseException:
            known_close = False
            inventory_repeat = False
    ok = (
        phase == "complete"
        and projection is not None
        and projection["state"] == "OBSERVED_PRIVATE_PUBLIC_WHEEL_CUSTODY_ONLY"
        and source_repeat
        and stock_repeat
        and local_repeat
        and mirror_repeat
        and known_close
        and inventory_repeat
        and inventory_receipt is not None
        and transport is not None
        and transport["knownClose"] is True
    )
    public_custody = public_custody_only(projection, transport, source_repeat, stock_repeat, known_close)
    if (
        projection is not None
        and "baseDiagnostic" in projection
        and not (phase == "child-hold" and source_repeat and stock_repeat and local_repeat and known_close)
    ):
        projection = {key: value for key, value in projection.items() if key != "baseDiagnostic"}
    if not ok and projection is not None and projection["state"] != "HOLD":
        projection = {"state": "HOLD", "reason": "PARENT_HOLD", "successor": False}
    inventory_summary = None
    if ok:
        # One exact bounded typed row per line; reconstruct aggregate digest
        # only from all 70 ordered rows and the final outer receipt.
        for row in inventory_receipt["rows"]:
            print(
                "FLITZ_PRIVATE_WHEEL_INVENTORY_ROW_R1 " + json.dumps(row, separators=(",", ":"), ensure_ascii=True),
                flush=True,
            )
        inventory_summary = {key: value for key, value in inventory_receipt.items() if key != "rows"}
    receipt = {
        "state": "OBSERVED_PRIVATE_WHEEL_BODY_AND_INERT_INVENTORY_ONLY" if ok else "HOLD",
        "phase": phase,
        "direct": transport,
        "sourceRepeat": source_repeat,
        "stockRepeat": stock_repeat,
        "knownLocalClose": known_close,
        "heldLocalPairRepeat": local_repeat,
        "independentMirrorRepeat": mirror_repeat,
        "inventoryRepeat": inventory_repeat,
        "inventory": inventory_summary,
        "inventoryReason": inventory_reason,
        "inventoryDiagnostic": inventory_diagnostic,
        "publicCustody": public_custody,
        "trackedDiagnostic": tracked_diagnostic,
        "stockScope": "PROTECTED_PARENT_CP_STRUCT_ZLIB_CHILD_EXACT_BASE_AND_EXTENDED_STOCK",
        "closeScope": "PARENT_OWNED_FDS_AND_FINAL_LOCAL_ROSTER",
        "inheritedClasses": inherited,
        "child": projection,
        "networkAuthority": "NO_NETWORK_DIAGNOSTIC_ONLY",
        "metadataGets": 0,
        "localSemgrepGets": 0,
        "supplierExecute": "NO",
        "installer": "NO",
        "rights": "UNASSESSED",
        "loaderAuthority": "UNASSESSED",
        "successor": "NO",
    }
    print(
        "FLITZ_PRIVATE_WHEEL_BODY_INVENTORY_WATCHDOG_R1 " + json.dumps(receipt, sort_keys=True, separators=(",", ":"))
    )
    return 0 if ok else 78


if __name__ == "__main__":
    raise SystemExit(main())
