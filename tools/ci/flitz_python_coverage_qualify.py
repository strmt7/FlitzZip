"""Hosted, no-install qualification of the pure coverage.py wheel.

This qualification executes only fixed invented fixtures, and never uploads
coverage or claims project coverage. A failed identity, signature, source,
process, profile or output gate stops before any subsequent stage.
"""

from __future__ import annotations

import base64
import csv
import hashlib
import io
import json
import os
import re
import resource
import signal
import stat
import subprocess
import sys
import tempfile
import time
import urllib.request
import zipfile
from datetime import UTC, datetime
from pathlib import Path

NAME = "coverage-7.18.1-py3-none-any.whl"
WHEEL_SHA = "486a562b751ef2c6126841d18bfdea0b74ad499ddebf2ed9b0ed229102f85610"
WHEEL_URL = (
    "https://files.pythonhosted.org/packages/e4/2d/27ee839feb643c61e1c836a1f259e7e8189368a27dfdd10729c4c1d8296e/" + NAME
)
PROV_URL = "https://pypi.org/integrity/coverage/7.18.1/" + NAME + "/provenance"
PROV_SHA = "41f335e60dedd7393f93475ecd35e1f7e43686d70b5aed2dd1d04fd7c109f07b"
BUNDLE_SHA = "f42d4c053a30b70c02c9310eae28fba9b2445cb215746cfbf403e7821e5c9cbd"
SOURCE = "5e23de7c3db27eaead6e140f96b8f6e6d4a3c6c7"
CERT = "https://github.com/coveragepy/coveragepy/.github/workflows/publish.yml@refs/heads/main"
ISSUER = "https://token.actions.githubusercontent.com"
PREDICATE = "https://docs.pypi.org/attestations/publish/v1"
# GitHub runner exports these exact case-sensitive names, not uppercase aliases.
IMAGE_OS_ENV = "ImageOS"
IMAGE_VERSION_ENV = "ImageVersion"
PINS = {
    "flitz_python_coverage_projection.py": (9372, "c2e20d9bef89818d633c6e0a69213d5446b461827017a38b0ee4bbf5132de4fe"),
    "test_flitz_python_coverage_projection.py": (
        7615,
        "0733a36311f3458f160bb7e8df790ebe10b2d009ed783779511b95940a747969",
    ),
    "flitz_python_coverage_observe.py": (6630, "0728d0d6fcea554f9b52697d5f98ed191408e24db0d5754ba2a242d2bc4e27a2"),
    "test_flitz_python_coverage_neutral.py": (7912, "e40ffdbfb02fa4bf1e83c1e1e57e0a58022247e4f51a2d0aad661cc3f67eb869"),
}


class Hold(RuntimeError):
    pass


def need(ok: bool, label: str) -> None:
    if not ok:
        raise Hold(label)


def sha(raw: bytes) -> str:
    return hashlib.sha256(raw).hexdigest()


def strict_json(raw: bytes):
    def pairs(xs):
        d = {}
        for k, v in xs:
            need(k not in d, "duplicate-json")
            d[k] = v
        return d

    need(0 < len(raw) <= 1024 * 1024, "json-size")
    return json.loads(raw.decode("utf-8"), object_pairs_hook=pairs)


def exact_file(path: Path, size: int, digest: str) -> bytes:
    before = path.lstat()
    need(stat.S_ISREG(before.st_mode) and before.st_nlink == 1 and before.st_size == size, "file-shape")
    mark = (
        before.st_dev,
        before.st_ino,
        before.st_mode,
        before.st_nlink,
        before.st_size,
        before.st_mtime_ns,
        before.st_ctime_ns,
    )
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)

    def held_mark():
        st = os.fstat(fd)
        return (st.st_dev, st.st_ino, st.st_mode, st.st_nlink, st.st_size, st.st_mtime_ns, st.st_ctime_ns)

    def held_read():
        chunks = []
        remaining = size
        while remaining:
            part = os.read(fd, min(65536, remaining))
            need(bool(part), "file-short")
            chunks.append(part)
            remaining -= len(part)
        need(os.read(fd, 1) == b"" and held_mark() == mark, "file-mark")
        return b"".join(chunks)

    try:
        need(held_mark() == mark, "file-mark")
        raw = held_read()
        os.lseek(fd, 0, os.SEEK_SET)
        need(held_read() == raw, "file-repeat")
    finally:
        os.close(fd)
    after = path.lstat()
    need(
        mark
        == (
            after.st_dev,
            after.st_ino,
            after.st_mode,
            after.st_nlink,
            after.st_size,
            after.st_mtime_ns,
            after.st_ctime_ns,
        )
        and sha(raw) == digest,
        "file-pin",
    )
    return raw


def exclusive(path: Path, raw: bytes) -> None:
    with path.open("xb") as stream:
        stream.write(raw)
    path.chmod(0o400)


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise Hold("download-redirect")


def acquire(url: str, out: Path, extent: int, digest: str) -> bytes:
    request = urllib.request.Request(
        url, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-coverage-qualification"}
    )
    deadline = time.monotonic() + 40
    with urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect()).open(
        request, timeout=10
    ) as response:
        need(
            response.geturl() == url
            and response.status == 200
            and response.headers.get("Content-Encoding", "identity") == "identity",
            "download-origin",
        )
        parts = []
        remaining = extent
        while remaining:
            need(time.monotonic() < deadline, "download-deadline")
            part = response.read(min(remaining, 65536))
            need(bool(part), "download-short")
            parts.append(part)
            remaining -= len(part)
        need(time.monotonic() < deadline and response.read(1) == b"" and time.monotonic() < deadline, "download-eof")
        raw = b"".join(parts)
        need(len(raw) == extent and sha(raw) == digest, "download-pin")
    exclusive(out, raw)
    return exact_file(out, extent, digest)


def bundle_from_pep740(raw: bytes) -> bytes:
    p = strict_json(raw)
    need(type(p) is dict and p.get("version") == 1 and len(p.get("attestation_bundles", [])) == 1, "provenance")
    b = p["attestation_bundles"][0]
    need(
        b["publisher"]
        == {"environment": "pypi", "kind": "GitHub", "repository": "coveragepy/coveragepy", "workflow": "publish.yml"}
        and len(b["attestations"]) == 1,
        "publisher",
    )
    a = b["attestations"][0]
    need(a["version"] == 1 and len(a["verification_material"]["transparency_entries"]) == 1, "attestation")
    env = a["envelope"]
    material = a["verification_material"]
    statement = strict_json(base64.b64decode(env["statement"], validate=True))
    need(
        statement["predicateType"] == PREDICATE
        and statement["subject"] == [{"name": NAME, "digest": {"sha256": WHEEL_SHA}}],
        "statement",
    )
    converted = {
        "mediaType": "application/vnd.dev.sigstore.bundle.v0.3+json",
        "verificationMaterial": {
            "certificate": {"rawBytes": material["certificate"]},
            "tlogEntries": material["transparency_entries"],
        },
        "dsseEnvelope": {
            "payload": env["statement"],
            "payloadType": "application/vnd.in-toto+json",
            "signatures": [{"keyid": "", "sig": env["signature"]}],
        },
    }
    out = (json.dumps(converted, separators=(",", ":")) + "\n").encode("utf-8")
    need(len(out) == 9553 and sha(out) == BUNDLE_SHA, "converted-bundle")
    return out


def inert_wheel(raw: bytes) -> None:
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        info = archive.infolist()
        need(len(info) == 61 and len({i.filename for i in info}) == 61, "wheel-roster")
        contents = {}
        total = 0
        for i in info:
            name = i.filename
            need(
                name == "a1_coverage.pth" or name.startswith(("coverage/", "coverage-7.18.1.dist-info/")), "member-root"
            )
            need(
                all(part and part not in (".", "..") for part in name.split("/"))
                and name.isascii()
                and not any(c in name for c in ("\\", ":"))
                and not stat.S_ISLNK(i.external_attr >> 16),
                "member-path",
            )
            need(
                not i.flag_bits & 1
                and i.compress_type in (0, 8)
                and 0 <= i.file_size <= 512 * 1024
                and i.file_size <= max(4096, 100 * max(i.compress_size, 1)),
                "member-shape",
            )
            total += i.file_size
            need(total <= 2 * 1024 * 1024, "wheel-expand")
            contents[name] = archive.read(i)
            need(len(contents[name]) == i.file_size, "member-size")
        need(total == 732500 and not any(n.endswith((".dll", ".exe", ".so", ".pyd")) for n in contents), "wheel-pure")
        record = "coverage-7.18.1.dist-info/RECORD"
        rows = list(csv.reader(io.StringIO(contents[record].decode("utf-8"), newline="")))
        need(len(rows) == len(contents) and len({r[0] for r in rows}) == len(rows), "record-roster")
        for name, digest, length in rows:
            need(name in contents, "record-member")
            if name == record:
                need(digest == length == "", "record-self")
            else:
                b = contents[name]
                need(
                    length == str(len(b))
                    and digest
                    == "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(b).digest()).rstrip(b"=").decode(),
                    "record-pin",
                )
        meta = contents["coverage-7.18.1.dist-info/METADATA"].decode()
        wheel = contents["coverage-7.18.1.dist-info/WHEEL"].decode()
        need(
            "Version: 7.18.1\n" in meta
            and not any(x.startswith("Requires-Dist:") for x in meta.splitlines())
            and "Tag: py3-none-any\n" in wheel
            and "Root-Is-Purelib: true\n" in wheel,
            "wheel-metadata",
        )
        need(
            sha(contents["a1_coverage.pth"]) == "ef2ed06d19867ec669c09a804060666a9cd5e383af0a9d11aa2de79b77d448e8",
            "pth-pin",
        )


def restricted_child() -> None:
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_CPU, (90, 90))
    resource.setrlimit(resource.RLIMIT_FSIZE, (2 * 1024 * 1024, 2 * 1024 * 1024))


def run_known(label: str, argv: list[str], work: Path, timeout: int) -> tuple[bytes, bytes]:
    env = {
        "PATH": "/usr/bin:/bin",
        "HOME": str(work),
        "GH_CONFIG_DIR": str(work / "gh-config"),
        "LANG": "C",
        "LC_ALL": "C",
        "GH_PROMPT_DISABLED": "1",
        "GH_NO_UPDATE_NOTIFIER": "1",
    }
    out = work / (label + ".stdout")
    err = work / (label + ".stderr")
    with out.open("x+b") as stdout, err.open("x+b") as stderr:
        captures = [(out, stdout), (err, stderr)]

        def identity(st):
            return (st.st_dev, st.st_ino, st.st_mode, st.st_nlink)

        owners = [identity(os.fstat(stream.fileno())) for _, stream in captures]
        proc = subprocess.Popen(
            argv,
            cwd=work,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=stdout,
            stderr=stderr,
            start_new_session=True,
            preexec_fn=restricted_child,
        )
        try:
            natural = proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            # This group was created by this exact Popen. Only signal while its
            # leader is still the known owned child. No successor on ambiguity.
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait(timeout=5)
            raise Hold(label + "-timeout") from None
        try:
            os.killpg(proc.pid, 0)
        except ProcessLookupError:
            pass
        else:
            raise Hold(label + "-group-open")
        need(natural == 0, label + "-terminal")
        results = []
        for (path, stream), owner in zip(captures, owners, strict=True):
            first = os.fstat(stream.fileno())
            named = path.lstat()
            mark = (identity(first), first.st_size, first.st_mtime_ns, first.st_ctime_ns)
            need(
                identity(first) == owner == identity(named)
                and stat.S_ISREG(first.st_mode)
                and first.st_nlink == 1
                and 0 <= first.st_size <= 1024 * 1024
                and (identity(named), named.st_size, named.st_mtime_ns, named.st_ctime_ns) == mark,
                label + "-capture",
            )
            stream.seek(0)
            raw = stream.read(first.st_size + 1)
            stream.seek(0)
            need(len(raw) == first.st_size and stream.read(first.st_size + 1) == raw, label + "-capture-repeat")
            last = os.fstat(stream.fileno())
            named = path.lstat()
            need(
                (identity(last), last.st_size, last.st_mtime_ns, last.st_ctime_ns) == mark
                and (identity(named), named.st_size, named.st_mtime_ns, named.st_ctime_ns) == mark,
                label + "-capture-close",
            )
            results.append(raw)
    return results[0], results[1]


def stock_observation(path: Path) -> tuple:
    before = path.lstat()
    need(
        stat.S_ISREG(before.st_mode)
        and before.st_uid == 0
        and not before.st_mode & 0o022
        and not os.access(path, os.W_OK)
        and 0 < before.st_size <= 64 * 1024 * 1024,
        "stock-shape",
    )

    def mark(st):
        return (st.st_dev, st.st_ino, st.st_mode, st.st_uid, st.st_nlink, st.st_size, st.st_mtime_ns, st.st_ctime_ns)

    expected = mark(before)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        need(mark(os.fstat(fd)) == expected, "stock-mark")

        def digest():
            remaining = before.st_size
            h = hashlib.sha256()
            while remaining:
                part = os.read(fd, min(remaining, 65536))
                need(bool(part), "stock-short")
                h.update(part)
                remaining -= len(part)
            need(os.read(fd, 1) == b"" and mark(os.fstat(fd)) == expected, "stock-mark")
            return h.hexdigest()

        first = digest()
        os.lseek(fd, 0, os.SEEK_SET)
        need(digest() == first, "stock-repeat")
    finally:
        os.close(fd)
    need(mark(path.lstat()) == expected, "stock-name")
    return expected, first


def current_checkout(workspace: Path, work: Path, label: str, head: str) -> None:
    out, err = run_known(
        label + "-head", ["/usr/bin/git", "-C", str(workspace), "rev-parse", "--verify", "HEAD"], work, 15
    )
    need(not err and out == (head + "\n").encode("ascii"), "current-head")
    out, err = run_known(
        label + "-status",
        ["/usr/bin/git", "-C", str(workspace), "status", "--porcelain", "--untracked-files=no"],
        work,
        15,
    )
    need(not err and not out, "checkout-changed")


def main() -> int:
    need(
        os.environ.get("GITHUB_ACTIONS") == "true"
        and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and os.environ.get("GITHUB_EVENT_NAME") == "push"
        and os.environ.get("GITHUB_REF") == "refs/heads/main"
        and os.environ.get("GITHUB_REPOSITORY") in ("strmt7/FlitzZip", "strmt7/FlitzFS", "strmt7/FlitzRAM"),
        "hosted",
    )
    need(
        os.environ.get(IMAGE_OS_ENV) == "ubuntu26"
        and os.environ.get(IMAGE_VERSION_ENV) == "20261220.41.1"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.executable == "/usr/bin/python3.14",
        "image",
    )
    head = os.environ.get("GITHUB_SHA", "")
    need(
        re.fullmatch(r"[0-9a-f]{40}", head) is not None
        and os.environ.get("GITHUB_WORKFLOW_SHA") == head
        and os.environ.get("GITHUB_RUN_ATTEMPT") == "1",
        "event-identity",
    )
    event_path = Path(os.environ["GITHUB_EVENT_PATH"])
    need(event_path.is_file() and 0 < event_path.stat().st_size <= 1024 * 1024, "event-extent")
    event = strict_json(event_path.read_bytes())
    need(
        event.get("after") == head
        and event.get("ref") == "refs/heads/main"
        and event.get("forced") is False
        and event["repository"]["private"] is False
        and event["repository"]["full_name"] == os.environ["GITHUB_REPOSITORY"],
        "event-public",
    )
    gh = Path("/usr/bin/gh")
    python = Path("/usr/bin/python3.14")
    git = Path("/usr/bin/git")
    for path in (gh, python, git, gh.parent, gh.parent.parent, Path("/")):
        st = path.lstat()
        need(
            st.st_uid == 0 and not stat.S_ISLNK(st.st_mode) and not st.st_mode & 0o022 and not os.access(path, os.W_OK),
            "stock-gh",
        )
    need(all(stat.S_ISREG(path.stat().st_mode) for path in (gh, python, git)), "stock-executables")
    stock = {path: stock_observation(path) for path in (gh, python, git)}
    source = Path(__file__).resolve().parent
    workspace = Path(os.environ["GITHUB_WORKSPACE"]).resolve(strict=True)
    need(source == workspace / "tools" / "ci", "source-root")
    temp = Path(os.environ["RUNNER_TEMP"]).resolve(strict=True)
    work = Path(tempfile.mkdtemp(prefix="flitz-python-qualification-", dir=temp))
    current_checkout(workspace, work, "before", head)
    actor = work / "actor"
    actor.mkdir(mode=0o700)
    for name, (size, digest) in sorted(PINS.items()):
        exclusive(actor / name, exact_file(source / name, size, digest))
    gh_version, _ = run_known("gh-version", [str(gh), "--version"], work, 15)
    need(gh_version.splitlines()[0].startswith(b"gh version 2.108.0 "), "stock-version")
    pure_code = (
        "import sys,unittest;sys.path.insert(0,sys.argv[1]);"
        "s=unittest.defaultTestLoader.loadTestsFromName('test_flitz_python_coverage_projection');"
        "r=unittest.TextTestRunner(verbosity=2).run(s);"
        "raise SystemExit(0 if r.wasSuccessful() and r.testsRun==8 else 1)"
    )
    out, err = run_known("pure", [sys.executable, "-I", "-S", "-B", "-c", pure_code, str(actor)], work, 30)
    need(not out and b"Ran 8 tests" in err and err.endswith(b"OK\n"), "pure-tests")
    wheel = work / NAME
    raw = acquire(WHEEL_URL, wheel, 222806, WHEEL_SHA)
    provenance = acquire(PROV_URL, work / "provenance.json", 9602, PROV_SHA)
    bundle = work / "bundle.json"
    exclusive(bundle, bundle_from_pep740(provenance))
    inert_wheel(raw)
    cmd = [
        str(gh),
        "attestation",
        "verify",
        str(wheel),
        "--bundle",
        str(bundle),
        "--repo",
        "coveragepy/coveragepy",
        "--predicate-type",
        PREDICATE,
        "--cert-identity",
        CERT,
        "--cert-oidc-issuer",
        ISSUER,
        "--signer-digest",
        SOURCE,
        "--source-ref",
        "refs/heads/main",
        "--source-digest",
        SOURCE,
        "--deny-self-hosted-runners",
        "--format",
        "json",
    ]
    out, _ = run_known("attestation", cmd, work, 90)
    verified = strict_json(out)
    need(
        type(verified) is list and len(verified) == 1 and set(verified[0]) == {"attestation", "verificationResult"},
        "verified-schema",
    )
    v = verified[0]["verificationResult"]
    need(
        type(v["signature"]["certificate"]) is dict
        and type(v["verifiedTimestamps"]) is list
        and bool(v["verifiedTimestamps"])
        and v["statement"]["predicateType"] == PREDICATE
        and v["statement"]["subject"] == [{"name": NAME, "digest": {"sha256": WHEEL_SHA}}],
        "verified-subject",
    )
    cert = v["signature"]["certificate"]
    expected_cert = {
        "subjectAlternativeName": CERT,
        "issuer": ISSUER,
        "sourceRepositoryURI": "https://github.com/coveragepy/coveragepy",
        "sourceRepositoryDigest": SOURCE,
        "sourceRepositoryRef": "refs/heads/main",
        "sourceRepositoryIdentifier": "138421996",
        "sourceRepositoryOwnerIdentifier": "216156418",
        "buildSignerURI": CERT,
        "buildSignerDigest": SOURCE,
        "runnerEnvironment": "github-hosted",
        "buildConfigURI": CERT,
        "buildConfigDigest": SOURCE,
        "sourceRepositoryOwnerURI": "https://github.com/coveragepy",
        "buildTrigger": "repository_dispatch",
        "runInvocationURI": "https://github.com/coveragepy/coveragepy/actions/runs/52046553819/attempts/1",
        "sourceRepositoryVisibilityAtSigning": "public",
    }
    need(all(cert.get(key) == value for key, value in expected_cert.items()), "verified-certificate-identity")
    expected_time = datetime.fromtimestamp(1798339767, UTC)
    matched_tlog = False
    for stamp in v["verifiedTimestamps"]:
        need(
            type(stamp) is dict
            and type(stamp.get("type")) is str
            and type(stamp.get("uri")) is str
            and stamp["uri"].startswith("https://")
            and type(stamp.get("timestamp")) is str,
            "verified-time-shape",
        )
        moment = datetime.fromisoformat(stamp["timestamp"].replace("Z", "+00:00"))
        need(moment.tzinfo is not None, "verified-time-zone")
        if stamp["type"] == "Tlog" and moment.astimezone(UTC) == expected_time:
            matched_tlog = True
    need(matched_tlog, "verified-tlog-time")
    exact_file(wheel, 222806, WHEEL_SHA)
    for name, (size, digest) in sorted(PINS.items()):
        exact_file(actor / name, size, digest)
    fixture = work / "fixture"
    fixture.mkdir(mode=0o700)
    neutral_code = (
        "import runpy,sys;sys.path.insert(0,sys.argv.pop(1));"
        "target=sys.argv.pop(1);runpy.run_path(target,run_name='__main__')"
    )
    # runpy sets argv[0] to the exact neutral file; the remaining two arguments
    # are the verified wheel and fresh owned fixture directory.
    out, err = run_known(
        "neutral",
        [
            sys.executable,
            "-I",
            "-S",
            "-B",
            "-c",
            neutral_code,
            str(actor),
            str(actor / "test_flitz_python_coverage_neutral.py"),
            str(wheel),
            str(fixture),
        ],
        work,
        90,
    )
    need(
        not err
        and out
        == (
            b"PYTHON_COVERAGE_WHOLE_NEUTRAL PASS files=3 first_zero=2 child_zero=2 "
            b"combined_zero=1 branch_exact=YES provider=NO\n"
        ),
        "neutral-output",
    )
    exact_file(wheel, 222806, WHEEL_SHA)
    current_checkout(workspace, work, "after", head)
    need(all(stock_observation(path) == old for path, old in stock.items()), "stock-postjoin")
    print(
        "FLITZ_PYTHON_COVERAGE_STOCK_IMAGE scoped=provider-image gh_sha256="
        + stock[gh][1]
        + " python_sha256="
        + stock[python][1]
        + " git_sha256="
        + stock[git][1],
        flush=True,
    )
    print(
        "FLITZ_PYTHON_COVERAGE_QUALIFICATION PASS attestation=YES wheel=7.18.1 pure=8/8 neutral=3files provider=NO",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (Hold, OSError, ValueError, TypeError, KeyError, IndexError, subprocess.TimeoutExpired) as error:
        print(
            "FLITZ_PYTHON_COVERAGE_QUALIFICATION HOLD "
            + (str(error) if isinstance(error, Hold) else type(error).__name__)
        )
        raise SystemExit(78) from None
