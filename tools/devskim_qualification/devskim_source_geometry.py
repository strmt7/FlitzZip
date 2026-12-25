"""First-party inert independent source/coordinate profile for pinned DevSkim.
Only exact externally authenticated regular public checkout roster/material.
No filesystem, scanner, network, source text output or report-derived permits.
"""

from __future__ import annotations

import codecs
import hashlib
import json
import re
from bisect import bisect_left
from dataclasses import dataclass

LANGUAGE_BYTES = 5080
LANGUAGE_SHA256 = "8f69858bdb0ea9a80670c26c9a7c43ff5882e06d6efb76a75b0751eec6cc5c69"
LANGUAGE_GIT = "15940a794828d8af3d0993f66e0bdd7aebfbe847"
MAX_SOURCES = 25000
MAX_FILE_BYTES = 128 * 1024 * 1024
MAX_TOTAL_BYTES = 256 * 1024 * 1024
MAX_TEXT_BYTES = 16 * 1024 * 1024
MAX_TEXT_UNITS = 16 * 1024 * 1024
MAX_TOTAL_UNITS = 64 * 1024 * 1024
MAX_SOURCE_LINES = 1_000_000
MAX_TOTAL_LINES = 2_000_000
MAX_RESULTS = 25000


class Held(ValueError):
    """Fixed value-free failure; never interpolate source or report values."""


def need(ok: bool, label: str) -> None:
    if not ok:
        raise Held(label)


def native_blob(raw: bytes, kind: int, native_git=None) -> str:
    need(type(raw) is bytes and type(kind) is int and kind in (40, 64), "native-blob-profile")
    if kind == 40:
        # Exact native SHA1 requires an explicitly qualified actual Git context.
        # Independent source content SHA256 remains separate.
        need(callable(native_git), "native-git-context")
        identity = native_git("blob", raw)
        need(type(identity) is str and re.fullmatch(r"[a-f0-9]{40}", identity) is not None, "native-git-identity")
        return identity
    prefix = b"blob " + str(len(raw)).encode("ascii") + b"\0"
    hasher = hashlib.sha256()
    hasher.update(prefix)
    hasher.update(raw)
    return hasher.hexdigest()


def unique_fields(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "language-json-duplicate")
        out[key] = value
    return out


@dataclass(frozen=True)
class Language:
    name: str
    filenames: tuple[str, ...]
    extensions: tuple[str, ...]


def languages(raw: bytes, native_git) -> tuple[Language, ...]:
    need(
        type(raw) is bytes
        and len(raw) == LANGUAGE_BYTES
        and hashlib.sha256(raw).hexdigest() == LANGUAGE_SHA256
        and native_blob(raw, 40, native_git) == LANGUAGE_GIT,
        "language-source-identity",
    )
    try:
        table = json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=unique_fields)
    except (UnicodeError, RecursionError, ValueError):
        raise Held("language-source-grammar") from None
    need(type(table) is list and len(table) == 53, "language-source-table")
    result = []
    for row in table:
        need(
            type(row) is dict and {"name", "extensions"} <= set(row) <= {"name", "extensions", "file-names"},
            "language-source-fields",
        )
        name, ext, names = row["name"], row["extensions"], row.get("file-names", [])
        need(
            type(name) is str
            and re.fullmatch(r"[A-Za-z0-9 ._+-]{1,64}", name) is not None
            and type(ext) is list
            and type(names) is list,
            "language-source-types",
        )
        for values in (ext, names):
            need(
                len(values) <= 64
                and all(type(value) is str and value and len(value) <= 128 and value.isascii() for value in values),
                "language-source-values",
            )
        result.append(Language(name, tuple(value.lower() for value in names), tuple(value.lower() for value in ext)))
    need(len({row.name for row in result}) == len(result), "language-source-names")
    return tuple(result)


def source_path(path: str) -> bool:
    # Narrow exact ASCII public repository pathname. No percent/URI decoding,
    # normalization, path alias, absolute path, empty/dot or foreign namespace.
    return (
        type(path) is str
        and 0 < len(path) <= 2048
        and re.fullmatch(r"[A-Za-z0-9._/-]+", path) is not None
        and all(part not in ("", ".", "..") for part in path.split("/"))
    )


def _language_for_lowered_file(file: str, table: tuple[Language, ...]) -> str | None:
    at = file.rfind(".")
    extension = file[at:] if 0 <= at < len(file) - 1 else ""
    # Pinned AppInspector whole name first, then first ordered extension.
    for row in table:
        if file in row.filenames:
            return row.name
    if extension:
        for row in table:
            if extension in row.extensions:
                return row.name
    return None


def selected_language(path: str, table: tuple[Language, ...]) -> str | None:
    need(source_path(path), "source-path")
    file = path.rsplit("/", 1)[-1]
    normal = _language_for_lowered_file(file.lower(), table)
    # The producer's ToLower(CurrentCulture) also permits Turkic ASCII I
    # to lower to U+0131. The pinned names/extensions are lowercase ASCII.
    # Refuse the whole profile if the two known projections differ; do not
    # silently drop that path. Actual producer culture/actor is a separate
    # admission requirement.
    if "I" in file:
        turkic = _language_for_lowered_file(file.replace("I", "\u0131").lower(), table)
        need(normal == turkic, "source-language-culture-unstable")
    return normal


@dataclass(frozen=True)
class SourceIdentity:
    path: str
    blob: str


@dataclass(frozen=True)
class Geometry:
    path: str
    blob: str
    language: str
    units: int
    starts: tuple[int, ...]
    ends: tuple[int, ...]

    @property
    def max_line(self) -> int:
        # The producer's EOF clamp deliberately returns ends.Count.
        return len(self.ends)

    @property
    def max_column(self) -> int:
        return max(1, max((end - start for end, start in zip(self.ends[1:], self.starts[1:], strict=True)), default=0))


@dataclass(frozen=True)
class Profile:
    geometries: tuple[Geometry, ...]
    source_roles: int
    permitted_sources: int
    unknown_languages: int
    unsupported_text: int
    # Public aggregation never exports paths, raw bytes or hashes.


def text_utf16(raw: bytes) -> bytes:
    # StreamReader default detects BOM; UTF32 must precede UTF16.
    # Strict decoding is a conservative admitted subset of replacement fallback:
    # malformed recognized input remains unqualified, not silently normalized.
    for bom, encoding in (
        (codecs.BOM_UTF32_LE, "utf-32-le"),
        (codecs.BOM_UTF32_BE, "utf-32-be"),
        (codecs.BOM_UTF8, "utf-8"),
        (codecs.BOM_UTF16_LE, "utf-16-le"),
        (codecs.BOM_UTF16_BE, "utf-16-be"),
    ):
        if raw.startswith(bom):
            return raw[len(bom) :].decode(encoding, "strict").encode("utf-16-le", "strict")
    return raw.decode("utf-8", "strict").encode("utf-16-le", "strict")


def line_geometry(units: bytes, maximum_lines: int) -> tuple[tuple[int, ...], tuple[int, ...]]:
    need(
        type(units) is bytes
        and len(units) % 2 == 0
        and len(units) // 2 <= MAX_TEXT_UNITS
        and type(maximum_lines) is int
        and 2 <= maximum_lines <= MAX_SOURCE_LINES,
        "source-line-budget",
    )
    count = len(units) // 2
    starts, ends = [0, 0], [0]
    # Exact pinned AppInspector TextContainer constructor. Each 0x000A is a
    # UTF16 code unit. The initial/stored EOF sentinel is not a text line.
    for index in range(count):
        if units[index * 2] == 10 and units[index * 2 + 1] == 0:
            need(len(ends) < maximum_lines, "source-line-budget")
            ends.append(index)
            if index + 1 < count:
                starts.append(index + 1)
    if len(ends) < len(starts):
        need(len(ends) < maximum_lines, "source-line-budget")
        ends.append(count - 1)
    need(len(starts) == len(ends) and len(ends) >= 2, "source-line-closure")
    return tuple(starts), tuple(ends)


@dataclass(frozen=True)
class CheckoutPermit:
    # Independently observed exact Git attribute projection for this selected
    # tracked path, not learned from scanner output or a path in a finding.
    path: str
    text: str
    eol: str
    filter: str
    working_tree_encoding: str
    ident: str


def _roster_bodies(roster: tuple[SourceIdentity, ...], bodies: dict[str, bytes], native_git) -> set[str]:
    need(
        type(roster) is tuple
        and 0 < len(roster) <= MAX_SOURCES
        and type(bodies) is dict
        and len(bodies) == len(roster),
        "source-roster-shape",
    )
    names = set()
    for row in roster:
        need(
            type(row) is SourceIdentity
            and source_path(row.path)
            and row.path not in names
            and type(row.blob) is str
            and re.fullmatch(r"[a-f0-9]{40}|[a-f0-9]{64}", row.blob) is not None,
            "source-roster-identity",
        )
        names.add(row.path)
    need(
        all(type(name) is str for name in bodies)
        and set(bodies) == names
        and all(type(raw) is bytes and len(raw) <= MAX_FILE_BYTES for raw in bodies.values())
        and sum(map(len, bodies.values())) <= MAX_TOTAL_BYTES,
        "source-roster-custody",
    )
    for row in roster:
        need(native_blob(bodies[row.path], len(row.blob), native_git) == row.blob, "source-native-identity")
    return names


def _profile_views(
    roster: tuple[SourceIdentity, ...], bodies: dict[str, bytes], table: tuple[Language, ...]
) -> Profile:
    entries = []
    unknown = unsupported = total_units = total_lines = 0
    for row in roster:
        raw = bodies[row.path]
        language = selected_language(row.path, table)
        if language is None:
            unknown += 1
            continue
        if len(raw) > MAX_TEXT_BYTES:
            unsupported += 1
            continue
        try:
            units = text_utf16(raw)
        except UnicodeError:
            unsupported += 1
            continue
        if len(units) // 2 > MAX_TEXT_UNITS:
            unsupported += 1
            continue
        total_units += len(units) // 2
        need(total_units <= MAX_TOTAL_UNITS and MAX_TOTAL_LINES - total_lines >= 2, "aggregate-source-geometry")
        limit = min(MAX_SOURCE_LINES, MAX_TOTAL_LINES - total_lines)
        starts, ends = line_geometry(units, limit)
        total_lines += len(ends)
        entries.append(Geometry(row.path, row.blob, language, len(units) // 2, starts, ends))
    need(len(entries) + unknown + unsupported == len(roster), "source-role-conservation")
    return Profile(tuple(entries), len(roster), len(entries), unknown, unsupported)


def build_profile(
    roster: tuple[SourceIdentity, ...], bodies: dict[str, bytes], language_raw: bytes, native_git
) -> Profile:
    # Canonical-only source geometry with actual native identity context.
    table = languages(language_raw, native_git)
    _roster_bodies(roster, bodies, native_git)
    return _profile_views(roster, bodies, table)


def build_checkout_profile(
    roster: tuple[SourceIdentity, ...],
    canonical: dict[str, bytes],
    worktree: dict[str, bytes],
    attributes: tuple[CheckoutPermit, ...],
    language_raw: bytes,
    native_git,
) -> Profile:
    # The scanner sees actual checkout text, not the canonical repository
    # blob. Authenticate canonical bytes first and preserve their identities
    # in the returned geometry. Only the exact observed scanner-view body
    # is used for offsets. The actual held pre/post worktree, Git index and
    # clean conversion identity are separate outer actor requirements.
    table = languages(language_raw, native_git)
    names = _roster_bodies(roster, canonical, native_git)
    need(
        type(worktree) is dict
        and all(type(name) is str for name in worktree)
        and set(worktree) == names
        and all(type(raw) is bytes and len(raw) <= MAX_FILE_BYTES for raw in worktree.values())
        and sum(map(len, worktree.values())) <= MAX_TOTAL_BYTES,
        "checkout-roster",
    )
    need(type(attributes) is tuple and len(attributes) == len(roster), "checkout-attributes")
    seen = set()
    for permit in attributes:
        need(
            type(permit) is CheckoutPermit
            and type(permit.path) is str
            and permit.path in names
            and permit.path not in seen
            and all(
                type(value) is str
                for value in (permit.text, permit.eol, permit.filter, permit.working_tree_encoding, permit.ident)
            )
            and permit.text in ("set", "auto", "unset")
            and permit.eol in ("lf", "crlf")
            and permit.filter == permit.working_tree_encoding == permit.ident == "unspecified",
            "checkout-attribute",
        )
        seen.add(permit.path)
        before, actual = canonical[permit.path], worktree[permit.path]
        if before == actual:
            continue
        need(permit.eol == "crlf" and permit.text in ("set", "auto") and b"\0" not in before, "checkout-conversion")
        # Narrow stock text conversion only; a bare CR, UTF16/other encoding,
        # external clean/smudge filter or any unrelated byte edit holds.
        lf = before.replace(b"\r\n", b"\n")
        need(
            b"\r" not in lf and len(lf) + lf.count(b"\n") <= MAX_FILE_BYTES and actual == lf.replace(b"\n", b"\r\n"),
            "checkout-conversion",
        )
    need(seen == names, "checkout-attribute-conservation")
    return _profile_views(roster, worktree, table)


def location(geometry: Geometry, index: int) -> tuple[int, int]:
    # Exact source semantics, including zero-based column and EOF clamp.
    need(type(geometry) is Geometry and type(index) is int and 0 <= index <= geometry.units, "source-offset")
    i = bisect_left(geometry.ends, index, 1)
    if i < len(geometry.ends):
        return i, index - geometry.starts[i]
    need(index > geometry.ends[-1], "source-location-closure")
    return len(geometry.ends), geometry.ends[-1] - geometry.starts[-1]


def validate_results(report: dict, profile: Profile) -> dict:
    """Independent exact per-result source extent/coordinate consistency only.

    The caller already parsed exact bounded normalized SARIF and independently
    held profile. Never adapt path/language/source line bounds from report.
    No report fields returned except fixed counts; no output, mutation or upload.
    """
    need(
        type(profile) is Profile
        and type(report) is dict
        and type(report.get("runs")) is list
        and len(report["runs"]) == 1,
        "coordinate-run-profile",
    )
    run = report["runs"][0]
    need(
        type(run) is dict
        and type(run.get("columnKind")) is str
        and run["columnKind"] == "utf16CodeUnits"
        and type(run.get("results", [])) is list
        and len(run.get("results", [])) <= MAX_RESULTS,
        "coordinate-run-profile",
    )
    need(
        type(profile.geometries) is tuple
        and len(profile.geometries) <= MAX_SOURCES
        and all(type(row) is Geometry and source_path(row.path) for row in profile.geometries)
        and all(
            type(value) is int and 0 <= value <= MAX_SOURCES
            for value in (
                profile.source_roles,
                profile.permitted_sources,
                profile.unknown_languages,
                profile.unsupported_text,
            )
        )
        and profile.permitted_sources + profile.unknown_languages + profile.unsupported_text == profile.source_roles,
        "coordinate-source-profile",
    )
    by_path = {row.path: row for row in profile.geometries}
    need(
        len(by_path) == profile.permitted_sources and len(profile.geometries) == profile.permitted_sources,
        "coordinate-source-profile",
    )
    rows = run.get("results", [])
    for row in rows:
        need(
            type(row) is dict and type(row.get("locations")) is list and len(row["locations"]) == 1,
            "coordinate-location-count",
        )
        location_object = row["locations"][0]
        need(
            type(location_object) is dict and set(location_object) == {"physicalLocation"}, "coordinate-location-shape"
        )
        physical = location_object["physicalLocation"]
        need(type(physical) is dict and set(physical) == {"artifactLocation", "region"}, "coordinate-physical-shape")
        artifact = physical["artifactLocation"]
        need(
            type(artifact) is dict
            and set(artifact) == {"uri"}
            and type(artifact["uri"]) is str
            and artifact["uri"] in by_path,
            "coordinate-unqualified-source",
        )
        geometry = by_path[artifact["uri"]]
        region = physical["region"]
        need(
            type(region) is dict
            and {"startLine", "endLine", "charOffset", "charLength", "sourceLanguage"}
            <= set(region)
            <= {"startLine", "endLine", "startColumn", "endColumn", "charOffset", "charLength", "sourceLanguage"},
            "coordinate-region-shape",
        )
        need(
            type(region["sourceLanguage"]) is str and region["sourceLanguage"] == geometry.language,
            "coordinate-language",
        )
        need(all(type(region[key]) is int for key in set(region) - {"sourceLanguage"}), "coordinate-exact-integer")
        offset, length = region["charOffset"], region["charLength"]
        need(0 <= offset < geometry.units and 0 < length <= geometry.units - offset, "coordinate-extent")
        first, start = location(geometry, offset)
        last, end = location(geometry, offset + length)
        # Exact SDK omits default zero columns; the writer does not add one.
        need(first > 0 and last >= first and start >= 0 and end >= 0, "coordinate-producer-domain")
        expected = {
            "startLine": first,
            "endLine": last,
            "charOffset": offset,
            "charLength": length,
            "sourceLanguage": geometry.language,
        }
        if start:
            expected["startColumn"] = start
        if end:
            expected["endColumn"] = end
        need(region == expected, "coordinate-source-mismatch")
    return {
        "selected_public_roles": profile.source_roles,
        "permitted_public_roles": profile.permitted_sources,
        "unknown_language_roles": profile.unknown_languages,
        "unsupported_text_roles": profile.unsupported_text,
        "exact_coordinate_rows": len(rows),
        "coverage": "unassessed",
        "partition_authorized": False,
    }
