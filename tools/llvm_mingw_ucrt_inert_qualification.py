"""Inert qualification of the exact official LLVM-mingw UCRT Linux cross-toolchain asset; no supplier execution."""

import hashlib
import json
import lzma
import os
import re
import ssl
import stat
import struct
import sys
import tarfile
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path, PurePosixPath

MIB = 1024 * 1024
ASSET = (
    "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/"
    "llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64.tar.xz"
)
ASSET_SIZE = 84086044
ASSET_SHA = "7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be"
PUBLISHER_COMMIT = "75e3a85a31b8375785d5a8b1656b3c5bf1c5144a"
LLVM_TAG = "llvmorg-23.1.8"
MINGW_SOURCE = "6bbf64ca2c67b4571e8bd46024f6cdfe2f9c4875"
PUBLISHER_PROVENANCE_SHA = "e327e3302f2336c5af54204affd95a4c7bed08db91deaf5ec1f69fda2bb839cb"
PUBLISHER_BUILD_WORKFLOW_SHA = "15410b7c0646e7da91f581f8e597f61f0c519f1f1be10ebf018f12bdb68a8666"
PREFIX = "llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64"
TAR_CAP = 2048 * MIB
MEMBER_CAP = 100000
FILE_CAP = 768 * MIB
XZ_MEMORY_CAP = 256 * MIB
DEADLINE = 420
PHASE = "initial"
OS_BOUNDARY_TOOLS = tuple(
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
    )
)
EXPECTED_ROUTES = (
    "bin/x86_64-w64-mingw32-clang++",
    "bin/aarch64-w64-mingw32-clang++",
    "bin/x86_64-w64-mingw32-clang",
    "bin/aarch64-w64-mingw32-clang",
    "bin/clang",
    "bin/ld.lld",
    "bin/llvm-ar",
)


class Hold(ValueError):
    """An authored fixed predicate, never supplier text."""


def need(value, predicate="fixed ELF qualification"):
    if not value:
        raise Hold(predicate)


def json_bytes(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def stamp(row):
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


def time_check(deadline):
    need(time.monotonic() <= deadline, "bounded observer deadline")


def stream_hash(stream, extent, deadline):
    need(type(extent) is int and 0 <= extent <= TAR_CAP, "bounded role extent")
    state = hashlib.sha256()
    remaining = extent
    while remaining:
        time_check(deadline)
        block = stream.read(min(remaining, MIB))
        need(block, "complete role body")
        state.update(block)
        remaining -= len(block)
    need(not stream.read(1), "exact bounded role body")
    return state.hexdigest()


def held(path, deadline, *, owner, mode=None, links=1, ceiling=FILE_CAP):
    need(path.is_absolute() and path.resolve(strict=True) == path, "canonical held role")
    pre = path.lstat()
    need(
        stat.S_ISREG(pre.st_mode)
        and pre.st_uid == owner
        and pre.st_nlink == links
        and 0 <= pre.st_size <= ceiling
        and not pre.st_mode & 0o7022,
        "regular exact owner nonwrite held role",
    )
    if mode is not None:
        need(stat.S_IMODE(pre.st_mode) == mode, "exact private mode")
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(pre), "same held input")
        sha = stream_hash(stream, pre.st_size, deadline)
        need(stamp(os.fstat(stream.fileno())) == stamp(pre), "stable held input")
    need(stamp(path.lstat()) == stamp(pre), "stable held path")
    return {"bytes": pre.st_size, "sha256": sha, "mode": stat.S_IMODE(pre.st_mode), "links": links}


def protected(path, deadline):
    path = path.resolve(strict=True)
    need(path.is_relative_to(Path("/usr")), "protected OS route")
    for parent in path.parents:
        row = parent.lstat()
        need(stat.S_ISDIR(row.st_mode) and row.st_uid == 0 and not row.st_mode & 0o7022, "protected OS ancestry")
    return held(path, deadline, owner=0)


def protected_directory(path):
    need(
        path.is_absolute() and path.resolve(strict=True) == path and path.is_relative_to(Path("/usr")),
        "protected OS directory route",
    )
    for parent in (path, *path.parents):
        row = parent.lstat()
        need(
            stat.S_ISDIR(row.st_mode) and row.st_uid == 0 and not row.st_mode & 0o7022,
            "protected OS directory ancestry",
        )


def os_roles(deadline):
    executable = Path("/usr/bin/python3")
    need(executable.is_symlink() and os.readlink(executable) == "python3.14", "stock OS interpreter alias")
    target = executable.resolve(strict=True)
    need(
        target == Path("/usr/bin/python3.14") == Path("/proc/self/exe").resolve(strict=True)
        and Path(sys.executable).resolve(strict=True) == target
        and sys.version_info[:2] == (3, 14),
        "stock OS interpreter identity",
    )
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
        and "LD_LIBRARY_PATH" not in os.environ
        and "LD_PRELOAD" not in os.environ
        and "LD_AUDIT" not in os.environ,
        "closed observer startup",
    )
    paths = {target, *OS_BOUNDARY_TOOLS}
    wanted = ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"]
    need(sys.path == wanted, "closed protected OS module route")
    zip_path = Path(wanted[0])
    protected_directory(zip_path.parent)
    if os.path.lexists(zip_path):
        paths.add(zip_path)
    for name in wanted[1:]:
        protected_directory(Path(name))
    for module in tuple(sys.modules.values()):
        spec = getattr(module, "__spec__", None)
        origin = getattr(spec, "origin", None)
        if origin is not None and origin not in ("built-in", "frozen"):
            candidate = Path(origin)
            need(candidate.is_absolute(), "protected observer module origin")
            paths.add(candidate.resolve(strict=True))
        locations = getattr(spec, "submodule_search_locations", None)
        if locations is not None:
            need(len(locations) <= 16, "bounded observer namespace paths")
            for location in locations:
                protected_directory(Path(location).resolve(strict=True))
    with Path("/proc/self/maps").open("rb") as stream:
        map_raw = stream.read(MIB + 1)
    need(len(map_raw) <= MIB, "bounded observer native map")
    for line in map_raw.decode("utf-8", errors="strict").splitlines():
        parts = line.split(maxsplit=5)
        if len(parts) == 6 and not parts[5].startswith("["):
            path = Path(parts[5])
            need(path.is_absolute() and not parts[5].endswith(" (deleted)"), "protected observer native map")
            paths.add(path.resolve(strict=True))
    need(0 < len(paths) <= 512, "bounded protected observer roles")
    return {str(path): protected(path, deadline) for path in sorted(paths)}


class PublisherRedirect(urllib.request.HTTPRedirectHandler):
    def __init__(self):
        self.target = None
        super().__init__()

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        parsed = urllib.parse.urlsplit(newurl)
        need(
            self.target is None
            and req.full_url == ASSET
            and req.get_method() == "GET"
            and code in (301, 302, 303, 307, 308)
            and parsed.scheme == "https"
            and parsed.hostname == "release-assets.githubusercontent.com"
            and parsed.port in (None, 443)
            and parsed.username is None
            and parsed.password is None
            and not parsed.fragment
            and parsed.path.startswith("/")
            and bool(parsed.query),
            "one fixed publisher redirect",
        )
        self.target = newurl
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def acquire(path, deadline):
    redirect = PublisherRedirect()
    context = ssl.create_default_context()
    opener = urllib.request.build_opener(redirect, urllib.request.HTTPSHandler(context=context))
    request = urllib.request.Request(
        ASSET, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-inert-qualification"}
    )
    state = hashlib.sha256()
    total = 0
    with opener.open(request, timeout=30) as response, path.open("xb") as out:
        need(
            response.status == 200
            and redirect.target == response.geturl()
            and response.headers.get("Content-Length") == str(ASSET_SIZE)
            and response.headers.get("Content-Encoding", "identity") == "identity",
            "exact publisher response",
        )
        while total <= ASSET_SIZE:
            time_check(deadline)
            data = response.read(min(MIB, ASSET_SIZE + 1 - total))
            if not data:
                break
            total += len(data)
            need(total <= ASSET_SIZE, "publisher body cap")
            state.update(data)
            out.write(data)
    need(total == ASSET_SIZE and state.hexdigest() == ASSET_SHA, "publisher body strong pin")
    need(
        held(path, deadline, owner=os.geteuid(), mode=0o600)
        == {"bytes": ASSET_SIZE, "sha256": ASSET_SHA, "mode": 0o600, "links": 1},
        "publisher archive repeat",
    )


def decompress_xz(archive_input, out, deadline, cap, memory):
    need(
        type(cap) is int and 0 < cap <= TAR_CAP and type(memory) is int and 0 < memory <= XZ_MEMORY_CAP,
        "bounded XZ admission",
    )
    total = 0
    # One exact XZ stream. No concatenated stream or trailing input,
    # and liblzma dictionary allocation is explicitly capped.
    decoder = lzma.LZMADecompressor(format=lzma.FORMAT_XZ, memlimit=memory)
    while not decoder.eof:
        time_check(deadline)
        if decoder.needs_input:
            block = archive_input.read(MIB)
            need(block, "complete XZ input")
        else:
            block = b""
        raw = decoder.decompress(block, max_length=min(MIB, cap + 1 - total))
        total += len(raw)
        need(total <= cap, "archive decompression cap")
        out.write(raw)
    need(not decoder.unused_data and not archive_input.read(1), "one complete XZ stream")
    return total


def decompress(source, target, deadline):
    before = source.lstat()
    with os.fdopen(os.open(source, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as archive_input:
        need(
            stamp(os.fstat(archive_input.fileno())) == stamp(before)
            and stream_hash(archive_input, ASSET_SIZE, deadline) == ASSET_SHA,
            "same compressed input",
        )
        archive_input.seek(0)
        with target.open("xb") as out:
            total = decompress_xz(archive_input, out, deadline, TAR_CAP, XZ_MEMORY_CAP)
        need(stamp(os.fstat(archive_input.fileno())) == stamp(before), "stable compressed input")
    need(stamp(source.lstat()) == stamp(before), "stable compressed path")
    need(1024 <= total <= TAR_CAP and total % 512 == 0, "bounded tar extent")
    return total


def name_of(raw, *, root=False):
    need(
        type(raw) is str
        and 0 < len(raw.encode("utf-8")) <= 1024
        and not any(ord(ch) < 32 or ord(ch) == 127 for ch in raw)
        and "\\" not in raw,
        "archive name syntax",
    )
    if raw in (".", "./"):
        need(root, "root only directory")
        return "."
    if raw.startswith("./"):
        raw = raw[2:]
    p = PurePosixPath(raw)
    need(
        raw != "."
        and p.parts
        and not p.is_absolute()
        and p.as_posix() == raw
        and all(part not in (".", "..") for part in p.parts),
        "canonical archive name",
    )
    return raw


def alias_name(name, raw, *, hard):
    need(
        type(raw) is str
        and 0 < len(raw.encode("utf-8")) <= 1024
        and not raw.startswith("/")
        and "\\" not in raw
        and not any(ord(ch) < 32 or ord(ch) == 127 for ch in raw),
        "internal alias syntax",
    )
    parent = [] if hard else list(PurePosixPath(name).parent.parts)
    if raw.startswith("./"):
        raw = raw[2:]
    parts = raw.split("/")
    while parts and parts[0] == "..":
        need(not hard and parent, "internal alias parent prefix")
        parent.pop()
        parts.pop(0)
    need(parts and all(part not in ("", ".", "..") for part in parts), "canonical internal alias suffix")
    # Positive suffix parents must be explicit ordinary directories in the
    # closed archive roster. No path may traverse an alias then backtrack.
    return name_of("/".join(parent + parts))


def ustar_text(field):
    value, separator, tail = field.partition(b"\0")
    need(not separator or not any(tail), "zero USTAR text padding")
    try:
        text = value.decode("utf-8", "strict")
    except UnicodeError:
        raise Hold("USTAR text encoding") from None
    need(not any(ord(ch) < 32 or ord(ch) == 127 for ch in text), "USTAR text control")
    return text


def ustar_octal(field, *, empty=False):
    # Reject GNU base-256 numbers, signs, embedded NUL or non-octal members.
    need(field[-1] in (0, 32), "USTAR numeric terminator")
    value = field.rstrip(b"\0 ").lstrip(b" ")
    if not value:
        need(empty, "USTAR numeric digits")
        return 0
    need(re.fullmatch(rb"[0-7]+", value) is not None, "USTAR numeric digits")
    return int(value, 8)


def tar_record(state, offset, data, name, kind, size, mode, uid, gid, mtime, literal, uname, gname, major, minor):
    row = [offset, data, name, kind.hex(), size, mode, uid, gid, mtime, literal, uname, gname, major, minor]
    state.update(json_bytes(row) + b"\n")


def ustar_preflight(stream, extent, deadline, cap=MEMBER_CAP):
    """Bound raw USTAR headers before any tarfile parser/extension allocation."""
    need(type(extent) is int and 1024 <= extent <= TAR_CAP and extent % 512 == 0, "bounded raw USTAR extent")
    need(type(cap) is int and 1 <= cap <= MEMBER_CAP, "bounded raw USTAR count")
    state = hashlib.sha256()
    offset = count = total = 0
    previous = None
    timestamp = None
    while offset < extent:
        time_check(deadline)
        stream.seek(offset)
        header = stream.read(512)
        need(len(header) == 512, "complete raw USTAR header")
        if not any(header):
            tar_terminal(stream, offset, extent, deadline)
            need(count > 0, "nonempty raw USTAR roster")
            stream.seek(0)
            return count, total, offset, state.hexdigest()
        need(count < cap, "bounded raw USTAR count")
        need(header[257:265] == b"ustar\x0000" and not any(header[500:]), "exact USTAR magic and padding")
        checksum = ustar_octal(header[148:156])
        need(checksum == sum(header[:148]) + 8 * 32 + sum(header[156:]), "USTAR header checksum")
        kind = header[156:157]
        need(kind in (b"\0", b"0", b"1", b"2", b"5"), "fixed USTAR ordinary type")
        leaf = ustar_text(header[:100])
        prefix = ustar_text(header[345:500])
        need(bool(leaf), "nonempty USTAR leaf")
        raw_name = prefix + "/" + leaf if prefix else leaf
        if kind == b"5" and raw_name.endswith("/"):
            raw_name = raw_name[:-1]
        name = name_of(raw_name)
        need(raw_name == name, "exact canonical publisher USTAR path")
        need(name == PREFIX or name.startswith(PREFIX + "/"), "single immutable toolchain archive prefix")
        key = tuple(part.encode("utf-8") for part in PurePosixPath(name).parts)
        need(previous is None or previous < key, "sorted distinct USTAR member paths")
        need(count != 0 or (name == PREFIX and kind == b"5"), "explicit USTAR toolchain root")
        previous = key
        mode = ustar_octal(header[100:108])
        uid = ustar_octal(header[108:116])
        gid = ustar_octal(header[116:124])
        size = ustar_octal(header[124:136])
        mtime = ustar_octal(header[136:148])
        need(0 <= mode <= 0o777 and uid == gid == 0, "ordinary USTAR mode and numeric owner")
        need(timestamp is None or mtime == timestamp, "single publisher USTAR modification time")
        timestamp = mtime
        literal = ustar_text(header[157:257])
        uname = ustar_text(header[265:297])
        gname = ustar_text(header[297:329])
        major = ustar_octal(header[329:337], empty=True)
        minor = ustar_octal(header[337:345], empty=True)
        need(major == minor == 0, "ordinary USTAR device fields")
        if kind in (b"0", b"\0"):
            need(size <= FILE_CAP and not literal, "ordinary USTAR regular extent")
            total += size
            need(total <= TAR_CAP, "aggregate regular extent")
        else:
            need(size == 0, "empty USTAR nonregular role")
            if kind in (b"1", b"2"):
                alias_name(name, literal, hard=kind == b"1")
            else:
                need(not literal, "empty USTAR directory link")
        data = offset + 512
        padding = (-size) % 512
        end = data + size + padding
        need(end <= extent, "bounded contiguous USTAR body")
        if padding:
            stream.seek(data + size)
            body = stream.read(padding)
            need(len(body) == padding and not any(body), "zero USTAR body padding")
        tar_record(state, offset, data, name, kind, size, mode, uid, gid, mtime, literal, uname, gname, major, minor)
        count += 1
        offset = end
    raise Hold("complete USTAR terminal records")


def roster(archive, deadline, preflight):
    rows = {}
    total = 0
    last_end = 0
    count = 0
    state = hashlib.sha256()
    for member in archive:
        time_check(deadline)
        need(
            len(rows) < MEMBER_CAP and member.sparse is None and member.size >= 0 and not member.mode & 0o7000,
            "bounded ordinary tar role",
        )
        name = name_of(member.name)
        need(
            member.offset == last_end and member.offset_data == member.offset + 512,
            "contiguous admitted USTAR member geometry",
        )
        tar_record(
            state,
            member.offset,
            member.offset_data,
            name,
            member.type,
            member.size,
            member.mode,
            member.uid,
            member.gid,
            member.mtime,
            member.linkname,
            member.uname,
            member.gname,
            member.devmajor,
            member.devminor,
        )
        count += 1
        last_end = member.offset_data + ((member.size + 511) // 512) * 512
        need(name == PREFIX or name.startswith(PREFIX + "/"), "single immutable toolchain archive prefix")
        need(name not in rows, "unique archive member")
        if member.isdir():
            need(member.size == 0, "empty directory role")
            kind = "directory"
        elif member.isfile():
            need(
                member.type in (tarfile.REGTYPE, tarfile.AREGTYPE) and member.size <= FILE_CAP,
                "ordinary bounded regular archive role",
            )
            total += member.size
            need(total <= TAR_CAP, "aggregate regular extent")
            kind = "file"
        elif member.issym() or member.islnk():
            need(member.size == 0, "empty alias role")
            kind = "hardlink" if member.islnk() else "symlink"
        else:
            raise Hold("unadmitted archive member type")
        row = {"kind": kind, "archive_mode": member.mode, "bytes": member.size}
        if kind in ("hardlink", "symlink"):
            row["literal"] = member.linkname
            row["target"] = alias_name(name, member.linkname, hard=kind == "hardlink")
        rows[name] = (member, row)
    need(
        0 < len(rows) <= MEMBER_CAP and PREFIX in rows and rows[PREFIX][1]["kind"] == "directory",
        "nonempty closed archive with explicit toolchain root",
    )
    need((count, total, last_end, state.hexdigest()) == preflight, "complete raw USTAR and parser roster join")
    for name in rows:
        for parent in PurePosixPath(name).parents:
            if str(parent) != ".":
                need(
                    str(parent) in rows and rows[str(parent)][1]["kind"] == "directory",
                    "explicit ordinary archive ancestor",
                )
    for name, (_, row) in rows.items():
        if row["kind"] not in ("hardlink", "symlink"):
            continue
        seen = {name}
        target = row["target"]
        while True:
            need(target in rows and target not in seen and len(seen) <= 64, "closed acyclic alias graph")
            seen.add(target)
            selected = rows[target][1]
            if selected["kind"] not in ("hardlink", "symlink"):
                break
            need(row["kind"] != "hardlink" or selected["kind"] == "hardlink", "hardlink cannot reinterpret a symlink")
            target = selected["target"]
        need(row["kind"] != "hardlink" or selected["kind"] == "file", "hardlink regular destination")
        row["resolved"] = target
    return rows, total, last_end


def tar_terminal(stream, last_end, extent, deadline):
    stream.seek(last_end)
    remaining = extent - last_end
    need(1024 <= remaining <= 64 * MIB, "bounded tar terminal padding")
    while remaining:
        time_check(deadline)
        body = stream.read(min(remaining, MIB))
        need(body and not any(body), "zero tar terminal padding")
        remaining -= len(body)
    need(not stream.read(1), "exact tar terminal extent")


def extract(archive, rows, root, deadline):
    euid = os.geteuid()
    root.mkdir(mode=0o700)
    for name, (_, row) in sorted(rows.items(), key=lambda item: (item[0].count("/"), item[0])):
        if row["kind"] == "directory":
            (root / name).mkdir(mode=0o700)
    for name, (member, row) in sorted(rows.items()):
        if row["kind"] != "file":
            continue
        time_check(deadline)
        path = root / name
        mode = 0o700 if row["archive_mode"] & 0o111 else 0o600
        flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
        state = hashlib.sha256()
        with archive.extractfile(member) as original, os.fdopen(os.open(path, flags, mode), "wb") as out:
            remaining = row["bytes"]
            while remaining:
                time_check(deadline)
                data = original.read(min(remaining, MIB))
                need(data, "complete regular archive body")
                state.update(data)
                out.write(data)
                remaining -= len(data)
            need(not original.read(1), "exact regular archive body")
        row["sha256"] = state.hexdigest()
        row["private_mode"] = mode
    for name, (_, row) in sorted(rows.items()):
        if row["kind"] == "hardlink":
            os.link(root / row["resolved"], root / name, follow_symlinks=False)
        elif row["kind"] == "symlink":
            (root / name).symlink_to(row["literal"])
    return inventory(root, rows, euid, deadline)


def inventory(root, rows, euid, deadline):
    actual = {}
    todo = [root]
    while todo:
        here = todo.pop()
        current = here.lstat()
        need(
            stat.S_ISDIR(current.st_mode) and current.st_uid == euid and stat.S_IMODE(current.st_mode) == 0o700,
            "closed private directories",
        )
        for entry in here.iterdir():
            need(len(actual) < MEMBER_CAP, "closed actual member cap")
            name = entry.relative_to(root).as_posix()
            need(name in rows and name not in actual, "closed actual member")
            actual[name] = entry
            if stat.S_ISDIR(entry.lstat().st_mode):
                todo.append(entry)
    need(set(actual) == set(rows), "exact actual member roster")
    link_counts = {}
    for _, row in rows.values():
        if row["kind"] == "hardlink":
            target = row["resolved"]
            link_counts[target] = link_counts.get(target, 1) + 1
    for name, (_, row) in sorted(rows.items()):
        time_check(deadline)
        path = actual[name]
        observed = path.lstat()
        need(observed.st_uid == euid, "private role owner")
        kind = row["kind"]
        if kind == "directory":
            need(stat.S_ISDIR(observed.st_mode) and stat.S_IMODE(observed.st_mode) == 0o700, "private directory")
        elif kind == "symlink":
            need(
                stat.S_ISLNK(observed.st_mode)
                and os.readlink(path) == row["literal"]
                and path.resolve(strict=True) == root / row["resolved"],
                "exact private symlink",
            )
        else:
            target = name if kind == "file" else row["resolved"]
            expected = rows[target][1]
            pin = held(path, deadline, owner=euid, mode=expected["private_mode"], links=link_counts.get(target, 1))
            need(
                (pin["bytes"], pin["sha256"]) == (expected["bytes"], expected["sha256"]),
                "complete private regular body",
            )
            if kind == "hardlink":
                target_stat = (root / target).lstat()
                need(
                    (observed.st_dev, observed.st_ino) == (target_stat.st_dev, target_stat.st_ino),
                    "exact private hardlink inode",
                )
    return {name: row for name, (_, row) in sorted(rows.items())}


def map_file(loads, v, n):
    need(type(v) is int and type(n) is int and 0 <= v < 2**64 and 0 < n <= 64 * MIB and v + n <= 2**64)
    end = v + n
    first = None
    previous = None
    while v < end:
        matches = [(a, b, o) for a, b, o in loads if a <= v < b]
        need(len(matches) == 1)
        a, b, o = matches[0]
        q = o + v - a
        step = min(end, b) - v
        # A second PT_LOAD starting inside this slice would make it ambiguous
        # even if it shares a coincidental offset.
        need(not any(a < v2 < v + step for v2, b2, o2 in loads if (v2, b2, o2) != (a, b, o)))
        need(previous is None or q == previous)
        if first is None:
            first = q
        previous = q + step
        v += step
    need(first is not None)
    return first


def elf(f, n):
    def take(off, size):
        need(type(off) is int and type(size) is int and 0 <= off <= n and 0 <= size <= 16 * MIB and off + size <= n)
        f.seek(off)
        b = f.read(size)
        need(len(b) == size)
        return b

    h = take(0, 64)
    need(h[:7] == b"\x7fELF\x02\x01\x01")
    typ, mach, ev, entry, phoff, shoff, flags, ehsz, phsz, phn, shsz, shn, shstr = struct.unpack_from(
        "<HHIQQQIHHHHHH", h, 16
    )
    need(ev == 1 and mach == 62 and typ in (2, 3) and ehsz == 64 and phsz == 56 and 0 < phn <= 1024)
    ph = [struct.unpack_from("<IIQQQQQQ", take(phoff + i * phsz, phsz)) for i in range(phn)]
    for t, _fl, off, va, _pa, fs, ms, _al in ph:
        need(off + fs <= n and va + ms <= 2**64 and (t != 1 or fs <= ms))
    dyn = [x for x in ph if x[0] == 2]
    need(len(dyn) == 1)
    x = dyn[0]
    need(x[5] % 16 == 0 and 0 < x[5] <= MIB)
    tags = []
    for tag, val in struct.iter_unpack("<qQ", take(x[2], x[5])):
        if tag == 0:
            break
        tags.append((tag, val))
    need(len(tags) < x[5] // 16 and len(tags) <= 65535)
    # Dynamic auditing/filtering would create a second implicit loader boundary.
    need(not any(t in (0x6FFFFEFB, 0x6FFFFEFC, 0x7FFFFFFD, 0x7FFFFFFF) for t, _ in tags))

    def single(k):
        vals = [v for t, v in tags if t == k]
        need(len(vals) == 1)
        return vals[0]

    va = single(5)
    extent = single(10)
    loads = sorted((x[3], x[3] + x[5], x[2]) for x in ph if x[0] == 1 and x[5])
    start = map_file(loads, va, extent)
    # This profile has a known strtab spanning two adjacent PT_LOADs.
    need(start + extent <= n)

    def string(i):
        need(0 <= i < extent)
        b = take(start + i, min(4096, extent - i))
        need(b"\0" in b)
        b = b[: b.index(b"\0")]
        need(b and all(32 <= x <= 126 for x in b))
        return b.decode("ascii")

    def tx(tag):
        offsets = []
        limit = 64 if tag == 1 else 1
        for t, value in tags:
            if t == tag:
                need(len(offsets) < limit, "bounded dynamic string references")
                offsets.append(value)
        v = [string(value) for value in offsets]
        if tag == 1:
            need(len(v) == len(set(v)) and all("/" not in a for a in v))
        return v

    flags = []
    flag_types = set()
    for tag, value in tags:
        if tag in (30, 0x6FFFFFFB):
            need(tag not in flag_types, "singleton dynamic flag tags")
            flag_types.add(tag)
            flags.append([tag, value])
    interp_headers = [x for x in ph if x[0] == 3]
    need(len(interp_headers) <= 1, "singleton ELF interpreter")
    interp = []
    for x in interp_headers:
        need(1 < x[5] <= 4096)
        b = take(x[2], x[5])
        need(b.endswith(b"\0") and b.count(b"\0") == 1)
        interp.append(b[:-1].decode("ascii"))
    return {
        "elfType": typ,
        "machine": mach,
        "needed": tx(1),
        "soname": tx(14),
        "rpath": tx(15),
        "runpath": tx(29),
        "interp": interp,
        "flags": flags,
        "phnum": phn,
        "dynamicTags": len(tags),
    }


def pe_header(stream, extent):
    """Inert minimal PE header geometry, no image loading or import claim."""
    stream.seek(0)
    head = stream.read(64)
    need(len(head) == 64 and head[:2] == b"MZ", "Windows PE DOS header")
    offset = struct.unpack_from("<I", head, 0x3C)[0]
    need(64 <= offset <= min(extent - 24, MIB), "Windows PE header route")
    stream.seek(offset)
    pe = stream.read(24)
    need(len(pe) == 24 and pe[:4] == b"PE\0\0", "Windows PE signature")
    machine, sections = struct.unpack_from("<HH", pe, 4)
    optional, flags = struct.unpack_from("<HH", pe, 20)
    need(
        machine in (0x14C, 0x8664, 0x1C4, 0xAA64, 0xA641, 0xA64E)
        and 0 < sections <= 96
        and 0 < optional <= 4096
        and offset + 24 + optional + 40 * sections <= extent
        and flags & 2,
        "bounded Windows native role",
    )
    return {"machine": machine, "sections": sections, "optional_header_bytes": optional, "flags": flags}


class ReportRows:
    """Bound serialized aggregate report-bearing row contents before retention."""

    def __init__(self, cap=512 * 1024):
        need(type(cap) is int and 0 < cap <= 512 * 1024, "bounded report row budget")
        self.cap = cap
        self.used = 0

    def append(self, bucket, row):
        extent = len(json_bytes(row)) + (1 if bucket else 0)
        need(extent <= self.cap - self.used, "bounded cumulative publisher report rows")
        self.used += extent
        bucket.append(row)


def native_rows(root, rows, deadline):
    report_rows = ReportRows()
    host = []
    windows = []
    notices = []
    archive_rows = []
    scripts = []
    for name, row in rows.items():
        if row["kind"] != "file":
            continue
        time_check(deadline)
        path = root / name
        basename = path.name.casefold()
        pin = {"name": name, "bytes": row["bytes"], "sha256": row["sha256"]}
        if re.search(r"licen[cs]e|copying|copyright|notice", basename):
            need(len(notices) < 2048, "bounded publisher notice roles")
            report_rows.append(notices, pin)
        before = path.lstat()
        with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
            need(stamp(os.fstat(stream.fileno())) == stamp(before), "same native candidate")
            magic = stream.read(8)
            if magic.startswith(b"\x7fELF"):
                need(len(host) < 512, "bounded ELF role count")
                stream.seek(0)
                head = stream.read(20)
                kind, machine = struct.unpack_from("<HH", head, 16) if len(head) == 20 else (None, None)
                try:
                    metadata = elf(stream, before.st_size)
                except ValueError:
                    metadata = None
                report_rows.append(host, {**pin, "elf_type": kind, "machine": machine, "metadata": metadata})
            elif magic.startswith(b"MZ"):
                need(len(windows) < 1024, "bounded Windows PE role count")
                try:
                    metadata = pe_header(stream, before.st_size)
                except Hold:
                    metadata = None
                report_rows.append(windows, {**pin, "metadata": metadata})
            elif magic in (b"!<arch>\n", b"!<thin>\n"):
                need(len(archive_rows) < 10000, "bounded archive library count")
                archive_rows.append({**pin, "kind": "thin" if magic == b"!<thin>\n" else "regular"})
            elif magic.startswith(b"#!"):
                need(len(scripts) < 2048, "bounded script candidate count")
                scripts.append(pin)
            need(stamp(os.fstat(stream.fileno())) == stamp(before), "stable native candidate")
        need(stamp(path.lstat()) == stamp(before), "stable native candidate path")
    return host, windows, notices, archive_rows, scripts


def compiler_routes(rows, host, scripts):
    native = {row["name"]: row for row in host}
    scripted = {row["name"] for row in scripts}
    out = {}
    for part in EXPECTED_ROUTES:
        name = PREFIX + "/" + part
        row = rows.get(name)
        if row is None:
            out[part] = {"state": "ABSENT"}
            continue
        target = row.get("resolved", name)
        selected = rows[target]
        if selected["kind"] != "file":
            out[part] = {"state": "NONFILE"}
            continue
        meta = native.get(target)
        if meta is not None:
            kind = "ELF_DYNAMIC_METADATA" if meta["metadata"] is not None else "ELF_METADATA_UNASSESSED"
        elif target in scripted:
            kind = "SCRIPT_UNEXECUTED"
        else:
            kind = "OTHER_FILE_UNASSESSED"
        out[part] = {
            "state": kind,
            "target": target,
            "bytes": selected["bytes"],
            "sha256": selected["sha256"],
            "private_mode": selected["private_mode"],
        }
    return out


def main():
    global PHASE
    need(len(sys.argv) == 2 and os.geteuid() != 0, "private observer argument")
    work = Path(sys.argv[1])
    need(
        work.is_absolute()
        and work.resolve(strict=True) == work
        and not list(work.iterdir())
        and work.lstat().st_uid == os.geteuid()
        and stat.S_IMODE(work.lstat().st_mode) == 0o700,
        "closed private observer work",
    )
    os.umask(0o077)
    deadline = time.monotonic() + DEADLINE
    # Load ordinary HTTPS trust before first protected module/native observation.
    ssl.create_default_context()
    PHASE = "protected-observer-start"
    host_before = os_roles(deadline)
    free = os.statvfs(work)
    need(free.f_bavail * free.f_frsize >= 3 * TAR_CAP, "private observer capacity")
    compressed, tar_path, root = work / "publisher.tar.xz", work / "publisher.tar", work / "runtime"
    PHASE = "publisher-acquisition"
    acquire(compressed, deadline)
    PHASE = "bounded-xz"
    size = decompress(compressed, tar_path, deadline)
    PHASE = "private-tar"
    tar_before = tar_path.lstat()
    need(
        stat.S_ISREG(tar_before.st_mode)
        and tar_before.st_uid == os.geteuid()
        and stat.S_IMODE(tar_before.st_mode) == 0o600
        and tar_before.st_nlink == 1
        and tar_before.st_size == size,
        "exact private tar input",
    )
    with os.fdopen(os.open(tar_path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as tar_stream:
        need(stamp(os.fstat(tar_stream.fileno())) == stamp(tar_before), "same private tar input")
        tar_sha = stream_hash(tar_stream, size, deadline)
        tar_stream.seek(0)
        preflight = ustar_preflight(tar_stream, size, deadline)
        with tarfile.open(fileobj=tar_stream, mode="r:", encoding="utf-8", errors="strict") as archive:
            rows, total, last_end = roster(archive, deadline, preflight)
            tar_terminal(tar_stream, last_end, size, deadline)
            PHASE = "private-extraction"
            selected = extract(archive, rows, root, deadline)
        tar_stream.seek(0)
        need(
            stream_hash(tar_stream, size, deadline) == tar_sha
            and stamp(os.fstat(tar_stream.fileno())) == stamp(tar_before),
            "same private tar repeat",
        )
    need(stamp(tar_path.lstat()) == stamp(tar_before), "stable private tar path")
    PHASE = "inert-toolchain-native-and-notice-inventory"
    native, windows, notices, archives, scripts = native_rows(root, selected, deadline)
    routes = compiler_routes(selected, native, scripts)
    need(
        native and windows and notices and archives and inventory(root, rows, os.geteuid(), deadline) == selected,
        "complete private toolchain role repeat",
    )
    need(
        held(compressed, deadline, owner=os.geteuid(), mode=0o600)
        == {"bytes": ASSET_SIZE, "sha256": ASSET_SHA, "mode": 0o600, "links": 1},
        "archive repeat after extraction",
    )
    PHASE = "protected-observer-repeat"
    host_after = os_roles(deadline)
    need(all(host_after.get(name) == pin for name, pin in host_before.items()), "stable protected observer roles")
    report = {
        "schema": "FLITZ_LLVM_MINGW_UCRT_INERT_R1",
        "publisher_commit": PUBLISHER_COMMIT,
        "llvm_tag": LLVM_TAG,
        "mingw_source": MINGW_SOURCE,
        "publisher_source_provenance_sha256": PUBLISHER_PROVENANCE_SHA,
        "publisher_build_workflow_sha256": PUBLISHER_BUILD_WORKFLOW_SHA,
        "publisher_source_notice_scope": "SEPARATE_TAG_SOURCE_NOT_ARCHIVE_WITH_LINKED_RIGHTS",
        "state": "OBSERVED_INERT_ONLY",
        "asset_bytes": ASSET_SIZE,
        "asset_sha256": ASSET_SHA,
        "tar_bytes": size,
        "tar_sha256": tar_sha,
        "role_count": len(selected),
        "regular_bytes": total,
        "role_sha256": digest(json_bytes(selected)),
        "host_elf_roles": native,
        "windows_pe_roles": windows,
        "windows_pe_header_holds": sum(row["metadata"] is None for row in windows),
        "notice_roles": notices,
        "archive_library_count": len(archives),
        "archive_library_roster_sha256": digest(json_bytes(archives)),
        "thin_library_count": sum(row["kind"] == "thin" for row in archives),
        "script_count": len(scripts),
        "script_roster_sha256": digest(json_bytes(scripts)),
        "compiler_routes": routes,
        "host_native_metadata_holds": sum(row["metadata"] is None and row["elf_type"] != 1 for row in native),
        "compiler_execution": "NO",
        "target_execution": "NO",
        "host_role_count": len(host_after),
        "host_role_sha256": digest(json_bytes(host_after)),
        "native_dependency_closure": "UNASSESSED",
        "relocation": "UNASSESSED",
        "complete_runtime_rights": "UNASSESSED",
        "supplier_execution": "NO",
    }
    raw = json_bytes(report)
    need(len(raw) <= 512 * 1024, "bounded typed publisher receipt")
    (work / "receipt.json").write_bytes(raw)
    print("FLITZ_LLVM_MINGW_UCRT_INERT_R1 " + raw.decode("ascii"))


if __name__ == "__main__":
    try:
        main()
    except Hold as error:
        print(
            "FLITZ_LLVM_MINGW_UCRT_INERT_HOLD " + json_bytes({"phase": PHASE, "predicate": str(error)}).decode("ascii")
        )
        raise SystemExit(78) from None
    except (OSError, EOFError, ValueError, lzma.LZMAError, tarfile.TarError, urllib.error.URLError):
        # Raw paths, URL query, external source and exception bodies are private.
        print(
            "FLITZ_LLVM_MINGW_UCRT_INERT_HOLD "
            + json_bytes({"phase": PHASE, "predicate": "stock-runtime-error"}).decode("ascii")
        )
        raise SystemExit(78) from None
