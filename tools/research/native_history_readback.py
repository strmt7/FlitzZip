"""Exact independent comparison of actual native CPU history archives to original snapshot roots."""

import argparse
import ctypes
import hashlib
import io
import json
import struct
import zlib
from collections import Counter
from pathlib import Path
from typing import NamedTuple

from tools.native_wire_interop import FOOTER, PATH_SIZE, decode_zstd_frame, open_zstd
from tools.research.independent_scratch_reader import require
from tools.research.native_packed_readback import original_tree
from tools.research.native_ppmd_readback import ArchiveReader
from tools.research.native_structured_readback import decode_native_block

MIB = 1024 * 1024
NONE = (1 << 32) - 1
ENVELOPE = struct.Struct("<4sIIII")
HEADER = struct.Struct("<4sIIIII")
SLAB = struct.Struct("<QIIIBB")
UNIT = struct.Struct("<IIBBHIQI")
WORD = struct.Struct("<I")


class Slab(NamedTuple):
    """One literal slab's exact physical descriptor."""

    offset: int
    stored: int
    extent: int
    crc: int
    method: int
    fill: int


class Unit(NamedTuple):
    """One original unit's declared literal or prefix treatment."""

    extent: int
    crc: int
    kind: int
    depth: int
    reserved: int
    owner: int
    offset: int
    stored: int


class Recipe(NamedTuple):
    """Direct history records and physical metadata extent."""

    index_start: int
    target: int
    slabs: list[Slab]
    units: list[Unit]
    members: dict[str, int]


def decode_prefix(frame: bytes, extent: int, base: bytes, zstd: ctypes.CDLL) -> bytes:
    """Restore one complete frame against its exact earlier original using independent upstream Zstd."""
    signatures = (
        ("ZSTD_createDCtx", [], ctypes.c_void_p),
        ("ZSTD_freeDCtx", [ctypes.c_void_p], ctypes.c_size_t),
        ("ZSTD_DCtx_refPrefix", [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t], ctypes.c_size_t),
        (
            "ZSTD_decompressDCtx",
            [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t],
            ctypes.c_size_t,
        ),
        ("ZSTD_isError", [ctypes.c_size_t], ctypes.c_uint),
    )
    for name, arguments, result in signatures:
        function = getattr(zstd, name)
        function.argtypes, function.restype = arguments, result
    require(zstd.ZSTD_findFrameCompressedSize(frame, len(frame)) == len(frame), "history frame extent differs")
    require(zstd.ZSTD_getFrameContentSize(frame, len(frame)) == extent, "history frame content extent differs")
    context = zstd.ZSTD_createDCtx()
    require(context is not None, "history reference decoder allocation failed")
    try:
        require(not zstd.ZSTD_isError(zstd.ZSTD_DCtx_refPrefix(context, base, len(base))), "prefix reference differs")
        output = ctypes.create_string_buffer(extent)
        require(
            zstd.ZSTD_decompressDCtx(context, output, extent, frame, len(frame)) == extent,
            "history prefix decode differs",
        )
        return output.raw
    finally:
        zstd.ZSTD_freeDCtx(context)


def read_recipe(wire: bytes, zstd: ctypes.CDLL) -> Recipe:
    """Read the complete documented direct recipe from an actual archive comparison."""
    tag, version, start, stored = FOOTER.unpack_from(wire, len(wire) - FOOTER.size)
    require((tag, version) == (b"SUZF", 18) and start + stored + FOOTER.size == len(wire), "history footer differs")
    tag, version, representation, extent, crc = ENVELOPE.unpack_from(wire, start)
    require((tag, version) == (b"SUZH", 18) and representation in (0, 1), "history envelope differs")
    body = wire[start + ENVELOPE.size : start + stored]
    raw = body if representation == 0 else decode_zstd_frame(body, extent, zstd)
    require(
        HEADER.size <= extent <= 8 * MIB and len(raw) == extent and zlib.crc32(raw) == crc, "history recipe differs"
    )
    stream = io.BytesIO(raw)
    tag, version, target, members, units, slabs = HEADER.unpack(stream.read(HEADER.size))
    require((tag, version) == (b"SUHR", 18) and target in (MIB, 4 * MIB), "history recipe header differs")
    slab_rows = [Slab(*SLAB.unpack(stream.read(SLAB.size))) for _ in range(slabs)]
    unit_rows = [Unit(*UNIT.unpack(stream.read(UNIT.size))) for _ in range(units)]
    paths = {}
    for _ in range(members):
        (length,) = PATH_SIZE.unpack(stream.read(PATH_SIZE.size))
        name = stream.read(length).decode("utf-8")
        (unit,) = WORD.unpack(stream.read(WORD.size))
        require(name not in paths, "history recipe member differs")
        paths[name] = unit
    require(stream.tell() == extent and len(paths) == members, "history recipe accounting differs")
    return Recipe(start, target, slab_rows, unit_rows, paths)


def original_units(recipe: Recipe, original: dict[str, bytes], directories: set[str]) -> dict[int, bytes]:
    """Map exact original member paths to unique units, comparing aliases byte-for-byte."""
    require(set(recipe.members) == set(original) | directories, "history complete original namespace differs")
    units = {}
    for name, ordinal in recipe.members.items():
        if name in directories:
            require(ordinal == NONE, "history directory differs")
            continue
        require(ordinal < len(recipe.units), "history unit ordinal differs")
        data = original[name]
        row = recipe.units[ordinal]
        require(len(data) == row.extent and zlib.crc32(data) == row.crc, "history original extent or CRC differs")
        if ordinal in units:
            require(units[ordinal] == data, "history exact alias differs")
        else:
            units[ordinal] = data
    require(len(units) == len(recipe.units), "history original unit coverage differs")
    return units


def verify_slabs(recipe: Recipe, wire: bytes, originals: dict[int, bytes], zstd, ppmd) -> tuple[int, Counter[int]]:
    """Independently decode each slab against all its exact original literal slices."""
    groups = [[] for _ in recipe.slabs]
    for ordinal, unit in enumerate(recipe.units):
        if unit.kind == 0 and unit.extent:
            groups[unit.owner].append((unit.offset, ordinal))
    cursor = 0
    methods: Counter[int] = Counter()
    for slab, slices in zip(recipe.slabs, groups, strict=True):
        data = bytearray()
        for offset, ordinal in sorted(slices):
            require(offset == len(data), "history literal slice differs")
            data.extend(originals[ordinal])
        require(
            slab.offset == cursor and len(data) == slab.extent and zlib.crc32(data) == slab.crc,
            "history complete slab differs",
        )
        decode_native_block(slab.method, slab.fill, wire[cursor : cursor + slab.stored], bytes(data), 18, zstd, ppmd)
        cursor += slab.stored
        methods[slab.method] += 1
    return cursor, methods


def verify_units(
    recipe: Recipe, wire: bytes, originals: dict[int, bytes], cursor: int, zstd
) -> tuple[list[int], list[int]]:
    """Verify all target frames independently and calculate exact cold selected physical/decoded extents."""
    stored_reads, decoded_reads = [], []
    for ordinal, unit in enumerate(recipe.units):
        require(unit.reserved == 0, "history unit record differs")
        if unit.kind == 0:
            require(unit.depth == 0 and unit.stored == 0, "history literal record differs")
            if unit.extent:
                slab = recipe.slabs[unit.owner]
                stored, decoded = slab.stored, slab.extent
            else:
                require(unit.owner == NONE and unit.offset == 0, "history empty unit differs")
                stored = decoded = 0
        else:
            require(
                unit.kind == 1
                and unit.owner < ordinal
                and 1 <= unit.depth <= 2
                and unit.offset == cursor
                and unit.depth == recipe.units[unit.owner].depth + 1,
                "history prefix relation differs",
            )
            frame = wire[cursor : cursor + unit.stored]
            require(
                decode_prefix(frame, unit.extent, originals[unit.owner], zstd) == originals[ordinal],
                "history prefix original differs",
            )
            cursor += unit.stored
            stored = stored_reads[unit.owner] + unit.stored
            decoded = decoded_reads[unit.owner] + unit.extent
        stored_reads.append(stored)
        decoded_reads.append(decoded)
    require(cursor == recipe.index_start, "history physical payload accounting differs")
    return stored_reads, decoded_reads


def verify(archive: Path, sources: list[Path], library: Path, ppmd_library: Path | None = None) -> dict:
    """Verify every original file and complete slab/target independently, without invoking FlitzZip."""
    original: dict[str, bytes] = {}
    directories: set[str] = set()
    for source in sources:
        files, dirs = original_tree(source, 128 * MIB)
        require(not (set(files) | dirs) & (set(original) | directories), "history source roots overlap")
        original.update(files)
        directories.update(dirs)
    require(sum(map(len, original.values())) <= 128 * MIB, "history independent source limit differs")
    require(FOOTER.size <= archive.stat().st_size <= 144 * MIB, "history independent archive extent differs")
    wire = archive.read_bytes()
    zstd = open_zstd(library)
    ppmd = ArchiveReader(ppmd_library) if ppmd_library else None
    recipe = read_recipe(wire, zstd)
    units = original_units(recipe, original, directories)
    cursor, methods = verify_slabs(recipe, wire, units, zstd, ppmd)
    stored, decoded = verify_units(recipe, wire, units, cursor, zstd)
    member_units = [ordinal for ordinal in recipe.members.values() if ordinal != NONE]
    stored_members = sorted(len(wire) - recipe.index_start + stored[ordinal] for ordinal in member_units)
    decoded_members = sorted(decoded[ordinal] for ordinal in member_units)
    p95 = (95 * len(member_units) - 1) // 100 if member_units else 0
    return {
        "wire_version": 18,
        "archive_bytes": len(wire),
        "archive_sha256": hashlib.sha256(wire).hexdigest(),
        "source_files": len(original),
        "source_bytes": sum(map(len, original.values())),
        "units": len(recipe.units),
        "slabs": len(recipe.slabs),
        "slab_target": recipe.target,
        "prefix_units": sum(unit.kind == 1 for unit in recipe.units),
        "depth_two_units": sum(unit.depth == 2 for unit in recipe.units),
        "duplicate_members": len(original) - len(recipe.units),
        "methods": dict(methods),
        "p95_selected_stored_bytes": stored_members[p95] if stored_members else 0,
        "p95_selected_decoded_bytes": decoded_members[p95] if decoded_members else 0,
        "max_selected_decoded_bytes": max(decoded_members, default=0),
        "full_exact": True,
    }


def main() -> int:
    """Compare one actual history archive to independently supplied original snapshot directories."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("sources", nargs="+", type=Path)
    parser.add_argument("--zstd-library", type=Path, required=True)
    parser.add_argument("--ppmd-library", type=Path)
    args = parser.parse_args()
    print(json.dumps(verify(args.archive, args.sources, args.zstd_library, args.ppmd_library), indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
