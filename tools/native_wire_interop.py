"""Check the public CPU writer against one fixed FLZIP fixture, without using the product reader."""

import argparse
import ctypes
import io
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

FOOTER = struct.Struct("<4sIQQ")
INDEX = struct.Struct("<4sII")
PATH_SIZE = struct.Struct("<H")
ENTRY = struct.Struct("<BQQQII")
BLOCK = struct.Struct("<BBIQI")

# Each real file lists its expected wire methods and the exact bytes for each block.
# None marks a directory, while an empty tuple marks a zero-byte regular file.
BLOCK_BYTES = 256 * 1024
FIXTURE = {
    "input/": None,
    "input/00-café.bin": ((0, b"\x00\x01\xfe\x11\xe2"),),
    "input/empty.bin": (),
    "input/空/": None,
    "input/空/empty-dir/": None,
    "input/空/mixed.bin": ((8, b"abcddcba" * (BLOCK_BYTES // 8)), (1, b"F" * BLOCK_BYTES), (2, b"abc" * 42 + b"a")),
}


def open_zstd(library: Path) -> ctypes.CDLL:
    """Bind the upstream frame and one-shot decode API from the explicitly chosen library."""
    zstd = ctypes.CDLL(str(library.resolve(strict=True)))
    zstd.ZSTD_findFrameCompressedSize.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
    zstd.ZSTD_findFrameCompressedSize.restype = ctypes.c_size_t
    zstd.ZSTD_getFrameContentSize.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
    zstd.ZSTD_getFrameContentSize.restype = ctypes.c_ulonglong
    zstd.ZSTD_decompress.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
    zstd.ZSTD_decompress.restype = ctypes.c_size_t
    return zstd


def decode_cpu_block(method: int, fill: int, encoded: bytes, size: int, zstd: ctypes.CDLL) -> bytes:
    """Decode only a known fixture block. The caller supplies its expected output size from the source bytes."""
    if method == 0 and len(encoded) == size:
        return encoded
    if method == 1 and not encoded:
        return bytes([fill]) * size
    if method == 2 and 0 < len(encoded) < size:
        stream = zlib.decompressobj()
        decoded = stream.decompress(encoded, size + 1)
        if stream.eof and not stream.unused_data and not stream.unconsumed_tail:
            return decoded
    if method == 8 and 0 < len(encoded) < size:
        if zstd.ZSTD_findFrameCompressedSize(encoded, len(encoded)) != len(encoded):
            raise ValueError("expected exactly one Zstandard frame")
        if zstd.ZSTD_getFrameContentSize(encoded, len(encoded)) != size:
            raise ValueError("unexpected Zstandard frame content size")
        decoded = ctypes.create_string_buffer(size)
        if zstd.ZSTD_decompress(decoded, size, encoded, len(encoded)) == size:
            return decoded.raw
    raise ValueError(f"invalid CPU fixture block for method {method}")


def check_entry(name: str, index: io.BytesIO, payload: bytes, zstd: ctypes.CDLL) -> tuple[int, int]:
    """Check each descriptor, independently decode it in memory and return the member's absolute payload window."""
    directory, size, start, stored, crc, count = ENTRY.unpack(index.read(ENTRY.size))
    expected = FIXTURE[name]
    if directory != int(expected is None) or start + stored > len(payload):
        raise ValueError(f"invalid entry kind or absolute payload window for {name}")
    blocks = expected or ()
    if count != len(blocks) or size != sum(len(data) for _, data in blocks):
        raise ValueError(f"unexpected block count or decoded size for {name}")

    cursor = 0
    checksum = 0
    for expected_method, data in blocks:
        method, fill, decoded_size, offset, length = BLOCK.unpack(index.read(BLOCK.size))
        if (method, decoded_size) != (expected_method, len(data)):
            raise ValueError(f"unexpected method or decoded length for {name}")
        # A Fill has no encoded extent. All other offsets are relative to this member, even after a Fill.
        if method != 1 and (fill != 0 or offset != cursor):
            raise ValueError(f"invalid fill byte or relative payload offset for {name}")
        if cursor + length > stored:
            raise ValueError(f"block exceeds the member payload for {name}")
        encoded = payload[start + cursor : start + cursor + length]
        decoded = decode_cpu_block(method, fill, encoded, len(data), zstd)
        if decoded != data:
            raise ValueError(f"decoded source bytes differ for {name}, method {method}")
        checksum = zlib.crc32(decoded, checksum)
        cursor += length
    if (cursor, checksum) != (stored, crc):
        raise ValueError(f"stored length or decoded CRC-32 differs for {name}")
    return start, start + stored


def check_wire(wire: bytes, zstd: ctypes.CDLL) -> None:
    """Compare the complete writer-owned byte sequence against the fixed manifest and v6 layout."""
    magic, version, offset, size = FOOTER.unpack(wire[-FOOTER.size :])
    if (magic, version) != (b"SUZF", 6) or offset + size != len(wire) - FOOTER.size:
        raise ValueError("unexpected v6 footer or index extent")
    index = io.BytesIO(wire[offset : offset + size])
    if INDEX.unpack(index.read(INDEX.size)) != (b"SUZP", version, len(FIXTURE)):
        raise ValueError("unexpected index magic, version or entry count")
    payload = wire[:offset]
    seen = set()
    windows = []
    for _ in FIXTURE:
        (name_size,) = PATH_SIZE.unpack(index.read(PATH_SIZE.size))
        name = index.read(name_size).decode("utf-8")
        if name not in FIXTURE or name in seen:
            raise ValueError(f"unexpected or duplicate fixture path {name!r}")
        seen.add(name)
        start, end = check_entry(name, index, payload, zstd)
        if start != end:
            windows.append((start, end))
    if index.tell() != size:
        raise ValueError("index does not end after its last block descriptor")
    cursor = 0
    for start, end in sorted(windows):
        if start != cursor:
            raise ValueError("fixture payload windows have a gap or overlap")
        cursor = end
    if cursor != offset:
        raise ValueError("fixture payload windows do not end at the index")


def run(cli: Path, work_root: Path | None, zstd: ctypes.CDLL) -> None:
    """Run the public writer inside a private fixture directory and check its output before cleanup."""
    with tempfile.TemporaryDirectory(prefix="flitzzip-native-interop-", dir=work_root) as work:
        root = Path(work)
        for name, blocks in FIXTURE.items():
            path = root / name
            if blocks is None:
                path.mkdir()
            else:
                path.write_bytes(b"".join(data for _, data in blocks))
        archive = root / "cpu.flzip"
        options = ["compress", "--format", "flzip", "--force-cpu", "--block-size-kib", str(BLOCK_BYTES // 1024)]
        subprocess.run([cli, *options, "--output", archive, root / "input"], stdout=subprocess.DEVNULL, check=True)
        # The complete source is 513 KiB rounded up. Even storing every block raw fits with metadata in 1 MiB.
        if archive.stat().st_size > 1024 * 1024:
            raise ValueError("unexpected size for the fixed fixture")
        check_wire(archive.read_bytes(), zstd)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", type=Path, required=True, help="built FlitzZip CLI")
    parser.add_argument("--work-root", type=Path, help="parent for the private fixture directory")
    parser.add_argument("--zstd-library", type=Path, help="defaults to libzstd.dll beside the CLI")
    args = parser.parse_args()
    cli = args.cli.resolve(strict=True)
    zstd = open_zstd(args.zstd_library or cli.with_name("libzstd.dll"))
    run(cli, args.work_root, zstd)
    print("compat_interop format=flzip wire_version=6 methods=0,1,2,8 status=passed")


if __name__ == "__main__":
    main()
