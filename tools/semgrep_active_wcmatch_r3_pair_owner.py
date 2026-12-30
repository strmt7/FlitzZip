"""Private R3 pair owner core. No carrier, activation, or CLI entry point.

Caller must independently qualify exact current ordinary predecessor, stock,
source identities and sealed modules before constructing PairOwner. This core
owns only the fixed ordinary wheel/receipt and two private output directories.
It does not authenticate a caller-provided module or mint activation authority.
"""

import errno
import fcntl
import hashlib
import os
import re
import resource
import stat
import time
import types

MIB = 1024**2
CAP = 512 * MIB
BLOCK = 65536
READ_CAP = 4096 * (46 + 1024)
TEMP = "/home/runner/work/_temp"
ACTIVE_DIR = TEMP + "/semgrep-distribution"
ACTIVE = (
    "semgrep-1.185.0+flitzzip.security1-"
    "cp310.cp311.cp312.cp313.cp314.py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl"
)
CANDIDATE = "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl"
ACTIVE_SHA = "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
MANIFEST_PIN = (1409, "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3")
NOTICE_PIN = (26526, "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331")
DIR_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK
READ_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK
OUT_FLAGS = os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK


class KnownHold(ValueError):
    pass


class OwnerUnknown(RuntimeError):
    pass


def need(ok, reason="EXACT"):
    if ok is not True:
        raise KnownHold(reason)


def pin(raw):
    need(type(raw) is bytes, "BYTES")
    return (len(raw), hashlib.sha256(raw).hexdigest())


def mark(row):
    need(type(row) is os.stat_result, "STAT_TYPE")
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


def path_ok(path):
    if type(path) is not str or len(path) > 512 or not path.isascii():
        return False
    if path == "/":
        return True
    return re.fullmatch(r"/[A-Za-z0-9._-]+(?:/[A-Za-z0-9._-]+)*", path) is not None and all(
        part not in (".", "..") for part in path.split("/")[1:]
    )


def leaf_ok(name):
    return (
        type(name) is str
        and 0 < len(name) <= 255
        and name.isascii()
        and name not in (".", "..")
        and re.fullmatch(r"[A-Za-z0-9._+-]+", name) is not None
    )


class Latch:
    def __init__(self):
        self.reason = None

    def guard(self):
        if self.reason is not None:
            raise OwnerUnknown(self.reason)

    def unknown(self, reason):
        if self.reason is None:
            self.reason = reason
        raise OwnerUnknown(self.reason)


class PairSequence:
    """B is reserved logically, never created before known verified A."""

    def __init__(self, latch):
        need(type(latch) is Latch, "LATCH")
        self.latch = latch
        self.phase = "START"
        self.b_reserved = False
        self.b_admitted = False

    def reserve_b(self):
        self.latch.guard()
        need(self.phase == "START" and not self.b_reserved, "B_RESERVE")
        self.b_reserved = True
        self.phase = "B_EMPTY_RESERVED"

    def admit_a(self):
        self.latch.guard()
        need(self.phase == "B_EMPTY_RESERVED" and self.b_reserved, "A_ADMISSION")
        self.phase = "A_ADMITTED"

    def verify_a(self):
        self.latch.guard()
        need(self.phase == "A_ADMITTED" and not self.b_admitted, "A_VERIFY")
        self.phase = "A_VERIFIED"

    def admit_b(self):
        self.latch.guard()
        need(self.phase == "A_VERIFIED" and self.b_reserved and not self.b_admitted, "B_ADMISSION")
        self.b_admitted = True
        self.phase = "B_ADMITTED"

    def verify_pair(self):
        self.latch.guard()
        need(self.phase == "B_ADMITTED" and self.b_admitted, "PAIR_VERIFY")
        self.phase = "PAIR_VERIFIED"


class Directory:
    def __init__(self, ledger, path, parent, leaf):
        self.ledger = ledger
        self.path = path
        self.parent = parent
        self.leaf = leaf
        self.fd = None
        self.returned_seen = False
        self.returned_raw = None
        self.initial = None
        self.retired = False

    def named(self):
        self.ledger.latch.guard()
        try:
            a = mark(os.lstat(self.path))
            b = a if self.parent is None else mark(os.stat(self.leaf, dir_fd=self.parent.fd, follow_symlinks=False))
        except Exception:
            self.ledger.latch.unknown("DIR_NAME")
        if a[:6] != b[:6]:
            self.ledger.latch.unknown("DIR_NAME")
        return a

    def repeat(self):
        self.ledger.latch.guard()
        if self.parent is not None:
            self.parent.repeat()
        if self.fd is None or self.initial is None or self.retired:
            self.ledger.latch.unknown("DIR_SLOT")
        try:
            now = mark(os.fstat(self.fd))
            named = self.named()
        except OwnerUnknown:
            raise
        except Exception:
            self.ledger.latch.unknown("DIR_REPEAT")
        if now[:6] != self.initial[:6] or now[:6] != named[:6]:
            self.ledger.latch.unknown("DIR_REPEAT")
        return now

    def retire(self):
        self.repeat()
        fd = self.fd
        self.ledger.close_fd(fd, "DIR_CLOSE")
        # Parent still held. No retry or slot removal before known close/name.
        if self.parent is not None:
            self.parent.repeat()
        if self.named()[:6] != self.initial[:6]:
            self.ledger.latch.unknown("DIR_POST_NAME")
        self.retired = True
        self.fd = None
        self.ledger.known_retired(fd)


class RawStream:
    """Unbuffered fixed owned FD facade. No close method exposed to ZIP code."""

    def __init__(self, slot):
        self.slot = slot

    def tell(self):
        s = self.slot
        prior = s.verify_identity()
        try:
            v = os.lseek(s.fd, 0, os.SEEK_CUR)
        except Exception:
            s.ledger.latch.unknown("FILE_TELL")
        if type(v) is not int or not 0 <= v <= CAP:
            s.ledger.latch.unknown("FILE_TELL")
        s.repeat(prior)
        return v

    def seek(self, offset, whence=os.SEEK_SET):
        s = self.slot
        s.guard()
        need(
            type(offset) is int
            and -CAP <= offset <= CAP
            and type(whence) is int
            and whence in (os.SEEK_SET, os.SEEK_CUR, os.SEEK_END),
            "SEEK_ARGS",
        )
        prior = s.verify_identity()
        try:
            current = os.lseek(s.fd, 0, os.SEEK_CUR)
            if type(current) is not int or not 0 <= current <= CAP:
                s.ledger.latch.unknown("FILE_SEEK")
            expected = (
                offset if whence == os.SEEK_SET else current + offset if whence == os.SEEK_CUR else prior[6] + offset
            )
            need(0 <= expected <= CAP, "SEEK_BOUND")
            result = os.lseek(s.fd, offset, whence)
        except KnownHold:
            raise
        except OwnerUnknown:
            raise
        except Exception:
            s.ledger.latch.unknown("FILE_SEEK")
        if type(result) is not int or result != expected:
            s.ledger.latch.unknown("FILE_SEEK")
        s.repeat(prior)
        return result

    def read(self, count):
        s = self.slot
        s.guard()
        need(type(count) is int and 0 <= count <= READ_CAP, "READ_BOUND")
        prior = s.verify_identity()
        pos = self.tell()
        try:
            result = os.read(s.fd, count)
        except Exception:
            s.ledger.latch.unknown("FILE_READ")
        if type(result) is not bytes or len(result) != min(count, max(0, prior[6] - pos)):
            s.ledger.latch.unknown("FILE_READ")
        s.repeat(prior)
        if self.tell() != pos + len(result):
            s.ledger.latch.unknown("FILE_READ_POSITION")
        return result

    def write(self, data):
        s = self.slot
        s.guard()
        need(s.output is True and type(data) in (bytes, bytearray, memoryview), "WRITE_TYPE")
        v = memoryview(data)
        need(v.c_contiguous and 0 <= v.nbytes <= READ_CAP, "WRITE_BOUND")
        prior = s.verify_identity()
        pos = self.tell()
        need(pos <= CAP - v.nbytes, "WRITE_BOUND")
        try:
            result = os.write(s.fd, v)
        except Exception:
            s.ledger.latch.unknown("FILE_WRITE")
        if type(result) is not int or result != v.nbytes:
            s.ledger.latch.unknown("FILE_WRITE")
        expected_size = prior[6] if result == 0 else max(prior[6], pos + result)
        after = s.observe_mutable(prior, expected_size)
        if result == 0 and after != prior:
            s.ledger.latch.unknown("FILE_ZERO_WRITE")
        if self.tell() != pos + result:
            s.ledger.latch.unknown("FILE_WRITE_POSITION")
        s.repeat(after)
        return result

    def flush(self):
        # The slot is raw/unbuffered and not a durability claim. No deferred
        # writer or file object destructor owns its FD.
        self.slot.guard()
        self.slot.verify_identity()
        return None

    def seekable(self):
        self.slot.guard()
        return True

    def readable(self):
        self.slot.guard()
        return True

    def writable(self):
        self.slot.guard()
        return self.slot.output


class FileSlot:
    def __init__(self, ledger, chain, name, output):
        self.ledger = ledger
        self.chain = chain
        self.name = name
        self.output = output
        self.fd = None
        self.returned_seen = False
        self.returned_raw = None
        self.initial = None
        self.expected = None
        self.retired = False
        self.stream = RawStream(self)

    def guard(self):
        self.ledger.latch.guard()
        if self.fd is None or self.expected is None or self.retired:
            self.ledger.latch.unknown("FILE_SLOT")

    def observed(self):
        self.guard()
        self.chain.repeat()
        try:
            row = mark(os.fstat(self.fd))
            named = mark(os.stat(self.name, dir_fd=self.chain.fd, follow_symlinks=False))
            absolute = mark(os.lstat(self.chain.path + "/" + self.name))
        except Exception:
            self.ledger.latch.unknown("FILE_NAME")
        if (
            row != named
            or row != absolute
            or row[:6] != self.initial[:6]
            or not stat.S_ISREG(row[2])
            or not 0 <= row[6] <= CAP
        ):
            self.ledger.latch.unknown("FILE_IDENTITY")
        return row

    def verify_identity(self):
        now = self.observed()
        if now != self.expected:
            self.ledger.latch.unknown("FILE_REPEAT")
        return now

    def observe_mutable(self, prior, extent):
        self.guard()
        if self.output is not True or self.expected != prior:
            self.ledger.latch.unknown("FILE_MUTATION")
        now = self.observed()
        if now[6] != extent or now[:6] != prior[:6]:
            self.ledger.latch.unknown("FILE_MUTATION")
        self.expected = now
        return now

    def repeat(self, expected):
        now = self.verify_identity()
        if now != expected:
            self.ledger.latch.unknown("FILE_REPEAT")
        return now

    def extent(self):
        self.guard()
        return self.verify_identity()[6]

    def digest(self, expected, deadline, *, collect=False, cap=CAP):
        self.guard()
        need(type(collect) is bool and type(cap) is int and 0 < cap <= CAP, "DIGEST_ARGS")
        self.repeat(expected)
        need(0 <= expected[6] <= cap, "DIGEST_BOUND")
        need(self.stream.seek(0) == 0, "DIGEST_SEEK")
        sha = hashlib.sha256()
        parts = []
        left = expected[6]
        while left:
            self.guard()
            need(time.monotonic() < deadline, "DEADLINE")
            body = self.stream.read(min(left, BLOCK))
            if not body:
                self.ledger.latch.unknown("DIGEST_EOF")
            left -= len(body)
            sha.update(body)
            if collect:
                parts.append(body)
        if self.stream.read(1) != b"":
            self.ledger.latch.unknown("DIGEST_EOF")
        self.repeat(expected)
        need(time.monotonic() < deadline, "DEADLINE")
        return sha.hexdigest(), b"".join(parts) if collect else None

    def retire(self):
        expected = self.verify_identity()
        fd = self.fd
        self.ledger.close_fd(fd, "FILE_CLOSE")
        self.chain.repeat()
        try:
            named = mark(os.stat(self.name, dir_fd=self.chain.fd, follow_symlinks=False))
            absolute = mark(os.lstat(self.chain.path + "/" + self.name))
        except Exception:
            self.ledger.latch.unknown("FILE_POST_NAME")
        if named != expected or absolute != expected:
            self.ledger.latch.unknown("FILE_POST_NAME")
        self.retired = True
        self.fd = None
        self.ledger.known_retired(fd)


class Ledger:
    """Explicit retained slots; never implicit context-manager retirement."""

    def __init__(self, latch, uid, gid):
        need(type(latch) is Latch and type(uid) is int and uid > 0 and type(gid) is int and gid > 0, "OWNER_BASE")
        self.latch = latch
        self.owner = (uid, gid)
        self.directories = {}
        self.slots = []
        self.open_fds = set()
        self.identities = set()
        self.file_reservations = set()
        self.iterators = []
        self.closed_count = 0
        self.returned_count = 0

    def retain_fd(self, slot, fd):
        self.latch.guard()
        if slot.returned_seen is not False:
            self.latch.unknown("FD_RETURN")
        slot.returned_seen = True
        slot.returned_raw = fd
        self.returned_count += 1
        if type(fd) is not int or fd < 3 or fd in self.open_fds:
            self.latch.unknown("FD_RETURN")
        try:
            if os.get_inheritable(fd) is not False:
                self.latch.unknown("FD_INHERIT")
        except OwnerUnknown:
            raise
        except Exception:
            self.latch.unknown("FD_INHERIT")
        slot.fd = fd
        self.open_fds.add(fd)

    def retain_identity(self, row):
        pair = row[:2]
        if pair in self.identities:
            self.latch.unknown("FD_ALIAS")
        self.identities.add(pair)

    def close_fd(self, fd, reason):
        self.latch.guard()
        if type(fd) is not int or fd not in self.open_fds:
            self.latch.unknown(reason)
        try:
            if os.close(fd) is not None:
                self.latch.unknown(reason)
            try:
                os.fstat(fd)
            except OSError as error:
                if error.errno != errno.EBADF:
                    self.latch.unknown(reason)
            else:
                self.latch.unknown(reason)
        except OwnerUnknown:
            raise
        except Exception:
            self.latch.unknown(reason)

    def known_retired(self, fd):
        self.latch.guard()
        if fd not in self.open_fds:
            self.latch.unknown("RETIRE_ROSTER")
        self.open_fds.remove(fd)
        self.closed_count += 1

    def directory(self, path):
        self.latch.guard()
        need(path_ok(path) and len(self.slots) < 64, "DIR_PATH")
        if path in self.directories:
            result = self.directories[path]
            result.repeat()
            return result
        parent = None
        leaf = "/"
        if path != "/":
            prior, leaf = path.rsplit("/", 1)
            parent = self.directory(prior or "/")
            parent.repeat()
        slot = Directory(self, path, parent, leaf)
        # Reserve before open; known preopen refusal owns no returned FD.
        self.slots.append(slot)
        try:
            named = mark(os.lstat(path))
            other = named if parent is None else mark(os.stat(leaf, dir_fd=parent.fd, follow_symlinks=False))
        except OSError:
            raise KnownHold("DIR_PREOPEN") from None
        need(
            named[:6] == other[:6]
            and stat.S_ISDIR(named[2])
            and (named[3], named[4]) in ((0, 0), self.owner)
            and not named[2] & 0o7022,
            "DIR_PREOPEN",
        )
        try:
            fd = os.open("/", DIR_FLAGS) if parent is None else os.open(leaf, DIR_FLAGS, dir_fd=parent.fd)
        except OSError:
            if parent is not None:
                parent.repeat()
            try:
                retry_name = mark(os.lstat(path))
                retry_other = (
                    retry_name if parent is None else mark(os.stat(leaf, dir_fd=parent.fd, follow_symlinks=False))
                )
            except Exception:
                self.latch.unknown("DIR_OPEN_NAME")
            if retry_name[:6] != named[:6] or retry_other[:6] != named[:6]:
                self.latch.unknown("DIR_OPEN_NAME")
            raise KnownHold("DIR_OPEN") from None
        self.retain_fd(slot, fd)
        try:
            actual = mark(os.fstat(fd))
        except Exception:
            self.latch.unknown("DIR_RETURN")
        if actual[:6] != named[:6] or not stat.S_ISDIR(actual[2]):
            self.latch.unknown("DIR_RETURN")
        slot.initial = actual
        self.retain_identity(actual)
        slot.repeat()
        self.directories[path] = slot
        return slot

    def names(self, chain, cap):
        self.latch.guard()
        need(type(cap) is int and 0 <= cap <= 8, "DIR_NAMES_CAP")
        chain.repeat()
        try:
            iterator = os.scandir(chain.fd)
        except OSError:
            raise KnownHold("DIR_SCAN_OPEN") from None
        self.iterators.append(iterator)
        if type(iterator).__name__ != "ScandirIterator" or type(iterator).__module__ != "posix":
            self.latch.unknown("DIR_SCAN_RETURN")
        names = set()
        overflow = False
        try:
            for row in iterator:
                if type(row) is not os.DirEntry or not leaf_ok(row.name) or row.name in names:
                    overflow = True
                    break
                if len(names) >= cap:
                    overflow = True
                    break
                names.add(row.name)
        except Exception:
            self.latch.unknown("DIR_SCAN_READ")
        chain.repeat()
        try:
            if iterator.close() is not None:
                self.latch.unknown("DIR_SCAN_CLOSE")
            try:
                next(iterator)
            except StopIteration:
                pass
            else:
                self.latch.unknown("DIR_SCAN_CLOSE")
        except OwnerUnknown:
            raise
        except Exception:
            self.latch.unknown("DIR_SCAN_CLOSE")
        chain.repeat()
        # CPython scandir owns a borrowed iterator descriptor. Future caller
        # also independently checks exact descriptor roster after this core.
        self.iterators.remove(iterator)
        need(not overflow, "DIR_ROSTER")
        return names

    def reserve_file(self, chain, name):
        self.latch.guard()
        need(leaf_ok(name) and (chain.path, name) not in self.file_reservations, "FILE_RESERVE")
        chain.repeat()
        self.file_reservations.add((chain.path, name))

    def open_file(self, chain, name, output=False):
        self.latch.guard()
        need(
            type(output) is bool
            and leaf_ok(name)
            and len(self.slots) < 64
            and (chain.path, name) in self.file_reservations,
            "FILE_ROLE",
        )
        chain.repeat()
        slot = FileSlot(self, chain, name, output)
        self.slots.append(slot)
        try:
            prior = mark(os.stat(name, dir_fd=chain.fd, follow_symlinks=False))
        except OSError as error:
            if output and error.errno == errno.ENOENT:
                prior = None
            else:
                raise KnownHold("FILE_PREOPEN") from None
        if output:
            need(prior is None, "OUTPUT_PREEXISTS")
        else:
            need(
                prior is not None
                and stat.S_ISREG(prior[2])
                and (prior[3], prior[4]) == self.owner
                and prior[5] == 1
                and not prior[2] & 0o7022
                and 0 < prior[6] <= CAP,
                "FILE_PREOPEN",
            )
        try:
            fd = (
                os.open(name, OUT_FLAGS, 0o600, dir_fd=chain.fd)
                if output
                else os.open(name, READ_FLAGS, dir_fd=chain.fd)
            )
        except OSError:
            chain.repeat()
            try:
                failed_name = mark(os.stat(name, dir_fd=chain.fd, follow_symlinks=False))
            except OSError as error:
                if output and error.errno == errno.ENOENT:
                    chain.repeat()
                    raise KnownHold("OUTPUT_NOT_CREATED") from None
                self.latch.unknown("FILE_OPEN_NAME")
            except Exception:
                self.latch.unknown("FILE_OPEN_NAME")
            # O_CREAT returned no owned fd; a named file is not proof of no creation.
            if output or failed_name != prior:
                self.latch.unknown("FILE_OPEN_NAME")
            chain.repeat()
            raise KnownHold("FILE_OPEN") from None
        self.retain_fd(slot, fd)
        try:
            row = mark(os.fstat(fd))
        except Exception:
            self.latch.unknown("FILE_RETURN")
        if (
            not stat.S_ISREG(row[2])
            or (row[3], row[4]) != self.owner
            or row[5] != 1
            or row[2] & 0o7022
            or (output and (stat.S_IMODE(row[2]) != 0o600 or row[6] != 0))
            or (not output and row != prior)
        ):
            self.latch.unknown("FILE_RETURN")
        slot.initial = row
        slot.expected = row
        self.retain_identity(row)
        slot.repeat(row)
        try:
            if fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB) is not None:
                self.latch.unknown("FILE_LOCK")
        except OwnerUnknown:
            raise
        except Exception:
            self.latch.unknown("FILE_LOCK")
        slot.repeat(row)
        self.file_reservations.remove((chain.path, name))
        return slot

    def retire_known(self):
        self.latch.guard()
        if self.iterators:
            self.latch.unknown("ITERATOR_OWNER")
        for slot in reversed(self.slots):
            if slot.fd is not None:
                slot.retire()
        if self.open_fds:
            self.latch.unknown("RETIRE_ROSTER")
        return self.closed_count


class PairOwner:
    """A per-attempt owner; retain this object on UNKNOWN until process exit.

    No __del__, cleanup, unlink, retry, network, scanner, or CLI. Authority to
    call is external: exact sealed first-party actor/q, ordinary predecessor,
    stock, actual current event and private stage separately qualified.
    """

    def __init__(self, actor, stage, manifest, notice, deadline):
        self.latch = Latch()
        self.seq = PairSequence(self.latch)
        self.ledger = None
        self.actor = actor
        self.stage = stage
        self.manifest = manifest
        self.notice = notice
        self.deadline = deadline
        self.started = False
        self.used = False
        self.a = None
        self.b = None
        self.active = None
        self.producer = None
        self.phase = "PRECHECK"
        self.known_types = (KnownHold,)
        self.actor_binding = None

    def bind_actor(self):
        need(
            type(self.actor) is types.ModuleType and self.actor.__name__ == "semgrep_active_wcmatch_held",
            "ACTOR_AUTHORITY",
        )
        ad = self.actor.__dict__
        q = ad.get("q")
        need(type(q) is types.ModuleType and q.__name__ == "semgrep_active_wcmatch_qualification", "ACTOR_AUTHORITY")
        qd = q.__dict__
        functions = (
            ad.get("verify_producer"),
            ad.get("observe_candidate"),
            ad.get("verify_candidate"),
            qd.get("derive_exact_active"),
        )
        holds = (ad.get("Hold"), qd.get("Hold"), qd.get("MemberHold"), qd.get("NoticeHold"))
        need(
            all(type(fn) is types.FunctionType for fn in functions)
            and all(type(t) is type and issubclass(t, ValueError) for t in holds),
            "ACTOR_AUTHORITY",
        )
        self.known_types = (KnownHold,) + holds
        guarded = ad.get("GuardedStream")
        names = ("__init__", "_gate", "tell", "seek", "read", "write", "flush", "seekable", "readable", "writable")
        need(
            type(guarded) is type and all(type(guarded.__dict__.get(n)) is types.FunctionType for n in names),
            "ACTOR_AUTHORITY",
        )
        self.actor_binding = (q, functions, holds, guarded, tuple((n, guarded.__dict__[n]) for n in names))

    def repeat_actor(self):
        self.latch.guard()
        if self.actor_binding is None:
            self.latch.unknown("ACTOR_BINDING")
        q, functions, holds, guarded, methods = self.actor_binding
        ad = self.actor.__dict__
        qd = q.__dict__
        now_f = (
            ad.get("verify_producer"),
            ad.get("observe_candidate"),
            ad.get("verify_candidate"),
            qd.get("derive_exact_active"),
        )
        now_h = (ad.get("Hold"), qd.get("Hold"), qd.get("MemberHold"), qd.get("NoticeHold"))
        if (
            ad.get("q") is not q
            or ad.get("GuardedStream") is not guarded
            or not all(guarded.__dict__.get(n) is fn for n, fn in methods)
            or not all(a is b for a, b in zip(now_f, functions, strict=True))
            or not all(a is b for a, b in zip(now_h, holds, strict=True))
        ):
            self.latch.unknown("ACTOR_BINDING")

    def result(self, state, reason, receipt=None):
        # Fixed stage and reason only; never raw wheel/report/exception bytes.
        value = {
            "state": state,
            "phase": self.phase,
            "reason": reason,
            "bAdmission": self.seq.b_admitted,
            "ownerUnknown": self.latch.reason is not None,
            "knownLocalClose": self.latch.reason is None
            and (
                self.ledger is None
                or (
                    not self.ledger.open_fds
                    and not self.ledger.iterators
                    and self.ledger.returned_count == self.ledger.closed_count
                )
            ),
            "returnedSlots": 0 if self.ledger is None else self.ledger.returned_count,
            "knownSlots": 0 if self.ledger is None else self.ledger.closed_count,
            "receipt": receipt,
            "candidateExport": False,
            "supplierExecution": False,
            "install": False,
            "provider": False,
            "activation": False,
            "successor": False,
        }
        return value

    def exact_pair(self, a, am, b, bm):
        self.latch.guard()
        need(am[6] == bm[6], "PAIR_EXTENT")
        a.repeat(am)
        b.repeat(bm)
        need(a.stream.seek(0) == b.stream.seek(0) == 0, "PAIR_SEEK")
        left = am[6]
        while left:
            self.latch.guard()
            need(time.monotonic() < self.deadline, "DEADLINE")
            n = min(left, BLOCK)
            aa = a.stream.read(n)
            bb = b.stream.read(n)
            need(type(aa) is bytes and type(bb) is bytes and len(aa) == len(bb) == n and aa == bb, "PAIR_BYTES")
            left -= n
        need(a.stream.read(1) == b.stream.read(1) == b"", "PAIR_EOF")
        a.repeat(am)
        b.repeat(bm)

    def observe(self):
        self.latch.guard()
        need(not self.used, "PAIR_ONCE")
        self.used = True
        try:
            self.bind_actor()
            need(
                type(self.stage) is str
                and re.fullmatch(re.escape(TEMP) + r"/flitz-semgrep-wcmatch-pair-[A-Za-z0-9]{8}", self.stage)
                is not None
                and type(self.deadline) is float
                and time.monotonic() < self.deadline <= time.monotonic() + 120.0
                and pin(self.manifest) == MANIFEST_PIN
                and pin(self.notice) == NOTICE_PIN,
                "PAIR_PRECHECK",
            )
            uid = os.getuid()
            gid = os.getgid()
            need(
                type(uid) is int and type(gid) is int and uid == os.geteuid() > 0 and gid == os.getegid() > 0,
                "OWNER_CONTEXT",
            )
            for role, cap in (
                (resource.RLIMIT_AS, 768 * MIB),
                (resource.RLIMIT_CPU, 20),
                (resource.RLIMIT_FSIZE, CAP),
                (resource.RLIMIT_NOFILE, 128),
                (resource.RLIMIT_CORE, 0),
            ):
                limits = resource.getrlimit(role)
                need(
                    type(limits) is tuple
                    and len(limits) == 2
                    and all(type(v) is int and 0 <= v <= cap for v in limits)
                    and limits[0] <= limits[1],
                    "RESOURCE_LIMITS",
                )
            self.ledger = Ledger(self.latch, uid, gid)
            ledger = self.ledger
            self.phase = "DIRECTORIES"
            dist = ledger.directory(ACTIVE_DIR)
            stage = ledger.directory(self.stage)
            a_dir = ledger.directory(self.stage + "/a")
            b_dir = ledger.directory(self.stage + "/b")
            home = ledger.directory(self.stage + "/home")
            tmp = ledger.directory(self.stage + "/tmp")
            for item in (stage, a_dir, b_dir, home, tmp):
                m = item.repeat()
                need((m[3], m[4]) == ledger.owner and stat.S_IMODE(m[2]) == 0o700, "PRIVATE_DIR")
            try:
                disk = os.fstatvfs(stage.fd)
            except Exception:
                self.latch.unknown("DISK_OBSERVE")
            stage.repeat()
            need(
                type(disk) is os.statvfs_result
                and type(disk.f_bavail) is int
                and type(disk.f_frsize) is int
                and 0 < disk.f_frsize <= MIB
                and disk.f_bavail >= 0
                and disk.f_bavail * disk.f_frsize >= 2 * 1024 * MIB,
                "DISK_BOUND",
            )
            need(
                ledger.names(stage, 4) == {"a", "b", "home", "tmp"}
                and ledger.names(a_dir, 0) == set()
                and ledger.names(b_dir, 0) == set()
                and ledger.names(home, 0) == set()
                and ledger.names(tmp, 0) == set()
                and ledger.names(dist, 2) == {ACTIVE, "receipt.json"},
                "DIR_ROSTER",
            )
            self.seq.reserve_b()
            ledger.reserve_file(b_dir, CANDIDATE)  # logical only, no B open
            ledger.reserve_file(dist, ACTIVE)
            ledger.reserve_file(dist, "receipt.json")
            self.phase = "ACTIVE_AUTHORITY"
            self.active = ledger.open_file(dist, ACTIVE)
            self.producer = ledger.open_file(dist, "receipt.json")
            self.started = True
            producer_hash, producer_body = self.producer.digest(
                self.producer.initial, self.deadline, collect=True, cap=4096
            )
            self.repeat_actor()
            self.actor_binding[1][0](self.manifest, producer_body)
            self.repeat_actor()
            need(self.active.digest(self.active.initial, self.deadline)[0] == ACTIVE_SHA, "ACTIVE_PIN")
            self.seq.admit_a()
            self.phase = "A_CREATE"
            ledger.reserve_file(a_dir, CANDIDATE)
            self.a = ledger.open_file(a_dir, CANDIDATE, True)
            self.phase = "A_DERIVE"
            self.repeat_actor()
            row_a, mark_a = self.actor_binding[1][1](self.active, self.a, self.notice, self.deadline)
            self.repeat_actor()
            need(
                self.active.digest(self.active.initial, self.deadline)[0] == ACTIVE_SHA
                and self.producer.digest(self.producer.initial, self.deadline, collect=True, cap=4096)
                == (producer_hash, producer_body)
                and self.a.digest(mark_a, self.deadline)[0] == row_a["candidate_sha256"]
                and ledger.names(a_dir, 1) == {CANDIDATE}
                and ledger.names(b_dir, 0) == set(),
                "FIRST_REPEAT",
            )
            self.seq.verify_a()
            self.seq.admit_b()
            self.phase = "B_CREATE"
            self.b = ledger.open_file(b_dir, CANDIDATE, True)
            if len({self.active.initial[:2], self.a.initial[:2], self.b.initial[:2]}) != 3:
                self.latch.unknown("PAIR_ALIAS")
            self.phase = "B_DERIVE"
            self.repeat_actor()
            row_b, mark_b = self.actor_binding[1][1](self.active, self.b, self.notice, self.deadline)
            self.repeat_actor()
            self.phase = "PAIR_COMPARE"
            need(type(row_a) is dict and type(row_b) is dict and row_a == row_b, "PAIR_RECEIPT")
            self.exact_pair(self.a, mark_a, self.b, mark_b)
            need(
                self.active.digest(self.active.initial, self.deadline)[0] == ACTIVE_SHA
                and self.producer.digest(self.producer.initial, self.deadline, collect=True, cap=4096)
                == (producer_hash, producer_body)
                and self.a.digest(mark_a, self.deadline)[0]
                == self.b.digest(mark_b, self.deadline)[0]
                == row_a["candidate_sha256"]
                and ledger.names(dist, 2) == {ACTIVE, "receipt.json"}
                and ledger.names(stage, 4) == {"a", "b", "home", "tmp"}
                and ledger.names(a_dir, 1) == ledger.names(b_dir, 1) == {CANDIDATE}
                and ledger.names(home, 0) == ledger.names(tmp, 0) == set(),
                "PAIR_REPEAT",
            )
            self.seq.verify_pair()
            self.repeat_actor()
            need(not ledger.file_reservations, "RESERVATION_ROSTER")
            self.phase = "RETIRE"
            ledger.retire_known()
            self.phase = "COMPLETE"
            return self.result("PAIR_CORE_OBSERVED", "EXACT_PAIR", row_a)
        except Exception as error:
            # ZIP finalization may substitute its own error: latch dominates.
            if self.latch.reason is not None:
                return self.result("INNER_OWNER_UNKNOWN79", self.latch.reason)
            if type(error) not in self.known_types:
                try:
                    self.latch.unknown("UNEXPECTED_OWNER")
                except OwnerUnknown:
                    return self.result("INNER_OWNER_UNKNOWN79", self.latch.reason)
            try:
                if self.actor_binding is not None:
                    self.repeat_actor()
                if self.ledger is not None:
                    self.ledger.retire_known()
            except OwnerUnknown:
                return self.result("INNER_OWNER_UNKNOWN79", self.latch.reason)
            except Exception:
                try:
                    self.latch.unknown("RETIRE_UNKNOWN")
                except OwnerUnknown:
                    return self.result("INNER_OWNER_UNKNOWN79", self.latch.reason)
            return self.result("KNOWN_HOLD78", "DATA_OR_PREOPEN_HOLD")
