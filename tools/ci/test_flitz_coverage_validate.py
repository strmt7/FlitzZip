"""Independent neutral input grammar/merging and file-owner controls."""

import argparse
import hashlib
import json
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import flitz_coverage_validate as cv

A = b"a\nb\nc\nd\n"
B = b"b\n"
C = b"c\n"
OBJECT = b"INVENTED-NOT-AN-EXECUTABLE\n"
PROFILE = b"INVENTED-NOT-A-COMPILER-PROFILE\n"
TOOLS = {"cc": {"version": "neutral", "binary": {"bytes": 1, "sha256": "3" * 64}}}


def SHA(b):
    return hashlib.sha256(b).hexdigest()


def fixture(compiler="clang"):
    rows = [("src/a.cpp", A), ("src/b.hpp", B), ("src/c.cpp", C)]
    return {
        "schema": "flitz-native-coverage-scope-v1",
        "repo": "FlitzZip",
        "head": "1" * 40,
        "lane": "neutral",
        "run": {"id": "local-neutral", "attempt": 1, "job": "controls"},
        "compiler": {
            "id": compiler,
            "version": "neutral",
            "flags_sha256": "2" * 64,
            "toolchain_sha256": SHA(cv.canonical(TOOLS)),
        },
        "source_files": [
            {"path": p, "bytes": len(b), "sha256": SHA(b), "lines": b.count(b"\n"), "class": "maintained"}
            for p, b in rows
        ],
        "compiled_sources": ["src/a.cpp", "src/b.hpp"],
        "uncompiled_sources": ["src/c.cpp"],
        "objects": [{"path": "test.o", "bytes": len(OBJECT), "sha256": SHA(OBJECT)}],
        "profile_inputs": [{"path": "fresh.profile", "bytes": len(PROFILE), "sha256": SHA(PROFILE)}],
        "registered_tests": ["contract", "expected_skip"],
        "passed_tests": ["contract"],
        "skipped_tests": ["expected_skip"],
    }


def producer_fixture(scope, empty, observed):
    return {
        "schema": cv.PRODUCER_SCHEMA,
        "state": "CAPTURE_COMPLETE",
        "repo": scope["repo"],
        "head": scope["head"],
        "lane": scope["lane"],
        "config_sha256": "4" * 64,
        "tools": TOOLS,
        "profile_count": 1,
        "profile_bytes": len(PROFILE),
        "profdata": {k: scope["profile_inputs"][0][k] for k in ("bytes", "sha256")},
        "scope_sha256": SHA(cv.canonical(scope)),
        "empty": {"bytes": len(empty), "sha256": SHA(empty)},
        "observed": {"bytes": len(observed), "sha256": SHA(observed)},
        "tests": {key: len(scope[key + "_tests"]) for key in ("registered", "passed", "skipped")},
        "actual_mount": False,
        "physical_gpu": False,
        "upload": False,
    }


def validated(scope, empty, observed):
    return cv.validate_reports(scope, empty, observed, cv.canonical(producer_fixture(scope, empty, observed)))


def record(l1=0, l2=0, b1=None, b2=None, call=0, path="src/a.cpp"):
    def b(value):
        return "-" if value is None else str(value)

    return (
        f"SF:{path}\nFN:1,private/source.cpp:example\nFNDA:{call},private/source.cpp:example\n"
        f"FNF:1\nFNH:{int(call > 0)}\nDA:1,{l1}\nDA:2,{l2}\n"
        f"BRDA:2,0,0,{b(b1)}\nBRDA:2,0,1,{b(b2)}\nBRF:2\n"
        f"BRH:{int((b1 or 0) > 0) + int((b2 or 0) > 0)}\n"
        f"LF:2\nLH:{int(l1 > 0) + int(l2 > 0)}\nend_of_record\n"
    ).encode()


BASE = record()
FIRST = record(3, 0, 3, 0, 3)
SECOND = record(1, 5, 0, 5, 1)
MERGED = b"SF:src/a.cpp\nDA:1,3\nDA:2,5\nLF:2\nLH:2\nend_of_record\n"


class ScopeTests(unittest.TestCase):
    def test_exact_canonical(self):
        data = fixture()
        self.assertEqual(cv.parse_scope(cv.canonical(data)), data)
        for repo, width in (("FlitzFS", 40), ("FlitzRAM", 64)):
            data = fixture()
            data.update(repo=repo, head="1" * width)
            self.assertEqual(cv.parse_scope(cv.canonical(data)), data)

    def test_invalid_scope_controls(self):
        mutations = (
            ("unknown-key", lambda x: x.update(extra=True)),
            ("empty-passed", lambda x: x.update(passed_tests=[])),
            ("overlap-tests", lambda x: x.update(passed_tests=["contract", "expected_skip"])),
            ("bad-head", lambda x: x.update(head="x" * 40)),
            ("zip-head-width", lambda x: x.update(head="1" * 64)),
            ("fs-head-width", lambda x: x.update(repo="FlitzFS", head="1" * 64)),
            ("ram-head-width", lambda x: x.update(repo="FlitzRAM", head="1" * 40)),
            ("bool-extent", lambda x: x["source_files"][0].update(bytes=True)),
            ("bad-digest", lambda x: x["source_files"][0].update(sha256="0" * 63)),
            ("uncompiled-missing", lambda x: x.update(uncompiled_sources=[])),
            ("compiled-overlap", lambda x: x.update(compiled_sources=["src/a.cpp", "src/b.hpp", "src/c.cpp"])),
            ("source-case-alias", lambda x: x["source_files"].insert(0, dict(x["source_files"][0], path="src/A.cpp"))),
            ("role-class", lambda x: x["source_files"][0].update({"class": "vendor"})),
            ("unknown-compiler", lambda x: x["compiler"].update(id="unsupported")),
            ("run-attempt", lambda x: x["run"].update(attempt=0)),
            ("source-cap", lambda x: x["source_files"][0].update(bytes=cv.SOURCE_CAP + 1)),
            ("empty-object", lambda x: x["objects"][0].update(bytes=0)),
            ("empty-profile-list", lambda x: x.update(profile_inputs=[])),
            ("profile-alias", lambda x: x["profile_inputs"][0].update(path="TEST.O")),
            (
                "llvm-two-profiles",
                lambda x: x["profile_inputs"].append(dict(x["profile_inputs"][0], path="second.profile")),
            ),
            ("profile-nohash", lambda x: x["profile_inputs"][0].update(sha256="x" * 64)),
            ("reserved-file", lambda x: x["objects"][0].update(path="NUL.o")),
            ("path-traversal", lambda x: x["objects"][0].update(path="../test.o")),
            ("duplicate-source", lambda x: x["source_files"].insert(0, dict(x["source_files"][0]))),
            ("unsorted-tests", lambda x: x.update(registered_tests=["expected_skip", "contract"])),
        )
        for name, mutate in mutations:
            with self.subTest(name=name):
                value = fixture()
                mutate(value)
                with self.assertRaises(cv.Refusal):
                    cv.parse_scope(cv.canonical(value))
        raw = cv.canonical(fixture())
        for bad in (
            raw[:-1],
            raw.replace(b'"schema":', b'"schema":"duplicate","schema":', 1),
            raw.replace(b'"bytes":8', b'"bytes":NaN', 1),
            raw.replace(b"{", b"{ ", 1),
        ):
            with self.assertRaises(cv.Refusal):
                cv.parse_scope(bad)


class ReportTests(unittest.TestCase):
    def test_exact_max_union_and_unmapped(self):
        wire, receipt = validated(fixture(), BASE + BASE, FIRST + SECOND)
        self.assertEqual(wire, MERGED)
        result = json.loads(receipt)
        self.assertEqual(result["empty_records"], 2)
        self.assertEqual(result["measured_records"], 2)
        self.assertEqual(
            result["totals"],
            dict(lines=2, lines_hit=2, branches=None, branches_hit=None, function_rows=1, function_rows_hit=1),
        )
        self.assertEqual(result["compiled_without_mapping"], ["src/b.hpp"])
        self.assertEqual(result["uncompiled_sources"], ["src/c.cpp"])
        self.assertEqual(result["report_sha256"], SHA(MERGED))
        self.assertEqual(result["coverage_mode"], "line-only-unique-da")
        self.assertFalse(result["branches_uploaded"])
        self.assertEqual(result["summary_discrepancy_paths"], [])
        self.assertEqual(result["mapped_without_uploaded_lines"], [])
        evidence = result["native_and_detail_files"][0]
        self.assertEqual(evidence["path"], "src/a.cpp")
        self.assertEqual(evidence["measured_unique"], {"LF": 2, "LH": 2, "BRF": 2, "BRH": 2})
        self.assertEqual([row["native"]["BRH"] for row in evidence["measured_records"]], [1, 1])
        self.assertEqual(result["profile_inputs"], fixture()["profile_inputs"])
        self.assertEqual(result["profile_inputs_sha256"], SHA(cv.canonical(fixture()["profile_inputs"])))
        self.assertNotIn(b"private/source.cpp", wire)
        self.assertNotIn(b"private/source.cpp", receipt)
        self.assertFalse(result["freshness_verified_here"])
        self.assertFalse(result["upload_performed"])

    def test_explicit_compiled_without_line_branch_mapping(self):
        empty_record = b"SF:src/b.hpp\nFNF:0\nFNH:0\nBRF:0\nBRH:0\nLF:0\nLH:0\nend_of_record\n"
        wire, receipt = validated(fixture(), BASE + empty_record, FIRST + SECOND + empty_record)
        self.assertEqual(wire, MERGED)
        result = json.loads(receipt)
        self.assertEqual(result["compiled_without_mapping"], ["src/b.hpp"])
        self.assertEqual([row["path"] for row in result["files"]], ["src/a.cpp"])
        self.assertEqual(result["uncompiled_sources"], ["src/c.cpp"])
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE + empty_record, FIRST + SECOND)
        uncompiled = empty_record.replace(b"src/b.hpp", b"src/c.cpp")
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE + uncompiled, FIRST + SECOND + uncompiled)
        different = empty_record.replace(b"LF:0\nLH:0", b"DA:1,1\nLF:1\nLH:1")
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE + empty_record, FIRST + SECOND + different)

    def test_reorder_same_result_and_profile_scoped(self):
        scope = fixture()
        first, first_receipt = validated(scope, BASE, FIRST + SECOND)
        second, second_receipt = validated(scope, BASE, SECOND + FIRST)
        self.assertEqual(first, second)
        a, b = json.loads(first_receipt), json.loads(second_receipt)
        self.assertEqual(a["profile_sha256"], b["profile_sha256"])
        self.assertNotEqual(a["measured_sha256"], b["measured_sha256"])
        scope["compiler"]["flags_sha256"] = "4" * 64
        _, another = validated(scope, BASE, FIRST + SECOND)
        self.assertNotEqual(a["profile_sha256"], json.loads(another)["profile_sha256"])
        scope = fixture()
        scope["profile_inputs"][0]["sha256"] = "5" * 64
        _, another = validated(scope, BASE, FIRST + SECOND)
        altered = json.loads(another)
        self.assertEqual(a["profile_sha256"], altered["profile_sha256"])
        self.assertNotEqual(a["profile_inputs_sha256"], altered["profile_inputs_sha256"])

    def test_gcc_normalized_zero_numeric(self):
        gcc_base = record(b1=0, b2=0)
        output, receipt = validated(fixture("gcc"), gcc_base, FIRST)
        self.assertIn(b"BRDA:2,0,1,0\n", output)
        self.assertEqual(json.loads(receipt)["totals"]["branches_hit"], 1)

    def test_absent_function_rows_gcc(self):
        def no_functions(row):
            return b"\n".join(line for line in row.split(b"\n") if not line.startswith(b"FN"))

        wire, receipt = validated(fixture("gcc"), no_functions(BASE), no_functions(FIRST))
        self.assertIn(b"LF:2\nLH:1\n", wire)
        self.assertEqual(json.loads(receipt)["totals"]["function_rows"], 0)

    def test_report_refusals(self):
        bad = {
            "empty": b"",
            "no-lf": FIRST[:-1],
            "crlf": FIRST.replace(b"\n", b"\r\n"),
            "absolute": FIRST.replace(b"SF:src/a.cpp", b"SF:/src/a.cpp"),
            "backslash": FIRST.replace(b"SF:src/a.cpp", b"SF:src\\a.cpp"),
            "parent": FIRST.replace(b"SF:src/a.cpp", b"SF:src/../a.cpp"),
            "uncompiled": FIRST.replace(b"SF:src/a.cpp", b"SF:src/c.cpp"),
            "untracked": FIRST.replace(b"SF:src/a.cpp", b"SF:vendor/a.cpp"),
            "outside": b"LF:2\n" + FIRST,
            "unknown": FIRST.replace(b"LF:2", b"XX:2"),
            "duplicate-line": FIRST.replace(b"DA:1,3\n", b"DA:1,3\nDA:1,3\n"),
            "duplicate-branch": FIRST.replace(b"BRDA:2,0,0,3\n", b"BRDA:2,0,0,3\nBRDA:2,0,0,3\n"),
            "duplicate-fn": FIRST.replace(
                b"FN:1,private/source.cpp:example\n",
                b"FN:1,private/source.cpp:example\nFN:1,private/source.cpp:example\n",
            ),
            "duplicate-summary": FIRST.replace(b"LF:2\n", b"LF:2\nLF:2\n"),
            "wrong-line-total": FIRST.replace(b"LF:2", b"LF:3"),
            "wrong-branch-hit": FIRST.replace(b"BRH:1", b"BRH:3"),
            "wrong-line-hit": FIRST.replace(b"LH:1", b"LH:3"),
            "wrong-function-hit": FIRST.replace(b"FNH:1", b"FNH:2"),
            "out-of-bounds": FIRST.replace(b"DA:2,0", b"DA:5,0"),
            "zero-line": FIRST.replace(b"DA:1,3", b"DA:0,3"),
            "leading-zero": FIRST.replace(b"DA:1,3", b"DA:1,03"),
            "negative": FIRST.replace(b"DA:1,3", b"DA:1,-1"),
            "uint-overflow": FIRST.replace(b"DA:1,3", b"DA:1,18446744073709551616"),
            "pair-hole": FIRST.replace(b"BRDA:2,0,1,0", b"BRDA:2,1,1,0"),
            "branch-id": FIRST.replace(b"BRDA:2,0,1,0", b"BRDA:2,0,2,0"),
            "partial-pair": FIRST.replace(b"BRDA:2,0,1,0", b"BRDA:2,0,1,-"),
            "function-name": FIRST.replace(b"FNDA:3,private/source.cpp:example", b"FNDA:3,other"),
            "trailing": FIRST + b"extra\n",
            "missing-end": FIRST.replace(b"end_of_record\n", b""),
            "nested": FIRST.replace(b"LF:2\n", b"SF:src/b.hpp\nLF:2\n"),
            "control": FIRST.replace(b"LF:2", b"LF:\x002"),
            "utf8": FIRST.replace(b"LF:2", b"LF:\xff"),
            "no-count-lines": BASE,
            "different-profile": FIRST.replace(b"DA:2,0", b"DA:3,0"),
            "duplicate-geometry": FIRST + SECOND.replace(b"DA:2,5", b"DA:3,5"),
            "missing-branch-summary": FIRST.replace(b"BRF:2\n", b""),
        }
        for name, raw in bad.items():
            with self.subTest(name=name), self.assertRaises(cv.Refusal):
                validated(fixture(), BASE, raw)
        for empty in (
            FIRST,
            BASE + FIRST,
            BASE.replace(b"FNDA:0", b"FNDA:1"),
            BASE.replace(b"LH:0", b"LH:1"),
            BASE.replace(b"BRH:0", b"BRH:1"),
        ):
            with self.assertRaises(cv.Refusal):
                validated(fixture(), empty, FIRST)

    def test_folded_outcome_stable_whole_lane_line_only(self):
        empty = BASE.replace(b"BRF:2", b"BRF:1")
        measured = FIRST.replace(b"BRF:2", b"BRF:1").replace(b"BRH:1", b"BRH:0")
        other_empty = b"SF:src/b.hpp\nDA:1,0\nBRF:0\nBRH:0\nLF:1\nLH:0\nend_of_record\n"
        other_measured = other_empty.replace(b"DA:1,0", b"DA:1,7").replace(b"LH:0", b"LH:1")
        wire, receipt = validated(fixture(), empty + other_empty, measured + other_measured)
        normal, normal_receipt = validated(fixture(), BASE + other_empty, FIRST + other_measured)
        self.assertEqual(wire, normal)
        self.assertEqual(
            wire,
            b"SF:src/a.cpp\nDA:1,3\nDA:2,0\nLF:2\nLH:1\nend_of_record\n"
            b"SF:src/b.hpp\nDA:1,7\nLF:1\nLH:1\nend_of_record\n",
        )
        result = json.loads(receipt)
        self.assertEqual(result["coverage_mode"], "line-only-unique-da")
        self.assertEqual(json.loads(normal_receipt)["coverage_mode"], result["coverage_mode"])
        self.assertFalse(result["branches_uploaded"])
        self.assertEqual(result["summary_discrepancy_paths"], ["src/a.cpp"])
        self.assertEqual(result["compiled_without_mapping"], [])
        self.assertEqual(result["mapped_without_uploaded_lines"], [])
        self.assertIsNone(result["totals"]["branches"])
        self.assertIsNone(result["totals"]["branches_hit"])
        self.assertTrue(all(row["branches"] is None and row["branches_hit"] is None for row in result["files"]))
        a, b = result["native_and_detail_files"]
        self.assertEqual(a["measured_records"][0]["native"], {"LF": 2, "LH": 1, "BRF": 1, "BRH": 0})
        self.assertEqual(a["measured_unique"], {"LF": 2, "LH": 1, "BRF": 2, "BRH": 1})
        self.assertTrue(a["summary_discrepancy"])
        self.assertFalse(b["summary_discrepancy"])
        with self.assertRaises(cv.Refusal):
            validated(fixture("gcc"), empty, measured)

    def test_instantiation_summary_and_explicit_branch_only_file(self):
        empty = BASE.replace(b"LF:2", b"LF:3")
        measured = FIRST.replace(b"LF:2", b"LF:3").replace(b"LH:1", b"LH:2")
        branch_only = b"SF:src/b.hpp\nBRDA:1,0,0,-\nBRDA:1,0,1,-\nBRF:2\nBRH:0\nLF:0\nLH:0\nend_of_record\n"
        wire, receipt = validated(fixture(), empty + branch_only, measured + branch_only)
        self.assertEqual(wire, b"SF:src/a.cpp\nDA:1,3\nDA:2,0\nLF:2\nLH:1\nend_of_record\n")
        result = json.loads(receipt)
        self.assertEqual(result["mapped_without_uploaded_lines"], ["src/b.hpp"])
        self.assertEqual(result["compiled_without_mapping"], [])
        self.assertEqual(result["summary_discrepancy_paths"], ["src/a.cpp"])
        a, b = result["native_and_detail_files"]
        self.assertEqual(a["measured_records"][0]["native"]["LF"], 3)
        self.assertEqual(a["measured_unique"]["LF"], 2)
        self.assertEqual(a["measured_unique"]["LH"], 1)
        self.assertEqual(b["measured_unique"]["BRF"], 2)
        self.assertFalse(b["summary_discrepancy"])
        with self.assertRaises(cv.Refusal):
            validated(fixture(), BASE, measured)
        with self.assertRaises(cv.Refusal):
            validated(fixture(), empty + BASE, measured)
        with self.assertRaises(cv.Refusal):
            validated(fixture(), empty, measured.replace(b"DA:2,0", b"DA:3,0"))

    def test_producer_exact_raw_identity_before_normalization(self):
        scope = fixture()
        measured = FIRST.replace(b"LH:1", b"LH:2")
        producer = producer_fixture(scope, BASE, measured)
        raw = cv.canonical(producer)
        self.assertIn(b"LF:2\nLH:1\n", cv.validate_reports(scope, BASE, measured, raw)[0])
        for before, after in (
            (BASE.replace(b"LF:2", b"LF:3"), measured),
            (BASE, measured.replace(b"DA:1,3", b"DA:1,4")),
            (BASE, FIRST),
        ):
            with self.assertRaisesRegex(cv.Refusal, "producer-report-identity"):
                cv.validate_reports(scope, before, after, raw)
        for key, value in (
            ("state", "HOLD"),
            ("head", "0" * 40),
            ("scope_sha256", "0" * 64),
            ("tools", {"cc": {"version": "altered"}}),
            ("profdata", {"bytes": len(PROFILE), "sha256": "0" * 64}),
            ("tests", {"registered": 2, "passed": 0, "skipped": 1}),
        ):
            altered = dict(producer, **{key: value})
            with self.assertRaises(cv.Refusal):
                cv.validate_reports(scope, BASE, measured, cv.canonical(altered))


class PhysicalControls(unittest.TestCase):
    def prepare(self, path):
        source, build, evidence = (path / x for x in ("source", "build", "evidence"))
        (source / "src").mkdir(parents=True)
        build.mkdir()
        evidence.mkdir()
        for name, data in (("a.cpp", A), ("b.hpp", B), ("c.cpp", C)):
            (source / "src" / name).write_bytes(data)
        (build / "test.o").write_bytes(OBJECT)
        (build / "fresh.profile").write_bytes(PROFILE)
        (evidence / "scope.json").write_bytes(cv.canonical(fixture()))
        (evidence / "empty.lcov").write_bytes(BASE)
        (evidence / "measured.lcov").write_bytes(FIRST + SECOND)
        (evidence / "producer.json").write_bytes(cv.canonical(producer_fixture(fixture(), BASE, FIRST + SECOND)))
        return argparse.Namespace(
            scope=str(evidence / "scope.json"),
            source_root=str(source),
            build_root=str(build),
            empty=str(evidence / "empty.lcov"),
            measured=str(evidence / "measured.lcov"),
            producer=str(evidence / "producer.json"),
            output=str(evidence / "coverage.lcov"),
            receipt=str(evidence / "receipt.json"),
        )

    def test_physical_success_and_refuse_overwrite(self):
        with tempfile.TemporaryDirectory() as name:
            args = self.prepare(Path(name).resolve())
            cv.run(args)
            self.assertEqual(Path(args.output).read_bytes(), MERGED)
            self.assertEqual(json.loads(Path(args.receipt).read_bytes())["report_sha256"], SHA(MERGED))
            with self.assertRaises(cv.Refusal):
                cv.run(args)
            self.assertEqual(Path(args.output).read_bytes(), MERGED)

    def test_physical_mutation_prevents_output(self):
        for role in (
            "source/src/a.cpp",
            "source/src/c.cpp",
            "build/test.o",
            "build/fresh.profile",
            "evidence/measured.lcov",
            "evidence/producer.json",
        ):
            with self.subTest(role=role), tempfile.TemporaryDirectory() as name:
                root = Path(name).resolve()
                args = self.prepare(root)
                (root / role).write_bytes(b"changed\n")
                with self.assertRaises(cv.Refusal):
                    cv.run(args)
                self.assertFalse(Path(args.output).exists())
                self.assertFalse(Path(args.receipt).exists())

    def test_physical_refuse_source_output(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name).resolve()
            args = self.prepare(root)
            args.output = str(root / "source/src/coverage.lcov")
            args.receipt = str(root / "source/src/receipt.json")
            with self.assertRaises(cv.Refusal):
                cv.run(args)
            self.assertFalse(Path(args.output).exists())

    def test_symlink_refusal_without_os_privilege(self):
        info = mock.Mock(st_mode=0o120777, st_file_attributes=0)
        self.assertTrue(cv.is_link(info))
        with tempfile.TemporaryDirectory() as name:
            root = Path(name).resolve()
            args = self.prepare(root)
            original = cv.regular

            def simulated(path):
                if Path(path).name == "a.cpp":
                    raise cv.Refusal("file-type")
                return original(path)

            with mock.patch.object(cv, "regular", side_effect=simulated), self.assertRaises(cv.Refusal):
                cv.run(args)
            self.assertFalse(Path(args.output).exists())


if __name__ == "__main__":
    unittest.main()
