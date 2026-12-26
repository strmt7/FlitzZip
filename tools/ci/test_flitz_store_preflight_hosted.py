"""Original pure controls for the hosted Store metadata preflight gate.

No process, actual Git, file creation, network or package operation.
"""

import copy
import os
import unittest
from pathlib import Path
from types import SimpleNamespace

import flitz_security_route as route
import flitz_store_preflight_hosted as actor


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
        self.assertEqual(len(pins), 26)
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
        self.assertEqual(sum(actor.TEST_COUNTS.values()), 105)
        self.assertEqual(len(actor.MODULE_ORDER), 21)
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


if __name__ == "__main__":
    unittest.main()
