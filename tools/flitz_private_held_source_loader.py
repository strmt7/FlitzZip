"""Fixed first-party held-source import; no filesystem or bytecode fallback."""

import hashlib
import importlib.machinery
import sys
import types

FIXED_HELD_NAMES = frozenset(
    {
        "semgrep_private_registry_replay",
        "flitz_semgrep_private_wheel_mirror",
        "flitz_semgrep_private_wheel_selection",
        "flitz_semgrep_private_pypi_transport",
        "flitz_semgrep_private_metadata_replay",
        "flitz_semgrep_private_wheel_body_direct",
        "flitz_semgrep_private_wheel_custody",
        "flitz_private_inert_wheel_stock",
        "flitz_private_inert_wheel_inventory",
        "flitz_private_wheel_body_parent",
    }
)


class HeldSourceError(ValueError):
    """Fixed refusal, never raw source or an arbitrary path."""


def held_need(ok):
    if not ok:
        raise HeldSourceError("HELD_SOURCE")


class ExactHeldSourceLoader(importlib.machinery.SourceFileLoader):
    """Use only the caller's separately verified immutable first-party bytes."""

    def __init__(self, name, raw, expected):
        held_need(type(name) is str and name in FIXED_HELD_NAMES)
        held_need(
            type(raw) is bytes and 0 < len(raw) <= 262144 and raw.isascii() and raw.endswith(b"\n") and b"\r" not in raw
        )
        held_need(
            type(expected) is tuple
            and len(expected) == 2
            and type(expected[0]) is int
            and expected[0] == len(raw)
            and type(expected[1]) is str
            and hashlib.sha256(raw).hexdigest() == expected[1]
        )
        super().__init__(name, "<flitz-held-" + name + ">")
        self.raw = raw
        self.expected = expected
        self.requests = 0
        self.failed = False

    def demand(self, ok):
        if self.failed or not ok:
            self.failed = True
            raise HeldSourceError("HELD_SOURCE")

    def get_filename(self, fullname):
        self.demand(type(fullname) is str and fullname == self.name)
        return self.path

    def path_stats(self, path):
        # CPython SourceLoader.get_code catches this exact OSError. It leaves
        # source_mtime unset and does not read or write a bytecode cache.
        self.demand(type(path) is str and path == self.path)
        raise OSError("Fixed held source has no filesystem timestamp")

    def get_data(self, path):
        self.demand(type(path) is str and path == self.path and self.requests == 0)
        self.demand((len(self.raw), hashlib.sha256(self.raw).hexdigest()) == self.expected)
        self.requests = 1
        return self.raw

    def set_data(self, path, data, **kwargs):
        self.demand(False)

    def source_to_code(self, data, path, *, _optimize=-1):
        self.demand(
            type(path) is str
            and path == self.path
            and data is self.raw
            and self.requests == 1
            and type(_optimize) is int
            and _optimize == -1
        )
        return super().source_to_code(data, path, _optimize=_optimize)

    def get_resource_reader(self, fullname):
        self.demand(type(fullname) is str and fullname == self.name)
        return None

    def load_module(self, fullname):
        self.demand(False)

    def verified(self, module):
        spec = getattr(module, "__spec__", None)
        return (
            type(module) is types.ModuleType
            and module.__name__ == self.name
            and sys.modules.get(self.name) is module
            and type(spec) is importlib.machinery.ModuleSpec
            and spec.name == self.name
            and spec.loader is self
            and module.__loader__ is self
            and spec.origin is None
            and spec.has_location is False
            and spec.submodule_search_locations is None
            and module.__package__ == ""
            and not hasattr(module, "__file__")
            and self.requests == 1
            and self.failed is False
            and (len(self.raw), hashlib.sha256(self.raw).hexdigest()) == self.expected
        )


def load_fixed_held_source(name, raw, expected):
    # This is not a source authority. The exact fixed caller must independently
    # bind this role and digest to its trusted source before requesting import.
    held_need(type(name) is str and name in FIXED_HELD_NAMES and name not in sys.modules)
    loader = ExactHeldSourceLoader(name, raw, expected)
    module = types.ModuleType(name)
    module.__spec__ = importlib.machinery.ModuleSpec(name, loader, origin=None)
    module.__loader__ = loader
    module.__package__ = ""
    sys.modules[name] = module
    try:
        loader.exec_module(module)
        held_need(
            loader.verified(module)
            and loader.name == name
            and loader.raw is raw
            and loader.expected == expected
            and loader.path == "<flitz-held-" + name + ">"
        )
    except BaseException:
        if sys.modules.get(name) is module:
            del sys.modules[name]
        raise HeldSourceError("HELD_SOURCE") from None
    return module
