"""Only original synthetic PE32+ input; no compiler, user binary or loader."""

from __future__ import annotations

import hashlib
import struct

from flitzzip_original_store_stage_b import (
    PE_ROLES,
    TARGETS,
    BodyPin,
    Image,
    Refusal,
    manifest_as_invoker,
    observe_pe,
    observe_private_payload,
)

BASE = 0x1000
RAW = 0x200
OPT = 0x98
SECTION = 0x188
MANIFEST = (
    b'<?xml version="1.0" encoding="UTF-8"?>'
    b'<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">'
    b'<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>'
    b'<requestedExecutionLevel level="asInvoker" uiAccess="false"/>'
    b"</requestedPrivileges></security></trustInfo></assembly>"
)


def off(rva: int) -> int:
    return RAW + rva - BASE


def put(data: bytearray, at: int, *values: int, fmt: str = "I") -> None:
    struct.pack_into("<" + fmt * len(values), data, at, *values)


def directory(data: bytearray, index: int, rva: int, size: int) -> None:
    put(data, OPT + 112 + index * 8, rva, size)


def cstr(data: bytearray, rva: int, value: bytes) -> None:
    at = off(rva)
    data[at : at + len(value) + 1] = value + b"\0"


def thunks(data: bytearray, lookup: int, iat: int, symbol: int, with_ordinal: bool) -> None:
    values = (symbol, 0x8000000000000007, 0) if with_ordinal else (symbol, 0)
    put(data, off(lookup), *values, fmt="Q")
    put(data, off(iat), *values, fmt="Q")
    put(data, off(symbol), 0, fmt="H")
    cstr(data, symbol + 2, b"authoredSymbol")


def fixture(
    *,
    dll: bool = False,
    local: bytes = b"libzstd.dll",
    kernel: bytes = b"KERNEL32.dll",
    delay: bool = True,
    manifest: bytes = MANIFEST,
) -> bytes:
    data = bytearray(RAW + 0x2000)
    data[:2] = b"MZ"
    put(data, 60, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    put(data, 0x84, 0x8664, 1, fmt="H")
    put(data, 0x94, 240, 2 | (0x2000 if dll else 0), fmt="H")
    put(data, OPT, 0x20B, fmt="H")
    put(data, OPT + 32, 0x1000, 0x200)
    put(data, OPT + 56, 0x3000, RAW)
    put(data, OPT + 108, 16)
    data[SECTION : SECTION + 8] = b".rdata\0\0"
    put(data, SECTION + 8, 0x2000, BASE, 0x2000, RAW)
    pairs = ((kernel, 0x1100, 0x1200, 0x1240, 0x1300),)
    if not dll or local != b"libzstd.dll":
        pairs += ((local, 0x1140, 0x1280, 0x12C0, 0x1340),)
    directory(data, 1, BASE, 20 * (len(pairs) + 1))
    for i, (name, name_rva, lookup, iat, symbol) in enumerate(pairs):
        put(data, off(BASE) + 20 * i, lookup, 0, 0, name_rva, iat)
        cstr(data, name_rva, name)
        thunks(data, lookup, iat, symbol, i == 0)
    if delay:
        directory(data, 13, 0x1400, 64)
        put(data, off(0x1400), 1, 0x1480, 0x14E0, 0x1540, 0x1500, 0, 0, 0)
        cstr(data, 0x1480, b"api-ms-win-core-synch-l1-2-0.dll")
        thunks(data, 0x1500, 0x1540, 0x1600, False)
    if not dll:
        resource = off(0x1800)
        directory(data, 2, 0x1800, 0x100)
        put(data, resource + 12, 0, 1, fmt="H")
        put(data, resource + 16, 24, 0x80000020)
        put(data, resource + 0x20 + 12, 0, 1, fmt="H")
        put(data, resource + 0x20 + 16, 1, 0x80000040)
        put(data, resource + 0x40 + 12, 0, 1, fmt="H")
        put(data, resource + 0x40 + 16, 1033, 0x60)
        put(data, resource + 0x60, 0x1900, len(manifest), 0, 0)
        data[off(0x1900) : off(0x1900) + len(manifest)] = manifest
    return bytes(data)


def mutate(body: bytes, at: int, values: tuple[int, ...], fmt: str = "I") -> bytes:
    a = bytearray(body)
    put(a, at, *values, fmt=fmt)
    return bytes(a)


def refuse(code: str, action) -> None:
    try:
        action()
    except Refusal as exc:
        assert str(exc) == code, (code, str(exc))
    else:
        raise AssertionError(("missing refusal", code))


def sealed(bodies: dict[str, bytes]) -> dict[str, BodyPin]:
    return {k: BodyPin(len(v), hashlib.sha256(v).hexdigest()) for k, v in bodies.items()}


def cohort(gui: bytes, cli: bytes, dll: bytes) -> dict[str, bytes]:
    result = {k: ("authored synthetic:" + k).encode() for k in TARGETS}
    result.update(dict(zip(PE_ROLES, (gui, cli, dll), strict=True)))
    result["licenses/LICENSES/AGPL-3.0-historical-root.txt"] = result["LICENSE"]
    return result


def main() -> None:
    baseline = fixture()
    no_delay = fixture(delay=False)
    dll = fixture(dll=True, delay=False)
    positive = 0
    for body, is_dll, ndirect, ndelay, manifest in (
        (baseline, False, 2, 1, True),
        (no_delay, False, 2, 0, True),
        (dll, True, 1, 0, False),
        (fixture(manifest=b"\xef\xbb\xbf" + MANIFEST), False, 2, 1, True),
    ):
        obs = observe_pe(body, is_dll)
        assert obs.extent == len(body) and obs.sha256 == hashlib.sha256(body).hexdigest()
        assert obs.dll is is_dll and len(obs.direct) == ndirect and len(obs.delayed) == ndelay
        assert obs.direct[0].name == "kernel32.dll" and obs.direct[0].symbols == 2 and obs.direct[0].ordinals == 1
        assert (obs.manifest_sha256 is not None) is manifest
        if ndelay:
            assert obs.delayed[0].name == "api-ms-win-core-synch-l1-2-0.dll"
        positive += 1

    negative = (
        ("PE_EXTENT", baseline[:127]),
        ("DOS", mutate(baseline, 0, (0,), "H")),
        ("PE_HEADER", mutate(baseline, 60, (63,))),
        ("PE_HEADER", mutate(baseline, 0x80, (0,))),
        ("AMD64", mutate(baseline, 0x84, (0x14C,), "H")),
        ("PE_HEADER", mutate(baseline, 0x94 + 2, (0x2002,), "H")),
        ("PE32_PLUS", mutate(baseline, OPT, (0x10B,), "H")),
        ("ALIGNMENT", mutate(baseline, OPT + 36, (513,))),
        ("DIRECTORY_COUNT", mutate(baseline, OPT + 108, (15,))),
        ("SECTION_RVA", mutate(baseline, SECTION + 12, (0x1100,))),
        ("SECTION_RAW", mutate(baseline, SECTION + 20, (0x201,))),
        ("IMPORT_DIRECTORY", mutate(baseline, OPT + 112 + 8, (0,))),
        ("IMPORT_DIRECTORY", mutate(baseline, OPT + 116 + 8, (1048577,))),
        ("IMPORT_TERMINATOR", mutate(baseline, OPT + 116 + 8, (40,))),
        ("IMPORT_TRAILING", mutate(baseline, OPT + 116 + 8, (64,))),
        ("BOUND_IMPORT", mutate(baseline, off(BASE) + 4, (1,))),
        ("MODULE_NAME", fixture(kernel=b"C:\\x.dll")),
        ("MODULE_NAME", fixture(kernel=b"a..dll")),
        ("MODULE_NAME", fixture(kernel=b"a.exe")),
        ("IMPORT_DUPLICATE", fixture(local=b"kernel32.DLL")),
        ("THUNK", mutate(baseline, off(BASE), (0x1201,))),
        ("ORDINAL", mutate(baseline, off(0x1200) + 8, (0x8000000000010007,), "Q")),
        ("HINT_NAME", mutate(baseline, off(0x1200), (0x70000000,), "Q")),
        ("IAT_TERMINATOR", mutate(baseline, off(0x1240) + 16, (1,), "Q")),
        ("DELAY_RVA", mutate(baseline, off(0x1400), (0,))),
        ("DELAY_HMOD", mutate(baseline, off(0x1400) + 8, (1,))),
        ("DELAY_BOUND", mutate(baseline, off(0x1400) + 28, (1,))),
        ("MANIFEST_MISSING", mutate(baseline, OPT + 112 + 16, (0, 0))),
        ("MANIFEST_TYPE", mutate(baseline, off(0x1800) + 16, (23,))),
        ("MANIFEST_ID", mutate(baseline, off(0x1820) + 16, (2,))),
        ("RESOURCE_CYCLE", mutate(baseline, off(0x1820) + 20, (0x80000020,))),
        ("MANIFEST_EXTENT", mutate(baseline, off(0x1860) + 4, (65537,))),
        ("MANIFEST_LEVEL", fixture(manifest=MANIFEST.replace(b"asInvoker", b"requireAdministrator"))),
        ("MANIFEST_LEVEL", fixture(manifest=MANIFEST.replace(b'uiAccess="false"', b'uiAccess="true"'))),
    )
    # Exact trailing nonzero control: descriptor null itself retained.
    negative = tuple(
        (code, body if i != 14 else mutate(body, off(BASE) + 60, (1,))) for i, (code, body) in enumerate(negative)
    )
    for code, body in negative:
        refuse(code, lambda body=body: observe_pe(body, False))

    multi = bytearray(baseline)
    put(multi, 0x86, 2, fmt="H")
    multi[SECTION + 40 : SECTION + 80] = multi[SECTION : SECTION + 40]
    refuse("SECTION_OVERLAP", lambda: Image(bytes(multi), False))
    # Adjacent sections separately contain every 8-byte lookup slot. The
    # complete lookup table is not wholly file-backed by one section.
    cross = bytearray(baseline)
    put(cross, 0x86, 2, fmt="H")
    put(cross, SECTION + 8, 0x1000, BASE, 0x1000, RAW)
    cross[SECTION + 40 : SECTION + 48] = b".rdata2\0"
    put(cross, SECTION + 48, 0x1000, 0x2000, 0x1000, RAW + 0x1000)
    put(cross, off(BASE), 0x1FF8)
    put(cross, off(0x1FF8), 0x1300, 0x8000000000000007, 0, fmt="Q")
    refuse("THUNK", lambda: observe_pe(bytes(cross), False))
    for code, raw in (
        ("MANIFEST_DTD", b'<!DOCTYPE assembly [<!ENTITY x "x">]>' + MANIFEST),
        ("MANIFEST_ENCODING", b"\xff" + MANIFEST),
        ("MANIFEST_XML", b"<assembly>"),
        ("MANIFEST_DTD", b"\xef\xbb\xbf\xef\xbb\xbf" + MANIFEST),
        ("MANIFEST_ROOT", b'<assembly manifestVersion="1.0"/>'),
        ("MANIFEST_LEVEL", MANIFEST.replace(b"requestedExecutionLevel", b"unknown")),
        ("MANIFEST_LEVEL", MANIFEST.replace(b'uiAccess="false"/>', b'uiAccess="false"/><requestedExecutionLevel/>')),
    ):
        refuse(code, lambda raw=raw: manifest_as_invoker(raw))

    bodies = cohort(baseline, no_delay, dll)
    pins = sealed(bodies)
    receipt = observe_private_payload(bodies, pins)
    assert len(receipt.rows) == 25 and len(receipt.pe) == 3 and len(receipt.local_imports) == 2
    assert len(receipt.external_imports) == 4 and receipt.total_bytes == sum(map(len, bodies.values()))
    assert receipt.external_imports[1] == (
        PE_ROLES[0],
        "delay",
        "api-ms-win-core-synch-l1-2-0.dll",
        "API_SET_UNRESOLVED",
    )
    assert receipt.loader == receipt.rights == "UNASSESSED" and not receipt.materialized and not receipt.package
    bad = dict(bodies)
    bad.pop("SECURITY.md")
    refuse("ROLE_ROSTER", lambda: observe_private_payload(bad, pins))
    for target in (
        "licenses/third_party/lz4/COMPONENT-NOTICES.txt",
        "licenses/third_party/zstd/COMPONENT-NOTICES-1.txt",
        "licenses/third_party/zstd/COMPONENT-NOTICES-2.txt",
    ):
        omitted = dict(bodies)
        omitted.pop(target)
        refuse("ROLE_ROSTER", lambda omitted=omitted: observe_private_payload(omitted, sealed(omitted)))
    bad = dict(bodies, **{"bin/extra.dll": b"x"})
    refuse("ROLE_ROSTER", lambda: observe_private_payload(bad, sealed(bad)))
    wrong_key = dict(bodies)
    wrong_key[1] = b"x"
    refuse("ROLE_ROSTER", lambda: observe_private_payload(wrong_key, pins))
    bad = dict(bodies, **{"SECURITY.md": b""})
    refuse("ROLE_EXTENT", lambda: observe_private_payload(bad, sealed(bad)))
    bad = dict(bodies, **{"SECURITY.md": b"changed"})
    refuse("ROLE_PIN", lambda: observe_private_payload(bad, pins))
    bad = dict(bodies, **{"licenses/LICENSES/AGPL-3.0-historical-root.txt": b"different"})
    refuse("LICENSE_REPEAT", lambda: observe_private_payload(bad, sealed(bad)))
    bad = cohort(fixture(local=b"libwim-15.dll"), no_delay, dll)
    refuse("FORBIDDEN_IMPORT", lambda: observe_private_payload(bad, sealed(bad)))
    bad = cohort(baseline, no_delay, fixture(dll=True, local=b"LIBZSTD.DLL", delay=False))
    refuse("LOCAL_CYCLE", lambda: observe_private_payload(bad, sealed(bad)))
    assert positive == 4 and len(negative) == 34
    print(
        "FLITZ_STORE_STAGE_B_PURE positive_pe=4 pe_refused=36 manifest_refused=7 "
        "payload_roles=25 pe_roles=3 local=2 external_unresolved=4 payload_refused=11 "
        "materialized=NO loader=UNASSESSED rights=UNASSESSED package=NO"
    )


if __name__ == "__main__":
    main()
