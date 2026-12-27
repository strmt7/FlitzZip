"""Independent finite pure controls for the source-policy shadow.

No filesystem, process, real Git, scanner, actual receipt or execution authority.
"""

import copy
import hashlib
import json
import unittest
from dataclasses import replace

import flitz_source_policy_v2 as subject


def oid(raw, fmt, kind="blob"):
    prefix = f"{kind} {len(raw)}\0".encode("ascii")
    return hashlib.new(fmt, prefix + raw).hexdigest()


def pins(raw, fmt):
    return [len(raw), hashlib.sha256(raw).hexdigest(), oid(raw, fmt)]


def tree(rows, fmt):
    dirs = {""}
    for path in rows:
        parts = path.split("/")
        dirs.update("/".join(parts[:i]) for i in range(1, len(parts)))
    out = {}
    for folder in sorted(dirs, key=lambda x: (x.count("/") + bool(x), x), reverse=True):
        prefix = folder + "/" if folder else ""
        entries = []
        for p, (mode, native, _) in rows.items():
            if p.startswith(prefix) and "/" not in p[len(prefix) :]:
                name = p[len(prefix) :]
                entries.append((name, mode, native, name))
        for p, native in out.items():
            if p.startswith(prefix) and "/" not in p[len(prefix) :] and p != folder:
                name = p[len(prefix) :]
                entries.append((name, "40000", native, name + "/"))
        complete = b"".join(
            (m + " " + n + "\0").encode("ascii") + bytes.fromhex(h)
            for n, m, h, _ in sorted(entries, key=lambda x: x[3])
        )
        out[folder] = oid(complete, fmt, "tree")
    return out[""]


def snapshot(files, held, fmt, parents=(), modes=None, nonce="fixture"):
    modes = {} if modes is None else modes
    rows = {p: (modes.get(p, "100644"), oid(b, fmt), len(b)) for p, b in files.items()}
    root = tree(rows, fmt)
    commit = (
        "tree "
        + root
        + "\n"
        + "".join("parent " + p + "\n" for p in parents)
        + "author Fixture <f@example.invalid> 1 +0000\n"
        + "committer Fixture <f@example.invalid> 1 +0000\n\n"
        + nonce
        + "\n"
    ).encode("ascii")
    return subject.Snapshot(
        oid(commit, fmt, "commit"),
        root,
        commit,
        tuple((p, *rows[p]) for p in sorted(rows)),
        tuple((p, files[p]) for p in sorted(held)),
    )


def notice(paths):
    return (
        "\n## Original-only source enrollment (conditional)\n\n"
        "The following newly enrolled original source paths are subject to the existing original-only terms, "
        "only to the extent the applicable copyright holder owns and may grant those rights:\n"
        + "".join("- " + p + "\n" for p in paths)
        + "\nNo prior grant, third-party material, service, supplier binary, title, combined work, "
        "release, Store, commercial distribution, or execution authority is changed by this enrollment.\n"
    ).encode("ascii")


class Fixture:
    def __init__(self, fmt, other_execution=False):
        self.fmt = fmt
        self.lic = b"Immutable historic grants.\n"
        self.files = {
            "LICENSING.md": self.lic,
            "README.md": b"old\n",
            "src/a.cpp": b"old material\n",
            "tools/ci/old.py": b"fixed executable proof\n",
            "data/example.txt": b"other\n",
        }
        self.held = {"LICENSING.md", "tools/ci/old.py"}
        fixed = [("tools/ci/old.py", *pins(self.files["tools/ci/old.py"], fmt))]
        if other_execution:
            helper = subject.OTHER_EXECUTION_ROLE[1]
            self.files[helper] = b"existing fixed other helper proof\n"
            self.held.add(helper)
            fixed.append((helper, *pins(self.files[helper], fmt)))
        self.base = snapshot(self.files, self.held, fmt)
        self.anchor = subject.Anchor(
            "strmt7/FlitzRAM" if fmt == "sha256" else "strmt7/FlitzFS",
            fmt,
            self.base.head,
            self.base.tree,
            "1" * 64,
            "2" * 64,
            "3" * 64,
            tuple(pins(self.lic, fmt)),
            (
                ("LICENSING.md", "100644", "GATE_INPUT"),
                ("README.md", "100644", "DOC_ONLY"),
                ("src/a.cpp", "100644", "MATERIAL"),
                ("tools/ci/old.py", "100644", "GATE_INPUT"),
            ),
            tuple(sorted(fixed)),
        )
        self.doc = {
            "schema": "flitz-source-policy/2",
            "repository": self.anchor.repository,
            "objectFormat": fmt,
            "generation": 1,
            "previous": None,
            "genesis": {
                "commit": self.base.head,
                "tree": self.base.tree,
                "v1PolicySHA256": "1" * 64,
                "historicalSHA256": "2" * 64,
                "verifierSHA256": "3" * 64,
                "licensePin": list(self.anchor.license_pin),
            },
            "retained": {
                "special": [list(x) for x in self.anchor.special],
                "executionPins": [list(x) for x in self.anchor.execution_pins],
            },
            "enrollment": {
                "authority": "SHADOW_ONLY",
                "default": "OTHER_SELECTED",
                "unknown": "HOLD_OR_FULL",
                "materialChange": False,
                "executionChange": False,
                "historicalRearm": False,
            },
            "notices": [],
            "lastTransition": {
                "kind": "GENESIS_SHADOW",
                "added": [subject.MANIFEST],
                "changed": [],
                "removed": [],
                "noticeIndex": None,
            },
        }
        self.first_files = dict(self.files)
        self.first_files[subject.MANIFEST] = subject.canonical(self.doc)
        self.first = snapshot(self.first_files, self.held | {subject.MANIFEST}, fmt, (self.base.head,))
        self.new = ".github/workflows/new.yml"
        self.new_bytes = b"original workflow source\n"

    def append(self, path=None, body=None, parent=None, prior=None):
        path = self.new if path is None else path
        body = self.new_bytes if body is None else body
        parent = self.first if parent is None else parent
        prior = self.first if prior is None else prior
        doc = copy.deepcopy(self.doc)
        doc["generation"] = 2
        old_pin = pins(self.first_files[subject.MANIFEST], self.fmt)
        doc["previous"] = {
            "generation": 1,
            "blob": old_pin[2],
            "sha256": old_pin[1],
            "commit": prior.head,
            "tree": prior.tree,
        }
        raw = notice([path])
        doc["notices"] = [
            {
                "kind": "ORIGINAL_ONLY_CONDITIONAL",
                "paths": [path],
                "noticePin": pins(raw, self.fmt),
                "sourcePins": [[path, *pins(body, self.fmt)]],
            }
        ]
        doc["lastTransition"] = {
            "kind": "APPEND_ORIGINAL_OTHER",
            "added": [path],
            "changed": [],
            "removed": [],
            "noticeIndex": 0,
        }
        files = dict(self.first_files)
        files[path] = body
        files["LICENSING.md"] = self.lic + raw
        files[subject.MANIFEST] = subject.canonical(doc)
        result = snapshot(files, self.held | {subject.MANIFEST, path}, self.fmt, (parent.head,))
        return doc, files, result

    def candidate(self, doc, files, parent=None, held=None, modes=None, raw=None):
        parent = self.first if parent is None else parent
        files = dict(files)
        files[subject.MANIFEST] = subject.canonical(doc) if raw is None else raw
        held = self.held | {subject.MANIFEST, self.new} if held is None else held
        return snapshot(files, held, self.fmt, (parent.head,), modes)

    def verify(self, *chain):
        return subject.check_shadow(self.anchor, self.base, chain)


class ShadowTests(unittest.TestCase):
    def assert_hold(self, reason, call, *args):
        with self.assertRaisesRegex(subject.Hold, "^" + reason + "$"):
            call(*args)

    def test_exact_native_both_formats_genesis_and_append(self):
        for fmt in ("sha1", "sha256"):
            f = Fixture(fmt)
            doc, files, v = f.append()
            self.assertEqual(subject.render_notice([f.new]), notice([f.new]))
            self.assertEqual(subject.pin(files[f.new], fmt), pins(files[f.new], fmt))
            a = f.verify(f.first)
            b = f.verify(f.first, v)
            self.assertEqual((a["generation"], b["generation"], b["lastDiff"]), (1, 2, 3))
            self.assertEqual(
                b["counts"], {"DOC_ONLY": 1, "GATE_INPUT": 2, "LOCKED": 0, "MATERIAL": 1, "OTHER_SELECTED": 3}
            )
            self.assertEqual(b["coverage"], "UNASSESSED")
            self.assertEqual(b["sourceAuthority"], "EXTERNAL_PRECONDITION")
            self.assertEqual(b["rights"], "UNASSESSED")
            self.assertTrue(
                all(
                    b[k] is False
                    for k in ("invocationAuthorized", "uploadAuthorized", "newSkipAuthorized", "historicalRearm")
                )
            )
            self.assertEqual(doc["notices"][0]["sourcePins"][0][1:], pins(f.new_bytes, fmt))

    def test_zip_native_identity_same_profile_not_reused(self):
        f = Fixture("sha1")
        _, _, v = f.append()
        z = replace(f.anchor, repository="strmt7/FlitzZip")
        self.assert_hold("MANIFEST_IDENTITY", subject.check_shadow, z, f.base, (f.first, v))
        doc = copy.deepcopy(f.doc)
        doc["repository"] = z.repository
        first = f.candidate(doc, f.first_files, f.base, f.held | {subject.MANIFEST})
        self.assertEqual(subject.check_shadow(z, f.base, (first,))["generation"], 1)

    def test_unchanged_manifest_broad_and_later_checkpoint(self):
        f = Fixture("sha1")
        files = dict(f.first_files)
        files["data/example.txt"] = b"changed unrelated\n"
        unrelated = snapshot(files, f.held | {subject.MANIFEST}, f.fmt, (f.first.head,))
        self.assertEqual(f.verify(f.first, unrelated)["state"], "BROAD_PENDING")
        doc, later_files, _ = f.append(parent=unrelated)
        later_files["data/example.txt"] = files["data/example.txt"]
        next_view = f.candidate(doc, later_files, unrelated)
        self.assertEqual(f.verify(f.first, unrelated, next_view)["generation"], 2)
        doc["previous"]["commit"] = unrelated.head
        wrong = f.candidate(doc, later_files, unrelated)
        self.assert_hold("PREVIOUS_MANIFEST", f.verify, f.first, unrelated, wrong)

    def test_canonical_json_duplicate_float_bool_and_unknown(self):
        f = Fixture("sha1")
        raw = f.first_files[subject.MANIFEST]
        for b, reason in (
            (raw[:-1], "MANIFEST_CANONICAL"),
            (b'{"x":1,"x":2}\n', "JSON_DUPLICATE"),
            (b'{"x":1.0}\n', "JSON_NUMBER"),
            (b'{"x":NaN}\n', "JSON_NUMBER"),
            (b'{"x":1}\n', "MANIFEST_SHAPE"),
            (b"\xff\n", "MANIFEST_JSON"),
        ):
            self.assert_hold(reason, subject.decode, b)
        for key, value in (
            ("generation", True),
            ("generation", -1),
            ("objectFormat", "sha256"),
            ("schema", "flitz-source-policy/3"),
        ):
            doc = copy.deepcopy(f.doc)
            doc[key] = value
            v = f.candidate(doc, f.first_files, f.base, f.held | {subject.MANIFEST})
            self.assert_hold("MANIFEST_IDENTITY", f.verify, v)

    def test_immutable_authority_exact_types(self):
        f = Fixture("sha256")
        for group, key, value, reason in (
            ("genesis", "verifierSHA256", "9" * 64, "IMMUTABLE_POLICY"),
            ("enrollment", "authority", "EXECUTE", "IMMUTABLE_POLICY"),
            ("enrollment", "historicalRearm", True, "IMMUTABLE_POLICY"),
            ("enrollment", "executionChange", 0, "IMMUTABLE_TYPES"),
            ("retained", "special", [], "IMMUTABLE_POLICY"),
        ):
            doc = copy.deepcopy(f.doc)
            doc[group][key] = value
            v = f.candidate(doc, f.first_files, f.base, f.held | {subject.MANIFEST})
            self.assert_hold(reason, f.verify, v)

    def test_native_tree_commit_and_held_body_mismatch(self):
        f = Fixture("sha256")
        _, _, v = f.append()
        self.assert_hold("TREE_NATIVE", f.verify, f.first, replace(v, tree="1" * 64))
        self.assert_hold("COMMIT_BODY", f.verify, f.first, replace(v, head="2" * 64))
        rows = list(v.held_bodies)
        rows[0] = (rows[0][0], rows[0][1] + b"bad")
        self.assert_hold("BODY_NATIVE", f.verify, f.first, replace(v, held_bodies=tuple(rows)))

    def test_chain_parent_and_multi_parent_refusal(self):
        f = Fixture("sha1")
        _, files, v = f.append()
        held = f.held | {subject.MANIFEST, f.new}
        wrong = snapshot(files, held, f.fmt, (f.base.head,))
        merge = snapshot(files, held, f.fmt, (f.first.head, f.base.head))
        duplicate = snapshot(files, held, f.fmt, (f.first.head, f.first.head))
        for snap, reason in ((wrong, "CHAIN_PARENT"), (merge, "CHAIN_NONLINEAR"), (duplicate, "CHAIN_NONLINEAR")):
            self.assert_hold(reason, f.verify, f.first, snap)
        self.assert_hold("CHAIN_PARENT", f.verify, f.first, v, v)

    def test_lic_prefix_notice_and_source_binding(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        for b in (
            b"foreign old grant\n" + notice([f.new]),
            files["LICENSING.md"] + b"extra\n",
            f.lic,
            f.lic.replace(b"\n", b"\r\n") + notice([f.new]),
        ):
            changed = dict(files)
            changed["LICENSING.md"] = b
            self.assert_hold("LICENSE_APPEND_ONLY", f.verify, f.first, f.candidate(doc, changed))
        changed = dict(files)
        changed[f.new] += b"mutation"
        self.assert_hold("NOTICE_SOURCE", f.verify, f.first, f.candidate(doc, changed))
        self.assert_hold("NOTICE_PATHS", f.verify, f.first, f.candidate(doc, files, held=f.held | {subject.MANIFEST}))

    def test_notice_kind_pin_and_transition_shape(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        for key, value, reason in (
            ("kind", "THIRD_PARTY", "NOTICE_KIND"),
            ("noticePin", [False, "1" * 64, "2" * 40], "PIN_SHAPE"),
            ("sourcePins", [[f.new, len(f.new_bytes), "2" * 64, "3" * 40]], "NOTICE_SOURCE"),
        ):
            changed = copy.deepcopy(doc)
            changed["notices"][0][key] = value
            self.assert_hold(reason, f.verify, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["lastTransition"]["noticeIndex"] = False
        self.assert_hold("TRANSITION_SHAPE", f.verify, f.first, f.candidate(changed, files))

    def test_existing_special_and_material_enrollment_refused(self):
        f = Fixture("sha256")
        for p in (
            "src/new.cpp",
            "tools/ci/old.py",
            "README.md",
            "CMakeLists.txt",
            "tools/ci/new.ps1",
            "tools/ci/new unsafe.yml",
        ):
            _, _, v = f.append(path=p)
            reason = "FIXED_EXECUTION_PIN" if p == "tools/ci/old.py" else "NOTICE_PATHS"
            self.assert_hold(reason, f.verify, f.first, v)

    def test_new_path_and_existing_diff_only(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        changed = dict(files)
        changed["data/example.txt"] += b"extra"
        self.assert_hold("NARROW_DIFF", f.verify, f.first, f.candidate(doc, changed))
        same = dict(files)
        same["data/unlisted.py"] = b"not enrolled\n"
        self.assert_hold("NARROW_DIFF", f.verify, f.first, f.candidate(doc, same))

    def test_protected_execution_and_missing_special(self):
        f = Fixture("sha1")
        doc, files, _ = f.append()
        changed = dict(files)
        changed["tools/ci/old.py"] += b"new executable"
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, changed))
        removed = dict(files)
        del removed["src/a.cpp"]
        self.assert_hold("SPECIAL_MODE_OR_ABSENT", f.verify, f.first, f.candidate(doc, removed))
        self.assert_hold(
            "SPECIAL_MODE_OR_ABSENT", f.verify, f.first, f.candidate(doc, files, modes={"src/a.cpp": "100755"})
        )

    def test_exact_existing_other_execution_pin_remains_other(self):
        f = Fixture("sha1", other_execution=True)
        helper = subject.OTHER_EXECUTION_ROLE[1]
        doc, files, v = f.append()
        positive = f.verify(f.first, v)
        self.assertEqual(positive["counts"]["OTHER_SELECTED"], 4)
        self.assertEqual(positive["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertFalse(positive["invocationAuthorized"])
        self.assertFalse(positive["historicalRearm"])
        self.assertNotIn(helper, {row[0] for row in f.anchor.special})

        changed = dict(files)
        changed[helper] += b"modified helper"
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, changed))
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, files, modes={helper: "100755"}))
        removed = dict(files)
        del removed[helper]
        held = (f.held - {helper}) | {subject.MANIFEST, f.new}
        self.assert_hold("FIXED_EXECUTION_PIN", f.verify, f.first, f.candidate(doc, removed, held=held))
        changed = copy.deepcopy(doc)
        changed["retained"]["executionPins"] = [row for row in changed["retained"]["executionPins"] if row[0] != helper]
        self.assert_hold("IMMUTABLE_POLICY", f.verify, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["retained"]["special"].append([helper, "100644", "GATE_INPUT"])
        self.assert_hold("IMMUTABLE_POLICY", f.verify, f.first, f.candidate(changed, files))

        root = f.anchor
        other = "data/example.txt"
        unauthorized = replace(
            root, execution_pins=tuple(sorted(root.execution_pins + ((other, *pins(f.files[other], f.fmt)),)))
        )
        self.assert_hold("ANCHOR_EXECUTION", subject.check_shadow, unauthorized, f.base, (f.first,))
        self.assert_hold(
            "ANCHOR_EXECUTION",
            subject.check_shadow,
            replace(
                root, execution_pins=tuple(sorted(root.execution_pins + ((subject.MANIFEST, 1, "1" * 64, "2" * 40),)))
            ),
            f.base,
            (f.first,),
        )
        wrong = replace(
            root,
            execution_pins=tuple(
                sorted((row[0], row[1], "0" * 64, row[3]) if row[0] == helper else row for row in root.execution_pins)
            ),
        )
        self.assert_hold("FIXED_EXECUTION_PIN", subject.check_shadow, wrong, f.base, (f.first,))
        absent = dict(f.files)
        del absent[helper]
        missing = snapshot(absent, f.held - {helper}, f.fmt)
        self.assert_hold(
            "BASE_ROSTER",
            subject.check_shadow,
            replace(root, head=missing.head, tree=missing.tree),
            missing,
            (f.first,),
        )
        ram = Fixture("sha256", other_execution=True)
        self.assert_hold("ANCHOR_EXECUTION", ram.verify, ram.first)

    def test_alias_mode_and_roster_fail_closed(self):
        f = Fixture("sha1")
        doc, files, v = f.append()
        for path in ("README.MD", "data/EXAMPLE.txt", "data/example.txt/x", "new/CON.txt", "new/odd."):
            if path == "data/example.txt/x":
                extra = (path, "100644", "1" * 40, 1)
                rows = tuple(sorted(v.rows + (extra,)))
                self.assert_hold("CENSUS_SHAPE", f.verify, f.first, replace(v, rows=rows))
                continue
            changed = dict(files)
            changed[path] = b"new alias"
            candidate = f.candidate(doc, changed)
            self.assert_hold("CENSUS_SHAPE", f.verify, f.first, candidate)
        self.assert_hold("CENSUS_NONREGULAR", f.verify, f.first, f.candidate(doc, files, modes={f.new: "120000"}))
        self.assert_hold("NOTICE_SOURCE", f.verify, f.first, f.candidate(doc, files, modes={f.new: "100755"}))

    def test_historical_and_stale_generation(self):
        f = Fixture("sha256")
        doc, files, v = f.append()
        changed = copy.deepcopy(doc)
        changed["generation"] = 3
        self.assert_hold("GENERATION_SEQUENCE", f.verify, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["previous"]["blob"] = "f" * 64
        self.assert_hold("PREVIOUS_MANIFEST", f.verify, f.first, f.candidate(changed, files))
        changed = copy.deepcopy(doc)
        changed["retained"]["executionPins"] = []
        self.assert_hold("IMMUTABLE_POLICY", f.verify, f.first, f.candidate(changed, files))
        self.assertEqual(f.verify(f.first, v)["historicalRearm"], False)
        # Reverting manifest and notice after an accepted transition is not legacy fallback.
        revert = snapshot(f.first_files, f.held | {subject.MANIFEST}, f.fmt, (v.head,))
        self.assert_hold("GENERATION_SEQUENCE", f.verify, f.first, v, revert)

    def test_caps_and_closed_external_inputs(self):
        f = Fixture("sha1")
        self.assert_hold("MANIFEST_CAP", subject.decode, b"")
        self.assert_hold("MANIFEST_CAP", subject.decode, b"x" * (subject.MAX_MANIFEST + 1))
        self.assert_hold("CHAIN_CAP", f.verify)
        self.assert_hold("CHAIN_CAP", f.verify, *((f.first,) * (subject.MAX_COMMITS + 1)))
        wrong = replace(f.anchor, object_format="sha256")
        self.assert_hold("ANCHOR_NATIVE", subject.check_shadow, wrong, f.base, (f.first,))
        self.assert_hold("GENESIS_BASE", subject.check_shadow, replace(f.anchor, head="1" * 40), f.base, (f.first,))

    def test_aggregate_held_source_cap_and_precanonical_row_shape(self):
        f = Fixture("sha1")
        _, _, v = f.append()
        base_total = sum(len(raw) for _, raw in f.base.held_bodies)
        first_total = sum(len(raw) for _, raw in f.first.held_bodies)
        cap = subject.MAX_CHAIN_SOURCE
        try:
            subject.MAX_CHAIN_SOURCE = base_total + first_total
            self.assertEqual(f.verify(f.first)["generation"], 1)
            self.assert_hold("CHAIN_SOURCE_CAP", f.verify, f.first, v)
            subject.MAX_CHAIN_SOURCE -= 1
            self.assert_hold("CHAIN_SOURCE_CAP", f.verify, f.first)
        finally:
            subject.MAX_CHAIN_SOURCE = cap
        # Invalid nested row values must be rejected before canonical serialization.
        rows = list(f.first.rows)
        row = rows[0]
        rows[0] = (row[0], row[1], {"nested": ["a" * 2048]}, row[3])
        self.assert_hold("CENSUS_SHAPE", f.verify, replace(f.first, rows=tuple(rows)))

    def test_base_census_and_genesis_no_unrelated_change(self):
        f = Fixture("sha1")
        wrong = dict(f.first_files)
        wrong["data/example.txt"] += b"unrelated"
        v = snapshot(wrong, f.held | {subject.MANIFEST}, f.fmt, (f.base.head,))
        self.assert_hold("GENESIS_TRANSITION", f.verify, v)
        self.assert_hold(
            "ANCHOR_LICENSE",
            subject.check_shadow,
            replace(f.anchor, license_pin=(1, "3" * 64, "4" * 40)),
            f.base,
            (f.first,),
        )


def fs_canonical(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


class FsProjectionFixture:
    def __init__(self, extra=None, policy_change=None):
        self.files = {
            subject.LICENSE: b"Historical grants; unchanged.\n",
            subject.FS_HELPER: b"Exact helper proof source\n",
            subject.FS_VERIFIER: b"Exact verifier proof source\n",
            "README.md": b"historic doc\n",
            "src/file.cpp": b"historic material\n",
            "third_party/locked.cpp": b"historic locked\n",
            "data/other.txt": b"historic other\n",
        }
        self.roles = {
            subject.LICENSE: "GATE_INPUT",
            subject.FS_V1: "GATE_INPUT",
            subject.FS_HELPER: "OTHER_SELECTED",
            subject.FS_VERIFIER: "OTHER_SELECTED",
            "README.md": "DOC_ONLY",
            "src/file.cpp": "MATERIAL",
            "third_party/locked.cpp": "LOCKED_EXCLUDED",
            "data/other.txt": "OTHER_SELECTED",
        }
        self.files.update(extra or {})
        self.roles.update({p: "OTHER_SELECTED" for p in (extra or {})})
        policy = {
            "schema": "flitz-fs-clang-public-push-route-policy/1",
            "rows": [[p, "100644", role] for p, role in sorted(self.roles.items())],
            "transition": {
                "before_shape_sha256": "1" * 64,
                "current_shape_sha256": hashlib.sha256(
                    fs_canonical([[p, "100644", "blob"] for p in sorted(self.roles)])
                ).hexdigest(),
                "added": [subject.FS_HELPER],
                "removed": [],
                "mode_changes": [],
            },
        }
        if policy_change is not None:
            policy_change(policy)
        self.files[subject.FS_V1] = json.dumps(policy, indent=2, ensure_ascii=True).encode("ascii")
        self.base = snapshot(self.files, set(subject.FS_FIXED_BODIES), "sha1")
        records = []
        counts = {}
        dirs = {""}
        unique = {}
        for p, mode, native, size in self.base.rows:
            tags = ["rights_notice"] if p == subject.LICENSE else ["other_tracked"]
            if p.endswith(".cpp"):
                tags = ["native_source"] + (["vendored"] if p.startswith("third_party/") else [])
            elif p.startswith("tools/"):
                tags = {
                    ".ps1": ["script_source", "tooling"],
                    ".py": ["python_source", "tooling"],
                    ".json": ["tooling"],
                }.get("." + p.rsplit(".", 1)[-1], ["tooling"])
            for tag in tags:
                counts[tag] = counts.get(tag, 0) + 1
            dirs.update("/".join(p.split("/")[:i]) for i in range(1, len(p.split("/"))))
            unique[native] = size
            records.append(
                {
                    "path": p,
                    "mode": mode,
                    "native": native,
                    "classes": tags,
                    "bytes": size,
                    "sha256": hashlib.sha256(self.files[p]).hexdigest(),
                }
            )
        self.census = {
            "schema": "flitz-native-source-census/1",
            "repository": subject.FS_REPO,
            "format": "sha1",
            "head": self.base.head,
            "ref": "refs/heads/main",
            "tree": self.base.tree,
            "treeObjects": len(dirs),
            "trackedLeaves": len(records),
            "uniqueBlobs": len(unique),
            "uniqueBytes": sum(unique.values()),
            "roleBytes": sum(row["bytes"] for row in records),
            "classCounts": counts,
            "rows": records,
            "analyzerCoverage": "UNASSESSED",
            "rawTransport": "NO",
        }
        self.relation = {
            "schema": "flitz-native-current-held-snapshot/1",
            "state": "HELD_SNAPSHOT_RELATION",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "head": self.base.head,
            "tree": self.base.tree,
            "run": "123",
            "attempt": 1,
            "receiptSHA256": "2" * 64,
            "censusSHA256": None,
            "privateLeaves": 37,
            "privateBytes": 1234,
            "sourceLeaves": 10,
            "sourceBytes": 567,
            "declaredDistinctObjects": 54,
            "physicalAuthority": "EXTERNAL_PRECONDITION",
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
        }
        self.history = {
            "schema": "flitz-fs-v1-historical-source-anchor/1",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "head": "3" * 40,
            "tree": "4" * 40,
            "v1PolicySHA256": "5" * 64,
            "recordSHA256": "6" * 64,
        }

    def inputs(self):
        census = dict(self.census)
        census["censusSHA256"] = hashlib.sha256(fs_canonical(census)).hexdigest()
        relation = dict(self.relation)
        relation["censusSHA256"] = census["censusSHA256"]
        raw = fs_canonical(census)
        held_raw = fs_canonical(relation)
        history_raw = fs_canonical(self.history)
        names = ("DOC_ONLY", "GATE_INPUT", "LOCKED_EXCLUDED", "MATERIAL", "OTHER_SELECTED")
        approval = subject.FsShadowApproval(
            subject.FS_REPO,
            "sha1",
            self.base.head,
            self.base.tree,
            "123",
            1,
            hashlib.sha256(held_raw).hexdigest(),
            census["censusSHA256"],
            hashlib.sha256(raw).hexdigest(),
            "2" * 64,
            hashlib.sha256(history_raw).hexdigest(),
            "6" * 64,
            tuple((p, *pins(b, "sha1")) for p, b in self.base.held_bodies),
            tuple(sum(role == name for role in self.roles.values()) for name in names),
        )
        return approval, held_raw, raw, self.base.commit, history_raw, self.base.held_bodies


class FsSameJobProjectionTests(unittest.TestCase):
    def assert_hold(self, reason, inputs):
        with self.assertRaisesRegex(subject.Hold, "^" + reason + "$"):
            subject.project_fs_v1_shadow(*inputs)

    def test_exact_v1_and_synthetic_generation_without_actual_genesis(self):
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        result = subject.project_fs_v1_shadow(a, *raw)
        self.assertEqual(result["head"], f.base.head)
        self.assertEqual(result["tree"], f.base.tree)
        self.assertEqual(result["trackedLeaves"], 8)
        self.assertEqual(result["treeObjects"], 6)
        self.assertEqual(
            result["v1Counts"],
            {"DOC_ONLY": 1, "GATE_INPUT": 2, "LOCKED": 1, "MATERIAL": 1, "OTHER_SELECTED": 3},
        )
        self.assertEqual(result["actualManifest"], "V2_MANIFEST_ABSENT")
        self.assertEqual(result["actualV2Authority"], "HOLD")
        self.assertEqual(result["syntheticGeneration"], 2)
        self.assertEqual(result["syntheticLastDiff"], 3)
        self.assertEqual(result["syntheticMissingManifest"], "CONTROL_ROSTER")
        self.assertEqual(result["physicalAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assertEqual((result["coverage"], result["rights"]), ("UNASSESSED", "UNASSESSED"))
        for flag in (
            "scannerExecution",
            "invocationAuthorized",
            "uploadAuthorized",
            "newSkipAuthorized",
            "historicalRearm",
        ):
            self.assertIs(result[flag], False)
        roots = (f.base.tree, result["syntheticGenesisTree"], result["syntheticAppendTree"])
        self.assertEqual(len(set(roots)), 3)
        # Independently express the proposed full manifest and expected native
        # trees, rather than accepting two merely different synthetic IDs.
        retained = [
            [p, "100644", "LOCKED" if role == "LOCKED_EXCLUDED" else role]
            for p, role in sorted(f.roles.items())
            if role != "OTHER_SELECTED"
        ]
        doc = {
            "schema": "flitz-source-policy/2",
            "repository": subject.FS_REPO,
            "objectFormat": "sha1",
            "generation": 1,
            "previous": None,
            "genesis": {
                "commit": f.base.head,
                "tree": f.base.tree,
                "v1PolicySHA256": hashlib.sha256(f.files[subject.FS_V1]).hexdigest(),
                "historicalSHA256": a.historical_sha256,
                "verifierSHA256": hashlib.sha256(f.files[subject.FS_VERIFIER]).hexdigest(),
                "licensePin": pins(f.files[subject.LICENSE], "sha1"),
            },
            "retained": {
                "special": retained,
                "executionPins": [[subject.FS_HELPER, *pins(f.files[subject.FS_HELPER], "sha1")]],
            },
            "enrollment": {
                "authority": "SHADOW_ONLY",
                "default": "OTHER_SELECTED",
                "unknown": "HOLD_OR_FULL",
                "materialChange": False,
                "executionChange": False,
                "historicalRearm": False,
            },
            "notices": [],
            "lastTransition": {
                "kind": "GENESIS_SHADOW",
                "added": [subject.MANIFEST],
                "changed": [],
                "removed": [],
                "noticeIndex": None,
            },
        }
        files = f.files | {subject.MANIFEST: fs_canonical(doc)}
        first_tree = tree({p: ("100644", oid(b, "sha1"), len(b)) for p, b in files.items()}, "sha1")
        self.assertEqual(first_tree, result["syntheticGenesisTree"])
        first_commit_raw = (
            f"tree {first_tree}\nparent {f.base.head}\n"
            "author Flitz Shadow <shadow@example.invalid> 0 +0000\n"
            "committer Flitz Shadow <shadow@example.invalid> 0 +0000\n\n"
            "Pure synthetic projection only\n"
        ).encode("ascii")
        manifest1 = files[subject.MANIFEST]
        appended_notice = notice([subject.FS_PROBE])
        files[subject.LICENSE] += appended_notice
        files[subject.FS_PROBE] = b"FLITZ M2 PROJECTION ONLY\n"
        doc.update(
            generation=2,
            previous={
                "generation": 1,
                "blob": oid(manifest1, "sha1"),
                "sha256": hashlib.sha256(manifest1).hexdigest(),
                "commit": oid(first_commit_raw, "sha1", "commit"),
                "tree": first_tree,
            },
            notices=[
                {
                    "kind": "ORIGINAL_ONLY_CONDITIONAL",
                    "paths": [subject.FS_PROBE],
                    "noticePin": pins(appended_notice, "sha1"),
                    "sourcePins": [[subject.FS_PROBE, *pins(files[subject.FS_PROBE], "sha1")]],
                }
            ],
            lastTransition={
                "kind": "APPEND_ORIGINAL_OTHER",
                "added": [subject.FS_PROBE],
                "changed": [],
                "removed": [],
                "noticeIndex": 0,
            },
        )
        files[subject.MANIFEST] = fs_canonical(doc)
        second_tree = tree({p: ("100644", oid(b, "sha1"), len(b)) for p, b in files.items()}, "sha1")
        self.assertEqual(second_tree, result["syntheticAppendTree"])
        self.assertEqual(result, subject.project_fs_v1_shadow(a, *raw))
        self.assertNotIn("Historical grants", str(result))
        self.assertNotIn(subject.FS_HELPER, str(result))

    def test_foreign_context_and_prior_observer_are_not_authority(self):
        f = FsProjectionFixture()
        values = f.inputs()
        for change in (
            {"repository": "strmt7/FlitzZip"},
            {"object_format": "sha256"},
            {"attempt": True},
            {"run": "0123"},
            {"head": "0" * 64},
        ):
            with self.subTest(change=change):
                self.assert_hold("FS_CONTEXT", (replace(values[0], **change), *values[1:]))
        self.assert_hold("FS_RELATION_BINDING", (replace(values[0], observer_sha256="7" * 64), *values[1:]))
        for key, value in (
            ("run", "124"),
            ("attempt", True),
            ("physicalAuthority", "ACTUAL"),
            ("scannerExecution", True),
        ):
            q = FsProjectionFixture()
            q.relation[key] = value
            self.assert_hold("FS_RELATION_BINDING", q.inputs())

    def test_stale_census_body_commit_and_historical_binding(self):
        f = FsProjectionFixture()
        a, relation, census, commit, history, fixed = f.inputs()
        self.assert_hold("FS_RELATION_BINDING", (a, relation + b" ", census, commit, history, fixed))
        self.assert_hold("FS_CENSUS_BINDING", (a, relation, census + b" ", commit, history, fixed))
        self.assert_hold("COMMIT_BODY", (a, relation, census, commit + b" ", history, fixed))
        self.assert_hold("FS_HISTORY_BINDING", (a, relation, census, commit, history + b" ", fixed))
        self.assert_hold(
            "FS_HISTORY_BINDING",
            (replace(a, historical_proof_sha256="7" * 64), relation, census, commit, history, fixed),
        )

    def test_closed_native_rows_and_census_arithmetic(self):
        for key, value, reason in (
            ("mode", "120000", "FS_CENSUS_ROW"),
            ("bytes", True, "FS_CENSUS_ROW"),
            ("path", {"bad": ["nested"]}, "FS_CENSUS_ROW"),
            ("classes", ["outside"], "FS_CENSUS_CLASS"),
            ("native", "f" * 40, "FS_CENSUS_TREE"),
        ):
            f = FsProjectionFixture()
            f.census["rows"][0][key] = value
            self.assert_hold(reason, f.inputs())
        for key in ("treeObjects", "trackedLeaves", "uniqueBlobs", "uniqueBytes", "roleBytes"):
            f = FsProjectionFixture()
            f.census[key] += 1
            self.assert_hold("FS_CENSUS_SUMMARY", f.inputs())
        f = FsProjectionFixture()
        f.census["rows"].reverse()
        self.assert_hold("FS_CENSUS_ORDER", f.inputs())

    def test_fixed_source_body_native_strong_and_roster(self):
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        fixed = raw[-1]
        helper_at = next(i for i, row in enumerate(fixed) if row[0] == subject.FS_HELPER)
        broken = list(fixed)
        broken[helper_at] = (subject.FS_HELPER, b"tampered proof\n")
        self.assert_hold("FS_FIXED_BINDING", (a, *raw[:-1], tuple(broken)))
        self.assert_hold("FS_FIXED_ROSTER", (a, *raw[:-1], fixed[:-1]))
        self.assert_hold("FS_FIXED_ROSTER", (a, *raw[:-1], tuple(reversed(fixed))))
        self.assert_hold("FS_FIXED_ALIAS", FsProjectionFixture({"dup.txt": f.files[subject.FS_HELPER]}).inputs())

    def test_v1_roster_roles_and_exact_shape(self):
        def wrong_role(doc):
            for row in doc["rows"]:
                if row[0] == subject.FS_HELPER:
                    row[2] = "MATERIAL"

        def wrong_path(doc):
            doc["rows"][0][0] = "wrong.md"

        def wrong_shape(doc):
            doc["transition"]["current_shape_sha256"] = "0" * 64

        def wrong_removed(doc):
            doc["transition"]["removed"] = ["README.md"]

        for change, reason in (
            (wrong_role, "FS_V1_COUNTS"),
            (wrong_path, "FS_V1_ROW"),
            (wrong_shape, "FS_V1_TRANSITION"),
            (wrong_removed, "FS_V1_TRANSITION"),
        ):
            self.assert_hold(reason, FsProjectionFixture(policy_change=change).inputs())
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        self.assert_hold("FS_V1_COUNTS", (replace(a, expected_counts=(0, 2, 1, 1, 4)), *raw))

    def test_actual_manifest_and_reserved_synthetic_probe_are_not_overwritten(self):
        self.assert_hold("FS_ACTUAL_MANIFEST_PRESENT", FsProjectionFixture({subject.MANIFEST: b"present"}).inputs())
        self.assert_hold("FS_PROBE_PRESENT", FsProjectionFixture({subject.FS_PROBE: b"already exists"}).inputs())

    def test_closed_resource_limits_and_approval_types(self):
        f = FsProjectionFixture()
        a, *raw = f.inputs()
        self.assert_hold("FS_EXPECTED_COUNTS", (replace(a, expected_counts=(True, 2, 1, 1, 3)), *raw))
        self.assert_hold("FS_APPROVAL_PIN", (replace(a, relation_sha256="x"), *raw))
        f.relation["privateBytes"] = subject.MAX_SOURCE + 1
        self.assert_hold("FS_RELATION_CAP", f.inputs())
        f = FsProjectionFixture()
        a, relation, census, commit, history, fixed = f.inputs()
        self.assert_hold("FS_CENSUS_JSON", (a, relation, b"x" * (subject.FS_CENSUS_CAP + 1), commit, history, fixed))
        cap = subject.FS_FIXED_CAP
        try:
            subject.FS_FIXED_CAP = sum(len(b) for _, b in fixed)
            self.assertEqual(
                subject.project_fs_v1_shadow(a, relation, census, commit, history, fixed)["syntheticGeneration"], 2
            )
            subject.FS_FIXED_CAP -= 1
            self.assert_hold("FS_FIXED_CAP", (a, relation, census, commit, history, fixed))
        finally:
            subject.FS_FIXED_CAP = cap


if __name__ == "__main__":
    unittest.main()
