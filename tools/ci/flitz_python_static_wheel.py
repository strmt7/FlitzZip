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
import ssl
import stat
import struct
import subprocess
import tarfile
import time
import urllib.parse
import urllib.request
import zipfile
import zlib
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


def acquire(url: str, out: Path, extent: int, digest: str, *, context=None) -> bytes:
    request = urllib.request.Request(
        url, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-coverage-qualification"}
    )
    deadline = time.monotonic() + 40
    if context is None:
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect())
    else:
        need(
            type(context) is ssl.SSLContext and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED,
            "download-private-tls",
        )
        opener = urllib.request.build_opener(
            urllib.request.ProxyHandler({}), NoRedirect(), urllib.request.HTTPSHandler(context=context)
        )
    with opener.open(request, timeout=10) as response:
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


def qualify(work, *, private_ca_pin=None, private_profile_sha=None):
    global QUALIFY_PHASE
    private = private_ca_pin is not None
    context = None
    tls = None
    private_record = None
    tuf_record = None
    if private:
        QUALIFY_PHASE = "PRIVATE_GH_CA_RESOLVER"
        need(
            type(private_profile_sha) is str and re.fullmatch(r"[0-9a-f]{64}", private_profile_sha),
            "private-image-profile-sha",
        )
        tls = RootTLS(work, private_ca_pin)
        context = tls.start()
        QUALIFY_PHASE = "PRIVATE_GH_INERT"
        gh, stock, private_record = acquire_private_gh(work, context)
        tls.rejoin()
        QUALIFY_PHASE = "PRIVATE_GH_VERSION"
        version, err = invoke_private_gh(work, gh, tls, "gh-version", ["--version"], 15)
        need(
            not err
            and re.fullmatch(
                rb"gh version 2\.108\.0(?: \([0-9]{4}-[0-9]{2}-[0-9]{2}\))?\n"
                rb"https://github\.com/cli/cli/releases/tag/v2\.108\.0\n",
                version,
            )
            is not None,
            "private-gh-version",
        )
        QUALIFY_PHASE = "PRIVATE_GH_TUF"
        tuf_record = prepare_trusted_root(work, gh, tls)
    else:
        need(private_profile_sha is None, "stock-gh-profile-absent")
        QUALIFY_PHASE = "GH_STOCK"
        gh = Path("/usr/bin/gh")
        stock = stock_observation(gh)
        need(
            stock[0][5] == 41722016 and stock[1] == GH_BINARY_SHA,
            "qualified-gh-exact",
        )
        QUALIFY_PHASE = "GH_VERSION"
        version, err = run_known("gh-version", [str(gh), "--version"], work, 15)
        need(not err and version.splitlines()[0].startswith(b"gh version 2.108.0 "), "gh-version")
    wheel = work / NAME
    QUALIFY_PHASE = "WHEEL_FETCH"
    if private:
        tls.rejoin()
    raw = acquire(WHEEL_URL, wheel, 222806, WHEEL_SHA, context=context)
    if private:
        tls.rejoin()
    QUALIFY_PHASE = "PROVENANCE_FETCH"
    provenance = acquire(PROV_URL, work / "provenance.json", 9602, PROV_SHA, context=context)
    if private:
        tls.rejoin()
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
    if private:
        out, private_err = invoke_private_gh(
            work, gh, tls, "attestation", expected_private_args(work, "attestation"), 90
        )
        need(not private_err, "private-attestation-stderr")
    else:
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
    if private:
        need(private_gh_observation(work, gh) == stock, "private-gh-postjoin")
        tls.rejoin()
        tls.retire()
    else:
        need(stock_observation(gh) == stock, "gh-postjoin")
    exact_file(wheel, 222806, WHEEL_SHA)
    result = {
        "wheel_sha256": WHEEL_SHA,
        "bundle_sha256": BUNDLE_SHA,
        "provenance_sha256": PROV_SHA,
        "publisher_commit": SOURCE,
        "verified_attestation": True,
        "gh_sha256": GH_BINARY_SHA if private else stock[1],
    }
    if private:
        result.update(
            gh_origin="PRIVATE_PINNED_OFFICIAL_DEB",
            private_gh=private_record,
            private_runtime_verified=True,
            private_profile_sha256=private_profile_sha,
            private_ca_pin=list(private_ca_pin),
            trusted_root=tuf_record,
        )
    return wheel, result


GH_DEB_NAME = "gh_2.108.0_linux_amd64.deb"


GH_DEB_URL = "https://github.com/cli/cli/releases/download/v2.108.0/" + GH_DEB_NAME


GH_DEB_EXTENT = 15_327_042


GH_DEB_SHA = "76a64c047e63e296c7dc193ec56918dd852b6da8f1dbeeab5e60eb1faed01b7f"


GH_BINARY_SHA = "2b97bfda7384af0f6015b4dbe90e5179e85d875e0f074d83b29a38c62ac11bba"


GH_DATA_CAP = 96 * 1024 * 1024


GH_BINARY_CAP = 64 * 1024 * 1024


class GhReleaseRedirect(urllib.request.HTTPRedirectHandler):
    count = 0

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        self.count += 1
        target = urllib.parse.urlsplit(newurl)
        need(
            self.count <= 3
            and target.scheme == "https"
            and target.hostname == "release-assets.githubusercontent.com"
            and target.port in (None, 443)
            and target.username is None
            and target.password is None,
            "gh-deb-redirect",
        )
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def acquire_gh_deb(out: Path, context: ssl.SSLContext) -> bytes:
    need(
        type(context) is ssl.SSLContext and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED,
        "gh-deb-tls-context",
    )
    request = urllib.request.Request(
        GH_DEB_URL, headers={"Accept-Encoding": "identity", "User-Agent": "Flitz-coverage-qualification"}
    )
    deadline = time.monotonic() + 120
    opener = urllib.request.build_opener(
        urllib.request.ProxyHandler({}), GhReleaseRedirect(), urllib.request.HTTPSHandler(context=context)
    )
    with opener.open(request, timeout=15) as response:
        final = urllib.parse.urlsplit(response.geturl())
        need(
            response.status == 200
            and final.scheme == "https"
            and final.hostname in ("github.com", "release-assets.githubusercontent.com")
            and final.username is None
            and final.password is None
            and final.port in (None, 443)
            and response.headers.get("Content-Encoding", "identity") == "identity",
            "gh-deb-origin",
        )
        length = response.headers.get("Content-Length")
        need(length is None or length == str(GH_DEB_EXTENT), "gh-deb-length")
        parts = []
        remaining = GH_DEB_EXTENT
        while remaining:
            need(time.monotonic() < deadline, "gh-deb-deadline")
            part = response.read(min(remaining, 65536))
            need(bool(part), "gh-deb-short")
            parts.append(part)
            remaining -= len(part)
        need(time.monotonic() < deadline and response.read(1) == b"" and time.monotonic() < deadline, "gh-deb-eof")
    raw = b"".join(parts)
    need(len(raw) == GH_DEB_EXTENT and sha(raw) == GH_DEB_SHA, "gh-deb-pin")
    exclusive(out, raw)
    return exact_file(out, GH_DEB_EXTENT, GH_DEB_SHA)


def ar_members(raw: bytes) -> dict[str, bytes]:
    need(type(raw) is bytes and 8 < len(raw) <= 32 * 1024 * 1024 and raw[:8] == b"!<arch>\n", "gh-ar-magic")
    at = 8
    expected = ("debian-binary", "control.tar.gz", "data.tar.gz")
    result = {}
    for name in expected:
        need(at + 60 <= len(raw), "gh-ar-header")
        header = raw[at : at + 60]
        field = header[:16].rstrip(b" ")
        need(field in (name.encode("ascii"), name.encode("ascii") + b"/") and header[58:60] == b"`\n", "gh-ar-name")
        for field in (header[16:28], header[28:34], header[34:40]):
            need(re.fullmatch(rb"[0-9]+ *", field) is not None, "gh-ar-numeric")
        need(
            re.fullmatch(rb"[0-7]+ *", header[40:48]) is not None
            and re.fullmatch(rb"[0-9]+ *", header[48:58]) is not None,
            "gh-ar-extent",
        )
        size = int(header[48:58])
        at += 60
        need(0 < size <= len(raw) - at, "gh-ar-member-extent")
        body = raw[at : at + size]
        at += size
        if size % 2:
            need(raw[at : at + 1] == b"\n", "gh-ar-padding")
            at += 1
        result[name] = body
    need(
        at == len(raw)
        and result["debian-binary"] == b"2.0\n"
        and result["control.tar.gz"].startswith(b"\x1f\x8b")
        and result["data.tar.gz"].startswith(b"\x1f\x8b"),
        "gh-ar-roster",
    )
    return result


def bounded_gzip(raw: bytes, cap: int) -> bytes:
    need(type(cap) is int and 1 <= cap <= GH_DATA_CAP, "gh-gzip-cap")
    dec = zlib.decompressobj(31)
    result = dec.decompress(raw, cap + 1)
    need(len(result) <= cap and dec.eof and not dec.unused_data and not dec.unconsumed_tail, "gh-gzip-extent")
    return result


def deb_binary_member(raw: bytes) -> tuple[bytes, tuple]:
    members = ar_members(raw)
    # The control archive remains opaque. Neither dpkg nor a maintainer script is invoked.
    data = bounded_gzip(members["data.tar.gz"], GH_DATA_CAP)
    need(len(data) % 512 == 0 and len(data) >= 1024, "gh-tar-extent")
    rows = []
    names = set()
    extracted = None
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:") as archive:
        for member in archive:
            name = member.name
            root_directory = name in (".", "./") and member.isdir() and member.size == 0
            if root_directory:
                name = "."
            elif name.startswith("./"):
                name = name[2:]
            safe_path = (
                name.isascii()
                and len(name) <= 512
                and all(v not in ("", ".", "..") for v in name.split("/"))
                and "\\" not in name
                and (name == "usr" or name.startswith("usr/"))
            )
            need(
                (root_directory or safe_path)
                and name not in names
                and len(rows) < 4096
                and not member.pax_headers
                and member.offset % 512 == member.offset_data % 512 == 0
                and 0 <= member.size <= GH_BINARY_CAP
                and member.offset_data + member.size <= len(data)
                and (member.isdir() or member.isfile()),
                "gh-tar-role",
            )
            names.add(name)
            rows.append((name, member.isdir(), member.size, member.mode))
            if name == "usr/bin/gh":
                need(
                    extracted is None and member.isfile() and member.mode & 0o111 and not member.mode & 0o6000,
                    "gh-tar-binary",
                )
                stream = archive.extractfile(member)
                need(stream is not None, "gh-tar-member")
                with stream:
                    extracted = stream.read(member.size + 1)
                    need(len(extracted) == member.size and stream.read(1) == b"", "gh-tar-member-eof")
        end = archive.offset
        need(end % 512 == 0 and end + 1024 <= len(data) and not any(data[end:]), "gh-tar-zero-eof")
    need(extracted is not None, "gh-tar-binary-absent")
    return extracted, tuple(rows)


def static_elf(raw: bytes) -> tuple:
    need(64 <= len(raw) <= GH_BINARY_CAP and raw[:7] == b"\x7fELF\x02\x01\x01", "gh-elf-ident")
    fields = struct.unpack_from("<HHIQQQIHHHHHH", raw, 16)
    kind, machine, version, entry, phoff, _, flags, ehsize, phentsize, phnum, _, _, _ = fields
    need(
        kind in (2, 3)
        and machine == 62
        and version == 1
        and flags == 0
        and ehsize == 64
        and phentsize == 56
        and 1 <= phnum <= 128
        and 64 <= phoff <= len(raw) - phnum * phentsize,
        "gh-elf-header",
    )
    executable = False
    loads = 0
    for i in range(phnum):
        typ, flg, offset, vaddr, _, filesz, memsz, align = struct.unpack_from("<IIQQQQQQ", raw, phoff + i * phentsize)
        need(typ not in (2, 3) and offset <= len(raw) and filesz <= len(raw) - offset, "gh-elf-no-dynamic-loader")
        if typ == 1:
            need(
                filesz <= memsz and vaddr + memsz <= 1 << 64 and (align in (0, 1) or align & (align - 1) == 0),
                "gh-elf-load",
            )
            loads += 1
            executable |= bool(flg & 1 and vaddr <= entry < vaddr + filesz)
    need(loads >= 1 and executable, "gh-elf-entry")
    return kind, machine, phnum, loads


GH_BINARY_EXTENT = 41_722_016


PRIVATE_NAME = "gh-private-2.108.0"


def private_directory(work: Path, root: Path) -> tuple:
    need(
        isinstance(work, Path)
        and isinstance(root, Path)
        and work.is_absolute()
        and root == work / PRIVATE_NAME
        and root.resolve(strict=True) == root
        and work.resolve(strict=True) == work,
        "gh-private-directory-path",
    )
    marks = []
    for path in (work, root):
        st = path.lstat()
        need(
            stat.S_ISDIR(st.st_mode)
            and not stat.S_ISLNK(st.st_mode)
            and st.st_uid == os.geteuid()
            and stat.S_IMODE(st.st_mode) == 0o700,
            "gh-private-directory-owner",
        )
        marks.append(identity(st)[:6])
    return tuple(marks)


def private_candidate(binary: bytes) -> tuple:
    need(
        type(binary) is bytes and len(binary) == GH_BINARY_EXTENT and sha(binary) == GH_BINARY_SHA,
        "gh-private-exact-binary-identity",
    )
    geometry = static_elf(binary)
    need(geometry == (2, 62, 6, 3), "gh-private-exact-elf-geometry")
    return geometry


def private_gh_observation(work: Path, path: Path) -> tuple:
    need(path == work / PRIVATE_NAME / "gh", "gh-private-role")
    parents = private_directory(work, path.parent)
    mark = identity(path.lstat())
    need(
        path.resolve(strict=True) == path
        and stat.S_ISREG(mark[2])
        and mark[3] == 1
        and mark[4] == os.geteuid()
        and stat.S_IMODE(mark[2]) == 0o500
        and mark[6] == GH_BINARY_EXTENT,
        "gh-private-file-shape",
    )
    exact_file(path, GH_BINARY_EXTENT, GH_BINARY_SHA)
    need(
        identity(path.lstat()) == mark and private_directory(work, path.parent) == parents,
        "gh-private-file-closure",
    )
    return mark, parents, GH_BINARY_SHA


def exclusive_private_gh(work: Path, root: Path, binary: bytes) -> tuple:
    geometry = private_candidate(binary)
    parents = private_directory(work, root)
    path = root / "gh"
    fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o400)
    try:
        start = identity(os.fstat(fd))
        need(
            start == identity(path.lstat())
            and stat.S_ISREG(start[2])
            and start[3] == 1
            and start[4] == os.geteuid()
            and start[6] == 0,
            "gh-private-create-owner",
        )
        view = memoryview(binary)
        while view:
            count = os.write(fd, view)
            need(count > 0, "gh-private-write")
            view = view[count:]
        os.fsync(fd)
        finish = identity(os.fstat(fd))
        need(
            finish == identity(path.lstat())
            and finish[:6] == start[:6]
            and finish[6] == GH_BINARY_EXTENT
            and private_directory(work, root) == parents,
            "gh-private-write-join",
        )
        for _ in range(2):
            h = hashlib.sha256()
            at = 0
            while at < GH_BINARY_EXTENT:
                block = os.pread(fd, min(65536, GH_BINARY_EXTENT - at), at)
                need(bool(block), "gh-private-write-short")
                h.update(block)
                at += len(block)
            need(
                h.hexdigest() == GH_BINARY_SHA
                and os.pread(fd, 1, GH_BINARY_EXTENT) == b""
                and identity(os.fstat(fd)) == finish == identity(path.lstat()),
                "gh-private-write-readback",
            )
        os.fchmod(fd, 0o500)
        ready = identity(os.fstat(fd))
        need(
            stat.S_IMODE(ready[2]) == 0o500
            and ready[:2] == finish[:2]
            and ready[3:7] == finish[3:7]
            and ready == identity(path.lstat()),
            "gh-private-ready",
        )
    finally:
        os.close(fd)
    observed = private_gh_observation(work, path)
    need(observed[0] == ready and observed[1] == parents, "gh-private-write-close")
    return geometry, observed


def acquire_private_gh(work: Path, context: ssl.SSLContext) -> tuple:
    need(
        isinstance(work, Path)
        and work.is_absolute()
        and work.name == "wheel"
        and work.parent.name.startswith("flitz-python-static-produce-")
        and work.resolve(strict=True) == work,
        "gh-private-work",
    )
    need(
        type(context) is ssl.SSLContext and context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED,
        "gh-private-tls-context",
    )
    anchor = []
    for path in (work.parent, work):
        mark = identity(path.lstat())
        need(
            stat.S_ISDIR(mark[2])
            and not stat.S_ISLNK(mark[2])
            and mark[4] == os.geteuid()
            and stat.S_IMODE(mark[2]) == 0o700,
            "gh-private-owned-work",
        )
        anchor.append(mark[:3] + mark[4:6])
    root = work / PRIVATE_NAME
    root.mkdir(mode=0o700)
    need(
        [(m := identity(path.lstat()))[:3] + m[4:6] for path in (work.parent, work)] == anchor,
        "gh-private-work-create-closure",
    )
    parents = private_directory(work, root)
    package = root / (GH_DEB_NAME + ".inert")
    raw = acquire_gh_deb(package, context)
    need(private_directory(work, root) == parents, "gh-private-package-closure")
    binary, rows = deb_binary_member(raw)
    geometry, observed = exclusive_private_gh(work, root, binary)
    # No package extraction to arbitrary paths, no dpkg/installer/post-install or binary launch here.
    need(
        private_directory(work, root) == parents and private_gh_observation(work, root / "gh") == observed,
        "gh-private-final-closure",
    )
    return (
        root / "gh",
        observed,
        {
            "source": "PRIVATE_PINNED_OFFICIAL_DEB",
            "deb": [GH_DEB_EXTENT, GH_DEB_SHA],
            "binary": [GH_BINARY_EXTENT, GH_BINARY_SHA],
            "elf": list(geometry),
            "tar_roles": len(rows),
            "installed": False,
            "executed": False,
        },
    )


CA_PATH = Path("/etc/ssl/certs/ca-certificates.crt")


RESOLVER_ALIAS = Path("/etc/resolv.conf")


RESOLVER_TARGETS = (
    Path("/run/systemd/resolve/stub-resolv.conf"),
    Path("/run/systemd/resolve/resolv.conf"),
)


RESOLVER_FILES = (Path("/etc/hosts"), Path("/etc/nsswitch.conf"))


def resolver_target(link: str) -> Path:
    need(type(link) is str, "private-tls-resolver-link-type")
    for target in RESOLVER_TARGETS:
        if link in (str(target), "../" + str(target).lstrip("/")):
            return target
    raise Hold("private-tls-resolver-link")


def work_identity(mark: tuple) -> tuple:
    need(type(mark) is tuple and len(mark) == 9, "private-tls-work-mark")
    return mark[:3] + mark[4:6]


def check_work_birth(before, after, parent_before, parent_after, before_names, after_names):
    need(
        work_identity(before) == work_identity(after)
        and after[3] == before[3] + 1
        and parent_before == parent_after
        and before_names == set()
        and after_names == {"private-gh-tls"},
        "private-tls-work-birth-closure",
    )


ROOT_CAP = 128 * 1024


ROOT_MEDIA = {
    "application/vnd.dev.sigstore.trustedroot+json;version=0.1",
    "application/vnd.dev.sigstore.trustedroot.v0.1+json",
    "application/vnd.dev.sigstore.trustedroot.v0.2+json",
}


def trusted_root_inventory(raw):
    def need(ok):
        if not ok:
            raise Hold("private-trusted-root-shape")

    need(type(raw) is bytes and 0 < len(raw) <= ROOT_CAP and raw.endswith(b"\n"))
    need(b"\r" not in raw and b"\0" not in raw and raw.count(b"\n") == 2)
    lines = raw[:-1].split(b"\n")
    need(len(lines) == 2 and lines[0] != lines[1])

    def unique(items):
        result = {}
        for k, v in items:
            need(k not in result)
            result[k] = v
        return result

    def integer(token):
        need(len(token) <= 128)
        return int(token)

    def reject(_token):
        raise Hold("private-trusted-root-number")

    scopes = []
    arrays = ("tlogs", "certificateAuthorities", "ctlogs", "timestampAuthorities")
    for line in lines:
        need(0 < len(line) <= 65536)
        data = json.loads(
            line.decode("ascii"),
            object_pairs_hook=unique,
            parse_int=integer,
            parse_float=reject,
            parse_constant=reject,
        )
        need(type(data) is dict and set(data) <= {"mediaType", *arrays} and data.get("mediaType") in ROOT_MEDIA)
        counts = []
        for key in arrays:
            items = data.get(key, [])
            need(type(items) is list and len(items) <= 128 and all(type(item) is dict and item for item in items))
            counts.append(len(items))
        need(counts[1] > 0 and counts[0] + counts[3] > 0)
        scopes.append(counts)
    need(scopes[0][0] > 0)
    return scopes


class RootTLS:
    def __init__(self, work: Path, ca_expected: tuple):
        # Expected CA pin must come from an independently accepted exact same-image profile,
        # not arbitrary caller metadata. The future outer owner binds that authority.
        need(
            type(ca_expected) is tuple
            and len(ca_expected) == 2
            and type(ca_expected[0]) is int
            and 0 < ca_expected[0] <= 2 * 1024**2
            and type(ca_expected[1]) is str
            and re.fullmatch(r"[0-9a-f]{64}", ca_expected[1]) is not None,
            "private-tls-authority-shape",
        )
        need(
            isinstance(work, Path)
            and work.is_absolute()
            and work.name == "wheel"
            and work.parent.name.startswith("flitz-python-static-produce-")
            and work.resolve(strict=True) == work,
            "private-tls-work",
        )
        self.work = work
        self.expected = ca_expected
        self.held = {}
        self.alias = None
        self.stage = None
        self.ca_mark = None
        self.empty_mark = None
        self.stage_mark = None
        self.work_mark = None
        self.parent_mark = None
        self.phase = "NEW"
        self.trust_pin = None
        self.trust_mark = None

    def _node(self, path: Path, directory: bool, cap: int = 0):
        need(path.is_absolute() and path.resolve(strict=True) == path, "private-tls-root-name")
        mark = identity(path.lstat())
        need(
            mark[4] == mark[5] == 0 and not mark[2] & 0o7022 and not os.access(path, os.W_OK, effective_ids=True),
            "private-tls-root-owner",
        )
        if directory:
            need(stat.S_ISDIR(mark[2]), "private-tls-root-directory")
            flags = os.O_DIRECTORY
        else:
            need(stat.S_ISREG(mark[2]) and mark[3] == 1 and 0 < mark[6] <= cap, "private-tls-root-file")
            flags = os.O_NONBLOCK
        if path in self.held:
            fd, first, digest = self.held[path]
            need(mark == first == identity(os.fstat(fd)), "private-tls-root-repeated")
            return fd, first
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | flags)
        self.held[path] = (fd, mark, None)
        need(identity(os.fstat(fd)) == mark == identity(path.lstat()), "private-tls-root-fd")
        return fd, mark

    def _parents(self, path: Path):
        for parent in reversed(path.parents):
            self._node(parent, True)

    def _body(self, fd: int, mark: tuple) -> bytes:
        need(identity(os.fstat(fd)) == mark, "private-tls-body-start")
        raw = os.pread(fd, mark[6] + 1, 0)
        need(
            len(raw) == mark[6]
            and os.pread(fd, mark[6] + 1, 0) == raw
            and os.pread(fd, 1, mark[6]) == b""
            and identity(os.fstat(fd)) == mark,
            "private-tls-body-repeat",
        )
        return raw

    def _file(self, path: Path, cap: int, expected: tuple | None = None) -> bytes:
        self._parents(path)
        fd, mark = self._node(path, False, cap)
        if expected is not None:
            need(mark[6] == expected[0], "private-tls-expected-extent")
        raw = self._body(fd, mark)
        digest = sha(raw)
        need(expected is None or (mark[6], digest) == expected, "private-tls-expected-pin")
        need(identity(path.lstat()) == mark == identity(os.fstat(fd)), "private-tls-held-file")
        self.held[path] = (fd, mark, digest)
        return raw

    def _resolver(self):
        for path in RESOLVER_FILES:
            self._file(path, 65536)
        self._parents(RESOLVER_ALIAS)
        mark = identity(RESOLVER_ALIAS.lstat())
        if stat.S_ISLNK(mark[2]):
            need(mark[4] == mark[5] == 0 and mark[3] == 1, "private-tls-resolver-alias-owner")
            link = os.readlink(RESOLVER_ALIAS)
            target = resolver_target(link)
            need(
                identity(RESOLVER_ALIAS.lstat()) == mark
                and os.readlink(RESOLVER_ALIAS) == link
                and RESOLVER_ALIAS.resolve(strict=True) == target,
                "private-tls-resolver-target",
            )
            self.alias = (mark, link, target)
            self._file(target, 65536)
        else:
            self._file(RESOLVER_ALIAS, 65536)

    def _rejoin(self):
        for path, (fd, mark, digest) in self.held.items():
            need(
                path.resolve(strict=True) == path and identity(path.lstat()) == mark == identity(os.fstat(fd)),
                "private-tls-root-rejoin",
            )
            if digest is not None:
                need(sha(self._body(fd, mark)) == digest, "private-tls-root-repeat")
        if self.alias is not None:
            mark, link, target = self.alias
            need(
                identity(RESOLVER_ALIAS.lstat()) == mark
                and os.readlink(RESOLVER_ALIAS) == link
                and RESOLVER_ALIAS.resolve(strict=True) == target,
                "private-tls-resolver-alias-rejoin",
            )
        if self.stage is not None:
            need(
                work_identity(identity(self.work.lstat())) == self.work_mark
                and identity(self.work.parent.lstat()) == self.parent_mark
                and identity(self.stage.lstat())[:6] == self.stage_mark
                and identity((self.stage / "ca.pem").lstat()) == self.ca_mark
                and identity((self.stage / "empty-certs").lstat()) == self.empty_mark
                and not any((self.stage / "empty-certs").iterdir()),
                "private-tls-stage-rejoin",
            )
            exact_file(self.stage / "ca.pem", *self.expected)
        if self.trust_pin is not None:
            path = self.work / "trusted_root.jsonl"
            need(identity(path.lstat()) == self.trust_mark, "private-tuf-rejoin-mark")
            exact_file(path, *self.trust_pin)

    def rejoin(self):
        need(self.phase == "READY", "private-tls-rejoin-state")
        self._rejoin()

    def start(self) -> ssl.SSLContext:
        need(self.phase == "NEW" and not self.held and self.stage is None, "private-tls-single-use")
        self.phase = "UNKNOWN"
        work_mark = identity(self.work.lstat())
        parent_mark = identity(self.work.parent.lstat())
        for mark in (work_mark, parent_mark):
            need(
                stat.S_ISDIR(mark[2])
                and not stat.S_ISLNK(mark[2])
                and mark[4] == os.geteuid()
                and stat.S_IMODE(mark[2]) == 0o700,
                "private-tls-work-owner",
            )
        work_names = {p.name for p in self.work.iterdir()}
        need(not work_names, "private-tls-work-empty")
        ca = self._file(CA_PATH, 2 * 1024**2, self.expected)
        self._resolver()
        self._rejoin()
        need(
            identity(self.work.lstat()) == work_mark
            and identity(self.work.parent.lstat()) == parent_mark
            and {p.name for p in self.work.iterdir()} == work_names,
            "private-tls-work-prebirth",
        )
        stage = self.work / "private-gh-tls"
        stage.mkdir(mode=0o700)
        check_work_birth(
            work_mark,
            identity(self.work.lstat()),
            parent_mark,
            identity(self.work.parent.lstat()),
            work_names,
            {p.name for p in self.work.iterdir()},
        )
        self.work_mark = work_identity(work_mark)
        self.parent_mark = parent_mark
        st = identity(stage.lstat())
        need(
            stat.S_ISDIR(st[2]) and st[4] == os.geteuid() and stat.S_IMODE(st[2]) == 0o700,
            "private-tls-stage-owner",
        )
        exclusive(stage / "ca.pem", ca)
        (stage / "empty-certs").mkdir(mode=0o500)
        self.stage = stage
        self.stage_mark = identity(stage.lstat())[:6]
        self.ca_mark = identity((stage / "ca.pem").lstat())
        self.empty_mark = identity((stage / "empty-certs").lstat())
        need(
            stat.S_ISREG(self.ca_mark[2])
            and self.ca_mark[3] == 1
            and self.ca_mark[4] == os.geteuid()
            and stat.S_IMODE(self.ca_mark[2]) == 0o400
            and stat.S_ISDIR(self.empty_mark[2])
            and self.empty_mark[4] == os.geteuid()
            and stat.S_IMODE(self.empty_mark[2]) == 0o500,
            "private-tls-stage-shape",
        )
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        context.load_verify_locations(cadata=ca.decode("ascii", "strict"))
        need(
            context.check_hostname
            and context.verify_mode == ssl.CERT_REQUIRED
            and context.cert_store_stats()["x509"] > 0,
            "private-tls-context",
        )
        self._rejoin()
        self.phase = "READY"
        return context

    def environment(self):
        need(self.phase == "READY" and self.stage is not None, "private-tls-env-state")
        self.rejoin()
        return child_environment(self.work) | {
            "GH_HOST": "github.com",
            "GH_NO_EXTENSION_UPDATE_NOTIFIER": "1",
            "TERM": "dumb",
            "NO_COLOR": "1",
            "SSL_CERT_FILE": str(self.stage / "ca.pem"),
            "SSL_CERT_DIR": str(self.stage / "empty-certs"),
            "GODEBUG": "netdns=go",
        }

    def retire(self):
        # One known final rejoin and close per owned descriptor. Any exception means no successor.
        need(self.phase == "READY", "private-tls-retire-state")
        self.phase = "UNKNOWN"
        self._rejoin()
        for path in reversed(tuple(self.held)):
            fd, mark, _ = self.held.pop(path)
            os.close(fd)
            need(identity(path.lstat()) == mark, "private-tls-retire-name")
        self.phase = "RETIRED"


def expected_private_args(work: Path, label: str) -> list:
    need(
        type(label) is str and label in ("gh-version", "trusted-root", "attestation"),
        "gh-private-command-label",
    )
    if label == "gh-version":
        return ["--version"]
    if label == "trusted-root":
        return ["attestation", "trusted-root", "--hostname", "github.com"]
    return [
        "attestation",
        "verify",
        str(work / NAME),
        "--bundle",
        str(work / "bundle.json"),
        "--custom-trusted-root",
        str(work / "trusted_root.jsonl"),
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


def private_fd_digest(fd: int, mark: tuple) -> str:
    need(identity(os.fstat(fd)) == mark and mark[6] == GH_BINARY_EXTENT, "gh-private-fd-mark")
    h = hashlib.sha256()
    at = 0
    while at < GH_BINARY_EXTENT:
        part = os.pread(fd, min(65536, GH_BINARY_EXTENT - at), at)
        need(bool(part), "gh-private-fd-short")
        h.update(part)
        at += len(part)
    need(
        os.pread(fd, 1, GH_BINARY_EXTENT) == b"" and identity(os.fstat(fd)) == mark,
        "gh-private-fd-end",
    )
    return h.hexdigest()


def _run_private_child(label, argv, work, timeout, fd, tls):
    need(
        type(label) is str
        and re.fullmatch(r"[a-z0-9-]+", label)
        and type(argv) is list
        and argv
        and type(timeout) is int
        and 1 <= timeout <= 180,
        "child-shape",
    )
    need(
        type(tls) is RootTLS
        and tls.work == work
        and type(fd) is int
        and fd >= 3
        and argv == [str(work / PRIVATE_NAME / "gh"), *expected_private_args(work, label)],
        "private-child-authority",
    )
    env = tls.environment()
    need(
        env == tls.environment()
        and env["GH_TELEMETRY"] == "false"
        and env["DO_NOT_TRACK"] == "true"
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
                "LD_PRELOAD",
                "LD_LIBRARY_PATH",
                "SSH_AUTH_SOCK",
                "ACTIONS_ID_TOKEN_REQUEST_TOKEN",
                "ACTIONS_ID_TOKEN_REQUEST_URL",
            )
        ),
        "private-child-environment",
    )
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
        binding = private_gh_observation(work, Path(argv[0]))
        need(
            identity(os.fstat(fd)) == binding[0] and private_fd_digest(fd, binding[0]) == GH_BINARY_SHA,
            "private-child-immediate-binding",
        )
        tls.rejoin()
        proc = subprocess.Popen(
            argv,
            executable=f"/proc/self/fd/{fd}",
            pass_fds=(fd,),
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


def held_verify_input(path: Path, expected: tuple) -> tuple:
    mark = identity(path.lstat())
    need(
        path.resolve(strict=True) == path
        and stat.S_ISREG(mark[2])
        and mark[3] == 1
        and mark[4] == os.geteuid()
        and stat.S_IMODE(mark[2]) == 0o400
        and mark[6] == expected[0],
        "private-attestation-input-shape",
    )
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW | os.O_CLOEXEC)
    try:
        verify_input_rejoin(path, fd, mark, expected)
    except BaseException:
        os.close(fd)
        raise
    return fd, mark, expected


def verify_input_rejoin(path: Path, fd: int, mark: tuple, expected: tuple):
    need(
        identity(os.fstat(fd)) == mark == identity(path.lstat()) and mark[6] == expected[0],
        "private-attestation-input-mark",
    )
    raw = os.pread(fd, expected[0] + 1, 0)
    need(
        len(raw) == expected[0]
        and sha(raw) == expected[1]
        and os.pread(fd, expected[0] + 1, 0) == raw
        and os.pread(fd, 1, expected[0]) == b""
        and identity(os.fstat(fd)) == mark == identity(path.lstat()),
        "private-attestation-input-pin",
    )


def prepare_trusted_root(work: Path, path: Path, tls: RootTLS) -> dict:
    need(type(tls) is RootTLS and tls.work == work and tls.trust_pin is None, "private-tuf-single-use")
    try:
        out, err = invoke_private_gh(work, path, tls, "trusted-root", expected_private_args(work, "trusted-root"), 85)
        need(not err, "private-tuf-stderr")
        scopes = trusted_root_inventory(out)
        target = work / "trusted_root.jsonl"
        exclusive(target, out)
        tls.trust_mark = identity(target.lstat())
        tls.trust_pin = (len(out), sha(out))
        tls.rejoin()
        return {"sha256": tls.trust_pin[1], "extent": tls.trust_pin[0], "scopes": scopes}
    except BaseException:
        tls.phase = "UNKNOWN"
        raise


def invoke_private_gh(work: Path, path: Path, tls: RootTLS, label: str, args: list, timeout: int) -> tuple:
    # Validate command and fixed role BEFORE any named tool contact.
    need(
        type(args) is list
        and args == expected_private_args(work, label)
        and path == work / PRIVATE_NAME / "gh"
        and type(tls) is RootTLS
        and tls.work == work
        and type(timeout) is int
        and timeout == {"gh-version": 15, "trusted-root": 85, "attestation": 90}[label],
        "gh-private-invoke-authority",
    )
    inputs = {}
    try:
        tls.rejoin()
        if label == "attestation":
            need(tls.trust_pin is not None and tls.trust_mark is not None, "private-tuf-required")
            for name, pin in (
                (NAME, (222806, WHEEL_SHA)),
                ("bundle.json", (9553, BUNDLE_SHA)),
                ("trusted_root.jsonl", tls.trust_pin),
            ):
                target = work / name
                inputs[target] = held_verify_input(target, pin)
        observed = private_gh_observation(work, path)
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC)
        try:
            mark = observed[0]
            need(
                identity(os.fstat(fd)) == mark == identity(path.lstat())
                and private_fd_digest(fd, mark) == GH_BINARY_SHA
                and private_fd_digest(fd, mark) == GH_BINARY_SHA,
                "gh-private-invoke-pin",
            )
            tls.rejoin()
            for target, (input_fd, input_mark, expected) in inputs.items():
                verify_input_rejoin(target, input_fd, input_mark, expected)
            result = _run_private_child(label, [str(path), *args], work, timeout, fd, tls)
            need(
                identity(os.fstat(fd)) == mark == identity(path.lstat())
                and private_fd_digest(fd, mark) == GH_BINARY_SHA
                and private_gh_observation(work, path) == observed,
                "gh-private-invoke-postjoin",
            )
            tls.rejoin()
        finally:
            os.close(fd)
        need(identity(path.lstat()) == mark, "gh-private-invoke-close")
        for target in reversed(tuple(inputs)):
            input_fd, input_mark, expected = inputs.pop(target)
            try:
                verify_input_rejoin(target, input_fd, input_mark, expected)
            finally:
                os.close(input_fd)
            need(identity(target.lstat()) == input_mark, "private-attestation-input-close")
        return result
    except BaseException:
        tls.phase = "UNKNOWN"
        raise
    finally:
        # Only original owned remaining FD slots, retired once without any named contact.
        # A failed close remains UNKNOWN and never permits a successor.
        uncertain_close = False
        for target in reversed(tuple(inputs)):
            input_fd, _mark, _expected = inputs.pop(target)
            try:
                os.close(input_fd)
            except OSError:
                uncertain_close = True
        if uncertain_close:
            tls.phase = "UNKNOWN"
            raise Hold("private-attestation-input-retire-unknown")
