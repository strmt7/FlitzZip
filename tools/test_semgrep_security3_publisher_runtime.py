"""Review-only controls for the inert publisher archive observer; no network or supplier execution."""

import hashlib
import io
import os
import tarfile
import tempfile
import time
import unittest
import urllib.request
from pathlib import Path

from tools import semgrep_security3_publisher_runtime as actor


def tar_body(entries):
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w") as archive:
        for name, kind, value in entries:
            member = tarfile.TarInfo(name)
            member.type = kind
            member.mode = 0o777 if kind == tarfile.REGTYPE else 0o755
            if kind == tarfile.REGTYPE:
                member.size = len(value)
                archive.addfile(member, io.BytesIO(value))
            else:
                if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE):
                    member.linkname = value
                archive.addfile(member)
    return raw.getvalue()


class PublisherRuntimePureTests(unittest.TestCase):
    def test_exact_name_and_alias_route(self):
        self.assertEqual(actor.name_of("./", root=True), ".")
        self.assertEqual(actor.name_of("./bin/python"), "bin/python")
        self.assertEqual(actor.name_of("lib/𝜋thon"), "lib/𝜋thon")
        for value in (".", "./.", "/", "../outside", "a/../b", "a//b", "a/b/", "a\\b", "a\0b", "a\nb"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                actor.name_of(value)
        self.assertEqual(actor.alias_name("bin/python", "python3.14", hard=False), "bin/python3.14")
        self.assertEqual(actor.alias_name("lib/sub/alias", "../target", hard=False), "lib/target")
        self.assertEqual(actor.alias_name("alias", "./bin/python3.14", hard=True), "bin/python3.14")
        for value in ("../../outside", "/absolute", "a/../b", "a//b", ".", "a\\b", "a\0b"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                actor.alias_name("bin/python", value, hard=False)
        with self.assertRaises(ValueError):
            actor.alias_name("bin/python", "../outside", hard=True)

    def test_complete_private_synthetic_archive(self):
        original = b"synthetic inert file, never executed\n"
        data = tar_body(
            [
                (".", tarfile.DIRTYPE, None),
                ("bin", tarfile.DIRTYPE, None),
                ("bin/python", tarfile.REGTYPE, original),
                ("bin/alias", tarfile.SYMTYPE, "python"),
                ("bin/link", tarfile.LNKTYPE, "bin/python"),
            ]
        )
        deadline = time.monotonic() + 10
        with tempfile.TemporaryDirectory() as td, io.BytesIO(data) as stream:
            root = Path(td) / "runtime"
            with tarfile.open(fileobj=stream, mode="r:") as archive:
                rows, total, last = actor.roster(archive, deadline)
                self.assertEqual(total, len(original))
                actor.tar_terminal(stream, last, len(data), deadline)
                selected = actor.extract(archive, rows, root, deadline)
            self.assertEqual(set(selected), {"bin", "bin/python", "bin/alias", "bin/link"})
            self.assertEqual(selected["bin/python"]["archive_mode"], 0o777)
            self.assertEqual(selected["bin/python"]["private_mode"], 0o700)
            self.assertEqual(selected["bin/python"]["sha256"], hashlib.sha256(original).hexdigest())
            self.assertEqual((root / "bin/alias").readlink().as_posix(), "python")
            self.assertEqual((root / "bin/python").stat().st_ino, (root / "bin/link").stat().st_ino)
            self.assertEqual(actor.inventory(root, rows, os.geteuid(), deadline), selected)
            (root / "bin/python").write_bytes(b"changed")
            with self.assertRaises(ValueError):
                actor.inventory(root, rows, os.geteuid(), deadline)

    def test_private_roster_refuses_alias_and_special_roles_before_extraction(self):
        d = ("bin", tarfile.DIRTYPE, None)
        f = ("bin/file", tarfile.REGTYPE, b"x")
        scenarios = [
            [d, f, f],
            [f],
            [d, ("bin/a", tarfile.SYMTYPE, "b"), ("bin/b", tarfile.SYMTYPE, "a")],
            [d, ("bin/a", tarfile.SYMTYPE, "missing")],
            [d, f, ("bin/a", tarfile.SYMTYPE, "file"), ("bin/h", tarfile.LNKTYPE, "bin/a")],
            [d, ("bin/a", tarfile.SYMTYPE, "file"), f, ("bin/a/child", tarfile.REGTYPE, b"y")],
            [d, ("bin/device", tarfile.CHRTYPE, None)],
            [d, ("bin/a", tarfile.SYMTYPE, "../../outside")],
        ]
        for entries in scenarios:
            with (
                self.subTest(entries=entries),
                io.BytesIO(tar_body(entries)) as stream,
                tarfile.open(fileobj=stream, mode="r:") as archive,
                self.assertRaises(ValueError),
            ):
                actor.roster(archive, time.monotonic() + 10)

    def test_terminal_padding_and_native_geometry(self):
        data = tar_body([("bin", tarfile.DIRTYPE, None), ("bin/file", tarfile.REGTYPE, b"x")])
        deadline = time.monotonic() + 10
        with io.BytesIO(data) as stream, tarfile.open(fileobj=stream, mode="r:") as archive:
            _, _, last = actor.roster(archive, deadline)
            actor.tar_terminal(stream, last, len(data), deadline)
        with io.BytesIO(data[:-1] + b"x") as stream, self.assertRaises(ValueError):
            actor.tar_terminal(stream, last, len(data), deadline)
        with io.BytesIO(data[: last + 512]) as stream, self.assertRaises(ValueError):
            actor.tar_terminal(stream, last, last + 512, deadline)
        self.assertEqual(actor.map_file([(0, 8, 2), (8, 20, 10)], 5, 12), 7)
        for loads in ([(0, 8, 2), (9, 20, 11)], [(0, 8, 2), (8, 20, 11)], [(0, 8, 2), (6, 20, 8)]):
            with self.subTest(loads=loads), self.assertRaises(ValueError):
                actor.map_file(loads, 5, 12)

    def test_fixed_single_publisher_redirect_without_network(self):
        req = urllib.request.Request(actor.ASSET)
        correct = "https://release-assets.githubusercontent.com/publisher-asset?synthetic=only"
        redirect = actor.PublisherRedirect()
        answer = redirect.redirect_request(req, None, 302, "", {}, correct)
        self.assertEqual(answer.full_url, correct)
        with self.assertRaises(ValueError):
            redirect.redirect_request(req, None, 302, "", {}, correct)
        for bad in (
            "https://github.com/publisher-asset?synthetic=only",
            "http://release-assets.githubusercontent.com/publisher-asset?synthetic=only",
            "https://release-assets.githubusercontent.com.evil.example/publisher-asset?synthetic=only",
            "https://user@release-assets.githubusercontent.com/publisher-asset?synthetic=only",
            "https://release-assets.githubusercontent.com:444/publisher-asset?synthetic=only",
            "https://release-assets.githubusercontent.com/publisher-asset?synthetic=only#fragment",
        ):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.PublisherRedirect().redirect_request(req, None, 302, "", {}, bad)
        with self.assertRaises(ValueError):
            actor.PublisherRedirect().redirect_request(
                urllib.request.Request("https://example.invalid"), None, 302, "", {}, correct
            )

    def test_stable_private_role_identity_and_exact_fixed_source_pins(self):
        deadline = time.monotonic() + 10
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            role = root / "role"
            with os.fdopen(os.open(role, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "wb") as stream:
                stream.write(b"inert")
            pin = actor.held(role, deadline, owner=os.geteuid(), mode=0o600)
            self.assertEqual(pin["sha256"], hashlib.sha256(b"inert").hexdigest())
            alias = root / "alias"
            alias.symlink_to("role")
            with self.assertRaises(ValueError):
                actor.held(alias, deadline, owner=os.geteuid())
            hard = root / "hard"
            os.link(role, hard)
            with self.assertRaises(ValueError):
                actor.held(role, deadline, owner=os.geteuid())
            self.assertEqual(actor.held(role, deadline, owner=os.geteuid(), mode=0o600, links=2)["links"], 2)
        self.assertEqual(
            tuple(path.name for path in actor.OS_BOUNDARY_TOOLS),
            ("bash", "gnustat", "gnureadlink", "gnusha256sum", "git", "gnumktemp", "gnuenv", "gnumkdir", "gnurealpath"),
        )
        self.assertEqual(len(actor.SOURCE_PINS), 11)
        for size, digest in actor.SOURCE_PINS.values():
            self.assertGreater(size, 0)
            self.assertRegex(digest, r"^[0-9a-f]{64}$")
        self.assertEqual(actor.ASSET_SIZE, 111818677)
        self.assertRegex(actor.ASSET_SHA, r"^[0-9a-f]{64}$")


if __name__ == "__main__":
    unittest.main()
