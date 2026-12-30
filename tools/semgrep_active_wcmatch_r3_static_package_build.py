"""Dormant, offline first-party static package build qualification.

Build-only sealed source descriptors, standard py_compile, two independent
known build outputs and canonical six-member pyc-only ZIP. This source is not
a runtime importer, a package installer, or a stock/profile authority.
"""

import errno
import fcntl
import hashlib
import importlib.util
import os
import py_compile
import re
import stat
import struct
import sys
import zlib

LIVE_BUILD_PROFILE = None
LIVE_BUILD_STOCK_AUTHORITY = None
LIVE_BUILD_NAMESPACE_AUTHORITY = None
LIVE_BUILD_PAIR_AUTHORITY = None
LIVE_BUILD_A_RESERVATION = None
LIVE_BUILD_B_RESERVATION = None
LIVE_BUILD_A_KNOWN_TERMINAL = None
PACKAGE_CAP = 1048576
MEMBER_CAP = 393216
SOURCE_CAP = 98304
SEALS = 0x2F
SOURCES = (
    (
        "__main__",
        "tools/semgrep_active_wcmatch_r3_child_bootstrap.py",
        (
            25168,
            "23d18cf0058820723f50e262c9f11c30fe1f71096e619b74c059a93aac2f804e",
            "9b38df1949e6ead86ec455b92e66b97fce26ce3a",
            "d289728d49dfaba5aa50dd40e7f890bcfbdbf25a19ffe7445251b2b320bc9575",
        ),
    ),
    (
        "semgrep_active_wcmatch_qualification",
        "tools/semgrep_active_wcmatch_qualification.py",
        (
            33093,
            "d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d",
            "3461f2ee9a49ae2da09db8e966ce0b8b67192285",
            "93dc922af4485d180682b283e953d9eb045bbd50e8edb708dd15925ce1a3299f",
        ),
    ),
    (
        "semgrep_active_wcmatch_qualification_pure_tests",
        "tools/semgrep_active_wcmatch_qualification_pure_tests.py",
        (
            27918,
            "65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db",
            "3c90597d0bfbbd86500a659903c03a230d4786d9",
            "ecce450fa0ba84f7f15fa1f2274abad048dcf34497d75b8566040d895288f475",
        ),
    ),
    (
        "semgrep_active_wcmatch_held",
        "tools/semgrep_active_wcmatch_r3_held.py",
        (
            10701,
            "686c1e531af29a6ca616b3311965b34c9a5632afaa57398e6212806feb14eddc",
            "604fa394130748bc5c6d60c8d6f6cee40157e1a3",
            "bcea3f87967308281e47b0576d3e3a27e03b53c561c0c544ad3a5a2caf36b9bd",
        ),
    ),
    (
        "r3_pair_owner",
        "tools/semgrep_active_wcmatch_r3_pair_owner.py",
        (
            35387,
            "6b09933c2a991e8ea7cf1e394bab3e665b69901a33ba4dee2a90383d96c8759b",
            "5f9577fc8bc914a3775785be89070b1f4fe19499",
            "989581e0b021465212a3c7d448b9068ca1144dcfead96419c0d43e0fa49f6c9e",
        ),
    ),
    (
        "r3_pair_direct",
        "tools/semgrep_active_wcmatch_r3_pair_direct.py",
        (
            21399,
            "2560f3e006868f350072976fd77b2c5ea55f7adb73b2b529f9ed7a9d309632e8",
            "cbb13223327c039c3aa680473224a7185be17604",
            "a903422d7e391167e1d7b4c7ea3cadbcd93053b0a1e7858087c4ae76cbd2e311",
        ),
    ),
)
MEMBERS = tuple(role[0] + ".pyc" for role in SOURCES)


class Hold(ValueError):
    pass


class Unknown(RuntimeError):
    pass


def need(ok):
    if ok is not True:
        raise Hold()


def owner(ok):
    if ok is not True:
        raise Unknown()


def pin(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap)
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return (len(raw), hashlib.sha256(raw).hexdigest(), hashlib.sha256(framed).hexdigest())


def source_pin(raw, row):
    expected = row[2]
    need(
        type(raw) is bytes
        and len(raw) == expected[0]
        and pin(raw, SOURCE_CAP) == (expected[0], expected[1], expected[3])
    )


def pair_admitted(profile, lane):
    # Opaque exact identities from independently qualified enclosing direct
    # build-pair owner. This source cannot create those witnesses or accept a
    # caller Boolean. B is a separate reserved empty output only after the
    # enclosing owner has qualified A's known natural result and custody.
    if LIVE_BUILD_PAIR_AUTHORITY is None or profile.pair_authority is not LIVE_BUILD_PAIR_AUTHORITY:
        return False
    if type(lane) is not str or type(profile.pair_phase) is not str:
        return False
    if lane == "A":
        return (
            profile.pair_phase == "A_RESERVED"
            and LIVE_BUILD_A_RESERVATION is not None
            and profile.lane_reservation is LIVE_BUILD_A_RESERVATION
            and profile.prior_a_terminal is None
            and LIVE_BUILD_A_KNOWN_TERMINAL is None
        )
    if lane == "B":
        return (
            profile.pair_phase == "A_KNOWN_B_RESERVED"
            and LIVE_BUILD_A_RESERVATION is not None
            and LIVE_BUILD_B_RESERVATION is not None
            and LIVE_BUILD_B_RESERVATION is not LIVE_BUILD_A_RESERVATION
            and profile.lane_reservation is LIVE_BUILD_B_RESERVATION
            and LIVE_BUILD_A_KNOWN_TERMINAL is not None
            and profile.prior_a_terminal is LIVE_BUILD_A_KNOWN_TERMINAL
        )
    return False


def pyc_body(raw, source_hash, magic):
    need(
        type(raw) is bytes
        and 16 < len(raw) <= MEMBER_CAP
        and type(magic) is bytes
        and len(magic) == 4
        and type(source_hash) is bytes
        and len(source_hash) == 8
        and raw[:4] == magic
        and raw[4:8] == b"\x03\0\0\0"
        and raw[8:16] == source_hash
    )
    # The checked-hash header is only a deterministic build witness. Source
    # may be absent from standard ZIP import at runtime. Strong artifact and
    # immutable exact source build authority, not this 8-byte hash, decide.
    return raw


def zip_stored(bodies):
    """Construct exactly the finite stored six-member byte representation."""
    need(type(bodies) is tuple and len(bodies) == len(MEMBERS) == 6)
    need(all(type(v) is bytes and 16 < len(v) <= MEMBER_CAP for v in bodies))
    names = tuple(name.encode("ascii") for name in MEMBERS)
    # Precharge exact complete archive extent before constructing or hashing.
    total = sum(30 + len(n) + len(b) + 46 + len(n) for n, b in zip(names, bodies, strict=True)) + 22
    need(total <= PACKAGE_CAP and len(set(names)) == 6)
    locals_raw = bytearray()
    central = bytearray()
    for name, body in zip(names, bodies, strict=True):
        n = len(body)
        crc = zlib.crc32(body)
        offset = len(locals_raw)
        locals_raw.extend(struct.pack("<IHHHHHIIIHH", 0x04034B50, 20, 0, 0, 0, 33, crc, n, n, len(name), 0))
        locals_raw.extend(name)
        locals_raw.extend(body)
        central.extend(
            struct.pack(
                "<IHHHHHHIIIHHHHHII",
                0x02014B50,
                788,
                20,
                0,
                0,
                0,
                33,
                crc,
                n,
                n,
                len(name),
                0,
                0,
                0,
                0,
                (stat.S_IFREG | 0o444) << 16,
                offset,
            )
        )
        central.extend(name)
    end = struct.pack("<IHHHHIIH", 0x06054B50, 0, 0, 6, 6, len(central), len(locals_raw), 0)
    out = bytes(locals_raw + central + end)
    need(len(out) == total)
    return out


def package_pair(first, second, source_hashes, magic):
    """Pure equality and format proof, never actual build or launch authority."""
    need(type(first) is tuple and type(second) is tuple and type(source_hashes) is tuple)
    need(len(first) == len(second) == len(source_hashes) == 6)
    for a, b, expected in zip(first, second, source_hashes, strict=True):
        pyc_body(a, expected, magic)
        pyc_body(b, expected, magic)
        need(a == b)
    package = zip_stored(first)
    check_package(package, first)
    return package, pin(package, PACKAGE_CAP)


def check_package(raw, bodies):
    """Exact canonical layout, no source/extension/opaque trailing members."""
    need(type(raw) is bytes and 0 < len(raw) <= PACKAGE_CAP and type(bodies) is tuple and len(bodies) == 6)
    pos = 0
    items = []
    for label, body in zip(MEMBERS, bodies, strict=True):
        name = label.encode("ascii")
        need(type(body) is bytes and 16 < len(body) <= MEMBER_CAP and pos <= len(raw) - 30)
        offset = pos
        header = struct.unpack_from("<IHHHHHIIIHH", raw, pos)
        crc = zlib.crc32(body)
        need(header == (0x04034B50, 20, 0, 0, 0, 33, crc, len(body), len(body), len(name), 0))
        pos += 30
        need(pos <= len(raw) - len(name) and raw[pos : pos + len(name)] == name)
        pos += len(name)
        need(pos <= len(raw) - len(body) and raw[pos : pos + len(body)] == body)
        pos += len(body)
        items.append((offset, name, len(body), crc))
    central_start = pos
    for offset, name, n, crc in items:
        need(pos <= len(raw) - 46)
        header = struct.unpack_from("<IHHHHHHIIIHHHHHII", raw, pos)
        need(
            header
            == (
                0x02014B50,
                788,
                20,
                0,
                0,
                0,
                33,
                crc,
                n,
                n,
                len(name),
                0,
                0,
                0,
                0,
                (stat.S_IFREG | 0o444) << 16,
                offset,
            )
        )
        pos += 46
        need(pos <= len(raw) - len(name) and raw[pos : pos + len(name)] == name)
        pos += len(name)
    need(pos == len(raw) - 22)
    need(struct.unpack_from("<IHHHHIIH", raw, pos) == (0x06054B50, 0, 0, 6, 6, pos - central_start, central_start, 0))
    need(raw == zip_stored(bodies))
    return True


def mark(raw):
    owner(type(raw) is os.stat_result)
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


class SourceOwner:
    """One fixed build-only sealed source FD, not a mutable checkout pathname."""

    def __init__(self, value, ordinal, guard):
        owner(type(ordinal) is int and 0 <= ordinal < len(SOURCES))
        self.raw = value
        self.ordinal = ordinal
        self.guard_outer = guard
        self.fd = None
        self.stamp = None
        self.source = None
        self.unknown = False
        self.closed = False
        self.entered = False
        self.marks = []
        self.reads = []

    def guard(self):
        self.guard_outer()
        owner(self.unknown is False and self.closed is False)

    def observe(self, inherit):
        self.guard()
        owner(len(self.marks) < 24)
        slot = {"stat": None, "name": None, "seals": None, "inherit": None, "repeat": None}
        self.marks.append(slot)
        slot["stat"] = os.fstat(self.fd)
        self.guard()
        m = mark(slot["stat"])
        owner(
            stat.S_ISREG(m[2])
            and m[2] & 0o111 == 0
            and m[3] == 0
            and m[4:6] == (os.getuid(), os.getgid())
            and m[6] == SOURCES[self.ordinal][2][0]
        )
        slot["name"] = os.readlink("/proc/self/fd/" + str(self.fd))
        self.guard()
        owner(slot["name"] == "/memfd:flitz-r3-build-source-" + str(self.ordinal) + " (deleted)")
        slot["seals"] = fcntl.fcntl(self.fd, fcntl.F_GET_SEALS)
        self.guard()
        owner(type(slot["seals"]) is int and slot["seals"] == SEALS)
        slot["inherit"] = os.get_inheritable(self.fd)
        self.guard()
        owner(slot["inherit"] is inherit)
        slot["repeat"] = os.fstat(self.fd)
        self.guard()
        owner(mark(slot["repeat"]) == m)
        return m

    def read_pass(self):
        self.guard()
        owner(len(self.reads) < 12 and self.observe(False) == self.stamp)
        slot = {"seek": None, "calls": [], "eof": None, "body": None}
        self.reads.append(slot)
        slot["seek"] = os.lseek(self.fd, 0, os.SEEK_SET)
        self.guard()
        owner(type(slot["seek"]) is int and slot["seek"] == 0)
        n = SOURCES[self.ordinal][2][0]
        left = n
        for _i in range((n + 65535) // 65536):
            v = {"requested": min(left, 65536), "raw": None}
            slot["calls"].append(v)
            self.guard()
            v["raw"] = os.read(self.fd, v["requested"])
            self.guard()
            owner(type(v["raw"]) is bytes and len(v["raw"]) == v["requested"])
            left -= v["requested"]
        owner(left == 0)
        slot["eof"] = os.read(self.fd, 1)
        self.guard()
        owner(type(slot["eof"]) is bytes and slot["eof"] == b"")
        slot["body"] = b"".join(v["raw"] for v in slot["calls"])
        source_pin(slot["body"], SOURCES[self.ordinal])
        owner(self.observe(False) == self.stamp)
        return slot["body"]

    def acquire(self):
        self.guard()
        owner(self.entered is False and self.fd is None and type(self.raw) is int and 3 <= self.raw < 128)
        self.entered = True
        self.fd = self.raw
        try:
            self.stamp = self.observe(True)
            q = os.set_inheritable(self.fd, False)
            self.guard()
            owner(q is None and self.observe(False) == self.stamp)
            self.source = self.read_pass()
            owner(self.read_pass() == self.source)
            return self.source
        except BaseException:
            self.unknown = True
            raise Unknown() from None

    def repeat(self):
        try:
            owner(type(self.source) is bytes and self.read_pass() == self.source and self.read_pass() == self.source)
        except BaseException:
            self.unknown = True
            raise Unknown() from None

    def retire(self):
        try:
            self.repeat()
            self.guard()
            q = os.close(self.fd)
            self.guard()
            owner(q is None)
            try:
                unexpected = os.fstat(self.fd)
            except OSError as fault:
                owner(type(fault.errno) is int and fault.errno == errno.EBADF)
            else:
                self.marks.append({"postCloseRaw": unexpected})
                raise Unknown()
            self.guard()
            self.closed = True
        except BaseException:
            self.unknown = True
            raise Unknown() from None


class BuildAttempt:
    """One separately authorized offline compiler process, no live profile.

    Its enclosing independently qualified direct owner must reserve A and B
    separately, verify process terminals and immutable identical outputs.
    This actor does not mint that outer authority or launch a process.
    """

    def __init__(self):
        self.entered = False
        self.unknown = False
        self.terminal = None
        self.sources = []
        self.outputs = []
        self.profile = None
        self.raw_request = None
        self.lane = None
        self.stock = None
        self.compiler_bindings = None
        self.directory_marks = None

    def guard(self):
        owner(self.entered is True and self.unknown is False and self.terminal is None)

    def reenter(self):
        if self.terminal is None or self.unknown is True:
            self.unknown = True
            self.terminal = 79
            for source in self.sources:
                if source.closed is False:
                    source.unknown = True
        return {"state": "UNKNOWN79", "authority": False, "successor": False}

    def stock_repeat(self):
        self.guard()
        p = self.profile
        owner(
            p is LIVE_BUILD_PROFILE
            and LIVE_BUILD_PROFILE is not None
            and p.stock_authority is LIVE_BUILD_STOCK_AUTHORITY
            and LIVE_BUILD_STOCK_AUTHORITY is not None
            and p.namespace_authority is LIVE_BUILD_NAMESPACE_AUTHORITY
            and LIVE_BUILD_NAMESPACE_AUTHORITY is not None
            and pair_admitted(p, self.lane)
            and type(self.stock) is dict
            and type(p.stock_modules) is dict
            and set(sys.modules) == set(self.stock) == set(p.stock_modules)
            and all(sys.modules[k] is v and p.stock_modules[k] is v for k, v in self.stock.items())
            and type(self.compiler_bindings) is tuple
            and len(self.compiler_bindings) == 3
            and py_compile.compile is self.compiler_bindings[0]
            and p.compiler_entry is self.compiler_bindings[0]
            and importlib.util.source_hash is self.compiler_bindings[1]
            and p.source_hash_entry is self.compiler_bindings[1]
            and py_compile.PycInvalidationMode.CHECKED_HASH is self.compiler_bindings[2]
            and p.invalidation_mode is self.compiler_bindings[2]
            and p.magic == importlib.util.MAGIC_NUMBER
        )

    def directory_repeat(self, path):
        self.guard()
        owner(type(path) is str and path == self.profile.output_dir and os.path.realpath(path) == path)
        components = path.split("/")[1:]
        exact = ("/",) + tuple("/" + "/".join(components[:i]) for i in range(1, len(components) + 1))
        owner(type(self.directory_marks) is tuple and len(self.directory_marks) == len(exact))
        observed = []
        for name, row in zip(exact, self.directory_marks, strict=True):
            owner(
                type(row) is tuple and len(row) == 2 and row[0] == name and type(row[1]) is tuple and len(row[1]) == 6
            )
            self.guard()
            q = os.lstat(name)
            self.guard()
            owner(type(q) is os.stat_result and stat.S_ISDIR(q.st_mode) and mark(q)[:6] == row[1])
            observed.append((name, mark(q)[:6]))
        owner(tuple(observed) == self.directory_marks and self.profile.directory_marks == self.directory_marks)

    def write_one(self, ordinal, source, output_dir):
        self.stock_repeat()
        self.directory_repeat(output_dir)
        row = SOURCES[ordinal]
        member = MEMBERS[ordinal]
        path = output_dir + "/" + member
        slot = {
            "ordinal": ordinal,
            "path": path,
            "entered": False,
            "rawReturn": None,
            "fdRaw": None,
            "fd": None,
            "raw": None,
            "closed": False,
        }
        self.outputs.append(slot)
        expected_names = set(MEMBERS[:ordinal])
        owner(set(os.listdir(output_dir)) == expected_names)
        before = os.lstat(output_dir)
        owner(
            type(before) is os.stat_result
            and stat.S_ISDIR(before.st_mode)
            and before.st_uid == os.getuid()
            and stat.S_IMODE(before.st_mode) == 0o700
        )
        owner(os.path.realpath(output_dir) == output_dir)
        source.repeat()
        self.stock_repeat()
        self.directory_repeat(output_dir)
        slot["entered"] = True
        # Standard build-time bytecode compiler. The sealed source FD pathname
        # and actual compiler source/ABI/stock are external preconditions.
        slot["rawReturn"] = py_compile.compile(
            "/proc/self/fd/" + str(source.fd),
            cfile=path,
            dfile="flitz-r3-static/" + row[0] + ".py",
            doraise=True,
            optimize=0,
            invalidation_mode=py_compile.PycInvalidationMode.CHECKED_HASH,
        )
        self.stock_repeat()
        self.directory_repeat(output_dir)
        owner(type(slot["rawReturn"]) is str and slot["rawReturn"] == path)
        owner(set(os.listdir(output_dir)) == expected_names | {member})
        after = os.lstat(output_dir)
        owner(
            type(after) is os.stat_result
            and mark(after)[:6] == mark(before)[:6]
            and os.path.realpath(output_dir) == output_dir
        )
        source.repeat()
        self.guard()
        slot["named"] = os.lstat(path)
        stamp = mark(slot["named"])
        owner(stat.S_ISREG(stamp[2]) and stamp[3] == 1 and stamp[4] == os.getuid() and 16 < stamp[6] <= MEMBER_CAP)
        slot["fdRaw"] = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW)
        self.guard()
        fd = slot["fdRaw"]
        owner(
            type(fd) is int
            and fd >= 3
            and os.get_inheritable(fd) is False
            and all(fd != r.fd for r in self.sources if not r.closed)
        )
        slot["fd"] = fd
        slot["statRaw"] = []
        slot["namedRaw"] = []

        def same_output():
            self.guard()
            self.directory_repeat(output_dir)
            q = os.fstat(fd)
            slot["statRaw"].append(q)
            self.guard()
            n = os.lstat(path)
            slot["namedRaw"].append(n)
            self.guard()
            owner(mark(q) == stamp == mark(n))

        same_output()
        slot["readPasses"] = []
        for _i in range(2):
            same_output()
            read = {"seek": None, "calls": [], "eof": None, "body": None}
            slot["readPasses"].append(read)
            read["seek"] = os.lseek(fd, 0, os.SEEK_SET)
            self.guard()
            owner(type(read["seek"]) is int and read["seek"] == 0)
            left = stamp[6]
            for _j in range((left + 65535) // 65536):
                item = {"requested": min(left, 65536), "raw": None}
                read["calls"].append(item)
                item["raw"] = os.read(fd, item["requested"])
                self.guard()
                owner(type(item["raw"]) is bytes and len(item["raw"]) == item["requested"])
                left -= item["requested"]
            owner(left == 0)
            read["eof"] = os.read(fd, 1)
            self.guard()
            owner(type(read["eof"]) is bytes and read["eof"] == b"")
            read["body"] = b"".join(x["raw"] for x in read["calls"])
            same_output()
        slot["raw"] = slot["readPasses"][0]["body"]
        owner(slot["readPasses"][1]["body"] == slot["raw"])
        value = pyc_body(slot["raw"], importlib.util.source_hash(source.source), self.profile.magic)
        same_output()
        slot["closeRaw"] = os.close(fd)
        self.guard()
        owner(slot["closeRaw"] is None)
        try:
            unexpected = os.fstat(fd)
        except OSError as fault:
            owner(type(fault.errno) is int and fault.errno == errno.EBADF)
        else:
            slot["postCloseRaw"] = unexpected
            raise Unknown()
        self.directory_repeat(output_dir)
        slot["postNameRaw"] = os.lstat(path)
        self.guard()
        owner(mark(slot["postNameRaw"]) == stamp and mark(os.lstat(output_dir))[:6] == mark(before)[:6])
        slot["closed"] = True
        return value

    def entry(self, profile, lane, source_fds, output_dir):
        if self.entered:
            return self.reenter()
        self.entered = True
        self.raw_request = (profile, lane, source_fds, output_dir)
        if (
            LIVE_BUILD_PROFILE is None
            or LIVE_BUILD_STOCK_AUTHORITY is None
            or LIVE_BUILD_NAMESPACE_AUTHORITY is None
            or LIVE_BUILD_PAIR_AUTHORITY is None
        ):
            if (
                profile is None
                and type(lane) is str
                and lane == "--dormant"
                and type(source_fds) is tuple
                and len(source_fds) == 0
                and output_dir is None
            ):
                self.terminal = 78
                return {"state": "HOLD78", "reason": "DORMANT_PROFILE", "authority": False, "successor": False}
            return self.reenter()
        self.profile = profile
        self.lane = lane
        try:
            self.guard()
            owner(
                profile is LIVE_BUILD_PROFILE
                and profile.stock_authority is LIVE_BUILD_STOCK_AUTHORITY
                and profile.namespace_authority is LIVE_BUILD_NAMESPACE_AUTHORITY
                and type(lane) is str
                and lane in ("A", "B")
                and lane == profile.lane
                and pair_admitted(profile, lane)
                and type(source_fds) is tuple
                and len(source_fds) == 6
                and all(type(v) is int and 3 <= v < 128 for v in source_fds)
                and len(set(source_fds)) == 6
                and type(output_dir) is str
                and output_dir == profile.output_dir
                and re.fullmatch(r"/home/runner/work/_temp/flitz-r3-static-build-[A-Za-z0-9]{8}/" + lane, output_dir)
                is not None
                and type(profile.magic) is bytes
                and profile.magic == importlib.util.MAGIC_NUMBER
                and type(profile.python_version) is tuple
                and len(profile.python_version) == 3
                and all(type(v) is int for v in profile.python_version)
                and sys.version_info[:3] == profile.python_version
                and sys.flags.isolated == 1
                and sys.flags.no_site == 1
                and sys.flags.dont_write_bytecode == 1
                and sys.flags.optimize == 0
                and profile.python_path == "/usr/bin/python3.14"
                and sys.executable == profile.python_path
                and os.getuid() == os.geteuid() > 0
                and os.getgid() == os.getegid() > 0
                and type(profile.stock_modules) is dict
                and profile.stock_modules is not sys.modules
                and set(sys.modules) == set(profile.stock_modules)
                and all(sys.modules[k] is v for k, v in profile.stock_modules.items())
                and profile.compiler_entry is py_compile.compile
                and profile.source_hash_entry is importlib.util.source_hash
                and profile.invalidation_mode is py_compile.PycInvalidationMode.CHECKED_HASH
                and type(profile.directory_marks) is tuple
            )
            self.stock = dict(profile.stock_modules)
            self.compiler_bindings = (
                py_compile.compile,
                importlib.util.source_hash,
                py_compile.PycInvalidationMode.CHECKED_HASH,
            )
            self.directory_marks = profile.directory_marks
            self.stock_repeat()
            self.directory_repeat(output_dir)
            owner(os.listdir(output_dir) == [])
            for i, fd in enumerate(source_fds):
                self.guard()
                source = SourceOwner(fd, i, self.guard)
                self.sources.append(source)
                source.acquire()
            values = []
            for i, source in enumerate(self.sources):
                self.guard()
                values.append(self.write_one(i, source, output_dir))
            owner(len(self.outputs) == 6 and all(q["closed"] is True for q in self.outputs))
            self.stock_repeat()
            self.directory_repeat(output_dir)
            owner(set(os.listdir(output_dir)) == set(MEMBERS))
            hashes = tuple(importlib.util.source_hash(source.source) for source in self.sources)
            for source in reversed(self.sources):
                self.guard()
                source.retire()
            self.guard()
            self.terminal = 0
            # No bytes exported across a provider or public artifact. The
            # outer build-pair owner independently holds and verifies both
            # separate files before deriving the canonical package.
            return {
                "state": "BUILD_OBSERVED",
                "lane": lane,
                "memberPins": tuple(pin(v, MEMBER_CAP) for v in values),
                "sourceHashes": hashes,
                "authority": False,
                "successor": False,
            }
        except BaseException:
            return self.reenter()


BUILD_ATTEMPT = BuildAttempt()
