"""Exact independent complete-tree readback of actual native CPU packed archives."""

import argparse
import hashlib
import io
import json
import struct
import zlib
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

from tools.native_wire_interop import BLOCK, ENTRY, FOOTER, INDEX, PATH_SIZE, open_zstd
from tools.research.independent_scratch_reader import require
from tools.research.native_ppmd_readback import ArchiveReader
from tools.research.native_structured_readback import decode_native_block

MIB = 1024 * 1024
WORD = struct.Struct("<I")


@dataclass(frozen=True)
class Member:
    """One parsed native entry with its optional original slice geometry."""

    name: str
    flag: int
    size: int
    offset: int
    stored: int
    crc: int
    blocks: tuple[tuple[int, int, int, int, int], ...]
    packed: tuple[int, int] | None


def read_members(wire: bytes) -> tuple[int, int, list[Member]]:
    """Return exact index version, index position and complete member records from a known archive."""
    magic, version, start, size = FOOTER.unpack_from(wire, len(wire) - FOOTER.size)
    require(magic == b"SUZF" and 1 <= version <= 16 and start + size == len(wire) - FOOTER.size, "footer differs")
    index = io.BytesIO(wire[start : start + size])
    tag, index_version, count = INDEX.unpack(index.read(INDEX.size))
    require(tag == b"SUZP" and index_version == version, "index differs")
    members = []
    active: Member | None = None
    next_slice = 0
    for _ in range(count):
        (length,) = PATH_SIZE.unpack(index.read(PATH_SIZE.size))
        name = index.read(length).decode("utf-8")
        flag, extent, offset, stored, crc, blocks = ENTRY.unpack(index.read(ENTRY.size))
        require(flag in (0, 1) or (version == 16 and flag == 2), "entry flag differs")
        packed = None
        follower = False
        if flag == 2:
            (slice_offset,) = WORD.unpack(index.read(WORD.size))
            if blocks == 1 and slice_offset == 0:
                require(active is None, "packed leader overlaps an active sequence")
                (group_crc,) = WORD.unpack(index.read(WORD.size))
                packed = (slice_offset, group_crc)
            else:
                require(blocks == 0 and active is not None and active.packed is not None, "packed follower differs")
                packed = (slice_offset, active.packed[1])
                follower = True
        require(offset + stored <= start and blocks <= (size - index.tell()) // BLOCK.size, "entry extent differs")
        records = (
            active.blocks if follower and active else tuple(BLOCK.unpack(index.read(BLOCK.size)) for _ in range(blocks))
        )
        member = Member(name, flag, extent, offset, stored, crc, records, packed)
        if packed:
            identity = packed_identity(member)
            if not follower:
                active = member
                next_slice = 0
            require(
                active is not None and packed_identity(active) == identity and packed[0] == next_slice,
                "packed sequence differs",
            )
            next_slice += extent
            if next_slice == identity[2]:
                active = None
        elif extent:
            require(active is None, "packed sequence is incomplete")
        members.append(member)
    require(active is None and index.tell() == size, "index extent differs")
    return version, start, members


def original_tree(source: Path, limit: int) -> tuple[dict[str, bytes], set[str]]:
    """Capture the bounded original source files and directory names, never archive-derived paths."""
    files = {}
    directories = {source.name + "/"}
    total = 0
    for path in sorted(source.rglob("*")):
        name = f"{source.name}/{path.relative_to(source).as_posix()}"
        if path.is_dir():
            directories.add(name + "/")
        elif path.is_file():
            total += path.stat().st_size
            require(total <= limit, "source tree exceeds research limit")
            files[name] = path.read_bytes()
    return files, directories


def verify_ordinary(member: Member, wire: bytes, original: bytes, version: int, zstd, ppmd) -> Counter:
    """Independently restore one ordinary member and compare every original block and final CRC."""
    position = decoded = 0
    methods: Counter[int] = Counter()
    for method, fill, extent, relative, length in member.blocks:
        require(0 < extent <= 16 * MIB and decoded + extent <= member.size, "ordinary extent differs")
        require(
            length <= member.stored - position and (method == 1 or relative == position), "ordinary payload differs"
        )
        begin = member.offset + position
        decode_native_block(
            method, fill, wire[begin : begin + length], original[decoded : decoded + extent], version, zstd, ppmd
        )
        position += length
        decoded += extent
        methods[method] += 1
    require(position == member.stored and decoded == member.size == len(original), "ordinary member differs")
    require(zlib.crc32(original) == member.crc, "ordinary member CRC differs")
    return methods


def packed_identity(member: Member) -> tuple[int, int, int, int, int]:
    """Resolve one exact full-group identity from its original packed member record."""
    require(member.packed is not None and len(member.blocks) == 1, "packed member geometry differs")
    method, fill, extent, relative, length = member.blocks[0]
    offset, crc = member.packed
    require(method in (2, 8, 14, 15, 16) and fill == 0 and relative == 0, "packed method differs")
    require(0 < length < extent <= MIB and length == member.stored, "packed group extent differs")
    require(0 < member.size <= extent - offset, "packed slice differs")
    return member.offset, length, extent, method, crc


def verify_group(
    identity: tuple[int, int, int, int, int],
    members: list[Member],
    original: dict[str, bytes],
    wire: bytes,
    version: int,
    zstd,
    ppmd,
) -> None:
    """Decode one actual group once, verify its full original CRC and every exact member slice."""
    offset, stored, extent, method, crc = identity
    group = bytearray()
    require(2 <= len(members) <= 256, "packed member count differs")
    for member in members:
        require(member.packed is not None and member.packed[0] == len(group), "packed slice sequence differs")
        data = original[member.name]
        require(len(data) == member.size and zlib.crc32(data) == member.crc, "packed member CRC differs")
        group.extend(data)
    require(len(group) == extent and zlib.crc32(group) == crc, "packed group CRC differs")
    decode_native_block(method, 0, wire[offset : offset + stored], bytes(group), version, zstd, ppmd)


def verify(archive: Path, source: Path, library: Path, ppmd_library: Path | None = None, max_mib: int = 128) -> dict:
    """Compare every original directory/member and complete group without invoking FlitzZip."""
    require(1 <= max_mib <= 128 and source.is_dir(), "source root differs")
    limit = max_mib * MIB
    require(FOOTER.size <= archive.stat().st_size <= limit + 16 * MIB, "archive extent differs")
    original, directories = original_tree(source, limit)
    wire = archive.read_bytes()
    version, start, members = read_members(wire)
    zstd = open_zstd(library)
    ppmd = ArchiveReader(ppmd_library) if ppmd_library else None
    names = set()
    groups: dict[tuple[int, int, int, int, int], list[Member]] = {}
    methods: Counter[int] = Counter()
    stored_reads = []
    decoded_reads = []
    index_bytes = len(wire) - start
    for member in members:
        require(member.name not in names, "duplicate member name")
        names.add(member.name)
        if member.flag == 1:
            require(
                member.name in directories and member.size == member.stored == 0 and not member.blocks,
                "directory differs",
            )
            continue
        require(member.name in original and member.size == len(original[member.name]), "original member differs")
        stored_reads.append(index_bytes + member.stored)
        if member.packed:
            identity = packed_identity(member)
            groups.setdefault(identity, []).append(member)
            decoded_reads.append(identity[2])
        else:
            methods.update(verify_ordinary(member, wire, original[member.name], version, zstd, ppmd))
            decoded_reads.append(member.size)
    require(names == set(original) | directories, "complete source tree differs")
    for identity, entries in groups.items():
        verify_group(identity, entries, original, wire, version, zstd, ppmd)
        methods[identity[3]] += 1
    require(not groups or version == 16, "packed version differs")
    percentile = (95 * len(stored_reads) - 1) // 100 if stored_reads else 0
    return {
        "wire_version": version,
        "archive_bytes": len(wire),
        "archive_sha256": hashlib.sha256(wire).hexdigest(),
        "source_files": len(original),
        "source_bytes": sum(map(len, original.values())),
        "packed_groups": len(groups),
        "packed_members": sum(map(len, groups.values())),
        "methods": dict(methods),
        "p95_selected_stored_bytes": sorted(stored_reads)[percentile] if stored_reads else 0,
        "p95_selected_decoded_bytes": sorted(decoded_reads)[percentile] if decoded_reads else 0,
    }


def main() -> int:
    """Run the explicit independent archive/tree comparison and print its exact receipt."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("--zstd-library", type=Path, required=True)
    parser.add_argument("--ppmd-library", type=Path)
    parser.add_argument("--max-mib", type=int, default=128)
    args = parser.parse_args()
    print(json.dumps(verify(args.archive, args.source, args.zstd_library, args.ppmd_library, args.max_mib), indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
