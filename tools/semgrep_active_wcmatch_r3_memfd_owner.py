"""Private source-only R3 sealed source transfer and future direct carrier.
No live profile, no CLI launch, no supplier code or fixture wheel.
A future independently qualified hosted stock/event/source carrier must bind
the exact profile and authority; source pins and synthetic results are not
authorization. Ownership unknown never causes guessed close or successor.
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
MIB = 1024**2
BUNDLE_CAP = 262144
SOURCE_CAP = 98304
TEMP = "/home/runner/work/_temp"
PYTHON = "/usr/bin/python3.14"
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


def close_exact(fd):
    owner(os.close(fd) is None)
    try:
        os.fstat(fd)
    except OSError as e:
        owner(e.errno == errno.EBADF)
    else:
        raise OwnerUnknown()


def read_exact(fd, n):
    owner(type(n) is int and 0 <= n <= BUNDLE_CAP)
    seek = os.lseek(fd, 0, os.SEEK_SET)
    owner(type(seek) is int and seek == 0)
    chunks = []
    left = n
    while left:
        requested = min(left, 65536)
        b = os.read(fd, requested)
        owner(type(b) is bytes and 0 < len(b) <= requested)
        chunks.append(b)
        left -= len(b)
    eof = os.read(fd, 1)
    owner(type(eof) is bytes and eof == b"")
    return b"".join(chunks)


def write_exact(fd, b):
    owner(type(b) is bytes and len(b) <= BUNDLE_CAP and os.lseek(fd, 0, os.SEEK_SET) == 0)
    off = 0
    while off < len(b):
        n = os.write(fd, b[off : off + 65536])
        owner(type(n) is int and 0 < n <= min(65536, len(b) - off))
        off += n


def role(fd, uid, gid, expected_size, expected_seals, expected_inherit):
    owner(type(fd) is int and 3 <= fd < 128 and type(uid) is int and type(gid) is int and uid > 0 and gid > 0)
    a = mark(os.fstat(fd))
    owner(
        stat.S_ISREG(a[2])
        and a[2] & 0o111 == 0
        and a[3] == 0
        and a[4:6] == (uid, gid)
        and a[6] == expected_size
        and os.get_inheritable(fd) is expected_inherit
    )
    seals = fcntl.fcntl(fd, fcntl.F_GET_SEALS)
    owner(
        type(seals) is int
        and seals == expected_seals
        and os.readlink("/proc/self/fd/" + str(fd)) == "/memfd:" + NAME + " (deleted)"
        and mark(os.fstat(fd)) == a
    )
    return a


class Sender:
    """One bounded sealed source owner. No process or actual entry on its own."""

    def __init__(self):
        self.used = False
        self.entered = False
        self.returned = False
        self.raw = None
        self.fd = None
        self.initial = None
        self.sealed = None
        self.body = None
        self.expected = None
        self.unknown = False
        self.closed = False
        self.direct_entered = False
        self.direct_owner = None

    def guard(self):
        owner(not self.unknown and not self.closed)

    def sticky(self):
        self.unknown = True
        raise OwnerUnknown()

    def create(self, bundle, expected):
        self.guard()
        need(not self.used)
        self.used = True
        need(type(bundle) is bytes and valid_pin(expected) and strong_pin(bundle) == expected and constants())
        uid = os.getuid()
        gid = os.getgid()
        need(
            type(uid) is int
            and type(gid) is int
            and uid > 0
            and gid > 0
            and uid == os.geteuid()
            and gid == os.getegid()
        )
        self.body = bundle
        self.expected = expected
        try:
            self.entered = True
            raw = os.memfd_create(NAME, os.MFD_CLOEXEC | os.MFD_ALLOW_SEALING | NOEXEC)
            self.raw = raw
            self.returned = True
            owner(type(raw) is int and 3 <= raw < 128 and os.get_inheritable(raw) is False)
            self.fd = raw
            self.initial = role(raw, uid, gid, 0, EXEC_SEAL, False)
            write_exact(raw, bundle)
            pre = role(raw, uid, gid, len(bundle), EXEC_SEAL, False)
            owner(
                identity(pre) == identity(self.initial)
                and read_exact(raw, len(bundle)) == bundle
                and read_exact(raw, len(bundle)) == bundle
                and role(raw, uid, gid, len(bundle), EXEC_SEAL, False) == pre
            )
            seal_return = fcntl.fcntl(raw, fcntl.F_ADD_SEALS, 0x0F)
            owner(int_zero(seal_return))
            post = role(raw, uid, gid, len(bundle), SEALS, False)
            owner(
                identity(post) == identity(pre)
                and read_exact(raw, len(bundle)) == bundle
                and read_exact(raw, len(bundle)) == bundle
                and role(raw, uid, gid, len(bundle), SEALS, False) == post
            )
            self.sealed = post
            return raw
        except Exception:
            self.sticky()

    def repeat(self):
        self.guard()
        try:
            owner(
                self.sealed is not None
                and type(self.fd) is int
                and self.returned
                and role(self.fd, os.getuid(), os.getgid(), len(self.body), SEALS, False) == self.sealed
                and read_exact(self.fd, len(self.body)) == self.body
                and read_exact(self.fd, len(self.body)) == self.body
                and role(self.fd, os.getuid(), os.getgid(), len(self.body), SEALS, False) == self.sealed
            )
        except Exception:
            self.sticky()

    def _bind_direct(self, launch):
        self.guard()
        try:
            owner(
                self.direct_entered is False
                and self.direct_owner is None
                and type(launch) is DirectLaunch
                and launch.sender is self
                and LIVE_PROFILE is not None
                and launch.profile is LIVE_PROFILE
                and launch.used is True
                and launch.started is False
                and launch.returned is False
                and launch.raw is None
                and launch.receiver is None
                and launch.receipt is None
            )
            self.repeat()
            self.direct_owner = launch
            self.direct_entered = True
        except Exception:
            self.sticky()

    def retire_unstarted(self):
        self.guard()
        try:
            owner(self.direct_entered is False and self.direct_owner is None)
            self.repeat()
            close_exact(self.fd)
            self.closed = True
        except Exception:
            self.sticky()

    def _retire_after_direct(self, launch):
        self.guard()
        try:
            owner(self.direct_entered is True and self.direct_owner is launch and type(launch) is DirectLaunch)
            launch._retirement_receipt(self)
            self.repeat()
            close_exact(self.fd)
            self.closed = True
        except Exception:
            self.sticky()


class Reader:
    """Child copy of the exact one passed descriptor; no import or execute."""

    def __init__(self, returned):
        self.raw = returned
        self.fd = None
        self.mark = None
        self.unknown = False
        self.closed = False
        self.used = False

    def acquire(self, expected):
        owner(not self.used and not self.unknown and not self.closed)
        self.used = True
        try:
            need(valid_pin(expected) and constants())
            fd = self.raw
            uid = os.getuid()
            gid = os.getgid()
            owner(type(fd) is int and 3 <= fd < 128 and uid == os.geteuid() > 0 and gid == os.getegid() > 0)
            before = role(fd, uid, gid, expected[0], SEALS, True)
            self.fd = fd
            self.mark = before
            owner(os.set_inheritable(fd, False) is None and role(fd, uid, gid, expected[0], SEALS, False) == before)
            body = read_exact(fd, expected[0])
            owner(
                read_exact(fd, expected[0]) == body
                and strong_pin(body) == expected
                and role(fd, uid, gid, expected[0], SEALS, False) == before
            )
            close_exact(fd)
            self.closed = True
            return body
        except Exception:
            self.unknown = True
            raise OwnerUnknown() from None


def exact_stage(path):
    return (
        type(path) is str
        and re.fullmatch(re.escape(TEMP) + r"/flitz-semgrep-wcmatch-pair-[A-Za-z0-9]{8}", path) is not None
    )


def launch_vector(stage, fd, child_raw, child_pin):
    """Pure fixed argv/env builder only; never proves authority or invokes a child."""
    need(
        exact_stage(stage)
        and type(fd) is int
        and 3 <= fd < 128
        and type(child_raw) is bytes
        and valid_pin(child_pin)
        and len(child_raw) <= SOURCE_CAP
        and b"\0" not in child_raw
        and strong_pin(child_raw) == child_pin
    )
    source = child_raw.decode("utf-8", "strict")
    need(source.encode("utf-8") == child_raw)
    return (
        [PYTHON, "-I", "-S", "-B", "-c", source, stage, str(fd)],
        {
            "PATH": "/usr/bin:/bin",
            "HOME": stage + "/home",
            "TMPDIR": stage + "/tmp",
            "LANG": "C.UTF-8",
            "LC_ALL": "C.UTF-8",
        },
    )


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
    """Future exact parent owner only. LIVE_PROFILE=None refuses before Popen."""

    def __init__(self):
        self.used = False
        self.started = False
        self.returned = False
        self.raw = None
        self.receiver = None
        self.unknown = False
        self.sender = None
        self.profile = None
        self.direct_class = None
        self.receipt = None

    def _retirement_receipt(self, sender):
        owner(
            self.sender is sender
            and type(sender) is Sender
            and sender.direct_owner is self
            and self.profile is LIVE_PROFILE
            and LIVE_PROFILE is not None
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

    def launch(self, profile, sender, direct_module, stage, child_raw, child_pin, deadline):
        # This source-only carrier cannot mint a real profile, stock or event
        # authority. Caller must independently hold and verify every role.
        if LIVE_PROFILE is None or profile is not LIVE_PROFILE:
            return {"state": "HOLD78", "reason": "DORMANT_PROFILE", "authority": False, "successor": False}
        # Future reviewed live profile binding must replace the deliberately
        # absent literal and requalify this contract. No generic fallback.
        need(
            not self.used
            and type(sender) is Sender
            and type(direct_module) is types.ModuleType
            and direct_module.__name__ == "r3_pair_direct"
            and type(direct_module.DirectOwner) is type
            and direct_module is profile.direct_module
            and direct_module.DirectOwner is profile.direct_class
            and type(stage) is str
            and stage == profile.stage
            and valid_pin(child_pin)
            and child_pin == profile.child_pin
            and valid_pin(sender.expected)
            and sender.expected == profile.bundle_pin
            and type(deadline) is float
            and time.monotonic() < deadline <= time.monotonic() + 150.0
        )
        self.used = True
        self.sender = sender
        self.profile = profile
        self.direct_class = direct_module.DirectOwner
        try:
            owner(
                os.listdir("/proc/self/task") == [str(os.getpid())]
                and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL
            )
            sender.repeat()
            argv, env = launch_vector(stage, sender.fd, child_raw, child_pin)
            sender._bind_direct(self)
            self.started = True
            raw = subprocess.Popen(
                argv,
                cwd=stage,
                env=env,
                stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                bufsize=0,
                close_fds=True,
                pass_fds=(sender.fd,),
                start_new_session=True,
                preexec_fn=limits,
            )
            self.raw = raw
            self.returned = True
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
            # DirectOwner R1a independently reserves/qualifies raw streams,
            # pidfd, selector and waitid; it retains all unknown slots.
            self.receiver = self.direct_class(raw)
            owner(type(self.receiver) is self.direct_class and self.receiver.process is raw)
            self.receipt = self.receiver.receive(deadline)
            sender._retire_after_direct(self)
            return self.receipt
        except Exception:
            self.unknown = True
            if sender.direct_owner is self or self.started is True:
                sender.unknown = True
            raise OwnerUnknown() from None
