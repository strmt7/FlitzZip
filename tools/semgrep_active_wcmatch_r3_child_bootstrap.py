"""Dormant R3 static bytecode ZIP app, ordinary fixed imports only.

The parent must independently prove exact immutable first-party package bytes,
stock, isolation and direct ownership before standard Python CLI startup.
There is no runtime source-code transport or custom module loader.
"""

import errno
import fcntl
import hashlib
import importlib.machinery
import json
import os
import re
import stat
import sys
import time
import types
import zipimport

LIVE_CHILD_PROFILE = None
LIVE_STOCK_AUTHORITY = None
LIVE_PACKAGE_AUTHORITY = None
LIVE_NAMESPACE_AUTHORITY = None
PACKAGE_CAP = 1048576
DATA_CAP = 27956
MAX_READ_PASSES = 40
SEALS = 0x2F
NAMES = ("flitz-r3-static-package", "flitz-r3-static-data")
MODULE_ORDER = (
    "semgrep_active_wcmatch_qualification",
    "semgrep_active_wcmatch_qualification_pure_tests",
    "semgrep_active_wcmatch_held",
    "r3_pair_owner",
    "r3_pair_direct",
)
STOCK_REQUIRED = (
    "__future__",
    "base64",
    "csv",
    "email.parser",
    "errno",
    "fcntl",
    "hashlib",
    "io",
    "json",
    "os",
    "re",
    "resource",
    "selectors",
    "signal",
    "stat",
    "struct",
    "subprocess",
    "time",
    "types",
    "typing",
    "unittest",
    "zipfile",
)
DATA_ROLE_PINS = (
    (
        1409,
        "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
        "0b66e294b2c94a482e8838aff4fd638a497fd3de589418a6601b91280512b8e6",
    ),
    (
        26526,
        "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331",
        "4b86187ab4d45c6bb7359e47e170db9c94d9fefd1facaabced485daab15a41ec",
    ),
)
DATA_PIN = (
    27956,
    "f9c250686eea4984ca2d185d345488b0c545e1b42d499058acf508d46a12e946",
    "ec7d151f5b04ebbc9c265001197cb9227c5d80a5038bc131b026c99c87fb358e",
)
DATA_MAGIC = b"FLITZR3D1\0"


class BootstrapHold(ValueError):
    pass


class BootstrapUnknown(RuntimeError):
    pass


def admit(ok):
    if ok is not True:
        raise BootstrapHold()


def bound(ok):
    if ok is not True:
        raise BootstrapUnknown()


def strong_pin(raw):
    bound(type(raw) is bytes and len(raw) <= PACKAGE_CAP)
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return (len(raw), hashlib.sha256(raw).hexdigest(), hashlib.sha256(framed).hexdigest())


def valid_pin(value, cap):
    return (
        type(value) is tuple
        and len(value) == 3
        and type(value[0]) is int
        and 0 < value[0] <= cap
        and all(type(v) is str and re.fullmatch("[0-9a-f]{64}", v) is not None for v in value[1:])
    )


def mark(raw):
    bound(type(raw) is os.stat_result)
    return (
        raw.st_dev,
        raw.st_ino,
        raw.st_mode,
        raw.st_nlink,
        raw.st_uid,
        raw.st_gid,
        raw.st_size,
        raw.st_mtime_ns,
        raw.st_ctime_ns,
    )


def fd_value(raw):
    bound(type(raw) is str and re.fullmatch(r"[1-9][0-9]{0,2}", raw) is not None)
    value = int(raw)
    bound(3 <= value < 128 and str(value) == raw)
    return value


def argv_shape(argv):
    bound(type(argv) is list and len(argv) == 3 and all(type(v) is str for v in argv))
    package_path, stage, data_raw = argv
    prefix = "/proc/self/fd/"
    bound(package_path.startswith(prefix))
    package_fd = fd_value(package_path[len(prefix) :])
    data_fd = fd_value(data_raw)
    bound(package_fd != data_fd and package_path == prefix + str(package_fd))
    bound(re.fullmatch(r"/home/runner/work/_temp/flitz-semgrep-wcmatch-pair-[A-Za-z0-9]{8}", stage) is not None)
    return package_path, package_fd, stage, data_fd


class HeldInput:
    """One fixed sealed input role, retained until explicit known close.

    This is no ordinary-path source loader. Both arguments are inherited raw
    descriptor values from the separately authorized exact parent.
    """

    def __init__(self, value, kind, attempt_guard):
        bound(type(kind) is int and kind in (0, 1))
        self.raw = value
        self.kind = kind
        self.cap = PACKAGE_CAP if kind == 0 else DATA_CAP
        self.name = NAMES[kind]
        self.attempt_guard = attempt_guard
        self.fd = None
        self.expected = None
        self.stamp = None
        self.uid = None
        self.gid = None
        self.entered = False
        self.unknown = False
        self.closed = False
        self.passes = []
        self.marks = []
        self.body = None

    def guard(self):
        self.attempt_guard()
        bound(self.unknown is False and self.closed is False)

    def observe(self, inherit):
        self.guard()
        bound(len(self.marks) < 256 and type(inherit) is bool)
        slot = {"first": None, "inherit": None, "seals": None, "name": None, "second": None}
        self.marks.append(slot)
        slot["first"] = os.fstat(self.fd)
        self.guard()
        first = mark(slot["first"])
        bound(
            stat.S_ISREG(first[2])
            and first[2] & 0o111 == 0
            and first[3] == 0
            and first[4:6] == (self.uid, self.gid)
            and first[6] == self.expected[0]
        )
        slot["inherit"] = os.get_inheritable(self.fd)
        self.guard()
        bound(slot["inherit"] is inherit)
        slot["seals"] = fcntl.fcntl(self.fd, fcntl.F_GET_SEALS)
        self.guard()
        bound(type(slot["seals"]) is int and slot["seals"] == SEALS)
        slot["name"] = os.readlink("/proc/self/fd/" + str(self.fd))
        self.guard()
        bound(type(slot["name"]) is str and slot["name"] == "/memfd:" + self.name + " (deleted)")
        slot["second"] = os.fstat(self.fd)
        self.guard()
        bound(mark(slot["second"]) == first)
        return first

    def read_pass(self):
        self.guard()
        bound(self.stamp is not None and len(self.passes) < MAX_READ_PASSES)
        slot = {"seek": None, "calls": [], "eof": None, "body": None}
        self.passes.append(slot)
        bound(self.observe(False) == self.stamp)
        slot["seek"] = os.lseek(self.fd, 0, os.SEEK_SET)
        self.guard()
        bound(type(slot["seek"]) is int and slot["seek"] == 0)
        left = self.expected[0]
        chunks = []
        for _i in range((left + 65535) // 65536):
            requested = min(left, 65536)
            item = {"requested": requested, "raw": None}
            slot["calls"].append(item)
            self.guard()
            item["raw"] = os.read(self.fd, requested)
            self.guard()
            value = item["raw"]
            bound(type(value) is bytes and len(value) == requested)
            chunks.append(value)
            left -= requested
        bound(left == 0)
        slot["eof"] = os.read(self.fd, 1)
        self.guard()
        bound(type(slot["eof"]) is bytes and slot["eof"] == b"")
        slot["body"] = b"".join(chunks)
        bound(strong_pin(slot["body"]) == self.expected and self.observe(False) == self.stamp)
        return slot["body"]

    def acquire(self, expected):
        self.guard()
        bound(self.entered is False and self.fd is None and valid_pin(expected, self.cap))
        self.entered = True
        self.expected = expected
        try:
            bound(type(self.raw) is int and 3 <= self.raw < 128)
            self.fd = self.raw
            self.uid = os.getuid()
            self.guard()
            self.gid = os.getgid()
            self.guard()
            bound(type(self.uid) is int and type(self.gid) is int and self.uid > 0 and self.gid > 0)
            bound(os.geteuid() == self.uid and os.getegid() == self.gid)
            self.guard()
            self.stamp = self.observe(True)
            changed = os.set_inheritable(self.fd, False)
            self.guard()
            bound(changed is None and self.observe(False) == self.stamp)
            self.body = self.read_pass()
            bound(self.read_pass() == self.body)
            return self.body
        except BaseException:
            self.unknown = True
            raise BootstrapUnknown() from None

    def repeat(self):
        try:
            self.guard()
            bound(type(self.body) is bytes and self.read_pass() == self.body and self.read_pass() == self.body)
        except BaseException:
            self.unknown = True
            raise BootstrapUnknown() from None

    def retire(self):
        try:
            self.repeat()
            self.guard()
            result = os.close(self.fd)
            self.guard()
            bound(result is None)
            try:
                observed = os.fstat(self.fd)
            except OSError as fault:
                bound(type(fault.errno) is int and fault.errno == errno.EBADF)
            else:
                self.marks.append({"postCloseRaw": observed})
                raise BootstrapUnknown()
            self.guard()
            self.closed = True
        except BaseException:
            self.unknown = True
            raise BootstrapUnknown() from None


def data_unpack(raw):
    bound(type(raw) is bytes and len(raw) == DATA_CAP and strong_pin(raw) == DATA_PIN)
    bound(raw.startswith(DATA_MAGIC) and raw[len(DATA_MAGIC)] == 2)
    pos = len(DATA_MAGIC) + 1
    out = []
    for ordinal, expected in enumerate(DATA_ROLE_PINS):
        bound(pos <= len(raw) - 5 and raw[pos] == ordinal)
        extent = int.from_bytes(raw[pos + 1 : pos + 5], "big")
        pos += 5
        bound(extent == expected[0] and pos <= len(raw) - extent)
        value = raw[pos : pos + extent]
        pos += extent
        bound(strong_pin(value) == expected)
        out.append(value)
    bound(pos == len(raw) and len(out) == 2)
    return tuple(out)


def same_map(current, expected):
    return (
        type(current) is dict
        and type(expected) is dict
        and set(current) == set(expected)
        and all(current[key] is expected[key] for key in expected)
    )


def same_sequence(current, expected):
    return (
        type(current) is list
        and type(expected) is tuple
        and len(current) == len(expected)
        and all(a is b for a, b in zip(current, expected, strict=True))
    )


def stock_import_bindings():
    finder = importlib.machinery.PathFinder
    zipper = zipimport.zipimporter
    return (
        finder,
        zipper,
        importlib.machinery.ModuleSpec,
        finder.__dict__["find_spec"],
        zipper.__dict__["find_spec"],
        zipper.__dict__["get_code"],
        zipper.__dict__["get_data"],
        zipper.__dict__["get_filename"],
        zipper.__dict__["is_package"],
        zipper.create_module,
        zipper.exec_module,
    )


def same_tuple(current, expected):
    return (
        type(current) is tuple
        and type(expected) is tuple
        and len(current) == len(expected)
        and all(a is b for a, b in zip(current, expected, strict=True))
    )


def zip_origin(module, name, package_path, loader):
    bound(type(module) is types.ModuleType and type(module.__dict__) is dict)
    info = module.__dict__
    spec = info.get("__spec__")
    expected = package_path + "/" + name + ".pyc"
    bound(
        info.get("__name__") == name
        and info.get("__file__") == expected
        and type(info.get("__package__")) is str
        and info["__package__"] == ""
        and info.get("__loader__") is loader
        and type(spec) is importlib.machinery.ModuleSpec
        and spec.name == name
        and spec.loader is loader
        and spec.origin == expected
        and spec.submodule_search_locations is None
        and type(loader) is zipimport.zipimporter
        and loader.archive == package_path
        and loader.prefix == ""
    )


class StaticImports:
    """Ordinary fixed standard ZIP imports; no custom importer or source eval.

    Initial stock identity, exact startup origin and OS privilege closure are
    externally qualified before the CLI is invoked. This class has no way to
    create authority. New roles are ordinary explicit module imports only.
    """

    def __init__(self, profile, package, package_path, attempt_guard):
        self.profile = profile
        self.package = package
        self.package_path = package_path
        self.attempt_guard = attempt_guard
        self.stock = None
        self.bindings = None
        self.loader = None
        self.enrolled = {}
        self.started = False
        self.unknown = False
        self.result = None

    def guard(self):
        self.attempt_guard()
        bound(self.unknown is False)

    def preflight(self):
        self.guard()
        p = self.profile
        bound(
            self.started is False
            and self.stock is None
            and p is LIVE_CHILD_PROFILE
            and LIVE_CHILD_PROFILE is not None
            and p.stock_authority is LIVE_STOCK_AUTHORITY
            and LIVE_STOCK_AUTHORITY is not None
            and p.package_authority is LIVE_PACKAGE_AUTHORITY
            and LIVE_PACKAGE_AUTHORITY is not None
            and p.namespace_authority is LIVE_NAMESPACE_AUTHORITY
            and LIVE_NAMESPACE_AUTHORITY is not None
            and type(p.stock_modules) is dict
            and p.stock_modules is not sys.modules
            and all(type(k) is str and type(v) is types.ModuleType for k, v in p.stock_modules.items())
            and set(STOCK_REQUIRED) <= set(p.stock_modules)
            and all(k not in p.stock_modules for k in MODULE_ORDER)
            and same_map(sys.modules, p.stock_modules)
        )
        bound(
            type(p.initial_path) is tuple
            and type(sys.path) is list
            and tuple(sys.path) == p.initial_path
            and len(sys.path) > 0
            and sys.path[0] == self.package_path
            and all(type(v) is str for v in sys.path)
            and len(sys.path) == len(set(sys.path))
            and same_sequence(sys.meta_path, p.initial_meta_path)
            and same_sequence(sys.path_hooks, p.initial_path_hooks)
            and type(p.initial_path_cache) is dict
            and p.initial_path_cache is not sys.path_importer_cache
            and same_map(sys.path_importer_cache, p.initial_path_cache)
        )
        self.bindings = stock_import_bindings()
        bound(same_tuple(self.bindings, p.import_bindings))
        main = sys.modules.get("__main__")
        bound(type(main) is types.ModuleType and main.__dict__ is globals())
        self.loader = main.__dict__.get("__loader__")
        zip_origin(main, "__main__", self.package_path, self.loader)
        bound(sys.path_importer_cache.get(self.package_path) is self.loader)
        self.package.repeat()
        self.guard()
        self.stock = dict(p.stock_modules)
        # Ordinary PathFinder with the already-qualified stock zipimporter. No
        # ambient directory/file/extension, built-in or frozen fallback for
        # *new* names; exact preloaded stock remains in sys.modules.
        sys.path[:] = [self.package_path]
        sys.meta_path[:] = [importlib.machinery.PathFinder]
        sys.path_hooks[:] = [zipimport.zipimporter]
        sys.path_importer_cache.clear()
        sys.path_importer_cache[self.package_path] = self.loader
        self.started = True
        self.repeat()

    def repeat(self):
        self.guard()
        bound(
            self.started is True
            and type(self.stock) is dict
            and self.profile is LIVE_CHILD_PROFILE
            and self.profile.stock_authority is LIVE_STOCK_AUTHORITY
            and LIVE_STOCK_AUTHORITY is not None
            and self.profile.package_authority is LIVE_PACKAGE_AUTHORITY
            and LIVE_PACKAGE_AUTHORITY is not None
            and self.profile.namespace_authority is LIVE_NAMESPACE_AUTHORITY
            and LIVE_NAMESPACE_AUTHORITY is not None
            and same_map(self.profile.stock_modules, self.stock)
            and same_tuple(stock_import_bindings(), self.bindings)
            and same_tuple(self.profile.import_bindings, self.bindings)
            and type(sys.path) is list
            and sys.path == [self.package_path]
            and same_sequence(sys.meta_path, (importlib.machinery.PathFinder,))
            and same_sequence(sys.path_hooks, (zipimport.zipimporter,))
            and same_map(sys.path_importer_cache, {self.package_path: self.loader})
            and set(sys.modules) == set(self.stock) | set(self.enrolled)
            and all(sys.modules[k] is value for k, value in self.stock.items())
        )
        for name, module in self.enrolled.items():
            bound(sys.modules.get(name) is module)
            zip_origin(module, name, self.package_path, self.loader)
        self.package.repeat()
        self.guard()

    def take(self, name, module):
        self.guard()
        bound(name == MODULE_ORDER[len(self.enrolled)] and name not in self.enrolled)
        self.enrolled[name] = module
        zip_origin(module, name, self.package_path, self.loader)
        self.repeat()

    def load(self):
        try:
            self.preflight()
            import semgrep_active_wcmatch_qualification as q

            self.take(MODULE_ORDER[0], q)
            import semgrep_active_wcmatch_qualification_pure_tests as tests

            self.take(MODULE_ORDER[1], tests)
            import semgrep_active_wcmatch_held as actor

            self.take(MODULE_ORDER[2], actor)
            import r3_pair_owner as owner_module

            self.take(MODULE_ORDER[3], owner_module)
            import r3_pair_direct as direct

            self.take(MODULE_ORDER[4], direct)
            bound(tuple(self.enrolled) == MODULE_ORDER)
            self.result = (q, tests, actor, owner_module, direct)
            return self.result
        except BaseException:
            self.unknown = True
            raise BootstrapUnknown() from None


MARKER = b"FLITZ_SEMGREP_R3_PAIR_CORE "


def fixed_result(unknown):
    bound(type(unknown) is bool)
    return {
        "state": "INNER_OWNER_UNKNOWN79" if unknown else "KNOWN_HOLD78",
        "phase": "PRECHECK",
        "reason": "UNEXPECTED_OWNER" if unknown else "DATA_OR_PREOPEN_HOLD",
        "bAdmission": False,
        "ownerUnknown": unknown,
        "knownLocalClose": not unknown,
        "returnedSlots": 0,
        "knownSlots": 0,
        "receipt": None,
        "candidateExport": False,
        "supplierExecution": False,
        "install": False,
        "provider": False,
        "activation": False,
        "successor": False,
    }


def fixed_wire(unknown):
    value = fixed_result(unknown)
    return (
        79 if unknown else 78,
        MARKER
        + json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")
        + b"\n",
    )


class ChildAttempt:
    def __init__(self):
        self.entered = False
        self.unknown = False
        self.argv = None
        self.package = None
        self.data = None
        self.roles = None
        self.loader = None
        self.pair = None
        self.pair_latch = None
        self.receipt = None
        self.terminal = None

    def guard(self):
        bound(self.entered is True and self.unknown is False and self.terminal is None)

    def reenter(self):
        if self.terminal is None or self.unknown is True:
            self.unknown = True
            self.terminal = 79
            for role in (self.package, self.data):
                if role is not None and role.closed is False:
                    role.unknown = True
            if self.loader is not None:
                self.loader.unknown = True
            if self.pair_latch is not None and self.pair_latch.reason is None:
                self.pair_latch.reason = "UNEXPECTED_OWNER"
        return fixed_wire(True)

    def entry(self, argv):
        if self.entered:
            return self.reenter()
        self.entered = True
        self.argv = argv
        if (
            LIVE_CHILD_PROFILE is None
            or LIVE_STOCK_AUTHORITY is None
            or LIVE_PACKAGE_AUTHORITY is None
            or LIVE_NAMESPACE_AUTHORITY is None
        ):
            if type(argv) is list and len(argv) == 1 and type(argv[0]) is str and argv[0] == "--dormant":
                self.guard()
                self.terminal = 78
                return fixed_wire(False)
            return self.reenter()
        profile = LIVE_CHILD_PROFILE
        try:
            self.guard()
            package_path, package_fd, stage, data_fd = argv_shape(argv)
            self.guard()
            bound(
                profile.stock_authority is LIVE_STOCK_AUTHORITY
                and profile.package_authority is LIVE_PACKAGE_AUTHORITY
                and profile.namespace_authority is LIVE_NAMESPACE_AUTHORITY
                and type(profile.stage) is str
                and stage == profile.stage
                and type(profile.python_version) is tuple
                and len(profile.python_version) == 3
                and all(type(v) is int for v in profile.python_version)
                and sys.version_info[:3] == profile.python_version
                and profile.python_path == "/usr/bin/python3.14"
                and sys.executable == profile.python_path
                and sys.flags.isolated == 1
                and sys.flags.no_site == 1
                and sys.flags.dont_write_bytecode == 1
                and sys.flags.optimize == 0
                and valid_pin(profile.package_pin, PACKAGE_CAP)
                and profile.data_pin == DATA_PIN
            )
            self.guard()
            self.package = HeldInput(package_fd, 0, self.guard)
            self.data = HeldInput(data_fd, 1, self.guard)
            self.package.acquire(profile.package_pin)
            self.guard()
            self.roles = data_unpack(self.data.acquire(DATA_PIN))
            self.data.retire()
            self.guard()
            self.loader = StaticImports(profile, self.package, package_path, self.guard)
            q, tests, actor, owner_module, direct = self.loader.load()
            self.guard()
            self.loader.repeat()
            self.guard()
            bound(
                actor.__dict__.get("q") is q
                and actor.__dict__.get("tests") is tests
                and tests.__dict__.get("q") is q
                and type(owner_module.PairOwner) is type
                and type(owner_module.Latch) is type
                and type(direct.encode_child) is types.FunctionType
                and type(actor.pure_controls) is types.FunctionType
            )
            encode = direct.encode_child
            pair_class = owner_module.PairOwner
            latch_class = owner_module.Latch
            self.guard()
            bound(actor.pure_controls(self.roles[1]) == 19)
            self.guard()
            self.loader.repeat()
            self.guard()
            bound(
                direct.encode_child is encode
                and owner_module.PairOwner is pair_class
                and owner_module.Latch is latch_class
            )
            self.guard()
            deadline = time.monotonic() + 120.0
            self.guard()
            self.pair = pair_class(actor, stage, self.roles[0], self.roles[1], deadline)
            self.guard()
            bound(
                type(self.pair) is pair_class
                and type(self.pair.latch) is latch_class
                and self.pair.latch.reason is None
            )
            self.pair_latch = self.pair.latch
            self.guard()
            self.receipt = self.pair.observe()
            self.guard()
            bound(type(self.receipt) is dict and type(self.receipt.get("state")) is str)
            if self.receipt["state"] == "INNER_OWNER_UNKNOWN79":
                # Do not repeat or access any held wheel/source owner on UNKNOWN.
                self.unknown = True
                self.terminal = 79
                self.package.unknown = True
                self.loader.unknown = True
                try:
                    bound(direct.__dict__.get("encode_child") is encode)
                    rc, wire = encode(self.receipt)
                    bound(type(rc) is int and rc == 79 and type(wire) is bytes and len(wire) <= 8192)
                    return rc, wire
                except BaseException:
                    return fixed_wire(True)
            self.guard()
            self.loader.repeat()
            self.guard()
            bound(direct.__dict__.get("encode_child") is encode and owner_module.PairOwner is pair_class)
            self.guard()
            rc, wire = encode(self.receipt)
            self.guard()
            bound(type(rc) is int and rc in (0, 78) and type(wire) is bytes and len(wire) <= 8192)
            self.package.retire()
            self.guard()
            self.terminal = rc
            return rc, wire
        except BaseException:
            return self.reenter()


CHILD_ATTEMPT = ChildAttempt()


def main():
    rc, wire = CHILD_ATTEMPT.entry(sys.argv)
    try:
        count = sys.stdout.buffer.write(wire)
        bound(type(count) is int and count == len(wire) and sys.stdout.buffer.flush() is None)
    except BaseException:
        os._exit(79)
    if rc == 79:
        os._exit(79)
    raise SystemExit(rc)


if __name__ == "__main__":
    main()
