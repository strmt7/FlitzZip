"""Fixed stock Python module identity and mapped libz path for inert wheel observation.

No wheel/body access, supplier code, dynamic importer, installer or network.
The caller holds the exact protected CP executable, struct.py and libz file
bytes/marks separately; these pure relations do not establish loader authority.
"""

from __future__ import annotations

import hashlib
import json
import re
import sys
from pathlib import Path

MIB = 1024**2
STRUCT_FILE = "/usr/lib/python3.14/struct.py"
LIBZ_PATH = re.compile(r"/usr/lib/x86_64-linux-gnu/libz\.so(?:\.[0-9]+){1,4}")
STDLIB_PATHS = ["/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload"]


STOCK_REASONS = frozenset(
    (
        "STOCK_BUILTIN_NAME",
        "STOCK_IMPORT_SCOPE",
        "STOCK_LIBZ_PATH",
        "STOCK_LIBZ_ROSTER",
        "STOCK_MAP_EXTENT",
        "STOCK_NATIVE_STRUCT_BINDING",
        "STOCK_NATIVE_STRUCT_CANDIDATE",
        "STOCK_STRUCT_BINDING",
        "STOCK_STRUCT_CANDIDATE",
        "STOCK_ZLIB_BINDING",
        "STOCK_ZLIB_CANDIDATE",
        "STOCK_ZLIB_EXPORTS",
    )
)

INVENTORY_REASONS = frozenset(
    (
        "ARCHIVE_PIN",
        "CENTRAL_EXTENT",
        "CENTRAL_GEOMETRY",
        "CENTRAL_ROSTER",
        "CENTRAL_ROW",
        "COHORT_DECODED",
        "COMPRESSION",
        "DEADLINE",
        "DECODED_BOUND",
        "DECODED_EXTENT",
        "DEFLATE_INCOMPLETE",
        "DEFLATE_INVALID",
        "DEFLATE_PROGRESS",
        "DEFLATE_TRAILING",
        "DESCRIPTOR_GEOMETRY",
        "DESCRIPTOR_SIGNATURE",
        "DESCRIPTOR_VALUES",
        "DIRECTORY_GEOMETRY",
        "DIST_INFO_ROSTER",
        "EXTRA",
        "EXTRA_OWNER",
        "EXTRA_TIMESTAMP",
        "EXTRA_UNQUALIFIED",
        "FILENAME",
        "FILENAME_TAGS",
        "FILE_ANCESTOR",
        "HASH_DIGEST",
        "LICENSE_DECLARED_MISSING",
        "LICENSE_FIELD",
        "LICENSE_LEGACY_ALIAS",
        "LICENSE_ROSTER",
        "LOCAL_GAP",
        "LOCAL_GEOMETRY",
        "LOCAL_PAYLOAD",
        "LOCAL_ROSTER",
        "LOCAL_ROW",
        "LOCAL_VALUES",
        "MEMBER_BOUND",
        "MEMBER_CRC_EXTENT",
        "MEMBER_MODE",
        "MEMBER_NAME",
        "MEMBER_ROSTER",
        "METADATA_EXTENT",
        "METADATA_FIELD",
        "METADATA_FOLD",
        "METADATA_HEADER",
        "METADATA_HEADER_COUNT",
        "METADATA_IDENTITY",
        "METADATA_NAME",
        "METADATA_UTF8",
        "PATH_ALIAS",
        "PATH_INDEX",
        "PLAN",
        "PLAN_ROLE",
        "READ_EXTENT",
        "READ_GEOMETRY",
        "RECORD_CSV",
        "RECORD_EXTENT",
        "RECORD_HASH",
        "RECORD_HASH_MISMATCH",
        "RECORD_ROSTER",
        "RECORD_SELF",
        "RECORD_SIZE",
        "STATE",
        "WHEEL_BUILD",
        "WHEEL_METADATA",
        "WHEEL_TAGS",
    )
)


class StockHold(ValueError):
    """Finite fixed-stock refusal."""


def need(ok, reason):
    if not ok:
        raise StockHold(reason)


def libz_path(raw):
    need(type(raw) is bytes and 0 < len(raw) <= MIB, "STOCK_MAP_EXTENT")
    paths = set()
    for line in raw.decode("utf-8", "strict").splitlines():
        fields = line.split(maxsplit=5)
        if len(fields) == 6 and fields[5].startswith("/usr/lib/x86_64-linux-gnu/libz.so"):
            text = fields[5]
            need(LIBZ_PATH.fullmatch(text), "STOCK_LIBZ_PATH")
            paths.add(text)
    need(len(paths) == 1, "STOCK_LIBZ_ROSTER")
    return Path(paths.pop())


def current_libz_path():
    with Path("/proc/self/maps").open("rb") as stream:
        raw = stream.read(MIB + 1)
    return libz_path(raw)


def builtin_candidate(frozen, name):
    need(type(name) is str and name in ("zlib", "_struct"), "STOCK_BUILTIN_NAME")
    loader = frozen.BuiltinImporter
    candidate = loader.find_spec(name)
    need(
        candidate is not None
        and candidate.name == name
        and candidate.origin == "built-in"
        and candidate.loader is loader
        and candidate.has_location is False
        and candidate.submodule_search_locations is None,
        "STOCK_ZLIB_CANDIDATE" if name == "zlib" else "STOCK_NATIVE_STRUCT_CANDIDATE",
    )
    return candidate


def builtin_module(module, candidate, name, frozen, modules):
    loader = frozen.BuiltinImporter
    spec = module.__spec__
    need(
        type(module) is type(sys)
        and modules.get(name) is module
        and module.__name__ == name
        and type(spec) is type(candidate)
        and spec.name == name
        and spec.origin == "built-in"
        and spec.loader is module.__loader__ is loader
        and spec.has_location is False
        and spec.submodule_search_locations is None,
        "STOCK_ZLIB_BINDING" if name == "zlib" else "STOCK_NATIVE_STRUCT_BINDING",
    )
    return module, spec, loader


def struct_candidate(external, paths):
    need(paths == STDLIB_PATHS, "STOCK_IMPORT_SCOPE")
    candidate = external.PathFinder.find_spec("struct", paths)
    need(
        candidate is not None
        and candidate.name == "struct"
        and candidate.origin == STRUCT_FILE
        and type(candidate.loader) is external.SourceFileLoader
        and candidate.loader.name == "struct"
        and candidate.loader.path == STRUCT_FILE
        and candidate.has_location is True
        and candidate.submodule_search_locations is None,
        "STOCK_STRUCT_CANDIDATE",
    )
    return candidate


def struct_module(module, candidate, native, external, modules):
    spec = module.__spec__
    need(
        type(module) is type(sys)
        and modules.get("struct") is module
        and module.__name__ == "struct"
        and type(spec) is type(candidate)
        and spec.name == "struct"
        and spec.origin == STRUCT_FILE
        and type(spec.loader) is external.SourceFileLoader
        and spec.loader is module.__loader__
        and spec.loader.name == "struct"
        and spec.loader.path == STRUCT_FILE
        and spec.has_location is True
        and spec.submodule_search_locations is None
        and module.unpack is native.unpack
        and module.unpack_from is native.unpack_from,
        "STOCK_STRUCT_BINDING",
    )
    return module, spec, spec.loader


def zlib_exports(module):
    need(
        type(module.crc32) is type(module.decompressobj) is type(len)
        and module.crc32.__module__ == module.decompressobj.__module__ == "zlib",
        "STOCK_ZLIB_EXPORTS",
    )


def stock_bindings():
    frozen = sys.modules.get("_frozen_importlib")
    external = sys.modules.get("_frozen_importlib_external")
    need(
        type(frozen) is type(external) is type(sys)
        and frozen.__spec__.origin == external.__spec__.origin == "frozen"
        and sys.meta_path == [frozen.BuiltinImporter, frozen.FrozenImporter, external.PathFinder]
        and sys.path == STDLIB_PATHS,
        "STOCK_IMPORT_SCOPE",
    )
    z_candidate = builtin_candidate(frozen, "zlib")
    native_candidate = builtin_candidate(frozen, "_struct")
    wrapper_candidate = struct_candidate(external, sys.path)
    # Literal, fixed stock imports only after each exact source/spec premise.
    import _struct
    import struct
    import zlib

    zlib_binding = builtin_module(zlib, z_candidate, "zlib", frozen, sys.modules)
    native = builtin_module(_struct, native_candidate, "_struct", frozen, sys.modules)
    wrapper = struct_module(struct, wrapper_candidate, native[0], external, sys.modules)
    zlib_exports(zlib)
    return (*zlib_binding, *native, *wrapper)


RECEIPT_FIELDS = frozenset(
    {
        "state",
        "count",
        "archive_bytes",
        "decoded_bytes",
        "inventory_sha256",
        "rows",
        "rights",
        "loader_authority",
        "supplier_execute",
        "installer",
        "successor",
    }
)
ROW_HASHES = frozenset(
    {
        "archive_sha256",
        "record_sha256",
        "metadata_sha256",
        "wheel_sha256",
        "member_roster_sha256",
        "license_expression_sha256",
        "notice_roster_sha256",
        "requires_dist_sha256",
    }
)
ROW_COUNTS = frozenset(
    {
        "ordinal",
        "archive_bytes",
        "decoded_bytes",
        "members",
        "regular_files",
        "directories",
        "tags",
        "declared_notices",
        "present_declared_notices",
        "notice_like_members",
        "requires_dist",
    }
)
ROW_FIELDS = ROW_HASHES | ROW_COUNTS | {"metadata_version", "license_expression_present"}
# Exact compact ASCII JSON maxima from 8 fixed64 hashes, 11 bounded counters,
# 3-character metadata version, bool, 70 indexed rows, separators and LF.
MAX_INVENTORY_ROW_JSON = 1001
MAX_INVENTORY_JSON = 70132
SHA = re.compile(r"[a-f0-9]{64}")


def exact_inventory_receipt(receipt, complete):
    # Independent parent-side finite join; refuse any raw name/body field.
    code = "INVENTORY_RECEIPT"
    need(
        type(receipt) is dict
        and set(receipt) == RECEIPT_FIELDS
        and receipt["state"] == "INERT_WHEEL_INVENTORY_ONLY"
        and type(receipt["count"]) is int
        and receipt["count"] == 70
        and type(receipt["archive_bytes"]) is int
        and receipt["archive_bytes"] == 589050179
        and type(receipt["decoded_bytes"]) is int
        and 0 <= receipt["decoded_bytes"] <= 2 * 1024 * MIB
        and type(receipt["inventory_sha256"]) is str
        and SHA.fullmatch(receipt["inventory_sha256"])
        and receipt["rights"] == receipt["loader_authority"] == "UNASSESSED"
        and receipt["supplier_execute"] is receipt["installer"] is receipt["successor"] is False
        and type(receipt["rows"]) is list
        and len(receipt["rows"]) == 70
        and type(complete) is tuple
        and len(complete) == 70,
        code,
    )
    total = decoded = 0
    for ordinal, (row, role) in enumerate(zip(receipt["rows"], complete, strict=True)):
        need(
            type(row) is dict
            and set(row) == ROW_FIELDS
            and all(type(row[key]) is int and row[key] >= 0 for key in ROW_COUNTS)
            and all(type(row[key]) is str and SHA.fullmatch(row[key]) for key in ROW_HASHES)
            and type(role) is tuple
            and len(role) == 3
            and row["ordinal"] == ordinal
            and (row["archive_bytes"], row["archive_sha256"]) == role[1:]
            and 22 <= row["archive_bytes"] <= 512 * MIB
            and row["decoded_bytes"] <= 1024 * MIB
            and 3 <= row["regular_files"] <= row["members"] <= 65534
            and row["regular_files"] + row["directories"] == row["members"]
            and 1 <= row["tags"] <= 512
            and type(row["metadata_version"]) is str
            and row["metadata_version"] in ("1.0", "1.1", "1.2", "2.1", "2.2", "2.3", "2.4", "2.5", "2.6")
            and type(row["license_expression_present"]) is bool
            and 0 <= row["present_declared_notices"] <= row["declared_notices"] <= 1024
            and row["present_declared_notices"] <= row["notice_like_members"] <= row["regular_files"]
            and (
                row["metadata_version"] not in ("2.4", "2.5", "2.6")
                or row["present_declared_notices"] == row["declared_notices"]
            )
            and row["requires_dist"] <= 16384,
            code,
        )
        need(
            len(json.dumps(row, separators=(",", ":"), ensure_ascii=True).encode("ascii")) <= MAX_INVENTORY_ROW_JSON,
            code,
        )
        total += row["archive_bytes"]
        decoded += row["decoded_bytes"]
        need(total <= 589050179 and decoded <= 2 * 1024 * MIB, code)
    raw = json.dumps(receipt["rows"], separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
    need(
        total == receipt["archive_bytes"]
        and decoded == receipt["decoded_bytes"]
        and 0 < len(raw) <= MAX_INVENTORY_JSON
        and hashlib.sha256(raw).hexdigest() == receipt["inventory_sha256"],
        code,
    )
    return True
