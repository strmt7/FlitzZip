"""Private R3 exact event/graph/source-bundle grammar. No provider, process or path action."""

import hashlib
import json
import re

LIVE_PROFILE = None
TARGET_PYTHON = (3, 14, 8)
HISTORICAL_SYSTEM_PYTHON = (3, 14, 4)
EVENT_KEYS = (
    "actor",
    "after",
    "before",
    "checkoutExact",
    "created",
    "deleted",
    "eventName",
    "forced",
    "head",
    "hosted",
    "imageOS",
    "imageVersion",
    "ordinary",
    "parent",
    "public",
    "ref",
    "repository",
    "runAttempt",
    "runId",
    "runnerArch",
    "runnerOS",
    "scannerStatus",
    "singleParent",
    "sourceExact",
    "trackedClean",
    "triggeringActor",
    "workflowRef",
    "workflowSHA",
)
ORDINARY_KEYS = (
    "dependency_artifact",
    "packaging_source_predecessor",
    "semgrep_coverage_artifact",
    "semgrep_coverage_audit",
    "semgrep_exact_review",
    "semgrep_sarif_upload",
    "semgrep_scan",
)
DETECTOR = {
    "name": "flitzzip-installed-scanner",
    "url": "https://github.com/strmt7/FlitzZip",
    "version": "73ba92e1f071494b2e07d04817f8aae3bb2a6f643dd1dc8743fc6704a4b1aacf",
}
METADATA = {
    "distribution_sha256": "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
    "lock_sha256": "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49",
}
RESOLVED_SHA = "6e9f163ec71b692a170d4051f4e3cfa0df110dc1b34febc578d363a73f2a723a"
ROLES = (
    (
        "semgrep_active_wcmatch_qualification",
        (
            33093,
            "d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d",
            "3461f2ee9a49ae2da09db8e966ce0b8b67192285",
            "93dc922af4485d180682b283e953d9eb045bbd50e8edb708dd15925ce1a3299f",
        ),
    ),
    (
        "semgrep_active_wcmatch_qualification_pure_tests",
        (
            27918,
            "65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db",
            "3c90597d0bfbbd86500a659903c03a230d4786d9",
            "ecce450fa0ba84f7f15fa1f2274abad048dcf34497d75b8566040d895288f475",
        ),
    ),
    (
        "semgrep_active_wcmatch_held",
        (
            10701,
            "686c1e531af29a6ca616b3311965b34c9a5632afaa57398e6212806feb14eddc",
            "604fa394130748bc5c6d60c8d6f6cee40157e1a3",
            "bcea3f87967308281e47b0576d3e3a27e03b53c561c0c544ad3a5a2caf36b9bd",
        ),
    ),
    (
        "r3_pair_owner",
        (
            35387,
            "6b09933c2a991e8ea7cf1e394bab3e665b69901a33ba4dee2a90383d96c8759b",
            "5f9577fc8bc914a3775785be89070b1f4fe19499",
            "989581e0b021465212a3c7d448b9068ca1144dcfead96419c0d43e0fa49f6c9e",
        ),
    ),
    (
        "r3_pair_direct",
        (
            21399,
            "2560f3e006868f350072976fd77b2c5ea55f7adb73b2b529f9ed7a9d309632e8",
            "cbb13223327c039c3aa680473224a7185be17604",
            "a903422d7e391167e1d7b4c7ea3cadbcd93053b0a1e7858087c4ae76cbd2e311",
        ),
    ),
    (
        "manifest",
        (
            1409,
            "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
            "f477234dc251a8e05c3f2c536105ea5e7e01dcf8",
            "0b66e294b2c94a482e8838aff4fd638a497fd3de589418a6601b91280512b8e6",
        ),
    ),
    (
        "notice",
        (
            26526,
            "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331",
            "8000a6faacf471c537530805ab29523c7732e11a",
            "4b86187ab4d45c6bb7359e47e170db9c94d9fefd1facaabced485daab15a41ec",
        ),
    ),
)
BUNDLE_PIN = (
    156479,
    "3de63013dc00cf2242dc48053d9ad4c06ce4f33936fe7c6555b7a6c0b3b665ed",
    "e96bd4cf6741b144d439a90deadd861546fa1ecf3af93fb386fd01140ddd6a17",
)
MAGIC = b"FLITZR3B1\0"
BUNDLE_CAP = 262144


class Hold(ValueError):
    pass


def need(ok, reason):
    if ok is not True:
        raise Hold(reason)


def keys(x, wanted):
    return type(x) is dict and all(type(k) is str for k in x) and set(x) == set(wanted)


def sha(x):
    return hashlib.sha256(x).hexdigest()


def strong_pin(x):
    need(type(x) is bytes, "TYPE")
    b = b"blob " + str(len(x)).encode("ascii") + b"\0" + x
    return (len(x), sha(x), sha(b))


def source_role_matches(raw, expected):
    # The full source-native tuple belongs to the separately qualified checkout.
    # This private frame authenticates body bytes with its exact strong tripin.
    return any(expected is pp for _, pp in ROLES) and strong_pin(raw) == (expected[0], expected[1], expected[3])


def canonical(x):
    return json.dumps(x, ensure_ascii=True, sort_keys=True, separators=(",", ":"), allow_nan=False).encode("ascii")


def unique(pairs):
    out = {}
    for k, v in pairs:
        need(type(k) is str and k not in out, "GRAPH_SCHEMA")
        out[k] = v
    return out


def commit(x):
    return type(x) is str and re.fullmatch("[0-9a-f]{40}", x) is not None and x != "0" * 40


def run_id(x):
    return type(x) is str and re.fullmatch("[1-9][0-9]{0,19}", x) is not None


EVENT_BOOL = (
    "created",
    "deleted",
    "forced",
    "public",
    "hosted",
    "checkoutExact",
    "singleParent",
    "trackedClean",
    "sourceExact",
)
EVENT_STR = tuple(k for k in EVENT_KEYS if k not in EVENT_BOOL + ("runAttempt", "ordinary"))


def event_check(e, expected_parent):
    need(
        keys(e, EVENT_KEYS)
        and commit(expected_parent)
        and all(type(e[k]) is bool for k in EVENT_BOOL)
        and all(type(e[k]) is str for k in EVENT_STR)
        and type(e["runAttempt"]) is int
        and keys(e["ordinary"], ORDINARY_KEYS)
        and all(type(v) is str for v in e["ordinary"].values()),
        "TYPE",
    )
    need(e["repository"] == "strmt7/FlitzZip" and e["ref"] == "refs/heads/main" and e["public"] is True, "REPO")
    need(e["actor"] == "strmt7" and e["triggeringActor"] == "strmt7", "OWNER")
    need(
        e["eventName"] == "push"
        and e["runAttempt"] == 1
        and run_id(e["runId"])
        and not any(e[k] for k in ("created", "deleted", "forced")),
        "EVENT",
    )
    need(commit(e["head"]) and commit(e["after"]) and e["head"] == e["after"] and e["head"] != expected_parent, "HEAD")
    need(
        e["workflowRef"] == "strmt7/FlitzZip/.github/workflows/security-code-scanning.yml@refs/heads/main"
        and commit(e["workflowSHA"])
        and e["workflowSHA"] == e["after"],
        "WORKFLOW",
    )
    need(e["before"] == expected_parent and e["parent"] == expected_parent, "PARENT")
    need(
        e["hosted"] is True
        and e["runnerOS"] == "Linux"
        and e["runnerArch"] == "X64"
        and e["imageOS"] == "ubuntu26"
        and e["imageVersion"] == "20261214.36.1",
        "HOST",
    )
    need(all(e[k] is True for k in ("checkoutExact", "singleParent", "trackedClean", "sourceExact")), "CHECKOUT")
    need(all(e["ordinary"][k] == "success" for k in ORDINARY_KEYS) and e["scannerStatus"] in ("0", "1"), "ORDINARY")


GRAPH_KEYS = ("version", "sha", "ref", "job", "detector", "metadata", "scanned", "manifests")
LOCK = ".github/requirements/requirements-semgrep-linux.txt"


def graph_check(g, e):
    need(
        keys(g, GRAPH_KEYS)
        and type(g["version"]) is int
        and g["version"] == 0
        and all(type(g[k]) is str for k in ("sha", "ref", "scanned"))
        and keys(g["job"], ("correlator", "id", "html_url"))
        and all(type(v) is str for v in g["job"].values())
        and keys(g["detector"], ("name", "version", "url"))
        and all(type(v) is str for v in g["detector"].values())
        and keys(g["metadata"], ("lock_sha256", "distribution_sha256"))
        and all(type(v) is str for v in g["metadata"].values())
        and keys(g["manifests"], (LOCK,)),
        "GRAPH_SCHEMA",
    )
    need(
        g["sha"] == e["head"]
        and g["ref"] == e["ref"]
        and g["job"]
        == {
            "correlator": "security_semgrep",
            "id": e["runId"] + "/1",
            "html_url": "https://github.com/strmt7/FlitzZip/actions/runs/" + e["runId"],
        }
        and re.fullmatch("[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z", g["scanned"]) is not None,
        "GRAPH_EVENT",
    )
    need(g["detector"] == DETECTOR and g["metadata"] == METADATA, "GRAPH_METADATA")
    m = g["manifests"][LOCK]
    need(
        keys(m, ("name", "file", "resolved"))
        and type(m["name"]) is str
        and m["name"] == LOCK
        and keys(m["file"], ("source_location",))
        and type(m["file"]["source_location"]) is str
        and m["file"]["source_location"] == LOCK
        and type(m["resolved"]) is dict
        and all(type(k) is str for k in m["resolved"])
        and len(m["resolved"]) == 67,
        "GRAPH_SCHEMA",
    )
    edges = 0
    for k, v in m["resolved"].items():
        need(
            keys(v, ("dependencies", "package_url", "relationship", "scope"))
            and all(type(v[n]) is str for n in ("package_url", "relationship", "scope"))
            and v["package_url"] == k
            and type(v["dependencies"]) is list
            and all(type(x) is str and x in m["resolved"] for x in v["dependencies"])
            and len(set(v["dependencies"])) == len(v["dependencies"]),
            "GRAPH_SCHEMA",
        )
        edges += len(v["dependencies"])
    need(edges == 119 and sha(canonical(m["resolved"])) == RESOLVED_SHA, "GRAPH_ROSTER")


def event_graph(e, g, expected_parent):
    """Pure narrow metadata comparator; cannot authenticate a GitHub event or future stock."""
    try:
        event_check(e, expected_parent)
        graph_check(g, e)
    except Hold as err:
        return {"state": "HOLD78", "reason": str(err), "authority": False, "successor": False}
    return {"state": "PRELIMINARY", "reason": "EVENT_GRAPH_EXACT", "authority": False, "successor": False}


def bundle_pack(bodies):
    need(type(bodies) is tuple and len(bodies) == len(ROLES), "BUNDLE_ROLE")
    out = bytearray(MAGIC + bytes([len(ROLES)]))
    for i, ((_, pp), raw) in enumerate(zip(ROLES, bodies, strict=True)):
        need(type(raw) is bytes and len(raw) == pp[0], "BUNDLE_ROLE")
        need(source_role_matches(raw, pp), "BUNDLE_PIN")
        out.extend(bytes([i]) + len(raw).to_bytes(4, "big"))
        out.extend(raw)
    wire = bytes(out)
    need(len(wire) <= BUNDLE_CAP and strong_pin(wire) == BUNDLE_PIN, "BUNDLE_PIN")
    return wire


def bundle_unpack(raw):
    need(type(raw) is bytes and len(raw) <= BUNDLE_CAP, "BUNDLE_EXTENT")
    need(raw.startswith(MAGIC) and len(raw) > len(MAGIC) and raw[len(MAGIC)] == len(ROLES), "BUNDLE_HEADER")
    cursor = len(MAGIC) + 1
    out = []
    for i, (_, pp) in enumerate(ROLES):
        need(cursor <= len(raw) - 5, "BUNDLE_EXTENT")
        ordinal = raw[cursor]
        n = int.from_bytes(raw[cursor + 1 : cursor + 5], "big")
        cursor += 5
        need(ordinal == i and n == pp[0], "BUNDLE_ROLE")
        need(cursor <= len(raw) - n, "BUNDLE_EXTENT")
        body = raw[cursor : cursor + n]
        cursor += n
        need(source_role_matches(body, pp), "BUNDLE_PIN")
        out.append(body)
    need(cursor == len(raw), "BUNDLE_EOF")
    need(strong_pin(raw) == BUNDLE_PIN, "BUNDLE_PIN")
    return tuple(out)


def observe_bundle(raw):
    try:
        bundle_unpack(raw)
    except Hold as err:
        return {"state": "HOLD78", "reason": str(err), "authority": False, "successor": False}
    return {"state": "PRELIMINARY", "reason": "BUNDLE_EXACT", "authority": False, "successor": False}


def live_entry():
    # A fixture match cannot authorize execution. Actual exact hosted system
    # interpreter version/stock closure and owner approved source are absent.
    # This literal stays dormant in the source-only stage.
    if LIVE_PROFILE is None:
        return {"state": "HOLD78", "reason": "DORMANT_PROFILE", "authority": False, "successor": False}
    raise Hold("UNQUALIFIED_PROFILE")
