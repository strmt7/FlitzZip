"""Original ZIP CPU material and stock archive admission source-only controls."""

import hashlib
import io
import json
import os
import sys
import tarfile
import tempfile
import unittest
from contextlib import contextmanager
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

from tools.ci import clang_cmake_roster as cmake_roster
from tools.ci import clang_compile_admission as compile_guard
from tools.ci import clang_known_calibration as calibration
from tools.ci import clang_zip_linux_cpu as actor
from tools.ci import clang_zip_publisher_tools as publisher


class ZipClangCpuAdmissionTests(unittest.TestCase):
    def row(self, name, size=6, mode="100644"):
        return f"{mode} blob {'a' * 40} {size}\t{name}\0".encode()

    def pulse_commit_fixtures(self):
        tree = "1" * 40
        newer = "2" * 40
        author = "author Fixture <fixture@example.invalid> 1 +0000\n"
        committer = "committer Fixture <fixture@example.invalid> 1 +0000\n\n"
        previous = ("tree " + tree + "\n" + author + committer + "old\n").encode("ascii")
        before = "976728b5cbaa0f784479c7a5c9316a8579cd3a82"

        def commit(parents):
            return (
                "tree " + newer + "\n" + "".join("parent " + p + "\n" for p in parents) + author + committer + "new\n"
            ).encode("ascii")

        return (
            (previous, before),
            (commit([before]), "5511d23de648bdc130af2c27d158974c70ab613c"),
            (commit([before, "3" * 40]), "c1c4d6e1c6c61a8c46329693cbfa252fa9404419"),
            (commit(["3" * 40]), "da67e0774f3b9766b311dc577f402fffa9c95131"),
        )

    def test_owner_pulse_native_commit_hash_fixture(self):
        (previous, before), (current, head), *bad_parents = self.pulse_commit_fixtures()
        stock = actor.read_role(actor.GIT, 256 * actor.MIB)
        with tempfile.TemporaryDirectory() as name:
            root = Path(name).resolve(strict=True)
            workspace, home, work = root / "checkout", root / "home", root / "work"
            for path in (workspace, home, work):
                path.mkdir(mode=0o700)
            for label, body, expected in (("current-native", current, head), ("previous-native", previous, before)):
                path = work / ("current.stdout" if label == "current-native" else "previous.stdout")
                path.write_bytes(body)
                path.chmod(0o600)
                raw, record = calibration.pulse_git(
                    actor.GIT,
                    ["hash-object", "-t", "commit", "--stdin", "--no-filters"],
                    workspace,
                    home,
                    work,
                    label,
                    body,
                )
                self.assertEqual(raw, (expected + "\n").encode("ascii"))
                self.assertEqual(record["input"], {"bytes": len(body), "sha256": hashlib.sha256(body).hexdigest()})
                self.assertEqual(path.read_bytes(), body)
            self.assertEqual(list(workspace.iterdir()), [])
        self.assertEqual(actor.read_role(actor.GIT, 256 * actor.MIB), stock)
        with self.native_git_fixture() as native:
            for body, expected in bad_parents:
                self.assertEqual(native("commit", body), expected)

    def test_owner_pulse_exact_event_and_native_roster(self):
        tree = "1" * 40
        newer = "2" * 40
        (previous, before), (current, head), *bad_parents = self.pulse_commit_fixtures()
        current_native = calibration.pulse_commit_observation(current, head)
        previous_native = calibration.pulse_commit_observation(previous, before)
        self.assertEqual(calibration.PULSE_COMMIT_READ_CAP, 32 * 1024)
        boundary = b"x" * calibration.PULSE_COMMIT_READ_CAP
        self.assertEqual(calibration.pulse_commit_observation(boundary, head)["bytes"], len(boundary))
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_commit_observation(boundary + b"x", head)
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_git(
                None,
                ["hash-object", "-t", "commit", "--stdin", "--no-filters"],
                None,
                None,
                None,
                "current-native",
                boundary + b"x",
            )

        def joined(
            raw=current,
            raw_previous=previous,
            expected_head=head,
            expected_before=before,
            old_tree=tree,
            change=None,
            current_proof=current_native,
            previous_proof=previous_native,
            expected_paths=calibration.PULSE_PATHS,
        ):
            return calibration.pulse_join(
                raw,
                raw_previous,
                expected_head,
                expected_before,
                old_tree,
                change,
                current_proof,
                previous_proof,
                expected_paths,
            )

        paths = calibration.PULSE_PATHS
        diff = b"".join(p.encode("ascii") + b"\0" for p in paths)
        event = {
            "repository": {"full_name": calibration.PULSE_REPO, "private": False, "visibility": "public"},
            "ref": "refs/heads/main",
            "before": before,
            "after": head,
            "created": False,
            "deleted": False,
            "forced": False,
            "commits": [{"id": head, "distinct": True}],
            "head_commit": {"id": head, "distinct": True},
        }

        def encoded(value):
            return json.dumps(value, separators=(",", ":")).encode("ascii")

        self.assertEqual(
            calibration.pulse_event(encoded(event), head, before), {"head": head, "before": before, "commits": 1}
        )
        expected = {"head": head, "before": before, "tree": newer, "before_tree": tree, "changed": list(paths)}
        self.assertEqual(joined(change=diff), expected)
        reordered = b"".join(p.encode("ascii") + b"\0" for p in reversed(paths))
        self.assertEqual(joined(change=reordered), expected)
        shard_paths = calibration.SHARD_PULSE_PATHS
        self.assertEqual(shard_paths, paths)
        self.assertEqual(len(shard_paths), 4)
        shard_diff = b"".join(p.encode("ascii") + b"\0" for p in shard_paths)
        self.assertEqual(
            joined(change=shard_diff, expected_paths=shard_paths), {**expected, "changed": list(shard_paths)}
        )
        historical_cli_paths = tuple(
            sorted(
                {
                    *paths,
                    "LICENSING.md",
                    "src/cli/argument_text.hpp",
                    "src/cli/main.cpp",
                    "tests/cpp/test_cli_statistics.cpp",
                }
            )
        )
        self.assertEqual(len(historical_cli_paths), 8)
        historical_cli_diff = b"".join(p.encode("ascii") + b"\0" for p in historical_cli_paths)
        for changed, expected_set in (
            (historical_cli_diff, shard_paths),
            (shard_diff, historical_cli_paths),
            (historical_cli_diff, historical_cli_paths),
            (shard_diff, tuple(reversed(shard_paths))),
        ):
            with self.assertRaises(calibration.CalibrationHold):
                joined(change=changed, expected_paths=expected_set)
        for key, value in (
            ("repository", {"full_name": "other/repo", "private": False, "visibility": "public"}),
            ("repository", {"full_name": calibration.PULSE_REPO, "private": True, "visibility": "private"}),
            ("ref", "refs/heads/another"),
            ("before", "3" * 40),
            ("after", "3" * 40),
            ("created", True),
            ("deleted", True),
            ("forced", True),
            ("forced", 0),
            ("commits", []),
            ("commits", [event["commits"][0]] * 2),
            ("head_commit", {"id": head, "distinct": False}),
        ):
            with self.subTest(key=key), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_event(encoded({**event, key: value}), head, before)
        for raw in (b"", b"[]", b'{"a":1,"a":2}', b'{"a":NaN}', b"\xff"):
            with self.subTest(raw=raw), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_event(raw, head, before)
        for bad in (
            diff[:-1],
            diff + b"foreign.py\0",
            diff + paths[0].encode("ascii") + b"\0",
            diff[len(paths[0]) + 1 :],
            diff + b"\0",
        ):
            with self.assertRaises(calibration.CalibrationHold):
                joined(change=bad)
        for bad, bad_id in bad_parents:
            with self.assertRaises(calibration.CalibrationHold):
                joined(
                    raw=bad,
                    expected_head=bad_id,
                    change=diff,
                    current_proof=calibration.pulse_commit_observation(bad, bad_id),
                )
        with self.assertRaises(calibration.CalibrationHold):
            joined(raw=current + b"x", change=diff)
        with self.assertRaises(calibration.CalibrationHold):
            joined(old_tree="3" * 40, change=diff)
        for proof in (
            {},
            {**current_native, "native": "3" * 40},
            {**current_native, "bytes": len(current) + 1},
            {**current_native, "sha256": "0" * 64},
            {**current_native, "extra": True},
        ):
            with self.assertRaises(calibration.CalibrationHold):
                joined(change=diff, current_proof=proof)
        with self.assertRaises(calibration.CalibrationHold):
            joined(change=diff, previous_proof=current_native)

    def test_owner_pulse_exact_push_context(self):
        head = "a" * 40
        env = {
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_REPOSITORY": calibration.PULSE_REPO,
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_JOB": "qualify-linux-cpu",
            "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_WORKFLOW_REF": (
                calibration.PULSE_REPO + "/.github/workflows/clang-zip-linux-cpu.yml@refs/heads/main"
            ),
            "FLITZ_CALIBRATION_PUBLIC": "public:false",
            "ANALYSIS_SELECTION": "off",
            "GITHUB_SHA": head,
            "GITHUB_WORKFLOW_SHA": head,
            "EXPECTED_HEAD": head,
        }
        self.assertTrue(calibration.pulse_context(env, head))
        self.assertFalse(calibration.pulse_context({"GITHUB_EVENT_NAME": "workflow_dispatch"}, head))
        for key, value in (
            ("ANALYSIS_SELECTION", "all"),
            ("GITHUB_ACTOR", "other"),
            ("GITHUB_TRIGGERING_ACTOR", "other"),
            ("GITHUB_JOB", "foreign"),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("FLITZ_CALIBRATION_PUBLIC", "private:true"),
            ("GITHUB_WORKFLOW_SHA", "b" * 40),
            ("EXPECTED_HEAD", "b" * 40),
            ("GH_TOKEN", "synthetic"),
            ("GITHUB_TOKEN", "synthetic"),
        ):
            with self.subTest(key=key), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context({**env, key: value}, head)

    def test_owner_fixed_shard_route_exact_context(self):
        head = "b" * 40
        env = {
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_REPOSITORY": calibration.PULSE_REPO,
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_JOB": "qualify-linux-cpu-shard0",
            "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_WORKFLOW_REF": (
                calibration.PULSE_REPO + "/.github/workflows/clang-zip-linux-cpu.yml@refs/heads/main"
            ),
            "FLITZ_CALIBRATION_PUBLIC": "public:false",
            "ANALYSIS_SELECTION": "shard00",
            "GITHUB_SHA": head,
            "GITHUB_WORKFLOW_SHA": head,
            "EXPECTED_HEAD": head,
        }
        self.assertTrue(calibration.pulse_context(env, head))
        self.assertEqual(
            calibration.pulse_route(env),
            (calibration.SHARD_PULSE_BEFORE, calibration.SHARD_PULSE_BEFORE_TREE, "qualify-linux-cpu-shard0"),
        )
        self.assertEqual(
            calibration.pulse_route({"ANALYSIS_SELECTION": "off"}),
            (calibration.PULSE_BEFORE, calibration.PULSE_BEFORE_TREE, "qualify-linux-cpu"),
        )
        for field, value in (
            ("GITHUB_JOB", "qualify-linux-cpu"),
            ("ANALYSIS_SELECTION", "off"),
            ("ANALYSIS_SELECTION", "all"),
            ("ANALYSIS_SELECTION", "shard01"),
            ("GITHUB_ACTOR", "other"),
            ("GITHUB_TRIGGERING_ACTOR", "other"),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("GITHUB_WORKFLOW_SHA", "c" * 40),
            ("FLITZ_CALIBRATION_PUBLIC", "public:true"),
            ("GH_TOKEN", ""),
        ):
            with self.subTest(field=field), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context({**env, field: value}, head)
        before = calibration.SHARD_PULSE_BEFORE
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_context(
                {**env, "GITHUB_SHA": before, "GITHUB_WORKFLOW_SHA": before, "EXPECTED_HEAD": before}, before
            )
        self.assertFalse(calibration.pulse_context({"GITHUB_EVENT_NAME": "workflow_dispatch"}, head))

    def test_fixed_shard_geometry_and_global_ordinals(self):
        geometry = (14, 13, 272, 270, 794, 18)
        self.assertEqual(actor.SHARD_GEOMETRY, geometry)
        self.assertEqual(actor.shard_indices("shard00", geometry), tuple(range(17)))
        self.assertEqual(
            tuple(i for offset in range(0, 272, 17) for i in range(offset, offset + 17)), tuple(range(272))
        )
        for ordinal in range(len(geometry)):
            wrong = list(geometry)
            wrong[ordinal] += 1
            with self.subTest(ordinal=ordinal), self.assertRaises(ValueError):
                actor.shard_indices("shard00", tuple(wrong))
        for selection in ("off", "all", "shard01", "", None):
            with self.subTest(selection=selection), self.assertRaises(ValueError):
                actor.shard_indices(selection, geometry)
        with self.assertRaises(ValueError):
            actor.shard_indices("shard00", list(geometry))

    def test_bzip_recheck_owner_route_and_geometry_are_distinct(self):
        head = "b" * 40
        env = {
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_REPOSITORY": calibration.PULSE_REPO,
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_JOB": "qualify-linux-cpu-bzip-recheck0",
            "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_WORKFLOW_REF": (
                calibration.PULSE_REPO + "/.github/workflows/clang-zip-linux-cpu.yml@refs/heads/main"
            ),
            "FLITZ_CALIBRATION_PUBLIC": "public:false",
            "ANALYSIS_SELECTION": "bzip-recheck00",
            "GITHUB_SHA": head,
            "GITHUB_WORKFLOW_SHA": head,
            "EXPECTED_HEAD": head,
        }
        self.assertTrue(calibration.pulse_context(env, head))
        current = {**env, "ANALYSIS_SELECTION": "bzip-recheck01", "GITHUB_JOB": "qualify-linux-cpu-bzip-recheck1"}
        self.assertTrue(calibration.pulse_context(current, head))
        newest = {**env, "ANALYSIS_SELECTION": "bzip-recheck02", "GITHUB_JOB": "qualify-linux-cpu-bzip-recheck2"}
        self.assertTrue(calibration.pulse_context(newest, head))
        for wrong in ("qualify-linux-cpu-bzip-recheck0", "qualify-linux-cpu-bzip-recheck1", "qualify-linux-cpu-shard0"):
            with self.subTest(wrong=wrong), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context({**newest, "GITHUB_JOB": wrong}, head)
        self.assertEqual(
            calibration.pulse_route(current),
            (
                "05cd97df8e1c75f7980190744c9332f9d5b6cbe3",
                "8ff57a6ca8be806cc2f8ea5971d403caa58ae76c",
                "qualify-linux-cpu-bzip-recheck1",
            ),
        )
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_context({**current, "GITHUB_JOB": "qualify-linux-cpu-bzip-recheck0"}, head)
        self.assertEqual(
            calibration.pulse_route(env),
            (
                "227a10a55faa4282aef14d8f42eda7ef8900192c",
                "79293ded20cb941b4b180b53cd14bed1f453f943",
                "qualify-linux-cpu-bzip-recheck0",
            ),
        )
        self.assertEqual(
            calibration.pulse_route({"ANALYSIS_SELECTION": "shard00"}),
            (calibration.SHARD_PULSE_BEFORE, calibration.SHARD_PULSE_BEFORE_TREE, "qualify-linux-cpu-shard0"),
        )
        for field, value in (
            ("GITHUB_JOB", "qualify-linux-cpu-shard0"),
            ("ANALYSIS_SELECTION", "shard00"),
            ("ANALYSIS_SELECTION", "bzip-recheck01"),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("GITHUB_ACTOR", "other"),
            ("GITHUB_TRIGGERING_ACTOR", "other"),
            ("GITHUB_WORKFLOW_SHA", "c" * 40),
            ("FLITZ_CALIBRATION_PUBLIC", "private:true"),
            ("GH_TOKEN", ""),
        ):
            with self.subTest(field=field), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context({**env, field: value}, head)
        before = calibration.BZIP_RECHECK_BEFORE
        with self.assertRaises(calibration.CalibrationHold):
            calibration.pulse_context(
                {**env, "GITHUB_SHA": before, "GITHUB_WORKFLOW_SHA": before, "EXPECTED_HEAD": before}, before
            )
        self.assertFalse(calibration.pulse_context({**env, "GITHUB_EVENT_NAME": "workflow_dispatch"}, head))
        geometry = (14, 13, 273, 271, 796, 18)
        self.assertEqual(actor.BZIP_RECHECK_GEOMETRY, geometry)
        self.assertEqual(actor.shard_indices("bzip-recheck00", geometry), tuple(range(17)))
        self.assertEqual(actor.shard_indices("shard00", (14, 13, 272, 270, 794, 18)), tuple(range(17)))
        for ordinal in range(len(geometry)):
            wrong = list(geometry)
            wrong[ordinal] += 1
            with self.subTest(ordinal=ordinal), self.assertRaises(ValueError):
                actor.shard_indices("bzip-recheck00", tuple(wrong))
        with self.assertRaises(ValueError):
            actor.shard_indices("bzip-recheck00", (14, 13, 272, 270, 794, 18))
        with self.assertRaises(ValueError):
            actor.shard_indices("shard00", geometry)
        with self.assertRaises(ValueError):
            actor.shard_indices("bzip-recheck00", list(geometry))

    def test_bzip_recheck_actual_roles_and_current_body_pins(self):
        root = "/fixture/source"
        roles = tuple(
            "third_party/bzip2/" + name
            for name in (
                "blocksort.c",
                "bz_internal_error.c",
                "bzlib.c",
                "compress.c",
                "crctable.c",
                "decompress.c",
                "huffman.c",
                "randtable.c",
            )
        )
        self.assertEqual(actor.BZIP_RECHECK_ROLES, roles)
        wanted = {
            roles[2]: (
                46084,
                "24e814b810dd5794ad6bebf5d95e5f31df6eef9b8506ca41e75bd612d54d5827",
                "7df4bc9929ca24118b851628b0ee4ab2ea87ac54",
            ),
            roles[3]: (
                21090,
                "df948628ee263a4834fa534a06d93068caf24628e09030189832640c814d0a7e",
                "0888f5e9bbfe18537a720e7c0f373ea4be171815",
            ),
            roles[5]: (
                24043,
                "2d66a9b636e1cb45fdf219f9cd9f03f2bbedf98ebeadec4bc209a004dbc14e3e",
                "e30b275347c4d7499b4a26c9fa0cc7d14145ae5e",
            ),
        }
        self.assertEqual(actor.BZIP_RECHECK_SOURCE_PINS, wanted)
        source_rows = {
            role: {"mode": "100644", "native": native, "canonical": {"bytes": size, "sha256": sha}}
            for role, (size, sha, native) in wanted.items()
        }
        source = {"roles": source_rows}
        rows = [{"source": root + "/" + role, "target": "bzip2"} for role in roles] + [{} for _ in range(265)]
        indices = tuple(range(17))
        self.assertEqual(actor.bzip_recheck_roles(rows, indices, source, root), (2, 3, 5))
        for bad_rows in (
            rows[:-1],
            [rows[1], rows[0], *rows[2:]],
            [*rows[:2], {**rows[2], "target": "foreign"}, *rows[3:]],
            [*rows[:3], {**rows[3], "source": root + "/third_party/bzip2/foreign.c"}, *rows[4:]],
            [*rows[:5], {**rows[5], "source": "/private/foreign.c"}, *rows[6:]],
        ):
            with self.assertRaises(ValueError):
                actor.bzip_recheck_roles(bad_rows, indices, source, root)
        for bad_indices in (indices[:-1], list(indices), (False, *indices[1:]), tuple(reversed(indices))):
            with self.assertRaises(ValueError):
                actor.bzip_recheck_roles(rows, bad_indices, source, root)
        for bad_pin in (
            None,
            {**source_rows[roles[2]], "mode": "100755"},
            {**source_rows[roles[2]], "native": "0" * 40},
            {**source_rows[roles[2]], "canonical": {"bytes": 46085, "sha256": wanted[roles[2]][1]}},
            {**source_rows[roles[2]], "canonical": {"bytes": 46084, "sha256": "0" * 64}},
        ):
            changed = {"roles": {**source_rows, roles[2]: bad_pin}}
            with self.assertRaises(ValueError):
                actor.bzip_recheck_roles(rows, indices, changed, root)

    def test_fixed_shard_job_identity_joins_calibration_route_and_event(self):
        routes = (
            ("shard00", "qualify-linux-cpu-shard0"),
            ("bzip-recheck00", "qualify-linux-cpu-bzip-recheck0"),
            ("bzip-recheck01", "qualify-linux-cpu-bzip-recheck1"),
            ("bzip-recheck02", "qualify-linux-cpu-bzip-recheck2"),
        )
        for selection, job in routes:
            with self.subTest(selection=selection):
                self.assertEqual(actor.fixed_shard_job(selection, "push", job), job)
                self.assertEqual(calibration.pulse_route({"ANALYSIS_SELECTION": selection})[2], job)
            for wrong_job in [value for other, value in routes if other != selection] + [None, False, "foreign"]:
                with self.subTest(selection=selection, wrong_job=wrong_job), self.assertRaises(ValueError):
                    actor.fixed_shard_job(selection, "push", wrong_job)
            for event in ("workflow_dispatch", "", False, None):
                with self.subTest(selection=selection, event=event), self.assertRaises(ValueError):
                    actor.fixed_shard_job(selection, event, job)
        for selection in ("off", "all", "bzip-recheck03", "", False, None, 2):
            with self.subTest(selection=selection), self.assertRaises(ValueError):
                actor.fixed_shard_job(selection, "push", "qualify-linux-cpu-bzip-recheck2")
        self.assertEqual(
            calibration.pulse_route({"ANALYSIS_SELECTION": "bzip-recheck02"}),
            (
                "b70bbec894f236550238520765609767ad7a34cb",
                "dd52c688fef2772e7e558833e6655c8551fd8e56",
                "qualify-linux-cpu-bzip-recheck2",
            ),
        )

    def test_analysis_indices_joins_exact_closed_selection_and_measured_row_count(self):
        fixed = tuple(range(17))
        self.assertEqual(actor.analysis_indices("shard00", fixed, 272), fixed)
        self.assertEqual(actor.analysis_indices("bzip-recheck00", fixed, 273), fixed)
        self.assertEqual(actor.analysis_indices("bzip-recheck01", fixed, 273), fixed)
        self.assertEqual(actor.analysis_indices("bzip-recheck02", fixed, 273), fixed)
        self.assertEqual(actor.shard_indices("bzip-recheck01", (14, 13, 273, 271, 796, 18)), fixed)
        self.assertEqual(actor.shard_indices("bzip-recheck02", (14, 13, 273, 271, 796, 18)), fixed)
        self.assertEqual(tuple(actor.analysis_indices("all", None, 273)), tuple(range(273)))
        for selection, indices, count in (
            ("shard00", fixed, 273),
            ("bzip-recheck00", fixed, 272),
            ("bzip-recheck00", fixed, 274),
            ("bzip-recheck03", fixed, 273),
            ("bzip-recheck02", fixed, 272),
            ("bzip-recheck01", fixed, 272),
            ("all", fixed, 273),
            ("shard00", None, 272),
            ("bzip-recheck00", list(fixed), 273),
            ("bzip-recheck00", (False, *fixed[1:]), 273),
            ("bzip-recheck00", fixed[:-1], 273),
            ("bzip-recheck00", tuple(reversed(fixed)), 273),
            ("bzip-recheck00", fixed, True),
            ("all", None, 0),
            ("all", None, 4097),
        ):
            with self.subTest(selection=selection, count=count), self.assertRaises(ValueError):
                actor.analysis_indices(selection, indices, count)

    def graph_fixture(self, cohort):
        src = "/fixed-" + cohort + "/source"
        build = src + "/build-portable"
        reports = "/fixed-" + cohort + "/reports"
        llvm = "/fixed-" + cohort + "/llvm"
        compiler = {"c": llvm + "/bin/clang", "cxx": llvm + "/bin/clang++"}
        pin = {"bytes": 11, "sha256": "1" * 64}
        material = {
            "mode": "100644",
            "native": "2" * 40,
            "canonical": pin.copy(),
            "checkout": pin.copy(),
            "line_endings": "identical",
            "stamp": [cohort],
        }
        source = {"native_root": "3" * 40, "roles": {"src/a.cpp": material}}
        generated = {"build-portable/generated.c": {"checkout": pin.copy(), "stamp": [cohort]}}
        files = {
            "bin/clang": pin.copy(),
            "bin/clang++": {"link": "clang", "resolved": "bin/clang"},
        }
        rows = []
        for ordinal, (name, language) in enumerate((("src/a.cpp", "cxx"), ("build-portable/generated.c", "c"))):
            report = reports + f"/unit-{ordinal:05d}.sarif"
            rows.append(
                {
                    "source": src + "/" + name,
                    "target": "target",
                    "object": build + f"/target/{ordinal}.o",
                    "directory": build + "/target",
                    "report": report,
                    "argv": [
                        compiler[language],
                        "-I",
                        src,
                        "-isystem",
                        build,
                        f'-DFLITZZIP_TEST_FIXTURES_DIR="{src}/tests/fixtures"',
                        "-O3",
                        "--analyze",
                        "-Xanalyzer",
                        "-analyzer-output=sarif",
                        "-o",
                        report,
                        src + "/" + name,
                    ],
                }
            )
        graph = {
            "selected_units": 2,
            "selected_targets": 1,
            "all_configured_targets": 2,
            "admission": {"selected_units": 2, "rows": rows},
        }
        cmake = {"path": "/fixed-" + cohort + "/cmake", **pin}
        return [graph, source, generated, compiler, cmake, llvm, files, src, build, reports]

    def test_fixed_shard_manifest_relocation_and_mutation(self):
        baseline = actor.shard_graph_identity(*self.graph_fixture("first"))
        self.assertEqual(baseline, actor.shard_graph_identity(*self.graph_fixture("second")))
        for mutation in ("flags", "target", "material", "generated", "compiler", "cmake", "root"):
            args = self.graph_fixture("first")
            if mutation == "flags":
                args[0]["admission"]["rows"][0]["argv"][6] = "-O2"
            elif mutation == "target":
                args[0]["admission"]["rows"][0]["target"] = "other"
            elif mutation == "material":
                args[1]["roles"]["src/a.cpp"]["checkout"]["sha256"] = "4" * 64
            elif mutation == "generated":
                args[2]["build-portable/generated.c"]["checkout"]["sha256"] = "4" * 64
            elif mutation == "compiler":
                args[6]["bin/clang"]["sha256"] = "4" * 64
            elif mutation == "cmake":
                args[4]["sha256"] = "4" * 64
            else:
                args[1]["native_root"] = "4" * 40
            with self.subTest(mutation=mutation):
                self.assertNotEqual(baseline, actor.shard_graph_identity(*args))

    def test_fixed_shard_manifest_refuses_unbound_roles(self):
        for mutation in ("include", "object", "report", "tail", "order", "unknown-source", "alias", "count", "root"):
            args = self.graph_fixture("first")
            rows = args[0]["admission"]["rows"]
            if mutation == "include":
                rows[0]["argv"][2] = "/foreign/include"
            elif mutation == "object":
                rows[1]["object"] = rows[0]["object"]
            elif mutation == "report":
                rows[0]["report"] = rows[1]["report"]
                rows[0]["argv"][-2] = rows[1]["report"]
            elif mutation == "tail":
                rows[0]["argv"][-6] = "-c"
            elif mutation == "order":
                rows.reverse()
            elif mutation == "unknown-source":
                rows[0]["source"] = args[7] + "/src/missing.cpp"
                rows[0]["argv"][-1] = rows[0]["source"]
            elif mutation == "alias":
                args[6]["bin/clang++"]["resolved"] = "bin/missing"
            elif mutation == "count":
                args[0]["selected_units"] = 3
            else:
                rows[0]["directory"] = args[8] + "/../outside"
            with self.subTest(mutation=mutation), self.assertRaises((ValueError, KeyError)):
                actor.shard_graph_identity(*args)
        for value in ("/foreign/a", "/r/../a", "//r/a", "/r"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                actor.graph_relative(value, "/r")

    def profile_fixture(self):
        args = self.graph_fixture("first")
        graph, source, generated = args[:3]
        source["roles"]["src/omitted.cpp"] = source["roles"]["src/a.cpp"].copy()
        source["roles"]["src/a.hpp"] = source["roles"]["src/a.cpp"].copy()
        source["tracked_tus"] = ["research/outside.cpp", "src/a.cpp", "src/omitted.cpp"]
        source["tracked_headers"] = ["research/outside.hpp", "src/a.hpp"]
        graph_identity = actor.shard_graph_identity(*args)
        image = {"ImageOS": "ubuntu24", "ImageVersion": "20261214.36.1"}
        tool = {"bytes": 11, "sha256": "1" * 64}
        return [graph, source, generated, args[7], graph_identity, image, tool, tool.copy()]

    def test_profile_plan_partition_exact_and_bounded(self):
        for count, range_count in ((1, 1), (12, 1), (13, 2), (24, 2), (25, 3), (4096, 342)):
            ranges = actor.planning_ranges(count)
            with self.subTest(count=count):
                self.assertEqual(len(ranges), range_count)
                self.assertEqual([i for start, stop in ranges for i in range(start, stop)], list(range(count)))
                self.assertTrue(all(0 < stop - start <= 12 for start, stop in ranges))
        for value in (0, -1, 4097, True, 12.0, "12", None):
            with self.subTest(value=value), self.assertRaises(ValueError):
                actor.planning_ranges(value)

    def test_profile_plan_disjoint_current_geometry_and_unassessed_state(self):
        args = self.profile_fixture()
        out = actor.configured_profile_plan(*args)
        self.assertEqual(out["compile_rows"], 2)
        self.assertEqual(out["configured_unique_tu"], 2)
        self.assertEqual(out["configured_tracked_tu"], 1)
        self.assertEqual(out["configured_generated_tu"], 1)
        self.assertEqual(out["tracked_tu"], 3)
        self.assertEqual(out["material_tu"], 2)
        self.assertEqual(out["unconfigured_material_tu"], 1)
        self.assertEqual(out["outside_material_tu"], 1)
        self.assertEqual(out["tracked_headers"], 2)
        self.assertEqual(out["material_headers"], 1)
        self.assertEqual(out["outside_material_headers"], 1)
        self.assertEqual(out["ranges"], [[0, 2]])
        self.assertEqual(out["graph"], args[4])
        self.assertEqual(
            [out[k] for k in ("system_dependencies", "analysis", "upload", "windows", "hip", "repository_coverage")],
            ["UNASSESSED", "NOT_RUN", "NO", "HELD", "HELD", "UNASSESSED"],
        )

    def test_profile_plan_rejects_unbound_geometry_and_image(self):
        for mutation in (
            "duplicate",
            "unsorted",
            "outside",
            "missing_generated",
            "count",
            "target",
            "image",
            "version",
            "tool",
        ):
            args = self.profile_fixture()
            if mutation == "duplicate":
                args[1]["tracked_tus"].append("src/a.cpp")
            elif mutation == "unsorted":
                args[1]["tracked_headers"].reverse()
            elif mutation == "outside":
                args[0]["admission"]["rows"][0]["source"] = args[3] + "/research/outside.cpp"
            elif mutation == "missing_generated":
                args[0]["admission"]["rows"][1]["source"] = args[3] + "/src/a.cpp"
            elif mutation == "count":
                args[0]["selected_units"] = True
            elif mutation == "target":
                args[0]["selected_targets"] = 3
            elif mutation == "image":
                args[5]["ImageOS"] = "ubuntu26"
            elif mutation == "version":
                args[5]["ImageVersion"] = "latest"
            else:
                args[6]["sha256"] = "bad"
            with self.subTest(mutation=mutation), self.assertRaises((ValueError, KeyError)):
                actor.configured_profile_plan(*args)

    def test_partial_finding_route_contains_only_joined_public_fields(self):
        row = {
            "unit": 2,
            "result": 1,
            "rule": "core.NullDereference",
            "path": "src/fixture.hpp",
            "line": 7,
            "column": 11,
            "ignored_raw": "/private/synthetic/RAW",
        }
        marker = actor.partial_finding_route(row)
        prefix = "CLANG_ZIP_CPU_FIRST_PARTY_PARTIAL repository_coverage=UNASSESSED "
        self.assertTrue(marker.startswith(prefix))
        self.assertEqual(
            json.loads(marker[len(prefix) :]),
            {key: value for key, value in row.items() if key != "ignored_raw"},
        )
        self.assertNotIn("RAW", marker)
        self.assertNotIn("\n", marker)

    def test_fixed_shard_finding_origins_are_exact_and_closed(self):
        root = Path("/synthetic/checkout")
        tracked = {
            "src/fixture.hpp",
            "tests/fixture.cpp",
            "include/fixture.hpp",
            "third_party/fixture/src/c.c",
            "fuzz/fixture.cpp",
            "tools/research/foreign.cpp",
            *actor.RESEARCH_TEST_MATERIAL,
        }
        generated = {"build-portable/lzma-sdk-26.06-encoder/C/LzmaEnc.c"}
        cases = [
            (root / "src/fixture.hpp", "FIRST_PARTY_TRACKED", "src/fixture.hpp"),
            (root / "tests/fixture.cpp", "FIRST_PARTY_TRACKED", "tests/fixture.cpp"),
            (root / "include/fixture.hpp", "FIRST_PARTY_TRACKED", "include/fixture.hpp"),
            (root / "third_party/fixture/src/c.c", "TRACKED_VENDOR_UNASSESSED", "third_party/fixture/src/c.c"),
            (root / "fuzz/fixture.cpp", "TRACKED_OTHER_UNASSESSED", None),
            (root / "tools/research/foreign.cpp", "TRACKED_OTHER_UNASSESSED", None),
            (root / "third_party/not-enrolled.cpp", "UNROUTED_PROJECT_UNASSESSED", None),
            (root / "src/not-enrolled.cpp", "UNROUTED_PROJECT_UNASSESSED", None),
            (root / next(iter(generated)), "GENERATED_UNASSESSED", None),
            (Path("/synthetic/checkout-other/src/fixture.hpp"), "PROTECTED_EXTERNAL_UNASSESSED", None),
            (Path("/protected/llvm/fixture.hpp"), "PROTECTED_EXTERNAL_UNASSESSED", None),
        ]
        for path in actor.RESEARCH_TEST_MATERIAL:
            cases.append((root / path, "FIRST_PARTY_RESEARCH", path))
        for canonical, origin, path in cases:
            with self.subTest(origin=origin, path=path):
                self.assertEqual(actor.finding_origin(canonical, root, tracked, generated), (origin, path))
        self.assertEqual(set(actor.FINDING_ORIGINS), {row[1] for row in cases} | {"HELD_LOCATION_INDEX_UNASSESSED"})
        self.assertEqual(len(actor.RESEARCH_TEST_MATERIAL), 10)

    def test_vendor_partial_route_is_separate_and_contains_no_raw_fields(self):
        row = {
            "unit": 3,
            "result": 2,
            "rule": "core.NullDereference",
            "path": "third_party/fixture/src/c.c",
            "line": 7,
            "column": 11,
            "raw": "/private/synthetic/RAW",
        }
        marker = actor.vendor_finding_route(row)
        prefix = "CLANG_ZIP_CPU_TRACKED_VENDOR_PARTIAL repository_coverage=UNASSESSED "
        self.assertTrue(marker.startswith(prefix))
        self.assertEqual(json.loads(marker[len(prefix) :]), {key: value for key, value in row.items() if key != "raw"})
        self.assertNotIn("FIRST_PARTY", marker)
        self.assertNotIn("RAW", marker)
        self.assertNotIn("\n", marker)

    def test_exact_analysis_hold_diagnostic_is_closed(self):
        with mock.patch.multiple(
            actor,
            PHASE="analysis",
            ANALYSIS_PREDICATE=None,
            ANALYSIS_UNIT=-1,
            ANALYSIS_ITEM=-1,
            ANALYSIS_RC=None,
            ANALYSIS_DIAGNOSTIC="UNASSESSED",
        ):
            actor.analysis_checkpoint("dependency-exit", 16, process={"retired": True, "rc": 7})
            marker = actor.configure_hold_marker(ValueError("/private/host/RAW"))
            self.assertIn("predicate=dependency-exit unit=16 item=-1 direct_rc=7", marker)
            self.assertIn("reason=contract-or-shape", marker)
            self.assertNotIn("RAW", marker)
            actor.analysis_checkpoint("dependency-role-authority", 16, 5, process={"retired": 1, "rc": 7})
            marker = actor.configure_hold_marker(PermissionError("/private/host/RAW"))
            self.assertIn("predicate=dependency-role-authority unit=16 item=5 direct_rc=UNASSESSED", marker)
            self.assertIn("reason=permission", marker)
            self.assertNotIn("RAW", marker)
            for label, unit, item in (("bad", 0, 0), ("dependency-path", 4096, 0), ("dependency-path", 0, 16384)):
                with self.subTest(label=label, unit=unit, item=item), self.assertRaises(ValueError):
                    actor.analysis_checkpoint(label, unit, item)

    def test_exact_direct_diagnostic_presence_and_receipt(self):
        def process(out, err, rc=1, retired=True):
            return {"rc": rc, "retired": retired, "stdout": actor.identity(out), "stderr": actor.identity(err)}

        for role, signature in actor.ANALYSIS_DIRECT_SIGNATURES:
            err = b"/private/synthetic/RAW " + signature + b" private synthetic argument"
            with self.subTest(role=role):
                self.assertEqual(actor.analysis_direct_diagnostic(process(b"", err), b"", err), role)

        for out, err, rc, retired, want in (
            (b"", b"private synthetic RAW", 1, True, "unclassified"),
            (b"", b"error: unknown argument X\nerror: no input files", 1, True, "multiple-known-signatures"),
            (b"private synthetic RAW", b"error: no input files", 1, True, "unexpected-stdout"),
            (b"", b"private synthetic RAW", 0, True, "unexpected-stderr"),
            (b"", b"", -9, True, "direct-signal"),
            (b"", b"error: no input files", 1, False, "UNASSESSED"),
            (b"", b"error: no input files", 1, 1, "UNASSESSED"),
            (b"", b"error: no input files", True, True, "UNASSESSED"),
            (b"", b"error: no input files", 256, True, "UNASSESSED"),
        ):
            with self.subTest(want=want):
                self.assertEqual(actor.analysis_direct_diagnostic(process(out, err, rc, retired), out, err), want)
        out, err = b"", b"error: no input files"
        self.assertEqual(actor.analysis_direct_diagnostic(process(out, err), out, err + b" "), "UNASSESSED")
        self.assertEqual(actor.analysis_direct_diagnostic(process(out, err), "not bytes", err), "UNASSESSED")
        with mock.patch.object(actor, "MAX_STREAM", 4):
            self.assertEqual(actor.analysis_direct_diagnostic(process(out, err), out, err), "UNASSESSED")

        with mock.patch.multiple(
            actor,
            PHASE="analysis",
            ANALYSIS_PREDICATE=None,
            ANALYSIS_UNIT=-1,
            ANALYSIS_ITEM=-1,
            ANALYSIS_RC=None,
            ANALYSIS_DIAGNOSTIC="UNASSESSED",
        ):
            for label in ("dependency-exit", "analyzer-exit"):
                actor.analysis_checkpoint(label, 9, process=process(out, err), streams=(out, err))
                marker = actor.configure_hold_marker(ValueError("/private/synthetic/RAW"))
                self.assertIn(f"predicate={label} unit=9 item=-1 direct_rc=1 diagnostic=driver-no-input-files", marker)
                self.assertNotIn("RAW", marker)
            actor.analysis_checkpoint("dependency-file", 9)
            self.assertNotIn("diagnostic=", actor.configure_hold_marker(ValueError("RAW")))
            actor.analysis_checkpoint("dependency-exit", 9, process=process(out, err), streams=(out, err))
            with mock.patch.object(actor, "ANALYSIS_DIAGNOSTIC", "private synthetic RAW"):
                marker = actor.configure_hold_marker(ValueError("RAW"))
                self.assertIn("diagnostic=UNASSESSED", marker)
                self.assertNotIn("RAW", marker)

    def test_dependency_failure_context_admitted_roles_only(self):
        unit = {"source": "/fixture/src/src/source.cpp", "target": "known-target"}
        roots = {"project": "/fixture/src", "llvm": "/fixture/llvm"}
        source = {"roles": {"src/source.cpp": {}, "include/flitz/known.hpp": {}}}
        generated = {"build-portable/generated.hpp": {}}
        llvm = {"include/stock.hpp": {}}

        def inspect(token, *, rc=1, retired=True, chosen=unit, roles=source, extra=generated, stock=llvm):
            err = b"/private/synthetic/RAW:9:3: fatal error: '" + token + b"' file not found\n"
            out = b""
            process = {"rc": rc, "retired": retired, "stdout": actor.identity(out), "stderr": actor.identity(err)}
            return actor.dependency_failure_context(chosen, roots, roles, extra, stock, process, out, err)

        for token, kind, role in (
            (b"flitz/known.hpp", "material", "include/flitz/known.hpp"),
            (b"generated.hpp", "generated", "build-portable/generated.hpp"),
            (b"stock.hpp", "llvm", "include/stock.hpp"),
            (b"missing.hpp", "UNASSESSED", "UNASSESSED"),
            (b"../known.hpp", "UNASSESSED", "UNASSESSED"),
            (b"/known.hpp", "UNASSESSED", "UNASSESSED"),
            (b"flitz//known.hpp", "UNASSESSED", "UNASSESSED"),
            (b"RAW secret", "UNASSESSED", "UNASSESSED"),
        ):
            with self.subTest(token=token):
                context = inspect(token)
                self.assertEqual(context, ("material", 1, "src/source.cpp", "known-target", kind, role))
                marker = actor.dependency_context_marker(context)
                self.assertIn(f"missing_candidate={kind} missing_role={role}", marker)
                self.assertNotIn("RAW", marker)
                self.assertNotIn("/fixture/", marker)
        self.assertEqual(inspect(b"known.hpp", stock={"include/known.hpp": {}})[-2:], ("AMBIGUOUS", "UNASSESSED"))
        self.assertIsNone(inspect(b"known.hpp", rc=0))
        self.assertIsNone(inspect(b"known.hpp", retired=False))
        self.assertIsNone(inspect(b"known.hpp", chosen={**unit, "source": "/private/synthetic/RAW"}))
        self.assertIsNone(inspect(b"known.hpp", chosen={**unit, "source": "/fixture/src/untracked.cpp"}))
        self.assertIsNone(inspect(b"known.hpp", chosen={**unit, "target": "private synthetic RAW"}))
        self.assertIsNone(inspect(b"known.hpp", extra={"src/source.cpp": {}}))
        self.assertEqual(actor.dependency_context_marker(("material", 1, "/private/RAW", "known", "llvm", "x")), "")
        self.assertEqual(actor.dependency_context_marker(("material", 1, "x", "known", "UNASSESSED", "RAW")), "")

        with mock.patch.multiple(
            actor,
            PHASE="analysis",
            ANALYSIS_PREDICATE=None,
            ANALYSIS_UNIT=-1,
            ANALYSIS_ITEM=-1,
            ANALYSIS_RC=None,
            ANALYSIS_DIAGNOSTIC="UNASSESSED",
            ANALYSIS_DEPENDENCY_CONTEXT=None,
        ):
            actor.analysis_checkpoint("dependency-exit", 9, process={"retired": True, "rc": 1})
            actor.ANALYSIS_DEPENDENCY_CONTEXT = inspect(b"known.hpp")
            marker = actor.configure_hold_marker(ValueError("RAW"))
            self.assertIn("source_kind=material source_index=1 source_role=src/source.cpp target=known-target", marker)
            self.assertIn("missing_candidate=material missing_role=include/flitz/known.hpp", marker)
            self.assertNotIn("RAW", marker)
            actor.analysis_checkpoint("unit-admission", 10)
            self.assertIsNone(actor.ANALYSIS_DEPENDENCY_CONTEXT)
            self.assertNotIn("source_role=", actor.configure_hold_marker(ValueError("RAW")))

    def test_exact_configure_hold_diagnostics_are_closed(self):
        for out, err, want in (
            (b"", b"The compiler is not able to compile a simple test program", "compiler-probe"),
            (b"Could NOT find private synthetic detail", b"", "package-not-found"),
            (b"", b"Could NOT find X\\nCMake Error: Bundled Zstandard runtime package", "multiple-known-signatures"),
            (b"", b"CMake Error at private synthetic path", "cmake-error"),
            (b"private synthetic detail", b"", "unclassified"),
            ("not bytes", b"", "UNASSESSED"),
        ):
            with self.subTest(want=want):
                self.assertEqual(actor.configure_diagnostic(out, err), want)
        with (
            mock.patch.object(actor, "PHASE", "configure"),
            mock.patch.object(actor, "CONFIGURE_PREDICATE", None),
            mock.patch.object(actor, "CONFIGURE_ITEM", -1),
            mock.patch.object(actor, "CONFIGURE_RC", 1),
            mock.patch.object(actor, "CONFIGURE_DIAGNOSTIC", "compiler-probe"),
        ):
            actor.configure_checkpoint("configure-exit")
            marker = actor.configure_hold_marker(ValueError("actual selected generator"))
            self.assertEqual(
                marker,
                "CLANG_ZIP_CPU state=HOLD phase=configure repository_coverage=UNASSESSED "
                "predicate=configure-exit item=-1 direct_rc=1 diagnostic=compiler-probe "
                "reason=actual-selected-generator",
            )
            actor.configure_checkpoint("generated-digest", 17)
            marker = actor.configure_hold_marker(ValueError("private synthetic detail"))
            self.assertIn("predicate=generated-digest item=17", marker)
            self.assertNotIn("private synthetic detail", marker)
            self.assertIn("reason=contract-or-shape", marker)
            for label, item in (("foreign", -1), ("generated-read", True), ("generated-read", 18)):
                with self.assertRaises(ValueError):
                    actor.configure_checkpoint(label, item)
            with mock.patch.object(actor, "CONFIGURE_DIAGNOSTIC", "private synthetic detail"):
                marker = actor.configure_hold_marker(OSError("secret"))
                self.assertIn("diagnostic=UNASSESSED", marker)
                self.assertIn("reason=os-error", marker)
                self.assertNotIn("secret", marker)
        with mock.patch.object(actor, "PHASE", "analysis"):
            self.assertEqual(
                actor.configure_hold_marker(ValueError("private synthetic detail")),
                "CLANG_ZIP_CPU state=HOLD phase=analysis repository_coverage=UNASSESSED "
                "predicate=unclassified unit=-1 item=-1 direct_rc=UNASSESSED reason=contract-or-shape",
            )

    def test_unix_makefiles_output_metadata_uses_top_build_and_argv_uses_target_directory(self):
        src, build, reports = "/fixture/src", "/fixture/src/build-portable", "/fixture/reports"
        compiler = {"c": "/fixture/llvm/bin/clang", "cxx": "/fixture/llvm/bin/clang++"}
        profile = {
            "source_root": src,
            "build_root": build,
            "report_root": reports,
            "compiler": compiler,
            "include_roots": [src, build],
            "generator": "Unix Makefiles",
            "configuration": "Release",
        }

        def encoded(value):
            return json.dumps(value, separators=(",", ":"), sort_keys=True).encode("ascii")

        source_role = "tests/store_entitlement_gate_tests.cpp"
        source = src + "/" + source_role
        leaf = "store_entitlement_gate_tests.cpp.o"
        descriptors, targets, rows = [], {}, []
        for name, subdir in (("root_fixture", "."), ("nested_fixture", "tests/commerce")):
            key, tid = f"target-{name}.json", f"{name}::@fixture"
            descriptors.append({"name": name, "jsonFile": key, "id": tid})
            targets[key] = encoded(
                {
                    "name": name,
                    "id": tid,
                    "type": "EXECUTABLE",
                    "paths": {"source": subdir, "build": subdir},
                    "sources": [{"path": source_role, "compileGroupIndex": 0}],
                    "compileGroups": [{"language": "CXX", "sourceIndexes": [0]}],
                }
            )
            current = build if subdir == "." else build + "/" + subdir
            obj = f"CMakeFiles/{name}.dir/{leaf}"
            rows.append(
                {
                    "directory": current,
                    "file": source,
                    "command": f"{compiler['cxx']} -std=c++20 -o {obj} -c {source}",
                    "output": obj if subdir == "." else subdir + "/" + obj,
                }
            )
        cm = encoded(
            {
                "kind": "codemodel",
                "version": {"major": 2, "minor": 10},
                "paths": {"source": src, "build": build},
                "configurations": [{"name": "Release", "targets": descriptors}],
            }
        )
        tc = encoded(
            {
                "kind": "toolchains",
                "version": {"major": 1, "minor": 0},
                "toolchains": [
                    {"language": language, "compiler": {"id": "Clang", "version": "23.1.8", "path": compiler[kind]}}
                    for language, kind in (("C", "c"), ("CXX", "cxx"))
                ],
            }
        )

        def join(database):
            return cmake_roster.join(cm, targets, tc, encoded(database), profile, compile_guard)

        result = join(rows)
        self.assertEqual((result["selected_units"], result["selected_targets"]), (2, 2))
        expected = result["subject"]["expected"]
        self.assertEqual({row["source"] for row in expected}, {source})
        self.assertEqual(
            {row["output"] for row in expected},
            {build + "/" + row["output"] for row in rows},
        )
        self.assertEqual(result["admission"]["selected_units"], 2)
        nested = rows[1]
        cwd_output = nested["output"].removeprefix("tests/commerce/")
        legacy = [rows[0], dict(nested, output=cwd_output)]
        self.assertEqual(compile_guard.admit(encoded(legacy), result["subject"])["selected_units"], 2)
        with self.assertRaisesRegex(ValueError, "output identity"):
            compile_guard.admit(encoded(rows), result["subject"])
        with self.assertRaisesRegex(ValueError, "output identity"):
            compile_guard.admit(encoded(legacy), result["subject"], cmake_makefile_output=True)
        for changed, reason in (
            (dict(nested, output=cwd_output), "object target ownership"),
            (dict(nested, output="tests/commerce/" + nested["output"]), "object target ownership"),
            (dict(nested, output="foreign/" + cwd_output), "object target ownership"),
            (dict(nested, directory=build), "object target ownership"),
            (dict(nested, file=src + "/other/" + source_role), "object target ownership"),
            (
                dict(nested, command=nested["command"].replace(cwd_output, "CMakeFiles/foreign.dir/" + leaf)),
                "compile identity",
            ),
            (dict(nested, output=build + "/" + nested["output"]), "actual output field"),
            (dict(nested, output="../" + nested["output"]), "relative path spelling"),
            (dict(nested, output=rows[0]["output"]), "unique object identity"),
        ):
            with self.subTest(reason=reason, changed=changed), self.assertRaisesRegex(ValueError, reason):
                join([rows[0], changed])
        missing = dict(nested)
        del missing["output"]
        with self.assertRaisesRegex(ValueError, "actual output field"):
            join([rows[0], missing])
        with self.assertRaisesRegex(ValueError, "database output scope"):
            compile_guard.admit(encoded(rows), result["subject"], cmake_makefile_output="foreign")

    def test_exact_maintained_research_test_material(self):
        tus = (
            "tools/research/literal_columns_tests.cpp",
            "tools/research/marker_codec_tests.cpp",
            "tools/research/numeric_decimal_tests.cpp",
            "tools/research/numeric_transform_tests.cpp",
            "tools/research/palette_codec_tests.cpp",
            "tools/research/scratch_archive.cpp",
            "tools/research/structured_codec_tests.cpp",
            "tools/research/structured_policy.cpp",
        )
        headers = (
            "tools/research/scratch_archive.hpp",
            "tools/research/structured_codec_tests.hpp",
        )
        self.assertEqual(actor.RESEARCH_TEST_TUS, tus)
        self.assertEqual(actor.RESEARCH_TEST_HEADERS, headers)
        regular = ("100644", "a" * 40, 1)
        expected = set(tus + headers)
        foreign = {
            "tools/research/other.cpp",
            "tools/research/numeric_probe.cpp",
            "tools/research/classic_wim_reference/wim_ingress_tests.cpp",
            "tools/research/nested/scratch_archive.hpp",
        }
        tree = dict.fromkeys(expected | foreign | {"src/a.cpp"}, regular)
        material = actor.material_roster(tree)
        self.assertEqual(set(material), expected | {"src/a.cpp"})
        actor.require_research_test_material(material)
        for name in expected:
            missing = {key: value for key, value in material.items() if key != name}
            with self.subTest(name=name), self.assertRaises(ValueError):
                actor.require_research_test_material(missing)
            with self.subTest(name=name), self.assertRaises(ValueError):
                actor.require_research_test_material({**material, name: ("100755", "a" * 40, 1)})

    def test_configured_source_closure_exact_test_target_and_generated_membership(self):
        src = Path("/fixed-source")
        research = [{"source": str(src / name), "target": "flitzzip_test_objects"} for name in actor.RESEARCH_TEST_TUS]
        generated = {"build-portable/lzma-sdk-26.06-encoder/C/" + name: {} for name in actor.GENERATED_SHA}
        compiled = [
            {"source": str(src / name), "target": "flitzzip_native_sdk_encoders"}
            for name in generated
            if name.endswith(".c")
        ]
        self.assertEqual(len(research), 8)
        self.assertEqual(len(compiled), 5)
        normal = {"source": str(src / "src/a.cpp"), "target": "flitzzip_core"}
        rows = [normal, *research, *compiled]
        project = dict.fromkeys(["src/a.cpp", *actor.RESEARCH_TEST_MATERIAL, *generated], {})
        expected = {Path(row["source"]).relative_to(src).as_posix() for row in rows}
        before = actor.PHASE, actor.CONFIGURE_PREDICATE, actor.CONFIGURE_ITEM
        try:
            actor.PHASE = "configure"
            self.assertEqual(actor.configured_source_closure(src, rows, project, generated), expected)
            foreign = {"source": str(src / "tools/research/other.cpp"), "target": "flitzzip_test_objects"}
            cases = (
                ([{"source": "/other/a.cpp", "target": "flitzzip_core"}, *rows], project, "configured-source-relative"),
                ([*rows, foreign], project, "configured-source-material-join"),
                (
                    rows,
                    {key: value for key, value in project.items() if key != actor.RESEARCH_TEST_TUS[0]},
                    "configured-source-material-join",
                ),
                ([normal, *research[1:], *compiled], project, "configured-research-test-context"),
                ([normal, *research, research[0], *compiled], project, "configured-research-test-context"),
                (
                    [normal, {**research[0], "target": "foreign"}, *research[1:], *compiled],
                    project,
                    "configured-research-test-context",
                ),
                ([normal, *research, *compiled[1:]], project, "configured-generated-membership"),
            )
            for changed_rows, changed_project, predicate in cases:
                with self.subTest(predicate=predicate), self.assertRaises(ValueError):
                    actor.configured_source_closure(src, changed_rows, changed_project, generated)
                self.assertEqual(actor.CONFIGURE_PREDICATE, predicate)
        finally:
            actor.PHASE, actor.CONFIGURE_PREDICATE, actor.CONFIGURE_ITEM = before

    def test_exact_native_tree_and_material_roster(self):
        tree = actor.git_tree(self.row("src/a.cpp") + self.row("README.md") + self.row("cmake/x.cmake"))
        self.assertEqual(set(actor.material_roster(tree)), {"src/a.cpp", "cmake/x.cmake"})

    def test_tree_duplicate_untrusted_role_and_path_refused(self):
        for raw in (
            self.row("src/a.cpp") * 2,
            self.row("../outside.cpp"),
            self.row("src/link.cpp", mode="120000"),
            self.row("src/a.cpp")[:-1],
        ):
            with self.subTest(raw=raw), self.assertRaises(ValueError):
                actor.git_tree(raw)

    def test_exact_checkout_eol_only(self):
        attr = {
            "text": "auto",
            "eol": "crlf",
            "filter": "unspecified",
            "working-tree-encoding": "unspecified",
            "ident": "unspecified",
        }
        self.assertEqual(actor.checkout_body(b"a\nb\n", b"a\r\nb\r\n", attr), "EXACT_EOL_CRLF")
        self.assertEqual(actor.checkout_body(b"a\nb\n", b"a\nb\n", attr), "IDENTICAL")
        for actual in (b"a\r\nc\r\n", b"a\r\nb", b"a\nb\r\n"):
            with self.assertRaises(ValueError):
                actor.checkout_body(b"a\nb\n", actual, attr)

    def test_external_filter_and_wrong_attribute_order_refused(self):
        name = "src/a.cpp"
        vals = ("set", "lf", "unspecified", "unspecified", "unspecified")
        fields = [f"{name}\0{k}\0{v}\0".encode() for k, v in zip(actor.ATTRS, vals, strict=True)]
        self.assertEqual(actor.attributes(b"".join(fields), [name])[name]["eol"], "lf")
        bad = fields.copy()
        bad[2] = f"{name}\0filter\0external\0".encode()
        with self.assertRaises(ValueError):
            actor.attributes(b"".join(bad), [name])
        with self.assertRaises(ValueError):
            actor.attributes(b"".join(reversed(fields)), [name])

    def test_publisher_selected_file_and_link_closure(self):
        entries = {
            "p/bin/clang": ("sym", 0, 0o777, "clang-23"),
            "p/bin/clang-23": ("file", 100, 0o755, ""),
            "p/bin/clang++": ("sym", 0, 0o777, "clang"),
            "p/share/unselected": ("file", 99, 0o644, ""),
        }
        selected, total = publisher.publisher_selection(entries, "p", "llvm")
        self.assertEqual(selected, {"p/bin/clang", "p/bin/clang-23", "p/bin/clang++"})
        self.assertEqual(total, 100)
        entries["p/bin/clang"] = ("sym", 0, 0o777, "../../outside")
        with self.assertRaises(ValueError):
            publisher.publisher_selection(entries, "p", "llvm")

    def test_archive_path_refusals(self):
        self.assertEqual(publisher.archive_name("p/bin/clang"), "p/bin/clang")
        for value in ("/outside", "p/../outside", "p/a\\b", "p/a:b"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                publisher.archive_name(value)

    def native_fixture(self):
        leaf_a = "f2ba8f84ab5c1bce84a7b441cb1959cfc7093b7f"
        leaf_b = "0c003832e7bfa9ca8b5c2035c9bd684a5f2623bc"
        child = "0abf42fb79d56cfd91a5fa40c23cf3a0e98f766a"
        root = "df716105b84a77db50054cd4684c07cf3125f6fd"
        rows = b"".join(
            (
                f"100644 blob {leaf_a} 3\ta.cpp\x00".encode(),
                f"040000 tree {child} -\tsrc\x00".encode(),
                f"100644 blob {leaf_b} 3\tsrc/b.cpp\x00".encode(),
            )
        )
        return rows, root, leaf_a, leaf_b, child

    @contextmanager
    def native_git_fixture(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            self.assertFalse(os.access(actor.GIT, os.W_OK))
            self.assertEqual(actor.GIT.resolve(strict=True), actor.GIT)
            before = actor.read_role(actor.GIT, 256 * actor.MIB)
            env = {
                "PATH": "/usr/bin:/bin",
                "HOME": str(root),
                "TMPDIR": str(root),
                "LC_ALL": "C",
                "LANG": "C",
                "GIT_CONFIG_NOSYSTEM": "1",
                "GIT_CONFIG_GLOBAL": os.devnull,
                "GIT_NO_LAZY_FETCH": "1",
                "GIT_TERMINAL_PROMPT": "0",
                "GIT_NO_REPLACE_OBJECTS": "1",
                "GIT_OPTIONAL_LOCKS": "0",
            }

            def native(kind, raw):
                return actor.git_native_object(root, env, kind, raw)

            yield native
            self.assertEqual(actor.read_role(actor.GIT, 256 * actor.MIB), before)
            self.assertEqual(list(root.iterdir()), [])

    def test_native_complete_tree_and_blob_reconstruction(self):
        rows, root, leaf_a, leaf_b, child = self.native_fixture()
        with self.native_git_fixture() as native:
            files, trees = actor.native_full_tree(rows, root, native)
            self.assertEqual(actor.native_object("blob", b"abc", native), leaf_a)
            self.assertEqual(actor.native_object("blob", b"def", native), leaf_b)
        self.assertEqual(files["a.cpp"], ("100644", leaf_a, 3))
        self.assertEqual(files["src/b.cpp"], ("100644", leaf_b, 3))
        self.assertEqual(trees["src"]["native"], child)
        self.assertEqual(trees[""]["native"], root)

    def test_native_wrong_root_child_or_absent_parent_refused(self):
        rows, root, leaf_a, _, child = self.native_fixture()
        for bad, claimed in (
            (rows, "a" * 40),
            (rows.replace(leaf_a.encode(), b"a" * 40), root),
            (rows.replace(child.encode(), b"a" * 40), root),
            (rows.replace(b"src/b.cpp", b"missing/b.cpp"), root),
            (rows + rows, root),
        ):
            with self.native_git_fixture() as native, self.assertRaises(ValueError):
                actor.native_full_tree(bad, claimed, native)

    def test_private_output_budget_and_symlink_refusal(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            reports, temp = root / "reports", root / "tmp"
            reports.mkdir()
            temp.mkdir()
            (reports / "one").write_bytes(b"abc")
            (temp / "two").write_bytes(b"defg")
            self.assertEqual(actor.private_analysis_usage(reports), (3, 1))
            self.assertEqual(actor.private_analysis_usage(temp), (4, 1))
            reserve = actor.ANALYSIS_COMMAND_RESERVE
            with mock.patch.object(
                actor.shutil, "disk_usage", return_value=SimpleNamespace(free=actor.ANALYSIS_DISK_FLOOR + reserve)
            ):
                self.assertEqual(actor.analysis_budget(reports, reserve, temp), (7, 2))
            with (
                mock.patch.object(
                    actor.shutil, "disk_usage", return_value=SimpleNamespace(free=actor.ANALYSIS_DISK_FLOOR - 1)
                ),
                self.assertRaises(ValueError),
            ):
                actor.analysis_budget(reports, 0, temp)
            (reports / "link").symlink_to(temp / "two")
            with self.assertRaises(ValueError):
                actor.private_analysis_usage(reports)

    def test_generated_encoder_roster_explicit(self):
        self.assertEqual(len(actor.GENERATED_SHA), 18)
        self.assertIn("Ppmd7Enc-flitz-r1.c", actor.GENERATED_SHA)
        self.assertNotIn("Ppmd7Enc.c", actor.GENERATED_SHA)
        self.assertTrue(all(len(item) == 64 for item in actor.GENERATED_SHA.values()))

    def test_exact_calibration_standard_import(self):
        name = "flitz_calibration_stock"
        body = b"calls = 1\n"
        pin = (len(body), hashlib.sha256(body).hexdigest())
        with tempfile.TemporaryDirectory() as work:
            ci = Path(work) / "tools" / "ci"
            ci.mkdir(parents=True)
            source = ci / "clang_zip_publisher_tools.py"
            source.write_bytes(body)
            with mock.patch.object(calibration, "STOCK", pin):
                try:
                    module = calibration.source_module(source, pin, name)
                    self.assertEqual(module.calls, 1)
                    self.assertIs(sys.modules[name], module)
                    self.assertEqual(module.__file__, str(source))
                    self.assertFalse((ci / "__pycache__").exists())
                    with self.assertRaises(ValueError):
                        calibration.source_module(source, pin, name)
                finally:
                    sys.modules.pop(name, None)
                with self.assertRaises(ValueError):
                    calibration.source_module(source, (pin[0], "0" * 64), name)
                cache = ci / "__pycache__"
                cache.mkdir()
                with self.assertRaises(ValueError):
                    calibration.source_module(source, pin, name)
                cache.rmdir()
                source.unlink()
                source.symlink_to(ci / "elsewhere.py")
                with self.assertRaises(ValueError):
                    calibration.source_module(source, pin, name)

    def test_exact_publisher_tuple_roster_and_measured_mismatch(self):
        expected = {
            calibration.LLVM[0]: calibration.LLVM[1:],
            calibration.LLVM_BUNDLE[0]: calibration.LLVM_BUNDLE[1:],
            calibration.GH[0]: calibration.GH[1:],
            "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz": (
                66999551,
                "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a",
            ),
        }
        self.assertEqual(publisher.EXACT, expected)
        self.assertEqual(len(expected), 4)
        self.assertTrue(
            all(
                type(size) is int and size > 0 and len(sha) == 64 and all(ch in "0123456789abcdef" for ch in sha)
                for size, sha in publisher.EXACT.values()
            )
        )
        url, size, sha = calibration.LLVM_BUNDLE
        self.assertEqual(sha, "ef3e55f5b900357a85d9bc39f62096d9079079573d32b7ae25dbfebbff7dae09")
        malformed = "ef3e55f5b900357a85d9bc39f62096d9079573d32b7ae25dbfebbff7dae09"
        with tempfile.TemporaryDirectory() as work:
            dest = Path(work).resolve(strict=True) / "bundle.jsonl"
            with (
                mock.patch.object(publisher.urllib.request, "build_opener") as opener,
                self.assertRaises(ValueError),
            ):
                publisher.download_with_retry(url, dest, size, malformed)
            opener.assert_not_called()
            self.assertFalse(dest.exists())

    def test_exact_gh_extract_closed_predicates(self):
        prefix = "gh_2.108.0_linux_amd64"
        elf = bytearray(64)
        elf[:6] = b"\x7fELF\x02\x01"
        elf[18:20] = (62).to_bytes(2, "little")
        notice = b"authored synthetic notice only\n"

        def archive(path, entries):
            with tarfile.open(path, "w:gz") as out:
                for name, body, mode in entries:
                    row = tarfile.TarInfo(name)
                    row.size = len(body)
                    row.mode = mode
                    out.addfile(row, io.BytesIO(body))

        good = [(prefix + "/bin/gh", bytes(elf), 0o755), (prefix + "/LICENSE", notice, 0o644)]
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary).resolve(strict=True)
            selected = root / "good"
            selected.mkdir()
            source = root / "good.tar.gz"
            archive(source, good)
            actor_path, roles = calibration.extract_gh(publisher, source, selected)
            self.assertEqual(actor_path.read_bytes(), elf)
            self.assertEqual((selected / "gh-LICENSE").read_bytes(), notice)
            self.assertEqual(roles["gh"]["sha256"], hashlib.sha256(elf).hexdigest())
            self.assertEqual(calibration.CURRENT_GH_PREDICATE, "actor-elf")

            cases = (
                ("leading", [("/not-admitted", b"x", 0o644)], "archive-name-leading", "member-name"),
                ("duplicate", [*good, good[0]], "verifier-tar-role", "member-role"),
                ("mode", [(good[0][0], good[0][1], 0o4755), good[1]], "copy-mode", "member-copy"),
                ("missing", [good[0]], "verifier-role-census", "role-census"),
                ("elf", [(good[0][0], b"x" * 64, 0o755), good[1]], "verifier-elf64-x86", "actor-elf"),
            )
            for tag, rows, reason, predicate in cases:
                with self.subTest(tag=tag):
                    target = root / tag
                    target.mkdir()
                    candidate = root / (tag + ".tar.gz")
                    archive(candidate, rows)
                    with self.assertRaises(calibration.CalibrationHold) as held:
                        calibration.extract_gh(publisher, candidate, target)
                    marker = calibration.hold_marker("gh-extract", held.exception)
                    self.assertTrue(marker.endswith("reason=" + reason + " predicate=" + predicate))
                    self.assertNotIn(str(root), marker)

            for text, reason in (
                (None, "archive-name-type"),
                ("", "archive-name-extent"),
                ("p/../x", "archive-name-parent"),
                ("p/a:b", "archive-name-forbidden"),
            ):
                with self.subTest(reason=reason), self.assertRaises(publisher.PublisherArchiveHold) as held:
                    publisher.archive_name(text)
                self.assertEqual(held.exception.args, (reason,))
            for tag, data, size, mode, reason in (
                ("extent", b"x", -1, 0o644, "copy-extent"),
                ("read", b"", 1, 0o644, "copy-read"),
                ("tail", b"xx", 1, 0o644, "copy-tail"),
            ):
                with self.subTest(tag=tag), self.assertRaises(publisher.PublisherArchiveHold) as held:
                    publisher.copy_exact(io.BytesIO(data), root / ("direct-" + tag), size, mode)
                self.assertEqual(held.exception.args, (reason,))
            alias = root / "alias"
            alias.symlink_to(selected, target_is_directory=True)
            with self.assertRaises(publisher.PublisherArchiveHold) as held:
                publisher.copy_exact(io.BytesIO(b"x"), alias / "new", 1, 0o644)
            self.assertEqual(held.exception.args, ("copy-parent",))
            with (
                mock.patch.object(calibration.tarfile, "open", side_effect=ValueError("private synthetic detail")),
                self.assertRaises(ValueError) as held,
            ):
                calibration.extract_gh(publisher, source, selected)
            marker = calibration.hold_marker("gh-extract", held.exception)
            self.assertTrue(marker.endswith("reason=shape-or-stock-guard predicate=tar-open"))
            self.assertNotIn("private synthetic detail", marker)
            with (
                mock.patch.object(
                    publisher, "archive_name", side_effect=publisher.PublisherArchiveHold("private synthetic detail")
                ),
                self.assertRaises(calibration.CalibrationHold) as held,
            ):
                calibration.gh_stock_call(publisher, "member-name", prefix)
            self.assertNotIn("private synthetic detail", calibration.hold_marker("gh-extract", held.exception))

    def test_profile_plan_owner_push_route_is_distinct(self):
        (previous, before), (current, head), *_bad_parents = self.pulse_commit_fixtures()
        tree = "1" * 40
        newer = "2" * 40
        env = {
            "GITHUB_EVENT_NAME": "push",
            "GITHUB_ACTIONS": "true",
            "RUNNER_ENVIRONMENT": "github-hosted",
            "RUNNER_OS": "Linux",
            "RUNNER_ARCH": "X64",
            "GITHUB_REPOSITORY": calibration.PULSE_REPO,
            "GITHUB_REF": "refs/heads/main",
            "GITHUB_ACTOR": "strmt7",
            "GITHUB_TRIGGERING_ACTOR": "strmt7",
            "GITHUB_JOB": "qualify-linux-cpu-profile-plan",
            "GITHUB_RUN_ATTEMPT": "1",
            "GITHUB_WORKFLOW_REF": (
                calibration.PULSE_REPO + "/.github/workflows/clang-zip-linux-cpu.yml@refs/heads/main"
            ),
            "FLITZ_CALIBRATION_PUBLIC": "public:false",
            "ANALYSIS_SELECTION": "profile-plan",
            "FLITZ_CLANG_PROFILE_BEFORE": before,
            "FLITZ_CLANG_PROFILE_BEFORE_TREE": tree,
            "GITHUB_SHA": head,
            "GITHUB_WORKFLOW_SHA": head,
            "EXPECTED_HEAD": head,
        }
        self.assertIsNone(actor.profile_plan_job("workflow_dispatch", "qualify-linux-cpu"))
        self.assertIsNone(actor.profile_plan_job("push", "qualify-linux-cpu-profile-plan"))
        for event, job in (
            ("push", "qualify-linux-cpu"),
            ("workflow_dispatch", "qualify-linux-cpu-profile-plan"),
            ("workflow_dispatch", "foreign"),
            ("schedule", "qualify-linux-cpu-profile-plan"),
        ):
            with self.subTest(event=event, job=job), self.assertRaises(ValueError):
                actor.profile_plan_job(event, job)
        self.assertTrue(calibration.pulse_context(env, head))
        self.assertEqual(calibration.pulse_route(env), (before, tree, "qualify-linux-cpu-profile-plan"))
        paths = calibration.PROFILE_PLAN_PULSE_PATHS
        self.assertEqual(paths, (".github/workflows/clang-zip-linux-cpu.yml",))
        self.assertEqual(calibration.pulse_paths("profile-plan"), paths)
        self.assertEqual(calibration.pulse_paths("off"), calibration.PULSE_PATHS)
        self.assertEqual(calibration.pulse_paths("shard00"), calibration.SHARD_PULSE_PATHS)
        self.assertFalse(calibration.pulse_context({"GITHUB_EVENT_NAME": "workflow_dispatch"}, head))
        for field in ("FLITZ_CLANG_PROFILE_BEFORE", "FLITZ_CLANG_PROFILE_BEFORE_TREE"):
            for value in (None, "", "0" * 40, "a" * 39, "A" * 40, 1):
                with self.subTest(field=field, value=value), self.assertRaises(calibration.CalibrationHold):
                    calibration.pulse_context({**env, field: value}, head)
            missing = dict(env)
            del missing[field]
            with self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context(missing, head)
        for field, value in (
            ("GITHUB_JOB", "qualify-linux-cpu"),
            ("GITHUB_ACTOR", "other"),
            ("GITHUB_REPOSITORY", "other/repo"),
            ("GITHUB_RUN_ATTEMPT", "2"),
            ("GITHUB_EVENT_NAME", "schedule"),
            ("FLITZ_CLANG_PROFILE_BEFORE", head),
            ("GH_TOKEN", ""),
            ("GITHUB_TOKEN", ""),
        ):
            with self.subTest(field=field), self.assertRaises(calibration.CalibrationHold):
                calibration.pulse_context({**env, field: value}, head)

        current_native = calibration.pulse_commit_observation(current, head)
        previous_native = calibration.pulse_commit_observation(previous, before)
        change = paths[0].encode("ascii") + b"\0"

        def join(changed=change, old_tree=tree, expected=paths):
            return calibration.pulse_join(
                current, previous, head, before, old_tree, changed, current_native, previous_native, expected
            )

        self.assertEqual(
            join(), {"head": head, "before": before, "tree": newer, "before_tree": tree, "changed": list(paths)}
        )
        for changed in (b"", change + change, change + b"extra.py\0", b"foreign.py\0"):
            with self.subTest(changed=changed), self.assertRaises(calibration.CalibrationHold):
                join(changed=changed)
        with self.assertRaises(calibration.CalibrationHold):
            join(old_tree="3" * 40)
        with self.assertRaises(calibration.CalibrationHold):
            join(changed=b"foreign.py\0", expected=("foreign.py",))
        with self.assertRaises(calibration.CalibrationHold):
            join(expected=calibration.PULSE_PATHS)
