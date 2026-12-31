"""Pure invented controls for the shared coverage producer (no tools or compiler launched)."""

import copy
import errno
import hashlib
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from flitz_coverage_produce import (
    Hold,
    child_diagnostic,
    classify,
    cmake_version,
    config_read,
    coverage_source_lists,
    ctest_catalog,
    decode,
    dependency_closure,
    diagnostic_reason,
    direct_closure,
    exclusive,
    export_diagnostic,
    graph,
    junit_results,
    ninja_default_inputs,
    observed_version,
    os_diagnostic,
    parse_attributes,
    safe_name,
    source_inventory,
    tracked_body,
    tracked_compiler_diagnostic,
    tracked_config,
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

    def test_native_lane_cap_and_one_enabled_direct_binary(self):
        c = config()
        opt = c["native_lanes"]["linux-direct"]
        c["native_lanes"] = {f"lane-{i:02}": copy.deepcopy(opt) for i in range(64)}
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        c["native_lanes"]["lane-64"] = copy.deepcopy(opt)
        with self.assertRaisesRegex(Hold, "native-lanes"):
            config_read(Path("invented"), wire(c))
        c = config()
        opt = c["native_lanes"]["linux-direct"]
        opt["direct_targets"].append(dict(opt["direct_targets"][0], name="second"))
        with self.assertRaisesRegex(Hold, "direct-enabled-single-target"):
            config_read(Path("invented"), wire(c))
        self.assertEqual(diagnostic_reason(Hold("direct-enabled-single-target")), "direct-enabled-single-target")
        opt["enabled"] = False
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        # Existing CMake compatibility lane remains a separate explicit scope.
        opt["kind"] = "cmake"
        opt["direct_targets"] = []
        opt["enabled"] = True
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)

    def test_enabled_flag_width_and_alias_roster(self):
        c = config()
        opt = c["native_lanes"]["linux-direct"]
        c["native_lanes"] = {"a" * 35: copy.deepcopy(opt), "scope-line-only": copy.deepcopy(opt)}
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        c["native_lanes"]["scope"] = copy.deepcopy(opt)
        with self.assertRaisesRegex(Hold, "coverage-flag-roster"):
            config_read(Path("invented"), wire(c))
        c["native_lanes"]["scope"]["enabled"] = False
        self.assertEqual(config_read(Path("invented"), wire(c))[0], c)
        c["native_lanes"]["b" * 36] = copy.deepcopy(opt)
        with self.assertRaisesRegex(Hold, "coverage-flag-roster"):
            config_read(Path("invented"), wire(c))
        self.assertEqual(diagnostic_reason(Hold("coverage-flag-roster")), "coverage-flag-roster")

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

    def test_ninja_default_transitive_input_wire(self):
        with tempfile.TemporaryDirectory() as td:
            build = Path(td).resolve() / "b"
            raw = b"../src/a.cpp\x00CMakeFiles/one.dir/a.cpp.o\x00one\x00"
            paths, evidence = ninja_default_inputs(raw, build)
            self.assertEqual(paths, {"CMakeFiles/one.dir/a.cpp.o", "one"})
            self.assertEqual(evidence, {"input_count": 3, "input_sha256": hashlib.sha256(raw).hexdigest()})
            for bad in (raw[:-1], b"one\x00one\x00", b"one\x00a\x00", b"x\ny\x00"):
                with self.assertRaisesRegex(Hold, "default-input-wire"):
                    ninja_default_inputs(bad, build)
            alias = str(build / "one").encode() + b"\x00one\x00"
            with self.assertRaisesRegex(Hold, "default-input-alias"):
                ninja_default_inputs(alias, build)

    def test_ctest_exact_build_references(self):
        with tempfile.TemporaryDirectory() as td:
            build = Path(td).resolve() / "b"
            entry = {
                "kind": "ctestInfo",
                "version": {"major": 1},
                "tests": [
                    {"name": "a", "command": ["one", str(build / "two"), "../outside"], "properties": []},
                    {
                        "name": "b",
                        "command": ["./third"],
                        "properties": [{"name": "WORKING_DIRECTORY", "value": "sub"}],
                    },
                ],
            }
            roster, refs = ctest_catalog(entry, build, [])
            self.assertEqual(roster, {"a": False, "b": False})
            self.assertEqual(refs, {"one", "two", "sub/third"})
            entry["tests"][1]["properties"][0]["value"] = "bad\npath"
            with self.assertRaisesRegex(Hold, "ctest-command-directory"):
                ctest_catalog(entry, build, [])

    def test_cmake_default_artifact_and_configured_exclusion(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            build = root / "build"
            reply = build / ".cmake/api/v1/reply"
            inv = {}
            rows = []
            for target, source in (("one", "one.cpp"), ("excluded", "excluded.cpp"), ("object", "object.cpp")):
                self.write(root, source, b"// invented\n")
                inv[source] = {"class": "maintained"}
                record = {
                    "name": target,
                    "type": "OBJECT_LIBRARY" if target == "object" else "EXECUTABLE",
                    "sources": [
                        {"path": source, "compileGroupIndex": 0},
                        {"path": str(build / ("unbuilt-" + target + ".cpp")), "compileGroupIndex": 0},
                    ],
                    "compileGroups": [
                        {
                            "language": "CXX",
                            "compileCommandFragments": [{"fragment": "-fprofile-instr-generate -fcoverage-mapping"}],
                        }
                    ],
                }
                if target != "object":
                    record["artifacts"] = [{"path": target}]
                name = target + ".json"
                self.write(reply, name, wire(record))
                rows.append({"jsonFile": name})
            self.write(reply, "index-one.json", wire({"reply": {"codemodel-v2": {"jsonFile": "model.json"}}}))
            self.write(
                reply,
                "model.json",
                wire(
                    {
                        "paths": {"source": str(root), "build": str(build)},
                        "configurations": [{"name": "Release", "targets": rows}],
                    }
                ),
            )
            self.write(build, "one", b"owned-invented-binary")
            compiled, objects, targets = graph(build, inv, root, {"one"}, {"one"})
            self.assertEqual(compiled, ["one.cpp"])
            self.assertEqual(set(objects), {"one"})
            self.assertEqual(
                {tuple(row["source_roles"]): row["status"] for row in targets},
                {
                    ("one.cpp",): "default-built",
                    ("excluded.cpp",): "configured-not-default",
                    ("object.cpp",): "object-library-deps-only",
                },
            )
            with self.assertRaisesRegex(Hold, "nondefault-registered-target"):
                graph(build, inv, root, {"one"}, {"one", "excluded"})
            with self.assertRaisesRegex(Hold, "default-artifact-missing"):
                graph(build, inv, root, {"one", "excluded"}, {"one"})
            self.write(build, "excluded", b"unexpected artifact")
            with self.assertRaisesRegex(Hold, "nondefault-artifact-present"):
                graph(build, inv, root, {"one"}, {"one"})

    def test_ninja_dependency_must_be_default_built(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            self.write(root, "a.cpp", b"// source\n")
            build = root / "build"
            self.write(build, "thing.o", b"owned-invented-object")
            raw = b"thing.o: #deps 1, deps mtime 123 (VALID)\n    ../a.cpp\n"
            inv = {"a.cpp": {"class": "maintained"}}
            self.assertEqual(dependency_closure(raw, build, root, inv, [], {"thing.o"}), ["a.cpp"])
            with self.assertRaisesRegex(Hold, "ninja-deps-nondefault"):
                dependency_closure(raw, build, root, inv, [], {"unknown.o"})

    def test_os_phase_typed_diagnostic_never_contains_path(self):
        error = FileNotFoundError(errno.ENOENT, "private text", "/private/path")
        self.assertEqual(os_diagnostic(error, "cmake-graph"), {"phase": "cmake-graph", "errno": "ENOENT"})
        self.assertEqual(os_diagnostic(OSError(8675309, "secret"), "junit"), {"phase": "junit", "errno": "OTHER"})
        with self.assertRaisesRegex(Hold, "response-argument"):
            os_diagnostic(error, "private-unknown")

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

    def test_current_native_sha1_inventory_and_refusals(self):
        root = Path("invented")
        name = "src/codec.cpp"
        body = b"int x;\n"
        head = "1" * 40
        self.assertEqual(len(body), 7)
        self.assertEqual(
            hashlib.sha256(body).hexdigest(), "7c725f30854a46033dd94f728ac6b08caf10845993cd3ed48e40079cdb0a76a6"
        )
        native = "6d1a0d47b7f73eacb962f3711df06b21ed11f7ca"
        attrs = {name: {"text": "auto", "eol": "lf"}}
        role = f"100644 {native} 0\t{name}\x00".encode("ascii")
        module = "flitz_coverage_produce."
        for repo in ("FlitzZip", "FlitzFS", "FlitzRAM"):
            cfg = config()
            cfg["repo"] = repo
            with (
                self.subTest(repo=repo),
                mock.patch(module + "tool", return_value="git"),
                mock.patch(module + "command_capture", side_effect=[b"sha1\n", head.encode() + b"\n", role]) as capture,
                mock.patch(module + "git_attributes", return_value=attrs) as git_attrs,
                mock.patch(module + "inside", return_value=root / name),
                mock.patch(module + "immutable_file", return_value=body) as opened,
            ):
                exact, inventory = source_inventory(root, cfg, {"GITHUB_SHA": head})
                self.assertEqual(exact, head)
                self.assertEqual(set(inventory), {name})
                self.assertEqual(inventory[name]["git"], native)
                self.assertEqual(inventory[name]["sha256"], hashlib.sha256(body).hexdigest())
                self.assertEqual(inventory[name]["native_sha256"], hashlib.sha256(body).hexdigest())
                self.assertEqual(inventory[name]["normalization"], "raw")
                self.assertEqual(capture.call_count, 3)
                git_attrs.assert_called_once()
                opened.assert_called_once()
            for responses, requested, reason, calls in (
                ([b"sha256\n"], "1" * 64, "git-format", 1),
                ([b"unknown\n"], head, "git-format", 1),
                ([b"sha1\n", b"1" * 64 + b"\n"], "1" * 64, "commit-bind", 2),
                ([b"sha1\n", head.encode() + b"\n"], "2" * 40, "commit-bind", 2),
                (
                    [b"sha1\n", head.encode() + b"\n", role.replace(native.encode(), b"2" * 64)],
                    head,
                    "git-index-stage",
                    3,
                ),
            ):
                with (
                    self.subTest(repo=repo, reason=reason, calls=calls),
                    mock.patch(module + "tool", return_value="git"),
                    mock.patch(module + "command_capture", side_effect=responses) as capture,
                    mock.patch(module + "git_attributes") as git_attrs,
                    mock.patch(module + "immutable_file") as opened,
                ):
                    with self.assertRaisesRegex(Hold, reason):
                        source_inventory(root, cfg, {"GITHUB_SHA": requested})
                    self.assertEqual(capture.call_count, calls)
                    git_attrs.assert_not_called()
                    opened.assert_not_called()

    def test_current_native_sha1_config_before_body(self):
        root = Path("invented")
        name = "tools/ci/flitz_coverage_config.json"
        body = wire(config())
        self.assertEqual(len(body), 1026)
        self.assertEqual(
            hashlib.sha256(body).hexdigest(), "a74d3fa138bcb8064afbe98addfb5a7a8d7555207adf90c1be57d8d40798c04c"
        )
        native = "c36622e1729a49555ff649c771e76f79d7d51955"
        role = f"100644 {native} 0\t{name}\x00".encode("ascii")
        attrs = {name: {"text": "auto", "eol": "lf"}}
        module = "flitz_coverage_produce."
        with (
            mock.patch(module + "tool", return_value="git"),
            mock.patch(module + "command_capture", side_effect=[b"sha1\n", role]),
            mock.patch(module + "git_attributes", return_value=attrs),
            mock.patch(module + "inside", return_value=root / name),
            mock.patch(module + "immutable_file", return_value=body),
        ):
            self.assertEqual(tracked_config(root, name, {}), body)
        for responses, reason, calls in (
            ([b"sha256\n"], "git-format", 1),
            ([b"sha1\n", role.replace(native.encode(), b"2" * 64)], "config-git-role", 2),
        ):
            with (
                self.subTest(reason=reason),
                mock.patch(module + "tool", return_value="git"),
                mock.patch(module + "command_capture", side_effect=responses) as capture,
                mock.patch(module + "git_attributes") as git_attrs,
                mock.patch(module + "immutable_file") as opened,
            ):
                with self.assertRaisesRegex(Hold, reason):
                    tracked_config(root, name, {})
                self.assertEqual(capture.call_count, calls)
                git_attrs.assert_not_called()
                opened.assert_not_called()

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

    def test_tracked_compiler_diagnostic_public_locations_only(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            source = b"int public_name;\nint next_name;\n"
            role = "src/owned.cpp"
            (root / "src").mkdir()
            (root / role).write_bytes(source)
            inventory = {
                role: {
                    "class": "maintained",
                    "language": "native",
                    "lines": 2,
                    "bytes": len(source),
                    "sha256": hashlib.sha256(source).hexdigest(),
                }
            }
            prefix = root.as_posix().encode("ascii") + b"/"
            raw = (
                prefix + b"src/owned.cpp:1:5: error: use of undeclared identifier 'public_name'\n"
                b"src/owned.cpp:2:1: error: no matching function for call to 'external_secret'\n"
                b"./src/owned.cpp:1:1: error: implicit conversion changes signedness [-Werror,-Wsign-conversion]\n"
                b"/private/not-tracked.cpp:1:1: error: external_secret\n"
                b"src/../src/owned.cpp:1:1: error: external_secret\n"
                b"src/owned.cpp:3:1: error: external_secret\n"
                b"src/owned.cpp:1:9000: error: external_secret\n"
                b"src/owned.cpp:1:2: error: arbitrary private /tmp/external_secret\n"
                b"src/owned.cpp:1:2: note: external_secret\n"
            )
            result = tracked_compiler_diagnostic(raw, root, inventory)
            self.assertEqual(
                (result["potential_error_rows"], result["unbound_rows"], result["omitted_rows"]), (8, 4, 0)
            )
            rows = result["locations"]
            self.assertEqual([row["path"] for row in rows], [role] * 4)
            self.assertEqual(
                [row["category"] for row in rows],
                ["undeclared-identifier", "no-matching-call", "implicit-conversion", "other-compiler-error"],
            )
            self.assertEqual(rows[0]["public_source_symbol"], "public_name")
            self.assertIsNone(rows[1]["public_source_symbol"])
            self.assertEqual(rows[2]["warning_option"], "-Werror,-Wsign-conversion")
            self.assertNotIn(b"external_secret", wire(result))
            self.assertNotIn(prefix, wire(result))
            self.assertNotIn(b"/private", wire(result))
            self.assertNotIn(b"/tmp", wire(result))
            bounded = tracked_compiler_diagnostic(
                b"src/owned.cpp:1:1: error: expected expression\n" * 20, root, inventory
            )
            self.assertEqual((len(bounded["locations"]), bounded["omitted_rows"]), (16, 4))
            (root / role).write_bytes(source + b"x")
            changed = tracked_compiler_diagnostic(raw, root, inventory)
            self.assertEqual(changed["locations"], [])
            self.assertEqual(changed["unbound_rows"], 8)

    def test_tracked_compiler_warning_options_and_unread_roles_stay_closed(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            source = b"int public_name;\n"
            role = "owned.cpp"
            (root / role).write_bytes(source)
            inventory = {
                role: {
                    "class": "maintained",
                    "language": "native",
                    "lines": 1,
                    "bytes": len(source),
                    "sha256": hashlib.sha256(source).hexdigest(),
                },
                "vendor.cpp": {"class": "vendor", "language": "native", "lines": None},
                "generated.cpp": {"class": "generated", "language": "native", "lines": None},
                "invalid.cpp": {"class": "test", "language": "native", "lines": None},
            }
            unknown = b"implicit conversion [-Wprivate-secret]"
            raw = (
                b"owned.cpp:1:1: error: " + unknown + b"\n"
                b"owned.cpp:1:1: error: implicit conversion [-Werror,-Wsign-conversion]\n"
                b"vendor.cpp:1:1: error: external body\n"
                b"generated.cpp:1:1: error: external body\n"
                b"invalid.cpp:1:1: error: external body\n"
            )
            result = tracked_compiler_diagnostic(raw, root, inventory)
            self.assertEqual((result["potential_error_rows"], result["unbound_rows"]), (5, 3))
            self.assertEqual(len(result["locations"]), 2)
            self.assertIsNone(result["locations"][0]["warning_option"])
            self.assertEqual(result["locations"][0]["message_sha256"], hashlib.sha256(unknown).hexdigest())
            self.assertEqual(result["locations"][1]["warning_option"], "-Werror,-Wsign-conversion")
            self.assertNotIn(b"private-secret", wire(result))
            self.assertNotIn(b"external body", wire(result))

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
