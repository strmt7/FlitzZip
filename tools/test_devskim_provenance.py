"""Offline regression tests for package identity and download-budget consistency."""

import hashlib
import io
import json
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

from tools import devskim_provenance as provenance


# Purpose: Validate metadata admission and exact identity without network or SDK installation.
# Inputs: Tiny temporary packages and copied canonical metadata.
# Outputs: unittest assertions; no downloaded or executable files are needed.
class ProvenanceTests(unittest.TestCase):
    # Purpose: Qualify the hosted environment-output entry point against its reviewed canonical package pin.
    # Inputs: Real CLI with --emit-env and the repository manifest; no download or scanner execution occurs.
    # Outputs: The exact four-line environment contract is emitted successfully without additional text.
    def test_real_cli_emits_reviewed_environment(self):
        root = Path(__file__).resolve().parents[1]
        result = subprocess.run(
            [sys.executable, "-m", "tools.devskim_provenance", "--emit-env"],
            cwd=root,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, provenance.environment_lines(provenance.read_manifest()))

    # Purpose: Require actual package hashing before the CLI can report successful artifact verification.
    # Inputs: A tiny owned package, matching test pin and a subsequently substituted byte.
    # Outputs: The admitted package produces success; replacement bytes fail through the same verifier.
    def test_package_cli_checks_bytes_before_success(self):
        with tempfile.TemporaryDirectory() as temporary:
            package = Path(temporary) / "fixture.nupkg"
            payload = b"owned nonexecutable provenance fixture"
            package.write_bytes(payload)
            pin = {"nupkg_bytes": len(payload), "nupkg_sha256": hashlib.sha256(payload).hexdigest().upper()}
            output = io.StringIO()
            with (
                patch.object(provenance, "read_manifest", return_value=pin),
                patch.object(sys, "argv", ["devskim_provenance", "--package", str(package)]),
                redirect_stdout(output),
            ):
                self.assertEqual(provenance.main(), 0)
                self.assertIn("size and SHA-256 verified", output.getvalue())
                package.write_bytes(payload[:-1] + b"!")
                with self.assertRaises(ValueError):
                    provenance.main()

    # Purpose: Reject malformed/injectable versions, digests, sizes, schemas, and extra fields.
    # Inputs: One mutated canonical field per case. Outputs: ValueError for each invalid pin.
    def test_invalid_manifest(self):
        baseline = provenance.read_manifest()
        cases = [
            {"version": "1.0.100\nINJECT=value"},
            {"version": "1.0.100-beta"},
            {"version": "../1.0.100"},
            {"nupkg_sha256": "a" * 64},
            {"nupkg_sha256": "G" * 64},
            {"nupkg_sha256": None},
            {"nupkg_bytes": True},
            {"nupkg_bytes": 0},
            {"nupkg_bytes": provenance.MAX_PACKAGE_BYTES + 1},
            {"schema_version": True},
            {"schema_version": 2},
            {"extra": "unexpected"},
        ]
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "pin.json"
            for change in cases:
                with self.subTest(change=change):
                    path.write_text(json.dumps(baseline | change))
                    with self.assertRaises(ValueError):
                        provenance.read_manifest(path)

    # Purpose: Prevent an unbounded or non-object metadata file from reaching CI outputs.
    # Inputs: Oversized, truncated, or wrong-shaped JSON. Outputs: Rejected metadata.
    def test_manifest_input_bounds(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "pin.json"
            duplicate = (
                json.dumps(provenance.read_manifest())
                .replace('"schema_version": 1', '"schema_version": 2, "schema_version": 1')
                .encode()
            )
            for payload in [b" " * (provenance.MAX_MANIFEST_BYTES + 1), b"{", b"[]", b"null", duplicate]:
                path.write_bytes(payload)
                with self.assertRaises(ValueError):
                    provenance.read_manifest(path)

    # Purpose: Keep curl's limit identical to the official verified package's exact size.
    # Inputs: Canonical manifest and production workflow. Outputs: Pin-to-command consistency.
    def test_production_download_contract(self):
        pin = provenance.read_manifest()
        self.assertEqual(pin["version"], "1.0.100")
        self.assertEqual(pin["nupkg_bytes"], 58204542)
        output = provenance.environment_lines(pin)
        self.assertEqual(len(output.splitlines()), 3)
        self.assertIn("DEVSKIM_NUPKG_BYTES=58204542\n", output)
        workflow = (provenance.MANIFEST.parents[1] / "workflows" / "security-code-scanning.yml").read_text()
        for required in [
            'python -m tools.devskim_provenance --emit-env >> "$GITHUB_ENV"',
            '--max-filesize "$DEVSKIM_NUPKG_BYTES"',
            'python -m tools.devskim_provenance --package "$package"',
            '--configfile "$feed/NuGet.Config"',
            'ET.SubElement(ET.SubElement(config, "fallbackPackageFolders"), "clear")',
            'NUGET_PACKAGES="$cache" "$dotnet" tool install --tool-path "$RUNNER_TEMP/devskim"',
            'mkdir "$cache"',
            "--disable-supression --skip-excerpts",
        ]:
            self.assertIn(required, workflow)

        # The installed SDK must actually be selected. setup-dotnet alone
        # can leave the muxer selecting a newer preinstalled SDK. Check
        # the closed private context, exact version probes and one fixed
        # local-feed install, without executing any of these commands.
        start = workflow.index("      - name: Download and install verified DevSkim package")
        end = workflow.index("      - name: Run DevSkim", start)
        install_step = workflow[start:end]
        install = 'NUGET_PACKAGES="$cache" "$dotnet" tool install --tool-path "$RUNNER_TEMP/devskim"'
        for required in (
            'context="$RUNNER_TEMP/devskim-sdk-context"',
            "dotnet=/usr/share/dotnet/dotnet",
            'os.environ.get("DEVSKIM_NUPKG_SHA256") == known.NUPKG_SHA.upper()',
            '{"sdk":{"version":"10.0.405","rollForward":"disable","allowPrerelease":false}}',
            '>"$context/global.json"',
            'known.run("sdk-version", [dotnet, "--version"], context, env, commands, 30)',
            'need(out == b"10.0.405\\n")',
            "need(not err)",
            "need(identity() == before)",
            "need(len(commands) == 1)",
            "DEVSKIM_SDK_SELECTION state=HOLD phase={probe_phase} predicate={failure}",
            "identity-file-dotnet-lstat",
            "identity-file-dotnet-path",
            "identity-file-dotnet-regular",
            "identity-file-dotnet-links",
            "identity-file-dotnet-mode",
            "identity-file-dotnet-extent",
            "read_local(previous, 16384, True)",
            'ET.SubElement(sources, "clear")',
            'ET.SubElement(sources, "add", key="verified", value=str(feed))',
            '--configfile "$feed/NuGet.Config"',
            "--framework net10.0",
            'Microsoft.CST.DevSkim.CLI --version "$DEVSKIM_VERSION"',
            '(cd "$context"',
        ):
            self.assertIn(required, install_step)
        self.assertLess(install_step.index('need(out == b"10.0.405\\n")'), install_step.index("need(not err)"))
        self.assertLess(install_step.index("need(not err)"), install_step.index("need(identity() == before)"))
        self.assertLess(
            install_step.index("need(identity() == before)"), install_step.index("need(len(commands) == 1)")
        )
        self.assertEqual(install_step.count("tool install"), 1)
        self.assertEqual(install_step.count("curl "), 1)
        self.assertNotIn('os.environ.get("DEVSKIM_NUPKG_SHA256") == known.NUPKG_SHA)', install_step)
        self.assertNotIn("--global", install_step)
        self.assertNotIn("--add-source", install_step)
        self.assertNotIn('NUGET_PACKAGES="$cache" dotnet tool install', install_step)
        self.assertLess(install_step.index("observe_sdk pre"), install_step.index(install))
        self.assertLess(install_step.index(install), install_step.index("observe_sdk post"))

    # Purpose: Detect truncation, growth and same-size corruption in the exact install package.
    # Inputs: Tiny known payload and matching digest. Outputs: Success only for original bytes.
    def test_package_identity(self):
        payload = b"synthetic package identity control"
        pin = {"nupkg_bytes": len(payload), "nupkg_sha256": hashlib.sha256(payload).hexdigest().upper()}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "package.nupkg"
            path.write_bytes(payload)
            provenance.verify_package(path, pin)
            for changed in [payload[:-1], payload + b"x", b"x" + payload[1:]]:
                path.write_bytes(changed)
                with self.assertRaises(ValueError):
                    provenance.verify_package(path, pin)

    # Purpose: Exercise the streaming boundary around the hash reader's one-MiB chunk.
    # Inputs: Generated payload sizes immediately below, at and above one MiB.
    # Outputs: Exact valid packages pass and an additional byte always fails.
    def test_stream_chunk_boundary(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "package.nupkg"
            for size in [1024 * 1024 - 1, 1024 * 1024, 1024 * 1024 + 1]:
                payload = b"x" * size
                pin = {"nupkg_bytes": size, "nupkg_sha256": hashlib.sha256(payload).hexdigest().upper()}
                path.write_bytes(payload)
                provenance.verify_package(path, pin)
                path.write_bytes(payload + b"x")
                with self.assertRaises(ValueError):
                    provenance.verify_package(path, pin)


if __name__ == "__main__":
    unittest.main()
