"""Shared direct ordinary-script current-process branch measurement core.

This module is a source-only candidate. A separate exact event owner qualifies
the runtime, signed pure wheel, source/fixture custody, process and output
closure. It does not activate a workflow, install a package, ship a SQLite
profile, assert kernel isolation, or grant authority to arbitrary tests.
"""

import _thread
import hashlib
import os
import re
import runpy
import sqlite3
import sys
import threading
import types
import unittest
from pathlib import Path


class MeasureHold(ValueError):
    """Known source or reporting precondition refusal."""


class MeasureUnknown(RuntimeError):
    """Trace custody was not established or changed; no profile successor."""


def need(ok):
    if not ok:
        raise MeasureHold("ordinary-measured-source-contract")


def direct_contract(normal, plan, reviewed, raw, approved_pin):
    """Only an independently held whole existing script contract is eligible."""
    slots = normal.validate_plan(plan, reviewed)
    need(
        type(raw) is bytes
        and 0 < len(raw) <= normal.MAX_RECORD_BYTES
        and normal.pin_ok(approved_pin)
        and approved_pin[0] == len(raw)
        and normal.pin4(raw) == approved_pin
    )
    doc = normal.parse(raw, normal.MAX_RECORD_BYTES)
    keys = {
        "schema",
        "identity",
        "slot_id",
        "entry",
        "entry_pin4",
        "argv",
        "tests",
        "expected_skipped",
        "workflow",
        "workflow_pin4",
        "ordinary_command",
        "ordinary_job",
        "ordinary_line",
        "source_contract_pin4",
        "source_dependencies",
    }
    need(
        type(doc) is dict
        and set(doc) == keys
        and doc["schema"] == "flitz-hosted-existing-ordinary-direct-script-contract-v1"
    )
    need(
        normal.wire(doc["identity"]) == normal.wire(plan["identity"])
        and type(doc["slot_id"]) is str
        and doc["slot_id"] in slots
    )
    slot = slots[doc["slot_id"]]
    need(
        slot["kind"] in {"UNITTEST_SCRIPT", "EMBEDDED_UNITTEST_SELFTEST"}
        and slot["entry_path"] == doc["entry"]
        and normal.path_ok(doc["entry"])
        and slot["entry_contract_pin4"] == approved_pin
    )
    (role,) = [r for r in plan["inventory"] if r["path"] == doc["entry"]]
    need(
        doc["entry_pin4"] == role["pin4"]
        and normal.pin_ok(doc["entry_pin4"])
        and normal.pin_ok(doc["workflow_pin4"])
        and normal.pin_ok(doc["source_contract_pin4"])
    )
    need(
        type(doc["workflow"]) is str
        and re.fullmatch(r"\.github/workflows/[A-Za-z0-9._-]{1,120}\.ya?ml", doc["workflow"])
        and ".." not in doc["workflow"]
        and type(doc["ordinary_line"]) is int
        and 0 < doc["ordinary_line"] <= 100000
        and type(doc["ordinary_job"]) is str
        and re.fullmatch(r"[a-zA-Z0-9._-]{1,128}", doc["ordinary_job"])
        and type(doc["ordinary_command"]) is str
        and 0 < len(doc["ordinary_command"]) <= 4096
    )
    # No arbitrary command is executed here. The exact preregistered ordinary
    # source line and command are held by the independent event owner.
    need(type(doc["argv"]) is list and doc["argv"] in ([], ["--self-test"]))
    need((slot["kind"] == "EMBEDDED_UNITTEST_SELFTEST") == (doc["argv"] == ["--self-test"]))
    deps = doc["source_dependencies"]
    all_paths = {r["path"] for r in plan["inventory"]}
    need(
        type(deps) is list
        and all(normal.path_ok(x) and x in all_paths and x != doc["entry"] for x in deps)
        and deps == sorted(set(deps))
    )
    ids = doc["tests"]
    need(
        type(ids) is list
        and all(type(x) is str and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*\.test_[A-Za-z0-9_]+", x) for x in ids)
        and ids == sorted(set(ids))
        and len(ids) == slot["expected_registered"]
        and type(doc["expected_skipped"]) is int
        and doc["expected_skipped"] == slot["expected_skipped"]
    )
    return doc


def flatten(suite):
    if isinstance(suite, unittest.TestCase):
        yield suite
    else:
        need(type(suite) is unittest.TestSuite)
        for child in suite:
            yield from flatten(child)


def run_exact_script(source, route, ledger):
    # Same ordinary script or --self-test entry; no method selection. The
    # script directory and argv correspond to the ordinary script invocation.
    need(isinstance(source, Path) and source.is_absolute() and Path.cwd() == source)
    entry = source / route["entry"]
    argv0 = list(sys.argv)
    path0 = list(sys.path)
    runner0 = unittest.TextTestRunner
    runner_module0 = unittest.runner.TextTestRunner
    need(runner0 is runner_module0 and not sys.getprofile())
    observed = []
    expected = tuple("__main__." + x for x in route["tests"])

    class WholeRunner(runner0):
        def run(self, suite):
            need(not observed and self.failfast is False and self.buffer is False)
            tests = tuple(flatten(suite))
            ids = tuple(sorted(unittest.TestCase.id(test) for test in tests))
            need(
                ids == expected
                and len(tests) == len(expected)
                and all(type(test).__module__ == "__main__" for test in tests)
            )
            result = ledger.ParentLedger((route["entry"],), ((route["entry"], "__main__", tests),))
            result.startTestRun()
            suite(result)
            result.stopTestRun()
            observed.append(result.finish())
            return result

    unittest.TextTestRunner = unittest.runner.TextTestRunner = WholeRunner
    sys.argv = [str(entry), *route["argv"]]
    sys.path.insert(0, str(entry.parent))
    try:
        try:
            runpy.run_path(str(entry), run_name="__main__")
            rc = 0
        except SystemExit as exc:
            need(type(exc.code) in (bool, int) and 0 <= int(exc.code) <= 255 and int(exc.code) != 79)
            rc = int(exc.code)
    finally:
        unittest.TextTestRunner = runner0
        unittest.runner.TextTestRunner = runner_module0
        sys.argv = argv0
        sys.path[:] = path0
    need(len(observed) == 1)
    result = observed[0]
    counts = result["counts"]
    n = len(expected)
    if rc or result["state"] != "PASS" or counts["registered"] != n or counts["started"] != n:
        return rc if rc else 78, result
    need(
        counts["skipped"] == route["expected_skipped"]
        and counts["passed"] == n - route["expected_skipped"]
        and all(counts[k] == 0 for k in ("failed", "error", "expected_failure", "unexpected_success", "not_run"))
        and result["fixture_events"] == []
    )
    need(
        {r["id_sha256"] for r in result["cases"]} == {hashlib.sha256(x.encode("ascii")).hexdigest() for x in expected}
        and len(result["cases"]) == n
        and all(r["started"] is True and r["state"] in ("PASS", "SKIP") for r in result["cases"])
    )
    return 0, result


def qualified_runtime(plan, package, wheel):
    # The independent owner holds the exact signed wheel and the same-event
    # runtime qualification before this call. No acquisition or installation.
    python = "cpython-" + ".".join(str(x) for x in sys.version_info[:3])
    need(
        sys.implementation.name == "cpython"
        and plan["identity"]["python"] == python
        and isinstance(wheel, Path)
        and wheel.is_absolute()
        and wheel.name == "coverage-7.18.1-py3-none-any.whl"
    )
    origin = str(wheel) + "/coverage/__init__.py"
    need(
        sys.modules.get("coverage") is package
        and package.__version__ == "7.18.1"
        and package.__file__ == origin
        and package.__spec__ is not None
        and package.__spec__.origin == origin
    )


def source_joins(normal, plan, analyser, source, inventory, source_snapshot):
    need(
        source == analyser.ROOT
        and type(inventory) is dict
        and list(inventory) == sorted(inventory) == [r["path"] for r in plan["inventory"]]
    )
    analyser.source_snapshot_shape(inventory, source_snapshot)
    for ref in plan["inventory"]:
        name = ref["path"]
        item = inventory[name]
        need(
            item["bytes"] == ref["pin4"][0]
            and item["sha256"] == ref["pin4"][1]
            and item["class"] == ref["class"]
            and item["physical_lines"] == ref["physical_lines"]
        )
        sha, raw, mark = analyser.source_held(name, item, source_snapshot)
        need(sha == ref["pin4"][1] and normal.pin4(raw) == ref["pin4"] and mark == source_snapshot[1][name])


MEMORY_URI = re.compile(
    r"file:coverage-[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}\?mode=memory&cache=shared"
)


def memory_uri_allowed(value, owner, no_disk):
    return (
        no_disk is True
        and type(value) is str
        and type(owner) is str
        and value == owner
        and MEMORY_URI.fullmatch(owner) is not None
    )


def original_output_empty(analyser, output, original):
    need(
        type(analyser) is types.ModuleType
        and analyser.__name__ == "flitz_python_static_analyzer"
        and type(original) is tuple
        and len(original) == 2
    )
    mark, ancestors = original
    need(analyser.mark_shape(mark))
    analyser.ancestor_shape(output, ancestors)
    analyser.directory(output, False, original=mark, original_ancestors=ancestors)
    with os.scandir(output) as entries:
        need(next(entries, None) is None)
    analyser.directory(output, False, original=mark, original_ancestors=ancestors)
    return True


class MemoryCustody:
    """One exact pinned coverage.py 7.18.1 in-memory data owner at a time."""

    def __init__(self, package, wheel, private_output, analyser, original_output):
        need(
            isinstance(wheel, Path)
            and wheel.is_absolute()
            and isinstance(private_output, Path)
            and private_output.is_absolute()
        )
        need(original_output_empty(analyser, private_output, original_output))
        module = sys.modules.get("coverage.sqldata")
        need(
            type(module) is types.ModuleType
            and vars(module).get("__file__") == str(wheel) + "/coverage/sqldata.py"
            and vars(module).get("CoverageData") is package.CoverageData
            and package.__file__ == str(wheel) + "/coverage/__init__.py"
            and package.__version__ == "7.18.1"
        )
        sql = sys.modules.get("coverage.sqlitedb")
        need(
            type(sql) is types.ModuleType
            and vars(sql).get("__file__") == str(wheel) + "/coverage/sqlitedb.py"
            and vars(sql).get("sqlite3") is sqlite3
            and vars(module).get("SqliteDb") is vars(sql).get("SqliteDb")
        )
        self.dbtype = vars(sql)["SqliteDb"]
        self.connect_code = self.dbtype._connect.__code__
        need(
            type(self.dbtype) is type
            and self.dbtype.__module__ == "coverage.sqlitedb"
            and self.dbtype.__qualname__ == "SqliteDb"
            and type(self.connect_code) is types.CodeType
        )
        self.handle_type = sqlite3.Connection
        self.tid = threading.get_ident()
        self.pending = None
        self.db = None
        self.handle = None
        self.opens = 0
        self.handles = 0
        self.package = package
        self.never_path = private_output / ".never-created-profile"
        self.output = private_output
        self.output_analyser = analyser
        self.output_original = original_output
        self.active = None
        self.used = set()
        self.retired = 0
        self.denied = 0
        self.probes = 0
        self.unknown = False
        self.installed = False

    def refuse(self):
        self.denied += 1
        self.unknown = True
        raise MeasureUnknown("memory-profile-authority-refused")

    def require_empty(self):
        try:
            need(self.never_path == self.output / ".never-created-profile")
            need(original_output_empty(self.output_analyser, self.output, self.output_original))
        except BaseException:
            self.refuse()
        return True

    def audit(self, event, args):
        if event == "flitz.measure.memory_boundary_probe":
            if self.probes:
                self.refuse()
            self.probes += 1
        elif event in ("sqlite3.connect", "sqlite3.connect/handle"):
            self.connection_event(event, args, sys._getframe(1))

    def connection_event(self, event, args, frame):
        # Exact CPython 3.14.4 native audit events occur inside the one
        # reviewed SqliteDb._connect call, before open and before return.
        if (
            self.active is None
            or self.unknown
            or type(args) is not tuple
            or len(args) != 1
            or type(frame) is not types.FrameType
        ):
            self.refuse()
        cov, data, uri = self.active
        db = frame.f_locals.get("self")
        if (
            frame.f_code is not self.connect_code
            or type(db) is not self.dbtype
            or threading.get_ident() != self.tid
            or cov._data is not data
            or cov._no_disk is not True
            or data._filename != uri
            or type(data._dbs) is not dict
            or set(data._dbs) != {self.tid}
            or data._dbs[self.tid] is not db
            or db.filename != uri
            or db.no_disk is not True
            or db.read_only is not False
            or db.con is not None
        ):
            self.refuse()
        if event == "sqlite3.connect":
            if (
                self.pending is not None
                or self.db is not None
                or self.handle is not None
                or not memory_uri_allowed(args[0], uri, data._no_disk)
            ):
                self.refuse()
            self.pending = (db, uri, frame)
            self.opens += 1
        elif event == "sqlite3.connect/handle":
            if (
                self.pending is None
                or self.pending[0] is not db
                or self.pending[1] != uri
                or self.pending[2] is not frame
                or type(args[0]) is not self.handle_type
                or self.db is not None
                or self.handle is not None
            ):
                self.refuse()
            self.pending = None
            self.db = db
            self.handle = args[0]
            self.handles += 1
        else:
            self.refuse()

    def install(self):
        need(not self.installed and self.active is None and not self.unknown and self.probes == 0)
        sys.addaudithook(self.audit)
        sys.audit("flitz.measure.memory_boundary_probe")
        need(self.probes == 1)
        self.installed = True

    def register(self, cov):
        if not (
            self.installed
            and self.active is None
            and not self.unknown
            and self.denied == 0
            and self.pending is None
            and self.db is None
            and self.handle is None
            and self.opens == self.handles
            and type(cov) is self.package.Coverage
            and cov._no_disk is True
            and cov._started is False
        ):
            self.refuse()
        try:
            data = cov.get_data()
        except BaseException:
            self.unknown = True
            raise MeasureUnknown("memory-profile-registration-ambiguous") from None
        if not (
            type(data) is self.package.CoverageData
            and cov._data is data
            and data._no_disk is True
            and memory_uri_allowed(data._filename, data._filename, data._no_disk)
            and data._filename not in self.used
            and type(data._dbs) is dict
            and data._dbs == {}
            and data.measured_files() == set()
        ):
            self.refuse()
        uri = data._filename
        self.active = (cov, data, uri)
        self.used.add(uri)
        return data

    def check(self, cov):
        if self.active is None or self.unknown:
            self.refuse()
        current, data, uri = self.active
        if not (
            current is cov
            and cov._data is data
            and cov._no_disk is True
            and type(data) is self.package.CoverageData
            and memory_uri_allowed(data._filename, uri, data._no_disk)
            and type(data._dbs) is dict
            and self.pending is None
            and self.opens == self.handles
            and threading.get_ident() == self.tid
        ):
            self.refuse()
        return data

    def retire(self, cov):
        data = self.check(cov)
        if cov._started is not False:
            self.refuse()
        if self.db is None:
            if self.handle is not None or data._dbs != {}:
                self.refuse()
        elif (
            type(self.db) is not self.dbtype
            or type(self.handle) is not self.handle_type
            or data._dbs != {self.tid: self.db}
            or self.db.con is not self.handle
            or self.db.nest != 0
        ):
            self.refuse()
        try:
            # Pinned 7.18.1 sqldata.close(force=True) closes each DB and only
            # then empties _dbs. Leave the ownership sticky on any failure.
            data.close(force=True)
        except BaseException:
            self.unknown = True
            raise MeasureUnknown("memory-profile-retirement-ambiguous") from None
        if (
            data._dbs != {}
            or (self.db is not None and self.db.con is not None)
        ):
            self.refuse()
        self.require_empty()
        self.check(cov)
        self.db = None
        self.handle = None
        self.active = None
        self.retired += 1

    def complete(self, count):
        need(type(count) is int and count > 0)
        if not (
            self.installed
            and self.active is None
            and not self.unknown
            and self.denied == 0
            and self.pending is None
            and self.db is None
            and self.handle is None
            and self.opens == self.handles
            and self.opens <= count
            and self.retired == count == len(self.used)
        ):
            self.refuse()
        self.require_empty()


def configured_coverage(package, source, memory):
    need(package.__version__ == "7.18.1" and isinstance(source, Path) and source.is_absolute())
    cov = package.Coverage(
        data_file=None, config_file=False, branch=True, timid=True, source_dirs=[str(source)], data_suffix=False
    )
    cov.set_option("run:data_file", str(memory.never_path))
    cov.set_option("report:include_namespace_packages", True)
    cov.clear_exclude()
    cov.clear_exclude("partial")
    need(
        cov.get_option("run:branch") is True
        and cov.get_option("run:timid") is True
        and cov.get_option("report:include_namespace_packages") is True
        and cov._no_disk is True
    )
    memory.register(cov)
    return cov


def normalized_static(normal, plan, reviewed, package, analyser, source, inventory, source_snapshot, wheel, memory):
    """Empty genuine reporter universe on this exact measured runtime."""
    normal.validate_plan(plan, reviewed)
    need(sys.gettrace() is None and not sys.getprofile())
    qualified_runtime(plan, package, wheel)
    source_joins(normal, plan, analyser, source, inventory, source_snapshot)
    cov = configured_coverage(package, source, memory)
    data = memory.check(cov)
    data.add_arcs({})
    rows = analyser.analyse(cov, inventory, source_snapshot)
    need(len(rows) == len(plan["inventory"]))
    files = []
    for row, ref in zip(rows, plan["inventory"], strict=True):
        need(row["path"] == ref["path"] and row["sha256"] == ref["pin4"][1] and row["class"] == ref["class"])
        need(
            row["trace_measured"] is False
            and row["explicit_zero_hit"] is True
            and not any(
                row[k]
                for k in (
                    "hit",
                    "trace",
                    "statement_trace",
                    "raw_arcs",
                    "normalized_arcs",
                    "branch_executed_arcs",
                    "excluded",
                )
            )
        )
        possible = sorted({tuple(a) for a in row["branch_missing_arcs"] + row["branch_exempt_arcs"]})
        file = {
            **ref,
            "statements": row["statements"],
            "branch_arcs": [list(a) for a in possible],
            "no_branch": row["branch_reporter_no_branch"],
        }
        need(normal.verify_row(file, row) == (set(), set(), False))
        files.append(file)
    baseline = {
        "schema": normal.BASELINE,
        "identity": plan["identity"],
        "plan_sha256": normal.digest(normal.wire(plan)),
        "files": files,
    }
    normal.validate_baseline(plan, baseline, reviewed)
    source_joins(normal, plan, analyser, source, inventory, source_snapshot)
    memory.retire(cov)
    return baseline


def static_parity(normal, plan, reviewed, baseline, static_raw, approved_static_pin):
    """Exact actual-hosted CPython 3.14.4 static reporter geometry only."""
    normal.validate_baseline(plan, baseline, reviewed)
    need(
        type(static_raw) is bytes
        and 0 < len(static_raw) <= normal.MAX_DOCUMENT_BYTES
        and normal.pin_ok(approved_static_pin)
        and approved_static_pin[0] == len(static_raw)
        and normal.pin4(static_raw) == approved_static_pin
    )
    static = normal.parse(static_raw, normal.MAX_DOCUMENT_BYTES)
    identity = plan["identity"]
    keys = {
        "schema",
        "repo",
        "head",
        "tree",
        "scope",
        "authority_sha256",
        "native_pin4",
        "tool",
        "files",
        "metadata_only",
        "complete_classified_tracked_python_inventory",
        "complete_maintained_test_python_static_mapping",
        "complete_all_tracked_python_static_mapping",
        "tracked_python_roles",
        "mapped_maintained_test_roles",
        "metadata_only_nonmaintained_roles",
        "source_execution",
        "source_import",
        "test_execution",
        "profile",
        "provider",
        "native_scope",
        "whole_project_coverage",
        "totals",
        "neutral_only_controls",
    }
    expected_tool = {
        "name": "coverage.py",
        "python": "CPython 3.14.4",
        "version": "7.18.1",
        "wheel_bytes": normal.WHEEL_PIN4[0],
        "wheel_sha256": normal.WHEEL_PIN4[1],
        "branch_semantics": "COVERAGE_7_18_1_REPORTER_TRANSLATED_ARCS",
    }
    need(
        type(static) is dict
        and set(static) == keys
        and static["schema"] == "flitz-hosted-python-static-denominator-observed-v1"
        and static["scope"] == "CURRENT_TRACKED_PYTHON"
        and identity["python"] == "cpython-3.14.4"
        and identity["runner_image"] == "20261220.41.1"
        and normal.wire(static["tool"]) == normal.wire(expected_tool)
        and normal.hash_ok(static["authority_sha256"])
        and normal.pin_ok(static["native_pin4"])
        and static["repo"] == identity["repo"].removeprefix("strmt7/")
        and static["head"] == identity["head"]
        and static["tree"] == identity["tree"]
        and static["complete_classified_tracked_python_inventory"] is True
        and static["complete_maintained_test_python_static_mapping"] is True
        and static["complete_all_tracked_python_static_mapping"] is True
        and static["metadata_only"] == []
        and type(static["metadata_only_nonmaintained_roles"]) is int
        and static["metadata_only_nonmaintained_roles"] == 0
        and type(static["neutral_only_controls"]) is int
        and static["neutral_only_controls"] == 0
        and type(static["tracked_python_roles"]) is int
        and type(static["mapped_maintained_test_roles"]) is int
        and static["tracked_python_roles"] == static["mapped_maintained_test_roles"] == len(baseline["files"])
        and all(
            static[k] is False
            for k in (
                "source_execution",
                "source_import",
                "test_execution",
                "profile",
                "provider",
                "native_scope",
                "whole_project_coverage",
            )
        )
    )
    need(type(static["files"]) is list and len(static["files"]) == len(baseline["files"]))
    totals = {
        c: dict.fromkeys(
            (
                "roles",
                "mapped_roles",
                "no_executable_roles",
                "statements",
                "possible_branch_arcs",
                "reporter_exempt_at_empty_data",
                "observed_statement_hits",
                "observed_branch_arcs",
            ),
            0,
        )
        for c in ("maintained", "test")
    }
    for s, m in zip(static["files"], baseline["files"], strict=True):
        expected = {k: m[k] for k in ("path", "class", "pin4", "physical_lines", "statements")}
        possible = m["branch_arcs"]
        no_branch = set(m["no_branch"])
        exempt = [a for a in possible if a[0] in no_branch]
        expected.update(
            {
                "possible_branch_arcs": possible,
                "reporter_no_branch": m["no_branch"],
                "reporter_exempt_at_empty_data": exempt,
                "state": "MAPPED_STATIC" if m["statements"] else "NO_EXECUTABLE_STATEMENTS",
                "observed_statement_hits": [],
                "observed_branch_arcs": [],
                "trace_measured": False,
            }
        )
        # Typed canonical comparison: Python True must not equal executable line 1.
        need(normal.wire(s) == normal.wire(expected))
        t = totals[m["class"]]
        t["roles"] += 1
        t["mapped_roles"] += bool(m["statements"])
        t["no_executable_roles"] += not m["statements"]
        t["statements"] += len(m["statements"])
        t["possible_branch_arcs"] += len(possible)
        t["reporter_exempt_at_empty_data"] += len(exempt)
    need(normal.wire(static["totals"]) == normal.wire(totals))
    return True


def source_import_snapshot(source, route):
    """Observed final module names only, not a proof of all transient imports."""
    prefix = str(source) + "/"
    allowed = {route["entry"], *route["source_dependencies"]}
    result = set()
    for module in tuple(sys.modules.values()):
        # Do not trigger a project module __getattr__ during source admission.
        if type(module) is not type(sys):
            continue
        filename = vars(module).get("__file__")
        if type(filename) is str and filename.startswith(prefix):
            role = filename[len(prefix) :]
            need(role in allowed)
            result.add(role)
    return sorted(result)


def trace_transition(event, phase, caller, start_code, retire_code):
    if event == "sys.settrace":
        if phase == "START" and caller is start_code:
            return "START"
        if phase == "STOP" and caller is retire_code:
            return "RETIRE"
        return "DENY"
    if event in ("sys.setprofile", "sys.addaudithook", "_thread.start_new_thread", "_thread.start_joinable_thread"):
        return "DENY"
    return "OTHER"


def reviewed_exec_path(filename, source, allowed):
    """Observe exec event paths without claiming every hostile transient import."""
    if type(filename) is not str:
        return False
    root = str(source)
    if filename == root:
        return False
    if not filename.startswith(root + "/"):
        return True
    return filename[len(root) + 1 :] in allowed


class TraceCustody:
    """One trusted supplemental script child, no hostile-code or kernel claim.

    The exact signed coverage.py 7.18.1 PyTracer starts by sys.settrace in
    start(), and retires via its own _trace() callback after stop(). The
    independent hosted owner qualifies these exact modules before this object.
    Ordinary selected source has no thread/tracer manipulation; this object's
    extra tripwires cannot grant authority to arbitrary or native code.
    """

    def __init__(self, source, allowed, wheel):
        need(
            isinstance(source, Path)
            and source.is_absolute()
            and type(allowed) is set
            and isinstance(wheel, Path)
            and wheel.is_absolute()
        )
        p = sys.modules.get("coverage.pytracer")
        c = sys.modules.get("coverage.collector")
        need(
            type(p) is types.ModuleType
            and type(c) is types.ModuleType
            and vars(p).get("__file__") == str(wheel) + "/coverage/pytracer.py"
            and vars(c).get("__file__") == str(wheel) + "/coverage/collector.py"
        )
        self.tracer = vars(p)["PyTracer"]
        self.collector = vars(c)["Collector"]
        need(
            isinstance(self.tracer, type)
            and self.tracer.__module__ == "coverage.pytracer"
            and self.tracer.__qualname__ == "PyTracer"
            and type(self.collector) is type
            and self.collector.__module__ == "coverage.collector"
            and self.collector.__qualname__ == "Collector"
            and self.collector._collectors == []
        )
        self.start_code = self.tracer.start.__code__
        self.retire_code = self.tracer._trace.__code__
        self.install_code = self.collector._installation_trace.__code__
        self.phase = "READY"
        self.starts = self.retires = self.denied = self.probes = 0
        self.source = source
        self.allowed = frozenset(allowed)
        self.patches = []
        self.blocked = self.block
        self.main = threading.main_thread()
        need(
            self.single_thread()
            and sys.gettrace() is None
            and sys.getprofile() is None
            and threading.gettrace() is None
            and threading.getprofile() is None
        )
        # CPython 3.14.4 exact thread-start/hook entry geometry. All must exist,
        # not optional aliases or a claim that arbitrary native threads are caught.
        points = (
            (_thread, "start_new_thread"),
            (_thread, "start_new"),
            (_thread, "start_joinable_thread"),
            (threading, "_start_joinable_thread"),
            (threading.Thread, "start"),
            (threading, "settrace"),
            (threading, "setprofile"),
            (threading, "settrace_all_threads"),
            (threading, "setprofile_all_threads"),
            (sys, "_settraceallthreads"),
            (sys, "_setprofileallthreads"),
        )
        self.points = [(obj, name, vars(obj)[name]) for obj, name in points]
        need(all(callable(value) for _, _, value in self.points))
        self.hook = self.thread_hook = None

    def single_thread(self):
        return (
            threading.active_count() == 1
            and threading.enumerate() == [self.main]
            and threading.current_thread() is self.main
            and threading.get_ident() == self.main.ident
        )

    def refuse(self):
        self.denied += 1
        raise MeasureUnknown("trace-or-concurrency-authority-refused")

    def block(self, *args, **kwargs):
        self.refuse()

    def audit(self, event, args):
        if event == "flitz.measure.trace_boundary_probe":
            if self.phase != "READY" or self.probes:
                self.refuse()
            self.probes += 1
            return
        if event in (
            "sys.settrace",
            "sys.setprofile",
            "sys.addaudithook",
            "_thread.start_new_thread",
            "_thread.start_joinable_thread",
        ):
            # This call emits its own sys._getframe event, which is not
            # classified as a trace transition. No name-only trust.
            decision = trace_transition(event, self.phase, sys._getframe(1).f_code, self.start_code, self.retire_code)
            if decision == "START" and self.starts == 0:
                self.starts += 1
                return
            if decision == "RETIRE" and self.retires == 0:
                self.retires += 1
                return
            self.refuse()
        if (
            event == "exec"
            and self.phase == "RUN"
            and (
                len(args) != 1
                or type(args[0]) is not types.CodeType
                or not reviewed_exec_path(args[0].co_filename, self.source, self.allowed)
            )
        ):
            self.refuse()
        if self.phase == "RUN" and (
            event.startswith(
                ("socket.", "subprocess.", "ctypes.dl", "os.exec", "os.spawn", "os.posix_spawn", "os.fork")
            )
            or event in ("os.system", "os.kill", "os.killpg")
        ):
            self.refuse()

    def install(self):
        need(self.phase == "READY" and self.probes == 0)
        sys.addaudithook(self.audit)
        sys.audit("flitz.measure.trace_boundary_probe")
        need(self.probes == 1)
        self.phase = "START"

    def begin_script(self):
        hook = sys.gettrace()
        thread_hook = threading.gettrace()
        if not (
            self.phase == "START"
            and self.starts == 1
            and not self.denied
            and self.single_thread()
            and type(hook) is types.MethodType
            and type(hook.__self__) is self.tracer
            and hook.__func__.__code__ is self.retire_code
            and type(thread_hook) is types.MethodType
            and type(thread_hook.__self__) is self.collector
            and thread_hook.__func__.__code__ is self.install_code
            and sys.getprofile() is None
            and threading.getprofile() is None
        ):
            self.refuse()
        self.hook = hook
        self.thread_hook = thread_hook
        for obj, name, value in self.points:
            if vars(obj)[name] is not value:
                self.refuse()
            setattr(obj, name, self.blocked)
            if vars(obj)[name] is not self.blocked:
                self.refuse()
            self.patches.append((obj, name, value))
        self.phase = "RUN"

    def prepare_stop(self):
        if not (
            self.phase == "RUN"
            and self.single_thread()
            and sys.gettrace() is self.hook
            and threading.gettrace() is self.thread_hook
            and sys.getprofile() is None
            and threading.getprofile() is None
            and len(self.patches) == len(self.points)
            and all(vars(obj)[name] is self.blocked for obj, name, _ in self.patches)
        ):
            self.refuse()
        for obj, name, value in reversed(self.patches):
            setattr(obj, name, value)
            if vars(obj)[name] is not value:
                self.refuse()
        self.patches.clear()
        self.phase = "STOP"

    def finish(self):
        if not (
            self.phase == "STOP"
            and self.starts == self.retires == 1
            and self.denied == 0
            and self.single_thread()
            and sys.gettrace() is None
            and sys.getprofile() is None
            and threading.gettrace() is None
            and threading.getprofile() is None
            and self.collector._collectors == []
            and not self.patches
            and all(vars(obj)[name] is value for obj, name, value in self.points)
        ):
            self.refuse()
        self.phase = "CLOSED"


def measure_one(
    normal,
    plan,
    reviewed,
    baseline,
    package,
    analyser,
    ledger,
    source,
    inventory,
    source_snapshot,
    wheel,
    route_raw,
    approved_route_pin,
    static_raw,
    approved_static_pin,
    memory,
):
    """One already-authorized fresh child; return only in-memory typed result."""
    route = direct_contract(normal, plan, reviewed, route_raw, approved_route_pin)
    need(static_parity(normal, plan, reviewed, baseline, static_raw, approved_static_pin))
    need(sys.gettrace() is None and not sys.getprofile())
    qualified_runtime(plan, package, wheel)
    source_joins(normal, plan, analyser, source, inventory, source_snapshot)
    need(source_import_snapshot(source, route) == [])
    # These trusted callbacks are loaded from exact source before the test.
    # A callback replacement cannot earn a profile even if the script exits 0.
    analyzer_code = analyser.analyse.__code__
    reporter_code = analyser.reporter_projection.__code__
    package_class = package.Coverage
    cov = configured_coverage(package, source, memory)
    guard = TraceCustody(source, {route["entry"], *route["source_dependencies"]}, wheel)
    guard.install()
    try:
        cov.start()
    except BaseException:
        if sys.gettrace() is not None or guard.starts or guard.denied:
            raise MeasureUnknown("trace-start-ambiguous") from None
        raise
    guard.begin_script()
    try:
        for name in sorted({route["entry"], *route["source_dependencies"]}):
            analyser.source_name(name, source_snapshot)
        natural, case_ledger = run_exact_script(source, route, ledger)
    finally:
        guard.prepare_stop()
        try:
            cov.stop()
        except BaseException:
            raise MeasureUnknown("trace-stop-ambiguous") from None
        guard.finish()
    if natural:
        source_joins(normal, plan, analyser, source, inventory, source_snapshot)
        memory.retire(cov)
        return {"natural_rc": natural, "ledger": case_ledger, "observation": None}
    imports = source_import_snapshot(source, route)
    need(
        analyser.analyse.__code__ is analyzer_code
        and analyser.reporter_projection.__code__ is reporter_code
        and package.Coverage is package_class
    )
    source_joins(normal, plan, analyser, source, inventory, source_snapshot)
    rows = analyser.analyse(cov, inventory, source_snapshot)
    need(len(rows) == len(baseline["files"]))
    allowed = {route["entry"], *route["source_dependencies"]}
    for base, row in zip(baseline["files"], rows, strict=True):
        hit, observed, _ = normal.verify_row(base, row)
        # Touching a source file does not establish execution. Any actual raw
        # trace outside the predeclared source closure is a known refusal.
        need(row["path"] in allowed or not (hit or observed or row["raw_arcs"] or row["trace"]))
    source_joins(normal, plan, analyser, source, inventory, source_snapshot)
    memory.retire(cov)
    observation = {
        "schema": normal.OBSERVATION,
        "identity": plan["identity"],
        "plan_sha256": normal.digest(normal.wire(plan)),
        "baseline_sha256": normal.digest(normal.wire(baseline)),
        "slot_id": route["slot_id"],
        "files": rows,
    }
    return {"natural_rc": 0, "ledger": case_ledger, "final_source_import_snapshot": imports, "observation": observation}
