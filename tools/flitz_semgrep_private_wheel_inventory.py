"""Bounded inert inventory of the exact admitted private Semgrep wheel cohort.

No extraction, import of wheel modules, installer, network, filesystem name
lookup, supplier execution, or license/retail authority. The caller must
separately establish same-held ordinary-file identity and repeat custody.
Only a read-at callback over that held role is accepted; no path is opened.

The ordinary single-disk ZIP32 STORED/DEFLATED profile is deliberately closed.
A valid but unqualified ZIP feature (including ZIP64) is HOLD, not a bypass.
"""

from __future__ import annotations

import hashlib
import json
import re
import struct
import time
import zlib

MIB = 1024**2
BLOCK = 65536
MAX_WHEEL = 512 * MIB
MAX_DECODED = 1024 * MIB
MAX_COHORT_DECODED = 2 * 1024 * MIB
MAX_MEMBERS = 65534
MAX_CENTRAL = 64 * MIB
MAX_PATH = 1024
MAX_PATH_INDEX = 8 * MIB
MAX_PREFIX_BYTES = 16 * MIB
MAX_PREFIXES = 131068
MAX_EXTRA = 4096
MAX_RECORD = 16 * MIB
MAX_METADATA = 4 * MIB
MAX_WHEEL_META = 64 * 1024
MAX_HEADERS = 16384
MAX_FIELD = 64 * 1024
PUBLIC_BYTES = 15654236
PUBLIC_SHA = "63a3d1934c49f5dda6239ef7f2e5c3f36e5d35a4f3eaa9636ee8b36ab6604d3e"
LOCAL = (
    (
        "semgrep-1.185.0+flitzzip.security1-cp310.cp311.cp312.cp313.cp314."
        "py310.py311.py312.py313.py314-none-manylinux_2_34_x86_64.whl",
        286679378,
        "1fc1b677d03d3c14d29140beea3d65adc75028d507b315b0064ef84cc3eb61ab",
    ),
    (
        "semgrep-1.185.0+flitzzip.security5-cp314-none-manylinux_2_34_x86_64.whl",
        286716565,
        "326b63955c896c86ff5f1eba80349c16f2cc2b71445c9bf2367c18711bb9cd4f",
    ),
)
SHA = re.compile(r"[a-f0-9]{64}")
DIST = re.compile(r"[A-Za-z0-9][A-Za-z0-9_]{0,127}")
VERSION = re.compile(r"[A-Za-z0-9][A-Za-z0-9._+!]{0,127}")
BUILD = re.compile(r"[0-9][A-Za-z0-9_]{0,127}")
TAG = re.compile(r"[a-z0-9_]{1,128}")
PART = re.compile(r"[A-Za-z0-9._+@~!= -]{1,255}")
FIELD = re.compile(rb"[A-Za-z0-9-]{1,128}")
SCHEMES = frozenset({"data", "scripts", "headers", "purelib", "platlib"})
B64 = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
HASHES = {"sha256": 32, "sha384": 48, "sha512": 64}


class Hold(ValueError):
    """Finite structural refusal; never contains a wheel path or body."""


class ExtraHold(Hold):
    """Unknown bounded extra header; never retains its bytes or member name."""

    def __init__(self, central, kind, count):
        if (
            type(central) is not bool
            or type(kind) is not int
            or not 0 <= kind <= 65535
            or kind in (0x5455, 0x7875)
            or type(count) is not int
            or not 0 <= count <= MAX_EXTRA - 4
        ):
            raise Hold("EXTRA") from None
        super().__init__("EXTRA_UNQUALIFIED")
        self.fields = (central, kind, count)


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def tick(deadline):
    need(type(deadline) is float and time.monotonic() < deadline < float("inf"), "DEADLINE")


def canonical(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"


def valid_int(value, lo, hi):
    return type(value) is int and lo <= value <= hi


def exact_read(read_at, extent, offset, count, deadline):
    tick(deadline)
    need(
        valid_int(extent, 0, MAX_WHEEL)
        and valid_int(offset, 0, extent)
        and valid_int(count, 0, min(BLOCK, extent - offset)),
        "READ_GEOMETRY",
    )
    if count == 0:
        return b""
    raw = read_at(offset, count)
    need(type(raw) is bytes and len(raw) == count, "READ_EXTENT")
    tick(deadline)
    return raw


def hash_archive(read_at, extent, digest, deadline):
    need(valid_int(extent, 22, MAX_WHEEL) and type(digest) is str and SHA.fullmatch(digest), "ARCHIVE_PIN")
    h = hashlib.sha256()
    for at in range(0, extent, BLOCK):
        h.update(exact_read(read_at, extent, at, min(BLOCK, extent - at), deadline))
    tick(deadline)
    tail = read_at(extent, 1)
    need(type(tail) is bytes and tail == b"" and h.hexdigest() == digest, "ARCHIVE_PIN")
    tick(deadline)


def filename_role(name):
    need(type(name) is str and name.isascii() and 0 < len(name) <= 1024 and name.endswith(".whl"), "FILENAME")
    parts = name[:-4].split("-")
    need(len(parts) in (5, 6), "FILENAME")
    dist, version = parts[:2]
    build = parts[2] if len(parts) == 6 else None
    need(DIST.fullmatch(dist) and VERSION.fullmatch(version) and (build is None or BUILD.fullmatch(build)), "FILENAME")
    groups = tuple(part.split(".") for part in parts[-3:])
    need(
        all(
            1 <= len(group) <= 128 and len(set(group)) == len(group) and all(TAG.fullmatch(tag) for tag in group)
            for group in groups
        ),
        "FILENAME_TAGS",
    )
    need(len(groups[0]) * len(groups[1]) * len(groups[2]) <= 512, "FILENAME_TAGS")
    tags = {"-".join((a, b, c)) for a in groups[0] for b in groups[1] for c in groups[2]}
    need(len(tags) <= 512, "FILENAME_TAGS")
    return dist, version, build, dist + "-" + version + ".dist-info", tags


def normalized_name(value):
    need(
        type(value) is str
        and value.isascii()
        and 1 <= len(value) <= 128
        and re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]*", value),
        "METADATA_NAME",
    )
    return re.sub(r"[-_.]+", "-", value).lower()


def checked_path(raw, *, directory=False):
    need(
        type(raw) is bytes and 0 < len(raw) <= MAX_PATH and type(directory) is bool and raw.endswith(b"/") == directory,
        "MEMBER_NAME",
    )
    try:
        name = raw.decode("ascii")
    except UnicodeError:
        raise Hold("MEMBER_NAME") from None
    stem = name[:-1] if directory else name
    parts = stem.split("/")
    need(
        1 <= len(parts) <= 32
        and all(
            PART.fullmatch(part)
            and part not in (".", "..")
            and not part.startswith(" ")
            and not part.endswith((".", " "))
            for part in parts
        ),
        "MEMBER_NAME",
    )
    return name


def extras(raw, central):
    # Only ordinary bounded timestamp and UID/GID fields; none can redefine
    # a path, compression method, extent, or local/central offset.
    need(type(raw) is bytes and len(raw) <= MAX_EXTRA and type(central) is bool, "EXTRA")
    at = 0
    seen = set()
    while at < len(raw):
        need(len(raw) - at >= 4, "EXTRA")
        kind, count = struct.unpack_from("<HH", raw, at)
        at += 4
        need(kind not in seen and count <= len(raw) - at, "EXTRA")
        seen.add(kind)
        body = raw[at : at + count]
        at += count
        if kind == 0x5455:
            need(len(body) >= 1 and not body[0] & ~7, "EXTRA_TIMESTAMP")
            expected = 1 + 4 * (int(bool(body[0] & 1)) if central else body[0].bit_count())
            need(len(body) == expected, "EXTRA_TIMESTAMP")
        elif kind == 0x7875:
            need(len(body) >= 5 and body[0] == 1 and 1 <= body[1] <= 8, "EXTRA_OWNER")
            second = 2 + body[1]
            need(
                second < len(body) and 1 <= body[second] <= 8 and second + 1 + body[second] == len(body), "EXTRA_OWNER"
            )
        else:
            raise ExtraHold(central, kind, count)
    need(at == len(raw), "EXTRA")


def ordinary_mode(made, external, directory):
    host = made >> 8
    mode = external >> 16
    dos = external & 0xFFFF
    # No special file modes, symlinks, device or platform alias semantics.
    need(host in (0, 3) and not dos & ~0x37 and not mode & 0o7000, "MEMBER_MODE")
    kind = mode & 0o170000
    if directory:
        need(kind in (0, 0o040000) and (bool(dos & 0x10) or kind == 0o040000), "MEMBER_MODE")
    else:
        need(kind in (0, 0o100000) and not dos & 0x10, "MEMBER_MODE")
    return mode


def directory_rows(read_at, extent, info_root, deadline):
    def read(at, count):
        return exact_read(read_at, extent, at, count, deadline)

    sig, disk, disk_start, disk_count, count, central_len, central_at, comment = struct.unpack(
        "<4s4H2IH", read(extent - 22, 22)
    )
    need(
        sig == b"PK\x05\x06"
        and disk == disk_start == comment == 0
        and disk_count == count
        and 0 < count <= MAX_MEMBERS
        and 0 < central_at < extent - 22
        and 0 < central_len <= MAX_CENTRAL
        and central_len == extent - 22 - central_at,
        "CENTRAL_GEOMETRY",
    )
    central_end = central_at + central_len
    at = central_at
    rows = {}
    prefixes = {}
    offsets = set()
    decoded = 0
    path_bytes = 0
    prefix_bytes = 0
    info_data = info_root[: -len(".dist-info")] + ".data"
    for _ordinal in range(count):
        need(central_end - at >= 46, "CENTRAL_EXTENT")
        (
            sig,
            made,
            needed,
            flags,
            method,
            mtime,
            mdate,
            crc,
            compressed,
            length,
            nlen,
            xlen,
            clen,
            disk,
            internal,
            external,
            local,
        ) = struct.unpack("<4s6H3I5H2I", read(at, 46))
        at += 46
        need(
            sig == b"PK\x01\x02"
            and 10 <= needed <= 20
            and disk == clen == 0
            and not internal & ~1
            and 0 < nlen <= MAX_PATH
            and xlen <= MAX_EXTRA
            and nlen + xlen <= central_end - at
            and 0 <= local < central_at
            and local not in offsets,
            "CENTRAL_ROW",
        )
        need(
            method in (0, 8)
            and not flags & ~(0x0808 | (6 if method == 8 else 0))
            and (method != 0 or compressed == length),
            "COMPRESSION",
        )
        need(
            0 <= compressed <= central_at
            and 0 <= length <= MAX_DECODED - decoded
            and compressed != 0xFFFFFFFF
            and length != 0xFFFFFFFF,
            "DECODED_BOUND",
        )
        raw = read(at, nlen)
        directory = raw.endswith(b"/")
        name = checked_path(raw, directory=directory)
        mode = ordinary_mode(made, external, directory)
        need(not directory or length == 0 and crc == 0, "DIRECTORY_GEOMETRY")
        stem = name[:-1] if directory else name
        parts = stem.split("/")
        need(
            name not in rows
            and (not parts[0].lower().endswith(".dist-info") or parts[0] == info_root)
            and (
                not parts[0].lower().endswith(".data")
                or parts[0] == info_data
                and (len(parts) == 1 and directory or len(parts) >= 2 and parts[1] in SCHEMES)
            ),
            "MEMBER_ROSTER",
        )
        path_bytes += nlen
        need(path_bytes <= MAX_PATH_INDEX, "PATH_INDEX")
        for i in range(1, len(parts) + 1):
            prefix = "/".join(parts[:i])
            key = prefix.lower()
            need(prefixes.get(key, prefix) == prefix, "PATH_ALIAS")
            if key not in prefixes:
                prefix_bytes += 2 * len(prefix)
                need(len(prefixes) < MAX_PREFIXES and prefix_bytes <= MAX_PREFIX_BYTES, "PATH_INDEX")
                prefixes[key] = prefix
        extras(read(at + nlen, xlen), True)
        at += nlen + xlen
        offsets.add(local)
        rows[name] = {
            "raw": raw,
            "directory": directory,
            "mode": mode,
            "needed": needed,
            "flags": flags,
            "method": method,
            "mtime": mtime,
            "mdate": mdate,
            "crc": crc,
            "compressed": compressed,
            "length": length,
            "local": local,
        }
        decoded += length
    need(at == central_end and len(rows) == count and len(offsets) == count, "CENTRAL_ROSTER")
    files = {name for name, row in rows.items() if not row["directory"]}
    directories = {name[:-1] for name, row in rows.items() if row["directory"]}
    need(not files & directories, "PATH_ALIAS")
    for name in rows:
        parts = name.rstrip("/").split("/")
        need(all("/".join(parts[:i]) not in files for i in range(1, len(parts))), "FILE_ANCESTOR")
    ordered = sorted(rows.items(), key=lambda item: item[1]["local"])
    next_at = 0
    for ordinal, (_name, row) in enumerate(ordered):
        local = row["local"]
        following = ordered[ordinal + 1][1]["local"] if ordinal + 1 < count else central_at
        need(local == next_at and following - local >= 30, "LOCAL_GEOMETRY")
        sig, needed, flags, method, mtime, mdate, crc, compressed, length, nlen, xlen = struct.unpack(
            "<4s5H3I2H", read(local, 30)
        )
        need(
            sig == b"PK\x03\x04"
            and (needed, flags, method, mtime, mdate)
            == tuple(row[k] for k in ("needed", "flags", "method", "mtime", "mdate"))
            and nlen == len(row["raw"])
            and xlen <= MAX_EXTRA
            and nlen + xlen <= following - local - 30
            and read(local + 30, nlen) == row["raw"],
            "LOCAL_ROW",
        )
        local_values = crc, compressed, length
        central_values = row["crc"], row["compressed"], row["length"]
        need(local_values == central_values or bool(flags & 8) and local_values == (0, 0, 0), "LOCAL_VALUES")
        extras(read(local + 30 + nlen, xlen), False)
        data = local + 30 + nlen + xlen
        need(row["compressed"] <= following - data, "LOCAL_PAYLOAD")
        end = data + row["compressed"]
        gap = following - end
        if flags & 8:
            need(gap in (12, 16), "DESCRIPTOR_GEOMETRY")
            descriptor = read(end, gap)
            if gap == 16:
                need(descriptor[:4] == b"PK\x07\x08", "DESCRIPTOR_SIGNATURE")
                descriptor = descriptor[4:]
            need(struct.unpack("<3I", descriptor) == central_values, "DESCRIPTOR_VALUES")
        else:
            need(gap == 0, "LOCAL_GAP")
        row["data"] = data
        next_at = following
    need(next_at == central_at, "LOCAL_ROSTER")
    return rows, decoded


def b64url(raw):
    need(type(raw) is bytes and len(raw) in HASHES.values(), "HASH_DIGEST")
    result = bytearray()
    acc = bits = 0
    for byte in raw:
        acc = (acc << 8) | byte
        bits += 8
        while bits >= 6:
            bits -= 6
            result.append(B64[(acc >> bits) & 63])
        acc &= (1 << bits) - 1
    if bits:
        result.append(B64[acc << (6 - bits)])
    return bytes(result).decode("ascii")


def member_body(read_at, extent, row, deadline, algorithm="sha256", collect=0):
    need(
        type(algorithm) is str
        and algorithm in HASHES
        and valid_int(collect, 0, MAX_RECORD)
        and (collect == 0 or row["length"] <= collect),
        "MEMBER_BOUND",
    )
    produced = 0
    h = hashlib.sha256()
    additional = None if algorithm == "sha256" else hashlib.new(algorithm)
    crc = 0
    selected = bytearray() if collect else None

    def append(block):
        nonlocal produced, crc
        need(type(block) is bytes and len(block) <= min(BLOCK, row["length"] - produced), "DECODED_EXTENT")
        produced += len(block)
        h.update(block)
        if additional is not None:
            additional.update(block)
        crc = zlib.crc32(block, crc)
        if selected is not None:
            need(len(block) <= collect - len(selected), "MEMBER_BOUND")
            selected.extend(block)

    if row["method"] == 0:
        need(row["compressed"] == row["length"], "COMPRESSION")
        for offset in range(0, row["compressed"], BLOCK):
            append(exact_read(read_at, extent, row["data"] + offset, min(BLOCK, row["compressed"] - offset), deadline))
    else:
        need(row["method"] == 8 and row["compressed"] > 0, "COMPRESSION")
        inflater = zlib.decompressobj(-15)
        remaining = row["compressed"]
        at = row["data"]
        while remaining:
            need(not inflater.eof, "DEFLATE_TRAILING")
            size = min(BLOCK, remaining)
            pending = exact_read(read_at, extent, at, size, deadline)
            at += size
            remaining -= size
            while pending:
                tick(deadline)
                before = len(pending)
                try:
                    output = inflater.decompress(pending, min(BLOCK, row["length"] - produced + 1))
                except zlib.error:
                    raise Hold("DEFLATE_INVALID") from None
                pending = inflater.unconsumed_tail
                need(not inflater.unused_data and (len(pending) < before or bool(output)), "DEFLATE_PROGRESS")
                append(output)
                if inflater.eof:
                    need(not pending and remaining == 0, "DEFLATE_TRAILING")
        while not inflater.eof:
            tick(deadline)
            try:
                output = inflater.decompress(b"", min(BLOCK, row["length"] - produced + 1))
            except zlib.error:
                raise Hold("DEFLATE_INVALID") from None
            need(not inflater.unused_data and not inflater.unconsumed_tail, "DEFLATE_TRAILING")
            need(bool(output) or inflater.eof, "DEFLATE_INCOMPLETE")
            append(output)
        need(inflater.eof and not inflater.unused_data and not inflater.unconsumed_tail, "DEFLATE_TRAILING")
    need(produced == row["length"] and crc == row["crc"], "MEMBER_CRC_EXTENT")
    digest = h.hexdigest()
    token = algorithm + "=" + b64url(h.digest() if additional is None else additional.digest())
    tick(deadline)
    return digest, token, bytes(selected) if selected is not None else None


def rows_of_lines(raw, code, cap, deadline):
    need(type(raw) is bytes and 0 < len(raw) <= cap, code)
    at = 0
    count = 0
    while at < len(raw):
        tick(deadline)
        end = raw.find(b"\n", at)
        if end == -1:
            end = len(raw)
        need(end - at <= MAX_FIELD + 1, code)
        line = raw[at:end]
        if line.endswith(b"\r"):
            line = line[:-1]
        need(b"\r" not in line and len(line) <= MAX_FIELD, code)
        at = min(end + 1, len(raw))
        count += 1
        need(count <= MAX_MEMBERS, code)
        yield line
    need(at == len(raw), code)


def csv_field(raw):
    need(type(raw) is bytes, "RECORD_CSV")
    if raw.startswith(b'"') or raw.endswith(b'"'):
        need(len(raw) >= 2 and raw.startswith(b'"') and raw.endswith(b'"'), "RECORD_CSV")
        raw = raw[1:-1]
    need(b'"' not in raw and b"\0" not in raw, "RECORD_CSV")
    return raw


def record_rows(raw, files, record_name, deadline):
    result = {}
    for line in rows_of_lines(raw, "RECORD_EXTENT", MAX_RECORD, deadline):
        values = line.split(b",", 3)
        need(len(values) == 3, "RECORD_CSV")
        path, token, length = (csv_field(value) for value in values)
        name = checked_path(path)
        need(name in files and name not in result, "RECORD_ROSTER")
        if name == record_name:
            need(token == length == b"", "RECORD_SELF")
            result[name] = None
        else:
            role = token.split(b"=", 1)
            need(len(role) == 2, "RECORD_HASH")
            try:
                algorithm = role[0].decode("ascii")
                digest = role[1].decode("ascii")
            except UnicodeError:
                raise Hold("RECORD_HASH") from None
            need(
                algorithm in HASHES
                and len(digest) == (HASHES[algorithm] * 8 + 5) // 6
                and re.fullmatch(r"[A-Za-z0-9_-]+", digest),
                "RECORD_HASH",
            )
            need(re.fullmatch(rb"0|[1-9][0-9]{0,9}", length), "RECORD_SIZE")
            size = int(length)
            need(size <= MAX_DECODED, "RECORD_SIZE")
            result[name] = (algorithm, algorithm + "=" + digest, size)
    need(set(result) == files and result.get(record_name, False) is None, "RECORD_ROSTER")
    return result


def metadata_fields(raw, cap, deadline):
    need(type(raw) is bytes and 0 < len(raw) <= cap and b"\0" not in raw, "METADATA_EXTENT")
    try:
        raw.decode("utf-8", "strict")
    except UnicodeError:
        raise Hold("METADATA_UTF8") from None
    fields = {}
    at = 0
    count = 0
    key = None
    while at < len(raw):
        tick(deadline)
        end = raw.find(b"\n", at)
        need((end if end >= 0 else len(raw)) - at <= MAX_FIELD + 1, "METADATA_HEADER")
        if end == -1:
            end = len(raw)
            line = raw[at:end]
            at = end
        else:
            line = raw[at:end]
            at = end + 1
        if line.endswith(b"\r"):
            line = line[:-1]
        need(
            b"\r" not in line
            and len(line) <= MAX_FIELD
            and all(byte == 9 or byte >= 32 and byte != 127 for byte in line),
            "METADATA_HEADER",
        )
        if not line:
            break
        count += 1
        need(count <= MAX_HEADERS, "METADATA_HEADER_COUNT")
        if line[:1] in (b" ", b"\t"):
            need(key is not None, "METADATA_FOLD")
            value = fields[key][-1] + b" " + line.strip(b" \t")
            need(len(value) <= MAX_FIELD, "METADATA_FOLD")
            fields[key][-1] = value
        else:
            name, marker, value = line.partition(b":")
            need(marker == b":" and FIELD.fullmatch(name), "METADATA_HEADER")
            key = name.decode("ascii").lower()
            fields.setdefault(key, []).append(value.strip(b" \t"))
    need(bool(fields), "METADATA_HEADER")
    return fields


def one_field(fields, name, optional=False):
    values = fields.get(name, [])
    if optional and not values:
        return None
    need(type(values) is list and len(values) == 1 and values[0], "METADATA_FIELD")
    try:
        return values[0].decode("ascii")
    except UnicodeError:
        raise Hold("METADATA_FIELD") from None


def field_digest(values):
    need(type(values) is list and len(values) <= MAX_HEADERS, "METADATA_FIELD")
    h = hashlib.sha256()
    for value in values:
        need(type(value) is bytes and len(value) <= MAX_FIELD, "METADATA_FIELD")
        h.update(len(value).to_bytes(4, "big"))
        h.update(value)
    return h.hexdigest()


def notice_like(name, info_root):
    leaf = name.rsplit("/", 1)[-1].lower()
    return name.startswith(info_root + "/licenses/") or any(
        leaf.startswith(token)
        for token in (
            "license",
            "licence",
            "copying",
            "notice",
            "third-party",
            "third_party",
            "thirdpartynotice",
            "authors",
            "credits",
        )
    )


def metadata_projection(meta, wheel, role, files, pins, deadline):
    dist, expected_version, build, info_root, expected_tags = role
    m = metadata_fields(meta, MAX_METADATA, deadline)
    w = metadata_fields(wheel, MAX_WHEEL_META, deadline)
    version = one_field(m, "metadata-version")
    need(
        version in ("1.0", "1.1", "1.2", "2.1", "2.2", "2.3", "2.4", "2.5", "2.6")
        and normalized_name(one_field(m, "name")) == normalized_name(dist)
        and one_field(m, "version") == expected_version,
        "METADATA_IDENTITY",
    )
    need(
        one_field(w, "wheel-version") == "1.0" and one_field(w, "root-is-purelib") in ("true", "false"),
        "WHEEL_METADATA",
    )
    declared_build = one_field(w, "build", optional=True)
    need(declared_build is None or build is not None and declared_build == build, "WHEEL_BUILD")
    try:
        tags = [value.decode("ascii") for value in w.get("tag", [])]
    except UnicodeError:
        raise Hold("WHEEL_TAGS") from None
    need(0 < len(tags) <= 512 and len(tags) == len(set(tags)) and set(tags) == expected_tags, "WHEEL_TAGS")
    expressions = m.get("license-expression", [])
    need(len(expressions) <= 1 and all(0 < len(value) <= MAX_FIELD for value in expressions), "LICENSE_FIELD")
    declared = m.get("license-file", [])
    need(len(declared) <= 1024, "LICENSE_FIELD")
    names = [checked_path(value) for value in declared]
    need(len(names) == len(set(names)) and len({name.lower() for name in names}) == len(names), "LICENSE_FIELD")
    explicit = version in ("2.4", "2.5", "2.6")
    present = []
    for name in names:
        tick(deadline)
        choices = [path for path in (info_root + "/licenses/" + name, info_root + "/" + name) if path in files]
        if explicit:
            path = info_root + "/licenses/" + name
            need(path in files and pins[path][1] > 0, "LICENSE_DECLARED_MISSING")
            present.append(path)
        elif len(choices) == 1:
            present.append(choices[0])
        else:
            # Old metadata has no modern path guarantee. Record only the
            # exact observed unique matching roles, never infer rights.
            need(len(choices) <= 1, "LICENSE_LEGACY_ALIAS")
    need(len(present) == len(set(present)), "LICENSE_FIELD")
    notices = sorted({name for name in files if notice_like(name, info_root)} | set(present))
    need(len(notices) <= MAX_MEMBERS, "LICENSE_ROSTER")
    notice_rows = [[name, pins[name][1], pins[name][0]] for name in notices]
    return {
        "metadata_version": version,
        "tags": len(tags),
        "license_expression_present": bool(expressions),
        "license_expression_sha256": field_digest(expressions),
        "declared_notices": len(names),
        "present_declared_notices": len(present),
        "notice_like_members": len(notices),
        "notice_roster_sha256": hashlib.sha256(canonical(notice_rows)).hexdigest(),
        "requires_dist": len(m.get("requires-dist", [])),
        "requires_dist_sha256": field_digest(m.get("requires-dist", [])),
    }


def _inspect(read_at, role, remaining_decoded, deadline):
    name, extent, digest = role
    relation = filename_role(name)
    info_root = relation[3]
    need(valid_int(remaining_decoded, 0, MAX_COHORT_DECODED), "COHORT_DECODED")
    hash_archive(read_at, extent, digest, deadline)
    rows, decoded = directory_rows(read_at, extent, info_root, deadline)
    need(decoded <= remaining_decoded, "COHORT_DECODED")
    files = {name for name, row in rows.items() if not row["directory"]}
    record_name = info_root + "/RECORD"
    meta_name = info_root + "/METADATA"
    wheel_name = info_root + "/WHEEL"
    need(
        {record_name, meta_name, wheel_name} <= files and not ({record_name + ".jws", record_name + ".p7s"} & files),
        "DIST_INFO_ROSTER",
    )
    record_sha, _token, raw = member_body(read_at, extent, rows[record_name], deadline, collect=MAX_RECORD)
    records = record_rows(raw, files, record_name, deadline)
    pins = {}
    meta = wheel = None
    for ordinal_name, row in rows.items():
        tick(deadline)
        if ordinal_name == record_name:
            sha = record_sha
        elif row["directory"]:
            sha, _token, _body = member_body(read_at, extent, row, deadline)
        else:
            algorithm, expected, length = records[ordinal_name]
            need(length == row["length"], "RECORD_SIZE")
            collect = MAX_METADATA if ordinal_name == meta_name else MAX_WHEEL_META if ordinal_name == wheel_name else 0
            sha, token, body = member_body(read_at, extent, row, deadline, algorithm=algorithm, collect=collect)
            need(token == expected, "RECORD_HASH_MISMATCH")
            if ordinal_name == meta_name:
                meta = body
            elif ordinal_name == wheel_name:
                wheel = body
        pins[ordinal_name] = (sha, row["length"])
    need(set(pins) == set(rows) and type(meta) is bytes and type(wheel) is bytes, "MEMBER_ROSTER")
    meta_row = metadata_projection(meta, wheel, relation, files, pins, deadline)
    roster = [
        [name, rows[name]["directory"], rows[name]["mode"], pins[name][1], pins[name][0]] for name in sorted(pins)
    ]
    # The complete archive body is read again on the same borrowed reader;
    # caller independently repeats ordinary held/named identity.
    hash_archive(read_at, extent, digest, deadline)
    return {
        "archive_bytes": extent,
        "archive_sha256": digest,
        "decoded_bytes": decoded,
        "members": len(rows),
        "regular_files": len(files),
        "directories": len(rows) - len(files),
        "record_sha256": record_sha,
        "metadata_sha256": pins[meta_name][0],
        "wheel_sha256": pins[wheel_name][0],
        "member_roster_sha256": hashlib.sha256(canonical(roster)).hexdigest(),
        **meta_row,
    }


class FixedWheelInventory:
    """One exact ordered 68 public + 2 local role roster; sticky HOLD."""

    def __init__(self, public):
        need(
            type(public) is tuple
            and len(public) == 68
            and all(
                type(row) is tuple
                and len(row) == 3
                and type(row[0]) is str
                and valid_int(row[1], 22, 256 * MIB)
                and type(row[2]) is str
                and SHA.fullmatch(row[2])
                for row in public
            ),
            "PLAN",
        )
        complete = public + LOCAL
        need(
            sum(row[1] for row in public) == PUBLIC_BYTES
            and hashlib.sha256(canonical(public)).hexdigest() == PUBLIC_SHA
            and len({row[0] for row in complete}) == len({row[2] for row in complete}) == 70
            and sum(row[1] for row in complete) == 589050179,
            "PLAN",
        )
        for role in complete:
            filename_role(role[0])
        self.roles = complete
        self.rows = []
        self.decoded = 0
        self.failed = False
        self.finished = False
        self.entered = None

    def observe_next(self, read_at, role, deadline):
        need(not self.failed and not self.finished and self.entered is None, "STATE")
        ordinal = len(self.rows)
        try:
            need(
                ordinal < len(self.roles)
                and type(role) is tuple
                and role == self.roles[ordinal]
                and type(role[0]) is str
                and type(role[1]) is int
                and type(role[2]) is str,
                "PLAN_ROLE",
            )
            self.entered = ordinal
            row = _inspect(read_at, role, MAX_COHORT_DECODED - self.decoded, deadline)
            need(
                row["archive_bytes"] == role[1]
                and row["archive_sha256"] == role[2]
                and valid_int(row["decoded_bytes"], 0, MAX_COHORT_DECODED - self.decoded),
                "PLAN_ROLE",
            )
            selected = {"ordinal": ordinal, **row}
            self.rows.append(selected)
            self.decoded += row["decoded_bytes"]
            self.entered = None
        except BaseException:
            self.failed = True
            raise

    def finish(self):
        try:
            need(
                not self.failed
                and not self.finished
                and self.entered is None
                and len(self.rows) == 70
                and [row["ordinal"] for row in self.rows] == list(range(70))
                and sum(row["archive_bytes"] for row in self.rows) == 589050179
                and sum(row["decoded_bytes"] for row in self.rows) == self.decoded <= MAX_COHORT_DECODED,
                "STATE",
            )
            self.finished = True
            return {
                "state": "INERT_WHEEL_INVENTORY_ONLY",
                "count": 70,
                "archive_bytes": 589050179,
                "decoded_bytes": self.decoded,
                "inventory_sha256": hashlib.sha256(canonical(self.rows)).hexdigest(),
                "rows": [dict(row) for row in self.rows],
                "rights": "UNASSESSED",
                "loader_authority": "UNASSESSED",
                "supplier_execute": False,
                "installer": False,
                "successor": False,
            }
        except BaseException:
            self.failed = True
            raise
