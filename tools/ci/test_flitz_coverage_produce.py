"""Pure invented controls for the shared coverage producer (no tools or compiler launched)."""

import copy
import hashlib
import subprocess
import tempfile
import unittest
from pathlib import Path

from flitz_coverage_produce import (
    Hold,
    child_diagnostic,
    classify,
    cmake_version,
    config_read,
    coverage_source_lists,
    decode,
    dependency_closure,
    diagnostic_reason,
    direct_closure,
    exclusive,
    export_diagnostic,
    junit_results,
    observed_version,
    parse_attributes,
    safe_name,
    tracked_body,
    wire,
)


def config():
    tools = {k: k for k in ("cc", "cxx", "cov", "profdata", "cmake", "ctest", "ninja", "clang")}
    lane = {
        "platform": "linux",
        "enabled": True,
        "kind": "direct",
        "compiler": "clang",
        "llvm_version": "22.1.2",
        "cmake_version": "4.5.1",
        "ninja_version": "1.13.2",
        "tools": tools,
        "definitions": [],
        "source_dir": ".",
        "expected_skip_patterns": [],
        "min_free_gib": 8,
        "timeout_seconds": 300,
        "direct_targets": [
            {
                "name": "fixture",
                "sources": [
                    {"path": "src/codec.cpp", "includes": ["src", "."], "defines": ["FEATURE=1"], "flags": ["-Werror"]},
                    {"path": "tests/test.cpp", "includes": ["src"], "defines": [], "flags": []},
                ],
                "link_flags": ["-fno-lto"],
                "arguments": [[]],
            }
        ],
    }
    return {
        "schema": "flitz-coverage-config-v1",
        "repo": "FlitzFS",
        "classes": [
            {"prefix": "src/", "class": "maintained"},
            {"prefix": "src/vendor/", "class": "vendor"},
            {"prefix": "src/model_test.cpp", "class": "test"},
            {"prefix": "tests/", "class": "test"},
            {"prefix": "tools/", "class": "maintained"},
        ],
        "native_lanes": {"linux-direct": lane},
        "python_lane": {"enabled": False, "version": "7.18.1", "tested_scripts": ["tools/test_fixture.py"]},
    }


class ProducerControls(unittest.TestCase):
    def write(self, root, name, data):
        p = root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
        return p

    def test_exact_schema_and_per_tu_config(self):
        with tempfile.TemporaryDirectory() as td:
            p = self.write(Path(td), "config.json", wire(config()))
            self.assertEqual(config_read(p)[0], config())

    def test_compiled_export_keeps_uncompiled_denominator(self):
        inv = {
            "src/used.cpp": {"class": "maintained", "language": "native"},
            "src/unused.hpp": {"class": "maintained", "language": "native"},
            "src/vendor.hpp": {"class": "vendor", "language": "native"},
            "tests/test.cpp": {"class": "test", "language": "native"},
            "tools/code.py": {"class": "maintained", "language": "python"},
        }
        self.assertEqual(
            coverage_source_lists(inv, list(inv)[:1] + list(inv)[2:]),
            (["src/unused.hpp", "src/used.cpp"], ["src/used.cpp"]),
        )
        with self.assertRaisesRegex(Hold, "maintained-compiled-empty"):
            coverage_source_lists(inv, ["tests/test.cpp"])

    def test_exact_finite_cmake_runner_images(self):
        with tempfile.TemporaryDirectory() as td:
            c = config()
            options = c["native_lanes"]["linux-direct"]
            options["kind"] = "cmake"
            options["direct_targets"] = []
            options["cmake_version"] = {"20261214.36.1": "4.5.1", "20261220.41.1": "4.5.2"}
            p = self.write(Path(td), "images.json", wire(c))
            lane = config_read(p)[0]["native_lanes"]["linux-direct"]
            self.assertEqual(cmake_version(lane, {"ImageVersion": "20261214.36.1"}), "4.5.1")
            self.assertEqual(cmake_version(lane, {"ImageVersion": "20261220.41.1"}), "4.5.2")
            for env in ({}, {"ImageVersion": "20261221.1.1"}):
                with self.assertRaisesRegex(Hold, "cmake-image"):
                    cmake_version(lane, env)
            options["cmake_version"]["20261221.1.1"] = "4.5.3"
            with self.assertRaisesRegex(Hold, "cmake-version"):
                config_read(self.write(Path(td), "unsupported.json", wire(c)))

    def test_bad_flag_unknown_tool_and_noncanonical(self):
        for fault in ("flag", "tool", "canonical"):
            with self.subTest(fault=fault), tempfile.TemporaryDirectory() as td:
                c = config()
                v = c["native_lanes"]["linux-direct"]
                if fault == "flag":
                    v["direct_targets"][0]["sources"][0]["flags"] = ["-Xclang"]
                if fault == "tool":
                    v["tools"]["cc"] = "../clang"
                raw = wire(c) + (b"\n" if fault == "canonical" else b"")
                with self.assertRaises(Hold):
                    config_read(self.write(Path(td), "config.json", raw))

    def test_duplicate_keys(self):
        with self.assertRaisesRegex(Hold, "duplicate-key"):
            decode(b'{"a":1,"a":2}')

    def test_bad_path_forms(self):
        for p in (
            "../src/x.cpp",
            "src//x.cpp",
            "src/./x.cpp",
            "src/x.cpp/",
            "src/x:stream",
            "/src/x.cpp",
            "src\\x.cpp",
        ):
            with self.subTest(p=p), self.assertRaises(Hold):
                safe_name(p)

    def test_explicit_classification(self):
        c = config()
        self.assertEqual(classify("src/codec.cpp", c), ("native", "maintained"))
        self.assertEqual(classify("src/vendor/a.h", c), ("native", "vendor"))
        self.assertEqual(classify("src/model_test.cpp", c), ("native", "test"))
        self.assertEqual(classify("tools/test_fixture.py", c), ("python", "test"))
        self.assertEqual(classify("tools/tool.py", c), ("python", "maintained"))
        self.assertIsNone(classify("docs/file.md", c))
        with self.assertRaisesRegex(Hold, "unclassified-code"):
            classify("missing/lib.cpp", c)

    def test_direct_dep_closure_and_unknown(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            self.write(root, "src/codec.cpp", b"// fixture\n")
            self.write(root, "src/a.hpp", b"// fixture\n")
            dep = self.write(root, "x.d", b"test.o: src/codec.cpp \\\n src/a.hpp\n")
            inv = {"src/codec.cpp": {}, "src/a.hpp": {}}
            self.assertEqual(direct_closure(dep, root, inv), ["src/codec.cpp", "src/a.hpp"])
            with self.assertRaisesRegex(Hold, "direct-dep-role"):
                direct_closure(dep, root, {"src/codec.cpp": {}})

    def test_ninja_dep_roster(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            self.write(root, "a.cpp", b"// source\n")
            self.write(root, "a.hpp", b"// header\n")
            build = root / "build"
            build.mkdir()
            raw = (
                "thing.o: #deps 2, deps mtime 123 (VALID)\n    "
                + str(root / "a.cpp")
                + "\n    "
                + str(root / "a.hpp")
                + "\n"
            ).encode()
            inv = {"a.cpp": {"class": "maintained"}, "a.hpp": {"class": "maintained"}}
            self.assertEqual(dependency_closure(raw, build, root, inv, ["a.cpp"]), ["a.cpp", "a.hpp"])
            with self.assertRaisesRegex(Hold, "ninja-deps-header"):
                dependency_closure(raw.replace(b"VALID", b"STALE"), build, root, inv, ["a.cpp"])

    def test_junit_exact_and_scoped_skip(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            p = self.write(
                root,
                "result.xml",
                b'<testsuite><testcase name="one" status="run"/>'
                b'<testcase name="two" status="notrun"><skipped/></testcase></testsuite>',
            )
            self.assertEqual(junit_results(p, {"one": False, "two": True}), (["one"], ["two"]))
            with self.assertRaisesRegex(Hold, "junit-unexpected-skip"):
                junit_results(p, {"one": False, "two": False})
            with self.assertRaisesRegex(Hold, "junit-incomplete"):
                junit_results(p, {"one": False, "two": True, "three": False})

    def test_exclusive_no_overwrite(self):
        with tempfile.TemporaryDirectory() as td:
            p = Path(td) / "test"
            exclusive(p, b"only\n")
            with self.assertRaises(FileExistsError):
                exclusive(p, b"second\n")
            self.assertEqual(p.read_bytes(), b"only\n")

    def test_disabled_empty_direct_is_not_enabled(self):
        with tempfile.TemporaryDirectory() as td:
            c = copy.deepcopy(config())
            v = c["native_lanes"]["linux-direct"]
            v["enabled"] = False
            v["direct_targets"] = []
            p = self.write(Path(td), "config.json", wire(c))
            self.assertFalse(config_read(p)[0]["native_lanes"]["linux-direct"]["enabled"])
            v["enabled"] = True
            with self.assertRaises(Hold):
                config_read(self.write(Path(td), "bad.json", wire(c)))

    def test_exact_finite_diagnostics(self):
        for error, expected in (
            (Hold("stock-tool-missing"), "stock-tool-missing"),
            (Hold("git-crlf-shape"), "git-crlf-shape"),
            (Hold("DO_NOT_DISCLOSE invented path"), "hold-unclassified"),
            (Hold("secret-safe-looking"), "hold-unclassified"),
            (OSError("invented secret"), "stdlib-os"),
            (ValueError("invented secret"), "stdlib-value"),
            (subprocess.TimeoutExpired("invented command", 1), "stdlib-timeout"),
        ):
            self.assertEqual(diagnostic_reason(error), expected)

    def test_stock_semver_no_banner_output(self):
        self.assertEqual(observed_version(b"Ubuntu clang version 22.1.2\nOther text"), "22.1.2")
        self.assertEqual(observed_version(b"LLVM version 22.1.2\nLLVM version 22.1.2"), "22.1.2")
        self.assertIsNone(observed_version(b"clang version 22.1.2\nother version 22.1.1"))
        self.assertIsNone(observed_version(b"clang version 9999.1.2"))
        self.assertEqual(observed_version(b"1.13.2\n", ninja=True), "1.13.2")
        self.assertIsNone(observed_version(b"1.13.2 secret", ninja=True))

    def test_cached_git_attribute_exact_roster(self):
        names = ["src/one.cpp", "src/two.hpp"]
        raw = (
            b"src/one.cpp\x00text\x00auto\x00src/one.cpp\x00eol\x00crlf\x00"
            b"src/two.hpp\x00text\x00set\x00src/two.hpp\x00eol\x00lf\x00"
        )
        self.assertEqual(
            parse_attributes(raw, names),
            {"src/one.cpp": {"text": "auto", "eol": "crlf"}, "src/two.hpp": {"text": "set", "eol": "lf"}},
        )
        for bad in (
            raw[:-1],
            raw + raw,
            raw.replace(b"src/one.cpp", b"src/bad.cpp", 1),
            raw.replace(b"text", b"filter", 1),
            raw.replace(b"auto", b"foreign", 1),
            raw.replace(b"crlf", b"foreign", 1),
        ):
            with self.assertRaises(Hold):
                parse_attributes(bad, names)

    def test_explicit_crlf_native_and_physical_evidence(self):
        canonical = b"line 1\nline 2\n"
        physical = canonical.replace(b"\n", b"\r\n")
        attrs = {"text": "auto", "eol": "crlf"}
        for fmt in ("sha1", "sha256"):
            native = hashlib.new(fmt, b"blob 14\x00" + canonical, usedforsecurity=False).hexdigest()
            value, evidence = tracked_body(physical, native, fmt, attrs)
            self.assertEqual(value, canonical)
            self.assertEqual(
                evidence,
                {
                    "git_attributes": attrs,
                    "normalization": "explicit-crlf",
                    "native_bytes": len(canonical),
                    "native_sha256": hashlib.sha256(canonical).hexdigest(),
                },
            )
            self.assertEqual(tracked_body(canonical, native, fmt, attrs)[1]["normalization"], "raw")
            for body, attributes in (
                (physical, {"text": "unspecified", "eol": "crlf"}),
                (physical, {"text": "unset", "eol": "crlf"}),
                (physical, {"text": "auto", "eol": "lf"}),
                (b"line 1\r\nline 2\n", attrs),
                (b"line 1\r\nline 2\r", attrs),
                (b"line 1\r\nline 2\x00\r\n", attrs),
                (physical + b"changed", attrs),
            ):
                with self.assertRaises(Hold):
                    tracked_body(body, native, fmt, attributes)

    def test_export_diagnostic_closed_scalar_categories(self):
        raw = (
            b"warning: 7 functions have mismatched data\n"
            b"warning: /private/object: profile data may be out of date - object is newer\n"
            b"warning: /private/source: Source file doesn't exist, proceeded by ignoring it.\n"
            b"warning: /private Other warning\n"
            b"error: /private Other error\n"
            b"arbitrary /private body\n"
            b"warning: 4294967296 functions have mismatched data\n"
            b"warning: 2 functions have mismatched data"
        )
        result = export_diagnostic(raw, "coverage.raw")
        self.assertEqual(result["phase"], "measured")
        self.assertEqual(result["bytes"], len(raw))
        self.assertEqual(result["sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual((result["lines"], result["classified_lines"], result["unclassified_tail_lines"]), (8, 8, 0))
        self.assertEqual(result["first_category"], "mismatched-functions")
        self.assertEqual(result["mismatched_functions_in_classified_rows"], 9)
        self.assertEqual(
            result["categories"],
            {
                "mismatched-functions": 2,
                "profile-stale": 1,
                "source-missing": 1,
                "other-warning": 2,
                "other-error": 1,
                "unclassified": 1,
            },
        )
        self.assertNotIn(b"/private", wire(result))
        empty = export_diagnostic(b"", "empty")
        self.assertEqual((empty["phase"], empty["lines"], empty["first_category"]), ("empty", 0, None))
        overflow = export_diagnostic(b"warning: unknown\n" * 300, "empty")
        self.assertEqual(
            (overflow["lines"], overflow["classified_lines"], overflow["unclassified_tail_lines"]), (300, 256, 44)
        )
        self.assertEqual(overflow["categories"]["other-warning"], 256)

    def test_child_diagnostic_finite_categories_no_body(self):
        raw = (
            b"CMake Error at /private/file:1\n"
            b"ninja: build stopped: subcommand failed.\n"
            b"/private/header: fatal error: missing file not found\n"
            b"/private/file: fatal error: generic\n"
            b"/private/link: undefined reference\n"
            b"/private/file: error: generic\n"
            b"Some tests failed\n"
            b"arbitrary /private body\n"
        )
        result = child_diagnostic(raw)
        self.assertEqual(result["lines"], 8)
        self.assertEqual(result["sha256"], hashlib.sha256(raw).hexdigest())
        self.assertEqual(result["first_category"], "cmake-error")
        self.assertEqual(set(result["categories"].values()), {1})
        self.assertNotIn(b"/private", wire(result))
        overflow = child_diagnostic(b"unknown\n" * 300)
        self.assertEqual(
            (overflow["lines"], overflow["classified_lines"], overflow["unclassified_tail_lines"]), (300, 256, 44)
        )


if __name__ == "__main__":
    unittest.main()
