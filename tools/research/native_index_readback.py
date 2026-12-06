"""Independent exact recovery of native ordinary and compact index byte streams."""

import ctypes
import io
import struct
import zlib

from tools.native_wire_interop import BLOCK, ENTRY, FOOTER, INDEX, PATH_SIZE, decode_zstd_frame
from tools.research.independent_scratch_reader import require

COMPACT = struct.Struct("<4sIIIII")
LANE_MAGIC = b"SUZL0001"
LANE_LENGTHS = struct.Struct("<12I")
WORD = struct.Struct("<I")
MAX_INDEX = 8 * 1024**2


def exact_read(stream: io.BytesIO, size: int) -> bytes:
    """Read one exact extent from an independently bounded in-memory lane."""
    data = stream.read(size)
    require(len(data) == size, "compact index lane is incomplete")
    return data


def unsigned(stream: io.BytesIO) -> int:
    """Read one canonical base-128 integer using Python's independent integer arithmetic."""
    value = 0
    for shift in range(0, 64, 7):
        byte = exact_read(stream, 1)[0]
        require(shift != 63 or byte <= 1, "compact index lane integer differs")
        value |= (byte & 127) << shift
        if byte < 128:
            require(shift == 0 or byte != 0, "compact index lane integer is noncanonical")
            return value
    raise ValueError("compact index lane integer extent differs")


def residual(stream: io.BytesIO, predictor: int) -> int:
    """Recover one original unsigned field from its signed residual and predictor."""
    code = unsigned(stream)
    value = predictor + (code // 2 if code % 2 == 0 else -(code // 2) - 1)
    require(0 <= value < 2**64, "compact index lane residual differs")
    return value


def read_lanes(encoded: bytes, raw_size: int) -> bytes:
    """Independently reconstruct every original native index byte from complete decoded lanes."""
    source = io.BytesIO(encoded)
    require(exact_read(source, len(LANE_MAGIC)) == LANE_MAGIC, "compact index lane magic differs")
    header = exact_read(source, INDEX.size)
    tag, version, count = INDEX.unpack(header)
    require(tag == b"SUZP" and version == 17, "compact index lane header differs")
    lanes = [io.BytesIO(exact_read(source, length)) for length in LANE_LENGTHS.unpack(exact_read(source, 48))]
    require(source.tell() == len(encoded) and count <= (raw_size - INDEX.size) // 35, "compact lane count differs")
    paths, flags, extents, offsets, stored, checksums, counts, packed, kinds, fills, decoded, encoded_fields = lanes
    result = bytearray(header)
    previous = b""
    physical_cursor = 0
    for _ in range(count):
        prefix, suffix = unsigned(paths), unsigned(paths)
        require(prefix <= len(previous) and prefix + suffix <= 32 * 1024, "compact lane path extent differs")
        path = previous[:prefix] + exact_read(paths, suffix)
        previous = path
        flag = exact_read(flags, 1)[0]
        extent = unsigned(extents)
        position = residual(offsets, physical_cursor)
        compressed = residual(stored, extent)
        physical_cursor = max(physical_cursor, position + compressed)
        checksum = WORD.unpack(exact_read(checksums, WORD.size))[0]
        blocks = unsigned(counts)
        require(flag <= 2 and (flag != 2 or blocks <= 1), "compact lane entry kind differs")
        extra = (4 if blocks == 0 else 8) if flag == 2 else 0
        require(
            len(result) + 35 + len(path) + extra + blocks * BLOCK.size <= raw_size,
            "compact lane entry extent differs",
        )
        result.extend(PATH_SIZE.pack(len(path)))
        result.extend(path)
        result.extend(ENTRY.pack(flag, extent, position, compressed, checksum, blocks))
        if flag == 2:
            result.extend(WORD.pack(unsigned(packed)))
            if blocks:
                result.extend(exact_read(packed, WORD.size))
        logical = physical = 0
        for _ in range(blocks):
            method, fill = exact_read(kinds, 1)[0], exact_read(fills, 1)[0]
            require(logical <= extent, "compact lane block geometry differs")
            block_size = residual(decoded, extent - logical)
            block_offset = residual(encoded_fields, physical)
            block_stored = residual(encoded_fields, block_size)
            result.extend(BLOCK.pack(method, fill, block_size, block_offset, block_stored))
            logical += block_size
            physical += block_stored
    require(
        len(result) == raw_size and all(lane.tell() == len(lane.getbuffer()) for lane in lanes),
        "compact index lane recovery differs",
    )
    return bytes(result)


def read_index_bytes(wire: bytes, zstd: ctypes.CDLL | None = None) -> tuple[int, int, bytes, str | None]:
    """Return footer version, physical index start, original serialized records and optional compact layout."""
    magic, version, start, size = FOOTER.unpack_from(wire, len(wire) - FOOTER.size)
    require(magic == b"SUZF" and 1 <= version <= 17 and start + size == len(wire) - FOOTER.size, "footer differs")
    index = wire[start : start + size]
    if version != 17:
        return version, start, index, None
    require(zstd is not None and size > COMPACT.size, "compact index requires an independent Zstd reader")
    tag, version_tag, representation, raw_size, decoded_size, crc = COMPACT.unpack_from(index)
    require(
        tag == b"SUZC"
        and version_tag == 17
        and representation in (0, 1)
        and 4096 <= raw_size <= MAX_INDEX
        and 0 < decoded_size <= MAX_INDEX
        and size < raw_size
        and (representation == 1 or raw_size == decoded_size),
        "compact index envelope differs",
    )
    decoded = decode_zstd_frame(index[COMPACT.size :], decoded_size, zstd)
    raw = read_lanes(decoded, raw_size) if representation else decoded
    require(len(raw) == raw_size and zlib.crc32(raw) == crc, "compact index CRC differs")
    require(INDEX.unpack_from(raw)[:2] == (b"SUZP", version), "compact decoded index version differs")
    return version, start, raw, "lanes" if representation else "plain"
