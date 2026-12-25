"""Private same-job DevSkim conservation observer; never changes the legacy scan.

The existing shell runs the scanner and normalizer exactly once, unchanged.
This observer holds independent source/package/install snapshots either side.
Failure is a diagnostic HOLD only, and never an upload or review decision.
"""

from __future__ import annotations

import base64
import contextlib
import hashlib
import json
import os
import re
import resource
import signal
import stat
import struct
import subprocess
import sys
import tempfile
import time
from dataclasses import asdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import devskim_known_hosted_actor as known
import devskim_lossless_sharder as shard
import devskim_package_metadata as package
import devskim_private_receipt as receipt
import devskim_shadow_join as shadow
import devskim_source_geometry as geo

from tools import devskim_scope as scope

HERE = Path(__file__).resolve().parent
REPO_ROOT = HERE.parents[1]
MIB = 1024 * 1024
GIT = Path("/usr/bin/git")
SDK = Path("/usr/share/dotnet")
SDK_GLOBAL = b'{"sdk":{"version":"10.0.405","rollForward":"disable","allowPrerelease":false}}\n'
SDK_VERSION_OUT = b"10.0.405\n"
PROFILE = "tools/devskim_qualification/package_profile.json"
RULES = "tools/devskim_qualification/static_rule_profile.json"
FIELDS = ("text", "eol", "filter", "working-tree-encoding", "ident")
FRAME_CAP = 2 * geo.MAX_TOTAL_BYTES + package.PACKAGE_BYTES + 32 * MIB
META_CAP = 16 * MIB
PHASE = "host"
DEADLINE = None
PHASE_SECONDS = 240


def tick():
    if DEADLINE is not None:
        need(time.monotonic() < DEADLINE)


def need(ok):
    if not ok:
        raise ValueError("fixed private DevSkim observer admission")


def exact_json(raw):
    return json.loads(raw, object_pairs_hook=shard.unique_fields, parse_constant=shard.reject_constant)


def json_bytes(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def pin(raw):
    return [len(raw), hashlib.sha256(raw).hexdigest()]


def stamp(info):
    return [
        info.st_dev,
        info.st_ino,
        info.st_size,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_mtime_ns,
        info.st_ctime_ns,
    ]


def held(path, maximum, *, single=True):
    tick()
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    prior = path.lstat()
    need(stat.S_ISREG(prior.st_mode) and (not single or prior.st_nlink == 1) and 0 <= prior.st_size <= maximum)
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(prior))
        raw = stream.read(prior.st_size + 1)
        need(stamp(os.fstat(stream.fileno())) == stamp(prior))
    need(len(raw) == prior.st_size and stamp(path.lstat()) == stamp(prior))
    tick()
    return raw, stamp(prior)


def write_owned(path, raw):
    tick()
    need(path.parent.resolve(strict=True) == path.parent and type(raw) is bytes)
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600), "wb") as stream:
        need(stream.write(raw) == len(raw))
    need(held(path, len(raw))[0] == raw)


def closed_dir(path):
    info = path.lstat()
    need(
        path.resolve(strict=True) == path
        and stat.S_ISDIR(info.st_mode)
        and info.st_uid == os.geteuid()
        and stat.S_IMODE(info.st_mode) == 0o700
    )


class Git:
    """Fixed stock read-only Git; native identity separate from strong byte hashes."""

    def __init__(self, repo, private):
        self.repo = repo
        self.private = private
        self.cache = {}
        self.calls = 0
        self.tool = held(GIT, 128 * MIB, single=False)
        need(
            GIT.lstat().st_uid == 0
            and not os.access(GIT, os.W_OK)
            and not GIT.lstat().st_mode & 0o022
            and os.access(GIT, os.X_OK)
            and all(not os.access(p, os.W_OK) for p in GIT.parents)
        )
        self.env = {
            "PATH": "/usr/bin:/bin",
            "HOME": str(private / "home"),
            "TMPDIR": str(private / "tmp"),
            "LC_ALL": "C",
            "LANG": "C",
            "GIT_CONFIG_NOSYSTEM": "1",
            "GIT_CONFIG_GLOBAL": "/dev/null",
            "GIT_NO_REPLACE_OBJECTS": "1",
            "GIT_OPTIONAL_LOCKS": "0",
            "GIT_NO_LAZY_FETCH": "1",
            "GIT_TERMINAL_PROMPT": "0",
        }
        need(self.call(["rev-parse", "--show-object-format=storage"]) == b"sha1\n")

    def call(self, args, data=None, *, cap=META_CAP, codes=(0,)):
        # Stock Git only; phase-wide monotonic admission and independently bounded
        # file streams. No child successor after unknown retirement.
        tick()
        need(type(args) is list and all(type(a) is str for a in args) and 0 < cap <= FRAME_CAP)
        self.calls += 1
        need(self.calls <= 50000)
        need(data is None or type(data) is bytes and len(data) <= FRAME_CAP)
        seconds = min(15.0, DEADLINE - time.monotonic()) if DEADLINE is not None else 15.0
        need(seconds > 0)

        def limits():
            resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
            resource.setrlimit(resource.RLIMIT_CPU, (15, 15))
            maximum = max(cap + 1, 4096)
            resource.setrlimit(resource.RLIMIT_FSIZE, (maximum, maximum))

        with (
            tempfile.TemporaryFile(dir=self.private / "tmp") as out,
            tempfile.TemporaryFile(dir=self.private / "tmp") as err,
        ):
            child = subprocess.Popen(
                [str(GIT), "-C", str(self.repo), *args],
                stdin=subprocess.DEVNULL if data is None else subprocess.PIPE,
                stdout=out,
                stderr=err,
                start_new_session=True,
                close_fds=True,
                preexec_fn=limits,
                env=self.env,
            )
            try:
                child.communicate(input=data, timeout=seconds)
            except subprocess.TimeoutExpired:
                if child.poll() is None:
                    with contextlib.suppress(ProcessLookupError):
                        os.killpg(child.pid, signal.SIGKILL)
                try:
                    child.communicate(timeout=5)
                except subprocess.TimeoutExpired:
                    raise ValueError("fixed Git retirement HOLD") from None
                try:
                    os.killpg(child.pid, 0)
                except ProcessLookupError:
                    raise ValueError("fixed Git deadline HOLD") from None
                raise ValueError("fixed Git retirement HOLD") from None
            try:
                os.killpg(child.pid, 0)
            except ProcessLookupError:
                retired = True
            else:
                retired = False
            need(retired and child.returncode in codes)
            out.seek(0)
            err.seek(0)
            raw = out.read(cap + 1)
            need(len(raw) <= cap and not err.read(1))
        tick()
        return raw

    def repeat(self):
        need(held(GIT, 128 * MIB, single=False) == self.tool and not os.access(GIT, os.W_OK))

    def __call__(self, kind, body):
        need(kind == "blob" and type(body) is bytes and len(body) <= geo.MAX_FILE_BYTES)
        # Exact byte identity is used as cache key, avoiding hash-only equality.
        if body not in self.cache:
            result = self.call(["hash-object", "-t", "blob", "--stdin"], body, cap=64)
            need(re.fullmatch(rb"[a-f0-9]{40}\n", result) is not None)
            self.cache[body] = result[:-1].decode("ascii")
        return self.cache[body]


def nul_rows(raw):
    need(type(raw) is bytes and (not raw or raw.endswith(b"\0")))
    return raw[:-1].split(b"\0") if raw else []


def tree_rows(raw):
    rows = {}
    total = 0
    for row in nul_rows(raw):
        header, sep, path = row.partition(b"\t")
        need(sep == b"\t")
        name = path.decode("ascii", "strict")
        parts = header.split()
        need(
            len(parts) == 4
            and parts[0] in (b"100644", b"100755")
            and parts[1] == b"blob"
            and re.fullmatch(rb"[a-f0-9]{40}", parts[2]) is not None
            and re.fullmatch(rb"[0-9]{1,10}", parts[3]) is not None
            and geo.source_path(name)
            and name not in rows
            and len(rows) < geo.MAX_SOURCES
        )
        size = int(parts[3])
        total += size
        need(0 <= size <= geo.MAX_FILE_BYTES and total <= geo.MAX_TOTAL_BYTES)
        rows[name] = (parts[0].decode("ascii"), parts[2].decode("ascii"), size)
    need(rows)
    return rows


def index_rows(raw):
    rows = {}
    for row in nul_rows(raw):
        header, sep, path = row.partition(b"\t")
        pieces = header.split()
        name = path.decode("ascii", "strict")
        need(
            sep == b"\t"
            and len(pieces) == 3
            and pieces[0] in (b"100644", b"100755")
            and re.fullmatch(rb"[a-f0-9]{40}", pieces[1]) is not None
            and pieces[2] == b"0"
            and geo.source_path(name)
            and name not in rows
            and len(rows) < geo.MAX_SOURCES
        )
        rows[name] = tuple(x.decode("ascii") for x in pieces[:2])
    return rows


def attr_rows(raw, names):
    rows = nul_rows(raw)
    need(len(rows) == len(names) * len(FIELDS) * 3)
    output = []
    at = 0
    for name in names:
        values = []
        for field in FIELDS:
            path, key, value = rows[at : at + 3]
            need(path.decode("ascii") == name and key.decode("ascii") == field)
            values.append(value.decode("ascii"))
            at += 3
        output.append(geo.CheckoutPermit(name, *values))
    return tuple(output)


def batch_bodies(raw, names, roster):
    offset = 0
    result = {}
    for name in names:
        _, oid, size = roster[name]
        expected = f"{oid} blob {size}\n".encode("ascii")
        need(raw[offset : offset + len(expected)] == expected)
        offset += len(expected)
        need(offset + size < len(raw) and raw[offset + size : offset + size + 1] == b"\n")
        result[name] = raw[offset : offset + size]
        offset += size + 1
    need(offset == len(raw))
    return result


def source_view(root, native):
    global PHASE
    PHASE = "git-context"
    head = os.environ.get("GITHUB_SHA")
    need(
        type(head) is str
        and re.fullmatch(r"[a-f0-9]{40}", head) is not None
        and head != "0" * 40
        and head == os.environ.get("GITHUB_WORKFLOW_SHA")
        and native.call(["rev-parse", "--verify", "HEAD"]) == (head + "\n").encode()
        and native.call(["remote"]) == b"origin\n"
    )
    remote = native.call(["config", "--get-all", "remote.origin.url"]).decode("ascii").splitlines()
    need(len(remote) == 1 and remote[0] in (shadow.REPOSITORY, shadow.REPOSITORY + ".git"))
    branch = native.call(["symbolic-ref", "--short", "-q", "HEAD"], codes=(0, 1))
    need(branch in (b"", b"main\n"))
    context = shadow.GitContext(
        "strmt7/FlitzZip", "push", "refs/heads/main", head, head, "main" if branch else None, remote[0]
    )
    shadow.expected_provenance(context)
    PHASE = "source-roster"
    roster = tree_rows(native.call(["ls-tree", "-r", "-z", "-l", "--full-tree", "HEAD"]))
    need(index_rows(native.call(["ls-files", "-s", "-z"])) == {k: v[:2] for k, v in roster.items()})
    excluded = set(scope.validate_report_directory(root))
    need(excluded == {k for k in roster if k.startswith("docs/benchmarks/data/")})
    names = sorted(set(roster) - excluded)
    need(names)
    request = b"".join((roster[name][1] + "\n").encode("ascii") for name in names)
    limit = sum(roster[name][2] + 80 for name in names)
    canonical = batch_bodies(native.call(["cat-file", "--batch"], request, cap=limit), names, roster)
    attrs = attr_rows(
        native.call(["check-attr", "-z", "--stdin", *FIELDS], b"".join(n.encode("ascii") + b"\0" for n in names)), names
    )
    checkout, marks = {}, {}
    total = 0
    for name in names:
        b, mark = held(root / name, geo.MAX_FILE_BYTES)
        total += len(b)
        need(total <= geo.MAX_TOTAL_BYTES and bool(mark[3] & 0o111) == (roster[name][0] == "100755"))
        checkout[name], marks[name] = b, mark
    snapshot = shadow.SourceSnapshot(
        tuple(geo.SourceIdentity(name, roster[name][1]) for name in names), canonical, checkout, attrs
    )
    return context, snapshot, marks, sorted(excluded)


def check_assets_observed(path, expected_tools):
    global PHASE
    PHASE = "producer-assets-read"
    _, raw = known.read_role(path, MIB, True)
    PHASE = "producer-assets-json"
    doc = known.strict_json(raw)
    PHASE = "producer-assets-schema"
    known.need(
        type(doc) is dict
        and set(doc) == {"version", "targets", "libraries", "projectFileDependencyGroups"}
        and doc["version"] == 3
        and doc["libraries"] == {}
        and doc["projectFileDependencyGroups"] == {}
    )
    PHASE = "producer-assets-targets"
    targets = doc["targets"]
    known.need(type(targets) is dict and len(targets) == 1)
    target, libs = next(iter(targets.items()))
    PHASE = "producer-assets-target"
    known.need(
        target in ("net10.0/linux-x64", ".NETCoreApp,Version=v10.0/linux-x64") and type(libs) is dict and len(libs) == 1
    )
    identity, lib = next(iter(libs.items()))
    PHASE = "producer-assets-identity"
    known.need(
        identity.casefold() == known.PACKAGE_ID + "/" + known.PACKAGE_VERSION
        and type(lib) is dict
        and set(lib) <= {"type", "packageType", "tools"}
        and lib.get("type") == "package"
    )
    PHASE = "producer-assets-package-type"
    if "packageType" in lib:
        known.need(lib["packageType"] == ["DotnetTool"])
    PHASE = "producer-assets-tools"
    tools = lib.get("tools")
    known.need(type(tools) is dict)
    PHASE = "producer-assets-tool-keys"
    known.need(set(tools) == {"tools/net10.0/any/" + name for name in expected_tools})
    PHASE = "producer-assets-tool-values"
    known.need(all(type(value) is dict and not value for value in tools.values()))


def other_store_scope(path, store, identity):
    # The SDK documents a private .stage subtree. An ordinary file outside
    # the exact admitted installation is still refused, irrespective of name.
    parts = path.relative_to(store).parts
    if len(parts) == 1:
        scope = "root"
    elif parts[0] == ".stage":
        scope = "stage"
    elif parts[0] == known.PACKAGE_ID:
        scope = "same-package"
    else:
        scope = "other-package"
    leaf = parts[-1]
    if leaf in ("project.assets.json", "project.assets.ridpackage.json"):
        role = "assets"
    elif identity == (known.NUPKG_BYTES, known.NUPKG_SHA):
        role = "exact-package"
    elif leaf == known.NUPKG_NAME:
        role = "package-name"
    elif leaf == known.NUPKG_NAME + ".sha512":
        role = "package-hash"
    elif leaf == ".nupkg.metadata":
        role = "package-metadata"
    elif leaf.casefold() == known.PACKAGE_ID + ".nuspec":
        role = "nuspec"
    elif "tools" in parts[:-1]:
        role = "tool-member"
    else:
        role = "other"
    return "producer-install-store-other-store-" + scope + "-" + role


def store_scope(path, toolroot, top, install, identity=None):
    # The exact SDK also defines a RID-specific sibling assets file. Classification
    # never admits it or any extra role; the original install subtree is required.
    if path.is_relative_to(install):
        return "producer-install-store"
    if path == top / "project.assets.ridpackage.json":
        return "producer-install-store-rid-assets"
    if path.is_relative_to(top):
        return "producer-install-store-top-extra"
    if path.is_relative_to(toolroot / ".store"):
        return other_store_scope(path, toolroot / ".store", identity)
    if path.parent == toolroot:
        return "producer-install-store-root-file"
    return "producer-install-store-other-tree"


EXTRA_SCOPE_FIELDS = (
    "scope_rid_assets",
    "scope_top_extra",
    "scope_store_root",
    "scope_store_stage",
    "scope_store_same",
    "scope_store_other",
    "scope_tool_root",
    "scope_other_tree",
)
EXTRA_OTHER_FIELDS = ("other_case_alias", "other_hidden", "other_id_shape", "other_non_id")
EXTRA_VERSION_FIELDS = ("other_version_exact", "other_version_shape", "other_version_other")
EXTRA_JOIN_FIELDS = ("join_path_body", "join_path_only", "join_body_only", "join_neither")
EXTRA_LEAF_FIELDS = (
    "leaf_assets",
    "leaf_metadata",
    "leaf_hash",
    "leaf_nuspec",
    "leaf_package",
    "leaf_tool_member",
    "leaf_lock_cache",
    "leaf_tmp",
    "leaf_json",
    "leaf_binary",
    "leaf_other",
)
EXTRA_STORE_FIELDS = (
    "total",
    *EXTRA_SCOPE_FIELDS,
    *EXTRA_OTHER_FIELDS,
    *EXTRA_VERSION_FIELDS,
    *EXTRA_JOIN_FIELDS,
    *EXTRA_LEAF_FIELDS,
    "exact_package_body",
)


def extra_store_summary(actual, toolroot, top, install, archive_roles):
    # Pure bounded classification of the already held private inventory.
    # A path suffix or byte match is only a diagnostic; neither proves
    # installation authority. No input name, digest, body or snippet leaves.
    need(type(actual) is dict and len(actual) <= 2048)
    need(type(archive_roles) is dict and len(archive_roles) <= 302)
    by_leaf = {}
    known_bodies = set()
    for name, body in archive_roles.items():
        tick()
        parts = known.rel(name).parts
        need(
            type(body) is tuple
            and len(body) == 2
            and type(body[0]) is int
            and body[0] >= 0
            and type(body[1]) is str
            and re.fullmatch(r"[a-f0-9]{64}", body[1]) is not None
        )
        by_leaf.setdefault(parts[-1], []).append((parts, body))
        known_bodies.add(body)
    counts = dict.fromkeys(EXTRA_STORE_FIELDS, 0)
    store = toolroot / ".store"
    shim = toolroot / "devskim"
    for name, identity in actual.items():
        tick()
        path = toolroot / known.rel(name)
        if path == shim or path == top / "project.assets.json" or path.is_relative_to(install):
            continue
        need(
            type(identity) is tuple
            and len(identity) == 2
            and type(identity[0]) is int
            and identity[0] >= 0
            and type(identity[1]) is str
            and re.fullmatch(r"[a-f0-9]{64}", identity[1]) is not None
        )
        counts["total"] += 1
        parts = path.relative_to(toolroot).parts
        if path == top / "project.assets.ridpackage.json":
            scope = "scope_rid_assets"
        elif path.is_relative_to(top):
            scope = "scope_top_extra"
        elif path.is_relative_to(store):
            store_parts = path.relative_to(store).parts
            if len(store_parts) == 1:
                scope = "scope_store_root"
            elif store_parts[0] == ".stage":
                scope = "scope_store_stage"
            elif store_parts[0] == known.PACKAGE_ID:
                scope = "scope_store_same"
            else:
                scope = "scope_store_other"
                first = store_parts[0]
                if first.casefold() == known.PACKAGE_ID:
                    counts["other_case_alias"] += 1
                elif first.startswith("."):
                    counts["other_hidden"] += 1
                elif re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,127}", first):
                    counts["other_id_shape"] += 1
                else:
                    counts["other_non_id"] += 1
                version = store_parts[1] if len(store_parts) >= 3 else ""
                if version == known.PACKAGE_VERSION:
                    counts["other_version_exact"] += 1
                elif re.fullmatch(r"[0-9]{1,9}\.[0-9]{1,9}\.[0-9]{1,9}(?:[-.][A-Za-z0-9.-]{1,64})?", version):
                    counts["other_version_shape"] += 1
                else:
                    counts["other_version_other"] += 1
        elif path.parent == toolroot:
            scope = "scope_tool_root"
        else:
            scope = "scope_other_tree"
        counts[scope] += 1

        matching = tuple(
            body
            for member, body in by_leaf.get(parts[-1], ())
            if len(member) <= len(parts) and parts[-len(member) :] == member
        )
        if identity in matching:
            join = "join_path_body"
        elif matching:
            join = "join_path_only"
        elif identity in known_bodies:
            join = "join_body_only"
        else:
            join = "join_neither"
        counts[join] += 1
        if identity == (known.NUPKG_BYTES, known.NUPKG_SHA):
            counts["exact_package_body"] += 1

        leaf = parts[-1].casefold()
        if leaf in ("project.assets.json", "project.assets.ridpackage.json"):
            kind = "leaf_assets"
        elif leaf == ".nupkg.metadata":
            kind = "leaf_metadata"
        elif leaf.endswith(".nupkg.sha512"):
            kind = "leaf_hash"
        elif leaf.endswith(".nuspec"):
            kind = "leaf_nuspec"
        elif leaf.endswith(".nupkg"):
            kind = "leaf_package"
        elif "tools" in parts[:-1]:
            kind = "leaf_tool_member"
        elif leaf.endswith((".lock", ".cache")):
            kind = "leaf_lock_cache"
        elif leaf.endswith((".tmp", ".temp")):
            kind = "leaf_tmp"
        elif leaf.endswith(".json"):
            kind = "leaf_json"
        elif leaf.endswith((".dll", ".exe", ".so", ".dylib")):
            kind = "leaf_binary"
        else:
            kind = "leaf_other"
        counts[kind] += 1
    return counts


def render_store_extra(counts):
    need(type(counts) is dict and set(counts) == set(EXTRA_STORE_FIELDS))
    need(all(type(v) is int and 0 <= v <= 2048 for v in counts.values()))
    total = counts["total"]
    need(
        sum(counts[k] for k in EXTRA_SCOPE_FIELDS) == total
        and sum(counts[k] for k in EXTRA_OTHER_FIELDS) == counts["scope_store_other"]
        and sum(counts[k] for k in EXTRA_VERSION_FIELDS) == counts["scope_store_other"]
        and sum(counts[k] for k in EXTRA_JOIN_FIELDS) == total
        and sum(counts[k] for k in EXTRA_LEAF_FIELDS) == total
        and counts["exact_package_body"] <= total
    )
    if total == 0:
        return None
    return "DEVSKIM_PRIVATE_STORE_EXTRA state=HOLD " + " ".join(f"{key}={counts[key]}" for key in EXTRA_STORE_FIELDS)


def emit_store_extra(counts):
    line = render_store_extra(counts)
    if line is not None:
        print(line, flush=True)


def check_install_observed(toolroot, sdk, package, projection, archive_roles, nuspec, feed, package_data):
    global PHASE
    PHASE = "producer-install-tool-roster"
    actual = known.inventory(toolroot, 2048, 512 * MIB)
    top = toolroot / ".store" / known.PACKAGE_ID / known.PACKAGE_VERSION
    install = top / known.PACKAGE_ID / known.PACKAGE_VERSION
    entry = install / "tools/net10.0/any/devskim.dll"
    shim = toolroot / "devskim"
    known.need(set(actual) >= {"devskim", (top / "project.assets.json").relative_to(toolroot).as_posix()})
    PHASE = "producer-install-assets"
    check_assets_observed(top / "project.assets.json", projection.closures["net10.0"])
    for tfm, count in (("net10.0", 97), ("net9.0", 97), ("net8.0", 101)):
        PHASE = {
            "net10.0": "producer-install-net10",
            "net9.0": "producer-install-net9",
            "net8.0": "producer-install-net8",
        }[tfm]
        selected = known.inventory(install / "tools" / tfm / "any", 512, 256 * MIB)
        observed = {key: package.BodyPin(*value) for key, value in selected.items()}
        known.need(package.match_installed(projection, tfm, observed) == count)
    PHASE = "producer-install-store"
    emit_store_extra(extra_store_summary(actual, toolroot, top, install, archive_roles))
    for name, identity in actual.items():
        PHASE = "producer-install-store"
        p = toolroot / name
        if p == shim or p == top / "project.assets.json":
            continue
        PHASE = store_scope(p, toolroot, top, install, identity)
        known.need(PHASE == "producer-install-store")
        leaf = p.relative_to(install).as_posix()
        if leaf == known.NUPKG_NAME:
            PHASE = "producer-install-package-body"
            known.need(identity == (known.NUPKG_BYTES, known.NUPKG_SHA))
        elif leaf == known.NUPKG_NAME + ".sha512":
            PHASE = "producer-install-package-hash"
            _, raw = known.read_role(p, 4096, True)
            # SDK ToolPackageDownloader source hashes the nuspec stream for its
            # generated hash role. Do not equate this to the full-package SHA.
            known.need(raw == base64.b64encode(hashlib.sha512(nuspec).digest()))
        elif leaf == ".nupkg.metadata":
            PHASE = "producer-install-package-metadata"
            _, raw = known.read_role(p, 4096, True)
            meta = known.strict_json(raw)
            known.need(
                type(meta) is dict
                and set(meta) == {"version", "contentHash", "source"}
                and meta["version"] == 2
                and meta["source"] == str(feed)
            )
            known.need(meta["contentHash"] == base64.b64encode(hashlib.sha512(package_data).digest()).decode("ascii"))
        elif leaf.casefold() == known.PACKAGE_ID + ".nuspec":
            PHASE = "producer-install-nuspec"
            known.need(identity == known.bytes_id(nuspec))
        else:
            PHASE = "producer-install-package-member"
            known.need(leaf in archive_roles and identity == archive_roles[leaf])
    PHASE = "producer-install-package-body"
    known.need(
        actual[(install / known.NUPKG_NAME).relative_to(toolroot).as_posix()] == (known.NUPKG_BYTES, known.NUPKG_SHA)
    )
    PHASE = "producer-install-shim-template"
    template = known.elf_x64(sdk / "sdk" / known.SDK_VERSION / "AppHostTemplate/apphost")
    PHASE = "producer-install-shim"
    actual_shim = known.elf_x64(shim)
    known.need(actual_shim == known.expected_shim(template, entry, shim))
    known.need(os.access(shim, os.X_OK))
    return actual, entry, shim


def sdk_selection_record(raw):
    value = exact_json(raw)
    need(
        raw == json_bytes(value)
        and type(value) is dict
        and set(value) == {"schema", "version", "dotnet", "global", "feed_config", "package", "directories"}
        and value["schema"] == "flitz-devskim-sdk-selection/1"
        and value["version"] == "10.0.405"
        and value["version"] == known.SDK_VERSION
        and all(
            type(value[name]) is dict and set(value[name]) == {"pin", "stamp"}
            for name in ("dotnet", "global", "feed_config", "package")
        )
        and type(value["directories"]) is dict
        and set(value["directories"]) == {"context", "feed", "cache"}
    )
    return value


def sdk_selection_observed(temp, package_raw, package_mark):
    # The installer uses a separate exact cwd and both version probes are
    # already retired. Read only the fixed private evidence, never its raw
    # command/path text in a public receipt; no new SDK process is started.
    context = temp / "devskim-sdk-context"
    closed_dir(context)

    def names(path, maximum):
        result = set()
        with os.scandir(path) as entries:
            for entry in entries:
                need(len(result) < maximum and entry.name not in result)
                result.add(entry.name)
        return result

    need(names(context, 5) == {"global.json", "pre", "post", "pre.json", "post.json"})

    def private_file(path, maximum):
        row = path.lstat()
        need(row.st_uid == os.geteuid() and stat.S_IMODE(row.st_mode) == 0o600)
        raw, props = held(path, maximum)
        need(stamp(row) == props)
        return raw

    before = private_file(context / "pre.json", 16384)
    after = private_file(context / "post.json", 16384)
    need(before == after)
    value = sdk_selection_record(before)
    dotnet = SDK / "dotnet"
    global_file = context / "global.json"
    feed = temp / "devskim-feed"
    cache = temp / "devskim-packages"
    expected_files = {
        "dotnet": (dotnet, 32 * MIB),
        "global": (global_file, len(SDK_GLOBAL)),
        "feed_config": (feed / "NuGet.Config", 4096),
    }
    for role, (path, maximum) in expected_files.items():
        raw, props = held(path, maximum)
        need(value[role] == {"pin": pin(raw), "stamp": list(props)})
        if role == "global":
            row = path.lstat()
            need(
                raw == SDK_GLOBAL
                and stamp(row) == props
                and row.st_uid == os.geteuid()
                and stat.S_IMODE(row.st_mode) == 0o600
            )
        elif role == "dotnet":
            row = path.lstat()
            need(
                stamp(row) == props
                and row.st_uid == 0
                and not row.st_mode & 0o7022
                and os.access(path, os.X_OK)
                and not os.access(path, os.W_OK)
                and all(not os.access(p, os.W_OK) for p in path.parents)
            )
    need(pin(package_raw) == [known.NUPKG_BYTES, known.NUPKG_SHA])
    need(value["package"] == {"pin": pin(package_raw), "stamp": list(package_mark)})
    dirs = {}
    for name, path in (("context", context), ("feed", feed), ("cache", cache)):
        row = path.lstat()
        need(
            path.resolve(strict=True) == path
            and stat.S_ISDIR(row.st_mode)
            and row.st_uid == os.geteuid()
            and not row.st_mode & 0o022
        )
        dirs[name] = [row.st_dev, row.st_ino, row.st_mode, row.st_uid, row.st_gid]
    need(value["directories"] == dirs)
    for name in ("pre", "post"):
        probe = context / name
        closed_dir(probe)
        need(names(probe, 3) == {"sdk-version.stdout", "sdk-version.stderr", "sdk-version.command.json"})
        need(private_file(probe / "sdk-version.stdout", len(SDK_VERSION_OUT)) == SDK_VERSION_OUT)
        need(private_file(probe / "sdk-version.stderr", 0) == b"")
        command = exact_json(private_file(probe / "sdk-version.command.json", 16384))
        need(
            command["label"] == "sdk-version"
            and command["argv"] == [str(dotnet), "--version"]
            and command["rc"] == 0
            and command["reason"] == "natural"
            and command["retired"] is True
        )
    return value


def package_view(source, temp, native):
    global PHASE
    PHASE = "producer-package"
    toolroot = temp / "devskim"
    feed = temp / "devskim-feed"
    package_path = feed / known.NUPKG_NAME
    raw, mark = held(package_path, package.PACKAGE_BYTES)
    need(pin(raw) == [package.PACKAGE_BYTES, package.PACKAGE_SHA])
    # Profiles come from independently observed canonical Git blobs, not
    # checkout EOL renderings or report-derived metadata.
    embedded = source.canonical[PROFILE]
    rules = source.canonical[RULES]
    projection = package.inspect_package(raw, embedded, native)
    shadow.exact_rule_profile(rules)
    members = package.package_members(raw)
    library = package.read_assembly(members.selected["tools/net10.0/any/Microsoft.DevSkim.dll"])
    language = library.resources["Microsoft.DevSkim.resources.languages.json"].replace(b"\r\n", b"\n")
    geo.languages(language, native)
    PHASE = "producer-install-environment"
    need(os.environ.get("DOTNET_ROOT") == str(SDK))
    PHASE = "producer-install-sdk"
    need(SDK.resolve(strict=True) == SDK)
    PHASE = "producer-sdk-selection"
    sdk_selection = sdk_selection_observed(temp, raw, mark)
    PHASE = "producer-install-archive"
    archive_roles, nuspec = known.package_archive_roles(raw)
    actual, entry, shim = check_install_observed(toolroot, SDK, package, projection, archive_roles, nuspec, feed, raw)
    PHASE = "producer-install-final-inventory"
    observed = {key: package.BodyPin(*value) for key, value in known.inventory(entry.parent, 512, 256 * MIB).items()}
    PHASE = "producer-install-final-match"
    package.match_installed(projection, "net10.0", observed)
    return raw, mark, embedded, rules, language, observed, actual, known.read_role(shim, 16 * MIB), sdk_selection


def framed_bodies(snapshot, package_raw):
    for row in snapshot.roster:
        yield snapshot.canonical[row.path]
        yield snapshot.checkout[row.path]
    yield package_raw


def encode_frames(items):
    body = bytearray()
    for item in items:
        need(type(item) is bytes and len(item) <= geo.MAX_FILE_BYTES and len(body) + 8 + len(item) <= FRAME_CAP)
        body += struct.pack("<Q", len(item))
        body += item
    return bytes(body)


def decode_frames(raw, expected):
    need(type(raw) is bytes and len(raw) <= FRAME_CAP and len(expected) <= 2 * geo.MAX_SOURCES + 1)
    result = []
    offset = 0
    for size, digest in expected:
        need(
            type(size) is int
            and 0 <= size <= geo.MAX_FILE_BYTES
            and offset + 8 + size <= len(raw)
            and struct.unpack_from("<Q", raw, offset)[0] == size
        )
        offset += 8
        data = raw[offset : offset + size]
        offset += size
        need(pin(data) == [size, digest])
        result.append(data)
    need(offset == len(raw))
    return result


def capture(root, temp, native):
    ctx, src, marks, excluded = source_view(root, native)
    pkg, pkg_mark, embedded, rules, language, installed, inventory, shim, sdk_selection = package_view(
        src, temp, native
    )
    options = held(temp / "devskim-options.json", META_CAP)[0]
    need(exact_json(options) == {"Globs": scope.ignore_globs(root)})
    idx = {
        "context": asdict(ctx),
        "sdkSelection": sdk_selection,
        "roster": [asdict(x) for x in src.roster],
        "attrs": [asdict(x) for x in src.attrs],
        "checkoutMarks": marks,
        "excluded": excluded,
        "packageMark": pkg_mark,
        "packageProfile": pin(embedded),
        "ruleProfile": pin(rules),
        "languageProfile": pin(language),
        "installed": {k: asdict(x) for k, x in installed.items()},
        "installRoster": {k: list(x) for k, x in inventory.items()},
        "shim": list(shim),
        "options": pin(options),
        "frames": [pin(b) for b in framed_bodies(src, pkg)],
    }
    native.repeat()
    return idx, ctx, src, pkg, embedded, rules, language, installed


def summary(manifest):
    obj = exact_json(manifest)
    need(
        obj["schema"] == "flitz.devskim-private-lossless-occurrences/1"
        and obj["state"] == "PRIVATE_SEMANTIC_CUSTODY_ONLY"
        and obj["coverage"] == "UNASSESSED"
        and obj["public_upload_authorized"] is False
        and obj["legacy_category_mutation_authorized"] is False
    )
    return {
        "schema": "flitz-devskim-private-aggregate/1",
        "state": "OBSERVED_ONLY",
        "coverage": "UNASSESSED",
        "partition_authorized": False,
        "legacy_upload": "UNCHANGED",
        "raw": obj["raw_findings"],
        "normalized": obj["normalized_findings"],
        "categories": [row["results"] for row in obj["shards"]],
        "scope_totals": obj["bucket_totals"],
        "rule_scope_counts": obj["aggregate"],
    }


def render(value):
    need(
        type(value) is dict
        and set(value)
        == {
            "schema",
            "state",
            "coverage",
            "partition_authorized",
            "legacy_upload",
            "raw",
            "normalized",
            "categories",
            "scope_totals",
            "rule_scope_counts",
        }
    )
    need(
        value["schema"] == "flitz-devskim-private-aggregate/1"
        and value["state"] == "OBSERVED_ONLY"
        and value["coverage"] == "UNASSESSED"
        and value["partition_authorized"] is False
        and value["legacy_upload"] == "UNCHANGED"
    )
    n = value["raw"]
    need(
        type(n) is int and 0 <= n <= shard.MAX_RESULTS and type(value["normalized"]) is int and value["normalized"] == n
    )
    counts, totals, rows = value["categories"], value["scope_totals"], value["rule_scope_counts"]
    need(
        type(counts) is list
        and len(counts) == 8
        and all(type(x) is int and 0 <= x <= shard.MAX_SHARD_RESULTS for x in counts)
        and sum(counts) == n
        and type(totals) is dict
        and set(totals) == set(receipt.BUCKETS)
        and all(type(x) is int and 0 <= x <= n for x in totals.values())
        and sum(totals.values()) == n
        and type(rows) is list
        and len(rows) <= 9 * 154 * 4
    )
    check = {key: 0 for key in receipt.BUCKETS}
    last = None
    for row in rows:
        need(
            type(row) is list
            and len(row) == 4
            and row[0] in check
            and type(row[1]) is str
            and shard.rule_id(row[1])
            and row[2] in ("note", "warning", "error")
            and type(row[3]) is int
            and 0 < row[3] <= n
        )
        key = tuple(row[:3])
        need(last is None or key > last)
        last = key
        check[row[0]] += row[3]
    need(check == totals)
    return value


def main():
    global PHASE, DEADLINE
    need(
        len(sys.argv) == 2
        and sys.argv[1] in ("pre", "post", "render")
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
    )
    os.umask(0o077)
    DEADLINE = time.monotonic() + PHASE_SECONDS
    metadata = os.environ
    need(
        metadata.get("GITHUB_ACTIONS") == "true"
        and metadata.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and metadata.get("RUNNER_OS") == "Linux"
        and metadata.get("RUNNER_ARCH") == "X64"
        and metadata.get("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
        and metadata.get("GITHUB_EVENT_NAME") == "push"
        and metadata.get("GITHUB_REF") == "refs/heads/main"
        and metadata.get("GITHUB_RUN_ATTEMPT") == "1"
        and metadata.get("GITHUB_WORKFLOW_REF")
        == "strmt7/FlitzZip/.github/workflows/security-code-scanning.yml@refs/heads/main"
    )
    root, temp = Path(metadata["GITHUB_WORKSPACE"]), Path(metadata["RUNNER_TEMP"])
    need(
        root == REPO_ROOT == Path.cwd()
        and root.resolve(strict=True) == root
        and temp.resolve(strict=True) == temp
        and not temp.is_relative_to(root)
        and not root.is_relative_to(temp)
    )
    private = temp / "flitz-devskim-private-occurrences"
    mode = sys.argv[1]
    if mode == "render":
        closed_dir(private)
        print(
            "DEVSKIM_PRIVATE_AGGREGATE "
            + json_bytes(render(exact_json(held(private / "public.json", META_CAP)[0]))).decode("ascii").rstrip("\n")
        )
        return 0
    if mode == "pre":
        private.mkdir(mode=0o700)
        for name in ("home", "tmp"):
            (private / name).mkdir(mode=0o700)
    for path in (private, private / "home", private / "tmp"):
        closed_dir(path)
    native = Git(root, private)
    idx, ctx, src, pkg, embedded, rules, language, installed = capture(root, temp, native)
    tick()
    if mode == "pre":
        PHASE = "pre-custody"
        data = encode_frames(framed_bodies(src, pkg))
        idx["frameBody"] = pin(data)
        write_owned(private / "pre-data.bin", data)
        state = json_bytes(idx)
        need(len(state) <= META_CAP)
        write_owned(private / "pre-state.json", state)
        return 0
    PHASE = "post-custody"
    before_state = held(private / "pre-state.json", META_CAP)[0]
    before = exact_json(before_state)
    need(before_state == json_bytes(before))
    data = held(private / "pre-data.bin", FRAME_CAP)[0]
    need(pin(data) == before.pop("frameBody") and json_bytes(before) == json_bytes(idx))
    frames = decode_frames(data, before["frames"])
    need(len(frames) == 2 * len(src.roster) + 1)
    pre_roster = tuple(geo.SourceIdentity(**row) for row in before["roster"])
    pre_attrs = tuple(geo.CheckoutPermit(**row) for row in before["attrs"])
    pre_context = shadow.GitContext(**before["context"])
    pre_installed = {key: package.BodyPin(**row) for key, row in before["installed"].items()}
    pre_source = shadow.SourceSnapshot(
        pre_roster,
        {row.path: frames[2 * i] for i, row in enumerate(pre_roster)},
        {row.path: frames[2 * i + 1] for i, row in enumerate(pre_roster)},
        pre_attrs,
    )
    need(frames[-1] == pkg)
    PHASE = "raw-normalized"
    raw, _ = held(temp / "devskim-raw.sarif", shard.MAX_REPORT_BYTES)
    normalized, _ = held(root / "devskim-results.sarif", shard.MAX_REPORT_BYTES)
    bundle = receipt.shadow_bundle(
        context_before=pre_context,
        context_after=ctx,
        source_before=pre_source,
        source_after=src,
        package_before=frames[-1],
        package_after=pkg,
        embedded_profile=embedded,
        tfm="net10.0",
        installed_before=pre_installed,
        installed_after=installed,
        rule_profile=rules,
        language_profile=language,
        raw=raw,
        normalized=normalized,
        native_git=native,
    )
    tick()
    native.repeat()
    need(
        held(temp / "devskim-raw.sarif", shard.MAX_REPORT_BYTES)[0] == raw
        and held(root / "devskim-results.sarif", shard.MAX_REPORT_BYTES)[0] == normalized
        and held(private / "pre-state.json", META_CAP)[0] == before_state
        and held(private / "pre-data.bin", FRAME_CAP)[0] == data
    )
    PHASE = "private-receipt"
    write_owned(private / "occurrences.json", bundle.manifest)
    write_owned(private / "public.json", json_bytes(render(summary(bundle.manifest))))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (
        OSError,
        ValueError,
        UnicodeError,
        KeyError,
        TypeError,
        IndexError,
        struct.error,
        subprocess.SubprocessError,
        OverflowError,
        RecursionError,
    ):
        print(f"DEVSKIM_PRIVATE_AGGREGATE state=HOLD phase={PHASE} legacy_upload=UNCHANGED", flush=True)
        raise SystemExit(78) from None
