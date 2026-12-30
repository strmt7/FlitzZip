"""First-party inert observation of the existing active Linux Semgrep wheel.

The fixed outer owns the exact held inputs, output and sealed source archive.
This module is normally imported from that archive under the outer permanent
no-write-open audit. No supplier import/exec, install, scanner or activation.
Only newly authored owner-original expression is designated under the existing
Flitz noncommercial notice. Existing third-party and historical grants remain.
"""

from __future__ import annotations

import json
import os
import re
import time
import unittest

import semgrep_active_wcmatch_qualification as q
import semgrep_active_wcmatch_qualification_pure_tests as tests

MIB = 1024 * 1024
CAP = 512 * MIB
READ_CAP = 4096 * (46 + 1024)
MODULE = "semgrep_active_wcmatch_qualification"
TEST = "semgrep_active_wcmatch_qualification_pure_tests"
SOURCE = (
    (
        "tools/semgrep_active_wcmatch_qualification.py",
        33093,
        "d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d",
    ),
    (
        "tools/semgrep_active_wcmatch_qualification_pure_tests.py",
        27918,
        "65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db",
    ),
    (
        ".github/requirements/semgrep-distribution.json",
        1409,
        "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
    ),
    ("tools/semgrep_distribution.py", 12625, "6091fc7fa0c2355d46e186893aa3d74f80290fce371e3c90314f4675272fab2b"),
    (
        ".github/requirements/requirements-semgrep-linux.txt",
        80779,
        "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49",
    ),
    (
        ".github/requirements/semgrep-security3-upstream-LICENSE.txt",
        26526,
        "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331",
    ),
)
ACTIVE = (
    "semgrep-1.185.0+flitzzip.security1-"
    "cp310.cp311.cp312.cp313.cp314.py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl"
)
ACTIVE_SHA = "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab"
CANDIDATE = "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl"
ACTIVE_RECEIPT_KEYS = frozenset({"manifest_sha256", "target", "source", "output", "sha256"})
SOURCE_PIN_KEYS = frozenset({"filename", "url", "bytes", "sha256", "derived_sha256"})
CANDIDATE_KEYS = frozenset(
    {
        "candidate_filename",
        "candidate_bytes",
        "members",
        "unchanged_members",
        "edited_metadata_members",
        "added_notice_members",
        "publisher_notice_bytes",
        "publisher_notice_sha256",
        "engine_bytes",
        "engine_record_digest",
        "engine_mode",
        "candidate_sha256",
        "source_bytes",
        "source_sha256",
        "wcmatch",
        "bracex",
        "target_python",
        "supplier_execution",
        "install",
        "activation",
        "successor",
    }
)
NAMES = (
    "test_exact_metadata_engine_and_all_unchanged_member_parity",
    "test_crlf_metadata_preserved_without_rewriting_description",
    "test_production_exact_active_hash_gate_refuses_synthetic",
    "test_fresh_distinct_output_gate",
    "test_wrong_version_and_requires_python",
    "test_missing_duplicate_or_second_wcmatch_requirement",
    "test_wheel_tag_missing_duplicate_unknown_or_layout",
    "test_wrong_metadata_name_and_repeated_python_header",
    "test_required_engine_and_notice",
    "test_member_alias_traversal_and_foreign_dist_info",
    "test_nonordinary_member_permissions",
    "test_exact_publisher_notice_repair_requires_version_and_full_license",
    "test_exact_publisher_spread_namespace_and_inverse_member_map",
    "test_spread_foreign_schemes_alias_mix_and_wrong_root_refused",
    "test_finite_field_zero_path_classes",
    "test_nonstored_or_archive_comment_refused",
    "test_complete_record_digest_extent_self_and_order",
    "test_physical_prefix_suffix_and_local_header_disagree",
    "test_predicted_extent_and_structural_bound",
)


class Hold(ValueError):
    """Fixed typed source refusal."""


def need(ok):
    if not ok:
        raise Hold()


def live(deadline):
    need(time.monotonic() < deadline)


class GuardedStream:
    """Borrowed ZIP stream. Shared owner sticky precedes every operation.

    The holder exposes only exact raw-slot operations. ZIP archive/member
    context managers do not own the underlying slot. Their close/finalizers
    may attempt IO; they are refused before touching a sticky owner.
    """

    def __init__(self, held, deadline):
        self.held = held
        self.stream = held.stream
        self.deadline = deadline
        self._gate()

    def _gate(self):
        self.held.guard()
        live(self.deadline)

    def tell(self):
        self._gate()
        result = self.stream.tell()
        need(type(result) is int and 0 <= result <= CAP)
        return result

    def seek(self, offset, whence=os.SEEK_SET):
        self._gate()
        need(
            type(offset) is int
            and -CAP <= offset <= CAP
            and type(whence) is int
            and whence in (os.SEEK_SET, os.SEEK_CUR, os.SEEK_END)
        )
        result = self.stream.seek(offset, whence)
        need(type(result) is int and 0 <= result <= CAP)
        return result

    def read(self, count=-1):
        self._gate()
        need(type(count) is int and -1 <= count <= READ_CAP)
        if count == -1:
            count = self.held.extent() - self.tell()
            need(0 <= count <= READ_CAP)
        data = self.stream.read(count)
        need(type(data) is bytes and len(data) <= count)
        self._gate()
        return data

    def write(self, data):
        self._gate()
        need(self.held.output is True and type(data) in (bytes, bytearray, memoryview))
        value = memoryview(data)
        need(value.c_contiguous and 0 <= value.nbytes <= READ_CAP and self.tell() <= CAP - value.nbytes)
        written = self.stream.write(data)
        need(type(written) is int and written == value.nbytes)
        self._gate()
        return written

    def flush(self):
        self._gate()
        need(self.stream.flush() is None)
        self._gate()

    def seekable(self):
        self._gate()
        return True

    def readable(self):
        self._gate()
        return True

    def writable(self):
        self._gate()
        need(type(self.held.output) is bool)
        return self.held.output


def strict_object(pairs):
    result = {}
    for key, value in pairs:
        need(type(key) is str and key not in result)
        result[key] = value
    return result


def decode_json(body):
    need(type(body) is bytes and 0 < len(body) <= 4096)
    return json.loads(body.decode("utf-8", "strict"), object_pairs_hook=strict_object)


def pure_controls(publisher_notice):
    need(q.publisher_notice_identity(publisher_notice))
    cls = tests.ActiveMinimalDerivativeControls
    need(tests.q is q and set(NAMES) == {name for name in dir(cls) if name.startswith("test_")})
    cases = [cls(name) for name in NAMES]
    for case in cases:
        case.publisher_notice = publisher_notice
    suite = unittest.TestSuite(cases)
    result = unittest.TestResult()
    suite.run(result)
    need(
        result.wasSuccessful()
        and result.testsRun == len(NAMES)
        and not result.skipped
        and not result.expectedFailures
        and not result.unexpectedSuccesses
    )
    return len(NAMES)


def verify_producer(manifest, receipt):
    recipe = decode_json(manifest)
    need(
        type(recipe) is dict
        and set(recipe) == {"schema", "upstream_version", "version", "mcp_before", "mcp_after", "advisory", "wheels"}
        and recipe["version"] == "1.185.0+flitzzip.security1"
        and type(recipe["wheels"]) is dict
        and set(recipe["wheels"]) == {"linux", "windows"}
    )
    pin = recipe["wheels"]["linux"]
    need(
        type(pin) is dict
        and set(pin) == SOURCE_PIN_KEYS
        and pin["derived_sha256"] == ACTIVE_SHA
        and type(pin["bytes"]) is int
        and pin["bytes"] == 72302138
    )
    actual = decode_json(receipt)
    need(
        type(actual) is dict
        and set(actual) == ACTIVE_RECEIPT_KEYS
        and actual["target"] == "linux"
        and actual["source"] == pin
        and actual["manifest_sha256"] == SOURCE[2][2]
        and actual["output"] == ACTIVE
        and actual["sha256"] == ACTIVE_SHA
    )


def verify_candidate(row, input_extent, output_extent):
    need(type(row) is dict and set(row) == CANDIDATE_KEYS)
    for key in (
        "candidate_bytes",
        "members",
        "unchanged_members",
        "edited_metadata_members",
        "added_notice_members",
        "publisher_notice_bytes",
        "engine_bytes",
        "engine_mode",
        "source_bytes",
    ):
        need(type(row[key]) is int)
    need(
        row["candidate_filename"] == CANDIDATE
        and row["candidate_bytes"] == output_extent
        and 0 < output_extent <= CAP
        and row["source_bytes"] == input_extent
        and row["source_sha256"] == ACTIVE_SHA
        and 4 < row["members"] <= 4096
        and row["edited_metadata_members"] == 3
        and row["added_notice_members"] == 1
        and row["publisher_notice_bytes"] == q.PUBLISHER_NOTICE_BYTES
        and row["publisher_notice_sha256"] == q.PUBLISHER_NOTICE_SHA256
        and row["unchanged_members"] + 4 == row["members"]
        and 0 < row["engine_bytes"] <= CAP
        and row["engine_mode"] == 0o100755
        and re.fullmatch(r"sha256=[A-Za-z0-9_-]{43}", row["engine_record_digest"])
        and re.fullmatch(r"[0-9a-f]{64}", row["candidate_sha256"])
        and row["wcmatch"] == "13.0.2"
        and row["bracex"] == "3.4"
        and row["target_python"] == "3.14.8"
        and all(row[x] == "NO" for x in ("supplier_execution", "install", "activation", "successor"))
    )


def observe_candidate(active, candidate, publisher_notice, deadline):
    """Use only the outer's two exact borrowed held objects; never close either."""
    need(active is not candidate and not active.output and candidate.output)
    need(active.initial[:2] != candidate.initial[:2] and candidate.initial[6] == 0)
    active.repeat(active.initial)
    candidate.repeat(candidate.initial)
    row = q.derive_exact_active(
        GuardedStream(active, deadline),
        GuardedStream(candidate, deadline),
        active.initial[6],
        publisher_notice,
    )
    candidate.stream.flush()
    out_mark = candidate.verify_identity()
    verify_candidate(row, active.initial[6], out_mark[6])
    actual, _ = candidate.digest(out_mark, deadline)
    need(actual == row["candidate_sha256"])
    return row, out_mark
