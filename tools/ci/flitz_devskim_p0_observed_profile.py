"""Private dormant, unprivileged DevSkim P0 read-only observation source.
No writer, privilege, provider, SDK, archive, installer, subprocess or live CLI.
Future hosted stock/event/profile must be separately qualified and bound; this
source cannot mint actual privilege or initial namespace/root ACL authority.
"""

import errno
import hashlib
import os
import re
import stat

LIVE_PROFILE = None
U32 = (1 << 32) - 1
U64 = (1 << 64) - 1
MID = (1 << 31) - 1
DISK_MIN = 2147483648
CHUNK = 4096
PROC_LIMITS = {
    "mountinfo": (1048576, 512),
    "status": (65536, 32),
    "uid_map": (4096, 8),
    "gid_map": (4096, 8),
    "root_fdinfo": (4096, 8),
    "opt_fdinfo": (4096, 8),
}
READ_CAP = 2260992
REQUEST_CAP = 4718592
CALL_CAP = 1152
XATTR_CAP = 65536
XATTR_NAMES = ("system.posix_acl_access", "system.posix_acl_default", "security.capability")
DIR_FLAGS = "02700000"  # fixed x64 Linux directory fdinfo candidate; actual stock qualification separate


class Hold(ValueError):
    pass


class Unknown(RuntimeError):
    pass


def need(ok, reason):
    if ok is not True:
        raise Hold(reason)


def owner(ok, reason):
    if ok is not True:
        raise Unknown(reason)


def integer(x, low=0, high=U64):
    return type(x) is int and low <= x <= high


def decimal(s, limit=U64, zero=True):
    need(
        type(s) is str and 0 < len(s) <= 20 and re.fullmatch("0|[1-9][0-9]*" if zero else "[1-9][0-9]*", s) is not None,
        "DECIMAL",
    )
    n = int(s)
    need(n <= limit, "DECIMAL_RANGE")
    return n


def sha(raw):
    owner(type(raw) is bytes, "RAW_BYTES")
    return hashlib.sha256(raw).hexdigest()


def exact_keys(r, keys):
    return type(r) is dict and all(type(k) is str for k in r) and set(r) == set(keys)


def raw_lines(raw, cap, allow_tab=False):
    need(
        type(raw) is bytes
        and 0 < len(raw) <= cap
        and raw.endswith(b"\n")
        and all(x == 10 or (allow_tab and x == 9) or 32 <= x <= 126 for x in raw),
        "RAW_ASCII_LF",
    )
    return raw.decode("ascii").split("\n")[:-1]


def map_rows(raw):
    lines = raw_lines(raw, 4096)
    need(1 <= len(lines) <= 340, "MAP_ROSTER")
    out = []
    for line in lines:
        match = re.fullmatch(r" *([0-9]+) +([0-9]+) +([0-9]+)", line)
        need(match is not None, "MAP_FIELDS")
        a, b, c = (decimal(x, U32) for x in match.groups())
        need(line == f"{a:10d} {b:10d} {c:10d}" and c > 0 and a <= U32 - c and b <= U32 - c, "MAP_WIDTH_RANGE")
        need(
            all(a + c <= x or x + z <= a for x, _, z in out) and all(b + c <= y or y + z <= b for _, y, z in out),
            "MAP_OVERLAP",
        )
        out.append((a, b, c))
    return tuple(out)


def initial_map(raw):
    need(map_rows(raw) == ((0, 0, U32),), "MAP_NOT_EXACT_INITIAL")
    return True


def fdinfo(raw, inode):
    lines = raw_lines(raw, 4096, True)
    need(len(lines) == 4 and all(x.count(":\t") == 1 for x in lines), "FDINFO_ROSTER")
    pairs = [x.split(":\t", 1) for x in lines]
    need([x[0] for x in pairs] == ["pos", "flags", "mnt_id", "ino"], "FDINFO_FIELDS")
    v = [x[1] for x in pairs]
    need(
        decimal(v[0]) == 0 and v[1] == DIR_FLAGS and integer(inode, 1) and decimal(v[3], U64, False) == inode,
        "FDINFO_ROLE",
    )
    return decimal(v[2], MID, False)


STATUS_ROLES = ("Uid", "Gid", "Groups", "CapInh", "CapPrm", "CapEff", "CapAmb", "Threads")


def status_fields(raw):
    lines = raw_lines(raw, 65536, True)
    out = {}
    for line in lines:
        label, sep, value = line.partition(":\t")
        if label not in STATUS_ROLES:
            continue
        need(sep == ":\t" and label not in out, "STATUS_DUPLICATE")
        out[label] = value
    need(set(out) == set(STATUS_ROLES), "STATUS_MISSING")
    ids = []
    for role in ("Uid", "Gid"):
        fields = out[role].split("\t")
        need(len(fields) == 4, "STATUS_ID_ROSTER")
        values = tuple(decimal(v, U32) for v in fields)
        need(values[0] > 0 and len(set(values)) == 1, "STATUS_NONROOT_ID")
        ids.append(values)
    groups = out["Groups"]
    need(re.fullmatch(r"(?:[0-9]+ )*", groups) is not None, "STATUS_GROUPS")
    gids = tuple(decimal(v, U32) for v in groups.split(" ") if v != "")
    need(len(gids) <= 65536 and len(gids) == len(set(gids)) and 0 not in gids, "STATUS_ROOT_GROUP")
    caps = []
    for role in STATUS_ROLES[3:7]:
        v = out[role]
        need(re.fullmatch("[0-9a-f]{16}", v) is not None and int(v, 16) == 0, "STATUS_CAPS")
        caps.append(0)
    need(decimal(out["Threads"], 65536, False) == 1, "STATUS_THREADS")
    return (ids[0], ids[1], gids, tuple(caps), 1)


def namespace_id(role, value):
    need(type(role) is str and role in ("user", "mnt") and type(value) is str and len(value) <= 64, "NS_TYPE")
    m = re.fullmatch(role + r":\[([1-9][0-9]{0,19})\]", value)
    need(m is not None, "NS_ROLE")
    return decimal(m.group(1), U64, False)


ESC = {"040": " ", "011": "\t", "012": "\n", "134": "\\"}


def path_field(value):
    need(type(value) is str and 0 < len(value) <= 4096, "MOUNT_PATH")
    out = []
    i = 0
    while i < len(value):
        if value[i] != "\\":
            out.append(value[i])
            i += 1
            continue
        part = value[i + 1 : i + 4]
        need(len(part) == 3 and part in ESC, "MOUNT_ESCAPE")
        out.append(ESC[part])
        i += 4
    p = "".join(out)
    need(p == "/" or (p.startswith("/") and all(x not in ("", ".", "..") for x in p[1:].split("/"))), "MOUNT_PATH")
    return p


def mount_graph(raw):
    lines = raw_lines(raw, 1048576)
    need(1 <= len(lines) <= 4096, "MOUNT_ROSTER")
    rows = {}
    for line in lines:
        need(line.count(" - ") == 1, "MOUNT_SEPARATOR")
        before, after = line.split(" - ")
        a = before.split(" ")
        b = after.split(" ")
        need(6 <= len(a) <= 64 and len(b) == 3 and all(len(x) > 0 for x in a + b), "MOUNT_FIELDS")
        mid = decimal(a[0], MID, False)
        parent = decimal(a[1], MID, False)
        dev = a[2].split(":")
        need(len(dev) == 2 and mid not in rows, "MOUNT_ID")
        device = tuple(decimal(x, U32) for x in dev)
        root = path_field(a[3])
        point = path_field(a[4])
        need(re.fullmatch("[a-z0-9_]+", b[0]) is not None, "MOUNT_FS")
        rows[mid] = (parent, device, root, point, b[0], a[5], b[2], line.encode("ascii") + b"\n")
    return rows


def options(s):
    v = s.split(",")
    need(
        1 <= len(v) <= 128
        and len(set(v)) == len(v)
        and all(0 < len(x) <= 4096 for x in v)
        and ("rw" in v) != ("ro" in v),
        "MOUNT_OPTIONS",
    )
    return frozenset(v)


def mount_join(raw, root_mid, opt_mid, root_device, opt_device, root_inode, opt_inode, profile):
    rows = mount_graph(raw)
    need(
        integer(root_mid, 1, MID)
        and integer(opt_mid, 1, MID)
        and root_mid in rows
        and opt_mid in rows
        and integer(root_inode, 1)
        and integer(opt_inode, 1)
        and (root_device, root_inode) != (opt_device, opt_inode),
        "MOUNT_BINDING",
    )
    a, b = rows[root_mid], rows[opt_mid]
    need(
        type(profile.root_mount_row) is bytes
        and type(profile.opt_mount_row) is bytes
        and a[-1] == profile.root_mount_row
        and b[-1] == profile.opt_mount_row,
        "MOUNT_EXACT_PROFILE",
    )
    need(a[1] == root_device and b[1] == opt_device and (a[2], a[3]) == ("/", "/"), "MOUNT_ROOT_ROLE")
    need(sum(1 for v in rows.values() if v[3] == "/") == 1, "MOUNT_ROOT_STACKED")
    if root_mid == opt_mid:
        need(
            root_device == opt_device and root_inode != opt_inode and profile.opt_mount_row == profile.root_mount_row,
            "MOUNT_SHARED_ROOT",
        )
        need(not any(v[3] == "/opt" for v in rows.values()), "MOUNT_OPT_STACKED")
    else:
        need(
            (b[2], b[3]) == ("/opt", "/opt") and sum(1 for v in rows.values() if v[3] == "/opt") == 1, "MOUNT_OPT_ROLE"
        )
    for mid in (root_mid, opt_mid):
        seen = set()
        cur = mid
        while True:
            need(cur in rows and cur not in seen, "MOUNT_PARENT")
            seen.add(cur)
            row = rows[cur]
            parent = row[0]
            if parent not in rows:
                need(
                    cur == root_mid and integer(profile.outside_parent, 1, MID) and parent == profile.outside_parent,
                    "MOUNT_OUTSIDE_PARENT",
                )
                break
            cur = parent
    # Exact selected row bytes are externally qualified; never interpret an
    # unrecognized new stock row as admission. Deny ro/noexec on either layer.
    opts = options(b[5])
    sup = options(b[6])
    need("ro" not in opts and "ro" not in sup and "noexec" not in opts and "noexec" not in sup, "OPT_MOUNT_MODE")
    return "SHARED_ROOT" if root_mid == opt_mid else "EXACT_OPT_MOUNT"


def xattr_classification(get_state, present):
    need(type(get_state) is str and type(present) is bool, "XATTR_TYPE")
    if (get_state == "ENODATA" and present) or (get_state == "PRESENT" and not present):
        raise Unknown("XATTR_CONTRADICTION")
    if get_state == "ENODATA" and present is False:
        return "ENODATA_PRELIMINARY"
    if get_state == "PRESENT":
        raise Hold("XATTR_PRESENT")
    raise Hold("XATTR_UNQUALIFIED")


# Named/FD storage owner, no caller-supplied path roles. Dynamic proc pseudo
# files do not treat size/time or directory nlink as byte authority.
def mark(s, ordinary):
    owner(type(s) is os.stat_result, "STAT_TYPE")
    common = (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid)
    owner(all(integer(x) for x in common) and common[1] > 0, "STAT_RANGE")
    if ordinary:
        tail = (s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)
        owner(all(integer(x) for x in tail), "STAT_RANGE")
        return common + tail
    return common


class Ledger:
    def __init__(self):
        self.slots = []
        self.unknown = False
        self.calls = 0
        self.requested = 0
        self.accepted = 0
        self.passes = 0
        self.closed = 0
        self.read_slot = None

    def named(self, s):
        p = s["parent"]
        return os.stat(s["name"], dir_fd=p["fd"] if p is not None else None, follow_symlinks=False)

    def same(self, s):
        owner(not self.unknown and s["qualified"] is True and s["closed"] is False, "SLOT_STATE")
        if s["parent"] is not None:
            self.same(s["parent"])
        owner(
            mark(self.named(s), s["ordinary"]) == s["mark"] == mark(os.fstat(s["fd"]), s["ordinary"]), "NAMED_FD_MARK"
        )

    def acquire(self, role, name, parent, ordinary, directory):
        owner(
            not self.unknown
            and type(role) is str
            and not any(x["role"] == role for x in self.slots)
            and type(name) is str
            and name != ""
            and (parent is None or "/" not in name)
            and type(ordinary) is bool
            and type(directory) is bool,
            "SLOT_RESERVE",
        )
        if parent is not None:
            self.same(parent)
        s = {
            "role": role,
            "name": name,
            "parent": parent,
            "ordinary": ordinary,
            "directory": directory,
            "raw": None,
            "fd": None,
            "mark": None,
            "qualified": False,
            "closed": False,
        }
        self.slots.append(s)
        before = self.named(s)
        wanted = mark(before, ordinary)
        s["mark"] = wanted
        flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | (os.O_DIRECTORY if directory else 0)
        raw = os.open(name, flags, dir_fd=parent["fd"] if parent is not None else None)
        s["raw"] = raw
        owner(
            type(raw) is int
            and raw >= 3
            and os.get_inheritable(raw) is False
            and all(x is s or x["closed"] or x["fd"] != raw for x in self.slots),
            "RAW_FD",
        )
        s["fd"] = raw
        observed = os.fstat(raw)
        owner(
            mark(observed, ordinary) == wanted
            and mark(self.named(s), ordinary) == wanted
            and (stat.S_ISDIR(observed.st_mode) if directory else stat.S_ISREG(observed.st_mode)),
            "SLOT_JOIN",
        )
        s["qualified"] = True
        self.same(s)
        return s

    def read(self, s, cap, maxcalls):
        self.same(s)
        owner(
            self.read_slot is None
            and s["directory"] is False
            and type(cap) is int
            and 0 < cap <= 1048576
            and type(maxcalls) is int
            and 0 < maxcalls <= 512,
            "PROC_READ_ROLE",
        )
        slot = {
            "source": s,
            "seekEntered": True,
            "seekReturned": False,
            "seekRaw": None,
            "readEntered": False,
            "readReturned": False,
            "readRaw": None,
            "requested": 0,
            "calls": 0,
            "data": bytearray(),
            "eofKnown": False,
        }
        self.read_slot = slot
        seek = os.lseek(s["fd"], 0, os.SEEK_SET)
        slot["seekRaw"] = seek
        slot["seekReturned"] = True
        owner(type(seek) is int and seek == 0, "PROC_SEEK")
        data = slot["data"]
        calls = 0
        while True:
            self.same(s)
            req = min(CHUNK, cap + 1 - len(data))
            owner(
                0 < req <= CHUNK and calls < maxcalls and self.calls < CALL_CAP and self.requested <= REQUEST_CAP - req,
                "PROC_PRECHARGE",
            )
            calls += 1
            self.calls += 1
            self.requested += req
            slot["calls"] = calls
            slot["requested"] = req
            slot["readEntered"] = True
            slot["readReturned"] = False
            slot["readRaw"] = None
            raw = os.read(s["fd"], req)
            slot["readRaw"] = raw
            slot["readReturned"] = True
            self.same(s)
            owner(type(raw) is bytes and len(raw) <= req, "PROC_READ_RETURN")
            if raw == b"":
                slot["eofKnown"] = True
                break
            owner(len(data) <= cap - len(raw) and self.accepted <= READ_CAP - len(raw), "PROC_READ_CAP")
            self.accepted += len(raw)
            data.extend(raw)
        self.passes += 1
        self.same(s)
        owner(slot["eofKnown"] is True, "PROC_EOF")
        value = bytes(data)
        self.read_slot = None
        return value

    def repeat(self, s, role, selected=None):
        cap, n = PROC_LIMITS[role]
        a = self.read(s, cap, n)
        b = self.read(s, cap, n)
        if selected is None:
            owner(a == b, "PROC_REPEAT")
            return a

        # A first/second selected grammar transition is an ownership observation
        # contradiction, not a second known policy refusal. Dynamic unselected
        # status fields are intentionally not compared as selected authority.
        def parse(v):
            try:
                return ("VALUE", selected(v))
            except Hold as exc:
                return ("POLICY", str(exc))

        x = parse(a)
        y = parse(b)
        owner(x == y, "PROC_SELECTED_REPEAT")
        if x[0] == "POLICY":
            raise Hold(x[1])
        return x[1]

    def close_all(self):
        owner(
            not self.unknown and self.read_slot is None and all(s["qualified"] for s in self.slots), "CLOSE_AUTHORITY"
        )
        for s in reversed(self.slots):
            self.same(s)
            fd = s["fd"]
            owner(os.close(fd) is None, "CLOSE_RETURN")
            try:
                os.fstat(fd)
            except OSError as e:
                owner(e.errno == errno.EBADF, "CLOSE_ERRNO")
            else:
                raise Unknown("CLOSE_STILL_OPEN")
            if s["parent"] is not None:
                self.same(s["parent"])
            owner(mark(self.named(s), s["ordinary"]) == s["mark"], "CLOSE_POST_NAME")
            s["closed"] = True
            self.closed += 1
        owner(self.closed == len(self.slots), "CLOSE_ROSTER")


class Attempt:
    """One permanent module-owned attempt; keep any entered ledger on UNKNOWN."""

    def __init__(self):
        self.entered = False
        self.ledger = None
        self.terminal = None
        self.sticky = False

    def begin(self):
        owner(type(self.entered) is bool, "ATTEMPT_STATE")
        if self.entered:
            return None
        self.entered = True
        self.ledger = Ledger()
        return self.ledger

    def seal(self, value):
        owner(
            self.entered is True
            and type(self.sticky) is bool
            and type(value) is dict
            and type(value.get("state")) is str
            and value["state"] in ("PRELIMINARY", "HOLD78", "UNKNOWN79")
            and value.get("successor") is False,
            "ATTEMPT_TERMINAL",
        )
        if self.sticky:
            owner(self.terminal == "UNKNOWN79" and value["state"] == "UNKNOWN79", "ATTEMPT_STICKY")
            return value
        owner(self.terminal is None, "ATTEMPT_TERMINAL")
        self.terminal = value["state"]
        if self.terminal == "UNKNOWN79":
            self.sticky = True
            if self.ledger is not None:
                self.ledger.unknown = True
        return value

    def reentry(self):
        owner(self.entered is True and type(self.sticky) is bool, "ATTEMPT_NOT_ENTERED")
        if (
            self.sticky
            or self.terminal is None
            or self.terminal == "UNKNOWN79"
            or (self.ledger is not None and self.ledger.unknown)
        ):
            self.sticky = True
            self.terminal = "UNKNOWN79"
            if self.ledger is not None:
                self.ledger.unknown = True
            return result("UNKNOWN79", "P0_REENTRY_UNKNOWN", self.ledger)
        return result("HOLD78", "P0_REENTRY_KNOWN_TERMINAL", self.ledger)


P0_ATTEMPT = Attempt()


def read_namespace(ledger, slot, role):
    ledger.same(slot)
    a = os.readlink(role, dir_fd=slot["fd"])
    ledger.same(slot)
    b = os.readlink(role, dir_fd=slot["fd"])
    ledger.same(slot)
    owner(type(a) is str and type(b) is str and a == b, "NAMESPACE_REPEAT")
    return namespace_id(role, a)


def list_attrs(ledger, s):
    ledger.same(s)
    try:
        raw = os.listxattr(s["fd"])
    except OSError as exc:
        ledger.same(s)
        owner(type(exc.errno) is int, "XATTR_ERRNO")
        return ("UNQUALIFIED", exc.errno)
    ledger.same(s)
    owner(
        type(raw) is list and all(type(x) is str for x in raw) and len(raw) <= XATTR_CAP and len(set(raw)) == len(raw),
        "XATTR_LIST_TYPE",
    )
    n = 0
    for x in raw:
        extent = len(x.encode("utf-8", "strict")) + 1
        owner(extent > 1 and n <= XATTR_CAP - extent, "XATTR_LIST_CAP")
        n += extent
    return ("VALUE", frozenset(raw))


def get_attr(ledger, s, name):
    ledger.same(s)
    try:
        raw = os.getxattr(s["fd"], name)
    except OSError as e:
        ledger.same(s)
        owner(type(e.errno) is int, "XATTR_ERRNO")
        return ("ENODATA", None) if e.errno == errno.ENODATA else ("UNQUALIFIED", e.errno)
    ledger.same(s)
    owner(type(raw) is bytes and len(raw) <= XATTR_CAP, "XATTR_VALUE_CAP")
    return ("PRESENT", raw)


def xattrs(ledger, s):
    a = list_attrs(ledger, s)
    if a[0] == "UNQUALIFIED":
        owner(a == list_attrs(ledger, s), "XATTR_REPEAT")
        raise Hold("XATTR_UNQUALIFIED")
    values = {k: get_attr(ledger, s, k) for k in XATTR_NAMES}
    b = list_attrs(ledger, s)
    owner(a == b, "XATTR_REPEAT")
    again = {k: get_attr(ledger, s, k) for k in XATTR_NAMES}
    owner(values == again, "XATTR_REPEAT")
    return tuple(xattr_classification(values[k][0], k in a[1]) for k in XATTR_NAMES)


def plain_parent(ledger, s):
    ledger.same(s)
    st = os.fstat(s["fd"])
    need(
        type(st) is os.stat_result
        and st.st_uid == 0
        and st.st_gid == 0
        and stat.S_ISDIR(st.st_mode)
        and not st.st_mode & 0o7022,
        "PARENT_MODE",
    )
    need(
        os.access in os.supports_dir_fd
        and os.access in os.supports_effective_ids
        and os.access in os.supports_follow_symlinks,
        "ACCESS_SUPPORT",
    )
    parent = s["parent"]
    pfd = parent["fd"] if parent is not None else None
    real = os.access(s["name"], os.W_OK, dir_fd=pfd, effective_ids=False, follow_symlinks=False)
    eff = os.access(s["name"], os.W_OK, dir_fd=pfd, effective_ids=True, follow_symlinks=False)
    search = os.access(s["name"], os.X_OK, dir_fd=pfd, effective_ids=True, follow_symlinks=False)
    ledger.same(s)
    need(real is False and eff is False and search is True, "PARENT_ACCESS")
    attrs = xattrs(ledger, s)
    return st, attrs


def result(state, reason, ledger=None, extra=None):
    d = {
        "state": state,
        "reason": reason,
        "actualPrivilege": False,
        "actualSDK": False,
        "actualArchive": False,
        "rootAclAuthority": False,
        "writerAuthorized": False,
        "provider": False,
        "successor": False,
        "actualProcRead": False if ledger is None else ledger.calls > 0,
        "knownOwnerClose": 0 if ledger is None else ledger.closed,
    }
    if ledger is not None:
        d.update(
            readCalls=ledger.calls, requestedBytes=ledger.requested, acceptedBytes=ledger.accepted, passes=ledger.passes
        )
    if extra is not None:
        d.update(extra)
    return d


def observe(profile):
    """Dormant private source only. Future root-authorized exact stock profile separate."""
    if LIVE_PROFILE is None or profile is not LIVE_PROFILE:
        return result("HOLD78", "DORMANT_PROFILE")
    # Profile is not caller authority. Its exact source/stock/bootstrap/event
    # identity and initial-user-namespace evidence must be separately enrolled.
    try:
        ledger = P0_ATTEMPT.begin()
    except BaseException:
        return result("UNKNOWN79", "P0_RESERVE_UNKNOWN", P0_ATTEMPT.ledger)
    if ledger is None:
        return P0_ATTEMPT.reentry()
    try:
        need(
            type(profile.head) is str
            and re.fullmatch("[0-9a-f]{40}", profile.head) is not None
            and profile.head != "0" * 40
            and type(profile.run_id) is str
            and re.fullmatch("[1-9][0-9]{0,19}", profile.run_id) is not None,
            "EVENT_PROFILE",
        )
        host = os.uname()
        need(
            os.name == "posix"
            and type(host) is os.uname_result
            and host.sysname == "Linux"
            and host.machine == "x86_64",
            "HOST_PROFILE",
        )
        uid = os.getresuid()
        gid = os.getresgid()
        groups = os.getgroups()
        pid = os.getpid()
        need(
            type(uid) is tuple
            and len(uid) == 3
            and all(integer(v, 1, U32) for v in uid)
            and len(set(uid)) == 1
            and type(gid) is tuple
            and len(gid) == 3
            and all(integer(v, 1, U32) for v in gid)
            and len(set(gid)) == 1
            and type(groups) is list
            and all(integer(v, 1, U32) for v in groups)
            and len(groups) == len(set(groups))
            and integer(pid, 1, MID),
            "NONROOT_IDENTITY",
        )
        root = ledger.acquire("root", "/", None, True, True)
        opt = ledger.acquire("opt", "opt", root, True, True)
        rstat, ra = plain_parent(ledger, root)
        ostat, oa = plain_parent(ledger, opt)
        need((rstat.st_dev, rstat.st_ino) != (ostat.st_dev, ostat.st_ino), "ROOT_OPT_ALIAS")
        target = "flitz-devskim-sdk-10.0.405-" + profile.head + "-" + profile.run_id
        ledger.same(opt)
        try:
            os.stat(target, dir_fd=opt["fd"], follow_symlinks=False)
        except OSError as e:
            need(e.errno == errno.ENOENT, "TARGET_UNQUALIFIED")
        else:
            raise Hold("TARGET_PRESENT")
        ledger.same(opt)
        space = os.fstatvfs(opt["fd"])
        ledger.same(opt)
        need(
            type(space) is os.statvfs_result
            and integer(space.f_frsize, 1)
            and integer(space.f_bavail)
            and space.f_bavail <= U64 // space.f_frsize
            and space.f_bavail * space.f_frsize >= DISK_MIN,
            "DISK_PRELIMINARY",
        )
        proc = ledger.acquire("proc", "/proc", None, False, True)
        own = ledger.acquire("own", str(pid), proc, False, True)
        fd_dir = ledger.acquire("fdinfo", "fdinfo", own, False, True)
        ns_dir = ledger.acquire("namespaces", "ns", own, False, True)
        ns_user = read_namespace(ledger, ns_dir, "user")
        ns_mount = read_namespace(ledger, ns_dir, "mnt")
        # Textual namespace role alone is not initial-host authority.
        need(
            integer(profile.user_namespace_id, 1)
            and ns_user == profile.user_namespace_id
            and integer(profile.mount_namespace_id, 1)
            and ns_mount == profile.mount_namespace_id,
            "NS_PROFILE",
        )
        mi = ledger.acquire("mountinfo", "mountinfo", own, False, False)
        su = ledger.acquire("status", "status", own, False, False)
        um = ledger.acquire("uid_map", "uid_map", own, False, False)
        gm = ledger.acquire("gid_map", "gid_map", own, False, False)
        rf = ledger.acquire("root_fdinfo", str(root["fd"]), fd_dir, False, False)
        of = ledger.acquire("opt_fdinfo", str(opt["fd"]), fd_dir, False, False)
        mountinfo = ledger.repeat(mi, "mountinfo")
        status = ledger.repeat(su, "status", status_fields)
        uidmap = ledger.repeat(um, "uid_map")
        gidmap = ledger.repeat(gm, "gid_map")
        rootinfo = ledger.repeat(rf, "root_fdinfo")
        optinfo = ledger.repeat(of, "opt_fdinfo")
        need(
            status[0] == uid + (uid[1],)
            and status[1] == gid + (gid[1],)
            and tuple(sorted(status[2])) == tuple(sorted(groups)),
            "STATUS_IDENTITY_JOIN",
        )
        need(initial_map(uidmap) is True and initial_map(gidmap) is True, "USER_MAP")
        rmid = fdinfo(rootinfo, rstat.st_ino)
        omid = fdinfo(optinfo, ostat.st_ino)

        def dev(st):
            return (os.major(st.st_dev), os.minor(st.st_dev))

        relation = mount_join(mountinfo, rmid, omid, dev(rstat), dev(ostat), rstat.st_ino, ostat.st_ino, profile)
        # Final independent owner/path/namespace/xattr/target rejoin; never
        # infer root ACL absence from the unprivileged preliminary reads.
        owner(
            read_namespace(ledger, ns_dir, "user") == ns_user and read_namespace(ledger, ns_dir, "mnt") == ns_mount,
            "NS_POST_REPEAT",
        )
        try:
            _, rb = plain_parent(ledger, root)
            _, ob = plain_parent(ledger, opt)
        except Hold:
            raise Unknown("PARENT_POLICY_POST") from None
        owner(ra == rb and oa == ob, "PARENT_XATTR_POST")
        ledger.same(opt)
        try:
            os.stat(target, dir_fd=opt["fd"], follow_symlinks=False)
        except OSError as e:
            owner(e.errno == errno.ENOENT, "TARGET_POST_UNKNOWN")
        else:
            raise Unknown("TARGET_POST_PRESENT")
        ledger.same(opt)
        owner(len(ledger.slots) == 12 and ledger.passes == 12, "P0_ROSTER")
        ledger.close_all()
        return P0_ATTEMPT.seal(
            result(
                "PRELIMINARY",
                "P0_READONLY_OBSERVED_NO_PRIVILEGE",
                ledger,
                {
                    "mountRelation": relation,
                    "mountinfoSHA256": sha(mountinfo),
                    "exactFullMaps": True,
                    "userNamespaceRoleObserved": True,
                    "initialUserNamespaceProven": False,
                    "quotaProven": False,
                    "allSourceStockQualified": False,
                    "rootXattrPreliminary": True,
                    "optXattrPreliminary": True,
                    "targetAbsentObserved": True,
                },
            )
        )
    except Hold as exc:
        # Known policy refusal only if every entered source owner is qualified
        # and all exact same-owner closes succeed. Never close an unknown slot.
        try:
            ledger.close_all()
        except BaseException:
            ledger.unknown = True
            return P0_ATTEMPT.seal(result("UNKNOWN79", "OWNER_RETIRE_UNKNOWN", ledger))
        return P0_ATTEMPT.seal(result("HOLD78", str(exc), ledger))
    except BaseException:
        ledger.unknown = True
        return P0_ATTEMPT.seal(result("UNKNOWN79", "P0_OWNER_UNKNOWN", ledger))


# Separate unprivileged observation-only carrier. Existing P0 exact profile
# and privilege admission are unchanged and remain dormant. The observed data
# from one ephemeral hosted event must never be treated as future authority.
LIVE_OBSERVATION_AUTHORITY = None
OBS_ATTEMPT = Attempt()
OBS_META_PROBES = []
OBS_PARENT_PROBES = []
OBS_STOCK_ROLES = (
    ("python", "usr_bin", "python3.14"),
    ("sudo", "usr_bin", "sudo"),
    ("bash", "usr_bin", "bash"),
    ("env", "usr_bin", "env"),
    ("loader", "usr_lib_arch", "ld-linux-x86-64.so.2"),
    ("libc", "usr_lib_arch", "libc.so.6"),
    ("dotnet", "usr_share_dotnet", "dotnet"),
)
OBS_STOCK_PARENTS = (
    ("usr", "root", "usr"),
    ("usr_bin", "usr", "bin"),
    ("usr_lib", "usr", "lib"),
    ("usr_lib_arch", "usr_lib", "x86_64-linux-gnu"),
    ("usr_share", "usr", "share"),
    ("usr_share_dotnet", "usr_share", "dotnet"),
)
OBS_NAMED_CAP = 25


def observed_mount(raw, root_mid, opt_mid, root_device, opt_device, root_inode, opt_inode):
    rows = mount_graph(raw)
    owner(
        all(type(v) is tuple and len(v) == 2 and all(integer(x, 0, U32) for x in v) for v in (root_device, opt_device)),
        "OBS_MOUNT_DEVICE_TYPE",
    )
    need(
        integer(root_mid, 1, MID)
        and integer(opt_mid, 1, MID)
        and root_mid in rows
        and opt_mid in rows
        and integer(root_inode, 1)
        and integer(opt_inode, 1)
        and (root_device, root_inode) != (opt_device, opt_inode),
        "OBS_MOUNT_BINDING",
    )
    a, b = rows[root_mid], rows[opt_mid]
    need(a[1] == root_device and b[1] == opt_device and (a[2], a[3]) == ("/", "/"), "OBS_ROOT_ROLE")
    need(sum(1 for v in rows.values() if v[3] == "/") == 1, "OBS_MOUNT_STACK")
    if root_mid == opt_mid:
        need(root_device == opt_device and root_inode != opt_inode, "OBS_MOUNT_BINDING")
        need(not any(v[3] == "/opt" for v in rows.values()), "OBS_MOUNT_STACK")
        relation = "SHARED_ROOT"
    else:
        need((b[2], b[3]) == ("/opt", "/opt"), "OBS_ROOT_ROLE")
        need(sum(1 for v in rows.values() if v[3] == "/opt") == 1, "OBS_MOUNT_STACK")
        relation = "EXACT_OPT_MOUNT"
    outside = []
    for mid in (root_mid, opt_mid):
        seen = set()
        cur = mid
        while True:
            need(cur in rows and cur not in seen, "OBS_MOUNT_PARENT")
            seen.add(cur)
            row = rows[cur]
            parent = row[0]
            if parent not in rows:
                need(cur == root_mid and integer(parent, 1, MID), "OBS_MOUNT_PARENT")
                outside.append(parent)
                break
            cur = parent
    need(len(outside) == 2 and outside[0] == outside[1], "OBS_MOUNT_PARENT")
    opts = options(b[5])
    sup = options(b[6])
    return {
        "relation": relation,
        "writableBoth": "rw" in opts and "rw" in sup,
        "executableBoth": "noexec" not in opts and "noexec" not in sup,
        "rootMid": root_mid,
        "optMid": opt_mid,
        "outsideParentObserved": outside[0],
        "rootRowSHA256": sha(a[-1]),
        "optRowSHA256": sha(b[-1]),
        "profileAuthority": False,
    }


def mark_hash(m):
    owner(type(m) is tuple and len(m) == 9 and all(integer(v) for v in m) and m[1] > 0, "OBS_META_MARK")
    return sha(",".join(str(v) for v in m).encode("ascii"))


def observed_stock_shape(m):
    if m is None:
        return {
            "kind": "ABSENT",
            "ownerRoot": None,
            "groupOtherWrite": None,
            "special": None,
            "executable": None,
            "nlinkOne": None,
            "markSHA256": None,
            "profileAuthority": False,
        }
    digest = mark_hash(m)
    mode = m[2]
    need(stat.S_ISREG(mode) or stat.S_ISLNK(mode), "OBS_META_SHAPE")
    return {
        "kind": "REGULAR" if stat.S_ISREG(mode) else "SYMLINK",
        "ownerRoot": m[3] == m[4] == 0,
        "groupOtherWrite": bool(mode & 0o22),
        "special": bool(mode & 0o7000),
        "executable": bool(mode & 0o111),
        "nlinkOne": m[5] == 1,
        "markSHA256": digest,
        "profileAuthority": False,
    }


def observed_dir_shape(m):
    digest = mark_hash(m)
    need(stat.S_ISDIR(m[2]), "OBS_PARENT_SHAPE")
    return {
        "ownerRoot": m[3] == m[4] == 0,
        "groupOtherWrite": bool(m[2] & 0o22),
        "special": bool(m[2] & 0o7000),
        "markSHA256": digest,
        "profileAuthority": False,
    }


def meta_parent(ledger, role, parent, name):
    owner(
        (role, parent["role"], name) in OBS_STOCK_PARENTS and len(OBS_PARENT_PROBES) < len(OBS_STOCK_PARENTS),
        "OBS_PARENT_ROLE",
    )
    ledger.same(parent)
    record = {
        "role": role,
        "parent": parent,
        "name": name,
        "raw": None,
        "rawReturned": False,
        "firstErrno": None,
        "repeatRaw": None,
        "repeatReturned": False,
        "repeatErrno": None,
        "slot": None,
    }
    OBS_PARENT_PROBES.append(record)
    try:
        before = os.stat(name, dir_fd=parent["fd"], follow_symlinks=False)
        record["raw"] = before
        record["rawReturned"] = True
    except OSError as e:
        record["firstErrno"] = e.errno
        ledger.same(parent)
        owner(type(e.errno) is int, "OBS_META_ERRNO")
        need(e.errno == errno.ENOENT, "OBS_PARENT_PREOPEN")
        try:
            repeat = os.stat(name, dir_fd=parent["fd"], follow_symlinks=False)
            record["repeatRaw"] = repeat
            record["repeatReturned"] = True
        except OSError as again:
            record["repeatErrno"] = again.errno
            owner(type(again.errno) is int and again.errno == errno.ENOENT, "OBS_PARENT_REPEAT")
        else:
            raise Unknown("OBS_PARENT_REPEAT")
        raise Hold("OBS_PARENT_ABSENT") from None
    ledger.same(parent)
    before = mark(before, True)
    need(stat.S_ISDIR(before[2]), "OBS_PARENT_SHAPE")
    s = ledger.acquire(role, name, parent, True, True)
    record["slot"] = s
    owner(s["mark"] == before, "OBS_PARENT_REPEAT")
    return s, observed_dir_shape(before)


def meta_absent_repeat(ledger, record):
    parent = record["parent"]
    ledger.same(parent)
    witness = {"raw": None, "returned": False, "errno": None}
    record["absenceRepeats"].append(witness)
    try:
        raw = os.stat(record["name"], dir_fd=parent["fd"], follow_symlinks=False)
        witness["raw"] = raw
        witness["returned"] = True
    except OSError as e:
        witness["errno"] = e.errno
        owner(type(e.errno) is int and e.errno == errno.ENOENT, "OBS_ABSENCE_REPEAT")
    else:
        raise Unknown("OBS_ABSENCE_REPEAT")
    ledger.same(parent)


def meta_take(ledger, role, parent, name):
    owner(
        (role, parent["role"], name) in OBS_STOCK_ROLES and len(OBS_META_PROBES) < len(OBS_STOCK_ROLES),
        "OBS_STOCK_ROLE",
    )
    owner(type(getattr(os, "O_PATH", None)) is int and os.O_PATH > 0, "OBS_METADATA_ONLY_FLAG")
    ledger.same(parent)
    rec = {
        "role": role,
        "parent": parent,
        "name": name,
        "raw": None,
        "rawReturned": False,
        "firstErrno": None,
        "slot": None,
        "absent": False,
        "absenceRepeats": [],
    }
    OBS_META_PROBES.append(rec)
    try:
        before = os.stat(name, dir_fd=parent["fd"], follow_symlinks=False)
        rec["raw"] = before
        rec["rawReturned"] = True
    except OSError as e:
        rec["firstErrno"] = e.errno
        ledger.same(parent)
        owner(type(e.errno) is int, "OBS_META_ERRNO")
        need(e.errno == errno.ENOENT, "OBS_METADATA_PREOPEN")
        rec["absent"] = True
        meta_absent_repeat(ledger, rec)
        return observed_stock_shape(None)
    ledger.same(parent)
    wanted = mark(before, True)
    shape = observed_stock_shape(wanted)
    # O_PATH|O_NOFOLLOW admits metadata only, never a body read, target
    # readlink, execution or open of a supplier/SDK object.
    owner(
        len(ledger.slots) < OBS_NAMED_CAP and not any(s["role"] == "meta-" + role for s in ledger.slots),
        "OBS_STOCK_SLOT",
    )
    s = {
        "role": "meta-" + role,
        "name": name,
        "parent": parent,
        "ordinary": True,
        "directory": False,
        "raw": None,
        "fd": None,
        "mark": wanted,
        "qualified": False,
        "closed": False,
        "rawFdStat": None,
        "fdStatReturned": False,
        "rawNamedAfter": None,
        "namedAfterReturned": False,
    }
    ledger.slots.append(s)
    rec["slot"] = s
    raw = os.open(name, os.O_PATH | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=parent["fd"])
    s["raw"] = raw
    owner(
        type(raw) is int
        and raw >= 3
        and os.get_inheritable(raw) is False
        and all(x is s or x["closed"] or x["fd"] != raw for x in ledger.slots),
        "OBS_STOCK_FD",
    )
    s["fd"] = raw
    fdstat = os.fstat(raw)
    s["rawFdStat"] = fdstat
    s["fdStatReturned"] = True
    owner(mark(fdstat, True) == wanted, "OBS_STOCK_JOIN")
    named = ledger.named(s)
    s["rawNamedAfter"] = named
    s["namedAfterReturned"] = True
    owner(mark(named, True) == wanted, "OBS_STOCK_JOIN")
    s["qualified"] = True
    ledger.same(s)
    return shape


def observed_result(state, reason, ledger=None, extra=None):
    value = result(
        state,
        reason,
        ledger,
        {
            "actualStockBodyRead": False,
            "actualPrivilege": False,
            "allSourceStockQualified": False,
            "rootAclAuthority": False,
            "writerAuthorized": False,
            "initialNamespaceProven": False,
            "quotaProven": False,
            "profileAuthority": False,
            "provider": False,
            "activation": False,
            "successor": False,
        },
    )
    if extra is not None:
        value.update(extra)
    return value


def observe_unqualified(profile):
    """Observation-only future exact event binding, no auto profile enrollment."""
    if LIVE_OBSERVATION_AUTHORITY is None or profile is not LIVE_OBSERVATION_AUTHORITY:
        return observed_result("HOLD78", "OBS_DORMANT_PROFILE")
    try:
        ledger = OBS_ATTEMPT.begin()
    except BaseException:
        return observed_result("UNKNOWN79", "OBS_RESERVE_UNKNOWN", OBS_ATTEMPT.ledger)
    if ledger is None:
        old = OBS_ATTEMPT.reentry()
        return observed_result(old["state"], old["reason"], OBS_ATTEMPT.ledger)
    try:
        # Exact identity of externally reviewed first-party observation
        # carrier/event only; it is not stock or privilege authority.
        need(
            type(profile.head) is str
            and re.fullmatch("[0-9a-f]{40}", profile.head) is not None
            and profile.head != "0" * 40
            and type(profile.run_id) is str
            and re.fullmatch("[1-9][0-9]{0,19}", profile.run_id) is not None,
            "OBS_EVENT_PROFILE",
        )
        host = os.uname()
        need(
            os.name == "posix"
            and type(host) is os.uname_result
            and host.sysname == "Linux"
            and host.machine == "x86_64",
            "OBS_HOST",
        )
        uid = os.getresuid()
        gid = os.getresgid()
        groups = os.getgroups()
        pid = os.getpid()
        need(
            type(uid) is tuple
            and len(uid) == 3
            and all(integer(v, 1, U32) for v in uid)
            and len(set(uid)) == 1
            and type(gid) is tuple
            and len(gid) == 3
            and all(integer(v, 1, U32) for v in gid)
            and len(set(gid)) == 1
            and type(groups) is list
            and all(integer(v, 1, U32) for v in groups)
            and len(groups) == len(set(groups))
            and integer(pid, 1, MID),
            "OBS_NONROOT",
        )
        root = ledger.acquire("root", "/", None, True, True)
        opt = ledger.acquire("opt", "opt", root, True, True)
        rstat, ra = plain_parent(ledger, root)
        ostat, oa = plain_parent(ledger, opt)
        need((rstat.st_dev, rstat.st_ino) != (ostat.st_dev, ostat.st_ino), "OBS_ROOT_OPT_ALIAS")
        target = "flitz-devskim-sdk-10.0.405-" + profile.head + "-" + profile.run_id
        ledger.same(opt)
        try:
            os.stat(target, dir_fd=opt["fd"], follow_symlinks=False)
        except OSError as e:
            need(e.errno == errno.ENOENT, "OBS_TARGET_UNQUALIFIED")
        else:
            raise Hold("OBS_TARGET_PRESENT")
        ledger.same(opt)
        space = os.fstatvfs(opt["fd"])
        ledger.same(opt)
        need(
            type(space) is os.statvfs_result
            and integer(space.f_frsize, 1)
            and integer(space.f_bavail)
            and space.f_bavail <= U64 // space.f_frsize
            and space.f_bavail * space.f_frsize >= DISK_MIN,
            "OBS_DISK_PRELIMINARY",
        )
        proc = ledger.acquire("proc", "/proc", None, False, True)
        own = ledger.acquire("own", str(pid), proc, False, True)
        fd_dir = ledger.acquire("fdinfo", "fdinfo", own, False, True)
        ns_dir = ledger.acquire("namespaces", "ns", own, False, True)
        ns_user = read_namespace(ledger, ns_dir, "user")
        ns_mount = read_namespace(ledger, ns_dir, "mnt")
        mi = ledger.acquire("mountinfo", "mountinfo", own, False, False)
        su = ledger.acquire("status", "status", own, False, False)
        um = ledger.acquire("uid_map", "uid_map", own, False, False)
        gm = ledger.acquire("gid_map", "gid_map", own, False, False)
        rf = ledger.acquire("root_fdinfo", str(root["fd"]), fd_dir, False, False)
        of = ledger.acquire("opt_fdinfo", str(opt["fd"]), fd_dir, False, False)
        mountinfo = ledger.repeat(mi, "mountinfo")
        status = ledger.repeat(su, "status", status_fields)
        uidmap = ledger.repeat(um, "uid_map")
        gidmap = ledger.repeat(gm, "gid_map")
        rootinfo = ledger.repeat(rf, "root_fdinfo")
        optinfo = ledger.repeat(of, "opt_fdinfo")
        need(
            status[0] == uid + (uid[1],)
            and status[1] == gid + (gid[1],)
            and tuple(sorted(status[2])) == tuple(sorted(groups)),
            "OBS_STATUS_JOIN",
        )
        need(initial_map(uidmap) is True and initial_map(gidmap) is True, "OBS_USER_MAP")
        rmid = fdinfo(rootinfo, rstat.st_ino)
        omid = fdinfo(optinfo, ostat.st_ino)

        def dev(st):
            return (os.major(st.st_dev), os.minor(st.st_dev))

        relation = observed_mount(mountinfo, rmid, omid, dev(rstat), dev(ostat), rstat.st_ino, ostat.st_ino)
        parents = {"root": root}
        dirs = {}
        for role, prior, name in OBS_STOCK_PARENTS:
            slot, shape = meta_parent(ledger, role, parents[prior], name)
            parents[role] = slot
            dirs[role] = shape
        stock = {}
        for role, prior, name in OBS_STOCK_ROLES:
            stock[role] = meta_take(ledger, role, parents[prior], name)
        owner(
            len(OBS_PARENT_PROBES) == 6
            and len(OBS_META_PROBES) == 7
            and ledger.passes == 12
            and len(ledger.slots) == 18 + sum(not p["absent"] for p in OBS_META_PROBES)
            and len(ledger.slots) <= OBS_NAMED_CAP,
            "OBS_ROSTER",
        )
        for rec in OBS_PARENT_PROBES:
            ledger.same(rec["slot"])
        for rec in OBS_META_PROBES:
            if rec["absent"]:
                meta_absent_repeat(ledger, rec)
            else:
                ledger.same(rec["slot"])
        owner(
            read_namespace(ledger, ns_dir, "user") == ns_user and read_namespace(ledger, ns_dir, "mnt") == ns_mount,
            "OBS_NS_REPEAT",
        )
        try:
            _, rb = plain_parent(ledger, root)
            _, ob = plain_parent(ledger, opt)
        except Hold:
            raise Unknown("OBS_PARENT_POLICY_POST") from None
        owner(ra == rb and oa == ob, "OBS_XATTR_REPEAT")
        ledger.same(opt)
        try:
            os.stat(target, dir_fd=opt["fd"], follow_symlinks=False)
        except OSError as e:
            owner(e.errno == errno.ENOENT, "OBS_TARGET_POST")
        else:
            raise Unknown("OBS_TARGET_POST")
        ledger.same(opt)
        ledger.close_all()
        return OBS_ATTEMPT.seal(
            observed_result(
                "PRELIMINARY",
                "OBSERVED_PROFILE_NO_AUTHORITY",
                ledger,
                {
                    "mountRelation": relation,
                    "mountinfoSHA256": sha(mountinfo),
                    "namespaceRoleIds": [ns_user, ns_mount],
                    "rootOptIdentity": {
                        "rootDev": dev(rstat),
                        "rootInode": rstat.st_ino,
                        "optDev": dev(ostat),
                        "optInode": ostat.st_ino,
                    },
                    "stockParents": dirs,
                    "stockMetadata": stock,
                    "stockBodyHashObserved": False,
                    "uidMapExactObserved": True,
                    "gidMapExactObserved": True,
                    "rootXattrPreliminary": True,
                    "optXattrPreliminary": True,
                    "targetAbsentObserved": True,
                    "diskPreliminary": True,
                },
            )
        )
    except Hold as exc:
        try:
            ledger.close_all()
        except BaseException:
            ledger.unknown = True
            return OBS_ATTEMPT.seal(observed_result("UNKNOWN79", "OBS_OWNER_RETIRE_UNKNOWN", ledger))
        return OBS_ATTEMPT.seal(observed_result("HOLD78", str(exc), ledger))
    except BaseException:
        ledger.unknown = True
        return OBS_ATTEMPT.seal(observed_result("UNKNOWN79", "OBS_OWNER_UNKNOWN", ledger))


# Separate dormant event carrier. A later source cohort must qualify the exact
# hosted event bytes, checkout, stock interpreter/loader and direct child before
# even defining a live observation authority. This source cannot admit one.
CARRIER_SOURCE_ARMED = False
CARRIER_EXPECTED_BEFORE = "0000000000000000000000000000000000000000"
LIVE_BOOTSTRAP_AUTHORITY = None


def dormant_carrier_entry():
    # Deliberately no caller input, environment, event, file, process or observer.
    if CARRIER_SOURCE_ARMED is not True:
        return ("HOLD78", "SOURCE_GUARD_FALSE")
    if CARRIER_EXPECTED_BEFORE == "0000000000000000000000000000000000000000":
        return ("HOLD78", "EVENT_PARENT")
    return ("HOLD78", "BOOTSTRAP_UNQUALIFIED")


if __name__ == "__main__":
    state, reason = dormant_carrier_entry()
    print("FLITZ_DEVSKIM_P0_OBSERVED_PROFILE state=" + state + " reason=" + reason, flush=True)
    raise SystemExit(78)
