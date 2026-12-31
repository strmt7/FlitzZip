"""Real-file build transaction regressions; fixture outputs are never benchmark evidence."""

from __future__ import annotations

import builtins
import copy
import hashlib
import io
import json
import os
import runpy
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

from tools import native_build_receipt as receipt
from tools import test_native_build_provenance as input_fixtures
from tools.executable_path import executable_path
from tools.native_build_provenance import canonical


class RuntimeCrossBindingTests(unittest.TestCase):
    """In-memory receipt tests only: no compiler, checkout, filesystem fixtures or installer."""

    root = Path("D:/fixture")
    prefix = "build/Release/"
    manifest = prefix + "flitzzip-runtime-dependencies.json"

    def setUp(self):
        self.rows = []
        self.files = {self.prefix + "flitzzip-native-executables.json": b"declaration"}
        self.targets = {}
        for name in ("FlitzZip", "flitzzip_cli", "flitzzip_tests"):
            self.targets[name] = self.prefix + name + ".exe"
            self.files[self.targets[name]] = name.encode("ascii")
        for name in ("libzstd.dll", "libwim-15.dll", "flitzzip_hip_kernels.dll"):
            payload = name.encode("ascii")
            self.files[self.prefix + name] = payload
            self.rows.append({"name": name, "sha256": hashlib.sha256(payload).hexdigest()})
        self.set_manifest(self.rows)
        self.parsed = None
        self.size_delta = 0
        self.enterContext(patch.object(receipt, "executable_inventory", return_value=self.targets))
        self.matches = self.enterContext(patch.object(Path, "glob", return_value=[]))
        self.enterContext(patch.object(receipt, "input_path", side_effect=self.locate))
        self.hashed = self.enterContext(
            patch.object(receipt, "file_digest", side_effect=lambda f: hashlib.sha256(self.files[f.key]).hexdigest())
        )

    def set_manifest(self, rows):
        self.files[self.manifest] = canonical({"packaged_runtime_files": rows}) + b"\n"

    def locate(self, root, name):
        self.assertEqual(root, self.root)
        data = self.parsed if name == self.manifest and self.parsed is not None else self.files[name]
        file = Mock(key=name)
        file.stat.return_value.st_size = len(data) + (self.size_delta if name == self.manifest else 0)
        file.read_bytes.return_value = data
        file.open.side_effect = lambda mode: io.BytesIO(data)
        return file

    def snapshot(self):
        return receipt.capture_outputs(self.root, "Release")

    def test_exact_common_and_gpu_sets_preserve_output_inventory(self):
        for count in (1, 2, 3):
            self.set_manifest(self.rows[:count])
            expected = {self.manifest, self.prefix + "flitzzip-native-executables.json", *self.targets.values()}
            expected.update(self.prefix + row["name"] for row in self.rows[:count])
            self.assertEqual(self.snapshot(), {key: hashlib.sha256(self.files[key]).hexdigest() for key in expected})
        # Other build DLLs are still evidence, not permission to install them.
        extra = self.prefix + "test-support.dll"
        self.files[extra] = b"test-only"
        self.matches.return_value = [self.root / extra]
        self.assertEqual(self.snapshot()[extra], hashlib.sha256(b"test-only").hexdigest())

    def test_same_length_mutation_in_each_declared_member(self):
        for row in self.rows:
            key = self.prefix + row["name"]
            data = self.files[key]
            self.files[key] = bytes([data[0] ^ 1]) + data[1:]
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "changed"):
                self.snapshot()
            self.files[key] = data

    def test_raw_manifest_matches_parsed_observation(self):
        self.parsed = self.files[self.manifest]
        self.files[self.manifest] = self.parsed[:-1] + b" "
        with self.assertRaisesRegex(ValueError, "changed"):
            self.snapshot()

    def test_bounds_checked_before_dll_hashing(self):
        for delta in (-1, 1):
            self.size_delta = delta
            with self.subTest(delta=delta), self.assertRaisesRegex(ValueError, "changed"):
                self.snapshot()
        self.size_delta = 0
        self.set_manifest([{"name": f"library-{i}.dll"} for i in range(254)])
        with self.assertRaisesRegex(ValueError, "output inventory exceeds"):
            self.snapshot()
        self.hashed.assert_not_called()

    def test_missing_ambiguous_or_malformed_claim_fails_before_output_hashing(self):
        first = self.rows[0]
        self.files[self.prefix + "Libzstd.dll"] = self.files[self.prefix + first["name"]]
        for rows in (
            [{"name": first["name"]}],
            [first, first],
            [first, {**first, "name": "Libzstd.dll"}],
            [{**first, "Name": "other.dll"}],
            [{**first, "SHA256": first["sha256"]}],
            *[[{**first, "sha256": value}] for value in (None, True, 3, [], "a" * 63, "A" * 64, "f" * 64 + "\n")],
        ):
            self.set_manifest(rows)
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                self.snapshot()
        self.hashed.assert_not_called()

    def test_alias_and_duplicate_json_fields(self):
        raw = self.files[self.manifest]
        for added in (b'"Packaged_runtime_files":[],', b'"packaged_runtime_files":[],'):
            self.files[self.manifest] = b"{" + added + raw[1:]
            with self.subTest(added=added), self.assertRaises(ValueError):
                self.snapshot()
        self.files[self.manifest] = raw
        self.files[self.prefix + "Libzstd.dll"] = self.files[self.prefix + "libzstd.dll"]
        self.matches.return_value = [self.root / self.prefix / "Libzstd.dll"]
        with self.assertRaises(ValueError):
            self.snapshot()
        self.hashed.assert_not_called()

    def test_coherent_replacement_changes_both_hashes_and_does_not_inherit_the_prior_receipt(self):
        old = self.snapshot()
        member = self.prefix + "libwim-15.dll"
        self.files[member] += b":new-certificate-bytes"
        with self.assertRaisesRegex(ValueError, "changed"):
            self.snapshot()
        self.rows[1]["sha256"] = hashlib.sha256(self.files[member]).hexdigest()
        self.set_manifest(self.rows)
        new = self.snapshot()
        self.assertEqual({key for key, digest in old.items() if new[key] != digest}, {self.manifest, member})
        recipe = {"configuration": "Release", "FLITZZIP_ENABLE_HIP": "ON"}
        cache = {"FLITZZIP_DEVELOPER_PWSH": "D:/fixture/pwsh.exe"}
        previous = {
            "transaction_id": "unit",
            "status": "successful",
            "recipe": recipe,
            "schema_version": receipt.RECEIPT_SCHEMA_VERSION,
            "inputs": {},
            "outputs_sha256": old,
        }
        state = {
            "transaction_id": "unit",
            "status": "successful",
            "receipt_sha256": "a" * 64,
            "developer_pwsh_path_sha256": hashlib.sha256(b"D:/fixture/pwsh.exe").hexdigest(),
        }
        self.files[f"build/{receipt.LOCK}"] = b""
        self.files[f"build/{receipt.RECEIPT}"] = canonical(previous)
        self.files[f"build/{receipt.TRANSACTION}"] = canonical(state)
        with (
            patch.object(receipt, "validate_receipt", return_value=state["receipt_sha256"]),
            patch.object(receipt, "configured_recipe", return_value=(recipe, cache)),
            patch.object(receipt, "capture_inputs", return_value={}),
            self.assertRaisesRegex(ValueError, "inputs or outputs changed"),
        ):
            receipt.validate_current(self.root, "Release", True)

    def test_prepare_requests_clean_but_finish_cannot_publish_inconsistent_bytes(self):
        recipe = {"configuration": "Release", "FLITZZIP_ENABLE_HIP": "ON"}
        inputs = {"inputs_sha256": "a" * 64}
        prior = {
            "recipe": recipe,
            "inputs": inputs,
            "toolchain": {},
            "outputs_sha256": self.snapshot(),
            "status": "successful",
            "kind": receipt.RECEIPT_KIND,
        }
        self.files[f"build/{receipt.RECEIPT}"] = canonical(prior)
        self.files[self.prefix + "libwim-15.dll"] = b"stale"
        state = {"configuration": "Release", "inputs": inputs}
        cache = {"FLITZZIP_DEVELOPER_PWSH": "D:/fixture/pwsh.exe"}
        with (
            patch.object(Path, "exists", return_value=True),
            patch.object(receipt, "pending", return_value=state),
            patch.object(receipt, "configured_recipe", return_value=(recipe, cache)),
            patch.object(receipt, "observe_toolchain", return_value={}),
            patch.object(receipt, "capture_inputs", return_value=inputs),
            patch.object(receipt, "validate_receipt"),
            patch.object(receipt, "publish") as publish,
        ):
            self.assertTrue(receipt.prepare(self.root, "owner", self.root)["clean_first_required"])
            publish.assert_called_once_with(self.root, receipt.TRANSACTION, state)
            publish.reset_mock()
            with self.assertRaisesRegex(ValueError, "changed"):
                receipt.finish(self.root, "owner", self.root, True)
            publish.assert_not_called()


class NativeBuildReceiptTests(unittest.TestCase):
    # Purpose: Add isolated CMake/compiler/output bytes without executing a compiler or touching host software.
    # Inputs: Private Git fixture. Outputs: Actual production-reader metadata and bounded nonexecutable artifacts.
    def setUp(self):
        input_fixtures.NativeBuildInputsTests.setUp(self)
        self.configure_fixture()

    # Purpose: Populate a private fixture for both Python and PowerShell consumer regressions.
    # Inputs: Existing test checkout root.
    # Outputs: Nonexecutable output/compiler fixtures, never measurements.
    def configure_fixture(self):
        self.build = self.root / "build"
        self.build.mkdir(exist_ok=True)
        (self.build / receipt.LOCK).write_bytes(b"")
        self.compiler = self.root / "private compiler"
        self.compiler.mkdir()
        for name in ("cl.exe", "c1xx.dll", "c2.dll", "cmake.exe"):
            (self.compiler / name).write_bytes(name.encode("ascii"))
        self.cmake = self.compiler / "cmake.exe"
        self.abi_header = self.root / "share/cmake-4.4/Modules/CMakeCompilerABI.h"
        self.abi_header.parent.mkdir(parents=True)
        self.abi_header.write_bytes(b"bounded nonexecutable compiler ABI fixture")
        self.cache = {key: "" for key in receipt.RECIPE_KEYS}
        self.cache.update(
            CMAKE_GENERATOR="Visual Studio 18 2026",
            CMAKE_GENERATOR_PLATFORM="x64",
            FLITZZIP_ENABLE_HIP="OFF",
            FLITZZIP_HIP_ARCH="gfx1201",
            FLITZZIP_PACKAGE_VERSION="0.8.0",
            FLITZZIP_MSI_INSTALL_SCOPE="perMachine",
            FLITZZIP_BUILD_GUI="ON",
            FLITZZIP_BUILD_TESTS="ON",
            FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE="OFF",
            FLITZZIP_BUILD_CPU_RESEARCH="OFF",
            CMAKE_CACHE_MAJOR_VERSION="4",
            CMAKE_CACHE_MINOR_VERSION="4",
            CMAKE_CACHE_PATCH_VERSION="3",
        )
        self.write_cache()
        probe = self.build / "CMakeFiles/4.4.3/CMakeCXXCompiler.cmake"
        probe.parent.mkdir(parents=True)
        probe.write_text(
            f'set(CMAKE_CXX_COMPILER "{(self.compiler / "cl.exe").as_posix()}")\n'
            'set(CMAKE_CXX_COMPILER_ID "MSVC")\nset(CMAKE_CXX_COMPILER_VERSION "19.51.36260.0")\n',
            encoding="utf-8",
        )
        for configuration in receipt.CONFIGURATIONS:
            output = self.build / configuration
            output.mkdir(exist_ok=True)
            for name in (
                "flitzzip_cli.exe",
                "FlitzZip.exe",
                "fixture.dll",
                "flitzzip_tests.exe",
                "future_contract.exe",
            ):
                (output / name).write_bytes(f"{configuration}:{name}".encode("ascii"))
            (output / "flitzzip-runtime-dependencies.json").write_text(
                json.dumps(
                    {
                        "packaged_runtime_files": [
                            {
                                "name": "fixture.dll",
                                "sha256": hashlib.sha256((output / "fixture.dll").read_bytes()).hexdigest(),
                            }
                        ]
                    }
                ),
                encoding="utf-8",
            )
            self.write_executable_inventory(configuration)

    def write_executable_inventory(self, configuration="Release"):
        declarations = [
            {"target": target, "path": f"{configuration}/{filename}", "default_build": True}
            for target, filename in [
                ("FlitzZip", "FlitzZip.exe"),
                ("flitzzip_cli", "flitzzip_cli.exe"),
                ("flitzzip_tests", "flitzzip_tests.exe"),
                ("future_contract", "future_contract.exe"),
            ]
        ]
        declarations.append(
            {"target": "optional_contract", "path": f"{configuration}/optional.exe", "default_build": False}
        )
        path = self.build / configuration / "flitzzip-native-executables.json"
        path.write_text(
            json.dumps({"schema_version": 1, "configuration": configuration, "executables": declarations}),
            encoding="utf-8",
        )
        return path

    def test_success_binds_main_and_future_test_executables(self):
        self.successful()
        completed = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        for filename in ("flitzzip_tests.exe", "future_contract.exe", "flitzzip-native-executables.json"):
            self.assertIn(f"build/Release/{filename}", completed["outputs_sha256"])

    def test_replaced_test_executable_invalidates_success(self):
        for filename in ("flitzzip_tests.exe", "future_contract.exe"):
            with self.subTest(filename=filename):
                self.successful()
                path = self.build / "Release" / filename
                original = path.read_bytes()
                path.write_bytes(b"stale executable from another source")
                try:
                    with self.assertRaisesRegex(ValueError, "inputs or outputs changed"):
                        receipt.validate_current(self.root, "Release", False)
                finally:
                    path.write_bytes(original)

    def test_missing_test_executable_prevents_success(self):
        path = self.build / "Release/flitzzip_tests.exe"
        path.unlink()
        with self.assertRaises((ValueError, OSError)):
            self.successful()
        self.assertFalse((self.build / receipt.RECEIPT).exists())

    def test_changed_executable_declaration_invalidates_success(self):
        self.successful()
        path = self.build / "Release/flitzzip-native-executables.json"
        value = json.loads(path.read_text())
        value["executables"][3]["default_build"] = False
        path.write_text(json.dumps(value))
        with self.assertRaisesRegex(ValueError, "inputs or outputs changed"):
            receipt.validate_current(self.root, "Release", False)

    def test_absent_executable_inventory_prevents_success(self):
        (self.build / "Release/flitzzip-native-executables.json").unlink()
        with self.assertRaises((ValueError, OSError)):
            self.successful()

    def test_executable_inventory_rejects_invalid_declarations(self):
        path = self.build / "Release/flitzzip-native-executables.json"
        valid = json.loads(path.read_text())
        invalid = []
        value = copy.deepcopy(valid)
        value["configuration"] = "Debug"
        invalid.append(value)
        value = copy.deepcopy(valid)
        value["executables"].append(copy.deepcopy(value["executables"][0]))
        invalid.append(value)
        for field, replacement in [
            ("path", "../outside.exe"),
            ("path", "Debug/flitzzip_tests.exe"),
            ("default_build", "false"),
            ("target", ""),
        ]:
            value = copy.deepcopy(valid)
            value["executables"][2][field] = replacement
            invalid.append(value)
        for value in invalid:
            with self.subTest(value=value):
                path.write_text(json.dumps(value))
                with self.assertRaises((ValueError, OSError)):
                    receipt.capture_outputs(self.root, "Release")

    def test_excluded_stale_executable_is_not_admitted(self):
        (self.build / "Release/optional.exe").write_bytes(b"old optional target, never part of this build")
        self.successful()
        completed = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        self.assertNotIn("build/Release/optional.exe", completed["outputs_sha256"])

    def test_execution_admits_only_exact_declared_target_and_path(self):
        self.successful()
        selected = receipt.validate_current(
            self.root,
            None,
            False,
            [
                ("flitzzip_tests", "build/Release/flitzzip_tests.exe"),
                ("flitzzip_cli", str(self.build / "Release/flitzzip_cli.exe")),
            ],
        )
        self.assertEqual(["flitzzip_tests", "flitzzip_cli"], [item["target"] for item in selected["executables"]])
        requests = [
            [("flitzzip_tests", "build/Release/flitzzip_cli.exe")],
            [("absent", "build/Release/flitzzip_tests.exe")],
            [(None, "build/Release/fixture.dll")],
            [(None, str(self.root.parent / "outside.exe"))],
            [(None, "build/Release/flitzzip_tests.exe")] * 2,
        ]
        for request in requests:
            with self.subTest(request=request), self.assertRaises((ValueError, OSError)):
                receipt.validate_current(self.root, None, False, request)

    def test_execution_accepts_checkout_alias_without_following_artifact_links(self):
        self.successful()
        target = "flitzzip_tests"
        artifact = f"build/Release/{target}.exe"
        resolved_root = self.root.resolve(strict=True)
        expected = {
            "target": target,
            "path": artifact,
            "sha256": hashlib.sha256((self.root / artifact).read_bytes()).hexdigest(),
        }
        with tempfile.TemporaryDirectory(prefix="flitzzip redirected checkout ") as directory:
            alias = Path(directory) / "checkout"
            with input_fixtures.directory_link(alias, resolved_root):
                for supplied in (artifact, str(alias / artifact), str(resolved_root / artifact)):
                    with self.subTest(supplied=supplied):
                        current = receipt.validate_current(alias, None, False, [(target, supplied)])
                        self.assertEqual([expected], current["executables"])

                with (
                    input_fixtures.directory_link(self.build / "redirected", resolved_root / "build/Release"),
                    self.assertRaisesRegex(ValueError, "links are not accepted"),
                ):
                    receipt.validate_current(alias, None, False, [(target, f"build/redirected/{target}.exe")])

    def test_nested_unicode_executable_is_discovered_without_target_name_changes(self):
        path = self.build / "contracts/Release/future tool \u03bb.exe"
        path.parent.mkdir(parents=True)
        path.write_bytes(b"bounded nonexecutable fixture")
        manifest = self.build / "Release/flitzzip-native-executables.json"
        value = json.loads(manifest.read_text())
        value["executables"][3]["path"] = path.relative_to(self.build).as_posix()
        manifest.write_text(json.dumps(value))
        self.successful()
        selected = receipt.validate_current(self.root, None, False, [(None, str(path))])
        self.assertEqual("future_contract", selected["executables"][0]["target"])
        self.assertEqual(path.relative_to(self.root).as_posix(), selected["executables"][0]["path"])

    def test_historical_v1_requires_fresh_migration_before_execution(self):
        self.successful()
        value = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        value["schema_version"] = 1
        value["kind"] = "successful-native-invocation-v1"
        del value["executable_targets"]
        value["outputs_sha256"] = {
            name: digest
            for name, digest in value["outputs_sha256"].items()
            if not name.endswith(("flitzzip_tests.exe", "future_contract.exe", "flitzzip-native-executables.json"))
        }
        digest = receipt.validate_receipt(value)
        receipt.publish(self.root, receipt.RECEIPT, value)
        state = receipt.read_metadata(self.root, f"build/{receipt.TRANSACTION}")
        state["receipt_sha256"] = digest
        receipt.publish(self.root, receipt.TRANSACTION, state)
        with self.assertRaisesRegex(ValueError, "rebuilt executable-binding receipt"):
            receipt.validate_current(self.root, "Release", False)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        receipt.finish(self.root, token, self.cmake, True)
        receipt.validate_current(self.root, "Release", False)

    def test_receipt_target_map_cannot_disagree_with_declarations(self):
        self.successful()
        value = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        value["executable_targets"]["renamed_contract"] = value["executable_targets"].pop("future_contract")
        digest = receipt.validate_receipt(value)
        receipt.publish(self.root, receipt.RECEIPT, value)
        state = receipt.read_metadata(self.root, f"build/{receipt.TRANSACTION}")
        state["receipt_sha256"] = digest
        receipt.publish(self.root, receipt.TRANSACTION, state)
        with self.assertRaisesRegex(ValueError, "inputs or outputs changed"):
            receipt.validate_current(self.root, "Release", False)

    def test_execution_configuration_option_has_one_consistent_meaning(self):
        self.successful()
        command = [
            sys.executable,
            "-B",
            str(Path(receipt.__file__).resolve()),
            "validate-execution",
            "--root",
            str(self.root),
            "--configuration",
            "Debug",
            "--artifact",
            "build/Release/flitzzip_tests.exe",
        ]
        result = subprocess.run(command, capture_output=True, text=True, timeout=15, check=False)
        self.assertEqual(1, result.returncode, result.stdout + result.stderr)
        self.assertIn("configuration is stale", result.stderr)
        self.successful("Debug")
        result = subprocess.run(
            [*command[:6], "--artifact", "build/Debug/flitzzip_tests.exe"],
            capture_output=True,
            text=True,
            timeout=15,
            check=False,
        )
        self.assertEqual(0, result.returncode, result.stdout + result.stderr)
        self.assertEqual("Debug", json.loads(result.stdout)["recipe"]["configuration"])

    @unittest.skipUnless(os.name == "nt", "Windows PowerShell consumers")
    def test_powershell_admission_uses_real_receipt_and_never_launches_fixtures(self):
        scripts = self.root / "tools"
        scripts.mkdir()
        for name in ("native_build_receipt.py", "native_build_provenance.py", "native_test_selection.ps1"):
            (scripts / name).write_bytes((Path(receipt.__file__).parent / name).read_bytes())
        self.successful()
        probe = self.root / "admission.ps1"
        probe.write_text(
            r"""
param([string]$Mode)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'tools/native_test_selection.ps1')
$runner = Join-Path $PSScriptRoot 'build/Release/flitzzip_tests.exe'
$cli = Join-Path $PSScriptRoot 'build/Release/flitzzip_cli.exe'
if ($Mode -eq 'hip') {
    Get-FlitzZipNativeExecutionAdmission -TestRunner $runner -Cli $cli -RequireCli -RequireHip | Out-Null
} elseif ($Mode -eq 'wrong-target') {
    Get-FlitzZipNativeExecutionAdmission -TestRunner $cli | Out-Null
} elseif ($Mode -eq 'wrong-configuration') {
    Get-FlitzZipNativeExecutionAdmission -TestRunner $runner -Configuration Debug | Out-Null
} elseif ($Mode -eq 'runner') {
    $admitted = Get-FlitzZipNativeExecutionAdmission -TestRunner $runner -Cli $cli -RequireCli -Configuration Release
    if ($admitted.TestRunner -cne $runner -or $admitted.Cli -cne $cli) { throw 'Wrong admitted paths' }
} else {
    $paths = @($runner, $runner, (Join-Path $PSScriptRoot 'build/Release/future_contract.exe'))
    if ($Mode -eq 'excluded') { $paths += Join-Path $PSScriptRoot 'build/Release/optional.exe' }
    if ($Mode -eq 'unresolved') { $paths += 'relative.exe' }
    $tests = @($paths | ForEach-Object { [pscustomobject]@{name = 'fixture'; command = @($_)} })
    $tests += [pscustomobject]@{name = 'external-tool'; command = @((Get-Process -Id $PID).Path)}
    Assert-FlitzZipCTestExecutableAdmission -Inventory ([pscustomobject]@{tests = $tests}) `
        -Root $PSScriptRoot -Configuration Release
}
'admitted without execution'
""",
            encoding="utf-8",
        )
        for command in ("powershell", "pwsh"):
            try:
                shell = executable_path(command)
            except FileNotFoundError:
                if command == "powershell":
                    raise
                continue
            for mode, expected in (
                ("runner", 0),
                ("ctest", 0),
                ("hip", 1),
                ("wrong-target", 1),
                ("wrong-configuration", 1),
                ("excluded", 1),
                ("unresolved", 1),
            ):
                with self.subTest(shell=command, mode=mode):
                    result = subprocess.run(
                        [shell, "-NoProfile", "-File", str(probe), mode],
                        cwd=self.root,
                        capture_output=True,
                        text=True,
                        timeout=30,
                        check=False,
                    )
                    self.assertEqual(expected, result.returncode, result.stdout + result.stderr)
                    self.assertEqual(expected == 0, "admitted without execution" in result.stdout)
            artifact = self.build / "Release/flitzzip_tests.exe"
            original = artifact.read_bytes()
            artifact.write_bytes(b"stale nonexecutable artifact")
            try:
                result = subprocess.run(
                    [shell, "-NoProfile", "-File", str(probe), "runner"],
                    cwd=self.root,
                    capture_output=True,
                    text=True,
                    timeout=30,
                    check=False,
                )
                self.assertNotEqual(0, result.returncode)
                self.assertIn("inputs or outputs changed", result.stderr)
            finally:
                artifact.write_bytes(original)

    # Purpose: Write the private configured cache. Inputs: Fixture values. Outputs: CMake-compatible regular file.
    def write_cache(self):
        (self.build / "CMakeCache.txt").write_text(
            "\n".join(f"{key}:STRING={value}" for key, value in self.cache.items()), encoding="utf-8"
        )

    # Purpose: Reject instrumented development objects before production receipt or package admission.
    # Inputs: Otherwise valid build cache with an explicit coverage manifest. Outputs: No production qualification.
    def test_device_coverage_build_cannot_qualify_a_production_package(self):
        self.cache["FLITZZIP_HIP_COVERAGE_MANIFEST"] = str(self.root / "coverage.json")
        self.write_cache()
        with self.assertRaisesRegex(ValueError, "coverage builds cannot qualify production packages"):
            receipt.configured_recipe(self.root, "Release")

    # Purpose: Never admit the opt-in original classic WIM engineering build to production receipts.
    # Inputs: Otherwise valid configured fixture and exact cache mode. Outputs: Only explicit OFF is admissible.
    def test_classic_wim_candidate_or_unbound_build_cannot_qualify_a_production_package(self):
        for value in ("ON", "TRUE", "unexpected", None):
            with self.subTest(value=value):
                if value is None:
                    self.cache.pop("FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE", None)
                else:
                    self.cache["FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE"] = value
                self.write_cache()
                with self.assertRaisesRegex(ValueError, "classic WIM candidate or unbound builds"):
                    receipt.configured_recipe(self.root, "Release")
        self.cache["FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE"] = "OFF"
        self.write_cache()
        recipe, _ = receipt.configured_recipe(self.root, "Release")
        self.assertNotIn("FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE", recipe)

    # Purpose: Keep opt-in CPU research executables outside ordinary receipt admission.
    # Inputs: Otherwise valid configured fixture and exact cache mode. Outputs: Only explicit OFF is admissible.
    def test_cpu_research_candidate_or_unbound_build_cannot_qualify_a_production_package(self):
        for value in ("ON", "TRUE", "unexpected", "", "FALSE", "0", None):
            with self.subTest(value=value):
                if value is None:
                    self.cache.pop("FLITZZIP_BUILD_CPU_RESEARCH", None)
                else:
                    self.cache["FLITZZIP_BUILD_CPU_RESEARCH"] = value
                self.write_cache()
                with self.assertRaisesRegex(ValueError, "CPU research candidate or unbound builds"):
                    receipt.configured_recipe(self.root, "Release")
        for first in ("ON", "OFF"):
            with self.subTest(first=first):
                self.cache["FLITZZIP_BUILD_CPU_RESEARCH"] = first
                self.write_cache()
                with (self.build / "CMakeCache.txt").open("a", encoding="utf-8") as stream:
                    stream.write("\nFLITZZIP_BUILD_CPU_RESEARCH:STRING=OFF")
                with self.assertRaisesRegex(ValueError, "duplicate CPU research native build option"):
                    receipt.configured_recipe(self.root, "Release")
        self.cache["FLITZZIP_BUILD_CPU_RESEARCH"] = "OFF"
        self.write_cache()
        recipe, _ = receipt.configured_recipe(self.root, "Release")
        self.assertNotIn("FLITZZIP_BUILD_CPU_RESEARCH", recipe)

    # Purpose: Enforce the ordinary profile at preparation, completion and current receipt admission.
    # Inputs: Private successful fixture, changed cache and fresh incomplete transaction. Outputs: No new success.
    def test_cpu_research_profile_refuses_prepare_finish_and_current_receipt(self):
        self.successful()
        completed = (self.build / receipt.RECEIPT).read_bytes()
        self.assertEqual("Release", receipt.validate_current(self.root, "Release", False)["recipe"]["configuration"])
        self.cache["FLITZZIP_BUILD_CPU_RESEARCH"] = "ON"
        self.write_cache()
        with self.assertRaisesRegex(ValueError, "CPU research candidate or unbound builds"):
            receipt.validate_current(self.root, "Release", False)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        with self.assertRaisesRegex(ValueError, "CPU research candidate or unbound builds"):
            receipt.prepare(self.root, token, self.cmake)
        self.assertEqual(completed, (self.build / receipt.RECEIPT).read_bytes())
        receipt.end_incomplete(self.root, token, "failed")
        self.cache["FLITZZIP_BUILD_CPU_RESEARCH"] = "OFF"
        self.write_cache()
        token = receipt.begin(self.root, "Release")["transaction_id"]
        prepared = receipt.prepare(self.root, token, self.cmake)
        self.cache["FLITZZIP_BUILD_CPU_RESEARCH"] = "ON"
        self.write_cache()
        with self.assertRaisesRegex(ValueError, "CPU research candidate or unbound builds"):
            receipt.finish(self.root, token, self.cmake, prepared["clean_first_required"])
        self.assertEqual(completed, (self.build / receipt.RECEIPT).read_bytes())
        with self.assertRaisesRegex(ValueError, "active, failed or incomplete"):
            receipt.validate_current(self.root, "Release", False)

    # Purpose: Prevent a receipt from qualifying a build with a different forced-header strategy.
    # Inputs: Successful nonexecutable fixture followed by a changed CMake PCH setting.
    # Outputs: Old qualification fails and the next build requires fresh compilation.
    def test_precompiled_header_strategy_invalidates_previous_qualification(self):
        self.cache["CMAKE_DISABLE_PRECOMPILE_HEADERS"] = "FALSE"
        self.write_cache()
        self.successful()
        self.cache["CMAKE_DISABLE_PRECOMPILE_HEADERS"] = "TRUE"
        self.write_cache()
        with self.assertRaisesRegex(ValueError, "configuration is stale"):
            receipt.validate_current(self.root, "Release", False)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])

    # Purpose: Exercise the production start/prepare/finish path with explicit fresh-build acknowledgement.
    # Inputs: Private nonexecutable fixtures and configuration. Outputs: Successful receipt and transaction ID.
    def successful(self, configuration="Release"):
        token = receipt.begin(self.root, configuration)["transaction_id"]
        prepared = receipt.prepare(self.root, token, self.cmake)
        result = receipt.finish(self.root, token, self.cmake, prepared["clean_first_required"])
        return token, result

    # Purpose: Avoid unnecessary clean builds when returning to an unchanged configuration.
    # Inputs: Completed Release and Debug builds with distinct output paths and the same frozen source.
    # Outputs: Reuses only rebuild evidence; current acceptance still requires the newly completed invocation.
    def test_configuration_switch_reuses_matching_outputs_without_accepting_stale_qualification(self):
        self.successful("Release")
        self.successful("Debug")
        with self.assertRaisesRegex(ValueError, "configuration is stale"):
            receipt.validate_current(self.root, "Release", False)
        for configuration in ("Release", "Debug", "Release"):
            token = receipt.begin(self.root, configuration)["transaction_id"]
            self.assertFalse(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
            with self.assertRaisesRegex(ValueError, "active, failed or incomplete"):
                receipt.validate_current(self.root, configuration, False)
            receipt.finish(self.root, token, self.cmake, False)
            self.assertEqual(
                configuration, receipt.validate_current(self.root, configuration, False)["recipe"]["configuration"]
            )

    # Purpose: Keep another configuration's metadata from qualifying the selected product.
    # Inputs: Completed configurations followed by a copied Debug manifest over the Release manifest.
    # Outputs: Release requires a clean build; the unchanged Debug qualification remains valid.
    def test_configuration_manifest_mismatch_is_not_reused(self):
        self.successful("Release")
        self.successful("Debug")
        release = self.build / "Release/flitzzip-runtime-dependencies.json"
        debug = self.build / "Debug/flitzzip-runtime-dependencies.json"
        self.assertNotEqual(release.read_bytes(), debug.read_bytes())
        release.write_bytes(debug.read_bytes())
        receipt.validate_current(self.root, "Debug", False)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        receipt.end_incomplete(self.root, token, "failed")

    # Purpose: Retain historical shared-manifest evidence without admitting it as current qualification.
    # Inputs: A real fixture receipt with only its output key moved to the old shared location.
    # Outputs: Exact historical digest survives explicit historical validation; strict admission rejects it.
    def test_shared_manifest_is_historical_evidence_only(self):
        self.successful("Release")
        value = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        outputs = value["outputs_sha256"]
        outputs["build/flitzzip-runtime-dependencies.json"] = outputs.pop(
            "build/Release/flitzzip-runtime-dependencies.json"
        )
        original = canonical(value)
        self.assertEqual(
            hashlib.sha256(original).hexdigest(),
            receipt.validate_receipt(value, allow_historical_toolchain=True),
        )
        with self.assertRaisesRegex(ValueError, "required outputs"):
            receipt.validate_receipt(value)
        self.assertEqual(canonical(value), original)

    # Purpose: Keep altered target outputs and compiler bytes from receiving incremental reuse after a switch.
    # Inputs: Completed configurations followed by independent output and toolchain mutations.
    # Outputs: Each mutation requires a clean build in the original configuration.
    def test_configuration_switch_detects_output_and_toolchain_mutations(self):
        self.successful("Release")
        self.successful("Debug")
        for path in (self.build / "Release/flitzzip_cli.exe", self.compiler / "cl.exe"):
            original = path.read_bytes()
            with self.subTest(path=path.name):
                path.write_bytes(original + b"changed")
                token = receipt.begin(self.root, "Release")["transaction_id"]
                self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
                receipt.end_incomplete(self.root, token, "failed")
            path.write_bytes(original)

    # Purpose: Compare changed-source timestamps to the target configuration, not a later unrelated build.
    # Inputs: A source changed between Release and Debug, then copied back with an older timestamp.
    # Outputs: Newer source allows incremental Release compilation; preserved older timestamps require clean-first.
    def test_configuration_switch_uses_its_own_completion_boundary(self):
        self.successful("Release")
        completed = self.build / receipt.rebuild_receipt_name("Release")
        boundary = completed.stat().st_mtime_ns + 2_000_000_000
        os.utime(completed, ns=(boundary, boundary))
        source = self.root / "src/main.cpp"
        source.write_text("source updated after Release and before Debug", encoding="utf-8")
        newer = boundary + 1_000_000_000
        os.utime(source, ns=(newer, newer))
        self.successful("Debug")
        later = newer + 1_000_000_000
        os.utime(self.build / receipt.RECEIPT, ns=(later, later))
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertFalse(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        receipt.end_incomplete(self.root, token, "failed")
        os.utime(source, ns=(boundary - 1, boundary - 1))
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])

    # Purpose: Preserve fail-closed behavior for absent or malformed per-configuration rebuild evidence.
    # Inputs: A switched build with missing metadata, then duplicate JSON fields and an unsupported configuration.
    # Outputs: Missing evidence requires clean-first; malformed metadata and unsafe names are rejected.
    def test_configuration_rebuild_metadata_is_bounded_and_never_inferred(self):
        self.successful("Release")
        self.successful("Debug")
        cached = self.build / receipt.rebuild_receipt_name("Release")
        cached.unlink()
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        receipt.end_incomplete(self.root, token, "failed")
        cached.write_text('{"status":1,"status":2}', encoding="utf-8")
        token = receipt.begin(self.root, "Release")["transaction_id"]
        with self.assertRaisesRegex(ValueError, "duplicate"):
            receipt.prepare(self.root, token, self.cmake)
        with self.assertRaisesRegex(ValueError, "unsupported"):
            receipt.rebuild_receipt_name("../Release")

    # Purpose: Bind real source/output bytes without exposing compiler or checkout locations.
    # Inputs: Completed fixture invocation. Outputs: Requires independent hashes and current-source acceptance.
    def test_success_binds_content_and_rejects_hip_fallback(self):
        _, result = self.successful()
        self.assertEqual(
            result["receipt_sha256"], receipt.validate_current(self.root, "Release", False)["receipt_sha256"]
        )
        data = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        output = self.build / "Release/flitzzip_cli.exe"
        self.assertEqual(
            data["outputs_sha256"]["build/Release/flitzzip_cli.exe"], hashlib.sha256(output.read_bytes()).hexdigest()
        )
        self.assertNotIn(str(self.root), canonical(data).decode("ascii"))
        self.assertNotIn(self.root.as_posix(), canonical(data).decode("ascii"))
        with self.assertRaisesRegex(ValueError, "CPU-only"):
            receipt.validate_current(self.root, "Release", True)
        with self.assertRaises(ValueError):
            receipt.validate_current(self.root, "Debug", False)

    # Purpose: Bind the tool source component and detect edits during a native build transaction.
    # Inputs: Private compiler ABI header mutated after source/recipe capture.
    # Outputs: Independent digest equality and rejection of changed tool inputs.
    def test_compiler_abi_source_is_bound_to_transaction(self):
        token = receipt.begin(self.root, "Release")["transaction_id"]
        prepared = receipt.prepare(self.root, token, self.cmake)
        state = receipt.read_metadata(self.root, f"build/{receipt.TRANSACTION}")
        self.assertEqual(
            state["toolchain"]["cmake_abi_header_sha256"], hashlib.sha256(self.abi_header.read_bytes()).hexdigest()
        )
        self.abi_header.write_bytes(self.abi_header.read_bytes() + b"changed ABI payload")
        with self.assertRaisesRegex(ValueError, "observed toolchain changed"):
            receipt.finish(self.root, token, self.cmake, prepared["clean_first_required"])

    # Purpose: Migrate exact narrower receipts without accepting them as current build evidence.
    # Inputs: Valid v1 toolchain metadata and malformed sibling controls.
    # Outputs: Requires clean-first, preserves old bytes, rejects current acceptance and unknown metadata.
    def test_historical_toolchain_requires_rebuild_and_retains_evidence(self):
        self.successful()
        old = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        old["toolchain"].pop("cmake_abi_header_sha256")
        old["toolchain"]["scope"] = "cmake-msvc-probe-and-critical-compiler-files-v1"
        with self.assertRaises(ValueError):
            receipt.validate_receipt(old)
        receipt.validate_receipt(old, allow_historical_toolchain=True)
        bad = json.loads(json.dumps(old))
        bad["toolchain"]["unexpected"] = "unknown"
        with self.assertRaises(ValueError):
            receipt.validate_receipt(bad, allow_historical_toolchain=True)
        bad = json.loads(json.dumps(old))
        bad["toolchain"]["cmake_sha256"] = "malformed"
        with self.assertRaises(ValueError):
            receipt.validate_receipt(bad, allow_historical_toolchain=True)
        receipt.publish(self.root, receipt.RECEIPT, old)
        old_bytes = (self.build / receipt.RECEIPT).read_bytes()
        token = receipt.begin(self.root, "Release")["transaction_id"]
        prepared = receipt.prepare(self.root, token, self.cmake)
        self.assertTrue(prepared["clean_first_required"])
        with self.assertRaisesRegex(ValueError, "fresh build"):
            receipt.finish(self.root, token, self.cmake, False)
        receipt.finish(self.root, token, self.cmake, True)
        archive = self.build / "native-build-history" / (hashlib.sha256(old_bytes).hexdigest() + ".json")
        self.assertEqual(old_bytes, archive.read_bytes())

    # Purpose: Refuse absent and incomplete builds while preserving a previous successful receipt on failed attempts.
    # Inputs: New, unfinished, configure-only and failed transactions. Outputs: No stale successful acceptance.
    def test_terminal_states_preserve_history(self):
        with self.assertRaises(FileNotFoundError):
            receipt.validate_current(self.root, "Release", False)
        self.successful()
        original = (self.build / receipt.RECEIPT).read_bytes()
        for status in ("configure-only", "failed"):
            token = receipt.begin(self.root, "Release")["transaction_id"]
            with self.assertRaisesRegex(ValueError, "incomplete"):
                receipt.validate_current(self.root, "Release", False)
            receipt.end_incomplete(self.root, token, status)
            with self.assertRaisesRegex(ValueError, "incomplete"):
                receipt.validate_current(self.root, "Release", False)
            self.assertEqual(original, (self.build / receipt.RECEIPT).read_bytes())
        self.successful()
        archive = self.build / "native-build-history" / (hashlib.sha256(original).hexdigest() + ".json")
        self.assertEqual(original, archive.read_bytes())

    # Purpose: Reject edits after successful build, including a second edit within an already dirty checkout.
    # Inputs: Mutated source, addition, runtime, GUI, CLI and configured option.
    # Outputs: Current validation fails on each mutation.
    def test_stale_content_and_configuration(self):
        self.successful()
        for name in (
            "src/main.cpp",
            "build/Release/FlitzZip.exe",
            "build/Release/flitzzip_cli.exe",
            "build/Release/fixture.dll",
        ):
            path = self.root / name
            old = path.read_bytes()
            path.write_bytes(old + b"mutation")
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "changed"):
                receipt.validate_current(self.root, "Release", False)
            path.write_bytes(old)
        (self.root / "src/new.cpp").write_text("new source", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "changed"):
            receipt.validate_current(self.root, "Release", False)
        self.cache["FLITZZIP_PACKAGE_VERSION"] = "0.9.0"
        self.write_cache()
        with self.assertRaisesRegex(ValueError, "configuration"):
            receipt.validate_current(self.root, "Release", False)

    # Purpose: Require fresh initial/toolchain builds while retaining content-sensitive incremental source builds.
    # Inputs: Initial invocation, source edit and changed compiler bytes. Outputs: Correct clean-first decisions.
    def test_fresh_build_and_incremental_policy(self):
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        with self.assertRaisesRegex(ValueError, "fresh build"):
            receipt.finish(self.root, token, self.cmake, False)
        receipt.finish(self.root, token, self.cmake, True)
        source = self.root / "src/main.cpp"
        source.write_text("updated source", encoding="utf-8")
        completed = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        output_times = [
            (self.root / name).stat().st_mtime_ns
            for name in completed["outputs_sha256"]
            if Path(name).suffix.lower() in {".exe", ".dll"}
        ]
        self.assertTrue(output_times)
        boundary = max((self.build / receipt.RECEIPT).stat().st_mtime_ns, *output_times)
        newer = boundary + 2_000_000_000
        os.utime(source, ns=(newer, newer))
        self.assertGreater(source.stat().st_mtime_ns, boundary)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertFalse(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        receipt.finish(self.root, token, self.cmake, False)
        (self.compiler / "cl.exe").write_bytes(b"whole-toolchain update fixture")
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])

    # Purpose: Prevent copied/restored source from being blessed when the incremental compiler sees an old timestamp.
    # Inputs: A successful build, changed source bytes, and the original older modification time.
    # Outputs: Requires clean-first acknowledgement and rejects a nominally successful incremental invocation.
    def test_preserved_timestamp_source_change_requires_clean_build(self):
        source = self.root / "src/main.cpp"
        original_time = source.stat().st_mtime_ns
        self.successful()
        source.write_text("replacement source with preserved timestamp", encoding="utf-8")
        os.utime(source, ns=(original_time, original_time))
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        with self.assertRaisesRegex(ValueError, "fresh build"):
            receipt.finish(self.root, token, self.cmake, False)

    # Purpose: Cover consumers compiled after the last relink of the application executables.
    # Inputs: Changed bytes newer than unchanged application outputs but older than build completion.
    # Outputs: Requires a clean build, preventing stale test/library objects from being accepted.
    def test_source_older_than_completed_invocation_requires_clean_build(self):
        self.successful()
        completed = self.build / receipt.RECEIPT
        output_time = max(path.stat().st_mtime_ns for path in (self.build / "Release").glob("*"))
        completed_time = output_time + 2_000_000_000
        os.utime(completed, ns=(completed_time, completed_time))
        source = self.root / "src/main.cpp"
        source.write_text("copied source predating the last compiled consumer", encoding="utf-8")
        copied_time = output_time + 1_000_000_000
        os.utime(source, ns=(copied_time, copied_time))
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])

    # Purpose: Keep removed inputs and coarse filesystem timestamps from retaining stale compiled definitions.
    # Inputs: A removed source or changed bytes with exactly an output's timestamp.
    # Outputs: Both cases require a fresh build; ordinary newer edits retain the existing incremental test.
    def test_removed_or_equal_timestamp_inputs_require_clean_build(self):
        for deleted in (False, True):
            with self.subTest(deleted=deleted):
                self.successful()
                source = self.root / "src/main.cpp"
                if deleted:
                    source.unlink()
                    subprocess.run(
                        ["git", "-C", str(self.root), "update-index", "--force-remove", "--", "src/main.cpp"],
                        check=True,
                        capture_output=True,
                    )
                else:
                    output = self.root / "build/Release/flitzzip_cli.exe"
                    timestamp = output.stat().st_mtime_ns
                    source.write_text("same tick different bytes", encoding="utf-8")
                    os.utime(source, ns=(timestamp, timestamp))
                token = receipt.begin(self.root, "Release")["transaction_id"]
                self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])

    # Purpose: Refuse source/compiler/configuration changes during an invocation without publishing success.
    # Inputs: Changed frozen source or observed tool bytes. Outputs: Failed completion and preserved old receipt.
    def test_mid_build_changes(self):
        self.successful()
        original = (self.build / receipt.RECEIPT).read_bytes()
        token = receipt.begin(self.root, "Release")["transaction_id"]
        receipt.prepare(self.root, token, self.cmake)
        (self.compiler / "c2.dll").write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "toolchain changed"):
            receipt.finish(self.root, token, self.cmake, False)
        self.assertEqual(original, (self.build / receipt.RECEIPT).read_bytes())
        token = receipt.begin(self.root, "Release")["transaction_id"]
        (self.root / "src/main.cpp").write_text("changed during configure", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "during configure"):
            receipt.prepare(self.root, token, self.cmake)

    # Purpose: Keep immutable evidence on a history collision and reject malformed/path-bearing metadata.
    # Inputs: Colliding history, duplicate fields and unsafe configured paths.
    # Outputs: Fails closed without overwrites.
    def test_collisions_and_malformed_metadata(self):
        self.successful()
        original = (self.build / receipt.RECEIPT).read_bytes()
        archive = self.build / "native-build-history" / (hashlib.sha256(original).hexdigest() + ".json")
        archive.write_bytes(b"collision")
        with self.assertRaisesRegex(ValueError, "history collision"):
            receipt.publish(self.root, receipt.RECEIPT, {"replacement": True})
        self.assertEqual(original, (self.build / receipt.RECEIPT).read_bytes())
        (self.build / "bad.json").write_text('{"status":1,"status":2}', encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "duplicate"):
            receipt.read_metadata(self.root, "build/bad.json")
        self.cache["FLITZZIP_HIP_ARCH"] = "C:/private/location"
        self.write_cache()
        with self.assertRaises(ValueError):
            receipt.configured_recipe(self.root, "Release")

    # Purpose: Prevent malformed portable evidence from qualifying missing, differently scoped or private artifacts.
    # Inputs: A real successful fixture receipt with independent schema, value and path substitutions.
    # Outputs: Every invalid receipt is rejected without changing the accepted receipt or transaction.
    def test_exported_receipt_rejects_schema_scope_and_identity_substitution(self):
        self.successful()
        path = self.build / receipt.RECEIPT
        original = path.read_bytes()
        valid = json.loads(original)
        changes = [
            (("schema_version",), True),
            (("schema_version",), 3),
            (("kind",), "configure-only"),
            (("status",), "failed"),
            (("transaction_id",), "F" * 32),
            (("clean_first",), 1),
            (("inputs",), []),
            (("inputs", "schema_version"), True),
            (("inputs", "projection"), "all-host-files"),
            (("inputs", "inputs_sha256"), "0" * 64),
            (("inputs", "files"), {}),
            (("inputs", "files"), {"../outside": "a" * 64}),
            (("inputs", "files"), {"C:/private/file": "a" * 64}),
            (("inputs", "files"), {"src/./file.cpp": "a" * 64}),
            (("inputs", "files"), {"src/file.cpp": "G" * 64}),
            (("inputs", "files"), {"unrelated/file.cpp": "a" * 64}),
            (("recipe",), []),
            (("recipe", "configuration"), "Other"),
            (("recipe", "FLITZZIP_BUILD_GUI"), "OFF"),
            (("recipe", "FLITZZIP_HIP_ARCH"), "native"),
            (("recipe", "FLITZZIP_VCVARS_VERSION"), "C:/private/toolchain"),
            (("recipe", "CMAKE_GENERATOR_PLATFORM"), "arm64"),
            (("outputs_sha256",), {"build/Release/FlitzZip.exe": "a" * 64}),
        ]
        for keys, replacement in changes:
            value = copy.deepcopy(valid)
            target = value
            for key in keys[:-1]:
                target = target[key]
            target[keys[-1]] = replacement
            with self.subTest(keys=keys, replacement=replacement), self.assertRaises(ValueError):
                receipt.validate_receipt(value)
        for keys in (("recipe",), ("inputs",), ("toolchain",), ("outputs_sha256",)):
            value = copy.deepcopy(valid)
            value[keys[0]]["unexpected"] = "unreviewed"
            with self.subTest(keys=keys), self.assertRaises(ValueError):
                receipt.validate_receipt(value)
        value = copy.deepcopy(valid)
        value["outputs_sha256"]["build/Release/outside.exe"] = "a" * 64
        with self.assertRaisesRegex(ValueError, "app-local"):
            receipt.validate_receipt(value)
        self.assertEqual(path.read_bytes(), original)
        self.assertEqual(
            receipt.validate_current(self.root, "Release", False)["receipt_sha256"],
            hashlib.sha256(canonical(valid)).hexdigest(),
        )

    # Purpose: Bound metadata readers and publishers without sacrificing an existing accepted generation.
    # Inputs: Oversized regular files and scalar/nonfinite JSON; bounded fixture payloads never execute.
    # Outputs: Rejection preserves the destination and creates no temporary or misleading accepted metadata.
    def test_metadata_bounds_and_invalid_json_preserve_existing_generation(self):
        destination = self.build / "bound.json"
        destination.write_bytes(b'{"generation":"old"}\n')
        old = destination.read_bytes()
        with self.assertRaisesRegex(ValueError, "exceeds its bound"):
            receipt.publish(self.root, "bound.json", {"payload": "x" * receipt.MAX_METADATA})
        self.assertEqual(destination.read_bytes(), old)
        oversized = b" " * (receipt.MAX_METADATA + 1)
        destination.write_bytes(oversized)
        with self.assertRaisesRegex(ValueError, "exceeds its bound"):
            receipt.read_metadata(self.root, "build/bound.json")
        with self.assertRaisesRegex(ValueError, "previous native build metadata exceeds"):
            receipt.publish(self.root, "bound.json", {"generation": "new"})
        self.assertEqual(destination.read_bytes(), oversized)
        for payload in (b"[]", b"42", b'{"bad":NaN}', b'{"bad":Infinity}', b'{"nested":{"x":1,"x":2}}'):
            destination.write_bytes(payload)
            with self.subTest(payload=payload), self.assertRaises(ValueError):
                receipt.read_metadata(self.root, "build/bound.json")
        self.assertEqual(list(self.build.glob(".native-build-*.tmp")), [])

    # Purpose: Require explicit complete native build settings before observing or exporting compiler identities.
    # Inputs: Private CMake cache and compiler probe mutations. Outputs: No unrecognized or private recipe qualifies.
    def test_configured_recipe_and_compiler_probe_fail_closed(self):
        original = dict(self.cache)
        for key, value, message in (
            ("CMAKE_GENERATOR", "Ninja", "Windows generator"),
            ("CMAKE_GENERATOR_PLATFORM", "Win32", "platform or HIP"),
            ("FLITZZIP_ENABLE_HIP", "unknown", "platform or HIP"),
            ("FLITZZIP_BUILD_GUI", "OFF", "complete app"),
            ("FLITZZIP_BUILD_TESTS", "OFF", "complete app"),
            ("FLITZZIP_VCVARS_VERSION", "private/tool/path", "installation paths"),
        ):
            self.cache = {**original, key: value}
            self.write_cache()
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, message):
                receipt.configured_recipe(self.root, "Release")
        self.cache = {key: value for key, value in original.items() if key != "FLITZZIP_HIP_ARCH"}
        self.write_cache()
        with self.assertRaisesRegex(ValueError, "lacks required"):
            receipt.configured_recipe(self.root, "Release")
        self.cache = original
        self.write_cache()
        probe = self.build / "CMakeFiles/4.4.3/CMakeCXXCompiler.cmake"
        text = probe.read_text()
        for value, message in (
            ("", "lacks required"),
            (text.replace('"MSVC"', '"Clang"'), "observed MSVC"),
            (text.replace('"19.51.36260.0"', '"invalid"'), "observed MSVC"),
        ):
            probe.write_text(value)
            with self.subTest(message=message), self.assertRaisesRegex(ValueError, message):
                receipt.observe_toolchain(self.root, self.cache, self.cmake)
        probe.write_text(text)
        self.cache["CMAKE_CACHE_MAJOR_VERSION"] = "../../outside"
        with self.assertRaisesRegex(ValueError, "invalid CMake probe version"):
            receipt.observe_toolchain(self.root, self.cache, self.cmake)

    # Purpose: Detect interrupted, forged and reused transactions independently from their final binary content.
    # Inputs: Actual state transitions and source mutation after prepare. Outputs: No stale or partial success.
    def test_transaction_replay_and_completion_identity(self):
        token, _ = self.successful()
        for candidate in ("", "0" * 32, token):
            with self.subTest(token=candidate), self.assertRaisesRegex(ValueError, "no longer incomplete"):
                receipt.pending(self.root, candidate)
        original = (self.build / receipt.RECEIPT).read_bytes()
        state = receipt.read_metadata(self.root, f"build/{receipt.TRANSACTION}")
        for key, value in (("transaction_id", "0" * 32), ("receipt_sha256", "0" * 64)):
            receipt.publish(self.root, receipt.TRANSACTION, {**state, key: value})
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "completed transaction"):
                receipt.validate_current(self.root, "Release", False)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        receipt.prepare(self.root, token, self.cmake)
        (self.root / "src/main.cpp").write_text("source replacement after compilation began")
        with self.assertRaisesRegex(ValueError, "during build"):
            receipt.finish(self.root, token, self.cmake, False)
        self.assertEqual((self.build / receipt.RECEIPT).read_bytes(), original)
        with self.assertRaisesRegex(ValueError, "unsupported incomplete"):
            receipt.end_incomplete(self.root, token, "successful")

    # Purpose: Refuse missing or foreign runtime outputs and force clean reconstruction after lost artifacts.
    # Inputs: Private manifest substitutions and one deleted declared dependency.
    # Outputs: Output capture fails closed and preparation requests a fresh build without reusing a stale receipt.
    def test_runtime_inventory_is_bounded_and_requires_real_files(self):
        self.successful()
        manifest = self.build / "Release/flitzzip-runtime-dependencies.json"
        original = manifest.read_bytes()
        for value in (None, [], [None], [{"name": "../outside.dll"}], [{"name": "FlitzZip.exe"}]):
            manifest.write_text(json.dumps({"packaged_runtime_files": value}))
            with self.subTest(value=value), self.assertRaises(ValueError):
                receipt.capture_outputs(self.root, "Release")
        manifest.write_bytes(original)
        (self.build / "Release/fixture.dll").unlink()
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertTrue(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        with self.assertRaises(FileNotFoundError):
            receipt.finish(self.root, token, self.cmake, True)

    # Purpose: Bind the full documented HIP compiler scope without touching an installed SDK or executing kernels.
    # Inputs: Small private tool, header and bitcode bytes plus independent scope/digest/inventory substitutions.
    # Outputs: Exact observed hashes, a valid required-HIP receipt and rejection of every incomplete SDK identity.
    def test_hip_toolchain_receipt_binds_critical_files_and_device_bitcode(self):
        sdk = self.root / "private sdk"
        names = (
            "bin/hipcc.exe",
            "lib/llvm/bin/clang.exe",
            "lib/amdhip64.lib",
            "include/hip/hip_version.h",
            "lib/llvm/amdgcn/bitcode/ocml.bc",
            "lib/llvm/amdgcn/bitcode/ockl.bc",
        )
        for name in names:
            path = sdk / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(("Nonexecutable SDK fixture: " + name).encode())
        self.cache.update(FLITZZIP_ENABLE_HIP="ON", FLITZZIP_HIP_PATH=str(sdk))
        lock = self.root / "tools/rocm-sdk-lock.json"
        lock.parent.mkdir(exist_ok=True)
        lock.write_bytes(b'{"fixture":"nonexecutable SDK identity"}\n')
        self.write_cache()
        self.successful()
        data = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        actual = data["toolchain"]["hip_sdk"]
        self.assertEqual(
            actual["critical_files_sha256"],
            {name: hashlib.sha256((sdk / name).read_bytes()).hexdigest() for name in names},
        )
        self.assertEqual(actual["lock_sha256"], hashlib.sha256(lock.read_bytes()).hexdigest())
        receipt.validate_current(self.root, "Release", True)
        alias_parent = self.root / "alias parent"
        alias_parent.mkdir()
        aliased_cache = {**self.cache, "FLITZZIP_HIP_PATH": str(alias_parent / ".." / sdk.name)}
        self.assertEqual(
            receipt.observe_toolchain(self.root, aliased_cache, self.cmake),
            receipt.observe_toolchain(self.root, self.cache, self.cmake),
        )
        for replacement in (
            None,
            {},
            {**actual, "scope": "unreviewed"},
            {**actual, "lock_sha256": "invalid"},
            {**actual, "critical_files_sha256": {"bin/hipcc.exe": "a" * 64}},
        ):
            changed = copy.deepcopy(data)
            changed["toolchain"]["hip_sdk"] = replacement
            with self.subTest(replacement=replacement), self.assertRaises(ValueError):
                receipt.validate_receipt(changed)
        token = receipt.begin(self.root, "Release")["transaction_id"]
        self.assertFalse(receipt.prepare(self.root, token, self.cmake)["clean_first_required"])
        (sdk / "lib/llvm/amdgcn/bitcode/ockl.bc").write_bytes(b"changed device runtime")
        with self.assertRaisesRegex(ValueError, "toolchain changed"):
            receipt.finish(self.root, token, self.cmake, False)

    # Purpose: Reject unsupported configurations before touching metadata and non-directory build destinations.
    # Inputs: Invalid configuration names and an existing regular file standing in for the build directory.
    # Outputs: Clear early refusal without acceptance or replacement of caller data.
    def test_invalid_configuration_and_non_directory_refusal(self):
        for operation in (receipt.begin, receipt.configured_recipe, receipt.capture_outputs):
            for configuration in ("", "../Release", "release", "MinSizeRel"):
                with (
                    self.subTest(operation=operation.__name__, configuration=configuration),
                    self.assertRaisesRegex(ValueError, "unsupported"),
                ):
                    operation(self.root, configuration)
        file = self.root / "regular-file"
        file.write_bytes(b"preserve")
        with self.assertRaisesRegex(ValueError, "unlinked directory"):
            receipt.reject_link(file)
        self.assertEqual(file.read_bytes(), b"preserve")

    # Purpose: Reject conflicting historical aliases rather than silently selecting one compiler policy.
    # Inputs: An exported receipt containing both tested predecessor and current HIP keys.
    # Outputs: Historical reading refuses ambiguity and leaves live qualification unchanged.
    def test_historical_recipe_alias_collision_is_rejected(self):
        self.successful()
        data = receipt.read_metadata(self.root, f"build/{receipt.RECEIPT}")
        data["recipe"]["SUPERZIP_ENABLE_HIP"] = "ON"
        with self.assertRaisesRegex(ValueError, "ambiguous native configured recipe"):
            receipt.validate_receipt(data, allow_historical_toolchain=True)
        receipt.validate_current(self.root, "Release", False)

    # Purpose: Preserve the supported direct-script import route used by Windows helper invocations.
    # Inputs: A controlled package-import miss with the tools directory available as a script directory.
    # Outputs: The fallback loads the same repository root and callable provenance boundary.
    def test_direct_script_provenance_import_fallback(self):
        original_import = builtins.__import__

        def direct_script_import(name, globals=None, locals=None, fromlist=(), level=0):
            """Purpose: Model direct-script resolution.
            Inputs: Import request. Outputs: One package miss, then normal imports.
            """
            if name == "tools.native_build_provenance":
                raise ModuleNotFoundError(name)
            return original_import(name, globals, locals, fromlist, level)

        tool_directory = str(Path(receipt.__file__).resolve().parent)
        sys.path.insert(0, tool_directory)
        try:
            with patch.object(builtins, "__import__", side_effect=direct_script_import):
                namespace = runpy.run_path(
                    str(Path(receipt.__file__).resolve()), run_name="native_build_receipt_direct"
                )
        finally:
            sys.path.remove(tool_directory)
        self.assertEqual(namespace["ROOT"], receipt.ROOT)
        self.assertTrue(callable(namespace["capture_inputs"]))

    # Purpose: Keep corrupted tool metadata and runaway runtime inventories from allocating or hashing unbounded input.
    # Inputs: Oversized real metadata, a bounded declared DLL list and a simulated SDK directory enumeration.
    # Outputs: Every resource limit rejects before payload hashes or compiler execution; prior outputs survive.
    def test_cache_probe_and_component_inventory_resource_bounds(self):
        cache = self.build / "CMakeCache.txt"
        probe = self.build / "CMakeFiles/4.4.3/CMakeCXXCompiler.cmake"
        for path, operation, message in (
            (cache, lambda: receipt.configured_recipe(self.root, "Release"), "cache exceeds"),
            (probe, lambda: receipt.observe_toolchain(self.root, self.cache, self.cmake), "probe exceeds"),
        ):
            original = path.read_bytes()
            path.write_bytes(b" " * 1025)
            try:
                with (
                    self.subTest(path=path.name),
                    patch.object(receipt, "MAX_METADATA", 1024),
                    self.assertRaisesRegex(ValueError, message),
                ):
                    operation()
            finally:
                path.write_bytes(original)
        manifest = self.build / "Release/flitzzip-runtime-dependencies.json"
        original = manifest.read_bytes()
        manifest.write_text(json.dumps({"packaged_runtime_files": [{"name": f"library-{i}.dll"} for i in range(254)]}))
        with self.assertRaisesRegex(ValueError, "output inventory exceeds"):
            receipt.capture_outputs(self.root, "Release")
        manifest.write_bytes(original)
        sdk = self.root / "private SDK"
        bitcode = sdk / "lib/llvm/amdgcn/bitcode"
        bitcode.mkdir(parents=True)
        (bitcode / "ocml.bc").write_bytes(b"nonexecutable")
        cache_values = {**self.cache, "FLITZZIP_ENABLE_HIP": "ON", "FLITZZIP_HIP_PATH": str(sdk)}
        enumerated_root = bitcode.resolve(strict=True)
        entries = [enumerated_root / f"runtime-{i}.bc" for i in range(1001)]
        with (
            patch.object(Path, "glob", autospec=True, return_value=iter(entries)) as listing,
            self.assertRaisesRegex(ValueError, "critical SDK inventory exceeds"),
        ):
            receipt.observe_toolchain(self.root, cache_values, self.cmake)
        listing.assert_called_once_with(enumerated_root, "*.bc")

    # Purpose: Exercise the real command entry points and direct-script import boundary without running a compiler.
    # Inputs: Private fixture checkout and explicit transaction arguments.
    # Outputs: Exact JSON lifecycle or stable failure.
    def test_command_line_lifecycle_and_diagnostics(self):
        script = Path(receipt.__file__).resolve()

        # Purpose: Run only the receipt CLI within a bounded private fixture.
        # Inputs: Explicit operation/options and invocation spelling. Outputs: Captured, checked process result.
        def invoke(*arguments, direct=False, expected=0):
            prefix = (
                [sys.executable, "-B", str(script)]
                if direct
                else [sys.executable, "-B", "-m", "tools.native_build_receipt"]
            )
            process = subprocess.run(
                [*prefix, "--root", str(self.root), *arguments],
                cwd=script.parents[1],
                capture_output=True,
                text=True,
                timeout=15,
                check=False,
            )
            self.assertEqual(process.returncode, expected, process.stderr)
            return process

        for direct in (False, True):
            state = json.loads(invoke("begin", direct=direct).stdout)
            options = ["--token", state["transaction_id"], "--cmake", str(self.cmake)]
            prepared = json.loads(invoke("prepare", *options, direct=direct).stdout)
            fresh = ["--clean-first"] if prepared["clean_first_required"] else []
            result = json.loads(invoke("finish", *options, *fresh, direct=direct).stdout)
            validated = json.loads(invoke("validate", direct=direct).stdout)
            self.assertEqual(result["receipt_sha256"], validated["receipt_sha256"])
            selected = json.loads(
                invoke(
                    "validate-execution",
                    "--artifact",
                    str(self.build / "Release/flitzzip_tests.exe"),
                    "--target",
                    "flitzzip_tests",
                    "--configuration",
                    "Release",
                    direct=direct,
                ).stdout
            )
            self.assertEqual(["flitzzip_tests"], [item["target"] for item in selected["executables"]])
            self.assertIn(
                "configuration is stale",
                invoke(
                    "validate-execution",
                    "--artifact",
                    "build/Release/flitzzip_tests.exe",
                    "--configuration",
                    "Debug",
                    direct=direct,
                    expected=1,
                ).stderr,
            )
            self.assertIn(
                "matching optional target names",
                invoke(
                    "validate-execution", "--artifact", "a", "--target", "b", "--target", "c", direct=direct, expected=2
                ).stderr,
            )
        for terminal in ("failed", "configure-only"):
            token = json.loads(invoke("begin").stdout)["transaction_id"]
            self.assertEqual(json.loads(invoke(terminal, "--token", token).stdout), {"status": terminal})
            self.assertIn("active, failed or incomplete", invoke("validate", expected=1).stderr)
        self.assertIn("require --cmake", invoke("prepare", expected=2).stderr)
        self.assertIn("FileNotFoundError", invoke("validate", "--root", str(self.root / "missing"), expected=1).stderr)

    # Purpose: Prove the actual Windows sharing lock excludes consumers without using PID or stale markers as liveness.
    # Inputs: A private PowerShell-owned exclusive file handle.
    # Outputs: Reader failure while held and acceptance after release.
    @unittest.skipUnless(os.name == "nt", "Windows sharing semantics")
    def test_active_tree_lock(self):
        self.successful()
        script = self.build / "lock-fixture.ps1"
        script.write_text(
            "param([string]$LockPath)\n$ErrorActionPreference='Stop'\n"
            "$f=[IO.FileStream]::new($LockPath,[IO.FileMode]::Open,"
            "[IO.FileAccess]::ReadWrite,[IO.FileShare]::None);\n"
            "try { 'locked'; [Console]::ReadLine() | Out-Null } finally { $f.Dispose() }",
            encoding="utf-8",
        )
        process = subprocess.Popen(
            [
                "powershell",
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(script),
                str(self.build / receipt.LOCK),
            ],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )
        timer = threading.Timer(15, process.kill)
        timer.start()
        try:
            self.assertEqual("locked", process.stdout.readline().strip())
            with self.assertRaises(PermissionError):
                receipt.validate_current(self.root, "Release", False)
            process.communicate("release\n", timeout=10)
            self.assertEqual(0, process.returncode)
        finally:
            timer.cancel()
            timer.join()
            if process.poll() is None:
                process.kill()
            process.communicate(timeout=10)
        receipt.validate_current(self.root, "Release", False)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--create-fixture":
        case = NativeBuildReceiptTests()
        case.root = Path(sys.argv[2])
        case.configure_fixture()
        case.successful()
    else:
        unittest.main()
