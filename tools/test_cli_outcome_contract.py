"""Original synthetic CLI outcome model controls; no product command is run."""

import json
import unittest
from dataclasses import replace
from hashlib import sha256
from itertools import product

import cli_outcome_contract as cli


def hashed(text: str) -> str:
    return sha256(text.encode("ascii")).hexdigest()


SOURCE = hashed("synthetic-source")
OUTPUT = hashed("synthetic-output")
TRANSACTION = hashed("synthetic-transaction")


def request(
    operation=cli.Operation.FREE_RECOVER,
    backend=cli.Backend.CPU,
    availability=cli.Availability.AVAILABLE,
    entitlement=cli.Entitlement.MISSING,
    conflicts=False,
):
    emits = operation in (cli.Operation.FREE_RECOVER, cli.Operation.PAID_WRITE)
    return cli.Request(
        cli.Mode.SYNTHETIC,
        operation,
        backend,
        availability,
        entitlement,
        conflicts,
        37,
        TRANSACTION,
        (1 << 20) + 1,
        65536,
        4,
        6,
        None if operation is cli.Operation.PLAN_MEMORY else SOURCE,
        173 if emits else 0,
        OUTPUT if emits else None,
    )


def independent_geometry(req):
    quotient, remainder = divmod(req.logical_bytes, req.chunk_bytes)
    chunks = quotient + int(remainder != 0)
    width = min(req.in_flight_cap, chunks)
    return cli.Geometry(
        req.logical_bytes,
        req.chunk_bytes,
        chunks,
        remainder or req.chunk_bytes,
        min(req.worker_cap, width),
        width,
        min(req.logical_bytes, width * req.chunk_bytes),
    )


def independent_digest(req):
    obj = {
        "schema": "flitzzip.cli-outcome-synthetic/1",
        "mode": req.mode.value,
        "operation": req.operation.value,
        "backend": req.backend.value,
        "availability": req.availability.value,
        "entitlement": req.entitlement.value,
        "conflicts": req.conflicts,
        "generation": req.generation,
        "transaction": req.transaction_sha256,
        "logicalBytes": req.logical_bytes,
        "chunkBytes": req.chunk_bytes,
        "workerCap": req.worker_cap,
        "inFlightCap": req.in_flight_cap,
        "source": req.source_sha256,
        "outputBytes": req.expected_output_bytes,
        "output": req.expected_output_sha256,
    }
    raw = json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    return sha256(raw).hexdigest()


def empty(req, outcome):
    exit_code = 0 if outcome in (cli.Outcome.SUCCESS, cli.Outcome.PLAN_ONLY) else 64
    return cli.Observation(
        independent_digest(req),
        req.generation,
        1,
        outcome,
        exit_code,
        True,
        False,
        None,
        None,
        False,
        None,
        0,
        0,
        None,
        False,
        0,
        None,
        None,
        False,
        False,
        None,
    )


def worker(req, outcome):
    return replace(
        empty(req, outcome),
        source_opened=True,
        source_before_sha256=req.source_sha256,
        source_after_sha256=req.source_sha256,
        worker_started=True,
        backend_attempted=req.backend,
        workers=1,
        in_flight=1,
    )


def success(req, telemetry=True):
    emits = req.operation in (cli.Operation.FREE_RECOVER, cli.Operation.PAID_WRITE)
    cold = req.expected_output_sha256 if req.operation is cli.Operation.FREE_RECOVER else req.source_sha256
    t = cli.Telemetry(independent_digest(req), req.generation, req.backend, req.logical_bytes)
    return replace(
        worker(req, cli.Outcome.SUCCESS),
        output_committed=emits,
        output_bytes=req.expected_output_bytes,
        output_sha256=req.expected_output_sha256,
        cold_recovery_sha256=cold if emits else None,
        success_marker=True,
        telemetry=t if telemetry else None,
    )


def plan(req):
    return replace(empty(req, cli.Outcome.PLAN_ONLY), plan_marker=True, plan=independent_geometry(req))


class CliOutcomeTests(unittest.TestCase):
    def assert_no_authority(self, result):
        self.assertEqual(result.actual_coverage, "UNASSESSED")
        for value in (
            result.source_authority,
            result.backend_authority,
            result.entitlement_authority,
            result.execution_authorized,
            result.output_authorized,
            result.package_ready,
            result.release_authorized,
        ):
            self.assertIs(value, False)

    def rejected(self, req, evidence):
        with self.assertRaises(cli.Refusal):
            cli.resolve(req, evidence)

    def test_closed_fixture_matrix_and_free_recovery(self):
        counts = dict.fromkeys(cli.Outcome, 0)
        for op, backend, availability, entitlement, conflict in product(
            cli.Operation,
            cli.Backend,
            cli.Availability,
            cli.Entitlement,
            (False, True),
        ):
            req = request(op, backend, availability, entitlement, conflict)
            if conflict:
                status = cli.Outcome.REFUSED
            elif op is cli.Operation.PAID_WRITE and entitlement is not cli.Entitlement.CURRENT_SYNTHETIC:
                status = cli.Outcome.ENTITLEMENT_REQUIRED
            elif availability is cli.Availability.UNASSESSED:
                status = cli.Outcome.HOLD
            elif availability is cli.Availability.UNAVAILABLE:
                status = cli.Outcome.BACKEND_UNAVAILABLE
            elif op is cli.Operation.PLAN_MEMORY:
                status = cli.Outcome.PLAN_ONLY
            else:
                status = cli.Outcome.SUCCESS
            evidence = (
                plan(req)
                if status is cli.Outcome.PLAN_ONLY
                else (success(req) if status is cli.Outcome.SUCCESS else empty(req, status))
            )
            with self.subTest(op=op, backend=backend, entitlement=entitlement, conflict=conflict):
                result = cli.resolve(req, evidence)
                self.assertIs(result.outcome, status)
                self.assertIs(result.synthetic_consistent, True)
                self.assertEqual(result.request_sha256, independent_digest(req))
                self.assert_no_authority(result)
            counts[status] += 1
        self.assertEqual(sum(counts.values()), 240)
        self.assertEqual(
            tuple(
                counts[k]
                for k in (
                    cli.Outcome.REFUSED,
                    cli.Outcome.ENTITLEMENT_REQUIRED,
                    cli.Outcome.HOLD,
                    cli.Outcome.BACKEND_UNAVAILABLE,
                    cli.Outcome.PLAN_ONLY,
                    cli.Outcome.SUCCESS,
                )
            ),
            (120, 24, 32, 32, 10, 22),
        )

    def test_plan_geometry_exact_no_allocation(self):
        req = replace(
            request(cli.Operation.PLAN_MEMORY, cli.Backend.HIP),
            logical_bytes=(8 << 30) + 1,
            chunk_bytes=4 << 20,
            worker_cap=8,
            in_flight_cap=3,
        )
        expected = cli.Geometry((8 << 30) + 1, 4 << 20, 2049, 1, 3, 3, 12 << 20)
        self.assertEqual(cli.geometry(req), expected)
        self.assertEqual(plan(req).plan, expected)
        self.assertIs(cli.resolve(req, plan(req)).outcome, cli.Outcome.PLAN_ONLY)
        maximum = replace(req, logical_bytes=1 << 43, chunk_bytes=4096, worker_cap=64, in_flight_cap=128)
        self.assertEqual(cli.geometry(maximum), cli.Geometry(1 << 43, 4096, 1 << 31, 4096, 64, 128, 524288))
        self.assertIs(cli.resolve(maximum, plan(maximum)).outcome, cli.Outcome.PLAN_ONLY)
        minimum = replace(maximum, logical_bytes=1)
        self.assertEqual(cli.geometry(minimum), cli.Geometry(1, 4096, 1, 1, 1, 1, 1))

    def test_free_read_recovery_not_paywall(self):
        for op, backend, entitlement in product(cli.Operation, cli.Backend, cli.Entitlement):
            if op not in (cli.Operation.FREE_READ, cli.Operation.FREE_RECOVER):
                continue
            req = request(op, backend, entitlement=entitlement)
            value = cli.resolve(req, success(req))
            self.assertIs(value.outcome, cli.Outcome.SUCCESS)
            self.assert_no_authority(value)
        req = request(cli.Operation.FREE_RECOVER)
        self.assertNotEqual(req.source_sha256, req.expected_output_sha256)
        self.assertEqual(success(req).cold_recovery_sha256, req.expected_output_sha256)
        self.rejected(req, replace(success(req), cold_recovery_sha256=req.source_sha256))
        zero = replace(req, expected_output_bytes=0, expected_output_sha256=sha256(b"").hexdigest())
        self.assertIs(cli.resolve(zero, success(zero)).outcome, cli.Outcome.SUCCESS)

    def test_paid_and_backend_prelaunch_priority(self):
        cases = (
            (request(cli.Operation.PAID_WRITE, conflicts=True), cli.Outcome.REFUSED),
            (
                request(cli.Operation.PAID_WRITE, availability=cli.Availability.UNAVAILABLE),
                cli.Outcome.ENTITLEMENT_REQUIRED,
            ),
            (
                request(backend=cli.Backend.HIP, availability=cli.Availability.UNAVAILABLE),
                cli.Outcome.BACKEND_UNAVAILABLE,
            ),
            (request(availability=cli.Availability.UNASSESSED), cli.Outcome.HOLD),
        )
        for req, status in cases:
            baseline = empty(req, status)
            self.assertIs(cli.resolve(req, baseline).outcome, status)
            for mutation in (
                {"source_opened": True},
                {"source_before_sha256": SOURCE},
                {"worker_started": True},
                {"backend_attempted": cli.Backend.CPU},
                {"workers": 1},
                {"in_flight": 1},
                {"output_committed": True},
                {"output_bytes": 1},
                {"output_sha256": OUTPUT},
                {"cold_recovery_sha256": SOURCE},
                {"success_marker": True},
                {"plan_marker": True},
                {"plan": independent_geometry(req)},
                {"telemetry": cli.Telemetry(independent_digest(req), req.generation, req.backend, req.logical_bytes)},
                {"exit_code": 0},
                {"outcome": cli.Outcome.SUCCESS},
            ):
                self.rejected(req, replace(baseline, **mutation))

    def test_plan_effects_and_geometry_hybrids(self):
        req = request(cli.Operation.PLAN_MEMORY)
        baseline = plan(req)
        for mutation in (
            {"source_opened": True},
            {"worker_started": True},
            {"backend_attempted": cli.Backend.CPU},
            {"output_committed": True},
            {"success_marker": True},
            {"plan_marker": False},
            {"plan": None},
            {"outcome": cli.Outcome.SUCCESS},
            {"exit_code": 1},
            {"workers": 1},
        ):
            self.rejected(req, replace(baseline, **mutation))
        for key in (
            "logical_bytes",
            "chunk_bytes",
            "chunks",
            "last_chunk_bytes",
            "workers",
            "in_flight",
            "named_payload_window",
        ):
            self.rejected(req, replace(baseline, plan=replace(baseline.plan, **{key: getattr(baseline.plan, key) + 1})))
        self.rejected(req, replace(baseline, plan=replace(baseline.plan, last_chunk_bytes=True)))

    def test_source_and_output_parity(self):
        for op in (cli.Operation.FREE_RECOVER, cli.Operation.PAID_WRITE):
            req = request(op, entitlement=cli.Entitlement.CURRENT_SYNTHETIC)
            baseline = success(req)
            self.assertIs(cli.resolve(req, baseline).outcome, cli.Outcome.SUCCESS)
            for mutation in (
                {"source_before_sha256": OUTPUT},
                {"source_after_sha256": OUTPUT},
                {"source_before_sha256": None},
                {"source_after_sha256": None},
                {"source_opened": False},
                {"output_committed": False},
                {"output_bytes": 174},
                {"output_sha256": SOURCE},
                {"cold_recovery_sha256": None},
                {"cold_recovery_sha256": hashed("wrong-cold")},
            ):
                self.rejected(req, replace(baseline, **mutation))
        read = request(cli.Operation.FREE_READ)
        self.rejected(read, replace(success(read), output_committed=True))
        self.rejected(read, replace(success(read), output_sha256=OUTPUT))

    def test_success_requires_retirement_and_exact_backend(self):
        for backend in cli.Backend:
            req = request(backend=backend)
            baseline = success(req)
            result = cli.resolve(req, replace(baseline, retirement_known=False))
            self.assertIs(result.outcome, cli.Outcome.HOLD)
            self.assertIs(result.synthetic_consistent, False)
            self.assert_no_authority(result)
            other = cli.Backend.CPU if backend is cli.Backend.HIP else cli.Backend.HIP
            for mutation in (
                {"backend_attempted": other},
                {"backend_attempted": None},
                {"worker_started": False},
                {"workers": 0},
                {"workers": 5},
                {"in_flight": 7},
                {"in_flight": 0},
                {"success_marker": False},
                {"exit_code": 2},
                {"plan_marker": True},
            ):
                self.rejected(req, replace(baseline, **mutation))
            telemetry = baseline.telemetry
            for mutation in (
                {"request_sha256": hashed("stale")},
                {"generation": 36},
                {"generation": True},
                {"backend": other},
                {"backend": backend.value},
                {"logical_bytes": 1},
            ):
                self.rejected(req, replace(baseline, telemetry=replace(telemetry, **mutation)))
            self.assertIs(cli.resolve(req, success(req, telemetry=False)).outcome, cli.Outcome.SUCCESS)

    def test_failed_cancelled_no_output_or_success_telemetry(self):
        req = request(backend=cli.Backend.HIP)
        for outcome in (cli.Outcome.FAILED, cli.Outcome.CANCELLED):
            for baseline in (worker(req, outcome), empty(req, outcome)):
                self.assertIs(cli.resolve(req, baseline).outcome, outcome)
                for mutation in (
                    {"output_committed": True},
                    {"output_bytes": 1},
                    {"output_sha256": OUTPUT},
                    {"cold_recovery_sha256": SOURCE},
                    {"success_marker": True},
                    {"plan_marker": True},
                    {"telemetry": success(req).telemetry},
                    {"exit_code": 0},
                    {"source_after_sha256": OUTPUT},
                ):
                    self.rejected(req, replace(baseline, **mutation))
            self.rejected(req, replace(worker(req, outcome), backend_attempted=cli.Backend.CPU))

    def test_request_type_bounds_and_bindings(self):
        req = request()
        self.assertEqual(cli.request_sha256(req), independent_digest(req))
        self.assertNotEqual(cli.request_sha256(replace(req, generation=38)), independent_digest(req))
        for mutation in (
            {"mode": "SYNTHETIC"},
            {"operation": req.operation.value},
            {"backend": req.backend.value},
            {"availability": "AVAILABLE"},
            {"entitlement": "MISSING"},
            {"conflicts": 1},
            {"generation": 0},
            {"generation": True},
            {"generation": 1 << 64},
            {"transaction_sha256": "bad"},
            {"logical_bytes": 0},
            {"logical_bytes": True},
            {"logical_bytes": (1 << 43) + 1},
            {"chunk_bytes": 4095},
            {"chunk_bytes": 8193},
            {"chunk_bytes": (1 << 22) + 1},
            {"worker_cap": 0},
            {"worker_cap": 65},
            {"in_flight_cap": 0},
            {"in_flight_cap": 129},
            {"source_sha256": None},
            {"expected_output_sha256": None},
            {"expected_output_bytes": -1},
        ):
            with self.assertRaises(cli.Refusal):
                cli.request_sha256(replace(req, **mutation))
        with self.assertRaises(cli.Refusal):
            cli.request_sha256(replace(request(cli.Operation.PLAN_MEMORY), source_sha256=SOURCE))
        with self.assertRaises(cli.Refusal):
            cli.request_sha256(replace(request(cli.Operation.FREE_READ), expected_output_bytes=1))
        with self.assertRaises(cli.Refusal):
            cli.request_sha256(replace(request(cli.Operation.PAID_WRITE), expected_output_bytes=0))

    def test_observation_wrong_type_and_context(self):
        req = request()
        normal = success(req)
        for mutation in (
            {"request_sha256": hashed("foreign")},
            {"generation": 38},
            {"generation": True},
            {"attempt": 2},
            {"attempt": True},
            {"outcome": "SUCCESS"},
            {"exit_code": True},
            {"retirement_known": 1},
            {"source_opened": 1},
            {"worker_started": 1},
            {"output_committed": 1},
            {"success_marker": 1},
            {"plan_marker": 0},
            {"workers": True},
            {"in_flight": True},
            {"output_bytes": True},
            {"backend_attempted": req.backend.value},
            {"output_sha256": "not-a-hash"},
            {"telemetry": {}},
            {"plan": {}},
        ):
            self.rejected(req, replace(normal, **mutation))
        self.rejected(req, {})
        self.rejected(req, replace(normal, request_sha256=independent_digest(replace(req, generation=40))))

    def test_real_and_missing_hold_no_authority(self):
        for op, backend in product(cli.Operation, cli.Backend):
            req = request(op, backend)
            absent = cli.resolve(req, None)
            self.assertIs(absent.outcome, cli.Outcome.HOLD)
            self.assertIs(absent.synthetic_consistent, False)
            self.assert_no_authority(absent)
            real = replace(req, mode=cli.Mode.REAL)
            withheld = cli.resolve(real, None)
            self.assertIs(withheld.outcome, cli.Outcome.HOLD)
            self.assertEqual(withheld.reason, "REAL_AUTHORITY_UNASSESSED")
            self.assert_no_authority(withheld)
            self.rejected(real, empty(real, cli.Outcome.REFUSED))

    def test_one_use_gate_errors_and_unknown_terminal_sticky(self):
        req = request()
        for first in (success(req), replace(success(req), retirement_known=False), None):
            gate = cli.OneObservation(req)
            result = gate.observe(first)
            expected = cli.Outcome.SUCCESS if first is not None and first.retirement_known else cli.Outcome.HOLD
            self.assertIs(result.outcome, expected)
            with self.assertRaises(cli.Refusal):
                gate.observe(success(req))
        gate = cli.OneObservation(req)
        with self.assertRaises(cli.Refusal):
            gate.observe(replace(success(req), request_sha256=hashed("stale")))
        with self.assertRaises(cli.Refusal):
            gate.observe(success(req))


if __name__ == "__main__":
    unittest.main()
