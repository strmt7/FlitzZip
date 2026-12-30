"""Private prospective R3 P0 source preview, never live authority.

A native Git address is external checkout provenance. Operational frame
integrity uses only an exact extent and two SHA-256 values.
"""

import hashlib

LIVE_PROFILE = None
PROVENANCE_HEAD = "ef0507ac48a7cdd6480f8208966b5002707877d3"
PROVENANCE_RUN = 52837404499
ENROLLMENT = (
    (
        "tools/semgrep_active_wcmatch_r3_held.py",
        (
            10701,
            "686c1e531af29a6ca616b3311965b34c9a5632afaa57398e6212806feb14eddc",
            "604fa394130748bc5c6d60c8d6f6cee40157e1a3",
            "bcea3f87967308281e47b0576d3e3a27e03b53c561c0c544ad3a5a2caf36b9bd",
        ),
    ),
    (
        "tools/semgrep_active_wcmatch_r3_pair_owner.py",
        (
            35387,
            "6b09933c2a991e8ea7cf1e394bab3e665b69901a33ba4dee2a90383d96c8759b",
            "5f9577fc8bc914a3775785be89070b1f4fe19499",
            "989581e0b021465212a3c7d448b9068ca1144dcfead96419c0d43e0fa49f6c9e",
        ),
    ),
    (
        "tools/semgrep_active_wcmatch_r3_pair_direct.py",
        (
            21399,
            "2560f3e006868f350072976fd77b2c5ea55f7adb73b2b529f9ed7a9d309632e8",
            "cbb13223327c039c3aa680473224a7185be17604",
            "a903422d7e391167e1d7b4c7ea3cadbcd93053b0a1e7858087c4ae76cbd2e311",
        ),
    ),
    (
        "tools/semgrep_active_wcmatch_r3_carrier_grammar.py",
        (
            11854,
            "17476d09568bb35e2fa6b4f2b03bb22026f4d8041000c7ee4298b5a43f22e2b3",
            "edc9ba03c391329e685ffa6b5a05deab87d681ab",
            "55e708d5895938a150e4185b97d679739eb2e3d1c3420993d6024198785cfd25",
        ),
    ),
    (
        "tools/semgrep_active_wcmatch_r3_memfd_owner.py",
        (
            16877,
            "8f49c820b868374bf27af4e4d9618a0f52873e5ae674e17e266e34664739dadd",
            "f4a7e938f2fdae8ba1f93dcadccf8d45955ae96e",
            "f632bb2591733cac0d7ed3bc64c8a155dccd10ed088f582b6a1f10d88ad612d8",
        ),
    ),
    (
        "tools/semgrep_active_wcmatch_r3_child_bootstrap.py",
        (
            25461,
            "b506ab5939f4f9fbaf83b6846b614952ab483c05393efdc81c06d83e2ad20f1b",
            "9e52b427f44da20eae26abdad948c446d37e992d",
            "c229955f463cb0ded58aeaec60a482d7b42e43f187ec41a61763596e4039358a",
        ),
    ),
)
FRAME_ROLES = (
    (
        "semgrep_active_wcmatch_qualification",
        "tools/semgrep_active_wcmatch_qualification.py",
        (
            33093,
            "d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d",
            "3461f2ee9a49ae2da09db8e966ce0b8b67192285",
            "93dc922af4485d180682b283e953d9eb045bbd50e8edb708dd15925ce1a3299f",
        ),
    ),
    (
        "semgrep_active_wcmatch_qualification_pure_tests",
        "tools/semgrep_active_wcmatch_qualification_pure_tests.py",
        (
            27918,
            "65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db",
            "3c90597d0bfbbd86500a659903c03a230d4786d9",
            "ecce450fa0ba84f7f15fa1f2274abad048dcf34497d75b8566040d895288f475",
        ),
    ),
    (
        "semgrep_active_wcmatch_held",
        "tools/semgrep_active_wcmatch_r3_held.py",
        (
            10701,
            "686c1e531af29a6ca616b3311965b34c9a5632afaa57398e6212806feb14eddc",
            "604fa394130748bc5c6d60c8d6f6cee40157e1a3",
            "bcea3f87967308281e47b0576d3e3a27e03b53c561c0c544ad3a5a2caf36b9bd",
        ),
    ),
    (
        "r3_pair_owner",
        "tools/semgrep_active_wcmatch_r3_pair_owner.py",
        (
            35387,
            "6b09933c2a991e8ea7cf1e394bab3e665b69901a33ba4dee2a90383d96c8759b",
            "5f9577fc8bc914a3775785be89070b1f4fe19499",
            "989581e0b021465212a3c7d448b9068ca1144dcfead96419c0d43e0fa49f6c9e",
        ),
    ),
    (
        "r3_pair_direct",
        "tools/semgrep_active_wcmatch_r3_pair_direct.py",
        (
            21399,
            "2560f3e006868f350072976fd77b2c5ea55f7adb73b2b529f9ed7a9d309632e8",
            "cbb13223327c039c3aa680473224a7185be17604",
            "a903422d7e391167e1d7b4c7ea3cadbcd93053b0a1e7858087c4ae76cbd2e311",
        ),
    ),
    (
        "manifest",
        ".github/requirements/semgrep-distribution.json",
        (
            1409,
            "54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3",
            "f477234dc251a8e05c3f2c536105ea5e7e01dcf8",
            "0b66e294b2c94a482e8838aff4fd638a497fd3de589418a6601b91280512b8e6",
        ),
    ),
    (
        "notice",
        ".github/requirements/semgrep-security3-upstream-LICENSE.txt",
        (
            26526,
            "20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331",
            "8000a6faacf471c537530805ab29523c7732e11a",
            "4b86187ab4d45c6bb7359e47e170db9c94d9fefd1facaabced485daab15a41ec",
        ),
    ),
)
FRAME_STRONG = (
    156479,
    "3de63013dc00cf2242dc48053d9ad4c06ce4f33936fe7c6555b7a6c0b3b665ed",
    "e96bd4cf6741b144d439a90deadd861546fa1ecf3af93fb386fd01140ddd6a17",
)
GRAPH_STRONG = (
    20885,
    "db6fd0991db059349fc333d143bf19b081751d88abfd233c2bdaf5afffed8f83",
    "3068ed07e3352467912dde1ff0c331c0a780671b12f7527f4d3e2fc5418f9cf6",
)
MAGIC = b"FLITZR3B1\0"
FRAME_CAP = 262144
GRAPH_CAP = 1048576


class Refusal(ValueError):
    """Closed source-preview refusal."""


def need(ok, reason):
    if ok is not True:
        raise Refusal(reason)


def strong_pin(raw):
    need(type(raw) is bytes, "BODY_TYPE")
    framed = b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw
    return (len(raw), hashlib.sha256(raw).hexdigest(), hashlib.sha256(framed).hexdigest())


def approved_source(raw, native_pin):
    # The complete native tuple is held by the independently reviewed source
    # table; this operational preview checks the two strong byte identities.
    return (
        type(raw) is bytes
        and len(raw) == native_pin[0]
        and strong_pin(raw)
        == (
            native_pin[0],
            native_pin[1],
            native_pin[3],
        )
    )


def outcome(state, reason):
    return {
        "state": state,
        "reason": reason,
        "authority": False,
        "provider": False,
        "activation": False,
        "successor": False,
    }


def preview(enrollment, frame, graph):
    """Exact pure historical source/graph/frame relation, not admission."""
    try:
        need(type(enrollment) is tuple and len(enrollment) == len(ENROLLMENT), "ENROLLMENT_ROSTER")
        old = {}
        for (path, native_pin), item in zip(ENROLLMENT, enrollment, strict=True):
            need(type(item) is tuple and len(item) == 2, "ENROLLMENT_ROLE")
            name, raw = item
            need(type(name) is str and name == path and name not in old, "ENROLLMENT_ROLE")
            need(approved_source(raw, native_pin), "ENROLLMENT_BODY")
            old[name] = raw
        need(type(frame) is tuple and len(frame) == len(FRAME_ROLES), "FRAME_ROSTER")
        result = bytearray(MAGIC + bytes([len(FRAME_ROLES)]))
        for index, ((logical, path, native_pin), item) in enumerate(zip(FRAME_ROLES, frame, strict=True)):
            need(type(item) is tuple and len(item) == 2, "FRAME_ROLE")
            name, raw = item
            need(type(name) is str and name == logical, "FRAME_ROLE")
            need(approved_source(raw, native_pin), "FRAME_BODY")
            need(path not in old or old[path] == raw, "FRAME_BODY")
            result.extend(bytes([index]) + len(raw).to_bytes(4, "big"))
            result.extend(raw)
            need(len(result) <= FRAME_CAP, "FRAME_EXTENT")
        need(strong_pin(bytes(result)) == FRAME_STRONG, "FRAME_BODY")
        need(type(graph) is bytes and 0 < len(graph) <= GRAPH_CAP and len(graph) == GRAPH_STRONG[0], "GRAPH_BODY")
        need(strong_pin(graph) == GRAPH_STRONG, "GRAPH_BODY")
    except Refusal as fault:
        return outcome("HOLD78", str(fault))
    return outcome("PRELIMINARY", "SOURCE_GRAPH_FRAME_EXACT")


def entry(argv):
    """A dormant caller must reject before any file, stock or process entry."""
    if type(argv) is not list or len(argv) != 1 or type(argv[0]) is not str or argv[0] != "--dormant":
        return outcome("HOLD78", "DORMANT_ARGV")
    if LIVE_PROFILE is None:
        return outcome("HOLD78", "DORMANT_PROFILE")
    # Not a real implementation of an admitted event: even an object cannot
    # authorize a byte/path/stock/process/FD operation.
    return outcome("HOLD78", "UNQUALIFIED_PROFILE")
