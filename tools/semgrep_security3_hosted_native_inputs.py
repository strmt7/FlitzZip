"""First-party hosted inert bounded development-input metadata A1a.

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
    need(re.fullmatch(r"flitz-security3-hosted-native-inputs-[A-Za-z0-9]{8}", stage.name) is not None)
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


A0_PUBLIC_ROLES = {
    "fixed": [
        [0, 1305304, "864711037b900acdb7a449cf48d912cefa935b527fb60c767ccb956779e66136", [1, 0]],
        [
            1,
            37647472,
            "6fd98844a0914c3372829b512fefc6d35171d53cd2169cb29e0221922e317344",
            [12, 10, 11, 9, 14, 13, 2, 1, 0],
        ],
        [2, 475008, "587940f4c645c0db8228c235a6121f1605d55ab6dfe3b016cc309a1b182b56a0", [1, 0]],
        [3, 826608, "47d12c68eeb3eaec0d3f64a1621ac78aac45cca34fe25acf05687535111277e3", [15, 14, 13, 1]],
        [4, 1894568, "a3c0f23d411b268e79022a1601a070a9e4734f51f9fdc87e481d767705faff37", [15, 17, 19, 1]],
        [5, 68312, "f04804f5fdd6da75d4be620247af66bbbeb2e218b6905716d7c61b3c0b1a97fc", [1]],
        [6, 12617, "de5e80cf3a1d3f4a6684385ac03f09733cca5212511bfefae11ff356072e2734", []],
        [7, 1679, "6af988372fbf273c6e462f4a488674bfe53fd4f535491c52b658357b46ede3dd", []],
        [8, 11458, "91c6a8ff5eee5863af4f6b15b325741ef28c61c9ba5fe6c4e0168d3ecdabd254", []],
        [9, 5839, "7505220f742ab30ef635baa0849f26e1dfdb4fb22f2b506f4f2b0f4879f82dfb", []],
        [10, 15925, "9c98c182e22f79632b35b67db69d06ad1dfcec167c775febc6cb9961ee13fe7d", []],
        [11, 8268, "fbd21c7a64b876eddd4e179172fb58a4921fd616d103b8107a28a54cf687289b", []],
        [12, 34258, "7b9d4ea5a3d988998113785f389c635428dbfd25f503197d81688ec9ef0149fa", []],
        [13, 21266, "6284f89702acd61ff489bc6d20b38f6a942c438783076b9b64633d073be3337d", []],
        [14, 4039, "812f4c959aacbfcfa842a4015a97037d88f5446d3f2a8a4a15c385103c150903", []],
        [15, 13793, "5a6911efebb00a64e838cf7a8b88ed8a433a3c640ddcea660040dd4f6fc2c2d7", []],
        [16, 1256, "f44ee68cea28295a61efabcc2bf26b5269904df22207b094edd36bbda1ddcd8f", []],
        [17, 2103, "c35aac85f04c77e80020e1c80800b90bf6caad459001ac984c17d223cf0df014", []],
        [18, 5713, "25d29436b206e2b36e3fbe7057fa8b9822fa9f0f7823659c489a8fc71c8cd1db", []],
        [19, 45053, "0dfb7a26409b84548986b0cd2d991a25e2f629f724cf68b0fcb4fc22c391f82f", []],
        [20, 1490, "85c7055c3c43090548b29d09a38cfd967ed1b4f23be98a7b52bde66b2122e653", []],
        [21, 443, "64ab730bb09eba38f01a62174fb8371ef281778ac33f141a6fa4217a9b39466a", []],
        [22, 6507, "c1db59d8d8a54dbc7e7dbc5ce2f25fd0451f8e01794e7964a15a3e6cc17566d3", []],
        [23, 14134, "472a84e536689fc48e861b2415b229742e133d09bbf1c8fd8e0fe89ab5712f04", []],
        [24, 4310, "3014f1490722369be2ab7e10a3bd88a53435083fea5fc30fb8b6f87520684bb7", []],
        [25, 445, "9409a59233daef9339a757c58b3dd1cee980a65f1ef2590040fe5e106222a4bc", []],
        [26, 1656, "19924e503b1bcb8302a0f34e92ee4b146bec57ba6efa444e017f854c7450a8fe", []],
        [27, 1192, "077ccb6c68db1794da3ee262c4a16a3c6f8e902845dd0829110ad4b7065e5aa3", []],
        [28, 760, "a2266079f95b84ccc2162ebbf279bcd78858a748aa1882e0bdb912316c76a58f", []],
        [29, 2744, "178f90d86c9bf8c3bf0746e288bed4af492c4b65397d54caf386a9b807d8e2c5", []],
        [30, 1160, "b4b7d9001893f0baf4ebfbe12df8d5cf0dd7f69643a5caae04d956d1a443b246", []],
        [31, 287, "649e1aa91af2551216685f45effca270fcc09ef39e28acd4b22745f0ae77e7f2", []],
        [32, 5594, "8fc3f78f6a5cac0cbe80a4fd96a00dcf5269425941fa33a0f2b7d25b96941662", []],
        [33, 3228132, "4f837d5c34aca942996893ec9ae0ce46ce180550e90a73fa4167a56826505c66", []],
    ],
    "libraries": [
        [0, 250768, "b00af3848ad762db4613b92a7ddcf704abfb23393124253ea96e401411815edc", []],
        [1, 2206992, "31c361456be8bd796b5b3e17fee4b3ffcbaeaf3ceba151cf2907474963d89557", [0]],
        [2, 919848, "ec8ce271b245b371368e3f278224fd3911841a6bfc4f6bc28f741b9a899a4152", [1, 0]],
        [9, 645568, "5dc1b1e8e4c1756137d13ec13b2a199dda5eb54bd6f9d1977c732eb8019650af", [1]],
        [10, 134520, "84b322412125cac9f754c0245450b48d9d7102ec62ac89a88f4cad9f8e29db0b", [11, 9, 2, 1]],
        [11, 826040, "bb1b1032db2430b1ccbdd0672510e161772636a3c01b2a769b33554f23a40506", [9, 1, 0]],
        [12, 1896200, "2c44afe313d7f8abc54bbed4fdb5e9e665e6fd0892b89250b9471296572baddc", [9, 1]],
        [13, 751768, "358a5596ab811b27083c2209ee68c5ad260f8a3965707dfbb6fa77195076e348", [1]],
        [14, 121272, "da78d3cbf7c96c9a8d2f6428c9e3e499488cb921673353a699478d12dea75e44", [1]],
        [15, 1511328, "49d4786623010b6eef2a54efbbbf628ca578d5b62020ede7cdd6657af57940a5", [14, 13, 20, 0, 1]],
        [17, 240968, "3ec1f59670e2a6293db3991f5b45a80e6f50205c149d1c0aeec8be5f2f93fd31", [15, 14, 1]],
        [19, 64088, "eba59d595cced7907d73a2dddb1814d544abe5e3b6307bfbe067e18d95ab9fdd", [1]],
        [20, 43512, "ee87f6f871366d2a1546586b1cbbe86e777a888d167259912578cf8b903fd4e8", [1]],
    ],
    "packages": [
        [0, "2.46-3ubuntu2.1"],
        [1, "15.2.0-16ubuntu1"],
        [2, "15.2.0-16ubuntu1"],
        [3, "2.46-3ubuntu2.1"],
        [4, "2.43-2ubuntu2.8"],
        [5, "2.43-2ubuntu2.8"],
        [8, "2.46-3ubuntu2.1"],
        [9, "15.2.0-16ubuntu1"],
        [11, "2:6.3.0+dfsg-5ubuntu2"],
        [12, "0.27-1build1"],
        [13, "2.14-2build4"],
        [14, "1.3.1-3"],
        [15, "4.2.2-3"],
        [16, "2.46-3ubuntu2.1"],
        [18, "1.5.7+dfsg-3ubuntu0.1"],
        [19, "7.0.0-48.48"],
        [20, "1:1.3.dfsg+really1.3.1-1ubuntu3.2"],
    ],
}
A0_CACHE = (40987, "64890fc37fe32410a496b4c05278dd32dd5838c74212695324e39292f3fb7576")
A0_STATUS = (1263598, "24493d2009f2564cb5376f4ce2e01e4b3edada96d9144da57548eebcef79b27d")
PROBE_INCLUDES = (
    "dirent.h",
    "errno.h",
    "fcntl.h",
    "limits.h",
    "linux/landlock.h",
    "stdbool.h",
    "stdint.h",
    "stdio.h",
    "string.h",
    "sys/resource.h",
    "sys/stat.h",
    "sys/syscall.h",
    "sys/sysmacros.h",
    "sys/types.h",
    "unistd.h",
)


A1_PREDICATES = frozenset(
    [
        "package-include-roster-1",
        "package-include-roster-2",
        "package-include-roster-3",
        "c-logical-directives-1",
        "c-logical-directives-2",
        "c-logical-directives-3",
        "c-logical-directives-4",
        "c-logical-directives-5",
        "nominal-header-candidates-1",
        "scan-header-graph-1",
        "scan-header-graph-2",
        "scan-header-graph-3",
        "scan-header-graph-4",
        "scan-header-graph-5",
        "scan-header-remaining-cap",
        "scan-header-graph-6",
        "scan-header-graph-7",
        "scan-header-graph-8",
        "parse-libc-script-1",
        "parse-libc-script-2",
        "parse-libc-script-3",
        "parse-libc-script-4",
        "parse-libc-script-5",
        "parse-libc-script-6",
        "exact-usr-lib-alias-1",
        "exact-usr-lib-alias-2",
        "object-string-1",
        "object-string-2",
        "relocatable-metadata-1",
        "relocatable-metadata-2",
        "relocatable-metadata-3",
        "relocatable-metadata-4",
        "relocatable-metadata-5",
        "relocatable-metadata-6",
        "relocatable-metadata-7",
        "relocatable-metadata-8",
        "relocatable-metadata-9",
        "relocatable-metadata-10",
        "relocatable-metadata-11",
        "relocatable-metadata-12",
        "relocatable-metadata-13",
        "relocatable-metadata-14",
        "relocatable-metadata-15",
        "relocatable-metadata-16",
        "relocatable-metadata-17",
        "relocatable-metadata-18",
        "relocatable-metadata-19",
        "relocatable-metadata-20",
        "ar-number-1",
        "ar-member-name-1",
        "ordinary-archive-metadata-1",
        "ordinary-archive-metadata-2",
        "ordinary-archive-metadata-3",
        "ordinary-archive-metadata-4",
        "ordinary-archive-metadata-5",
        "ordinary-archive-metadata-6",
        "ordinary-archive-metadata-7",
        "ordinary-archive-metadata-8",
        "ordinary-archive-metadata-9",
        "ordinary-archive-metadata-10",
        "ordinary-archive-metadata-11",
        "ordinary-archive-metadata-12",
        "ordinary-archive-metadata-13",
        "ordinary-archive-metadata-14",
        "ordinary-archive-metadata-15",
        "ordinary-archive-metadata-16",
        "ordinary-archive-metadata-17",
        "ordinary-archive-metadata-18",
        "observe-copyright-1",
        "observe-a1-1",
        "observe-a1-2",
        "observe-a1-3",
        "observe-a1-4",
        "observe-a1-5",
        "observe-a1-6",
        "observe-a1-7",
        "observe-a1-8",
        "observe-a1-9",
        "observe-a1-10",
        "observe-a1-11",
        "observe-a1-12",
        "observe-a1-13",
        "observe-a1-14",
        "repeat-a1-1",
        "repeat-a1-2",
        "repeat-a1-3",
        "held-root-body",
        "protected-parent-chain",
    ]
)
A1_PREDICATE = "none"
A1_PARENT_PREDICATES = frozenset({"not-absolute", "not-directory", "owner-not-root", "forbidden-mode-bits"})
A1_PARENT_PREDICATE = "none"
A1_PARENT_ORDINAL = -1


def a1_need(label, value):
    global A1_PREDICATE
    need(label in A1_PREDICATES)
    if not value:
        A1_PREDICATE = label
        raise Hold()


def a1_parent_need(label, ordinal, value):
    global A1_PARENT_PREDICATE, A1_PARENT_ORDINAL
    if not value:
        A1_PARENT_PREDICATE = label
        A1_PARENT_ORDINAL = ordinal
    a1_need("protected-parent-chain", value)


def a1_protected_chain(path):
    # No resolve or filesystem search through unadmitted intermediate links.
    # This is a conservative preflight on an already selected exact path,
    # not a claim against privileged concurrent namespace replacement.
    global A1_PARENT_PREDICATE, A1_PARENT_ORDINAL
    A1_PARENT_PREDICATE = "none"
    A1_PARENT_ORDINAL = -1
    a1_parent_need("not-absolute", -1, path.is_absolute())
    for ordinal, directory in enumerate((*reversed(path.parents), path)):
        row = directory.lstat()
        a1_parent_need("not-directory", ordinal, stat.S_ISDIR(row.st_mode))
        a1_parent_need("owner-not-root", ordinal, row.st_uid == 0)
        a1_parent_need("forbidden-mode-bits", ordinal, not row.st_mode & 0o7022)


def a1_root_body(path, cap, deadline, collect=True):
    global A1_PREDICATE
    try:
        a1_protected_chain(path.parent)
        a1_need("held-root-body", stat.S_ISREG(path.lstat().st_mode))
        return root_body(path, cap, deadline, collect)
    except Exception:
        if A1_PREDICATE == "none":
            A1_PREDICATE = "held-root-body"
        raise


# A1a bounded lexical/structural development-input metadata. This code never
# invokes a compiler, linker, preprocessor, package manager or native probe.
# It is not a general C preprocessor, ELF verifier, archive reader or linker.
HEADER_ROOTS = (
    GCC / "include",
    LIB.parent.parent / "include" / "x86_64-linux-gnu",
    Path("/usr/include"),
)
DEVELOPMENT_PACKAGES = ("libc6-dev", "linux-libc-dev", "libgcc-15-dev")
COPYRIGHT_PACKAGES = DEVELOPMENT_PACKAGES + (
    "gcc-15-x86-64-linux-gnu",
    "cpp-15-x86-64-linux-gnu",
    "binutils-x86-64-linux-gnu",
)
HEADER_COUNT_CAP = 4096
HEADER_BODY_CAP = 2 * MIB
HEADER_TOTAL_CAP = 64 * MIB
DIRECTIVE_CAP = 16384
DIRECTIVE_EXTENT = 4096
PACKAGE_ROSTER_CAP = 32768
AR_MEMBER_CAP = 4096
AR_TOTAL_CAP = 32 * MIB
SECTION_CAP = 8192
SYMBOL_CAP = 131072
RELOCATION_CAP = 262144
OBJECT_TOTAL_CAPS = (262144, 262144, 524288)
CONDITIONAL = frozenset({"if", "ifdef", "ifndef", "elif", "elifdef", "elifndef", "else", "endif"})
KNOWN_DIRECTIVES = CONDITIONAL | {"define", "undef", "error", "warning", "pragma", "line"}
A1_PHASES = frozenset(
    {
        "a0-exact-repeat",
        "include-roster",
        "include-lexical",
        "libc-script",
        "crt-structure",
        "archive-structure",
        "license-metadata",
        "a1-repeat",
    }
)
INCLUDE_COUNTS = (
    "literal",
    "include_next",
    "macro_or_unsupported",
    "conditional",
    "missing",
    "ambiguous",
    "other_directive",
    "unsupported_lexical",
)
SCRIPT_ROLE_NAMES = ("libc.so.6", "libc_nonshared.a", "ld-linux-x86-64.so.2")


def ordinary_include_name(name):
    if not isinstance(name, str) or not 1 <= len(name) <= 256:
        return False
    parts = name.split("/")
    return len(parts) <= 32 and all(
        part not in ("", ".", "..") and re.fullmatch(r"[A-Za-z0-9._+-]{1,128}", part) for part in parts
    )


def package_include_roster(lists):
    # No filesystem traversal. The only possible header lookup path is an
    # exact canonical spelling independently declared by one selected package.
    result = {}
    for package in DEVELOPMENT_PACKAGES:
        for name in sorted(lists[package][2]):
            if not name.startswith("/usr/"):
                continue
            path = Path(name)
            parents = [root for root in HEADER_ROOTS if path != root and path.is_relative_to(root)]
            if not parents:
                continue
            a1_need(
                "package-include-roster-1",
                path.as_posix() == name and ordinary_include_name(path.relative_to(parents[0]).as_posix()),
            )
            a1_need("package-include-roster-2", path in result or len(result) < PACKAGE_ROSTER_CAP)
            result.setdefault(path, set()).add(package)
    a1_need("package-include-roster-3", result)
    return {path: frozenset(packages) for path, packages in result.items()}


def c_logical_directives(raw):
    # Conservative C17 lexical treatment only: phase-two backslash/LF splice
    # and phase-three ordinary comment replacement. Unsupported spelling is
    # counted, not silently mapped to a different include route.
    a1_need(
        "c-logical-directives-1",
        0 < len(raw) <= HEADER_BODY_CAP
        and b"\0" not in raw
        and b"\r" not in raw
        and not raw.startswith(b"\xef\xbb\xbf"),
    )
    text = raw.decode("utf-8", "strict")
    unsupported = bool(re.search(r"\?\?[=/\\'()!<>-]", text))
    text = text.replace("\\\n", "")
    block = False
    rows = []
    for line in text.split("\n"):
        out = []
        quote = None
        index = 0
        while index < len(line):
            ch = line[index]
            pair = line[index : index + 2]
            if block:
                if pair == "*/":
                    block = False
                    index += 2
                else:
                    index += 1
            elif quote:
                out.append(ch)
                index += 1
                if ch == "\\" and index < len(line):
                    out.append(line[index])
                    index += 1
                elif ch == quote:
                    quote = None
            elif pair == "/*":
                block = True
                out.append(" ")
                index += 2
            elif pair == "//":
                break
            else:
                out.append(ch)
                index += 1
                if ch in ("'", '"'):
                    quote = ch
        if quote:
            unsupported = True
        cleaned = "".join(out).lstrip(" \t\v\f")
        if cleaned.startswith("%:"):
            unsupported = True
            a1_need(
                "c-logical-directives-2", len(rows) < DIRECTIVE_CAP and len(cleaned.encode("utf-8")) <= DIRECTIVE_EXTENT
            )
            rows.append(("unsupported_lexical", "", ""))
            continue
        if not cleaned.startswith("#"):
            continue
        a1_need(
            "c-logical-directives-3", len(rows) < DIRECTIVE_CAP and len(cleaned.encode("utf-8")) <= DIRECTIVE_EXTENT
        )
        rest = cleaned[1:].strip(" \t\v\f")
        if not rest:
            continue
        part = re.fullmatch(r"([A-Za-z_][A-Za-z_0-9]*)([\s\S]*)", rest)
        if part is None:
            rows.append(("other_directive", "", ""))
            continue
        directive, operand = part[1], part[2].strip(" \t\v\f")
        if directive in CONDITIONAL:
            rows.append(("conditional", "", ""))
        elif directive not in ("include", "include_next"):
            if directive not in KNOWN_DIRECTIVES:
                rows.append(("other_directive", "", ""))
        else:
            angle = re.fullmatch(r"<([^<>]+)>", operand)
            quoted = re.fullmatch(r'"([^"]+)"', operand)
            if angle is None and quoted is None:
                rows.append(("macro_or_unsupported", "", ""))
            else:
                value = (angle or quoted)[1]
                if not ordinary_include_name(value):
                    rows.append(("macro_or_unsupported", "", ""))
                else:
                    rows.append((directive, value, "angle" if angle is not None else "quote"))
    a1_need("c-logical-directives-4", not block)
    if unsupported:
        a1_need("c-logical-directives-5", len(rows) < DIRECTIVE_CAP)
        rows.append(("unsupported_lexical", "", ""))
    return tuple(rows)


def nominal_header_candidates(including, operand, kind, roster):
    a1_need("nominal-header-candidates-1", ordinary_include_name(operand) and kind in ("angle", "quote"))
    roots = ((including.parent,) if including is not None and kind == "quote" else ()) + HEADER_ROOTS
    result = []
    for root in roots:
        path = root / operand
        if path in roster and path not in result:
            result.append(path)
    return tuple(result)


def scan_header_graph(probe, initial, read_header, roster, deadline):
    # Literal union of every selected in-bounds role, not active include order.
    # include_next includes all finite candidate roots and retains unresolved
    # semantics. Nonliteral and missing/inactive directives never certify a
    # complete actual compiler dependency graph.
    counts = dict.fromkeys(INCLUDE_COUNTS, 0)
    marks, private_edges, pending = {}, [], set(initial)
    identities = set()
    aggregate = 0
    directives = 0

    def scan(path, body):
        nonlocal directives
        for ordinal, (role, operand, kind) in enumerate(c_logical_directives(body)):
            directives += 1
            a1_need("scan-header-graph-1", directives <= DIRECTIVE_CAP and time.monotonic() < deadline)
            if role in ("include", "include_next"):
                counts["literal"] += 1
                counts["include_next"] += role == "include_next"
                candidates = nominal_header_candidates(path, operand, kind, roster)
                counts["missing"] += not candidates
                counts["ambiguous"] += len(candidates) > 1
                pending.update(value for value in candidates if value not in marks)
                a1_need("scan-header-graph-2", len(marks) + len(pending) <= HEADER_COUNT_CAP)
                private_edges.append((path, ordinal, role, candidates))
            else:
                counts[role] += 1
                private_edges.append((path, ordinal, role, ()))

    a1_need("scan-header-graph-3", all(path in roster for path in pending))
    scan(None, probe)
    while pending:
        a1_need("scan-header-graph-4", len(marks) < HEADER_COUNT_CAP and time.monotonic() < deadline)
        path = min(pending)
        pending.remove(path)
        if path in marks:
            continue
        a1_need("scan-header-graph-5", len(roster[path]) == 1)
        remaining = HEADER_TOTAL_CAP - aggregate
        a1_need("scan-header-remaining-cap", remaining > 0)
        observed, body = read_header(path, min(HEADER_BODY_CAP, remaining))
        a1_need("scan-header-graph-6", observed[0][6] == len(body) and observed[1] == hashlib.sha256(body).hexdigest())
        key = tuple(observed[0][:2])
        a1_need("scan-header-graph-7", key not in identities)
        identities.add(key)
        marks[path] = observed
        aggregate += len(body)
        a1_need("scan-header-graph-8", aggregate <= HEADER_TOTAL_CAP)
        scan(path, body)
    paths = sorted(marks)
    ordinal_by_path = {path: ordinal for ordinal, path in enumerate(paths)}
    record = {
        "roles": [
            [index, str(path), DEVELOPMENT_PACKAGES.index(next(iter(roster[path]))), marks[path][0][6], marks[path][1]]
            for index, path in enumerate(paths)
        ],
        "edges": [
            [
                -1 if path is None else ordinal_by_path[path],
                index,
                role,
                [ordinal_by_path[target] for target in candidates],
            ]
            for path, index, role, candidates in private_edges
        ],
    }
    receipt = {
        "roles": len(marks),
        "bytes": aggregate,
        "directive_records": directives,
        "candidate_edges": sum(len(row[3]) for row in record["edges"]),
        "counts": counts,
        "graph_sha256": hashlib.sha256(canonical(record)).hexdigest(),
        "actual_preprocessor_resolution": "UNASSESSED",
    }
    return marks, receipt


def parse_libc_script(raw):
    a1_need("parse-libc-script-1", 0 < len(raw) <= 4096 and b"\0" not in raw)
    text = raw.decode("ascii", "strict")
    # Closed, nonnested C comments. No ld script escapes, quoted names,
    # INCLUDE, INPUT, SEARCH_DIR, switches or arbitrary token resolution.
    parts = []
    cursor = 0
    while True:
        opening = text.find("/*", cursor)
        if opening < 0:
            parts.append(text[cursor:])
            break
        end = text.find("*/", opening + 2)
        a1_need("parse-libc-script-2", end >= 0 and "/*" not in text[opening + 2 : end])
        parts.extend((text[cursor:opening], " "))
        cursor = end + 2
    text = "".join(parts)
    a1_need("parse-libc-script-3", "/*" not in text and "*/" not in text)
    tokens = re.findall(r"[A-Za-z0-9._/+-]+|[()]", text)
    a1_need("parse-libc-script-4", re.sub(r"[A-Za-z0-9._/+-]+|[()]|\s+", "", text) == "")
    a1_need(
        "parse-libc-script-5",
        len(tokens) == 13
        and tokens[:6] == ["OUTPUT_FORMAT", "(", "elf64-x86-64", ")", "GROUP", "("]
        and tokens[8:10] == ["AS_NEEDED", "("]
        and tokens[11:] == [")", ")"],
    )
    operands = (tokens[6], tokens[7], tokens[10])
    normal = []
    for index, operand in enumerate(operands):
        name = SCRIPT_ROLE_NAMES[index]
        admitted = {str(LIB / name), "/lib/x86_64-linux-gnu/" + name}
        if index == 2:
            admitted.add("/lib64/ld-linux-x86-64.so.2")
        a1_need("parse-libc-script-6", operand in admitted)
        normal.append(operand)
    return tuple(normal)


def exact_usr_lib_alias():
    path = Path("/lib")
    before = path.lstat()
    a1_need(
        "exact-usr-lib-alias-1",
        stat.S_ISLNK(before.st_mode)
        and before.st_uid == 0
        and os.readlink(path) in ("usr/lib", "/usr/lib")
        and path.resolve(strict=True) == Path("/usr/lib"),
    )
    protected_parent(Path("/usr/lib"))
    a1_need("exact-usr-lib-alias-2", mark(path.lstat()) == mark(before))
    return mark(before)


def object_string(raw, offset, length, start, cap=1024, empty=False):
    a1_need("object-string-1", 0 <= start < length and 0 <= offset <= len(raw) and length <= len(raw) - offset)
    end = raw.find(b"\0", offset + start, offset + min(length, start + cap + 1))
    a1_need("object-string-2", offset + start <= end and (empty or end > offset + start))
    return raw[offset + start : end]


def relocatable_metadata(raw):
    # Strict finite little-endian ELF64 x86_64 relocatable section geometry.
    # No execution, address assignment, symbol binding or relocation semantics.
    kind, _machine, _version, entry, phoff, shoff, flags, _ehsize, phentsize, phnum, shentsize, shnum, shstr = (
        elf_header(raw)
    )
    a1_need(
        "relocatable-metadata-1", kind == 1 and not entry and not phoff and not flags and not phnum and not phentsize
    )
    a1_need(
        "relocatable-metadata-2",
        shentsize == 64
        and 0 < shnum <= SECTION_CAP
        and 0 < shstr < shnum
        and 64 <= shoff <= len(raw)
        and shoff % 8 == 0,
    )
    span(raw, shoff, shnum * shentsize)
    sections = [struct.unpack_from("<IIQQQQIIQQ", raw, shoff + index * 64) for index in range(shnum)]
    a1_need("relocatable-metadata-3", sections[0] == (0,) * 10 and sections[shstr][1] == 3)
    section_names = sections[shstr]
    a1_need("relocatable-metadata-4", section_names[5] > 0)
    ranged = [(0, 64), (shoff, shoff + shnum * 64)]
    for index, (name, typ, attrs, address, offset, size, link, _info, align, _entsize) in enumerate(sections):
        if not index:
            continue
        a1_need(
            "relocatable-metadata-5", not address and not attrs & 0x800 and (align == 0 or (align & (align - 1)) == 0)
        )
        a1_need("relocatable-metadata-6", offset <= len(raw))
        if typ != 8:
            span(raw, offset, size)
            if size:
                ranged.append((offset, offset + size))
        a1_need("relocatable-metadata-7", not link or link < shnum)
        name_bytes = object_string(raw, section_names[4], section_names[5], name, empty=True)
        a1_need("relocatable-metadata-8", not name_bytes.startswith((b".gnu.lto_", b".gnu.debuglto_", b".llvm.lto")))
        if typ == 3:
            a1_need("relocatable-metadata-9", size and raw[offset] == 0 and raw[offset + size - 1] == 0)
    ordered = sorted(ranged)
    a1_need(
        "relocatable-metadata-10",
        all(left[1] <= right[0] for left, right in zip(ordered[:-1], ordered[1:], strict=True)),
    )
    symbol_tables = {}
    symbols = relocations = 0
    for index, section in enumerate(sections):
        _name, typ, _attrs, _address, offset, size, link, info, _align, entsize = section
        if typ == 2:
            a1_need(
                "relocatable-metadata-11",
                entsize == 24
                and size % 24 == 0
                and 0 < size // 24 <= SYMBOL_CAP
                and 0 < link < shnum
                and sections[link][1] == 3
                and 0 <= info <= size // 24,
            )
            strings = sections[link]
            count = size // 24
            symbols += count
            a1_need("relocatable-metadata-12", symbols <= SYMBOL_CAP)
            symbol_tables[index] = count
            for symbol in range(count):
                st_name, st_info, st_other, st_shndx, st_value, st_size = struct.unpack_from(
                    "<IBBHQQ", raw, offset + 24 * symbol
                )
                if symbol == 0:
                    a1_need(
                        "relocatable-metadata-13", (st_name, st_info, st_other, st_shndx, st_value, st_size) == (0,) * 6
                    )
                object_string(raw, strings[4], strings[5], st_name, empty=True)
                a1_need("relocatable-metadata-14", st_shndx < shnum or st_shndx in (0xFFF1, 0xFFF2))
        elif typ == 11:
            # No dynamic symbol table is selected by this ET_REL profile.
            a1_need("relocatable-metadata-15", False)
    for section in sections:
        _name, typ, _attrs, _address, offset, size, link, info, _align, entsize = section
        if typ in (4, 9):
            width = 24 if typ == 4 else 16
            a1_need(
                "relocatable-metadata-16",
                entsize == width and size % width == 0 and link in symbol_tables and 0 < info < shnum,
            )
            count = size // width
            relocations += count
            a1_need("relocatable-metadata-17", relocations <= RELOCATION_CAP)
            for index in range(count):
                at, r_info = struct.unpack_from("<QQ", raw, offset + index * width)
                a1_need("relocatable-metadata-18", at < sections[info][5] and r_info >> 32 < symbol_tables[link])
        elif typ == 17:
            a1_need(
                "relocatable-metadata-19",
                entsize == 4
                and size >= 8
                and size % 4 == 0
                and size // 4 <= shnum
                and link in symbol_tables
                and 0 < info < symbol_tables[link],
            )
            members = struct.unpack_from("<" + "I" * (size // 4), raw, offset)
            a1_need(
                "relocatable-metadata-20",
                members[0] in (0, 1)
                and len(members) <= shnum
                and all(0 < item < shnum for item in members[1:])
                and len(set(members[1:])) == len(members) - 1,
            )
    return (shnum, symbols, relocations)


def ar_number(raw, base, optional=False):
    value = raw.decode("ascii", "strict").strip(" ")
    a1_need("ar-number-1", (optional and not value) or re.fullmatch("[0-7]+" if base == 8 else "[0-9]+", value))
    return int(value, base) if value else 0


def ar_member_name(value):
    a1_need(
        "ar-member-name-1",
        1 <= len(value) <= 128 and re.fullmatch(r"[A-Za-z0-9._+$-]+", value) and value not in (".", ".."),
    )
    return value


def ordinary_archive_metadata(raw):
    # Strict bounded ordinary GNU/System V ar subset; no thin or external
    # references, extraction, executable objects or LTO/plugin inference.
    a1_need("ordinary-archive-metadata-1", 8 < len(raw) <= AR_TOTAL_CAP and raw[:8] == b"!<arch>\n")
    index = 8
    members = []
    offsets = set()
    names = set()
    long_names = {}
    symbol_index = None
    long_table_seen = False
    objects = [0, 0, 0]
    while index < len(raw):
        a1_need("ordinary-archive-metadata-2", len(members) < AR_MEMBER_CAP)
        head = span(raw, index, 60)
        a1_need("ordinary-archive-metadata-3", head[-2:] == b"\x60\n")
        name = head[:16].decode("ascii", "strict").rstrip(" ")
        special = name in ("/", "//")
        ar_number(head[16:28], 10, special)
        ar_number(head[28:34], 10, special)
        ar_number(head[34:40], 10, special)
        ar_number(head[40:48], 8, special)
        extent = ar_number(head[48:58], 10)
        a1_need("ordinary-archive-metadata-4", 0 < extent <= BODY_CAP)
        payload = span(raw, index + 60, extent)
        next_at = index + 60 + extent
        if extent & 1:
            a1_need("ordinary-archive-metadata-5", span(raw, next_at, 1) == b"\n")
            next_at += 1
        if name == "/":
            a1_need(
                "ordinary-archive-metadata-6",
                symbol_index is None and not offsets and not long_table_seen and len(payload) >= 4,
            )
            count = struct.unpack_from(">I", payload)[0]
            a1_need("ordinary-archive-metadata-7", count <= SYMBOL_CAP and 4 + 4 * count <= len(payload))
            refs = struct.unpack_from(">" + "I" * count, payload, 4)
            cursor = 4 + 4 * count
            for _ in range(count):
                end = payload.find(b"\0", cursor, min(len(payload), cursor + 1025))
                a1_need(
                    "ordinary-archive-metadata-8", cursor < end and all(32 < ch < 127 for ch in payload[cursor:end])
                )
                cursor = end + 1
            # One zero byte may be counted as alignment inside this GNU
            # symbol table; no general trailing-data acceptance.
            a1_need("ordinary-archive-metadata-9", cursor == len(payload) or (cursor & 1 and payload[cursor:] == b"\0"))
            symbol_index = refs
        elif name == "//":
            a1_need("ordinary-archive-metadata-10", not long_table_seen and not offsets)
            long_table_seen = True
            cursor = 0
            while cursor < len(payload):
                if cursor & 1 and payload[cursor:] == b"\n":
                    cursor += 1
                    break
                end = payload.find(b"/\n", cursor, min(len(payload), cursor + 130))
                a1_need("ordinary-archive-metadata-11", cursor < end and len(long_names) < AR_MEMBER_CAP)
                value = ar_member_name(payload[cursor:end].decode("ascii", "strict"))
                a1_need("ordinary-archive-metadata-12", value not in long_names.values())
                long_names[cursor] = value
                cursor = end + 2
            a1_need("ordinary-archive-metadata-13", cursor == len(payload))
        else:
            if re.fullmatch(r"/[0-9]+", name):
                offset = int(name[1:])
                a1_need("ordinary-archive-metadata-14", offset in long_names)
                name = long_names[offset]
            else:
                a1_need("ordinary-archive-metadata-15", name.endswith("/"))
                name = ar_member_name(name[:-1])
            a1_need("ordinary-archive-metadata-16", name not in names and index not in offsets)
            names.add(name)
            offsets.add(index)
            counts = relocatable_metadata(payload)
            for number, cap in enumerate(OBJECT_TOTAL_CAPS):
                objects[number] += counts[number]
                a1_need("ordinary-archive-metadata-17", objects[number] <= cap)
        members.append(index)
        index = next_at
    a1_need(
        "ordinary-archive-metadata-18",
        index == len(raw) and offsets and symbol_index is not None and all(ref in offsets for ref in symbol_index),
    )
    return {
        "members": len(offsets),
        "symbol_index_entries": len(symbol_index),
        "long_names": len(long_names),
        "sections": objects[0],
        "symbols": objects[1],
        "relocations": objects[2],
    }


def observe_copyright(package, lists, deadline):
    root = Path("/usr/share/doc")
    a1_protected_chain(root)
    protected_parent(root)
    directory = root / package
    path = directory / "copyright"
    if not os.path.lexists(directory):
        return ("MISSING_DIRECTORY", None)
    parent = directory.lstat()
    if not stat.S_ISDIR(parent.st_mode) or parent.st_uid != 0 or parent.st_mode & 0o7022:
        # No alias or foreign-ownership fallback. Do not follow the link.
        return ("UNASSESSED_DIRECTORY", mark(parent))
    a1_protected_chain(directory)
    protected_parent(directory)
    if not os.path.lexists(path):
        return ("MISSING_FILE", mark(parent))
    file = path.lstat()
    if not stat.S_ISREG(file.st_mode) or not declared(path, lists[package][2]):
        return ("UNASSESSED_FILE", mark(parent), mark(file))
    row, _ = a1_root_body(path, BODY_CAP, deadline, False)
    a1_need("observe-copyright-1", row[0][6] > 0 and mark(directory.lstat()) == mark(parent))
    return ("OBSERVED_METADATA_ONLY", mark(parent), row)


def observe_a1(probe_body, fixed, libraries, packages, lists, cache, status, deadline):
    global PHASE, ROLE_ORDINAL
    PHASE = "a0-exact-repeat"
    ROLE_ORDINAL = -1
    a1_need("observe-a1-1", public_roles(fixed, libraries, packages, lists) == A0_PUBLIC_ROLES)
    a1_need(
        "observe-a1-2",
        cache[0][6] == A0_CACHE[0]
        and cache[1] == A0_CACHE[1]
        and status[0][6] == A0_STATUS[0]
        and status[1] == A0_STATUS[1],
    )
    a1_need(
        "observe-a1-3",
        tuple(row[1] for row in c_logical_directives(probe_body) if row[0] == "include") == PROBE_INCLUDES,
    )
    PHASE = "include-roster"
    roster = package_include_roster(lists)
    known_headers = {row[0]: row[1] for row in fixed[6:26]}
    a1_need("observe-a1-4", len(known_headers) == 20 and all(path in roster for path in known_headers))

    def read_header(path, cap):
        a1_need("observe-a1-5", path in roster and len(roster[path]) == 1 and 0 < cap <= HEADER_BODY_CAP)
        result = a1_root_body(path, cap, deadline)
        if path in known_headers:
            a1_need("observe-a1-6", result[0] == known_headers[path])
        return result

    PHASE = "include-lexical"
    header_marks, graph = scan_header_graph(probe_body, known_headers, read_header, roster, deadline)
    a1_need("observe-a1-7", set(known_headers) <= set(header_marks))
    graph["declared_roster_roles"] = len(roster)
    graph["declared_roster_sha256"] = hashlib.sha256(
        canonical(
            [
                [str(path), sorted(DEVELOPMENT_PACKAGES.index(package) for package in owners)]
                for path, owners in sorted(roster.items())
            ]
        )
    ).hexdigest()

    PHASE = "libc-script"
    ROLE_ORDINAL = 31
    script_path, script_old, _ = fixed[31]
    script_role, script_body = a1_root_body(script_path, 4096, deadline)
    a1_need("observe-a1-8", script_role == script_old)
    paths = parse_libc_script(script_body)
    usr_alias = exact_usr_lib_alias() if any(value.startswith("/lib/") for value in paths) else None
    expected_paths = (libraries["libc.so.6"][0], fixed[32][0], libraries["ld-linux-x86-64.so.2"][0])
    expected_values = (libraries["libc.so.6"][2], fixed[32][1], libraries["ld-linux-x86-64.so.2"][2])
    for operand, path, value in zip(paths, expected_paths, expected_values, strict=True):
        a1_need(
            "observe-a1-9",
            Path(operand).resolve(strict=True) == path and a1_root_body(path, ROLE_CAP, deadline, False)[0] == value,
        )
    script = {
        "nominal_roles": 3,
        "bytes": len(script_body),
        "sha256": script_role[1],
        "actual_linker_selection": "UNASSESSED",
    }

    PHASE = "crt-structure"
    crt = []
    for ordinal in range(26, 31):
        ROLE_ORDINAL = ordinal
        path, old, _ = fixed[ordinal]
        observed, body = a1_root_body(path, BODY_CAP, deadline)
        a1_need("observe-a1-10", observed == old)
        counts = relocatable_metadata(body)
        crt.append([ordinal, len(body), observed[1], *counts])
        a1_need("observe-a1-11", time.monotonic() < deadline)
    PHASE = "archive-structure"
    archives = []
    for ordinal in (32, 33):
        ROLE_ORDINAL = ordinal
        path, old, _ = fixed[ordinal]
        observed, body = a1_root_body(path, BODY_CAP, deadline)
        a1_need("observe-a1-12", observed == old)
        archives.append([ordinal, len(body), observed[1], ordinary_archive_metadata(body)])
        a1_need("observe-a1-13", time.monotonic() < deadline)

    PHASE = "license-metadata"
    copyrights = {}
    public = []
    for ordinal, package in enumerate(COPYRIGHT_PACKAGES):
        ROLE_ORDINAL = ordinal
        a1_need("observe-a1-14", package in packages and package in lists)
        row = observe_copyright(package, lists, deadline)
        copyrights[package] = row
        public.append(
            [ordinal, row[0], row[2][0][6], row[2][1]] if row[0] == "OBSERVED_METADATA_ONLY" else [ordinal, row[0]]
        )
    ROLE_ORDINAL = -1
    result = {
        "header_lexical": graph,
        "script": script,
        "crt": crt,
        "archives": archives,
        "copyright_roles": public,
        "actual_relocations": "UNASSESSED",
        "actual_linker_binding": "UNASSESSED",
        "stock_rights": "UNASSESSED",
    }
    return header_marks, copyrights, usr_alias, result


def repeat_a1(header_marks, copyrights, usr_alias, lists, deadline):
    global PHASE, ROLE_ORDINAL
    PHASE = "a1-repeat"
    ROLE_ORDINAL = -1
    for ordinal, (path, old) in enumerate(sorted(header_marks.items())):
        ROLE_ORDINAL = ordinal
        a1_need("repeat-a1-1", a1_root_body(path, HEADER_BODY_CAP, deadline, False)[0] == old)
    for ordinal, (package, old) in enumerate(sorted(copyrights.items())):
        ROLE_ORDINAL = ordinal
        a1_need("repeat-a1-2", observe_copyright(package, lists, deadline) == old)
    if usr_alias is not None:
        a1_need("repeat-a1-3", exact_usr_lib_alias() == usr_alias)
    ROLE_ORDINAL = -1


def run(stage, actor_extent, actor_sha, probe_extent, probe_sha, root):
    global PHASE, ROLE_ORDINAL
    deadline = time.monotonic() + 180
    need(root == Path("/home/runner/work/FlitzZip/FlitzZip"))
    need(Path.cwd() == root and root.resolve(strict=True) == root)
    PHASE = "stage"
    before_stage = stage_stamp(stage)
    PHASE = "source"
    actor = root / "tools/semgrep_security3_hosted_native_inputs.py"
    a0_actor = root / "tools/semgrep_security3_hosted_native_stock.py"
    probe = root / "tools/semgrep_security3_hosted_native_abi.c"
    need(Path(__file__) == actor)
    before_source = tuple(
        source_stamp(*args, deadline)
        for args in (
            (actor, actor_extent, actor_sha),
            (probe, probe_extent, probe_sha),
            (a0_actor, 34115, "483c0cb77d6a63e094643c8afbb252ff5071c573476f9ef2abc4b03b1b963966"),
        )
    )
    probe_observed, probe_body = held(probe, os.getuid(), probe_extent, deadline, collect=True)
    need(probe_observed == before_source[1])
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
    a1_headers, a1_docs, a1_alias, a1_receipt = observe_a1(
        probe_body, fixed, libraries, packages, lists, cache, status, deadline
    )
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
                (a0_actor, 34115, "483c0cb77d6a63e094643c8afbb252ff5071c573476f9ef2abc4b03b1b963966"),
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
    repeat_a1(a1_headers, a1_docs, a1_alias, lists, deadline)
    need(not STICKY_FORBIDDEN and time.monotonic() < deadline)
    result = {
        "state": "OBSERVED_BOUNDED_INERT_DEVELOPMENT_INPUT_METADATA_ONLY",
        "development_inputs": a1_receipt,
        "a0_role_pins_exact": True,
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
    marker = b"FLITZ_SECURITY3_NATIVE_INPUTS_R1 " + canonical(result) + b"\n"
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
        label = PHASE if PHASE in PHASES | A1_PHASES else "internal"
        print(
            "FLITZ_SECURITY3_NATIVE_INPUTS_R1 "
            + canonical(
                {
                    "state": "HOLD",
                    "phase": label,
                    "role_ordinal": ROLE_ORDINAL,
                    "role_region": (
                        ROLE_REGION if label in ROLE_DIAGNOSTIC_PHASES and ROLE_REGION in ROLE_REGIONS else "none"
                    ),
                    "a1_predicate": (A1_PREDICATE if label in A1_PHASES and A1_PREDICATE in A1_PREDICATES else "none"),
                    "parent_predicate": (
                        A1_PARENT_PREDICATE
                        if label == "license-metadata"
                        and A1_PREDICATE == "protected-parent-chain"
                        and A1_PARENT_PREDICATE in A1_PARENT_PREDICATES
                        and -1 <= A1_PARENT_ORDINAL <= 4
                        else "none"
                    ),
                    "parent_ordinal": (
                        A1_PARENT_ORDINAL
                        if label == "license-metadata"
                        and A1_PREDICATE == "protected-parent-chain"
                        and A1_PARENT_PREDICATE in A1_PARENT_PREDICATES
                        and -1 <= A1_PARENT_ORDINAL <= 4
                        else -1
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
