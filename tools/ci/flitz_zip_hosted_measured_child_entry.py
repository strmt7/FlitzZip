"""Fixed CPython 3.14.4 supplemental measured child entry.

Tokenless, exact staged source and event inputs; ordinary reviewed scripts
only. A Python audit tripwire scopes fixture mutations to one owned private
temporary root. It is not a kernel sandbox or hostile native-code defense.
"""

import importlib
import importlib.machinery
import importlib.util
import json
import os
import re
import resource
import stat
import sys
import types
from pathlib import Path

ACTORS = (
    "flitz_python_coverage_projection.py",
    "flitz_python_hosted_normalized_union.py",
    "flitz_python_measured_existing.py",
    "flitz_python_static_analyzer.py",
    "flitz_python_unittest_ledger.py",
    "flitz_zip_hosted_measured_authority.py",
    "flitz_zip_hosted_measured_child_entry.py",
    "flitz_zip_hosted_measured_runtime.py",
)
INPUTS = (
    "authority.json",
    "baseline.json",
    "coverage.lcov",
    "coverage.receipt.json",
    "neutral.json",
    "runtime.json",
    "template.json",
    "workflow.raw",
)
MAX = 16 * 1024 * 1024
MUTATED = False
PROGRESS_SEQUENCES = {"NEUTRAL": "ABCDEFGHIJKLM", "ROUTE": "ABCDEFGKNOPQRSLM"}


def need(ok):
    if ok is not True:
        raise ValueError("fixed-measured-child-admission")


def unknown():
    try:
        print("FLITZ_HOSTED_MEASURED_CHILD_ENTRY_UNKNOWN successor=NO", flush=True)
    finally:
        os._exit(79)


class Progress:
    """One inherited nonblocking pipe; at most 16 enum bytes (13 neutral), never payload."""

    def __init__(self, fd, mode):
        need(
            type(fd) is int
            and fd >= 3
            and mode in PROGRESS_SEQUENCES
            and stat.S_ISFIFO(os.fstat(fd).st_mode)
            and not os.get_blocking(fd)
        )
        os.set_inheritable(fd, False)
        self.fd = fd
        self.sequence = PROGRESS_SEQUENCES[mode]
        self.index = 0

    def emit(self, code):
        if not (
            self.fd is not None
            and type(code) is str
            and len(code) == 1
            and self.index < len(self.sequence)
            and code == self.sequence[self.index]
        ):
            unknown()
        try:
            if os.write(self.fd, code.encode("ascii")) != 1:
                unknown()
        except BaseException:
            unknown()
        self.index += 1

    def close(self, success):
        if not (type(success) is bool and self.fd is not None and (not success or self.index == len(self.sequence))):
            unknown()
        fd = self.fd
        self.fd = None
        try:
            os.close(fd)
        except BaseException:
            unknown()


def shape(path, mode):
    st = path.lstat()
    need(
        path.is_absolute()
        and path.resolve(strict=True) == path
        and stat.S_ISDIR(st.st_mode)
        and st.st_uid == os.geteuid()
        and stat.S_IMODE(st.st_mode) == mode
    )
    return (st.st_dev, st.st_ino, st.st_mode, st.st_uid, st.st_gid)


def pin(raw):
    import hashlib

    w = b"blob " + str(len(raw)).encode() + b"\0" + raw
    return [
        len(raw),
        hashlib.sha256(raw).hexdigest(),
        hashlib.sha1(w, usedforsecurity=False).hexdigest(),
        hashlib.sha256(w).hexdigest(),
    ]


def stamp(st):
    return (
        st.st_dev,
        st.st_ino,
        st.st_mode,
        st.st_uid,
        st.st_gid,
        st.st_nlink,
        st.st_size,
        st.st_ctime_ns,
        st.st_mtime_ns,
    )


def held(path, want=None, cap=MAX, expected=None):
    need(path.is_absolute() and path.resolve(strict=True) == path)
    s = path.lstat()
    m = stamp(s)
    if expected is not None:
        need(type(expected) is tuple and m == expected)
    need(
        stat.S_ISREG(s.st_mode)
        and s.st_nlink == 1
        and s.st_uid == os.geteuid()
        and stat.S_IMODE(s.st_mode) == 0o400
        and 0 < s.st_size <= cap
    )
    if want is not None:
        need(type(want) is list and len(want) == 4 and type(want[0]) is int and s.st_size == want[0])
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    try:
        need(stamp(os.fstat(fd)) == m == stamp(path.lstat()))
        raw = os.pread(fd, s.st_size + 1, 0)
        need(
            len(raw) == s.st_size
            and os.pread(fd, s.st_size + 1, 0) == raw
            and not os.pread(fd, 1, s.st_size)
            and stamp(os.fstat(fd)) == m == stamp(path.lstat())
        )
    finally:
        os.close(fd)
    need(stamp(path.lstat()) == m and (want is None or pin(raw) == want))
    return raw, m


def canonical(doc):
    return (json.dumps(doc, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False) + "\n").encode()


def parse(raw):
    doc = json.loads(raw)
    need(canonical(doc) == raw)
    return doc


def owned_mutation_path(value, dir_fd, root):
    """Only private descendants; a directory FD must name our existing directory."""
    if type(value) is int:
        if dir_fd not in (-1, None) or value < 3:
            return False
        try:
            p = Path(os.readlink("/proc/self/fd/" + str(value)))
        except OSError:
            return False
    elif type(value) in (str, bytes):
        p = Path(os.fsdecode(value))
        if not p.is_absolute():
            if type(dir_fd) is not int or dir_fd < 3:
                return False
            try:
                base = Path(os.readlink("/proc/self/fd/" + str(dir_fd)))
                if not stat.S_ISDIR(os.fstat(dir_fd).st_mode) or not base.is_relative_to(root):
                    return False
            except OSError:
                return False
            p = base / p
        elif dir_fd not in (-1, None):
            return False
    else:
        return False
    if not p.is_absolute() or ".." in p.parts or p == root or not p.is_relative_to(root):
        return False
    try:
        actual = p.resolve(strict=False)
        return actual != root and actual.is_relative_to(root)
    except (OSError, RuntimeError, ValueError):
        return False


def read_path_allowed(value, stage, wheel):
    if type(value) is int:
        if value < 3:
            return False
        try:
            value = os.readlink("/proc/self/fd/" + str(value))
        except OSError:
            return False
    if type(value) not in (str, bytes):
        return False
    p = Path(os.fsdecode(value))
    if not p.is_absolute():
        p = Path.cwd() / p
    if ".." in p.parts:
        return False
    # Public disposable runner only. Target code and all test-created data
    # are in this exact staged root; interpreter library is separate stock.
    roots = tuple(stage / x for x in ("source", "actor", "inputs", "out", "tmp")) + (Path("/usr/lib/python3.14"),)
    exact = {wheel, Path("/usr/lib/python314.zip"), Path("/dev/null")}
    if p not in exact and not any(p.is_relative_to(r) for r in roots):
        return False
    try:
        actual = p.resolve(strict=False)
        return actual in exact or any(actual.is_relative_to(r) for r in roots)
    except (OSError, ValueError, RuntimeError):
        return False


class Effects:
    """One exact staged child's Python audit tripwire, not kernel isolation."""

    def __init__(self, core, stage, wheel):
        self.core = core
        self.root = stage
        self.tmp = stage / "tmp"
        self.out = stage / "out"
        self.output = self.out / "result.json"
        self.wheel = wheel
        self.output_mark = shape(self.out, 0o700)
        self.hooks = (core.MemoryCustody.install.__code__, core.TraceCustody.install.__code__)
        self.adds = 0
        self.probes = 0
        self.denied = 0
        self.phase = "RUN"

    def refuse(self):
        self.denied += 1
        raise self.core.MeasureUnknown("measured-child-external-effect")

    def private(self, value, fd=-1):
        return owned_mutation_path(value, fd, self.tmp)

    def audit(self, event, args):
        before = self.denied
        try:
            self.check(event, args)
        except BaseException:
            if self.denied == before:
                self.denied += 1
            raise self.core.MeasureUnknown("measured-child-external-effect") from None

    def check(self, event, args):
        if event == "flitz.measure.effect_probe":
            if self.probes:
                self.refuse()
            self.probes += 1
        elif event == "sys.addaudithook":
            if self.adds >= len(self.hooks) or sys._getframe(2).f_code is not self.hooks[self.adds]:
                self.refuse()
            self.adds += 1
        elif (
            event.startswith(
                (
                    "socket.",
                    "subprocess.",
                    "ctypes.dl",
                    "os.exec",
                    "os.spawn",
                    "os.posix_spawn",
                    "os.fork",
                    "os.putenv",
                    "os.unsetenv",
                    "os.chown",
                    "os.fchown",
                    "os.setuid",
                    "os.setgid",
                )
            )
            or event
            in (
                "os.system",
                "os.kill",
                "os.killpg",
                "os.link",
                "os.mkfifo",
                "os.mknod",
                "_thread.start_new_thread",
                "_thread.start_joinable_thread",
            )
            or (event in ("sqlite3.connect", "sqlite3.connect/handle") and self.adds == 0)
        ):
            self.refuse()
        elif event == "open":
            if len(args) != 3 or type(args[2]) is not int:
                self.refuse()
            target, _, flags = args
            if flags & (os.O_ACCMODE | os.O_CREAT | os.O_TRUNC | os.O_APPEND):
                publication = (
                    self.phase == "PUBLISH"
                    and target == str(self.output)
                    and flags & (os.O_RDWR | os.O_CREAT | os.O_EXCL) == (os.O_RDWR | os.O_CREAT | os.O_EXCL)
                    and not flags & (os.O_TRUNC | os.O_APPEND)
                )
                if not publication and (self.phase != "RUN" or not self.private(target)):
                    self.refuse()
            elif not read_path_allowed(target, self.root, self.wheel):
                self.refuse()
        elif event == "os.mkdir":
            coverage_existing_out = (
                self.phase == "RUN"
                and len(args) == 3
                and args[0] == str(self.out)
                and args[1] == 0o777
                and args[2] == -1
                and shape(self.out, 0o700) == self.output_mark
            )
            if not coverage_existing_out and (
                self.phase != "RUN" or len(args) != 3 or not self.private(args[0], args[2])
            ):
                self.refuse()
        elif event in ("os.remove", "os.rmdir"):
            if self.phase != "RUN" or len(args) != 2 or not self.private(args[0], args[1]):
                self.refuse()
        elif event == "os.rename":
            if (
                self.phase != "RUN"
                or len(args) != 4
                or not self.private(args[0], args[2])
                or not self.private(args[1], args[3])
            ):
                self.refuse()
        elif event == "os.symlink":
            # The two original producer controls create links to an owned
            # absolute temporary file. No external or directory traversal target.
            if self.phase != "RUN" or len(args) != 3 or not self.private(args[0]) or not self.private(args[1], args[2]):
                self.refuse()
        elif event == "os.chmod":
            output_fd = (
                self.phase == "PUBLISH"
                and len(args) == 3
                and type(args[0]) is int
                and args[1] == 0o400
                and stamp(os.fstat(args[0])) == stamp(self.output.lstat())
            )
            if not output_fd and (self.phase != "RUN" or len(args) != 3 or not self.private(args[0], args[2])):
                self.refuse()
        elif event == "os.truncate":
            if self.phase != "RUN" or len(args) != 2 or not self.private(args[0]):
                self.refuse()
        elif event in ("os.utime", "os.chdir"):
            # No genuine selected ordinary control needs these mutations.
            self.refuse()

    def install(self):
        sys.addaudithook(self.audit)
        sys.audit("flitz.measure.effect_probe")
        need(self.probes == 1)
        need(not self.denied)

    def ready_output(self, success):
        need(
            type(success) is bool
            and not self.denied
            and self.adds == 2
            and shape(self.out, 0o700) == self.output_mark
            and not list(self.tmp.iterdir())
            and not list(self.out.iterdir())
        )
        self.phase = "PUBLISH"

    def complete(self):
        need(
            self.phase == "PUBLISH"
            and not self.denied
            and shape(self.out, 0o700) == self.output_mark
            and not list(self.tmp.iterdir())
            and [p.name for p in self.out.iterdir()] == ["result.json"]
        )
        self.phase = "CLOSED"


def neutral_effect_controls(core, stage, wheel):
    tmp = stage / "tmp"
    own = tmp / "invented.fixture"
    controls = [
        owned_mutation_path(str(own), -1, tmp),
        not owned_mutation_path(str(tmp), -1, tmp),
        not owned_mutation_path(str(stage / "source/invented.py"), -1, tmp),
        not owned_mutation_path(str(stage / "out/result.json"), -1, tmp),
        not owned_mutation_path("../outside", -1, tmp),
        not owned_mutation_path(str(tmp / "../outside"), -1, tmp),
        not owned_mutation_path(1, -1, tmp),
        read_path_allowed(str(own), stage, wheel),
        read_path_allowed(str(wheel), stage, wheel),
        read_path_allowed("/usr/lib/python3.14/invented.py", stage, wheel),
        not read_path_allowed("/etc/unreviewed", stage, wheel),
        not read_path_allowed(str(stage / "foreign"), stage, wheel),
        not read_path_allowed(2, stage, wheel),
    ]
    need(all(controls))
    n = len(controls)
    # Invented direct audit callbacks, no socket/subprocess/file/thread effects.
    for event, args in (
        ("subprocess.Popen", ()),
        ("socket.connect", ()),
        ("sqlite3.connect", ("foreign",)),
        ("open", (str(stage / "source/forged"), "w", os.O_WRONLY | os.O_CREAT)),
        ("os.symlink", (str(stage / "source/forged"), str(own), -1)),
    ):
        fake = Effects(core, stage, wheel)
        try:
            fake.audit(event, args)
        except core.MeasureUnknown:
            need(fake.denied == 1)
            n += 1
        else:
            raise ValueError("invented-effect-not-refused")
    return n


def actor_names():
    return (
        "flitz_python_coverage_projection",
        "flitz_python_hosted_normalized_union",
        "flitz_python_measured_existing",
        "flitz_python_static_analyzer",
        "flitz_python_unittest_ledger",
        "flitz_zip_hosted_measured_authority",
        "flitz_zip_hosted_measured_runtime",
    )


def actor_registry(modules, registry, actor):
    names = actor_names()
    need(type(modules) is tuple and len(modules) == len(names) == len(ACTORS) - 1)
    need(tuple(n + ".py" for n in names) == tuple(n for n in ACTORS if n != "flitz_zip_hosted_measured_child_entry.py"))
    for name, module in zip(names, modules, strict=True):
        expected = str(actor / (name + ".py"))
        need(
            type(module) is types.ModuleType
            and registry.get(name) is module
            and module.__name__ == name
            and module.__file__ == expected
            and type(module.__spec__) is importlib.machinery.ModuleSpec
            and module.__spec__.name == name
            and module.__spec__.origin == expected
            and module.__spec__.has_location
            and module.__spec__.submodule_search_locations is None
            and type(module.__loader__) is importlib.machinery.SourceFileLoader
            and module.__spec__.loader is module.__loader__
            and module.__loader__.name == name
            and module.__loader__.path == expected
        )
    return dict(zip(names, modules, strict=True))


def actor_registry_controls():
    # Entirely invented module objects and lexical paths only; no import
    # or actual file/cache contact in these controls.
    actor = Path("/invented/actors")
    names = actor_names()

    def fixture():
        result = []
        for name in names:
            filename = str(actor / (name + ".py"))
            loader = importlib.machinery.SourceFileLoader(name, filename)
            spec = importlib.machinery.ModuleSpec(name, loader, origin=filename, is_package=False)
            spec.has_location = True
            mod = importlib.util.module_from_spec(spec)
            result.append(mod)
        return tuple(result), dict(zip(names, result, strict=True))

    modules, registry = fixture()
    need(actor_registry(modules, registry, actor) == registry)
    count = 1
    for fault in ("count", "order", "name", "path", "foreign", "loader", "origin"):
        modules, registry = fixture()
        if fault == "count":
            modules = modules[:-1]
        elif fault == "order":
            modules = modules[::-1]
        elif fault == "name":
            modules[0].__name__ = "foreign"
        elif fault == "path":
            modules[0].__file__ = "/invented/foreign.py"
        elif fault == "foreign":
            registry[names[0]] = types.ModuleType(names[0])
        elif fault == "loader":
            modules[0].__loader__ = None
        elif fault == "origin":
            modules[0].__spec__.origin = "/invented/foreign.py"
        try:
            actor_registry(modules, registry, actor)
        except (ValueError, AttributeError):
            count += 1
        else:
            need(False)
    return count


def actor_mark_controls():
    class InventedPath:
        def __init__(self):
            self.ino = 2
            self.lookups = 0

        def is_absolute(self):
            return True

        def resolve(self, strict):
            need(strict is True)
            return self

        def lstat(self):
            self.lookups += 1
            return types.SimpleNamespace(
                st_dev=1,
                st_ino=self.ino,
                st_mode=stat.S_IFREG | 0o400,
                st_uid=os.geteuid(),
                st_gid=os.getegid(),
                st_nlink=1,
                st_size=4,
                st_ctime_ns=5,
                st_mtime_ns=6,
            )

    p = InventedPath()
    original = stamp(p.lstat())
    p.ino = 3  # prior named join was accepted; current named lookup drifted
    try:
        held(p, expected=original)
    except ValueError:
        pass
    else:
        need(False)
    need(p.lookups == 2)
    try:
        held(p, expected=list(stamp(p.lstat())))
    except ValueError:
        pass
    else:
        need(False)
    need(p.lookups == 4)
    return 2


def actor_role_join(actor, actor_mark, expected, original):
    # The exact private RO actor stage is trusted same-job geometry, not a
    # general hostile-namespace claim. Original named mark before body.
    need(shape(actor, 0o500) == actor_mark and set(expected) == set(original) == set(ACTORS))
    for n in ACTORS:
        need(stamp((actor / n).lstat()) == original[n][1])
        need(held(actor / n, expected[n], expected=original[n][1]) == original[n])
    need(shape(actor, 0o500) == actor_mark)
    return True


def load_literal_actor_family(actor, actor_mark, expected, originals):
    # Fixed production import boundary; also used by the private CP314 qualification.
    need({n[:-3] for n in ACTORS}.isdisjoint(sys.modules))
    need(not any(n == "coverage" or n.startswith("coverage.") for n in sys.modules))
    need(actor_role_join(actor, actor_mark, expected, originals))
    actor_path = str(actor)
    actor_path_before = tuple(sys.path)
    actor_meta_before = tuple(sys.meta_path)
    actor_hooks_before = tuple(sys.path_hooks)
    need(actor_path not in sys.path and actor_path not in sys.path_importer_cache)
    # Exact fixed literal imports only from the private admitted actor stage.
    # No dynamically computed import name, generic loader or path fallback.
    sys.path.insert(0, actor_path)
    import flitz_python_coverage_projection as projection
    import flitz_python_hosted_normalized_union as normal_module
    import flitz_python_measured_existing as measured_core
    import flitz_python_static_analyzer as static_analyser
    import flitz_python_unittest_ledger as ledger_module
    import flitz_zip_hosted_measured_authority as authority
    import flitz_zip_hosted_measured_runtime as runtime_module

    modules = (projection, normal_module, measured_core, static_analyser, ledger_module, authority, runtime_module)
    mods = actor_registry(modules, sys.modules, actor)
    need(
        sys.path.pop(0) == actor_path
        and tuple(sys.path) == actor_path_before
        and tuple(sys.meta_path) == actor_meta_before
        and tuple(sys.path_hooks) == actor_hooks_before
    )
    finder = sys.path_importer_cache.get(actor_path)
    need(type(finder) is importlib.machinery.FileFinder and finder.path == actor_path)
    need(sys.path_importer_cache.pop(actor_path) is finder and actor_path not in sys.path_importer_cache)
    need(actor_role_join(actor, actor_mark, expected, originals))
    return mods, modules, actor_path_before, actor_meta_before, actor_hooks_before


def main():
    global MUTATED
    need(
        sys.executable == "/usr/bin/python3.14"
        and sys.version_info[:3] == (3, 14, 4)
        and sys.platform == "linux"
        and sys.flags.isolated == sys.flags.no_site == sys.flags.dont_write_bytecode == 1
        and sys.flags.optimize == 0
        and len(sys.argv) == 6
    )
    stage = Path(sys.argv[1])
    wheel = Path(sys.argv[2])
    extent = sys.argv[3]
    sha = sys.argv[4]
    fdsp = sys.argv[5]
    need(re.fullmatch(r"[1-9][0-9]{0,5}", fdsp) is not None and int(fdsp) >= 3)
    need(
        re.fullmatch(r"[1-9][0-9]{0,7}", extent) is not None
        and re.fullmatch(r"[0-9a-f]{64}", sha) is not None
        and stage.is_absolute()
        and stage.resolve(strict=True) == stage
        and wheel.name == "coverage-7.18.1-py3-none-any.whl"
    )
    actor = stage / "actor"
    source = stage / "source"
    inputs = stage / "inputs"
    out = stage / "out"
    tmp = stage / "tmp"
    need(
        Path.cwd() == source
        and shape(actor, 0o500)
        and shape(source, 0o500)
        and shape(inputs, 0o500)
        and shape(out, 0o700)
        and shape(tmp, 0o700)
        and not list(tmp.iterdir())
        and not list(out.iterdir())
    )
    need(
        set(os.environ) == {"PATH", "LANG", "LC_ALL", "HOME", "TMPDIR"}
        and os.environ["PATH"] == "/usr/bin:/bin"
        and os.environ["LANG"] == os.environ["LC_ALL"] == "C.UTF-8"
        and os.environ["HOME"] == os.environ["TMPDIR"] == str(tmp)
    )
    for key, limit in (
        (resource.RLIMIT_AS, (3 << 30, 3 << 30)),
        (resource.RLIMIT_FSIZE, (16 << 20, 16 << 20)),
        (resource.RLIMIT_CPU, (180, 180)),
        (resource.RLIMIT_CORE, (0, 0)),
        (resource.RLIMIT_NOFILE, (256, 256)),
    ):
        resource.setrlimit(key, limit)
    cpath = inputs / "context.json"
    cr, cm = held(cpath, cap=2 * 1024 * 1024)
    need(pin(cr)[:2] == [int(extent), sha])
    context = parse(cr)
    need(
        type(context) is dict
        and set(context) == {"schema", "mode", "event", "slot", "actors", "inputs", "wheel_pin4"}
        and context["schema"] == "flitz-hosted-CP3144-measured-child-context-v1"
        and context["mode"] in ("NEUTRAL", "ROUTE")
        and sorted(context["actors"]) == list(ACTORS)
    )
    MUTATED = True
    progress = Progress(int(fdsp), context["mode"])
    progress.emit("A")
    expected_inputs = [] if context["mode"] == "NEUTRAL" else list(INPUTS)
    need(
        sorted(context["inputs"]) == expected_inputs
        and sorted(p.name for p in inputs.iterdir()) == sorted(["context.json", *expected_inputs])
        and sorted(p.name for p in actor.iterdir()) == list(ACTORS)
    )
    ars = {n: held(actor / n, context["actors"][n]) for n in ACTORS}
    irs = {n: held(inputs / n, context["inputs"][n]) for n in expected_inputs}
    wr = held(wheel, context["wheel_pin4"], cap=1024 * 1024)
    names = {n[:-3] for n in ACTORS}
    need(names.isdisjoint(sys.modules) and not any(n == "coverage" or n.startswith("coverage.") for n in sys.modules))
    need(str(Path(__file__).resolve(strict=True)) == str(actor / "flitz_zip_hosted_measured_child_entry.py"))
    need(actor_registry_controls() == 8 and actor_mark_controls() == 2)
    actor_mark = shape(actor, 0o500)
    actor_path = str(actor)
    mods, modules, actor_path_before, actor_meta_before, actor_hooks_before = load_literal_actor_family(
        actor, actor_mark, context["actors"], ars
    )
    normal = mods["flitz_python_hosted_normalized_union"]
    core = mods["flitz_python_measured_existing"]
    analyser = mods["flitz_python_static_analyzer"]
    ledger = mods["flitz_python_unittest_ledger"]
    adapter = mods["flitz_zip_hosted_measured_authority"]
    runtime = mods["flitz_zip_hosted_measured_runtime"]
    analyser.ROOT = source
    analyser.WHEEL = wheel
    need(context["wheel_pin4"] == normal.WHEEL_PIN4 and normal.pin4(wr[0]) == normal.WHEEL_PIN4)
    progress.emit("B")
    pure_effect_controls = neutral_effect_controls(core, stage, wheel) if context["mode"] == "NEUTRAL" else 0
    need(pure_effect_controls == (18 if context["mode"] == "NEUTRAL" else 0))
    MUTATED = True
    effects = Effects(core, stage, wheel)
    effects.install()
    sys.path.insert(0, str(wheel))
    package = importlib.import_module("coverage")
    need(package.__file__ == str(wheel) + "/coverage/__init__.py" and package.__version__ == "7.18.1")
    progress.emit("C")
    if context["mode"] == "NEUTRAL":
        need(context["slot"] is None)
        raw = runtime.runtime_neutral(
            normal,
            core,
            adapter,
            analyser,
            ledger,
            package,
            source,
            wheel,
            out,
            context["event"],
            context["actors"]["flitz_zip_hosted_measured_runtime.py"],
            progress.emit,
        )
        result = parse(raw)
        need(result["schema"] == adapter.NEUTRAL)
        code = 0
    else:
        data = {n: v[0] for n, v in irs.items()}
        admission = adapter.admit(
            normal,
            data["template.json"],
            context["inputs"]["template.json"],
            data["workflow.raw"],
            context["event"],
            data["coverage.receipt.json"],
            data["authority.json"],
            data["baseline.json"],
            data["coverage.lcov"],
            context["inputs"]["coverage.receipt.json"],
            data["runtime.json"],
            context["inputs"]["runtime.json"],
            data["neutral.json"],
            context["actors"]["flitz_zip_hosted_measured_runtime.py"],
        )
        eligible = {r["slot_id"] for r in admission["plan"]["slots"] if r["kind"] in normal.SUPPORT}
        need(eligible == {"zip-13dd57dd5b84c81f2663", "zip-2d82449c5f3318d7fae4"} and context["slot"] in eligible)
        result = runtime.measured_route(
            normal, core, analyser, ledger, package, source, wheel, out, admission, context["slot"], progress.emit
        )
        code = result["natural_rc"]
        need(type(code) is int and 0 <= code <= 255 and code != 79)
        raw = normal.wire(result)
        progress.emit("Q")
    need(
        not effects.denied
        and runtime.no_trace()
        and Path.cwd() == source
        and actor_registry(modules, sys.modules, actor) == mods
        and tuple(sys.path) == (str(wheel), *actor_path_before)
        and actor_path not in sys.path_importer_cache
        and tuple(sys.meta_path) == actor_meta_before
        and tuple(sys.path_hooks) == actor_hooks_before
    )
    if context["mode"] == "ROUTE":
        progress.emit("R")
    need(
        actor_role_join(actor, actor_mark, context["actors"], ars)
        and all(held(inputs / n, context["inputs"][n], expected=v[1]) == v for n, v in irs.items())
        and held(cpath, expected=cm) == (cr, cm)
        and held(wheel, context["wheel_pin4"], cap=1024 * 1024, expected=wr[1]) == wr
    )
    if context["mode"] == "ROUTE":
        progress.emit("S")
    if code:
        # Known closed tested script failure cannot mint a compact profile.
        need(not any(out.iterdir()) and not any(tmp.iterdir()))
        progress.close(False)
        print("FLITZ_HOSTED_MEASURED_CHILD_KNOWN_HOLD natural=" + str(code) + " no_profile=YES", flush=True)
        return 78
    progress.emit("L")
    effects.ready_output(True)
    analyser.write_observation(out / "result.json", raw)
    effects.complete()
    need(
        held(out / "result.json", pin(raw))[0] == raw
        and actor_role_join(actor, actor_mark, context["actors"], ars)
        and held(wheel, context["wheel_pin4"], cap=1024 * 1024, expected=wr[1]) == wr
    )
    progress.emit("M")
    progress.close(True)
    print(
        "FLITZ_HOSTED_MEASURED_CHILD_COMPLETE bytes="
        + str(len(raw))
        + " sha256="
        + pin(raw)[1]
        + " memory=RETIRED trace=CLOSED no_sqlite_file=YES effects_controls="
        + str(pure_effect_controls),
        flush=True,
    )
    return 0


if __name__ == "__main__":
    try:
        result = main()
    except BaseException:
        if MUTATED:
            unknown()
        print("FLITZ_HOSTED_MEASURED_CHILD_PRELAUNCH_HOLD successor=NO", flush=True)
        result = 78
    raise SystemExit(result)
