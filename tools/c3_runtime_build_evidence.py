"""Independent C3 build/runtime evidence validator, original requirements model.

No filesystem, process, package, installation or network operation. Caller
must supply observations from an independently qualified current native graph
and held ordinary-file reader. Synthetic observations are not native evidence.
This new schema does not replace the existing historical inert reader.
"""

import hashlib
import json
import re
from dataclasses import dataclass

MAX_BODY = 64 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024
MAX_RECEIPT = 64 * 1024
MAX_ROLES = 32
MAX_PATH = 240
MAX_ANCESTORS = 12
SCHEMA = "FLITZ_C3_ENGINEERING_BUILD_EVIDENCE_R1"
HEX40 = re.compile(r"[0-9a-f]{40}\Z", re.ASCII)
HEX32 = re.compile(r"[0-9a-f]{32}\Z", re.ASCII)
HEX64 = re.compile(r"[0-9a-f]{64}\Z", re.ASCII)
ROLE = re.compile(r"[a-z][a-z0-9_]{0,47}\Z", re.ASCII)
COMPONENT = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_.-]{0,95}\Z", re.ASCII)
DLL_NAME = re.compile(r"[a-z0-9_][a-z0-9_.-]{0,119}\.dll\Z", re.ASCII)
RUNTIME_PREFIX = ("libwim", "wimlib", "libzstd", "zstd", "amdhip", "hiprtc", "hip_")
HIP_DLL = re.compile(r"amdhip64(?:_[0-9]{1,3})?\.dll\Z", re.ASCII)
NO_RECALL_ATTRIBUTES = 0x451640
RESERVED = frozenset(
    (
        "con",
        "prn",
        "aux",
        "nul",
        "com1",
        "com2",
        "com3",
        "com4",
        "com5",
        "com6",
        "com7",
        "com8",
        "com9",
        "lpt1",
        "lpt2",
        "lpt3",
        "lpt4",
        "lpt5",
        "lpt6",
        "lpt7",
        "lpt8",
        "lpt9",
    )
)
MANIFEST_PATH = "receipt/c3-build-evidence.json"
MANIFEST_ROLE = "manifest"
CAPTURE_PHASES = ("POST_MANIFEST", "POST_OUTPUTS", "PRE_CONSUME")
RUNTIME_ORDER = ("app", "zstd", "wim", "hip")
MACHINE = {"x64": 0x8664, "arm64": 0xAA64}


class Hold(ValueError):
    """Fixed typed first refusal; never contains caller data."""


def need(condition, reason):
    if not condition:
        raise Hold(reason)


def digest(body):
    return hashlib.sha256(body).hexdigest()


def canonical(value):
    return json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def small_uint(value, limit=(1 << 63) - 1):
    return type(value) is int and 0 <= value <= limit


def hex_of(pattern, value):
    return type(value) is str and pattern.fullmatch(value) is not None


def role_name(value):
    return type(value) is str and ROLE.fullmatch(value) is not None


def relative_path(path):
    if type(path) is not str or not 1 <= len(path) <= MAX_PATH:
        return False
    parts = path.split("/")
    return len(parts) <= MAX_ANCESTORS and all(
        COMPONENT.fullmatch(part) is not None
        and not part.endswith(".")
        and part.split(".", 1)[0].lower() not in RESERVED
        for part in parts
    )


@dataclass(frozen=True)
class Identity:
    volume: int
    file_number: bytes


@dataclass(frozen=True)
class Mark:
    identity: Identity
    kind: str
    attributes: int
    links: int
    extent: int
    created: int
    modified: int
    changed: int


@dataclass(frozen=True)
class Directory:
    relative: str
    mark: Mark


@dataclass(frozen=True)
class Body:
    role: str
    relative: str
    mark: Mark
    ancestors: tuple[Directory, ...]
    bytes: bytes


@dataclass(frozen=True)
class Capture:
    transaction: str
    phase: str
    roles: tuple[Body, ...]


@dataclass(frozen=True)
class Pin:
    role: str
    relative: str
    extent: int
    sha256: str


@dataclass(frozen=True)
class Output:
    role: str
    relative: str
    origin_kind: str
    source_role: str
    members_role: str
    crt_role: str


@dataclass(frozen=True)
class Graph:
    # Typed facts must originate from the separately verified native source,
    # configured link graph, PE imports and generated runtime-role observation.
    dynamic_zstd: bool
    wim_header: bool
    wim_link: bool
    wim_import: bool
    legacy_manifest: bool
    hip_header: bool
    hip_link: bool
    hip_import: bool
    hip_prerequisite: bool


@dataclass(frozen=True)
class ImportSet:
    role: str
    normal: tuple[str, ...]
    delay: tuple[str, ...]


@dataclass(frozen=True)
class Authority:
    commit: str
    tree: str
    transaction: str
    configuration: str
    architecture: str
    wim_route: str
    root: Identity
    graph: Graph
    evidence: tuple[Pin, ...]
    outputs: tuple[Output, ...]
    imports: tuple[ImportSet, ...]
    system_dlls: tuple[str, ...]


@dataclass(frozen=True)
class Terminal:
    # Independently supplied from controller; not obtained from the manifest.
    commit: str
    tree: str
    transaction: str
    state: str
    recipe_sha256: str
    toolchain_sha256: str


@dataclass(frozen=True)
class Outcome:
    state: str
    cause: str
    selected_roles: tuple[str, ...] = ()
    conditional_current_relation: bool = False
    native_observation_authority: bool = False
    rights: str = "UNASSESSED"
    package_ready: bool = False
    execution_authority: bool = False
    install_authority: bool = False
    successor_authority: bool = False


def identity(value):
    return (
        type(value) is Identity
        and small_uint(value.volume, (1 << 64) - 1)
        and value.volume != 0
        and type(value.file_number) is bytes
        and len(value.file_number) == 16
        and any(value.file_number)
    )


def mark(value, kind, volume):
    return (
        type(value) is Mark
        and identity(value.identity)
        and value.identity.volume == volume
        and type(value.kind) is str
        and value.kind == kind
        and small_uint(value.attributes, 0xFFFFFFFF)
        and not value.attributes & NO_RECALL_ATTRIBUTES
        and bool(value.attributes & 0x10) == (kind == "DIR")
        and type(value.links) is int
        and value.links == 1
        and small_uint(value.extent, MAX_BODY)
        and (kind != "DIR" or value.extent == 0)
        and all(small_uint(n) for n in (value.created, value.modified, value.changed))
    )


def wim_name(name):
    return name == "wimgapi.dll" or name.startswith(("libwim", "wimlib"))


def graph_value(graph):
    need(type(graph) is Graph, "graph-type")
    fields = (
        "dynamic_zstd",
        "wim_header",
        "wim_link",
        "wim_import",
        "legacy_manifest",
        "hip_header",
        "hip_link",
        "hip_import",
        "hip_prerequisite",
    )
    row = {name: getattr(graph, name) for name in fields}
    need(all(type(v) is bool for v in row.values()), "graph-type")
    return row


def checked_authority(authority, terminal):
    need(type(authority) is Authority and type(terminal) is Terminal, "authority-type")
    need(
        hex_of(HEX40, authority.commit)
        and hex_of(HEX40, authority.tree)
        and hex_of(HEX32, authority.transaction)
        and identity(authority.root),
        "authority-identity",
    )
    need(
        type(authority.configuration) is str
        and authority.configuration in ("CPU", "HIP_REQUIRED")
        and type(authority.architecture) is str
        and authority.architecture in MACHINE
        and type(authority.wim_route) is str
        and authority.wim_route in ("LEGACY", "ORIGINAL_ENGINEERING"),
        "authority-config",
    )
    need(
        hex_of(HEX40, terminal.commit)
        and hex_of(HEX40, terminal.tree)
        and hex_of(HEX32, terminal.transaction)
        and (terminal.commit, terminal.tree, terminal.transaction)
        == (authority.commit, authority.tree, authority.transaction),
        "transaction-context",
    )
    need(type(terminal.state) is str and terminal.state == "COMPLETE", "transaction-state")
    g = graph_value(authority.graph)
    if authority.wim_route == "ORIGINAL_ENGINEERING":
        need(not any(g[k] for k in ("wim_header", "wim_link", "wim_import", "legacy_manifest")), "original-only-wim")
    else:
        need(g["wim_header"] and g["wim_link"] and g["legacy_manifest"], "legacy-wim-graph")
    need(not g["wim_import"] or g["wim_link"], "legacy-wim-graph")
    if authority.configuration == "CPU":
        need(not any(g[k] for k in ("hip_header", "hip_link", "hip_import", "hip_prerequisite")), "cpu-hip")
    else:
        need(
            authority.architecture == "x64" and g["hip_header"] and g["hip_link"] and g["hip_prerequisite"],
            "required-hip-graph",
        )
    need(not g["hip_import"] or g["hip_link"], "required-hip-graph")
    expected_output = tuple(
        role
        for role, active in zip(RUNTIME_ORDER, (True, g["dynamic_zstd"], g["wim_import"], g["hip_import"]), strict=True)
        if active
    )
    need(
        type(authority.evidence) is tuple
        and type(authority.outputs) is tuple
        and 0 < len(authority.evidence) < MAX_ROLES
        and len(authority.outputs) == len(expected_output)
        and len(authority.evidence) + len(authority.outputs) + 1 <= MAX_ROLES,
        "authority-roster",
    )
    pins, paths = {}, {MANIFEST_ROLE: MANIFEST_PATH}
    evidence_bytes = 0
    for p in authority.evidence:
        need(
            type(p) is Pin
            and role_name(p.role)
            and p.role not in paths
            and relative_path(p.relative)
            and small_uint(p.extent, MAX_BODY)
            and p.extent > 0
            and hex_of(HEX64, p.sha256),
            "evidence-pin",
        )
        need(evidence_bytes <= MAX_TOTAL - p.extent, "evidence-budget")
        evidence_bytes += p.extent
        pins[p.role] = p
        paths[p.role] = p.relative
    required = {"recipe", "toolchain", "graph"}
    if g["legacy_manifest"]:
        required.add("wim_legacy_manifest")
    if g["hip_prerequisite"]:
        required.add("hip_prerequisite")
    for role, out in zip(expected_output, authority.outputs, strict=True):
        need(type(out) is Output and type(out.role) is str and out.role == role and role not in paths, "output-role")
        need(
            relative_path(out.relative) and out.relative.lower().endswith(".exe" if role == "app" else ".dll"),
            "output-path",
        )
        basename = out.relative.rsplit("/", 1)[1].lower()
        need(
            (role == "app")
            or (role == "zstd" and basename == "libzstd.dll")
            or (role == "wim" and basename == "libwim-15.dll")
            or (role == "hip" and HIP_DLL.fullmatch(basename) is not None),
            "output-runtime-name",
        )
        need(
            type(out.origin_kind) is str
            and out.origin_kind in ("FIRST_PARTY", "PUBLISHER")
            and (role != "app" or out.origin_kind == "FIRST_PARTY"),
            "output-origin",
        )
        for value, prefix in ((out.source_role, "source_"), (out.members_role, "members_"), (out.crt_role, "crt_")):
            need(role_name(value) and value.startswith(prefix) and value in pins, "output-provenance")
            required.add(value)
        paths[role] = out.relative
    need(set(pins) == required, "evidence-roster")

    # A complete *declared* import inventory from the separately qualified
    # native graph is joined to each PE's ordinary and delay-import names.
    # No module may be admitted merely because its DLL exists on disk.
    def names_ok(names, limit):
        return (
            type(names) is tuple
            and len(names) <= limit
            and all(type(n) is str and DLL_NAME.fullmatch(n) is not None and not n.endswith("..dll") for n in names)
            and names == tuple(sorted(set(names)))
        )

    need(
        type(authority.imports) is tuple
        and len(authority.imports) == len(expected_output)
        and names_ok(authority.system_dlls, 128),
        "import-roster",
    )
    if authority.wim_route == "ORIGINAL_ENGINEERING":
        need(not any(wim_name(n) for n in authority.system_dlls), "original-only-import")
    need(not any(n.startswith(RUNTIME_PREFIX) or wim_name(n) for n in authority.system_dlls), "system-runtime-alias")
    runtime_names = {out.relative.rsplit("/", 1)[1].lower() for out in authority.outputs if out.role != "app"}
    need(
        len(runtime_names) == len(expected_output) - 1
        and all(DLL_NAME.fullmatch(name) is not None for name in runtime_names)
        and not runtime_names.intersection(authority.system_dlls),
        "runtime-name-alias",
    )
    joined, declared = set(), []
    for row, out in zip(authority.imports, authority.outputs, strict=True):
        need(
            type(row) is ImportSet and row.role == out.role and names_ok(row.normal, 64) and names_ok(row.delay, 64),
            "import-roster",
        )
        names = set(row.normal) | set(row.delay)
        if authority.wim_route == "ORIGINAL_ENGINEERING":
            need(not any(wim_name(n) for n in names), "original-only-import")
        need(out.relative.rsplit("/", 1)[1].lower() not in names, "import-self")
        joined.update(names)
        declared.append({"role": row.role, "normal": list(row.normal), "delay": list(row.delay)})
    need(joined == runtime_names | set(authority.system_dlls), "import-closure")
    g["imports"] = declared
    g["system_dlls"] = list(authority.system_dlls)
    need(len({p.lower() for p in paths.values()}) == len(paths), "path-alias")
    need(
        hex_of(HEX64, terminal.recipe_sha256)
        and hex_of(HEX64, terminal.toolchain_sha256)
        and terminal.recipe_sha256 == pins["recipe"].sha256
        and terminal.toolchain_sha256 == pins["toolchain"].sha256,
        "terminal-input",
    )
    return g, expected_output, pins, paths


def capture_rows(value, authority, phase, paths):
    need(
        type(value) is Capture
        and type(value.transaction) is str
        and type(value.phase) is str
        and value.transaction == authority.transaction
        and value.phase == phase,
        "capture-context",
    )
    need(type(value.roles) is tuple and len(value.roles) == len(paths), "capture-roster")
    files, dir_by_path, dir_by_id, leaf_ids, lower_paths = {}, {}, {}, set(), set()
    total = 0
    for record in value.roles:
        need(
            type(record) is Body and role_name(record.role) and record.role in paths and record.role not in files,
            "capture-roster",
        )
        need(relative_path(record.relative) and record.relative == paths[record.role], "capture-path")
        folded = record.relative.lower()
        need(folded not in lower_paths, "path-alias")
        lower_paths.add(folded)
        need(
            mark(record.mark, "FILE", authority.root.volume)
            and type(record.bytes) is bytes
            and 0 < len(record.bytes) == record.mark.extent,
            "capture-file",
        )
        need(record.mark.identity not in leaf_ids and record.mark.identity not in dir_by_id, "native-identity-alias")
        leaf_ids.add(record.mark.identity)
        need(total <= MAX_TOTAL - len(record.bytes), "capture-budget")
        total += len(record.bytes)
        pieces = record.relative.split("/")
        expected = ("",) + tuple("/".join(pieces[:i]) for i in range(1, len(pieces)))
        need(type(record.ancestors) is tuple and len(record.ancestors) == len(expected), "capture-ancestry")
        for name, directory in zip(expected, record.ancestors, strict=True):
            need(
                type(directory) is Directory
                and type(directory.relative) is str
                and directory.relative == name
                and mark(directory.mark, "DIR", authority.root.volume),
                "capture-ancestry",
            )
            if name == "":
                need(directory.mark.identity == authority.root, "capture-root")
            native = directory.mark.identity
            need(native not in leaf_ids, "native-identity-alias")
            folded_dir = name.lower()
            need(
                dir_by_path.get(folded_dir, directory) == directory and dir_by_id.get(native, folded_dir) == folded_dir,
                "native-directory-alias",
            )
            dir_by_path[folded_dir] = directory
            dir_by_id[native] = folded_dir
        files[record.role] = record
    need(set(files) == set(paths), "capture-roster")
    # Avoid a file-as-ancestor or directory/case alias in the closed tree.
    need(not lower_paths.intersection(dir_by_path), "path-alias")
    return files


def u16(body, offset):
    need(type(offset) is int and 0 <= offset <= len(body) - 2, "pe-extent")
    return int.from_bytes(body[offset : offset + 2], "little")


def u32(body, offset):
    need(type(offset) is int and 0 <= offset <= len(body) - 4, "pe-extent")
    return int.from_bytes(body[offset : offset + 4], "little")


def machine_shape(body, architecture, expected_dll):
    # Bounded physical PE subset, not a loader, signature, cryptographic trust
    # or complete ABI proof. Actual import/member/CRT graph is distinct evidence.
    need(type(body) is bytes and 256 <= len(body) <= MAX_BODY and body[:2] == b"MZ", "pe-magic")
    off = u32(body, 0x3C)
    need(64 <= off <= len(body) - 24 and off % 4 == 0 and body[off : off + 4] == b"PE\0\0", "pe-signature")
    coff = off + 4
    need(u16(body, coff) == MACHINE[architecture], "pe-machine")
    count, opt = u16(body, coff + 2), u16(body, coff + 16)
    characteristics = u16(body, coff + 18)
    need(
        1 <= count <= 96
        and 112 <= opt <= 512
        and characteristics & 2 != 0
        and bool(characteristics & 0x2000) == expected_dll,
        "pe-kind",
    )
    start = coff + 20
    stop = start + opt
    need(stop <= len(body) and u16(body, start) == 0x20B, "pe-optional")
    headers = u32(body, start + 60)
    directories = u32(body, start + 108)
    need(directories <= 16 and 112 + directories * 8 <= opt and stop + count * 40 <= headers <= len(body), "pe-headers")
    ranges, sections, virtual_ranges = [], [], []
    for i in range(count):
        sec = stop + 40 * i
        virtual_size, va = u32(body, sec + 8), u32(body, sec + 12)
        size, pointer = u32(body, sec + 16), u32(body, sec + 20)
        virtual_extent = max(virtual_size, size)
        need(va != 0 and virtual_extent > 0 and virtual_extent <= (1 << 32) - va, "pe-section")
        virtual_ranges.append((va, va + virtual_extent))
        if size:
            need(virtual_size > 0 and headers <= pointer <= len(body) and size <= len(body) - pointer, "pe-section")
            ranges.append((pointer, pointer + size))
            sections.append((va, pointer, min(virtual_size, size)))
        else:
            need(pointer == 0, "pe-section")
    for group in (ranges, virtual_ranges):
        group.sort()
        need(bool(group) and all(a[1] <= b[0] for a, b in zip(group[:-1], group[1:], strict=True)), "pe-section")

    def mapping(rva, extent):
        need(0 < rva < (1 << 32) and 0 < extent <= (1 << 32) - rva, "pe-rva")
        hits = [
            (pointer + rva - va, size - (rva - va))
            for va, pointer, size in sections
            if va <= rva and rva - va <= size and extent <= size - (rva - va)
        ]
        need(len(hits) == 1, "pe-rva")
        return hits[0]

    def name(rva):
        at, avail = mapping(rva, 1)
        end = body.find(b"\0", at, at + min(avail, 128))
        need(end > at, "pe-import-name")
        try:
            value = body[at:end].decode("ascii").lower()
        except UnicodeError:
            raise Hold("pe-import-name") from None
        need(DLL_NAME.fullmatch(value) is not None and not value.endswith("..dll"), "pe-import-name")
        return value

    def directory(index):
        if index >= directories:
            return 0, 0
        pos = start + 112 + index * 8
        address, size = u32(body, pos), u32(body, pos + 4)
        need(bool(address) == bool(size), "pe-directory")
        return address, size

    # No bound-import or managed-image provider admitted by this narrow
    # fixture. Do not equate name matching with symbol or loader closure.
    need(directory(11) == (0, 0) and directory(14) == (0, 0), "pe-unadmitted-directory")

    def import_names(index, stride):
        rva, size = directory(index)
        if not rva:
            return ()
        need(stride <= size <= stride * 65 and size % stride == 0, "pe-import-directory")
        at, _ = mapping(rva, size)
        names, ended = [], False
        for offset in range(at, at + size, stride):
            fields = tuple(u32(body, offset + i) for i in range(0, stride, 4))
            if not any(fields):
                ended = True
                continue
            need(not ended and len(names) < 64, "pe-import-end")
            if index == 1:
                lookup, timestamp, forwarder, name_rva, iat = fields
                need(
                    timestamp == 0 and forwarder in (0, 0xFFFFFFFF) and name_rva != 0 and iat != 0,
                    "pe-import-descriptor",
                )
                mapping(iat, 8)
                if lookup:
                    mapping(lookup, 8)
            else:
                attrs, name_rva, handle, iat, lookup, bound, unload, timestamp = fields
                need(
                    attrs == 1
                    and name_rva != 0
                    and handle != 0
                    and iat != 0
                    and lookup != 0
                    and bound == timestamp == 0,
                    "pe-delay-descriptor",
                )
                mapping(iat, 8)
                mapping(lookup, 8)
                if unload:
                    mapping(unload, 8)
            item = name(name_rva)
            need(item not in names, "pe-import-duplicate")
            names.append(item)
        need(ended and bool(names), "pe-import-end")
        return tuple(sorted(names))

    return {
        "architecture": architecture,
        "dll": expected_dll,
        "normal_imports": import_names(1, 20),
        "delay_imports": import_names(13, 32),
    }


def no_duplicate(pairs):
    need(len(pairs) <= 64, "receipt-budget")
    result = {}
    for key, value in pairs:
        need(key not in result, "receipt-duplicate")
        result[key] = value
    return result


def read_receipt(body):
    need(type(body) is bytes and 0 < len(body) <= MAX_RECEIPT, "receipt-extent")
    try:
        # Exact ASCII canonical encoding. No arbitrary numeric or float syntax.
        def number(text):
            need(len(text) <= 10 and text.isascii() and text.isdecimal(), "receipt-number")
            return int(text)

        def refuse(_):
            raise Hold("receipt-number")

        value = json.loads(
            body.decode("ascii"),
            object_pairs_hook=no_duplicate,
            parse_int=number,
            parse_float=refuse,
            parse_constant=refuse,
        )
    except Hold:
        raise
    except (ValueError, UnicodeError, RecursionError):
        raise Hold("receipt-json") from None
    pending = [(value, 1)]
    count = 0
    while pending:
        item, depth = pending.pop()
        count += 1
        need(count <= 2048 and depth <= 12, "receipt-budget")
        if type(item) is dict:
            need(
                all(
                    type(key) is str and 0 < len(key) <= 48 and all(32 <= ord(ch) <= 126 for ch in key) for key in item
                ),
                "receipt-key",
            )
            pending.extend((sub, depth + 1) for sub in item.values())
        elif type(item) is list:
            need(len(item) <= 128, "receipt-budget")
            pending.extend((sub, depth + 1) for sub in item)
        elif type(item) is str:
            need(len(item) <= 512 and all(32 <= ord(ch) <= 126 for ch in item), "receipt-string")
        else:
            need(type(item) in (int, bool, type(None)), "receipt-number")
    need(
        type(value) is dict
        and set(value) == {"payload", "sha256"}
        and type(value["payload"]) is dict
        and hex_of(HEX64, value["sha256"]),
        "receipt-envelope",
    )
    need(canonical(value) == body, "receipt-canonical")
    need(digest(canonical(value["payload"])) == value["sha256"], "receipt-digest")
    return value["payload"]


def expected_payload(authority, terminal, graph, pins, records):
    result = []
    for plan, imports in zip(authority.outputs, authority.imports, strict=True):
        r = records[plan.role]
        shape = machine_shape(r.bytes, authority.architecture, plan.role != "app")
        need(shape["normal_imports"] == imports.normal and shape["delay_imports"] == imports.delay, "pe-import-graph")
        # No source title or commercial rights inference from matching bodies.
        result.append(
            {
                "role": plan.role,
                "path": plan.relative,
                "bytes": len(r.bytes),
                "sha256": digest(r.bytes),
                **shape,
                "origin_kind": plan.origin_kind,
                "source_role": plan.source_role,
                "source_sha256": pins[plan.source_role].sha256,
                "members_role": plan.members_role,
                "members_sha256": pins[plan.members_role].sha256,
                "crt_role": plan.crt_role,
                "crt_sha256": pins[plan.crt_role].sha256,
            }
        )
    return {
        "schema": SCHEMA,
        "commit": authority.commit,
        "tree": authority.tree,
        "transaction": authority.transaction,
        "state": terminal.state,
        "configuration": authority.configuration,
        "architecture": authority.architecture,
        "wim_route": authority.wim_route,
        "recipe_sha256": terminal.recipe_sha256,
        "toolchain_sha256": terminal.toolchain_sha256,
        "graph_sha256": pins["graph"].sha256,
        "graph": graph,
        "evidence": [
            {"role": name, "path": p.relative, "bytes": p.extent, "sha256": p.sha256}
            for name, p in sorted(pins.items())
        ],
        "outputs": result,
        "rights": "UNASSESSED",
        "package_ready": False,
    }


def validate(authority, terminal, captures):
    """Pure conditional evidence relation, not authority to execute a package."""
    graph, active, pins, paths = checked_authority(authority, terminal)
    need(type(captures) is tuple and len(captures) == len(CAPTURE_PHASES), "capture-count")
    records = None
    for capture, phase in zip(captures, CAPTURE_PHASES, strict=True):
        rows = capture_rows(capture, authority, phase, paths)
        if records is None:
            records = rows
        else:
            for role in paths:
                prior, current = records[role], rows[role]
                need(prior.mark == current.mark and prior.ancestors == current.ancestors, "capture-identity-repeat")
                need(prior.bytes == current.bytes, "capture-body-repeat")
    for role, p in pins.items():
        data = records[role].bytes
        need(len(data) == p.extent and digest(data) == p.sha256, "evidence-body")
    need(records["graph"].bytes == canonical(graph), "graph-body")
    payload = read_receipt(records[MANIFEST_ROLE].bytes)
    # A legacy receipt remains the concern of its existing inert reader only.
    need(type(payload.get("schema")) is str and payload["schema"] == SCHEMA, "receipt-schema")
    expected = expected_payload(authority, terminal, graph, pins, records)
    # Canonical-byte equality distinguishes bool from integer and rejects
    # extra fields or even an internally consistent but stale manifest.
    need(canonical(payload) == canonical(expected), "receipt-context")
    return active


class Gate:
    """One-use independent relation. No fallback or successor authority."""

    def __init__(self):
        self._used = False

    def consume(self, authority, terminal, captures):
        if self._used:
            return Outcome("HOLD", "already-consumed")
        self._used = True
        try:
            active = validate(authority, terminal, captures)
        except Hold as error:
            return Outcome("HOLD", str(error))
        except (TypeError, ValueError, KeyError, AttributeError, OverflowError, RecursionError):
            return Outcome("HOLD", "invalid-evidence")
        return Outcome("ENGINEERING_RELATION_ONLY", "none", active, conditional_current_relation=True)
