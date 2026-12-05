"""Independently restore valid native PPMd payloads through a separately supplied libarchive.

The original pinned SDK DOC/7zFormat.txt defines this single-file wrapper.
No external library or wrapper is installed with the product.
"""

import ctypes
import struct
import zlib
from pathlib import Path


def number(value: int) -> bytes:
    """Inputs: Unsigned 64-bit value. Outputs: Documented 7z variable-width integer bytes."""
    if not 0 <= value < 2**64:
        raise ValueError("7z integer exceeds its extent")
    for count in range(8):
        if value < 2 ** (7 + 7 * count):
            lead = ((0xFF << (8 - count)) & 0xFF) | (value >> (count * 8))
            return bytes([lead]) + (value & ((1 << (8 * count)) - 1)).to_bytes(count, "little")
    return b"\xff" + value.to_bytes(8, "little")


def wrap_ppmd_payload(payload: bytes, original: bytes) -> bytes:
    """Inputs: Native order-prefixed range frame and original bytes. Outputs: Valid independent one-file 7z wire."""
    extent = len(original)
    if not 4096 <= extent <= 8 * 1024**2 or not 6 <= len(payload) < extent or payload[0] not in (6, 8, 10, 12):
        raise ValueError("native PPMd payload does not match its extent")
    log = 22 if extent <= 512 * 1024 else 24 if extent <= 2 * 1024**2 else 26
    frame = payload[1:]
    props = bytes([payload[0]]) + struct.pack("<I", 1 << log)
    name = "data.bin\0".encode("utf-16le")
    header = (
        b"\x01\x04\x06\x00\x01\x09"
        + number(len(frame))
        + b"\x00\x07\x0b\x01\x00\x01\x23\x03\x04\x01"
        + number(len(props))
        + props
        + b"\x0c"
        + number(extent)
        + b"\x00\x08\x0a\x01"
        + struct.pack("<I", zlib.crc32(original))
        + b"\x00\x00\x05\x01\x11"
        + number(len(name) + 1)
        + b"\x00"
        + name
        + b"\x00\x00"
    )
    start = struct.pack("<QQI", len(frame), len(header), zlib.crc32(header))
    return b"7z\xbc\xaf\x27\x1c\x00\x04" + struct.pack("<I", zlib.crc32(start)) + start + frame + header


class ArchiveReader:
    """Explicit separate decoder library; no runtime discovery or product dependency."""

    def __init__(self, library: Path) -> None:
        """Inputs: Known diagnostic libarchive path. Outputs: Typed independent read-only library interface."""
        self.lib = ctypes.CDLL(str(library.resolve(strict=True)))
        pointer = ctypes.c_void_p
        for name, restype, args in (
            ("archive_read_new", pointer, []),
            ("archive_read_support_format_7zip", ctypes.c_int, [pointer]),
            ("archive_read_open_memory", ctypes.c_int, [pointer, pointer, ctypes.c_size_t]),
            ("archive_read_next_header", ctypes.c_int, [pointer, ctypes.POINTER(pointer)]),
            ("archive_read_data", ctypes.c_ssize_t, [pointer, pointer, ctypes.c_size_t]),
            ("archive_read_free", ctypes.c_int, [pointer]),
            ("archive_error_string", ctypes.c_char_p, [pointer]),
        ):
            function = getattr(self.lib, name)
            function.restype = restype
            function.argtypes = args

    def restore(self, payload: bytes, original: bytes) -> bytes:
        """Inputs: Actual native PPMd frame and original source. Outputs: Independently decoded complete bytes."""
        wire = wrap_ppmd_payload(payload, original)
        buffer = ctypes.create_string_buffer(wire)
        archive = self.lib.archive_read_new()
        if not archive:
            raise ValueError("independent PPMd reader allocation failed")
        try:
            return self._read(archive, buffer, len(wire), len(original))
        finally:
            self.lib.archive_read_free(archive)

    def _read(self, archive: int, buffer: ctypes.Array, wire_size: int, extent: int) -> bytes:
        """Inputs: Owned archive handle and valid one-member 7z bytes. Outputs: Exact extent and complete EOF."""

        def require_ok(status: int) -> None:
            if status != 0:
                raise ValueError(f"independent PPMd reader failed: {self.lib.archive_error_string(archive)!r}")

        require_ok(self.lib.archive_read_support_format_7zip(archive))
        require_ok(self.lib.archive_read_open_memory(archive, buffer, wire_size))
        entry = ctypes.c_void_p()
        require_ok(self.lib.archive_read_next_header(archive, ctypes.byref(entry)))
        output = ctypes.create_string_buffer(65536)
        decoded = bytearray()
        while True:
            count = self.lib.archive_read_data(archive, output, len(output))
            if count < 0:
                require_ok(count)
            if count == 0:
                break
            if count > extent - len(decoded):
                raise ValueError("independent PPMd output exceeds its extent")
            decoded.extend(output.raw[:count])
        if len(decoded) != extent or self.lib.archive_read_next_header(archive, ctypes.byref(entry)) != 1:
            raise ValueError("independent PPMd output extent or EOF differs")
        return bytes(decoded)
