"""Original synthetic held snapshot relation controls; no real file or process."""

import copy
import hashlib
import stat
import unittest

import flitz_security_coverage as coverage
import flitz_security_current_held as held
import flitz_security_route as route

REPOS = {"strmt7/FlitzZip": ("sha1", 40), "strmt7/FlitzFS": ("sha1", 40), "strmt7/FlitzRAM": ("sha256", 64)}
SOURCE = (
    ".github/workflows/flitz-security-coverage-receipt.yml",
    "tools/ci/flitz_native_coverage_hosted.py",
    "tools/ci/flitz_security_coverage.py",
    "tools/ci/test_flitz_security_coverage.py",
    "tools/ci/test_flitz_native_coverage_hosted.py",
)
HELD_SOURCE_ROLES = SOURCE + (
    "tools/ci/flitz_security_route.py",
    "tools/ci/flitz_security_event_route.py",
    "tools/ci/flitz_security_current_receipt.py",
    "tools/ci/flitz_security_current_held.py",
    "tools/ci/flitz_security_current_held_bootstrap.py",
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
    contents = {path: ("100644", ("fixture " + path + "\n").encode()) for path in HELD_SOURCE_ROLES}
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


def body(value, mark):
    return {"raw": value, "mark": mark}


def dir_mark(number):
    return [123, number, stat.S_IFDIR | 0o700, *OWNER, 2, 4096, 456, 457]


def fixture(repo="strmt7/FlitzZip", name="push"):
    prior = prepare(repo, name)
    observer = route.decode(prior["observer_raw"])
    private = {}
    for i, row in enumerate(observer["children"]):
        label = row["label"]
        raw = prior["child_raws"][label]
        private["receipt-" + label + ".json"] = body(raw, st(500 + i, len(raw)))
        for stream in ("stdout", "stderr"):
            raw = prior["streams"][label][stream]
            private[label + "." + stream] = body(raw, row[stream + "Stamp"][:])
    for i, (name_, raw) in enumerate(
        (
            ("native-private-census.json", prior["census_raw"]),
            ("coverage-private-status.json", prior["coverage_raw"]),
            ("observer-private-receipt.json", prior["observer_raw"]),
            ("objects.stdin", prior["request"]),
        )
    ):
        private[name_] = body(raw, st(700 + i, len(raw)))
    source = {}
    for i, path in enumerate(HELD_SOURCE_ROLES):
        raw = ("fixture " + path + "\n").encode()
        source[path] = body(raw, st(100 + i, len(raw), 0o644))
    pins = {path: pin(entry["raw"]) for path, entry in source.items() if path != SOURCE[0]}
    tools = {}
    for i, (path, want) in enumerate(observer["tools"].items()):
        tools[path] = {
            "pin": want,
            "mark": [123, 910 + i, stat.S_IFREG | 0o755, 0, 0, 1, want[0], 456, 457],
        }
    snapshot = {
        "private": private,
        "source": source,
        "event": body(prior["event_raw"], st(800, len(prior["event_raw"]), 0o644)),
        "config": body(prior["config_raw"], st(801, len(prior["config_raw"]), 0o600)),
        "tools": tools,
        "directories": {role: dir_mark(900 + i) for i, role in enumerate(("receipt", "home", "tmp"))},
        "directoryNames": {"receipt": sorted([*private, "home", "tmp"]), "home": [], "tmp": []},
    }
    return {
        "snapshot": snapshot,
        "approved_source_pins": pins,
        "env": prior["env"],
        "workspace": prior["workspace"],
        "owner": OWNER,
    }


def decision(value):
    return held.validate_held(**value)


class Tests(unittest.TestCase):
    def assert_hold(self, value, reason):
        result = decision(value)
        self.assertEqual(result["state"], "HOLD_INPUT")
        self.assertEqual(result["reason"], reason)
        self.assertEqual(result["physicalAuthority"], "UNASSESSED")
        self.assertEqual(result["actualCoverage"], "UNASSESSED")
        for key in ("scannerExecution", "invocationAuthorized", "uploadAuthorized", "newSkipAuthorized"):
            self.assertIs(result[key], False)

    def test_exact_positive_both_native_widths_and_events(self):
        self.assertEqual(held.SOURCE_ROLES, HELD_SOURCE_ROLES)
        self.assertEqual(len(held.PRIVATE_CAPS), 37)
        self.assertLessEqual(sum(held.PRIVATE_CAPS.values()), 192 * 1024**2)
        for repo, (fmt, width) in REPOS.items():
            for event in ("push", "workflow_dispatch"):
                value = fixture(repo, event)
                result = decision(value)
                self.assertEqual(result["state"], "HELD_SNAPSHOT_RELATION")
                self.assertEqual(result["repository"], repo)
                self.assertEqual(result["objectFormat"], fmt)
                self.assertEqual(len(result["head"]), width)
                self.assertEqual(len(result["tree"]), width)
                self.assertEqual(result["privateLeaves"], 37)
                self.assertEqual(result["sourceLeaves"], 10)
                self.assertEqual(result["declaredDistinctObjects"], 54)
                self.assertEqual(result["physicalAuthority"], "EXTERNAL_PRECONDITION")
                self.assertEqual(result["sourceAuthority"], "EXTERNAL_PRECONDITION")
                self.assertEqual(result["actualCoverage"], "UNASSESSED")
                self.assertEqual(
                    result["privateBytes"], sum(len(x["raw"]) for x in value["snapshot"]["private"].values())
                )
                for key in ("scannerExecution", "invocationAuthorized", "uploadAuthorized", "newSkipAuthorized"):
                    self.assertIs(result[key], False)

    def test_closed_private_roster(self):
        base = fixture()
        for key in base["snapshot"]["private"]:
            value = copy.deepcopy(base)
            del value["snapshot"]["private"][key]
            self.assert_hold(value, "HELD_PRIVATE_ROSTER")
        value = copy.deepcopy(base)
        value["snapshot"]["private"]["unknown.json"] = body(b"", st(1000, 0))
        self.assert_hold(value, "HELD_PRIVATE_ROSTER")
        value = copy.deepcopy(base)
        value["snapshot"]["private"]["sizes.stdout"] = value["snapshot"]["private"].pop("batch-check.stdout")
        self.assert_hold(value, "HELD_PRIVATE_ROSTER")

    def test_closed_source_and_approval_rosters(self):
        base = fixture()
        for path in HELD_SOURCE_ROLES:
            value = copy.deepcopy(base)
            del value["snapshot"]["source"][path]
            self.assert_hold(value, "HELD_SOURCE_ROSTER")
        for path in base["approved_source_pins"]:
            value = copy.deepcopy(base)
            del value["approved_source_pins"][path]
            self.assert_hold(value, "HELD_APPROVED_ROSTER")
        value = copy.deepcopy(base)
        value["approved_source_pins"][SOURCE[0]] = pin(value["snapshot"]["source"][SOURCE[0]]["raw"])
        self.assert_hold(value, "HELD_APPROVED_ROSTER")

    def test_private_and_source_identity_alias(self):
        value = fixture()
        private = value["snapshot"]["private"]
        private["before-head.stderr"]["mark"][:2] = private["after-head.stderr"]["mark"][:2]
        self.assert_hold(value, "HELD_ALIAS")
        value = fixture()
        source = value["snapshot"]["source"]
        source[SOURCE[0]]["mark"][:2] = value["snapshot"]["private"]["objects.stdin"]["mark"][:2]
        self.assert_hold(value, "HELD_ALIAS")
        value = fixture()
        value["snapshot"]["config"]["mark"][:2] = value["snapshot"]["event"]["mark"][:2]
        self.assert_hold(value, "HELD_ALIAS")

    def test_file_profile_and_stamp_shape(self):
        base = fixture()
        for index, wrong in ((1, 0), (2, stat.S_IFREG | 0o644), (3, 0), (4, 0), (5, 2), (6, 1), (7, True)):
            value = copy.deepcopy(base)
            value["snapshot"]["private"]["before-head.stderr"]["mark"][index] = wrong
            reason = "HELD_STAMP_SHAPE" if index in (1, 7) else "HELD_FILE_PROFILE"
            self.assert_hold(value, reason)
        value = copy.deepcopy(base)
        value["owner"] = (True, 1001)
        self.assert_hold(value, "HELD_OWNER")

    def test_original_stream_stamps_join(self):
        base = fixture()
        for label in LABELS:
            for stream in ("stdout", "stderr"):
                value = copy.deepcopy(base)
                value["snapshot"]["private"][label + "." + stream]["mark"][7] += 1
                self.assert_hold(value, "HELD_CHILD_STAMP")

    def test_original_source_stamps_join(self):
        base = fixture()
        for path in SOURCE:
            value = copy.deepcopy(base)
            value["snapshot"]["source"][path]["mark"][8] += 1
            self.assert_hold(value, "HELD_PRODUCER_SOURCE_STAMP")

    def test_approval_and_native_body_are_separate(self):
        path = HELD_SOURCE_ROLES[-1]
        value = fixture()
        entry = value["snapshot"]["source"][path]
        entry["raw"] = b"X" + entry["raw"][1:]
        self.assert_hold(value, "HELD_APPROVED_PIN")
        value["approved_source_pins"][path] = pin(entry["raw"])
        self.assert_hold(value, "HELD_NATIVE_SOURCE")
        value = fixture()
        value["approved_source_pins"][path] = [True, "a" * 64]
        self.assert_hold(value, "APPROVED_PIN_SHAPE")

    def test_closed_directories_and_names(self):
        value = fixture()
        value["snapshot"]["directoryNames"]["home"] = ["unexpected"]
        self.assert_hold(value, "HELD_DIR_NAMES")
        value = fixture()
        value["snapshot"]["directoryNames"]["receipt"].reverse()
        self.assert_hold(value, "HELD_DIR_NAMES")
        value = fixture()
        value["snapshot"]["directories"]["tmp"][:2] = value["snapshot"]["directories"]["home"][:2]
        self.assert_hold(value, "HELD_ALIAS")
        value = fixture()
        value["snapshot"]["directories"]["tmp"][2] = stat.S_IFDIR | 0o755
        self.assert_hold(value, "HELD_DIRECTORY_PROFILE")

    def test_held_tools_are_distinct_exact_roles(self):
        path = "/usr/bin/git"
        value = fixture()
        value["snapshot"]["tools"][path]["pin"][1] = "a" * 64
        self.assert_hold(value, "HELD_TOOL_PIN")
        value = fixture()
        value["snapshot"]["tools"][path]["mark"][2] = stat.S_IFREG | 0o775
        self.assert_hold(value, "HELD_FILE_PROFILE")
        value = fixture()
        value["snapshot"]["tools"][path]["mark"][:2] = value["snapshot"]["event"]["mark"][:2]
        self.assert_hold(value, "HELD_ALIAS")

    def test_caps_and_closed_input(self):
        value = fixture()
        value["snapshot"]["private"]["git-version.stdout"] = body(b"x" * 257, st(10, 257))
        self.assert_hold(value, "HELD_FILE_EXTENT")
        value = fixture()
        value["snapshot"]["event"]["raw"] = bytearray(value["snapshot"]["event"]["raw"])
        self.assert_hold(value, "HELD_FILE_EXTENT")
        value = fixture()
        value["snapshot"]["private"]["objects.stdin"]["extra"] = True
        self.assert_hold(value, "HELD_FILE_SHAPE")

    def test_current_relation_cannot_be_bypassed(self):
        value = fixture()
        value["env"]["GITHUB_RUN_ATTEMPT"] = "2"
        self.assert_hold(value, "HELD_CURRENT_RELATION")
        value = fixture()
        value["snapshot"]["directoryNames"]["tmp"] = ("",)
        self.assert_hold(value, "HELD_DIR_NAMES")
        value = fixture()
        entry = value["snapshot"]["private"]["observer-private-receipt.json"]
        observer = route.decode(entry["raw"])
        observer["provider"]["attempt"] = True
        raw = coverage.canonical(observer)
        entry["raw"] = raw
        entry["mark"][6] = len(raw)
        self.assert_hold(value, "HELD_CURRENT_RELATION")


if __name__ == "__main__":
    print(
        "FLITZ_NATIVE_CURRENT_HELD_PURE_R2c methods=12 currentAuthority=UNASSESSED "
        "physicalAuthority=UNASSESSED scanner=NO upload=NO"
    )
    unittest.main(verbosity=2)
