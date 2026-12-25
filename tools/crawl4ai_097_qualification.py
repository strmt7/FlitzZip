"""Offline source-only qualification for a prospective Crawl4AI 0.9.7 revision.

The active 0.9.5 launcher and lock remain unchanged. This module never downloads,
builds, installs, imports the crawler, opens a browser, or contacts a paid API.
It admits only the exact publisher archive and previously double-built wheel,
then prepares the exact reviewed portable source delta in a fresh owned tree.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
import stat
import tarfile
import zipfile
from pathlib import Path, PurePosixPath

from tools import python_wheel as packaging

ROOT = Path(__file__).resolve().parent.parent
SOURCE_ROOT = ROOT / "third_party/upstream/crawl4ai/0.9.7"
OPENER = ROOT / "tools/crawl4ai_download_opener.py"
PUBLISHER = (623274, "ed392f4e3295b9f966d1b1e64a6d71b576c40fa2efd25d535c71ef417347714d")
WHEEL = (2038284, "040ad7678365b3703f9ab39fd2b44dd9b7fcfcd22b761a93fad0f30b9e1dfd8e")
WHEEL_NAME = "crawl4ai-0.9.7+flitzzip.portable3-py3-none-any.whl"
LICENSE = (9998, "193fe32704bee15cd74f5153e569cdf830e26445e19798a55daee32da40758aa")


def recipe() -> dict:
    """Purpose: Admit original source. Inputs: Pinned recipe/archive. Outputs: Verified build recipe or refusal."""
    data = packaging.read_recipe(SOURCE_ROOT / "build.json")
    if (
        set(data)
        != {
            "schema",
            "project",
            "upstream_version",
            "version",
            "source",
            "source_bytes",
            "source_date_epoch",
            "source_url",
        }
        or type(data.get("schema")) is not int
        or data["schema"] != 1
        or data.get("project") != "crawl4ai"
        or data.get("upstream_version") != "0.9.7"
        or data.get("version") != "0.9.7+flitzzip.portable3"
        or data.get("source") != "crawl4ai-0.9.7.tar.gz"
        or type(data.get("source_bytes")) is not int
        or data["source_bytes"] != 623274
        or data.get("source_date_epoch") != 1798113424
        or data.get("source_url")
        != "https://files.pythonhosted.org/packages/85/1f/4aab8f72eca4f715599a29e8577c2b184a5da41dc5c9878930dcda1c8094/crawl4ai-0.9.7.tar.gz"
    ):
        raise ValueError("Unsupported Crawl4AI source build recipe")
    if (
        packaging.expected_digest(SOURCE_ROOT / (data["source"] + ".sha256")) != PUBLISHER[1]
        or packaging.expected_digest(SOURCE_ROOT / "crawl4ai-wheel.sha256") != WHEEL[1]
    ):
        raise ValueError("Crawl4AI qualification archive/wheel digest drift")
    return data


def stable_exact(path: Path, expected: tuple[int, str]) -> bytes:
    """Read an exact ordinary external file from one stable non-followed handle."""
    if not path.is_absolute() or path.resolve(strict=True) != path or path.is_symlink() or path.is_junction():
        raise ValueError("Crawl4AI qualification input must be canonical")
    pre = path.lstat()

    def identity(info):
        return (info.st_dev, info.st_ino, info.st_mode, info.st_nlink, info.st_size, info.st_mtime_ns, info.st_ctime_ns)

    if not stat.S_ISREG(pre.st_mode) or pre.st_nlink != 1 or pre.st_size != expected[0]:
        raise ValueError("Crawl4AI qualification input extent")
    with os.fdopen(
        os.open(path, os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)), "rb"
    ) as stream:
        if identity(os.fstat(stream.fileno())) != identity(pre):
            raise ValueError("Crawl4AI qualification opened input drift")
        raw = stream.read(pre.st_size + 1)
        if identity(os.fstat(stream.fileno())) != identity(pre):
            raise ValueError("Crawl4AI qualification held input drift")
    if (
        identity(path.lstat()) != identity(pre)
        or len(raw) != expected[0]
        or hashlib.sha256(raw).hexdigest() != expected[1]
    ):
        raise ValueError("Crawl4AI qualification exact digest or identity")
    return raw


def extract_source(archive: bytes, destination: Path) -> Path:
    """Purpose: Extract owned bounded regular source. Inputs: Verified tar/destination. Outputs: Source tree."""
    if destination.exists() or destination.is_symlink():
        raise ValueError("Crawl4AI source destination must be new and unredirected")
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as source:
        entries: list[tarfile.TarInfo] = []
        total = 0
        for item in source:
            total += item.size
            if item.size < 0 or len(entries) >= 2000 or total > packaging.MAX_SOURCE_BYTES or len(item.name) > 4096:
                raise ValueError("Crawl4AI source exceeds its reviewed extent")
            entries.append(item)
        seen = {}
        # Validate the complete archive before publishing any member to the owned tree.
        for item in entries:
            path = PurePosixPath(item.name)
            if (
                path.is_absolute()
                or not path.parts
                or path.parts[0] != "crawl4ai-0.9.7"
                or item.name.rstrip("/") != path.as_posix()
                or ".." in path.parts
                or "\\" in item.name
                or ":" in item.name
                or "\0" in item.name
                or not (item.isfile() or item.isdir())
                or any(part.rstrip(" .") != part for part in path.parts)
                or (len(path.parts) == 1 and not item.isdir())
                or path.as_posix().casefold() in seen
            ):
                raise ValueError("Unsafe or duplicate Crawl4AI source member")
            seen[path.as_posix().casefold()] = item.isdir()
        for name in seen:
            parts = name.split("/")
            if any(not seen.get("/".join(parts[:index]), True) for index in range(1, len(parts))):
                raise ValueError("Crawl4AI source file-prefix collision")
        destination.mkdir(mode=0o700)
        for item in entries:
            target = destination.joinpath(*PurePosixPath(item.name).parts[1:])
            if item.isdir():
                target.mkdir(parents=True, exist_ok=True)
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                with source.extractfile(item) as stream:
                    body = stream.read(item.size + 1)
                if len(body) != item.size:
                    raise ValueError("Crawl4AI source member extent mismatch")
                with target.open("xb") as stream:
                    if stream.write(body) != len(body):
                        raise ValueError("Crawl4AI source write incomplete")
    return destination


def patched_strategy(original: str) -> str:
    """Purpose: Bind the repaired boundary. Inputs: Original strategy text. Outputs: Modified source or refusal."""
    previous = "    return os.open(path, flags | os.O_NOFOLLOW)"
    basename = '    safe_name = os.path.basename(filename or "")'
    if original.count(previous) != 1 or original.count(basename) != 1:
        raise ValueError("Upstream download opener changed; repair requires renewed review")
    repaired = original.replace(
        previous,
        "    # FlitzZip portable source repair: preserve no-follow checks on Windows.\n"
        "    from .flitzzip_download import open_download\n"
        "    return open_download(path, flags)",
    )
    repaired = repaired.replace(
        basename,
        basename + "\n    # Validate before normalization or Python's console I/O selection.\n"
        "    from .flitzzip_download import validate_download_name\n"
        "    validate_download_name(safe_name)",
    )
    contracts = (
        (
            '    """Resolve a download destination confined to ``downloads_path``.',
            '    """Purpose: Confine and admit downloads. Inputs: Root/remote name. Outputs: Safe path or refusal.\n\n'
            "    Resolve a download destination confined to ``downloads_path``.",
        ),
        (
            '    """Opener for ``open``/``aiofiles.open`` that refuses to follow a symlink at',
            '    """Purpose: Open without following links. Inputs: Admitted path/flags. Outputs: Owned descriptor.\n\n'
            "    Opener for ``open``/``aiofiles.open`` that refuses to follow a symlink at",
        ),
    )
    for old, new in contracts:
        if repaired.count(old) != 1:
            raise ValueError("Upstream download contract changed; repair requires renewed review")
        repaired = repaired.replace(old, new)
    return repaired


def patched_version(original: str, version: str) -> str:
    """Purpose: Identify the modified package. Inputs: Original version text/identity. Outputs: Source or refusal."""
    if original.count('__version__ = "0.9.7"') != 1:
        raise ValueError("Upstream Crawl4AI version changed")
    return original.replace('__version__ = "0.9.7"', f'__version__ = "{version}"')


def repair_source(source: Path, data: dict) -> None:
    """Purpose: Repair the actual download boundary. Inputs: Owned exact source/recipe. Outputs: Identified source."""
    strategy = source / "crawl4ai/async_crawler_strategy.py"
    version = source / "crawl4ai/__version__.py"
    repaired_strategy = patched_strategy(strategy.read_text(encoding="utf-8"))
    repaired_version = patched_version(version.read_text(encoding="utf-8"), data["version"])
    config = source / "pyproject.toml"
    contents = config.read_text(encoding="utf-8")
    if contents.count('license = "Apache-2.0"') != 1:
        raise ValueError("Upstream license packaging changed")
    notice = (
        "FlitzZip Crawl4AI development-tool source build\n\n"
        "Upstream: https://github.com/unclecode/crawl4ai/releases/tag/v0.9.7\n"
        f"Downstream version: {data['version']}\n"
        "Modified 25 October 2026: async_crawler_strategy.py delegates its download opener\n"
        "and pre-open filename validation to the included Apache-2.0 flitzzip_download.py.\n"
        "Reserved Windows basenames are rejected before path normalization and opening.\n"
        "Windows uses a native no-follow\n"
        "handle, validates it before truncation and transfers ownership to Python.\n"
        "POSIX retains O_NOFOLLOW. __version__.py and license packaging identify this build.\n"
        "Modified 26 October 2026: annotate optional handle ownership without changing I/O behavior.\n"
        "Rebased 25 December 2026 onto publisher 0.9.7; preserved the same portable opener repair.\n"
        "No browser, URL, robots, request, extraction or dependency rules were changed.\n"
        "This is a downstream build, not a published Crawl4AI release.\n\n"
        "This product includes software developed by UncleCode (https://x.com/unclecode)\n"
        "as part of the Crawl4AI project (https://github.com/unclecode/crawl4ai).\n"
    )
    (source / "FLITZZIP_BUILD_NOTICE.txt").write_text(notice, encoding="utf-8", newline="\n")
    strategy.write_text(repaired_strategy, encoding="utf-8", newline="\n")
    (source / "crawl4ai/flitzzip_download.py").write_text(
        OPENER.read_text(encoding="utf-8"), encoding="utf-8", newline="\n"
    )
    version.write_text(repaired_version, encoding="utf-8", newline="\n")
    config.write_text(
        contents.replace(
            'license = "Apache-2.0"', 'license = "Apache-2.0"\nlicense-files = ["LICENSE", "FLITZZIP_BUILD_NOTICE.txt"]'
        ),
        encoding="utf-8",
        newline="\n",
    )


def qualify(archive: Path, wheel: Path, output: Path) -> dict:
    """Observe exact source delta and previously built wheel payload without executing either."""
    data = recipe()
    if wheel.name not in (WHEEL_NAME, "a-" + WHEEL_NAME, "b-" + WHEEL_NAME):
        raise ValueError("Crawl4AI qualification wheel name")
    raw = stable_exact(archive, PUBLISHER)
    wheel_raw = stable_exact(wheel, WHEEL)
    license_raw = stable_exact(ROOT / "docs/licenses/Crawl4AI-0.9.7.txt", LICENSE)
    if (
        not output.is_absolute()
        or output.parent.resolve(strict=True) != output.parent
        or output.exists()
        or output.is_symlink()
        or output.is_junction()
        or output == ROOT
        or ROOT in output.parents
    ):
        raise ValueError("Crawl4AI qualification requires a fresh external output")
    source = extract_source(raw, output)
    before = {path.relative_to(source).as_posix(): path.read_bytes() for path in source.rglob("*") if path.is_file()}
    if len(before) != 192 or sum(map(len, before.values())) != 2684691 or before["LICENSE"] != license_raw:
        raise ValueError("Crawl4AI exact publisher source roster")
    repair_source(source, data)
    after = {path.relative_to(source).as_posix(): path.read_bytes() for path in source.rglob("*") if path.is_file()}
    changed = {"crawl4ai/async_crawler_strategy.py", "crawl4ai/__version__.py", "pyproject.toml"}
    added = {"crawl4ai/flitzzip_download.py", "FLITZZIP_BUILD_NOTICE.txt"}
    if (
        set(after) != set(before) | added
        or {name for name in before if before[name] != after[name]} != changed
        or after["LICENSE"] != license_raw
        or after["crawl4ai/flitzzip_download.py"] != OPENER.read_bytes()
    ):
        raise ValueError("Crawl4AI portable source delta mismatch")
    # The canonical wheel came from two actual independent private builds.
    # Compare every runtime member to the new source, no extraction/import.
    with zipfile.ZipFile(io.BytesIO(wheel_raw)) as bundle:
        names = bundle.namelist()
        runtime = {name for name in names if name.startswith("crawl4ai/")}
        expected = {name for name in after if name.startswith("crawl4ai/")}
        if len(names) != 94 or len(set(names)) != 94 or len(runtime) != 87 or runtime != expected:
            raise ValueError("Crawl4AI exact built wheel runtime roster")
        if any(bundle.read(name) != after[name] for name in runtime):
            raise ValueError("Crawl4AI wheel differs from actual repaired source")
    if stable_exact(archive, PUBLISHER) != raw or stable_exact(wheel, WHEEL) != wheel_raw:
        raise ValueError("Crawl4AI qualification original input changed")
    return {
        "publisher_files": len(before),
        "changed": sorted(changed),
        "added": sorted(added),
        "wheel_runtime_files": len(runtime),
        "wheel_sha256": WHEEL[1],
        "candidate_install": "NO",
        "production_activation": "NO",
        "network": "NO",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-archive", required=True, type=Path)
    parser.add_argument("--wheel", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    result = qualify(args.source_archive, args.wheel, args.output)
    print("FLITZ_CRAWL4AI097_SOURCE_QUALIFICATION " + json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
