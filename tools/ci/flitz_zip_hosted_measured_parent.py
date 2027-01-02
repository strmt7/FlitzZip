"""Exact same-event ZIP supplemental CPython 3.14.4 measured parent.

Never imports ordinary target/test source in this owner. Only a fresh
tokenless child can execute the one reviewed whole ordinary script.
No SQLite artifacts, arbitrary test selection, kernel-sandbox claims,
source relabels, provider upload, or cross-runtime arithmetic here.
"""

import __future__

import ast
import base64
import contextlib
import csv
import datetime
import hashlib
import importlib
import importlib.machinery
import importlib.util
import io
import json
import os
import pathlib
import re
import resource
import signal
import ssl
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import time
import types
import urllib.parse
import urllib.request
import zipfile
import zlib
from pathlib import Path

ACTORS = {
    "flitz_python_coverage_projection.py": [
        9372,
        "c2e20d9bef89818d633c6e0a69213d5446b461827017a38b0ee4bbf5132de4fe",
        "62336bf928c3e5e5b8220a3e202326ccca5db73f",
        "5d142aca62f39484494522d0ff0015aeeda34e3ed31f2a89a3e3c6e2e472d39a",
    ],
    "flitz_python_hosted_normalized_union.py": [
        29487,
        "bf08fab1faa19681f903265ad08d0abe86a2b437eff2b01860a76494c06f6719",
        "7c6d6383a25e8c409deebcee206c6ace56773d25",
        "fda5a6bc4aa21d4e38292f64f43d9f6682e72c2b2ffd1945a6a94caa6482e052",
    ],
    "flitz_python_measured_existing.py": [
        37954,
        "b8939c74785b05d9cefc838b00537abb51985f1476a37acbfa5ec351a58520b6",
        "830bfa4d6f46011e7f7a0274134d5dfa4f2afd54",
        "7e5a151d4a44a5f0d55d68fd86e543747cd5e746045ba988dc3b8136852cb027",
    ],
    "flitz_python_static_analyzer.py": [
        38715,
        "b5d49369e2137e5daf202cfec6a6083d720585be2e1f52289b99f148e1dfdaac",
        "45ed62255fa115c755fc1a6667068d528bc1d816",
        "8670a4b7ba3a3f426bfa522e51d93f9dcf259aed85e3f27cf45b5426556ee07f",
    ],
    "flitz_python_unittest_ledger.py": [
        13320,
        "c7ce72adcfe82686fb447c20ff9f3871f749572fd685597528ff33f46b99fc47",
        "2c9aedb87f38f0235dc44943b599821b304c20f0",
        "dc7c79560a572a543fd3f4a3b12d661cc5ca452deb48787130d066c734be1139",
    ],
    "flitz_zip_hosted_measured_authority.py": [
        26660,
        "2e963e0b9d889d925c9b66839a338f136acfb9115eab59bbba921e5e0eb2d912",
        "ca3e1eae22c3d171f1fc043d798d95b32666afb8",
        "d71490cb025a867b423fc25c4af9ac0c54a5460ec47d2e736a1cb77919b7e4e9",
    ],
    "flitz_zip_hosted_measured_child_entry.py": [
        29674,
        "1b471a5846cb0be102e17adf593239b905ed517ff651005ccebf9ffbffb37287",
        "2257e8dcd6928b131a43f7d0bd238a40790e9cb3",
        "35052c72dd9cfc2506db1a34a724e08778354b323a1fbaed463c707121d9ba26",
    ],
    "flitz_zip_hosted_measured_runtime.py": [
        10568,
        "66cafdce9ad56b43b9e2772ff808eb36395ef6bcc73f29de8c34c0d61111e19d",
        "89ac503b599aa0851162cab0451ec269e520fba2",
        "d0d9cbb206352a69ea750cc0ffee446332a9dee97534aad520525359685db652",
    ],
}
STATIC_HELPERS = {
    "flitz_python_static_coverage.py": [
        58355,
        "0cf4d3a169d8e8af262e539a0d52fd48ef5ace3247cf15639625ccb17e86a36c",
        "a13385ccf9c8003c1327f42ecc23b7c6cc29bbd9",
        "de274b8dd7eb50a9a90588a7ae10900ad560289c9af5451ee65a807f6532210f",
    ],
    "flitz_python_static_wheel.py": [
        61049,
        "2bb8f48f2e0c2e0f88db954f1ba8effe9c3d4be3232bb1791453e9210c4b029d",
        "0bd1cc1134092793da3fcc47928d75fb5f5528f9",
        "a3608af335a9c2f1ac00b95498eb2901f0d105956fc2fa28f1ed9fbec26b849b",
    ],
}
ROUTE_REVIEW = "tools/ci/flitz_zip_hosted_measured_routes.json"
ROUTE_REVIEW_PIN = [
    81812,
    "e5485cc328bdb812e8ed112137a8f6c212b9b2a96b44eaeb4c882b001a321869",
    "914e124a31f8868ac722fe07d2a25c4d6a9da10e",
    "f55fbdc487f9c096654682a2c9fa3eaf564640b460eadb67a454334bee4ebc06",
]
STATIC_FILES = ("authority.json", "baseline.json", "coverage.lcov", "coverage.receipt.json")
MAX = 16 * 1024 * 1024
MUTATED = False
PHASE = "EVENT"
DIAG_GATE = "NONE"
CHILD_ROUTE_LABELS = ("neutral", "zip-2d82449c5f3318d7fae4", "ci-coverage-validate-whole15")
POSTCHILD_GATES = frozenset(
    (
        "NONE",
        "PRE_CHILD_REJOIN",
        "CAPTURE_BIRTH",
        "PROGRESS_BIRTH",
        "CHILD_LAUNCH",
        "CHILD_PROGRESS",
        "CHILD_TERMINAL",
        "GROUP_CLOSE",
        "PIPE_CLOSE",
        "CAPTURE_CLOSE",
        "SOURCE_REJOIN",
        "CAPACITY_AFTER",
        "CHILD_KNOWN_HOLD",
        "RESULT_ROSTER",
        "RESULT_HELD",
        "RESULT_MARKER",
        "CHILD_ACCEPTED",
        "ROUTE_RESULT_PARSE",
        "ROUTE_RESULT_SCHEMA",
        "ROUTE_BASELINE_MEMORY",
        "ROUTE_SLOT",
        "ROUTE_LEDGER_COUNTS",
        "ROUTE_LEDGER_CASES",
        "ROUTE_LEDGER_AUX",
        "ROUTE_IMPORTS",
        "ROUTE_ROWS",
        "ROUTE_PROCESS",
        "ROUTE_COMPACT",
        "ROUTE_ACCEPTED",
        "NEUTRAL_STAGE",
        "NEUTRAL_RESULT",
        "ROUTE_STAGE",
    )
)
HERE = Path(__file__).resolve().parent
PROGRESS_LABELS = {
    "A": "CONTEXT",
    "B": "ACTORS",
    "C": "EFFECT_AND_WHEEL",
    "D": "MEMORY_READY",
    "E": "STATIC_ANALYSIS",
    "F": "STATIC_RETIRED",
    "G": "TRACE_ENTRY",
    "H": "SCRIPT_RUNNING",
    "I": "TRACE_RETIRED",
    "J": "REPORTER",
    "K": "MEMORY_RETIRED",
    "L": "RESULT_READY",
    "M": "RESULT_PUBLISHED",
    "N": "POST_MEMORY_SOURCE_BEGIN",
    "O": "POST_MEMORY_SOURCE_CLOSED",
    "P": "RUNTIME_RESULT_SELECTED",
    "Q": "CHILD_RESULT_SERIALIZED",
    "R": "CHILD_EFFECTS_CLOSED",
    "S": "CHILD_INPUTS_REJOINED",
}
PROGRESS_SEQUENCES = {"neutral": "ABCDEFGHIJKLM", "route": "ABCDEFGKNOPQRSLM"}


def need(ok):
    if ok is not True:
        raise ValueError("fixed-RAM-measured-parent-authority")


def wire(d):
    return (json.dumps(d, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode()


def pin(b):
    h = b"blob " + str(len(b)).encode() + b"\0" + b
    return [
        len(b),
        hashlib.sha256(b).hexdigest(),
        hashlib.sha1(h, usedforsecurity=False).hexdigest(),
        hashlib.sha256(h).hexdigest(),
    ]


def parse(b):
    d = json.loads(b)
    need(wire(d) == b)
    return d


def stamp(st):
    return [
        st.st_dev,
        st.st_ino,
        st.st_mode,
        st.st_uid,
        st.st_gid,
        st.st_nlink,
        st.st_size,
        st.st_ctime_ns,
        st.st_mtime_ns,
    ]


def owned(path, want=None, cap=MAX, mode=None, expected=None):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    s = path.lstat()
    m = stamp(s)
    if expected is not None:
        need(type(expected) is list and m == expected)
    need(
        stat.S_ISREG(s.st_mode)
        and s.st_nlink == 1
        and s.st_uid == os.geteuid()
        and 0 < s.st_size <= cap
        and (mode is None or stat.S_IMODE(s.st_mode) == mode)
    )
    if want is not None:
        need(type(want) is list and len(want) == 4 and type(want[0]) is int and s.st_size == want[0])
    fd = os.open(path, os.O_NOFOLLOW | os.O_NONBLOCK | os.O_RDONLY | os.O_CLOEXEC)
    try:
        need(stamp(os.fstat(fd)) == m == stamp(path.lstat()))
        b = os.pread(fd, m[6] + 1, 0)
        need(
            len(b) == m[6]
            and os.pread(fd, m[6] + 1, 0) == b
            and not os.pread(fd, 1, m[6])
            and stamp(os.fstat(fd)) == m == stamp(path.lstat())
        )
    finally:
        os.close(fd)
    need(stamp(path.lstat()) == m and (want is None or pin(b) == want))
    return b, {"path": str(path), "mark": m, "pin4": pin(b)}


def identity_env():
    e = dict(os.environ)
    need(
        sys.executable == "/usr/bin/python3.14"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.platform == "linux"
        and sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1
        and sys.flags.optimize == 0
        and len(sys.argv) == 1
    )
    need(
        e.get("CI") == e.get("GITHUB_ACTIONS") == "true"
        and e.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and e.get("RUNNER_OS") == "Linux"
        and e.get("RUNNER_ARCH") == "X64"
        and e.get("ImageOS") == "ubuntu26"
        and e.get("ImageVersion") == "20261220.41.1"
        and e.get("GITHUB_JOB") == "python-measured-cp314"
    )
    need(
        e.get("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
        and e.get("GITHUB_REPOSITORY_ID") == "1269047288"
        and e.get("GITHUB_REPOSITORY_OWNER_ID") == "28989754"
        and e.get("GITHUB_ACTOR") == e.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and e.get("GITHUB_EVENT_NAME") == "push"
        and e.get("GITHUB_REF") == "refs/heads/main"
        and e.get("GITHUB_RUN_ATTEMPT") == "1"
    )
    need(
        not any(
            k.startswith(("COVERAGE_", "ACTIONS_ID_TOKEN_REQUEST_"))
            or k in ("GITHUB_TOKEN", "GH_TOKEN", "CODECOV_TOKEN")
            for k in e
        )
    )
    head = e.get("GITHUB_SHA", "")
    run = e.get("GITHUB_RUN_ID", "")
    need(
        re.fullmatch(r"[a-f0-9]{40}", head) is not None
        and head != "0" * 40
        and e.get("GITHUB_WORKFLOW_SHA") == head
        and re.fullmatch(r"[1-9][0-9]{0,18}", run) is not None
    )
    root = Path(e["GITHUB_WORKSPACE"])
    tmp = Path(e["RUNNER_TEMP"])
    need(
        root.is_absolute()
        and root.resolve(strict=True) == root == Path.cwd()
        and tmp.is_absolute()
        and tmp.resolve(strict=True) == tmp
        and root not in tmp.parents
        and tmp not in root.parents
        and root / "tools/ci" == HERE
    )
    ep = Path(e["GITHUB_EVENT_PATH"])
    raw, evref = owned(ep, cap=1024 * 1024)
    event = json.loads(raw)
    parent = event["before"]
    need(type(parent) is str and re.fullmatch(r"[a-f0-9]{40}", parent) is not None and parent not in (head, "0" * 40))
    need(
        event["after"] == head
        and event["ref"] == "refs/heads/main"
        and event["forced"] is False
        and event["repository"]["private"] is False
        and event["repository"]["full_name"] == "strmt7/FlitzZip"
        and type(event["repository"]["id"]) is int
        and event["repository"]["id"] == 1269047288
        and type(event["repository"]["owner"]["id"]) is int
        and event["repository"]["owner"]["id"] == 28989754
        and event["sender"]["login"] == "strmt7"
        and type(event["sender"]["id"]) is int
        and event["sender"]["id"] == 28989754
    )
    return (
        {"repo": "FlitzZip", "repository_id": "1269047288", "head": head, "run_id": run, "run_attempt": "1"},
        root,
        tmp,
        parent,
        raw,
        evref,
    )


def bootstrap_modules(importer, registry, here):
    # The previously imported pair did not load projection.  Admit each
    # exact module explicitly, and prove that the name actually registered
    # by the interpreter is the very module returned at the approved path.
    names = (
        "flitz_python_coverage_projection",
        "flitz_python_hosted_normalized_union",
        "flitz_zip_hosted_measured_authority",
    )
    loaded = tuple(importer(name) for name in names)
    need(
        all(
            type(m) is types.ModuleType
            and m.__name__ == name
            and getattr(m, "__file__", None) == str(here / (name + ".py"))
            and registry.get(name) is m
            for name, m in zip(names, loaded, strict=True)
        )
    )
    return loaded


def bootstrap_import_controls():
    # Entirely invented modules and paths; no filesystem or import effects.
    names = (
        "flitz_python_coverage_projection",
        "flitz_python_hosted_normalized_union",
        "flitz_zip_hosted_measured_authority",
    )
    here = Path("/invented/roles")

    def trial(fault):
        registry = {}
        calls = []

        def fake(name):
            calls.append(name)
            m = types.ModuleType(name)
            m.__file__ = str(here / (name + ".py"))
            if name == names[0] and fault == "name":
                m.__name__ = "foreign_projection"
            if name == names[0] and fault == "path":
                m.__file__ = "/invented/elsewhere/" + name + ".py"
            if not (name == names[0] and fault == "absent"):
                registry[name] = types.ModuleType(name) if name == names[0] and fault == "identity" else m
            return m

        try:
            result = bootstrap_modules(fake, registry, here)
        except ValueError:
            need(fault != "none" and tuple(calls) == names)
            return False
        need(fault == "none" and tuple(calls) == names and all(result[i] is registry[n] for i, n in enumerate(names)))
        return True

    need(trial("none") and all(not trial(fault) for fault in ("absent", "identity", "path", "name")))
    return 5


# The exact preheld parent bootstrap family. No arbitrary module name or
# interpreter path search is admitted by this source-backed loader.
FIXED_BOOTSTRAP = (
    "flitz_python_static_analyzer",
    "flitz_python_static_wheel",
    "flitz_python_static_coverage",
    "flitz_python_coverage_projection",
    "flitz_python_hosted_normalized_union",
    "flitz_zip_hosted_measured_authority",
)


def bootstrap_directories():
    # Trusted same-job namespace; root-first lexical ancestry, no hostile
    # concurrent namespace or kernel sandbox claim.
    result = []
    for p in (*reversed(HERE.parents), HERE):
        st = p.lstat()
        need(stat.S_ISDIR(st.st_mode))
        result.append((p, (st.st_dev, st.st_ino, st.st_mode, st.st_uid, st.st_gid)))
    return tuple(result)


def bootstrap_named(path, expected, directories):
    need(path.parent == HERE and type(expected) in (tuple, list) and len(expected) == 9)
    need(bool(directories) and directories[-1][0] == HERE)
    for p, identity in directories:
        st = p.lstat()
        need(stat.S_ISDIR(st.st_mode) and identity == (st.st_dev, st.st_ino, st.st_mode, st.st_uid, st.st_gid))
    need(stamp(path.lstat()) == expected)
    return True


class FixedBootstrapAudit:
    def __init__(self, registry):
        self.registry = registry
        self.active = None
        self.permitted = {}
        self.source_dirs = ()
        self.probe = object()
        self.probed = False

    def audit(self, event, args):
        if event == "flitz.measured.fixed-source-probe":
            need(self.active is None and not self.probed and args == (self.probe,))
            self.probed = True
            return
        leaf = self.active
        if leaf is None:
            return
        # Audit exactly the original held source compilation and exact
        # interpreter code object; no new module, path/body/cache opening
        # or effects are admitted while the fixed body is executing.
        need(self.registry.get(leaf.fixed_name) is leaf.module)
        if event == "compile":
            need(
                leaf.preparing
                and not leaf.compile_seen
                and leaf.code is None
                and len(args) == 2
                and type(args[0]) is bytes
                and args[0] == leaf.raw
                and args[1] == leaf.filename
            )
            leaf.compile_seen = True
        elif event == "exec":
            need(
                leaf.used
                and not leaf.preparing
                and leaf.compile_seen
                and not leaf.exec_seen
                and len(args) == 1
                and type(leaf.code) is types.CodeType
                and args[0] is leaf.code
            )
            leaf.exec_seen = True
        elif event == "import":
            need(
                bool(args)
                and type(args[0]) is str
                and args[0] in self.permitted
                and self.registry.get(args[0]) is self.permitted[args[0]]
            )
        elif (
            event == "open"
            or event.startswith(("socket.", "sqlite3.", "subprocess.", "ctypes."))
            or event
            in (
                "os.system",
                "os.exec",
                "os.posix_spawn",
                "os.fork",
                "os.forkpty",
                "os.kill",
                "os.killpg",
                "os.chdir",
                "os.mkdir",
                "os.rmdir",
                "os.remove",
                "os.rename",
                "os.symlink",
                "os.link",
                "os.chmod",
                "os.chown",
                "os.truncate",
                "os.utime",
                "sys.addaudithook",
                "_thread.start_new_thread",
                "_thread.start_joinable_thread",
                "sys.settrace",
                "sys.setprofile",
            )
        ):
            need(False)

    def install(self):
        need(self.registry is sys.modules and self.active is None and not self.probed)
        sys.addaudithook(self.audit)
        sys.audit("flitz.measured.fixed-source-probe", self.probe)
        need(self.probed and self.active is None)


def fixed_bootstrap_pin(name):
    need(type(name) is str and name in FIXED_BOOTSTRAP)
    filename = name + ".py"
    pins = dict(ACTORS) | STATIC_HELPERS
    need(filename in pins)
    return pins[filename]


class HeldBootstrapLoader(importlib.machinery.SourceFileLoader):
    """Fixed one-use held bytes, no filesystem/cache fallback."""

    def __init__(self, name, raw, filename, guard):
        need(
            type(name) is str
            and name in FIXED_BOOTSTRAP
            and type(raw) is bytes
            and type(filename) is str
            and filename == str(HERE / (name + ".py"))
            and type(guard) is FixedBootstrapAudit
            and pin(raw) == fixed_bootstrap_pin(name)
        )
        super().__init__(name, filename)
        self.fixed_name = name
        self.filename = filename
        self.raw = raw
        self.guard = guard
        self.module = None
        self.spec = None
        self.code = None
        self.used = False
        self.preparing = False
        self.compile_seen = False
        self.exec_seen = False

    def get_filename(self, fullname):
        need(fullname == self.fixed_name == self.name and self.path == self.filename)
        return self.filename

    def is_package(self, fullname):
        self.get_filename(fullname)
        return False

    def get_data(self, path):
        need(False)

    def get_source(self, fullname):
        need(False)

    def path_stats(self, path):
        need(False)

    def set_data(self, path, data, *args, **kwargs):
        need(False)

    def get_code(self, fullname):
        need(
            self.guard.active is self
            and not self.used
            and self.code is None
            and self.get_filename(fullname) == self.filename
            and pin(self.raw) == fixed_bootstrap_pin(fullname)
            and self.guard.registry.get(fullname) is self.module
            and self.module.__spec__ is self.spec
        )
        self.used = True
        self.preparing = True
        self.code = compile(self.raw, self.filename, "exec", dont_inherit=True, optimize=0)
        self.preparing = False
        need(
            self.compile_seen
            and type(self.code) is types.CodeType
            and self.code.co_filename == self.filename
            and self.code.co_name == "<module>"
        )
        return self.code


def load_held_bootstrap(guard, name, references):
    need(
        type(guard) is FixedBootstrapAudit
        and guard.probed
        and guard.active is None
        and name in FIXED_BOOTSTRAP
        and name not in sys.modules
    )
    raw, ref = references[name + ".py"]
    filename = str(HERE / (name + ".py"))
    need(ref["path"] == filename and ref["pin4"] == fixed_bootstrap_pin(name) == pin(raw))
    # Refuse named identity drift before any loader contact. No body reopen.
    bootstrap_named(Path(filename), ref["mark"], guard.source_dirs)
    loader = HeldBootstrapLoader(name, raw, filename, guard)
    spec = importlib.machinery.ModuleSpec(name, loader, origin=filename, is_package=False)
    spec.has_location = True
    module = importlib.util.module_from_spec(spec)
    need(
        type(module) is types.ModuleType
        and module.__name__ == name
        and module.__spec__ is spec
        and module.__loader__ is loader
        and module.__file__ == filename
        and spec.origin == filename
        and spec.has_location
        and spec.submodule_search_locations is None
        and name not in sys.modules
    )
    loader.module = module
    loader.spec = spec
    paths = tuple(sys.path), tuple(sys.meta_path), tuple(sys.path_hooks)
    guard.active = loader
    sys.modules[name] = module
    # Inherited standard module execution, using the exact one-shot held
    # get_code/audit identity above (not a general path loader or textual exec).
    loader.exec_module(module)
    need(
        guard.active is loader
        and loader.used
        and not loader.preparing
        and loader.compile_seen
        and loader.exec_seen
        and loader.code is not None
        and sys.modules.get(name) is module
        and module.__name__ == name
        and module.__spec__ is spec
        and module.__loader__ is loader
        and module.__file__ == filename
        and spec.origin == filename
        and spec.loader is loader
        and (tuple(sys.path), tuple(sys.meta_path), tuple(sys.path_hooks)) == paths
        and bootstrap_named(Path(filename), ref["mark"], guard.source_dirs)
    )
    guard.active = None
    guard.permitted[name] = module
    return module


def bootstrap_mark_controls():
    class InventedPath:
        def __init__(self):
            self.ino = 2
            self.lookups = 0

        def is_absolute(self):
            return True

        def resolve(self, strict):
            need(strict is True)
            return self

        def lstat(self):
            self.lookups += 1
            return types.SimpleNamespace(
                st_dev=1,
                st_ino=self.ino,
                st_mode=stat.S_IFREG | 0o400,
                st_uid=os.geteuid(),
                st_gid=os.getegid(),
                st_nlink=1,
                st_size=4,
                st_ctime_ns=5,
                st_mtime_ns=6,
            )

    p = InventedPath()
    original = stamp(p.lstat())
    p.ino = 3  # prior named join was accepted; current named lookup drifted
    try:
        owned(p, expected=original)
    except ValueError:
        pass
    else:
        need(False)
    need(p.lookups == 2)
    try:
        owned(p, expected=tuple(stamp(p.lstat())))
    except ValueError:
        pass
    else:
        need(False)
    need(p.lookups == 4)
    return 2


def bootstrap_audit_controls():
    # Entirely invented code objects; no product import or execution,
    # no installed audit hook and no actual filesystem access.
    name = FIXED_BOOTSTRAP[0]
    raw = b"x = 1\n"
    filename = "/invented/bootstrap.py"
    code = compile(raw, filename, "exec", dont_inherit=True, optimize=0)
    module = types.ModuleType(name)
    registry = {name: module}
    audit = FixedBootstrapAudit(registry)
    leaf = types.SimpleNamespace(
        fixed_name=name,
        module=module,
        raw=raw,
        filename=filename,
        code=None,
        used=True,
        preparing=True,
        compile_seen=False,
        exec_seen=False,
    )
    audit.active = leaf
    count = 0
    for args in ((b"y=2\n", filename), (raw, "/invented/foreign.py")):
        try:
            audit.audit("compile", args)
        except ValueError:
            count += 1
        else:
            need(False)
    audit.audit("compile", (raw, filename))
    leaf.code = code
    leaf.preparing = False
    try:
        audit.audit("exec", (compile(b"y=2\n", filename, "exec"),))
    except ValueError:
        count += 1
    else:
        need(False)
    audit.audit("exec", (code,))
    need(leaf.compile_seen and leaf.exec_seen)
    count += 1
    for event, args in (
        ("compile", (raw, filename)),
        ("exec", (code,)),
        ("exec", (compile(b"y=2\n", filename, "exec"),)),
        ("open", (filename, "r", 0)),
        ("import", ("unreviewed_module",)),
        ("socket.connect", (None, None)),
        ("os.remove", (filename, -1)),
    ):
        try:
            audit.audit(event, args)
        except ValueError:
            count += 1
        else:
            need(False)
    registry[name] = types.ModuleType(name)
    try:
        audit.audit("exec", (code,))
    except ValueError:
        count += 1
    else:
        need(False)
    audit.active = None
    audit.audit("flitz.measured.fixed-source-probe", (audit.probe,))
    need(audit.probed)
    count += 1
    try:
        audit.audit("flitz.measured.fixed-source-probe", (audit.probe,))
    except ValueError:
        count += 1
    else:
        need(False)
    # Unknown name and mismatched held body refuse before any loader action.
    for bad in ("foreign", True):
        try:
            fixed_bootstrap_pin(bad)
        except ValueError:
            count += 1
        else:
            need(False)
    try:
        HeldBootstrapLoader(name, b"wrong", str(HERE / (name + ".py")), audit)
    except ValueError:
        count += 1
    else:
        need(False)
    return count


def boot(root):
    global PHASE, MUTATED
    PHASE = "BOOTSTRAP_SOURCE"
    directories = bootstrap_directories()
    # Shell preflight independently checks this parent and every named tracked
    # source against the exact Git tree before invoking Python with -I -S -B.
    refs = {k: owned(HERE / k, v) for k, v in {**ACTORS, **STATIC_HELPERS}.items()}
    review = owned(root / ROUTE_REVIEW, ROUTE_REVIEW_PIN)
    preload = (
        __future__,
        ast,
        base64,
        contextlib,
        csv,
        datetime,
        hashlib,
        importlib,
        importlib.machinery,
        importlib.util,
        io,
        json,
        os,
        pathlib,
        re,
        resource,
        signal,
        ssl,
        stat,
        struct,
        subprocess,
        sys,
        tarfile,
        tempfile,
        time,
        types,
        urllib.parse,
        urllib.request,
        zipfile,
        zlib,
    )
    need(str(HERE) not in sys.path and all(sys.modules.get(m.__name__) is m for m in preload))
    PHASE = "BOOTSTRAP_STATIC"
    guard = FixedBootstrapAudit(sys.modules)
    guard.source_dirs = directories
    guard.permitted = {m.__name__: m for m in preload}
    guard.install()
    need(set(FIXED_BOOTSTRAP).isdisjoint(sys.modules))
    # Any ambiguous interpreter registry or held-source load is sticky.
    MUTATED = True
    loaded = {}
    for name in FIXED_BOOTSTRAP:
        if name == "flitz_python_coverage_projection":
            PHASE = "BOOTSTRAP_IMPORT"
        loaded[name] = load_held_bootstrap(guard, name, refs)
    prod = loaded["flitz_python_static_coverage"]
    need(
        prod.analyzer is loaded["flitz_python_static_analyzer"]
        and prod.tool is loaded["flitz_python_static_wheel"]
        and guard.active is None
        and tuple(loaded) == FIXED_BOOTSTRAP
    )
    projection, normal, adapter = bootstrap_modules(loaded.__getitem__, sys.modules, HERE)
    PHASE = "BOOTSTRAP_POST"
    need(
        all(sys.modules.get(m.__name__) is m for m in preload)
        and normal.__file__ == str(HERE / "flitz_python_hosted_normalized_union.py")
        and adapter.__file__ == str(HERE / "flitz_zip_hosted_measured_authority.py")
        and sys.modules.get("flitz_python_coverage_projection") is projection
        and projection.__file__ == str(HERE / "flitz_python_coverage_projection.py")
        and all(sys.modules.get(n) is m for n, m in loaded.items())
        and all(
            bootstrap_named(HERE / n, refs[n][1]["mark"], directories)
            and owned(HERE / n, p, expected=refs[n][1]["mark"]) == refs[n]
            for n, p in {**ACTORS, **STATIC_HELPERS}.items()
        )
        and bootstrap_named(root / ROUTE_REVIEW, review[1]["mark"], directories)
        and owned(root / ROUTE_REVIEW, ROUTE_REVIEW_PIN, expected=review[1]["mark"]) == review
    )
    MUTATED = False
    return prod, normal, adapter, refs, review


def template_for(normal, adapter, event, doc, manifest_pin, workflow, review):
    # The reviewed role partition includes every newly tracked actor/test.
    # No successor head/tree or self hash embedded. Independent static
    # authority supplies the actual same-event source identities.
    review_raw = normal.wire(review)
    need(normal.pin4(review_raw) == ROUTE_REVIEW_PIN)
    return adapter.template_from_review(normal, review_raw, ROUTE_REVIEW_PIN, workflow, event, doc, manifest_pin)


def exact_baseline(normal, plan, reviewed, static):
    need(len(static["files"]) == len(plan["inventory"]))
    files = []
    for r, s in zip(plan["inventory"], static["files"], strict=True):
        need(
            {k: r[k] for k in ("path", "class", "pin4", "physical_lines")}
            == {k: s[k] for k in ("path", "class", "pin4", "physical_lines")}
        )
        files.append(
            {
                **r,
                "statements": s["statements"],
                "branch_arcs": s["possible_branch_arcs"],
                "no_branch": s["reporter_no_branch"],
            }
        )
    b = {
        "schema": normal.BASELINE,
        "identity": plan["identity"],
        "plan_sha256": normal.digest(normal.wire(plan)),
        "files": files,
    }
    normal.validate_baseline(plan, b, reviewed)
    return b


def capacity_observation(work):
    s = next(x for x in Path("/proc/meminfo").read_text().splitlines() if x.startswith("MemAvailable:"))
    free = int(s.split()[1])
    st = os.statvfs(work)
    disk = st.f_bavail * st.f_frsize
    load = os.getloadavg()[0]
    return {"memAvailableKiB": free, "freeDiskBytes": disk, "load1": load}


def capacity_eligible(observation):
    need(type(observation) is dict and set(observation) == {"memAvailableKiB", "freeDiskBytes", "load1"})
    free, disk, load = (observation[n] for n in ("memAvailableKiB", "freeDiskBytes", "load1"))
    need(
        type(free) is int
        and 0 <= free <= 2**63 - 1
        and type(disk) is int
        and 0 <= disk <= 2**63 - 1
        and type(load) is float
        and 0 <= load <= 1_000_000.0
    )
    return free >= 6 * 1024 * 1024 and disk >= 2 * 1024 * 1024 * 1024 and 0 <= load <= 2.0


def typed_capacity(work):
    observation = capacity_observation(work)
    need(capacity_eligible(observation))
    return observation


def bootstrap_capacity(work, where):
    need(where in ("BEFORE_BIRTH", "AFTER_BIRTH"))
    observation = capacity_observation(work)
    eligible = capacity_eligible(observation)
    # Finite capacity scalars only: no path, raw artifact, profile or
    # exception details. The exact original resource gate remains mandatory.
    print(
        "FLITZ_HOSTED_ZIP_MEASURED_CAPACITY "
        + wire({"phase": where, "eligible": eligible, **observation}).decode("ascii").strip(),
        flush=True,
    )
    need(eligible)
    return observation


def bootstrap_capacity_controls():
    exact = {"memAvailableKiB": 6 * 1024 * 1024, "freeDiskBytes": 2 * 1024 * 1024 * 1024, "load1": 2.0}
    need(capacity_eligible(exact))
    for k, v in (
        ("memAvailableKiB", exact["memAvailableKiB"] - 1),
        ("freeDiskBytes", exact["freeDiskBytes"] - 1),
        ("load1", 2.00001),
    ):
        need(not capacity_eligible(dict(exact, **{k: v})))
    adverse = (
        dict(exact, memAvailableKiB=True),
        dict(exact, freeDiskBytes=-1),
        dict(exact, load1=2),
        dict(exact, load1=float("nan")),
        dict(exact, load1=float("inf")),
        dict(exact, load1=-0.1),
        dict(exact, foreign=1),
        {"memAvailableKiB": exact["memAvailableKiB"], "load1": 2.0},
    )
    for v in adverse:
        try:
            capacity_eligible(v)
        except (ValueError, TypeError):
            continue
        raise ValueError("invented-capacity-negative-unrefused")
    return 12


def capture(path):
    fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    m = stamp(os.fstat(fd))
    need(m == stamp(path.lstat()) and stat.S_ISREG(m[2]) and stat.S_IMODE(m[2]) == 0o400 and m[5] == 1 and m[6] == 0)
    return [path, fd, m]


def captures_close(caps):
    final = []
    for p, fd, born in caps:
        m = stamp(os.fstat(fd))
        need(m[:6] == born[:6] and m == stamp(p.lstat()) and 0 <= m[6] <= 1024 * 1024)
        final.append(m)
    need(final[0][:2] != final[1][:2])
    raw = []
    for (p, fd, _), m in zip(caps, final, strict=True):
        need(stamp(os.fstat(fd)) == m == stamp(p.lstat()))
        b = os.pread(fd, m[6] + 1, 0)
        need(
            len(b) == m[6]
            and os.pread(fd, m[6] + 1, 0) == b
            and not os.pread(fd, 1, m[6])
            and stamp(os.fstat(fd)) == m == stamp(p.lstat())
        )
        raw.append(b)
    for i, ((p, fd, born), m) in enumerate(zip(caps, final, strict=True)):
        caps[i] = [p, None, born]
        os.close(fd)
        need(stamp(p.lstat()) == m)
    return raw, [{"path": str(p), "mark": m, "pin4": pin(b)} for (p, _, _), m, b in zip(caps, final, raw, strict=True)]


def postchild_gate_label(value):
    return value if type(value) is str and value in POSTCHILD_GATES else "UNCLASSIFIED"


def postchild_gate_controls():
    need(len(POSTCHILD_GATES) == 32 and all(postchild_gate_label(x) == x for x in POSTCHILD_GATES))
    need(
        postchild_gate_label("CAPTURE_CLOSE") == "CAPTURE_CLOSE"
        and postchild_gate_label("ROUTE_ACCEPTED") == "ROUTE_ACCEPTED"
    )
    adverse = ("invented path", None, True, ["RESULT_HELD"])
    need(all(postchild_gate_label(x) == "UNCLASSIFIED" for x in adverse))
    return 6


def hard_unknown():
    try:
        print(
            "FLITZ_HOSTED_ZIP_MEASURED_UNKNOWN phase="
            + PHASE
            + " gate="
            + postchild_gate_label(DIAG_GATE)
            + " successor=NO",
            flush=True,
        )
    finally:
        os._exit(79)


def progress_extension(expected, seen, incoming):
    need(
        type(expected) is str
        and expected in PROGRESS_SEQUENCES.values()
        and type(seen) is str
        and expected.startswith(seen)
        and type(incoming) is bytes
        and len(incoming) <= len(expected) - len(seen)
    )
    more = incoming.decode("ascii", "strict")
    need(expected.startswith(seen + more))
    return seen + more


def progress_terminal_shape(expected, seen, rc):
    if (
        type(expected) is not str
        or expected not in PROGRESS_SEQUENCES.values()
        or type(seen) is not str
        or not expected.startswith(seen)
        or type(rc) is not int
    ):
        return False
    if rc == 0:
        return seen == expected
    # Known refusal before progress birth, or the exact route-only nonzero
    # branch after S but before L/M; no result/profile acceptance from this.
    if rc == 78:
        return seen == "" or (expected == PROGRESS_SEQUENCES["route"] and seen == expected[:-2])
    return False


def progress_terminal_controls():
    neutral = PROGRESS_SEQUENCES["neutral"]
    route = PROGRESS_SEQUENCES["route"]
    good = ((neutral, neutral, 0), (route, route, 0), (neutral, "", 78), (route, "", 78), (route, route[:-2], 78))
    adverse = (
        (route, route[:-1], 0),
        (route, "ABCDEFGK", 78),
        (neutral, neutral[:-2], 78),
        (route, "ABCDEFGKO", 78),
        (route, route, 79),
        (route, route, True),
        (route, route + "M", 0),
        ("invented", "", 78),
    )
    need(all(progress_terminal_shape(*x) for x in good) and all(not progress_terminal_shape(*x) for x in adverse))
    return 13


def progress_controls():
    neutral = PROGRESS_SEQUENCES["neutral"]
    route = PROGRESS_SEQUENCES["route"]
    need(
        progress_extension(neutral, "", neutral.encode()) == neutral
        and progress_extension(route, "ABC", route[3:].encode()) == route
        and progress_extension(route, "", b"") == ""
        and progress_extension(route, "ABCDEFGK", b"NOPQRSLM") == route
        and progress_extension(route, "ABCDEFGKNOP", b"QRS") == route[:-2]
    )
    n = 5
    for args in (
        (neutral, "A", b"A"),
        (route, "", bytearray(b"A")),
        (neutral, "", b"X"),
        (neutral, neutral, b"A"),
        (route, "ABCDEFG", b"H"),
        (neutral, "X", b"A"),
        (neutral, "", b"\xff"),
        ("ABC", "", b"A"),
        (route, "ABCDEFGK", b"O"),
        (route, "ABCDEFGKNOP", b"RS"),
        (route, route[:-1], b"MM"),
    ):
        try:
            progress_extension(*args)
        except (ValueError, TypeError):
            n += 1
        else:
            raise ValueError("progress-negative-unrefused")
    return n


def expected_child_prefix(label):
    # Only current reviewed whole ordinary summary9 or validator15 scripts.
    # Both original source call closures have no intentional stdout; the
    # unittest ledger replaces only its reporting runner, not any test.
    need(type(label) is str and label in CHILD_ROUTE_LABELS)
    return b""


def child_stdout_matches(label, actual, marker):
    if (
        type(label) is not str
        or label not in CHILD_ROUTE_LABELS
        or type(actual) is not bytes
        or type(marker) is not bytes
        or not 0 < len(marker) <= 1024
        or len(actual) > 1024 * 1024
    ):
        return False
    return actual == expected_child_prefix(label) + marker


def child_stdout_controls():
    routes = CHILD_ROUTE_LABELS
    marker = (
        b"FLITZ_HOSTED_MEASURED_CHILD_COMPLETE bytes=8 sha256="
        + hashlib.sha256(b"invented").hexdigest().encode()
        + b" memory=RETIRED trace=CLOSED no_sqlite_file=YES effects_controls=0\n"
    )
    need(all(child_stdout_matches(k, marker, marker) for k in routes))
    adverse = tuple(
        (k, v, marker)
        for k in routes
        for v in (b"unexpected\n" + marker, marker + b"extra\n", marker.replace(b"bytes=8", b"bytes=9", 1))
    )
    need(len(adverse) == 9 and all(not child_stdout_matches(*args) for args in adverse))
    need(
        not child_stdout_matches("unreviewed-route", marker, marker)
        and not child_stdout_matches(routes[1], bytearray(marker), marker)
    )
    inherited = ("ordinary-coverage-producer", "ordinary-coverage-validator", "ordinary-coverage-summary")
    need(all(not child_stdout_matches(k, marker, marker) for k in inherited))
    return 17


def child_run(stage, wheel, context, work, label, rejoin):
    global DIAG_GATE
    # One direct original child; no profile/capture/result touch while live or unknown.
    # A separate inherited pipe carries only a bounded enum prefix, never data,
    # errors, source text, profile information, or acceptance evidence.
    expected = PROGRESS_SEQUENCES["neutral" if label == "neutral" else "route"]
    need(type(label) is str and label in CHILD_ROUTE_LABELS)
    caps = []
    proc = None
    rc = None
    closed = False
    read_fd = None
    write_fd = None
    stop_attempted = False
    seen = ""
    progress_eof = False
    DIAG_GATE = "PRE_CHILD_REJOIN"
    cap0 = typed_capacity(work)
    rejoin()

    def one_progress():
        nonlocal seen, progress_eof
        if progress_eof:
            return
        try:
            b = os.read(read_fd, len(expected) - len(seen) + 1)
        except BlockingIOError:
            return
        if not b:
            progress_eof = True
            return
        before = len(seen)
        seen = progress_extension(expected, seen, b)
        for i, ch in enumerate(seen[before:], before + 1):
            print(
                "FLITZ_HOSTED_ZIP_MEASURED_PROGRESS route="
                + label
                + " stage="
                + PROGRESS_LABELS[ch]
                + " ordinal="
                + str(i),
                flush=True,
            )

    def stop_original():
        nonlocal stop_attempted
        if stop_attempted:
            return
        stop_attempted = True
        if proc is not None and proc.poll() is None:
            try:
                if os.getpgid(proc.pid) == proc.pid:
                    os.killpg(proc.pid, signal.SIGKILL)
                    with contextlib.suppress(subprocess.TimeoutExpired):
                        proc.wait(timeout=5)
            except ProcessLookupError:
                pass

    try:
        DIAG_GATE = "CAPTURE_BIRTH"
        for name in ("stdout", "stderr"):
            caps.append(capture(work / (label + "-" + name)))
        DIAG_GATE = "PROGRESS_BIRTH"
        read_fd, write_fd = os.pipe2(os.O_NONBLOCK | os.O_CLOEXEC)
        left = os.fstat(read_fd)
        right = os.fstat(write_fd)
        need(
            stat.S_ISFIFO(left.st_mode)
            and stat.S_ISFIFO(right.st_mode)
            and (left.st_dev, left.st_ino) == (right.st_dev, right.st_ino)
            and not os.get_blocking(read_fd)
            and not os.get_blocking(write_fd)
            and read_fd != write_fd
            and min(read_fd, write_fd) >= 3
        )
        argv = [
            "/usr/bin/python3.14",
            "-I",
            "-S",
            "-B",
            str(stage / "actor/flitz_zip_hosted_measured_child_entry.py"),
            str(stage),
            str(wheel),
            str(len(context)),
            pin(context)[1],
            str(write_fd),
        ]
        env = {
            "PATH": "/usr/bin:/bin",
            "LANG": "C.UTF-8",
            "LC_ALL": "C.UTF-8",
            "HOME": str(stage / "tmp"),
            "TMPDIR": str(stage / "tmp"),
        }
        t0 = time.monotonic()
        deadline = t0 + 240
        DIAG_GATE = "CHILD_LAUNCH"
        proc = subprocess.Popen(
            argv,
            cwd=stage / "source",
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=caps[0][1],
            stderr=caps[1][1],
            start_new_session=True,
            close_fds=True,
            pass_fds=(write_fd,),
        )
        fd = write_fd
        write_fd = None
        os.close(fd)
        # Observe only the diagnostic pipe while the original direct child is
        # positively live. Once an unadmitted terminal is observed, no read.
        DIAG_GATE = "CHILD_PROGRESS"
        while True:
            status = proc.poll()
            if status is not None:
                rc = status
                break
            one_progress()
            if time.monotonic() >= deadline:
                stop_original()
                raise RuntimeError("child-timeout")
            time.sleep(0.025)
        DIAG_GATE = "CHILD_TERMINAL"
        need(type(rc) is int and 0 <= rc <= 255 and rc != 79)
        DIAG_GATE = "GROUP_CLOSE"
        try:
            os.killpg(proc.pid, 0)
        except ProcessLookupError:
            closed = True
        need(closed is True)
        # Known closed process group: retire the finite diagnostic pipe.
        # Its prefix is merely a diagnosis, never a successful-test proof.
        DIAG_GATE = "PIPE_CLOSE"
        if not progress_eof:
            one_progress()
        if not progress_eof:
            one_progress()
        need(progress_eof is True and progress_terminal_shape(expected, seen, rc))
        fd = read_fd
        read_fd = None
        os.close(fd)
        DIAG_GATE = "CAPTURE_CLOSE"
        raw, caprefs = captures_close(caps)
        caps = []
        DIAG_GATE = "SOURCE_REJOIN"
        rejoin()
        DIAG_GATE = "CAPACITY_AFTER"
        cap1 = typed_capacity(work)
        proof = {
            "natural_rc": rc,
            "group_closed": True,
            "captures_closed": True,
            "source_closed": True,
            "fixture_closed": True,
            "argv_pin4": pin(wire(argv)),
            "argv_shape": [
                "/usr/bin/python3.14",
                "-I",
                "-S",
                "-B",
                "{actor}/flitz_zip_hosted_measured_child_entry.py",
                "{stage}",
                "{wheel}",
                "{contextBytes}",
                "{contextSha256}",
                "{parentProgressFd}",
            ],
            "capture_pins": [x["pin4"] for x in caprefs],
            "capacity_before": cap0,
            "capacity_after": cap1,
            "elapsed_seconds": time.monotonic() - t0,
            "no_sqlite_file": True,
            "diagnostic_count": len(seen),
            "diagnostic_last_stage": PROGRESS_LABELS[seen[-1]] if seen else None,
            "diagnostic_pipe_closed": True,
            "diagnostic_only": True,
        }
        if rc != 0:
            DIAG_GATE = "CHILD_KNOWN_HOLD"
            need(
                rc == 78
                and not list((stage / "out").iterdir())
                and not raw[1]
                and re.fullmatch(
                    rb"FLITZ_HOSTED_MEASURED_CHILD_(?:PRELAUNCH_HOLD successor=NO|"
                    rb"KNOWN_HOLD natural=[0-9]+ no_profile=YES)\n",
                    raw[0],
                )
                is not None
            )
            return None, proof
        DIAG_GATE = "RESULT_ROSTER"
        need(not raw[1] and [p.name for p in (stage / "out").iterdir()] == ["result.json"])
        DIAG_GATE = "RESULT_HELD"
        result, ref = owned(stage / "out/result.json", mode=0o400)
        DIAG_GATE = "RESULT_MARKER"
        expected_controls = 18 if label == "neutral" else 0
        marker = (
            f"FLITZ_HOSTED_MEASURED_CHILD_COMPLETE bytes={len(result)} sha256={pin(result)[1]} "
            f"memory=RETIRED trace=CLOSED no_sqlite_file=YES effects_controls={expected_controls}\n"
        ).encode()
        need(child_stdout_matches(label, raw[0], marker) and not list((stage / "tmp").iterdir()))
        proof.update({"result_pin4": ref["pin4"], "effect_controls": expected_controls})
        DIAG_GATE = "CHILD_ACCEPTED"
        return result, proof
    except BaseException:
        # Stop positively live original at most once before publishing UNKNOWN;
        # never query an already unadmitted terminal, inspect captures or contact
        # any successor. Close only still-owned original descriptors once.
        if rc is None and not stop_attempted:
            with contextlib.suppress(BaseException):
                stop_original()
        for fd in (read_fd, write_fd):
            if fd is not None:
                with contextlib.suppress(OSError):
                    os.close(fd)
        for _p, fd, _born in caps:
            if fd is not None:
                with contextlib.suppress(OSError):
                    os.close(fd)
        hard_unknown()


def stage_child(
    prod,
    normal,
    adapter,
    workspace,
    work,
    wheel,
    actor_refs,
    identity,
    doc,
    tree,
    native,
    manifest_pin,
    mode,
    slot,
    inputs,
    global_rejoin,
):
    # Fresh independent child source/actor/fixture roots. No host repo writable
    # bind, inherited token, wheel install, or cross-route SQLite/contact.
    name = "neutral" if mode == "NEUTRAL" else slot
    need(name == "neutral" or name in adapter.DIRECT)
    stage = work / name
    source = prod.stage(stage)
    for n in ("inputs", "tmp"):
        (stage / n).mkdir(mode=0o700)
    if mode == "NEUTRAL":
        need(slot is None and inputs == {})
        fixture = adapter.neutral_fixture(normal)
        fixture_bytes = {"sample.py": adapter.SAMPLE, "test_sample.py": adapter.SAMPLE_TEST}
        inv = {}
        for v in fixture["source"]:
            body = fixture_bytes[v["path"]]
            need(pin(body) == v["pin4"])
            prod.tool.exclusive(source / v["path"], body)
            inv[v["path"]] = {**v, "bytes": v["pin4"][0], "sha256": v["pin4"][1]}
    else:
        d, m = prod.authority(identity, workspace, tree, native, source)
        need((d, m) == (doc, manifest_pin))
        inv = {r["path"]: {**r, "bytes": r["pin4"][0], "sha256": r["pin4"][1]} for r in d["roles"]}
    for n in sorted(ACTORS):
        b, _ = actor_refs[n]
        need(pin(b) == ACTORS[n])
        prod.tool.exclusive(stage / "actor" / n, b)
    for n, b in sorted(inputs.items()):
        prod.tool.exclusive(stage / "inputs" / n, b)
    event = dict(identity, tree=tree)
    context = wire(
        {
            "schema": "flitz-hosted-CP3144-measured-child-context-v1",
            "mode": mode,
            "event": event,
            "slot": slot,
            "actors": ACTORS,
            "inputs": {n: pin(b) for n, b in inputs.items()},
            "wheel_pin4": normal.WHEEL_PIN4,
        }
    )
    prod.tool.exclusive(stage / "inputs/context.json", context)
    for n in ("source", "actor", "inputs"):
        prod.freeze(stage / n)
    marks = {n: stamp((stage / n).lstat()) for n in ("source", "actor", "inputs", "out", "tmp")}
    ars = {n: owned(stage / "actor" / n, ACTORS[n], mode=0o400) for n in ACTORS}
    irs = {n: owned(stage / "inputs" / n, pin(b), mode=0o400) for n, b in {**inputs, "context.json": context}.items()}
    prod.analyzer.ROOT = source
    before = prod.analyzer.source_check(inv)
    wr = owned(wheel, normal.WHEEL_PIN4, cap=1024 * 1024, mode=0o400)

    def rejoin():
        need(
            all(stamp((stage / n).lstat()) == marks[n] for n in ("source", "actor", "inputs"))
            and all(stamp((stage / n).lstat())[:6] == marks[n][:6] for n in ("out", "tmp"))
            and sorted(p.name for p in (stage / "actor").iterdir()) == sorted(ars)
            and sorted(p.name for p in (stage / "inputs").iterdir()) == sorted(irs)
            and not list((stage / "tmp").iterdir())
        )
        need(
            all(owned(stage / "actor" / n, ACTORS[n], mode=0o400, expected=v[1]["mark"]) == v for n, v in ars.items())
            and all(
                owned(stage / "inputs" / n, v[1]["pin4"], mode=0o400, expected=v[1]["mark"]) == v
                for n, v in irs.items()
            )
            and prod.analyzer.source_check(inv) == before
            and owned(wheel, normal.WHEEL_PIN4, cap=1024 * 1024, mode=0o400, expected=wr[1]["mark"]) == wr
        )
        global_rejoin()

    return stage, context, rejoin


def ledger_auxiliary_ok(subtests, callbacks, n):
    # Exact inherited ParentLedger counts subtests as callbacks, never as
    # independent registered methods. A successful whole route has no skipped,
    # failed or errored subcase and the original finite callback bound applies.
    return (
        type(n) is int
        and 0 < n <= 32768
        and type(subtests) is dict
        and set(subtests) == {"passed", "skipped", "failed", "error"}
        and all(type(v) is int and 0 <= v <= 1048576 for v in subtests.values())
        and all(subtests[k] == 0 for k in ("skipped", "failed", "error"))
        and type(callbacks) is int
        and 3 * n + subtests["passed"] <= callbacks <= 1048576
    )


def ledger_auxiliary_controls():
    good = {"passed": 2, "skipped": 0, "failed": 0, "error": 0}
    zero = {"passed": 0, "skipped": 0, "failed": 0, "error": 0}
    need(ledger_auxiliary_ok(good, 11, 3) and ledger_auxiliary_ok(zero, 3, 1))
    adverse = [
        ([], 11, 3),
        ({"passed": 2, "skipped": 0, "failed": 0}, 11, 3),
        ({**good, "unknown": 0}, 11, 3),
        ({**good, "passed": True}, 11, 3),
        ({**good, "passed": -1}, 11, 3),
        ({**good, "passed": 1048577}, 1048576, 3),
        ({**good, "skipped": 1}, 12, 3),
        ({**good, "failed": 1}, 12, 3),
        ({**good, "error": 1}, 12, 3),
        (good, True, 3),
        (good, 10, 3),
        (good, 1048577, 3),
        (good, 11, True),
    ]
    need(all(not ledger_auxiliary_ok(*row) for row in adverse))
    return 2 + len(adverse)


def parent_route_proof(normal, plan, baseline, reviewed, slot, contract_raw, result_raw, process):
    global DIAG_GATE
    # Independently validate the generated safe typed observation and whole
    # case ledger only AFTER the parent's original child/capture/source closes.
    DIAG_GATE = "ROUTE_RESULT_PARSE"
    d = normal.parse(result_raw, normal.MAX_DOCUMENT_BYTES)
    DIAG_GATE = "ROUTE_RESULT_SCHEMA"
    need(
        type(d) is dict
        and set(d)
        == {
            "natural_rc",
            "ledger",
            "observation",
            "normalized_baseline",
            "memory_guard",
            "final_source_import_snapshot",
        }
    )
    DIAG_GATE = "ROUTE_BASELINE_MEMORY"
    need(
        type(d["natural_rc"]) is int
        and d["natural_rc"] == 0
        and normal.wire(d["normalized_baseline"]) == normal.wire(baseline)
        and normal.wire(d["memory_guard"])
        == normal.wire(
            {
                "registered": 2,
                "opens": 2,
                "handles": 2,
                "retired": 2,
                "denied": 0,
                "active": False,
                "pending": False,
                "disk_profile": False,
            }
        )
    )
    DIAG_GATE = "ROUTE_SLOT"
    slots = normal.validate_plan(plan, reviewed)
    s = slots[slot]
    route = normal.parse(contract_raw, normal.MAX_RECORD_BYTES)
    need(
        route["slot_id"] == slot and s["entry_contract_pin4"] == pin(contract_raw) and route["entry"] == s["entry_path"]
    )
    DIAG_GATE = "ROUTE_LEDGER_COUNTS"
    case = d["ledger"]
    counts = case["counts"]
    n = s["expected_registered"]
    need(
        type(case) is dict
        and set(case)
        == {
            "schema",
            "cases",
            "case_ledger_sha256",
            "counts",
            "subtests_not_independent_cases",
            "fixture_events",
            "callbacks",
            "state",
            "line_attribution",
        }
        and case["schema"] == "flitz-python-unittest-parent-ledger-v1"
        and case["state"] == "PASS"
        and case["line_attribution"] == "NONE_ROUTE_ONLY"
        and case["fixture_events"] == []
        and type(counts) is dict
        and set(counts) == normal.COUNTS
        and all(type(v) is int and 0 <= v <= 32768 for v in counts.values())
        and counts["registered"] == counts["started"] == counts["passed"] == n
        and counts["skipped"] == s["expected_skipped"] == 0
        and all(counts[k] == 0 for k in ("failed", "error", "expected_failure", "unexpected_success", "not_run"))
    )
    DIAG_GATE = "ROUTE_LEDGER_CASES"
    cases = case["cases"]
    need(
        type(cases) is list
        and len(cases) == n
        and all(
            type(x) is dict
            and set(x) == {"entry_path", "id_sha256", "started", "state", "detail_sha256"}
            and x["entry_path"] == s["entry_path"]
            and x["started"] is True
            and x["state"] == "PASS"
            and x["detail_sha256"] is None
            for x in cases
        )
    )
    expected = {hashlib.sha256(("__main__." + m).encode("ascii")).hexdigest() for m in route["tests"]}
    need(
        [x["id_sha256"] for x in cases] == sorted(expected)
        and len(expected) == n
        and case["case_ledger_sha256"] == normal.digest(normal.wire(cases))
    )
    DIAG_GATE = "ROUTE_LEDGER_AUX"
    need(ledger_auxiliary_ok(case["subtests_not_independent_cases"], case["callbacks"], n))
    DIAG_GATE = "ROUTE_IMPORTS"
    allowed = {route["entry"], *route["source_dependencies"]}
    seen = d["final_source_import_snapshot"]
    need(type(seen) is list and seen == sorted(set(seen)) and set(seen) <= allowed)
    DIAG_GATE = "ROUTE_ROWS"
    obs = d["observation"]
    need(type(obs) is dict and obs["slot_id"] == slot and len(obs["files"]) == len(baseline["files"]))
    for b, row in zip(baseline["files"], obs["files"], strict=True):
        hit, arc, _ = normal.verify_row(b, row)
        need(row["path"] in allowed or not (hit or arc or row["raw_arcs"] or row["trace"]))
    DIAG_GATE = "ROUTE_PROCESS"
    obs_raw = normal.wire(obs)
    need(
        process["natural_rc"] == 0
        and process["group_closed"]
        is process["captures_closed"]
        is process["source_closed"]
        is process["fixture_closed"]
        is process["no_sqlite_file"]
        is True
        and process["result_pin4"] == pin(result_raw)
        and process["effect_controls"] == 0
    )
    proof = {
        "schema": normal.PROOF,
        "identity": plan["identity"],
        "slot_id": slot,
        "entry_path": s["entry_path"],
        "entry_contract_pin4": s["entry_contract_pin4"],
        "fixture_contract_pin4": s["fixture_contract_pin4"],
        "natural_rc": 0,
        "group_closed": True,
        "source_closed": True,
        "fixture_closed": True,
        "complete_entry": True,
        "counts": counts,
        "marker": None,
        "observation_pin4": pin(obs_raw),
        "provider": False,
    }
    DIAG_GATE = "ROUTE_COMPACT"
    pr = normal.wire(proof)
    compact = normal.compact_profile(plan, baseline, reviewed, obs_raw, pr, pin(pr))
    DIAG_GATE = "ROUTE_ACCEPTED"
    return compact, {
        "case_ledger_sha256": case["case_ledger_sha256"],
        "parent_proof_pin4": pin(pr),
        "normalized_observation_pin4": pin(obs_raw),
    }


def parent_proof_controls(normal):
    # Invented full normalized route document, never an actual source,
    # fixture, process, provider or qualification for the current event.
    global DIAG_GATE
    slot = "invented-one"
    entry = "tests/test_one.py"
    allowed = "src/allowed.py"
    other = "src/not_allowed.py"
    identity = {
        "repo": "strmt7/FlitzZip",
        "head": "a" * 40,
        "tree": "b" * 40,
        "run_id": 321,
        "run_attempt": 1,
        "runner_image": "invented.1",
        "python": "cpython-3.14.4",
        "wheel_pin4": normal.WHEEL_PIN4,
        "mode": normal.MODE,
        "tool_qualification_sha256": "c" * 64,
    }
    inventory = [
        {"path": p, "class": c, "role": r, "physical_lines": n, "pin4": normal.pin4(("invented-only:" + p).encode())}
        for p, c, r, n in (
            (allowed, "maintained", "MAINTAINED", 16000),
            (other, "maintained", "MAINTAINED", 2),
            (entry, "test", "ENTRY", 2),
        )
    ]
    tests = ["Example.test_one"]
    contract = {
        "schema": "flitz-hosted-existing-ordinary-direct-script-contract-v1",
        "identity": identity,
        "slot_id": slot,
        "entry": entry,
        "entry_pin4": inventory[2]["pin4"],
        "argv": [],
        "tests": tests,
        "expected_skipped": 0,
        "workflow": ".github/workflows/invented.yml",
        "workflow_pin4": normal.pin4(b"invented workflow"),
        "ordinary_command": "invented never executed",
        "ordinary_job": "invented",
        "ordinary_line": 1,
        "source_contract_pin4": normal.pin4(b"invented source authority"),
        "source_dependencies": [allowed],
    }
    cr = normal.wire(contract)
    row = {
        "slot_id": slot,
        "entry_path": entry,
        "helper_paths": [],
        "kind": "UNITTEST_SCRIPT",
        "source_route_id": "invented-route",
        "entry_contract_pin4": normal.pin4(cr),
        "fixture_contract_pin4": normal.pin4(b"invented fixture"),
        "expected_registered": 1,
        "expected_skipped": 0,
        "expected_custom_checks": None,
        "expected_marker_sha256": None,
    }
    plan = {"schema": normal.PLAN, "identity": identity, "inventory": inventory, "slots": [row]}
    reviewed = {"schema": normal.AUTHORITY, "identity": identity, "inventory": inventory, "slots": [row]}
    basefiles = [
        {**r, "statements": list(range(1, r["physical_lines"] + 1)), "branch_arcs": [], "no_branch": []}
        for r in inventory
    ]
    baseline = {
        "schema": normal.BASELINE,
        "identity": identity,
        "plan_sha256": normal.digest(normal.wire(plan)),
        "files": basefiles,
    }

    def observed(base, hit):
        arcs = [[-1, 1], [1, -1]] if hit else []
        return {
            "path": base["path"],
            "class": base["class"],
            "sha256": base["pin4"][1],
            "statements": base["statements"],
            "hit": [1] if hit else [],
            "missing": base["statements"][1:] if hit else base["statements"],
            "trace": [1] if hit else [],
            "statement_trace": [1] if hit else [],
            "raw_arcs": arcs,
            "normalized_arcs": arcs,
            "branch_stats": [],
            "branch_executed_arcs": [],
            "branch_missing_arcs": [],
            "branch_exempt_arcs": [],
            "branch_reporter_no_branch": [],
            "explicit_zero_hit": not hit,
            "trace_measured": hit,
            "excluded": [],
        }

    obs = {
        "schema": normal.OBSERVATION,
        "identity": identity,
        "plan_sha256": normal.digest(normal.wire(plan)),
        "baseline_sha256": normal.digest(normal.wire(baseline)),
        "slot_id": slot,
        "files": [observed(basefiles[0], True), observed(basefiles[1], False), observed(basefiles[2], True)],
    }
    counts = {
        "registered": 1,
        "started": 1,
        "passed": 1,
        "skipped": 0,
        "failed": 0,
        "error": 0,
        "expected_failure": 0,
        "unexpected_success": 0,
        "not_run": 0,
    }
    cases = [
        {
            "entry_path": entry,
            "id_sha256": hashlib.sha256(b"__main__.Example.test_one").hexdigest(),
            "started": True,
            "state": "PASS",
            "detail_sha256": None,
        }
    ]
    ledger = {
        "schema": "flitz-python-unittest-parent-ledger-v1",
        "cases": cases,
        "case_ledger_sha256": normal.digest(normal.wire(cases)),
        "counts": counts,
        "subtests_not_independent_cases": {"passed": 0, "skipped": 0, "failed": 0, "error": 0},
        "fixture_events": [],
        "callbacks": 4,
        "state": "PASS",
        "line_attribution": "NONE_ROUTE_ONLY",
    }
    d = {
        "natural_rc": 0,
        "ledger": ledger,
        "observation": obs,
        "normalized_baseline": baseline,
        "memory_guard": {
            "registered": 2,
            "opens": 2,
            "handles": 2,
            "retired": 2,
            "denied": 0,
            "active": False,
            "pending": False,
            "disk_profile": False,
        },
        "final_source_import_snapshot": [allowed],
    }
    raw = normal.wire(d)
    need(normal.MAX_RECORD_BYTES < len(raw) < MAX)

    def process(b):
        return {
            "natural_rc": 0,
            "group_closed": True,
            "captures_closed": True,
            "source_closed": True,
            "fixture_closed": True,
            "no_sqlite_file": True,
            "effect_controls": 0,
            "result_pin4": pin(b),
        }

    compact, details = parent_route_proof(normal, plan, baseline, reviewed, slot, cr, raw, process(raw))
    rec = normal.parse(compact, normal.MAX_RECORD_BYTES)
    need(
        DIAG_GATE == "ROUTE_ACCEPTED"
        and rec["state"] == "PROFILE"
        and rec["proof"]["counts"] == counts
        and details["case_ledger_sha256"] == ledger["case_ledger_sha256"]
        and details["normalized_observation_pin4"] == pin(normal.wire(obs))
    )

    def refuse(gate, kind):
        d2 = normal.parse(raw, normal.MAX_DOCUMENT_BYTES)
        c = cr
        if kind == "parse":
            b = raw[:-1]
        else:
            if kind == "schema":
                d2["unexpected"] = True
            elif kind == "memory":
                d2["memory_guard"]["opens"] = 3
            elif kind == "slot":
                c = normal.wire({**contract, "entry": "tests/foreign.py"})
            elif kind == "counts":
                d2["ledger"]["counts"]["passed"] = True
            elif kind == "case":
                d2["ledger"]["cases"][0]["id_sha256"] = "f" * 64
            elif kind == "aux":
                d2["ledger"]["subtests_not_independent_cases"]["unknown"] = 0
            elif kind == "imports":
                d2["final_source_import_snapshot"] = [other]
            elif kind == "rows":
                d2["observation"]["files"][1] = observed(basefiles[1], True)
            elif kind == "compact":
                d2["observation"]["schema"] = "invented-wrong-observation"
            b = normal.wire(d2)
        p = process(b)
        if kind == "process":
            p["group_closed"] = False
        try:
            parent_route_proof(normal, plan, baseline, reviewed, slot, c, b, p)
        except (ValueError, TypeError, KeyError, IndexError):
            need(gate == DIAG_GATE)
            return
        raise ValueError("invented-parent-proof-negative-unrefused")

    cases_negative = (
        ("ROUTE_RESULT_PARSE", "parse"),
        ("ROUTE_RESULT_SCHEMA", "schema"),
        ("ROUTE_BASELINE_MEMORY", "memory"),
        ("ROUTE_SLOT", "slot"),
        ("ROUTE_LEDGER_COUNTS", "counts"),
        ("ROUTE_LEDGER_CASES", "case"),
        ("ROUTE_LEDGER_AUX", "aux"),
        ("ROUTE_IMPORTS", "imports"),
        ("ROUTE_ROWS", "rows"),
        ("ROUTE_PROCESS", "process"),
        ("ROUTE_COMPACT", "compact"),
    )
    for gate, kind in cases_negative:
        refuse(gate, kind)
    DIAG_GATE = "NONE"
    return 12


def main():
    global MUTATED, PHASE, DIAG_GATE
    identity, workspace, temp, parent, event_raw, event_ref = identity_env()
    need(
        progress_controls() == 16
        and progress_terminal_controls() == 13
        and ledger_auxiliary_controls() == 15
        and bootstrap_import_controls() == 5
        and bootstrap_audit_controls() == 17
        and bootstrap_mark_controls() == 2
    )
    PHASE = "BOOTSTRAP"
    prod, normal, adapter, refs, review_ref = boot(workspace)
    print(
        "FLITZ_HOSTED_ZIP_MEASURED_BOOTSTRAP PASS loaders=6 import_controls=5 "
        "audit_controls=17 mark_controls=2 held_source=YES",
        flush=True,
    )
    review = parse(review_ref[0])
    PHASE = "BOOTSTRAP_PARENT_PROOF_CONTROLS"
    need(postchild_gate_controls() == 6 and parent_proof_controls(normal) == 12 and child_stdout_controls() == 17)
    PHASE = "BOOTSTRAP_STOCK_PARENT"
    DIAG_GATE = "NONE"
    stock_paths = tuple(adapter.STOCK)
    prod.stock_parent(stock_paths)
    PHASE = "BOOTSTRAP_STOCK_BODY"
    stock = {p: prod.tool.stock_observation(Path(p)) for p in stock_paths}
    observed_stock = {p: {"bytes": v[0][5], "sha256": v[1]} for p, v in stock.items()}
    need(normal.wire(observed_stock) == normal.wire(adapter.STOCK))
    PHASE = "BOOTSTRAP_INTAKE"
    work = temp / ("flitz-python-measured-" + identity["run_id"] + "-1")
    intake = temp / ("flitz-python-measured-static-" + identity["run_id"] + "-1")
    output = temp / ("flitz-python-measured-output-" + identity["run_id"] + "-1")
    need(
        not work.exists()
        and not work.is_symlink()
        and not output.exists()
        and not output.is_symlink()
        and intake.is_dir()
        and intake.resolve(strict=True) == intake
        and sorted(p.name for p in intake.iterdir()) == list(STATIC_FILES)
    )
    PHASE = "BOOTSTRAP_INTAKE_CAPACITY_CONTROLS"
    need(bootstrap_capacity_controls() == 12)
    PHASE = "BOOTSTRAP_INTAKE_CAPACITY_BEFORE"
    bootstrap_capacity(temp, "BEFORE_BIRTH")
    # Exclusive new work birth; never replay an earlier unknown stage.
    PHASE = "BOOTSTRAP_INTAKE_WORK_BIRTH"
    parent_before = stamp(temp.lstat())
    need(stat.S_ISDIR(parent_before[2]) and parent_before[3] == os.geteuid() and parent_before[2] & 0o022 == 0)
    MUTATED = True
    work.mkdir(mode=0o700)
    born = stamp(work.lstat())
    need(
        stat.S_ISDIR(born[2])
        and stat.S_IMODE(born[2]) == 0o700
        and born[3] == os.geteuid()
        and stamp(work.lstat()) == born
        and stamp(temp.lstat())[:5] == parent_before[:5]
    )
    # Once any birth may have occurred, failures remain sticky UNKNOWN79.
    PHASE = "BOOTSTRAP_INTAKE_CAPACITY_AFTER"
    bootstrap_capacity(work, "AFTER_BIRTH")
    need(stamp(work.lstat()) == born)
    PHASE = "CURRENT_NATIVE"
    tree, native = prod.current(workspace, work, "measured-current", identity["head"])
    event = dict(identity, tree=tree)
    parent_row = prod.git(workspace, work, "measured-parent", ["rev-list", "--parents", "-n", "1", "HEAD"])
    need(parent_row == (identity["head"] + " " + parent + "\n").encode())
    doc, manifest_pin = prod.authority(identity, workspace, tree, native)
    native_rows = prod.analyzer.native_rows(native, tree)
    role_by = {x["path"]: x for x in doc["roles"]}
    for n, p in {**ACTORS, **STATIC_HELPERS}.items():
        k = "tools/ci/" + n
        need(role_by[k]["pin4"] == p and role_by[k]["class"] == "maintained")
    need(native_rows[ROUTE_REVIEW.encode()][2] == ROUTE_REVIEW_PIN[2].encode())
    source_parent = owned(Path(__file__))
    parent_role = str(Path(__file__).relative_to(workspace))
    need(role_by[parent_role]["pin4"] == source_parent[1]["pin4"] and role_by[parent_role]["class"] == "maintained")
    workflow, wref = owned(workspace / review["workflow"], review["workflow_pin4"], cap=2 * 1024 * 1024)
    t, tr = template_for(normal, adapter, event, doc, manifest_pin, workflow, review)
    PHASE = "STATIC_ARTIFACT"
    static_refs = {n: owned(intake / n) for n in STATIC_FILES}
    data = {n: v[0] for n, v in static_refs.items()}
    receipt, auth, static = adapter.verify_static(
        normal,
        t,
        event,
        data["coverage.receipt.json"],
        data["authority.json"],
        data["baseline.json"],
        data["coverage.lcov"],
        pin(data["coverage.receipt.json"]),
    )
    need(
        normal.wire(auth) == normal.wire(doc)
        and prod.verify_report(doc, static) == static["totals"]
        and prod.render(doc, static) == data["coverage.lcov"]
    )
    PHASE = "WHEEL_IDENTITY"
    wheel_dir = work / "wheel"
    wheel_dir.mkdir(mode=0o700)
    wheel, qualification = prod.tool.qualify(wheel_dir)
    wheel_dir.chmod(0o500)
    need(normal.wire(qualification) == normal.wire(receipt["qualification"]))
    wheel_ref = owned(wheel, normal.WHEEL_PIN4, cap=1024 * 1024, mode=0o400)
    rejoin_no = 0

    def global_rejoin():
        nonlocal rejoin_no
        rejoin_no += 1
        label = "rejoin-" + str(rejoin_no)
        need(
            prod.current(workspace, work, label, identity["head"]) == (tree, native)
            and prod.authority(identity, workspace, tree, native) == (doc, manifest_pin)
            and prod.git(workspace, work, label + "-parent", ["rev-list", "--parents", "-n", "1", "HEAD"]) == parent_row
        )
        need(
            all(
                owned(HERE / n, p, expected=refs[n][1]["mark"]) == refs[n]
                for n, p in {**ACTORS, **STATIC_HELPERS}.items()
            )
            and owned(workspace / ROUTE_REVIEW, ROUTE_REVIEW_PIN, expected=review_ref[1]["mark"]) == review_ref
            and owned(
                workspace / review["workflow"], review["workflow_pin4"], cap=2 * 1024 * 1024, expected=wref["mark"]
            )
            == (workflow, wref)
            and owned(Path(__file__), expected=source_parent[1]["mark"]) == source_parent
            and owned(Path(event_ref["path"]), event_ref["pin4"], cap=1024 * 1024, expected=event_ref["mark"])
            == (event_raw, event_ref)
            and sorted(p.name for p in intake.iterdir()) == list(STATIC_FILES)
            and all(owned(intake / n, v[1]["pin4"], expected=v[1]["mark"]) == v for n, v in static_refs.items())
            and all(prod.tool.stock_observation(Path(p)) == v for p, v in stock.items())
            and owned(wheel, normal.WHEEL_PIN4, cap=1024 * 1024, mode=0o400, expected=wheel_ref[1]["mark"]) == wheel_ref
        )

    PHASE = "RUNTIME_NEUTRAL"
    DIAG_GATE = "NEUTRAL_STAGE"
    stage, c, rejoin = stage_child(
        prod,
        normal,
        adapter,
        workspace,
        work,
        wheel,
        refs,
        identity,
        doc,
        tree,
        native,
        manifest_pin,
        "NEUTRAL",
        None,
        {},
        global_rejoin,
    )
    neutral_raw, neutral_process = child_run(stage, wheel, c, work, "neutral", rejoin)
    if neutral_raw is None:
        print("FLITZ_HOSTED_ZIP_MEASURED_KNOWN_HOLD phase=NEUTRAL successor=NO", flush=True)
        return 78
    DIAG_GATE = "NEUTRAL_RESULT"
    n = normal.parse(neutral_raw, normal.MAX_RECORD_BYTES)
    actor_pin = ACTORS["flitz_zip_hosted_measured_runtime.py"]
    need(
        normal.wire(n) == normal.wire(adapter.neutral_expected(normal, event, actor_pin))
        and neutral_process["natural_rc"] == 0
        and neutral_process["group_closed"]
        is neutral_process["source_closed"]
        is neutral_process["fixture_closed"]
        is neutral_process["captures_closed"]
        is True
        and neutral_process["effect_controls"] == 18
    )
    runtime = {
        "schema": adapter.RUNTIME,
        "event": event,
        "image": "20261220.41.1",
        "python": "cpython-3.14.4",
        "stock": observed_stock,
        "wheel_pin4": normal.WHEEL_PIN4,
        "supplier_qualification": qualification,
        "static_receipt_pin4": pin(data["coverage.receipt.json"]),
        "neutral_observation_pin4": pin(neutral_raw),
        "neutral_actor_pin4": actor_pin,
        "neutral_fixture_pin4": t["neutral_fixture_pin4"],
        "neutral_natural_rc": 0,
        "neutral_group_closed": True,
        "source_closed": True,
        "profile": False,
        "provider": False,
    }
    runtime_raw = normal.wire(runtime)
    PHASE = "ADMISSION"
    DIAG_GATE = "NONE"
    admission = adapter.admit(
        normal,
        tr,
        pin(tr),
        workflow,
        event,
        data["coverage.receipt.json"],
        data["authority.json"],
        data["baseline.json"],
        data["coverage.lcov"],
        pin(data["coverage.receipt.json"]),
        runtime_raw,
        pin(runtime_raw),
        neutral_raw,
        actor_pin,
    )
    plan = admission["plan"]
    reviewed = admission["reviewed"]
    baseline = exact_baseline(normal, plan, reviewed, static)
    slots = normal.validate_plan(plan, reviewed)
    data_inputs = {
        **data,
        "runtime.json": runtime_raw,
        "neutral.json": neutral_raw,
        "template.json": tr,
        "workflow.raw": workflow,
    }
    records = {}
    processes = {}
    parent_proofs = {}
    active = sorted(k for k, v in slots.items() if v["kind"] in normal.SUPPORT)
    need(active == ["zip-2d82449c5f3318d7fae4"] and slots[active[0]]["expected_registered"] == 9)
    for slot in active:
        PHASE = "ROUTE_" + slot
        DIAG_GATE = "ROUTE_STAGE"
        stage, c, rejoin = stage_child(
            prod,
            normal,
            adapter,
            workspace,
            work,
            wheel,
            refs,
            identity,
            doc,
            tree,
            native,
            manifest_pin,
            "ROUTE",
            slot,
            data_inputs,
            global_rejoin,
        )
        raw, process = child_run(stage, wheel, c, work, slot, rejoin)
        if raw is None:
            print("FLITZ_HOSTED_ZIP_MEASURED_KNOWN_HOLD phase=" + slot + " successor=NO", flush=True)
            return 78
        compact, pr = parent_route_proof(
            normal, plan, baseline, reviewed, slot, admission["contracts"][slot], raw, process
        )
        records[slot] = compact
        processes[slot] = process
        parent_proofs[slot] = pr
    for slot in sorted(set(slots) - set(records)):
        records[slot] = normal.nonprofile_record(
            plan, baseline, reviewed, slot, "UNTRACED_SEPARATE_OWNER_NOT_RUN", "SEPARATE_OWNER_NOT_RUN", None
        )
    PHASE = "NORMALIZED_UNION"
    DIAG_GATE = "NONE"
    approved = {slot: pin(raw) for slot, raw in records.items()}
    report = normal.merge_profiles(plan, baseline, reviewed, records, approved)
    need(
        report["accepted_profiles"] == len(active) == 1
        and report["complete_supported_slots"] is True
        and report["whole_entry_roster_profiled"] is report["whole_slot_roster_profiled"] is report["provider"] is False
        and report["complete_slot_roster"] == len(slots) == 139
        and report["complete_source_roster"] == len(doc["roles"])
    )
    maintained = [x for x in static["files"] if x["class"] == "maintained"]
    obs = {
        x["path"]: {"hit": x["hit"], "arcs": x["branch_observed"]}
        for x in report["files"]
        if x["class"] == "maintained"
    }
    lcov = prod.canonical_lcov(maintained, obs)
    global_rejoin()
    PHASE = "PUBLICATION"
    documents = {
        "coverage.lcov": lcov,
        "normalized.baseline.json": normal.wire(baseline),
        "normalized.report.json": normal.wire(report),
        "compact.records.json": normal.wire(
            {slot: normal.parse(raw, normal.MAX_RECORD_BYTES) for slot, raw in sorted(records.items())}
        ),
        "runtime.json": runtime_raw,
        "neutral.json": neutral_raw,
        "template.json": tr,
        "plan.json": normal.wire(plan),
        "reviewed.json": normal.wire(reviewed),
    }
    actual = {
        "schema": "flitz-ZIP-hosted-CP3144-measured-same-event-normalized-receipt-v1",
        "event": event,
        "parent": parent,
        "static_receipt_pin4": pin(data["coverage.receipt.json"]),
        "static_baseline_pin4": pin(data["baseline.json"]),
        "native_pin4": pin(native),
        "manifest_pin4": manifest_pin,
        "route_review_pin4": ROUTE_REVIEW_PIN,
        "actor_pins": ACTORS,
        "parent_source_pin4": source_parent[1]["pin4"],
        "runtime_qualification_pin4": pin(runtime_raw),
        "neutral_process": neutral_process,
        "route_processes": processes,
        "parent_proofs": parent_proofs,
        "record_pins": approved,
        "artifact_pins": {n: pin(b) for n, b in documents.items()},
        "maintained_totals": report["totals_by_source_class"]["maintained"],
        "test_totals": report["totals_by_source_class"]["test"],
        "complete_slot_roster": len(slots),
        "accepted_profiles": 1,
        "progress_controls": 16,
        "progress_terminal_controls": 13,
        "ledger_auxiliary_controls": 15,
        "bootstrap_import_controls": 5,
        "postchild_gate_controls": 6,
        "parent_proof_controls": 12,
        "child_stdout_controls": 17,
        "whole_project_coverage": False,
        "disk_profile": False,
        "provider": False,
    }
    documents["measured.receipt.json"] = wire(actual)
    need(sum(map(len, documents.values())) <= 32 * 1024 * 1024 and all(0 < len(b) <= MAX for b in documents.values()))
    output.mkdir(mode=0o700)
    for n, b in sorted(documents.items()):
        prod.tool.exclusive(output / n, b)
    need(
        sorted(p.name for p in output.iterdir()) == sorted(documents)
        and all(owned(output / n, pin(b), mode=0o400)[0] == b for n, b in documents.items())
    )
    global_rejoin()
    totals = actual["maintained_totals"]
    print(
        "FLITZ_HOSTED_ZIP_MEASURED PASS routes=1 tests=9 files="
        + str(totals["files"])
        + " hit="
        + str(totals["hit"])
        + " statements="
        + str(totals["lines"])
        + " observed_arcs="
        + str(totals["branches_observed_arcs"])
        + " possible_arcs="
        + str(totals["branches"])
        + " receipt="
        + pin(documents["measured.receipt.json"])[1]
        + " provider=NO whole=NO",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    try:
        result = main()
    except BaseException:
        if MUTATED:
            hard_unknown()
        print("FLITZ_HOSTED_ZIP_MEASURED_PRELAUNCH_HOLD phase=" + PHASE + " successor=NO", flush=True)
        result = 78
    raise SystemExit(result)
