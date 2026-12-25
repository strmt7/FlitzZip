"""Inert qualification of a separate immutable portable Astral CPython asset; no supplier execution."""

import ast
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
    "https://github.com/astral-sh/python-build-standalone/releases/download/20261215/"
    "cpython-3.14.11%2B20261215-x86_64-unknown-linux-gnu-install_only_stripped.tar.gz"
)
ASSET_SIZE = 32766168
ASSET_SHA = "af8720bd1e0d71d84f3da6cbf0d8ac93fc1bc381e868f173c880a3f134bd0b19"
PUBLISHER_COMMIT = "e71e6429170678ded6b7c5033cb9a71254df6260"
PUBLISHER_NOTICE_PROVENANCE_SHA = "4ed0a37faa3e8d00153dd806e827c0d5a1597a8186eb4a3e5662c3dc6da7a285"
PUBLISHER_SOURCE_NOTICE_PINS = {
    "LICENSE": [
        16725,
        "1f256ecad192880510e84ad60474eab7589218784b9a50bc7ceee34c2b91f1d5",
        "a612ad9813b006ce81d1ee438dd784da99a54007",
    ],
    "LICENSE.bdb.txt": [
        7293,
        "3bdff06e69991c94664f2ef5c5f8096f60b7dbec071756ea6cc26b445e06ec5b",
        "0601b45e01c6bda505d9d6697c77a28edf378722",
    ],
    "LICENSE.bzip2.txt": [
        1743,
        "1f38bbc7caacafd65169276d759c0d88c991b753b643ce35d0e45ea1971dd441",
        "a5c4cdbc3f5e894f765d903f3c5939d7aa009615",
    ],
    "LICENSE.cpython.txt": [
        36164,
        "86e61415828a8b5b06ec8d024e6f086ce155a8b85fd0c419c0ba4dc004e74fdd",
        "1007a80520a7ff53a8dd5d8847bd4c0a34d46442",
    ],
    "LICENSE.expat.txt": [
        1144,
        "122f2c27000472a201d337b9b31f7eb2b52d091b02857061a8880371612d9534",
        "ce9e5939291e45f9633f540efc6ae58a26c041ef",
    ],
    "LICENSE.fontconfig.txt": [
        8616,
        "51a51aa9823704fd90bccc616cdd17ebabb5b2b3e9cbde886ca02c7002288067",
        "cd5fca1a03b03a815bfb8c4e8ea40a022b38507d",
    ],
    "LICENSE.freetype.txt": [
        6743,
        "5a5ee54c5001bbad1cdc1a57cc3dd4c42199b2da09d39c7ee41fab002d02967f",
        "b9e8cbd66ffff526113350953f4a2f4252a92f49",
    ],
    "LICENSE.libX11.txt": [
        47018,
        "2daec087a88e7c9b8082557cdeebad5bbb8155a4137472f0b22e269cd99d0c1e",
        "b065516e4437c493f9cbf32cc7d15db60f68bc74",
    ],
    "LICENSE.libXau.txt": [
        1148,
        "56abe29bb1d9806a9e04fa9f80fed2c0f18027594df3f098148d814aef6bddfa",
        "64492ad8091f917787b14f12ba236e56de7addd2",
    ],
    "LICENSE.libXft.txt": [
        1105,
        "7cda22286b1379b9b73df695f72cbad36595e65b039a5fbc5c89b69ecc44438c",
        "e506314ae848bec9da14fd7cd461ba27ac1f6a53",
    ],
    "LICENSE.libXrender.txt": [
        2164,
        "bbe1db89c48816c48248796adac91defd8fbde1141b145f01511781ab87f29a1",
        "7316ea6cb7618512e9bf6fac5b0d592f352e1c6e",
    ],
    "LICENSE.libedit.txt": [
        1614,
        "29cea33c32bbc9785142386377915612a2fa786482c46843383384aded2e09b1",
        "52c8707dc590da3ef3b8a487475e4fe0b191f976",
    ],
    "LICENSE.libffi.txt": [
        1132,
        "deaf3a42effb551a5b140fa9afefed183a27f1341c6d1bf430d106a5e6931fc0",
        "acb2f7a07d7c5093f258ce7f6e8711fa63e68747",
    ],
    "LICENSE.liblzma.txt": [
        660,
        "9a4062de0a2c388a98cf35a35d348b62fa97c838a71c3c28ee1a2d7d0a565b02",
        "2d7885199716b722b52832f73fa75285459b08ae",
    ],
    "LICENSE.libuuid.txt": [
        1432,
        "122ee1f7e258f2c3c0e538a75c037684f420454bf3850ddc74ce750bbf5fe86b",
        "ec87a77f17f3f9415bd05ae1fb21c6009765f8b1",
    ],
    "LICENSE.libxcb.txt": [
        1337,
        "c5ffbfeaa501071ceeb97b7de2c0d703fdaa35de01c0fb6cbac1c28453a3e9fd",
        "54bfbe5b02074d0c276959c9140072ccba0dc670",
    ],
    "LICENSE.mpdecimal.txt": [
        1284,
        "669512af7219f58be03a398766d7c9da11a3b3df9d3f05cb74c5ceca25c8da3b",
        "c7688a928cd5292e5c2a729431fab7b30fd44a05",
    ],
    "LICENSE.ncurses.txt": [
        1447,
        "87a4c4442337b8968ef956031c406b74f9cb7149b7ba87311bdaba534816201c",
        "3a229753681327c4089d8fdaf9293658c7befe4a",
    ],
    "LICENSE.openssl-3.txt": [
        10175,
        "7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a",
        "49cc83d2ee29d13453188217f0e4edd70c7f842f",
    ],
    "LICENSE.sqlite.txt": [
        1481,
        "38bef3d28b24f145ea293bd3b6eb4b20396982abc8303128fb493986ea5bc719",
        "68b36ebd1990e92998ca64a30af0a726357ebdea",
    ],
    "LICENSE.tcl.txt": [
        2255,
        "c0a69a2bfd757361ec7e6143973b103c90409316b49e9c88db26ad6388e79f16",
        "d8049cd9e7ca055f7e584a76f88861a294b30c9c",
    ],
    "LICENSE.tix.txt": [
        2826,
        "3ac5cdd0bef6c43ce34c6a7ced452081d9e5a0bf94082b9f9147d23ec9e214f5",
        "5323a3fc39f6c196065fc49803b6777410b02c92",
    ],
    "LICENSE.zlib-ng.txt": [
        867,
        "6c9f0d975b41afaa34d22f55bb8986ce69e5cb7ad327cb2b28820cd425edf5ee",
        "e866d7ac18620a2229727e3a0512ab688176cbd8",
    ],
    "LICENSE.zlib.txt": [
        1002,
        "e32ff4e00d9d94930537635291da39e7e612703334bf6fde8c7f1686fe8a45a2",
        "b7a69d058e616651eae27b3f90c0b7fd36c099b2",
    ],
    "LICENSE.zstd.txt": [
        1549,
        "7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8",
        "75800288cc243f164b9d130f125e2ffae28f8e39",
    ],
}
PYTHON_SOURCE_SHA = "700b6544c39dab58dcde2d9358e77a3408995aa1bf9fa6eb51105432fe4e6335"
ORIGIN_NEEDED = "$ORIGIN/../lib/libpython3.14.so.1.0"
TAR_CAP = 1024 * MIB
MEMBER_CAP = 60000
MEMBER_DEPTH_CAP = 64
PUBLISHER_DIRECTORY_CONVENTION_SHA = "2611375215574fccc5c4d491a0b67b6b708fc4f2f0654533c3498c323111ab80"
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
    "python/lib/python3.14/LICENSE.txt": (13804, "b0e25a78cffb43f4d92de8b61ccfa1f1f98ecbc22330b54b5251e7b6ba010231"),
    "python/lib/python3.14/venv/__init__.py": (
        31340,
        "824e140dce22b333307a5631d863ea459f14f442618f77214b2cbd6df7d0eed4",
    ),
    "python/lib/python3.14/socket.py": (37792, "d0fd1130e427d7313a9f1ea0b7a6a7b4a1feceb7836ba33b3a70f999b778d476"),
    "python/lib/python3.14/subprocess.py": (90748, "7fa4af83422024a19e64a80937f6c8094244c3397372a495b348dfbe44a5dd72"),
    "python/lib/python3.14/platform.py": (49128, "240eba74565cd0dc4f99f182f7afc32bbea0593016ddb34165b529b5bcb6be0a"),
    "python/lib/python3.14/urllib/request.py": (
        80653,
        "7efdd7027c071f5b1b58c550435a5c8d336216cb1c45bce2d768c9b629c590a3",
    ),
    "python/lib/python3.14/urllib/parse.py": (
        46980,
        "484b633b81d024da52649c7ff775c81b338de9f60585c94e5adfe335a27d9509",
    ),
    "python/lib/python3.14/ssl.py": (53296, "dc44dc9a0b041790b2527e3613bc97e7f268ac369cef2e69ad563e7bda5ecf2a"),
    "python/lib/python3.14/ipaddress.py": (81394, "3a959dfacfcaec93d6df48a245a7249bbfbcba299a36a9223b8c75308582398b"),
    "python/lib/python3.14/http/client.py": (60379, "922e97c46c5aa11c8e740b04fa6067a70387e990515f2eede82f9ba4463b8efd"),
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
    # Positive suffix parents must be ordinary directories in the closed
    # roster. No path may traverse an alias then backtrack.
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
        need(name == "python" or name.startswith("python/"), "single portable archive prefix")
        need(len(PurePosixPath(name).parts) <= MEMBER_DEPTH_CAP, "bounded archive member depth")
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
    need(0 < len(rows) < MEMBER_CAP, "nonempty closed archive")
    # This exact publisher tag's pythonbuild/utils.py omits directory
    # headers, and src/release.rs only re-prefixes existing install rows.
    # Derive solely canonical ancestors of admitted explicit member names.
    # Alias targets are never an input to directory derivation.
    for name in tuple(rows):
        for parent in PurePosixPath(name).parents:
            time_check(deadline)
            ancestor = parent.as_posix()
            if ancestor == ".":
                continue
            if ancestor in rows:
                need(rows[ancestor][1]["kind"] == "directory", "conflicting archive ancestor")
            else:
                need(len(rows) + 1 < MEMBER_CAP, "bounded combined archive and derived roles")
                rows[ancestor] = (None, {"kind": "directory", "bytes": 0, "derived": True})
    need(rows["python"][1]["kind"] == "directory", "portable root directory")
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
            need(len(v) == len(set(v)) and all("/" not in a or a == ORIGIN_NEEDED for a in v))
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
                header = magic + stream.read(16)
                need(len(header) == 20 and header[:7] == b"\x7fELF\x02\x01\x01", "exact native ELF header")
                elf_type, machine = struct.unpack_from("<HH", header, 16)
                need(machine == 62 and elf_type in (1, 2, 3), "portable native machine and type")
                try:
                    meta = elf(stream, before.st_size)
                except ValueError:
                    meta = None
            need(stamp(os.fstat(stream.fileno())) == stamp(before), "stable native candidate")
        need(stamp(path.lstat()) == stamp(before), "stable native candidate path")
        if magic == b"\x7fELF":
            result.append(
                {
                    "name": name,
                    "bytes": row["bytes"],
                    "sha256": row["sha256"],
                    "elf_type": elf_type,
                    "machine": machine,
                    "metadata": meta,
                }
            )
    return result, notices


def origin_route(name, route, rows, *, file_role=False):
    """Only finite ORIGIN-relative paths inside the exact publisher tree."""
    need(type(route) is str and len(route) <= 256, "portable origin route shape")
    need(route == "$ORIGIN" or route.startswith("$ORIGIN/"), "no absolute or external runtime search")
    pieces = [] if route == "$ORIGIN" else route[len("$ORIGIN/") :].split("/")
    need(len(pieces) <= 8 and all(x and x != "." and "$" not in x for x in pieces), "bounded origin components")
    parent = list(PurePosixPath(name).parent.parts)
    for part in pieces:
        if part == "..":
            need(len(parent) > 1, "origin cannot escape portable tree")
            parent.pop()
        else:
            need(re.fullmatch(r"[A-Za-z0-9._+-]{1,128}", part) is not None, "portable origin component")
            parent.append(part)
    target = "/".join(parent)
    need(parent[0] == "python" and target in rows, "closed origin target")
    row = rows[target]
    if file_role:
        if row["kind"] in ("symlink", "hardlink"):
            target = row["resolved"]
            row = rows[target]
        need(row["kind"] == "file", "portable origin file target")
    else:
        need(row["kind"] == "directory", "portable origin directory target")
    return target


def portability(native, rows):
    routes = []
    unsupported = []
    for row in native:
        name = row["name"]
        meta = row["metadata"]
        if row["elf_type"] == 1:
            need(meta is None, "inert relocatable ELF")
            continue
        if meta is None:
            unsupported.append(name)
            continue
        need(row["elf_type"] == meta["elfType"] and row["machine"] == meta["machine"], "same native ELF classification")
        try:
            need(meta["interp"] in ([], ["/lib64/ld-linux-x86-64.so.2"]), "fixed nominal ELF interpreter")
            need(not (meta["rpath"] and meta["runpath"]), "one native search path kind")
            choices = []
            for value in meta["rpath"] + meta["runpath"]:
                parts = value.split(":")
                need(0 < len(parts) <= 8 and len(parts) == len(set(parts)), "bounded native search path")
                choices.extend(origin_route(name, route, rows) for route in parts)
            needed_internal = []
            for value in meta["needed"]:
                if "/" in value:
                    need(
                        name == "python/lib/libpython3.so" and value == ORIGIN_NEEDED,
                        "exact publisher ABI3 origin dependency",
                    )
                    needed_internal.append(origin_route(name, value, rows, file_role=True))
                else:
                    need(re.fullmatch(r"[A-Za-z0-9._+-]{1,255}", value) is not None, "finite external dependency name")
            routes.append({"name": name, "search": choices, "direct_internal": needed_internal})
        except Hold:
            unsupported.append(name)
    return {
        "state": "INERT_ORIGIN_ROUTES_OBSERVED" if not unsupported else "INERT_ROUTE_HOLD",
        "routes": routes,
        "unsupported_roles": unsupported,
        "native_dependency_closure": "UNASSESSED",
        "runtime": "UNASSESSED",
    }


def small_source(root, rows, name, deadline):
    need(
        name in rows and rows[name]["kind"] == "file" and rows[name]["bytes"] <= 2 * MIB,
        "small exact metadata source role",
    )
    path = root / name
    before = path.lstat()
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(
            stamp(os.fstat(stream.fileno())) == stamp(before)
            and stat.S_ISREG(before.st_mode)
            and before.st_uid == os.geteuid()
            and before.st_nlink == 1,
            "held metadata role",
        )
        raw = stream.read(rows[name]["bytes"] + 1)
        time_check(deadline)
        need(
            len(raw) == rows[name]["bytes"]
            and digest(raw) == rows[name]["sha256"]
            and stamp(os.fstat(stream.fileno())) == stamp(before),
            "exact bounded metadata body",
        )
    need(stamp(path.lstat()) == stamp(before), "stable metadata path")
    return raw.decode("utf-8", errors="strict")


def source_abi(root, rows, deadline):
    # This is static source metadata only, never import or execute the
    # publisher sysconfig program.
    names = [name for name in rows if re.fullmatch(r"python/lib/python3\.14/_sysconfigdata_[A-Za-z0-9_.-]+\.py", name)]
    need(len(names) == 1, "one publisher sysconfig metadata role")
    name = names[0]
    tree = ast.parse(small_source(root, rows, name, deadline))
    wanted = [
        node
        for node in tree.body
        if isinstance(node, ast.Assign)
        and len(node.targets) == 1
        and isinstance(node.targets[0], ast.Name)
        and node.targets[0].id == "build_time_vars"
    ]
    need(len(wanted) == 1 and isinstance(wanted[0].value, ast.Dict), "static build variable dictionary")
    fields = {}
    for key, value in zip(wanted[0].value.keys, wanted[0].value.values, strict=True):
        if isinstance(key, ast.Constant) and key.value in {"SOABI", "EXT_SUFFIX", "Py_GIL_DISABLED", "LDVERSION"}:
            need(key.value not in fields and isinstance(value, ast.Constant), "exact selected build variable")
            fields[key.value] = value.value
    gil = fields.get("Py_GIL_DISABLED", 0)
    need(
        fields.get("SOABI") == "cpython-314-x86_64-linux-gnu"
        and fields.get("EXT_SUFFIX") == ".cpython-314-x86_64-linux-gnu.so"
        and (gil is None or (type(gil) is int and gil == 0) or (type(gil) is str and gil == "0"))
        and fields.get("LDVERSION") in (None, "3.14"),
        "non-free-threaded CP314 static ABI",
    )
    header_name = "python/include/python3.14/patchlevel.h"
    header = small_source(root, rows, header_name, deadline)
    for macro, value in (
        ("PY_MAJOR_VERSION", "3"),
        ("PY_MINOR_VERSION", "14"),
        ("PY_MICRO_VERSION", "11"),
        ("PY_VERSION", '"3.14.11"'),
    ):
        need(
            len(re.findall(r"(?m)^\s*#\s*define\s+" + macro + r"\s+" + re.escape(value) + r"\s*$", header)) == 1,
            "exact CPython patchlevel source metadata",
        )
    config_name = "python/include/python3.14/pyconfig.h"
    config = small_source(root, rows, config_name, deadline)
    gil_macros = re.findall(r"(?m)^\s*#\s*define\s+Py_GIL_DISABLED\b([^\n]*)$", config)
    need(not gil_macros or len(gil_macros) == 1 and gil_macros[0].strip() == "0", "no free-threaded config macro")
    return {
        "state": "STATIC_CP314_GIL_ENABLED_METADATA",
        "fields": fields,
        "roles": {
            role: {"bytes": rows[role]["bytes"], "sha256": rows[role]["sha256"]}
            for role in (name, header_name, config_name)
        },
        "actual_interpreter_tags": "UNASSESSED",
    }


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
    for name, expected in SOURCE_PINS.items():
        row = selected.get(name)
        if row is None or row["kind"] != "file":
            source[name] = {"present": False, "matches": False}
        else:
            source[name] = {
                "present": True,
                "bytes": row["bytes"],
                "sha256": row["sha256"],
                "matches": (row["bytes"], row["sha256"]) == expected,
            }
    native, notices = native_rows(root, selected, deadline)
    try:
        abi = source_abi(root, selected, deadline)
    except Hold as error:
        abi = {"state": "STATIC_ABI_HOLD", "predicate": str(error)}
    except (OSError, UnicodeError, SyntaxError, RecursionError, ValueError):
        abi = {"state": "STATIC_ABI_HOLD", "predicate": "static metadata source shape"}
    portable = portability(native, selected)
    qualified = (
        abi["state"] == "STATIC_CP314_GIL_ENABLED_METADATA"
        and portable["state"] == "INERT_ORIGIN_ROUTES_OBSERVED"
        and all(value["matches"] for value in source.values())
    )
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
        "schema": "FLITZ_ASTRAL_PORTABLE_PYTHON_INERT_R1",
        "state": "OBSERVED_INERT_ONLY" if qualified else "OBSERVED_INERT_ONLY_WITH_PORTABILITY_HOLD",
        "publisher_commit": PUBLISHER_COMMIT,
        "publisher_source_notice_provenance_sha256": PUBLISHER_NOTICE_PROVENANCE_SHA,
        "publisher_source_notice_count": len(PUBLISHER_SOURCE_NOTICE_PINS),
        "publisher_source_notice_pins_sha256": digest(json_bytes(PUBLISHER_SOURCE_NOTICE_PINS)),
        "publisher_source_notice_scope": "SEPARATE_TAG_SOURCE_METADATA_NOT_ARCHIVE_NOTICES",
        "upstream_python_source_sha256": PYTHON_SOURCE_SHA,
        "publisher_directory_convention_source_sha256": PUBLISHER_DIRECTORY_CONVENTION_SHA,
        "archive_role_count": sum(not row.get("derived", False) for row in selected.values()),
        "derived_directory_count": sum(bool(row.get("derived", False)) for row in selected.values()),
        "derived_portable_root": selected["python"].get("derived", False),
        "portable": portable,
        "static_abi": abi,
        "asset_bytes": ASSET_SIZE,
        "asset_sha256": ASSET_SHA,
        "tar_bytes": size,
        "tar_sha256": tar_sha,
        "role_count": len(selected),
        "regular_bytes": total,
        "role_sha256": digest(json_bytes(selected)),
        "original_source_roles": source,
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
    print("FLITZ_ASTRAL_PORTABLE_PYTHON_INERT_R1 " + raw.decode("ascii"))
    if not qualified:
        raise SystemExit(78)


if __name__ == "__main__":
    try:
        main()
    except Hold as error:
        print(
            "FLITZ_ASTRAL_PORTABLE_PYTHON_INERT_HOLD "
            + json_bytes({"phase": PHASE, "predicate": str(error)}).decode("ascii")
        )
        raise SystemExit(78) from None
    except (OSError, EOFError, SyntaxError, RecursionError, ValueError, tarfile.TarError, urllib.error.URLError):
        # Raw paths, URL query, external source and exception bodies are private.
        print(
            "FLITZ_ASTRAL_PORTABLE_PYTHON_INERT_HOLD "
            + json_bytes({"phase": PHASE, "predicate": "stock-runtime-error"}).decode("ascii")
        )
        raise SystemExit(78) from None
