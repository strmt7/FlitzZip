"""Independent inert synthetic C3 receipt/PE/transaction controls.

No real program, publisher artifact, customer file, native API or installation.
Fixture serializer is separate from the candidate's expected_payload helper.
"""

import hashlib
import json
import struct
import unittest
from copy import deepcopy
from dataclasses import replace

import c3_runtime_build_evidence as c


def sha(b):
    return hashlib.sha256(b).hexdigest()


def wire(obj):
    return json.dumps(obj, sort_keys=True, ensure_ascii=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def envelope(payload):
    return wire({"payload": payload, "sha256": sha(wire(payload))})


def pe(arch, dll, names=(), delay=()):
    # Synthetic PE32+ header, one disjoint raw section, two bounded name tables.
    # No executable code or complete ABI; not a runnable Windows binary.
    b = bytearray(2048)

    def w16(at, n):
        struct.pack_into("<H", b, at, n)

    def w32(at, n):
        struct.pack_into("<I", b, at, n)

    b[:2] = b"MZ"
    w32(0x3C, 128)
    b[128:132] = b"PE\0\0"
    w16(132, 0x8664 if arch == "x64" else 0xAA64)
    w16(134, 1)
    w16(148, 240)
    w16(150, 2 | (0x2000 if dll else 0))
    opt = 152
    w16(opt, 0x20B)
    w32(opt + 60, 512)
    w32(opt + 108, 16)
    section = opt + 240
    b[section : section + 8] = b".fixture"
    for at, n in ((section + 8, 1536), (section + 12, 0x1000), (section + 16, 1536), (section + 20, 512)):
        w32(at, n)
    name_at = 0x1300
    for table, rows, stride, rva in ((1, names, 20, 0x1000), (13, delay, 32, 0x1100)):
        if not rows:
            continue
        w32(opt + 112 + table * 8, rva)
        w32(opt + 116 + table * 8, stride * (len(rows) + 1))
        for index, name in enumerate(rows):
            pos = 512 + rva - 0x1000 + stride * index
            text = name.encode("ascii") + b"\0"
            b[512 + name_at - 0x1000 : 512 + name_at - 0x1000 + len(text)] = text
            if table == 1:
                struct.pack_into("<5I", b, pos, 0x1500, 0, 0, name_at, 0x1508)
            else:
                struct.pack_into("<8I", b, pos, 1, name_at, 0x1520, 0x1530, 0x1540, 0, 0, 0)
            name_at += len(text)
    return bytes(b)


def serial(n):
    return c.Identity(42, n.to_bytes(16, "little"))


def mark(n, kind, extent=0):
    return c.Mark(serial(n), kind, 0x10 if kind == "DIR" else 0x20, 1, extent, 100, 200, 300)


def fixture(config="CPU", wim="LEGACY", arch="x64", zstd=True, hip_local=True, names_override=None, system_extra=()):
    is_hip = config == "HIP_REQUIRED"
    is_legacy = wim == "LEGACY"
    active = ["app"]
    if zstd:
        active.append("zstd")
    if is_legacy:
        active.append("wim")
    if is_hip and hip_local:
        active.append("hip")
    runtime_names = {"app": "sample.exe", "zstd": "libzstd.dll", "wim": "libwim-15.dll", "hip": "amdhip64.dll"}
    if names_override is not None:
        runtime_names.update(names_override)
    outputs = tuple(
        c.Output(
            role,
            "bin/" + runtime_names[role],
            "FIRST_PARTY" if role == "app" else "PUBLISHER",
            "source_" + role,
            "members_" + role,
            "crt_" + role,
        )
        for role in active
    )
    app_normal = ["kernel32.dll", "vcruntime140.dll", *system_extra]
    app_delay = []
    if zstd:
        app_normal.append(runtime_names["zstd"])
    if is_legacy:
        app_delay.append(runtime_names["wim"])
    if is_hip and hip_local:
        app_delay.append(runtime_names["hip"])
    imports = tuple(
        c.ImportSet(
            role,
            tuple(sorted(app_normal)) if role == "app" else ("kernel32.dll",),
            tuple(sorted(app_delay)) if role == "app" else (),
        )
        for role in active
    )
    system = tuple(sorted(("kernel32.dll", "vcruntime140.dll", *system_extra)))
    graph = c.Graph(zstd, is_legacy, is_legacy, is_legacy, is_legacy, is_hip, is_hip, is_hip and hip_local, is_hip)
    # Independent explicit graph document, no candidate graph serializer.
    graph_dict = {
        "dynamic_zstd": zstd,
        "wim_header": is_legacy,
        "wim_link": is_legacy,
        "wim_import": is_legacy,
        "legacy_manifest": is_legacy,
        "hip_header": is_hip,
        "hip_link": is_hip,
        "hip_import": is_hip and hip_local,
        "hip_prerequisite": is_hip,
        "imports": [{"role": row.role, "normal": list(row.normal), "delay": list(row.delay)} for row in imports],
        "system_dlls": list(system),
    }
    data = {
        "recipe": b"synthetic immutable recipe",
        "toolchain": b"synthetic toolchain closure",
        "graph": wire(graph_dict),
    }
    if is_legacy:
        data["wim_legacy_manifest"] = b"synthetic legacy role metadata"
    if is_hip:
        data["hip_prerequisite"] = b"synthetic separately expected HIP prerequisite"
    for row in outputs:
        for key in (row.source_role, row.members_role, row.crt_role):
            data[key] = ("synthetic independent " + key).encode("ascii")
    pins = tuple(c.Pin(role, "proof/" + role + ".bin", len(body), sha(body)) for role, body in sorted(data.items()))
    authority = c.Authority(
        "a" * 40, "b" * 40, "c" * 32, config, arch, wim, serial(1), graph, pins, outputs, imports, system
    )
    terminal = c.Terminal("a" * 40, "b" * 40, "c" * 32, "COMPLETE", sha(data["recipe"]), sha(data["toolchain"]))
    paths = {p.role: p.relative for p in pins}
    selected = []
    for out, imp in zip(outputs, imports, strict=True):
        body = pe(arch, out.role != "app", imp.normal, imp.delay)
        data[out.role] = body
        paths[out.role] = out.relative
        selected.append(
            {
                "role": out.role,
                "path": out.relative,
                "bytes": len(body),
                "sha256": sha(body),
                "architecture": arch,
                "dll": out.role != "app",
                "normal_imports": list(imp.normal),
                "delay_imports": list(imp.delay),
                "origin_kind": out.origin_kind,
                "source_role": out.source_role,
                "source_sha256": sha(data[out.source_role]),
                "members_role": out.members_role,
                "members_sha256": sha(data[out.members_role]),
                "crt_role": out.crt_role,
                "crt_sha256": sha(data[out.crt_role]),
            }
        )
    payload = {
        "schema": "FLITZ_C3_ENGINEERING_BUILD_EVIDENCE_R1",
        "commit": "a" * 40,
        "tree": "b" * 40,
        "transaction": "c" * 32,
        "state": "COMPLETE",
        "configuration": config,
        "architecture": arch,
        "wim_route": wim,
        "recipe_sha256": sha(data["recipe"]),
        "toolchain_sha256": sha(data["toolchain"]),
        "graph_sha256": sha(data["graph"]),
        "graph": graph_dict,
        "evidence": [{"role": p.role, "path": p.relative, "bytes": p.extent, "sha256": p.sha256} for p in pins],
        "outputs": selected,
        "rights": "UNASSESSED",
        "package_ready": False,
    }
    data["manifest"] = envelope(payload)
    paths["manifest"] = "receipt/c3-build-evidence.json"
    dir_names = {""}
    for path in paths.values():
        parts = path.split("/")
        dir_names.update("/".join(parts[:i]) for i in range(1, len(parts)))
    directories = {path: c.Directory(path, mark(i + 1, "DIR")) for i, path in enumerate(sorted(dir_names))}
    rows = []
    for i, role in enumerate(sorted(paths)):
        path, body = paths[role], data[role]
        parts = path.split("/")
        ancestors = ("",) + tuple("/".join(parts[:k]) for k in range(1, len(parts)))
        rows.append(
            c.Body(role, path, mark(100 + i, "FILE", len(body)), tuple(directories[x] for x in ancestors), body)
        )
    captures = tuple(
        c.Capture("c" * 32, phase, deepcopy(tuple(rows))) for phase in ("POST_MANIFEST", "POST_OUTPUTS", "PRE_CONSUME")
    )
    return authority, terminal, captures, payload


def patch_rows(captures, role, update, which=(0, 1, 2)):
    changed = []
    for i, cap in enumerate(captures):
        if i in which:
            rows = tuple(update(r) if r.role == role else r for r in cap.roles)
            cap = replace(cap, roles=rows)
        changed.append(cap)
    return tuple(changed)


def update_body(record, body):
    return replace(record, bytes=body, mark=replace(record.mark, extent=len(body)))


def byte_change(body, at, value):
    b = bytearray(body)
    b[at : at + len(value)] = value
    return bytes(b)


def manifest_change(captures, payload):
    return patch_rows(captures, "manifest", lambda r: update_body(r, envelope(payload)))


class TestC3Receipt(unittest.TestCase):
    def setUp(self):
        self.a, self.t, self.s, self.payload = fixture()

    def hold(self, reason, a=None, t=None, s=None):
        gate = c.Gate()
        result = gate.consume(self.a if a is None else a, self.t if t is None else t, self.s if s is None else s)
        self.assertEqual((result.state, result.cause), ("HOLD", reason))
        self.assertFalse(result.conditional_current_relation)
        self.assertFalse(result.native_observation_authority)
        self.assertFalse(result.package_ready)
        self.assertFalse(result.execution_authority)
        self.assertFalse(result.install_authority)
        self.assertFalse(result.successor_authority)
        self.assertEqual(gate.consume(self.a, self.t, self.s).cause, "already-consumed")

    def test_positive_five_and_sticky(self):
        for config, wim, arch, zstd, hip_local, roles in (
            ("CPU", "LEGACY", "x64", True, False, ("app", "zstd", "wim")),
            ("HIP_REQUIRED", "ORIGINAL_ENGINEERING", "x64", True, True, ("app", "zstd", "hip")),
            ("CPU", "ORIGINAL_ENGINEERING", "x64", False, False, ("app",)),
            ("CPU", "ORIGINAL_ENGINEERING", "arm64", True, False, ("app", "zstd")),
            ("HIP_REQUIRED", "ORIGINAL_ENGINEERING", "x64", False, False, ("app",)),
        ):
            a, t, s, _ = fixture(config, wim, arch, zstd, hip_local)
            gate = c.Gate()
            result = gate.consume(a, t, s)
            self.assertEqual(
                (result.state, result.cause, result.selected_roles), ("ENGINEERING_RELATION_ONLY", "none", roles)
            )
            self.assertTrue(result.conditional_current_relation)
            self.assertFalse(result.native_observation_authority)
            self.assertEqual(result.rights, "UNASSESSED")
            self.assertFalse(result.package_ready)
            self.assertFalse(result.execution_authority)
            self.assertFalse(result.install_authority)
            self.assertFalse(result.successor_authority)
            self.assertEqual(gate.consume(a, t, s).cause, "already-consumed")

    def test_terminal_ten(self):
        for state in ("ACTIVE", "FAILED", "INCOMPLETE", "STALE"):
            self.hold("transaction-state", t=replace(self.t, state=state))
        for field in ("commit", "tree"):
            self.hold("transaction-context", t=replace(self.t, **{field: "e" * 40}))
        self.hold("transaction-context", t=replace(self.t, transaction="e" * 32))
        for field in ("recipe_sha256", "toolchain_sha256"):
            self.hold("terminal-input", t=replace(self.t, **{field: "e" * 64}))
        self.hold("authority-config", a=replace(self.a, configuration="OTHER"))

    def test_graph_and_roles_twelve(self):
        self.hold("original-only-wim", a=replace(self.a, wim_route="ORIGINAL_ENGINEERING"))
        self.hold("legacy-wim-graph", a=replace(self.a, graph=replace(self.a.graph, wim_link=False)))
        self.hold("cpu-hip", a=replace(self.a, graph=replace(self.a.graph, hip_header=True)))
        self.hold("required-hip-graph", a=replace(self.a, configuration="HIP_REQUIRED"))
        self.hold(
            "output-role", a=replace(self.a, outputs=(replace(self.a.outputs[0], role="unknown"), *self.a.outputs[1:]))
        )
        self.hold("authority-roster", a=replace(self.a, outputs=self.a.outputs[:-1]))
        self.hold(
            "output-provenance",
            a=replace(self.a, outputs=(replace(self.a.outputs[0], source_role="recipe"), *self.a.outputs[1:])),
        )
        self.hold(
            "evidence-roster",
            a=replace(self.a, evidence=(*self.a.evidence, c.Pin("unknown", "proof/other.bin", 1, "a" * 64))),
        )
        self.hold("system-runtime-alias", a=replace(self.a, system_dlls=("libwim.dll",)))
        self.hold("import-roster", a=replace(self.a, imports=self.a.imports[:-1]))
        self.hold("import-closure", a=replace(self.a, system_dlls=()))
        clean, terminal, caps, _ = fixture("CPU", "ORIGINAL_ENGINEERING", zstd=False)
        self.hold(
            "evidence-roster",
            a=replace(clean, evidence=(*clean.evidence, c.Pin("wim_legacy_manifest", "proof/legacy.bin", 1, "a" * 64))),
            t=terminal,
            s=caps,
        )

    def test_exact_runtime_names_and_no_recall(self):
        # Coherent independent graph, actual synthetic bytes and manifest are
        # deliberately forged with wrong runtime names, not just digest damage.
        for cfg, wim, overrides in (
            ("CPU", "ORIGINAL_ENGINEERING", {"zstd": "libwim-15.dll"}),
            ("CPU", "LEGACY", {"wim": "renamed-wim.dll"}),
            ("HIP_REQUIRED", "ORIGINAL_ENGINEERING", {"hip": "amdhip64_1234.dll"}),
        ):
            a, terminal, captures, _ = fixture(cfg, wim, names_override=overrides)
            self.hold("output-runtime-name", a=a, t=terminal, s=captures)
        for alt in ("wimgapi.dll", "wimlib.dll"):
            a, terminal, captures, _ = fixture("CPU", "ORIGINAL_ENGINEERING", system_extra=(alt,))
            self.hold("original-only-import", a=a, t=terminal, s=captures)
        a, terminal, captures, _ = fixture(
            "HIP_REQUIRED", "ORIGINAL_ENGINEERING", names_override={"hip": "amdhip64_7.dll"}
        )
        gate = c.Gate()
        accepted = gate.consume(a, terminal, captures)
        self.assertEqual(accepted.state, "ENGINEERING_RELATION_ONLY")
        self.assertTrue(accepted.conditional_current_relation)
        self.assertFalse(accepted.native_observation_authority)
        self.assertFalse(accepted.package_ready)
        self.assertEqual(gate.consume(a, terminal, captures).cause, "already-consumed")
        a, terminal, captures, _ = fixture("CPU", "ORIGINAL_ENGINEERING")
        direct = replace(a.imports[0], normal=tuple(sorted((*a.imports[0].normal, "wimgapi.dll"))))
        self.hold("original-only-import", a=replace(a, imports=(direct, *a.imports[1:])), t=terminal, s=captures)
        for bit in (0x40, 0x200, 0x1000, 0x10000, 0x40000, 0x400000):
            self.hold(
                "capture-file",
                s=patch_rows(
                    self.s,
                    "app",
                    lambda r, bit=bit: replace(r, mark=replace(r.mark, attributes=r.mark.attributes | bit)),
                ),
            )

    def test_authority_paths_six(self):
        for path in ("../sample.exe", "bin/../sample.exe", "bin/CON.exe", "bin/sample.exe:ads", "bin/sample.exe."):
            out = replace(self.a.outputs[0], relative=path)
            self.hold("output-path", a=replace(self.a, outputs=(out, *self.a.outputs[1:])))
        pins = list(self.a.evidence)
        pins[1] = replace(pins[1], relative=pins[0].relative.upper())
        self.hold("path-alias", a=replace(self.a, evidence=tuple(pins)))

    def test_capture_roster_and_context_eight(self):
        self.hold("capture-count", s=self.s[:2])
        self.hold("capture-context", s=(replace(self.s[0], phase="PRE_CONSUME"), *self.s[1:]))
        self.hold("capture-context", s=(replace(self.s[0], transaction="d" * 32), *self.s[1:]))
        rows = self.s[0].roles
        self.hold("capture-roster", s=(replace(self.s[0], roles=rows[:-1]), *self.s[1:]))
        self.hold("capture-roster", s=(replace(self.s[0], roles=rows + (rows[0],)), *self.s[1:]))
        self.hold("capture-roster", s=(replace(self.s[0], roles=rows[:-1] + (rows[0],)), *self.s[1:]))
        self.hold("capture-path", s=patch_rows(self.s, "app", lambda r: replace(r, relative=r.relative.upper())))
        self.hold("capture-path", s=patch_rows(self.s, "app", lambda r: replace(r, relative="../sample.exe")))

    def test_identity_and_repeat_eleven(self):
        for update in (
            lambda r: replace(r, mark=replace(r.mark, links=2)),
            lambda r: replace(r, mark=replace(r.mark, attributes=r.mark.attributes | 0x400)),
            lambda r: replace(r, mark=replace(r.mark, extent=r.mark.extent + 1)),
        ):
            self.hold("capture-file", s=patch_rows(self.s, "app", update))
        self.hold("capture-ancestry", s=patch_rows(self.s, "app", lambda r: replace(r, ancestors=r.ancestors[:-1])))
        self.hold(
            "capture-ancestry",
            s=patch_rows(
                self.s,
                "app",
                lambda r: replace(
                    r,
                    ancestors=(
                        replace(r.ancestors[0], mark=replace(r.ancestors[0].mark, attributes=0x410)),
                        *r.ancestors[1:],
                    ),
                ),
            ),
        )
        self.hold(
            "capture-root",
            s=patch_rows(
                self.s,
                "app",
                lambda r: replace(
                    r,
                    ancestors=(
                        replace(r.ancestors[0], mark=replace(r.ancestors[0].mark, identity=serial(88))),
                        *r.ancestors[1:],
                    ),
                ),
            ),
        )
        self.hold(
            "capture-identity-repeat",
            s=patch_rows(self.s, "app", lambda r: replace(r, mark=replace(r.mark, identity=serial(99))), (1,)),
        )
        self.hold(
            "capture-identity-repeat",
            s=patch_rows(self.s, "app", lambda r: replace(r, mark=replace(r.mark, changed=301)), (2,)),
        )
        self.hold(
            "capture-body-repeat",
            s=patch_rows(self.s, "app", lambda r: replace(r, bytes=byte_change(r.bytes, 1000, b"x")), (1,)),
        )
        for phase in (1, 2):
            self.hold(
                "capture-body-repeat",
                s=patch_rows(self.s, "manifest", lambda r: replace(r, bytes=byte_change(r.bytes, 1, b"x")), (phase,)),
            )

    def test_native_alias_and_evidence_five(self):
        first = next(r for r in self.s[0].roles if r.role == "app")
        self.hold(
            "native-identity-alias",
            s=patch_rows(self.s, "zstd", lambda r: replace(r, mark=replace(r.mark, identity=first.mark.identity))),
        )
        self.hold(
            "native-identity-alias",
            s=patch_rows(self.s, "app", lambda r: replace(r, mark=replace(r.mark, identity=self.a.root))),
        )
        for role in ("source_app", "members_app", "crt_app"):
            self.hold(
                "evidence-body", s=patch_rows(self.s, role, lambda r: replace(r, bytes=byte_change(r.bytes, 0, b"x")))
            )

    def test_pe_eleven(self):
        def patch(role, at, value, reason):
            self.hold(reason, s=patch_rows(self.s, role, lambda r: replace(r, bytes=byte_change(r.bytes, at, value))))

        patch("zstd", 132, struct.pack("<H", 0xAA64), "pe-machine")
        patch("zstd", 150, struct.pack("<H", 2), "pe-kind")
        patch("app", 128, b"BAD!", "pe-signature")
        patch("app", 152, struct.pack("<H", 0x10B), "pe-optional")
        patch("app", 152 + 60, struct.pack("<I", 10), "pe-headers")
        patch("app", 392 + 20, struct.pack("<I", 2040), "pe-section")
        patch("app", 152 + 112 + 11 * 8, struct.pack("<II", 0x1000, 20), "pe-unadmitted-directory")
        patch("app", 152 + 112 + 1 * 8, struct.pack("<II", 0xFFFFFF00, 80), "pe-rva")
        patch("app", 512 + 0x100, struct.pack("<I", 0), "pe-delay-descriptor")
        patch("app", 512 + 0x300, b"/", "pe-import-name")
        # Same length, valid alternative DLL spelling, but no matching graph.
        patch("app", 512 + 0x300, b"karnel32.dll", "pe-import-graph")

    def test_output_hash_extent_and_graph_three(self):
        self.hold(
            "receipt-context",
            s=patch_rows(self.s, "zstd", lambda r: replace(r, bytes=byte_change(r.bytes, 1000, b"x"))),
        )
        self.hold("receipt-context", s=patch_rows(self.s, "zstd", lambda r: update_body(r, r.bytes + b"x")))
        original_graph = next(r for r in self.s[0].roles if r.role == "graph")
        changed = byte_change(original_graph.bytes, 0, b"[")
        p = tuple(replace(row, sha256=sha(changed)) if row.role == "graph" else row for row in self.a.evidence)
        self.hold(
            "graph-body",
            a=replace(self.a, evidence=p),
            s=patch_rows(self.s, "graph", lambda r: update_body(r, changed)),
        )

    def test_receipt_context_ten(self):
        for field, value in (
            ("commit", "d" * 40),
            ("tree", "e" * 40),
            ("transaction", "f" * 32),
            ("configuration", "HIP_REQUIRED"),
            ("state", "ACTIVE"),
            ("toolchain_sha256", "f" * 64),
            ("rights", "GRANTED"),
            ("package_ready", True),
            ("schema", "OLD_LEGACY"),
        ):
            p = deepcopy(self.payload)
            p[field] = value
            self.hold("receipt-schema" if field == "schema" else "receipt-context", s=manifest_change(self.s, p))
        p = deepcopy(self.payload)
        p["outputs"][1]["sha256"] = "0" * 64
        self.hold("receipt-context", s=manifest_change(self.s, p))

    def test_receipt_shape_six(self):
        for raw, reason in (
            (wire({"payload": self.payload, "sha256": "0" * 64}), "receipt-digest"),
            (envelope(self.payload) + b"\n", "receipt-canonical"),
            (b'{"payload":{},"payload":{},"sha256":"' + b"a" * 64 + b'"}', "receipt-duplicate"),
            (b'{"payload":{"n":1.5},"sha256":"' + b"a" * 64 + b'"}', "receipt-number"),
            (b'{"payload":{"n":"\\u0000"},"sha256":"' + b"a" * 64 + b'"}', "receipt-string"),
            (envelope(self.payload | {"extra": True}), "receipt-context"),
        ):
            self.hold(reason, s=patch_rows(self.s, "manifest", lambda r, raw=raw: update_body(r, raw)))


if __name__ == "__main__":
    unittest.main()
