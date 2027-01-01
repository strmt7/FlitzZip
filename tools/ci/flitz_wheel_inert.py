"""Finite inert PyPI metadata and wheel RECORD evidence. No network or execution.

The caller provides separately owned, authenticated public bytes and a held binary
stream. This module does not open filesystem paths, acquire data, verify the
Sigstore certificate cryptographically, install wheels or run native payloads.
A positive result is structural evidence, never authority to execute or ship.
"""

from __future__ import annotations

import base64
import csv
import hashlib
import io
import json
import re
import stat
import struct
import zipfile
from email import policy
from email.parser import BytesParser

MAX_RELEASE = 1024 * 1024
MAX_PROVENANCE = 64 * 1024
MAX_ARCHIVE = 512 * 1024 * 1024
MAX_CENTRAL = 4 * 1024 * 1024
MAX_MEMBERS = 4096
MAX_NAMESPACE_ROLES = 16384
MAX_NAMESPACE_BYTES = 8 * 1024 * 1024
MAX_MEMBER = 384 * 1024 * 1024
MAX_TOTAL = 1024 * 1024 * 1024
MAX_RECORD = 2 * 1024 * 1024
MAX_HEADER = 1024 * 1024
MAX_EXTRA = 4096
HEX64 = re.compile(r"[0-9a-f]{64}\Z")
RECORD_HASH = re.compile(r"sha256=[A-Za-z0-9_-]{43}\Z")
DECIMAL = re.compile(r"(?:0|[1-9][0-9]{0,15})\Z")
NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}\Z")
VERSION = re.compile(r"[A-Za-z0-9][A-Za-z0-9.+_-]{0,127}\Z")
PREDICATE = "https://docs.pypi.org/attestations/publish/v1"
STATEMENT = "https://in-toto.io/Statement/v1"
ISSUER = "https://token.actions.githubusercontent.com"


class Hold(ValueError):
    """Finite typed refusal; never a successor or partial evidence."""


def need(ok, code):
    if not ok:
        raise Hold(code)


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def canonical_json(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


def strict_json(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap, "json-extent")

    def pairs(items):
        result = {}
        for k, v in items:
            need(k not in result, "json-duplicate")
            result[k] = v
        return result

    def reject(_):
        raise Hold("json-nonfinite")

    def finite_float(text):
        value = float(text)
        need(float("-inf") < value < float("inf"), "json-nonfinite")
        return value

    def bounded_integer(text):
        need(len(text) <= 128, "json-integer")
        return int(text)

    try:
        result = json.loads(
            raw.decode("utf-8"),
            object_pairs_hook=pairs,
            parse_constant=reject,
            parse_float=finite_float,
            parse_int=bounded_integer,
        )
    except (UnicodeError, RecursionError, json.JSONDecodeError) as error:
        raise Hold("json-shape") from error
    need(type(result) is dict, "json-shape")
    return result


def normalized(name):
    need(type(name) is str and NAME.fullmatch(name) is not None, "name")
    return re.sub(r"[-_.]+", "-", name).lower()


def checked64(text, cap):
    need(type(text) is str and text.isascii() and 0 < len(text) <= 4 * ((cap + 2) // 3), "base64-extent")
    try:
        raw = base64.b64decode(text, validate=True)
    except (ValueError, UnicodeError) as error:
        raise Hold("base64-shape") from error
    need(0 < len(raw) <= cap and base64.b64encode(raw).decode("ascii") == text, "base64-canonical")
    return raw


def public_release(raw, authority):
    """Observe exact release metadata, not wheel or signature admission."""
    doc = strict_json(raw, MAX_RELEASE)
    need(
        type(doc.get("info")) is dict and type(doc.get("urls")) is list and 0 < len(doc["urls"]) <= 256, "release-shape"
    )
    info = doc["info"]
    need(
        normalized(info.get("name")) == authority["name"] and info.get("version") == authority["version"],
        "release-identity",
    )
    matches = [row for row in doc["urls"] if type(row) is dict and row.get("filename") == authority["filename"]]
    need(len(matches) == 1, "release-wheel-roster")
    row = matches[0]
    need(
        row.get("packagetype") == "bdist_wheel"
        and row.get("yanked") is False
        and row.get("url") == authority["wheel_url"]
        and type(row.get("size")) is int
        and 0 < row["size"] <= authority["max_bytes"] <= MAX_ARCHIVE,
        "release-wheel-role",
    )
    need(authority["bytes"] is None or row["size"] == authority["bytes"], "release-wheel-extent")
    digests = row.get("digests")
    need(
        type(digests) is dict
        and digests.get("sha256") == authority["sha256"]
        and digests.get("blake2b_256") == authority["blake2b_256"],
        "release-wheel-digest",
    )
    uploaded = row.get("upload_time_iso_8601")
    need(
        type(uploaded) is str
        and re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d{1,9})?Z", uploaded) is not None
        and uploaded.startswith(authority["upload_date"] + "T"),
        "release-time",
    )
    return {
        "name": authority["name"],
        "version": authority["version"],
        "filename": authority["filename"],
        "bytes": row["size"],
        "sha256": authority["sha256"],
        "blake2b_256": authority["blake2b_256"],
        "uploaded": uploaded,
        "release_sha256": sha(raw),
        "release_bytes": len(raw),
        "requirement_license_metadata": info.get("license_expression"),
        "authority": False,
    }


def pep740_bundle(raw, authority):
    """Convert exact public publish statement; certificate verification is separate."""
    doc = strict_json(raw, MAX_PROVENANCE)
    need(
        set(doc) == {"version", "attestation_bundles"}
        and type(doc["version"]) is int
        and doc["version"] == 1
        and type(doc["attestation_bundles"]) is list
        and len(doc["attestation_bundles"]) == 1,
        "provenance",
    )
    bundle = doc["attestation_bundles"][0]
    need(type(bundle) is dict and set(bundle) == {"publisher", "attestations"}, "provenance-bundle")
    publisher = bundle["publisher"]
    want = {"kind": "GitHub", "repository": authority["repository"], "workflow": authority["workflow"]}
    if authority["environment"] is not None:
        want["environment"] = authority["environment"]
        need(publisher == want, "publisher")
    else:
        # Publisher workflow has no deployment environment. Absent and explicit
        # null are the only equivalent wire representations, never a named environment.
        need(publisher == want or publisher == (want | {"environment": None}), "publisher")
    need(type(bundle["attestations"]) is list and len(bundle["attestations"]) == 1, "attestation-count")
    a = bundle["attestations"][0]
    need(
        type(a) is dict
        and set(a) == {"version", "envelope", "verification_material"}
        and type(a["version"]) is int
        and a["version"] == 1,
        "attestation",
    )
    env, material = a["envelope"], a["verification_material"]
    need(
        type(env) is dict
        and set(env) == {"statement", "signature"}
        and type(material) is dict
        and set(material) == {"certificate", "transparency_entries"}
        and type(material["transparency_entries"]) is list
        and len(material["transparency_entries"]) == 1
        and type(material["transparency_entries"][0]) is dict,
        "attestation-material",
    )
    statement_bytes = checked64(env["statement"], 16 * 1024)
    signature = checked64(env["signature"], 4096)
    cert = checked64(material["certificate"], 16 * 1024)
    statement = strict_json(statement_bytes, 16 * 1024)
    need(
        statement.get("_type") == STATEMENT
        and statement.get("predicateType") == PREDICATE
        and statement.get("subject") == [{"name": authority["filename"], "digest": {"sha256": authority["sha256"]}}],
        "attestation-subject",
    )
    predicate = statement.get("predicate")
    need(predicate is None or (type(predicate) is dict and not predicate), "attestation-predicate")
    converted = {
        "mediaType": "application/vnd.dev.sigstore.bundle.v0.3+json",
        "verificationMaterial": {
            "certificate": {"rawBytes": material["certificate"]},
            "tlogEntries": material["transparency_entries"],
        },
        "dsseEnvelope": {
            "payload": env["statement"],
            "payloadType": "application/vnd.in-toto+json",
            "signatures": [{"keyid": "", "sig": env["signature"]}],
        },
    }
    out = (json.dumps(converted, separators=(",", ":"), allow_nan=False) + "\n").encode("utf-8")
    need(len(out) <= MAX_PROVENANCE, "bundle-extent")
    return out, {
        "provenance_bytes": len(raw),
        "provenance_sha256": sha(raw),
        "bundle_bytes": len(out),
        "bundle_sha256": sha(out),
        "certificate_sha256": sha(cert),
        "statement_sha256": sha(statement_bytes),
        "signature_sha256": sha(signature),
        "publisher": want,
        "predicate": PREDICATE,
        "subject": authority["filename"],
        "cryptographically_verified": False,
    }


def exact_read(file, n):
    need(type(n) is int and 0 <= n <= MAX_CENTRAL, "read-cap")
    raw = file.read(n)
    need(type(raw) is bytes and len(raw) == n, "read-extent")
    return raw


def archive_hash(file, extent):
    file.seek(0)
    h = hashlib.sha256()
    remain = extent
    while remain:
        b = exact_read(file, min(remain, 65536))
        h.update(b)
        remain -= len(b)
    need(file.read(1) == b"", "archive-eof")
    return h.hexdigest()


def safe_member(name):
    need(
        type(name) is str
        and name.isascii()
        and 0 < len(name) <= 1024
        and all(32 <= ord(ch) <= 126 for ch in name)
        and not any(ch in name for ch in ("\\", ":", "\0")),
        "member-path",
    )
    parts = name.split("/")
    need(
        0 < len(parts) <= 24
        and all(0 < len(x) <= 255 and x not in (".", "..") and not x.endswith((" ", ".")) for x in parts),
        "member-path",
    )
    return parts


def register_member_names(path, roles, name_bytes, role_cap=MAX_NAMESPACE_ROLES, byte_cap=MAX_NAMESPACE_BYTES):
    """Bound cumulative full folded ancestor/name material before retaining it."""
    need(
        type(role_cap) is int
        and 0 < role_cap <= MAX_NAMESPACE_ROLES
        and type(byte_cap) is int
        and 0 < byte_cap <= MAX_NAMESPACE_BYTES,
        "member-namespace-cap",
    )
    parts = safe_member(path)
    parent = ""
    for i, part in enumerate(parts):
        current = parent + "/" + part if parent else part
        role = i + 1 < len(parts)
        folded = current.lower()
        before = roles.get(folded)
        if before is None:
            # Charge both retained ASCII spellings (canonical and folded) and
            # a finite role count before inserting into the map.
            extent = 2 * len(current)
            need(len(roles) < role_cap and extent <= byte_cap - name_bytes, "member-namespace-cap")
            name_bytes += extent
            roles[folded] = (current, role)
        else:
            need(before == (current, role), "member-alias")
        parent = current
    return name_bytes


def extra_fields(raw):
    need(len(raw) <= MAX_EXTRA, "extra-extent")
    at = 0
    seen = set()
    while at < len(raw):
        need(len(raw) - at >= 4, "extra-shape")
        kind, extent = struct.unpack_from("<HH", raw, at)
        at += 4
        need(kind != 1 and kind not in seen and extent <= len(raw) - at, "extra-shape")
        seen.add(kind)
        at += extent


def central_geometry(file, start, extent, count):
    """Validate the advertised exact central entry count before ZipFile allocates."""
    file.seek(start)
    end = start + extent
    rows, roles = {}, {}
    name_bytes = 0
    for _ in range(count):
        need(file.tell() + 46 <= end, "archive-central")
        values = struct.unpack("<4s6H3I5H2I", exact_read(file, 46))
        (
            sig,
            _made,
            _needed,
            flags,
            method,
            _time,
            _date,
            crc,
            packed,
            unpacked,
            name_len,
            extra_len,
            comment_len,
            disk,
            _internal,
            external,
            offset,
        ) = values
        need(
            sig == b"PK\x01\x02"
            and disk == comment_len == 0
            and 0 < name_len <= 1024
            and extra_len <= MAX_EXTRA
            and file.tell() + name_len + extra_len <= end
            and offset < start,
            "archive-central",
        )
        try:
            path = exact_read(file, name_len).decode("ascii")
        except UnicodeError as error:
            raise Hold("member-path") from error
        extra_fields(exact_read(file, extra_len))
        need(path not in rows, "member-role")
        name_bytes = register_member_names(path, roles, name_bytes)
        rows[path] = (flags, method, crc, packed, unpacked, external, offset)
    need(file.tell() == end and len(rows) == count, "archive-central")
    return rows


def metadata_headers(raw):
    need(0 < len(raw) <= MAX_HEADER and b"\0" not in raw, "metadata-extent")
    try:
        result = BytesParser(policy=policy.default).parsebytes(raw, headersonly=True)
    except (ValueError, UnicodeError) as error:
        raise Hold("metadata-shape") from error
    need(not result.defects, "metadata-shape")
    return result


def singleton(msg, field, optional=False):
    values = msg.get_all(field, [])
    if optional and not values:
        return None
    need(len(values) == 1 and type(str(values[0])) is str and bool(str(values[0])), "metadata-singleton")
    return str(values[0])


def inspect_wheel(file, expected):
    """Held seekable stream only. Archive SHA and full every-member RECORD evidence.

    This is deliberately a finite no-zip64/no-descriptor regular-file subset.
    Any other legitimately produced archive format is HOLD, not a bypass.
    """
    extent, digest = expected["bytes"], expected["sha256"]
    need(
        type(extent) is int
        and 22 < extent <= MAX_ARCHIVE
        and type(digest) is str
        and HEX64.fullmatch(digest) is not None,
        "archive-authority",
    )
    need(archive_hash(file, extent) == digest, "archive-digest")
    file.seek(extent - 22)
    magic, disk, cd_disk, this_count, count, cd_bytes, cd_at, comment = struct.unpack("<4s4H2LH", exact_read(file, 22))
    need(
        magic == b"PK\x05\x06"
        and disk == cd_disk == comment == 0
        and this_count == count
        and 0 < count <= MAX_MEMBERS
        and 0 < cd_bytes <= MAX_CENTRAL
        and cd_at > 0
        and cd_at + cd_bytes == extent - 22,
        "archive-central",
    )
    central = central_geometry(file, cd_at, cd_bytes, count)
    try:
        with zipfile.ZipFile(file, "r", allowZip64=False) as archive:
            infos = archive.infolist()
            need(
                len(infos) == count
                and archive.start_dir == cd_at
                and not archive.comment
                and {
                    i.filename: (
                        i.flag_bits,
                        i.compress_type,
                        i.CRC,
                        i.compress_size,
                        i.file_size,
                        i.external_attr,
                        i.header_offset,
                    )
                    for i in infos
                }
                == central,
                "archive-central",
            )
            names = {}
            total = 0
            prev_end = 0
            for info in sorted(infos, key=lambda x: x.header_offset):
                path = info.filename
                need(
                    path == info.orig_filename
                    and not info.is_dir()
                    and path not in names
                    and not (info.external_attr & 0x10)
                    and stat.S_IFMT(info.external_attr >> 16) in (0, stat.S_IFREG),
                    "member-role",
                )
                need(
                    info.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)
                    and info.flag_bits & ~0x806 == 0
                    and (info.compress_type == zipfile.ZIP_DEFLATED or info.flag_bits & 6 == 0)
                    and 0 <= info.file_size <= MAX_MEMBER
                    and 0 <= info.compress_size <= MAX_ARCHIVE
                    and info.file_size <= max(4096, info.compress_size * 300)
                    and total + info.file_size <= MAX_TOTAL,
                    "member-extent",
                )
                total += info.file_size
                extra_fields(info.extra)
                need(info.header_offset == prev_end and info.header_offset + 30 <= cd_at, "member-overlap")
                file.seek(info.header_offset)
                fields = struct.unpack("<4s5H3I2H", exact_read(file, 30))
                sig, _version, flags, method, _time, _date, crc, packed, unpacked, nlen, xlen = fields
                need(
                    sig == b"PK\x03\x04"
                    and flags == info.flag_bits
                    and method == info.compress_type
                    and crc == info.CRC
                    and packed == info.compress_size
                    and unpacked == info.file_size
                    and nlen == len(path.encode("ascii"))
                    and xlen <= MAX_EXTRA
                    and info.header_offset + 30 + nlen + xlen + packed <= cd_at,
                    "member-local",
                )
                need(exact_read(file, nlen) == path.encode("ascii"), "member-local")
                extra_fields(exact_read(file, xlen))
                prev_end = info.header_offset + 30 + nlen + xlen + packed
                names[path] = info
            need(prev_end == cd_at and len(names) == count, "member-extent")
            roots = {n.split("/", 1)[0] for n in names if n.split("/", 1)[0].endswith(".dist-info")}
            need(len(roots) == 1, "dist-info")
            root = next(iter(roots))
            name, dash, version = root[:-10].rpartition("-")
            need(dash == "-" and normalized(name) == expected["name"] and version == expected["version"], "dist-info")
            rec, meta, wheel = (root + "/" + x for x in ("RECORD", "METADATA", "WHEEL"))
            need(
                {rec, meta, wheel} <= set(names) and not ({root + "/RECORD.jws", root + "/RECORD.p7s"} & set(names)),
                "record-roster",
            )
            need(
                names[rec].file_size <= MAX_RECORD
                and names[meta].file_size <= MAX_HEADER
                and names[wheel].file_size <= MAX_HEADER,
                "metadata-extent",
            )
            contents, rows = {}, {}
            for path, info in sorted(names.items()):
                h = hashlib.sha256()
                n = info.file_size
                keep = path in (rec, meta, wheel)
                buffer = bytearray() if keep else None
                with archive.open(info, "r") as stream:
                    while n:
                        chunk = stream.read(min(n, 65536))
                        need(type(chunk) is bytes and 0 < len(chunk) <= n, "member-short")
                        h.update(chunk)
                        n -= len(chunk)
                        if keep:
                            buffer.extend(chunk)
                    need(stream.read(1) == b"", "member-eof")
                if keep:
                    contents[path] = bytes(buffer)
                rows[path] = [info.file_size, h.hexdigest(), info.external_attr >> 16]
            records = {}
            try:
                for line in csv.reader(io.StringIO(contents[rec].decode("utf-8"), newline=""), strict=True):
                    need(len(line) == 3 and line[0] in rows and line[0] not in records, "record-row")
                    records[line[0]] = line[1:]
            except (UnicodeError, csv.Error) as error:
                raise Hold("record-shape") from error
            need(set(records) == set(rows) and records[rec] == ["", ""], "record-roster")
            for path, (hash_text, size_text) in records.items():
                if path == rec:
                    continue
                size, member_sha, _mode = rows[path]
                need(
                    RECORD_HASH.fullmatch(hash_text) is not None
                    and DECIMAL.fullmatch(size_text) is not None
                    and int(size_text) == size
                    and hash_text
                    == "sha256=" + base64.urlsafe_b64encode(bytes.fromhex(member_sha)).decode().rstrip("="),
                    "record-pin",
                )
            mm = metadata_headers(contents[meta])
            ww = metadata_headers(contents[wheel])
            need(
                normalized(singleton(mm, "Name")) == expected["name"]
                and singleton(mm, "Version") == expected["version"]
                and singleton(ww, "Wheel-Version").split(".")[0] == "1",
                "metadata-identity",
            )
            need(singleton(ww, "Root-Is-Purelib") in ("true", "false") and bool(ww.get_all("Tag", [])), "wheel-tags")
            tags = [str(x) for x in ww.get_all("Tag", [])]
            need(
                len(tags) <= 128 and len(set(tags)) == len(tags) and all(0 < len(x) <= 256 for x in tags), "wheel-tags"
            )
            license_fields = {
                "expression": singleton(mm, "License-Expression", True),
                "license": singleton(mm, "License", True),
                "files": [str(x) for x in mm.get_all("License-File", [])],
                "classifiers": [str(x) for x in mm.get_all("Classifier", []) if str(x).startswith("License ::")],
            }
            for name in license_fields["files"]:
                safe_member(name)
                need(root + "/licenses/" + name in rows or root + "/" + name in rows, "license-file-missing")
            license_roster = [
                n
                for n in rows
                if n.startswith(root + "/licenses/")
                or (
                    n.startswith(root + "/")
                    and n.rsplit("/", 1)[-1].lower().startswith(("license", "copying", "notice"))
                )
            ]
            dependencies = [str(v) for v in mm.get_all("Requires-Dist", [])]
            need(len(dependencies) <= 4096 and all(0 < len(v) <= 4096 for v in dependencies), "metadata-deps")
            result = {
                "name": expected["name"],
                "version": expected["version"],
                "archive_bytes": extent,
                "archive_sha256": digest,
                "member_count": count,
                "uncompressed_bytes": total,
                "members": rows,
                "record_sha256": rows[rec][1],
                "metadata_sha256": rows[meta][1],
                "wheel_sha256": rows[wheel][1],
                "tags": tags,
                "requires_dist": dependencies,
                "license_declared": license_fields,
                "license_roster": license_roster,
                "rights_admitted": False,
                "installed": False,
                "executed": False,
                "activation": False,
            }
    except (zipfile.BadZipFile, RuntimeError, NotImplementedError, UnicodeError, struct.error) as error:
        raise Hold("archive-parse") from error
    need(archive_hash(file, extent) == digest, "archive-repeat")
    return result
