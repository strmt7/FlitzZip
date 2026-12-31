"""Portable, content-based native build inputs; no host paths or Git acceptance claims."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import stat
import subprocess
import threading
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
INPUT_ROOTS = ("src", "tests", "third_party", "cmake", "resources/app", "resources/brand", "resources/licenses")
INPUT_FILES = (
    "CMakeLists.txt",
    "include/flitz/commerce/store_entitlement_gate.hpp",
    "include/flitz/commerce/store_feature_policy.hpp",
    "include/flitz/commerce/store_provider_owner_model.hpp",
    "include/flitz/commerce/store_entitlement_adapter_r0.hpp",
    "include/flitz/commerce/store_product_operation_policy_r0.hpp",
    "LICENSE",
    "LICENSES/AGPL-3.0-historical-root.txt",
    "tools/build.ps1",
    "tools/compile_hip_object.ps1",
    "tools/hip_architecture.ps1",
    "tools/rocm_toolchain.ps1",
    "tools/rocm-sdk-lock.json",
    "tools/process_environment.ps1",
    "tools/cmake_toolchain.ps1",
    "tools/cmake-toolchain.sha256",
    "tools/build_parallelism.ps1",
    "tools/local_resources.ps1",
    "tools/version.ps1",
    "tools/generate_brand_logo_header.ps1",
    "tools/flitzzip_brand_logo.psm1",
    "tools/generate_license_notices_header.ps1",
    "tools/native_build_provenance.py",
    "tools/native_build_receipt.py",
    "tools/vendor_imports.py",
    "tools/json_input.py",
    ".gitattributes",
    ".gitignore",
    "tools/lz4_git_source_receipt.py",
    "tools/research/structured_codec_tests.cpp",
    "tools/research/structured_policy.cpp",
    "tools/research/numeric_transform_tests.cpp",
    "tools/research/numeric_decimal_tests.cpp",
    "tools/research/literal_columns_tests.cpp",
    "tools/research/palette_codec_tests.cpp",
    "tools/research/marker_codec_tests.cpp",
    "tools/research/scratch_archive.cpp",
    "tools/research/structured_codec_tests.hpp",
    "tools/research/scratch_archive.hpp",
    "tools/research/classic_wim_reference/wim_ingress.hpp",
    "tools/research/classic_wim_reference/wim_legacy_sha1.hpp",
)
MAX_INPUT_COUNT = 20000
MAX_INPUT_BYTES = 8 * 1024**3


# Purpose: Produce stable, path-free metadata bytes without nonfinite numbers.
# Inputs: JSON-compatible provenance metadata.
# Outputs: Canonical ASCII JSON or a serialization error.
def canonical(value: object) -> bytes:
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False).encode("ascii")


# Purpose: Contain an input below the checkout and reject links at every component.
# Inputs: Checkout root and canonical repository-relative POSIX filename.
# Outputs: Existing regular file; rejects traversal, aliases, links and missing files.
def input_path(root: Path, name: str) -> Path:
    relative = PurePosixPath(name)
    if not name or relative.is_absolute() or relative.as_posix() != name or "\\" in name or ":" in name:
        raise ValueError("native input must be a canonical repository-relative path")
    if any(part in (".", "..", ".git") for part in relative.parts):
        raise ValueError("native input path contains a forbidden component")
    selected = root.resolve(strict=True)
    for part in relative.parts:
        selected /= part
        info = selected.lstat()
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError("native input links are not accepted")
    if not selected.is_file() or selected.stat().st_size > MAX_INPUT_BYTES:
        raise ValueError("native input must be a bounded regular file")
    return selected


# Purpose: Hash bounded file contents without loading archives into memory.
# Inputs: A validated regular input file.
# Outputs: SHA-256 digest; rejects concurrent size or timestamp changes during reading.
def file_digest(path: Path) -> str:
    before = path.stat()
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    after = path.stat()
    if (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
        raise ValueError("native input changed while hashing")
    return digest.hexdigest()


# Purpose: Bound Git inventory output before buffering it and disable optional helper hooks for this invocation.
# Inputs: Checkout root; the fixed native input projection.
# Outputs: At most four MiB of inventory within thirty seconds; raises on command, output or timeout failure.
def git_inventory(root: Path) -> bytes:
    command = [
        "git",
        "-c",
        "core.fsmonitor=false",
        "-c",
        "core.untrackedCache=false",
        "-C",
        str(root),
        "ls-files",
        "-z",
        "--cached",
        "--others",
        "--exclude-standard",
        "--",
        *INPUT_ROOTS,
        *INPUT_FILES,
    ]
    expired = threading.Event()
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
        # Purpose: End owned Git on deadline. Inputs: Owner/event. Outputs: Marks timeout and kills the process.
        def expire() -> None:
            expired.set()
            process.kill()

        timer = threading.Timer(30, expire)
        timer.start()
        output = bytearray()
        try:
            while block := process.stdout.read(8192):
                if len(output) + len(block) > 4 * 1024 * 1024:
                    raise ValueError("native input inventory exceeds its metadata bound")
                output.extend(block)
            code = process.wait(timeout=5)
            if expired.is_set():
                raise TimeoutError("native input inventory exceeded thirty seconds")
            if code:
                cause = output[-1000:].decode("utf-8", errors="replace")
                raise ValueError(f"Git native inventory failed ({code}): {cause}")
            return bytes(output)
        finally:
            timer.cancel()
            if process.poll() is None:
                process.kill()
            process.wait(timeout=5)
            timer.join()


# Purpose: Inventory actual native build files, including nonignored uncommitted additions.
# Inputs: Git checkout root; fixed native source/resource/tool projection.
# Outputs: Sorted unique relative filenames; bounded Git errors and invalid inventories fail closed.
def native_input_names(root: Path) -> list[str]:
    names = sorted(set(git_inventory(root).decode("utf-8", errors="strict").rstrip("\0").split("\0")))
    if not names or len(names) > MAX_INPUT_COUNT or "CMakeLists.txt" not in names:
        raise ValueError("native input inventory is incomplete or too large")
    return names


# A build-provenance resource limit, not a Flitz product path restriction.
# Keep the root and all ancestors owned until the final name rejoin.
MAX_OWNED_CAPTURE_COMPONENTS = 256


def _owner_open(path, flags, *, dir_fd=None):
    return os.open(path, flags, dir_fd=dir_fd)


def _owner_stat(path, *, dir_fd=None):
    return os.stat(path, dir_fd=dir_fd, follow_symlinks=False)


def _owner_fstat(fd):
    return os.fstat(fd)


def _owner_read(fd, count):
    return os.read(fd, count)


def _owner_close(fd):
    return os.close(fd)


def _owner_platform():
    flags = (
        getattr(os, "O_NOFOLLOW", None),
        getattr(os, "O_DIRECTORY", None),
        getattr(os, "O_NONBLOCK", None),
        getattr(os, "O_CLOEXEC", None),
    )
    if (
        os.open not in os.supports_dir_fd
        or os.stat not in os.supports_dir_fd
        or os.stat not in os.supports_follow_symlinks
        or type(getattr(os, "O_RDONLY", None)) is not int
        or os.O_RDONLY != 0
        or any(type(flag) is not int or flag <= 0 for flag in flags)
    ):
        raise ValueError("native input owner platform unqualified")


def _owner_components(name):
    relative = PurePosixPath(name)
    if (
        not name
        or not relative.parts
        or relative.is_absolute()
        or relative.as_posix() != name
        or "\\" in name
        or ":" in name
    ):
        raise ValueError("native input must be a canonical repository-relative path")
    if any(part in (".", "..", ".git") for part in relative.parts):
        raise ValueError("native input path contains a forbidden component")
    if len(relative.parts) > MAX_OWNED_CAPTURE_COMPONENTS:
        raise ValueError("native input owner depth exceeds 256 components")
    return relative.parts


def _owner_directory_mark(info):
    return info.st_dev, info.st_ino, stat.S_IFMT(info.st_mode)


def _owner_file_mark(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_nlink,
        info.st_uid,
        info.st_gid,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def _owner_ordinary_directory(info, reason):
    if stat.S_ISLNK(info.st_mode):
        raise ValueError("native input links are not accepted")
    if not stat.S_ISDIR(info.st_mode) or info.st_ino <= 0:
        raise ValueError(reason)
    return _owner_directory_mark(info)


def _owner_regular_file(info):
    if stat.S_ISLNK(info.st_mode):
        raise ValueError("native input links are not accepted")
    if not stat.S_ISREG(info.st_mode) or info.st_ino <= 0 or info.st_nlink <= 0:
        raise ValueError("native input final owner is not a regular file")
    if not 0 <= info.st_size <= MAX_INPUT_BYTES:
        raise ValueError("native input must be a bounded regular file")
    return _owner_file_mark(info)


def _owner_volume(info, device):
    if info.st_dev != device:
        raise ValueError("native input owner volume changed")


def _owner_admit_fd(path, flags, owned, *, dir_fd=None, root_fd=None):
    # A failed open returns no owner. Never guess a descriptor or retry a close.
    fd = _owner_open(path, flags, dir_fd=dir_fd)
    if type(fd) is not int or fd < 0 or fd in owned or fd == root_fd:
        raise RuntimeError("native input owner admission unknown")
    owned.append(fd)
    if os.get_inheritable(fd) is not False:
        raise RuntimeError("native input owner is inheritable")
    return fd


def _owner_retire(owned):
    failure = None
    while owned:
        fd = owned.pop()
        try:
            if _owner_close(fd) is not None:
                raise RuntimeError("unexpected close result")
        except BaseException as error:
            if failure is None:
                failure = error
    if failure is not None:
        raise RuntimeError("native input owner retirement unknown") from failure


def _owner_root_rejoin(path, fd, mark, reason):
    try:
        if _owner_directory_mark(_owner_stat(path)) != mark or _owner_directory_mark(_owner_fstat(fd)) != mark:
            raise ValueError(reason)
    except OSError as error:
        raise ValueError(reason) from error


def _owner_name_rejoin(path, root_fd, root_mark, chain, name, fd, mark, reason):
    _owner_root_rejoin(path, root_fd, root_mark, reason)
    parent = root_fd
    try:
        for component, directory, directory_mark in chain:
            if (
                _owner_directory_mark(_owner_stat(component, dir_fd=parent)) != directory_mark
                or _owner_directory_mark(_owner_fstat(directory)) != directory_mark
            ):
                raise ValueError(reason)
            parent = directory
        if _owner_file_mark(_owner_stat(name, dir_fd=parent)) != mark or _owner_file_mark(_owner_fstat(fd)) != mark:
            raise ValueError(reason)
    except OSError as error:
        raise ValueError(reason) from error


def _owner_bounded_digest(fd, extent):
    digest = hashlib.sha256()
    remaining = extent
    while remaining:
        count = min(remaining, 1024 * 1024)
        block = _owner_read(fd, count)
        if type(block) is not bytes or len(block) > count:
            raise RuntimeError("native input owner read unknown")
        if not block:
            raise ValueError("native input ended before admitted extent")
        if len(block) != count:
            raise ValueError("native input short read")
        digest.update(block)
        remaining -= count
    extra = _owner_read(fd, 1)
    if type(extra) is not bytes or len(extra) > 1:
        raise RuntimeError("native input owner read unknown")
    if extra:
        raise ValueError("native input grew beyond admitted extent")
    return digest.hexdigest()


def _owner_capture_file(path, root_fd, root_mark, parts, flags):
    owned = []
    chain = []
    parent = root_fd
    try:
        for component in parts[:-1]:
            named = _owner_stat(component, dir_fd=parent)
            directory_mark = _owner_ordinary_directory(named, "native input component owner is not a directory")
            _owner_volume(named, root_mark[0])
            fd = _owner_admit_fd(component, flags | os.O_DIRECTORY, owned, dir_fd=parent, root_fd=root_fd)
            actual = _owner_fstat(fd)
            if _owner_ordinary_directory(actual, "native input component owner is not a directory") != directory_mark:
                raise ValueError("native input component owner identity changed")
            chain.append((component, fd, directory_mark))
            parent = fd
        name = parts[-1]
        named = _owner_stat(name, dir_fd=parent)
        mark = _owner_regular_file(named)
        _owner_volume(named, root_mark[0])
        fd = _owner_admit_fd(name, flags, owned, dir_fd=parent, root_fd=root_fd)
        actual = _owner_fstat(fd)
        if _owner_regular_file(actual) != mark:
            raise ValueError("native input final owner identity changed")
        _owner_name_rejoin(
            path, root_fd, root_mark, chain, name, fd, mark, "native input owner names changed before hashing"
        )
        digest = _owner_bounded_digest(fd, named.st_size)
        if _owner_file_mark(_owner_fstat(fd)) != mark:
            raise ValueError("native input changed while hashing")
        _owner_name_rejoin(
            path, root_fd, root_mark, chain, name, fd, mark, "native input owner names changed after hashing"
        )
        return digest
    finally:
        _owner_retire(owned)


def _capture_inputs_owned_posix(root):
    """Hash held POSIX owners, not reopened paths; no atomic multi-file or general ABA claim."""
    _owner_platform()
    path = root.resolve(strict=True)
    named = _owner_stat(path)
    root_mark = _owner_ordinary_directory(named, "native input root owner is not a directory")
    flags = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC
    owned = []
    try:
        fd = _owner_admit_fd(path, flags | os.O_DIRECTORY, owned)
        actual = _owner_fstat(fd)
        if _owner_ordinary_directory(actual, "native input root owner is not a directory") != root_mark:
            raise ValueError("native input root owner identity changed")
        rejoin_reason = "native input inventory changed during capture"
        _owner_root_rejoin(path, fd, root_mark, rejoin_reason)
        names = native_input_names(path)
        _owner_root_rejoin(path, fd, root_mark, rejoin_reason)
        # Preflight the complete inventory before opening any individual input.
        components = [_owner_components(name) for name in names]
        files = {
            name: _owner_capture_file(path, fd, root_mark, parts, flags)
            for name, parts in zip(names, components, strict=True)
        }
        _owner_root_rejoin(path, fd, root_mark, rejoin_reason)
        if native_input_names(path) != names:
            raise ValueError(rejoin_reason)
        _owner_root_rejoin(path, fd, root_mark, rejoin_reason)
        return files
    finally:
        _owner_retire(owned)


# Purpose: Bind a native source snapshot to content rather than a checkout commit.
# Inputs: Root of a Git checkout, including current staged and unstaged native inputs.
# Outputs: Portable file hashes and canonical manifest digest; documents and caches are excluded.
def capture_inputs(root: Path) -> dict:
    if os.name == "posix":
        files = _capture_inputs_owned_posix(root)
    elif os.name == "nt":
        names = native_input_names(root)
        files = {name: file_digest(input_path(root, name)) for name in names}
        if native_input_names(root) != names:
            raise ValueError("native input inventory changed during capture")
    else:
        raise ValueError("native input owner platform unqualified")
    return {
        "schema_version": 1,
        "projection": "native-invocation-inputs-v1",
        "files": files,
        "inputs_sha256": hashlib.sha256(canonical(files)).hexdigest(),
    }


# Purpose: Expose the shared snapshot to native PowerShell build and benchmark tools.
# Inputs: Optional checkout root; no compiler execution or installed software mutation.
# Outputs: One JSON snapshot on stdout; failure returns an actionable exception.
def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    arguments = parser.parse_args()
    print(canonical(capture_inputs(arguments.root)).decode("ascii"))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
