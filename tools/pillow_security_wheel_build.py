"""Build the exact local Pillow security backport, privately in the pinned publisher image.

This process is invoked only by the separately admitted hosted Docker runner.
It receives a read-only, SHA-256-closed input directory and runs with no network.
No publication, production lock update or advisory disposition is performed.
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
import shutil
import stat
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

INPUT = Path("/inputs")
WORK = Path("/work")
OUT = Path("/qualification")
STOCK_PYTHON = Path("/opt/python/cp314-cp314/bin/python")
SOURCE_NAME = "pillow-13.0.0.tar.gz"
BASELINE_NAME = "pillow-13.0.0-cp314-cp314-manylinux_2_27_x86_64.manylinux_2_28_x86_64.whl"
VERSION = "13.0.0+flitzzip.security1"
LOG_CAP = 32 * 1024 * 1024
PHASE = "preflight"
ARCHIVE_CAP = 768 * 1024 * 1024
WHEEL_CAP = 128 * 1024 * 1024
PATCH_BEFORE = (16988, "6408b160bacc969023a6d7e45cb7db8d248948ec59750e2c0ce41a359342877a")
PATCH_AFTER = (17620, "bebd832cbd68402c51e02e22d62e943498ab4dacce191a261a412d3f7c1e66e4")
OFFLINE_EDITS = [
    [
        "    local out_dir=$(fetch_unpack "
        "https://github.com/AOMediaCodec/libavif/archive/refs/tags/"
        "v$LIBAVIF_VERSION.tar.gz libavif-$LIBAVIF_VERSION.tar.gz)",
        "    local out_dir=$(fetch_unpack "
        "https://github.com/AOMediaCodec/libavif/archive/refs/tags/"
        "v$LIBAVIF_VERSION.tar.gz libavif-$LIBAVIF_VERSION.tar.gz)\n"
        "    # FlitzZip qualification: exact separately admitted offline source trees.\n"
        '    test -d "$out_dir/ext"\n'
        "    for dependency in aom dav1d libwebp libyuv; do\n"
        '        test ! -e "$out_dir/ext/$dependency"\n'
        '        cp -a "/work/nested/$dependency" "$out_dir/ext/$dependency"\n'
        "    done",
        1,
    ],
    [
        "            -DAVIF_LIBSHARPYUV=LOCAL \\\n",
        "            -DAVIF_LIBSHARPYUV=LOCAL \\\n"
        "            -DFETCHCONTENT_FULLY_DISCONNECTED=ON \\\n"
        '            -DFETCHCONTENT_SOURCE_DIR_LIBAOM="$PWD/ext/aom" \\\n',
        1,
    ],
    [
        "ARCHIVE_SDIR=pillow-depends-main",
        "ARCHIVE_SDIR=pillow-depends-main\n"
        "# Fixed admitted CP314 builder tools take precedence over a stock image Python.\n"
        'export PATH="$(dirname "$FLITZ_BUILDER_PYTHON"):$PATH"',
        1,
    ],
    [
        "    python3 -m pip install meson ninja",
        '    "$FLITZ_BUILDER_PYTHON" -m pip install --no-index --no-deps meson==1.12.1 ninja==1.13.2',
        2,
    ],
]
BUILDER_WHEELS = (
    "pip-26.3.1-py3-none-any.whl",
    "setuptools-84.2.1-py3-none-any.whl",
    "wheel-0.48.0-py3-none-any.whl",
    "packaging-26.4-py3-none-any.whl",
    "pybind11-3.1.0-py3-none-any.whl",
    "meson-1.12.1-py3-none-any.whl",
    "ninja-1.13.2-py3-none-manylinux2014_x86_64.manylinux_2_17_x86_64.whl",
)
REPO_ROLES = {
    "repo/tools/pillow_security_backport.py": (
        9854,
        "38a97f115d7ad4c5cb949d18bfb22ef920f58ec7bfd27d22e603fbf2afc37ec0",
    ),
    "repo/third_party/upstream/pillow/13.0.0/backport.json": (
        4637,
        "3f6d48d234c02b55f2499eeec87f05718d0becfbf8b35a5373db9d34256eb687",
    ),
}
EXPECTED_MODULES = {"pil", "tkinter", "freetype2", "littlecms2", "webp", "avif"}
EXPECTED_CODECS = {"jpg", "jpg_2000", "zlib", "libtiff"}
EXPECTED_FEATURES = {"raqm", "fribidi", "harfbuzz", "libjpeg_turbo", "zlib_ng", "xcb"}
RUNTIME_PROGRAM = r"""
import io
import json
from PIL import Image, ImageMath, features
import PIL

assert PIL.__version__ == "13.0.0+flitzzip.security1"
assert set(features.get_supported_modules()) == {"pil", "tkinter", "freetype2", "littlecms2", "webp", "avif"}
assert set(features.get_supported_codecs()) == {"jpg", "jpg_2000", "zlib", "libtiff"}
assert set(features.get_supported_features()) == {"raqm", "fribidi", "harfbuzz", "libjpeg_turbo", "zlib_ng", "xcb"}
versions = {name: features.version(name) for name in sorted(
    {"pil", "tkinter", "freetype2", "littlecms2", "webp", "avif", "jpg", "jpg_2000",
     "zlib", "libtiff", "raqm", "fribidi", "harfbuzz", "libjpeg_turbo", "zlib_ng", "xcb"}
)}
for key, expected in {
    "freetype2": "2.14.3", "littlecms2": "2.19.1", "webp": "1.6.0", "avif": "1.4.2",
    "jpg_2000": "2.5.4", "libjpeg_turbo": "3.2.0", "zlib_ng": "2.3.3",
    "harfbuzz": "14.5.0",
}.items():
    assert versions[key] == expected, (key, versions[key])
for x, y, div_value, mod_value in (
    (-(2**31), -1, -(2**31), 0), (-(2**31), 0, 0, 0), (-(2**31), 1, -(2**31), 0),
    (7, -3, -2, 1), (-7, 3, -2, -1), (7, 3, 2, 1), (-7, -3, 2, -1),
    (2**31 - 1, -1, -(2**31 - 1), 0), (0, -1, 0, 0),
):
    X = Image.new("I", (1, 1), x)
    Y = Image.new("I", (1, 1), y)
    assert ImageMath.lambda_eval(lambda args: args["X"] / args["Y"], X=X, Y=Y).getpixel((0, 0)) == div_value
    assert ImageMath.lambda_eval(lambda args: args["X"] % args["Y"], X=X, Y=Y).getpixel((0, 0)) == mod_value
image = Image.new("RGB", (8, 8))
image.putdata([(i * 3, i * 2, i) for i in range(64)])
codecs = {}
for codec, settings, lossless in (
    ("PNG", {}, True), ("TIFF", {"compression": "raw"}, True),
    ("JPEG2000", {"irreversible": False}, True), ("WEBP", {"lossless": True}, True),
    ("JPEG", {"quality": 95}, False), ("AVIF", {"quality": 90}, False),
):
    output = io.BytesIO()
    image.save(output, format=codec, **settings)
    assert 0 < output.tell() <= 65536
    output.seek(0)
    with Image.open(output) as restored:
        restored.load()
        assert restored.size == image.size and restored.mode == image.mode and restored.format == codec
        if lossless:
            assert restored.tobytes() == image.tobytes()
    codecs[codec] = output.getbuffer().nbytes
print(json.dumps({"schema": 1, "version": PIL.__version__, "featureVersions": versions,
                  "integerCases": 9, "codecRoundtrips": codecs, "fullUpstreamTests": False},
                 sort_keys=True, separators=(",", ":"), ensure_ascii=True))
"""


def need(ok):
    if not ok:
        raise ValueError("fixed Pillow private build admission")


def name_ok(name):
    need(type(name) is str and 0 < len(name.encode("utf-8", "strict")) <= 1024)
    need(not name.startswith("/") and "\\" not in name and not any(ord(c) < 32 or ord(c) == 127 for c in name))
    need(all(part not in ("", ".", "..") for part in name.split("/")))
    return name


def pin(path, maximum=ARCHIVE_CAP):
    s = path.lstat()
    need(
        path.resolve(strict=True) == path and stat.S_ISREG(s.st_mode) and s.st_nlink == 1 and 0 <= s.st_size <= maximum
    )

    if path.is_relative_to(OUT):
        need(s.st_uid == 0 and s.st_gid == os.getegid() and stat.S_IMODE(s.st_mode) == 0o640)

    def stamp(v):
        return (v.st_dev, v.st_ino, v.st_size, v.st_mode, v.st_uid, v.st_gid, v.st_nlink, v.st_mtime_ns, v.st_ctime_ns)

    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NOFOLLOW), "rb") as stream:
        need(stamp(os.fstat(stream.fileno())) == stamp(s))
        h = hashlib.sha256()
        n = 0
        while raw := stream.read(65536):
            n += len(raw)
            need(n <= maximum)
            h.update(raw)
        need(stamp(os.fstat(stream.fileno())) == stamp(s))
    need(stamp(path.lstat()) == stamp(s) and n == s.st_size)
    return n, h.hexdigest()


def write(path, raw):
    # The fresh host-owned output directory is private 0700. The admitted
    # primary group gives the host owner group-read access to exact output files.
    mode = 0o640 if path.is_relative_to(OUT) else 0o600
    with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, mode), "wb") as stream:
        need(stream.write(raw) == len(raw))


def write_json(path, value):
    body = (json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()
    write(path, body)
    need(pin(path, len(body)) == (len(body), hashlib.sha256(body).hexdigest()))


def input_roles(plan):
    rows = plan["roles"]
    need(type(rows) is list and len(rows) == 61)
    roster = {}
    for row in rows:
        name = name_ok(row["name"])
        need(
            name not in roster
            and type(row["bytes"]) is int
            and 0 < row["bytes"] <= ARCHIVE_CAP
            and re.fullmatch(r"[a-f0-9]{64}", row["sha256"]) is not None
        )
        need(pin(INPUT / name, row["bytes"]) == (row["bytes"], row["sha256"]))
        roster[name] = (row["bytes"], row["sha256"])
    for name, expected in REPO_ROLES.items():
        need(pin(INPUT / name, expected[0]) == expected)
    closure = set(roster) | set(REPO_ROLES) | {"manifest.json", "build.py"}
    files = set()
    for path in INPUT.rglob("*"):
        need(not path.is_symlink() and (path.is_dir() or path.is_file()))
        if path.is_file():
            files.add(path.relative_to(INPUT).as_posix())
    need(files == closure)
    return roster


def enforce_child_limit():
    resource.setrlimit(resource.RLIMIT_FSIZE, (512 * 1024 * 1024, 512 * 1024 * 1024))


def run(label, argv, cwd, env, seconds, receipts):
    global PHASE
    PHASE = label
    need(re.fullmatch(r"[a-z0-9-]+", label) is not None and type(argv) is list and argv and Path(argv[0]).is_absolute())
    stdout, stderr = OUT / (label + ".stdout"), OUT / (label + ".stderr")
    with stdout.open("xb") as output, stderr.open("xb") as error:
        result = subprocess.run(
            argv,
            cwd=cwd,
            env=env,
            stdin=subprocess.DEVNULL,
            stdout=output,
            stderr=error,
            timeout=seconds,
            preexec_fn=enforce_child_limit,
            check=False,
        )
    receipt = {"label": label, "rc": result.returncode, "stdout": pin(stdout, LOG_CAP), "stderr": pin(stderr, LOG_CAP)}
    write_json(OUT / (label + ".json"), receipt)
    receipts.append(receipt)
    if result.returncode != 0:
        print(
            f"PILLOW_SECURITY_WHEEL_CHILD_HOLD phase={label} rc={result.returncode} "
            f"stdout_bytes={receipt['stdout'][0]} stderr_bytes={receipt['stderr'][0]}",
            flush=True,
        )
        raise ValueError("private build child refused")


def extract(path, destination):
    need(not os.path.lexists(destination))
    destination.mkdir(mode=0o700, parents=True)
    total = 0
    count = 0
    with tarfile.open(path, mode="r:*") as archive:
        for member in archive:
            count += 1
            total += member.size
            need(count <= 100000 and total <= ARCHIVE_CAP)
            archive.extract(member, destination, filter="data")
    return destination


# Exact strong canonical source-row manifests independently measured from the
# original upstream Gitiles trees and the same AOM publisher release tarball.
# Tuple: regular files, directories, payload bytes, executable files,
# canonical manifest bytes, canonical manifest SHA-256.
NESTED_TREES = {
    "aom": (1445, 78, 36209930, 31, 167839, "56ddcc8d193257aa17950abf05491e0925585ed858d1bdd23bf36a072adbe3ac"),
    "libyuv": (187, 17, 5390848, 7, 20324, "608a0e4285f3d2487dc0cf3e75e55abb5f4fb56689100fc3c495bfc325353427"),
}


def verify_nested_rows(name, rows, directories):
    expected = NESTED_TREES[name]
    rows.sort(key=lambda row: row[0].encode("utf-8"))
    need(len({row[0] for row in rows}) == len(rows))
    parent_dirs = {str(parent) for row in rows for parent in Path(row[0]).parents if str(parent) != "."}
    need(parent_dirs == directories)
    canonical = (json.dumps(rows, ensure_ascii=True, separators=(",", ":")) + "\n").encode()
    observed = (
        len(rows),
        len(directories),
        sum(row[2] for row in rows),
        sum(row[1] == "100755" for row in rows),
        len(canonical),
        hashlib.sha256(canonical).hexdigest(),
    )
    need(observed == expected)
    return {
        "regular": observed[0],
        "directories": observed[1],
        "bytes": observed[2],
        "executables": observed[3],
        "manifestBytes": observed[4],
        "manifestSha256": observed[5],
    }


def verify_nested_archive(path, name, prefix):
    expected = NESTED_TREES[name]
    rows, directories, seen = [], set(), set()
    total = 0
    root_seen = False
    with tarfile.open(path, mode="r:gz") as archive:
        for member in archive:
            relative = member.name.rstrip("/")
            if prefix and relative == prefix:
                need(member.isdir() and not root_seen)
                root_seen = True
                continue
            if not prefix and relative in (".", "./"):
                need(member.isdir() and not root_seen)
                root_seen = True
                continue
            if prefix:
                need(relative.startswith(prefix + "/"))
                relative = relative.removeprefix(prefix + "/")
            else:
                relative = relative.removeprefix("./")
            relative = name_ok(relative)
            need(relative not in seen and len(seen) < expected[0] + expected[1])
            seen.add(relative)
            need(not member.mode & 0o7000 and (member.isdir() or member.isfile()))
            if member.isdir():
                need(member.size == 0)
                directories.add(relative)
                continue
            need(0 <= member.size <= expected[2] - total)
            total += member.size
            digest = hashlib.sha256()
            count = 0
            stream = archive.extractfile(member)
            need(stream is not None)
            with stream:
                while data := stream.read(65536):
                    count += len(data)
                    need(count <= member.size)
                    digest.update(data)
            need(count == member.size)
            rows.append([relative, "100755" if member.mode & 0o111 else "100644", count, digest.hexdigest()])
    need(not prefix or root_seen)
    return verify_nested_rows(name, rows, directories)


def verify_nested_directory(root, name):
    expected = NESTED_TREES[name]
    need(root.resolve(strict=True) == root and root.is_dir() and not root.is_symlink())
    rows, directories = [], set()
    total = 0
    for path in root.rglob("*"):
        need(len(rows) + len(directories) < expected[0] + expected[1])
        relative = name_ok(path.relative_to(root).as_posix())
        info = path.lstat()
        need(not info.st_mode & 0o7000 and not stat.S_ISLNK(info.st_mode))
        if stat.S_ISDIR(info.st_mode):
            directories.add(relative)
            continue
        need(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and 0 <= info.st_size <= expected[2] - total)
        size, digest = pin(path, info.st_size)
        need(size == info.st_size)
        total += size
        rows.append([relative, "100755" if info.st_mode & 0o111 else "100644", size, digest])
    return verify_nested_rows(name, rows, directories)


def wheel_census(path):
    files, dirs = {}, set()
    body_meta = {}
    expanded = 0
    with zipfile.ZipFile(path) as archive:
        for info in archive.infolist():
            name = name_ok(info.filename.rstrip("/"))
            need(name not in files and name not in dirs and not info.flag_bits & 1)
            mode = (info.external_attr >> 16) & 0xFFFF
            if info.is_dir():
                need(stat.S_IFMT(mode) in (0, stat.S_IFDIR))
                dirs.add(name)
                continue
            need(stat.S_IFMT(mode) in (0, stat.S_IFREG) and info.file_size <= WHEEL_CAP)
            expanded += info.file_size
            need(expanded <= WHEEL_CAP and len(files) < 1000)
            raw = archive.read(info)
            need(len(raw) == info.file_size)
            files[name] = (len(raw), hashlib.sha256(raw).digest())
            if name.endswith((".dist-info/METADATA", ".dist-info/WHEEL", ".dist-info/licenses/LICENSE")):
                body_meta[name.rsplit(".dist-info/", 1)[1]] = raw
        records = [name for name in files if name.endswith(".dist-info/RECORD")]
        need(len(records) == 1)
        record = records[0]
        seen = set()
        for row in csv.reader(io.StringIO(archive.read(record).decode("utf-8", "strict"), newline=""), strict=True):
            need(len(row) == 3 and row[0] in files and row[0] not in seen)
            name, digest, size = row
            seen.add(name)
            n, sha = files[name]
            need(
                (digest, size) == ("", "")
                if name == record
                else (digest, size) == ("sha256=" + base64.urlsafe_b64encode(sha).decode().rstrip("="), str(n))
            )
        need(seen == set(files) and set(body_meta) == {"METADATA", "WHEEL", "licenses/LICENSE"})
    ext = sorted(name for name in files if name.startswith("PIL/") and name.endswith(".so"))
    libs = sorted(re.sub(r"-[a-f0-9]{8}(?=\.so)", "", name) for name in files if name.startswith("pillow.libs/"))
    need(len(ext) == 8 and len(libs) == 18 and len(set(libs)) == len(libs))
    tags = sorted(line for line in body_meta["WHEEL"].decode().splitlines() if line.startswith("Tag: "))
    versions = [line for line in body_meta["METADATA"].decode().splitlines() if line.startswith("Version: ")]
    need(len(versions) == 1)
    return {
        "extensionNames": ext,
        "libraries": libs,
        "tags": tags,
        "version": versions[0][9:],
        "license": body_meta["licenses/LICENSE"],
        "regular": len(files),
        "expanded": expanded,
    }


def main():
    global PHASE
    need(len(sys.argv) == 4 and sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode)
    os.umask(0o027)
    need(all(re.fullmatch(r"[1-9][0-9]{0,9}", value) is not None for value in sys.argv[2:]))
    expected_gid, owner_uid = map(int, sys.argv[2:])
    need(0 < expected_gid <= 2147483647 and 0 < owner_uid <= 2147483647)
    need(
        os.getuid() == os.geteuid() == 0
        and os.getgid() == os.getegid() == expected_gid
        and set(os.getgroups()) <= {expected_gid}
    )
    need(INPUT.resolve(strict=True) == INPUT and OUT.resolve(strict=True) == OUT and not list(OUT.iterdir()))
    output_stat = OUT.lstat()
    need(
        stat.S_ISDIR(output_stat.st_mode)
        and stat.S_IMODE(output_stat.st_mode) == 0o700
        and output_stat.st_uid == owner_uid
        and output_stat.st_gid == expected_gid
    )
    PHASE = "input-roster"
    plan = json.loads((INPUT / "manifest.json").read_bytes())
    need(pin(INPUT / "manifest.json", 65536)[1] == sys.argv[1])
    roles = input_roles(plan)
    need(STOCK_PYTHON.is_file() and sys.implementation.name == "cpython" and sys.version_info[:2] == (3, 14))
    need(not os.path.lexists(WORK / "source") and shutil.disk_usage(WORK).free >= 8 * 1024 * 1024 * 1024)
    PHASE = "stock-toolchain"
    pythome = STOCK_PYTHON.parent.parent
    need((pythome / "include/python3.14/Python.h").is_file() and (pythome / "include/python3.14/pyconfig.h").is_file())
    image_tools = {}
    for tool in ("gcc", "g++", "cmake", "make", "rsync", "patch", "tar", "unxz", "auditwheel", "patchelf", "ldconfig"):
        path = shutil.which(tool)
        need(path is not None)
        p = Path(path).resolve(strict=True)
        image_tools[tool] = {"role": str(p), "pin": pin(p, WHEEL_CAP)}
    receipts = []
    home = WORK / "home"
    home.mkdir(mode=0o700)
    env = {
        "HOME": str(home),
        "PATH": "/opt/python/cp314-cp314/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
        "LANG": "C.UTF-8",
        "LC_ALL": "C.UTF-8",
        "TZ": "UTC",
        "PIP_NO_INDEX": "1",
        "PIP_FIND_LINKS": str(INPUT / "wheelhouse"),
        "PIP_DISABLE_PIP_VERSION_CHECK": "1",
        "PIP_CONFIG_FILE": "/dev/null",
        "PYTHONDONTWRITEBYTECODE": "1",
        "SOURCE_DATE_EPOCH": str(plan["sourceDateEpoch"]),
        "MAX_CONCURRENCY": "3",
        "CIBW_ARCHS": "x86_64",
        "CIBW_PLATFORM": "linux",
        "AUDITWHEEL_ARCH": "x86_64",
        "AUDITWHEEL_POLICY": "manylinux_2_28",
        "CMAKE_BUILD_PARALLEL_LEVEL": "3",
        "NINJAFLAGS": "-j3",
        "TAR_OPTIONS": "--no-same-owner",
    }
    baseline = wheel_census(INPUT / "baseline" / BASELINE_NAME)
    need(baseline["version"] == "13.0.0" and len(baseline["license"]) == 70307)
    venv = WORK / "builder"
    run("builder-venv", [str(STOCK_PYTHON), "-I", "-B", "-m", "venv", str(venv)], WORK, env, 120, receipts)
    python = str(venv / "bin/python")
    env["PATH"] = str(venv / "bin") + ":" + env["PATH"]
    env["FLITZ_BUILDER_PYTHON"] = python
    wheel_args = [str(INPUT / "wheelhouse" / name) for name in BUILDER_WHEELS]
    need(all("wheelhouse/" + name in roles for name in BUILDER_WHEELS))
    run(
        "builder-wheels",
        [python, "-I", "-B", "-m", "pip", "install", "--no-index", "--no-deps", "--no-compile", *wheel_args],
        WORK,
        env,
        300,
        receipts,
    )
    extracted = extract(INPUT / "baseline" / SOURCE_NAME, WORK / "source")
    source = extracted / "pillow-13.0.0"
    need(set(item.name for item in extracted.iterdir()) == {source.name})
    overlay = WORK / "overlay"
    run(
        "patch-source",
        [
            python,
            "-I",
            "-B",
            "-S",
            str(INPUT / "repo/tools/pillow_security_backport.py"),
            "--archive",
            str(INPUT / "baseline" / SOURCE_NAME),
            "--output",
            str(overlay),
        ],
        WORK,
        env,
        120,
        receipts,
    )
    receipt = json.loads((overlay / "source-overlay.json").read_bytes())
    need(
        receipt["state"] == "SOURCE_OVERLAY_ONLY" and receipt["localVersion"] == VERSION and len(receipt["roles"]) == 4
    )
    for name, row in receipt["roles"].items():
        name_ok(name)
        exact = overlay / name
        need(pin(exact, ARCHIVE_CAP) == (row["bytes"], row["sha256"]))
        destination = source / name
        need(destination.is_file() and not destination.is_symlink())
        destination.write_bytes(exact.read_bytes())
        need(pin(destination, ARCHIVE_CAP) == (row["bytes"], row["sha256"]))
    PHASE = "offline-dependencies-prep"
    for name in sorted(roles):
        if name.startswith("release/"):
            relative = name.removeprefix("release/")
            target = source / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            if target.exists():
                need(pin(target) == roles[name])
            else:
                write(target, (INPUT / name).read_bytes())
    cache = source / "build/pillow-depends-main"
    cache.mkdir(mode=0o700, parents=True)
    for name in sorted(roles):
        if name.startswith("cache/"):
            target = cache / name.removeprefix("cache/")
            write(target, (INPUT / name).read_bytes())
            need(pin(target) == roles[name])
    nested = WORK / "nested"
    nested.mkdir(mode=0o700)
    for name, prefix in (("aom", "libaom-3.14.1"), ("libyuv", "")):
        archive_path = INPUT / ("nested/" + name + ".tar.gz")
        admitted = verify_nested_archive(archive_path, name, prefix)
        manifest_rows = [row for row in plan["roles"] if row["name"] == "nested/" + name + ".tar.gz"]
        need(len(manifest_rows) == 1 and manifest_rows[0]["provenance"]["verifiedStrongTree"] == admitted)
        if prefix:
            location = extract(archive_path, nested / "aom-release")
            need(set(item.name for item in location.iterdir()) == {prefix})
            (location / prefix).rename(nested / name)
        else:
            extract(archive_path, nested / name)
        need(verify_nested_directory(nested / name, name) == admitted)
        write_json(OUT / (name + "-source-tree.json"), admitted)
    for original, folder, archive_name, target_name in (
        ("nested/dav1d-1.5.3.tar.xz", "dav1d-1.5.3", "dav1d-release", "dav1d"),
        ("cache/libwebp-1.6.0.tar.gz", "libwebp-1.6.0", "libwebp-release", "libwebp"),
    ):
        location = extract(INPUT / original, nested / archive_name)
        need(set(item.name for item in location.iterdir()) == {folder})
        (location / folder).rename(nested / target_name)
    script = source / ".github/workflows/wheels-dependencies.sh"
    need(pin(script) == PATCH_BEFORE)
    old = script.read_text(encoding="utf-8")
    new = old
    for before, after, count in OFFLINE_EDITS:
        need(new.count(before) == count)
        new = new.replace(before, after)
    script.write_text(new, encoding="utf-8")
    need(pin(script) == PATCH_AFTER)
    # This package-manager removal is the publisher's ordinary prerequisite inside the
    # disposable pinned image, not the host. Network is disabled by the independent launcher.
    run("publisher-dependencies", ["/bin/bash", "-e", "-o", "pipefail", str(script)], source, env, 3600, receipts)
    need((source / "LICENSE").read_bytes() == baseline["license"])
    wheel_dir, repaired = WORK / "wheel", WORK / "repaired"
    wheel_dir.mkdir(mode=0o700)
    repaired.mkdir(mode=0o700)
    run(
        "all-extension-wheel",
        [
            python,
            "-I",
            "-B",
            "-m",
            "pip",
            "wheel",
            "--no-index",
            "--no-deps",
            "--no-build-isolation",
            "--wheel-dir",
            str(wheel_dir),
            "--config-settings=raqm=enable",
            "--config-settings=raqm=vendor",
            "--config-settings=fribidi=vendor",
            "--config-settings=imagequant=disable",
            str(source),
        ],
        source,
        env,
        1200,
        receipts,
    )
    wheels = list(wheel_dir.glob("*.whl"))
    need(len(wheels) == 1)
    run(
        "auditwheel-repair",
        [
            image_tools["auditwheel"]["role"],
            "repair",
            "--plat",
            "manylinux_2_28_x86_64",
            "--wheel-dir",
            str(repaired),
            str(wheels[0]),
        ],
        WORK,
        env,
        600,
        receipts,
    )
    candidates = list(repaired.glob("*.whl"))
    need(len(candidates) == 1)
    candidate = candidates[0]
    PHASE = "wheel-structure"
    observed = wheel_census(candidate)
    need(observed["version"] == VERSION and observed["license"] == baseline["license"])
    for key in ("extensionNames", "libraries", "tags"):
        need(observed[key] == baseline[key])
    run("auditwheel-show", [image_tools["auditwheel"]["role"], "show", str(candidate)], WORK, env, 120, receipts)
    wheel_pin = pin(candidate, WHEEL_CAP)
    output = OUT / candidate.name
    write(output, candidate.read_bytes())
    need(pin(output, WHEEL_CAP) == wheel_pin)
    write_json(
        OUT / "candidate-constructed.json",
        {
            "schema": 1,
            "state": "CONSTRUCTED_PENDING_RUNTIME",
            "filename": output.name,
            "bytes": wheel_pin[0],
            "sha256": wheel_pin[1],
            "version": VERSION,
            "extensions": len(observed["extensionNames"]),
            "libraries": len(observed["libraries"]),
            "noticeSHA256": hashlib.sha256(observed["license"]).hexdigest(),
            "distribution": False,
        },
    )
    runtime = WORK / "runtime"
    run("runtime-venv", [str(STOCK_PYTHON), "-I", "-B", "-m", "venv", str(runtime)], WORK, env, 120, receipts)
    runtime_python = str(runtime / "bin/python")
    run(
        "candidate-install",
        [runtime_python, "-I", "-B", "-m", "pip", "install", "--no-index", "--no-deps", "--no-compile", str(candidate)],
        WORK,
        env,
        120,
        receipts,
    )
    # The vulnerable publisher wheel was inspected only as data; only the full locally
    # patched candidate is installed and imported, in this isolated disposable test environment.
    run("candidate-runtime", [runtime_python, "-I", "-B", "-c", RUNTIME_PROGRAM], WORK, env, 120, receipts)
    runtime_result = json.loads((OUT / "candidate-runtime.stdout").read_bytes())
    need(
        runtime_result["version"] == VERSION
        and runtime_result["integerCases"] == 9
        and len(runtime_result["codecRoundtrips"]) == 6
        and runtime_result["fullUpstreamTests"] is False
    )
    PHASE = "post-build-closure"
    after_output = OUT.lstat()
    need(
        (after_output.st_dev, after_output.st_ino, after_output.st_mode, after_output.st_uid, after_output.st_gid)
        == (output_stat.st_dev, output_stat.st_ino, output_stat.st_mode, output_stat.st_uid, output_stat.st_gid)
    )
    need(input_roles(plan) == roles)
    need(pin(candidate, WHEEL_CAP) == wheel_pin and pin(output, WHEEL_CAP) == wheel_pin)
    summary = {
        "schema": 1,
        "state": "OBSERVED_PRIVATE_FULL_SOURCE_WHEEL_BUILD",
        "wheel": {"filename": output.name, "bytes": wheel_pin[0], "sha256": wheel_pin[1]},
        "version": VERSION,
        "extensions": len(observed["extensionNames"]),
        "libraries": len(observed["libraries"]),
        "featureRuntime": runtime_result,
        "noticeSHA256": hashlib.sha256(observed["license"]).hexdigest(),
        "privateBuildReceipts": receipts,
        "imageTools": image_tools,
        "publisherBaselineExecuted": False,
        "windows": False,
        "distribution": False,
        "productionLock": False,
        "advisoryClosure": False,
    }
    write_json(OUT / "summary.json", summary)
    print(
        "PILLOW_SECURITY_WHEEL state=OBSERVED_PRIVATE_FULL_SOURCE_WHEEL_BUILD extensions=8 libraries=18 "
        "integer_cases=9 codec_roundtrips=6 distribution=NO production_lock=NO advisory_closure=NO",
        flush=True,
    )


if __name__ == "__main__":
    try:
        main()
    except (
        OSError,
        ValueError,
        TypeError,
        KeyError,
        UnicodeError,
        subprocess.SubprocessError,
        tarfile.TarError,
        zipfile.BadZipFile,
    ):
        print(
            f"PILLOW_SECURITY_WHEEL state=HOLD phase={PHASE} distribution=NO production_lock=NO advisory_closure=NO",
            flush=True,
        )
        raise SystemExit(78) from None
