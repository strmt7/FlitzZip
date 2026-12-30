#!/usr/bin/env python3
"""Exact independent Win32 read-only source graph, never a native build."""

from __future__ import annotations

import hashlib
import os
import re
import shlex
import stat
import unittest
from pathlib import Path
from types import SimpleNamespace

ROLE_PINS = (
    (
        "clean_product_user_root/flzip_clean_cli.cpp",
        25431,
        "0c668e7b614c1ff6954c7c3d85bc9100fbb01950513aa46be97ee2e64d82e220",
    ),
    (
        "clean_product_user_root/flzip_clean_cli.hpp",
        9659,
        "edb5d5fb68091f94f7d6ae178a7b989c67bfa85de7cbefe42b2e37e3d3df4d78",
    ),
    (
        "clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp",
        12686,
        "a0bed49e2138b48390fcb499261fdfa9bd84be7aa50846f509c9c0e4a4cb3b28",
    ),
    (
        "clean_product/flzip_raw_multi.cpp",
        15362,
        "3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1",
    ),
    (
        "clean_product/flzip_raw_multi.hpp",
        2451,
        "60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847",
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.cpp",
        30340,
        "d6acd7b31c0acf7b417276ed6f2dc264fead0086475f8b9daceb805881bc2de1",
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.hpp",
        6279,
        "f9b9dae0cbfc765c3ed0a658ee31f3246ce3fde123a58217600115936fed32d8",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        12929,
        "cf0f060cb3fb89b6a3aa975fc5b2bc18061efc19870f5fddff443c27dd7b07e4",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
        30088,
        "91598c7cc44877643e1b31d22d90a17a11a79de6f1a8ac1745c7f56dd6a92570",
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
        10633,
        "5116ac22663b4fe6fc6e180b46d8c45066c3b46e77e7495f9253fd0b7d00133b",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot.cpp",
        29915,
        "054d8e92c730fdee7a6c445066166f6dafc5bb0f1b826078dcf8e8da84abebaf",
    ),
    (
        "clean_product_user_root/flzip_user_root_snapshot.hpp",
        16277,
        "3f071a72e8c9c1d503b04a259d01a3445e767bd7c568dcd04f47a5478c8d104d",
    ),
    (
        "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp",
        14635,
        "ffc930d164ddb8953a4d0b6d03f751fd0b2aca8d6c3c56c848d458a834b7854c",
    ),
    (
        "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp",
        4167,
        "81d713d5f0094e4f42a261c8184cb008405f8d71ef453d135ff9f7dd6242204b",
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.cpp",
        11019,
        "d0796165a6359e3cfeec7b9099fc27d23f35c30c483af65cefdfa5831052ae8a",
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.hpp",
        2729,
        "835b58dc4266151ce3806c55b6e5d9ad67772733211bbfbc2d1b275644b2f256",
    ),
    (
        "clean_product_user_root_win32/CMakeLists.txt",
        14252,
        "618c55ee92f0182ce670631639bb07e4cc45b1cd0541efc48bcf292c554f300a",
    ),
    (
        "clean_product_user_root_win32/README.md",
        3142,
        "e5a756bf5f6795d0d6dbee43af904e1d0caeb9d1e169770b90e0f8d35ed47461",
    ),
)
QUOTE_EDGES = (
    ("clean_product_user_root/flzip_clean_cli.cpp", ("clean_product_user_root/flzip_clean_cli.hpp",)),
    ("clean_product_user_root/flzip_clean_cli.hpp", ("clean_product_user_root/flzip_user_root_snapshot.hpp",)),
    (
        "clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp",
        (
            "clean_product_user_root/flzip_clean_cli.hpp",
            "clean_product_user_root/flzip_user_root_archive_reader.hpp",
            "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp",
        ),
    ),
    ("clean_product/flzip_raw_multi.cpp", ("clean_product/flzip_raw_multi.hpp",)),
    ("clean_product/flzip_raw_multi.hpp", ()),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.cpp",
        ("clean_product_user_root/flzip_user_root_archive_reader.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_archive_reader.hpp",
        (
            "clean_product_user_root/flzip_clean_cli.hpp",
            "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        ),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
        ("clean_product_user_root/flzip_user_root_win32_records.hpp",),
    ),
    ("clean_product_user_root/flzip_user_root_snapshot.cpp", ("clean_product_user_root/flzip_user_root_snapshot.hpp",)),
    ("clean_product_user_root/flzip_user_root_snapshot.hpp", ("clean_product/flzip_raw_multi.hpp",)),
    (
        "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp",
        ("clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp",),
    ),
    (
        "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp",
        ("clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.cpp",
        ("clean_product_user_root/flzip_user_root_win32_records.hpp",),
    ),
    (
        "clean_product_user_root/flzip_user_root_win32_records.hpp",
        ("clean_product_user_root/flzip_user_root_snapshot.hpp",),
    ),
)
TARGET_SOURCES = (
    "${clean_win32_raw}/flzip_raw_multi.cpp",
    "${clean_win32_raw}/flzip_raw_multi.hpp",
    "${clean_win32_shared}/flzip_user_root_snapshot.cpp",
    "${clean_win32_shared}/flzip_user_root_snapshot.hpp",
    "${clean_win32_shared}/flzip_user_root_win32_records.cpp",
    "${clean_win32_shared}/flzip_user_root_win32_records.hpp",
    "${clean_win32_shared}/flzip_user_root_native_adapter_records.cpp",
    "${clean_win32_shared}/flzip_user_root_native_adapter_records.hpp",
    "${clean_win32_shared}/flzip_clean_cli.cpp",
    "${clean_win32_shared}/flzip_clean_cli.hpp",
    "${clean_win32_shared}/flzip_user_root_native_adapter_backend.hpp",
    "${clean_win32_shared}/flzip_user_root_archive_reader.cpp",
    "${clean_win32_shared}/flzip_user_root_archive_reader.hpp",
    "flzip_user_root_win32_archive_calls.cpp",
    "flzip_user_root_win32_archive_calls.hpp",
    "flzip_clean_windows_readonly_main.cpp",
)
INJECTION_VARIABLES = (
    "CMAKE_TOOLCHAIN_FILE",
    "CMAKE_PROJECT_INCLUDE",
    "CMAKE_PROJECT_INCLUDE_BEFORE",
    "CMAKE_PROJECT_TOP_LEVEL_INCLUDES",
    "CMAKE_PROJECT_FlitzZipCleanReadOnly_INCLUDE",
    "CMAKE_PROJECT_FlitzZipCleanReadOnly_INCLUDE_BEFORE",
    "CMAKE_USER_MAKE_RULES_OVERRIDE",
    "CMAKE_USER_MAKE_RULES_OVERRIDE_CXX",
    "CMAKE_MODULE_PATH",
    "CMAKE_CXX_COMPILER_LAUNCHER",
    "CMAKE_CXX_LINKER_LAUNCHER",
    "CMAKE_CXX_COMPILER_ARG1",
    "CMAKE_SYSROOT",
    "CMAKE_SYSROOT_COMPILE",
    "CMAKE_SYSROOT_LINK",
    "CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES",
    "CMAKE_CXX_STANDARD_LIBRARIES",
    "CMAKE_PREFIX_PATH",
    "CMAKE_PROGRAM_PATH",
    "CMAKE_FIND_ROOT_PATH",
    "CMAKE_CXX_FLAGS_INIT",
    "CMAKE_EXE_LINKER_FLAGS_INIT",
    "CMAKE_CXX_FLAGS",
    "CMAKE_EXE_LINKER_FLAGS",
    "CMAKE_STATIC_LINKER_FLAGS",
    "CMAKE_STATIC_LINKER_FLAGS_INIT",
    "CMAKE_CXX_FLAGS_RELEASE",
    "CMAKE_CXX_FLAGS_RELEASE_INIT",
    "CMAKE_EXE_LINKER_FLAGS_RELEASE",
    "CMAKE_EXE_LINKER_FLAGS_RELEASE_INIT",
    "CMAKE_CXX_FLAGS_DEBUG",
    "CMAKE_EXE_LINKER_FLAGS_DEBUG",
    "CMAKE_CXX_FLAGS_RELWITHDEBINFO",
    "CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO",
    "CMAKE_CXX_FLAGS_MINSIZEREL",
    "CMAKE_EXE_LINKER_FLAGS_MINSIZEREL",
    "CMAKE_MSVC_RUNTIME_LIBRARY",
    "CMAKE_CXX_STANDARD",
    "CMAKE_CXX_EXTENSIONS",
    "CMAKE_CXX_STANDARD_REQUIRED",
    "CMAKE_CXX_COMPILER_ID",
    "CMAKE_CXX_COMPILER_VERSION",
    "CMAKE_CXX_COMPILER_WORKS",
    "CMAKE_CXX_COMPILER_FORCED",
    "CMAKE_TRY_COMPILE_TARGET_TYPE",
    "CMAKE_SYSTEM_NAME",
    "CMAKE_SYSTEM_PROCESSOR",
    "CMAKE_SYSTEM_VERSION",
    "CMAKE_SYSTEM_LIBRARY_PATH",
    "CMAKE_SYSTEM_PREFIX_PATH",
    "CMAKE_INSTALL_PREFIX",
    "CMAKE_BUILD_WITH_INSTALL_RPATH",
    "CMAKE_INSTALL_RPATH",
)
DIRECT_API = (
    ("NtCreateFile", 2),
    ("GetLastError", 4),
    ("SetLastError", 1),
    ("GetCurrentThread", 1),
    ("OpenThreadToken", 1),
    ("GetCurrentProcess", 1),
    ("OpenProcessToken", 1),
    ("GetTokenInformation", 2),
    ("QueryDosDeviceW", 1),
    ("GetDriveTypeW", 1),
    ("GetFileType", 1),
    ("GetFileInformationByHandleEx", 1),
    ("GetFinalPathNameByHandleW", 1),
    ("GetVolumeInformationByHandleW", 1),
    ("SetFilePointerEx", 1),
    ("ReadFile", 1),
    ("CloseHandle", 1),
)
PINS = {path: (extent, digest) for path, extent, digest in ROLE_PINS}
CONVENTIONAL = frozenset(path for path in PINS if path.endswith((".cpp", ".hpp")))
WINDOWS = "clean_product_user_root_win32/"
CONFIG = WINDOWS + "CMakeLists.txt"
BRIDGE = WINDOWS + "flzip_user_root_win32_archive_calls.cpp"
ENTRY = WINDOWS + "flzip_clean_windows_readonly_main.cpp"
AMD64_GUARD = "#if !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC) || defined(_M_IX86)"
REPARSE = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)
EXPECTED_TU_ORDER = (
    "clean_product/flzip_raw_multi.cpp",
    "clean_product_user_root/flzip_user_root_snapshot.cpp",
    "clean_product_user_root/flzip_user_root_win32_records.cpp",
    "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
    "clean_product_user_root/flzip_clean_cli.cpp",
    "clean_product_user_root/flzip_user_root_archive_reader.cpp",
    WINDOWS + "flzip_user_root_win32_archive_calls.cpp",
    WINDOWS + "flzip_clean_windows_readonly_main.cpp",
)


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def ordinary(mark, directory):
    kind = stat.S_ISDIR(mark.st_mode) if directory else stat.S_ISREG(mark.st_mode)
    return kind and not (getattr(mark, "st_file_attributes", 0) & REPARSE)


def mark_of(info, windows):
    """Preserve each full view; require Windows birthtime."""
    mark = (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
        getattr(info, "st_file_attributes", 0),
    )
    if not windows:
        return mark
    birth = getattr(info, "st_birthtime_ns", None)
    require(type(birth) is int, "WIN32_SOURCE_BIRTHTIME")
    return (*mark, birth)


def cross_marks_equal(held, named, windows):
    """Compare fields with corresponding meanings across the two views."""
    extent = 9 if windows else 8
    require(len(held) == len(named) == extent, "WIN32_SOURCE_MARK_SHAPE")
    if windows:
        # Windows path stat reports birthtime in ctime; fstat reports
        # ChangeTime. Each full ctime remains in its own view.
        return held[:6] == named[:6] and held[7:] == named[7:]
    return held == named


def same_view_marks_equal(before, after):
    """Retain every field, including ctime, within each view."""
    return before == after


def verify_body(body, extent, digest):
    require(type(body) is bytes and len(body) == extent, "WIN32_SOURCE_EXTENT")
    require(b"\r" not in body and body.endswith(b"\n"), "WIN32_SOURCE_EOL")
    require(hashlib.sha256(body).hexdigest() == digest, "WIN32_SOURCE_SHA")
    return body


def read_fixed_role(root, role):
    """Only one exact named source role, twice from the same descriptor."""
    require(role in PINS and root.is_absolute(), "WIN32_SOURCE_ROLE")
    require(root.resolve(strict=True) == root and ordinary(root.lstat(), True), "WIN32_SOURCE_ROOT")
    parts = role.split("/")
    require(all(p not in ("", ".", "..") for p in parts), "WIN32_SOURCE_ROLE")
    parent = root
    for part in parts[:-1]:
        parent = parent / part
        require(ordinary(parent.lstat(), True), "WIN32_SOURCE_CHAIN")
    leaf = parent / parts[-1]
    require(leaf.resolve(strict=True) == leaf, "WIN32_SOURCE_CHAIN")
    named = leaf.lstat()
    extent, digest = PINS[role]
    require(ordinary(named, False) and named.st_nlink == 1 and named.st_size == extent, "WIN32_SOURCE_MARK")
    windows = os.name == "nt"
    flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    fd = os.open(leaf, flags)
    try:
        initial = os.fstat(fd)
        require(ordinary(initial, False), "WIN32_SOURCE_MARK")
        held_mark = mark_of(initial, windows)
        named_mark = mark_of(named, windows)
        require(cross_marks_equal(held_mark, named_mark, windows), "WIN32_SOURCE_MARK")

        def consume():
            data = bytearray()
            while len(data) < extent:
                part = os.read(fd, min(extent - len(data), 65536))
                require(bool(part), "WIN32_SOURCE_EOF")
                data.extend(part)
            require(os.read(fd, 1) == b"", "WIN32_SOURCE_EOF")
            return verify_body(bytes(data), extent, digest)

        first = consume()
        require(os.lseek(fd, 0, os.SEEK_SET) == 0, "WIN32_SOURCE_SEEK")
        repeated = consume()
        require(
            first == repeated
            and same_view_marks_equal(held_mark, mark_of(os.fstat(fd), windows))
            and same_view_marks_equal(named_mark, mark_of(leaf.lstat(), windows)),
            "WIN32_SOURCE_REPEAT",
        )
        return first
    finally:
        os.close(fd)


def quoted_edges(bodies):
    """The fixed quote graph only; no preprocessor or include execution."""
    require(set(bodies) == set(PINS), "WIN32_SOURCE_ROLE")
    bases = {path.rsplit("/", 1)[-1]: path for path in CONVENTIONAL}
    require(len(bases) == len(CONVENTIONAL) == 16, "WIN32_GRAPH_ROSTER")
    result = {}
    for path in sorted(CONVENTIONAL):
        names = re.findall(rb'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', bodies[path], flags=re.MULTILINE)
        decoded = tuple(name.decode("ascii") for name in names)
        require(all(name in bases for name in decoded), "WIN32_GRAPH_QUOTE")
        result[path] = tuple(bases[name] for name in decoded)
    require(result == dict(QUOTE_EDGES), "WIN32_GRAPH_QUOTE")
    return result


def tu_closure(edges):
    result = {}
    for path in EXPECTED_TU_ORDER:
        seen = set()
        todo = [path]
        while todo:
            current = todo.pop()
            if current in seen:
                continue
            require(current in edges, "WIN32_GRAPH_QUOTE")
            seen.add(current)
            todo.extend(edges[current])
        result[path] = frozenset(seen)
    return result


def cmake_inventory(raw):
    """Recognize only this fixed independent project's literal source shape."""
    text = raw.decode("ascii")
    option = (
        "option(FLITZZIP_BUILD_CLEAN_WIN32_READONLY\n"
        '  "Build original independent read-only Windows engineering executable" OFF)'
    )
    off = "if(NOT FLITZZIP_BUILD_CLEAN_WIN32_READONLY)"
    project = "project(FlitzZipCleanReadOnly LANGUAGES NONE)"
    enable = "enable_language(CXX)"
    require(text.count(option) == text.count(off) == text.count(enable) == 1, "WIN32_CMAKE_OFF")
    require(text.count(project) == 2, "WIN32_CMAKE_OFF")
    first = text.index(project)
    early = text.find("\n  return()\nendif()", first)
    late = text.rfind(project)
    require(text.index(option) < text.index(off) < first < early < late < text.index(enable), "WIN32_CMAKE_OFF")
    require(
        "cmake_policy(SET CMP0091 NEW)" in text[:late]
        and "cmake_policy(SET CMP0092 NEW)" in text[:late]
        and 'set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")' in text[:late],
        "WIN32_CMAKE_PROFILE",
    )
    start = "foreach(injection IN ITEMS"
    require(text.count(start) == 1, "WIN32_CMAKE_INJECTION")
    injection = text.split(start, 1)[1].split(")", 1)[0].split()
    require(tuple(injection) == INJECTION_VARIABLES and len(set(injection)) == 53, "WIN32_CMAKE_INJECTION")
    pins = re.findall(r'clean_win32_require_exact_role\(\n  "([^"]+)"\n  (\d+) "([0-9a-f]{64})"\)', text)
    require(len(pins) == len(CONVENTIONAL), "WIN32_CMAKE_PINS")
    require(
        {name: (int(extent), digest) for name, extent, digest in pins} == {name: PINS[name] for name in CONVENTIONAL},
        "WIN32_CMAKE_PINS",
    )
    start = "add_executable(FlitzZipCleanReadOnly\n"
    require(
        text.count(start) == 1 and len(re.findall(r"^add_executable\(", text, re.MULTILINE)) == 1, "WIN32_CMAKE_TARGET"
    )
    require(text.index(start) > text.index(enable), "WIN32_CMAKE_TARGET")
    target = text.split(start, 1)[1].split("\nset_target_properties", 1)[0].strip()
    require(target.endswith(")"), "WIN32_CMAKE_TARGET")
    require(tuple(shlex.split(target[:-1])) == TARGET_SOURCES, "WIN32_CMAKE_TARGET")
    require(
        sum(x.endswith(".cpp") for x in TARGET_SOURCES) == sum(x.endswith(".hpp") for x in TARGET_SOURCES) == 8,
        "WIN32_CMAKE_TARGET",
    )
    imports = (
        'set(_clean_win32_imports\n  "${_clean_win32_sdk_um}/kernel32.lib"\n'
        '  "${_clean_win32_sdk_um}/advapi32.lib"\n  "${_clean_win32_sdk_um}/ntdll.lib")'
    )
    link = "target_link_libraries(FlitzZipCleanReadOnly PRIVATE ${_clean_win32_imports})"
    require(text.count(imports) == text.count(link) == 1, "WIN32_CMAKE_LINK")
    forbidden = (
        r"^\s*(?:add_library|add_test|enable_testing|install|add_subdirectory|find_package|"
        r"FetchContent_Declare|ExternalProject_Add|execute_process|add_custom_command|add_custom_target)\("
        r"|^\s*file\((?:DOWNLOAD|UPLOAD)\b"
    )
    require(re.search(forbidden, text, re.MULTILINE | re.IGNORECASE) is None, "WIN32_CMAKE_FORBIDDEN")
    return TARGET_SOURCES


def direct_native_source(bridge_raw, entry_raw):
    """Fixed source anchors only; not a native ABI or semantic parser."""
    bridge = bridge_raw.decode("ascii")
    entry = entry_raw.decode("ascii")
    require(bridge.count(AMD64_GUARD) == entry.count(AMD64_GUARD) == 1, "WIN32_SOURCE_AMD64")
    for name, count in DIRECT_API:
        require(len(re.findall(r"(?<![A-Za-z0-9_])" + name + r"\s*\(", bridge)) == count, "WIN32_SOURCE_API")
    forbidden = (
        r"(?<![A-Za-z0-9_])(?:WriteFile|SetFileInformationByHandle|CreateFileW|DeleteFileW|MoveFileExW|"
        r"CreateDirectoryW|RemoveDirectoryW|DeviceIoControl|LoadLibrary(?:W|A|ExW|ExA)?|GetProcAddress)\s*\("
    )
    require(re.search(forbidden, bridge + entry) is None, "WIN32_SOURCE_API")
    open_call = bridge.find("const auto status = NtCreateFile(")
    pending = bridge.find("if (status == STATUS_PENDING)", open_call)
    observed = bridge.find("static_cast<std::uint32_t>(owned.receipt.Status)", open_call)
    opaque = bridge.find("opaque(owned.returned)", open_call)
    require(0 <= open_call < pending < observed < opaque, "WIN32_SOURCE_PENDING")
    window = bridge[pending:observed]
    require(
        window.count("std::numeric_limits<std::uint32_t>::max()") == 1
        and window.count("std::numeric_limits<std::uint64_t>::max()") == 2
        and "owned.receipt." not in window
        and "owned.returned" not in window,
        "WIN32_SOURCE_PENDING",
    )
    read_call = bridge.find("captured(ReadFile(")
    pending_read = bridge.find("if (result.value == 0 && result.error == ERROR_IO_PENDING)", read_call)
    count = bridge.find("if (result.value == 1 && read_count_ <= out.size())", read_call)
    copied = bridge.find("copy_record(out, read_.data(), out.size());", read_call)
    require(0 <= read_call < pending_read < count < copied, "WIN32_SOURCE_PENDING")
    require(
        "return {result, std::numeric_limits<std::uint32_t>::max()};" in bridge[pending_read:count]
        and "read_count_" not in bridge[pending_read:count],
        "WIN32_SOURCE_PENDING",
    )
    require(
        entry.count("_fileno(stdout)") == entry.count("_setmode(fd, _O_BINARY)") == 1
        and entry.count("std::setvbuf(stdout, nullptr, _IONBF, 0U)") == 1
        and entry.count("std::fwrite(") == entry.count("std::fflush(stdout)") == 1,
        "WIN32_SOURCE_STDOUT",
    )
    main = entry.find("int wmain(")
    gate = entry.find("if (!prepare_stdout())", main)
    arena = entry.find("alignas(ProcessArena) static std::byte arena_storage[sizeof(ProcessArena)]{}", main)
    placement = entry.find("::new (static_cast<void*>(arena_storage)) ProcessArena{}", main)
    dispatch = entry.find("cli::dispatch(", main)
    require(0 <= main < gate < arena < placement < dispatch, "WIN32_SOURCE_ARENA")
    require(
        "static ProcessArena arena;" not in entry
        and ".~ProcessArena(" not in entry
        and not re.search(r"(?<![A-Za-z0-9_])_Exit\s*\(", entry),
        "WIN32_SOURCE_ARENA",
    )


def substitute(body, old, new):
    require(body.count(old) == 1, "WIN32_FIXTURE")
    return body.replace(old, new)


class CleanWin32ReadOnlyGraphContract(unittest.TestCase):
    """Neutral source role and graph controls only."""

    @classmethod
    def setUpClass(cls):
        root = Path(__file__).absolute().parent.parent
        cls.bodies = {path: read_fixed_role(root, path) for path in PINS}

    def test_exact_frozen_roles(self):
        self.assertEqual(len(PINS), 18)
        self.assertEqual(sum(map(len, self.bodies.values())), 251994)
        self.assertEqual(len(CONVENTIONAL), 16)
        self.assertEqual(sum(path.startswith(WINDOWS) for path in PINS), 5)

    def test_closed_quote_graph(self):
        edges = quoted_edges(self.bodies)
        self.assertEqual(sum(map(len, edges.values())), 18)
        closed = tu_closure(edges)
        self.assertEqual(tuple(map(len, closed.values())), (2, 3, 4, 5, 4, 8, 7, 9))
        self.assertEqual(set().union(*closed.values()), CONVENTIONAL)
        for replacement in (b'#include "foreign.hpp"', b"// omitted"):
            modified = dict(self.bodies)
            modified[BRIDGE] = substitute(
                modified[BRIDGE], b'#include "flzip_user_root_win32_archive_calls.hpp"', replacement
            )
            with self.assertRaisesRegex(ValueError, "WIN32_GRAPH_QUOTE"):
                quoted_edges(modified)

    def test_fixed_cmake_graph(self):
        body = self.bodies[CONFIG]
        self.assertEqual(cmake_inventory(body), TARGET_SOURCES)
        cases = (
            (substitute(body, b'engineering executable" OFF)', b'engineering executable" ON)'), "WIN32_CMAKE_OFF"),
            (
                substitute(body, b"  flzip_user_root_win32_archive_calls.hpp\n", b"  foreign.hpp\n"),
                "WIN32_CMAKE_TARGET",
            ),
            (body + b"\nadd_custom_command(OUTPUT foreign COMMAND foreign)\n", "WIN32_CMAKE_FORBIDDEN"),
            (substitute(body, b"/ntdll.lib", b"/foreign.lib"), "WIN32_CMAKE_LINK"),
            (
                substitute(body, b"    CMAKE_SYSROOT CMAKE_SYSROOT_COMPILE", b"    FOREIGN CMAKE_SYSROOT_COMPILE"),
                "WIN32_CMAKE_INJECTION",
            ),
        )
        for changed, reason in cases:
            with self.assertRaisesRegex(ValueError, reason):
                cmake_inventory(changed)

    def test_native_source_boundaries(self):
        bridge, entry = self.bodies[BRIDGE], self.bodies[ENTRY]
        direct_native_source(bridge, entry)
        for changed, reason in (
            (substitute(bridge, b"defined(_M_ARM64EC)", b"defined(_M_IX86)"), "WIN32_SOURCE_AMD64"),
            (substitute(bridge, b"status == STATUS_PENDING", b"status == STATUS_SUCCESS"), "WIN32_SOURCE_PENDING"),
            (
                substitute(bridge, b"result.error == ERROR_IO_PENDING", b"result.error == ERROR_INVALID_HANDLE"),
                "WIN32_SOURCE_PENDING",
            ),
            (bridge + b"\nvoid foreign() { WriteFile(); }\n", "WIN32_SOURCE_API"),
        ):
            with self.assertRaisesRegex(ValueError, reason):
                direct_native_source(changed, entry)
        for changed, reason in (
            (
                substitute(
                    entry, b"::new (static_cast<void*>(arena_storage)) ProcessArena{}", b"static ProcessArena arena"
                ),
                "WIN32_SOURCE_ARENA",
            ),
            (substitute(entry, b"_setmode(fd, _O_BINARY)", b"_setmode(fd, _O_TEXT)"), "WIN32_SOURCE_STDOUT"),
        ):
            with self.assertRaisesRegex(ValueError, reason):
                direct_native_source(bridge, changed)

    def test_fixed_body_refusals(self):
        extent, digest = PINS[CONFIG]
        body = self.bodies[CONFIG]
        with self.assertRaisesRegex(ValueError, "WIN32_SOURCE_EXTENT"):
            verify_body(body[:-1], extent, digest)
        with self.assertRaisesRegex(ValueError, "WIN32_SOURCE_SHA"):
            verify_body(b"X" + body[1:], extent, digest)

        old_mark = tuple(range(8))
        named = (*old_mark, 8)
        held = named[:6] + (64,) + named[7:]
        self.assertTrue(cross_marks_equal(named, named, True))
        self.assertTrue(cross_marks_equal(held, named, True))
        for index in (0, 1, 2, 3, 4, 5, 7, 8):
            changed = held[:index] + (held[index] + 1,) + held[index + 1 :]
            self.assertFalse(cross_marks_equal(changed, named, True))
        self.assertTrue(cross_marks_equal(old_mark, old_mark, False))
        for index in range(8):
            changed = old_mark[:index] + (old_mark[index] + 1,) + old_mark[index + 1 :]
            self.assertFalse(cross_marks_equal(changed, old_mark, False))
        for view in (held, named):
            self.assertTrue(same_view_marks_equal(view, view))
            for index in range(9):
                changed = view[:index] + (view[index] + 1,) + view[index + 1 :]
                self.assertFalse(same_view_marks_equal(view, changed))
        self.assertTrue(same_view_marks_equal(old_mark, old_mark))
        for index in range(8):
            changed = old_mark[:index] + (old_mark[index] + 1,) + old_mark[index + 1 :]
            self.assertFalse(same_view_marks_equal(old_mark, changed))
        with self.assertRaisesRegex(ValueError, "WIN32_SOURCE_MARK_SHAPE"):
            cross_marks_equal(old_mark, named, True)
        with self.assertRaisesRegex(ValueError, "WIN32_SOURCE_MARK_SHAPE"):
            cross_marks_equal(named, old_mark, False)
        info = SimpleNamespace(
            st_dev=0,
            st_ino=1,
            st_mode=2,
            st_nlink=3,
            st_size=4,
            st_mtime_ns=5,
            st_ctime_ns=6,
            st_file_attributes=7,
        )
        self.assertEqual(mark_of(info, False), old_mark)
        with self.assertRaisesRegex(ValueError, "WIN32_SOURCE_BIRTHTIME"):
            mark_of(info, True)
        for invalid in (True, "8", 8.0):
            info.st_birthtime_ns = invalid
            with self.assertRaisesRegex(ValueError, "WIN32_SOURCE_BIRTHTIME"):
                mark_of(info, True)
        info.st_birthtime_ns = 8
        self.assertEqual(mark_of(info, True), named)
