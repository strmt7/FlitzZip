set -euo pipefail
set +x
flitz_r4_read_rc=0
LC_ALL=C IFS= read -r -d '' -n 3334 FLITZ_R4_REFERENCE_FD_OWNER <<'FLITZ_R4_EXACT_FLITZ_R4_REFERENCE_FD_OWNER' || flitz_r4_read_rc=$?
"""Fixed one-child descriptor isolation for first-party stock observation only."""
import os
import sys

PYTHON = "/usr/bin/python3.14"
ENV = {"PATH": "/usr/bin:/bin", "HOME": "/nonexistent", "TMPDIR": "/nonexistent",
       "LANG": "C.UTF-8", "LC_ALL": "C.UTF-8"}
ARGV = (PYTHON, "-I", "-S", "-B", "-u", "-")
SYS_PATH = ("/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload")


def emit(message, rc):
    try:
        print("FLITZ_R4_REFERENCE_STOCK_FD_PARENT_V1 " + message, flush=True)
    except BaseException:
        os._exit(79)
    return rc


def main():
    try:
        if not (sys.platform == "linux" and tuple(sys.version_info) == (3, 14, 4, "final", 0)
                and sys.executable == PYTHON and os.readlink("/proc/self/exe") == PYTHON
                and sys.implementation.name == "cpython" and sys.implementation.cache_tag == "cpython-314"
                and sys.abiflags == "" and sys.flags.isolated == sys.flags.no_site == 1
                and sys.flags.ignore_environment == sys.flags.dont_write_bytecode == 1
                and sys.flags.optimize == 0 and sys.argv == ["-c"]
                and tuple(sys.path) == SYS_PATH and not os.path.lexists(SYS_PATH[0])
                and os.uname().machine == "x86_64" and os.getcwd() == "/"
                and os.getuid() == os.geteuid() > 0 and os.getgid() == os.getegid() > 0
                and dict(os.environ) == ENV and os.__spec__.origin == "frozen"
                and sys.__spec__.origin == "built-in"
                and all(os.get_inheritable(fd) is True for fd in (0, 1, 2))):
            return emit("HOLD phase=pre successor=NO", 78)
        action = getattr(os, "POSIX_SPAWN_CLOSEFROM", None)
        if not (type(action) is int and action >= 0
                and all(type(fn) is type(os.getpid) and fn.__module__ == "posix"
                        for fn in (os.posix_spawn, os.waitpid, os.WIFEXITED, os.WEXITSTATUS))):
            return emit("HOLD phase=closefrom-support successor=NO", 78)
    except BaseException:
        return emit("HOLD phase=pre successor=NO", 78)
    # File actions apply only to the new child; no parent descriptor scan/close.
    # Preserve the source pipe and existing stdout/stderr. Do not read stdin.
    try:
        pid = os.posix_spawn(PYTHON, ARGV, ENV, file_actions=((action, 3),))
    except BaseException:
        return emit("UNKNOWN phase=spawn successor=NO", 79)
    if type(pid) is not int or pid <= 0:
        return emit("UNKNOWN phase=spawn successor=NO", 79)
    try:
        result = os.waitpid(pid, 0)
        if not (type(result) is tuple and len(result) == 2 and type(result[0]) is int
                and result[0] == pid and type(result[1]) is int and 0 <= result[1] <= 65535
                and os.WIFEXITED(result[1]) is True):
            return emit("UNKNOWN phase=wait successor=NO", 79)
        rc = os.WEXITSTATUS(result[1])
    except BaseException:
        return emit("UNKNOWN phase=wait successor=NO", 79)
    if type(rc) is not int:
        return emit("UNKNOWN phase=terminal successor=NO", 79)
    if rc == 0:
        return emit("KNOWN rc=0 successor=NO", 0)
    if rc == 78:
        return emit("KNOWN rc=78 successor=NO", 78)
    return emit("UNKNOWN phase=terminal successor=NO", 79)


if __name__ == "__main__":
    raise SystemExit(main())
FLITZ_R4_EXACT_FLITZ_R4_REFERENCE_FD_OWNER
[[ "$flitz_r4_read_rc" == 1 && "${#FLITZ_R4_REFERENCE_FD_OWNER}" == 3333 ]] || { printf 'FLITZ_R4_COMPACT HOLD phase=embedded-source successor=NO\n'; exit 78; }
export FLITZ_R4_REFERENCE_FD_OWNER
flitz_r4_read_rc=0
LC_ALL=C IFS= read -r -d '' -n 33649 FLITZ_R4_REFERENCE_ACTOR <<'FLITZ_R4_EXACT_FLITZ_R4_REFERENCE_ACTOR' || flitz_r4_read_rc=$?
"""Fixed distro-only R3 stock observation; never candidate, wheel, or scanner."""
import os
import stat
import sys

PYTHON = "/usr/bin/python3.14"
PY_PIN = (7468968, "be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd")
FIXED_SYS_PATH = ("/usr/lib/python314.zip", "/usr/lib/python3.14", "/usr/lib/python3.14/lib-dynload")
STOCK_PATH = list(FIXED_SYS_PATH)
BASE_ENV = {"PATH": "/usr/bin:/bin", "HOME": "/nonexistent", "TMPDIR": "/nonexistent",
            "LANG": "C.UTF-8", "LC_ALL": "C.UTF-8"}
ROOTS = (("S", "/usr/lib/python3.14"), ("N", "/usr/lib/x86_64-linux-gnu"),
         ("L", "/usr/lib/locale/C.utf8"))
LOCALE_ARCHIVE = "/usr/lib/locale/locale-archive"
NON_STDLIB = frozenset(("semgrep", "wcmatch", "bracex", "crawl4ai", "pip", "setuptools", "wheel", "packaging",
                        "semgrep_active_wcmatch_qualification", "semgrep_active_wcmatch_qualification_pure_tests",
                        "semgrep_active_wcmatch_held", "r3_pair_owner", "r3_pair_direct"))
# Exactly the maintained R3 direct standard-library import cohort. Pathlib is
# separately needed by this observer and is historical nested test-main only.
DIRECT = ('__future__', 'base64', 'csv', 'email._encoded_words', 'email.iterators', 'email.message', 'email.parser', 'encodings.cp437', 'errno', 'fcntl', 'hashlib', 'importlib.machinery', 'importlib.util', 'io', 'json', 'os', 'py_compile', 're', 'resource', 'selectors', 'signal', 'stat', 'struct', 'subprocess', 'sys', 'time', 'types', 'typing', 'unittest', 'zipfile', 'zipimport', 'zlib')
MAX_FILES = 512
MAX_MODULES = 512
MAX_PARENTS = 128
MAX_FILE = 64 * 1024**2
MAX_BYTES = 192 * 1024**2
MAX_MAP = 1024**2
CAP_OUTPUT = 128 * 1024
OWNERS = []
PARENTS = {}
UNKNOWN = False
DENIED = False
AUDIT_PROBE = 0
IMPORT_READ_PATHS = set()
OUTPUT_STARTED = False
PHASE = "BOOT"
BOOT_SITE = "BOOT_ENTRY"
BOOT_SITES = (
    'BOOT_ENTRY',
    'LIMIT_CORE',
    'LIMIT_AS',
    'LIMIT_FSIZE',
    'LIMIT_NOFILE_GET',
    'LIMIT_NOFILE_MIN',
    'LIMIT_NOFILE_SET',
    'BOUNDARY_ENTER',
    'FD_ENTER',
    'AUDIT_INSTALL',
    'AUDIT_PROBE_CALL',
    'AUDIT_PROBE_RESULT',
    'STOCK_PATH',
    'IMPORT_HOOKS_ENTER',
    'IMPORT_CACHE_ENTER',
    'STOCK_PRELOAD',
    'STOCK_UID',
    'PROC_STATUS_READ_CLOSE',
    'PROC_STATUS_EXTENT',
    'PROC_CAPABILITIES',
    'PROC_THREADS',
    'PROC_TASK_ROSTER',
    'META_PATH_SETUP',
    'META_PATH',
    'PATH_HOOKS',
    'PATH_HOOK_INDEX',
    'PATH_HOOK_CODE',
    'PATH_HOOK_CLOSURE_UNPACK',
    'PATH_HOOK_CLOSURE_TYPE',
    'LOADER_ROLES',
    'LOADER_ROLE_PAIRS',
    'EXT_SUFFIXES_READ',
    'EXT_SUFFIXES_SHAPE',
    'ZIPIMPORT_ORIGIN',
    'HOOK_SYS_PATH',
    'IMPORT_CACHE_SNAPSHOT',
    'IMPORT_CACHE_ENTRY',
    'ZIP_CACHE_EMPTY',
    'FD_ROSTER_LIST',
    'FD_ROSTER_NAMES',
    'FD_ROSTER_FLAGS_GET',
    'FD_ROSTER_EBADF',
    'FD_ROSTER_FLAGS_SHAPE',
    'FD_ROSTER_SET',
)
ROSTER_REASONS = (
    'AUDIT',
    'DIRECT',
    'FILE',
    'IMPORT_READ_SCOPE',
    'MAP',
    'MAP_ANON_EXEC',
    'MAP_CAP',
    'MAP_FD',
    'MAP_LOADER',
    'MAP_READ',
    'MAP_ROLE',
    'MAP_SPECIAL',
    'MODULE',
    'MODULE_CACHE',
    'MODULE_CAP',
    'MODULE_LOADER',
    'MODULE_MAIN',
    'MODULE_NAME',
    'MODULE_ORIGIN',
    'MODULE_PATH',
    'MODULE_SPEC',
    'MODULE_STDLIB',
    'PARENT',
    'PARENT_CAP',
    'PARENT_REPEAT',
    'PY_PIN',
    'ROLE',
    'ROLE_TYPE_EXTENT',
    'ROLE_LEXICAL',
    'ROLE_ROOT',
    'ROLE_STDLIB',
    'ROLE_NATIVE',
    'ROLE_LOCALE',
    'ROLE_CAP',
    'TOTAL_ALIAS',
    'WALL',
)

ROOT_SITES = (
    "AUDIT_OPEN",
    "FILE_MARK",
    "PROC_MAP",
    "MODULE_ORIGIN",
    "MODULE_CACHE_CHECK",
    "MODULE_CACHE_ROW",
    "OUTPUT_ROW",
)
ROOT_CLASSES = (
    "LOCALE_ARCHIVE",
    "LINKER_CACHE",
    "LOADER_USR_LIB64",
    "LOADER_LIB64",
    "FIXED_ROOT_NAME",
    "FIXED_PYTHON_ZIP",
    "LOCALE_OTHER",
    "LIB_MULTIARCH",
    "LIB64_OTHER",
    "LIB_OTHER",
    "USR_LIB_OTHER",
    "OTHER",
)

class Hold(ValueError):
    pass

def need(ok, reason="SHAPE"):
    if ok is not True:
        raise Hold(reason)


def boot_site(value):
    global BOOT_SITE
    if PHASE == "BOOT":
        BOOT_SITE = value

def initial():
    need(sys.platform == "linux" and tuple(sys.version_info) == (3, 14, 4, "final", 0)
         and sys.executable == PYTHON and os.readlink("/proc/self/exe") == PYTHON
         and sys.flags.isolated == sys.flags.no_site == sys.flags.ignore_environment == sys.flags.dont_write_bytecode == 1
         and sys.flags.optimize == 0 and sys.implementation.name == "cpython"
         and sys.implementation.cache_tag == "cpython-314" and sys.abiflags == ""
         and os.uname().machine == "x86_64"
         and tuple(sys.path) == FIXED_SYS_PATH and not os.path.lexists(FIXED_SYS_PATH[0])
         and os.getuid() == os.geteuid() > 0 and os.getgid() == os.getegid() > 0
         and dict(os.environ) == BASE_ENV, "BOOT")
    for item in ("/", "/usr", "/usr/bin", "/usr/lib", FIXED_SYS_PATH[1], FIXED_SYS_PATH[2]):
        mark = os.lstat(item)
        need(stat.S_ISDIR(mark.st_mode) and mark.st_uid == mark.st_gid == 0
             and not mark.st_mode & 0o7022 and not os.access(item, os.W_OK, effective_ids=True), "PARENT")

def boot_fail():
    print('FLITZ_R4_REFERENCE_STOCK_V1 {"state":"HOLD","phase":"BOOT","candidate":false,"successor":false}', flush=True)
    return 78

try:
    initial()
except BaseException:
    raise SystemExit(boot_fail())

# No third-party import; isolated standard library rooted under the previously
# exact distro interpreter. This preliminary observation is not live R3 authority.
import _imp
import errno
import fcntl
import hashlib
import importlib
import importlib.machinery
import json
import pathlib
import re
import resource
import time
import types
import zipimport

machinery = importlib.machinery
DEADLINE = time.monotonic() + 120.0
PRELOADED = tuple(sys.modules.items())
# Same exact historical stock-boundary and importer identity functions, no TLS/config.
def elf_mark(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_uid,
        info.st_gid,
        info.st_nlink,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )

def bounded_names(path, cap):
    result = set()
    with os.scandir(path) as iterator:
        for entry in iterator:
            need(len(result) < cap and entry.name not in result, "ROSTER")
            result.add(entry.name)
    return result

def fd_roster(expected):
    boot_site('FD_ROSTER_LIST')
    names = bounded_names("/proc/self/fd", len(expected) + 1)
    boot_site('FD_ROSTER_NAMES')
    need(all(re.fullmatch(r"0|[1-9][0-9]{0,2}", name) for name in names), "FD_ROSTER")
    actual = set()
    gone = 0
    for name in names:
        fd = int(name)
        try:
            boot_site('FD_ROSTER_FLAGS_GET')
            flags = fcntl.fcntl(fd, fcntl.F_GETFD)
        except OSError as error:
            boot_site('FD_ROSTER_EBADF')
            need(error.errno == errno.EBADF and fd not in expected, "FD_ROSTER")
            gone += 1
        else:
            boot_site('FD_ROSTER_FLAGS_SHAPE')
            need(type(flags) is int and (fd < 3 or flags == fcntl.FD_CLOEXEC), "FD_ROSTER")
            actual.add(fd)
    boot_site('FD_ROSTER_SET')
    need(actual == expected and gone <= 1, "FD_ROSTER")

def hook_need(ok):
    need(ok, "STOCK_HOOKS")

def identity_roster():
    boot_site('META_PATH_SETUP')
    expected = (machinery.BuiltinImporter, machinery.FrozenImporter, machinery.PathFinder)
    boot_site('META_PATH')
    hook_need(len(sys.meta_path) == 3 and all(a is b for a, b in zip(sys.meta_path, expected, strict=True)))
    boot_site('PATH_HOOKS')
    hook_need(len(sys.path_hooks) == 2 and sys.path_hooks[0] is zipimport.zipimporter)
    boot_site('PATH_HOOK_INDEX')
    hook = sys.path_hooks[1]
    boot_site('PATH_HOOK_CODE')
    hook_need(
        type(hook) is types.FunctionType
        and hook.__module__ == "_frozen_importlib_external"
        and hook.__qualname__ == "FileFinder.path_hook.<locals>.path_hook_for_FileFinder"
        and hook.__code__.co_filename == "<frozen importlib._bootstrap_external>"
        and hook.__code__.co_freevars == ("cls", "loader_details")
        and hook.__closure__ is not None
        and len(hook.__closure__) == 2
    )
    boot_site('PATH_HOOK_CLOSURE_UNPACK')
    cls, details = (cell.cell_contents for cell in hook.__closure__)
    boot_site('PATH_HOOK_CLOSURE_TYPE')
    hook_need(cls is machinery.FileFinder and type(details) is tuple and len(details) == 3)
    boot_site('LOADER_ROLES')
    loader_roles = (
        (machinery.ExtensionFileLoader, machinery.EXTENSION_SUFFIXES),
        (machinery.SourceFileLoader, machinery.SOURCE_SUFFIXES),
        (machinery.SourcelessFileLoader, machinery.BYTECODE_SUFFIXES),
    )
    boot_site('LOADER_ROLE_PAIRS')
    for (loader, suffixes), (want, want_suffixes) in zip(details, loader_roles, strict=True):
        hook_need(loader is want and suffixes == want_suffixes)
    boot_site('EXT_SUFFIXES_READ')
    suffixes = machinery.EXTENSION_SUFFIXES
    boot_site('EXT_SUFFIXES_SHAPE')
    hook_need(
        type(suffixes) is list
        and suffixes == _imp.extension_suffixes()
        and 3 <= len(suffixes) <= 4
        and len(set(suffixes)) == len(suffixes)
        and suffixes[0] == ".cpython-314-x86_64-linux-gnu.so"
        and suffixes[-1] == ".so"
        and set(suffixes[1:-1]) <= {".abi3.so", ".abi3-x86_64-linux-gnu.so"}
        and ".abi3.so" in suffixes
        and machinery.SOURCE_SUFFIXES == [".py"]
        and machinery.BYTECODE_SUFFIXES == [".pyc"]
    )
    boot_site('ZIPIMPORT_ORIGIN')
    hook_need(zipimport.__spec__.origin == "frozen")
    boot_site('HOOK_SYS_PATH')
    hook_need(sys.path == STOCK_PATH)
    return tuple(sys.meta_path), tuple(sys.path_hooks)

def stock_cache():
    boot_site('IMPORT_CACHE_SNAPSHOT')
    cache = dict(sys.path_importer_cache)
    boot_site('IMPORT_CACHE_ENTRY')
    for path, loader in cache.items():
        hook_need(
            type(path) is str
            and (path == STOCK_PATH[0] or path == STOCK_PATH[1] or path.startswith(STOCK_PATH[1] + "/"))
            and (loader is None or (type(loader) is machinery.FileFinder and loader.path == path))
        )
    boot_site('ZIP_CACHE_EMPTY')
    hook_need(type(zipimport._zip_directory_cache) is dict and not zipimport._zip_directory_cache)
    return cache

def cache_matches(before):
    return set(sys.path_importer_cache) == set(before) and all(
        sys.path_importer_cache[k] is v for k, v in before.items()
    )

def boundary_repeat():
    boot_site('STOCK_PATH')
    need(tuple(sys.path) == FIXED_SYS_PATH and not os.path.lexists(FIXED_SYS_PATH[0]), "STOCK_PATH")
    boot_site('IMPORT_HOOKS_ENTER')
    identity_roster()
    boot_site('IMPORT_CACHE_ENTER')
    stock_cache()
    boot_site('STOCK_PRELOAD')
    need(all(sys.modules.get(name) is module for name, module in PRELOADED), "STOCK_PRELOAD")
    boot_site('STOCK_UID')
    need(os.getuid() == os.geteuid() != 0 and os.getgid() == os.getegid(), "STOCK_UID")
    boot_site('PROC_STATUS_READ_CLOSE')
    with open("/proc/self/status", "rb") as stream:
        raw = stream.read(16385)
    boot_site('PROC_STATUS_EXTENT')
    need(len(raw) <= 16384, "STOCK_PROCESS")
    boot_site('PROC_CAPABILITIES')
    for role in (b"CapInh", b"CapPrm", b"CapEff", b"CapAmb"):
        need(re.findall(rb"^" + role + rb":\s*([0-9a-f]{16})$", raw, re.M) == [b"0" * 16], "STOCK_PROCESS")
    boot_site('PROC_THREADS')
    need(re.findall(rb"^Threads:\s*([0-9]+)$", raw, re.M) == [b"1"], "STOCK_PROCESS")
    boot_site('PROC_TASK_ROSTER')
    need(bounded_names("/proc/self/task", 1) == {str(os.getpid())}, "STOCK_PROCESS")

def locale_archive_open_allowed(path, mode, flags):
    # The sole new audit role is the current pending, read-only held stock open.
    return (type(path) is str and path == LOCALE_ARCHIVE and mode is None
            and type(flags) is int and flags == (os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK)
            and PHASE == "HELD" and UNKNOWN is False and DENIED is False
            and type(OWNERS) is list and 0 < len(OWNERS) <= MAX_FILES
            and type(OWNERS[-1]) is list and len(OWNERS[-1]) == 4
            and type(OWNERS[-1][0]) is str and OWNERS[-1][0] == LOCALE_ARCHIVE
            and OWNERS[-1][1] is None and type(OWNERS[-1][2]) is tuple
            and len(OWNERS[-1][2]) == 9 and all(type(value) is int for value in OWNERS[-1][2])
            and OWNERS[-1][3] is None)


def locale_archive_map_allowed(perms):
    return type(perms) is str and perms in ("r--p", "r--s")


def audit(event, args):
    global DENIED, AUDIT_PROBE
    try:
        need(type(event) is str and type(args) is tuple, "AUDIT")
        if event == "flitz.r3.distro.audit_probe":
            need(args == (1,) and type(args[0]) is int and AUDIT_PROBE == 0, "AUDIT_PROBE")
            AUDIT_PROBE = 1
            return
        if event == "import":
            need(len(args) >= 1 and stock_module_name(args[0]), "AUDIT_IMPORT_ROLE")
        if PHASE in ("ROSTER", "HELD", "REJOIN", "CLOSE") and event in ("import", "compile", "exec", "marshal.load", "marshal.loads"):
            raise Hold("AUDIT_LATE_IMPORT")
        if event.startswith(("socket.", "http.client.", "subprocess.", "ctypes.")) or event in {
            "os.system", "os.exec", "os.execve", "os.posix_spawn", "os.fork", "os.forkpty", "os.kill",
            "os.killpg", "os.remove", "os.rename", "os.mkdir", "os.rmdir", "os.link", "os.symlink",
            "os.chmod", "os.chdir", "os.chown", "os.truncate", "os.fchdir", "os.utime", "os.setxattr",
            "os.removexattr", "os.mknod", "sys.addaudithook",
        }:
            raise Hold("AUDIT")
        if event == "open":
            need(len(args) == 3 and type(args[0]) is str and type(args[2]) is int, "AUDIT")
            path, mode, flags = args
            need((mode is None or mode in ("r", "rb")) and flags & os.O_ACCMODE == os.O_RDONLY
                 and not flags & (os.O_CREAT | os.O_TRUNC | os.O_APPEND | os.O_EXCL)
                 and (path in (PYTHON, "/proc/self/status", "/proc/self/maps")
                      or any(path.startswith(root + "/") for _, root in ROOTS)
                      or locale_archive_open_allowed(path, mode, flags)), "AUDIT")
            if path not in ("/proc/self/status", "/proc/self/maps"):
                role_path(path, "AUDIT_OPEN")
                if PHASE == "IMPORTS":
                    IMPORT_READ_PATHS.add(path)
                    need(len(IMPORT_READ_PATHS) <= MAX_FILES, "AUDIT_READ_CAP")
    except BaseException:
        DENIED = True
        raise Hold("AUDIT") from None

def stock_module_name(name):
    if type(name) is not str or re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.]{0,255}", name) is None:
        return False
    top = name.split(".", 1)[0]
    return (type(sys.stdlib_module_names) is frozenset and top not in NON_STDLIB
            and (top in sys.stdlib_module_names or name in ("_frozen_importlib", "_frozen_importlib_external")))


def deadline():
    need(time.monotonic() < DEADLINE and not UNKNOWN and not DENIED, "WALL")

def role_root_category(path):
    # Classify only an already lexical, refused name. No pathname is emitted.
    if path == "/usr/lib/locale/locale-archive":
        return "LOCALE_ARCHIVE"
    if path == "/etc/ld.so.cache":
        return "LINKER_CACHE"
    if path == "/usr/lib64/ld-linux-x86-64.so.2":
        return "LOADER_USR_LIB64"
    if path == "/lib64/ld-linux-x86-64.so.2":
        return "LOADER_LIB64"
    if any(path == root for _, root in ROOTS):
        return "FIXED_ROOT_NAME"
    if path == FIXED_SYS_PATH[0]:
        return "FIXED_PYTHON_ZIP"
    if path.startswith("/usr/lib/locale/"):
        return "LOCALE_OTHER"
    if path.startswith("/lib/x86_64-linux-gnu/"):
        return "LIB_MULTIARCH"
    if path.startswith(("/usr/lib64/", "/lib64/")):
        return "LIB64_OTHER"
    if path.startswith("/lib/"):
        return "LIB_OTHER"
    if path.startswith("/usr/lib/"):
        return "USR_LIB_OTHER"
    return "OTHER"


def root_hold_detail(error):
    if (type(error) is Hold and len(error.args) == 3
            and all(type(item) is str for item in error.args)
            and error.args[0] == "ROLE_ROOT" and error.args[1] in ROOT_SITES
            and error.args[2] in ROOT_CLASSES):
        return {"rosterReason": "ROLE_ROOT", "rootSite": error.args[1], "rootClass": error.args[2]}
    return None


def role_path(path, site):
    need(type(path) is str and 0 < len(path) <= 512 and path.isascii(), "ROLE_TYPE_EXTENT")
    need(path.startswith("/") and all(re.fullmatch(r"[A-Za-z0-9._+-]{1,128}", p)
         and p not in (".", "..") for p in path[1:].split("/")), "ROLE_LEXICAL")
    if path == PYTHON:
        return ("P", "python3.14")
    if (path == LOCALE_ARCHIVE and type(site) is str
            and site in ("PROC_MAP", "FILE_MARK", "AUDIT_OPEN", "OUTPUT_ROW")):
        return ("A", "locale-archive")
    matches = [(kind, path[len(root) + 1:]) for kind, root in ROOTS if path.startswith(root + "/")]
    if len(matches) != 1:
        raise Hold("ROLE_ROOT", site if type(site) is str and site in ROOT_SITES else "UNCLASSIFIED",
                   role_root_category(path))
    kind, rel = matches[0]
    if kind == "S":
        need(rel.endswith((".py", ".pyc", ".so"))
             and not any(part.lower() in ("site-packages", "dist-packages") for part in rel.split("/")), "ROLE_STDLIB")
    elif kind == "N":
        need(re.fullmatch(r"(?:[A-Za-z0-9._+-]+/)?(?:[A-Za-z0-9._+-]+\.so(?:\.[0-9.]+)?|gconv-modules\.cache)", rel) is not None, "ROLE_NATIVE")
    else:
        need(rel == "LC_MESSAGES/SYS_LC_MESSAGES"
             or re.fullmatch(r"(?:LC_[A-Z_]{1,40}/)?LC_[A-Z_]{1,40}|SYS_LC_MESSAGES", rel) is not None, "ROLE_LOCALE")
    return kind, rel

def capture_parents(path):
    for parent in (path.parent, *path.parent.parents):
        mark = parent.lstat()
        need(parent.resolve(strict=True) == parent and stat.S_ISDIR(mark.st_mode)
             and mark.st_uid == mark.st_gid == 0 and not mark.st_mode & 0o7022
             and not os.access(parent, os.W_OK, effective_ids=True), "PARENT")
        name, ident = str(parent), elf_mark(mark)
        need(name not in PARENTS or PARENTS[name] == ident, "PARENT_REPEAT")
        PARENTS[name] = ident
        need(len(PARENTS) <= MAX_PARENTS, "PARENT_CAP")

def parents_repeat():
    for name, old in PARENTS.items():
        p = pathlib.Path(name)
        need(elf_mark(p.lstat()) == old and p.resolve(strict=True) == p
             and not os.access(p, os.W_OK, effective_ids=True), "PARENT_REPEAT")

def file_mark(path):
    p = pathlib.Path(path)
    role_path(path, "FILE_MARK")
    capture_parents(p)
    row = p.lstat()
    need(p.resolve(strict=True) == p and stat.S_ISREG(row.st_mode)
         and row.st_uid == row.st_gid == 0 and row.st_nlink == 1 and not row.st_mode & 0o7022
         and row.st_dev > 0 and row.st_ino > 0 and 0 <= row.st_size <= MAX_FILE
         and not os.access(p, os.W_OK, effective_ids=True), "FILE")
    return elf_mark(row)

def digest(fd, extent):
    state = hashlib.sha256()
    offset = 0
    calls = 0
    cap = (extent + 65535) // 65536 + 8
    while offset < extent:
        deadline()
        wanted = min(65536, extent - offset)
        need(calls < cap, "READ_CAP")
        block = os.pread(fd, wanted, offset)
        need(type(block) is bytes and 0 < len(block) <= wanted, "READ")
        offset += len(block)
        calls += 1
        state.update(block)
    need(type(extent) is int and offset == extent and os.pread(fd, 1, extent) == b"", "EOF")
    return state.hexdigest()

def close_known(fd):
    global UNKNOWN
    try:
        os.close(fd)
        try:
            os.fstat(fd)
        except OSError as error:
            need(type(error.errno) is int and error.errno == errno.EBADF, "CLOSE")
        else:
            raise Hold("CLOSE")
    except BaseException:
        UNKNOWN = True
        raise

def take(path, mark):
    global UNKNOWN
    deadline()
    need(len(OWNERS) < MAX_FILES and file_mark(path) == mark, "MARK")
    item = [path, None, mark, None]
    OWNERS.append(item)
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK)
        item[1] = fd
    except BaseException:
        UNKNOWN = True
        raise
    if type(fd) is not int or not 3 <= fd < 768 or any(fd == row[1] for row in OWNERS[:-1]):
        UNKNOWN = True
        raise Hold("OPEN_UNKNOWN")
    need(not os.get_inheritable(fd) and elf_mark(os.fstat(fd)) == mark == file_mark(path), "OPEN_MARK")
    actual = digest(fd, mark[6])
    item[3] = actual
    need(elf_mark(os.fstat(fd)) == mark == file_mark(path), "MARK")
    if path == PYTHON:
        need((mark[6], actual) == PY_PIN and elf_mark(os.stat("/proc/self/exe")) == mark, "PY_PIN")
    return actual

def repeat_held():
    for path, fd, mark, old in OWNERS:
        deadline()
        need(type(fd) is int and type(old) is str and elf_mark(os.fstat(fd)) == mark == file_mark(path)
             and digest(fd, mark[6]) == old and elf_mark(os.fstat(fd)) == mark == file_mark(path), "REPEAT")

def retire():
    global UNKNOWN
    if UNKNOWN:
        return False
    while OWNERS:
        path, fd, mark, old = OWNERS[-1]
        if type(fd) is not int:
            UNKNOWN = True
            return False
        # The FD becomes unknown before close, never retry a disputed one.
        try:
            close_known(fd)
        except BaseException:
            return False
        OWNERS.pop()
        if file_mark(path) != mark:
            raise Hold("RETIRE_MARK")
    return True

def bounded_proc_maps():
    global UNKNOWN
    deadline()
    fd = None
    try:
        try:
            fd = os.open("/proc/self/maps", os.O_RDONLY | os.O_CLOEXEC | os.O_NONBLOCK)
        except BaseException:
            UNKNOWN = True
            raise
        if type(fd) is not int or not 3 <= fd < 768 or any(fd == row[1] for row in OWNERS):
            UNKNOWN = True
            raise Hold("MAP_UNKNOWN")
        need(not os.get_inheritable(fd), "MAP_FD")
        raw = bytearray()
        for _ in range(257):
            block = os.read(fd, min(4096, MAX_MAP + 1 - len(raw)))
            if block == b"":
                break
            need(type(block) is bytes and 0 < len(block) <= 4096, "MAP_READ")
            raw.extend(block)
            need(len(raw) <= MAX_MAP, "MAP_CAP")
        else:
            raise Hold("MAP_CAP")
    finally:
        if fd is not None and not UNKNOWN:
            close_known(fd)
    names = set()
    rows = bytes(raw).decode("ascii", "strict").splitlines()
    need(1 <= len(rows) <= 4096, "MAP")
    for line in rows:
        parts = line.split(maxsplit=5)
        need(5 <= len(parts) <= 6 and re.fullmatch(r"[r-][w-][x-][ps]", parts[1]) is not None
             and not ("w" in parts[1] and "x" in parts[1]), "MAP")
        if len(parts) == 5:
            need("x" not in parts[1], "MAP_ANON_EXEC")
            continue
        if parts[5].startswith("["):
            named_anon = re.fullmatch(r"\[anon(?:_shmem)?:[A-Za-z0-9 ._:+-]{1,128}\]", parts[5]) is not None
            need(parts[5] in ("[heap]", "[stack]", "[vvar]", "[vvar_vclock]", "[vdso]", "[vsyscall]")
                 or named_anon, "MAP_SPECIAL")
            need("x" not in parts[1] or parts[5] in ("[vdso]", "[vsyscall]"), "MAP_ANON_EXEC")
            continue
        path = parts[5]
        role_path(path, "PROC_MAP")
        if path == LOCALE_ARCHIVE:
            need(locale_archive_map_allowed(parts[1]), "MAP_ROLE")
        # No symlink rewrite, path fallback, deleted map, or non-stock root.
        need(str(pathlib.Path(path).resolve(strict=True)) == path, "MAP_ROLE")
        names.add(path)
    need(PYTHON in names and any(p.endswith("/ld-linux-x86-64.so.2") for p in names), "MAP_LOADER")
    return names

def module_rows(registry):
    paths = {PYTHON}
    absent = set()
    rows = []
    need(len(registry) <= MAX_MODULES and all(type(k) is str for k in registry), "MODULE_CAP")
    for name in sorted(registry):
        module = registry[name]
        need(type(module) is types.ModuleType and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.]{0,255}", name) is not None, "MODULE")
        if name == "__main__":
            need(module.__spec__ is None, "MODULE_MAIN")
            continue
        need(stock_module_name(name), "MODULE_STDLIB")
        spec = module.__spec__
        need(type(spec) is machinery.ModuleSpec and stock_module_name(spec.name), "MODULE_SPEC")
        need(type(spec.name) is str and re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.]{0,255}", spec.name) is not None
             and (spec.name == name or registry.get(spec.name) is module), "MODULE_NAME")
        origin = spec.origin
        if origin in ("built-in", "frozen"):
            want = machinery.BuiltinImporter if origin == "built-in" else machinery.FrozenImporter
            need(spec.loader is want, "MODULE_LOADER")
            rows.append([name, spec.name, "B" if origin == "built-in" else "F", None, None])
            continue
        role = role_path(origin, "MODULE_ORIGIN")
        need(role[0] == "S" and module.__file__ == origin, "MODULE_ORIGIN")
        native = origin.startswith(FIXED_SYS_PATH[2] + "/") and origin.endswith(".so")
        need(type(spec.loader) is (machinery.ExtensionFileLoader if native else machinery.SourceFileLoader)
             and (native or origin.endswith(".py")), "MODULE_LOADER")
        paths.add(origin)
        cache = getattr(module, "__cached__", None)
        cache_role = None
        if not native:
            need(type(cache) is str and role_path(cache, "MODULE_CACHE_CHECK")[0] == "S" and cache.endswith(".pyc"), "MODULE_CACHE")
            need(cache == importlib.util.cache_from_source(origin), "MODULE_CACHE")
            cache_role = [*role_path(cache, "MODULE_CACHE_ROW"), None]
            cp = pathlib.Path(cache)
            capture_parents(pathlib.Path(origin))
            need(cp.parent.parent == pathlib.Path(origin).parent and cp.parent.name == "__pycache__", "MODULE_CACHE")
            try:
                cp.parent.lstat()
            except FileNotFoundError:
                cache_role[2] = "ABSENT_PARENT"
                absent.add(cache)
            else:
                capture_parents(cp)
                try:
                    c = cp.lstat()
                except FileNotFoundError:
                    cache_role[2] = "ABSENT_FILE"
                    absent.add(cache)
                else:
                    need(stat.S_ISREG(c.st_mode), "MODULE_CACHE")
                    paths.add(cache)
                    cache_role[2] = "PRESENT"
        else:
            need(cache is None, "MODULE_CACHE")
        rows.append([name, spec.name, "N" if native else "S", list(role), cache_role])
        if spec.submodule_search_locations is not None:
            locations = list(spec.submodule_search_locations)
            need(len(locations) == 1 and locations[0] == str(pathlib.Path(origin).parent), "MODULE_PATH")
            capture_parents(pathlib.Path(origin))
    need(all(name in registry for name in DIRECT), "DIRECT")
    return rows, paths, absent

def canonical(value):
    return json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")

def run():
    global PHASE, OUTPUT_STARTED
    boot_site('LIMIT_CORE')
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    boot_site('LIMIT_AS')
    resource.setrlimit(resource.RLIMIT_AS, (1024**3, 1024**3))
    boot_site('LIMIT_FSIZE')
    resource.setrlimit(resource.RLIMIT_FSIZE, (0, 0))
    boot_site('LIMIT_NOFILE_GET')
    soft, hard = resource.getrlimit(resource.RLIMIT_NOFILE)
    boot_site('LIMIT_NOFILE_MIN')
    need(soft >= 768 and (hard == resource.RLIM_INFINITY or hard >= 768), "FD_CAP")
    boot_site('LIMIT_NOFILE_SET')
    resource.setrlimit(resource.RLIMIT_NOFILE, (768, 768))
    boot_site('BOUNDARY_ENTER')
    boundary_repeat()
    boot_site('FD_ENTER')
    fd_roster({0, 1, 2})
    boot_site('AUDIT_INSTALL')
    sys.addaudithook(audit)
    boot_site('AUDIT_PROBE_CALL')
    sys.audit("flitz.r3.distro.audit_probe", 1)
    boot_site('AUDIT_PROBE_RESULT')
    need(AUDIT_PROBE == 1 and not DENIED, "AUDIT_PROBE")
    PHASE = "IMPORTS"
    for name in DIRECT:
        deadline()
        need(stock_module_name(name), "DIRECT_STDLIB")
        importlib.import_module(name)
    canonical([True, None, 1])
    hashlib.sha256(b"").hexdigest()
    registry = dict(sys.modules)
    hooks, caches = identity_roster(), stock_cache()
    PHASE = "ROSTER"
    modules, paths, absent = module_rows(registry)
    need(IMPORT_READ_PATHS <= paths | absent, "IMPORT_READ_SCOPE")
    mapped = bounded_proc_maps()
    paths.update(mapped)
    need(1 <= len(paths) <= MAX_FILES, "ROLE_CAP")
    marks = {path: file_mark(path) for path in sorted(paths)}
    total = sum(v[6] for v in marks.values())
    need(0 < total <= MAX_BYTES and len({v[:2] for v in marks.values()}) == len(marks), "TOTAL_ALIAS")
    need(marks[PYTHON][6] == PY_PIN[0], "PY_PIN")
    parents_repeat()
    PHASE = "HELD"
    # Expected executable first; other observed bounded stock files are new
    # measurements, never a substitution for already frozen expected pins.
    ordered = [PYTHON] + sorted(paths - {PYTHON})
    digests = {path: take(path, marks[path]) for path in ordered}
    repeat_held()
    parents_repeat()
    PHASE = "REJOIN"
    need(set(sys.modules) == set(registry) and all(sys.modules[k] is v for k, v in registry.items())
         and identity_roster() == hooks and cache_matches(caches), "REGISTRY_REPEAT")
    mods2, paths2, absent2 = module_rows(registry)
    need(mods2 == modules and absent2 == absent and IMPORT_READ_PATHS <= paths2 | absent2
         and paths2 | bounded_proc_maps() == paths and bounded_proc_maps() == mapped, "ROSTER_REPEAT")
    need(not DENIED and not UNKNOWN and AUDIT_PROBE == 1, "STICKY")
    rows = [[*role_path(p, "OUTPUT_ROW"), marks[p][6], digests[p], stat.S_IMODE(marks[p][2])] for p in sorted(paths)]
    result = {"modules": modules, "files": rows}
    encoded = canonical(result)
    need(len(encoded) <= CAP_OUTPUT, "OUTPUT_CAP")
    PHASE = "REFERENCE"
    need(len(encoded) == 40083 and hashlib.sha256(encoded).hexdigest() ==
         "ca9342ad2a8439d6040ec755f2be943fa9afcb9d7d4b243894f1631bcbb2ce1e", "REFERENCE_MISMATCH")
    PHASE = "CLOSE"
    need(retire(), "CLOSE")
    parents_repeat()
    boundary_repeat()
    fd_roster({0, 1, 2})
    need(set(sys.modules) == set(registry) and all(sys.modules[k] is v for k, v in registry.items())
         and identity_roster() == hooks and cache_matches(caches) and not DENIED and not UNKNOWN
         and AUDIT_PROBE == 1, "FINAL")
    # Chunk only fixed stock-relative role names, typed sizes/modes and hashes.
    # No absolute paths, addresses, environment, code bodies, wheel or scanner report.
    chunks = []
    for field in ("modules", "files"):
        values = result[field]
        for offset in range(0, len(values), 24):
            row = canonical({"kind": field, "offset": offset, "rows": values[offset:offset+24]})
            need(len(row) <= 8192, "OUTPUT_CAP")
            chunks.append(row.decode("ascii"))
    summary = {"state": "OBSERVED_PRELIMINARY", "version": [3,14,4], "files": len(rows),
               "bytes": total, "modules": len(modules), "mapped": len(mapped), "parents": len(PARENTS),
               "direct": len(DIRECT), "auditImportReadAttempts": len(IMPORT_READ_PATHS),
               "chunks": len(chunks), "profileBytes": len(encoded),
               "profileSHA256": hashlib.sha256(encoded).hexdigest(),
               "knownClose": True, "repeat": True, "auditDenied": False,
               "stockAdmission": False, "namespaceAdmission": False, "candidate": False,
               "supplier": False, "scanner": False, "network": False, "successor": False}
    OUTPUT_STARTED = True
    for line in chunks:
        print("FLITZ_R4_REFERENCE_STOCK_ROWS_V1 " + line, flush=True)
    print("FLITZ_R4_REFERENCE_STOCK_V1 " + canonical(summary).decode("ascii"), flush=True)
    return 0

def main():
    global UNKNOWN
    try:
        return run()
    except BaseException as error:
        if OUTPUT_STARTED:
            return 78  # No second output after an ambiguous published prefix.
        if not UNKNOWN:
            try:
                retire()
            except BaseException:
                UNKNOWN = True
        # No new body/read or successor after unknown; never output partial roles.
        result = {"state":"UNKNOWN" if UNKNOWN else "HOLD","phase":PHASE,
                  "knownClose":not UNKNOWN and not OWNERS,"stockAdmission":False,
                  "candidate":False,"successor":False}
        if PHASE == "BOOT" and not UNKNOWN and not OWNERS and type(BOOT_SITE) is str and BOOT_SITE in BOOT_SITES:
            result["bootSite"] = BOOT_SITE
        if PHASE == "ROSTER" and not UNKNOWN and not OWNERS:
            detail = root_hold_detail(error)
            if detail is None:
                reason = error.args[0] if type(error) is Hold and len(error.args) == 1 and type(error.args[0]) is str else None
                result["rosterReason"] = reason if reason in ROSTER_REASONS else "UNCLASSIFIED"
            else:
                result.update(detail)
        print("FLITZ_R4_REFERENCE_STOCK_V1 " + json.dumps(result, sort_keys=True, separators=(",",":")), flush=True)
        return 78

if __name__ == "__main__":
    raise SystemExit(main())
FLITZ_R4_EXACT_FLITZ_R4_REFERENCE_ACTOR
[[ "$flitz_r4_read_rc" == 1 && "${#FLITZ_R4_REFERENCE_ACTOR}" == 33648 ]] || { printf 'FLITZ_R4_COMPACT HOLD phase=embedded-source successor=NO\n'; exit 78; }
export FLITZ_R4_REFERENCE_ACTOR
unset flitz_r4_read_rc
set -euo pipefail
set +x
umask 077
hold(){ printf 'FLITZ_R4_REFERENCE_STOCK_OUTER_V1 HOLD phase=%s successor=NO\n' "$1"; exit 78; }
[[ -z "$LD_LIBRARY_PATH$LD_PRELOAD$LD_AUDIT$BASH_ENV$ENV" ]] || hold loader
[[ -z "${GLIBC_TUNABLES-}" ]] || hold loader
unset LD_LIBRARY_PATH LD_PRELOAD LD_AUDIT BASH_ENV ENV PYTHONPATH PYTHONHOME PYTHONUSERBASE SSLKEYLOGFILE GLIBC_TUNABLES
lds=("${!LD_@}")
(( ${#lds[@]} == 0 )) || hold loader
export PATH=/usr/bin:/bin
[[ "$ImageOS" == ubuntu26 && ( "$ImageVersion" == 20261214.36.1 || "$ImageVersion" == 20261220.41.1 ) &&
"$GITHUB_ACTIONS" == true && "$RUNNER_ENVIRONMENT" == github-hosted && "$RUNNER_OS" == Linux && "$RUNNER_ARCH" == X64 &&
"$GITHUB_REPOSITORY" == strmt7/FlitzZip && "$GITHUB_REPOSITORY_OWNER" == strmt7 &&
"$GITHUB_REF" == refs/heads/main && "$GITHUB_REF_TYPE" == branch &&
"$GITHUB_RUN_ATTEMPT" == 1 && "$GITHUB_ACTOR" == strmt7 && "$GITHUB_TRIGGERING_ACTOR" == strmt7 &&
"$GITHUB_WORKFLOW_REF" == strmt7/FlitzZip/.github/workflows/security-code-scanning.yml@refs/heads/main &&
"$GITHUB_WORKFLOW_SHA" == "$GITHUB_SHA" && "$GITHUB_SHA" =~ ^[0-9a-f]{40}$ && "$GITHUB_SHA" =~ [1-9a-f] &&
"$GITHUB_RUN_ID" =~ ^[1-9][0-9]{0,31}$ &&
"$GITHUB_WORKSPACE" == /home/runner/work/FlitzZip/FlitzZip &&
"$RUNNER_TEMP" == /home/runner/work/_temp ]] || hold provider
[[ "$GITHUB_EVENT_NAME" == push ]] || hold event
protected(){
local p="$1" u m n
[[ "$p" == /usr/* && -f "$p" && ! -L "$p" ]] || hold stock
read -r u m n < <(/usr/bin/gnustat -c '%u %a %h' -- "$p") || hold stock
[[ "$u" == 0 && "$n" == 1 && "$m" =~ ^[0-7]{3,4}$ ]] && (( (8#$m & 8#7022) == 0 )) || hold stock
p="${p%/*}"
while :; do
[[ -d "$p" && ! -L "$p" ]] || hold stock
read -r u m < <(/usr/bin/gnustat -c '%u %a' -- "$p") || hold stock
[[ "$u" == 0 && "$m" =~ ^[0-7]{3,4}$ ]] && (( (8#$m & 8#7022) == 0 )) || hold stock
[[ "$p" == / ]] && break
p="${p%/*}"; [[ -n "$p" ]] || p=/
done
}
for role in gnustat gnureadlink gnurealpath gnusha256sum bash gnuenv python3.14; do
protected "/usr/bin/$role"
[[ -x "/usr/bin/$role" ]] || hold stock
done
[[ "$(/usr/bin/gnureadlink -- "/proc/$$/exe")" == /usr/bin/bash ]] || hold shell
shell_maps(){
local a b c d e p q count=0
local -A seen=()
while IFS=' ' read -r a b c d e p; do
(( ++count <= 256 )) || hold maps
[[ -z "$p" || "$p" == \[*\] ]] && continue
[[ "$p" =~ ^/[A-Za-z0-9._+/-]+$ && ${#p} -le 1024 && "$p" != /usr/lib/dotnet* && "$p" != /usr/share/dotnet* ]] || hold maps
q=$(/usr/bin/gnurealpath -- "$p") || hold maps
[[ "$q" == /usr/* && "$q" != /usr/lib/dotnet* && "$q" != /usr/share/dotnet* ]] || hold maps
if [[ -z "${seen[$q]+x}" ]]; then protected "$q"; seen["$q"]=1; fi
done < "/proc/$$/maps"
(( ${#seen[@]} >= 2 && ${#seen[@]} <= 64 )) && [[ "${seen[/usr/bin/bash]:-}" == 1 ]] || hold maps
}
shell_maps
stock_python(){
local size digest
protected /usr/bin/python3.14
read -r size < <(/usr/bin/gnustat -c '%s' -- /usr/bin/python3.14) || hold stock
read -r digest _ < <(/usr/bin/gnusha256sum -- /usr/bin/python3.14) || hold stock
[[ "$size" == 7468968 && "$digest" == be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd ]] || hold stock
}
source_digest(){
local digest
[[ "${#FLITZ_R4_REFERENCE_ACTOR}" == 33648 ]] || hold source-extent
read -r digest _ < <(builtin printf '%s' "$FLITZ_R4_REFERENCE_ACTOR" | /usr/bin/gnusha256sum) || hold source-digest
[[ "$digest" == 6fffb7755864246acb313ce768ca17a3957a4835c9483ae46e22033730bb8a1f ]] || hold source-digest
[[ "${#FLITZ_R4_REFERENCE_FD_OWNER}" == 3333 ]] || hold owner-source-extent
read -r digest _ < <(builtin printf '%s' "$FLITZ_R4_REFERENCE_FD_OWNER" | /usr/bin/gnusha256sum) || hold owner-source-digest
[[ "$digest" == a2ee64a69a21d06115e2ec61ec0293fbd5a4f25e6939a8a76f985b1dc1765077 ]] || hold owner-source-digest
}
readonly FLITZ_R4_REFERENCE_ACTOR FLITZ_R4_REFERENCE_FD_OWNER
stock_python
source_digest
rc=0
builtin printf '%s' "$FLITZ_R4_REFERENCE_ACTOR" | /usr/bin/gnuenv -i PATH=/usr/bin:/bin LANG=C.UTF-8 LC_ALL=C.UTF-8 HOME=/nonexistent TMPDIR=/nonexistent /usr/bin/python3.14 -I -S -B -u -c "$FLITZ_R4_REFERENCE_FD_OWNER" || rc=$?
source_digest
stock_python
shell_maps
[[ "$rc" == 0 ]] || hold direct
builtin printf '%s\n' 'FLITZ_R4_REFERENCE_STOCK_OUTER_V1 OBSERVATION_COMPLETE stockAdmission=NO candidate=NO successor=NO'
