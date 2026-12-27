"""Original SVG mark KAT and one-runtime private candidate relation."""

from __future__ import annotations

import hashlib
import json
import struct
import zlib
from pathlib import Path

from flitzzip_original_store_stage_b_producers import (
    Refusal,
    make_runtime_identity,
    render_mark,
    source_mark,
)

KAT = (
    (50, 7550, "c27fefd9934bbbcba8f74efae77ac245fa434c358d25dde3a4e789b4ce7b507a", 45332, 496, 448, 1556),
    (44, 5852, "76874d68a759ddbe4ff02e021810dd367be7303aae7cff6372c221a254e24a33", 35164, 360, 368, 1208),
    (150, 67650, "d1eecfaa16cd16efdf167b6f3fa093ceb6238b490d799deb520933ab09791fbd", 408192, 5724, 1188, 15588),
)


def refuse(code: str, action) -> None:
    try:
        action()
    except Refusal as exc:
        assert str(exc) == code, (code, str(exc))
    else:
        raise AssertionError(("missing refusal", code))


def read_png(body: bytes, size: int, expected_raw: int) -> bytes:
    assert body.startswith(b"\x89PNG\r\n\x1a\n") and len(body) <= 131072
    pos = 8
    types = []
    packed = None
    while pos < len(body):
        assert len(body) - pos >= 12
        n = struct.unpack_from(">I", body, pos)[0]
        assert n <= len(body) - pos - 12
        kind = body[pos + 4 : pos + 8]
        data = body[pos + 8 : pos + 8 + n]
        expected = struct.unpack_from(">I", body, pos + 8 + n)[0]
        assert zlib.crc32(kind + data) == expected
        types.append(kind)
        if kind == b"IHDR":
            assert n == 13 and struct.unpack(">2I5B", data) == (size, size, 8, 2, 0, 0, 0)
        elif kind == b"IDAT":
            assert packed is None and data
            packed = data
        elif kind == b"IEND":
            assert n == 0
        else:
            raise AssertionError("unexpected chunk")
        pos += 12 + n
    assert pos == len(body) and types == [b"IHDR", b"IDAT", b"IEND"] and packed is not None
    decoder = zlib.decompressobj()
    raw = decoder.decompress(packed, expected_raw + 1)
    assert len(raw) == expected_raw and decoder.eof and not decoder.unconsumed_tail and not decoder.unused_data
    assert all(raw[y * (3 * size + 1)] == 0 for y in range(size))
    return raw


def main(svg: bytes) -> None:
    marks = source_mark(svg)
    assert len(marks) == 12 and marks[0] == (148, 16, 232, 58) and marks[-1] == (64, 182, 148, 140)
    crlf = svg.replace(b"\n", b"\r\n")
    assert source_mark(crlf) == marks
    for size, n, expected, covered, full, partial, white in KAT:
        logo = render_mark(svg, size)
        raw = read_png(logo.png, size, n)
        assert hashlib.sha256(raw).hexdigest() == expected == logo.scanline_sha256
        assert (logo.covered_samples, logo.fully_covered, logo.partial, logo.white) == (covered, full, partial, white)
        # Exact deterministic retained bytes for the same selected source and
        # producer environment, including the second admitted checkout form.
        assert render_mark(crlf, size) == logo
    for value in (0, 51, 151, True):
        refuse("LOGO_SIZE", lambda value=value: render_mark(svg, value))
    for value in (svg[:-1], svg.replace(b"#ff303a", b"#00303a", 1), svg + b"\n"):
        refuse("SVG_PIN", lambda value=value: source_mark(value))
    runtime = b"original synthetic runtime byte relation:" + bytes(range(128))
    digest = hashlib.sha256(runtime).hexdigest()
    header = f'#pragma once\n#define FLITZZIP_ZSTD_RUNTIME_DLL_SHA256 "{digest}"\n'.encode("ascii")
    identity = make_runtime_identity(runtime, header)
    assert make_runtime_identity(runtime, header.replace(b"\n", b"\r\n")) == identity
    actual = json.loads(identity)
    assert actual["schema"] == "flitzzip-original-store-candidate-runtime-v1"
    assert (
        actual["product"] == "FlitzZip" and actual["package_version"] == "0.8.0" and actual["platform"] == "windows-x64"
    )
    assert actual["wim_esd_swm"] == "DISABLED_NOT_PARITY" and actual["package"] is False
    assert actual["gpu_backend"]["enabled"] is False and actual["host_prerequisites"] == []
    assert len(actual["packaged_runtime_files"]) == 1
    assert actual["packaged_runtime_files"][0]["name"] == "libzstd.dll"
    assert actual["packaged_runtime_files"][0]["sha256"] == digest
    assert actual["loader"] == actual["rights"] == "UNASSESSED"
    assert "wimlib" not in identity.decode().lower() and "libwim" not in identity.decode().lower()
    for data, hdr, code in (
        (runtime[:-1], header, "RUNTIME_HEADER"),
        (runtime, header.replace(b"\n", b"\r\n", 1), "RUNTIME_HEADER"),
        (runtime, header + b"extra", "RUNTIME_HEADER"),
        (b"x", header, "RUNTIME_EXTENT"),
    ):
        refuse(code, lambda data=data, hdr=hdr: make_runtime_identity(data, hdr))
    print(
        "FLITZ_STORE_STAGE_B_PRODUCERS_PURE logo_sizes=3 svg_forms=2 rgb_KAT=3 repeats=3 "
        "logo_refused=7 runtime_forms=2 runtime_refused=4 runtime_dlls=1 "
        "wim=DISABLED_NOT_PARITY materialized=NO package=NO rights=UNASSESSED"
    )


if __name__ == "__main__":
    main(Path(__file__).with_name("flitzzip-logo.svg").read_bytes())
