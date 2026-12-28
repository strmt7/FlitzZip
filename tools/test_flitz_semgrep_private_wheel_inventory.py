"""Synthetic no-filesystem/no-network contracts for the fixed inert wheel inventory."""

from __future__ import annotations

import base64
import hashlib
import struct
import time
import unittest
import zlib
from unittest.mock import patch

from tools import flitz_semgrep_private_wheel_inventory as inventory

INFO = "fixture-1.0.dist-info"
NAME = "fixture-1.0-py3-none-any.whl"
RECORD = INFO + "/RECORD"
META = INFO + "/METADATA"
WHEEL = INFO + "/WHEEL"
NOTICE = INFO + "/licenses/LICENSE"
DATA = "fixture/module.py"
WHEEL_BODY = b"Wheel-Version: 1.0\nRoot-Is-Purelib: true\nTag: py3-none-any\n"

FIXED_PUBLIC = (
    (
        "annotated_types-0.8.0-py3-none-any.whl",
        13427,
        "f072f4d804ea359e4eaf198b1af7a8b0943881a87f31bb764f8bf219bb9419e0",
    ),
    ("anyio-4.16.0-py3-none-any.whl", 134521, "c66ae634e0b8228396b801741beb3294326d4b6102f7bba4041c0dfb58c29026"),
    ("attrs-26.1.0-py3-none-any.whl", 67548, "c647aa4a12dfbad9333ca4e71fe62ddc36f4e63b2d260a37a8b83d2f043ac309"),
    ("boltons-21.0.0-py2.py3-none-any.whl", 193723, "b9bb7b58b2b420bbe11a6025fdef6d3e5edc9f76a42fb467afe7ca212ef9948b"),
    ("bracex-3.2.2-py3-none-any.whl", 14151, "284d59c4656e5a0421ff691402074bd5847049d50410535764a2c522a47095bc"),
    ("certifi-2026.10.23-py3-none-any.whl", 135082, "e9b54de76e530bb6cf0ccd036787103acb58fd42ba930ea8bf948ddbaa2f61d1"),
    (
        "cffi-2.1.1-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.whl",
        221525,
        "b0431303acaea1089ad4b3e9ce4e6518193def1118d4073ca848635ee4ea2e96",
    ),
    (
        "charset_normalizer-3.5.2-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl",
        255056,
        "34276fd796040bf0993ab33a369aa572e6979c7aab225a88893667ad8eac8f7a",
    ),
    ("click-8.4.2-py3-none-any.whl", 119243, "e6f9f66136c816745b9d65817da91d61d957fb16e02e4dcd0552553c5a197b76"),
    (
        "click_option_group-0.5.9-py3-none-any.whl",
        11553,
        "ad2599248bd373e2e19bec5407967c3eec1d0d4fc4a5e77b08a0481e75991080",
    ),
    ("colorama-0.4.6-py2.py3-none-any.whl", 25335, "4f1d9991f5acc0ca119f9d443620b77f9d6b33703e51011c16baf57afb285fc6"),
    (
        "cryptography-50.0.2-cp311-abi3-manylinux_2_34_x86_64.whl",
        4752576,
        "9dab55f57c74c3cad24c323bacbbd04be4705ba6eb0d92e920b1fc4837ed5079",
    ),
    (
        "exceptiongroup-1.2.2-py3-none-any.whl",
        16453,
        "3111b9d131c238bec2f8f516e123e14ba243563fb135d3fe885990585aa7795b",
    ),
    ("face-26.0.1-py3-none-any.whl", 57572, "ab0a83c37c9789dce658a67a9a80eafaa113c9ec37c5a9d950ff5480542a062d"),
    ("glom-25.12.0-py3-none-any.whl", 103295, "b9f21e77f71a6576a43864e85066b8cc3f0f778d0d50961563f8981377a6dcb1"),
    (
        "googleapis_common_protos-1.76.0-py3-none-any.whl",
        307707,
        "59e13344a9f3651aa201a03e2bee815a3bf43a4baf1f9ff8a9b62a840ce25fac",
    ),
    ("h11-0.16.0-py3-none-any.whl", 37515, "63cf8bbe7522de3bf65932fda1d9c2772064ffb3dae62d55932da54b31cb6c86"),
    ("httpcore-1.0.9-py3-none-any.whl", 78784, "2d400746a40668fc9dec9810239072b40b4484b640a8c38fd654a024c7a1bf55"),
    ("httpx-0.28.1-py3-none-any.whl", 73517, "d909fcccc110f8c7faf814ca82a9a4d816bc5a6dbfea25d6591d6985b8ba59ad"),
    ("httpx_sse-0.4.3-py3-none-any.whl", 8960, "0ac1c9fe3c0afad2e0ebb25a934a59f4c7823b60792691f779fad2c5568830fc"),
    ("idna-3.20-py3-none-any.whl", 69583, "ab7ae7122974553370f0bdb919e1a960b2cd1bc1ef0276416d896db81c14582c"),
    ("jsonschema-4.25.1-py3-none-any.whl", 90040, "3fba0169e345c7175110351d456342c364814cfcf3b964ba4587f22915230a63"),
    (
        "jsonschema_specifications-2025.9.1-py3-none-any.whl",
        18437,
        "98802fee3a11ee76ecaca44429fda8a41bff98b00a0f2838151b113f210cc6fe",
    ),
    (
        "markdown_it_py-4.3.0-py3-none-any.whl",
        96951,
        "7aa1511a46c39138de78d9eba92ce47e63124d8003fc98b3a351909e04239efa",
    ),
    ("mcp-1.30.0-py3-none-any.whl", 234581, "666edb5009503e1047c9d60346a756f94b261f05cc2625f23d41c728ffc484d0"),
    ("mdurl-0.1.2-py3-none-any.whl", 9979, "84008a41e51615a49fc9966191ff91509e3c40b939176e643fd50a5c2196b8f8"),
    (
        "opentelemetry_api-1.45.2-py3-none-any.whl",
        60335,
        "2cbd737377e710ee740d261c94e93fa0f08e6d037c18f17513cc0a2d94479a34",
    ),
    (
        "opentelemetry_exporter_http_transport-0.66b2-py3-none-any.whl",
        12154,
        "fd5f5b490c099acda1cd7b909d5e8981436bf18cc8c6098d302d114c271720e9",
    ),
    (
        "opentelemetry_exporter_otlp_common-0.66b2-py3-none-any.whl",
        12385,
        "ace86efb75489f925f1ef809856ae5f0c7db534e4afdc624530222228b1236a5",
    ),
    (
        "opentelemetry_exporter_otlp_proto_common-1.45.2-py3-none-any.whl",
        15392,
        "af483b24217028892f017096731b794b196b785025d2e6808874720fd0b05a80",
    ),
    (
        "opentelemetry_exporter_otlp_proto_http-1.45.2-py3-none-any.whl",
        22180,
        "6e4d025138829d0ee57946930c2ccad6491ad4d92a958e9c7eea69278fe60cfc",
    ),
    (
        "opentelemetry_instrumentation-0.66b2-py3-none-any.whl",
        36902,
        "fa9ccfdab147a14af8107d19ef0a7b5015675273c5adced7a1fc38f28b42ec4c",
    ),
    (
        "opentelemetry_instrumentation_requests-0.66b2-py3-none-any.whl",
        13322,
        "b0ba903a0bd7ebb234c8b32d3d957efc4061ba8571916558dc3f3dcdabb5e5e1",
    ),
    (
        "opentelemetry_instrumentation_threading-0.66b2-py3-none-any.whl",
        8491,
        "647480ef889595d577fea66d0cfcec395cf5d89888bbe05ca9919355797c85a3",
    ),
    (
        "opentelemetry_proto-1.45.2-py3-none-any.whl",
        72484,
        "03a7ca1b43f89fd5b965d5975902bb2515c0c86e2428b456836e9a6149c6235a",
    ),
    (
        "opentelemetry_sdk-1.45.2-py3-none-any.whl",
        141756,
        "ff974ea70ee4f1d51e2ec152db37c2b626c7bf82bb3f7d86114fd8704e7199c6",
    ),
    (
        "opentelemetry_semantic_conventions-0.66b2-py3-none-any.whl",
        206280,
        "4cbe61e5f9275d57ab31708446e7938ef4291ebbe6a7fca6f7a629c5acae87d8",
    ),
    (
        "opentelemetry_util_http-0.66b2-py3-none-any.whl",
        8383,
        "c4bb5d6744e60353bcaa3e325bc529a1515346b51cb4d9c8e5b730579337e06d",
    ),
    ("packaging-26.3-py3-none-any.whl", 129956, "d7193f7c8e4e93f444fde0262bf90af30e16fa0ad0ad44cb553c87339b23cd1c"),
    ("peewee-3.19.0-py3-none-any.whl", 411885, "de220b94766e6008c466e00ce4ba5299b9a832117d9eb36d45d0062f3cfd7417"),
    (
        "protobuf-7.36.2-cp310-abi3-manylinux2014_x86_64.whl",
        343223,
        "89f23aa53c24553a2416fd4fd1ec06f74fa42b14b546d8883128813f775bbfd2",
    ),
    ("pycparser-3.12-py3-none-any.whl", 62600, "a076f3f489b39b43ed13563a1dafe42447445bec2e294154ec5c57fcdda4c85e"),
    ("pydantic-2.14.3-py3-none-any.whl", 494071, "3f7b347782ab7e4cf4c798496ae3a82787d9f21ec12676a9c564355eeef8daa8"),
    (
        "pydantic_core-2.50.4-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.whl",
        2265388,
        "f1d62fb172db35c6478c9323da34ff37d1f3d37d7d44337a9d94ba8c583e5730",
    ),
    (
        "pydantic_settings-2.16.2-py3-none-any.whl",
        81994,
        "8d523e5c129b097686bde019bd6109bff53f4c8c3f63f1ddf9933ffa42e5ab4f",
    ),
    ("pygments-2.21.0-py3-none-any.whl", 1250147, "2363c69b61c4a97c838da3b130dcd6468f4848992b21a82f2a63ec34377137d9"),
    ("pyjwt-2.15.1-py3-none-any.whl", 33860, "42d59d631f7768a1028a64c7ff581a9bf7519804daf91fc5b6c56e30eec5e193"),
    ("python_dotenv-1.2.4-py3-none-any.whl", 23266, "42269a8a5b3fd54ffa6f3d84b18abed50064717576b4ecf03dc4a55d8aa04fdc"),
    (
        "python_multipart-0.0.33-py3-none-any.whl",
        32253,
        "8f16c07b36add9da6b2ee87d3efcaf0a45a6de9c3d0a5dd94e9ccf7675a7bc45",
    ),
    ("referencing-0.37.0-py3-none-any.whl", 26766, "381329a9f99628c9069361716891d34ad94af76e461dcb0335825aecc7692231"),
    ("requests-2.34.2-py3-none-any.whl", 73075, "2a0d60c172f83ac6ab31e4554906c0f3b3588d37b5cb939b1c061f4907e278e0"),
    ("rich-15.0.0-py3-none-any.whl", 310654, "33bd4ef74232fb73fe9279a257718407f169c09b78a87ad3d296f548e27de0bb"),
    (
        "rpds_py-2026.9.1-cp314-cp314-manylinux_2_17_x86_64.manylinux2014_x86_64.whl",
        371623,
        "eac2f5dbafd585dfe31f86a23ebf0d3ba480a9d49ebc87947267b5608d4ea0cd",
    ),
    ("ruamel_yaml-0.19.1-py3-none-any.whl", 118102, "27592957fedf6e0b62f281e96effd28043345e0e66001f97683aa9a40c667c93"),
    (
        "ruamel_yaml_clib-0.2.15-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl",
        778249,
        "2812ff359ec1f30129b62372e5f22a52936fac13d5d21e70373dbca5d64bb97c",
    ),
    (
        "semantic_version-2.10.0-py2.py3-none-any.whl",
        15552,
        "de78a3b8e0feda74cabc54aab2da702113e33ac9d9eb9d2389bcf1f58b7d9177",
    ),
    ("sse_starlette-3.7.0-py3-none-any.whl", 18432, "f1d3136caa12d129284fca3d2ded79bc9af943320b6472712955fea52a6d3eea"),
    ("starlette-1.10.0-py3-none-any.whl", 80571, "478c0ab3b4ced6e82719849c118fa406f0278a3499c1a898cd15cd31bdc38ce4"),
    ("structlog-26.1.0-py3-none-any.whl", 73764, "e081a26d6c373e6d201eca24eede26d8ffab07f88f477822e679183428d3d91e"),
    (
        "tomli-2.4.1-cp314-cp314-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl",
        252084,
        "01f520d4f53ef97964a240a035ec2a869fe1a37dde002b57ebc4417a27ccd853",
    ),
    (
        "typing_extensions-4.16.0-py3-none-any.whl",
        45571,
        "481caa481374e813c1b176ada14e97f1f67a4539ce9cfeb3f350d78d6370c2e8",
    ),
    (
        "typing_inspection-0.4.5-py3-none-any.whl",
        14874,
        "bc210535442b39e1bf2805e0c7a17dfd6a4ace760c84c7f7d16245d23a6b1c39",
    ),
    ("urllib3-2.8.0-py3-none-any.whl", 135717, "0cf3cae568d36aa9576b28dfb35f11328f1cb974ca7647d9475ebb86c75ac6e3"),
    ("uvicorn-0.54.0-py3-none-any.whl", 87427, "505bdb0f318731d45f1f712071fc781a8981f6847a31c902c9f5e652d4f67faf"),
    ("wcmatch-8.5.2-py3-none-any.whl", 39397, "17d3ad3758f9d0b5b4dedc770b65420d4dac62e680229c287bf24c9db856a478"),
    (
        "wrapt-2.5.2-cp314-cp314-manylinux1_x86_64.manylinux_2_28_x86_64.manylinux_2_5_x86_64.whl",
        251681,
        "59b7e6d1dea7c3f38bab21954f587499c27c16ea537058eee4add6e4da1780ea",
    ),
    ("bracex-3.4-py3-none-any.whl", 15320, "75f1957b8ce1f673f3d39adcf2706436a8e8a380b631fdf3f4485fe25623f86f"),
    ("wcmatch-13.0.2-py3-none-any.whl", 59556, "e1ec0c2dd63ac766fdc8cedcc20786cb76593bdb7f6051665e756a07ef6d5cf9"),
)


def metadata(version="2.4", declared="LICENSE", name="fixture", release="1.0"):
    body = f"Metadata-Version: {version}\nName: {name}\nVersion: {release}\n"
    if declared is not None:
        body += "License-File: " + declared + "\n"
    body += "License-Expression: MIT\nRequires-Dist: fixture-dependency>=1\n\nSynthetic description.\n"
    return body.encode("ascii")


def row(name, body, **options):
    return {"name": name, "body": body, **options}


def digest(raw, algorithm):
    return algorithm + "=" + base64.urlsafe_b64encode(hashlib.new(algorithm, raw).digest()).rstrip(b"=").decode("ascii")


def record_for(rows, algorithms=None, *, end=b"\n"):
    algorithms = algorithms or {}
    result = []
    for item in rows:
        path, body = item["name"], item["body"]
        if path.endswith("/"):
            continue
        token = digest(body, algorithms.get(path, "sha256"))
        result.append(f"{path},{token},{len(body)}".encode("ascii"))
    result.append((RECORD + ",,").encode("ascii"))
    return b"\n".join(result) + end


def fixture_rows(meta=None, wheel=None, notice=NOTICE, directory=False, algorithms=None):
    rows = [
        row(DATA, b"synthetic module data\n" * 10000, method=8),
        row(META, metadata() if meta is None else meta),
        row(WHEEL, WHEEL_BODY if wheel is None else wheel),
    ]
    if notice is not None:
        rows.append(row(notice, b"own synthetic notice\n"))
    if directory:
        rows.insert(0, row("fixture/", b""))
    rows.append(row(RECORD, record_for(rows, algorithms)))
    return rows


def raw_deflate(data):
    enc = zlib.compressobj(level=6, wbits=-15)
    return enc.compress(data) + enc.flush()


def raw_zip(rows, *, reverse_central=False):
    """Independent small ZIP32 writer for synthetic tests only."""
    local = bytearray()
    central = []
    for item in rows:
        raw = item["name"].encode("ascii")
        body = item["body"]
        directory = item["name"].endswith("/")
        method = item.get("method", 0)
        descriptor = item.get("descriptor", None)
        flags = item.get("flags", 0) | (8 if descriptor is not None else 0)
        packed = item.get("packed", body if method == 0 else raw_deflate(body))
        crc = item.get("crc", zlib.crc32(body))
        decoded = item.get("decoded", len(body))
        size = len(packed)
        needed = item.get("needed", 20)
        mode = item.get("mode", 0o040755 if directory else 0o100644)
        external = item.get("external", (mode << 16) | (0x10 if directory else 0))
        cextra = item.get("cextra", b"")
        lextra = item.get("lextra", cextra)
        lname = item.get("local_name", raw)
        offset = len(local)
        values = (0, 0, 0) if descriptor is not None else (crc, size, decoded)
        local.extend(
            struct.pack("<4s5H3I2H", b"PK\x03\x04", needed, flags, method, 0, 33, *values, len(lname), len(lextra))
        )
        local.extend(lname + lextra + packed)
        if descriptor is not None:
            if descriptor == "signed":
                local.extend(b"PK\x07\x08")
            elif descriptor != "unsigned":
                raise ValueError("fixture")
            local.extend(struct.pack("<3I", *item.get("descriptor_values", (crc, size, decoded))))
        central.append(
            struct.pack(
                "<4s6H3I5H2I",
                b"PK\x01\x02",
                (3 << 8) | 20,
                needed,
                flags,
                method,
                0,
                33,
                crc,
                size,
                decoded,
                len(raw),
                len(cextra),
                0,
                0,
                0,
                external,
                offset,
            )
            + raw
            + cextra
        )
    directory = b"".join(reversed(central) if reverse_central else central)
    return (
        bytes(local)
        + directory
        + struct.pack("<4s4H2IH", b"PK\x05\x06", 0, 0, len(rows), len(rows), len(directory), len(local), 0)
    )


def inspect(raw, *, name=NAME, remaining=inventory.MAX_COHORT_DECODED, reader=None):
    role = name, len(raw), hashlib.sha256(raw).hexdigest()
    if reader is None:

        def reader(at, count):
            return raw[at : at + count]

    return inventory._inspect(reader, role, remaining, time.monotonic() + 30.0)


class WheelInventoryTests(unittest.TestCase):
    def assert_hold(self, rows, reason, **options):
        with self.assertRaisesRegex(inventory.Hold, "^" + reason + "$"):
            inspect(raw_zip(rows, **options))

    def test_stored_deflate_directories_and_strong_record(self):
        rows = fixture_rows(directory=True, algorithms={DATA: "sha384", NOTICE: "sha512"})
        value = inspect(raw_zip(rows, reverse_central=True))
        self.assertEqual(value["members"], 6)
        self.assertEqual(value["regular_files"], 5)
        self.assertEqual(value["directories"], 1)
        self.assertEqual(value["metadata_version"], "2.4")
        self.assertEqual(value["declared_notices"], 1)
        self.assertEqual(value["present_declared_notices"], 1)
        self.assertEqual(value["notice_like_members"], 1)
        self.assertTrue(value["license_expression_present"])
        self.assertEqual(value["requires_dist"], 1)
        self.assertGreater(value["decoded_bytes"], 65536)
        self.assertEqual(value["tags"], 1)
        self.assertNotIn("name", value)
        for key in (
            "record_sha256",
            "metadata_sha256",
            "wheel_sha256",
            "notice_roster_sha256",
            "member_roster_sha256",
            "license_expression_sha256",
            "requires_dist_sha256",
        ):
            self.assertRegex(value[key], r"^[a-f0-9]{64}$")
        for length in inventory.HASHES.values():
            raw = bytes(range(length))
            self.assertEqual(inventory.b64url(raw), base64.urlsafe_b64encode(raw).rstrip(b"=").decode("ascii"))

    def test_signed_unsigned_descriptor_and_wrong_values(self):
        for kind in ("signed", "unsigned"):
            rows = fixture_rows()
            rows[0]["descriptor"] = kind
            self.assertEqual(inspect(raw_zip(rows))["regular_files"], 5)
            rows[0]["descriptor_values"] = (0, 0, 0)
            self.assert_hold(rows, "DESCRIPTOR_VALUES")

    def test_path_alias_duplicate_and_file_ancestor(self):
        rows = fixture_rows()
        rows.append(row("Fixture/other.py", b"x"))
        self.assert_hold(rows, "PATH_ALIAS")
        rows = fixture_rows()
        rows.append(row(DATA, b"x"))
        self.assert_hold(rows, "MEMBER_ROSTER")
        rows = fixture_rows()
        rows.append(row("fixture", b"x"))
        self.assert_hold(rows, "FILE_ANCESTOR")
        for path in ("../escape", "/absolute", "fixture//alias", "fixture/../other", "fixture/trail."):
            rows = fixture_rows()
            rows[0]["name"] = path
            self.assert_hold(rows, "MEMBER_NAME")

    def test_exact_local_name_and_flags(self):
        rows = fixture_rows()
        rows[0]["local_name"] = b"fixture/nodule.py"
        self.assert_hold(rows, "LOCAL_ROW")
        rows = fixture_rows()
        rows[0]["flags"] = 1
        self.assert_hold(rows, "COMPRESSION")
        rows = fixture_rows()
        rows[0]["mode"] = 0o120777
        self.assert_hold(rows, "MEMBER_MODE")

    def test_record_roster_hash_self_and_size(self):
        rows = fixture_rows()
        raw = rows[-1]["body"]
        rows[-1]["body"] = raw.replace((DATA + ",").encode(), b"unrelated/path,", 1)
        self.assert_hold(rows, "RECORD_ROSTER")
        rows = fixture_rows()
        rows[-1]["body"] = raw.replace(digest(rows[0]["body"], "sha256").encode(), ("sha256=" + "A" * 43).encode(), 1)
        self.assert_hold(rows, "RECORD_HASH_MISMATCH")
        rows = fixture_rows()
        rows[-1]["body"] = raw.replace((RECORD + ",,").encode(), (RECORD + ",,0").encode(), 1)
        self.assert_hold(rows, "RECORD_SELF")
        rows = fixture_rows()
        rows[-1]["body"] = raw.replace(("," + str(len(rows[0]["body"])) + "\n").encode(), b",0\n", 1)
        self.assert_hold(rows, "RECORD_SIZE")
        rows = fixture_rows()
        rows[-1]["body"] = raw.rstrip(b"\n")
        self.assertEqual(inspect(raw_zip(rows))["regular_files"], 5)

    def test_deflate_extent_crc_and_trailer(self):
        rows = fixture_rows()
        rows[0]["crc"] = 0
        self.assert_hold(rows, "MEMBER_CRC_EXTENT")
        rows = fixture_rows()
        rows[0]["packed"] = raw_deflate(rows[0]["body"]) + b"x"
        with self.assertRaisesRegex(inventory.Hold, r"^DEFLATE_(TRAILING|PROGRESS)$"):
            inspect(raw_zip(rows))
        rows = fixture_rows()
        rows[0]["packed"] = raw_deflate(rows[0]["body"])[:-1]
        with self.assertRaisesRegex(inventory.Hold, r"^DEFLATE_(INCOMPLETE|INVALID)$"):
            inspect(raw_zip(rows))
        rows = fixture_rows()
        rows[0]["decoded"] = len(rows[0]["body"]) - 1
        # The independent member size evidence must disagree before inflation.
        self.assert_hold(rows, "RECORD_SIZE")
        rows[-1]["body"] = record_for(rows[:-1]).replace(
            ("," + str(len(rows[0]["body"])) + "\n").encode(), ("," + str(rows[0]["decoded"]) + "\n").encode(), 1
        )
        self.assert_hold(rows, "DECODED_EXTENT")

    def test_metadata_identity_tag_and_notice_semantics(self):
        self.assert_hold(fixture_rows(meta=metadata(name="other")), "METADATA_IDENTITY")
        self.assert_hold(fixture_rows(meta=metadata(release="2.0")), "METADATA_IDENTITY")
        self.assert_hold(fixture_rows(wheel=WHEEL_BODY.replace(b"py3", b"py2")), "WHEEL_TAGS")
        self.assert_hold(fixture_rows(notice=None), "LICENSE_DECLARED_MISSING")
        old = fixture_rows(meta=metadata(version="2.3"), notice=INFO + "/LICENSE")
        result = inspect(raw_zip(old))
        self.assertEqual(result["metadata_version"], "2.3")
        self.assertEqual(result["present_declared_notices"], 1)
        absent = fixture_rows(meta=metadata(version="2.3"), notice=None)
        result = inspect(raw_zip(absent))
        self.assertEqual(result["declared_notices"], 1)
        self.assertEqual(result["present_declared_notices"], 0)
        self.assertEqual(result["notice_like_members"], 0)
        self.assert_hold(fixture_rows(meta=metadata() + b"\x00"), "METADATA_EXTENT")

    def test_ordinary_extra_and_unknown_extra_refusal(self):
        timestamp = struct.pack("<HHBI", 0x5455, 5, 1, 1)
        owner = struct.pack("<HH", 0x7875, 5) + b"\x01\x01\x01\x01\x01"
        rows = fixture_rows()
        rows[0]["cextra"] = timestamp + owner
        self.assertEqual(inspect(raw_zip(rows))["members"], 5)
        rows[0]["cextra"] = struct.pack("<HH", 0x7075, 0)
        self.assert_hold(rows, "EXTRA_UNQUALIFIED")
        with self.assertRaisesRegex(inventory.ExtraHold, "^EXTRA_UNQUALIFIED$") as caught:
            inspect(raw_zip(rows))
        self.assertEqual(caught.exception.args, ("EXTRA_UNQUALIFIED",))
        self.assertEqual(caught.exception.fields, (True, 0x7075, 0))
        rows[0]["cextra"] = b""
        rows[0]["lextra"] = struct.pack("<HH", 0x000A, 4) + b"\x00" * 4
        with self.assertRaisesRegex(inventory.ExtraHold, "^EXTRA_UNQUALIFIED$") as caught:
            inspect(raw_zip(rows))
        self.assertEqual(caught.exception.fields, (False, 0x000A, 4))
        rows[0]["lextra"] = struct.pack("<HH", 0x000A, 5) + b"\x00" * 4
        with self.assertRaisesRegex(inventory.Hold, "^EXTRA$") as caught:
            inspect(raw_zip(rows))
        self.assertIs(type(caught.exception), inventory.Hold)
        self.assertFalse(hasattr(caught.exception, "fields"))

    def test_same_borrowed_archive_repeat_eof_and_short_read(self):
        raw = raw_zip(fixture_rows())
        reads = []

        def changing(at, count):
            if at == 0:
                reads.append(at)
            if len(reads) >= 3 and at == 0:
                return bytes([raw[0] ^ 1]) + raw[1:count]
            return raw[at : at + count]

        # The first raw full hash, then the local header reread, then final full
        # raw hash; mutation only after at least two same-role reads.
        with self.assertRaisesRegex(inventory.Hold, r"^ARCHIVE_PIN$"):
            inspect(raw, reader=changing)
        with self.assertRaisesRegex(inventory.Hold, r"^ARCHIVE_PIN$"):
            inspect(raw, reader=lambda at, n: b"x" if at == len(raw) else raw[at : at + n])
        with self.assertRaisesRegex(inventory.Hold, r"^READ_EXTENT$"):
            inspect(raw, reader=lambda at, n: raw[at : at + max(0, n - 1)])

    def test_cohort_cap_and_prefix_index(self):
        raw = raw_zip(fixture_rows())
        with self.assertRaisesRegex(inventory.Hold, r"^COHORT_DECODED$"):
            inspect(raw, remaining=1)
        with patch.object(inventory, "MAX_PREFIXES", 1), self.assertRaisesRegex(inventory.Hold, r"^PATH_INDEX$"):
            inspect(raw)

    def test_fixed_plan_roles_no_successor(self):
        plan = FIXED_PUBLIC
        lane = inventory.FixedWheelInventory(plan)
        self.assertEqual(len(lane.roles), 70)
        self.assertEqual(sum(row[1] for row in lane.roles), 589050179)
        self.assertEqual(lane.roles[-2:], inventory.LOCAL)
        with self.assertRaisesRegex(inventory.Hold, r"^PLAN$"):
            inventory.FixedWheelInventory(tuple(reversed(plan)))
        with self.assertRaisesRegex(inventory.Hold, r"^PLAN_ROLE$"):
            lane.observe_next(lambda _a, _n: b"", plan[1], time.monotonic() + 1)
        self.assertTrue(lane.failed)
        with self.assertRaisesRegex(inventory.Hold, r"^STATE$"):
            lane.observe_next(lambda _a, _n: b"", plan[0], time.monotonic() + 1)
        with self.assertRaisesRegex(inventory.Hold, r"^STATE$"):
            inventory.FixedWheelInventory(plan).finish()

    def test_fixed_plan_sticky_failed_entry_and_complete_order(self):
        plan = FIXED_PUBLIC
        lane = inventory.FixedWheelInventory(plan)
        first = lane.roles[0]
        with patch.object(inventory, "_inspect", side_effect=inventory.Hold("SYNTHETIC_HOLD")) as probe:
            with self.assertRaisesRegex(inventory.Hold, "^SYNTHETIC_HOLD$"):
                lane.observe_next(lambda _a, _n: b"", first, time.monotonic() + 1)
            with self.assertRaisesRegex(inventory.Hold, "^STATE$"):
                lane.observe_next(lambda _a, _n: b"", first, time.monotonic() + 1)
            self.assertEqual(probe.call_count, 1)
        self.assertEqual(lane.entered, 0)
        self.assertTrue(lane.failed)
        lane = inventory.FixedWheelInventory(plan)

        def synthetic(_read, role, remaining, _deadline):
            self.assertGreaterEqual(remaining, 0)
            return {"archive_bytes": role[1], "archive_sha256": role[2], "decoded_bytes": 1}

        # Relates only the control state, never actual checked wheel bodies.
        with patch.object(inventory, "_inspect", side_effect=synthetic) as probe:
            for role in lane.roles:
                lane.observe_next(lambda _a, _n: b"", role, time.monotonic() + 1)
        self.assertEqual(probe.call_count, 70)
        receipt = lane.finish()
        self.assertEqual(receipt["state"], "INERT_WHEEL_INVENTORY_ONLY")
        self.assertEqual(receipt["count"], 70)
        self.assertEqual(receipt["decoded_bytes"], 70)
        self.assertEqual(receipt["rights"], "UNASSESSED")
        self.assertFalse(receipt["supplier_execute"])
        self.assertFalse(receipt["installer"])
        self.assertFalse(receipt["successor"])
        with self.assertRaisesRegex(inventory.Hold, "^STATE$"):
            lane.finish()
