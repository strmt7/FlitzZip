"""Original synthetic LLVM-mingw inert archive and metadata controls; no network or compiler execution."""

import hashlib
import io
import lzma
import os
import struct
import tarfile
import tempfile
import time
import unittest
import urllib.request
from pathlib import Path

from tools import llvm_mingw_ucrt_inert_qualification as actor


def tar_body(entries, *, sort=True):
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        ordered = (
            sorted(entries, key=lambda row: tuple(part.encode("utf-8") for part in row[0].split("/")))
            if sort
            else entries
        )
        for name, kind, value in ordered:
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


class LLVMMinGWInertPureTests(unittest.TestCase):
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
                (actor.PREFIX, tarfile.DIRTYPE, None),
                (f"{actor.PREFIX}/bin", tarfile.DIRTYPE, None),
                (f"{actor.PREFIX}/bin/python", tarfile.REGTYPE, original),
                (f"{actor.PREFIX}/bin/alias", tarfile.SYMTYPE, "python"),
                (f"{actor.PREFIX}/bin/link", tarfile.LNKTYPE, f"{actor.PREFIX}/bin/python"),
            ]
        )
        deadline = time.monotonic() + 10
        with tempfile.TemporaryDirectory() as td, io.BytesIO(data) as stream:
            root = Path(td) / "runtime"
            preflight = actor.ustar_preflight(stream, len(data), deadline)
            with tarfile.open(fileobj=stream, mode="r:", encoding="utf-8", errors="strict") as archive:
                rows, total, last = actor.roster(archive, deadline, preflight)
                self.assertEqual(total, len(original))
                actor.tar_terminal(stream, last, len(data), deadline)
                selected = actor.extract(archive, rows, root, deadline)
            self.assertEqual(
                set(selected),
                {
                    actor.PREFIX,
                    f"{actor.PREFIX}/bin",
                    f"{actor.PREFIX}/bin/python",
                    f"{actor.PREFIX}/bin/alias",
                    f"{actor.PREFIX}/bin/link",
                },
            )
            self.assertEqual(selected[f"{actor.PREFIX}/bin/python"]["archive_mode"], 0o777)
            self.assertEqual(selected[f"{actor.PREFIX}/bin/python"]["private_mode"], 0o700)
            self.assertEqual(selected[f"{actor.PREFIX}/bin/python"]["sha256"], hashlib.sha256(original).hexdigest())
            self.assertEqual((root / f"{actor.PREFIX}/bin/alias").readlink().as_posix(), "python")
            self.assertEqual(
                (root / f"{actor.PREFIX}/bin/python").stat().st_ino,
                (root / f"{actor.PREFIX}/bin/link").stat().st_ino,
            )
            self.assertEqual(actor.inventory(root, rows, os.geteuid(), deadline), selected)
            (root / f"{actor.PREFIX}/bin/python").write_bytes(b"changed")
            with self.assertRaises(ValueError):
                actor.inventory(root, rows, os.geteuid(), deadline)

    def test_private_roster_refuses_alias_and_special_roles_before_extraction(self):
        root = (actor.PREFIX, tarfile.DIRTYPE, None)
        d = (f"{actor.PREFIX}/bin", tarfile.DIRTYPE, None)
        f = (f"{actor.PREFIX}/bin/file", tarfile.REGTYPE, b"x")
        scenarios = [
            [root, d, f, f],
            [f],
            [root, d, (f"{actor.PREFIX}/bin/a", tarfile.SYMTYPE, "b"), (f"{actor.PREFIX}/bin/b", tarfile.SYMTYPE, "a")],
            [root, d, (f"{actor.PREFIX}/bin/a", tarfile.SYMTYPE, "missing")],
            [
                root,
                d,
                f,
                (f"{actor.PREFIX}/bin/a", tarfile.SYMTYPE, "file"),
                (f"{actor.PREFIX}/bin/h", tarfile.LNKTYPE, f"{actor.PREFIX}/bin/a"),
            ],
            [
                root,
                d,
                (f"{actor.PREFIX}/bin/a", tarfile.SYMTYPE, "file"),
                f,
                (f"{actor.PREFIX}/bin/a/child", tarfile.REGTYPE, b"y"),
            ],
            [root, d, (f"{actor.PREFIX}/bin/device", tarfile.CHRTYPE, None)],
            [root, d, (f"{actor.PREFIX}/bin/a", tarfile.SYMTYPE, "../../outside")],
        ]
        for entries in scenarios:
            data = tar_body(entries)
            with self.subTest(entries=entries), io.BytesIO(data) as stream, self.assertRaises(ValueError):
                deadline = time.monotonic() + 10
                preflight = actor.ustar_preflight(stream, len(data), deadline)
                with tarfile.open(fileobj=stream, mode="r:", encoding="utf-8", errors="strict") as archive:
                    actor.roster(archive, deadline, preflight)

    def test_terminal_padding_and_native_geometry(self):
        data = tar_body(
            [
                (actor.PREFIX, tarfile.DIRTYPE, None),
                (f"{actor.PREFIX}/bin", tarfile.DIRTYPE, None),
                (f"{actor.PREFIX}/bin/file", tarfile.REGTYPE, b"x"),
            ]
        )
        deadline = time.monotonic() + 10
        with io.BytesIO(data) as stream:
            preflight = actor.ustar_preflight(stream, len(data), deadline)
            with tarfile.open(fileobj=stream, mode="r:", encoding="utf-8", errors="strict") as archive:
                _, _, last = actor.roster(archive, deadline, preflight)
                actor.tar_terminal(stream, last, len(data), deadline)
        with io.BytesIO(data[:-1] + b"x") as stream, self.assertRaises(ValueError):
            actor.tar_terminal(stream, last, len(data), deadline)
        with io.BytesIO(data[: last + 512]) as stream, self.assertRaises(ValueError):
            actor.tar_terminal(stream, last, last + 512, deadline)
        self.assertEqual(actor.map_file([(0, 8, 2), (8, 20, 10)], 5, 12), 7)
        for loads in ([(0, 8, 2), (9, 20, 11)], [(0, 8, 2), (8, 20, 11)], [(0, 8, 2), (6, 20, 8)]):
            with self.subTest(loads=loads), self.assertRaises(ValueError):
                actor.map_file(loads, 5, 12)

    def test_exact_raw_ustar_preflight_and_hidden_record_refusals(self):
        root = (actor.PREFIX, tarfile.DIRTYPE, None)
        first = (f"{actor.PREFIX}/a", tarfile.REGTYPE, b"x")
        last = (f"{actor.PREFIX}/b", tarfile.REGTYPE, b"y")
        data = tar_body([root, first, last])
        deadline = time.monotonic() + 10
        with io.BytesIO(data) as stream:
            preflight = actor.ustar_preflight(stream, len(data), deadline, cap=3)
            self.assertEqual(preflight[:3], (3, 2, 2560))
            with tarfile.open(fileobj=stream, mode="r:", encoding="utf-8", errors="strict") as archive:
                self.assertEqual(actor.roster(archive, deadline, preflight)[1], 2)
        with io.BytesIO(data) as stream, self.assertRaisesRegex(ValueError, "bounded raw USTAR count"):
            actor.ustar_preflight(stream, len(data), deadline, cap=2)

        def header_change(offset, value):
            changed = bytearray(data)
            changed[offset : offset + len(value)] = value
            changed[148:156] = b"        "
            changed[148:156] = f"{sum(changed[:512]):06o}".encode("ascii") + b"\0 "
            return changed

        for kind in (b"x", b"g", b"L", b"K", b"S"):
            # A hidden extension advertises a large extent without providing
            # any such payload; reject its type before parser allocation/read.
            changed = header_change(156, kind)
            changed[124:136] = f"{actor.TAR_CAP - 512:011o}".encode("ascii") + b"\0"
            changed[148:156] = b"        "
            changed[148:156] = f"{sum(changed[:512]):06o}".encode("ascii") + b"\0 "
            with (
                self.subTest(kind=kind),
                io.BytesIO(changed) as stream,
                self.assertRaisesRegex(ValueError, "fixed USTAR ordinary type"),
            ):
                actor.ustar_preflight(stream, len(data), deadline)
        for offset, value, reason in (
            (108, b"0000001\0", "ordinary USTAR mode and numeric owner"),
            (116, b"0000001\0", "ordinary USTAR mode and numeric owner"),
            (257, b"notar\0", "exact USTAR magic and padding"),
            (500, b"x", "exact USTAR magic and padding"),
            (136, b"00000000001\0", "single publisher USTAR modification time"),
            (124, b"\x80" + b"\0" * 11, "USTAR numeric digits"),
        ):
            with (
                self.subTest(offset=offset),
                io.BytesIO(header_change(offset, value)) as stream,
                self.assertRaisesRegex(ValueError, reason),
            ):
                actor.ustar_preflight(stream, len(data), deadline)
        changed = bytearray(data)
        changed[0] ^= 1
        with io.BytesIO(changed) as stream, self.assertRaisesRegex(ValueError, "USTAR header checksum"):
            actor.ustar_preflight(stream, len(data), deadline)
        changed = bytearray(data)
        changed[1025] = 1
        with io.BytesIO(changed) as stream, self.assertRaisesRegex(ValueError, "zero USTAR body padding"):
            actor.ustar_preflight(stream, len(data), deadline)
        unsorted = tar_body([root, last, first], sort=False)
        with io.BytesIO(unsorted) as stream, self.assertRaisesRegex(ValueError, "sorted distinct USTAR member paths"):
            actor.ustar_preflight(stream, len(unsorted), deadline)
        long_parent = f"{actor.PREFIX}/" + "a" * 80
        long_name = long_parent + "/" + "b" * 60
        long_body = tar_body([root, (long_parent, tarfile.DIRTYPE, None), (long_name, tarfile.REGTYPE, b"z")])
        with io.BytesIO(long_body) as stream:
            long_preflight = actor.ustar_preflight(stream, len(long_body), deadline)
            with tarfile.open(fileobj=stream, mode="r:", encoding="utf-8", errors="strict") as archive:
                self.assertIn(long_name, actor.roster(archive, deadline, long_preflight)[0])
        different = tar_body([root, first, (f"{actor.PREFIX}/c", tarfile.REGTYPE, b"y")])
        with (
            io.BytesIO(different) as stream,
            tarfile.open(fileobj=stream, mode="r:", encoding="utf-8", errors="strict") as archive,
            self.assertRaisesRegex(ValueError, "complete raw USTAR and parser roster join"),
        ):
            actor.roster(archive, deadline, preflight)

    def test_bounded_elf_dynamic_string_count_before_decoding(self):
        def fixture(needed_count, soname_count=0, poison=False, flags=(), interps=()):
            body = bytearray(16384)
            body[:7] = b"\x7fELF\x02\x01\x01"
            struct.pack_into("<HHIQQQIHHHHHH", body, 16, 3, 62, 1, 0, 64, 0, 0, 64, 56, 2 + len(interps), 0, 0, 0)
            table = bytearray()
            tags = [(5, 8192), (10, 4096)]
            for i in range(needed_count):
                tags.append((1, 99999 if poison else len(table)))
                table.extend(f"lib{i}.so\0".encode("ascii"))
            for _ in range(soname_count):
                tags.append((14, 99999 if poison else 0))
            tags.extend(flags)
            tags.append((0, 0))
            dynamic = b"".join(struct.pack("<qQ", tag, value) for tag, value in tags)
            struct.pack_into("<IIQQQQQQ", body, 64, 1, 4, 0, 0, 0, len(body), len(body), 4096)
            struct.pack_into("<IIQQQQQQ", body, 120, 2, 4, 512, 512, 0, len(dynamic), len(dynamic), 8)
            body[512 : 512 + len(dynamic)] = dynamic
            for i, interpreter in enumerate(interps):
                at = 4096 + i * 128
                struct.pack_into(
                    "<IIQQQQQQ",
                    body,
                    176 + i * 56,
                    3,
                    4,
                    at,
                    at,
                    0,
                    len(interpreter),
                    len(interpreter),
                    1,
                )
                body[at : at + len(interpreter)] = interpreter
            body[8192 : 8192 + len(table)] = table
            return bytes(body)

        good = fixture(64, 1, flags=((30, 2), (0x6FFFFFFB, 4)), interps=(b"/lib/ld.so\0",))
        with io.BytesIO(good) as stream:
            observed = actor.elf(stream, len(good))
            self.assertEqual(len(observed["needed"]), 64)
            self.assertEqual(observed["soname"], ["lib0.so"])
            self.assertEqual(observed["flags"], [[30, 2], [0x6FFFFFFB, 4]])
            self.assertEqual(observed["interp"], ["/lib/ld.so"])
        for bad in (fixture(65, poison=True), fixture(0, 2, poison=True)):
            with io.BytesIO(bad) as stream, self.assertRaisesRegex(ValueError, "bounded dynamic string references"):
                actor.elf(stream, len(bad))
        for tag in (30, 0x6FFFFFFB):
            bad = fixture(0, flags=((tag, 1), (tag, 2)))
            with io.BytesIO(bad) as stream, self.assertRaisesRegex(ValueError, "singleton dynamic flag tags"):
                actor.elf(stream, len(bad))
        bad = fixture(0, interps=(b"xx", b"xx"))
        with io.BytesIO(bad) as stream, self.assertRaisesRegex(ValueError, "singleton ELF interpreter"):
            actor.elf(stream, len(bad))

    def test_bounded_cumulative_report_rows_before_append(self):
        row = {"name": "synthetic", "value": "quoted\\body"}
        extent = len(actor.json_bytes(row))
        first = []
        second = []
        budget = actor.ReportRows(3 * extent + 1)
        budget.append(first, row)
        budget.append(first, row)
        budget.append(second, row)
        self.assertEqual((len(first), len(second)), (2, 1))
        self.assertEqual(budget.used, budget.cap)
        with self.assertRaisesRegex(ValueError, "bounded cumulative publisher report rows"):
            budget.append(second, row)
        self.assertEqual((len(first), len(second)), (2, 1))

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

        self.assertEqual(
            actor.EXPECTED_ROUTES[0:2], ("bin/x86_64-w64-mingw32-clang++", "bin/aarch64-w64-mingw32-clang++")
        )
        self.assertEqual(actor.ASSET_SIZE, 84086044)
        self.assertEqual(actor.ASSET_SHA, "7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be")

    def test_exact_xz_single_stream_and_bounded_output(self):
        raw = b"original synthetic XZ input\0" * 100
        compressed = lzma.compress(raw, format=lzma.FORMAT_XZ, preset=1)
        deadline = time.monotonic() + 10
        with io.BytesIO(compressed) as source, io.BytesIO() as output:
            self.assertEqual(actor.decompress_xz(source, output, deadline, len(raw), actor.XZ_MEMORY_CAP), len(raw))
            self.assertEqual(output.getvalue(), raw)
        for bad, cap in (
            (compressed + b"x", len(raw)),
            (compressed + compressed, len(raw)),
            (compressed[:-1], len(raw)),
            (compressed, len(raw) - 1),
        ):
            with (
                self.subTest(cap=cap),
                io.BytesIO(bad) as source,
                io.BytesIO() as output,
                self.assertRaises((ValueError, lzma.LZMAError)),
            ):
                actor.decompress_xz(source, output, deadline, cap, actor.XZ_MEMORY_CAP)

    def test_pe_header_and_compiler_route_inert_geometry(self):
        for machine in (0x8664, 0xAA64):
            raw = bytearray(512)
            raw[:2] = b"MZ"
            struct.pack_into("<I", raw, 0x3C, 128)
            raw[128:132] = b"PE\0\0"
            struct.pack_into("<HHIIIHH", raw, 132, machine, 1, 0, 0, 0, 240, 2)
            with io.BytesIO(raw) as stream:
                self.assertEqual(actor.pe_header(stream, len(raw))["machine"], machine)
            with io.BytesIO(raw) as stream, self.assertRaises(ValueError):
                actor.pe_header(stream, 160)
        root = actor.PREFIX + "/"
        alias = actor.EXPECTED_ROUTES[0]
        real = root + "bin/clang-23"
        rows = {
            root + alias: {"kind": "symlink", "resolved": real},
            real: {"kind": "file", "bytes": 12, "sha256": "a" * 64, "private_mode": 0o700},
        }
        result = actor.compiler_routes(rows, [{"name": real, "metadata": {"elfType": 3}}], [])
        self.assertEqual(result[alias]["state"], "ELF_DYNAMIC_METADATA")
        self.assertEqual(result[alias]["target"], real)
        self.assertEqual(result[actor.EXPECTED_ROUTES[1]]["state"], "ABSENT")
        script = actor.compiler_routes(rows, [], [{"name": real}])
        self.assertEqual(script[alias]["state"], "SCRIPT_UNEXECUTED")


if __name__ == "__main__":
    unittest.main()
