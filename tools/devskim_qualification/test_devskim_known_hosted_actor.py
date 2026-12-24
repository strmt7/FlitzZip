"""Pure owned formation/refusal controls for the hosted known actor.

No SDK, actual package, compiler, scanner or network execution. The caller
provides a fresh private TEST_ROOT, separate from any source checkout.
"""

import hashlib
import io
import json
import tarfile
import tempfile
import unittest
from email.message import Message
from pathlib import Path
from unittest import mock

import devskim_known_hosted_actor as actor

TEST_ROOT = None


def temporary():
    if TEST_ROOT is None or not TEST_ROOT.is_absolute() or TEST_ROOT.resolve() != TEST_ROOT or not TEST_ROOT.is_dir():
        raise ValueError("fixed private test root")
    return tempfile.TemporaryDirectory(dir=TEST_ROOT)


def make_tar(path, rows):
    with tarfile.open(path, "w:gz") as archive:
        for name, kind, value in rows:
            info = tarfile.TarInfo(name)
            info.type = kind
            if kind in (tarfile.REGTYPE, tarfile.AREGTYPE):
                info.size = len(value)
                info.mode = 0o755 if name.endswith("/exec") else 0o644
                archive.addfile(info, io.BytesIO(value))
            else:
                info.mode = 0o755
                if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE):
                    info.linkname = value
                archive.addfile(info)


def archive_rows():
    return (
        [(".", tarfile.DIRTYPE, b""), ("a", tarfile.DIRTYPE, b"")]
        + [("a/f" + str(i), tarfile.REGTYPE, bytes([i])) for i in range(101)]
        + [("a/exec", tarfile.REGTYPE, b"ordinary inert bytes")]
    )


class FakeResponse(io.BytesIO):
    def __init__(self, value, *, url=actor.SDK_URL, status=200, length=None, encoding=None):
        super().__init__(value)
        self.url = url
        self.status = status
        self.headers = Message()
        self.headers["Content-Length"] = str(len(value) if length is None else length)
        if encoding is not None:
            self.headers["Content-Encoding"] = encoding

    def geturl(self):
        return self.url


class KnownHostedActorTests(unittest.TestCase):
    def test_exact_relative_roster(self):
        self.assertEqual(
            actor.rel("sdk/10.0.405/AppHostTemplate/apphost"), Path("sdk/10.0.405/AppHostTemplate/apphost")
        )
        for bad in ("", "/", "/x", "a//b", "a/../b", "a/./b", "a\\b", "x:y", "a/ x", "a/x ", "a/\0", "é", "x" * 513):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.rel(bad)

    def test_strict_json(self):
        self.assertEqual(actor.strict_json(b'{"a":[1,true]}'), {"a": [1, True]})
        for bad in (b'{"a":1,"a":2}', b'{"a":NaN}', b'{"a":Infinity}', b'{"a":-Infinity}'):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.strict_json(bad)

    def test_shim_slot_exact_and_refusals(self):
        template = b"prefix" + actor.HOST_SLOT + b"\0" * (1024 - len(actor.HOST_SLOT)) + b"suffix"
        shim = Path("/owned/tool/devskim")
        short = shim.parent / "entry.dll"
        long = shim.parent / (".store/" + "x" * 85) / "devskim.dll"
        for entry in (short, long):
            path = entry.relative_to(shim.parent).as_posix().encode("ascii")
            expected = b"prefix" + path + b"\0" * (1024 - len(path)) + b"suffix"
            self.assertEqual(actor.expected_shim(template, entry, shim), expected)
        for t, e in (
            (b"no-slot", short),
            (template + actor.HOST_SLOT, short),
            (template.replace(b"\0", b"X", 1), short),
            (b"prefix" + actor.HOST_SLOT, short),
            (template, Path("/different/entry.dll")),
            (template, shim.parent / ("x" * 1024)),
        ):
            with self.subTest(), self.assertRaises(ValueError):
                actor.expected_shim(t, e, shim)

    def test_exact_tar_inventory(self):
        with temporary() as name:
            root = Path(name)
            package = root / "synthetic.tar.gz"
            make_tar(package, archive_rows())
            output = root / "out"
            result = actor.extract_sdk(package, output)
            self.assertEqual(len(result), 102)
            self.assertEqual(result["a/f100"], actor.bytes_id(b"d"))
            self.assertEqual(result, actor.inventory(output))
            self.assertEqual((output / "a/exec").read_bytes(), b"ordinary inert bytes")
            self.assertTrue((output / "a/exec").stat().st_mode & 0o111)

    def test_tar_refusals_no_escape(self):
        controls = [
            ("../escape", tarfile.REGTYPE, b"x"),
            ("/escape", tarfile.REGTYPE, b"x"),
            ("a/f0", tarfile.REGTYPE, b"x"),
            ("a/sym", tarfile.SYMTYPE, "../../../escape"),
            ("a/hard", tarfile.LNKTYPE, "a/f0"),
            ("a/pipe", tarfile.FIFOTYPE, b""),
            ("a/../escape", tarfile.REGTYPE, b"x"),
            ("a//double", tarfile.REGTYPE, b"x"),
        ]
        for row in controls:
            with self.subTest(kind=row[1]), temporary() as name:
                root = Path(name)
                package = root / "synthetic.tar.gz"
                make_tar(package, archive_rows() + [row])
                with self.assertRaises((ValueError, FileExistsError)):
                    actor.extract_sdk(package, root / "out")
                self.assertFalse((root / "escape").exists())

    def test_inventory_refuses_link(self):
        with temporary() as name:
            root = Path(name)
            (root / "a").write_bytes(b"ordinary inert bytes")
            (root / "link").symlink_to(root / "a")
            with self.assertRaises(ValueError):
                actor.inventory(root)

    def test_exact_assets_and_refusals(self):
        keys = {"devskim.dll", "DotnetToolSettings.xml"}
        base = {
            "version": 3,
            "targets": {
                "net10.0/linux-x64": {
                    "Microsoft.CST.DevSkim.CLI/1.0.100": {
                        "type": "package",
                        "tools": {"tools/net10.0/any/" + key: {} for key in keys},
                    }
                }
            },
            "libraries": {},
            "projectFileDependencyGroups": {},
        }
        with temporary() as name:
            path = Path(name) / "assets.json"
            path.write_bytes(json.dumps(base).encode())
            actor.check_assets(path, keys)
            controls = [
                {**base, "version": 4},
                {**base, "extra": {}},
                {**base, "libraries": {"foreign": {}}},
                {**base, "targets": {}},
                {**base, "targets": {"net9.0/linux-x64": next(iter(base["targets"].values()))}},
                {**base, "targets": {"net10.0/linux-x64": {"foreign/1.0.100": {}}}},
                {
                    **base,
                    "targets": {
                        "net10.0/linux-x64": {
                            "Microsoft.CST.DevSkim.CLI/1.0.100": {
                                "type": "package",
                                "tools": {"tools/net10.0/any/devskim.dll": {}},
                            }
                        }
                    },
                },
                {
                    **base,
                    "targets": {
                        "net10.0/linux-x64": {
                            "Microsoft.CST.DevSkim.CLI/1.0.100": {
                                "type": "package",
                                "tools": {"tools/net10.0/any/" + key: {"unknown": "shape"} for key in keys},
                            }
                        }
                    },
                },
            ]
            for bad in controls:
                with self.subTest(), self.assertRaises(ValueError):
                    path.write_bytes(json.dumps(bad).encode())
                    actor.check_assets(path, keys)

    def test_download_uses_fake_response_only(self):
        payload = b"authored inert synthetic HTTP witness"
        sha = hashlib.sha512(payload).hexdigest()
        with temporary() as name, mock.patch.object(actor.urllib.request, "getproxies", return_value={}):
            root = Path(name)
            out = root / "good"
            with mock.patch.object(actor.urllib.request, "build_opener") as build:
                build.return_value.open.return_value = FakeResponse(payload)
                self.assertEqual(actor.download(actor.SDK_URL, out, 100, sha, "sha512"), (len(payload), sha))
            self.assertEqual(out.read_bytes(), payload)
            for proxy in ("http", "https", "all", "HTTPS"):
                with (
                    self.subTest(proxy=proxy),
                    mock.patch.object(
                        actor.urllib.request, "getproxies", return_value={proxy: "http://proxy.example.invalid"}
                    ),
                    mock.patch.object(actor.urllib.request, "build_opener") as build,
                ):
                    rejected = root / "proxy-refused"
                    with self.assertRaises(ValueError):
                        actor.download(actor.SDK_URL, rejected, 100, sha, "sha512")
                    build.assert_not_called()
                    self.assertFalse(rejected.exists())
            cases = [
                (FakeResponse(payload, url=actor.SDK_URL + "?different"), 100, sha),
                (FakeResponse(payload, status=206), 100, sha),
                (FakeResponse(payload, length=1000), 100, sha),
                (FakeResponse(payload, length=len(payload) + 1), 100, sha),
                (FakeResponse(payload, encoding="gzip"), 100, sha),
                (FakeResponse(payload), 100, "0" * 128),
            ]
            for i, (response, cap, digest) in enumerate(cases):
                with self.subTest(index=i), mock.patch.object(actor.urllib.request, "build_opener") as build:
                    build.return_value.open.return_value = response
                    with self.assertRaises(ValueError):
                        actor.download(actor.SDK_URL, root / ("bad" + str(i)), cap, digest, "sha512")
            error_body = mock.Mock()
            error_body.read.side_effect = AssertionError("redirect body must remain unread")
            with self.assertRaisesRegex(ValueError, "fixed publisher redirect refusal"):
                actor.NoRedirect().http_error_302(None, error_body, 302, None, None)
            error_body.close.assert_called_once_with()
            error_body.read.assert_not_called()
            with self.assertRaises(ValueError):
                actor.download("https://example.invalid", root / "foreign", 100, sha, "sha512")
