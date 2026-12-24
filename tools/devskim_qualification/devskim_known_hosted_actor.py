"""Public-hosted maintained known DevSkim calibration; never scan the product tree.

Original source-only actor. Independently frozen publisher identities and exact
known fixtures. No SARIF or raw/metadata-path/hash publication, no category
authorization and no repository coverage inference.
"""

import base64
import hashlib
import http.client
import io
import json
import os
import re
import resource
import selectors
import shutil
import signal
import ssl
import stat
import struct
import subprocess
import sys
import tarfile
import time
import unittest
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
from contextlib import suppress
from pathlib import Path

MIB = 1024 * 1024
GIB = 1024 * MIB
CAP = MIB
SDK_URL = "https://builds.dotnet.microsoft.com/dotnet/Sdk/10.0.405/dotnet-sdk-10.0.405-linux-x64.tar.gz"
SDK_SHA512 = (
    "04194d97c08e371b9a91fa0617ad23dc6b228d3f7c776201c01af1433d569f95f3"
    "f30c88c6617c3bbc70f54eb8b4c4333a8b02bdb3ec80fb684dce54e2a37da5"
)
SDK_VERSION, RUNTIME = "10.0.405", "10.0.16"
NUPKG_URL = (
    "https://api.nuget.org/v3-flatcontainer/microsoft.cst.devskim.cli/1.0.100/microsoft.cst.devskim.cli.1.0.100.nupkg"
)
NUPKG_NAME = "microsoft.cst.devskim.cli.1.0.100.nupkg"
NUPKG_SHA = "11a08ca73ef1020c4dd8efaf4e34ce0d59df75eed4fcef478724bc6be28f04fd"
NUPKG_BYTES = 58204542
PACKAGE_ID, PACKAGE_VERSION = "microsoft.cst.devskim.cli", "1.0.100"
HOST_SLOT = b"c3ab8ff13720e8ad9047dd39466b3c8974e592c2fa383d4a3960714caef0c4f2"
LANGUAGE_ROLE = "Microsoft.DevSkim.resources.languages.json"
LANGUAGE_RENDERED = (5479, "0efaf7ffe5c145d4b406be39c9f75e173f8894f282d3668e99560801cf4af496")
LANGUAGE_SOURCE = (5080, "8f69858bdb0ea9a80670c26c9a7c43ff5882e06d6efb76a75b0751eec6cc5c69")
PINS = {
    "tools/devskim_qualification/devskim_shadow_join.py": (
        14205,
        "5b056f7f583c84693aa71330781b44ea8ad5b2076684a4fa1cea6cc94e9eaecd",
        "195347202b7da28a49a2661e1b8340a1d1f56d0c",
    ),
    "tools/devskim_qualification/devskim_lossless_sharder.py": (
        24738,
        "f30ddae41ffae5596b9782c2f4387c9f7ee50c8a4e63cef53031d666cbb82759",
        "e74e13a11e095d0b9552a07aba722761e581acd9",
    ),
    "tools/devskim_qualification/devskim_source_geometry.py": (
        18083,
        "435051c824e71cd0a89da263962f122e511bcbab4e4933b8345ecea0939c87a8",
        "17fa83bfcbf7bea48bc6dcc65308f0656b82de6c",
    ),
    "tools/devskim_qualification/devskim_package_metadata.py": (
        25068,
        "ecbcb1b987b7255801c9dcf52ad8f51660ca44ffa194d14e3fbdce3867443641",
        "c054cb5f6f293519c3a35377e4ea00e0541e8942",
    ),
    "tools/devskim_qualification/static_rule_profile.json": (
        31952,
        "93b6df8ff152b2e8b2be7d92b0e567ca4f102139008f4c4869961d7e4ce43c03",
        "32d4e2a14d220c9b1dab4b33f5065243a07980f2",
    ),
    "tools/devskim_qualification/devskim_known_calibration.py": (
        9325,
        "64e3bcd68daa9ccd5b3132ea6d9f1f3bcaa608da3e4623764eebb3697bf3de57",
        "69380963b5c2d7a30c8e10bb7e9f42d10f7ad06a",
    ),
    "tools/devskim_qualification/test_devskim_known_calibration.py": (
        8917,
        "413656415d7cba092fcfa761f7d236a397eb8f3141a92ec00b84ad3804e271e1",
        "c4ce35b65710dda3ba7dfeb075792a06e60d6fa9",
    ),
    "tools/devskim_qualification/synthetic_rules.json": (
        5151,
        "7da9c995980e5d688d213e4ada14cd47ef367fcf2cf9e7dc907cf7eeab82126c",
        "a915c1cc57ddc3fda92f08a28452e3314c85a3c3",
    ),
    "tools/devskim_qualification/package_profile.json": (
        27426,
        "2d7a5ab16883fbb64ce25e6574950bad1123a9cde39ae9fcfb1ab7939ecf119b",
        "bcd1685091a9dea6190bf21ab92047c46ef5d846",
    ),
    "tools/devskim_qualification/DevSkim-MIT.txt": (
        1095,
        "ad0cf28f3381ca9bb0bf101d127402d44c17bfa0991e1a00bff7ae6679e9dada",
        "8cb179cdb69492ba3b8285e61a67fc1fbfe82cb2",
    ),
    "tools/devskim_qualification/test_devskim_known_hosted_actor.py": (
        22359,
        "d2ac66a8fa2213fd115a4262f3d0526e9008b717d66dea17e8f96e0b459ddb93",
        "d158d826716c4a5ff0d93030d667b0ba85b8e316",
    ),
    "tools/devskim_report.py": (
        20108,
        "b42b103323ff326e2b185bc50d7661b6b1820d4720f11a4ae72c936d353db1c7",
        "8445f17ad3326c1f4c3bc3d34b0b53411e76c989",
    ),
    "tools/devskim_provenance.py": (
        4384,
        "4837c58012c739a31a78259231ef9aeff3c725031fb319455e6ca83d500f0beb",
        "ae3e42e0394220b6c823d0fdf4893df4a3c3c65b",
    ),
}
PHASES = (
    "host",
    "git-source",
    "actor-tests",
    "package-download",
    "package-inert",
    "synthetic-tests",
    "sdk-download",
    "sdk-extract",
    "sdk-identity",
    "package-signature",
    "tool-install",
    "installed-custody",
    "known-positive",
    "known-negative",
    "known-mixed",
    "final-custody",
)
phase = "host"
RECEIPT_ROOT = None

SIGNATURE_STEPS = (
    "preparation",
    "run-enter",
    "launch",
    "capture",
    "capture-timeout",
    "map-sample",
    "map-exe-first",
    "map-stat-read",
    "map-stat-identity",
    "map-read",
    "map-extent",
    "map-exe-second",
    "map-decode",
    "map-fields",
    "map-path-form",
    "map-path-absolute",
    "map-path-deleted-template",
    "map-path-deleted-memfd",
    "map-path-deleted-other",
    "map-path-backslash",
    "map-path-resolve",
    "map-path-stat",
    "map-device-parse",
    "map-file-identity",
    "map-selected-custody",
    "map-system-scope",
    "map-system-resolve",
    "map-system-roster",
    "map-system-stat",
    "map-system-protection",
    "map-system-bytes",
    "map-system-identity",
    "map-birth",
    "stream-size",
    "process-wait",
    "retirement",
    "receipt",
    "command",
    "required-maps",
    "system-recheck",
    "return",
    "stdout-decode",
    "stderr",
    "success-line",
    "warning-or-error",
    "package-recheck",
    "complete",
)
SIGNATURE_CODES = ("NU3004", "NU3018", "NU3028", "NU3034", "NU3042")
SIGNATURE_METRIC_KEYS = (
    "rc",
    "retired",
    "samples",
    "required_missing",
    "stdout_bytes",
    "stderr_bytes",
    "utf8",
    "success_lines",
    "warning_error_tokens",
    "other_nu3xxx",
    "nu3004",
    "nu3018",
    "nu3028",
    "nu3034",
    "nu3042",
)
signature_step_name = "preparation"
signature_metrics = dict.fromkeys(SIGNATURE_METRIC_KEYS, -1)


def signature_step(label, step):
    global signature_step_name
    if label == "package-signature":
        need(step in SIGNATURE_STEPS)
        signature_step_name = step


def signature_counts(out, err, *, rc, retired, samples, required_missing):
    # Fixed enums and bounded numeric observations only. Never return any
    # diagnostic contents, certificate details, source path or URL.
    need(type(out) is bytes and type(err) is bytes and type(retired) is bool)
    need(type(samples) is int and 0 <= samples <= 1000000)
    need(type(required_missing) is int and 0 <= required_missing <= 64)
    metrics = dict.fromkeys(SIGNATURE_METRIC_KEYS, -1)
    metrics.update(
        rc=rc if type(rc) is int and -255 <= rc <= 255 else -999,
        retired=int(retired),
        samples=samples,
        required_missing=required_missing,
        stdout_bytes=len(out),
        stderr_bytes=len(err),
    )
    if not retired or len(out) > CAP or len(err) > CAP:
        return metrics
    try:
        text = out.decode("utf-8", "strict")
        errors = err.decode("utf-8", "strict")
    except UnicodeDecodeError:
        metrics["utf8"] = 0
        return metrics
    metrics["utf8"] = 1
    metrics["success_lines"] = text.splitlines().count(
        "Successfully verified package 'Microsoft.CST.DevSkim.CLI.1.0.100'."
    )
    both = text + "\n" + errors
    metrics["warning_error_tokens"] = len(re.findall(r"(?im)\b(?:warning|error)\b|\bNU[0-9]{4}\b", both))
    codes = re.findall(r"(?m)\bNU3[0-9]{3}\b", both)
    for code in SIGNATURE_CODES:
        metrics[code.lower()] = codes.count(code)
    metrics["other_nu3xxx"] = sum(code not in SIGNATURE_CODES for code in codes)
    return metrics


def signature_hold_marker():
    need(signature_step_name in SIGNATURE_STEPS and set(signature_metrics) == set(SIGNATURE_METRIC_KEYS))
    need(
        all(
            type(signature_metrics[k]) is int and -999 <= signature_metrics[k] <= CAP + 1 for k in SIGNATURE_METRIC_KEYS
        )
    )
    return (
        "DEVSKIM_KNOWN_SIGNATURE_R4 state=HOLD step="
        + signature_step_name
        + " "
        + " ".join(k + "=" + str(signature_metrics[k]) for k in SIGNATURE_METRIC_KEYS)
    )


def need(condition):
    if not condition:
        raise ValueError("fixed known calibration refusal")


def mark(value):
    global phase
    need(value in PHASES)
    phase = value


def field(name):
    value = os.environ.get(name)
    need(type(value) is str and 0 < len(value) <= 4096 and "\n" not in value and "\0" not in value)
    return value


def regular_root(path):
    need(path.is_absolute() and path.resolve(strict=True) == path and path.is_dir() and not path.is_symlink())
    return path


def rel(name):
    need(
        type(name) is str
        and 0 < len(name) <= 512
        and "\\" not in name
        and re.fullmatch(r"[A-Za-z0-9._%+@()\[\] /-]+", name) is not None
    )
    parts = name.split("/")
    need(all(p and p not in (".", "..") and p == p.strip() for p in parts))
    return Path(*parts)


def bytes_id(body):
    return len(body), hashlib.sha256(body).hexdigest()


def blob_id(body):
    # Native Git object framing only; independent SHA256 pins establish content custody.
    return hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body, usedforsecurity=False).hexdigest()


def commit_id(body):
    # Preserve the synthetic repository native SHA1 commit identity, not a signature.
    return hashlib.sha1(b"commit " + str(len(body)).encode("ascii") + b"\0" + body, usedforsecurity=False).hexdigest()


def calibration_delivery(event, head, before, after, flags):
    # Provider metadata only. Manual admission still requires its reviewed
    # expected head; push admits only a nonforce ordinary existing-main pair.
    need(type(head) is str and re.fullmatch(r"[0-9a-f]{40}", head) and head != "0" * 40)
    need(all(type(value) is str for value in (event, before, after, flags)))
    if event == "workflow_dispatch":
        need(before == after == flags == "")
        return None
    need(
        event == "push"
        and flags == "false:false:false"
        and re.fullmatch(r"[0-9a-f]{40}", before)
        and before != "0" * 40
        and before != head
        and after == head
    )
    return before


def calibration_paths():
    return tuple(
        sorted(
            (
                *PINS,
                "tools/devskim_qualification/devskim_known_hosted_actor.py",
                ".github/workflows/devskim-known-calibration.yml",
            )
        )
    )


def push_selection(current, previous, changed, head, before):
    # Exact first-parent native identity and complete changed-path metadata.
    # Every changed path must be in the maintained roster; no source body or raw public output.
    need(
        type(current) is type(previous) is type(changed) is bytes
        and 0 < len(current) <= CAP
        and 0 < len(previous) <= CAP
        and type(head) is type(before) is str
        and re.fullmatch(r"[0-9a-f]{40}", head)
        and re.fullmatch(r"[0-9a-f]{40}", before)
        and head != before
        and commit_id(current) == head
        and commit_id(previous) == before
    )
    header, separator, _ = current.partition(b"\n\n")
    lines = header.split(b"\n")
    need(
        separator == b"\n\n"
        and len(lines) >= 2
        and re.fullmatch(rb"tree [0-9a-f]{40}", lines[0])
        and lines[1] == b"parent " + before.encode("ascii")
        and [row for row in lines if row.startswith(b"parent ")] == [lines[1]]
    )
    allowed = tuple(path.encode("ascii") for path in calibration_paths())
    need(0 < len(changed) <= 4096 and changed.endswith(b"\0"))
    rows = changed[:-1].split(b"\0")
    need(0 < len(rows) <= len(allowed) and len(rows) == len(set(rows)) and all(row in allowed for row in rows))
    return len(rows)


def stamp(value):
    return value.st_dev, value.st_ino, value.st_size, value.st_mtime_ns, value.st_ctime_ns


def read_role(path, limit, collect=False, digest="sha256"):
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as stream:
        first = os.fstat(stream.fileno())
        need(stat.S_ISREG(first.st_mode) and 0 <= first.st_size <= limit)
        count = 0
        parts = []
        hasher = hashlib.new(digest)
        while chunk := stream.read(MIB):
            count += len(chunk)
            need(count <= first.st_size)
            hasher.update(chunk)
            if collect:
                parts.append(chunk)
        final = os.fstat(stream.fileno())
    need(count == first.st_size and stamp(first) == stamp(final) == stamp(path.stat()))
    identity = (count, hasher.hexdigest())
    return (identity, b"".join(parts)) if collect else identity


def write_owned(path, body, mode=0o600):
    need(not os.path.lexists(path) and path.parent.resolve(strict=True) == path.parent)
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, mode)
    with os.fdopen(fd, "wb") as stream:
        need(stream.write(body) == len(body))


def inventory(root, max_roles=30000, max_bytes=2 * GIB):
    regular_root(root)
    result = {}
    total = 0
    for parent, directories, files in os.walk(root, followlinks=False):
        for name in sorted(directories):
            p = Path(parent) / name
            regular_root(p)
            rel(p.relative_to(root).as_posix())
        for name in sorted(files):
            p = Path(parent) / name
            key = p.relative_to(root).as_posix()
            rel(key)
            identity = read_role(p, 256 * MIB)
            need(key not in result and len(result) < max_roles)
            result[key] = identity
            total += identity[0]
            need(total <= max_bytes)
    return result


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def http_error_302(self, req, fp, code, msg, headers):
        # No default opener body read or uncontrolled Location forwarding.
        try:
            raise ValueError("fixed publisher redirect refusal")
        finally:
            fp.close()

    http_error_301 = http_error_303 = http_error_307 = http_error_308 = http_error_302


def download(url, dest, upper, expected_digest, algorithm, expected_size=None):
    need(url in (SDK_URL, NUPKG_URL) and not os.path.lexists(dest))
    # This exact public hosted route is admitted only without configured
    # HTTP/HTTPS/all proxies. Never silently bypass an ambient proxy policy.
    proxies = urllib.request.getproxies()
    need(
        type(proxies) is dict
        and all(type(key) is str and type(value) is str for key, value in proxies.items())
        and not any(key.casefold() in ("http", "https", "all") and value for key, value in proxies.items())
    )
    opener = urllib.request.build_opener(
        urllib.request.ProxyHandler({}), NoRedirect(), urllib.request.HTTPSHandler(context=ssl.create_default_context())
    )
    request = urllib.request.Request(
        url, headers={"Accept-Encoding": "identity", "User-Agent": "FlitzKnownCalibration/1"}
    )
    deadline = time.monotonic() + 300
    hasher, count = hashlib.new(algorithm), 0
    try:
        with opener.open(request, timeout=30) as response:
            need(
                response.status == 200
                and response.geturl() == url
                and response.headers.get_all("Content-Encoding", []) in ([], ["identity"])
            )
            lengths = response.headers.get_all("Content-Length")
            need(type(lengths) is list and len(lengths) == 1 and re.fullmatch(r"[1-9][0-9]{0,9}", lengths[0]))
            declared = int(lengths[0])
            need(0 < declared <= upper and (expected_size is None or declared == expected_size))
            fd = os.open(dest, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
            with os.fdopen(fd, "wb") as stream:
                while chunk := response.read(MIB):
                    count += len(chunk)
                    need(count <= declared and time.monotonic() <= deadline)
                    hasher.update(chunk)
                    need(stream.write(chunk) == len(chunk))
    except urllib.error.HTTPError as error:
        # Keep the error body, source URL and reason outside public output.
        try:
            error.close()
        except (OSError, EOFError, http.client.HTTPException):
            raise ValueError("fixed publisher transport close refusal") from None
        raise ValueError("fixed publisher transport refusal") from None
    need(count == declared and hasher.hexdigest() == expected_digest)
    need(read_role(dest, upper, digest=algorithm) == (count, expected_digest))
    return count, expected_digest


def extract_sdk(archive, root):
    root.mkdir(mode=0o700)
    members, files = set(), {}
    total = 0
    with tarfile.open(archive, mode="r|gz", errorlevel=2) as source:
        for member in source:
            name = member.name
            if name in (".", "./"):
                need(member.isdir() and "." not in members)
                members.add(".")
                continue
            if name.startswith("./"):
                name = name[2:]
            p = root / rel(name.rstrip("/") if member.isdir() else name)
            key = p.relative_to(root).as_posix()
            need(key not in members and len(members) < 40000 and not member.mode & 0o7000)
            members.add(key)
            if member.isdir():
                need(member.size == 0)
                p.mkdir(parents=True, mode=0o700, exist_ok=True)
                regular_root(p)
                continue
            need(
                member.type in (tarfile.REGTYPE, tarfile.AREGTYPE)
                and not member.sparse
                and 0 <= member.size <= 256 * MIB
            )
            total += member.size
            need(total <= 2 * GIB)
            p.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
            regular_root(p.parent)
            fd = os.open(
                p, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o700 if member.mode & 0o111 else 0o600
            )
            digest, count = hashlib.sha256(), 0
            inp = source.extractfile(member)
            need(inp is not None)
            with inp, os.fdopen(fd, "wb") as out:
                while chunk := inp.read(MIB):
                    count += len(chunk)
                    need(count <= member.size)
                    digest.update(chunk)
                    need(out.write(chunk) == len(chunk))
            need(count == member.size)
            files[key] = (count, digest.hexdigest())
    need(len(files) > 100 and inventory(root) == files)
    return files


def system_role(path, *, label=None):
    signature_step(label, "map-system-resolve")
    p = Path(path).resolve(strict=True)
    signature_step(label, "map-system-roster")
    need(p.is_relative_to(Path("/usr")) or p == Path("/etc/ld.so.cache"))
    signature_step(label, "map-system-stat")
    st = p.stat()
    signature_step(label, "map-system-protection")
    need(st.st_uid == 0 and stat.S_ISREG(st.st_mode) and not st.st_mode & 0o022 and not os.access(p, os.W_OK))
    signature_step(label, "map-system-bytes")
    return p, read_role(p, 128 * MIB)


def elf_x64(path):
    _, body = read_role(path, 16 * MIB, True)
    need(len(body) >= 64 and body[:7] == b"\x7fELF\x02\x01\x01")
    need(struct.unpack_from("<HH", body, 16)[0] in (2, 3) and struct.unpack_from("<H", body, 18)[0] == 62)
    offset = struct.unpack_from("<Q", body, 32)[0]
    entry, count = struct.unpack_from("<HH", body, 54)
    need(entry == 56 and 1 <= count <= 128 and offset + entry * count <= len(body))
    interp = []
    for i in range(count):
        at = offset + i * entry
        if struct.unpack_from("<I", body, at)[0] == 3:
            begin = struct.unpack_from("<Q", body, at + 8)[0]
            size = struct.unpack_from("<Q", body, at + 32)[0]
            need(1 <= size <= 256 and begin + size <= len(body))
            interp.append(body[begin : begin + size])
    need(interp == [b"/lib64/ld-linux-x86-64.so.2\0"])
    system_role("/lib64/ld-linux-x86-64.so.2")
    return body


def save_json(path, value):
    write_owned(
        path, (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    )


def resource_limits():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_CPU, (300, 300))


def read_maps(pid, image, allowed, system, seen, *, label=None):
    root = Path("/proc") / str(pid)
    try:
        # A returning direct actor may disappear between poll and proc reads.
        # Only a successfully observed same live identity is credited.
        signature_step(label, "map-exe-first")
        exe = (root / "exe").resolve(strict=True)
        signature_step(label, "map-stat-read")
        s = (root / "stat").read_text(encoding="ascii")
        tail = s[s.rfind(")") + 2 :].split()
        signature_step(label, "map-stat-identity")
        need(exe == image and len(tail) >= 20 and int(tail[2]) == pid)
        birth = tail[19]
        signature_step(label, "map-read")
        with (root / "maps").open("rb") as stream:
            data = stream.read(8 * MIB + 1)
        signature_step(label, "map-extent")
        need(len(data) <= 8 * MIB)
        signature_step(label, "map-exe-second")
        need((root / "exe").resolve(strict=True) == image)
    except (FileNotFoundError, ProcessLookupError):
        return None
    found = set()
    signature_step(label, "map-decode")
    for line in data.decode("utf-8", "strict").splitlines():
        # Anonymous/JIT memory is not a trusted file-backed module. The exact
        # The .NET doublemapper memfd is outside sampled file identity custody; no count or authority is claimed.
        signature_step(label, "map-fields")
        fields = line.split(None, 5)
        need(len(fields) in (5, 6))
        if len(fields) == 5 or fields[5].startswith("[") and fields[5].endswith("]"):
            continue
        name = fields[5]
        if name == "/memfd:doublemapper (deleted)":
            continue
        signature_step(label, "map-path-absolute")
        need(name.startswith("/"))
        # The exact template display name is a diagnostic category, not an
        # identity or admission claim. Keep all previously refused names refused.
        if name == "/memfd:doublemapper-template (deleted)":
            signature_step(label, "map-path-deleted-template")
        elif name.startswith("/memfd:"):
            signature_step(label, "map-path-deleted-memfd")
        else:
            signature_step(label, "map-path-deleted-other")
        need(not name.endswith(" (deleted)"))
        signature_step(label, "map-path-backslash")
        need("\\" not in name)
        signature_step(label, "map-path-resolve")
        p = Path(name).resolve(strict=True)
        signature_step(label, "map-path-stat")
        st = p.stat()
        signature_step(label, "map-device-parse")
        major, minor = (int(value, 16) for value in fields[3].split(":"))
        signature_step(label, "map-file-identity")
        need(
            stat.S_ISREG(st.st_mode)
            and st.st_ino == int(fields[4])
            and os.major(st.st_dev) == major
            and os.minor(st.st_dev) == minor
        )
        if p in allowed:
            if str(p) not in seen:
                signature_step(label, "map-selected-custody")
                need(read_role(p, 256 * MIB) == allowed[p])
                seen[str(p)] = allowed[p]
        else:
            signature_step(label, "map-system-scope")
            need(
                p.is_relative_to(Path("/usr/lib"))
                or p.is_relative_to(Path("/usr/share/locale"))
                or p == Path("/etc/ld.so.cache")
            )
            if str(p) not in system:
                actual, identity = system_role(p, label=label)
                signature_step(label, "map-system-identity")
                need(actual == p)
                system[str(p)] = identity
                seen[str(p)] = identity
        found.add(p)
    # No assertion that polling captured every transient mapping or unseen child.
    return birth, found


def run(label, argv, cwd, env, receipts, deadline_seconds, *, image=None, allowed=None, required=()):
    global signature_metrics
    signature_step(label, "run-enter")
    need(re.fullmatch(r"[a-z0-9-]+", label) and not any(r["label"] == label for r in receipts))
    argv = [str(x) for x in argv]
    work = cwd  # A pre-qualified owned directory (the fixed source checkout for canonical Git reads only).
    regular_root(work)
    deadline = time.monotonic() + deadline_seconds
    output = {"stdout": bytearray(), "stderr": bytearray()}
    selected = selectors.DefaultSelector()
    signature_step(label, "launch")
    try:
        proc = subprocess.Popen(
            argv,
            cwd=work,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            close_fds=True,
            start_new_session=True,
            preexec_fn=resource_limits,
        )
    except BaseException:
        selected.close()
        raise
    seen, system, loaded = {}, {}, set()
    birth, samples = None, 0
    reason = "natural"
    try:
        signature_step(label, "capture")
        selected.register(proc.stdout, selectors.EVENT_READ, "stdout")
        selected.register(proc.stderr, selectors.EVENT_READ, "stderr")
        while selected.get_map() or proc.poll() is None:
            signature_step(label, "capture-timeout")
            need(time.monotonic() <= deadline)
            if image is not None and proc.poll() is None:
                signature_step(label, "map-sample")
                obs = read_maps(proc.pid, image, allowed, system, seen, label=label)
                if obs is not None:
                    b, found = obs
                    signature_step(label, "map-birth")
                    need(birth in (None, b))
                    birth = b
                    loaded.update(found)
                    samples += 1
            signature_step(label, "capture")
            for key, _ in selected.select(timeout=0.01):
                chunk = os.read(key.fileobj.fileno(), min(65536, CAP + 1 - len(output[key.data])))
                if not chunk:
                    selected.unregister(key.fileobj)
                else:
                    output[key.data].extend(chunk)
                    signature_step(label, "stream-size")
                    need(len(output[key.data]) <= CAP)
        signature_step(label, "process-wait")
        rc = proc.wait(timeout=1)
    except BaseException:
        reason = "hold"
        # Signal only while the original direct child is still unreaped.
        # If already returned, do not signal a numerically recycled group.
        if proc.poll() is None:
            with suppress(ProcessLookupError, PermissionError):
                os.killpg(proc.pid, signal.SIGKILL)
            with suppress(subprocess.TimeoutExpired):
                proc.wait(timeout=10)
        rc = proc.poll()
    finally:
        selected.close()
        proc.stdout.close()
        proc.stderr.close()
    try:
        os.killpg(proc.pid, 0)
    except ProcessLookupError:
        retired = proc.poll() is not None
    except PermissionError:
        retired = False
    else:
        retired = False
    # After direct exit, a numeric group probe is observation only. Unknown
    # descendants or denied observation are sticky HOLD with no successor.
    out, err = bytes(output["stdout"]), bytes(output["stderr"])
    if label == "package-signature":
        signature_metrics = signature_counts(
            out, err, rc=rc, retired=retired, samples=samples, required_missing=len(set(required) - loaded)
        )
        if not retired:
            signature_step(label, "retirement")
        elif reason == "natural":
            signature_step(label, "receipt")
    # Private receipt only; no stderr text, paths or hashes printed publicly.
    receipt = {
        "label": label,
        "argv": argv,
        "pid": proc.pid,
        "rc": rc,
        "reason": reason,
        "retired": retired,
        "stdout": bytes_id(out),
        "stderr": bytes_id(err),
        "live_samples": samples,
        "birth": birth,
        "observed_file_roles": seen,
    }
    receipts.append(receipt)
    need(RECEIPT_ROOT is not None)
    write_owned(RECEIPT_ROOT / (label + ".stdout"), out)
    write_owned(RECEIPT_ROOT / (label + ".stderr"), err)
    save_json(RECEIPT_ROOT / (label + ".command.json"), receipt)
    if reason == "natural" and retired:
        signature_step(label, "command")
    need(reason == "natural" and retired and rc == 0 and len(out) <= CAP and len(err) <= CAP)
    if image is not None:
        signature_step(label, "required-maps")
        need(samples > 0 and set(required) <= loaded)
        signature_step(label, "system-recheck")
        for key, identity in system.items():
            need(system_role(key)[1] == identity)
    signature_step(label, "return")
    return out, err


def git_read(git, root, env, args, label, receipts):
    stdout, stderr = run(label, [git, *args], root, env, receipts, 30)
    need(not stderr)
    return stdout


def strict_json(data):
    def pairs(rows):
        result = {}
        for key, value in rows:
            need(key not in result)
            result[key] = value
        return result

    return json.loads(data.decode("utf-8", "strict"), object_pairs_hook=pairs, parse_constant=lambda value: need(False))


def package_archive_roles(data):
    result = {}
    with zipfile.ZipFile(io.BytesIO(data), "r") as archive:
        for info in archive.infolist():
            name = info.filename
            rel(name)
            need(name not in result and not info.is_dir())
            content = archive.read(info)
            need(len(content) == info.file_size)
            result[name] = bytes_id(content)
        nuspec = archive.read("Microsoft.CST.DevSkim.CLI.nuspec")
    need(len(result) == 302)
    return result, nuspec


def expected_shim(template, entry, shim):
    need(template.count(HOST_SLOT) == 1 and entry.is_relative_to(shim.parent))
    offset = template.index(HOST_SLOT)
    path = entry.relative_to(shim.parent).as_posix().encode("ascii")
    need(
        0 < len(path) < 1024
        and offset + 1024 <= len(template)
        and template[offset + len(HOST_SLOT) : offset + 1024] == b"\0" * (1024 - len(HOST_SLOT))
    )
    # Pure expected verifier only. SDK-generated actual shim is never edited.
    prefix = path + b"\0" * max(0, len(HOST_SLOT) - len(path))
    return template[:offset] + prefix + template[offset + len(prefix) :]


def check_assets(path, expected_tools):
    _, raw = read_role(path, MIB, True)
    doc = strict_json(raw)
    need(
        type(doc) is dict
        and set(doc) == {"version", "targets", "libraries", "projectFileDependencyGroups"}
        and doc["version"] == 3
        and doc["libraries"] == {}
        and doc["projectFileDependencyGroups"] == {}
    )
    targets = doc["targets"]
    need(type(targets) is dict and len(targets) == 1)
    target, libs = next(iter(targets.items()))
    need(
        target in ("net10.0/linux-x64", ".NETCoreApp,Version=v10.0/linux-x64") and type(libs) is dict and len(libs) == 1
    )
    identity, lib = next(iter(libs.items()))
    need(
        identity.casefold() == PACKAGE_ID + "/" + PACKAGE_VERSION
        and type(lib) is dict
        and set(lib) <= {"type", "packageType", "tools"}
        and lib.get("type") == "package"
    )
    if "packageType" in lib:
        need(lib["packageType"] == ["DotnetTool"])
    tools = lib.get("tools")
    need(
        type(tools) is dict
        and set(tools) == {"tools/net10.0/any/" + name for name in expected_tools}
        and all(type(value) is dict and not value for value in tools.values())
    )


def check_install(toolroot, sdk, package, projection, archive_roles, nuspec, feed, package_data):
    actual = inventory(toolroot, 2048, 512 * MIB)
    top = toolroot / ".store" / PACKAGE_ID / PACKAGE_VERSION
    install = top / PACKAGE_ID / PACKAGE_VERSION
    entry = install / "tools/net10.0/any/devskim.dll"
    shim = toolroot / "devskim"
    need(set(actual) >= {"devskim", (top / "project.assets.json").relative_to(toolroot).as_posix()})
    check_assets(top / "project.assets.json", projection.closures["net10.0"])
    for tfm, count in (("net10.0", 97), ("net9.0", 97), ("net8.0", 101)):
        selected = inventory(install / "tools" / tfm / "any", 512, 256 * MIB)
        observed = {key: package.BodyPin(*value) for key, value in selected.items()}
        need(package.match_installed(projection, tfm, observed) == count)
    for name, identity in actual.items():
        p = toolroot / name
        if p == shim or p == top / "project.assets.json":
            continue
        need(p.is_relative_to(install))
        leaf = p.relative_to(install).as_posix()
        if leaf == NUPKG_NAME:
            need(identity == (NUPKG_BYTES, NUPKG_SHA))
        elif leaf == NUPKG_NAME + ".sha512":
            _, raw = read_role(p, 4096, True)
            # SDK ToolPackageDownloader source hashes the nuspec stream for its
            # generated hash role. Do not equate this to the full-package SHA.
            need(raw == base64.b64encode(hashlib.sha512(nuspec).digest()))
        elif leaf == ".nupkg.metadata":
            _, raw = read_role(p, 4096, True)
            meta = strict_json(raw)
            need(
                type(meta) is dict
                and set(meta) == {"version", "contentHash", "source"}
                and meta["version"] == 2
                and meta["source"] == str(feed)
            )
            need(meta["contentHash"] == base64.b64encode(hashlib.sha512(package_data).digest()).decode("ascii"))
        elif leaf.casefold() == PACKAGE_ID + ".nuspec":
            need(identity == bytes_id(nuspec))
        else:
            need(leaf in archive_roles and identity == archive_roles[leaf])
    need(actual[(install / NUPKG_NAME).relative_to(toolroot).as_posix()] == (NUPKG_BYTES, NUPKG_SHA))
    template = elf_x64(sdk / "sdk" / SDK_VERSION / "AppHostTemplate/apphost")
    actual_shim = elf_x64(shim)
    need(actual_shim == expected_shim(template, entry, shim))
    need(os.access(shim, os.X_OK))
    return actual, entry, shim


def fixture_snapshot(root, expected, git, env, receipts, label):
    paths = {}
    for parent, directories, files in os.walk(root, followlinks=False):
        if Path(parent) == root:
            need(".git" in directories)
            regular_root(root / ".git")
            directories.remove(".git")
        for name in directories:
            regular_root(Path(parent) / name)
        for name in files:
            p = Path(parent) / name
            key = p.relative_to(root).as_posix()
            need(key in expected and key not in paths)
            _, body = read_role(p, 1024, True)
            paths[key] = body
    need(paths == expected)

    def g(*args):
        return git_read(git, root, env, args, label + "-" + str(len(receipts)), receipts)

    sha = g("rev-parse", "HEAD").decode("ascii").strip()
    need(
        re.fullmatch(r"[0-9a-f]{40}", sha)
        and g("symbolic-ref", "--short", "HEAD") == b"calibration\n"
        and not g("remote")
        and not g("status", "--porcelain=v1", "--untracked-files=all")
    )
    listed = g("ls-files", "-z")
    need(listed == b"".join(name.encode("ascii") + b"\0" for name in sorted(expected)))
    commit = g("cat-file", "commit", sha)
    need(commit_id(commit) == sha)
    for name, body in paths.items():
        need(g("show", sha + ":" + name) == body)
    return sha, paths


def main():
    global RECEIPT_ROOT
    need(
        sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
        and not sys.flags.optimize
        and sys.version_info[:3] == (3, 15, 3)
        and sys.platform == "linux"
        and os.uname().machine == "x86_64"
    )
    need(
        field("RUNNER_ENVIRONMENT") == "github-hosted"
        and field("RUNNER_OS") == "Linux"
        and field("RUNNER_ARCH") == "X64"
        and field("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
        and field("GITHUB_EVENT_NAME") in ("workflow_dispatch", "push")
        and field("GITHUB_REF") == "refs/heads/main"
        and field("GITHUB_RUN_ATTEMPT") == "1"
        and field("FLITZ_KNOWN_PUBLIC") == "public:false"
    )
    head, run_id = field("GITHUB_SHA"), field("GITHUB_RUN_ID")
    need(
        re.fullmatch(r"[0-9a-f]{40}", head)
        and head == field("EXPECTED_HEAD") == field("GITHUB_WORKFLOW_SHA")
        and field("GITHUB_WORKFLOW_REF")
        == "strmt7/FlitzZip/.github/workflows/devskim-known-calibration.yml@refs/heads/main"
        and re.fullmatch(r"[0-9]{1,32}", run_id)
        and "GH_TOKEN" not in os.environ
        and "GITHUB_TOKEN" not in os.environ
    )
    push_before = calibration_delivery(
        field("GITHUB_EVENT_NAME"),
        head,
        os.environ.get("FLITZ_KNOWN_PUSH_BEFORE", ""),
        os.environ.get("FLITZ_KNOWN_PUSH_AFTER", ""),
        os.environ.get("FLITZ_KNOWN_PUSH_FLAGS", ""),
    )
    workspace = regular_root(Path(field("GITHUB_WORKSPACE")))
    temporary = regular_root(Path(field("RUNNER_TEMP")))
    need(
        not workspace.is_relative_to(temporary)
        and not temporary.is_relative_to(workspace)
        and shutil.disk_usage(temporary).free >= 5 * GIB
    )
    root = temporary / ("flitz-devskim-known-" + run_id)
    need(not os.path.lexists(root))
    os.umask(0o077)
    root.mkdir(mode=0o700)
    for name in ("home", "tmp", "feed", "verification", "receipts", "cwd", "package-cache"):
        (root / name).mkdir(mode=0o700)
    RECEIPT_ROOT = root / "receipts"
    verified = root / "verification"
    (verified / "tools").mkdir(mode=0o700)
    receipts = []
    git, git_pin = system_role("/usr/bin/git")
    need(os.access(git, os.X_OK))
    clean_env = {
        "HOME": str(root / "home"),
        "TMPDIR": str(root / "tmp"),
        "PATH": "/usr/bin:/bin",
        "LC_ALL": "C",
        "LANG": "C",
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_OPTIONAL_LOCKS": "0",
    }
    mark("git-source")
    # Read exact canonical Git objects, not a possibly CRLF-converted checkout.
    # No real repository scan or generic traversal. Only these source roles.
    need(
        git_read(git, workspace, clean_env, ["rev-parse", "HEAD"], "source-head", receipts)
        == (head + "\n").encode("ascii")
    )
    if push_before is not None:
        current_commit = git_read(git, workspace, clean_env, ["cat-file", "commit", head], "push-head", receipts)
        previous_commit = git_read(
            git, workspace, clean_env, ["cat-file", "commit", push_before], "push-before", receipts
        )
        changed = git_read(
            git,
            workspace,
            clean_env,
            [
                "diff-tree",
                "--no-commit-id",
                "--name-only",
                "-z",
                "-r",
                "--no-renames",
                "--no-ext-diff",
                "--no-textconv",
                push_before,
                head,
            ],
            "push-paths",
            receipts,
        )
        push_selection(current_commit, previous_commit, changed, head, push_before)
    for name, (size, digest, native) in PINS.items():
        body = git_read(
            git, workspace, clean_env, ["cat-file", "blob", head + ":" + name], "source-" + str(len(receipts)), receipts
        )
        need(bytes_id(body) == (size, digest) and blob_id(body) == native)
        destination = verified / (
            name if not name.startswith("tools/devskim_qualification/") else name[len("tools/devskim_qualification/") :]
        )
        write_owned(destination, body)
    # The exact outer workflow pins and supplies this canonical actor source.
    raw_actor = globals().get("ORIGINAL_ACTOR_RAW")
    need(type(raw_actor) is bytes and 0 < len(raw_actor) <= CAP)
    write_owned(verified / "devskim_known_hosted_actor.py", raw_actor)
    sys.path.insert(0, str(verified))
    mark("actor-tests")
    import test_devskim_known_hosted_actor as actors_test

    actors_test.TEST_ROOT = root / "tmp"
    before_tests = inventory(verified, 32, 4 * MIB)
    actor_suite = unittest.defaultTestLoader.loadTestsFromModule(actors_test)
    need(actor_suite.countTestCases() == 13)
    actor_stream = io.StringIO()
    actor_result = unittest.TextTestRunner(stream=actor_stream, verbosity=2).run(actor_suite)
    write_owned(root / "receipts" / "actor-tests.txt", actor_stream.getvalue().encode("utf-8"))
    need(
        actor_result.testsRun == 13
        and actor_result.wasSuccessful()
        and not actor_result.skipped
        and inventory(verified, 32, 4 * MIB) == before_tests
        and not any((root / "tmp").iterdir())
    )
    import devskim_known_calibration as known
    import devskim_package_metadata as package

    mark("package-download")
    feed = root / "feed"
    nupkg = feed / NUPKG_NAME
    nupkg_id = download(NUPKG_URL, nupkg, NUPKG_BYTES, NUPKG_SHA, "sha256", NUPKG_BYTES)
    mark("package-inert")
    _, package_data = read_role(nupkg, NUPKG_BYTES, True)
    _, profile = read_role(verified / "package_profile.json", 27426, True)
    projection = package.inspect_package(package_data, profile)
    need(projection.driver == known.DRIVER and projection.frameworks == 3 and projection.embedded_roles == 55)
    members = package.package_members(package_data)
    library = package.read_assembly(members.selected["tools/net10.0/any/Microsoft.DevSkim.dll"])
    language = library.resources[LANGUAGE_ROLE]
    need(bytes_id(language) == LANGUAGE_RENDERED and b"\r" not in language.replace(b"\r\n", b""))
    canonical_language = language.replace(b"\r\n", b"\n")
    need(
        bytes_id(canonical_language) == LANGUAGE_SOURCE
        and blob_id(canonical_language) == "15940a794828d8af3d0993f66e0bdd7aebfbe847"
    )
    write_owned(verified / "languages.json", canonical_language)
    archive_roles, nuspec = package_archive_roles(package_data)
    verification_inventory = inventory(verified, 32, 4 * MIB)
    need(len(verification_inventory) == len(PINS) + 2)
    mark("synthetic-tests")
    suite = unittest.defaultTestLoader.loadTestsFromName("test_devskim_known_calibration")
    need(suite.countTestCases() == 5)
    test_stream = io.StringIO()
    outcome = unittest.TextTestRunner(stream=test_stream, verbosity=2).run(suite)
    write_owned(root / "receipts" / "synthetic-tests.txt", test_stream.getvalue().encode("utf-8"))
    need(
        outcome.testsRun == 5
        and outcome.wasSuccessful()
        and not outcome.skipped
        and inventory(verified, 32, 4 * MIB) == verification_inventory
    )
    _, rule_profile = read_role(verified / "static_rule_profile.json", 31952, True)
    mark("sdk-download")
    sdk_archive = root / "sdk.tar.gz"
    sdk_id = download(SDK_URL, sdk_archive, 512 * MIB, SDK_SHA512, "sha512")
    mark("sdk-extract")
    sdk = root / "sdk"
    sdk_inventory = extract_sdk(sdk_archive, sdk)
    for notice in ("LICENSE.txt", "ThirdPartyNotices.txt"):
        need(notice in sdk_inventory and sdk_inventory[notice][0] > 100)
    for path in (
        "dotnet",
        "host/fxr/" + RUNTIME + "/libhostfxr.so",
        "shared/Microsoft.NETCore.App/" + RUNTIME + "/libcoreclr.so",
        "shared/Microsoft.NETCore.App/" + RUNTIME + "/libhostpolicy.so",
        "shared/Microsoft.NETCore.App/" + RUNTIME + "/System.Private.CoreLib.dll",
        "sdk/" + SDK_VERSION + "/AppHostTemplate/apphost",
    ):
        need(path in sdk_inventory)
    dotnet = sdk / "dotnet"
    elf_x64(dotnet)
    need(os.access(dotnet, os.X_OK))
    env = {
        **clean_env,
        "DOTNET_ROOT": str(sdk),
        "DOTNET_ROOT_X64": str(sdk),
        "DOTNET_CLI_HOME": str(root / "home"),
        "DOTNET_CLI_TELEMETRY_OPTOUT": "1",
        "DOTNET_SKIP_FIRST_TIME_EXPERIENCE": "1",
        "DOTNET_NOLOGO": "1",
        "DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE": "true",
        "NUGET_PACKAGES": str(root / "package-cache"),
    }
    mark("sdk-identity")
    for label, args, validator in (
        ("sdk-version", ["--version"], lambda out: out == (SDK_VERSION + "\n").encode("ascii")),
        (
            "sdk-list",
            ["--list-sdks"],
            lambda out: out == (SDK_VERSION + " [" + str(sdk / "sdk") + "]\n").encode("ascii"),
        ),
        (
            "runtime-list",
            ["--list-runtimes"],
            lambda out: (
                set(out.decode("ascii").splitlines())
                == {
                    "Microsoft.NETCore.App " + RUNTIME + " [" + str(sdk / "shared/Microsoft.NETCore.App") + "]",
                    "Microsoft.AspNetCore.App " + RUNTIME + " [" + str(sdk / "shared/Microsoft.AspNetCore.App") + "]",
                }
            ),
        ),
    ):
        out, err = run(label, [dotnet, *args], root / "cwd", env, receipts, 60)
        need(not err and validator(out))
    mark("package-signature")
    signature_step("package-signature", "preparation")
    config = ET.Element("configuration")
    sources = ET.SubElement(config, "packageSources")
    ET.SubElement(sources, "clear")
    ET.SubElement(sources, "add", key="verified", value=str(feed))
    ET.SubElement(ET.SubElement(config, "fallbackPackageFolders"), "clear")
    nuget_config = feed / "NuGet.Config"
    config_bytes = ET.tostring(config, encoding="utf-8", xml_declaration=True)
    write_owned(nuget_config, config_bytes)
    toolroot = root / "tool"
    need(not os.path.lexists(toolroot))
    allowed_sdk = {sdk / name: ident for name, ident in sdk_inventory.items()}
    allowed_intake = {**allowed_sdk, nupkg: nupkg_id, nuget_config: bytes_id(config_bytes)}
    core = sdk / "shared/Microsoft.NETCore.App" / RUNTIME / "libcoreclr.so"
    # Normal NuGet signature and certificate-chain validation. Do not waive
    # trust/revocation failures or claim a separately pinned signer fingerprint.
    signature_out, signature_err = run(
        "package-signature",
        [dotnet, "nuget", "verify", nupkg, "--all", "--configfile", nuget_config, "--verbosity", "normal"],
        root / "cwd",
        env,
        receipts,
        120,
        image=dotnet,
        allowed=allowed_intake,
        required=(dotnet, core),
    )
    # A successful command with any explicit NuGet warning/error is not an
    # adequate signature admission. Require the documented success line and
    # preserve the ordinary private complete stdout. No issuer pin inferred.
    signature_step("package-signature", "stdout-decode")
    text = signature_out.decode("utf-8", "strict")
    signature_step("package-signature", "stderr")
    need(not signature_err)
    signature_step("package-signature", "success-line")
    need(text.splitlines().count("Successfully verified package 'Microsoft.CST.DevSkim.CLI.1.0.100'.") == 1)
    signature_step("package-signature", "warning-or-error")
    need(not re.search(r"(?im)\b(?:warning|error)\b|\bNU[0-9]{4}\b", text))
    signature_step("package-signature", "package-recheck")
    need(read_role(nupkg, NUPKG_BYTES) == nupkg_id)
    signature_step("package-signature", "complete")
    mark("tool-install")
    _, install_err = run(
        "tool-install",
        [
            dotnet,
            "tool",
            "install",
            "--tool-path",
            toolroot,
            "--configfile",
            nuget_config,
            "--framework",
            "net10.0",
            PACKAGE_ID,
            "--version",
            PACKAGE_VERSION,
        ],
        root / "cwd",
        env,
        receipts,
        240,
        image=dotnet,
        allowed=allowed_intake,
        required=(dotnet, core),
    )
    need(not install_err)
    mark("installed-custody")
    need(
        inventory(sdk) == sdk_inventory
        and bytes_id(config_bytes) == read_role(nuget_config, 8192)
        and read_role(nupkg, NUPKG_BYTES) == nupkg_id
    )
    installed, entry, shim = check_install(
        toolroot, sdk, package, projection, archive_roles, nuspec, feed, package_data
    )
    allowed = {**allowed_sdk, **{toolroot / name: ident for name, ident in installed.items()}}
    for arm in known.ARMS:
        mark("known-" + arm)
        armroot = root / ("fixture-" + arm)
        armroot.mkdir(mode=0o700)
        expected = known.fixture_sources(arm)
        for name, body in expected.items():
            p = armroot / rel(name)
            p.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
            write_owned(p, body)
        genv = {**clean_env, "GIT_AUTHOR_DATE": "2026-01-02T03:04:06Z", "GIT_COMMITTER_DATE": "2026-01-02T03:04:06Z"}

        def g(*args, _armroot=armroot, _genv=genv, _arm=arm):
            return git_read(git, _armroot, _genv, args, _arm + "-git-" + str(len(receipts)), receipts)

        g("init", "--quiet", "--template=", "--object-format=sha1", "--initial-branch=calibration")
        g("config", "--local", "core.autocrlf", "false")
        g("add", "--", *sorted(expected))
        g(
            "-c",
            "user.name=Known Fixture",
            "-c",
            "user.email=fixture@example.invalid",
            "commit",
            "--quiet",
            "-m",
            "Known noncredential calibration",
        )
        revision, before = fixture_snapshot(armroot, expected, git, genv, receipts, arm + "-before")
        report_path = root / "receipts" / (arm + ".sarif")
        need(not os.path.lexists(report_path))
        # One explicit exclusion only: the new synthetic Git metadata. The
        # exact authored source roster contains no other excluded files.
        _, scan_err = run(
            arm + "-scanner",
            [
                shim,
                "analyze",
                "-I",
                armroot,
                "--base-path",
                armroot,
                "-O",
                report_path,
                "-f",
                "sarif",
                "--ignore-globs",
                "**/.git/**",
                "--disable-supression",
                "--skip-excerpts",
            ],
            armroot,
            env,
            receipts,
            120,
            image=shim,
            allowed=allowed,
            required=(shim, core, entry),
        )
        need(not scan_err)
        revision_after, after = fixture_snapshot(armroot, expected, git, genv, receipts, arm + "-after")
        need(revision == revision_after)
        ident, raw = read_role(report_path, known.MAX_CALIBRATION_REPORT, True)
        result = known.public_receipt(
            known.observe_known(
                arm=arm,
                synthetic_revision=revision,
                driver=projection.driver,
                source_before=before,
                source_after=after,
                rule_profile=rule_profile,
                language_profile=canonical_language,
                raw=raw,
            )
        )
        save_json(root / "receipts" / (arm + ".private.json"), {"known": result, "raw": ident, "revision": revision})
        need(
            check_install(toolroot, sdk, package, projection, archive_roles, nuspec, feed, package_data)[0] == installed
        )
        # No raw report, digest, rule, path, source value or private exception in logs.
        print(
            "DEVSKIM_KNOWN_R1 state=KNOWN_FIXTURE_ONLY arm="
            + arm
            + " source_roles="
            + str(result["source_roles"])
            + " results="
            + str(result["results"])
            + " empty_excerpts="
            + str(result["empty_excerpts_removed"])
            + " partition_authorized=false repository_coverage=UNASSESSED",
            flush=True,
        )
    mark("final-custody")
    need(
        inventory(sdk) == sdk_inventory
        and read_role(sdk_archive, 512 * MIB, digest="sha512") == sdk_id
        and read_role(nupkg, NUPKG_BYTES) == nupkg_id
        and system_role(git)[1] == git_pin
        and inventory(toolroot, 2048, 512 * MIB) == installed
        and read_role(nuget_config, 8192) == bytes_id(config_bytes)
        and inventory(verified, 32, 4 * MIB) == verification_inventory
    )
    for name, pin in PINS.items():
        body = git_read(
            git,
            workspace,
            clean_env,
            ["cat-file", "blob", head + ":" + name],
            "final-source-" + str(len(receipts)),
            receipts,
        )
        need(bytes_id(body) == pin[:2] and blob_id(body) == pin[2])
    save_json(
        root / "receipts" / "private-receipt.json",
        {
            "schema": "flitz-devskim-known-private/1",
            "head": head,
            "run": run_id,
            "sdk": sdk_id,
            "package": nupkg_id,
            "sdk_inventory": sdk_inventory,
            "tool_inventory": installed,
            "commands": receipts,
            "coverage": "UNASSESSED",
            "partition_authorized": False,
            "sampled_mappings_only": True,
        },
    )
    print(
        "DEVSKIM_KNOWN_R1 state=COMPLETE fixtures=3 pure_actor_tests=13 pure_report_tests=5 "
        "sdk=10.0.405 runtime=10.0.16 tool=1.0.100 selected_roles=97 all_package_tool_roles=295 "
        "partition_authorized=false repository_coverage=UNASSESSED",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception:
        if phase == "package-signature":
            print(signature_hold_marker(), flush=True)
        print("DEVSKIM_KNOWN_R1 state=HOLD phase=" + phase + " repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
