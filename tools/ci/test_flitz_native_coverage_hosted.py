"""Original authored pure tests for genuine hosted admission and Git argv.
No Git, provider, event read, network, compiler, source or scanner execution.
"""

import hashlib
import json
import sys
import types
import unittest
from pathlib import Path

M = None


def fixture(fmt="sha1", event="push"):
    repo = "strmt7/FlitzRAM" if fmt == "sha256" else "strmt7/FlitzZip"
    head = "a" * 64 if fmt == "sha256" else "b" * 40
    e = {
        "GITHUB_REPOSITORY": repo,
        "GITHUB_REPOSITORY_OWNER": "strmt7",
        "GITHUB_REF": "refs/heads/main",
        "GITHUB_REF_TYPE": "branch",
        "GITHUB_SHA": head,
        "GITHUB_WORKFLOW_SHA": head,
        "GITHUB_WORKFLOW_REF": repo + "/.github/workflows/flitz-security-coverage-receipt.yml@refs/heads/main",
        "GITHUB_EVENT_NAME": event,
        "GITHUB_RUN_ATTEMPT": "1",
        "GITHUB_RUN_ID": "12",
        "GITHUB_SERVER_URL": "https://github.com",
        "RUNNER_ENVIRONMENT": "github-hosted",
        "RUNNER_OS": "Linux",
        "RUNNER_ARCH": "X64",
        "ImageVersion": "20261129.29.1",
        "FLITZ_EXPECTED_HEAD": head if event == "workflow_dispatch" else "",
    }
    r = {"full_name": repo, "private": False, "fork": False, "default_branch": "main"}
    j = {"repository": r, "ref": "refs/heads/main"}
    if event == "push":
        j.update(after=head, forced=False, deleted=False)
    else:
        j["inputs"] = {"expected_head": head}
    return e, j, repo, head


def config(repo, fmt):
    text = (
        "[core]\n\trepositoryformatversion = "
        + ("1" if fmt == "sha256" else "0")
        + "\n\tfilemode = true\n\tbare = false\n\tlogallrefupdates = true\n"
    )
    if fmt == "sha256":
        text += "[extensions]\n\tobjectformat = sha256\n"
    text += (
        '[remote "origin"]\n\turl = https://github.com/'
        + repo
        + "\n\tfetch = +refs/heads/*:refs/remotes/origin/*\n[gc]\n\tauto = 0\n"
    )
    return text.encode("ascii")


class Test(unittest.TestCase):
    def test_exact_push_both_native_formats(self):
        for fmt in ("sha1", "sha256"):
            e, j, r, h = fixture(fmt)
            a = M.public_context(e, j)
            self.assertEqual(
                a,
                {
                    "repository": r,
                    "public": True,
                    "ref": "refs/heads/main",
                    "head": h,
                    "workflowSha": h,
                    "event": "push",
                    "attempt": 1,
                    "expectedHead": None,
                    "forced": False,
                    "deleted": False,
                },
            )

    def test_manual_both_actual_ref_shapes(self):
        for fmt in ("sha1", "sha256"):
            e, j, r, h = fixture(fmt, "workflow_dispatch")
            for ref in ("main", "refs/heads/main"):
                a = M.public_context(e, j | {"ref": ref})
                self.assertEqual(a["expectedHead"], h)

    def test_provider_owner_attempt_scope_refuse(self):
        e, j, r, h = fixture()
        for patch in (
            {"RUNNER_ENVIRONMENT": "self-hosted"},
            {"RUNNER_OS": "Windows"},
            {"RUNNER_ARCH": "ARM64"},
            {"GITHUB_REPOSITORY_OWNER": "other"},
            {"GITHUB_REPOSITORY": "strmt7/Other"},
            {"GITHUB_RUN_ATTEMPT": "2"},
            {"GITHUB_RUN_ID": "0"},
            {"ImageVersion": "20261201.1.1"},
            {"GITHUB_REF": "refs/heads/other"},
            {"GITHUB_REF_TYPE": "tag"},
            {"GITHUB_EVENT_NAME": "pull_request"},
            {"GITHUB_SERVER_URL": "https://enterprise.invalid"},
            {"GITHUB_WORKFLOW_REF": r + "/other@refs/heads/main"},
            {"GITHUB_WORKFLOW_SHA": "c" * 40},
            {"GITHUB_SHA": "0" * 40},
            {"FLITZ_EXPECTED_HEAD": h},
            {"extra": "bad"},
        ):
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                M.public_context(e | patch, j)

    def test_public_event_mutation_and_wrong_repo_refuse(self):
        e, j, r, h = fixture()
        for rp in (
            {"private": True},
            {"private": 0},
            {"fork": True},
            {"full_name": "strmt7/Other"},
            {"default_branch": "other"},
        ):
            with self.assertRaises(ValueError):
                M.public_context(e, j | {"repository": j["repository"] | rp})
        for patch in (
            {"ref": "main"},
            {"ref": "refs/heads/other"},
            {"after": "c" * 40},
            {"deleted": True},
            {"forced": True},
            {"forced": 0},
        ):
            with self.assertRaises(ValueError):
                M.public_context(e, j | patch)

    def test_manual_no_synthetic_provider_or_wrong_expected(self):
        e, j, r, h = fixture("sha256", "workflow_dispatch")
        for patch in (
            {"inputs": {}},
            {"inputs": {"expected_head": "a" * 32}},
            {"inputs": {"expected_head": h, "other": "x"}},
            {"ref": "refs/tags/main"},
            {"ref": "other"},
        ):
            with self.assertRaises(ValueError):
                M.public_context(e, j | patch)
        with self.assertRaises(ValueError):
            M.public_context(e | {"FLITZ_EXPECTED_HEAD": "b" * 64}, j)

    def test_literal_only_native_git_argv(self):
        for fmt in ("sha1", "sha256"):
            _, _, r, h = fixture(fmt)
            root = "/home/runner/work/" + r.split("/")[-1] + "/" + r.split("/")[-1]
            a = M.closed_git_argv(root + "/.git", root, fmt, h)
            self.assertEqual(set(a), {"version", "format", "head", "top", "commit", "listing", "sizes", "bodies"})
            self.assertEqual(a["version"], ["/usr/bin/git", "--version"])
            base = [
                "/usr/bin/git",
                "--git-dir=" + root + "/.git",
                "--work-tree=" + root,
                "--no-replace-objects",
                "--no-lazy-fetch",
            ]
            self.assertEqual(a["bodies"], base + ["cat-file", "--batch"])
            self.assertEqual(a["sizes"], base + ["cat-file", "--batch-check"])
            self.assertEqual(a["commit"], base + ["cat-file", "commit", h])
            self.assertEqual(a["listing"], base + ["ls-tree", "-r", "-t", "-z", "--full-tree", h])
            self.assertTrue(
                all(
                    x[0] == "/usr/bin/git" and not set(x).intersection({"fetch", "clone", "push", "ls-remote"})
                    for x in a.values()
                )
            )
            with self.assertRaises(ValueError):
                M.closed_git_argv(root + "/other.git", root, fmt, h)
            with self.assertRaises(ValueError):
                M.closed_git_argv(root + "/.git", root, fmt, "0" * len(h))

    def test_clean_child_environment_no_transport_or_token(self):
        e = M.clean_environment("/private/home", "/private/tmp", "github_123")
        self.assertEqual(e["GIT_ALLOW_PROTOCOL"], "")
        self.assertEqual(e["GIT_NO_LAZY_FETCH"], "1")
        self.assertEqual(e["GIT_NO_REPLACE_OBJECTS"], "1")
        self.assertEqual(e["GIT_CONFIG_GLOBAL"], "/dev/null")
        self.assertEqual(e["PATH"], "")
        self.assertEqual(e["GIT_TERMINAL_PROMPT"], "0")
        self.assertFalse(any("TOKEN" in x or "PROXY" in x or "SECRET" in x for x in e))
        with self.assertRaises(ValueError):
            M.clean_environment("/private", "/private", "github_123")

    def test_exact_checkout_config_both_formats(self):
        for fmt in ("sha1", "sha256"):
            _, _, repo, _ = fixture(fmt)
            b = config(repo, fmt)
            self.assertEqual(
                M.checkout_config(b, repo, fmt),
                {"core": True, "originPublic": True, "noIncludes": True, "credentialsInConfig": False, "format": fmt},
            )
            self.assertTrue(
                M.checkout_config(
                    b.replace(b"/FlitzRAM", b"/FlitzRAM.git").replace(b"/FlitzZip", b"/FlitzZip.git"), repo, fmt
                )["originPublic"]
            )

    def test_checkout_config_no_extra_auth_include_or_worktree(self):
        _, _, r, _ = fixture()
        b = config(r, "sha1")
        for bad in (
            b + b"[include]\n\tpath = /foreign\n",
            b + b'[includeIf "gitdir:/private"]\n\tpath = /private/credentials.config\n',
            b + b'[http "https://github.com/"]\n\textraheader = Authorization: Basic local\n',
            b + b"[credential]\n\thelper = external\n",
            b.replace(b"\tbare = false", b"\tbare = true"),
            b.replace(b"\tbare = false", b"\tbare = false\n\tworktree = /foreign"),
            b.replace(b"https://github.com/", b"https://credential@github.com/"),
            b.replace(b"\tfilemode = true", b"\tfilemode = true\n\tfilemode = true"),
            b.replace(b"\tauto = 0", b"\tauto = 1"),
            b.replace(b"\tlogallrefupdates = true\n", b""),
            b.replace(b"\turl = ", b'\turl = "'),
            b + b"[extensions]\n\tobjectformat = sha256\n",
        ):
            with self.subTest(size=len(bad)), self.assertRaises(ValueError):
                M.checkout_config(bad, r, "sha1")

    def test_raw_event_json_duplicate_and_nonfinite_refuse(self):
        e, j, _, _ = fixture()
        self.assertEqual(M.decode_event(json.dumps(j).encode()), j)
        for b in (b"", b'{"repository":{},"repository":{}}', b'{"x":NaN}', b'{"x":1e309,"x":1}'):
            with self.assertRaises(ValueError):
                M.decode_event(b)


if __name__ == "__main__":
    assert (
        len(sys.argv) == 2
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
    )
    p = Path(sys.argv[1])
    assert p.resolve(strict=True) == p and p.name == "flitz_native_coverage_hosted.py"
    want = (28351, "25335932c6678a93a2c5588c968ee49eb2df4a0dcf42731a305009545f38626a")
    assert p.stat().st_size == want[0]
    raw = p.read_bytes()
    assert (len(raw), hashlib.sha256(raw).hexdigest()) == want
    M = types.ModuleType("exact_hosted_coverage_actor")
    M.__file__ = str(p)
    exec(compile(raw, str(p), "exec", dont_inherit=True, optimize=0), M.__dict__)
    assert p.resolve(strict=True) == p and p.stat().st_size == want[0] and p.read_bytes() == raw
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Test))
    if not result.wasSuccessful() or result.testsRun != 10:
        raise SystemExit(78)
    print("FLITZ_HOSTED_NATIVE_ADMISSION_PURE_R1D cases=10 hosted=UNASSESSED git=NO scanner=NO upload=NO")
