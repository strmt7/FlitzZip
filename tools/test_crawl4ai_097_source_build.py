"""Synthetic contracts for the exact prospective 0.9.7 cache/build adapter.

Only own temporary files and mocked source admission/build calls; no supplier
network, dependency install, publisher execution or product qualification.
"""

from __future__ import annotations

import hashlib
import io
import os
import subprocess
import tarfile
import tempfile
import unittest
import urllib.error
from contextlib import ExitStack, contextmanager
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import Mock, patch

from tools import crawl4ai_097_source_build as build
from tools import crawl4ai_097_source_worker as worker
from tools import crawl4ai_tool


class ExactCandidateCacheTests(unittest.TestCase):
    def wheel(self, home: Path) -> Path:
        return home / ("crawl4ai-wheel-" + "a" * 16) / build.qualified.WHEEL_NAME

    def test_exact_source_cache_no_implicit_download(self):
        for allow in (False, True):
            with self.subTest(allow=allow), tempfile.TemporaryDirectory() as owned:
                home = Path(owned).resolve()
                expected = home / "source" / build.qualified.PUBLISHER[1] / "crawl4ai-0.9.7.tar.gz"
                data = {"source": expected.name}
                with (
                    patch.object(build, "recipe", return_value=data),
                    patch.object(build.qualified, "stable_exact") as held,
                    patch.object(build, "_admit_source", return_value=expected) as admission,
                ):
                    if allow:
                        self.assertEqual(build.source_archive(home, allow_download=True), expected)
                        admission.assert_called_once_with(home, expected, data)
                    else:
                        with self.assertRaisesRegex(ValueError, "separate admission"):
                            build.source_archive(home)
                        admission.assert_not_called()
                    held.assert_not_called()
                    admission.reset_mock()
                    expected.parent.mkdir(parents=True)
                    expected.write_bytes(b"inert")
                    self.assertEqual(build.source_archive(home, allow_download=allow), expected)
                    held.assert_called_once_with(expected, build.qualified.PUBLISHER)
                    admission.assert_not_called()
                self.assertEqual(expected.read_bytes(), b"inert")

    def test_explicit_source_material_one_pinned_request_and_exact_bytes(self):
        original = b"private synthetic publisher archive"
        for state in ("exact", "short", "extra", "wrong", "redirect", "collision"):
            with self.subTest(state=state), tempfile.TemporaryDirectory() as owned:
                home = Path(owned).resolve()
                expected = (len(original), hashlib.sha256(original).hexdigest())
                data = {"source": "fixture.tar.gz", "source_url": "https://example.invalid/fixture.tar.gz"}
                destination = home / "source" / expected[1] / data["source"]
                received = {
                    "exact": original,
                    "short": original[:-1],
                    "extra": original + b"x",
                    "wrong": b"x" + original[1:],
                    "redirect": original,
                    "collision": original,
                }[state]

                class Response(io.BytesIO):
                    status = 200
                    url = data["source_url"] if state != "redirect" else "https://example.invalid/other"

                @contextmanager
                def owned_lock(directory, *, timeout):
                    self.assertEqual(timeout, 180)
                    directory.mkdir(parents=True)
                    yield

                real_link = os.link
                foreign = b"existing independent destination"

                def publish(source, target, *, follow_symlinks, _state=state, _foreign=foreign, _link=real_link):
                    if _state == "collision":
                        with Path(target).open("xb") as existing:
                            existing.write(_foreign)
                    return _link(source, target, follow_symlinks=follow_symlinks)

                with (
                    patch.object(build, "recipe", return_value=data),
                    patch.object(build.qualified, "PUBLISHER", expected),
                    patch.object(crawl4ai_tool, "installation_lock", side_effect=owned_lock),
                    patch.object(worker.urllib.request, "build_opener") as network,
                    patch.object(
                        build,
                        "_download_source",
                        side_effect=lambda sink, url, pin, _worker=worker: _worker.transfer(url, pin, sink),
                    ),
                    patch.object(build.os, "link", side_effect=publish) as link,
                ):
                    transport = network.return_value
                    transport.open.return_value = Response(received)
                    if state == "exact":
                        self.assertEqual(build._admit_source(home, destination, data), destination)
                        self.assertEqual(destination.read_bytes(), original)
                        self.assertEqual(destination.stat().st_nlink, 1)
                        link.assert_called_once()
                    elif state == "collision":
                        with self.assertRaises(FileExistsError):
                            build._admit_source(home, destination, data)
                        self.assertEqual(destination.read_bytes(), foreign)
                        link.assert_called_once()
                    else:
                        with self.assertRaises(ValueError):
                            build._admit_source(home, destination, data)
                        self.assertFalse(destination.exists())
                        link.assert_not_called()
                    network.assert_called_once()
                    self.assertIsInstance(network.call_args.args[0], worker.urllib.request.ProxyHandler)
                    self.assertEqual(network.call_args.args[0].proxies, {})
                    self.assertIsInstance(network.call_args.args[1], worker.RejectRedirects)
                    transport.open.assert_called_once()
                    request = transport.open.call_args.args[0]
                    self.assertEqual(request.full_url, data["source_url"])
                    self.assertEqual(transport.open.call_args.kwargs, {"timeout": 60})
                    self.assertEqual(list(destination.parent.glob("*.part")), [])

    def test_redirect_handler_closes_response_before_refusing(self):
        handler = worker.RejectRedirects()
        for code in (301, 302, 303, 307, 308):
            for headers in ({}, {"Location": "file:///refused"}, {"Location": "https://example.invalid/other"}):
                with self.subTest(code=code, headers=headers):
                    response = Mock()
                    with self.assertRaisesRegex(ValueError, "source redirect refused"):
                        getattr(handler, f"http_error_{code}")(None, response, code, "redirect", headers)
                    response.close.assert_called_once_with()

    def test_nonredirect_error_response_closes_and_proxy_disabled(self):
        self.assertEqual((worker.SOURCE_URL, worker.SOURCE_PIN), (build._SOURCE_URL, build._SOURCE_PIN))
        response = io.BytesIO(b"private synthetic error")
        error = urllib.error.HTTPError("https://example.invalid/", 404, "error", {}, response)
        with (
            patch.object(worker.urllib.request, "build_opener") as network,
            patch.object(error, "close", wraps=error.close) as close,
        ):
            network.return_value.open.side_effect = error
            sink = io.BytesIO()
            with self.assertRaisesRegex(ValueError, "source HTTP response refused"):
                worker.transfer("https://example.invalid/", (0, "0" * 64), sink)
            close.assert_called_once_with()
            self.assertTrue(response.closed)
            self.assertEqual(sink.getvalue(), b"")
            self.assertEqual(network.call_args.args[0].proxies, {})
            network.return_value.open.assert_called_once()

    def test_exact_worker_source_body_before_child_creation(self):
        actual = build._source_worker_text().encode("ascii")
        self.assertEqual((len(actual), hashlib.sha256(actual).hexdigest()), build._SOURCE_WORKER_PIN)
        self.assertEqual(Path(worker.__file__).resolve(), build._SOURCE_WORKER_FILE)
        self.assertEqual((worker.SOURCE_URL, worker.SOURCE_PIN), (build._SOURCE_URL, build._SOURCE_PIN))
        stage = Mock(name="exclusive_stage")
        with (
            patch.object(build, "_source_platform", return_value="windows"),
            patch.object(build.subprocess, "Popen") as start,
        ):
            for changed in (actual[:-1], actual + b"x", b"x" + actual[1:], bytearray(actual)):
                with (
                    self.subTest(kind=type(changed).__name__, extent=len(changed)),
                    patch.object(build.qualified, "stable_exact", return_value=changed) as held,
                    self.assertRaisesRegex(ValueError, "worker body differs"),
                ):
                    build._download_source(stage, build._SOURCE_URL, build._SOURCE_PIN)
                held.assert_called_once_with(build._SOURCE_WORKER_FILE, build._SOURCE_WORKER_PIN)
            with (
                patch.object(build.qualified, "stable_exact", side_effect=OSError("synthetic read refusal")) as held,
                self.assertRaises(OSError),
            ):
                build._download_source(stage, build._SOURCE_URL, build._SOURCE_PIN)
            held.assert_called_once_with(build._SOURCE_WORKER_FILE, build._SOURCE_WORKER_PIN)
            start.assert_not_called()

    def test_windows_direct_worker_natural_timeout_and_unknown_retirement(self):
        with tempfile.TemporaryDirectory() as owned:
            stage = Mock(name="exclusive_stage")
            stage.name = str(Path(owned).resolve() / "source-private.part")
            for condition in (
                "exact",
                "nonzero",
                "late_zero",
                "timeout",
                "unknown",
                "close_unknown",
                "creation_unknown",
            ):
                with self.subTest(condition=condition):
                    proc = Mock()
                    rc = 78 if condition == "nonzero" else 0
                    proc.returncode = rc
                    proc.wait.return_value = rc
                    proc.poll.return_value = None
                    if condition in ("timeout", "unknown"):
                        proc.wait.side_effect = [
                            subprocess.TimeoutExpired("source worker", 60),
                            subprocess.TimeoutExpired("source worker", 5) if condition == "unknown" else -1,
                        ]
                        proc.returncode = -1
                    moments = [100.0, 101.0, 161.0 if condition == "late_zero" else 102.0]
                    with (
                        patch.object(build, "_source_platform", return_value="windows"),
                        patch.object(build.subprocess, "Popen", return_value=proc) as start,
                        patch.object(build.time, "monotonic", side_effect=moments),
                        patch.object(build, "_close_source_process") as close,
                    ):
                        if condition == "creation_unknown":
                            start.side_effect = OSError("synthetic start unknown")
                        if condition == "close_unknown":
                            close.side_effect = OSError("synthetic close unknown")
                        if condition == "exact":
                            build._download_source(stage, build._SOURCE_URL, build._SOURCE_PIN)
                        else:
                            error_type = {
                                "nonzero": ValueError,
                                "late_zero": TimeoutError,
                                "timeout": TimeoutError,
                                "unknown": build._SourceRetirementUnknown,
                                "close_unknown": build._SourceRetirementUnknown,
                                "creation_unknown": build._SourceRetirementUnknown,
                            }[condition]
                            with self.assertRaises(error_type):
                                build._download_source(stage, build._SOURCE_URL, build._SOURCE_PIN)
                        start.assert_called_once()
                        self.assertEqual(
                            start.call_args.args[0][1:], ["-I", "-B", "-S", "-c", build._source_worker_text()]
                        )
                        self.assertIs(start.call_args.kwargs["stdout"], stage)
                        self.assertEqual(start.call_args.kwargs["stdin"], subprocess.DEVNULL)
                        self.assertEqual(start.call_args.kwargs["stderr"], subprocess.DEVNULL)
                        self.assertTrue(start.call_args.kwargs["close_fds"])
                        self.assertEqual(start.call_args.kwargs["cwd"], Path(stage.name).parent)
                        self.assertLessEqual(set(start.call_args.kwargs["env"]), {"SystemRoot"})
                        if condition in ("timeout", "unknown"):
                            proc.kill.assert_called_once_with()
                            self.assertEqual(proc.wait.call_args_list[-1].kwargs, {"timeout": 5.0})
                        else:
                            proc.kill.assert_not_called()
                        if condition in ("unknown", "creation_unknown"):
                            close.assert_not_called()
                        else:
                            close.assert_called_once_with(proc)

    def test_linux_worker_direct_pidfd_terminal_and_timeout(self):
        for condition in (
            "exact",
            "nonzero",
            "late_zero",
            "timeout",
            "exit_race",
            "unknown",
            "close_unknown",
            "open_unknown",
            "reap_unknown",
        ):
            with self.subTest(condition=condition):
                proc = Mock()
                proc.pid = 1234
                proc.returncode = None
                status = 78 if condition == "nonzero" else 0
                terminals = [status]
                if condition in ("timeout", "unknown", "exit_race"):
                    status = 0 if condition == "exit_race" else -9
                    terminals = [None, None if condition == "unknown" else status]

                def reap(*, timeout, _proc=proc, _status=status, _condition=condition):
                    self.assertEqual(timeout, 0)
                    _proc.returncode = _status
                    return _status + 1 if _condition == "reap_unknown" else _status

                proc.wait.side_effect = reap
                with (
                    patch.object(build.os, "pidfd_open", return_value=7, create=True) as opened,
                    patch.object(build, "_linux_source_terminal", side_effect=terminals) as terminal,
                    patch.object(build, "_linux_source_status", return_value=None) as still_live,
                    patch.object(build.signal, "SIGKILL", 9, create=True),
                    patch.object(build.signal, "pidfd_send_signal", create=True) as signaled,
                    patch.object(build.os, "close") as closed,
                    patch.object(build.time, "monotonic", return_value=161.0 if condition == "late_zero" else 101.0),
                ):
                    if condition == "close_unknown":
                        closed.side_effect = OSError("synthetic close unknown")
                    if condition == "open_unknown":
                        opened.side_effect = OSError("synthetic open unknown")
                    if condition == "exit_race":
                        signaled.side_effect = ProcessLookupError("synthetic exit race")
                    if condition == "exact":
                        build._retire_linux_source(proc, 160.0)
                    else:
                        error = {
                            "nonzero": ValueError,
                            "late_zero": TimeoutError,
                            "timeout": TimeoutError,
                            "exit_race": TimeoutError,
                            "unknown": build._SourceRetirementUnknown,
                            "close_unknown": build._SourceRetirementUnknown,
                            "open_unknown": build._SourceRetirementUnknown,
                            "reap_unknown": build._SourceRetirementUnknown,
                        }[condition]
                        with self.assertRaises(error):
                            build._retire_linux_source(proc, 160.0)
                    opened.assert_called_once_with(1234, 0)
                    if condition == "open_unknown":
                        terminal.assert_not_called()
                        closed.assert_not_called()
                    else:
                        self.assertEqual(terminal.call_args_list[0].args, (1234, 7, 160.0))
                        closed.assert_called_once_with(7)
                    if condition in ("timeout", "unknown", "exit_race"):
                        still_live.assert_called_once_with(1234, 7)
                        signaled.assert_called_once_with(7, 9, None, 0)
                        self.assertEqual(terminal.call_args_list[1].args, (1234, 7, 106.0))
                    else:
                        still_live.assert_not_called()
                        signaled.assert_not_called()
                    if condition in ("unknown", "open_unknown"):
                        proc.wait.assert_not_called()
                    else:
                        proc.wait.assert_called_once_with(timeout=0)
                    proc.poll.assert_not_called()
                    proc.kill.assert_not_called()

    def test_linux_pidfd_waitid_status_and_poll_are_direct(self):
        with (
            patch.object(build.os, "P_PIDFD", 3, create=True),
            patch.object(build.os, "WEXITED", 4, create=True),
            patch.object(build.os, "WNOHANG", 1, create=True),
            patch.object(build.os, "WNOWAIT", 16, create=True),
            patch.object(build.os, "CLD_EXITED", 1, create=True),
            patch.object(build.os, "CLD_KILLED", 2, create=True),
            patch.object(build.os, "CLD_DUMPED", 3, create=True),
            patch.object(build.os, "waitid", create=True) as joined,
        ):
            for row, expected in (
                (None, None),
                (SimpleNamespace(si_pid=1234, si_code=1, si_status=0), 0),
                (SimpleNamespace(si_pid=1234, si_code=1, si_status=78), 78),
                (SimpleNamespace(si_pid=1234, si_code=2, si_status=9), -9),
                (SimpleNamespace(si_pid=1234, si_code=3, si_status=11), -11),
            ):
                joined.return_value = row
                self.assertEqual(build._linux_source_status(1234, 7), expected)
                joined.assert_called_with(3, 7, 21)
            for row in (
                SimpleNamespace(si_pid=1235, si_code=1, si_status=0),
                SimpleNamespace(si_pid=True, si_code=1, si_status=0),
                SimpleNamespace(si_pid=1234, si_code=True, si_status=0),
                SimpleNamespace(si_pid=1234, si_code=1, si_status=True),
                SimpleNamespace(si_pid=1234, si_code=1, si_status=256),
                SimpleNamespace(si_pid=1234, si_code=2, si_status=0),
                SimpleNamespace(si_pid=1234, si_code=4, si_status=1),
            ):
                joined.return_value = row
                with self.assertRaises(build._SourceRetirementUnknown):
                    build._linux_source_status(1234, 7)
            joined.side_effect = ChildProcessError("synthetic nonchild")
            with self.assertRaises(ChildProcessError):
                build._linux_source_status(1234, 7)
        with (
            patch.object(build.select, "POLLIN", 1, create=True),
            patch.object(build.select, "poll", create=True) as watcher,
            patch.object(build, "_linux_source_status") as observed,
            patch.object(build.time, "monotonic", return_value=100.0) as clock,
        ):
            observed.side_effect = [None, 0]
            watcher.return_value.poll.return_value = [(7, 1)]
            self.assertEqual(build._linux_source_terminal(1234, 7, 101.0), 0)
            watcher.return_value.register.assert_called_once_with(7, 1)
            watcher.return_value.poll.assert_called_once_with(1000)
            for malformed in ([(8, 1)], [(7, 16)], [(7, True)], [(7, 1), (7, 1)]):
                observed.side_effect = [None]
                watcher.return_value.poll.return_value = malformed
                with self.assertRaises(build._SourceRetirementUnknown):
                    build._linux_source_terminal(1234, 7, 101.0)
            observed.side_effect = [None, None]
            watcher.return_value.poll.return_value = [(7, 1)]
            with self.assertRaises(build._SourceRetirementUnknown):
                build._linux_source_terminal(1234, 7, 101.0)
            observed.side_effect = [None]
            watcher.return_value.poll.return_value = []
            with self.assertRaises(build._SourceRetirementUnknown):
                build._linux_source_terminal(1234, 7, 101.0)
            observed.side_effect = [None]
            clock.side_effect = [100.0, 101.0]
            self.assertIsNone(build._linux_source_terminal(1234, 7, 101.0))

    def test_linux_platform_requires_exclusive_direct_owner(self):
        with ExitStack() as stack:
            stack.enter_context(patch.object(build.os, "name", "posix"))
            stack.enter_context(patch.object(build.sys, "platform", "linux"))
            stack.enter_context(patch.object(build.os, "pidfd_open", create=True))
            stack.enter_context(patch.object(build.os, "P_PIDFD", 3, create=True))
            stack.enter_context(patch.object(build.os, "waitid", create=True))
            stack.enter_context(patch.object(build.os, "WEXITED", 4, create=True))
            stack.enter_context(patch.object(build.os, "WNOHANG", 1, create=True))
            stack.enter_context(patch.object(build.os, "WNOWAIT", 16, create=True))
            stack.enter_context(patch.object(build.os, "CLD_EXITED", 1, create=True))
            stack.enter_context(patch.object(build.os, "CLD_KILLED", 2, create=True))
            stack.enter_context(patch.object(build.os, "CLD_DUMPED", 3, create=True))
            stack.enter_context(patch.object(build.signal, "SIGCHLD", 17, create=True))
            stack.enter_context(patch.object(build.signal, "SIGKILL", 9, create=True))
            stack.enter_context(patch.object(build.signal, "pidfd_send_signal", create=True))
            stack.enter_context(patch.object(build.select, "poll", create=True))
            stack.enter_context(patch.object(build.select, "POLLIN", 1, create=True))
            threads = stack.enter_context(patch.object(build.threading, "active_count", return_value=1))
            stack.enter_context(patch.object(build.os, "getpid", return_value=1234))
            tasks = stack.enter_context(patch.object(build.os, "listdir", return_value=["1234"]))
            disposition = stack.enter_context(
                patch.object(build.signal, "getsignal", return_value=build.signal.SIG_DFL)
            )
            self.assertEqual(build._source_platform(), "linux")
            for target, bad, good in (
                (threads, 2, 1),
                (tasks, ["1234", "1235"], ["1234"]),
                (tasks, ["1235"], ["1234"]),
                (disposition, build.signal.SIG_IGN, build.signal.SIG_DFL),
            ):
                target.return_value = bad
                with self.assertRaisesRegex(ValueError, "direct child ownership"):
                    build._source_platform()
                target.return_value = good
            with (
                patch.object(build.sys, "platform", "darwin"),
                self.assertRaisesRegex(ValueError, "platform unqualified"),
            ):
                build._source_platform()
            tasks.assert_called_with("/proc/self/task")
            disposition.assert_called_with(17)

    def test_unknown_retirement_retains_unadmitted_part_and_blocks_successor(self):
        with tempfile.TemporaryDirectory() as owned:
            home = Path(owned).resolve()
            data = {"source": "fixture.tar.gz", "source_url": "https://example.invalid/fixture.tar.gz"}
            expected = (7, "0" * 64)
            destination = home / "source" / expected[1] / data["source"]

            @contextmanager
            def owned_lock(directory, *, timeout):
                self.assertEqual(timeout, 180)
                directory.mkdir(parents=True, exist_ok=True)
                yield

            with (
                patch.object(build, "recipe", return_value=data),
                patch.object(build.qualified, "PUBLISHER", expected),
                patch.object(crawl4ai_tool, "installation_lock", side_effect=owned_lock),
                patch.object(
                    build, "_download_source", side_effect=build._SourceRetirementUnknown("synthetic")
                ) as source,
                patch.object(build.os, "link") as link,
            ):
                for _ in range(2):
                    with self.assertRaises(build._SourceRetirementUnknown):
                        build._admit_source(home, destination, data)
                source.assert_called_once()
                link.assert_not_called()
                self.assertFalse(destination.exists())
                self.assertEqual(len(list(destination.parent.glob("source-*.part"))), 1)

    def test_cached_exact_wheel_does_not_build_or_acquire(self):
        with tempfile.TemporaryDirectory() as owned:
            home = Path(owned).resolve()
            wheel = self.wheel(home)
            wheel.parent.mkdir()
            wheel.write_bytes(b"fixture")
            with (
                patch.object(build, "recipe", return_value={}),
                patch.object(build, "identity", return_value="a" * 64),
                patch.object(build.qualified, "stable_exact") as held,
                patch.object(build, "source_archive") as source,
                patch.object(build, "build_wheel") as candidate,
            ):
                self.assertEqual(build.ensure_wheel(home), wheel)
            held.assert_called_once_with(wheel, build.qualified.WHEEL)
            source.assert_not_called()
            candidate.assert_not_called()

    def test_cache_missing_default_refuses_before_side_effect(self):
        with tempfile.TemporaryDirectory() as owned:
            home = Path(owned).resolve()
            with (
                patch.object(build, "recipe", return_value={}),
                patch.object(build, "identity", return_value="a" * 64),
                patch.object(build, "source_archive") as source,
                patch.object(build, "build_wheel") as candidate,
                patch.object(crawl4ai_tool, "installation_lock") as lock,
                self.assertRaisesRegex(ValueError, "Missing exact"),
            ):
                build.ensure_wheel(home)
            source.assert_not_called()
            candidate.assert_not_called()
            lock.assert_not_called()
            self.assertEqual(list(home.iterdir()), [])

    def test_explicit_build_requires_source_before_lock_and_checks_output(self):
        for unexpected in (False, True):
            with self.subTest(unexpected=unexpected), tempfile.TemporaryDirectory() as owned:
                home = Path(owned).resolve()
                wheel = self.wheel(home)
                events = []

                @contextmanager
                def owned_lock(directory, *, _events=events, _wheel=wheel):
                    _events.append("lock")
                    self.assertEqual(directory, _wheel.parent)
                    directory.mkdir()
                    yield

                def source(_home, *, _expected=home, _events=events):
                    self.assertEqual(_home, _expected)
                    _events.append("source")
                    return _expected / "fixture.tar.gz"

                def candidate(_home, output, data, *, foreign=unexpected, _expected=home, _wheel=wheel, _events=events):
                    self.assertEqual((_home, output, data), (_expected, _wheel.parent, {}))
                    _events.append("build")
                    return _expected / "foreign.whl" if foreign else _wheel

                with (
                    patch.object(build, "recipe", return_value={}),
                    patch.object(build, "identity", return_value="a" * 64),
                    patch.object(build, "source_archive", side_effect=source),
                    patch.object(crawl4ai_tool, "installation_lock", side_effect=owned_lock),
                    patch.object(build, "build_wheel", side_effect=candidate),
                    patch.object(build.qualified, "stable_exact") as held,
                ):
                    if unexpected:
                        with self.assertRaisesRegex(ValueError, "output path changed"):
                            build.ensure_wheel(home, allow_build=True)
                        held.assert_not_called()
                    else:
                        self.assertEqual(build.ensure_wheel(home, allow_build=True), wheel)
                        held.assert_called_once_with(wheel, build.qualified.WHEEL)
                self.assertEqual(events, ["source", "lock", "build"])

    def test_missing_source_explicit_build_refuses_before_lock(self):
        with tempfile.TemporaryDirectory() as owned:
            home = Path(owned).resolve()
            with (
                patch.object(build, "recipe", return_value={}),
                patch.object(build, "identity", return_value="a" * 64),
                patch.object(build, "source_archive", side_effect=ValueError("not admitted")),
                patch.object(crawl4ai_tool, "installation_lock") as lock,
                patch.object(build, "build_wheel") as candidate,
                self.assertRaisesRegex(ValueError, "not admitted"),
            ):
                build.ensure_wheel(home, allow_build=True)
            lock.assert_not_called()
            candidate.assert_not_called()
            self.assertEqual(list(home.iterdir()), [])

    def test_cache_file_in_place_of_directory_is_refused(self):
        with tempfile.TemporaryDirectory() as owned:
            home = Path(owned).resolve()
            self.wheel(home).parent.write_bytes(b"not a directory")
            with (
                patch.object(build, "recipe", return_value={}),
                patch.object(build, "identity", return_value="a" * 64),
                patch.object(build.qualified, "stable_exact") as held,
                self.assertRaisesRegex(ValueError, "redirected"),
            ):
                build.ensure_wheel(home, allow_build=True)
            held.assert_not_called()

    def test_non_boolean_admission_flags_refused(self):
        with self.assertRaisesRegex(ValueError, "source admission flag"):
            build.source_archive(allow_download=1)
        with self.assertRaisesRegex(ValueError, "build flag"):
            build.ensure_wheel(Path.cwd(), allow_build=1)

    def test_runtime_hashes_use_exact_repaired_member_bytes(self):
        with tempfile.TemporaryDirectory() as owned:
            home = Path(owned).resolve()
            archive = home / "fixture.tar.gz"
            opener = home / "opener.py"
            opener.write_bytes(b"fixture opener\n")
            memory = io.BytesIO()
            with tarfile.open(fileobj=memory, mode="w:gz") as writer:
                for name, body in (
                    ("async_crawler_strategy.py", b"fixture strategy"),
                    ("__version__.py", b"fixture version"),
                ):
                    info = tarfile.TarInfo("crawl4ai-0.9.7/crawl4ai/" + name)
                    info.size = len(body)
                    writer.addfile(info, io.BytesIO(body))
            with (
                patch.object(build, "recipe", return_value={"version": "fixture version"}),
                patch.object(build, "source_archive", return_value=archive),
                patch.object(build.qualified, "stable_exact", return_value=memory.getvalue()) as held,
                patch.object(build.qualified, "patched_strategy", return_value="repaired strategy"),
                patch.object(build.qualified, "patched_version", return_value="repaired version"),
                patch.object(build, "OPENER", opener),
            ):
                actual = build.runtime_hashes(home)
            held.assert_called_once_with(archive, build.qualified.PUBLISHER)
            self.assertEqual(
                actual,
                {
                    "crawl4ai/async_crawler_strategy.py": hashlib.sha256(b"repaired strategy").hexdigest(),
                    "crawl4ai/__version__.py": hashlib.sha256(b"repaired version").hexdigest(),
                    "crawl4ai/flitzzip_download.py": hashlib.sha256(b"fixture opener\n").hexdigest(),
                },
            )

    def test_identity_binds_complete_original_recipe_and_repair_roles(self):
        observed = []

        def text_identity(path):
            observed.append(path)
            return hashlib.sha256(str(path).encode()).hexdigest()

        with (
            patch.object(build, "recipe", return_value={"source": "crawl4ai-0.9.7.tar.gz"}),
            patch.object(crawl4ai_tool, "text_identity", side_effect=text_identity),
        ):
            digest = build.identity()
        self.assertRegex(digest, r"^[0-9a-f]{64}$")
        self.assertEqual(
            observed,
            [
                build.SOURCE_ROOT / "build.json",
                build.SOURCE_ROOT / "crawl4ai-0.9.7.tar.gz.sha256",
                build.SOURCE_ROOT / "crawl4ai-wheel.sha256",
                build.ROOT / "docs/licenses/Crawl4AI-0.9.7.txt",
                build.ROOT / "tools/crawl4ai_097_qualification.py",
                build.ROOT / "tools/crawl4ai_097_source_build.py",
                build.OPENER,
                build.BUILD_LOCK,
            ],
        )


if __name__ == "__main__":
    unittest.main()
