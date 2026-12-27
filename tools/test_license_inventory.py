"""Negative controls for retained notice bytes and complete vendored-root coverage."""

from __future__ import annotations

import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from tools import license_inventory as inventory


class LicenseInventoryTests(unittest.TestCase):
    """Exercise actual repository manifests and failing copies without fetching dependencies."""

    def test_application_license_archive_and_candidate_notice_relation(self):
        selected = "LICENSES/AGPL-3.0-historical-root.txt"
        canonical = "LICENSES/AGPL-3.0.txt"
        expected = (
            (selected, 34495, "30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237"),
            (canonical, 34523, "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef"),
        )
        for name, extent, digest in expected:
            body = inventory.notice_source(inventory.ROOT, name).read_bytes()
            self.assertEqual(len(body), extent)
            self.assertNotIn(b"\r", body)
            self.assertEqual(hashlib.sha256(body).hexdigest(), digest)
        native = json.loads(inventory.notice_source(inventory.ROOT, inventory.NATIVE).read_text(encoding="utf-8"))
        candidate_path = "resources/licenses/store-candidate-license-notices.json"
        candidate = json.loads(inventory.notice_source(inventory.ROOT, candidate_path).read_text(encoding="utf-8"))
        root_notice = {"title": "FlitzZip", "group": "FlitzZip", "source": selected}
        self.assertEqual(native["notices"][0], root_notice)
        self.assertEqual(candidate["notices"][0], root_notice)
        self.assertEqual(len(native["notices"]), 17)
        self.assertEqual(len(candidate["notices"]), 13)
        self.assertEqual(
            candidate["notices"], [r for r in native["notices"] if not r["source"].startswith("third_party/wimlib/")]
        )

    def test_native_component_notices_preserve_exact_source_blocks(self):
        manifest = json.loads(inventory.notice_source(inventory.ROOT, inventory.NATIVE).read_text(encoding="utf-8"))
        specs = (
            (
                "miniz",
                "miniz component notices",
                "miniz 3.1.2 component copyright and license notices",
                "https://github.com/richgel999/miniz/tree/77d0dce8627735138c51770d1799a1ef48f2117d",
                "third_party/miniz/LICENSE",
                10,
                "The descriptive miniz.h introduction refers to the Unlicense; its complete legal text is retained "
                "below. The separate PNG attribution is retained in full.",
            ),
            (
                "lhasa",
                "Lhasa component notices",
                "Lhasa 0.6.0 component copyright and license notices",
                "https://github.com/fragglet/lhasa/tree/75ed83559f23e9538e0045c62f53f77ab03d03d6",
                "third_party/lhasa/COPYING.md",
                38,
                "The local lhasa_compat.h ISC notice is retained exactly; this inventory does not make a new ownership "
                "or license grant.",
            ),
            (
                "lz4",
                "LZ4 component notices",
                "LZ4 1.12.0 component copyright and license notices",
                "https://github.com/lz4/lz4/tree/36f36d0f3e59668936da3d2b3a48e85cd1613062",
                "third_party/lz4/LICENSE",
                2,
                "The direct LZ4 library C/header are present; the GPL command-line tool and extra\n"
                "upstream library components are not part of this vendored source roster.",
            ),
        )
        for component, manifest_title, title, source, umbrella, count, extra in specs:
            with self.subTest(component=component):
                base = inventory.ROOT / "third_party" / component
                paths = sorted(
                    (path for path in base.rglob("*") if path.suffix in {".c", ".h", ".cpp", ".hpp", ".inc"}),
                    key=lambda path: path.relative_to(inventory.ROOT).as_posix(),
                )
                self.assertEqual(len(paths), count)
                blocks = {}
                for path in paths:
                    relative = path.relative_to(inventory.ROOT).as_posix()
                    raw = inventory.notice_source(inventory.ROOT, relative).read_bytes()
                    self.assertLessEqual(len(raw), 16 * 1024 * 1024)
                    self.assertNotIn(b"\r", raw)
                    body = raw.decode("utf-8")
                    for match in re.finditer(r"/\*[\s\S]*?\*/", body):
                        block = match.group()
                        if component == "miniz":
                            is_notice = (
                                "Permission is hereby granted" in block
                                or "This is free and unencumbered software released into the public domain." in block
                                or "Simple PNG writer function by Alex Evans, 2011. Released into the public domain:"
                                in block
                            )
                        elif component == "lhasa":
                            is_notice = (
                                "Copyright (c)" in block
                                and "Permission to use, copy, modify, and/or distribute this software" in block
                            )
                        else:
                            is_notice = (
                                "Copyright (c) Yann Collet. All rights reserved." in block
                                and "BSD 2-Clause License" in block
                                and "Redistributions in binary form must reproduce" in block
                            )
                        if is_notice:
                            start = body.count("\n", 0, match.start()) + 1
                            end = start + block.count("\n")
                            blocks.setdefault(block, []).append((relative, start, end))
                self.assertEqual(len(blocks), 2 if component == "lz4" else 4)
                lines = (
                    f"{title}\n\nSource: {source}\n"
                    f"See also: {umbrella} (unchanged upstream umbrella license).\n\n"
                    "Exact notice blocks retained in the current vendored library C/header sources.\n"
                    "A block is printed once for all listed locations with byte-identical LF text.\n"
                    "This inventory includes headers and optional library portions; it is not proof\n"
                    "that every listed source contributes code to the linked executable.\n"
                    f"{extra}\n"
                )
                for block, locations in sorted(blocks.items(), key=lambda item: min(item[1])):
                    lines += "\nSource locations:\n"
                    lines += "\n".join(f"  {path}:{start}-{end}" for path, start, end in sorted(locations))
                    lines += f"\n\n{block}\n"
                notice = f"third_party/{component}/COMPONENT-NOTICES.txt"
                self.assertEqual(inventory.notice_source(inventory.ROOT, notice).read_bytes(), lines.encode("utf-8"))
                self.assertEqual(
                    [row for row in manifest["notices"] if row["title"] == manifest_title],
                    [{"title": manifest_title, "group": "Other", "source": notice}],
                )

    def test_zstd_component_notice_evidence_and_exact_local_spans(self):
        """Check retained exact notices and source evidence, without fetching or compiling upstream."""
        name = "third_party/zstd/COMPONENT-NOTICES-SOURCES.json"
        raw = inventory.notice_source(inventory.ROOT, name).read_bytes()
        self.assertIn(
            (len(raw), hashlib.sha256(raw).hexdigest()),
            {
                (37550, "20397d37fd026763d08b3a589dd6b932c1b8a35457592d55f4f350f38d67108e"),
                (37551, "9e776ec79ba614203485bec0aa8fda0fd2fb981e0f2fd5d029e1a8c2b1d537fb"),
            },
        )
        evidence = json.loads(raw)
        self.assertEqual(evidence["schema"], "flitzzip-zstd-component-notice-source-evidence/1")
        self.assertEqual(
            evidence["publisher"],
            {
                "repository": "meta/zstd",
                "version": "1.5.7",
                "commit": "f8745da6ff1ad1e7bab384bd1f9d742439278e99",
                "tree": "1a3cb277e9b9b37b01811a3c65f6c25d46a8f241",
            },
        )
        library = inventory.notice_source(inventory.ROOT, evidence["scope"]["cmake"]).read_bytes()
        self.assertEqual(hashlib.sha256(library).hexdigest(), evidence["scope"]["cmakeSha256"])
        roles = {row["path"]: row for row in evidence["sourceRoles"]}
        self.assertEqual(len(evidence["sourceRoles"]), 86)
        self.assertEqual(len(roles), 86)
        self.assertEqual(sum(row["bytes"] for row in roles.values()), 3165448)
        for path, row in roles.items():
            self.assertRegex(
                path,
                r"^(?:lib/(?:common|compress|decompress|dictBuilder|legacy)/[^/]+\.[ch]|"
                r"lib/[^/]+\.h|build/VS2010/libzstd-dll/libzstd-dll\.rc)$",
            )
            self.assertGreater(row["bytes"], 0)
            self.assertRegex(row["sha256"], r"^[0-9a-f]{64}$")
            self.assertRegex(row["gitSha1"], r"^[0-9a-f]{40}$")
            self.assertRegex(row["gitSha256"], r"^[0-9a-f]{64}$")
        notice_paths = (
            "third_party/zstd/COMPONENT-NOTICES-1.txt",
            "third_party/zstd/COMPONENT-NOTICES-2.txt",
        )
        self.assertEqual(tuple(row["path"] for row in evidence["noticeFiles"]), notice_paths)
        bodies = []
        for row in evidence["noticeFiles"]:
            body = inventory.notice_source(inventory.ROOT, row["path"]).read_bytes()
            self.assertNotIn(b"\r", body)
            self.assertEqual(len(body), row["bytes"])
            self.assertEqual(hashlib.sha256(body).hexdigest(), row["sha256"])
            frame = f"blob {len(body)}\0".encode("ascii") + body
            self.assertEqual(hashlib.sha256(frame).hexdigest(), row["gitSha256"])
            bodies.append(body)
        self.assertEqual(len(evidence["blocks"]), 57)
        ends = {1: 0, 2: 0}
        locations = set()
        covered = set()
        digests = set()
        for block in evidence["blocks"]:
            part = block["part"]
            self.assertIn(part, ends)
            offset, extent = block["offset"], block["bytes"]
            self.assertGreaterEqual(offset, ends[part])
            self.assertGreater(extent, 0)
            self.assertLessEqual(offset + extent, len(bodies[part - 1]))
            piece = bodies[part - 1][offset : offset + extent]
            self.assertEqual(hashlib.sha256(piece).hexdigest(), block["sha256"])
            self.assertNotIn(block["sha256"], digests)
            digests.add(block["sha256"])
            ends[part] = offset + extent
            self.assertTrue(block["locations"])
            for path, first, last, start, end in block["locations"]:
                self.assertIn(path, roles)
                self.assertGreaterEqual(first, 1)
                self.assertEqual(last - first, piece.count(b"\n"))
                self.assertGreaterEqual(start, 0)
                self.assertEqual(end - start, extent)
                self.assertLessEqual(end, roles[path]["bytes"])
                location = (path, start, end)
                self.assertNotIn(location, locations)
                locations.add(location)
                covered.add(path)
        self.assertEqual(len(locations), 154)
        self.assertEqual(covered, set(roles))
        manifest = json.loads(inventory.notice_source(inventory.ROOT, inventory.NATIVE).read_text(encoding="utf-8"))
        for part, path in enumerate(notice_paths, 1):
            self.assertEqual(
                [row for row in manifest["notices"] if row["source"] == path],
                [{"title": f"Zstandard component notices ({part} of 2)", "group": "Other", "source": path}],
            )
        # Independent copyright conditions, not only the umbrella Meta notice.
        joined = b"".join(bodies)
        self.assertIn(b"Copyright (c) 2003-2008 Yuta Mori All Rights Reserved.", joined)
        self.assertIn(b"Copyright (c) 2016 Tino Reichardt", joined)
        self.assertIn(b"Copyright (C) 2013-2015, Yann Collet.", joined)
        self.assertIn(b"Permission is hereby granted, free of charge", joined)

    def test_imported_notice_versions_and_license_sources_stay_in_sync(self):
        """Exercise the actual title/generation functions with future and invalid metadata."""
        shell = shutil.which("powershell") or shutil.which("pwsh")
        if shell is None:
            self.skipTest("PowerShell is required for native notice-generation contracts")
        script = r"""param([string]$SourceRoot, [string]$FixtureRoot)
$ErrorActionPreference = 'Stop'
$tokens = $null
$parseErrors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile(
    (Join-Path $SourceRoot 'tools/verify_license_notices.ps1'), [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -ne 0) { throw 'Notice validator source failed to parse.' }
foreach ($name in @('Get-ImportedLicenseNoticeTitle', 'Test-LicenseNoticeGeneration')) {
    $definitions = @($ast.FindAll({ param($node)
        $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -ceq $name
    }, $true))
    if ($definitions.Count -ne 1) { throw 'Expected one actual notice function.' }
    . ([scriptblock]::Create($definitions[0].Extent.Text))
}
$repo = $FixtureRoot
$manifestPath = Join-Path $repo 'resources/licenses/license-notices.json'
$generatorPath = Join-Path $SourceRoot 'tools/generate_license_notices_header.ps1'
Test-LicenseNoticeGeneration
"""
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.copy_sources(root)
            metadata_path = root / "third_party/lz4/upstream.json"
            metadata = json.loads((inventory.ROOT / "third_party/lz4/upstream.json").read_text())
            notices_path = root / inventory.NATIVE
            original = json.loads(notices_path.read_text())
            runner = root / "notice-contract.ps1"
            runner.write_text(script, encoding="utf-8")
            current_notice = next(row for row in original["notices"] if row["source"] == "third_party/lz4/LICENSE")
            cases = [
                (metadata["version"], current_notice["title"], current_notice["source"], False, ""),
                ("1.11.1", "LZ4 1.11.1", "third_party/lz4/LICENSE", False, ""),
                ("42.3.567", "LZ4 42.3.567", "third_party/lz4/LICENSE", False, ""),
                ("42.3.567", "LZ4 1.11.1", "third_party/lz4/LICENSE", False, "missing required notice"),
                ("1.11.1", "LZ4 1.11.1", "third_party/bzip2/LICENSE", False, "uniquely identify"),
                ("1.11.1", "LZ4 1.11.1", "third_party/lz4/LICENSE", True, "uniquely identify"),
                (["1.11.1"], "LZ4 1.11.1", "third_party/lz4/LICENSE", False, "canonical component"),
                ("../1.11.1", "LZ4 1.11.1", "third_party/lz4/LICENSE", False, "canonical component"),
            ]
            for version, title, source, duplicate, failure in cases:
                with self.subTest(version=version, source=source, duplicate=duplicate):
                    metadata_path.write_text(json.dumps({**metadata, "version": version}), encoding="utf-8")
                    notices = json.loads(json.dumps(original))
                    entry = next(row for row in notices["notices"] if row["source"] == "third_party/lz4/LICENSE")
                    entry.update(title=title, source=source)
                    if duplicate:
                        notices["notices"].append(dict(entry))
                    notices_path.write_text(json.dumps(notices), encoding="utf-8")
                    result = subprocess.run(
                        [
                            shell,
                            "-NoProfile",
                            "-ExecutionPolicy",
                            "Bypass",
                            "-File",
                            str(runner),
                            "-SourceRoot",
                            str(inventory.ROOT),
                            "-FixtureRoot",
                            str(root),
                        ],
                        check=False,
                        capture_output=True,
                        text=True,
                        timeout=60,
                    )
                    if failure:
                        self.assertNotEqual(result.returncode, 0)
                        self.assertIn(failure, result.stdout + result.stderr)
                    else:
                        self.assertEqual(result.returncode, 0, result.stderr)

            metadata_path.write_text(json.dumps(metadata), encoding="utf-8")
            for title, group in (("flitzzip", "FlitzZip"), ("Other case alias", "other")):
                with self.subTest(title=title, group=group):
                    notices = json.loads(json.dumps(original))
                    notices["notices"].append(
                        {"title": title, "group": group, "source": original["notices"][0]["source"]}
                    )
                    notices_path.write_text(json.dumps(notices), encoding="utf-8")
                    result = subprocess.run(
                        [
                            shell,
                            "-NoProfile",
                            "-ExecutionPolicy",
                            "Bypass",
                            "-File",
                            str(runner),
                            "-SourceRoot",
                            str(inventory.ROOT),
                            "-FixtureRoot",
                            str(root),
                        ],
                        check=False,
                        capture_output=True,
                        text=True,
                        timeout=60,
                    )
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("Every non-application license notice", result.stdout + result.stderr)

    # Purpose: Reject redirected notice sources even when their targets stay inside the owned fixture repository.
    # Inputs: A real Windows junction or POSIX directory link leading to an otherwise valid text file.
    # Outputs: Admission rejects the redirect; cleanup removes only the owned link and leaves its target intact.
    def test_notice_source_reparse_boundary(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            target, link = root / "notice-target", root / "notice-link"
            target.mkdir()
            (target / "NOTICE.txt").write_text("owned notice fixture", encoding="utf-8")
            if os.name == "nt":
                subprocess.run(
                    ["cmd.exe", "/d", "/c", "mklink", "/J", str(link), str(target)],
                    check=True,
                    capture_output=True,
                    timeout=30,
                )
            else:
                link.symlink_to(target, target_is_directory=True)
            try:
                with self.assertRaisesRegex(ValueError, "reparse point"):
                    inventory.notice_source(root, "notice-link/NOTICE.txt")
            finally:
                if os.name == "nt":
                    link.rmdir()
                else:
                    link.unlink()
            self.assertEqual((target / "NOTICE.txt").read_text(), "owned notice fixture")

    # Purpose: Require unique, attributed development notices rather than accepting duplicated provenance claims.
    # Inputs: A real-manifest fixture with one repeated development-notice record.
    # Outputs: Audit rejects the ambiguity before making a coverage claim.
    def test_duplicate_development_notice_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.copy_sources(root)
            path = root / inventory.DEVELOPMENT
            manifest = json.loads(path.read_text())
            manifest["notices"].append(dict(manifest["notices"][0]))
            path.write_text(json.dumps(manifest), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "unique sources"):
                inventory.audit(root)

    # Purpose: Verify the actual inventory entry point preserves its legal and release-qualification limitations.
    # Inputs: Repository notices and real CLI invocation; no third-party runtime is installed or executed.
    # Outputs: Successful JSON reports notice coverage without claiming legal clearance or release verification.
    def test_real_cli_retains_qualification_limits(self):
        root = Path(__file__).resolve().parents[1]
        result = subprocess.run(
            [sys.executable, "-m", "tools.license_inventory"],
            cwd=root,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        record = json.loads(result.stdout)
        self.assertTrue(record["coverage_passed"])
        self.assertFalse(record["legal_clearance_claimed"])
        self.assertFalse(record["release_source_and_rebuild_verified"])

    @staticmethod
    def copy_sources(root: Path):
        """Purpose: Build a minimal fixture from real manifests. Inputs: Temp root. Outputs: Copied notice sources."""
        for manifest in (inventory.NATIVE, inventory.DEVELOPMENT):
            path = root / manifest
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(inventory.ROOT / manifest, path)
            for row in json.loads(path.read_text(encoding="utf-8"))["notices"]:
                target = root / row["source"]
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(inventory.ROOT / row["source"], target)

    def test_real_inventory_and_no_legal_overclaim(self):
        """Purpose: Verify coverage honestly. Inputs: Actual manifests. Outputs: Coverage without clearance claim."""
        result = inventory.audit()
        self.assertTrue(result["coverage_passed"])
        self.assertFalse(result["legal_clearance_claimed"])
        self.assertFalse(result["release_source_and_rebuild_verified"])
        self.assertIn("wimlib", result["native_dependency_roots"])

    def test_unknown_dependency_missing_notice_and_mutation(self):
        """Purpose: Reject incomplete/altered notice sets. Inputs: Real-source fixture. Outputs: Expected failures."""
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            self.copy_sources(root)
            new = root / "third_party/unreviewed"
            new.mkdir()
            with self.assertRaisesRegex(ValueError, "Unreviewed"):
                inventory.audit(root)
            new.rmdir()
            notice = root / "docs/licenses/Crawl4AI-0.9.5.txt"
            notice.write_text("Apache-2.0 only; attribution omitted", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "differs"):
                inventory.audit(root)
            notice.unlink()
            with self.assertRaisesRegex(ValueError, "absent"):
                inventory.audit(root)

    def test_unlisted_adapted_notice_and_path_escape(self):
        """Purpose: Require provenance for new adaptations. Inputs: Extra notice/unsafe paths. Outputs: Rejection."""
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            self.copy_sources(root)
            (root / "third_party/notices/unknown.txt").write_text("MIT", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "adapted-tool"):
                inventory.audit(root)
        for name in ("../LICENSE", "/LICENSE", "C:/LICENSE", "docs\\license"):
            with self.assertRaises(ValueError):
                inventory.notice_source(inventory.ROOT, name)


if __name__ == "__main__":
    unittest.main()
