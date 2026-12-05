"""Deterministic local receipt, source identity and rotation contracts."""

import argparse
import json
import struct
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from tools.research import measure_candidates as measure


def native_output(pin: measure.InputPin, crc: int, policy: str, **changes) -> str:
    """Model one actual raw record and the native diagnostic summary."""
    fields = {
        "schema": f"flitzzip.numeric-cpu-probe.v{measure.SCHEMAS[policy]}",
        "decoded_bytes": pin.bytes,
        "serialized_record_bytes": pin.bytes + 10,
        "modeled_file_bytes": pin.bytes + 32 + len(pin.name.encode("utf-8")),
        "records": 1,
        "original_crc32": crc,
        "restored_crc32": crc,
        "encode_seconds": 0.002,
        "restore_crc_seconds": 0.001,
        "peak_observed_encoder_workspace_bytes": 4096,
        "screened_widths": 0,
        "sample_frames": 0,
        "full_transform_trials": 0,
        "archive_writes": 0,
        "verified": 1,
    }
    if policy in ("portfolio-max", "portfolio-max-adaptive"):
        fields["high_plain_trials"] = 2
    fields.update(changes)
    return "\n".join([f"record=1,0,0,{pin.bytes},{pin.bytes}", *(f"{k}={v}" for k, v in fields.items())]) + "\n"


class ResearchMeasurementTests(unittest.TestCase):
    def setUp(self):
        self.pin = measure.InputPin("table.csv", 123, "a" * 64)
        self.settings = measure.Settings(("plain", "text-mixed"), (1,), 2, 64, 1, 1, 60)

    def test_native_record_and_policy_accounting(self):
        for policy in measure.SCHEMAS:
            with self.subTest(policy=policy):
                result = measure.parse_probe(native_output(self.pin, 7, policy), self.pin, 7, policy, 64)
                self.assertEqual(result["blocks"], [[1, 0, 0, 123, 123]])
                self.assertEqual(result["modeled_file_bytes"], 164)
        for changes in (
            {"restored_crc32": 9},
            {"serialized_record_bytes": 124},
            {"modeled_file_bytes": 999},
            {"sample_frames": 1},
            {"full_transform_trials": 1},
            {"encode_seconds": "nan"},
            {"archive_writes": 1},
            {"verified": 0},
            {"schema": "unexpected"},
        ):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                measure.parse_probe(native_output(self.pin, 7, "plain", **changes), self.pin, 7, "plain", 64)
        wrong_record = native_output(self.pin, 7, "plain").replace("record=1,0,0,", "record=1,9,0,")
        with self.assertRaises(ValueError):
            measure.parse_probe(wrong_record, self.pin, 7, "plain", 64)

    def test_pinned_source_and_serial_rotation(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "table.csv"
            source.write_bytes(b"a,b\n1,2\n")
            pin = measure.InputPin(source.name, source.stat().st_size, measure.sha256(source))
            probe = root / "probe.exe"
            probe.write_bytes(b"fixture executable identity")
            runtime = root / "libzstd.dll"
            runtime.write_bytes(b"fixture runtime identity")
            manifest = root / "manifest.json"
            manifest.write_text(json.dumps({"schema_version": 1, "inputs": [measure.asdict(pin)]}), encoding="utf-8")
            calls = []

            def invoke(path, args, timeout):
                self.assertEqual(path, probe)
                self.assertEqual(timeout, 60)
                if args == ["--self-test"]:
                    return "fixture-only checks=1\n", 0.1
                self.assertEqual(args[:-1], [str(source), "1", "64", "1"])
                calls.append(args[-1])
                return native_output(pin, measure.crc32(source), args[-1]), 0.1

            with mock.patch.object(measure, "invoke", side_effect=invoke):
                receipt = measure.measure(probe, manifest, root, (), self.settings)
            self.assertEqual(calls, ["plain", "text-mixed", "text-mixed", "plain", "plain", "text-mixed"])
            self.assertEqual(len(receipt["trials"]), 6)
            self.assertEqual(len(receipt["summary"]), 2)
            self.assertEqual(receipt["runtime_sha256"], measure.sha256(runtime))
            self.assertEqual(receipt["sources"][0]["crc32"], measure.crc32(source))
            self.assertEqual(measure.read_pins(manifest, (pin.name,), self.settings), [pin])
            with self.assertRaises(ValueError):
                measure.read_pins(manifest, ("missing.csv",), self.settings)
            source.write_bytes(b"changed\n")
            with self.assertRaises(ValueError):
                measure.verify_input(root, pin)

    def test_summary_excludes_warmup_and_checks_policy_minimum(self):
        trials = []
        for policy, stored in (("hybrid", 80), ("palette", 70), ("hybrid-palette", 70)):
            for repetition, seconds in enumerate((99.0, 2.0, 4.0)):
                trials.append(
                    {
                        "case": "one.bin",
                        "level": 1,
                        "policy": policy,
                        "repetition": repetition,
                        "blocks": [[1, 1, 0, 123, stored]],
                        "modeled_file_bytes": stored + 39,
                        "encode_seconds": seconds,
                        "restore_crc_seconds": seconds,
                        "wall_seconds": seconds,
                    }
                )
        summary = measure.summarize(trials)
        self.assertEqual(summary[0]["timings"]["wall_seconds"], {"median": 3.0, "min": 2.0, "max": 4.0})
        trials[-1]["blocks"][0][-1] = 71
        with self.assertRaises(ValueError):
            measure.summarize(trials)
        for trial in trials[-3:]:
            trial["blocks"][0][-1] = 71
        with self.assertRaises(ValueError):
            measure.summarize(trials)

    def test_portfolio_requires_per_block_minimum_not_whole_file_minimum(self):
        def groups(portfolio):
            return {
                ("mixed.bin", 1, lane): [{"blocks": [[1, 1, 0, 128, a], [2, 1, 0, 128, b]]}]
                for lane, (a, b) in {
                    "plain": (120, 120),
                    "hybrid-palette": (50, 100),
                    "text-mixed": (100, 40),
                    "portfolio": portfolio,
                }.items()
            }

        measure.verify_policy_relationships(groups((50, 40)))
        for wrong in ((50, 100), (100, 40), (49, 40)):
            with self.assertRaises(ValueError):
                measure.verify_policy_relationships(groups(wrong))

    def test_marker_portfolio_minimum_and_plain_fallback(self):
        lanes = {"plain": [120, 120], "portfolio": [35, 100], "markers": [110, 45], "portfolio-markers": [35, 45]}
        measure.check_policy_minimum(lanes, "portfolio-markers", "portfolio", "markers", "mixed.json/5")
        for wrong in ([35, 100], [110, 45], [34, 45]):
            lanes["portfolio-markers"] = wrong
            with self.assertRaises(ValueError):
                measure.check_policy_minimum(lanes, "portfolio-markers", "portfolio", "markers", "mixed.json/5")

    def test_adaptive_only_replaces_ordinary_records(self):
        literal = [1, 9, 0, 128, 40]
        plain = [2, 1, 0, 128, 100]
        raw = [3, 0, 0, 128, 128]
        marker_literal = [1, 11, 0, 128, 30]
        marker_plain = [2, 11, 0, 128, 25]
        lanes = {
            "portfolio": [literal, plain, raw],
            "markers": [marker_literal, marker_plain, raw],
            "portfolio-markers": [marker_literal, marker_plain, raw],
            "portfolio-adaptive": [literal, marker_plain, raw],
        }
        measure.check_adaptive_records(lanes, "mixed.json/5")
        for wrong in ([marker_literal, marker_plain, raw], [literal, plain, raw]):
            lanes["portfolio-adaptive"] = wrong
            with self.assertRaises(ValueError):
                measure.check_adaptive_records(lanes, "mixed.json/5")

    def test_maximum_reference_levels_and_exact_records(self):
        settings = measure.Settings(("plain", "portfolio-markers", "portfolio-max"), (1, 5, 19, 22), 1, 64, 1, 1, 60)
        self.assertEqual(measure.policies_at_level(settings, 19), ("plain",))
        self.assertEqual(measure.trial_lanes(settings), 8)
        args = argparse.Namespace(
            policy=list(settings.policies),
            level=list(settings.levels),
            repeats=1,
            block_kib=64,
            max_input_mib=1,
            max_total_mib=1,
            timeout_seconds=60,
        )
        self.assertEqual(measure.parse_settings(args), settings)
        for policies, levels in ((["portfolio-max"], [19]), (["plain", "portfolio-max"], [19, 22])):
            args.policy, args.level = policies, levels
            with self.assertRaises(ValueError):
                measure.parse_settings(args)
        self.assertEqual(
            measure.parse_probe(native_output(self.pin, 12, "portfolio-max"), self.pin, 12, "portfolio-max", 64)[
                "high_plain_trials"
            ],
            2,
        )
        for count in (0, 1, 3):
            with self.assertRaises(ValueError):
                measure.parse_probe(
                    native_output(self.pin, 12, "portfolio-max", high_plain_trials=count),
                    self.pin,
                    12,
                    "portfolio-max",
                    64,
                )
        base = [[1, 9, 0, 128, 40], [2, 1, 0, 128, 100]]
        high19 = [[1, 1, 0, 128, 80], [2, 1, 0, 128, 70]]
        high22 = [[1, 1, 0, 128, 40], [2, 1, 0, 128, 60]]
        records = {"portfolio-markers": base, "portfolio-max": [base[0], high22[1]]}
        measure.check_maximum_records(records, high19, high22, "case/5")
        for wrong in ([high22[0], high22[1]], [base[0], high19[1]]):
            records["portfolio-max"] = wrong
            with self.assertRaises(ValueError):
                measure.check_maximum_records(records, high19, high22, "case/5")

    def test_adaptive_maximum_exact_admission(self):
        for count in (1, 3):
            with self.assertRaises(ValueError):
                measure.parse_probe(
                    native_output(self.pin, 12, "portfolio-max-adaptive", high_plain_trials=count),
                    self.pin,
                    12,
                    "portfolio-max-adaptive",
                    64,
                )
        base = [[1, 9, 0, 128, 70], [2, 11, 0, 128, 71], [3, 0, 0, 128, 128]]
        ordinary = [[1, 1, 0, 128, 100], [2, 1, 0, 128, 100], [3, 0, 0, 128, 128]]
        high19 = [[1, 1, 0, 128, 60], [2, 1, 0, 128, 70], [3, 0, 0, 128, 128]]
        high22 = [[1, 1, 0, 128, 60], [2, 1, 0, 128, 60], [3, 0, 0, 128, 128]]
        records = {
            "plain": ordinary,
            "portfolio-markers": base,
            "portfolio-max": [high19[0], high22[1], base[2]],
            "portfolio-max-adaptive": [base[0], high22[1], base[2]],
        }
        self.assertEqual(measure.check_adaptive_maximum_records(records, high19, high22, "case/5"), 4)
        for wrong in ([high19[0], high22[1], base[2]], base):
            records["portfolio-max-adaptive"] = wrong
            with self.assertRaises(ValueError):
                measure.check_adaptive_maximum_records(records, high19, high22, "case/5")

    def test_actual_materialization_receipt_and_owned_cleanup(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "table.csv"
            raw = b"a,b\n1,2\n"
            source.write_bytes(raw)
            pin = measure.InputPin(source.name, len(raw), measure.sha256(source))
            crc = measure.crc32(source)
            probe = root / "probe.exe"
            probe.write_bytes(b"fixture probe")
            probe.with_name("libzstd.dll").write_bytes(b"fixture runtime")
            manifest = root / "manifest.json"
            manifest.write_text(json.dumps({"schema_version": 1, "inputs": [measure.asdict(pin)]}), encoding="utf-8")
            name = source.name.encode("utf-8")
            archive_bytes = struct.pack("<4sQIIH", b"FZC1", len(raw), crc, 1, len(name)) + name
            archive_bytes += struct.pack("<BBII", 0, 0, len(raw), len(raw)) + raw

            def invoke(path, args, timeout):
                self.assertEqual(path, probe)
                self.assertEqual(timeout, 60)
                if args == ["--self-test"]:
                    return "fixture-only checks=1\n", 0.1
                if not args[0].startswith("--"):
                    return native_output(pin, crc, args[-1]), 0.1
                operation = args[0].removeprefix("--").removesuffix("-scratch")
                if operation == "write":
                    Path(args[-1]).write_bytes(archive_bytes)
                elif operation == "restore":
                    Path(args[-1]).write_bytes(raw)
                fields = {
                    "schema": "flitzzip.scratch-archive.v1",
                    "operation": operation,
                    "archive_bytes": len(archive_bytes),
                    "decoded_bytes": len(raw),
                    "records": 1,
                    "original_crc32": crc,
                    "elapsed_seconds": 0.01,
                    "codec_scratch_bytes": 0,
                    "encoder_workspace_bytes": 0,
                    "verified": 1,
                }
                return "\n".join(f"{k}={v}" for k, v in fields.items()), 0.02

            with mock.patch.object(measure, "invoke", side_effect=invoke):
                receipt = measure.measure(probe, manifest, root, (), self.settings, root, 1)
                self.assertEqual(len(receipt["materialized"]), 2)
                self.assertTrue(receipt["materialization_enabled"])
                for item in receipt["materialized"]:
                    self.assertEqual(item["archive_bytes"], len(archive_bytes))
                    self.assertEqual(item["restored_sha256"], pin.sha256)
                    self.assertEqual(set(item["phases"]), {"write", "verify", "restore"})
                with self.assertRaises(ValueError):
                    measure.measure(probe, manifest, root, (), self.settings, root, 0)
            self.assertFalse(list(root.glob("flitzzip-cpu-research-*")))

    def test_new_receipt_does_not_replace_prior_result(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "receipt.json"
            measure.write_receipt(output, {"completed": True})
            previous = output.read_bytes()
            with self.assertRaises(FileExistsError):
                measure.write_receipt(output, {"completed": False})
            self.assertEqual(output.read_bytes(), previous)
            failed = output.with_name("incomplete.json")
            with self.assertRaises(ValueError):
                measure.write_receipt(failed, {"bad_timing": float("nan")})
            self.assertFalse(failed.exists())


if __name__ == "__main__":
    unittest.main()
