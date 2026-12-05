"""Independent byte-comparison reader for just-created FZC1 development files.

Optional local research dependencies: NumPy 2.3.5 and python-zstandard 0.25.0.
Neither is required by the native product or the standard-library measurement driver.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import zlib
from collections import Counter
from pathlib import Path

import numpy as np
import zstandard as zstd

MIB = 1024 * 1024
HEADER = struct.Struct("<4sQIIH")
RECORD = struct.Struct("<BBII")
COLUMN_LAYOUT = struct.Struct("<BBII")
COLUMN_STREAM = struct.Struct("<BIII")
PALETTE_LAYOUT = struct.Struct("<BBBII")
MARKER_LAYOUT = struct.Struct("<BIIIII18s")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def frame(data: bytes, limit: int, expected: int | None = None) -> bytes:
    """Decode one complete checksummed research frame using an independent codec binding."""
    size = zstd.frame_content_size(data)
    require(0 <= size <= limit and (expected is None or size == expected), "frame content extent differs")
    raw = zstd.ZstdDecompressor().decompress(data, max_output_size=limit, allow_extra_data=False)
    require(len(raw) == size, "decoded frame extent differs")
    return raw


def inverse_numeric(data: bytes, width: int, kind: int) -> bytes:
    """Reverse native word/bit coordinates and an optional width-modular predictor."""
    require(kind in range(2, 8) and width in (1, 2, 4, 8), "numeric kind or width differs")
    bits = kind >= 5
    count = len(data) // width
    if bits:
        count = count // 8 * 8
    extent = count * width
    dtype = np.dtype(f"<u{width}")
    if count == 0:
        return data
    raw = np.frombuffer(data, dtype=np.uint8, count=extent)
    if bits:
        planes = np.unpackbits(raw.reshape(width * 8, count // 8), axis=1, bitorder="little").T
        words = np.packbits(planes, axis=1, bitorder="little").reshape(-1).view(dtype)
    else:
        words = raw.reshape(width, count).T.copy().reshape(-1).view(dtype)
    if kind in (3, 6):
        words = np.cumsum((words >> 1) ^ (np.zeros_like(words) - (words & 1)), dtype=dtype)
    elif kind in (4, 7):
        words = np.bitwise_xor.accumulate(words, dtype=dtype)
    return words.astype(dtype, copy=False).tobytes() + data[extent:]


def integer_channels(data: bytes, width: int, lag: int, count: int) -> np.ndarray:
    """Reassemble independently predicted integer channels and preserve the partial final row."""
    rows = count // lag
    extent = rows * lag * width
    dtype = np.dtype(f"<u{width}")
    if rows:
        a = np.frombuffer(data, dtype=np.uint8, count=extent).reshape(lag, width, rows)
        words = a.transpose(2, 0, 1).copy().reshape(-1).view(dtype).reshape(rows, lag)
        values = np.cumsum((words >> 1) ^ (np.zeros_like(words) - (words & 1)), axis=0, dtype=dtype)
        data = values.tobytes() + data[extent:]
    return np.frombuffer(data, dtype=np.dtype(f"<i{width}"), count=count)


def bitmask(data: bytes, count: int) -> np.ndarray:
    require(len(data) == (count + 7) // 8, "bitmap extent differs")
    return np.unpackbits(np.frombuffer(data, dtype=np.uint8), bitorder="little")[:count].astype(bool)


def decimal(payload: bytes, width: int, decoded: int) -> bytes:
    """Recover exact IEEE words from compact decimal integers and original exception words."""
    scale, iw, lag, exceptions = struct.unpack_from("<BBBI", payload)
    require(width in (4, 8), "decimal physical word width differs")
    count = decoded // width
    extent = count * iw
    pos = 7
    require(
        width in (4, 8) and iw in (1, 2, 4, 8) and 0 <= scale <= 6 and 1 <= lag <= 16, "decimal representation differs"
    )
    codes = integer_channels(payload[pos : pos + extent], iw, lag, count)
    pos += extent
    floats = (codes.astype(np.float64) / (10**scale)).astype(np.dtype(f"<f{width}")).view(np.dtype(f"<u{width}"))
    if exceptions:
        size = (count + 7) // 8
        mask = bitmask(payload[pos : pos + size], count)
        pos += size
        require(int(mask.sum()) == exceptions, "decimal exception count differs")
        floats[mask] = np.frombuffer(payload, dtype=np.dtype(f"<u{width}"), count=exceptions, offset=pos)
        pos += exceptions * width
    require(len(payload) - pos == decoded - count * width, "decimal tail differs")
    return floats.tobytes() + payload[pos:]


def tokens(data: bytes, count: int) -> list[bytes]:
    if count == 0:
        require(not data, "unexpected empty token stream bytes")
        return []
    result = data.split(b"\n")
    require(len(result) == count, "literal token count differs")
    return result


def format_code(value: int, scale: int) -> bytes:
    magnitude = abs(value)
    factor = 10**scale
    text = (f"{magnitude // factor}.{magnitude % factor:0{scale}d}" if scale else str(magnitude)).encode("ascii")
    return b"-" + text if value < 0 else text


def lexical(payload: bytes, count: int, mixed: bool) -> bytes:
    """Recover every original canonical spelling, scale and literal exception."""
    scale, width, exceptions = struct.unpack_from("<BBI", payload)
    require(scale <= 6 and width in (1, 2, 4, 8) and exceptions <= count, "lexical geometry differs")
    pos = 6
    extent = count * width
    raw = inverse_numeric(payload[pos : pos + extent], width, 3)
    pos += extent
    codes = np.frombuffer(raw, dtype=np.dtype(f"<i{width}"), count=count)
    scales = payload[pos : pos + count] if mixed else None
    pos += count if mixed else 0
    if exceptions:
        size = (count + 7) // 8
        mask = bitmask(payload[pos : pos + size], count)
        pos += size
        exc = iter(tokens(payload[pos:], exceptions))
        require(int(mask.sum()) == exceptions, "lexical exception count differs")
    else:
        require(pos == len(payload), "lexical payload extent differs")
        mask = np.zeros(count, dtype=bool)
        exc = iter(())
    result = []
    for i, code in enumerate(codes):
        if mask[i]:
            result.append(next(exc))
            continue
        original_scale = scales[i] if mixed else scale
        require(original_scale <= scale, "lexical original scale differs")
        factor = 10 ** (scale - original_scale)
        require(int(code) % factor == 0, "lexical integer cannot recover its scale")
        result.append(format_code(int(code) // factor, original_scale))
    require(next(exc, None) is None, "unused lexical exceptions")
    return b"\n".join(result)


def literal(payload: bytes, decoded: int) -> bytes:
    """Independently rejoin literal column streams and irregular rows."""
    sep, fields, rows, regular = COLUMN_LAYOUT.unpack_from(payload)
    require(2 <= fields <= 32 and 0 < regular <= rows <= 500000 and rows * fields <= 3000000, "literal layout differs")
    pos = COLUMN_LAYOUT.size

    def stream(count: int, allow_lexical: bool) -> bytes:
        nonlocal pos
        kind, original, intermediate, stored = COLUMN_STREAM.unpack_from(payload, pos)
        pos += COLUMN_STREAM.size
        require(original <= decoded and intermediate <= original, "literal stream extent differs")
        raw = frame(payload[pos : pos + stored], decoded, intermediate) if stored else b""
        pos += stored
        require(len(raw) == intermediate, "literal intermediate extent differs")
        if kind:
            require(allow_lexical and kind in (1, 2), "literal stream kind differs")
            raw = lexical(raw, count, kind == 2)
        require(len(raw) == original, "literal stream original extent differs")
        return raw

    bitmap = stream(0, False)
    exceptions = iter(tokens(stream(rows - regular, False), rows - regular))
    marks = bitmask(bitmap, rows) if rows != regular else np.ones(rows, dtype=bool)
    columns = [iter(tokens(stream(regular, True), regular)) for _ in range(fields)]
    require(pos == len(payload) and int(marks.sum()) == regular, "literal record geometry differs")
    separator = bytes([sep])
    result = [separator.join(next(column) for column in columns) if marked else next(exceptions) for marked in marks]
    require(
        next(exceptions, None) is None and all(next(column, None) is None for column in columns),
        "unused literal rows or fields",
    )
    return b"\n".join(result)


def palette(payload: bytes, width: int, decoded: int) -> bytes:
    """Recover palette-token positions and the original-order dense sequence."""
    count, plane, mode, token_stored, dense_stored = PALETTE_LAYOUT.unpack_from(payload)
    require(
        1 <= count <= 16 and plane in (0, 1) and mode in (5, 6) and width in (2, 4, 8), "palette representation differs"
    )
    pos = PALETTE_LAYOUT.size
    words = decoded // width
    dtype = np.dtype(f"<u{width}")
    values = np.frombuffer(payload, dtype=dtype, count=count, offset=pos)
    pos += count * width
    token_data = frame(payload[pos : pos + token_stored], decoded)
    pos += token_stored
    if plane:
        bits = count.bit_length()
        groups = (words + 7) // 8
        require(len(token_data) == bits * groups, "palette token plane extent differs")
        expanded = np.unpackbits(
            np.frombuffer(token_data, dtype=np.uint8).reshape(bits, groups), axis=1, bitorder="little"
        )[:, :words].T
        token = np.sum(expanded.astype(np.uint8) * (1 << np.arange(bits, dtype=np.uint8)), axis=1, dtype=np.uint8)
    else:
        token = np.frombuffer(token_data, dtype=np.uint8)
    require(len(token) == words and bool(np.all(token <= count)), "palette token count differs")
    output = np.empty(words, dtype=dtype)
    dense = token == 0
    if dense_stored:
        raw = inverse_numeric(frame(payload[pos : pos + dense_stored], decoded), width, mode + 1)
        output[dense] = np.frombuffer(raw, dtype=dtype)
    else:
        require(not np.any(dense), "missing palette dense sequence")
    pos += dense_stored
    output[~dense] = values[token[~dense] - 1]
    require(len(payload) - pos == decoded - words * width, "palette tail differs")
    return output.tobytes() + payload[pos:]


def marker_word_width(digits: int) -> int:
    """Return the exact unsigned physical width of an admitted decimal digit count."""
    return 1 if digits <= 2 else 2 if digits <= 4 else 4 if digits <= 9 else 8


def marker_lane(skeleton: bytes, position: int, previous: int, digits: int, plan: int) -> tuple[int, int]:
    """Independently derive grouping coordinates from the literal skeleton alone."""
    start = max(0 if plan == 2 else previous, position - 12)
    context = zlib.crc32(skeleton[start:position]) & 1023
    return (marker_word_width(digits) if plan == 2 else digits, context)


def marker_entries(skeleton: bytes, markers: bytes):
    """Visit each explicit marker and its original digit-width coordinate in order."""
    widths = {value: index + 1 for index, value in enumerate(markers)}
    regex = re.compile(rb"[" + re.escape(markers) + rb"]")
    previous = 0
    for match in regex.finditer(skeleton):
        position = match.start()
        digits = widths[match.group()[0]]
        yield previous, position, digits
        previous = position + 1


def marker_numeric_lanes(skeleton: bytes, markers: bytes, numeric: bytes, plan: int, count: int, decoded: int):
    """Measure group extents from markers and inverse independently ordered numeric planes."""
    counts = Counter()
    expanded = len(skeleton)
    for previous, position, digits in marker_entries(skeleton, markers):
        counts[marker_lane(skeleton, position, previous, digits, plan)] += 1
        expanded += digits - 1
    require(sum(counts.values()) == count and expanded == decoded, "marker decoded geometry differs")
    lanes = {}
    position = 0
    for key, words in sorted(counts.items()):
        width = key[0] if plan == 2 else marker_word_width(key[0])
        extent = words * width
        raw = inverse_numeric(numeric[position : position + extent], width, 3 if plan == 0 else 6)
        require(len(raw) == extent, "marker grouped word extent differs")
        lanes[key] = iter(np.frombuffer(raw, dtype=np.dtype(f"<u{width}")))
        position += extent
    require(position == len(numeric), "marker numeric extent differs")
    return lanes


def marker(payload: bytes, decoded: int) -> bytes:
    """Recover an exact byte-marker skeleton and all original decimal spellings."""
    plan, count, skeleton_size, numeric_size, first, second, markers = MARKER_LAYOUT.unpack_from(payload)
    require(
        plan in (0, 1, 2)
        and 32 <= count <= min(2_000_000, skeleton_size, numeric_size)
        and skeleton_size <= decoded
        and numeric_size <= decoded
        and first > 0
        and second > 0
        and MARKER_LAYOUT.size + first + second == len(payload)
        and len(set(markers)) == 18,
        "marker stream metadata differs",
    )
    start = MARKER_LAYOUT.size
    skeleton = frame(payload[start : start + first], decoded, skeleton_size)
    numeric = frame(payload[start + first :], decoded, numeric_size)
    lanes = marker_numeric_lanes(skeleton, markers, numeric, plan, count, decoded)
    result = bytearray()
    tail = 0
    for previous, position, digits in marker_entries(skeleton, markers):
        result.extend(skeleton[previous:position])
        code = int(next(lanes[marker_lane(skeleton, position, previous, digits, plan)]))
        text = f"{code:0{digits}d}".encode("ascii")
        require(len(text) == digits, "marker digit width differs")
        result.extend(text)
        tail = position + 1
    result.extend(skeleton[tail:])
    require(len(result) == decoded, "marker output extent differs")
    return bytes(result)


def decode(payload: bytes, kind: int, width: int, decoded: int) -> bytes:
    """Dispatch an actual FZC1 record without invoking the native research reader."""
    if kind == 0:
        return payload
    if kind == 1:
        return frame(payload, decoded, decoded)
    if kind in range(2, 8):
        return inverse_numeric(frame(payload, decoded, decoded), width, kind)
    if kind == 8:
        return decimal(frame(payload, decoded), width, decoded)
    if kind == 9:
        return literal(payload, decoded)
    if kind == 10:
        return palette(payload, width, decoded)
    if kind == 11:
        require(width == 0, "marker outer record width differs")
        return marker(payload, decoded)
    raise ValueError("unexpected FZC1 research record kind")


def verify(archive: Path, source: Path, max_mib: int = 128) -> dict:
    """Read actual records and compare every decoded byte to the explicit original source."""
    size = source.stat().st_size
    require(1 <= max_mib <= 2048 and size <= max_mib * MIB, "source exceeds admitted research extent")
    crc = total = 0
    kinds = []
    digest = hashlib.sha256()
    with archive.open("rb") as stream, source.open("rb") as original:
        magic, declared, expected, count, name = HEADER.unpack(stream.read(HEADER.size))
        require(
            magic == b"FZC1" and declared == size and stream.read(name) == source.name.encode("utf-8"),
            "FZC1 wrapper differs from source",
        )
        require(count <= (size + 65535) // 65536, "FZC1 record count differs from source extent")
        for _ in range(count):
            kind, width, decoded, stored = RECORD.unpack(stream.read(RECORD.size))
            require(0 < stored <= decoded <= 8 * MIB and decoded <= size - total, "FZC1 record extent differs")
            payload = stream.read(stored)
            require(len(payload) == stored, "FZC1 payload extent differs")
            raw = decode(payload, kind, width, decoded)
            require(len(raw) == decoded and raw == original.read(decoded), "independent source byte readback differs")
            crc = zlib.crc32(raw, crc)
            digest.update(raw)
            total += decoded
            kinds.append(kind)
        require(
            crc == expected and total == size and not stream.read(1) and not original.read(1),
            "independent complete source readback differs",
        )
    with archive.open("rb") as stream:
        archive_sha = hashlib.file_digest(stream, "sha256").hexdigest()
    return {
        "verified": True,
        "source_bytes": total,
        "source_sha256": digest.hexdigest(),
        "archive_sha256": archive_sha,
        "archive_bytes": archive.stat().st_size,
        "record_kinds": kinds,
        "numpy": np.__version__,
        "python_zstandard": zstd.__version__,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, required=True)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--max-mib", type=int, default=128)
    args = parser.parse_args()
    try:
        result = verify(args.archive, args.source, args.max_mib)
    except (OSError, ValueError, IndexError, StopIteration, struct.error, zstd.ZstdError) as error:
        parser.exit(1, f"Independent FZC1 readback: {error}\n")
    print(json.dumps(result, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
