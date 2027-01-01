"""Exact hosted GH/TUF trust-root observation followed by fixed public metadata.

Only the named stock verifier and its authenticated TUF refresh in this job.
No wheel acquisition, wheel attestation verification, install, activation, scan,
or raw trust-root, metadata, or diagnostic export.
"""

import contextlib
import hashlib
import json
import os
import re
import resource
import selectors
import signal
import stat
import struct
import subprocess
import sys
import time

ROOT = "/home/runner/work/FlitzZip/FlitzZip"
TEMP = "/home/runner/work/_temp"
PYTHON = "/usr/bin/python3.14"
PY_PIN = (7468968, "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd")
GH = "/usr/bin/gh"
GH_PIN = (41722016, "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba")
GH_HELD = []
GH_ALIAS = None
ROOT_CAP = 128 * 1024
ROOT_MEDIA = {
    "application/vnd.dev.sigstore.trustedroot+json;version=0.1",
    "application/vnd.dev.sigstore.trustedroot.v0.1+json",
    "application/vnd.dev.sigstore.trustedroot.v0.2+json",
}
BASE = {
    "PATH": "/usr/bin:/bin",
    "LANG": "C.UTF-8",
    "LC_ALL": "C.UTF-8",
    "HOME": "/nonexistent",
    "TMPDIR": "/nonexistent",
}
ROLE_PINS = {
    "tools/ci/flitz_r5_metadata_authority.json": (
        "authority.json",
        (3257, "899b8fec2701d308ff81b5061eab0e9a6240db0ca9641625a86ff7e82e7c5a8e"),
    ),
    "tools/ci/flitz_r5_metadata_collect.py": (
        "flitz_r5_metadata_collect.py",
        (24323, "1b201438bff802c3e04782ad7eae341947a3f1e40d7c0e4224f20c137c23c91b"),
    ),
    "tools/ci/flitz_r5_tls_stock.py": (
        "flitz_r5_tls_stock.py",
        (39821, "903aeedf741951a5e742d24c181d383a0af8dc24dd0361ed83d10a6f16458742"),
    ),
    "tools/ci/flitz_wheel_inert.py": (
        "flitz_wheel_inert.py",
        (23462, "7bf0fdb90592fc6d48cb4a72cbb63af7e82e370c7025a954b988bc17bb382a3e"),
    ),
    "tools/ci/flitz_wheel_metadata.py": (
        "flitz_wheel_metadata.py",
        (6368, "38419fd02b9a06a401f86e7973d7e244b59b4333e251980779ceaea0befbd590"),
    ),
}
DIRECT = (
    "__future__",
    "base64",
    "csv",
    "email._encoded_words",
    "email.iterators",
    "email.message",
    "email.parser",
    "encodings.cp437",
    "errno",
    "fcntl",
    "hashlib",
    "importlib.machinery",
    "importlib.util",
    "io",
    "json",
    "os",
    "py_compile",
    "re",
    "resource",
    "selectors",
    "signal",
    "stat",
    "struct",
    "subprocess",
    "sys",
    "time",
    "types",
    "typing",
    "unittest",
    "zipfile",
    "zipimport",
    "zlib",
    "collections.abc",
    "contextlib",
    "datetime",
    "email.contentmanager",
    "email.headerregistry",
    "email.policy",
    "encodings.idna",
    "encodings.latin_1",
    "http.client",
    "ipaddress",
    "socket",
    "ssl",
    "stringprep",
    "tempfile",
    "unicodedata",
    "urllib.error",
    "urllib.request",
    "urllib.response",
)
CHUNK = b"FLITZ_R5_TLS_STOCK_ROWS_V1 "
SUMMARY = b"FLITZ_R5_TLS_STOCK_V1 "
MARKER = "FLITZ_R5_GH_TUF_METADATA_OUTER_V1 "
PHASE = "BOOT"
UNKNOWN = False
OWNERS = []
PY_MARK = None
STOCK_HOLD = None
METADATA_HOLD = None
BOOT_SITES = (
    "BOOT_ENTRY",
    "LIMIT_CORE",
    "LIMIT_AS",
    "LIMIT_FSIZE",
    "LIMIT_NOFILE_GET",
    "LIMIT_NOFILE_MIN",
    "LIMIT_NOFILE_SET",
    "BOUNDARY_ENTER",
    "FD_ENTER",
    "AUDIT_INSTALL",
    "AUDIT_PROBE_CALL",
    "AUDIT_PROBE_RESULT",
    "STOCK_PATH",
    "IMPORT_HOOKS_ENTER",
    "IMPORT_CACHE_ENTER",
    "STOCK_PRELOAD",
    "STOCK_UID",
    "PROC_STATUS_READ_CLOSE",
    "PROC_STATUS_EXTENT",
    "PROC_CAPABILITIES",
    "PROC_THREADS",
    "PROC_TASK_ROSTER",
    "META_PATH_SETUP",
    "META_PATH",
    "PATH_HOOKS",
    "PATH_HOOK_INDEX",
    "PATH_HOOK_CODE",
    "PATH_HOOK_CLOSURE_UNPACK",
    "PATH_HOOK_CLOSURE_TYPE",
    "LOADER_ROLES",
    "LOADER_ROLE_PAIRS",
    "EXT_SUFFIXES_READ",
    "EXT_SUFFIXES_SHAPE",
    "ZIPIMPORT_ORIGIN",
    "HOOK_SYS_PATH",
    "IMPORT_CACHE_SNAPSHOT",
    "IMPORT_CACHE_ENTRY",
    "ZIP_CACHE_EMPTY",
    "FD_ROSTER_LIST",
    "FD_ROSTER_NAMES",
    "FD_ROSTER_FLAGS_GET",
    "FD_ROSTER_EBADF",
    "FD_ROSTER_FLAGS_SHAPE",
    "FD_ROSTER_SET",
)
ROSTER_REASONS = (
    "AUDIT",
    "DIRECT",
    "FILE",
    "IMPORT_READ_SCOPE",
    "MAP",
    "MAP_ANON_EXEC",
    "MAP_CAP",
    "MAP_FD",
    "MAP_LOADER",
    "MAP_READ",
    "MAP_ROLE",
    "MAP_SPECIAL",
    "MODULE",
    "MODULE_CACHE",
    "MODULE_CAP",
    "MODULE_LOADER",
    "MODULE_MAIN",
    "MODULE_NAME",
    "MODULE_ORIGIN",
    "MODULE_PATH",
    "MODULE_SPEC",
    "MODULE_STDLIB",
    "PARENT",
    "PARENT_CAP",
    "PARENT_REPEAT",
    "PY_PIN",
    "ROLE",
    "ROLE_TYPE_EXTENT",
    "ROLE_LEXICAL",
    "ROLE_ROOT",
    "ROLE_STDLIB",
    "ROLE_NATIVE",
    "ROLE_LOCALE",
    "ROLE_CAP",
    "TOTAL_ALIAS",
    "WALL",
)
ROOT_SITES = (
    "AUDIT_OPEN",
    "FILE_MARK",
    "PROC_MAP",
    "MODULE_ORIGIN",
    "MODULE_CACHE_CHECK",
    "MODULE_CACHE_ROW",
    "OUTPUT_ROW",
)
ROOT_CLASSES = (
    "LOCALE_ARCHIVE",
    "LINKER_CACHE",
    "LOADER_USR_LIB64",
    "LOADER_LIB64",
    "FIXED_ROOT_NAME",
    "FIXED_PYTHON_ZIP",
    "LOCALE_OTHER",
    "LIB_MULTIARCH",
    "LIB64_OTHER",
    "LIB_OTHER",
    "USR_LIB_OTHER",
    "OTHER",
)
OUTPUTS = tuple(
    f"{name}.{leaf}.json"
    for name in ("wcmatch", "bracex", "clang-format")
    for leaf in ("release", "provenance", "bundle")
)
CAPTURE_CAP = 256 * 1024
PROFILE_CAP = 128 * 1024


class Hold(ValueError):
    pass


def need(ok):
    if ok is not True:
        raise Hold()


def wire(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def hex64(value):
    return type(value) is str and re.fullmatch(r"[a-f0-9]{64}", value) is not None


def strict(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap)

    def unique(items):
        result = {}
        for k, v in items:
            need(k not in result)
            result[k] = v
        return result

    def number(token):
        need(len(token) <= 128)
        return int(token)

    def reject(_):
        raise Hold()

    obj = json.loads(
        raw.decode("ascii"), object_pairs_hook=unique, parse_int=number, parse_float=reject, parse_constant=reject
    )
    need(wire(obj) == raw)
    return obj


def mark(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_uid, s.st_gid, s.st_size, s.st_mtime_ns, s.st_ctime_ns)


def clean_dir(m, private=False):
    return (
        stat.S_ISDIR(m[2])
        and (m[4] == os.geteuid() if private else m[4] in (0, os.geteuid()))
        and not m[2] & 0o7022
        and (not private or stat.S_IMODE(m[2]) == 0o700)
    )


def held_dir(path):
    need(path.startswith("/") and os.path.realpath(path) == path)
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    m = mark(os.fstat(fd))
    need(clean_dir(m) and mark(os.lstat(path)) == m)
    OWNERS.append((fd, path, m, None))
    return fd


def held_relative(base_fd, base_path, rel, expected):
    need(type(rel) is str and re.fullmatch(r"tools/ci/[A-Za-z0-9_.-]{1,128}", rel) is not None)
    parts = rel.split("/")
    fd = base_fd
    for index, part in enumerate(parts[:-1]):
        path = base_path + "/" + "/".join(parts[: index + 1])
        q = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=fd)
        m = mark(os.fstat(q))
        need(clean_dir(m) and mark(os.lstat(path)) == m)
        OWNERS.append((q, path, m, None))
        fd = q
    path = base_path + "/" + rel
    before = mark(os.stat(parts[-1], dir_fd=fd, follow_symlinks=False))
    need(
        stat.S_ISREG(before[2])
        and before[3] == 1
        and before[4] == os.geteuid()
        and not before[2] & 0o7022
        and before[6] == expected[0]
    )
    f = os.open(parts[-1], os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=fd)
    OWNERS.append((f, path, before, expected))
    need(mark(os.fstat(f)) == before == mark(os.lstat(path)))
    raw = read_exact(f, expected[0])
    need(sha(raw) == expected[1] and read_exact(f, expected[0]) == raw)
    return raw


def read_exact(fd, extent):
    need(0 < extent <= 2 * 1024**2 and os.lseek(fd, 0, os.SEEK_SET) == 0)
    data = bytearray()
    while len(data) < extent:
        part = os.read(fd, min(65536, extent - len(data)))
        need(0 < len(part) <= extent - len(data))
        data.extend(part)
    need(os.read(fd, 1) == b"")
    return bytes(data)


def repeat_sources():
    for fd, path, m, expected in OWNERS:
        need(mark(os.fstat(fd)) == m == mark(os.lstat(path)))
        if expected is not None:
            need(sha(read_exact(fd, expected[0])) == expected[1])


def retire_sources():
    repeat_sources()
    for fd, path, m, _expected in reversed(OWNERS):
        os.close(fd)
        need(mark(os.lstat(path)) == m)
    OWNERS.clear()


def py_gate():
    global PY_MARK
    s = os.lstat(PYTHON)
    need(
        stat.S_ISREG(s.st_mode)
        and s.st_nlink == 1
        and s.st_uid == s.st_gid == 0
        and not s.st_mode & 0o7022
        and s.st_size == PY_PIN[0]
    )
    fd = os.open(PYTHON, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    try:
        m = mark(s)
        need(mark(os.fstat(fd)) == m and (PY_MARK is None or m == PY_MARK))
        h = hashlib.sha256()
        remaining = PY_PIN[0]
        while remaining:
            part = os.read(fd, min(65536, remaining))
            need(0 < len(part) <= remaining)
            h.update(part)
            remaining -= len(part)
        need(os.read(fd, 1) == b"" and h.hexdigest() == PY_PIN[1] and mark(os.fstat(fd)) == m == mark(os.lstat(PYTHON)))
    finally:
        os.close(fd)
    need(mark(os.lstat(PYTHON)) == m)
    PY_MARK = m


def save(stage_fd, name, raw):
    cap = 2 * 1024**2 if name == "ca.pem" else PROFILE_CAP
    need(
        name in {v[0] for v in ROLE_PINS.values()} | {"profile.json", "ca.pem", "trusted_root.jsonl"}
        and 0 < len(raw) <= cap
    )
    fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400, dir_fd=stage_fd)
    try:
        offset = 0
        while offset < len(raw):
            count = os.write(fd, raw[offset : offset + 65536])
            need(0 < count <= min(65536, len(raw) - offset))
            offset += count
        m = mark(os.fstat(fd))
        need(
            stat.S_IMODE(m[2]) == 0o400
            and m[3] == 1
            and m[4] == os.geteuid()
            and read_exact(fd, len(raw)) == raw
            and read_exact(fd, len(raw)) == raw
            and mark(os.fstat(fd)) == m == mark(os.stat(name, dir_fd=stage_fd, follow_symlinks=False))
        )
    finally:
        os.close(fd)
    need(mark(os.stat(name, dir_fd=stage_fd, follow_symlinks=False)) == m)
    return m


def rejoin_file(stage_fd, name, expected, known=None):
    need(name in {v[0] for v in ROLE_PINS.values()} | {"profile.json", "ca.pem", "trusted_root.jsonl"} | set(OUTPUTS))
    m = mark(os.stat(name, dir_fd=stage_fd, follow_symlinks=False))
    need(
        stat.S_ISREG(m[2])
        and stat.S_IMODE(m[2]) == 0o400
        and m[3] == 1
        and m[4] == os.geteuid()
        and m[6] == expected[0]
        and (known is None or known == m)
    )
    fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=stage_fd)
    try:
        need(mark(os.fstat(fd)) == m)
        raw = read_exact(fd, expected[0])
        need(sha(raw) == expected[1] and read_exact(fd, expected[0]) == raw and mark(os.fstat(fd)) == m)
    finally:
        os.close(fd)
    need(mark(os.stat(name, dir_fd=stage_fd, follow_symlinks=False)) == m)
    return m


def child_vector(name, raw, profile=None):
    # CPython consults a script filename in path_importer_cache even under -I.
    # Run only the exact previously held and staged source, without a filename importer.
    need(type(name) is str and name in ("flitz_r5_tls_stock.py", "flitz_r5_metadata_collect.py"))
    leaf, expected = ROLE_PINS["tools/ci/" + name]
    need(
        leaf == name
        and type(raw) is bytes
        and 0 < len(raw) <= 65536
        and (len(raw), sha(raw)) == expected
        and b"\0" not in raw
    )
    command = raw.decode("utf-8")
    need(command.encode("utf-8") == raw)
    argv = [PYTHON, "-I", "-S", "-B", "-u", "-c", command]
    if name == "flitz_r5_tls_stock.py":
        need(profile is None)
        return argv, 40, CAPTURE_CAP
    need(type(profile) is bytes and 0 < len(profile) <= PROFILE_CAP)
    return argv + [str(len(profile)), sha(profile)], 100, 16384


def owned_command(stage, argv, env, seconds, cap, allowed):
    global UNKNOWN
    p = None
    sel = None
    deadline = time.monotonic() + seconds
    chunks = {"out": bytearray(), "err": bytearray()}
    try:
        p = subprocess.Popen(
            argv,
            cwd=stage,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            close_fds=True,
            start_new_session=True,
        )
        sel = selectors.DefaultSelector()
        for label, f in (("out", p.stdout), ("err", p.stderr)):
            os.set_blocking(f.fileno(), False)
            sel.register(f, selectors.EVENT_READ, label)
        while sel.get_map():
            left = deadline - time.monotonic()
            need(left > 0)
            for key, _ in sel.select(min(left, 0.2)):
                limit = cap if key.data == "out" else 4096
                b = os.read(key.fd, min(4096, limit + 1 - len(chunks[key.data])))
                if not b:
                    sel.unregister(key.fileobj)
                else:
                    chunks[key.data].extend(b)
                    need(len(chunks[key.data]) <= limit)
        rc = p.wait(timeout=max(0.01, deadline - time.monotonic()))
        try:
            os.killpg(p.pid, 0)
        except ProcessLookupError:
            pass
        except OSError:
            raise Hold() from None
        else:
            raise Hold()
        need(type(rc) is int and rc in allowed and time.monotonic() <= deadline)
        sel.close()
        p.stdout.close()
        p.stderr.close()
    except BaseException:
        UNKNOWN = True
        if p is not None:
            try:
                if p.poll() is None:
                    os.killpg(p.pid, signal.SIGKILL)
                    p.wait(timeout=3)
            except BaseException:
                pass
            for f in (p.stdout, p.stderr):
                if f is not None:
                    with contextlib.suppress(BaseException):
                        f.close()
        if sel is not None:
            with contextlib.suppress(BaseException):
                sel.close()
        raise Hold() from None
    return rc, bytes(chunks["out"]), bytes(chunks["err"])


def own_run(stage, name, raw, profile=None):
    argv, seconds, cap = child_vector(name, raw, profile)
    return owned_command(stage, argv, BASE, seconds, cap, (0, 78))


def root_node(path, directory=False, cap=None, executable=False):
    """Fixed named protected stock role, not a hostile-host snapshot."""
    need(path.startswith("/") and os.path.realpath(path) == path)
    m = mark(os.lstat(path))
    need(m[4] == m[5] == 0 and not m[2] & 0o7022 and not os.access(path, os.W_OK, effective_ids=True))
    if directory:
        need(stat.S_ISDIR(m[2]))
        flags = os.O_DIRECTORY
    else:
        need(stat.S_ISREG(m[2]) and m[3] == 1 and 0 < m[6] <= cap)
        need(not executable or os.access(path, os.X_OK, effective_ids=True))
        flags = os.O_NONBLOCK
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | flags)
    GH_HELD.append((fd, path, m, None))
    need(mark(os.fstat(fd)) == m == mark(os.lstat(path)))
    return fd, m


def root_ancestors(path):
    parts = path.split("/")[1:-1]
    root_node("/", directory=True)
    for i in range(len(parts)):
        root_node("/" + "/".join(parts[: i + 1]), directory=True)


def stock_digest(fd, n):
    need(os.lseek(fd, 0, os.SEEK_SET) == 0)
    h = hashlib.sha256()
    remaining = n
    while remaining:
        b = os.read(fd, min(65536, remaining))
        need(0 < len(b) <= remaining)
        h.update(b)
        remaining -= len(b)
    need(os.read(fd, 1) == b"")
    return h.hexdigest()


def root_file(path, cap, expected=None, executable=False):
    root_ancestors(path)
    fd, m = root_node(path, cap=cap, executable=executable)
    h = stock_digest(fd, m[6])
    need(
        (expected is None or (m[6], h) == expected)
        and stock_digest(fd, m[6]) == h
        and mark(os.fstat(fd)) == m == mark(os.lstat(path))
    )
    GH_HELD[-1] = (fd, path, m, h)
    return fd, m[6], h


def gh_elf(header):
    need(type(header) is bytes and len(header) == 4096)
    ident, kind, machine, version, entry, phoff, _shoff, _flags, ehsize, phwidth, phnum, *_ = struct.unpack_from(
        "<16sHHIQQQIHHHHHH", header
    )
    need(
        ident[:7] == b"\x7fELF\x02\x01\x01"
        and (kind, machine, version, ehsize, phwidth, phnum) == (2, 62, 1, 64, 56, 6)
        and 64 <= phoff <= len(header) - phwidth * phnum
    )
    loads = active = 0
    for i in range(phnum):
        typ, flags, offset, vaddr, _paddr, filesz, memsz, align = struct.unpack_from(
            "<IIQQQQQQ", header, phoff + i * phwidth
        )
        need(typ not in (2, 3) and offset <= GH_PIN[0] and filesz <= GH_PIN[0] - offset)
        if typ == 1:
            loads += 1
            need(
                0 <= flags <= 7
                and flags & 3 != 3
                and filesz <= memsz
                and (align in (0, 1) or (align & (align - 1) == 0 and offset % align == vaddr % align))
            )
            active += int(bool(flags & 1) and vaddr <= entry < vaddr + filesz)
    need((loads, active) == (3, 1))


def resolution_roles():
    global GH_ALIAS
    for path in ("/etc/hosts", "/etc/nsswitch.conf"):
        root_file(path, 65536)
    name = "/etc/resolv.conf"
    root_ancestors(name)
    m = mark(os.lstat(name))
    if stat.S_ISLNK(m[2]):
        need(m[4] == m[5] == 0 and m[3] == 1)
        link = os.readlink(name)
        target = os.path.realpath(name)
        need(target in ("/run/systemd/resolve/stub-resolv.conf", "/run/systemd/resolve/resolv.conf"))
        GH_ALIAS = (name, m, link, target)
        root_file(target, 65536)
    else:
        root_file(name, 65536)


def gh_repeat():
    if GH_ALIAS is not None:
        name, m, link, target = GH_ALIAS
        need(mark(os.lstat(name)) == m and os.readlink(name) == link and os.path.realpath(name) == target)
    for fd, path, m, h in GH_HELD:
        need(mark(os.fstat(fd)) == m == mark(os.lstat(path)))
        need(not os.access(path, os.W_OK, effective_ids=True))
        if h is not None:
            need(stock_digest(fd, m[6]) == h and mark(os.fstat(fd)) == m)


def gh_retire():
    global UNKNOWN
    gh_repeat()
    try:
        for fd, path, m, _h in reversed(GH_HELD):
            os.close(fd)
            need(mark(os.lstat(path)) == m)
        if GH_ALIAS is not None:
            name, m, link, target = GH_ALIAS
            need(mark(os.lstat(name)) == m and os.readlink(name) == link and os.path.realpath(name) == target)
    except BaseException:
        UNKNOWN = True
        raise Hold() from None
    GH_HELD.clear()


def gh_env(stage):
    home = stage + "/gh-home"
    return BASE | {
        "HOME": home + "/home",
        "TMPDIR": home + "/tmp",
        "XDG_CONFIG_HOME": home + "/config",
        "XDG_CACHE_HOME": home + "/cache",
        "XDG_DATA_HOME": home + "/data",
        "GH_CONFIG_DIR": home + "/config",
        "GH_HOST": "github.com",
        "GH_PROMPT_DISABLED": "1",
        "GH_NO_UPDATE_NOTIFIER": "1",
        "GH_NO_EXTENSION_UPDATE_NOTIFIER": "1",
        "GH_TELEMETRY": "false",
        "DO_NOT_TRACK": "true",
        "TERM": "dumb",
        "NO_COLOR": "1",
        "SSL_CERT_FILE": stage + "/ca.pem",
        "SSL_CERT_DIR": home + "/empty-certs",
        "GODEBUG": "netdns=go",
    }


def trusted_root_inventory(raw):
    need(type(raw) is bytes and 0 < len(raw) <= ROOT_CAP and raw.endswith(b"\n"))
    need(b"\r" not in raw and b"\0" not in raw and raw.count(b"\n") == 2)
    lines = raw[:-1].split(b"\n")
    need(len(lines) == 2 and lines[0] != lines[1])

    def unique(items):
        result = {}
        for k, v in items:
            need(k not in result)
            result[k] = v
        return result

    def integer(token):
        need(len(token) <= 128)
        return int(token)

    def reject(_token):
        raise Hold()

    scopes = []
    arrays = ("tlogs", "certificateAuthorities", "ctlogs", "timestampAuthorities")
    for line in lines:
        need(0 < len(line) <= 65536)
        data = json.loads(
            line.decode("ascii"),
            object_pairs_hook=unique,
            parse_int=integer,
            parse_float=reject,
            parse_constant=reject,
        )
        need(type(data) is dict and set(data) <= {"mediaType", *arrays} and data.get("mediaType") in ROOT_MEDIA)
        counts = []
        for key in arrays:
            items = data.get(key, [])
            need(type(items) is list and len(items) <= 128 and all(type(item) is dict and item for item in items))
            counts.append(len(items))
        need(counts[1] > 0 and counts[0] + counts[3] > 0)
        scopes.append(counts)
    need(scopes[0][0] > 0)
    return scopes


def cache_inventory(home_fd):
    """Bound post-run metadata names/extents, never read cache bodies."""
    rows = 0
    extent = 0

    def walk(fd, depth):
        nonlocal rows, extent
        need(depth <= 8)
        with os.scandir(fd) as entries:
            for entry in entries:
                rows += 1
                name = entry.name
                need(rows <= 512 and type(name) is str and 0 < len(name) <= 256 and name not in (".", ".."))
                m = mark(os.stat(name, dir_fd=fd, follow_symlinks=False))
                need(m[4] == os.geteuid() and not m[2] & 0o7022)
                if stat.S_ISDIR(m[2]):
                    child = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_DIRECTORY | os.O_CLOEXEC, dir_fd=fd)
                    try:
                        need(mark(os.fstat(child)) == m)
                        walk(child, depth + 1)
                        need(mark(os.fstat(child)) == m)
                    finally:
                        os.close(child)
                else:
                    need(stat.S_ISREG(m[2]) and m[3] == 1 and 0 <= m[6] <= 2 * 1024**2)
                    extent += m[6]
                    need(extent <= 16 * 1024**2)
                need(mark(os.stat(name, dir_fd=fd, follow_symlinks=False)) == m)

    walk(home_fd, 0)
    return rows, extent


def empty_private_child(home_fd, name):
    need(name in ("cache", "empty-certs"))
    fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_DIRECTORY | os.O_CLOEXEC, dir_fd=home_fd)
    try:
        m = mark(os.fstat(fd))
        need(clean_dir(m, True) and not os.listdir(fd))
        need(m == mark(os.stat(name, dir_fd=home_fd, follow_symlinks=False)))
    finally:
        os.close(fd)
    need(m == mark(os.stat(name, dir_fd=home_fd, follow_symlinks=False)))


def gh_trust(stage, stage_fd, profile, made):
    global PHASE
    PHASE = "GH_BINARY"
    gh_fd, _n, _h = root_file(GH, GH_PIN[0], GH_PIN, executable=True)
    gh_elf(os.pread(gh_fd, 4096, 0))
    PHASE = "GH_CA"
    data = strict(profile, PROFILE_CAP)
    rows = [row for row in data["files"] if row[0] == "C"]
    need(len(rows) == 1)
    ca_row = rows[0]
    ca_fd, n, h = root_file(profile_path(ca_row), 2 * 1024**2, tuple(ca_row[2:4]))
    ca = read_exact(ca_fd, n)
    need(sha(ca) == h and stat.S_IMODE(os.fstat(ca_fd).st_mode) == ca_row[4])
    made["ca.pem"] = save(stage_fd, "ca.pem", ca)
    PHASE = "GH_RESOLVER"
    resolution_roles()
    PHASE = "GH_HOME"
    os.mkdir("gh-home", 0o700, dir_fd=stage_fd)
    home_fd = os.open("gh-home", os.O_RDONLY | os.O_NOFOLLOW | os.O_DIRECTORY | os.O_CLOEXEC, dir_fd=stage_fd)
    need(clean_dir(mark(os.fstat(home_fd)), True))
    for name in ("home", "tmp", "config", "cache", "data", "empty-certs"):
        os.mkdir(name, 0o700, dir_fd=home_fd)
    home_mark = mark(os.fstat(home_fd))
    need(home_mark == mark(os.stat("gh-home", dir_fd=stage_fd, follow_symlinks=False)))
    env = gh_env(stage)
    need(cache_inventory(home_fd) == (6, 0))
    gh_repeat()
    py_gate()
    repeat_sources()
    PHASE = "GH_VERSION"
    rc, out, err = owned_command(stage, [GH, "--version"], env, 10, 1024, range(256))
    need(
        rc == 0
        and not err
        and re.fullmatch(
            rb"gh version 2\.108\.0(?: \([0-9]{4}-[0-9]{2}-[0-9]{2}\))?\n"
            rb"https://github\.com/cli/cli/releases/tag/v2\.108\.0\n",
            out,
        )
        is not None
    )
    gh_repeat()
    rejoin_file(stage_fd, "ca.pem", (n, h), made["ca.pem"])
    need(mark(os.fstat(home_fd)) == home_mark)
    empty_private_child(home_fd, "cache")
    empty_private_child(home_fd, "empty-certs")
    PHASE = "GH_TUF"
    rc, raw, err = owned_command(
        stage,
        [GH, "attestation", "trusted-root", "--hostname", "github.com"],
        env,
        85,
        ROOT_CAP,
        range(256),
    )
    need(rc == 0 and not err)
    PHASE = "GH_ROOT_SHAPE"
    scopes = trusted_root_inventory(raw)
    PHASE = "GH_REJOIN"
    gh_repeat()
    rejoin_file(stage_fd, "ca.pem", (n, h), made["ca.pem"])
    need(mark(os.fstat(home_fd)) == home_mark)
    need(set(os.listdir(home_fd)) == {"home", "tmp", "config", "cache", "data", "empty-certs"})
    empty_private_child(home_fd, "empty-certs")
    cache_rows, cache_bytes = cache_inventory(home_fd)
    os.close(home_fd)
    need(mark(os.stat("gh-home", dir_fd=stage_fd, follow_symlinks=False)) == home_mark)
    made["trusted_root.jsonl"] = save(stage_fd, "trusted_root.jsonl", raw)
    gh_retire()
    return (
        ca,
        raw,
        {
            "ghVersion": "2.108.0",
            "ghStockBytes": GH_PIN[0],
            "ghStockSHA256": GH_PIN[1],
            "ghStaticELF": [2, 62, 6, 3],
            "trustedRootBytes": len(raw),
            "trustedRootSHA256": sha(raw),
            "trustedRootScopes": scopes,
            "tufCacheRoles": cache_rows,
            "tufCacheBytes": cache_bytes,
            "tufRefreshNaturalZero": True,
            "ghKnownClose": True,
        },
    )


def profile_path(row):
    need(type(row) is list and len(row) == 5)
    kind, rel, n, h, mode = row
    need(
        type(rel) is str
        and len(rel) <= 512
        and rel.isascii()
        and all(
            re.fullmatch(r"[A-Za-z0-9._+-]{1,128}", part) is not None and part not in (".", "..")
            for part in rel.split("/")
        )
        and type(n) is int
        and 0 <= n <= 64 * 1024**2
        and hex64(h)
        and (n > 0 or h == sha(b""))
        and type(mode) is int
        and 0 <= mode <= 0o777
    )
    if kind == "P":
        need(rel == "python3.14" and (n, h) == PY_PIN)
        return PYTHON
    if kind == "C":
        need(rel == "ca-certificates.crt" and n > 0)
        return "/etc/ssl/certs/ca-certificates.crt"
    if kind == "A":
        need(rel == "locale-archive")
        return "/usr/lib/locale/locale-archive"
    if kind == "S":
        need(
            rel.endswith((".py", ".pyc", ".so"))
            and not any(p.lower() in ("site-packages", "dist-packages") for p in rel.split("/"))
        )
        return "/usr/lib/python3.14/" + rel
    if kind == "N":
        need(
            re.fullmatch(r"(?:[A-Za-z0-9._+-]+/)?(?:[A-Za-z0-9._+-]+\.so(?:\.[0-9.]+)?|gconv-modules\.cache)", rel)
            is not None
        )
        return "/usr/lib/x86_64-linux-gnu/" + rel
    need(
        kind == "L"
        and (
            rel == "LC_MESSAGES/SYS_LC_MESSAGES"
            or re.fullmatch(r"(?:LC_[A-Z_]{1,40}/)?LC_[A-Z_]{1,40}|SYS_LC_MESSAGES", rel) is not None
        )
    )
    return "/usr/lib/locale/C.utf8/" + rel


def parse_profile(output):
    need(
        type(output) is bytes
        and 0 < len(output) <= CAPTURE_CAP
        and output.endswith(b"\n")
        and b"\r" not in output
        and b"\0" not in output
    )
    lines = output[:-1].split(b"\n")
    need(3 <= len(lines) <= 45 and lines[-1].startswith(SUMMARY))
    summary = strict(lines[-1][len(SUMMARY) :], 8192)
    fixed = {
        "state": "OBSERVED_PRELIMINARY",
        "version": [3, 14, 4],
        "direct": len(DIRECT),
        "knownClose": True,
        "repeat": True,
        "auditDenied": False,
        "tlsContextChecked": True,
        "caObserved": True,
        "stockAdmission": False,
        "namespaceAdmission": False,
        "candidate": False,
        "supplier": False,
        "scanner": False,
        "network": False,
        "successor": False,
    }
    scalar = {
        "files",
        "bytes",
        "modules",
        "mapped",
        "parents",
        "auditImportReadAttempts",
        "chunks",
        "profileBytes",
        "profileSHA256",
    }
    need(
        type(summary) is dict
        and set(summary) == set(fixed) | scalar
        and all(summary[k] == v and type(summary[k]) is type(v) for k, v in fixed.items())
    )
    for key, cap in (
        ("files", 512),
        ("modules", 512),
        ("mapped", 512),
        ("parents", 128),
        ("auditImportReadAttempts", 512),
        ("chunks", 44),
        ("bytes", 192 * 1024**2),
        ("profileBytes", PROFILE_CAP),
    ):
        need(type(summary[key]) is int and (0 if key == "auditImportReadAttempts" else 1) <= summary[key] <= cap)
    need(hex64(summary["profileSHA256"]) and summary["chunks"] == len(lines) - 1)
    result = {"modules": [], "files": []}
    state = "modules"
    for line in lines[:-1]:
        need(line.startswith(CHUNK))
        row = strict(line[len(CHUNK) :], 8192)
        need(
            type(row) is dict
            and set(row) == {"kind", "offset", "rows"}
            and row["kind"] in result
            and type(row["offset"]) is int
            and type(row["rows"]) is list
            and 1 <= len(row["rows"]) <= 24
        )
        if row["kind"] == "files":
            state = "files"
        need(
            row["kind"] == state
            and row["offset"] == len(result[state])
            and row["offset"] % 24 == 0
            and len(result[state]) + len(row["rows"]) <= summary[state]
        )
        result[state].extend(row["rows"])
    need(all(len(result[k]) == summary[k] for k in result))
    names = []
    for row in result["modules"]:
        need(
            type(row) is list
            and len(row) == 5
            and all(type(x) is str and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.]{0,255}", x) is not None for x in row[:2])
            and row[2] in ("B", "F", "N", "S")
        )
        names.append(row[0])
        if row[2] in ("B", "F"):
            need(row[3:] == [None, None])
        else:
            need(
                type(row[3]) is list
                and len(row[3]) == 2
                and row[3][0] == "S"
                and type(row[3][1]) is str
                and len(row[3][1]) <= 512
            )
            if row[2] == "N":
                need(row[4] is None)
            else:
                need(
                    type(row[4]) is list
                    and len(row[4]) == 3
                    and row[4][0] == "S"
                    and type(row[4][1]) is str
                    and len(row[4][1]) <= 512
                    and row[4][2] in ("PRESENT", "ABSENT_FILE", "ABSENT_PARENT")
                )
    need(names == sorted(set(names)) and set(DIRECT) <= set(names))
    paths = [profile_path(row) for row in result["files"]]
    need(
        paths == sorted(set(paths))
        and sum(row[0] == "P" for row in result["files"]) == 1
        and sum(row[0] == "C" for row in result["files"]) == 1
        and sum(row[2] for row in result["files"]) == summary["bytes"]
    )
    stock_roles = {(row[0], row[1]) for row in result["files"]}
    for row in result["modules"]:
        if row[2] in ("S", "N"):
            origin = tuple(row[3])
            need(origin in stock_roles and row[3][1].endswith(".py" if row[2] == "S" else ".so"))
            if row[2] == "S":
                cache = tuple(row[4][:2])
                need(cache[1].endswith(".pyc") and (cache in stock_roles) == (row[4][2] == "PRESENT"))
    body = wire(result)
    need(len(body) == summary["profileBytes"] and sha(body) == summary["profileSHA256"])
    return body, summary


def stock_hold(output):
    """Recognize only the held stock actor's finite known refusal wire."""
    initial = SUMMARY + b'{"state":"HOLD","phase":"BOOT","candidate":false,"successor":false}\n'
    if output == initial:
        return {"stockState": "HOLD", "stockPhase": "BOOT", "stockKnownClose": False, "stockReason": "INITIAL"}
    need(
        type(output) is bytes
        and 0 < len(output) <= 8192
        and output.startswith(SUMMARY)
        and output.endswith(b"\n")
        and output.count(b"\n") == 1
    )
    value = strict(output[len(SUMMARY) : -1], 8192)
    base = {"state", "phase", "knownClose", "stockAdmission", "candidate", "successor"}
    need(
        type(value) is dict
        and base <= set(value)
        and value["state"] in ("HOLD", "UNKNOWN")
        and value["phase"] in ("BOOT", "IMPORTS", "ROSTER", "HELD", "REJOIN", "CLOSE")
        and type(value["knownClose"]) is bool
        and all(value[k] is False for k in ("stockAdmission", "candidate", "successor"))
        and (value["state"] != "UNKNOWN" or value["knownClose"] is False)
    )
    result = {"stockState": value["state"], "stockPhase": value["phase"], "stockKnownClose": value["knownClose"]}
    extra = set(value) - base
    if not value["knownClose"] or value["phase"] not in ("BOOT", "ROSTER"):
        need(not extra)
    elif value["phase"] == "BOOT":
        need(extra == {"bootSite"} and value["bootSite"] in BOOT_SITES)
        result["stockReason"] = value["bootSite"]
    else:
        need(
            extra in ({"rosterReason"}, {"rosterReason", "rootSite", "rootClass"})
            and value["rosterReason"] in ROSTER_REASONS
        )
        result["stockReason"] = value["rosterReason"]
        if "rootSite" in extra:
            need(
                value["rosterReason"] == "ROLE_ROOT"
                and value["rootSite"] in ROOT_SITES
                and value["rootClass"] in ROOT_CLASSES
            )
            result.update({"rootSite": value["rootSite"], "rootClass": value["rootClass"]})
    return result


def metadata_hold(output):
    need(type(output) is bytes and 0 < len(output) <= 256)
    for phase in ("BOOT", "STOCK", "NETWORK", "REJOIN", "OUTPUT"):
        if output == ("FLITZ_R5_METADATA_CHILD HOLD phase=" + phase + " successor=NO\n").encode("ascii"):
            return phase
    raise Hold()


def metadata_receipt(output, authority, profile):
    need(type(output) is bytes and 0 < len(output) <= 16384 and output.endswith(b"\n") and output.count(b"\n") == 1)
    value = strict(output[:-1], 16384)
    fixed = {
        "state": "PUBLIC_METADATA_OBSERVED",
        "profile_sha256": sha(profile),
        "known_stock_and_stage_close": True,
        "network": "FIXED_SIX_PUBLIC_METADATA",
        "crypto_verified": False,
        "supplier_wheel": False,
        "installed": False,
        "activation": False,
    }
    need(
        type(value) is dict
        and set(value) == set(fixed) | {"rows", "files"}
        and all(value[k] == v and type(value[k]) is type(v) for k, v in fixed.items())
    )
    rows, files = value["rows"], value["files"]
    need(type(rows) is list and len(rows) == 3 and type(files) is list and len(files) == 9)
    names = []
    for f in files:
        need(
            type(f) is dict
            and set(f) == {"name", "bytes", "sha256"}
            and f["name"] in OUTPUTS
            and type(f["bytes"]) is int
            and 0 < f["bytes"] <= (1024**2 if f["name"].endswith(".release.json") else 65536)
            and hex64(f["sha256"])
        )
        names.append(f["name"])
    need(tuple(names) == OUTPUTS)
    refs = {f["name"]: f for f in files}
    for row, a in zip(rows, authority, strict=True):
        need(
            type(row) is dict
            and set(row)
            == {
                "name",
                "wheel",
                "wheel_bytes",
                "wheel_sha256",
                "uploaded",
                "release_bytes",
                "release_sha256",
                "provenance_bytes",
                "provenance_sha256",
                "bundle_bytes",
                "bundle_sha256",
                "certificate_sha256",
                "statement_sha256",
                "signature_sha256",
            }
            and row["name"] == a["name"]
            and row["wheel"] == a["filename"]
            and type(row["wheel_bytes"]) is int
            and 0 < row["wheel_bytes"] <= a["max_bytes"]
            and (a["bytes"] is None or row["wheel_bytes"] == a["bytes"])
            and row["wheel_sha256"] == a["sha256"]
        )
        need(
            type(row["uploaded"]) is str
            and re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d{1,9})?Z", row["uploaded"]) is not None
            and row["uploaded"].startswith(a["upload_date"] + "T")
            and all(hex64(row[k]) for k in ("certificate_sha256", "statement_sha256", "signature_sha256"))
        )
        for kind in ("release", "provenance", "bundle"):
            f = refs[a["name"] + "." + kind + ".json"]
            need(
                type(row[kind + "_bytes"]) is int
                and row[kind + "_bytes"] == f["bytes"]
                and row[kind + "_sha256"] == f["sha256"]
            )
    return value


def main():
    global PHASE, UNKNOWN, STOCK_HOLD, METADATA_HOLD
    need(
        sys.platform == "linux"
        and tuple(sys.version_info) == (3, 14, 4, "final", 0)
        and sys.executable == PYTHON
        and os.readlink("/proc/self/exe") == PYTHON
        and sys.flags.isolated
        == sys.flags.no_site
        == sys.flags.ignore_environment
        == sys.flags.dont_write_bytecode
        == 1
        and sys.flags.optimize == 0
        and tuple(sys.path) == ("/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload")
        and os.getuid() == os.geteuid() > 0
        and os.getgid() == os.getegid() > 0
        and dict(os.environ).keys()
        == (BASE | {"FLITZ_WORKSPACE": "", "FLITZ_TEMP": "", "FLITZ_HEAD": "", "FLITZ_RUN_ID": ""}).keys()
        and all(os.environ[k] == v for k, v in BASE.items())
        and os.environ["FLITZ_WORKSPACE"] == ROOT
        and os.environ["FLITZ_TEMP"] == TEMP
        and re.fullmatch(r"[0-9a-f]{40}", os.environ["FLITZ_HEAD"]) is not None
        and re.fullmatch(r"[1-9][0-9]{0,31}", os.environ["FLITZ_RUN_ID"]) is not None
    )
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_AS, (1024**3, 1024**3))
    resource.setrlimit(resource.RLIMIT_FSIZE, (2 * 1024**2, 2 * 1024**2))
    resource.setrlimit(resource.RLIMIT_CPU, (160, 160))
    soft, hard = resource.getrlimit(resource.RLIMIT_NOFILE)
    need(soft >= 768 and (hard == resource.RLIM_INFINITY or hard >= 768))
    resource.setrlimit(resource.RLIMIT_NOFILE, (768, 768))
    PHASE = "SOURCE"
    base = held_dir(ROOT)
    bodies = {leaf: held_relative(base, ROOT, rel, expected) for rel, (leaf, expected) in ROLE_PINS.items()}
    py_gate()
    repeat_sources()
    need(os.path.realpath(TEMP) == TEMP)
    temp_fd = os.open(TEMP, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    temp_mark = mark(os.fstat(temp_fd))
    need(clean_dir(temp_mark) and temp_mark[4] == os.geteuid() and mark(os.lstat(TEMP)) == temp_mark)
    stage_name = "flitz-r5-metadata-" + os.urandom(16).hex()
    os.mkdir(stage_name, 0o700, dir_fd=temp_fd)
    stage = TEMP + "/" + stage_name
    stage_fd = os.open(stage_name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC, dir_fd=temp_fd)
    stage_mark = mark(os.fstat(stage_fd))
    need(
        clean_dir(stage_mark, True)
        and mark(os.lstat(stage)) == stage_mark == mark(os.stat(stage_name, dir_fd=temp_fd, follow_symlinks=False))
    )
    made = {name: save(stage_fd, name, raw) for name, raw in bodies.items()}
    PHASE = "STOCK"
    py_gate()
    repeat_sources()
    rc, out, err = own_run(stage, "flitz_r5_tls_stock.py", bodies["flitz_r5_tls_stock.py"])
    if rc == 78 and not err:
        STOCK_HOLD = stock_hold(out)
        UNKNOWN = STOCK_HOLD["stockState"] == "UNKNOWN"
    need(rc == 0 and not err)
    profile, summary = parse_profile(out)
    made["profile.json"] = save(stage_fd, "profile.json", profile)
    authority = strict(bodies["authority.json"], 8192)
    need(type(authority) is list and [row["name"] for row in authority] == ["wcmatch", "bracex", "clang-format"])
    ca, trusted, gh_summary = gh_trust(stage, stage_fd, profile, made)
    stage_bodies = bodies | {"profile.json": profile, "ca.pem": ca, "trusted_root.jsonl": trusted}
    PHASE = "PRE_NETWORK"
    for name, m in made.items():
        raw = stage_bodies[name]
        rejoin_file(stage_fd, name, (len(raw), sha(raw)), m)
    need(set(os.listdir(stage_fd)) == set(made) | {"gh-home"})
    py_gate()
    repeat_sources()
    PHASE = "METADATA"
    rc, out, err = own_run(stage, "flitz_r5_metadata_collect.py", bodies["flitz_r5_metadata_collect.py"], profile)
    if rc == 78 and not err:
        METADATA_HOLD = metadata_hold(out)
    need(rc == 0 and not err)
    observed = metadata_receipt(out, authority, profile)
    PHASE = "REJOIN"
    for item in observed["files"]:
        rejoin_file(stage_fd, item["name"], (item["bytes"], item["sha256"]))
    for name, m in made.items():
        raw = stage_bodies[name]
        rejoin_file(stage_fd, name, (len(raw), sha(raw)), m)
    need(
        set(os.listdir(stage_fd)) == set(made) | set(OUTPUTS) | {"gh-home"}
        and mark(os.fstat(stage_fd))[:6] == stage_mark[:6]
        and mark(os.lstat(stage)) == mark(os.fstat(stage_fd))
    )
    py_gate()
    retire_sources()
    final_stage = mark(os.fstat(stage_fd))
    need(final_stage == mark(os.lstat(stage)) == mark(os.stat(stage_name, dir_fd=temp_fd, follow_symlinks=False)))
    os.close(stage_fd)
    need(mark(os.lstat(stage)) == final_stage)
    current_temp = mark(os.fstat(temp_fd))
    need(
        current_temp == mark(os.lstat(TEMP))
        and tuple(current_temp[i] for i in (0, 1, 2, 4, 5)) == tuple(temp_mark[i] for i in (0, 1, 2, 4, 5))
    )
    os.close(temp_fd)
    need(mark(os.lstat(TEMP)) == current_temp)
    print(
        MARKER
        + wire(
            {
                "state": "GH_TUF_AND_PUBLIC_METADATA_OBSERVED",
                "ghTrust": gh_summary,
                "stockProfileSHA256": sha(profile),
                "stockFiles": summary["files"],
                "stockModules": summary["modules"],
                "stockBytes": summary["bytes"],
                "rows": observed["rows"],
                "publicMetadataFiles": 9,
                "knownClose": True,
                "stockAdmission": False,
                "cryptoVerified": False,
                "supplierWheel": False,
                "installed": False,
                "activated": False,
            }
        ).decode("ascii"),
        flush=True,
    )
    return 0


if __name__ == "__main__":
    try:
        code = main()
    except BaseException:
        # No raw output, unknown stage/contact, retry or successor. OS process
        # retirement closes any still-owned file handles; no close claim here.
        value = {"state": "UNKNOWN" if UNKNOWN else "HOLD", "phase": PHASE, "knownClose": False, "successor": False}
        if PHASE == "STOCK" and STOCK_HOLD is not None:
            value["stockHold"] = STOCK_HOLD
        if PHASE == "METADATA" and METADATA_HOLD is not None:
            value["metadataChildPhase"] = METADATA_HOLD
        print(MARKER + wire(value).decode("ascii"), flush=True)
        code = 79 if UNKNOWN else 78
    raise SystemExit(code)
