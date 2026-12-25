"""Pure private conservation observer controls; no Git, scanner or package runs."""

import copy
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import devskim_same_job_observer as actor

OID = "a" * 40
OTHER = "b" * 40


class SameJobObserverPureTests(unittest.TestCase):
    def test_exact_sdk_global_json_selection(self):
        value = actor.exact_json(actor.SDK_GLOBAL)
        self.assertEqual(
            value,
            {"sdk": {"version": "10.0.405", "rollForward": "disable", "allowPrerelease": False}},
        )
        self.assertEqual(actor.SDK_VERSION_OUT, b"10.0.405\n")
        self.assertEqual(actor.known.SDK_VERSION, value["sdk"]["version"])

    def test_exact_sdk_selection_receipt_shape_refuses_wrong_version_and_unknown_roles(self):
        value = {
            "schema": "flitz-devskim-sdk-selection/1",
            "version": "10.0.405",
            **{name: {"pin": [], "stamp": []} for name in ("dotnet", "global", "feed_config", "package")},
            "directories": dict.fromkeys(("context", "feed", "cache"), []),
        }
        self.assertEqual(actor.sdk_selection_record(actor.json_bytes(value)), value)
        for changed in (
            {**value, "version": "11.0.101"},
            {**value, "foreign": {}},
            {**value, "dotnet": {"pin": []}},
            {**value, "directories": {"context": [], "foreign": [], "cache": []}},
        ):
            with self.subTest():
                with self.assertRaises(ValueError):
                    actor.sdk_selection_record(actor.json_bytes(changed))
        with self.assertRaises(ValueError):
            actor.sdk_selection_record(actor.json_bytes(value).rstrip(b"\n"))

    def test_exact_tree_and_index(self):
        tree = f"100644 blob {OID}  3\ta.py\x00100755 blob {OTHER} 0\tb.sh\0".encode()
        index = f"100644 {OID} 0\ta.py\x00100755 {OTHER} 0\tb.sh\0".encode()
        rows = actor.tree_rows(tree)
        self.assertEqual(actor.index_rows(index), {key: value[:2] for key, value in rows.items()})
        self.assertEqual(rows["a.py"], ("100644", OID, 3))
        for bad in (
            tree[:-1],
            tree + tree,
            tree.replace(b"a.py", b"../a.py"),
            tree.replace(b"100644", b"120000"),
            tree.replace(b"  3", b" -1"),
            tree.replace(b"blob", b"tree"),
        ):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.tree_rows(bad)
        for bad in (index[:-1], index + index, index.replace(b" 0\t", b" 1\t"), index.replace(b"b.sh", b"/b.sh")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.index_rows(bad)

    def test_exact_attribute_order(self):
        names = ["a.py", "b.sh"]
        values = ("set", "lf", "unspecified", "unspecified", "unspecified")
        raw = b"".join(
            (name + "\0" + key + "\0" + value + "\0").encode()
            for name in names
            for key, value in zip(actor.FIELDS, values, strict=True)
        )
        attrs = actor.attr_rows(raw, names)
        self.assertEqual([x.path for x in attrs], names)
        self.assertEqual(attrs[0].eol, "lf")
        for bad in (raw[:-1], raw + raw, raw.replace(b"filter", b"ident"), raw.replace(b"a.py", b"b.sh")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.attr_rows(bad, names)

    def test_exact_batch_bytes(self):
        roster = {"a.py": ("100644", OID, 3), "b.sh": ("100755", OTHER, 0)}
        raw = f"{OID} blob 3\n".encode() + b"x\ny\n" + f"{OTHER} blob 0\n\n".encode()
        self.assertEqual(actor.batch_bodies(raw, list(roster), roster), {"a.py": b"x\ny", "b.sh": b""})
        for bad in (raw[:-1], raw + b"x", raw.replace(OID.encode(), OTHER.encode()), raw.replace(b"blob 3", b"blob 4")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.batch_bodies(bad, list(roster), roster)

    def test_exact_private_frames(self):
        bodies = [b"", b"abc\0\n", b"abc\0\n"]
        raw = actor.encode_frames(bodies)
        pins = [actor.pin(b) for b in bodies]
        self.assertEqual(actor.decode_frames(raw, pins), bodies)
        for bad in (raw[:-1], raw + b"x", raw[:8] + bytes([6]) + raw[9:], raw[:-2] + b"xx"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                actor.decode_frames(bad, pins)
        with self.assertRaises(ValueError):
            actor.decode_frames(raw, pins[:-1])

    def test_exact_render_conservation(self):
        value = {
            "schema": "flitz-devskim-private-aggregate/1",
            "state": "OBSERVED_ONLY",
            "coverage": "UNASSESSED",
            "partition_authorized": False,
            "legacy_upload": "UNCHANGED",
            "raw": 3,
            "normalized": 3,
            "categories": [0, 0, 1, 0, 0, 2, 0, 0],
            "scope_totals": {key: 0 for key in actor.receipt.BUCKETS},
            "rule_scope_counts": [["docs", "DS173237", "error", 2], ["tools", "DS126858", "error", 1]],
        }
        value["scope_totals"]["docs"] = 2
        value["scope_totals"]["tools"] = 1
        self.assertEqual(actor.render(value), value)
        for key, changed in (
            ("coverage", "CLEAN"),
            ("partition_authorized", True),
            ("normalized", 2),
            ("raw", True),
            ("categories", [0] * 8),
            ("legacy_upload", "CHANGED"),
        ):
            candidate = {**value, key: changed}
            with self.subTest(key=key), self.assertRaises(ValueError):
                actor.render(candidate)
        for row in (
            ["tools", "DS126858", "error", 1],
            ["tools", "arbitrary\nsecret", "error", 1],
            ["tools", "DS126858", "error", True],
        ):
            candidate = copy.deepcopy(value)
            candidate["rule_scope_counts"].append(row)
            with self.subTest(row=row), self.assertRaises(ValueError):
                actor.render(candidate)

    def test_expired_phase_refuses_before_git_launch(self):
        with mock.patch.object(actor, "DEADLINE", 10.0):
            with mock.patch.object(actor.time, "monotonic", return_value=9.0):
                actor.tick()
            with mock.patch.object(actor.time, "monotonic", return_value=10.0):
                with self.assertRaises(ValueError):
                    actor.tick()
                native = object.__new__(actor.Git)
                with mock.patch.object(actor.subprocess, "Popen") as launch:
                    with self.assertRaises(ValueError):
                        native.call(["--version"])
                    launch.assert_not_called()

    def test_exact_install_predicate_stages(self):
        toolroot = Path("/private-synthetic-tools")
        sdk = Path("/private-synthetic-sdk")
        top = toolroot / ".store" / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        roster = {
            "devskim": (1, "a" * 64),
            (top / "project.assets.json").relative_to(toolroot).as_posix(): (2, "b" * 64),
        }
        projection = SimpleNamespace(closures={"net10.0": ()})
        argv = (toolroot, sdk, actor.package, projection, {}, b"", Path("/private-synthetic-feed"), b"")
        with mock.patch.object(actor, "PHASE", "host"):
            with (
                mock.patch.object(actor.known, "inventory", side_effect=ValueError),
                mock.patch.object(actor, "check_assets_observed") as assets,
                self.assertRaises(ValueError),
            ):
                actor.check_install_observed(*argv)
            assets.assert_not_called()
            self.assertEqual(actor.PHASE, "producer-install-tool-roster")
            with (
                mock.patch.object(actor.known, "inventory", return_value=roster),
                mock.patch.object(actor, "check_assets_observed", side_effect=ValueError),
                self.assertRaises(ValueError),
            ):
                actor.check_install_observed(*argv)
            self.assertEqual(actor.PHASE, "producer-install-assets")
            with (
                mock.patch.object(actor.known, "inventory", side_effect=[roster, {}]),
                mock.patch.object(actor, "check_assets_observed"),
                mock.patch.object(actor.package, "match_installed", return_value=0),
                self.assertRaises(ValueError),
            ):
                actor.check_install_observed(*argv)
            self.assertEqual(actor.PHASE, "producer-install-net10")

    def test_exact_assets_predicate_stages(self):
        path = Path("/private-synthetic-assets")
        key = actor.known.PACKAGE_ID + "/" + actor.known.PACKAGE_VERSION
        target = "net10.0/linux-x64"
        tool_key = "tools/net10.0/any/authored.dll"
        correct = {
            "version": 3,
            "targets": {target: {key: {"type": "package", "packageType": ["DotnetTool"], "tools": {tool_key: {}}}}},
            "libraries": {},
            "projectFileDependencyGroups": {},
        }
        with mock.patch.object(actor, "PHASE", "host"):
            with mock.patch.object(actor.known, "read_role", return_value=(None, actor.json_bytes(correct))):
                actor.check_assets_observed(path, {"authored.dll"})
            for phase, mutate in (
                ("producer-assets-schema", lambda d: d.update(version=4)),
                ("producer-assets-targets", lambda d: d.update(targets={})),
                ("producer-assets-target", lambda d: d["targets"].update(other=d["targets"].pop(target))),
                (
                    "producer-assets-identity",
                    lambda d: d["targets"][target].update(other=d["targets"][target].pop(key)),
                ),
                ("producer-assets-package-type", lambda d: d["targets"][target][key].update(packageType=["other"])),
                ("producer-assets-tools", lambda d: d["targets"][target][key].update(tools=[])),
                ("producer-assets-tool-keys", lambda d: d["targets"][target][key].update(tools={})),
                (
                    "producer-assets-tool-values",
                    lambda d: d["targets"][target][key]["tools"][tool_key].update(extra=True),
                ),
            ):
                candidate = copy.deepcopy(correct)
                mutate(candidate)
                with (
                    self.subTest(phase=phase),
                    mock.patch.object(actor.known, "read_role", return_value=(None, actor.json_bytes(candidate))),
                    self.assertRaises(ValueError),
                ):
                    actor.check_assets_observed(path, {"authored.dll"})
                self.assertEqual(actor.PHASE, phase)

    def test_exact_store_scope_refusal(self):
        toolroot = Path("/private-synthetic-tools")
        sdk = Path("/private-synthetic-sdk")
        top = toolroot / ".store" / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        install = top / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        self.assertEqual(actor.store_scope(install / "authored.dll", toolroot, top, install), "producer-install-store")
        for path, phase in (
            (top / "project.assets.ridpackage.json", "producer-install-store-rid-assets"),
            (top / "other" / "authored", "producer-install-store-top-extra"),
            (toolroot / ".store" / "other" / "authored", "producer-install-store-other-store-other-package-other"),
            (toolroot / "authored", "producer-install-store-root-file"),
            (toolroot / "other" / "authored", "producer-install-store-other-tree"),
        ):
            self.assertEqual(actor.store_scope(path, toolroot, top, install), phase)
            roster = {
                "devskim": (1, "a" * 64),
                (top / "project.assets.json").relative_to(toolroot).as_posix(): (2, "b" * 64),
                path.relative_to(toolroot).as_posix(): (3, "c" * 64),
            }
            projection = SimpleNamespace(closures={"net10.0": ()})
            argv = (toolroot, sdk, actor.package, projection, {}, b"", Path("/private-synthetic-feed"), b"")
            with (
                self.subTest(phase=phase),
                mock.patch.object(actor, "PHASE", "host"),
                mock.patch.object(actor.known, "inventory", side_effect=[roster, {}, {}, {}]),
                mock.patch.object(actor, "check_assets_observed"),
                mock.patch.object(actor.package, "match_installed", side_effect=[97, 97, 101]),
                mock.patch.object(actor.known, "elf_x64") as elf,
                mock.patch.object(actor, "emit_store_extra") as extra,
                self.assertRaises(ValueError),
            ):
                try:
                    actor.check_install_observed(*argv)
                finally:
                    self.assertEqual(actor.PHASE, phase)
                    elf.assert_not_called()
                    extra.assert_called_once()

    def test_exact_other_store_classes_never_admit(self):
        toolroot = Path("/private-synthetic-tools")
        store = toolroot / ".store"
        top = store / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        install = top / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        expected = (actor.known.NUPKG_BYTES, actor.known.NUPKG_SHA)
        cases = (
            (store / "authored", None, "root-other"),
            (store / ".stage" / "private-token" / "project.assets.json", None, "stage-assets"),
            (store / ".stage" / "private-token" / actor.known.NUPKG_NAME, None, "stage-package-name"),
            (store / ".stage" / "private-token" / "opaque", expected, "stage-exact-package"),
            (
                store / actor.known.PACKAGE_ID / "other-version" / ".nupkg.metadata",
                None,
                "same-package-package-metadata",
            ),
            (store / "other" / "unrecognized", None, "other-package-other"),
        )
        for path, identity, code in cases:
            with self.subTest(code=code):
                self.assertEqual(
                    actor.store_scope(path, toolroot, top, install, identity),
                    "producer-install-store-other-store-" + code,
                )
                self.assertNotEqual(actor.store_scope(path, toolroot, top, install, identity), "producer-install-store")

        for leaf, code in (
            (actor.known.NUPKG_NAME + ".sha512", "package-hash"),
            (actor.known.PACKAGE_ID.upper() + ".nuspec", "nuspec"),
            ("tools/net10.0/any/authored.dll", "tool-member"),
        ):
            self.assertEqual(
                actor.store_scope(store / "other" / leaf, toolroot, top, install),
                "producer-install-store-other-store-other-package-" + code,
            )

    def test_exact_complete_extra_store_inventory_classes(self):
        toolroot = Path("/private-synthetic-tools")
        store = toolroot / ".store"
        top = store / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        install = top / actor.known.PACKAGE_ID / actor.known.PACKAGE_VERSION
        a = (10, "a" * 64)
        b = (11, "b" * 64)
        c = (12, "c" * 64)
        exact_package = (actor.known.NUPKG_BYTES, actor.known.NUPKG_SHA)
        members = {"tools/net10.0/any/a.dll": a, "content/known.txt": b}
        roster = {
            "devskim": a,
            (top / "project.assets.json").relative_to(toolroot).as_posix(): a,
            (install / "tools/net10.0/any/a.dll").relative_to(toolroot).as_posix(): a,
            ".store/other.package/1.0.100/tools/net10.0/any/a.dll": a,
            ".store/Microsoft.CST.DevSkim.CLI/1.0.100/tools/net10.0/any/a.dll": c,
            ".store/.private-token/x/cache.lock": b,
            ".store/other.package/2.0.0/file.json": c,
            ".store/not package/thing/opaque": c,
            ".store/.stage/private-token/project.assets.json": c,
            f".store/{actor.known.PACKAGE_ID}/other/.nupkg.metadata": c,
            (top / "project.assets.ridpackage.json").relative_to(toolroot).as_posix(): c,
            ".store/root-token": exact_package,
            "root-token.tmp": c,
            "other-tree/file.nupkg": c,
            (top / "extra" / "something.nuspec").relative_to(toolroot).as_posix(): c,
        }
        counts = actor.extra_store_summary(roster, toolroot, top, install, members)
        self.assertEqual(counts["total"], 12)
        expected = {
            "scope_rid_assets": 1,
            "scope_top_extra": 1,
            "scope_store_root": 1,
            "scope_store_stage": 1,
            "scope_store_same": 1,
            "scope_store_other": 5,
            "scope_tool_root": 1,
            "scope_other_tree": 1,
            "other_case_alias": 1,
            "other_hidden": 1,
            "other_id_shape": 2,
            "other_non_id": 1,
            "other_version_exact": 2,
            "other_version_shape": 1,
            "other_version_other": 2,
            "join_path_body": 1,
            "join_path_only": 1,
            "join_body_only": 1,
            "join_neither": 9,
            "leaf_assets": 2,
            "leaf_metadata": 1,
            "leaf_nuspec": 1,
            "leaf_package": 1,
            "leaf_tool_member": 2,
            "leaf_lock_cache": 1,
            "leaf_tmp": 1,
            "leaf_json": 1,
            "leaf_other": 2,
            "exact_package_body": 1,
        }
        self.assertEqual({key: value for key, value in counts.items() if value and key != "total"}, expected)
        marker = actor.render_store_extra(counts)
        self.assertTrue(marker.startswith("DEVSKIM_PRIVATE_STORE_EXTRA state=HOLD total=12 "))
        self.assertNotIn("private-token", marker)
        self.assertNotIn("other.package", marker)
        self.assertNotIn("a" * 64, marker)
        self.assertNotIn(actor.known.NUPKG_SHA, marker)
        self.assertTrue(all(f"{key}={counts[key]}" in marker for key in actor.EXTRA_STORE_FIELDS))
        with mock.patch("builtins.print") as output:
            actor.emit_store_extra(counts)
            output.assert_called_once_with(marker, flush=True)
        allowed = {
            key: value
            for key, value in roster.items()
            if key == "devskim"
            or key == (top / "project.assets.json").relative_to(toolroot).as_posix()
            or (toolroot / key).is_relative_to(install)
        }
        self.assertIsNone(actor.render_store_extra(actor.extra_store_summary(allowed, toolroot, top, install, members)))
        for key, value in (("total", 13), ("join_path_body", True), ("leaf_other", 2049), ("unknown", 1)):
            changed = dict(counts)
            changed[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                actor.render_store_extra(changed)


if __name__ == "__main__":
    unittest.main()
