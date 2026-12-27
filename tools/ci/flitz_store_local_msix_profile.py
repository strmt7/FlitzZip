"""Narrow source-profile relation for local Windows desktop MSIX fixtures.

Original common Flitz profile, with exact bounded XML helpers descended from
FlitzFS tools/store_manifest_eligibility.py. No package, PE, runtime, signing,
installation, user session, network, rights, Store approval or tool execution.
This closed authored subset is not the complete Microsoft manifest schema.
"""

from __future__ import annotations

import hashlib
import io
import re
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from enum import StrEnum

BASE = "http://schemas.microsoft.com/appx/manifest/foundation/windows10"
UAP = "http://schemas.microsoft.com/appx/manifest/uap/windows10"
UAP10 = UAP + "/10"
DESKTOP3 = "http://schemas.microsoft.com/appx/manifest/desktop/windows10/3"
COM = "http://schemas.microsoft.com/appx/manifest/com/windows10"
RESCAP = BASE + "/restrictedcapabilities"
ASM1 = "urn:schemas-microsoft-com:asm.v1"
ASM3 = "urn:schemas-microsoft-com:asm.v3"
SHA = re.compile(r"[0-9a-f]{64}")
VERSION = re.compile(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){3}")
NAME = re.compile(r"[A-Za-z0-9.-]{3,50}")
EXE = re.compile(r"bin\\[A-Za-z0-9][A-Za-z0-9_.-]{0,100}\.exe")
DEVICE_STEM = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])")


class StoreHold(ValueError):
    """Fixed typed predicate; never raw path or manifest content."""


def need(ok, reason):
    if not ok:
        raise StoreHold(reason)


def tag(ns, local):
    return "{" + ns + "}" + local


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def xml(raw):
    need(type(raw) is bytes and 0 < len(raw) <= 65536, "bounded manifest extent")
    try:
        text = raw.decode("utf-8-sig", "strict")
        need("\x00" not in text and "<!" not in text, "no DTD/entity declaration/comment markup")
        if text.startswith("<?xml "):
            end = text.find("?>")
            need(
                0 < end <= 160
                and re.fullmatch(
                    r"<\?xml version=['\"]1\.0['\"](?: encoding=['\"][Uu][Tt][Ff]-8['\"])?"
                    r"(?: standalone=['\"](?:yes|no)['\"])?\?>",
                    text[: end + 2],
                )
                is not None,
                "exact UTF-8 declaration",
            )
            text = text[end + 2 :]
        need("<?" not in text, "no processing instruction")
        events = ET.iterparse(io.BytesIO(raw), events=("start", "end", "start-ns"))
        namespaces = []
        depth = count = 0
        for event, item in events:
            if event == "start-ns":
                namespaces.append(item)
                need(len(namespaces) <= 32, "bounded namespace declarations")
            elif event == "start":
                depth += 1
                count += 1
                need(depth <= 16 and count <= 128 and len(item.attrib) <= 16, "bounded manifest geometry")
            else:
                depth -= 1
        need(depth == 0 and count > 0, "complete manifest geometry")
        return events.root, namespaces
    except (UnicodeError, ET.ParseError, RecursionError) as error:
        raise StoreHold("invalid manifest XML") from error


def children(node, expected):
    need([item.tag for item in node] == expected, "closed manifest child roles")
    need(node.text is None or not node.text.strip(), "unexpected manifest mixed text")
    need(all(item.tail is None or not item.tail.strip() for item in node), "unexpected manifest mixed tail")
    return list(node)


def attrs(node, expected):
    need(node.attrib == expected, "exact manifest attributes")


def leaf(node, expected):
    attrs(node, expected)
    children(node, [])


def version(value):
    need(
        type(value) is str and VERSION.fullmatch(value) and all(int(part) <= 65535 for part in value.split(".")),
        "version geometry",
    )
    return tuple(int(part) for part in value.split("."))


def text_leaf(node):
    attrs(node, {})
    need(
        not len(node) and type(node.text) is str and 0 < len(node.text) <= 256 and node.text == node.text.strip(),
        "bounded property text",
    )


def executable_role(value):
    if type(value) is not str or EXE.fullmatch(value) is None:
        return False
    # Win32 reserves these case-insensitive names even before multiple extensions.
    stem = value.rsplit("\\", 1)[-1].split(".", 1)[0].upper()
    return DEVICE_STEM.fullmatch(stem) is None


MAX_MANIFEST = 24 * 1024
MAX_PE_XML = 8192
MAX_ENTRY = 64 * 1024 * 1024
MAX_TOTAL = 96 * 1024 * 1024
UNSIGNED_MARKER = "OID.2.25.311729368913984317654407730594956997722=1"
RETAIL_PUBLISHER = "CN=Flitz Synthetic Retail Profile"
PRIVATE_PUBLISHER = "CN=Flitz Synthetic Private Profile, " + UNSIGNED_MARKER
# Fixed fictional GUID, not copied from any provider and not a registration.
FIXTURE_HANDLER = "4b9e11e4-7ac0-4bdb-ae3a-98e4c2baf511"
APP_MIN = "10.0.22000.0"
APP_MAX = "10.0.26100.0"
FIXTURE_VERSION = "1.0.0.0"


class Product(StrEnum):
    ZIP = "FlitzZip"
    FS = "FlitzFS"
    RAM = "FlitzRAM"


class Architecture(StrEnum):
    X64 = "x64"
    ARM64 = "arm64"


class Intent(StrEnum):
    RETAIL_SHAPED_SOURCE = "RETAIL_SHAPED_SOURCE"
    PRIVATE_UNSIGNED_SHAPED_SOURCE = "PRIVATE_UNSIGNED_SHAPED_SOURCE"


class LocalProfile(StrEnum):
    ORDINARY_DESKTOP = "ORDINARY_DESKTOP"
    CFAPI_LOCAL_PROJECTION = "CFAPI_LOCAL_PROJECTION"
    CFAPI_LOCAL_SHELL_FIXTURE = "CFAPI_LOCAL_SHELL_FIXTURE"


@dataclass(frozen=True)
class Context:
    product: Product
    architecture: Architecture
    intent: Intent
    local_profile: LocalProfile


@dataclass(frozen=True)
class Pin:
    bytes: int
    sha256: str


@dataclass(frozen=True)
class PayloadRole:
    role: str
    path: str
    pin: Pin


@dataclass(frozen=True)
class SourceReceipt:
    state: str
    context: Context
    package_manifest_sha256: str
    executable_manifest_sha256: str
    payload_role_count: int
    payload_declared_bytes: int
    payload_roster_sha256: str
    handler_count: int
    declared_capabilities: tuple[str, ...]
    declared_package_dependency_count: int
    declared_internet_capability: bool
    declared_elevation_capability: bool
    declared_service_or_driver_registration: bool
    no_mandatory_internet_capability_in_profile: bool
    full_trust_review_required: bool
    fee_path: str
    actual_no_fee_authority: bool
    actual_payload_native_join: str
    package_identity_real: bool
    external_dependency_rights: str
    network_behavior: str
    backend_runtime: str
    independent_volume: bool
    shell_handler_runtime: str
    makeappx_plan: str
    wack_plan: str
    deployment_plan: str
    package_built: bool
    wack_run: bool
    install_authorized: bool
    trust_change_authorized: bool
    submission_authorized: bool
    certification: str
    successor_authorized: bool


def context_shape(context: Context) -> None:
    need(
        type(context) is Context
        and type(context.product) is Product
        and type(context.architecture) is Architecture
        and type(context.intent) is Intent
        and type(context.local_profile) is LocalProfile,
        "context shape",
    )
    need(
        (
            context.product is Product.FS
            and context.local_profile in (LocalProfile.CFAPI_LOCAL_PROJECTION, LocalProfile.CFAPI_LOCAL_SHELL_FIXTURE)
        )
        or (context.product in (Product.ZIP, Product.RAM) and context.local_profile is LocalProfile.ORDINARY_DESKTOP),
        "product local scope",
    )


def pin_shape(pin: Pin, limit: int) -> None:
    need(
        type(pin) is Pin
        and type(pin.bytes) is int
        and 0 < pin.bytes <= limit
        and type(pin.sha256) is str
        and SHA.fullmatch(pin.sha256) is not None
        and pin.sha256 != "0" * 64,
        "pin shape",
    )


def pinned_xml(raw: bytes, pin: Pin, limit: int):
    pin_shape(pin, limit)
    need(type(raw) is bytes and len(raw) == pin.bytes and sha(raw) == pin.sha256, "raw pin")
    # Narrow authored ASCII/UTF-8 subset. No BOM, CR, entities (even predefined),
    # DTD/comment/CDATA or additional instructions; no host file or URL lookup.
    need(raw.isascii() and all(32 <= x <= 126 or x in (9, 10) for x in raw), "raw XML alphabet")
    need(b"&" not in raw and raw.endswith(b">\n"), "raw XML boundary")
    try:
        return xml(raw)
    except StoreHold as error:
        raise StoreHold(str(error)) from None


def fixture_values(context: Context):
    context_shape(context)
    product = context.product.value
    private = context.intent is Intent.PRIVATE_UNSIGNED_SHAPED_SOURCE
    shell = context.local_profile is LocalProfile.CFAPI_LOCAL_SHELL_FIXTURE
    mark = "PrivateFixture" if private else "RetailFixture"
    return {
        "name": product + "." + mark,
        "publisher": PRIVATE_PUBLISHER if private else RETAIL_PUBLISHER,
        "display": product + " " + mark,
        "publisher_display": "Synthetic Fixture",
        "description": "Original local-only desktop profile fixture",
        "app_id": product + "Fixture",
        "exe": "bin\\" + product + "Fixture.exe",
        "logo": r"resources\brand\msix\StoreLogo.png",
        "square150": r"resources\brand\msix\Square150x150Logo.png",
        "square44": r"resources\brand\msix\Square44x44Logo.png",
        "shell": shell,
    }


def payload_relation(context: Context, roster: tuple[PayloadRole, ...]) -> tuple[int, str]:
    f = fixture_values(context)
    expected = (
        ("APPLICATION_EXE", f["exe"]),
        ("STORE_LOGO", f["logo"]),
        ("SQUARE_150_LOGO", f["square150"]),
        ("SQUARE_44_LOGO", f["square44"]),
    )
    need(type(roster) is tuple and len(roster) == len(expected), "payload roster")
    total = 0
    material = bytearray(b"flitz-local-msix-payload-roles/1\n")
    for row, (role, path) in zip(roster, expected, strict=True):
        need(type(row) is PayloadRole and type(row.role) is str and type(row.path) is str, "payload row shape")
        need((row.role, row.path) == (role, path), "payload row role")
        pin_shape(row.pin, MAX_ENTRY)
        total += row.pin.bytes
        need(total <= MAX_TOTAL, "payload total")
        # No raw bodies or unknown path. Framed fields are closed ASCII values.
        material.extend(f"{role}|{path}|{row.pin.bytes}|{row.pin.sha256}\n".encode("ascii"))
    return total, sha(bytes(material))


def expected_namespaces(shell: bool):
    result = {"": BASE, "uap": UAP, "uap10": UAP10, "rescap": RESCAP}
    if shell:
        result.update({"desktop3": DESKTOP3, "com": COM})
    return result


def same_namespaces(declarations, expected):
    need(len(declarations) == len(expected) and dict(declarations) == expected, "closed namespaces")


def _empty_attrs(node):
    attrs(node, {})


def _closed_text(node, expected):
    text_leaf(node)
    need(node.text == expected, "exact fixture text")


def _shell_roles(ext, f):
    _empty_attrs(ext)
    cloud, com = children(ext, [tag(DESKTOP3, "Extension"), tag(COM, "Extension")])
    attrs(cloud, {"Category": "windows.cloudFiles"})
    (cloud_files,) = children(cloud, [tag(DESKTOP3, "CloudFiles")])
    _empty_attrs(cloud_files)
    (handler,) = children(cloud_files, [tag(DESKTOP3, "CustomStateHandler")])
    leaf(handler, {"Clsid": FIXTURE_HANDLER})
    attrs(com, {"Category": "windows.comServer"})
    (server,) = children(com, [tag(COM, "ComServer")])
    _empty_attrs(server)
    (executable,) = children(server, [tag(COM, "ExeServer")])
    # Exact same package executable, no arguments/launch-permission/surrogate,
    # no external path or additional class registration.
    attrs(executable, {"Executable": f["exe"], "DisplayName": f["display"]})
    (registered_class,) = children(executable, [tag(COM, "Class")])
    leaf(registered_class, {"Id": FIXTURE_HANDLER})
    return 1


def package_relation(raw: bytes, pin: Pin, context: Context) -> int:
    f = fixture_values(context)
    root, declarations = pinned_xml(raw, pin, MAX_MANIFEST)
    expected = expected_namespaces(f["shell"])
    same_namespaces(declarations, expected)
    need(root.tag == tag(BASE, "Package"), "package root")
    # All optional namespaces in this authored Windows 11 subset are explicit.
    # The required CFAPI/COM extension namespaces are not declared ignorable.
    attrs(root, {"IgnorableNamespaces": "uap uap10 rescap"})
    identity, properties, resources, dependencies, capabilities, applications = children(
        root,
        [
            tag(BASE, name)
            for name in ("Identity", "Properties", "Resources", "Dependencies", "Capabilities", "Applications")
        ],
    )
    need(
        executable_role(f["exe"]) and NAME.fullmatch(f["name"]) and NAME.fullmatch(f["app_id"]),
        "fixture identity geometry",
    )
    need(version(APP_MIN) <= version(APP_MAX) and version(FIXTURE_VERSION)[0] == 1, "fixture version geometry")
    leaf(
        identity,
        {
            "Name": f["name"],
            "Publisher": f["publisher"],
            "Version": FIXTURE_VERSION,
            "ProcessorArchitecture": context.architecture.value,
        },
    )
    _empty_attrs(properties)
    props = children(
        properties, [tag(BASE, name) for name in ("DisplayName", "PublisherDisplayName", "Description", "Logo")]
    )
    for node, value in zip(props, (f["display"], f["publisher_display"], f["description"], f["logo"]), strict=True):
        _closed_text(node, value)
    _empty_attrs(resources)
    (resource,) = children(resources, [tag(BASE, "Resource")])
    leaf(resource, {"Language": "en-us"})
    _empty_attrs(dependencies)
    (device,) = children(dependencies, [tag(BASE, "TargetDeviceFamily")])
    leaf(device, {"Name": "Windows.Desktop", "MinVersion": APP_MIN, "MaxVersionTested": APP_MAX})
    # This is the exact local profile: no download/elevation/service/driver
    # declaration, no package dependencies or network capability. MediumIL
    # itself is NOT a network sandbox; actual runtime egress is unassessed.
    _empty_attrs(capabilities)
    (capability,) = children(capabilities, [tag(RESCAP, "Capability")])
    leaf(capability, {"Name": "runFullTrust"})
    _empty_attrs(applications)
    (app,) = children(applications, [tag(BASE, "Application")])
    attrs(
        app,
        {
            "Id": f["app_id"],
            "Executable": f["exe"],
            tag(UAP10, "RuntimeBehavior"): "packagedClassicApp",
            tag(UAP10, "TrustLevel"): "mediumIL",
        },
    )
    tags = [tag(UAP, "VisualElements")]
    if f["shell"]:
        tags.append(tag(BASE, "Extensions"))
    rows = children(app, tags)
    leaf(
        rows[0],
        {
            "DisplayName": f["display"],
            "Description": f["description"],
            "BackgroundColor": "transparent",
            "Square150x150Logo": f["square150"],
            "Square44x44Logo": f["square44"],
        },
    )
    return _shell_roles(rows[1], f) if f["shell"] else 0


def executable_relation(raw: bytes, pin: Pin, context: Context) -> None:
    f = fixture_values(context)
    root, declarations = pinned_xml(raw, pin, MAX_PE_XML)
    # Exactly two lexical namespace declarations, no unknown assembly branch.
    need(declarations == [("", ASM1), ("", ASM3)], "closed executable namespaces")
    need(root.tag == tag(ASM1, "assembly"), "executable root")
    attrs(root, {"manifestVersion": "1.0"})
    identity, trust = children(root, [tag(ASM1, "assemblyIdentity"), tag(ASM3, "trustInfo")])
    leaf(
        identity,
        {
            "type": "win32",
            "name": f["name"],
            "version": FIXTURE_VERSION,
            "processorArchitecture": "amd64" if context.architecture is Architecture.X64 else "arm64",
        },
    )
    _empty_attrs(trust)
    (security,) = children(trust, [tag(ASM3, "security")])
    _empty_attrs(security)
    (privileges,) = children(security, [tag(ASM3, "requestedPrivileges")])
    _empty_attrs(privileges)
    (level,) = children(privileges, [tag(ASM3, "requestedExecutionLevel")])
    leaf(level, {"level": "asInvoker", "uiAccess": "false"})


def observe(
    context: Context,
    package: bytes,
    package_pin: Pin,
    executable_manifest: bytes,
    executable_pin: Pin,
    roster: tuple[PayloadRole, ...],
) -> SourceReceipt:
    context_shape(context)
    total, roster_sha = payload_relation(context, roster)
    handler_count = package_relation(package, package_pin, context)
    executable_relation(executable_manifest, executable_pin, context)
    return SourceReceipt(
        state="SOURCE_PROFILE_RELATION",
        context=context,
        package_manifest_sha256=package_pin.sha256,
        executable_manifest_sha256=executable_pin.sha256,
        payload_role_count=len(roster),
        payload_declared_bytes=total,
        payload_roster_sha256=roster_sha,
        handler_count=handler_count,
        declared_capabilities=("runFullTrust",),
        declared_package_dependency_count=0,
        declared_internet_capability=False,
        declared_elevation_capability=False,
        declared_service_or_driver_registration=False,
        no_mandatory_internet_capability_in_profile=True,
        full_trust_review_required=True,
        fee_path="STORE_MSIX_RE_SIGN_AFTER_CERTIFICATION_SEPARATE_OWNER_ACCOUNT_TITLE",
        actual_no_fee_authority=False,
        actual_payload_native_join="EXTERNAL_PRECONDITION",
        package_identity_real=False,
        external_dependency_rights="UNASSESSED",
        network_behavior="UNASSESSED",
        backend_runtime="UNASSESSED",
        independent_volume=False,
        shell_handler_runtime="UNASSESSED",
        makeappx_plan="DEFAULT_SEMANTIC_VALIDATION_THEN_INDEPENDENT_READBACK",
        wack_plan="UNINSTALLED_APPXPACKAGEPATH_SEPARATE_ACTIVE_USER_ADMIN_AUTHORITY",
        deployment_plan="EXPLICIT_SEPARATE_AUTHORITY_NO_TRUST_BYPASS",
        package_built=False,
        wack_run=False,
        install_authorized=False,
        trust_change_authorized=False,
        submission_authorized=False,
        certification="UNASSESSED",
        successor_authorized=False,
    )
