"""Dormant R3 static package/data descriptor and direct carrier.

No runtime source program argument, custom loader, package installer or live
profile. Exact external immutable build-pair, stock, event and namespace
conditions must be independently qualified before any process or owner entry.
"""

import errno
import fcntl
import hashlib
import io
import os
import re
import resource
import signal
import stat
import subprocess
import time
import types

LIVE_PROFILE = None
LIVE_PACKAGE_AUTHORITY = None
LIVE_STOCK_AUTHORITY = None
LIVE_NAMESPACE_AUTHORITY = None
MIB = 1024**2
PACKAGE_CAP = MIB
DATA_CAP = 27956
TEMP = "/home/runner/work/_temp"
PYTHON = "/usr/bin/python3.14"
NAMES = ("flitz-r3-static-package", "flitz-r3-static-data")
NOEXEC = 0x8
EXEC_SEAL = 0x20
SEALS = 0x2F
DATA_PIN = (
    27956,
    "f9c250686eea4984ca2d185d345488b0c545e1b42d499058acf508d46a12e946",
    "ec7d151f5b04ebbc9c265001197cb9227c5d80a5038bc131b026c99c87fb358e",
)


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


def valid_pin(value, cap):
    return (
        type(value) is tuple
        and len(value) == 3
        and type(value[0]) is int
        and 0 < value[0] <= cap
        and all(type(v) is str and re.fullmatch("[0-9a-f]{64}", v) is not None for v in value[1:])
    )


def strong_pin(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap)
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return (len(raw), hashlib.sha256(raw).hexdigest(), hashlib.sha256(framed).hexdigest())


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


def exact_stage(path):
    return (
        type(path) is str
        and re.fullmatch(re.escape(TEMP) + r"/flitz-semgrep-wcmatch-pair-[A-Za-z0-9]{8}", path) is not None
    )


def launch_vector(stage, package_fd, data_fd):
    """Only a fixed CLI ZIP path and two typed descriptors, no source text."""
    need(
        exact_stage(stage)
        and type(package_fd) is int
        and type(data_fd) is int
        and 3 <= package_fd < 128
        and 3 <= data_fd < 128
        and package_fd != data_fd
    )
    return (
        [PYTHON, "-I", "-S", "-B", "/proc/self/fd/" + str(package_fd), stage, str(data_fd)],
        {
            "PATH": "/usr/bin:/bin",
            "HOME": stage + "/home",
            "TMPDIR": stage + "/tmp",
            "LANG": "C.UTF-8",
            "LC_ALL": "C.UTF-8",
        },
    )


def qualified(profile):
    return (
        LIVE_PROFILE is not None
        and profile is LIVE_PROFILE
        and LIVE_PACKAGE_AUTHORITY is not None
        and profile.package_authority is LIVE_PACKAGE_AUTHORITY
        and LIVE_STOCK_AUTHORITY is not None
        and profile.stock_authority is LIVE_STOCK_AUTHORITY
        and LIVE_NAMESPACE_AUTHORITY is not None
        and profile.namespace_authority is LIVE_NAMESPACE_AUTHORITY
        and valid_pin(profile.package_pin, PACKAGE_CAP)
        and profile.data_pin == DATA_PIN
    )


class Sender:
    """Typed fixed one-of-two sealed owners, never source launcher.

    Source construction and package build provenance are separate. A profile
    cannot be inferred from caller data, digests, or a synthetic result.
    """

    def __init__(self, kind):
        need(type(kind) is int and kind in (0, 1))
        self.kind = kind
        self.cap = PACKAGE_CAP if kind == 0 else DATA_CAP
        self.name = NAMES[kind]
        self.profile = None
        self.create_attempted = False
        self.create_request = None
        self.used = False
        self.entered = False
        self.returned = False
        self.raw = None
        self.fd = None
        self.uid = None
        self.gid = None
        self.initial = None
        self.sealed = None
        self.body = None
        self.expected = None
        self.unknown = False
        self.closed = False
        self.direct_entered = False
        self.direct_owner = None
        self.marks = []
        self.reads = []
        self.writes = []
        self.seal_return = None

    def guard(self):
        owner(self.unknown is False and self.closed is False)
        if self.used:
            owner(qualified(self.profile))
        if self.direct_owner is not None:
            owner(self.direct_owner.unknown is False)

    def sticky(self):
        self.unknown = True
        raise OwnerUnknown()

    def observe(self, size, seals):
        self.guard()
        owner(type(size) is int and 0 <= size <= self.cap and len(self.marks) < 64)
        slot = {"first": None, "name": None, "seal": None, "inherit": None, "second": None}
        self.marks.append(slot)
        slot["first"] = os.fstat(self.fd)
        self.guard()
        m = mark(slot["first"])
        owner(
            stat.S_ISREG(m[2]) and m[2] & 0o111 == 0 and m[3] == 0 and m[4:6] == (self.uid, self.gid) and m[6] == size
        )
        slot["name"] = os.readlink("/proc/self/fd/" + str(self.fd))
        self.guard()
        owner(slot["name"] == "/memfd:" + self.name + " (deleted)")
        slot["seal"] = fcntl.fcntl(self.fd, fcntl.F_GET_SEALS)
        self.guard()
        owner(type(slot["seal"]) is int and slot["seal"] == seals)
        slot["inherit"] = os.get_inheritable(self.fd)
        self.guard()
        owner(slot["inherit"] is False)
        slot["second"] = os.fstat(self.fd)
        self.guard()
        owner(mark(slot["second"]) == m)
        return m

    def read_pass(self, stamp, seals):
        self.guard()
        owner(len(self.reads) < 24 and self.observe(len(self.body), seals) == stamp)
        slot = {"seek": None, "calls": [], "eof": None, "body": None}
        self.reads.append(slot)
        slot["seek"] = os.lseek(self.fd, 0, os.SEEK_SET)
        self.guard()
        owner(type(slot["seek"]) is int and slot["seek"] == 0)
        left = len(self.body)
        for _i in range((left + 65535) // 65536):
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
        owner(
            slot["body"] == self.body
            and strong_pin(slot["body"], self.cap) == self.expected
            and self.observe(len(self.body), seals) == stamp
        )
        return slot["body"]

    def create(self, profile, body):
        if self.create_attempted or self.used or self.unknown or self.closed:
            self.sticky()
        self.create_attempted = True
        self.create_request = (profile, body)
        self.guard()
        need(self.used is False and qualified(profile))
        expected = profile.package_pin if self.kind == 0 else DATA_PIN
        need(type(body) is bytes and len(body) == expected[0] and strong_pin(body, self.cap) == expected)
        self.profile = profile
        self.used = True
        self.body = body
        self.expected = expected
        try:
            self.guard()
            self.uid = os.getuid()
            self.guard()
            self.gid = os.getgid()
            self.guard()
            owner(
                type(self.uid) is int
                and type(self.gid) is int
                and self.uid > 0
                and self.gid > 0
                and self.uid == os.geteuid()
                and self.gid == os.getegid()
            )
            owner(
                os.MFD_CLOEXEC == 1
                and os.MFD_ALLOW_SEALING == 2
                and fcntl.F_SEAL_SEAL == 1
                and fcntl.F_SEAL_SHRINK == 2
                and fcntl.F_SEAL_GROW == 4
                and fcntl.F_SEAL_WRITE == 8
            )
            self.guard()
            self.entered = True
            self.raw = os.memfd_create(self.name, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | NOEXEC)
            self.returned = True
            self.guard()
            owner(type(self.raw) is int and 3 <= self.raw < 128 and os.get_inheritable(self.raw) is False)
            self.fd = self.raw
            self.initial = self.observe(0, EXEC_SEAL)
            self.write_seek = os.lseek(self.fd, 0, os.SEEK_SET)
            self.guard()
            owner(type(self.write_seek) is int and self.write_seek == 0)
            offset = 0
            for _i in range((len(body) + 65535) // 65536):
                piece = body[offset : offset + 65536]
                v = {"requested": len(piece), "returned": None}
                self.writes.append(v)
                self.guard()
                v["returned"] = os.write(self.fd, piece)
                self.guard()
                owner(type(v["returned"]) is int and v["returned"] == len(piece))
                offset += len(piece)
            owner(offset == len(body))
            before = self.observe(len(body), EXEC_SEAL)
            owner(before[:6] == self.initial[:6])
            self.read_pass(before, EXEC_SEAL)
            self.read_pass(before, EXEC_SEAL)
            self.guard()
            self.seal_return = fcntl.fcntl(self.fd, fcntl.F_ADD_SEALS, 0x0F)
            self.guard()
            owner(type(self.seal_return) is int and self.seal_return == 0)
            self.sealed = self.observe(len(body), SEALS)
            owner(self.sealed[:6] == before[:6])
            self.read_pass(self.sealed, SEALS)
            self.read_pass(self.sealed, SEALS)
            return self.fd
        except BaseException:
            self.sticky()

    def repeat(self):
        try:
            self.guard()
            owner(
                self.returned is True
                and type(self.fd) is int
                and self.sealed is not None
                and self.expected == (self.profile.package_pin if self.kind == 0 else DATA_PIN)
            )
            self.read_pass(self.sealed, SEALS)
            self.read_pass(self.sealed, SEALS)
        except BaseException:
            self.sticky()

    def bind_direct(self, launch):
        try:
            self.guard()
            owner(
                self.direct_entered is False
                and self.direct_owner is None
                and type(launch) is DirectLaunch
                and type(launch.senders) is tuple
                and len(launch.senders) == 2
                and launch.senders[self.kind] is self
                and launch.profile is self.profile
                and launch.used is True
                and launch.started is False
                and launch.raw is None
            )
            self.repeat()
            self.direct_owner = launch
            self.direct_entered = True
        except BaseException:
            self.sticky()

    def retire(self, launch):
        try:
            self.guard()
            if launch is None:
                owner(self.direct_entered is False and self.direct_owner is None)
            else:
                owner(self.direct_entered is True and self.direct_owner is launch and type(launch) is DirectLaunch)
                launch.retirement_receipt(self)
            self.repeat()
            self.guard()
            self.close_return = os.close(self.fd)
            self.guard()
            owner(self.close_return is None)
            try:
                unexpected = os.fstat(self.fd)
            except OSError as fault:
                owner(type(fault.errno) is int and fault.errno == errno.EBADF)
            else:
                self.marks.append({"postCloseRaw": unexpected})
                raise OwnerUnknown()
            self.guard()
            self.closed = True
        except BaseException:
            self.sticky()


def limits():
    # This function is not executed until a future exact sole-thread carrier
    # qualifies the stock interpreter and explicit profile.
    for role, cap in (
        (resource.RLIMIT_AS, 768 * MIB),
        (resource.RLIMIT_CPU, 20),
        (resource.RLIMIT_FSIZE, 512 * MIB),
        (resource.RLIMIT_NOFILE, 128),
        (resource.RLIMIT_CORE, 0),
    ):
        old = resource.getrlimit(role)
        need(type(old) is tuple and len(old) == 2 and all(type(v) is int for v in old))
        target = min([cap] + [v for v in old if v != resource.RLIM_INFINITY])
        resource.setrlimit(role, (target, target))
        need(resource.getrlimit(role) == (target, target))


class DirectLaunch:
    """Two exact distinct sealed static inputs, no program source argument."""

    def __init__(self):
        self.attempted = False
        self.used = False
        self.started = False
        self.returned = False
        self.raw = None
        self.receiver = None
        self.unknown = False
        self.senders = None
        self.profile = None
        self.direct_class = None
        self.receipt = None
        self.raw_request = None

    def guard(self):
        owner(self.attempted is True and self.used is True and self.unknown is False and qualified(self.profile))

    def sticky(self, package, data):
        self.unknown = True
        for sender in (package, data):
            if type(sender) is Sender and sender.closed is False:
                sender.unknown = True
        raise OwnerUnknown()

    def retirement_receipt(self, sender):
        self.guard()
        owner(
            type(self.senders) is tuple
            and len(self.senders) == 2
            and self.senders[sender.kind] is sender
            and sender.direct_owner is self
            and qualified(self.profile)
            and self.used is True
            and self.started is True
            and self.returned is True
            and self.unknown is False
            and type(self.direct_class) is type
            and type(self.receiver) is self.direct_class
            and type(self.raw) is subprocess.Popen
            and self.receiver.process is self.raw
            and type(self.raw.pid) is int
            and self.raw.pid > 0
            and self.receiver.used is True
            and self.receiver.capture_known is True
            and self.receiver.unknown is False
            and type(self.receiver.natural) is int
            and type(self.raw.returncode) is int
            and self.receiver.natural == self.raw.returncode
        )
        receipt = self.receipt
        owner(
            type(receipt) is dict
            and set(receipt)
            == {"state", "outerKnownRetired", "captureCloseKnown", "naturalRc", "innerSticky", "receipt", "successor"}
            and type(receipt["state"]) is str
            and receipt["outerKnownRetired"] is True
            and receipt["captureCloseKnown"] is True
            and receipt["successor"] is False
            and type(receipt["naturalRc"]) is int
            and receipt["naturalRc"] == self.receiver.natural
            and receipt["innerSticky"] is False
        )
        owner(
            (
                receipt["state"] == "PAIR_CORE_OBSERVED"
                and receipt["naturalRc"] == 0
                and type(receipt["receipt"]) is dict
            )
            or (receipt["state"] == "HOLD78" and receipt["naturalRc"] == 78 and receipt["receipt"] is None)
        )

    def launch(self, profile, package, data, direct_module, stage, deadline):
        # No object/caller Boolean can mint actual admission. A future exact
        # event, immutable package pair and OS stock/namespace qualification
        # must be independently joined before altering any dormant constant.
        if self.attempted or self.used or self.unknown:
            original = self.raw_request
            if type(original) is tuple and len(original) == 6:
                self.sticky(original[1], original[2])
            self.sticky(package, data)
        self.attempted = True
        self.raw_request = (profile, package, data, direct_module, stage, deadline)
        try:
            admitted = qualified(profile)
        except BaseException:
            self.sticky(package, data)
        if not admitted:
            # Known no-owner dormant refusal only for an exact unopened pair.
            if (
                self.used is False
                and type(package) is Sender
                and type(data) is Sender
                and package is not data
                and package.kind == 0
                and data.kind == 1
                and package.used is False
                and data.used is False
                and package.entered is False
                and data.entered is False
                and package.raw is None
                and data.raw is None
            ):
                return {"state": "HOLD78", "reason": "DORMANT_PROFILE", "authority": False, "successor": False}
            self.sticky(package, data)
        try:
            owner(
                self.used is False
                and type(package) is Sender
                and type(data) is Sender
                and package is not data
                and package.kind == 0
                and data.kind == 1
                and package.profile is profile
                and data.profile is profile
                and package.expected == profile.package_pin
                and data.expected == DATA_PIN
                and type(package.fd) is int
                and type(data.fd) is int
                and package.fd != data.fd
                and type(direct_module) is types.ModuleType
                and direct_module is profile.direct_module
                and direct_module.__name__ == "r3_pair_direct"
                and type(direct_module.DirectOwner) is type
                and direct_module.DirectOwner is profile.direct_class
                and type(stage) is str
                and stage == profile.stage
                and exact_stage(stage)
                and type(deadline) is float
                and time.monotonic() < deadline <= time.monotonic() + 150.0
            )
            self.used = True
            self.senders = (package, data)
            self.profile = profile
            self.direct_class = direct_module.DirectOwner
            self.guard()
            owner(
                os.listdir("/proc/self/task") == [str(os.getpid())]
                and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL
            )
            self.guard()
            package.repeat()
            self.guard()
            data.repeat()
            self.guard()
            argv, env = launch_vector(stage, package.fd, data.fd)
            self.guard()
            package.bind_direct(self)
            self.guard()
            data.bind_direct(self)
            self.guard()
            owner(time.monotonic() < deadline and qualified(profile))
            self.guard()
            self.started = True
            self.raw = subprocess.Popen(
                argv,
                cwd=stage,
                env=env,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                bufsize=0,
                close_fds=True,
                pass_fds=(package.fd, data.fd),
                start_new_session=True,
                preexec_fn=limits,
            )
            self.returned = True
            self.guard()
            raw = self.raw
            owner(
                type(raw) is subprocess.Popen
                and type(raw.pid) is int
                and raw.pid > 0
                and raw.returncode is None
                and raw.stdin is None
                and type(raw.stdout) is io.FileIO
                and type(raw.stderr) is io.FileIO
                and raw.stdout is not raw.stderr
            )
            self.guard()
            self.receiver = self.direct_class(raw)
            self.guard()
            owner(type(self.receiver) is self.direct_class and self.receiver.process is raw)
            self.guard()
            self.receipt = self.receiver.receive(deadline)
            self.guard()
            owner(time.monotonic() < deadline)
            self.retirement_receipt(data)
            self.retirement_receipt(package)
            # Keep package descriptor held until known child retirement and
            # all ZIP role use has ended; no guessed close on unknown.
            self.guard()
            data.retire(self)
            self.guard()
            owner(time.monotonic() < deadline)
            self.guard()
            package.retire(self)
            self.guard()
            return self.receipt
        except BaseException:
            self.unknown = True
            for sender in (package, data):
                if type(sender) is Sender and sender.closed is False:
                    sender.unknown = True
            raise OwnerUnknown() from None
