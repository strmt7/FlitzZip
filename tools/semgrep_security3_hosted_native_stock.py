"""First-party hosted inert compiler-role census for native ABI query A0.

No compiler, assembler, linker, native probe, supplier, subprocess, network,
policy application, scanner, install, lock activation or distribution.
"""

# Only newly authored original expression owned by Efstratios Mitridis is
# designated under LICENSES/Flitz-Noncommercial-1.0.txt. Existing and derived
# material, standard interfaces, dependencies, data and historical grants
# retain their independently applicable terms. No title or release claim.

import hashlib
import json
import os
import re
import resource
import stat
import struct
import sys
import time
from pathlib import Path

MIB = 1024 * 1024
PYTHON = Path("/usr/bin/python3.14")
LIB = Path("/usr/lib/x86_64-linux-gnu")
GCC = Path("/usr/lib/gcc/x86_64-linux-gnu/15")
GCC_EXEC = Path("/usr/libexec/gcc/x86_64-linux-gnu/15")
PKG_STATUS = Path("/var/lib/dpkg/status")
PKG_INFO = Path("/var/lib/dpkg/info")
CACHE = Path("/etc/ld.so.cache")
PRELOAD = Path("/etc/ld.so.preload")
STOCK_TOOLS = tuple(
    Path("/usr/bin") / name
    for name in (
        "bash",
        "gnustat",
        "gnureadlink",
        "gnusha256sum",
        "git",
        "gnumktemp",
        "gnuenv",
        "gnumkdir",
        "gnurealpath",
        "python3.14",
    )
)
PHASES = frozenset(
    {
        "startup",
        "source",
        "stage",
        "stock-python",
        "stock-loader",
        "package-status",
        "package-file-list",
        "fixed-tool-roles",
        "fixed-header-roles",
        "fixed-link-roles",
        "elf-named-closure",
        "repeat",
        "internal",
    }
)
PHASE = "startup"
ROLE_ORDINAL = -1
ROLE_REGION = "none"
ROLE_PREDICATE = "none"
ROLE_DIAGNOSTIC_PHASES = frozenset({"fixed-tool-roles", "fixed-header-roles", "fixed-link-roles", "elf-named-closure"})
ROLE_REGIONS = frozenset({"body", "aggregate", "package", "row", "pending", "alias", "closure"})
ROLE_PREDICATES = frozenset(
    {
        "alias-canonical",
        "alias-link-owner",
        "alias-lstat",
        "alias-path",
        "alias-readlink",
        "alias-repeat",
        "alias-resolution",
        "alias-role",
        "alias-target-grammar",
        "alias-target-role",
        "body-canonical-regular",
        "body-exact-mode",
        "body-hash-init",
        "body-held-final",
        "body-held-initial",
        "body-lstat",
        "body-open",
        "body-owner-link-mode-extent",
        "body-path-repeat",
        "body-read",
        "body-read-extent",
        "closure-next-roles",
        "closure-pending-init",
        "closure-pending-role-set",
        "closure-required-roles",
        "closure-select-role",
        "elf-dynamic-geometry",
        "elf-dynamic-table",
        "elf-dynamic-terminator",
        "elf-header",
        "elf-interpreter",
        "elf-load-segment",
        "elf-loader-extension",
        "elf-needed",
        "elf-program-table",
        "elf-segment-record",
        "elf-shared-interpreter",
        "elf-soname",
        "elf-string-mapping",
        "elf-string-table",
        "package-association",
        "package-declared-role",
        "package-list-exact-role",
        "package-list-parse",
        "package-status-join",
        "parent-canonical",
        "parent-protected",
        "role-archive",
        "role-nonempty",
        "role-object",
        "role-owner-exec",
        "role-path",
        "role-record",
        "role-text",
        "role-total",
    }
)
STICKY_FORBIDDEN = False
FORBIDDEN_EVENTS = frozenset(
    {
        "os.system",
        "os.exec",
        "os.posix_spawn",
        "os.spawn",
        "os.fork",
        "os.forkpty",
        "subprocess.Popen",
        "os.remove",
        "os.rename",
        "os.mkdir",
        "os.rmdir",
        "os.symlink",
        "os.link",
        "os.chmod",
        "os.chown",
        "os.utime",
        "os.truncate",
        "os.putenv",
        "os.unsetenv",
        "os.kill",
        "os.killpg",
    }
)
# The role list is finite. Versions and bytes from the current host are not
# presumed from public image metadata. A missing role is a census HOLD.
# Each tuple: fixed label, exact canonical ordinary path, expected file kind,
# candidate package name. Package association is declared metadata only.
TOOL_ROLES = (
    ("gcc-driver", "/usr/bin/x86_64-linux-gnu-gcc-15", "exec", "gcc-15-x86-64-linux-gnu"),
    ("cc1", str(GCC_EXEC / "cc1"), "exec", "cpp-15-x86-64-linux-gnu"),
    ("collect2", str(GCC_EXEC / "collect2"), "exec", "gcc-15-x86-64-linux-gnu"),
    ("assembler", "/usr/bin/x86_64-linux-gnu-as", "exec", "binutils-x86-64-linux-gnu"),
    ("linker", "/usr/bin/x86_64-linux-gnu-ld.bfd", "exec", "binutils-x86-64-linux-gnu"),
    ("link-plugin", str(GCC_EXEC / "liblto_plugin.so"), "shared", "gcc-15-x86-64-linux-gnu"),
)
HEADER_ROLES = tuple(
    (label, "/usr/include/" + path, "header", package)
    for label, path, package in (
        ("dirent", "dirent.h", "libc6-dev"),
        ("errno", "errno.h", "libc6-dev"),
        ("fcntl", "fcntl.h", "libc6-dev"),
        ("limits", "limits.h", "libc6-dev"),
        ("landlock-uapi", "linux/landlock.h", "linux-libc-dev"),
        ("stdint", "stdint.h", "libc6-dev"),
        ("stdio", "stdio.h", "libc6-dev"),
        ("string", "string.h", "libc6-dev"),
        ("resource", "x86_64-linux-gnu/sys/resource.h", "libc6-dev"),
        ("stat", "x86_64-linux-gnu/sys/stat.h", "libc6-dev"),
        ("syscall", "x86_64-linux-gnu/sys/syscall.h", "libc6-dev"),
        ("sysmacros", "x86_64-linux-gnu/sys/sysmacros.h", "libc6-dev"),
        ("types", "x86_64-linux-gnu/sys/types.h", "libc6-dev"),
        ("unistd", "unistd.h", "libc6-dev"),
    )
) + tuple(
    ("gcc-" + name[:-2], str(GCC / "include" / name), "header", "libgcc-15-dev")
    for name in ("stdbool.h", "stdint.h", "limits.h", "stddef.h", "stdarg.h", "syslimits.h")
)
LINK_ROLES = (
    ("scrt1", str(LIB / "Scrt1.o"), "object", "libc6-dev"),
    ("crti", str(LIB / "crti.o"), "object", "libc6-dev"),
    ("crtn", str(LIB / "crtn.o"), "object", "libc6-dev"),
    ("crtbegin-s", str(GCC / "crtbeginS.o"), "object", "libgcc-15-dev"),
    ("crtend-s", str(GCC / "crtendS.o"), "object", "libgcc-15-dev"),
    ("libc-script", str(LIB / "libc.so"), "script", "libc6-dev"),
    ("libc-nonshared", str(LIB / "libc_nonshared.a"), "archive", "libc6-dev"),
    ("libgcc", str(GCC / "libgcc.a"), "archive", "libgcc-15-dev"),
)
# Candidate SONAME routes are fixed. The actual canonical target is admitted
# only beneath this exact protected directory, with this role's finite numeric
# suffix family. Unknown dependencies cause HOLD; no dynamic loader is invoked.
# Version suffix and body digest are metadata; no path or filesystem identity is exported.
LIB_ROLES = (
    ("ld-linux-x86-64.so.2", "libc6"),
    ("libc.so.6", "libc6"),
    ("libm.so.6", "libc6"),
    ("libdl.so.2", "libc6"),
    ("libpthread.so.0", "libc6"),
    ("librt.so.1", "libc6"),
    ("libgcc_s.so.1", "libgcc-s1"),
    ("libstdc++.so.6", "libstdc++6"),
    ("libcc1.so.0", "libcc1-0"),
    ("libgmp.so.10", "libgmp10"),
    ("libmpc.so.3", "libmpc3"),
    ("libmpfr.so.6", "libmpfr6"),
    ("libisl.so.23", "libisl23"),
    ("libzstd.so.1", "libzstd1"),
    ("libz.so.1", "zlib1g"),
    ("libbfd-2.46-system.so", "libbinutils"),
    ("libopcodes-2.46-system.so", "libbinutils"),
    ("libctf.so.0", "libctf0"),
    ("libctf-nobfd.so.0", "libctf-nobfd0"),
    ("libjansson.so.4", "libjansson4"),
    ("libsframe.so.3", "libsframe3"),
)
ROLE_SPECS = TOOL_ROLES + HEADER_ROLES + LINK_ROLES
LIB_INDEX = {name: index for index, (name, _package) in enumerate(LIB_ROLES)}
PACKAGES = tuple(sorted({row[3] for row in ROLE_SPECS} | {row[1] for row in LIB_ROLES}))
ROLE_CAP = 128 * MIB
TOTAL_CAP = 512 * MIB
BODY_CAP = 16 * MIB
DYNAMIC_CAP = 4096
LIMITS = (
    (resource.RLIMIT_AS, 768 * MIB),
    (resource.RLIMIT_CPU, 150),
    (resource.RLIMIT_FSIZE, MIB),
    (resource.RLIMIT_NOFILE, 128),
    (resource.RLIMIT_CORE, 0),
)


class Hold(ValueError):
    pass


def need(ok):
    if not ok:
        raise Hold()


def role_step(label):
    global ROLE_PREDICATE
    if PHASE in ROLE_DIAGNOSTIC_PHASES:
        ROLE_PREDICATE = label


def audit(event, args):
    global STICKY_FORBIDDEN
    forbidden = event in FORBIDDEN_EVENTS or event.startswith(("socket.", "ctypes."))
    if event == "open":
        mode = args[1] if len(args) > 1 else None
        flags = args[2] if len(args) > 2 else None
        forbidden |= isinstance(mode, str) and any(ch in mode for ch in "wax+")
        forbidden |= type(flags) is int and bool(
            flags & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC | os.O_APPEND)
        )
    if forbidden:
        STICKY_FORBIDDEN = True
        raise Hold()


def mark(row):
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


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def bounded_names(path, cap):
    result = set()
    with os.scandir(path) as iterator:
        for entry in iterator:
            need(len(result) < cap and entry.name not in result)
            result.add(entry.name)
    return result


def same_dir(path, uid, mode):
    row = path.lstat()
    need(path.is_absolute() and path.resolve(strict=True) == path and stat.S_ISDIR(row.st_mode))
    need(row.st_uid == uid and stat.S_IMODE(row.st_mode) == mode)
    return row.st_dev, row.st_ino, row.st_uid, row.st_gid, row.st_mode


def protected_parent(path):
    role_step("parent-canonical")
    need(path.is_absolute() and path.resolve(strict=True) == path)
    for parent in (path, *path.parents):
        role_step("parent-protected")
        row = parent.lstat()
        need(stat.S_ISDIR(row.st_mode) and row.st_uid == 0 and not row.st_mode & 0o7022)


def held(path, owner, cap, deadline, mode=None, collect=False):
    role_step("body-lstat")
    row = path.lstat()
    role_step("body-canonical-regular")
    need(path.is_absolute() and path.resolve(strict=True) == path and stat.S_ISREG(row.st_mode))
    role_step("body-owner-link-mode-extent")
    need(row.st_uid == owner and row.st_nlink == 1 and not row.st_mode & 0o7022 and 0 <= row.st_size <= cap)
    if mode is not None:
        role_step("body-exact-mode")
        need(stat.S_IMODE(row.st_mode) == mode)
    role_step("body-hash-init")
    digest = hashlib.sha256()
    parts = []
    count = 0
    role_step("body-open")
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    with os.fdopen(fd, "rb") as stream:
        role_step("body-held-initial")
        need(mark(os.fstat(stream.fileno())) == mark(row))
        while True:
            role_step("body-read")
            need(time.monotonic() < deadline)
            data = stream.read(min(MIB, row.st_size + 1 - count))
            if not data:
                break
            count += len(data)
            role_step("body-read-extent")
            need(count <= row.st_size)
            digest.update(data)
            if collect:
                parts.append(data)
        role_step("body-held-final")
        need(count == row.st_size and mark(os.fstat(stream.fileno())) == mark(row))
    role_step("body-path-repeat")
    need(mark(path.lstat()) == mark(row))
    return (mark(row), digest.hexdigest()), b"".join(parts) if collect else None


def protected(path, deadline):
    need(path.is_relative_to(Path("/usr")))
    protected_parent(path.parent)
    return held(path, 0, ROLE_CAP, deadline)[0]


def own_status():
    with Path("/proc/self/status").open("rb") as stream:
        raw = stream.read(16385)
    need(len(raw) <= 16384)
    for name in (b"CapInh", b"CapPrm", b"CapEff", b"CapAmb"):
        need(re.findall(rb"^" + name + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16])
    need(re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"])
    need(bounded_names(Path("/proc/self/task"), 1) == {str(os.getpid())})


def boundary(stage):
    need(sys.platform == "linux" and os.uname().machine == "x86_64")
    need(sys.version_info[:3] == (3, 14, 4) and sys.implementation.name == "cpython")
    need(sys.executable == str(PYTHON) and Path("/proc/self/exe").resolve(strict=True) == PYTHON)
    need(os.readlink("/proc/self/exe") == str(PYTHON))
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.ignore_environment)
    need(sys.flags.dont_write_bytecode and sys.flags.optimize == 0)
    need(sys.path == ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"])
    need(os.getuid() == os.geteuid() and os.getuid() != 0 and os.getgid() == os.getegid())
    need(set(os.environ) == {"PATH", "HOME", "TMPDIR", "LANG", "LC_ALL"})
    need(os.environ["PATH"] == "/usr/bin:/bin" and os.environ["LANG"] == os.environ["LC_ALL"] == "C.UTF-8")
    need(os.environ["HOME"] == str(stage / "home") and os.environ["TMPDIR"] == str(stage / "tmp"))
    alias = Path("/usr/bin/python3")
    protected_parent(alias.parent)
    need(alias.is_symlink() and alias.lstat().st_uid == 0 and os.readlink(alias) == "python3.14")
    need(alias.resolve(strict=True) == PYTHON)
    own_status()


def stock_snapshot(deadline, stage):
    boundary(stage)
    paths = set(STOCK_TOOLS)
    for entry in sys.path:
        path = Path(entry)
        protected_parent(path.parent if path.suffix == ".zip" else path)
        if path.suffix == ".zip" and os.path.lexists(path):
            paths.add(path)
    for module in tuple(sys.modules.values()):
        spec = getattr(module, "__spec__", None)
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            path = Path(origin)
            need(path.is_absolute())
            paths.add(path.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16)
            for location in locations:
                protected_parent(Path(location).resolve(strict=True))
    with Path("/proc/self/maps").open("rb") as stream:
        maps = stream.read(MIB + 1)
    need(len(maps) <= MIB)
    for line in maps.decode("utf-8", "strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"))
            resolved = path.resolve(strict=True)
            paths.add(resolved)
    need(1 <= len(paths) <= 256)
    result = {}
    total = 0
    for path in sorted(paths):
        row = protected(path, deadline)
        total += row[0][6]
        need(total <= 160 * MIB)
        result[str(path)] = row
    return result


def source_stamp(path, extent, digest, deadline):
    need(0 < extent <= MIB and re.fullmatch(r"[0-9a-f]{64}", digest) is not None)
    value, _ = held(path, os.getuid(), extent, deadline)
    need(value[0][6] == extent and value[1] == digest)
    return value


def stage_stamp(stage):
    need(stage.parent == Path("/home/runner/work/_temp"))
    need(re.fullmatch(r"flitz-security3-hosted-native-stock-[A-Za-z0-9]{8}", stage.name) is not None)
    uid = os.getuid()
    marks = [same_dir(stage, uid, 0o700)]
    need(bounded_names(stage, 2) == {"home", "tmp"})
    for name in ("home", "tmp"):
        child = stage / name
        marks.append(same_dir(child, uid, 0o700))
        need(bounded_names(child, 0) == set())
    return tuple(marks)


def root_body(path, cap, deadline, collect=True):
    protected_parent(path.parent)
    return held(path, 0, cap, deadline, collect=collect)


def parse_package_status(raw):
    need(0 < len(raw) <= BODY_CAP and b"\0" not in raw and b"\r" not in raw)
    paragraphs = raw.decode("utf-8", "strict").split("\n\n")
    need(1 <= len(paragraphs) <= 8192)
    found = {}
    for paragraph in paragraphs:
        values = {}
        for line in paragraph.splitlines():
            if line.startswith((" ", "\t")) or ":" not in line:
                continue
            key, value = line.split(":", 1)
            if key in {"Package", "Architecture", "Status", "Version"}:
                need(key not in values and value.startswith(" "))
                values[key] = value[1:]
        name = values.get("Package")
        if name not in PACKAGES or values.get("Architecture") != "amd64":
            continue
        need(name not in found and values.get("Status") == "install ok installed")
        version = values.get("Version", "")
        need(re.fullmatch(r"[0-9A-Za-z.+:~_-]{1,80}", version) is not None)
        found[name] = version
    return found


def package_status(deadline):
    row, raw = root_body(PKG_STATUS, BODY_CAP, deadline)
    return row, parse_package_status(raw)


def parse_package_file_list(raw):
    need(0 < len(raw) <= BODY_CAP and b"\0" not in raw and b"\r" not in raw and raw.endswith(b"\n"))
    entries = raw.decode("utf-8", "strict").splitlines()
    need(1 <= len(entries) <= 131072 and len(entries) == len(set(entries)))
    for entry in entries:
        need(entry.startswith("/") and len(entry) <= 4096 and not any(ord(ch) < 32 for ch in entry))
    return frozenset(entries)


def package_file_list(package, deadline):
    plain = PKG_INFO / (package + ".list")
    arch = PKG_INFO / (package + ":amd64.list")
    protected_parent(PKG_INFO)
    role_step("package-list-exact-role")
    names = [path for path in (plain, arch) if os.path.lexists(path)]
    need(len(names) == 1)
    row, raw = root_body(names[0], BODY_CAP, deadline)
    role_step("package-list-parse")
    return names[0], row, parse_package_file_list(raw)


def declared(path, paths):
    name = str(path)
    alternatives = {name}
    if name.startswith("/usr/lib/"):
        alternatives.add(name.removeprefix("/usr"))
    return bool(alternatives & paths)


def span(raw, offset, size):
    need(type(offset) is int and type(size) is int and 0 <= offset <= len(raw) and 0 <= size <= len(raw) - offset)
    return raw[offset : offset + size]


def elf_header(raw):
    need(len(raw) >= 64 and raw[:7] == b"\x7fELF\x02\x01\x01" and raw[7] in (0, 3))
    row = struct.unpack_from("<HHIQQQIHHHHHH", raw, 16)
    need(row[1] == 62 and row[2] == 1 and row[7] == 64)
    return row


def cstring(raw, start):
    need(type(start) is int and 0 <= start < len(raw))
    end = raw.find(b"\0", start, min(len(raw), start + 257))
    need(start < end <= start + 256)
    value = raw[start:end].decode("ascii", "strict")
    need(re.fullmatch(r"[A-Za-z0-9.+_-]{1,256}", value) is not None)
    return value


def dynamic_elf(raw, expected_kind, soname=None):
    role_step("elf-header")
    kind, _machine, _version, _entry, phoff, _shoff, _flags, _ehsize, phentsize, phnum, *_ = elf_header(raw)
    role_step("elf-program-table")
    need(kind in (2, 3) and phentsize == 56 and 1 <= phnum <= 64)
    span(raw, phoff, phnum * phentsize)
    loads, dynamic, interp = [], [], []
    for index in range(phnum):
        role_step("elf-segment-record")
        typ, flags, offset, virtual, _physical, filesz, memsz, _align = struct.unpack_from(
            "<IIQQQQQQ",
            raw,
            phoff + index * phentsize,
        )
        span(raw, offset, filesz)
        if typ == 1:
            role_step("elf-load-segment")
            need(filesz <= memsz and not (flags & 2 and flags & 1))
            loads.append((offset, virtual, filesz))
        elif typ == 2:
            dynamic.append((offset, filesz))
        elif typ == 3:
            interp.append(span(raw, offset, filesz))
    role_step("elf-dynamic-geometry")
    need(loads and len(dynamic) == 1)
    if expected_kind == "exec":
        role_step("elf-interpreter")
        need(interp == [b"/lib64/ld-linux-x86-64.so.2\0"])
    else:
        role_step("elf-shared-interpreter")
        # glibc's libc is a directly runnable shared object with the fixed
        # interpreter. No other shared role admits PT_INTERP.
        if expected_kind == "shared" and soname == "libc.so.6":
            need(kind == 3 and interp == [b"/lib64/ld-linux-x86-64.so.2\0"])
        else:
            need(not interp and kind == 3)
    role_step("elf-dynamic-table")
    offset, extent = dynamic[0]
    need(extent % 16 == 0 and 1 <= extent // 16 <= DYNAMIC_CAP)
    rows = [struct.unpack_from("<qQ", raw, offset + index * 16) for index in range(extent // 16)]
    nulls = [index for index, row in enumerate(rows) if row[0] == 0]
    role_step("elf-dynamic-terminator")
    need(nulls and all(row == (0, 0) for row in rows[nulls[0] :]))
    rows = rows[: nulls[0]]
    # No RPATH/RUNPATH/AUDIT/DEPAUDIT/AUXILIARY/FILTER or DT_CONFIG loader extension.
    forbidden = {15, 29, 0x6FFFFEFA, 0x6FFFFEFB, 0x6FFFFEFC, 0x7FFFFFFD, 0x7FFFFFFF}
    role_step("elf-loader-extension")
    need(not any(tag in forbidden for tag, _ in rows))
    locs = [value for tag, value in rows if tag == 5]
    sizes = [value for tag, value in rows if tag == 10]
    role_step("elf-string-table")
    need(len(locs) == len(sizes) == 1 and 1 <= sizes[0] <= BODY_CAP)
    candidates = [
        offset + locs[0] - virtual
        for offset, virtual, filesz in loads
        if virtual <= locs[0] and sizes[0] <= filesz - (locs[0] - virtual)
    ]
    role_step("elf-string-mapping")
    need(len(candidates) == 1)
    strings = span(raw, candidates[0], sizes[0])
    role_step("elf-needed")
    needed = tuple(cstring(strings, value) for tag, value in rows if tag == 1)
    need(len(needed) <= 32 and len(needed) == len(set(needed)))
    role_step("elf-soname")
    names = tuple(cstring(strings, value) for tag, value in rows if tag == 14)
    need(len(names) <= 1)
    if soname is not None:
        need(names == (soname,))
    else:
        need(expected_kind == "shared" or not names)
    return needed


def library_target(name, target):
    role_step("alias-target-role")
    need(name in LIB_INDEX)
    if target.startswith(str(LIB) + "/"):
        target = target[len(str(LIB)) + 1 :]
    role_step("alias-target-grammar")
    need(re.fullmatch(re.escape(name) + r"(?:\.[0-9]{1,4}){0,3}", target) is not None)
    return LIB / target


def alias_path(name):
    role_step("alias-role")
    need(name in LIB_INDEX)
    path = LIB / name
    protected_parent(LIB)
    role_step("alias-lstat")
    row = path.lstat()
    if stat.S_ISLNK(row.st_mode):
        role_step("alias-link-owner")
        need(row.st_uid == 0)
        role_step("alias-readlink")
        target = os.readlink(path)
        # One exact same-directory member. No arbitrary symlink chain.
        resolved = library_target(name, target)
        role_step("alias-resolution")
        need(path.resolve(strict=True) == resolved and not resolved.is_symlink())
    else:
        resolved = path
    role_step("alias-canonical")
    need(resolved.parent == LIB and resolved.resolve(strict=True) == resolved)
    role_step("alias-repeat")
    need(mark(path.lstat()) == mark(row))
    return resolved, mark(row)


def ordinary_role(path, kind, deadline):
    row, raw = root_body(path, ROLE_CAP, deadline)
    role_step("role-nonempty")
    need(row[0][6] > 0 and raw)
    if kind == "exec":
        role_step("role-owner-exec")
        need(bool(row[0][2] & 0o100))
        return row, dynamic_elf(raw, kind)
    if kind == "shared":
        return row, dynamic_elf(raw, kind)
    if kind == "object":
        role_step("role-object")
        hdr = elf_header(raw)
        need(hdr[0] == 1 and hdr[9] == 0)
    elif kind == "archive":
        role_step("role-archive")
        need(raw.startswith(b"!<arch>\n"))
    else:
        role_step("role-text")
        need(kind in {"header", "script"} and b"\0" not in raw and len(raw) <= MIB)
    return row, ()


def exact_loader_alias():
    # Fixed x64 interpreter alias only. Both levels are protected and repeated.
    link_dir = Path("/lib64")
    row = link_dir.lstat()
    need(stat.S_ISLNK(row.st_mode) and row.st_uid == 0)
    need(os.readlink(link_dir) in ("usr/lib64", "/usr/lib64"))
    need(link_dir.resolve(strict=True) == Path("/usr/lib64"))
    protected_parent(Path("/usr/lib64"))
    alias = Path("/usr/lib64/ld-linux-x86-64.so.2")
    alias_row = alias.lstat()
    need(stat.S_ISLNK(alias_row.st_mode) and alias_row.st_uid == 0)
    need(
        os.readlink(alias)
        in (
            "../lib/x86_64-linux-gnu/ld-linux-x86-64.so.2",
            "/usr/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2",
            "/lib/x86_64-linux-gnu/ld-linux-x86-64.so.2",
        )
    )
    need(alias.resolve(strict=True) == LIB / "ld-linux-x86-64.so.2")
    need(Path("/lib64/ld-linux-x86-64.so.2").resolve(strict=True) == LIB / "ld-linux-x86-64.so.2")
    return mark(row), mark(alias_row)


def package_association(path, package, status, lists, deadline):
    role_step("package-status-join")
    need(package in status)
    if package not in lists:
        lists[package] = package_file_list(package, deadline)
    role_step("package-declared-role")
    return declared(path, lists[package][2])


def fixed_roles(deadline, packages, lists):
    global PHASE, ROLE_ORDINAL, ROLE_REGION
    rows, needed, total = [], set(), 0
    for group, phase in (
        (TOOL_ROLES, "fixed-tool-roles"),
        (HEADER_ROLES, "fixed-header-roles"),
        (LINK_ROLES, "fixed-link-roles"),
    ):
        PHASE = phase
        for _label, pathname, kind, package in group:
            ROLE_ORDINAL = len(rows)
            ROLE_REGION = "body"
            role_step("role-path")
            path = Path(pathname)
            value, edges = ordinary_role(path, kind, deadline)
            ROLE_REGION = "aggregate"
            role_step("role-total")
            total += value[0][6]
            need(total <= TOTAL_CAP)
            ROLE_REGION = "package"
            role_step("package-association")
            need(package_association(path, package, packages, lists, deadline))
            ROLE_REGION = "row"
            role_step("role-record")
            rows.append((path, value, tuple(edges)))
            needed.update(edges)
            if kind == "exec":
                needed.add("ld-linux-x86-64.so.2")
    return rows, needed, total


def nominal_libraries(needed, total, deadline, packages, lists):
    global ROLE_ORDINAL, ROLE_REGION
    rows = {}
    ROLE_REGION = "pending"
    role_step("closure-pending-init")
    pending = set(needed)
    while pending:
        ROLE_ORDINAL = -1
        ROLE_REGION = "pending"
        role_step("closure-pending-role-set")
        need(len(rows) < len(LIB_ROLES) and pending <= set(LIB_INDEX))
        role_step("closure-select-role")
        name = min(pending, key=LIB_INDEX.__getitem__)
        ROLE_ORDINAL = LIB_INDEX[name]
        pending.remove(name)
        if name in rows:
            continue
        ROLE_REGION = "alias"
        role_step("alias-path")
        path, alias = alias_path(name)
        ROLE_REGION = "body"
        role_step("role-path")
        value, raw = root_body(path, ROLE_CAP, deadline)
        role_step("role-nonempty")
        need(value[0][6] > 0 and raw)
        edges = dynamic_elf(raw, "shared", name)
        ROLE_REGION = "aggregate"
        role_step("role-total")
        total += value[0][6]
        need(total <= TOTAL_CAP)
        ROLE_REGION = "package"
        role_step("package-association")
        package = LIB_ROLES[LIB_INDEX[name]][1]
        need(
            package_association(path, package, packages, lists, deadline)
            or package_association(LIB / name, package, packages, lists, deadline)
        )
        ROLE_REGION = "row"
        role_step("role-record")
        rows[name] = (path, alias, value, edges)
        role_step("closure-next-roles")
        pending.update(edge for edge in edges if edge not in rows)
    ROLE_ORDINAL = -1
    ROLE_REGION = "closure"
    role_step("closure-required-roles")
    need("libc.so.6" in rows and "ld-linux-x86-64.so.2" in rows)
    return rows, total


def public_roles(fixed, libraries, packages, lists):
    # Closed role ordinals, sizes, strong digests and public package versions only.
    # No filesystem identities, actual path, raw dependency name or source/body.
    return {
        "fixed": [
            [index, row[1][0][6], row[1][1], [LIB_INDEX[edge] for edge in row[2]]] for index, row in enumerate(fixed)
        ],
        "libraries": [
            [LIB_INDEX[name], row[2][0][6], row[2][1], [LIB_INDEX[edge] for edge in row[3]]]
            for name, row in sorted(libraries.items(), key=lambda item: LIB_INDEX[item[0]])
        ],
        "packages": [[PACKAGES.index(name), packages[name]] for name in sorted(lists)],
    }


def run(stage, actor_extent, actor_sha, probe_extent, probe_sha, root):
    global PHASE, ROLE_ORDINAL
    deadline = time.monotonic() + 120
    need(root == Path("/home/runner/work/FlitzZip/FlitzZip"))
    need(Path.cwd() == root and root.resolve(strict=True) == root)
    PHASE = "stage"
    before_stage = stage_stamp(stage)
    PHASE = "source"
    actor = root / "tools/semgrep_security3_hosted_native_stock.py"
    probe = root / "tools/semgrep_security3_hosted_native_abi.c"
    need(Path(__file__) == actor)
    before_source = tuple(
        source_stamp(*args, deadline)
        for args in (
            (actor, actor_extent, actor_sha),
            (probe, probe_extent, probe_sha),
        )
    )
    PHASE = "stock-python"
    prior = stock_snapshot(deadline, stage)
    PHASE = "stock-loader"
    loader_alias = exact_loader_alias()
    protected_parent(CACHE.parent)
    need(not os.path.lexists(PRELOAD))
    cache, _ = root_body(CACHE, BODY_CAP, deadline, False)
    PHASE = "package-status"
    status, packages = package_status(deadline)
    lists = {}
    fixed, needed, total = fixed_roles(deadline, packages, lists)
    PHASE = "elf-named-closure"
    ROLE_ORDINAL = -1
    libraries, total = nominal_libraries(needed, total, deadline, packages, lists)
    PHASE = "repeat"
    ROLE_ORDINAL = -1
    # Repeat all holds in the same process, no compiler/direct child was started.
    need(stock_snapshot(deadline, stage) == prior and stage_stamp(stage) == before_stage)
    need(
        tuple(
            source_stamp(*args, deadline)
            for args in (
                (actor, actor_extent, actor_sha),
                (probe, probe_extent, probe_sha),
            )
        )
        == before_source
    )
    need(exact_loader_alias() == loader_alias and not os.path.lexists(PRELOAD))
    need(root_body(CACHE, BODY_CAP, deadline, False)[0] == cache)
    need(package_status(deadline) == (status, packages))
    for package, old in sorted(lists.items()):
        need(package_file_list(package, deadline) == old)
    for path, old, _edges in fixed:
        need(root_body(path, ROLE_CAP, deadline, False)[0] == old)
    for name, (path, alias, old, _edges) in libraries.items():
        need(alias_path(name) == (path, alias))
        need(root_body(path, ROLE_CAP, deadline, False)[0] == old)
    need(not STICKY_FORBIDDEN and time.monotonic() < deadline)
    result = {
        "state": "OBSERVED_INERT_STOCK_METADATA_ONLY",
        "fixed_count": len(fixed),
        "library_count": len(libraries),
        "package_count": len(lists),
        "selected_regular_bytes": total,
        "role_pins": public_roles(fixed, libraries, packages, lists),
        "cache_bytes": cache[0][6],
        "cache_sha256": cache[1],
        "status_bytes": status[0][6],
        "status_sha256": status[1],
        "stock_python_count": len(prior),
        "source_stock_repeat": True,
        "nominal_elf_only": True,
        "cache_resolution": "UNASSESSED",
        "linker_scripts_and_crt_semantics": "UNASSESSED",
        "full_header_closure": "UNASSESSED",
        "stock_rights": "UNASSESSED",
        "supplementary_groups": "UNASSESSED",
        "inherited_no_new_privs": "UNASSESSED",
        "inherited_seccomp": "UNASSESSED",
        "compiler_execution": "NO",
        "probe_execution": "NO",
        "supplier_execution": "NO",
        "network": "NO",
        "policy_applied": "NO",
        "successor": "NO",
    }
    marker = b"FLITZ_SECURITY3_NATIVE_STOCK_R1 " + canonical(result) + b"\n"
    need(len(marker) <= 16384)
    print(marker.decode("ascii"), end="", flush=True)
    # This census alone deliberately does not admit a compiler or successor.
    return 78


def main():
    global PHASE
    try:
        need(len(sys.argv) == 7)
        for role, limit in LIMITS:
            resource.setrlimit(role, (limit, limit))
        need(all(resource.getrlimit(role) == (limit, limit) for role, limit in LIMITS))
        sys.addaudithook(audit)
        return run(Path(sys.argv[1]), int(sys.argv[2]), sys.argv[3], int(sys.argv[4]), sys.argv[5], Path(sys.argv[6]))
    except Exception:
        label = PHASE if PHASE in PHASES else "internal"
        print(
            "FLITZ_SECURITY3_NATIVE_STOCK_R1 "
            + canonical(
                {
                    "state": "HOLD",
                    "phase": label,
                    "role_ordinal": ROLE_ORDINAL,
                    "role_region": (
                        ROLE_REGION if label in ROLE_DIAGNOSTIC_PHASES and ROLE_REGION in ROLE_REGIONS else "none"
                    ),
                    "role_predicate": (
                        ROLE_PREDICATE
                        if label in ROLE_DIAGNOSTIC_PHASES and ROLE_PREDICATE in ROLE_PREDICATES
                        else "none"
                    ),
                    "compiler_execution": "NO",
                    "probe_execution": "NO",
                    "supplier_execution": "NO",
                    "network": "NO",
                    "policy_applied": "NO",
                    "successor": "NO",
                }
            ).decode("ascii"),
            flush=True,
        )
        return 78


if __name__ == "__main__":
    raise SystemExit(main())
