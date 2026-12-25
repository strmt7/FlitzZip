"""Apply the exact Pillow 13.0.0 security backport to a private source overlay.

No download, package import, wheel build, installation, or scanner disposition.
The full verified sdist and unmodified source remain distinct input roles.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
import stat
import tarfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
RECIPE = ROOT / "third_party/upstream/pillow/13.0.0/backport.json"
RECIPE_PIN = (4637, "3f6d48d234c02b55f2499eeec87f05718d0becfbf8b35a5373db9d34256eb687")
SOURCE_BYTES = 47_058_631
MAX_TOTAL = 73_001_167
SOURCE_ROOT = "pillow-13.0.0"


def require(condition: bool) -> None:
    if not condition:
        raise ValueError("Pillow security backport source admission failed")


def content_pin(body: bytes) -> dict:
    return {"bytes": len(body), "sha256": hashlib.sha256(body).hexdigest()}


def expected_content_pin(identity: dict) -> dict:
    # The immutable recipe retains expected Git IDs as source provenance.
    # Admission relies on complete extent and SHA-256, not a Git object hash.
    require(
        type(identity) is dict
        and set(identity) == {"bytes", "sha256", "git"}
        and type(identity["bytes"]) is int
        and identity["bytes"] >= 0
        and type(identity["sha256"]) is str
        and len(identity["sha256"]) == 64
        and all(c in "0123456789abcdef" for c in identity["sha256"])
        and type(identity["git"]) is str
        and len(identity["git"]) == 40
        and all(c in "0123456789abcdef" for c in identity["git"])
    )
    return {"bytes": identity["bytes"], "sha256": identity["sha256"]}


def unique(items):
    result = {}
    for key, value in items:
        require(key not in result)
        result[key] = value
    return result


def stamp(info):
    return (info.st_dev, info.st_ino, info.st_size, info.st_mode, info.st_nlink, info.st_mtime_ns, info.st_ctime_ns)


def read_regular(path: Path, maximum: int) -> bytes:
    initial = path.lstat()
    require(
        path.is_absolute()
        and path.resolve(strict=True) == path
        and not path.is_symlink()
        and stat.S_ISREG(initial.st_mode)
        and initial.st_nlink == 1
        and 0 <= initial.st_size <= maximum
    )
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags)
    with os.fdopen(fd, "rb") as stream:
        require(stamp(os.fstat(stream.fileno())) == stamp(initial))
        body = stream.read(initial.st_size + 1)
        require(len(body) == initial.st_size and stamp(os.fstat(stream.fileno())) == stamp(initial))
    require(stamp(path.lstat()) == stamp(initial) and path.resolve(strict=True) == path)
    return body


def recipe() -> dict:
    # Git checkout may canonically render this JSON as CRLF. Admit only exact
    # whole-file conversion back to the independently pinned LF source.
    body = read_regular(RECIPE, 32 * 1024)
    canonical = body.replace(b"\r\n", b"\n")
    require(body in (canonical, canonical.replace(b"\n", b"\r\n")))
    require((len(canonical), hashlib.sha256(canonical).hexdigest()) == RECIPE_PIN)
    value = json.loads(canonical, object_pairs_hook=unique)
    require(
        value["schema"] == 1
        and value["upstreamVersion"] == "13.0.0"
        and value["localVersion"] == "13.0.0+flitzzip.security1"
        and value["source"]["bytes"] == SOURCE_BYTES
        and value["source"]["uncompressedBytes"] == MAX_TOTAL
        and [row["path"] for row in value["changes"]]
        == ["src/_imagingmath.c", "Tests/test_imagemath_lambda_eval.py", "src/PIL/_version.py"]
    )
    return value


def apply_edit(body: bytes, old: bytes, new: bytes) -> bytes:
    require(type(body) is bytes and type(old) is bytes and type(new) is bytes)
    require(bool(old) and bool(new) and old != new and body.count(old) == 1)
    result = body.replace(old, new)
    require(result.count(new) == 1 and result.replace(new, old) == body)
    return result


def archive_name(name: str) -> str:
    require(
        type(name) is str
        and 0 < len(name) <= 4096
        and "\0" not in name
        and not name.startswith("/")
        and all(part not in ("", ".", "..") for part in name.split("/"))
        and (name == SOURCE_ROOT or name.startswith(SOURCE_ROOT + "/"))
    )
    return name.removeprefix(SOURCE_ROOT + "/")


def source_overlay(data: bytes, plan: dict) -> dict[str, bytes]:
    source = plan["source"]
    require(
        type(data) is bytes
        and len(data) == SOURCE_BYTES == source["bytes"]
        and hashlib.sha256(data).hexdigest() == source["sha256"]
        and hashlib.blake2b(data, digest_size=32).hexdigest() == source["blake2b256"]
    )
    wanted = {row["path"]: row["old"] for row in plan["changes"]}
    wanted["LICENSE"] = plan["license"]
    selected = {}
    seen = set()
    files = directories = total = 0
    # Inert streaming inventory, never tarfile.extract/extractall or code load.
    with tarfile.open(fileobj=io.BytesIO(data), mode="r|gz") as archive:
        for member in archive:
            require(len(seen) < 4096 and member.name not in seen)
            name = archive_name(member.name)
            seen.add(member.name)
            if member.isdir():
                require(member.size == 0)
                directories += 1
                continue
            require(member.isfile() and 0 <= member.size <= MAX_TOTAL - total)
            files += 1
            total += member.size
            if name in wanted:
                stream = archive.extractfile(member)
                require(stream is not None)
                with stream:
                    body = stream.read(member.size + 1)
                require(len(body) == member.size and content_pin(body) == expected_content_pin(wanted[name]))
                selected[name] = body
    require(
        files == source["regularFiles"]
        and directories == source["directories"]
        and total == source["uncompressedBytes"]
        and set(selected) == set(wanted)
    )
    output = {"LICENSE": selected["LICENSE"]}
    for row in plan["changes"]:
        name = row["path"]
        result = apply_edit(selected[name], row["oldText"].encode("utf-8"), row["newText"].encode("utf-8"))
        require(content_pin(result) == expected_content_pin(row["next"]))
        output[name] = result
    return output


def write_exclusive(path: Path, body: bytes) -> None:
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags, 0o600)
    with os.fdopen(fd, "wb") as stream:
        require(stream.write(body) == len(body))


def write_overlay(output: Path, roles: dict[str, bytes], plan: dict) -> None:
    require(output.is_absolute() and output.parent.resolve(strict=True) == output.parent)
    require(output.parent.is_dir() and not output.parent.is_symlink() and not output.exists())
    require(not output.is_symlink())
    require(json.dumps(plan, sort_keys=True) == json.dumps(recipe(), sort_keys=True))
    expected = {"LICENSE": plan["license"], **{row["path"]: row["next"] for row in plan["changes"]}}
    require(
        set(roles) == set(expected)
        and all(
            type(body) is bytes and content_pin(body) == expected_content_pin(expected[name])
            for name, body in roles.items()
        )
    )
    output.mkdir(mode=0o700)
    for name, body in sorted(roles.items()):
        relative = PurePosixPath(name)
        require(not relative.is_absolute() and all(part not in ("", ".", "..") for part in relative.parts))
        path = output.joinpath(*relative.parts)
        path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
        require(path.parent.resolve(strict=True) == path.parent)
        write_exclusive(path, body)
        require(read_regular(path, len(body)) == body)
    # This final receipt marks the complete private overlay only. An incomplete
    # attempt leaves its separate private directory and is never overwritten.
    receipt = {
        "schema": 2,
        "state": "SOURCE_OVERLAY_ONLY",
        "upstreamVersion": plan["upstreamVersion"],
        "localVersion": plan["localVersion"],
        "sourceSHA256": plan["source"]["sha256"],
        "fixCommit": plan["fixCommit"],
        "roles": {
            name: {**content_pin(body), "expectedGit": expected[name]["git"]} for name, body in sorted(roles.items())
        },
        "nativeGitRecomputed": False,
        "wheel": False,
        "installation": False,
        "advisoryClosure": False,
    }
    encoded = (json.dumps(receipt, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    write_exclusive(output / "source-overlay.json", encoded)
    require(read_regular(output / "source-overlay.json", len(encoded)) == encoded)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        plan = recipe()
        before = read_regular(args.archive, SOURCE_BYTES)
        output = source_overlay(before, plan)
        require(read_regular(args.archive, SOURCE_BYTES) == before)
        write_overlay(args.output, output, plan)
        require(recipe() == plan and read_regular(args.archive, SOURCE_BYTES) == before)
    except (OSError, ValueError, KeyError, TypeError, tarfile.TarError):
        print("PILLOW_SECURITY_BACKPORT state=HOLD wheel=NO installation=NO advisory_closure=NO")
        return 78
    print("PILLOW_SECURITY_BACKPORT state=SOURCE_OVERLAY_ONLY roles=4 wheel=NO installation=NO advisory_closure=NO")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
