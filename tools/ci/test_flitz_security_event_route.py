"""Original synthetic controls for the same-job FLITZ event/source adapter."""

import copy
import hashlib
import unittest
from collections import Counter

import flitz_security_coverage as coverage
import flitz_security_event_route as event_route
import flitz_security_route as route

REPOS = {
    "strmt7/FlitzZip": ("sha1", 40),
    "strmt7/FlitzFS": ("sha1", 40),
    "strmt7/FlitzRAM": ("sha256", 64),
}
# Independent exact selected source literals, not read from the actor table.
PINS = (
    (
        "flitz_security_coverage.py",
        17471,
        "e5b42e9d781ad35b0fba3fa9285121875d368350692b5ec56867b19cefc4e668",
        "23854ba3d88333c5247cffab01a7570545c3fd43",
        "66f3e67ad4dbb27868b872572d5c4c5ce3c11f906b7fec3b80ff6cdcc238ef75",
    ),
    (
        "flitz_native_coverage_hosted.py",
        47191,
        "ffdef1d472a22ac5ed7bded2cacce2f85cb36d106585c92e8b8d83c80d4d3e8e",
        "3613cbd541a3e3fc78133168b967f090b6babb0a",
        "42278268a19a89b8babeae46ae1e442c73b9b13cfb02c126750e429f9b1485fd",
    ),
    (
        "flitz_security_route.py",
        20753,
        "ce73c9cf5decc002100120b613c58de775a9496a694bade541348b4df928d551",
        "831cd27452f15f906626b6b01c2728dc0746bbf8",
        "7e41451f5d8b780b9bbf3af308c3c92a8f332fffefc2a9ea9f087fbbc65f65ab",
    ),
    (
        "test_flitz_security_route.py",
        21656,
        "418163b03bfd7c2b1420b1c0243344b5389481152e19f405df1d868dff18c597",
        "79a4b8014703c1fffb685e748c1bcc4a57bfbfd6",
        "5fdee50c27fd27408fa7ac9e7c5581a2267666239269f84a5eabae2ccde0da9d",
    ),
)
CURRENT_RECEIPT = "a" * 64
PRIOR_RECEIPT = "b" * 64
NOT_REQUESTED = {"state": "NOT_REQUESTED", "receiptSHA256": None}
MISSING = {"state": "KNOWN_MISSING", "receiptSHA256": PRIOR_RECEIPT}
COMPLETE = {"state": "COMPLETE_HELD", "receiptSHA256": PRIOR_RECEIPT}


def native(fmt, kind, body):
    return hashlib.new(
        fmt, (kind + " " + str(len(body)) + "\0").encode("ascii") + body, usedforsecurity=False
    ).hexdigest()


def source_roles(fmt):
    return [
        {
            "path": "tools/ci/" + name,
            "mode": "100644",
            "native": one if fmt == "sha1" else two,
            "bytes": n,
            "sha256": strong,
            "classes": ["python_source", "tooling"],
        }
        for name, n, strong, one, two in PINS
    ]


def blob(fmt, path, body=b"x", mode="100644", classes=("native_source",)):
    if mode == "160000":
        return {
            "path": path,
            "mode": mode,
            "native": ("ab" * (20 if fmt == "sha1" else 32)),
            "bytes": None,
            "sha256": None,
            "classes": ["special_tracked_unassessed"],
            "externalCommit": "UNASSESSED_NO_FETCH",
        }
    if mode == "120000":
        classes = ("special_tracked_unassessed",)
    return {
        "path": path,
        "mode": mode,
        "native": native(fmt, "blob", body),
        "bytes": len(body),
        "sha256": hashlib.sha256(body).hexdigest(),
        "classes": list(classes),
    }


def tree(fmt, rows):
    # Independent recursive direct-child serialization, no adapter function.
    # All test rows use exact known ASCII names except deliberate refusals.
    root = {}
    directory_count = 0
    for row in rows:
        parts = row["path"].split("/")
        branch = root
        for word in parts[:-1]:
            branch = branch.setdefault(word, {})
        branch[parts[-1]] = (row["mode"], row["native"])

    def pack(branch):
        nonlocal directory_count
        directory_count += 1
        fragments = []
        order = sorted(branch, key=lambda x: (x + ("/" if isinstance(branch[x], dict) else "")).encode("ascii"))
        for name in order:
            value = branch[name]
            mode, oid = ("40000", pack(value)) if isinstance(value, dict) else value
            fragments.append(mode.encode() + b" " + name.encode("ascii") + b"\0" + bytes.fromhex(oid))
        return native(fmt, "tree", b"".join(fragments))

    return pack(root), directory_count


def raw_commit(fmt, root, parents=(), extra=b""):
    body = b"tree " + root.encode() + b"\n"
    body += b"".join(b"parent " + p.encode() + b"\n" for p in parents)
    body += b"author Fixture <f@example.invalid> 0 +0000\n"
    body += b"committer Fixture <f@example.invalid> 0 +0000\n" + extra + b"\nsynthetic only\n"
    return native(fmt, "commit", body), body


def seal_census(c):
    body = {k: v for k, v in c.items() if k != "censusSHA256"}
    return coverage.canonical(body | {"censusSHA256": hashlib.sha256(coverage.canonical(body)).hexdigest()})


def census(repo, rows, parents=(), extra=b""):
    fmt, _ = REPOS[repo]
    rows = sorted(copy.deepcopy(rows), key=lambda x: x["path"])
    root, nodes = tree(fmt, rows)
    head, commit = raw_commit(fmt, root, parents, extra)
    unique = {r["native"]: (r["bytes"], r["sha256"]) for r in rows if r["mode"] != "160000"}
    counts = Counter(tag for row in rows for tag in row["classes"])
    c = {
        "schema": "flitz-native-source-census/1",
        "repository": repo,
        "format": fmt,
        "head": head,
        "ref": "refs/heads/main",
        "tree": root,
        "treeObjects": nodes,
        "trackedLeaves": len(rows),
        "uniqueBlobs": len(unique),
        "uniqueBytes": sum(p[0] for p in unique.values()),
        "roleBytes": sum(r["bytes"] for r in rows if r["mode"] != "160000"),
        "classCounts": dict(counts),
        "rows": rows,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    return head, commit, seal_census(c)


def event(repo, head, before, name="push", created=False):
    fmt, _ = REPOS[repo]
    return {
        "schema": "flitz-native-route-event/1",
        "repository": repo,
        "format": fmt,
        "head": head,
        "workflowSHA": head,
        "ref": "refs/heads/main",
        "event": name,
        "run": "123",
        "attempt": 1,
        "public": True,
        "forced": False,
        "deleted": False,
        "created": created if name == "push" else None,
        "before": before if name == "push" else None,
        "after": head if name == "push" else None,
        "expectedHead": head if name == "workflow_dispatch" else None,
    }


def pair(repo, old_rows=None, new_rows=None, extra_parents=()):
    fmt, _ = REPOS[repo]
    if old_rows is None:
        old_rows = [*source_roles(fmt), blob(fmt, "src/codec.cpp", b"old")]
    if new_rows is None:
        new_rows = [*source_roles(fmt), blob(fmt, "src/codec.cpp", b"new")]
    old_head, old_commit, old_census = census(repo, old_rows)
    head, commit, current_census = census(repo, new_rows, (old_head, *extra_parents))
    return event(repo, head, old_head), commit, current_census, old_commit, old_census


def run(fixture, prior=COMPLETE, old=True):
    ev, cm, cu, pc, pr = fixture
    return event_route.derive(
        route.canonical(ev), cm, cu, CURRENT_RECEIPT, prior, pc if old else None, pr if old else None
    )


def local_snapshot(rows, mark):
    ordered = sorted(rows)
    return {
        "head": mark * 40,
        "tree": "f" * 40,
        "rosterSHA256": route.digest(route.canonical(ordered)),
        "rows": ordered,
    }


def complete_receipt(result, method="source-census"):
    profile = event_route.method_profiles(result["repository"])[method]
    return {
        "method": method,
        "jobState": "success",
        "receiptState": "COMPLETE_QUALIFIED_EXTERNAL",
        "head": result["head"],
        "tree": result["tree"],
        "profileSHA256": profile["profileSHA256"],
        "receiptSHA256": CURRENT_RECEIPT,
        "knownRetired": True,
    }


class Tests(unittest.TestCase):
    def assert_hold(self, result, reason=None):
        self.assertEqual(result["state"], "HOLD_INPUT")
        if reason is not None:
            self.assertEqual(result["reason"], reason)
        self.assertTrue(result["broadConfiguredRequired"])
        self.assertFalse(result["scannerExecution"])
        self.assertFalse(result["invocationAuthorized"])
        self.assertFalse(result["uploadAuthorized"])
        self.assertFalse(result["newSkipAuthorized"])

    def assert_shadow(self, result, comparison, reason):
        self.assertEqual(result["state"], "SHADOW_ROUTE_INTENT")
        self.assertEqual(result["reason"], reason)
        self.assertEqual(result["route"]["comparison"], comparison)
        self.assertTrue(result["route"]["broadConfiguredRequired"])
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual(result["actualCoverage"], "UNASSESSED")
        self.assertFalse(result["scannerExecution"])
        self.assertFalse(result["invocationAuthorized"])
        self.assertFalse(result["uploadAuthorized"])
        self.assertFalse(result["newSkipAuthorized"])
        self.assertEqual(set(result["route"]["methods"]), set(route.METHODS))

    def test_exact_immediate_native_all_three(self):
        for repo, (fmt, width) in REPOS.items():
            f = pair(repo)
            result = run(f)
            self.assert_shadow(result, "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT")
            self.assertEqual(result["objectFormat"], fmt)
            self.assertEqual(len(result["tree"]), width)
            self.assertEqual(result["currentLeaves"], 5)
            self.assertEqual(result["priorLeaves"], 5)
            self.assertEqual(result["route"]["statusCounts"], {"A": 0, "M": 1, "D": 0, "R": 0, "C": 0})
            self.assertEqual(result["route"]["methods"]["source-census"], "REQUIRED_CURRENT")
            self.assertEqual(result["route"]["methods"]["clang-configured"], "HOLD_GRAPH_UNASSESSED")
            self.assertEqual(result["route"]["methods"]["deepsource-service-hold"], "HOLD_SERVICE_QUOTA_AUTHORITY")

    def test_adm_exact_structural_mode_move_and_copy_without_heuristic(self):
        repo = "strmt7/FlitzZip"
        fmt, _ = REPOS[repo]
        roles = source_roles(fmt)
        old = [
            *roles,
            blob(fmt, "src/old.cpp", b"same"),
            blob(fmt, "src/mode.cpp", b"x"),
            blob(fmt, "src/keep.cpp", b"duplicate"),
        ]
        new = [
            *roles,
            blob(fmt, "src/new.cpp", b"same"),
            blob(fmt, "src/mode.cpp", b"x", mode="100755"),
            blob(fmt, "src/keep.cpp", b"duplicate"),
            blob(fmt, "src/copy.cpp", b"duplicate"),
        ]
        result = run(pair(repo, old, new))
        self.assert_shadow(result, "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT")
        self.assertEqual(result["route"]["statusCounts"], {"A": 2, "M": 1, "D": 1, "R": 0, "C": 0})
        self.assertEqual(result["route"]["changedRows"], 4)
        self.assertIn("STRUCTURAL_CHANGE", result["route"]["reasons"])

    def test_initial_manual_schedule_and_no_prior(self):
        for repo, (_, width) in REPOS.items():
            f = pair(repo)
            ev, cm, cu, _, _ = f
            variants = (
                (event(repo, ev["head"], "0" * width, created=True), "INITIAL", "INITIAL_EVENT"),
                (event(repo, ev["head"], None, "workflow_dispatch"), "MANUAL", "FULL_EVENT"),
                (event(repo, ev["head"], None, "schedule"), "PERIODIC", "FULL_EVENT"),
            )
            for new_event, comparison, reason in variants:
                r = event_route.derive(route.canonical(new_event), cm, cu, CURRENT_RECEIPT, NOT_REQUESTED)
                self.assert_shadow(r, comparison, reason)
                self.assertIsNone(r["priorLeaves"])
                self.assertEqual(r["route"]["changedRows"], 0)

    def test_merge_first_parent_and_multi_push_broad(self):
        repo = "strmt7/FlitzRAM"
        second = "2" * 64
        f = pair(repo, extra_parents=(second,))
        self.assert_shadow(run(f), "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT")
        for before in (second, "3" * 64):
            ev = dict(f[0], before=before)
            result = run((ev, *f[1:]), NOT_REQUESTED, old=False)
            self.assert_shadow(result, "UNAVAILABLE", "BEFORE_NOT_IMMEDIATE_FIRST_PARENT")
            self.assertIsNone(result["priorLeaves"])
            self.assert_hold(run((ev, *f[1:])))

    def test_known_missing_immediate_only_and_unknown_sticky(self):
        f = pair("strmt7/FlitzFS")
        self.assert_shadow(run(f, MISSING, old=False), "UNAVAILABLE", "KNOWN_IMMEDIATE_PARENT_MISSING")
        self.assert_hold(run(f, NOT_REQUESTED, old=False), "PRIOR_IMMEDIATE_UNOBSERVED")
        self.assert_hold(run(f, {"state": "UNKNOWN", "receiptSHA256": PRIOR_RECEIPT}, old=False), "PRIOR_STATE")
        self.assert_hold(run(f, MISSING), "PRIOR_UNEXPECTED_INPUT")
        self.assert_hold(run((dict(f[0], before="c" * 40), *f[1:]), MISSING, old=False), "PRIOR_UNEXPECTED_INPUT")
        self.assert_hold(run((dict(f[0]), f[1] + b"x", *f[2:]), MISSING, old=False), "COMMIT_NATIVE")

    def test_current_source_roles_exact_and_before_need_not_have_new_roles(self):
        repo = "strmt7/FlitzZip"
        fmt, _ = REPOS[repo]
        old = [blob(fmt, "src/codec.cpp", b"x")]
        new = [*source_roles(fmt), blob(fmt, "src/codec.cpp", b"x")]
        result = run(pair(repo, old, new))
        self.assert_shadow(result, "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT")
        self.assertEqual(result["route"]["statusCounts"]["A"], 4)
        mutated = copy.deepcopy(new)
        mutated[0]["sha256"] = "c" * 64
        self.assert_hold(run(pair(repo, old, mutated)), "CENSUS_CURRENT_SOURCE_ROLE")

    def test_event_strict_types_native_and_unsupported_pr(self):
        f = pair("strmt7/FlitzRAM")
        ev = f[0]
        bad = [
            {"schema": "x"},
            {"repository": "strmt7/foreign"},
            {"format": "sha1"},
            {"workflowSHA": "1" * 64},
            {"attempt": True},
            {"attempt": 2},
            {"public": 1},
            {"forced": True},
            {"deleted": True},
            {"created": 1},
            {"created": True},
            {"before": "0" * 64},
            {"before": "a" * 40},
            {"before": ev["head"]},
            {"after": "1" * 64},
            {"expectedHead": ev["head"]},
            {"ref": "refs/heads/other"},
            {"event": "pull_request"},
            {"run": "01"},
            {"run": "0"},
            {"extra": "x"},
        ]
        for change in bad:
            self.assert_hold(run((dict(ev, **change), *f[1:])))
        raw = route.canonical(ev)
        self.assert_hold(
            event_route.derive(raw[:-1] + b',"attempt":1}', f[1], f[2], CURRENT_RECEIPT, COMPLETE, f[3], f[4])
        )
        self.assert_hold(
            event_route.derive(
                b" " * (event_route.MAX_EVENT_BYTES + 1), f[1], f[2], CURRENT_RECEIPT, COMPLETE, f[3], f[4]
            ),
            "EVENT_EXTENT",
        )

    def test_native_commit_tree_parent_duplicate_extra_and_caps(self):
        for repo, (fmt, width) in REPOS.items():
            f = pair(repo)
            current = route.decode(f[2])
            root = current["tree"]
            old = f[0]["before"]
            valid = event_route.commit_identity(fmt, width, f[0]["head"], f[1])
            self.assertEqual(valid, (root, (old,)))
            bad_raw = [
                raw_commit(fmt, root, (old, old)),
                raw_commit(fmt, root, (old,), b"parent " + ("2" * width).encode() + b"\n"),
                raw_commit(fmt, root, ("1" * (width - 1),)),
                raw_commit(fmt, root, ("0" * width,)),
                raw_commit(fmt, root, (old,), b"tree " + root.encode() + b"\n"),
                raw_commit(fmt, root, (old,), b"parent\t" + old.encode() + b"\n"),
                raw_commit(fmt, root, tuple(f"{i:0{width}x}" for i in range(1, event_route.MAX_PARENT + 2))),
            ]
            for head, raw in bad_raw:
                with self.assertRaises((event_route.Hold, ValueError)):
                    event_route.commit_identity(fmt, width, head, raw)
            with self.assertRaises(event_route.Hold):
                event_route.commit_identity(fmt, width, f[0]["head"], b"x" * (event_route.MAX_COMMIT + 1))

    def test_census_digest_count_shape_order_classes_alias_and_native(self):
        f = pair("strmt7/FlitzZip")
        c = route.decode(f[2])
        changes = [
            {"trackedLeaves": True},
            {"uniqueBlobs": True},
            {"uniqueBytes": -1},
            {"roleBytes": c["roleBytes"] + 1},
            {"treeObjects": c["treeObjects"] + 1},
            {"classCounts": {"native_source": True}},
            {"rows": c["rows"][::-1]},
            {"rows": c["rows"][:-1]},
            {"rows": c["rows"] + [c["rows"][-1]]},
            {"tree": "b" * 40},
            {"rawTransport": "YES"},
            {"analyzerCoverage": "CLEAN"},
            {"extra": "x"},
        ]
        for changeset in changes:
            self.assert_hold(run((f[0], f[1], seal_census(dict(c, **changeset)), f[3], f[4])))
        for field, value in (
            ("classes", ["other_tracked"]),
            ("mode", "100600"),
            ("path", "Src/./codec.cpp"),
            ("sha256", "z" * 64),
            ("bytes", True),
        ):
            bad = copy.deepcopy(c)
            bad["rows"][0][field] = value
            self.assert_hold(run((f[0], f[1], seal_census(bad), f[3], f[4])))
        corrupted = coverage.canonical(dict(c, censusSHA256="c" * 64))
        self.assert_hold(run((f[0], f[1], corrupted, f[3], f[4])), "CENSUS_DIGEST")

    def test_native_tree_prefix_windows_alias_and_empty_node_hold(self):
        repo = "strmt7/FlitzZip"
        fmt, _ = REPOS[repo]
        base = source_roles(fmt)
        for alien in ("src/CON.txt", "src/bad?.cpp", "src/ lead.cpp", "src/DOT./a.cpp"):
            f = pair(repo, base, [*base, blob(fmt, alien)])
            self.assert_hold(run(f))
        f = pair(repo, base, [*base, blob(fmt, "Src/a.cpp"), blob(fmt, "src/b.cpp")])
        self.assert_hold(run(f))
        f = pair(repo)
        c = route.decode(f[2])
        self.assert_hold(
            run((f[0], f[1], seal_census(dict(c, treeObjects=c["treeObjects"] + 1)), f[3], f[4])), "CENSUS_NATIVE_TREE"
        )

    def test_prior_shared_oid_extent_disagreement_even_native_tree_equal(self):
        repo = "strmt7/FlitzZip"
        fmt, _ = REPOS[repo]
        roles = source_roles(fmt)
        rows = [*roles, blob(fmt, "src/keep.cpp", b"same")]
        f = pair(repo, rows, rows)
        prior = route.decode(f[4])
        target = next(x for x in prior["rows"] if x["path"] == "src/keep.cpp")
        target["bytes"] += 1
        prior["uniqueBytes"] += 1
        prior["roleBytes"] += 1
        self.assert_hold(run((f[0], f[1], f[2], f[3], seal_census(prior))), "PAIR_OBJECT_ALIAS")
        prior = route.decode(f[4])
        next(x for x in prior["rows"] if x["path"] == "src/keep.cpp")["sha256"] = "d" * 64
        self.assert_hold(run((f[0], f[1], f[2], f[3], seal_census(prior))), "PAIR_OBJECT_ALIAS")

    def test_special_tracked_no_fetch_and_no_complete_scope_claim(self):
        repo = "strmt7/FlitzRAM"
        fmt, _ = REPOS[repo]
        base = source_roles(fmt)
        new = [*base, blob(fmt, "support/link", b"../data", "120000"), blob(fmt, "vendor/sub", mode="160000")]
        r = run(pair(repo, base, new))
        self.assert_shadow(r, "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT")
        self.assertIn("SPECIAL_TRACKED_PRESENT", r["route"]["reasons"])
        self.assertEqual(r["route"]["statusCounts"]["A"], 2)

    def test_exact_empty_delta_still_broad_and_prior_required(self):
        repo = "strmt7/FlitzFS"
        rows = source_roles("sha1")
        f = pair(repo, rows, rows)
        result = run(f)
        self.assert_shadow(result, "COMPLETE_ANCESTOR", "EXACT_IMMEDIATE_FIRST_PARENT")
        self.assertEqual(result["route"]["changedRows"], 0)
        self.assertIn("EMPTY_SUBJECT_DELTA", result["route"]["reasons"])
        self.assert_hold(run(f, NOT_REQUESTED, old=False), "PRIOR_IMMEDIATE_UNOBSERVED")

    def test_delta_cap_exact_and_one_over_no_truncate(self):
        old_rows = [[f"src/old{i:05}.cpp", "100644", "a" * 40, 1] for i in range(5000)]
        new_rows = [[f"src/new{i:05}.cpp", "100644", "b" * 40, 1] for i in range(5001)]
        old = local_snapshot(old_rows, "c")
        exact = local_snapshot(new_rows[:-1], "d")
        overflow = local_snapshot(new_rows, "e")
        self.assertEqual(len(event_route.delta(old, exact, 40)), 10000)
        with self.assertRaisesRegex(event_route.Hold, "^DELTA_CAP$"):
            event_route.delta(old, overflow, 40)

    def test_projected_route_input_byte_cap_no_partial_delta(self):
        repo = "strmt7/FlitzZip"
        fmt, _ = REPOS[repo]
        prefix = "src/" + "/".join(c * 105 for c in "abcde") + "/"
        paths = [prefix + f"x{i:04}.cpp" for i in range(2100)]
        old = [*source_roles(fmt), *(blob(fmt, path, b"x") for path in paths)]
        new = [*source_roles(fmt), *(blob(fmt, path, b"y") for path in paths)]
        f = pair(repo, old, new)
        self.assertLess(len(f[2]), route.MAX_BODY)
        self.assertLess(len(f[4]), route.MAX_BODY)
        self.assert_hold(run(f), "ROUTE_INPUT_CAP")

    def test_terminal_absent_skipped_success_without_complete_never_pass(self):
        r = run(pair("strmt7/FlitzZip"))
        g = event_route.terminal_gate(r, [])
        self.assertEqual(g["state"], "HOLD_EXPECTED_METHODS")
        self.assertEqual(g["expectedMethods"], 21)
        self.assertEqual(g["heldMethods"], 20)
        self.assertEqual(g["observedMethodScopes"], 0)
        self.assertEqual(g["notEventApplicable"], 1)
        row = complete_receipt(r)
        for job, receipt, retired, reason in (
            ("skipped", "ABSENT", False, "HOLD_JOB_SKIPPED"),
            ("failure", "ABSENT", False, "HOLD_JOB_NOT_SUCCESS"),
            ("cancelled", "UNKNOWN", False, "HOLD_JOB_NOT_SUCCESS"),
            ("pending", "ABSENT", False, "HOLD_JOB_NOT_SUCCESS"),
            ("success", "ABSENT", False, "HOLD_INCOMPLETE_RECEIPT"),
            ("success", "PARTIAL", True, "HOLD_INCOMPLETE_RECEIPT"),
            ("success", "COMPLETE_QUALIFIED_EXTERNAL", False, "HOLD_INCOMPLETE_RECEIPT"),
        ):
            g = event_route.terminal_gate(r, [dict(row, jobState=job, receiptState=receipt, knownRetired=retired)])
            self.assertEqual(g["methods"]["source-census"], reason)
            self.assertEqual(g["observedMethodScopes"], 0)
            self.assertEqual(g["state"], "HOLD_EXPECTED_METHODS")

    def test_terminal_stale_or_unqualified_scanner_no_fabricated_clean(self):
        r = run(pair("strmt7/FlitzRAM"))
        row = complete_receipt(r)
        for mutation in (
            {"head": "1" * 64},
            {"tree": "2" * 64},
            {"profileSHA256": "3" * 64},
            {"receiptSHA256": "4" * 64},
        ):
            g = event_route.terminal_gate(r, [dict(row, **mutation)])
            self.assertEqual(g["methods"]["source-census"], "HOLD_STALE_RECEIPT")
            self.assertEqual(g["observedMethodScopes"], 0)
        g = event_route.terminal_gate(r, [row, complete_receipt(r, "semgrep")])
        self.assertEqual(g["methods"]["source-census"], "OBSERVED_METHOD_SCOPE_EXTERNAL_PRECONDITION")
        self.assertEqual(g["methods"]["semgrep"], "HOLD_METHOD_POLICY")
        self.assertEqual(g["observedMethodScopes"], 1)
        self.assertEqual(g["heldMethods"], 19)
        self.assertEqual(g["actualCoverage"], "UNASSESSED")
        self.assertFalse(g["invocationAuthorized"])
        self.assertFalse(g["uploadAuthorized"])

    def test_terminal_duplicate_unknown_overflow_and_forged_intent_refuse(self):
        r = run(pair("strmt7/FlitzFS"))
        row = complete_receipt(r)
        for values in (
            [row, row],
            [dict(row, method="foreign")],
            [row] * 22,
            [dict(row, knownRetired=1)],
            [dict(row, receiptSHA256="not-a-hash")],
        ):
            self.assertEqual(event_route.terminal_gate(r, values)["state"], "HOLD_INPUT")
        forged = copy.deepcopy(r)
        forged["route"]["methods"]["semgrep"] = "REQUIRED_CURRENT"
        self.assertEqual(event_route.terminal_gate(forged, [row])["state"], "HOLD_INPUT")
        forged = copy.deepcopy(r)
        forged["uploadAuthorized"] = True
        self.assertEqual(event_route.terminal_gate(forged, [row])["state"], "HOLD_INPUT")


if __name__ == "__main__":
    unittest.main(verbosity=2)
