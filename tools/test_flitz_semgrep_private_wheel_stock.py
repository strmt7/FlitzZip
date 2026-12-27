"""Synthetic fixed stock proof controls; never invoke real stock_bindings()."""

from __future__ import annotations

import copy
import hashlib
import importlib.machinery
import json
import sys
import types
import unittest
import zlib
from unittest.mock import patch

from tools import flitz_semgrep_private_wheel_stock as stock

LIBZ = "/usr/lib/x86_64-linux-gnu/libz.so.1.3.1"


def mapped(path):
    return ("1000-2000 r-xp 00000000 00:01 1 " + path + "\n").encode("ascii")


def builtin(name):
    loader = importlib.machinery.BuiltinImporter
    spec = importlib.machinery.ModuleSpec(name, loader, origin="built-in")
    module = types.ModuleType(name)
    module.__spec__ = spec
    module.__loader__ = loader
    return module, spec, loader


def struct_wrapper():
    loader = importlib.machinery.SourceFileLoader("struct", stock.STRUCT_FILE)
    spec = importlib.machinery.ModuleSpec("struct", loader, origin=stock.STRUCT_FILE)
    spec.has_location = True
    module = types.ModuleType("struct")
    module.__spec__ = spec
    module.__loader__ = loader
    native = types.SimpleNamespace(unpack=object(), unpack_from=object())
    module.unpack = native.unpack
    module.unpack_from = native.unpack_from
    return module, spec, loader, native


class StockWheelTests(unittest.TestCase):
    def test_exact_libz_map_one_canonical_path(self):
        raw = mapped(LIBZ) + mapped("/usr/bin/python3.14") + mapped(LIBZ)
        self.assertEqual(stock.libz_path(raw).as_posix(), LIBZ)
        for value in (
            b"",
            mapped("/lib/x86_64-linux-gnu/libz.so.1.3.1"),
            mapped(LIBZ + " (deleted)"),
            mapped(LIBZ) + mapped(LIBZ + ".2"),
            mapped("/usr/lib/x86_64-linux-gnu/libz.so.not-a-version"),
        ):
            with self.assertRaises(stock.StockHold):
                stock.libz_path(value)
        with self.assertRaises(stock.StockHold):
            stock.libz_path(b"x" * (stock.MIB + 1))

    def test_fixed_builtin_candidate_and_no_foreign_name(self):
        module, spec, loader = builtin("zlib")
        frozen = types.SimpleNamespace(BuiltinImporter=loader)
        with patch.object(loader, "find_spec", return_value=spec) as find:
            self.assertIs(stock.builtin_candidate(frozen, "zlib"), spec)
            find.assert_called_once_with("zlib")
        with patch.object(loader, "find_spec") as find:
            with self.assertRaises(stock.StockHold):
                stock.builtin_candidate(frozen, "foreign")
            find.assert_not_called()
        spec.origin = "frozen"
        with patch.object(loader, "find_spec", return_value=spec), self.assertRaises(stock.StockHold):
            stock.builtin_candidate(frozen, "zlib")
        self.assertIs(module.__spec__, spec)

    def test_builtin_module_identity_and_spec(self):
        for name in ("zlib", "_struct"):
            module, spec, loader = builtin(name)
            frozen = types.SimpleNamespace(BuiltinImporter=loader)
            self.assertEqual(stock.builtin_module(module, spec, name, frozen, {name: module}), (module, spec, loader))
            with self.assertRaises(stock.StockHold):
                stock.builtin_module(module, spec, name, frozen, {name: types.ModuleType(name)})
            spec.has_location = True
            with self.assertRaises(stock.StockHold):
                stock.builtin_module(module, spec, name, frozen, {name: module})
            spec.has_location = False
            module.__loader__ = object()
            with self.assertRaises(stock.StockHold):
                stock.builtin_module(module, spec, name, frozen, {name: module})

    def test_struct_wrapper_exact_candidate_path(self):
        module, spec, loader, native = struct_wrapper()
        external = types.SimpleNamespace(
            PathFinder=importlib.machinery.PathFinder, SourceFileLoader=importlib.machinery.SourceFileLoader
        )
        with patch.object(external.PathFinder, "find_spec", return_value=spec) as find:
            self.assertIs(stock.struct_candidate(external, stock.STDLIB_PATHS), spec)
            find.assert_called_once_with("struct", stock.STDLIB_PATHS)
        with patch.object(external.PathFinder, "find_spec") as find:
            with self.assertRaises(stock.StockHold):
                stock.struct_candidate(external, ["/foreign"])
            find.assert_not_called()
        self.assertEqual(
            stock.struct_module(module, spec, native, external, {"struct": module}), (module, spec, loader)
        )
        module.unpack = object()
        with self.assertRaises(stock.StockHold):
            stock.struct_module(module, spec, native, external, {"struct": module})

    def test_struct_wrapper_location_and_binding_refusals(self):
        module, spec, loader, native = struct_wrapper()
        external = types.SimpleNamespace(SourceFileLoader=importlib.machinery.SourceFileLoader)
        with self.assertRaises(stock.StockHold):
            stock.struct_module(module, spec, native, external, {"struct": types.ModuleType("struct")})
        spec.has_location = False
        with self.assertRaises(stock.StockHold):
            stock.struct_module(module, spec, native, external, {"struct": module})
        spec.has_location = True
        loader.path = "/foreign/struct.py"
        with self.assertRaises(stock.StockHold):
            stock.struct_module(module, spec, native, external, {"struct": module})

    def test_exact_export_relation_only(self):
        # Actual module/importer/CP/libz custody is intentionally not claimed.
        stock.zlib_exports(zlib)
        with self.assertRaises(stock.StockHold):
            stock.zlib_exports(types.SimpleNamespace(crc32=len, decompressobj=len))
        self.assertIs(type(sys), types.ModuleType)

    def test_exact_finite_inventory_receipt_join(self):
        # Synthetic rows only; no actual wheel bytes or supplier paths.
        extents = [230000] * 67 + [15654236 - 230000 * 67, 286679378, 286716565]
        complete = tuple((f"fixture-{i}", extent, f"{i + 1:064x}") for i, extent in enumerate(extents))
        rows = []
        for ordinal, role in enumerate(complete):
            value = dict.fromkeys(stock.ROW_HASHES, "1" * 64)
            value.update(
                {
                    "ordinal": ordinal,
                    "archive_bytes": role[1],
                    "archive_sha256": role[2],
                    "decoded_bytes": 100,
                    "members": 4,
                    "regular_files": 4,
                    "directories": 0,
                    "tags": 1,
                    "metadata_version": "2.4",
                    "license_expression_present": True,
                    "declared_notices": 1,
                    "present_declared_notices": 1,
                    "notice_like_members": 1,
                    "requires_dist": 0,
                }
            )
            rows.append(value)

        def seal(receipt):
            raw = json.dumps(receipt["rows"], separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
            receipt["inventory_sha256"] = hashlib.sha256(raw).hexdigest()

        receipt = {
            "state": "INERT_WHEEL_INVENTORY_ONLY",
            "count": 70,
            "archive_bytes": 589050179,
            "decoded_bytes": 7000,
            "inventory_sha256": None,
            "rows": rows,
            "rights": "UNASSESSED",
            "loader_authority": "UNASSESSED",
            "supplier_execute": False,
            "installer": False,
            "successor": False,
        }
        seal(receipt)
        raw = json.dumps(receipt["rows"], separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
        self.assertGreater(len(raw), 65536)
        self.assertLessEqual(len(raw), stock.MAX_INVENTORY_JSON)
        self.assertTrue(stock.exact_inventory_receipt(receipt, complete))
        for key, bad in (
            ("ordinal", True),
            ("archive_bytes", True),
            ("archive_sha256", "0" * 64),
            ("metadata_version", "9.0"),
            ("present_declared_notices", 0),
            ("notice_like_members", 0),
            ("record_sha256", "bad"),
            ("directories", 1),
        ):
            changed = copy.deepcopy(receipt)
            changed["rows"][0][key] = bad
            seal(changed)
            with self.assertRaises(stock.StockHold):
                stock.exact_inventory_receipt(changed, complete)
        changed = copy.deepcopy(receipt)
        changed["rows"][0]["raw_path"] = "synthetic"
        seal(changed)
        with self.assertRaises(stock.StockHold):
            stock.exact_inventory_receipt(changed, complete)
        changed = copy.deepcopy(receipt)
        changed["rights"] = "YES"
        with self.assertRaises(stock.StockHold):
            stock.exact_inventory_receipt(changed, complete)
        changed = copy.deepcopy(receipt)
        changed["inventory_sha256"] = "0" * 64
        with self.assertRaises(stock.StockHold):
            stock.exact_inventory_receipt(changed, complete)

    def test_exact_schema_json_maximum(self):
        rows = []
        for ordinal in range(70):
            value = dict.fromkeys(stock.ROW_HASHES, "f" * 64)
            value.update(
                {
                    "ordinal": ordinal,
                    "archive_bytes": 536870912,
                    "decoded_bytes": 1073741824,
                    "members": 65534,
                    "regular_files": 32767,
                    "directories": 32767,
                    "tags": 512,
                    "metadata_version": "2.6",
                    "license_expression_present": False,
                    "declared_notices": 1024,
                    "present_declared_notices": 1024,
                    "notice_like_members": 32767,
                    "requires_dist": 16384,
                }
            )
            rows.append(value)
        encoded = json.dumps(rows, separators=(",", ":"), ensure_ascii=True).encode("ascii") + b"\n"
        self.assertEqual(len(encoded), stock.MAX_INVENTORY_JSON)
        self.assertEqual(
            max(len(json.dumps(row, separators=(",", ":"), ensure_ascii=True).encode("ascii")) for row in rows),
            stock.MAX_INVENTORY_ROW_JSON,
        )
        self.assertEqual((stock.MAX_INVENTORY_JSON, stock.MAX_INVENTORY_ROW_JSON), (70132, 1001))
