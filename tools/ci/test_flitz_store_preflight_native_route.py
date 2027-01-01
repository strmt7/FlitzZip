"""Original directed synthetic metadata route controls. No I/O or native authority."""

from __future__ import annotations

import copy
import unittest

import flitz_security_coverage as coverage
import flitz_security_event_route as event
import flitz_security_route as route
import flitz_store_preflight_native_route as native

POLICY = "a" * 64


def pin(raw):
    return [len(raw), route.digest(raw)]


def snapshot(files, fmt, parents=()):
    """Construct inert exact native tree/commit/listing and size response."""
    dirs = {"": {}}
    blobs = {}
    listing = []
    for path, (mode, body) in sorted(files.items()):
        h = coverage.native(fmt, "blob", body)
        blobs[h] = len(body)
        parent, _, name = path.rpartition("/")
        dirs.setdefault(parent, {})[name] = (mode, "blob", h)
        while parent:
            dirs.setdefault(parent, {})
            parent = parent.rpartition("/")[0]
        listing.append((path, mode, "blob", h))
    hashes = {}
    for parent in sorted(dirs, key=lambda x: (x.count("/") + bool(x), x), reverse=True):
        kids = dirs[parent]
        data = b"".join(
            (("40000" if mode == "040000" else mode) + " " + name).encode("ascii") + b"\0" + bytes.fromhex(h)
            for name, (mode, kind, h) in sorted(
                kids.items(), key=lambda row: (row[0] + ("/" if row[1][1] == "tree" else "")).encode("ascii")
            )
        )
        h = coverage.native(fmt, "tree", data)
        hashes[parent] = h
        if parent:
            upper, _, name = parent.rpartition("/")
            dirs[upper][name] = ("040000", "tree", h)
            listing.append((parent, "040000", "tree", h))
    tree = hashes[""]
    commit = (
        "tree "
        + tree
        + "\n"
        + "".join("parent " + p + "\n" for p in parents)
        + "author Fixture <fixture@example.invalid> 1 +0000\n"
        + "committer Fixture <fixture@example.invalid> 1 +0000\n\n"
        + "synthetic held source\n"
    ).encode("ascii")
    head = coverage.native(fmt, "commit", commit)
    roster = b"".join(
        (mode + " " + kind + " " + h + "\t" + path).encode("ascii") + b"\0" for path, mode, kind, h in sorted(listing)
    )
    sizes = b"".join((h + " blob " + str(blobs[h]) + "\n").encode("ascii") for h in sorted(blobs))
    return head, tree, {"commit": commit, "listing": roster, "sizes": sizes}


def event_bytes(repo, head, *, kind="push", before=None, created=False):
    fmt, width = route.PROFILES[repo]
    if kind == "push" and created:
        before = "0" * width
    return route.canonical(
        {
            "schema": event.EVENT,
            "repository": repo,
            "format": fmt,
            "head": head,
            "workflowSHA": head,
            "ref": "refs/heads/main",
            "event": kind,
            "run": "123",
            "attempt": 1,
            "public": True,
            "forced": False,
            "deleted": False,
            "created": created if kind == "push" else None,
            "before": before if kind == "push" else None,
            "after": head if kind == "push" else None,
            "expectedHead": head if kind == "workflow_dispatch" else None,
        }
    )


def approved(ev, now, prior):
    return {
        "event": pin(ev),
        "current": {k: pin(v) for k, v in now.items()},
        "before": None if prior is None else {k: pin(v) for k, v in prior.items()},
    }


def fixture(repo="strmt7/FlitzFS", *, kind="push", use_prior=True, created=False, nonparent=False):
    fmt, width = route.PROFILES[repo]
    old = {
        "src/a.cpp": ("100644", b"before"),
        "src/remove.h": ("100644", b"old"),
        "README.md": ("100644", b"same"),
    }
    new = {
        "src/a.cpp": ("100644", b"after"),
        "src/new.h": ("100644", b"new"),
        "README.md": ("100644", b"same"),
    }
    before, _, previous = snapshot(old, fmt)
    current, tree, raw = snapshot(new, fmt, parents=() if created else (("f" * width) if nonparent else before,))
    ev = event_bytes(repo, current, kind=kind, before=before, created=created)
    prior = previous if use_prior and kind == "push" and not created else None
    return ev, raw, prior, approved(ev, raw, prior), current, tree


class NativeStoreRouteTests(unittest.TestCase):
    def checked(self, ev, now, prior, pins):
        relation, raw = native.derive(ev, now, prior, pins, POLICY)
        for k in (
            "scannerExecution",
            "packageExecution",
            "invocationAuthorized",
            "uploadAuthorized",
            "newSkipAuthorized",
        ):
            self.assertIs(relation[k], False)
        self.assertEqual(relation["actualCoverage"], "UNASSESSED")
        if raw is not None:
            self.assertEqual(relation["state"], "NATIVE_METADATA_RELATION")
            self.assertEqual(relation["sourceBytes"], len(raw))
            self.assertEqual(relation["sourceSHA256"], route.digest(raw))
            self.assertEqual(relation["routeIntent"], route.plan(route.decode(raw)))
            self.assertEqual(relation["physicalAuthority"], "EXTERNAL_PRECONDITION")
            self.assertEqual(relation["sourceAuthority"], "EXTERNAL_PRECONDITION")
            self.assertTrue(relation["existingMethodRetained"])
            self.assertEqual(relation["head"], route.decode(raw)["current"]["head"])
            self.assertEqual(relation["tree"], route.decode(raw)["current"]["tree"])
            self.assertEqual(relation["comparison"], relation["routeIntent"]["comparison"])
            self.assertEqual(relation["eventBefore"], route.decode(ev)["before"])
            self.assertEqual(
                relation["comparisonBefore"], None if prior is None else route.decode(raw)["before"]["head"]
            )
            self.assertTrue(relation["routeIntent"]["broadConfiguredRequired"])
        else:
            self.assertEqual(relation["state"], "HOLD_INPUT")
        return relation, raw

    def reject(self, ev, now, prior, pins=None):
        result, raw = self.checked(ev, now, prior, approved(ev, now, prior) if pins is None else pins)
        self.assertIsNone(raw)
        self.assertEqual(result["physicalAuthority"], "UNASSESSED")
        return result

    def test_exact_native_first_parent_all_three_profiles(self):
        for repo in route.PROFILES:
            ev, now, prior, pins, head, tree = fixture(repo)
            result, raw = self.checked(ev, now, prior, pins)
            self.assertEqual(result["routeIntent"]["head"], head)
            self.assertEqual(result["routeIntent"]["tree"], tree)
            self.assertEqual(result["routeIntent"]["comparison"], "COMPLETE_ANCESTOR")
            self.assertEqual(result["routeIntent"]["changedRows"], 3)
            self.assertEqual(result["routeIntent"]["statusCounts"], {"A": 1, "M": 1, "D": 1, "R": 0, "C": 0})
            self.assertIsNone(route.decode(raw)["configuration"])

    def test_full_periodic_manual_initial_and_unknown(self):
        for kind, prior, created, want in (
            ("schedule", False, False, "PERIODIC"),
            ("workflow_dispatch", False, False, "MANUAL"),
            ("push", False, True, "INITIAL"),
            ("push", False, False, "UNAVAILABLE"),
        ):
            ev, now, old, pins, _, _ = fixture(kind=kind, use_prior=prior, created=created)
            result, raw = self.checked(ev, now, old, pins)
            self.assertIsNotNone(raw)
            self.assertEqual(result["routeIntent"]["comparison"], want)
            self.assertIsNone(result["priorCommitSHA256"])
            self.assertEqual(result["routeIntent"]["configuredOccurrences"], 0)

    def test_nonparent_never_treated_as_complete_ancestor(self):
        ev, now, old, pins, _, _ = fixture(nonparent=True)
        self.assertEqual(self.reject(ev, now, old, pins)["reason"], "PRIOR_FIRST_PARENT")
        result, raw = self.checked(ev, now, None, approved(ev, now, None))
        self.assertIsNotNone(raw)
        self.assertEqual(result["routeIntent"]["comparison"], "UNAVAILABLE")

    def test_exact_external_pins_and_rosters(self):
        ev, now, prior, pins, _, _ = fixture()
        for role in ("commit", "listing", "sizes"):
            bad = copy.deepcopy(pins)
            bad["current"][role][1] = "0" * 64
            self.reject(ev, now, prior, bad)
            bad = copy.deepcopy(now)
            bad["unknown"] = b"x"
            self.reject(ev, bad, prior)
        bad = copy.deepcopy(pins)
        bad["event"][0] += 1
        self.reject(ev, now, prior, bad)
        bad = copy.deepcopy(pins)
        bad["before"] = None
        self.reject(ev, now, prior, bad)

    def test_event_authority_and_pr_never_imports_candidate(self):
        ev, now, prior, _pins, _, _ = fixture()
        val = route.decode(ev)
        for key, changed in (
            ("attempt", True),
            ("attempt", 2),
            ("public", False),
            ("workflowSHA", "0" * 40),
            ("ref", "refs/pull/5/merge"),
            ("event", "pull_request"),
            ("forced", True),
            ("deleted", True),
        ):
            bad = route.canonical({**val, key: changed})
            self.reject(bad, now, prior)

    def test_commit_and_tree_identity_refusals(self):
        ev, now, prior, _, _, _ = fixture()
        for key in ("commit", "listing"):
            bad = copy.deepcopy(now)
            if key == "commit":
                bad[key] += b"other"
            else:
                bad[key] = bad[key].replace(b"src/a.cpp", b"src/b.cpp")
            self.reject(ev, bad, prior)
        bad = copy.deepcopy(now)
        bad["listing"] += bad["listing"].split(b"\0", 1)[0] + b"\0"
        self.reject(ev, bad, prior)

    def test_size_order_shape_and_identity_refusals(self):
        ev, now, prior, _, _, _ = fixture()
        vals = now["sizes"].splitlines()
        for changed in (
            b"\n".join(reversed(vals)) + b"\n",
            b"\n".join(vals[:-1]) + b"\n",
            now["sizes"] + vals[0] + b"\n",
            now["sizes"].replace(b" blob ", b" tree ", 1),
            now["sizes"].replace(b" blob ", b" blob 0", 1),
            vals[0].rsplit(b" ", 1)[0] + b" 268435457\n" + b"\n".join(vals[1:]) + b"\n",
        ):
            self.reject(ev, {**now, "sizes": changed}, prior)

    def test_native_prefix_case_alias_and_special_path_refusals(self):
        repo = "strmt7/FlitzZip"
        for files in (
            {"src/A.cpp": ("100644", b"x"), "src/a.cpp": ("100644", b"y")},
            {"CON.txt": ("100644", b"x")},
            {"src/a.cpp": ("100644", b"x"), "src/A/B.cpp": ("100644", b"y"), "src/a/C.cpp": ("100644", b"z")},
        ):
            head, _, raw = snapshot(files, "sha1")
            ev = event_bytes(repo, head, created=True)
            self.reject(ev, raw, None)

    def test_shared_blob_sizes_once_and_distinct_occurrences(self):
        h, _, raw = snapshot({"src/a.cpp": ("100644", b"same"), "src/b.cpp": ("100644", b"same")}, "sha1")
        ev = event_bytes("strmt7/FlitzRAM", h, created=True)
        result, doc_raw = self.checked(ev, raw, None, approved(ev, raw, None))
        self.assertEqual(len(raw["sizes"].splitlines()), 1)
        self.assertEqual(len(route.decode(doc_raw)["current"]["rows"]), 2)
        self.assertEqual(result["routeIntent"]["configuredOccurrences"], 0)
        old_h, _, old_raw = snapshot({"src/a.cpp": ("100644", b"same")}, "sha256")
        old_event = event_bytes("strmt7/FlitzRAM", old_h, created=True)
        self.reject(old_event, old_raw, None)

    def test_no_inferred_rename_copy_or_reduction(self):
        fmt = "sha1"
        b, _, prior = snapshot({"src/old.cpp": ("100644", b"x"), "src/orig.h": ("100644", b"y")}, fmt)
        h, _, now = snapshot(
            {"src/new.cpp": ("100644", b"x"), "src/orig.h": ("100644", b"y"), "src/copy.h": ("100644", b"y")},
            fmt,
            parents=(b,),
        )
        ev = event_bytes("strmt7/FlitzFS", h, before=b)
        result, raw = self.checked(ev, now, prior, approved(ev, now, prior))
        self.assertIsNotNone(raw)
        self.assertEqual(result["routeIntent"]["statusCounts"], {"A": 2, "M": 0, "D": 1, "R": 0, "C": 0})

    def test_full_event_refuses_extra_ancestor(self):
        ev, now, _, _, _, _ = fixture(kind="schedule", use_prior=False)
        _, _, prior, _, _, _ = fixture()
        self.assertEqual(self.reject(ev, now, prior)["reason"], "FULL_PRIOR")

    def test_missing_or_unqualified_source_never_authorizes(self):
        ev, now, prior, pins, _, _ = fixture()
        result, raw = self.checked(ev, now, prior, pins)
        self.assertIsNotNone(raw)
        self.assertEqual(result["actualCoverage"], "UNASSESSED")
        self.assertNotIn("ENROLLED", [v["state"] for v in route.decode(raw)["methods"].values()])
        self.assertIsNone(native.derive(ev, now, prior, pins, "bad")[1])


if __name__ == "__main__":
    unittest.main()
