"""Exact R5 second child: known same-job TLS stock profile, six public metadata roles.

No wheel bytes, signature verification, provider token, install or scanner. Only
the separately owned first child may supply the exact current measured profile.
"""

import hashlib
import importlib.machinery
import importlib.util
import json
import os
import stat
import sys
import types

BASE = {
    "PATH": "/usr/bin:/bin",
    "HOME": "/nonexistent",
    "TMPDIR": "/nonexistent",
    "LANG": "C.UTF-8",
    "LC_ALL": "C.UTF-8",
}
SOURCE_PINS = {
    "authority.json": (3257, "899b8fec2701d308ff81b5061eab0e9a6240db0ca9641625a86ff7e82e7c5a8e"),
    "flitz_r5_tls_stock.py": (39821, "903aeedf741951a5e742d24c181d383a0af8dc24dd0361ed83d10a6f16458742"),
    "flitz_wheel_inert.py": (23462, "7bf0fdb90592fc6d48cb4a72cbb63af7e82e370c7025a954b988bc17bb382a3e"),
    "flitz_wheel_metadata.py": (6368, "38419fd02b9a06a401f86e7973d7e244b59b4333e251980779ceaea0befbd590"),
}
MAX_PROFILE = 128 * 1024
MAX_BUNDLE = 64 * 1024
MAX_RELEASE = 1024 * 1024
ROLES = ("wcmatch", "bracex", "clang-format")
OUTPUT_NAMES = frozenset(f"{name}.{leaf}.json" for name in ROLES for leaf in ("release", "provenance", "bundle"))
PHASE = "BOOT"
DENIED = False
STOCK = None
STAGE_FD = None
STOCK_MODULE = "flitz_r5_tls_stock_rejoin"
MODULE_LEAVES = {
    STOCK_MODULE: "flitz_r5_tls_stock.py",
    "flitz_wheel_inert": "flitz_wheel_inert.py",
    "flitz_wheel_metadata": "flitz_wheel_metadata.py",
}
ACTIVE_LOADER = None
AUDIT_PROBE = 0


class Hold(ValueError):
    pass


def need(ok):
    if ok is not True:
        raise Hold()


def wire(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def mark(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_uid, s.st_gid, s.st_size, s.st_mtime_ns, s.st_ctime_ns)


def read_exact(fd, length):
    need(os.lseek(fd, 0, os.SEEK_SET) == 0)
    chunks = []
    remaining = length
    while remaining:
        part = os.read(fd, min(65536, remaining))
        need(type(part) is bytes and 0 < len(part) <= remaining)
        chunks.append(part)
        remaining -= len(part)
    need(os.read(fd, 1) == b"")
    return b"".join(chunks)


def read_role(name, expected):
    need(name in SOURCE_PINS or name == "profile.json")
    before = os.stat(name, dir_fd=STAGE_FD, follow_symlinks=False)
    m = mark(before)
    need(
        stat.S_ISREG(before.st_mode)
        and before.st_nlink == 1
        and before.st_uid == os.geteuid()
        and stat.S_IMODE(before.st_mode) == 0o400
        and before.st_size == expected[0]
    )
    fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC, dir_fd=STAGE_FD)
    try:
        need(mark(os.fstat(fd)) == m)
        raw = read_exact(fd, expected[0])
        need(
            read_exact(fd, expected[0]) == raw
            and sha(raw) == expected[1]
            and mark(os.fstat(fd)) == m
            and mark(os.stat(name, dir_fd=STAGE_FD, follow_symlinks=False)) == m
        )
    finally:
        os.close(fd)
    need(mark(os.stat(name, dir_fd=STAGE_FD, follow_symlinks=False)) == m)
    return raw


def exact_json(raw):
    def pairs(items):
        result = {}
        for k, v in items:
            need(k not in result)
            result[k] = v
        return result

    obj = json.loads(
        raw.decode("ascii"), object_pairs_hook=pairs, parse_constant=lambda _: (_ for _ in ()).throw(Hold())
    )
    need(wire(obj) == raw)
    return obj


def profile_path(row, stock):
    need(type(row) is list and len(row) == 5)
    kind, rel, extent, digest, mode = row
    need(
        type(kind) is str
        and type(rel) is str
        and type(extent) is int
        and 0 <= extent <= stock["MAX_FILE"]
        and type(digest) is str
        and stock["re"].fullmatch(r"[0-9a-f]{64}", digest) is not None
        and type(mode) is int
        and 0 <= mode <= 0o777
    )
    if kind == "P":
        path = stock["PYTHON"]
    elif kind == "A":
        path = stock["LOCALE_ARCHIVE"]
    elif kind == "C":
        path = stock["TLS_CA"]
    else:
        roots = dict(stock["ROOTS"])
        need(kind in roots)
        path = roots[kind] + "/" + rel
    need(stock["role_path"](path, "FILE_MARK") == (kind, rel))
    return path


def verify_registry(stock, reference, registry, hooks, caches):
    need(all(sys.modules.get(name) is module for name, module in registry.items()))
    need(stock["identity_roster"]() == hooks and stock["cache_matches"](caches))
    mods, paths, absent = stock["module_rows"](registry)
    paths.add(stock["TLS_CA"])
    need(mods == reference["modules"])
    paths.update(stock["bounded_proc_maps"]())
    need(paths == {profile_path(row, stock) for row in reference["files"]})
    return paths, absent


def prejoin(profile, stock):
    stock["load_direct"]()
    tls = sys.modules["ssl"]
    context = tls.create_default_context(cafile=stock["TLS_CA"])
    need(context.check_hostname is True and context.verify_mode == tls.CERT_REQUIRED)
    del context
    stock["canonical"]([True, None, 1])
    stock["hashlib"].sha256(b"").hexdigest()
    stock["boundary_repeat"]()
    stock["fd_roster"]({0, 1, 2, STAGE_FD})
    registry = dict(sys.modules)
    hooks, caches = stock["identity_roster"](), stock["stock_cache"]()
    paths, absent = verify_registry(stock, profile, registry, hooks, caches)
    files = profile["files"]
    need(
        type(files) is list
        and 1 <= len(files) <= stock["MAX_FILES"]
        and len(paths) == len(files)
        and sum(row[0] == "P" for row in files) == 1
        and sum(row[0] == "C" for row in files) == 1
    )
    ordered_names = [profile_path(row, stock) for row in files]
    need(ordered_names == sorted(paths) and len(set(ordered_names)) == len(files))
    rows = dict(zip(ordered_names, files, strict=True))
    marks = {path: stock["file_mark"](path) for path in sorted(paths)}
    need(
        0 < sum(v[6] for v in marks.values()) <= stock["MAX_BYTES"]
        and len({v[:2] for v in marks.values()}) == len(marks)
    )
    ordered = [stock["PYTHON"]] + sorted(paths - {stock["PYTHON"]})
    stock["parents_repeat"]()
    for path in ordered:
        role = rows[path]
        need(marks[path][6] == role[2] and stat.S_IMODE(marks[path][2]) == role[4])
        need(stock["take"](path, marks[path]) == role[3])
    stock["repeat_held"]()
    stock["parents_repeat"]()
    return registry, hooks, caches, paths, absent


def make_audit(paths, registry, metadata_names):
    ip = registry["ipaddress"]
    socket = registry["socket"]

    def audit(event, args):
        global DENIED, AUDIT_PROBE
        try:
            if event == "flitz.r5.metadata.load_audit_probe":
                need(PHASE == "STOCK" and args == (1,) and AUDIT_PROBE == 0 and ACTIVE_LOADER is None)
                AUDIT_PROBE = 1
            elif event == "compile":
                owner = ACTIVE_LOADER
                need(
                    PHASE == "STOCK"
                    and type(owner) is HeldRoleLoader
                    and owner.fixed_name in metadata_names
                    and owner.preparing
                    and not owner.compile_seen
                    and owner.code is None
                    and type(args) is tuple
                    and len(args) == 2
                    and type(args[0]) is bytes
                    and args[0] == owner.raw
                    and args[1] == owner.leaf
                )
                owner.compile_seen = True
            elif event == "exec":
                owner = ACTIVE_LOADER
                need(
                    PHASE == "STOCK"
                    and type(owner) is HeldRoleLoader
                    and owner.fixed_name in metadata_names
                    and owner.compile_seen
                    and not owner.preparing
                    and not owner.exec_seen
                    and type(args) is tuple
                    and len(args) == 1
                    and args[0] is owner.code
                )
                owner.exec_seen = True
            elif event == "import":
                need(type(args) is tuple and len(args) >= 1 and args[0] in registry.keys() | metadata_names)
            elif event == "urllib.Request":
                need(
                    PHASE == "NETWORK"
                    and len(args) == 4
                    and type(args[0]) is str
                    and args[0] in metadata_names_by_url
                    and args[1] is None
                    and args[3] == "GET"
                )
                headers = args[2]
                need(
                    type(headers) is dict
                    and {str(k).lower(): v for k, v in headers.items()}
                    == {
                        "accept": metadata_names_by_url[args[0]],
                        "accept-encoding": "identity",
                        "user-agent": "Flitz-internal-supply-chain-metadata/1",
                    }
                )
            elif event == "socket.__new__":
                need(
                    PHASE == "NETWORK"
                    and len(args) == 4
                    and args[1] in (socket.AF_INET, socket.AF_INET6)
                    and int(args[2]) & 0xF == socket.SOCK_STREAM
                    and int(args[2]) & ~(0xF | getattr(socket, "SOCK_CLOEXEC", 0) | getattr(socket, "SOCK_NONBLOCK", 0))
                    == 0
                )
            elif event == "socket.getaddrinfo":
                need(PHASE == "NETWORK" and len(args) >= 2 and args[0] == "pypi.org" and args[1] == 443)
            elif event == "socket.connect":
                need(
                    PHASE == "NETWORK"
                    and len(args) == 2
                    and type(args[1]) is tuple
                    and len(args[1]) in (2, 4)
                    and type(args[1][0]) is str
                    and args[1][1] == 443
                    and ip.ip_address(args[1][0]).is_global
                )
            elif event == "http.client.connect":
                need(PHASE == "NETWORK" and len(args) == 3 and args[1] == "pypi.org" and args[2] == 443)
            elif event == "http.client.send":
                need(
                    PHASE == "NETWORK"
                    and len(args) == 2
                    and getattr(args[0], "host", None) == "pypi.org"
                    and getattr(args[0], "port", None) == 443
                )
            elif event.startswith(("socket.", "http.client.", "subprocess.", "ctypes.")) or event in (
                "os.system",
                "os.exec",
                "os.execve",
                "os.posix_spawn",
                "os.fork",
                "os.forkpty",
                "os.kill",
                "os.killpg",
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
                "sys.addaudithook",
                "code.__new__",
                "function.__new__",
                "marshal.load",
                "marshal.loads",
                "marshal.dumps",
            ):
                raise Hold()
            elif event == "open":
                need(len(args) == 3 and type(args[0]) is str and type(args[2]) is int)
                path, _mode, flags = args
                if PHASE == "OUTPUT" and path in OUTPUT_NAMES:
                    need(
                        flags & os.O_ACCMODE == os.O_RDWR
                        and flags & (os.O_CREAT | os.O_EXCL) == (os.O_CREAT | os.O_EXCL)
                        and not flags & (os.O_TRUNC | os.O_APPEND)
                    )
                else:
                    need(
                        flags & os.O_ACCMODE == os.O_RDONLY
                        and not flags & (os.O_CREAT | os.O_TRUNC | os.O_APPEND | os.O_EXCL)
                        and (
                            path in paths
                            or path in ("/proc/self/maps", "/proc/self/status")
                            or (PHASE == "REJOIN" and path in SOURCE_PINS.keys() | {"profile.json"})
                        )
                    )
        except BaseException:
            DENIED = True
            raise Hold() from None

    return audit


metadata_names_by_url = {}


class HeldRoleLoader(importlib.machinery.SourceFileLoader):
    """Three fixed first-party identities; no path search or source file reopen."""

    def __init__(self, name, raw):
        need(type(name) is str and name in MODULE_LEAVES)
        leaf = MODULE_LEAVES[name]
        need(type(raw) is bytes and 0 < len(raw) <= 65536 and (len(raw), sha(raw)) == SOURCE_PINS[leaf])
        super().__init__(name, leaf)
        self.fixed_name = name
        self.leaf = leaf
        self.raw = raw
        self.code = None
        self.module = None
        self.spec = None
        self.used = False
        self.preparing = False
        self.compile_seen = False
        self.exec_seen = False

    def get_filename(self, fullname):
        need(fullname == self.fixed_name and self.name == fullname and self.path == self.leaf)
        return self.leaf

    def is_package(self, fullname):
        self.get_filename(fullname)
        return False

    def get_data(self, path):
        raise Hold()

    def get_source(self, fullname):
        raise Hold()

    def path_stats(self, path):
        raise Hold()

    def set_data(self, path, data, *args, **kwargs):
        raise Hold()

    def get_code(self, fullname):
        need(
            ACTIVE_LOADER is self
            and not self.used
            and self.code is None
            and self.get_filename(fullname) == MODULE_LEAVES[fullname]
            and (len(self.raw), sha(self.raw)) == SOURCE_PINS[self.leaf]
        )
        self.used = True
        self.preparing = True
        try:
            self.code = compile(self.raw, self.leaf, "exec", dont_inherit=True, optimize=0)
        finally:
            self.preparing = False
        return self.code


def prepare_pinned(name, raw):
    need(type(name) is str and name in MODULE_LEAVES and name not in sys.modules)
    loader = HeldRoleLoader(name, raw)
    # A logical origin, not a local path advertised to the import search path.
    spec = importlib.machinery.ModuleSpec(name, loader, origin=loader.leaf, is_package=False)
    module = importlib.util.module_from_spec(spec)
    need(
        type(module) is types.ModuleType
        and module.__name__ == name
        and module.__spec__ is spec
        and module.__loader__ is loader
        and spec.name == name
        and spec.origin == loader.leaf
        and not spec.has_location
        and spec.submodule_search_locations is None
        and name not in sys.modules
    )
    loader.module = module
    loader.spec = spec
    return module, loader


def execute_pinned(module, loader):
    global ACTIVE_LOADER
    need(type(loader) is HeldRoleLoader and type(module) is types.ModuleType and ACTIVE_LOADER is None)
    name = loader.fixed_name
    spec = module.__spec__
    register = name != STOCK_MODULE
    need(
        name in MODULE_LEAVES
        and name not in sys.modules
        and type(spec) is importlib.machinery.ModuleSpec
        and loader.module is module
        and loader.spec is spec
        and spec.name == module.__name__ == name
        and spec.loader is module.__loader__ is loader
        and spec.origin == loader.get_filename(name) == MODULE_LEAVES[name]
        and not spec.has_location
        and spec.submodule_search_locations is None
        and not loader.used
        and (AUDIT_PROBE == 1 if register else AUDIT_PROBE == 0)
    )
    old_path, old_meta, old_hooks = tuple(sys.path), tuple(sys.meta_path), tuple(sys.path_hooks)
    if register:
        sys.modules[name] = module
    ACTIVE_LOADER = loader
    try:
        # Standard named-module semantics with this exact one-shot source loader.
        # Its inherited exec_module is dynamic execution: only the pinned code
        # object is allowed, and for leaf roles the installed audit hook joins it.
        loader.exec_module(module)
        need(
            loader.used
            and loader.code is not None
            and (
                loader.compile_seen and loader.exec_seen
                if register
                else not loader.compile_seen and not loader.exec_seen
            )
        )
    except BaseException:
        raise Hold() from None
    finally:
        ACTIVE_LOADER = None
    need(
        module.__name__ == name
        and module.__spec__ is spec is loader.spec
        and module is loader.module
        and module.__loader__ is loader
        and (sys.modules.get(name) is module if register else name not in sys.modules)
        and tuple(sys.path) == old_path
        and len(sys.meta_path) == len(old_meta)
        and all(a is b for a, b in zip(sys.meta_path, old_meta, strict=True))
        and len(sys.path_hooks) == len(old_hooks)
        and all(a is b for a, b in zip(sys.path_hooks, old_hooks, strict=True))
    )
    return module


def save(name, raw, cap):
    need(name in OUTPUT_NAMES and type(raw) is bytes and 0 < len(raw) <= cap)
    fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400, dir_fd=STAGE_FD)
    try:
        offset = 0
        while offset < len(raw):
            count = os.write(fd, raw[offset : offset + 65536])
            need(type(count) is int and 0 < count <= min(65536, len(raw) - offset))
            offset += count
        m = mark(os.fstat(fd))
        need(
            read_exact(fd, len(raw)) == raw
            and read_exact(fd, len(raw)) == raw
            and mark(os.fstat(fd)) == m
            and mark(os.stat(name, dir_fd=STAGE_FD, follow_symlinks=False)) == m
            and m[3] == 1
            and stat.S_IMODE(m[2]) == 0o400
        )
    finally:
        os.close(fd)
    need(mark(os.stat(name, dir_fd=STAGE_FD, follow_symlinks=False)) == m)
    return {"name": name, "bytes": len(raw), "sha256": sha(raw)}


def main():
    global PHASE, STOCK, STAGE_FD
    need(
        len(sys.argv) == 3
        and sys.argv[1].isdigit()
        and len(sys.argv[2]) == 64
        and dict(os.environ) == BASE
        and os.getcwd().startswith("/home/runner/work/_temp/flitz-r5-metadata-")
    )
    length = int(sys.argv[1])
    need(0 < length <= MAX_PROFILE)
    STAGE_FD = os.open(".", os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC)
    stage_mark = mark(os.fstat(STAGE_FD))
    need(stat.S_ISDIR(stage_mark[2]) and stat.S_IMODE(stage_mark[2]) == 0o700 and stage_mark[4] == os.geteuid())
    bodies = {name: read_role(name, expected) for name, expected in SOURCE_PINS.items()}
    profile_pin = (length, sys.argv[2])
    profile_raw = read_role("profile.json", profile_pin)
    profile = exact_json(profile_raw)
    need(type(profile) is dict and profile.keys() == {"files", "modules"})
    PHASE = "STOCK"
    stock_module, stock_loader = prepare_pinned(STOCK_MODULE, bodies["flitz_r5_tls_stock.py"])
    stock = vars(stock_module)
    STOCK = stock
    execute_pinned(stock_module, stock_loader)
    resource = stock["resource"]
    soft, hard = resource.getrlimit(resource.RLIMIT_NOFILE)
    need(soft >= 768 and (hard == resource.RLIM_INFINITY or hard >= 768))
    resource.setrlimit(resource.RLIMIT_NOFILE, (768, 768))
    registry, hooks, caches, paths, absent = prejoin(profile, stock)
    authorities = exact_json(bodies["authority.json"])
    need(type(authorities) is list and [row["name"] for row in authorities] == list(ROLES))
    names = {"flitz_wheel_inert", "flitz_wheel_metadata"}
    for row in authorities:
        metadata_names_by_url[row["release_url"]] = "application/json"
        metadata_names_by_url[row["provenance_url"]] = "application/vnd.pypi.integrity.v1+json"
    need(len(metadata_names_by_url) == 6)
    sys.addaudithook(make_audit(paths, registry, names))
    sys.audit("flitz.r5.metadata.load_audit_probe", 1)
    need(AUDIT_PROBE == 1 and not DENIED)
    inert, inert_loader = prepare_pinned("flitz_wheel_inert", bodies["flitz_wheel_inert.py"])
    execute_pinned(inert, inert_loader)
    transport, transport_loader = prepare_pinned("flitz_wheel_metadata", bodies["flitz_wheel_metadata.py"])
    execute_pinned(transport, transport_loader)
    need(set(sys.modules) == set(registry) | names and set(transport.FIXED_METADATA_URLS) == set(metadata_names_by_url))
    verify_registry(stock, profile, registry, hooks, caches)
    stock["repeat_held"]()
    stock["parents_repeat"]()
    need(not DENIED and not stock["UNKNOWN"] and not stock["DENIED"])
    PHASE = "NETWORK"
    results = transport.collect(transport.approved_opener(), authorities)
    PHASE = "REJOIN"
    need(not DENIED and set(sys.modules) == set(registry) | names)
    verify_registry(stock, profile, registry, hooks, caches)
    stock["repeat_held"]()
    stock["parents_repeat"]()
    need(
        all(read_role(n, SOURCE_PINS[n]) == body for n, body in bodies.items())
        and read_role("profile.json", profile_pin) == profile_raw
    )
    PHASE = "OUTPUT"
    receipts, rows = [], []
    need(len(results) == 3 and [x["name"] for x in results] == list(ROLES))
    for result in results:
        name = result["name"]
        for leaf, key, cap in (
            ("release", "release_raw", MAX_RELEASE),
            ("provenance", "provenance_raw", MAX_BUNDLE),
            ("bundle", "bundle_raw", MAX_BUNDLE),
        ):
            receipts.append(save(name + "." + leaf + ".json", result[key], cap))
        a, b = result["scalar"]["release"], result["scalar"]["publish"]
        rows.append(
            {
                "name": name,
                "wheel": a["filename"],
                "wheel_bytes": a["bytes"],
                "wheel_sha256": a["sha256"],
                "uploaded": a["uploaded"],
                "release_bytes": a["release_bytes"],
                "release_sha256": a["release_sha256"],
                "provenance_bytes": b["provenance_bytes"],
                "provenance_sha256": b["provenance_sha256"],
                "bundle_bytes": b["bundle_bytes"],
                "bundle_sha256": b["bundle_sha256"],
                "certificate_sha256": b["certificate_sha256"],
                "statement_sha256": b["statement_sha256"],
                "signature_sha256": b["signature_sha256"],
            }
        )
    PHASE = "REJOIN"
    verify_registry(stock, profile, registry, hooks, caches)
    stock["repeat_held"]()
    stock["parents_repeat"]()
    need(
        stock["retire"]()
        and not DENIED
        and not stock["UNKNOWN"]
        and not stock["DENIED"]
        and mark(os.fstat(STAGE_FD))[:6] == stage_mark[:6]
    )
    stock["fd_roster"]({0, 1, 2, STAGE_FD})
    os.close(STAGE_FD)
    STAGE_FD = None
    stock["fd_roster"]({0, 1, 2})
    receipt = {
        "state": "PUBLIC_METADATA_OBSERVED",
        "profile_sha256": profile_pin[1],
        "rows": rows,
        "files": receipts,
        "known_stock_and_stage_close": True,
        "network": "FIXED_SIX_PUBLIC_METADATA",
        "crypto_verified": False,
        "supplier_wheel": False,
        "installed": False,
        "activation": False,
    }
    print(wire(receipt).decode("ascii"), flush=True)
    return 0


if __name__ == "__main__":
    try:
        rc = main()
    except BaseException:
        rc = 78
        # A disputed stock or descriptor lifetime is never retried.
        if STOCK is not None:
            try:
                if STOCK.get("UNKNOWN") or not STOCK["retire"]():
                    rc = 79
            except BaseException:
                rc = 79
        if STAGE_FD is not None and rc != 79:
            try:
                os.close(STAGE_FD)
            except BaseException:
                rc = 79
        print("FLITZ_R5_METADATA_CHILD HOLD phase=" + PHASE + " successor=NO", flush=True)
    raise SystemExit(rc)
