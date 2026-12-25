"""Pure authored Flitz coverage receipt controls. No Git/tool/scanner execution."""

import hashlib
import json
import sys
import types
import unittest
from pathlib import Path

SOURCE = None
m = None
FMT = {
    "sha1": ("strmt7/FlitzZip", "7fdb1da604c7984ff2f63fb0d1466a9262b8a7d0", "b18cc9659890df24fcde91ca8b80a6596c68935e"),
    "sha256": (
        "strmt7/FlitzRAM",
        "22b8e5f416bda207c4351fdf8c2ef46cfe6a8c31ab233706f17e956d74ab6690",
        "f5cafc734ef1a4f00121f4d98362474c2a295a2adae095a496b11da9673dbf41",
    ),
}
DATA = {
    "src/main.cpp": b"int value=7;\n",
    "src/twin.hpp": b"int value=7;\n",
    ".github/workflows/ci.yml": b"name: fixture\n",
    "foo.bar": b"x",
    "foo/a": b"y",
    "tools/requirements/dev.txt": b"example==1\n",
    "third_party/p.c": b"int vendor;\n",
    "link": b"src/main.cpp",
}


def digest(fmt, kind, b):
    # Independent authored fixture oracle, structural Git math only.
    h = hashlib.new(fmt, usedforsecurity=False)
    h.update(kind.encode() + b" " + str(len(b)).encode() + b"\0" + b)
    return h.hexdigest()


def fixture(fmt):
    repo, root_golden, head_golden = FMT[fmt]
    blobs = {}
    entries = {}
    dirs = {""}
    for path, b in DATA.items():
        h = digest(fmt, "blob", b)
        blobs[h] = b
        entries[path] = ("120000" if path == "link" else "100644", "blob", h)
        ps = path.split("/")
        for i in range(1, len(ps)):
            dirs.add("/".join(ps[:i]))
    entries["sub"] = ("160000", "commit", "1" * (40 if fmt == "sha1" else 64))
    root = None
    for d in sorted(dirs, key=lambda x: (-len(x), x)):
        children = []
        for n, (mode, kind, h) in entries.items():
            parent, _, leaf = n.rpartition("/")
            if parent == d:
                children.append((leaf, mode, kind, h))
        raw = b"".join(
            (("40000" if mode == "040000" else mode) + " " + leaf).encode() + b"\0" + bytes.fromhex(h)
            for leaf, mode, kind, h in sorted(children, key=lambda x: x[0] + ("/" if x[2] == "tree" else ""))
        )
        h = digest(fmt, "tree", raw)
        if d:
            entries[d] = ("040000", "tree", h)
        else:
            root = h
    assert root == root_golden
    raw_commit = (
        "tree " + root + "\nauthor Fixture <fixture@example.invalid> 0 +0000\n"
        "committer Fixture <fixture@example.invalid> 0 +0000\n\nfixture\n"
    ).encode()
    head = digest(fmt, "commit", raw_commit)
    assert head == head_golden
    listing = (
        b"\0".join((mode + " " + kind + " " + h + "\t" + n).encode() for n, (mode, kind, h) in sorted(entries.items()))
        + b"\0"
    )
    event = {
        "repository": repo,
        "public": True,
        "ref": "refs/heads/main",
        "head": head,
        "workflowSha": head,
        "event": "push",
        "attempt": 1,
        "expectedHead": None,
        "forced": False,
        "deleted": False,
    }
    reads = []

    def reader(h):
        reads.append(h)
        b = blobs[h]
        return len(b), iter([b]) if b else iter([])

    return event, raw_commit, listing, reader, reads, blobs


class Tests(unittest.TestCase):
    def census(self, fmt="sha1"):
        e, c, ls_tree_listing, r, reads, b = fixture(fmt)
        return m.census(e, c, ls_tree_listing, r), reads, b

    def contract(self):
        return m.profile_contract("portable/selected-v1", "native-test", "2.23.0", "a" * 64, ["b" * 64, "c" * 64])

    def observation(self, c, k):
        return {
            "repository": c["repository"],
            "head": c["head"],
            "tree": c["tree"],
            "censusSHA256": c["censusSHA256"],
            "scope": k["scope"],
            "tool": k["tool"],
            "version": k["version"],
            "policySHA256": k["policySHA256"],
            "knownPassed": True,
            "reports": [
                {
                    "occurrence": h,
                    "state": "OBSERVED_REPORT",
                    "retired": True,
                    "natural": True,
                    "findings": 0,
                    "diagnostics": 0,
                    "semantic": "ASSESSED_EXACT_SCOPE",
                }
                for h in k["expected"]
            ],
        }

    def test_native_formats_complete_golden(self):
        for fmt in FMT:
            result, reads, blobs = self.census(fmt)
            self.assertEqual(result["head"], FMT[fmt][2])
            self.assertEqual(result["tree"], FMT[fmt][1])
            self.assertEqual(result["treeObjects"], 8)
            self.assertEqual(result["trackedLeaves"], 9)
            self.assertEqual(result["uniqueBlobs"], 7)
            self.assertEqual(len(reads), 7)
            self.assertEqual(set(reads), set(blobs))
            self.assertEqual(result["roleBytes"] - result["uniqueBytes"], len(DATA["src/main.cpp"]))
            paths = {x["path"]: x for x in result["rows"]}
            self.assertEqual(paths["src/main.cpp"]["native"], paths["src/twin.hpp"]["native"])
            self.assertEqual(paths["link"]["classes"], ["special_tracked_unassessed"])
            self.assertEqual(paths["sub"]["externalCommit"], "UNASSESSED_NO_FETCH")
            self.assertEqual(result["analyzerCoverage"], "UNASSESSED")

    def test_current_same_head_event_census_stable(self):
        e, c, ls_tree_listing, r, _, _ = fixture("sha1")
        a = m.census(e, c, ls_tree_listing, r)
        self.assertEqual(
            a, m.census(e | {"event": "workflow_dispatch", "expectedHead": e["head"]}, c, ls_tree_listing, r)
        )
        self.assertEqual(a, m.census(e | {"event": "schedule"}, c, ls_tree_listing, r))

    def test_verified_local_restore_is_not_provider_event(self):
        for fmt in FMT:
            e, c, ls_tree_listing, r, _, _ = fixture(fmt)
            proof = {
                "repository": e["repository"],
                "format": fmt,
                "head": e["head"],
                "ref": "refs/heads/main",
                "origin": "VERIFIED_LOCAL_RESTORE",
                "backupReceiptSHA256": "9" * 64,
            }
            self.assertEqual(
                m.verified_restore_census(proof, c, ls_tree_listing, r), m.census(e, c, ls_tree_listing, r)
            )
            for patch in (
                {"attempt": 1},
                {"event": "push"},
                {"origin": "HOSTED"},
                {"backupReceiptSHA256": "bad"},
                {"head": "0" * len(e["head"])},
                {"format": "sha256" if fmt == "sha1" else "sha1"},
                {"ref": "refs/heads/other"},
            ):
                with self.assertRaises(ValueError):
                    m.verified_restore_census(proof | patch, c, ls_tree_listing, r)
            with self.assertRaises(ValueError):
                m.census(proof, c, ls_tree_listing, r)

    def test_public_aggregate_does_not_export_paths(self):
        a, _, _ = self.census()
        b = m.public_census(a)
        s = json.dumps(b)
        for n in DATA:
            self.assertNotIn(n, s)
        self.assertNotIn("rows", b)
        self.assertEqual(b["rawTransport"], "NO")
        self.assertEqual(b["analyzerCoverage"], "UNASSESSED")
        with self.assertRaises(ValueError):
            m.public_census(a | {"trackedLeaves": 0})

    def test_invalid_event_ref_public_attempt(self):
        e, c, ls_tree_listing, r, _, _ = fixture("sha1")
        for patch in (
            {"repository": "strmt7/Other"},
            {"public": False},
            {"ref": "refs/heads/feature"},
            {"attempt": True},
            {"attempt": 2},
            {"forced": True},
            {"deleted": True},
            {"workflowSha": "a" * 40},
            {"head": "0" * 40, "workflowSha": "0" * 40},
            {"event": "pull_request"},
            {"event": "workflow_dispatch"},
            {"expectedHead": e["head"]},
        ):
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                m.census(e | patch, c, ls_tree_listing, r)

    def test_git_native_material_mismatches_refuse(self):
        e, c, ls_tree_listing, r, _, _ = fixture("sha1")
        for x in (
            ls_tree_listing[:-1],
            ls_tree_listing.replace(b"src/main.cpp", b"src/main2.cpp"),
            ls_tree_listing.replace(b"src/twin.hpp", b"src/main.cpp"),
            ls_tree_listing.replace(b"foo/a", b"foo/CON.txt"),
            ls_tree_listing.replace(b"foo/a", b"foo/.git/x"),
            ls_tree_listing.replace(b"foo/a", b"foo/a "),
            ls_tree_listing.replace(b"foo/a", b"foo/NaMe"),
            ls_tree_listing.replace(b"160000 commit", b"100644 commit"),
            ls_tree_listing.replace(b"src/twin.hpp", b"SRC/twin.hpp"),
        ):
            with self.subTest(blob=x[-24:]), self.assertRaises((ValueError, UnicodeError)):
                m.census(e, c, x, r)
        with self.assertRaises(ValueError):
            m.census(e, c + b"x", ls_tree_listing, r)
        parts = ls_tree_listing[:-1].split(b"\0")
        missing = b"\0".join(x for x in parts if not x.endswith(b"\tsrc")) + b"\0"
        with self.assertRaises(ValueError):
            m.census(e, c, missing, r)

    def test_blob_reader_payload_extent_and_native_refuse(self):
        e, c, ls_tree_listing, r, _, blobs = fixture("sha256")

        def wrong(h):
            b = blobs[h]
            return len(b), iter([b[:-1] + bytes([b[-1] ^ 1])])

        def short(h):
            b = blobs[h]
            return len(b) + 1, iter([b])

        def extra(h):
            b = blobs[h]
            return len(b), iter([b, b"x"])

        for f in (wrong, short, extra):
            with self.subTest(f=f.__name__), self.assertRaises(ValueError):
                m.census(e, c, ls_tree_listing, f)

    def test_path_taxonomy_overlap(self):
        a, _, _ = self.census()
        rows = {x["path"]: set(x["classes"]) for x in a["rows"]}
        self.assertEqual(rows[".github/workflows/ci.yml"], {"workflow"})
        self.assertEqual(rows["tools/requirements/dev.txt"], {"dependency_input", "tooling"})
        self.assertEqual(rows["third_party/p.c"], {"vendored", "native_source"})
        self.assertEqual(
            set(m.classes("tools/research/codec.cpp", b"100644")), {"native_source", "tooling", "test_research"}
        )
        self.assertEqual(set(m.classes("CMakeLists.txt", b"100644")), {"build_configuration"})
        self.assertEqual(set(m.classes("tools/cocoindex-code-lock.json", b"100644")), {"tooling", "dependency_input"})

    def test_absent_stale_unenrolled_not_clean(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        for got, state in (
            (m.coverage(c, None), "UNASSESSED_NOT_ENROLLED"),
            (m.coverage(c, k), "ABSENT_CURRENT_RECEIPT"),
            (m.coverage(c, k, obs | {"head": "d" * 40}), "STALE_OR_FOREIGN_RECEIPT"),
            (m.coverage(c, k, obs | {"policySHA256": "d" * 64}), "STALE_OR_FOREIGN_RECEIPT"),
        ):
            self.assertEqual(got["state"], state)
            self.assertIsNone(got["findings"])
            self.assertFalse(got["uploadAuthorized"])

    def test_known_partial_and_unknown_retirement(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        variants = [
            obs | {"knownPassed": False},
            obs | {"reports": obs["reports"][:1]},
            obs | {"reports": [obs["reports"][0] | {"retired": False}, obs["reports"][1]]},
            obs
            | {
                "reports": [
                    obs["reports"][0]
                    | {"state": "HOLD", "findings": None, "diagnostics": None, "retired": False, "natural": False},
                    obs["reports"][1],
                ]
            },
        ]
        for v in variants:
            got = m.coverage(c, k, v)
            self.assertEqual(got["state"], "HOLD_CURRENT_INCOMPLETE")
            self.assertFalse(got["reportsComplete"])
            self.assertIsNone(got["findings"])
            self.assertEqual(got["semanticCoverage"], "UNASSESSED")

    def test_complete_zero_nonzero_and_limited(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        zero = m.coverage(c, k, obs)
        self.assertEqual(zero["state"], "OBSERVED_COMPLETE_ZERO_FINDINGS_EXACT_SCOPE")
        self.assertEqual(zero["repositoryCoverage"], "UNASSESSED")
        self.assertFalse(zero["uploadAuthorized"])
        two = obs | {"reports": [obs["reports"][0] | {"findings": 2}, obs["reports"][1]]}
        got = m.coverage(c, k, two)
        self.assertEqual(got["state"], "OBSERVED_COMPLETE_WITH_FINDINGS")
        self.assertEqual(got["findings"], 2)
        limited = two | {
            "reports": [two["reports"][0] | {"diagnostics": 1, "semantic": "UNASSESSED_SYSTEM"}, two["reports"][1]]
        }
        got = m.coverage(c, k, limited)
        self.assertEqual(got["state"], "OBSERVED_REPORTS_WITH_LIMITATIONS")
        self.assertEqual(got["findings"], 2)
        self.assertTrue(got["reportsComplete"])
        self.assertEqual(got["semanticCoverage"], "UNASSESSED")

    def test_empty_duplicate_foreign_roster_refuse(self):
        c, _, _ = self.census()
        k = self.contract()
        obs = self.observation(c, k)
        for keys in ([], ["b" * 64, "b" * 64], ["x"]):
            with self.assertRaises(ValueError):
                m.profile_contract("scope", "tool", "1", "a" * 64, keys)
        for rows in (
            [obs["reports"][0], obs["reports"][0]],
            [obs["reports"][0] | {"occurrence": "e" * 64}],
            [obs["reports"][0] | {"findings": -1}],
        ):
            with self.assertRaises(ValueError):
                m.coverage(c, k, obs | {"reports": rows})


if __name__ == "__main__":
    assert (
        len(sys.argv) == 2
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
    )
    SOURCE = Path(sys.argv[1])
    assert SOURCE.resolve(strict=True) == SOURCE and SOURCE.name == "flitz_security_coverage.py"
    want = (17471, "e5b42e9d781ad35b0fba3fa9285121875d368350692b5ec56867b19cefc4e668")
    assert SOURCE.stat().st_size == want[0]
    raw = SOURCE.read_bytes()
    assert (len(raw), hashlib.sha256(raw).hexdigest()) == want
    m = types.ModuleType("exact_flitz_coverage_source")
    m.__file__ = str(SOURCE)
    exec(compile(raw, str(SOURCE), "exec", dont_inherit=True, optimize=0), m.__dict__)
    assert SOURCE.resolve(strict=True) == SOURCE and SOURCE.stat().st_size == want[0] and SOURCE.read_bytes() == raw
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Tests))
    if not result.wasSuccessful() or result.testsRun != 12:
        raise SystemExit(78)
    print(
        "FLITZ_SECURITY_COVERAGE_PURE_R2 cases=12 native_sha1=YES native_sha256=YES "
        "current_source=NO scanner=NO upload=NO"
    )
