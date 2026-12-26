"""Original synthetic receipt-relation controls, no actual provider or Git."""

import copy
import hashlib
import stat
import unittest

import flitz_security_coverage as coverage
import flitz_security_current_receipt as receipt
import flitz_security_route as route

REPOS = {"strmt7/FlitzZip": ("sha1", 40), "strmt7/FlitzFS": ("sha1", 40), "strmt7/FlitzRAM": ("sha256", 64)}
SOURCE = (
    ".github/workflows/flitz-security-coverage-receipt.yml",
    "tools/ci/flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_coverage.py",
    "tools/ci/test_flitz_security_coverage.py",
    "tools/ci/test_flitz_native_coverage_hosted.py",
)
LABELS = (
    "git-version",
    "before-format",
    "before-head",
    "before-top",
    "commit",
    "listing",
    "batch-check",
    "batch",
    "after-format",
    "after-head",
    "after-top",
)
OWNER = (1001, 1001)


def native(fmt, kind, body):
    return hashlib.new(fmt, (kind + " " + str(len(body)) + "\0").encode() + body, usedforsecurity=False).hexdigest()


def pin(body):
    return [len(body), hashlib.sha256(body).hexdigest()]


def st(number, length, mode=0o600):
    return [123, number, stat.S_IFREG | mode, *OWNER, 1, length, 456, 457]


def tree_listing(fmt):
    contents = {path: ("100644", ("fixture " + path + "\n").encode()) for path in SOURCE}
    contents.update(
        {
            "src/a.cpp": ("100644", b"one"),
            "src/b.cpp": ("100644", b"one"),
            "src/empty.cpp": ("100644", b""),
            "support/link": ("120000", b"../data"),
            "vendor/sub": ("160000", None),
        }
    )
    root = {}
    objects = {}
    rows = []
    for path, (mode, body) in contents.items():
        branch = root
        parts = path.split("/")
        for word in parts[:-1]:
            branch = branch.setdefault(word, {})
        oid = "a" * (40 if fmt == "sha1" else 64) if mode == "160000" else native(fmt, "blob", body)
        branch[parts[-1]] = (mode, oid)
        if body is not None:
            objects[oid] = body

    def pack(branch, parent):
        pieces = []
        order = sorted(branch, key=lambda x: (x + ("/" if isinstance(branch[x], dict) else "")).encode())
        for name in order:
            value = branch[name]
            path = name if not parent else parent + "/" + name
            if isinstance(value, dict):
                mode, oid = "40000", pack(value, path)
                rows.append((path, "040000", "tree", oid))
            else:
                mode, oid = value
                rows.append((path, mode, "commit" if mode == "160000" else "blob", oid))
            pieces.append((mode + " " + name).encode() + b"\0" + bytes.fromhex(oid))
        return native(fmt, "tree", b"".join(pieces))

    root_oid = pack(root, "")
    listing = b"".join(
        (mode + " " + kind + " " + oid + "\t" + path).encode() + b"\0" for path, mode, kind, oid in sorted(rows)
    )
    return root_oid, listing, sorted(rows), objects, contents


def prepare(repo="strmt7/FlitzZip", name="push"):
    fmt, width = REPOS[repo]
    root, listing, rows, objects, contents = tree_listing(fmt)
    before = "b" * width
    commit = (
        f"tree {root}\nparent {before}\nauthor Test <f@example.invalid> 0 +0000\n"
        "committer Test <f@example.invalid> 0 +0000\n\nsynthetic\n"
    ).encode()
    head = native(fmt, "commit", commit)
    workspace = "/home/runner/work/" + repo.split("/")[-1] + "/" + repo.split("/")[-1]
    ev = {"repository": {"full_name": repo, "private": False, "fork": False, "default_branch": "main"}}
    if name == "push":
        ev.update(ref="refs/heads/main", after=head, before=before, forced=False, deleted=False, created=False)
    else:
        ev.update(ref="main", inputs={"expected_head": head})
    event_raw = coverage.canonical(ev)
    env = {
        "GITHUB_REPOSITORY": repo,
        "GITHUB_REPOSITORY_OWNER": "strmt7",
        "GITHUB_REF": "refs/heads/main",
        "GITHUB_REF_TYPE": "branch",
        "GITHUB_SHA": head,
        "GITHUB_WORKFLOW_SHA": head,
        "GITHUB_WORKFLOW_REF": repo + "/" + SOURCE[0] + "@refs/heads/main",
        "GITHUB_EVENT_NAME": name,
        "GITHUB_RUN_ATTEMPT": "1",
        "GITHUB_RUN_ID": "123",
        "GITHUB_SERVER_URL": "https://github.com",
        "RUNNER_ENVIRONMENT": "github-hosted",
        "RUNNER_OS": "Linux",
        "RUNNER_ARCH": "X64",
        "ImageVersion": "20261129.29.1",
        "FLITZ_EXPECTED_HEAD": "" if name == "push" else head,
    }
    admitted = {
        "repository": repo,
        "public": True,
        "ref": "refs/heads/main",
        "head": head,
        "workflowSha": head,
        "event": name,
        "attempt": 1,
        "expectedHead": None if name == "push" else head,
        "forced": False,
        "deleted": False,
    }
    config = (
        "[core]\n\trepositoryformatversion = "
        + ("0" if fmt == "sha1" else "1")
        + "\n\tfilemode = true\n\tbare = false\n\tlogallrefupdates = true\n"
    )
    if fmt == "sha256":
        config += "[extensions]\n\tobjectformat = sha256\n"
    config += (
        '[remote "origin"]\n\turl = https://github.com/'
        + repo
        + "\n\tfetch = +refs/heads/*:refs/remotes/origin/*\n[gc]\n\tauto = 0\n"
    )
    config_raw = config.encode()
    ids = list(dict.fromkeys(oid for _path, _mode, kind, oid in rows if kind == "blob"))
    request = b"".join(oid.encode() + b"\n" for oid in ids)
    sizes = b"".join((oid + " blob " + str(len(objects[oid])) + "\n").encode() for oid in ids)
    body = b"".join((oid + " blob " + str(len(objects[oid])) + "\n").encode() + objects[oid] + b"\n" for oid in ids)
    out = (
        b"git version 2.56.1\n",
        fmt.encode() + b"\n",
        head.encode() + b"\n",
        workspace.encode() + b"\n",
        commit,
        listing,
        sizes,
        body,
        fmt.encode() + b"\n",
        head.encode() + b"\n",
        workspace.encode() + b"\n",
    )
    streams = {label: {"stdout": raw, "stderr": b""} for label, raw in zip(LABELS, out, strict=True)}
    base = [
        "/usr/bin/git",
        "--git-dir=" + workspace + "/.git",
        "--work-tree=" + workspace,
        "--no-replace-objects",
        "--no-lazy-fetch",
    ]
    args = (
        ["/usr/bin/git", "--version"],
        base + ["rev-parse", "--show-object-format=storage"],
        base + ["rev-parse", "--verify", "HEAD"],
        base + ["rev-parse", "--show-toplevel"],
        base + ["cat-file", "commit", head],
        base + ["ls-tree", "-r", "-t", "-z", "--full-tree", head],
        base + ["cat-file", "--batch-check"],
        base + ["cat-file", "--batch"],
        base + ["rev-parse", "--show-object-format=storage"],
        base + ["rev-parse", "--verify", "HEAD"],
        base + ["rev-parse", "--show-toplevel"],
    )
    child = []
    for i, (label, command, raw) in enumerate(zip(LABELS, args, out, strict=True)):
        child.append(
            {
                "label": label,
                "argv": command,
                "pid": 300 + i,
                "rc": 0,
                "reason": "natural",
                "issues": [],
                "retired": True,
                "stdout": pin(raw),
                "stderr": pin(b""),
                "stdoutStamp": st(10 + 2 * i, len(raw)),
                "stderrStamp": st(11 + 2 * i, 0),
                "stdin": pin(request) if label in ("batch-check", "batch") else None,
            }
        )

    # Old core is independently already qualified. Exact synthetic bytes, tree
    # and listing above are separately built and never read from a provider.
    def reader(oid):
        raw = objects[oid]
        return len(raw), (raw,) if raw else ()

    census_value = coverage.census(admitted, commit, listing, reader)
    status = coverage.coverage(census_value, None)
    source = {
        path: [pin(contents[path][1]), st(100 + i, len(contents[path][1]), 0o644)] for i, path in enumerate(SOURCE)
    }
    observer = {
        "provider": {
            "origin": "HOSTED_CURRENT_EVENT",
            "provider": "github-hosted",
            "os": "Linux",
            "arch": "X64",
            "image": "20261129.29.1",
            "git": "2.56.1",
            "python": "3.12.3",
            "run": "123",
            "attempt": 1,
            "event": name,
            "workflowSha": head,
            "kernelEgress": "UNASSESSED",
            "gitTransportRequested": "NO",
        },
        "eventEvidence": {"bytes": len(event_raw), "sha256": pin(event_raw)[1]},
        "eventAdmission": admitted,
        "checkoutConfig": {
            "identity": pin(config_raw),
            "shape": {
                "core": True,
                "originPublic": True,
                "noIncludes": True,
                "credentialsInConfig": False,
                "format": fmt,
            },
        },
        "source": source,
        "tools": {
            "/usr/bin/git": [4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801"],
            "/usr/bin/python3.12": [8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f"],
        },
        "children": child,
        "census": coverage.public_census(census_value),
        "coverage": status,
        "scanner": "NO",
        "upload": "NO",
    }
    return {
        "event_raw": event_raw,
        "env": env,
        "workspace": workspace,
        "owner": OWNER,
        "config_raw": config_raw,
        "observer_raw": coverage.canonical(observer),
        "census_raw": coverage.canonical(census_value),
        "coverage_raw": coverage.canonical(status),
        "child_raws": {row["label"]: coverage.canonical(row) for row in child},
        "streams": streams,
        "request": request,
    }


def result(fixture):
    return receipt.validate_current(**fixture)


def edit_observer(fixture, callback, sync=False):
    f = copy.deepcopy(fixture)
    value = route.decode(f["observer_raw"])
    callback(value)
    f["observer_raw"] = coverage.canonical(value)
    if sync:
        f["child_raws"] = {row["label"]: coverage.canonical(row) for row in value["children"]}
    return f


def child_change(fixture, label, changes, sync=True):
    return edit_observer(fixture, lambda v: next(x for x in v["children"] if x["label"] == label).update(changes), sync)


def stream_change(fixture, label, body):
    f = copy.deepcopy(fixture)
    f["streams"][label]["stdout"] = body
    row = next(x for x in route.decode(f["observer_raw"])["children"] if x["label"] == label)
    stamp = row["stdoutStamp"][:]
    stamp[6] = len(body)
    return child_change(f, label, {"stdout": pin(body), "stdoutStamp": stamp})


class Tests(unittest.TestCase):
    def assert_hold(self, f, reason=None):
        value = result(f)
        self.assertEqual(value["state"], "HOLD_INPUT")
        if reason is not None:
            self.assertEqual(value["reason"], reason)
        self.assertFalse(value["scannerExecution"])
        self.assertFalse(value["invocationAuthorized"])
        self.assertFalse(value["uploadAuthorized"])
        self.assertFalse(value["newSkipAuthorized"])

    def test_exact_native_receipt_all_three_and_manual(self):
        for repo, (fmt, width) in REPOS.items():
            for event in ("push", "workflow_dispatch"):
                f = prepare(repo, event)
                value = result(f)
                self.assertEqual(value["state"], "CURRENT_RECEIPT_RELATION")
                self.assertEqual(value["objectFormat"], fmt)
                self.assertEqual(len(value["tree"]), width)
                self.assertEqual(value["event"]["event"], event)
                self.assertEqual(value["leaves"], 10)
                self.assertEqual(value["uniqueBlobs"], 8)
                self.assertEqual(value["children"], 11)
                self.assertEqual(value["sourceRoles"], 5)
                self.assertEqual(value["sourceAuthority"], "EXTERNAL_PRECONDITION")
                self.assertEqual(value["actualCoverage"], "UNASSESSED")
                self.assertEqual(value["receiptSHA256"], pin(f["observer_raw"])[1])
                self.assertFalse(value["invocationAuthorized"])

    def test_provider_event_identity_type_and_context(self):
        f = prepare()
        for patch in ({"attempt": True}, {"image": "wrong"}, {"run": "124"}, {"gitTransportRequested": "YES"}):
            self.assert_hold(edit_observer(f, lambda v, patch=patch: v["provider"].update(patch)), "OBSERVER_CONTEXT")
        for patch in ({"forced": 0}, {"public": 1}, {"attempt": True}):
            self.assert_hold(
                edit_observer(f, lambda v, patch=patch: v["eventAdmission"].update(patch)), "OBSERVER_CONTEXT"
            )
        self.assert_hold(dict(f, workspace="//foreign/path"), "CONTEXT_PATH")
        self.assert_hold(dict(f, owner=(0, 0)), "CONTEXT_SHAPE")
        self.assert_hold(dict(f, event_raw=b"x" * (2 * 1024**2 + 1)), "CONTEXT_SHAPE")
        bad = route.decode(f["event_raw"])
        bad["created"] = 0
        self.assert_hold(dict(f, event_raw=coverage.canonical(bad)))

    def test_checkout_config_tool_pin_and_exact_child_argv(self):
        f = prepare()
        self.assert_hold(dict(f, config_raw=f["config_raw"] + b"[include]\n\tpath = /tmp/x\n"))
        self.assert_hold(edit_observer(f, lambda x: x["checkoutConfig"]["shape"].update(core=1)), "CONFIG_JOIN")
        self.assert_hold(edit_observer(f, lambda x: x["tools"]["/usr/bin/git"].__setitem__(0, 1)), "TOOL_PINS")
        self.assert_hold(child_change(f, "commit", {"argv": ["/usr/bin/git", "fetch"]}), "CHILD_RETIREMENT")

    def test_closed_child_roster_counts_retirement_and_separate_record(self):
        f = prepare()
        for change in (
            {"rc": False},
            {"rc": 78},
            {"reason": "unknown"},
            {"retired": False},
            {"issues": ["unknown"]},
            {"pid": True},
            {"label": "foreign"},
        ):
            bad = child_change(f, "commit", change, sync=False)
            self.assert_hold(bad, "CHILD_RETIREMENT")
        self.assert_hold(edit_observer(f, lambda v: v["children"].pop()), "CHILD_COUNT")
        self.assert_hold(edit_observer(f, lambda v: v["children"].reverse()), "CHILD_RETIREMENT")
        self.assert_hold(child_change(f, "commit", {"pid": 901}, sync=False), "CHILD_RECORD_JOIN")
        self.assert_hold(
            dict(f, child_raws={k: v for k, v in f["child_raws"].items() if k != "commit"}), "CHILD_ROSTER"
        )
        self.assert_hold(dict(f, streams={k: v for k, v in f["streams"].items() if k != "commit"}), "STREAM_ROSTER")
        # These are observed original host tags, not closed Git command IDs.
        for actual, alias in (("batch-check", "sizes"), ("batch", "bodies")):
            self.assert_hold(child_change(f, actual, {"label": alias}, sync=False), "CHILD_RETIREMENT")
            g = copy.deepcopy(f)
            g["child_raws"][alias] = g["child_raws"].pop(actual)
            self.assert_hold(g, "CHILD_ROSTER")
            g = copy.deepcopy(f)
            g["streams"][alias] = g["streams"].pop(actual)
            self.assert_hold(g, "STREAM_ROSTER")

    def test_stream_caps_stamps_alias_and_empty_stderr(self):
        f = prepare()
        row = next(x for x in route.decode(f["observer_raw"])["children"] if x["label"] == "commit")
        self.assert_hold(child_change(f, "commit", {"stdoutStamp": row["stderrStamp"]}), "STAMP_SHAPE")
        bad = row["stdoutStamp"][:]
        bad[2] = stat.S_IFREG | 0o644
        self.assert_hold(child_change(f, "commit", {"stdoutStamp": bad}), "STAMP_MODE")
        bad = row["stderrStamp"][:]
        other = route.decode(f["observer_raw"])["children"][0]["stderrStamp"]
        bad[:2] = other[:2]
        self.assert_hold(child_change(f, "commit", {"stderrStamp": bad}), "STREAM_ALIAS")
        self.assert_hold(child_change(f, "commit", {"stderr": [False, pin(b"")[1]]}), "PIN_SHAPE")
        g = copy.deepcopy(f)
        g["streams"]["commit"]["stderr"] = b"warning"
        self.assert_hold(g, "STREAM_EXTENT")
        self.assert_hold(stream_change(f, "git-version", b"x" * 257), "STREAM_EXTENT")
        self.assert_hold(stream_change(f, "before-format", b"sha256\n"), "CHECKOUT_OBSERVATION")

    def test_request_sizes_order_duplicate_and_caps(self):
        f = prepare()
        req = f["request"]
        rows = req.splitlines()
        for raw in (b"\n".join(rows[::-1]) + b"\n", req + rows[0] + b"\n"):
            g = dict(f, request=raw)
            g = child_change(g, "batch-check", {"stdin": pin(raw)})
            g = child_change(g, "batch", {"stdin": pin(raw)})
            self.assert_hold(g, "PACKET_REQUEST")
        old_sizes = f["streams"]["batch-check"]["stdout"]
        first, _, tail = old_sizes.partition(b"\n")
        oid = first.split()[0]
        for raw in (oid + b" commit 1\n" + tail, oid + b" blob 01\n" + tail, old_sizes[:-1]):
            self.assert_hold(stream_change(f, "batch-check", raw))
        self.assert_hold(stream_change(f, "batch-check", oid + b" blob 104857601\n" + tail), "PACKET_BODY_CAP")

    def test_packet_header_payload_and_trailing_refuse(self):
        f = prepare()
        raw = f["streams"]["batch"]["stdout"]
        bad = bytes([raw[0] ^ 1]) + raw[1:]
        self.assert_hold(stream_change(f, "batch", bad), "PACKET_HEADER")
        first = raw.index(b"\n") + 1
        self.assert_hold(stream_change(f, "batch", raw[:first] + bytes([raw[first] ^ 1]) + raw[first + 1 :]))
        self.assert_hold(stream_change(f, "batch", raw + b"x"), "PACKET_FRAMING_EXTENT")
        self.assert_hold(stream_change(f, "batch", raw[:-1]), "PACKET_FRAMING_EXTENT")

    def test_native_commit_tree_listing_and_census_mismatch(self):
        f = prepare()
        self.assert_hold(stream_change(f, "commit", f["streams"]["commit"]["stdout"] + b"x"))
        raw = f["streams"]["listing"]["stdout"]
        self.assert_hold(stream_change(f, "listing", raw[:-1]))
        self.assert_hold(stream_change(f, "listing", raw + raw))
        value = route.decode(f["census_raw"])
        value["trackedLeaves"] += 1
        self.assert_hold(dict(f, census_raw=coverage.canonical(value)), "REBUILT_CENSUS")
        self.assert_hold(edit_observer(f, lambda v: v["census"].update(trackedLeaves=0)), "REBUILT_SCOPE")

    def test_source_roster_body_role_alias_and_coverage_status(self):
        f = prepare()
        self.assert_hold(edit_observer(f, lambda v: v["source"].pop(SOURCE[0])), "SOURCE_ROSTER")
        self.assert_hold(
            edit_observer(f, lambda v: v["source"][SOURCE[0]][0].__setitem__(1, "c" * 64)), "SOURCE_BODY_JOIN"
        )

        def bad_source(v):
            v["source"][SOURCE[1]][1][:2] = v["source"][SOURCE[0]][1][:2]

        self.assert_hold(edit_observer(f, bad_source), "SOURCE_ALIAS")
        self.assert_hold(
            edit_observer(f, lambda v: v["source"][SOURCE[0]][1].__setitem__(2, stat.S_IFREG | 0o600)), "STAMP_MODE"
        )
        self.assert_hold(edit_observer(f, lambda v: v["coverage"].update(findings=0)), "REBUILT_SCOPE")
        self.assert_hold(
            dict(f, coverage_raw=coverage.canonical(dict(route.decode(f["coverage_raw"]), findings=0))), "REBUILT_SCOPE"
        )

    def test_noncanonical_duplicate_and_oversize_meta_never_pass(self):
        f = prepare()
        raw = f["observer_raw"]
        self.assert_hold(dict(f, observer_raw=raw[:-1]), "META_CANONICAL")
        self.assert_hold(dict(f, observer_raw=raw[:-2] + b',"scanner":"NO"}\n'))
        self.assert_hold(dict(f, observer_raw=b"x" * (receipt.MAX_META + 1)), "META_EXTENT")
        self.assert_hold(dict(f, request=b"x" * (receipt.MAX_REQUEST + 1)), "REQUEST_EXTENT")


if __name__ == "__main__":
    unittest.main(verbosity=2)
