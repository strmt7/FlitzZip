"""Private direct-owner receiver and closed result grammar for R3.

No Popen creation, CLI entry, signal, supplier execution, or actual launch.
A future independently qualified carrier must create the exact one direct
child (stdin DEVNULL, stdout/stderr PIPE, bufsize=0, isolated clean environment,
closed inherited descriptor/source roster, resource/audit/stock authority) and
retain this owner through process exit. An already-returned Popen is NOT proof
of caller authority; this module cannot authenticate a launch. Do not call
receive() before that independent carrier qualification. Unknown stops all
explicit owner operations; only process exit may retire an unresolved graph.
"""

import errno
import io
import json
import os
import re
import selectors
import signal
import stat
import subprocess
import time

CAP = 8192
MIB = 1024**2
MARKER = b"FLITZ_SEMGREP_R3_PAIR_CORE "
ACTIVE_SHA = "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
CANDIDATE = "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl"
NOTICE_SHA = "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331"
PHASES = frozenset(
    (
        "PRECHECK",
        "DIRECTORIES",
        "ACTIVE_AUTHORITY",
        "A_CREATE",
        "A_DERIVE",
        "B_CREATE",
        "B_DERIVE",
        "PAIR_COMPARE",
        "RETIRE",
        "COMPLETE",
    )
)
UNKNOWN_REASONS = frozenset(
    (
        "DIR_NAME",
        "DIR_SLOT",
        "DIR_REPEAT",
        "DIR_POST_NAME",
        "DIR_CLOSE",
        "FILE_TELL",
        "FILE_SEEK",
        "FILE_READ",
        "FILE_READ_POSITION",
        "FILE_WRITE",
        "FILE_ZERO_WRITE",
        "FILE_WRITE_POSITION",
        "FILE_SLOT",
        "FILE_NAME",
        "FILE_IDENTITY",
        "FILE_REPEAT",
        "FILE_MUTATION",
        "DIGEST_EOF",
        "FILE_POST_NAME",
        "FILE_CLOSE",
        "FD_RETURN",
        "FD_INHERIT",
        "FD_ALIAS",
        "RETIRE_ROSTER",
        "DIR_OPEN_NAME",
        "DIR_RETURN",
        "DIR_SCAN_RETURN",
        "DIR_SCAN_READ",
        "DIR_SCAN_CLOSE",
        "FILE_OPEN_NAME",
        "FILE_RETURN",
        "FILE_LOCK",
        "ITERATOR_OWNER",
        "ACTOR_BINDING",
        "DISK_OBSERVE",
        "PAIR_ALIAS",
        "UNEXPECTED_OWNER",
        "RETIRE_UNKNOWN",
    )
)
KEYS = frozenset(
    (
        "state",
        "phase",
        "reason",
        "bAdmission",
        "ownerUnknown",
        "knownLocalClose",
        "returnedSlots",
        "knownSlots",
        "receipt",
        "candidateExport",
        "supplierExecution",
        "install",
        "provider",
        "activation",
        "successor",
    )
)
ROW_KEYS = frozenset(
    (
        "candidate_filename",
        "candidate_bytes",
        "members",
        "unchanged_members",
        "edited_metadata_members",
        "added_notice_members",
        "publisher_notice_bytes",
        "publisher_notice_sha256",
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
    )
)
FALSE_KEYS = ("candidateExport", "supplierExecution", "install", "provider", "activation", "successor")


class Shape(ValueError):
    pass


def need(ok):
    if ok is not True:
        raise Shape()


def unique(pairs):
    out = {}
    for key, value in pairs:
        need(type(key) is str and key not in out)
        out[key] = value
    return out


def canonical(value):
    return json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def bounded_int(value, low, high):
    return type(value) is int and low <= value <= high


def digest(value):
    return type(value) is str and re.fullmatch(r"[0-9a-f]{64}", value) is not None


def candidate_row(row):
    need(type(row) is dict and set(row) == ROW_KEYS)
    for key in ("candidate_bytes", "source_bytes", "engine_bytes"):
        need(bounded_int(row[key], 1, 512 * MIB))
    need(
        bounded_int(row["members"], 5, 4096)
        and bounded_int(row["unchanged_members"], 1, 4092)
        and row["members"] == row["unchanged_members"] + 4
    )
    for key, value in (
        ("edited_metadata_members", 3),
        ("added_notice_members", 1),
        ("publisher_notice_bytes", 26526),
        ("engine_mode", 0o100755),
    ):
        need(type(row[key]) is int and row[key] == value)
    need(
        all(
            type(row[k]) is str and row[k] == v
            for k, v in (
                ("candidate_filename", CANDIDATE),
                ("publisher_notice_sha256", NOTICE_SHA),
                ("source_sha256", ACTIVE_SHA),
                ("wcmatch", "13.0.2"),
                ("bracex", "3.4"),
                ("target_python", "3.14.8"),
                ("supplier_execution", "NO"),
                ("install", "NO"),
                ("activation", "NO"),
                ("successor", "NO"),
            )
        )
    )
    need(
        digest(row["candidate_sha256"])
        and type(row["engine_record_digest"]) is str
        and re.fullmatch(r"sha256=[A-Za-z0-9_-]{43}", row["engine_record_digest"]) is not None
    )
    need(row["engine_bytes"] <= row["source_bytes"] and row["engine_bytes"] <= row["candidate_bytes"])


def decode_child(rc, stdout, stderr):
    """Only a known-retired direct child with dual known capture close may use this."""
    need(
        type(rc) is int
        and rc in (0, 78, 79)
        and type(stdout) is bytes
        and type(stderr) is bytes
        and stderr == b""
        and 0 < len(stdout) <= CAP
        and stdout.startswith(MARKER)
    )
    lines = stdout.split(b"\n")
    need(len(lines) == 2 and lines[1] == b"" and b"\r" not in lines[0])
    raw = lines[0][len(MARKER) :]
    need(all(32 <= b <= 126 for b in raw))
    try:
        obj = json.loads(raw, object_pairs_hook=unique, parse_constant=lambda _: None)
        need(canonical(obj) == raw)
    except (ValueError, TypeError, UnicodeError, RecursionError, OverflowError) as error:
        raise Shape() from error
    need(type(obj) is dict and set(obj) == KEYS and all(obj[k] is False for k in FALSE_KEYS))
    need(all(type(obj[k]) is str for k in ("state", "phase", "reason")) and obj["phase"] in PHASES)
    need(type(obj["bAdmission"]) is bool and type(obj["ownerUnknown"]) is bool and type(obj["knownLocalClose"]) is bool)
    need(bounded_int(obj["returnedSlots"], 0, 64) and bounded_int(obj["knownSlots"], 0, obj["returnedSlots"]))
    if obj["phase"] in ("PRECHECK", "DIRECTORIES", "ACTIVE_AUTHORITY", "A_CREATE", "A_DERIVE"):
        need(obj["bAdmission"] is False)
    elif obj["phase"] in ("B_CREATE", "B_DERIVE", "PAIR_COMPARE", "RETIRE", "COMPLETE"):
        need(obj["bAdmission"] is True)
    if rc == 0:
        need(
            obj["state"] == "PAIR_CORE_OBSERVED"
            and obj["phase"] == "COMPLETE"
            and obj["reason"] == "EXACT_PAIR"
            and obj["ownerUnknown"] is False
            and obj["knownLocalClose"] is True
            and 0 < obj["returnedSlots"] == obj["knownSlots"]
        )
        candidate_row(obj["receipt"])
    elif rc == 78:
        need(
            obj["state"] == "KNOWN_HOLD78"
            and obj["phase"] != "COMPLETE"
            and obj["reason"] == "DATA_OR_PREOPEN_HOLD"
            and obj["ownerUnknown"] is False
            and obj["knownLocalClose"] is True
            and obj["returnedSlots"] == obj["knownSlots"]
            and obj["receipt"] is None
        )
    else:
        need(
            obj["state"] == "INNER_OWNER_UNKNOWN79"
            and obj["phase"] != "COMPLETE"
            and obj["reason"] in UNKNOWN_REASONS
            and obj["ownerUnknown"] is True
            and obj["knownLocalClose"] is False
            and obj["receipt"] is None
        )
    return obj


def encode_child(value):
    """Fixed child wire; caller owns process and writes only this canonical marker."""
    need(type(value) is dict and type(value.get("state")) is str)
    rc = {"PAIR_CORE_OBSERVED": 0, "KNOWN_HOLD78": 78, "INNER_OWNER_UNKNOWN79": 79}.get(value["state"])
    need(type(rc) is int)
    wire = MARKER + canonical(value) + b"\n"
    decode_child(rc, wire, b"")
    return rc, wire


def classify(direct_known, capture_known, rc, stdout, stderr):
    """Primitive terminal observation; never inspect capture when ownership is unknown."""
    need(type(direct_known) is bool and type(capture_known) is bool)
    if direct_known is False:
        need(capture_known is False and rc is None and stdout is None and stderr is None)
        return {
            "state": "OUTER_OWNER_UNKNOWN79",
            "outerKnownRetired": False,
            "captureCloseKnown": False,
            "naturalRc": None,
            "innerSticky": "UNASSESSED",
            "receipt": None,
            "successor": False,
        }
    need(type(rc) is int and 0 <= rc <= 255)
    base = {
        "outerKnownRetired": True,
        "captureCloseKnown": capture_known,
        "naturalRc": rc,
        "innerSticky": "UNASSESSED",
        "receipt": None,
        "successor": False,
    }
    if capture_known is False:
        need(stdout is None and stderr is None)
        return dict(base, state="OUTER_CAPTURE_UNKNOWN79")
    try:
        value = decode_child(rc, stdout, stderr)
    except Shape:
        return dict(base, state="CHILD_RESULT_UNKNOWN79")
    if rc == 79:
        return dict(base, state="CHILD_OWNER_UNKNOWN79", innerSticky=True)
    if rc == 78:
        return dict(base, state="HOLD78", innerSticky=False)
    return dict(base, state="PAIR_CORE_OBSERVED", innerSticky=False, receipt=value["receipt"])


class TransportUnknown(RuntimeError):
    pass


def owner_need(ok):
    if ok is not True:
        raise TransportUnknown()


def pipe_mark(fd):
    row = os.fstat(fd)
    owner_need(type(row) is os.stat_result and stat.S_ISFIFO(row.st_mode))
    return (row.st_dev, row.st_ino, row.st_mode, row.st_uid, row.st_gid)


def wait_witness(value, pid):
    return (
        type(value) is os.waitid_result
        and type(pid) is int
        and pid > 0
        and all(type(v) is int for v in (value.si_pid, value.si_signo, value.si_code, value.si_status))
        and value.si_pid == pid
        and value.si_signo == int(signal.SIGCHLD)
        and value.si_code == os.CLD_EXITED
        and 0 <= value.si_status <= 255
    )


def closed_fd(fd):
    try:
        os.fstat(fd)
    except OSError as error:
        owner_need(error.errno == errno.EBADF)
    else:
        raise TransportUnknown()


class DirectOwner:
    """Retain direct Popen and its returned slots. No destructor or successor."""

    def __init__(self, process):
        self.process = process  # returned owner retained even before qualification
        self.pidfd = None
        self.pidfd_started = False
        self.pidfd_returned = False
        self.pidfd_raw = None
        self.selector = None
        self.selector_started = False
        self.selector_returned = False
        self.selector_raw = None
        self.selector_fd_returned = False
        self.selector_fd_raw = None
        self.waitid_started = False
        self.waitid_returned = False
        self.waitid_raw = None
        self.pipe_returns = []
        self.pipes = []
        self.buffers = [bytearray(), bytearray()]
        self.eof = [False, False]
        self.keys = {}
        self.natural = None
        self.unknown = False
        self.used = False
        self.capture_known = False

    def guard(self):
        owner_need(not self.unknown)

    def register(self, fd, data):
        self.guard()
        owner_need(type(fd) is int and os.get_inheritable(fd) is False)
        key = self.selector.register(fd, selectors.EVENT_READ, data)
        owner_need(
            type(key) is selectors.SelectorKey
            and type(key.fd) is int
            and key.fd == fd
            and type(key.fileobj) is int
            and key.fileobj == fd
            and type(key.events) is int
            and key.events == selectors.EVENT_READ
            and type(key.data) is str
            and key.data == data
            and fd not in self.keys
        )
        self.keys[fd] = key

    def remove(self, fd):
        self.guard()
        key = self.selector.unregister(fd)
        owner_need(key is self.keys.get(fd))
        del self.keys[fd]

    def receive(self, deadline):
        """Single direct natural event; bounded capture, exact known retirement.

        deadline is the independently frozen direct-wall deadline, <=150s away.
        A future carrier must still prove sole direct child and clean stock.
        Do not use any Popen context manager or destructor-based owner proof.
        """
        self.guard()
        owner_need(not self.used)
        self.used = True
        try:
            p = self.process
            owner_need(type(deadline) is float and time.monotonic() < deadline <= time.monotonic() + 150.0)
            owner_need(
                type(p) is subprocess.Popen
                and type(p.pid) is int
                and p.pid > 0
                and p.returncode is None
                and p.stdin is None
                and type(p.stdout) is io.FileIO
                and type(p.stderr) is io.FileIO
                and p.stdout is not p.stderr
            )
            for _i, stream in enumerate((p.stdout, p.stderr)):
                returned = {"stream": stream, "seen": False, "raw": None}
                self.pipe_returns.append(returned)
                fd = stream.fileno()
                returned["raw"] = fd
                returned["seen"] = True
                owner_need(
                    type(fd) is int
                    and fd >= 3
                    and stream.closed is False
                    and all(fd != saved[1] for saved in self.pipes)
                    and os.get_inheritable(fd) is False
                )
                self.pipes.append((stream, fd, pipe_mark(fd)))
                owner_need(os.set_blocking(fd, False) is None and os.get_blocking(fd) is False)
            self.pidfd_started = True
            raw_pidfd = os.pidfd_open(p.pid, 0)
            self.pidfd_raw = raw_pidfd
            self.pidfd_returned = True
            owner_need(
                type(raw_pidfd) is int
                and raw_pidfd >= 3
                and all(raw_pidfd != saved[1] for saved in self.pipes)
                and os.get_inheritable(raw_pidfd) is False
            )
            self.pidfd = raw_pidfd
            self.selector_started = True
            raw_selector = selectors.DefaultSelector()
            self.selector_raw = raw_selector
            self.selector_returned = True
            owner_need(type(raw_selector) is selectors.EpollSelector)
            epfd = raw_selector.fileno()
            self.selector_fd_raw = epfd
            self.selector_fd_returned = True
            owner_need(
                type(epfd) is int
                and epfd >= 3
                and epfd != self.pidfd
                and all(epfd != saved[1] for saved in self.pipes)
                and os.get_inheritable(epfd) is False
            )
            self.selector = raw_selector
            self.register(self.pidfd, "PID")
            self.register(self.pipes[0][1], "OUT")
            self.register(self.pipes[1][1], "ERR")
            while self.natural is None or not all(self.eof):
                self.guard()
                remaining = deadline - time.monotonic()
                owner_need(remaining > 0 and os.get_inheritable(epfd) is False)
                events = self.selector.select(remaining)
                owner_need(type(events) is list and 0 < len(events) <= len(self.keys) and time.monotonic() < deadline)
                seen = set()
                for event in events:
                    self.guard()
                    owner_need(time.monotonic() < deadline and type(event) is tuple and len(event) == 2)
                    key, mask = event
                    owner_need(
                        type(key) is selectors.SelectorKey
                        and type(mask) is int
                        and mask == selectors.EVENT_READ
                        and key is self.keys.get(key.fd)
                        and key.fd not in seen
                    )
                    seen.add(key.fd)
                    if key.data == "PID":
                        owner_need(
                            self.natural is None and p.returncode is None and os.get_inheritable(self.pidfd) is False
                        )
                        self.waitid_started = True
                        info = os.waitid(os.P_PIDFD, self.pidfd, os.WEXITED | os.WNOWAIT | os.WNOHANG)
                        self.waitid_raw = info
                        self.waitid_returned = True
                        owner_need(wait_witness(info, p.pid) and time.monotonic() < deadline)
                        code = p.wait(timeout=0)
                        owner_need(
                            type(code) is int
                            and code == info.si_status
                            and type(p.returncode) is int
                            and p.returncode == code
                        )
                        self.natural = code
                        owner_need(time.monotonic() < deadline)
                        self.remove(self.pidfd)
                    else:
                        owner_need(key.data in ("OUT", "ERR"))
                        i = 0 if key.data == "OUT" else 1
                        stream, fd, original = self.pipes[i]
                        current_fd = stream.fileno()
                        owner_need(
                            fd == key.fd
                            and not self.eof[i]
                            and stream.closed is False
                            and type(current_fd) is int
                            and current_fd == fd
                            and os.get_inheritable(fd) is False
                            and pipe_mark(fd) == original
                        )
                        # Stream capture only, no interpretation before dual known close.
                        count = CAP + 1 - len(self.buffers[i])
                        owner_need(0 < count <= CAP + 1)
                        body = os.read(fd, count)
                        owner_need(type(body) is bytes and len(body) <= count and pipe_mark(fd) == original)
                        if body:
                            self.buffers[i].extend(body)
                            owner_need(len(self.buffers[i]) <= CAP)
                        else:
                            self.eof[i] = True
                            self.remove(fd)
            owner_need(
                not self.keys
                and len(self.selector.get_map()) == 0
                and self.natural is not None
                and all(self.eof)
                and time.monotonic() < deadline
            )
            # Exact direct retirement and both EOF are prerequisites to closure.
            owner_need(
                time.monotonic() < deadline and os.get_inheritable(epfd) is False and self.selector.close() is None
            )
            closed_fd(epfd)
            owner_need(
                time.monotonic() < deadline and os.get_inheritable(self.pidfd) is False and os.close(self.pidfd) is None
            )
            closed_fd(self.pidfd)
            self.pidfd = None
            for stream, fd, original in reversed(self.pipes):
                owner_need(time.monotonic() < deadline)
                current_fd = stream.fileno()
                owner_need(
                    stream.closed is False
                    and type(current_fd) is int
                    and current_fd == fd
                    and os.get_inheritable(fd) is False
                    and pipe_mark(fd) == original
                )
                owner_need(time.monotonic() < deadline and stream.close() is None and stream.closed is True)
                closed_fd(fd)
                try:
                    stream.fileno()
                except ValueError:
                    pass
                else:
                    raise TransportUnknown()
            self.capture_known = True
            if time.monotonic() >= deadline:
                return {
                    "state": "OUTER_KNOWN_CLOSED_DEADLINE_HOLD78",
                    "outerKnownRetired": True,
                    "captureCloseKnown": True,
                    "naturalRc": self.natural,
                    "innerSticky": "UNASSESSED",
                    "receipt": None,
                    "successor": False,
                }
            return classify(True, True, self.natural, bytes(self.buffers[0]), bytes(self.buffers[1]))
        except Exception:
            self.unknown = True
            # No signal, poll, wait, close, output interpretation, or successor.
            if self.capture_known:
                # Transport closure remains known if pure result interpretation failed.
                return classify(True, True, self.natural, b"", b"")
            return classify(self.natural is not None, False, self.natural, None, None)
