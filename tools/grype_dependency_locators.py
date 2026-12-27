"""Bounded private Grype SARIF dependency-locator observation; never exports report text."""

from __future__ import annotations

import errno
import hashlib
import json
import os
import re
import stat
from pathlib import Path

MAX_REPORT = 16 * 1024 * 1024
MAX_RESULTS = 4096
MAX_LOCATORS = 64
MAX_TEXT = 1024 * 1024
REPORT = "grype-results.sarif"
SCHEMA = "https://docs.oasis-open.org/sarif/sarif/v2.1.0/errata01/os/schemas/sarif-schema-2.1.0.json"
VERSION = "0.122.1"
REPOSITORY = "strmt7/FlitzZip"
OUTCOMES = frozenset(("success", "failure"))
ADVISORY_RULE = re.compile(
    r"(?P<advisory>CVE-[0-9]{4}-[0-9]{4,12}|GHSA-[23456789cfghjmpqrvwx]{4}-"
    r"[23456789cfghjmpqrvwx]{4}-[23456789cfghjmpqrvwx]{4})-[A-Za-z0-9._+@:/-]{1,256}"
)
# Exact public tracked dependency roles of the current ZIP source, not a scan filter.
# A different report path holds this observation; the authentic scanner/SARIF remain unchanged.
MANIFESTS = frozenset(
    (
        ".github/requirements/requirements-contracts.in",
        ".github/requirements/requirements-contracts.txt",
        ".github/requirements/requirements-gvm-tools-linux.in",
        ".github/requirements/requirements-gvm-tools-linux.txt",
        ".github/requirements/requirements-lint-windows.in",
        ".github/requirements/requirements-lint-windows.txt",
        ".github/requirements/requirements-semgrep-linux.in",
        ".github/requirements/requirements-semgrep-linux.txt",
        ".github/requirements/requirements-zizmor-linux.in",
        ".github/requirements/requirements-zizmor-linux.txt",
        "third_party/upstream/crawl4ai/0.9.7/requirements.in",
        "tools/requirements/crawl4ai.in",
        "tools/requirements/crawl4ai.txt",
        "tools/requirements/python-build.txt",
        "tools/requirements/requirements-cocoindex-code.in",
        "tools/requirements/requirements-cocoindex-code.txt",
    )
)
VENDOR_ROOTS = frozenset(
    (
        "third_party/bzip2",
        "third_party/lhasa",
        "third_party/lz4",
        "third_party/lzma_sdk",
        "third_party/miniz",
        "third_party/wimlib",
        "third_party/xz_embedded",
        "third_party/zstd",
    )
)
# Exact public archive outer roles from the current official Git tree; these
# are finite diagnostic classes only, not admitted locator paths.
ARCHIVE_ROLE_PATHS = (
    "third_party/upstream/bzip2/1.0.8/bzip2-1.0.8.tar.gz",
    "third_party/upstream/crawl4ai/0.9.4/crawl4ai-0.9.4.tar.gz",
    "third_party/upstream/lhasa/0.5.0/lhasa-0.5.0.tar.gz",
    "third_party/upstream/lhasa/0.6.0/lhasa-0.6.0.tar.gz",
    "third_party/upstream/lz4/1.10.0/lz4-1.10.0.tar.gz",
    "third_party/upstream/lz4/1.11.0/lz4-1.11.0.tar.gz",
    "third_party/upstream/lz4/1.11.1/lz4-1.11.1.tar.gz",
    "third_party/upstream/lzma-sdk/26.01/lzma2601.7z",
    "third_party/upstream/lzma-sdk/26.03/lzma2603.7z",
    "third_party/upstream/lzma-sdk/26.05/lzma2605.7z",
    "third_party/upstream/lzma-sdk/26.06/lzma2606.7z",
    "third_party/upstream/miniz/3.1.1/miniz-3.1.1-source.zip",
    "third_party/upstream/miniz/3.1.2/miniz-3.1.2-source.zip",
    "third_party/upstream/nltk/1bd574cfd4e3bca82c6b145d9271a646df410707/nltk-source.zip",
    "third_party/upstream/wimlib/1.14.5/wimlib-1.14.5-windows-x86_64-bin.zip",
    "third_party/upstream/wimlib/1.14.5/wimlib-1.14.5.tar.gz",
    "third_party/upstream/xz-embedded/ae63ae3a36ed01724674e8f3d750dc47bf125410/xz-embedded-ae63ae3a36ed01724674e8f3d750dc47bf125410.zip",
    "third_party/upstream/zstd/v1.5.7/zstd-v1.5.7-win64.zip",
    "third_party/upstream/zstd/v1.5.7/zstd-v1.5.7.zip",
)
DIRECT_ROLE_PATHS = tuple(sorted(MANIFESTS | VENDOR_ROOTS))
# Syft v1.57.2 directory resolver emits a chroot-rooted access path.
# Only this measured exact alias is conditionally eligible. The authoritative
# tracked LF blob is b0241b0430784073a97fb5f03e07d21a05f09c2f; the second extent/hash
# is the deterministic CRLF checkout of exactly that same public source.
OBSERVED_ALIAS_ROLE = ".github/requirements/requirements-semgrep-linux.txt"
OBSERVED_ALIAS_URI = "/" + OBSERVED_ALIAS_ROLE
OBSERVED_ALIAS_NATIVE = "b0241b0430784073a97fb5f03e07d21a05f09c2f"
OBSERVED_ALIAS_BODIES = {
    80779: "f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49",
    81781: "aea8b681e66298fb64081587cccb7d866eb5d320c5dc96b5616602444895d3ab",
}
ROLE_PATH_REASONS = frozenset(
    (
        "ROLE_PATH_MALFORMED",
        "ROLE_PATH_ABSOLUTE_OTHER",
        "ROLE_PATH_ARCHIVE_MALFORMED",
        "ROLE_PATH_ARCHIVE_OTHER",
        "ROLE_PATH_REQUIREMENTS_OTHER",
        "ROLE_PATH_VENDOR_OTHER",
        "ROLE_PATH_OTHER",
        *(f"ROLE_PATH_LEADING_SLASH_DIRECT_{ordinal}" for ordinal in range(len(DIRECT_ROLE_PATHS))),
        *(
            f"ROLE_PATH_ARCHIVE_{prefix}_{kind}_{ordinal}"
            for prefix in ("RELATIVE", "LEADING_SLASH")
            for kind in ("DIRECT", "MEMBER")
            for ordinal in range(len(ARCHIVE_ROLE_PATHS))
        ),
    )
)
REASONS = frozenset(
    (
        "EVENT",
        "OUTCOME",
        "ROOT",
        "REPORT_ABSENT",
        "REPORT_FILE",
        "REPORT_EXTENT",
        "REPORT_DEPTH",
        "REPORT_SHAPE",
        "REPORT_REPEAT",
        "SCHEMA",
        "DRIVER",
        "COUNT",
        "RULE",
        "RESULT",
        "LOCATION",
        "ROLE_PATH",
        "ROLE_METADATA",
        "ROLE_BODY",
        "PLACEHOLDER_REGION",
        "RULE_RESULT_JOIN",
        "LOCATOR_CAP",
        "CLOSE",
        "UNCLASSIFIED",
        "NO_ROWS",
        "DEPENDENCY_LOCATORS_OBSERVED",
        *ROLE_PATH_REASONS,
    )
)


class Refusal(ValueError):
    def __init__(self, reason: str) -> None:
        self.reason = reason if reason in REASONS else "UNCLASSIFIED"
        super().__init__(self.reason)


def need(ok: bool, reason: str) -> None:
    if not ok:
        raise Refusal(reason)


def bound_json(raw: bytes) -> None:
    need(type(raw) is bytes and 0 < len(raw) <= MAX_REPORT, "REPORT_EXTENT")
    depth = 0
    quoted = escaped = False
    for value in raw:
        if quoted:
            if escaped:
                escaped = False
            elif value == 92:
                escaped = True
            elif value == 34:
                quoted = False
        elif value == 34:
            quoted = True
        elif value in (91, 123):
            depth += 1
            need(depth <= 12, "REPORT_DEPTH")
        elif value in (93, 125):
            depth -= 1
            need(depth >= 0, "REPORT_DEPTH")
    need(depth == 0 and not quoted and not escaped, "REPORT_DEPTH")


def private_pairs(pairs: list[tuple[str, object]]) -> dict[str, object]:
    need(len(pairs) <= 64, "REPORT_SHAPE")
    out = {}
    for key, value in pairs:
        need(key not in out, "REPORT_SHAPE")
        out[key] = value
    return out


def reject_constant(_value: str) -> object:
    raise Refusal("REPORT_SHAPE")


def exact_fields(value: object, required: tuple[str, ...], optional: tuple[str, ...] = ()) -> dict:
    need(type(value) is dict and set(required) <= value.keys() <= set(required) | set(optional), "REPORT_SHAPE")
    return value


def private_text(value: object) -> None:
    need(type(value) is str and len(value) <= MAX_TEXT, "REPORT_SHAPE")


def report_body(raw: bytes) -> tuple[list, list]:
    """Admit the exact directory presenter transport; all private strings remain local."""
    bound_json(raw)
    try:
        value = json.loads(raw.decode("utf-8"), object_pairs_hook=private_pairs, parse_constant=reject_constant)
    except (ValueError, RecursionError, OverflowError):
        raise Refusal("REPORT_SHAPE") from None
    report = exact_fields(value, ("version", "$schema", "runs"))
    need(report["version"] == "2.1.0" and report["$schema"] == SCHEMA, "SCHEMA")
    need(type(report["runs"]) is list and len(report["runs"]) == 1, "REPORT_SHAPE")
    run = exact_fields(report["runs"][0], ("tool", "results"))
    tool = exact_fields(run["tool"], ("driver",))
    driver = exact_fields(tool["driver"], ("name", "version", "informationUri"), ("rules",))
    need(
        driver["name"] == "grype"
        and driver["version"] == VERSION
        and driver["informationUri"] == "https://github.com/anchore/grype",
        "DRIVER",
    )
    results = run["results"]
    rules = driver.get("rules", [])
    need(
        type(results) is list and type(rules) is list and 0 <= len(rules) <= len(results) <= MAX_RESULTS,
        "COUNT",
    )
    return rules, results


def advisory(rule: object) -> str:
    need(type(rule) is str and len(rule) <= 512, "RULE")
    match = ADVISORY_RULE.fullmatch(rule)
    need(match is not None, "RULE")
    return match.group("advisory")


def private_rule(rule: object) -> str:
    row = exact_fields(
        rule,
        ("id", "name", "shortDescription", "fullDescription", "helpUri", "help", "properties"),
    )
    advisory(row["id"])
    private_text(row["name"])
    private_text(row["helpUri"])
    for key in ("shortDescription", "fullDescription"):
        private_text(exact_fields(row[key], ("text",))["text"])
    help_value = exact_fields(row["help"], ("text", "markdown"))
    private_text(help_value["text"])
    private_text(help_value["markdown"])
    props = exact_fields(row["properties"], ("security-severity",), ("purls",))
    need(
        type(props["security-severity"]) is str
        and re.fullmatch(r"(?:[0-9]\.[0-9]|10\.0)", props["security-severity"]) is not None,
        "RULE",
    )
    if "purls" in props:
        need(type(props["purls"]) is list and len(props["purls"]) == 1, "RULE")
        private_text(props["purls"][0])
    return row["id"]


def role_path_refusal(value: str) -> str:
    """Finite private path diagnosis; never admit or emit an unrecognized path."""
    if not value.isascii() or any(ord(char) < 32 or ord(char) == 127 for char in value):
        return "ROLE_PATH_MALFORMED"
    leading = value.startswith("/")
    candidate = value[1:] if leading else value
    if leading and candidate in DIRECT_ROLE_PATHS:
        return f"ROLE_PATH_LEADING_SLASH_DIRECT_{DIRECT_ROLE_PATHS.index(candidate)}"
    levels = candidate.split("!/")
    if not 1 <= len(levels) <= 8 or any(
        not level
        or any(
            part in ("", ".", "..") or re.fullmatch(r"[A-Za-z0-9._+@() -]{1,128}", part) is None
            for part in level.split("/")
        )
        for level in levels
    ):
        return "ROLE_PATH_ARCHIVE_MALFORMED" if len(levels) > 1 else "ROLE_PATH_MALFORMED"
    outer = levels[0]
    if outer in ARCHIVE_ROLE_PATHS:
        ordinal = ARCHIVE_ROLE_PATHS.index(outer)
        prefix = "LEADING_SLASH" if leading else "RELATIVE"
        kind = "MEMBER" if len(levels) > 1 else "DIRECT"
        return f"ROLE_PATH_ARCHIVE_{prefix}_{kind}_{ordinal}"
    if len(levels) > 1:
        return "ROLE_PATH_ARCHIVE_OTHER"
    if leading:
        return "ROLE_PATH_ABSOLUTE_OTHER"
    if candidate.startswith((".github/requirements/", "tools/requirements/")):
        return "ROLE_PATH_REQUIREMENTS_OTHER"
    if candidate.startswith("third_party/"):
        return "ROLE_PATH_VENDOR_OTHER"
    return "ROLE_PATH_OTHER"


def role_path(uri: object, root: Path, *, observed_alias: bool = False) -> str:
    need(type(uri) is str and 0 < len(uri) <= 1024, "ROLE_PATH")
    need(root.is_absolute(), "ROOT")
    if observed_alias and uri == OBSERVED_ALIAS_URI:
        return OBSERVED_ALIAS_ROLE
    value = uri
    prefix = str(root) + "/"
    if value.startswith(prefix):
        value = value[len(prefix) :]
    elif value.startswith("./"):
        value = value[2:]
    if value not in MANIFESTS and value not in VENDOR_ROOTS:
        raise Refusal(role_path_refusal(value))
    return value


def project_rows(rules: list, results: list, root: Path, *, observed_alias: bool = False) -> list[dict]:
    need(len(results) <= MAX_LOCATORS, "LOCATOR_CAP")
    rule_ids = set()
    for rule in rules:
        rule_id = private_rule(rule)
        need(rule_id not in rule_ids, "RULE_RESULT_JOIN")
        rule_ids.add(rule_id)
    used = set()
    rows = []
    for result in results:
        row = exact_fields(result, ("ruleId", "level", "message", "locations", "partialFingerprints"))
        value = advisory(row["ruleId"])
        need(row["ruleId"] in rule_ids, "RULE_RESULT_JOIN")
        used.add(row["ruleId"])
        need(row["level"] in ("note", "warning", "error"), "RESULT")
        private_text(exact_fields(row["message"], ("text",))["text"])
        fingerprints = exact_fields(row["partialFingerprints"], ("primaryLocationLineHash",))
        digest = fingerprints["primaryLocationLineHash"]
        need(type(digest) is str and re.fullmatch(r"[a-f0-9]{64}:1", digest) is not None, "RESULT")
        need(type(row["locations"]) is list and len(row["locations"]) == 1, "LOCATION")
        location = exact_fields(row["locations"][0], ("physicalLocation",))
        physical = exact_fields(location["physicalLocation"], ("artifactLocation", "region"))
        artifact = exact_fields(physical["artifactLocation"], ("uri",))
        relative = role_path(artifact["uri"], root, observed_alias=observed_alias)
        region = exact_fields(physical["region"], ("startLine", "startColumn", "endLine", "endColumn"))
        # Grype v0.122.1 intentionally supplies 1/1/1/1 when no source line is known.
        need(all(type(x) is int and x == 1 for x in region.values()), "PLACEHOLDER_REGION")
        rows.append({"advisory": value, "path": relative, "line": 1})
    need(used == rule_ids and len(rows) == len(results), "RULE_RESULT_JOIN")
    return rows


def mark(row: os.stat_result) -> tuple[int, ...]:
    return (
        row.st_dev,
        row.st_ino,
        row.st_mode,
        row.st_uid,
        row.st_gid,
        row.st_nlink,
        row.st_size,
        row.st_mtime_ns,
        row.st_ctime_ns,
    )


def role_metadata(root: Path, relative: str) -> tuple:
    need(relative in MANIFESTS or relative in VENDOR_ROOTS, "ROLE_PATH")
    current = root
    stamps = []
    components = relative.split("/")
    for index, name in enumerate(components):
        current = current / name
        row = current.lstat()
        is_directory = index + 1 < len(components) or relative in VENDOR_ROOTS
        need(
            (stat.S_ISDIR(row.st_mode) if is_directory else stat.S_ISREG(row.st_mode) and row.st_nlink == 1)
            and row.st_uid == os.geteuid()
            and not row.st_mode & 0o022
            and current.resolve(strict=True) == current,
            "ROLE_METADATA",
        )
        stamps.append(mark(row))
    return tuple(stamps)


def read_exact(fd: int, extent: int, *, reason: str = "REPORT_REPEAT") -> bytes:
    parts = []
    remaining = extent
    while remaining:
        part = os.read(fd, min(65536, remaining))
        need(0 < len(part) <= remaining, reason)
        parts.append(part)
        remaining -= len(part)
    need(os.read(fd, 1) == b"", reason)
    return b"".join(parts)


def observed_alias_body(fd: int, stamp: tuple[int, ...]) -> bytes:
    need(mark(os.fstat(fd)) == stamp, "ROLE_METADATA")
    extent = stamp[6]
    need(extent in OBSERVED_ALIAS_BODIES, "ROLE_BODY")
    raw = read_exact(fd, extent, reason="ROLE_BODY")
    need(hashlib.sha256(raw).hexdigest() == OBSERVED_ALIAS_BODIES[extent], "ROLE_BODY")
    need(mark(os.fstat(fd)) == stamp, "ROLE_METADATA")
    return raw


def close_known(fd: int) -> bool:
    try:
        os.close(fd)
    except OSError:
        return False
    try:
        os.fstat(fd)
    except OSError as exc:
        return exc.errno == errno.EBADF
    return False


def receipt(outcome: object, state: str, reason: str, count: int | None, rows: list, known_close: bool) -> dict:
    return {
        "scannerOutcome": outcome if type(outcome) is str and outcome in OUTCOMES else "UNASSESSED",
        "scannerOutcomePreserved": True,
        "state": state,
        "reason": reason if reason in REASONS else "UNCLASSIFIED",
        "reportedCount": count,
        "rows": rows,
        "regionScope": "GRYPE_PRESENTER_LINE_PLACEHOLDER_ONLY",
        "coverage": "UNASSESSED",
        "knownLocalClose": known_close,
    }


def observe(root: Path, outcome: str) -> dict:
    owners = [None, None, None]
    rows = []
    count = None
    state, reason = "HOLD", "UNCLASSIFIED"
    known_close = True
    try:
        need(type(outcome) is str and outcome in OUTCOMES, "OUTCOME")
        need(root.is_absolute() and root.resolve(strict=True) == root, "ROOT")
        root_row = root.lstat()
        need(
            stat.S_ISDIR(root_row.st_mode) and root_row.st_uid == os.geteuid() and not root_row.st_mode & 0o022, "ROOT"
        )
        root_mark = mark(root_row)
        owners[0] = os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW)
        root_fd = owners[0]
        need(mark(os.fstat(root_fd)) == root_mark, "ROOT")
        try:
            row = os.stat(REPORT, dir_fd=root_fd, follow_symlinks=False)
        except FileNotFoundError:
            raise Refusal("REPORT_ABSENT") from None
        need(
            stat.S_ISREG(row.st_mode) and row.st_uid == os.geteuid() and row.st_nlink == 1 and not row.st_mode & 0o7022,
            "REPORT_FILE",
        )
        need(0 < row.st_size <= MAX_REPORT, "REPORT_EXTENT")
        stamp = mark(row)
        owners[1] = os.open(REPORT, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=root_fd)
        fd = owners[1]
        need(mark(os.fstat(fd)) == stamp, "REPORT_REPEAT")
        raw = read_exact(fd, row.st_size)
        rules, results = report_body(raw)
        count = len(results)
        rows = project_rows(rules, results, root, observed_alias=True)
        hydrated = {path: role_metadata(root, path) for path in sorted({item["path"] for item in rows})}
        alias_present = any(
            result["locations"][0]["physicalLocation"]["artifactLocation"]["uri"] == OBSERVED_ALIAS_URI
            for result in results
        )
        if alias_present:
            alias_stamp = hydrated[OBSERVED_ALIAS_ROLE][-1]
            owners[2] = os.open(
                OBSERVED_ALIAS_ROLE,
                os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK,
                dir_fd=root_fd,
            )
            alias_fd = owners[2]
            alias_raw = observed_alias_body(alias_fd, alias_stamp)
            need(role_metadata(root, OBSERVED_ALIAS_ROLE) == hydrated[OBSERVED_ALIAS_ROLE], "ROLE_METADATA")
        os.lseek(fd, 0, os.SEEK_SET)
        need(
            read_exact(fd, row.st_size) == raw
            and mark(os.fstat(fd)) == stamp == mark(os.stat(REPORT, dir_fd=root_fd, follow_symlinks=False)),
            "REPORT_REPEAT",
        )
        if alias_present:
            os.lseek(alias_fd, 0, os.SEEK_SET)
            need(observed_alias_body(alias_fd, alias_stamp) == alias_raw, "ROLE_BODY")
        need(mark(os.fstat(root_fd)) == root_mark == mark(root.lstat()), "ROOT")
        need(all(role_metadata(root, path) == value for path, value in hydrated.items()), "ROLE_METADATA")
        state = "LOCATORS_OBSERVED" if rows else "NO_ROWS"
        reason = "DEPENDENCY_LOCATORS_OBSERVED" if rows else "NO_ROWS"
    except Refusal as exc:
        reason = exc.reason
        rows = []
    except (OSError, ValueError, RecursionError, OverflowError, TypeError, IndexError):
        rows = []
    finally:
        for slot in (2, 1, 0):
            fd = owners[slot]
            owners[slot] = None
            if fd is not None:
                try:
                    known_close = close_known(fd) and known_close
                except Exception:
                    known_close = False
        if not known_close:
            state, reason, rows = "HOLD", "CLOSE", []
    return receipt(outcome, state, reason, count, rows, known_close)


def main() -> int:
    outcome = os.environ.get("GRYPE_SCAN_OUTCOME")
    try:
        root = Path(os.environ.get("GITHUB_WORKSPACE", ""))
        need(
            os.environ.get("GITHUB_REPOSITORY") == REPOSITORY
            and os.environ.get("GITHUB_REF") == "refs/heads/main"
            and re.fullmatch(r"[a-f0-9]{40}", os.environ.get("GITHUB_SHA", "")) is not None,
            "EVENT",
        )
    except Refusal as exc:
        result = receipt(outcome, "HOLD", exc.reason, None, [], True)
    except Exception:
        result = receipt(outcome, "HOLD", "UNCLASSIFIED", None, [], False)
    else:
        try:
            result = observe(root, outcome)
        except Exception:
            result = receipt(outcome, "HOLD", "UNCLASSIFIED", None, [], False)
    print(
        "GRYPE_DEPENDENCY_LOCATOR_OBSERVATION "
        + json.dumps(result, sort_keys=True, separators=(",", ":"), ensure_ascii=True)
    )
    # Receipt emission is not a scanner status, and never replaces the earlier action outcome.
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
