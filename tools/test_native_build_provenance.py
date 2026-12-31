"""Real-checkout regressions for content-based native input provenance."""

from __future__ import annotations

import hashlib
import os
import stat
import subprocess
import sys
import tempfile
import threading
import unittest
from contextlib import contextmanager
from functools import partial
from pathlib import Path
from unittest.mock import patch

from tools import native_build_provenance as provenance
from tools.executable_path import executable_path
from tools.native_build_provenance import canonical, capture_inputs, file_digest, input_path


@contextmanager
def directory_link(link: Path, target: Path):
    """Own a real directory redirect for a test, including Windows without symlink privileges."""
    if os.name == "nt":
        with tempfile.TemporaryDirectory(prefix="flitzzip junction fixture ") as directory:
            script = Path(directory) / "fixture.ps1"
            script.write_text(
                "param([string]$LinkPath,[string]$TargetPath)\n"
                "New-Item -ItemType Junction -Path $LinkPath -Value $TargetPath -ErrorAction Stop | Out-Null\n",
                encoding="utf-8",
            )
            subprocess.run(
                [
                    executable_path("powershell"),
                    "-NoProfile",
                    "-ExecutionPolicy",
                    "Bypass",
                    "-File",
                    str(script),
                    str(link),
                    str(target),
                ],
                check=True,
                capture_output=True,
                timeout=10,
            )
        remove_link = link.rmdir
    else:
        link.symlink_to(target, target_is_directory=True)
        remove_link = link.unlink
    try:
        yield
    finally:
        remove_link()


class NativeBuildInputsTests(unittest.TestCase):
    # Purpose: Create a private Git fixture without credentials, hooks or global configuration.
    # Inputs: None. Outputs: Minimal checkout and cleanup owner, isolated from the live repository.
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(prefix="flitzzip native inputs ")
        self.addCleanup(self.scratch.cleanup)
        self.root = Path(self.scratch.name)
        subprocess.run(["git", "-C", str(self.root), "init", "--quiet"], check=True, capture_output=True, timeout=30)
        (self.root / "src").mkdir()
        (self.root / "docs").mkdir()
        (self.root / "CMakeLists.txt").write_text("project(Fixture)\n", encoding="utf-8")
        (self.root / "src/main.cpp").write_text("int main() { return 0; }\n", encoding="utf-8")
        subprocess.run(
            ["git", "-C", str(self.root), "add", "--", "CMakeLists.txt", "src"],
            check=True,
            capture_output=True,
            timeout=30,
        )

    # Purpose: Prove deterministic hashes across captures and checkout relocation.
    # Inputs: Equivalent fixture file bytes at another path. Outputs: Requires identical path-free manifests.
    def test_content_identity_survives_relocation(self):
        first = capture_inputs(self.root)
        self.assertEqual(first, capture_inputs(self.root))
        with tempfile.TemporaryDirectory(prefix="flitzzip relocated inputs ") as directory:
            relocated = Path(directory)
            subprocess.run(
                ["git", "-C", str(relocated), "init", "--quiet"], check=True, capture_output=True, timeout=30
            )
            for name in first["files"]:
                target = relocated / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes((self.root / name).read_bytes())
            self.assertEqual(first, capture_inputs(relocated))
        self.assertNotIn(str(self.root), canonical(first).decode("ascii"))
        expected = hashlib.sha256((self.root / "src/main.cpp").read_bytes()).hexdigest()
        self.assertEqual(first["files"]["src/main.cpp"], expected)

    # Purpose: Detect unstaged and staged edits while retaining unchanged document-only identity.
    # Inputs: Real file mutations and Git staging. Outputs: Requires byte-sensitive native digest changes only.
    def test_changes_are_content_based(self):
        original = capture_inputs(self.root)
        (self.root / "docs/new.md").write_text("Documentation only.\n", encoding="utf-8")
        self.assertEqual(original, capture_inputs(self.root))
        (self.root / "src/main.cpp").write_text("int main() { return 1; }\n", encoding="utf-8")
        changed = capture_inputs(self.root)
        self.assertNotEqual(original["inputs_sha256"], changed["inputs_sha256"])
        subprocess.run(
            ["git", "-C", str(self.root), "add", "--", "src/main.cpp"], check=True, capture_output=True, timeout=30
        )
        self.assertEqual(changed, capture_inputs(self.root))
        (self.root / "src/main.cpp").write_text("int main() { return 2; }\n", encoding="utf-8")
        self.assertNotEqual(changed["inputs_sha256"], capture_inputs(self.root)["inputs_sha256"])

    # Purpose: Preserve nonignored additions and reject deleted tracked inputs.
    # Inputs: Real native source addition/deletion. Outputs: Requires inventory growth and failed missing-file capture.
    def test_inventory_changes(self):
        original = capture_inputs(self.root)
        (self.root / "src/new.cpp").write_text("int additional = 1;\n", encoding="utf-8")
        self.assertIn("src/new.cpp", capture_inputs(self.root)["files"])
        self.assertNotEqual(original["inputs_sha256"], capture_inputs(self.root)["inputs_sha256"])
        (self.root / "src/main.cpp").unlink()
        with self.assertRaises(FileNotFoundError):
            capture_inputs(self.root)

    # Purpose: Receipt-bind all five exact commerce headers without admitting the entire include tree.
    def test_exact_store_commerce_header_inputs(self):
        directory = self.root / "include/flitz/commerce"
        directory.mkdir(parents=True)
        paths = (
            directory / "store_entitlement_gate.hpp",
            directory / "store_feature_policy.hpp",
            directory / "store_provider_owner_model.hpp",
            directory / "store_entitlement_adapter_r0.hpp",
            directory / "store_product_operation_policy_r0.hpp",
        )
        for path in paths:
            path.write_bytes(b"// exact shared header fixture\n")
        foreign = directory / "unrelated.hpp"
        foreign.write_bytes(b"// not a reviewed native input\n")
        first = capture_inputs(self.root)
        self.assertNotIn(foreign.relative_to(self.root).as_posix(), first["files"])
        for path in paths:
            with self.subTest(path=path.name):
                relative = path.relative_to(self.root).as_posix()
                self.assertIn(relative, first["files"])
                self.assertEqual(first["files"][relative], hashlib.sha256(path.read_bytes()).hexdigest())
                path.write_bytes(b"// changed shared header fixture\n")
                self.assertNotEqual(first["inputs_sha256"], capture_inputs(self.root)["inputs_sha256"])
                path.write_bytes(b"// exact shared header fixture\n")
                self.assertEqual(first, capture_inputs(self.root))

    # Purpose: Bind the historical application notice without treating all license texts as compiled.
    def test_exact_application_notice_input(self):
        directory = self.root / "LICENSES"
        directory.mkdir()
        notice = directory / "AGPL-3.0-historical-root.txt"
        notice.write_bytes(b"synthetic historical application text\n")
        canonical_terms = directory / "AGPL-3.0.txt"
        canonical_terms.write_bytes(b"synthetic separate canonical terms\n")
        first = capture_inputs(self.root)
        relative = notice.relative_to(self.root).as_posix()
        self.assertEqual(first["files"][relative], hashlib.sha256(notice.read_bytes()).hexdigest())
        self.assertNotIn(canonical_terms.relative_to(self.root).as_posix(), first["files"])
        notice.write_bytes(b"synthetic changed application text\n")
        self.assertNotEqual(first["inputs_sha256"], capture_inputs(self.root)["inputs_sha256"])

    # Purpose: Bind exact build-proof, checkout-policy and active research test dependencies.
    def test_exact_native_auxiliary_inputs(self):
        required = (
            ".gitattributes",
            ".gitignore",
            "tools/lz4_git_source_receipt.py",
            "tools/research/structured_codec_tests.cpp",
            "tools/research/structured_policy.cpp",
            "tools/research/numeric_transform_tests.cpp",
            "tools/research/numeric_decimal_tests.cpp",
            "tools/research/literal_columns_tests.cpp",
            "tools/research/palette_codec_tests.cpp",
            "tools/research/marker_codec_tests.cpp",
            "tools/research/scratch_archive.cpp",
            "tools/research/structured_codec_tests.hpp",
            "tools/research/scratch_archive.hpp",
            "tools/research/classic_wim_reference/wim_ingress.hpp",
            "tools/research/classic_wim_reference/wim_legacy_sha1.hpp",
        )
        foreign = (
            "tools/unrelated_native_input.py",
            "tools/research/unrelated_native_input.cpp",
            "tools/research/classic_wim_reference/unrelated_native_input.hpp",
            "docs/unrelated_native_input.md",
        )
        original = b"# synthetic native input fixture\n"
        for name in (*required, *foreign):
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(original)
        first = capture_inputs(self.root)
        self.assertEqual(set(first["files"]), {"CMakeLists.txt", "src/main.cpp", *required})
        for name in required:
            with self.subTest(path=name):
                path = self.root / name
                self.assertEqual(first["files"][name], hashlib.sha256(original).hexdigest())
                path.write_bytes(b"# changed native input fixture\n")
                changed = capture_inputs(self.root)
                self.assertNotEqual(first["inputs_sha256"], changed["inputs_sha256"])
                self.assertEqual(changed["files"][name], hashlib.sha256(path.read_bytes()).hexdigest())
                path.write_bytes(original)
                self.assertEqual(first, capture_inputs(self.root))
        for name in foreign:
            (self.root / name).write_bytes(b"# unrelated change\n")
            self.assertEqual(first, capture_inputs(self.root))
        subprocess.run(
            ["git", "-C", str(self.root), "add", "--", *required],
            check=True,
            capture_output=True,
            timeout=30,
        )
        self.assertEqual(first, capture_inputs(self.root))
        (self.root / "tools/research/classic_wim_reference/wim_ingress.hpp").unlink()
        with self.assertRaises(FileNotFoundError):
            capture_inputs(self.root)

    # Purpose: Reject unsafe or noncanonical names without opening outside the fixture.
    # Inputs: Traversal, absolute, alias and Windows separator forms. Outputs: Requires path rejection.
    def test_unsafe_input_paths(self):
        for name in ("", "../secret", "/absolute", "C:/absolute", "src\\main.cpp", "src//main.cpp", "src/./main.cpp"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                input_path(self.root, name)

    # Purpose: Exercise streaming hashing over multiple chunks and an uneven tail.
    # Inputs: Bounded binary fixture. Outputs: Requires an independent full-content SHA-256 match.
    def test_streamed_file_hash(self):
        content = bytes(range(256)) * 8193 + b"tail"
        path = self.root / "src/bounded.bin"
        path.write_bytes(content)
        self.assertEqual(file_digest(input_path(self.root, "src/bounded.bin")), hashlib.sha256(content).hexdigest())

    # Purpose: Reject linked, nonregular and oversized inputs instead of hashing content outside the declared snapshot.
    # Inputs: Private directory link, directory and a small file exceeding an explicitly lowered admission bound.
    # Outputs: Refusal leaves the real source untouched and cleanup removes only the link.
    def test_link_directory_and_extent_admission(self):
        alias = self.root / "src/alias"
        with directory_link(alias, self.root / "docs"), self.assertRaisesRegex(ValueError, "links are not accepted"):
            input_path(self.root, "src/alias")
        with self.assertRaisesRegex(ValueError, "bounded regular file"):
            input_path(self.root, "src")
        with patch.object(provenance, "MAX_INPUT_BYTES", 4), self.assertRaisesRegex(ValueError, "bounded regular file"):
            input_path(self.root, "src/main.cpp")
        self.assertTrue((self.root / "docs").is_dir())

    # Purpose: Refuse a digest computed while the owned file is replaced rather than accepting a mixed snapshot.
    # Inputs: A real file extended immediately after the hashing reader opens it.
    # Outputs: The actual size/mtime transition invalidates the result; a clean recapture uses the new complete bytes.
    def test_source_change_during_hash_invalidates_snapshot(self):
        path = self.root / "src/main.cpp"
        original_open = Path.open

        # Purpose: Inject a real concurrent write at the filesystem-open boundary.
        # Inputs: The requested path and open arguments. Outputs: Original reader after one bounded append.
        def opened(selected, *args, **kwargs):
            stream = original_open(selected, *args, **kwargs)
            if selected == path:
                with original_open(path, "ab") as writer:
                    writer.write(b"\nchanged after pre-hash stat")
            return stream

        with patch.object(Path, "open", opened), self.assertRaisesRegex(ValueError, "changed while hashing"):
            file_digest(path)
        self.assertEqual(file_digest(path), hashlib.sha256(path.read_bytes()).hexdigest())

    # Purpose: Bound actual failing external inventory processes and prove they cannot survive a refusal.
    # Inputs: Real Python child processes standing in for command failure, excess stdout and a missed deadline.
    # Outputs: Bounded diagnostics, cancelled/joined timer and reaped owned child for every failure.
    def test_inventory_process_failure_output_limit_and_deadline(self):
        real_popen = subprocess.Popen
        real_timer = threading.Timer
        cases = (
            ("import sys; print('inventory failure'); sys.exit(7)", "Git native inventory failed", False),
            (
                "import sys,time; sys.stdout.buffer.write(b'x'*(4*1024**2+8192)); sys.stdout.flush(); time.sleep(20)",
                "metadata bound",
                False,
            ),
            ("import time; time.sleep(20)", "thirty seconds", True),
        )
        for program, message, deadline in cases:
            children = []
            timers = []

            # Purpose: Retain an actual owned process while replacing only the external Git operation.
            # Inputs: Production argv and pipe options. Outputs: One bounded fault-producing child.
            def launch(arguments, *, selected_program, owned_children, **kwargs):
                self.assertIn("core.fsmonitor=false", arguments)
                self.assertIn("core.untrackedCache=false", arguments)
                child = real_popen([sys.executable, "-B", "-c", selected_program], **kwargs)
                owned_children.append(child)
                return child

            # Purpose: Accelerate only the test deadline without changing the production thirty-second policy.
            # Inputs: Production delay/callback. Outputs: A real cancellable timer with the controlled delay.
            def timer(seconds, callback, *, accelerated, owned_timers):
                self.assertEqual(seconds, 30)
                value = real_timer(0.15 if accelerated else seconds, callback)
                owned_timers.append(value)
                return value

            with (
                self.subTest(message=message),
                patch.object(
                    provenance.subprocess,
                    "Popen",
                    side_effect=partial(launch, selected_program=program, owned_children=children),
                ),
                patch.object(
                    provenance.threading, "Timer", side_effect=partial(timer, accelerated=deadline, owned_timers=timers)
                ),
                self.assertRaisesRegex((ValueError, TimeoutError), message),
            ):
                provenance.git_inventory(self.root)
            self.assertEqual(len(children), 1)
            self.assertIsNotNone(children[0].returncode)
            self.assertFalse(any(value.is_alive() for value in timers))

    # Purpose: Reject missing roots, growing inventories and a changing source set independently from file hashes.
    # Inputs: Controlled inventory responses at the Git boundary; the real fixture contents remain unchanged.
    # Outputs: No incomplete manifest is exported and a later clean capture remains valid.
    def test_inventory_admission_and_capture_race(self):
        for output in (b"", b"src/main.cpp\0", b"CMakeLists.txt\0src/main.cpp\0extra.cpp\0"):
            with (
                self.subTest(output=output),
                patch.object(provenance, "git_inventory", return_value=output),
                patch.object(provenance, "MAX_INPUT_COUNT", 2),
                self.assertRaisesRegex(ValueError, "incomplete or too large"),
            ):
                provenance.native_input_names(self.root)
        with (
            patch.object(provenance, "native_input_names", side_effect=[["CMakeLists.txt"], ["CMakeLists.txt", "new"]]),
            self.assertRaisesRegex(ValueError, "inventory changed"),
        ):
            capture_inputs(self.root)
        self.assertIn("src/main.cpp", capture_inputs(self.root)["files"])

    # Purpose: Exercise the actual provenance CLI and verify its portable content binding against independent hashes.
    # Inputs: Private checkout and real current interpreter. Outputs: Complete canonical JSON and stable native scope.
    def test_provenance_command_line(self):
        process = subprocess.run(
            [sys.executable, "-B", "-m", "tools.native_build_provenance", "--root", str(self.root)],
            cwd=Path(provenance.__file__).resolve().parents[1],
            capture_output=True,
            text=True,
            timeout=15,
            check=False,
        )
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertEqual(process.stdout.encode(), canonical(capture_inputs(self.root)) + b"\n")

    def _posix_capture_names(self, *names):
        # Only the inventory boundary is simulated; all path owners below are real private files.
        with patch.object(provenance, "native_input_names", return_value=["CMakeLists.txt", *names]):
            return capture_inputs(self.root)

    @contextmanager
    def _posix_no_target_read(self):
        cmake = (self.root / "CMakeLists.txt").stat()
        real_read = provenance._owner_read

        def read(fd, count):
            actual = os.fstat(fd)
            self.assertEqual((actual.st_dev, actual.st_ino), (cmake.st_dev, cmake.st_ino))
            return real_read(fd, count)

        with patch.object(provenance, "_owner_read", side_effect=read):
            yield

    def _posix_parent_pair(self, name):
        original = self.root / "src" / name
        replacement = self.root / f"{name}-replacement"
        retained = self.root / f"{name}-retained"
        for directory, body in ((original, b"original"), (replacement, b"replaced")):
            directory.mkdir()
            (directory / "leaf.bin").write_bytes(body)
        self.assertNotEqual(original.stat().st_ino, replacement.stat().st_ino)
        return original, replacement, retained

    @unittest.skipUnless(os.name == "posix", "POSIX build provenance owner capture only")
    def test_posix_capture_owner_positive_and_relocation(self):
        real_read = provenance._owner_read
        # P01-P04: exact admitted read extents, including zero and the chunk boundary.
        for case, body in (("P01", b""), ("P02", b"x"), ("P03", b"x" * (1 << 20)), ("P04", b"x" * (1 << 20) + b"y")):
            with self.subTest(case=case):
                path = self.root / f"src/{case}.bin"
                path.write_bytes(body)
                wanted = path.stat()
                requests = []

                def read(fd, count, *, expected=wanted, calls=requests):
                    actual = os.fstat(fd)
                    if (actual.st_dev, actual.st_ino) == (expected.st_dev, expected.st_ino):
                        calls.append(count)
                    return real_read(fd, count)

                with patch.object(provenance, "_owner_read", side_effect=read):
                    result = capture_inputs(self.root)
                self.assertEqual(result["files"][f"src/{case}.bin"], hashlib.sha256(body).hexdigest())
                positives = [min(1 << 20, len(body) - offset) for offset in range(0, len(body), 1 << 20)]
                self.assertEqual(requests, [*positives, 1])

        # P05: a nested Unicode Git name remains the same canonical relative name.
        path = self.root / "src" / "unicode" / "\u03bb.bin"
        path.parent.mkdir()
        path.write_bytes(b"unicode")
        first = capture_inputs(self.root)
        self.assertEqual(first["files"]["src/unicode/\u03bb.bin"], hashlib.sha256(b"unicode").hexdigest())

        # P06: explicitly trusted root alias and a separate relocated checkout.
        with tempfile.TemporaryDirectory(prefix="flitz owner relocation ") as directory:
            base = Path(directory)
            relocated = base / "checkout"
            relocated.mkdir()
            subprocess.run(
                ["git", "-C", str(relocated), "init", "--quiet"], check=True, capture_output=True, timeout=30
            )
            for name in first["files"]:
                target = relocated / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes((self.root / name).read_bytes())
            alias = base / "alias"
            alias.symlink_to(relocated, target_is_directory=True)
            self.assertEqual(first, capture_inputs(relocated))
            self.assertEqual(first, capture_inputs(alias))

        # P07: rename/restore an ordinary held ancestor only; no leaf rename or ABA claim.
        original, _replacement, retained = self._posix_parent_pair("restore")
        leaf = original / "leaf.bin"
        before = leaf.stat()
        wanted = provenance._owner_file_mark(before)
        real_read = provenance._owner_read
        moves = []

        def restored_read(fd, count):
            body = real_read(fd, count)
            if not moves and os.fstat(fd).st_ino == before.st_ino:
                original.rename(retained)
                retained.rename(original)
                moves.extend(("away", "back"))
                self.assertEqual(provenance._owner_file_mark(os.fstat(fd)), wanted)
            return body

        with patch.object(provenance, "_owner_read", side_effect=restored_read):
            result = self._posix_capture_names("src/restore/leaf.bin")
        self.assertEqual(moves, ["away", "back"])
        self.assertEqual(result["files"]["src/restore/leaf.bin"], hashlib.sha256(b"original").hexdigest())

        # D01: genuine tracked file in the existing src pathspec at the inclusive descriptor limit.
        name = "/".join(("src", *("d",) * 254, "x"))
        self.assertEqual(len(name.split("/")), 256)
        self.assertEqual(len(name.encode("ascii")), 513)
        self.assertEqual(
            hashlib.sha256(name.encode("ascii")).hexdigest(),
            "b7f941ac4f7618369f94a1db0502abfc3b32be5e4d07f245e21df36a7e8c69df",
        )
        deepest = self.root / name
        deepest.parent.mkdir(parents=True)
        deepest.write_bytes(b"x")
        subprocess.run(["git", "-C", str(self.root), "add", "--", name], check=True, capture_output=True, timeout=30)
        live = set()
        peak = 0
        real_open = provenance._owner_open
        real_close = provenance._owner_close

        def opened(path, flags, *, dir_fd=None):
            nonlocal peak
            fd = real_open(path, flags, dir_fd=dir_fd)
            self.assertNotIn(fd, live)
            live.add(fd)
            peak = max(peak, len(live))
            return fd

        def closed(fd):
            self.assertIn(fd, live)
            real_close(fd)
            live.remove(fd)

        with (
            patch.object(provenance, "_owner_open", side_effect=opened),
            patch.object(provenance, "_owner_close", side_effect=closed),
        ):
            result = capture_inputs(self.root)
        self.assertEqual(result["files"][name], hashlib.sha256(b"x").hexdigest())
        self.assertEqual(peak, 257)
        self.assertFalse(live)

    @unittest.skipUnless(os.name == "posix", "POSIX build provenance owner capture only")
    def test_posix_capture_owner_path_and_admission_refusals(self):
        # N01 and D02: preflight every name before any individual file open or read.
        deep = "/".join(("src", *("d",) * 255, "x"))
        self.assertEqual(len(deep.split("/")), 257)
        self.assertEqual(len(deep.encode("ascii")), 515)
        self.assertEqual(
            hashlib.sha256(deep.encode("ascii")).hexdigest(),
            "39488813ac254870a5ef91810d2bfaff1596f2621467dc6136ebf342295c15d5",
        )
        for name in (
            "",
            ".",
            "../owned",
            "/owned",
            "src//x",
            "src/./x",
            "src/../x",
            "a:b",
            "src\\x",
            "src/.git/x",
            deep,
        ):
            reason = "depth exceeds 256" if name == deep else "canonical repository-relative|forbidden component"
            with (
                self.subTest(name=name),
                patch.object(provenance, "_owner_open", wraps=provenance._owner_open) as opened,
                patch.object(provenance, "_owner_read", side_effect=AssertionError("unexpected read")) as read,
                self.assertRaisesRegex(ValueError, reason),
            ):
                self._posix_capture_names(name)
            self.assertEqual(opened.call_count, 1)  # Only the root metadata owner.
            read.assert_not_called()

        # N02: no root or a non-directory root.
        with self.assertRaises(FileNotFoundError):
            capture_inputs(self.root / "missing")
        with self.assertRaisesRegex(ValueError, "root owner is not a directory"):
            capture_inputs(self.root / "CMakeLists.txt")

        # N03: replace the ordinary root after named metadata but before owner open.
        selected = self.root / "docs/root"
        replacement = self.root / "docs/replacement"
        retained = self.root / "docs/retained"
        selected.mkdir()
        replacement.mkdir()
        self.assertNotEqual(selected.stat().st_ino, replacement.stat().st_ino)
        real_open = provenance._owner_open

        def root_swap(path, flags, *, dir_fd=None):
            self.assertEqual(path, selected.resolve())
            selected.rename(retained)
            replacement.rename(selected)
            return real_open(path, flags, dir_fd=dir_fd)

        with (
            patch.object(provenance, "_owner_open", side_effect=root_swap),
            patch.object(provenance, "_owner_read", side_effect=AssertionError("unexpected read")),
            self.assertRaisesRegex(ValueError, "root owner identity changed"),
        ):
            capture_inputs(selected)

        # N04, N05, N07 and N08: links and nonregular named metadata never reach target reads.
        (self.root / "src/parent-link").symlink_to(self.root / "docs", target_is_directory=True)
        (self.root / "src/not-parent").write_bytes(b"ordinary")
        (self.root / "src/leaf-link").symlink_to(self.root / "CMakeLists.txt")
        (self.root / "src/leaf-directory").mkdir()
        os.mkfifo(self.root / "src/leaf-fifo")
        for name, reason in (
            ("src/parent-link/leaf", "links are not accepted"),
            ("src/not-parent/leaf", "component owner is not a directory"),
            ("src/leaf-link", "links are not accepted"),
            ("src/leaf-directory", "final owner is not a regular file"),
            ("src/leaf-fifo", "final owner is not a regular file"),
        ):
            with self.subTest(name=name), self._posix_no_target_read(), self.assertRaisesRegex(ValueError, reason):
                self._posix_capture_names(name)

        # N08: simulate special-device metadata only; never create or open a device.
        real_stat = provenance._owner_stat

        def device_stat(path, *, dir_fd=None):
            info = real_stat(path, dir_fd=dir_fd)
            if path == "main.cpp":
                fields = list(info)
                fields[0] = stat.S_IFCHR | 0o600
                return os.stat_result(fields)
            return info

        with (
            patch.object(provenance, "_owner_stat", side_effect=device_stat),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "final owner is not a regular file"),
        ):
            self._posix_capture_names("src/main.cpp")

        # N06: ordinary intermediate replacement between observation and dirfd open.
        original, substitute, saved = self._posix_parent_pair("component-swap")

        def component_swap(path, flags, *, dir_fd=None):
            if path == "component-swap":
                original.rename(saved)
                substitute.rename(original)
            return real_open(path, flags, dir_fd=dir_fd)

        with (
            patch.object(provenance, "_owner_open", side_effect=component_swap),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "component owner identity changed"),
        ):
            self._posix_capture_names("src/component-swap/leaf.bin")
        self.assertEqual((saved / "leaf.bin").read_bytes(), b"original")

        # N10: keep the ordinary CMake input within the lowered test-only extent.
        (self.root / "CMakeLists.txt").write_bytes(b"x")
        with (
            patch.object(provenance, "MAX_INPUT_BYTES", 4),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "bounded regular file"),
        ):
            self._posix_capture_names("src/main.cpp")

        # N11: substitute an ancestor after opening its original file, before any body read.
        original, substitute, saved = self._posix_parent_pair("pre-read-swap")
        original_mark = provenance._owner_file_mark((original / "leaf.bin").stat())
        observed_marks = []

        def pre_read_swap(path, flags, *, dir_fd=None):
            fd = real_open(path, flags, dir_fd=dir_fd)
            try:
                if path == "leaf.bin":
                    original.rename(saved)
                    substitute.rename(original)
                    observed_marks.append(provenance._owner_file_mark(os.fstat(fd)))
            except BaseException:
                # This test hook still owns the returned descriptor; no handoff occurred.
                provenance._owner_close(fd)
                raise
            return fd

        with (
            patch.object(provenance, "_owner_open", side_effect=pre_read_swap),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "owner names changed before hashing"),
        ):
            self._posix_capture_names("src/pre-read-swap/leaf.bin")
        self.assertEqual(observed_marks, [original_mark])

        # N21: no qualified dirfd capability, no fallback/root or body open.
        with (
            patch.object(provenance.os, "supports_dir_fd", set()),
            patch.object(provenance, "_owner_open", side_effect=AssertionError("unexpected open")),
            self.assertRaisesRegex(ValueError, "owner platform unqualified"),
        ):
            self._posix_capture_names("src/main.cpp")

        # N22: simulate a different volume in component metadata, not a mount.
        def volume_stat(path, *, dir_fd=None):
            info = real_stat(path, dir_fd=dir_fd)
            if path == "src":
                fields = list(info)
                fields[2] += 1
                return os.stat_result(fields)
            return info

        with (
            patch.object(provenance, "_owner_stat", side_effect=volume_stat),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "owner volume changed"),
        ):
            self._posix_capture_names("src/main.cpp")

        # N23: real owned FIFO substituted immediately before open, without a writer.
        path = self.root / "src/fifo-swap"
        retained = self.root / "docs/fifo-original"
        path.write_bytes(b"ordinary")
        swaps = []

        def fifo_swap(name, flags, *, dir_fd=None):
            if name == "fifo-swap":
                self.assertTrue(flags & os.O_NONBLOCK)
                self.assertTrue(flags & os.O_NOFOLLOW)
                path.rename(retained)
                os.mkfifo(path)
                swaps.append(True)
            return real_open(name, flags, dir_fd=dir_fd)

        with (
            patch.object(provenance, "_owner_open", side_effect=fifo_swap),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "final owner is not a regular file"),
        ):
            self._posix_capture_names("src/fifo-swap")
        self.assertEqual(swaps, [True])
        self.assertEqual(retained.read_bytes(), b"ordinary")

    @unittest.skipUnless(os.name == "posix", "POSIX build provenance owner capture only")
    def test_posix_capture_owner_bounded_reads_and_retirement(self):
        real_read = provenance._owner_read
        path = self.root / "src/main.cpp"
        original = b"bounded"
        path.write_bytes(original)
        inode = path.stat().st_ino

        # N12-N14: typed finite simulated read results at the held target only.
        for case, first, eof, reason, expected_calls in (
            ("N12", b"x", b"", "short read", [len(original)]),
            ("N13", b"", b"", "ended before admitted extent", [len(original)]),
            ("N14", original, b"x", "grew beyond admitted extent", [len(original), 1]),
        ):
            requests = []

            def read(fd, count, *, calls=requests, body=first, extra=eof):
                if os.fstat(fd).st_ino != inode:
                    return real_read(fd, count)
                calls.append(count)
                return body if len(calls) == 1 else extra

            with (
                self.subTest(case=case),
                patch.object(provenance, "_owner_read", side_effect=read),
                self.assertRaisesRegex(ValueError, reason),
            ):
                self._posix_capture_names("src/main.cpp")
            self.assertEqual(requests, expected_calls)

        # N15-N17: real controlled mutations of the same held file.
        for case in ("N15", "N16", "N17"):
            with self.subTest(case=case):
                path.write_bytes(original)
                before = path.stat()
                seen = []

                def mutate(fd, count, *, selected_case=case, initial=before, mutations=seen):
                    body = real_read(fd, count)
                    if not mutations and os.fstat(fd).st_ino == inode and body:
                        if selected_case == "N17":
                            os.link(path, self.root / "docs/hardlink")
                            self.assertEqual(os.fstat(fd).st_nlink, initial.st_nlink + 1)
                        else:
                            path.write_bytes(b"changed")
                            if selected_case == "N16":
                                os.utime(path, ns=(initial.st_atime_ns, initial.st_mtime_ns))
                                self.assertEqual(os.fstat(fd).st_mtime_ns, initial.st_mtime_ns)
                                self.assertNotEqual(os.fstat(fd).st_ctime_ns, initial.st_ctime_ns)
                            else:
                                self.assertNotEqual(
                                    provenance._owner_file_mark(os.fstat(fd)), provenance._owner_file_mark(initial)
                                )
                        mutations.append(True)
                    return body

                with (
                    patch.object(provenance, "_owner_read", side_effect=mutate),
                    self.assertRaisesRegex(ValueError, "changed while hashing"),
                ):
                    self._posix_capture_names("src/main.cpp")
                self.assertEqual(seen, [True])

        # N18 and N31: hold the actual original leaf, then switch its ancestor.
        # N31 performs the two owned renames only after the actual original EOF.
        for case, after_eof, parent_name in (("N18", False, "post-read-parent"), ("N31", True, "owned-parent")):
            if case == "N31":
                original_parent = self.root / "src/owned-parent"
                replacement = self.root / "owned-replacement-parent"
                retained = self.root / "owned-retained-parent"
                for directory, body in ((original_parent, b"original"), (replacement, b"replaced")):
                    directory.mkdir()
                    (directory / "leaf.bin").write_bytes(body)
            else:
                original_parent, replacement, retained = self._posix_parent_pair(parent_name)
            before = (original_parent / "leaf.bin").stat()
            replacement_inode = (replacement / "leaf.bin").stat().st_ino
            self.assertNotEqual(before.st_ino, replacement_inode)
            self.assertNotEqual(original_parent.stat().st_ino, replacement.stat().st_ino)
            mark = provenance._owner_file_mark(before)
            motions = []
            leaf_reads = []
            after_marks = []

            def swap(
                fd,
                count,
                *,
                eof=after_eof,
                initial=before,
                calls=leaf_reads,
                new_inode=replacement_inode,
                original_dir=original_parent,
                new_dir=replacement,
                old_dir=retained,
                swaps=motions,
                observed_marks=after_marks,
            ):
                current = os.fstat(fd)
                self.assertNotEqual(current.st_ino, new_inode)
                body = real_read(fd, count)
                if current.st_ino == initial.st_ino:
                    calls.append((count, len(body)))
                    if not swaps and (not body if eof else bool(body)):
                        original_dir.rename(old_dir)
                        new_dir.rename(original_dir)
                        swaps.extend(("away", "replace"))
                        observed_marks.append(provenance._owner_file_mark(os.fstat(fd)))
                return body

            with (
                self.subTest(case=case),
                patch.object(provenance, "_owner_read", side_effect=swap),
                self.assertRaises(ValueError) as caught,
            ):
                self._posix_capture_names(f"src/{parent_name}/leaf.bin")
            self.assertEqual(motions, ["away", "replace"])
            self.assertEqual(len(after_marks), 1)
            reason = (
                "native input owner names changed after hashing"
                if after_marks[0] == mark
                else "native input changed while hashing"
            )
            self.assertEqual(str(caught.exception), reason)
            # Exact directed N31 requires an unchanged held leaf mark; otherwise it is only POST_MARK.
            self.assertEqual(after_marks[0], mark)
            self.assertEqual(leaf_reads, [(8, 8), (1, 0)])
            self.assertEqual((retained / "leaf.bin").read_bytes(), b"original")

        # N19: the second exact inventory can never silently grow a captured result.
        with (
            patch.object(
                provenance, "native_input_names", side_effect=[["CMakeLists.txt", "src/main.cpp"], ["CMakeLists.txt"]]
            ),
            self.assertRaisesRegex(ValueError, "inventory changed during capture"),
        ):
            capture_inputs(self.root)

        # N20: simulate uncertain retirement after actually closing only our test descriptor.
        real_close = provenance._owner_close
        target_attempts = []

        def uncertain_close(fd):
            if os.fstat(fd).st_ino == inode:
                target_attempts.append(fd)
                real_close(fd)
                raise OSError("invented retirement ambiguity")
            return real_close(fd)

        with (
            patch.object(provenance, "_owner_close", side_effect=uncertain_close),
            patch.object(
                provenance, "native_input_names", return_value=["CMakeLists.txt", "src/main.cpp"]
            ) as inventory,
            self.assertRaisesRegex(RuntimeError, "owner retirement unknown"),
        ):
            capture_inputs(self.root)
        self.assertEqual(len(target_attempts), 1)
        self.assertEqual(inventory.call_count, 1)

        # N32: simulated failing open and ambiguous returned identity; no ambient close or retry.
        real_open = provenance._owner_open
        ambient = os.open(self.root / "CMakeLists.txt", os.O_RDONLY)
        try:

            def failed_open(name, flags, *, dir_fd=None):
                if name == "main.cpp":
                    raise OSError("invented failed open")
                return real_open(name, flags, dir_fd=dir_fd)

            with (
                patch.object(provenance, "_owner_open", side_effect=failed_open) as opened,
                patch.object(provenance, "_owner_close", wraps=real_close) as closed,
                self.assertRaisesRegex(OSError, "invented failed open"),
            ):
                self._posix_capture_names("src/main.cpp")
            self.assertEqual(sum(call.args[0] == "main.cpp" for call in opened.call_args_list), 1)
            self.assertNotIn(ambient, [call.args[0] for call in closed.call_args_list])
            os.fstat(ambient)

            root_owners = []

            def ambiguous_open(name, flags, *, dir_fd=None):
                if name == "main.cpp":
                    return root_owners[0]
                fd = real_open(name, flags, dir_fd=dir_fd)
                if dir_fd is None:
                    root_owners.append(fd)
                return fd

            with (
                patch.object(provenance, "_owner_open", side_effect=ambiguous_open),
                patch.object(provenance, "_owner_close", wraps=real_close) as closed,
                self.assertRaisesRegex(RuntimeError, "owner admission unknown"),
            ):
                self._posix_capture_names("src/main.cpp")
            self.assertEqual([call.args[0] for call in closed.call_args_list].count(root_owners[0]), 1)
            self.assertNotIn(ambient, [call.args[0] for call in closed.call_args_list])
            os.fstat(ambient)
        finally:
            os.close(ambient)

    @unittest.skipUnless(os.name == "posix", "POSIX build provenance owner capture only")
    def test_posix_capture_owner_controlled_replacement_no_body(self):
        # Exact stable/selected replay of the prior genuinely observed old synthetic gap.
        cmake = self.root / "CMakeLists.txt"
        target = self.root / "src/main.cpp"
        substitute = self.root / "owned-other.bin"
        retained = self.root / "retained-original.bin"
        cmake.write_bytes(b"project(OwnerFixture)\n")
        target.write_bytes(b"int value(){return 1;}\n")
        substitute.write_bytes(b"int value(){return 2;}\n")
        for source in (target, substitute):
            os.utime(source, ns=(1700000000000000000, 1700000000000000000))
        first = target.stat()
        other = substitute.stat()
        self.assertEqual(
            (first.st_dev, first.st_size, first.st_mtime_ns, first.st_nlink),
            (other.st_dev, other.st_size, other.st_mtime_ns, other.st_nlink),
        )
        self.assertNotEqual(first.st_ino, other.st_ino)
        self.assertEqual(first.st_size, 23)
        stable = capture_inputs(self.root)
        self.assertEqual(stable["inputs_sha256"], "96361f16c4ce9e487a425c5a10a4d4f8a76652b8283a17efd2152c5b4d4337b4")
        self.assertEqual(
            hashlib.sha256(canonical(stable) + b"\n").hexdigest(),
            "3496f41701506b9d75bb82fb3eed76c0b4d177325b12c4ce8703d33b498f569a",
        )
        moves = []
        real_open = provenance._owner_open

        def opened(name, flags, *, dir_fd=None):
            if name == "main.cpp":
                self.assertFalse(moves)
                target.rename(retained)
                substitute.rename(target)
                moves.extend(("away", "replace"))
                now = target.stat()
                self.assertEqual(
                    (now.st_dev, now.st_ino, now.st_size, now.st_mtime_ns),
                    (other.st_dev, other.st_ino, other.st_size, other.st_mtime_ns),
                )
            return real_open(name, flags, dir_fd=dir_fd)

        with (
            patch.object(provenance, "_owner_open", side_effect=opened),
            self._posix_no_target_read(),
            self.assertRaisesRegex(ValueError, "final owner identity changed"),
        ):
            capture_inputs(self.root)
        self.assertEqual(moves, ["away", "replace"])
        self.assertEqual(retained.stat().st_ino, first.st_ino)
        self.assertEqual(retained.read_bytes(), b"int value(){return 1;}\n")
        self.assertEqual(target.read_bytes(), b"int value(){return 2;}\n")


if __name__ == "__main__":
    unittest.main()
