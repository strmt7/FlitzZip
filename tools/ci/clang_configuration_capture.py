"""First-party bounded read-only CMake configuration capture.
A trusted fresh ordinary hosted Linux fixture, not a hostile directory API.
Source/actor/material authorization and actual compiler/report custody separate.
"""

import hashlib
import os
import re
import stat
from pathlib import Path

CAP_JSON = 16 * 1024 * 1024
CAP_TOTAL = 64 * 1024 * 1024
MAX_FILES = 4096
PIN_CMAKE = "4.5.2"


def need(ok, message):
    if not ok:
        raise ValueError(message)


def clean_absolute(value):
    need(
        type(value) is str
        and value.startswith("/")
        and value != "/"
        and not any(c in value for c in ("\n", "\r", "\0", "\\")),
        "absolute path spelling",
    )
    p = Path(value)
    need(str(p) == value and ".." not in p.parts and not value.startswith("//"), "canonical path")
    return p


def regular_directory(p):
    need(p.is_dir() and not p.is_symlink() and p.resolve(strict=True) == p, "ordinary directory")


def relative_leaf(name, pattern):
    need(type(name) is str and re.fullmatch(pattern, name) is not None, "closed reply filename")
    return name


def fd_read(path, cap=CAP_JSON):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as f:
        before = os.fstat(f.fileno())
        need(stat.S_ISREG(before.st_mode) and type(cap) is int and 0 < before.st_size <= cap, "regular bounded reply")
        b = f.read(cap + 1)
        after = os.fstat(f.fileno())

        def identity(s):
            return (s.st_dev, s.st_ino, s.st_size, s.st_mtime_ns, s.st_ctime_ns)

        need(len(b) == before.st_size and identity(before) == identity(after), "stable exact reply bytes")
    return b, identity(before)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def capture(profile, cmake_actor, guard, joiner):
    """Read exactly one actual CMake FileAPI reply set and compile DB.
    The separate caller admits profile roots/compiler/include roles and actor
    identity from actual provision/checkout/material evidence, never JSON alone.
    No Python path import, compiler process, file writes or raw logs.
    """
    need(
        type(profile) is dict and type(cmake_actor) is dict and set(cmake_actor) == {"path", "sha256", "bytes"},
        "external approved actor shape",
    )
    src = clean_absolute(profile["source_root"])
    build = clean_absolute(profile["build_root"])
    regular_directory(src)
    regular_directory(build)
    need(build.parent == src and build.name == "build-portable", "selected ordinary ZIP build role")
    cmake = clean_absolute(cmake_actor["path"])
    need(
        type(cmake_actor["bytes"]) is int
        and 0 < cmake_actor["bytes"] <= 256 * 1024 * 1024
        and type(cmake_actor["sha256"]) is str
        and re.fullmatch(r"[a-f0-9]{64}", cmake_actor["sha256"]) is not None,
        "actor identity",
    )
    need(
        cmake.is_file()
        and not cmake.is_symlink()
        and cmake.resolve(strict=True) == cmake
        and not cmake.is_relative_to(src),
        "approved CMake role",
    )
    actor, actor_stamp = fd_read(cmake, cmake_actor["bytes"])
    need(len(actor) == cmake_actor["bytes"] and sha(actor) == cmake_actor["sha256"], "actual selected CMake actor")
    reply = build / ".cmake/api/v1/reply"
    regular_directory(reply)
    indexes = sorted(p.name for p in reply.glob("index-*.json"))
    need(len(indexes) == 1, "one actual current FileAPI index")
    index_name = relative_leaf(indexes[0], r"index-[A-Za-z0-9_.+-]{1,240}\.json")
    records = {}
    raws = {}
    total = 0

    def obtain(role, path):
        nonlocal total
        need(role not in raws and len(raws) < MAX_FILES, "unique bounded configuration role")
        try:
            b, stamp = fd_read(path)
        except OSError as error:
            raise ValueError("configuration read refused") from error
        total += len(b)
        need(total <= CAP_TOTAL, "aggregate configuration extent")
        need(path.resolve(strict=True) == path, "no redirected configuration role")
        raws[role] = b
        records[role] = {"path": str(path), "bytes": len(b), "sha256": sha(b), "stamp": stamp}
        return b

    index = guard.decode(obtain("index", reply / index_name))
    need(type(index) is dict and type(index.get("cmake")) is dict, "index shape")
    c = index["cmake"]
    version = c.get("version")
    need(
        type(version) is dict
        and version.get("string") == PIN_CMAKE
        and all(type(version.get(k)) is int and version[k] == v for k, v in (("major", 4), ("minor", 5), ("patch", 2))),
        "actual CMake version",
    )
    generator = c.get("generator")
    need(
        type(generator) is dict and generator.get("name") == "Unix Makefiles" and generator.get("multiConfig") is False,
        "actual selected generator",
    )
    need(type(c.get("paths")) is dict and c["paths"].get("cmake") == str(cmake), "index producer path")
    needed = {"codemodel-v2": ("codemodel", 2), "toolchains-v1": ("toolchains", 1)}
    descriptors = index.get("reply")
    objects = index.get("objects")
    need(
        type(descriptors) is dict and set(descriptors) == set(needed) and type(objects) is list and len(objects) == 2,
        "exact FileAPI requests",
    )
    selected = {}
    for role, (kind, major) in needed.items():
        v = descriptors[role]
        need(
            type(v) is dict
            and set(v) == {"kind", "version", "jsonFile"}
            and v["kind"] == kind
            and type(v["version"]) is dict
            and type(v["version"].get("major")) is int
            and v["version"]["major"] == major
            and type(v["version"].get("minor")) is int
            and v["version"]["minor"] >= 0,
            "actual reply descriptor",
        )
        filename = relative_leaf(v["jsonFile"], kind + r"-v[0-9]+-[A-Za-z0-9_.+-]{1,240}\.json")
        need(sum(x == v for x in objects) == 1, "exact object descriptor join")
        selected[role] = obtain(role, reply / filename)
        obj = guard.decode(selected[role])
        need(
            type(obj) is dict and obj.get("kind") == kind and obj.get("version") == v["version"],
            "actual object identity shape",
        )
    cm = guard.decode(selected["codemodel-v2"])
    configs = cm.get("configurations")
    need(
        type(configs) is list
        and len(configs) == 1
        and type(configs[0]) is dict
        and configs[0].get("name") == "Release",
        "selected config",
    )
    descriptors = configs[0].get("targets")
    need(type(descriptors) is list and 0 < len(descriptors) < MAX_FILES - 4, "closed target count")
    targets = {}
    for descriptor in descriptors:
        need(type(descriptor) is dict, "target descriptor")
        filename = relative_leaf(descriptor.get("jsonFile"), r"target-[A-Za-z0-9_.+-]{1,240}\.json")
        need(filename not in targets, "duplicate target file")
        targets[filename] = obtain("target/" + filename, reply / filename)
    commands = obtain("compile_commands", build / "compile_commands.json")
    result = joiner.join(selected["codemodel-v2"], targets, selected["toolchains-v1"], commands, profile, guard)
    need(result.get("state") == "SELECTED_CMAKE_CONFIGURATION_CONSISTENCY_ONLY", "complete selected admission")
    # Full separate re-read before returning immutable role identities. This is
    # not a lock or adversarial same-uid race-proof across later compilation.
    need(sorted(p.name for p in reply.glob("index-*.json")) == indexes, "index roster changed")
    for role, record in records.items():
        b, stamp = fd_read(Path(record["path"]))
        need(stamp == tuple(record["stamp"]) and b == raws[role], "configuration role changed")
    a, stamp = fd_read(cmake, cmake_actor["bytes"])
    need(stamp == actor_stamp and a == actor, "CMake actor changed")
    return {
        "configuration": result,
        "roles": records,
        "aggregate_bytes": total,
        "cmake_actor": cmake_actor,
        "state": "SELECTED_ZIP_CONFIGURATION_SOURCE_CUSTODY_ONLY",
        "repository_coverage": "UNASSESSED",
    }
