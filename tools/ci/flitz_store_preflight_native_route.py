"""Original pure common Store preflight native metadata route, R0.

The evidence is declared by a separate protected outer. This module has no
I/O, Git, process, scanner, network, package, installation or authority.
It does not replace the independently qualified full body census.
"""

from __future__ import annotations

import re

import flitz_security_coverage as coverage
import flitz_security_event_route as event
import flitz_security_route as route

SCHEMA = "flitz-store-preflight-native-metadata/1"
MAX_LISTING = 4 * 1024**2
MAX_SIZES = 2 * 1024**2
MAX_BLOB = coverage.MAX_BLOB
RECORD = ("commit", "listing", "sizes")


class Hold(ValueError):
    """Fixed refusal label, never supplied data."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def keys(value, wanted, reason):
    need(type(value) is dict and set(value) == set(wanted), reason)
    return value


def pinned(raw, expected, cap, reason):
    need(
        type(raw) is bytes
        and 0 < len(raw) <= cap
        and type(expected) is list
        and len(expected) == 2
        and type(expected[0]) is int
        and expected[0] == len(raw)
        and route.strong(expected[1])
        and route.digest(raw) == expected[1],
        reason,
    )
    return raw


def size_rows(raw, expected_objects, width):
    need(type(raw) is bytes and 0 < len(raw) <= MAX_SIZES and raw.endswith(b"\n"), "SIZE_EXTENT")
    order = sorted(expected_objects)
    need(bool(order) and len(order) <= route.MAX_ROWS, "SIZE_OBJECT_CAP")
    lines = raw[:-1].split(b"\n")
    need(len(lines) == len(order), "SIZE_COUNT")
    sizes = {}
    total = 0
    for h, row in zip(order, lines, strict=True):
        fields = row.split(b" ")
        need(len(fields) == 3 and fields[0] == h.encode("ascii") and fields[1] == b"blob", "SIZE_ROLE")
        number = fields[2]
        need(re.fullmatch(rb"(?:0|[1-9][0-9]{0,8})", number) is not None, "SIZE_NUMBER")
        n = int(number)
        need(n <= MAX_BLOB and route.oid(h, width), "SIZE_LIMIT")
        need(total <= coverage.MAX_UNIQUE_BYTES - n, "SIZE_TOTAL")
        total += n
        sizes[h] = n
    return sizes


def snapshot(head, raw, expected, fmt, width):
    keys(raw, RECORD, "SNAPSHOT_ROSTER")
    keys(expected, RECORD, "SNAPSHOT_PINS")
    commit = pinned(raw["commit"], expected["commit"], event.MAX_COMMIT, "COMMIT_PIN")
    listing = pinned(raw["listing"], expected["listing"], MAX_LISTING, "LISTING_PIN")
    sizes_raw = pinned(raw["sizes"], expected["sizes"], MAX_SIZES, "SIZE_PIN")
    tree, parents = event.commit_identity(fmt, width, head, commit)
    catalog = coverage.parse_listing(fmt, listing)
    need(len(catalog) <= route.MAX_ROWS + route.MAX_PREFIXES, "LISTING_COUNT")
    directories = coverage.verify_native_trees(fmt, tree, catalog)
    objects = {h for _path, (_mode, kind, h) in catalog.items() if kind == b"blob"}
    sizes = size_rows(sizes_raw, objects, width)
    rows = []
    for path, (mode, kind, native) in sorted(catalog.items()):
        if kind == b"tree":
            continue
        r = [path, mode.decode("ascii"), native, sizes[native] if kind == b"blob" else None]
        route.row_value(r, width)
        rows.append(r)
    roster = route.digest(route.canonical(rows))
    route.census_rows(rows, width, roster)
    projected, count = event.native_tree(rows, fmt, width)
    need(projected == tree and count == directories, "NATIVE_TREE_GEOMETRY")
    result = {"head": head, "tree": tree, "rosterSHA256": roster, "rows": rows}
    return result, parents


def exact_delta(before, current, width):
    old_rows = route.census(before, width)
    new_rows = route.census(current, width)
    records = []
    for path in sorted(old_rows.keys() | new_rows.keys()):
        old = old_rows.get(path)
        new = new_rows.get(path)
        if old == new:
            continue
        records.append(
            {
                "status": "A" if old is None else "D" if new is None else "M",
                "old": None if old is None else [path, *old],
                "new": None if new is None else [path, *new],
            }
        )
    need(len(records) <= route.MAX_DIFF, "DELTA_CAP")
    # Do not speculate about rename/copy detection from equal content.
    # A and D are exact conservative changes; existing route may broaden.
    route.changed_paths(old_rows, new_rows, records, width)
    return records


def hold(reason):
    return {
        "schema": SCHEMA,
        "state": "HOLD_INPUT",
        "reason": reason,
        "physicalAuthority": "UNASSESSED",
        "sourceAuthority": "UNASSESSED",
        "actualCoverage": "UNASSESSED",
        "scannerExecution": False,
        "packageExecution": False,
        "invocationAuthorized": False,
        "uploadAuthorized": False,
        "newSkipAuthorized": False,
    }


def derive(event_raw, current_raw, before_raw, approved, policy_sha):
    """Pure metadata arithmetic; no caller value attests external authority."""
    try:
        keys(approved, ("event", "current", "before"), "APPROVAL_ROSTER")
        need(route.strong(policy_sha), "POLICY_PIN")
        event_bytes = pinned(event_raw, approved["event"], event.MAX_EVENT_BYTES, "EVENT_PIN")
        ev, fmt, width = event.event_record(event_bytes)
        current, parents = snapshot(ev["head"], current_raw, approved["current"], fmt, width)
        previous = None
        delta = None
        name = ev["event"]
        if name == "push":
            if ev["created"]:
                need(before_raw is None and approved["before"] is None, "INITIAL_PRIOR")
                comparison = "INITIAL"
            elif before_raw is None:
                need(approved["before"] is None, "UNAVAILABLE_PRIOR")
                comparison = "UNAVAILABLE"
            else:
                # The initial producer supports an exact immediate first
                # parent only. A multi-commit event with unavailable chain
                # must supply no previous snapshot and route broadly.
                need(bool(parents) and parents[0] == ev["before"], "PRIOR_FIRST_PARENT")
                previous, _ = snapshot(ev["before"], before_raw, approved["before"], fmt, width)
                delta = exact_delta(previous, current, width)
                comparison = "COMPLETE_ANCESTOR"
        else:
            need(before_raw is None and approved["before"] is None, "FULL_PRIOR")
            comparison = "PERIODIC" if name == "schedule" else "MANUAL"
        methods = {
            name: {
                "state": "HOLD_UNQUALIFIED",
                "profileSHA256": route.digest(
                    route.canonical(
                        {
                            "schema": "flitz-store-preflight-metadata-method/1",
                            "repository": ev["repository"],
                            "method": name,
                            "policySHA256": policy_sha,
                            "authority": "EXTERNAL_PRECONDITION_METADATA_ONLY",
                        }
                    )
                ),
            }
            for name in route.METHODS
        }
        doc = {
            "schema": route.SCHEMA,
            "repository": ev["repository"],
            "objectFormat": fmt,
            "event": name,
            "ref": ev["ref"],
            "comparison": comparison,
            "policySHA256": policy_sha,
            "current": current,
            "before": previous,
            "diff": delta,
            "configuration": None,
            "methods": methods,
        }
        source_raw = route.canonical(doc)
        need(len(source_raw) <= route.MAX_BODY, "SOURCE_DOC_CAP")
        intent = route.plan(route.decode(source_raw))
        need(
            intent["state"] == "SHADOW_ROUTE_INTENT"
            and intent["inputSHA256"] == route.digest(source_raw)
            and intent["broadConfiguredRequired"] is True
            and intent["configuredOccurrences"] == 0
            and intent["actualCoverage"] == "UNASSESSED"
            and intent["invocationAuthorized"] is False
            and intent["newSkipAuthorized"] is False
            and intent["uploadAuthorized"] is False,
            "ROUTE_BOUNDARY",
        )
        relation = {
            "schema": SCHEMA,
            "state": "NATIVE_METADATA_RELATION",
            "repository": ev["repository"],
            "objectFormat": fmt,
            "head": current["head"],
            "tree": current["tree"],
            "event": name,
            "ref": ev["ref"],
            "run": ev["run"],
            "attempt": 1,
            "eventBefore": ev["before"],
            "comparisonBefore": None if previous is None else previous["head"],
            "comparison": comparison,
            "eventSHA256": route.digest(event_bytes),
            "currentCommitSHA256": route.digest(current_raw["commit"]),
            "currentListingSHA256": route.digest(current_raw["listing"]),
            "currentSizesSHA256": route.digest(current_raw["sizes"]),
            "priorCommitSHA256": None if previous is None else route.digest(before_raw["commit"]),
            "priorListingSHA256": None if previous is None else route.digest(before_raw["listing"]),
            "priorSizesSHA256": None if previous is None else route.digest(before_raw["sizes"]),
            "sourceBytes": len(source_raw),
            "sourceSHA256": route.digest(source_raw),
            "routeIntent": intent,
            "physicalAuthority": "EXTERNAL_PRECONDITION",
            "sourceAuthority": "EXTERNAL_PRECONDITION",
            "actualCoverage": "UNASSESSED",
            "scannerExecution": False,
            "packageExecution": False,
            "invocationAuthorized": False,
            "uploadAuthorized": False,
            "newSkipAuthorized": False,
            "existingMethodRetained": True,
        }
        return relation, source_raw
    except Hold as exc:
        return hold(str(exc)), None
    except (event.Hold, route.Hold, ValueError, TypeError, KeyError, UnicodeError, OverflowError, RecursionError):
        return hold("FIXED_NATIVE_METADATA_REFUSAL"), None
