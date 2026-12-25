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
from unittest.mock import patch

from tools import semgrep_security3_astral_portable_runtime as actor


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


class AstralPortableRuntimePureTests(unittest.TestCase):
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
                ("python/bin", tarfile.DIRTYPE, None),
                ("python/bin/python", tarfile.REGTYPE, original),
                ("python/bin/alias", tarfile.SYMTYPE, "python"),
                ("python/bin/link", tarfile.LNKTYPE, "python/bin/python"),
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
            self.assertEqual(
                set(selected), {"python", "python/bin", "python/bin/python", "python/bin/alias", "python/bin/link"}
            )
            self.assertEqual(selected["python"], {"kind": "directory", "bytes": 0, "derived": True})
            self.assertNotIn("derived", selected["python/bin"])
            self.assertEqual(selected["python/bin/python"]["archive_mode"], 0o777)
            self.assertEqual(selected["python/bin/python"]["private_mode"], 0o700)
            self.assertEqual(selected["python/bin/python"]["sha256"], hashlib.sha256(original).hexdigest())
            self.assertEqual((root / "python/bin/alias").readlink().as_posix(), "python")
            self.assertEqual((root / "python/bin/python").stat().st_ino, (root / "python/bin/link").stat().st_ino)
            self.assertEqual(actor.inventory(root, rows, os.geteuid(), deadline), selected)
            (root / "python/bin/python").write_bytes(b"changed")
            with self.assertRaises(ValueError):
                actor.inventory(root, rows, os.geteuid(), deadline)

    def test_private_roster_refuses_alias_and_special_roles_before_extraction(self):
        d = ("python/bin", tarfile.DIRTYPE, None)
        f = ("python/bin/file", tarfile.REGTYPE, b"x")
        scenarios = [
            [d, f, f],
            [("python/bin", tarfile.REGTYPE, b"x"), f],
            [("python/bin", tarfile.LNKTYPE, "python/file"), f, ("python/file", tarfile.REGTYPE, b"x")],
            [d, ("python/bin/a", tarfile.SYMTYPE, "b"), ("python/bin/b", tarfile.SYMTYPE, "a")],
            [d, ("python/bin/a", tarfile.SYMTYPE, "missing")],
            [("python/bin/a", tarfile.SYMTYPE, "missing/alias-target")],
            [d, f, ("python/bin/a", tarfile.SYMTYPE, "file"), ("python/bin/h", tarfile.LNKTYPE, "python/bin/a")],
            [d, ("python/bin/a", tarfile.SYMTYPE, "file"), f, ("python/bin/a/child", tarfile.REGTYPE, b"y")],
            [d, ("python/bin/device", tarfile.CHRTYPE, None)],
            [d, ("python/bin/a", tarfile.SYMTYPE, "../../outside")],
        ]
        for entries in scenarios:
            with (
                self.subTest(entries=entries),
                io.BytesIO(tar_body(entries)) as stream,
                tarfile.open(fileobj=stream, mode="r:") as archive,
                self.assertRaises(ValueError),
            ):
                actor.roster(archive, time.monotonic() + 10)

    def test_derivation_only_from_members_and_exact_geometry_bounds(self):
        data = tar_body(
            [
                ("python/lib/private/file", tarfile.REGTYPE, b"synthetic"),
                ("python/bin/alias", tarfile.SYMTYPE, "../lib/private"),
            ]
        )
        expected = {"python", "python/lib", "python/lib/private", "python/bin"}
        deadline = time.monotonic() + 10
        with tempfile.TemporaryDirectory() as td, io.BytesIO(data) as stream:
            root = Path(td) / "runtime"
            with tarfile.open(fileobj=stream, mode="r:") as archive, patch.object(actor, "MEMBER_CAP", 7):
                rows, total, last = actor.roster(archive, deadline)
                self.assertEqual(total, 9)
                self.assertEqual(len(rows), 6)
                self.assertEqual({name for name, (_, row) in rows.items() if row.get("derived")}, expected)
                for name in expected:
                    self.assertEqual(rows[name], (None, {"kind": "directory", "bytes": 0, "derived": True}))
                actor.tar_terminal(stream, last, len(data), deadline)
                selected = actor.extract(archive, rows, root, deadline)
            self.assertEqual((root / "python/bin/alias").resolve(strict=True), root / "python/lib/private")
            self.assertEqual(set(selected), set(rows))
            for name in expected:
                self.assertEqual((root / name).stat().st_mode & 0o777, 0o700)
        with (
            io.BytesIO(data) as stream,
            tarfile.open(fileobj=stream, mode="r:") as archive,
            patch.object(actor, "MEMBER_CAP", 6),
            self.assertRaisesRegex(ValueError, "bounded combined archive and derived roles"),
        ):
            actor.roster(archive, deadline)
        with (
            io.BytesIO(data) as stream,
            tarfile.open(fileobj=stream, mode="r:") as archive,
            patch.object(actor, "MEMBER_DEPTH_CAP", 4),
        ):
            self.assertEqual(len(actor.roster(archive, deadline)[0]), 6)
        with (
            io.BytesIO(data) as stream,
            tarfile.open(fileobj=stream, mode="r:") as archive,
            patch.object(actor, "MEMBER_DEPTH_CAP", 3),
            self.assertRaisesRegex(ValueError, "bounded archive member depth"),
        ):
            actor.roster(archive, deadline)

    def test_terminal_padding_and_native_geometry(self):
        data = tar_body([("python/bin", tarfile.DIRTYPE, None), ("python/bin/file", tarfile.REGTYPE, b"x")])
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
        self.assertEqual(len(actor.SOURCE_PINS), 10)
        self.assertEqual(len(actor.PUBLISHER_SOURCE_NOTICE_PINS), 25)
        for size, digest in actor.SOURCE_PINS.values():
            self.assertGreater(size, 0)
            self.assertRegex(digest, r"^[0-9a-f]{64}$")
        self.assertEqual(actor.ASSET_SIZE, 32766168)
        self.assertEqual(actor.ASSET_SHA, "af8720bd1e0d71d84f3da6cbf0d8ac93fc1bc381e868f173c880a3f134bd0b19")
        self.assertRegex(actor.ASSET_SHA, r"^[0-9a-f]{64}$")

    def test_origin_paths_bound_to_portable_tree(self):
        rows = {
            "python": {"kind": "directory"},
            "python/bin": {"kind": "directory"},
            "python/lib": {"kind": "directory"},
            "python/lib/libpython3.14.so.1.0": {"kind": "file"},
            "python/lib/python3.14": {"kind": "directory"},
            "python/lib/python3.14/lib-dynload": {"kind": "directory"},
        }
        self.assertEqual(actor.origin_route("python/bin/python3.14", "$ORIGIN/../lib", rows), "python/lib")
        self.assertEqual(
            actor.origin_route("python/lib/python3.14/lib-dynload/_x.so", "$ORIGIN/../..", rows), "python/lib"
        )
        self.assertEqual(
            actor.origin_route("python/lib/libpython3.so", actor.ORIGIN_NEEDED, rows, file_role=True),
            "python/lib/libpython3.14.so.1.0",
        )
        for value in (
            "/usr/lib",
            "$ORIGIN/../../etc",
            "$ORIGIN//lib",
            "$LIB",
            "$ORIGIN/../missing",
            "$ORIGIN/../lib/$PLATFORM",
            "$ORIGIN/../lib/../..",
        ):
            with self.subTest(value=value), self.assertRaises(ValueError):
                actor.origin_route("python/bin/python3.14", value, rows)
        meta = {
            "elfType": 3,
            "machine": 62,
            "interp": ["/lib64/ld-linux-x86-64.so.2"],
            "rpath": ["$ORIGIN/../lib"],
            "runpath": [],
            "needed": ["libc.so.6"],
        }
        record = {"name": "python/bin/python3.14", "elf_type": 3, "machine": 62, "metadata": meta}
        self.assertEqual(actor.portability([record], rows)["state"], "INERT_ORIGIN_ROUTES_OBSERVED")
        bad = {**record, "metadata": {**meta, "rpath": ["/opt/hostedtoolcache/Python/3.14.11/x64/lib"]}}
        self.assertEqual(actor.portability([bad], rows)["state"], "INERT_ROUTE_HOLD")
        self.assertEqual(
            actor.portability([{**record, "metadata": None}], rows)["unsupported_roles"], ["python/bin/python3.14"]
        )

    def test_static_abi_read_only_exact_fields_and_refusal(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            rows = {}
            roles = {
                "python/lib/python3.14/_sysconfigdata__linux_x86_64-linux-gnu.py": (
                    b"build_time_vars = {'SOABI': 'cpython-314-x86_64-linux-gnu', "
                    b"'EXT_SUFFIX': '.cpython-314-x86_64-linux-gnu.so', 'Py_GIL_DISABLED': 0}\n"
                ),
                "python/include/python3.14/patchlevel.h": (
                    b"#define PY_MAJOR_VERSION 3\n#define PY_MINOR_VERSION 14\n#define PY_MICRO_VERSION 11\n"
                    b'#define PY_VERSION "3.14.11"\n'
                ),
                "python/include/python3.14/pyconfig.h": b"/* #undef Py_GIL_DISABLED */\n",
            }

            def update(name, raw):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(raw)
                path.chmod(0o600)
                rows[name] = {"kind": "file", "bytes": len(raw), "sha256": actor.digest(raw)}

            for name, raw in roles.items():
                update(name, raw)
            receipt = actor.source_abi(root, rows, time.monotonic() + 10)
            self.assertEqual(receipt["state"], "STATIC_CP314_GIL_ENABLED_METADATA")
            self.assertEqual(receipt["actual_interpreter_tags"], "UNASSESSED")
            name = "python/include/python3.14/pyconfig.h"
            update(name, b"#define Py_GIL_DISABLED 1\n")
            with self.assertRaises(ValueError):
                actor.source_abi(root, rows, time.monotonic() + 10)
            update(name, roles[name])
            name = "python/lib/python3.14/_sysconfigdata__linux_x86_64-linux-gnu.py"
            update(name, roles[name].replace(b"'Py_GIL_DISABLED': 0", b"'Py_GIL_DISABLED': True"))
            with self.assertRaises(ValueError):
                actor.source_abi(root, rows, time.monotonic() + 10)


if __name__ == "__main__":
    unittest.main()
