"""Admission and exact-readback checks for the large-file comparison tool."""

from __future__ import annotations

import contextlib
import io
import json
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from tools.run_archive_comparison import digest
from tools.run_streaming_dedup_comparison import (
    MIB,
    comparison_plan,
    main,
    make_fixture,
    make_tar,
    restore_peer,
    verify_restored,
)


class StreamingDedupComparisonTests(unittest.TestCase):
    def test_plan_accounts_for_every_lane_and_readback(self) -> None:
        plan = comparison_plan(144, ("near", "distant"), (27, 28, 29), 3)
        self.assertEqual(plan["archive_creates"], 48)
        self.assertEqual(plan["peak_scratch_mib"], 1760)
        self.assertEqual(plan["max_written_mib"], 50912)
        self.assertEqual(plan["largest_tuned_window_mib"], 512)
        for params in (
            (8, ("near",), (), 1),
            (1025, ("near",), (), 1),
            (9, ("near",), (26,), 1),
            (9, ("near",), (27, 27), 1),
            (9, ("near", "near"), (), 1),
            (9, (), (), 1),
            (9, ("distant",), (), 0),
        ):
            with self.subTest(params=params), self.assertRaises(ValueError):
                comparison_plan(*params)

    def test_plan_only_does_not_require_binaries_or_storage(self) -> None:
        args = ["comparison", "--file-mib", "144", "--scenario", "near", "--long-window", "28", "--plan-only"]
        output = io.StringIO()
        with patch.object(sys, "argv", args), contextlib.redirect_stdout(output):
            self.assertEqual(main(), 0)
        self.assertEqual(json.loads(output.getvalue())["archive_creates"], 8)

    def test_admission_and_peer_preflight_finish_before_fixture_writes(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            args = [
                "comparison",
                "--file-mib",
                "9",
                "--scenario",
                "near",
                "--scratch-limit-mib",
                "1",
                "--write-limit-mib",
                "2048",
                "--work-root",
                str(root),
                "--output",
                str(root / "result.json"),
                "--flitzzip",
                "flitzzip_cli.exe",
                "--zstd",
                "zstd.exe",
            ]
            module = "tools.run_streaming_dedup_comparison"
            with (
                patch.object(sys, "argv", args),
                patch(f"{module}.executable_path") as executable,
                patch(f"{module}.tool_preflight") as preflight,
                contextlib.redirect_stderr(io.StringIO()),
                self.assertRaises(SystemExit),
            ):
                main()
            executable.assert_not_called()
            preflight.assert_not_called()
            self.assertFalse(list(root.iterdir()))

            args[args.index("--scratch-limit-mib") + 1] = "256"
            with (
                patch.object(sys, "argv", args),
                patch(f"{module}.executable_path", side_effect=lambda name: name),
                patch(f"{module}.shutil.disk_usage", return_value=SimpleNamespace(free=1 << 40)),
                patch(f"{module}.tool_preflight", side_effect=ValueError("unreviewed peer")),
                patch(f"{module}.make_fixture") as fixture,
                self.assertRaisesRegex(ValueError, "unreviewed peer"),
            ):
                main()
            fixture.assert_not_called()
            self.assertFalse(list(root.iterdir()))

    def test_exact_and_near_fixtures_and_deterministic_named_tar(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            near, manifest = make_fixture(root, "near", 1)
            first = (near / "a-first.bin").read_bytes()
            middle = (near / "b-middle.bin").read_bytes()
            self.assertEqual(len(first), MIB)
            self.assertEqual(first, (near / "c-repeat.bin").read_bytes())
            self.assertEqual(sum(a != b for a, b in zip(first, middle, strict=True)), 1)
            distant, distant_manifest = make_fixture(root, "distant", 1)
            self.assertNotEqual(
                distant_manifest[f"{distant.name}/a-first.bin"], distant_manifest[f"{distant.name}/b-middle.bin"]
            )
            tar, duplicate = root / "source.tar", root / "copy.tar"
            make_tar(near, tar)
            make_tar(near, duplicate)
            self.assertEqual(digest(tar), digest(duplicate))
            with tarfile.open(tar, "r") as archive:
                files = {item.name for item in archive if item.isfile()}
            self.assertEqual(files, set(manifest))

    def test_streaming_selected_readback_checks_named_bytes(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source, manifest = make_fixture(root, "near", 1)
            tar = root / "source.tar"
            make_tar(source, tar)
            member = f"{source.name}/c-repeat.bin"
            selected = {member: manifest[member]}
            # A deterministic TAR producer isolates the streaming reader
            # contract without requiring an external compression tool.
            command = [
                sys.executable,
                "-B",
                "-c",
                "import shutil,sys; f=open(sys.argv[1],'rb'); shutil.copyfileobj(f,sys.stdout.buffer)",
                str(tar),
            ]
            output = root / "selected"
            self.assertGreater(restore_peer(command, output, root, manifest, selected, 30), 0)
            verify_restored(output, selected)
            with (output / member).open("r+b") as stream:
                value = stream.read(1)
                stream.seek(0)
                stream.write(bytes([value[0] ^ 1]))
            with self.assertRaisesRegex(RuntimeError, "restored member differs"):
                verify_restored(output, selected)


if __name__ == "__main__":
    unittest.main()
