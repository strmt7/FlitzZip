"""Inert qualification of the immutable publisher CPython asset; never execute archive files."""

import gzip
import hashlib
import json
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
    "https://github.com/actions/python-versions/releases/download/"
    "3.14.11-48195171397/python-3.14.11-linux-26.04-x64.tar.gz"
)
ASSET_SIZE = 111818677
ASSET_SHA = "1955a128a5adf8612425364b4b2d06036756bd2bd98fc8ad9654b073b8d2df89"
TAR_CAP = 1024 * MIB
MEMBER_CAP = 60000
FILE_CAP = 320 * MIB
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
SOURCE_PINS = {
    "bin/python3.14": (17856, "7d2273293a3c99022c8e07792592178cd3df7b71a035ae67be54dfba3f02371f"),
    "lib/python3.14/LICENSE.txt": (13804, "b0e25a78cffb43f4d92de8b61ccfa1f1f98ecbc22330b54b5251e7b6ba010231"),
    "lib/python3.14/venv/__init__.py": (31340, "824e140dce22b333307a5631d863ea459f14f442618f77214b2cbd6df7d0eed4"),
    "lib/python3.14/socket.py": (37792, "d0fd1130e427d7313a9f1ea0b7a6a7b4a1feceb7836ba33b3a70f999b778d476"),
    "lib/python3.14/subprocess.py": (90748, "7fa4af83422024a19e64a80937f6c8094244c3397372a495b348dfbe44a5dd72"),
    "lib/python3.14/platform.py": (49128, "240eba74565cd0dc4f99f182f7afc32bbea0593016ddb34165b529b5bcb6be0a"),
    "lib/python3.14/urllib/request.py": (80653, "7efdd7027c071f5b1b58c550435a5c8d336216cb1c45bce2d768c9b629c590a3"),
    "lib/python3.14/urllib/parse.py": (46980, "484b633b81d024da52649c7ff775c81b338de9f60585c94e5adfe335a27d9509"),
    "lib/python3.14/ssl.py": (53296, "dc44dc9a0b041790b2527e3613bc97e7f268ac369cef2e69ad563e7bda5ecf2a"),
    "lib/python3.14/ipaddress.py": (81394, "3a959dfacfcaec93d6df48a245a7249bbfbcba299a36a9223b8c75308582398b"),
    "lib/python3.14/http/client.py": (60379, "922e97c46c5aa11c8e740b04fa6067a70387e990515f2eede82f9ba4463b8efd"),
}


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


def decompress(source, target, deadline):
    total = 0
    before = source.lstat()
    with os.fdopen(os.open(source, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as archive_input:
        need(
            stamp(os.fstat(archive_input.fileno())) == stamp(before)
            and stream_hash(archive_input, ASSET_SIZE, deadline) == ASSET_SHA,
            "same compressed input",
        )
        archive_input.seek(0)
        with gzip.GzipFile(fileobj=archive_input, mode="rb") as compressed, target.open("xb") as out:
            while True:
                time_check(deadline)
                block = compressed.read(min(MIB, TAR_CAP + 1 - total))
                if not block:
                    break
                total += len(block)
                need(total <= TAR_CAP, "archive decompression cap")
                out.write(block)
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


def roster(archive, deadline):
    rows = {}
    total = 0
    root_seen = False
    last_end = 0
    for member in archive:
        time_check(deadline)
        need(
            len(rows) < MEMBER_CAP and member.sparse is None and member.size >= 0 and not member.mode & 0o7000,
            "bounded ordinary tar role",
        )
        name = name_of(member.name, root=member.isdir())
        need(
            member.offset >= last_end and member.offset_data >= member.offset and member.offset_data % 512 == 0,
            "ordered tar data layout",
        )
        last_end = member.offset_data + ((member.size + 511) // 512) * 512
        if name == ".":
            need(not root_seen and member.isdir() and member.size == 0, "single archive root")
            root_seen = True
            continue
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
    need(0 < len(rows) <= MEMBER_CAP, "nonempty closed archive")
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
        v = [string(a) for t, a in tags if t == tag]
        need(len(v) <= 64)
        if tag != 1:
            need(len(v) <= 1)
        if tag == 1:
            need(len(v) == len(set(v)) and all("/" not in a for a in v))
        return v

    interp = []
    for x in ph:
        if x[0] == 3:
            need(1 < x[5] <= 4096)
            b = take(x[2], x[5])
            need(b.endswith(b"\0") and b.count(b"\0") == 1)
            interp.append(b[:-1].decode("ascii"))
    need(len(interp) <= 1)
    return {
        "elfType": typ,
        "machine": mach,
        "needed": tx(1),
        "soname": tx(14),
        "rpath": tx(15),
        "runpath": tx(29),
        "interp": interp,
        "flags": [[t, v] for t, v in tags if t in (30, 0x6FFFFFFB)],
        "phnum": phn,
        "dynamicTags": len(tags),
    }


def native_rows(root, rows, deadline):
    result = []
    notices = []
    for name, row in rows.items():
        if row["kind"] != "file":
            continue
        time_check(deadline)
        path = root / name
        basename = path.name.casefold()
        if re.search(r"licen[cs]e|copying|copyright|notice", basename):
            need(len(notices) < 2048, "bounded publisher notice roles")
            notices.append({"name": name, "bytes": row["bytes"], "sha256": row["sha256"]})
        before = path.lstat()
        with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
            need(stamp(os.fstat(stream.fileno())) == stamp(before), "same native candidate")
            magic = stream.read(4)
            if magic == b"\x7fELF":
                need(len(result) < 512, "bounded native role count")
                try:
                    meta = elf(stream, before.st_size)
                except ValueError:
                    meta = None
            need(stamp(os.fstat(stream.fileno())) == stamp(before), "stable native candidate")
        need(stamp(path.lstat()) == stamp(before), "stable native candidate path")
        if magic == b"\x7fELF":
            result.append({"name": name, "bytes": row["bytes"], "sha256": row["sha256"], "metadata": meta})
    return result, notices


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
    compressed, tar_path, root = work / "publisher.tar.gz", work / "publisher.tar", work / "runtime"
    PHASE = "publisher-acquisition"
    acquire(compressed, deadline)
    PHASE = "bounded-gzip"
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
        with tarfile.open(fileobj=tar_stream, mode="r:") as archive:
            rows, total, last_end = roster(archive, deadline)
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
    PHASE = "fixed-source-and-native-inventory"
    source = {}
    for name in SOURCE_PINS:
        need(name in selected and selected[name]["kind"] == "file", "fixed publisher source role")
        row = selected[name]
        source[name] = (row["bytes"], row["sha256"])
    native, notices = native_rows(root, selected, deadline)
    need(
        native and notices and inventory(root, rows, os.geteuid(), deadline) == selected,
        "complete private runtime role repeat",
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
        "schema": "FLITZ_PUBLISHER_PYTHON_INERT_R1",
        "state": "OBSERVED_INERT_ONLY",
        "asset_bytes": ASSET_SIZE,
        "asset_sha256": ASSET_SHA,
        "tar_bytes": size,
        "tar_sha256": tar_sha,
        "role_count": len(selected),
        "regular_bytes": total,
        "role_sha256": digest(json_bytes(selected)),
        "original_source_roles": {
            name: {"bytes": pin[0], "sha256": pin[1], "matches": tuple(pin) == SOURCE_PINS[name]}
            for name, pin in source.items()
        },
        "native_roles": native,
        "notice_roles": notices,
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
    print("FLITZ_PUBLISHER_PYTHON_INERT_R1 " + raw.decode("ascii"))


if __name__ == "__main__":
    try:
        main()
    except Hold as error:
        print(
            "FLITZ_PUBLISHER_PYTHON_INERT_HOLD " + json_bytes({"phase": PHASE, "predicate": str(error)}).decode("ascii")
        )
        raise SystemExit(78) from None
    except (OSError, EOFError, ValueError, tarfile.TarError, urllib.error.URLError):
        # Raw paths, URL query, external source and exception bodies are private.
        print(
            "FLITZ_PUBLISHER_PYTHON_INERT_HOLD "
            + json_bytes({"phase": PHASE, "predicate": "stock-runtime-error"}).decode("ascii")
        )
        raise SystemExit(78) from None
