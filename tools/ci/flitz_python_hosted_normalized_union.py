"""Pure same-event normalized Python coverage union, no tools or external effects.

Only a separately qualified protected owner can admit a full per-module v2
observation.  The pure transfer is a bounded bitmap of actual statement and
observed-branch IDs; full identity/static denominator and explicit module
dispositions remain mandatory.  No SQLite transfer or provider action here.
"""

import base64
import hashlib
import json
import re

REPOS = frozenset(("strmt7/FlitzRAM", "strmt7/FlitzZip", "strmt7/FlitzFS", "strmt7/FlitzSound"))
HASH = re.compile(r"[0-9a-f]{64}\Z")
OID = re.compile(r"[0-9a-f]{40}\Z")
ID = re.compile(r"[a-z0-9][a-z0-9_-]{0,62}\Z")
TAG = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}\Z")
PYTHON = re.compile(r"cpython-3\.[0-9]{1,2}\.[0-9]{1,3}\Z")
WHEEL_PIN4 = [
    222806,
    "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610",
    "33e1313d848ad6c124d86d28e4f34db996d2e01e",
    "f17a50773a4c51f5bd913a2630853898e8c4b5a8a9603db5e27a941755997f87",
]
MODE = "COVERAGE_PY_7181_NORMALIZED_CURRENT_PROCESS_BRANCH"
PLAN = "flitz-hosted-python-whole-module-plan-v2"
AUTHORITY = "flitz-hosted-python-independent-reviewed-route-authority-v1"
BASELINE = "flitz-hosted-python-normalized-static-baseline-v1"
OBSERVATION = "flitz-hosted-python-one-module-normalized-v2"
PROOF = "flitz-hosted-python-known-whole-module-closure-v1"
RECORD = "flitz-hosted-python-normalized-module-slot-v2"
REPORT = "flitz-hosted-python-normalized-union-v2"
EMBEDDED = frozenset(("EMBEDDED_UNITTEST_SELFTEST", "EMBEDDED_CUSTOM_SELFTEST"))
UNITTEST = frozenset(("UNITTEST_DISCOVERY", "UNITTEST_SCRIPT", "EMBEDDED_UNITTEST_SELFTEST"))
CUSTOM = frozenset(("CUSTOM_DIRECT", "EMBEDDED_CUSTOM_SELFTEST"))
SEPARATE = frozenset(("AST_CONTRACT", "TOOL_NEUTRAL", "EXTERNAL_CONSUMER"))
SUPPORT = UNITTEST | CUSTOM
MAX_FILES = 4096
MAX_SLOTS = 256
MAX_PHYSICAL = 2_000_000
MAX_STATEMENTS = 2_000_000
MAX_BRANCHES = 4_000_000
MAX_RECORD_BYTES = 65536
MAX_DOCUMENT_BYTES = 64 * 1024 * 1024
MAX_TOTAL_RECORD_BYTES = 16 * 1024 * 1024
COUNTS = frozenset(
    (
        "registered",
        "started",
        "passed",
        "skipped",
        "failed",
        "error",
        "expected_failure",
        "unexpected_success",
        "not_run",
    )
)
ROW_KEYS = frozenset(
    (
        "path",
        "class",
        "sha256",
        "statements",
        "hit",
        "missing",
        "trace",
        "statement_trace",
        "raw_arcs",
        "normalized_arcs",
        "branch_stats",
        "branch_executed_arcs",
        "branch_missing_arcs",
        "branch_exempt_arcs",
        "branch_reporter_no_branch",
        "explicit_zero_hit",
        "trace_measured",
        "excluded",
    )
)


def need(ok):
    if ok is not True:
        raise ValueError("hosted-normalized-union-hold")


def wire(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode(
        "ascii"
    )


def parse(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap)

    def pairs(items):
        result = {}
        for k, v in items:
            need(k not in result)
            result[k] = v
        return result

    def forbidden(_):
        raise ValueError("hosted-normalized-number")

    value = json.loads(raw, object_pairs_hook=pairs, parse_float=forbidden, parse_constant=forbidden)
    need(type(value) is dict and wire(value) == raw)
    return value


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def pin4(raw):
    need(type(raw) is bytes)
    blob = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return [len(raw), digest(raw), hashlib.sha1(blob, usedforsecurity=False).hexdigest(), digest(blob)]


def hash_ok(value):
    return type(value) is str and HASH.fullmatch(value) is not None


def oid_ok(value):
    return type(value) is str and OID.fullmatch(value) is not None


def pin_ok(value):
    return (
        type(value) is list
        and len(value) == 4
        and type(value[0]) is int
        and 0 <= value[0] <= MAX_DOCUMENT_BYTES
        and hash_ok(value[1])
        and oid_ok(value[2])
        and hash_ok(value[3])
    )


def path_ok(value):
    if type(value) is not str or not value.isascii() or not 0 < len(value) <= 1024:
        return False
    parts = value.split("/")
    return (
        len(parts) <= 16
        and value.endswith((".py", ".pyw"))
        and all(
            0 < len(p) <= 255
            and p not in (".", "..")
            and p.lower() != ".git"
            and p[-1] not in (" ", ".")
            and all(32 <= ord(ch) <= 126 and ch not in "\\:" for ch in p)
            for p in parts
        )
    )


def integer(value, low, high):
    return type(value) is int and low <= value <= high


def identity(value):
    need(
        type(value) is dict
        and set(value)
        == {
            "repo",
            "head",
            "tree",
            "run_id",
            "run_attempt",
            "runner_image",
            "python",
            "wheel_pin4",
            "mode",
            "tool_qualification_sha256",
        }
        and type(value["repo"]) is str
        and value["repo"] in REPOS
        and oid_ok(value["head"])
        and oid_ok(value["tree"])
        and integer(value["run_id"], 1, 2**63 - 1)
        and integer(value["run_attempt"], 1, 1000)
        and type(value["runner_image"]) is str
        and TAG.fullmatch(value["runner_image"]) is not None
        and type(value["python"]) is str
        and PYTHON.fullmatch(value["python"]) is not None
        and pin_ok(value["wheel_pin4"])
        and wire(value["wheel_pin4"]) == wire(WHEEL_PIN4)
        and value["mode"] == MODE
        and hash_ok(value["tool_qualification_sha256"])
    )


def validate_inventory(rows):
    need(type(rows) is list and 0 < len(rows) <= MAX_FILES)
    paths = []
    total = 0
    for row in rows:
        need(
            type(row) is dict
            and set(row) == {"path", "class", "role", "pin4", "physical_lines"}
            and path_ok(row["path"])
            and type(row["class"]) is str
            and row["class"] in ("maintained", "test")
            and type(row["role"]) is str
            and row["role"] in ("MAINTAINED", "ENTRY", "HELPER")
            and (row["class"] == "maintained") == (row["role"] == "MAINTAINED")
            and pin_ok(row["pin4"])
            and integer(row["physical_lines"], 0, MAX_PHYSICAL)
        )
        paths.append(row["path"])
        total += row["physical_lines"]
    need(
        paths == sorted(set(paths)) and 0 < total <= MAX_PHYSICAL and any(row["class"] == "maintained" for row in rows)
    )
    return {row["path"]: row for row in rows}


def validate_plan(plan, independently_reviewed_authority):
    need(type(plan) is dict and set(plan) == {"schema", "identity", "inventory", "slots"} and plan["schema"] == PLAN)
    identity(plan["identity"])
    rows = validate_inventory(plan["inventory"])
    # Separately reviewed source/route authority, not a plan-derived substitute.
    # A repository adapter must hold the exact current complete native source
    # census and all entry/fixture contracts before supplying this object.
    a = independently_reviewed_authority
    need(type(a) is dict and set(a) == {"schema", "identity", "inventory", "slots"} and a["schema"] == AUTHORITY)
    identity(a["identity"])
    validate_inventory(a["inventory"])
    need(
        wire(a["identity"]) == wire(plan["identity"])
        and wire(a["inventory"]) == wire(plan["inventory"])
        and wire(a["slots"]) == wire(plan["slots"])
    )
    slots = plan["slots"]
    need(type(slots) is list and 0 < len(slots) <= MAX_SLOTS)
    ids = []
    paths = []
    helper_paths = []
    for slot in slots:
        need(
            type(slot) is dict
            and set(slot)
            == {
                "slot_id",
                "entry_path",
                "helper_paths",
                "kind",
                "source_route_id",
                "entry_contract_pin4",
                "fixture_contract_pin4",
                "expected_registered",
                "expected_skipped",
                "expected_custom_checks",
                "expected_marker_sha256",
            }
            and type(slot["slot_id"]) is str
            and ID.fullmatch(slot["slot_id"]) is not None
            and type(slot["source_route_id"]) is str
            and ID.fullmatch(slot["source_route_id"]) is not None
            and type(slot["kind"]) is str
            and slot["kind"] in SUPPORT | SEPARATE
            and pin_ok(slot["entry_contract_pin4"])
            and pin_ok(slot["fixture_contract_pin4"])
        )
        kind = slot["kind"]
        entry = slot["entry_path"]
        helpers = slot["helper_paths"]
        need(type(helpers) is list and all(path_ok(p) and p in rows and rows[p]["role"] == "HELPER" for p in helpers))
        need(helpers == sorted(set(helpers)))
        if entry is None:
            # A helper-only external consumer is a declared, untraced route,
            # never an invented test entry or profile-producing process.
            need(kind == "EXTERNAL_CONSUMER" and bool(helpers))
        else:
            need(path_ok(entry) and entry in rows and entry not in helpers)
            if kind in EMBEDDED:
                need(rows[entry]["role"] == "MAINTAINED" and rows[entry]["class"] == "maintained")
            else:
                need(rows[entry]["role"] == "ENTRY" and rows[entry]["class"] == "test")
            paths.append(entry)
        n, skip = slot["expected_registered"], slot["expected_skipped"]
        checks, marker = slot["expected_custom_checks"], slot["expected_marker_sha256"]
        if kind in UNITTEST:
            need(integer(n, 1, 32768) and integer(skip, 0, n - 1) and checks is marker is None)
        elif kind in CUSTOM:
            need(n is skip is None and integer(checks, 1, 1_000_000) and hash_ok(marker))
        else:
            need(n is skip is checks is marker is None)
        ids.append(slot["slot_id"])
        helper_paths.extend(helpers)
    need(
        ids == sorted(set(ids))
        and len(paths) == len(set(paths))
        and {p for p in paths if rows[p]["role"] == "ENTRY"} == {p for p, r in rows.items() if r["role"] == "ENTRY"}
        and len(helper_paths) == len(set(helper_paths))
        and set(helper_paths) == {p for p, r in rows.items() if r["role"] == "HELPER"}
        and any(s["kind"] in SUPPORT for s in slots)
    )
    return {slot["slot_id"]: slot for slot in slots}


def lines(values, count):
    need(type(values) is list and all(integer(v, 1, count) for v in values))
    need(values == sorted(set(values)))
    return set(values)


def arcs(values, count, *, branch=False):
    need(
        type(values) is list
        and all(
            type(a) is list
            and len(a) == 2
            and all(integer(v, -count, count) and v != 0 for v in a)
            and (not branch or a[0] > 0)
            for a in values
        )
    )
    tuples = [tuple(a) for a in values]
    need(tuples == sorted(set(tuples)))
    return set(tuples)


def validate_baseline(plan, baseline, independently_reviewed_authority):
    slots = validate_plan(plan, independently_reviewed_authority)
    need(
        type(baseline) is dict
        and set(baseline) == {"schema", "identity", "plan_sha256", "files"}
        and baseline["schema"] == BASELINE
        and wire(baseline["identity"]) == wire(plan["identity"])
        and baseline["plan_sha256"] == digest(wire(plan))
    )
    rows = baseline["files"]
    refs = plan["inventory"]
    need(type(rows) is list and len(rows) == len(refs))
    line_total = branch_total = 0
    for row, ref in zip(rows, refs, strict=True):
        need(
            type(row) is dict
            and set(row)
            == {"path", "class", "role", "pin4", "physical_lines", "statements", "branch_arcs", "no_branch"}
            and wire({k: row[k] for k in ref}) == wire(ref)
        )
        count = row["physical_lines"]
        executable = lines(row["statements"], count)
        possible = arcs(row["branch_arcs"], count, branch=True)
        need({a for a, _ in possible} <= executable)
        by_start = {}
        for a, _ in possible:
            by_start[a] = by_start.get(a, 0) + 1
        need(all(n >= 2 for n in by_start.values()))
        lines(row["no_branch"], count)
        line_total += len(executable)
        branch_total += len(possible)
    need(0 < line_total <= MAX_STATEMENTS and 0 <= branch_total <= MAX_BRANCHES)
    return slots, line_total, branch_total


def proof_ok(plan, slot, proof, observation_pin):
    need(
        type(proof) is dict
        and set(proof)
        == {
            "schema",
            "identity",
            "slot_id",
            "entry_path",
            "entry_contract_pin4",
            "fixture_contract_pin4",
            "natural_rc",
            "group_closed",
            "source_closed",
            "fixture_closed",
            "complete_entry",
            "counts",
            "marker",
            "observation_pin4",
            "provider",
        }
        and proof["schema"] == PROOF
        and wire(proof["identity"]) == wire(plan["identity"])
        and proof["slot_id"] == slot["slot_id"]
        and proof["entry_path"] == slot["entry_path"]
        and wire(proof["entry_contract_pin4"]) == wire(slot["entry_contract_pin4"])
        and wire(proof["fixture_contract_pin4"]) == wire(slot["fixture_contract_pin4"])
        and type(proof["natural_rc"]) is int
        and proof["natural_rc"] == 0
        and proof["group_closed"]
        is proof["source_closed"]
        is proof["fixture_closed"]
        is proof["complete_entry"]
        is True
        and proof["provider"] is False
        and pin_ok(observation_pin)
        and observation_pin[0] > 0
        and wire(proof["observation_pin4"]) == wire(observation_pin)
    )
    kind = slot["kind"]
    if kind in UNITTEST:
        counts = proof["counts"]
        need(
            type(counts) is dict
            and set(counts) == COUNTS
            and all(integer(n, 0, 32768) for n in counts.values())
            and counts["registered"] == counts["started"] == slot["expected_registered"]
            and counts["skipped"] == slot["expected_skipped"]
            and counts["passed"] == counts["started"] - counts["skipped"] > 0
            and all(counts[k] == 0 for k in ("failed", "error", "expected_failure", "unexpected_success", "not_run"))
            and proof["marker"] is None
        )
    else:
        need(
            kind in CUSTOM
            and proof["counts"] is None
            and wire(proof["marker"])
            == wire({"sha256": slot["expected_marker_sha256"], "checks": slot["expected_custom_checks"]})
        )


def partition(possible, observed, no_branch):
    need(observed <= possible)
    remainder = possible - observed
    exempt = {a for a in remainder if a[0] in no_branch}
    return remainder - exempt, exempt


def verify_row(base, row):
    need(
        type(row) is dict
        and set(row) == ROW_KEYS
        and row["path"] == base["path"]
        and row["class"] == base["class"]
        and row["sha256"] == base["pin4"][1]
        and row["excluded"] == []
        and type(row["explicit_zero_hit"]) is type(row["trace_measured"]) is bool
    )
    count = base["physical_lines"]
    executable = lines(row["statements"], count)
    need(row["statements"] == base["statements"])
    traced = lines(row["trace"], count)
    translated = lines(row["statement_trace"], count)
    hit = lines(row["hit"], count)
    missing = lines(row["missing"], count)
    raw = arcs(row["raw_arcs"], count)
    normalized = arcs(row["normalized_arcs"], count)
    need(
        traced == {n for a in raw for n in a if n > 0}
        and hit == translated & executable
        and missing == executable - hit
        and row["explicit_zero_hit"] is (not hit)
    )
    if not row["trace_measured"]:
        need(not (traced or translated or raw or normalized or hit))
    possible = arcs(base["branch_arcs"], count, branch=True)
    no_branch = lines(row["branch_reporter_no_branch"], count)
    need(row["branch_reporter_no_branch"] == base["no_branch"])
    observed = arcs(row["branch_executed_arcs"], count, branch=True)
    absent = arcs(row["branch_missing_arcs"], count, branch=True)
    exempt = arcs(row["branch_exempt_arcs"], count, branch=True)
    need(
        observed == possible & normalized
        and {a for a, _ in observed} <= hit
        and (absent, exempt) == partition(possible, observed, no_branch)
    )
    stats = []
    for line in sorted({a for a, _ in possible}):
        stats.append([line, sum(a == line for a, _ in possible), sum(a == line for a, _ in observed | exempt)])
    need(wire(row["branch_stats"]) == wire(stats))
    return hit, observed, row["trace_measured"]


def bitmap(indices, count):
    need(type(count) is int and count >= 0 and type(indices) is set and all(integer(i, 0, count - 1) for i in indices))
    data = bytearray((count + 7) // 8)
    for i in indices:
        data[i // 8] |= 1 << (i % 8)
    return base64.b64encode(data).decode("ascii")


def unbitmap(value, count):
    need(
        type(value) is str and value.isascii() and len(value) <= MAX_RECORD_BYTES and type(count) is int and count >= 0
    )
    try:
        data = base64.b64decode(value, validate=True)
    except ValueError:
        raise ValueError("hosted-normalized-bitmap") from None
    need(
        len(data) == (count + 7) // 8
        and base64.b64encode(data).decode("ascii") == value
        and (not count % 8 or not (data[-1] >> (count % 8)))
    )
    return data


def present(data, index):
    return bool(data[index // 8] & (1 << (index % 8)))


def header(plan, baseline, slot_id, state):
    return {
        "schema": RECORD,
        "identity": plan["identity"],
        "plan_sha256": digest(wire(plan)),
        "baseline_sha256": digest(wire(baseline)),
        "slot_id": slot_id,
        "state": state,
    }


def compact_profile(plan, baseline, independently_reviewed_authority, observation_raw, proof_raw, approved_proof_pin4):
    """Pure conversion after an independently held current protected parent proof.

    The repo-specific owner has already reconciled raw and normalized arcs
    with the exact real reporter.  No arbitrary child output or supplied
    hash alone is a qualification authority.
    """
    slots, lc, bc = validate_baseline(plan, baseline, independently_reviewed_authority)
    need(pin_ok(approved_proof_pin4) and wire(pin4(proof_raw)) == wire(approved_proof_pin4))
    proof = parse(proof_raw, MAX_RECORD_BYTES)
    obs = parse(observation_raw, MAX_DOCUMENT_BYTES)
    need(
        set(obs) == {"schema", "identity", "plan_sha256", "baseline_sha256", "slot_id", "files"}
        and obs["schema"] == OBSERVATION
        and wire(obs["identity"]) == wire(plan["identity"])
        and obs["plan_sha256"] == digest(wire(plan))
        and obs["baseline_sha256"] == digest(wire(baseline))
        and type(obs["slot_id"]) is str
        and obs["slot_id"] in slots
    )
    slot_id = obs["slot_id"]
    slot = slots[slot_id]
    proof_ok(plan, slot, proof, pin4(observation_raw))
    rows = obs["files"]
    refs = baseline["files"]
    need(type(rows) is list and len(rows) == len(refs))
    si = set()
    bi = set()
    tm = set()
    line_offset = branch_offset = 0
    for index, (base, row) in enumerate(zip(refs, rows, strict=True)):
        hit, observed, measured = verify_row(base, row)
        si.update(line_offset + i for i, line in enumerate(base["statements"]) if line in hit)
        bi.update(branch_offset + i for i, arc in enumerate(base["branch_arcs"]) if tuple(arc) in observed)
        if measured:
            tm.add(index)
        line_offset += len(base["statements"])
        branch_offset += len(base["branch_arcs"])
    need((line_offset, branch_offset) == (lc, bc))
    record = header(plan, baseline, slot_id, "PROFILE")
    record.update(
        proof=proof,
        proof_pin4=approved_proof_pin4,
        statement_hits=bitmap(si, lc),
        branch_observed=bitmap(bi, bc),
        trace_measured=bitmap(tm, len(refs)),
    )
    raw = wire(record)
    need(len(raw) <= MAX_RECORD_BYTES)
    return raw


def nonprofile_record(plan, baseline, independently_reviewed_authority, slot_id, state, reason, natural):
    """Only explicit disposition metadata, no event or test credit."""
    slots, _, _ = validate_baseline(plan, baseline, independently_reviewed_authority)
    need(type(slot_id) is str and slot_id in slots)
    return nonprofile_value(plan, baseline, slots[slot_id], state, reason, natural)


def nonprofile_value(plan, baseline, slot, state, reason, natural):
    need(type(state) is str and type(reason) is str)
    kind = slot["kind"]
    slot_id = slot["slot_id"]
    if kind in SEPARATE:
        need(state == "UNTRACED_SEPARATE_OWNER_NOT_RUN" and reason == "SEPARATE_OWNER_NOT_RUN" and natural is None)
    elif state == "HOLD_RECEIPT":
        need(
            reason in ("AUTHORITY_HOLD", "KNOWN_RECEIPT_HOLD", "CAPACITY_HOLD", "KNOWN_TEST_FAILURE")
            and type(natural) is int
            and natural == 78
        )
    elif state == "UNKNOWN_NO_CONTACT":
        need(reason == "UNKNOWN_NO_CONTACT" and (natural is None or type(natural) is int and natural == 79))
    else:
        need(
            state == "UNAVAILABLE"
            and reason in ("NOT_RUN", "PRELAUNCH_CAPACITY", "UNSUPPORTED_ROUTE")
            and natural is None
        )
    row = header(plan, baseline, slot_id, state)
    row.update(reason=reason, outer_natural_rc=natural)
    return wire(row)


def merge_profiles(plan, baseline, independently_reviewed_authority, records, approved_record_pins):
    """Fail closed on missing/redacted/duplicate slot custody before union.

    Approved record pins are independently supplied from the trusted
    same-event owner/transport manifest, never manufactured by this function.
    This result is local evidence only, not a provider-upload admission.
    """
    slots, lc, bc = validate_baseline(plan, baseline, independently_reviewed_authority)
    need(
        type(records) is dict
        and type(approved_record_pins) is dict
        and set(records) == set(approved_record_pins) == set(slots)
    )
    total = 0
    for slot_id in sorted(slots):
        raw = records[slot_id]
        p = approved_record_pins[slot_id]
        need(type(raw) is bytes and 0 < len(raw) <= MAX_RECORD_BYTES and pin_ok(p) and wire(pin4(raw)) == wire(p))
        total += len(raw)
    need(total <= MAX_TOTAL_RECORD_BYTES)
    statements = bytearray((lc + 7) // 8)
    branches = bytearray((bc + 7) // 8)
    measured = bytearray((len(baseline["files"]) + 7) // 8)
    status = []
    profiles = 0
    for slot_id in sorted(slots):
        raw = records[slot_id]
        row = parse(raw, MAX_RECORD_BYTES)
        slot = slots[slot_id]
        need(type(row.get("state")) is str)
        expected_header = header(plan, baseline, slot_id, row["state"])
        need(set(expected_header) <= set(row) and wire({k: row[k] for k in expected_header}) == wire(expected_header))
        state = row["state"]
        if state != "PROFILE":
            need(
                set(row) == set(expected_header) | {"reason", "outer_natural_rc"}
                and wire(row) == nonprofile_value(plan, baseline, slot, state, row["reason"], row["outer_natural_rc"])
            )
            status.append(
                {
                    "slot_id": slot_id,
                    "entry_path": slot["entry_path"],
                    "kind": slot["kind"],
                    "source_route_id": slot["source_route_id"],
                    "helper_paths": slot["helper_paths"],
                    "state": state,
                    "reason": row["reason"],
                    "record_pin4": approved_record_pins[slot_id],
                }
            )
            continue
        need(
            set(row)
            == set(expected_header) | {"proof", "proof_pin4", "statement_hits", "branch_observed", "trace_measured"}
            and type(row["proof"]) is dict
            and "observation_pin4" in row["proof"]
            and pin_ok(row["proof_pin4"])
            and wire(row["proof_pin4"]) == wire(pin4(wire(row["proof"])))
        )
        proof_ok(plan, slot, row["proof"], row["proof"]["observation_pin4"])
        sr = unbitmap(row["statement_hits"], lc)
        br = unbitmap(row["branch_observed"], bc)
        tr = unbitmap(row["trace_measured"], len(baseline["files"]))
        # Recheck compact relationships independently of the projection owner:
        # no hits credited for a file absent from the shard's measured set,
        # and a credited branch starts at a credited executable statement.
        lo = bo = 0
        for index, base in enumerate(baseline["files"]):
            line_hits = {line for i, line in enumerate(base["statements"]) if present(sr, lo + i)}
            arc_hits = {tuple(a) for i, a in enumerate(base["branch_arcs"]) if present(br, bo + i)}
            need((not (line_hits or arc_hits) or present(tr, index)) and {a for a, _ in arc_hits} <= line_hits)
            lo += len(base["statements"])
            bo += len(base["branch_arcs"])
        need((lo, bo) == (lc, bc))
        for target, incoming in ((statements, sr), (branches, br), (measured, tr)):
            need(len(target) == len(incoming))
            for i, b in enumerate(incoming):
                target[i] |= b
        profiles += 1
        status.append(
            {
                "slot_id": slot_id,
                "entry_path": slot["entry_path"],
                "kind": slot["kind"],
                "source_route_id": slot["source_route_id"],
                "helper_paths": slot["helper_paths"],
                "state": state,
                "reason": None,
                "record_pin4": approved_record_pins[slot_id],
            }
        )
    need(profiles > 0)
    out = []
    lo = bo = 0
    for index, base in enumerate(baseline["files"]):
        executable = set(base["statements"])
        possible = {tuple(a) for a in base["branch_arcs"]}
        hit = {line for i, line in enumerate(base["statements"]) if present(statements, lo + i)}
        observed = {tuple(a) for i, a in enumerate(base["branch_arcs"]) if present(branches, bo + i)}
        missing_branch, exempt = partition(possible, observed, set(base["no_branch"]))
        out.append(
            {
                "path": base["path"],
                "class": base["class"],
                "role": base["role"],
                "pin4": base["pin4"],
                "physical_lines": base["physical_lines"],
                "statements": base["statements"],
                "hit": sorted(hit),
                "missing": sorted(executable - hit),
                "branch_arcs": base["branch_arcs"],
                "branch_observed": [list(a) for a in sorted(observed)],
                "branch_missing": [list(a) for a in sorted(missing_branch)],
                "branch_reporter_exempt": [list(a) for a in sorted(exempt)],
                "branch_reporter_no_branch": base["no_branch"],
                "explicit_zero_hit": not hit,
                "trace_measured": present(measured, index),
                "excluded": [],
            }
        )
        lo += len(executable)
        bo += len(possible)
    need((lo, bo) == (lc, bc))
    totals = {}
    for kind in ("maintained", "test"):
        rows = [r for r in out if r["class"] == kind]
        observed_count = sum(len(r["branch_observed"]) for r in rows)
        exempt_count = sum(len(r["branch_reporter_exempt"]) for r in rows)
        totals[kind] = {
            "files": len(rows),
            "lines": sum(len(r["statements"]) for r in rows),
            "hit": sum(len(r["hit"]) for r in rows),
            "missed": sum(len(r["missing"]) for r in rows),
            "branches": sum(len(r["branch_arcs"]) for r in rows),
            "branches_observed_arcs": observed_count,
            "branches_reporter_exempt": exempt_count,
            "branches_supplier_hit": observed_count + exempt_count,
            "branches_missing": sum(len(r["branch_missing"]) for r in rows),
            "zero_file_hits": sum(r["explicit_zero_hit"] for r in rows),
        }
    return {
        "schema": REPORT,
        "identity": plan["identity"],
        "plan_sha256": digest(wire(plan)),
        "baseline_sha256": digest(wire(baseline)),
        "independent_route_authority_sha256": digest(wire(independently_reviewed_authority)),
        "files": out,
        "slot_status": status,
        "complete_source_roster": len(out),
        "complete_slot_roster": len(slots),
        "complete_entry_roster": sum(s["entry_path"] is not None for s in slots.values()),
        "complete_helper_roster": sum(len(s["helper_paths"]) for s in slots.values()),
        "accepted_profiles": profiles,
        "complete_supported_slots": all(r["state"] == "PROFILE" for r in status if r["kind"] in SUPPORT),
        "whole_entry_roster_profiled": all(r["state"] == "PROFILE" for r in status if r["entry_path"] is not None),
        "whole_slot_roster_profiled": profiles == len(slots),
        "totals_by_source_class": totals,
        "provider": False,
        "provider_admission": "SEPARATE_REQUIRED",
    }
