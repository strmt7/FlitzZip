"""Build the exact local Pillow security backport, privately in the pinned publisher image.

This process is invoked only by the separately admitted hosted Docker runner.
It receives a read-only, SHA-256-closed input directory and runs with no network.
No publication, production lock update or advisory disposition is performed.
"""

from __future__ import annotations

import base64
import csv
import errno
import hashlib
import io
import json
import os
import re
import resource
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import zipfile
import zlib
from pathlib import Path, PurePosixPath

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
predicate = "import-stdlib"
index = 0
try:
    import io
    import json
    predicate = "import-image"
    from PIL import Image
    predicate = "import-image-math"
    from PIL import ImageMath
    predicate = "import-features"
    from PIL import features
    predicate = "import-pil"
    import PIL

    predicate = "version"
    assert PIL.__version__ == "13.0.0+flitzzip.security1"
    predicate = "module-query"
    expected_modules = {"pil", "tkinter", "freetype2", "littlecms2", "webp", "avif"}
    observed_modules = set(features.get_supported_modules())
    for index, name in enumerate(sorted(expected_modules), 1):
        predicate = "module-missing"
        assert name in observed_modules
    index = 0
    predicate = "module-extra"
    assert observed_modules == expected_modules
    predicate = "codec-query"
    expected_codecs = {"jpg", "jpg_2000", "zlib", "libtiff"}
    observed_codecs = set(features.get_supported_codecs())
    for index, name in enumerate(sorted(expected_codecs), 1):
        predicate = "codec-missing"
        assert name in observed_codecs
    index = 0
    predicate = "codec-extra"
    assert observed_codecs == expected_codecs
    predicate = "feature-query"
    expected_features = {"raqm", "fribidi", "harfbuzz", "libjpeg_turbo", "zlib_ng", "xcb"}
    observed_features = set(features.get_supported_features())
    for index, name in enumerate(sorted(expected_features), 1):
        predicate = "feature-missing"
        assert name in observed_features
    index = 0
    predicate = "feature-extra"
    assert observed_features == expected_features
    versions = {}
    predicate = "version-query"
    for index, name in enumerate(sorted(
        {"pil", "tkinter", "freetype2", "littlecms2", "webp", "avif", "jpg", "jpg_2000",
         "zlib", "libtiff", "raqm", "fribidi", "harfbuzz", "libjpeg_turbo", "zlib_ng", "xcb"}
    ), 1):
        versions[name] = features.version(name)
    predicate = "dependency-version"
    for index, (key, expected) in enumerate({
        "freetype2": "2.14.3", "littlecms2": "2.19.1", "webp": "1.6.0", "avif": "1.4.2",
        "jpg_2000": "2.5.4", "libjpeg_turbo": "3.2.0", "zlib_ng": "2.3.3",
        "harfbuzz": "14.5.0",
    }.items(), 1):
        assert versions[key] == expected, (key, versions[key])
    for index, (x, y, div_value, mod_value) in enumerate((
        (-(2**31), -1, -(2**31), 0), (-(2**31), 0, 0, 0), (-(2**31), 1, -(2**31), 0),
        (7, -3, -2, 1), (-7, 3, -2, -1), (7, 3, 2, 1), (-7, -3, 2, -1),
        (2**31 - 1, -1, -(2**31 - 1), 0), (0, -1, 0, 0),
    ), 1):
        predicate = "integer-image-x"
        X = Image.new("I", (1, 1), x)
        predicate = "integer-image-y"
        Y = Image.new("I", (1, 1), y)
        predicate = "integer-div"
        assert ImageMath.lambda_eval(lambda args: args["X"] / args["Y"], X=X, Y=Y).getpixel((0, 0)) == div_value
        predicate = "integer-mod"
        assert ImageMath.lambda_eval(lambda args: args["X"] % args["Y"], X=X, Y=Y).getpixel((0, 0)) == mod_value
    index = 0
    predicate = "codec-image"
    image = Image.new("RGB", (8, 8))
    predicate = "codec-image-data"
    image.putdata([(i * 3, i * 2, i) for i in range(64)])
    codecs = {}
    for index, (codec, settings, lossless) in enumerate((
        ("PNG", {}, True), ("TIFF", {"compression": "raw"}, True),
        ("JPEG2000", {"irreversible": False}, True), ("WEBP", {"lossless": True}, True),
        ("JPEG", {"quality": 95}, False), ("AVIF", {"quality": 90}, False),
    ), 1):
        predicate = "codec-buffer"
        output = io.BytesIO()
        predicate = "codec-save"
        image.save(output, format=codec, **settings)
        predicate = "codec-extent"
        assert 0 < output.tell() <= 65536
        predicate = "codec-rewind"
        output.seek(0)
        predicate = "codec-open"
        with Image.open(output) as restored:
            predicate = "codec-load"
            restored.load()
            predicate = "codec-size"
            assert restored.size == image.size
            predicate = "codec-mode"
            assert restored.mode == image.mode
            predicate = "codec-format"
            assert restored.format == codec
            if lossless:
                predicate = "codec-lossless"
                assert restored.tobytes() == image.tobytes()
            predicate = "codec-close"
        predicate = "codec-count"
        codecs[codec] = output.getbuffer().nbytes
    index = 0
    predicate = "summary"
    print(json.dumps({"schema": 1, "version": PIL.__version__, "featureVersions": versions,
                      "integerCases": 9, "codecRoundtrips": codecs, "fullUpstreamTests": False},
                     sort_keys=True, separators=(",", ":"), ensure_ascii=True))
except Exception:
    print(f"PILLOW_CANDIDATE_RUNTIME_HOLD predicate={predicate} index={index}", flush=True)
    raise
"""


def need(ok):
    if not ok:
        raise ValueError("fixed Pillow private build admission")


# Exact pinned cache-root geometry from all seventeen publisher archives.
CACHE_ARCHIVES = {
    "2.3.3.tar.gz": ["zlib-ng-2.3.3", 2447397, "f9c65aa9c852eb8255b636fd9f07ce1c406f061ec19a2e7d508b318ca0c907d1"],
    "brotli-1.2.0.tar.gz": ["brotli-1.2.0", 646315, "816c96e8e8f193b40151dad7e8ff37b1221d019dbcb9c35cd3fadbfe6477dfec"],
    "bzip2-1.0.8.tar.gz": ["bzip2-1.0.8", 810029, "ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269"],
    "freetype-2.14.3.tar.gz": [
        "freetype-2.14.3",
        4134916,
        "e61b31ab26358b946e767ed7eb7f4bb2e507da1cfefeb7a8861ace7fd5c899a1",
    ],
    "harfbuzz-14.5.0.tar.xz": [
        "harfbuzz-14.5.0",
        20262956,
        "b7132e148358a45185c9feafd049dbaf243649d3c44414b3534d9c95d18592b9",
    ],
    "lcms2-2.19.1.tar.gz": [
        "lcms2-2.19.1",
        5728743,
        "bfc54f7bab59fbc921012014a8032e4cba4abd46db47d46b76416a8c0b2815c8",
    ],
    "libavif-1.4.2.tar.gz": [
        "libavif-1.4.2",
        14665927,
        "2b645287340ba5a631d268b551dc2d72bd73ac33335962dd36dcdb6d8366921d",
    ],
    "libjpeg-turbo-3.2.0.tar.gz": [
        "libjpeg-turbo-3.2.0",
        2537858,
        "6f30092cef9fb839779646608f4ee14ae3cbac989c47fa05e841b0841f09878e",
    ],
    "libpng-1.6.58.tar.gz": [
        "libpng-1.6.58",
        1592190,
        "a9d4df463d36a6e5f9c29bd6f4967312d17e996c1854f3511f833924eb1993cf",
    ],
    "libwebp-1.6.0.tar.gz": [
        "libwebp-1.6.0",
        4296070,
        "e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564",
    ],
    "libxcb-1.17.0.tar.gz": [
        "libxcb-1.17.0",
        661593,
        "2c69287424c9e2128cb47ffe92171e10417041ec2963bceafb65cb3fcf8f0b85",
    ],
    "nasm-3.02.tar.gz": ["nasm-3.02", 2581529, "f504227b2f529e658d41629075f0503b38d67d790af345f34eba4af60c6a5998"],
    "tiff-4.7.2.tar.gz": ["tiff-4.7.2", 4083368, "672bd7d10aee4606171afb864f3570b83340f6a33e2c186dc0512f7145ffdf6a"],
    "v2.5.4.tar.gz": ["openjpeg-2.5.4", 2157028, "a695fbe19c0165f295a8531b1e4e855cd94d0875d2f88ec4b61080677e27188a"],
    "xcb-proto-1.17.0.tar.gz": [
        "xcb-proto-1.17.0",
        206094,
        "392d3c9690f8c8202a68fdb89c16fd55159ab8d65000a6da213f4a1576e97a16",
    ],
    "xz-5.8.4.tar.gz": ["xz-5.8.4", 2799797, "0014c7886930454fe8bd4228665b51af55eeae560ea135c9c4cd33f55b2591d9"],
    "zstd-1.5.7.tar.gz": ["zstd-1.5.7", 2434947, "eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3"],
}
CACHE_LINKS = {
    "harfbuzz-14.5.0/CLAUDE.md": "AGENTS.md",
    "zstd-1.5.7/tests/cli-tests/bin/unzstd": "zstd",
    "zstd-1.5.7/tests/cli-tests/bin/zstdcat": "zstd",
}
CACHE_NASM_SETGID = frozenset(
    [
        "nasm-3.02",
        "nasm-3.02/.github",
        "nasm-3.02/.github/workflows",
        "nasm-3.02/Mkfiles",
        "nasm-3.02/asm",
        "nasm-3.02/autoconf",
        "nasm-3.02/autoconf/helpers",
        "nasm-3.02/autoconf/m4",
        "nasm-3.02/common",
        "nasm-3.02/config",
        "nasm-3.02/contrib",
        "nasm-3.02/contrib/VSrules",
        "nasm-3.02/disasm",
        "nasm-3.02/doc",
        "nasm-3.02/editors",
        "nasm-3.02/include",
        "nasm-3.02/macros",
        "nasm-3.02/misc",
        "nasm-3.02/nasmlib",
        "nasm-3.02/nsis",
        "nasm-3.02/output",
        "nasm-3.02/perllib",
        "nasm-3.02/stdlib",
        "nasm-3.02/templates",
        "nasm-3.02/test",
        "nasm-3.02/test/perf",
        "nasm-3.02/tools",
        "nasm-3.02/travis",
        "nasm-3.02/travis/test",
        "nasm-3.02/win",
        "nasm-3.02/x86",
        "nasm-3.02/zlib",
    ]
)
CACHE_WORK = WORK / "source" / "pillow-13.0.0" / "build"
CACHE_CP = Path("/usr/bin/cp")
CACHE_PHASE = "context"
CACHE_PREDICATES = (
    "context",
    "cache-role",
    "archive-members",
    "destination-absent",
    "source-tree",
    "stock-cp",
    "copy",
    "post-copy",
)
CACHE_MAX_ROLES = 100000
CACHE_COMMON_BEFORE = (22501, "9b8da898a68a7f5ed1e99ec8e80b563c2cec9838b4ca93c3ca48b0febdefedcd")
CACHE_COMMON_AFTER = (21928, "5c84764b3c391410a97afd197ec731fc7c3206419f0e6e6dd4a8d6e4c04e4f6f")
CACHE_LIBRARY_BEFORE = (18037, "a84cd0d8186dbdf1ccc54a3bebeeeb83a76a3e6c4d65c74acb7b741107e44f6e")
CACHE_LIBRARY_AFTER = (18087, "c6abd301e1c1b72dedfd47a2a9f8fef4cfb05ab7a844d98d25c7258a1fea9b27")
CACHE_WHEEL_AFTER = (17720, "1602217b6905849d1bcb18d40ea53dbc679260db8b3ebfa6800ef42df80e042e")
CACHE_COMMON_EDITS = [
    (
        (
            "function install_rsync {\n    # install rsync via package manager\n   "
            ' if [ -n "$IS_MACOS" ]; then\n        # macOS. The colon in the next '
            'line is the null command\n        :\n    elif [ -n "$IS_ALPINE" ]; the'
            "n\n        [[ $(type -P rsync) ]] || apk add rsync\n    elif [[ $MB_ML"
            '_VER == "_2_24" ]]; then\n        # debian:9 based distro\n        [[ '
            "$(type -P rsync) ]] || apt-get install -y rsync\n    else\n        # c"
            "entos based distro\n        [[ $(type -P rsync) ]] || yum_install rsy"
            "nc\n    fi\n}\n\n"
        ),
        "",
        1,
    ),
    (
        (
            "    # If the archive is not already in the archives directory, get i"
            't.\n    if [ ! -f "$out_archive" ]; then\n        # Source it from mul'
            'tibuild archives if available.\n        local our_archive="${MULTIBUI'
            'LD_DIR}/archives/${archive_fname}"\n        if [ -f "$our_archive" ];'
            " then\n            ln -s $our_archive $out_archive\n        else\n     "
            "       # Otherwise download it.\n            curl -L $url > $out_arch"
            "ive\n        fi\n    fi\n    # Unpack archive"
        ),
        (
            "    # FlitzZip offline qualification: exact private admitted cache r"
            'ole; no acquisition fallback.\n    if [[ "$arch_sdir" != "pillow-depe'
            'nds-main" ]]; then return 78; fi\n    "$FLITZ_BUILDER_PYTHON" -I -B -'
            'S /inputs/build.py --cache-pre "$archive_fname" || return 78\n    # U'
            "npack archive"
        ),
        1,
    ),
    (
        (
            "    rm_mkdir arch_tmp\n    install_rsync\n    (cd arch_tmp && \\\n      "
            "  untar ../$out_archive && \\\n        ls -1d * &&\n        rsync --del"
            "ete -ah * ..)"
        ),
        (
            "    rm_mkdir arch_tmp || return 78\n    (cd arch_tmp && \\\n        unt"
            'ar ../"$out_archive" && \\\n        "$FLITZ_BUILDER_PYTHON" -I -B -S /'
            'inputs/build.py --cache-copy "$archive_fname" && \\\n        ls -1d *)'
            " || return 78"
        ),
        1,
    ),
    (
        ('        patch --force --quiet -i "${PATCH_DIR}/${archive_fname}.patch" -p0 -d $package_dir'),
        ('        patch --force --quiet -i "${PATCH_DIR}/${archive_fname}.patch" -p0 -d $package_dir || return 78'),
        1,
    ),
]
CACHE_LIBRARY_EDITS = [
    (
        ('    local out_dir=$(fetch_unpack "https://github.com/${path}/archive/${tag_name}.tar.gz")'),
        (
            '    local out_dir\n    out_dir=$(fetch_unpack "https://github.com/${p'
            'ath}/archive/${tag_name}.tar.gz") || return 78'
        ),
        1,
    ),
    (
        (
            "    local out_dir=$(fetch_unpack https://github.com/uclouvain/openjp"
            "eg/archive/${archive_prefix}${OPENJPEG_VERSION}.tar.gz)"
        ),
        (
            "    local out_dir\n    out_dir=$(fetch_unpack https://github.com/uclo"
            "uvain/openjpeg/archive/${archive_prefix}${OPENJPEG_VERSION}.tar.gz) "
            "|| return 78"
        ),
        1,
    ),
]
CACHE_WHEEL_EDITS = [
    (
        (
            "    local out_dir=$(fetch_unpack https://github.com/google/brotli/ar"
            "chive/v$BROTLI_VERSION.tar.gz brotli-$BROTLI_VERSION.tar.gz)"
        ),
        (
            "    local out_dir\n    out_dir=$(fetch_unpack https://github.com/goog"
            "le/brotli/archive/v$BROTLI_VERSION.tar.gz brotli-$BROTLI_VERSION.tar"
            ".gz) || return 78"
        ),
        1,
    ),
    (
        (
            "    local out_dir=$(fetch_unpack https://github.com/harfbuzz/harfbuz"
            "z/releases/download/$HARFBUZZ_VERSION/harfbuzz-$HARFBUZZ_VERSION.tar"
            ".xz harfbuzz-$HARFBUZZ_VERSION.tar.xz)"
        ),
        (
            "    local out_dir\n    out_dir=$(fetch_unpack https://github.com/harf"
            "buzz/harfbuzz/releases/download/$HARFBUZZ_VERSION/harfbuzz-$HARFBUZZ"
            "_VERSION.tar.xz harfbuzz-$HARFBUZZ_VERSION.tar.xz) || return 78"
        ),
        1,
    ),
    (
        (
            "    local out_dir=$(fetch_unpack https://github.com/AOMediaCodec/lib"
            "avif/archive/refs/tags/v$LIBAVIF_VERSION.tar.gz libavif-$LIBAVIF_VER"
            "SION.tar.gz)"
        ),
        (
            "    local out_dir\n    out_dir=$(fetch_unpack https://github.com/AOMe"
            "diaCodec/libavif/archive/refs/tags/v$LIBAVIF_VERSION.tar.gz libavif-"
            "$LIBAVIF_VERSION.tar.gz) || return 78"
        ),
        1,
    ),
    (
        (
            "    local out_dir=$(fetch_unpack https://github.com/facebook/zstd/re"
            "leases/download/v$ZSTD_VERSION/zstd-$ZSTD_VERSION.tar.gz)"
        ),
        (
            "    local out_dir\n    out_dir=$(fetch_unpack https://github.com/face"
            "book/zstd/releases/download/v$ZSTD_VERSION/zstd-$ZSTD_VERSION.tar.gz"
            ") || return 78"
        ),
        1,
    ),
]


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


STOCK_TOOL_NAMES = (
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
)
GCC_REQUIRED_LIBRARY_ROLES = ("gcc-library-lib64", "gcc-library-lib")
GCC_OPTIONAL_LIBRARY_ROLES = ("gcc-library-lib64-dyninst", "gcc-library-lib-dyninst")
GCC_LIBRARY_ROLES = (*GCC_REQUIRED_LIBRARY_ROLES, *GCC_OPTIONAL_LIBRARY_ROLES)
STOCK_ROLES = ("python.h", "pyconfig.h", *STOCK_TOOL_NAMES, *GCC_LIBRARY_ROLES)
STOCK_PREDICATES = (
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
    "library-absent",
    "library-lstat",
    "library-resolve",
    "library-permission-io",
    "library-repeat",
    "library-parent-scope",
    "library-parent-custody",
)
GCC_ROOT = Path("/opt/rh/gcc-toolset-14/root/usr/bin")
GCC_PREFIX = GCC_ROOT.parent
STOCK_IMAGE_PATH = "/opt/clang/bin:" + str(GCC_ROOT) + ":/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
STOCK_CHILD_PATH = (
    "/opt/python/cp314-cp314/bin:" + str(GCC_ROOT) + ":/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
)
GCC_CHILD_LIBRARY_PATH = (str(GCC_PREFIX / "lib64"), str(GCC_PREFIX / "lib"))
GCC_OPTIONAL_LIBRARY_PATH = (str(GCC_PREFIX / "lib64/dyninst"), str(GCC_PREFIX / "lib/dyninst"))
GCC_IMAGE_LIBRARY_PATH = (*GCC_CHILD_LIBRARY_PATH, *GCC_OPTIONAL_LIBRARY_PATH)
COMPILER_ALIASES = {
    "gcc": ("gcc", "cc", "gcc-14", "x86_64-redhat-linux-gcc", "x86_64-redhat-linux-gcc-14"),
    "g++": ("g++", "c++", "x86_64-redhat-linux-g++", "x86_64-redhat-linux-c++"),
}
COMPILER_DIRECTORY_LIMIT = 4096


class StockToolHold(ValueError):
    """Fixed stock role and predicate only; no paths or upstream diagnostic text."""

    def __init__(self, role, predicate, links=0, size=0):
        self.role = role
        self.predicate = predicate
        self.links = links if type(links) is int and 0 <= links <= 2147483647 else 0
        self.size = size if type(size) is int and 0 <= size <= 2**63 - 1 else 0
        super().__init__(predicate)


def stock_check(ok, role, predicate, links=0, size=0):
    if not ok:
        raise StockToolHold(role, predicate, links, size)


class CompilerIdentityHold(ValueError):
    """Fixed compiler metadata predicate, never a path or arbitrary diagnostic."""


def compiler_need(ok, predicate):
    if not ok:
        raise CompilerIdentityHold(predicate)


def compiler_stamp(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_size,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def compiler_permission(path, info, *, directory=False, uid=0, gid=0):
    # This is a fixed image permission predicate, not a proof of arbitrary
    # filesystem or ACL authority. Unknown extended ACL/capability causes HOLD.
    mode = stat.S_IMODE(info.st_mode)
    compiler_need(info.st_uid == uid and info.st_gid == gid and mode & 0o7022 == 0, "compiler-owner-mode")
    compiler_need(
        stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode) and mode & 0o111 != 0,
        "compiler-kind-exec",
    )
    attrs = set(os.listxattr(path, follow_symlinks=False))
    compiler_need(
        not attrs.intersection({"system.posix_acl_access", "system.posix_acl_default", "security.capability"}),
        "compiler-acl-capability",
    )


def compiler_alias_observation(path, root, role, *, uid=0, gid=0):
    """Observe all same-inode aliases in one closed stock compiler directory."""
    compiler_need(
        role in COMPILER_ALIASES and path.parent == root and path.name in COMPILER_ALIASES[role], "compiler-role"
    )
    compiler_need(
        root.is_absolute() and root.resolve(strict=True) == root and path.resolve(strict=True) == path,
        "compiler-canonical",
    )
    directory = root.lstat()
    compiler_permission(root, directory, directory=True, uid=uid, gid=gid)
    reference = path.lstat()
    compiler_permission(path, reference, uid=uid, gid=gid)
    compiler_need(1 <= reference.st_nlink <= 4 and 0 < reference.st_size <= WHEEL_CAP, "compiler-reference-range")
    inode = (reference.st_dev, reference.st_ino)
    aliases = {}
    for ordinal, sibling in enumerate(root.iterdir(), 1):
        compiler_need(ordinal <= COMPILER_DIRECTORY_LIMIT, "compiler-directory-cap")
        entry = sibling.lstat()
        if (entry.st_dev, entry.st_ino) != inode:
            continue
        compiler_need(sibling.name in COMPILER_ALIASES[role], "compiler-unlisted-alias")
        compiler_need(sibling.resolve(strict=True) == sibling, "compiler-alias-canonical")
        compiler_permission(sibling, entry, uid=uid, gid=gid)
        compiler_need(compiler_stamp(entry) == compiler_stamp(reference), "compiler-alias-stamp")
        aliases[sibling.name] = entry
    compiler_need(path.name in aliases and len(aliases) == reference.st_nlink, "compiler-alias-set")
    if role == "g++":
        # GCC 14 native installation has exactly g++, c++ and the two
        # target-prefixed names; this fixed image reports four hardlinks.
        compiler_need(reference.st_nlink == 4 and set(aliases) == set(COMPILER_ALIASES[role]), "compiler-alias-set")
    observation = None
    for name in sorted(aliases):
        sibling = root / name
        before = aliases[name]
        h = hashlib.sha256()
        length = 0
        with os.fdopen(os.open(sibling, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK), "rb") as stream:
            compiler_need(compiler_stamp(os.fstat(stream.fileno())) == compiler_stamp(before), "compiler-fd-stamp")
            while raw := stream.read(65536):
                length += len(raw)
                compiler_need(length <= WHEEL_CAP, "compiler-read-extent")
                h.update(raw)
            compiler_need(compiler_stamp(os.fstat(stream.fileno())) == compiler_stamp(before), "compiler-fd-stamp")
        compiler_need(
            compiler_stamp(sibling.lstat()) == compiler_stamp(before) and length == before.st_size,
            "compiler-read-extent",
        )
        observed = (length, h.hexdigest())
        if observation is None:
            observation = observed
        else:
            compiler_need(observation == observed, "compiler-byte-equality")
    for name, before in aliases.items():
        sibling = root / name
        compiler_need(compiler_stamp(sibling.lstat()) == compiler_stamp(before), "compiler-repeat")
        compiler_permission(sibling, before, uid=uid, gid=gid)
    compiler_need(compiler_stamp(root.lstat()) == compiler_stamp(directory), "compiler-directory-repeat")
    compiler_need(compiler_stamp(path.lstat()) == compiler_stamp(reference), "compiler-repeat")
    return {"role": str(path), "pin": observation, "hardlinks": sorted(aliases), "links": reference.st_nlink}


def stock_compiler(role, path, st):
    stock_check(
        path.parent == GCC_ROOT and path.name in COMPILER_ALIASES[role], role, "resolve", st.st_nlink, st.st_size
    )
    stock_check(1 <= st.st_nlink <= 4, role, "link-count", st.st_nlink, st.st_size)
    stock_check(0 < st.st_size <= WHEEL_CAP, role, "extent", st.st_nlink, st.st_size)
    try:
        # All production ancestors are fixed root-owned image directories.
        for directory in (
            Path("/"),
            Path("/opt"),
            Path("/opt/rh"),
            GCC_ROOT.parents[2],
            GCC_ROOT.parents[1],
            GCC_PREFIX,
            GCC_ROOT,
        ):
            compiler_need(directory.resolve(strict=True) == directory, "compiler-canonical")
            compiler_permission(directory, directory.lstat(), directory=True)
        return compiler_alias_observation(path, GCC_ROOT, role)
    except CompilerIdentityHold as error:
        predicate = error.args[0]
        if predicate not in STOCK_PREDICATES:
            predicate = "compiler-io"
        raise StockToolHold(role, predicate, st.st_nlink, st.st_size) from None
    except (OSError, ValueError, RuntimeError):
        raise StockToolHold(role, "compiler-io", st.st_nlink, st.st_size) from None


def stock_tool(role):
    # The observed GCC image hardlinks have separate closed-role admission.
    # All other roles retain the prior exact single-link file admission.
    stock_check(role in STOCK_TOOL_NAMES, role, "lookup")
    try:
        path = shutil.which(role)
    except OSError:
        raise StockToolHold(role, "lookup") from None
    stock_check(path is not None, role, "lookup")
    try:
        p = Path(path).resolve(strict=True)
    except (OSError, RuntimeError):
        raise StockToolHold(role, "resolve") from None
    try:
        st = p.lstat()
        stock_check(p.resolve(strict=True) == p, role, "resolve", st.st_nlink, st.st_size)
    except (OSError, RuntimeError):
        raise StockToolHold(role, "stat") from None
    stock_check(stat.S_ISREG(st.st_mode), role, "regular", st.st_nlink, st.st_size)
    if role in COMPILER_ALIASES:
        return stock_compiler(role, p, st)
    stock_check(st.st_nlink == 1, role, "link-count", st.st_nlink, st.st_size)
    stock_check(0 <= st.st_size <= WHEEL_CAP, role, "extent", st.st_nlink, st.st_size)
    try:
        observed = pin(p, WHEEL_CAP)
    except (OSError, ValueError, RuntimeError):
        raise StockToolHold(role, "held-identity", st.st_nlink, st.st_size) from None
    return {"role": str(p), "pin": observed}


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


def admitted_libyuv_receipt(plan):
    rows = [row for row in plan["roles"] if row["name"] == LIBYUV_NAME]
    need(len(rows) == 1)
    libyuv_role(rows[0])
    path = INPUT / "libyuv-actual.json"
    before = pin(path, 4096)
    raw = path.read_bytes()
    need((len(raw), hashlib.sha256(raw).hexdigest()) == before == pin(path, 4096))
    doc = json.loads(raw)
    need(
        type(doc) is dict
        and set(doc)
        == {"schema", "name", "sourceCommit", "nativeTreeExpected", "manifestSha256", "archive", "strongTree"}
        and doc["schema"] == "flitz-pillow-libyuv-actual-archive/1"
        and doc["name"] == LIBYUV_NAME
        and doc["sourceCommit"] == LIBYUV_COMMIT
        and doc["nativeTreeExpected"] == LIBYUV_NATIVE_TREE
        and doc["manifestSha256"] == pin(INPUT / "manifest.json", 65536)[1]
        and json.dumps(doc["strongTree"], sort_keys=True) == json.dumps(LIBYUV_STRONG_TREE, sort_keys=True)
        and raw == (json.dumps(doc, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode()
    )
    role = doc["archive"]
    need(
        type(role) is dict
        and set(role) == {"bytes", "sha256"}
        and type(role["bytes"]) is int
        and 0 < role["bytes"] <= LIBYUV_COMPRESSED_CAP
        and type(role["sha256"]) is str
        and re.fullmatch(r"[a-f0-9]{64}", role["sha256"]) is not None
    )
    return (role["bytes"], role["sha256"]), before


def extract_libyuv(raw, destination, epoch):
    """Write only the verified regular/dir roster; transport metadata is not authority."""
    observed, directories, files = parse_libyuv_archive(raw)
    need(type(epoch) is int and epoch == 1792181155 and not os.path.lexists(destination))
    destination.mkdir(mode=0o700)
    for name in directories:
        path = destination / name
        need(path.parent.resolve(strict=True) == path.parent)
        path.mkdir(mode=0o700)
    timestamp = epoch * 1000000000
    for name, mode, data in sorted(files, key=lambda row: row[0]):
        path = destination / name
        need(path.parent.resolve(strict=True) == path.parent)
        permissions = 0o700 if mode == "100755" else 0o600
        flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW
        with os.fdopen(os.open(path, flags, permissions), "wb") as stream:
            need(stream.write(data) == len(data))
        os.utime(path, ns=(timestamp, timestamp), follow_symlinks=False)
        info = path.lstat()
        need(
            stat.S_ISREG(info.st_mode)
            and info.st_nlink == 1
            and stat.S_IMODE(info.st_mode) == permissions
            and info.st_mtime_ns == timestamp
        )
    for name in reversed(directories):
        os.utime(destination / name, ns=(timestamp, timestamp), follow_symlinks=False)
    os.utime(destination, ns=(timestamp, timestamp), follow_symlinks=False)
    return observed


def cache_archive_rows(archive, archive_name):
    """Read the exact immutable cache archive as inert geometry and strong body pins."""
    need(archive_name in CACHE_ARCHIVES)
    root, size, digest = CACHE_ARCHIVES[archive_name]
    need(pin(archive, size) == (size, digest))
    rows = {}
    total = 0
    with tarfile.open(archive, mode="r:*") as stream:
        for member in stream:
            name = name_ok(member.name)
            need(name not in rows and len(rows) < CACHE_MAX_ROLES and name.split("/", 1)[0] == root)
            need(not any(key.startswith(("SCHILY.xattr.", "LIBARCHIVE.xattr.")) for key in member.pax_headers))
            mode = member.mode
            need(0 <= mode <= 0o7777)
            if member.isdir():
                if mode & 0o7000:
                    need(name in CACHE_NASM_SETGID and archive_name == "nasm-3.02.tar.gz" and mode == 0o2775)
                else:
                    need(name not in CACHE_NASM_SETGID)
                need(member.size == 0)
                rows[name] = ("dir", mode, 0, "")
            elif member.issym():
                need(member.size == 0 and mode == 0o777 and CACHE_LINKS.get(name) == member.linkname)
                rows[name] = ("symlink", mode, 0, member.linkname)
            else:
                need(member.isfile() and not mode & 0o7000 and 0 <= member.size <= ARCHIVE_CAP - total)
                total += member.size
                source = stream.extractfile(member)
                need(source is not None)
                with source:
                    seen = 0
                    h = hashlib.sha256()
                    while block := source.read(65536):
                        seen += len(block)
                        need(seen <= member.size)
                        h.update(block)
                    need(seen == member.size)
                rows[name] = ("file", mode, seen, h.hexdigest())
    # bzip2 has one implicit root; the ordinary tar child inherits private umask 027.
    if root not in rows:
        need(archive_name == "bzip2-1.0.8.tar.gz")
        rows[root] = ("dir", 0o750, 0, "")
    need(rows[root][0] == "dir")
    expected_links = {name: target for name, target in CACHE_LINKS.items() if name.split("/", 1)[0] == root}
    need({name: row[3] for name, row in rows.items() if row[0] == "symlink"} == expected_links)
    observed_special = {name for name, row in rows.items() if row[1] & 0o7000}
    need(observed_special == (CACHE_NASM_SETGID if archive_name == "nasm-3.02.tar.gz" else set()))
    for name, row in rows.items():
        parent = str(PurePosixPath(name).parent)
        need(name == root or parent in rows and rows[parent][0] == "dir")
        if row[0] == "symlink":
            target = name_ok(str(PurePosixPath(parent) / row[3]))
            need(target in rows and rows[target][0] == "file")
    need(pin(archive, size) == (size, digest))
    return root, rows


def cache_attributes(path):
    names = sorted(os.listxattr(path, follow_symlinks=False))
    need(
        len(names) <= 16
        and not {"system.posix_acl_access", "system.posix_acl_default", "security.capability"}.intersection(names)
    )
    values = []
    for name in names:
        need(0 < len(name) <= 256)
        raw = os.getxattr(path, name, follow_symlinks=False)
        need(len(raw) <= 16384)
        values.append((name, len(raw), hashlib.sha256(raw).hexdigest()))
    return tuple(values)


def cache_disk_rows(parent, root, expected):
    """Exact tree/path/mode/strong bytes/link and copied metadata; never traverse symlinks."""
    need(parent.is_absolute() and parent.resolve(strict=True) == parent and parent.is_dir())
    pending = [parent / root]
    observed = {}
    held_directories = {}
    while pending:
        path = pending.pop()
        name = path.relative_to(parent).as_posix()
        need(name in expected and name not in observed and len(observed) < CACHE_MAX_ROLES)
        prior = path.lstat()
        mode = stat.S_IMODE(prior.st_mode)
        need(path.parent.resolve(strict=True) == path.parent)
        if stat.S_ISDIR(prior.st_mode):
            need(path.resolve(strict=True) == path)
            held_directories[path] = compiler_stamp(prior)
            with os.scandir(path) as iterator:
                for entry in iterator:
                    pending.append(path / entry.name)
                    need(len(pending) + len(observed) <= CACHE_MAX_ROLES)
            record = ("dir", mode, 0, "")
        elif stat.S_ISREG(prior.st_mode):
            need(prior.st_nlink == 1 and 0 <= prior.st_size <= ARCHIVE_CAP)
            extent, digest = pin(path, prior.st_size)
            record = ("file", mode, extent, digest)
        else:
            need(stat.S_ISLNK(prior.st_mode) and prior.st_nlink == 1)
            record = ("symlink", mode, 0, os.readlink(path))
        need(record == expected[name])
        attributes = cache_attributes(path)
        need(compiler_stamp(path.lstat()) == compiler_stamp(prior))
        observed[name] = (*record, prior.st_uid, prior.st_gid, prior.st_mtime_ns, attributes)
    need(set(observed) == set(expected))
    for path, prior in held_directories.items():
        need(compiler_stamp(path.lstat()) == prior)
    return observed


def absent_cache_destination(parent, root):
    need(parent.is_absolute() and parent.resolve(strict=True) == parent and parent.is_dir())
    need(name_ok(root) == root and "/" not in root)
    destination = parent / root
    need(not os.path.lexists(destination))
    return destination


def cache_copy_command(mode, archive_name):
    global CACHE_PHASE
    CACHE_PHASE = "context"
    need(
        mode in ("--cache-pre", "--cache-copy")
        and sys.flags.isolated
        and sys.flags.no_site
        and sys.flags.dont_write_bytecode
    )
    need(os.getuid() == os.geteuid() == 0 and os.getgid() == os.getegid() and set(os.getgroups()) <= {os.getegid()})
    need(Path(__file__).resolve(strict=True) == INPUT / "build.py" and INPUT.resolve(strict=True) == INPUT)
    need(CACHE_WORK.resolve(strict=True) == CACHE_WORK)
    scratch = CACHE_WORK / "arch_tmp"
    need(Path.cwd().resolve(strict=True) == (CACHE_WORK if mode == "--cache-pre" else scratch))
    CACHE_PHASE = "cache-role"
    need(archive_name in CACHE_ARCHIVES)
    root, size, digest = CACHE_ARCHIVES[archive_name]
    archive = CACHE_WORK / "pillow-depends-main" / archive_name
    need(pin(INPUT / "cache" / archive_name, size) == pin(archive, size) == (size, digest))
    CACHE_PHASE = "archive-members"
    observed_root, expected = cache_archive_rows(archive, archive_name)
    need(observed_root == root)
    CACHE_PHASE = "destination-absent"
    destination = absent_cache_destination(CACHE_WORK, root)
    if mode == "--cache-pre":
        if os.path.lexists(scratch):
            info = scratch.lstat()
            need(stat.S_ISDIR(info.st_mode) and scratch.resolve(strict=True) == scratch and info.st_uid == os.geteuid())
        return
    CACHE_PHASE = "source-tree"
    need(scratch.resolve(strict=True) == scratch and {entry.name for entry in scratch.iterdir()} == {root})
    source = scratch / root
    original = cache_disk_rows(scratch, root, expected)
    need(all(row[4:6] == (os.geteuid(), os.getegid()) for row in original.values()))
    CACHE_PHASE = "stock-cp"
    cp = stock_tool("cp")
    need(cp["role"] == str(CACHE_CP) and CACHE_CP.resolve(strict=True) == CACHE_CP)
    need(cp["pin"] == (int(os.environ["FLITZ_CACHE_CP_BYTES"]), os.environ["FLITZ_CACHE_CP_SHA256"]))
    for directory in (Path("/usr"), Path("/usr/bin")):
        need(directory.resolve(strict=True) == directory)
        compiler_permission(directory, directory.lstat(), directory=True)
    compiler_permission(CACHE_CP, CACHE_CP.lstat())
    CACHE_PHASE = "copy"
    need(absent_cache_destination(CACHE_WORK, root) == destination)
    destination.mkdir(mode=0o700)
    need(destination.resolve(strict=True) == destination and not list(destination.iterdir()))
    result = subprocess.run(
        [str(CACHE_CP), "-a", "-T", "--", str(source), str(destination)],
        cwd=CACHE_WORK,
        env={"PATH": "/usr/bin:/bin", "LC_ALL": "C", "LANG": "C"},
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        timeout=120,
        check=False,
    )
    need(result.returncode == 0)
    CACHE_PHASE = "post-copy"
    need(cache_disk_rows(scratch, root, expected) == original == cache_disk_rows(CACHE_WORK, root, expected))
    need(pin(INPUT / "cache" / archive_name, size) == pin(archive, size) == (size, digest))
    need(stock_tool("cp") == cp)
    compiler_permission(CACHE_CP, CACHE_CP.lstat())


def apply_cache_script(path, before_pin, after_pin, edits):
    need(pin(path) == before_pin)
    old = path.read_text(encoding="utf-8")
    new = old
    for before, after, count in edits:
        need(new.count(before) == count)
        new = new.replace(before, after)
    path.write_text(new, encoding="utf-8")
    need(pin(path) == after_pin)


def input_roles(plan):
    rows = plan["roles"]
    need(type(rows) is list and len(rows) == 61)
    libyuv_actual, receipt_pin = admitted_libyuv_receipt(plan)
    roster = {}
    for row in rows:
        name = name_ok(row["name"])
        need(
            name not in roster
            and type(row["bytes"]) is int
            and 0 < row["bytes"] <= ARCHIVE_CAP
            and re.fullmatch(r"[a-f0-9]{64}", row["sha256"]) is not None
        )
        expected = libyuv_actual if name == LIBYUV_NAME else (row["bytes"], row["sha256"])
        if name != LIBYUV_NAME:
            need("compressionAdmission" not in (row.get("provenance") or {}))
        need(pin(INPUT / name, expected[0]) == expected)
        roster[name] = expected
    for name, expected in REPO_ROLES.items():
        need(pin(INPUT / name, expected[0]) == expected)
    closure = set(roster) | set(REPO_ROLES) | {"manifest.json", "build.py", "libyuv-actual.json"}
    files = set()
    for path in INPUT.rglob("*"):
        need(not path.is_symlink() and (path.is_dir() or path.is_file()))
        if path.is_file():
            files.add(path.relative_to(INPUT).as_posix())
    need(files == closure and pin(INPUT / "libyuv-actual.json", 4096) == receipt_pin)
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
        if label == "publisher-dependencies":
            matches = []
            raw = stderr.read_bytes()
            need((len(raw), hashlib.sha256(raw).hexdigest()) == receipt["stderr"])
            for line in raw.decode("ascii", "replace").splitlines():
                row = re.fullmatch(r"PILLOW_CACHE_COPY_HOLD role=([A-Za-z0-9._-]+) predicate=([a-z-]+)", line)
                if row and row[1] in (*CACHE_ARCHIVES, "UNASSESSED") and row[2] in CACHE_PREDICATES:
                    matches.append((row[1], row[2]))
            if len(matches) == 1:
                role, predicate = matches[0]
                print(f"PILLOW_SECURITY_WHEEL_CACHE_HOLD role={role} predicate={predicate}", flush=True)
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


def library_role_observation(role, directory, *, uid=0, gid=0):
    """Fixed stock directory predicate; no missing, symlink or permission exception."""
    stock_check(role in GCC_LIBRARY_ROLES, role, "library-lstat")
    try:
        info = directory.lstat()
    except FileNotFoundError:
        raise StockToolHold(role, "library-absent") from None
    except OSError:
        raise StockToolHold(role, "library-lstat") from None
    try:
        stock_check(directory.resolve(strict=True) == directory, role, "library-resolve", info.st_nlink, info.st_size)
    except (OSError, RuntimeError):
        raise StockToolHold(role, "library-resolve", info.st_nlink, info.st_size) from None
    try:
        compiler_permission(directory, info, directory=True, uid=uid, gid=gid)
    except CompilerIdentityHold as error:
        predicate = error.args[0]
        if predicate not in ("compiler-owner-mode", "compiler-kind-exec", "compiler-acl-capability"):
            predicate = "library-permission-io"
        raise StockToolHold(role, predicate, info.st_nlink, info.st_size) from None
    except (OSError, ValueError, RuntimeError):
        raise StockToolHold(role, "library-permission-io", info.st_nlink, info.st_size) from None
    try:
        stock_check(
            directory.resolve(strict=True) == directory and compiler_stamp(directory.lstat()) == compiler_stamp(info),
            role,
            "library-repeat",
            info.st_nlink,
            info.st_size,
        )
    except (OSError, RuntimeError):
        raise StockToolHold(role, "library-repeat", info.st_nlink, info.st_size) from None
    return compiler_stamp(info)


def optional_library_observation(role, directory, parent, parent_identity, *, uid=0, gid=0):
    """Only the fixed dyninst leaf may be absent under its exact admitted parent."""
    expected = {
        "gcc-library-lib64-dyninst": ("lib64", "gcc-library-lib64"),
        "gcc-library-lib-dyninst": ("lib", "gcc-library-lib"),
    }.get(role)
    stock_check(expected is not None, role, "library-parent-scope")
    parent_name, parent_role = expected
    stock_check(
        parent.is_absolute() and parent.name == parent_name and directory == parent / "dyninst",
        role,
        "library-parent-scope",
    )

    def parent_repeat():
        try:
            actual = library_role_observation(parent_role, parent, uid=uid, gid=gid)
        except StockToolHold:
            raise StockToolHold(role, "library-parent-custody") from None
        stock_check(actual == parent_identity, role, "library-parent-custody")

    parent_repeat()
    try:
        directory.lstat()
    except FileNotFoundError as error:
        stock_check(error.errno == errno.ENOENT, role, "library-lstat")
        parent_repeat()
        try:
            directory.lstat()
        except FileNotFoundError as repeat:
            stock_check(repeat.errno == errno.ENOENT, role, "library-lstat")
            parent_repeat()
            return ("ABSENT", parent_identity)
        except OSError:
            raise StockToolHold(role, "library-lstat") from None
        raise StockToolHold(role, "library-repeat") from None
    except OSError:
        raise StockToolHold(role, "library-lstat") from None
    observed = library_role_observation(role, directory, uid=uid, gid=gid)
    parent_repeat()
    return ("PRESENT", observed)


def stock_admission():
    pythome = STOCK_PYTHON.parent.parent
    for role, name in (("python.h", "Python.h"), ("pyconfig.h", "pyconfig.h")):
        try:
            present = (pythome / "include/python3.14" / name).is_file()
        except OSError:
            raise StockToolHold(role, "header-present") from None
        stock_check(present, role, "header-present")
    stock_check(os.environ.get("PATH") == STOCK_IMAGE_PATH, "gcc", "lookup")
    stock_check(os.environ.get("DEVTOOLSET_ROOTPATH") == str(GCC_PREFIX.parent), "gcc", "lookup")
    stock_check(os.environ.get("LD_LIBRARY_PATH") == ":".join(GCC_IMAGE_LIBRARY_PATH), "gcc", "lookup")
    image_tools = {role: stock_tool(role) for role in STOCK_TOOL_NAMES}
    try:
        need(image_tools["cp"]["role"] == str(CACHE_CP) and CACHE_CP.resolve(strict=True) == CACHE_CP)
        for directory in (Path("/usr"), Path("/usr/bin")):
            need(directory.resolve(strict=True) == directory)
            compiler_permission(directory, directory.lstat(), directory=True)
        compiler_permission(CACHE_CP, CACHE_CP.lstat())
    except (OSError, RuntimeError, ValueError):
        raise StockToolHold("cp", "held-identity") from None
    # Same exact child PATH as the later closed supplier build environment.
    for role in COMPILER_ALIASES:
        need(Path(shutil.which(role, path=STOCK_CHILD_PATH)).resolve(strict=True) == Path(image_tools[role]["role"]))
    required_libraries = tuple(
        library_role_observation(role, Path(directory))
        for role, directory in zip(GCC_REQUIRED_LIBRARY_ROLES, GCC_CHILD_LIBRARY_PATH, strict=True)
    )
    optional_libraries = tuple(
        optional_library_observation(role, Path(directory), Path(parent), parent_identity)
        for role, directory, parent, parent_identity in zip(
            GCC_OPTIONAL_LIBRARY_ROLES,
            GCC_OPTIONAL_LIBRARY_PATH,
            GCC_CHILD_LIBRARY_PATH,
            required_libraries,
            strict=True,
        )
    )
    return image_tools, (required_libraries, optional_libraries)


# Fixed inert FriBiDi metadata profile for the exact admitted publisher image.
# This is not a loader, ELF verifier, installed-package proof or license grant.
FRIBIDI_NAMES = ("libfribidi.so", "libfribidi.so.0", "libfribidi.dylib")
FRIBIDI_DIRS = (*GCC_CHILD_LIBRARY_PATH, "/lib64", "/usr/lib64", "/lib", "/usr/lib", "/usr/local/lib")
FRIBIDI_ROLES = tuple(directory + "/" + name for directory in FRIBIDI_DIRS for name in FRIBIDI_NAMES)
FRIBIDI_NOTICES = ("/usr/share/licenses/fribidi/COPYING", "/usr/share/doc/fribidi/COPYING")
FRIBIDI_SYMBOLS = (
    ("fribidi_unicode_to_charset", 2),
    ("fribidi_charset_to_unicode", 2),
    ("fribidi_get_bidi_types", 2),
    ("fribidi_get_par_direction", 2),
    ("fribidi_get_par_embedding_levels", 2),
    ("fribidi_version_info", 1),
    ("fribidi_get_par_embedding_levels_ex", 2),
    ("fribidi_get_bracket_types", 2),
)
FRIBIDI_CACHE = "/etc/ld.so.cache"
FRIBIDI_FILE_CAP = 32 * 1024 * 1024
FRIBIDI_TOTAL_CAP = 64 * 1024 * 1024
FRIBIDI_MARKER = "PILLOW_SECURITY_WHEEL_FRIBIDI_METADATA "
FRIBIDI_SCHEMA = "flitz-pillow-fribidi-metadata/1"


def fribidi_cstring(raw, start, end):
    need(type(raw) is bytes and 0 <= start < end <= len(raw))
    stop = raw.find(b"\0", start, min(end, start + 1025))
    need(stop >= start)
    return raw[start:stop]


def fribidi_extent(raw, start, size):
    need(0 <= start <= len(raw) and 0 <= size <= len(raw) - start)
    return start + size


def fribidi_elf(raw):
    """Recognize only bounded little-endian x86-64 ELF shared-object metadata."""
    need(type(raw) is bytes and 64 <= len(raw) <= FRIBIDI_FILE_CAP)
    need(raw[:7] == b"\x7fELF\x02\x01\x01")
    (_ident, kind, machine, version, _entry, phoff, shoff, _flags, ehsize, phsize, phnum, shsize, shnum, shstrndx) = (
        struct.unpack_from("<16sHHIQQQIHHHHHH", raw)
    )
    need((kind, machine, version, ehsize, phsize, shsize) == (3, 62, 1, 64, 56, 64))
    need(1 <= phnum <= 256 and 1 <= shnum <= 4096 and 0 < shstrndx < shnum)
    need(phoff >= 64 and shoff >= 64)
    phend = fribidi_extent(raw, phoff, phnum * phsize)
    shend = fribidi_extent(raw, shoff, shnum * shsize)
    need(phend <= shoff or shend <= phoff)
    for i in range(phnum):
        (_kind, _flags, offset, _va, _pa, filesz, memsz, _align) = struct.unpack_from(
            "<IIQQQQQQ", raw, phoff + i * phsize
        )
        fribidi_extent(raw, offset, filesz)
        need(filesz <= memsz)
    sections = tuple(struct.unpack_from("<IIQQQQIIQQ", raw, shoff + i * shsize) for i in range(shnum))
    need(sections[0] == (0,) * 10)
    for _name, section_type, _flags, _address, offset, size, link, _info, align, _entsize in sections[1:]:
        need(link < shnum and (align == 0 or align & (align - 1) == 0))
        if section_type != 8:  # NOBITS occupies no file extent.
            fribidi_extent(raw, offset, size)
    need(sections[shstrndx][1] == 3)
    dyn = [s for s in sections if s[1] == 6]
    syms = [s for s in sections if s[1] == 11]
    need(len(dyn) == len(syms) == 1)

    def linked_strings(section):
        table = sections[section[6]]
        need(table[1] == 3 and 0 < table[5] <= 4 * 1024 * 1024)
        start, end = table[4], fribidi_extent(raw, table[4], table[5])
        need(raw[start] == raw[end - 1] == 0)
        return start, end

    d, s = dyn[0], syms[0]
    need(d[9] == 16 and d[5] % 16 == 0 and 1 <= d[5] // 16 <= 4096)
    need(s[9] == 24 and s[5] % 24 == 0 and 1 <= s[5] // 24 <= 65536)
    ds, de = linked_strings(d)
    ss, se = linked_strings(s)
    need((ds, de) == (ss, se))
    sonames = []
    null_seen = False
    for pos in range(d[4], d[4] + d[5], 16):
        tag, value = struct.unpack_from("<qQ", raw, pos)
        if null_seen:
            need(tag == value == 0)
        elif tag == 0:
            need(value == 0)
            null_seen = True
        elif tag == 14:
            sonames.append(fribidi_cstring(raw, ds + value, de))
    need(null_seen and len(sonames) == 1)
    soname = 1 if sonames[0] == b"libfribidi.so.0" else 0
    expected = {name.encode("ascii"): (i, kind) for i, (name, kind) in enumerate(FRIBIDI_SYMBOLS)}
    found = 0
    for pos in range(s[4], s[4] + s[5], 24):
        name_ofs, info, other, section_index, _value, _size = struct.unpack_from("<IBBHQQ", raw, pos)
        name = fribidi_cstring(raw, ss + name_ofs, se)
        role = expected.get(name)
        if role is None or section_index == 0:
            continue
        index, symbol_type = role
        if not (info >> 4 in (1, 2) and info & 15 == symbol_type and other & 3 in (0, 3)):
            continue
        need(section_index < shnum)
        # Multiple versioned definitions cannot prove runtime selection.
        # This bit denotes nominal presence only, never symbol-version resolution.
        found |= 1 << index
    return soname, found & 63, found >> 6


def fribidi_cache(raw):
    """Inert glibc 2.28 new/compat cache geometry; unknown layouts are held."""
    need(type(raw) is bytes and 48 <= len(raw) <= 4 * 1024 * 1024)
    modern = b"glibc-ld.so.cache1.1"
    base = 0
    old_start = old_end = 0
    if raw.startswith(b"ld.so-1.7.0"):
        need(len(raw) >= 16 and raw[11] == 0)
        old_count = struct.unpack_from("<I", raw, 12)[0]
        need(old_count <= 32768)
        old_start = 16
        old_end = fribidi_extent(raw, old_start, old_count * 12)
        base = (old_end + 7) & ~7
        need(base <= len(raw) and not any(raw[old_end:base]))
    need(raw[base : base + 20] == modern and base + 48 <= len(raw))
    count, strings = struct.unpack_from("<II", raw, base + 20)
    need(count <= 32768 and not any(raw[base + 28 : base + 48]))
    entries_start = base + 48
    strings_start = fribidi_extent(raw, entries_start, count * 24)
    strings_end = fribidi_extent(raw, strings_start, strings)
    need(strings_end == len(raw))
    known = {name.encode("ascii") for name in FRIBIDI_NAMES}
    paths = {path.encode("ascii") for path in FRIBIDI_ROLES}
    matches = foreign = 0
    for pos in range(entries_start, strings_start, 24):
        _flags, key, value, _osversion, _hwcap = struct.unpack_from("<iIIIQ", raw, pos)
        need(base + key >= strings_start and base + value >= strings_start)
        name = fribidi_cstring(raw, base + key, strings_end)
        path = fribidi_cstring(raw, base + value, strings_end)
        need(name and path.startswith(b"/"))
        if name in known:
            matches += 1
            foreign += path not in paths
    # In compat layout, old indices are relative to the old table end.
    # Validate that they address the same bounded modern string region.
    for pos in range(old_start, old_end, 12):
        _flags, key, value = struct.unpack_from("<iII", raw, pos)
        need(old_end + key >= strings_start and old_end + value >= strings_start)
        need(fribidi_cstring(raw, old_end + key, strings_end))
        need(fribidi_cstring(raw, old_end + value, strings_end).startswith(b"/"))
    return count, matches, foreign


def fribidi_protected(info, fd, *, directory):
    need(info.st_uid == info.st_gid == 0 and not stat.S_IMODE(info.st_mode) & 0o7022)
    need(stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode) and info.st_nlink == 1)
    need(
        not set(os.listxattr(fd)).intersection(
            {"system.posix_acl_access", "system.posix_acl_default", "security.capability"}
        )
    )


def fribidi_lstat(parent, name):
    try:
        return os.stat(name, dir_fd=parent, follow_symlinks=False)
    except FileNotFoundError as error:
        need(error.errno == errno.ENOENT)
        return None


def fribidi_exclusive_owner():
    """Controlled Linux actor only; no concurrent Python owner or custom signal handler."""
    need(sys.platform == "linux" and os.name == "posix")
    pid = str(os.getpid())
    names = []
    with os.scandir("/proc/self/task") as entries:
        for entry in entries:
            need(not names and entry.name == pid)
            names.append(entry.name)
    need(names == [pid])
    # subprocess already loaded signal in this fixed interpreter. No new import.
    stock_signal = sys.modules.get("signal")
    need(type(stock_signal) is type(sys) and stock_signal.__name__ == "signal")
    signals = stock_signal.valid_signals()
    need(type(signals) is set and 0 < len(signals) <= 128 and stock_signal.SIGINT in signals)
    for signum in signals:
        handler = stock_signal.getsignal(signum)
        need(
            handler is stock_signal.SIG_DFL
            or handler is stock_signal.SIG_IGN
            or (signum == stock_signal.SIGINT and handler is stock_signal.default_int_handler)
        )
    need(sys.modules.get("signal") is stock_signal)


FRIBIDI_DIRECTORY_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
FRIBIDI_FILE_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC


def fribidi_take(owners, name, flags, parent=None):
    """Reserve before acquiring one exact owner. A null slot is sticky unknown."""
    need(
        type(owners) is list
        and len(owners) < 16
        and all(type(fd) is int and fd >= 3 for fd in owners)
        and len(set(owners)) == len(owners)
        and type(name) is str
        and type(flags) is int
        and flags in (FRIBIDI_DIRECTORY_FLAGS, FRIBIDI_FILE_FLAGS)
    )
    need(
        (parent is None and name == "/" and flags == FRIBIDI_DIRECTORY_FLAGS)
        or (
            type(parent) is int
            and parent in owners
            and name not in ("", ".", "..")
            and "/" not in name
        )
    )
    owners.append(None)
    fd = os.open(name, flags) if parent is None else os.open(name, flags, dir_fd=parent)
    # Never retire an ambiguous descriptor as a new owner or retry the open.
    need(type(fd) is int and fd >= 3 and fd not in owners)
    owners[-1] = fd
    return fd


def fribidi_retire(owners):
    """Pop before one close attempt; unjoined or unverified ownership stays unknown."""
    known = True
    while owners:
        fd = owners.pop()
        if type(fd) is not int or fd < 3 or fd in owners:
            known = False
            continue
        try:
            os.close(fd)
        except BaseException:
            known = False
            continue
        try:
            os.fstat(fd)
        except OSError as error:
            known = known and error.errno == errno.EBADF
        except BaseException:
            known = False
        else:
            known = False
    return known


def fribidi_role(path, maximum, remaining, allow_library_link):
    """Fixed role, no-follow held ancestors, same-held body twice, known closes."""
    need(path in (*FRIBIDI_ROLES, *FRIBIDI_NOTICES, FRIBIDI_CACHE))
    fribidi_exclusive_owner()
    fds = []
    named = []
    marks = []
    try:
        root = fribidi_take(fds, "/", FRIBIDI_DIRECTORY_FLAGS)
        root_info = os.fstat(root)
        fribidi_protected(root_info, root, directory=True)
        marks.append((root, compiler_stamp(root_info)))
        current = root
        pieces = path[1:].split("/")
        # The only directory symlinks admitted are the fixed merged-/usr aliases.
        if pieces[0] in ("lib", "lib64"):
            alias = pieces[0]
            info = fribidi_lstat(root, alias)
            if info is not None and stat.S_ISLNK(info.st_mode):
                target = os.readlink(alias, dir_fd=root)
                need(info.st_uid == info.st_gid == 0 and target in ("usr/" + alias, "/usr/" + alias))
                named.append((root, alias, compiler_stamp(info), target))
                pieces.insert(0, "usr")
        missing = False
        for part in pieces[:-1]:
            info = fribidi_lstat(current, part)
            if info is None:
                named.append((current, part, None, None))
                missing = True
                break
            need(stat.S_ISDIR(info.st_mode))
            stamp = compiler_stamp(info)
            named.append((current, part, stamp, None))
            child = fribidi_take(fds, part, FRIBIDI_DIRECTORY_FLAGS, current)
            need(compiler_stamp(os.fstat(child)) == stamp)
            fribidi_protected(info, child, directory=True)
            marks.append((child, stamp))
            current = child
        raw = None
        status = "ABSENT"
        if not missing:
            name = pieces[-1]
            info = fribidi_lstat(current, name)
            seen = set()
            while info is not None and stat.S_ISLNK(info.st_mode):
                need(allow_library_link and len(seen) < 3 and name not in seen)
                seen.add(name)
                target = os.readlink(name, dir_fd=current)
                need(info.st_uid == info.st_gid == 0)
                need(re.fullmatch(r"libfribidi\.so\.0(?:\.[0-9]{1,3}\.[0-9]{1,3})?", target) is not None)
                named.append((current, name, compiler_stamp(info), target))
                name = target
                info = fribidi_lstat(current, name)
            if info is None:
                named.append((current, name, None, None))
                status = "DANGLING" if seen else "ABSENT"
            else:
                need(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= min(maximum, remaining))
                stamp = compiler_stamp(info)
                named.append((current, name, stamp, None))
                fd = fribidi_take(fds, name, FRIBIDI_FILE_FLAGS, current)
                need(compiler_stamp(os.fstat(fd)) == stamp)
                fribidi_protected(info, fd, directory=False)
                marks.append((fd, stamp))

                def read_once():
                    value = bytearray()
                    while len(value) < info.st_size:
                        chunk = os.read(fd, min(65536, info.st_size - len(value)))
                        need(bool(chunk))
                        value.extend(chunk)
                    need(os.read(fd, 1) == b"" and compiler_stamp(os.fstat(fd)) == stamp)
                    return bytes(value)

                raw = read_once()
                need(os.lseek(fd, 0, os.SEEK_SET) == 0 and read_once() == raw)
                status = "LINK" if seen else "REGULAR"
        for parent, name, expected, target in named:
            actual = fribidi_lstat(parent, name)
            need((None if actual is None else compiler_stamp(actual)) == expected)
            if target is not None:
                need(os.readlink(name, dir_fd=parent) == target)
        for fd, stamp in marks:
            need(compiler_stamp(os.fstat(fd)) == stamp)
        need(compiler_stamp(os.lstat("/")) == compiler_stamp(root_info))
        physical = (tuple((name, mark, target) for _, name, mark, target in named), tuple(mark for _, mark in marks))
        return status, raw, physical
    finally:
        need(fribidi_retire(fds))
        fribidi_exclusive_owner()


def fribidi_observation():
    remaining = FRIBIDI_TOTAL_CAP
    marks = []
    rows = []
    notices = []
    held = 0
    uncertain = False
    for path in (*FRIBIDI_ROLES, FRIBIDI_CACHE, *FRIBIDI_NOTICES):
        is_library = path in FRIBIDI_ROLES
        cap = FRIBIDI_FILE_CAP if is_library else 4 * 1024 * 1024
        status, raw, physical = fribidi_role(path, cap, remaining, is_library)
        marks.append(physical)
        size = len(raw) if raw is not None else 0
        digest = hashlib.sha256(raw).hexdigest() if raw is not None else None
        remaining -= size
        held += size
        if is_library:
            parsed = None
            if raw is not None:
                try:
                    parsed = fribidi_elf(raw)
                except (ValueError, struct.error):
                    uncertain = True
            if status == "DANGLING":
                uncertain = True
            rows.append([status, size, digest, None if parsed is None else list(parsed)])
        elif path == FRIBIDI_CACHE:
            parsed = None
            if raw is not None:
                try:
                    parsed = fribidi_cache(raw)
                except (ValueError, struct.error):
                    uncertain = True
            if parsed is not None and parsed[2] != 0:
                uncertain = True
            cache = [status, size, digest, None if parsed is None else list(parsed)]
        else:
            notices.append([status, size, digest])
    need(0 <= held <= FRIBIDI_TOTAL_CAP and len(rows) == 21 and len(notices) == 2)
    return {
        "schema": FRIBIDI_SCHEMA,
        "state": "HOLD" if uncertain else "OBSERVED",
        "nominal": rows,
        "cache": cache,
        "notices": notices,
        "heldBytes": held,
        "physicalRepeat": True,
        "runtimeLoaded": False,
        "advisoryClosure": False,
    }, tuple(marks)


def fribidi_metadata():
    fribidi_exclusive_owner()
    result, marks = fribidi_observation()
    need(fribidi_observation() == (result, marks))
    fribidi_exclusive_owner()
    return result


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
    fribidi_only = sys.argv[1] == "--stock-fribidi-metadata"
    stock_only = sys.argv[1] == "--stock-preflight" or fribidi_only
    if stock_only:
        need({entry.name for entry in INPUT.iterdir()} == {"build.py", "manifest.json", "repo"})
        need(all(not entry.is_symlink() for entry in INPUT.iterdir()))
    else:
        plan = json.loads((INPUT / "manifest.json").read_bytes())
        need(pin(INPUT / "manifest.json", 65536)[1] == sys.argv[1])
        roles = input_roles(plan)
    need(STOCK_PYTHON.is_file() and sys.implementation.name == "cpython" and sys.version_info[:2] == (3, 14))
    need(not os.path.lexists(WORK / "source") and shutil.disk_usage(WORK).free >= 8 * 1024 * 1024 * 1024)
    PHASE = "stock-toolchain"
    image_tools, library_identities = stock_admission()
    if stock_only:
        if fribidi_only:
            PHASE = "stock-fribidi-metadata"
            observed = fribidi_metadata()
            PHASE = "stock-toolchain"
            need(stock_admission() == (image_tools, library_identities) and not list(OUT.iterdir()))
            PHASE = "stock-fribidi-metadata"
            print(
                FRIBIDI_MARKER + json.dumps(observed, sort_keys=True, separators=(",", ":"), ensure_ascii=True),
                flush=True,
            )
            need(observed["state"] == "OBSERVED")
            return
        need(stock_admission() == (image_tools, library_identities) and not list(OUT.iterdir()))
        dyninst64, dyninst = library_identities[1]
        print(
            "PILLOW_SECURITY_WHEEL_STOCK_PREFLIGHT state=OBSERVED tools=11 required_library_dirs=2 "
            f"dyninst_lib64={dyninst64[0]} dyninst_lib={dyninst[0]} source_execution=NO",
            flush=True,
        )
        return
    receipts = []
    home = WORK / "home"
    home.mkdir(mode=0o700)
    env = {
        "HOME": str(home),
        "PATH": STOCK_CHILD_PATH,
        "CC": image_tools["gcc"]["role"],
        "CXX": image_tools["g++"]["role"],
        "FLITZ_CACHE_CP_BYTES": str(image_tools["cp"]["pin"][0]),
        "FLITZ_CACHE_CP_SHA256": image_tools["cp"]["pin"][1],
        "LD_LIBRARY_PATH": ":".join(GCC_CHILD_LIBRARY_PATH),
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
    for role in COMPILER_ALIASES:
        need(Path(shutil.which(role, path=env["PATH"])).resolve(strict=True) == Path(image_tools[role]["role"]))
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
    for role in COMPILER_ALIASES:
        need(Path(shutil.which(role, path=env["PATH"])).resolve(strict=True) == Path(image_tools[role]["role"]))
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
    aom_path = INPUT / "nested/aom.tar.gz"
    admitted_aom = verify_nested_archive(aom_path, "aom", "libaom-3.14.1")
    aom_rows = [row for row in plan["roles"] if row["name"] == "nested/aom.tar.gz"]
    need(len(aom_rows) == 1 and aom_rows[0]["provenance"]["verifiedStrongTree"] == admitted_aom)
    location = extract(aom_path, nested / "aom-release")
    need(set(item.name for item in location.iterdir()) == {"libaom-3.14.1"})
    (location / "libaom-3.14.1").rename(nested / "aom")
    need(verify_nested_directory(nested / "aom", "aom") == admitted_aom)
    write_json(OUT / "aom-source-tree.json", admitted_aom)
    libyuv_actual, libyuv_receipt_pin = admitted_libyuv_receipt(plan)
    libyuv_path = INPUT / LIBYUV_NAME
    libyuv_raw = libyuv_path.read_bytes()
    need(
        (len(libyuv_raw), hashlib.sha256(libyuv_raw).hexdigest())
        == libyuv_actual
        == pin(libyuv_path, LIBYUV_COMPRESSED_CAP)
    )
    admitted_libyuv = extract_libyuv(libyuv_raw, nested / "libyuv", plan["sourceDateEpoch"])
    need(
        admitted_libyuv == LIBYUV_STRONG_TREE
        and verify_nested_directory(nested / "libyuv", "libyuv") == admitted_libyuv
        and pin(INPUT / "libyuv-actual.json", 4096) == libyuv_receipt_pin
    )
    write_json(OUT / "libyuv-source-tree.json", admitted_libyuv)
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
    apply_cache_script(script, PATCH_AFTER, CACHE_WHEEL_AFTER, CACHE_WHEEL_EDITS)
    common = source / "wheels/multibuild/common_utils.sh"
    library = source / "wheels/multibuild/library_builders.sh"
    apply_cache_script(common, CACHE_COMMON_BEFORE, CACHE_COMMON_AFTER, CACHE_COMMON_EDITS)
    apply_cache_script(library, CACHE_LIBRARY_BEFORE, CACHE_LIBRARY_AFTER, CACHE_LIBRARY_EDITS)
    # This package-manager removal is the publisher's ordinary prerequisite inside the
    # disposable pinned image, not the host. Network is disabled by the independent launcher.
    for role in COMPILER_ALIASES:
        need(Path(shutil.which(role, path=env["PATH"])).resolve(strict=True) == Path(image_tools[role]["role"]))
    run("publisher-dependencies", ["/bin/bash", "-e", "-o", "pipefail", str(script)], source, env, 3600, receipts)
    for role in COMPILER_ALIASES:
        need(Path(shutil.which(role, path=env["PATH"])).resolve(strict=True) == Path(image_tools[role]["role"]))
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
    # Repeat the same exact admitted tool roles after the private build.
    try:
        need(stock_admission() == (image_tools, library_identities))
    except StockToolHold:
        raise ValueError("stock tool repeat") from None
    for role in COMPILER_ALIASES:
        need(Path(shutil.which(role, path=env["PATH"])).resolve(strict=True) == Path(image_tools[role]["role"]))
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
    if len(sys.argv) == 3 and sys.argv[1] in ("--cache-pre", "--cache-copy"):
        try:
            cache_copy_command(sys.argv[1], sys.argv[2])
        except (
            OSError,
            ValueError,
            TypeError,
            KeyError,
            RuntimeError,
            UnicodeError,
            subprocess.SubprocessError,
            tarfile.TarError,
        ):
            role = sys.argv[2] if sys.argv[2] in CACHE_ARCHIVES else "UNASSESSED"
            predicate = CACHE_PHASE if CACHE_PHASE in CACHE_PREDICATES else "context"
            print(f"PILLOW_CACHE_COPY_HOLD role={role} predicate={predicate}", file=sys.stderr, flush=True)
            raise SystemExit(78) from None
        raise SystemExit(0)
    try:
        main()
    except StockToolHold as error:
        need(PHASE == "stock-toolchain" and error.role in STOCK_ROLES and error.predicate in STOCK_PREDICATES)
        print(
            f"PILLOW_SECURITY_WHEEL_STOCK_HOLD role={error.role} predicate={error.predicate} "
            f"links={error.links} extent={error.size}",
            flush=True,
        )
        print(
            "PILLOW_SECURITY_WHEEL state=HOLD phase=stock-toolchain "
            "distribution=NO production_lock=NO advisory_closure=NO",
            flush=True,
        )
        raise SystemExit(78) from None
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
