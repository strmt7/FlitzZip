"""Private original Store candidate producers; no file, package or loader action.

The PNG is a square rendering of the existing SVG's source-of-truth mark,
not a new logo, wordmark, general SVG renderer, or a Store listing asset.
Runtime JSON is the separate candidate-only relation, never the legacy
two-DLL shipping identity.
"""

from __future__ import annotations

import hashlib
import json
import re
import struct
import xml.etree.ElementTree as ET
import zlib
from dataclasses import dataclass

SVG_LF = (1142, "bb20cc2c08761bbd6cb88e0869cc0239333550de1259726bcdbdb679698b6953")
SVG_CRLF = (1157, "cde0d6551f81a0c85fb1ad2804cd2a57baf49da3aae88ad9772e4934d55ab576")
SVG = "{http://www.w3.org/2000/svg}"
ZSTD_ARCHIVE = "7897bc5d620580d9b7cd3539c44b59d78f3657d33663fe97a145e07b4ebd69a4"
VERSION = "0.8.0"
SIZES = (50, 44, 150)
CROP = (28, 0, 240)
SAMPLE = 8
SEGMENTS = 12
RADIUS = 8
COLOR = (255, 48, 58)
WHITE = 255
PNG = b"\x89PNG\r\n\x1a\n"
PATH = re.compile(r"M([0-9]+) ([0-9]+) L([0-9]+) ([0-9]+) L([0-9]+) ([0-9]+) L([0-9]+) ([0-9]+) Z\Z")


class Refusal(ValueError):
    """Finite private producer predicate."""


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def sha(body: bytes) -> str:
    return hashlib.sha256(body).hexdigest()


def source_mark(raw: bytes) -> tuple[tuple[int, int, int, int], ...]:
    need(type(raw) is bytes and (len(raw), sha(raw)) in (SVG_LF, SVG_CRLF), "SVG_PIN")
    if len(raw) == SVG_CRLF[0]:
        raw = raw.replace(b"\r\n", b"\n")
    need((len(raw), sha(raw)) == SVG_LF and b"\r" not in raw and b"<!DOCTYPE" not in raw, "SVG_PIN")
    try:
        top = ET.fromstring(raw)
    except ET.ParseError as exc:
        raise Refusal("SVG_XML") from exc
    need(
        top.tag == SVG + "svg"
        and top.get("viewBox") == "0 0 960 240"
        and top.get("width") == "960"
        and top.get("height") == "240",
        "SVG_ROOT",
    )
    rects = top.findall(SVG + "rect")
    need(
        len(rects) == 1 and rects[0].attrib == {"width": "960", "height": "240", "rx": "0", "fill": "#ffffff"},
        "SVG_BACKGROUND",
    )
    groups = [g for g in top.findall(SVG + "g") if g.get("id") == "flitzzip-logo-mark"]
    need(
        len(groups) == 1
        and groups[0].attrib
        == {
            "id": "flitzzip-logo-mark",
            "data-source-of-truth": "true",
            "transform": "translate(64 16)",
            "fill": "none",
            "stroke": "#ff303a",
            "stroke-width": "16",
            "stroke-linejoin": "round",
            "stroke-linecap": "round",
        },
        "SVG_MARK",
    )
    paths = list(groups[0])
    need(len(paths) == 3, "SVG_MARK")
    segments = []
    for i, element in enumerate(paths):
        need(
            element.tag == SVG + "path"
            and set(element.attrib) == {"id", "d"}
            and element.get("id") == f"flitzzip-logo-layer-{i + 1}"
            and len(element) == 0,
            "SVG_PATH",
        )
        match = PATH.fullmatch(element.get("d", ""))
        need(match is not None, "SVG_PATH")
        assert match is not None
        values = tuple(int(v) for v in match.groups())
        points = tuple((values[j] + 64, values[j + 1] + 16) for j in range(0, 8, 2))
        expected = ((148, 16 + 62 * i), (232, 58 + 62 * i), (148, 100 + 62 * i), (64, 58 + 62 * i))
        need(points == expected, "SVG_GEOMETRY")
        for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1], strict=True):
            need(
                CROP[0] <= min(ax, bx) - RADIUS
                and max(ax, bx) + RADIUS <= CROP[0] + CROP[2]
                and CROP[1] <= min(ay, by) - RADIUS
                and max(ay, by) + RADIUS <= CROP[1] + CROP[2],
                "SVG_CROP",
            )
            segments.append((ax, ay, bx, by))
    need(len(segments) == SEGMENTS, "SVG_GEOMETRY")
    return tuple(segments)


def stroke_hit(qx: int, qy: int, scale: int, segment: tuple[int, int, int, int]) -> bool:
    ax, ay, bx, by = segment
    vx, vy = bx - ax, by - ay
    length2 = vx * vx + vy * vy
    dx, dy = qx - ax * scale, qy - ay * scale
    radius2 = (RADIUS * scale) ** 2
    dot = dx * vx + dy * vy
    if dot <= 0:
        return dx * dx + dy * dy <= radius2
    if dot >= length2 * scale:
        endx, endy = qx - bx * scale, qy - by * scale
        return endx * endx + endy * endy <= radius2
    cross = dx * vy - dy * vx
    return cross * cross <= radius2 * length2


def chunk(kind: bytes, body: bytes) -> bytes:
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


@dataclass(frozen=True)
class Logo:
    size: int
    png: bytes
    scanline_sha256: str
    covered_samples: int
    fully_covered: int
    partial: int
    white: int


def render_mark(svg: bytes, size: int) -> Logo:
    need(type(size) is int and size in SIZES, "LOGO_SIZE")
    segments = source_mark(svg)
    # Exact integer sample-center coordinates represent the existing mark in a
    # square crop. Round joins/caps are the closed union of segment capsules.
    # Supersampling is the fixed private rasterization method, not continuous
    # SVG renderer equivalence or font rendering.
    den = 2 * SAMPLE * size
    x0, y0, side = CROP
    base_x = x0 * den
    base_y = y0 * den
    samples = SAMPLE * SAMPLE
    raw = bytearray()
    covered = full = partial = white = 0
    for y in range(size):
        raw.append(0)  # fixed PNG scanline filter None
        for x in range(size):
            hits = 0
            for sy in range(SAMPLE):
                qy = base_y + (2 * (SAMPLE * y + sy) + 1) * side
                for sx in range(SAMPLE):
                    qx = base_x + (2 * (SAMPLE * x + sx) + 1) * side
                    if any(stroke_hit(qx, qy, den, segment) for segment in segments):
                        hits += 1
            covered += hits
            if hits == samples:
                full += 1
            elif hits == 0:
                white += 1
            else:
                partial += 1
            for channel in COLOR:
                raw.append(((samples - hits) * WHITE + hits * channel + samples // 2) // samples)
    need(len(raw) == size * (3 * size + 1) and full + partial + white == size * size, "LOGO_GEOMETRY")
    pixels = bytes(raw)
    ihdr = struct.pack(">2I5B", size, size, 8, 2, 0, 0, 0)
    png = PNG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(pixels, 9)) + chunk(b"IEND", b"")
    need(len(png) <= 131072, "PNG_EXTENT")
    return Logo(size, png, sha(pixels), covered, full, partial, white)


def make_runtime_identity(zstd: bytes, generated_header: bytes) -> bytes:
    """Bind the one candidate DLL to its existing same-build identity header.

    The caller must independently own the bytes, verify candidate graph
    source and exact cache version, PE relation, and producer custody. The
    generated-only header is not a signature, loader or rights receipt.
    """
    need(
        type(zstd) is bytes and 128 <= len(zstd) <= 32 * 1024 * 1024 and type(generated_header) is bytes,
        "RUNTIME_EXTENT",
    )
    digest = sha(zstd)
    exact = f'#pragma once\n#define FLITZZIP_ZSTD_RUNTIME_DLL_SHA256 "{digest}"\n'.encode("ascii")
    need(generated_header in (exact, exact.replace(b"\n", b"\r\n")), "RUNTIME_HEADER")
    value = {
        "schema": "flitzzip-original-store-candidate-runtime-v1",
        "profile": "original-store-candidate",
        "product": "FlitzZip",
        "package_version": VERSION,
        "platform": "windows-x64",
        "gpu_backend": {"vendor": "AMD", "api": "HIP", "enabled": False, "arch": "CPU-only"},
        "packaged_runtime_files": [
            {
                "name": "libzstd.dll",
                "version": "1.5.7",
                "sha256": digest,
                "source_package_sha256": ZSTD_ARCHIVE,
                "reason": "App-local pinned Zstandard runtime in the private CPU candidate.",
            }
        ],
        "host_prerequisites": [],
        "wim_esd_swm": "DISABLED_NOT_PARITY",
        "loader": "UNASSESSED",
        "rights": "UNASSESSED",
        "package": False,
    }
    return (json.dumps(value, ensure_ascii=True, indent=2) + "\n").encode("ascii")
