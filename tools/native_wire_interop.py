"""Independently decode the CPU writer's wire format and restore current and legacy FLZIP archives."""

import argparse
import ctypes
import hashlib
import io
import json
import lzma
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
Fixture = dict[str, tuple[tuple[int, bytes], ...] | None]

# Each real file lists its expected wire methods and the exact bytes for each block.
# None marks a directory, while an empty tuple marks a zero-byte regular file.
BLOCK_BYTES = 512 * 1024
SPARSE_MOTIF = (b"abc" * (BLOCK_BYTES // 3 + 1))[:BLOCK_BYTES]
SPARSE_DATA = SPARSE_MOTIF[: BLOCK_BYTES // 2] + b"Z" + SPARSE_MOTIF[BLOCK_BYTES // 2 + 1 :]
FIXTURE: Fixture = {
    "input/": None,
    "input/00-café.bin": ((0, b"\x00\x01\xfe\x11\xe2"),),
    "input/empty.bin": (),
    "input/pattern.bin": ((3, b"abc" * 42 + b"a"),),
    "input/sparse.bin": ((7, SPARSE_DATA),),
    "input/空/": None,
    "input/空/empty-dir/": None,
    "input/空/mixed.bin": (
        (8, (b"abcdefghijklmnopqrstuvwxyz0123456789" * (BLOCK_BYTES // 36 + 1))[:BLOCK_BYTES]),
        (1, b"F" * BLOCK_BYTES),
        (2, b"abcdefghijk" * 11 + b"abcdef"),
    ),
}

# A hand-assembled version-one archive. Each line is a complete wire record or its payload.
LEGACY_RAW = bytes.fromhex(
    "000d0a80ff"  # File contents
    "53555a500100000001000000"  # Index header, one entry
    "0900636166c3a92e62696e"  # UTF-8 path café.bin
    "00050000000000000000000000000000000500000000000000d0dd5e2f01000000"  # File metadata and CRC
    "000005000000000000000000000005000000"  # One raw block
    "53555a460100000005000000000000004a00000000000000"  # Footer
)

# Independent CPU recovery fixtures for composition methods emitted by Neutron.
# The version-eleven frame has a two-byte record and one nonrepeating tail byte.
COMPOSITIONS = (
    (9, 11, struct.pack("<BBBBI", 1, 3, ord("G"), 0, 1024), b"G" * 4096),
    (10, 12, bytes((2, 1, ord("P"), 0)), b"P" * 4097),
    (
        11,
        13,
        bytes((2, 0, 0, 0))
        + struct.pack("<BBI", 1, ord("A"), 0)
        + struct.pack("<BBI", 0, 0, 2049)
        + b"B" * 2048
        + b"\x7f",
        b"AB" * 2048 + b"\x7f",
    ),
)


def write_composition_fixture(path: Path, member: str, version: int, method: int, frame: bytes, data: bytes) -> None:
    """Frame one documented composition block and its independently calculated decoded CRC."""
    name = member.encode("utf-8")
    index = (
        INDEX.pack(b"SUZP", version, 1)
        + PATH_SIZE.pack(len(name))
        + name
        + ENTRY.pack(0, len(data), 0, len(frame), zlib.crc32(data), 1)
        + BLOCK.pack(method, 0, len(data), 0, len(frame))
    )
    path.write_bytes(frame + index + FOOTER.pack(b"SUZF", version, len(frame), len(index)))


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


def decode_zstd_frame(encoded: bytes, size: int, zstd: ctypes.CDLL) -> bytes:
    """Decode one exact Zstandard frame with the independently bound library."""
    if zstd.ZSTD_findFrameCompressedSize(encoded, len(encoded)) != len(encoded):
        raise ValueError("expected exactly one Zstandard frame")
    if zstd.ZSTD_getFrameContentSize(encoded, len(encoded)) != size:
        raise ValueError("unexpected Zstandard frame content size")
    decoded = ctypes.create_string_buffer(size)
    if zstd.ZSTD_decompress(decoded, size, encoded, len(encoded)) != size:
        raise ValueError("Zstandard fixture frame failed to decode")
    return decoded.raw


def inverse_numeric(transformed: bytes, kind: int, width: int) -> bytes:
    """Reverse the version-twelve numeric coordinate map with standard-library integers only."""
    if kind not in range(2, 8) or width not in (2, 4, 8):
        raise ValueError("unsupported numeric fixture subtype")
    count = len(transformed) // width
    if kind >= 5:
        count = count // 8 * 8
    extent = count * width
    result = bytearray(extent)
    previous = 0
    mask = (1 << (width * 8)) - 1
    for index in range(count):
        if kind <= 4:
            word = sum(transformed[lane * count + index] << (lane * 8) for lane in range(width))
        else:
            group, bit = divmod(index, 8)
            groups = count // 8
            word = sum(((transformed[lane * groups + group] >> bit) & 1) << lane for lane in range(width * 8))
        if kind in (3, 6):
            word = (previous + ((word >> 1) ^ -(word & 1))) & mask
        elif kind in (4, 7):
            word ^= previous
        previous = word
        result[index * width : (index + 1) * width] = word.to_bytes(width, "little")
    return bytes(result) + transformed[extent:]


def inverse_lag16(transformed: bytes, lag: int) -> bytes:
    """Restore channel-major uint16 modular zigzag planes and the exact original partial row."""
    if not 2 <= lag <= 32:
        raise ValueError("native lag-16 extent differs")
    rows = len(transformed) // (2 * lag)
    words = rows * lag
    output = bytearray(len(transformed))
    for channel in range(lag):
        previous = 0
        base = channel * rows
        for row in range(rows):
            residual = transformed[base + row] | (transformed[words + base + row] << 8)
            previous = (previous + ((residual >> 1) ^ -(residual & 1))) & 0xFFFF
            struct.pack_into("<H", output, 2 * (row * lag + channel), previous)
    output[2 * words :] = transformed[2 * words :]
    return bytes(output)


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
    if method == 3 and 2 <= len(encoded) <= 256 and len(encoded) < size:
        return (encoded * ((size + len(encoded) - 1) // len(encoded)))[:size]
    if method == 7 and 8 < len(encoded) < size:
        period, patches = struct.unpack_from("<II", encoded)
        if not 2 <= period <= 16 * 1024 or period >= size or patches == 0 or len(encoded) != 8 + period + 5 * patches:
            raise ValueError("unexpected sparse fixture layout")
        motif = encoded[8 : 8 + period]
        decoded = bytearray((motif * ((size + period - 1) // period))[:size])
        previous = period - 1
        for patch in range(patches):
            position, value = struct.unpack_from("<IB", encoded, 8 + period + patch * 5)
            if not previous < position < size or decoded[position] == value:
                raise ValueError("unexpected sparse fixture patch")
            decoded[position] = value
            previous = position
        return bytes(decoded)
    if method == 8 and 0 < len(encoded) < size:
        return decode_zstd_frame(encoded, size, zstd)
    if method == 14 and fill == 0 and 2 < len(encoded) < size:
        kind, width = encoded[:2]
        if kind == 12:
            if width != 2 or len(encoded) <= 3:
                raise ValueError("native lag-16 prefix differs")
            return inverse_lag16(decode_zstd_frame(encoded[3:], size, zstd), encoded[2])
        transformed = decode_zstd_frame(encoded[2:], size, zstd)
        return inverse_numeric(transformed, kind, width)
    if method == 15 and fill == 0 and 2 < len(encoded) < size:
        property_value = encoded[0]
        if property_value > 22:
            raise ValueError("native LZMA2 property exceeds its block")
        dictionary = (2 | (property_value & 1)) << (property_value // 2 + 11)
        if dictionary > 1 << (size - 1).bit_length():
            raise ValueError("native LZMA2 dictionary exceeds source geometry")
        stream = lzma.LZMADecompressor(
            format=lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA2, "dict_size": dictionary}]
        )
        decoded = stream.decompress(encoded[1:], max_length=size + 1)
        if len(decoded) == size and stream.eof and not stream.unused_data:
            return decoded
    raise ValueError(f"invalid CPU fixture block for method {method}")


def check_entry(name: str, index: io.BytesIO, payload: bytes, zstd: ctypes.CDLL, fixture: Fixture) -> tuple[int, int]:
    """Check each descriptor, independently decode it in memory and return the member's absolute payload window."""
    directory, size, start, stored, crc, count = ENTRY.unpack(index.read(ENTRY.size))
    expected = fixture[name]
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


def check_wire(wire: bytes, zstd: ctypes.CDLL, fixture: Fixture, expected_version: int) -> None:
    """Compare the complete writer-owned bytes against the fixed manifest and native layout."""
    magic, version, offset, size = FOOTER.unpack(wire[-FOOTER.size :])
    if (magic, version) != (b"SUZF", expected_version) or offset + size != len(wire) - FOOTER.size:
        raise ValueError("unexpected native footer or index extent")
    index = io.BytesIO(wire[offset : offset + size])
    if INDEX.unpack(index.read(INDEX.size)) != (b"SUZP", version, len(fixture)):
        raise ValueError("unexpected index magic, version or entry count")
    payload = wire[:offset]
    seen = set()
    windows = []
    for _ in fixture:
        (name_size,) = PATH_SIZE.unpack(index.read(PATH_SIZE.size))
        name = index.read(name_size).decode("utf-8")
        if name not in fixture or name in seen:
            raise ValueError(f"unexpected or duplicate fixture path {name!r}")
        seen.add(name)
        start, end = check_entry(name, index, payload, zstd, fixture)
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


def assert_restored_tree(destination: Path, entries: dict[str, bytes | None]) -> None:
    """Compare a restored directory against the expected complete namespace and file bytes."""
    paths = {
        path.relative_to(destination).as_posix() + ("/" if path.is_dir() else "") for path in destination.rglob("*")
    }
    if paths != entries.keys():
        raise ValueError(f"unexpected restored paths in {destination.name}")
    for name, data in entries.items():
        if data is not None and (destination / name).read_bytes() != data:
            raise ValueError(f"restored file differs from fixture: {name}")


def check_recovery(
    cli: Path,
    archive: Path,
    destination: Path,
    entries: dict[str, bytes | None],
    version: int,
    methods: tuple[int, ...],
    packed_counts: tuple[int, int] | None = None,
) -> None:
    """Compare public inspection, CPU readback and the restored namespace with the fixed manifest."""
    wire = archive.read_bytes()
    inspection = json.loads(subprocess.check_output([cli, "inspect", "--summary", "--json", archive], timeout=120))
    expected_methods = [{"id": method, "blocks": methods.count(method)} for method in sorted(set(methods))]
    if inspection["wire_version"] != version or inspection["block_methods"] != expected_methods:
        raise ValueError(f"unexpected wire version or block inventory in {archive.name}")
    if (
        packed_counts is not None
        and (inspection.get("packed_members"), inspection.get("packed_groups")) != packed_counts
    ):
        raise ValueError("native packed-member inventory differs")
    expected_size = sum(len(data) for data in entries.values() if data is not None)
    if inspection["entries"] != len(entries) or inspection["declared_output_bytes"] != expected_size:
        raise ValueError(f"unexpected entry count or declared size in {archive.name}")
    report = json.loads(subprocess.check_output([cli, "verify", "--json", "--force-cpu", archive], timeout=120))
    if report["readback"] != "complete" or report["gpu_used"] is not False or report["decoded_bytes"] != expected_size:
        raise ValueError(f"incomplete CPU readback of {archive.name}")
    digest = hashlib.sha256(wire).hexdigest()
    subprocess.run(
        [cli, "extract", "--force-cpu", "--expect-sha256", digest, "--output", destination, archive],
        stdout=subprocess.DEVNULL,
        check=True,
        timeout=120,
    )
    assert_restored_tree(destination, entries)
    if archive.read_bytes() != wire:
        raise ValueError(f"recovery changed {archive.name}")


def check_selected_recovery(cli: Path, archive: Path, destination: Path, member: str, expected: bytes) -> None:
    """Check selective staged refusal and retry against an occupied root and independently hashed input."""
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    target = destination / member
    target.parent.mkdir(parents=True)
    previous = b"previous file\n"
    unrelated = b"keep this file\n"
    target.write_bytes(previous)
    (destination / "keep.txt").write_bytes(unrelated)
    tree = {parent.as_posix() + "/": None for parent in Path(member).parents if parent != Path(".")}
    occupied = tree | {member: previous, "keep.txt": unrelated}
    restore = [cli, "extract", "--force-cpu", "--validate-before-publish", "--member", member, "--output", destination]
    source = ["--expect-sha256", digest, "--", archive]

    refusals = (
        (source, b"overwrite"),
        (["--overwrite", "--expect-sha256", "0" * 64, "--", archive], b"SHA-256 does not match"),
    )
    for flags, diagnostic in refusals:
        refused = subprocess.run([*restore, *flags], check=False, capture_output=True, timeout=120)
        if refused.returncode != 1 or diagnostic not in refused.stderr:
            raise ValueError(f"expected {diagnostic!r} for {member}: {refused.stderr!r}")
        assert_restored_tree(destination, occupied)

    output = subprocess.check_output([*restore, "--overwrite", *source], timeout=120)
    if not any(row.startswith(b"entries=1 ") and row.endswith(b" scope=member") for row in output.splitlines()):
        raise ValueError(f"recovery did not report one selected member for {member}")
    assert_restored_tree(destination, tree | {member: expected, "keep.txt": unrelated})
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise ValueError(f"selective recovery changed {archive.name}")


def check_structured_writer(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Create a real v12 numeric archive and an ordinary control, then independently recover it."""
    member = "numeric.bin"
    data = b"".join(struct.pack("<I", index * 101 + (index // 97) * 19) for index in range(16384))
    source = root / member
    source.write_bytes(data)
    archive = root / "structured.flzip"
    ordinary = root / "ordinary.flzip"
    options = ["compress", "--force-cpu", "--workers", "1", "--block-size-kib", "256", "--compression-level", "5"]
    for target, extra in ((ordinary, []), (archive, ["--cpu-structured"])):
        subprocess.run(
            [cli, *options, *extra, "--verify-after-write", "--output", target, source],
            stdout=subprocess.DEVNULL,
            check=True,
            timeout=120,
        )
    if archive.stat().st_size >= ordinary.stat().st_size:
        raise ValueError("structured writer did not improve the actual ordinary archive")
    check_wire(archive.read_bytes(), zstd, {member: ((14, data),)}, 12)
    check_recovery(cli, archive, root / "structured-restored", {member: data}, 12, (14,))
    check_selected_recovery(cli, archive, root / "structured-selected", member, data)


def general_prose_fixture() -> bytes:
    """Produce a bounded nonperiodic general-data fixture with a fixed recurring vocabulary."""
    words = (
        b"archive",
        b"independent",
        b"restore",
        b"storage",
        b"portable",
        b"compression",
        b"record",
        b"stream",
        b"source",
        b"byte",
        b"buffer",
        b"policy",
        b"window",
        b"context",
        b"memory",
        b"exact",
    )
    state = 0x61E2FF39
    result = bytearray()
    for _ in range(4096):
        result.extend(b"The ")
        for _ in range(7):
            state ^= state << 13
            state ^= state >> 17
            state ^= state << 5
            state &= 0xFFFFFFFF
            result.extend(words[state % len(words)])
            result.extend(b" ")
        result.extend(b"is retained in the ordered archive.\n")
    return bytes(result)


def check_lzma2_writer(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Create a real version-thirteen portfolio archive and independently decode its raw LZMA2 frame."""
    member = "prose.txt"
    data = general_prose_fixture()
    source = root / member
    source.write_bytes(data)
    archive = root / "portfolio.flzip"
    previous = root / "combined.flzip"
    options = ["compress", "--force-cpu", "--workers", "1", "--block-size-kib", "512", "--compression-level", "9"]
    for target, flags in ((previous, ["--cpu-maximum", "--cpu-structured"]), (archive, ["--cpu-portfolio"])):
        subprocess.run(
            [cli, *options, *flags, "--verify-after-write", "--output", target, source],
            stdout=subprocess.DEVNULL,
            check=True,
            timeout=120,
        )
    if archive.stat().st_size >= previous.stat().st_size:
        raise ValueError("complete CPU portfolio did not improve the general fixture")
    check_wire(archive.read_bytes(), zstd, {member: ((15, data),)}, 13)
    check_recovery(cli, archive, root / "lzma2-restored", {member: data}, 13, (15,))
    check_selected_recovery(cli, archive, root / "lzma2-selected", member, data)


def channel_fixture() -> bytes:
    """Generate the exact independent five-channel modular source with a partial row."""
    extent = 512 * 1024 + 3
    state = 0x61E2FF39
    values = [1111, 13111, 27111, 42111, 55111]
    result = bytearray()
    for index in range(extent // 2):
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        channel = index % len(values)
        values[channel] = (values[channel] + state % 7 - 3) & 0xFFFF
        result.extend(struct.pack("<H", values[channel]))
    result.extend(bytes([23]) * (extent - len(result)))
    return bytes(result)


def check_lag16_writer(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Exercise the version-fifteen compact subtype and independent complete restoration."""
    member = "channels.bin"
    data = channel_fixture()
    source = root / member
    source.write_bytes(data)
    archive = root / "lag16.flzip"
    subprocess.run(
        [
            cli,
            "compress",
            "--force-cpu",
            "--cpu-structured",
            "--workers",
            "1",
            "--block-size-kib",
            "1024",
            "--compression-level",
            "5",
            "--verify-after-write",
            "--output",
            archive,
            source,
        ],
        stdout=subprocess.DEVNULL,
        check=True,
        timeout=120,
    )
    wire = archive.read_bytes()
    if wire[:3] != bytes([12, 2, 5]):
        raise ValueError("native lag-16 candidate prefix differs")
    check_wire(wire, zstd, {member: ((14, data),)}, 15)
    check_recovery(cli, archive, root / "lag16-restored", {member: data}, 15, (14,))
    check_selected_recovery(cli, archive, root / "lag16-selected", member, data)


def conditional_fixture() -> bytes:
    """Generate the fixed original order-two source used by the isolated pinned SDK reference."""
    state = 0x61E2FF39
    previous, current = 3, 11
    result = bytearray()
    for _ in range(512 * 1024):
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        next_value = (previous * 31 + current * 17 + (state & 3) * 5) % 26
        result.append(ord("a") + next_value)
        previous, current = current, next_value
    return bytes(result)


def check_ppmd_writer(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Compare the native writer with an independent known SDK frame and independently assembled wire."""
    member = "markov.bin"
    data = conditional_fixture()
    source = root / member
    source.write_bytes(data)
    archive = root / "ppmd.flzip"
    prior = root / "ppmd-prior-portfolio.flzip"
    default = root / "ppmd-default-density.flzip"
    options = ["compress", "--force-cpu", "--workers", "1", "--block-size-kib", "512", "--verify-after-write"]
    for target, flags in (
        (prior, ["--cpu-portfolio", "--compression-level", "9"]),
        (archive, ["--cpu-density", "--compression-level", "9"]),
        (default, ["--cpu-density"]),
    ):
        subprocess.run(
            [cli, *options, *flags, "--output", target, source], stdout=subprocess.DEVNULL, check=True, timeout=120
        )
    check_wire(prior.read_bytes(), zstd, {member: ((15, data),)}, 13)
    if (
        hashlib.sha256(prior.read_bytes()).hexdigest()
        != "d6a1d46c71f2bf60b1b6d9d5dc0d208c6d915d5b4520390de7b37e8e5bf96f2d"
    ):
        raise ValueError("preceding CPU portfolio wire differs")
    if archive.stat().st_size >= prior.stat().st_size or default.read_bytes() != archive.read_bytes():
        raise ValueError("density profile does not preserve prior mode and implied effort")
    for invalid in (
        ["--cpu-density"],
        ["--force-cpu", "--cpu-density", "--cpu-portfolio"],
        ["--force-cpu", "--cpu-density", "--cpu-maximum"],
        ["--force-cpu", "--cpu-density", "--cpu-structured"],
        ["--force-cpu", "--cpu-density", "--format", "zip"],
    ):
        target = root / "rejected-density.flzip"
        result = subprocess.run(
            [cli, "compress", *invalid, "--output", target, source],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
            timeout=120,
        )
        if result.returncode == 0 or target.exists():
            raise ValueError("incompatible density request was admitted")
    wire = archive.read_bytes()
    magic, version, index_offset, _ = FOOTER.unpack_from(wire, len(wire) - FOOTER.size)
    if (magic, version) != (b"SUZF", 14):
        raise ValueError("native PPMd version differs")
    frame = wire[:index_offset]
    if hashlib.sha256(frame).hexdigest() != "722cbd87559fe7f8845c7a0ac9aaff7399d5aa3a4ee4106f71879e1bb297e555":
        raise ValueError("native PPMd frame differs from isolated pinned SDK reference")
    expected = root / "ppmd-expected.flzip"
    write_composition_fixture(expected, member, 14, 16, frame, data)
    if expected.read_bytes() != wire:
        raise ValueError("native PPMd outer wire differs")
    check_recovery(cli, archive, root / "ppmd-restored", {member: data}, 14, (16,))
    check_selected_recovery(cli, archive, root / "ppmd-selected", member, data)


def check_packed_fixture(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Read an independently assembled version-16 group with directory and empty-file interleaving."""
    first = b"alpha: related exact text in one group\n" * 128 + b"first-tail"
    second = b"beta: related exact text in one group\n" * 160 + b"second-tail"
    group = first + second
    frame = bytes.fromhex(
        "28b52ffd64552a750200f403616c7068613a2072656c61746564206578616374207465787420696e206f6e652067726f"
        "75700a66697273742d7461696c6265747365636f6e642d7461696c03100597977ac024ffad46f54ff6d4b5fc"
    )
    if decode_zstd_frame(frame, len(group), zstd) != group:
        raise ValueError("independent packed group source differs")

    def row(name: str, data: bytes, flag: int, offset: int = 0) -> bytes:
        """Construct the explicit index fields without using the product writer."""
        path = name.encode("utf-8")
        packed = flag == 2
        leader = packed and offset == 0
        result = PATH_SIZE.pack(len(path)) + path
        result += ENTRY.pack(
            flag, len(data), 0 if packed else len(frame), len(frame) if packed else 0, zlib.crc32(data), int(leader)
        )
        if packed:
            result += struct.pack("<I", offset)
        if leader:
            result += struct.pack("<I", zlib.crc32(group))
            result += BLOCK.pack(8, 0, len(group), 0, len(frame))
        return result

    index = INDEX.pack(b"SUZP", 16, 4) + b"".join(
        (
            row("first.txt", first, 2),
            row("nested/", b"", 1),
            row("nested/empty.txt", b"", 0),
            row("nested/second.txt", second, 2, len(first)),
        )
    )
    archive = root / "packed-independent.flzip"
    archive.write_bytes(frame + index + FOOTER.pack(b"SUZF", 16, len(frame), len(index)))
    entries = {"first.txt": first, "nested/": None, "nested/empty.txt": b"", "nested/second.txt": second}
    check_recovery(cli, archive, root / "packed-restored", entries, 16, (8, 8), (2, 1))
    check_selected_recovery(cli, archive, root / "packed-selected", "nested/second.txt", second)


def encode_index_fixture_frame(data: bytes, zstd: ctypes.CDLL, prefix: bytes = b"") -> bytes:
    """Create an independent checksummed ordinary or prefix frame using the public Zstandard API."""
    signatures = (
        ("ZSTD_createCCtx", [], ctypes.c_void_p),
        ("ZSTD_freeCCtx", [ctypes.c_void_p], ctypes.c_size_t),
        ("ZSTD_CCtx_setParameter", [ctypes.c_void_p, ctypes.c_int, ctypes.c_int], ctypes.c_size_t),
        ("ZSTD_compressBound", [ctypes.c_size_t], ctypes.c_size_t),
        ("ZSTD_CCtx_refPrefix", [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t], ctypes.c_size_t),
        (
            "ZSTD_compress2",
            [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t],
            ctypes.c_size_t,
        ),
        ("ZSTD_isError", [ctypes.c_size_t], ctypes.c_uint),
    )
    for name, arguments, result in signatures:
        function = getattr(zstd, name)
        function.argtypes, function.restype = arguments, result
    context = zstd.ZSTD_createCCtx()
    if not context:
        raise ValueError("independent compact index encoder allocation failed")
    try:
        for parameter, value in ((100, 3), (101, 23), (200, 1), (201, 1), (400, 0)):
            if zstd.ZSTD_isError(zstd.ZSTD_CCtx_setParameter(context, parameter, value)):
                raise ValueError("independent compact index encoder parameter differs")
        if prefix and zstd.ZSTD_isError(zstd.ZSTD_CCtx_refPrefix(context, prefix, len(prefix))):
            raise ValueError("independent prefix reference differs")
        capacity = zstd.ZSTD_compressBound(len(data))
        output = ctypes.create_string_buffer(capacity)
        count = zstd.ZSTD_compress2(context, output, capacity, data, len(data))
        if zstd.ZSTD_isError(count):
            raise ValueError("independent compact index frame encode failed")
        return output.raw[:count]
    finally:
        zstd.ZSTD_freeCCtx(context)


def compact_fixture_var(value: int) -> bytes:
    """Form a canonical little-endian base-128 integer for the independent fixture."""
    output = bytearray()
    while value >= 128:
        output.append((value & 127) | 128)
        value >>= 7
    output.append(value)
    return bytes(output)


def compact_fixture_indexes(entries: dict[str, bytes | None]) -> tuple[bytes, bytes, bytes]:
    """Assemble exact ordinary and lane index records for sequential raw fixture members."""
    payload = bytearray()
    header = INDEX.pack(b"SUZP", 17, len(entries))
    raw = bytearray(header)
    lanes = [bytearray() for _ in range(12)]
    previous = b""
    for name, data in entries.items():
        path = name.encode("utf-8")
        content = data or b""
        flag = int(data is None)
        count = int(bool(content))
        crc = zlib.crc32(content)
        raw.extend(PATH_SIZE.pack(len(path)) + path)
        raw.extend(ENTRY.pack(flag, len(content), len(payload), len(content), crc, count))
        if count:
            raw.extend(BLOCK.pack(0, 0, len(content), 0, len(content)))
        prefix = next(
            (i for i, (a, b) in enumerate(zip(path, previous, strict=False)) if a != b), min(len(path), len(previous))
        )
        lanes[0].extend(compact_fixture_var(prefix) + compact_fixture_var(len(path) - prefix) + path[prefix:])
        lanes[1].append(flag)
        lanes[2].extend(compact_fixture_var(len(content)))
        lanes[3].append(0)  # Each original offset equals the previous complete physical extent.
        lanes[4].append(0)  # The stored extent equals the original extent.
        lanes[5].extend(struct.pack("<I", crc))
        lanes[6].append(count)
        if count:
            lanes[8].append(0)
            lanes[9].append(0)
            lanes[10].append(0)
            lanes[11].extend(b"\0\0")
        previous = path
        payload.extend(content)
    transformed = b"SUZL0001" + header + struct.pack("<12I", *(len(lane) for lane in lanes)) + b"".join(lanes)
    return bytes(payload), bytes(raw), transformed


def check_compact_index_fixtures(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Read independent native version-17 plain and lane metadata with exact selected recovery."""
    entries = {"folder/": None, "folder/empty.txt": b""}
    entries.update({f"folder/member-{i:03d}.bin": f"original member {i}".encode() for i in range(96)})
    payload, original, transformed = compact_fixture_indexes(entries)
    for representation, decoded in enumerate((original, transformed)):
        layout = "lanes" if representation else "plain"
        frame = encode_index_fixture_frame(decoded, zstd)
        if decode_zstd_frame(frame, len(decoded), zstd) != decoded:
            raise ValueError("independent compact fixture frame differs")
        envelope = struct.pack(
            "<4sIIIII", b"SUZC", 17, representation, len(original), len(decoded), zlib.crc32(original)
        )
        stored = envelope + frame
        archive = root / f"compact-{layout}.flzip"
        archive.write_bytes(payload + stored + FOOTER.pack(b"SUZF", 17, len(payload), len(stored)))
        check_recovery(cli, archive, root / f"compact-{layout}-restored", entries, 17, (0,) * 96)
        inventory = json.loads(subprocess.check_output([cli, "inspect", "--summary", "--json", archive], timeout=120))
        if (
            inventory.get("index_representation") != layout
            or inventory.get("decoded_index_bytes") != len(original)
            or inventory.get("stored_index_bytes") != len(stored)
        ):
            raise ValueError("independent compact index inventory differs")
        member = "folder/member-075.bin"
        check_selected_recovery(cli, archive, root / f"compact-{layout}-selected", member, entries[member])


def history_fixture(zstd: ctypes.CDLL) -> tuple[bytes, bytes, dict[str, bytes | None]]:
    """Form exact original snapshots and a direct history recipe using independent wire records."""
    state = 0x31415927
    base = bytearray()
    for _ in range(16384):
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        base.append(state & 255)
    first = bytes(base)
    note = b"independent literal history fixture"
    base[7000:7128] = b"Q" * 128
    second = bytes(base)
    base[12000:12128] = b"X" * 128
    third = bytes(base)
    none = 0xFFFFFFFF
    slab = first + note
    payload = bytearray(slab)
    units = [
        struct.pack("<IIBBHIQI", len(first), zlib.crc32(first), 0, 0, 0, 0, 0, 0),
        struct.pack("<IIBBHIQI", len(note), zlib.crc32(note), 0, 0, 0, 0, len(first), 0),
        struct.pack("<IIBBHIQI", 0, 0, 0, 0, 0, none, 0, 0),
    ]
    for depth, owner, original, earlier in ((1, 0, second, first), (2, 3, third, second)):
        frame = encode_index_fixture_frame(original, zstd, earlier)
        if len(frame) >= len(original):
            raise ValueError("independent history frame did not reduce its original")
        units.append(
            struct.pack("<IIBBHIQI", len(original), zlib.crc32(original), 1, depth, 0, owner, len(payload), len(frame))
        )
        payload.extend(frame)
    members = (
        ("v1/", none, None),
        ("v1/data.bin", 0, first),
        ("v1/note.txt", 1, note),
        ("v2/", none, None),
        ("v2/data.bin", 3, second),
        ("v3/", none, None),
        ("v3/data.bin", 4, third),
        ("v3/alias.bin", 4, third),
        ("v3/empty.txt", 2, b""),
    )
    recipe = bytearray(struct.pack("<4sIIIII", b"SUHR", 18, 4 * 1024 * 1024, len(members), len(units), 1))
    recipe.extend(struct.pack("<QIIIBB", 0, len(slab), len(slab), zlib.crc32(slab), 0, 0))
    recipe.extend(b"".join(units))
    for name, ordinal, _ in members:
        path = name.encode("utf-8")
        recipe.extend(PATH_SIZE.pack(len(path)) + path + struct.pack("<I", ordinal))
    return bytes(payload), bytes(recipe), {name: original for name, _, original in members}


def check_history_fixtures(cli: Path, root: Path, zstd: ctypes.CDLL) -> None:
    """Read independently formed raw and compressed history recipes, including two-hop selected recovery."""
    payload, recipe, entries = history_fixture(zstd)
    compressed = encode_index_fixture_frame(recipe, zstd)
    if len(compressed) >= len(recipe) or decode_zstd_frame(compressed, len(recipe), zstd) != recipe:
        raise ValueError("independent history recipe frame differs")
    for representation, stored in enumerate((recipe, compressed)):
        layout = ("raw", "compressed")[representation]
        envelope = struct.pack("<4sIIII", b"SUZH", 18, representation, len(recipe), zlib.crc32(recipe)) + stored
        archive = root / f"history-{layout}.data"
        archive.write_bytes(payload + envelope + FOOTER.pack(b"SUZF", 18, len(payload), len(envelope)))
        check_recovery(cli, archive, root / f"history-{layout}-restored", entries, 18, (0,))
        report = json.loads(subprocess.check_output([cli, "inspect", "--summary", "--json", archive], timeout=120))
        fields = (
            "history_units",
            "history_slabs",
            "history_prefix_units",
            "history_depth_two_units",
            "history_duplicate_members",
        )
        if tuple(report.get(field) for field in fields) != (5, 1, 2, 1, 1):
            raise ValueError("independent history inventory differs")
        member = "v3/data.bin"
        check_selected_recovery(cli, archive, root / f"history-{layout}-selected", member, entries[member])


def run(cli: Path, work_root: Path | None, zstd: ctypes.CDLL) -> None:
    """Qualify both directions in one private workspace, sharing the independent source manifest."""
    with tempfile.TemporaryDirectory(prefix="flitzzip-native-interop-", dir=work_root) as work:
        root = Path(work)
        entries = {
            name: None if blocks is None else b"".join(data for _, data in blocks) for name, blocks in FIXTURE.items()
        }
        for name, data in entries.items():
            path = root / name
            if data is None:
                path.mkdir()
            else:
                path.write_bytes(data)
        archive = root / "cpu.flzip"
        options = ["compress", "--format", "flzip", "--force-cpu", "--block-size-kib", str(BLOCK_BYTES // 1024)]
        subprocess.run(
            [cli, *options, "--output", archive, root / "input"], stdout=subprocess.DEVNULL, check=True, timeout=120
        )
        # Three full 512 KiB blocks plus short entries and metadata fit within 2 MiB even without compression.
        if archive.stat().st_size > 2 * 1024 * 1024:
            raise ValueError("unexpected size for the fixed fixture")
        check_wire(archive.read_bytes(), zstd, FIXTURE, 6)
        check_recovery(cli, archive, root / "restored", entries, 6, (0, 1, 2, 3, 7, 8))
        member = "input/空/mixed.bin"
        check_selected_recovery(cli, archive, root / "selected", member, b"".join(data for _, data in FIXTURE[member]))
        legacy = root / "legacy.suzip"
        legacy.write_bytes(LEGACY_RAW)
        check_recovery(cli, legacy, root / "legacy-restored", {"café.bin": b"\x00\r\n\x80\xff"}, 1, (0,))
        check_selected_recovery(cli, legacy, root / "legacy-selected", "café.bin", b"\x00\r\n\x80\xff")
        check_structured_writer(cli, root, zstd)
        check_lag16_writer(cli, root, zstd)
        check_lzma2_writer(cli, root, zstd)
        check_ppmd_writer(cli, root, zstd)
        check_packed_fixture(cli, root, zstd)
        check_compact_index_fixtures(cli, root, zstd)
        check_history_fixtures(cli, root, zstd)
        member = "records.bin"
        for version, method, frame, data in COMPOSITIONS:
            archive = root / f"composition-{version}.flzip"
            write_composition_fixture(archive, member, version, method, frame, data)
            check_recovery(cli, archive, root / f"composition-{version}", {member: data}, version, (method,))
            if version == 11:
                check_selected_recovery(cli, archive, root / "composition-selected", member, data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", type=Path, required=True, help="built FlitzZip CLI")
    parser.add_argument("--work-root", type=Path, help="parent for the private fixture directory")
    parser.add_argument("--zstd-library", type=Path, help="defaults to libzstd.dll beside the CLI")
    args = parser.parse_args()
    cli = args.cli.resolve(strict=True)
    zstd = open_zstd(args.zstd_library or cli.with_name("libzstd.dll"))
    run(cli, args.work_root, zstd)
    print("compat_interop format=flzip wire_version=6 methods=0,1,2,3,7,8 status=passed")
    print("compat_interop format=flzip wire_version=1 methods=0 status=passed")
    for version, method, _, _ in COMPOSITIONS:
        print(f"compat_interop format=flzip wire_version={version} methods={method} status=passed")
    print("compat_interop format=flzip wire_version=12 methods=14 status=passed")
    print("compat_interop format=flzip wire_version=13 methods=15 status=passed")
    print("compat_interop format=flzip wire_version=14 methods=16 status=passed")
    print("compat_interop format=flzip wire_version=15 methods=14 subtype=12 status=passed")
    print("compat_interop format=flzip wire_version=16 packed_members=2 packed_groups=1 status=passed")
    print("compat_interop format=flzip wire_version=17 compact_index=plain,lanes status=passed")
    print("compat_interop format=flzip wire_version=18 history_recipe=raw,compressed depth=2 status=passed")
    print("compat_interop format=flzip staged_member_versions=1,6,11,12,13,14,15,16,17,18 status=passed")


if __name__ == "__main__":
    main()
