"""Exact prospective Crawl4AI 0.9.7 cache/build adapter.

The separately qualified publisher archive and double-built portable wheel are
the only admitted bodies. Explicit cache admission may request the single pinned
publisher asset; ordinary runtime and lock checks never acquire or build it.
The historical 0.9.5 source builder remains independent.
"""

from __future__ import annotations

import hashlib
import io
import math
import os
import select
import signal
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import venv
from contextlib import suppress
from pathlib import Path

from tools import crawl4ai_097_qualification as qualified
from tools import python_wheel as packaging

ROOT = Path(__file__).resolve().parent.parent
SOURCE_ROOT = qualified.SOURCE_ROOT
OPENER = qualified.OPENER
BUILD_LOCK = packaging.BUILD_LOCK


def recipe() -> dict:
    """Purpose: Admit the exact qualified source recipe and both body pins."""
    return qualified.recipe()


def _ordinary_directory(path: Path) -> bool:
    return (
        path.is_absolute()
        and path.is_dir()
        and not path.is_symlink()
        and not path.is_junction()
        and path.resolve(strict=True) == path
    )


# Only the fixed, separately reviewed original source worker runs in a child.
# It imports only the standard library, has no project imports or cache path,
# and writes the pinned body to the already exclusive inherited stdout file.
_SOURCE_URL = (
    "https://files.pythonhosted.org/packages/85/1f/"
    "4aab8f72eca4f715599a29e8577c2b184a5da41dc5c9878930dcda1c8094/crawl4ai-0.9.7.tar.gz"
)
_SOURCE_PIN = (623274, "ed392f4e3295b9f966d1b1e64a6d71b576c40fa2efd25d535c71ef417347714d")
_SOURCE_WORKER = """import hashlib
import sys
import urllib.error
import urllib.request

SOURCE_URL = (
    "https://files.pythonhosted.org/packages/85/1f/"
    "4aab8f72eca4f715599a29e8577c2b184a5da41dc5c9878930dcda1c8094/crawl4ai-0.9.7.tar.gz"
)
SOURCE_PIN = (623274, "ed392f4e3295b9f966d1b1e64a6d71b576c40fa2efd25d535c71ef417347714d")


class RejectRedirects(urllib.request.HTTPRedirectHandler):
    def http_error_302(self, req, fp, code, msg, headers):
        # Never inspect Location or dispatch a successor, even for malformed headers.
        fp.close()
        raise ValueError("Crawl4AI source redirect refused")

    http_error_301 = http_error_303 = http_error_307 = http_error_308 = http_error_302


def transfer(url, expected, sink):
    request = urllib.request.Request(url, headers={"Accept": "application/octet-stream"})
    transport = urllib.request.build_opener(urllib.request.ProxyHandler({}), RejectRedirects())
    try:
        response = transport.open(request, timeout=60)
    except urllib.error.HTTPError as error:
        # Nonredirect error responses are still owned streams.
        error.close()
        raise ValueError("Crawl4AI source HTTP response refused") from None
    with response:
        if response.status != 200 or response.url != url:
            raise ValueError("Crawl4AI source response differs from the pinned endpoint")
        remaining = expected[0]
        digest = hashlib.sha256()
        while chunk := response.read1(min(65536, remaining + 1)):
            remaining -= len(chunk)
            if remaining < 0:
                raise ValueError("Crawl4AI source download exceeds pinned length")
            digest.update(chunk)
            if sink.write(chunk) != len(chunk):
                raise ValueError("Crawl4AI source write incomplete")
        if remaining != 0 or digest.hexdigest() != expected[1]:
            raise ValueError("Crawl4AI source download differs from pinned extent or digest")
    sink.flush()


if __name__ == "__main__":
    try:
        if len(sys.argv) != 1:
            raise ValueError("Unexpected source worker arguments")
        transfer(SOURCE_URL, SOURCE_PIN, sys.stdout.buffer)
    except BaseException:
        # The parent admits only natural zero; never emit server/exception details.
        raise SystemExit(78) from None
"""


class _SourceRetirementUnknown(ValueError):
    """The exclusive stage cannot be declared retired or removed."""


def _close_source_process(process):
    # CPython Windows Popen retains its original process handle after wait().
    # Retire that known owner; a failed/unknown close cannot admit the stage.
    if os.name == "nt":
        process._handle.Close()
        if process._handle.closed is not True:
            raise _SourceRetirementUnknown("Crawl4AI source process handle close unknown")


def _source_platform():
    if os.name == "nt":
        return "windows"
    if (
        sys.platform != "linux"
        or os.name != "posix"
        or not all(
            hasattr(os, name)
            for name in (
                "pidfd_open",
                "P_PIDFD",
                "waitid",
                "WEXITED",
                "WNOHANG",
                "WNOWAIT",
                "CLD_EXITED",
                "CLD_KILLED",
                "CLD_DUMPED",
            )
        )
        or not all(hasattr(signal, name) for name in ("SIGCHLD", "SIGKILL", "pidfd_send_signal"))
        or not hasattr(select, "poll")
        or not hasattr(select, "POLLIN")
    ):
        raise ValueError("Crawl4AI source worker platform unqualified")
    # The source CLI owns its direct child. No other Python or native thread,
    # custom/ignored SIGCHLD disposition, or unsupported numeric-PID fallback.
    # Actual parenthood is additionally required by held P_PIDFD/WNOWAIT below;
    # if kernel auto-reaping or a nonchild fd makes that impossible, HOLD.
    if (
        threading.current_thread() is not threading.main_thread()
        or threading.active_count() != 1
        or os.listdir("/proc/self/task") != [str(os.getpid())]
        or signal.getsignal(signal.SIGCHLD) is not signal.SIG_DFL
    ):
        raise ValueError("Crawl4AI source worker direct child ownership unqualified")
    return "linux"


def _linux_source_status(pid, fd):
    # WNOWAIT proves this held pidfd is the caller's own waitable child without
    # consuming its exit status. None means a child exists but is not terminal.
    status = os.waitid(os.P_PIDFD, fd, os.WEXITED | os.WNOHANG | os.WNOWAIT)
    if status is None:
        return None
    if (
        type(status.si_pid) is not int
        or status.si_pid != pid
        or type(status.si_code) is not int
        or type(status.si_status) is not int
    ):
        raise _SourceRetirementUnknown("Crawl4AI source child identity unknown")
    if status.si_code == os.CLD_EXITED and 0 <= status.si_status <= 255:
        return status.si_status
    if status.si_code in (os.CLD_KILLED, os.CLD_DUMPED) and 1 <= status.si_status <= 64:
        return -status.si_status
    raise _SourceRetirementUnknown("Crawl4AI source child status unknown")


def _linux_source_terminal(pid, fd, deadline):
    status = _linux_source_status(pid, fd)
    if status is not None:
        return status
    remaining = deadline - time.monotonic()
    if remaining <= 0:
        return None
    watcher = select.poll()
    watcher.register(fd, select.POLLIN)
    events = watcher.poll(max(1, math.ceil(remaining * 1000)))
    if not events:
        if time.monotonic() < deadline:
            raise _SourceRetirementUnknown("Crawl4AI source pidfd wait time unknown")
        return None
    if (
        type(events) is not list
        or len(events) != 1
        or type(events[0]) is not tuple
        or len(events[0]) != 2
        or type(events[0][0]) is not int
        or type(events[0][1]) is not int
        or events[0] != (fd, select.POLLIN)
    ):
        raise _SourceRetirementUnknown("Crawl4AI source pidfd terminal unknown")
    status = _linux_source_status(pid, fd)
    if status is None:
        raise _SourceRetirementUnknown("Crawl4AI source child terminal unknown")
    return status


def _retire_linux_source(process, deadline):
    fd = None
    timed_out = False
    try:
        pid = process.pid
        if type(pid) is not int or pid <= 0 or process.returncode is not None:
            raise _SourceRetirementUnknown("Crawl4AI source child identity unknown")
        # No process wait/poll before acquiring the original pidfd and proving
        # direct parenthood. Linux delivery uses this fd, never the numeric PID.
        acquired = os.pidfd_open(pid, 0)
        if type(acquired) is not int or acquired < 0:
            raise _SourceRetirementUnknown("Crawl4AI source pidfd ownership unknown")
        fd = acquired
        terminal = _linux_source_terminal(pid, fd, deadline)
        timed_out = terminal is None or time.monotonic() > deadline
        if terminal is None:
            # One exact direct status repeat before an optional held-fd signal.
            terminal = _linux_source_status(pid, fd)
            if terminal is None:
                # Exit race is not accepted without held terminal proof.
                with suppress(ProcessLookupError):
                    signal.pidfd_send_signal(fd, signal.SIGKILL, None, 0)
                terminal = _linux_source_terminal(pid, fd, time.monotonic() + 5.0)
        if terminal is None:
            raise _SourceRetirementUnknown("Crawl4AI source child retirement unknown")
        # Only after WNOWAIT terminal proof, consume the original direct child.
        code = process.wait(timeout=0)
        if type(code) is not int or code != terminal or process.returncode != code:
            raise _SourceRetirementUnknown("Crawl4AI source child reap unknown")
    except BaseException:
        raise _SourceRetirementUnknown("Crawl4AI source process retirement unknown") from None
    finally:
        if fd is not None:
            try:
                os.close(fd)
            except BaseException:
                raise _SourceRetirementUnknown("Crawl4AI source pidfd close unknown") from None
    if timed_out or time.monotonic() > deadline:
        raise TimeoutError("Crawl4AI source worker deadline")
    if code != 0:
        raise ValueError("Crawl4AI source worker refused")


def _download_source(stage, url, expected):
    if (url, expected) != (_SOURCE_URL, _SOURCE_PIN):
        raise ValueError("Crawl4AI source worker pins changed")
    if sys.implementation.name != "cpython" or sys.version_info[:2] not in ((3, 13), (3, 14)):
        raise ValueError("Crawl4AI source worker interpreter unqualified")
    platform = _source_platform()
    python = Path(sys.executable).resolve(strict=True)
    env = {}
    if os.name == "nt":
        # Required by Windows process creation; no ambient proxy, Python,
        # certificate-override or authentication environment is inherited.
        env["SystemRoot"] = os.environ["SYSTEMROOT"]
    deadline = time.monotonic() + 60.0
    try:
        process = subprocess.Popen(
            [str(python), "-I", "-B", "-S", "-c", _SOURCE_WORKER],
            stdin=subprocess.DEVNULL,
            stdout=stage,
            stderr=subprocess.DEVNULL,
            close_fds=True,
            cwd=Path(stage.name).parent,
            env=env,
        )
    except BaseException:
        raise _SourceRetirementUnknown("Crawl4AI source process creation unknown") from None
    if platform == "linux":
        _retire_linux_source(process, deadline)
        return
    # The other admitted platform is Windows: Popen.kill() uses its original
    # process handle, not a Linux numeric PID.
    timed_out = False
    try:
        remaining = deadline - time.monotonic()
        try:
            if remaining <= 0:
                raise subprocess.TimeoutExpired("source worker", 60)
            code = process.wait(timeout=remaining)
        except subprocess.TimeoutExpired:
            timed_out = True
            if process.poll() is None:
                # One direct original child only, never a process-group signal.
                process.kill()
            code = process.wait(timeout=5.0)
        if type(code) is not int or process.returncode != code:
            raise _SourceRetirementUnknown("Crawl4AI source process retirement unknown")
        _close_source_process(process)
    except BaseException:
        raise _SourceRetirementUnknown("Crawl4AI source process retirement unknown") from None
    if timed_out or time.monotonic() > deadline:
        raise TimeoutError("Crawl4AI source worker deadline")
    if code != 0:
        raise ValueError("Crawl4AI source worker refused")


def _source_cache(home: Path, data: dict) -> Path:
    return home / "source" / qualified.PUBLISHER[1] / data["source"]


def _check_source_dirs(home: Path, destination: Path) -> bool:
    return all(_ordinary_directory(path) for path in (home, destination.parent.parent, destination.parent))


def source_archive(home: Path | None = None, *, allow_download: bool = False) -> Path:
    """Admit an exact cache body; only explicit intent may obtain the pinned asset."""
    from tools.crawl4ai_tool import cache_home

    if type(allow_download) is not bool:
        raise ValueError("Invalid Crawl4AI source admission flag")
    data = recipe()
    home = cache_home(str(home) if home is not None else None)
    destination = _source_cache(home, data)
    if _check_source_dirs(home, destination) and destination.exists():
        qualified.stable_exact(destination, qualified.PUBLISHER)
        return destination
    if destination.is_symlink() or destination.is_junction():
        raise ValueError("Crawl4AI 0.9.7 source cache is redirected")
    if not allow_download:
        raise ValueError("Missing or redirected exact Crawl4AI 0.9.7 source cache; separate admission required")
    return _admit_source(home, destination, data)


def _admit_source(home: Path, destination: Path, data: dict) -> Path:
    """Explicit one pinned public source request; no redirect, fallback, or external cache write."""
    from tools.crawl4ai_tool import installation_lock

    if data != recipe() or destination != _source_cache(home, data):
        raise ValueError("Crawl4AI 0.9.7 source admission recipe changed")
    for path in (home, destination.parent.parent, destination.parent):
        if path.is_symlink() or path.is_junction() or (path.exists() and not _ordinary_directory(path)):
            raise ValueError("Crawl4AI 0.9.7 source cache is redirected")
    with installation_lock(destination.parent, timeout=180):
        if not _check_source_dirs(home, destination):
            raise ValueError("Crawl4AI 0.9.7 source cache changed")
        if destination.exists() or destination.is_symlink() or destination.is_junction():
            qualified.stable_exact(destination, qualified.PUBLISHER)
            return destination
        if any(destination.parent.glob("source-*.part")):
            raise _SourceRetirementUnknown("Earlier source stage retirement unassessed")
        temporary = None
        retire_stage = True
        try:
            with tempfile.NamedTemporaryFile(
                prefix="source-", suffix=".part", dir=destination.parent, delete=False
            ) as stage:
                temporary = Path(stage.name)
                try:
                    _download_source(stage, data["source_url"], qualified.PUBLISHER)
                except _SourceRetirementUnknown:
                    retire_stage = False
                    raise
                stage.flush()
                os.fsync(stage.fileno())
            qualified.stable_exact(temporary, qualified.PUBLISHER)
            if not _check_source_dirs(home, destination):
                raise ValueError("Crawl4AI 0.9.7 source cache changed")
            # Exclusive destination: ordinary NTFS or POSIX storage supporting
            # same-directory hard links. No overwrite or unsupported-filesystem
            # fallback; any link failure remains a refusal.
            os.link(temporary, destination, follow_symlinks=False)
        finally:
            if temporary is not None and retire_stage:
                temporary.unlink(missing_ok=False)
        qualified.stable_exact(destination, qualified.PUBLISHER)
        return destination


def identity() -> str:
    """Bind the new cache identity to the exact recipe, repair and build sources."""
    from tools.crawl4ai_tool import text_identity

    data = recipe()
    values = [qualified.PUBLISHER[1], qualified.WHEEL[1]]
    values.extend(
        text_identity(path)
        for path in (
            SOURCE_ROOT / "build.json",
            SOURCE_ROOT / (data["source"] + ".sha256"),
            SOURCE_ROOT / "crawl4ai-wheel.sha256",
            ROOT / "docs/licenses/Crawl4AI-0.9.7.txt",
            ROOT / "tools/crawl4ai_097_qualification.py",
            ROOT / "tools/crawl4ai_097_source_build.py",
            OPENER,
            BUILD_LOCK,
        )
    )
    return hashlib.sha256("\n".join(values).encode("ascii")).hexdigest()


def runtime_hashes(home: Path | None = None, *, allow_download: bool = False) -> dict[str, str]:
    """Bind installed repaired files to the exact separately admitted publisher."""
    data = recipe()
    raw = qualified.stable_exact(source_archive(home, allow_download=allow_download), qualified.PUBLISHER)
    with tarfile.open(fileobj=io.BytesIO(raw), mode="r:gz") as source:
        values = {}
        for role in ("async_crawler_strategy.py", "__version__.py"):
            member = source.getmember("crawl4ai-0.9.7/crawl4ai/" + role)
            if not member.isfile() or not 0 < member.size <= packaging.MAX_SOURCE_BYTES:
                raise ValueError("Crawl4AI 0.9.7 repaired source member extent")
            with source.extractfile(member) as stream:
                body = stream.read(member.size + 1)
            if len(body) != member.size:
                raise ValueError("Crawl4AI 0.9.7 repaired source member incomplete")
            values[role] = body.decode("utf-8", errors="strict")
    files = {
        "crawl4ai/async_crawler_strategy.py": qualified.patched_strategy(values["async_crawler_strategy.py"]),
        "crawl4ai/__version__.py": qualified.patched_version(values["__version__.py"], data["version"]),
        "crawl4ai/flitzzip_download.py": OPENER.read_text(encoding="utf-8"),
    }
    return {
        name: hashlib.sha256(contents.replace("\r\n", "\n").encode("utf-8")).hexdigest()
        for name, contents in files.items()
    }


def build_wheel(home: Path, output: Path, data: dict) -> Path:
    """Explicit local build from the exact previously admitted source archive."""
    from tools.crawl4ai_tool import cache_home, installation_lock, run, text_identity, tool_environment

    if data != recipe():
        raise ValueError("Crawl4AI 0.9.7 build recipe changed")
    home = cache_home(str(home))
    expected_output = home / ("crawl4ai-wheel-" + identity()[:16])
    if output != expected_output or not _ordinary_directory(output):
        raise ValueError("Crawl4AI 0.9.7 build output must be the owned exact cache")
    # Refuse missing material before creating a builder, installing build
    # requirements or executing the publisher's build entry point.
    raw = qualified.stable_exact(source_archive(home), qualified.PUBLISHER)
    builder = home / ("python-builder-" + text_identity(BUILD_LOCK)[:16])
    python = builder / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    env = tool_environment(home)
    env.update(SOURCE_DATE_EPOCH=str(data["source_date_epoch"]), PYTHONHASHSEED="0")
    with installation_lock(builder):
        if not python.exists():
            venv.EnvBuilder(with_pip=True).create(builder)
        run(
            [
                str(python),
                "-m",
                "pip",
                "install",
                "--quiet",
                "--require-hashes",
                "--only-binary=:all:",
                "-r",
                str(BUILD_LOCK),
            ],
            env,
        )
        run([str(python), "-m", "pip", "check"], env, 60)
        with tempfile.TemporaryDirectory(prefix="crawl4ai-097-source-", dir=output) as owned:
            source = qualified.extract_source(raw, Path(owned) / "source")
            qualified.repair_source(source, data)
            # Same original build-only confinement as the retained 0.9.5 path.
            env["CRAWL4_AI_BASE_DIRECTORY"] = str(source)
            built = Path(owned) / "built"
            run(
                [
                    str(python),
                    "-m",
                    "pip",
                    "wheel",
                    "--no-index",
                    "--no-deps",
                    "--no-build-isolation",
                    "--wheel-dir",
                    str(built),
                    str(source),
                ],
                env,
                180,
            )
            filename = qualified.WHEEL_NAME
            destination = output / filename
            packaging.canonical_wheel(built / filename, destination, data, project="crawl4ai")
    qualified.stable_exact(destination, qualified.WHEEL)
    return destination


def ensure_wheel(home: Path, *, allow_build: bool = False) -> Path:
    """Default cache-only exact wheel admission; explicit local build otherwise."""
    from tools.crawl4ai_tool import cache_home, installation_lock

    if type(allow_build) is not bool:
        raise ValueError("Invalid Crawl4AI wheel build flag")
    data = recipe()
    home = cache_home(str(home))
    directory = home / ("crawl4ai-wheel-" + identity()[:16])
    wheel = directory / qualified.WHEEL_NAME
    if directory.exists() or directory.is_symlink() or directory.is_junction():
        if not _ordinary_directory(directory):
            raise ValueError("Crawl4AI 0.9.7 wheel cache is redirected")
        if wheel.exists() or wheel.is_symlink() or wheel.is_junction():
            qualified.stable_exact(wheel, qualified.WHEEL)
            return wheel
    if not allow_build:
        raise ValueError("Missing exact Crawl4AI 0.9.7 wheel; separate admission or explicit build required")
    source_archive(home)
    with installation_lock(directory):
        if not _ordinary_directory(directory):
            raise ValueError("Crawl4AI 0.9.7 wheel cache changed")
        if not (wheel.exists() or wheel.is_symlink() or wheel.is_junction()):
            wheel = build_wheel(home, directory, data)
        if wheel != directory / qualified.WHEEL_NAME:
            raise ValueError("Crawl4AI 0.9.7 wheel output path changed")
        qualified.stable_exact(wheel, qualified.WHEEL)
    return wheel
