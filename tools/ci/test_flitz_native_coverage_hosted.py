"""Original authored pure tests for genuine hosted admission and Git argv.
No Git, provider, event read, network, compiler, source or scanner execution.
"""

import datetime
import hashlib
import json
import os
import pathlib
import re
import stat
import sys
import types
import unittest
from pathlib import Path

# BEGIN FLITZ STATIC HOST_ADMISSION
MIB = 1024**2
RESERVE = 1024**3
MAX_PAYLOAD = 100 * MIB
MAX_CAPTURE = 128 * MIB
REPOS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha1"}
WORKFLOW = ".github/workflows/flitz-security-coverage-receipt.yml"
ACTOR = "tools/ci/flitz_native_coverage_hosted.py"
CORE = "tools/ci/flitz_security_coverage.py"
TEST_CORE = "tools/ci/test_flitz_security_coverage.py"
TEST_ACTOR = "tools/ci/test_flitz_native_coverage_hosted.py"
SOURCE_ROLES = (WORKFLOW, ACTOR, CORE, TEST_CORE, TEST_ACTOR)
GIT = pathlib.Path("/usr/bin/git")
GIT_PIN = (4640384, "08ca4d2ee4d8915e86f1faaa52603752507c57af1d16d451dec9992bc9b6d801")
PYTHON = pathlib.Path("/usr/bin/python3.12")
PYTHON_PIN = (8020928, "e50d468e8b0adfb05733f5b87b3cff34829c4a8c1aea50c865aa8bdfe4bb150f")
IMAGE = "20261129.29.1"
GIT_VERSION = "2.56.1"
PYTHON_VERSION = (3, 12, 3)
FIELD_NAMES = (
    "GITHUB_REPOSITORY",
    "GITHUB_REPOSITORY_OWNER",
    "GITHUB_REF",
    "GITHUB_REF_TYPE",
    "GITHUB_SHA",
    "GITHUB_WORKFLOW_SHA",
    "GITHUB_WORKFLOW_REF",
    "GITHUB_EVENT_NAME",
    "GITHUB_RUN_ATTEMPT",
    "GITHUB_RUN_ID",
    "GITHUB_SERVER_URL",
    "RUNNER_ENVIRONMENT",
    "RUNNER_OS",
    "RUNNER_ARCH",
    "ImageVersion",
    "FLITZ_EXPECTED_HEAD",
)
CURRENT_PHASE = "runtime"


def phase(s):
    global CURRENT_PHASE
    host_need(
        s in ("runtime", "provider", "source", "tools", "checkout", "listing", "sizes", "bodies", "reconcile", "final")
    )
    CURRENT_PHASE = s


def public_context(env, event):
    # Pure validation of the *actual* event file by main, not a way to mint
    # a real provider receipt from a synthetic test.
    host_need(
        type(env) is dict
        and set(env) == set(FIELD_NAMES)
        and all(type(v) is str and len(v) <= 4096 for v in env.values())
    )
    repo = env["GITHUB_REPOSITORY"]
    host_need(repo in REPOS and env["GITHUB_REPOSITORY_OWNER"] == "strmt7")
    host_need(
        env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env["ImageVersion"] == IMAGE
    )
    host_need(re.fullmatch(r"[0-9]{8}\.[0-9]{1,6}\.[0-9]{1,6}", env["ImageVersion"]) is not None)
    host_need(
        datetime.datetime.strptime(env["ImageVersion"][:8], "%Y%m%d").strftime("%Y%m%d") == env["ImageVersion"][:8]
    )
    head = env["GITHUB_SHA"]
    n = 40 if REPOS[repo] == "sha1" else 64
    host_need(
        re.fullmatch(r"[0-9a-f]{" + str(n) + r"}", head) is not None
        and head != "0" * n
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
    )
    host_need(type(event) is dict and type(event.get("repository")) is dict)
    r = event["repository"]
    host_need(
        r.get("full_name") == repo
        and r.get("private") is False
        and r.get("fork") is False
        and r.get("default_branch") == "main"
    )
    name = env["GITHUB_EVENT_NAME"]
    host_need(name in ("push", "workflow_dispatch"))
    if name == "push":
        host_need(
            event.get("ref") == "refs/heads/main"
            and event.get("after") == head
            and event.get("forced") is False
            and event.get("deleted") is False
            and env["FLITZ_EXPECTED_HEAD"] == ""
        )
        expected = None
    else:
        host_need(
            event.get("ref") in ("main", "refs/heads/main")
            and type(event.get("inputs")) is dict
            and set(event["inputs"]) == {"expected_head"}
            and event["inputs"]["expected_head"] == env["FLITZ_EXPECTED_HEAD"] == head
        )
        expected = head
    return {
        "repository": repo,
        "public": True,
        "ref": "refs/heads/main",
        "head": head,
        "workflowSha": head,
        "event": name,
        "attempt": 1,
        "expectedHead": expected,
        "forced": False,
        "deleted": False,
    }


def closed_git_argv(gitdir, workspace, fmt, head):
    # These are the only native Git operations. Exact trusted current commit,
    # explicit checkout, no shell, cloned repository or remote endpoint.
    host_need(
        type(gitdir) is str
        and type(workspace) is str
        and fmt in ("sha1", "sha256")
        and type(head) is str
        and re.fullmatch(r"[0-9a-f]{" + str(40 if fmt == "sha1" else 64) + r"}", head) is not None
        and head != "0" * len(head)
    )
    g = pathlib.PurePosixPath(gitdir)
    w = pathlib.PurePosixPath(workspace)
    host_need(
        g == w / ".git" and w.is_absolute() and ".." not in w.parts and "." not in w.parts and len(workspace) <= 4096
    )
    base = [str(GIT), "--git-dir=" + gitdir, "--work-tree=" + workspace, "--no-replace-objects", "--no-lazy-fetch"]
    return {
        "version": [str(GIT), "--version"],
        "format": base + ["rev-parse", "--show-object-format=storage"],
        "head": base + ["rev-parse", "--verify", "HEAD"],
        "top": base + ["rev-parse", "--show-toplevel"],
        "commit": base + ["cat-file", "commit", head],
        "listing": base + ["ls-tree", "-r", "-t", "-z", "--full-tree", head],
        "sizes": base + ["cat-file", "--batch-check"],
        "bodies": base + ["cat-file", "--batch"],
    }


def checkout_config(raw, repo, fmt):
    # This is the exact current checkout actor's small generated local config,
    # not a general Git config parser. Unknown, quoted, continued or included
    # entries HOLD before any Git process. No config value is printed.
    host_need(type(raw) is bytes and 0 < len(raw) <= 16384 and repo in REPOS and REPOS[repo] == fmt)
    s = raw.decode("ascii", "strict")
    host_need("\r" not in s and s.endswith("\n"))
    permitted = {
        "core": {
            "repositoryformatversion": {"1" if fmt == "sha256" else "0"},
            "filemode": {"true"},
            "bare": {"false"},
            "logallrefupdates": {"true"},
        },
        "extensions": {"objectformat": {"sha256"}} if fmt == "sha256" else {},
        'remote "origin"': {
            "url": {"https://github.com/" + repo, "https://github.com/" + repo + ".git"},
            "fetch": {"+refs/heads/*:refs/remotes/origin/*"},
        },
        "gc": {"auto": {"0"}},
        "advice": {"detachedhead": {"false"}},
    }
    section = None
    seen = {}
    for line in s.splitlines():
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1]
            host_need(section in permitted and section not in seen)
            seen[section] = {}
            continue
        host_need(section is not None)
        m = re.fullmatch(r"[ \t]+([A-Za-z][A-Za-z0-9]*)[ \t]*=[ \t]*([A-Za-z0-9:/+.*_-]+)", line)
        host_need(m is not None)
        key = m.group(1).lower()
        value = m.group(2)
        host_need(key in permitted[section] and key not in seen[section] and value in permitted[section][key])
        seen[section][key] = value
    host_need(
        "core" in seen
        and 'remote "origin"' in seen
        and set(seen["core"]) == set(permitted["core"])
        and set(seen['remote "origin"']) == {"url", "fetch"}
    )
    host_need(seen.get("gc") == {"auto": "0"})
    if fmt == "sha256":
        host_need(seen.get("extensions") == {"objectformat": "sha256"})
    else:
        host_need("extensions" not in seen)
    return {"core": True, "originPublic": True, "noIncludes": True, "credentialsInConfig": False, "format": fmt}


def clean_environment(home, tmp, tracking):
    host_need(
        type(home) is str
        and type(tmp) is str
        and home != tmp
        and home.startswith("/")
        and tmp.startswith("/")
        and type(tracking) is str
        and re.fullmatch(r"[A-Za-z0-9._-]{1,256}", tracking) is not None
    )
    return {
        "HOME": home,
        "TMPDIR": tmp,
        "PATH": "",
        "LC_ALL": "C",
        "LANG": "C",
        "RUNNER_TRACKING_ID": tracking,
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
        "GIT_OPTIONAL_LOCKS": "0",
        "GIT_ALLOW_PROTOCOL": "",
        "GIT_PROTOCOL_FROM_USER": "0",
    }


def decode_event(raw):
    host_need(type(raw) is bytes and 0 < len(raw) <= 2 * MIB)

    def unique(pairs):
        d = {}
        for k, v in pairs:
            host_need(k not in d)
            d[k] = v
        return d

    def nonfinite(_):
        raise ValueError("fixed event schema HOLD")

    return json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=unique, parse_constant=nonfinite)


CORE_PIN = (17469, "79deb0c2a3f77213d72b1ee85652ea8a31de5ba7fbb5cb3457f5495ad3a90c95")


def host_need(ok):
    if not ok:
        raise ValueError("fixed native coverage observer HOLD")


# END FLITZ STATIC HOST_ADMISSION


def static_section(raw, name):
    start = b"\n# BEGIN FLITZ STATIC " + name + b"\n"
    end = b"\n# END FLITZ STATIC " + name + b"\n"
    host_need(raw.count(start) == raw.count(end) == 1)
    first = raw.index(start) + len(start)
    last = raw.index(end)
    host_need(first <= last)
    body = raw[first : last + 1]
    # The qualified formatter adds exactly two layout line feeds before END.
    host_need(body.endswith(b"\n\n\n") and not body.endswith(b"\n\n\n\n"))
    return body[:-2]


def host_admission_definitions(raw):
    return static_section(raw, b"HOST_ADMISSION")


def stable_source(path, want=None):
    host_need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)

    def stamp(s):
        return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)

    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        host_need(stat.S_ISREG(a.st_mode) and a.st_nlink == 1 and 0 < a.st_size <= 1024 * 1024)
        raw = f.read(a.st_size + 1)
        z = os.fstat(f.fileno())
    c = path.lstat()
    pin = (len(raw), hashlib.sha256(raw).hexdigest())
    host_need(stamp(a) == stamp(z) == stamp(c) and len(raw) == a.st_size)
    host_need(want is None or pin == want)
    return raw, stamp(a)


def verify_projection(own, donor):
    host_need(static_section(own, b"HOST_ADMISSION") == host_admission_definitions(donor))


def projection_refusal_controls(own, donor):
    begin = b"\n# BEGIN FLITZ STATIC HOST_ADMISSION\n"
    end = b"\n# END FLITZ STATIC HOST_ADMISSION\n"
    for changed in (
        own.replace(begin, b"\n# INVALID STATIC BEGIN\n", 1),
        own.replace(end, b"\n# INVALID STATIC END\n", 1),
        own + begin,
        own.replace(begin, begin + b"# altered body\n", 1),
        own.replace(end, b"\n" + end, 1),
        own.replace(end, end[1:], 1),
    ):
        try:
            verify_projection(changed, donor)
        except ValueError:
            pass
        else:
            raise ValueError("fixed static projection negative HOLD")


M = None


def fixture(fmt="sha1", event="push", repository=None):
    repo = "strmt7/FlitzRAM" if fmt == "sha256" else "strmt7/FlitzZip"
    if repository is not None:
        repo = repository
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
    def test_exact_push_current_native_and_historical_refusal(self):
        for repo in REPOS:
            e, j, r, h = fixture(repository=repo)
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
        e, j, _, _ = fixture("sha256")
        with self.assertRaises(ValueError):
            M.public_context(e, j)

    def test_manual_both_actual_ref_shapes(self):
        for repo in REPOS:
            e, j, r, h = fixture(event="workflow_dispatch", repository=repo)
            for ref in ("main", "refs/heads/main"):
                a = M.public_context(e, j | {"ref": ref})
                self.assertEqual(a["expectedHead"], h)
        e, j, _, _ = fixture("sha256", "workflow_dispatch")
        for ref in ("main", "refs/heads/main"):
            with self.assertRaises(ValueError):
                M.public_context(e, j | {"ref": ref})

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
        e, j, r, h = fixture(event="workflow_dispatch", repository="strmt7/FlitzRAM")
        for patch in (
            {"inputs": {}},
            {"inputs": {"expected_head": "a" * 32}},
            {"inputs": {"expected_head": h, "other": "x"}},
            {"ref": "refs/tags/main"},
            {"ref": "other"},
        ):
            with self.assertRaises(ValueError):
                M.public_context(e, j | patch)
        for wrong in ("c" * 40, "b" * 64):
            with self.assertRaises(ValueError):
                M.public_context(e | {"FLITZ_EXPECTED_HEAD": wrong}, j)

    def test_literal_only_native_git_argv(self):
        # The closed argv constructor remains pure dual-format historical geometry.
        for fmt, repo in [("sha1", name) for name in REPOS] + [("sha256", "strmt7/FlitzRAM")]:
            _, _, r, h = fixture(fmt, repository=repo)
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

    def test_exact_checkout_config_current_native_and_historical_refusal(self):
        for repo in REPOS:
            fmt = "sha1"
            b = config(repo, fmt)
            self.assertEqual(
                M.checkout_config(b, repo, fmt),
                {"core": True, "originPublic": True, "noIncludes": True, "credentialsInConfig": False, "format": fmt},
            )
            self.assertTrue(
                M.checkout_config(b.replace(repo.encode(), (repo + ".git").encode()), repo, fmt)["originPublic"]
            )
        with self.assertRaises(ValueError):
            M.checkout_config(config("strmt7/FlitzRAM", "sha256"), "strmt7/FlitzRAM", "sha256")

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
    want = (47187, "ddc376e3258ad16d856c261f2466b4cc5f16963de45ed1bb52bf8afac6546843")
    own_path = Path(__file__).absolute()
    own, own_stamp = stable_source(own_path)
    raw, donor_stamp = stable_source(p, want)
    verify_projection(own, raw)
    projection_refusal_controls(own, raw)
    M = types.SimpleNamespace(
        checkout_config=checkout_config,
        clean_environment=clean_environment,
        closed_git_argv=closed_git_argv,
        decode_event=decode_event,
        public_context=public_context,
    )
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Test))
    host_need(stable_source(own_path) == (own, own_stamp) and stable_source(p, want) == (raw, donor_stamp))
    verify_projection(own, raw)
    if not result.wasSuccessful() or result.testsRun != 10:
        raise SystemExit(78)
    print(
        "FLITZ_HOSTED_NATIVE_ADMISSION_PURE_R1D cases=10 hosted=UNASSESSED git=NO scanner=NO upload=NO "
        "static_projection=YES projection_refusals=6"
    )
