"""Exact upstream-import proofs and adaptation refusal; no network or native build."""

from __future__ import annotations

import gzip
import hashlib
import io
import json
import os
import subprocess
import tarfile
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlsplit

from tools import lz4_git_source_receipt as proof
from tools import vendor_imports as imports
from tools.executable_path import executable_path


class VendorImportFixture(unittest.TestCase):
    def setUp(self) -> None:
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.members = {
            "lz4.c": b"int independent_fixture(void) { return 7; }\n",
            "lz4.h": b"#pragma once\n",
            "LICENSE": b"Independent license fixture\n",
        }
        self.manifest = {
            "schema_version": 1,
            "component": "lz4",
            "version": "1.11.0",
            "url": "https://github.com/lz4/lz4/releases/download/v1.11.0/lz4-1.11.0.tar.gz",
            "archive": "third_party/upstream/lz4/1.11.0/lz4-1.11.0.tar.gz",
            "files": ["LICENSE", "lz4.c", "lz4.h"],
        }
        for name, data in self.members.items():
            path = self.root / imports.SOURCE_ROOT / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        self.save_manifest()
        self.save_archive()

    def save_manifest(self) -> None:
        (self.root / imports.MANIFEST).write_text(json.dumps(self.manifest), encoding="utf-8")

    def save_archive(self, role: str = "valid") -> None:
        buffer = io.BytesIO()
        with tarfile.open(fileobj=buffer, mode="w:") as archive:
            members = list(self.members.items())
            if role == "duplicate":
                members.append(members[0])
            if role == "missing":
                members.pop()
            for index, (name, data) in enumerate(members):
                member = tarfile.TarInfo("../escape" if role == "unsafe" and index == 0 else f"lz4-1.11.0/lib/{name}")
                if role == "link" and index == 0:
                    member.type, member.linkname = tarfile.SYMTYPE, "other"
                    archive.addfile(member)
                else:
                    member.size = len(data)
                    archive.addfile(member, io.BytesIO(data))
        compressed = gzip.compress(buffer.getvalue())
        path = self.root / self.manifest["archive"]
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(compressed)
        self.checksum = path.with_name("SHA256SUMS")
        self.checksum.write_text(hashlib.sha256(compressed).hexdigest() + "  " + path.name + "\n", encoding="ascii")


class VendorImportTests(VendorImportFixture):
    def test_official_tag_archive_preserves_complete_member_and_adaptation_proof(self) -> None:
        self.manifest["url"] = "https://github.com/lz4/lz4/archive/refs/tags/v1.11.0.tar.gz"
        self.save_manifest()
        expected = sorted(imports.SOURCE_ROOT + name for name in self.members)
        self.assertEqual(imports.classify(self.root)["canonical_paths"], expected)
        (self.root / "third_party/lz4/lz4.c").write_bytes(b"local adaptation\n")
        self.assertEqual(imports.classify(self.root)["canonical_paths"], [])

    def test_tag_archive_origin_cannot_change_publisher_ref_or_url_components(self) -> None:
        origin = urlsplit("https://github.com/lz4/lz4/archive/refs/tags/v1.11.0.tar.gz")
        for field, value in (
            ("scheme", "http"),
            ("netloc", "github.com.example.invalid"),
            ("netloc", "github.com@example.invalid"),
            ("path", "/other/lz4/archive/refs/tags/v1.11.0.tar.gz"),
            ("path", "/lz4/other/archive/refs/tags/v1.11.0.tar.gz"),
            ("path", "/lz4/lz4/archive/refs/heads/v1.11.0.tar.gz"),
            ("path", "/lz4/lz4/archive/refs/tags/v1.11.1.tar.gz"),
            ("query", "extra=1"),
            ("fragment", "fragment"),
            ("path", "/lz4/lz4/archive/refs/tags/../v1.11.0.tar.gz"),
        ):
            url = origin._replace(**{field: value}).geturl()
            with self.subTest(url=url):
                self.manifest["url"] = url
                self.save_manifest()
                with self.assertRaisesRegex(ValueError, "publisher"):
                    imports.classify(self.root)

    def test_complete_import_and_git_line_endings(self) -> None:
        expected = sorted(imports.SOURCE_ROOT + name for name in self.members)
        self.assertEqual(imports.classify(self.root)["canonical_paths"], expected)
        for name, data in self.members.items():
            (self.root / imports.SOURCE_ROOT / name).write_bytes(data.replace(b"\n", b"\r\n"))
        result = imports.classify(self.root)
        self.assertEqual(result["canonical_paths"], expected)
        self.assertEqual(result["adapted_paths"], [])
        self.assertEqual(
            result["source_sha256"],
            {imports.SOURCE_ROOT + name: hashlib.sha256(data).hexdigest() for name, data in self.members.items()},
        )

    def test_any_local_adaptation_removes_the_complete_component_classification(self) -> None:
        for name, data in self.members.items():
            with self.subTest(name=name):
                path = self.root / imports.SOURCE_ROOT / name
                path.write_bytes(data + b"local adaptation")
                result = imports.classify(self.root)
                self.assertEqual(result["canonical_paths"], [])
                self.assertEqual(result["adapted_paths"], [imports.SOURCE_ROOT + name])
                path.write_bytes(data)

    def test_archive_identity_and_member_failures_are_closed(self) -> None:
        for role in ("duplicate", "missing", "link", "unsafe"):
            with self.subTest(role=role):
                self.save_archive(role)
                with self.assertRaises(ValueError):
                    imports.classify(self.root)
        self.save_archive()
        path = self.root / self.manifest["archive"]
        path.write_bytes(path.read_bytes() + b"changed archive")
        with self.assertRaisesRegex(ValueError, "archive digest mismatch"):
            imports.classify(self.root)

    def test_manifest_cannot_broaden_the_policy(self) -> None:
        for key, value in (
            ("schema_version", True),
            ("component", "application"),
            ("version", "../1.11.0"),
            ("archive", "../escape"),
            ("url", "https://example.test/source"),
            ("url", []),
            ("url", {}),
            ("url", None),
            ("url", True),
            ("url", 7),
            ("files", []),
            ("files", ["lz4.c", "lz4.c", "LICENSE"]),
            ("files", [True, "lz4.h", "LICENSE"]),
        ):
            previous = self.manifest[key]
            with self.subTest(key=key, value=value):
                self.manifest[key] = value
                self.save_manifest()
                with self.assertRaises(ValueError):
                    imports.classify(self.root)
            self.manifest[key] = previous
        self.save_manifest()
        path = self.root / imports.MANIFEST
        payload = path.read_text().replace('"schema_version": 1', '"schema_version": 1, "schema_version": 1')
        path.write_text(payload, encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "duplicate properties"):
            imports.classify(self.root)

    def test_pinned_checksum_inventory_is_exact(self) -> None:
        original = self.checksum.read_text()
        for text in (original * 2, original.replace("  ", " "), original.replace("lz4-1.11.0", "other")):
            with self.subTest(text=text):
                self.checksum.write_text(text, encoding="ascii")
                with self.assertRaisesRegex(ValueError, "checksum inventory"):
                    imports.classify(self.root)
        self.checksum.write_text(original, encoding="ascii")
        path = self.root / imports.SOURCE_ROOT / "lz4.c"
        path.unlink()
        with self.assertRaises(FileNotFoundError):
            imports.classify(self.root)

    def test_limits_apply_before_unbounded_archive_or_source_reads(self) -> None:
        for name, limit in (
            ("MAX_ARCHIVE_BYTES", 1),
            ("MAX_EXPANDED_BYTES", 1),
            ("MAX_MEMBERS", 1),
            ("MAX_SOURCE_BYTES", 1),
        ):
            with self.subTest(limit=name), patch.object(imports, name, limit), self.assertRaises(ValueError):
                imports.classify(self.root)

    def test_cli_import_qualification_rejects_adaptations(self) -> None:
        args = ["vendor-imports", "--root", str(self.root), "--require-canonical"]
        with patch("sys.argv", args), patch("sys.stdout", new_callable=io.StringIO) as output:
            self.assertEqual(imports.main(), 0)
            self.assertEqual(json.loads(output.getvalue())["adapted_paths"], [])
        path = self.root / imports.SOURCE_ROOT / "lz4.c"
        path.write_bytes(path.read_bytes() + b"adapted")
        with patch("sys.argv", args), self.assertRaisesRegex(ValueError, "ordinary function gates"):
            imports.main()


class VendorGitSchemaTests(unittest.TestCase):
    """Synthetic adapter/refusal controls; no official source body or provider is executed."""

    def setUp(self) -> None:
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.manifest = imports.expected_git_manifest()
        self.manifest_path = self.root / imports.MANIFEST
        self.manifest_path.parent.mkdir(parents=True)
        self.save_manifest(self.manifest)

    def save_manifest(self, value: object) -> None:
        self.manifest_path.write_text(json.dumps(value), encoding="utf-8")

    def ordinary(self, body: bytes = b"fixture LF\n") -> tuple[Path, str]:
        relative = "third_party/lz4/fixture.txt"
        path = self.root / relative
        path.write_bytes(body)
        return path, relative

    def result(self) -> proof.Result:
        # A synthetic typed projection, not evidence that the official read occurred.
        a = proof.OFFICIAL
        return proof.Result(
            "OFFICIAL_PINNED_GIT_SOURCE_RELATION",
            a.repository,
            a.tag,
            a.commit,
            a.root,
            277,
            46,
            232,
            11356,
            "8df6e98afdd6739e03462da1a81a5aeb5e20c42430c5acc48cab6d6de925a4da",
            3,
            195517,
            "b5ab1521d87792ad409d79ec3e89adbf6d729cd0dedf6e9d98a54081a27be459",
            "OFFICIAL_API_OBSERVATION_EXTERNAL_TRUST",
        )

    def test_exact_v2_shape_but_missing_proof_cannot_classify(self) -> None:
        self.assertEqual(imports.import_manifest(self.root), self.manifest)
        with self.assertRaises((ValueError, OSError)):
            imports.classify(self.root)
        self.assertEqual(imports.expected_git_manifest(), self.manifest)

    def test_v2_literal_schema_and_authority_fields_are_closed(self) -> None:
        cases = (
            ("schema_version", 2.0),
            ("schema_version", True),
            ("schema_version", "2"),
            ("component", "LZ4"),
            ("version", "1.12.1"),
            ("proof_kind", "archive"),
            ("repository", "other/lz4"),
            ("tag", "v1.11.1"),
            ("commit", "0" * 40),
            ("root", "f" * 40),
            ("origin", "../git-origin.json"),
            ("commit_body", "other.raw"),
            ("listing", "third_party/upstream/lz4/1.12.0/unknown.json"),
            ("files", ["lz4.c", "LICENSE", "lz4.h"]),
            ("files", ["LICENSE", "lz4.c", "lz4.c"]),
            ("files", ["LICENSE", "lz4.c", "lz4.h", "lz4hc.c"]),
            ("files", ["LICENSE", True, "lz4.h"]),
        )
        for field, value in cases:
            with self.subTest(field=field, value=value):
                changed = dict(self.manifest, **{field: value})
                self.save_manifest(changed)
                with self.assertRaises(ValueError):
                    imports.import_manifest(self.root)
        for key in self.manifest:
            with self.subTest(missing=key):
                changed = dict(self.manifest)
                del changed[key]
                self.save_manifest(changed)
                with self.assertRaises(ValueError):
                    imports.import_manifest(self.root)
        self.save_manifest(dict(self.manifest, archive="invented.tar.gz"))
        with self.assertRaises(ValueError):
            imports.import_manifest(self.root)

    def test_v2_duplicate_manifest_and_foreign_paths_refused(self) -> None:
        self.manifest_path.write_text(
            json.dumps(self.manifest).replace('"schema_version": 2', '"schema_version": 2, "schema_version": 2'),
            encoding="utf-8",
        )
        with self.assertRaises(ValueError):
            imports.import_manifest(self.root)
        for relative in ("../escape", "/absolute", "third_party/lz4/../fixture.txt", "C:/fixture.txt"):
            with self.subTest(relative=relative), self.assertRaises((ValueError, OSError)):
                imports.git_exact_input(self.root, relative, 1, hashlib.sha256(b"x").hexdigest())

    def test_v2_exact_ordinary_body_and_pin_no_line_normalization(self) -> None:
        data = b"fixture LF\n"
        path, relative = self.ordinary(data)
        digest = hashlib.sha256(data).hexdigest()
        self.assertEqual(imports.git_exact_input(self.root, relative, len(data), digest), data)
        for extent, strong in (
            (0, digest),
            (True, digest),
            (len(data) + 1, digest),
            (262145, digest),
            (len(data), "0" * 64),
            (len(data), "BAD"),
        ):
            with self.subTest(extent=extent, strong=strong), self.assertRaises(ValueError):
                imports.git_exact_input(self.root, relative, extent, strong)
        for adapted in (data.replace(b"LF", b"xx"), data.replace(b"\n", b"\r\n")):
            path.write_bytes(adapted)
            with self.assertRaises(ValueError):
                imports.git_exact_input(self.root, relative, len(data), digest)

    def test_v2_held_repeat_and_named_identity_refusal(self) -> None:
        data = b"fixture LF\n"
        path, relative = self.ordinary(data)
        digest = hashlib.sha256(data).hexdigest()
        with (
            patch.object(imports.os, "read", side_effect=[data, b"", b"X" * len(data)]),
            self.assertRaisesRegex(ValueError, "repeat differs"),
        ):
            imports.git_exact_input(self.root, relative, len(data), digest)
        with patch.object(imports.os, "read", return_value=b""), self.assertRaisesRegex(ValueError, "incomplete body"):
            imports.git_exact_input(self.root, relative, len(data), digest)
        with (
            patch.object(imports.os, "get_inheritable", return_value=True),
            self.assertRaisesRegex(ValueError, "held identity differs"),
        ):
            imports.git_exact_input(self.root, relative, len(data), digest)
        other = path.with_name("other.txt")
        other.write_bytes(data)
        with (
            patch.object(imports, "input_path", side_effect=[path, other]),
            self.assertRaisesRegex(ValueError, "named identity changed"),
        ):
            imports.git_exact_input(self.root, relative, len(data), digest)

    def test_v2_held_identity_diagnostic_is_finite_and_sticky(self) -> None:
        data = b"fixture LF\n"
        path, relative = self.ordinary(data)
        digest = hashlib.sha256(data).hexdigest()
        named = imports._git_file_stamp(path.lstat())
        for changed in (*(1 << ordinal for ordinal in range(10)), 0x104, 0x3FF):
            held = tuple(value ^ 1 if changed & (1 << ordinal) else value for ordinal, value in enumerate(named))
            with (
                self.subTest(mask=changed),
                patch.object(imports, "_git_windows_views", return_value=False),
                patch.object(imports, "_git_file_stamp", side_effect=[named, held]),
                patch.object(imports.os, "read", side_effect=AssertionError("unexpected body read")),
                patch.object(imports.os, "close", wraps=imports.os.close) as closed,
                self.assertRaisesRegex(
                    ValueError, rf"^Git source proof held identity differs class=stamp mask={changed:03x}$"
                ),
            ):
                imports.git_exact_input(self.root, relative, len(data), digest)
            closed.assert_called_once()
        with (
            patch.object(imports.os, "get_inheritable", return_value=True),
            patch.object(imports, "_git_windows_views", return_value=False),
            patch.object(imports, "_git_file_stamp", return_value=named) as stamp,
            patch.object(imports.os, "fstat", side_effect=AssertionError("unexpected held metadata")),
            patch.object(imports.os, "read", side_effect=AssertionError("unexpected body read")),
            patch.object(imports.os, "close", wraps=imports.os.close) as closed,
            self.assertRaisesRegex(ValueError, "^Git source proof held identity differs class=inheritable$"),
        ):
            imports.git_exact_input(self.root, relative, len(data), digest)
        stamp.assert_called_once()
        closed.assert_called_once()

    def test_v2_windows_exact_cross_view_relation(self) -> None:
        named_stamp = (1, 2, 0o100644, 0, 0, 1, 7, 10, 20, 0)
        held_stamp = (*named_stamp[:8], 30, named_stamp[9])
        named = (named_stamp, 20)
        held = (held_stamp, 20)
        self.assertEqual(imports._git_view_relation(named, held, True), "match")
        self.assertEqual(imports._git_view_relation((named_stamp, None), (held_stamp, None), False), "stamp")
        self.assertEqual(imports._git_view_relation((named_stamp, None), (named_stamp, None), False), "match")
        for ordinal in range(10):
            if ordinal == 8:
                continue
            mutant = tuple(value ^ 1 if index == ordinal else value for index, value in enumerate(held_stamp))
            with self.subTest(ordinal=ordinal):
                self.assertEqual(imports._git_view_relation(named, (mutant, 20), True), "stamp")
        for left, right in (
            ((named_stamp, None), held),
            (named, (held_stamp, None)),
            ((named_stamp, True), held),
            (named, (held_stamp, "20")),
            ((named_stamp, 21), (held_stamp, 21)),
            (named, (held_stamp, 21)),
        ):
            with self.subTest(left=left, right=right):
                self.assertEqual(imports._git_view_relation(left, right, True), "birthtime")
        with patch.object(imports, "_git_file_stamp", return_value=named_stamp):
            self.assertEqual(imports._git_file_view(SimpleNamespace(st_birthtime_ns=20), True), named)
            self.assertEqual(imports._git_file_view(SimpleNamespace(), False), (named_stamp, None))
            for info in (SimpleNamespace(), SimpleNamespace(st_birthtime_ns=True)):
                with self.assertRaisesRegex(ValueError, "Windows birthtime metadata required"):
                    imports._git_file_view(info, True)

    def test_v2_windows_independent_full_same_view_repeats(self) -> None:
        data = b"fixture LF\n"
        path, relative = self.ordinary(data)
        digest = hashlib.sha256(data).hexdigest()
        named_stamp = (1, 2, 0o100644, 0, 0, 1, len(data), 10, 20, 0)
        held_stamp = (*named_stamp[:8], 30, named_stamp[9])
        named = (named_stamp, 20)
        held = (held_stamp, 20)
        held_ctime = ((*held_stamp[:8], 31, held_stamp[9]), 20)
        named_ctime = ((*named_stamp[:8], 21, named_stamp[9]), 20)
        held_birth = (held_stamp, 21)
        named_birth = (named_stamp, 21)
        with (
            patch.object(imports, "_git_windows_views", return_value=True),
            patch.object(imports, "_git_file_view", side_effect=[named, held, held, named, held, named]) as views,
            patch.object(imports.os, "close", wraps=imports.os.close) as closed,
        ):
            self.assertEqual(imports.git_exact_input(self.root, relative, len(data), digest), data)
        self.assertEqual(views.call_count, 6)
        closed.assert_called_once()
        for views, reason in (
            ([named, held, held_ctime], "held extent changed"),
            ([named, held, held_birth], "held extent changed"),
            ([named, held, held, named, held_ctime], "repeat extent changed"),
            ([named, held, held, named, held_birth], "repeat extent changed"),
            ([named, held, held, named, held, named_ctime], "named identity changed"),
            ([named, held, held, named, held, named_birth], "named identity changed"),
        ):
            with (
                self.subTest(reason=reason, views=views),
                patch.object(imports, "_git_windows_views", return_value=True),
                patch.object(imports, "_git_file_view", side_effect=views),
                patch.object(imports.os, "close", wraps=imports.os.close) as closed,
                self.assertRaisesRegex(ValueError, reason),
            ):
                imports.git_exact_input(self.root, relative, len(data), digest)
            closed.assert_called_once()
        # A first named-view change must stop before seeking or reading again.
        for changed in (named_ctime, named_birth):
            with (
                self.subTest(first_named=changed),
                patch.object(imports, "_git_windows_views", return_value=True),
                patch.object(imports, "_git_file_view", side_effect=[named, held, held, changed]) as views,
                patch.object(imports.os, "read", wraps=imports.os.read) as reads,
                patch.object(imports.os, "lseek", wraps=imports.os.lseek) as seeks,
                patch.object(imports.os, "close", wraps=imports.os.close) as closed,
                self.assertRaisesRegex(ValueError, "first named identity changed"),
            ):
                imports.git_exact_input(self.root, relative, len(data), digest)
            self.assertEqual(views.call_count, 4)
            self.assertEqual(reads.call_count, 2)
            seeks.assert_not_called()
            closed.assert_called_once()
        other = path.with_name("not-the-original.txt")
        other.write_bytes(data)
        with (
            patch.object(imports, "_git_windows_views", return_value=True),
            patch.object(imports, "input_path", side_effect=[path, other]),
            patch.object(imports, "_git_file_view", side_effect=[named, held, held]) as views,
            patch.object(imports.os, "read", wraps=imports.os.read) as reads,
            patch.object(imports.os, "lseek", wraps=imports.os.lseek) as seeks,
            patch.object(imports.os, "close", wraps=imports.os.close) as closed,
            self.assertRaisesRegex(ValueError, "first named identity changed"),
        ):
            imports.git_exact_input(self.root, relative, len(data), digest)
        self.assertEqual(views.call_count, 3)
        self.assertEqual(reads.call_count, 2)
        seeks.assert_not_called()
        closed.assert_called_once()
        with (
            patch.object(imports, "_git_windows_views", return_value=True),
            patch.object(imports, "_git_file_view", side_effect=[named, held_birth]),
            patch.object(imports.os, "read", side_effect=AssertionError("unexpected body read")),
            patch.object(imports.os, "close", wraps=imports.os.close) as closed,
            self.assertRaisesRegex(ValueError, "^Git source proof held identity differs class=birthtime$"),
        ):
            imports.git_exact_input(self.root, relative, len(data), digest)
        closed.assert_called_once()

    def test_v2_hardlink_refusal(self) -> None:
        # Only a synthetic disposable fixture, no privileges or settings.
        data = b"fixture LF\n"
        path, relative = self.ordinary(data)
        alias = path.with_name("alias.txt")
        os.link(path, alias)
        with self.assertRaisesRegex(ValueError, "ordinary file required"):
            imports.git_exact_input(self.root, relative, len(data), hashlib.sha256(data).hexdigest())

    def test_v2_projection_is_exact_and_never_grants_archive_equivalence(self) -> None:
        result = imports._git_projection(self.result())
        self.assertEqual(result["schema_version"], 2)
        self.assertEqual(result["proof_kind"], "immutable-git-source")
        self.assertEqual(
            result["canonical_paths"], ["third_party/lz4/LICENSE", "third_party/lz4/lz4.c", "third_party/lz4/lz4.h"]
        )
        self.assertEqual(result["adapted_paths"], [])
        self.assertEqual(result["selected_bytes"], 195517)
        self.assertIs(result["archive_equivalent"], False)
        self.assertIs(result["local_signature_verified"], False)
        self.assertNotIn("archive", result)
        self.assertNotIn("archive_sha256", result)
        self.assertEqual(
            result["source_sha256"],
            {
                "third_party/lz4/LICENSE": "8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c",
                "third_party/lz4/lz4.c": "65cbd7c7c6f5a5748ddd11696e3951c5b0552bea1487d716e330b04e3f9d55cd",
                "third_party/lz4/lz4.h": "b91d321af29c09be42637a36eaecd84b23b29f7228ba063b88ef6bf1c1937e06",
            },
        )

    def test_v2_any_stale_or_authority_forged_result_refused(self) -> None:
        result = self.result()
        changes = (
            ("state", "SYNTHETIC_GIT_SOURCE_RELATION"),
            ("repository", "other/lz4"),
            ("tag", "v1.11.1"),
            ("commit", "0" * 40),
            ("root", "0" * 40),
            ("rows", 278),
            ("tree_nodes", 47),
            ("blobs", 233),
            ("tree_raw_bytes", 11357),
            ("tree_ledger_sha256", "0" * 64),
            ("selected_roles", 2),
            ("selected_bytes", 195516),
            ("selected_ledger_sha256", "0" * 64),
            ("publisher_origin", "SELF_DECLARED"),
        )
        for field, value in changes:
            with self.subTest(field=field), self.assertRaises(ValueError):
                imports._git_projection(replace(result, **{field: value}))
        for field in (
            "local_signature_verified",
            "archive_equivalent",
            "vendor_execution_authorized",
            "build_authorized",
            "runtime_qualified",
            "rights_assessed",
            "distribution_authorized",
            "title_authority",
            "store_certified",
        ):
            for value in (True, 0):
                with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                    imports._git_projection(replace(result, **{field: value}))
        with self.assertRaises(ValueError):
            imports._git_projection({"state": result.state})

    def test_v2_fake_origin_cannot_use_real_official_resolver(self) -> None:
        # Even a fake successful file-reader stub cannot synthesize official proof.
        # The actual pure validator runs against fixed official authority and refuses.
        with (
            patch.object(imports, "git_exact_input", return_value=b"not an official role"),
            self.assertRaises(proof.Refusal),
        ):
            imports.classify_git(self.root, self.manifest)


@unittest.skipUnless(os.name == "nt", "The refactor audit uses Windows PowerShell")
class VendorAuditIntegrationTests(VendorImportFixture):
    def setUp(self) -> None:
        super().setUp()
        self.members["lz4.c"] = b"int fixture(void) {\n" + b"    operation();\n" * 125 + b"    return 0;\n}\n"
        (self.root / imports.SOURCE_ROOT / "lz4.c").write_bytes(self.members["lz4.c"])
        self.save_archive()
        tools = self.root / "tools"
        tools.mkdir()
        for name in ("refactor_audit.ps1", "vendor_imports.py", "json_input.py", "native_build_provenance.py"):
            (tools / name).write_bytes((imports.ROOT / "tools" / name).read_bytes())
        git = executable_path("git")
        for arguments in (
            ("init", "-q", "--initial-branch=main"),
            ("add", "tools"),
            ("-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid", "commit", "-qm", "fixture"),
        ):
            subprocess.run([git, "-C", str(self.root), *arguments], check=True, capture_output=True, timeout=20)

    def audit(self) -> subprocess.CompletedProcess:
        return subprocess.run(
            [
                executable_path("powershell"),
                "-NoProfile",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(self.root / "tools/refactor_audit.ps1"),
                "-ChangedOnly",
                "-MaxFunctionLines",
                "120",
                "-MaxComplexityMarkers",
                "35",
                "-FailOnFindings",
            ],
            check=False,
            capture_output=True,
            text=True,
            timeout=30,
        )

    def test_only_the_archive_proven_import_receives_numeric_classification(self) -> None:
        canonical = self.audit()
        self.assertEqual(canonical.returncode, 0, canonical.stderr)
        self.assertIn("upstream_refactor_lead category=large-function", canonical.stdout)
        path = self.root / imports.SOURCE_ROOT / "lz4.c"
        path.write_bytes(path.read_bytes().replace(b"return 0;", b"operation();\n    return 0;"))
        adapted = self.audit()
        self.assertNotEqual(adapted.returncode, 0)
        self.assertIn("refactor_finding category=large-function", adapted.stdout)
        self.assertNotIn("upstream_refactor_lead", adapted.stdout)

    def test_first_party_code_and_invalid_provenance_still_block(self) -> None:
        path = self.root / "src/owned.c"
        path.parent.mkdir()
        path.write_bytes(self.members["lz4.c"])
        owned = self.audit()
        self.assertNotEqual(owned.returncode, 0)
        self.assertIn("refactor_finding category=large-function", owned.stdout)
        self.assertIn("src", owned.stdout)
        path.unlink()
        archive = self.root / self.manifest["archive"]
        archive.write_bytes(archive.read_bytes() + b"changed archive")
        invalid = self.audit()
        self.assertNotEqual(invalid.returncode, 0)
        self.assertNotIn("status=clean", invalid.stdout)
        self.assertIn("proof failed", invalid.stderr)

    def test_v2_missing_proof_does_not_receive_legacy_numeric_classification(self) -> None:
        # Old fixture-copy behavior remains unchanged for archive tests.
        module = "lz4_git_source_receipt.py"
        (self.root / "tools" / module).write_bytes((imports.ROOT / "tools" / module).read_bytes())
        self.manifest = imports.expected_git_manifest()
        self.save_manifest()
        result = self.audit()
        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn("upstream_refactor_lead", result.stdout)
        self.assertNotIn("status=clean", result.stdout)


if __name__ == "__main__":
    unittest.main()
