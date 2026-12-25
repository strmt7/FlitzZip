"""Original shared genuine hosted native source receipt, separate from scanner.
No remote Git actions, no supplier download, no source execution, no SARIF,
no public raw path/report disclosure. Ordinary exact stock Git actor; no
kernel-level hostile-process or native network-confinement claim.
"""

import contextlib
import datetime
import hashlib
import json
import os
import pathlib
import re
import resource
import signal
import stat
import subprocess
import sys
import time
import types

MIB = 1024**2
RESERVE = 1024**3
MAX_PAYLOAD = 100 * MIB
MAX_CAPTURE = 128 * MIB
REPOS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha256"}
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
    need(
        s in ("runtime", "provider", "source", "tools", "checkout", "listing", "sizes", "bodies", "reconcile", "final")
    )
    CURRENT_PHASE = s


def public_context(env, event):
    # Pure validation of the *actual* event file by main, not a way to mint
    # a real provider receipt from a synthetic test.
    need(
        type(env) is dict
        and set(env) == set(FIELD_NAMES)
        and all(type(v) is str and len(v) <= 4096 for v in env.values())
    )
    repo = env["GITHUB_REPOSITORY"]
    need(repo in REPOS and env["GITHUB_REPOSITORY_OWNER"] == "strmt7")
    need(
        env["GITHUB_REF"] == "refs/heads/main"
        and env["GITHUB_REF_TYPE"] == "branch"
        and env["GITHUB_SERVER_URL"] == "https://github.com"
        and env["RUNNER_ENVIRONMENT"] == "github-hosted"
        and env["RUNNER_OS"] == "Linux"
        and env["RUNNER_ARCH"] == "X64"
        and env["ImageVersion"] == IMAGE
    )
    need(re.fullmatch(r"[0-9]{8}\.[0-9]{1,6}\.[0-9]{1,6}", env["ImageVersion"]) is not None)
    need(datetime.datetime.strptime(env["ImageVersion"][:8], "%Y%m%d").strftime("%Y%m%d") == env["ImageVersion"][:8])
    head = env["GITHUB_SHA"]
    n = 40 if REPOS[repo] == "sha1" else 64
    need(
        re.fullmatch(r"[0-9a-f]{" + str(n) + r"}", head) is not None
        and head != "0" * n
        and env["GITHUB_WORKFLOW_SHA"] == head
        and env["GITHUB_RUN_ATTEMPT"] == "1"
        and re.fullmatch(r"[1-9][0-9]{0,31}", env["GITHUB_RUN_ID"]) is not None
        and env["GITHUB_WORKFLOW_REF"] == repo + "/" + WORKFLOW + "@refs/heads/main"
    )
    need(type(event) is dict and type(event.get("repository")) is dict)
    r = event["repository"]
    need(
        r.get("full_name") == repo
        and r.get("private") is False
        and r.get("fork") is False
        and r.get("default_branch") == "main"
    )
    name = env["GITHUB_EVENT_NAME"]
    need(name in ("push", "workflow_dispatch"))
    if name == "push":
        need(
            event.get("ref") == "refs/heads/main"
            and event.get("after") == head
            and event.get("forced") is False
            and event.get("deleted") is False
            and env["FLITZ_EXPECTED_HEAD"] == ""
        )
        expected = None
    else:
        need(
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
    need(
        type(gitdir) is str
        and type(workspace) is str
        and fmt in ("sha1", "sha256")
        and type(head) is str
        and re.fullmatch(r"[0-9a-f]{" + str(40 if fmt == "sha1" else 64) + r"}", head) is not None
        and head != "0" * len(head)
    )
    g = pathlib.PurePosixPath(gitdir)
    w = pathlib.PurePosixPath(workspace)
    need(g == w / ".git" and w.is_absolute() and ".." not in w.parts and "." not in w.parts and len(workspace) <= 4096)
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
    need(type(raw) is bytes and 0 < len(raw) <= 16384 and repo in REPOS and REPOS[repo] == fmt)
    s = raw.decode("ascii", "strict")
    need("\r" not in s and s.endswith("\n"))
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
            need(section in permitted and section not in seen)
            seen[section] = {}
            continue
        need(section is not None)
        m = re.fullmatch(r"[ \t]+([A-Za-z][A-Za-z0-9]*)[ \t]*=[ \t]*([A-Za-z0-9:/+.*_-]+)", line)
        need(m is not None)
        key = m.group(1).lower()
        value = m.group(2)
        need(key in permitted[section] and key not in seen[section] and value in permitted[section][key])
        seen[section][key] = value
    need(
        "core" in seen
        and 'remote "origin"' in seen
        and set(seen["core"]) == set(permitted["core"])
        and set(seen['remote "origin"']) == {"url", "fetch"}
    )
    need(seen.get("gc") == {"auto": "0"})
    if fmt == "sha256":
        need(seen.get("extensions") == {"objectformat": "sha256"})
    else:
        need("extensions" not in seen)
    return {"core": True, "originPublic": True, "noIncludes": True, "credentialsInConfig": False, "format": fmt}


def clean_environment(home, tmp, tracking):
    need(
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
    need(type(raw) is bytes and 0 < len(raw) <= 2 * MIB)

    def unique(pairs):
        d = {}
        for k, v in pairs:
            need(k not in d)
            d[k] = v
        return d

    def nonfinite(_):
        raise ValueError("fixed event schema HOLD")

    return json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=unique, parse_constant=nonfinite)


CORE_PIN = (17471, "e5b42e9d781ad35b0fba3fa9285121875d368350692b5ec56867b19cefc4e668")


def need(ok):
    if not ok:
        raise ValueError("fixed native coverage observer HOLD")


def stamp(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def canon(p):
    need(p.is_absolute() and p.resolve(strict=True) == p and not p.is_symlink())


def stable(p, cap, want=None, data=False):
    canon(p)
    fd = os.open(p, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        need(stat.S_ISREG(a.st_mode) and a.st_nlink == 1 and 0 <= a.st_size <= cap)
        h = hashlib.sha256()
        n = 0
        out = bytearray()
        while True:
            b = f.read(MIB)
            if not b:
                break
            n += len(b)
            need(n <= a.st_size)
            h.update(b)
            if data:
                out.extend(b)
        z = os.fstat(f.fileno())
    c = p.lstat()
    need(stamp(a) == stamp(z) == stamp(c) and n == a.st_size)
    pin = (n, h.hexdigest())
    need(want is None or pin == tuple(want))
    return (bytes(out) if data else None), pin, stamp(a)


def private(p, b):
    with p.open("xb") as f:
        need(f.write(b) == len(b))
        f.flush()
        os.fsync(f.fileno())
    return stable(p, len(b), data=False)[1]


def write_json(p, value):
    return private(
        p, (json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii")
    )


def load_exact(p, pin, name):
    raw, got, before = stable(p, pin[0], pin, data=True)
    need(got == tuple(pin))
    m = types.ModuleType(name)
    m.__file__ = str(p)
    exec(compile(raw, str(p), "exec", dont_inherit=True, optimize=0), m.__dict__)
    need(stable(p, pin[0], pin)[2] == before)
    return m


def observer(work, records, tag, args, env, cap, stdin=None, small=False):
    need(re.fullmatch(r"[a-z0-9-]+", tag) is not None and len(records) < 20 and 0 <= cap <= 128 * MIB)
    out, err = work / (tag + ".stdout"), work / (tag + ".stderr")
    p = None
    rc = None
    why = None
    retired = False
    issues = []
    started = time.monotonic()
    pins = None
    input_before = None

    def child_setup():
        resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
        resource.setrlimit(resource.RLIMIT_CPU, (60, 60))
        resource.setrlimit(resource.RLIMIT_AS, (2 * 1024**3, 2 * 1024**3))
        resource.setrlimit(resource.RLIMIT_FSIZE, (128 * MIB, 128 * MIB))

    def hold(reason):
        records.append(
            {
                "label": tag,
                "argv": args,
                "pid": None if p is None else p.pid,
                "rc": rc,
                "reason": reason,
                "issues": issues,
                "retired": retired,
                "stdout": "UNASSESSED",
                "stderr": "UNASSESSED",
            }
        )
        write_json(work / ("hold-" + tag + ".json"), records[-1])
        raise ValueError("native Git original child HOLD; no successor")

    try:
        with contextlib.ExitStack() as stack:
            if stdin is not None:
                _, ip, si = stable(stdin, 2 * MIB)
                input_before = (ip, si)
                inp = stack.enter_context(os.fdopen(os.open(stdin, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb"))
                if stamp(os.fstat(inp.fileno())) != si:
                    hold("stdin-fd-custody")
            else:
                inp = subprocess.DEVNULL
            of = stack.enter_context(out.open("xb"))
            ef = stack.enter_context(err.open("xb"))
            initial = [os.fstat(x.fileno()) for x in (of, ef)]
            try:
                p = subprocess.Popen(
                    args,
                    cwd=work,
                    env=env,
                    stdin=inp,
                    stdout=of,
                    stderr=ef,
                    close_fds=True,
                    start_new_session=True,
                    preexec_fn=child_setup,
                )
            except (OSError, ValueError, subprocess.SubprocessError) as e:
                why = "launch-unconfirmed"
                issues.append(type(e).__name__)
            if p is not None:
                while True:
                    try:
                        rc = p.wait(timeout=0.25)
                        break
                    except subprocess.TimeoutExpired:
                        try:
                            if (
                                time.monotonic() - started <= 90
                                and out.stat().st_size <= cap
                                and err.stat().st_size <= 65536
                            ):
                                continue
                            why = "time-or-stream-cap"
                        except OSError as e:
                            why = "stream-observation-unconfirmed"
                            issues.append(type(e).__name__)
                    except (OSError, ValueError, subprocess.SubprocessError) as e:
                        why = "wait-unconfirmed"
                        issues.append(type(e).__name__)
                    try:
                        rc = p.poll()
                    except (OSError, ValueError, subprocess.SubprocessError) as e:
                        rc = None
                        issues.append("poll:" + type(e).__name__)
                    else:
                        if rc is None:
                            try:
                                os.killpg(p.pid, signal.SIGKILL)
                            except ProcessLookupError:
                                issues.append("original-group-absent")
                            except OSError as e:
                                issues.append("signal:" + type(e).__name__)
                            try:
                                rc = p.wait(timeout=10)
                            except (OSError, ValueError, subprocess.SubprocessError) as e:
                                rc = None
                                issues.append("retirement:" + type(e).__name__)
                    break
                if type(rc) is int:
                    try:
                        os.killpg(p.pid, 0)
                    except ProcessLookupError:
                        retired = True
                    except OSError as e:
                        issues.append("group-query:" + type(e).__name__)
                    else:
                        issues.append("group-still-present")
            if why is not None or not retired or type(rc) is not int or issues:
                hold(why or "retirement-unconfirmed")
            last = [os.fstat(x.fileno()) for x in (of, ef)]
            if not (
                all(stat.S_ISREG(x.st_mode) for x in last)
                and len({(x.st_dev, x.st_ino) for x in last}) == 2
                and all((a.st_dev, a.st_ino) == (b.st_dev, b.st_ino) for a, b in zip(initial, last, strict=True))
            ):
                hold("retired-fd-custody")
            if stdin is not None and stamp(os.fstat(inp.fileno())) != input_before[1]:
                hold("retired-stdin-fd-custody")
            pins = [stamp(x) for x in last]
    except (OSError, subprocess.SubprocessError) as e:
        issues.append(type(e).__name__)
        hold(why or "fd-custody")
    if pins is None:
        hold("fd-custody")
    try:
        ob, oi, os_ = stable(out, cap, data=small)
        eb, ei, es = stable(err, 65536, data=True)
        need([os_, es] == pins)
        if stdin is not None:
            _, ip, si = stable(stdin, 2 * MIB, input_before[0])
            need((ip, si) == input_before)
    except (OSError, ValueError) as e:
        issues.append(type(e).__name__)
        hold("retired-stream-custody")
    row = {
        "label": tag,
        "argv": args,
        "pid": p.pid,
        "rc": rc,
        "reason": "natural",
        "issues": [],
        "retired": True,
        "stdout": oi,
        "stderr": ei,
        "stdoutStamp": os_,
        "stderrStamp": es,
        "stdin": None if stdin is None else input_before[0],
    }
    records.append(row)
    write_json(work / ("receipt-" + tag + ".json"), row)
    need(rc == 0 and eb == b"")
    return ob, out, oi


def read_objects(module, fmt, expected, body_path, body_pin):
    # Pre-admitted exact advertised sizes and order; never read more than the
    # already retired private capture. Native hash checked by pure core.
    canon(body_path)
    a = body_path.lstat()
    need(stat.S_ISREG(a.st_mode) and a.st_size == body_pin[0])
    f = os.fdopen(os.open(body_path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb")
    if stamp(os.fstat(f.fileno())) != stamp(a):
        f.close()
        raise ValueError("retired batch input HOLD")
    seen = []
    all_done = False

    def reader(h):
        k = len(seen)
        need(k < len(expected) and expected[k][0] == h)
        size = expected[k][1]
        header = (h + " blob " + str(size) + "\n").encode("ascii")
        need(f.read(len(header)) == header)
        seen.append(h)

        def chunks():
            remain = size
            while remain:
                n = min(MIB, remain)
                b = f.read(n)
                need(len(b) == n)
                remain -= n
                yield b
            need(f.read(1) == b"\n")

        return size, chunks()

    def finish():
        nonlocal all_done
        need(
            seen == [x[0] for x in expected]
            and f.read(1) == b""
            and stamp(os.fstat(f.fileno())) == stamp(a)
            and stamp(body_path.lstat()) == stamp(a)
        )
        f.close()
        stable(body_path, body_pin[0], body_pin)
        all_done = True

    return reader, finish, f


def main():
    phase("runtime")
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
        and sys.version_info[:3] == PYTHON_VERSION
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
        and os.geteuid() != 0
        and len(sys.argv) == 1
        and pathlib.Path("/proc/self/exe").resolve(strict=True) == PYTHON
    )
    phase("provider")
    e = {k: os.environ.get(k, "") for k in FIELD_NAMES}
    workspace = pathlib.Path(os.environ["GITHUB_WORKSPACE"])
    temporary = pathlib.Path(os.environ["RUNNER_TEMP"])
    event_path = pathlib.Path(os.environ["GITHUB_EVENT_PATH"])
    for q in (workspace, temporary, event_path):
        canon(q)
    need(
        workspace.is_dir()
        and temporary.is_dir()
        and not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and event_path.is_relative_to(temporary)
        and workspace.stat().st_uid == os.geteuid()
    )
    event_raw, event_pin, event_stamp = stable(event_path, 2 * MIB, data=True)
    event = public_context(e, decode_event(event_raw))
    repo = event["repository"]
    fmt = REPOS[repo]
    head = event["head"]
    phase("source")
    actor = pathlib.Path(__file__).absolute()
    need(actor == workspace / ACTOR and actor.resolve(strict=True) == actor)
    source_before = {p: stable(workspace / p, 64 * MIB)[1:] for p in SOURCE_ROLES}
    module = load_exact(workspace / CORE, CORE_PIN, "flitz_exact_coverage_core")
    need(module.snapshot_admission(event)["head"] == head)
    phase("tools")
    protected = {str(x): stable(x, pin[0], pin)[2] for x, pin in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN))}
    need(
        all(x.stat().st_uid == 0 and not x.stat().st_mode & 0o022 and not os.access(x, os.W_OK) for x in (GIT, PYTHON))
    )
    phase("checkout")
    gitdir = workspace / ".git"
    canon(gitdir)
    need(gitdir.is_dir() and gitdir.stat().st_uid == os.geteuid())
    need(
        not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        )
    )
    config_raw, config_pin, config_stamp = stable(gitdir / "config", 16384, data=True)
    config_shape = checkout_config(config_raw, repo, fmt)
    commands = closed_git_argv(str(gitdir), str(workspace), fmt, head)
    need(os.statvfs(temporary).f_bavail * os.statvfs(temporary).f_frsize >= RESERVE + MAX_CAPTURE + 16 * MIB)
    os.umask(0o077)
    work = temporary / ("flitz-native-source-receipt-" + e["GITHUB_RUN_ID"])
    need(not os.path.lexists(work))
    work.mkdir(mode=0o700)
    home = work / "home"
    home.mkdir(mode=0o700)
    tmp = work / "tmp"
    tmp.mkdir(mode=0o700)
    env = clean_environment(str(home), str(tmp), os.environ["RUNNER_TRACKING_ID"])
    records = []

    def run(label, which, cap, stdin=None, small=True):
        return observer(work, records, label, commands[which], env, cap, stdin, small)

    need(run("git-version", "version", 256)[0] == ("git version " + GIT_VERSION + "\n").encode())

    def checkout(which):
        need(run(which + "-format", "format", 32)[0] == fmt.encode() + b"\n")
        need(run(which + "-head", "head", 128)[0] == head.encode() + b"\n")
        need(run(which + "-top", "top", 4096)[0] == str(workspace).encode() + b"\n")

    checkout("before")
    phase("listing")
    commit = run("commit", "commit", 2 * MIB)[0]
    tree = module.commit_tree(fmt, head, commit)
    listing = run("listing", "listing", module.MAX_ROSTER_BYTES)[0]
    rows = module.parse_listing(fmt, listing)
    module.verify_native_trees(fmt, tree, rows)
    ids = list(dict.fromkeys(h for _, (_, kind, h) in sorted(rows.items()) if kind == b"blob"))
    need(0 < len(ids) <= module.MAX_ROWS and all(module.oid(fmt, h) for h in ids))
    raw = b"".join(h.encode() + b"\n" for h in ids)
    request = work / "objects.stdin"
    request_pin = private(request, raw)
    phase("sizes")
    check = run("batch-check", "sizes", 2 * MIB, request)[0]
    expected = []
    lines = check.splitlines()
    need(len(lines) == len(ids) and check.endswith(b"\n"))
    for h, line in zip(ids, lines, strict=True):
        match = re.fullmatch(re.escape(h.encode()) + b" blob (0|[1-9][0-9]{0,8})", line)
        need(match is not None)
        n = int(match.group(1))
        need(n <= module.MAX_BLOB)
        expected.append((h, n))
    total = sum(n for _, n in expected)
    need(0 <= total <= MAX_PAYLOAD and total <= module.MAX_UNIQUE_BYTES)
    extent = sum(len((h + " blob " + str(n) + "\n").encode()) + n + 1 for h, n in expected)
    need(
        extent <= MAX_CAPTURE
        and os.statvfs(temporary).f_bavail * os.statvfs(temporary).f_frsize >= RESERVE + extent + 8 * MIB
    )
    phase("bodies")
    _, bodypath, bodypin = run("batch", "bodies", extent, request, False)
    need(bodypin[0] == extent and stable(request, len(raw), request_pin, True)[0] == raw)
    reader, finish, f = read_objects(module, fmt, expected, bodypath, bodypin)
    try:
        census = module.census(event, commit, listing, reader)
        finish()
    finally:
        if not f.closed:
            f.close()
    phase("reconcile")
    need(
        census["head"] == head
        and census["tree"] == tree
        and census["uniqueBlobs"] == len(ids)
        and census["uniqueBytes"] == total
    )
    mat = {x["path"]: x for x in census["rows"]}
    for p in SOURCE_ROLES:
        b, pi, st = stable(workspace / p, 64 * MIB, data=True)
        x = mat[p]
        need(
            x["mode"] == "100644"
            and (x["bytes"], x["sha256"]) == pi
            and module.native(fmt, "blob", b) == x["native"]
            and source_before[p] == (pi, st)
        )
    coverage = module.coverage(census, None)
    need(
        coverage["state"] == "UNASSESSED_NOT_ENROLLED"
        and coverage["findings"] is None
        and coverage["repositoryCoverage"] == "UNASSESSED"
        and coverage["uploadAuthorized"] is False
    )
    checkout("after")
    phase("final")
    need(
        len(records) == 11
        and all(stable(x, pin[0], pin)[2] == protected[str(x)] for x, pin in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN)))
    )
    need(
        stable(event_path, len(event_raw), event_pin, True)[2] == event_stamp
        and event_raw == stable(event_path, len(event_raw), event_pin, True)[0]
    )
    need(public_context({k: os.environ.get(k, "") for k in FIELD_NAMES}, decode_event(event_raw)) == event)
    need(
        not any(
            os.path.lexists(gitdir / x)
            for x in ("objects/info/alternates", "objects/info/http-alternates", "commondir", "info/grafts")
        )
    )
    config_last, last_pin, last_stamp = stable(gitdir / "config", 16384, config_pin, True)
    need(
        config_last == config_raw
        and last_pin == config_pin
        and last_stamp == config_stamp
        and checkout_config(config_last, repo, fmt) == config_shape
    )
    need(
        all(stable(workspace / p, 64 * MIB)[1:] == source_before[p] for p in SOURCE_ROLES)
        and not list(home.iterdir())
        and not list(tmp.iterdir())
    )
    provider = {
        "origin": "HOSTED_CURRENT_EVENT",
        "provider": "github-hosted",
        "os": "Linux",
        "arch": "X64",
        "image": IMAGE,
        "git": GIT_VERSION,
        "python": ".".join(str(x) for x in PYTHON_VERSION),
        "run": e["GITHUB_RUN_ID"],
        "attempt": 1,
        "event": event["event"],
        "workflowSha": head,
        "kernelEgress": "UNASSESSED",
        "gitTransportRequested": "NO",
    }
    write_json(work / "native-private-census.json", census)
    write_json(work / "coverage-private-status.json", coverage)
    write_json(
        work / "observer-private-receipt.json",
        {
            "provider": provider,
            "eventEvidence": {"bytes": event_pin[0], "sha256": event_pin[1]},
            "eventAdmission": event,
            "checkoutConfig": {"identity": config_pin, "shape": config_shape},
            "source": source_before,
            "tools": {str(x): pin for x, pin in ((GIT, GIT_PIN), (PYTHON, PYTHON_PIN))},
            "children": records,
            "census": module.public_census(census),
            "coverage": coverage,
            "scanner": "NO",
            "upload": "NO",
        },
    )
    aggregate = module.public_census(census) | {
        "sourceOrigin": "HOSTED_CURRENT_EVENT",
        "provider": provider,
        "coverageState": coverage["state"],
        "findings": None,
    }
    print(json.dumps(aggregate, sort_keys=True, separators=(",", ":")), flush=True)
    print(
        "FLITZ_NATIVE_HOSTED_SOURCE_RECEIPT_R1 state=OBSERVED_CURRENT_EVENT children=11 "
        "source=COMPLETE_EXACT_HEAD analyzer=UNASSESSED scanner=NO upload=NO",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception:
        print(
            "FLITZ_NATIVE_HOSTED_SOURCE_RECEIPT_R1 state=HOLD phase="
            + CURRENT_PHASE
            + " analyzer=UNASSESSED scanner=NO upload=NO",
            flush=True,
        )
        raise SystemExit(78) from None
