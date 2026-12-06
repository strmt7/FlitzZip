"""Independent exact readback of actual single-file CPU FLZIP research comparisons."""

import argparse
import ctypes
import hashlib
import io
import json
import zlib
from collections import Counter
from pathlib import Path

from tools.native_wire_interop import BLOCK, ENTRY, FOOTER, INDEX, PATH_SIZE, decode_cpu_block, open_zstd
from tools.research.independent_scratch_reader import decode, require
from tools.research.native_ppmd_readback import ArchiveReader

MIB = 1024 * 1024


def decode_native_block(
    method: int,
    fill: int,
    payload: bytes,
    expected: bytes,
    version: int,
    zstd: ctypes.CDLL,
    ppmd: ArchiveReader | None,
) -> tuple[bytes, int | None]:
    """Decode an admitted actual CPU block independently and compare its complete original bytes."""
    extent = len(expected)
    kind = None
    if method == 14:
        require(
            version >= 12 and fill == 0 and 4096 <= extent <= 8 * MIB and 2 < len(payload) < extent,
            "kind 14 differs",
        )
        kind, width = payload[:2]
        if kind == 12:
            require(version >= 15 and width == 2, "native lag-16 subtype version differs")
            raw = decode_cpu_block(method, fill, payload, extent, zstd)
        else:
            raw = decode(payload[2:], kind, width, extent)
    elif method == 16:
        require(version >= 14 and fill == 0 and ppmd is not None, "native PPMd requires its separate reader")
        raw = ppmd.restore(payload, expected)
    else:
        require(method != 15 or version >= 13, "native LZMA2 version differs")
        raw = decode_cpu_block(method, fill, payload, extent, zstd)
    require(len(raw) == extent and raw == expected, "independent native block differs")
    return raw, kind


def verify(archive: Path, source: Path, library: Path, max_mib: int = 128, *, ppmd_library: Path | None = None) -> dict:
    """Compare every native block to its original bytes without invoking the FlitzZip decoder."""
    limit = max_mib * MIB
    require(1 <= max_mib <= 128 and 0 < source.stat().st_size <= limit, "source extent differs")
    require(FOOTER.size <= archive.stat().st_size <= limit + MIB, "archive extent differs")
    wire = archive.read_bytes()
    magic, version, start, size = FOOTER.unpack_from(wire, len(wire) - FOOTER.size)
    require(magic == b"SUZF" and 1 <= version <= 16 and start + size == len(wire) - FOOTER.size, "footer differs")
    index = io.BytesIO(wire[start : start + size])
    require(INDEX.unpack(index.read(INDEX.size)) == (b"SUZP", version, 1), "index differs")
    (name_bytes,) = PATH_SIZE.unpack(index.read(PATH_SIZE.size))
    name = index.read(name_bytes).decode("utf-8")
    require(name == source.name, "source name differs")
    directory, decoded, offset, stored, crc, count = ENTRY.unpack(index.read(ENTRY.size))
    require(directory == 0 and decoded == source.stat().st_size and offset == 0 and stored == start, "entry differs")
    require(count <= (size - index.tell()) // BLOCK.size, "block count differs")
    zstd = open_zstd(library)
    ppmd = ArchiveReader(ppmd_library) if ppmd_library else None
    methods: Counter[int] = Counter()
    subtypes: Counter[int] = Counter()
    checksum = position = total = 0
    with source.open("rb") as original:
        for _ in range(count):
            method, fill, extent, relative, length = BLOCK.unpack(index.read(BLOCK.size))
            require(0 < extent <= 16 * MIB and extent <= decoded - total, "decoded extent differs")
            require(length <= stored - position and (method == 1 or relative == position), "payload extent differs")
            payload = wire[position : position + length]
            expected = original.read(extent)
            require(len(expected) == extent, "original block extent differs")
            raw, kind = decode_native_block(method, fill, payload, expected, version, zstd, ppmd)
            if kind is not None:
                subtypes[kind] += 1
            position += length
            total += extent
            checksum = zlib.crc32(raw, checksum)
            methods[method] += 1
        require(not original.read(1), "source has trailing bytes")
    require(position == stored and total == decoded and checksum == crc and index.tell() == size, "readback differs")
    return {
        "case": name,
        "wire_version": version,
        "archive_bytes": len(wire),
        "archive_sha256": hashlib.sha256(wire).hexdigest(),
        "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "decoded_bytes": decoded,
        "crc32": crc,
        "methods": dict(methods),
        "structured_subtypes": dict(subtypes),
    }


def main() -> int:
    """Read one explicit archive/source pair and print the independent exact receipt."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("--zstd-library", type=Path, required=True)
    parser.add_argument("--ppmd-library", type=Path, help="separately supplied libarchive for native method 16")
    parser.add_argument("--max-mib", type=int, default=128)
    arguments = parser.parse_args()
    print(
        json.dumps(
            verify(
                arguments.archive,
                arguments.source,
                arguments.zstd_library,
                arguments.max_mib,
                ppmd_library=arguments.ppmd_library,
            )
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
