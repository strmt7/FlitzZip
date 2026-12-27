"""Bounded private Gitleaks report presence/count observation, not a scan gate.

The existing scanner and its exit remain unchanged. No report body, path, digest,
finding field, credential, match, or raw exception is ever emitted. A nonzero
scanner result with a report can still be a partial scan. No completeness or
secret validity claim is derived from this metadata.
"""

import errno
import json
import math
import os
import re
import stat
import sys
from pathlib import Path

MAX_REPORT = 16 * 1024 * 1024
MAX_FINDINGS = 10000
MAX_FIELDS = 128
REPORTS = {"git": "gitleaks-git.json", "dir": "gitleaks-dir.json"}
REASONS = frozenset(
    {
        "LANE",
        "ROOT",
        "PARENT",
        "PREEXISTING_REPORT",
        "PRECHECK",
        "REPORT_ABSENT",
        "REPORT_FILE",
        "REPORT_EXTENT",
        "REPORT_SHAPE",
        "REPORT_DEPTH",
        "REPORT_REDACTION",
        "NATIVE_WIDTH",
        "REPORT_REPEAT",
        "CLOSE",
        "SCANNER_RC",
        "UNCLASSIFIED",
    }
)


class Refusal(ValueError):
    def __init__(self, code: str) -> None:
        super().__init__(code if code in REASONS else "UNCLASSIFIED")
        self.code = code if code in REASONS else "UNCLASSIFIED"


def need(ok: bool, code: str) -> None:
    if not ok:
        raise Refusal(code)


def strict_pairs(pairs: list[tuple[str, object]]) -> dict[str, object]:
    need(len(pairs) <= MAX_FIELDS, "REPORT_SHAPE")
    out: dict[str, object] = {}
    for key, value in pairs:
        need(key not in out, "REPORT_SHAPE")
        out[key] = value
    return out


def reject_constant(_value: str) -> object:
    raise Refusal("REPORT_SHAPE")


def bound_json(raw: bytes) -> None:
    """Bound nesting before JSON allocation; JSON grammar itself remains parser-owned."""
    need(type(raw) is bytes and 0 < len(raw) <= MAX_REPORT, "REPORT_EXTENT")
    depth = 0
    quoted = escaped = False
    for char in raw:
        if quoted:
            if escaped:
                escaped = False
            elif char == 92:
                escaped = True
            elif char == 34:
                quoted = False
        elif char == 34:
            quoted = True
        elif char in (91, 123):
            depth += 1
            need(depth <= 12, "REPORT_DEPTH")
        elif char in (93, 125):
            depth -= 1
            need(depth >= 0, "REPORT_DEPTH")
    need(depth == 0 and not quoted and not escaped, "REPORT_DEPTH")


REQUIRED_FINDING = frozenset(
    {
        "RuleID",
        "Description",
        "StartLine",
        "EndLine",
        "StartColumn",
        "EndColumn",
        "Match",
        "Secret",
        "File",
        "SymlinkFile",
        "Commit",
        "Entropy",
        "Author",
        "Email",
        "Date",
        "Message",
        "Tags",
        "Fingerprint",
    }
)
OPTIONAL_FINDING = frozenset({"Link", "Fragment"})
COORDINATES = frozenset({"StartLine", "EndLine", "StartColumn", "EndColumn"})


def report_count(lane: str, raw: bytes) -> int:
    """Inspect private report only; emit solely count, never hash or export report values."""
    need(type(lane) is str and lane in REPORTS, "LANE")
    bound_json(raw)
    try:
        report = json.loads(raw.decode("utf-8"), object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    except (ValueError, RecursionError, OverflowError):
        raise Refusal("REPORT_SHAPE") from None
    if report is None:  # Go nil slice encoding; actual zero-exit and custody separately required.
        return 0
    need(type(report) is list and len(report) <= MAX_FINDINGS, "REPORT_SHAPE")
    for row in report:
        need(
            type(row) is dict and row.keys() >= REQUIRED_FINDING and row.keys() <= REQUIRED_FINDING | OPTIONAL_FINDING,
            "REPORT_SHAPE",
        )
        strings = REQUIRED_FINDING - COORDINATES - {"Tags", "Entropy"}
        need(all(type(row[k]) is str and len(row[k]) <= 1048576 for k in strings), "REPORT_SHAPE")
        need(row["Secret"] == "REDACTED", "REPORT_REDACTION")
        for key in COORDINATES:
            need(type(row[key]) is int and 0 <= row[key] <= 2147483647, "REPORT_SHAPE")
        need(row["StartLine"] <= row["EndLine"], "REPORT_SHAPE")
        entropy = row["Entropy"]
        need(type(entropy) in (int, float) and abs(entropy) <= 100 and math.isfinite(entropy), "REPORT_SHAPE")
        tags = row["Tags"]
        need(
            tags is None
            or (
                type(tags) is list and len(tags) <= MAX_FIELDS and all(type(x) is str and len(x) <= 4096 for x in tags)
            ),
            "REPORT_SHAPE",
        )
        if lane == "git":
            need(re.fullmatch(r"[0-9a-f]{40}", row["Commit"]), "NATIVE_WIDTH")
        else:
            need(row["Commit"] == "", "NATIVE_WIDTH")
        if "Link" in row:
            need(type(row["Link"]) is str and len(row["Link"]) <= 1048576, "REPORT_SHAPE")
        if "Fragment" in row:
            need(type(row["Fragment"]) is dict, "REPORT_SHAPE")
    return len(report)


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


def closed(fd: int) -> bool:
    try:
        os.fstat(fd)
    except OSError as exc:
        return exc.errno == errno.EBADF
    return False


def directory_ok(row: os.stat_result) -> bool:
    return stat.S_ISDIR(row.st_mode) and row.st_uid == os.geteuid() and not row.st_mode & 0o022


class Directories:
    """Own only three same-call directory descriptors; never follows links."""

    def __init__(self, root: Path) -> None:
        self.root = root
        self.fds: list[int] = []
        self.rows: list[tuple[int, ...]] = []

    def release(self) -> None:
        okay = True
        for fd in reversed(self.fds):
            try:
                os.close(fd)
                okay = closed(fd) and okay
            except OSError:
                okay = False
        self.fds.clear()
        need(okay, "CLOSE")

    def __enter__(self):
        try:
            need(type(self.root) is type(Path()) and self.root.is_absolute(), "ROOT")
            need(self.root.resolve(strict=True) == self.root, "ROOT")
            flags = os.O_RDONLY | os.O_DIRECTORY | os.O_CLOEXEC | os.O_NOFOLLOW
            for index, name in enumerate((self.root, "reports", "secrets")):
                args = {} if index == 0 else {"dir_fd": self.fds[-1]}
                row = os.stat(name, follow_symlinks=False, **args)
                need(directory_ok(row), "PARENT")
                fd = os.open(name, flags, **args)
                self.fds.append(fd)
                stamp = mark(row)
                need(mark(os.fstat(fd)) == stamp, "PARENT")
                self.rows.append(stamp)
            self.repeat()
            return self
        except BaseException:
            self.release()
            raise

    def repeat(self) -> None:
        need(len(self.fds) == len(self.rows) == 3, "PARENT")
        for index, name in enumerate((self.root, "reports", "secrets")):
            args = {} if index == 0 else {"dir_fd": self.fds[index - 1]}
            row = os.stat(name, follow_symlinks=False, **args)
            need(
                directory_ok(row) and mark(row) == self.rows[index] == mark(os.fstat(self.fds[index])),
                "PARENT",
            )

    def identity(self) -> list[list[str]]:
        self.repeat()
        # Directory creation of the report may change size/time, not these identities.
        return [[str(value) for value in row[:6]] for row in self.rows]

    def absent(self, lane: str) -> bool:
        try:
            os.stat(REPORTS[lane], dir_fd=self.fds[-1], follow_symlinks=False)
        except FileNotFoundError:
            return True
        return False

    def __exit__(self, exc_type, exc_value, traceback):
        self.release()
        return False


def canonical_token(value: object) -> str:
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False)


def before(root: Path, lane: str) -> str:
    need(type(lane) is str and lane in REPORTS, "LANE")
    with Directories(root) as dirs:
        need(dirs.absent(lane), "PREEXISTING_REPORT")
        ident = dirs.identity()
        need(dirs.absent(lane), "PREEXISTING_REPORT")
        dirs.repeat()
    token = canonical_token({"lane": lane, "dirs": ident, "absent": True})
    need(len(token) <= 1024, "PRECHECK")
    # Only the parent shell captures this token. Never print it to a public log.
    return token


def validate_token(token: str, lane: str) -> list[list[str]]:
    need(type(token) is str and 0 < len(token) <= 1024, "PRECHECK")
    try:
        record = json.loads(token, object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    except (ValueError, RecursionError, OverflowError):
        raise Refusal("PRECHECK") from None
    need(
        type(record) is dict
        and set(record) == {"lane", "dirs", "absent"}
        and record["lane"] == lane
        and record["absent"] is True
        and type(record["dirs"]) is list
        and len(record["dirs"]) == 3
        and all(
            type(row) is list
            and len(row) == 6
            and all(type(value) is str and re.fullmatch(r"0|[1-9][0-9]{0,20}", value) is not None for value in row)
            for row in record["dirs"]
        )
        and canonical_token(record) == token,
        "PRECHECK",
    )
    return record["dirs"]


def report_file_ok(row: os.stat_result) -> bool:
    return (
        stat.S_ISREG(row.st_mode)
        and row.st_uid in (0, os.geteuid())
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and 0 < row.st_size <= MAX_REPORT
    )


def read_exact(fd: int, extent: int) -> bytes:
    parts: list[bytes] = []
    remaining = extent
    while remaining:
        part = os.read(fd, min(65536, remaining))
        need(0 < len(part) <= remaining, "REPORT_REPEAT")
        parts.append(part)
        remaining -= len(part)
    need(os.read(fd, 1) == b"", "REPORT_REPEAT")
    return b"".join(parts)


def private_report(dirs: Directories, lane: str) -> bytes:
    parent = dirs.fds[-1]
    name = REPORTS[lane]
    try:
        row = os.stat(name, dir_fd=parent, follow_symlinks=False)
    except FileNotFoundError:
        raise Refusal("REPORT_ABSENT") from None
    need(report_file_ok(row), "REPORT_FILE")
    stamp = mark(row)
    fd = os.open(name, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=parent)
    try:
        need(mark(os.fstat(fd)) == stamp, "REPORT_REPEAT")
        raw = read_exact(fd, row.st_size)
        os.lseek(fd, 0, os.SEEK_SET)
        need(read_exact(fd, row.st_size) == raw, "REPORT_REPEAT")
        need(
            mark(os.fstat(fd)) == stamp == mark(os.stat(name, dir_fd=parent, follow_symlinks=False)),
            "REPORT_REPEAT",
        )
    finally:
        try:
            os.close(fd)
        except OSError:
            raise Refusal("CLOSE") from None
        need(closed(fd), "CLOSE")
    dirs.repeat()
    return raw


def receipt(lane: str, scanner_rc: int, state: str, count: int | None, reason: str) -> dict:
    return {
        "lane": lane,
        "scannerRc": scanner_rc,
        "state": state,
        "reportedCount": count,
        "reason": reason,
        "coverage": "UNASSESSED",
        "reportPresence": "PRESENT"
        if state == "REPORT_OBSERVED"
        else "ABSENT"
        if reason == "REPORT_ABSENT"
        else "UNASSESSED",
        "scannerExitPreserved": True,
    }


def observe(root: Path, lane: str, scanner_rc: int, token: str) -> dict:
    need(type(lane) is str and lane in REPORTS, "LANE")
    need(type(scanner_rc) is int and 0 <= scanner_rc <= 255, "SCANNER_RC")
    try:
        ident = validate_token(token, lane)
        with Directories(root) as dirs:
            need(dirs.identity() == ident, "PRECHECK")
            raw = private_report(dirs, lane)
            count = report_count(lane, raw)
            dirs.repeat()
        if scanner_rc == 0:
            relation = "RC0_COUNT0" if count == 0 else "RC0_POSITIVE_UNEXPECTED"
        elif scanner_rc == 1:
            relation = "RC1_REPORTED_MATCHES" if count else "RC1_NO_REPORTED_MATCHES"
        else:
            relation = "OTHER_EXIT"
        return receipt(lane, scanner_rc, "REPORT_OBSERVED", count, relation)
    except Refusal as exc:
        return receipt(lane, scanner_rc, "HOLD", None, exc.code)
    except (OSError, ValueError, RecursionError, OverflowError, TypeError):
        return receipt(lane, scanner_rc, "HOLD", None, "UNCLASSIFIED")


def main(argv: list[str]) -> int:
    if len(argv) == 2 and argv[0] == "before" and argv[1] in REPORTS:
        try:
            print(before(Path.cwd(), argv[1]), flush=True)
            return 0
        except Exception:
            return 78
    if len(argv) == 4 and argv[0] == "after" and argv[1] in REPORTS:
        if re.fullmatch(r"0|[1-9][0-9]{0,2}", argv[2]) is None or int(argv[2]) > 255:
            return 78
        try:
            result = observe(Path.cwd(), argv[1], int(argv[2]), argv[3])
        except Exception:
            result = receipt(argv[1], int(argv[2]), "HOLD", None, "UNCLASSIFIED")
        print("GITLEAKS_REPORT_OBSERVATION " + canonical_token(result), flush=True)
        return 0
    return 78


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
