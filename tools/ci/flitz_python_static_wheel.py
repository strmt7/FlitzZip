"""Exact prior hosted public PEP740 wheel acquisition and verification + bounded local child custody.
No package install, no credential use; supplier release signature and RECORD reverified for each producer.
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
import stat
import subprocess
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


def identity(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_nlink, s.st_uid, s.st_gid, s.st_size, s.st_ctime_ns, s.st_mtime_ns)


def exclusive(path, raw):
    need(type(raw) is bytes and 0 <= len(raw) <= 16 * 1024 * 1024, "exclusive-extent")
    f = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    try:
        old = identity(os.fstat(f))
        need(old == identity(path.lstat()) and old[6] == 0, "exclusive-owner")
        view = memoryview(raw)
        while view:
            n = os.write(f, view)
            need(n > 0, "exclusive-short")
            view = view[n:]
        os.fsync(f)
        m = identity(os.fstat(f))
        need(m == identity(path.lstat()) and m[:6] == old[:6] and m[6] == len(raw), "exclusive-mark")
        need(
            os.pread(f, len(raw) + 1, 0) == raw == os.pread(f, len(raw) + 1, 0) and os.pread(f, 1, len(raw)) == b"",
            "exclusive-repeat",
        )
    finally:
        os.close(f)
    need(identity(path.lstat()) == m, "exclusive-close")


def restricted_child():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_CPU, (120, 120))
    resource.setrlimit(resource.RLIMIT_FSIZE, (16 * 1024 * 1024, 16 * 1024 * 1024))
    resource.setrlimit(resource.RLIMIT_AS, (2 * 1024**3, 2 * 1024**3))


class ChildTerminalHold(Hold):
    def __init__(self, label, rc):
        need(
            type(label) is str
            and re.fullmatch(r"[a-z0-9-]+", label)
            and type(rc) is int
            and 0 < rc <= 255
            and rc != 79,
            "known-terminal-shape",
        )
        super().__init__("known-child-terminal-refusal")
        self.label = label
        self.rc = rc


QUALIFY_PHASE = "NOT_STARTED"


def child_environment(work):
    return {
        "PATH": "/usr/bin:/bin",
        "HOME": str(work),
        "GH_CONFIG_DIR": str(work / "gh-config"),
        "TMPDIR": str(work),
        "LANG": "C.UTF-8",
        "LC_ALL": "C.UTF-8",
        "GH_PROMPT_DISABLED": "1",
        "GH_NO_UPDATE_NOTIFIER": "1",
        "GH_TELEMETRY": "false",
        "DO_NOT_TRACK": "true",
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_OPTIONAL_LOCKS": "0",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
    }


def validate_environment(env, work):
    need(
        type(env) is dict
        and env == child_environment(work)
        and env.get("GH_TELEMETRY") == "false"
        and env.get("DO_NOT_TRACK") == "true"
        and not any(
            k in env
            for k in (
                "GITHUB_TOKEN",
                "GH_TOKEN",
                "CODECOV_TOKEN",
                "HTTP_PROXY",
                "HTTPS_PROXY",
                "ALL_PROXY",
                "PYTHONPATH",
            )
        ),
        "child-environment",
    )


def environment_controls(work):
    env = child_environment(work)
    validate_environment(env, work)
    for edit in (
        lambda x: x.pop("GH_TELEMETRY"),
        lambda x: x.update(GH_TELEMETRY="true"),
        lambda x: x.pop("DO_NOT_TRACK"),
        lambda x: x.update(GH_TOKEN="invented-not-a-token"),
        lambda x: x.update(PATH="/invented"),
    ):
        bad = dict(env)
        edit(bad)
        try:
            validate_environment(bad, work)
        except Hold:
            continue
        raise Hold("environment-false-accept")
    return 6


def run_known(label, argv, work, timeout):
    need(
        type(label) is str
        and re.fullmatch(r"[a-z0-9-]+", label)
        and type(argv) is list
        and argv
        and type(timeout) is int
        and 1 <= timeout <= 180,
        "child-shape",
    )
    env = child_environment(work)
    validate_environment(env, work)
    fds = {}
    paths = {}
    marks = {}
    proc = None
    closed = False
    try:
        for name in ("stdout", "stderr"):
            p = work / (label + "-" + name)
            f = os.open(p, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
            fds[name] = f
            paths[name] = p
            m = identity(os.fstat(f))
            need(m == identity(p.lstat()) and m[6] == 0, "child-capture-owner")
            marks[name] = m
        proc = subprocess.Popen(
            argv,
            cwd=work,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=fds["stdout"],
            stderr=fds["stderr"],
            start_new_session=True,
            preexec_fn=restricted_child,
        )
        rc = proc.wait(timeout=timeout)
        need(type(rc) is int and 0 <= rc <= 255 and rc != 79, "child-terminal-unadmitted")
        try:
            os.killpg(proc.pid, 0)
        except ProcessLookupError:
            closed = True
        else:
            raise Hold("child-group-open")
        if rc != 0:
            raise ChildTerminalHold(label, rc)
        final = {}
        for name, f in fds.items():
            m = identity(os.fstat(f))
            need(
                m == identity(paths[name].lstat()) and m[:6] == marks[name][:6] and 0 <= m[6] <= 16 * 1024 * 1024,
                "child-capture-postmark",
            )
            final[name] = m
        result = {}
        for name, f in fds.items():
            m = final[name]
            need(identity(os.fstat(f)) == m == identity(paths[name].lstat()), "child-capture-prebody")
            raw = os.pread(f, m[6] + 1, 0)
            need(
                len(raw) == m[6]
                and os.pread(f, m[6] + 1, 0) == raw
                and os.pread(f, 1, m[6]) == b""
                and identity(os.fstat(f)) == m == identity(paths[name].lstat()),
                "child-capture-repeat",
            )
            result[name] = raw
        for name, f in reversed(list(fds.items())):
            del fds[name]
            os.close(f)
            need(identity(paths[name].lstat()) == final[name], "child-capture-close")
        return result["stdout"], result["stderr"]
    except BaseException:
        if proc is not None and not closed:
            # Only the positively live original direct Popen; never signal an unverified process group.
            try:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait(timeout=5)
            except (OSError, subprocess.SubprocessError):
                pass
        raise
    finally:
        for f in reversed(list(fds.values())):
            os.close(f)


def qualify(work):
    global QUALIFY_PHASE
    QUALIFY_PHASE = "GH_STOCK"
    gh = Path("/usr/bin/gh")
    stock = stock_observation(gh)
    need(
        stock[0][5] == 41722016 and stock[1] == "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba",
        "qualified-gh-exact",
    )
    QUALIFY_PHASE = "GH_VERSION"
    version, err = run_known("gh-version", [str(gh), "--version"], work, 15)
    need(not err and version.splitlines()[0].startswith(b"gh version 2.108.0 "), "gh-version")
    wheel = work / NAME
    QUALIFY_PHASE = "WHEEL_FETCH"
    raw = acquire(WHEEL_URL, wheel, 222806, WHEEL_SHA)
    QUALIFY_PHASE = "PROVENANCE_FETCH"
    provenance = acquire(PROV_URL, work / "provenance.json", 9602, PROV_SHA)
    QUALIFY_PHASE = "INERT_RECORD_BUNDLE"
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
    QUALIFY_PHASE = "ATTESTATION_CHILD"
    out, _ = run_known("attestation", cmd, work, 90)
    QUALIFY_PHASE = "ATTESTATION_RESULT"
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
    QUALIFY_PHASE = "STOCK_REJOIN"
    need(stock_observation(gh) == stock, "gh-postjoin")
    exact_file(wheel, 222806, WHEEL_SHA)
    return wheel, {
        "wheel_sha256": WHEEL_SHA,
        "bundle_sha256": BUNDLE_SHA,
        "provenance_sha256": PROV_SHA,
        "publisher_commit": SOURCE,
        "verified_attestation": True,
        "gh_sha256": stock[1],
    }
