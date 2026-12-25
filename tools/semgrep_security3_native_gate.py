"""Qualify the exact privately installed candidate's nominal and observed ELF dependencies.

No product scan or package distribution is authorized here. The stock loader
trace is an ordinary native operation, not a proof of runtime ABI compatibility.
The authored runtime suite runs only after this gate and repeats closure after.
"""

from __future__ import annotations

import hashlib
import os
import re
import stat
import struct
import sys
from pathlib import Path, PurePosixPath

MIB = 1024**2
SITE = "lib/python3.14/site-packages/"
CORE = "semgrep/bin/semgrep-core"
BUNDLE = "semgrep/bin/libs/"
STOCK = Path("/opt/hostedtoolcache/Python/3.14.11/x64")
SYSTEM = Path("/usr/lib/x86_64-linux-gnu")
LOADER = "ld-linux-x86-64.so.2"
INTERPRETER = "/lib64/" + LOADER
BUILD_RUNPATH = "/src/semgrep-pro/_build/default/OSS/libs/ocaml-tree-sitter-semgrep/core/tree-sitter-out/lib"
HOST_NAMES = frozenset(
    {
        LOADER,
        "libc.so.6",
        "libdl.so.2",
        "libexpat.so.1",
        "libgcc_s.so.1",
        "libm.so.6",
        "libpthread.so.0",
        "librt.so.1",
        "libstdc++.so.6",
        "libz.so.1",
        "libpython3.14.so.1.0",
    }
)
BASELINE = frozenset(
    {
        ".gitignore",
        "bin/Activate.ps1",
        "bin/activate",
        "bin/activate.csh",
        "bin/activate.fish",
        "bin/python",
        "bin/python3",
        "bin/python3.14",
        "bin/𝜋thon",
        "pyvenv.cfg",
    }
)
BASELINE_DIRECTORIES = frozenset({".", "bin", "include", "lib", "lib/python3.14", "lib/python3.14/site-packages"})
PYTHON_COPIES = ("bin/python", "bin/python3", "bin/python3.14", "bin/𝜋thon")
STOCK_VENV_SOURCE = (31340, "824e140dce22b333307a5631d863ea459f14f442618f77214b2cbd6df7d0eed4")
UNCHANGED_META = "922fee7e0e8d3ca0ac2d80473560598179f434562cd87f8d774c96f70c44092f"


def need(ok, predicate="fixed native gate HOLD"):
    if not ok:
        raise ValueError(predicate)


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


def controls():
    need(map_file([(0, 8, 2), (8, 20, 10)], 5, 12) == 7)
    need(map_file([(0, 8, 2)], 1, 7) == 3)
    bad = [
        ([(0, 8, 2), (9, 20, 11)], 5, 12),
        ([(0, 8, 2), (8, 20, 11)], 5, 12),
        ([(0, 8, 2), (6, 20, 8)], 5, 12),
        ([(0, 8, 2), (0, 8, 2)], 1, 1),
        ([(0, 8, 2)], 8, 1),
        ([(0, 8, 2)], 1, 0),
        ([(0, 8, 2)], 1, 64 * MIB + 1),
    ]
    for loads, start, size in bad:
        try:
            map_file(loads, start, size)
        except ValueError:
            pass
        else:
            raise ValueError("authored map negative HOLD")
    return 2 + len(bad)


def canonical_relative(value):
    need(type(value) is str and 0 < len(value) <= 4096)
    path = PurePosixPath(value)
    need(not path.is_absolute() and path.as_posix() == value and all(part not in {".", ".."} for part in path.parts))
    return path


STOCK_CHECKS = ("regular", "single-link", "bounded-extent", "no-special-bits", "no-group-other-write", "stock-owner")


def stock_mode_failures(info, euid):
    """Split the existing stock ELF admission without changing its acceptance."""
    checks = (
        stat.S_ISREG(info.st_mode),
        info.st_nlink == 1,
        0 < info.st_size <= 320 * MIB,
        not info.st_mode & 0o7000,
        not info.st_mode & 0o022,
        info.st_uid in {0, euid},
    )
    return [label for label, valid in zip(STOCK_CHECKS, checks, strict=True) if not valid]


def stock_python_preflight(actor):
    """Read only the exact existing stock original before any supplier acquisition."""
    path = (STOCK / "bin/python3.14").resolve(strict=True)
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    pre = path.lstat()
    euid = os.geteuid()
    failures = stock_mode_failures(pre, euid)
    need(0 <= pre.st_nlink <= 2**32 - 1 and 0 <= pre.st_size <= 2**63 - 1)
    raw = None
    executing_same = False
    stable = False
    try:
        # A regular bounded role is safe to observe read-only even when its
        # original permission or link-count predicate refuses execution.
        if stat.S_ISREG(pre.st_mode) and 0 < pre.st_size <= 320 * MIB:
            with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
                opened = os.fstat(stream.fileno())
                need(actor.stamp(opened) == actor.stamp(pre))
                digest = hashlib.sha256()
                count = 0
                while part := stream.read(MIB):
                    count += len(part)
                    need(count <= pre.st_size)
                    digest.update(part)
                after = os.fstat(stream.fileno())
            need(actor.stamp(pre) == actor.stamp(after) == actor.stamp(path.lstat()) and count == pre.st_size)
            raw = [count, digest.hexdigest()]
            stable = True
            executing = os.stat("/proc/self/exe")
            executing_same = (executing.st_dev, executing.st_ino) == (pre.st_dev, pre.st_ino)
    except (OSError, ValueError):
        pass
    return {
        "role": "STOCK_PYTHON_ORIGINAL",
        "regular": stat.S_ISREG(pre.st_mode),
        "mode": stat.S_IMODE(pre.st_mode),
        "links": pre.st_nlink,
        "extent": pre.st_size,
        "owner_class": "ROOT" if pre.st_uid == 0 else "RUNNER" if pre.st_uid == euid else "OTHER",
        "failed": failures,
        "raw": raw,
        "same_handle_stable": stable,
        "executing_inode_same": executing_same,
        "state": "ADMITTED" if not failures and stable and executing_same else "HOLD",
    }


def stable_elf(path, pin=None, *, protected=False, stock=False):
    """Same held bytes/dynamic metadata; stock provenance is provider-scoped."""
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    pre = path.lstat()
    need(stat.S_ISREG(pre.st_mode) and pre.st_nlink == 1 and 0 < pre.st_size <= 320 * MIB and not pre.st_mode & 0o7022)
    if protected:
        need(
            pre.st_uid == 0
            and not os.access(path, os.W_OK)
            and all(not os.access(parent, os.W_OK) for parent in path.parents)
        )
    elif stock:
        need(pre.st_uid in {0, os.geteuid()})
    else:
        need(pre.st_uid == os.geteuid())

    def stamp(row):
        return [
            row.st_dev,
            row.st_ino,
            row.st_mode,
            row.st_uid,
            row.st_gid,
            row.st_nlink,
            row.st_size,
            row.st_mtime_ns,
            row.st_ctime_ns,
        ]

    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(pre))
        h = hashlib.sha256()
        total = 0
        while block := stream.read(MIB):
            total += len(block)
            need(total <= pre.st_size)
            h.update(block)
        observed = [total, h.hexdigest(), stat.S_IMODE(pre.st_mode)]
        need(total == pre.st_size and (pin is None or pin == observed))
        metadata = elf(stream, total)
        need(stamp(os.fstat(stream.fileno())) == stamp(pre) == stamp(path.lstat()))
    return {"pin": observed, "stamp": stamp(pre), "elf": metadata}


def host_alias(path, parent, *, protected):
    """Fixed stock SONAME only; canonical target may have a versioned basename."""
    need(path.parent == parent and path.is_absolute() and os.path.lexists(path))
    canonical = path.resolve(strict=True)
    need(
        canonical.parent == parent
        and canonical.name.startswith(path.name)
        and (canonical.name == path.name or canonical.name[len(path.name)] == ".")
    )
    if protected:
        need(all(not os.access(q, os.W_OK) for q in (parent, *parent.parents)))
    info = path.lstat()
    need(
        info.st_uid in ({0} if protected else {0, os.geteuid()})
        and (stat.S_ISLNK(info.st_mode) or stat.S_ISREG(info.st_mode))
    )
    if path != canonical:
        need(stat.S_ISLNK(info.st_mode) and PurePosixPath(os.readlink(path)).name == canonical.name)
    return canonical, [info.st_dev, info.st_ino, info.st_mode, info.st_nlink, info.st_mtime_ns, info.st_ctime_ns]


def nominal(metadata, host):
    """Exact deterministic candidate/host route map; real loader checked separately."""
    core = metadata[CORE]
    need(
        core["interp"] == [INTERPRETER]
        and not core["rpath"]
        and not core["soname"]
        and core["runpath"] == [BUILD_RUNPATH + ":$ORIGIN/libs"]
    )
    need(not os.path.lexists(BUILD_RUNPATH))
    bundled = {}
    extensions = []
    for key, row in metadata.items():
        if key == CORE:
            continue
        if key.startswith(BUNDLE):
            name = Path(key).name
            need(
                key == BUNDLE + name
                and row["soname"] == [name]
                and row["runpath"] == ["$ORIGIN"]
                and not row["rpath"]
                and not row["interp"]
                and name not in bundled
            )
            bundled[name] = key
        else:
            need(key.endswith(".so") and not any(row[k] for k in ("soname", "rpath", "runpath", "interp")))
            extensions.append(key)
    need(len(bundled) == 26 and len(extensions) == 13)

    def closure(start, core_mode):
        pending = [start]
        seen = set()
        edges = []
        resolution = {}
        while pending:
            key = pending.pop()
            if key in seen:
                continue
            seen.add(key)
            row = host[key[5:]]["elf"] if key.startswith("host:") else metadata[key]
            for name in row["needed"]:
                if core_mode and name in bundled:
                    target = bundled[name]
                else:
                    need(name in host)
                    target = "host:" + name
                need(resolution.get(name, target) == target)
                resolution[name] = target
                edges.append((key, name, target))
                pending.append(target)
        need(len(seen) <= 64 and len(edges) <= 512 and len(resolution) <= 64)
        return resolution, len(edges)

    roots = {CORE: closure(CORE, True)}
    roots.update({name: closure(name, False) for name in extensions})
    roots["host:python"] = closure("host:python", False)
    return roots


def parse_loader(raw, expected, allowed_paths):
    """Strict glibc --list rows; accept no missing, duplicate or unadmitted target."""
    need(type(raw) is bytes and 0 < len(raw) <= 65536 and raw.endswith(b"\n"))
    seen = {}
    vdso = False
    for line in raw.decode("ascii", "strict").splitlines():
        # Addresses are observed but neither stored nor reported.
        if re.fullmatch(r"\s*linux-vdso\.so\.1\s+\(0x[0-9a-fA-F]+\)", line):
            need(not vdso)
            vdso = True
            continue
        match = re.fullmatch(r"\s*([A-Za-z0-9._+\-]+)\s+=>\s+(/[^\s]+)\s+\(0x[0-9a-fA-F]+\)", line)
        if match:
            name, path = match.groups()
        else:
            direct = re.fullmatch(r"\s*(/[^\s]+)\s+\(0x[0-9a-fA-F]+\)", line)
            need(direct is not None)
            path = direct.group(1)
            name = LOADER
            need(path in allowed_paths.get("host:" + LOADER, ()))
        need(name not in seen and name in expected)
        target = expected[name]
        need(path in allowed_paths[target])
        seen[name] = target
    need(vdso and seen == expected)
    return seen


def baseline_roles(files, installed):
    need(set(files) - set(installed) == BASELINE and set(installed) <= set(files), "baseline-roster")
    need(all(files[name] == row[2] for name, row in installed.items()), "baseline-payload")


class DirectoryHold(ValueError):
    def __init__(self, details):
        super().__init__("baseline-directories")
        self.details = details


def directory_roles(dirs, installed):
    expected = set(BASELINE_DIRECTORIES)
    for key in installed:
        expected.update(x.as_posix() for x in canonical_relative(key).parents)
    missing, extra = expected - dirs, dirs - expected
    if missing or extra:

        def names_sha(names):
            return hashlib.sha256(b"\x00".join(name.encode("utf-8") for name in sorted(names))).hexdigest()

        raise DirectoryHold(
            {
                "missing_count": len(missing),
                "extra_count": len(extra),
                "missing_baseline": sorted(missing & BASELINE_DIRECTORIES),
                "extra_stale_include": "include/python3.14" in extra,
                "missing_names_sha256": names_sha(missing),
                "extra_names_sha256": names_sha(extra),
            }
        )


def gate_snapshot(work, roles_sha, actor):
    """Current one-job input and installed bytes; not a prior CP313 substitution."""
    venv = work / "venv"
    installed, installed_pin = actor.document(work / "private-installed-roles.json")
    need(installed_pin[1] == roles_sha and len(installed) == 2901)
    files, dirs = actor.venv_walk(venv)
    need(sys.getfilesystemencoding() == "utf-8", "stock-venv-utf8")
    stock_venv = STOCK / "lib/python3.14/venv/__init__.py"
    source_stamp = actor.stamp(stock_venv.lstat())
    try:
        actor.read_fixed(stock_venv, *STOCK_VENV_SOURCE)
    except (OSError, ValueError):
        raise ValueError("stock-venv-source") from None
    need(actor.stamp(stock_venv.lstat()) == source_stamp, "stock-venv-source")
    baseline_roles(files, installed)
    directory_roles(dirs, installed)
    subjects, subjects_pin = actor.document(work / "candidates.json")
    need(subjects["schema"] == "flitz-semgrep-security3-target-candidates/1" and subjects["target"] == "linux")
    candidates = subjects["candidates"]
    need(
        len(candidates) == 67
        and actor.digest(actor.json_bytes([actor.projected_candidate(row) for _, row in sorted(candidates.items())]))
        == actor.PRIOR_CANDIDATES
    )
    need(actor.read_fixed(work / "selected.txt", 6815, actor.PRIOR_LOCK) == actor.lock_for_candidates(candidates))
    native = {}
    for owner, row in sorted(candidates.items()):
        for original, size, sha, magic in row["native_magic_rows"]:
            rel = actor.install_member_path(owner, original)
            role = SITE + rel
            need(
                magic == "ELF"
                and rel not in native
                and installed[role][:2] == [owner, "wheel-payload"]
                and installed[role][2][:2] == [size, sha]
            )
            native[rel] = stable_elf(venv / role, installed[role][2])
    need(len(native) == 40 and CORE in native)
    unchanged = {
        key: value["elf"] for key, value in native.items() if key.startswith("semgrep/bin/") or ".abi3." in key
    }
    need(len(unchanged) == 29 and actor.digest(actor.json_bytes(unchanged)) == UNCHANGED_META)
    # The stock venv executable must be the same copied CPython binary.
    stock_python = (STOCK / "bin/python3.14").resolve(strict=True)
    stock = stable_elf(stock_python, stock=True)
    for name in PYTHON_COPIES:
        need(files[name][:2] == stock["pin"][:2], "baseline-stock-copy")
    need(
        stock["elf"]["interp"] == [INTERPRETER]
        and not stock["elf"]["rpath"]
        and stock["elf"]["runpath"] in ([], ["$ORIGIN/../lib"])
    )
    # The image's root-owned loader and system library files are distinct
    # actual roles; do not infer their identity from earlier CP313.
    host = {"python": stock}
    paths = {key: venv / SITE / key for key in native}
    paths["host:python"] = venv / "bin/python"
    aliases = {}
    allowed_paths = {key: [str(path)] for key, path in paths.items()}
    need(SYSTEM.resolve(strict=True) == SYSTEM and not os.path.lexists("/etc/ld.so.preload"))
    cache = Path("/etc/ld.so.cache")
    cache_info = cache.lstat()
    need(
        cache.resolve(strict=True) == cache
        and stat.S_ISREG(cache_info.st_mode)
        and cache_info.st_uid == 0
        and cache_info.st_nlink == 1
        and not os.access(cache, os.W_OK)
        and 0 < cache_info.st_size <= MIB
    )
    cache_pin = [cache_info.st_size, cache_info.st_mtime_ns, cache_info.st_ctime_ns, cache_info.st_ino]
    with os.fdopen(os.open(cache, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        opened = os.fstat(stream.fileno())
        need(cache_pin == [opened.st_size, opened.st_mtime_ns, opened.st_ctime_ns, opened.st_ino])
        cache_body = stream.read(cache_info.st_size + 1)
        after = os.fstat(stream.fileno())
    cache_post = cache.lstat()
    need(
        len(cache_body) == cache_info.st_size
        and cache_pin == [after.st_size, after.st_mtime_ns, after.st_ctime_ns, after.st_ino]
        and cache_pin == [cache_post.st_size, cache_post.st_mtime_ns, cache_post.st_ctime_ns, cache_post.st_ino]
    )
    allowed_paths["host:python"] = [str(paths["host:python"])]
    need(
        STOCK.resolve(strict=True) == STOCK
        and (STOCK / "lib").resolve(strict=True) == STOCK / "lib"
        and all(p.stat().st_uid in {0, os.geteuid()} and not p.stat().st_mode & 0o022 for p in (STOCK, STOCK / "lib"))
    )
    for name in sorted(HOST_NAMES):
        choices = []
        for parent, protected in ((SYSTEM, True), (STOCK / "lib", False)):
            alias = parent / name
            if os.path.lexists(alias):
                canonical, alias_stamp = host_alias(alias, parent, protected=protected)
                # Stock toolcache may be runner-owned. It is admitted by
                # existing provider identity, not described as root-protected.
                row = stable_elf(canonical, protected=protected, stock=not protected)
                need(
                    row["elf"]["soname"] == [name]
                    and not row["elf"]["rpath"]
                    and (not row["elf"]["runpath"] or (not protected and row["elf"]["runpath"] == ["$ORIGIN"]))
                )
                aliases[str(alias)] = [str(canonical), alias_stamp]
                choices.append((canonical, row))
        if choices:
            # Distinct competing identities are not an assumed search order.
            need(len(choices) == 1)
            paths["host:" + name], host[name] = choices[0]
            key = "host:" + name
            allowed = {str(paths[key])}
            for alias, (canonical, _) in aliases.items():
                if canonical == str(paths[key]):
                    allowed.add(alias)
                    if Path(alias).parent == SYSTEM:
                        logical = Path("/lib/x86_64-linux-gnu") / name
                        need(logical.resolve(strict=True) == paths[key])
                        allowed.add(str(logical))
            allowed_paths[key] = sorted(allowed)
    loader = paths["host:" + LOADER]
    need(loader.parent == SYSTEM and Path(INTERPRETER).resolve(strict=True) == loader)
    allowed_paths["host:" + LOADER] = sorted(set(allowed_paths["host:" + LOADER]) | {INTERPRETER})
    routes = nominal({key: value["elf"] for key, value in native.items()}, host)
    # Replacements that preserve bytes still alter actual custody.
    identities = {}
    for key in sorted(set(files) | dirs | {"lib64"}):
        info = (venv / key).lstat()
        identities[key] = [
            info.st_dev,
            info.st_ino,
            info.st_mode,
            info.st_uid,
            info.st_nlink,
            info.st_size,
            info.st_mtime_ns,
            info.st_ctime_ns,
        ]
    return {
        "files": files,
        "dirs": sorted(dirs),
        "identities": identities,
        "installed": installed_pin,
        "subjects": subjects_pin,
        "native": native,
        "host": host,
        "aliases": aliases,
        "loader_cache": [cache_pin, hashlib.sha256(cache_body).hexdigest()],
        "stock_venv_source": [list(STOCK_VENV_SOURCE), list(source_stamp)],
        "paths": {key: str(path) for key, path in paths.items()},
        "allowed_paths": allowed_paths,
        "routes": routes,
    }


def runtime_gate(work, roles_sha, actor, mode):
    """Pre trace or inert post comparison; never start an unqualified scan."""
    need(mode in {"pre", "post"} and work.resolve(strict=True) == work)
    need(re.fullmatch(r"[a-f0-9]{64}", roles_sha) is not None)
    state = gate_snapshot(work, roles_sha, actor)
    paths = {key: Path(value) for key, value in state["paths"].items()}
    loader = paths["host:" + LOADER]
    state_raw = actor.json_bytes(state)
    need(len(state_raw) <= 16 * MIB)
    state_path = work / "native-preflight-state.json"
    if mode == "post":
        prior, _ = actor.document(state_path)
        need(actor.json_bytes(prior) == state_raw)
        return {
            "stage": "POST",
            "candidate_roles": len(state["native"]),
            "installed_roles": len(state["files"]),
            "state_sha256": actor.digest(state_raw),
            "scope": "NO_PRODUCT_SCAN_NO_PRODUCTION_NO_DISTRIBUTION",
        }
    controls()
    env = actor.prepare_env(work)
    trace = []
    for index, (root, (expected, edges)) in enumerate(sorted(state["routes"].items())):
        raw, receipt = actor.run_bounded(
            [str(loader), "--list", str(paths[root])], work, env, "native-loader-" + str(index), timeout=30, cap=65536
        )
        seen = parse_loader(raw, expected, state["allowed_paths"])
        trace.append(
            {
                "ordinal": index,
                "resolved": len(seen),
                "nominal_edges": edges,
                "selection_sha256": actor.digest(actor.json_bytes(seen)),
                "command": receipt,
            }
        )
    need(len(trace) == 15 and gate_snapshot(work, roles_sha, actor) == state)
    actor.write_exclusive(state_path, state_raw)
    return {
        "stage": "PRE",
        "candidate_roles": len(state["native"]),
        "installed_roles": len(state["files"]),
        "unchanged_elf_metadata": 29,
        "changed_abi_elf_metadata": 11,
        "loader_roots": len(trace),
        "resolved_edges": sum(row["resolved"] for row in trace),
        "loader_receipts_sha256": actor.digest(actor.json_bytes(trace)),
        "state_sha256": actor.digest(state_raw),
        "scope": "NATIVE_LOADER_TRACE_NOT_ABI_OR_PRODUCT_SCAN",
    }


def main():
    need(
        (len(sys.argv) == 4 or sys.argv[1:] == ["--stock-preflight"])
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and sys.version_info[:3] == (3, 14, 11)
        and Path(sys.base_prefix) == STOCK
    )
    # Authored, already exact source is the only explicit module path here.
    root = Path(__file__).resolve(strict=True).parents[1]
    need(root.name == "source" and root.parent.name.startswith("flitz-semgrep-security3-source-"))
    sys.path.insert(0, str(root))
    from tools import semgrep_security3_qualification as actor

    if sys.argv[1:] == ["--stock-preflight"]:
        row = stock_python_preflight(actor)
        print("FLITZ_SECURITY3_STOCK_PREFLIGHT " + actor.json_bytes(row).decode("ascii").rstrip("\n"), flush=True)
        return 0 if row["state"] == "ADMITTED" else 78

    mode, raw_work, roles_sha = sys.argv[1:]
    need(mode in {"pre", "post"} and re.fullmatch(r"[a-f0-9]{64}", roles_sha) is not None)
    work = Path(raw_work)
    try:
        row = runtime_gate(work, roles_sha, actor, mode)
    except (OSError, ValueError, UnicodeError, KeyError, TypeError, IndexError, struct.error) as error:
        # Fixed source frames and counts, never arbitrary exception text or paths.
        own = {
            "need",
            "map_file",
            "elf",
            "take",
            "single",
            "string",
            "tx",
            "controls",
            "canonical_relative",
            "stable_elf",
            "host_alias",
            "nominal",
            "closure",
            "parse_loader",
            "baseline_roles",
            "directory_roles",
            "gate_snapshot",
            "runtime_gate",
            "main",
        }
        supplier = {
            "require",
            "document",
            "read_fixed",
            "venv_walk",
            "stable_regular",
            "closure_need",
            "run_bounded",
            "install_member_path",
            "projected_candidate",
        }
        paths = {
            str(Path(__file__).resolve()): ("native_gate", own),
            str(Path(actor.__file__).resolve()): ("qualification", supplier),
        }
        frames = []
        unknown = 0
        frame = error.__traceback__
        while frame is not None:
            code = frame.tb_frame.f_code
            role = paths.get(code.co_filename)
            if role and code.co_name in role[1] and len(frames) < 16:
                frames.append([role[0], code.co_name, frame.tb_lineno])
            else:
                unknown += 1
            frame = frame.tb_next
        # A previous direct-child receipt, if present, is a genuine bounded
        # observation; absent means unknown/not reached, never a fabricated exit.
        observations = []
        for ordinal in range(15):
            receipt_path = work / ("native-loader-" + str(ordinal) + ".receipt.json")
            if not receipt_path.exists():
                break
            try:
                receipt, _ = actor.document(receipt_path, 65536)
                need(type(receipt["rc"]) is int and -255 <= receipt["rc"] <= 255)
                need(receipt["directExit"] == "OBSERVED" and receipt["descendants"] == "GROUP_ABSENT")
                observations.append([ordinal, receipt["rc"], receipt["stdout"], receipt["stderr"]])
            except (OSError, ValueError, KeyError, TypeError):
                break
        predicates = {
            "stock-venv-utf8",
            "stock-venv-source",
            "baseline-roster",
            "baseline-payload",
            "baseline-stock-copy",
            "baseline-directories",
        }
        row = {
            "stage": mode,
            "predicate": str(error) if str(error) in predicates else "other",
            "frames": frames,
            "unknown_frames": unknown,
            "observed_loader_receipts": observations,
            "runtime": "NOT_STARTED_BY_GATE",
        }
        if isinstance(error, DirectoryHold):
            row["directory_diff"] = error.details
        print("FLITZ_SECURITY3_NATIVE_GATE_HOLD " + actor.json_bytes(row).decode("ascii").rstrip("\n"), flush=True)
        return 78
    print("FLITZ_SECURITY3_NATIVE_GATE " + actor.json_bytes(row).decode("ascii").rstrip("\n"), flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
