"""Original pure controls for the hosted Store metadata preflight gate.

No process, actual Git, file creation, network or package operation.
"""

import copy
import hashlib
import json
import os
import unittest
from pathlib import Path
from types import SimpleNamespace

import flitz_clean_shipping_closure as shipping
import flitz_security_route as route
import flitz_store_preflight_hosted as actor
from test_flitz_clean_shipping_closure import FIXTURES as SHIPPING_FIXTURES


def context(repo="strmt7/FlitzZip", event="push"):
    _fmt, width = actor.REPOS[repo]
    head = "a" * width
    before = "b" * width
    env = dict.fromkeys(actor.FIELDS, "")
    env.update(
        {
            "GITHUB_REPOSITORY": repo,
            "GITHUB_REPOSITORY_OWNER": "strmt7",
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_REF_TYPE": "branch",
            "GITHUB_SERVER_URL": "https://github.com",
            "GITHUB_SHA": head,
            "GITHUB_WORKFLOW_SHA": head,
            "GITHUB_WORKFLOW_REF": repo + "/" + actor.WORKFLOW + "@refs/heads/main",
            "GITHUB_RUN_ID": "7",
            "GITHUB_RUN_ATTEMPT": "1",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "ImageVersion": actor.IMAGE,
            "GITHUB_EVENT_NAME": event,
        }
    )
    obj = {"repository": {"full_name": repo, "private": False, "fork": False, "default_branch": "main"}}
    if event == "push":
        obj.update(
            {
                "ref": "refs/heads/main",
                "before": before,
                "after": head,
                "created": False,
                "forced": False,
                "deleted": False,
            }
        )
    elif event == "schedule":
        obj["schedule"] = actor.SCHEDULE
    elif event == "workflow_dispatch":
        obj.update({"ref": "main", "inputs": {"expected_head": head}})
        env["FLITZ_EXPECTED_HEAD"] = head
    return env, obj


def source_fixture(fmt):
    source = {}
    rows = []
    for p in sorted(set(actor.ROLES) | {actor.WORKFLOW}):
        body = (p + "\n").encode("ascii")
        q = [len(body), actor.digest(body), actor.native_blob("sha1", body), actor.native_blob("sha256", body)]
        source[p] = (body, (), q)
        rows.append([p, "100644", actor.native_blob(fmt, body), len(body)])
    width = 40 if fmt == "sha1" else 64
    snapshot = {
        "head": "a" * width,
        "tree": "b" * width,
        "rosterSHA256": route.digest(route.canonical(rows)),
        "rows": rows,
    }
    return source, {"current": snapshot}, width


class HostedPureTests(unittest.TestCase):
    def test_exact_three_product_push_schedule_manual(self):
        for repo, (fmt, width) in actor.REPOS.items():
            for kind in ("push", "schedule", "workflow_dispatch"):
                e, obj = context(repo, kind)
                out = actor.normalize(e, obj)
                self.assertEqual(
                    (out["repository"], out["format"], out["head"], out["event"]), (repo, fmt, "a" * width, kind)
                )
                self.assertEqual(out["attempt"], 1)
                self.assertEqual(out["before"], "b" * width if kind == "push" else None)
                self.assertEqual(out["expectedHead"], "a" * width if kind == "workflow_dispatch" else None)
        old_env, old_event = context("strmt7/FlitzRAM")
        old_env["GITHUB_SHA"] = old_env["GITHUB_WORKFLOW_SHA"] = "a" * 64
        old_event["before"], old_event["after"] = "b" * 64, "a" * 64
        with self.assertRaises(actor.Hold):
            actor.normalize(old_env, old_event)

    def test_initial_zero_before_is_only_created(self):
        for repo, (_fmt, width) in actor.REPOS.items():
            e, obj = context(repo)
            obj["before"] = "0" * width
            obj["created"] = True
            self.assertTrue(actor.normalize(e, obj)["created"])
            obj["created"] = False
            with self.assertRaises(actor.Hold):
                actor.normalize(e, obj)

    def test_environment_exact_finite_admission(self):
        e, obj = context()
        for key in actor.FIELDS:
            bad = dict(e)
            del bad[key]
            with self.assertRaises(actor.Hold):
                actor.normalize(bad, obj)
        for key, value in (
            ("GITHUB_SHA", "0" * 40),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("GITHUB_RUN_ID", "07"),
            ("ImageVersion", "20261129.29.2"),
            ("GITHUB_WORKFLOW_SHA", "c" * 40),
            ("GITHUB_REPOSITORY_OWNER", "foreign"),
            ("GITHUB_REF", "refs/heads/other"),
            ("RUNNER_ENVIRONMENT", "self-hosted"),
            ("RUNNER_ARCH", "ARM64"),
            ("GITHUB_WORKFLOW_REF", "foreign"),
            ("GITHUB_REF_TYPE", "tag"),
        ):
            with self.assertRaises(actor.Hold):
                actor.normalize(dict(e, **{key: value}), obj)

    def test_push_refusals_and_exact_type(self):
        e, obj = context()
        for key, value in (
            ("before", "a" * 40),
            ("before", "b" * 64),
            ("before", True),
            ("after", "b" * 40),
            ("created", 0),
            ("forced", 0),
            ("forced", True),
            ("deleted", True),
            ("ref", "refs/heads/other"),
        ):
            with self.assertRaises(actor.Hold):
                actor.normalize(e, dict(obj, **{key: value}))
        for key, value in (
            ("private", True),
            ("private", 0),
            ("fork", True),
            ("default_branch", "other"),
            ("full_name", "strmt7/Other"),
        ):
            bad = copy.deepcopy(obj)
            bad["repository"][key] = value
            with self.assertRaises(actor.Hold):
                actor.normalize(e, bad)

    def test_schedule_and_manual_exact_no_cross_event(self):
        e, obj = context(event="schedule")
        for value in (None, "0 * * * *", "17 2 * * 1"):
            with self.assertRaises(actor.Hold):
                actor.normalize(e, dict(obj, schedule=value))
        self.assertIsNone(actor.normalize(e, obj)["after"])
        e, obj = context(event="workflow_dispatch")
        for value in (None, {}, {"expected_head": "b" * 40}, {"expected_head": "a" * 40, "extra": ""}):
            with self.assertRaises(actor.Hold):
                actor.normalize(e, dict(obj, inputs=value))
        self.assertEqual(actor.normalize(e, obj)["expectedHead"], "a" * 40)

    def test_pr_and_unknown_never_execute(self):
        for event in ("pull_request", "pull_request_target", "merge_group", "repository_dispatch"):
            e, obj = context(event=event)
            with self.assertRaises(actor.Hold):
                actor.normalize(e, obj)

    def test_closed_source_roles_and_pin_types(self):
        pins = dict.fromkeys(actor.ROLES, [1, "c" * 64, "a" * 40, "b" * 64])
        self.assertEqual(len(pins), 33)
        self.assertEqual(len(actor.SHARED), 18)
        actor.check_expected(pins)
        for path in ("tools/ci/flitz_store_ui_selector.py", "tools/ci/test_flitz_store_ui_selector.py"):
            self.assertIn(path, actor.ROLES)
            missing_ui = dict(pins)
            del missing_ui[path]
            with self.assertRaises(actor.Hold):
                actor.check_expected(missing_ui)
        for bad in (None, {}, dict(pins, extra=pins[actor.ACTOR])):
            with self.assertRaises(actor.Hold):
                actor.check_expected(bad)
        for q in (
            [True, "c" * 64, "a" * 40, "b" * 64],
            [0, "c" * 64, "a" * 40, "b" * 64],
            [1, "c" * 63, "a" * 40, "b" * 64],
            [1, "c" * 64, "0" * 40, "b" * 64],
            (1, "c" * 64, "a" * 40, "b" * 64),
        ):
            with self.assertRaises(actor.Hold):
                actor.check_expected(dict(pins, **{actor.ACTOR: q}))

    def test_native_source_exact_both_algorithms(self):
        for fmt in ("sha1", "sha256"):
            source, doc, width = source_fixture(fmt)
            actor.source_native_join(source, doc, route, fmt, width)
            missing = dict(source)
            del missing[actor.WORKFLOW]
            with self.assertRaises(actor.Hold):
                actor.source_native_join(missing, doc, route, fmt, width)
            for path in (
                actor.ACTOR,
                "tools/ci/flitz_store_ui_selector.py",
                "tools/ci/test_flitz_store_ui_selector.py",
            ):
                bad = dict(source)
                body, stamp, pin = bad[path]
                bad[path] = (b"x" + body, stamp, pin)
                with self.assertRaises(actor.Hold):
                    actor.source_native_join(bad, doc, route, fmt, width)

    def test_native_leaf_mode_size_and_id_must_match(self):
        source, doc, width = source_fixture("sha1")
        for key, val in ((1, "100755"), (3, 1), (2, "d" * 40)):
            bad = copy.deepcopy(doc)
            rows = bad["current"]["rows"]
            rows[0][key] = val
            bad["current"]["rosterSHA256"] = route.digest(route.canonical(rows))
            with self.assertRaises((actor.Hold, route.Hold)):
                actor.source_native_join(source, bad, route, "sha1", width)

    def test_fixed_suite_count_no_scanner_or_pack_role(self):
        self.assertEqual(sum(actor.TEST_COUNTS.values()), 126)
        self.assertEqual(len(actor.MODULE_ORDER), 23)
        self.assertEqual(
            tuple(actor.TEST_COUNTS),
            (
                "test_flitz_private_store_evidence",
                "test_flitz_store_audit_security",
                "test_flitz_store_audit_policy",
                "test_flitz_store_ui_selector",
                "test_flitz_configured_route_adapter",
                "test_flitz_store_preflight_native_route",
                "test_flitz_store_preflight",
                "test_flitz_clean_shipping_closure",
                "test_flitz_store_preflight_hosted",
            ),
        )
        self.assertTrue(all(name in actor.MODULE_ORDER for name in actor.TEST_COUNTS))
        self.assertEqual(len(actor.ROLES), len(set(actor.ROLES)))
        self.assertNotIn(actor.WORKFLOW, actor.ROLES)
        # Pure exact stock-spec identity predicate; no actual import.
        loader = object()
        name = actor.MODULE_ORDER[0]
        archive_path = "/proc/self/fd/7"
        good = dict(
            name=name,
            loader=loader,
            has_location=True,
            origin=archive_path + "/" + name + ".py",
            submodule_search_locations=None,
        )
        self.assertTrue(actor.archive_spec(SimpleNamespace(**good), name, loader, archive_path))
        for key, value in (
            ("name", "foreign"),
            ("loader", object()),
            ("has_location", False),
            ("origin", "/mutable/foreign.py"),
            ("submodule_search_locations", []),
        ):
            self.assertFalse(
                actor.archive_spec(SimpleNamespace(**dict(good, **{key: value})), name, loader, archive_path)
            )
        self.assertFalse(actor.archive_spec(None, name, loader, archive_path))
        source, _doc, _width = source_fixture("sha1")
        raw = actor.archive_bytes(source)
        self.assertEqual(raw, actor.archive_bytes(source))
        self.assertTrue(raw.startswith(b"PK\x03\x04"))
        with self.assertRaises((actor.Hold, KeyError)):
            actor.archive_bytes({})
        work = Path("/private-fixed")
        argv = [str(actor.GIT), "--version"]
        env = {"HOME": "/private-fixed/home"}

        # Invoke only the pure audit predicate, never install a second hook
        # and never create any process, descriptor or named file here.
        def synthetic_guard():
            g = object.__new__(actor.Guard)
            g.work, g.phase, g.sticky, g.probes = work, "import", False, 1
            g.pending, g.launches, g.directs = False, 0, 0
            g.argv, g.env, g.write_paths = None, None, set()
            return g

        g = synthetic_guard()
        g.native()
        self.assertEqual(g.request(work / "current.stdin", lambda: "fixed"), "fixed")
        a = (str(actor.GIT), argv, work, env)
        self.assertEqual(g.observe("version", argv, env, lambda: g.audit("subprocess.Popen", a)), None)
        self.assertEqual(g.directs, 1)
        for name, args in (
            ("subprocess.Popen", a),
            ("socket.__new__", ()),
            ("os.remove", ("/private-fixed/file",)),
            ("open", ("/private-fixed/file", "w", os.O_WRONLY | os.O_CREAT)),
        ):
            g = synthetic_guard()
            with self.assertRaises(actor.Hold):
                g.audit(name, args)
            self.assertTrue(g.sticky)
        g = synthetic_guard()
        g.native()
        with self.assertRaises(actor.Hold):
            g.observe("version", argv, env, lambda: g.audit("subprocess.Popen", (str(actor.GIT), ["wrong"], work, env)))
        self.assertTrue(g.sticky)
        g = synthetic_guard()
        g.native()
        g.directs = 10
        g.pure(10)
        with self.assertRaises(actor.Hold):
            g.audit("subprocess.Popen", a)
        self.assertTrue(g.sticky)


def shipping_packet(repo="FlitzZip"):
    fixed = SHIPPING_FIXTURES[repo]
    profile = fixed["profile"]
    held = {path: value.encode("utf-8") for path, value in fixed["held"].items()}
    review = {row["path"]: [row["bytes"], row["sha256"], row["git1"], row["git256"]] for row in profile["roles"]}
    fmt = profile["format"]
    native = {path: ("100644", pin[2 if fmt == "sha1" else 3], pin[0]) for path, pin in review.items()}
    return [profile["repo"], fmt, profile["head"], profile["tree"], native, review, held]


def shipping_replace(packet, path, body, reviewed=False):
    # Independent invented pin construction. Actual deployed review pins
    # are external fixed metadata, never this test-only replacement helper.
    frame = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    pin = [
        len(body),
        hashlib.sha256(body).hexdigest(),
        hashlib.sha1(frame, usedforsecurity=False).hexdigest(),
        hashlib.sha256(frame).hexdigest(),
    ]
    packet[6][path] = body
    if reviewed:
        packet[5][path] = pin
    packet[4][path] = ("100644", pin[2 if packet[1] == "sha1" else 3], pin[0])


def shipping_custody_fixture():
    packet = shipping_packet()
    paths = tuple(sorted(packet[6]))
    rows = tuple(
        (path, (1, index + 10, 0o100644, 1000, 1000, 1, len(packet[6][path]), 17, 18), True, True)
        for index, path in enumerate(paths)
    )
    return paths, rows


class ShippingProfilePureTests(unittest.TestCase):
    def generate(self, packet):
        return actor.shipping_profile(shipping, *packet)

    def test_shipping_three_exact_profiles(self):
        for repo, count in (("FlitzZip", 24), ("FlitzFS", 14), ("FlitzRAM", 41)):
            fixed = SHIPPING_FIXTURES[repo]
            raw, result = self.generate(shipping_packet(repo))
            self.assertEqual(raw, shipping.canonical(fixed["profile"]))
            self.assertEqual(result["shippingProfileSHA256"], fixed["sha"])
            self.assertEqual(result["shippingRoles"], count)
            self.assertEqual(result["shippingBytes"], sum(row["bytes"] for row in fixed["profile"]["roles"]))
            self.assertEqual(result["shippingRelease"], "HOLD")

    def test_shipping_wrong_context(self):
        for index, value in ((0, "other/repo"), (1, "sha256"), (2, "0" * 40), (3, "a" * 64)):
            packet = shipping_packet()
            packet[index] = value
            with self.assertRaises(actor.Hold):
                self.generate(packet)

    def test_shipping_closed_role_roster(self):
        for index in (5, 6):
            packet = shipping_packet()
            packet[index].pop("LICENSING.md")
            with self.assertRaises(actor.Hold):
                self.generate(packet)
            packet = shipping_packet()
            packet[index]["unknown/path"] = b"extra" if index == 6 else [1, "a" * 64, "b" * 40, "c" * 64]
            with self.assertRaises(actor.Hold):
                self.generate(packet)

    def test_shipping_native_mode_extent_identity(self):
        path = "LICENSING.md"
        for index, value in ((0, "100755"), (1, "a" * 40), (2, 1), (2, True)):
            packet = shipping_packet()
            row = list(packet[4][path])
            row[index] = value
            packet[4][path] = tuple(row)
            with self.assertRaises(actor.Hold):
                self.generate(packet)
        packet = shipping_packet()
        packet[4].pop(path)
        with self.assertRaises(actor.Hold):
            self.generate(packet)
        packet = shipping_packet()
        packet[4]["unrelated/current/source"] = ("100644", "a" * 40, 2)
        self.assertEqual(self.generate(packet)[1]["shippingRoles"], 24)

    def test_shipping_independent_review_pin(self):
        packet = shipping_packet()
        path = "clean_product/CMakeLists.txt"
        shipping_replace(packet, path, packet[6][path] + b"\n# invented extra\n")
        with self.assertRaises(actor.Hold):
            self.generate(packet)
        packet = shipping_packet()
        packet[5][path][1] = "f" * 64
        with self.assertRaises(actor.Hold):
            self.generate(packet)

    def test_shipping_rights_exact_append_review(self):
        for path in ("LICENSING.md", ".gitattributes"):
            packet = shipping_packet()
            old = packet[6][path]
            selected = old + b"\n# invented separately reviewed suffix\n"
            shipping_replace(packet, path, selected)
            with self.assertRaises(actor.Hold):
                self.generate(packet)
            # Separate exact review of the entire synthetic selected body.
            shipping_replace(packet, path, selected, reviewed=True)
            self.assertEqual(self.generate(packet)[1]["shippingState"], "SOURCE_RELATION_ONLY")
            shipping_replace(packet, path, selected + b"unreviewed\n")
            with self.assertRaises(actor.Hold):
                self.generate(packet)
            shipping_replace(packet, path, old)
            with self.assertRaises(actor.Hold):
                self.generate(packet)

    def test_shipping_body_encoding_and_bound(self):
        for raw in (b"bad\r\n", b"\xff\n", b"", bytes(actor.SHIPPING_MAX_ROLE + 1)):
            packet = shipping_packet()
            shipping_replace(packet, "LICENSING.md", raw, reviewed=True)
            with self.assertRaises(actor.Hold):
                self.generate(packet)

    def test_shipping_custody_identity_roster(self):
        paths, rows = shipping_custody_fixture()
        self.assertTrue(actor.shipping_custody_receipt(paths, rows))
        first = rows[0]
        second = rows[1]
        duplicate = (second[0], first[1], True, True)
        for bad in ((first, duplicate, *rows[2:]), rows[:-1], (second, first, *rows[2:])):
            with self.assertRaises(actor.Hold):
                actor.shipping_custody_receipt(paths, bad)

    def test_shipping_new_include_refusal(self):
        packet = shipping_packet()
        path = "clean_product/flzip_raw_core.cpp"
        shipping_replace(packet, path, packet[6][path] + b'\n#include "unreviewed.hpp"\n', reviewed=True)
        with self.assertRaises((actor.Hold, shipping.Hold)):
            self.generate(packet)

    def test_shipping_pin_types(self):
        path = "LICENSING.md"
        for index, value in ((0, True), (1, "q" * 64), (2, "a" * 64), (3, "a" * 40)):
            packet = shipping_packet()
            packet[5][path][index] = value
            with self.assertRaises(actor.Hold):
                self.generate(packet)
        packet = shipping_packet()
        packet[5][path] = tuple(packet[5][path])
        with self.assertRaises(actor.Hold):
            self.generate(packet)
        packet = shipping_packet()
        packet[4][path] = list(packet[4][path])
        with self.assertRaises(actor.Hold):
            self.generate(packet)

    def test_shipping_closed_summary(self):
        packet = shipping_packet()
        raw, result = self.generate(packet)
        self.assertEqual(
            set(result),
            {
                "shippingState",
                "shippingProfileSHA256",
                "shippingRoles",
                "shippingBytes",
                "shippingRelease",
                "shippingTitle",
            },
        )
        self.assertEqual(result["shippingRelease"], "HOLD")
        self.assertEqual(result["shippingTitle"], "UNASSESSED")
        self.assertEqual(result["shippingProfileSHA256"], hashlib.sha256(raw).hexdigest())
        text = json.dumps(result, sort_keys=True, ensure_ascii=True)
        self.assertLess(len(text), 4096)
        self.assertNotIn("LICENSING.md", text)
        self.assertNotIn("shipping_payload", text)

    def test_shipping_custody_terminal_refusal(self):
        paths, rows = shipping_custody_fixture()
        path, mark, _repeated, _retired = rows[0]
        for repeated, closed in ((False, True), (True, False), (1, True), (True, 1)):
            with self.assertRaises(actor.Hold):
                actor.shipping_custody_receipt(paths, ((path, mark, repeated, closed), *rows[1:]))
        for index, value in ((2, 0o040000), (5, 2), (6, 0), (0, True)):
            altered = list(mark)
            altered[index] = value
            with self.assertRaises(actor.Hold):
                actor.shipping_custody_receipt(paths, ((path, tuple(altered), True, True), *rows[1:]))

        # Pure fence controls use synthetic descriptor integers only. The
        # actual ShippingBodyOwner invokes the same fence before external
        # calls and marks any exception sticky.
        def acquired():
            fence = actor.ShippingOwnerFence(("a", "b"))
            fence.begin_acquire()
            one = fence.reserve_open("a", Path("/private-fixed/a"))
            one[2] = 7
            fence.known_held(one)
            two = fence.reserve_open("b", Path("/private-fixed/b"))
            two[2] = 8
            fence.known_held(two)
            fence.known_acquired()
            return fence, one, two

        def no_successor(fence):
            for operation in (fence.begin_acquire, fence.begin_repeat, fence.begin_close):
                with self.assertRaises(actor.Hold):
                    operation()
            self.assertEqual(fence.phase, "unknown")

        first = actor.ShippingOwnerFence(("a", "b"))
        first.begin_acquire()
        raw = first.reserve_open("a", Path("/private-fixed/a"))
        first.fail()  # first open returns no known descriptor
        self.assertIsNone(raw[2])
        self.assertEqual(raw[3], "open_pending")
        self.assertEqual(first.slots, [raw])
        no_successor(first)
        with self.assertRaises(actor.Hold):
            first.reserve_open("a", Path("/private-fixed/a"))

        repeat, one, two = acquired()
        repeat.begin_repeat()
        repeat.known_repeated()
        repeat.begin_repeat()  # second repeat consumes earlier known repeat
        repeat.fail()
        self.assertEqual((one[2], two[2], one[3], two[3]), (7, 8, "held", "held"))
        no_successor(repeat)
        with self.assertRaises(actor.Hold):
            repeat.known_repeated()

        partial, one, two = acquired()
        partial.begin_repeat()
        partial.known_repeated()
        partial.begin_close()
        partial.reserve_close(two)
        partial.known_closed_slot(two)
        partial.reserve_close(one)
        partial.fail()  # first reverse close known, next close unknown
        self.assertEqual((one[2], two[2], one[3], two[3]), (7, 8, "close_pending", "closed"))
        self.assertEqual(partial.next_close, 0)
        no_successor(partial)
        # Reused numeric descriptor 8 is not a new owner or reclose token.
        for slot in (one, two, ["other", Path("/private-fixed/other"), 8, "held"]):
            with self.assertRaises(actor.Hold):
                partial.reserve_close(slot)
        with self.assertRaises(actor.Hold):
            partial.known_closed_slot(one)

        known, one, two = acquired()
        known.begin_repeat()
        known.known_repeated()
        known.begin_close()
        with self.assertRaises(actor.Hold):
            known.reserve_close(one)  # reverse order is exact
        known.reserve_close(two)
        known.known_closed_slot(two)
        known.reserve_close(one)
        known.known_closed_slot(one)
        known.known_closed()
        self.assertEqual(known.phase, "closed")
        with self.assertRaises(actor.Hold):
            known.begin_close()

        # Even direct internal helper misuse after a failed owner is refused
        # before any named-path observation or numeric descriptor operation.
        owner = actor.ShippingBodyOwner(Path("/private-fixed"), ("a", "b"), {}, {}, set())
        owner.fence.begin_acquire()
        owner.fence.reserve_open("a", Path("/private-fixed/a"))
        owner.fence.fail()
        for attempt in (
            lambda: owner.acquire("sha1"),
            owner.repeat,
            owner.close_known,
            lambda: owner._acquire("sha1"),
            owner._repeat,
            owner._close_known,
        ):
            with self.assertRaises(actor.Hold):
                attempt()
        self.assertEqual(owner.fence.phase, "unknown")
        self.assertEqual(len(owner.owners), 1)
        self.assertIsNone(owner.owners[0][2])


if __name__ == "__main__":
    unittest.main()
