"""Pure controls for the exact selected native loader receipt; no candidates run."""

import stat
import unittest
from pathlib import Path
from types import SimpleNamespace

from tools import semgrep_security3_native_gate as gate


class NativeGatePureTests(unittest.TestCase):
    def test_cpython314_exact_directory_roster(self):
        self.assertEqual(len(gate.BASELINE_DIRECTORIES), 6)
        self.assertNotIn("include/python3.14", gate.BASELINE_DIRECTORIES)
        installed = {"lib/python3.14/site-packages/fixture/data": None}
        dirs = set(gate.BASELINE_DIRECTORIES) | {"lib/python3.14/site-packages/fixture"}
        gate.directory_roles(dirs, installed)
        for changed, missing, extra, stale in (
            (dirs | {"include/python3.14"}, 0, 1, True),
            (dirs - {"include"}, 1, 0, False),
            ((dirs - {"include", "lib/python3.14/site-packages/fixture"}) | {"unknown"}, 2, 1, False),
        ):
            with self.subTest(changed=changed), self.assertRaises(gate.DirectoryHold) as refusal:
                gate.directory_roles(changed, installed)
            row = refusal.exception.details
            self.assertEqual(
                (row["missing_count"], row["extra_count"], row["extra_stale_include"]), (missing, extra, stale)
            )
            self.assertEqual(row["missing_baseline"], ["include"] if missing else [])
            self.assertEqual(len(row["missing_names_sha256"]), 64)
            self.assertEqual(len(row["extra_names_sha256"]), 64)
            self.assertNotIn("unknown", repr(row))

    def test_cpython314_utf8_baseline_exact(self):
        self.assertEqual(len(gate.BASELINE), 10)
        self.assertEqual(gate.PYTHON_COPIES, ("bin/python", "bin/python3", "bin/python3.14", "bin/𝜋thon"))
        self.assertTrue(set(gate.PYTHON_COPIES) <= gate.BASELINE)
        pin = [1, "fixed", 0o600]
        installed = {"lib/site/fixture": ["fixture", "wheel-payload", pin]}
        files = {name: pin for name in gate.BASELINE} | {name: row[2] for name, row in installed.items()}
        gate.baseline_roles(files, installed)
        for changed in (
            files | {"bin/πthon": pin},
            {k: v for k, v in files.items() if k != "bin/𝜋thon"},
            {k: v for k, v in files.items() if k != "lib/site/fixture"},
        ):
            with self.subTest(changed=changed), self.assertRaisesRegex(ValueError, "baseline-roster"):
                gate.baseline_roles(changed, installed)
        with self.assertRaisesRegex(ValueError, "baseline-payload"):
            gate.baseline_roles(files | {"lib/site/fixture": [2, "changed", 0o600]}, installed)

    def test_existing_mapping_positive_and_negative_controls(self):
        self.assertEqual(gate.controls(), 9)

    def test_exact_loader_paths_and_direct_interpreter(self):
        expected = {"libc.so.6": "host:libc.so.6", gate.LOADER: "host:" + gate.LOADER}
        paths = {
            "host:libc.so.6": ["/usr/lib/x86_64-linux-gnu/libc.so.6", "/lib/x86_64-linux-gnu/libc.so.6"],
            "host:" + gate.LOADER: [gate.INTERPRETER],
        }
        raw = (
            b"\tlinux-vdso.so.1 (0x1234)\n"
            b"\tlibc.so.6 => /lib/x86_64-linux-gnu/libc.so.6 (0x1234)\n"
            b"\t/lib64/ld-linux-x86-64.so.2 (0x1234)\n"
        )
        self.assertEqual(gate.parse_loader(raw, expected, paths), expected)
        for changed in (
            raw.replace(b"libc.so.6 =>", b"unexpected.so =>"),
            raw.replace(b"/lib/x86_64-linux-gnu/libc.so.6", b"/private/libc.so.6"),
            raw.replace(b"/lib64/ld-linux-x86-64.so.2", b"/tmp/ld-linux-x86-64.so.2"),
            raw.replace(b" => /lib/x86_64-linux-gnu/libc.so.6 (0x1234)", b" => not found"),
            raw + raw.splitlines(keepends=True)[1],
            raw + raw.splitlines(keepends=True)[0],
            b"".join(raw.splitlines(keepends=True)[1:]),
            b"".join(raw.splitlines(keepends=True)[:2]),
            raw[:-1],
            raw + b"\xff\n",
        ):
            with self.subTest(changed=changed), self.assertRaises((ValueError, UnicodeError)):
                gate.parse_loader(changed, expected, paths)

    def test_relative_role_aliases_refused(self):
        self.assertEqual(gate.canonical_relative("lib/x.so"), Path("lib/x.so"))
        for bad in ("/lib/x.so", "../x.so", "a/../x.so", "./x.so", "a//x.so", ""):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                gate.canonical_relative(bad)

    def test_nominal_unknown_needed_refused_before_loader(self):
        base = {
            "interp": [gate.INTERPRETER],
            "rpath": [],
            "soname": [],
            "runpath": [gate.BUILD_RUNPATH + ":$ORIGIN/libs"],
            "needed": ["missing.so"],
        }
        bundle = {
            gate.BUNDLE + f"lib{i}.so": {
                "soname": [f"lib{i}.so"],
                "runpath": ["$ORIGIN"],
                "rpath": [],
                "interp": [],
                "needed": [],
            }
            for i in range(26)
        }
        extensions = {
            f"module{i}.so": {"soname": [], "runpath": [], "rpath": [], "interp": [], "needed": []} for i in range(13)
        }
        with self.assertRaises(ValueError):
            gate.nominal({gate.CORE: base, **bundle, **extensions}, {"python": {"elf": {"needed": []}}})

    def test_stock_python_compound_metadata_admission(self):
        def row(mode=0o755, links=1, extent=4096, owner=1001, kind=stat.S_IFREG):
            return SimpleNamespace(
                st_mode=kind | mode,
                st_nlink=links,
                st_size=extent,
                st_uid=owner,
            )

        self.assertEqual(gate.stock_mode_failures(row(), 1001), [])
        self.assertEqual(gate.stock_mode_failures(row(owner=0), 1001), [])
        for info, expected in (
            (row(kind=stat.S_IFDIR), ["regular"]),
            (row(links=2), ["single-link"]),
            (row(extent=0), ["bounded-extent"]),
            (row(extent=320 * gate.MIB + 1), ["bounded-extent"]),
            (row(mode=0o4755), ["no-special-bits"]),
            (row(mode=0o775), ["no-group-other-write"]),
            (row(mode=0o757), ["no-group-other-write"]),
            (row(owner=1002), ["stock-owner"]),
            (
                row(mode=0o4777, links=3, owner=1002),
                ["single-link", "no-special-bits", "no-group-other-write", "stock-owner"],
            ),
        ):
            with self.subTest(expected=expected):
                self.assertEqual(gate.stock_mode_failures(info, 1001), expected)


if __name__ == "__main__":
    unittest.main()
