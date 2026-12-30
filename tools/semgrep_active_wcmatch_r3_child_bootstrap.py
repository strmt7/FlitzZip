"""Private dormant R3 child bootstrap. Exact inherited Reader and module frame.
Future hosted stock, owner-event, immutable source/rights separately approved.
No live profile or stock authority, no actual vendor code, wheel, or activation.
"""

import builtins
import errno
import fcntl
import hashlib
import json
import os
import re
import stat
import sys
import time
import types

LIVE_CHILD_PROFILE = None
LIVE_STOCK_AUTHORITY = None
BUNDLE_CAP = 262144

NAME = "flitz-r3-pair-source"

NOEXEC = 0x8

EXEC_SEAL = 0x20

SEALS = 0x2F


class Hold(ValueError):
    pass


class OwnerUnknown(RuntimeError):
    pass


def need(ok):
    if ok is not True:
        raise Hold()


def owner(ok):
    if ok is not True:
        raise OwnerUnknown()


def strong_pin(x):
    need(type(x) is bytes)
    b = b"blob " + str(len(x)).encode("ascii") + b"\0" + x
    return (len(x), hashlib.sha256(x).hexdigest(), hashlib.sha256(b).hexdigest())


def source_role_matches(raw, expected):
    # The full source-native tuple belongs to the separately qualified checkout.
    # This private frame authenticates body bytes with its exact strong tripin.
    return any(expected is pp for _, pp in ROLES) and strong_pin(raw) == (expected[0], expected[1], expected[3])


def valid_pin(x):
    return (
        type(x) is tuple
        and len(x) == 3
        and type(x[0]) is int
        and 0 < x[0] <= BUNDLE_CAP
        and all(
            type(v) is str and re.fullmatch("[0-9a-f]{" + str(n) + "}", v) is not None
            for v, n in zip(x[1:], (64, 64), strict=True)
        )
    )


def mark(s):
    owner(type(s) is os.stat_result)
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_uid, s.st_gid, s.st_size, s.st_mtime_ns, s.st_ctime_ns)


def identity(x):
    return x[:6]


def int_zero(x):
    return type(x) is int and x == 0


def constants():
    return (
        os.MFD_CLOEXEC == 1
        and os.MFD_ALLOW_SEALING == 2
        and fcntl.F_SEAL_SEAL == 1
        and fcntl.F_SEAL_SHRINK == 2
        and fcntl.F_SEAL_GROW == 4
        and fcntl.F_SEAL_WRITE == 8
    )


def close_exact(fd, guard):
    guard()
    owner(os.close(fd) is None)
    guard()
    try:
        os.fstat(fd)
    except OSError as e:
        owner(e.errno == errno.EBADF)
        guard()
    else:
        raise OwnerUnknown()


def read_exact(fd, n, guard):
    owner(type(n) is int and 0 <= n <= BUNDLE_CAP)
    guard()
    seek = os.lseek(fd, 0, os.SEEK_SET)
    guard()
    owner(type(seek) is int and seek == 0)
    chunks = []
    left = n
    while left:
        requested = min(left, 65536)
        guard()
        b = os.read(fd, requested)
        guard()
        owner(type(b) is bytes and 0 < len(b) <= requested)
        chunks.append(b)
        left -= len(b)
    guard()
    eof = os.read(fd, 1)
    guard()
    owner(type(eof) is bytes and eof == b"")
    return b"".join(chunks)


def role(fd, uid, gid, expected_size, expected_seals, expected_inherit, guard):
    owner(type(fd) is int and 3 <= fd < 128 and type(uid) is int and type(gid) is int and uid > 0 and gid > 0)
    guard()
    a = mark(os.fstat(fd))
    guard()
    owner(stat.S_ISREG(a[2]) and a[2] & 0o111 == 0 and a[3] == 0 and a[4:6] == (uid, gid) and a[6] == expected_size)
    inherited = os.get_inheritable(fd)
    guard()
    owner(inherited is expected_inherit)
    seals = fcntl.fcntl(fd, fcntl.F_GET_SEALS)
    guard()
    owner(type(seals) is int and seals == expected_seals)
    named = os.readlink("/proc/self/fd/" + str(fd))
    guard()
    owner(named == "/memfd:" + NAME + " (deleted)")
    actual = mark(os.fstat(fd))
    guard()
    owner(actual == a)
    return a


class Reader:
    """Child copy of the exact one passed descriptor; no import or execute."""

    def __init__(self, returned):
        self.raw = returned
        self.fd = None
        self.mark = None
        self.unknown = False
        self.closed = False
        self.used = False

    def guard(self):
        owner(self.unknown is False and self.closed is False)

    def acquire(self, expected):
        owner(not self.used and not self.unknown and not self.closed)
        self.used = True
        try:
            need(valid_pin(expected) and constants())
            self.guard()
            fd = self.raw
            uid = os.getuid()
            self.guard()
            gid = os.getgid()
            self.guard()
            owner(type(fd) is int and 3 <= fd < 128)
            euid = os.geteuid()
            self.guard()
            owner(uid == euid > 0)
            egid = os.getegid()
            self.guard()
            owner(gid == egid > 0)
            before = role(fd, uid, gid, expected[0], SEALS, True, self.guard)
            self.guard()
            self.fd = fd
            self.mark = before
            changed = os.set_inheritable(fd, False)
            self.guard()
            owner(changed is None)
            owner(role(fd, uid, gid, expected[0], SEALS, False, self.guard) == before)
            self.guard()
            body = read_exact(fd, expected[0], self.guard)
            self.guard()
            owner(
                read_exact(fd, expected[0], self.guard) == body
                and strong_pin(body) == expected
                and role(fd, uid, gid, expected[0], SEALS, False, self.guard) == before
            )
            self.guard()
            close_exact(fd, self.guard)
            self.guard()
            self.closed = True
            return body
        except Exception:
            self.unknown = True
            raise OwnerUnknown() from None


ROLES = (
    (
        "semgrep_active_wcmatch_qualification",
        (
            33093,
            "d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d",
            "3461f2ee9a49ae2da09db8e966ce0b8b67192285",
            "93dc922af4485d180682b283e953d9eb045bbd50e8edb708dd15925ce1a3299f",
        ),
    ),
    (
        "semgrep_active_wcmatch_qualification_pure_tests",
        (
            27918,
            "65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db",
            "3c90597d0bfbbd86500a659903c03a230d4786d9",
            "ecce450fa0ba84f7f15fa1f2274abad048dcf34497d75b8566040d895288f475",
        ),
    ),
    (
        "semgrep_active_wcmatch_held",
        (
            10701,
            "686c1e531af29a6ca616b3311965b34c9a5632afaa57398e6212806feb14eddc",
            "604fa394130748bc5c6d60c8d6f6cee40157e1a3",
            "bcea3f87967308281e47b0576d3e3a27e03b53c561c0c544ad3a5a2caf36b9bd",
        ),
    ),
    (
        "r3_pair_owner",
        (
            35387,
            "6b09933c2a991e8ea7cf1e394bab3e665b69901a33ba4dee2a90383d96c8759b",
            "5f9577fc8bc914a3775785be89070b1f4fe19499",
            "989581e0b021465212a3c7d448b9068ca1144dcfead96419c0d43e0fa49f6c9e",
        ),
    ),
    (
        "r3_pair_direct",
        (
            21399,
            "2560f3e006868f350072976fd77b2c5ea55f7adb73b2b529f9ed7a9d309632e8",
            "cbb13223327c039c3aa680473224a7185be17604",
            "a903422d7e391167e1d7b4c7ea3cadbcd93053b0a1e7858087c4ae76cbd2e311",
        ),
    ),
    (
        "manifest",
        (
            1409,
            "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
            "f477234dc251a8e05c3f2c536105ea5e7e01dcf8",
            "0b66e294b2c94a482e8838aff4fd638a497fd3de589418a6601b91280512b8e6",
        ),
    ),
    (
        "notice",
        (
            26526,
            "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331",
            "8000a6faacf471c537530805ab29523c7732e11a",
            "4b86187ab4d45c6bb7359e47e170db9c94d9fefd1facaabced485daab15a41ec",
        ),
    ),
)

BUNDLE_PIN = (
    156479,
    "3de63013dc00cf2242dc48053d9ad4c06ce4f33936fe7c6555b7a6c0b3b665ed",
    "e96bd4cf6741b144d439a90deadd861546fa1ecf3af93fb386fd01140ddd6a17",
)

MAGIC = b"FLITZR3B1\0"

MODULE_ORDER = (
    "semgrep_active_wcmatch_qualification",
    "semgrep_active_wcmatch_qualification_pure_tests",
    "semgrep_active_wcmatch_held",
    "r3_pair_owner",
    "r3_pair_direct",
)
DIRECT_IMPORTS = {
    "semgrep_active_wcmatch_qualification": (
        ("__future__", ("annotations",), 0),
        ("base64", (), 0),
        ("csv", (), 0),
        ("hashlib", (), 0),
        ("io", (), 0),
        ("re", (), 0),
        ("struct", (), 0),
        ("zipfile", (), 0),
        ("email.parser", ("BytesParser",), 0),
        ("typing", ("BinaryIO",), 0),
    ),
    "semgrep_active_wcmatch_qualification_pure_tests": (
        ("base64", (), 0),
        ("csv", (), 0),
        ("hashlib", (), 0),
        ("io", (), 0),
        ("unittest", (), 0),
        ("zipfile", (), 0),
        ("semgrep_active_wcmatch_qualification", (), 0),
    ),
    "semgrep_active_wcmatch_held": (
        ("__future__", ("annotations",), 0),
        ("json", (), 0),
        ("os", (), 0),
        ("re", (), 0),
        ("time", (), 0),
        ("unittest", (), 0),
        ("semgrep_active_wcmatch_qualification", (), 0),
        ("semgrep_active_wcmatch_qualification_pure_tests", (), 0),
    ),
    "r3_pair_owner": (
        ("errno", (), 0),
        ("fcntl", (), 0),
        ("hashlib", (), 0),
        ("os", (), 0),
        ("re", (), 0),
        ("resource", (), 0),
        ("stat", (), 0),
        ("time", (), 0),
        ("types", (), 0),
    ),
    "r3_pair_direct": (
        ("errno", (), 0),
        ("io", (), 0),
        ("json", (), 0),
        ("os", (), 0),
        ("re", (), 0),
        ("selectors", (), 0),
        ("signal", (), 0),
        ("stat", (), 0),
        ("subprocess", (), 0),
        ("time", (), 0),
    ),
}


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


def argv_shape(argv):
    bound(type(argv) is list and len(argv) == 3 and all(type(v) is str for v in argv) and argv[0] == "-c")
    stage, raw = argv[1:]
    bound(
        re.fullmatch(r"/home/runner/work/_temp/flitz-semgrep-wcmatch-pair-[A-Za-z0-9]{8}", stage) is not None
        and re.fullmatch(r"[1-9][0-9]{0,2}", raw) is not None
    )
    fd = int(raw)
    bound(3 <= fd < 128 and str(fd) == raw)
    return stage, fd


def frame_unpack(raw):
    admit(
        type(raw) is bytes
        and 0 < len(raw) <= BUNDLE_CAP
        and strong_pin(raw) == BUNDLE_PIN
        and raw.startswith(MAGIC)
        and len(raw) > len(MAGIC)
        and raw[len(MAGIC)] == len(ROLES)
    )
    pos = len(MAGIC) + 1
    out = []
    for i, (_, pp) in enumerate(ROLES):
        admit(pos <= len(raw) - 5)
        ordinal = raw[pos]
        extent = int.from_bytes(raw[pos + 1 : pos + 5], "big")
        pos += 5
        admit(ordinal == i and extent == pp[0] and pos <= len(raw) - extent)
        body = raw[pos : pos + extent]
        pos += extent
        admit(source_role_matches(body, pp))
        out.append(body)
    admit(pos == len(raw) and len(out) == 7)
    return tuple(out)


def module_exact(m, name):
    return type(m) is types.ModuleType and type(m.__dict__) is dict and m.__name__ == name


class ClosedLoader:
    """Fixed five modules, exact bodies and closed imports from prequalified stock.
    No arbitrary import machinery or filesystem module fallback. Real stock
    identity, method/source/native closure are a separate future authority.
    """

    def __init__(self, profile, bodies):
        self.profile = profile
        self.bodies = bodies
        self.stock = None
        self.slots = []
        self.enrolled = {}
        self.started = False
        self.unknown = False
        self.result = None

    def stock_repeat(self):
        bound(
            not self.unknown
            and type(self.stock) is dict
            and type(self.profile.stock_modules) is dict
            and self.profile.stock_authority is LIVE_STOCK_AUTHORITY
            and LIVE_STOCK_AUTHORITY is not None
            and set(self.profile.stock_modules) == set(self.stock)
            and all(self.profile.stock_modules[k] is v for k, v in self.stock.items())
            and set(sys.modules) == set(self.stock) | set(self.enrolled)
            and all(sys.modules[k] is v for k, v in self.stock.items())
            and all(sys.modules[k] is v and module_exact(v, k) for k, v in self.enrolled.items())
        )

    def bind_stock(self):
        bound(
            self.started is False
            and self.stock is None
            and type(self.profile.stock_modules) is dict
            and self.profile.stock_authority is LIVE_STOCK_AUTHORITY
            and LIVE_STOCK_AUTHORITY is not None
            and all(type(k) is str and type(v) is types.ModuleType for k, v in self.profile.stock_modules.items())
            and all(k not in self.profile.stock_modules and k not in sys.modules for k in MODULE_ORDER)
        )
        stock = self.profile.stock_modules
        names = {n for rows in DIRECT_IMPORTS.values() for n, _, _ in rows if n not in MODULE_ORDER}
        bound(
            names <= set(stock)
            and set(sys.modules) == set(stock)
            and all(sys.modules[k] is v for k, v in stock.items())
        )
        self.stock = dict(stock)
        self.stock_repeat()
        self.started = True

    def importer(self, slot):
        label = slot["name"]
        m = slot["module"]
        allowed = DIRECT_IMPORTS[label]

        def closed_import(name, globals=None, locals=None, fromlist=None, level=0):
            self.stock_repeat()
            bound(
                type(name) is str
                and type(level) is int
                and level == 0
                and globals is m.__dict__
                and locals is m.__dict__
                and (fromlist is None or type(fromlist) is tuple)
            )
            parts = () if fromlist is None else fromlist
            bound(all(type(v) is str and v != "" for v in parts) and (name, parts, level) in allowed)
            if name in self.enrolled:
                value = self.enrolled[name]
                bound(MODULE_ORDER.index(name) < MODULE_ORDER.index(label))
            else:
                bound(name in self.stock)
                value = self.stock[name]
            bound(sys.modules.get(name) is value and module_exact(value, name))
            return value

        return closed_import

    def load(self):
        bound(not self.unknown and type(self.bodies) is tuple and len(self.bodies) == len(ROLES) == 7)
        try:
            self.bind_stock()
            # Compile every exact Python source body before any module execution.
            for i, name in enumerate(MODULE_ORDER):
                self.stock_repeat()
                body = self.bodies[i]
                pp = ROLES[i][1]
                bound(ROLES[i][0] == name and type(body) is bytes and source_role_matches(body, pp))
                slot = {
                    "name": name,
                    "body": body,
                    "compileEntered": True,
                    "compileReturned": False,
                    "codeRaw": None,
                    "module": None,
                    "execEntered": False,
                    "execComplete": False,
                    "importer": None,
                }
                self.slots.append(slot)
                code = compile(body, "flitz-r3-sealed:" + name, "exec", dont_inherit=True, optimize=0)
                slot["codeRaw"] = code
                slot["compileReturned"] = True
                bound(
                    type(code) is types.CodeType
                    and code.co_name == "<module>"
                    and code.co_filename == "flitz-r3-sealed:" + name
                )
            bound(
                len(self.slots) == 5
                and all(s["compileReturned"] is True and s["execEntered"] is False for s in self.slots)
            )
            for slot in self.slots:
                self.stock_repeat()
                name = slot["name"]
                bound(name not in sys.modules and name not in self.enrolled)
                m = types.ModuleType(name)
                slot["module"] = m
                bound(module_exact(m, name))
                b = dict(builtins.__dict__)
                slot["importer"] = self.importer(slot)
                b["__import__"] = slot["importer"]
                m.__dict__["__builtins__"] = b
                sys.modules[name] = m
                self.enrolled[name] = m
                self.stock_repeat()
                slot["execEntered"] = True
                exec(slot["codeRaw"], m.__dict__)
                slot["execComplete"] = True
                self.stock_repeat()
                bound(m.__dict__.get("__builtins__") is b and b.get("__import__") is slot["importer"])
            bound(tuple(self.enrolled) == MODULE_ORDER and all(s["execComplete"] is True for s in self.slots))
            self.stock_repeat()
            self.result = tuple(self.enrolled[n] for n in MODULE_ORDER)
            return self.result
        except BaseException:
            self.unknown = True
            raise BootstrapUnknown() from None

    def repeat(self):
        self.stock_repeat()
        bound(
            type(self.result) is tuple
            and len(self.result) == 5
            and all(m is self.enrolled[n] for m, n in zip(self.result, MODULE_ORDER, strict=True))
        )
        for s in self.slots:
            m = s["module"]
            b = m.__dict__.get("__builtins__")
            bound(
                s["execComplete"] is True
                and type(b) is dict
                and b.get("__import__") is s["importer"]
                and m is self.enrolled[s["name"]]
            )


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
        self.reader = None
        self.body = None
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
            if self.reader is not None and self.reader.closed is False:
                self.reader.unknown = True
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
        # When a passed descriptor could exist, even a dormant/missing profile
        # is UNKNOWN. A known no-argument dormant refusal touches no descriptor.
        if LIVE_CHILD_PROFILE is None or LIVE_STOCK_AUTHORITY is None:
            if type(argv) is list and len(argv) == 1 and type(argv[0]) is str and argv[0] == "-c":
                try:
                    self.guard()
                except BootstrapUnknown:
                    return self.reenter()
                self.terminal = 78
                return fixed_wire(False)
            self.unknown = True
            self.terminal = 79
            return fixed_wire(True)
        profile = LIVE_CHILD_PROFILE
        try:
            self.guard()
            stage, fd = argv_shape(argv)
            self.guard()
            bound(
                profile.stock_authority is LIVE_STOCK_AUTHORITY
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
            )
            # Exact actual hosted stock preflight is required independently of
            # this source. Nothing here may infer it from a Python version.
            self.guard()
            bound(
                type(profile.stock_modules) is dict
                and set(sys.modules) == set(profile.stock_modules)
                and all(sys.modules[k] is v for k, v in profile.stock_modules.items())
            )
            self.guard()
            self.reader = Reader(fd)
            self.guard()
            self.body = self.reader.acquire(BUNDLE_PIN)
            self.guard()
            bound(self.reader.closed is True and self.reader.unknown is False and strong_pin(self.body) == BUNDLE_PIN)
            self.guard()
            self.roles = frame_unpack(self.body)
            self.guard()
            self.loader = ClosedLoader(profile, self.roles)
            self.guard()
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
            bound(actor.pure_controls(self.roles[6]) == 19)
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
            self.pair = pair_class(actor, stage, self.roles[5], self.roles[6], deadline)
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
            self.terminal = rc
            return rc, wire
        except BaseException:
            self.unknown = True
            self.terminal = 79
            return fixed_wire(True)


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
