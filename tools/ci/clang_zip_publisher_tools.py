"""Original ZIP-only bounded stock publisher input materialization. No tool execution here."""

from __future__ import annotations

import hashlib
import os
import platform
import resource
import shutil
import stat
import sys
import tarfile
import time
import urllib.request
from contextlib import contextmanager
from pathlib import PurePosixPath
from urllib.parse import urlsplit

MIB = 1024**2
GIB = 1024**3
LLVM_URL = "https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.8/LLVM-23.1.8-Linux-X64.tar.zst"
ARTIFACTS = {
    ("llvm", "linux"): (
        "23.1.8",
        LLVM_URL,
        1196156092,
        "d14d3b1a4aa77813d489e79ea27c9dd8f9d560f6be416ece307dffaf8e3a4c0b",
    ),
    ("cmake", "linux"): (
        "4.5.2",
        "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz",
        66999551,
        "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a",
    ),
}
EXACT = {
    ARTIFACTS[("llvm", "linux")][1]: ARTIFACTS[("llvm", "linux")][2:],
    ARTIFACTS[("cmake", "linux")][1]: ARTIFACTS[("cmake", "linux")][2:],
    LLVM_URL + ".jsonl": (10796, "ef3e55f5b900357a85d9bc39f62096d9079079573d32b7ae25dbfebbff7dae09"),
    "https://github.com/cli/cli/releases/download/v2.108.0/gh_2.108.0_linux_amd64.tar.gz": (
        15257291,
        "09e70fd99387e52be0194131aafbac111d3404970ccc0a936f77654bba5f691e",
    ),
}
MAX_ENTRIES = 100000
MAX_EXPANDED = 50 * GIB
MAX_MEMBER = 768 * MIB
MAX_SELECTED = 2 * GIB
WINDOW_LOG_MAX = 31
ALLOWED_REDIRECTS = {"github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"}


def need(ok):
    if not ok:
        raise ValueError("fixed ZIP publisher input admission")


class PublisherArchiveHold(ValueError):
    """Fixed original archive predicate only, never an input value."""


def archive_need(ok, label):
    if not ok:
        raise PublisherArchiveHold(label)


def hosted():
    need(sys.platform == "linux" and platform.machine() == "x86_64" and sys.version_info[:3] == (3, 15, 3))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    resource.setrlimit(resource.RLIMIT_AS, (4 * GIB, 4 * GIB))
    resource.setrlimit(resource.RLIMIT_CPU, (720, 720))


def archive_name(value):
    archive_need(type(value) is str, "archive-name-type")
    archive_need(0 < len(value) <= 4096, "archive-name-extent")
    archive_need(not value.startswith("/"), "archive-name-leading")
    archive_need(not any(ch in value for ch in ("\\", ":", "\x00", "\r", "\n")), "archive-name-forbidden")
    path = PurePosixPath(value)
    archive_need(not path.is_absolute(), "archive-name-relative")
    archive_need(".." not in path.parts, "archive-name-parent")
    return "/".join(path.parts)


def file_stamp(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_size,
        info.st_mode,
        info.st_nlink,
        info.st_uid,
        info.st_gid,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def exact_file(path, expected):
    need(path.resolve(strict=True) == path and not path.is_symlink())
    prior = path.lstat()
    need(stat.S_ISREG(prior.st_mode) and prior.st_nlink == 1 and prior.st_size == expected[0])
    count = 0
    digest = hashlib.sha256()
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
        need(file_stamp(os.fstat(stream.fileno())) == file_stamp(prior))
        while chunk := stream.read(MIB):
            count += len(chunk)
            need(count <= expected[0])
            digest.update(chunk)
        need(file_stamp(os.fstat(stream.fileno())) == file_stamp(prior))
    need(file_stamp(path.lstat()) == file_stamp(prior) and (count, digest.hexdigest()) == expected)


class NarrowRedirect(urllib.request.HTTPRedirectHandler):
    max_redirections = 4
    max_repeats = 1

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        parsed = urlsplit(newurl)
        need(
            parsed.scheme == "https"
            and parsed.hostname in ALLOWED_REDIRECTS
            and parsed.username is None
            and parsed.password is None
            and parsed.port in (None, 443)
        )
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def download_with_retry(url, path, size, sha):
    """Compatibility entry to the calibration caller; exactly one transfer, no retry/fallback."""
    need(EXACT.get(url) == (size, sha) and path.is_absolute() and path.parent.resolve(strict=True) == path.parent)
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NarrowRedirect())
    request = urllib.request.Request(url, headers={"User-Agent": "FlitzZip-publisher-qualification"})
    deadline = time.monotonic() + 300
    count = 0
    state = hashlib.sha256()
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
    with os.fdopen(os.open(path, flags, 0o600), "wb") as target, opener.open(request, timeout=30) as response:
        selected = urlsplit(response.geturl())
        need(selected.scheme == "https" and selected.hostname in ALLOWED_REDIRECTS and response.status == 200)
        declared = response.headers.get("Content-Length")
        need(declared is None or declared == str(size))
        while True:
            need(time.monotonic() < deadline)
            block = response.read(min(MIB, size - count + 1))
            need(time.monotonic() < deadline)
            if not block:
                break
            count += len(block)
            need(count <= size and target.write(block) == len(block))
            state.update(block)
    need((count, state.hexdigest()) == (size, sha))
    exact_file(path, (size, sha))
    return path, {"url": url, "bytes": count, "sha256": sha, "download_attempts": 1}


def copy_exact(source, target, size, mode):
    archive_need(0 <= size <= MAX_MEMBER, "copy-extent")
    archive_need(not mode & 0o7000, "copy-mode")
    target.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    archive_need(target.parent.resolve(strict=True) == target.parent, "copy-parent")
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
    with os.fdopen(os.open(target, flags, 0o700 if mode & 0o111 else 0o600), "wb") as output:
        remain = size
        while remain:
            part = source.read(min(remain, MIB))
            archive_need(part and len(part) <= remain, "copy-read")
            archive_need(output.write(part) == len(part), "copy-write")
            remain -= len(part)
        archive_need(source.read(1) == b"", "copy-tail")
        output.flush()
        archive_need(os.fstat(output.fileno()).st_size == size, "copy-output-extent")


class MeteredStream:
    def __init__(self, source, deadline):
        self.source = source
        self.deadline = deadline
        self.count = 0

    def read(self, size):
        need(type(size) is int and 0 <= size <= 4 * MIB and time.monotonic() < self.deadline)
        block = self.source.read(size)
        self.count += len(block)
        need(self.count <= MAX_EXPANDED and time.monotonic() < self.deadline)
        return block


@contextmanager
def archive_stream(path, kind, deadline):
    # The complete publisher digest is checked by the caller before either pass.
    import gzip

    from compression import zstd

    with path.open("rb") as compressed:
        prior = os.fstat(compressed.fileno())
        need(stat.S_ISREG(prior.st_mode) and prior.st_nlink == 1)
        if kind == "llvm":
            options = {zstd.DecompressionParameter.window_log_max: WINDOW_LOG_MAX}
            decoder = zstd.ZstdFile(compressed, "rb", options=options)
        else:
            need(kind == "cmake")
            decoder = gzip.GzipFile(fileobj=compressed, mode="rb")
        with decoder:
            meter = MeteredStream(decoder, deadline)
            with tarfile.open(fileobj=meter, mode="r|", stream=True) as tar:
                yield tar
            while meter.read(MIB):
                pass
        need(file_stamp(os.fstat(compressed.fileno())) == file_stamp(prior) == file_stamp(path.lstat()))


def role_kind(member):
    if member.isdir():
        return "dir"
    if member.isfile():
        return "file"
    if member.issym():
        return "sym"
    if member.islnk():
        return "hard"
    return "special"


def link_destination(name, link, kind):
    need(
        type(link) is str
        and 0 < len(link) <= 4096
        and not link.startswith("/")
        and not any(ch in link for ch in ("\\", ":", "\x00", "\r", "\n"))
    )
    initial = [] if kind == "hard" else list(PurePosixPath(name).parent.parts)
    for part in PurePosixPath(link).parts:
        if part == "..":
            need(initial)
            initial.pop()
        elif part != ".":
            initial.append(part)
    need(initial)
    return "/".join(initial)


def publisher_selection(entries, prefix, kind):
    # These are publisher archive roles, not a reconstruction of omitted source.
    selected = set()
    for name, row in entries.items():
        relative = PurePosixPath(name).parts[1:] if prefix else PurePosixPath(name).parts
        if not relative or row[0] == "dir":
            continue
        if kind == "cmake" or (
            relative[0] == "bin"
            and relative[-1] in {"clang", "clang++", "clang-23", "lld", "ld.lld"}
            or relative[0] in {"lib", "lib64"}
            and (".so" in relative[-1] or relative[1:2] == ("clang",))
            or relative[:2] == ("include", "c++")
        ):
            selected.add(name)
    pending = list(selected)
    while pending:
        name = pending.pop()
        kind_of, size, mode, link = entries[name]
        need(kind_of in {"file", "sym", "hard"} and 0 <= size <= MAX_MEMBER and not mode & 0o7000)
        if kind_of in {"sym", "hard"}:
            target = link_destination(name, link, kind_of)
            need(target in entries and (not prefix or target.startswith(prefix + "/")))
            if target not in selected:
                selected.add(target)
                pending.append(target)
    total = sum(entries[name][1] for name in selected if entries[name][0] == "file")
    need(selected and 0 < total <= (MAX_SELECTED if kind == "llvm" else 512 * MIB))
    return selected, total


def extract_tar(archive, destination, kind):
    expected = ARTIFACTS[(kind, "linux")][2:]
    exact_file(archive, expected)
    need(destination.is_absolute() and destination.parent.resolve(strict=True) == destination.parent)
    deadline = time.monotonic() + 600
    entries = {}
    expanded = 0
    with archive_stream(archive, kind, deadline) as tar:
        for member in tar:
            name = archive_name(member.name)
            if not name:
                continue
            need(name not in entries and len(entries) < MAX_ENTRIES and 0 <= member.size <= MAX_EXPANDED)
            entries[name] = (role_kind(member), member.size, member.mode, member.linkname)
            expanded += member.size
            need(expanded <= MAX_EXPANDED)
    top_names = {PurePosixPath(name).parts[0] for name in entries}
    prefix = next(iter(top_names)) if len(top_names) == 1 and not top_names & {"bin", "lib", "include", "share"} else ""
    selected, total = publisher_selection(entries, prefix, kind)
    need(shutil.disk_usage(destination.parent).free >= total + 4 * GIB and not os.path.lexists(destination))
    destination.mkdir(mode=0o700)
    delivered = set()
    with archive_stream(archive, kind, deadline) as tar:
        for member in tar:
            name = archive_name(member.name)
            if not name:
                continue
            need(name in entries and (role_kind(member), member.size, member.mode, member.linkname) == entries[name])
            if name in selected and entries[name][0] == "file":
                need(name not in delivered)
                source = tar.extractfile(member)
                need(source is not None)
                with source:
                    copy_exact(source, destination / name, member.size, member.mode)
                delivered.add(name)
    links = selected - delivered
    for _ in range(len(links) + 1):
        progress = set()
        for name in sorted(links):
            link_kind, _, _, raw_target = entries[name]
            need(link_kind in {"sym", "hard"})
            target_name = link_destination(name, raw_target, link_kind)
            if target_name not in delivered:
                continue
            target, path = destination / target_name, destination / name
            need(target.resolve(strict=True).is_relative_to(destination) and target.resolve().is_file())
            path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            need(path.parent.resolve(strict=True) == path.parent)
            if link_kind == "hard":
                need(not target.is_symlink())
                os.link(target, path, follow_symlinks=False)
            else:
                path.symlink_to(os.path.relpath(target, path.parent))
            progress.add(name)
        links -= progress
        delivered |= progress
        if not links:
            break
        need(progress)
    need(delivered == selected)
    exact_file(archive, expected)
    root = destination / prefix
    need(root.resolve(strict=True) == root and root.is_dir())
    return root, {
        "archive_entries": len(entries),
        "archive_expanded_bytes": expanded,
        "extracted_files": len(selected),
        "extracted_bytes": total,
        "package_prefix": prefix,
        "decoder_window_cap_bytes": 1 << WINDOW_LOG_MAX,
    }
