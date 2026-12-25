"""Pure admission joins for a pinned Linux Clang SARIF producer.

This module does not resolve a path, read a file, run a compiler, authenticate
a provider, or assess coverage. A separate qualified actor retains the exact
dependency-only preprocessor output and verifies physical roles before/after
each analyzer command. No report text or path is rendered here.
"""

from __future__ import annotations

import hashlib
import json
import re
from urllib.parse import quote, unquote_to_bytes

DEP_LIMIT = 4 * 1024 * 1024
FILE_LIMIT = 16 * 1024 * 1024
BODY_LIMIT = 128 * 1024 * 1024
MAX_DEPENDENCIES = 16384
MAX_ARTIFACTS = 8192
MAX_LOCATIONS = 100000
MAX_LINES = 2_000_000
SYSTEM_ROOTS = ("/usr/include", "/usr/lib/gcc/x86_64-linux-gnu")
COMPONENT = re.compile(r"[A-Za-z0-9._+@=,-]{1,255}")
TARGET = re.compile(r"flitz_clang_unit_[0-9]{4}")
SHA256 = re.compile(r"[0-9a-f]{64}")
KINDS = ("project_selected", "project_other", "llvm", "system")


def need(ok, label):
    if not ok:
        raise ValueError(label)


def identity(raw):
    need(type(raw) is bytes and len(raw) <= FILE_LIMIT, "file extent")
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}


def checked_identity(pin):
    need(
        type(pin) is dict
        and set(pin) == {"bytes", "sha256"}
        and type(pin["bytes"]) is int
        and 0 <= pin["bytes"] <= FILE_LIMIT
        and type(pin["sha256"]) is str
        and SHA256.fullmatch(pin["sha256"]),
        "file identity",
    )


def path(value, *, absolute, canonical):
    need(type(value) is str and 0 < len(value) <= 4096 and value.startswith("/") == absolute, "path form")
    parts = value[1:].split("/") if absolute else value.split("/")
    need(all(COMPONENT.fullmatch(part) for part in parts), "path component")
    if canonical:
        need(all(part not in (".", "..") for part in parts), "canonical path")
    return value


def under(value, root):
    return value.startswith(root + "/")


def parse_dependencies(raw, target):
    """Preserve every raw Make dependency token and its original order.

    This selected Linux profile admits only unescaped, bounded ASCII paths.
    The sole admitted Make syntax besides spaces/tabs is an LF continuation.
    An actual unexpected compiler representation must HOLD, not be normalized
    as if Make had already evaluated it.
    """
    need(
        type(raw) is bytes and 0 < len(raw) <= DEP_LIMIT and type(target) is str and TARGET.fullmatch(target),
        "dependency envelope",
    )
    try:
        text = raw.decode("ascii")
    except UnicodeError as error:
        raise ValueError("dependency grammar") from error
    need(text.endswith("\n") and not text.endswith("\\\n"), "dependency terminal")
    logical = text[:-1].replace("\\\n", " ")
    prefix = target + ":"
    need(
        logical.startswith(prefix)
        and len(logical) > len(prefix)
        and logical[len(prefix)] in " \t"
        and re.fullmatch(r"[A-Za-z0-9._+@=,/\- \t]+", logical[len(prefix) :]),
        "single dependency target",
    )
    tokens = logical[len(prefix) :].split()
    need(0 < len(tokens) <= MAX_DEPENDENCIES, "dependency census")
    for token in tokens:
        path(token, absolute=token.startswith("/"), canonical=False)
    return tokens


def dependency_join(raw, target, source, cwd, roots, occurrences, roles, project_pins, llvm_pins):
    """Join raw lexical rows to trusted physical-actor receipts.

    Each occurrence records its literal token, the absolute requested string
    (without lexical collapse), and the physically resolved canonical file.
    This pure join deliberately does not pretend to check symlinks or actual
    bytes. The separately admitted actor must supply those real observations.
    """
    tokens = parse_dependencies(raw, target)
    path(source, absolute=True, canonical=True)
    path(cwd, absolute=True, canonical=True)
    need(type(roots) is dict and set(roots) == {"project", "llvm"}, "role roots")
    for root in roots.values():
        path(root, absolute=True, canonical=True)
    all_roots = [roots["project"], roots["llvm"], *SYSTEM_ROOTS]
    need(
        len(set(all_roots)) == len(all_roots) and not any(under(a, b) for a in all_roots for b in all_roots if a != b),
        "disjoint role roots",
    )
    need(under(source, roots["project"]), "selected source root")
    for pins in (project_pins, llvm_pins):
        need(type(pins) is dict and 0 < len(pins) <= 200000, "admitted material roster")
        for relative, pin in pins.items():
            path(relative, absolute=False, canonical=True)
            checked_identity(pin)
    need(
        type(occurrences) is list
        and len(occurrences) == len(tokens)
        and type(roles) is dict
        and 0 < len(roles) <= len(tokens),
        "physical receipt roster",
    )
    joined_roles = {}
    for canonical, row in roles.items():
        path(canonical, absolute=True, canonical=True)
        need(type(row) is dict and set(row) == {"kind", "identity"}, "physical role")
        pin = row["identity"]
        checked_identity(pin)
        if under(canonical, roots["project"]):
            rel = canonical[len(roots["project"]) + 1 :]
            need(row["kind"] == "project" and project_pins.get(rel) == pin, "project dependency")
            kind = "project_selected" if canonical == source else "project_other"
        elif under(canonical, roots["llvm"]):
            rel = canonical[len(roots["llvm"]) + 1 :]
            need(row["kind"] == "llvm" and llvm_pins.get(rel) == pin, "LLVM dependency")
            kind = "llvm"
        else:
            need(row["kind"] == "system" and any(under(canonical, root) for root in SYSTEM_ROOTS), "system dependency")
            kind = "system"
        joined_roles[canonical] = {"kind": kind, "identity": pin.copy()}
    aliases = {}
    used = set()
    for token, row in zip(tokens, occurrences, strict=True):
        requested = token if token.startswith("/") else cwd + "/" + token
        path(requested, absolute=True, canonical=False)
        need(
            type(row) is dict
            and set(row) == {"token", "requested", "resolved"}
            and row["token"] == token
            and row["requested"] == requested
            and type(row["resolved"]) is str
            and row["resolved"] in joined_roles,
            "dependency occurrence",
        )
        resolved = row["resolved"]
        need(requested not in aliases or aliases[requested] == resolved, "unstable dependency alias")
        aliases[requested] = resolved
        used.add(resolved)
    need(used == set(joined_roles) and source in used, "selected dependency closure")
    return {
        "state": "LEXICAL_AND_PHYSICAL_RECEIPT_JOIN_ONLY",
        "source": source,
        "cwd": cwd,
        "raw": identity(raw),
        "occurrences": len(tokens),
        "unique_requested": len(aliases),
        "unique_physical": len(used),
        "roles": joined_roles,
        "repository_coverage": "UNASSESSED",
    }


def file_uri(value):
    """Exact selected Linux file URI spelling from the pinned LLVM producer."""
    need(type(value) is str and 0 < len(value) <= 12296 and value.startswith("file:///"), "artifact URI")
    try:
        decoded = unquote_to_bytes(value[7:]).decode("utf-8")
    except UnicodeError as error:
        raise ValueError("artifact URI encoding") from error
    path(decoded, absolute=True, canonical=True)
    need(value == "file://" + quote(decoded, safe="/-._~:@!$&'()*+,;="), "artifact URI canonical spelling")
    return decoded


def exact_fields(row, required, optional=()):
    need(
        type(row) is dict and set(required) <= set(row) and set(row) <= set(required) | set(optional), "producer fields"
    )


def checked_message(value):
    exact_fields(value, ("text",))
    need(type(value["text"]) is str, "producer message")


def line_lengths(raw):
    """Physical CR, LF and CRLF lines, including a terminal empty line.

    Strict UTF-8 is a selected profile boundary; an invalid source body or an
    unexpected column encoding remains held. No generic Unicode splitlines,
    tab expansion or normalization changes producer source coordinates.
    """
    try:
        source = raw.decode("utf-8")
    except UnicodeError as error:
        raise ValueError("artifact source encoding") from error
    need(source.count("\n") + source.count("\r") <= 2 * MAX_LINES, "source line extent")
    lengths = []
    start = 0
    for end in re.finditer(r"\r\n|\r|\n", source):
        need(len(lengths) < MAX_LINES - 1, "source line census")
        lengths.append(end.start() - start)
        start = end.end()
    lengths.append(len(source) - start)
    return lengths


def report_join(raw, banner, dependency_receipt, artifact_bodies, base_report):
    """Validate all physical locations against exact retained dependencies.

    base_report is the separately pinned existing Clang narrow SARIF envelope
    checker. It must validate duplicate keys, rule/record closure and bounds
    before this additional producer-specific geometry check is attempted.

    LLVM 23.1.8 creates explicit artifact indices by insertion order, then
    sorts the array by URI when emitting it. The URI/index pairs may therefore
    conflict with the SARIF array index interpretation. Preserve the observed
    result census and explicit pair consistency but return a typed HOLD for
    every such ordering conflict; never repair or export the raw document.
    """
    summary = base_report(raw, banner)
    doc = json.loads(raw.decode("utf-8"))
    run = doc["runs"][0]
    need(
        type(dependency_receipt) is dict
        and dependency_receipt.get("state") == "LEXICAL_AND_PHYSICAL_RECEIPT_JOIN_ONLY"
        and dependency_receipt.get("repository_coverage") == "UNASSESSED"
        and type(dependency_receipt.get("roles")) is dict,
        "dependency receipt",
    )
    roles = dependency_receipt["roles"]
    artifacts = run["artifacts"]
    need(type(artifacts) is list and len(artifacts) == summary["artifacts"] <= MAX_ARTIFACTS, "artifact roster")
    need(type(artifact_bodies) is dict and len(artifact_bodies) == len(artifacts), "artifact body roster")
    need(
        all(type(b) is bytes and len(b) <= FILE_LIMIT for b in artifact_bodies.values())
        and sum(map(len, artifact_bodies.values())) <= BODY_LIMIT,
        "artifact body extent",
    )
    by_index = {}
    by_path = {}
    uris = []
    order_conflicts = 0
    lengths = {}
    lines = 0
    for pos, entry in enumerate(artifacts):
        exact_fields(entry, ("location", "length", "roles", "mimeType"))
        loc = entry["location"]
        exact_fields(loc, ("uri", "index"))
        n = loc["index"]
        canonical = file_uri(loc["uri"])
        need(
            type(n) is int
            and 0 <= n < len(artifacts)
            and n not in by_index
            and canonical not in by_path
            and canonical in roles
            and canonical in artifact_bodies,
            "artifact identity join",
        )
        row = roles[canonical]
        exact_fields(row, ("kind", "identity"))
        need(row["kind"] in KINDS, "artifact dependency role")
        pin = row["identity"]
        checked_identity(pin)
        need(
            type(entry["length"]) is int
            and entry["length"] == pin["bytes"]
            and entry["roles"] == ["resultFile"]
            and entry["mimeType"] == "text/plain"
            and identity(artifact_bodies[canonical]) == pin,
            "artifact body identity",
        )
        by_index[n] = (loc["uri"], canonical)
        by_path[canonical] = n
        uris.append(loc["uri"])
        order_conflicts += int(n != pos)
        lengths[canonical] = line_lengths(artifact_bodies[canonical])
        lines += len(lengths[canonical])
        need(lines <= MAX_LINES, "aggregate artifact line census")
    need(
        uris == sorted(uris) and set(by_index) == set(range(len(artifacts))) and set(by_path) == set(artifact_bodies),
        "artifact producer ordering",
    )
    used = set()
    observed_locations = 0
    primary = {kind: 0 for kind in KINDS}

    def location(row):
        nonlocal observed_locations
        exact_fields(row, ("physicalLocation",), ("message",))
        if "message" in row:
            checked_message(row["message"])
        p = row["physicalLocation"]
        exact_fields(p, ("artifactLocation", "region"))
        al = p["artifactLocation"]
        exact_fields(al, ("uri", "index"))
        n = al["index"]
        canonical = file_uri(al["uri"])
        need(type(n) is int and n in by_index and by_index[n] == (al["uri"], canonical), "location artifact pair")
        reg = p["region"]
        exact_fields(reg, ("startLine", "startColumn", "endColumn"), ("endLine",))
        start_line, start_col = reg["startLine"], reg["startColumn"]
        end_line, end_col = reg.get("endLine", start_line), reg["endColumn"]
        need(
            all(type(v) is int for v in (start_line, start_col, end_line, end_col))
            and 1 <= start_line <= end_line <= len(lengths[canonical])
            and 1 <= start_col <= lengths[canonical][start_line - 1] + 1
            and 1 <= end_col <= lengths[canonical][end_line - 1] + 1
            and (start_line, start_col) <= (end_line, end_col),
            "physical source region",
        )
        if "endLine" not in reg:
            need(start_col == end_col, "producer point region")
        used.add(canonical)
        observed_locations += 1
        need(observed_locations <= MAX_LOCATIONS, "physical location census")
        return roles[canonical]["kind"]

    results = run["results"]
    for row in results:
        exact_fields(
            row,
            ("message", "ruleIndex", "ruleId", "locations", "partialFingerprints", "level"),
            ("relatedLocations", "codeFlows"),
        )
        checked_message(row["message"])
        exact_fields(row["partialFingerprints"], ("clang/issueHash/v1",))
        need(type(row["locations"]) is list and len(row["locations"]) == 1, "primary location shape")
        primary[location(row["locations"][0])] += 1
        if "relatedLocations" in row:
            rel = row["relatedLocations"]
            need(type(rel) is list and 0 < len(rel) <= MAX_LOCATIONS, "related locations")
            for item in rel:
                location(item)
        if "codeFlows" in row:
            flows = row["codeFlows"]
            need(type(flows) is list and len(flows) == 1, "code flow producer shape")
            exact_fields(flows[0], ("threadFlows",))
            threads = flows[0]["threadFlows"]
            need(type(threads) is list and len(threads) == 1, "thread flow producer shape")
            exact_fields(threads[0], ("locations",))
            steps = threads[0]["locations"]
            need(type(steps) is list and 0 < len(steps) <= MAX_LOCATIONS, "thread flow location census")
            for step in steps:
                exact_fields(step, ("location", "importance"))
                need(step["importance"] in ("important", "essential", "unimportant"), "thread flow importance")
                location(step["location"])
    need(used == set(by_path) and sum(primary.values()) == summary["findings"], "complete location and finding closure")
    return {
        "state": "HOLD_INDEX_ORDER_DISAGREEMENT" if order_conflicts else "OBSERVED_PRODUCER_LOCATION_JOIN",
        "repository_coverage": "UNASSESSED",
        "producer_observed_findings": summary["findings"],
        "rules": summary["rules"],
        "artifacts": len(artifacts),
        "physical_locations": observed_locations,
        "index_order_conflicts": order_conflicts,
        "primary_counts": primary,
        "raw": identity(raw),
    }
