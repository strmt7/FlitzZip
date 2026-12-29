"""Hosted-only acquisition and isolated exact Pillow source wheel qualification.

The input manifest is a closed list of actual SHA-256 publisher bytes; the
publisher build runs only inside the fixed digest-pinned networkless image.
No release, artifact upload, production lock mutation, or advisory disposition.
"""

from __future__ import annotations

import hashlib
import http.client
import io
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib
from pathlib import Path

MANIFEST = (26806, "c32fffc74215ad31c6999763d871411c9f0fdc53b17c9524c273eddfe641b80f")
BUILD = (97172, "b05bc55a6830dd04413ec64fc58020fbbc4264b047ab7501eca934f79d4c5a92")
OVERLAY = (9854, "38a97f115d7ad4c5cb949d18bfb22ef920f58ec7bfd27d22e603fbf2afc37ec0")
RECIPE = (4637, "3f6d48d234c02b55f2499eeec87f05718d0becfbf8b35a5373db9d34256eb687")
IMAGE = "quay.io/pypa/manylinux_2_28_x86_64@sha256:4131ddd7acb9c6c966af02fe7e71edc51e078c2d41f475966697676430bfa2ae"
IMAGE_CONFIG_ID = "sha256:2dd9abc548ed649a3b7bdbb0d503b7703ede72d0bc6429d70e756612959b98f8"
IMAGE_MANIFEST_ID = IMAGE.partition("@")[2]
IMAGE_MANIFEST_MEDIA_TYPE = "application/vnd.docker.distribution.manifest.v2+json"
IMAGE_MANIFEST_BYTES = 5125
IMAGE_CONFIG_BYTES = 13521
DOCKER_VERSION = "29.4.2"
DOCKER_CLIENT_COMMITS = ("055a478", "055a478ea9010a19d0d4674c0d0e87ade37a4223")
DOCKER_SERVER_COMMITS = ("d329809", "d3298094ac5111e5d67517a252d291d27543e408")
IMAGE_ROOTFS = [
    "sha256:65243b98e61ad6a40ce47103ed4effa702d8dc0aab0881a2ccb01fee7e6568d5",
    "sha256:d704e5e8aaf67606e8719f9f0426850b1316eaf6b79f19fedf37d36106d22f5d",
    "sha256:81dd42b53e4df75fb03917a35cb98a0eefe011fbb7ab3624830d240b2391498c",
    "sha256:5f70bf18a086007016e948b04aed3b82103a36bea41755b6cddfaf10ace3c6ef",
    "sha256:bf2930f46236c264f411ead37ae2f56850277b8500d3a344980e36cd854e3db2",
    "sha256:c3e87ca0f8018b8e09e0be9651fabaca37ddacc726415be7f806f51d737a21e1",
    "sha256:471195f850fb972f51e4703f15f4fc4b92c917760d840fb786025b7554a28098",
    "sha256:350b9b661f593a61a6da1ec1f0f30c483ff8dc3ed2711315084faa7ee0bada70",
    "sha256:36bdd67d36ca3e6bf347e5c2f8f87d5bb7d468bef8449cd3b21f61850eb2cfe6",
    "sha256:332c33cdc0e726f843eca51b20d7d3bbb3a311731c430f11718250ca0648a8d2",
    "sha256:4fb887538cad4946444712ad61adfcf621be967ee59545b7f62ce3094e548c3f",
    "sha256:de62f918a538b83cdc780e0f17667894fa9df14517dfac9a7c3c51ea4a9434bd",
    "sha256:1fcdbb2f5ec83243cb2312b0eea6e55aad776e5ac4294bd42d8ecbbbf26d40a6",
    "sha256:c0564c206c1f11b9c97f866bde53014a575a89dcd5bff7d77ad61d0b0c8b93be",
    "sha256:5f70bf18a086007016e948b04aed3b82103a36bea41755b6cddfaf10ace3c6ef",
    "sha256:5f70bf18a086007016e948b04aed3b82103a36bea41755b6cddfaf10ace3c6ef",
    "sha256:f590fc7e44a4401a3f4e622af36c5e57a56d067f709cb8a5684bf74ad2591287",
    "sha256:6c8eb375cba827524c09ffe9b17037ac0c8429a8c22f93b7530ea22ed38b3855",
    "sha256:ab36c3b8ed3cd59860ec04b4fc9ec2e7163e20f66d1b98755c75eb50ce6317c5",
    "sha256:62845c16bb0b4f28bc8c0aeeaa58bc140dae152ab7e2014aaba7755ea1f566d8",
    "sha256:d9469dd81b4f99334fcb988c26d30eb62c8f630c94a4a1c60824a4c2a529e6f3",
    "sha256:9f30418d29809c13c30d715640108b7e363764d95deb37036d187d63376900d2",
    "sha256:fefc13c2a74159e736010e666388b537522afa167a26f3837f79ce9e315c5b33",
]
IMAGE_ALL_ENV = [
    "PATH=/opt/clang/bin:/opt/rh/gcc-toolset-14/root/usr/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
    "LANG=en_US.UTF-8",
    "AUDITWHEEL_POLICY=manylinux_2_28",
    "AUDITWHEEL_ARCH=x86_64",
    "AUDITWHEEL_PLAT=manylinux_2_28_x86_64",
    "LC_ALL=en_US.UTF-8",
    "LANGUAGE=en_US.UTF-8",
    "DEVTOOLSET_ROOTPATH=/opt/rh/gcc-toolset-14/root",
    "LD_LIBRARY_PATH=/opt/rh/gcc-toolset-14/root/usr/lib64:/opt/rh/gcc-toolset-14/root/usr/lib:/opt/rh/gcc-toolset-14/root/usr/lib64/dyninst:/opt/rh/gcc-toolset-14/root/usr/lib/dyninst",
    "PKG_CONFIG_PATH=/usr/local/lib/pkgconfig",
    "PIPX_DISABLE_SHARED_LIBS_AUTO_UPGRADE=1",
    "SSL_CERT_FILE=/opt/_internal/certs.pem",
]
IMAGE_COMPILER_ENV = (
    "PATH=/opt/clang/bin:/opt/rh/gcc-toolset-14/root/usr/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
    "DEVTOOLSET_ROOTPATH=/opt/rh/gcc-toolset-14/root",
    "LD_LIBRARY_PATH=/opt/rh/gcc-toolset-14/root/usr/lib64:/opt/rh/gcc-toolset-14/root/usr/lib:"
    "/opt/rh/gcc-toolset-14/root/usr/lib64/dyninst:/opt/rh/gcc-toolset-14/root/usr/lib/dyninst",
)
REPO = "strmt7/FlitzZip"
WORKFLOW = ".github/workflows/pillow-security-wheel-qualification.yml"
STOCK_WORKFLOW = ".github/workflows/pillow-security-stock-qualification.yml"
OWNER = "strmt7"
INPUT_CAP = 140 * 1024 * 1024
LOG_CAP = 8 * 1024 * 1024
PHASE = "provider-host"
MIN_FREE = 12 * 1024 * 1024 * 1024
POST_PULL_FREE = 8 * 1024 * 1024 * 1024
HOSTS = {
    "raw.githubusercontent.com",
    "storage.googleapis.com",
    "chromium.googlesource.com",
    "download.videolan.org",
    "files.pythonhosted.org",
}
DOCKER = Path("/usr/bin/docker")
GIT = Path("/usr/bin/git")
REPO_ROLES = {
    "tools/pillow_security_wheel_build.py": BUILD,
    "tools/pillow_security_backport.py": OVERLAY,
    "third_party/upstream/pillow/13.0.0/backport.json": RECIPE,
    "third_party/upstream/pillow/13.0.0/linux-wheel-inputs.json": MANIFEST,
}


def need(ok):
    if not ok:
        raise ValueError("fixed hosted Pillow qualification admission")


def exact_path(name):
    need(type(name) is str and 0 < len(name.encode("utf-8", "strict")) <= 1024)
    need(re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*", name) is not None)
    need(all(part not in (".", "..") for part in name.split("/")))
    return name


def stamp(s):
    return s.st_dev, s.st_ino, s.st_size, s.st_mode, s.st_uid, s.st_gid, s.st_nlink, s.st_mtime_ns, s.st_ctime_ns


def body(path, maximum, single=True):
    s = path.lstat()
    need(
        path.resolve(strict=True) == path
        and stat.S_ISREG(s.st_mode)
        and (not single or s.st_nlink == 1)
        and 0 <= s.st_size <= maximum
    )
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(s))
        raw = stream.read(s.st_size + 1)
        need(stamp(os.fstat(stream.fileno())) == stamp(s))
    need(len(raw) == s.st_size and stamp(path.lstat()) == stamp(s))
    return raw, stamp(s)


def output_directory(path, owner, group):
    info = path.lstat()
    need(
        path.resolve(strict=True) == path
        and stat.S_ISDIR(info.st_mode)
        and stat.S_IMODE(info.st_mode) == 0o700
        and info.st_uid == owner
        and info.st_gid == group
    )
    return info.st_dev, info.st_ino, info.st_mode, info.st_uid, info.st_gid


def output_file(path, group):
    info = path.lstat()
    need(
        path.resolve(strict=True) == path
        and stat.S_ISREG(info.st_mode)
        and info.st_nlink == 1
        and info.st_uid == 0
        and info.st_gid == group
        and stat.S_IMODE(info.st_mode) == 0o640
    )
    return stamp(info)


def output_body(path, maximum, group):
    expected = output_file(path, group)
    raw, mark = body(path, maximum)
    need(mark == expected == output_file(path, group))
    return raw


def pin(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()


def read_source(workspace, name, expected):
    raw, mark = body(workspace / exact_path(name), 2 * expected[0])
    canonical = raw.replace(b"\r\n", b"\n")
    need(raw in (canonical, canonical.replace(b"\n", b"\r\n")) and pin(canonical) == expected)
    return canonical, mark


def write(path, raw):
    need(path.parent.resolve(strict=True) == path.parent)
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600), "wb") as stream:
        need(stream.write(raw) == len(raw))


def write_json(path, value):
    raw = (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()
    write(path, raw)
    need(body(path, len(raw))[0] == raw)


LIBYUV_NAME = "nested/libyuv.tar.gz"
LIBYUV_URL = "https://chromium.googlesource.com/libyuv/libyuv/+archive/644251f252a84bf8ce91ff0aca86a9b16b069ab8.tar.gz"
LIBYUV_COMMIT = "644251f252a84bf8ce91ff0aca86a9b16b069ab8"
LIBYUV_NATIVE_TREE = "ba22b636166dc16532fcc9d5a9524117432d1782"
LIBYUV_BASELINE = (598461, "b0839a529db85c4a0eb396b4e12e1f2179febebf97e90b0580ac31549734aeb3")
LIBYUV_COMPRESSED_CAP = 1024 * 1024
LIBYUV_TAR_CAP = 8 * 1024 * 1024
LIBYUV_STRONG_TREE = {
    "regular": 187,
    "directories": 17,
    "bytes": 5390848,
    "executables": 7,
    "manifestBytes": 20324,
    "manifestSha256": "608a0e4285f3d2487dc0cf3e75e55abb5f4fb56689100fc3c495bfc325353427",
}
LIBYUV_ENVELOPE = {
    "policy": "fixed-primary-commit-canonical-strong-tree-v1",
    "maximumCompressedBytes": LIBYUV_COMPRESSED_CAP,
    "maximumTarBytes": LIBYUV_TAR_CAP,
}


class LibyuvHold(ValueError):
    def __init__(self, label):
        self.label = label
        super().__init__(label)


def libyuv_need(ok, label):
    if not ok:
        raise LibyuvHold(label)


def libyuv_role(row):
    """The one explicitly variable transport envelope; source authority stays fixed."""
    libyuv_need(
        type(row) is dict
        and row.get("name") == LIBYUV_NAME
        and row.get("url") == LIBYUV_URL
        and (row.get("bytes"), row.get("sha256")) == LIBYUV_BASELINE
        and type(row.get("provenance")) is dict,
        "role",
    )
    provenance = row["provenance"]
    libyuv_need(
        provenance.get("sourceCommit") == LIBYUV_COMMIT
        and provenance.get("gitTree") == LIBYUV_NATIVE_TREE
        and provenance.get("verifiedStrongTree") == LIBYUV_STRONG_TREE
        and provenance.get("compressionAdmission") == LIBYUV_ENVELOPE,
        "provenance",
    )


def parse_libyuv_archive(raw):
    """Inert exact source-tree admission, independent of gzip/PAX timestamp bytes."""
    libyuv_need(type(raw) is bytes and 0 < len(raw) <= LIBYUV_COMPRESSED_CAP, "compressed-extent")
    try:
        decoder = zlib.decompressobj(31)
        expanded = decoder.decompress(raw, LIBYUV_TAR_CAP + 1)
    except zlib.error:
        raise LibyuvHold("gzip") from None
    libyuv_need(
        decoder.eof
        and not decoder.unused_data
        and not decoder.unconsumed_tail
        and 0 < len(expanded) <= LIBYUV_TAR_CAP
        and len(expanded) % 512 == 0,
        "gzip-closure",
    )
    rows, files, directories, seen = [], [], set(), set()
    total = 0
    try:
        with tarfile.open(fileobj=io.BytesIO(expanded), mode="r:") as archive:
            for member in archive:
                name = member.name.rstrip("/")
                libyuv_need(
                    type(name) is str
                    and 0 < len(name) <= 1024
                    and re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*", name) is not None
                    and all(part not in ("", ".", "..") for part in name.split("/")),
                    "path",
                )
                libyuv_need(name not in seen and len(seen) < 204, "member-roster")
                seen.add(name)
                libyuv_need(
                    member.type in (tarfile.REGTYPE, tarfile.DIRTYPE)
                    and not member.sparse
                    and member.uid == 0
                    and member.gid == 0
                    and not member.uname
                    and not member.gname
                    and set(member.pax_headers) <= {"mtime"}
                    and all(
                        re.fullmatch(r"[0-9]{1,12}(?:\.[0-9]{1,9})?", value) is not None
                        for value in member.pax_headers.values()
                    ),
                    "member-metadata",
                )
                if member.isdir():
                    libyuv_need(member.size == 0 and member.mode & 0o7777 == 0o755, "directory-mode")
                    directories.add(name)
                    continue
                mode = member.mode & 0o7777
                libyuv_need(mode in (0o644, 0o755) and 0 <= member.size <= 5390848 - total, "file-mode-extent")
                total += member.size
                stream = archive.extractfile(member)
                libyuv_need(stream is not None, "file-body")
                with stream:
                    data = stream.read(member.size + 1)
                    libyuv_need(len(data) == member.size and not stream.read(1), "file-body")
                native_mode = "100755" if mode == 0o755 else "100644"
                rows.append([name, native_mode, len(data), hashlib.sha256(data).hexdigest()])
                files.append((name, native_mode, data))
            libyuv_need(0 <= archive.offset <= len(expanded) - 1024 and archive.offset % 512 == 0, "tar-offset")
            tail = expanded[archive.offset :]
            libyuv_need(not archive.pax_headers and len(tail) >= 1024 and not any(tail), "tar-closure")
    except (tarfile.TarError, OSError, UnicodeError):
        raise LibyuvHold("tar") from None
    rows.sort(key=lambda row: row[0].encode("utf-8"))
    parent_dirs = {"/".join(row[0].split("/")[:index]) for row in rows for index in range(1, len(row[0].split("/")))}
    libyuv_need(parent_dirs == directories, "directory-closure")
    canonical = (json.dumps(rows, ensure_ascii=True, separators=(",", ":")) + "\n").encode()
    observed = {
        "regular": len(rows),
        "directories": len(directories),
        "bytes": total,
        "executables": sum(row[1] == "100755" for row in rows),
        "manifestBytes": len(canonical),
        "manifestSha256": hashlib.sha256(canonical).hexdigest(),
    }
    libyuv_need(observed == LIBYUV_STRONG_TREE, "strong-manifest")
    return observed, sorted(directories, key=lambda name: (name.count("/"), name)), files


class SourceHold(Exception):
    """Fixed typed source admission result; never carries a publisher response or URL."""

    def __init__(self, predicate, kind="ADMISSION", http_status=0):
        self.predicate = predicate
        self.kind = kind
        self.http_status = http_status
        super().__init__(predicate)


def source_need(ok, predicate):
    if not ok:
        raise SourceHold(predicate)


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, message, headers, new_url):
        raise SourceHold("redirect", "HTTP", code if type(code) is int and 300 <= code <= 399 else 0)


def acquire(input_dir, row, deadline):
    predicate = "row-shape"
    try:
        source_need(
            set(row) <= {"name", "url", "bytes", "sha256", "provenance"}
            and set(row) >= {"name", "url", "bytes", "sha256"},
            predicate,
        )
        predicate = "role-name"
        name = exact_path(row["name"])
        predicate = "extent-digest"
        extent, expected = row["bytes"], row["sha256"]
        source_need(
            type(extent) is int
            and 0 < extent <= INPUT_CAP
            and type(expected) is str
            and re.fullmatch(r"[a-f0-9]{64}", expected) is not None,
            predicate,
        )
        variable_envelope = name == LIBYUV_NAME
        if variable_envelope:
            libyuv_role(row)
            limit = LIBYUV_COMPRESSED_CAP
        else:
            source_need("compressionAdmission" not in (row.get("provenance") or {}), "fixed-envelope-only")
            limit = extent
        release_sha512 = None
        if name == "nested/aom.tar.gz":
            predicate = "release-sha512-pin"
            release_sha512 = row["provenance"]["releaseSha512"]
            source_need(type(release_sha512) is str and re.fullmatch(r"[a-f0-9]{128}", release_sha512), predicate)
        predicate = "url-authority"
        url = urllib.parse.urlsplit(row["url"])
        source_need(
            url.scheme == "https"
            and url.hostname in HOSTS
            and url.port in (None, 443)
            and url.username is None
            and url.password is None
            and not url.query
            and not url.fragment,
            predicate,
        )
        predicate = "destination"
        target = input_dir / name
        target.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        source_need(target.parent.resolve(strict=True) == target.parent, predicate)
        predicate = "request"
        req = urllib.request.Request(
            row["url"], headers={"User-Agent": "FlitzZip-Pillow-Qualification/1", "Accept-Encoding": "identity"}
        )
        n = 0
        digest = hashlib.sha256()
        release_digest = hashlib.sha512() if release_sha512 is not None else None
        predicate = "deadline-before-open"
        source_need(time.monotonic() < deadline, predicate)
        predicate = "transport-open"
        with urllib.request.build_opener(NoRedirect()).open(req, timeout=30) as response:
            predicate = "response-identity"
            source_need(response.status == 200 and response.geturl() == row["url"], predicate)
            predicate = "response-length"
            reported = response.headers.get("Content-Length")
            if reported is not None:
                source_need(re.fullmatch(r"[0-9]{1,12}", reported) is not None, predicate)
                reported = int(reported)
                source_need(0 < reported <= limit if variable_envelope else reported == extent, predicate)
            predicate = "destination-create"
            with os.fdopen(
                os.open(target, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600), "wb"
            ) as stream:
                while True:
                    predicate = "response-read"
                    raw = response.read(65536)
                    if not raw:
                        break
                    predicate = "deadline"
                    source_need(time.monotonic() < deadline, predicate)
                    predicate = "stream-extent"
                    n += len(raw)
                    source_need(n <= limit, predicate)
                    digest.update(raw)
                    if release_digest is not None:
                        release_digest.update(raw)
                    predicate = "destination-write"
                    source_need(stream.write(raw) == len(raw), predicate)
        predicate = "deadline-after-read"
        source_need(time.monotonic() < deadline, predicate)
        predicate = "final-extent"
        source_need(0 < n <= limit if variable_envelope else n == extent, predicate)
        source_need(reported is None or n == reported, "final-response-length")
        actual_sha = digest.hexdigest()
        predicate = "final-sha256"
        if not variable_envelope:
            source_need(actual_sha == expected, predicate)
        if release_digest is not None:
            predicate = "final-release-sha512"
            source_need(release_digest.hexdigest() == release_sha512, predicate)
        predicate = "final-held-pin"
        held = body(target, limit)[0]
        source_need(pin(held) == (n, actual_sha), predicate)
        if variable_envelope:
            predicate = "libyuv-strong-tree"
            observed, _, _ = parse_libyuv_archive(held)
            return {"name": name, "bytes": n, "sha256": actual_sha, "strongTree": observed}
        return {"name": name, "bytes": n, "sha256": expected}
    except LibyuvHold as error:
        raise SourceHold("libyuv-" + error.label) from None
    except SourceHold:
        raise
    except urllib.error.HTTPError as error:
        code = error.code if type(error.code) is int and 100 <= error.code <= 599 else 0
        raise SourceHold(predicate, "HTTP", code) from None
    except urllib.error.URLError:
        raise SourceHold(predicate, "TRANSPORT") from None
    except http.client.HTTPException:
        raise SourceHold(predicate, "HTTP_PROTOCOL") from None
    except TimeoutError:
        raise SourceHold(predicate, "TIMEOUT") from None
    except OSError:
        raise SourceHold(predicate, "IO") from None
    except (ValueError, UnicodeError, KeyError, TypeError):
        raise SourceHold(predicate, "INPUT") from None


def run(cwd, env, label, argv, seconds, receipts):
    need(type(argv) is list and argv and Path(argv[0]).is_absolute())
    need(re.fullmatch(r"[a-z0-9-]+", label) is not None)
    out, err = cwd / (label + ".stdout"), cwd / (label + ".stderr")
    with out.open("xb") as stdout, err.open("xb") as stderr:
        child = subprocess.run(
            argv, cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=stdout, stderr=stderr, timeout=seconds, check=False
        )
    raw_out = body(out, LOG_CAP)[0]
    raw_err = body(err, LOG_CAP)[0]
    receipt = {"label": label, "rc": child.returncode, "stdout": pin(raw_out), "stderr": pin(raw_err)}
    write_json(cwd / (label + ".receipt.json"), receipt)
    receipts.append(receipt)
    return child.returncode, raw_out, raw_err


DOCKER_VERSION_FIELDS = (
    "client_version_match",
    "server_version_match",
    "client_commit_match",
    "server_commit_match",
    "client_platform_match",
    "server_platform_match",
    "server_api_match",
)


def version_receipt_admitted(row):
    return (
        type(row) is dict
        and set(row) == {"version_rc", "state", *DOCKER_VERSION_FIELDS}
        and type(row["version_rc"]) is int
        and row["version_rc"] == 0
        and row["state"] == "ADMITTED"
        and all(row[name] is True for name in DOCKER_VERSION_FIELDS)
    )


def docker_version_receipt(value, rc):
    """Fixed stock CLI/daemon evidence; never export the raw version record."""
    client = value.get("Client") if type(value) is dict else None
    server = value.get("Server") if type(value) is dict else None
    client = client if type(client) is dict else {}
    server = server if type(server) is dict else {}
    row = {
        "version_rc": rc,
        "client_version_match": client.get("Version") == DOCKER_VERSION,
        "server_version_match": server.get("Version") == DOCKER_VERSION,
        "client_commit_match": client.get("GitCommit") in DOCKER_CLIENT_COMMITS,
        "server_commit_match": server.get("GitCommit") in DOCKER_SERVER_COMMITS,
        "client_platform_match": client.get("Os") == "linux" and client.get("Arch") == "amd64",
        "server_platform_match": server.get("Os") == "linux" and server.get("Arch") == "amd64",
        "server_api_match": server.get("ApiVersion") == "1.54",
    }
    row["state"] = (
        "ADMITTED"
        if type(rc) is int and rc == 0 and all(row[name] is True for name in DOCKER_VERSION_FIELDS)
        else "HOLD"
    )
    return row


def image_inspection_receipt(images, rc, version):
    """Admit only the exact manifest-target representation of the fixed stock engine."""
    image = images[0] if type(images) is list and len(images) == 1 and type(images[0]) is dict else {}
    single = bool(image)
    digests = image.get("RepoDigests")
    digest_shape = type(digests) is list and 0 < len(digests) <= 4096 and all(type(x) is str for x in digests)
    descriptor = image.get("Descriptor")
    descriptor = descriptor if type(descriptor) is dict else {}
    rootfs = image.get("RootFS")
    rootfs = rootfs if type(rootfs) is dict else {}
    layers = rootfs.get("Layers")
    layer_shape = type(layers) is list and len(layers) <= 4096 and all(type(x) is str for x in layers)
    cfg = image.get("Config")
    cfg = cfg if type(cfg) is dict else {}
    env = cfg.get("Env")
    env_shape = type(env) is list and len(env) <= 4096 and all(type(x) is str for x in env)
    expected = {item.partition("=")[0]: item for item in IMAGE_COMPILER_ENV}
    selected = {key: [item for item in env if item.partition("=")[0] == key] if env_shape else [] for key in expected}
    counts = {key: len(items) for key, items in selected.items()}
    matches = {key: items == [expected[key]] for key, items in selected.items()}
    row = {
        "inspect_rc": rc,
        "engine_version_admitted": version_receipt_admitted(version),
        "single_image": single,
        "architecture_match": image.get("Architecture") == "amd64",
        "os_match": image.get("Os") == "linux",
        "repo_digests_shape": digest_shape,
        "repo_digest_match": digest_shape and digests.count(IMAGE) == 1,
        "config_id_match_diagnostic": image.get("Id") == IMAGE_CONFIG_ID,
        "manifest_target_id_match": image.get("Id") == IMAGE_MANIFEST_ID,
        "descriptor_digest_match": descriptor.get("digest") == IMAGE_MANIFEST_ID,
        "descriptor_media_type_match": descriptor.get("mediaType") == IMAGE_MANIFEST_MEDIA_TYPE,
        "descriptor_size_match": type(descriptor.get("size")) is int and descriptor["size"] == IMAGE_MANIFEST_BYTES,
        "rootfs_type_match": rootfs.get("Type") == "layers",
        "rootfs_shape": layer_shape,
        "rootfs_count": len(layers) if layer_shape else 0,
        "rootfs_ordered_match": layer_shape and layers == IMAGE_ROOTFS,
        "environment_shape": env_shape,
        "environment_count": len(env) if env_shape else 0,
        "environment_ordered_match": env_shape and env == IMAGE_ALL_ENV,
        "config_entrypoint_match": cfg.get("Entrypoint") == ["manylinux-entrypoint"],
        "config_cmd_match": cfg.get("Cmd") == ["/bin/bash"],
        "config_workdir_match": cfg.get("WorkingDir") == "/",
        "config_user_match": cfg.get("User", "") == "",
        "selected_environment_count": sum(counts.values()),
        "key_counts": counts,
        "key_matches": matches,
    }
    row["state"] = (
        "ADMITTED"
        if type(rc) is int
        and rc == 0
        and all(
            row[name] is True
            for name in (
                "engine_version_admitted",
                "single_image",
                "architecture_match",
                "os_match",
                "repo_digest_match",
                "manifest_target_id_match",
                "descriptor_digest_match",
                "descriptor_media_type_match",
                "descriptor_size_match",
                "rootfs_type_match",
                "rootfs_ordered_match",
                "environment_ordered_match",
                "config_entrypoint_match",
                "config_cmd_match",
                "config_workdir_match",
                "config_user_match",
            )
        )
        and all(matches.values())
        else "HOLD"
    )
    return row


def inspect(cwd, env, identifier, label, receipts):
    rc, out, _ = run(cwd, env, label, [str(DOCKER), "container", "inspect", identifier], 30, receipts)
    need(rc == 0)
    value = json.loads(out)
    need(type(value) is list and len(value) == 1 and value[0]["Id"] == identifier)
    return value[0]


STOCK_ROLES = {
    "python.h",
    "pyconfig.h",
    "gcc",
    "g++",
    "cmake",
    "make",
    "cp",
    "patch",
    "tar",
    "unxz",
    "auditwheel",
    "patchelf",
    "ldconfig",
    "gcc-library-lib-dyninst",
    "gcc-library-lib64-dyninst",
    "gcc-library-lib",
    "gcc-library-lib64",
}
STOCK_PREDICATES = {
    "header-present",
    "lookup",
    "resolve",
    "stat",
    "regular",
    "link-count",
    "extent",
    "held-identity",
    "compiler-role",
    "compiler-canonical",
    "compiler-owner-mode",
    "compiler-kind-exec",
    "compiler-acl-capability",
    "compiler-reference-range",
    "compiler-directory-cap",
    "compiler-unlisted-alias",
    "compiler-alias-canonical",
    "compiler-alias-stamp",
    "compiler-alias-set",
    "compiler-fd-stamp",
    "compiler-read-extent",
    "compiler-byte-equality",
    "compiler-repeat",
    "compiler-directory-repeat",
    "compiler-io",
    "library-repeat",
    "library-permission-io",
    "library-resolve",
    "library-lstat",
    "library-absent",
    "library-parent-scope",
    "library-parent-custody",
}

STOCK_HOLD_MARKER = (
    "PILLOW_SECURITY_WHEEL state=HOLD phase=stock-toolchain distribution=NO production_lock=NO advisory_closure=NO"
)
STOCK_PREFLIGHT_PATTERN = re.compile(
    rb"PILLOW_SECURITY_WHEEL_STOCK_PREFLIGHT state=OBSERVED tools=11 required_library_dirs=2 "
    rb"dyninst_lib64=(PRESENT|ABSENT) dyninst_lib=(PRESENT|ABSENT) source_execution=NO\n"
)


def stock_preflight_row(raw):
    if type(raw) is not bytes:
        return None
    match = STOCK_PREFLIGHT_PATTERN.fullmatch(raw)
    if match is None:
        return None
    return tuple(value.decode("ascii") for value in match.groups())


def stock_hold_row(line):
    stock = re.fullmatch(
        r"PILLOW_SECURITY_WHEEL_STOCK_HOLD role=([a-z0-9.+-]+) predicate=([a-z-]+) "
        r"links=([0-9]{1,10}) extent=([0-9]{1,19})",
        line,
    )
    if stock and stock[1] in STOCK_ROLES and stock[2] in STOCK_PREDICATES:
        links, extent = int(stock[3]), int(stock[4])
        if links <= 2147483647 and extent <= 2**63 - 1:
            return stock[1], stock[2], links, extent
    return None


FRIBIDI_MARKER = b"PILLOW_SECURITY_WHEEL_FRIBIDI_METADATA "
FRIBIDI_SCHEMA = "flitz-pillow-fribidi-metadata/1"
FRIBIDI_HOLD_MARKER = (
    b"PILLOW_SECURITY_WHEEL state=HOLD phase=stock-fribidi-metadata "
    b"distribution=NO production_lock=NO advisory_closure=NO\n"
)


def fribidi_metadata_row(raw, rc):
    """Accept only the closed value-free stock metadata receipt."""
    if type(raw) is not bytes or type(rc) is not int or rc not in (0, 78) or not 1 <= len(raw) <= 8192:
        return None
    if rc == 78:
        if not raw.endswith(FRIBIDI_HOLD_MARKER):
            return None
        raw = raw[: -len(FRIBIDI_HOLD_MARKER)]
    if not raw.startswith(FRIBIDI_MARKER) or not raw.endswith(b"\n") or raw.count(b"\n") != 1:
        return None
    payload = raw[len(FRIBIDI_MARKER) : -1]
    try:
        value = json.loads(payload)
        need(
            type(value) is dict
            and set(value)
            == {
                "schema",
                "state",
                "nominal",
                "cache",
                "notices",
                "heldBytes",
                "physicalRepeat",
                "runtimeLoaded",
                "advisoryClosure",
            }
        )
        need(payload == json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii"))
        need(value["schema"] == FRIBIDI_SCHEMA and value["physicalRepeat"] is True)
        need(value["runtimeLoaded"] is False and value["advisoryClosure"] is False)
        need(type(value["nominal"]) is list and len(value["nominal"]) == 21)
        need(type(value["notices"]) is list and len(value["notices"]) == 2)
        held = 0
        uncertain = False

        def row_pin(row, size, maximum, statuses):
            need(type(row) is list and len(row) == size)
            status, extent, digest = row[:3]
            need(type(status) is str and status in statuses and type(extent) is int)
            if status in ("ABSENT", "DANGLING"):
                need(extent == 0 and digest is None)
            else:
                need(0 < extent <= maximum and type(digest) is str and re.fullmatch(r"[a-f0-9]{64}", digest))
            return status, extent

        for row in value["nominal"]:
            status, extent = row_pin(row, 4, 32 * 1024 * 1024, ("ABSENT", "DANGLING", "LINK", "REGULAR"))
            held += extent
            parsed = row[3]
            if status in ("ABSENT", "DANGLING"):
                need(parsed is None)
                uncertain |= status == "DANGLING"
            elif parsed is None:
                uncertain = True
            else:
                need(type(parsed) is list and len(parsed) == 3 and all(type(n) is int for n in parsed))
                need(parsed[0] in (0, 1) and 0 <= parsed[1] <= 63 and 0 <= parsed[2] <= 3)
        cache = value["cache"]
        status, extent = row_pin(cache, 4, 4 * 1024 * 1024, ("ABSENT", "REGULAR"))
        held += extent
        parsed = cache[3]
        if status == "ABSENT":
            need(parsed is None)
        elif parsed is None:
            uncertain = True
        else:
            need(type(parsed) is list and len(parsed) == 3 and all(type(n) is int for n in parsed))
            need(0 <= parsed[2] <= parsed[1] <= parsed[0] <= 32768)
            uncertain |= parsed[2] != 0
        for row in value["notices"]:
            _, extent = row_pin(row, 3, 4 * 1024 * 1024, ("ABSENT", "REGULAR"))
            held += extent
        need(type(value["heldBytes"]) is int and held == value["heldBytes"] and held <= 64 * 1024 * 1024)
        need(value["state"] == ("HOLD" if uncertain else "OBSERVED"))
        need(rc == (78 if uncertain else 0))
        return value
    except (ValueError, TypeError, KeyError, UnicodeError, RecursionError):
        return None


# Closed diagnostic grammar only: the candidate has already failed. Neither
# its raw streams nor any exception, dependency name, value or path is exported.
RUNTIME_ZERO = frozenset(
    {
        "import-stdlib",
        "import-image",
        "import-image-math",
        "import-features",
        "import-pil",
        "version",
        "module-query",
        "module-extra",
        "codec-query",
        "codec-extra",
        "feature-query",
        "feature-extra",
        "codec-image",
        "codec-image-data",
        "summary",
    }
)
RUNTIME_ROSTER_MISSING = {"module-missing": 6, "codec-missing": 4, "feature-missing": 6}
RUNTIME_INTEGER = frozenset({"integer-image-x", "integer-image-y", "integer-div", "integer-mod"})
RUNTIME_CODEC = frozenset(
    {
        "codec-buffer",
        "codec-save",
        "codec-extent",
        "codec-rewind",
        "codec-open",
        "codec-load",
        "codec-size",
        "codec-mode",
        "codec-format",
        "codec-lossless",
        "codec-close",
        "codec-count",
    }
)
RUNTIME_STREAM_CAP = 32 * 1024 * 1024


def runtime_failure_observation(container_stdout, stdout, stderr, receipt_raw):
    if (
        len(container_stdout) > LOG_CAP
        or not container_stdout.endswith(b"\n")
        or len(stdout) > RUNTIME_STREAM_CAP
        or len(stderr) > RUNTIME_STREAM_CAP
        or len(receipt_raw) > 4096
    ):
        return None
    prefix = b"PILLOW_SECURITY_WHEEL_CHILD_HOLD phase=candidate-runtime"
    terminals = [line for line in container_stdout.split(b"\n") if line.startswith(prefix)]
    if len(terminals) != 1:
        return None
    terminal = re.fullmatch(
        rb"PILLOW_SECURITY_WHEEL_CHILD_HOLD phase=candidate-runtime rc=(-?[1-9][0-9]{0,2}) "
        rb"stdout_bytes=(0|[1-9][0-9]{0,7}) stderr_bytes=(0|[1-9][0-9]{0,7})",
        terminals[0],
    )
    if terminal is None:
        return None
    rc, out_bytes, err_bytes = (int(value) for value in terminal.groups())
    if not (-255 <= rc <= 255 and rc != 0 and out_bytes == len(stdout) and err_bytes == len(stderr)):
        return None
    expected = {"label": "candidate-runtime", "rc": rc, "stdout": pin(stdout), "stderr": pin(stderr)}
    canonical = (json.dumps(expected, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()
    if receipt_raw != canonical:
        return None
    # The receipt proves only the direct terminal observation. A missing,
    # malformed or nonspecific marker is never a successful qualification.
    unassessed = ("unassessed", 0, rc, out_bytes, err_bytes)
    row = re.fullmatch(rb"PILLOW_CANDIDATE_RUNTIME_HOLD predicate=([a-z-]+) index=(0|[1-9][0-9]?)\n", stdout)
    if rc != 1 or row is None:
        return unassessed
    predicate = row[1].decode("ascii")
    index = int(row[2])
    if not (
        (predicate in RUNTIME_ZERO and index == 0)
        or (predicate in RUNTIME_ROSTER_MISSING and 1 <= index <= RUNTIME_ROSTER_MISSING[predicate])
        or (predicate == "version-query" and 1 <= index <= 16)
        or (predicate == "dependency-version" and 1 <= index <= 8)
        or (predicate in RUNTIME_INTEGER and 1 <= index <= 9)
        or (predicate == "codec-lossless" and 1 <= index <= 4)
        or (predicate in RUNTIME_CODEC - {"codec-lossless"} and 1 <= index <= 6)
    ):
        return unassessed
    return predicate, index, rc, out_bytes, err_bytes


def private_runtime_failure(outputs, raw_out, owner_gid):
    try:
        runtime_out = output_body(outputs / "candidate-runtime.stdout", RUNTIME_STREAM_CAP, owner_gid)
        runtime_err = output_body(outputs / "candidate-runtime.stderr", RUNTIME_STREAM_CAP, owner_gid)
        runtime_receipt = output_body(outputs / "candidate-runtime.json", 4096, owner_gid)
        return runtime_failure_observation(raw_out, runtime_out, runtime_err, runtime_receipt)
    except (OSError, ValueError, TypeError):
        return None


def qualified_container(
    logs, env, inputs, outputs, run_id, image_id, owner_gid, owner_uid, receipts, *, stock_only, fribidi_only=False
):
    global PHASE
    need(type(fribidi_only) is bool and (not fribidi_only or stock_only))
    phase_prefix = "stock-" if stock_only else ""
    PHASE = phase_prefix + "container-create"
    name = "flitz-pillow-security-" + run_id + ("-fribidi" if fribidi_only else "-stock" if stock_only else "")
    argv = [
        str(DOCKER),
        "create",
        "--name",
        name,
        "--platform=linux/amd64",
        "--pull=never",
        "--network=none",
        *(["--read-only"] if fribidi_only else []),
        "--cap-drop=ALL",
        "--cap-add=DAC_OVERRIDE",
        "--user",
        f"0:{owner_gid}",
        "--security-opt=no-new-privileges",
        "--pids-limit=512",
        "--cpus=3",
        "--memory=8g",
        "--init",
        "--label",
        "flitz.qualification.run=" + run_id,
        "--workdir=/work",
        "--mount",
        "type=bind,source=" + str(inputs) + ",target=/inputs,readonly",
        "--mount",
        "type=bind,source=" + str(outputs) + ",target=/qualification",
        "--entrypoint",
        "/opt/python/cp314-cp314/bin/python",
        IMAGE,
        "-I",
        "-S",
        "-B",
        "/inputs/build.py",
        "--stock-fribidi-metadata" if fribidi_only else "--stock-preflight" if stock_only else MANIFEST[1],
        str(owner_gid),
        str(owner_uid),
    ]
    rc, out, err = run(logs, env, phase_prefix + "create-container", argv, 60, receipts)
    identifier = out.decode("ascii").strip()
    need(rc == 0 and not err and re.fullmatch(r"[a-f0-9]{64}", identifier) is not None)
    PHASE = phase_prefix + "container-admission"
    created = inspect(logs, env, identifier, phase_prefix + "inspect-created", receipts)
    hc = created["HostConfig"]
    mounts = {(mount["Source"], mount["Destination"], mount["RW"]) for mount in created["Mounts"]}
    need(
        created["State"]["Status"] == "created"
        and created["Name"] == "/" + name
        and created["Image"] == image_id
        and created["Config"]["Labels"]["flitz.qualification.run"] == run_id
        and hc["NetworkMode"] == "none"
        and hc["Privileged"] is False
        and hc["PidsLimit"] == 512
        and hc["Memory"] == 8 * 1024 * 1024 * 1024
        and hc["NanoCpus"] == 3 * 1000000000
        and set(hc["CapDrop"]) == {"ALL"}
        and set(hc["CapAdd"]) in ({"DAC_OVERRIDE"}, {"CAP_DAC_OVERRIDE"})
        and created["Config"]["User"] == f"0:{owner_gid}"
        and hc.get("GroupAdd") in (None, [])
        and hc["SecurityOpt"] in (["no-new-privileges"], ["no-new-privileges:true"])
        and mounts == {(str(inputs), "/inputs", False), (str(outputs), "/qualification", True)}
    )
    if fribidi_only:
        need(hc["ReadonlyRootfs"] is True and created["Config"]["Entrypoint"] == ["/opt/python/cp314-cp314/bin/python"])
        need(
            created["Config"]["Cmd"]
            == ["-I", "-S", "-B", "/inputs/build.py", "--stock-fribidi-metadata", str(owner_gid), str(owner_uid)]
        )
    print(
        "PILLOW_SECURITY_WHEEL_HOST state=OBSERVED phase=isolated-stock-image network=NONE source_execution=NO"
        if stock_only
        else (
            "PILLOW_SECURITY_WHEEL_HOST state=OBSERVED phase=isolated-image network=NONE "
            "native_build=NEXT distribution=NO"
        ),
        flush=True,
    )
    PHASE = phase_prefix + "container-run"
    rc, raw_out, raw_err = run(
        logs,
        env,
        phase_prefix + "build-container",
        [str(DOCKER), "start", "--attach", identifier],
        120 if stock_only else 5400,
        receipts,
    )
    PHASE = phase_prefix + "container-retirement"
    stopped = inspect(logs, env, identifier, phase_prefix + "inspect-stopped", receipts)
    state = stopped["State"]
    need(
        state["Running"] is False
        and state["Restarting"] is False
        and state["Dead"] is False
        and state["Status"] == "exited"
        and state["ExitCode"] == rc
        and state["OOMKilled"] is False
    )
    # Removal targets only the exact independently identified, naturally retired ephemeral container.
    rm_rc, rm_out, rm_err = run(
        logs, env, phase_prefix + "remove-container", [str(DOCKER), "container", "rm", identifier], 60, receipts
    )
    need(rm_rc == 0 and not rm_err and rm_out.decode("ascii").strip() == identifier)
    rc_ps, empty, ps_err = run(
        logs,
        env,
        phase_prefix + "verify-removed",
        [str(DOCKER), "container", "ls", "--all", "--filter", "id=" + identifier, "--format", "{{.ID}}"],
        30,
        receipts,
    )
    need(rc_ps == 0 and not empty and not ps_err)
    return rc, raw_out, raw_err


def qualification_mode(argv):
    # The existing closed full workflow retains its no-argument contract.
    # A stock-only argument is valid only on the separate stock workflow.
    need(type(argv) is list and len(argv) in (1, 2))
    if len(argv) == 1:
        return False, WORKFLOW
    need(argv[1] in ("stock_only", "fribidi_metadata"))
    return True, STOCK_WORKFLOW


def stock_only_completed(stock_only):
    need(type(stock_only) is bool)
    if not stock_only:
        return False
    print(
        "PILLOW_SECURITY_WHEEL_HOST state=OBSERVED_PRIVATE_STOCK_ONLY "
        "container_retired=YES publisher_acquired=NO source_build=NO wheel_constructed=NO "
        "distribution=NO production_lock=NO advisory_closure=NO",
        flush=True,
    )
    return True


def run_main():
    global PHASE
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode)
    stock_only, workflow = qualification_mode(sys.argv)
    fribidi_only = sys.argv[1:] == ["fribidi_metadata"]
    os.umask(0o077)
    need(
        sys.version_info[:3] == (3, 14, 11)
        and Path(sys.executable).resolve(strict=True) == Path("/opt/hostedtoolcache/Python/3.14.11/x64/bin/python3.14")
    )
    metadata = os.environ
    need(not fribidi_only or metadata.get("QUALIFICATION_MODE") == "fribidi_metadata")
    need(
        metadata.get("GITHUB_ACTIONS") == "true"
        and metadata.get("GITHUB_REPOSITORY") == REPO
        and metadata.get("GITHUB_ACTOR") == OWNER
        and metadata.get("GITHUB_TRIGGERING_ACTOR") == OWNER
        and metadata.get("GITHUB_EVENT_NAME") == "workflow_dispatch"
        and metadata.get("GITHUB_REF") == "refs/heads/main"
        and metadata.get("GITHUB_RUN_ATTEMPT") == "1"
        and metadata.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and metadata.get("RUNNER_OS") == "Linux"
        and metadata.get("RUNNER_ARCH") == "X64"
        and metadata.get("ImageOS") == "ubuntu26"
        and metadata.get("ImageVersion") == "20261214.36.1"
        and metadata.get("GITHUB_WORKFLOW_REF") == REPO + "/" + workflow + "@refs/heads/main"
        and "GITHUB_TOKEN" not in metadata
        and "GH_TOKEN" not in metadata
    )
    head, run_id = metadata.get("GITHUB_SHA"), metadata.get("GITHUB_RUN_ID")
    need(
        type(head) is str
        and re.fullmatch(r"[a-f0-9]{40}", head) is not None
        and head == metadata.get("EXPECTED_HEAD") == metadata.get("GITHUB_WORKFLOW_SHA")
        and type(run_id) is str
        and re.fullmatch(r"[0-9]{1,32}", run_id) is not None
    )
    workspace, temp = Path(metadata["GITHUB_WORKSPACE"]), Path(metadata["RUNNER_TEMP"])
    need(
        workspace.resolve(strict=True) == workspace
        and temp.resolve(strict=True) == temp
        and not temp.is_relative_to(workspace)
        and not workspace.is_relative_to(temp)
    )
    need(shutil.disk_usage(temp).free >= MIN_FREE)
    for tool in (DOCKER, GIT):
        need(tool.resolve(strict=True) == tool)
        st = tool.lstat()
        need(stat.S_ISREG(st.st_mode) and st.st_uid == 0 and not st.st_mode & 0o022 and st.st_mode & 0o111)
    socket = Path("/var/run/docker.sock")
    sock = socket.stat()
    need(stat.S_ISSOCK(sock.st_mode) and sock.st_uid == 0)
    PHASE = "source-roster"
    sources = {name: read_source(workspace, name, expected) for name, expected in REPO_ROLES.items()}
    plan = json.loads(sources["third_party/upstream/pillow/13.0.0/linux-wheel-inputs.json"][0])
    need(plan["image"] == IMAGE and plan["sourceDateEpoch"] == 1792181155 and plan["schema"] == 1)
    rows = plan["roles"]
    need(
        type(rows) is list
        and len(rows) == 61
        and len({row["name"] for row in rows}) == 61
        and sum(row["bytes"] for row in rows) == 138987726
        and sum(row["bytes"] for row in rows) <= INPUT_CAP
    )
    root = temp / ("flitz-pillow-security-wheel-" + run_id)
    root.mkdir(mode=0o700)
    inputs, outputs, logs, home = (root / name for name in ("inputs", "outputs", "logs", "home"))
    for path in (inputs, outputs, logs, home):
        path.mkdir(mode=0o700)
    (home / "docker").mkdir(mode=0o700)
    # The host output directory remains owner-only 0700, without setgid.
    # Container root uses the exact host primary GID, not a supplementary group.
    owner_uid, owner_gid = os.getuid(), os.getgid()
    need(
        0 < owner_uid <= 2147483647
        and 0 < owner_gid <= 2147483647
        and os.geteuid() == owner_uid
        and os.getegid() == owner_gid
    )
    output_root = output_directory(root, owner_uid, owner_gid)
    output_identity = output_directory(outputs, owner_uid, owner_gid)
    env = {
        "HOME": str(home),
        "PATH": "/usr/bin:/bin",
        "LANG": "C.UTF-8",
        "LC_ALL": "C.UTF-8",
        "TZ": "UTC",
        "GIT_OPTIONAL_LOCKS": "0",
        "GIT_NO_LAZY_FETCH": "1",
        "DOCKER_HOST": "unix:///var/run/docker.sock",
        "DOCKER_CONFIG": str(home / "docker"),
    }
    receipts = []
    rc, out, err = run(
        logs, env, "checkout", [str(GIT), "-C", str(workspace), "rev-parse", "--verify", "HEAD"], 15, receipts
    )
    need(rc == 0 and not err and out == (head + "\n").encode())
    PHASE = "docker-version"
    rc, version_raw, _ = run(
        logs, env, "docker-version", [str(DOCKER), "version", "--format", "{{json .}}"], 30, receipts
    )
    try:
        version_value = json.loads(version_raw) if rc == 0 else None
    except (ValueError, UnicodeError):
        version_value = None
    version_receipt = docker_version_receipt(version_value, rc)
    write_json(logs / "docker-version-admission.json", version_receipt)
    need(all(read_source(workspace, name, REPO_ROLES[name]) == old for name, old in sources.items()))
    print(
        "PILLOW_SECURITY_WHEEL_DOCKER_VERSION " + json.dumps(version_receipt, sort_keys=True, separators=(",", ":")),
        flush=True,
    )
    if version_receipt["state"] != "ADMITTED":
        print(
            "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=docker-version no_successor=YES source_execution=NO",
            flush=True,
        )
        return 78
    # Stock-only observations never fetch or pull an image. An absent exact
    # local digest is a HOLD; full-wheel acquisition remains a distinct route.
    if not stock_only:
        PHASE = "image-pull"
        rc, _, _ = run(logs, env, "pull-image", [str(DOCKER), "pull", "--platform=linux/amd64", IMAGE], 900, receipts)
        need(rc == 0 and shutil.disk_usage(temp).free >= POST_PULL_FREE)
    PHASE = "image-local-inspect" if stock_only else "image-inspect"
    rc, out, _ = run(logs, env, "image-inspect", [str(DOCKER), "image", "inspect", IMAGE], 30, receipts)
    try:
        images = json.loads(out) if rc == 0 else None
    except (ValueError, UnicodeError):
        images = None
    image_receipt = image_inspection_receipt(images, rc, version_receipt)
    write_json(logs / "image-inspection.json", image_receipt)
    need(all(read_source(workspace, name, REPO_ROLES[name]) == old for name, old in sources.items()))
    check_rc, check_out, check_err = run(
        logs,
        env,
        "checkout-after-image-inspect",
        [str(GIT), "-C", str(workspace), "rev-parse", "--verify", "HEAD"],
        15,
        receipts,
    )
    need(check_rc == 0 and not check_err and check_out == (head + "\n").encode())
    print(
        "PILLOW_SECURITY_WHEEL_IMAGE_INSPECTION " + json.dumps(image_receipt, sort_keys=True, separators=(",", ":")),
        flush=True,
    )
    if image_receipt["state"] != "ADMITTED":
        if stock_only:
            print(
                "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=image-local-inspect "
                "image_pull=NO acquisition=NO no_successor=YES source_execution=NO",
                flush=True,
            )
        else:
            print(
                "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=image-inspect no_successor=YES source_execution=NO",
                flush=True,
            )
        return 78
    image_id = images[0]["Id"]
    need(shutil.disk_usage(temp).free >= POST_PULL_FREE + INPUT_CAP)
    input_names = {
        "tools/pillow_security_wheel_build.py": "build.py",
        "tools/pillow_security_backport.py": "repo/tools/pillow_security_backport.py",
        "third_party/upstream/pillow/13.0.0/backport.json": "repo/third_party/upstream/pillow/13.0.0/backport.json",
        "third_party/upstream/pillow/13.0.0/linux-wheel-inputs.json": "manifest.json",
    }
    for name, relative in input_names.items():
        path = inputs / relative
        path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        write(path, sources[name][0])
        need(pin(body(path, REPO_ROLES[name][0])[0]) == REPO_ROLES[name])
    # Stock-only container consumes only the exact authored builder and inert repo metadata.
    # No publisher archive/wheel has been downloaded. Full build repeats the same gates.
    PHASE = "stock-preflight"
    pre_rc, pre_out, pre_err = qualified_container(
        logs,
        env,
        inputs,
        outputs,
        run_id,
        image_id,
        owner_gid,
        owner_uid,
        receipts,
        stock_only=True,
        fribidi_only=fribidi_only,
    )
    PHASE = "stock-preflight"
    need(
        output_directory(root, owner_uid, owner_gid) == output_root
        and output_directory(outputs, owner_uid, owner_gid) == output_identity
    )
    need(not list(outputs.iterdir()))
    for name, old in sources.items():
        need(read_source(workspace, name, REPO_ROLES[name]) == old)
    for name, relative in input_names.items():
        need(pin(body(inputs / relative, REPO_ROLES[name][0])[0]) == REPO_ROLES[name])
    if fribidi_only:
        observation = fribidi_metadata_row(pre_out, pre_rc) if not pre_err else None
        if observation is None:
            print(
                "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=stock-fribidi-metadata "
                "container_retired=YES receipt=UNASSESSED publisher_acquired=NO source_build=NO",
                flush=True,
            )
            return 78
        print(
            FRIBIDI_MARKER.decode("ascii")
            + json.dumps(observation, sort_keys=True, separators=(",", ":"), ensure_ascii=True),
            flush=True,
        )
        print(
            f"PILLOW_SECURITY_WHEEL_HOST state={observation['state']} phase=stock-fribidi-metadata "
            "container_retired=YES publisher_acquired=NO source_build=NO wheel_constructed=NO "
            "runtime_load=NO distribution=NO production_lock=NO advisory_closure=NO",
            flush=True,
        )
        return pre_rc
    if pre_rc != 0:
        lines = pre_out.decode("ascii", "replace").splitlines()
        stock = (
            stock_hold_row(lines[0])
            if pre_rc == 78 and len(lines) == 2 and not pre_err and lines[1] == STOCK_HOLD_MARKER
            else None
        )
        if stock is not None:
            role, predicate, links, extent = stock
            print(
                f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=stock-toolchain role={role} "
                f"predicate={predicate} links={links} extent={extent} source_build=NO",
                flush=True,
            )
        else:
            print(
                "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=stock-toolchain role=UNASSESSED "
                "predicate=unassessed source_build=NO",
                flush=True,
            )
        print(
            "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=stock-preflight container_retired=YES "
            "publisher_acquired=NO source_build=NO wheel_constructed=NO",
            flush=True,
        )
        return 78
    preflight = stock_preflight_row(pre_out)
    need(preflight is not None and not pre_err)
    print(
        "PILLOW_SECURITY_WHEEL_HOST state=OBSERVED phase=stock-preflight container_retired=YES "
        f"required_library_dirs=2 dyninst_lib64={preflight[0]} dyninst_lib={preflight[1]} "
        "publisher_acquired=NO source_build=NO",
        flush=True,
    )
    # The stock workflow is complete here. Exact source acquisition and the
    # full private build remain reachable only from the explicit full workflow.
    if stock_only_completed(stock_only):
        return 0
    PHASE = "publisher-source"
    deadline = time.monotonic() + 900
    acquired = []
    for i, row in enumerate(rows):
        try:
            retained = sum(item["bytes"] for item in acquired)
            source_need(
                retained <= INPUT_CAP and shutil.disk_usage(temp).free >= POST_PULL_FREE + INPUT_CAP - retained,
                "disk-admission",
            )
            observation = acquire(inputs, row, deadline)
            write_json(logs / f"source-{i:02}.json", observation)
            acquired.append(observation)
            source_need(
                sum(item["bytes"] for item in acquired) <= INPUT_CAP and shutil.disk_usage(temp).free >= POST_PULL_FREE,
                "disk-post-acquisition",
            )
        except SourceHold as error:
            print(
                f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=publisher-source row={i} acquired={len(acquired)} "
                f"predicate={error.predicate} kind={error.kind} http_status={error.http_status} source_execution=NO",
                flush=True,
            )
            return 78
        except (OSError, ValueError, UnicodeError, KeyError, TypeError):
            print(
                f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=publisher-source row={i} acquired={len(acquired)} "
                "predicate=local-receipt-or-disk-query kind=LOCAL http_status=0 source_execution=NO",
                flush=True,
            )
            return 78
    input_bytes = sum(row["bytes"] for row in acquired)
    libyuv_rows = [row for row in acquired if row["name"] == LIBYUV_NAME]
    need(len(libyuv_rows) == 1 and input_bytes <= INPUT_CAP)
    libyuv_actual = libyuv_rows[0]
    need(libyuv_actual["strongTree"] == LIBYUV_STRONG_TREE)
    libyuv_receipt = inputs / "libyuv-actual.json"
    write_json(
        libyuv_receipt,
        {
            "schema": "flitz-pillow-libyuv-actual-archive/1",
            "name": LIBYUV_NAME,
            "sourceCommit": LIBYUV_COMMIT,
            "nativeTreeExpected": LIBYUV_NATIVE_TREE,
            "manifestSha256": MANIFEST[1],
            "archive": {"bytes": libyuv_actual["bytes"], "sha256": libyuv_actual["sha256"]},
            "strongTree": libyuv_actual["strongTree"],
        },
    )
    libyuv_receipt_pin = pin(body(libyuv_receipt, 4096)[0])
    print(
        f"PILLOW_SECURITY_WHEEL_HOST state=OBSERVED phase=publisher-source roles=61 bytes={input_bytes} "
        "source_execution=NO",
        flush=True,
    )
    print(
        f"PILLOW_SECURITY_WHEEL_HOST state=OBSERVED phase=libyuv-source-tree archive_bytes={libyuv_actual['bytes']} "
        f"archive_sha256={libyuv_actual['sha256']} strong_manifest_sha256={LIBYUV_STRONG_TREE['manifestSha256']} "
        "regular=187 directories=17 executables=7 source_execution=NO",
        flush=True,
    )
    rc, raw_out, raw_err = qualified_container(
        logs, env, inputs, outputs, run_id, image_id, owner_gid, owner_uid, receipts, stock_only=False
    )
    PHASE = "post-build-closure"
    need(
        output_directory(root, owner_uid, owner_gid) == output_root
        and output_directory(outputs, owner_uid, owner_gid) == output_identity
    )
    file_count = 0
    for path in outputs.iterdir():
        exact_path(path.name)
        file_count += 1
        need(file_count <= 256)
        output_file(path, owner_gid)
    print(
        f"PILLOW_SECURITY_WHEEL_HOST state=OBSERVED phase=output-custody directory_mode=0700 "
        f"files={file_count} owner_group=EXACT file_mode=0640",
        flush=True,
    )
    for name, old in sources.items():
        need(read_source(workspace, name, REPO_ROLES[name]) == old)
    for row in acquired:
        need(pin(body(inputs / row["name"], row["bytes"])[0]) == (row["bytes"], row["sha256"]))
    need(pin(body(libyuv_receipt, 4096)[0]) == libyuv_receipt_pin)
    write_json(
        logs / "host-receipt.json",
        {
            "schema": 1,
            "head": head,
            "image": IMAGE,
            "imageId": image_id,
            "dockerVersion": version_receipt,
            "imageInspection": image_receipt,
            "inputs": len(acquired),
            "inputBytes": input_bytes,
            "libyuvActualReceipt": libyuv_receipt_pin,
            "containerExit": rc,
            "containerRemoved": True,
            "receipts": receipts,
        },
    )
    PHASE = "result"
    if rc != 0:
        fixed = {
            "preflight",
            "input-roster",
            "stock-toolchain",
            "builder-venv",
            "builder-wheels",
            "patch-source",
            "offline-dependencies-prep",
            "publisher-dependencies",
            "all-extension-wheel",
            "auditwheel-repair",
            "wheel-structure",
            "auditwheel-show",
            "runtime-venv",
            "candidate-install",
            "candidate-runtime",
            "post-build-closure",
        }
        failure = "UNASSESSED"
        stock_rows = []
        cache_rows = []
        cache_roles = {row["name"].removeprefix("cache/") for row in acquired if row["name"].startswith("cache/")}
        cache_roles.add("UNASSESSED")
        cache_predicates = {
            "context",
            "cache-role",
            "archive-members",
            "destination-absent",
            "source-tree",
            "stock-cp",
            "copy",
            "post-copy",
        }
        for line in raw_out.decode("ascii", "replace").splitlines():
            cache = re.fullmatch(r"PILLOW_SECURITY_WHEEL_CACHE_HOLD role=([A-Za-z0-9._-]+) predicate=([a-z-]+)", line)
            if cache and cache[1] in cache_roles and cache[2] in cache_predicates:
                cache_rows.append((cache[1], cache[2]))
            stock = stock_hold_row(line)
            if stock is not None:
                stock_rows.append(stock)
            match = re.fullmatch(
                r"PILLOW_SECURITY_WHEEL state=HOLD phase=([a-z0-9-]+) "
                r"distribution=NO production_lock=NO advisory_closure=NO",
                line,
            )
            if match and match[1] in fixed:
                failure = match[1]
        if failure == "stock-toolchain":
            if len(stock_rows) == 1:
                role, predicate, links, extent = stock_rows[0]
                print(
                    f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=stock-toolchain role={role} "
                    f"predicate={predicate} links={links} extent={extent} source_build=NO",
                    flush=True,
                )
            else:
                print(
                    "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=stock-toolchain role=UNASSESSED "
                    "predicate=unassessed source_build=NO",
                    flush=True,
                )
        if failure == "publisher-dependencies" and cache_rows:
            role, predicate = cache_rows[0] if len(cache_rows) == 1 else ("UNASSESSED", "unassessed")
            print(
                f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=offline-cache role={role} predicate={predicate}",
                flush=True,
            )
        if failure == "candidate-runtime":
            observation = private_runtime_failure(outputs, raw_out, owner_gid)
            if observation is None:
                print(
                    "PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=candidate-runtime "
                    "predicate=unassessed index=0 child_receipt=UNASSESSED",
                    flush=True,
                )
            else:
                predicate, index, runtime_rc, out_bytes, err_bytes = observation
                print(
                    f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=candidate-runtime predicate={predicate} "
                    f"index={index} child_receipt=EXACT rc={runtime_rc} "
                    f"stdout_bytes={out_bytes} stderr_bytes={err_bytes}",
                    flush=True,
                )
        constructed = outputs / "candidate-constructed.json"
        built = False
        if constructed.is_file() and not constructed.is_symlink():
            receipt = json.loads(output_body(constructed, 4096, owner_gid))
            filename = exact_path(receipt["filename"])
            need(
                "/" not in filename
                and filename.startswith("pillow-13.0.0+flitzzip.security1-cp314-cp314-")
                and filename.endswith(".whl")
                and receipt["state"] == "CONSTRUCTED_PENDING_RUNTIME"
                and receipt["extensions"] == 8
                and receipt["libraries"] == 18
                and receipt["distribution"] is False
                and pin(output_body(outputs / filename, receipt["bytes"], owner_gid))
                == (receipt["bytes"], receipt["sha256"])
            )
            built = True
            print(
                f"PILLOW_SECURITY_WHEEL_HOST state=CONSTRUCTED_PENDING_RUNTIME wheel_bytes={receipt['bytes']} "
                f"wheel_sha256={receipt['sha256']} distribution=NO production_lock=NO advisory_closure=NO",
                flush=True,
            )
        print(
            f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase=private-container child_phase={failure} "
            f"wheel_constructed={'YES' if built else 'NO'} container_retired=YES "
            "distribution=NO production_lock=NO advisory_closure=NO",
            flush=True,
        )
        return 78
    need(
        not raw_err
        and raw_out
        == (
            b"PILLOW_SECURITY_WHEEL state=OBSERVED_PRIVATE_FULL_SOURCE_WHEEL_BUILD extensions=8 libraries=18 "
            b"integer_cases=9 codec_roundtrips=6 distribution=NO production_lock=NO advisory_closure=NO\n"
        )
    )
    summary = json.loads(output_body(outputs / "summary.json", 65536, owner_gid))
    need(
        summary["state"] == "OBSERVED_PRIVATE_FULL_SOURCE_WHEEL_BUILD"
        and summary["version"] == "13.0.0+flitzzip.security1"
        and summary["extensions"] == 8
        and summary["libraries"] == 18
        and summary["featureRuntime"]["integerCases"] == 9
        and len(summary["featureRuntime"]["codecRoundtrips"]) == 6
        and summary["distribution"] is False
        and summary["productionLock"] is False
        and summary["advisoryClosure"] is False
        and summary["publisherBaselineExecuted"] is False
    )
    wheel = summary["wheel"]
    filename = exact_path(wheel["filename"])
    need(
        "/" not in filename
        and filename.startswith("pillow-13.0.0+flitzzip.security1-cp314-cp314-")
        and filename.endswith(".whl")
        and pin(output_body(outputs / filename, wheel["bytes"], owner_gid)) == (wheel["bytes"], wheel["sha256"])
    )
    print(
        f"PILLOW_SECURITY_WHEEL_HOST state=OBSERVED_PRIVATE_FULL_SOURCE_WHEEL_BUILD cp314=YES extensions=8 "
        f"libraries=18 integer_cases=9 codec_roundtrips=6 wheel_bytes={wheel['bytes']} wheel_sha256={wheel['sha256']} "
        "container_retired=YES distribution=NO production_lock=NO advisory_closure=NO",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(run_main())
    except (OSError, ValueError, TypeError, KeyError, UnicodeError, subprocess.SubprocessError):
        print(
            f"PILLOW_SECURITY_WHEEL_HOST state=HOLD phase={PHASE} no_successor=YES "
            "distribution=NO production_lock=NO advisory_closure=NO",
            flush=True,
        )
        raise SystemExit(78) from None
