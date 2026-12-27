"""Synthetic-only tests for the FlitzZip MSIX development admission tool."""

from __future__ import annotations

import contextlib
import copy
import hashlib
import io
import json
import os
import stat
import struct
import tempfile
import unittest
import xml.etree.ElementTree as ET
import zlib
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import flitzzip_msix as msix

# Independently stated current installed notice source roster. Fixture bodies
# are authored dummy data, not a purported license receipt or redistributed SDK.
APPLICATION_NOTICE = "LICENSES/AGPL-3.0-historical-root.txt"
NOTICE_NAMES = [
    APPLICATION_NOTICE,
    "third_party/miniz/LICENSE",
    "third_party/miniz/COMPONENT-NOTICES.txt",
    "third_party/bzip2/LICENSE",
    "third_party/xz_embedded/COPYING",
    "third_party/lzma_sdk/LICENSE",
    "third_party/lz4/LICENSE",
    "third_party/lz4/COMPONENT-NOTICES.txt",
    "third_party/zstd/LICENSE",
    "third_party/zstd/COMPONENT-NOTICES-1.txt",
    "third_party/zstd/COMPONENT-NOTICES-2.txt",
    "third_party/lhasa/COPYING.md",
    "third_party/lhasa/COMPONENT-NOTICES.txt",
    "third_party/wimlib/COPYING.GPLv3.txt",
    "third_party/wimlib/COPYING.txt",
    "third_party/wimlib/COPYING.LGPL.txt",
    "third_party/wimlib/COPYING.libdivsufsort-lite.txt",
]
LOGO_SIZES = {
    "resources/brand/msix/StoreLogo.png": 50,
    "resources/brand/msix/Square44x44Logo.png": 44,
    "resources/brand/msix/Square150x150Logo.png": 150,
}
EXES = ("bin/FlitzZip.exe", "bin/flitzzip_cli.exe")
DLL = "bin/libzstd.dll"
RUNTIME = "flitzzip-runtime-dependencies.json"
NOTICES = "licenses/license-notices.json"


def encoded(value: object) -> bytes:
    return json.dumps(value, sort_keys=True, separators=(",", ":")).encode("ascii")


def sha(body: bytes) -> str:
    return hashlib.sha256(body).hexdigest()


def image_stub(dll: bool, machine: int = 0x8664) -> bytes:
    # Metadata-only synthetic PE geometry, not an executable program.
    data = bytearray(512)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 60, 64)
    data[64:68] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", data, 68, machine, 1, 0, 0, 0, 240, 2 | (0x2000 if dll else 0))
    struct.pack_into("<H", data, 88, 0x20B)
    return bytes(data)


def rgba_png(size: int) -> bytes:
    def chunk(name: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    pixels = (b"\0" + b"\x18\x39\x5a\xff" * size) * size
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(pixels))
        + chunk(b"IEND", b"")
    )


def identity_input() -> dict:
    return {
        "schema": "flitz-msix-identity/1",
        "origin": "synthetic-test",
        "name": "Example.FlitzZip.Synthetic",
        "publisher": "CN=NotARealStoreIdentity, O=Example & Test",
        "publisher_display_name": "Synthetic Publisher",
        "display_name": "Synthetic FlitzZip & Archive",
        "package_version": "0.8.0",
        "min_version": "10.0.22000.0",
        "max_version_tested": "10.0.26100.0",
    }


def component_policy(path: str, body: bytes, license_name: str = "MIT") -> dict:
    return {
        "path": path,
        "sha256": sha(body),
        "components": [
            {
                "name": "Synthetic original fixture",
                "license": license_name,
                "mandatory_fee": False,
                "rights_evidence_sha256": "1" * 64,
            }
        ],
    }


class MsixDevelopmentTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.workspace = Path(self.temp.name).resolve(strict=True)
        self.root = self.workspace / "payload"
        self.root.mkdir()
        for name in EXES:
            self.put(name, image_stub(False))
        self.put(DLL, image_stub(True))
        for name, size in LOGO_SIZES.items():
            self.put(name, rgba_png(size))
        for name in ("LICENSE", "README.md", "SECURITY.md", "CONTRIBUTING.md"):
            self.put(name, ("Synthetic " + name).encode("ascii"))
        for name in NOTICE_NAMES:
            body = b"Synthetic LICENSE" if name == APPLICATION_NOTICE else ("Synthetic " + name).encode("ascii")
            self.put("licenses/" + name, body)
        self.notices = {
            "notices": [
                {"title": "Synthetic " + str(i), "group": "Other", "source": name}
                for i, name in enumerate(NOTICE_NAMES)
            ]
        }
        self.put(NOTICES, encoded(self.notices))
        self.runtime = {
            "product": "FlitzZip",
            "package_version": "0.8.0",
            "platform": "windows-x64",
            "gpu_backend": {"vendor": "AMD", "api": "HIP", "enabled": False, "arch": "release"},
            "packaged_runtime_files": [
                {
                    "name": "libzstd.dll",
                    "version": "1.5.7",
                    "sha256": sha(image_stub(True)),
                    "source_package_sha256": "2" * 64,
                    "reason": "Synthetic codec compatibility role",
                }
            ],
            "host_prerequisites": [],
        }
        self.put(RUNTIME, encoded(self.runtime))
        self.policy = {
            "schema": "flitz-msix-readiness/1",
            "kind": "desktop-packed",
            "version_rule": "desktop-unassessed",
            "binary_components": [component_policy(name, image_stub(False)) for name in EXES]
            + [component_policy(DLL, image_stub(True))],
            "wim_compatibility": {"backend": "first-party-original", "parity_receipt_sha256": "3" * 64},
            "host_prerequisites": [],
        }
        self.who = msix.identity(identity_input())

    def put(self, name: str, body: bytes) -> None:
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(body)

    def fresh_inventory(self) -> dict:
        value, _ = msix.observe(self.root)
        return value

    def validate(self, expected: object | None = None, policy: dict | None = None) -> dict:
        return msix.validate(
            self.root,
            self.fresh_inventory() if expected is None else expected,
            self.who,
            msix.store_policy(self.policy if policy is None else policy),
        )

    def assert_hold(self, phrase: str, expected: object | None = None, policy: dict | None = None) -> None:
        with self.assertRaisesRegex(msix.AdmissionError, phrase):
            self.validate(expected, policy)

    def set_runtime(self) -> None:
        self.put(RUNTIME, encoded(self.runtime))

    def store_projection_input(self) -> None:
        self.put("docs/cli.md", b"Synthetic CLI guide")
        self.put("docs/archive-format-support.md", b"Synthetic archive guide")
        self.put("docs/development/internal.md", b"Synthetic internal guide")

    def project(self, target: Path, policy: dict | None = None, who: dict | None = None) -> dict:
        return msix.project_store_stage(
            self.root,
            self.fresh_inventory(),
            self.who if who is None else who,
            msix.store_policy(self.policy if policy is None else policy),
            target,
        )

    def test_store_projection_exact_payload_sibling_manifest(self) -> None:
        self.store_projection_input()
        source_before = self.fresh_inventory()
        target = self.workspace / "flitz-store-stage-positive"
        report = self.project(target)
        self.assertEqual(self.fresh_inventory(), source_before)
        self.assertEqual(set(path.name for path in target.iterdir()), {"payload", "AppxManifest.xml"})
        payload = target / "payload"
        measured, _ = msix.observe(payload)
        source_rows = {row["path"]: row for row in source_before["files"]}
        paths = {
            *EXES,
            DLL,
            RUNTIME,
            NOTICES,
            "LICENSE",
            "SECURITY.md",
            "docs/cli.md",
            "docs/archive-format-support.md",
            *LOGO_SIZES,
            *("licenses/" + name for name in NOTICE_NAMES),
        }
        self.assertEqual(measured["files"], [source_rows[name] for name in sorted(paths)])
        for name in paths:
            self.assertEqual((payload / name).read_bytes(), (self.root / name).read_bytes())
            self.assertFalse(os.path.samefile(payload / name, self.root / name))
        manifest = (target / "AppxManifest.xml").read_bytes()
        self.assertEqual(manifest, msix.render_manifest(self.who))
        self.assertEqual(report["development_manifest"], {"bytes": len(manifest), "sha256": sha(manifest)})
        self.assertEqual(report["scope"], "PRIVATE_SYNTHETIC_STORE_STAGE_ONLY")
        self.assertEqual(report["excluded_nonbinary_files"], 3)
        self.assertFalse(report["package_ready"])
        self.assertFalse(report["store_submission"])
        self.assertFalse(report["tool_launch"])
        self.assertEqual(report["commercial_title_and_runtime_rights"], "UNASSESSED")

    def test_store_projection_blocks_active_wimlib_before_output(self) -> None:
        self.store_projection_input()
        target = self.workspace / "flitz-store-stage-wimlib"
        self.put("bin/libwim-15.dll", image_stub(True))
        policy = copy.deepcopy(self.policy)
        policy["binary_components"].append(component_policy("bin/libwim-15.dll", image_stub(True)))
        with self.assertRaisesRegex(msix.AdmissionError, "active wimlib"):
            self.project(target, policy)
        self.assertFalse(target.exists())

    def test_store_projection_blocks_unreviewed_components_or_parity_before_output(self) -> None:
        self.store_projection_input()
        for case in ("fee", "parity", "extra"):
            with self.subTest(case=case):
                target = self.workspace / ("flitz-store-stage-" + case)
                policy = copy.deepcopy(self.policy)
                if case == "fee":
                    policy["binary_components"][0]["components"][0]["mandatory_fee"] = True
                elif case == "parity":
                    policy["wim_compatibility"] = {"backend": "unassessed", "parity_receipt_sha256": None}
                else:
                    self.put("bin/extra.exe", image_stub(False))
                with self.assertRaises(msix.AdmissionError):
                    self.project(target, policy)
                self.assertFalse(target.exists())

    def test_store_projection_missing_required_document_or_real_identity_refused(self) -> None:
        target = self.workspace / "flitz-store-stage-docs"
        with self.assertRaisesRegex(msix.AdmissionError, "required payload missing"):
            self.project(target)
        self.assertFalse(target.exists())
        self.store_projection_input()
        real_claim = identity_input()
        real_claim["origin"] = "partner-center"
        with self.assertRaisesRegex(msix.AdmissionError, "real Store projection rights"):
            self.project(target, who=msix.identity(real_claim))
        self.assertFalse(target.exists())

    def test_store_projection_exclusive_and_overlap_refusals(self) -> None:
        self.store_projection_input()
        target = self.workspace / "flitz-store-stage-existing"
        target.mkdir()
        (target / "sentinel").write_bytes(b"untouched")
        with self.assertRaisesRegex(msix.AdmissionError, "output must be absent"):
            self.project(target)
        self.assertEqual((target / "sentinel").read_bytes(), b"untouched")
        nested = self.root / "flitz-store-stage-overlap"
        with self.assertRaisesRegex(msix.AdmissionError, "output role or overlap"):
            self.project(nested)
        self.assertFalse(nested.exists())

    def test_store_projection_retains_failed_partial_not_manifest(self) -> None:
        self.store_projection_input()
        target = self.workspace / "flitz-store-stage-mutated"
        copy_member = msix.projection_copy_member
        calls = 0

        def mutate_after_copy(*args) -> tuple:
            nonlocal calls
            mark = copy_member(*args)
            calls += 1
            if calls == 1:
                self.put("docs/development/internal.md", b"changed unrelated file")
            return mark

        with (
            mock.patch.object(msix, "projection_copy_member", side_effect=mutate_after_copy),
            self.assertRaises(msix.AdmissionError),
        ):
            self.project(target)
        self.assertTrue((target / "payload").is_dir())
        self.assertFalse((target / "AppxManifest.xml").exists())
        self.assertGreater(calls, 0)
        self.assertTrue(any(path.is_file() for path in (target / "payload").rglob("*")))

    def replace_with_equal_body(self, path: Path, mark: tuple) -> None:
        # Distinct ordinary file with the same bytes. This is a controlled
        # fixture replacement, not a native hostile-process or ACL proof.
        replacement = self.workspace / "same-byte-replacement"
        self.assertFalse(replacement.exists())
        replacement.write_bytes(path.read_bytes())
        self.assertNotEqual(msix.stamp(replacement.lstat())[:2], mark[:2])
        replacement.replace(path)
        self.assertNotEqual(msix.stamp(path.lstat())[:2], mark[:2])

    def test_store_projection_equal_byte_member_replacement_held(self) -> None:
        self.store_projection_input()
        target = self.workspace / "flitz-store-stage-same-member"
        copy_member = msix.projection_copy_member
        replaced: list[Path] = []

        def replace_member(source: Path, destination: Path, source_mark: tuple, row: dict) -> tuple:
            mark = copy_member(source, destination, source_mark, row)
            if not replaced:
                self.replace_with_equal_body(destination, mark)
                self.assertEqual(sha(destination.read_bytes()), row["sha256"])
                replaced.append(destination)
            return mark

        with (
            mock.patch.object(msix, "projection_copy_member", side_effect=replace_member),
            self.assertRaisesRegex(msix.AdmissionError, "projection output member identity changed"),
        ):
            self.project(target)
        self.assertEqual(len(replaced), 1)
        self.assertTrue(replaced[0].is_file())
        self.assertTrue((target / "payload").is_dir())
        self.assertFalse((target / "AppxManifest.xml").exists())

    def test_store_projection_equal_byte_manifest_replacement_held(self) -> None:
        self.store_projection_input()
        target = self.workspace / "flitz-store-stage-same-manifest"
        write_manifest = msix.projection_write_manifest
        replaced: list[Path] = []

        def replace_manifest(path: Path, body: bytes) -> tuple[dict, tuple]:
            pin, mark = write_manifest(path, body)
            self.replace_with_equal_body(path, mark)
            self.assertEqual(sha(path.read_bytes()), pin["sha256"])
            replaced.append(path)
            return pin, mark

        with (
            mock.patch.object(msix, "projection_write_manifest", side_effect=replace_manifest),
            self.assertRaisesRegex(msix.AdmissionError, "file identity or extent"),
        ):
            self.project(target)
        self.assertEqual(replaced, [target / "AppxManifest.xml"])
        self.assertTrue(replaced[0].is_file())
        self.assertTrue((target / "payload").is_dir())

    def test_exact_manifest_structure_and_version(self) -> None:
        output = self.validate()
        self.assertFalse(output["package_ready"])
        self.assertEqual(output["scope"], "MATCHED_PRIVATE_DEVELOPMENT_INVENTORY_ONLY")
        self.assertEqual(output["commercial_title_and_runtime_rights"], "UNASSESSED")
        self.assertEqual(output["store_version_policy"], "DESKTOP_STORE_VERSION_RULE_UNASSESSED")
        self.assertEqual(output["wim_compatibility"], "UNASSESSED_EXTERNAL_PARITY_REQUIRED")
        self.assertEqual(output["identity_origin"], "synthetic-test")
        root = ET.fromstring(output["manifest_xml"])
        f = "{" + msix.FOUNDATION + "}"
        u = "{" + msix.UAP + "}"
        u3 = "{" + msix.UAP3 + "}"
        u10 = "{" + msix.UAP10 + "}"
        desktop = "{" + msix.DESKTOP + "}"
        rc = "{" + msix.RESCAP + "}"
        self.assertEqual(root.tag, f + "Package")
        self.assertEqual(root.attrib, {"IgnorableNamespaces": "uap uap3 uap10 desktop rescap"})
        self.assertEqual(
            [x.tag for x in root],
            [
                f + "Identity",
                f + "Properties",
                f + "Resources",
                f + "Dependencies",
                f + "Capabilities",
                f + "Applications",
            ],
        )
        self.assertEqual(
            root.find(f + "Identity").attrib,
            {
                "Name": identity_input()["name"],
                "Publisher": identity_input()["publisher"],
                "Version": "0.8.0.0",
                "ProcessorArchitecture": "x64",
            },
        )
        props = root.find(f + "Properties")
        self.assertEqual(props.find(f + "DisplayName").text, identity_input()["display_name"])
        self.assertEqual(props.find(f + "Logo").text, "resources\\brand\\msix\\StoreLogo.png")
        self.assertEqual(root.find(f + "Resources").find(f + "Resource").attrib, {"Language": "en-us"})
        self.assertEqual(
            root.find(f + "Dependencies").find(f + "TargetDeviceFamily").attrib,
            {
                "Name": "Windows.Desktop",
                "MinVersion": "10.0.22000.0",
                "MaxVersionTested": "10.0.26100.0",
            },
        )
        caps = root.find(f + "Capabilities")
        self.assertEqual([(node.tag, node.attrib) for node in caps], [(rc + "Capability", {"Name": "runFullTrust"})])
        apps = root.find(f + "Applications")
        self.assertEqual(len(apps), 1)
        app = apps[0]
        self.assertEqual(
            app.attrib,
            {
                "Id": "FlitzZip",
                "Executable": "bin\\FlitzZip.exe",
                u10 + "RuntimeBehavior": "packagedClassicApp",
                u10 + "TrustLevel": "mediumIL",
            },
        )
        self.assertEqual([x.tag for x in app], [u + "VisualElements", f + "Extensions"])
        self.assertEqual(app[0].attrib["Square44x44Logo"], "resources\\brand\\msix\\Square44x44Logo.png")
        self.assertEqual(app[0].attrib["Square150x150Logo"], "resources\\brand\\msix\\Square150x150Logo.png")
        extensions = app[1]
        self.assertEqual(extensions.attrib, {})
        self.assertEqual([x.tag for x in extensions], [u3 + "Extension"])
        cli = extensions[0]
        self.assertEqual(
            cli.attrib,
            {
                "Category": "windows.appExecutionAlias",
                "Executable": "bin\\flitzzip_cli.exe",
                "EntryPoint": "Windows.FullTrustApplication",
            },
        )
        self.assertEqual([x.tag for x in cli], [u3 + "AppExecutionAlias"])
        self.assertEqual(cli[0].attrib, {})
        self.assertEqual([x.tag for x in cli[0]], [desktop + "ExecutionAlias"])
        self.assertEqual(cli[0][0].attrib, {"Alias": "flitzzip_cli.exe"})
        self.assertEqual(len(cli[0][0]), 0)
        inventory = self.fresh_inventory()
        self.assertEqual(output["inventory_sha256"], sha(msix.json_bytes(inventory)))
        self.assertEqual(output["file_count"], len(inventory["files"]))
        self.assertEqual(output["total_bytes"], sum(row["bytes"] for row in inventory["files"]))

    def test_cli_alias_payload_cannot_be_omitted(self) -> None:
        manifest = self.validate()["manifest_xml"]
        self.assertIn('Executable="bin\\flitzzip_cli.exe"', manifest)
        self.assertIn('Alias="flitzzip_cli.exe"', manifest)
        original = self.root / "bin/flitzzip_cli.exe"
        original.unlink()
        self.assert_hold("required installed application or logo missing")

    def test_inventory_complete_sorted_deterministic(self) -> None:
        first, _ = msix.observe(self.root)
        second, _ = msix.observe(self.root, first)
        self.assertEqual(first, second)
        actual = {
            path.relative_to(self.root).as_posix(): (path.stat().st_size, sha(path.read_bytes()))
            for path in self.root.rglob("*")
            if path.is_file()
        }
        self.assertEqual([row["path"] for row in first["files"]], sorted(actual))
        self.assertEqual({row["path"]: (row["bytes"], row["sha256"]) for row in first["files"]}, actual)
        self.assertEqual(first["total_bytes"], sum(value[0] for value in actual.values()))

    def test_inventory_extra_missing_size_and_digest_refused(self) -> None:
        expected = self.fresh_inventory()
        self.put("docs/extra.txt", b"extra")
        self.assert_hold("missing or unexpected", expected)
        (self.root / "docs/extra.txt").unlink()
        (self.root / "docs").rmdir()
        original = (self.root / "README.md").read_bytes()
        (self.root / "README.md").unlink()
        self.assert_hold("missing or unexpected", expected)
        self.put("README.md", original + b"x")
        self.assert_hold("extent differs", expected)
        self.put("README.md", b"x" * len(original))
        self.assert_hold("digest differs", expected)

    def test_path_grammar_and_reserved_aliases(self) -> None:
        bad = [
            "../escape",
            "/absolute",
            "a//b",
            "a/../b",
            "a/./b",
            "a\\b",
            "a/b.",
            "a/ b",
            "a/CON.txt",
            "a/LPT1",
            "a/COM2 .txt",
            "foo:bar",
            "a/with%escape",
            "AppxManifest.xml",
            "a/appxmetadata/x",
            "a/" + "x/" * 16 + "b",
            "a/\x7f",
        ]
        for name in bad:
            with self.subTest(name=name), self.assertRaises(msix.AdmissionError):
                msix.relative_name(name)
        for name in ("docs/README.md", "resources/brand/icon.png", "a/file with space.txt"):
            self.assertEqual(msix.relative_name(name), name)
        expected = self.fresh_inventory()
        clone = copy.deepcopy(expected)
        row = dict(clone["files"][0])
        row["path"] = row["path"].swapcase()
        clone["files"].append(row)
        clone["files"].sort(key=lambda item: item["path"])
        clone["total_bytes"] += row["bytes"]
        self.assert_hold("path alias", clone)

    def test_reparse_and_hardlink_refused(self) -> None:
        if os.name == "posix":
            alias = self.root / "symlink.txt"
            alias.symlink_to(self.root / "README.md")
            with self.assertRaisesRegex(msix.AdmissionError, "non-regular"):
                msix.observe(self.root)
            alias.unlink()
        # Do not request symlink privileges or change system policy on Windows.
        hard = self.root / "hardlink.txt"
        os.link(self.root / "README.md", hard)
        with self.assertRaisesRegex(msix.AdmissionError, "hard-linked"):
            msix.observe(self.root)

    def test_empty_directory_and_control_inside_payload_refused(self) -> None:
        empty = self.root / "empty"
        empty.mkdir()
        with self.assertRaisesRegex(msix.AdmissionError, "empty package directory"):
            msix.observe(self.root)
        empty.rmdir()
        controls = self.write_controls()
        self.put("inside.json", encoded(identity_input()))
        _, stderr, code = self.cli(
            [
                "validate",
                "--root",
                str(self.root),
                "--identity",
                str(self.root / "inside.json"),
                "--policy",
                str(controls["policy"]),
                "--inventory",
                str(controls["inventory"]),
            ]
        )
        self.assertEqual(code, 1)
        self.assertIn("control inside package root", stderr)

    def test_strict_json_and_typed_extent(self) -> None:
        invalid = [b"", b'{"a":1,"a":2}', b'{"x":1.0}', b'{"x":1e309}', b'{"x":NaN}', b"\xff", b"["]
        for body in invalid:
            with self.subTest(body=body), self.assertRaises(msix.AdmissionError):
                msix.strict_json(body)
        self.assertEqual(msix.strict_json(b'{"x":12,"y":false}'), {"x": 12, "y": False})
        expected = self.fresh_inventory()
        for value in (True, -1, 2.0, 512 * 1024 * 1024 + 1):
            clone = copy.deepcopy(expected)
            clone["files"][0]["bytes"] = value
            self.assert_hold("inventory member extent", clone)

    def test_missing_logo_refused_and_png_geometry(self) -> None:
        name = "resources/brand/msix/Square44x44Logo.png"
        (self.root / name).unlink()
        self.assert_hold("required installed application or logo missing")
        self.put(name, rgba_png(45))
        self.assert_hold("PNG required base geometry")
        corrupt = bytearray(rgba_png(44))
        corrupt[-1] ^= 1
        self.put(name, bytes(corrupt))
        self.assert_hold("PNG chunk checksum")
        self.put(name, rgba_png(44) + b"x")
        self.assert_hold("PNG terminal extent")

    def test_binary_header_and_non_application_code_refused(self) -> None:
        name = EXES[0]
        for body, phrase in (
            (image_stub(False, 0x14C), "PE x64 geometry"),
            (image_stub(True), "PE DLL/executable type"),
            (b"", "binary header missing"),
            (b"MZ" + bytes(63), "PE header position"),
        ):
            self.put(name, body)
            self.assert_hold(phrase)
        self.put(name, image_stub(False))
        for path, body, phrase in (
            ("bin/driver.sys", b"x", "non-application executable or driver"),
            ("bin/setup.msi", b"x", "non-application executable or driver"),
            ("bin/helper.exe", image_stub(False), "unexpected executable"),
            ("docs/hidden.txt", image_stub(False), "undeclared PE-like file"),
        ):
            self.put(path, body)
            self.assert_hold(phrase)
            destination = self.root / path
            destination.unlink()
            if path.startswith("docs/"):
                destination.parent.rmdir()

    def test_runtime_digest_extra_dll_version_and_hip_refused(self) -> None:
        original = copy.deepcopy(self.runtime)
        self.runtime["packaged_runtime_files"][0]["sha256"] = "0" * 64
        self.set_runtime()
        self.assert_hold("runtime file digest differs")
        self.runtime = copy.deepcopy(original)
        self.runtime["package_version"] = "0.9.0"
        self.set_runtime()
        self.assert_hold("runtime existing version differs")
        self.runtime = copy.deepcopy(original)
        self.runtime["gpu_backend"]["enabled"] = 1
        self.set_runtime()
        self.assert_hold("runtime GPU identity")
        self.runtime = copy.deepcopy(original)
        self.runtime["gpu_backend"]["enabled"] = True
        self.set_runtime()
        self.assert_hold("runtime GPU target roster")
        self.runtime["gpu_backend"]["arch"] = "gfx1201"
        self.set_runtime()
        self.assert_hold("GPU kernel module mismatch")
        self.runtime = copy.deepcopy(original)
        self.set_runtime()
        self.put("bin/extra.dll", image_stub(True))
        policy = copy.deepcopy(self.policy)
        policy["binary_components"].append(component_policy("bin/extra.dll", image_stub(True)))
        self.assert_hold("runtime DLL roster differs", policy=policy)

    def test_gpu_manifest_admits_claims_only_and_rejects_host_bundle(self) -> None:
        kernel = "bin/flitzzip_hip_kernels.dll"
        kernel_data = image_stub(True)
        self.put(kernel, kernel_data)
        self.runtime["gpu_backend"].update({"enabled": True, "arch": "gfx1201"})
        self.runtime["packaged_runtime_files"].append(
            {
                "name": "flitzzip_hip_kernels.dll",
                "version": "0.8.0",
                "sha256": sha(kernel_data),
                "source_kind": "first-party-native",
                "reason": "Synthetic kernel fixture",
            }
        )
        self.runtime["host_prerequisites"] = [
            {
                "name": "AMD HIP runtime",
                "installed_by_flitzzip": False,
                "required_runtime_dll": "amdhip64_7.dll",
                "build_sdk_runtime_sha256": "4" * 64,
                "build_sdk_runtime_size_bytes": 100,
                "reason": "Synthetic externally installed runtime role",
            }
        ]
        self.set_runtime()
        policy = copy.deepcopy(self.policy)
        policy["binary_components"].append(component_policy(kernel, kernel_data))
        self.assert_hold("host prerequisite evidence missing", policy=policy)
        policy["host_prerequisites"] = [
            {"runtime_dll": "amdhip64_7.dll", "mandatory_fee": False, "rights_evidence_sha256": "6" * 64},
        ]
        self.assertFalse(self.validate(policy=policy)["package_ready"])
        policy["host_prerequisites"][0]["mandatory_fee"] = 0
        self.assert_hold("host prerequisite fee or unassessed", policy=policy)
        policy["host_prerequisites"][0]["mandatory_fee"] = False
        self.runtime["host_prerequisites"][0]["installed_by_flitzzip"] = True
        self.set_runtime()
        self.assert_hold("host prerequisite must not be installed", policy=policy)
        self.runtime["host_prerequisites"][0]["installed_by_flitzzip"] = False
        self.runtime["host_prerequisites"][0]["required_runtime_dll"] = "other.dll"
        self.set_runtime()
        self.assert_hold("host runtime identity or bundled", policy=policy)

    def test_wimlib_never_silently_admitted_or_removed(self) -> None:
        name = "bin/libwim-15.dll"
        wim_body = image_stub(True)
        self.put(name, wim_body)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"].append(component_policy(name, wim_body))
        self.runtime["packaged_runtime_files"].append(
            {
                "name": "libwim-15.dll",
                "version": "1.14.5",
                "sha256": sha(wim_body),
                "source_package_sha256": "5" * 64,
                "reason": "Synthetic existing incompatible runtime",
            }
        )
        self.set_runtime()
        inventory = self.fresh_inventory()
        self.assertIn(name, [row["path"] for row in inventory["files"]])
        self.assert_hold("active wimlib copyleft runtime forbidden", inventory, policy)
        (self.root / name).unlink()
        self.runtime["packaged_runtime_files"].pop()
        self.set_runtime()
        policy["binary_components"].pop()
        policy["wim_compatibility"] = {"backend": "unassessed", "parity_receipt_sha256": None}
        self.assert_hold("WIM compatibility replacement evidence missing", policy=policy)

    def test_copyleft_unknown_component_and_false_rights_claims_refused(self) -> None:
        for name in ("AGPL-3.0-only", "GPL-3.0-only", "LGPL-2.1-only", "NOASSERTION", [], 0):
            policy = copy.deepcopy(self.policy)
            policy["binary_components"][0]["components"][0]["license"] = name
            self.assert_hold("forbidden or unassessed active component license", policy=policy)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"][0]["components"][0]["name"] = "wimlib"
        self.assert_hold("active wimlib component forbidden", policy=policy)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"][0]["components"][0]["mandatory_fee"] = 0
        self.assert_hold("component fee or unassessed", policy=policy)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"][0]["components"][0]["rights_evidence_sha256"] = "not-a-digest"
        self.assert_hold("rights evidence identity", policy=policy)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"][0]["sha256"] = "f" * 64
        self.assert_hold("binary policy digest differs", policy=policy)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"].pop()
        self.assert_hold("missing binary component policy", policy=policy)

    def test_notice_roster_unchanged_and_duplicate_refused(self) -> None:
        self.notices["notices"].pop()
        self.put(NOTICES, encoded(self.notices))
        self.assert_hold("historical license notice roster changed")
        self.notices["notices"].append({"title": "Original", "group": "Other", "source": NOTICE_NAMES[-1]})
        self.notices["notices"].append(self.notices["notices"][0])
        self.put(NOTICES, encoded(self.notices))
        self.assert_hold("duplicate license notice source")
        self.notices["notices"].pop()
        self.put(NOTICES, encoded(self.notices))
        self.put("licenses/" + APPLICATION_NOTICE, b"inconsistent")
        self.assert_hold("application notice differs")

    def test_opened_stamp_diagnostic_keeps_every_field_strict(self) -> None:
        baseline = (1, 2, 3, 4, 5, 6, 7, 8)
        msix.require_opened_stamp(baseline, baseline)
        for ordinal in range(8):
            with self.subTest(ordinal=ordinal):
                altered = tuple(value + int(i == ordinal) for i, value in enumerate(baseline))
                with self.assertRaisesRegex(msix.AdmissionError, rf"stamp field mask 0x{1 << ordinal:02x}"):
                    msix.require_opened_stamp(altered, baseline)
        with self.assertRaisesRegex(msix.AdmissionError, "stamp field mask 0xff"):
            msix.require_opened_stamp(tuple(value + 1 for value in baseline), baseline)

    def test_windows_read_views_exact_suffix_birthtime_and_change_time(self) -> None:
        named = (7, 11, stat.S_IFREG | 0o777, 1, 13, 31, 17, 32)
        held = (7, 11, stat.S_IFREG | 0o666, 1, 13, 31, 29, 32)
        reason = "synthetic Windows view refused"
        msix.windows_file_views("member.ExE", named, held, 17, 17, reason)
        for extension in (".bat", ".CMD", ".Com"):
            msix.windows_file_views("member" + extension, named, held, 17, 17, reason)
        plain = named[:2] + (stat.S_IFREG | 0o666,) + named[3:]
        msix.windows_file_views("member.exe.txt", plain, held, 17, 17, reason)
        readonly_named = (7, 11, stat.S_IFREG | 0o555, 1, 13, 31, 17, 33)
        readonly_held = (7, 11, stat.S_IFREG | 0o444, 1, 13, 31, 29, 33)
        msix.windows_file_views("member.cmd", readonly_named, readonly_held, 17, 17, reason)

        def changed(values, ordinal, value):
            return values[:ordinal] + (value,) + values[ordinal + 1 :]

        for ordinal, value in ((0, 8), (1, 12), (2, stat.S_IFREG | 0o777), (3, 2), (4, 14), (5, 32), (7, 33)):
            with self.subTest(field=ordinal), self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.windows_file_views("member.exe", named, changed(held, ordinal, value), 17, 17, reason)
        for ordinal in (0, 1):
            with self.subTest(zero_identity=ordinal), self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.windows_file_views(
                    "member.exe", changed(named, ordinal, 0), changed(held, ordinal, 0), 17, 17, reason
                )
        for attrs in (0x410, 0x400):
            with self.subTest(attrs=attrs), self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.windows_file_views("member.exe", changed(named, 7, attrs), changed(held, 7, attrs), 17, 17, reason)
        for name in ("member.txt", "member.exe ", "member.exe."):
            with self.subTest(name=name), self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.windows_file_views(name, named, held, 17, 17, reason)
        for nb, hb in ((17, 18), (18, 17), (0, 0), (True, 1)):
            with self.subTest(birth=(nb, hb)), self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.windows_file_views("member.exe", named, held, nb, hb, reason)
        with self.assertRaisesRegex(msix.AdmissionError, reason):
            msix.windows_file_views("member.exe", changed(named, 6, 18), held, 17, 17, reason)
        with self.assertRaisesRegex(msix.AdmissionError, reason):
            msix.windows_file_views("member.exe", named, changed(held, 6, 0), 17, 17, reason)

    def test_windows_repeat_full_views_and_explicit_close_finalization(self) -> None:
        named = (7, 11, stat.S_IFREG | 0o777, 1, 13, 31, 17, 32)
        held = (7, 11, stat.S_IFREG | 0o666, 1, 13, 31, 29, 32)
        reason = "synthetic Windows view refused"
        for baseline in (named, held):
            msix.require_repeat_stamp(baseline, baseline, 17, 17, reason)
            for ordinal in range(8):
                modified = tuple(value + int(i == ordinal) for i, value in enumerate(baseline))
                with self.subTest(field=ordinal), self.assertRaisesRegex(msix.AdmissionError, reason):
                    msix.require_repeat_stamp(modified, baseline, 17, 17, reason)
            with self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.require_repeat_stamp(baseline, baseline, 18, 17, reason)
        # Existing close finalization is allowed only for a newly written file.
        finalized = named[:5] + (32,) + named[6:]
        with self.assertRaisesRegex(msix.AdmissionError, reason):
            msix.windows_file_views("member.exe", finalized, held, 17, 17, reason)
        msix.windows_file_views("member.exe", finalized, held, 17, 17, reason, after_write=True)
        for invalid in (finalized[:1] + (12,) + finalized[2:], finalized[:4] + (14,) + finalized[5:]):
            with self.assertRaisesRegex(msix.AdmissionError, reason):
                msix.windows_file_views("member.exe", invalid, held, 17, 17, reason, after_write=True)

    def test_windows_first_named_read_repeat_before_held_close(self) -> None:
        data = b"abc"
        path = Path("member.exe")

        data_extent = len(data)

        def info(mode, ctime, birth, inode=11, extent=data_extent):
            return SimpleNamespace(
                st_dev=7,
                st_ino=inode,
                st_mode=mode,
                st_nlink=1,
                st_size=extent,
                st_mtime_ns=31,
                st_ctime_ns=ctime,
                st_birthtime_ns=birth,
                st_file_attributes=32,
            )

        named = info(stat.S_IFREG | 0o777, 17, 17)
        held = info(stat.S_IFREG | 0o666, 29, 17)
        for changed in (info(named.st_mode, 18, 17), info(named.st_mode, 17, 18)):
            context = mock.MagicMock()
            stream = context.__enter__.return_value
            stream.fileno.return_value = 123
            stream.read.side_effect = [data, b""]
            with (
                self.subTest(changed=changed),
                mock.patch.object(Path, "lstat", side_effect=[named, changed]) as named_reads,
                mock.patch.object(msix.os, "open", return_value=123),
                mock.patch.object(msix.os, "fdopen", return_value=context),
                mock.patch.object(msix.os, "fstat", side_effect=[held, held]) as held_reads,
                mock.patch.object(msix, "read_file_views", return_value=(msix.stamp(held), 17)),
                self.assertRaisesRegex(msix.AdmissionError, "first named file changed during read"),
            ):
                msix.stable_read(path, msix.stamp(named), len(data), len(data))
            self.assertEqual(named_reads.call_count, 2)
            self.assertEqual(held_reads.call_count, 2)
            self.assertEqual(stream.read.call_count, 2)
            context.__exit__.assert_called_once()
        context = mock.MagicMock()
        stream = context.__enter__.return_value
        stream.fileno.return_value = 123
        stream.read.side_effect = [data, b""]
        with (
            mock.patch.object(Path, "lstat", side_effect=[named, named, named]) as named_reads,
            mock.patch.object(msix.os, "open", return_value=123),
            mock.patch.object(msix.os, "fdopen", return_value=context),
            mock.patch.object(msix.os, "fstat", side_effect=[held, held]),
            mock.patch.object(msix, "read_file_views", return_value=(msix.stamp(held), 17)),
        ):
            self.assertEqual(
                msix.stable_read(path, msix.stamp(named), len(data), len(data)),
                (hashlib.sha256(data).hexdigest(), data),
            )
        self.assertEqual(named_reads.call_count, 3)
        context.__exit__.assert_called_once()

    def test_windows_projection_first_named_repeat_before_output_flush(self) -> None:
        data = b"abc"
        source, destination = Path("source.exe"), Path("destination.exe")

        data_extent = len(data)

        def info(mode, ctime, birth, inode=11, extent=data_extent):
            return SimpleNamespace(
                st_dev=7,
                st_ino=inode,
                st_mode=mode,
                st_nlink=1,
                st_size=extent,
                st_mtime_ns=31,
                st_ctime_ns=ctime,
                st_birthtime_ns=birth,
                st_file_attributes=32,
            )

        named = info(stat.S_IFREG | 0o777, 17, 17)
        held = info(stat.S_IFREG | 0o666, 29, 17)
        target = info(stat.S_IFREG | 0o666, 40, 40, inode=12, extent=0)
        row = {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
        for changed in (info(named.st_mode, 18, 17), info(named.st_mode, 17, 18)):
            source_context, target_context = mock.MagicMock(), mock.MagicMock()
            src, dst = source_context.__enter__.return_value, target_context.__enter__.return_value
            src.fileno.return_value, dst.fileno.return_value = 123, 124
            src.read.side_effect = [data, b""]
            dst.write.return_value = len(data)
            with (
                self.subTest(changed=changed),
                mock.patch.object(msix, "canonical", return_value=source),
                mock.patch.object(msix, "projection_absent"),
                mock.patch.object(Path, "lstat", side_effect=[named, changed]) as named_reads,
                mock.patch.object(msix.os, "open", side_effect=[123, 124]),
                mock.patch.object(msix.os, "fdopen", side_effect=[source_context, target_context]),
                mock.patch.object(msix.os, "fstat", side_effect=[held, target, held]) as held_reads,
                mock.patch.object(msix, "read_file_views", return_value=(msix.stamp(held), 17)),
                mock.patch.object(msix.os, "fsync") as flushed,
                self.assertRaisesRegex(msix.AdmissionError, "projection first named source changed"),
            ):
                msix.projection_copy_member(source, destination, msix.stamp(named), row)
            self.assertEqual(named_reads.call_count, 2)
            self.assertEqual(held_reads.call_count, 3)
            self.assertEqual(src.read.call_count, 2)
            dst.write.assert_called_once_with(data)
            dst.flush.assert_not_called()
            flushed.assert_not_called()
            target_context.__exit__.assert_called_once()
            source_context.__exit__.assert_called_once()

    def test_current_application_notice_and_component_notices_are_required(self) -> None:
        baseline = copy.deepcopy(self.notices)
        for source in (
            APPLICATION_NOTICE,
            "third_party/miniz/COMPONENT-NOTICES.txt",
            "third_party/lz4/COMPONENT-NOTICES.txt",
            "third_party/zstd/COMPONENT-NOTICES-1.txt",
            "third_party/zstd/COMPONENT-NOTICES-2.txt",
            "third_party/lhasa/COMPONENT-NOTICES.txt",
        ):
            with self.subTest(source=source):
                self.notices = copy.deepcopy(baseline)
                self.notices["notices"] = [row for row in self.notices["notices"] if row["source"] != source]
                self.put(NOTICES, encoded(self.notices))
                self.assert_hold("historical license notice roster changed")
        self.notices = baseline
        self.notices["notices"][0]["source"] = "LICENSE"
        self.put(NOTICES, encoded(self.notices))
        self.assert_hold("license notice source path")

    def test_explicit_identity_and_no_version_remap(self) -> None:
        for field, value in (
            ("origin", "guess"),
            ("publisher", "Example"),
            ("publisher", "CN="),
            ("publisher", "CN=311729368913984317654407730594956997722"),
            ("name", "a"),
            ("display_name", "bad|name"),
            ("package_version", "1.0.0"),
            ("package_version", "0.8.0-beta.1"),
            ("min_version", "10.0.19041.0"),
            ("max_version_tested", "10.0.21999.0"),
        ):
            candidate = identity_input()
            candidate[field] = value
            with self.subTest(field=field, value=value), self.assertRaises(msix.AdmissionError):
                msix.identity(candidate)
        self.assertEqual(msix.identity(identity_input())["manifest_version"], "0.8.0.0")
        policy = copy.deepcopy(self.policy)
        policy.update({"kind": "uwp", "version_rule": "uwp-major-nonzero-revision-zero"})
        output = msix.preview(self.who, msix.store_policy(policy))
        self.assertEqual(output["store_version_policy"], "UWP_VERSION_RULE_HOLD")
        self.assertFalse(output["package_ready"])
        self.assert_hold("packaged classic application policy required", policy=policy)
        policy["version_rule"] = "desktop-unassessed"
        with self.assertRaisesRegex(msix.AdmissionError, "separately reviewed Store"):
            msix.store_policy(policy)

    def write_controls(self) -> dict[str, Path]:
        inputs = {"identity": identity_input(), "policy": self.policy, "inventory": self.fresh_inventory()}
        paths = {key: self.workspace / (key + ".json") for key in inputs}
        for key, path in paths.items():
            path.write_bytes(encoded(inputs[key]))
        return paths

    @staticmethod
    def cli(argv: list[str]) -> tuple[bytes, str, int]:
        raw = io.BytesIO()
        stderr = io.StringIO()
        with io.TextIOWrapper(raw, encoding="utf-8") as stdout:
            with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
                code = msix.main(argv)
            stdout.flush()
            return raw.getvalue(), stderr.getvalue(), code

    def test_real_cli_inventory_preview_xml_validate_and_hold(self) -> None:
        paths = self.write_controls()
        inventory, stderr, code = self.cli(["inventory", "--root", str(self.root)])
        self.assertEqual((stderr, code), ("", 0))
        self.assertEqual(json.loads(inventory), self.fresh_inventory())
        args = ["--identity", str(paths["identity"]), "--policy", str(paths["policy"])]
        raw, stderr, code = self.cli(["preview", *args])
        self.assertEqual((stderr, code), ("", 0))
        value = json.loads(raw)
        self.assertFalse(value["package_ready"])
        xml, stderr, code = self.cli(["preview", "--xml", *args])
        self.assertEqual(code, 0)
        self.assertIn("DEVELOPMENT MANIFEST ONLY", stderr)
        self.assertEqual(xml.decode("utf-8"), value["manifest_xml"])
        args.extend(["--root", str(self.root), "--inventory", str(paths["inventory"])])
        raw, stderr, code = self.cli(["validate", *args])
        self.assertEqual((stderr, code), ("", 0))
        self.assertFalse(json.loads(raw)["package_ready"])
        self.put("README.md", b"changed")
        raw, stderr, code = self.cli(["validate", *args])
        self.assertEqual((raw, code), (b"", 1))
        self.assertIn("MSIX development admission HOLD", stderr)
        self.assertFalse((self.root / "AppxManifest.xml").exists())

    def store_roster_fixture(self) -> None:
        # Only the owned synthetic fixture, never an engineering or user package.
        for name in ("README.md", "CONTRIBUTING.md"):
            (self.root / name).unlink()
        for name in ("docs/cli.md", "docs/archive-format-support.md"):
            self.put(name, ("Synthetic user document " + name).encode("ascii"))

    def validate_store_roster(self, policy: dict | None = None) -> dict:
        return msix.validate(
            self.root,
            self.fresh_inventory(),
            self.who,
            msix.store_policy(self.policy if policy is None else policy),
            store_roster=True,
        )

    def test_store_shipping_roster_is_separate_and_never_retail_ready(self) -> None:
        self.store_roster_fixture()
        with self.assertRaisesRegex(msix.AdmissionError, "required installed application"):
            self.validate()
        report = self.validate_store_roster()
        expected = {
            *EXES,
            DLL,
            RUNTIME,
            NOTICES,
            "LICENSE",
            "SECURITY.md",
            *LOGO_SIZES,
            "docs/cli.md",
            "docs/archive-format-support.md",
            *("licenses/" + name for name in NOTICE_NAMES),
        }
        self.assertEqual({row["path"] for row in self.fresh_inventory()["files"]}, expected)
        self.assertEqual(report["file_count"], len(expected))
        self.assertEqual(report["scope"], "MATCHED_EXACT_STORE_PAYLOAD_ROSTER_ONLY")
        self.assertEqual(report["store_shipping_roster"], "EXACT_PATHS_AND_OBSERVED_BYTES")
        self.assertFalse(report["package_ready"])
        for gate in (
            "source_document_provenance",
            "real_brand_png_provenance",
            "whole_linkage",
            "active_component_notice_disposition",
        ):
            self.assertTrue(report[gate].startswith("UNASSESSED_EXTERNAL_"))
        self.assertFalse((self.root / "AppxManifest.xml").exists())

    def test_store_shipping_roster_refuses_extra_development_data_without_removing_it(self) -> None:
        self.store_roster_fixture()
        for name in (
            "README.md",
            "CONTRIBUTING.md",
            "docs/development/release-implementation-plan.md",
            "docs/benchmarks/data/example.json",
            "resources/benchmarks/example.bin",
            "source.tar.gz",
            "docs/cli-copy.md",
        ):
            with self.subTest(name=name):
                self.put(name, b"synthetic extra inert body")
                path = self.root / name
                with self.assertRaisesRegex(msix.AdmissionError, "Store exact shipping payload roster differs"):
                    self.validate_store_roster()
                self.assertEqual(path.read_bytes(), b"synthetic extra inert body")
                path.unlink()
                parent = path.parent
                while parent != self.root and not any(parent.iterdir()):
                    parent.rmdir()
                    parent = parent.parent
        self.assertFalse(self.validate_store_roster()["package_ready"])

    def test_store_shipping_roster_requires_user_docs_and_exact_current_notice_sources(self) -> None:
        self.store_roster_fixture()
        path = self.root / "docs/cli.md"
        original = path.read_bytes()
        path.unlink()
        with self.assertRaisesRegex(msix.AdmissionError, "required installed application"):
            self.validate_store_roster()
        self.put("docs/cli.md", original)
        extra = "third_party/unreviewed/NOTICE.txt"
        self.put("licenses/" + extra, b"synthetic additional notice")
        self.notices["notices"].append({"title": "Synthetic extra", "group": "Other", "source": extra})
        self.put(NOTICES, encoded(self.notices))
        with self.assertRaisesRegex(msix.AdmissionError, "Store exact reviewed notice source roster differs"):
            self.validate_store_roster()
        self.assertEqual((self.root / "licenses" / extra).read_bytes(), b"synthetic additional notice")

    def test_store_shipping_roster_cannot_waive_wim_or_component_rights(self) -> None:
        self.store_roster_fixture()
        policy = copy.deepcopy(self.policy)
        policy["wim_compatibility"] = {"backend": "unassessed", "parity_receipt_sha256": None}
        with self.assertRaisesRegex(msix.AdmissionError, "WIM compatibility replacement evidence missing"):
            self.validate_store_roster(policy)
        name = "bin/libwim-15.dll"
        wim_body = image_stub(True)
        self.put(name, wim_body)
        policy = copy.deepcopy(self.policy)
        policy["binary_components"].append(component_policy(name, wim_body))
        self.runtime["packaged_runtime_files"].append(
            {
                "name": "libwim-15.dll",
                "version": "1.14.5",
                "sha256": sha(wim_body),
                "source_package_sha256": "5" * 64,
                "reason": "Synthetic incompatible runtime",
            }
        )
        self.set_runtime()
        with self.assertRaisesRegex(msix.AdmissionError, "active wimlib copyleft runtime forbidden"):
            self.validate_store_roster(policy)
        self.assertEqual((self.root / name).read_bytes(), wim_body)

    def test_store_shipping_roster_cli_is_read_only_and_evidence_only(self) -> None:
        self.store_roster_fixture()
        paths = self.write_controls()
        args = [
            "--identity",
            str(paths["identity"]),
            "--policy",
            str(paths["policy"]),
            "--root",
            str(self.root),
            "--inventory",
            str(paths["inventory"]),
        ]
        raw, stderr, code = self.cli(["validate-store-roster", *args])
        self.assertEqual((stderr, code), ("", 0))
        report = json.loads(raw)
        self.assertEqual(report["scope"], "MATCHED_EXACT_STORE_PAYLOAD_ROSTER_ONLY")
        self.assertFalse(report["package_ready"])
        self.assertEqual(self.fresh_inventory(), json.loads(paths["inventory"].read_bytes()))
        self.assertFalse((self.root / "AppxManifest.xml").exists())


if __name__ == "__main__":
    unittest.main()
