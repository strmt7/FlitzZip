"""Exact isolated ordinary controls for the hosted static-custody implementation.

Only the seven independently pinned first-party modules and 34 invented
tests. No coverage collection, supplier acquisition, Git child, SQLite,
profile, external communication or provider upload. Named/held source
custody in the trusted same-job checkout is not a hostile-kernel boundary.
"""

import __future__

import _thread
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
import runpy
import signal
import sqlite3
import ssl
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import types
import unittest
import unittest.mock
import urllib.parse
import urllib.request
import zipfile
import zlib
from pathlib import Path

PINS = {
    "flitz_python_measured_existing": (
        38926,
        "a36e60eac984f4dd271a1c63d6c34623021b885ec9bd307813c82b972e332360",
        "033e1f4ac6d8bdc7fc00e11298c4952a7ce042af",
        "b88a24573c5e44213a5461b8d9ef60256428c30dd2b11c0c12b52ef722f5d620",
    ),
    "flitz_python_static_analyzer": (
        43820,
        "3db2999125d84c8956c5ac644fd386e3ef2074af587191f1cf1766a338249aae",
        "b193cf8ad92f258914c221cc9650c1342b87d50b",
        "17a76455f19741d1518503012b45335efaf4ea4d46fd6007c582c19bbe4c6004",
    ),
    "flitz_zip_hosted_measured_parent": (
        109345,
        "8161fca4b226e964c84eb1eadc7b60e1e53a5f7040cfce5d7366c1070e05ffe0",
        "2efee2a8e15cf260d215042a36dbedb1b4799265",
        "9c83b8737aa132dc70489c209d824ad575230a59fd314179ea7b2632c06df052",
    ),
    "flitz_zip_hosted_measured_runtime": (
        11078,
        "5d5c0ae182a55793f0637a0dbafe91836848fcac17dd1119ac407d6fe7095f50",
        "a1a765ff0f2fd7c5a71fdb7dfe069cb6e305a006",
        "bb6e75e2f78ba83e9f1bf76daebc1226cfc43e447e019d874d529981ac13b8cf",
    ),
    "test_flitz_zip_static_ancestor_custody": (
        5231,
        "4b70a5b9a17394838f6f42cf4ff248862fc0eeee512ec729b7cc6c6cbf84178c",
        "966d2506344b4d00bdf932816ababa828d21ee75",
        "3dbd5fcb2c7357f812d36b703a39d23ca4fa4218538a07a99465bd8cad4bea02",
    ),
    "test_flitz_zip_static_memory_custody": (
        4995,
        "1fb94ecba33435c8a1fcc07da67d1bc8ea9ab1c91453c76b032a63f30490eadf",
        "340069d95c3d4a528d317aeba2568b53348455ea",
        "e9806b4ab1f93e24b92d1bc025dd24be8dc00431d4709c26761109cf388c8d51",
    ),
    "test_flitz_zip_static_parent_custody": (
        10035,
        "db8e840de164ae8c44bae6780b50f7ab1516d04891a05d266052be1dbad4c7f7",
        "f9d94078e3fe3856f3c0548036525f3580f09cfd",
        "8d8862581bb4b435c9527cd57821f7332c25b62045e2369bf0eb5ef3f668c6e2",
    ),
}
TEST_IDS = "f9279eed4e76e951ae0a8b82b446d9a808da70446903bfb72a3165376340c388"
CAP = 16 * 1024 * 1024


def need(condition):
    if not condition:
        raise ValueError("fixed-static-custody-control")


def pin(raw):
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return (
        len(raw),
        hashlib.sha256(raw).hexdigest(),
        hashlib.sha1(framed, usedforsecurity=False).hexdigest(),
        hashlib.sha256(framed).hexdigest(),
    )


def mark(st):
    return (
        st.st_dev,
        st.st_ino,
        st.st_mode,
        st.st_nlink,
        st.st_uid,
        st.st_gid,
        st.st_size,
        st.st_mtime_ns,
        st.st_ctime_ns,
    )


def ancestry(path, expected=None):
    need(type(path) is type(Path("/")) and path.is_absolute() and ".." not in path.parts)
    parts = tuple(reversed(path.parents))
    if expected is not None:
        need(type(expected) is tuple and tuple(row[0] for row in expected) == parts)
    result = []
    for index, part in enumerate(parts):
        m = mark(part.lstat())
        need(stat.S_ISDIR(m[2]) and (expected is None or m == expected[index][1]))
        result.append((part, m))
    return tuple(result)


def original(path, expected_size):
    chain = ancestry(path)
    m = mark(path.lstat())
    need(
        stat.S_ISREG(m[2])
        and m[3] == 1
        and m[4] == os.geteuid()
        and m[2] & 0o022 == 0
        and 0 < m[6] == expected_size <= CAP
    )
    named(path, (chain, m))
    return chain, m


def named(path, admitted):
    chain, m = admitted
    need(ancestry(path, chain) == chain and mark(path.lstat()) == m)


def body(path, admitted, expected):
    named(path, admitted)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    try:

        def join():
            named(path, admitted)
            need(mark(os.fstat(fd)) == admitted[1])

        join()
        need(path.resolve(strict=True) == path)
        join()
        raw = os.pread(fd, expected[0] + 1, 0)
        join()
        need(len(raw) == expected[0] and pin(raw) == expected)
        need(os.pread(fd, expected[0] + 1, 0) == raw and not os.pread(fd, 1, expected[0]))
        join()
    finally:
        os.close(fd)
    named(path, admitted)
    return raw


class HeldModule(importlib.machinery.SourceFileLoader):
    def __init__(self, module, path, raw, owner):
        super().__init__(module, str(path))
        self.raw = raw
        self.owner = owner
        self.code = None
        self.spec = None
        self.module = None

    def get_data(self, path):
        raise ValueError("static-custody-controls-loader-data-refused")

    def exec_module(self, module):
        need(
            self.owner.loading
            and self.module is None
            and type(module) is types.ModuleType
            and type(self.spec) is importlib.machinery.ModuleSpec
            and module.__spec__ is self.spec
            and sys.modules.get(self.name) is module
            and module.__loader__ is self
        )
        self.module = module
        super().exec_module(module)
        need(sys.modules.get(self.name) is module and module.__spec__ is self.spec and module.__loader__ is self)

    def get_code(self, fullname):
        need(fullname == self.name and self.code is None and self.owner.loading)
        self.owner.rejoin()
        self.code = compile(self.raw, self.path, "exec", dont_inherit=True, optimize=0)
        need(type(self.code) is types.CodeType)
        identity = id(self.code)
        need(identity not in self.owner.allowed)
        self.owner.allowed[identity] = self.code
        return self.code


class Owner:
    def __init__(self, root):
        self.paths = {name: root / "tools" / "ci" / (name + ".py") for name in PINS}
        self.admitted = {name: original(p, PINS[name][0]) for name, p in self.paths.items()}
        self.rejoin()
        self.loaders = {
            name: HeldModule(name, p, body(p, self.admitted[name], PINS[name]), self) for name, p in self.paths.items()
        }
        self.rejoin()
        self.allowed = {}
        self.executed = set()
        self.loading = True
        self.probes = 0

    def rejoin(self):
        for name, path in self.paths.items():
            named(path, self.admitted[name])

    def find_spec(self, fullname, path=None, target=None):
        if fullname in self.loaders:
            need(self.loading and path is None and target is None and fullname not in sys.modules)
            loader = self.loaders[fullname]
            need(loader.spec is None and loader.module is None)
            spec = importlib.util.spec_from_file_location(fullname, loader.path, loader=loader)
            need(type(spec) is importlib.machinery.ModuleSpec and spec.name == fullname and spec.loader is loader)
            loader.spec = spec
            return spec
        return None

    def audit(self, event, args):
        if event in ("subprocess.Popen", "os.exec", "os.system", "socket.__new__", "sqlite3.connect"):
            raise ValueError("static-custody-controls-external-operation")
        if event == "flitz.static.custody.probe":
            need(self.loading and self.probes == 0 and args == ())
            self.probes += 1
        if self.loading and event == "exec":
            need(type(args) is tuple and len(args) == 1 and type(args[0]) is types.CodeType)
            code = args[0]
            identity = id(code)
            need(self.allowed.get(identity) is code and identity not in self.executed)
            self.executed.add(identity)

    def verify_modules(self):
        need(len(self.executed) == len(self.allowed) == len(self.loaders) == 7)
        for name, loader in self.loaders.items():
            module = sys.modules.get(name)
            need(
                type(module) is types.ModuleType
                and module is loader.module
                and module.__name__ == name
                and module.__loader__ is loader
                and module.__spec__ is loader.spec
                and type(loader.spec) is importlib.machinery.ModuleSpec
                and loader.spec.loader is loader
                and module.__file__ == module.__spec__.origin == loader.path
                and self.allowed.get(id(loader.code)) is loader.code
                and id(loader.code) in self.executed
            )
        self.rejoin()


def control_suite():
    from test_flitz_zip_static_ancestor_custody import AncestorCustody
    from test_flitz_zip_static_memory_custody import MemoryControls
    from test_flitz_zip_static_parent_custody import ParentCustody

    tests = []
    for cls in (AncestorCustody, MemoryControls, ParentCustody):
        need(type(cls) is type and issubclass(cls, unittest.TestCase))
        tests.extend(cls(name) for name in unittest.defaultTestLoader.getTestCaseNames(cls))
    ids = sorted(case.id() for case in tests)
    need(len(ids) == len(set(ids)) == 34)
    need(hashlib.sha256(("\n".join(ids) + "\n").encode("ascii")).hexdigest() == TEST_IDS)
    return unittest.TestSuite(tests)


def preload_identity():
    modules = (
        __future__,
        _thread,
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
        runpy,
        signal,
        sqlite3,
        ssl,
        stat,
        struct,
        subprocess,
        sys,
        tarfile,
        tempfile,
        threading,
        time,
        types,
        unittest,
        unittest.mock,
        urllib.parse,
        urllib.request,
        zipfile,
        zlib,
    )
    need(all(type(module) is types.ModuleType and sys.modules.get(module.__name__) is module for module in modules))


def main():
    preload_identity()
    need(
        sys.implementation.name == "cpython"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.executable == "/usr/bin/python3.14"
        and sys.platform == "linux"
        and sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1
        and sys.flags.optimize == 0
    )
    need(
        not any(
            k.startswith(("COVERAGE_", "ACTIONS_ID_TOKEN_REQUEST_"))
            or k in ("GITHUB_TOKEN", "GH_TOKEN", "CODECOV_TOKEN")
            for k in os.environ
        )
    )
    root = Path(os.environ["GITHUB_WORKSPACE"])
    run_temp = Path(os.environ["RUNNER_TEMP"])
    need(
        root == Path.cwd()
        and root.is_absolute()
        and run_temp.is_absolute()
        and not root.is_relative_to(run_temp)
        and not run_temp.is_relative_to(root)
    )
    need(str(root) not in sys.path and str(root / "tools" / "ci") not in sys.path)
    need(not set(PINS) & set(sys.modules))
    temp_chain = ancestry(run_temp)
    temp_mark = mark(run_temp.lstat())
    need(stat.S_ISDIR(temp_mark[2]) and temp_mark[4] == os.geteuid() and run_temp.resolve(strict=True) == run_temp)
    named(run_temp, (temp_chain, temp_mark))
    tempfile.tempdir = str(run_temp)
    owner = Owner(root)
    sys.addaudithook(owner.audit)
    sys.audit("flitz.static.custody.probe")
    need(owner.probes == 1)
    sys.meta_path.insert(0, owner)
    try:
        import flitz_python_measured_existing
        import flitz_python_static_analyzer
        import flitz_zip_hosted_measured_parent
        import flitz_zip_hosted_measured_runtime

        need(
            all(
                type(m) is types.ModuleType
                for m in (
                    flitz_python_measured_existing,
                    flitz_python_static_analyzer,
                    flitz_zip_hosted_measured_parent,
                    flitz_zip_hosted_measured_runtime,
                )
            )
        )
        suite = control_suite()
        owner.verify_modules()
    finally:
        owner.loading = False
        need(sys.meta_path[0] is owner)
        sys.meta_path.pop(0)
    need(sys.gettrace() is None and sys.getprofile() is None)
    result = unittest.TextTestRunner(stream=io.StringIO(), verbosity=0).run(suite)
    need(
        result.testsRun == 34
        and result.wasSuccessful()
        and not result.skipped
        and not result.expectedFailures
        and not result.unexpectedSuccesses
    )
    owner.verify_modules()
    need(sys.gettrace() is None and sys.getprofile() is None)
    print("FLITZ_ZIP_STATIC_CUSTODY_CONTROLS PASS tests=34 measured=NO provider=NO", flush=True)


if __name__ == "__main__":
    try:
        main()
    except BaseException:
        try:
            print("FLITZ_ZIP_STATIC_CUSTODY_CONTROLS UNKNOWN no_successor=YES", flush=True)
        finally:
            os._exit(79)
