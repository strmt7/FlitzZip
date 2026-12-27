"""Original shared Store source-preflight relation, not Store certification.

Externally held native metadata/source bodies are joined to exact common
policy, source and route identities. No path, subprocess, network, scanner,
package, sign, install, upload or submission operation. A matching relation
never authenticates its producer or grants an actual execution/skip.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from hashlib import sha1, sha256

import flitz_security_route as route
import flitz_store_audit_policy as audit

SCHEMA = "flitz-store-preflight-source/1"
NATIVE_SCHEMA = "flitz-store-preflight-native-metadata/1"
METHOD_SCHEMA = "flitz-store-preflight-metadata-method/1"
POLICY_SHA256 = "d0c5c203358a78bf5bfe4c8d2cf560c51752991c76e11ca68c907785f66c2098"
MATRIX_PATH = "tools/ci/flitz_store_audit_matrix.json"
MAX_RELATION = 65536
MAX_SHARED = 1048576
MAX_ROLE = 65536
KINDS = {
    "PUSH_NATIVE_METADATA": ("push", "refs/heads/main"),
    "SCHEDULE_NATIVE_METADATA": ("schedule", "refs/heads/main"),
    "MANUAL_NATIVE_METADATA": ("workflow_dispatch", "refs/heads/main"),
    "PR_UNTRUSTED": ("pull_request", None),
}
# Prior and newly qualified shared selected source only. This file, its test and the new native
# metadata adapter/workflow are separately held and pinned by the outer;
# a self-embedded digest cannot confer their identity.
SHARED_ROLES = (
    (
        "tools/ci/flitz_configured_route_adapter.py",
        24551,
        "c0f32ca6d9c53bc262096c4b8847cac099e66960e2daf841ede6e9d78f800f9d",
        "9dd158cb80c7e0cd7d9995194f1cb7c922e1b82e",
        "43981486085ab8b54b7f23de820ac694ec40e327047b2d6c4a25390dd5e6eab0",
    ),
    (
        "tools/ci/flitz_private_store_evidence.py",
        10756,
        "cf5eb0b04f408206b2518a8c696b426512ea0a4e6450906593b731684f597a08",
        "b89f91b0b0d1316f4ab033462567f65993de4a8c",
        "a5bda61f00186b0f0870126d5bae7762968a8a7827f228f899d5295e1fad73d4",
    ),
    (
        "tools/ci/flitz_security_current_receipt.py",
        17786,
        "3dab32037e420c403db1b599a1de0c6876459fea88b28b32f1b6dd8ab9136424",
        "ba609cc2c570597e19afc38481864b48eba62476",
        "9e41edbf15bf4e3a0090b6ac2380556aec613e9cdca7e32b09de4f23a26afbbf",
    ),
    (
        "tools/ci/flitz_security_event_route.py",
        24514,
        "0324cedbe4b081070d74c05550a5355086d45aeae54a3847bedef9cca66249a3",
        "09a14c8da30ba0a0e3baf0af3ff4887adac854e0",
        "1ebfb5e4ecbb4a3450a8fe733b528397346a87cf7696d257189ffa2ec603d445",
    ),
    (
        "tools/ci/flitz_security_route.py",
        20753,
        "ce73c9cf5decc002100120b613c58de775a9496a694bade541348b4df928d551",
        "831cd27452f15f906626b6b01c2728dc0746bbf8",
        "7e41451f5d8b780b9bbf3af308c3c92a8f332fffefc2a9ea9f087fbbc65f65ab",
    ),
    (
        "tools/ci/flitz_store_audit_contract.py",
        4852,
        "a72638ca545c235e9387788309f572e336b3cd001b7d7960f7432687ddc81ada",
        "63a9ff7fcb775038d7f49bfc3488b8c8071be6b2",
        "773a2edafcb7ecc20777d4cee7c1e7fb0cd51da9061d0c345a47fbf00151a43c",
    ),
    (
        "tools/ci/flitz_store_audit_matrix.json",
        24141,
        "d0c5c203358a78bf5bfe4c8d2cf560c51752991c76e11ca68c907785f66c2098",
        "025549abc65297e6633f8253781de0d26ce446fd",
        "d6724b21786862cbd4556d42558802280a5b91427af27da5b5a213a4ad86fa36",
    ),
    (
        "tools/ci/flitz_store_audit_policy.py",
        25325,
        "de5797fa8bcbce8646cb7a4b93ef03d4cdc21273e46090bfe9836ff76d11de2e",
        "37f4211dae3f6e7cec3e154388de7f469a298e69",
        "ce3c1a20400ea6e193a216826a7dc73c758cbec313d7b23fe04133e85b9d2cf0",
    ),
    (
        "tools/ci/flitz_store_audit_security.py",
        26043,
        "0059f2169de58a448700b6219b8e375eaf77659e74689d436fb9e45a766c139b",
        "4e8bc47164a9a6df78b7fd11c7d5d04769db2264",
        "97db6ba06c249a17d6614576d7721c00977f89f06187ac04327ae8150442e019",
    ),
    (
        "tools/ci/flitz_store_ui_selector.py",
        16558,
        "fa8e2527f1ef5df39e55152c0a6e5dc120d490986b4627bb9df00a31c3bbb19e",
        "b76991c734a45495759617ae57e922dfaed5d666",
        "267388a60de9f5ea7958ad8153695ed78e0ca5e44e4b47559395366aea1f0ec2",
    ),
    (
        "tools/ci/test_flitz_configured_route_adapter.py",
        25096,
        "853aaa3802e213c215e46a7b92c7b132140b1cd252e3ce691fa625a25abb46c7",
        "03489f65336751ba0de16d93361b97ababb3959a",
        "d7aa4ca7868abfb5e03913a6e2c78fd80e950a0a837569496bf9f7d4a4af360e",
    ),
    (
        "tools/ci/test_flitz_private_store_evidence.py",
        11606,
        "622c23e28d7a273308ea89c3030555fc9277d7526d665ff2f7f37bbc7a071ac3",
        "5623813325a4d68e0e017200bd6cd68734cc86b4",
        "48533a70623bfb49b8fd15d4d978469afd5842b77c3eaad92a1920110b015ef2",
    ),
    (
        "tools/ci/test_flitz_security_current_receipt.py",
        19777,
        "f2bbb26bc68c962bad7a8041eee7adb0530f0f689d3fc2e79380bc952a164eb8",
        "073d3455f5e29965b22fc604b5831623eef49e03",
        "e96c1f31fc77b8b7c2929f380eff54e3cbec747b37df7364c4f1f87628400176",
    ),
    (
        "tools/ci/test_flitz_security_event_route.py",
        24519,
        "b67e349b6c8fe84f2e0ec1f93ed64a702a64fc1d503998f1c1ea47d60ae434a7",
        "06946de009e3fa159c1271090d7e1a310e941f17",
        "2a526ccdce8b9cf2c2697cb50318f608809161afb012586468b4dc64ace29bb2",
    ),
    (
        "tools/ci/test_flitz_security_route.py",
        21656,
        "418163b03bfd7c2b1420b1c0243344b5389481152e19f405df1d868dff18c597",
        "79a4b8014703c1fffb685e748c1bcc4a57bfbfd6",
        "5fdee50c27fd27408fa7ac9e7c5581a2267666239269f84a5eabae2ccde0da9d",
    ),
    (
        "tools/ci/test_flitz_store_audit_policy.py",
        30131,
        "a812c07456e03cfa32d12035ec6c6d8edeb65251190063d584e70d4b4508fc65",
        "d7e7bf7c61811045b3bdfccfd432cbc30e8a8ce0",
        "f5512bf155f1946cb4fb4e0d6bc623cd19a55dbaa315a57159b49294aa14cc0d",
    ),
    (
        "tools/ci/test_flitz_store_audit_security.py",
        30658,
        "196f2bcb61007fb63f9a04c54adfc8e1dde917d68d267e63d8941c92f213d9b7",
        "8ede2af85f4684ecff7c334ed63edb793ea0845d",
        "3ee5e6acb208aa7c3898e43b8dc7c7e894b1c2bd621b31825940e87a143dadf5",
    ),
    (
        "tools/ci/test_flitz_store_ui_selector.py",
        21228,
        "a315f6cb76dc3304a63fd1e67682aba52b5cf0eef0c554972c8a7fec93064f94",
        "d53bf7ea022e2698e300b2e84884a8469960f3ac",
        "8195905a772b0264f1217a94d29bc08f88488fef89157078e34c460762a4b1ac",
    ),
)
RELATION_FIELDS = (
    "schema",
    "state",
    "repository",
    "objectFormat",
    "head",
    "tree",
    "event",
    "ref",
    "run",
    "attempt",
    "eventBefore",
    "comparisonBefore",
    "comparison",
    "eventSHA256",
    "currentCommitSHA256",
    "currentListingSHA256",
    "currentSizesSHA256",
    "priorCommitSHA256",
    "priorListingSHA256",
    "priorSizesSHA256",
    "sourceBytes",
    "sourceSHA256",
    "routeIntent",
    "physicalAuthority",
    "sourceAuthority",
    "actualCoverage",
    "scannerExecution",
    "packageExecution",
    "invocationAuthorized",
    "uploadAuthorized",
    "newSkipAuthorized",
    "existingMethodRetained",
)


class Refusal(ValueError):
    """Fixed preflight diagnostic only."""


@dataclass(frozen=True)
class SourcePin:
    kind: str
    repository: str
    object_format: str
    head: str
    tree: str
    event: str
    ref: str
    run: str
    attempt: int
    event_sha256: str
    event_before: str | None
    comparison_before: str | None
    source_bytes: int
    source_sha256: str | None
    native_relation_bytes: int
    native_relation_sha256: str | None


@dataclass(frozen=True)
class SharedRole:
    path: str
    body: bytes


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def uint(value: object, low: int, high: int) -> bool:
    return type(value) is int and low <= value <= high


def strong(value: object) -> bool:
    return route.strong(value) and value != "0" * 64


def check_pin(pin: SourcePin) -> int:
    need(type(pin) is SourcePin, "PIN_TYPE")
    need(
        type(pin.kind) is str
        and pin.kind in KINDS
        and type(pin.repository) is str
        and pin.repository in route.PROFILES,
        "PIN_REPOSITORY_KIND",
    )
    fmt, width = route.PROFILES[pin.repository]
    event, ref = KINDS[pin.kind]
    need(
        type(pin.object_format) is str
        and pin.object_format == fmt
        and route.oid(pin.head, width)
        and route.oid(pin.tree, width)
        and type(pin.event) is str
        and pin.event == event
        and type(pin.ref) is str
        and type(pin.run) is str
        and re.fullmatch(r"[1-9][0-9]{0,31}", pin.run, re.ASCII) is not None
        and uint(pin.attempt, 1, 1)
        and strong(pin.event_sha256),
        "PIN_CONTEXT",
    )
    if pin.kind == "PR_UNTRUSTED":
        need(
            re.fullmatch(r"refs/pull/[1-9][0-9]{0,15}/merge", pin.ref, re.ASCII) is not None
            and pin.event_before is None
            and pin.comparison_before is None
            and uint(pin.source_bytes, 0, 0)
            and pin.source_sha256 is None
            and uint(pin.native_relation_bytes, 0, 0)
            and pin.native_relation_sha256 is None,
            "PR_PIN",
        )
        return width
    need(
        pin.ref == ref
        and uint(pin.source_bytes, 1, route.MAX_BODY)
        and strong(pin.source_sha256)
        and uint(pin.native_relation_bytes, 1, MAX_RELATION)
        and strong(pin.native_relation_sha256),
        "PIN_EXTENT",
    )
    if event == "push":
        need(
            type(pin.event_before) is str
            and len(pin.event_before) == width
            and (pin.event_before == "0" * width or route.oid(pin.event_before, width))
            and pin.event_before != pin.head
            and (
                pin.comparison_before is None
                or (
                    route.oid(pin.comparison_before, width)
                    and pin.comparison_before == pin.event_before
                    and pin.comparison_before != pin.head
                )
            ),
            "PIN_BEFORE",
        )
    else:
        need(pin.event_before is None and pin.comparison_before is None, "PIN_NO_BEFORE")
    return width


def exact_document(raw: bytes, extent: int, digest: str, cap: int, reason: str) -> dict:
    need(
        type(raw) is bytes
        and uint(extent, 1, cap)
        and len(raw) == extent
        and strong(digest)
        and sha256(raw).hexdigest() == digest,
        reason,
    )
    obj = route.decode(raw)
    need(type(obj) is dict and route.canonical(obj) == raw, reason)
    return obj


def method_profile(repository: str, method: str) -> str:
    return route.digest(
        route.canonical(
            {
                "schema": METHOD_SCHEMA,
                "repository": repository,
                "method": method,
                "policySHA256": POLICY_SHA256,
                "authority": "EXTERNAL_PRECONDITION_METADATA_ONLY",
            }
        )
    )


def check_source(doc: dict, pin: SourcePin, width: int) -> tuple[dict, dict]:
    # The previously qualified classifier validates the entire closed input,
    # conservative native paths/census, comparison and exact A/M/D relations.
    # This additional relation never substitutes prior configured evidence.
    intent = route.plan(doc)
    need(
        doc["schema"] == route.SCHEMA
        and doc["repository"] == pin.repository
        and doc["objectFormat"] == pin.object_format
        and doc["event"] == pin.event
        and doc["ref"] == pin.ref
        and doc["policySHA256"] == POLICY_SHA256
        and doc["configuration"] is None
        and doc["current"]["head"] == pin.head
        and doc["current"]["tree"] == pin.tree,
        "SOURCE_CONTEXT",
    )
    comparison = doc["comparison"]
    if pin.event == "push":
        if pin.event_before == "0" * width:
            need(comparison == "INITIAL" and doc["before"] is None and pin.comparison_before is None, "SOURCE_INITIAL")
        elif pin.comparison_before is not None:
            need(
                comparison == "COMPLETE_ANCESTOR" and doc["before"]["head"] == pin.comparison_before,
                "SOURCE_COMPLETE_BEFORE",
            )
            need(all(x["status"] in ("A", "M", "D") for x in doc["diff"]), "SOURCE_METADATA_DIFF")
        else:
            need(comparison == "UNAVAILABLE" and doc["before"] is None, "SOURCE_UNAVAILABLE_BEFORE")
    else:
        expected = "PERIODIC" if pin.event == "schedule" else "MANUAL"
        need(comparison == expected and doc["before"] is None, "SOURCE_FULL_EVENT")
    need(
        all(
            row["state"] == "HOLD_UNQUALIFIED" and row["profileSHA256"] == method_profile(pin.repository, name)
            for name, row in doc["methods"].items()
        ),
        "SOURCE_METHOD_AUTHORITY",
    )
    need(
        intent["state"] == "SHADOW_ROUTE_INTENT"
        and intent["actualCoverage"] == "UNASSESSED"
        and intent["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and intent["broadConfiguredRequired"] is True
        and intent["configuredOccurrences"] == 0
        and intent["selectedOccurrences"] == []
        and intent["unconfiguredTU"] is None
        and intent["configuredEdges"] is None
        and intent["unconfiguredDisposition"] == "UNASSESSED_NO_GRAPH"
        and intent["unknownNeverSkip"] is True
        and intent["configuredScopeOnly"] is True
        and intent["invocationAuthorized"] is False
        and intent["uploadAuthorized"] is False
        and intent["newSkipAuthorized"] is False
        and intent["existingMethodRetained"] is True,
        "SOURCE_SHADOW_AUTHORITY",
    )
    return intent, route.census(doc["current"], width)


def check_relation(value: dict, pin: SourcePin, doc: dict, intent: dict) -> None:
    need(set(value) == set(RELATION_FIELDS), "RELATION_SHAPE")
    need(
        value["schema"] == NATIVE_SCHEMA
        and value["state"] == "NATIVE_METADATA_RELATION"
        and value["repository"] == pin.repository
        and value["objectFormat"] == pin.object_format
        and value["head"] == pin.head
        and value["tree"] == pin.tree
        and value["event"] == pin.event
        and value["ref"] == pin.ref
        and value["run"] == pin.run
        and uint(value["attempt"], 1, 1)
        and value["eventSHA256"] == pin.event_sha256
        and value["eventBefore"] == pin.event_before
        and value["comparisonBefore"] == pin.comparison_before
        and value["comparison"] == doc["comparison"]
        and uint(value["sourceBytes"], pin.source_bytes, pin.source_bytes)
        and value["sourceSHA256"] == pin.source_sha256
        and all(strong(value[k]) for k in ("currentCommitSHA256", "currentListingSHA256", "currentSizesSHA256")),
        "RELATION_CONTEXT",
    )
    prior = tuple(value[k] for k in ("priorCommitSHA256", "priorListingSHA256", "priorSizesSHA256"))
    need(
        all(strong(x) for x in prior) if pin.comparison_before is not None else all(x is None for x in prior),
        "RELATION_PRIOR",
    )
    # Canonical bytes, not Python dictionary equality (which aliases bool/int).
    need(
        type(value["routeIntent"]) is dict and route.canonical(value["routeIntent"]) == route.canonical(intent),
        "RELATION_INTENT",
    )
    need(
        value["physicalAuthority"] == "EXTERNAL_PRECONDITION"
        and value["sourceAuthority"] == "EXTERNAL_PRECONDITION"
        and value["actualCoverage"] == "UNASSESSED"
        and all(
            value[k] is False
            for k in (
                "scannerExecution",
                "packageExecution",
                "invocationAuthorized",
                "uploadAuthorized",
                "newSkipAuthorized",
            )
        )
        and value["existingMethodRetained"] is True,
        "RELATION_AUTHORITY",
    )


def blob_pins(body: bytes) -> tuple[str, str, str]:
    framed = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return sha256(body).hexdigest(), sha1(framed, usedforsecurity=False).hexdigest(), sha256(framed).hexdigest()


def check_roles(roles: tuple[SharedRole, ...], policy_raw: bytes, roster: dict, width: int) -> tuple[int, str]:
    need(type(roles) is tuple and len(roles) == len(SHARED_ROLES), "SHARED_ROSTER")
    total = 0
    policy_seen = False
    for role, expected in zip(roles, SHARED_ROLES, strict=True):
        path, extent, digest, native1, native256 = expected
        need(
            type(role) is SharedRole
            and type(role.path) is str
            and role.path == path
            and type(role.body) is bytes
            and uint(extent, 1, MAX_ROLE)
            and len(role.body) == extent
            and extent <= MAX_SHARED - total,
            "SHARED_ROLE",
        )
        mode = roster.get(path)
        native = native1 if width == 40 else native256
        need(mode == ("100644", native, extent), "SHARED_NATIVE_CENSUS")
        need(blob_pins(role.body) == (digest, native1, native256), "SHARED_BODY_PIN")
        total += extent
        if path == MATRIX_PATH:
            need(type(policy_raw) is bytes and policy_raw == role.body, "POLICY_BODY_JOIN")
            policy_seen = True
    need(policy_seen and total == 379950, "SHARED_TOTAL")
    need(
        audit.POLICY_SHA256 == POLICY_SHA256 and len(audit.read_policy(policy_raw)) == 47,
        "POLICY_SCHEMA",
    )
    return total, route.digest(route.canonical(SHARED_ROLES))


def boundary() -> dict:
    return {
        "actualCoverage": "UNASSESSED",
        "storeCertification": "UNASSESSED",
        "storeEntitlement": "UNASSESSED",
        "sourceModelTests": "UNASSESSED",
        "livePackage": False,
        "packageExecution": False,
        "packageReady": False,
        "releaseAuthorized": False,
        "scannerExecution": False,
        "signing": False,
        "installation": False,
        "uploadAuthorized": False,
        "submission": False,
        "invocationAuthorized": False,
        "newSkipAuthorized": False,
        "existingMethodRetained": True,
    }


def hold(reason: str) -> dict:
    return {
        "schema": SCHEMA,
        "state": "HOLD",
        "reason": reason,
        "sourceAuthority": "UNASSESSED",
        "physicalAuthority": "UNASSESSED",
        "graphState": "UNASSESSED_NO_CURRENT",
        "broadConfiguredRequired": True,
        **boundary(),
    }


def preflight(
    source_raw: bytes | None,
    native_relation_raw: bytes | None,
    policy_raw: bytes | None,
    shared_roles: tuple[SharedRole, ...],
    pin: SourcePin,
) -> dict:
    """Return bounded source-shadow relation from an external exact native adapter.

    Absence, scope mismatch, stale source body, graph injection and untrusted
    PR never confer any acceptance. The outer retains all existing jobs
    and must separately observe a bounded actual source-model test suite.
    """
    try:
        width = check_pin(pin)
        if pin.kind == "PR_UNTRUSTED":
            need(
                source_raw is None
                and native_relation_raw is None
                and policy_raw is None
                and type(shared_roles) is tuple
                and len(shared_roles) == 0,
                "PR_CANDIDATE_INPUT_UNADMITTED",
            )
            return hold("PR_TRUSTED_BASE_REQUIRED")
        doc = exact_document(source_raw, pin.source_bytes, pin.source_sha256, route.MAX_BODY, "SOURCE_PIN")
        relation = exact_document(
            native_relation_raw,
            pin.native_relation_bytes,
            pin.native_relation_sha256,
            MAX_RELATION,
            "RELATION_PIN",
        )
        intent, roster = check_source(doc, pin, width)
        check_relation(relation, pin, doc, intent)
        total, roster_sha = check_roles(shared_roles, policy_raw, roster, width)
        return {
            "schema": SCHEMA,
            "state": "SOURCE_PREFLIGHT_RELATION",
            "reason": "NONE",
            "repository": pin.repository,
            "objectFormat": pin.object_format,
            "head": pin.head,
            "tree": pin.tree,
            "event": pin.event,
            "ref": pin.ref,
            "run": pin.run,
            "attempt": 1,
            "eventSHA256": pin.event_sha256,
            "eventBefore": pin.event_before,
            "comparisonBefore": pin.comparison_before,
            "comparison": doc["comparison"],
            "sourceSHA256": pin.source_sha256,
            "nativeRelationSHA256": pin.native_relation_sha256,
            "policySHA256": POLICY_SHA256,
            "policyRows": 47,
            "sharedRoles": len(SHARED_ROLES),
            "sharedBytes": total,
            "sharedRosterSHA256": roster_sha,
            "changedRows": intent["changedRows"],
            "relatedPaths": intent["relatedPaths"],
            "affectedIntent": "FULL_CONFIGURED_SCOPE_UNASSESSED",
            "graphState": "UNASSESSED_NO_CURRENT",
            "broadConfiguredRequired": True,
            "methods": intent["methods"],
            "physicalAuthority": "EXTERNAL_PRECONDITION",
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            **boundary(),
        }
    except Refusal as error:
        return hold(str(error))
    except (ValueError, TypeError, KeyError, OverflowError, UnicodeError, RecursionError, AttributeError):
        return hold("FIXED_SOURCE_PREFLIGHT_REFUSAL")
