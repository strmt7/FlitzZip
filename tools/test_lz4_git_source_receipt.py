"""Independent synthetic native Git object geometry and source identity controls."""

from __future__ import annotations

import json
import unittest
from dataclasses import fields, replace
from hashlib import sha1, sha256

import lz4_git_source_receipt as lz


def canonical(obj):
    return (
        json.dumps(obj, sort_keys=True, ensure_ascii=True, separators=(",", ":"), allow_nan=False).encode("ascii")
        + b"\n"
    )


def object_id(kind, raw):
    return sha1(
        kind.encode("ascii") + b" " + str(len(raw)).encode("ascii") + b"\0" + raw, usedforsecurity=False
    ).hexdigest()


def pin(raw):
    return lz.Pin(len(raw), sha256(raw).hexdigest())


def blob(path, raw, mode="100644"):
    return {"path": path, "mode": mode, "type": "blob", "oid": object_id("blob", raw), "size": len(raw)}


def directory(path, raw):
    return {"path": path, "mode": "040000", "type": "tree", "oid": object_id("tree", raw), "size": None}


def raw_entry(mode, name, oid):
    return mode.encode("ascii") + b" " + name.encode("ascii") + b"\0" + bytes.fromhex(oid)


def fixture():
    # Independently authored tiny text fixtures; no actual supplier bodies.
    roles = (
        lz.Body("lib/LICENSE", b"Synthetic fixture notice.\n"),
        lz.Body("lib/lz4.c", b"fixture-c\n"),
        lz.Body("lib/lz4.h", b"fixture-h\n"),
    )
    leaf_l, leaf_c, leaf_h = [blob(body.path, body.raw) for body in roles]
    readme = blob("README.md", b"root fixture\n")
    doc = blob("docs/note.txt", b"other unselected body\n", "100755")
    # Explicit manual native ordering, not the candidate's reconstruction.
    lib_raw = (
        raw_entry("100644", "LICENSE", leaf_l["oid"])
        + raw_entry("100644", "lz4.c", leaf_c["oid"])
        + raw_entry("100644", "lz4.h", leaf_h["oid"])
    )
    docs_raw = raw_entry("100755", "note.txt", doc["oid"])
    lib = directory("lib", lib_raw)
    docs = directory("docs", docs_raw)
    root_raw = (
        raw_entry("100644", "README.md", readme["oid"])
        + raw_entry("40000", "docs", docs["oid"])
        + raw_entry("40000", "lib", lib["oid"])
    )
    root = object_id("tree", root_raw)
    commit_raw = (
        b"tree " + root.encode("ascii") + b"\nauthor Fixture <fixture@example.invalid> 0 +0000\n"
        b"committer Fixture <fixture@example.invalid> 0 +0000\n\nSynthetic fixture\n"
    )
    commit = object_id("commit", commit_raw)
    listing = canonical(
        {
            "schema": lz.SCHEMA,
            "repository": "synthetic/lz4",
            "tag": "synthetic-v1",
            "commit": commit,
            "root": root,
            "rows": [readme, docs, doc, lib, leaf_l, leaf_c, leaf_h],
        }
    )
    origin = canonical(
        {
            "schema": lz.SYNTHETIC_ORIGIN,
            "repository": "synthetic/lz4",
            "tag": "synthetic-v1",
            "commit": commit,
            "tree": root,
            "synthetic": True,
        }
    )
    role_pins = tuple(lz.RolePin(body.path, object_id("blob", body.raw), pin(body.raw)) for body in roles)
    authority = lz.Authority(
        lz.Mode.SYNTHETIC,
        "synthetic/lz4",
        "synthetic-v1",
        commit,
        root,
        pin(origin),
        pin(commit_raw),
        pin(listing),
        7,
        3,
        5,
        len(root_raw) + len(lib_raw) + len(docs_raw),
        sha256(root_raw).hexdigest(),
        role_pins,
    )
    return authority, lz.Evidence(origin, commit_raw, listing, roles), (root_raw, lib_raw, docs_raw)


def changed_listing(authority, evidence, data):
    raw = canonical(data)
    return replace(authority, listing=pin(raw)), replace(evidence, listing=raw)


def changed_origin(authority, evidence, data):
    raw = canonical(data)
    return replace(authority, origin=pin(raw)), replace(evidence, origin=raw)


class GitSourceTests(unittest.TestCase):
    def assert_no_authority(self, result):
        for name in (
            "local_signature_verified",
            "archive_equivalent",
            "vendor_execution_authorized",
            "build_authorized",
            "runtime_qualified",
            "rights_assessed",
            "distribution_authorized",
            "title_authority",
            "store_certified",
        ):
            self.assertIs(getattr(result, name), False)

    def test_exact_native_geometry_and_three_selected_roles(self):
        a, e, (root_raw, lib_raw, docs_raw) = fixture()
        self.assertEqual(len(root_raw) + len(lib_raw) + len(docs_raw), 235)
        result = lz.resolve(a, e)
        self.assertEqual(result.state, "SYNTHETIC_GIT_SOURCE_RELATION")
        self.assertEqual((result.rows, result.tree_nodes, result.blobs, result.tree_raw_bytes), (7, 3, 5, 235))
        self.assertEqual((result.selected_roles, result.selected_bytes), (3, sum(len(b.raw) for b in e.bodies)))
        self.assertEqual(result.root, object_id("tree", root_raw))
        self.assertEqual(result.commit, object_id("commit", e.commit))
        self.assertEqual(result.publisher_origin, "SYNTHETIC_ONLY")
        self.assert_no_authority(result)

    def test_official_pin_external_and_no_synthetic_impersonation(self):
        a, e, _ = fixture()
        with self.assertRaisesRegex(lz.Refusal, "LZ4_EXTERNAL_OFFICIAL_PIN"):
            lz.resolve(replace(a, mode=lz.Mode.OFFICIAL_PINNED), e)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_SYNTHETIC_DOMAIN"):
            lz.resolve(replace(a, repository="lz4/lz4", tag="v1.12.0"), e)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_EXTERNAL_OFFICIAL_PIN"):
            lz.resolve(replace(lz.OFFICIAL, origin=pin(e.origin)), e)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ORIGIN_BODY"):
            lz.resolve(lz.OFFICIAL, e)
        self.assertEqual((lz.OFFICIAL.rows, lz.OFFICIAL.tree_nodes, lz.OFFICIAL.blobs), (277, 46, 232))
        self.assertEqual(sum(r.body.bytes for r in lz.OFFICIAL.roles), 195517)
        self.assertEqual(tuple(r.path for r in lz.OFFICIAL.roles), lz.ROLES)

    def test_exact_origin_record_not_archive_or_signer_claim(self):
        a, e, _ = fixture()
        data = json.loads(e.origin)
        for key, value in (("archiveEquivalence", True), ("localSignatureVerified", True), ("publisher", "forged")):
            updated = dict(data, **{key: value})
            with self.subTest(key=key), self.assertRaisesRegex(lz.Refusal, "LZ4_ORIGIN_SCHEMA"):
                lz.resolve(*changed_origin(a, e, updated))
        for key, value in (("tag", "different"), ("tree", "f" * 40), ("synthetic", 1)):
            updated = dict(data, **{key: value})
            with self.subTest(key=key), self.assertRaisesRegex(lz.Refusal, "LZ4_ORIGIN_BINDING"):
                lz.resolve(*changed_origin(a, e, updated))

    def test_pins_before_source_relation(self):
        a, e, _ = fixture()
        for field, raw, code in (
            ("origin", e.origin + b"\n", "LZ4_ORIGIN_BODY"),
            ("commit", e.commit + b"\n", "LZ4_COMMIT_BODY"),
            ("listing", e.listing + b"\n", "LZ4_LISTING_BODY"),
        ):
            with self.subTest(field=field), self.assertRaisesRegex(lz.Refusal, code):
                lz.resolve(a, replace(e, **{field: raw}))

    def test_commit_native_and_tree_binding(self):
        a, e, _ = fixture()
        raw = e.commit + b"changed"
        with self.assertRaisesRegex(lz.Refusal, "LZ4_COMMIT_NATIVE"):
            lz.resolve(replace(a, commit_body=pin(raw)), replace(e, commit=raw))
        # Rebase a synthetic commit to a foreign tree, then join its origin and
        # listing context to the new commit. The tree header still must agree
        # with the independent root pin, not the self-supplied commit.
        raw = e.commit.replace(a.root.encode("ascii"), b"f" * 40, 1)
        commit = object_id("commit", raw)
        origin = canonical(dict(json.loads(e.origin), commit=commit))
        listing = canonical(dict(json.loads(e.listing), commit=commit))
        changed = replace(a, commit=commit, commit_body=pin(raw), origin=pin(origin), listing=pin(listing))
        observed = replace(e, commit=raw, origin=origin, listing=listing)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_COMMIT_TREE"):
            lz.resolve(changed, observed)
        duplicate = e.commit.replace(b"\nauthor", b"\ntree " + a.root.encode("ascii") + b"\nauthor", 1)
        native = object_id("commit", duplicate)
        origin = canonical(dict(json.loads(e.origin), commit=native))
        listing = canonical(dict(json.loads(e.listing), commit=native))
        with self.assertRaisesRegex(lz.Refusal, "LZ4_COMMIT_TREE"):
            lz.resolve(
                replace(a, commit=native, commit_body=pin(duplicate), origin=pin(origin), listing=pin(listing)),
                replace(e, commit=duplicate, origin=origin, listing=listing),
            )

    def test_strict_json_duplicate_escape_float_noncanonical(self):
        a, e, _ = fixture()
        for raw, code in (
            (e.listing.replace(b'"schema":', b'"schema":"x","schema":', 1), "LZ4_JSON_DUPLICATE"),
            (e.listing.replace(b"README.md", b"READM\\u0045.md", 1), "LZ4_JSON_ESCAPE"),
            (e.listing.replace(b'"size":13', b'"size":13.0', 1), "LZ4_JSON_NUMBER"),
            (b" " + e.listing, "LZ4_JSON_CANONICAL"),
            (b"[[[[[0]]]]]\n", "LZ4_JSON_DEPTH"),
        ):
            self.assertNotEqual(raw, e.listing)
            changed = replace(a, listing=pin(raw))
            with self.subTest(code=code), self.assertRaisesRegex(lz.Refusal, code):
                lz.resolve(changed, replace(e, listing=raw))

    def test_row_order_case_alias_path_and_missing_parent(self):
        a, e, _ = fixture()
        data = json.loads(e.listing)
        rows = data["rows"]
        ordered = dict(data, rows=list(reversed(rows)))
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROW_ORDER"):
            lz.resolve(*changed_listing(a, e, ordered))
        duplicate = dict(data, rows=[rows[0], rows[0], *rows[2:]])
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROW_ORDER"):
            lz.resolve(*changed_listing(a, e, duplicate))
        for replacement, code in (
            ("Lib", "LZ4_PATH_ALIAS"),
            ("../outside", "LZ4_PATH"),
            ("missing/note.txt", "LZ4_TREE_PARENT"),
            ("docs/note.txt.", "LZ4_PATH"),
        ):
            updated = [dict(row, path=replacement) if row["path"] == "docs/note.txt" else row for row in rows]
            updated.sort(key=lambda row: row["path"])
            with self.subTest(code=code), self.assertRaisesRegex(lz.Refusal, code):
                lz.resolve(*changed_listing(a, e, dict(data, rows=updated)))

    def test_closed_modes_types_and_bounds(self):
        a, e, _ = fixture()
        data = json.loads(e.listing)
        for changes, code in (
            ({"mode": "120000"}, "LZ4_ROW_MODE"),
            ({"mode": "160000", "type": "commit"}, "LZ4_ROW_MODE"),
            ({"size": True}, "LZ4_ROW_SIZE"),
            ({"size": lz.MAX_BLOB_SIZE + 1}, "LZ4_ROW_SIZE"),
            ({"oid": "0" * 40}, "LZ4_ROW_NATIVE"),
            ({"extra": 1}, "LZ4_ROW_SCHEMA"),
        ):
            rows = [dict(row, **changes) if row["path"] == "docs/note.txt" else row for row in data["rows"]]
            with self.subTest(code=code), self.assertRaisesRegex(lz.Refusal, code):
                lz.resolve(*changed_listing(a, e, dict(data, rows=rows)))
        rows = [dict(row, size=1) if row["path"] == "docs" else row for row in data["rows"]]
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROW_MODE"):
            lz.resolve(*changed_listing(a, e, dict(data, rows=rows)))

    def test_complete_recursive_tree_native_and_root_strong(self):
        a, e, _ = fixture()
        data = json.loads(e.listing)
        for path in ("README.md", "docs/note.txt", "lib"):
            rows = [dict(row, oid="f" * 40) if row["path"] == path else row for row in data["rows"]]
            with self.subTest(path=path), self.assertRaisesRegex(lz.Refusal, "LZ4_TREE_NATIVE"):
                lz.resolve(*changed_listing(a, e, dict(data, rows=rows)))
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROOT_STRONG"):
            lz.resolve(replace(a, root_sha256="0" * 64), e)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_TREE_EXTENT"):
            lz.resolve(replace(a, tree_raw_bytes=a.tree_raw_bytes + 1), e)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_TREE_COUNTS"):
            lz.resolve(replace(a, tree_nodes=a.tree_nodes + 1, blobs=a.blobs - 1), e)

    def test_exact_selected_three_order_no_hc_frame_or_root_license(self):
        a, e, _ = fixture()
        bodies = e.bodies
        for wrong in (
            bodies[:-1],
            (*bodies, lz.Body("lib/lz4hc.c", b"extra")),
            (bodies[1], bodies[0], bodies[2]),
            (bodies[0], bodies[0], bodies[2]),
            (replace(bodies[0], path="LICENSE"), *bodies[1:]),
        ):
            with self.assertRaisesRegex(lz.Refusal, "LZ4_BODY_ROSTER"):
                lz.resolve(a, replace(e, bodies=wrong))
        wrong = replace(a.roles[0], path="LICENSE")
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_PIN_ROSTER"):
            lz.resolve(replace(a, roles=(wrong, *a.roles[1:])), e)

    def test_exact_selected_body_strong_native_and_leaf(self):
        a, e, _ = fixture()
        body = e.bodies[1]
        changed = replace(body, raw=b"X" + body.raw[1:])
        replacement = replace(e, bodies=(e.bodies[0], changed, e.bodies[2]))
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_BODY"):
            lz.resolve(a, replacement)
        # Re-pin only the changed synthetic body, without changing its native
        # leaf. Strong bytes now match the supplied fixture pin but Git does not.
        changed_pin = replace(a.roles[1], body=pin(changed.raw))
        altered = replace(a, roles=(a.roles[0], changed_pin, a.roles[2]))
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_NATIVE"):
            lz.resolve(altered, replacement)
        wrong = replace(a.roles[1], native="e" * 40)
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_LEAF"):
            lz.resolve(replace(a, roles=(a.roles[0], wrong, a.roles[2])), e)
        wrong = replace(body, raw=body.raw + b"\n")
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_BODY"):
            lz.resolve(a, replace(e, bodies=(e.bodies[0], wrong, e.bodies[2])))
        # Native tree identity covers path/mode/OID, not optional blob-size
        # metadata; selected role size join must independently fail this change.
        data = json.loads(e.listing)
        rows = [dict(r, size=r["size"] + 1) if r["path"] == "lib/lz4.c" else r for r in data["rows"]]
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_LEAF"):
            lz.resolve(*changed_listing(a, e, dict(data, rows=rows)))

    def test_authority_count_and_extent_caps(self):
        a, e, _ = fixture()
        for changes, code in (
            ({"rows": True}, "LZ4_ROW_PIN"),
            ({"rows": lz.MAX_ROWS + 1}, "LZ4_ROW_PIN"),
            ({"tree_nodes": 0}, "LZ4_TREE_PIN"),
            ({"blobs": a.blobs + 1}, "LZ4_ROW_GEOMETRY"),
            ({"tree_raw_bytes": lz.MAX_TREE_BYTES + 1}, "LZ4_TREE_EXTENT_PIN"),
            ({"listing": lz.Pin(lz.MAX_LISTING + 1, a.listing.sha256)}, "LZ4_LISTING_PIN"),
            ({"mode": "SYNTHETIC"}, "LZ4_AUTHORITY_TYPE"),
        ):
            with self.subTest(code=code), self.assertRaisesRegex(lz.Refusal, code):
                lz.resolve(replace(a, **changes), e)
        role = replace(a.roles[0], body=lz.Pin(lz.MAX_SELECTED_BODY + 1, a.roles[0].body.sha256))
        with self.assertRaisesRegex(lz.Refusal, "LZ4_ROLE_BODY_PIN"):
            lz.resolve(replace(a, roles=(role, *a.roles[1:])), e)

    def test_result_privacy_and_false_authorities(self):
        a, e, _ = fixture()
        result = lz.resolve(a, e)
        self.assert_no_authority(result)
        self.assertEqual(
            tuple(f.name for f in fields(result)),
            (
                "state",
                "repository",
                "tag",
                "commit",
                "root",
                "rows",
                "tree_nodes",
                "blobs",
                "tree_raw_bytes",
                "tree_ledger_sha256",
                "selected_roles",
                "selected_bytes",
                "selected_ledger_sha256",
                "publisher_origin",
                "local_signature_verified",
                "archive_equivalent",
                "vendor_execution_authorized",
                "build_authorized",
                "runtime_qualified",
                "rights_assessed",
                "distribution_authorized",
                "title_authority",
                "store_certified",
            ),
        )
        self.assertNotIn("fixture-c", repr(result))
        self.assertNotIn("other unselected body", repr(result))
        with self.assertRaisesRegex(lz.Refusal, "^LZ4_ROLE_BODY$"):
            lz.resolve(a, replace(e, bodies=(e.bodies[0], lz.Body("lib/lz4.c", b"nonpublic"), e.bodies[2])))


if __name__ == "__main__":
    unittest.main()
