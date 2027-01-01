"""Strict actual unittest parent-case ledger for a protected discovered route.

This helper observes callbacks from the actual registered test objects. It does
not execute tests itself, establish source/fixture custody, or attribute any
coverage line to an individual test.
"""

from __future__ import annotations

import hashlib
import math
import re
import types
import unittest

from flitz_python_coverage_projection import HEX64, Hold, canonical_wire, need, safe_path

MAX_CASES = 4096
MAX_CALLBACKS = 1_048_576
MAX_FIXTURES = 4096
MODULE = re.compile(r"[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*\Z")
CASE_ID = re.compile(r"[A-Za-z0-9_.]{1,512}\Z")
STATES = ("NOT_RUN", "PASS", "SKIP", "EXPECTED_FAILURE", "UNEXPECTED_SUCCESS", "FAIL", "ERROR")
SEVERITY = {name: index for index, name in enumerate(STATES)}
COUNTS = {
    "NOT_RUN": "not_run",
    "PASS": "passed",
    "SKIP": "skipped",
    "EXPECTED_FAILURE": "expected_failure",
    "UNEXPECTED_SUCCESS": "unexpected_success",
    "FAIL": "failed",
    "ERROR": "error",
}


def digest(raw: bytes) -> str:
    return hashlib.sha256(raw).hexdigest()


def case_name(test) -> str:
    need(isinstance(test, unittest.TestCase) and type(test) is not unittest.case._SubTest, "ledger-case-type")
    name = unittest.TestCase.id(test)
    need(type(name) is str and CASE_ID.fullmatch(name) is not None, "ledger-case-identity")
    need(test.id() == name, "ledger-custom-identity")
    return name


def reason_digest(reason) -> str:
    need(type(reason) is str and len(reason) <= 4096, "ledger-reason")
    body = reason.encode("utf-8", "backslashreplace")
    need(len(body) <= 16384, "ledger-reason")
    return digest(b"skip-reason\0" + body)


def error_digest(err) -> str:
    need(type(err) is tuple and len(err) == 3, "ledger-exception")
    kind, value, trace = err
    need(
        isinstance(kind, type)
        and issubclass(kind, BaseException)
        and isinstance(value, kind)
        and (trace is None or type(trace) is types.TracebackType),
        "ledger-exception",
    )
    need(
        type(kind.__module__) is str
        and type(kind.__qualname__) is str
        and len(kind.__module__) + len(kind.__qualname__) <= 512,
        "ledger-exception-name",
    )
    # Do not stringify the exception value or the traceback/locals.
    return digest(("exception-type\0" + kind.__module__ + "." + kind.__qualname__).encode("utf-8", "backslashreplace"))


class _Case:
    def __init__(self, path, module, test, name):
        self.path = path
        self.module = module
        self.test = test
        self.name = name
        self.identity = digest(name.encode("ascii"))
        self.started = False
        self.stopped = False
        self.state = "NOT_RUN"
        self.detail = hashlib.sha256()
        self.detail_count = 0


class ParentLedger(unittest.TestResult):
    """Emit one bridge-compatible row per exact registered parent test."""

    def __init__(self, expected_entries, entries, *, max_callbacks=MAX_CALLBACKS):
        super().__init__()
        need(
            type(expected_entries) is tuple
            and 0 < len(expected_entries) <= MAX_CASES
            and all(safe_path(path) for path in expected_entries)
            and expected_entries == tuple(sorted(set(expected_entries))),
            "ledger-entry-roster",
        )
        need(
            type(entries) is tuple
            and len(entries) == len(expected_entries)
            and all(
                type(row) is tuple and len(row) == 3 and type(row[2]) is tuple and 0 < len(row[2]) <= MAX_CASES
                for row in entries
            )
            and sum(len(row[2]) for row in entries) <= MAX_CASES,
            "ledger-register-extent",
        )
        need(
            tuple(row[0] for row in entries) == expected_entries
            and all(type(row[1]) is str and MODULE.fullmatch(row[1]) is not None for row in entries),
            "ledger-entry-role",
        )
        need(len({row[1] for row in entries}) == len(entries), "ledger-module-duplicate")
        need(type(max_callbacks) is int and 1 <= max_callbacks <= MAX_CALLBACKS, "ledger-callback-cap")
        self._entry_paths = expected_entries
        self._cases = {}
        self._names = set()
        self._allowed_fixture = set()
        self._fixtures = []
        self._subtests = dict.fromkeys(("passed", "skipped", "failed", "error"), 0)
        self._max_callbacks = max_callbacks
        self._callbacks = 0
        self._active_key = None
        self._invalid = None
        self._sealed = False
        self._success = False
        for path, module, tests in entries:
            for tag in ("setUpModule", "tearDownModule"):
                self._allowed_fixture.add(f"{tag} ({module})")
            for test in tests:
                name = case_name(test)
                cls = type(test)
                need(
                    cls.__module__ == module
                    and name.startswith(module + ".")
                    and name not in self._names
                    and id(test) not in self._cases,
                    "ledger-register-identity",
                )
                self._names.add(name)
                self._cases[id(test)] = _Case(path, module, test, name)
                parent = f"{module}.{cls.__qualname__}"
                for tag in ("setUpClass", "tearDownClass"):
                    self._allowed_fixture.add(f"{tag} ({parent})")

    def _need(self, ok, reason):
        if not ok:
            self._invalid = self._invalid or reason
            raise Hold(self._invalid)

    def _tick(self):
        self._need(self._invalid is None and not self._sealed, "ledger-sticky")
        self._need(self.failfast is self.buffer is False, "ledger-result-mode")
        self._need(self._callbacks < self._max_callbacks, "ledger-callback-budget")
        self._callbacks += 1

    def _registered(self, test):
        row = self._cases.get(id(test))
        self._need(row is not None and row.test is test, "ledger-unregistered-object")
        try:
            name = case_name(test)
        except Hold:
            self._need(False, "ledger-identity-drift")
        self._need(name == row.name, "ledger-identity-drift")
        return row

    def _active(self, test):
        row = self._registered(test)
        self._need(row.started and not row.stopped and self._active_key == id(test), "ledger-case-not-active")
        return row

    def _detail(self, error=None, reason=None, unexpected=False):
        try:
            if unexpected:
                return digest(b"unexpected-success")
            if error is not None:
                return error_digest(error)
            return reason_digest(reason)
        except Hold:
            self._need(False, "ledger-invalid-detail")

    def _observe(self, row, state, detail):
        self._need(state in SEVERITY and state != "NOT_RUN", "ledger-result-state")
        # A success callback after a known failure/skip is contradictory, not a
        # means to turn a failed parent into a successful test.
        if state == "PASS":
            self._need(row.state == "NOT_RUN" and detail is None, "ledger-contradictory-pass")
            row.state = "PASS"
            return
        self._need(
            row.state != "PASS" and type(detail) is str and HEX64.fullmatch(detail) is not None,
            "ledger-contradictory-result",
        )
        row.detail.update(state.encode("ascii") + b"\0" + bytes.fromhex(detail) + b"\n")
        row.detail_count += 1
        if SEVERITY[state] > SEVERITY[row.state]:
            row.state = state

    def _fixture(self, test, state, detail):
        self._need(type(test) is unittest.suite._ErrorHolder and state in ("ERROR", "SKIP"), "ledger-fixture-role")
        name = test.id()
        self._need(
            type(name) is str and name in self._allowed_fixture and len(self._fixtures) < MAX_FIXTURES,
            "ledger-fixture-identity",
        )
        self._fixtures.append({"id_sha256": digest(name.encode("ascii")), "state": state, "detail_sha256": detail})

    def _subtest_parent(self, test):
        self._need(type(test) is unittest.case._SubTest, "ledger-subtest-kind")
        row = self._active(test.test_case)
        self._need(row.state != "PASS", "ledger-subtest-after-pass")
        return row

    def startTest(self, test):
        self._tick()
        row = self._registered(test)
        self._need(not row.started and not row.stopped, "ledger-repeated-start")
        self._need(self._active_key is None, "ledger-overlapping-start")
        self._active_key = id(test)
        row.started = True
        super().startTest(test)

    def stopTest(self, test):
        self._tick()
        row = self._active(test)
        self._need(row.state != "NOT_RUN", "ledger-missing-result")
        row.stopped = True
        self._active_key = None
        super().stopTest(test)

    def addDuration(self, test, elapsed):
        self._tick()
        self._active(test)
        self._need(
            type(elapsed) in (float, int) and 0 <= elapsed <= 86400 and math.isfinite(elapsed), "ledger-duration"
        )
        # No duration retained and no extra test count.

    def addSuccess(self, test):
        self._tick()
        self._observe(self._active(test), "PASS", None)

    def addSkip(self, test, reason):
        self._tick()
        detail = self._detail(reason=reason)
        if type(test) is unittest.case._SubTest:
            row = self._subtest_parent(test)
            self._subtests["skipped"] += 1
            self._observe(row, "SKIP", detail)
        elif type(test) is unittest.suite._ErrorHolder:
            self._fixture(test, "SKIP", detail)
        else:
            self._observe(self._active(test), "SKIP", detail)

    def addError(self, test, err):
        self._tick()
        detail = self._detail(error=err)
        if type(test) is unittest.suite._ErrorHolder:
            self._fixture(test, "ERROR", detail)
        else:
            self._observe(self._active(test), "ERROR", detail)

    def addFailure(self, test, err):
        self._tick()
        self._observe(self._active(test), "FAIL", self._detail(error=err))

    def addExpectedFailure(self, test, err):
        self._tick()
        self._observe(self._active(test), "EXPECTED_FAILURE", self._detail(error=err))

    def addUnexpectedSuccess(self, test):
        self._tick()
        self._observe(self._active(test), "UNEXPECTED_SUCCESS", self._detail(unexpected=True))

    def addSubTest(self, test, subtest, err):
        self._tick()
        row = self._subtest_parent(subtest)
        self._need(row.test is test, "ledger-subtest-parent")
        if err is None:
            self._subtests["passed"] += 1
            return
        detail = self._detail(error=err)
        self._need(
            isinstance(test.failureException, type) and issubclass(test.failureException, BaseException),
            "ledger-failure-type",
        )
        failure = issubclass(err[0], test.failureException)
        self._subtests["failed" if failure else "error"] += 1
        self._observe(row, "FAIL" if failure else "ERROR", detail)

    def finish(self):
        self._need(self._invalid is None and not self._sealed, "ledger-sticky")
        self._need(self._active_key is None, "ledger-unclosed-case")
        rows = []
        counts = dict.fromkeys(("registered", "started", *COUNTS.values()), 0)
        for row in self._cases.values():
            self._registered(row.test)
            self._need(row.started == row.stopped and row.started == (row.state != "NOT_RUN"), "ledger-unclosed-case")
            detail = row.detail.hexdigest() if row.detail_count else None
            self._need((detail is None) == (row.state in ("PASS", "NOT_RUN")), "ledger-result-detail")
            counts["registered"] += 1
            counts["started"] += int(row.started)
            counts[COUNTS[row.state]] += 1
            rows.append(
                {
                    "entry_path": row.path,
                    "id_sha256": row.identity,
                    "started": row.started,
                    "state": row.state,
                    "detail_sha256": detail,
                }
            )
        self._need(
            self.testsRun == counts["started"] and {row["entry_path"] for row in rows} == set(self._entry_paths),
            "ledger-run-roster",
        )
        rows.sort(key=lambda row: (row["entry_path"], row["id_sha256"]))
        self._success = (
            not self._fixtures
            and counts["started"] == counts["registered"] == counts["passed"] + counts["skipped"]
            and counts["passed"] > 0
        )
        self._sealed = True
        return {
            "schema": "flitz-python-unittest-parent-ledger-v1",
            "cases": rows,
            "case_ledger_sha256": digest(canonical_wire(rows)),
            "counts": counts,
            "subtests_not_independent_cases": dict(self._subtests),
            "fixture_events": list(self._fixtures),
            "callbacks": self._callbacks,
            "state": "PASS" if self._success else "FAIL",
            "line_attribution": "NONE_ROUTE_ONLY",
        }

    def wasSuccessful(self):
        return self._sealed and self._invalid is None and self._success
