"""Offline provenance, cache and local-feed contracts for scanner provisioning."""

from __future__ import annotations

import hashlib
import io
import json
import subprocess
import tempfile
import unittest
import zipfile
from email.message import Message
from pathlib import Path
from unittest.mock import Mock, patch

from tools import bootstrap_scanners as bootstrap


class ScannerBootstrapTests(unittest.TestCase):
    # Purpose: Own every fixture file outside the published tree.
    # Inputs: One test method. Outputs: A disposable temporary root.
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="scanner-bootstrap-test-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)

    # Purpose: Reject duplicate, malformed and hosted-version-divergent package pins before installation.
    # Inputs: Current manifest plus controlled invalid copies and workflow text.
    # Outputs: Exact current pin admitted; each invalid control raises.
    def test_gitleaks_pin_contract(self):
        pin = bootstrap.read_gitleaks_pin()
        self.assertEqual(pin["version"], "8.30.1")
        manifest = self.root / "pin.json"
        manifest.write_text('{"version":"8.30.1","version":"8.30.1"}', encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "duplicate"):
            bootstrap.read_gitleaks_pin(manifest)
        bad = dict(pin, binary_bytes=True)
        manifest.write_text(json.dumps(bad), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "size pin"):
            bootstrap.read_gitleaks_pin(manifest)
        bad = dict(pin, version="8.30.2")
        manifest.write_text(json.dumps(bad), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "differs from the hosted scanner"):
            bootstrap.read_gitleaks_pin(manifest)

    # Purpose: Build exact offline HTTP response shapes without any real transport.
    # Inputs: Owned bytes, expected fixture URL/status/headers. Outputs: A context-managed in-memory response.
    def download_response(self, payload, url, status=200, headers=()):
        response = io.BytesIO(payload)
        response.getcode = lambda: status
        response.geturl = lambda: url
        response.headers = Message()
        for key, value in headers:
            response.headers[key] = value
        return response

    # Purpose: Admit complete HTTPS bytes and reject oversize/short/changed data without partial publication.
    # Inputs: Controlled in-memory response and exact digest/size pins. Outputs: Verified output or a closed error.
    def test_download_verified_rejects_wrong_bytes_and_transport(self):
        good = b"verified scanner asset"
        digest = hashlib.sha256(good).hexdigest().upper()
        url = "https://github.com/gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_windows_x64.zip"
        output = self.root / "good.bin"
        opener = Mock()
        opener.open.return_value = self.download_response(good, url, headers=(("Content-Length", str(len(good))),))
        with patch.object(bootstrap.urllib.request, "build_opener", return_value=opener):
            bootstrap.download_verified(url, output, len(good), digest)
        self.assertEqual(output.read_bytes(), good)
        self.assertEqual(opener.open.call_args.args[0].full_url, url)
        self.assertEqual(opener.open.call_args.args[0].get_method(), "GET")
        self.assertEqual(opener.open.call_args.kwargs, {"timeout": 60})
        for name, body, reason in (
            ("extra", good + b"x", "exceeds its pinned size"),
            ("wrong", good[:-1] + b"x", "differs from pinned provenance"),
            ("short", good[:-1], "differs from pinned provenance"),
        ):
            with self.subTest(name=name):
                output = self.root / (name + ".bin")
                opener.open.return_value = self.download_response(body, url)
                with (
                    patch.object(bootstrap.urllib.request, "build_opener", return_value=opener),
                    self.assertRaisesRegex(ValueError, reason),
                ):
                    bootstrap.download_verified(url, output, len(good), digest)
                self.assertFalse(output.exists())
        for invalid in ("file:///asset", "https://untrusted.invalid/asset"):
            with (
                patch.object(bootstrap.urllib.request, "build_opener") as build,
                self.assertRaisesRegex(ValueError, "URL or byte budget"),
            ):
                bootstrap.download_verified(invalid, self.root / "refused.bin", len(good), digest)
            build.assert_not_called()
        self.assertFalse((self.root / "refused.bin").exists())

    # Purpose: Ensure callers cannot expand either publisher role or the typed byte/hash budget.
    # Inputs: Exact two publisher paths plus malformed transport, versions and pins. Outputs: Whole pre-open refusal.
    def test_download_publisher_roles_and_typed_pins(self):
        github = "https://github.com/gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_windows_x64.zip"
        nuget = (
            "https://api.nuget.org/v3-flatcontainer/microsoft.cst.devskim.cli/"
            "1.0.100/microsoft.cst.devskim.cli.1.0.100.nupkg"
        )
        self.assertEqual(bootstrap.scanner_download_role(github), "gitleaks")
        self.assertEqual(bootstrap.scanner_download_role(nuget), "devskim")
        output = self.root / "refused.bin"
        good = b"x"
        digest = hashlib.sha256(good).hexdigest().upper()
        invalid_urls = (
            github.replace("https:", "http:"),
            github.replace("github.com", "user@github.com"),
            github.replace("github.com", "github.com:443"),
            github.replace("github.com", "github.com."),
            github.replace("/gitleaks/gitleaks/", "/other/gitleaks/"),
            github.replace("gitleaks_8.30.1_", "gitleaks_8.30.2_"),
            github.replace(".zip", ".exe"),
            github + "?",
            github + "#",
            github + "?x=y",
            github + "#x",
            github + "\n",
            github + " ",
            github + "é",
            github.replace("windows_x64", "linux_x64"),
            nuget.replace("cli.1.0.100.nupkg", "cli.1.0.101.nupkg"),
            nuget.replace("microsoft.cst.devskim.cli/", "other.id/"),
            "https://api.nuget.org/asset",
            "https://github.com/asset",
            5,
        )
        with patch.object(bootstrap.urllib.request, "build_opener") as build:
            for index, value in enumerate(invalid_urls):
                with self.subTest(url_case=index), self.assertRaisesRegex(ValueError, "URL or byte budget"):
                    bootstrap.download_verified(value, output, 1, digest)
            for index, (size, pin) in enumerate(
                (
                    (True, digest),
                    (0, digest),
                    (-1, digest),
                    (1.0, digest),
                    (bootstrap.MAX_DOWNLOAD_BYTES + 1, digest),
                    (1, digest.lower()),
                    (1, "A" * 63),
                    (1, 5),
                )
            ):
                with self.subTest(pin_case=index), self.assertRaisesRegex(ValueError, "URL or byte budget"):
                    bootstrap.download_verified(github, output, size, pin)
            build.assert_not_called()
        self.assertFalse(output.exists())

    # Purpose: Exercise exactly one observed CDN transition, not arbitrary default urllib redirects.
    # Inputs: Authored headers and in-memory response body tripwire. Outputs: Approved GET or fixed refusal.
    def test_download_redirect_is_one_exact_unread_publisher_hop(self):
        github = "https://github.com/gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_windows_x64.zip"
        nuget = (
            "https://api.nuget.org/v3-flatcontainer/microsoft.cst.devskim.cli/"
            "1.0.100/microsoft.cst.devskim.cli.1.0.100.nupkg"
        )
        allowed = (
            "https://release-assets.githubusercontent.com/github-production-release-asset/119190187/"
            "12345678-1234-1234-1234-123456789abc?fixture=authored%2Bvalue"
        )

        def invoke(handler, url, status, locations, uri=None, method="GET"):
            req = bootstrap.urllib.request.Request(url, headers={"Authorization": "fixture"}, method=method)
            req.timeout = 9
            headers = Message()
            for location in locations:
                headers["Location"] = location
            if uri is not None:
                headers["URI"] = uri
            response = Mock()
            response.read.side_effect = AssertionError("redirect body must remain unread")
            try:
                return getattr(handler, "http_error_" + str(status))(req, response, status, "fixture", headers)
            finally:
                response.close.assert_called_once_with()
                response.read.assert_not_called()

        handler = bootstrap.ScannerDownloadRedirect(github, "gitleaks")
        stock_opener = bootstrap.urllib.request.build_opener(handler)
        redirect_handlers = [
            value for value in stock_opener.handlers if isinstance(value, bootstrap.urllib.request.HTTPRedirectHandler)
        ]
        self.assertEqual(redirect_handlers, [handler])
        handler.parent = Mock()
        expected = object()
        handler.parent.open.return_value = expected
        self.assertIs(invoke(handler, github, 302, [allowed]), expected)
        request = handler.parent.open.call_args.args[0]
        self.assertEqual(request.full_url, allowed)
        self.assertEqual(request.get_method(), "GET")
        self.assertIsNone(request.get_header("Authorization"))
        self.assertEqual(request.get_header("Accept-encoding"), "identity")
        self.assertEqual(handler.parent.open.call_args.kwargs, {"timeout": 9})
        with self.assertRaisesRegex(ValueError, "not an approved publisher transition"):
            invoke(handler, allowed, 302, [allowed])
        self.assertEqual(handler.parent.open.call_count, 1)

        # Exercise the downloader's final-URL join with a real redirect handler
        # and a fake transport. No ordinary opener performs a network request.
        payload = b"fixture redirect payload"
        output = self.root / "redirected.bin"
        opener = Mock()

        def mock_build(redirect):
            redirect.parent = Mock()
            redirect.parent.open.return_value = self.download_response(payload, allowed)
            opener.open.side_effect = lambda request, timeout: invoke(redirect, request.full_url, 302, [allowed])
            return opener

        with patch.object(bootstrap.urllib.request, "build_opener", side_effect=mock_build):
            bootstrap.download_verified(github, output, len(payload), hashlib.sha256(payload).hexdigest().upper())
        self.assertEqual(output.read_bytes(), payload)

        invalid_locations = (
            allowed.replace("https:", "http:"),
            allowed.replace("https:", "ftp:"),
            allowed.replace("release-assets.githubusercontent.com", "untrusted.invalid"),
            allowed.replace("release-assets.githubusercontent.com", "release-assets.githubusercontent.com:443"),
            allowed.replace("release-assets.githubusercontent.com", "user@release-assets.githubusercontent.com"),
            allowed.replace("119190187", "119190188"),
            allowed.replace("123456789abc", "not-a-uuid"),
            allowed.split("?")[0],
            allowed + "#",
            allowed + "#fragment",
            allowed + "%xx",
            allowed + "\n",
            allowed + "&fixture=é",
            "/github-production-release-asset/119190187/example?fixture=1",
            "//release-assets.githubusercontent.com/example?fixture=1",
        )
        for index, location in enumerate(invalid_locations):
            handler = bootstrap.ScannerDownloadRedirect(github, "gitleaks")
            handler.parent = Mock()
            with self.subTest(location_case=index), self.assertRaisesRegex(ValueError, "not an approved"):
                invoke(handler, github, 302, [location])
            handler.parent.open.assert_not_called()
        for index, (url, role, status, locations, uri, method) in enumerate(
            (
                (github, "gitleaks", 301, [allowed], None, "GET"),
                (github, "gitleaks", 303, [allowed], None, "GET"),
                (github, "gitleaks", 307, [allowed], None, "GET"),
                (github, "gitleaks", 308, [allowed], None, "GET"),
                (github, "gitleaks", 302, [], None, "GET"),
                (github, "gitleaks", 302, [allowed, allowed], None, "GET"),
                (github, "gitleaks", 302, [allowed], allowed, "GET"),
                (github, "gitleaks", 302, [allowed], None, "POST"),
                (nuget, "devskim", 302, [allowed], None, "GET"),
            )
        ):
            handler = bootstrap.ScannerDownloadRedirect(url, role)
            handler.parent = Mock()
            with self.subTest(transition_case=index), self.assertRaisesRegex(ValueError, "not an approved"):
                invoke(handler, url, status, locations, uri, method)
            handler.parent.open.assert_not_called()

    # Purpose: Validate the final HTTP identity independently from its body hash and preserve foreign files.
    # Inputs: Controlled final statuses/headers/bytes and existing canary. Outputs: Two approved bodies or refusal.
    def test_download_response_metadata_and_exclusive_output(self):
        url = (
            "https://api.nuget.org/v3-flatcontainer/microsoft.cst.devskim.cli/"
            "1.0.100/microsoft.cst.devskim.cli.1.0.100.nupkg"
        )
        good = b"fixture"
        digest = hashlib.sha256(good).hexdigest().upper()
        opener = Mock()
        for index, (status, effective, headers) in enumerate(
            (
                (206, url, ()),
                (200, url + "?unexpected=1", ()),
                (200, url, (("Content-Encoding", "gzip"),)),
                (200, url, (("Content-Encoding", "identity"), ("Content-Encoding", "gzip"))),
                (200, url, (("Content-Length", "7"), ("Content-Length", "7"))),
                (200, url, (("Content-Length", "8"),)),
                (200, url, (("Content-Length", "07"),)),
                (200, url, (("Content-Length", "7,7"),)),
            )
        ):
            output = self.root / "metadata-refusal.bin"
            opener.open.return_value = self.download_response(good, effective, status, headers)
            with (
                self.subTest(metadata_case=index),
                patch.object(bootstrap.urllib.request, "build_opener", return_value=opener),
                self.assertRaisesRegex(ValueError, "response identity or byte budget"),
            ):
                bootstrap.download_verified(url, output, len(good), digest)
            self.assertFalse(output.exists())
        for index, headers in enumerate(((), (("Content-Length", "7"), ("Content-Encoding", "identity")))):
            output = self.root / ("good-" + str(index))
            opener.open.return_value = self.download_response(good, url, headers=headers)
            with patch.object(bootstrap.urllib.request, "build_opener", return_value=opener):
                bootstrap.download_verified(url, output, len(good), digest)
            self.assertEqual(output.read_bytes(), good)

        # The default opener can raise a file-like HTTPError instead of a
        # response. Neither its arbitrary message nor body is needed for refusal.
        class UnreadErrorBody(io.BytesIO):
            def read(self, *args):
                raise AssertionError("HTTP error body must remain unread")

        error_body = UnreadErrorBody(b"fixture error body")
        opener.open.side_effect = bootstrap.urllib.error.HTTPError(
            url, 403, "fixture transport reason", Message(), error_body
        )
        with (
            patch.object(bootstrap.urllib.request, "build_opener", return_value=opener),
            self.assertRaisesRegex(ValueError, "^Scanner download transport failed$"),
        ):
            bootstrap.download_verified(url, self.root / "error.bin", len(good), digest)
        self.assertTrue(error_body.closed)
        self.assertFalse((self.root / "error.bin").exists())
        opener.open.side_effect = None

        foreign = self.root / "foreign.bin"
        foreign.write_bytes(b"untouched")
        opener.open.return_value = self.download_response(good, url)
        with (
            patch.object(bootstrap.urllib.request, "build_opener", return_value=opener),
            self.assertRaisesRegex(ValueError, "transport failed"),
        ):
            bootstrap.download_verified(url, foreign, len(good), digest)
        self.assertEqual(foreign.read_bytes(), b"untouched")
        with self.assertRaisesRegex(ValueError, "ownership could not be retired"):
            bootstrap.retire_failed_download(foreign, output.stat())
        self.assertEqual(foreign.read_bytes(), b"untouched")

    # Purpose: Extract only the exact executable from a verified ZIP without trusting other member names.
    # Inputs: Valid executable beside a traversal name, then altered executable bytes.
    # Outputs: Pinned binary accepted and altered binary rejected.
    def test_gitleaks_extraction_checks_complete_binary(self):
        archive = self.root / "scanner.zip"
        payload = b"scanner binary"
        pin = {"binary_bytes": len(payload), "binary_sha256": hashlib.sha256(payload).hexdigest().upper()}
        with zipfile.ZipFile(archive, "w") as package:
            package.writestr("../untrusted.exe", b"untrusted")
            package.writestr("gitleaks.exe", payload)
        bootstrap.extract_gitleaks(archive, self.root / "gitleaks.exe", pin)
        self.assertEqual((self.root / "gitleaks.exe").read_bytes(), payload)
        self.assertFalse((self.root.parent / "untrusted.exe").exists())
        bad = dict(pin, binary_sha256="0" * 64)
        with self.assertRaisesRegex(ValueError, "differs from pinned provenance"):
            bootstrap.extract_gitleaks(archive, self.root / "bad.exe", bad)

    # Purpose: Reuse an exact cached binary and repair a corrupted one using the verified archive path.
    # Inputs: Mocked exact release payload and an owned cache with a tampered executable.
    # Outputs: One download for first install, none for reuse, one for repair.
    def test_gitleaks_cache_reuse_and_repair(self):
        cache = self.root / "cache"
        cache.mkdir()
        payload = b"owned gitleaks"
        archive = self.root / "release.zip"
        with zipfile.ZipFile(archive, "w") as package:
            package.writestr("gitleaks.exe", payload)
        package_bytes = archive.read_bytes()
        pin = {
            "version": "8.30.1",
            "archive_bytes": len(package_bytes),
            "archive_sha256": hashlib.sha256(package_bytes).hexdigest().upper(),
            "binary_bytes": len(payload),
            "binary_sha256": hashlib.sha256(payload).hexdigest().upper(),
        }

        # The real downloader is covered above; this test controls its bytes at the cache boundary.
        def copy_release(url, destination, size, digest):
            self.assertTrue(url.endswith("/gitleaks_8.30.1_windows_x64.zip"))
            self.assertEqual(size, len(package_bytes))
            self.assertEqual(digest, pin["archive_sha256"])
            destination.write_bytes(package_bytes)

        with patch.object(bootstrap, "download_verified", side_effect=copy_release) as download:
            executable = bootstrap.provision_gitleaks(cache, pin)
            self.assertEqual(download.call_count, 1)
            self.assertEqual(bootstrap.provision_gitleaks(cache, pin), executable)
            self.assertEqual(download.call_count, 1)
            executable.write_bytes(b"tampered")
            self.assertEqual(bootstrap.provision_gitleaks(cache, pin), executable)
            self.assertEqual(download.call_count, 2)
        self.assertEqual(executable.read_bytes(), payload)

    # Purpose: Make the verified NuGet feed the only installer source and isolate SDK caches.
    # Inputs: Pinned in-memory package and controlled .NET subprocess returning a real test shim.
    # Outputs: Correct local source/configuration, exact package and version-checked shim.
    def test_devskim_installer_uses_verified_local_feed_only(self):
        stage = self.root / "stage"
        stage.mkdir()
        package_bytes = b"pinned nuget package fixture"
        pin = {
            "version": "1.0.100",
            "nupkg_bytes": len(package_bytes),
            "nupkg_sha256": hashlib.sha256(package_bytes).hexdigest().upper(),
        }

        def download(url, destination, size, digest):
            self.assertTrue(url.startswith("https://api.nuget.org/v3-flatcontainer/"))
            self.assertEqual((size, digest), (pin["nupkg_bytes"], pin["nupkg_sha256"]))
            destination.write_bytes(package_bytes)

        def run(command, **kwargs):
            if command[1:3] == ["tool", "install"]:
                self.assertEqual(kwargs["env"]["NUGET_PACKAGES"], str(stage / "packages"))
                config = Path(command[command.index("--configfile") + 1]).read_text(encoding="utf-8")
                self.assertIn("<clear", config)
                self.assertIn(str(stage / "feed"), config)
                (stage / "install").mkdir()
                (stage / "install/devskim.exe").write_bytes(b"shim")
                return subprocess.CompletedProcess(command, 0, "installed", "")
            return subprocess.CompletedProcess(command, 0, "Microsoft.DevSkim.CLI 1.0.100", "")

        with (
            patch.object(bootstrap, "download_verified", side_effect=download),
            patch.object(bootstrap.subprocess, "run", side_effect=run),
        ):
            installed = bootstrap.install_verified_devskim("dotnet", stage, pin)
        self.assertEqual(installed.read_bytes(), b"shim")

    # Purpose: Reinstall after a damaged active shim without confusing old and new cache identities.
    # Inputs: Two controlled installer outcomes and a tampered first shim.
    # Outputs: Atomic receipt points to the current complete install; a valid cache is reused.
    def test_devskim_active_receipt_reuse_and_repair(self):
        cache = self.root / "cache"
        cache.mkdir()
        pin = {"version": "1.0.100", "nupkg_sha256": "A" * 64}

        def install(dotnet, stage, selected):
            self.assertEqual((dotnet, selected), ("dotnet", pin))
            destination = stage / "install"
            destination.mkdir()
            executable = destination / "devskim.exe"
            executable.write_bytes(b"verified scanner")
            return executable

        with (
            patch.object(bootstrap, "find_dotnet", return_value="dotnet"),
            patch.object(bootstrap, "install_verified_devskim", side_effect=install) as installer,
        ):
            first = bootstrap.provision_devskim(cache, pin)
            self.assertEqual(bootstrap.provision_devskim(cache, pin), first)
            self.assertEqual(installer.call_count, 1)
            first.write_bytes(b"tampered")
            second = bootstrap.provision_devskim(cache, pin)
            self.assertNotEqual(first, second)
            self.assertEqual(installer.call_count, 2)
            self.assertEqual(bootstrap.provision_devskim(cache, pin), second)


if __name__ == "__main__":
    unittest.main()
