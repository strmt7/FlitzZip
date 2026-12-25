"""Qualification-only reproducible Semgrep packaging revision.

The resolution-only mode remains inert. A distinct exact previously resolved
Linux lock may be installed in a fresh private venv for closure qualification.
No candidate supplier import, native execution, scanner run or production activation.
Live target qualification is Linux-only. Windows wheel metadata remains inert;
ordinary Windows marker evaluation is held pending stock runtime scope.
Original publisher wheel and license remain exact; only the declared packaging
metadata changes and normalized executable-class payload conservation are admitted.
"""

from __future__ import annotations

import argparse
import ast
import base64
import configparser
import csv
import errno
import hashlib
import io
import ipaddress
import json
import os
import re
import shlex
import ssl
import stat
import subprocess
import sys
import textwrap
import threading
import time
import urllib.parse
import urllib.request
import zipfile
from email.parser import BytesParser
from pathlib import Path, PurePosixPath
from typing import BinaryIO
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / ".github/requirements/semgrep-security3-qualification.json"
MANIFEST_PIN = (61147, "0d48859af4769b793ff4224e262d4d6145c8b9d68b148767e49ea42d55ea7b19")
OLD = "semgrep-1.190.0"
NEW = "semgrep-1.190.0+flitzzip.security3"
MIB = 1024 * 1024
CAP = 512 * MIB
LICENSE_SHA = "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331"
PYTHON_MIN = ">=3.11.5"
WCMATCH = "13.0.2"
BRACEX = "3.4"
STOCK_PYTHON = Path("/opt/hostedtoolcache/Python/3.14.11/x64")
STOCK_LD = str(STOCK_PYTHON / "lib")
PRIOR_TARGET_HEAD = "1c8599e855deaaacc6621036bd76b52d32f65437"
PRIOR_TARGET_RECEIPT = "cd10e7cc8333d48f77fe369865e8c69a6bf8328a7970205bd5ee37cefa6dcf71"
PRIOR_CANDIDATES = "d341ae9de5707749920c65a9a3c144495ca7624738b6c313def67be5b45b89cb"
PRIOR_DERIVATION = "6cf65a8f070a42c9232944fa212056ad66d847aa882d5103edfb649bb4f96217"
PRIOR_GRAPH = "a03177eac6f93e5d1b500fd92a9c2226f5f2ab6e289376bd0ddb1a2e13aae672"
PRIOR_LOCK = "0d4565098c89a08f27bdc8b4429d204c3a25fa3ab4d31e759cb1eb7e5c66614f"
CTYPES_PIN = (22189, "349448c149c46962d6004808a214b4677267563204ec32cb6ef933effe0ee923")
PIP_INSTALL_SOURCES = {
    "pip/_internal/operations/install/wheel.py": (
        34992,
        "a64913f416b2e08d562e72eb7096c2d6379962c4977170e8eac70d566a8dd8c7",
    ),
    "pip/_vendor/distlib/scripts.py": (19132, "8e9969d21df0eac15085856b40b91d11ef1387dd308c3d9176608a9d37813d82"),
    "pip/_internal/commands/install.py": (40493, "9ce3f1e68c56cd06bed258f35359b62eb3bfdca9fb245f6fe3cacf30b81a6d5c"),
    "pip/_vendor/rich/_windows_renderer.py": (2783, "b7be192f7c6e0c23f79e64e9f691f52f92e223671a909b9045095e1c225eae59"),
    "pip/_vendor/rich/_win32_console.py": (22755, "05268344833004b2139ff9b499344b3ea304e6afaab8675232e60ca587982707"),
}
SCRIPTS = {
    "cffi-gen-src": ("cffi", "cffi._cffi_gen_src", "run", ""),
    "normalizer": ("charset-normalizer", "charset_normalizer.cli", "cli_detect", ""),
    "glom": ("glom", "glom.cli", "console_main", ""),
    "httpx": ("httpx", "httpx", "main", ""),
    "idna": ("idna", "idna.cli", "main", ""),
    "jsonschema": ("jsonschema", "jsonschema.cli", "main", ""),
    "markdown-it": ("markdown-it-py", "markdown_it.cli.parse", "main", ""),
    "mcp": ("mcp", "mcp.cli", "app", " [cli]"),
    "opentelemetry-bootstrap": ("opentelemetry-instrumentation", "opentelemetry.instrumentation.bootstrap", "run", ""),
    "opentelemetry-instrument": (
        "opentelemetry-instrumentation",
        "opentelemetry.instrumentation.auto_instrumentation",
        "run",
        "",
    ),
    "pwiz": ("peewee", "pwiz", "main", ""),
    "pygmentize": ("pygments", "pygments.cmdline", "main", ""),
    "dotenv": ("python-dotenv", "dotenv.__main__", "cli", ""),
    "pysemgrep": ("semgrep", "semgrep.console_scripts.pysemgrep", "main", ""),
    "semgrep": ("semgrep", "semgrep.console_scripts.entrypoint", "main", ""),
    "uvicorn": ("uvicorn", "uvicorn.main", "main", ""),
}
OTEL_NESTED = "opentelemetry/instrumentation/auto_instrumentation/sitecustomize.py"


def require(ok, label):
    """Raise a typed invariant refusal; never allow a partially qualified wheel."""
    if not ok:
        raise ValueError(label)


def digest(payload):
    """Exact complete bytes to SHA-256."""
    return hashlib.sha256(payload).hexdigest()


def stamp(row):
    """Same-handle stable file identity, including link and reparse facts."""
    return (
        row.st_dev,
        row.st_ino,
        row.st_mode,
        row.st_nlink,
        row.st_size,
        row.st_mtime_ns,
        row.st_ctime_ns,
        getattr(row, "st_file_attributes", 0),
    )


def read_fixed(path, extent, expected):
    """Admit one exact ordinary local role, not an alias or changing file."""
    path = Path(path)
    require(
        type(extent) is int
        and 0 <= extent <= CAP
        and path.is_absolute()
        and path.resolve(strict=True) == path
        and not path.is_symlink(),
        "canonical input role",
    )
    pre = path.lstat()
    require(
        stat.S_ISREG(pre.st_mode)
        and pre.st_nlink == 1
        and pre.st_size == extent
        and not getattr(pre, "st_file_attributes", 0) & getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0),
        "regular input role",
    )
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    with os.fdopen(os.open(path, flags), "rb") as stream:
        opened = os.fstat(stream.fileno())
        require(stamp(opened) == stamp(pre), "input handle")
        payload = stream.read(extent + 1)
        after = os.fstat(stream.fileno())
    require(
        stamp(pre) == stamp(after) == stamp(path.lstat()) and len(payload) == extent and digest(payload) == expected,
        "input extent/digest/stability",
    )
    return payload


def unique(pairs):
    """Reject duplicate JSON object keys."""
    result = {}
    for key, value in pairs:
        require(key not in result, "duplicate JSON key")
        result[key] = value
    return result


def recipe():
    """Read exactly the separately reviewed qualification manifest."""
    body = read_fixed(MANIFEST, *MANIFEST_PIN)
    data = json.loads(body.decode("utf-8", "strict"), object_pairs_hook=unique)
    require(
        data["schema"] == 3
        and data["version"] == NEW.removeprefix("semgrep-")
        and data["upstream_version"] == OLD.removeprefix("semgrep-")
        and data["requires_python"] == PYTHON_MIN
        and data["wcmatch_after"] == WCMATCH
        and data["bracex_lock"] == BRACEX
        and set(data["wheels"]) == {"linux", "windows"},
        "qualification recipe",
    )
    return data


def license_bytes(data):
    """Exact verbatim tagged upstream notice; not a new rights grant."""
    role = data["license"]
    body = read_fixed(ROOT / role["path"], role["bytes"], role["sha256"])
    require(digest(body) == LICENSE_SHA, "upstream notice")
    return body


class NoRedirect(urllib.request.HTTPRedirectHandler):
    """Refuse any alternate publisher transport destination."""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise ValueError("fixed publisher download cannot redirect")


def need(ok):
    """Fixed ordinary route source invariant."""
    require(ok, "ordinary HTTPS dispatch admission")


def validated_proxy_routes(inherited):
    # Retain the entire ordinary getproxies() map without rewriting any key
    # or value. Only http/https can be active on this fixed HTTPS origin/CDN.
    # "default"/"unknown" open chains can run regardless of URL protocol;
    # "proxy" would overwrite ProxyHandler.proxy_open during construction.
    need(type(inherited) is dict and len(inherited) <= 128)
    for key, value in inherited.items():
        need(
            type(key) is str
            and re.fullmatch(r"[a-z0-9][a-z0-9_.+-]{0,63}", key)
            and key not in ("default", "unknown", "proxy")
        )
        need(
            type(value) is str
            and 0 < len(value) <= 8192
            and value.isascii()
            and all(0x20 <= ord(c) <= 0x7E for c in value)
        )
        if key != "no":
            # Unused scheme values (including SOCKS/all) stay opaque. No
            # credential-bearing, encoded or control authority is admitted.
            need(not any(c in value for c in ("%", "\\", "@")))
    need(sum(len(k) + len(v) for k, v in inherited.items()) <= MIB)
    admitted = dict(inherited)
    for key in ("http", "https"):
        if key not in inherited:
            continue
        value = inherited[key]
        need(
            type(value) is str
            and 0 < len(value) <= 512
            and value.isascii()
            and all(0x21 <= ord(c) <= 0x7E for c in value)
            and not any(c in value for c in ("%", "\\", "@", "?", "#"))
        )
        u = urllib.parse.urlsplit(value)
        need(
            u.scheme in ("http", "https")
            and value.startswith(u.scheme + "://")
            and u.username is None
            and u.password is None
            and not u.query
            and not u.fragment
            and u.path in ("", "/")
        )
        host = u.hostname
        need(type(host) is str and 0 < len(host) <= 253 and host == host.lower())
        if re.fullmatch(r"[0-9.]+", host):
            need(str(ipaddress.IPv4Address(host)) == host)
        else:
            labels = host.split(".")
            need(
                all(re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?", x) for x in labels)
                and any("a" <= c <= "z" for c in labels[-1])
                and not re.fullmatch(r"0x[0-9a-f]+", host)
            )
        port = u.port
        need(port is None or 1 <= port <= 65535)
        need(u.netloc == host + (":" + str(port) if port is not None else ""))
    if "no" in inherited:
        value = inherited["no"]
        need(
            type(value) is str and len(value) <= 8192 and value.isascii() and all(0x20 <= ord(c) <= 0x7E for c in value)
        )
        # urllib retains its ordinary environment no_proxy handling, not a
        # new bypass rule. This value and proxy authority never leave memory.
    need(admitted == inherited)
    return admitted


def verify_proxy_dispatch(opener, proxy, terminal, original):
    # The exact standard OpenerDirector first tries default_open, then the
    # active protocol, then unknown_open. ProxyHandler dynamically registers
    # handlers from keys: verify the actual assembled chains, not an estimate.
    need(
        type(opener) is urllib.request.OpenerDirector
        and type(proxy) is urllib.request.ProxyHandler
        and proxy.proxies == original
        and getattr(proxy.proxy_open, "__func__", None) is urllib.request.ProxyHandler.proxy_open
    )
    for key in ("default", "unknown"):
        need(proxy not in opener.handle_open.get(key, ()))
    for mapping in (opener.process_request, opener.process_response):
        need(all(proxy not in chain for chain in mapping.values()))
    need(all(proxy not in chain for mapping in opener.handle_error.values() for chain in mapping.values()))
    need(list(opener.handle_open.get("https", ())) == ([proxy] if "https" in original else []) + [terminal])
    need(opener.handle_open.get("http", ()).count(proxy) == int("http" in original))


def admit_proxy_snapshot():
    """Retain the entire actual ordinary map, never log it."""
    return validated_proxy_routes(urllib.request.getproxies())


def qualified_source_download(pin):
    """Fixed exact official publisher data, same ordinary TLS route; no fallback or retry."""
    url = urlsplit(pin["url"])
    require(
        url.scheme == "https"
        and url.netloc == "files.pythonhosted.org"
        and not url.query
        and not url.fragment
        and PurePosixPath(url.path).name == pin["filename"]
        and type(pin["bytes"]) is int
        and 0 < pin["bytes"] <= CAP
        and re.fullmatch(r"[a-f0-9]{64}", pin["sha256"]) is not None,
        "fixed source publisher URL",
    )
    proxies = admit_proxy_snapshot()
    context = ssl.create_default_context()
    require(context.check_hostname and context.verify_mode == ssl.CERT_REQUIRED, "ordinary HTTPS trust")
    proxy = urllib.request.ProxyHandler(proxies)
    terminal = urllib.request.HTTPSHandler(context=context)
    opener = urllib.request.build_opener(proxy, NoRedirect(), terminal)
    verify_proxy_dispatch(opener, proxy, terminal, proxies)
    deadline = time.monotonic() + 180
    contents = bytearray()
    request = urllib.request.Request(pin["url"], headers={"Accept-Encoding": "identity"})
    with opener.open(request, timeout=30) as response:
        require(
            response.status == 200
            and response.geturl() == pin["url"]
            and response.headers.get_all("Content-Length") == [str(pin["bytes"])]
            and response.headers.get("Content-Encoding", "identity") == "identity",
            "publisher status, extent and encoding",
        )
        while block := response.read(1024 * 1024):
            contents.extend(block)
            require(len(contents) <= pin["bytes"] and time.monotonic() <= deadline, "publisher bounds")
    verify_proxy_dispatch(opener, proxy, terminal, proxies)
    require(time.monotonic() <= deadline and admit_proxy_snapshot() == proxies, "publisher lifetime and route")
    body = bytes(contents)
    require(len(body) == pin["bytes"] and digest(body) == pin["sha256"], "publisher identity")
    return body


def inventory(archive):
    infos = archive.infolist()
    require(0 < len(infos) <= 4096 and sum(row.file_size for row in infos) <= CAP, "wheel bounds")
    result, fold = {}, set()
    for row in infos:
        name = row.filename
        q = PurePosixPath(name)
        mode = row.external_attr >> 16
        require(
            bool(name)
            and len(name) <= 2048
            and name == row.orig_filename
            and not q.is_absolute()
            and ".." not in q.parts
            and name == q.as_posix()
            and not any(c in name for c in ("\\", ":", "\0"))
            and not any(p != p.rstrip(" .") for p in q.parts)
            and name.casefold() not in fold
            and not row.is_dir()
            and (not mode or stat.S_IFMT(mode) in (0, stat.S_IFREG))
            and row.flag_bits == 0
            and row.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)
            and re.fullmatch(r"[A-Za-z0-9._+/-]+", name) is not None
            and all(re.fullmatch(r"(?i)(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])", p.split(".")[0]) is None for p in q.parts),
            "member identity",
        )
        fold.add(name.casefold())
        result[name] = (row, 0o100755 if mode & 0o111 else 0o100644)
    require(
        not any(
            "/".join(name.split("/")[:n]).casefold() in fold for name in result for n in range(1, len(name.split("/")))
        ),
        "file prefix collision",
    )
    return result


def whole_record(archive, files, record):
    require(record in files and files[record][0].file_size <= 2_000_000, "record role")
    rows = list(csv.reader(io.StringIO(archive.read(record).decode("utf-8")), strict=True))
    require(len(rows) == len(files) and all(len(row) == 3 for row in rows), "record shape")
    expected = {name: (h, n) for name, h, n in rows}
    require(expected.keys() == files.keys() and len(expected) == len(rows), "record coverage")
    result = {}
    for name, (info, mode) in files.items():
        h = hashlib.sha256()
        n = 0
        with archive.open(info) as member:
            while True:
                block = member.read(1024 * 1024)
                if not block:
                    break
                n += len(block)
                require(n <= info.file_size, "member bound")
                h.update(block)
        require(n == info.file_size, "member extent")
        actual = (
            ("", "")
            if name == record
            else ("sha256=" + base64.urlsafe_b64encode(h.digest()).rstrip(b"=").decode("ascii"), str(n))
        )
        require(expected[name] == actual, "record integrity")
        result[name] = (n, h.hexdigest(), mode)
    return result


def replace_line(payload, old, new, newline):
    old = old.encode("ascii") + newline
    new = new.encode("ascii") + newline if new else b""
    require(payload.count(old) == 1, "metadata literal count")
    return payload.replace(old, new, 1)


def label(name):
    for suffix in (".dist-info/", ".data/"):
        prefix = OLD + suffix
        if name.startswith(prefix):
            return NEW + suffix + name[len(prefix) :]
    return name


def info(name, mode, extent):
    row = zipfile.ZipInfo(name, (2020, 1, 1, 0, 0, 0))
    row.create_system = 3
    row.external_attr = mode << 16
    row.file_size = extent
    return row


def derive(original: bytes, license_body: bytes, target: str, data: dict, output: BinaryIO):
    """Derive one exact candidate in a fresh seekable output without executing it."""
    require(target in {"linux", "windows"}, "wheel target")
    pin = data["wheels"][target]
    require(
        len(original) == pin["bytes"]
        and digest(original) == pin["sha256"]
        and digest(license_body) == LICENSE_SHA
        and len(license_body) == data["license"]["bytes"],
        "original wheel and notice identities",
    )
    require(output.seek(0, os.SEEK_END) == 0, "fresh output stream")
    output.seek(0)
    old_info, new_info = OLD + ".dist-info/", NEW + ".dist-info/"
    old_record, new_record = old_info + "RECORD", new_info + "RECORD"
    with zipfile.ZipFile(io.BytesIO(original)) as archive:
        files = inventory(archive)
        incoming = whole_record(archive, files, old_record)
        count, expanded, record_extent = pin["source_count"], pin["expanded_bytes"], pin["source_record_bytes"]
        engine, engine_extent, engine_sha, engine_mode = (
            pin["engine"][k] for k in ("name", "bytes", "sha256", "normalized_mode")
        )
        source_roles = {name: tuple(value) for name, value in data["source_roles"].items()}
        body_prefix = OLD + ".data/purelib/semgrep/"
        require(
            len(incoming) == count
            and sum(v[0] for v in incoming.values()) == expanded
            and incoming[old_record][0] == record_extent,
            "retained original whole body census",
        )
        require(
            all(incoming[body_prefix + name] == value for name, value in source_roles.items())
            and incoming[body_prefix + "bin/" + engine] == (engine_extent, engine_sha, engine_mode),
            "exact current publisher source and native engine roles",
        )
        require(
            files[old_info + "METADATA"][0].file_size <= 2_000_000 and files[old_info + "WHEEL"][0].file_size <= 65536,
            "metadata bounds",
        )
        metadata = archive.read(old_info + "METADATA")
        require(digest(metadata) == pin["metadata_sha256"], "publisher metadata")
        m = BytesParser().parsebytes(metadata)
        require(
            m.get_all("Name") == ["semgrep"]
            and m.get_all("Version") == ["1.190.0"]
            and m.get_all("License-Expression") == ["LGPL-2.1-or-later"]
            and m.get_all("Requires-Python") == [">=3.10"],
            "metadata identity",
        )
        require(m.get_all("License-File") == (["LICENSE"] if target == "windows" else None), "publisher license role")
        newline = b"\r\n" if b"\r\n" in metadata else b"\n"
        for before, after in (
            ("Version: 1.190.0", "Version: 1.190.0+flitzzip.security3"),
            ("Requires-Python: >=3.10", "Requires-Python: " + PYTHON_MIN),
            ("Requires-Dist: mcp==1.29.0", "Requires-Dist: mcp==1.30.0"),
            ("Requires-Dist: wcmatch~=8.3", "Requires-Dist: wcmatch==" + WCMATCH),
            ("Classifier: Programming Language :: Python :: 3.10", ""),
        ):
            metadata = replace_line(metadata, before, after, newline)
        lic = old_info + "licenses/LICENSE"
        if target == "linux":
            require(lic not in files, "unexpected linux license")
            metadata = replace_line(
                metadata,
                "License-Expression: LGPL-2.1-or-later",
                "License-Expression: LGPL-2.1-or-later" + newline.decode("ascii") + "License-File: LICENSE",
                newline,
            )
        else:
            require(
                lic in files and files[lic][0].file_size == len(license_body) and archive.read(lic) == license_body,
                "windows license identity",
            )
        m2 = BytesParser().parsebytes(metadata)
        expected_deps = [
            {"mcp==1.29.0": "mcp==1.30.0", "wcmatch~=8.3": "wcmatch==" + WCMATCH}.get(s, s)
            for s in m.get_all("Requires-Dist")
        ]
        original_classifiers = m.get_all("Classifier")
        require(original_classifiers.count("Programming Language :: Python :: 3.10") == 1, "original classifier role")
        expected_classifiers = [s for s in original_classifiers if s != "Programming Language :: Python :: 3.10"]
        require(
            m2.get_all("Requires-Dist") == expected_deps
            and m2.get_all("Requires-Python") == [PYTHON_MIN]
            and m2.get_all("Version") == ["1.190.0+flitzzip.security3"]
            and m2.get_all("Classifier") == expected_classifiers
            and m2.get_all("License-Expression") == ["LGPL-2.1-or-later"]
            and m2.get_all("Name") == ["semgrep"]
            and m2.get_all("License-File") == ["LICENSE"],
            "metadata exact dependency and interpreter eligibility change",
        )
        wheel = archive.read(old_info + "WHEEL")
        wheel_new = wheel
        wheel_nl = b"\r\n" if b"\r\n" in wheel else b"\n"
        platform = "win_amd64" if target == "windows" else "manylinux_2_34_x86_64"
        for tag in ("cp310", "py310"):
            wheel_new = replace_line(wheel_new, f"Tag: {tag}-none-{platform}", "", wheel_nl)
        require(
            BytesParser().parsebytes(wheel_new).get_all("Tag")
            == [f"{a}{p}-none-{platform}" for a in ("cp", "py") for p in (311, 312, 313, 314, 315)],
            "wheel tags",
        )
        replacements = {
            new_info + "METADATA": (metadata, incoming[old_info + "METADATA"][2]),
            new_info + "WHEEL": (wheel_new, incoming[old_info + "WHEEL"][2]),
        }
        if target == "linux":
            replacements[new_info + "licenses/LICENSE"] = (license_body, 0o100644)
        mapping = {label(n): n for n in files if n != old_record}
        require(len(mapping) == len(files) - 1 and new_record not in mapping, "renamed member uniqueness")
        require(
            all(name in mapping or name == new_info + "licenses/LICENSE" for name in replacements),
            "changed metadata roles",
        )
        names = sorted(mapping.keys() | replacements.keys())
        record = io.StringIO()
        writer = csv.writer(record, lineterminator="\n")
        expected_output = {}
        with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_STORED) as destination_archive:
            for name in names:
                if name in replacements:
                    body, mode = replacements[name]
                    n = len(body)
                    h = hashlib.sha256(body)
                    destination_archive.writestr(info(name, mode, n), body)
                else:
                    n, hh, mode = incoming[mapping[name]]
                    h = hashlib.sha256()
                    seen = 0
                    with (
                        archive.open(files[mapping[name]][0]) as src,
                        destination_archive.open(info(name, mode, n), "w") as dst,
                    ):
                        while True:
                            chunk = src.read(1024 * 1024)
                            if not chunk:
                                break
                            seen += len(chunk)
                            require(seen <= n and dst.write(chunk) == len(chunk), "copy extent")
                            h.update(chunk)
                    require(seen == n and h.hexdigest() == hh, "preserved member identity")
                writer.writerow(
                    (name, "sha256=" + base64.urlsafe_b64encode(h.digest()).rstrip(b"=").decode("ascii"), n)
                )
                expected_output[name] = (n, h.hexdigest(), mode)
            writer.writerow((new_record, "", ""))
            data = record.getvalue().encode("utf-8")
            destination_archive.writestr(info(new_record, 0o100644, len(data)), data)
            expected_output[new_record] = (len(data), digest(data), 0o100644)
        size = output.tell()
        require(size == pin["derived_bytes"] and size <= CAP, "derived wheel extent")
        output.seek(0)
        final_sha = hashlib.file_digest(output, "sha256").hexdigest()
        require(final_sha == pin["derived_sha256"], "derived wheel SHA-256")
        output.seek(0)
        with zipfile.ZipFile(output) as finalized_archive:
            finalized = inventory(finalized_archive)
            actual = whole_record(finalized_archive, finalized, new_record)
            require(
                actual == expected_output
                and len(actual) == count + int(target == "linux")
                and actual[label(body_prefix + "bin/" + engine)] == (engine_extent, engine_sha, engine_mode),
                "complete derived inventory and native engine identity",
            )
            require(
                all(actual[label(body_prefix + name)] == value for name, value in source_roles.items()),
                "unchanged current publisher source roles",
            )
        filename = pin["filename"].replace(OLD + "-", NEW + "-", 1).replace("cp310.", "", 1).replace("py310.", "", 1)
        require(
            filename == pin["derived_filename"]
            and len(actual) == pin["member_count"]
            and digest(metadata) == pin["derived_metadata_sha256"]
            and digest(wheel_new) == pin["derived_wheel_sha256"]
            and digest(data) == pin["derived_record_sha256"],
            "derived metadata and record",
        )
        return {
            "role": target,
            "source_sha256": pin["sha256"],
            "derived_filename": filename,
            "derived_bytes": size,
            "derived_sha256": final_sha,
            "member_count": len(actual),
            "source_count": len(files),
            "metadata_sha256": digest(metadata),
            "wheel_sha256": digest(wheel_new),
            "record_sha256": digest(data),
            "unchanged_payload_members": len(mapping) - 2,
            "new_license": target == "linux",
            "python_min": PYTHON_MIN,
            "wcmatch": WCMATCH,
            "bracex_lock_planned": BRACEX,
            "mcp": "1.30.0",
            "engine": {"bytes": engine_extent, "sha256": engine_sha, "normalized_mode": engine_mode},
            "scope": "QUALIFICATION_ONLY_NO_INSTALL_NO_SCANNER_RIGHTS_UNASSESSED",
            "dependency_closure": "UNASSESSED",
        }


def build(target: str, output_dir: Path):
    """Create one hash-qualified candidate wheel in a new private runner directory."""
    require(target == "linux" and sys.platform == "linux", "only Linux live target authorized")
    data = recipe()
    pin = data["wheels"][target]
    notice = license_bytes(data)
    output_dir = Path(output_dir)
    require(
        output_dir.is_absolute()
        and output_dir.resolve(strict=True) == output_dir
        and output_dir.is_dir()
        and not output_dir.is_symlink()
        and not list(output_dir.iterdir()),
        "fresh wheelhouse",
    )
    original = qualified_source_download(pin)
    require(not list(output_dir.iterdir()), "fresh wheelhouse after acquisition")
    output = output_dir / pin["derived_filename"]
    with output.open("x+b") as stream:
        result = derive(original, notice, target, data, stream)
        stream.flush()
        os.fsync(stream.fileno())
    # No successor on mismatch. In a failed ephemeral qualification, preserve the
    # owned unqualified output for the containing runner, never publish or execute it.
    with output.open("rb") as stream:
        require(
            output.stat().st_size == pin["derived_bytes"]
            and hashlib.file_digest(stream, "sha256").hexdigest() == pin["derived_sha256"],
            "closed output identity",
        )
    require(recipe() == data and license_bytes(data) == notice, "post source roles")
    return output, result


def canonical_name(value):
    """PEP 503 canonical distribution identity."""
    require(isinstance(value, str) and re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,127}", value), "distribution name")
    return re.sub(r"[-_.]+", "-", value).lower()


def prior_lock(data):
    """Exact prior maintained lock; preserve every unchanged package/version/hash."""
    role = data["prior_lock"]
    body = read_fixed(ROOT / role["path"], role["bytes"], role["sha256"])
    tokens = shlex.split(body.decode("utf-8").replace("\\\n", ""), comments=True)
    require(tokens[:4] == ["--index-url", "https://pypi.org/simple", "--only-binary", ":all:"], "prior lock options")
    result = {}
    i = 4
    while i < len(tokens):
        match = re.fullmatch(r"([a-z0-9-]+)(?:\[[a-z0-9,-]+\])?==([0-9][a-zA-Z0-9.+-]*)", tokens[i])
        require(match is not None and match[1] not in result, "prior lock requirement")
        i += 1
        hashes = set()
        while i < len(tokens) and re.fullmatch(r"--hash=sha256:[a-f0-9]{64}", tokens[i]):
            pin = tokens[i].removeprefix("--hash=sha256:")
            require(pin not in hashes, "prior lock duplicate hash")
            hashes.add(pin)
            i += 1
        require(bool(hashes), "prior lock artifacts")
        result[match[1]] = (match[2], hashes)
    require(
        len(result) == 67
        and result["semgrep"][0] == "1.185.0+flitzzip.security1"
        and result["wcmatch"][0] == "8.5.2"
        and result["bracex"][0] == "3.2.2"
        and result["ruamel-yaml-clib"][0] == "0.2.15",
        "previous exact dependencies",
    )
    return result


def target_pool(data, target):
    """Closed candidate set, not actual solver selection."""
    old = prior_lock(data)
    common = data["target_candidates"]["shared"]
    native = data["target_candidates"][target]
    require(
        set(common).isdisjoint(native) and len(common) == 58 and len(native) == (8 if target == "linux" else 9),
        "target candidate geometry",
    )
    pool = dict(common)
    pool.update(native)
    expected = (set(old) - {"semgrep", "ruamel-yaml-clib"}) | {"opentelemetry-instrumentation-logging"}
    if target == "windows":
        expected.add("pywin32")
    require(set(pool) == expected and len(pool) == (66 if target == "linux" else 67), "target candidate identity")
    for name, row in pool.items():
        if name in data["new_packages"]:
            p = data["new_packages"][name]
            require(
                all(row[k] == p[k] for k in ("version", "filename", "url", "bytes", "sha256")), "new package identity"
            )
            require(p["scope"] in ("both", target), "new package scope")
        else:
            require(row["version"] == old[name][0] and row["sha256"] in old[name][1], "prior artifact conservation")
        require(
            canonical_name(name) == name
            and row["filename"].endswith(".whl")
            and re.fullmatch(r"[A-Za-z0-9._+/-]+", row["filename"]) is not None
            and "/" not in row["filename"]
            and 0 < row["bytes"] <= 128 * MIB
            and re.fullmatch(r"[a-f0-9]{64}", row["sha256"]) is not None,
            "candidate artifact shape",
        )
    require(
        len({x["filename"].casefold() for x in pool.values()}) == len(pool)
        and sum(x["bytes"] for x in pool.values()) == (14838365 if target == "linux" else 20532946),
        "target aggregate candidate extent",
    )
    return pool


def semantic_inventory(archive):
    """Bounded semantic ZIP member identities, including explicit empty directories."""
    entries = archive.infolist()
    require(0 < len(entries) <= 8192 and sum(x.file_size for x in entries) <= CAP, "candidate ZIP extent")
    files, directories, folded = {}, set(), {}
    for item in entries:
        name = item.filename
        directory = item.is_dir()
        plain = name[:-1] if directory else name
        path = PurePosixPath(plain)
        mode = item.external_attr >> 16
        parts = path.parts
        require(
            bool(plain)
            and len(name) <= 2048
            and name == item.orig_filename
            and not path.is_absolute()
            and ".." not in parts
            and plain == path.as_posix()
            and not any(ch in name for ch in ("\\", ":", "\0"))
            and all(ord(ch) >= 32 and ord(ch) != 127 for ch in name)
            and all(
                p == p.rstrip(" .")
                and not re.fullmatch(r"(?i)(CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³]|CONIN\$|CONOUT\$)", p.split(".")[0])
                for p in parts
            )
            and plain.casefold() not in folded
            and not item.flag_bits & 1
            and item.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED),
            "candidate ZIP member identity",
        )
        folded[plain.casefold()] = directory
        if directory:
            require(
                item.file_size == 0 and item.CRC == 0 and stat.S_IFMT(mode) in (0, stat.S_IFDIR),
                "candidate directory identity",
            )
            directories.add(plain)
        else:
            require(stat.S_IFMT(mode) in (0, stat.S_IFREG), "candidate regular role")
            files[name] = (item, 0o100755 if mode & 0o111 else 0o100644)
    for plain in folded:
        parts = plain.split("/")
        require(
            all(folded.get("/".join(parts[:k]), True) for k in range(1, len(parts))), "candidate file-prefix collision"
        )
    return files, directories


def wheel_receipt(path, name, pin, remaining_bytes=CAP, remaining_roles=25000):
    """Whole immutable wheel and full semantic ZIP/RECORD; no package import or extraction."""
    raw = read_fixed(path, pin["bytes"], pin["sha256"])
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        files, directories = semantic_inventory(archive)
        require(
            type(remaining_bytes) is int
            and type(remaining_roles) is int
            and 0 <= remaining_bytes <= CAP
            and 0 <= remaining_roles <= 25000
            and sum(info.file_size for info, _ in files.values()) <= remaining_bytes
            and len(files) <= remaining_roles,
            "candidate aggregate pre-read bounds",
        )
        infos = [x for x in files if x.endswith(".dist-info/METADATA")]
        require(len(infos) == 1, "candidate metadata role")
        metadata_name = infos[0]
        prefix = metadata_name.removesuffix("METADATA")
        record_name = prefix + "RECORD"
        wheel_name = prefix + "WHEEL"
        require(
            wheel_name in files
            and files[metadata_name][0].file_size <= 2 * MIB
            and files[wheel_name][0].file_size <= 65536,
            "candidate metadata bounds",
        )
        actual = whole_record(archive, files, record_name)
        metadata_bytes = archive.read(metadata_name)
        metadata_sha = digest(metadata_bytes)
        if "metadata_sha256" in pin:
            require(metadata_sha == pin["metadata_sha256"], "prior metadata identity")
        metadata = BytesParser().parsebytes(metadata_bytes)
        require(
            len(metadata.get_all("Name", [])) == len(metadata.get_all("Version", [])) == 1
            and canonical_name(metadata["Name"]) == name
            and metadata["Version"] == pin["version"],
            "candidate package identity",
        )
        tags = BytesParser().parsebytes(archive.read(wheel_name)).get_all("Tag", [])
        require(0 < len(tags) <= 64 and len(set(tags)) == len(tags), "candidate tags")
        licenses = metadata.get_all("License-File", [])
        require(len(licenses) <= 128 and len(set(licenses)) == len(licenses), "candidate declared licenses")
        notice_names = [
            x
            for x in actual
            if x.startswith(prefix + "licenses/")
            or x.startswith(prefix)
            and re.search(r"(?i)/(?:COPYING|LICENSE|NOTICE)(?:[._-]|$)", x)
        ]
        # Keep all physically present declared notice roles; actual rights remain separate.
        for value in licenses:
            choices = [k for k in actual if k == prefix + "licenses/" + value or k == prefix + value]
            require(len(choices) == 1, "declared notice role missing or ambiguous")
            notice_names.extend(choices)
        notice_rows = {k: [actual[k][0], actual[k][1]] for k in sorted(set(notice_names))}
        native_rows = []
        for k, (member, _) in files.items():
            with archive.open(member) as stream:
                magic = stream.read(4)
            if magic.startswith((b"\x7fELF", b"MZ")):
                native_rows.append([k, actual[k][0], actual[k][1], "ELF" if magic.startswith(b"\x7fELF") else "MZ"])
        native_rows.sort()
        require(len(native_rows) <= 4096 and len(notice_rows) <= 4096, "candidate notice/native bounds")
        return {
            "name": name,
            "version": pin["version"],
            "filename": pin["filename"],
            "path": str(path),
            "bytes": len(raw),
            "sha256": pin["sha256"],
            "metadata_sha256": metadata_sha,
            "record_sha256": actual[record_name][1],
            "regular_members": len(actual),
            "directories": len(directories),
            "expanded_bytes": sum(x[0] for x in actual.values()),
            "requires_dist": metadata.get_all("Requires-Dist", []),
            "requires_python": metadata.get("Requires-Python"),
            "provides_extra": sorted(canonical_name(k) for k in metadata.get_all("Provides-Extra", [])),
            "tags": tags,
            "license_expression": metadata.get("License-Expression"),
            "declared_license_files": licenses,
            "notice_roles": notice_rows,
            "native_magic_rows": native_rows,
            "rights": "UNASSESSED_TARGET_ACTUAL",
        }


def write_exclusive(path, raw):
    """Write only a new actor-owned private ephemeral role."""
    with Path(path).open("xb") as stream:
        require(stream.write(raw) == len(raw), "complete owned write")
        stream.flush()
        os.fsync(stream.fileno())


def json_bytes(value):
    """Canonical JSON for exact private and redacted public receipts."""
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")


def document(path, cap=16 * MIB):
    """Stable bounded actual JSON file without symbolic aliases or duplicate keys."""
    path = Path(path)
    require(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink(), "actual JSON role")
    pre = path.lstat()
    require(stat.S_ISREG(pre.st_mode) and pre.st_nlink == 1 and 0 < pre.st_size <= cap, "actual JSON bounds")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    with os.fdopen(os.open(path, flags), "rb") as stream:
        require(stamp(os.fstat(stream.fileno())) == stamp(pre), "actual JSON handle")
        raw = stream.read(pre.st_size + 1)
        require(stamp(os.fstat(stream.fileno())) == stamp(pre), "actual JSON held")
    require(stamp(path.lstat()) == stamp(pre) and len(raw) == pre.st_size, "actual JSON stable")
    return json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=unique), [len(raw), digest(raw)]


def verify_stdlib(data):
    """Exact installed CPython source roles; fresh alternate cache with -B, not system-wide trust."""
    lib = Path(sys.base_prefix) / ("Lib" if sys.platform == "win32" else "lib/python3.14")
    require(lib.is_absolute() and lib.resolve(strict=True) == lib, "stock standard-library path")
    roles = {}
    for name, pin in data["python_primary"]["roles"].items():
        if name == "LICENSE":
            continue
        path = lib / name.removeprefix("Lib/")
        raw = read_fixed(path, pin["bytes"], pin["sha256"])
        roles[name] = {"path": str(path), "sha256": digest(raw), "bytes": len(raw), "stamp": list(stamp(path.lstat()))}
    return roles


def actual_target(target, work):
    """Admit the actual target interpreter and fresh isolated cache, not --platform substitution."""
    require(target == "linux" and sys.platform == "linux", "only Linux live target authorized")
    # The stock built-in uname and sys identity require neither platform.py's
    # Windows WMI/COM metadata nor its shell fallback. The full ordinary pip
    # marker environment below is still evaluated by the genuine target.
    native = os.uname()
    require(
        native.sysname == "Linux"
        and native.machine == "x86_64"
        and all(native)
        and sys.version_info[:3] == (3, 14, 11)
        and sys.implementation.name == "cpython"
        and sys.maxsize > 2**32
        and sys.flags.isolated
        and sys.flags.dont_write_bytecode
        and sys.flags.no_site
        and not sys.flags.optimize
        and sys.pycache_prefix is not None,
        "actual CPython target identity",
    )
    require(
        Path(sys.base_prefix) == STOCK_PYTHON
        and STOCK_PYTHON.resolve(strict=True) == STOCK_PYTHON
        and Path(sys._base_executable).resolve(strict=True) == (STOCK_PYTHON / "bin/python3.14").resolve(strict=True)
        and os.environ.get("LD_LIBRARY_PATH") == STOCK_LD,
        "exact hosted stock toolcache route",
    )
    cache = work / "cache"
    require(Path(sys.pycache_prefix) == cache and cache.is_dir() and not list(cache.iterdir()), "fresh no-write cache")
    require(
        work.is_absolute()
        and work.resolve(strict=True) == work
        and not work.is_symlink()
        and work.name.startswith("flitz-semgrep-security3-qualification-")
        and work.parent == Path(os.environ["RUNNER_TEMP"]).resolve(strict=True),
        "owned qualification workspace",
    )


def hosted_dispatch_environment(env):
    """Pure provider/owner identity; no checkout, filesystem or network access."""
    head = env.get("GITHUB_SHA", "")
    expected = env.get("FLITZ_EXPECTED_MAIN", "")
    require(
        env.get("GITHUB_ACTIONS") == "true"
        and env.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and env.get("RUNNER_OS") == "Linux"
        and env.get("RUNNER_ARCH") == "X64"
        and env.get("GITHUB_REPOSITORY") == "strmt7/FlitzZip"
        and env.get("GITHUB_EVENT_NAME") == "workflow_dispatch"
        and env.get("GITHUB_REF") == "refs/heads/main"
        and env.get("GITHUB_RUN_ATTEMPT") == "1"
        and env.get("GITHUB_ACTOR") == env.get("GITHUB_TRIGGERING_ACTOR") == "strmt7"
        and type(head) is str
        and re.fullmatch(r"[a-f0-9]{40}", head) is not None
        and head == expected == env.get("GITHUB_WORKFLOW_SHA")
        and env.get("GITHUB_WORKFLOW_REF")
        == "strmt7/FlitzZip/.github/workflows/semgrep-security3-qualification.yml@refs/heads/main",
        "explicit owner hosted current main dispatch",
    )
    # The provider documents these two case-sensitive environment keys;
    # neither uppercase spelling nor a locally substituted image is valid.
    image = env.get("ImageVersion", "")
    require(env.get("ImageOS") == "ubuntu26" and image == "20261214.36.1", "exact runner image identity")
    return head, image


def hosted_dispatch_metadata(env, payload):
    """Closed authenticated manual event payload joined to the actual provider environment."""
    head, image = hosted_dispatch_environment(env)
    require(type(payload) is dict, "authentic public manual dispatch payload")
    inputs, repository, sender = payload.get("inputs"), payload.get("repository"), payload.get("sender")
    require(
        type(inputs) is dict
        and inputs == {"expected_main": head}
        and payload.get("ref") in ("main", "refs/heads/main")
        and type(repository) is dict
        and repository.get("private") is False
        and repository.get("full_name") == "strmt7/FlitzZip"
        and type(sender) is dict
        and sender.get("login") == "strmt7",
        "authentic public manual dispatch payload",
    )
    return head, image


def hosted_gate(target, work):
    """Public standard hosted candidate source gate; no owner desktop or production execution."""
    actual_target(target, work)
    hosted_dispatch_environment(os.environ)
    event_path = Path(os.environ["GITHUB_EVENT_PATH"])
    payload, _ = document(event_path, cap=2 * MIB)
    head, image = hosted_dispatch_metadata(os.environ, payload)
    return {
        "target": target,
        "python": ".".join(str(x) for x in sys.version_info[:3]),
        "machine": os.uname().machine,
        "imageVersion": image,
        "head": head,
        "hosted": "STANDARD_PUBLIC_ONLY",
        "dispatch": "OWNER_EXPLICIT_MAIN_FIRST_ATTEMPT",
        "windows_target": "HELD_NOT_EXECUTED",
    }


class PipCheckHold(ValueError):
    """Known retired pip-check refusal with a closed text-free diagnostic."""

    def __init__(self, row):
        self.row = row
        super().__init__("genuine pip-check refused")


PIP_CHECK_PHASES = {"child-capture", "child-marker", "child-result"}
PIP_CHECK_FRAMES = {
    "main",
    "child_mode",
    "metadata_only_guard",
    "verify",
    "finish",
    "audit",
    "audit_finished",
    "verify_stdlib",
    "require",
    "install_pip_path",
    "metadata_source_pins",
    "metadata_package_set",
    "metadata_site_admission",
    "publisher_metadata_check",
    "<module>",
}
PIP_CHECK_MESSAGES = {
    "candidate package module present during metadata-only check": "candidate-module",
    "metadata-only check attempted candidate import": "candidate-import-attempt",
    "candidate top-level import roster": "candidate-root-roster",
    "exact installed metadata location": "metadata-location",
    "genuine pip check": "pip-return",
    "offline hard deny or candidate import": "offline-audit",
    "offline stock source stability": "stdlib-repeat",
    "child empty venv and owned environment": "venv-environment",
    "denied optional IPv6 disabled": "optional-ipv6",
    "[Errno 13] candidate import denied during metadata-only check": "candidate-import-attempt",
    "[Errno 13] offline target operation denied": "offline-audit",
    "exact publisher metadata source pin shape": "publisher-source-pin-shape",
    "exact publisher metadata source size": "publisher-source-size",
    "exact publisher metadata source digest": "publisher-source-digest",
    "bounded installed metadata expected roster": "metadata-expected-roster",
    "exact installed metadata name and version": "metadata-name-version",
    "exact installed metadata directory": "metadata-directory",
    "exact installed metadata dir-info role": "metadata-dist-info",
    "installed metadata requirements and tags": "metadata-requirements-tags",
    "complete installed metadata exact package roster": "metadata-package-roster",
    "exact owned metadata site": "metadata-site",
    "no legacy editable or egg metadata forwarding": "metadata-legacy-forwarding",
    "exact immediate installed dist-info count": "metadata-dist-info-count",
    "candidate site absent from every import path": "metadata-import-path",
    "exact selected installed metadata candidates": "metadata-expected-count",
    "exact publisher API origin": "publisher-api-origin",
    "exact stock CP314 publisher importlib metadata backend": "publisher-metadata-backend",
    "exact actual selected metadata count": "metadata-actual-count",
    "same exact installed metadata and actual tag scope": "metadata-tag-scope",
    "only actual selected metadata check results": "metadata-result-roster",
    "publisher metadata input path and source closure": "metadata-post-closure",
}


def pip_check_failure(phase, receipt, stdout, stderr, actor):
    """Summarize only known complete private streams, never relay arbitrary raw diagnostic text."""
    require(
        phase in PIP_CHECK_PHASES
        and receipt.get("label") == "pip-check"
        and receipt.get("directExit") == "OBSERVED"
        and receipt.get("streams") == "BOTH_EOF"
        and receipt.get("descendants") == "GROUP_ABSENT",
        "known pip-check retirement diagnostic",
    )
    require(
        receipt.get("stdout") == [len(stdout), digest(stdout)]
        and receipt.get("stderr") == [len(stderr), digest(stderr)],
        "complete pip-check stream identity",
    )
    text = stderr.decode("utf-8", "replace")
    frames, predicates, unknown = [], [], 0
    for line in text.splitlines():
        frame = re.fullmatch(r'  File "([^"]+)", line ([0-9]{1,6}), in ([A-Za-z0-9_.<>]+)', line)
        if frame:
            if frame[1] == str(actor) and frame[3] in PIP_CHECK_FRAMES:
                frames.append([int(frame[2]), frame[3]])
            else:
                unknown += 1
        error = re.fullmatch(r"(?:ValueError|PermissionError): (.+)", line)
        if error and error[1] in PIP_CHECK_MESSAGES:
            code = PIP_CHECK_MESSAGES[error[1]]
            if code not in predicates:
                predicates.append(code)
    output = stdout.decode("utf-8", "replace").splitlines()
    return {
        "schema": "FLITZ_SECURITY3_PIP_CHECK_HOLD_R1",
        "phase": phase,
        "rc": receipt["rc"],
        "stdout": receipt["stdout"],
        "stderr": receipt["stderr"],
        "no_broken_marker": "No broken requirements found." in output,
        "child_markers": sum(line.startswith("FLITZ_SECURITY3_CHILD ") for line in output),
        "missing_lines": sum(" requires " in line and "which is not installed." in line for line in output),
        "conflicting_lines": sum(" has requirement " in line and "but you have " in line for line in output),
        "unsupported_lines": sum(line.endswith(" is not supported on this platform") for line in output),
        "actor_frames": frames[:16],
        "unknown_frames": unknown,
        "frames_truncated": len(frames) > 16,
        "known_predicates": predicates,
        "install_attempted": True,
        "scanner": "NO",
        "production": "NO",
    }


def run_bounded(argv, work, env, label, timeout=180, cap=2 * MIB):
    """Direct original process and both natural EOF; sticky HOLD on any uncertainty."""
    proc = subprocess.Popen(
        argv,
        cwd=work / "cwd",
        env=env,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        close_fds=True,
        start_new_session=(sys.platform != "win32"),
    )
    results = {}
    failures = []

    def reader(name, pipe):
        data = bytearray()
        seen = 0
        try:
            while block := pipe.read(65536):
                seen += len(block)
                data.extend(block[: max(0, cap + 1 - len(data))])
            results[name] = (bytes(data), seen)
        except (OSError, ValueError):
            failures.append(name)
        finally:
            pipe.close()

    threads = [
        threading.Thread(target=reader, args=(name, pipe), daemon=True)
        for name, pipe in (("stdout", proc.stdout), ("stderr", proc.stderr))
    ]
    for thread in threads:
        thread.start()
    try:
        rc = proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired as error:
        # No numeric-PID signal or successor after unknown retirement. The
        # separately bounded ephemeral provider job owns its outer cleanup.
        raise ValueError(f"{label} direct retirement unknown") from error
    for thread in threads:
        thread.join(timeout=10)
    require(
        not failures and not any(thread.is_alive() for thread in threads) and set(results) == {"stdout", "stderr"},
        f"{label} stream EOF unknown",
    )
    if sys.platform != "win32":
        try:
            os.killpg(proc.pid, 0)
        except ProcessLookupError:
            pass
        else:
            raise ValueError(f"{label} process group not retired")
    complete = all(seen == len(raw) <= cap for raw, seen in results.values())
    for name, (raw, _) in results.items():
        write_exclusive(work / f"{label}.{name}", raw)
    receipt = {
        "label": label,
        "rc": rc,
        "directExit": "OBSERVED",
        "streams": "BOTH_EOF" if complete else "BOTH_EOF_BOUNDED_PREFIX_ONLY",
        "stdout_seen": results["stdout"][1],
        "stderr_seen": results["stderr"][1],
        "descendants": "GROUP_ABSENT" if sys.platform != "win32" else "UNASSESSED_EPHEMERAL_PROVIDER",
        "stdout": [len(results["stdout"][0]), digest(results["stdout"][0])],
        "stderr": [len(results["stderr"][0]), digest(results["stderr"][0])],
    }
    write_exclusive(work / f"{label}.receipt.json", json_bytes(receipt))
    require(complete, f"{label} stream bound")
    if label == "pip-check" and (rc != 0 or results["stderr"][0]):
        raise PipCheckHold(
            pip_check_failure(
                "child-capture", receipt, results["stdout"][0], results["stderr"][0], Path(__file__).resolve()
            )
        )
    require(rc == 0 and not results["stderr"][0], f"{label} diagnostic or nonzero")
    return results["stdout"][0], receipt


def bootstrap_path(data, work):
    """Exact retained publisher pip wheel, complete inert RECORD and source entry roles before import."""
    pin = data["bootstrap"]
    path = work / "bootstrap" / pin["filename"]
    raw = read_fixed(path, pin["bytes"], pin["sha256"])
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        files, _ = semantic_inventory(archive)
        records = [name for name in files if name.endswith(".dist-info/RECORD")]
        require(len(records) == 1, "pip bootstrap record role")
        complete = whole_record(archive, files, records[0])
        require(
            not any(name.endswith(".pyc") or "__pycache__" in PurePosixPath(name).parts for name in files),
            "pip bootstrap has no cached source",
        )
        for name, identity in pin["source_roles"].items():
            require(name in complete and list(complete[name][:2]) == identity, "exact bootstrap source")
    return path


def same_file(value, expected):
    """Canonical lexical source origin in the fixed target standard library or pip ZIP."""
    return isinstance(value, str) and Path(value) == Path(expected)


def offline_audit(wheel, stdlib, allow_optional, *, allow_install=False):
    """Deny socket/process/ctypes events before action; tightly classify only exact caught probes."""
    denied = {"hard": 0, "distro": set(), "ipv6": None, "renderer": False}
    socket_source = stdlib["Lib/socket.py"]["path"]
    subprocess_source = stdlib["Lib/subprocess.py"]["path"]
    connection_source = str(wheel / "pip/_vendor/urllib3/util/connection.py")
    distro_source = str(wheel / "pip/_vendor/distro/distro.py")

    def expected_ipv6(args):
        if not allow_optional or denied["ipv6"] is not None or type(args) is not tuple or len(args) != 4:
            return False
        # POSIX Linux AF_INET6 is 10. Windows live execution is held.
        if not all(type(v) is int for v in args[1:]) or args[1:] != (10, 1, 0):
            return False
        try:
            frame = sys._getframe(2)
            sm = sys.modules.get("socket")
            module = sys.modules.get("pip._vendor.urllib3.util.connection")
            if sm is None or module is None:
                return False
            if not (
                sm.__dict__ is frame.f_globals
                and same_file(sm.__dict__.get("__file__"), socket_source)
                and same_file(frame.f_code.co_filename, socket_source)
                and frame.f_code.co_name == "__init__"
                and frame.f_lineno == 236
                and sm.__dict__.get("socket") is type(args[0])
                and frame.f_locals.get("self") is args[0]
                and frame.f_locals.get("family") is sm.__dict__.get("AF_INET6")
                and frame.f_locals.get("type") is sm.__dict__.get("SOCK_STREAM")
                and type(frame.f_locals.get("proto")) is int
                and frame.f_locals["proto"] == 0
                and frame.f_locals.get("fileno") is None
            ):
                return False
            frame = frame.f_back
            if not (
                frame is not None
                and module.__dict__ is frame.f_globals
                and same_file(module.__dict__.get("__file__"), connection_source)
                and same_file(module.__spec__.origin, connection_source)
                and same_file(frame.f_code.co_filename, connection_source)
                and frame.f_code.co_name == "_has_ipv6"
                and frame.f_lineno == 126
                and module.__dict__.get("_has_ipv6").__code__ is frame.f_code
                and frame.f_globals.get("socket") is sm
                and frame.f_locals.get("host") == "::1"
                and frame.f_locals.get("sock") is None
                and frame.f_locals.get("has_ipv6") is False
            ):
                return False
            frame = frame.f_back
            if not (
                frame is not None
                and frame.f_globals is module.__dict__
                and same_file(frame.f_code.co_filename, connection_source)
                and frame.f_code.co_name == "<module>"
                and frame.f_lineno == 137
                and "HAS_IPV6" not in module.__dict__
            ):
                return False
        except (AttributeError, KeyError, TypeError, ValueError):
            return False
        denied["ipv6"] = module
        return True

    def expected_distro(args):
        if (
            not allow_optional
            or sys.platform != "linux"
            or type(args) is not tuple
            or len(args) != 4
            or args[2:] != (None, None)
        ):
            return None
        name = args[0]
        choice = (
            {"lsb_release": ("-a", "_lsb_release_info", 1165), "uname": ("-rs", "_uname_info", 1202)}.get(name)
            if type(name) is str
            else None
        )
        if choice is None or name in denied["distro"] or args[1] != [name, choice[0]]:
            return None
        frame = sys._getframe(2)
        for func, line in (("_execute_child", 1858), ("__init__", 1039), ("run", 555), ("check_output", 473)):
            if (
                frame is None
                or not same_file(frame.f_code.co_filename, subprocess_source)
                or frame.f_code.co_name != func
                or frame.f_lineno != line
            ):
                return None
            if func == "_execute_child" and frame.f_locals.get("shell") is not False:
                return None
            frame = frame.f_back
        module = sys.modules.get("pip._vendor.distro.distro")
        if (
            frame is None
            or module is None
            or module.__dict__ is not frame.f_globals
            or not same_file(module.__spec__.origin, distro_source)
            or not same_file(frame.f_code.co_filename, distro_source)
            or frame.f_code.co_name != choice[1]
            or frame.f_lineno != choice[2]
        ):
            return None
        denied["distro"].add(name)
        return name

    def expected_renderer(args):
        # Deny the exact stock pip Windows-only optional import before dlopen;
        # never grant a process handle, even for this known caller.
        if not allow_install or denied["renderer"] or args != (None,):
            return False
        ctypes_path = Path(sys.base_prefix) / "lib/python3.14/ctypes/__init__.py"
        expected = (
            (ctypes_path, "_load_library", 475, "ctypes"),
            (ctypes_path, "__init__", 433, "ctypes"),
            (ctypes_path, "<module>", 568, "ctypes"),
            (wheel / "pip/_vendor/rich/_win32_console.py", "<module>", 6, "pip._vendor.rich._win32_console"),
            (wheel / "pip/_vendor/rich/_windows_renderer.py", "<module>", 3, "pip._vendor.rich._windows_renderer"),
            (
                wheel / "pip/_internal/commands/install.py",
                "_eagerly_import_modules",
                176,
                "pip._internal.commands.install",
            ),
            (wheel / "pip/_internal/commands/install.py", "run", 729, "pip._internal.commands.install"),
        )
        frame = sys._getframe(2)
        for path, func, line, name in expected:
            skipped = 0
            while frame is not None and frame.f_code.co_filename in (
                "<frozen importlib._bootstrap>",
                "<frozen importlib._bootstrap_external>",
                "<frozen zipimport>",
            ):
                skipped += 1
                if skipped > 16:
                    return False
                frame = frame.f_back
            module = sys.modules.get(name)
            if (
                frame is None
                or module is None
                or module.__dict__ is not frame.f_globals
                or not same_file(frame.f_code.co_filename, path)
                or not same_file(module.__spec__.origin, path)
                or frame.f_code.co_name != func
                or frame.f_lineno != line
            ):
                return False
            if func in {"_load_library", "__init__"} and (
                frame.f_locals.get("name") is not None or frame.f_locals.get("handle") is not None
            ):
                return False
            frame = frame.f_back
        denied["renderer"] = True
        return True

    def audit(event, args):
        if event == "ctypes.dlopen" and expected_renderer(args):
            raise ImportError("exact optional Windows renderer denied before handle")
        if event == "socket.__new__" and expected_ipv6(args):
            raise PermissionError(errno.EACCES, "exact optional IPv6 capability probe denied before creation")
        if event == "subprocess.Popen" and expected_distro(args):
            raise PermissionError(errno.EACCES, "exact optional distro metadata launch denied")
        if event.startswith("socket.") or event in (
            "subprocess.Popen",
            "os.system",
            "os.exec",
            "os.spawn",
            "os.posix_spawn",
            "os.fork",
            "os.forkpty",
            "ctypes.dlopen",
        ):
            denied["hard"] += 1
            raise PermissionError(errno.EACCES, "offline target operation denied")

    sys.addaudithook(audit)
    return denied


def audit_finished(denied, stdlib, data):
    """Caught optional denial is not permission; every unknown hard event remains sticky."""
    module = denied["ipv6"]
    ipv6 = "NOT_REQUESTED"
    if module is not None:
        require(
            sys.modules.get("pip._vendor.urllib3.util.connection") is module
            and module.__dict__.get("HAS_IPV6") is False,
            "denied optional IPv6 disabled",
        )
        ipv6 = "DENIED_DISABLED"
    require(
        denied["hard"] == 0
        and set(sys.modules).isdisjoint(
            {"semgrep", "wcmatch", "bracex", "mcp", "_wmi", "win32api", "pythoncom", "pywintypes"}
        ),
        "offline hard deny or candidate import",
    )
    require(verify_stdlib(data) == stdlib, "offline stock source stability")
    return {
        "hard": 0,
        "optional_ipv6": ipv6,
        "optional_distro_denied": sorted(denied["distro"]),
        "network_policy": "PYTHON_AUDIT_DENIES_SOCKET_CREATION_NO_KERNEL_SANDBOX_CLAIM",
        "candidate_import": "NO",
        "candidate_install": "NO",
        "scanner": "NO",
    }


def install_pip_path(wheel):
    """Ordinary fixed import from the previously SHA-qualified pure bootstrap wheel only."""
    sys.path.insert(0, str(wheel))
    import pip

    require(
        pip.__version__ == "26.3.1" and same_file(pip.__spec__.origin, wheel / "pip/__init__.py"),
        "exact bootstrap import identity",
    )


def markers_and_graph(subjects, normal, replay=None, *, installed_report=False):
    """Independent finite fixed-point metadata graph using only exact bootstrap vendored packaging."""
    from pip._vendor.packaging.markers import default_environment
    from pip._vendor.packaging.requirements import Requirement
    from pip._vendor.packaging.specifiers import SpecifierSet
    from pip._vendor.packaging.tags import sys_tags
    from pip._vendor.packaging.utils import parse_wheel_filename
    from pip._vendor.packaging.version import Version

    require(subjects["target"] == "linux" and sys.platform == "linux", "Linux live marker scope")
    # On genuine Linux CPython platform.uname takes nonempty os.uname(),
    # whereas Windows stock platform can use WMI and a shell fallback.
    # No replacement or override of pip's real marker environment.
    native = os.uname()
    require(native.sysname == "Linux" and native.machine == "x86_64" and all(native), "actual Linux marker origin")
    env = default_environment()
    require(
        env["implementation_name"] == "cpython"
        and env["python_full_version"] == "3.14.11"
        and env["sys_platform"] == "linux"
        and env["platform_machine"] == native.machine
        and env["platform_system"] == native.sysname
        and env["platform_release"] == native.release
        and env["platform_version"] == native.version,
        "actual target marker environment",
    )
    actual_tags = set(sys_tags())
    candidates = subjects["candidates"]
    for name, row in candidates.items():
        project, version, _, tags = parse_wheel_filename(row["filename"])
        require(
            str(project) == name and str(version) == row["version"] and bool(tags & actual_tags),
            "actual target wheel tags",
        )
        requires_python = row["requires_python"]
        require(
            requires_python is None or SpecifierSet(requires_python).contains(Version("3.14.11"), prereleases=True),
            "actual target Requires-Python",
        )
        require(all(Requirement(raw).url is None for raw in row["requires_dist"]), "no direct dependency URL")
    if normal is None:
        return {"state": "COMPLETE_TARGET_PREFLIGHT", "count": len(candidates), "direct_urls": 0}

    def collect(doc, all_requested):
        require(
            doc["version"] == "1"
            and doc["pip_version"] == "26.3.1"
            and doc["environment"] == env
            and isinstance(doc["install"], list),
            "actual pip report identity",
        )
        found = {}
        for item in doc["install"]:
            md = item["metadata"]
            name = canonical_name(md["name"])
            require(name in candidates and name not in found, "selected candidate identity")
            row = candidates[name]
            require(
                md["version"] == row["version"]
                and item["is_direct"] is False
                and item["is_yanked"] is False
                and item["requested"] is (all_requested or name == "semgrep"),
                "selected root/version",
            )
            d = item["download_info"]
            url = urlsplit(d["url"])
            require(url.scheme == "file" and not url.netloc and not url.query and not url.fragment, "offline file URL")
            require(
                Path(urllib.request.url2pathname(url.path)) == Path(row["path"])
                and d["archive_info"]["hashes"]["sha256"] == row["sha256"],
                "selected exact local artifact",
            )
            require(
                md.get("requires_dist", []) == row["requires_dist"]
                and md.get("requires_python") == row["requires_python"]
                and sorted(canonical_name(v) for v in md.get("provides_extra", [])) == row["provides_extra"],
                "selected exact publisher metadata",
            )
            found[name] = md
        return found

    selected = collect(normal, installed_report)
    require("semgrep" in selected and 1 <= len(selected) <= len(candidates), "ordinary selected set")
    if replay is not None:
        require(selected == collect(replay, True), "selected-only hash replay graph")
    for name, version in {
        "semgrep": NEW.removeprefix("semgrep-"),
        "wcmatch": WCMATCH,
        "bracex": BRACEX,
        "mcp": "1.30.0",
        "opentelemetry-instrumentation-logging": "0.66b2",
    }.items():
        require(name in selected and selected[name]["version"] == version, "required secure graph role")
    require(
        "pywin32" not in selected and "ruamel-yaml-clib" not in selected,
        "actual Linux platform and optional marker scope",
    )
    extras = {"semgrep": set()}
    processed, edges = {}, {}
    while True:
        pending = [name for name in sorted(extras) if processed.get(name) != frozenset(extras[name])]
        if not pending:
            break
        for name in pending:
            md = selected[name]
            active = frozenset(extras[name])
            processed[name] = active
            available = {canonical_name(v) for v in md.get("provides_extra", [])}
            require(active <= available and len(active) <= 128, "requested extra scope")
            for raw in md.get("requires_dist", []):
                req = Requirement(raw)
                require(req.url is None, "no unpinned direct dependency")
                child = canonical_name(req.name)
                choices = ("", *sorted(active))
                matched = tuple(
                    extra
                    for extra in choices
                    if req.marker is None
                    or req.marker.evaluate(environment={**env, "extra": extra}, context="metadata")
                )
                if not matched:
                    continue
                require(
                    child in selected and req.specifier.contains(Version(selected[child]["version"]), prereleases=True),
                    "actual requirement edge",
                )
                extras.setdefault(child, set()).update(canonical_name(v) for v in req.extras)
                edges.setdefault((name, child, raw), set()).update(matched)
            require(len(extras) <= 68 and len(edges) <= 16384, "bounded graph")
    require(set(extras) == set(selected), "selected graph reachable closure")
    rows = [
        {"name": n, "version": md["version"], "sha256": candidates[n]["sha256"], "extras": sorted(extras[n])}
        for n, md in sorted(selected.items())
    ]
    graph_edges = [
        {"from": a, "to": b, "requirement": c, "matched_extras": sorted(d)} for (a, b, c), d in sorted(edges.items())
    ]
    return {
        "state": (
            "COMPLETE_TARGET_INSTALL_GRAPH"
            if installed_report
            else "COMPLETE_TARGET_HASH_REPLAY"
            if replay is not None
            else "COMPLETE_TARGET_ORDINARY"
        ),
        "selected": rows,
        "unselected": sorted(set(candidates) - set(selected)),
        "edges": graph_edges,
        "environment": {
            k: env[k] for k in ("implementation_name", "python_full_version", "sys_platform", "platform_machine")
        },
        "ordinary_dependencies": True,
        "hash_replay": replay is not None,
        "candidate_install": "NO",
        "candidate_import": "NO",
        "scanner": "NO",
    }


def metadata_only_guard(site):
    """Refuse candidate-site imports even during the installed metadata-only check."""
    roots = set()
    for path in site.iterdir():
        if path.name.endswith(".dist-info"):
            continue
        name = path.name.split(".", 1)[0]
        if name.isidentifier():
            roots.add(name)
    require(0 < len(roots) <= 1024, "candidate top-level import roster")

    def from_candidate(value):
        return isinstance(value, str) and Path(value).is_absolute() and Path(value).is_relative_to(site)

    def verify():
        for name, module in tuple(sys.modules.items()):
            if module is None:
                continue
            spec = module.__dict__.get("__spec__")
            paths = module.__dict__.get("__path__", ())
            require(
                name.split(".", 1)[0] not in roots
                and not from_candidate(module.__dict__.get("__file__"))
                and not from_candidate(getattr(spec, "origin", None))
                and not any(from_candidate(path) for path in paths),
                "candidate package module present during metadata-only check",
            )

    verify()
    denied = [0]

    def audit(event, args):
        if event == "import" and isinstance(args, tuple) and len(args) >= 2:
            name, path = args[:2]
            if (isinstance(name, str) and name.split(".", 1)[0] in roots) or from_candidate(path):
                denied[0] += 1
                raise PermissionError(errno.EACCES, "candidate import denied during metadata-only check")

    sys.addaudithook(audit)

    def finish():
        verify()
        require(denied[0] == 0, "metadata-only check attempted candidate import")

    return finish


PIP_METADATA_METHOD = "PUBLISHER_PIP26_3_1_METADATA_API_EXPLICIT_SITE_NO_IMPORT_PATH"
PIP_METADATA_SOURCES = {
    "pip/_internal/metadata/__init__.py": (5824, "9435b8666e83db2ab5b3f80207f433256698f8ae6f25eaa9baed30dcbcb9cd9c"),
    "pip/_internal/operations/check.py": (5891, "93b9938cb6f9c996e2758c3c36df6fbbbfeed4bd5e90b3b350409e378a9c36c0"),
    "pip/_internal/commands/check.py": (2244, "85514141ecd0df38f813276859b1508ff69f3d4a6932deebf493c0958db653a6"),
    "pip/_internal/utils/compatibility_tags.py": (
        6630,
        "0e23522eaa6eaee5d46a6190c0e2765990720c62d319a5e2f4ef977fc7ce8b7e",
    ),
    "pip/_internal/metadata/importlib/__init__.py": (
        135,
        "8d4522768c671dc7c84c71da0161b51b68b97dd058925bffb89723a36c7b5581",
    ),
    "pip/_internal/metadata/importlib/_envs.py": (
        5590,
        "ba50910c45d87a29f04b90172fe42e8fb0b812b936d241e12300661363f70580",
    ),
    "pip/_internal/metadata/importlib/_dists.py": (
        8979,
        "6ebef758295fc6787b64eee5b5b5b88f391cb7a135e9d6f3f9681ddafaef8e12",
    ),
    "pip/_internal/metadata/base.py": (26627, "248afc8e10205cf67a1f911350c49f9bce9931c31e017268f0ea58ddbe0666ee"),
    "pip/_vendor/packaging/tags.py": (38314, "63e2b042311534c715024f25844daf9a52666cea3ce1e45ad28e9a2a614d6618"),
}


def metadata_source_pins(wheel):
    """Exact already qualified publisher bootstrap source, including original CLI check authority."""
    rows = {}
    with zipfile.ZipFile(wheel) as archive:
        for name, pin in sorted(PIP_METADATA_SOURCES.items()):
            require(
                type(pin) is tuple
                and len(pin) == 2
                and type(pin[0]) is int
                and pin[0] > 0
                and type(pin[1]) is str
                and re.fullmatch(r"[a-f0-9]{64}", pin[1]) is not None,
                "exact publisher metadata source pin shape",
            )
            info = archive.getinfo(name)
            require(info.file_size == pin[0], "exact publisher metadata source size")
            raw = archive.read(info)
            require(digest(raw) == pin[1], "exact publisher metadata source digest")
            rows[name] = pin
    return rows


def metadata_package_set(distributions, expected, site, make_details):
    """Same publisher package-details projection, with an exact owned metadata roster."""
    require(type(expected) is dict and 0 < len(expected) <= 68, "bounded installed metadata expected roster")
    package_set = {}
    for dist in distributions:
        name = dist.canonical_name
        require(
            name in expected
            and name not in package_set
            and type(dist.raw_version) is str
            and dist.raw_version == expected[name]
            and str(dist.version) == expected[name],
            "exact installed metadata name and version",
        )
        require(
            type(dist.info_location) is str and dist.location == str(site) and dist.installed_location == str(site),
            "exact installed metadata directory",
        )
        info = Path(dist.info_location)
        require(
            info.parent == site
            and info.resolve(strict=True) == info
            and info.is_dir()
            and info.name.endswith(".dist-info"),
            "exact installed metadata dir-info role",
        )
        dependencies = list(dist.iter_dependencies())
        require(len(dependencies) <= 4096 and bool(dist.read_text("WHEEL")), "installed metadata requirements and tags")
        package_set[name] = make_details(dist.version, dependencies)
    require(set(package_set) == set(expected), "complete installed metadata exact package roster")
    return package_set


def metadata_site_admission(site, expected_count):
    """Refuse legacy filesystem forwarding before publisher metadata enumeration."""
    require(
        site.resolve(strict=True) == site
        and site.is_dir()
        and type(expected_count) is int
        and 0 < expected_count <= 68,
        "exact owned metadata site",
    )
    entries = tuple(site.iterdir())
    require(
        0 < len(entries) <= 4096
        and all(
            path.resolve(strict=True) == path
            and not path.is_symlink()
            and not path.name.casefold().endswith((".egg-link", ".egg-info", ".egg"))
            for path in entries
        ),
        "no legacy editable or egg metadata forwarding",
    )
    require(
        sum(path.name.endswith(".dist-info") and path.is_dir() for path in entries) == expected_count,
        "exact immediate installed dist-info count",
    )


def publisher_metadata_check(site, wheel, subjects):
    """Use unmodified publisher pip metadata/check APIs; candidate site is not an import path."""
    before = tuple(sys.path)
    require(
        all(
            type(value) is str and Path(value).is_absolute() and not Path(value).resolve().is_relative_to(site)
            for value in before
        ),
        "candidate site absent from every import path",
    )
    expected = {name: row["version"] for name, row in subjects["candidates"].items()}
    require(len(expected) == 67, "exact selected installed metadata candidates")
    metadata_site_admission(site, len(expected))
    sources = metadata_source_pins(wheel)
    finish = metadata_only_guard(site)
    try:
        from pip._internal.metadata import get_environment
        from pip._internal.operations.check import PackageDetails, check_package_set, check_unsupported
        from pip._internal.utils.compatibility_tags import get_supported

        for module, name in (
            ("pip._internal.metadata", "pip/_internal/metadata/__init__.py"),
            ("pip._internal.operations.check", "pip/_internal/operations/check.py"),
            ("pip._internal.utils.compatibility_tags", "pip/_internal/utils/compatibility_tags.py"),
        ):
            require(same_file(sys.modules[module].__spec__.origin, wheel / name), "exact publisher API origin")
        environment = get_environment([str(site)])
        require(
            type(environment).__module__ == "pip._internal.metadata.importlib._envs"
            and same_file(
                sys.modules[type(environment).__module__].__spec__.origin,
                wheel / "pip/_internal/metadata/importlib/_envs.py",
            ),
            "exact stock CP314 publisher importlib metadata backend",
        )
        distributions = tuple(environment.iter_installed_distributions(local_only=False, skip=()))
        require(len(distributions) == 67, "exact actual selected metadata count")
        package_set = metadata_package_set(distributions, expected, site, PackageDetails)
        missing, conflicting = check_package_set(package_set)
        # Match the original stock CheckCommand unsupported pass's default installed-distribution scope.
        tags = get_supported()
        candidates = tuple(environment.iter_installed_distributions())
        require(
            len(candidates) == 67
            and 0 < len(tags) <= 4096
            and metadata_package_set(candidates, expected, site, PackageDetails) == package_set,
            "same exact installed metadata and actual tag scope",
        )
        unsupported = tuple(check_unsupported(candidates, tags))
        require(
            set(missing) <= set(expected)
            and set(conflicting) <= set(expected)
            and all(dist.canonical_name in expected for dist in unsupported),
            "only actual selected metadata check results",
        )
        counts = {
            "selected": len(package_set),
            "missing": sum(len(values) for values in missing.values()),
            "conflicting": sum(len(values) for values in conflicting.values()),
            "unsupported": len(unsupported),
            "tags": len(tags),
        }
        metadata_site_admission(site, len(expected))
        require(
            tuple(sys.path) == before and metadata_source_pins(wheel) == sources,
            "publisher metadata input path and source closure",
        )
    finally:
        finish()
    return {
        "state": "ACTUAL_PIP_METADATA_CHECK",
        "mode": "pip-check",
        "method": PIP_METADATA_METHOD,
        "metadata_counts": counts,
    }


def child_mode(mode, target, work):
    """One exact offline original child in the new empty isolated venv, no general pip interface."""
    actual_target(target, work)
    require(
        Path(sys.prefix).resolve(strict=True) == (work / "venv").resolve(strict=True)
        and Path.cwd() == work / "cwd"
        and os.environ.get("PIP_CONFIG_FILE") == os.devnull,
        "child empty venv and owned environment",
    )
    data = recipe()
    stdlib = verify_stdlib(data)
    wheel = bootstrap_path(data, work)
    subjects, _ = document(work / "candidates.json")
    require(
        subjects["target"] == target and subjects["schema"] == "flitz-semgrep-security3-target-candidates/1",
        "child exact candidate receipt",
    )
    if mode == "install":
        install_source_pins(wheel)
    denied = offline_audit(wheel, stdlib, mode in {"normal", "replay", "install"}, allow_install=mode == "install")
    try:
        install_pip_path(wheel)
        if mode == "preflight":
            graph = markers_and_graph(subjects, None)
        elif mode == "ordinary-graph":
            report, _ = document(work / "ordinary.json")
            graph = markers_and_graph(subjects, report)
        elif mode == "locked-graph":
            report, _ = document(work / "ordinary.json")
            replay, _ = document(work / "locked.json")
            graph = markers_and_graph(subjects, report, replay)
        elif mode == "installed-graph":
            report, _ = document(work / "installed.json")
            graph = markers_and_graph(subjects, report, installed_report=True)
        elif mode in {"normal", "replay", "install"}:
            from pip._internal.cli.main import cli

            require(
                same_file(sys.modules["pip._internal.cli.main"].__spec__.origin, wheel / "pip/_internal/cli/main.py"),
                "fixed bootstrap CLI source",
            )
            args = [
                "--isolated",
                "--disable-pip-version-check",
                "--no-input",
                "--no-cache-dir",
                "--require-virtualenv",
                "install",
                *([] if mode == "install" else ["--dry-run", "--ignore-installed"]),
                "--no-index",
                "--find-links",
                str(work / "wheelhouse"),
                "--only-binary=:all:",
                "--no-compile",
            ]
            if mode == "normal":
                args += ["--report", str(work / "ordinary.json"), data["root_requirement"]]
            else:
                report_name = "installed.json" if mode == "install" else "locked.json"
                args += ["--require-hashes", "--report", str(work / report_name), "-r", str(work / "selected.txt")]
            rc = cli(args)
            require(rc == 0, "genuine pip exit")
            graph = {"state": "ACTUAL_PIP_INSTALL" if mode == "install" else "ACTUAL_PIP_DRY_RUN", "mode": mode}
        elif mode == "pip-check":
            site = work / "venv/lib/python3.14/site-packages"
            require(site.resolve(strict=True) == site and site.is_dir(), "exact installed metadata location")
            graph = publisher_metadata_check(site, wheel, subjects)
        else:
            raise ValueError("fixed child mode")
    finally:
        receipt = audit_finished(denied, stdlib, data)
    graph["audit"] = receipt
    if mode in {"installed-graph", "pip-check"}:
        graph["candidate_install"] = "ALREADY_PRESENT_PRIVATE"
        graph["audit"]["candidate_install"] = "ALREADY_PRESENT_PRIVATE"
    if mode == "install":
        require(install_source_pins(wheel) is not None, "post install exact source")
        graph["audit"]["candidate_install"] = "ATTEMPTED_REQUIRES_CLOSURE"
        graph["audit"]["optional_renderer_denied"] = denied["renderer"]
    # Pip CLI writes ordinary tool output before this marker. Parent retains
    # complete actual stdout and only consumes the final canonical typed row.
    print("FLITZ_SECURITY3_CHILD " + json_bytes(graph).decode("ascii").rstrip("\n"), flush=True)
    return 0


def parse_child(raw):
    rows = raw.decode("utf-8", "strict").splitlines()
    markers = [line for line in rows if line.startswith("FLITZ_SECURITY3_CHILD ")]
    require(len(markers) == 1 and rows[-1] == markers[0], "exact child typed marker")
    return json.loads(markers[0].removeprefix("FLITZ_SECURITY3_CHILD "), object_pairs_hook=unique)


def empty_site(work, target):
    """Fresh venv without pip/site-package installation before and after the resolver."""
    venv = work / "venv"
    cfg = (venv / "pyvenv.cfg").read_text(encoding="utf-8")
    require("include-system-site-packages = false" in cfg.lower(), "venv isolation")
    site = venv / ("Lib/site-packages" if target == "windows" else "lib/python3.14/site-packages")
    require(site.is_dir() and not list(site.iterdir()) and not site.is_symlink(), "empty target site-packages")
    exe = venv / ("Scripts/python.exe" if target == "windows" else "bin/python")
    require(exe.is_file(), "actual target venv interpreter")
    return exe


def prepare_env(work):
    """Closed stock Linux offline child environment, unrelated provider variables omitted."""
    return {
        "PATH": "/usr/bin:/bin",
        "HOME": str(work / "home"),
        "TMPDIR": str(work / "tmp"),
        "LC_ALL": "C.UTF-8",
        "LANG": "C.UTF-8",
        "RUNNER_TEMP": str(work.parent),
        "LD_LIBRARY_PATH": STOCK_LD,
        "PIP_CONFIG_FILE": os.devnull,
    }


def install_source_pins(wheel):
    """Fixed stock ctypes and publisher pip source roles for the denied optional renderer."""
    ctypes_path = Path(sys.base_prefix) / "lib/python3.14/ctypes/__init__.py"
    read_fixed(ctypes_path, *CTYPES_PIN)
    data = {}
    with zipfile.ZipFile(wheel) as archive:
        for name, value in PIP_INSTALL_SOURCES.items():
            info = archive.getinfo(name)
            require(info.file_size == value[0], "exact install source extent")
            body = archive.read(info)
            require(digest(body) == value[1], "exact install source digest")
            data[name] = body
    return data


def projected_candidate(row):
    """Publisher-public scalar metadata only, exact prior genuine dry-run format."""
    result = {
        key: row[key]
        for key in (
            "name",
            "version",
            "filename",
            "bytes",
            "sha256",
            "metadata_sha256",
            "record_sha256",
            "regular_members",
            "directories",
            "expanded_bytes",
            "license_expression",
            "declared_license_files",
            "notice_roles",
        )
    }
    result["native_magic_count"] = len(row["native_magic_rows"])
    result["native_magic_roles_sha256"] = digest(json_bytes(row["native_magic_rows"]))
    return result


def lock_for_candidates(candidates):
    """Every candidate was selected in the actual 67-role target graph; no dependency omission."""
    require(len(candidates) == 67, "exact selected candidate count")
    return "".join(
        f"{name}=={row['version']} --hash=sha256:{row['sha256']}\n" for name, row in sorted(candidates.items())
    ).encode("ascii")


def install_member_path(name, role):
    """Map only the previously verified Semgrep purelib relocation; reject all startup hooks."""
    path = PurePosixPath(role)
    require(
        path.parts and role == path.as_posix() and not path.is_absolute() and ".." not in path.parts,
        "canonical previously admitted supplier role",
    )
    if path.parts[0].endswith(".data"):
        require(
            name == "semgrep"
            and path.parts[0] == NEW + ".data"
            and len(path.parts) >= 3
            and path.parts[1] == "purelib",
            "only exact declared purelib relocation",
        )
        path = PurePosixPath(*path.parts[2:])
    mapped = path.as_posix()
    require(
        not mapped.endswith((".pyc", "/INSTALLER", "/REQUESTED", "/direct_url.json"))
        and "__pycache__" not in path.parts,
        "no supplier generated or cached roles",
    )
    if mapped == OTEL_NESTED:
        require(name == "opentelemetry-instrumentation" and role == OTEL_NESTED, "only exact nested OTel role")
    else:
        require(
            not any(
                part.casefold().endswith(".pth")
                or part.casefold()
                in {
                    "sitecustomize.py",
                    "sitecustomize.pyc",
                    "sitecustomize",
                    "usercustomize.py",
                    "usercustomize.pyc",
                    "usercustomize",
                    "apport_python_hook.py",
                    "apport_python_hook.pyc",
                    "apport_python_hook",
                }
                for part in path.parts
            ),
            "no supplier startup hooks",
        )
    return mapped


def supplier_install_roles(candidates):
    """Exact relocated candidate file roles and declared script functions, no supplier imports."""
    roles, dist, scripts, natives = {}, {}, {}, {}
    expanded, directories, relocations = 0, 0, 0
    for name, row in sorted(candidates.items()):
        raw = read_fixed(Path(row["path"]), row["bytes"], row["sha256"])
        with zipfile.ZipFile(io.BytesIO(raw)) as archive:
            files, dirs = semantic_inventory(archive)
            records = [key for key in files if key.endswith(".dist-info/RECORD")]
            require(len(records) == 1, "one supplier RECORD")
            record = records[0]
            actual = whole_record(archive, files, record)
            require(
                len(actual) == row["regular_members"]
                and len(dirs) == row["directories"]
                and sum(value[0] for value in actual.values()) == row["expanded_bytes"],
                "same exact actual supplier extent",
            )
            expanded += sum(value[0] for value in actual.values())
            directories += len(dirs)
            for original, pin in actual.items():
                mapped = install_member_path(name, original)
                require(mapped.casefold() not in roles, "no cross-wheel install alias")
                if mapped != original:
                    relocations += 1
                if mapped == OTEL_NESTED:
                    require(
                        pin[:2] == (165, "98689cff4294d57d4da5905f2891c4e1d61b0dd43923c08e3e6ca4d1fc98b562"),
                        "exact previously admitted nested OTel role",
                    )
                roles[mapped.casefold()] = (mapped, name, pin, original == record)
            directory = record.removesuffix("/RECORD")
            dist[name] = directory
            ep = directory + "/entry_points.txt"
            if ep in files:
                require(files[ep][0].file_size <= 65536, "entry point source bound")
                config = configparser.ConfigParser(interpolation=None, strict=True)
                config.optionxform = str
                config.read_string(archive.read(ep).decode("utf-8", "strict"))
                require("gui_scripts" not in config, "no GUI scripts")
                if "console_scripts" in config:
                    for command, declaration in config["console_scripts"].items():
                        require(command in SCRIPTS and command not in scripts, "exact script name")
                        owner, module, func, extra = SCRIPTS[command]
                        require(
                            owner == name and declaration == module + ":" + func + extra, "exact script declaration"
                        )
                        scripts[command] = (name, module, func)
            for original, size, sha, magic in row["native_magic_rows"]:
                mapped = install_member_path(name, original)
                require(
                    magic == "ELF" and mapped not in natives and actual[original][:2] == (size, sha),
                    "exact native role, not executed",
                )
                natives[mapped] = [name, size, sha]
    require(
        len(roles) == 2751
        and expanded == 337865007
        and directories == 35
        and relocations == 187
        and len(dist) == 67
        and set(scripts) == set(SCRIPTS)
        and len(natives) == 40,
        "exact genuine target supplier roster",
    )
    types = {name.casefold(): name for name, _, _, _ in roles.values()}
    require(
        all(
            "/".join(name.split("/")[:n]).casefold() not in types
            for name in types.values()
            for n in range(1, len(name.split("/")))
        ),
        "no cross-wheel install file-prefix alias",
    )
    return {mapped: (name, pin, record) for mapped, name, pin, record in roles.values()}, dist, scripts, natives


def publisher_script_template(sources):
    """Extract the exact publisher script string from the inert pinned pip source AST."""
    tree = ast.parse(sources["pip/_internal/operations/install/wheel.py"])
    owners = [x for x in tree.body if isinstance(x, ast.ClassDef) and x.name == "PipScriptMaker"]
    require(len(owners) == 1, "script template owner")
    assignments = [
        item
        for item in owners[0].body
        if isinstance(item, ast.Assign)
        and len(item.targets) == 1
        and isinstance(item.targets[0], ast.Name)
        and item.targets[0].id == "script_template"
    ]
    require(len(assignments) == 1, "script template assignment")
    value = assignments[0].value
    require(
        isinstance(value, ast.Call)
        and isinstance(value.func, ast.Attribute)
        and isinstance(value.func.value, ast.Name)
        and value.func.value.id == "textwrap"
        and value.func.attr == "dedent"
        and len(value.args) == 1
        and not value.keywords
        and isinstance(value.args[0], ast.Constant)
        and type(value.args[0].value) is str,
        "exact script template literal",
    )
    return textwrap.dedent(value.args[0].value)


def generated_script(exe, template, module, func):
    """Ordinary fixed exact short POSIX shebang; no shell wrapper route."""
    path = str(exe).encode("ascii")
    require(len(path) + 3 <= 127 and b" " not in path, "exact short interpreter shebang")
    return (
        b"#!"
        + path
        + b"\n"
        + (template % {"module": module, "import_name": func.split(".")[0], "func": func}).encode("utf-8")
    )


INSTALL_CLOSURE_CODES = {
    "owned-directory",
    "sole-venv-alias",
    "canonical-directory",
    "walk-bound",
    "regular-role",
    "stock-venv-alias",
    "unique-owner",
    "file-roster",
    "directory-roster",
    "baseline-file",
    "execute-class",
    "record-extent",
    "payload-hash",
    "record-read",
    "record-shape",
    "record-ownership",
    "record-duplicate",
    "record-self",
    "record-hash",
    "record-complete",
    "native-body",
}


class InstallClosureHold(ValueError):
    """Fixed typed closure refusal; never a raw exception or an unknown private path."""

    def __init__(self, predicate, details):
        require(predicate in INSTALL_CLOSURE_CODES, "fixed installed closure predicate")
        self.predicate = predicate
        self.details = details
        super().__init__("installed closure refused")


def closure_need(ok, predicate, **details):
    if not ok:
        raise InstallClosureHold(predicate, details)


def name_digest(names):
    """Unknown path sets are never exposed, only count and canonical digest."""
    return digest(json_bytes(sorted(names)))


def known_role(key, owner, category):
    """Only a role from the already verified supplier/generated source map."""
    require(
        re.fullmatch(r"[a-z0-9-]+", owner)
        and category in {"record", "wheel-payload", "installer", "requested", "console-script"},
        "fixed expected installed owner/category",
    )
    result = {"role_sha256": digest(key.encode("utf-8")), "owner": owner, "category": category}
    path = PurePosixPath(key)
    if (
        len(key) <= 256
        and re.fullmatch(r"[A-Za-z0-9._+/-]+", key)
        and not path.is_absolute()
        and path.as_posix() == key
        and ".." not in path.parts
    ):
        result["role"] = key
    return result


def stable_regular(path):
    """Bounded same-handle streaming hash and mode for a private installed role."""
    pre = path.lstat()
    require(
        path.resolve(strict=True) == path
        and stat.S_ISREG(pre.st_mode)
        and pre.st_nlink == 1
        and pre.st_uid == os.geteuid()
        and not pre.st_mode & 0o7022
        and pre.st_size <= CAP,
        "owned regular installed role",
    )
    h = hashlib.sha256()
    size = 0
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        require(stamp(os.fstat(stream.fileno())) == stamp(pre), "installed opened role")
        while block := stream.read(MIB):
            size += len(block)
            require(size <= pre.st_size, "installed role extent")
            h.update(block)
        require(stamp(os.fstat(stream.fileno())) == stamp(pre), "installed held role")
    require(size == pre.st_size and stamp(path.lstat()) == stamp(pre), "installed stable role")
    return [size, h.hexdigest(), stat.S_IMODE(pre.st_mode)]


def venv_walk(venv):
    """Complete private venv roster; only stock relative lib64 alias permitted."""
    rows, dirs = {}, set()
    for current, children, names in os.walk(venv, followlinks=False):
        root = Path(current)
        info = root.lstat()
        closure_need(
            root.resolve(strict=True) == root
            and stat.S_ISDIR(info.st_mode)
            and info.st_uid == os.geteuid()
            and not info.st_mode & 0o022,
            "owned-directory",
            path_sha256=digest(root.relative_to(venv).as_posix().encode("utf-8")),
        )
        dirs.add(root.relative_to(venv).as_posix())
        for child in list(children):
            path = root / child
            if path.is_symlink():
                closure_need(
                    path == venv / "lib64" and os.readlink(path) == "lib" and path.resolve(strict=True) == venv / "lib",
                    "sole-venv-alias",
                    path_sha256=digest(path.relative_to(venv).as_posix().encode("utf-8")),
                )
                children.remove(child)
            else:
                closure_need(
                    path.resolve(strict=True) == path and path.is_dir(),
                    "canonical-directory",
                    path_sha256=digest(path.relative_to(venv).as_posix().encode("utf-8")),
                )
        for name in names:
            path = root / name
            key = path.relative_to(venv).as_posix()
            closure_need(
                key not in rows and len(rows) < 10000 and len(dirs) < 10000,
                "walk-bound",
                observed_files=len(rows),
                observed_dirs=len(dirs),
            )
            try:
                rows[key] = stable_regular(path)
            except (OSError, ValueError):
                raise InstallClosureHold("regular-role", {"path_sha256": digest(key.encode("utf-8"))}) from None
    closure_need((venv / "lib64").is_symlink(), "stock-venv-alias")
    return rows, dirs


def expected_install_execute_class(pin, regenerated_record):
    """Pip regenerates RECORD with generated metadata permissions, never executable."""
    require(type(regenerated_record) is bool, "exact generated RECORD role flag")
    return not regenerated_record and bool(pin[2] & 0o111)


def installed_inventory(venv, exe, baseline, baseline_dirs, supplier, dist, scripts, natives, template):
    """Whole installed payload, regenerated RECORDs, launcher text and native role hashes."""
    files, dirs = venv_walk(venv)
    site_rel = "lib/python3.14/site-packages"
    site = venv / site_rel
    expected, owned = {}, {}

    def add(key, name, pin, executable, category):
        closure_need(key not in expected and key not in baseline, "unique-owner", **known_role(key, name, category))
        expected[key] = (name, pin, executable, category)
        owned.setdefault(name, []).append(key)

    for rel, (name, pin, record) in supplier.items():
        add(
            site_rel + "/" + rel,
            name,
            None if record else pin[:2],
            expected_install_execute_class(pin, record),
            "record" if record else "wheel-payload",
        )
    for name, directory in dist.items():
        add(site_rel + "/" + directory + "/INSTALLER", name, (4, digest(b"pip\n")), False, "installer")
        add(site_rel + "/" + directory + "/REQUESTED", name, (0, digest(b"")), False, "requested")
    for command, (name, module, func) in scripts.items():
        raw = generated_script(exe, template, module, func)
        add("bin/" + command, name, (len(raw), digest(raw)), True, "console-script")
    wanted = set(baseline) | set(expected)
    missing = wanted - set(files)
    extra = set(files) - wanted
    closure_need(
        len(expected) == 2901 and len(owned) == 67 and not missing and not extra,
        "file-roster",
        expected_files=len(expected),
        baseline_files=len(baseline),
        observed_files=len(files),
        owners=len(owned),
        missing_count=len(missing),
        extra_count=len(extra),
        missing_names_sha256=name_digest(missing),
        extra_names_sha256=name_digest(extra),
    )
    allowed_dirs = set(baseline_dirs)
    for key in expected:
        allowed_dirs.update(path.as_posix() for path in PurePosixPath(key).parents)
    closure_need(
        dirs == allowed_dirs,
        "directory-roster",
        expected_dirs=len(allowed_dirs),
        observed_dirs=len(dirs),
        missing_count=len(allowed_dirs - dirs),
        extra_count=len(dirs - allowed_dirs),
        missing_names_sha256=name_digest(allowed_dirs - dirs),
        extra_names_sha256=name_digest(dirs - allowed_dirs),
    )
    for key, prior in baseline.items():
        closure_need(files[key] == prior, "baseline-file", path_sha256=digest(key.encode("utf-8")))
    for key, (owner, pin, executable, category) in expected.items():
        actual = files[key]
        role = known_role(key, owner, category)
        closure_need(
            bool(actual[2] & 0o111) == executable,
            "execute-class",
            expected_executable=executable,
            observed_executable=bool(actual[2] & 0o111),
            **role,
        )
        if pin is None:
            closure_need(
                category == "record" and 0 < actual[0] <= 16 * MIB, "record-extent", observed_extent=actual[0], **role
            )
        else:
            closure_need(
                actual[:2] == list(pin),
                "payload-hash",
                expected_extent=pin[0],
                observed_extent=actual[0],
                expected_sha256=pin[1],
                observed_sha256=actual[1],
                **role,
            )
    seen = set()
    for name, directory in dist.items():
        rec = site_rel + "/" + directory + "/RECORD"
        role = known_role(rec, name, "record")
        try:
            raw = read_fixed(venv / rec, *files[rec][:2])
            rows = list(csv.reader(io.StringIO(raw.decode("utf-8"), newline=""), strict=True))
        except (OSError, ValueError, UnicodeError, csv.Error):
            raise InstallClosureHold("record-read", role) from None
        relative = {os.path.relpath(venv / key, site): key for key in owned[name]}
        closure_need(
            len(rows) == len(relative) and all(len(row) == 3 for row in rows),
            "record-shape",
            expected_rows=len(relative),
            observed_rows=len(rows),
            **role,
        )
        actual_names = {row[0] for row in rows}
        closure_need(
            actual_names == set(relative),
            "record-ownership",
            expected_rows=len(relative),
            observed_rows=len(actual_names),
            missing_count=len(set(relative) - actual_names),
            extra_count=len(actual_names - set(relative)),
            missing_names_sha256=name_digest(set(relative) - actual_names),
            extra_names_sha256=name_digest(actual_names - set(relative)),
            **role,
        )
        for rel, hash_field, extent in rows:
            key = relative[rel]
            closure_need(key not in seen, "record-duplicate", **known_role(key, name, expected[key][3]))
            seen.add(key)
            if key == rec:
                closure_need((hash_field, extent) == ("", ""), "record-self", **role)
            else:
                size, sha, _ = files[key]
                token = base64.urlsafe_b64encode(bytes.fromhex(sha)).rstrip(b"=").decode("ascii")
                closure_need(
                    (hash_field, extent) == ("sha256=" + token, str(size)),
                    "record-hash",
                    **known_role(key, name, expected[key][3]),
                )
    closure_need(seen == set(expected), "record-complete", expected_files=len(expected), observed_files=len(seen))
    for rel, (owner, size, sha) in natives.items():
        key = site_rel + "/" + rel
        closure_need(files[key][:2] == [size, sha], "native-body", **known_role(key, owner, "wheel-payload"))
    return {key: [expected[key][0], expected[key][3], files[key]] for key in sorted(expected)}


def install_qualified(work, host, data, before_stdlib, before_proxies, pool, root_pin, candidates, derivation):
    """Distinct install gate based on actual qualified target; no repeated dry-run or scanner."""
    phase = "prior-target-binding"
    attempted = False
    try:
        require(
            digest(json_bytes([projected_candidate(row) for _, row in sorted(candidates.items())])) == PRIOR_CANDIDATES
            and digest(json_bytes(derivation)) == PRIOR_DERIVATION,
            "prior actual publisher candidate binding",
        )
        lock = lock_for_candidates(candidates)
        require(digest(lock) == PRIOR_LOCK, "prior actual selected hash lock")
        write_exclusive(work / "selected.txt", lock)
        wheel = bootstrap_path(data, work)
        sources = install_source_pins(wheel)
        template = publisher_script_template(sources)
        supplier, dist, scripts, natives = supplier_install_roles(candidates)
        phase = "install-venv"
        env = prepare_env(work)
        py_args = ["-I", "-B", "-S", "-X", "pycache_prefix=" + str(work / "cache")]
        records = []
        _, row = run_bounded(
            [sys.executable, *py_args, "-m", "venv", "--without-pip", "--copies", str(work / "venv")],
            work,
            env,
            "venv",
        )
        records.append(row)
        exe = empty_site(work, "linux")
        venv = work / "venv"
        baseline, baseline_dirs = venv_walk(venv)
        actor = Path(__file__).resolve(strict=True)

        def observed(mode):
            raw, row = run_bounded(
                [str(exe), *py_args, str(actor), "--child", mode, "--target", "linux", "--work", str(work)],
                work,
                env,
                mode,
                timeout=300,
            )
            records.append(row)
            if mode == "pip-check":
                try:
                    return parse_child(raw), raw
                except (ValueError, UnicodeError, KeyError, TypeError, IndexError):
                    raise PipCheckHold(pip_check_failure("child-marker", row, raw, b"", actor)) from None
            return parse_child(raw), raw

        phase = "install"
        attempted = True
        result, output = observed("install")
        require(
            result["state"] == "ACTUAL_PIP_INSTALL" and b"Successfully installed " in output, "actual locked install"
        )
        phase = "installed-file-closure"
        installed = installed_inventory(venv, exe, baseline, baseline_dirs, supplier, dist, scripts, natives, template)
        phase = "actual-install-graph"
        report, report_pin = document(work / "installed.json")
        graph, _ = observed("installed-graph")
        require(
            graph["state"] == "COMPLETE_TARGET_INSTALL_GRAPH"
            and len(report["install"]) == 67
            and digest(json_bytes({key: graph[key] for key in ("selected", "unselected", "edges")})) == PRIOR_GRAPH,
            "actual installed report exact prior complete graph",
        )
        phase = "pip-check"
        check, check_raw = observed("pip-check")
        counts = check.get("metadata_counts") if type(check) is dict else None
        counts_valid = type(counts) is dict and set(counts) == {
            "selected",
            "missing",
            "conflicting",
            "unsupported",
            "tags",
        }
        counts_valid = counts_valid and all(type(value) is int and 0 <= value <= 262144 for value in counts.values())
        if not (
            type(check) is dict
            and check.get("state") == "ACTUAL_PIP_METADATA_CHECK"
            and check.get("method") == PIP_METADATA_METHOD
            and counts_valid
            and counts["selected"] == 67
            and counts["missing"] == counts["conflicting"] == counts["unsupported"] == 0
            and 0 < counts["tags"] <= 4096
        ):
            row = pip_check_failure("child-result", records[-1], check_raw, b"", actor)
            if counts_valid:
                row["metadata_counts"] = counts
            raise PipCheckHold(row)
        phase = "install-post-custody"
        require(
            installed_inventory(venv, exe, baseline, baseline_dirs, supplier, dist, scripts, natives, template)
            == installed
            and supplier_install_roles(candidates) == (supplier, dist, scripts, natives)
            and document(work / "installed.json") == (report, report_pin)
            and read_fixed(work / "selected.txt", len(lock), PRIOR_LOCK) == lock
            and install_source_pins(bootstrap_path(data, work)) == sources
            and recipe() == data
            and target_pool(data, "linux") == pool
            and verify_stdlib(data) == before_stdlib
            and admit_proxy_snapshot() == before_proxies
            and not list((work / "cache").iterdir()),
            "post exact installed and input closure",
        )
        remaining_bytes, remaining_roles = CAP, 25000
        for name, row in candidates.items():
            require(
                wheel_receipt(
                    Path(row["path"]),
                    name,
                    root_pin if name == "semgrep" else pool[name],
                    remaining_bytes,
                    remaining_roles,
                )
                == row,
                "actual install wheel post",
            )
            remaining_bytes -= row["expanded_bytes"]
            remaining_roles -= row["regular_members"]
        receipt = {
            "schema": "FLITZ_SECURITY3_PRIVATE_INSTALL_R1",
            "status": "OBSERVED_PRIVATE_INSTALL_CLOSURE",
            "host": host,
            "prior_head": PRIOR_TARGET_HEAD,
            "prior_typed_receipt_sha256": PRIOR_TARGET_RECEIPT,
            "lock_sha256": PRIOR_LOCK,
            "graph_sha256": PRIOR_GRAPH,
            "candidates_sha256": PRIOR_CANDIDATES,
            "selected": 67,
            "edges": 122,
            "installed_files": len(installed),
            "generated_records": len(dist),
            "scripts": len(scripts),
            "native_roles": len(natives),
            "installed_roles_sha256": digest(json_bytes(installed)),
            "install_report": report_pin,
            "commands": records,
            "pip_check": "PUBLISHER_METADATA_API_PASS",
            "pip_metadata_method": PIP_METADATA_METHOD,
            "pip_metadata_counts": counts,
            "candidate_import": "NO",
            "candidate_install": "PRIVATE_CLOSURE_OBSERVED",
            "native_runtime": "UNASSESSED",
            "scanner": "NO",
            "production_activation": "NO",
            "distribution": "NO",
            "windows_ordinary_resolution": "HELD_NOT_EXECUTED",
            "install_audit": result["audit"],
        }
        write_exclusive(work / "private-installed-roles.json", json_bytes(installed))
        print("FLITZ_SECURITY3_PRIVATE_INSTALL " + json_bytes(receipt).decode("ascii").rstrip("\n"), flush=True)
        return 0
    except PipCheckHold as error:
        require(phase == "pip-check" and attempted, "typed pip-check scope")
        raw = json_bytes(error.row)
        require(len(raw) <= 4096, "bounded typed pip-check diagnostic")
        print("FLITZ_SECURITY3_PIP_CHECK_HOLD " + raw.decode("ascii").rstrip("\n"), flush=True)
        return 78
    except InstallClosureHold as error:
        row = {
            "schema": "FLITZ_SECURITY3_INSTALL_CLOSURE_HOLD_R1",
            "phase": phase,
            "predicate": error.predicate,
            "details": error.details,
            "install_attempted": attempted,
            "scanner": "NO",
            "production": "NO",
        }
        raw = json_bytes(row)
        require(len(raw) <= 4096, "bounded typed install closure diagnostic")
        print("FLITZ_SECURITY3_INSTALL_CLOSURE_HOLD " + raw.decode("ascii").rstrip("\n"), flush=True)
        return 78
    except (OSError, ValueError, UnicodeError, KeyError, TypeError, IndexError, subprocess.SubprocessError) as error:
        print(
            "FLITZ_SECURITY3_PRIVATE_INSTALL_HOLD phase="
            + phase
            + " type="
            + type(error).__name__
            + " install_attempted="
            + ("YES" if attempted else "NO")
            + " scanner=NO production=NO",
            flush=True,
        )
        return 78


def qualify(target, work, *, install=False):
    """One target: exact inert wheels, actual ordinary local resolver, exact selected hash replay."""
    phase = "host"
    try:
        host = hosted_gate(target, work)
        require({p.name for p in work.iterdir()} == {"cache"}, "fresh actor work roster")
        data = recipe()
        before_stdlib = verify_stdlib(data)
        before_proxies = admit_proxy_snapshot()
        pool = target_pool(data, target)
        for name in ("bootstrap", "wheelhouse", "cwd", "home", "tmp"):
            (work / name).mkdir()
        phase = "publisher-bootstrap"
        bootstrap = data["bootstrap"]
        write_exclusive(work / "bootstrap" / bootstrap["filename"], qualified_source_download(bootstrap))
        bootstrap_path(data, work)
        phase = "publisher-semgrep"
        semgrep, derivation = build(target, work / "wheelhouse")
        pin = data["wheels"][target]
        root_pin = {
            "version": data["version"],
            "filename": pin["derived_filename"],
            "bytes": pin["derived_bytes"],
            "sha256": pin["derived_sha256"],
            "metadata_sha256": pin["derived_metadata_sha256"],
        }
        candidates = {"semgrep": wheel_receipt(semgrep, "semgrep", root_pin)}
        remaining_bytes = CAP - candidates["semgrep"]["expanded_bytes"]
        remaining_roles = 25000 - candidates["semgrep"]["regular_members"]
        phase = "publisher-dependencies"
        for name, row in sorted(pool.items()):
            path = work / "wheelhouse" / row["filename"]
            write_exclusive(path, qualified_source_download(row))
            candidate = wheel_receipt(path, name, row, remaining_bytes, remaining_roles)
            candidates[name] = candidate
            remaining_bytes -= candidate["expanded_bytes"]
            remaining_roles -= candidate["regular_members"]
        require(
            len(candidates) == 67
            and sum(row["expanded_bytes"] for row in candidates.values()) <= CAP
            and sum(row["regular_members"] for row in candidates.values()) <= 25000
            and {p.name for p in (work / "wheelhouse").iterdir()} == {row["filename"] for row in candidates.values()},
            "closed actual target wheelhouse bounds",
        )
        subjects = {"schema": "flitz-semgrep-security3-target-candidates/1", "target": target, "candidates": candidates}
        write_exclusive(work / "candidates.json", json_bytes(subjects))
        if install:
            return install_qualified(
                work, host, data, before_stdlib, before_proxies, pool, root_pin, candidates, derivation
            )
        phase = "target-venv"
        env = prepare_env(work)
        py_args = ["-I", "-B", "-S", "-X", "pycache_prefix=" + str(work / "cache")]
        records = []
        _, row = run_bounded(
            [sys.executable, *py_args, "-m", "venv", "--without-pip", str(work / "venv")], work, env, "venv"
        )
        records.append(row)
        exe = empty_site(work, target)
        actor = Path(__file__).resolve(strict=True)

        def observed(mode):
            raw, r = run_bounded(
                [str(exe), *py_args, str(actor), "--child", mode, "--target", target, "--work", str(work)],
                work,
                env,
                mode,
            )
            records.append(r)
            return parse_child(raw)

        phase = "metadata-target-preflight"
        pre = observed("preflight")
        require(
            pre["state"] == "COMPLETE_TARGET_PREFLIGHT" and pre["count"] == len(candidates) and pre["direct_urls"] == 0,
            "target metadata graph preflight",
        )
        phase = "ordinary-resolver"
        normal = observed("normal")
        require(
            normal["state"] == "ACTUAL_PIP_DRY_RUN" and normal["mode"] == "normal", "actual target ordinary dry-run"
        )
        ordinary = observed("ordinary-graph")
        require(ordinary["state"] == "COMPLETE_TARGET_ORDINARY", "ordinary complete graph")
        lock = "".join(f"{r['name']}=={r['version']} --hash=sha256:{r['sha256']}\n" for r in ordinary["selected"])
        write_exclusive(work / "selected.txt", lock.encode("ascii"))
        phase = "selected-hash-replay"
        replay = observed("replay")
        require(replay["state"] == "ACTUAL_PIP_DRY_RUN" and replay["mode"] == "replay", "actual target hash replay")
        graph = observed("locked-graph")
        require(
            graph["state"] == "COMPLETE_TARGET_HASH_REPLAY"
            and graph["selected"] == ordinary["selected"]
            and graph["edges"] == ordinary["edges"]
            and graph["unselected"] == ordinary["unselected"],
            "same ordinary and replay complete graph",
        )
        phase = "post-custody"
        empty_site(work, target)
        require(
            recipe() == data
            and target_pool(data, target) == pool
            and verify_stdlib(data) == before_stdlib
            and admit_proxy_snapshot() == before_proxies
            and not list((work / "cache").iterdir()),
            "source, ordinary route and no-write cache post",
        )
        remaining_bytes, remaining_roles = CAP, 25000
        for name, row in candidates.items():
            require(
                wheel_receipt(
                    Path(row["path"]),
                    name,
                    root_pin if name == "semgrep" else pool[name],
                    remaining_bytes,
                    remaining_roles,
                )
                == row,
                "actual target wheel post",
            )
            remaining_bytes -= row["expanded_bytes"]
            remaining_roles -= row["regular_members"]
        bootstrap_path(data, work)
        normal_report, normal_pin = document(work / "ordinary.json")
        replay_report, replay_pin = document(work / "locked.json")
        require(
            len(normal_report["install"]) == len(replay_report["install"]) == len(graph["selected"]),
            "actual report counts",
        )
        # Only publisher-public package metadata scalar roles, not private file
        # paths, raw reports, source excerpts, environment values or binaries.
        summary_roles = []
        for _, row in sorted(candidates.items()):
            summary_roles.append(
                {
                    k: row[k]
                    for k in (
                        "name",
                        "version",
                        "filename",
                        "bytes",
                        "sha256",
                        "metadata_sha256",
                        "record_sha256",
                        "regular_members",
                        "directories",
                        "expanded_bytes",
                        "license_expression",
                        "declared_license_files",
                    )
                }
            )
            summary_roles[-1]["notice_roles"] = row["notice_roles"]
            summary_roles[-1]["native_magic_count"] = len(row["native_magic_rows"])
            summary_roles[-1]["native_magic_roles_sha256"] = digest(json_bytes(row["native_magic_rows"]))
        summary = {
            "schema": "FLITZ_SECURITY3_TARGET_QUALIFICATION_R1",
            "status": "OBSERVED_TARGET_RESOLUTION_ONLY",
            "host": host,
            "derived": derivation,
            "candidates": summary_roles,
            "selected": graph["selected"],
            "unselected": graph["unselected"],
            "edges": graph["edges"],
            "ordinary_report": normal_pin,
            "locked_report": replay_pin,
            "selected_lock_sha256": digest(lock.encode("ascii")),
            "commands": records,
            "rights": "TARGET_PACKAGE_RIGHTS_UNASSESSED",
            "candidate_import": "NO",
            "candidate_install": "NO",
            "scanner": "NO",
            "production_activation": "NO",
            "windows_ordinary_resolution": "HELD_NOT_EXECUTED",
            "windows_owner_native": "UNASSESSED",
        }
        raw = json_bytes(summary)
        require(len(raw) <= 256 * 1024, "public typed receipt bound")
        write_exclusive(work / "qualification.json", raw)
        # One bounded summary and one independently digestible record per role or
        # graph edge. No public raw artifact or transport. Order is deterministic.
        print(
            "FLITZ_SECURITY3_TARGET "
            + json_bytes({k: v for k, v in summary.items() if k not in {"candidates", "selected", "edges"}})
            .decode("ascii")
            .rstrip("\n")
        )
        for key in ("candidates", "selected", "edges"):
            for row in summary[key]:
                print("FLITZ_SECURITY3_" + key.upper() + " " + json_bytes(row).decode("ascii").rstrip("\n"))
        print(
            "FLITZ_SECURITY3_TARGET_COMPLETE "
            + json_bytes(
                {
                    "candidate_count": len(candidates),
                    "selected_count": len(graph["selected"]),
                    "edge_count": len(graph["edges"]),
                    "typed_receipt_sha256": digest(raw),
                    "scope": "DEPENDENCY_DRY_RUN_ONLY_NO_INSTALL_NO_SCANNER_RIGHTS_UNASSESSED",
                }
            )
            .decode("ascii")
            .rstrip("\n"),
            flush=True,
        )
        return 0
    except (OSError, ValueError, UnicodeError, KeyError, TypeError, IndexError, subprocess.SubprocessError) as error:
        print(
            "FLITZ_SECURITY3_TARGET_HOLD phase="
            + phase
            + " type="
            + type(error).__name__
            + " installed=NO scanner=NO production=NO",
            flush=True,
        )
        return 78


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=("linux",), required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument(
        "--child",
        choices=(
            "preflight",
            "normal",
            "ordinary-graph",
            "replay",
            "locked-graph",
            "install",
            "installed-graph",
            "pip-check",
        ),
    )
    parser.add_argument("--install-qualified", action="store_true")
    args = parser.parse_args()
    if args.child:
        require(not args.install_qualified, "distinct child/outer modes")
        return child_mode(args.child, args.target, args.work)
    return qualify(args.target, args.work, install=args.install_qualified)


if __name__ == "__main__":
    raise SystemExit(main())
