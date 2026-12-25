"""Public-hosted maintained known DevSkim calibration; never scan the product tree.

Original source-only actor. Independently frozen publisher identities and exact
known fixtures. No SARIF or raw/metadata-path/hash publication, no category
authorization and no repository coverage inference.
"""

import base64
import errno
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
import tempfile
import time
import unittest
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET
import zipfile
from contextlib import contextmanager, suppress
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
        14299,
        "b995b751aa14659b543dfa5c855e78948835ddc09beb9368f87e3e8e5d012583",
        "201ac18d3c24f1c4b09c84a236356728465e30c4",
    ),
    "tools/devskim_qualification/devskim_lossless_sharder.py": (
        24738,
        "f30ddae41ffae5596b9782c2f4387c9f7ee50c8a4e63cef53031d666cbb82759",
        "e74e13a11e095d0b9552a07aba722761e581acd9",
    ),
    "tools/devskim_qualification/devskim_source_geometry.py": (
        18429,
        "e0bd22ecace5696ee14de944694b37d0865aa6c080c0f16a6c89a441f3a9104e",
        "8b91b098c80d08f985db7c4cdda24916a3b01413",
    ),
    "tools/devskim_qualification/devskim_package_metadata.py": (
        25187,
        "3255ae3ab4c11b86f19ecf500f0438b595f39d77ea261d2541aad9b4f7751e60",
        "edafdca8af5c294f1ad066aaac00b536410d1e5f",
    ),
    "tools/devskim_qualification/static_rule_profile.json": (
        31952,
        "93b6df8ff152b2e8b2be7d92b0e567ca4f102139008f4c4869961d7e4ce43c03",
        "32d4e2a14d220c9b1dab4b33f5065243a07980f2",
    ),
    "tools/devskim_qualification/devskim_known_calibration.py": (
        9377,
        "d937e7e85d54474195e214f643cbd7cb5de2a692cb8fcb49f7215921e14b4b74",
        "7bd3a4809cd57bc3f4f9522b177d90d506c713d8",
    ),
    "tools/devskim_qualification/test_devskim_known_calibration.py": (
        8971,
        "37ebc84baf1df34871da57a29664972e4732f54ce2dca234986fcd5792b6a84b",
        "a08c716e741a8a6f66f33a2a39acfcbb9de791e1",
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
        36983,
        "a881393e6411692ac1f8c3a592c340a670a52fffe4e6577f9464ba52a0b2983b",
        "94d06b514409c713eaff3e77dc6928548463fa72",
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
    "signature-host-ready",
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
    need(
        (signature_step_name in SIGNATURE_STEPS or signature_step_name in SIGNATURE_LIFE_CAUSES)
        and set(signature_metrics) == set(SIGNATURE_METRIC_KEYS)
    )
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


def blob_id(body, native):
    # Native Git object identity, not independent content authentication.
    need(callable(native))
    return native("blob", body)


def commit_id(body, native):
    need(callable(native))
    return native("commit", body)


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


def push_selection(current, previous, changed, head, before, native):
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
        and commit_id(current, native) == head
        and commit_id(previous, native) == before
    )
    return push_structure(current, changed, before)


def push_structure(current, changed, before):
    # Structural subcheck only; never authorizes push on its own.
    need(
        type(current) is bytes
        and type(changed) is bytes
        and type(before) is str
        and re.fullmatch(r"[0-9a-f]{40}", before)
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


def signature_notice_fault(error):
    # Closed diagnostic classes only. Never print an exception, path or body.
    if isinstance(error, OSError):
        return {
            errno.ENOENT: "NOT_FOUND",
            errno.ENOTDIR: "NOT_DIRECTORY",
            errno.EACCES: "ACCESS",
            errno.EPERM: "PERMISSION",
            errno.ELOOP: "LOOP",
            errno.EIO: "IO",
            errno.ESTALE: "STALE",
            None: "NO_ERRNO",
        }.get(error.errno, "OTHER_OS")
    if isinstance(error, ValueError):
        return "VALUE"
    if isinstance(error, RuntimeError):
        return "RUNTIME"
    return "OTHER"


def system_role(path, *, label=None, notice_diagnostic=False):
    if notice_diagnostic:
        need(type(notice_diagnostic) is bool and path == SIGNATURE_HOST_ROLES[5] and label is None)
    substage = 1
    try:
        signature_step(label, "map-system-resolve")
        p = Path(path).resolve(strict=True)
        substage = 2
        signature_step(label, "map-system-roster")
        need(p.is_relative_to(Path("/usr")) or p == Path("/etc/ld.so.cache"))
        substage = 3
        signature_step(label, "map-system-stat")
        st = p.stat()
        substage = 4
        signature_step(label, "map-system-protection")
        need(st.st_uid == 0)
        substage = 5
        need(stat.S_ISREG(st.st_mode))
        substage = 6
        need(not st.st_mode & 0o022)
        substage = 7
        need(not os.access(p, os.W_OK))
        substage = 8
        signature_step(label, "map-system-bytes")
        return p, read_role(p, 128 * MIB)
    except Exception as error:
        if notice_diagnostic:
            print(
                f"DEVSKIM_SIGNATURE_HOST_NOTICE_R3 state=HOLD substage={substage:02d} "
                f"fault={signature_notice_fault(error)}",
                flush=True,
            )
        raise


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


# Same-job authored preflight and dedicated package-signature supervisor.
# Ordinary Git/tool/known scanner execution and map-role admission below are
# unchanged. No hostile-process or complete-transient-mapping claim.
SIGNATURE_CONTROL_MODES = ("natural", "malformed", "terminal", "timeout", "adopt")
SIGNATURE_LIFE_CAUSES = (
    "lifecycle-entry",
    "lifecycle-abi",
    "lifecycle-prior-child",
    "lifecycle-subreaper",
    "lifecycle-pidfd",
    "lifecycle-terminal",
    "lifecycle-live",
    "lifecycle-signal",
    "lifecycle-reap",
    "lifecycle-group",
    "lifecycle-group-exists",
    "lifecycle-lineage",
    "lifecycle-restore",
    "lifecycle-custody",
    "lifecycle-control",
)
SIGNATURE_LIFE_CURRENT = None
SIGNATURE_HOST_ROLES = (
    "/usr/lib/x86_64-linux-gnu/libc.so.6",
    "/usr/include/x86_64-linux-gnu/bits/sigaction.h",
    "/usr/include/x86_64-linux-gnu/bits/types/__sigset_t.h",
    "/usr/include/x86_64-linux-gnu/bits/signum-arch.h",
    "/usr/include/linux/prctl.h",
    "/usr/share/doc/libc6/copyright",
)
SIGNATURE_CONTROL_SOURCE = rb'''"""Exact authored-only harmless process lifecycle child. Never a supplier."""
import os
import sys
import time

def emit(body):
    if os.write(1,body)!=len(body):
        os._exit(79)

def main():
    if len(sys.argv)!=2 or not (sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode):
        os._exit(79)
    mode=sys.argv[1]
    if mode=="natural":
        emit(b"LIFECYCLE_CHILD natural\n");os._exit(0)
    if mode=="malformed":
        emit(b"LIFECYCLE_CHILD malformed\n");os._exit(7)
    if mode=="terminal":
        emit(b"LIFECYCLE_CHILD terminal\n");os._exit(0)
    if mode=="timeout":
        emit(b"LIFECYCLE_CHILD waiting\n")
        time.sleep(5)
        emit(b"LIFECYCLE_CHILD natural-end\n");os._exit(0)
    if mode=="adopt":
        emit(b"LIFECYCLE_CHILD parent\n")
        other=os.fork()
        if other==0:
            time.sleep(0.8)
            emit(b"LIFECYCLE_CHILD descendant\n");os._exit(0)
        os._exit(0)
    os._exit(79)

if __name__=="__main__":
    main()
'''


class SignatureLife:
    def __init__(self):
        self.first = "NONE"
        self.mode = "UNSET"
        self.direct = "NOT_STARTED"
        self.group = "NOT_QUERIED"
        self.lineage = "NOT_QUALIFIED"
        self.signal = "NONE"
        self.signal_status = "NOT_ATTEMPTED"
        self.cleanup = "NOT_REQUESTED"
        self.terminal_rc = self.reap_rc = self.birth = self.own_pid = None
        self.adopted = []
        self.group_queries = self.terminal_samples = self.live_samples = 0
        self.eof = False
        self.restored = False
        self.captured = False

    def cause(self, value):
        need(value in SIGNATURE_STEPS or value in SIGNATURE_LIFE_CAUSES)
        if self.first == "NONE":
            self.first = value

    def summary(self):
        return {
            "mode": self.mode,
            "first": self.first,
            "direct": self.direct,
            "group": self.group,
            "lineage": self.lineage,
            "signal": self.signal,
            "signal_status": self.signal_status,
            "cleanup": self.cleanup,
            "terminal_rc": self.terminal_rc,
            "reap_rc": self.reap_rc,
            "adopted": list(self.adopted),
            "group_queries": self.group_queries,
            "terminal_samples": self.terminal_samples,
            "live_samples": self.live_samples,
            "eof": self.eof,
            "restored": self.restored,
            "captured": self.captured,
        }


def signature_life_closed(state, mode):
    if (
        state.direct != "REAPED"
        or type(state.reap_rc) is not int
        or type(state.terminal_rc) is not int
        or state.reap_rc != state.terminal_rc
        or type(state.terminal_samples) is not int
        or state.terminal_samples != 1
        or state.lineage != "CLOSED"
        or type(state.group_queries) is not int
        or state.group_queries != 1
    ):
        return False
    if mode == "adopt":
        return state.group in ("ABSENT", "EXISTS") and state.adopted == [0]
    return state.group == "ABSENT" and not state.adopted


def signature_life_capture(state, mode):
    return (
        signature_life_closed(state, mode)
        and state.eof is True
        and state.restored is True
        and (state.first == "NONE" or mode == "timeout" and state.first == "capture-timeout")
    )


def signature_life_ordinary(state):
    return (
        signature_life_capture(state, "natural")
        and state.first == "NONE"
        and state.signal == "NONE"
        and state.signal_status == "NOT_ATTEMPTED"
        and state.reap_rc == 0
    )


def signature_life_cleanup_allowed(state, same):
    # A verified own still-waitable original only. A map/capture refusal may
    # require ordinary bounded cleanup, but unknown process observation never
    # gives numeric signal authority. No repeat or late nonzero signal.
    cleanup_cause = (
        state.first in ("capture-timeout", "stream-size", "capture")
        or state.first in SIGNATURE_STEPS
        and state.first.startswith("map-")
    )
    return (
        cleanup_cause
        and same is True
        and state.direct == "LIVE"
        and state.signal == "NONE"
        and state.terminal_rc is None
        and state.reap_rc is None
        and state.terminal_samples == 0
        and state.group_queries == 0
        and state.cleanup == "NOT_REQUESTED"
        and state.birth is not None
    )


def signature_lifecycle_marker():
    state = SIGNATURE_LIFE_CURRENT
    need(isinstance(state, SignatureLife))
    need(state.first == "NONE" or state.first in SIGNATURE_STEPS or state.first in SIGNATURE_LIFE_CAUSES)
    need(state.mode in ("UNSET", "supplier", *SIGNATURE_CONTROL_MODES))
    need(state.direct in ("NOT_STARTED", "LIVE", "EXIT_OBSERVED", "REAPED", "UNKNOWN"))
    need(state.group in ("NOT_QUERIED", "ABSENT", "EXISTS", "DENIED", "ERROR"))
    need(state.lineage in ("NOT_QUALIFIED", "ADOPTED", "CLOSED", "UNCONFIRMED"))
    need(state.signal in ("NONE", "ONE_PRE_REAP_ORIGINAL") and len(state.adopted) <= 4)
    need(state.signal_status in ("NOT_ATTEMPTED", "SENT", "ABSENT", "UNCONFIRMED") and type(state.captured) is bool)
    need(state.cleanup in ("NOT_REQUESTED", "REFUSED_TERMINAL", "REFUSED_UNCONFIRMED", "ATTEMPTED"))
    return (
        "DEVSKIM_SIGNATURE_LIFECYCLE_R1 mode="
        + state.mode
        + " first="
        + state.first
        + " direct="
        + state.direct
        + " group="
        + state.group
        + " lineage="
        + state.lineage
        + " signal="
        + state.signal
        + " signal_status="
        + state.signal_status
        + " cleanup="
        + state.cleanup
        + " adopted="
        + str(len(state.adopted))
        + " capture="
        + ("YES" if state.captured else "UNASSESSED")
    )


def signature_single_thread():
    # Only this observer own task directory: no competing thread/reaper.
    with os.scandir("/proc/self/task") as entries:
        first = next(entries, None)
        return (
            first is not None
            and first.name == str(os.getpid())
            and first.is_dir(follow_symlinks=False)
            and next(entries, None) is None
        )


def signature_no_prior_child():
    # WNOHANG returning None means a child still exists, NOT ECHILD.
    try:
        os.waitid(os.P_ALL, 0, os.WEXITED | os.WNOHANG | os.WNOWAIT)
    except ChildProcessError as e:
        need(e.errno == errno.ECHILD)
        return True
    return False


@contextmanager
def signature_host_stage(checkpoint):
    # Closed, source-defined diagnostics. Never emit path, body, exception,
    # environment value, or a successful admission marker.
    need(type(checkpoint) is int and 1 <= checkpoint <= 27)
    try:
        yield
    except Exception:
        print(f"DEVSKIM_SIGNATURE_HOST_SNAPSHOT_R2 state=HOLD checkpoint={checkpoint:02d}", flush=True)
        raise


def signature_host_snapshot():
    # Same already-admitted setup-python runtime; verify exact actual image
    # and protected system ABI roles, not a local machine's historical digest.
    # Trusted fresh hosted job only, no hostile same-UID guarantee.
    with signature_host_stage(1):
        python = Path(sys.executable).resolve(strict=True)
    with signature_host_stage(2):
        cache = regular_root(Path(field("RUNNER_TOOL_CACHE")).resolve(strict=True))
    with signature_host_stage(3):
        need(os.geteuid() != 0)
    with signature_host_stage(4):
        need(python.is_relative_to(cache / "Python" / "3.15.3" / "x64"))
    with signature_host_stage(5):
        need(Path("/proc/self/exe").resolve(strict=True) == python)
    with signature_host_stage(6):
        need(os.access(python, os.X_OK))
    with signature_host_stage(7):
        pst = python.lstat()
    with signature_host_stage(8):
        need(stat.S_ISREG(pst.st_mode) and not pst.st_mode & 0o022 and pst.st_uid in (0, os.geteuid()))
    with signature_host_stage(9):
        py_pin = read_role(python, 128 * MIB)
    with signature_host_stage(10):
        need(stamp(pst) == stamp(python.lstat()) and pst.st_mode == python.lstat().st_mode)
    roles = {}
    bodies = {}
    for index, name in enumerate(SIGNATURE_HOST_ROLES):
        with signature_host_stage(11 + index):
            p, identity = system_role(name, notice_diagnostic=index == 5)
            roles[name] = (str(p), identity)
        if name.startswith("/usr/include/"):
            with signature_host_stage(16 + index):
                _, body = read_role(p, 128 * MIB, True)
                need(bytes_id(body) == identity)
                bodies[name] = body
    with signature_host_stage(21):
        sig = bodies[SIGNATURE_HOST_ROLES[1]]
        mask = bodies[SIGNATURE_HOST_ROLES[2]]
        signum = bodies[SIGNATURE_HOST_ROLES[3]]
        prctl = bodies[SIGNATURE_HOST_ROLES[4]]
    with signature_host_stage(22):
        shape = [
            re.search(pattern, sig)
            for pattern in (
                rb"__sighandler_t\s+sa_handler\s*;",
                rb"__sigset_t\s+sa_mask\s*;",
                rb"int\s+sa_flags\s*;",
                rb"void\s*\(\*sa_restorer\)\s*\(void\)\s*;",
            )
        ]
        need(all(shape) and [row.start() for row in shape] == sorted({row.start() for row in shape}))
    with signature_host_stage(23):
        need(len(sig) < 65536 and re.search(rb"(?m)^\s*#\s*define\s+SA_NOCLDWAIT\s+2\b", sig))
    with signature_host_stage(24):
        need(
            b"1024 / (8 * sizeof (unsigned long int))" in mask
            and re.search(rb"unsigned\s+long\s+int\s+__val\[_SIGSET_NWORDS\]\s*;", mask)
        )
    with signature_host_stage(25):
        need(re.search(rb"(?m)^\s*#\s*define\s+SIGCHLD\s+17\b", signum))
    with signature_host_stage(26):
        need(re.search(rb"(?m)^\s*#\s*define\s+PR_SET_CHILD_SUBREAPER\s+36\b", prctl))
    with signature_host_stage(27):
        need(re.search(rb"(?m)^\s*#\s*define\s+PR_GET_CHILD_SUBREAPER\s+37\b", prctl))
    return python, (str(python), py_pin, stamp(pst), pst.st_mode, pst.st_uid), roles


def signature_abi(snapshot):
    import ctypes as c

    need(
        sys.byteorder == "little"
        and os.uname().machine == "x86_64"
        and c.sizeof(c.c_void_p) == c.sizeof(c.c_ulong) == 8
        and int(signal.SIGCHLD) == 17
        and all(
            hasattr(os, n)
            for n in (
                "pidfd_open",
                "P_PIDFD",
                "P_ALL",
                "WNOWAIT",
                "WNOHANG",
                "WEXITED",
                "waitid",
                "CLD_EXITED",
                "CLD_KILLED",
                "CLD_DUMPED",
            )
        )
    )

    class SigAction(c.Structure):
        _fields_ = [("handler", c.c_void_p), ("mask", c.c_ulong * 16), ("flags", c.c_int), ("restorer", c.c_void_p)]

    need(
        c.sizeof(SigAction) == 152
        and c.alignment(SigAction) == 8
        and [getattr(SigAction, n).offset for n in ("handler", "mask", "flags", "restorer")] == [0, 8, 136, 144]
    )
    libc = c.CDLL(snapshot[2][SIGNATURE_HOST_ROLES[0]][0], use_errno=True)
    libc.sigaction.argtypes = [c.c_int, c.POINTER(SigAction), c.POINTER(SigAction)]
    libc.sigaction.restype = c.c_int
    libc.prctl.argtypes = [c.c_int, c.c_ulong, c.c_ulong, c.c_ulong, c.c_ulong]
    libc.prctl.restype = c.c_int

    def sig_default():
        act = SigAction()
        need(libc.sigaction(int(signal.SIGCHLD), None, c.byref(act)) == 0)
        need(act.handler is None and not (act.flags & 2) and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL)

    def subreaper_get():
        out = c.c_int(-1)
        need(libc.prctl(37, c.addressof(out), 0, 0, 0) == 0 and out.value in (0, 1))
        return out.value

    sig_default()
    need(subreaper_get() == 0)
    return libc, sig_default, subreaper_get


def signature_pid_terminal(fd, pid):
    info = os.waitid(os.P_PIDFD, fd, os.WEXITED | os.WNOHANG | os.WNOWAIT)
    if info is None:
        return None
    need(info.si_pid == pid and info.si_signo == int(signal.SIGCHLD))
    if info.si_code == os.CLD_EXITED:
        need(0 <= info.si_status <= 255)
        return info.si_status
    need(info.si_code in (os.CLD_KILLED, os.CLD_DUMPED) and 1 <= info.si_status <= 64)
    return -info.si_status


def signature_live_identity(pid, image):
    # Only own original unreaped Popen child. No host-wide enumeration.
    path = Path("/proc") / str(pid) / "stat"
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as stream:
        raw = stream.read(4097)
    need(0 < len(raw) <= 4096 and raw.startswith(str(pid).encode() + b" ("))
    _, sep, tail = raw.rpartition(b") ")
    need(sep and raw.endswith(b"\n"))
    fields = tail.split()
    need(len(fields) >= 20 and fields[0] not in (b"Z", b"X", b"x"))
    ppid, pgrp, sid = (int(fields[i]) for i in (1, 2, 3))
    start = int(fields[19])
    need(ppid == os.getpid() and pgrp == sid == pid and start > 0)
    need(os.readlink(str(path.parent / "exe")) == str(image))
    return ppid, pgrp, sid, start


def signature_terminal_mark(state, rc):
    need(state.terminal_rc is None and type(rc) is int)
    state.terminal_rc = rc
    state.direct = "EXIT_OBSERVED"
    state.terminal_samples += 1


def signature_signal_original(state, pfd, pid, image):
    rc = signature_pid_terminal(pfd, pid)
    if rc is not None:
        signature_terminal_mark(state, rc)
        state.cleanup = "REFUSED_TERMINAL"
        return
    try:
        fresh = signature_live_identity(pid, image)
    except (OSError, ValueError):
        rc = signature_pid_terminal(pfd, pid)
        if rc is not None:
            signature_terminal_mark(state, rc)
            state.cleanup = "REFUSED_TERMINAL"
            return
        raise
    rc = signature_pid_terminal(pfd, pid)
    if rc is not None:
        signature_terminal_mark(state, rc)
        state.cleanup = "REFUSED_TERMINAL"
        return
    if not signature_life_cleanup_allowed(state, state.birth == fresh):
        state.cause("lifecycle-live")
        state.cleanup = "REFUSED_UNCONFIRMED"
        return
    # Original leader remains waitable; at most one pre-reap signal.
    state.signal = "ONE_PRE_REAP_ORIGINAL"
    state.cleanup = "ATTEMPTED"
    try:
        os.killpg(pid, signal.SIGKILL)
        state.signal_status = "SENT"
    except ProcessLookupError:
        state.signal_status = "ABSENT"
        state.cause("lifecycle-signal")
    except OSError:
        state.signal_status = "UNCONFIRMED"
        state.cause("lifecycle-signal")


def signature_group_query(state, pid):
    need(state.direct == "REAPED" and state.group_queries == 0)
    state.group_queries = 1
    try:
        os.killpg(pid, 0)
        state.group = "EXISTS"
    except ProcessLookupError:
        state.group = "ABSENT"
    except PermissionError:
        state.group = "DENIED"
        state.cause("lifecycle-group")
    except OSError:
        state.group = "ERROR"
        state.cause("lifecycle-group")


def signature_drain(state):
    # Qualified process-local subreaper, ordinary adopted descendants only.
    # No signal to adopted children, no second group query.
    deadline = time.monotonic() + 8
    while True:
        # At the four-consumed-child cap, only query. ECHILD still proves
        # closure; an additional live or terminal child is HOLD, never reaped.
        capped = len(state.adopted) >= 4
        try:
            r = os.waitid(os.P_ALL, 0, os.WEXITED | os.WNOHANG | (os.WNOWAIT if capped else 0))
        except ChildProcessError as e:
            if e.errno == errno.ECHILD:
                state.lineage = "CLOSED"
                return
            state.lineage = "UNCONFIRMED"
            state.cause("lifecycle-lineage")
            return
        except OSError:
            state.lineage = "UNCONFIRMED"
            state.cause("lifecycle-lineage")
            return
        if capped:
            state.lineage = "UNCONFIRMED"
            state.cause("lifecycle-lineage")
            return
        if r is not None:
            if r.si_pid == state.own_pid or r.si_signo != int(signal.SIGCHLD):
                state.lineage = "UNCONFIRMED"
                state.cause("lifecycle-lineage")
                return
            if r.si_code == os.CLD_EXITED and 0 <= r.si_status <= 255:
                state.adopted.append(r.si_status)
            elif r.si_code in (os.CLD_KILLED, os.CLD_DUMPED) and 1 <= r.si_status <= 64:
                state.adopted.append(-r.si_status)
            else:
                state.lineage = "UNCONFIRMED"
                state.cause("lifecycle-lineage")
                return
            state.lineage = "ADOPTED"
        if time.monotonic() > deadline:
            state.lineage = "UNCONFIRMED"
            state.cause("lifecycle-lineage")
            return
        if r is None:
            time.sleep(0.02)


def signature_capture_once(selected, output):
    # Bounded physical pipe collection; interpretation/hash/publication only
    # after qualified direct, group, lineage, EOF and restored-scope join.
    for key, _ in selected.select(timeout=0.01):
        room = CAP + 1 - len(output[key.data])
        need(room > 0)
        chunk = os.read(key.fileobj.fileno(), min(65536, room))
        if not chunk:
            selected.unregister(key.fileobj)
        else:
            output[key.data].extend(chunk)


def signature_evaluate_control(state, mode, body, errors):
    if errors or not signature_life_capture(state, mode):
        return False
    if mode == "natural":
        return (
            signature_life_ordinary(state) and state.cleanup == "NOT_REQUESTED" and body == b"LIFECYCLE_CHILD natural\n"
        )
    if mode == "malformed":
        return (
            state.first == "NONE"
            and state.signal == "NONE"
            and state.reap_rc == 7
            and body == b"LIFECYCLE_CHILD malformed\n"
            and not signature_life_ordinary(state)
        )
    if mode == "terminal":
        return (
            signature_life_ordinary(state)
            and state.cleanup == "REFUSED_TERMINAL"
            and body == b"LIFECYCLE_CHILD terminal\n"
        )
    if mode == "timeout":
        return (
            state.first == "capture-timeout"
            and state.signal == "ONE_PRE_REAP_ORIGINAL"
            and state.signal_status == "SENT"
            and state.cleanup == "ATTEMPTED"
            and state.reap_rc == -9
            and state.live_samples >= 1
            and body == b"LIFECYCLE_CHILD waiting\n"
            and not signature_life_ordinary(state)
        )
    if mode == "adopt":
        return (
            state.first == "NONE"
            and state.signal == "NONE"
            and state.reap_rc == 0
            and state.adopted == [0]
            and body == b"LIFECYCLE_CHILD parent\nLIFECYCLE_CHILD descendant\n"
            and not signature_life_ordinary(state)
        )
    return False


def signature_observe(state, proc, pfd, image, mode, selected, output, deadline, allowed, seen, system, loaded):
    label = "package-signature" if mode == "supplier" else None
    samples = 0
    current = "lifecycle-terminal"
    try:
        while True:
            current = "lifecycle-terminal"
            rc = signature_pid_terminal(pfd, proc.pid)
            if rc is not None:
                if mode == "terminal":
                    signature_signal_original(state, pfd, proc.pid, image)
                    need(state.terminal_rc == rc and state.cleanup == "REFUSED_TERMINAL")
                else:
                    signature_terminal_mark(state, rc)
                break
            state.direct = "LIVE"
            current = "lifecycle-live"
            try:
                ident = signature_live_identity(proc.pid, image)
            except (OSError, ValueError):
                rc = signature_pid_terminal(pfd, proc.pid)
                if rc is None:
                    raise
                if mode == "terminal":
                    signature_signal_original(state, pfd, proc.pid, image)
                    need(state.terminal_rc == rc and state.cleanup == "REFUSED_TERMINAL")
                else:
                    signature_terminal_mark(state, rc)
                break
            if state.birth is None:
                state.birth = ident
            need(state.birth == ident and state.live_samples < 1000000)
            state.live_samples += 1
            current = "capture-timeout"
            need(time.monotonic() <= deadline)
            if mode == "supplier":
                current = "map-sample"
                signature_step(label, current)
                obs = read_maps(proc.pid, image, allowed, system, seen, label=label)
                if obs is not None:
                    b, found = obs
                    current = "map-birth"
                    signature_step(label, current)
                    need(b == str(state.birth[3]) and samples < 1000000)
                    loaded.update(found)
                    samples += 1
            current = "capture"
            signature_capture_once(selected, output)
            current = "stream-size"
            need(all(len(value) <= CAP for value in output.values()))
    except (OSError, ValueError, UnicodeError, OverflowError):
        if mode == "supplier" and current == "map-sample":
            current = signature_step_name
        state.cause(current)
        if current in ("lifecycle-terminal", "lifecycle-live"):
            state.direct = "UNKNOWN"
    except Exception:
        # Unclassified observer error never confers cleanup signal authority.
        state.cause("lifecycle-terminal")
        state.direct = "UNKNOWN"
    if state.first != "NONE" and state.direct == "LIVE":
        if signature_life_cleanup_allowed(state, True):
            try:
                signature_signal_original(state, pfd, proc.pid, image)
                if state.signal_status == "SENT" and state.terminal_rc is None:
                    limit = time.monotonic() + 12
                    while time.monotonic() <= limit:
                        rc = signature_pid_terminal(pfd, proc.pid)
                        if rc is not None:
                            signature_terminal_mark(state, rc)
                            break
                        time.sleep(0.02)
                    if state.terminal_rc is None:
                        state.direct = "UNKNOWN"
                        state.cause("lifecycle-terminal")
                elif state.terminal_rc is None:
                    state.direct = "UNKNOWN"
            except Exception:
                state.cause("lifecycle-signal")
                state.direct = "UNKNOWN"
        else:
            state.cleanup = "REFUSED_UNCONFIRMED"
            state.direct = "UNKNOWN"
    return samples


def signature_supervise(
    label, argv, cwd, env, receipts, deadline_seconds, *, image, host_snapshot, mode, allowed=None, required=()
):
    global SIGNATURE_LIFE_CURRENT, signature_metrics, signature_step_name
    state = SignatureLife()
    SIGNATURE_LIFE_CURRENT = state
    state.mode = mode
    # Fixed caller contract. No caller-supplied mode/command for the authored
    # controls; the sole supplier call uses the unchanged exact NuGet argv.
    need(
        (
            mode == "supplier"
            and label == "package-signature"
            and deadline_seconds == 120
            and type(allowed) is dict
            and len(required) == 2
        )
        or (
            mode in SIGNATURE_CONTROL_MODES
            and label == "signature-control-" + mode
            and deadline_seconds == (1 if mode == "timeout" else 12)
            and allowed is None
            and not required
        )
    )
    need(not any(row["label"] == label for row in receipts))
    argv = [str(x) for x in argv]
    regular_root(cwd)
    need(image.is_absolute() and image.resolve(strict=True) == image and argv[0] == str(image))
    if mode != "supplier":
        need(
            image == host_snapshot[0]
            and argv == [str(image), "-I", "-S", "-B", str(cwd / "child.py"), mode]
            and read_role(cwd / "child.py", 65536) == bytes_id(SIGNATURE_CONTROL_SOURCE)
        )
    else:
        need(
            len(argv) == 9
            and argv[1:3] == ["nuget", "verify"]
            and argv[4:6] == ["--all", "--configfile"]
            and argv[7:] == ["--verbosity", "normal"]
            and Path(argv[3]) in allowed
            and Path(argv[6]) in allowed
        )
    output = {"stdout": bytearray(), "stderr": bytearray()}
    selected = None
    proc = pfd = None
    scope = False
    seen, system, loaded = {}, {}, set()
    samples = 0
    current = "lifecycle-abi"
    try:
        need(signature_host_snapshot() == host_snapshot)
        libc, sig_default, get_subreaper = signature_abi(host_snapshot)
        current = "lifecycle-prior-child"
        need(signature_single_thread() and signature_no_prior_child())
        current = "lifecycle-subreaper"
        need(libc.prctl(36, 1, 0, 0, 0) == 0)
        scope = True
        sig_default()
        need(get_subreaper() == 1 and signature_single_thread() and signature_no_prior_child())
        current = "launch"
        selected = selectors.DefaultSelector()
        deadline = time.monotonic() + deadline_seconds
        proc = subprocess.Popen(
            argv,
            cwd=cwd,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            close_fds=True,
            start_new_session=True,
            preexec_fn=resource_limits,
        )
        state.own_pid = proc.pid
        current = "lifecycle-pidfd"
        pfd = os.pidfd_open(proc.pid, 0)
        current = "capture"
        selected.register(proc.stdout, selectors.EVENT_READ, "stdout")
        selected.register(proc.stderr, selectors.EVENT_READ, "stderr")
        os.set_blocking(proc.stdout.fileno(), False)
        os.set_blocking(proc.stderr.fileno(), False)
        samples = signature_observe(
            state, proc, pfd, image, mode, selected, output, deadline, allowed, seen, system, loaded
        )
    except Exception:
        state.cause(current)
        if proc is not None and state.direct != "EXIT_OBSERVED":
            state.direct = "UNKNOWN"
    finally:
        if proc is not None:
            # Even unknown observation permits one bounded natural original
            # wait; never reconstruct missing WNOWAIT proof from it.
            try:
                state.reap_rc = proc.wait(timeout=12)
            except Exception:
                state.direct = "UNKNOWN"
                state.cause("lifecycle-reap")
            if state.reap_rc is not None:
                if state.direct == "EXIT_OBSERVED" and state.terminal_rc == state.reap_rc:
                    state.direct = "REAPED"
                    try:
                        signature_group_query(state, proc.pid)
                    except Exception:
                        state.group = "ERROR"
                        state.cause("lifecycle-group")
                    if state.group == "EXISTS" and mode != "adopt":
                        state.cause("lifecycle-group-exists")
                else:
                    state.direct = "UNKNOWN"
                    state.cause("lifecycle-reap")
                if scope:
                    try:
                        signature_drain(state)
                    except Exception:
                        state.lineage = "UNCONFIRMED"
                        state.cause("lifecycle-lineage")
            else:
                state.lineage = "UNCONFIRMED"
        # No pipe read after unknown direct/group/lineage. A known qualified
        # closure permits the bounded final pipe EOF read, without signaling.
        if signature_life_closed(state, mode) and selected is not None:
            try:
                limit = time.monotonic() + 2
                while selected.get_map():
                    need(time.monotonic() <= limit)
                    signature_capture_once(selected, output)
                    need(all(len(value) <= CAP for value in output.values()))
                state.eof = True
            except Exception:
                state.cause("capture")
        try:
            if selected is not None:
                selected.close()
            if proc is not None:
                proc.stdout.close()
                proc.stderr.close()
            if pfd is not None:
                os.close(pfd)
        except Exception:
            state.cause("capture")
        # Scope is process-local; only known qualified closure can restore
        # it and admit another mode. Unknown is sticky/no successor.
        if scope and (signature_life_closed(state, mode) or proc is None):
            try:
                sig_default()
                need(get_subreaper() == 1 and signature_single_thread() and signature_no_prior_child())
                need(libc.prctl(36, 0, 0, 0, 0) == 0 and get_subreaper() == 0)
                sig_default()
                need(signature_single_thread() and signature_no_prior_child())
                state.restored = True
            except Exception:
                state.cause("lifecycle-restore")
    captured = signature_life_capture(state, mode)
    if captured:
        out, err = bytes(output["stdout"]), bytes(output["stderr"])
        need(len(out) <= CAP and len(err) <= CAP)
        try:
            need(signature_host_snapshot() == host_snapshot)
        except Exception:
            state.cause("lifecycle-custody")
            captured = False
    # No raw interpretation, content hash or raw persistence for unqualified
    # custody/retirement. Typed receipt is intentionally separate.
    state.captured = captured
    control_ok = mode == "supplier" or (captured and signature_evaluate_control(state, mode, out, err))
    if not control_ok:
        state.cause("lifecycle-control")
    retired = signature_life_closed(state, mode) and state.restored
    if mode == "supplier":
        rc = state.reap_rc
        if captured:
            signature_metrics = signature_counts(
                out, err, rc=rc, retired=retired, samples=samples, required_missing=len(set(required) - loaded)
            )
        else:
            signature_metrics = dict.fromkeys(SIGNATURE_METRIC_KEYS, -1)
            signature_metrics.update(
                rc=rc if type(rc) is int and -255 <= rc <= 255 else -999,
                retired=int(retired),
                samples=samples,
                required_missing=len(set(required) - loaded),
            )
        if state.first != "NONE":
            signature_step_name = state.first
        elif not captured:
            signature_step_name = "retirement"
        else:
            signature_step(label, "receipt")
    receipt = {
        "label": label,
        "argv": argv,
        "pid": state.own_pid,
        "rc": state.reap_rc,
        "reason": "natural" if state.first == "NONE" else "hold",
        "retired": retired,
        "stdout": bytes_id(out) if captured else "UNASSESSED",
        "stderr": bytes_id(err) if captured else "UNASSESSED",
        "live_samples": samples,
        "birth": state.birth,
        "observed_file_roles": seen,
        "lifecycle": state.summary(),
        "capture": "OBSERVED" if captured else "UNASSESSED",
    }
    receipts.append(receipt)
    need(RECEIPT_ROOT is not None)
    if captured:
        write_owned(RECEIPT_ROOT / (label + ".stdout"), out)
        write_owned(RECEIPT_ROOT / (label + ".stderr"), err)
    save_json(RECEIPT_ROOT / (label + ".command.json"), receipt)
    if mode != "supplier":
        need(control_ok)
        return out, err
    if captured and state.first == "NONE":
        signature_step(label, "command")
    need(captured and signature_life_ordinary(state) and state.cleanup == "NOT_REQUESTED")
    signature_step(label, "required-maps")
    need(samples > 0 and set(required) <= loaded)
    signature_step(label, "system-recheck")
    for key, identity in system.items():
        need(system_role(key)[1] == identity)
    signature_step(label, "return")
    return out, err


def signature_host_ready(root, receipts):
    global SIGNATURE_LIFE_CURRENT
    SIGNATURE_LIFE_CURRENT = SignatureLife()
    try:
        snapshot = signature_host_snapshot()
        python = snapshot[0]
    except Exception:
        SIGNATURE_LIFE_CURRENT.cause("lifecycle-abi")
        raise
    need(RECEIPT_ROOT is not None)
    # The actual child below is exactly the previously authored 1013-byte
    # control body, never supplier code or a managed delegate.
    need(
        bytes_id(SIGNATURE_CONTROL_SOURCE) == (1013, "fffdde85eaf52b14bef2c0baad2888385f7d0d5a1feddf92de0fc39a4aba6648")
    )
    control = root / "signature-authored-control"
    control.mkdir(mode=0o700)
    for name in ("home", "tmp"):
        (control / name).mkdir(mode=0o700)
    child = control / "child.py"
    write_owned(child, SIGNATURE_CONTROL_SOURCE)
    env = {"HOME": str(control / "home"), "TMPDIR": str(control / "tmp"), "PATH": "", "LANG": "C", "LC_ALL": "C"}
    for mode in SIGNATURE_CONTROL_MODES:
        need(read_role(child, 65536) == bytes_id(SIGNATURE_CONTROL_SOURCE))
        signature_supervise(
            "signature-control-" + mode,
            [python, "-I", "-S", "-B", child, mode],
            control,
            env,
            receipts,
            1 if mode == "timeout" else 12,
            image=python,
            host_snapshot=snapshot,
            mode=mode,
        )
        try:
            need(
                read_role(child, 65536) == bytes_id(SIGNATURE_CONTROL_SOURCE)
                and not list((control / "home").iterdir())
                and not list((control / "tmp").iterdir())
            )
        except Exception:
            SIGNATURE_LIFE_CURRENT.cause("lifecycle-custody")
            raise
    try:
        need(signature_host_snapshot() == snapshot)
    except Exception:
        SIGNATURE_LIFE_CURRENT.cause("lifecycle-custody")
        raise
    save_json(
        RECEIPT_ROOT / "signature-host-ready.json",
        {
            "python": snapshot[1],
            "system_roles": snapshot[2],
            "authored_modes": list(SIGNATURE_CONTROL_MODES),
            "supplier": False,
            "scanner": False,
        },
    )
    print("DEVSKIM_SIGNATURE_HOST_READY_R1 state=OBSERVED_AUTHORED modes=5 supplier=NO scanner=NO", flush=True)
    return snapshot


def run(label, argv, cwd, env, receipts, deadline_seconds, *, image=None, allowed=None, required=(), native_input=None):
    global signature_metrics
    # Package signature has exactly one dedicated, same-job-qualified supervisor.
    need(label != "package-signature")
    signature_step(label, "run-enter")
    need(re.fullmatch(r"[a-z0-9-]+", label) and not any(r["label"] == label for r in receipts))
    argv = [str(x) for x in argv]
    if native_input is not None:
        need(
            label.startswith("native-object-")
            and len(argv) == 6
            and argv[1:3] == ["hash-object", "-t"]
            and argv[3] in ("blob", "commit")
            and argv[4:] == ["--stdin", "--no-filters"]
            and native_input.tell() == 0
        )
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
            stdin=subprocess.DEVNULL if native_input is None else native_input,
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
        "stdout": bytes_id(out) if retired else "UNASSESSED",
        "stderr": bytes_id(err) if retired else "UNASSESSED",
        "live_samples": samples,
        "birth": birth,
        "observed_file_roles": seen,
    }
    receipts.append(receipt)
    need(RECEIPT_ROOT is not None)
    if retired:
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


class NativeGit:
    """Exact read-only native object identity in an admitted SHA1 repository.

    The caller separately authenticates the Git executable and source bytes.
    No object write, repository mutation, remote, filter, or native hash claim
    beyond the actual object format is made here.
    """

    def __init__(self, git, repo, env, receipts, temporary, git_pin, *, max_body=8 * MIB, max_calls=2048):
        self.git = git
        self.repo = regular_root(repo)
        self.temporary = regular_root(temporary)
        self.env = dict(env)
        self.receipts = receipts
        self.git_pin = git_pin
        self.max_body = max_body
        self.max_calls = max_calls
        self.calls = 0
        self.held = False
        need(type(max_body) is int and 0 < max_body <= 128 * MIB and type(max_calls) is int and 0 < max_calls <= 50000)
        need(
            git == git.resolve(strict=True)
            and git.is_relative_to(Path("/usr/bin"))
            and not os.access(git, os.W_OK)
            and not git.stat().st_mode & 0o022
            and os.access(git, os.X_OK)
            and self.temporary.stat().st_uid == os.getuid()
            and stat.S_IMODE(self.temporary.stat().st_mode) == 0o700
            and self.env
            == {
                "HOME": str(self.temporary.parent / "home"),
                "TMPDIR": str(self.temporary),
                "PATH": "/usr/bin:/bin",
                "LC_ALL": "C",
                "LANG": "C",
                "GIT_CONFIG_NOSYSTEM": "1",
                "GIT_CONFIG_GLOBAL": "/dev/null",
                "GIT_NO_REPLACE_OBJECTS": "1",
                "GIT_OPTIONAL_LOCKS": "0",
                "GIT_NO_LAZY_FETCH": "1",
                "GIT_TERMINAL_PROMPT": "0",
            }
        )
        self.check_format()

    def check_tool(self):
        if self.held:
            need(False)
        try:
            need(
                read_role(self.git, 128 * MIB) == self.git_pin
                and not os.access(self.git, os.W_OK)
                and not self.git.stat().st_mode & 0o022
            )
        except Exception:
            self.held = True
            raise

    def check_format(self):
        self.check_tool()
        need(
            git_read(
                self.git,
                self.repo,
                self.env,
                ["rev-parse", "--show-object-format=storage"],
                "native-format-" + str(len(self.receipts)),
                self.receipts,
            )
            == b"sha1\n"
        )
        self.check_tool()

    def __call__(self, kind, body):
        self.check_tool()
        need(
            type(kind) is str
            and kind in ("blob", "commit")
            and type(body) is bytes
            and len(body) <= self.max_body
            and self.calls < self.max_calls
        )
        self.calls += 1
        label = "native-object-" + str(len(self.receipts))
        with tempfile.TemporaryFile(mode="w+b", dir=self.temporary) as stream:
            st = os.fstat(stream.fileno())
            need(stat.S_ISREG(st.st_mode) and st.st_uid == os.getuid() and stat.S_IMODE(st.st_mode) == 0o600)
            need(stream.write(body) == len(body))
            stream.flush()
            stream.seek(0)

            def input_receipt(state, native):
                stream.seek(0)
                current = os.fstat(stream.fileno())
                if not (
                    (current.st_dev, current.st_ino, current.st_size) == (st.st_dev, st.st_ino, len(body))
                    and stream.read(len(body) + 1) == body
                ):
                    self.held = True
                    need(False)
                need(RECEIPT_ROOT is not None)
                try:
                    save_json(
                        RECEIPT_ROOT / (label + ".input.json"),
                        {
                            "label": label,
                            "type": kind,
                            "input": bytes_id(body),
                            "state": state,
                            "native_identity": native,
                        },
                    )
                except Exception:
                    self.held = True
                    raise

            try:
                output, error = run(
                    label,
                    [self.git, "hash-object", "-t", kind, "--stdin", "--no-filters"],
                    self.repo,
                    self.env,
                    self.receipts,
                    30,
                    native_input=stream,
                )
            except Exception:
                # A naturally retired Git syntax refusal is a real directed
                # negative. An unconfirmed run is sticky HOLD, no successor.
                last = self.receipts[-1] if self.receipts else {}
                if not (
                    last.get("label") == label
                    and last.get("reason") == "natural"
                    and last.get("retired") is True
                    and type(last.get("rc")) is int
                    and last["rc"] != 0
                    and kind == "commit"
                    and last.get("stdout") == bytes_id(b"")
                    and type(last.get("stderr")) is tuple
                    and last["stderr"][0] > 0
                ):
                    self.held = True
                else:
                    input_receipt("NATIVE_COMMAND_REFUSED", None)
                    self.check_tool()
                raise
            if error or re.fullmatch(rb"[0-9a-f]{40}\n", output) is None:
                self.held = True
                need(False)
            native = output[:-1].decode("ascii")
            input_receipt("OBSERVED_NATIVE_IDENTITY", native)
        self.check_tool()
        return native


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


def fixture_snapshot(root, expected, git, env, receipts, label, native):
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
        and g("rev-parse", "--show-object-format=storage") == b"sha1\n"
        and g("symbolic-ref", "--short", "HEAD") == b"calibration\n"
        and not g("remote")
        and not g("status", "--porcelain=v1", "--untracked-files=all")
    )
    listed = g("ls-files", "-z")
    need(listed == b"".join(name.encode("ascii") + b"\0" for name in sorted(expected)))
    commit = g("cat-file", "commit", sha)
    need(commit_id(commit, native) == sha)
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
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
    }
    mark("git-source")
    # Read exact canonical Git objects, not a possibly CRLF-converted checkout.
    # No real repository scan or generic traversal. Only these source roles.
    need(
        git_read(git, workspace, clean_env, ["rev-parse", "HEAD"], "source-head", receipts)
        == (head + "\n").encode("ascii")
    )
    native = NativeGit(git, workspace, clean_env, receipts, root / "tmp", git_pin)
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
        push_selection(current_commit, previous_commit, changed, head, push_before, native)
    for name, (size, digest, native_id) in PINS.items():
        body = git_read(
            git, workspace, clean_env, ["cat-file", "blob", head + ":" + name], "source-" + str(len(receipts)), receipts
        )
        need(bytes_id(body) == (size, digest) and blob_id(body, native) == native_id)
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
    actors_test.TEST_NATIVE = native
    before_tests = inventory(verified, 32, 4 * MIB)
    actor_suite = unittest.defaultTestLoader.loadTestsFromModule(actors_test)
    need(actor_suite.countTestCases() == 24)
    actor_stream = io.StringIO()
    actor_result = unittest.TextTestRunner(stream=actor_stream, verbosity=2).run(actor_suite)
    write_owned(root / "receipts" / "actor-tests.txt", actor_stream.getvalue().encode("utf-8"))
    need(
        actor_result.testsRun == 24
        and actor_result.wasSuccessful()
        and not actor_result.skipped
        and inventory(verified, 32, 4 * MIB) == before_tests
        and not any((root / "tmp").iterdir())
    )
    mark("signature-host-ready")
    signature_host = signature_host_ready(root, receipts)
    import devskim_known_calibration as known
    import devskim_package_metadata as package

    mark("package-download")
    feed = root / "feed"
    nupkg = feed / NUPKG_NAME
    nupkg_id = download(NUPKG_URL, nupkg, NUPKG_BYTES, NUPKG_SHA, "sha256", NUPKG_BYTES)
    mark("package-inert")
    _, package_data = read_role(nupkg, NUPKG_BYTES, True)
    _, profile = read_role(verified / "package_profile.json", 27426, True)
    projection = package.inspect_package(package_data, profile, native)
    need(projection.driver == known.DRIVER and projection.frameworks == 3 and projection.embedded_roles == 55)
    members = package.package_members(package_data)
    library = package.read_assembly(members.selected["tools/net10.0/any/Microsoft.DevSkim.dll"])
    language = library.resources[LANGUAGE_ROLE]
    need(bytes_id(language) == LANGUAGE_RENDERED and b"\r" not in language.replace(b"\r\n", b""))
    canonical_language = language.replace(b"\r\n", b"\n")
    need(
        bytes_id(canonical_language) == LANGUAGE_SOURCE
        and blob_id(canonical_language, native) == "15940a794828d8af3d0993f66e0bdd7aebfbe847"
    )
    write_owned(verified / "languages.json", canonical_language)
    archive_roles, nuspec = package_archive_roles(package_data)
    verification_inventory = inventory(verified, 32, 4 * MIB)
    need(len(verification_inventory) == len(PINS) + 2)
    mark("synthetic-tests")
    import test_devskim_known_calibration as known_test

    known_test.TEST_NATIVE = native
    suite = unittest.defaultTestLoader.loadTestsFromModule(known_test)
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
    signature_out, signature_err = signature_supervise(
        "package-signature",
        [dotnet, "nuget", "verify", nupkg, "--all", "--configfile", nuget_config, "--verbosity", "normal"],
        root / "cwd",
        env,
        receipts,
        120,
        image=dotnet,
        host_snapshot=signature_host,
        mode="supplier",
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
        revision, before = fixture_snapshot(armroot, expected, git, genv, receipts, arm + "-before", native)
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
        revision_after, after = fixture_snapshot(armroot, expected, git, genv, receipts, arm + "-after", native)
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
                native_git=native,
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
        need(bytes_id(body) == pin[:2] and blob_id(body, native) == pin[2])
    native.check_format()
    need(
        git_read(git, workspace, clean_env, ["rev-parse", "HEAD"], "final-source-head", receipts)
        == (head + "\n").encode("ascii")
    )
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
        "DEVSKIM_KNOWN_R1 state=COMPLETE fixtures=3 native_git_actor_tests=13 "
        "lifecycle_actor_tests=7 known_report_tests=5 "
        "sdk=10.0.405 runtime=10.0.16 tool=1.0.100 selected_roles=97 all_package_tool_roles=295 "
        "partition_authorized=false repository_coverage=UNASSESSED",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception:
        if phase in ("signature-host-ready", "package-signature") and SIGNATURE_LIFE_CURRENT is not None:
            print(signature_lifecycle_marker(), flush=True)
        if phase == "package-signature":
            print(signature_hold_marker(), flush=True)
        print("DEVSKIM_KNOWN_R1 state=HOLD phase=" + phase + " repository_coverage=UNASSESSED", flush=True)
        raise SystemExit(78) from None
