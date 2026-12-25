"""First-party, inert receipt boundary for one pinned Clang analyzer profile.

No compilation, filesystem access, source classification, attestation, upload or
claim that an analyzed translation unit is vulnerability-free.
"""

from __future__ import annotations

import hashlib
import json
import math
import re

SCHEMA = "https://docs.oasis-open.org/sarif/sarif/v2.1.0/cos02/schemas/sarif-schema-2.1.0.json"
REPORT_LIMIT = 16 * 1024 * 1024
AGGREGATE_LIMIT = 512 * 1024 * 1024
MAX_UNITS = 4096
MAX_NODES = 1_000_000
MAX_DEPTH = 128
MAX_FINDINGS = 25_000


def need(ok, label):
    if not ok:
        raise ValueError(label)


def unique(pairs):
    result = {}
    for key, value in pairs:
        need(key not in result, "duplicate JSON key")
        result[key] = value
    return result


def refuse_constant(_):
    raise ValueError("nonfinite JSON value")


def identity(raw):
    need(type(raw) is bytes, "raw report type")
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}


def checked_identity(value, cap):
    need(
        type(value) is dict
        and set(value) == {"bytes", "sha256"}
        and type(value["bytes"]) is int
        and 0 <= value["bytes"] <= cap
        and type(value["sha256"]) is str
        and re.fullmatch(r"[a-f0-9]{64}", value["sha256"]),
        "bounded receipt identity",
    )
    if value["bytes"] == 0:
        need(value == identity(b""), "empty receipt identity")


def report(raw, banner):
    """Count complete exact pinned producer-shaped SARIF results without rendering any row."""
    need(type(raw) is bytes and 0 < len(raw) <= REPORT_LIMIT, "report extent")
    need(
        type(banner) is str
        and 0 < len(banner) <= 1024
        and re.fullmatch(r"clang version 23\.1\.8(?: [\x20-\x7e]+)?", banner),
        "approved banner shape",
    )
    try:
        doc = json.loads(raw.decode("utf-8"), object_pairs_hook=unique, parse_constant=refuse_constant)
    except (UnicodeError, RecursionError, json.JSONDecodeError) as error:
        raise ValueError("report grammar") from error
    pending = [(doc, 0)]
    visited = 0
    while pending:
        node, depth = pending.pop()
        visited += 1
        need(visited <= MAX_NODES and depth <= MAX_DEPTH, "report structure")
        if type(node) not in (dict, list):
            need(type(node) is not float or math.isfinite(node), "nonfinite report number")
            continue
        children = node.values() if type(node) is dict else node
        need(len(children) <= MAX_NODES - visited - len(pending), "report structure")
        pending.extend((child, depth + 1) for child in children)
    need(
        type(doc) is dict
        and set(doc) == {"$schema", "version", "runs"}
        and doc["$schema"] == SCHEMA
        and doc["version"] == "2.1.0"
        and type(doc["runs"]) is list
        and len(doc["runs"]) == 1,
        "report envelope",
    )
    run = doc["runs"][0]
    need(
        type(run) is dict
        and set(run) == {"tool", "results", "artifacts", "columnKind"}
        and run["columnKind"] == "unicodeCodePoints"
        and type(run["artifacts"]) is list
        and type(run["tool"]) is dict
        and set(run["tool"]) == {"driver"},
        "report run",
    )
    driver = run["tool"]["driver"]
    need(
        type(driver) is dict
        and set(driver) == {"name", "fullName", "language", "version", "informationUri", "rules"}
        and driver["name"] == "clang"
        and driver["fullName"] == "clang static analyzer"
        and driver["language"] == "en-US"
        and driver["version"] == banner
        and driver["informationUri"] == "https://clang.llvm.org/docs/UsersManual.html",
        "report producer",
    )
    rules = driver["rules"]
    need(type(rules) is list and len(rules) <= MAX_FINDINGS, "rule census")
    ids = []
    unique_ids = set()
    for row in rules:
        need(
            type(row) is dict
            and type(row.get("id")) is str
            and re.fullmatch(r"[A-Za-z0-9_.-]{1,256}", row["id"])
            and row.get("name") == row["id"]
            and type(row.get("defaultConfiguration")) is dict
            and row["defaultConfiguration"].get("enabled") is True
            and row["id"] not in unique_ids,
            "rule role",
        )
        ids.append(row["id"])
        unique_ids.add(row["id"])
    results = run["results"]
    need(type(results) is list and len(results) <= MAX_FINDINGS, "finding census")
    counts = set()
    for row in results:
        need(
            type(row) is dict
            and type(row.get("ruleIndex")) is int
            and 0 <= row["ruleIndex"] < len(ids)
            and row.get("ruleId") == ids[row["ruleIndex"]]
            and row.get("level") == "warning"
            and type(row.get("message")) is dict
            and type(row["message"].get("text")) is str
            and type(row.get("locations")) is list
            and len(row["locations"]) > 0
            and type(row.get("partialFingerprints")) is dict
            and type(row["partialFingerprints"].get("clang/issueHash/v1")) is str,
            "finding role",
        )
        counts.add(row["ruleId"])
    need(counts == unique_ids, "rule/result closure")
    return {"findings": len(results), "rules": len(ids), "artifacts": len(run["artifacts"])}


def reconcile(admission, receipts, reports, banner):
    """Join every selected unit to one terminal observation. Raw reports stay private.

    An absent report, nonzero process, uncertainty, timeout or diagnostic
    output never becomes a zero finding result. A complete report is merely
    observed findings for the exact selected TU/profile, not coverage proof.
    """
    need(
        type(admission) is dict and admission.get("state") == "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION",
        "selected plan role",
    )
    rows = admission.get("rows")
    need(
        type(rows) is list
        and 0 < len(rows) <= MAX_UNITS
        and type(admission.get("selected_units")) is int
        and admission["selected_units"] == len(rows),
        "selected units",
    )
    expected = {}
    for row in rows:
        need(
            type(row) is dict
            and all(type(row.get(k)) is str and row[k] for k in ("source", "target", "object", "report"))
            and row["report"] not in expected,
            "unique selected report role",
        )
        expected[row["report"]] = {k: row[k] for k in ("source", "target", "object", "report")}
    need(len({x["object"] for x in expected.values()}) == len(expected), "unique selected object role")
    need(type(receipts) is list and len(receipts) == len(expected) and type(reports) is dict, "terminal role census")
    need(
        set(reports) <= set(expected)
        and all(type(v) is bytes and len(v) <= REPORT_LIMIT for v in reports.values())
        and sum(map(len, reports.values())) <= AGGREGATE_LIMIT,
        "raw report custody",
    )
    used = set()
    details = []
    summary = {
        "selected": len(rows),
        "attempted": 0,
        "retired": 0,
        "completed_reports": 0,
        "reports_with_diagnostics": 0,
        "failed_or_held": 0,
        "reported_findings": 0,
        "raw_report_roles": len(reports),
    }
    for row in receipts:
        need(
            type(row) is dict
            and set(row)
            == {
                "source",
                "target",
                "object",
                "report",
                "attempted",
                "retired",
                "rc",
                "reason",
                "stdout",
                "stderr",
                "raw",
            },
            "terminal row fields",
        )
        key = row["report"]
        need(
            type(key) is str
            and key in expected
            and key not in used
            and all(row[k] == v for k, v in expected[key].items()),
            "terminal row role",
        )
        used.add(key)
        need(
            type(row["attempted"]) is bool
            and type(row["retired"]) is bool
            and (row["rc"] is None or type(row["rc"]) is int and -(2**31) <= row["rc"] < 2**31)
            and type(row["reason"]) is str
            and row["reason"] in ("natural", "timeout", "budget", "launch", "retirement", "not-started"),
            "terminal state",
        )
        checked_identity(row["stdout"], REPORT_LIMIT)
        checked_identity(row["stderr"], REPORT_LIMIT)
        if key in reports:
            checked_identity(row["raw"], REPORT_LIMIT)
            need(row["raw"] == identity(reports[key]), "actual report byte identity")
        else:
            need(row["raw"] is None, "absent raw report")
        if row["reason"] == "not-started":
            need(
                not row["attempted"]
                and not row["retired"]
                and row["rc"] is None
                and key not in reports
                and row["stdout"]["bytes"] == row["stderr"]["bytes"] == 0,
                "unstarted role",
            )
        elif row["reason"] == "natural":
            need(row["attempted"] and row["retired"] and type(row["rc"]) is int, "natural terminal role")
        else:
            need(row["attempted"], "held attempt role")
        summary["attempted"] += int(row["attempted"])
        summary["retired"] += int(row["retired"])
        state = "HOLD"
        observed = None
        if row["reason"] == "natural" and row["rc"] == 0 and key in reports:
            try:
                observed = report(reports[key], banner)
            except ValueError:
                state = "HOLD_REPORT_SHAPE"
            else:
                summary["reported_findings"] += observed["findings"]
                summary["completed_reports"] += 1
                if row["stdout"]["bytes"] or row["stderr"]["bytes"]:
                    summary["reports_with_diagnostics"] += 1
                    state = "OBSERVED_REPORT_DIAGNOSTICS_UNASSESSED"
                else:
                    state = "OBSERVED_REPORT"
        if observed is None:
            summary["failed_or_held"] += 1
        details.append({"role": expected[key], "state": state, "report": row["raw"], "counts": observed})
    need(used == set(expected), "missing terminal role")
    return {
        "schema": "flitz-clang-static-analyzer-receipt/1",
        "state": "SELECTED_REPORT_OBSERVATIONS_ONLY",
        "repository_coverage": "UNASSESSED",
        "summary": summary,
        "private_rows": details,
    }
