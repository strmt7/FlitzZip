"""Observe only the previously qualified pure wcmatch/bracex dependency behavior.

This explicit hosted companion runs after the exact private install closure.
No Semgrep import, engine, user repository scan, network, process or native
candidate activation. These bounded positive/negative controls exercise the
publisher's matching semantics and atomic translation, not a DoS benchmark.
"""

import hashlib
import json
import os
import re
import stat
import sys
from pathlib import Path, PurePosixPath

BASE = Path("/opt/hostedtoolcache/Python/3.14.11/x64")
SITE_REL = "lib/python3.14/site-packages/"
OWNERS = {"wcmatch", "bracex"}
PREFIXES = {"wcmatch", "wcmatch-13.0.2.dist-info", "bracex", "bracex-3.4.dist-info"}
PRIOR_BODY_DIGEST = "e8e70a2e4172d702b9531cfeb5deaf1f181e85a98b3366019e343ab1a8793312"


def need(ok):
    if not ok:
        raise ValueError("fixed pure dependency behavior gate")


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def unique(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out)
        out[key] = value
    return out


def read(path, cap):
    pre = path.lstat()

    def stamp(info):
        return (info.st_dev, info.st_ino, info.st_mode, info.st_nlink, info.st_size, info.st_mtime_ns, info.st_ctime_ns)

    need(
        path.resolve(strict=True) == path
        and stat.S_ISREG(pre.st_mode)
        and pre.st_nlink == 1
        and pre.st_uid == os.geteuid()
        and not pre.st_mode & 0o7022
        and 0 <= pre.st_size <= cap
    )
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(pre))
        raw = stream.read(pre.st_size + 1)
        need(stamp(os.fstat(stream.fileno())) == stamp(pre))
    need(stamp(path.lstat()) == stamp(pre) and len(raw) == pre.st_size)
    return raw, stamp(pre)


def package_roles(work, expected):
    raw, receipt_stamp = read(work / "private-installed-roles.json", 2 * 1024 * 1024)
    need(digest(raw) == expected)
    receipt = json.loads(raw, object_pairs_hook=unique)
    need(len(receipt) == 2901)
    site = work / "venv" / SITE_REL
    roles, bodies, stamps = {}, {}, {}
    for key, (owner, category, pin) in receipt.items():
        if owner not in OWNERS:
            continue
        need(key.startswith(SITE_REL))
        rel = key.removeprefix(SITE_REL)
        path = PurePosixPath(rel)
        need(
            path.parts
            and path.as_posix() == rel
            and not path.is_absolute()
            and ".." not in path.parts
            and path.parts[0] in PREFIXES
        )
        value, observed = read(site / rel, 1024 * 1024)
        need([len(value), digest(value), stat.S_IMODE(observed[2])] == pin and pin[2] == 0o600)
        roles[rel] = owner
        stamps[rel] = observed
        if category != "record":
            bodies[rel] = [owner, *pin[:2]]
    need(len(roles) == 27 and len(bodies) == 25 and digest(canonical(bodies)) == PRIOR_BODY_DIGEST)
    found = set()
    for prefix in PREFIXES:
        folder = site / prefix
        need(folder.resolve(strict=True) == folder and folder.is_dir())
        for path in folder.rglob("*"):
            need(not path.is_symlink() and path.resolve(strict=True) == path)
            if path.is_file():
                found.add(path.relative_to(site).as_posix())
            else:
                need(path.is_dir())
    need(found == set(roles))
    return site, roles, stamps, receipt_stamp


def probe(work, expected):
    need(
        sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and sys.version_info[:3] == (3, 14, 11)
        and sys.flags.isolated
        and sys.flags.dont_write_bytecode
        and sys.flags.no_site
        and not sys.flags.optimize
        and Path(sys.base_prefix) == BASE
        and os.environ.get("LD_LIBRARY_PATH") == str(BASE / "lib")
        and Path(sys.prefix) == work / "venv"
        and Path(sys.pycache_prefix) == work / "cache"
    )
    need(
        work.is_absolute()
        and work.resolve(strict=True) == work
        and work.name.startswith("flitz-semgrep-security3-qualification-")
        and not list((work / "cache").iterdir())
        and re.fullmatch(r"[a-f0-9]{64}", expected)
    )
    before = package_roles(work, expected)
    site, roles, _, _ = before
    roots = {p.name.split(".", 1)[0] for p in site.iterdir() if not p.name.endswith(".dist-info")}
    need(roots >= OWNERS and not OWNERS.intersection(sys.modules))
    denied = [0]

    def from_site(path):
        return isinstance(path, str) and Path(path).is_absolute() and Path(path).is_relative_to(site)

    def audit(event, args):
        if event == "import" and isinstance(args, tuple) and len(args) >= 2:
            name, path = args[:2]
            if (isinstance(name, str) and name.split(".", 1)[0] in roots - OWNERS) or (
                from_site(path) and Path(path).relative_to(site).as_posix() not in roles
            ):
                denied[0] += 1
                raise PermissionError("other candidate import denied")
        if event.startswith("socket.") or event in (
            "subprocess.Popen",
            "os.system",
            "os.exec",
            "os.spawn",
            "os.posix_spawn",
            "os.fork",
            "os.forkpty",
            "ctypes.dlopen",
        ):
            denied[0] += 1
            raise PermissionError("pure dependency operation denied")

    sys.addaudithook(audit)
    sys.path.append(str(site))
    import bracex
    import wcmatch
    from wcmatch import fnmatch, glob

    need(wcmatch.__version__ == "13.0.2" and bracex.__version__ == "3.4")
    simple = "*_*_*_*_*.csv"
    path_pattern = "**/src/**/test/**/*.py"
    need(fnmatch.fnmatch("alpha_beta_gamma_delta_epsilon.csv", simple))
    need(not fnmatch.fnmatch("alpha_beta_gamma_delta_epsilon.txt", simple))
    need(glob.globmatch("project/src/module/test/item.py", path_pattern, flags=glob.GLOBSTAR))
    need(not glob.globmatch("project/src/module/test/item.txt", path_pattern, flags=glob.GLOBSTAR))
    simple_regex, simple_exclude = fnmatch.translate(simple)
    path_regex, path_exclude = glob.translate(path_pattern, flags=glob.GLOBSTAR)
    need(
        len(simple_regex) == len(path_regex) == 1
        and not simple_exclude
        and not path_exclude
        and "(?>" in simple_regex[0]
        and "(?>" in path_regex[0]
    )
    need(bracex.expand("a{b,c}") == ["ab", "ac"])
    for name, module in tuple(sys.modules.items()):
        if module is None:
            continue
        origin = getattr(module.__dict__.get("__spec__"), "origin", None)
        file = module.__dict__.get("__file__")
        if from_site(origin) or from_site(file) or name.split(".", 1)[0] in roots:
            need(
                name.split(".", 1)[0] in OWNERS
                and from_site(origin)
                and origin == file
                and Path(origin).relative_to(site).as_posix() in roles
                and origin.endswith(".py")
            )
    need(denied[0] == 0 and package_roles(work, expected) == before and not list((work / "cache").iterdir()))
    result = {
        "wcmatch": "13.0.2",
        "bracex": "3.4",
        "controls": 7,
        "atomic_translation": "OBSERVED",
        "pure_package_roles": 27,
        "other_candidate_import": "NO",
        "network_process_handles": "DENIED",
        "scanner": "NO",
        "native_candidate_runtime": "UNASSESSED",
    }
    print("FLITZ_SECURITY3_PURE_DEPENDENCY " + canonical(result).decode("ascii").rstrip("\n"), flush=True)


if __name__ == "__main__":
    need(len(sys.argv) == 3)
    probe(Path(sys.argv[1]), sys.argv[2])
