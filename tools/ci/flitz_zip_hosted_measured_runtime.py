"""Exact CPython 3.14.4 supplemental measured child operations.

The separate same-event owner stages and independently admits the signed
coverage.py wheel, source modules, runtime and fixed route. This child
never acquires or installs suppliers, emits SQLite/profile files, contacts
providers, or authorizes arbitrary source execution. One fresh process per
neutral or ordinary whole script; no successor on ambiguous trace/memory.
"""

import os
import sys
import threading
from pathlib import Path


def need(ok):
    if ok is not True:
        raise ValueError("measured-child-contract")


def no_trace():
    return (
        sys.gettrace() is None
        and sys.getprofile() is None
        and threading.gettrace() is None
        and threading.getprofile() is None
        and threading.active_count() == 1
        and threading.enumerate() == [threading.main_thread()]
    )


def memory_scalar(memory):
    need(memory.require_empty())
    return {
        "registered": len(memory.used),
        "opens": memory.opens,
        "handles": memory.handles,
        "retired": memory.retired,
        "denied": memory.denied,
        "active": memory.active is not None,
        "pending": memory.pending is not None,
        "disk_profile": False,
    }


def hard_unknown():
    # Pinned coverage.py _atexit can otherwise retry an ambiguous close.
    # No cleanup, normal exception unwinding, source/profile result or successor.
    try:
        print("FLITZ_HOSTED_MEASURED_CHILD_UNKNOWN no_successor=YES", flush=True)
    finally:
        os._exit(79)


def guarded(core, body, memory, guard_state):
    try:
        return body()
    except BaseException as exc:
        trace = guard_state[0]
        if (
            isinstance(exc, core.MeasureUnknown)
            or memory.unknown
            or memory.active is not None
            or memory.pending is not None
            or memory.db is not None
            or memory.handle is not None
            or (trace is not None and trace.phase != "CLOSED")
            or not no_trace()
        ):
            hard_unknown()
        raise


def prepare(core, analyser, package, source, wheel, output):
    need(
        sys.implementation.name == "cpython"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.executable == "/usr/bin/python3.14"
        and sys.platform == "linux"
        and sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1
        and sys.flags.optimize == 0
        and not any(
            k.startswith(("COVERAGE_", "ACTIONS_ID_TOKEN_REQUEST_"))
            or k in ("GH_TOKEN", "GITHUB_TOKEN", "CODECOV_TOKEN")
            for k in os.environ
        )
    )
    need(
        type(source) is type(wheel) is type(output) is type(Path("/"))
        and source.is_absolute()
        and wheel.is_absolute()
        and output.is_absolute()
        and Path.cwd() == source
        and source != output
        and source not in output.parents
        and output not in source.parents
        and no_trace()
    )
    need(source == analyser.ROOT and wheel == analyser.WHEEL)
    analyser.directory(source, True)
    analyser.held(wheel, *analyser.WHEEL_PIN)
    out_ancestors = analyser.ancestors(output)
    out_mark = analyser.directory(output, False, original_ancestors=out_ancestors)
    original_output = (out_mark, out_ancestors)
    need(core.original_output_empty(analyser, output, original_output))
    memory = core.MemoryCustody(package, wheel, output, analyser, original_output)
    memory.install()
    return memory, original_output


def runtime_neutral(
    normal, core, adapter, analyser, ledger, package, source, wheel, output, event, actor_pin, progress
):
    """Actual invented two-role runtime/trace/memory/whole-case qualification."""
    need(normal.pin_ok(actor_pin))
    fixture = adapter.neutral_fixture(normal)
    refs = [{**r, "role": "MAINTAINED" if r["class"] == "maintained" else "ENTRY"} for r in fixture["source"]]
    inventory = {r["path"]: {**r, "bytes": r["pin4"][0], "sha256": r["pin4"][1]} for r in refs}
    need(tuple(inventory) == ("sample.py", "test_sample.py"))
    memory, original_output = prepare(core, analyser, package, source, wheel, output)
    trace = [None]
    progress("D")

    def run():
        before = analyser.source_check(inventory)
        need(not any(n in sys.modules for n in ("sample", "test_sample")))
        progress("E")
        cov = core.configured_coverage(package, source, memory)
        data = memory.check(cov)
        data.add_arcs({})
        need(data.measured_files() == set())
        rows = analyser.analyse(cov, inventory, before)
        need(len(rows) == 2)
        baseline = []
        for ref, row in zip(refs, rows, strict=True):
            need(row["trace_measured"] is False and row["explicit_zero_hit"] is True)
            arcs = sorted({tuple(a) for a in row["branch_missing_arcs"] + row["branch_exempt_arcs"]})
            base = {
                **ref,
                "statements": row["statements"],
                "branch_arcs": [list(a) for a in arcs],
                "no_branch": row["branch_reporter_no_branch"],
            }
            need(normal.verify_row(base, row) == (set(), set(), False))
            baseline.append(base)
        need(analyser.source_check(inventory, original=before) == before)
        memory.retire(cov)
        need(memory.retired == memory.opens == memory.handles == 1)
        progress("F")
        cov = core.configured_coverage(package, source, memory)
        guard = core.TraceCustody(source, {"sample.py", "test_sample.py"}, wheel)
        trace[0] = guard
        progress("G")
        guard.install()
        cov.start()
        guard.begin_script()
        progress("H")
        try:
            for name in ("sample.py", "test_sample.py"):
                analyser.source_name(name, before)
            natural, case = core.run_exact_script(
                source,
                {"entry": "test_sample.py", "argv": [], "tests": ["Example.test_true"], "expected_skipped": 0},
                ledger,
            )
        finally:
            guard.prepare_stop()
            cov.stop()
            guard.finish()
        need(natural == 0 and case["state"] == "PASS" and guard.phase == "CLOSED" and no_trace())
        progress("I")
        progress("J")
        rows = analyser.analyse(cov, inventory, before)
        need(len(rows) == 2)
        for base, row in zip(baseline, rows, strict=True):
            normal.verify_row(base, row)
        sample = rows[0]
        need(sample["path"] == "sample.py" and sample["trace_measured"] is True)
        need(
            core.source_import_snapshot(source, {"entry": "test_sample.py", "source_dependencies": ["sample.py"]})
            == ["sample.py"]
        )
        need(analyser.source_check(inventory, original=before) == before)
        memory.retire(cov)
        memory.complete(2)
        progress("K")
        scalar = memory_scalar(memory)
        need(memory.opens == memory.handles == memory.retired == 2)
        result = {
            "schema": adapter.NEUTRAL,
            "event": event,
            "actor_pin4": actor_pin,
            "fixture_pin4": normal.pin4(normal.wire(fixture)),
            "source_roles_closed": len(before[1]),
            "ledger_counts": case["counts"],
            "sample_statements": sample["statements"],
            "sample_hits": sample["hit"],
            "sample_missing": sample["missing"],
            "sample_possible_arcs": baseline[0]["branch_arcs"],
            "sample_observed_arcs": sample["branch_executed_arcs"],
            "sample_missing_arcs": sample["branch_missing_arcs"],
            "sample_exempt_arcs": sample["branch_exempt_arcs"],
            "trace_guard": {
                "starts": guard.starts,
                "retires": guard.retires,
                "denied": guard.denied,
                "single_thread_closed": guard.single_thread() and no_trace(),
            },
            "memory_guard": scalar,
            "intended_exit": natural,
            "actual_project": False,
            "profile": False,
            "provider": False,
        }
        need(
            normal.wire(result) == normal.wire(adapter.neutral_expected(normal, event, actor_pin))
            and core.original_output_empty(analyser, output, original_output)
        )
        return normal.wire(result)

    return guarded(core, run, memory, trace)


def measured_route(normal, core, analyser, ledger, package, source, wheel, output, admission, slot, progress):
    """One exact admitted current whole script; no parent proof or compact union here."""
    need(type(admission) is dict and slot in admission["contracts"])
    plan = admission["plan"]
    reviewed = admission["reviewed"]
    contract = admission["contracts"][slot]
    route = core.direct_contract(normal, plan, reviewed, contract, normal.pin4(contract))
    need(route["slot_id"] == slot)
    inv = {r["path"]: {**r, "bytes": r["pin4"][0], "sha256": r["pin4"][1]} for r in plan["inventory"]}
    memory, original_output = prepare(core, analyser, package, source, wheel, output)
    trace = [None]
    progress("D")

    def run():
        before = analyser.source_check(inv)
        progress("E")
        baseline = core.normalized_static(
            normal, plan, reviewed, package, analyser, source, inv, before, wheel, memory
        )
        need(memory.retired == memory.opens == memory.handles == 1)
        progress("F")
        progress("G")
        result = core.measure_one(
            normal,
            plan,
            reviewed,
            baseline,
            package,
            analyser,
            ledger,
            source,
            inv,
            before,
            wheel,
            contract,
            normal.pin4(contract),
            admission["static_baseline_raw"],
            admission["static_baseline_pin4"],
            memory,
        )
        memory.complete(2)
        progress("K")
        progress("N")
        need(
            analyser.source_check(inv, original=before) == before
            and no_trace()
            and core.original_output_empty(analyser, output, original_output)
        )
        progress("O")
        if result["natural_rc"]:
            need(result["observation"] is None)
            progress("P")
            return {
                "natural_rc": result["natural_rc"],
                "ledger": result["ledger"],
                "observation": None,
                "memory_guard": memory_scalar(memory),
            }
        need(memory.opens == memory.handles == memory.retired == 2 and result["observation"] is not None)
        progress("P")
        return {
            "natural_rc": 0,
            "ledger": result["ledger"],
            "observation": result["observation"],
            "normalized_baseline": baseline,
            "memory_guard": memory_scalar(memory),
            "final_source_import_snapshot": result["final_source_import_snapshot"],
        }

    return guarded(core, run, memory, trace)
