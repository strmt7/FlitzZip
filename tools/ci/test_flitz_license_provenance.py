"""Synthetic controls for the bounded source-provenance relation.

No provider, Git process, filesystem, current title or release authority.
"""

import copy
import hashlib
import unittest
from dataclasses import replace
from unittest.mock import patch

import flitz_license_provenance as subject


def native(fmt, raw):
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return hashlib.new(fmt, framed, usedforsecurity=False).hexdigest()


def pin(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


def make(repo="strmt7/FlitzZip", kind="SYNTHETIC", event="push", *, mixed=False):
    fmt = subject.FORMATS[repo]
    width = 40 if fmt == "sha1" else 64
    head = "1" * width
    tree = "2" * width
    run = "123"
    roster = subject.MIXED_ROLES[repo] if mixed else subject.ROLES[repo]
    held = tuple(subject.SourceBody(p, ("private fixture " + p + "\n").encode("ascii")) for p in sorted(roster))
    rows = [
        {
            "path": b.path,
            "mode": "100644",
            "native": native(fmt, b.raw),
            "classes": ["SOURCE"],
            "bytes": len(b.raw),
            "sha256": pin(b.raw)[1],
        }
        for b in held
    ]
    total = sum(len(b.raw) for b in held)
    census = {
        "schema": subject.CENSUS,
        "repository": repo,
        "format": fmt,
        "head": head,
        "ref": "refs/heads/main",
        "tree": tree,
        "treeObjects": 3,
        "trackedLeaves": len(rows),
        "uniqueBlobs": len(rows),
        "uniqueBytes": total,
        "roleBytes": total,
        "classCounts": {"SOURCE": len(rows)},
        "rows": rows,
        "analyzerCoverage": "UNASSESSED",
        "rawTransport": "NO",
    }
    census["censusSHA256"] = pin(subject.canonical(census))[1]
    ev = {
        "schema": "flitz-native-route-event/1",
        "repository": repo,
        "format": fmt,
        "head": head,
        "workflowSHA": head,
        "ref": "refs/heads/main",
        "event": event,
        "run": run,
        "attempt": 1,
        "public": True,
        "forced": False,
        "deleted": False,
        "created": False if event == "push" else None,
        "before": "3" * width if event == "push" else None,
        "after": head if event == "push" else None,
        "expectedHead": head if event == "workflow_dispatch" else None,
    }
    relation = {
        "schema": subject.RELATION,
        "state": "CURRENT_RECEIPT_RELATION",
        "event": ev,
        "repository": repo,
        "objectFormat": fmt,
        "head": head,
        "tree": tree,
        "run": run,
        "attempt": 1,
        "receiptSHA256": "a" * 64,
        "censusSHA256": census["censusSHA256"],
        "leaves": len(rows),
        "nodes": 3,
        "uniqueBlobs": len(rows),
        "uniqueBytes": total,
        "children": 11,
        "sourceRoles": 5,
        "sourceAuthority": "EXTERNAL_PRECONDITION",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }
    roles = [
        {k: row[k] for k in ("path", "mode", "native", "bytes", "sha256")}
        | {"role": roster[row["path"]], "review": "SOURCE_ONLY_UNASSESSED"}
        for row in rows
    ]
    profile = {
        "schema": subject.SCHEMA,
        "profile": subject.MIXED_PROFILE if mixed else subject.PROFILE,
        "repository": repo,
        "format": fmt,
        "head": head,
        "tree": tree,
        "roles": roles,
        "authority": dict.fromkeys(
            ("ownerTitle", "feeClearance", "commercialization", "sourceDistribution", "binaryDistribution"),
            "UNASSESSED",
        ),
    }
    p, r, c = map(subject.canonical, (profile, relation, census))
    approved = subject.SourceApproval(kind, repo, fmt, head, tree, event, run, 1, pin(p), pin(r), pin(c))
    return approved, profile, relation, census, held


def evaluate(approved, profile, relation, census, held, *, rebind=True):
    p, r, c = map(subject.canonical, (profile, relation, census))
    if rebind:
        approved = replace(approved, profile_pin=pin(p), relation_pin=pin(r), census_pin=pin(c))
    return subject.evaluate(p, approved, r, c, held)


def rejoin(census, relation):
    census.pop("censusSHA256")
    census["censusSHA256"] = pin(subject.canonical(census))[1]
    relation["censusSHA256"] = census["censusSHA256"]


class Provenance(unittest.TestCase):
    def setUp(self):
        # The production legacy pins are fixed known previous root bodies.
        # Independently pin only the authored synthetic legacy fixture here.
        self.production_legacy_pins = dict(subject.LEGACY_ROOT_PINS)
        raw = b"private fixture LICENSE\n"
        fixture = (len(raw), pin(raw)[1], native("sha1", raw))
        patcher = patch.object(
            subject,
            "LEGACY_ROOT_PINS",
            {"strmt7/FlitzZip": fixture, "strmt7/FlitzFS": fixture},
        )
        patcher.start()
        self.addCleanup(patcher.stop)
        self.production_ram_legacy_pins = dict(subject.RAM_LEGACY_PINS)
        raw = b"private fixture LICENSE\n"
        archive = b"private fixture LICENSES/AGPL-3.0.txt\n"
        ram_fixture = {
            "LICENSE": (len(raw), pin(raw)[1], native("sha1", raw)),
            "LICENSES/AGPL-3.0.txt": (len(archive), pin(archive)[1], native("sha1", archive)),
        }
        ram_patcher = patch.object(subject, "RAM_LEGACY_PINS", ram_fixture)
        ram_patcher.start()
        self.addCleanup(ram_patcher.stop)

    def test_unknown_legacy_root_even_with_self_consistent_census_is_refused(self):
        self.assertEqual(
            self.production_legacy_pins,
            {
                "strmt7/FlitzZip": (
                    34495,
                    "30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237",
                    "7d84c29129c775713b228afaeba677cba5becfd1",
                ),
                "strmt7/FlitzFS": (
                    34523,
                    "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
                    "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
                ),
            },
        )
        for repo in ("strmt7/FlitzZip", "strmt7/FlitzFS"):
            a, p, r, c, held = make(repo)
            old = next(value for value in held if value.path == "LICENSE")
            changed = b"x" * len(old.raw)
            held = tuple(replace(value, raw=changed) if value.path == "LICENSE" else value for value in held)
            for doc in (p["roles"], c["rows"]):
                row = next(value for value in doc if value["path"] == "LICENSE")
                row["sha256"] = pin(changed)[1]
                row["native"] = native("sha1", changed)
            rejoin(c, r)
            self.assert_hold(evaluate(a, p, r, c, held), "LEGACY_ROOT_PIN")

    def assert_hold(self, result, why=None):
        self.assertEqual(result["state"], "HOLD")
        if why is not None:
            self.assertEqual(result["reason"], why)
        self.assert_no_authority(result)

    def assert_no_authority(self, result):
        self.assertEqual(result["ownerTitle"], "UNASSESSED")
        self.assertEqual(result["feeClearance"], "UNASSESSED")
        self.assertEqual(result["commercialization"], "UNASSESSED")
        self.assertEqual(result["sourceDistribution"], "HOLD_UNASSESSED")
        self.assertEqual(result["binaryDistribution"], "HOLD_UNASSESSED")
        for key in (
            "archiveAuthorized",
            "invocationAuthorized",
            "uploadAuthorized",
            "productActivation",
            "newSkipAuthorized",
        ):
            self.assertIs(result[key], False)

    def test_exact_three_profiles_both_native_formats(self):
        for repo, count in (("strmt7/FlitzZip", 12), ("strmt7/FlitzFS", 10), ("strmt7/FlitzRAM", 4)):
            with self.subTest(repo=repo):
                a, p, r, c, h = make(repo)
                result = evaluate(a, p, r, c, h)
                self.assertEqual(result["state"], "SOURCE_EVIDENCE_COHERENT")
                self.assertEqual(result["roles"], count)
                self.assertEqual(result["heldBytes"], sum(len(x.raw) for x in h))
                self.assert_no_authority(result)

    def test_external_same_job_is_not_legal_authority(self):
        result = evaluate(*make(kind="SAME_JOB_EXTERNAL", event="workflow_dispatch"))
        self.assertEqual(result["state"], "SOURCE_EVIDENCE_COHERENT")
        self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
        self.assert_no_authority(result)

    def test_missing_extra_duplicate_and_reordered_profile_roles(self):
        for mutation in ("missing", "extra", "duplicate", "order"):
            a, p, r, c, h = make()
            if mutation == "missing":
                p["roles"].pop()
            elif mutation == "extra":
                p["roles"].append(copy.deepcopy(p["roles"][0]))
            elif mutation == "duplicate":
                p["roles"][1] = copy.deepcopy(p["roles"][0])
            else:
                p["roles"][0], p["roles"][1] = p["roles"][1], p["roles"][0]
            self.assert_hold(evaluate(a, p, r, c, h))

    def test_wrong_role_mode_extent_strong_and_native(self):
        for key, value in (
            ("role", "UNKNOWN"),
            ("mode", "120000"),
            ("bytes", 0),
            ("sha256", "9" * 64),
            ("native", "4" * 40),
            ("review", "PASS"),
        ):
            a, p, r, c, h = make()
            p["roles"][0][key] = value
            self.assert_hold(evaluate(a, p, r, c, h))

    def test_changed_held_body_and_bad_roster(self):
        a, p, r, c, h = make()
        self.assert_hold(evaluate(a, p, r, c, h[:-1]), "HELD_ROSTER")
        self.assert_hold(evaluate(a, p, r, c, (h[1], h[0], *h[2:])), "HELD_ROLE")
        x = h[0]
        self.assert_hold(evaluate(a, p, r, c, (replace(x, raw=b"x" * len(x.raw)), *h[1:])), "HELD_STRONG")

    def test_held_native_not_substituted_by_strong_digest(self):
        a, p, r, c, h = make()
        replacement = "3" * 40
        p["roles"][0]["native"] = replacement
        c["rows"][0]["native"] = replacement
        rejoin(c, r)
        self.assert_hold(evaluate(a, p, r, c, h), "HELD_NATIVE")

    def test_stale_external_pins_and_context(self):
        a, p, r, c, h = make()
        changed = copy.deepcopy(p)
        changed["tree"] = "9" * 40
        self.assert_hold(evaluate(a, changed, r, c, h, rebind=False), "DOCUMENT_PIN")
        self.assert_hold(evaluate(a, changed, r, c, h), "PROFILE_CONTEXT")
        for x in (
            replace(a, head="4" * 40),
            replace(a, tree="4" * 40),
            replace(a, run="124"),
            replace(a, attempt=2),
            replace(a, object_format="sha256"),
            replace(a, kind="ACTUAL_PASS"),
        ):
            self.assert_hold(evaluate(x, p, r, c, h))

    def test_caller_asserted_legal_and_fee_authority_never_accepted(self):
        for key in ("ownerTitle", "feeClearance", "commercialization", "sourceDistribution", "binaryDistribution"):
            a, p, r, c, h = make()
            p["authority"][key] = "VERIFIED"
            self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_AUTHORITY")
        a, p, r, c, h = make()
        p["profile"] = "PRODUCT_RELEASE"
        self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_CONTEXT")

    def test_relation_authority_and_event_are_closed(self):
        for key in ("scannerExecution", "invocationAuthorized", "uploadAuthorized", "newSkipAuthorized"):
            a, p, r, c, h = make()
            r[key] = True
            self.assert_hold(evaluate(a, p, r, c, h), "RELATION_AUTHORITY")
        for key, value in (
            ("forced", True),
            ("deleted", True),
            ("public", False),
            ("workflowSHA", "0" * 40),
            ("schema", "not-current"),
            ("before", "0" * 40),
        ):
            a, p, r, c, h = make()
            r["event"][key] = value
            self.assert_hold(evaluate(a, p, r, c, h))

    def test_invalid_census_paths_duplicate_alias_and_mode(self):
        for path in ("../LICENSE", "a\\b", "C:/file", ".git/config", "foo.", "foo ", "CON.txt", "a//b"):
            a, p, r, c, h = make()
            c["rows"][0]["path"] = path
            rejoin(c, r)
            self.assert_hold(evaluate(a, p, r, c, h))
        for duplicate in ("exact", "case"):
            a, p, r, c, h = make()
            c["rows"][1]["path"] = c["rows"][0]["path"] if duplicate == "exact" else c["rows"][0]["path"].upper()
            rejoin(c, r)
            self.assert_hold(evaluate(a, p, r, c, h))
        a, p, r, c, h = make()
        c["rows"][0]["mode"] = "040000"
        rejoin(c, r)
        self.assert_hold(evaluate(a, p, r, c, h))

    def test_canonical_json_duplicate_float_and_depth(self):
        a, p, r, c, h = make()
        c_raw, r_raw = map(subject.canonical, (c, r))
        for raw in (
            b'{"schema":"x","schema":"y"}\n',
            b'{"a":1.5}\n',
            b'{"a":NaN}\n',
            b'{"x":184467440737095516160}\n',
            b"[" * 11 + b"0" + b"]" * 11 + b"\n",
            b'{"a": 1}\n',
        ):
            self.assert_hold(subject.evaluate(raw, replace(a, profile_pin=pin(raw)), r_raw, c_raw, h))

    def test_document_held_and_aggregate_caps(self):
        a, p, r, c, h = make()
        with patch.object(subject, "MAX_HELD", sum(len(x.raw) for x in h) - 1):
            self.assert_hold(evaluate(a, p, r, c, h), "HELD_EXTENT")
        with patch.object(subject, "MAX_BODY", 1):
            self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_PIN")
        p_raw, r_raw, c_raw = map(subject.canonical, (p, r, c))
        self.assert_hold(
            subject.evaluate(p_raw, replace(a, profile_pin=(subject.MAX_DOCUMENT + 1, "a" * 64)), r_raw, c_raw, h),
            "DOCUMENT_PIN",
        )

    def test_census_aggregate_and_relation_digest(self):
        a, p, r, c, h = make()
        c["roleBytes"] += 1
        rejoin(c, r)
        self.assert_hold(evaluate(a, p, r, c, h), "CENSUS_AGGREGATE")
        a, p, r, c, h = make()
        r["censusSHA256"] = "b" * 64
        self.assert_hold(evaluate(a, p, r, c, h), "CENSUS_DIGEST")

    def test_immutable_historical_role_not_reclassified(self):
        a, p, r, c, h = make("strmt7/FlitzRAM")
        old = next(x for x in p["roles"] if x["role"] == "HISTORICAL_GRANT_TEXT")
        old["role"] = "ROOT_LICENSE"
        self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_ROLE")
        a, p, r, c, h = make()
        target = next(x for x in p["roles"] if x["role"] == "PROSPECTIVE_DEVELOPMENT_REFERENCE")
        target["role"] = "PRODUCT_DEPENDENCY_REFERENCE"
        self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_ROLE")

    def test_exact_mixed_license_boundary_roles_and_both_historical_copies(self):
        for repo, count in (("strmt7/FlitzZip", 15), ("strmt7/FlitzFS", 12), ("strmt7/FlitzRAM", 5)):
            with self.subTest(repo=repo):
                a, p, r, c, h = make(repo, mixed=True)
                fixed = {
                    row["path"]: (row["bytes"], row["sha256"], row["native"])
                    for row in p["roles"]
                    if row["path"] in subject.MIXED_BOUNDARY_PINS[repo]
                }
                with patch.object(subject, "MIXED_BOUNDARY_PINS", {repo: fixed}):
                    result = evaluate(a, p, r, c, h)
                    self.assertEqual(result["state"], "SOURCE_EVIDENCE_COHERENT")
                    self.assertEqual(result["roles"], count)
                    self.assert_no_authority(result)
                    p["profile"] = subject.PROFILE
                    self.assert_hold(evaluate(a, p, r, c, h), "MIXED_PROFILE_REQUIRED")

    def test_mixed_boundary_exact_pins_cannot_be_substituted(self):
        for repo in ("strmt7/FlitzZip", "strmt7/FlitzFS", "strmt7/FlitzRAM"):
            a, p, r, c, h = make(repo, mixed=True)
            fixed = {
                row["path"]: (row["bytes"], row["sha256"], row["native"])
                for row in p["roles"]
                if row["path"] in subject.MIXED_BOUNDARY_PINS[repo]
            }
            for path, old in fixed.items():
                with self.subTest(repo=repo, path=path):
                    wrong = {**fixed, path: (old[0], "f" * 64, old[2])}
                    with patch.object(subject, "MIXED_BOUNDARY_PINS", {repo: wrong}):
                        self.assert_hold(evaluate(a, p, r, c, h), "MIXED_LICENSE_PIN")
            with patch.object(subject, "MIXED_BOUNDARY_PINS", {repo: fixed}):
                p["roles"] = [row for row in p["roles"] if row["path"] != "LICENSES/AGPL-3.0.txt"]
                self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_ROSTER")

    def test_mixed_index_marker_without_archives_cannot_use_legacy_profile(self):
        for repo in ("strmt7/FlitzZip", "strmt7/FlitzFS"):
            a, p, r, c, h = make(repo)
            root = next(row for row in p["roles"] if row["path"] == "LICENSE")
            fixed = {
                **subject.MIXED_BOUNDARY_PINS[repo],
                "LICENSE": (root["bytes"], root["sha256"], root["native"]),
            }
            with patch.object(subject, "MIXED_BOUNDARY_PINS", {repo: fixed}):
                self.assert_hold(evaluate(a, p, r, c, h), "MIXED_PROFILE_REQUIRED")
                p["profile"] = subject.MIXED_PROFILE
                self.assert_hold(evaluate(a, p, r, c, h), "MIXED_LICENSE_ROSTER")
        a, p, r, c, h = make("strmt7/FlitzRAM")
        p["profile"] = subject.MIXED_PROFILE
        self.assert_hold(evaluate(a, p, r, c, h), "PROFILE_CONTEXT")

    def test_partial_archive_census_cannot_promote_legacy_or_mixed_profile(self):
        repo = "strmt7/FlitzZip"
        a, p, r, c, h = make(repo, mixed=True)
        fixed = {
            row["path"]: (row["bytes"], row["sha256"], row["native"])
            for row in p["roles"]
            if row["path"] in subject.MIXED_BOUNDARY_PINS[repo]
        }
        absent = "LICENSES/AGPL-3.0-historical-root.txt"
        c["rows"] = [row for row in c["rows"] if row["path"] != absent]
        size = sum(row["bytes"] for row in c["rows"])
        c.update(
            trackedLeaves=len(c["rows"]),
            uniqueBlobs=len(c["rows"]),
            uniqueBytes=size,
            roleBytes=size,
            classCounts={"SOURCE": len(c["rows"])},
        )
        r.update(leaves=len(c["rows"]), uniqueBlobs=len(c["rows"]), uniqueBytes=size)
        rejoin(c, r)
        with patch.object(subject, "MIXED_BOUNDARY_PINS", {repo: fixed}):
            self.assert_hold(evaluate(a, p, r, c, h), "MIXED_LICENSE_ROSTER")
            p["profile"] = subject.PROFILE
            self.assert_hold(evaluate(a, p, r, c, h), "MIXED_PROFILE_REQUIRED")

    def test_exact_ram_legacy_and_homogeneous_mixed_native1_boundaries(self):
        repo = "strmt7/FlitzRAM"
        expected_old = {
            "LICENSE": (
                5540,
                "e842a14275498f8bf5ae15f0f4f97cc84eca676f4648c7db4565543878c8d722",
                "243d5c5e28f2e95678596d21cfaf97e1ad1f3815f7e75ee7257f690869b1336a",
            ),
            "LICENSES/AGPL-3.0.txt": (
                34523,
                "8486a10c4393cee1c25392769ddd3b2d6c242d6ec7928e1414efff7dfb2f07ef",
                "f411c2535762f7fd99c56d45b0942ddc78395144f5f47ea9ddd78814093fb966",
            ),
        }
        self.assertEqual(subject.RAM_LEGACY_SHA256_PINS, expected_old)
        historical_old = expected_old
        expected_old = {
            "LICENSE": (*historical_old["LICENSE"][:2], "7dafd828d1f94866e424e72f33587d9e8c20cb66"),
            "LICENSES/AGPL-3.0.txt": (
                *historical_old["LICENSES/AGPL-3.0.txt"][:2],
                "0ad25db4bd1d86c452db3f9602ccdbe172438f52",
            ),
        }
        self.assertEqual(self.production_ram_legacy_pins, expected_old)
        expected_mixed = {
            "LICENSE": (
                2413,
                "dafeeec09f5a99d3e5638fa26b2099c820f930610083594ee64ad6bd98c476a2",
                "99997b40fdb0003cc77f75994e3e4c199ff9a35e37bc7c13a573d8b93f7ebdda",
            ),
            "LICENSES/AGPL-3.0.txt": expected_old["LICENSES/AGPL-3.0.txt"],
            "LICENSES/Flitz-Noncommercial-1.0.txt": expected_old["LICENSE"],
        }
        self.assertEqual(
            subject.RAM_MIXED_SHA256_PINS,
            {
                "LICENSE": expected_mixed["LICENSE"],
                "LICENSES/AGPL-3.0.txt": historical_old["LICENSES/AGPL-3.0.txt"],
                "LICENSES/Flitz-Noncommercial-1.0.txt": historical_old["LICENSE"],
            },
        )
        expected_mixed["LICENSE"] = (*expected_mixed["LICENSE"][:2], "129ec85614fa8c7303afb4bf4cd14c599a160091")
        self.assertEqual(subject.MIXED_BOUNDARY_PINS[repo], expected_mixed)

        def rows(pins):
            return {path: {"mode": "100644", "bytes": p[0], "sha256": p[1], "native": p[2]} for path, p in pins.items()}

        with patch.object(subject, "RAM_LEGACY_PINS", expected_old):
            old = rows(expected_old)
            mixed = rows(expected_mixed)
            self.assertEqual(subject.boundary_profile(repo, old), subject.PROFILE)
            self.assertEqual(subject.boundary_profile(repo, mixed), subject.MIXED_PROFILE)
            with self.assertRaises(subject.Hold):
                subject.boundary_profile(repo, rows(historical_old))
            for path, reason in (
                ("LICENSE", "LEGACY_ROOT_PIN"),
                ("LICENSES/AGPL-3.0.txt", "LEGACY_ARCHIVE_PIN"),
            ):
                changed = rows(expected_old)
                changed[path]["native"] = "f" * 64
                with self.assertRaisesRegex(subject.Hold, "^" + reason + "$"):
                    subject.boundary_profile(repo, changed)
                del changed[path]
                with self.assertRaisesRegex(subject.Hold, "^" + reason + "$"):
                    subject.boundary_profile(repo, changed)
            for path in ("LICENSES/AGPL-3.0.txt", "LICENSES/Flitz-Noncommercial-1.0.txt"):
                changed = rows(expected_mixed)
                del changed[path]
                with self.assertRaisesRegex(subject.Hold, "^MIXED_LICENSE_ROSTER$"):
                    subject.boundary_profile(repo, changed)
            changed = rows(expected_mixed)
            changed["LICENSES/AGPL-3.0-historical-root.txt"] = dict(changed["LICENSES/AGPL-3.0.txt"])
            with self.assertRaisesRegex(subject.Hold, "^MIXED_LICENSE_ROSTER$"):
                subject.boundary_profile(repo, changed)
            changed = rows(expected_old)
            changed["LICENSES/Flitz-Noncommercial-1.0.txt"] = dict(changed["LICENSE"])
            with self.assertRaisesRegex(subject.Hold, "^MIXED_LICENSE_PIN$"):
                subject.boundary_profile(repo, changed)


if __name__ == "__main__":
    unittest.main()
