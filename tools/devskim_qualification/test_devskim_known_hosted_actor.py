"""Owned formation/refusal controls with genuine read-only native Git identity.

No SDK, actual package, compiler, scanner or network execution. The caller
provides a fresh private TEST_ROOT and qualified TEST_NATIVE Git context.
"""

import hashlib
import io
import json
import tarfile
import tempfile
import unittest
from email.message import Message
from pathlib import Path
from unittest import mock

import devskim_known_hosted_actor as actor
import devskim_package_metadata as package
import devskim_source_geometry as geometry

TEST_ROOT = None
TEST_NATIVE = None


def temporary():
    if TEST_ROOT is None or not TEST_ROOT.is_absolute() or TEST_ROOT.resolve() != TEST_ROOT or not TEST_ROOT.is_dir():
        raise ValueError("fixed private test root")
    return tempfile.TemporaryDirectory(dir=TEST_ROOT)


def make_tar(path, rows):
    with tarfile.open(path, "w:gz") as archive:
        for name, kind, value in rows:
            info = tarfile.TarInfo(name)
            info.type = kind
            if kind in (tarfile.REGTYPE, tarfile.AREGTYPE):
                info.size = len(value)
                info.mode = 0o755 if name.endswith("/exec") else 0o644
                archive.addfile(info, io.BytesIO(value))
            else:
                info.mode = 0o755
                if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE):
                    info.linkname = value
                archive.addfile(info)


def archive_rows():
    return (
        [(".", tarfile.DIRTYPE, b""), ("a", tarfile.DIRTYPE, b"")]
        + [("a/f" + str(i), tarfile.REGTYPE, bytes([i])) for i in range(101)]
        + [("a/exec", tarfile.REGTYPE, b"ordinary inert bytes")]
    )


class FakeResponse(io.BytesIO):
    def __init__(self, value, *, url=actor.SDK_URL, status=200, length=None, encoding=None):
        super().__init__(value)
        self.url = url
        self.status = status
        self.headers = Message()
        self.headers["Content-Length"] = str(len(value) if length is None else length)
        if encoding is not None:
            self.headers["Content-Encoding"] = encoding

    def geturl(self):
        return self.url


class KnownHostedActorTests(unittest.TestCase):
    def test_signature_host_checkpoint_diagnostic_closed(self):
        for checkpoint in range(1, 28):
            with self.subTest(checkpoint=checkpoint), mock.patch("builtins.print") as emitter:
                with actor.signature_host_stage(checkpoint):
                    pass
                emitter.assert_not_called()
                private = ValueError("private input must not be emitted")
                with self.assertRaises(ValueError) as caught, actor.signature_host_stage(checkpoint):
                    raise private
                self.assertIs(caught.exception, private)
                emitter.assert_called_once_with(
                    f"DEVSKIM_SIGNATURE_HOST_SNAPSHOT_R2 state=HOLD checkpoint={checkpoint:02d}", flush=True
                )
        for invalid in (False, True, 0, 28, -1, 1.0, "1", None):
            with self.subTest(invalid=invalid), mock.patch("builtins.print") as emitter:
                with self.assertRaises(ValueError), actor.signature_host_stage(invalid):
                    self.fail("invalid checkpoint entered")
                emitter.assert_not_called()

    def test_signature_host_snapshot_first_resolve_failure_is_typed(self):
        private = OSError("private path must not be emitted")
        with mock.patch.object(actor.Path, "resolve", side_effect=private), mock.patch("builtins.print") as emitter:
            with self.assertRaises(OSError) as caught:
                actor.signature_host_snapshot()
            self.assertIs(caught.exception, private)
            emitter.assert_called_once_with("DEVSKIM_SIGNATURE_HOST_SNAPSHOT_R2 state=HOLD checkpoint=01", flush=True)

    def test_signature_notice_fault_vocabulary_closed(self):
        for number, expected in (
            (actor.errno.ENOENT, "NOT_FOUND"),
            (actor.errno.ENOTDIR, "NOT_DIRECTORY"),
            (actor.errno.EACCES, "ACCESS"),
            (actor.errno.EPERM, "PERMISSION"),
            (actor.errno.ELOOP, "LOOP"),
            (actor.errno.EIO, "IO"),
            (actor.errno.ESTALE, "STALE"),
            (None, "NO_ERRNO"),
            (actor.errno.EINVAL, "OTHER_OS"),
        ):
            with self.subTest(number=number):
                error = OSError(number, "private", "/private/path")
                self.assertEqual(actor.signature_notice_fault(error), expected)
        self.assertEqual(actor.signature_notice_fault(ValueError("private")), "VALUE")
        self.assertEqual(actor.signature_notice_fault(RuntimeError("private")), "RUNTIME")
        self.assertEqual(actor.signature_notice_fault(TypeError("private")), "OTHER")

    def test_signature_notice_substages_preserve_refusals(self):
        name = actor.SIGNATURE_HOST_ROLES[5]
        path = Path(name)
        good_mode = actor.stat.S_IFREG | 0o644
        good_pin = (3, "a" * 64)
        private = "/private/fixture"
        rows = (
            (1, "NOT_FOUND", OSError(actor.errno.ENOENT, private), path, 0, good_mode, False, None, 0),
            (2, "VALUE", None, Path(private), 0, good_mode, False, None, 0),
            (3, "ACCESS", None, path, 0, good_mode, False, OSError(actor.errno.EACCES, private), 0),
            (4, "VALUE", None, path, 1, good_mode, False, None, 0),
            (5, "VALUE", None, path, 0, actor.stat.S_IFDIR | 0o755, False, None, 0),
            (6, "VALUE", None, path, 0, good_mode | 0o022, False, None, 0),
            (7, "VALUE", None, path, 0, good_mode, True, None, 0),
            (8, "IO", None, path, 0, good_mode, False, None, 1),
        )
        for substage, fault, resolve_error, resolved, uid, mode, writable, stat_error, read_calls in rows:
            with (
                self.subTest(substage=substage),
                mock.patch.object(actor.Path, "resolve", return_value=resolved, side_effect=resolve_error),
                mock.patch.object(
                    actor.Path, "stat", return_value=mock.Mock(st_uid=uid, st_mode=mode), side_effect=stat_error
                ),
                mock.patch.object(actor.os, "access", return_value=writable),
                mock.patch.object(actor, "read_role", side_effect=OSError(actor.errno.EIO, private)) as read,
                mock.patch("builtins.print") as emitter,
            ):
                with self.assertRaises((ValueError, OSError)) as caught:
                    actor.system_role(name, notice_diagnostic=True)
                if resolve_error is not None or stat_error is not None:
                    self.assertIs(caught.exception, resolve_error or stat_error)
                self.assertEqual(read.call_count, read_calls)
                emitter.assert_called_once_with(
                    f"DEVSKIM_SIGNATURE_HOST_NOTICE_R3 state=HOLD substage={substage:02d} fault={fault}",
                    flush=True,
                )
        with (
            mock.patch.object(actor.Path, "resolve", return_value=path),
            mock.patch.object(actor.Path, "stat", return_value=mock.Mock(st_uid=0, st_mode=good_mode)),
            mock.patch.object(actor.os, "access", return_value=False),
            mock.patch.object(actor, "read_role", return_value=good_pin) as read,
            mock.patch("builtins.print") as emitter,
        ):
            self.assertEqual(actor.system_role(name, notice_diagnostic=True), (path, good_pin))
            self.assertEqual(actor.system_role(name), (path, good_pin))
            self.assertEqual(read.call_args_list, [mock.call(path, 128 * actor.MIB)] * 2)
            emitter.assert_not_called()
        with (
            mock.patch.object(actor.Path, "resolve", side_effect=OSError(actor.errno.ENOENT, private)),
            mock.patch("builtins.print") as emitter,
        ):
            with self.assertRaises(OSError):
                actor.system_role(name)
            with self.assertRaises(ValueError):
                actor.system_role("/usr/not-notice", notice_diagnostic=True)
            emitter.assert_not_called()

    def test_signature_lifecycle_first_cause_is_sticky(self):
        state = actor.SignatureLife()
        self.assertEqual(state.first, "NONE")
        state.cause("map-path-deleted-memfd")
        for later in ("lifecycle-signal", "lifecycle-group", "retirement", "lifecycle-lineage"):
            state.cause(later)
            self.assertEqual(state.first, "map-path-deleted-memfd")
        with self.assertRaises(ValueError):
            state.cause("/private/raw/path")

    def test_signature_lifecycle_capture_requires_all_joins(self):
        def closed():
            state = actor.SignatureLife()
            state.direct, state.group, state.lineage = "REAPED", "ABSENT", "CLOSED"
            state.terminal_rc = state.reap_rc = 0
            state.terminal_samples = state.group_queries = 1
            state.eof = state.restored = True
            return state

        self.assertTrue(actor.signature_life_ordinary(closed()))
        for name, value in (
            ("direct", "UNKNOWN"),
            ("group", "EXISTS"),
            ("lineage", "UNCONFIRMED"),
            ("terminal_rc", 1),
            ("reap_rc", None),
            ("terminal_rc", False),
            ("terminal_samples", True),
            ("group_queries", True),
            ("group_queries", 0),
            ("adopted", [0]),
            ("eof", False),
            ("restored", False),
            ("first", "map-path-deleted-memfd"),
        ):
            with self.subTest(field=name):
                state = closed()
                setattr(state, name, value)
                self.assertFalse(actor.signature_life_capture(state, "supplier"))
                self.assertFalse(actor.signature_life_ordinary(state))

    def test_signature_lifecycle_signal_is_original_only(self):
        def live():
            state = actor.SignatureLife()
            state.direct = "LIVE"
            state.birth = (11, 12, 12, 13)
            state.cause("capture-timeout")
            return state

        self.assertTrue(actor.signature_life_cleanup_allowed(live(), True))
        self.assertFalse(actor.signature_life_cleanup_allowed(live(), False))
        for name, value in (
            ("first", "lifecycle-live"),
            ("first", "lifecycle-terminal"),
            ("first", "NONE"),
            ("direct", "EXIT_OBSERVED"),
            ("direct", "REAPED"),
            ("direct", "UNKNOWN"),
            ("birth", None),
            ("terminal_rc", 0),
            ("reap_rc", 0),
            ("terminal_samples", 1),
            ("group_queries", 1),
            ("signal", "ONE_PRE_REAP_ORIGINAL"),
            ("cleanup", "ATTEMPTED"),
        ):
            with self.subTest(field=name):
                state = live()
                setattr(state, name, value)
                self.assertFalse(actor.signature_life_cleanup_allowed(state, True))
        state = live()
        state.first = "map-path-deleted-memfd"
        self.assertTrue(actor.signature_life_cleanup_allowed(state, True))

    def test_signature_lifecycle_exact_authored_modes(self):
        for mode, rc, body in (
            ("natural", 0, b"LIFECYCLE_CHILD natural\n"),
            ("malformed", 7, b"LIFECYCLE_CHILD malformed\n"),
            ("terminal", 0, b"LIFECYCLE_CHILD terminal\n"),
            ("timeout", -9, b"LIFECYCLE_CHILD waiting\n"),
            ("adopt", 0, b"LIFECYCLE_CHILD parent\nLIFECYCLE_CHILD descendant\n"),
        ):
            with self.subTest(mode=mode):
                state = actor.SignatureLife()
                state.direct, state.group, state.lineage = "REAPED", "ABSENT", "CLOSED"
                state.terminal_rc = state.reap_rc = rc
                state.terminal_samples = state.group_queries = state.live_samples = 1
                state.eof = state.restored = True
                if mode == "terminal":
                    state.cleanup = "REFUSED_TERMINAL"
                if mode == "timeout":
                    state.cause("capture-timeout")
                    state.signal, state.signal_status = "ONE_PRE_REAP_ORIGINAL", "SENT"
                    state.cleanup = "ATTEMPTED"
                if mode == "adopt":
                    state.group, state.adopted = "EXISTS", [0]
                self.assertTrue(actor.signature_evaluate_control(state, mode, body, b""))
                self.assertFalse(actor.signature_evaluate_control(state, mode, body + b"x", b""))
                self.assertFalse(actor.signature_evaluate_control(state, mode, body, b"x"))
                if mode in ("malformed", "timeout", "adopt"):
                    self.assertFalse(actor.signature_life_ordinary(state))
                if mode in ("timeout", "adopt"):
                    self.assertFalse(actor.signature_life_capture(state, "supplier"))

    def test_signature_lifecycle_prior_child_none_is_not_echild(self):
        with mock.patch.object(actor.os, "waitid", return_value=None):
            self.assertFalse(actor.signature_no_prior_child())
        with mock.patch.object(actor.os, "waitid", return_value=object()):
            self.assertFalse(actor.signature_no_prior_child())
        with mock.patch.object(actor.os, "waitid", side_effect=ChildProcessError(actor.errno.ECHILD, "test")):
            self.assertTrue(actor.signature_no_prior_child())
        with (
            mock.patch.object(actor.os, "waitid", side_effect=ChildProcessError(actor.errno.EINVAL, "test")),
            self.assertRaises(ValueError),
        ):
            actor.signature_no_prior_child()

    def test_signature_lifecycle_adopt_cap_does_not_consume_fifth(self):
        for result in (None, object()):
            state = actor.SignatureLife()
            state.adopted = [0, 0, 0, 0]
            with mock.patch.object(actor.os, "waitid", return_value=result) as wait:
                actor.signature_drain(state)
                wait.assert_called_once_with(actor.os.P_ALL, 0, actor.os.WEXITED | actor.os.WNOHANG | actor.os.WNOWAIT)
            self.assertEqual(state.adopted, [0, 0, 0, 0])
            self.assertEqual(state.lineage, "UNCONFIRMED")
            self.assertEqual(state.first, "lifecycle-lineage")
        state = actor.SignatureLife()
        state.adopted = [0, 0, 0, 0]
        with mock.patch.object(actor.os, "waitid", side_effect=ChildProcessError(actor.errno.ECHILD, "test")) as wait:
            actor.signature_drain(state)
            wait.assert_called_once_with(actor.os.P_ALL, 0, actor.os.WEXITED | actor.os.WNOHANG | actor.os.WNOWAIT)
        self.assertEqual(state.adopted, [0, 0, 0, 0])
        self.assertEqual(state.lineage, "CLOSED")
        self.assertEqual(state.first, "NONE")
        self.assertFalse(actor.signature_life_ordinary(state))

    def test_signature_lifecycle_marker_never_emits_private_values(self):
        state = actor.SignatureLife()
        state.cause("map-path-deleted-memfd")
        state.own_pid = 1234567
        state.birth = ("/private/raw/path",)
        state.direct, state.group, state.lineage = "REAPED", "ABSENT", "CLOSED"
        state.signal, state.signal_status = "ONE_PRE_REAP_ORIGINAL", "SENT"
        with mock.patch.object(actor, "SIGNATURE_LIFE_CURRENT", state):
            self.assertEqual(
                actor.signature_lifecycle_marker(),
                "DEVSKIM_SIGNATURE_LIFECYCLE_R1 mode=UNSET first=map-path-deleted-memfd direct=REAPED group=ABSENT "
                "lineage=CLOSED signal=ONE_PRE_REAP_ORIGINAL signal_status=SENT cleanup=NOT_REQUESTED "
                "adopted=0 capture=UNASSESSED",
            )
            state.group = "/private/raw/path"
            with self.assertRaises(ValueError):
                actor.signature_lifecycle_marker()
        with mock.patch.object(actor, "signature_step_name", "lifecycle-lineage"):
            self.assertTrue(
                actor.signature_hold_marker().startswith(
                    "DEVSKIM_KNOWN_SIGNATURE_R4 state=HOLD step=lifecycle-lineage "
                )
            )

    def test_delivery_metadata_exact_manual_or_ordinary_push(self):
        head, before = "1" * 40, "2" * 40
        self.assertIsNone(actor.calibration_delivery("workflow_dispatch", head, "", "", ""))
        self.assertEqual(actor.calibration_delivery("push", head, before, head, "false:false:false"), before)
        refuses = [
            ("pull_request", head, before, head, "false:false:false"),
            ("workflow_dispatch", head, before, "", ""),
            ("workflow_dispatch", head, "", head, ""),
            ("workflow_dispatch", head, "", "", "false:false:false"),
            ("push", head, "", head, "false:false:false"),
            ("push", head, "0" * 40, head, "false:false:false"),
            ("push", head, head, head, "false:false:false"),
            ("push", head, "A" * 40, head, "false:false:false"),
            ("push", head, before, before, "false:false:false"),
            ("push", head, before, head, "true:false:false"),
            ("push", head, before, head, "false:true:false"),
            ("push", head, before, head, "false:false:true"),
            ("push", head, before, head, "false:false:null"),
            ("push", "0" * 40, before, "0" * 40, "false:false:false"),
            ("push", head, before, head, None),
        ]
        for row in refuses:
            with self.subTest(row=row), self.assertRaises(ValueError):
                actor.calibration_delivery(*row)

    def test_exact_push_parent_and_selected_change_roster(self):
        tree = b"tree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\n"
        author = (
            b"author Known Fixture <fixture@example.invalid> 1760000000 +0000\n"
            b"committer Known Fixture <fixture@example.invalid> 1760000000 +0000\n\n"
            b"Public test commit only.\n"
        )
        previous = tree + author
        before = actor.commit_id(previous, TEST_NATIVE)
        current = tree + b"parent " + before.encode("ascii") + b"\n" + author
        head = actor.commit_id(current, TEST_NATIVE)
        paths = actor.calibration_paths()
        self.assertEqual(len(paths), 15)
        self.assertEqual(len(set(paths)), 15)
        self.assertEqual(
            set(paths),
            set(actor.PINS)
            | {
                ".github/workflows/devskim-known-calibration.yml",
                "tools/devskim_qualification/devskim_known_hosted_actor.py",
            },
        )
        one, two = (x.encode("ascii") + b"\0" for x in paths[:2])
        self.assertEqual(actor.push_selection(current, previous, one, head, before, TEST_NATIVE), 1)
        self.assertEqual(actor.push_selection(current, previous, one + two, head, before, TEST_NATIVE), 2)
        for diff in (
            b"",
            one[:-1],
            one + one,
            b"\0",
            b"src/other.cpp\0",
            b"../foreign\0",
            b"\xff\0",
            b"x" * 4097,
            one + b"\0",
        ):
            with self.subTest(diff=diff[:20]), self.assertRaises(ValueError):
                actor.push_selection(current, previous, diff, head, before, TEST_NATIVE)
        for doc in (
            tree + author,
            tree + b"parent " + before.encode("ascii") + b"\nparent " + b"3" * 40 + b"\n" + author,
            tree + b"parent " + b"3" * 40 + b"\n" + author,
            b"invalid tree\nparent " + before.encode("ascii") + b"\n" + author,
            tree
            + b"author Known Fixture <fixture@example.invalid> 1760000000 +0000\n"
            + b"parent "
            + before.encode("ascii")
            + b"\n"
            + author,
            tree + b"parent " + before.encode("ascii") + b"\n",
        ):
            with self.assertRaises(ValueError):
                actor.push_selection(doc, previous, one, actor.commit_id(doc, TEST_NATIVE), before, TEST_NATIVE)
            # Even if the genuine Git parser refuses earlier, the unchanged
            # structural subcheck is independently required to refuse.
            with self.assertRaises(ValueError):
                actor.push_structure(doc, one, before)
        with self.assertRaises(ValueError):
            actor.push_selection(current, previous + b"foreign", one, head, before, TEST_NATIVE)
        with self.assertRaises(ValueError):
            actor.push_selection(current, previous, one, "4" * 40, before, TEST_NATIVE)

    def test_native_git_identity_is_separate_from_content_sha256(self):
        blob = b"Flitz public Git identity contract v1\n"
        commit = (
            b"tree 4b825dc642cb6eb9a060e54bf8d69288fbee4904\n"
            b"author Known Fixture <fixture@example.invalid> 1760000000 +0000\n"
            b"committer Known Fixture <fixture@example.invalid> 1760000000 +0000\n\n"
            b"Public native identity only.\n"
        )
        git_sha1 = "34dc4ff3005705f9b9b9842eb395d5e81f94d940"
        content_sha256 = "07a3e5bbc745b42e6155ddc55da86f8a77e877a550eddb5a2e8b6bec3b74a876"
        self.assertEqual(actor.blob_id(blob, TEST_NATIVE), git_sha1)
        self.assertEqual(package.native_blob(blob, TEST_NATIVE), git_sha1)
        self.assertEqual(geometry.native_blob(blob, 40, TEST_NATIVE), git_sha1)
        self.assertEqual(
            geometry.native_blob(blob, 64), "a0b519f8fedf2fd8d3bcedbd635a6aaa2cf138167c2b240ac25ebf58c4278bbf"
        )
        self.assertEqual(actor.bytes_id(blob), (38, content_sha256))
        self.assertEqual(package.sha(blob), content_sha256)
        self.assertEqual(actor.commit_id(commit, TEST_NATIVE), "4a6e29723d9d3ce6849036735f4f5c2c1fdaa83f")
        self.assertEqual(
            actor.bytes_id(commit), (207, "d0a192087a1a66493d22b90a3ff9b4aced1d48714c24b2916dbb01856a0cab8d")
        )
        altered = blob + b"!"
        self.assertNotEqual(actor.blob_id(altered, TEST_NATIVE), git_sha1)
        self.assertNotEqual(package.sha(altered), content_sha256)
        with self.assertRaises(ValueError):
            actor.blob_id(blob, None)
        with self.assertRaises(ValueError):
            package.native_blob(blob, None)
        with self.assertRaises(ValueError):
            geometry.native_blob(blob, 40, None)

    def test_signature_diagnostics_are_closed_numeric(self):
        success = b"Successfully verified package 'Microsoft.CST.DevSkim.CLI.1.0.100'.\n"
        evidence = b"warning NU3018: PRIVATE CERTIFICATE SOURCE\nerror NU3042: PRIVATE URL\nNU3999\n"
        metrics = actor.signature_counts(success, evidence, rc=1, retired=True, samples=4, required_missing=1)
        self.assertEqual(set(metrics), set(actor.SIGNATURE_METRIC_KEYS))
        self.assertEqual(metrics["success_lines"], 1)
        self.assertEqual(metrics["warning_error_tokens"], 5)
        self.assertEqual(metrics["nu3018"], 1)
        self.assertEqual(metrics["nu3042"], 1)
        self.assertEqual(metrics["other_nu3xxx"], 1)
        with (
            mock.patch.object(actor, "signature_step_name", "command"),
            mock.patch.object(actor, "signature_metrics", metrics),
        ):
            marker = actor.signature_hold_marker()
            self.assertTrue(marker.startswith("DEVSKIM_KNOWN_SIGNATURE_R4 state=HOLD step=command rc=1"))
            self.assertNotIn("PRIVATE", marker)
            self.assertNotIn("CERTIFICATE", marker)
            self.assertNotIn("URL", marker)
            self.assertEqual(len(marker.split()), 3 + len(actor.SIGNATURE_METRIC_KEYS))
        for out, err, retired, expected in (
            (b"\xff", b"", True, 0),
            (success, evidence, False, -1),
            (b"x" * (actor.CAP + 1), b"", True, -1),
        ):
            result = actor.signature_counts(out, err, rc=0, retired=retired, samples=0, required_missing=2)
            self.assertEqual(result["utf8"], expected)
            self.assertEqual(result["success_lines"], -1)
        for kwargs in ({"retired": 1}, {"samples": -1}, {"required_missing": 65}):
            args = {"rc": 0, "retired": True, "samples": 1, "required_missing": 0} | kwargs
            with self.assertRaises(ValueError):
                actor.signature_counts(b"", b"", **args)

    def test_signature_map_substeps_use_only_owned_synthetic_proc(self):
        # A fake proc image and maps in the private test root; no live process.
        with temporary() as name:
            root = Path(name)
            image = root / "image"
            image.write_bytes(b"synthetic mapping role")
            proc = root / "proc"
            pid = 123
            original = proc / str(pid)
            original.mkdir(parents=True)
            (original / "exe").symlink_to(image)
            stat_file = original / "stat"
            stat_text = str(pid) + " (fixture) " + " ".join(["S", "0", str(pid)] + ["0"] * 16 + ["7"])
            stat_file.write_text(stat_text, encoding="ascii")
            maps = original / "maps"
            st = image.stat()
            device = f"{actor.os.major(st.st_dev):x}:{actor.os.minor(st.st_dev):x}"
            prefix = f"0001-0002 r--p 00000000 {device} {st.st_ino} "
            valid = (prefix + str(image) + "\n").encode("utf-8")
            selected = {image: actor.bytes_id(image.read_bytes())}

            def path(value):
                return proc if value == "/proc" else Path(value)

            with (
                mock.patch.object(actor, "Path", side_effect=path),
                mock.patch.object(actor, "signature_step_name", "preparation"),
            ):
                maps.write_bytes(valid)
                observed = actor.read_maps(pid, image, selected, {}, {}, label="package-signature")
                self.assertEqual(observed, ("7", {image}))
                self.assertEqual(actor.signature_step_name, "map-selected-custody")
                refusals = [
                    (b"\xff", selected, UnicodeDecodeError, "map-decode"),
                    (b"too few\n", selected, ValueError, "map-fields"),
                    ((prefix + "relative\n").encode(), selected, ValueError, "map-path-absolute"),
                    ((prefix + str(image) + " (deleted)\n").encode(), selected, ValueError, "map-path-deleted-other"),
                    (
                        (prefix + "/memfd:doublemapper-template (deleted)\n").encode(),
                        selected,
                        ValueError,
                        "map-path-deleted-template",
                    ),
                    (
                        (prefix + "/memfd:synthetic-other (deleted)\n").encode(),
                        selected,
                        ValueError,
                        "map-path-deleted-memfd",
                    ),
                    ((prefix + str(image) + "\\012\n").encode(), selected, ValueError, "map-path-backslash"),
                    ((prefix + str(root / "absent") + "\n").encode(), selected, FileNotFoundError, "map-path-resolve"),
                    (valid.replace(device.encode(), b"g:1", 1), selected, ValueError, "map-device-parse"),
                    (
                        (prefix.replace(f" {st.st_ino} ", f" {st.st_ino + 1} ") + str(image) + "\n").encode(),
                        selected,
                        ValueError,
                        "map-file-identity",
                    ),
                    (valid, {image: (1, "0" * 64)}, ValueError, "map-selected-custody"),
                    (valid, {}, ValueError, "map-system-scope"),
                ]
                for body, admitted, error, phase in refusals:
                    maps.write_bytes(body)
                    with self.assertRaises(error):
                        actor.read_maps(pid, image, admitted, {}, {}, label="package-signature")
                    self.assertEqual(actor.signature_step_name, phase)
                    marker = actor.signature_hold_marker()
                    self.assertIn("step=" + phase + " ", marker)
                    self.assertNotIn(str(root), marker)
                maps.write_bytes(valid)
                with self.assertRaises(ValueError):
                    actor.read_maps(pid, root, selected, {}, {}, label="package-signature")
                self.assertEqual(actor.signature_step_name, "map-stat-identity")
                stat_file.unlink()
                self.assertIsNone(actor.read_maps(pid, image, selected, {}, {}, label="package-signature"))
                self.assertEqual(actor.signature_step_name, "map-stat-read")

    def test_exact_relative_roster(self):
        self.assertEqual(
            actor.rel("sdk/10.0.405/AppHostTemplate/apphost"), Path("sdk/10.0.405/AppHostTemplate/apphost")
        )
        for bad in ("", "/", "/x", "a//b", "a/../b", "a/./b", "a\\b", "x:y", "a/ x", "a/x ", "a/\0", "é", "x" * 513):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.rel(bad)

    def test_strict_json(self):
        self.assertEqual(actor.strict_json(b'{"a":[1,true]}'), {"a": [1, True]})
        for bad in (b'{"a":1,"a":2}', b'{"a":NaN}', b'{"a":Infinity}', b'{"a":-Infinity}'):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.strict_json(bad)

    def test_shim_slot_exact_and_refusals(self):
        template = b"prefix" + actor.HOST_SLOT + b"\0" * (1024 - len(actor.HOST_SLOT)) + b"suffix"
        shim = Path("/owned/tool/devskim")
        short = shim.parent / "entry.dll"
        long = shim.parent / (".store/" + "x" * 85) / "devskim.dll"
        for entry in (short, long):
            path = entry.relative_to(shim.parent).as_posix().encode("ascii")
            expected = b"prefix" + path + b"\0" * (1024 - len(path)) + b"suffix"
            self.assertEqual(actor.expected_shim(template, entry, shim), expected)
        for t, e in (
            (b"no-slot", short),
            (template + actor.HOST_SLOT, short),
            (template.replace(b"\0", b"X", 1), short),
            (b"prefix" + actor.HOST_SLOT, short),
            (template, Path("/different/entry.dll")),
            (template, shim.parent / ("x" * 1024)),
        ):
            with self.subTest(), self.assertRaises(ValueError):
                actor.expected_shim(t, e, shim)

    def test_exact_tar_inventory(self):
        with temporary() as name:
            root = Path(name)
            package = root / "synthetic.tar.gz"
            make_tar(package, archive_rows())
            output = root / "out"
            result = actor.extract_sdk(package, output)
            self.assertEqual(len(result), 102)
            self.assertEqual(result["a/f100"], actor.bytes_id(b"d"))
            self.assertEqual(result, actor.inventory(output))
            self.assertEqual((output / "a/exec").read_bytes(), b"ordinary inert bytes")
            self.assertTrue((output / "a/exec").stat().st_mode & 0o111)

    def test_tar_refusals_no_escape(self):
        controls = [
            ("../escape", tarfile.REGTYPE, b"x"),
            ("/escape", tarfile.REGTYPE, b"x"),
            ("a/f0", tarfile.REGTYPE, b"x"),
            ("a/sym", tarfile.SYMTYPE, "../../../escape"),
            ("a/hard", tarfile.LNKTYPE, "a/f0"),
            ("a/pipe", tarfile.FIFOTYPE, b""),
            ("a/../escape", tarfile.REGTYPE, b"x"),
            ("a//double", tarfile.REGTYPE, b"x"),
        ]
        for row in controls:
            with self.subTest(kind=row[1]), temporary() as name:
                root = Path(name)
                package = root / "synthetic.tar.gz"
                make_tar(package, archive_rows() + [row])
                with self.assertRaises((ValueError, FileExistsError)):
                    actor.extract_sdk(package, root / "out")
                self.assertFalse((root / "escape").exists())

    def test_inventory_refuses_link(self):
        with temporary() as name:
            root = Path(name)
            (root / "a").write_bytes(b"ordinary inert bytes")
            (root / "link").symlink_to(root / "a")
            with self.assertRaises(ValueError):
                actor.inventory(root)

    def test_exact_assets_and_refusals(self):
        keys = {"devskim.dll", "DotnetToolSettings.xml"}
        base = {
            "version": 3,
            "targets": {
                "net10.0/linux-x64": {
                    "Microsoft.CST.DevSkim.CLI/1.0.100": {
                        "type": "package",
                        "tools": {"tools/net10.0/any/" + key: {} for key in keys},
                    }
                }
            },
            "libraries": {},
            "projectFileDependencyGroups": {},
        }
        with temporary() as name:
            path = Path(name) / "assets.json"
            path.write_bytes(json.dumps(base).encode())
            actor.check_assets(path, keys)
            controls = [
                {**base, "version": 4},
                {**base, "extra": {}},
                {**base, "libraries": {"foreign": {}}},
                {**base, "targets": {}},
                {**base, "targets": {"net9.0/linux-x64": next(iter(base["targets"].values()))}},
                {**base, "targets": {"net10.0/linux-x64": {"foreign/1.0.100": {}}}},
                {
                    **base,
                    "targets": {
                        "net10.0/linux-x64": {
                            "Microsoft.CST.DevSkim.CLI/1.0.100": {
                                "type": "package",
                                "tools": {"tools/net10.0/any/devskim.dll": {}},
                            }
                        }
                    },
                },
                {
                    **base,
                    "targets": {
                        "net10.0/linux-x64": {
                            "Microsoft.CST.DevSkim.CLI/1.0.100": {
                                "type": "package",
                                "tools": {"tools/net10.0/any/" + key: {"unknown": "shape"} for key in keys},
                            }
                        }
                    },
                },
            ]
            for bad in controls:
                with self.subTest(), self.assertRaises(ValueError):
                    path.write_bytes(json.dumps(bad).encode())
                    actor.check_assets(path, keys)

    def test_download_uses_fake_response_only(self):
        payload = b"authored inert synthetic HTTP witness"
        sha = hashlib.sha512(payload).hexdigest()
        with temporary() as name, mock.patch.object(actor.urllib.request, "getproxies", return_value={}):
            root = Path(name)
            out = root / "good"
            with mock.patch.object(actor.urllib.request, "build_opener") as build:
                build.return_value.open.return_value = FakeResponse(payload)
                self.assertEqual(actor.download(actor.SDK_URL, out, 100, sha, "sha512"), (len(payload), sha))
            self.assertEqual(out.read_bytes(), payload)
            for proxy in ("http", "https", "all", "HTTPS"):
                with (
                    self.subTest(proxy=proxy),
                    mock.patch.object(
                        actor.urllib.request, "getproxies", return_value={proxy: "http://proxy.example.invalid"}
                    ),
                    mock.patch.object(actor.urllib.request, "build_opener") as build,
                ):
                    rejected = root / "proxy-refused"
                    with self.assertRaises(ValueError):
                        actor.download(actor.SDK_URL, rejected, 100, sha, "sha512")
                    build.assert_not_called()
                    self.assertFalse(rejected.exists())
            cases = [
                (FakeResponse(payload, url=actor.SDK_URL + "?different"), 100, sha),
                (FakeResponse(payload, status=206), 100, sha),
                (FakeResponse(payload, length=1000), 100, sha),
                (FakeResponse(payload, length=len(payload) + 1), 100, sha),
                (FakeResponse(payload, encoding="gzip"), 100, sha),
                (FakeResponse(payload), 100, "0" * 128),
            ]
            for i, (response, cap, digest) in enumerate(cases):
                with self.subTest(index=i), mock.patch.object(actor.urllib.request, "build_opener") as build:
                    build.return_value.open.return_value = response
                    with self.assertRaises(ValueError):
                        actor.download(actor.SDK_URL, root / ("bad" + str(i)), cap, digest, "sha512")
            error_body = mock.Mock()
            error_body.read.side_effect = AssertionError("redirect body must remain unread")
            with self.assertRaisesRegex(ValueError, "fixed publisher redirect refusal"):
                actor.NoRedirect().http_error_302(None, error_body, 302, None, None)
            error_body.close.assert_called_once_with()
            error_body.read.assert_not_called()
            with self.assertRaises(ValueError):
                actor.download("https://example.invalid", root / "foreign", 100, sha, "sha512")
