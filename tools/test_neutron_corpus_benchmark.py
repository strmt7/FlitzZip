"""Offline public-corpus admission, byte-preservation and native-protocol contracts."""

import base64
import ctypes
import gc
import gzip
import hashlib
import io
import json
import os
import shlex
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import unittest
import weakref
import zipfile
from contextlib import ExitStack
from multiprocessing.shared_memory import SharedMemory
from pathlib import Path
from types import SimpleNamespace
from unittest import mock
from urllib.request import Request

from tools import neutron_corpus_benchmark as corpus
from tools import neutron_corpus_ipc as ipc


# Purpose: Construct a tiny owned ZIP for archive-admission tests without fetching or writing a public corpus.
# Inputs: Explicit name/payload pairs and optional Unix symlink metadata.
# Outputs: In-memory ZIP bytes and a matching extent pin; fixtures are never performance evidence.
def zip_fixture(rows: list[tuple[str, bytes]], *, link: bool = False) -> tuple[bytes, dict]:
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in rows:
            member = zipfile.ZipInfo(name)
            member.filename = name
            if link:
                member.create_system = 3
                member.external_attr = (stat.S_IFLNK | 0o777) << 16
            archive.writestr(member, data)
    return output.getvalue(), {"file_count": len(rows), "decoded_bytes": sum(len(data) for _, data in rows)}


# Purpose: Exercise reviewed natural-file ingestion and exact HIP observation admission without native work.
# Inputs: Tiny controlled archive/protocol fixtures and mocked fixed-source network responses.
# Outputs: Rejects malformed, changed, lossy, substituted or disk-writing observations; no benchmark is launched.
class CorpusContracts(unittest.TestCase):
    def test_decoded_residency_releases_the_archive_owner_before_worker_setup(self) -> None:
        """Purpose: Keep transport archive ownership out of the resident measurement phase.
        Inputs: A real tiny ZIP in a weak-referenceable buffer. Outputs: Independent file bytes and released transport.
        """

        class TransportArchive(bytearray):
            """Expose reachability of an otherwise ordinary byte buffer without changing decoding."""

        source = b"independent resident payload"
        archive, spec = zip_fixture([("natural.txt", source)])
        spec.update(archive_bytes=len(archive), max_file_bytes=len(source))
        owners = []

        def acquire(_spec, *, deadline):
            """Purpose: Supply an archive. Inputs: Pinned source request. Outputs: Tracked in-memory bytes."""
            self.assertGreater(deadline, 0)
            payload = TransportArchive(archive)
            owners.append(weakref.ref(payload))
            return payload

        with mock.patch.object(corpus, "download", new=acquire), mock.patch.object(corpus, "admit_memory") as admission:
            files, provenance = corpus.resident_corpus("Govdocs1", spec)
        gc.collect()
        self.assertEqual(len(owners), 1)
        self.assertIsNone(owners[0]())
        self.assertEqual(files[0]["data"], source)
        self.assertEqual(files[0]["sha256"], hashlib.sha256(source).hexdigest())
        self.assertEqual(len(files), 1)
        self.assertIsInstance(provenance, dict)
        admission.assert_called_once_with(2 * len(archive) + 3 * len(source))

    def test_ram_admission_uses_headroom_and_preserves_os_failures(self) -> None:
        """Purpose: Bound planned residency before allocation. Inputs: Controlled Windows memory observations.
        Outputs: Exact boundary admission, refusal above either headroom reserve, and no allocation.
        """
        with (
            mock.patch.object(corpus, "os", SimpleNamespace(name="posix")),
            self.assertRaisesRegex(ValueError, "Windows"),
        ):
            corpus.admit_memory(1)
        for available, admitted in ((6 * 1024**3, 3 * 1024**3), (3 * 1024**3, 1024**3), (1024**3, 0)):
            # Purpose: Fill only the observed memory field at the native API boundary.
            # Inputs: Production ctypes structure pointer. Outputs: Fixed available-memory observation.
            def observe(pointer, observed_available=available):
                pointer._obj.available = observed_available
                return 1

            with mock.patch.object(
                corpus.ctypes, "windll", SimpleNamespace(kernel32=SimpleNamespace(GlobalMemoryStatusEx=observe))
            ):
                if admitted:
                    corpus.admit_memory(admitted)
                for requested in (0, -1, admitted + 1):
                    with (
                        self.subTest(available=available, requested=requested),
                        self.assertRaisesRegex(ValueError, "RAM admission"),
                    ):
                        corpus.admit_memory(requested)
        with (
            mock.patch.object(
                corpus.ctypes, "windll", SimpleNamespace(kernel32=SimpleNamespace(GlobalMemoryStatusEx=lambda _: 0))
            ),
            self.assertRaises(OSError),
        ):
            corpus.admit_memory(1)

    def test_download_rejects_partial_changed_expired_and_short_responses(self) -> None:
        """Purpose: Reject incomplete source acquisition. Inputs: Tiny controlled HTTPS response bodies.
        Outputs: Original failure and closed response; no socket or corpus workload is started.
        """
        spec = {"url": "https://corpus.canterbury.ac.nz/resources/cantrbry.tar.gz", "archive_bytes": 4, "etag": "pin"}
        for status, etag, payload, deadline, message in (
            (206, "pin", b"data", float("inf"), "complete HTTPS"),
            (200, "different", b"data", float("inf"), "object identity"),
            (200, "pin", b"data", -1, "deadline exceeded"),
            (200, "pin", b"dat", float("inf"), "length changed"),
        ):
            response = io.BytesIO(payload)
            response.status = status
            response.headers = {"ETag": etag}
            with self.subTest(message=message), mock.patch.object(corpus, "build_opener") as opener:
                opener.return_value.open.return_value = response
                with self.assertRaisesRegex((ValueError, TimeoutError), message):
                    corpus.download(spec, deadline=deadline)
                self.assertTrue(response.closed)

    def test_zip_member_extent_admission_is_independent_of_crc(self) -> None:
        """Purpose: Refuse oversized or short decoded members before native execution.
        Inputs: Hand-mutated central metadata with intact compressed bytes and CRC, plus lowered resource bounds.
        Outputs: Exact extent failures without extraction, allocation of large buffers or benchmark execution.
        """
        payload, spec = zip_fixture([("member.txt", b"natural fixture")])
        with mock.patch.object(corpus, "MAX_CORPUS", 1), self.assertRaisesRegex(ValueError, "memory ceiling"):
            corpus.decode_corpus(payload, spec)
        with mock.patch.object(corpus, "MAX_FILE", 1), self.assertRaisesRegex(ValueError, "CLI extent"):
            corpus.decode_corpus(payload, spec)
        damaged = bytearray(payload)
        offset = damaged.index(b"PK\x01\x02")
        struct.pack_into("<I", damaged, offset + 24, len(b"natural fixture") + 1)
        changed_spec = {**spec, "decoded_bytes": spec["decoded_bytes"] + 1}
        with self.assertRaisesRegex(ValueError, "decoded corpus member length"):
            corpus.decode_corpus(bytes(damaged), changed_spec)

    def test_tar_member_kind_and_short_read_fail_closed(self) -> None:
        """Purpose: Refuse unsupported members and a short decoder read despite matching published metadata.
        Inputs: Independently framed tiny TARs and a controlled truncated member stream.
        Outputs: No resident corpus is returned; a clean decode still preserves exact bytes.
        """
        for name, kind in (
            ("member.txt", tarfile.REGTYPE),
            ("nested/member.txt", tarfile.REGTYPE),
            ("directory", tarfile.DIRTYPE),
        ):
            output = io.BytesIO()
            data = b"exact" if kind == tarfile.REGTYPE else b""
            with tarfile.open(fileobj=output, mode="w") as archive:
                member = tarfile.TarInfo(name)
                member.type, member.size = kind, len(data)
                archive.addfile(member, io.BytesIO(data))
            payload = gzip.compress(output.getvalue())
            spec = {"file_count": 1, "container_bytes_max": len(output.getvalue()), "file_bytes": {name: len(data)}}
            if name == "member.txt":
                with (
                    mock.patch.object(tarfile.TarFile, "extractfile", return_value=io.BytesIO(data[:-1])),
                    self.assertRaisesRegex(ValueError, "decoded extent differs"),
                ):
                    corpus.decode_canterbury(payload, spec)
                self.assertEqual(corpus.decode_canterbury(payload, spec)[0][0]["data"], data)
            else:
                with self.assertRaisesRegex(ValueError, "special or non-flat"):
                    corpus.decode_canterbury(payload, spec)

    def test_ownership_import_and_ambiguous_native_protocol_refusal(self) -> None:
        """Purpose: Prevent missing containment or ambiguous telemetry from qualifying native work.
        Inputs: Absent import loader and malformed/duplicate fields. Outputs: Original explicit failure.
        """
        with (
            mock.patch.object(corpus.importlib.util, "spec_from_file_location", return_value=None),
            self.assertRaisesRegex(ValueError, "ownership contract is unavailable"),
        ):
            corpus.process_owner()
        for payload in (b"malformed", b"input_bytes=1 input_bytes=2"):
            with self.subTest(payload=payload), self.assertRaisesRegex(ValueError, "malformed or duplicate"):
                corpus.parse_stats(payload, {})

    def test_published_corpus_studies(self) -> None:
        """Purpose: Verify the records consumed by current guides without acquiring or executing a corpus.
        Inputs: Published JSON and canonical corpus pins. Outputs: Complete repeated HIP evidence or a failure.
        """
        root = Path(__file__).resolve().parents[1]
        pins = json.loads((root / "docs/benchmarks/corpora/neutron-public-corpora.json").read_text("utf-8"))
        for name in ("Canterbury", "Pythia14M"):
            with self.subTest(corpus=name):
                path = root / f"docs/benchmarks/data/neutron-{name.lower()}.json"
                record = json.loads(path.read_text("utf-8"))
                self.assertEqual(record["corpus"], name)
                self.assertTrue(record["study_qualified"])
                self.assertFalse(record["timing_qualified"])
                self.assertTrue(record["memory_only"])
                self.assertEqual(record["disk_write_bytes"], 0)
                provenance, summary = record["provenance"], record["summary"]
                self.assertEqual(provenance["archive_sha256"], pins[name]["archive_sha256"])
                self.assertEqual(provenance["input_bytes"], pins[name]["decoded_bytes"])
                self.assertEqual(provenance["published_file_count"], pins[name]["file_count"])
                self.assertEqual(provenance["excluded"], [])
                count = provenance["admitted_file_count"]
                self.assertEqual(count, provenance["published_file_count"])
                self.assertEqual(len(record["runs"]), summary["observation_count"])
                self.assertEqual(len(record["runs"]), count * len(summary["totals"]))
                self.assertGreaterEqual(len(summary["totals"]), 3)
                previous = None
                for run, total in enumerate(summary["totals"], 1):
                    self.assertEqual(total["run"], run)
                    selected = [row for row in record["runs"] if row["run"] == run]
                    self.assertEqual(len({row["name"] for row in selected}), count)
                    self.assertEqual([row["index"] for row in selected], list(range(count)))
                    identities = []
                    for row in selected:
                        fields = row["stats"]
                        payload = " ".join(f"{key}={value}" for key, value in fields.items()).encode("ascii")
                        parsed = corpus.parse_corpus_identity(
                            payload, {"sha256": fields["source_sha256"], "bytes": int(fields["input_bytes"])}
                        )
                        self.assertEqual(parsed, fields)
                        if "gpu_timing_status" in fields:
                            self.assertEqual(fields["gpu_timing_status"], "measured")
                        self.assertEqual(int(fields["block_size_bytes"]), record["block_size_kib"] * 1024)
                        identities.append((row["name"], fields["source_sha256"], fields["archive_bytes"]))
                    for field in ("input_bytes", "archive_bytes"):
                        self.assertEqual(sum(int(row["stats"][field]) for row in selected), total[field])
                    self.assertEqual(total["input_bytes"], provenance["input_bytes"])
                    if previous is not None:
                        self.assertEqual(identities, previous)
                    previous = identities

    def test_pinned_publisher_redirect_boundary(self) -> None:
        """Purpose: Guard CDN transport. Inputs: Publisher URLs and boundary mutations. Outputs: Only bounded HTTPS."""
        handler = corpus.PinnedCorpusRedirects(["huggingface.co", "hf.co"])
        source = Request("https://huggingface.co/organization/model")
        for url in (source.full_url, "https://eu.cdn.hf.co/model?opaque=delivery", "https://hf.co:443/model"):
            redirected = handler.redirect_request(source, None, 302, "Found", {}, url)
            self.assertEqual(redirected.full_url, url)
        for scheme, authority, suffix in (
            ("http", "hf.co", "/model"),
            ("https", "hf.co.example.org", "/model"),
            ("https", "otherhf.co", "/model"),
            ("https", "user@hf.co", "/model"),
            ("https", "hf.co:8443", "/model"),
            ("https", "hf.co:invalid", "/model"),
            ("https", "hf.co.", "/model"),
            ("https", "hf.co", "/model#fragment"),
            ("https", "hf.co", "/model\n"),
            ("https", "hf.co", "/" + "x" * 16384),
        ):
            with self.subTest(scheme=scheme, authority=authority), self.assertRaisesRegex(ValueError, "boundary"):
                handler.redirect_request(source, None, 302, "Found", {}, f"{scheme}://{authority}{suffix}")
        for domains in ([], "hf.co", [None], ["HF.co"], ["hf.co/"], ["hf.co", "hf.co"], ["192.0.2.1"]):
            with self.subTest(domains=domains), self.assertRaisesRegex(ValueError, "domains"):
                corpus.PinnedCorpusRedirects(domains)
        self.assertEqual((handler.max_redirections, handler.max_repeats), (3, 1))

    def test_redirected_download_authenticates_complete_artifact(self) -> None:
        """Purpose: Bind delivered bytes. Inputs: RAM response and pin mutations. Outputs: Exact digest only."""
        payload = bytes(range(256))
        pin = {
            "url": "https://huggingface.co/organization/model",
            "redirect_domains": ["huggingface.co", "hf.co"],
            "archive_sha256": hashlib.sha256(payload).hexdigest(),
            "archive_bytes": len(payload),
        }
        response = io.BytesIO(payload)
        response.status, response.headers = 200, {}
        with mock.patch.object(corpus, "build_opener") as opener:
            opener.return_value.open.return_value = response
            self.assertEqual(corpus.download(pin, deadline=float("inf")), payload)
            self.assertIsInstance(opener.call_args.args[0], corpus.PinnedCorpusRedirects)
        for changed in (
            {**pin, "archive_sha256": ""},
            {**pin, "archive_sha256": "a" * 63},
            {**pin, "redirect_domains": []},
            {**pin, "url": "https://example.org/model"},
        ):
            with mock.patch.object(corpus, "build_opener") as opener, self.assertRaises(ValueError):
                corpus.download(changed, deadline=float("inf"))
            opener.assert_not_called()
        for changed in ({**pin, "archive_sha256": "a" * 64}, {**pin, "archive_bytes": 255}):
            response = io.BytesIO(payload)
            response.status, response.headers = 200, {}
            with mock.patch.object(corpus, "build_opener") as opener, self.assertRaises(ValueError):
                opener.return_value.open.return_value = response
                corpus.download(changed, deadline=float("inf"))

    def test_complete_single_artifact_preserves_bytes(self) -> None:
        """Purpose: Admit inert checkpoints. Inputs: Binary file and identity mutations. Outputs: No selection."""
        payload = bytes(range(256)) + b"\x00\r\n\x1a"
        pin = {
            "file_name": "model.safetensors",
            "file_count": 1,
            "decoded_bytes": len(payload),
            "max_file_bytes": len(payload),
            "archive_sha256": hashlib.sha256(payload).hexdigest(),
        }
        files, provenance = corpus.decode_single_file(payload, pin)
        self.assertIs(files[0]["data"], payload)
        self.assertEqual((len(files), provenance["input_bytes"], provenance["excluded"]), (1, len(payload), []))
        for key, value in (
            ("file_count", 2),
            ("decoded_bytes", len(payload) - 1),
            ("max_file_bytes", len(payload) - 1),
            ("archive_sha256", "a" * 64),
            ("file_name", "../model.safetensors"),
            ("file_name", "C:model.safetensors"),
            ("file_name", "model\0.safetensors"),
        ):
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                corpus.decode_single_file(payload, {**pin, key: value})
        with self.assertRaises(ValueError):
            corpus.decode_single_file(payload[:-1] + b"x", pin)

    def test_model_permission_is_bound_before_acquisition(self) -> None:
        """Purpose: Refuse unreviewed revisions. Inputs: Model preset and denial. Outputs: No native or network work."""
        revision = json.loads(corpus.PINS.read_text(encoding="utf-8"))["Pythia14M"]["revision"]
        with (
            mock.patch.object(
                corpus, "require_permission", side_effect=ValueError("test revision not reviewed")
            ) as permission,
            mock.patch.object(corpus, "validate_current") as native,
            mock.patch.object(corpus, "download") as download,
            self.assertRaisesRegex(ValueError, "revision not reviewed"),
        ):
            corpus.study(SimpleNamespace(corpus="Pythia14M"))
        permission.assert_called_once_with("Pythia14M", "execute", version=revision)
        native.assert_not_called()
        download.assert_not_called()

    def test_explicit_long_file_deadline_remains_bounded(self) -> None:
        """Purpose: Admit slow natural files. Inputs: Real CLI deadline arguments. Outputs: Explicit bounded
        limits; no worker or native launch.
        """
        for arguments, expected in (([], 300), (["--file-timeout", "3600"], 3600)):
            with mock.patch.object(sys, "argv", ["corpus", *arguments]), mock.patch.object(corpus, "study") as study:
                corpus.main()
                self.assertEqual(study.call_args.args[0].file_timeout, expected)
                self.assertEqual(study.call_args.args[0].suite_timeout, 3600)
        for value in ("0", "3601"):
            with (
                mock.patch.object(sys, "argv", ["corpus", "--file-timeout", value]),
                mock.patch.object(corpus, "study") as study,
                mock.patch.object(sys, "stderr", io.StringIO()),
                self.assertRaises(SystemExit) as rejected,
            ):
                corpus.main()
            self.assertEqual(rejected.exception.code, 2)
            study.assert_not_called()

    def test_hyperfine_parser_preserves_windows_arguments(self) -> None:
        """Purpose: Preserve parser-specific arguments. Inputs: Windows paths and quotes. Outputs: Exact tokens."""
        arguments = ["C:\\Program Files\\Python's\\python.exe", "-B", "--worker", "quotes ' \" $ ` ;", ""]
        self.assertEqual(shlex.split(corpus.hyperfine_command(arguments)), arguments)
        for invalid in ([], [None], ["embedded\0null"]):
            with self.assertRaises(ValueError):
                corpus.hyperfine_command(invalid)

    # Purpose: Preserve every member byte and published order, including binary and text boundary markers.
    # Inputs: Independent ZIP members with NUL, Ctrl-Z, CRLF and all byte values.
    # Outputs: Requires unmodified bytes, exact SHA-256, correct totals and no artificial exclusions.
    def test_original_bytes_order_and_hashes(self) -> None:
        rows = [("a/x.txt", b"\x00\r\n\x1a"), ("b/y.bin", bytes(range(256)))]
        data, pin = zip_fixture(rows)
        files, provenance = corpus.decode_corpus(data, pin)
        self.assertEqual([(row["name"], row["data"]) for row in files], rows)
        self.assertEqual(files[1]["sha256"], hashlib.sha256(rows[1][1]).hexdigest())
        self.assertEqual(provenance["admitted_file_count"], 2)
        self.assertEqual(provenance["input_bytes"], 260)
        self.assertEqual(provenance["excluded"], [])

    # Purpose: Reject unsafe names, special members, duplicates and changes to the complete published inventory.
    # Inputs: Independently malformed tiny ZIPs; limits are checked before public-file decoding.
    # Outputs: Every unsupported ZIP raises ValueError instead of selecting a convenient subset.
    def test_inventory_rejections(self) -> None:
        for name in ("../x", "/x", "C:x", "a\\x", "a//x", "a/./x"):
            data, pin = zip_fixture([(name, b"x")])
            with self.subTest(name=name), self.assertRaises(ValueError):
                corpus.decode_corpus(data, pin)
        data, pin = zip_fixture([("x", b"x")], link=True)
        with self.assertRaises(ValueError):
            corpus.decode_corpus(data, pin)
        data, pin = zip_fixture([("x", b"x")])
        for changed in ({**pin, "file_count": 2}, {**pin, "decoded_bytes": 2}, {**pin, "file_bytes": {"y": 1}}):
            with self.assertRaises(ValueError):
                corpus.decode_corpus(data, changed)
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            member = archive.infolist()[0]
            with self.assertRaises(ValueError):
                corpus.validate_members([member, member], {"file_count": 2, "decoded_bytes": 2})

    # Purpose: Reject corrupt member CRCs before any native compression consumes the fixture.
    # Inputs: A ZIP with one altered stored payload byte and intact original CRC metadata.
    # Outputs: The standard ZIP decoder rejects the corrupted source rather than issuing a new accepted identity.
    def test_corrupt_member_crc(self) -> None:
        data, pin = zip_fixture([("x", b"abcdef")])
        changed = bytearray(data)
        changed[data.index(b"abcdef")] ^= 1
        with self.assertRaises(zipfile.BadZipFile):
            corpus.decode_corpus(bytes(changed), pin)

    # Purpose: Require the original canonical TAR inventory and preserve text line endings exactly.
    # Inputs: A fixed tiny TAR/gzip with CRLF plus a second pin claiming normalized text extent.
    # Outputs: Original bytes pass; a changed member extent and excessive decoded container both fail.
    def test_original_tar_extent_and_decoded_bound(self) -> None:
        output = io.BytesIO()
        with tarfile.open(fileobj=output, mode="w") as archive:
            member = tarfile.TarInfo("alice29.txt")
            member.size = 4
            archive.addfile(member, io.BytesIO(b"a\r\nb"))
        data = gzip.compress(output.getvalue())
        pin = {"file_count": 1, "container_bytes_max": len(output.getvalue()), "file_bytes": {"alice29.txt": 4}}
        files, _ = corpus.decode_canterbury(data, pin)
        self.assertEqual(files[0]["data"], b"a\r\nb")
        for changed in ({**pin, "file_bytes": {"alice29.txt": 3}}, {**pin, "container_bytes_max": 10}):
            with self.assertRaises(ValueError):
                corpus.decode_canterbury(data, changed)

    # Purpose: Require complete published-corpus pins rather than a synthetic/repository replacement.
    # Inputs: Checked-in source metadata and its independent known canonical lengths and natural-file counts.
    # Outputs: Both presets retain the real full workload, including the 175 MB Govdocs member.
    def test_canonical_pins(self) -> None:
        pins = json.loads(corpus.PINS.read_text(encoding="utf-8"))
        self.assertEqual(sum(pins["Canterbury"]["file_bytes"].values()), 2810784)
        self.assertEqual(pins["Canterbury"]["file_bytes"]["alice29.txt"], 152089)
        self.assertEqual(pins["Govdocs1Thread0"]["file_count"], 991)
        self.assertLess(pins["Govdocs1Thread0"]["max_file_bytes"], corpus.MAX_FILE)

    # Purpose: Keep complete archive sizes and actual GPU work bound to each exact RAM source.
    # Inputs: Native protocol with original identity and independent invalid memory/mode/hash/extent/GPU mutations.
    # Outputs: Correct protocol passes; every substitution fails closed.
    def test_native_telemetry_contract(self) -> None:
        member = {"bytes": 7, "sha256": "a" * 64}
        fields = {
            "input_bytes": "7",
            "validated_bytes": "7",
            "source_sha256": "a" * 64,
            "compression_mode": "neutron_star",
            "memory_only": "true",
            "disk_write_bytes": "0",
            "measurement_protocol": "bytewise-corpus-v1",
            "data_source": "preloaded",
            "gpu_used": "true",
            "gpu_timing_status": "measured",
            "gpu_encode_chunks": "1",
            "gpu_decode_chunks": "1",
            "gpu_kernel_launches": "1",
            "archive_bytes": "116",
            "output_bytes": "3",
            "compress_seconds": "0.125",
        }

        # Purpose: Serialize controlled native fields for independent admission mutations.
        # Inputs: Fixture fields. Outputs: One ASCII key/value protocol line.
        def encode(values: dict) -> bytes:
            return " ".join(f"{key}={value}" for key, value in values.items()).encode()

        self.assertEqual(corpus.parse_stats(encode(fields), member), fields)
        legacy = {key: value for key, value in fields.items() if key != "gpu_timing_status"}
        self.assertEqual(corpus.parse_corpus_identity(encode(legacy), member), legacy)
        with self.assertRaises(ValueError):
            corpus.parse_stats(encode(legacy), member)
        expanded = {**fields, "output_bytes": "8"}
        self.assertEqual(corpus.parse_stats(encode(expanded), member), expanded)
        for key, value in (
            ("input_bytes", "8"),
            ("validated_bytes", "0"),
            ("source_sha256", "b" * 64),
            ("compression_mode", "standard"),
            ("disk_write_bytes", "1"),
            ("memory_only", "false"),
            ("gpu_used", "false"),
            ("gpu_timing_status", "not_requested"),
            ("gpu_timing_status", "no_samples"),
            ("gpu_timing_status", "incomplete"),
            ("gpu_timing_status", "unavailable"),
            ("gpu_decode_chunks", "0"),
            ("archive_bytes", "0"),
            ("output_bytes", "0"),
            ("output_bytes", "-1"),
            ("output_bytes", "117"),
            ("compress_seconds", "nan"),
            ("compress_seconds", "inf"),
            ("compress_seconds", "-1"),
        ):
            with self.subTest(key=key), self.assertRaises(ValueError):
                corpus.parse_stats(encode({**fields, key: value}), member)

    # Purpose: Validate binary process transport and enforce bounded output/deadline cleanup.
    # Inputs: Owned Python children echoing binary bytes, overflowing stdout or waiting beyond the caller deadline.
    # Outputs: Preserves every byte and rejects overflow/timeout without leaving the owned child alive.
    def test_owned_process_transport(self) -> None:
        data = bytes(range(256))
        command = [sys.executable, "-B", "-c", "import sys; sys.stdout.buffer.write(sys.stdin.buffer.read())"]
        self.assertEqual(corpus.run_process(command, data, 10), data)
        with self.assertRaises(ValueError):
            corpus.run_process(
                [sys.executable, "-B", "-c", "import sys; sys.stdout.buffer.write(b'x'*65537)"], None, 10
            )
        with self.assertRaises(subprocess.TimeoutExpired):
            corpus.run_process([sys.executable, "-B", "-c", "import time; time.sleep(30)"], None, 1)

    # Purpose: Preserve an orchestrator's worker diagnostic without admitting the failed measurement.
    # Inputs: Owned child with distinct bounded stdout/stderr and nonzero exit. Outputs: Both causes survive failure.
    def test_owned_failure_preserves_both_streams(self) -> None:
        code = "import sys; print('worker-root-cause'); print('orchestrator-failed', file=sys.stderr); sys.exit(7)"
        with self.assertRaises(ValueError) as failure:
            corpus.run_process([sys.executable, "-B", "-c", code], None, 10)
        self.assertIn("benchmark child failed (7)", str(failure.exception))
        self.assertIn("stdout=worker-root-cause", str(failure.exception))
        self.assertIn("stderr=orchestrator-failed", str(failure.exception))

    def test_owned_timeout_preserves_completed_diagnostic_bytes(self) -> None:
        """Purpose: Retain the actual failure breadcrumbs when an owned process exceeds its deadline.
        Inputs: A real child flushing distinct binary streams before blocking. Outputs: Both bounded streams on timeout.
        """
        code = (
            "import sys,time; sys.stdout.buffer.write(b'owned-output\\n'); sys.stdout.buffer.flush(); "
            "sys.stderr.buffer.write(b'owned-diagnostic\\n'); sys.stderr.buffer.flush(); time.sleep(30)"
        )
        with self.assertRaises(subprocess.TimeoutExpired) as failure:
            corpus.run_process([sys.executable, "-B", "-c", code], None, 10)
        self.assertEqual(failure.exception.output, b"owned-output\n")
        self.assertEqual(failure.exception.stderr, b"owned-diagnostic\n")
        notes = "\n".join(failure.exception.__notes__)
        self.assertIn("owned-output", notes)
        self.assertIn("owned-diagnostic", notes)

    def test_owned_powershell_uses_the_explicit_desktop_module_environment(self) -> None:
        """Purpose: Preserve explicit worker settings while removing incompatible inherited PS7 module paths.
        Inputs: A real Windows PowerShell child with a polluted module path.
        Outputs: Desktop commands and caller isolation.
        """
        environment = {**os.environ, "PSMODULEPATH": "invalid-core-modules-only"}
        environment["WINPSMODULEPATH"] = str(Path(os.environ["SYSTEMROOT"]) / "System32/WindowsPowerShell/v1.0/Modules")
        before = dict(environment)
        command = ["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", "Get-Command Get-FileHash | Out-Null"]
        real_popen = subprocess.Popen
        with mock.patch.object(corpus.subprocess, "Popen", wraps=real_popen) as spawn:
            self.assertEqual(corpus.run_process(command, None, 20, env=environment), b"")
        supplied = spawn.call_args.kwargs["env"]
        self.assertEqual(supplied["PSModulePath"], environment["WINPSMODULEPATH"])
        self.assertEqual(environment, before)

    # Purpose: Distinguish successful tool diagnostics from the strict native telemetry protocol.
    # Inputs: Real owned children with arbitrary binary stderr, zero/nonzero exit and excessive diagnostics.
    # Outputs: Explicit byte retention permits success; strict callers, failures and output overflow still reject.
    def test_successful_diagnostics_require_explicit_retention(self) -> None:
        code = "import sys; sys.stdout.buffer.write(b'result'); sys.stderr.buffer.write(bytes(range(256)))"
        command = [sys.executable, "-B", "-c", code]
        with self.assertRaisesRegex(ValueError, "benchmark child failed \\(0\\)"):
            corpus.run_process(command, None, 10)
        diagnostics: list[bytes] = []
        self.assertEqual(corpus.run_process(command, None, 10, successful_stderr=diagnostics), b"result")
        self.assertEqual(diagnostics, [bytes(range(256))])
        for child in (code + "; sys.exit(7)", "import sys; sys.stderr.buffer.write(b'x'*65537)"):
            diagnostics = []
            with self.subTest(child=child), self.assertRaises(ValueError):
                corpus.run_process([sys.executable, "-B", "-c", child], None, 10, successful_stderr=diagnostics)
            self.assertEqual(diagnostics, [])


def resident_fixture() -> list[dict]:
    """Purpose: Own tiny binary IPC inputs. Inputs: None. Outputs: Natural boundary-marker fixtures, never
    benchmark evidence.
    """
    return [
        {"name": name, "data": data, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()}
        for name, data in (("one", bytes(range(256))), ("two", b"\x00\r\n\x1a"))
    ]


def protocol_fixture(data: bytes) -> bytes:
    """Purpose: Produce a labelled parser fixture. Inputs: Exact test bytes. Outputs: Mock protocol, never actual
    HIP evidence.
    """
    return (
        f"input_bytes={len(data)} validated_bytes={len(data)} output_bytes={len(data)} "
        f"source_sha256={hashlib.sha256(data).hexdigest()} compression_mode=neutron_star "
        "memory_only=true disk_write_bytes=0 measurement_protocol=bytewise-corpus-v1 data_source=preloaded "
        f"gpu_used=true gpu_timing_status=measured gpu_encode_chunks=1 gpu_decode_chunks=1 "
        f"gpu_kernel_launches=1 archive_bytes={len(data) + 109} "
        "compress_seconds=0.125"
    ).encode("ascii")


class SizeOnlyContracts(unittest.TestCase):
    """Offline size-controller tests: real observation slots, no corpus, native work or timers."""

    def setUp(self) -> None:
        """Replace external operations; leave the CLI router and telemetry parser intact."""
        self.files = resident_fixture()
        self.slots = memoryview(bytearray(len(self.files) * ipc.SLOT_BYTES))
        self.descriptor = {"file_count": len(self.files), "runs": 1}
        self.identity = {"inputs_sha256": "a" * 64, "receipt_sha256": "b" * 64}
        self.output = io.StringIO()
        self.launch = self.enterContext(mock.patch.object(corpus, "run_process", return_value=b""))
        self.permission = self.enterContext(mock.patch.object(corpus, "require_permission"))
        self.lease = self.enterContext(mock.patch.object(corpus, "hold_build"))
        self.check = self.enterContext(mock.patch.object(corpus, "validate_current", return_value=self.identity))
        self.prepare = self.enterContext(mock.patch.object(ipc, "prepare_session", return_value=self.descriptor))
        self.enterContext(mock.patch.object(ipc, "open_session", return_value=(None, self.slots, None)))
        self.enterContext(mock.patch.object(corpus, "resident_corpus", return_value=(self.files, {})))
        self.enterContext(mock.patch.object(corpus, "admit_memory"))
        self.enterContext(mock.patch.object(sys, "stdout", self.output))
        for name in ("provision_hyperfine", "verify_hyperfine", "hyperfine_command"):
            self.enterContext(mock.patch.object(corpus, name, side_effect=AssertionError(name)))

    def publish(self, index: int, change: tuple[bytes, bytes] | None = None) -> bytes:
        """Publish one synthetic native line, optionally mutating a single field."""
        line = protocol_fixture(self.files[index]["data"])
        line += b" entries=1 compression_level=9 block_size_bytes=262144\r\n"
        if change:
            self.assertIn(change[0], line)
            line = line.replace(*change)
        ipc.publish_observation(self.slots, index, line)
        return line

    def invoke(self, *flags: str) -> None:
        """Drive normal argument parsing without a native or network operation."""
        with mock.patch.object(sys, "argv", ["fixture", *flags]):
            corpus.main()

    def test_one_direct_worker_and_exact_evidence(self) -> None:
        """Require one sterile launch and one size-only seal over complete, unmodified per-member evidence."""
        lines = [self.publish(i).decode("ascii") for i in range(2)]
        self.invoke("--size-only", "--file-timeout", "40", "--suite-timeout", "90")
        self.permission.assert_called_once_with("Canterbury", "execute", version=None)
        self.assertEqual(self.check.call_args_list, [mock.call(corpus.ROOT, "Release", True)] * 3)
        self.lease.assert_called_once_with(mock.ANY, self.identity, size_only=True)
        self.prepare.assert_called_once_with(mock.ANY, self.files, 1, corpus.admit_memory)
        self.launch.assert_called_once_with(
            [
                sys.executable,
                "-B",
                "-m",
                "tools.neutron_corpus_benchmark",
                "--worker",
                "--configuration",
                "Release",
                "--block-size-kib",
                "256",
                "--file-timeout",
                "40",
            ],
            None,
            90,
            env=mock.ANY,
        )
        self.assertEqual(json.loads(self.launch.call_args.kwargs["env"][ipc.SESSION_ENV]), self.descriptor)
        first, one, two, summary = map(json.loads, self.output.getvalue().splitlines())
        self.assertEqual(first["corpus"], "Canterbury")
        for index, row in enumerate((one, two)):
            self.assertEqual(row["protocol"], lines[index])
            self.assertEqual(row["stats"]["source_sha256"], self.files[index]["sha256"])
            self.assertFalse(row["size_restore_qualified"])
        self.assertEqual(summary["native_receipt_sha256"], self.identity["receipt_sha256"])
        self.assertEqual(summary["observation_count"], 2)
        self.assertEqual(summary["input_bytes"], 260)
        self.assertEqual(summary["validated_bytes"], 260)
        self.assertEqual(summary["payload_bytes"], 260)
        self.assertEqual(summary["modeled_archive_bytes"], 478)
        self.assertTrue(summary["size_restore_qualified"])
        self.assertFalse(summary["physical_archive"])
        for report in (one, two, summary):
            self.assertEqual(report["execution_mode"], "size_only")
            for key in ("timing_completed", "timing_qualified", "study_qualified"):
                self.assertFalse(report[key])
            self.assertFalse(any(key.startswith("hyperfine") for key in report))

    def test_incomplete_or_changed_or_failed_never_qualifies(self) -> None:
        """Keep the valid prefix without a success seal, even for failures after the final slot."""
        self.publish(0)
        for failure in ("partial", "receipt", "worker", "stdout", "release"):
            with self.subTest(failure=failure):
                if failure == "receipt":
                    self.publish(1)
                self.output.seek(0)
                self.output.truncate()
                final = {} if failure == "receipt" else self.identity
                self.check.side_effect = [self.identity, self.identity, final]
                self.launch.side_effect = ValueError("worker") if failure == "worker" else None
                self.launch.return_value = b"extra" if failure == "stdout" else b""
                if failure == "release":
                    self.lease.side_effect = lambda stack, *_a, **_k: stack.callback(mock.Mock(side_effect=ValueError))
                with self.assertRaises(ValueError):
                    self.invoke("--size-only")
                rows = [json.loads(line) for line in self.output.getvalue().splitlines()]
                self.assertEqual(len(rows), 2 if failure == "partial" else 3)
                for row in rows[1:]:
                    self.assertFalse(row["size_restore_qualified"])
                    self.assertFalse(row["timing_completed"])

    def test_rejects_wrong_frame_coverage_and_settings(self) -> None:
        """Refuse mismatched or noncanonical native evidence despite a complete slot count."""
        for old, new in (
            (b"archive_bytes=365", b"archive_bytes=256"),
            (b"output_bytes=256", b"output_bytes=2_56"),
            (b"validated_bytes=256", b"validated_bytes=255"),
            (b"entries=1", b"entries=2"),
            (b"compression_level=9", b"compression_level=8"),
            (b"block_size_bytes=262144", b"block_size_bytes=524288"),
            (b"gpu_timing_status=measured", b"gpu_timing_status=missing"),
            (b"gpu_decode_chunks=1", b"gpu_decode_chunks=0"),
        ):
            with self.subTest(field=old):
                self.slots[:] = bytes(len(self.slots))
                self.publish(0, (old, new))
                self.publish(1)
                with self.assertRaises(ValueError):
                    self.invoke("--size-only")
        self.assertNotIn('"size_restore_qualified": true', self.output.getvalue())

    def test_no_implicit_downgrade_or_mixed_modes(self) -> None:
        """Require explicit opt-in and unchanged permissions; no retries as another role."""
        self.permission.side_effect = [None, ValueError("timer permission")]
        with self.assertRaisesRegex(ValueError, "timer permission"):
            self.invoke()
        self.assertEqual(self.permission.call_args, mock.call("Hyperfine", "execute", version="1.20.0"))
        self.permission.side_effect = ValueError("corpus permission")
        with self.assertRaisesRegex(ValueError, "corpus permission"):
            self.invoke("--size-only")
        for flags in (("--runs", "1"), ("--worker",)):
            with mock.patch.object(sys, "stderr", io.StringIO()), self.assertRaises(SystemExit) as error:
                self.invoke("--size-only", *flags)
            self.assertEqual(error.exception.code, 2)
        self.check.assert_not_called()
        self.launch.assert_not_called()


@unittest.skipUnless(os.name == "nt", "Windows native controller")
class RamExchangeContracts(unittest.TestCase):
    """Purpose: Test real Windows IPC failure boundaries. Inputs: Owned tiny mappings. Outputs: Byte/lifetime
    rejection proofs.
    """

    def test_corpus_admission_refuses_invalid_resident_bytes_before_mapping(self) -> None:
        """Purpose: Bound publication before allocation. Inputs: Invalid counts, bytes, identity and metadata.
        Outputs: No mapping, admission call or destructive data release occurs for rejected input.
        """
        invalid = [([], 1), (resident_fixture(), True), (resident_fixture(), 0), (resident_fixture(), 11)]
        for field, value in (("data", b""), ("data", bytearray(b"x")), ("bytes", 1), ("sha256", "a" * 64)):
            files = resident_fixture()
            files[0][field] = value
            invalid.append((files, 1))
        for files, runs in invalid:
            with (
                self.subTest(runs=runs, files=files),
                ExitStack() as stack,
                mock.patch.object(ipc, "SharedMemory") as mapping,
                self.assertRaises(ValueError),
            ):
                ipc.prepare_session(
                    stack, files, runs, mock.Mock(side_effect=AssertionError("admission ran too early"))
                )
            mapping.assert_not_called()
            self.assertTrue(all("data" in member for member in files))
        with (
            ExitStack() as stack,
            mock.patch.object(ipc, "MAX_MANIFEST", 1),
            mock.patch.object(ipc, "SharedMemory") as mapping,
            self.assertRaisesRegex(ValueError, "RAM exchange bounds"),
        ):
            ipc.prepare_session(stack, resident_fixture(), 1, lambda _: self.fail("invalid manifest reached admission"))
        mapping.assert_not_called()

    def test_mutex_failures_preserve_ownership_and_close_only_opened_handles(self) -> None:
        """Purpose: Fail closed on native mutex errors. Inputs: Controlled failed open/wait/create API results.
        Outputs: Correct release/close ownership and no retained mappings after failed session construction.
        """
        with (
            mock.patch.object(ipc, "os", SimpleNamespace(name="posix")),
            self.assertRaisesRegex(RuntimeError, "Windows"),
        ):
            ipc.mutex_api()
        for handle, status in ((0, 0), (19, 0xFFFFFFFF), (19, 1)):
            library = SimpleNamespace(
                OpenMutexW=mock.Mock(return_value=handle),
                WaitForSingleObject=mock.Mock(return_value=status),
                ReleaseMutex=mock.Mock(),
                CloseHandle=mock.Mock(),
            )
            with (
                self.subTest(handle=handle, status=status),
                mock.patch.object(ipc, "mutex_api", return_value=library),
                self.assertRaises(OSError),
                ipc.exclusive_writer("private-test-mutex"),
            ):
                self.fail("native failure admitted a writer")
            library.ReleaseMutex.assert_not_called()
            self.assertEqual(library.CloseHandle.call_args_list, [mock.call(handle)] if handle else [])
        names = []
        original_mapping = ipc.SharedMemory

        # Purpose: Retain identities of real tiny mappings for post-failure lifetime assertions.
        # Inputs: Production constructor arguments. Outputs: Real mapping with its name recorded.
        def mapping(*args, **kwargs):
            value = original_mapping(*args, **kwargs)
            names.append(value.name)
            return value

        library = SimpleNamespace(CreateMutexW=mock.Mock(return_value=0), CloseHandle=mock.Mock())
        files = resident_fixture()
        with (
            mock.patch.object(ipc, "SharedMemory", side_effect=mapping),
            mock.patch.object(ipc, "mutex_api", return_value=library),
            self.assertRaises(OSError),
            ExitStack() as stack,
        ):
            ipc.prepare_session(stack, files, 1, corpus.admit_memory)
        self.assertTrue(all("data" in member for member in files))
        for name in names:
            with self.assertRaises(FileNotFoundError):
                original_mapping(name=name, create=False)
        library.CloseHandle.assert_not_called()

    def test_mapping_extents_are_checked_before_payload_views(self) -> None:
        """Purpose: Refuse descriptors larger than actual mappings. Inputs: Real tiny mappings and extent mutations.
        Outputs: All rejected views close and the original descriptor remains usable.
        """
        with ExitStack() as owner:
            descriptor = ipc.prepare_session(owner, resident_fixture(), 1, corpus.admit_memory)
            mapping = SharedMemory(name=descriptor["source"], create=False)
            owner.callback(mapping.close)
            mutations = (
                {"version": True},
                {"manifest_bytes": descriptor["source_bytes"]},
                {"result_bytes": ipc.SLOT_BYTES},
                {"results": "different"},
                {"source_bytes": mapping.size + 1},
                {"runs": 2, "result_bytes": descriptor["result_bytes"] * 2},
            )
            for changes in mutations:
                with self.subTest(changes=changes), ExitStack() as stack, self.assertRaises(ValueError):
                    ipc.open_session(stack, {**descriptor, **changes})
            with ExitStack() as stack:
                _, _, rows = ipc.open_session(stack, descriptor)
                self.assertEqual(len(rows), 2)

    def test_authenticated_manifest_structure_and_extent_are_independently_validated(self) -> None:
        """Purpose: Reject malformed inventories even when their manifest digest is correct.
        Inputs: Real tiny shared mappings and one-field manifest substitutions. Outputs: Refusal and valid retry.
        """
        with ExitStack() as owner:
            descriptor = ipc.prepare_session(owner, resident_fixture(), 1, corpus.admit_memory)
            mapping = SharedMemory(name=descriptor["source"], create=False)
            owner.callback(mapping.close)
            manifest_bytes = bytes(mapping.buf[: descriptor["manifest_bytes"]])
            original = json.loads(manifest_bytes)
            payload = bytes(mapping.buf[descriptor["manifest_bytes"] : descriptor["source_bytes"]])
            mutations = [None, original[:1]]
            for index, field, value in (
                (0, "bytes", True),
                (0, "bytes", 0),
                (0, "offset", 1),
                (0, "name", ""),
                (1, "name", original[0]["name"]),
                (0, "sha256", "g" * 64),
                (1, "bytes", len(payload) + 1),
                (1, "bytes", original[1]["bytes"] - 1),
            ):
                changed = json.loads(manifest_bytes)
                changed[index][field] = value
                mutations.append(changed)
            for rows in [*mutations, original]:
                manifest = json.dumps(rows, separators=(",", ":")).encode()
                current = {
                    **descriptor,
                    "manifest_bytes": len(manifest),
                    "source_bytes": len(manifest) + len(payload),
                    "manifest_sha256": hashlib.sha256(manifest).hexdigest(),
                }
                mapping.buf[: len(manifest)] = manifest
                mapping.buf[len(manifest) : current["source_bytes"]] = payload
                with self.subTest(rows=rows), ExitStack() as stack:
                    if rows != original:
                        with self.assertRaises(ValueError):
                            ipc.open_session(stack, current)
                    else:
                        source, _, observed = ipc.open_session(stack, current)
                        self.assertTrue(source.readonly)
                        self.assertEqual(observed, original)
                        self.assertEqual(bytes(source[len(manifest) :]), payload)

    def test_native_measurement_lease_blocks_writes_and_unwinds_partial_acquisition(self) -> None:
        """Purpose: Protect exact benchmark inputs against replacement. Inputs: Private native/tool byte fixtures.
        Outputs: Real Windows read leases deny writes/deletes, then release every acquired handle on success or failure.
        """
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            names = (
                "build/Release/flitzzip_cli.exe",
                "build/native-build.lock",
                "build/native-build-receipt.json",
                "build/native-build-transaction.json",
                "build/CMakeCache.txt",
                "tools/neutron_corpus_benchmark.py",
                "tools/neutron_corpus_ipc.py",
                "tools/bootstrap.ps1",
                "out/benchmarks/hyperfine.exe",
                "mcp/flitzzip_mcp.py",
                "tools/benchmark_permissions.json",
                "docs/benchmarks/corpora/neutron-public-corpora.json",
            )
            paths = [root / name for name in names]
            for path in paths:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"private lease fixture; never executed")
            identity = {"receipt": {"outputs_sha256": {names[0]: "a" * 64}}}
            with (
                mock.patch.object(corpus, "ROOT", root),
                mock.patch.object(corpus, "COMPARISON_BOOTSTRAP", root / "tools/bootstrap.ps1"),
                mock.patch.object(corpus, "HYPERFINE", root / "out/benchmarks/hyperfine.exe"),
            ):
                with ExitStack() as stack:
                    corpus.hold_build(stack, identity)
                    for path in paths:
                        with self.subTest(path=path.name), self.assertRaises(PermissionError):
                            path.write_bytes(b"must not replace leased identity")
                        with self.assertRaises(PermissionError):
                            path.unlink()
                for path in paths:
                    path.write_bytes(b"released")
                library = ctypes.WinDLL("kernel32", use_last_error=True)
                create = library.CreateFileW
                create.argtypes = [
                    ctypes.c_wchar_p,
                    ctypes.c_ulong,
                    ctypes.c_ulong,
                    ctypes.c_void_p,
                    ctypes.c_ulong,
                    ctypes.c_ulong,
                    ctypes.c_void_p,
                ]
                create.restype = ctypes.c_void_p
                library.CloseHandle.argtypes = [ctypes.c_void_p]
                blocked = create(str(root / "tools/neutron_corpus_ipc.py"), 0x80000000, 0, None, 3, 0x80, None)
                self.assertNotEqual(blocked, ctypes.c_void_p(-1).value)
                try:
                    with self.assertRaises(PermissionError), ExitStack() as stack:
                        corpus.hold_build(stack, identity)
                    paths[0].write_bytes(b"partial acquisition was unwound")
                finally:
                    library.CloseHandle(blocked)
            for path in paths:
                path.unlink()

    def test_worker_cli_refuses_invalid_descriptor_before_native_execution(self) -> None:
        """Purpose: Check the actual private entry point. Inputs: An inherited invalid protocol version.
        Outputs: Child failure before any GPU or native consumer can start.
        """
        environment = {**os.environ, ipc.SESSION_ENV: json.dumps({"version": 2})}
        process = subprocess.run(
            [sys.executable, "-B", "-m", "tools.neutron_corpus_benchmark", "--worker"],
            cwd=corpus.ROOT,
            env=environment,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        self.assertNotEqual(process.returncode, 0)
        self.assertEqual(process.stdout, "")
        self.assertIn("Unsupported RAM corpus exchange version", process.stderr)

    def test_study_refuses_changed_lease_wrong_version_and_incomplete_results(self) -> None:
        """Purpose: Refuse stale identities and partial execution without publishing a qualified study.
        Inputs: Workflow-boundary substitutions and real tiny RAM observation slots; no GPU or network work runs.
        Outputs: Every failure stops its dependent phase and emits no successful qualification.
        """
        identity = {"inputs_sha256": "a" * 64, "receipt_sha256": "b" * 64}
        changed = {**identity, "inputs_sha256": "c" * 64}
        args = SimpleNamespace(
            corpus="Canterbury", configuration="Release", runs=1, block_size_kib=256, file_timeout=10, suite_timeout=10
        )
        for failure in ("lease", "version", "incomplete", "final identity"):
            files = resident_fixture()
            data = [member["data"] for member in files]
            observations = [identity, changed] if failure == "lease" else [identity, identity, changed]

            # Purpose: Model orchestration output using real shared slots without executing a benchmark.
            # Inputs: Version/Hyperfine role. Outputs: Exact fixture protocol only for the final-identity control.
            def launch(arguments, source, timeout, selected_failure=failure, samples=data, **kwargs):
                if "--version" in arguments:
                    return b"hyperfine 0.0.0\n" if selected_failure == "version" else b"hyperfine 1.20.0\n"
                if selected_failure == "final identity":
                    descriptor = json.loads(kwargs["env"][ipc.SESSION_ENV])
                    with ExitStack() as stack:
                        _, output, _ = ipc.open_session(stack, descriptor)
                        for slot, sample in enumerate(samples):
                            ipc.publish_observation(output, slot, protocol_fixture(sample))
                return b"fixture process summary"

            printed = io.StringIO()
            with (
                self.subTest(failure=failure),
                mock.patch.object(corpus, "require_permission"),
                mock.patch.object(corpus, "validate_current", side_effect=observations),
                mock.patch.object(corpus, "provision_hyperfine", return_value={}),
                mock.patch.object(corpus, "hold_build"),
                mock.patch.object(corpus, "verify_hyperfine", return_value="d" * 64),
                mock.patch.object(corpus, "admit_memory"),
                mock.patch.object(corpus, "download", return_value=b"fixture") as download,
                mock.patch.object(corpus, "decode_canterbury", return_value=(files, {})),
                mock.patch.object(corpus, "run_process", side_effect=launch),
                mock.patch.object(corpus.sys, "stdout", printed),
                self.assertRaises(ValueError),
            ):
                corpus.study(args)
            if failure in ("lease", "version"):
                download.assert_not_called()
            self.assertNotIn('"study_qualified": true', printed.getvalue())

    def test_cross_process_worker_and_cleanup(self) -> None:
        """Purpose: Exercise production IPC and worker twice. Inputs: Separate CPU processes. Outputs: Ordered
        complete slots.
        """
        files = resident_fixture()
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, files, 2, corpus.admit_memory)
            self.assertTrue(all("data" not in row for row in files))
            source, output, rows = ipc.open_session(stack, descriptor)
            self.assertTrue(source.readonly)
            with self.assertRaises(TypeError):
                source[0] = 1
            code = (
                "import json, os, socket; from pathlib import Path; from unittest.mock import patch; "
                "from tools import neutron_corpus_benchmark as c, neutron_corpus_ipc as i; "
                "from tools.test_neutron_corpus_benchmark import protocol_fixture; "
                "descriptor=json.loads(os.environ[i.SESSION_ENV]); "
                "with_context=patch('socket.socket', side_effect=AssertionError('IPC must not open a socket')); "
                "with_context.start(); c.run_process=lambda args,data,timeout: protocol_fixture(data); "
                "c.worker(descriptor,Path('test-only-native-fixture'),256,10)"
            )
            environment = {**os.environ, ipc.SESSION_ENV: json.dumps(descriptor)}
            for _ in range(2):
                self.assertEqual(corpus.run_process([sys.executable, "-B", "-c", code], None, 10, env=environment), b"")
            reports = list(ipc.observations(output, descriptor, files, corpus.parse_stats))
            self.assertEqual([row["index"] for row in reports], [0, 1, 0, 1])
            self.assertEqual([row["stats"]["input_bytes"] for row in reports], ["256", "4", "256", "4"])
            with (
                mock.patch.object(corpus, "run_process", side_effect=AssertionError("excess run reached native")),
                self.assertRaises(ValueError),
            ):
                corpus.worker(descriptor, corpus.ROOT / "test-only-native-fixture", 256, 10)
            self.assertEqual(len(rows), 2)
        for name in (descriptor["source"], descriptor["results"]):
            with self.assertRaises(FileNotFoundError):
                SharedMemory(name=name, create=False)

    def test_admission_before_mapping_creation(self) -> None:
        """Purpose: Reject unsafe growth before allocation. Inputs: Refused RAM admission. Outputs: No mapping is
        created.
        """
        with ExitStack() as stack, mock.patch.object(ipc, "SharedMemory") as create:
            with self.assertRaises(MemoryError):
                ipc.prepare_session(stack, resident_fixture(), 1, mock.Mock(side_effect=MemoryError("fixture")))
            create.assert_not_called()

    def test_corrupt_descriptor_and_manifest(self) -> None:
        """Purpose: Reject altered extents and metadata. Inputs: Independent descriptor/manifest mutations.
        Outputs: Fail closed.
        """
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, resident_fixture(), 1, corpus.admit_memory)
            for key, value in (
                ("source_bytes", -1),
                ("result_bytes", 1),
                ("runs", True),
                ("file_count", 2001),
                ("mutex", "other"),
                ("source", "other"),
            ):
                with self.subTest(key=key), self.assertRaises(ValueError):
                    ipc.open_session(stack, {**descriptor, key: value})
            mapping = SharedMemory(name=descriptor["source"], create=False)
            stack.callback(mapping.close)
            mapping.buf[0] ^= 1
            with self.assertRaises(ValueError):
                ipc.open_session(stack, descriptor)

    def test_slots_reject_gaps_duplicates_overflow_and_partial_runs(self) -> None:
        """Purpose: Reject incomplete or substituted results. Inputs: Slot mutations. Outputs: No partial study
        admission.
        """
        files = resident_fixture()
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, files, 1, corpus.admit_memory)
            _, output, _ = ipc.open_session(stack, descriptor)
            with self.assertRaises(ValueError):
                list(ipc.observations(output, descriptor, files, corpus.parse_stats))
            for slot, payload in ((-1, b"x"), (2, b"x"), (0, b""), (0, b"x" * (ipc.MAX_PROTOCOL + 1))):
                with self.assertRaises(ValueError):
                    ipc.publish_observation(output, slot, payload)
            ipc.publish_observation(output, 1, b"x")
            with self.assertRaises(ValueError):
                ipc.completed_slots(output)
            struct.pack_into("<I", output, ipc.SLOT_BYTES, 0)
            ipc.publish_observation(output, 0, protocol_fixture(bytes(range(256))))
            with self.assertRaises(ValueError):
                ipc.publish_observation(output, 0, b"x")
            with (
                mock.patch.object(corpus, "run_process", side_effect=AssertionError("partial run reached native")),
                self.assertRaises(ValueError),
            ):
                corpus.worker(descriptor, corpus.ROOT / "test-only-native-fixture", 256, 10)
            struct.pack_into("<I", output, 0, ipc.MAX_PROTOCOL + 1)
            with self.assertRaises(ValueError):
                ipc.completed_slots(output)

    def test_concurrent_writer_rejected(self) -> None:
        """Purpose: Prevent overlapping measured runs. Inputs: A held named mutex. Outputs: A separate worker fails
        immediately.
        """
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, resident_fixture(), 1, corpus.admit_memory)
            code = (
                "import sys; from tools.neutron_corpus_ipc import exclusive_writer; "
                "exclusive_writer(sys.argv[1]).__enter__()"
            )
            with (
                ipc.exclusive_writer(descriptor["mutex"]),
                self.assertRaisesRegex(ValueError, "Concurrent corpus workers"),
            ):
                corpus.run_process([sys.executable, "-B", "-c", code, descriptor["mutex"]], None, 10)

    def test_abandoned_writer_invalidates_study(self) -> None:
        """Purpose: Reject interrupted ownership. Inputs: Worker exits while holding the mutex. Outputs: No
        reusable study.
        """
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, resident_fixture(), 1, corpus.admit_memory)
            code = (
                "import os,sys; from tools.neutron_corpus_ipc import exclusive_writer; "
                "owner=exclusive_writer(sys.argv[1]); owner.__enter__(); os._exit(7)"
            )
            with self.assertRaises(ValueError):
                corpus.run_process([sys.executable, "-B", "-c", code, descriptor["mutex"]], None, 10)
            with self.assertRaisesRegex(ValueError, "abandoned"), ipc.exclusive_writer(descriptor["mutex"]):
                self.fail("abandoned study admitted")

    def test_changed_source_rejected_before_native(self) -> None:
        """Purpose: Bind transported bytes. Inputs: Changed mapped source. Outputs: Rejection before the native
        consumer.
        """
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, resident_fixture(), 1, corpus.admit_memory)
            mapping = SharedMemory(name=descriptor["source"], create=False)
            stack.callback(mapping.close)
            mapping.buf[descriptor["manifest_bytes"]] ^= 1
            with (
                mock.patch.object(corpus, "run_process", side_effect=AssertionError("changed bytes reached native")),
                self.assertRaisesRegex(ValueError, "identity changed"),
            ):
                corpus.worker(descriptor, corpus.ROOT / "test-only-native-fixture", 256, 10)

    def test_stale_native_receipt_refuses_before_acquisition(self) -> None:
        """Purpose: Avoid wasted corpus acquisition. Inputs: Stale native identity. Outputs: No download or child
        launch.
        """
        args = SimpleNamespace(corpus="Canterbury", configuration="Release")
        with (
            mock.patch.object(corpus, "require_permission") as permission,
            mock.patch.object(corpus, "validate_current", side_effect=ValueError("stale native fixture")),
            mock.patch.object(corpus, "download") as download,
            mock.patch.object(corpus, "run_process") as launch,
            self.assertRaisesRegex(ValueError, "stale native fixture"),
        ):
            corpus.study(args)
        self.assertEqual(
            permission.call_args_list,
            [
                mock.call("Canterbury", "execute", version=None),
                mock.call("Hyperfine", "execute", version="1.20.0"),
            ],
        )
        download.assert_not_called()
        launch.assert_not_called()

    def test_hyperfine_provisioning_evidence_and_mutation(self) -> None:
        """Purpose: Admit pins before probes. Inputs: Bootstrap receipts/mutation. Outputs: Evidence or refusal."""
        receipt = {"tool": "Hyperfine", "version": "1.20.0", "binary_sha256": "a" * 64, "archive_sha256": "b" * 64}
        with tempfile.TemporaryDirectory() as temporary:
            bootstrap = Path(temporary) / "bootstrap.ps1"
            bootstrap.write_bytes(b"reviewed bootstrap fixture")
            digest = hashlib.sha256(bootstrap.read_bytes()).hexdigest()
            with (
                mock.patch.object(corpus, "COMPARISON_BOOTSTRAP", bootstrap),
                mock.patch.object(corpus, "run_process", return_value=json.dumps(receipt).encode()) as launch,
            ):
                self.assertEqual(corpus.provision_hyperfine(), {**receipt, "bootstrap_sha256": digest})
                self.assertEqual(launch.call_args.args[0][-2:], ["-Tool", "Hyperfine"])
                self.assertNotIn("--version", launch.call_args.args[0])
            invalid = [
                [],
                {**receipt, "extra": True},
                {**receipt, "version": "different"},
                {**receipt, "binary_sha256": "a"},
            ]
            for candidate in invalid:
                with (
                    self.subTest(candidate=candidate),
                    mock.patch.object(corpus, "COMPARISON_BOOTSTRAP", bootstrap),
                    mock.patch.object(corpus, "run_process", return_value=json.dumps(candidate).encode()),
                    self.assertRaises(ValueError),
                ):
                    corpus.provision_hyperfine()

            # Purpose: Model a concurrent bootstrap edit. Inputs: Owned fixture. Outputs: Valid-looking stale receipt.
            def change(*args, **kwargs):
                bootstrap.write_bytes(b"changed bootstrap fixture")
                return json.dumps(receipt).encode()

            with (
                mock.patch.object(corpus, "COMPARISON_BOOTSTRAP", bootstrap),
                mock.patch.object(corpus, "run_process", side_effect=change),
                self.assertRaisesRegex(ValueError, "source changed"),
            ):
                corpus.provision_hyperfine()

    def test_changed_hyperfine_refuses_before_probe_or_acquisition(self) -> None:
        """Purpose: Enforce leased pins. Inputs: Changed tool/source. Outputs: Refusal before probe or acquisition."""
        args = SimpleNamespace(corpus="Canterbury", configuration="Release")
        with tempfile.TemporaryDirectory() as temporary:
            binary, bootstrap = Path(temporary) / "fixture.exe", Path(temporary) / "bootstrap.ps1"
            binary.write_bytes(b"reviewed executable fixture")
            bootstrap.write_bytes(b"reviewed bootstrap fixture")
            evidence = {
                "binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest(),
                "bootstrap_sha256": hashlib.sha256(bootstrap.read_bytes()).hexdigest(),
            }
            for key in evidence:
                with (
                    self.subTest(changed=key),
                    mock.patch.object(corpus, "require_permission") as permission,
                    mock.patch.object(corpus, "HYPERFINE", binary),
                    mock.patch.object(corpus, "COMPARISON_BOOTSTRAP", bootstrap),
                    mock.patch.object(corpus, "provision_hyperfine", return_value={**evidence, key: "c" * 64}),
                    mock.patch.object(corpus, "validate_current", return_value={"fixture": "unchanged"}),
                    mock.patch.object(corpus, "hold_build"),
                    mock.patch.object(corpus, "download") as download,
                    mock.patch.object(corpus, "run_process") as launch,
                    self.assertRaisesRegex(ValueError, "identity changed"),
                ):
                    corpus.study(args)
                self.assertEqual(
                    permission.call_args_list,
                    [
                        mock.call("Canterbury", "execute", version=None),
                        mock.call("Hyperfine", "execute", version="1.20.0"),
                    ],
                )
                download.assert_not_called()
                launch.assert_not_called()

    def test_partial_reports_remain_visible_and_unqualified(self) -> None:
        """Purpose: Preserve failed-study evidence. Inputs: One completed slot. Outputs: Original protocol and
        partial totals.
        """
        files = resident_fixture()
        with ExitStack() as stack:
            descriptor = ipc.prepare_session(stack, files, 1, corpus.admit_memory)
            _, output, _ = ipc.open_session(stack, descriptor)
            protocol = protocol_fixture(bytes(range(256)))
            ipc.publish_observation(output, 0, protocol)
            printed = io.StringIO()
            with mock.patch.object(corpus.sys, "stdout", printed):
                count, totals = corpus.emit_observations(output, descriptor, files)
            row = json.loads(printed.getvalue())
            self.assertEqual(row["protocol"], protocol.decode("ascii"))
            self.assertFalse(row["study_qualified"])
            self.assertEqual((count, totals[0]["input_bytes"], totals[0]["archive_bytes"]), (1, 256, 365))

    # Purpose: Retain successful timing-tool diagnostics without converting them into a timing qualification.
    # Inputs: A complete mocked study over tiny RAM fixtures and arbitrary diagnostic bytes; no GPU/network work.
    # Outputs: All observations qualify for size, exact stderr survives, and timing remains explicitly unqualified.
    def test_complete_study_retains_diagnostics(self) -> None:
        files, diagnostic = resident_fixture(), bytes(range(256))
        source_bytes = [member["data"] for member in files]
        executable = mock.Mock()
        executable.open.return_value = io.BytesIO(b"reviewed executable fixture")
        identity = {"inputs_sha256": "a" * 64, "receipt_sha256": "b" * 64}
        provisioning = {
            "binary_sha256": hashlib.sha256(b"reviewed executable fixture").hexdigest(),
            "bootstrap_sha256": hashlib.sha256(corpus.COMPARISON_BOOTSTRAP.read_bytes()).hexdigest(),
        }
        args = SimpleNamespace(
            corpus="Canterbury",
            configuration="Release",
            runs=1,
            block_size_kib=256,
            file_timeout=10,
            suite_timeout=10,
        )

        # Purpose: Fill the real RAM observation transport. Inputs: Controller launch role. Outputs: Fixture telemetry.
        def launch(arguments, data, timeout, **kwargs):
            self.assertIsNone(data)
            if "--version" in arguments:
                self.assertNotIn("successful_stderr", kwargs)
                return b"hyperfine 1.20.0\n"
            kwargs["successful_stderr"].append(diagnostic)
            descriptor = json.loads(kwargs["env"][ipc.SESSION_ENV])
            with ExitStack() as stack:
                _, output, _ = ipc.open_session(stack, descriptor)
                for index, member_bytes in enumerate(source_bytes):
                    ipc.publish_observation(output, index, protocol_fixture(member_bytes))
            return b"successful timing fixture"

        printed = io.StringIO()
        with (
            mock.patch.object(corpus, "require_permission"),
            mock.patch.object(corpus, "validate_current", return_value=identity),
            mock.patch.object(corpus, "provision_hyperfine", return_value=provisioning),
            mock.patch.object(corpus, "hold_build"),
            mock.patch.object(corpus, "HYPERFINE", executable),
            mock.patch.object(corpus, "admit_memory"),
            mock.patch.object(corpus, "download", return_value=b"archive fixture"),
            mock.patch.object(corpus, "decode_canterbury", return_value=(files, {})),
            mock.patch.object(corpus, "run_process", side_effect=launch),
            mock.patch.object(corpus.sys, "stdout", printed),
        ):
            corpus.study(args)
        summary = json.loads(printed.getvalue().splitlines()[-1])
        self.assertTrue(summary["study_qualified"])
        self.assertFalse(summary["timing_qualified"])
        self.assertEqual(summary["observation_count"], len(files))
        self.assertEqual(summary["hyperfine_provisioning"], provisioning)
        self.assertEqual(base64.b64decode(summary["hyperfine_stderr_base64"]), diagnostic)
        self.assertEqual(summary["hyperfine_stderr_sha256"], hashlib.sha256(diagnostic).hexdigest())

    def test_child_descendant_cannot_outlive_root(self) -> None:
        """Purpose: Guard cleanup after root exit. Inputs: A root spawning a sleeping child. Outputs: Terminated
        exit status.
        """
        code = (
            "import subprocess,sys; p=subprocess.Popen([sys.executable,'-B','-c','import time; time.sleep(30)']); "
            "print(p.pid,flush=True)"
        )
        child_id = int(corpus.run_process([sys.executable, "-B", "-c", code], None, 10))
        library = ctypes.WinDLL("kernel32", use_last_error=True)
        library.OpenProcess.argtypes = [ctypes.c_ulong, ctypes.c_int, ctypes.c_ulong]
        library.OpenProcess.restype = ctypes.c_void_p
        handle = library.OpenProcess(0x00100000, False, child_id)
        if handle:
            try:
                # Job accounting reaches zero after termination; final kernel-handle signalling can follow shortly.
                self.assertEqual(ipc.mutex_api().WaitForSingleObject(handle, 5000), 0)
            finally:
                ipc.mutex_api().CloseHandle(handle)


if __name__ == "__main__":
    unittest.main()
