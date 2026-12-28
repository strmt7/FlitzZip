# First-party fixed public-wheel body custody. No supplier execution or body export.
import os
import stat
import sys


def boot_need(ok):
    if not ok:
        print(
            'FLITZ_PRIVATE_WHEEL_BODY {"state":"HOLD","phase":"bootstrap","reason":"STOCK_BOOTSTRAP","ordinal":-1,'
            '"network_attempted":false,"completed":0,"socket_close_known":true,'
            '"wheel_bytes":0,"custody_close_known":true,"supplier_execution":false,"successor":false}',
            flush=True,
        )
        raise SystemExit(78)


boot_need(
    sys.platform == "linux"
    and tuple(sys.version_info) == (3, 14, 4, "final", 0)
    and sys.executable == "/usr/bin/python3.14"
    and os.readlink("/proc/self/exe") == sys.executable
    and sys.flags.isolated == sys.flags.no_site == sys.flags.ignore_environment == sys.flags.dont_write_bytecode == 1
    and sys.flags.optimize == 0
    and sys.path == ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"]
    and os.getuid() == os.geteuid() != 0
    and os.getgid() == os.getegid()
    and set(os.environ) == {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL"}
    and os.environ["PATH"] == "/usr/bin:/bin"
    and os.environ["LANG"] == os.environ["LC_ALL"] == "C.UTF-8"
)
for fixed in (
    "/",
    "/usr",
    "/usr/bin",
    "/usr/lib",
    "/usr/lib/python3.14",
    "/usr/lib/python3.14/lib-dynload",
    "/etc",
    "/etc/ssl",
    "/etc/ssl/certs",
):
    observed = os.lstat(fixed)
    boot_need(
        stat.S_ISDIR(observed.st_mode) and observed.st_uid == observed.st_gid == 0 and not observed.st_mode & 0o7022
    )
boot_need(not os.path.lexists("/usr/lib/python314.zip"))

# Exact selected first-party stock tag source (no supplier import).
# First-party narrow CP314 glibc x86_64 tag relation; no supplier import.
# The stock interpreter and same-held ELF role are admitted by an external
# protected launcher before this code runs. This is not a general tag resolver.


def _boot_stock_tag_imports():
    # Keep these fixed imports after the preceding protected stock gates.
    # os/stat/sys are already the exact initial module bindings.
    global hashlib, importlib, json, re, struct, sysconfig, dataclass
    import hashlib
    import importlib.machinery
    import json
    import re
    import struct
    import sysconfig
    from dataclasses import dataclass


_boot_stock_tag_imports()

EXECUTABLE = "/usr/bin/python3.14"
INTERPRETERS = frozenset(
    {
        b"/lib64/ld-linux-x86-64.so.2\0",
        b"/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2\0",
    }
)
MAX_EXE = 64 * 1024**2
SHA = re.compile(r"[a-f0-9]{64}")


class Hold(ValueError):
    """Finite stock tag refusal."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


@dataclass(frozen=True)
class HostFacts:
    version: tuple
    implementation: str
    cache_tag: str
    abi_flags: str
    debug: int
    gil_disabled: int | None
    soabi: str
    extension: str
    multiarch: str
    nodot: str
    platform: str
    system: str
    machine: str
    pointer_bytes: int
    byteorder: str
    glibc: str
    interpreter: bytes
    manylinux_override: bool


def build_tags(facts):
    need(type(facts) is HostFacts, "HOST_FACTS")
    need(
        type(facts.version) is tuple
        and len(facts.version) == 5
        and all(type(facts.version[i]) is int for i in (0, 1, 2, 4))
        and facts.version == (3, 14, 4, "final", 0)
        and facts.implementation == "cpython"
        and facts.cache_tag == "cpython-314"
        and facts.abi_flags == ""
        and type(facts.debug) is int
        and facts.debug == 0
        and (facts.gil_disabled is None or type(facts.gil_disabled) is int and facts.gil_disabled == 0)
        and facts.soabi == "cpython-314-x86_64-linux-gnu"
        and facts.extension == ".cpython-314-x86_64-linux-gnu.so"
        and facts.multiarch == "x86_64-linux-gnu"
        and facts.nodot == "314",
        "HOST_ABI",
    )
    need(
        (facts.platform, facts.system, facts.machine, facts.pointer_bytes, facts.byteorder)
        == ("linux-x86_64", "Linux", "x86_64", 8, "little")
        and type(facts.interpreter) is bytes
        and facts.interpreter in INTERPRETERS
        and facts.manylinux_override is False,
        "HOST_PLATFORM",
    )
    glibc = re.fullmatch(r"glibc 2\.([0-9]{2})", facts.glibc) if type(facts.glibc) is str else None
    need(glibc is not None, "HOST_GLIBC")
    minor = int(glibc.group(1))
    need(34 <= minor <= 55, "HOST_GLIBC")

    # The locked packaging 26.3 platform preference puts native Linux first.
    # This original fixed-host matrix uses the published compatibility rules:
    # stable CP ABI from 3.2 and older glibc 2.x down to the x86_64 floor 2.5.
    aliases = {17: "manylinux2014_x86_64", 12: "manylinux2010_x86_64", 5: "manylinux1_x86_64"}
    platforms = ["linux_x86_64"]
    for value in range(minor, 4, -1):
        platforms.append(f"manylinux_2_{value}_x86_64")
        if value in aliases:
            platforms.append(aliases[value])
    need(len(platforms) == minor and len(set(platforms)) == minor, "TAG_MATH")
    python_compat = ("py314", "py3") + tuple(f"py3{value}" for value in range(13, -1, -1))
    families = [
        ("cp314", "cp314"),
        ("cp314", "abi3"),
        ("cp314", "none"),
        *((f"cp3{value}", "abi3") for value in range(13, 1, -1)),
        *((value, "none") for value in python_compat),
    ]
    tags = tuple((python, abi, platform) for python, abi in families for platform in platforms)
    tags += (("cp314", "none", "any"),) + tuple((value, "none", "any") for value in python_compat)
    need(len(tags) == 31 * minor + 17 and len(tags) == len(set(tags)) and len(tags) <= 2048, "TAG_MATH")
    return tags


def tag_digest(tags):
    raw = json.dumps(tags, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    return hashlib.sha256(raw).hexdigest()


def elf_mark(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def held_read(fd, extent, offset, count):
    need(
        type(count) is int and type(offset) is int and 0 <= offset <= extent and 0 <= count <= extent - offset,
        "ELF_RANGE",
    )
    data = bytearray()
    while len(data) < count:
        part = os.pread(fd, count - len(data), offset + len(data))
        need(type(part) is bytes and 0 < len(part) <= count - len(data), "ELF_READ")
        data.extend(part)
    return bytes(data)


def held_hash(fd, extent):
    digest = hashlib.sha256()
    for offset in range(0, extent, 1024**2):
        digest.update(held_read(fd, extent, offset, min(1024**2, extent - offset)))
    need(os.pread(fd, 1, extent) == b"", "ELF_EXTENT")
    return digest.hexdigest()


def parse_interp(header, table, extent):
    need(type(header) is bytes and len(header) == 64, "ELF_HEADER")
    ident, kind, machine, version, _, offset, _, _, ehsize, phsize, phnum, *_ = struct.unpack(
        "<16sHHIQQQIHHHHHH", header
    )
    need(
        ident[:7] == b"\x7fELF\x02\x01\x01"
        and kind in (2, 3)
        and machine == 62
        and version == 1
        and ehsize == 64
        and phsize == 56
        and 1 <= phnum <= 128
        and 64 <= offset <= extent,
        "ELF_HEADER",
    )
    need(type(table) is bytes and len(table) == phnum * phsize <= extent - offset, "ELF_TABLE")
    selected = []
    for pos in range(0, len(table), phsize):
        kind, _, file_offset, _, _, size, memsize, _ = struct.unpack_from("<IIQQQQQQ", table, pos)
        if kind == 3:
            need(0 < size <= 128 and size == memsize and 64 <= file_offset <= extent - size, "ELF_INTERP")
            selected.append((file_offset, size))
    need(len(selected) == 1, "ELF_INTERP")
    return selected[0]


def held_interpreter(fd, extent, digest):
    need(type(fd) is int and fd >= 3 and not os.get_inheritable(fd), "ELF_FD")
    need(
        type(extent) is int and 64 <= extent <= MAX_EXE and type(digest) is str and SHA.fullmatch(digest),
        "ELF_PIN",
    )
    info = os.fstat(fd)
    initial = elf_mark(info)
    need(
        stat.S_ISREG(info.st_mode)
        and info.st_uid == 0
        and info.st_nlink == 1
        and info.st_dev > 0
        and info.st_ino > 0
        and info.st_size == extent
        and not (info.st_mode & 0o7022),
        "ELF_FD",
    )
    current = os.stat("/proc/self/exe")
    need(elf_mark(current) == initial and held_hash(fd, extent) == digest, "ELF_PIN")
    header = held_read(fd, extent, 0, 64)
    values = struct.unpack("<16sHHIQQQIHHHHHH", header)
    table_offset, phsize, phnum = values[5], values[9], values[10]
    # Check bounds before reading any variable extent or offset.
    need(phsize == 56 and 1 <= phnum <= 128 and 64 <= table_offset <= extent - phsize * phnum, "ELF_TABLE")
    table = held_read(fd, extent, table_offset, phsize * phnum)
    offset, size = parse_interp(header, table, extent)
    interp = held_read(fd, extent, offset, size)
    need(interp in INTERPRETERS, "ELF_INTERP")
    need(
        held_hash(fd, extent) == digest
        and elf_mark(os.fstat(fd)) == initial
        and elf_mark(os.stat("/proc/self/exe")) == initial,
        "ELF_REPEAT",
    )
    return interp


def stock_tags(fd, extent, digest):
    """Actual protected stock CP314 metadata. Caller owns the validated fd/close."""
    need(
        sys.executable == EXECUTABLE
        and os.readlink("/proc/self/exe") == EXECUTABLE
        and sys.flags.isolated == 1
        and sys.flags.no_site == 1
        and sys.flags.dont_write_bytecode == 1
        and sys.flags.ignore_environment == 1,
        "STOCK_INTERPRETER",
    )
    interp = held_interpreter(fd, extent, digest)
    override = (
        "_manylinux" in sys.modules
        or importlib.machinery.BuiltinImporter.find_spec("_manylinux") is not None
        or importlib.machinery.FrozenImporter.find_spec("_manylinux") is not None
        or importlib.machinery.PathFinder.find_spec("_manylinux", sys.path) is not None
    )
    host = os.uname()
    cfg = sysconfig.get_config_var
    facts = HostFacts(
        tuple(sys.version_info),
        sys.implementation.name,
        sys.implementation.cache_tag,
        sys.abiflags,
        cfg("Py_DEBUG"),
        cfg("Py_GIL_DISABLED"),
        cfg("SOABI"),
        cfg("EXT_SUFFIX"),
        cfg("MULTIARCH"),
        str(cfg("py_version_nodot")),
        sysconfig.get_platform(),
        host.sysname,
        host.machine,
        struct.calcsize("P"),
        sys.byteorder,
        os.confstr("CS_GNU_LIBC_VERSION"),
        interp,
        override,
    )
    tags = build_tags(facts)
    # This tuple stays private and only feeds exact wheel selection.
    return tags, {"state": "STOCK_CP314_TAG_RELATION", "tags": len(tags), "tag_sha256": tag_digest(tags)}


# Private inert TLS/stock closure only, no registry or PyPI request.
def _boot_transport_imports():
    # The original fixed late import order stays after the stock tag source.
    global _imp, collections, errno, fcntl, http, itertools, math, pathlib
    global socket, ssl, time, types, urllib, uuid, zipimport
    import _imp
    import collections.abc
    import errno
    import fcntl
    import http.client
    import itertools
    import math
    import pathlib
    import socket
    import ssl
    import time
    import types
    import urllib.parse
    import uuid
    import zipimport


_boot_transport_imports()

CA = pathlib.Path("/etc/ssl/certs/ca-certificates.crt")
CACHE = pathlib.Path("/etc/ld.so.cache")
CONFIG = pathlib.Path("/etc/ssl/openssl.cnf")
STOCK_EXTRA = {CA: 4 * 1024**2, CACHE: 1024**2, CONFIG: 1024**2}
EMPTY = frozenset(
    {
        "/usr/lib/python3.14/urllib/__init__.py",
        "/usr/lib/python3.14/compression/__init__.py",
        "/usr/lib/python3.14/compression/_common/__init__.py",
    }
)
FIXED_SYS_PATH = ("/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload")
PHASE = "boundary"
STOCK_ORDINAL = -1
AUDIT_STICKY = False
AUDIT_PROBE = 0
machinery = importlib.machinery
STOCK_PATH = list(FIXED_SYS_PATH)
PRELOADED = (
    ("http.client", http.client),
    ("socket", socket),
    ("ssl", ssl),
    ("uuid", uuid),
    ("math", math),
    ("itertools", itertools),
    ("urllib.parse", urllib.parse),
    ("collections.abc", collections.abc),
)


def bounded_names(path, cap):
    result = set()
    with os.scandir(path) as iterator:
        for entry in iterator:
            need(len(result) < cap and entry.name not in result, "ROSTER")
            result.add(entry.name)
    return result


def fd_roster(expected):
    names = bounded_names("/proc/self/fd", len(expected) + 1)
    need(all(re.fullmatch(r"0|[1-9][0-9]{0,2}", name) for name in names), "FD_ROSTER")
    actual = set()
    gone = 0
    for name in names:
        fd = int(name)
        try:
            flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        except OSError as error:
            need(error.errno == errno.EBADF and fd not in expected, "FD_ROSTER")
            gone += 1
        else:
            need(type(flags) is int and (fd < 3 or flags == fcntl.FD_CLOEXEC), "FD_ROSTER")
            actual.add(fd)
    need(actual == expected and gone <= 1, "FD_ROSTER")


def hook_need(ok):
    need(ok, "STOCK_HOOKS")


def identity_roster():
    expected = (machinery.BuiltinImporter, machinery.FrozenImporter, machinery.PathFinder)
    hook_need(len(sys.meta_path) == 3 and all(a is b for a, b in zip(sys.meta_path, expected, strict=True)))
    hook_need(len(sys.path_hooks) == 2 and sys.path_hooks[0] is zipimport.zipimporter)
    hook = sys.path_hooks[1]
    hook_need(
        type(hook) is types.FunctionType
        and hook.__module__ == "_frozen_importlib_external"
        and hook.__qualname__ == "FileFinder.path_hook.<locals>.path_hook_for_FileFinder"
        and hook.__code__.co_filename == "<frozen importlib._bootstrap_external>"
        and hook.__code__.co_freevars == ("cls", "loader_details")
        and hook.__closure__ is not None
        and len(hook.__closure__) == 2
    )
    cls, details = (cell.cell_contents for cell in hook.__closure__)
    hook_need(cls is machinery.FileFinder and type(details) is tuple and len(details) == 3)
    loader_roles = (
        (machinery.ExtensionFileLoader, machinery.EXTENSION_SUFFIXES),
        (machinery.SourceFileLoader, machinery.SOURCE_SUFFIXES),
        (machinery.SourcelessFileLoader, machinery.BYTECODE_SUFFIXES),
    )
    for (loader, suffixes), (want, want_suffixes) in zip(details, loader_roles, strict=True):
        hook_need(loader is want and suffixes == want_suffixes)
    suffixes = machinery.EXTENSION_SUFFIXES
    hook_need(
        type(suffixes) is list
        and suffixes == _imp.extension_suffixes()
        and 3 <= len(suffixes) <= 4
        and len(set(suffixes)) == len(suffixes)
        and suffixes[0] == ".cpython-314-x86_64-linux-gnu.so"
        and suffixes[-1] == ".so"
        and set(suffixes[1:-1]) <= {".abi3.so", ".abi3-x86_64-linux-gnu.so"}
        and ".abi3.so" in suffixes
        and machinery.SOURCE_SUFFIXES == [".py"]
        and machinery.BYTECODE_SUFFIXES == [".pyc"]
    )
    hook_need(zipimport.__spec__.origin == "frozen")
    hook_need(sys.path == STOCK_PATH)
    return tuple(sys.meta_path), tuple(sys.path_hooks)


def stock_cache():
    cache = dict(sys.path_importer_cache)
    for path, loader in cache.items():
        hook_need(
            type(path) is str
            and (path == STOCK_PATH[0] or path == STOCK_PATH[1] or path.startswith(STOCK_PATH[1] + "/"))
            and (loader is None or (type(loader) is machinery.FileFinder and loader.path == path))
        )
    hook_need(type(zipimport._zip_directory_cache) is dict and not zipimport._zip_directory_cache)
    return cache


def cache_matches(before):
    return set(sys.path_importer_cache) == set(before) and all(
        sys.path_importer_cache[k] is v for k, v in before.items()
    )


def boundary_repeat():
    need(tuple(sys.path) == FIXED_SYS_PATH and not os.path.lexists(FIXED_SYS_PATH[0]), "STOCK_PATH")
    identity_roster()
    stock_cache()
    need(all(sys.modules.get(name) is module for name, module in PRELOADED), "STOCK_PRELOAD")
    need(os.getuid() == os.geteuid() != 0 and os.getgid() == os.getegid(), "STOCK_UID")
    with open("/proc/self/status", "rb") as stream:
        raw = stream.read(16385)
    need(len(raw) <= 16384, "STOCK_PROCESS")
    for role in (b"CapInh", b"CapPrm", b"CapEff", b"CapAmb"):
        need(re.findall(rb"^" + role + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16], "STOCK_PROCESS")
    need(re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"], "STOCK_PROCESS")
    need(bounded_names("/proc/self/task", 1) == {str(os.getpid())}, "STOCK_PROCESS")


def protected_dir(path):
    need(path.is_absolute() and path.resolve(strict=True) == path, "STOCK_PARENT")
    for parent in (path, *path.parents):
        mark = parent.lstat()
        need(
            stat.S_ISDIR(mark.st_mode) and mark.st_uid == mark.st_gid == 0 and not mark.st_mode & 0o7022,
            "STOCK_PARENT",
        )


def stable_path(path, cap, collect=False):
    need(path.is_absolute() and (path in STOCK_EXTRA or str(path).startswith("/usr/")), "STOCK_ROLE")
    need(path.resolve(strict=True) == path, "STOCK_ROLE")
    protected_dir(path.parent)
    mark = path.lstat()
    initial = elf_mark(mark)
    need(
        stat.S_ISREG(mark.st_mode)
        and mark.st_uid == mark.st_gid == 0
        and mark.st_nlink == 1
        and not mark.st_mode & 0o7022
        and mark.st_dev > 0
        and mark.st_ino > 0
        and (0 < mark.st_size <= cap or str(path) in EMPTY and mark.st_size == 0),
        "STOCK_FILE",
    )
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        need(not os.get_inheritable(fd) and elf_mark(os.fstat(fd)) == initial, "STOCK_OPEN")
        digest = hashlib.sha256()
        body = bytearray() if collect else None
        offset = 0
        while offset < mark.st_size:
            chunk = os.pread(fd, min(65536, mark.st_size - offset), offset)
            need(type(chunk) is bytes and 0 < len(chunk) <= min(65536, mark.st_size - offset), "STOCK_READ")
            digest.update(chunk)
            if body is not None:
                body.extend(chunk)
            offset += len(chunk)
        need(os.pread(fd, 1, offset) == b"" and offset == mark.st_size, "STOCK_EOF")
        need(elf_mark(os.fstat(fd)) == elf_mark(path.lstat()) == initial, "STOCK_REPEAT")
    finally:
        os.close(fd)
    try:
        os.fstat(fd)
    except OSError as error:
        need(error.errno == errno.EBADF, "STOCK_CLOSE")
    else:
        need(False, "STOCK_CLOSE")
    need(elf_mark(path.lstat()) == initial, "STOCK_REPEAT")
    return initial, digest.hexdigest(), bytes(body) if body is not None else None


def stock_closure():
    global STOCK_ORDINAL
    STOCK_ORDINAL = -1
    boundary_repeat()
    paths = {pathlib.Path(EXECUTABLE), *STOCK_EXTRA}
    for name, module in tuple(sys.modules.items()):
        need(type(module) is types.ModuleType, "STOCK_MODULE")
        spec = getattr(module, "__spec__", None)
        need(spec is not None or name == "__main__", "STOCK_MODULE")
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            path = pathlib.Path(origin)
            need(path.is_absolute(), "STOCK_ORIGIN")
            paths.add(path.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16, "STOCK_LOCATION")
            for location in locations:
                protected_dir(pathlib.Path(location).resolve(strict=True))
    with open("/proc/self/maps", "rb") as stream:
        raw = stream.read(1024**2 + 1)
    need(len(raw) <= 1024**2, "STOCK_MAP")
    mapped = set()
    for line in raw.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = pathlib.Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"), "STOCK_MAP")
            mapped.add(path.resolve(strict=True))
    paths.update(mapped)
    basenames = {path.name for path in mapped}
    need(
        "python3.14" in basenames
        and "ld-linux-x86-64.so.2" in basenames
        and "libssl.so.3" in basenames
        and "libcrypto.so.3" in basenames
        and any(name.startswith("_ssl.cpython-314-") and name.endswith(".so") for name in basenames)
        and any(name.startswith("_hashlib.cpython-314-") and name.endswith(".so") for name in basenames),
        "STOCK_TLS_MAP",
    )
    need(1 <= len(paths) <= 256, "STOCK_ROSTER")
    out = {}
    total = 0
    for ordinal, path in enumerate(sorted(paths)):
        STOCK_ORDINAL = ordinal
        need(time.monotonic() < DEADLINE, "STOCK_WALL")
        row = stable_path(path, STOCK_EXTRA.get(path, 64 * 1024**2))
        total += row[0][6]
        need(total <= 192 * 1024**2, "STOCK_TOTAL")
        out[str(path)] = row[:2]
    return out, total


BODY_SCOPE = None


def audit(event, args):
    global AUDIT_STICKY, AUDIT_PROBE, FILE_EVENTS, FILE_SCOPE_HIT
    if event == "flitz.private.stock.audit_probe":
        need(args == ("fixed-stock-registration", 1) and AUDIT_PROBE == 0, "AUDIT_PROBE")
        AUDIT_PROBE = 1
        return
    if event.startswith(("socket.", "http.client.")):
        try:
            need(BODY_SCOPE is not None and BODY_SCOPE.active, "AUDIT")
            BODY_SCOPE.event(event, args)
            return
        except Exception:
            AUDIT_STICKY = True
            raise Hold("AUDIT") from None
    writing = False
    if event == "open":
        mode, flags = args[1], args[2]
        writing = type(mode) is str and any(value in mode for value in "wax+")
        writing |= type(flags) is int and bool(
            flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
        )
    if event == "os.mkdir" or writing:
        try:
            need(FILE_SCOPE is not None and not FILE_SCOPE_HIT and file_event(FILE_SCOPE, event, args), "AUDIT")
            FILE_SCOPE_HIT = True
            FILE_EVENTS += 1
            return
        except Exception:
            AUDIT_STICKY = True
            raise Hold("AUDIT") from None
    forbidden = event.startswith(("ctypes.", "subprocess.")) or event in {
        "os.system",
        "os.exec",
        "os.posix_spawn",
        "os.fork",
        "os.forkpty",
        "os.kill",
        "os.remove",
        "os.rename",
        "os.mkdir",
        "os.rmdir",
        "os.link",
        "os.symlink",
        "os.chmod",
        "os.chdir",
        "os.chown",
        "os.truncate",
        "os.fchdir",
        "os.utime",
        "os.setxattr",
        "os.removexattr",
        "os.mknod",
    }
    if event == "open":
        mode, flags = args[1], args[2]
        forbidden |= type(mode) is str and any(value in mode for value in "wax+")
        forbidden |= type(flags) is int and bool(
            flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
        )
    if forbidden:
        AUDIT_STICKY = True
        raise Hold("AUDIT")


def stock_main():
    global PHASE
    boundary_repeat()
    fd_roster({0, 1, 2})
    sys.addaudithook(audit)
    sys.audit("flitz.private.stock.audit_probe", "fixed-stock-registration", 1)
    need(AUDIT_PROBE == 1 and not AUDIT_STICKY, "AUDIT_PROBE")
    PHASE = "stock-tag"
    exe = pathlib.Path(EXECUTABLE)
    exe_mark, exe_sha, _ = stable_path(exe, 64 * 1024**2)
    fd = os.open(exe, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        need(elf_mark(os.fstat(fd)) == exe_mark, "STOCK_OPEN")
        tags, receipt = stock_tags(fd, exe_mark[6], exe_sha)
        again, tag_repeat = stock_tags(fd, exe_mark[6], exe_sha)
        need(again == tags and tag_repeat == receipt and elf_mark(os.fstat(fd)) == exe_mark, "TAG_REPEAT")
    finally:
        os.close(fd)
    try:
        os.fstat(fd)
    except OSError as error:
        need(error.errno == errno.EBADF, "STOCK_CLOSE")
    else:
        need(False, "STOCK_CLOSE")
    fd_roster({0, 1, 2})
    PHASE = "stock-ca"
    ca_mark, ca_sha, ca = stable_path(CA, 4 * 1024**2, collect=True)
    need(ca is not None and len(ca) == ca_mark[6] and hashlib.sha256(ca).hexdigest() == ca_sha, "CA_PIN")
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    context.check_hostname = True
    context.verify_mode = ssl.CERT_REQUIRED
    context.minimum_version = ssl.TLSVersion.TLSv1_2
    context.load_verify_locations(cadata=ca.decode("ascii", "strict"))
    counts = context.cert_store_stats()
    need(
        set(counts) == {"x509", "x509_ca", "crl"}
        and all(type(value) is int and 0 <= value <= 4096 for value in counts.values())
        and counts["x509_ca"] > 0
        and counts["x509"] >= counts["x509_ca"],
        "CA_STORE",
    )
    need(
        type(ssl.OPENSSL_VERSION) is str and re.fullmatch(r"[A-Za-z0-9 ._+()-]{1,128}", ssl.OPENSSL_VERSION),
        "TLS_VERSION",
    )
    PHASE = "stock-closure"
    first, total = stock_closure()
    module_roster = dict(sys.modules)
    hooks, cache = identity_roster(), stock_cache()
    second, total_again = stock_closure()
    need(
        first == second
        and total_again == total
        and not AUDIT_STICKY
        and AUDIT_PROBE == 1
        and set(sys.modules) == set(module_roster)
        and all(sys.modules[name] is module for name, module in module_roster.items())
        and identity_roster() == hooks
        and cache_matches(cache),
        "STOCK_REPEAT",
    )
    ca_again, ca_digest, ca_body = stable_path(CA, 4 * 1024**2, collect=True)
    need((ca_again, ca_digest, ca_body) == (ca_mark, ca_sha, ca), "CA_REPEAT")
    need(time.monotonic() < DEADLINE, "STOCK_WALL")
    fd_roster({0, 1, 2})
    canonical = json.dumps(first, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    content = {path: (row[0][6], row[1]) for path, row in first.items()}
    content_raw = json.dumps(content, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    result = {
        "state": "STOCK_TAG_TLS_PREVIEW_ONLY",
        "stock_roles": len(first),
        "stock_bytes": total,
        "stock_sha256": hashlib.sha256(canonical).hexdigest(),
        "stock_content_sha256": hashlib.sha256(content_raw).hexdigest(),
        "python": "3.14.4",
        "python_bytes": exe_mark[6],
        "python_sha256": exe_sha,
        "tags": receipt["tags"],
        "tag_sha256": receipt["tag_sha256"],
        "ca_bytes": len(ca),
        "ca_sha256": ca_sha,
        "ca_count": counts,
        "openssl": ssl.OPENSSL_VERSION,
        "source_and_stock_repeat": True,
        "known_local_close": True,
        "network": False,
        "supplier_execution": False,
        "successor": False,
    }
    return result, first, ca, tags


REFUSALS = frozenset(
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
    }
)
DEADLINE = time.monotonic() + 120.0
BODY_ORDINAL = -1
BODY_COMPLETED = 0
BODY_BYTES = 0
NETWORK_ATTEMPTED = False
SOCKET_CLOSE_KNOWN = True
CUSTODY_CLOSE_KNOWN = True
BODY_BASE_DIAGNOSTIC = None

OWN_MODULES = (
    (
        "semgrep_private_registry_replay",
        8041,
        "825ad96a38ebd1f8ce00bb7195f601700d61e16e141d91f38c00024fe5c82225",
        '"""Strict private replay geometry for two fixed Semgrep CE registry packs.\n\nNo transpor'
        "t, Semgrep import, scanner patch, file access or execution here.\nOnly caller-held compl"
        'ete authenticated response bodies are eligible.\n"""\nfrom __future__ import annotations\n'
        "\nimport hashlib\nimport json\nimport math\nimport re\nfrom dataclasses import dataclass, fi"
        'eld\n\nROLES = (\n    "https://semgrep.dev/c/p/default",\n    "https://semgrep.dev/c/p/gith'
        'ub-actions",\n)\nMAX_BODY = 32 * 1024 * 1024\nMAX_TEXT = 64 * 1024 * 1024\nMAX_DEPTH = 64\nM'
        'AX_NODES = 2_000_000\nMAX_RULES = 20_000\nHEX = re.compile(r"[0-9a-f]{64}\\Z", re.ASCII)\n\n'
        '\nclass Refusal(ValueError):\n    """Finite private replay refusal without configuration '
        'text."""\n\n    def __init__(self, reason: str) -> None:\n        super().__init__(reason)'
        "\n        self.reason = reason\n\n\ndef require(condition: bool, reason: str) -> None:\n    "
        "if not condition:\n        raise Refusal(reason)\n\n\ndef sha(raw: bytes) -> str:\n    retur"
        "n hashlib.sha256(raw).hexdigest()\n\n\ndef depth(raw: bytes) -> None:\n    stack: list[int]"
        " = []\n    quoted = False\n    escaped = False\n    for byte in raw:\n        if quoted:\n  "
        "          if escaped:\n                escaped = False\n            elif byte == 92:\n    "
        "            escaped = True\n            elif byte == 34:\n                quoted = False\n"
        "        elif byte == 34:\n            quoted = True\n        elif byte in (91, 123):\n    "
        '        require(len(stack) < MAX_DEPTH, "JSON_DEPTH")\n            stack.append(93 if by'
        "te == 91 else 125)\n        elif byte in (93, 125):\n            require(bool(stack) and "
        'stack.pop() == byte, "JSON_SHAPE")\n    require(not stack and not quoted and not escaped'
        ', "JSON_SHAPE")\n\n\ndef unique(pairs: list[tuple[str, object]]) -> dict[str, object]:\n   '
        " result: dict[str, object] = {}\n    for key, value in pairs:\n        require(key not in"
        ' result, "JSON_DUPLICATE")\n        result[key] = value\n    return result\n\n\ndef constant'
        '(_value: str) -> None:\n    raise Refusal("JSON_CONSTANT")\n\n\n@dataclass(frozen=True)\ncla'
        "ss HeldBodyPin:\n    url: str\n    extent: int\n    sha256: str\n\n\n@dataclass(frozen=True)\n"
        "class ReplayPack:\n    url: str\n    response_bytes: int\n    response_sha256: str\n    con"
        "fig_text: str = field(repr=False)\n    config_bytes: int\n    config_sha256: str\n    rule"
        "_count: int\n    ordered_rule_ids_sha256: str\n\n\ndef bounded_values(root: object) -> None"
        ":\n    pending = [root]\n    nodes = 0\n    while pending:\n        value = pending.pop()\n "
        '       nodes += 1\n        require(nodes <= MAX_NODES, "JSON_NODES")\n        if type(val'
        "ue) is dict:\n            # A private SAST-only arm must not accidentally admit a remote"
        "\n            # executable rule validator or postprocessor.\n            require(\n       "
        '         not ({"validators", "postprocessor", "postprocessors"} & value.keys()),\n      '
        '          "RULE_ACTIVE_CONTENT",\n            )\n            require(len(pending) + len(v'
        'alue) <= MAX_NODES, "JSON_NODES")\n            pending.extend(value.values())\n        el'
        'if type(value) is list:\n            require(len(pending) + len(value) <= MAX_NODES, "JS'
        'ON_NODES")\n            pending.extend(value)\n        elif type(value) is float:\n       '
        '     require(math.isfinite(value), "JSON_CONSTANT")\n\n\ndef pack(raw: bytes, pin: HeldBod'
        'yPin) -> ReplayPack:\n    require(type(pin) is HeldBodyPin, "PIN_TYPE")\n    require(type'
        '(pin.url) is str and pin.url in ROLES, "PIN_URL")\n    require(type(pin.extent) is int a'
        'nd 0 < pin.extent <= MAX_BODY, "PIN_EXTENT")\n    require(\n        type(pin.sha256) is s'
        'tr and HEX.fullmatch(pin.sha256) is not None,\n        "PIN_DIGEST",\n    )\n    require(t'
        'ype(raw) is bytes and len(raw) == pin.extent, "RESPONSE_EXTENT")\n    require(sha(raw) ='
        '= pin.sha256, "RESPONSE_DIGEST")\n    depth(raw)\n    try:\n        root = json.loads(\n   '
        '         raw.decode("utf-8", errors="strict"),\n            object_pairs_hook=unique,\n  '
        "          parse_constant=constant,\n        )\n    except Refusal:\n        raise\n    exce"
        'pt (UnicodeError, ValueError, RecursionError, OverflowError):\n        raise Refusal("RE'
        'SPONSE_JSON") from None\n    require(type(root) is dict, "RESPONSE_SHAPE")\n    bounded_v'
        "alues(root)\n    # Exact upstream structured JSON branches only. String/YAML and unknown"
        "\n    # envelope shapes are deliberately unqualified, not silently normalized.\n    if ro"
        'ot.keys() == {"rules"}:\n        config = root\n    elif root.keys() == {"rule_config"} a'
        'nd type(root["rule_config"]) is dict:\n        config = root["rule_config"]\n        requ'
        'ire(config.keys() == {"rules"}, "CONFIG_SHAPE")\n    else:\n        raise Refusal("RESPON'
        'SE_SHAPE")\n    rules = config["rules"]\n    require(type(rules) is list and 0 < len(rule'
        's) <= MAX_RULES, "RULE_COUNT")\n    ids: list[str] = []\n    for rule in rules:\n        r'
        'equire(type(rule) is dict, "RULE_SHAPE")\n        ident = rule.get("id")\n        require'
        "(\n            type(ident) is str\n            and 0 < len(ident) <= 512\n            and "
        'all(32 < ord(char) < 127 for char in ident),\n            "RULE_ID",\n        )\n        m'
        'etadata = rule.get("metadata")\n        require(metadata is None or type(metadata) is di'
        'ct, "RULE_METADATA")\n        require(\n            "r2c-internal-project-depends-on" not'
        ' in rule\n            and (\n                metadata is None\n                or "product'
        '" not in metadata\n                or metadata["product"] == "sast"\n            ),\n     '
        '       "RULE_PRODUCT",\n        )\n        ids.append(ident)\n    # Match the publisher\'s '
        "json.dumps(config object) semantics exactly:\n    # default separators, insertion order,"
        " escaped Unicode, no key sorting.\n    try:\n        text = json.dumps(config)\n        en"
        'coded = text.encode("ascii", errors="strict")\n    except (UnicodeError, ValueError, Rec'
        'ursionError, OverflowError):\n        raise Refusal("CONFIG_ENCODING") from None\n    req'
        'uire(0 < len(encoded) <= MAX_TEXT, "CONFIG_EXTENT")\n    ordered = json.dumps(ids, separ'
        'ators=(",", ":"), ensure_ascii=True).encode("ascii")\n    return ReplayPack(\n        pin'
        ".url,\n        len(raw),\n        pin.sha256,\n        text,\n        len(encoded),\n       "
        ' sha(encoded),\n        len(ids),\n        sha(ordered),\n    )\n\n\nclass Replay:\n    """Sin'
        "gle-use per arm, strict ordered acquisition-only replay.\n\n    The actual qualified pare"
        "nt must independently prove held bodies, source\n    identity, stock/runtime closure, ex"
        "ternal side-effect containment, and\n    original ConfigFile construction. This helper m"
        'akes none of those claims.\n    """\n\n    def __init__(\n        self, raw: tuple[bytes, b'
        "ytes], pins: tuple[HeldBodyPin, HeldBodyPin]\n    ) -> None:\n        require(type(raw) i"
        's tuple and len(raw) == 2, "REPLAY_ROSTER")\n        require(type(pins) is tuple and len'
        '(pins) == 2, "REPLAY_ROSTER")\n        require(all(type(pin) is HeldBodyPin for pin in p'
        'ins), "PIN_TYPE")\n        require(tuple(pin.url for pin in pins) == ROLES, "REPLAY_ROST'
        'ER")\n        self._packs = tuple(\n            pack(body, pin) for body, pin in zip(raw,'
        " pins, strict=True)\n        )\n        self._next = 0\n        self._held = False\n       "
        " self._finished = False\n\n    def take(self, url: str) -> tuple[None, str, str]:\n       "
        " if (\n            self._held\n            or self._finished\n            or self._next >="
        " len(self._packs)\n            or type(url) is not str\n            or url != ROLES[self."
        '_next]\n        ):\n            self._held = True\n            raise Refusal("REPLAY_CALL"'
        ")\n        selected = self._packs[self._next]\n        self._next += 1\n        return Non"
        "e, selected.config_text, selected.url\n\n    def finish(self) -> tuple[tuple[str, int, st"
        "r, int, str, int, str], ...]:\n        if self._held or self._finished or self._next != "
        'len(self._packs):\n            self._held = True\n            raise Refusal("REPLAY_INCOM'
        'PLETE")\n        self._finished = True\n        return tuple(\n            (\n             '
        "   item.url,\n                item.response_bytes,\n                item.response_sha256,"
        "\n                item.config_bytes,\n                item.config_sha256,\n               "
        " item.rule_count,\n                item.ordered_rule_ids_sha256,\n            )\n         "
        "   for item in self._packs\n        )\n",
    ),
    (
        "flitz_semgrep_private_wheel_mirror",
        5374,
        "029ce11d1459bb61efbde06277a2193159198820a73eef1d759f84ba6b1a28bb",
        '"""Closed private wheel mirror plan. No acquisition, install, execution or distribution'
        '."""\n\nimport hashlib\nimport re\nfrom dataclasses import dataclass\n\nPLAN_PINS = (\n    (80'
        '779, "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49"),\n    (80523, "'
        '583d920b16158b5932ce705317085d72d63137dd504e827f47bc4b6ee18f1435"),\n)\nCHANGED = {\n    "'
        'bracex": (\n        "3.2.2", "3.4", "bracex-3.4-py3-none-any.whl", 15320,\n        "75f19'
        '57b8ce1f673f3d39adcf2706436a8e8a380b631fdf3f4485fe25623f86f",\n    ),\n    "semgrep": (\n '
        '       "1.185.0+flitzzip.security1", "1.185.0+flitzzip.security5",\n        "semgrep-1.1'
        '85.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl", 286716565,\n        "326b'
        '63955c896c86ff5f1eba80349c16f2cc2b71445c9bf2367c18711bb9cd4f",\n    ),\n    "wcmatch": (\n'
        '        "8.5.2", "13.0.2", "wcmatch-13.0.2-py3-none-any.whl", 59556,\n        "e1ec0c2dd'
        '63ac766fdc8cedcc20786cb76593bdb7f6051665e756a07ef6d5cf9",\n    ),\n}\nACTIVE_SEMGREP = (\n '
        '   "semgrep-1.185.0+flitzzip.security1-cp310.cp311.cp312.cp313.cp314."\n    "py310.py311'
        '.py312.py313.py314-none-manylinux_2_34_x86_64.whl",\n    286679378,\n    "1fc1b677d03d3c1'
        '4d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab",\n)\nSHA = re.compile(r"[0-9a-f]{64}")'
        '\nNAME = re.compile(r"[a-z0-9]+(?:-[a-z0-9]+)*")\nVERSION = re.compile(r"[A-Za-z0-9][A-Za'
        '-z0-9.+_]{0,127}")\nWHEEL = re.compile(\n    r"([a-z0-9]+(?:_[a-z0-9]+)*)-([A-Za-z0-9][A-'
        'Za-z0-9.+_]{0,127})-"\n    r"(?:[0-9][A-Za-z0-9_]*-)?([A-Za-z0-9_.]+)-([A-Za-z0-9_.]+)-('
        '[A-Za-z0-9_.]+)\\.whl"\n)\nCAP = 1024**3\n\n\nclass Hold(ValueError):\n    """Finite private-p'
        'lan refusal, never a body or path."""\n\n\ndef need(ok, reason):\n    if not ok:\n        ra'
        "ise Hold(reason)\n\n\ndef pin(raw):\n    return len(raw), hashlib.sha256(raw).hexdigest()\n\n"
        '\ndef lock(raw, expected):\n    need(type(raw) is bytes and pin(raw) == expected, "LOCK_P'
        'IN")\n    need(raw.isascii() and raw.endswith(b"\\n"), "LOCK_ENCODING")\n    lines = raw.d'
        'ecode("ascii").splitlines()\n    need(lines[:3] == ["--index-url https://pypi.org/simple'
        '", "--only-binary :all:", ""], "LOCK_HEADER")\n    rows = {}\n    i = 3\n    while i < len'
        '(lines):\n        line = lines[i]\n        need(line.endswith(" \\\\") and line.count("==")'
        ' == 1, "LOCK_PACKAGE")\n        name, version = line[:-2].split("==")\n        need(NAME.'
        'fullmatch(name) and VERSION.fullmatch(version) and name not in rows, "LOCK_PACKAGE")\n  '
        "      i += 1\n        hashes = []\n        while i < len(lines):\n            line = lines"
        '[i]\n            cont = line.endswith(" \\\\")\n            value = (line[:-2] if cont else'
        ' line).removeprefix("    --hash=sha256:")\n            need(line.startswith("    --hash='
        'sha256:") and SHA.fullmatch(value), "LOCK_HASH")\n            hashes.append(value)\n     '
        "       i += 1\n            if not cont:\n                break\n        need(hashes and no"
        't cont and hashes == sorted(set(hashes)), "LOCK_HASH_ROSTER")\n        rows[name] = (ver'
        'sion, tuple(hashes))\n    need(len(rows) == 67 and list(rows) == sorted(rows), "LOCK_ROS'
        'TER")\n    return rows\n\n\n@dataclass(frozen=True)\nclass HeldWheel:\n    filename: str\n    '
        "extent: int\n    sha256: str\n\n\ndef wheel_roster(wheels, rows, lane):\n    need(type(wheel"
        's) is tuple and len(wheels) == 67, "WHEEL_ROSTER")\n    selected = {}\n    extent = 0\n   '
        " for wheel in wheels:\n        need(type(wheel) is HeldWheel and type(wheel.filename) is"
        ' str and len(wheel.filename) <= 256, "WHEEL_ROLE")\n        match = WHEEL.fullmatch(whee'
        'l.filename)\n        need(match is not None, "WHEEL_NAME")\n        name, version = match'
        '.group(1).replace("_", "-"), match.group(2)\n        need(name in rows and name not in s'
        'elected and rows[name][0] == version, "WHEEL_ROLE")\n        need(\n            type(whee'
        "l.extent) is int and 0 < wheel.extent <= CAP\n            and type(wheel.sha256) is str "
        "and SHA.fullmatch(wheel.sha256)\n            and wheel.sha256 in rows[name][1],\n        "
        '    "WHEEL_PIN",\n        )\n        extent += wheel.extent\n        need(extent <= CAP, "'
        'WHEEL_EXTENT")\n        if lane == "CANDIDATE" and name in CHANGED:\n            need((wh'
        'eel.filename, wheel.extent, wheel.sha256) == CHANGED[name][2:], "CANDIDATE_WHEEL")\n    '
        '    if lane == "BASE" and name == "semgrep":\n            need((wheel.filename, wheel.ex'
        'tent, wheel.sha256) == ACTIVE_SEMGREP, "BASE_WHEEL")\n        selected[name] = wheel\n   '
        ' need(set(selected) == set(rows), "WHEEL_ROSTER")\n    return selected\n\n\ndef offline_loc'
        'k(rows, wheels):\n    records = [\n        f"{name}=={version} --hash=sha256:{wheels[name'
        '].sha256}"\n        for name, (version, _) in rows.items()\n    ]\n    return ("--no-index'
        '\\n--only-binary :all:\\n\\n" + "\\n".join(records) + "\\n").encode("ascii")\n\n\ndef plan(base'
        ", candidate, base_wheels, candidate_wheels):\n    before, after = lock(base, PLAN_PINS[0"
        ']), lock(candidate, PLAN_PINS[1])\n    need(set(before) == set(after), "LOCK_RELATION")\n'
        '    need({name for name in before if before[name] != after[name]} == set(CHANGED), "LOC'
        'K_RELATION")\n    for name, (old, new, _, _, digest) in CHANGED.items():\n        need(be'
        'fore[name][0] == old and after[name] == (new, (digest,)), "LOCK_RELATION")\n    old_whee'
        'ls = wheel_roster(base_wheels, before, "BASE")\n    new_wheels = wheel_roster(candidate_'
        'wheels, after, "CANDIDATE")\n    need(\n        all(old_wheels[name] == new_wheels[name] '
        'for name in before if name not in CHANGED),\n        "UNCHANGED_WHEEL",\n    )\n    return'
        " offline_lock(before, old_wheels), offline_lock(after, new_wheels)\n",
    ),
    (
        "flitz_semgrep_private_wheel_selection",
        8418,
        "77c4acac926dc551ddbb02c2aaefb940975c55d8c8056f209bb7a7c2af8d5ee4",
        '"""Closed PyPI metadata-to-one-wheel selection for private runtime preparation.\n\nNo HTT'
        'P, disk access, installer, wheel body, or runtime authority.\n"""\n\nimport hashlib\nimport'
        " itertools\nimport json\nimport math\nimport re\nfrom dataclasses import dataclass\nfrom url"
        "lib.parse import quote\n\nfrom flitz_semgrep_private_wheel_mirror import ACTIVE_SEMGREP, "
        "CAP, CHANGED, PLAN_PINS, SHA, WHEEL, Hold, lock, need\nfrom semgrep_private_registry_rep"
        "lay import Refusal, constant, depth, unique\n\nMAX_META = 8 * 1024**2\nMAX_META_TOTAL = 12"
        "8 * 1024**2\nMAX_NODES = 250_000\nMAX_FILES = 512\nMAX_TAGS = 2048\nMAX_WHEEL = 256 * 1024*"
        '*2\nMETA_BASE = "https://pypi.org/pypi/"\nFILE_BASE = "https://files.pythonhosted.org/pac'
        'kages/"\nNAME_FORM = re.compile(r"[A-Za-z0-9]+(?:[._-]+[A-Za-z0-9]+)*")\nTAG = re.compile'
        '(r"[a-z0-9_]{1,128}")\nNEW_URLS = {\n    "bracex": (\n        "https://files.pythonhosted.'
        'org/packages/e4/4b/"\n        "b322c5385edcae83de32f8a00cbf573c4d01f300cd45d05f9372fd0da'
        '86a/bracex-3.4-py3-none-any.whl"\n    ),\n    "wcmatch": (\n        "https://files.pythonh'
        'osted.org/packages/53/7c/"\n        "f87a69260483dc5a871cc95fbd2f07feb0e65ece3901d2daf2c'
        '9a88e882c/wcmatch-13.0.2-py3-none-any.whl"\n    ),\n}\n\n\ndef canonical_name(value):\n    ne'
        'ed(type(value) is str and value.isascii() and NAME_FORM.fullmatch(value), "META_PROJECT'
        '")\n    return re.sub(r"[._-]+", "-", value).lower()\n\n\ndef tag_order(tags):\n    need(typ'
        'e(tags) is tuple and 0 < len(tags) <= MAX_TAGS, "TAG_ROSTER")\n    rank = {}\n    for i, '
        "tag in enumerate(tags):\n        need(\n            type(tag) is tuple and len(tag) == 3 "
        'and all(type(part) is str and TAG.fullmatch(part) for part in tag),\n            "TAG_RO'
        'STER",\n        )\n        need(tag not in rank, "TAG_ROSTER")\n        rank[tag] = i\n    '
        'need(\n        ("cp314", "cp314", "manylinux_2_34_x86_64") in rank and ("py3", "none", "'
        'any") in rank,\n        "TAG_HOST",\n    )\n    return rank\n\n\ndef metadata(raw):\n    need('
        'type(raw) is bytes and 0 < len(raw) <= MAX_META, "META_EXTENT")\n    try:\n        depth('
        'raw)\n        value = json.loads(raw.decode("utf-8"), object_pairs_hook=unique, parse_co'
        "nstant=constant)\n    except (Refusal, UnicodeError, ValueError, RecursionError):\n      "
        '  raise Hold("META_JSON") from None\n    pending = [value]\n    count = 0\n    while pendi'
        'ng:\n        row = pending.pop()\n        count += 1\n        need(count <= MAX_NODES, "ME'
        'TA_NODES")\n        if type(row) is list or type(row) is dict:\n            need(count + '
        'len(pending) + len(row) <= MAX_NODES, "META_NODES")\n            pending.extend(row if t'
        "ype(row) is list else row.values())\n        elif type(row) is float:\n            need(m"
        'ath.isfinite(row), "META_JSON")\n    return value\n\n\ndef file_url(url, filename):\n    nee'
        "d(type(url) is str and url.isascii() and len(url) <= 1024 and url.startswith(FILE_BASE)"
        ', "META_URL")\n    suffix = url[len(FILE_BASE):]\n    pieces = suffix.split("/")\n    need'
        '(\n        len(pieces) == 4\n        and all(\n            re.fullmatch(r"[a-f0-9]{" + str'
        '(length) + "}", item)\n            for item, length in zip(pieces[:3], (2, 2, 60), stric'
        't=True)\n        )\n        and pieces[3] == quote(filename, safe=""),\n        "META_URL"'
        ",\n    )\n    return url\n\n\ndef wheel_tag_rank(match, rank):\n    parts = tuple(group.split"
        '(".") for group in match.groups()[2:])\n    need(\n        all(\n            len(group) <='
        " 64 and len(group) == len(set(group)) and all(TAG.fullmatch(tag) for tag in group)\n    "
        "        for group in parts\n        )\n        and math.prod(map(len, parts)) <= 512,\n   "
        '     "META_TAGS",\n    )\n    matches = [rank[tag] for tag in itertools.product(*parts) i'
        "f tag in rank]\n    return min(matches) if matches else None\n\n\n@dataclass(frozen=True)\nc"
        "lass Choice:\n    name: str\n    version: str\n    filename: str\n    extent: int\n    sha25"
        "6: str\n    url: str\n    metadata_sha256: str\n\n\ndef select(raw, name, locked, rank):\n   "
        " version, hashes = locked\n    doc = metadata(raw)\n    need(type(doc) is dict and type(d"
        'oc.get("info")) is dict and type(doc.get("urls")) is list, "META_SHAPE")\n    info, urls'
        ' = doc["info"], doc["urls"]\n    need(canonical_name(info.get("name")) == name and info.'
        'get("version") == version, "META_PROJECT")\n    need(0 < len(urls) <= MAX_FILES, "META_F'
        'ILES")\n    choices = []\n    known = set()\n    for row in urls:\n        need(type(row) i'
        's dict and type(row.get("filename")) is str and row["filename"] not in known, "META_FIL'
        'E")\n        filename = row["filename"]\n        known.add(filename)\n        if row.get("'
        'packagetype") != "bdist_wheel":\n            continue\n        digests = row.get("digests'
        '")\n        need(\n            type(digests) is dict and type(digests.get("sha256")) is s'
        'tr and SHA.fullmatch(digests["sha256"]),\n            "META_DIGEST",\n        )\n        i'
        'f digests["sha256"] not in hashes:\n            continue\n        need(type(row.get("yank'
        'ed")) is bool, "META_YANK")\n        if row["yanked"]:\n            continue\n        matc'
        "h = WHEEL.fullmatch(filename)\n        need(match is not None and canonical_name(match.g"
        'roup(1)) == name and match.group(2) == version, "META_WHEEL")\n        priority = wheel_'
        "tag_rank(match, rank)\n        if priority is None:\n            continue\n        size = "
        'row.get("size")\n        need(type(size) is int and 0 < size <= MAX_WHEEL, "META_EXTENT"'
        ')\n        url = file_url(row.get("url"), filename)\n        choice = Choice(name, versio'
        'n, filename, size, digests["sha256"], url, hashlib.sha256(raw).hexdigest())\n        cho'
        'ices.append((priority, choice))\n    need(choices, "META_NO_LOCKED_WHEEL")\n    choices.s'
        "ort(key=lambda row: row[0])\n    need(len(choices) == 1 or choices[0][0] != choices[1][0"
        '], "META_TAG_TIE")\n    return choices[0][1]\n\n\nclass Selection:\n    """Each fixed base d'
        'istribution exactly once; no fallback/successor on refusal."""\n\n    def __init__(self, '
        "base_raw, candidate_raw, tags):\n        self.base = lock(base_raw, PLAN_PINS[0])\n      "
        "  self.candidate = lock(candidate_raw, PLAN_PINS[1])\n        need(set(self.base) == set"
        '(self.candidate), "META_ROSTER")\n        need({name for name in self.base if self.base['
        'name] != self.candidate[name]} == set(CHANGED), "META_ROSTER")\n        self.rank = tag_'
        'order(tags)\n        self.names = tuple(name for name in self.base if name != "semgrep")'
        "\n        self.choices = []\n        self.total = 0\n        self.failed = False\n        s"
        "elf.finished = False\n\n    def next_url(self):\n        if self.failed or self.finished o"
        "r len(self.choices) >= len(self.names):\n            self.failed = True\n            rais"
        'e Hold("META_SEQUENCE")\n        name = self.names[len(self.choices)]\n        return MET'
        'A_BASE + name + "/" + self.base[name][0] + "/json"\n\n    def admit(self, url, raw):\n    '
        '    try:\n            need(url == self.next_url(), "META_SEQUENCE")\n            need(typ'
        'e(raw) is bytes and self.total + len(raw) <= MAX_META_TOTAL, "META_TOTAL")\n            '
        "name = self.names[len(self.choices)]\n            choice = select(raw, name, self.base[n"
        "ame], self.rank)\n            self.total += len(raw)\n            self.choices.append(cho"
        "ice)\n        except Exception:\n            self.failed = True\n            raise\n\n    de"
        "f finish(self):\n        try:\n            need(not self.failed and not self.finished and"
        ' len(self.choices) == len(self.names) == 66, "META_SEQUENCE")\n            self.finished'
        ' = True\n            old = {row.name: row for row in self.choices}\n            old["semg'
        'rep"] = Choice("semgrep", self.base["semgrep"][0], *ACTIVE_SEMGREP, "", "")\n           '
        " new = dict(old)\n            for name, (_, version, filename, size, digest) in CHANGED."
        'items():\n                url = NEW_URLS.get(name, "")\n                if url:\n         '
        "           file_url(url, filename)\n                new[name] = Choice(name, version, fi"
        'lename, size, digest, url, "")\n            for role in (*old.values(), *new.values()):\n'
        "                match = WHEEL.fullmatch(role.filename)\n                need(match is no"
        't None and wheel_tag_rank(match, self.rank) is not None, "META_TAG_HOST")\n            n'
        'eed(sum(row.extent for row in old.values()) <= CAP, "META_TOTAL")\n            need(sum('
        'row.extent for row in new.values()) <= CAP, "META_TOTAL")\n            need(\n           '
        "     len(old) == len(new) == 67 and all(old[name] == new[name] for name in old if name "
        'not in CHANGED),\n                "META_ROSTER",\n            )\n            return tuple('
        "old[name] for name in self.base), tuple(new[name] for name in self.candidate)\n        e"
        "xcept Exception:\n            self.failed = True\n            raise\n",
    ),
    (
        "flitz_semgrep_private_pypi_transport",
        11489,
        "a407ef98d1c04184f1eab03f69be5f334da6cdbc6afd9c680803f72dbb2f5055",
        '"""Closed direct HTTPS byte transfer for the private PyPI wheel mirror.\n\nNo generic cal'
        "ler URL or proxy, no redirect, auth, retries, or supplier load.\nThe stock CPython3.14.8"
        ' TLS, tag and external watchdog admission is separate.\n"""\n\nimport hashlib\nimport http.'
        "client\nimport re\nimport ssl\nimport time\nfrom dataclasses import dataclass\n\nfrom flitz_s"
        "emgrep_private_wheel_selection import Choice, MAX_META, MAX_WHEEL, Selection, file_url\n"
        '\nHOST_META = "pypi.org"\nHOST_WHEEL = "files.pythonhosted.org"\nMETA_PREFIX = "https://py'
        'pi.org"\nWHEEL_PREFIX = "https://files.pythonhosted.org"\nPATH_META = re.compile(r"/pypi/'
        '[a-z0-9]+(?:-[a-z0-9]+)*/[A-Za-z0-9][A-Za-z0-9.+_]{0,127}/json")\nCTYPE_META = re.compil'
        "e(\n    r'application/json(?:[ \\t]*;[ \\t]*charset[ \\t]*=[ \\t]*(?:utf-8|\"utf-8\"))?', re.A"
        'SCII | re.I\n)\nCTYPE_WHEEL = frozenset({"application/octet-stream", "binary/octet-stream'
        '", "application/zip"})\nLENGTH = re.compile(r"[1-9][0-9]{0,8}")\nSHA = re.compile(r"[a-f0'
        '-9]{64}")\nMAX_CA = 4 * 1024**2\nCHUNK = 65536\nREASONS = frozenset({\n    "WALL", "RESPONS'
        'E_OWNERSHIP", "HTTP_STATUS", "HTTP_REDIRECT", "HTTP_CLIENT", "HTTP_SERVER",\n    "HEADER'
        'S", "HEADER_CAP", "HEADER_DUPLICATE", "CONTENT_TYPE", "CONTENT_ENCODING", "FRAMING",\n  '
        '  "BODY_CAP", "BODY_EXTENT", "BODY_READ", "BODY_PIN",\n})\n\n\nclass TransportHold(ValueErr'
        'or):\n    """Finite private transport label and local close evidence only."""\n\n    def _'
        "_init__(self, reason, known_local_close=False):\n        super().__init__(reason)\n      "
        "  self.reason = reason\n        self.known_local_close = known_local_close\n\n\ndef need(ok"
        ", reason):\n    if not ok:\n        raise TransportHold(reason)\n\n\n@dataclass(frozen=True)"
        "\nclass Transfer:\n    extent: int\n    sha256: str\n    framing: str\n    known_local_close"
        ": bool\n\n\ndef framing(headers, lane, max_body):\n    need(type(headers) is list and len(h"
        'eaders) <= 128, "HEADERS")\n    selected = {}\n    total = 0\n    for row in headers:\n    '
        '    need(type(row) is tuple and len(row) == 2, "HEADERS")\n        name, value = row\n   '
        '     need(\n            type(name) is str and type(value) is str and "\\r" not in name + '
        'value and "\\n" not in name + value,\n            "HEADERS",\n        )\n        total += l'
        'en(name) + len(value)\n        need(total <= 65536, "HEADER_CAP")\n        lower = name.l'
        'ower()\n        if lower in ("content-type", "content-length", "transfer-encoding", "con'
        'tent-encoding"):\n            need(lower not in selected, "HEADER_DUPLICATE")\n          '
        '  selected[lower] = value.strip(" \\t")\n    ctype = selected.get("content-type", "")\n   '
        ' need(\n        bool(CTYPE_META.fullmatch(ctype)) if lane == "META" else ctype.lower() i'
        'n CTYPE_WHEEL,\n        "CONTENT_TYPE",\n    )\n    need(selected.get("content-encoding", '
        '"identity").lower() == "identity", "CONTENT_ENCODING")\n    length = selected.get("conte'
        'nt-length")\n    transfer = selected.get("transfer-encoding")\n    if length is not None:'
        '\n        need(transfer is None and LENGTH.fullmatch(length), "FRAMING")\n        extent '
        '= int(length)\n        need(0 < extent <= max_body, "BODY_CAP")\n        return "CONTENT_'
        'LENGTH", extent\n    need(transfer is not None and transfer.lower() == "chunked", "FRAMI'
        'NG")\n    return "CHUNKED", None\n\n\ndef role(lane, url, expected):\n    if lane == "META":'
        '\n        need(type(url) is str and url.startswith(META_PREFIX) and expected is None, "R'
        'OLE")\n        path = url[len(META_PREFIX):]\n        need(PATH_META.fullmatch(path), "RO'
        'LE")\n        return HOST_META, path, MAX_META, "application/json", 45.0\n    need(lane ='
        '= "WHEEL" and type(expected) is Choice and url == expected.url and bool(url), "ROLE")\n '
        "   try:\n        file_url(url, expected.filename)\n    except ValueError:\n        raise T"
        'ransportHold("ROLE") from None\n    need(\n        type(expected.extent) is int and 0 < e'
        "xpected.extent <= MAX_WHEEL\n        and type(expected.sha256) is str and SHA.fullmatch("
        'expected.sha256),\n        "ROLE",\n    )\n    return HOST_WHEEL, url[len(WHEEL_PREFIX):],'
        ' expected.extent, "application/octet-stream", 180.0\n\n\ndef _transfer_one(lane, url, expe'
        "cted, factory, now, sink, wall):\n    host, path, max_body, accept, interval = role(lane"
        ", url, expected)\n    conn = None\n    response = None\n    admitted = False\n    detached "
        "= False\n    known = False\n    failed = None\n    result = None\n    try:\n        deadline"
        ' = min(now() + interval, wall)\n        need(now() < deadline, "WALL")\n        conn = fa'
        'ctory(host)\n        conn.request(\n            "GET",\n            path,\n            head'
        'ers={\n                "Accept": accept,\n                "Accept-Encoding": "identity",\n'
        '                "Connection": "close",\n                "User-Agent": "Flitz-private-whe'
        'el-qualification/1",\n            },\n        )\n        response = conn.getresponse()\n   '
        '     need(type(response.will_close) is bool, "RESPONSE_OWNERSHIP")\n        detached = r'
        "esponse.will_close\n        admitted = True\n        status = response.status\n        nee"
        'd(type(status) is int, "HTTP_STATUS")\n        if status != 200:\n            if 300 <= s'
        'tatus <= 399:\n                raise TransportHold("HTTP_REDIRECT")\n            if 400 <'
        '= status <= 499:\n                raise TransportHold("HTTP_CLIENT")\n            if 500 '
        '<= status <= 599:\n                raise TransportHold("HTTP_SERVER")\n            raise '
        'TransportHold("HTTP_STATUS")\n        kind, length = framing(response.getheaders(), lane'
        ', max_body)\n        need(type(response.chunked) is bool, "FRAMING")\n        need(\n     '
        '       (kind == "CHUNKED" and response.chunked and response.length is None)\n           '
        ' or (\n                kind == "CONTENT_LENGTH" and not response.chunked\n               '
        " and type(response.length) is int and response.length == length\n            ),\n        "
        '    "FRAMING",\n        )\n        if lane == "WHEEL" and length is not None:\n           '
        ' need(length == expected.extent, "BODY_EXTENT")\n        total = 0\n        digest = hash'
        'lib.sha256()\n        while True:\n            need(now() < deadline, "WALL")\n           '
        ' ask = min(CHUNK, max_body + 1 - total)\n            need(ask > 0, "BODY_CAP")\n         '
        '   data = response.read1(ask)\n            need(now() < deadline, "WALL")\n            ne'
        'ed(type(data) is bytes and len(data) <= ask, "BODY_READ")\n            if not data:\n    '
        "            break\n            total += len(data)\n            need(total <= max_body and"
        ' (length is None or total <= length), "BODY_CAP")\n            digest.update(data)\n     '
        "       sink(data)\n        need(\n            now() < deadline and total > 0 and (length "
        'is None or total == length)\n            and response.isclosed() is True,\n            "B'
        'ODY_EXTENT",\n        )\n        actual = digest.hexdigest()\n        if lane == "WHEEL":\n'
        '            need((total, actual) == (expected.extent, expected.sha256), "BODY_PIN")\n   '
        "     result = (total, actual, kind)\n    except TransportHold as exc:\n        failed = e"
        'xc.reason if exc.reason in REASONS else "UNEXPECTED"\n    except ssl.SSLError:\n        f'
        'ailed = "TLS"\n    except TimeoutError:\n        failed = "TIMEOUT"\n    except http.clien'
        't.HTTPException:\n        failed = "HTTP"\n    except OSError:\n        failed = "IO"\n    '
        'except Exception:\n        failed = "UNEXPECTED"\n    finally:\n        if conn is not Non'
        "e:\n            try:\n                # CPython3.14.8 getresponse detaches will_close res"
        "ponses.\n                # Otherwise HTTPConnection.close owns response.close.\n         "
        "       if admitted and detached:\n                    response.close()\n                e"
        "lse:\n                    conn.close()\n                known = (\n                    adm"
        "itted and conn.sock is None and response.closed is True and response.isclosed() is True"
        "\n                )\n            except Exception:\n                known = False\n        "
        '        failed = "CLOSE"\n    if failed is not None:\n        raise TransportHold(failed,'
        ' known) from None\n    if not known or result is None:\n        raise TransportHold("CLOS'
        'E") from None\n    return Transfer(*result, known)\n\n\nclass Transport:\n    """Actual fixe'
        'd direct stock TLS transport, external watchdog must own lifetime."""\n\n    def __init__'
        "(self, ca, extent, digest, selection):\n        need(type(selection) is Selection and no"
        't selection.choices and not selection.failed, "SEQUENCE")\n        self.selection = sele'
        "ction\n        need(type(ca) is bytes and type(extent) is int and 0 < extent <= MAX_CA, "
        '"CA")\n        need(type(digest) is str and SHA.fullmatch(digest) and len(ca) == extent,'
        ' "CA")\n        need(hashlib.sha256(ca).hexdigest() == digest, "CA")\n        self.ca, se'
        "lf.extent, self.digest = ca, extent, digest\n        try:\n            self.context = ssl"
        ".SSLContext(ssl.PROTOCOL_TLS_CLIENT)\n            self.context.check_hostname = True\n   "
        "         self.context.verify_mode = ssl.CERT_REQUIRED\n            self.context.minimum_"
        "version = ssl.TLSVersion.TLSv1_2\n            self.context.load_verify_locations(cadata="
        'ca.decode("ascii", errors="strict"))\n        except Exception:\n            raise Transp'
        'ortHold("TLS_CONTEXT") from None\n        self.meta = 0\n        self.wheels = 0\n        '
        'self.phase = "META"\n        self.failed = False\n        self.wall = time.monotonic() + '
        "600.0\n\n    def _factory(self, host):\n        return http.client.HTTPSConnection(host, 4"
        "43, timeout=8, context=self.context)\n\n    def _repeat(self):\n        need(len(self.ca) "
        '== self.extent and hashlib.sha256(self.ca).hexdigest() == self.digest, "CA_REPEAT")\n\n  '
        "  def get_metadata(self):\n        selection = self.selection\n        try:\n            n"
        'eed(not self.failed and self.phase == "META" and self.meta < 66, "SEQUENCE")\n          '
        '  need(len(selection.choices) == self.meta, "SEQUENCE")\n            url = selection.nex'
        't_url()\n            body = bytearray()\n            receipt = _transfer_one("META", url,'
        " None, self._factory, time.monotonic, body.extend, self.wall)\n            need(len(body"
        ') == receipt.extent and hashlib.sha256(body).hexdigest() == receipt.sha256, "BODY_REPEA'
        'T")\n            self._repeat()\n            selection.admit(url, bytes(body))\n          '
        "  self.meta += 1\n        except Exception:\n            self.failed = True\n            r"
        "aise\n\n    def wheel_plan(self):\n        selection = self.selection\n        try:\n       "
        '     need(not self.failed and self.phase == "META" and self.meta == 66, "SEQUENCE")\n   '
        "         before, after = selection.finish()\n            choices = tuple(row for row in "
        'before if row.url) + tuple(\n                row for row in after if row.name in ("brace'
        'x", "wcmatch")\n            )\n            need(len(choices) == 68 and len({row.filename '
        'for row in choices}) == 68, "WHEEL_ROSTER")\n            self.plan = choices\n           '
        ' self.phase = "WHEEL"\n            self.wall = time.monotonic() + 900.0\n            retu'
        "rn before, after\n        except Exception:\n            self.failed = True\n            r"
        "aise\n\n    def get_wheel(self, choice, sink):\n        try:\n            need(not self.fai"
        'led and self.phase == "WHEEL" and self.wheels < len(self.plan), "SEQUENCE")\n           '
        ' need(type(choice) is Choice and choice == self.plan[self.wheels], "SEQUENCE")\n        '
        '    receipt = _transfer_one("WHEEL", choice.url, choice, self._factory, time.monotonic,'
        " sink, self.wall)\n            self._repeat()\n            self.wheels += 1\n            r"
        "eturn receipt\n        except Exception:\n            self.failed = True\n            rais"
        "e\n\n    def finish(self):\n        try:\n            need(not self.failed and self.phase ="
        '= "WHEEL" and self.wheels == 68, "SEQUENCE")\n            self._repeat()\n            sel'
        'f.phase = "DONE"\n        except Exception:\n            self.failed = True\n            r'
        "aise\n",
    ),
    (
        "flitz_semgrep_private_metadata_replay",
        5522,
        "b8f84f483262f8cae84fea7f38d9d796b9949765c296c8b9ae828fd310b8826e",
        '"""Replay the exact completed public wheel metadata relation without more metadata GETs'
        ".\n\nOnly the previously observed, immutable 66-row receipt is admitted. No I/O,\nnetwork,"
        ' installer, supplier code, publication, or runtime authority.\n"""\n\nimport hashlib\nimpor'
        "t json\nfrom dataclasses import dataclass\nfrom urllib.parse import quote\n\nfrom flitz_sem"
        "grep_private_wheel_mirror import (\n    ACTIVE_SEMGREP, CHANGED, PLAN_PINS, SHA, WHEEL, "
        "HeldWheel, lock, need, pin, plan,\n)\nfrom flitz_semgrep_private_wheel_selection import ("
        "\n    Choice, FILE_BASE, MAX_WHEEL, NEW_URLS, file_url, tag_order, wheel_tag_rank,\n)\nfro"
        'm semgrep_private_registry_replay import constant, depth, unique\n\nROW_PIN = (17091, "e2'
        'b11c922e150970e727e5b144f559439cd5bc25edaff70422aa4c791f8ad44b")\nTAG_PIN = (1350, "19e4'
        '4acea427165acc733d9000e86d3e6ad7ab377cfb165dd3fdc2b7caad53af")\nTOTALS = (302258738, 302'
        "317253, 15654236, 589050179)\nPUBLIC_COUNT = 68\n\n\n@dataclass(frozen=True)\nclass Replay:\n"
        "    public: tuple\n    held_semgrep: tuple\n    base: tuple\n    candidate: tuple\n    offl"
        "ine_base: bytes\n    offline_candidate: bytes\n\n\ndef canonical(value):\n    return json.du"
        'mps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\\n"\n\n\ndef _row'
        's(raw):\n    need(type(raw) is bytes and pin(raw) == ROW_PIN, "REPLAY_RECEIPT_PIN")\n    '
        'depth(raw)\n    rows = json.loads(raw.decode("ascii"), object_pairs_hook=unique, parse_c'
        "onstant=constant)\n    need(type(rows) is list and len(rows) == 66 and canonical(rows) ="
        '= raw, "REPLAY_RECEIPT_SHAPE")\n    return rows\n\n\ndef _role(row, index, name, locked, ra'
        "nk):\n    need(type(row) is list and len(row) == 6 and type(row[0]) is int and row[0] =="
        ' index, "REPLAY_ROW")\n    _, filename, extent, digest, code, metadata = row\n    need(\n '
        "       type(filename) is str and filename.isascii() and len(filename) <= 256\n        an"
        "d type(extent) is int and 0 < extent <= MAX_WHEEL\n        and all(type(value) is str an"
        'd SHA.fullmatch(value) for value in (digest, code, metadata)),\n        "REPLAY_ROW",\n  '
        "  )\n    match = WHEEL.fullmatch(filename)\n    need(\n        match is not None and match"
        '.group(1).replace("_", "-") == name\n        and match.group(2) == locked[0] and digest '
        'in locked[1]\n        and wheel_tag_rank(match, rank) is not None,\n        "REPLAY_ROLE"'
        ",\n    )\n    # The receipt's path code is the concatenation of the exact 2/2/60\n    # pu"
        'blisher path segments, not a salted or opaque hash of a URL.\n    url = FILE_BASE + "/".'
        'join((code[:2], code[2:4], code[4:], quote(filename, safe="")))\n    return Choice(name,'
        " locked[0], filename, extent, digest, file_url(url, filename), metadata)\n\n\ndef replay(r"
        "aw, base_raw, candidate_raw, tags):\n    before, after = lock(base_raw, PLAN_PINS[0]), l"
        'ock(candidate_raw, PLAN_PINS[1])\n    need(set(before) == set(after), "REPLAY_LOCK")\n   '
        ' need({name for name in before if before[name] != after[name]} == set(CHANGED), "REPLAY'
        '_LOCK")\n    for name, (old, new, _, _, digest) in CHANGED.items():\n        need(before['
        'name][0] == old and after[name] == (new, (digest,)), "REPLAY_LOCK")\n\n    rank = tag_ord'
        "er(tags)\n    need((len(tags), hashlib.sha256(canonical(tags)).hexdigest()) == TAG_PIN, "
        '"REPLAY_TAG_PIN")\n    rows = _rows(raw)\n    names = tuple(name for name in before if na'
        'me != "semgrep")\n    old_roles = tuple(_role(row, i, name, before[name], rank)\n        '
        "              for i, (row, name) in enumerate(zip(rows, names, strict=True)))\n    need("
        "\n        len(old_roles) == 66 and all(len({row[column] for row in rows}) == 66 for colu"
        'mn in (1, 4, 5)),\n        "REPLAY_UNIQUE",\n    )\n    old = {role.name: role for role in'
        ' old_roles}\n    old["semgrep"] = Choice("semgrep", before["semgrep"][0], *ACTIVE_SEMGRE'
        'P, "", "")\n    new = dict(old)\n    for name, (_, version, filename, extent, digest) in '
        'CHANGED.items():\n        url = NEW_URLS.get(name, "")\n        if name == "semgrep":\n   '
        '         need(not url, "REPLAY_ROLE")\n        else:\n            need(type(url) is str a'
        'nd file_url(url, filename) == url, "REPLAY_ROLE")\n        new[name] = Choice(name, vers'
        'ion, filename, extent, digest, url, "")\n\n    need(len(old) == len(new) == 67 and all(ol'
        'd[n] == new[n] for n in before if n not in CHANGED),\n         "REPLAY_ROSTER")\n    for '
        "role in (*old.values(), *new.values()):\n        match = WHEEL.fullmatch(role.filename)\n"
        '        need(match is not None and wheel_tag_rank(match, rank) is not None, "REPLAY_ROL'
        'E")\n\n    base = tuple(old[name] for name in before)\n    candidate = tuple(new[name] for'
        ' name in after)\n    public = old_roles + tuple(new[name] for name in ("bracex", "wcmatc'
        'h"))\n    held_semgrep = (old["semgrep"], new["semgrep"])\n    complete = public + held_s'
        "emgrep\n    need(\n        len(public) == PUBLIC_COUNT and len(complete) == 70\n        an"
        "d len({role.filename for role in complete}) == len({role.sha256 for role in complete}) "
        "== 70\n        and len({role.url for role in public}) == PUBLIC_COUNT and all(role.url f"
        'or role in public)\n        and all(not role.url for role in held_semgrep),\n        "REP'
        'LAY_ROSTER",\n    )\n    need(\n        (sum(r.extent for r in base), sum(r.extent for r i'
        "n candidate),\n         sum(r.extent for r in public), sum(r.extent for r in complete)) "
        '== TOTALS,\n        "REPLAY_TOTALS",\n    )\n    old_wheels = tuple(HeldWheel(r.filename, '
        "r.extent, r.sha256) for r in base)\n    new_wheels = tuple(HeldWheel(r.filename, r.exten"
        "t, r.sha256) for r in candidate)\n    offline_base, offline_candidate = plan(base_raw, c"
        "andidate_raw, old_wheels, new_wheels)\n    return Replay(public, held_semgrep, base, can"
        "didate, offline_base, offline_candidate)\n",
    ),
    (
        "flitz_semgrep_private_wheel_body_direct",
        13232,
        "ba294d05cd46bf89f470c71173a7d948fb0d310902192695fbbe225cb9f485c2",
        '"""Fixed private public wheel body request: one vetted IPv4 connect, no alternate.\n\nNo '
        "independent network authority. Actual use requires exact stock/custody,\nexternal watchd"
        'og, held source and separate root authorization.\n"""\n\nimport hashlib\nimport http.client'
        "\nimport ipaddress\nimport socket\nimport ssl\nimport time\n\nfrom flitz_semgrep_private_meta"
        "data_replay import PUBLIC_COUNT, replay\nfrom flitz_semgrep_private_pypi_transport impor"
        "t HOST_WHEEL, WHEEL_PREFIX, Transfer, _transfer_one\nfrom flitz_semgrep_private_wheel_se"
        'lection import Choice, file_url\n\n\nclass GateHold(ValueError):\n    """Finite private aud'
        'it/custody refusal; never a host address or body."""\n\n\ndef need(ok):\n    if not ok:\n   '
        '     raise GateHold("WHEEL_DIRECT_SCOPE")\n\n\ndef ipv4_choice(rows):\n    need(type(rows) '
        "is list and 1 <= len(rows) <= 32)\n    result = []\n    for row in rows:\n        need(typ"
        "e(row) is tuple and len(row) == 5)\n        family, kind, proto, canonical, endpoint = r"
        "ow\n        need(\n            type(family) is socket.AddressFamily and family is socket."
        "AF_INET\n            and type(kind) is socket.SocketKind and kind is socket.SOCK_STREAM\n"
        "            and type(proto) is int and proto == socket.IPPROTO_TCP\n            and cano"
        'nical == "" and type(endpoint) is tuple and len(endpoint) == 2\n            and type(end'
        "point[0]) is str and type(endpoint[1]) is int and endpoint[1] == 443\n        )\n        "
        "try:\n            ip = ipaddress.IPv4Address(endpoint[0])\n        except ValueError:\n   "
        '         raise GateHold("WHEEL_DIRECT_SCOPE") from None\n        need(\n            str(i'
        "p) == endpoint[0] and ip.is_global and not ip.is_multicast and not ip.is_reserved\n     "
        "       and not ip.is_unspecified and not ip.is_loopback and not ip.is_link_local\n      "
        "      and not ip.is_private and endpoint not in result\n        )\n        result.append("
        "endpoint)\n    return result[0]\n\n\ndef request_bytes(choice):\n    need(type(choice) is Ch"
        "oice and type(choice.url) is str and choice.url.startswith(WHEEL_PREFIX))\n    try:\n    "
        "    need(file_url(choice.url, choice.filename) == choice.url)\n    except ValueError:\n  "
        '      raise GateHold("WHEEL_DIRECT_SCOPE") from None\n    path = choice.url[len(WHEEL_PR'
        'EFIX):]\n    need(path.startswith("/packages/") and len(path) <= 1024)\n    return (\n    '
        '    "GET " + path + " HTTP/1.1\\r\\n"\n        "Host: files.pythonhosted.org\\r\\n"\n        '
        '"Accept: application/octet-stream\\r\\n"\n        "Accept-Encoding: identity\\r\\n"\n        '
        '"Connection: close\\r\\n"\n        "User-Agent: Flitz-private-wheel-qualification/1\\r\\n\\r\\'
        'n"\n    ).encode("ascii")\n\n\nclass RequestScope:\n    """One direct stock HTTPS request; a'
        'll external authority remains parent-held."""\n\n    def __init__(self, plan):\n        ne'
        "ed(type(plan) is tuple and len(plan) == PUBLIC_COUNT and all(type(role) is Choice for r"
        "ole in plan))\n        self.plan = plan\n        self.active = False\n        self.failed "
        "= False\n        self.count = 0\n        self.known_close = True\n        self.request = N"
        "one\n        self.conn = None\n        self.context = None\n        self.endpoint = None\n "
        "       self.sockets = []\n        self.original_fd = -1\n        self.events = []\n\n    de"
        "f begin(self, choice):\n        try:\n            need(not self.active and not self.faile"
        "d and self.known_close and self.count < PUBLIC_COUNT)\n            need(type(choice) is "
        "Choice and choice == self.plan[self.count])\n            self.request = request_bytes(ch"
        "oice)\n            self.active = True\n            self.known_close = False\n            s"
        "elf.conn = self.context = self.endpoint = None\n            self.sockets = []\n          "
        "  self.original_fd = -1\n            self.events = []\n        except Exception:\n        "
        '    self.failed = True\n            raise\n\n    def event(self, event, args):\n        """'
        'Called only by the already-installed protected actor audit hook."""\n        try:\n      '
        '      need(self.active and not self.failed)\n            if event == "http.client.connec'
        't":\n                need(\n                    not self.events and len(args) == 3 and ar'
        "gs[0] is self.conn\n                    and type(self.conn) is http.client.HTTPSConnecti"
        "on and type(args[1]) is str and type(args[2]) is int\n                    and args[1:] ="
        "= (HOST_WHEEL, 443)\n                    and self.conn.host == HOST_WHEEL and self.conn."
        "port == 443\n                    and self.conn._tunnel_host is None and self.conn.source"
        '_address is None\n                )\n                step = "HTTP"\n            elif event'
        ' == "socket.getaddrinfo":\n                need(\n                    self.events == ["HT'
        'TP"] and len(args) == 5\n                    and type(args[0]) is str and all(type(value'
        ") is int for value in args[1:])\n                    and args == (HOST_WHEEL, 443, socke"
        "t.AF_INET, socket.SOCK_STREAM, socket.IPPROTO_TCP)\n                )\n                st"
        'ep = "DNS"\n            elif event == "socket.__new__":\n                need(\n          '
        "          len(args) == 4 and type(args[1]) is int and type(args[2]) is int and type(arg"
        "s[3]) is int\n                    and args[1:] == (socket.AF_INET, socket.SOCK_STREAM, s"
        'ocket.IPPROTO_TCP)\n                )\n                if self.events == ["HTTP", "DNS"]:'
        "\n                    need(type(args[0]) is socket.socket and self.endpoint is not None "
        "and not self.sockets)\n                    self.sockets.append(args[0])\n                "
        '    step = "TCP"\n                else:\n                    need(\n                      '
        '  self.events == ["HTTP", "DNS", "TCP", "CONNECT"] and len(self.sockets) == 1\n         '
        "               and type(args[0]) is ssl.SSLSocket and self.original_fd >= 0\n           "
        "         )\n                    self.sockets.append(args[0])\n                    step = "
        '"TLS"\n            elif event == "socket.connect":\n                need(\n               '
        '     self.events == ["HTTP", "DNS", "TCP"] and len(args) == 2\n                    and l'
        "en(self.sockets) == 1 and args[0] is self.sockets[0] and type(args[1]) is tuple\n       "
        "             and args[1] == self.endpoint\n                    and self.original_fd >= 0"
        '\n                )\n                step = "CONNECT"\n            elif event == "http.cli'
        'ent.send":\n                need(\n                    self.events == ["HTTP", "DNS", "TC'
        'P", "CONNECT", "TLS"] and len(args) == 2\n                    and args[0] is self.conn a'
        "nd type(args[1]) is bytes and args[1] == self.request\n                    and len(self."
        "sockets) == 2 and self.sockets[0].fileno() == -1\n                    and self.conn.sock"
        " is self.sockets[1] and self.sockets[1].fileno() == self.original_fd\n                  "
        "  and self.sockets[1].context is self.context and self.sockets[1].server_hostname == HO"
        'ST_WHEEL\n                    and self.sockets[1].version() in ("TLSv1.2", "TLSv1.3")\n  '
        "                  and self.sockets[1].getpeername() == self.endpoint\n                )\n"
        '                step = "SEND"\n            else:\n                raise GateHold("WHEEL_D'
        'IRECT_SCOPE")\n            self.events.append(step)\n        except Exception:\n          '
        '  self.failed = True\n            raise GateHold("WHEEL_DIRECT_SCOPE") from None\n\n    de'
        'f connector(self, address, timeout, source_address):\n        """Exact HTTPConnection._c'
        'reate_connection replacement; no address loop."""\n        sock = None\n        try:\n    '
        '        need(\n                self.active and not self.failed and self.events == ["HTTP'
        '"]\n                and address == (HOST_WHEEL, 443) and type(timeout) in (int, float) a'
        "nd timeout == 8\n                and source_address is None and self.endpoint is None\n  "
        "          )\n            addresses = socket.getaddrinfo(HOST_WHEEL, 443, socket.AF_INET,"
        ' socket.SOCK_STREAM, socket.IPPROTO_TCP)\n            need(self.events == ["HTTP", "DNS"'
        "])\n            self.endpoint = ipv4_choice(addresses)\n            sock = socket.socket("
        "socket.AF_INET, socket.SOCK_STREAM, socket.IPPROTO_TCP)\n            need(self.events =="
        ' ["HTTP", "DNS", "TCP"] and self.sockets == [sock])\n            self.original_fd = sock'
        ".fileno()\n            need(type(self.original_fd) is int and self.original_fd >= 0 and "
        "not sock.get_inheritable())\n            sock.settimeout(8)\n            need(sock.gettim"
        "eout() == 8.0)\n            sock.connect(self.endpoint)\n            need(self.events == "
        '["HTTP", "DNS", "TCP", "CONNECT"] and sock.getpeername() == self.endpoint)\n            '
        "return sock\n        except Exception:\n            self.failed = True\n            if soc"
        "k is not None:\n                try:\n                    sock.close()\n                  "
        "  need(sock.fileno() == -1)\n                except Exception:\n                    self."
        'known_close = False\n            raise GateHold("WHEEL_DIRECT_SCOPE") from None\n\n    def'
        " factory(self, host, context):\n        try:\n            need(self.active and not self.f"
        "ailed and host == HOST_WHEEL and self.conn is None)\n            need(\n                t"
        "ype(context) is ssl.SSLContext and context.check_hostname is True\n                and c"
        "ontext.verify_mode == ssl.CERT_REQUIRED and context.minimum_version == ssl.TLSVersion.T"
        "LSv1_2\n            )\n            self.context = context\n            conn = http.client."
        "HTTPSConnection(HOST_WHEEL, 443, timeout=8, context=context)\n            need(type(conn"
        ") is http.client.HTTPSConnection and conn.sock is None and conn.source_address is None\n"
        "                 and conn._tunnel_host is None and conn.debuglevel == 0)\n            co"
        "nn._create_connection = self.connector\n            self.conn = conn\n            return "
        "conn\n        except Exception:\n            self.failed = True\n            raise GateHol"
        'd("WHEEL_DIRECT_SCOPE") from None\n\n    def finish(self, success):\n        try:\n        '
        "    need(type(success) is bool and self.active)\n            known = (\n                s"
        "elf.conn is not None and self.conn.sock is None and len(self.sockets) == 2\n            "
        "    and all(sock.fileno() == -1 for sock in self.sockets)\n            )\n            sel"
        "f.known_close = known\n            need(\n                success and not self.failed and"
        ' known\n                and self.events == ["HTTP", "DNS", "TCP", "CONNECT", "TLS", "SEN'
        'D"]\n            )\n            self.count += 1\n        except Exception:\n            sel'
        'f.failed = True\n            raise GateHold("WHEEL_DIRECT_SCOPE") from None\n        fina'
        'lly:\n            self.active = False\n\n\nclass WheelBodyTransport:\n    """Exact immutable'
        ' prior receipt replay; never re-read metadata or fetch either Semgrep wheel."""\n\n    CA'
        '_PIN = (167431, "27d413297de224e5934b43bc8232649295c8987ba71679f0259de8c665790698")\n\n  '
        "  def __init__(self, ca, rows, base, candidate, tags):\n        need(type(ca) is bytes a"
        "nd (len(ca), hashlib.sha256(ca).hexdigest()) == self.CA_PIN)\n        self.replay = repl"
        "ay(rows, base, candidate, tags)\n        self.plan = self.replay.public\n        self.sco"
        "pe = RequestScope(self.plan)\n        self.ca = ca\n        self.context = ssl.SSLContext"
        "(ssl.PROTOCOL_TLS_CLIENT)\n        self.context.check_hostname = True\n        self.conte"
        "xt.verify_mode = ssl.CERT_REQUIRED\n        self.context.minimum_version = ssl.TLSVersio"
        'n.TLSv1_2\n        self.context.load_verify_locations(cadata=ca.decode("ascii", "strict"'
        '))\n        need(self.context.cert_store_stats() == {"x509": 112, "x509_ca": 112, "crl":'
        " 0})\n        self.wall = time.monotonic() + 900.0\n        self.count = 0\n        self.f"
        "ailed = False\n        self.finished = False\n\n    def _factory(self, host):\n        retu"
        "rn self.scope.factory(host, self.context)\n\n    def repeat(self):\n        need(type(self"
        ".ca) is bytes and (len(self.ca), hashlib.sha256(self.ca).hexdigest()) == self.CA_PIN)\n\n"
        "    def get_wheel(self, choice, sink):\n        scope = self.scope\n        try:\n        "
        "    need(\n                not self.finished and not self.failed and scope.count == self"
        ".count\n                and self.count < PUBLIC_COUNT and not scope.failed and not scope"
        ".active\n                and scope.known_close and type(choice) is Choice and choice == "
        "self.plan[self.count]\n                and callable(sink)\n            )\n            self"
        ".repeat()\n            scope.begin(choice)\n            try:\n                result = _tr"
        'ansfer_one("WHEEL", choice.url, choice, self._factory, time.monotonic, sink, self.wall)'
        "\n            except Exception:\n                try:\n                    scope.finish(Fa"
        "lse)\n                except GateHold:\n                    pass\n                raise\n  "
        "          scope.finish(True)\n            need(\n                type(result) is Transfer"
        " and result.known_local_close is True\n                and result.extent == choice.exten"
        "t and result.sha256 == choice.sha256\n                and scope.known_close and not scop"
        "e.active and not scope.failed and scope.count == self.count + 1\n            )\n         "
        "   self.repeat()\n            self.count += 1\n            return result\n        except E"
        "xception:\n            self.failed = True\n            scope.failed = True\n            ra"
        "ise\n\n    def finish(self):\n        try:\n            need(\n                not self.fini"
        "shed and not self.failed and self.count == self.scope.count == PUBLIC_COUNT\n           "
        "     and self.scope.known_close and not self.scope.active and not self.scope.failed\n   "
        "         )\n            self.repeat()\n            self.finished = True\n        except Ex"
        "ception:\n            self.failed = True\n            self.scope.failed = True\n          "
        "  raise\n",
    ),
    (
        "flitz_semgrep_private_wheel_custody",
        13627,
        "16948127f8b86d7b5a492ef500550d97f37be3a94426bc8860bc4f6d57e08e39",
        '"""Exact private public wheel body custody for the sealed 68-role replay.\n\nCaller owns '
        "the held, protected private stage and external watchdog. This lane\nowns only its exclus"
        "ive child directory and file descriptors. No network,\ninstaller, supplier import, produ"
        'ct distribution, cleanup retry, or ref.\n"""\n\nimport errno\nimport fcntl\nimport hashlib\ni'
        "mport json\nimport os\nimport stat\nimport time\n\nfrom flitz_semgrep_private_metadata_repla"
        "y import PUBLIC_COUNT, replay\nfrom flitz_semgrep_private_pypi_transport import Transfer"
        "\nfrom flitz_semgrep_private_wheel_mirror import WHEEL\nfrom flitz_semgrep_private_wheel_"
        'selection import Choice\n\nLEAF = "public-wheels"\nPUBLIC_BYTES = 15654236\nCHUNK = 65536\nD'
        "IR = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC\nREAD = os.O_RDONLY | o"
        "s.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK\nWRITE = os.O_WRONLY | os.O_CREAT | os.O_EXC"
        'L | os.O_NOFOLLOW | os.O_CLOEXEC\n\n\nclass CustodyHold(ValueError):\n    """Finite private'
        ' custody refusal, never a body or path."""\n\n\nclass CloseHold(CustodyHold):\n    """Stick'
        'y unknown ownership retirement; no second close."""\n\n\ndef need(ok):\n    if not ok:\n    '
        '    raise CustodyHold("WHEEL_CUSTODY")\n\n\ndef identity(row):\n    return row.st_dev, row.'
        "st_ino, row.st_mode, row.st_uid, row.st_gid, row.st_nlink\n\n\ndef mark(row):\n    return ("
        "*identity(row), row.st_size, row.st_mtime_ns, row.st_ctime_ns)\n\n\ndef cloexec(fd):\n    n"
        "eed(type(fd) is int and fd >= 3)\n    need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CL"
        "OEXEC and not os.get_inheritable(fd))\n\n\ndef known_close(fd):\n    # Sole caller-owned FD"
        "; never retry the close even on an exception.\n    if fd is None:\n        return True\n  "
        "  try:\n        os.close(fd)\n    except BaseException:\n        return False\n    try:\n   "
        "     fcntl.fcntl(fd, fcntl.F_GETFD)\n    except OSError as error:\n        return error.e"
        "rrno == errno.EBADF\n    except BaseException:\n        return False\n    return False\n\n\nd"
        "ef directory(row, owner):\n    return (\n        stat.S_ISDIR(row.st_mode) and stat.S_IMO"
        "DE(row.st_mode) == 0o700\n        and (row.st_uid, row.st_gid) == owner and row.st_dev >"
        " 0 and row.st_ino > 0 and row.st_nlink >= 2\n    )\n\n\ndef ordinary(row, owner):\n    retur"
        "n (\n        stat.S_ISREG(row.st_mode) and stat.S_IMODE(row.st_mode) == 0o400\n        an"
        "d (row.st_uid, row.st_gid) == owner and row.st_dev > 0 and row.st_ino > 0 and row.st_nl"
        "ink == 1\n        and 0 <= row.st_size <= PUBLIC_BYTES\n    )\n\n\ndef names(fd, cap):\n    r"
        "esult = set()\n    with os.scandir(fd) as iterator:\n        for entry in iterator:\n     "
        "       need(len(result) < cap and type(entry.name) is str and entry.name not in result)"
        "\n            result.add(entry.name)\n    return result\n\n\ndef filename(role):\n    # The o"
        "nly actual Choice authority is internally replayed immutable metadata.\n    need(type(ro"
        "le) is Choice and type(role.filename) is str and role.filename.isascii()\n         and 0"
        ' < len(role.filename) <= 256 and "/" not in role.filename and "\\\\" not in role.filename'
        '\n         and role.filename.endswith(".whl") and WHEEL.fullmatch(role.filename) is not '
        "None)\n    return role.filename\n\n\nclass Custody:\n    def __init__(self, parent, rows, ba"
        "se, candidate, tags):\n        self.parent = parent  # borrowed; caller retains sole clo"
        "se authority\n        self.plan = replay(rows, base, candidate, tags).public\n        sel"
        "f.owner = os.getuid(), os.getgid()\n        need(\n            type(self.owner[0]) is int"
        " and type(self.owner[1]) is int\n            and 0 < self.owner[0] <= 2147483647 and 0 <"
        " self.owner[1] <= 2147483647\n            and self.owner == (os.geteuid(), os.getegid())"
        "\n        )\n        need(len(self.plan) == PUBLIC_COUNT and sum(role.extent for role in "
        "self.plan) == PUBLIC_BYTES)\n        need(len({filename(role) for role in self.plan}) =="
        " PUBLIC_COUNT)\n        self.deadline = time.monotonic() + 1200.0\n        self.fd = None"
        "\n        self.writer = None\n        self.writer_identity = None\n        self.role = Non"
        "e\n        self.offset = 0\n        self.digest = None\n        self.marks = {}\n        se"
        "lf.count = 0\n        self.failed = False\n        self.finished = False\n        self.kno"
        "wn = True\n        self.parent_identity = None\n        self.directory_identity = None\n  "
        "      try:\n            cloexec(parent)\n            before = os.fstat(parent)\n          "
        "  need(directory(before, self.owner))\n            # The exclusive child mkdir legitimat"
        "ely increments the parent\n            # link count; bind the unaffected identity and ex"
        "act new view.\n            parent_core = identity(before)[:-1]\n            os.mkdir(LEAF"
        ", 0o700, dir_fd=parent)\n            after = os.fstat(parent)\n            need(directory"
        "(after, self.owner) and identity(after)[:-1] == parent_core\n                 and after."
        "st_nlink == before.st_nlink + 1)\n            self.parent_identity = identity(after)\n   "
        "         row = os.stat(LEAF, dir_fd=parent, follow_symlinks=False)\n            need(dir"
        "ectory(row, self.owner))\n            self.fd = os.open(LEAF, DIR, dir_fd=parent)\n      "
        "      cloexec(self.fd)\n            need(mark(os.fstat(self.fd)) == mark(row))\n         "
        "   self.directory_identity = identity(row)\n            self.check_directory(set())\n    "
        "    except BaseException:\n            self.failed = True\n            if self.fd is not "
        "None:\n                fd, self.fd = self.fd, None\n                self.known = known_cl"
        'ose(fd) and self.known\n            if not self.known:\n                raise CloseHold("'
        'WHEEL_CUSTODY_CLOSE") from None\n            raise\n\n    def wall(self):\n        need(tim'
        "e.monotonic() < self.deadline)\n\n    def check_directory(self, expected):\n        self.w"
        "all()\n        cloexec(self.parent)\n        cloexec(self.fd)\n        parent = os.fstat(s"
        "elf.parent)\n        row = os.fstat(self.fd)\n        named = os.stat(LEAF, dir_fd=self.p"
        "arent, follow_symlinks=False)\n        need(\n            directory(parent, self.owner) a"
        "nd identity(parent) == self.parent_identity\n            and directory(row, self.owner) "
        "and identity(row) == self.directory_identity\n            and mark(row) == mark(named)\n "
        "           and names(self.fd, len(expected) + 1) == expected\n        )\n        return m"
        "ark(row)\n\n    def writer_check(self):\n        self.wall()\n        cloexec(self.writer)\n"
        "        row = os.fstat(self.writer)\n        named = os.stat(filename(self.role), dir_fd"
        "=self.fd, follow_symlinks=False)\n        need(\n            ordinary(row, self.owner) an"
        "d identity(row) == self.writer_identity and mark(row) == mark(named)\n            and ro"
        "w.st_size == self.offset and os.lseek(self.writer, 0, os.SEEK_CUR) == self.offset\n     "
        "   )\n        return mark(row)\n\n    def retire_writer(self):\n        fd, self.writer = s"
        "elf.writer, None\n        self.known = known_close(fd) and self.known\n        if not sel"
        'f.known:\n            raise CloseHold("WHEEL_CUSTODY_CLOSE")\n\n    def fail(self):\n      '
        "  self.failed = True\n        if self.writer is not None:\n            self.retire_writer"
        "()\n\n    def begin(self, choice):\n        try:\n            need(\n                not sel"
        "f.failed and not self.finished and self.known and self.fd is not None\n                a"
        "nd self.writer is None and self.role is None and self.count < PUBLIC_COUNT\n            "
        "    and type(choice) is Choice and choice == self.plan[self.count]\n            )\n      "
        "      name = filename(choice)\n            self.check_directory(set(self.marks))\n       "
        "     self.writer = os.open(name, WRITE, 0o400, dir_fd=self.fd)\n            cloexec(self"
        ".writer)\n            row = os.fstat(self.writer)\n            need(ordinary(row, self.ow"
        "ner) and row.st_size == 0)\n            self.writer_identity = identity(row)\n           "
        " self.role = choice\n            self.offset = 0\n            self.digest = hashlib.sha25"
        "6()\n            self.writer_check()\n            self.check_directory(set(self.marks) | "
        "{name})\n            return self.write\n        except BaseException:\n            self.fa"
        "il()\n            raise\n\n    def write(self, data):\n        try:\n            need(\n     "
        "           not self.failed and not self.finished and self.known and self.writer is not "
        "None\n                and self.role is not None and type(data) is bytes and 0 < len(data"
        ") <= CHUNK\n                and len(data) <= self.role.extent - self.offset\n            "
        ")\n            self.writer_check()\n            sent = 0\n            while sent < len(dat"
        "a):\n                self.wall()\n                count = os.write(self.writer, data[sent"
        ":])\n                need(type(count) is int and 0 < count <= len(data) - sent)\n        "
        "        self.offset += count\n                sent += count\n                self.digest."
        "update(data[sent - count:sent])\n                self.writer_check()\n            need(se"
        "nt == len(data))\n        except BaseException:\n            self.fail()\n            rais"
        "e\n\n    def cold(self, role, expected):\n        self.wall()\n        name = filename(role"
        ")\n        fd = None\n        known = True\n        result = None\n        try:\n           "
        " named = os.stat(name, dir_fd=self.fd, follow_symlinks=False)\n            need(ordinary"
        "(named, self.owner) and mark(named) == expected and named.st_size == role.extent)\n     "
        "       fd = os.open(name, READ, dir_fd=self.fd)\n            cloexec(fd)\n            nee"
        "d(mark(os.fstat(fd)) == expected)\n            offset = 0\n            digest = hashlib.s"
        "ha256()\n            while offset < role.extent:\n                self.wall()\n           "
        "     want = min(CHUNK, role.extent - offset)\n                block = os.pread(fd, want,"
        " offset)\n                need(type(block) is bytes and 0 < len(block) <= want)\n        "
        "        digest.update(block)\n                offset += len(block)\n            need(os.p"
        'read(fd, 1, offset) == b"" and offset == role.extent and digest.hexdigest() == role.sha'
        "256)\n            need(mark(os.fstat(fd)) == mark(os.stat(name, dir_fd=self.fd, follow_s"
        "ymlinks=False)) == expected)\n            result = expected\n        finally:\n           "
        " known = known_close(fd)\n            self.known = known and self.known\n            if n"
        'ot known:\n                raise CloseHold("WHEEL_CUSTODY_CLOSE") from None\n        need'
        "(result == expected and mark(os.stat(name, dir_fd=self.fd, follow_symlinks=False)) == e"
        "xpected)\n        return result\n\n    def finish_role(self, choice, transfer):\n        tr"
        "y:\n            need(\n                not self.failed and not self.finished and self.kno"
        "wn and self.writer is not None\n                and type(choice) is Choice and choice =="
        " self.role == self.plan[self.count]\n                and type(transfer) is Transfer and "
        "transfer.known_local_close is True\n                and transfer.extent == choice.extent"
        " == self.offset\n                and transfer.sha256 == choice.sha256 == self.digest.hex"
        "digest()\n            )\n            self.writer_check()\n            os.fsync(self.writer"
        ")\n            final = self.writer_check()\n            self.retire_writer()\n            "
        "self.cold(choice, final)\n            name = filename(choice)\n            need(name not "
        "in self.marks)\n            self.marks[name] = final\n            self.count += 1\n       "
        "     self.role = None\n            self.writer_identity = None\n            self.offset ="
        " 0\n            self.digest = None\n            self.check_directory(set(self.marks))\n   "
        "     except BaseException:\n            self.fail()\n            raise\n\n    def retire(se"
        "lf):\n        # Independent best-effort closure of each sole owned descriptor, even\n    "
        "    # if the earlier close fails. Never unlink a partial or retry closure.\n        self"
        ".failed = self.failed or self.writer is not None or not self.finished\n        writer, s"
        "elf.writer = self.writer, None\n        directory_fd, self.fd = self.fd, None\n        wr"
        "iter_ok = known_close(writer)\n        directory_ok = known_close(directory_fd)\n        "
        "self.known = self.known and writer_ok and directory_ok\n        return self.known\n\n    d"
        "ef finish(self):\n        try:\n            need(\n                not self.failed and not"
        " self.finished and self.known and self.writer is None and self.role is None\n           "
        "     and self.count == PUBLIC_COUNT and set(self.marks) == {filename(role) for role in "
        "self.plan}\n            )\n            before = self.check_directory(set(self.marks))\n   "
        "         for role in self.plan:\n                self.cold(role, self.marks[filename(rol"
        "e)])\n            need(self.check_directory(set(self.marks)) == before)\n            # Al"
        "l file owners are retired and the exact private roster has\n            # been observed "
        "cold again. Close the directory once, then repeat\n            # the named directory ide"
        "ntity through the borrowed stage owner.\n            fd, self.fd = self.fd, None\n       "
        "     self.known = known_close(fd) and self.known\n            if not self.known:\n       "
        '         raise CloseHold("WHEEL_CUSTODY_CLOSE")\n            parent = os.fstat(self.pare'
        "nt)\n            named = os.stat(LEAF, dir_fd=self.parent, follow_symlinks=False)\n      "
        "      need(identity(parent) == self.parent_identity and mark(named) == before)\n        "
        "    rows = [[role.filename, role.extent, role.sha256] for role in self.plan]\n          "
        '  canonical = json.dumps(rows, separators=(",", ":"), ensure_ascii=True).encode("ascii"'
        ') + b"\\n"\n            need(sum(role.extent for role in self.plan) == PUBLIC_BYTES)\n    '
        '        self.finished = True\n            return {"state": "PUBLIC_WHEEL_CUSTODY_ONLY", '
        '"count": PUBLIC_COUNT, "bytes": PUBLIC_BYTES,\n                    "roster_sha256": hash'
        'lib.sha256(canonical).hexdigest(),\n                    "knownLocalClose": True, "coldRe'
        'peat": True, "supplierExecution": False,\n                    "installer": False, "distr'
        'ibution": False, "successor": False}\n        except BaseException:\n            self.fai'
        "led = True\n            self.retire()\n            raise\n",
    ),
)

OLD_LOCK_TEXT = r"""--index-url https://pypi.org/simple
--only-binary :all:

annotated-types==0.8.0 \
    --hash=sha256:13b2beaad985e05e2d6407ee4c4f35590b11f8d693a258a561055cac8f64cab7 \
    --hash=sha256:f072f4d804ea359e4eaf198b1af7a8b0943881a87f31bb764f8bf219bb9419e0
anyio==4.16.0 \
    --hash=sha256:59bb03251907983d1603d27c3087ddb1e93299ea2163adcdba37899a4fb12ffb \
    --hash=sha256:c66ae634e0b8228396b801741beb3294326d4b6102f7bba4041c0dfb58c29026
attrs==26.1.0 \
    --hash=sha256:c647aa4a12dfbad9333ca4e71fe62ddc36f4e63b2d260a37a8b83d2f043ac309 \
    --hash=sha256:d03ceb89cb322a8fd706d4fb91940737b6642aa36998fe130a9bc96c985eff32
boltons==21.0.0 \
    --hash=sha256:65e70a79a731a7fe6e98592ecfb5ccf2115873d01dbc576079874629e5c90f13 \
    --hash=sha256:b9bb7b58b2b420bbe11a6025fdef6d3e5edc9f76a42fb467afe7ca212ef9948b
bracex==3.2.2 \
    --hash=sha256:284d59c4656e5a0421ff691402074bd5847049d50410535764a2c522a47095bc \
    --hash=sha256:d18976160b3ba01a57d5c53a5c8c3aa2506efa9e0a3a62467251f82b8f563fde
certifi==2026.10.23 \
    --hash=sha256:a9895e6e2758b371e0545e321a3a8fd1fcfd9829ada8824a936dfb16aaaf36cd \
    --hash=sha256:e9b54de76e530bb6cf0ccd036787103acb58fd42ba930ea8bf948ddbaa2f61d1
cffi==2.1.1 \
    --hash=sha256:046bfc24911b37851ee1b51aab8bffe713d89c68c6a057b09484ce9fd5f69b4e \
    --hash=sha256:06c72bb76605a4b0cd0aad6930b69d4baf7dd5d806cfc409b824191099700e66 \
    --hash=sha256:0beceaabe56af686895136a2de78db54ecd8e4046b236b8fd6d6cb61389e9bf2 \
    --hash=sha256:154852545011f779917b11c78db2358d095da62a9a172b78ad0a583ee5adc0d0 \
    --hash=sha256:194cffa889098ced9976c3fc6340305e43f6303657d298da55366907c05c22d6 \
    --hash=sha256:19ee6127ee34de7d83ce3d371ebc5ed91addbdcc39f9ab15ce4eb35a4e534971 \
    --hash=sha256:1a18a57b58cfb21fc28d72e876acf10eaed67a1ed96226f92af4df681d571c4c \
    --hash=sha256:1aa5645c30469b09530c4ebca77ebf8f17618293c58f8549cb1a543a50236e7d \
    --hash=sha256:1dea0e4d7d4f11f619fe8c1d76caf49e24405b4b5743c0e3be16a500ecd930c9 \
    --hash=sha256:208f941bb9d18e768138677f0a6d2ce01f590df56043dda1df1535ac57c88517 \
    --hash=sha256:210019b6c7cf07f081b4c54635c8cf744377001350e29cc0f81c4377b4797735 \
    --hash=sha256:246fa40ce8645a614ff682e0b70f37134e460eaf93a775e0cbe3cca585a67a80 \
    --hash=sha256:25792eac27877609e7bb06d42ff88278a6624fff2ba9bbb523c09616b117e80f \
    --hash=sha256:27350daa11d4f10c540e6e89dada4c54feb7256ad03e9a4dc075ebad7ba360d1 \
    --hash=sha256:28907ab9bfb6aa13184cfc17c6b8e1023c5ab6fd7076d8c20a35e59fe04f8f29 \
    --hash=sha256:2ae64be792b8966f2c69538199728b290e34726562896df1e5dc8ffd8d8188e8 \
    --hash=sha256:31348097ff5bbe827ccc41795d4dd099d9f0625e7def00ee653c137a490c2a6c \
    --hash=sha256:3143d81e29e1e20a9ce10901ec369012947876596f75a222235965f2b7ae832e \
    --hash=sha256:3222ba5d678f80a030e6afbcc33dc1ae5cb45facabb61cee2c7016b8432fde48 \
    --hash=sha256:3311ed60d36f83378794e1009ac6258bafbf81f7888b4caa7b35a521e3f95813 \
    --hash=sha256:334644fbac4eff73d985a17a91226df55d0f394160c4cfb880e084c8f7161cac \
    --hash=sha256:34e261f78cb6ceaaa36f42f2613f4380d94d9c759a9c73c769ee6e0247364632 \
    --hash=sha256:363e05fa78e15116c3c32c210ee36884fd6b9afa6d440e47112c3bd511d64cb6 \
    --hash=sha256:398aff33cee2767e3e781d2554c54bd0dff386bb437581e0d8011fde1a942ec1 \
    --hash=sha256:3d22a20b1fb1632cc72c22f95f7b0d2961c3e1c235f245ba4c606c4771035659 \
    --hash=sha256:42a494cee34437f05546455144f2b5d9ac09b1face62bcfce597d2e521066688 \
    --hash=sha256:42e2f76b9455f5a9a844f770bf3e200ed3da0e15f5df3db9c31fe80b04b3d004 \
    --hash=sha256:42f6930c31dc7f50732c9ae793c2786c7b6b044195967bbdde40bb9be81c4cc0 \
    --hash=sha256:456a61fa52d579ebf9df2e9552ead5129855dbaff6c1e5a9b1bc408809bdc062 \
    --hash=sha256:471cee653ae88de62096552e6d24ccb4a5adb8c8c9f10b5054d0122c15bf2779 \
    --hash=sha256:49cbc70e6542d4ccccb936558d1064a8012541e78f821f955cff24e357776c94 \
    --hash=sha256:4a7c934f7360e8cd64fe9efadcbd10c7c6364f531e432b9a4bf5ccbc9e0e8b50 \
    --hash=sha256:4be96343e422f2dfcd12ab5c9f5aebe03f82f737c6bffeca6830b3875cb44aab \
    --hash=sha256:4f42141fc14250de6dde5ee7ea4432be017252d91f19c5ad043c084cea629cac \
    --hash=sha256:507a24c282e0f42f8ed737cf048572cbf580468da5555764a8331735e9c736b6 \
    --hash=sha256:51b31d1c98274844cfd7838ce00bfc27c7423a4dc00fc0772fc3331c2cc90676 \
    --hash=sha256:58acb8ab8e295e6c5ea12f888cbb13cf21511ef2a3303a23f4325c29d17fe5c1 \
    --hash=sha256:5a59cc1c4442bc3d5c703bf720b51138d0bfc173618807c9ee2490a7541dd3d9 \
    --hash=sha256:5bb4e7ea95dcd6a014a6fef62e62467d67d8e582326443f3d68e71d6320a9fcf \
    --hash=sha256:5c58fe613dc5e5336357eff555824a314d8e43282600435c8d1cb6a7a2fedd13 \
    --hash=sha256:5e7cecbaadb83884793e05828cee59b210b24583b9c7425d0ba6a754fe22eb4e \
    --hash=sha256:616f097f2fe415bc92a247f02e11f634e1f9e9a83d327e3c915c15089c87869e \
    --hash=sha256:63bbfd5ded17c4840ac07cd8f1c21ba9d9708141f840b324f422f41b207e3973 \
    --hash=sha256:64faea20f4e2613363a1a9b9c7dd73058f3ecd00133a511e72ad7c511658f527 \
    --hash=sha256:661c298b4821edebead0c91edd2b00374d67ad7c5a1f7a91d4442633b79d6a72 \
    --hash=sha256:68e62fe11f30d5ca8289242866f0a5291402d8529ca2178ab8afc5c9694ae890 \
    --hash=sha256:6a8dddef476fab96d066d578fc88526767b836ab5ab21754e1d5bf3879c31c7c \
    --hash=sha256:6e192623c49c94421616a5778fba35cf0d5a8d000650c1967ef4448ee5cdd990 \
    --hash=sha256:7225e4514edb64eb6740324353e0da0711954fd8d7da4576755b1c6e09b697cd \
    --hash=sha256:75f80557d1389eddbd0de2681f6a390a0c5338c31ddaa821381c203fc3fd50d9 \
    --hash=sha256:770de9db11e84213beec501cfcaa013b019820ca881e03344dea5844f7876d94 \
    --hash=sha256:7750c6449dff7864bb9bb27ddfb0267756189201a3afc911d82b3caacd70dfc3 \
    --hash=sha256:7bde5e4cc5c10140859842b9d383af292b22639a4dffb725314baf45968cef80 \
    --hash=sha256:7ce713ace7c0e4520535b42b77eaa742c16dab813978064913e5a3cf82973b41 \
    --hash=sha256:7da0c5eff80f0197f3b3d1232ec5a682a9325f4ae9016a78f5f5ca35f9ced1f5 \
    --hash=sha256:7dbb61fe3a7699468030f71bbe5f8a0e326a151daa91beb11a6fc1f980c55e1c \
    --hash=sha256:811bd1e21d32de12efca32393a0ab3f5133b54fce9bd44b8bd77ab07da14bf6a \
    --hash=sha256:8ef53b2de9bcb9197d31854256575d59dbac0cba72ac627bb291ef5eceb74be4 \
    --hash=sha256:937c0052c05a31ca1daf18de3158eed4dbfcb9cc107adbea227728d647be701e \
    --hash=sha256:9d2055050ea716bd38b7f7f1579c275386646b4894c155a3e2f3cd62ed41b7c6 \
    --hash=sha256:9f8d177621de5cb38ee3e731eda45d421db093ec0739f46a5594babda7987a98 \
    --hash=sha256:a2d7755bef5a12ed488f4ef1f1b69ee9191d7396083b755a5d2295f6edb4768b \
    --hash=sha256:a48d62ab9d6f4f98c983223a547af44be6ca3691074c31cecced6facd3ba2dc1 \
    --hash=sha256:a4f00aa42f75d6e4595e8866e748cc1705adc0cddfeb2ca86d0d03993d63ba03 \
    --hash=sha256:a6e721d4b0e45d5b65e87534470e67b18dcd092c83f68fba09f152b9cbc061af \
    --hash=sha256:a730a083190634c65cca36ba5f489531576ebd79bcd5c8e172130f6453127231 \
    --hash=sha256:a931079504ecc49efed7744c476a5c343a92fabf66dec2db95edb1b2fdc770e2 \
    --hash=sha256:aa9511c62d14da7aacc9b4bf51f3f697a621e83b2d6919008243c3aad168eea3 \
    --hash=sha256:ab36d55f9ed2d067327667c2fea18dda018eb628dd6347aa01dda6cf1f5d3836 \
    --hash=sha256:ad2c86c495b899d862ea0f4b42891b8713a3bd45dd4105c7fd51c2a72f39f3a5 \
    --hash=sha256:aeae0e330c9f6acd681f647d46cefd30c29f93e3392882e792e82080c9691399 \
    --hash=sha256:b0431303acaea1089ad4b3e9ce4e6518193def1118d4073ca848635ee4ea2e96 \
    --hash=sha256:b5bdfd1c873d4e093aabc0ca84c4ca6dbc4f752afb5c86f146d9742580c9da2e \
    --hash=sha256:baed1e86cc735622097354b9d1281406caf42ff42a886d29faa8e8d1630333be \
    --hash=sha256:c1453022f490d2459a11819d83ad1d586e9ff65a12ac3e705ffebd46d3685dcf \
    --hash=sha256:c26608d2222fb1e94487e4a387d85f13eb55d5ed725cb25a0c589ac4ee60e7bc \
    --hash=sha256:c7659f22557c5a0bc4855cd635f55edec690cc008a40768527762cb9fb263455 \
    --hash=sha256:c8c69575568085ba0b1b10c0249d779a214aea6f6522e949a0fc9fb0fcb449d0 \
    --hash=sha256:c8d2c9fd1f2d16f780d15127abb050d13d1a76c03a4bd87d7e4980e45e511e12 \
    --hash=sha256:ca82be1a1d406ecfe1d25dc16cb33488e5a16bf4438c9fb590484ea29d92478b \
    --hash=sha256:cc572dace3f60ef98d7b12ff411d20f5362feb31a0439eab0085bbfd349982d7 \
    --hash=sha256:d18e5ac0f2f03f4f518d3e23db0f0cad7faa1da8620e9c09461d443bbf6e6692 \
    --hash=sha256:d28630f5854ab07ab1fd4aba756de52326c82e6be15d414b12793f1975048b54 \
    --hash=sha256:d9c275eaacd24aa73f94ffd6de08fc3f932424d8b6c376f4bed7cde376fe7bc3 \
    --hash=sha256:da0e573f9f97159390c89d9f1a9e41908b66d408cc5b58d08cf3847d844c531b \
    --hash=sha256:dd31f52ea1086513bb9df30f8fcee9b8918323ae067a3d5b78bc826a000712be \
    --hash=sha256:dddad92b554513a31f272570678ba307fb9f618f05e3d4a5eacafff9eae03e1d \
    --hash=sha256:df423d40ee8654634421812bc3b196da3f9bd7d32929da813f8394c4348a5358 \
    --hash=sha256:df913725b79db7bcf03448f36b7bf8815363417d5b58deecf9305e3e30f0f21a \
    --hash=sha256:e0bcb7e0f677f543555d2adff3bf19c05f66cdb4796e5ff602442ab2fe3c4ef7 \
    --hash=sha256:e2d65b31f36619cda3999b78b2aa9632e76b78448e7a56fc4240824200e7c4fc \
    --hash=sha256:e6e8cff14d6fb0be70a09c0bdc58096f501952d04624ebf867e0e56da2df8960 \
    --hash=sha256:f16c709686a78c727bbbf059f92b0bf41c6fc60deec706d2dc19f529175a6125 \
    --hash=sha256:f24fb43132a4c6b4cb4eb029492919b2db645be6808d738f244fd146c03c32cb \
    --hash=sha256:f53e442b08449d42821fa4a4fba000095af9f62742a500f978a9f557ec44339a \
    --hash=sha256:f5cfbc5fe74540d335175b656c725d74d90e3730c626d92575eea35029d9afaa \
    --hash=sha256:f81b3b8f3d4e343550fa4baa0e479bba9f2d29ce9c2e9b51d1ce1718d7442fcf \
    --hash=sha256:f8ec5e643a9a937f64e1999eb9f75d072263751912dc5cd06d3c85f8f44be7c3 \
    --hash=sha256:fb92203a88b3d3053034db775110081c49d28be6551923805e039924093761e4 \
    --hash=sha256:fcd22650c908d7b7da162bbfaab594a1227a15d1643a98c68b122ac642fa2264
charset-normalizer==3.5.2 \
    --hash=sha256:01077390b03f7988f11d700a2194e69b119741a86b1a638b1db88891e3eced8e \
    --hash=sha256:01b0c0d2262a9e28e8484a278c7e1b5d650e3ac8cf2683d2967e25899f208bdf \
    --hash=sha256:04851f73ae72b8413dddadb16a49dfee95263553741fd42d546f7d66907e6be5 \
    --hash=sha256:0521c5665880b33d603717defa76c094048900010897909952397feb3039da56 \
    --hash=sha256:0774bf9bf620249fee3e0b8b9fd3065de213be30f3aa94ce2494b3b638949e26 \
    --hash=sha256:0891b9d3903c5571c03771ca669a4b0ec5618ca722a5c957d3d29cd4e5062848 \
    --hash=sha256:0c951d5e6dd9c2ff60609476752bee49da4206adde960ebc247766937f72e718 \
    --hash=sha256:0fed1d06615f022ee3b13caf5e8b180cfea32bb2c5aded8a9d44277afc040f93 \
    --hash=sha256:114e4d0c92d618409ed82a99e22b5c5e768fe995f2973f78265f4524f49d4640 \
    --hash=sha256:11912e4bb14baae7c5d8791aa55ba0a3a03ec6729073307b0f57270abaa713d3 \
    --hash=sha256:11a4d68a6ecda3292cb1e50239e111543ba5d709bb62a6b4ea1afcfa729d8875 \
    --hash=sha256:124fbf1a8ff966d87ae05bb8bd45a71f966055ed8bba320d0c7cf450bc5f4d0e \
    --hash=sha256:1461ac396c4fdb983a675f20aa555624f0ee18ac83d832b9244ffff3d8055275 \
    --hash=sha256:1503bccbeb36d5527790c3930327704c39af22de3112f1b1666a9f3ce15ee204 \
    --hash=sha256:15bb4005af6320d259dc7593ca84a38d7fe06a421dbcf7b910ae23979101e787 \
    --hash=sha256:15c44f7edfd477b06f517a5cc317fc1707edb9de2c865f43d4b6513907473234 \
    --hash=sha256:16fa0eccf81304b79c5cd87f9271c3b85dd9dd99245e4422ae9c0dd45e0f99d3 \
    --hash=sha256:183b88127acdb4fabe59d951ab424faf1af7b63cdbb5f776186c1ea2ffcaed98 \
    --hash=sha256:195c26fb65950f8fce54e26349852b7bdd7c5f120aeefbcc440b8a20faaed4a3 \
    --hash=sha256:1afb975bd5d68d5ce9f6b6d44fdf2f7e34b895a35e95708a7a91b20a3b51d187 \
    --hash=sha256:1b4cbc7c3491ccb4aa17fcd8165649d01cf39f76de1696da8631b5f71b85401d \
    --hash=sha256:1bc0baf5ef96b6ede57d47f4b8fe4d9d84019c3bfcbeb20a41edc6a6ee341f1f \
    --hash=sha256:1c50fe28bbc2ced33386f298650d91218076c05420e6cbd790b913adc41659e7 \
    --hash=sha256:1db38f4c5496827c1a501846d64d14c3b80c7e6714e406cd7dc36a9899fa1011 \
    --hash=sha256:211d5a3eb6af8f513b8d4ca19a8c1b7accab1b5f0d3175f9826b03c1a920dc1f \
    --hash=sha256:23851fb4e1b85ed3f6c2a27b777cdfe2e19fb5b38429a8faf38c7542b7665869 \
    --hash=sha256:254eb48b9fa5ee9898a3c445825a1f340fe53712a098904b39b0bddba8ea3cb1 \
    --hash=sha256:2625388c6c754520c37abaf3b41eb34d1cc4a373f457898f08606c8e362b891d \
    --hash=sha256:281cb91036248400f4cc957495cccd44c275c2e0c5854f7e45ac5cf7dc193847 \
    --hash=sha256:28a15fdad492a99b6eccfaaed66ef3f74050680545ea61ec8b2f4c538f1f1320 \
    --hash=sha256:28b4f0d66fb834ff90f28209ac7bce77868c45d8c93e26f906709d9b7c2e1af9 \
    --hash=sha256:2a925889534b3748302dae5dead07cc13480de1dac3aea80a941b729b471ef93 \
    --hash=sha256:2b7b3bbfb4fe8ef40600792d762fbaa9057559f9d3fad209525b7a22b99e91fd \
    --hash=sha256:2c9ad19a6cfcd5ea5c0d41161d22f9df1dcc277e9bef2751391334546a314c00 \
    --hash=sha256:2cc961b171b3f3440f410489ab3573e86aea8736134ebbb40ea1338b7f0831bc \
    --hash=sha256:2ce45c6627b22c47e390bc91a41c3d13032192e699fa0bea96e9671b373d69b0 \
    --hash=sha256:2e06a3a98f916dd41d27f3105e02e7a40181c98c94b9158733d03a6f80506c09 \
    --hash=sha256:304d5463e65a35d7bb0850550e0780395395f6fcf452f04db7d5ca7cecc425ac \
    --hash=sha256:304d8e4d493af723536393eee0c689eb7813f4a474c8b479dee63f1fdd98f621 \
    --hash=sha256:30fcd120b732aa79317f08dee04d7de0847822e4cf7ee0e9f445bb958832252c \
    --hash=sha256:31f3930700408d211f13378ccbe1c40845d8da54bd0681fac3a9b5aae81c7aa8 \
    --hash=sha256:34276fd796040bf0993ab33a369aa572e6979c7aab225a88893667ad8eac8f7a \
    --hash=sha256:355ad8011081dec5412240c087a9a0c9d4d5039f3ed11a3f13e18c2b29b56c51 \
    --hash=sha256:38a873987f3be698494da8b2e3085e29da02da7b633dce73e79c699a113d7bf0 \
    --hash=sha256:39de2a259fc954455c57274dc94c79d5842774e1247a016aff30bc0efed0f4ef \
    --hash=sha256:3d14b50de6bf4d0edf857a9386836846f982b8f524e188e2e68b96d702bcf4aa \
    --hash=sha256:3d21b8b13c7592db2ac5e544a6d83187b995257472b0c9e8351b6d507ae37ed6 \
    --hash=sha256:3d31298449090ab8d47b7b1b2a555ff73cac7ed438a08b7ac160980c7ebed649 \
    --hash=sha256:3ddacd27458c45bdacd6bd6db644bfb730efbf9e830310186e3045c9c5be8fb2 \
    --hash=sha256:3df041de8887954562c9b261cba85ca0e9ded74048daf125f45edcfaa4832229 \
    --hash=sha256:40ab6bffa02ae10a0581e6c198be7d2d8ca5c2a0c64e4ed3465d766df457573e \
    --hash=sha256:4275811936e2f06feff5e598fb42a1b7ae852da8e39605211892b56b81a34efd \
    --hash=sha256:443eae2bf318abeaf6f15d785138f71fd6de770e99a92158b8b814265e079115 \
    --hash=sha256:447441e76ec720b15e64418d32e092297340387053047c7c694f579efb0ee1d9 \
    --hash=sha256:4495c5002a7b28557e7e222e77e0b661183e432b7d6d2e788101e3f240e05b8c \
    --hash=sha256:44bd4fbb29dfbeba60e7d2bd000c59e4b21ddb3cc53912b14048d37092706d7c \
    --hash=sha256:4685902cf26edf013ed7a3da0f426ebba7a00ebb9541386d835afbf002c11cab \
    --hash=sha256:498dc3188ca05a68231ac3fdbfc7f57eb67e1343c30e0fea17f8218c1599b253 \
    --hash=sha256:4c2b5031f63e331e3839b40aed2dd6f191e9c07edbde303e7876846ea1946995 \
    --hash=sha256:4d48f2d08b9de5864e2c8744d4461b862fb149a18274abc8b698c45975573438 \
    --hash=sha256:4f87960d57feabfb618e4e0af6e7371645fa26a277860739d6e5d6e0012c92f0 \
    --hash=sha256:50e3adfb96fc189eb27b1cf62d3b598b89b4bb0420d93a3d3e42e137409011be \
    --hash=sha256:51cf45226a9b588d0d2b4880c62d686934b63ab0bd79ca23ab0e9762eb27441b \
    --hash=sha256:52aa6992700996af31f375de0c6bacd402b0097fe40b53c426b9f51a90ebabc7 \
    --hash=sha256:55ea99acb17b9325618de155a0cd6a2e8f5d10be008113e1d433bbb58db543b2 \
    --hash=sha256:56bc200a365efb37383b7852e4cc5898d3b2da5987289b543956cf8cad71018a \
    --hash=sha256:588461c2e8384d309bd63e5826019b6977bc66d629b99ac8737bb795d7b2cb5a \
    --hash=sha256:58ca3755ee7ff7f59b57789ec9833c9de9ea275405cdd240eda1f193112e398a \
    --hash=sha256:58f361dcbab699cf8f42db3f47c8e7fd1036f138c23a5d08de9fde5f425a730c \
    --hash=sha256:598a11a2c7ebaa5334bf698bf29568c9c390abac6a154d8170fedecd1cea38c5 \
    --hash=sha256:59f63901b0031c3136cf64704dcb21de0bbae62ce2c9529bc39d27665463de37 \
    --hash=sha256:5cde776b7cc66e4f6c99612cea4aa7269aa65863f7a15841b2c264f103822f4e \
    --hash=sha256:5e2b6b57e9733d39f0c9fd3185efa6b8e29652c4cd8fe94180272cf6ed9a78c4 \
    --hash=sha256:5fb29fb8cd1a46c27a1bf9613ad5ec2599310d46b4025d9556404a6b6a292800 \
    --hash=sha256:6045373d5a89a5ec71afde535db987ca28e76dfa276c2d4c818265b375d4b055 \
    --hash=sha256:619799369eeef6366ed3e8755a5670f4f2f0fb6b30a0fd7264dc0fdc2357058e \
    --hash=sha256:62588a277bfb59def052abd940703fa35107152bf479781a878617d60faf8fb5 \
    --hash=sha256:62603db9a7caa0802eaa28c1c46fecd7b3a263a774069c24c3c28c302448721c \
    --hash=sha256:65cd72beeeca9d3aaea1201e5923859f308f952f9c71de93f06063c79f0f7a3b \
    --hash=sha256:68eb192d85ab8e5f6ec69c2bc6ac0179fbf04a5ac1569d12fbef74883fe102d0 \
    --hash=sha256:6bd128f206a7752ae1f2ab6c61bf8a24ba28913a10df8b14c2637b973ff97a80 \
    --hash=sha256:6be488a102b8cf28d0391d8c4ba7748938ae28b78ad901f8585520fca33ead1a \
    --hash=sha256:7218e8f32b0956cfcd048fd42d9d5779809745ca1d86113ca56f66e7ae1549c4 \
    --hash=sha256:7441d755b7ab94f8d4eb3e43ec05482d760842fd263d003a99102d742cd835e2 \
    --hash=sha256:749e97e1b32313717a565abbe321bc2190bc8b35f1a67e4cdbc7c56c8d8ffe58 \
    --hash=sha256:75a3ceed0724d625d64b86ca20aba182e4df462e04c2414fc941c0f523f06aac \
    --hash=sha256:780fbe7cab297b81dad9fb8dc5eb003c0468ffb0d9e5f65068c53a34661a96bc \
    --hash=sha256:78456a747de8dc58360ffa581f30a002baf5aa28cb262536545e91f113ed7639 \
    --hash=sha256:7967d08cf06dee78443b874f98c98036f624f3a4e73e11f9f64f5be4d25393cf \
    --hash=sha256:7a881931aa470808df94a8c380eed2bbbc76cd9dc622310f99665658c821eb6d \
    --hash=sha256:7dcd882da75ef9adf94903b1e3b9419e8aa8fb4c7396822b834b9ef7fb96954f \
    --hash=sha256:7e841fb9010836c992c9f12fcbd43a831de93a5f726fc1ccd8ca1d0268c5014c \
    --hash=sha256:7fdde2c9fd9e3eca40631e024664cf2584272cc8f96308cbe5fdfc930f51d8bc \
    --hash=sha256:8024d00c3faf3fc0c16e07a69f4405e8eac7cc0ab15f65fe6cf43827c4cf72b4 \
    --hash=sha256:80d02b6f04e92601a081dd97b23d3128033098bff5d35d392ddcc0476ea11253 \
    --hash=sha256:838dcc90063569a0448120554591a1d6c4a4ffe11babf048908793154ab86ade \
    --hash=sha256:849df64e889b2e17230d58410a03dba311a65b163508fd33679b2b737d4b7858 \
    --hash=sha256:87475fabc8d9996fd9c27debb395e642e8c838d78a00b6e932227a0e06b81e26 \
    --hash=sha256:87e50a3e7cb90af586b6c5faf23e302a970415ac73bd7bd90a515a04b427ef96 \
    --hash=sha256:89b53f3cda69831909888e0494f4fa0bcd3537e3e138dabeb620bd6ad946bae8 \
    --hash=sha256:8a893cc101149f80a653f82062ebc95b34525a2614382e1da5458fe7c6997249 \
    --hash=sha256:8b2bfab86aa71ae13aa41a6a26aab338e0db2b8bc75434b05aea89e011ff35a4 \
    --hash=sha256:8d86d6fc60743dc916eb79e2eb1ec4818e21e427731543af40a3021851174a13 \
    --hash=sha256:915563965d418f986e7e145accc592eae9e1a1be3566ff98a05d7a9ec42a76e1 \
    --hash=sha256:92888bb3187c5ba50500b00b3b310c9f2c651709d28036077680cb5255450a03 \
    --hash=sha256:93223adc95033dd47133a46ccfc316a0139176fd79085762e27202ec56018f03 \
    --hash=sha256:9373ad13ef0d2c0fb761e04e55bfdee5a08b52cef2c882c8fbe9935b1517152e \
    --hash=sha256:9409a8bf35cf78353942504b24a57de3d75b708997a1e4bd8db71ac8633ce364 \
    --hash=sha256:9b7f416ff0978e2f2249330527f0ad6fa02f4932e6199692d3b52da2048c19e4 \
    --hash=sha256:9bde855991b7e362c146535e3136a50bfaffc0487d38b33ca7e5edefc6e23849 \
    --hash=sha256:9cae88599c7219005d879f98e5ed53341e9a122af585e1091200358a3003d2a0 \
    --hash=sha256:9cf9b1a857e25c4baceeb3624e92a56df3668f398c4acba74e174d81fb4d1d3a \
    --hash=sha256:9f56f72050826f63dcee7a7f55b0a77168cb3bfc553fd405e7f8f9ece75a4036 \
    --hash=sha256:a090bb2c68df85450502e3e20d665e3a5af9c65a84d6508ed477badd49166fd3 \
    --hash=sha256:a192e2c40070d92c3ccf777e3a5c4ff515573cd2bb7ed0c537fdadbbec5bbf21 \
    --hash=sha256:a19a731138fc27d5682277d3b9df22855cea1239bce7fcec5f78f42ef2d1f3c3 \
    --hash=sha256:a66c3bc5ab1f0ff2164fc9965ddd611ff0802173f4b9d24554c563f6ab7e1d6e \
    --hash=sha256:a815775b6c38d4e0ff7bcffbeba67feded90202bb6a226b8dd35f1c855217413 \
    --hash=sha256:a89012d6d5476ee112d20d998570ed58df2260a852afb1758809cd6900411d21 \
    --hash=sha256:ae4f5fea5b8b8ccff88238cc8569303e5ee95efae67fa62922a311397a71f346 \
    --hash=sha256:b6856554c4f44d79fc2307d5768854310a8f0096e501c75637542c82292b0429 \
    --hash=sha256:b6b751274acb69d77b3323d6b7dbaa3c7fdfc1eb829b7eb61d262f32e1af9685 \
    --hash=sha256:b736353c0a625bbd5fcec108576e2385db3496f4f771f785ff32e108d3c3bc45 \
    --hash=sha256:b7fd005a73d9e657273b7a10dc71a9e03c8fb9ee6999798d6918ce095b81ac7f \
    --hash=sha256:b91363207bd9dc966a691e959bb47f64b30f7ac4b072be9968b366982f7db77c \
    --hash=sha256:ba0b1d2620edf869789c3879223f52bf2afc5d31b3cb47cc57b3a12c05e2aa9d \
    --hash=sha256:bbbfc8e28816f19d7c0f1816664980c0a9875d01b27cdf8eedddb639d9e108ad \
    --hash=sha256:bd16aabe4a02a297c23417aa17ac6299dbd8c49f673bcd645b4929b11f5a4400 \
    --hash=sha256:c0afc6800ba57ccc350374c5bd6150419915d95ce93cdbab2d783d75eaf30ecb \
    --hash=sha256:c6708715abcf3c73b99508253e961a9967f02fe536532834149574eda6de0d1c \
    --hash=sha256:c7c9ab723cde841fefb34efbad91e87f00a674b1fe1cd0784fde742bf2c154dc \
    --hash=sha256:c8f3d67aeaf55f017982b73683f0e7342ba2f6635a78f69ce89ebb26aa411e5c \
    --hash=sha256:c9790464842f85f437dbbb54417eda1e0e6bfc52dd8d22d6fd1c994b73b2dc74 \
    --hash=sha256:ca403d7e4798f525fdfc78e258820419cbbd0f0ecbab9de7840e3c017cf6b8cf \
    --hash=sha256:d008d90a7f2471519aef0c90dfbe73b3e6e4d5e66ac48e19154c17e89e98b604 \
    --hash=sha256:d19fbd981a488e22cd04883659ca6b08f50b5974f9fd7c95655ef6a043e5893f \
    --hash=sha256:d1befeed746d247c81127bb14de9dc3d30edb6e5976d34f83f86ed262b1d9105 \
    --hash=sha256:d2374b62878abb00cd8309b32af6c0b715cd02dec0ca74ef12e5069bdc64144a \
    --hash=sha256:d376bbd28b3a8999db1a103b3b388aee6f1ddeb3e51bc2172993efdcd86e064d \
    --hash=sha256:d4a7319f304a774bed22115bc891618e45f85065ab44ea6acd07d274e750519a \
    --hash=sha256:d6734d2ef8a50fbf8445c139477da401f50d62a0606bf00e20ec6d87773fefb1 \
    --hash=sha256:d760fe2a4d7c3b226cb9026d6a842868d52a7901bd98420e1baf14e80da85cf5 \
    --hash=sha256:d913de495d90407cd859d263bee2e5d1a4ed3eb6573c04e70d9ec619a7cbed7f \
    --hash=sha256:db19d07e2e0129e974a0e65d0064fc222a446cd5122c2fd4184d2af9fc734a9e \
    --hash=sha256:dca9ab98072a5a54ebacebdc45f53e645336b320c667410b061be1ca588ae709 \
    --hash=sha256:ddc7dacc8ece3a182e7f15cb862d1fd616b46d076cb1ae9dd232b2c38b655874 \
    --hash=sha256:ddf19c062bea7a0cc80f519243d2c01dd091be0cf952a0750d4ad576709559f5 \
    --hash=sha256:def79fa35ef0cef8d2accec024f4fdc7ead3012ff02f5215c783f39f03ef8cfc \
    --hash=sha256:df29a0a7107f7011e77f4eebdddec4c7331e24d787a0b21a46d63bdf7445da95 \
    --hash=sha256:e09a3942ecbdee5cce73ea9d42da82b81b72ac1bf031ce069b93b5adf4eac8cd \
    --hash=sha256:e242bb1c5e76e97dfa9e7f209a71e93a01d7f19ffdd5cfbb2e2d55b4f08f8ab0 \
    --hash=sha256:e243bd13217235fc7290c621941c3f5cc8b66e4872495be821d7436ba2fb838d \
    --hash=sha256:e2af3aad578aa6bd1384bcf4750fc285e5a9de53f40b7d41e5a0bf748edeb2b3 \
    --hash=sha256:e4e81e09c1578b8df602e3db08b0b3ea0a6947ad612f52bf8dc5ea8d47691f0c \
    --hash=sha256:e54da4baf05720032d527874d40b65fa4d7e5c6c6a43d0c3adbeffcaf275a2b3 \
    --hash=sha256:e80e6c2f55656b4824d72065abb4ddd6a525c74bd78a0aab5d9fc2cf4fb5af50 \
    --hash=sha256:ed2a239c0ea213acc1908150a3037257083c7c083128f1a4cec2ec4b97dca491 \
    --hash=sha256:ed905975ab14056a2e5eb1c376cb2e1ebc5396baf84163939c518556fccde9f5 \
    --hash=sha256:ee21e28f0430bd6dc9086c6e525d5e818a44a5ad19720c8a0ef766792f3eb5e5 \
    --hash=sha256:ee43c17b173d46a3212baa6ead3ae258eeabdae48c263a01ccf0218c366dd655 \
    --hash=sha256:ef4fcbf3327382cd4c9f540babd61248208af7b93eec4de397b4d5f58a09e288 \
    --hash=sha256:eff0ac9dbe711a4aee69bf04a83896aa9b85f19641264053a9f6d48573abb7dd \
    --hash=sha256:f0aa869112ef88429ae17820d99c3dd9504c9e9c671d3c246f3d7442cb051084 \
    --hash=sha256:f3c96f633825733f735c5a9cf21d21a257d8e1edf0b1cee0a064b9c424ca0f7d \
    --hash=sha256:f5833ad231be5eb6553de524a70f48d71b2c8563101750531e0b80184e175cd4 \
    --hash=sha256:f5ec61164adcec446f8969a3358ec3f9b26bbda3b9213e5586d219afa8df2915 \
    --hash=sha256:f7d486c83842422badd511868fd8a9a20e9407ace71564b6af47ce7e60a336c1 \
    --hash=sha256:fb9e68df06293761f9fe66ade60a9bc6d0f5e42b8acf2939a9158af86ab0e5bd \
    --hash=sha256:fc14a032f813bf5fe624d991960ea83e9715adc27e4c1830a2361eb1d02ac341 \
    --hash=sha256:fcff63213e8e6e47770541a4607175404f47cbb3ebea7b6058cc82d524a0e424 \
    --hash=sha256:fd1fbe0f116b6e55da77aca2c6ddcddcfac2186cbf78bdebf40fc156efca389d \
    --hash=sha256:fe9753dfee015c570d73df76f899f18444d41388bffcde097deba51c4fadbb9f
click==8.4.2 \
    --hash=sha256:9a6cea6e60b17ebe0a44c5cc636d94f09bd66142c1cd7d8b4cd731c4917a15f6 \
    --hash=sha256:e6f9f66136c816745b9d65817da91d61d957fb16e02e4dcd0552553c5a197b76
click-option-group==0.5.9 \
    --hash=sha256:ad2599248bd373e2e19bec5407967c3eec1d0d4fc4a5e77b08a0481e75991080 \
    --hash=sha256:f94ed2bc4cf69052e0f29592bd1e771a1789bd7bfc482dd0bc482134aff95823
colorama==0.4.6 \
    --hash=sha256:08695f5cb7ed6e0531a20572697297273c47b8cae5a63ffc6d6ed5c201be6e44 \
    --hash=sha256:4f1d9991f5acc0ca119f9d443620b77f9d6b33703e51011c16baf57afb285fc6
cryptography==50.0.2 \
    --hash=sha256:0ddc924c04591c2811ca024d62ecad4f7f6f08af8939c211438f48a16bd23602 \
    --hash=sha256:0ec5f09541743261e66e291b4a0cbf0fb2997aeaab6d9e9c740b9dba1b58d1c2 \
    --hash=sha256:0ecbc5652bdb6fc9eaf89a7d196e20941adfe812f43bc4ca05d9150496821047 \
    --hash=sha256:1981f1db4630889b9ef7803fadef12b056f428cb6b85c27ba57b774793b6093c \
    --hash=sha256:1ba34f04897fcdaa73f74145c25f3ec146fbd56593853e88adc2e811303c5f42 \
    --hash=sha256:241449bf940a5d27309bd317e6f9a2af6932113818bb2b8f5c59ddc7ef16da18 \
    --hash=sha256:25784ce8b9621c90c643efb9e1e2162ab3b0224cae446ad5e70e7fcb1ce18b51 \
    --hash=sha256:3dc4fd8058cea1644971207d530e1a03a184a805ffc8ebdddf0599d78a331b81 \
    --hash=sha256:4061c0079120205fb760c58acab6443e217307dcf05e3702cf970e0689972856 \
    --hash=sha256:4a20ce1e5cb4284a86692fdcba7cb8754185c6b2e5c56fcef3751cf451d3cdc2 \
    --hash=sha256:4e81d95e5bafc2d6e34e4bed780e53e4d5b9a2f928573428aa4d35fbec1eb0de \
    --hash=sha256:58a0c478eeca76fe5e07993c5a0703def34a6dc6a0cda4f5564639b33112ffe7 \
    --hash=sha256:58ddb5a8e3179d12f19e4ea34d2d32e9d63a4baa142c875c1eb59f41b7243acd \
    --hash=sha256:630ebfea3bf689d075f82316324ff7433dc447fe6bc1bfc76524b74b4a9567d2 \
    --hash=sha256:6f8700550aa1474a91e5dc07049c46f98b423b5b1ddd0483e0b51362eeeaf5be \
    --hash=sha256:78198641e5be9521beea5aa782bb551a58068d10e6eb04c9c680c1b69f2e7d45 \
    --hash=sha256:79def8d059362e7831389ed3be0ecdf58a89386e1271e35dd9f5af84e81bffd0 \
    --hash=sha256:7a8701d6b584d76e909e3d305b7d126b41439876a5aaf76cddc67fc230eafa2e \
    --hash=sha256:7afa5a6602a9f29af1f3a2965f831bae7c9d5d597b7cbb716d41ab3b7d89879c \
    --hash=sha256:7b46165bb56eb4704e2eaaf86f3c940d19154535d9b0ca7d6d590b04060e00d5 \
    --hash=sha256:7b75de3c8b3be1cdb1052747c929440c3eea46c1bc2cb8a6e3a48388e9b7b452 \
    --hash=sha256:7c6d0330c472d96f6a6afe24d80dfdf15176c33096f0a4397ae4c60f3dd3be48 \
    --hash=sha256:828d49b0ff5a0e3975865571c5d91dbbdd0d38d8289b249a163e9425413a5e05 \
    --hash=sha256:84f964e537f916e2cc85199e5a88742e964939b575ac8598b3f9d6cc416cdaf1 \
    --hash=sha256:85d0d9a31b9098e98534226d5686b47264b95e62ce459dc2e62fdfc809f9fe93 \
    --hash=sha256:87e9ce85beb6b328ba370cc6e6aea483c92617b4c95b1d33a49297eb662bfb04 \
    --hash=sha256:8c71ba2cd31fc93748c38e1b613200ff1c2665cbfd5341fe3a61cfde35a1430e \
    --hash=sha256:92e665960f25fcdc73725b9cec7a3824f279ba97a98653afe9ffac2e43668f67 \
    --hash=sha256:94e5e9f108ee10471288214d3d233fbfbb492840a8457eb85178d643ddeb32c7 \
    --hash=sha256:9c8402a82ea0dc4ceeab793db05f0fafa8ca139ca34fcde5df0f596103c74107 \
    --hash=sha256:9dab55f57c74c3cad24c323bacbbd04be4705ba6eb0d92e920b1fc4837ed5079 \
    --hash=sha256:a582ab2ae1d34f67112cadc86702774c9ea4374df6bca6afe672817203c99134 \
    --hash=sha256:a6557e5f38e065ca9fbdaf7cfc7435ecb1d113aa81a022d1b51921ee7432e227 \
    --hash=sha256:a9f7355e6fab51f6c369b86fb7571cffa05edee2c2121e0380a37fb9ac1cd5c1 \
    --hash=sha256:ab50ee449bf968271e820086f10a33d101dd060370abc10bcd22279be2656539 \
    --hash=sha256:ac9ed99d81760c62fe89d5f0815cdfa1ba9a35141cf30f1c2d044f04b4803d2e \
    --hash=sha256:b13478603dcd0a2479ff8e87e2c19a7d525734686fe3c49542472293a204212d \
    --hash=sha256:c423ab384a46c4dff7217b2ea5ba2e11cffdeab6441acd04cf65a369caf0366c \
    --hash=sha256:c5e67125c7dca78d199ec4e116aa93dbb83494808ecbb8211a2cb09b1bf41dbd \
    --hash=sha256:c71be1cbfa5cd9a41ee452acf1eccd82b2c05950358b106ec8ceb83411d1a020 \
    --hash=sha256:cbc8738fd8526d80f35cb3a40d41f41a2e7030bb3b18b09a6778ef63d291c2fd \
    --hash=sha256:ce47f66801c20ec6c6632453bb5960fe38939e9306970b48b3a5a26de7745d94 \
    --hash=sha256:d370b8d1dfcdf7130178137f6fbee6140774a1acc6cacefc4b42643ec11d0a3a \
    --hash=sha256:d38cdff612d06fa6a32840d5e1b1f7a27cee4a349aa9085d94a67789d6bfd408 \
    --hash=sha256:d8947001be83df1394050758ce0e745dd74fb134eef0a4b5124208dfc3a68c37 \
    --hash=sha256:deb9fde5c60e437ee4821bc9bc39ff31b42135c27e1dc61ef0a629389c1de62e \
    --hash=sha256:dfe9763530994147d9af1def057a5b9658b00e8f8fe8743d144d1e0911c2e454 \
    --hash=sha256:e105ab60406787da31fccc883fc0f733af1efd78f0136a4599692c4083a73d0c \
    --hash=sha256:e275096ea1e60cc595cda2836fd4a6c725d1125108b868be17f53684d164e2cc \
    --hash=sha256:edc3342adf8f697fc5f59c887a304356f147b397809440ed64e2fa6af2f50f37 \
    --hash=sha256:ee247f5c245c9a2fe7c8e2214e295918838e44e00a45a6718451e4004219e767 \
    --hash=sha256:eef4c2f3423810b3070ab391f85436d2f8bbfcb286ac15cbc73190b3563b1f1a \
    --hash=sha256:f21e8a22c8605750c7af886bab299a363721264061b4ac0a30efb73cfd58efc5 \
    --hash=sha256:f265528741e048bce55c3463ed721fb0aa45a5888d8add8cfeccb3035451bbdc \
    --hash=sha256:f2f9bd7f90c64fe89253f0a2c05e3c4856072660429ce8831b4235bf29403a67 \
    --hash=sha256:f785f6161f202ab04d8ca194158968798e480ca058943907972da5f12e2881e8 \
    --hash=sha256:f9f6143a8c75945eb960d9eb98905a441394abfa24afaae239d514ffb2586480 \
    --hash=sha256:fa8f5efb344d6908a1ce62f4a24e2e5780f825d6f53f5f50ec5ffacac72936cb \
    --hash=sha256:fdd28f912fccfec1846a94e2e1e8f9b0012f557f0c46fe4f3eb0d7a87afcf90b
exceptiongroup==1.2.2 \
    --hash=sha256:3111b9d131c238bec2f8f516e123e14ba243563fb135d3fe885990585aa7795b \
    --hash=sha256:47c2edf7c6738fafb49fd34290706d1a1a2f4d1c6df275526b62cbb4aa5393cc
face==26.0.1 \
    --hash=sha256:8183d94bc248baaea855a9f8445f97a22a9988908e60abddccc6e251da77c4c6 \
    --hash=sha256:ab0a83c37c9789dce658a67a9a80eafaa113c9ec37c5a9d950ff5480542a062d
glom==25.12.0 \
    --hash=sha256:1ae7da88be3693df40ad27bdf57a765a55c075c86c971bcddd67927403eb0069 \
    --hash=sha256:b9f21e77f71a6576a43864e85066b8cc3f0f778d0d50961563f8981377a6dcb1
googleapis-common-protos==1.76.0 \
    --hash=sha256:59e13344a9f3651aa201a03e2bee815a3bf43a4baf1f9ff8a9b62a840ce25fac \
    --hash=sha256:71db0e44a1d4c2dd024ebad44ca67129cc1e2892e4861df466764749d5ef8642
h11==0.16.0 \
    --hash=sha256:4e35b956cf45792e4caa5885e69fba00bdbc6ffafbfa020300e549b208ee5ff1 \
    --hash=sha256:63cf8bbe7522de3bf65932fda1d9c2772064ffb3dae62d55932da54b31cb6c86
httpcore==1.0.9 \
    --hash=sha256:2d400746a40668fc9dec9810239072b40b4484b640a8c38fd654a024c7a1bf55 \
    --hash=sha256:6e34463af53fd2ab5d807f399a9b45ea31c3dfa2276f15a2c3f00afff6e176e8
httpx==0.28.1 \
    --hash=sha256:75e98c5f16b0f35b567856f597f06ff2270a374470a5c2392242528e3e3e42fc \
    --hash=sha256:d909fcccc110f8c7faf814ca82a9a4d816bc5a6dbfea25d6591d6985b8ba59ad
httpx-sse==0.4.3 \
    --hash=sha256:0ac1c9fe3c0afad2e0ebb25a934a59f4c7823b60792691f779fad2c5568830fc \
    --hash=sha256:9b1ed0127459a66014aec3c56bebd93da3c1bc8bb6618c8082039a44889a755d
idna==3.20 \
    --hash=sha256:a7db850025b95ded1eae8a46181a1a6c56c92c96f0e2b005d9ff8dc0210cab44 \
    --hash=sha256:ab7ae7122974553370f0bdb919e1a960b2cd1bc1ef0276416d896db81c14582c
jsonschema==4.25.1 \
    --hash=sha256:3fba0169e345c7175110351d456342c364814cfcf3b964ba4587f22915230a63 \
    --hash=sha256:e4a9655ce0da0c0b67a085847e00a3a51449e1157f4f75e9fb5aa545e122eb85
jsonschema-specifications==2025.9.1 \
    --hash=sha256:98802fee3a11ee76ecaca44429fda8a41bff98b00a0f2838151b113f210cc6fe \
    --hash=sha256:b540987f239e745613c7a9176f3edb72b832a4ac465cf02712288397832b5e8d
markdown-it-py==4.3.0 \
    --hash=sha256:7aa1511a46c39138de78d9eba92ce47e63124d8003fc98b3a351909e04239efa \
    --hash=sha256:91a58fa5b72c71a40cf7177250fd767480d7a2bb3ac426ccfb76fb90305fdaaa
mcp==1.30.0 \
    --hash=sha256:445414625fce5c295faa505bb11bacece661ab6f4028d57c935db57820b7a3e4 \
    --hash=sha256:666edb5009503e1047c9d60346a756f94b261f05cc2625f23d41c728ffc484d0
mdurl==0.1.2 \
    --hash=sha256:84008a41e51615a49fc9966191ff91509e3c40b939176e643fd50a5c2196b8f8 \
    --hash=sha256:bb413d29f5eea38f31dd4754dd7377d4465116fb207585f97bf925588687c1ba
opentelemetry-api==1.45.2 \
    --hash=sha256:2cbd737377e710ee740d261c94e93fa0f08e6d037c18f17513cc0a2d94479a34 \
    --hash=sha256:d7b0008e21e5fd61cbe7a7f34ca3b6905a78ab677d9bc395e299359c75cda6b4
opentelemetry-exporter-http-transport==0.66b2 \
    --hash=sha256:66d6ed810a515432c8891da9a834464332fd70badeca45bdeeae81b4280c903b \
    --hash=sha256:fd5f5b490c099acda1cd7b909d5e8981436bf18cc8c6098d302d114c271720e9
opentelemetry-exporter-otlp-common==0.66b2 \
    --hash=sha256:06f5a9b88638e310efa1f1d206cdf6b75393e112aba4e174a963416192bd1028 \
    --hash=sha256:ace86efb75489f925f1ef809856ae5f0c7db534e4afdc624530222228b1236a5
opentelemetry-exporter-otlp-proto-common==1.45.2 \
    --hash=sha256:af483b24217028892f017096731b794b196b785025d2e6808874720fd0b05a80 \
    --hash=sha256:f1f2806f3f28ce7938033823e50934fcd91595a39de38e69a28a51e19f40fc6d
opentelemetry-exporter-otlp-proto-http==1.45.2 \
    --hash=sha256:5984a3fb46bc4628e4e2b85d4a6e72637e03962aae6cf372791137768a4ad939 \
    --hash=sha256:6e4d025138829d0ee57946930c2ccad6491ad4d92a958e9c7eea69278fe60cfc
opentelemetry-instrumentation==0.66b2 \
    --hash=sha256:02b094150e53b76f5906d75e628dbb3833bbc6e62fa109b5c7ba0c081865e923 \
    --hash=sha256:fa9ccfdab147a14af8107d19ef0a7b5015675273c5adced7a1fc38f28b42ec4c
opentelemetry-instrumentation-requests==0.66b2 \
    --hash=sha256:b0ba903a0bd7ebb234c8b32d3d957efc4061ba8571916558dc3f3dcdabb5e5e1 \
    --hash=sha256:bcfbdc3ff3ec8524044908788f0e7f3c25e219053b496fd9926d75f8d7c7bc96
opentelemetry-instrumentation-threading==0.66b2 \
    --hash=sha256:512e0d4b568eff36ca15a977b507ddc1e64a38f93dbcafa4e701b3555b066991 \
    --hash=sha256:647480ef889595d577fea66d0cfcec395cf5d89888bbe05ca9919355797c85a3
opentelemetry-proto==1.45.2 \
    --hash=sha256:03a7ca1b43f89fd5b965d5975902bb2515c0c86e2428b456836e9a6149c6235a \
    --hash=sha256:bd8d23cf770605b0af9b7be2071d26a464fea289d35429abfd2a66226114ad64
opentelemetry-sdk==1.45.2 \
    --hash=sha256:7eec4de13dd21ff3a1670dcb0e02079e692736f94d733dfdce5af461d884248d \
    --hash=sha256:ff974ea70ee4f1d51e2ec152db37c2b626c7bf82bb3f7d86114fd8704e7199c6
opentelemetry-semantic-conventions==0.66b2 \
    --hash=sha256:4cbe61e5f9275d57ab31708446e7938ef4291ebbe6a7fca6f7a629c5acae87d8 \
    --hash=sha256:7da5f1a5dc4383eb66711d4d3d3e71824d9403ac1559fea021cc103c1a4c4976
opentelemetry-util-http==0.66b2 \
    --hash=sha256:7ba066ea609202e474679ddf1d0f753a1e6619bd206b36afaecba4bbb86e25d0 \
    --hash=sha256:c4bb5d6744e60353bcaa3e325bc529a1515346b51cb4d9c8e5b730579337e06d
packaging==26.3 \
    --hash=sha256:94edc256424af38762eb31306eed28beb9f0efc50a8837492c9d6fd6004aed79 \
    --hash=sha256:d7193f7c8e4e93f444fde0262bf90af30e16fa0ad0ad44cb553c87339b23cd1c
peewee==3.19.0 \
    --hash=sha256:de220b94766e6008c466e00ce4ba5299b9a832117d9eb36d45d0062f3cfd7417 \
    --hash=sha256:f88292a6f0d7b906cb26bca9c8599b8f4d8920ebd36124400d0cbaaaf915511f
protobuf==7.36.2 \
    --hash=sha256:497d0463ff3316681da6c0b9e8d06cb465d61abce00b613ab42226175644d1bb \
    --hash=sha256:89f23aa53c24553a2416fd4fd1ec06f74fa42b14b546d8883128813f775bbfd2 \
    --hash=sha256:912c1221170e16c08d1f086762f563dd61ff83c18b5fa6652952dfaded66f728 \
    --hash=sha256:a300819d441e078a5608c0d3c709796bb548136058fda017ae51d425b44fd353 \
    --hash=sha256:bdb3a345d48db958e6ce1f18e508beb0cc981d64f24088427549c866cd039f1e \
    --hash=sha256:cbc70b17ee27e28894c7fee8bb04be1abead49e936bc70eb60052531eee2079e \
    --hash=sha256:e11e1f0180583a2af89db6a2ecd9e8dc40aa6d2988ca175bfd0e6d12ea72d74e \
    --hash=sha256:f4fee11ec330d238b34a05c9b675f693c20415d1c5bd7d5320cc2f8a798eb9cf
pycparser==3.12 \
    --hash=sha256:a076f3f489b39b43ed13563a1dafe42447445bec2e294154ec5c57fcdda4c85e \
    --hash=sha256:f03387877eab82ce01bbdfd0ba7252ee55a90b1c708d5129e2ce915475cf1db6
pydantic==2.14.3 \
    --hash=sha256:1054f237f4d4733e5a30e1e2333bd33a2004ab9ab1510bd053a9a31bb48e232d \
    --hash=sha256:3f7b347782ab7e4cf4c798496ae3a82787d9f21ec12676a9c564355eeef8daa8
pydantic-core==2.50.4 \
    --hash=sha256:0001d6920e3a5d92758cda460d6dc9f918a78ad6d5d092f1c8b5395e6b775356 \
    --hash=sha256:0574866e05f6adeecc520d87e87dd06210c0a51706341f6ef8421572f5a64444 \
    --hash=sha256:09450778e3ab58d3f565899fcfbf6c82926e31af29e28e799d1d50941316e0cb \
    --hash=sha256:0af56dbf8822ba9f4efcbbfdc15478f8b6fb08f1609860cb50aa2cc8476b3c34 \
    --hash=sha256:0b059a7968b1911be5a2d9a8234827ab0bef9d1e465d4b42da525894143550e8 \
    --hash=sha256:0ec20aca2b067369913716847f7dfe5f4dddf16a46965b7a70bbad5defaaba86 \
    --hash=sha256:0f87ae9db5ba8d8de40dcb93982cf8dd544e6552a80d3345af51941cc2146b80 \
    --hash=sha256:1239daaf063e62213ca1f34d96663900bd7510c42a786e843fd328af70e46445 \
    --hash=sha256:13b6dd62b5279f5b9d72f3bf918a35443ee8bd549241d9dc52d79a2c3b6d7016 \
    --hash=sha256:15bece43a02ad543c621c8305e67dedb5f27d378c5ba741e5a2c36523f8ef37f \
    --hash=sha256:16902a147b3da4840612164a5e67947104d63e978f7a57c395877a5e26690b9c \
    --hash=sha256:1afefe44ec042fbabfb4483ea258c04cf75ff4ff328d754f09b321fdaa232aca \
    --hash=sha256:1de7be9a66fc8536770481ab64a05aae5067c725f2b29a09543af00e6a417b97 \
    --hash=sha256:1e20cbde2b6deb33a51d08cd168454dd9044ec7d4474056f4d98d63f51578783 \
    --hash=sha256:2039e323acee9abfec1fb5f661776e8965fe5928f3b7f8431900a774cba5c317 \
    --hash=sha256:219114f8dcdcbe4720d82ef016b1287ce5a0a67d7c69ca61524eb72e82aac344 \
    --hash=sha256:22e874666bdbd96d6bf629d32cd8ab376fedf1fd62585b52a42b9fa9fa6c20b6 \
    --hash=sha256:23a9ba564b2db709ff16eca990992ba95a19069972b34bff87c81d4b473cd755 \
    --hash=sha256:25e7e1080f9f7ce7cd9d114b31470ce912771bd02f38c824721d3c35d312abff \
    --hash=sha256:26cb012c4b8ca9f847bd0ac15978bd3d0f55b050bfbe6c47355edfc7e945029b \
    --hash=sha256:29358a8ca74e7d81158d14e2b10c904bd18773293ae3788716c0626fe0342347 \
    --hash=sha256:2980a701be88f9128a7470189fa3bcda5387f76c298a6f8e000fc29eb2a6f4e7 \
    --hash=sha256:2a60ec2a57ac3ef3767e526e9bf706ec75aa3d79c4ea134d9d4fcf7c62a297a7 \
    --hash=sha256:2f42584e5785385f681163a42506cab0d51295e17599a648396c52a7046c1372 \
    --hash=sha256:2f5cc5bcb94063fbbdfd285a2b302da34af07491337c10bb35de1d5220fa1583 \
    --hash=sha256:2f6767122b37c780bb756a720a4eef2bc6a050a0a1143428834b3cbc89448bd2 \
    --hash=sha256:300753f71c73302e218124baf995f00058e085cd01869bd9610bcbd0bd4500c1 \
    --hash=sha256:30d4dc35bc0eea52202a90b3820445ee0072c820241bfa710a623a078c9b267b \
    --hash=sha256:32a991aebd165f227b7c7c60bb9d66c2c7de9c24308552da264c9938fde0f8d6 \
    --hash=sha256:32d6dda86383645ec428ea64dfc277036f5cbc60a72238eab28b91a3fdb9a113 \
    --hash=sha256:33b21f69540a12c2053cd1d95766d8bd9667a3897f7c712a642de8aa37eb0865 \
    --hash=sha256:39f489ce31272073e6e146f6781690f9c1ee8c126836e6403361ef91154d89fe \
    --hash=sha256:3a48a5254d15a0ad050318bfc7a9566d4ec740118187e8f303e47a6840287eb7 \
    --hash=sha256:3b8ee2589a082739c522c1fe4be227412fcf108b903abb6672ae2f5570558882 \
    --hash=sha256:3de6c2a4df2af0ac9ab4dc1488746fe8b1a90e27955d870d9edda3187d20092b \
    --hash=sha256:3e0b395648c6cb871bceb2906907f255dc876ec425f2d5b024e129985cea8519 \
    --hash=sha256:3e547ceec1da7382f01f9e13963023e53367a71802c88778b21b9645a077cbdf \
    --hash=sha256:41b2cd8b29dbb5a4c9828a70f50d1abfc92011115c813213d3a91205c6f731b3 \
    --hash=sha256:41f4f8ae714e4fea1d635880f8a1af715ecf080eed4d13c5b04a0f3210f9c61a \
    --hash=sha256:474f7e598c7902165662a5d5160d3fce31037890a2975a9871ebf7c05862300b \
    --hash=sha256:477af785d1846e4e96bf56983b92ea7553aaeccdeb8acdaa55c7cee9eda0ae32 \
    --hash=sha256:49eb1241a969a5994db6880c18c012b6cbe2340343d8f529721571806583e500 \
    --hash=sha256:4c29b8f2d6417069bb1f257e6b9113f5d64dc2f554cc200ea90b4fe2c5cdb733 \
    --hash=sha256:4eb15be588407148ef5937dc8d9256a71f6b115e6cddadb7aa20b6ee384680dc \
    --hash=sha256:4eda7e3fdef382b7d4492745988a5baaf6953923a337f8b9dde5f76fa8afde20 \
    --hash=sha256:523466eba8ee10f7480f3c2057563145978011c583130d2cc01fb1e7af808e25 \
    --hash=sha256:57fa0a9490785139f1a4e4f43891830d55dfe4408845c0c9cb5eff4aeaf75f69 \
    --hash=sha256:5b26e5f1793b96cdc60242bf38da86ff24a27a708aa396214cac9b534bf571c7 \
    --hash=sha256:5bc1811ef2b4d4ba63e8e452f6e332b6374bd1d2cbbfdf66826c8cb1f71dd10d \
    --hash=sha256:5c074454dc6d4f6f4ba6561a56bf33a14db7651d882a5a5321ba3ae8868e082d \
    --hash=sha256:5c1013647be741647895c102831dcf79c34209662dbb683df9efb864417ed7d5 \
    --hash=sha256:601fce6cea9ddeaa85329e12e7f351def38d233075f42a3012b9c48071b02941 \
    --hash=sha256:6118e5a5550e36582e19bac1a403711a748f9f18251b054c326d3db02aaa7a18 \
    --hash=sha256:629eae995185540406e3635df5d5cf1d44f19ea240840b835d3f44541ff694d8 \
    --hash=sha256:6348ad12fa741bcc9c2f173e99fbf27cbc038826d8c31a4a7d836eca27878ba2 \
    --hash=sha256:65376dbe1ab4dbc768ca2b72b7c13993562c035f5925fd3bc7ff9c8c585c515d \
    --hash=sha256:6619d49a89a15cd04334f76fec530c155923bfc60da74ff5d815a52629e1aa6c \
    --hash=sha256:664e74848c2f5fc27db8505fe24e1ecd3ac669412913bf73d176916f86cc08e2 \
    --hash=sha256:67f7cc397e1d5556a801d1cba74de0d27d827eb242e6c036c0ca273c745414f1 \
    --hash=sha256:696613a0c0e7b2b35356e389ba4195ce20cfe7a2fc2e992c87d974d973eabec7 \
    --hash=sha256:6c5687b59b6ba0f663c4f2f15470f68507d6b45ccd3a19ee6d224f95cbee70d8 \
    --hash=sha256:6c7d7b0b596319e9ce79ef96ce57a14054a2eac629c0588a0539187a218be799 \
    --hash=sha256:70dbc9f83c41f37a4faa62dae5203853847223a891da446f48ef2efcfd5df806 \
    --hash=sha256:71395a43da5584bb70556f380387e15f845c0dcf76373c1afbfa0025737576ac \
    --hash=sha256:71ade6d2e445839350d589ff99bbddfde16f3f32db28da5c894a09f99c8b2a03 \
    --hash=sha256:71e03d2ea1a221d020cfc5b6cc8bbbedef23a06704c70fcf4d0afb42965b22d1 \
    --hash=sha256:7210398a1607ad607dc73196e575b3148b00a333cbb602ddbe1b60ba54554f43 \
    --hash=sha256:7472c39480ccc11dda69a196d1b7c7a6b48eb6594b77f05d945599d3e47f731c \
    --hash=sha256:7646353a5a7c553c04167aca628e2550b538f492765b03ccf34321a560acc43c \
    --hash=sha256:76e0065998159244ff4c097a6c05ff08019c6fbb6e597a85846e73044f0215b3 \
    --hash=sha256:789a6453e5ffd18a7ab6b8c3a0dd8403053829197ec258ecb90c604c21ffcc99 \
    --hash=sha256:789f88dea57841cdebef392b5d6e90444d767117e9ff2e0d9172df5c9de6690c \
    --hash=sha256:7ac2769a7ddd661e07e26c12220adc31b17014c48234b2a5a88993b8d4109e09 \
    --hash=sha256:817953730e4a73a09008b010c4a42396cefe799616a22df2ac21d3927b3080cf \
    --hash=sha256:83d2beac85b757bfc404c5c0612df51c4ef33bbb7be65cf4a96b4da7cbc4ff4f \
    --hash=sha256:86c7c4615634b5c57a79770f5b738354e45ae219a89949aeae84f19169a05283 \
    --hash=sha256:8923fcd49f875e8a0448d7223d1fdf1a9973ae2d1f20d4158753ceb8909facd2 \
    --hash=sha256:8cceae48ae7f94990c2f4e36291e9ec9868735e8b0f19e4489a17b0422338466 \
    --hash=sha256:92f8f63df729061bb14558ed740e7a222f6e2aa6c2e6a5bcfb4e706676562049 \
    --hash=sha256:930ad463d3fb7a340d323bcc496ec32dae469ec9974c29ff569f19806b6b03b4 \
    --hash=sha256:94733cb447c37b0ce6f71b39ca1288d5f966a084023a5617b4cc35a852586859 \
    --hash=sha256:9be1cfe715ecaa060ffd5d599ef410b94ef2697a0eed4cee562f788a2aa2175b \
    --hash=sha256:a0c5210d038418a115e7cf8706bfa611bd14add2f5787274dba45aadca3155e0 \
    --hash=sha256:a2f8716344bbbd10443391be0b1f2003b34949e3c4e6883005c2bc498ab6b64b \
    --hash=sha256:a4bb174bd65f795c39ad6642d9d5bdc43351b306b7d0a654ab0d0abb38be245f \
    --hash=sha256:a70d5effebd81ebd8e15a8aabdc7980832367b2b00c36543bac378977004cc80 \
    --hash=sha256:a9ee990bf2cfbd81574c5d4f9f6c9d480a14b5b43d2c4f2ca13f4c6f48089394 \
    --hash=sha256:ab2822bcdcefb54d1e8ca29f5e3ec3afe160fb794bb3a3a73b09d11ed2671104 \
    --hash=sha256:ad92d255a165cde5f9882ff69699eaf5495e0a1f32e97566bbbb80f11e46781f \
    --hash=sha256:aead3b74b68396bf0feab5d57e050b730ded7df55853c1e048a87e00aaf033c6 \
    --hash=sha256:aeb2e123cbf978a905e9f55155c1b8316fbbfa7cf64d04521fe174bab302d100 \
    --hash=sha256:aec3c2d741a8e3ee993de7f95f37afb51e31b169c95dbd29da4cf6688f340914 \
    --hash=sha256:b0cdb655fbd1562c2dfc9986f9103a106f7058cd0915afc6e656d4b1d73f3387 \
    --hash=sha256:b26f39a5be3cd91a2035818be3d0ffdf5282c3e1f5f53d3b80b7024021acee52 \
    --hash=sha256:b2f2d13239487cecaae98c9f4d5904ad0737643cdf8873c88ec6a78b12214f20 \
    --hash=sha256:b300a30304c4c6aeab03ed06809819d9eceacdd58441d3c7dffe41edfd006091 \
    --hash=sha256:b42f64825f5d750228f08318a9bf4d723b7ecb4c472aedcb3013c3ec2dc1f949 \
    --hash=sha256:b67d38e8bb0ade7e6e84575e4bb153fab35b122458077273aeb08fdf12be9d2c \
    --hash=sha256:b867f9fd183d76977f810c626d539265183c25b2284762893a31e8d6cacc81c0 \
    --hash=sha256:b99bed995ed7c41515c11fe2beb86f8a6cc298e5537cae2f736de2f982f74ef0 \
    --hash=sha256:bd46bcc28ed85d3cf71581b42d90b4ebd1f2062f81879519fed209f8a4d1cfc6 \
    --hash=sha256:bee28aab5a580eec673f7b68dfa8dece3dd37bd207ef8d22fafe23a8e9837296 \
    --hash=sha256:c04e9d920e2674f54651fd260a15c5d2843526c73d5242ee4311325ddc9573b3 \
    --hash=sha256:c4c5a1770ecfe8bdb6c6f09f8d81ea4de04f7efb012fac1efa4ad315dccc1fd1 \
    --hash=sha256:c733087ecf7dde06b1d071679bfd5f3ba03266ba77814c1c7253bc48c9adedd9 \
    --hash=sha256:c813ada7a651193acda85b6bc1cf12abd4b37cd25c7c6a75d7183512cc374969 \
    --hash=sha256:c81d98e27d9d9261909dcccab1ba5d6ea1c98b0bb9470e368604614fd1d36ddd \
    --hash=sha256:c81e35862aced259177a537ce1a6264c3a97bae1ced184ca9dc10ea754563688 \
    --hash=sha256:c856e439a9d54d514e81a7131229ba151cdf81df7c408e0f6c89340e5003dfe2 \
    --hash=sha256:c9e70012926e97069cdd09221861aff412aa94e4cac2e019055cdb79485b150c \
    --hash=sha256:ca83a32b2b41653d89f09a3d22b770bca96da72273bef8f7a68136bdd1e8b823 \
    --hash=sha256:cbf0777d54672990b10cb8ca9b0523499e182d7e2ea39f86b138519a902aa601 \
    --hash=sha256:d49127f137f871cde3c5650af33bbbdcee02679dae76e020902fa106f522b8ae \
    --hash=sha256:d690121e80ab16e623415351ab24713534d4e500b3cadff216409cb6826063d4 \
    --hash=sha256:d6a166978f22f10cb91413f70519861605219346decf65bc79008f9257c94afe \
    --hash=sha256:d6e3485a5e5c01fb5339c1ee3d4b9e21e2135a2a9d44caafb71acd994487ee7c \
    --hash=sha256:d7d406709ae924cf0b08b8282ca2f0e1c90526911d93bc040557cbc83b74c55f \
    --hash=sha256:d8201c9f9035520cdcc7dcad383b039ec8123969b87e01cf27c3dd883c02313b \
    --hash=sha256:da779ae50b46f3f7d1e1b5f362fdc0ad376a49fd55f6f3122dc2b6149936cdf7 \
    --hash=sha256:dcf2c7eaaa4cafe8e49b017e5bb49e76e084ab6f0cd712ee4019c812b5cf68b8 \
    --hash=sha256:dd8bed00731a21e3106e5dd6bbffb6c775a2c0bbc7c0c9face534d830057bdc9 \
    --hash=sha256:df1c174796cd63eb6b139f7daf783affe1f3ed659605850e843b24764c21bfc5 \
    --hash=sha256:dfcf6e51000b34f7026322cd9ea9bc340d745637e27e0bbc22f504b4f6b967ee \
    --hash=sha256:e498900bfbf7ddddd862f810440c09e9b81674739e8a11d619b40906dccd4a9a \
    --hash=sha256:e512c75ec5cf4475c1aa50ad975ecdf253f4963b06e152e1a11edd6de4010753 \
    --hash=sha256:e5bd109d095aaae989a0463d5ef0fcc43e9ddd5de125e656d3c119a79e466380 \
    --hash=sha256:e6b4b08d09054310a4dc389fa61ee22a7a5a292cb23ab8a985136ca8828bf924 \
    --hash=sha256:e6da138a1ecc1341c8b788a5ee822670b03788e1f5decf7af9d461de6e508b8e \
    --hash=sha256:ea2f61b0bc12f3592288503961b764579dea0658852d96a0b3d823614d808821 \
    --hash=sha256:ed9c0b6f236648dbf30d57e9f57e1f74878caafa04833a19f529b5ba5164b7a8 \
    --hash=sha256:edbca8789fd10f0de534b660a6b4c71f1fd18039679c918dad392ab044bb37e4 \
    --hash=sha256:edc17549ab592e33cfcaf285f047bb75fcd98f608aa9309af1187fd736ce9641 \
    --hash=sha256:ef8a9ddb2e2a4eae4abb72dc0710eca6c2726779b0664bd10c3ce9fcfaed8c4e \
    --hash=sha256:f08ee8248aad2d054e5bc4c73554d4505464698f6d754f16198dbc5764e9821d \
    --hash=sha256:f1d62fb172db35c6478c9323da34ff37d1f3d37d7d44337a9d94ba8c583e5730 \
    --hash=sha256:f8fd23653a252cefabea11cd041efd7b80bdf403e43a36dea53f9cb0aaa21f0f \
    --hash=sha256:faa4e96385c820ce9d7f7a623486e23d4134ae3c9ba2071e44e0ab5a5a5002c4 \
    --hash=sha256:fb2bb5b557080da398b866408117d98fe9731a12334afd0cdff221b458cdc5dc \
    --hash=sha256:fc04affef30be98c1f36f0c422a4061ef618fdc1dde79f5ad5458dd496fecffa \
    --hash=sha256:ffb616d8d55965839670301dc3bae3abacff560a7e137a89056058a8a9da4d96
pydantic-settings==2.16.2 \
    --hash=sha256:3dc08ffabed2bbd5dc2dd55ead7b78b4e4c5cd776aecd04310db5f1224caaf46 \
    --hash=sha256:8d523e5c129b097686bde019bd6109bff53f4c8c3f63f1ddf9933ffa42e5ab4f
pygments==2.21.0 \
    --hash=sha256:2363c69b61c4a97c838da3b130dcd6468f4848992b21a82f2a63ec34377137d9 \
    --hash=sha256:610ca751c9bc2492b38eb9a38a7fbc93edbbb2d7182edaf34e66ae493dee5c8c
pyjwt==2.15.1 \
    --hash=sha256:42d59d631f7768a1028a64c7ff581a9bf7519804daf91fc5b6c56e30eec5e193 \
    --hash=sha256:4f259e80cdfb6b3fc18a7de51fd1ef9ec79652f25019bae68975ca2468a34df8
python-dotenv==1.2.4 \
    --hash=sha256:42269a8a5b3fd54ffa6f3d84b18abed50064717576b4ecf03dc4a55d8aa04fdc \
    --hash=sha256:f0d53e69935a851c0dcc78f3ab7aaccd8cabef0b92382b576b824212902873c0
python-multipart==0.0.33 \
    --hash=sha256:8f16c07b36add9da6b2ee87d3efcaf0a45a6de9c3d0a5dd94e9ccf7675a7bc45 \
    --hash=sha256:b8112424a6abd162ec08d390565dd113ad699f2fe6fef3c987b8bbcbfe9e390d
referencing==0.37.0 \
    --hash=sha256:381329a9f99628c9069361716891d34ad94af76e461dcb0335825aecc7692231 \
    --hash=sha256:44aefc3142c5b842538163acb373e24cce6632bd54bdb01b21ad5863489f50d8
requests==2.34.2 \
    --hash=sha256:2a0d60c172f83ac6ab31e4554906c0f3b3588d37b5cb939b1c061f4907e278e0 \
    --hash=sha256:f288924cae4e29463698d6d60bc6a4da69c89185ad1e0bcc4104f584e960b9ed
rich==15.0.0 \
    --hash=sha256:33bd4ef74232fb73fe9279a257718407f169c09b78a87ad3d296f548e27de0bb \
    --hash=sha256:edd07a4824c6b40189fb7ac9bc4c52536e9780fbbfbddf6f1e2502c31b068c36
rpds-py==2026.9.1 \
    --hash=sha256:00ba2d8c7dd4ee537978ddf4b3fbd712bef2d8751603f7f3146b3f4287768e25 \
    --hash=sha256:01445c8d194aa032a08e944f16567672da1c62dbdbefd8b6d0693032e290cf68 \
    --hash=sha256:028ad274ea951dac64491b5d1e65712a4aeabfdbdb9fccf797b57bd899b0c495 \
    --hash=sha256:0483515261947e4e8b8e1375bf7463e7eb6ccfb3d86e7b554d90cd5285f20f32 \
    --hash=sha256:068c37bba854ec2fe42f7365c640af11dd9895890ccbf2df5070d0c059bd7f96 \
    --hash=sha256:074a4d198bc34d9a8ea425114fc3ded6d11ec01f6a314a8db67454a5152d8834 \
    --hash=sha256:07deecbfce94c78473018bc7d10b337cc651d12df87a1eb2cb3e4024bc9c33d0 \
    --hash=sha256:08dae4a4095150a7c4545a1fb40b98e1ab1744fbc2770d92c977b9dadaa49ab6 \
    --hash=sha256:0da298fb372dc192610a4b9ecbc68a0cd8b675bbbd1fc519d01b41cfd658333e \
    --hash=sha256:0f045bb053c9057720d72c56dffe30dffdc05997b2897a827b9325f0ab6623fa \
    --hash=sha256:10e208f2425d973938afcd56e28a7c4be32e27b6a60b5d381f49fb9d8acf9759 \
    --hash=sha256:136a1c3fe4402b7008bc81cb62ee538481795b61a7e83df88dff3b3f02b726ff \
    --hash=sha256:159a7aab5c5e8b112c8830f54717ce56da1252ebdbb526f5be2df2309280b9e7 \
    --hash=sha256:172e47169583f46ce118cbec68e6795d0da0f4606b488b6434f8276bca0a058c \
    --hash=sha256:1c2d1f6da5128eabf34e963d7163a818846075a52568250d006c4c953b40f903 \
    --hash=sha256:1d55198263bb51f557550c6ed2e6d1cb6a6fed6eb5c9120b741c5926bef8a45d \
    --hash=sha256:1d77b649e6f7cdf12ca5c2a98dad0ad37f9ea9b6f960408a92f0cb12bb3d04d9 \
    --hash=sha256:1e8d4d79d828299bf44a55db22a9388ab967b49d17132c88eab0f4360b48da8e \
    --hash=sha256:22ffd29a63d71fb1b81552c21f2c2b734949b7ac751a9be70675a939a900839b \
    --hash=sha256:2693b2728bbcc48d09a981a356954b0c47c53ff25b545856f28a889ea619f69a \
    --hash=sha256:270bdcdaac5d5b6f73c5e22e7e135c7f2a50e789f71d9e241d5be8d90026e19a \
    --hash=sha256:2711d29b653b3bce48a63d18b9c6b53274669e6d6c4094dddeb4d9a0e45128b2 \
    --hash=sha256:2c16ab111bc27c646ba8aa005d0527754edc538ebb636f0b1bf8e244b48d1945 \
    --hash=sha256:306ee1850d8105b5baf977e78d45fcadd12c1a54678d614c9baf217708446e91 \
    --hash=sha256:3231c4c0e521dafa5be0c9f114ee2c2ad46650836f2d72caa86801950c3e7044 \
    --hash=sha256:3890a6aa36e6baa53d5258a2a25d3ef8b37ad165a6ab27a892d7c3e3a432cd69 \
    --hash=sha256:3a72c11530d71abfb66c8d7696a2f86c43e63fca8b948f1a784ac490f4ec688e \
    --hash=sha256:3b5a6f40f0a1486b4b36c888123afc67acdbd9f33235927acf5ff295429a0ba3 \
    --hash=sha256:3c91c210ae7645626c608400e3519b4a642f837cce09ca830db3beb2e9f274d4 \
    --hash=sha256:3cd182d7291d29b92c521a0069d9c01ba6193628a9a105531d11b40a6d731a33 \
    --hash=sha256:3e524c7874ac72884d28e16dd5b8d839fd09e0fe76b020d3fbca23212a7b8c52 \
    --hash=sha256:3e93b2cd69a9830be33e03945cd7cda940a0a8bfcfbff41d6144f0cb0d3d8bd9 \
    --hash=sha256:3edae8c5ddfdb6985d49ae9d150516e5076888879022f91a26c2de9276ce0bdb \
    --hash=sha256:3f0e9ac28fc067d4d34b88ae43c48e9489455c97fee9633d851f7eeed5a05d35 \
    --hash=sha256:42e75466f83cd43f6026c81eab74246efb2bdadafb307b85700632d06c68f299 \
    --hash=sha256:44b32a7c4f0da3d28af31c259e38ddcff096f855e205ed0671d02fcf44f1ea1c \
    --hash=sha256:457866b85daf5034296666168b84a69e0b2e89dc4f1af102b46f6448a60b9063 \
    --hash=sha256:45bc6bccf78b20fd834237d18db64965d7ee68ba7f60440a26c7ab71e7b8d51a \
    --hash=sha256:46d80bc76b51a6c24f9944368c28d38b8bcbcea1da4f2f8d3ebc31a67e8c6ec6 \
    --hash=sha256:4793ef7f78268b124b73fa933440f01d258bbae01de9fa53e9080c9ab0425a12 \
    --hash=sha256:492e5e428cbe126221611f47e068f01660352feec4ad18bc0f5ea9b2ae88fb14 \
    --hash=sha256:4b26b03d9d2658ee2fa234f8f4f19f38a09773fe5261028025032e26d4d35af0 \
    --hash=sha256:4c0d2cb595a420b34d5086db0add011e26e2c09d6a024afbac4228bf8f863a30 \
    --hash=sha256:4cfaf02209061880210819934de2f4f6aa83dc04dafe6770276acc240a56da31 \
    --hash=sha256:501909f2e4a1e2dee528ef766fe3c469060ebc17e54a8383d404ba07a81a6f02 \
    --hash=sha256:50906f5aea24b5a865cbd0a589698288631d9f3a54c3a937c83aefa95a0d14af \
    --hash=sha256:54ac2158a6f96cfbabff0b2eedaf94b90c5ec7ca8317fcadc61e1c2b2e0ff6ef \
    --hash=sha256:56c6952a9b15047466d0c2347c446a761d4527f89976156341e68f0ce5cc08b0 \
    --hash=sha256:56cd8b3f77d7b6812f533b662186a1f28316931166ddc00fb893b1b0db7e9888 \
    --hash=sha256:57492a550a1d88d29d003247e5f78dd8cf04a701fac0e4c8db8745a6d2504e0a \
    --hash=sha256:5943980471829f6de242a20b109de3111ba6b77e3af0ffc587028ac854b05e6c \
    --hash=sha256:5c6ee90dee3e85e055ddfd502d611643d9b0fd94c818220bda84ec3dacd9b27b \
    --hash=sha256:5c90e7fa02e8f5de0d10c17595c568ada48c5302e749462c0ea1a4c362111a86 \
    --hash=sha256:5ce8943f79c2210f7abcc28e86367b03b28d95027fd01c46d2472373ae70c86f \
    --hash=sha256:617f59cde379b4f648a09797b7f683d04b90a46344cddab85639da5aff0f5531 \
    --hash=sha256:6307a0da524939decb8ca4a3933b8ab62525794411d6984fca6726e732804af6 \
    --hash=sha256:684fd492fff4fead00587544e059be2bbcb6f93454f21fa2a91b66fc7508be82 \
    --hash=sha256:6b5b393eda5ea42cca1c1a6665f2a4882b4fd5d1777e41ce0545a107fb008c9d \
    --hash=sha256:6b723eb406dec5bc9ec516c73ab9c3239a3284e017f7eb89ee2b3258bd504fb7 \
    --hash=sha256:6b9bf3135b4ad5981df9a73d71a35272d650a2985ae9c2746357b24d59de2448 \
    --hash=sha256:6beb738155fe8ab8091afdfa5a3226b21c2b1593f1e50ebb90eb25b44dbc0391 \
    --hash=sha256:6c0dbbcc19735fe5f8b0a54c07659d154a9e69f47e15d0a6ab7299215daf62cb \
    --hash=sha256:6cdc537c8633d7fd92a82e2e0d2ab74320a3f63d5e59fb9cf08711e08fe151c4 \
    --hash=sha256:6eae33003518fd4cb4f83a218d5371469dd3001aa3b87128c005b07762f7fe5e \
    --hash=sha256:740d0a99cf9de0b17a3943388e9294a59becf75e7c43421f387bd3c7a9901f7c \
    --hash=sha256:75c38c50ab9aca840225d9a9a3810bf11d04bd5c1f186cabbb8aee56db3e9b15 \
    --hash=sha256:761fdae6728ceb99ab182fad2f0cc1e262f610834dc891aea1d1a2a2e634776f \
    --hash=sha256:7664419f27db41d4f1c43a78dccda7dd6e8ef2428df3ee01d0c2a07a6b071297 \
    --hash=sha256:76d3af9732d2dab69f28179b40ba2d87e2f1d5824b4a694780aa787d685e8f36 \
    --hash=sha256:78326f4cb4427a56ba4996c0762b63be45f06b85f086526420d2b3a66e40f84d \
    --hash=sha256:7868b85224291c6cb6759f9b5adb9745f486d226f62b16a614dd5a2a5ab2b35b \
    --hash=sha256:815d26356930846a40c7bc1366e7b1b0320ab8a063e66c11298a208bed0fd237 \
    --hash=sha256:8171b44a054e5c67fd748ada04187f1250bf35b95f85e52ab64bcf3331a923bb \
    --hash=sha256:821b2755db9194409254012f429c56643416fb96ef9be090be82ec8826b7f477 \
    --hash=sha256:837c6b305e26fe0f75b15c92cf3b2ba29e0ae19dc40b1c557b026cb426347d0c \
    --hash=sha256:839dde845559254f34885267c6878f60d61d5205180226d976fe488d45fa128e \
    --hash=sha256:84a6ecc0c940169190d2c23bd969debd48c94dbc855acd60188a68d71d421608 \
    --hash=sha256:8601470267d938bcb7f3ab1a336100af51a4fd5b6ed030ef52461bb3ef5e7e07 \
    --hash=sha256:88b5268892fde430d5531f95bc560b6efbbd67c929662c586afd729a96e7461c \
    --hash=sha256:8aa5dda18d39b6143eb24809d158f9252c88f402749b6f1b62a506cc7d96cc35 \
    --hash=sha256:926bdd3e3b5998ddf70cc64bc8cf57209571f9044542913afb673799fec77dd0 \
    --hash=sha256:96beca19ec79de272e8668585380ff9092c47077c1d7a1e098e00bbd921f4785 \
    --hash=sha256:9a0460d43603d1fd9ef59c30278531e15d78581721ddb538fa560aa7817ea4ad \
    --hash=sha256:a03d57b86d2a51d0a66c92177e2be154ad015f357791d306e714569999cdb4cc \
    --hash=sha256:a36b70596407634ca82d4b989a3729074a008537a0522e4c8046a67c729103e9 \
    --hash=sha256:a3a52a3ba86436ab3aef510fbe21512abc2ddd1993005dfe50514bd2284ef025 \
    --hash=sha256:a3dbc5ed9514908d5046107d7b1346bde71eea61de6e0e4919c19354f97e769f \
    --hash=sha256:a431156bb41865fc14cd5d79bb9d7bbed83110b0159e34e62ae30951f96c0009 \
    --hash=sha256:a575404ebc9cf2e91edd32eaf570ec1430eb900d4f56724ba7dd4bc1fc9c176d \
    --hash=sha256:a5cf77eb04f20b720be95265a3e00eb2a14814074255cc27069c551b2db53118 \
    --hash=sha256:a8763f20692da7df39b0afdd1ba3042b004c50a45994f76c2d9a25641f7673db \
    --hash=sha256:ab4b2fda7c2b542f7f9d886cc6a838c5079d2b76f72e6081411faba11adde2c9 \
    --hash=sha256:addeda51556dac7c1a2f14cda62db8b621cd12afba3091d03a96c72932387eab \
    --hash=sha256:b242c27c8f836305a4a72df9cdd564386ac57b807bd252a063223331c9316b37 \
    --hash=sha256:b4f062343e7ad3fa94f2c66e5ae667dee47ee74dd41a9057c4fbe163236a123d \
    --hash=sha256:b5b8b0753718d258fd454283fbd57e14545d3b40583fa672e27cb4f987626bcc \
    --hash=sha256:be3e47e2d91aa3942ff9bf4077a505226005abfc39b6f7554a91c1b9393986b9 \
    --hash=sha256:befc2d6a953e563f8a7bfd87a42c22ebf8a3e980dcb7b6a4d17b70b0e914e8a3 \
    --hash=sha256:bf35d0568abda97233239ce32896d3ad53fccc537832c104e30c94aa5fb93569 \
    --hash=sha256:c933c6678c6f116ff8af47a4c6db0868b8ace74af0343016c0ef00f00272ea69 \
    --hash=sha256:c9d1aca01f49170fdcf5c92761b1fafe97f554b721ca4570c5949fff778f0d4b \
    --hash=sha256:cdeaa99ce822dca76cfb1b993e9120c5ea212f2eb66d48950ad63c349668a018 \
    --hash=sha256:ce4d4f52e2a4324396caddbd45a97d8d7be5f42edd25d2355282a9c34f9b2f7f \
    --hash=sha256:d1028417bb44037eb3069c1009bd7b7277212876cda22fbe565b0bca9fab6d2c \
    --hash=sha256:d151e148117294133bf8af7eeace085e7e87432db15ab6adf640330298a47f6f \
    --hash=sha256:d7841166b7fa64c9c56404617ae4341448847482d45933b13135d26c130519e5 \
    --hash=sha256:d7fca4eb6df565e2a928f1c7dad92d27db8f9df0f449e76423ed5d7e713ed445 \
    --hash=sha256:d95a354e02393eada6d7351184671aced9d4cce109dabf927cb7aa99624352a1 \
    --hash=sha256:d9edf30457d74eebfd76b045535e36f1cd89062566a128a0db2145ca042d787e \
    --hash=sha256:dbc2673f9223d420c91145599b3ba45a8a50c207d1976908e5fb5ddb0c9b9429 \
    --hash=sha256:e01b3c878c8641913e688edd1b3f08658c6783d29cf6b826bd3c0d1ae7a1ffaa \
    --hash=sha256:e21c1429e205828ea886a2293a4a2c8e01f4c25d9893ca330e97a6cf73f52e7b \
    --hash=sha256:e43d4a1f673e8a1cbd8533e809e02b4bf9d4f2280269bb640436556312121250 \
    --hash=sha256:e6d198bad4e49dd6732fbd636e2fc5c082f45c8cad0b4acb756b00c82c76072e \
    --hash=sha256:e6ea1cda8d8c688278430e4268a42f5e5da3bdd74578dfadc0820c3f1766ce83 \
    --hash=sha256:ea394a937f17a54c51239348bdbe2e3518124c8d4a8951ba04a311d3095bd18f \
    --hash=sha256:eac2f5dbafd585dfe31f86a23ebf0d3ba480a9d49ebc87947267b5608d4ea0cd \
    --hash=sha256:eb61be926bb81567c1f48bdc8aa22b9855048dc2efd53871f9f7e6e9a5632346 \
    --hash=sha256:eba5d173f7d5708b22a93815017a4611873ed54db9f268077c0dd1ed99cfc858 \
    --hash=sha256:ec450527cbf485e13c8d3602a54f428ab0432fdade0ede75efd74b735421c871 \
    --hash=sha256:eef6a03b0b6d08d0835ccfa8ec8d1bc70525e3801387567137b50c557695e6da \
    --hash=sha256:ef0d8c843e2827d6c120ab4687e9423fb1d893db1df27b7c1506615bcb9734a0 \
    --hash=sha256:ef6b65b03247c54692ad4fd9ee97cb772781927db72e3cb05e70b3db6d1ff14f \
    --hash=sha256:f3d6ed6a98cfd19155996605474982cc470d7601746a6439078f1a5a3fa8b050 \
    --hash=sha256:fce4b85234a0cbad67bf8e6e1201ee815d172c9aebad75f25645bc4d834f8e31 \
    --hash=sha256:fda1d96e542c37b6c804547dbf489c129fe7c97183a76a5ec275909ba1a063df \
    --hash=sha256:fdcd198979b4ecffcc1beba366a7fbcf4eb41243691a82fe52ceb0b902f09c12 \
    --hash=sha256:fe5ad0664ec772b02c45859041aa17655709cced7a31005817fbbbd988c25567
ruamel-yaml==0.19.1 \
    --hash=sha256:27592957fedf6e0b62f281e96effd28043345e0e66001f97683aa9a40c667c93 \
    --hash=sha256:53eb66cd27849eff968ebf8f0bf61f46cdac2da1d1f3576dd4ccee9b25c31993
ruamel-yaml-clib==0.2.15 \
    --hash=sha256:014181cdec565c8745b7cbc4de3bf2cc8ced05183d986e6d1200168e5bb59490 \
    --hash=sha256:04d21dc9c57d9608225da28285900762befbb0165ae48482c15d8d4989d4af14 \
    --hash=sha256:05c70f7f86be6f7bee53794d80050a28ae7e13e4a0087c1839dcdefd68eb36b6 \
    --hash=sha256:0ba6604bbc3dfcef844631932d06a1a4dcac3fee904efccf582261948431628a \
    --hash=sha256:11e5499db1ccbc7f4b41f0565e4f799d863ea720e01d3e99fa0b7b5fcd7802c9 \
    --hash=sha256:1b45498cc81a4724a2d42273d6cfc243c0547ad7c6b87b4f774cb7bcc131c98d \
    --hash=sha256:1bb7b728fd9f405aa00b4a0b17ba3f3b810d0ccc5f77f7373162e9b5f0ff75d5 \
    --hash=sha256:1f66f600833af58bea694d5892453f2270695b92200280ee8c625ec5a477eed3 \
    --hash=sha256:27dc656e84396e6d687f97c6e65fb284d100483628f02d95464fd731743a4afe \
    --hash=sha256:2812ff359ec1f30129b62372e5f22a52936fac13d5d21e70373dbca5d64bb97c \
    --hash=sha256:2b216904750889133d9222b7b873c199d48ecbb12912aca78970f84a5aa1a4bc \
    --hash=sha256:331fb180858dd8534f0e61aa243b944f25e73a4dae9962bd44c46d1761126bbf \
    --hash=sha256:3cb75a3c14f1d6c3c2a94631e362802f70e83e20d1f2b2ef3026c05b415c4900 \
    --hash=sha256:3eb199178b08956e5be6288ee0b05b2fb0b5c1f309725ad25d9c6ea7e27f962a \
    --hash=sha256:424ead8cef3939d690c4b5c85ef5b52155a231ff8b252961b6516ed7cf05f6aa \
    --hash=sha256:45702dfbea1420ba3450bb3dd9a80b33f0badd57539c6aac09f42584303e0db6 \
    --hash=sha256:468858e5cbde0198337e6a2a78eda8c3fb148bdf4c6498eaf4bc9ba3f8e780bd \
    --hash=sha256:46895c17ead5e22bea5e576f1db7e41cb273e8d062c04a6a49013d9f60996c25 \
    --hash=sha256:46e4cc8c43ef6a94885f72512094e482114a8a706d3c555a34ed4b0d20200600 \
    --hash=sha256:480894aee0b29752560a9de46c0e5f84a82602f2bc5c6cde8db9a345319acfdf \
    --hash=sha256:4b293a37dc97e2b1e8a1aec62792d1e52027087c8eea4fc7b5abd2bdafdd6642 \
    --hash=sha256:4be366220090d7c3424ac2b71c90d1044ea34fca8c0b88f250064fd06087e614 \
    --hash=sha256:4d1032919280ebc04a80e4fb1e93f7a738129857eaec9448310e638c8bccefcf \
    --hash=sha256:4d3b58ab2454b4747442ac76fab66739c72b1e2bb9bd173d7694b9f9dbc9c000 \
    --hash=sha256:4dcec721fddbb62e60c2801ba08c87010bd6b700054a09998c4d09c08147b8fb \
    --hash=sha256:512571ad41bba04eac7268fe33f7f4742210ca26a81fe0c75357fa682636c690 \
    --hash=sha256:542d77b72786a35563f97069b9379ce762944e67055bea293480f7734b2c7e5e \
    --hash=sha256:56ea19c157ed8c74b6be51b5fa1c3aff6e289a041575f0556f66e5fb848bb137 \
    --hash=sha256:5d3c9210219cbc0f22706f19b154c9a798ff65a6beeafbf77fc9c057ec806f7d \
    --hash=sha256:5fea0932358e18293407feb921d4f4457db837b67ec1837f87074667449f9401 \
    --hash=sha256:617d35dc765715fa86f8c3ccdae1e4229055832c452d4ec20856136acc75053f \
    --hash=sha256:64da03cbe93c1e91af133f5bec37fd24d0d4ba2418eaf970d7166b0a26a148a2 \
    --hash=sha256:65f48245279f9bb301d1276f9679b82e4c080a1ae25e679f682ac62446fac471 \
    --hash=sha256:6f1d38cbe622039d111b69e9ca945e7e3efebb30ba998867908773183357f3ed \
    --hash=sha256:713cd68af9dfbe0bb588e144a61aad8dcc00ef92a82d2e87183ca662d242f524 \
    --hash=sha256:71845d377c7a47afc6592aacfea738cc8a7e876d586dfba814501d8c53c1ba60 \
    --hash=sha256:753faf20b3a5906faf1fc50e4ddb8c074cb9b251e00b14c18b28492f933ac8ef \
    --hash=sha256:7e74ea87307303ba91073b63e67f2c667e93f05a8c63079ee5b7a5c8d0d7b043 \
    --hash=sha256:88eea8baf72f0ccf232c22124d122a7f26e8a24110a0273d9bcddcb0f7e1fa03 \
    --hash=sha256:923816815974425fbb1f1bf57e85eca6e14d8adc313c66db21c094927ad01815 \
    --hash=sha256:9b6f7d74d094d1f3a4e157278da97752f16ee230080ae331fcc219056ca54f77 \
    --hash=sha256:a8220fd4c6f98485e97aea65e1df76d4fed1678ede1fe1d0eed2957230d287c4 \
    --hash=sha256:ab0df0648d86a7ecbd9c632e8f8d6b21bb21b5fc9d9e095c796cacf32a728d2d \
    --hash=sha256:ac9b8d5fa4bb7fd2917ab5027f60d4234345fd366fe39aa711d5dca090aa1467 \
    --hash=sha256:badd1d7283f3e5894779a6ea8944cc765138b96804496c91812b2829f70e18a7 \
    --hash=sha256:bdc06ad71173b915167702f55d0f3f027fc61abd975bd308a0968c02db4a4c3e \
    --hash=sha256:bf0846d629e160223805db9fe8cc7aec16aaa11a07310c50c8c7164efa440aec \
    --hash=sha256:bfd309b316228acecfa30670c3887dcedf9b7a44ea39e2101e75d2654522acd4 \
    --hash=sha256:c583229f336682b7212a43d2fa32c30e643d3076178fb9f7a6a14dde85a2d8bd \
    --hash=sha256:cb15a2e2a90c8475df45c0949793af1ff413acfb0a716b8b94e488ea95ce7cff \
    --hash=sha256:d290eda8f6ada19e1771b54e5706b8f9807e6bb08e873900d5ba114ced13e02c \
    --hash=sha256:da3d6adadcf55a93c214d23941aef4abfd45652110aed6580e814152f385b862 \
    --hash=sha256:dcc7f3162d3711fd5d52e2267e44636e3e566d1e5675a5f0b30e98f2c4af7974 \
    --hash=sha256:def5663361f6771b18646620fca12968aae730132e104688766cf8a3b1d65922 \
    --hash=sha256:e5e9f630c73a490b758bf14d859a39f375e6999aea5ddd2e2e9da89b9953486a \
    --hash=sha256:e9fde97ecb7bb9c41261c2ce0da10323e9227555c674989f8d9eb7572fc2098d \
    --hash=sha256:ef71831bd61fbdb7aa0399d5c4da06bea37107ab5c79ff884cc07f2450910262 \
    --hash=sha256:f4421ab780c37210a07d138e56dd4b51f8642187cdfb433eb687fe8c11de0144 \
    --hash=sha256:f6d3655e95a80325b84c4e14c080b2470fe4f33b6846f288379ce36154993fb1 \
    --hash=sha256:fd4c928ddf6bce586285daa6d90680b9c291cfd045fc40aad34e445d57b1bf51 \
    --hash=sha256:fe239bdfdae2302e93bd6e8264bd9b71290218fff7084a9db250b55caaccf43f
semantic-version==2.10.0 \
    --hash=sha256:bdabb6d336998cbb378d4b9db3a4b56a1e3235701dc05ea2690d9a997ed5041c \
    --hash=sha256:de78a3b8e0feda74cabc54aab2da702113e33ac9d9eb9d2389bcf1f58b7d9177
semgrep==1.185.0+flitzzip.security1 \
    --hash=sha256:1a9ded19c7b1eba5d7180cfa7b4c6506cf083b418521b62ebe7685328625f680 \
    --hash=sha256:1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab
sse-starlette==3.7.0 \
    --hash=sha256:326416da2ab52e9a41b3f409d3ff897eda45aa68c9f3b7b17d0913aab8d219c3 \
    --hash=sha256:f1d3136caa12d129284fca3d2ded79bc9af943320b6472712955fea52a6d3eea
starlette==1.10.0 \
    --hash=sha256:478c0ab3b4ced6e82719849c118fa406f0278a3499c1a898cd15cd31bdc38ce4 \
    --hash=sha256:b8399098d4c1e3522734f7235dc79b1fc967f96cf139c81e0fa30479e0685f9b
structlog==26.1.0 \
    --hash=sha256:e081a26d6c373e6d201eca24eede26d8ffab07f88f477822e679183428d3d91e \
    --hash=sha256:f63a716cbd1b1291cf7661de7794b455acfa4c43c5bcf1630e6ad5ddc1adb3b7
tomli==2.4.1 \
    --hash=sha256:01f520d4f53ef97964a240a035ec2a869fe1a37dde002b57ebc4417a27ccd853 \
    --hash=sha256:0d85819802132122da43cb86656f8d1f8c6587d54ae7dcaf30e90533028b49fe \
    --hash=sha256:136443dbd7e1dee43c68ac2694fde36b2849865fa258d39bf822c10e8068eac5 \
    --hash=sha256:1d8591993e228b0c930c4bb0db464bdad97b3289fb981255d6c9a41aedc84b2d \
    --hash=sha256:2190f2e9dd7508d2a90ded5ed369255980a1bcdd58e52f7fe24b8162bf9fedbd \
    --hash=sha256:2c1c351919aca02858f740c6d33adea0c5deea37f9ecca1cc1ef9e884a619d26 \
    --hash=sha256:36d2bd2ad5fb9eaddba5226aa02c8ec3fa4f192631e347b3ed28186d43be6b54 \
    --hash=sha256:3d48a93ee1c9b79c04bb38772ee1b64dcf18ff43085896ea460ca8dec96f35f6 \
    --hash=sha256:47149d5bd38761ac8be13a84864bf0b7b70bc051806bc3669ab1cbc56216b23c \
    --hash=sha256:4ab97e64ccda8756376892c53a72bd1f964e519c77236368527f758fbc36a53a \
    --hash=sha256:4b605484e43cdc43f0954ddae319fb75f04cc10dd80d830540060ee7cd0243cd \
    --hash=sha256:504aa796fe0569bb43171066009ead363de03675276d2d121ac1a4572397870f \
    --hash=sha256:51529d40e3ca50046d7606fa99ce3956a617f9b36380da3b7f0dd3dd28e68cb5 \
    --hash=sha256:52c8ef851d9a240f11a88c003eacb03c31fc1c9c4ec64a99a0f922b93874fda9 \
    --hash=sha256:559db847dc486944896521f68d8190be1c9e719fced785720d2216fe7022b662 \
    --hash=sha256:5a881ab208c0baf688221f8cecc5401bd291d67e38a1ac884d6736cbcd8247e9 \
    --hash=sha256:5cb41aa38891e073ee49d55fbc7839cfdb2bc0e600add13874d048c94aadddd1 \
    --hash=sha256:5e262d41726bc187e69af7825504c933b6794dc3fbd5945e41a79bb14c31f585 \
    --hash=sha256:5ee18d9ebdb417e384b58fe414e8d6af9f4e7a0ae761519fb50f721de398dd4e \
    --hash=sha256:7008df2e7655c495dd12d2a4ad038ff878d4ca4b81fccaf82b714e07eae4402c \
    --hash=sha256:734e20b57ba95624ecf1841e72b53f6e186355e216e5412de414e3c51e5e3c41 \
    --hash=sha256:7c7e1a961a0b2f2472c1ac5b69affa0ae1132c39adcb67aba98568702b9cc23f \
    --hash=sha256:7f86fd587c4ed9dd76f318225e7d9b29cfc5a9d43de44e5754db8d1128487085 \
    --hash=sha256:7f94b27a62cfad8496c8d2513e1a222dd446f095fca8987fceef261225538a15 \
    --hash=sha256:88dceee75c2c63af144e456745e10101eb67361050196b0b6af5d717254dddf7 \
    --hash=sha256:8a650c2dbafa08d42e51ba0b62740dae4ecb9338eefa093aa5c78ceb546fcd5c \
    --hash=sha256:8d65a2fbf9d2f8352685bc1364177ee3923d6baf5e7f43ea4959d7d8bc326a36 \
    --hash=sha256:96481a5786729fd470164b47cdb3e0e58062a496f455ee41b4403be77cb5a076 \
    --hash=sha256:a120733b01c45e9a0c34aeef92bf0cf1d56cfe81ed9d47d562f9ed591a9828ac \
    --hash=sha256:b1d22e6e9387bf4739fbe23bfa80e93f6b0373a7f1b96c6227c32bef95a4d7a8 \
    --hash=sha256:b8c198f8c1805dc42708689ed6864951fd2494f924149d3e4bce7710f8eb5232 \
    --hash=sha256:c2541745709bad0264b7d4705ad453b76ccd191e64aa6f0fc66b69a293a45ece \
    --hash=sha256:c742f741d58a28940ce01d58f0ab2ea3ced8b12402f162f4d534dfe18ba1cd6a \
    --hash=sha256:c7f2c7f2b9ca6bdeef8f0fa897f8e05085923eb091721675170254cbc5b02897 \
    --hash=sha256:d312ef37c91508b0ab2cee7da26ec0b3ed2f03ce12bd87a588d771ae15dcf82d \
    --hash=sha256:d4d8fe59808a54658fcc0160ecfb1b30f9089906c50b23bcb4c69eddc19ec2b4 \
    --hash=sha256:da25dc3563bff5965356133435b757a795a17b17d01dbc0f42fb32447ddfd917 \
    --hash=sha256:eab21f45c7f66c13f2a9e0e1535309cee140182a9cdae1e041d02e47291e8396 \
    --hash=sha256:eb0dc4e38e6a1fd579e5d50369aa2e10acfc9cace504579b2faabb478e76941a \
    --hash=sha256:ec9bfaf3ad2df51ace80688143a6a4ebc09a248f6ff781a9945e51937008fcbc \
    --hash=sha256:ede3e6487c5ef5d28634ba3f31f989030ad6af71edfb0055cbbd14189ff240ba \
    --hash=sha256:f3c6818a1a86dd6dca7ddcaaf76947d5ba31aecc28cb1b67009a5877c9a64f3f \
    --hash=sha256:f758f1b9299d059cc3f6546ae2af89670cb1c4d48ea29c3cacc4fe7de3058257 \
    --hash=sha256:f8f0fc26ec2cc2b965b7a3b87cd19c5c6b8c5e5f436b984e85f486d652285c30 \
    --hash=sha256:fd0409a3653af6c147209d267a0e4243f0ae46b011aa978b1080359fddc9b6cf \
    --hash=sha256:ff18e6a727ee0ab0388507b89d1bc6a22b138d1e2fa56d1ad494586d61d2eae9 \
    --hash=sha256:ff2983983d34813c1aeb0fa89091e76c3a22889ee83ab27c5eeb45100560c049
typing-extensions==4.16.0 \
    --hash=sha256:481caa481374e813c1b176ada14e97f1f67a4539ce9cfeb3f350d78d6370c2e8 \
    --hash=sha256:dc983d19a509c94dba722ee6abd33940f7c05a89e243c47e907eb4db6f1a43e5
typing-inspection==0.4.5 \
    --hash=sha256:7f16c411e7930dc79596d42ab44672a3fe5f60eb34b781a1647e7872363120c7 \
    --hash=sha256:bc210535442b39e1bf2805e0c7a17dfd6a4ace760c84c7f7d16245d23a6b1c39
urllib3==2.8.0 \
    --hash=sha256:0cf3cae568d36aa9576b28dfb35f11328f1cb974ca7647d9475ebb86c75ac6e3 \
    --hash=sha256:63bf2ead4c879426ebf22ef2a781eeb4aa3b4ae798a0435506f8687fd5bb9b63
uvicorn==0.54.0 \
    --hash=sha256:505bdb0f318731d45f1f712071fc781a8981f6847a31c902c9f5e652d4f67faf \
    --hash=sha256:a2e33cbfaa0306f8e6b0c13e0cb89d7d7a2da3e62b90c66e18c33d9807b28620
wcmatch==8.5.2 \
    --hash=sha256:17d3ad3758f9d0b5b4dedc770b65420d4dac62e680229c287bf24c9db856a478 \
    --hash=sha256:a70222b86dea82fb382dd87b73278c10756c138bd6f8f714e2183128887b9eb2
wrapt==2.5.2 \
    --hash=sha256:01ace38a377198e0b981b027a46cbdb5502d0123bd39c1a0f60a83a5eab7698e \
    --hash=sha256:035cd71e2aadfc0ad366ab4785b49e62093370885ea4b527b61b308b7a92ff14 \
    --hash=sha256:04703a2a4eea122c3a6b3af89e72bbbaa20779e5c7199c3d06e3fcb6601bc7d4 \
    --hash=sha256:0743950d3dda9940e56f81f5334ba051c4fe2e1421e4e4a4ef8eb8fb86a90894 \
    --hash=sha256:08d1d7bcb7dd277b7b976fd914455c3c1088f5c101ac7469ae5a5b8c03be0a0a \
    --hash=sha256:092472b7b1494deef40dac5e9f6295013a9d51b112b5fbc4350f64dc2574e46a \
    --hash=sha256:0d7639c3287d4efcdc2c8837f1854d1ecf27aae761714ba3d95e61fe8eb48db3 \
    --hash=sha256:0fa61d2f1033039aa47f8f1b4e076ca3c9d0fc08e448c4b1bd06d8b59da89cbf \
    --hash=sha256:11655df8e17658a67628cdc97fe95d6b263e023213cf18067f21e5ec0b0285f3 \
    --hash=sha256:1433ddff7786f2d0d4096646530a7aa04de0e776715014b80bc289e874fd8538 \
    --hash=sha256:143a3f8b33984e35950ae5d0159be2bac93356b6f79b509af9941a4be64c4368 \
    --hash=sha256:18819c05409a161999be68da8e451636470c35f77e25c8201825a33a7d88c89c \
    --hash=sha256:1ad706a42b139ad7f03f32aed57da5e10fe8ed707e29849cfa94f1d49cba1405 \
    --hash=sha256:1c17ca5ce83c7145eddaa20073398ec2192dad65c8d8ff4d9b78fd2917c46a75 \
    --hash=sha256:217798fb0cfb31479a264f841b0242bc1bed1ffc70d233e8444a876cec57928c \
    --hash=sha256:229859aebfc909626ea6b5a3ae9523aba43c63fd828f876f2a813f4a5767726f \
    --hash=sha256:244d57e361833389278820e5242f4a364305f633572d9500d3a85f40417aefee \
    --hash=sha256:2594e0be4ee09b2f19828265a39df90e591def44215fe8c5b8d6b83aa4cc18b5 \
    --hash=sha256:269321b17467a10997cc6e14793bf1816e6ce488f9711c74b72552466d206739 \
    --hash=sha256:2861d50a4f330fa140ddc2a9ddee33f7e4f9bdb649a23dc9be8ed6310ffa47fc \
    --hash=sha256:2bf23cde96e0f771a6a2c68973c1ded45c9707f8bd519ede30ecf075f3c720f6 \
    --hash=sha256:2c17ec4310cc06f864799a4c37c1c716d5dcf05ceead2e63ca992a9466903b73 \
    --hash=sha256:32c0387872e67b9dfdd2b599bf31fe127e597ed8526c5f192cdaca57a491e9dc \
    --hash=sha256:36021ef761856bdbc10d5f3da9a95af93ef60d6acf9c72c8f849937ba2b902aa \
    --hash=sha256:3b6885250b809532a634acd56e360d57c201c1cdc75cbf2b5e106241ece6cbc3 \
    --hash=sha256:40e03506f09dbf4854fd69848e843dadd9b7fbbdd217837cb27b37fb8f0b5bc3 \
    --hash=sha256:40f8ae3eb1388763fd2e60b55e1d569f66e80552e02a333f3d2fa9139a509d1e \
    --hash=sha256:430070776fb30d925a7a1e13d68086e4731b63eedf4c43ee62fc4c8108920cce \
    --hash=sha256:450cc93f5a2d58d4a74d384d52db4b41d5728065c0057c9bb4666c6115f2a2c9 \
    --hash=sha256:459bb66cd4bc43e35cba1f1ab2bdfb9b507e0d8dc0ec40c93a060c9cb0c5415e \
    --hash=sha256:46cee4400437c9f33e755522be9e7ce6ebd097273f464eb6f57bee09787f0c59 \
    --hash=sha256:48fd5026977adb3e2fda292a6a796967b511935d23f97dc2ae1f127a3a8639d5 \
    --hash=sha256:4d5faf5c3e435207b3a51294ed5a00e5e17e3842442ccbbd864ee9bc0efc63fb \
    --hash=sha256:4e86f3543c67d72b4d4c08c3e351523c2d69cd05932df65937d79bc472e9d62f \
    --hash=sha256:51465dcbab69d9c02e8ca943befa1eabc37ccb07f9335c240d78a78330285a2d \
    --hash=sha256:53cf804402d49fa2c920a90dfab971a82bca67fb43e54adc7c3b24c054485b4d \
    --hash=sha256:550a597a9c0510fb8bd79864025225f4fc51717adb617191561295565337f068 \
    --hash=sha256:551cb49e88b3722faad780303833bc4fa70685fb1773270fb98b40d39d9fddbf \
    --hash=sha256:5726faa7342ba473041bc1a276486d232b42e3927d35427729b266b1b5ecaa42 \
    --hash=sha256:594c6d10b9cfb951a09f7338531a41d31194e7eee9dee206c0a8992421682719 \
    --hash=sha256:59b7e6d1dea7c3f38bab21954f587499c27c16ea537058eee4add6e4da1780ea \
    --hash=sha256:5ab31d929ca8b2b7bf9320ad2a927edfb1841609951a869a9b98723b285ffbc6 \
    --hash=sha256:61eb54e9540ea522c2c4752a57549a83d3c67e6704ed708403d28e067aaf90f0 \
    --hash=sha256:62b339565cfdfcc0ba71c527b4ad13ac9de25504d474fa4ae5db95d1c7e4c6a2 \
    --hash=sha256:73d432588d1e0a8fcb88d46ef2733e848ff0c3e14111a0420c77199fd2a8cd30 \
    --hash=sha256:7a7efde469ad904b8e05f98c76d63b437f4756c30ec7b9136bef02bdb5d1b14c \
    --hash=sha256:7f89423965b23aa62a90bf21c20353056a829ca9a60c01fde9aec9876c99392e \
    --hash=sha256:7ffa0be31f651da63ee51e5b74701339feac1860b561a985c7b4869d4600e800 \
    --hash=sha256:80eec154f8ce6d26a553481772f111a064091b7e37700c690e0024921d57c569 \
    --hash=sha256:81bdf0bd141d9b1706a0751b2ee068c7afe6be4042712d427b32b3072d5c40b9 \
    --hash=sha256:81e685c7662fab9958a852b9c86f3b5b8eee45d047a2766d6c23b63ad1eee423 \
    --hash=sha256:84619ca6b6f67a7dd53754ad402cafceb4ddc9d8981f144f62718b783f05786e \
    --hash=sha256:8581eab7cb0a3bc6e8c8f64f853a1a814664d71f7ca74efb3011b4df2a40314b \
    --hash=sha256:858511731d6ede4217960c5fecdb5ecbf90e306dfd93b837395658d61374a498 \
    --hash=sha256:88f982c2bb306732271aa15cded4002ce28b5d9023de9d11e927da4dcf65e441 \
    --hash=sha256:8b039b3a296762db1908d6108365225393c4fb33c1dbc5f00aa36f8302eaeaa0 \
    --hash=sha256:8b240a879405591da10e2d20c2d1ad29b978d40ec37e24801296cfee1d4c04f9 \
    --hash=sha256:90dad90c8a74293d2cb3ed225760a8c8f20009522efe519d6380f5de7f5caece \
    --hash=sha256:99978d196df45c115273c6119e4d0dacbc67bc267a196506625bf7084b741f0b \
    --hash=sha256:9c0e0342eba94829491985516e951d1b6a2de402ae4a44d1ea0debbd929cb7a9 \
    --hash=sha256:9cb33f293e3aa04b36f7d165dc05b42db85e0a88e20a8fd81f60426d1f17d535 \
    --hash=sha256:9d4e1cdf2efdc7181c8177f6090886e22278e70f7257df12863d2f52a9dcbbd7 \
    --hash=sha256:a0541e62f7b9c0d42130e3469d6ac3b1767f019314ae795646a2850a75c64412 \
    --hash=sha256:a60863d874cc6ac917bbf44324e3f195564064dee15c84e83b19e1fbbccd3169 \
    --hash=sha256:a829b0febab0828f5d47903b11474f9f23711da5ac55e15d0d177e907d3c15e7 \
    --hash=sha256:a8626135ecbb0b892ca79c388581ab0ef57e087f09dc0e51a2f34185d3682055 \
    --hash=sha256:ac00ba7d22d55d3c8d085005ce4942ff3bb118d480f889b5984f1d3454052917 \
    --hash=sha256:ad9daa883bb795b8cbe960570590878280a444173fece51f7bbfb7532a9538e2 \
    --hash=sha256:ae84013e89ec1874415549a46cfea373e28ddecbb72e1f5456cddfa2b76a28e6 \
    --hash=sha256:af9cecb68173b0945a53e7aaabc65ef6ef458f6dd201a9ebb23139e804f1f5e7 \
    --hash=sha256:afd99530994449aaac9a58e1e268eb080bb1ffd758be43ab2f8a249ce8970c9c \
    --hash=sha256:b3ebc07822649eda442382c1d20983bc6ec5aa2bf79a600da11b29ecb62a0fb2 \
    --hash=sha256:b528eb5dbf54cf9c3e9b9c5b1680e0f4965eb8750ae738f43dd14d1bc332fa42 \
    --hash=sha256:b632d90ac0d04e3ba8821b19954d6c36ea8f714b75db53c58015025fefccb1ac \
    --hash=sha256:b680bef5200899524667f813fa34dcfde9313fef9f9fa432985d4bc7b4195ba3 \
    --hash=sha256:b9ce67ec8803e6c56e78c9ebf726f61116516212c28dfa3683d0962e15cf9a62 \
    --hash=sha256:b9f41029f9bc6ba80755b9c07f5e77e9e7aafb71c625b9f67614e4ebfb24302a \
    --hash=sha256:bbb6e959c1e2c32bbad291f83af6320c8c46bb64e256801e85f55d88a09522d5 \
    --hash=sha256:bec3b6b1ae2f7ed763fb0ba1776b9b5f11283e6ff40c9cbe3a855ea652c326cf \
    --hash=sha256:c1ea16d7dfe7d235d29435307b1539495b4925e88b135d532892973a04569245 \
    --hash=sha256:c60a5cd8b7b510056f2643d94f1c144533a568ade2891a9dd35733f5e0055777 \
    --hash=sha256:c6b4bd8c662c333518a9aedb35bb9f4f7d1584fbef4bc1507a6c6a47357c628e \
    --hash=sha256:c954a582cd96faa9a7598b634efdc92c9fa7710538dae93fbd9222c3a1e13beb \
    --hash=sha256:cfd508866c421687a99bed9ce5b7b4f26fd9b93d3753685d81947ab37d54c496 \
    --hash=sha256:d108bd98ab2c5ccbf55cf2154e0a73341df930030df2e01ee35d71a44a99d3ad \
    --hash=sha256:d41c45517912610de55546188695e2bd0fbcd70b585087cd759f85a96f47be7e \
    --hash=sha256:d5322e78248f6079f6525f0a9476750112750ea0a3f3fca13fd5f18a1c864d3b \
    --hash=sha256:d8dc92a832446351ce3bf5876aa558e4f6b456ca0613d02969ce0db4762394b2 \
    --hash=sha256:da51f5ac290f2e024ee842799c6592f68cd880c20f6b3a54305d1b6aeab459a4 \
    --hash=sha256:ded0118adcb43b080cfcbe2a96dcf27171b8fd73d0b418603d899f4e6309ac50 \
    --hash=sha256:e1af6136ac5bcfab17190a70b25d8437eb8d8f9ca2b821a0655d39275a8cb7e7 \
    --hash=sha256:e1fb4af8aac3573770ed3e64efc39d953342b12bcb6e6479512a945eb5557523 \
    --hash=sha256:e33578755e07edf3a70df3241f4cf376dad507e2cc73e737311bb00b5067f4d7 \
    --hash=sha256:e4362b3b4e4b050b8f1f518e0c71a09f2e938a9f62ee559ea1743a13b3c9e8f1 \
    --hash=sha256:e57d79e3338b3cecee1dd80d6ef8f945f8ea7b92f0d8d5591f840ffa0afc14dc \
    --hash=sha256:eeaa40251c40e18c5c97ef11d5dbbad28a7b7b99fdd7a7469662799100d74dc7 \
    --hash=sha256:eff91af619ad5d587f8855f6c02164e12d33d205c702eb73d487deb499520265 \
    --hash=sha256:f00c726586871c22f542df6d5ce57a81e60e9339e4d40bcc7d7d5c6130db3cce \
    --hash=sha256:f01f56a6ddffd89179bf0424c3b5bbd187690cfa2f972472aa2d563a4e0a7fdb \
    --hash=sha256:fa642d3781c061579cb138773add4a55b16f99de9ebc41603e89a756cf9e62c6 \
    --hash=sha256:fabc60720d1e4a36bbe8aaf1c32024f04c6674991313f5acaca5eeadb564c600
"""
LOCK_EDITS = (
    (
        804,
        "bracex==3.2.2 \\\n    --hash=sha256:284d59c4656e5a0421ff691402074bd5847049d50410535764a2c"
        "522a47095bc \\\n    --hash=sha256:d18976160b3ba01a57d5c53a5c8c3aa2506efa9e0a3a62467251f82"
        "b8f563fde\n",
        "bracex==3.4 \\\n    --hash=sha256:75f1957b8ce1f673f3d39adcf2706436a8e8a380b631fdf3f4485fe25623f86f\n",
    ),
    (
        66453,
        "semgrep==1.185.0+flitzzip.security1 \\\n    --hash=sha256:1a9ded19c7b1eba5d7180cfa7b4c650"
        "6cf083b418521b62ebe7685328625f680 \\\n    --hash=sha256:1fc1b677d03d3c14d29140beea3d65adc"
        "75028d507b315b0064ef84cc3eb61ab\n",
        "semgrep==1.185.0+flitzzip.security5 \\\n    --hash=sha256:326b63955c896c86ff5f1eba80349c1"
        "6f2cc2b71445c9bf2367c18711bb9cd4f\n",
    ),
    (
        71996,
        "wcmatch==8.5.2 \\\n    --hash=sha256:17d3ad3758f9d0b5b4dedc770b65420d4dac62e680229c287bf2"
        "4c9db856a478 \\\n    --hash=sha256:a70222b86dea82fb382dd87b73278c10756c138bd6f8f714e21831"
        "28887b9eb2\n",
        "wcmatch==13.0.2 \\\n    --hash=sha256:e1ec0c2dd63ac766fdc8cedcc20786cb76593bdb7f6051665e756a07ef6d5cf9\n",
    ),
)
BASE_LOCK_PIN = (80779, "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49")
CANDIDATE_LOCK_PIN = (80523, "583d920b16158b5932ce705317085d72d63137dd504e827f47bc4b6ee18f1435")
BASE_STOCK = (92, 25101676, "9afc528988e837bcc8cf567bc13936dc68811fb28a10e98f2584711a0d472560")
PYTHON_PIN = (7468968, "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd")
TAGS_PIN = (1350, "19e44acea427165acc733d9000e86d3e6ad7ab377cfb165dd3fdc2b7caad53af")
CA_PIN = (167431, "27d413297de224e5934b43bc8232649295c8987ba71679f0259de8c665790698")
META_REASONS = frozenset(
    {
        "AUDIT",
        "META_BASE_PIN",
        "META_MODULE_ROLE",
        "META_LOCK",
        "META_PREWARM",
        "META_STOCK_EXTENSION",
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


def pair(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


def exact_lock():
    base = OLD_LOCK_TEXT.encode("ascii")
    need(pair(base) == BASE_LOCK_PIN and len(LOCK_EDITS) == 3, "META_LOCK")
    candidate = base
    inverse = []
    displacement = 0
    for offset, old, new in LOCK_EDITS:
        old, new = old.encode("ascii"), new.encode("ascii")
        at = offset + displacement
        need(candidate[at : at + len(old)] == old, "META_LOCK")
        candidate = candidate[:at] + new + candidate[at + len(old) :]
        inverse.append((at, old, new))
        displacement += len(new) - len(old)
    need(pair(candidate) == CANDIDATE_LOCK_PIN, "META_LOCK")
    restored = candidate
    for at, old, new in reversed(inverse):
        need(restored[at : at + len(new)] == new, "META_LOCK")
        restored = restored[:at] + old + restored[at + len(new) :]
    need(restored == base, "META_LOCK")
    return base, candidate


# Exact fixed-source loader definition from the independently qualified shared
# first-party fragment. The subprocess keeps its protected sys.path unchanged.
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


def own_modules_match(owned):
    if type(owned) is not tuple or len(owned) != 7 or len(OWN_MODULES) != 7:
        return False
    for (name, module), (expected_name, extent, digest, source) in zip(owned, OWN_MODULES, strict=True):
        loader = getattr(module, "__loader__", None)
        if not (
            name == expected_name
            and type(loader) is ExactHeldSourceLoader
            and loader.name == name
            and loader.expected == (extent, digest)
            and type(source) is str
            and loader.raw == source.encode("ascii")
            and loader.verified(module)
        ):
            return False
    return True


def load_own_modules():
    owned = []
    need(len(OWN_MODULES) == 7, "META_MODULE_ROLE")
    for name, extent, digest, text in OWN_MODULES:
        raw = text.encode("ascii")
        need(name not in sys.modules and pair(raw) == (extent, digest), "META_MODULE_ROLE")
        try:
            module = load_fixed_held_source(name, raw, (extent, digest))
        except HeldSourceError:
            raise Hold("META_MODULE_ROLE") from None
        owned.append((name, module))
    result = tuple(owned)
    need(own_modules_match(result), "META_MODULE_ROLE")
    return result


# Exact CPython 3.14.4 socketmodule.c:getaddrinfo and ssl.py:_encode_hostname
# use IDNA even for this ASCII host; HTTPConnection.putrequest does not.
IDNA_MODULE_ROLES = {
    "encodings.idna": "/usr/lib/python3.14/encodings/idna.py",
    "stringprep": "/usr/lib/python3.14/stringprep.py",
    # The exact hosted CPython 3.14.4 diagnostic measured this one builtin.
    "unicodedata": "built-in",
}
IDNA_FILE_ROLES = (IDNA_MODULE_ROLES["encodings.idna"], IDNA_MODULE_ROLES["stringprep"])
NSS_DIAGNOSTIC_NAMES = frozenset(
    {
        "libnss_dns.so.2",
        "libnss_files.so.2",
        "libnss_systemd.so.2",
        "libnss_resolve.so.2",
        "libresolv.so.2",
    }
)


def import_origin_class(name, module):
    """Classify exact loader metadata without loading any module."""
    spec = getattr(module, "__spec__", None)
    if (
        type(module) is not types.ModuleType
        or getattr(module, "__name__", None) != name
        or sys.modules.get(name) is not module
        or type(spec) is not machinery.ModuleSpec
        or spec.name != name
        or spec.has_location is not False
        or spec.submodule_search_locations is not None
        or getattr(module, "__loader__", None) is not spec.loader
    ):
        return "OTHER"
    if (
        spec.origin == "built-in"
        and spec.loader is machinery.BuiltinImporter
        and name in sys.builtin_module_names
        and not hasattr(module, "__file__")
    ):
        loader, label = machinery.BuiltinImporter, "BUILTIN"
    elif spec.origin == "frozen" and spec.loader is machinery.FrozenImporter:
        loader, label = machinery.FrozenImporter, "FROZEN"
    else:
        return "OTHER"
    candidate = loader.find_spec(name)
    if (
        type(candidate) is machinery.ModuleSpec
        and candidate.name == name
        and candidate.origin == spec.origin
        and candidate.loader is loader
        and candidate.has_location is False
        and candidate.submodule_search_locations is None
    ):
        return label
    return "OTHER"


def builtin_idna_binding(roster):
    # This admission is deliberately for one measured CP314.4 role, not for
    # arbitrary builtin or frozen modules. The caller repeats the exact CP
    # executable body in its independent protected stock closure.
    module = roster.get("unicodedata")
    if import_origin_class("unicodedata", module) != "BUILTIN":
        return None
    return (module, module.__spec__, module.__loader__)


def same_builtin_idna_binding(expected):
    current = builtin_idna_binding(sys.modules)
    return (
        type(expected) is tuple
        and len(expected) == 3
        and current is not None
        and all(left is right for left, right in zip(expected, current, strict=True))
    )


def idna_module_reason(before, after):
    if not set(before) <= set(after):
        return "META_PRE_MODULE_REMOVED"
    if not all(after[name] is module for name, module in before.items()):
        return "META_PRE_MODULE_IDENTITY"
    if not set(after) - set(before) <= set(IDNA_MODULE_ROLES):
        return "META_PRE_MODULE_ADDED_OTHER"
    for ordinal, (name, origin) in enumerate(IDNA_MODULE_ROLES.items()):
        if name not in after:
            return f"META_PRE_IDNA_MISSING_{ordinal}"
        if type(after[name]) is not types.ModuleType:
            return f"META_PRE_IDNA_TYPE_{ordinal}"
        if name == "unicodedata":
            if ordinal != 2 or origin != "built-in" or builtin_idna_binding(after) is None:
                category = import_origin_class(name, after[name])
                return f"META_PRE_IDNA_ORIGIN_{category}_{ordinal}"
        elif getattr(getattr(after[name], "__spec__", None), "origin", None) != origin:
            category = import_origin_class(name, after[name])
            return f"META_PRE_IDNA_ORIGIN_{category}_{ordinal}"
    return None


def idna_module_delta(before, after):
    return idna_module_reason(before, after) is None


def prewarm_fixed_idna(host, context):
    need(host == "files.pythonhosted.org", "META_PRE_HOST")
    need(type(context) is ssl.SSLContext, "META_PRE_CONTEXT")
    before = dict(sys.modules)
    need(host.encode("idna") == b"files.pythonhosted.org", "META_PRE_ENCODE")
    need(context._encode_hostname(host) == host, "META_PRE_SSL")
    need(b"files.pythonhosted.org".decode("idna") == host, "META_PRE_DECODE")
    reason = idna_module_reason(before, dict(sys.modules))
    if reason is not None:
        need(False, reason)
    for ordinal, origin in enumerate(IDNA_FILE_ROLES):
        path = pathlib.Path(origin)
        try:
            need(path.resolve(strict=True) == path, f"META_PRE_IDNA_CANONICAL_{ordinal}")
        except OSError:
            need(False, f"META_PRE_IDNA_CANONICAL_{ordinal}")
        try:
            protected_dir(path.parent)
        except (Hold, OSError):
            need(False, f"META_PRE_IDNA_PARENT_{ordinal}")
    binding = builtin_idna_binding(sys.modules)
    need(binding is not None, "META_PRE_IDNA_ORIGIN_OTHER_2")
    # The complete protected closure still follows before any request.
    return binding


def extension_file_reason(first, early, total, early_total):
    # First failed original conjunct, no new path authority. Every return is a
    # closed diagnostic code (one bit plus a finite class), never raw names.
    if first != early:
        removed = set(first) - set(early)
        added = set(early) - set(first)
        if removed:
            return "META_EXT_001_REPLACED" if added else "META_EXT_001_REMOVED"
        if added:
            if added <= set(IDNA_FILE_ROLES):
                return "META_EXT_001_ADDED_IDNA"
            if all(path.rsplit("/", 1)[-1] in NSS_DIAGNOSTIC_NAMES for path in added):
                return "META_EXT_001_ADDED_NSS"
            return "META_EXT_001_ADDED_OTHER"
        if any(first[path][0][6] != early[path][0][6] or first[path][1] != early[path][1] for path in first):
            return "META_EXT_002_CONTENT"
        return "META_EXT_004_MARK"
    if early_total != total:
        return "META_EXT_008_TOTAL"
    return None


def extension_module_reason(before, after):
    if set(before) != set(after):
        removed = set(before) - set(after)
        added = set(after) - set(before)
        return (
            "META_EXT_020_MODULES_IDNA"
            if not removed and added <= set(IDNA_MODULE_ROLES)
            else "META_EXT_020_MODULES_OTHER"
        )
    if any(after[name] is not module for name, module in before.items()):
        return "META_EXT_040_IDENTITY"
    return None


def prewarm_wheel(transport, direct_module, choice, context):
    # Exercise exact stock request producer and bounded response parser on inert memory only.
    import http.client
    import io

    observed = []

    class InertConnection(http.client.HTTPSConnection):
        def send(self, data):
            need(type(data) is bytes and not observed, "META_PRE_HTTP_SEND")
            observed.append(data)

    host, path, _, accept, _ = transport.role("WHEEL", choice.url, choice)
    conn = InertConnection(host, 443, timeout=8, context=context)
    try:
        conn.request(
            "GET",
            path,
            headers={
                "Accept": accept,
                "Accept-Encoding": "identity",
                "Connection": "close",
                "User-Agent": "Flitz-private-wheel-qualification/1",
            },
        )
        need(observed == [direct_module.request_bytes(choice)] and conn.sock is None, "META_PRE_HTTP_REQUEST")
    finally:
        conn.close()

    class MemoryPeer:
        def makefile(self, mode):
            need(mode == "rb", "META_PRE_HTTP_MAKEFILE")
            return io.BytesIO(
                b"HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: 2\r\n"
                b"Connection: close\r\n\r\n{}"
            )

    response = http.client.HTTPResponse(MemoryPeer())
    try:
        response.begin()
        need(response.status == 200 and response.will_close is True, "META_PRE_HTTP_STATUS")
        need(transport.framing(response.getheaders(), "WHEEL", 8) == ("CONTENT_LENGTH", 2), "META_PRE_HTTP_FRAMING")
        need(response.read1(3) == b"{}", "META_PRE_HTTP_BODY")
        need(response.read1(1) == b"" and response.isclosed() is True, "META_PRE_HTTP_EOF")
    finally:
        response.close()
    need(response.closed is True, "META_PRE_HTTP_RESPONSE_CLOSE")


def content_pin(rows):
    content = {path: (row[0][6], row[1]) for path, row in rows.items()}
    encoded = json.dumps(content, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    return hashlib.sha256(encoded).hexdigest()


EXACT_ROWS = (
    '[[0,"annotated_types-0.8.0-py3-none-any.whl",13427,"f072f4d804ea359e4eaf198b1af7a8b0943881a87f31bb764f8bf219bb9419e0","99918acff4f5e50511b911bbccb72b8628a49c68ce14148cd9f6431094859a90","a6e8e5b10c8fd2f596bba53e015cd37f6279fb5cec26ce0c5e9968625be4fefa"],[1,"anyio-4.16.0-py3-none-any.whl",134521,"c66ae634e0b8228396b801741beb3294326d4b6102f7bba4041c0dfb58c29026","a9167757fb84c819accc7d7e9af5291b261e4abb8627ee040f99e7d35ef2457a","0ea1314e4706d64fe828b76006f7c790b193979f9fb18c6ce416939a89fca1ff"],[2,"attrs-26.1.0-py3-none-any.whl",67548,"c647aa4a12dfbad9333ca4e71fe62ddc36f4e63b2d260a37a8b83d2f043ac309","64b417d4b0b2a2dc85a6df63d1157e028ed19f90d4cd97c36717afef2bc2f395","a882bf941fb4a0bb748d0194df544121cc130f5fb15a710ab6b804c17d2899b7"],[3,"boltons-21.0.0-py2.py3-none-any.whl",193723,"b9bb7b58b2b420bbe11a6025fdef6d3e5edc9f76a42fb467afe7ca212ef9948b","f7a71a31561d10a089fcb46fe286766dd4e053a12f6e23b4fd1c26478aff2475","3c7f8163ff3a894ba9d6c02d39fe97fc4c92c848e647a566660b344161936ebc"],[4,"bracex-3.2.2-py3-none-any.whl",14151,"284d59c4656e5a0421ff691402074bd5847049d50410535764a2c522a47095bc","21b552a750a062db07ba056cde1c52c802b898a96b70953389a0b2247e18f210","29eac5f24fe1168cfc92a3f4e810dbc580a73249529bc63fbfdf57ddc9ad190d"],[5,"certifi-2026.10.23-py3-none-any.whl",135082,"e9b54de76e530bb6cf0ccd036787103acb58fd42ba930ea8bf948ddbaa2f61d1","32d1a3652fe2c19134d0d15922177821d863cbd7e842d53a21bbe7e8e3a1b5ac","be1e083008f8ce0b59d02e21921dc84cbf1d879ab879aade6ed79b337134c43e"],[6,"cffi-2.1.1-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.whl",221525,"b0431303acaea1089ad4b3e9ce4e6518193def1118d4073ca848635ee4ea2e96","e9024e7d553a7ac4b4238b38b3c1b80d486e9d4436f8d2acbf87a0997fe3f402","2255e530e3f80593a354e3d84a29966924d0e10309d1e3a6d50f845ab7d8df66"],[7,"charset_normalizer-3.5.2-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl",255056,"34276fd796040bf0993ab33a369aa572e6979c7aab225a88893667ad8eac8f7a","1824bad3ac4271589df29cf5ce2f5ae490518a5739358052bd0d61209e6fea54","2a3a2a543f2a5c5ff29d141f824be931dc89daa2262dd41015c4ed80a51ad9c5"],[8,"click-8.4.2-py3-none-any.whl",119243,"e6f9f66136c816745b9d65817da91d61d957fb16e02e4dcd0552553c5a197b76","fbe279c688af8b210d232694e31e59da9f6ec747bae31c3f5946e4e9b98860d5","0a49c22ac9896d3df6123d8e03bc054a98fc2e3405e5f89689e6df5486318343"],[9,"click_option_group-0.5.9-py3-none-any.whl",11553,"ad2599248bd373e2e19bec5407967c3eec1d0d4fc4a5e77b08a0481e75991080","754554bb2d8d4138964a94bef6e9afe48b0be4705ba66ac442ae7d8a8dc4ffef","2a179fb2b15e1dc826ec38fff6947c01ae9a692530d8c32a3c87749a2b5ae9c7"],[10,"colorama-0.4.6-py2.py3-none-any.whl",25335,"4f1d9991f5acc0ca119f9d443620b77f9d6b33703e51011c16baf57afb285fc6","d1d63965ed04c63042e047cb6a3e6ed1a63a35087b6a609aa3a15ed8ac56c221","43fb351344384a44c2b7d7fff1c63496b89ac830aea714301525c1f3718addd1"],[11,"cryptography-50.0.2-cp311-abi3-manylinux_2_34_x86_64.whl",4752576,"9dab55f57c74c3cad24c323bacbbd04be4705ba6eb0d92e920b1fc4837ed5079","d3692c833a049475e0a3444e94c7d0aca0aa51d166374a449b09e92ac98138de","d183522fd231488173d8e4fde6ee7b36524422bc5c3c1faa4620586c572a3850"],[12,"exceptiongroup-1.2.2-py3-none-any.whl",16453,"3111b9d131c238bec2f8f516e123e14ba243563fb135d3fe885990585aa7795b","02ccb7e31358aac6ed1ef2bb790a9746ac2c69bcb3c8588b41616914eb106eaf","4ef89ed0178b6d68f3cb86d94db99dddf34d5e30ee6c474685f0cf569196d40a"],[13,"face-26.0.1-py3-none-any.whl",57572,"ab0a83c37c9789dce658a67a9a80eafaa113c9ec37c5a9d950ff5480542a062d","0a240159c48d19c8b05e6969ee809bbbecc5a5c863f7e38c9327e2c63cb06f0f","9b21da1846664d28cb5a50a83ea5803749f8bfd2dd3efdafe50a7778ca2a5698"],[14,"glom-25.12.0-py3-none-any.whl",103295,"b9f21e77f71a6576a43864e85066b8cc3f0f778d0d50961563f8981377a6dcb1","a7e64129d9a3baa72d747533bb33376543ccadd9a7f9944e5a6e3ae2e245f5d6","8688db75eff5d60d9b2d4540b1a6570a199759e69f9e475f8bc2ee9ea3d0b34e"],[15,"googleapis_common_protos-1.76.0-py3-none-any.whl",307707,"59e13344a9f3651aa201a03e2bee815a3bf43a4baf1f9ff8a9b62a840ce25fac","056d78dc67a9e779e594b49bf62604034d3a6aa428a55afc729cafda4b7333e1","8cfc482da332e6261e7da1152084bd46eda6f2d1df8ff8c08f3de84c6ca2f71d"],[16,"h11-0.16.0-py3-none-any.whl",37515,"63cf8bbe7522de3bf65932fda1d9c2772064ffb3dae62d55932da54b31cb6c86","044b29cac41a4d98d144bf5f6d33995617b185d14b22401f75ca86f384e87ff1","97f4efb9cc00826f0408076983adc1a1e48e8f2cabf403aaf250f724e081440d"],[17,"httpcore-1.0.9-py3-none-any.whl",78784,"2d400746a40668fc9dec9810239072b40b4484b640a8c38fd654a024c7a1bf55","7ef5f66802a942d491edb555dd61e3a9961140fd64c90bce1eafd741609d334d","e26eca5c3d288fe9e6446af9bcbca1038ba688629d5c8a2886c47d74718d87a2"],[18,"httpx-0.28.1-py3-none-any.whl",73517,"d909fcccc110f8c7faf814ca82a9a4d816bc5a6dbfea25d6591d6985b8ba59ad","2a39e50c7c3a983047577ee07d2a9e53faf5a69493943ec3f6a384bdc792deb2","d0094038aa98955687867227cf32fc640f2ea0644a505d7741a1e1b77b751038"],[19,"httpx_sse-0.4.3-py3-none-any.whl",8960,"0ac1c9fe3c0afad2e0ebb25a934a59f4c7823b60792691f779fad2c5568830fc","d2fd6668e5aec43ab844de6fc74927e155a3b37bf40d7c3790e49fc0406b6578","10290174877d76e44ac10aaa9ee06a591b140b99943bfde6c9ccf031527f1f59"],[20,"idna-3.20-py3-none-any.whl",69583,"ab7ae7122974553370f0bdb919e1a960b2cd1bc1ef0276416d896db81c14582c","58a2bb081bab032533a855d44de1d56f8e8426114ff1ba5d1f07a438a0a654f8","1a61c436a1034a0825b8f1a16665944abb5b8f26bbddf7eda39a0b47d0f8cc72"],[21,"jsonschema-4.25.1-py3-none-any.whl",90040,"3fba0169e345c7175110351d456342c364814cfcf3b964ba4587f22915230a63","bf9c8c95d856233c1f82500c2450b8c68576b4cf1c871db3afac5c34ff84e6fd","89147a276d194f27bdf626f63c3cb3cb6b8ad6313ce5e87a59ba789835ef23fb"],[22,"jsonschema_specifications-2025.9.1-py3-none-any.whl",18437,"98802fee3a11ee76ecaca44429fda8a41bff98b00a0f2838151b113f210cc6fe","41451a4ed80516f02155c51f51e8cedb3c1902296743db0bbc66608a0db2814f","91810d8f79384375ad0c0cf631e06903e2790b030d3fad2f1ad657b20ddd839e"],[23,"markdown_it_py-4.3.0-py3-none-any.whl",96951,"7aa1511a46c39138de78d9eba92ce47e63124d8003fc98b3a351909e04239efa","c9315f0ac2f1a1c67423c995c731a11cd4ad05d081a2be969d74f868bdb9cc70","6498fbe9ecc5dcce39efcdf046a07af085934f2db9241a036999b378e1919b6f"],[24,"mcp-1.30.0-py3-none-any.whl",234581,"666edb5009503e1047c9d60346a756f94b261f05cc2625f23d41c728ffc484d0","f5f4e58bc33317c92a0203664daaf00bf6f41166cc0149e5d6870a03f7cd004a","2e1d69ab39de89caa6ca94436d0316232de20691f9e538b237f8b5fc5558621b"],[25,"mdurl-0.1.2-py3-none-any.whl",9979,"84008a41e51615a49fc9966191ff91509e3c40b939176e643fd50a5c2196b8f8","b33889ba8ad64ae25be8de66a6d463314cf1eb366222074cfda9ee839c56a4b4","c7baac0b363d92cf55f1f3a313f4bb0564bff27343e6a0a4e9d7ff03afc8a6c7"],[26,"opentelemetry_api-1.45.2-py3-none-any.whl",60335,"2cbd737377e710ee740d261c94e93fa0f08e6d037c18f17513cc0a2d94479a34","a92d610db864d7513158cebb8f36cc88e67e73bd6c7aa1905ef18d89e1281c81","f23ad10b7417038ac87979a4ed2e8e1d32a2fdb672aff4456c239ce599e32090"],[27,"opentelemetry_exporter_http_transport-0.66b2-py3-none-any.whl",12154,"fd5f5b490c099acda1cd7b909d5e8981436bf18cc8c6098d302d114c271720e9","a1b2c622a101f31c0e6670b82f4264c4e77c161bce415bc6fc158fda0b82e218","fd529adf16c3b63bc0f805f6821decc464ffee2c68cae850cab5fbd7208ab4b3"],[28,"opentelemetry_exporter_otlp_common-0.66b2-py3-none-any.whl",12385,"ace86efb75489f925f1ef809856ae5f0c7db534e4afdc624530222228b1236a5","a847b3049e30b339c82e3c7ec1fc692185a5d5a3ba65a94c570bb39b2c0b8424","84e1914020a533d8970cf9eba3cfe9f81cfcb21f811b803261cedd930ca84f8f"],[29,"opentelemetry_exporter_otlp_proto_common-1.45.2-py3-none-any.whl",15392,"af483b24217028892f017096731b794b196b785025d2e6808874720fd0b05a80","e6d60f30d38120a949aef70528f845bf539f80df62abb4b8e62fdf69c2b6df5a","6e9dc9c1034f5241eedf3327e04737f9194a55937b33ba70a84853f889aa4e0a"],[30,"opentelemetry_exporter_otlp_proto_http-1.45.2-py3-none-any.whl",22180,"6e4d025138829d0ee57946930c2ccad6491ad4d92a958e9c7eea69278fe60cfc","3265f64d7d2450217e2989714e1dee15e19bf79a77a313387abac0cac77bc10e","60032b29ef4ae83d3867c11513a09900181586cfa1239b7d95e3403f97901909"],[31,"opentelemetry_instrumentation-0.66b2-py3-none-any.w'
    'hl",36902,"fa9ccfdab147a14af8107d19ef0a7b5015675273c5adced7a1fc38f28b42ec4c","3b41014d40e2b08a5d9d9058ed4967ad992657c203ce0c292ded97364ee7b82a","8e321369b11d9f098671a87fc4693c401638a83bea569db811367e46bb254d11"],[32,"opentelemetry_instrumentation_requests-0.66b2-py3-none-any.whl",13322,"b0ba903a0bd7ebb234c8b32d3d957efc4061ba8571916558dc3f3dcdabb5e5e1","b2fcd73ebbb46158722f63eb9e95a22a2aa03ec8cadd5ef9b91fda350ddd33ca","a4af29b1be08e4c6d01464721aa97facd1a7e6e310b57962080d80f8710c5031"],[33,"opentelemetry_instrumentation_threading-0.66b2-py3-none-any.whl",8491,"647480ef889595d577fea66d0cfcec395cf5d89888bbe05ca9919355797c85a3","36e3667156215ae69ec6290573da351365e4787f09f89a9b9304d1e5248f491a","6ee7409af1c80e270042cc00e12cfc5a6293f5d92fa588ef1a6e3a8930edc2b6"],[34,"opentelemetry_proto-1.45.2-py3-none-any.whl",72484,"03a7ca1b43f89fd5b965d5975902bb2515c0c86e2428b456836e9a6149c6235a","7e0da0b8f2b9efe2ec1abdf639d3696db9b1563ebeb11d91aac08ba7341e9122","440586d579fe3c770b37c7ccb079f51226f0d4ddadb48201b830f1540976e702"],[35,"opentelemetry_sdk-1.45.2-py3-none-any.whl",141756,"ff974ea70ee4f1d51e2ec152db37c2b626c7bf82bb3f7d86114fd8704e7199c6","9fa59a3b793ef48245f2336a16beb2324c2397dbb3f987cd68942f77cca06156","4907051deb3a71facbc7eff2bc5be60aba9b3c51fbad0972fbda7eab3b6b9749"],[36,"opentelemetry_semantic_conventions-0.66b2-py3-none-any.whl",206280,"4cbe61e5f9275d57ab31708446e7938ef4291ebbe6a7fca6f7a629c5acae87d8","67bd6bf33ed31521c565931c037e9e81bac47c1acb000e850c6e24220e2a0c00","eb2e8b4d9f61323a69e5f1094227d427693c00d91b47233ef92a3b789fa89087"],[37,"opentelemetry_util_http-0.66b2-py3-none-any.whl",8383,"c4bb5d6744e60353bcaa3e325bc529a1515346b51cb4d9c8e5b730579337e06d","188d39885564eefa43f6181acfa3d698af2f6b5fe3e64c86dce3f1b955f6397f","37cb6386a70173041c87db4aff7d7ff777a7c4d0eab72dee32435508442548c7"],[38,"packaging-26.3-py3-none-any.whl",129956,"d7193f7c8e4e93f444fde0262bf90af30e16fa0ad0ad44cb553c87339b23cd1c","6334ba1c580383c9eada3711951fef0795c80b829a078d72188184bcab9dd527","0216463770b436ebc1c240cfc7ad17b5cfb0247fe7c83c68d44eefd251b13f43"],[39,"peewee-3.19.0-py3-none-any.whl",411885,"de220b94766e6008c466e00ce4ba5299b9a832117d9eb36d45d0062f3cfd7417","1a4119c65578ef9a54b3083253c68a607f099642747168fe00f3a2bceb7c3a34","27ba4aa880476b521846dc650aeec489ecee831c5325def92c708c5c2ba8440b"],[40,"protobuf-7.36.2-cp310-abi3-manylinux2014_x86_64.whl",343223,"89f23aa53c24553a2416fd4fd1ec06f74fa42b14b546d8883128813f775bbfd2","dbf33996583dd2906297a637af12114deddf7658af6e683fedb83be061983fb5","d1247ce5dd803090ef8fcf341a5ba3ee37b941bc2d3d9927d1f4d642fa002c41"],[41,"pycparser-3.12-py3-none-any.whl",62600,"a076f3f489b39b43ed13563a1dafe42447445bec2e294154ec5c57fcdda4c85e","b6ae315bbeee126a769cbde43cf4908acb4b40408d8bf8bbf334dd7368d8dadf","e919b291615d54a2328a0da6128cd9d95601ad04d27cec48eeb75e0d57c3b6ad"],[42,"pydantic-2.14.3-py3-none-any.whl",494071,"3f7b347782ab7e4cf4c798496ae3a82787d9f21ec12676a9c564355eeef8daa8","72b8b864503789ef5c58597d2a7b4adbee62c26440ab1e682581fc6838df8947","43523630ba56491fecb232b932784118d0da45e59d4095b8dd76a3381ab78eae"],[43,"pydantic_core-2.50.4-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.whl",2265388,"f1d62fb172db35c6478c9323da34ff37d1f3d37d7d44337a9d94ba8c583e5730","569c621ad8f88590a92a086b1168dce09369d9c5e079e2e635e6646d248af55b","84eac90461bdacb69f02a754f8b80cd73f50140d5e9bd54a6f43cef83073176b"],[44,"pydantic_settings-2.16.2-py3-none-any.whl",81994,"8d523e5c129b097686bde019bd6109bff53f4c8c3f63f1ddf9933ffa42e5ab4f","39884131c51ff87b7cd7f82a1194d0c0a2b7ca68c72d9da04c3b7e69ab91a79f","3c0713aff6f3ff56ac874c722df4175439f175ad1c4fa389d7dae0a3a6117bae"],[45,"pygments-2.21.0-py3-none-any.whl",1250147,"2363c69b61c4a97c838da3b130dcd6468f4848992b21a82f2a63ec34377137d9","714617f022dd3e953bf20a04a028a21ec746d942f8d2af30fa0f124fa0e6a684","ce751c7e11ca468fc91a15cd6db258314da78a662b4731f98439a14bb0b2a864"],[46,"pyjwt-2.15.1-py3-none-any.whl",33860,"42d59d631f7768a1028a64c7ff581a9bf7519804daf91fc5b6c56e30eec5e193","50ca44de4e75f8aadc457f0634be3b542815078ded46dca30efb960edeecad6e","f13089db8caff0efbdec85ab5c3fa281a3cc76d5b708c74fab427c98e1f29a0d"],[47,"python_dotenv-1.2.4-py3-none-any.whl",23266,"42269a8a5b3fd54ffa6f3d84b18abed50064717576b4ecf03dc4a55d8aa04fdc","60d138f3a3405989a89ac18390803e70c6ad7c7760da4f9b83cbeca0c44a0c72","9867a85ff5acd5981a3edfd70612e26f7511159d38a07e542c13e7d7b68087ab"],[48,"python_multipart-0.0.33-py3-none-any.whl",32253,"8f16c07b36add9da6b2ee87d3efcaf0a45a6de9c3d0a5dd94e9ccf7675a7bc45","dd1b6b1b4164ec734cac911460ab599bfbe46afedd42c5c9627fe4235942c314","18060474f7f87220dc1042622da480b2b0734d19c9912e21ec2e8c55a43c6fe8"],[49,"referencing-0.37.0-py3-none-any.whl",26766,"381329a9f99628c9069361716891d34ad94af76e461dcb0335825aecc7692231","2c58ca301544e1fa93ed4f80d724bf5b194f6e4b945841c5bfd555878eea9fcb","a67968d8e03aa45e650fc2ff0d07796676db1a7841ce8e810bf2dba5af689464"],[50,"requests-2.34.2-py3-none-any.whl",73075,"2a0d60c172f83ac6ab31e4554906c0f3b3588d37b5cb939b1c061f4907e278e0","a0f4c67b0b3f1b9245e8d266f0f112c500d50e5b4e83cb6f3b71b6528104182a","8622e50ffd295ed759ec793f2a009172a4ed0204bbc5e948de23111bc3d2aeae"],[51,"rich-15.0.0-py3-none-any.whl",310654,"33bd4ef74232fb73fe9279a257718407f169c09b78a87ad3d296f548e27de0bb","823b64d4899d73f91ba49a8c18a8ff3f0ea8f1c1d75481760df8c68ef5235bf5","455015cb0b237a24819d91236152ad0e71b2be39a83cbe6afa0e29ea8aafa550"],[52,"rpds_py-2026.9.1-cp314-cp314-manylinux_2_17_x86_64.manylinux2014_x86_64.whl",371623,"eac2f5dbafd585dfe31f86a23ebf0d3ba480a9d49ebc87947267b5608d4ea0cd","229dd08a1128ab199b2f0cf25bfeb0639bd05119fff4b7c47bec24ef9a8ec23f","80f9aa6fd2fd6eed8edf2536809f29ec2c970684dfeab41a259f112698cc3bb2"],[53,"ruamel_yaml-0.19.1-py3-none-any.whl",118102,"27592957fedf6e0b62f281e96effd28043345e0e66001f97683aa9a40c667c93","b80c51f6841f1d84f404f92463fc2b1ba0da357ca1e3db6b7fbda26956c3b82a","0360222b1c2f139b7f098a4037384375c6c4cd56360188a0da271c2d3687eacf"],[54,"ruamel_yaml_clib-0.2.15-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl",778249,"2812ff359ec1f30129b62372e5f22a52936fac13d5d21e70373dbca5d64bb97c","a15c8b56b08db91e569d0a4fbfa3e492ed2026081bdd7e892f63ba1c88a2f548","46994452a566c1511855f2b48c690977f40d67f85de27d2c631e159a746b0b12"],[55,"semantic_version-2.10.0-py2.py3-none-any.whl",15552,"de78a3b8e0feda74cabc54aab2da702113e33ac9d9eb9d2389bcf1f58b7d9177","6a238146aad7d88f4fcb3a6218f41a60f6c2d4e3a72de72da1825dc7c8f7877c","d4ae8edb2b9690f8b07c61f4cf6f92428f140ec484c18664a450d73b973ed74f"],[56,"sse_starlette-3.7.0-py3-none-any.whl",18432,"f1d3136caa12d129284fca3d2ded79bc9af943320b6472712955fea52a6d3eea","6a1125cabac0a24fa76f58637d8671b549c90d818d69d26beecf0c59a3b186e0","0006db645cff51a686f684b804d4109e75b427355969a0bb65718a3a9304db97"],[57,"starlette-1.10.0-py3-none-any.whl",80571,"478c0ab3b4ced6e82719849c118fa406f0278a3499c1a898cd15cd31bdc38ce4","882e947cfe02def9371c07cd5bf5b6b61c829e9aecb9904db02a66cfafbc1eec","9223c026992fff7f06e1c5d1a244e9b9ed6d1a29d7620db6fa1d09a9d4748ec8"],[58,"structlog-26.1.0-py3-none-any.whl",73764,"e081a26d6c373e6d201eca24eede26d8ffab07f88f477822e679183428d3d91e","a918489c97b834dfff9cf2fc2507cede4bcd4b11e67f84bc462acd1992496f86","2b85dd0ff3498da7f9d8ba48e1a8069e822ce1f29dcc54068786d4375da1d3e0"],[59,"tomli-2.4.1-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl",252084,"01f520d4f53ef97964a240a035ec2a869fe1a37dde002b57ebc4417a27ccd853","df6dc5fad00d82b3c7a3ab6189bd4b10e60466f22cfe8a08a9394185c8a8111c","bd88ef161fbda665bed19e902975ebde201a20c723964d9c8b17f5515f1854c0"],[60,"typing_extensions-4.16.0-py3-none-any.whl",45571,"481caa481374e813c1b176ada14e97f1f67a4539ce9cfeb3f350d78d6370c2e8","49d3b8441a820a491ddfc024b0b0cf0393375b75ea13866d9c66727e54c2fc80","2140da00d62dde967f52d0be0ae28444f1d6a3fe603f52c83c23988c32122d5a"],[61,"typing_inspection-0.4.5-py3-none-any.whl",14874,"bc210535442b39e1bf2805e0c7a17dfd6a4ace760c84c7f7d16245d23a6b1c39","de0cea2544850a7c135e15033a5c7a8e7211136184b7ae63e2239d557c2b3019","5143a2b62f3dcf4202'
    'e44c2b48d661a1251059f65fc4a996040278adc4a8c5eb"],[62,"urllib3-2.8.0-py3-none-any.whl",135717,"0cf3cae568d36aa9576b28dfb35f11328f1cb974ca7647d9475ebb86c75ac6e3","929dc4e665119135114480843e7ab388fa94d8480650450e6f8e26b70d323a4c","df90a6027d35b748da8d0f80f0550f0d6e6e221616f5c36530ac46ba7313ea18"],[63,"uvicorn-0.54.0-py3-none-any.whl",87427,"505bdb0f318731d45f1f712071fc781a8981f6847a31c902c9f5e652d4f67faf","380cb54a4fdd7f90a3af8b02ebc9ce6712c2c208b7926a2f7bad95c33ebbe943","36bbe8e0be0fbc4b41f5a7a559e725ea1608e55bdbf9cb4c9a622a2caa9dedc5"],[64,"wcmatch-8.5.2-py3-none-any.whl",39397,"17d3ad3758f9d0b5b4dedc770b65420d4dac62e680229c287bf24c9db856a478","0978533ef890536e5ba0fd4f7df37482b5800ecaaceae9afc30978a1a7f88ff1","f49dd39427832696a6807de6555439ff8a0a0e2ab7eaf04ea5ee2d588c1b9f0e"],[65,"wrapt-2.5.2-cp314-cp314-manylinux1_x86_64.manylinux_2_28_x86_64.manylinux_2_5_x86_64.whl",251681,"59b7e6d1dea7c3f38bab21954f587499c27c16ea537058eee4add6e4da1780ea","e246f66042c9ed3626cdcdf641105f091964f6d38cd406cec96479c4a3f70640","76a9283b97f0d8308fd3960a6bbfbe9eeaf2a7c8fbc5724e28e97d777f5edcfa"]]\n'
)
BODY_ROSTER_SHA = "63a3d1934c49f5dda6239ef7f2e5c3f36e5d35a4f3eaa9636ee8b36ab6604d3e"

# Narrow same-job public-wheel stage and audit relation. External parent
# binds exact current source, local Semgrep pair and this private stage.
BODY_STAGE_ROOT = pathlib.Path("/home/runner/work/_temp")
BODY_STAGE_NAME = re.compile(r"flitz-private-wheel-body-[A-Za-z0-9]{8}")
BODY_STAGE_MARK_FIELDS = 6
BODY_DIR = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
FILE_SCOPE = None
FILE_EVENTS = 0
FILE_SCOPE_HIT = False


def body_identity(row):
    return row.st_dev, row.st_ino, row.st_mode, row.st_uid, row.st_gid, row.st_nlink


def body_mark(raw):
    need(type(raw) is str and raw.isascii() and len(raw) <= 256, "BODY_STAGE_MARK")
    value = json.loads(raw)
    need(
        type(value) is list
        and len(value) == BODY_STAGE_MARK_FIELDS
        and all(type(item) is int and 0 <= item < 2**64 for item in value)
        and json.dumps(value, separators=(",", ":"), ensure_ascii=True) == raw,
        "BODY_STAGE_MARK",
    )
    need(
        stat.S_ISDIR(value[2]) and stat.S_IMODE(value[2]) == 0o700 and value[0] > 0 and value[1] > 0 and value[5] == 2,
        "BODY_STAGE_MARK",
    )
    return tuple(value)


def body_stage_path(raw):
    need(type(raw) is str and raw.isascii() and len(raw) <= 128, "BODY_STAGE_PATH")
    path = pathlib.Path(raw)
    need(
        path.is_absolute()
        and str(path) == raw
        and path.parent == BODY_STAGE_ROOT
        and BODY_STAGE_NAME.fullmatch(path.name),
        "BODY_STAGE_PATH",
    )
    return path


def file_event(scope, event, args):
    # CPython3.14.4 posixmodule.c: os.mkdir audits (path, mode, dir_fd),
    # and os.open audits (path, None, flags). The latter does not expose
    # dir_fd; the exact held first-party custody source is the FD authority.
    need(type(scope) is tuple and len(scope) == 4 and type(args) is tuple, "BODY_FILE_SCOPE")
    kind, name, owner_fd, flags = scope
    need(type(name) is str and type(owner_fd) is int and owner_fd >= 3, "BODY_FILE_SCOPE")
    if kind == "mkdir":
        return (
            event == "os.mkdir"
            and len(args) == 3
            and type(args[0]) is str
            and args[0] == name
            and type(args[1]) is int
            and args[1] == 0o700
            and type(args[2]) is int
            and args[2] == owner_fd
            and flags is None
        )
    need(kind == "write" and type(flags) is int, "BODY_FILE_SCOPE")
    return (
        event == "open"
        and len(args) == 3
        and type(args[0]) is str
        and args[0] == name
        and args[1] is None
        and type(args[2]) is int
        and args[2] == flags
    )


class BodyStage:
    def __init__(self, path, expected, close_fd):
        self.chain = []
        self.closed = False
        self.known = True
        self.owner = os.getuid(), os.getgid()
        self.path = path
        self.close_fd = close_fd
        self.child = False
        try:
            need(path.resolve(strict=True) == path and expected[3:5] == self.owner, "BODY_STAGE_PATH")
            current = pathlib.Path("/")
            parent = None
            identities = set()
            for part in ("", *path.parts[1:]):
                current = current / part
                # Reserve the sole nullable owner before the acquisition.
                # If acquisition/association is unresolved, never close an
                # alias or report a known retirement of an unowned handle.
                slot = [current, None, None]
                self.chain.append(slot)
                try:
                    fd = os.open("/" if parent is None else part, BODY_DIR, dir_fd=parent)
                except OSError:
                    raise
                except BaseException:
                    self.known = False
                    raise Hold("BODY_CLOSE") from None
                try:
                    valid = type(fd) is int and fd >= 3
                    for earlier in self.chain:
                        if earlier is slot:
                            break
                        if fd == earlier[1]:
                            valid = False
                    if not valid:
                        raise Hold("BODY_CLOSE")
                    slot[1] = fd
                except BaseException:
                    self.known = False
                    raise Hold("BODY_CLOSE") from None
                need(not os.get_inheritable(fd) and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC, "BODY_STAGE_FD")
                row = os.fstat(fd)
                mark = body_identity(row)
                need(
                    stat.S_ISDIR(row.st_mode)
                    and not row.st_mode & 0o7022
                    and (row.st_uid, row.st_gid) in ((0, 0), self.owner)
                    and row.st_dev > 0
                    and row.st_ino > 0
                    and row.st_nlink >= 2
                    and mark[:2] not in identities
                    and body_identity(current.lstat()) == mark,
                    "BODY_STAGE_DIRECTORY",
                )
                if parent is not None:
                    need(
                        body_identity(os.stat(part, dir_fd=parent, follow_symlinks=False)) == mark,
                        "BODY_STAGE_DIRECTORY",
                    )
                identities.add(mark[:2])
                slot[2] = mark
                parent = fd
            need(current == path and self.chain[-1][2] == expected, "BODY_STAGE_MARK")
            self.repeat()
        except BaseException:
            if not self.close():
                raise Hold("BODY_CLOSE") from None
            raise

    @property
    def fd(self):
        need(not self.closed and len(self.chain) > 0, "BODY_STAGE_FD")
        return self.chain[-1][1]

    def descriptors(self):
        need(not self.closed and self.known, "BODY_STAGE_FD")
        return {fd for _, fd, _ in self.chain}

    def repeat(self):
        need(not self.closed and self.known, "BODY_STAGE_FD")
        parent = None
        for path, fd, mark in self.chain:
            need(
                body_identity(os.fstat(fd)) == body_identity(path.lstat()) == mark
                and fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC
                and not os.get_inheritable(fd),
                "BODY_STAGE_REPEAT",
            )
            if parent is not None:
                need(
                    body_identity(os.stat(path.name, dir_fd=parent, follow_symlinks=False)) == mark, "BODY_STAGE_REPEAT"
                )
            parent = fd
        need(bounded_names(self.fd, 2) == ({"public-wheels"} if self.child else set()), "BODY_STAGE_ROSTER")

    def admit_child(self, lane):
        need(not self.child and lane.parent == self.fd and lane.known and lane.count == 0, "BODY_STAGE_ROSTER")
        path, fd, prior = self.chain[-1]
        current = body_identity(os.fstat(fd))
        need(
            current[:-1] == prior[:-1]
            and current[-1] == prior[-1] + 1
            and lane.parent_identity == current
            and body_identity(path.lstat()) == current,
            "BODY_STAGE_ROSTER",
        )
        self.chain[-1] = (path, fd, current)
        self.child = True
        self.repeat()

    def close(self):
        if self.closed:
            return self.known
        self.closed = True
        for _, fd, _ in reversed(self.chain):
            if fd is None:
                continue
            try:
                result = self.close_fd(fd)
            except BaseException:
                result = False
            self.known = result is True and self.known
        self.chain.clear()
        return self.known


def custody_roster(lane, stage):
    expected = {0, 1, 2} | stage.descriptors()
    if lane.fd is not None:
        need(lane.fd not in expected, "BODY_STAGE_FD")
        expected.add(lane.fd)
    if lane.writer is not None:
        need(lane.writer not in expected, "BODY_STAGE_FD")
        expected.add(lane.writer)
    fd_roster(expected)


def create_custody(module, stage, rows, base, candidate, tags):
    global FILE_SCOPE, FILE_EVENTS, FILE_SCOPE_HIT
    need(FILE_SCOPE is None and FILE_EVENTS == 0, "BODY_FILE_SCOPE")
    FILE_SCOPE = ("mkdir", module.LEAF, stage.fd, None)
    FILE_SCOPE_HIT = False
    try:
        lane = module.Custody(stage.fd, rows, base, candidate, tags)
    finally:
        FILE_SCOPE = None
    if FILE_EVENTS != 1 or FILE_SCOPE_HIT is not True:
        try:
            retired = lane.retire()
        except BaseException:
            retired = False
        if retired is not True:
            raise Hold("BODY_CLOSE") from None
        need(False, "BODY_FILE_SCOPE")
    return lane


def begin_custody(module, lane, role):
    global FILE_SCOPE, FILE_EVENTS, FILE_SCOPE_HIT
    need(FILE_SCOPE is None and lane.count + 1 == FILE_EVENTS, "BODY_FILE_SCOPE")
    FILE_SCOPE = ("write", role.filename, lane.fd, module.WRITE)
    FILE_SCOPE_HIT = False
    try:
        sink = lane.begin(role)
    finally:
        FILE_SCOPE = None
    need(
        lane.count + 2 == FILE_EVENTS
        and FILE_SCOPE_HIT is True
        and type(sink) is types.MethodType
        and sink.__self__ is lane
        and sink.__func__ is type(lane).write,
        "BODY_FILE_SCOPE",
    )
    return sink


# Exact genuine metadata host stock extension; a new stock role refuses
# before the first body request, rather than silently broadening authority.
BODY_EXPECTED_STOCK = (95, 25133059, "31a4f9f60ae20728512eec85b0c17d473ac0b39124c29d5cca803f0ce041ebe1")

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

BODY_REASONS |= BODY_STOCK_DIAGNOSTIC_REASONS | {BODY_BASE_DIAGNOSTIC_COMPLETE, BODY_BASE_DIAGNOSTIC_SHAPE}


def body_base_count_diagnostic(stock, base_roles, ca):
    need(type(stock) is dict and type(base_roles) is dict, BODY_BASE_DIAGNOSTIC_SHAPE)
    need(
        type(stock["stock_roles"]) is int
        and stock["stock_roles"] == len(base_roles)
        and 1 <= len(base_roles) <= 256
        and type(stock["stock_bytes"]) is int
        and 0 < stock["stock_bytes"] <= 192 * 1024**2
        and stock["source_and_stock_repeat"] is True
        and stock["known_local_close"] is True
        and stock["network"] is False
        and stock["supplier_execution"] is False
        and stock["successor"] is False
        and type(ca) is bytes
        and all(type(stock[key]) is int and stock[key] > 0 for key in ("python_bytes", "tags", "ca_bytes"))
        and all(
            type(stock[key]) is str
            for key in ("stock_content_sha256", "python_sha256", "tag_sha256", "ca_sha256", "openssl")
        )
        and type(stock["ca_count"]) is dict
        and set(stock["ca_count"]) == {"x509", "x509_ca", "crl"}
        and all(type(value) is int and 0 <= value <= 4096 for value in stock["ca_count"].values()),
        BODY_BASE_DIAGNOSTIC_SHAPE,
    )
    counts = {label: [0, 0] for label in BODY_BASE_CLASS_LABELS}
    special = {
        EXECUTABLE: "CP_BINARY",
        str(CA): "CA",
        str(CACHE): "LOADER_CACHE",
        str(CONFIG): "OPENSSL_CONFIG",
    }
    for path, row in base_roles.items():
        need(
            type(path) is str
            and type(row) is tuple
            and len(row) == 2
            and type(row[0]) is tuple
            and len(row[0]) == 9
            and type(row[0][6]) is int
            and 0 <= row[0][6] <= 64 * 1024**2,
            BODY_BASE_DIAGNOSTIC_SHAPE,
        )
        if path in special:
            label = special[path]
        elif path.startswith("/usr/lib/python3.14/lib-dynload/"):
            label = "STDLIB_NATIVE_ROOT"
        elif path.startswith("/usr/lib/python3.14/"):
            label = "STDLIB_SOURCE_ROOT"
        else:
            need(path.startswith("/usr/"), BODY_BASE_DIAGNOSTIC_SHAPE)
            label = "OTHER_USR"
        counts[label][0] += 1
        counts[label][1] += row[0][6]
    need(
        all(counts[label][0] == 1 and counts[label][1] > 0 for label in special.values())
        and sum(row[0] for row in counts.values()) == stock["stock_roles"]
        and sum(row[1] for row in counts.values()) == stock["stock_bytes"]
        and counts["CP_BINARY"][1] == stock["python_bytes"]
        and counts["CA"][1] == stock["ca_bytes"],
        BODY_BASE_DIAGNOSTIC_SHAPE,
    )
    checks = [
        stock["stock_roles"] == BASE_STOCK[0],
        stock["stock_bytes"] == BASE_STOCK[1],
        stock["stock_content_sha256"] == BASE_STOCK[2],
        stock["python_bytes"] == PYTHON_PIN[0],
        stock["python_sha256"] == PYTHON_PIN[1],
        stock["tags"] == TAGS_PIN[0],
        stock["tag_sha256"] == TAGS_PIN[1],
        stock["ca_bytes"] == CA_PIN[0],
        stock["ca_sha256"] == CA_PIN[1],
        stock["ca_count"] == {"x509": 112, "x509_ca": 112, "crl": 0},
        stock["openssl"] == "OpenSSL 3.5.5 27 Jan 2026",
        pair(ca) == CA_PIN,
        stock["source_and_stock_repeat"] is True,
        stock["known_local_close"] is True,
    ]
    need(all(type(value) is bool for value in checks), BODY_BASE_DIAGNOSTIC_SHAPE)
    return {
        "roles": stock["stock_roles"],
        "bytes": stock["stock_bytes"],
        "classes": [[label, *counts[label]] for label in BODY_BASE_CLASS_LABELS],
        "checks": checks,
    }


def body_stock_base_diagnostic(stock, ca):
    base = (stock["stock_roles"], stock["stock_bytes"], stock["stock_content_sha256"])
    need(base[0] == BASE_STOCK[0], "BODY_STOCK_BASE_COUNT")
    need(base[1] == BASE_STOCK[1], "BODY_STOCK_BASE_BYTES")
    need(base[2] == BASE_STOCK[2], "BODY_STOCK_BASE_CONTENT")
    python = (stock["python_bytes"], stock["python_sha256"])
    need(python[0] == PYTHON_PIN[0], "BODY_STOCK_PYTHON_BYTES")
    need(python[1] == PYTHON_PIN[1], "BODY_STOCK_PYTHON_DIGEST")
    tags = (stock["tags"], stock["tag_sha256"])
    need(tags[0] == TAGS_PIN[0], "BODY_STOCK_TAG_COUNT")
    need(tags[1] == TAGS_PIN[1], "BODY_STOCK_TAG_DIGEST")
    ca_pin = (stock["ca_bytes"], stock["ca_sha256"])
    need(ca_pin[0] == CA_PIN[0], "BODY_STOCK_CA_BYTES")
    need(ca_pin[1] == CA_PIN[1], "BODY_STOCK_CA_DIGEST")
    need(stock["ca_count"] == {"x509": 112, "x509_ca": 112, "crl": 0}, "BODY_STOCK_CA_COUNTS")
    need(stock["openssl"] == "OpenSSL 3.5.5 27 Jan 2026", "BODY_STOCK_OPENSSL")
    need(pair(ca) == CA_PIN, "BODY_STOCK_CA_BODY")
    need(stock["source_and_stock_repeat"] is True, "BODY_STOCK_BASE_REPEAT")
    need(stock["known_local_close"] is True, "BODY_STOCK_BASE_CLOSE")


def body_stock_expanded_diagnostic(
    first, total, again, again_total, base_roles, idna_binding, owned, module_roster, hooks, cache
):
    need(first == again, "BODY_STOCK_EXP_REPEAT_ROLES")
    need(total == again_total, "BODY_STOCK_EXP_REPEAT_BYTES")
    expanded = (len(first), total, content_pin(first))
    need(expanded[0] == BODY_EXPECTED_STOCK[0], "BODY_STOCK_EXP_COUNT")
    need(expanded[1] == BODY_EXPECTED_STOCK[1], "BODY_STOCK_EXP_BYTES")
    need(expanded[2] == BODY_EXPECTED_STOCK[2], "BODY_STOCK_EXP_CONTENT")
    need(all(first.get(path) == role for path, role in base_roles.items()), "BODY_STOCK_EXP_BASE_ROLES")
    need(EXECUTABLE in first, "BODY_STOCK_EXP_EXEC_PRESENT")
    need((first[EXECUTABLE][0][6], first[EXECUTABLE][1]) == PYTHON_PIN, "BODY_STOCK_EXP_EXEC_PIN")
    need(same_builtin_idna_binding(idna_binding), "BODY_STOCK_EXP_IDNA")
    need(own_modules_match(owned), "BODY_STOCK_EXP_OWN_MODULES")
    need(set(sys.modules) == set(module_roster), "BODY_STOCK_EXP_MODULE_NAMES")
    need(all(sys.modules[name] is module for name, module in module_roster.items()), "BODY_STOCK_EXP_MODULE_IDENTITY")
    need(identity_roster() == hooks, "BODY_STOCK_EXP_HOOKS")
    need(cache_matches(cache), "BODY_STOCK_EXP_CACHE")
    need(not AUDIT_STICKY, "BODY_STOCK_EXP_AUDIT")


def body_main():
    global PHASE, DEADLINE, BODY_SCOPE, BODY_ORDINAL, BODY_COMPLETED, BODY_BYTES
    global NETWORK_ATTEMPTED, SOCKET_CLOSE_KNOWN, CUSTODY_CLOSE_KNOWN, BODY_BASE_DIAGNOSTIC
    stage = None
    custody = None
    transport = None
    result = None
    try:
        stock, base_roles, ca, tags = stock_main()
        PHASE = "body-before"
        BODY_BASE_DIAGNOSTIC = body_base_count_diagnostic(stock, base_roles, ca)
        body_stock_base_diagnostic(stock, ca)
        raise Hold(BODY_BASE_DIAGNOSTIC_COMPLETE)
        owned = load_own_modules()
        replay_module = sys.modules["flitz_semgrep_private_metadata_replay"]
        direct_module = sys.modules["flitz_semgrep_private_wheel_body_direct"]
        transfer_module = sys.modules["flitz_semgrep_private_pypi_transport"]
        custody_module = sys.modules["flitz_semgrep_private_wheel_custody"]
        base, candidate = exact_lock()
        rows = EXACT_ROWS.encode("ascii")
        plan = replay_module.replay(rows, base, candidate, tags)
        transport = direct_module.WheelBodyTransport(ca, rows, base, candidate, tags)
        need(
            plan == transport.replay and transport.plan == plan.public and len(plan.held_semgrep) == 2,
            "BODY_LOCAL_REPLAY",
        )
        prewarm_wheel(transfer_module, direct_module, transport.plan[0], transport.context)
        idna_binding = prewarm_fixed_idna("files.pythonhosted.org", transport.context)
        need(
            transport.count == transport.scope.count == 0
            and not transport.scope.active
            and not transport.scope.failed
            and transport.scope.known_close,
            "BODY_SEQUENCE",
        )

        DEADLINE = time.monotonic() + 120.0
        first, total = stock_closure()
        module_roster = dict(sys.modules)
        hooks, cache = identity_roster(), stock_cache()
        again, again_total = stock_closure()
        body_stock_expanded_diagnostic(
            first, total, again, again_total, base_roles, idna_binding, owned, module_roster, hooks, cache
        )
        fd_roster({0, 1, 2})
        PHASE = "body-stage"
        need(type(sys.argv) is list and len(sys.argv) == 3 and sys.argv[0] == "-", "BODY_STAGE_PATH")
        stage = BodyStage(body_stage_path(sys.argv[1]), body_mark(sys.argv[2]), custody_module.known_close)
        fd_roster({0, 1, 2} | stage.descriptors())
        custody = create_custody(custody_module, stage, rows, base, candidate, tags)
        need(custody.plan == transport.plan, "BODY_LOCAL_REPLAY")
        stage.admit_child(custody)
        custody_roster(custody, stage)

        PHASE = "body-transfer"
        for index, choice in enumerate(transport.plan):
            BODY_ORDINAL = index
            need(
                transport.count == transport.scope.count == custody.count == BODY_COMPLETED == index
                and not transport.scope.active
                and not transport.scope.failed
                and transport.scope.known_close
                and not custody.failed
                and custody.known
                and not AUDIT_STICKY
                and set(sys.modules) == set(module_roster)
                and all(sys.modules[name] is module for name, module in module_roster.items())
                and same_builtin_idna_binding(idna_binding)
                and own_modules_match(owned)
                and identity_roster() == hooks
                and cache_matches(cache),
                "BODY_SEQUENCE",
            )
            stage.repeat()
            custody_roster(custody, stage)
            sink = begin_custody(custody_module, custody, choice)
            custody_roster(custody, stage)
            NETWORK_ATTEMPTED = True
            SOCKET_CLOSE_KNOWN = False
            BODY_SCOPE = transport.scope
            try:
                transfer = transport.get_wheel(choice, sink)
            finally:
                BODY_SCOPE = None
                SOCKET_CLOSE_KNOWN = transport.scope.known_close is True and not transport.scope.active
            need(
                SOCKET_CLOSE_KNOWN
                and transport.count == transport.scope.count == index + 1
                and not transport.scope.failed,
                "BODY_SEQUENCE",
            )
            custody_roster(custody, stage)
            custody.finish_role(choice, transfer)
            need(custody.count == index + 1 and custody.known, "BODY_RECEIPT")
            custody_roster(custody, stage)
            BODY_COMPLETED = index + 1
            BODY_BYTES += choice.extent
            if index == 0:
                # A different publisher host must not introduce an unmeasured
                # resolver/map/module extension before a second GET.
                DEADLINE = time.monotonic() + 120.0
                early, early_total = stock_closure()
                reason = extension_file_reason(first, early, total, early_total)
                if reason is not None:
                    raise Hold(reason)
                reason = extension_module_reason(module_roster, dict(sys.modules))
                if reason is not None:
                    raise Hold(reason)
                need(
                    same_builtin_idna_binding(idna_binding)
                    and own_modules_match(owned)
                    and identity_roster() == hooks
                    and cache_matches(cache)
                    and not AUDIT_STICKY
                    and AUDIT_PROBE == 1,
                    "BODY_STOCK",
                )
                stage.repeat()
                custody_roster(custody, stage)

        PHASE = "body-final"
        transport.finish()
        receipt = custody.finish()
        need(
            type(receipt) is dict
            and receipt
            == {
                "state": "PUBLIC_WHEEL_CUSTODY_ONLY",
                "count": 68,
                "bytes": 15654236,
                "roster_sha256": BODY_ROSTER_SHA,
                "knownLocalClose": True,
                "coldRepeat": True,
                "supplierExecution": False,
                "installer": False,
                "distribution": False,
                "successor": False,
            }
            and transport.finished is True
            and BODY_COMPLETED == 68
            and BODY_BYTES == 15654236
            and FILE_EVENTS == 69
            and FILE_SCOPE is None
            and SOCKET_CLOSE_KNOWN,
            "BODY_RECEIPT",
        )
        stage.repeat()
        custody_roster(custody, stage)
        DEADLINE = time.monotonic() + 120.0
        final, final_total = stock_closure()
        need(
            first == final
            and final_total == total
            and not AUDIT_STICKY
            and AUDIT_PROBE == 1
            and set(sys.modules) == set(module_roster)
            and all(sys.modules[name] is module for name, module in module_roster.items())
            and own_modules_match(owned)
            and same_builtin_idna_binding(idna_binding)
            and identity_roster() == hooks
            and cache_matches(cache),
            "BODY_STOCK",
        )
        ca_again, ca_digest, ca_body = stable_path(CA, 4 * 1024**2, collect=True)
        need((ca_again[6], ca_digest) == CA_PIN and ca_body == ca, "CA_REPEAT")
        stage.repeat()
        custody_roster(custody, stage)
        result = {
            "state": "OBSERVED_PRIVATE_PUBLIC_WHEEL_CUSTODY_ONLY",
            "stock": stock,
            "extended_stock_roles": len(first),
            "extended_stock_bytes": total,
            "extended_stock_content_sha256": content_pin(first),
            "stock_repeat": True,
            "custody": receipt,
            "file_audit_events": FILE_EVENTS,
            "network_attempted": True,
            "socket_close_known": True,
            "metadata_gets": 0,
            "local_semgrep_gets": 0,
            "supplier_execution": False,
            "installer": False,
            "successor": False,
        }
    except BaseException as error:
        if type(error) is Hold and str(error) == "BODY_CLOSE":
            CUSTODY_CLOSE_KNOWN = False
        mod = sys.modules.get("flitz_semgrep_private_wheel_custody")
        if mod is not None and type(error) is mod.CloseHold:
            CUSTODY_CLOSE_KNOWN = False
        if transport is not None:
            SOCKET_CLOSE_KNOWN = transport.scope.known_close is True and not transport.scope.active
        raise
    finally:
        known = True
        if custody is not None:
            try:
                known = custody.retire() is True and known
            except BaseException:
                known = False
        if stage is not None:
            try:
                known = stage.close() is True and known
            except BaseException:
                known = False
        CUSTODY_CLOSE_KNOWN = CUSTODY_CLOSE_KNOWN and known
        if not CUSTODY_CLOSE_KNOWN:
            raise Hold("BODY_CLOSE") from None
    need(result is not None and CUSTODY_CLOSE_KNOWN, "BODY_RECEIPT")
    fd_roster({0, 1, 2})
    result["custody_close_known"] = True
    output = "FLITZ_PRIVATE_WHEEL_BODY " + json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
    need(len(output.encode("ascii")) + 1 <= 8192, "BODY_RECEIPT")
    print(output, flush=True)


try:
    body_main()
except BaseException as error:
    reason = "AUDIT" if AUDIT_STICKY else "UNEXPECTED"
    if not AUDIT_STICKY:
        if type(error) is Hold and str(error) in REFUSALS | META_REASONS | BODY_REASONS:
            reason = str(error)
        else:
            labels = (
                "flitz_semgrep_private_wheel_mirror",
                "flitz_semgrep_private_pypi_transport",
                "flitz_semgrep_private_wheel_body_direct",
                "flitz_semgrep_private_wheel_custody",
                "semgrep_private_registry_replay",
            )
            for name in labels:
                module = sys.modules.get(name)
                for kind in ("Hold", "TransportHold", "GateHold", "Refusal", "CustodyHold", "CloseHold"):
                    cls = getattr(module, kind, None)
                    if cls is not None and type(error) is cls:
                        value = getattr(error, "reason", None)
                        if type(value) is not str:
                            value = str(error)
                        if value in META_REASONS | BODY_REASONS:
                            reason = value
    phases = (
        "boundary",
        "stock-tag",
        "stock-ca",
        "stock-closure",
        "body-before",
        "body-stage",
        "body-transfer",
        "body-final",
    )
    ordinal = BODY_ORDINAL if PHASE.startswith("body") else STOCK_ORDINAL
    print(
        "FLITZ_PRIVATE_WHEEL_BODY "
        + json.dumps(
            {
                "state": "HOLD",
                "phase": PHASE if PHASE in phases else "unknown",
                "reason": reason,
                "ordinal": ordinal if type(ordinal) is int and -1 <= ordinal < 256 else -1,
                "network_attempted": NETWORK_ATTEMPTED,
                "completed": BODY_COMPLETED,
                "socket_close_known": SOCKET_CLOSE_KNOWN,
                "wheel_bytes": BODY_BYTES,
                "custody_close_known": CUSTODY_CLOSE_KNOWN,
                "supplier_execution": False,
                "successor": False,
                **(
                    {"baseDiagnostic": BODY_BASE_DIAGNOSTIC}
                    if PHASE == "body-before"
                    and BODY_BASE_DIAGNOSTIC is not None
                    and reason in (*BODY_BASE_CHECK_LABELS, BODY_BASE_DIAGNOSTIC_COMPLETE)
                    else {}
                ),
            },
            sort_keys=True,
            separators=(",", ":"),
        ),
        flush=True,
    )
    raise SystemExit(78) from None
