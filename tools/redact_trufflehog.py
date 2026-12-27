"""Publish location-only TruffleHog findings without retaining secret-bearing records."""

import argparse
import ast
import gzip
import hashlib
import io
import ipaddress
import json
import os
import re
import stat
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path
from typing import BinaryIO, TextIO
from urllib.parse import urlsplit, urlunsplit

if __package__:
    from .executable_path import executable_path
else:
    from executable_path import executable_path

MAX_RECORD_BYTES = 1024 * 1024
MAX_REVIEW_ARCHIVE_BYTES = 8 * 1024 * 1024
MAX_REVIEW_EXPANDED_BYTES = 64 * 1024 * 1024

# Approved ledgers retain immutable review identifiers; only the evidence documents' storage moved.
REVIEW_EVIDENCE_PATHS = {
    "docs/security-nltk-ssrf-fixture-review-2026-10-05.md": ("docs/security-reviews/nltk-public-fixture.md"),
    "docs/security-crawl4ai-public-proxy-review-2026-10-05.md": ("docs/security-reviews/crawl4ai-public-proxies.md"),
    "docs/security-crawl4ai-public-test-review-2026-10-06.md": ("docs/security-reviews/crawl4ai-public-tests.md"),
}


# Purpose: Reject contradictory declarations in scanner records and exact-source approval ledgers.
# Inputs: One object's decoded JSON pairs. Outputs: Unique fields or a value-free ambiguity error.
def unique_record_fields(pairs: list[tuple[str, object]]) -> dict:
    fields = dict(pairs)
    if len(fields) != len(pairs):
        raise ValueError("Secret-report JSON contains duplicate fields")
    return fields


# Purpose: Decode bounded raw records without silently selecting fields or accepting nonfinite auxiliary values.
# Inputs: JSON text/bytes already bounded by the owning report or ledger transport.
# Outputs: Parsed value for the owning schema validator; malformed, ambiguous or nonfinite JSON fails first.
def decode_record(payload: str | bytes) -> object:
    value = json.loads(payload, object_pairs_hook=unique_record_fields)
    json.dumps(value, allow_nan=False)
    return value


# Purpose: Read one admitted member without accepting a short or overlong decoded stream.
# Inputs: Bounded binary member stream and its authenticated declared size.
# Outputs: Complete bytes or a value-free incomplete-member error.
def read_complete_member(source: BinaryIO, expected_size: int) -> bytes:
    selected = source.read(MAX_RECORD_BYTES + 1)
    if len(selected) != expected_size:
        raise ValueError("Public fixture member is incomplete")
    return selected


# Purpose: Read one exact approved member without extracting files or accepting ambiguous archive names.
# Inputs: Authenticated bounded archive bytes and an exact review; TAR expansion is separately bounded.
# Outputs: Complete bounded member bytes; malformed, duplicate, linked or oversized inputs fail closed.
def reviewed_member(data: bytes, review: dict) -> bytes:
    if review.get("archive_format", "zip") == "zip":
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            members = archive.infolist()
            if len(members) > 2000 or len({member.filename for member in members}) != len(members):
                raise ValueError("Public fixture archive has ambiguous member names")
            member = archive.getinfo(review["member"])
            if member.file_size > MAX_RECORD_BYTES:
                raise ValueError("Public fixture member exceeds its byte limit")
            return archive.read(member)
    if review.get("archive_format") != "tar.gz":
        raise ValueError("Public fixture archive format is unsupported")
    with gzip.GzipFile(fileobj=io.BytesIO(data)) as compressed:
        uncompressed = compressed.read(MAX_REVIEW_EXPANDED_BYTES + 1)
    if len(uncompressed) > MAX_REVIEW_EXPANDED_BYTES:
        raise ValueError("Public fixture archive exceeds its expanded byte limit")
    selected = None
    expanded = 0
    names = set()
    with tarfile.open(fileobj=io.BytesIO(uncompressed), mode="r:") as archive:
        for member in archive:
            if len(names) >= 2000 or member.name in names:
                raise ValueError("Public fixture archive has ambiguous member names")
            names.add(member.name)
            if not (member.isfile() or member.isdir()) or member.size < 0:
                raise ValueError("Public fixture archive has unsupported member types")
            if member.size > MAX_REVIEW_EXPANDED_BYTES - expanded:
                raise ValueError("Public fixture archive exceeds its expanded byte limit")
            expanded += member.size
            if member.name != review["member"]:
                continue
            if not member.isfile() or member.size > MAX_RECORD_BYTES:
                raise ValueError("Public fixture member exceeds its byte limit")
            with archive.extractfile(member) as source:
                selected = read_complete_member(source, member.size)
    if selected is None:
        raise ValueError("Public fixture member is missing")
    return selected


# Purpose: Freeze bounded review inputs without redirects. Inputs: Checkout, exact path and byte limit.
# Outputs: Exact bytes.
def review_bytes(root: Path, name: str, limit: int) -> bytes:
    path = root
    for part in name.split("/"):
        path /= part
        info = path.lstat()
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError("Public fixture review input crosses a reparse point")
    before = path.stat()
    with path.open("rb") as source:
        data = source.read(limit + 1)
    after = path.stat()
    if len(data) > limit or (before.st_size, before.st_mtime_ns) != (after.st_size, after.st_mtime_ns):
        raise ValueError("Public fixture review input changed or exceeds its limit")
    return data


class PublicFixtureReview:
    """Admit only individually approved, exact public fixtures and documentation examples."""

    # Purpose: Freeze the reviewed identities before reading findings. Inputs: Checkout and scanner image.
    # Outputs: Validated reviews.
    def __init__(self, root: Path, scanner_image: str):
        self.root = root.resolve()
        self.scanner_image = scanner_image
        self.reviews = []
        self.ledger_hashes = {}
        for name in (
            ".github/scanner-secret-reviews.json",
            ".github/scanner-secret-reviews-crawl4ai.json",
            ".github/scanner-secret-reviews-crawl4ai-tests.json",
        ):
            if name != ".github/scanner-secret-reviews.json" and not (self.root / name).exists():
                continue
            raw = review_bytes(self.root, name, 65536)
            self.load_ledger(decode_record(raw))
            self.ledger_hashes[name] = hashlib.sha256(raw.replace(b"\r\n", b"\n")).hexdigest()
        self.ledger_sha256 = self.ledger_hashes[".github/scanner-secret-reviews.json"]
        self.total = self.reviewed = 0
        self.validated = set()
        for review in self.reviews:
            self.validate_review(review)
        identifiers = [review["id"] for review in self.reviews]
        if len(set(identifiers)) != len(identifiers):
            raise ValueError("Duplicate public fixture review")

    # Purpose: Admit bounded independent approval cohorts without changing earlier source commitments.
    # Inputs: Parsed ledger with the original strict schema. Outputs: Appends exact reviews or fails closed.
    def load_ledger(self, ledger: object) -> None:
        if (
            not isinstance(ledger, dict)
            or set(ledger) != {"schema", "reviews"}
            or type(ledger["schema"]) is not int
            or ledger["schema"] != 1
            or not isinstance(ledger["reviews"], list)
            or len(ledger["reviews"]) > 100 - len(self.reviews)
        ):
            raise ValueError("Invalid public fixture review ledger")
        self.reviews.extend(ledger["reviews"])

    # Purpose: Reject wildcard/family admission and malformed commitments. Inputs: One review. Outputs: Exact
    # validated schema or failure.
    def validate_review(self, review: dict) -> None:
        fields = {
            "id",
            "evidence",
            "scanner_image",
            "detector",
            "archive_path",
            "archive_sha256",
            "member",
            "member_sha256",
            "line",
            "raw_v2_sha256",
        }
        extended_fields = {"archive_format", "source_line"}
        if not isinstance(review, dict) or set(review) not in (fields, fields | extended_fields):
            raise ValueError("Invalid public fixture review fields")
        if set(review) == fields | extended_fields and (
            review["archive_format"] not in ("zip", "tar.gz")
            or type(review["source_line"]) is not int
            or review["source_line"] < 1
        ):
            raise ValueError("Invalid public fixture member format or source location")
        for field in ("archive_path", "member", "evidence"):
            name = review[field]
            if (
                not isinstance(name, str)
                or not re.fullmatch(r"[A-Za-z0-9_./-]+", name)
                or ".." in name.split("/")
                or name.startswith("/")
            ):
                raise ValueError("Review requires a canonical exact path")
        for field in ("archive_sha256", "member_sha256", "raw_v2_sha256"):
            if not isinstance(review[field], str) or not re.fullmatch(r"[0-9a-f]{64}", review[field]):
                raise ValueError("Review requires complete SHA-256 commitments")
        if not re.fullmatch(r"[a-z0-9-]{1,80}", review["id"]) or not isinstance(review["scanner_image"], str):
            raise ValueError("Invalid public fixture review identity")
        if (
            type(review["line"]) is not int
            or review["line"] < 1
            or type(review["detector"]) is not int
            or review["detector"] < 0
        ):
            raise ValueError("Invalid public fixture review location")
        evidence_path = REVIEW_EVIDENCE_PATHS.get(review["evidence"])
        if evidence_path is None:
            raise ValueError("Public fixture review evidence identifier is unknown")
        review_bytes(self.root, evidence_path, MAX_RECORD_BYTES)

    # Purpose: Verify the actual historical blob and current complete source. Inputs: Review, immutable Git commit
    # and match. Outputs: Exact-source verdict.
    def source_matches(self, review: dict, commit: str, value: bytes) -> bool:
        key = (review["id"], commit)
        path = review["archive_path"]
        current = review_bytes(self.root, path, MAX_REVIEW_ARCHIVE_BYTES)
        if hashlib.sha256(current).hexdigest() != review["archive_sha256"]:
            return False
        if key in self.validated:
            return True
        reference = f"{commit}:{path}"
        size = subprocess.check_output(
            [executable_path("git"), "cat-file", "-s", reference], cwd=self.root, timeout=10, stderr=subprocess.DEVNULL
        )
        if not size.strip().isdigit() or int(size) > MAX_REVIEW_ARCHIVE_BYTES:
            return False
        data = subprocess.check_output(
            [executable_path("git"), "show", reference], cwd=self.root, timeout=10, stderr=subprocess.DEVNULL
        )
        if len(data) != int(size) or hashlib.sha256(data).hexdigest() != review["archive_sha256"]:
            return False
        source = reviewed_member(data, review)
        if hashlib.sha256(source).hexdigest() != review["member_sha256"]:
            return False
        lines = source.splitlines()
        source_line = review.get("source_line", review["line"])
        if source_line > len(lines) or lines[source_line - 1].count(value) != 1:
            return False
        self.validated.add(key)
        return True

    # Purpose: Count every finding and identify only its exact approved public fixture. Inputs: Validated scanner
    # record. Outputs: Review verdict.
    def consider(self, record: dict) -> bool:
        self.total += 1
        source = record["SourceMetadata"]["Data"]["Git"]
        value = record.get("RawV2")
        if record["Verified"] or not record.get("VerificationError") or not isinstance(value, str) or not value:
            return False
        value = value.encode("utf-8")
        for review in self.reviews:
            if (
                self.scanner_image == review["scanner_image"]
                and record["DetectorType"] == review["detector"]
                and source["file"] == review["archive_path"]
                and source["line"] == review["line"]
                and hashlib.sha256(value).hexdigest() == review["raw_v2_sha256"]
                and self.source_matches(review, source["commit"], value)
            ):
                self.reviewed += 1
                return True
        return False

    # Purpose: Preserve value-free adjudication alongside every sanitized raw report. Inputs: Destination.
    # Outputs: Complete counts and identities.
    def publish(self, destination: Path) -> None:
        report = {
            "schema": 1,
            "scanner_image": self.scanner_image,
            "ledger_sha256": self.ledger_sha256,
            "ledger_sha256_by_path": self.ledger_hashes,
            "total": self.total,
            "reviewed_public_fixtures": self.reviewed,
            "unresolved": self.total - self.reviewed,
        }
        destination.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


MAX_UNRESOLVED_SOURCE_ROWS = 16
MAX_SOURCE_JOIN_BYTES = 8 * 1024 * 1024
MAX_SOURCE_LITERAL_BYTES = 4096


def source_group(path: str) -> str:
    """Return one fixed provenance category, never an arbitrary path."""
    prefix = path.partition("/")[0]
    return {
        ".github": "workflow",
        "docs": "documentation",
        "tests": "tests",
        "tools": "tools",
        "src": "source",
        "include": "source",
        "third_party": "third-party",
        "build": "generated",
    }.get(prefix, "other")


def canonical_git_path(path: str) -> bool:
    """Restrict a literal commit:path lookup to unambiguous checkout-relative syntax."""
    return (
        0 < len(path.encode("utf-8")) <= 1024
        and not path.startswith("/")
        and "\\" not in path
        and not any(ord(ch) < 32 or ord(ch) == 127 for ch in path)
        and all(part not in ("", ".", "..") for part in path.split("/"))
    )


# This is an independently reviewed original negative proxy-route test role.
# A matching literal is never a review, dismissal, or credential-validity verdict.
URI_FIXTURE_PATH = "tools/test_semgrep_security3_qualification.py"
URI_FIXTURE_BODY = (29229, "986428a3babba903cedcea55fc86425bcfeefc6026181058b756bf88bfca7589")
URI_FIXTURE_METHOD = (784, "763031b6cc5aaa7981ba5ac3d9f86544b2904826ec158b6409ea637b6b84b4db")
URI_FIXTURE_STATE = "EXACT_AUTHORED_NEGATIVE_CONTROL"
# Current equivalent structured construction; the historical literal method pins above remain intact.
URI_FIXTURE_CONSTRUCTED_BODY = (29457, "cd980333e8e2f20d9daf3b0376769dc67d898e9993dd122d4e7d98075debb511")
URI_FIXTURE_CONSTRUCTED_METHOD = (976, "f6485f6c85798be21abb8bb3f63841afd2ca35bd2275692bb8c54b52f70a44af")


def exact_fixture_literal(body: bytes, literal: bytes, line: int | None) -> bool:
    # Private inert syntax only, never import or evaluate the candidate source.
    if not 0 < len(body) <= 128 * 1024 or not literal or body.count(literal) != 1:
        return False
    try:
        tree = ast.parse(body.decode("utf-8", "strict"))
        if sum(1 for _ in ast.walk(tree)) > 50000:
            return False
        classes = [
            node for node in tree.body if isinstance(node, ast.ClassDef) and node.name == "QualificationPureTests"
        ]
        if len(classes) != 1:
            return False
        functions = [
            node
            for node in classes[0].body
            if isinstance(node, ast.FunctionDef) and node.name == "test_route_admission_without_network"
        ]
        if len(functions) != 1:
            return False
        function = functions[0]
        if function.end_lineno is None:
            return False
        method = b"".join(body.splitlines(keepends=True)[function.lineno - 1 : function.end_lineno])
        if (len(method), hashlib.sha256(method).hexdigest()) != URI_FIXTURE_METHOD:
            return False
        # The exact authored method contains four bad routes. Only the
        # third one, the explicit HTTPS userinfo rejection, is this control.
        if len(function.body) != 4 or not isinstance(function.body[2], ast.For):
            return False
        loop = function.body[2]
        if not isinstance(loop.iter, ast.Tuple) or len(loop.iter.elts) != 4:
            return False
        route = loop.iter.elts[2]
        if not isinstance(route, ast.Dict) or len(route.keys) != 1 or len(route.values) != 1:
            return False
        key, value = route.keys[0], route.values[0]
        if (
            not isinstance(key, ast.Constant)
            or key.value != "https"
            or not isinstance(value, ast.Constant)
            or type(value.value) is not str
            or value.value.encode("utf-8") != literal
        ):
            return False
        return line is None or (
            type(line) is int and value.end_lineno is not None and value.lineno <= line <= value.end_lineno
        )
    except (SyntaxError, ValueError, UnicodeError, RecursionError):
        return False


def constructed_fixture_literal(body: bytes) -> bytes | None:
    """Fixed current method syntax only; derive the authored synthetic URI, never evaluate source."""
    if (len(body), hashlib.sha256(body).hexdigest()) != URI_FIXTURE_CONSTRUCTED_BODY:
        return None
    try:
        tree = ast.parse(body.decode("utf-8", "strict"))
        if sum(1 for _ in ast.walk(tree)) > 50000:
            return None
        classes = [
            node for node in tree.body if isinstance(node, ast.ClassDef) and node.name == "QualificationPureTests"
        ]
        if len(classes) != 1:
            return None
        functions = [
            node
            for node in classes[0].body
            if isinstance(node, ast.FunctionDef) and node.name == "test_route_admission_without_network"
        ]
        if len(functions) != 1:
            return None
        function = functions[0]
        if function.end_lineno is None or len(function.body) != 8:
            return None
        method = b"".join(body.splitlines(keepends=True)[function.lineno - 1 : function.end_lineno])
        if (len(method), hashlib.sha256(method).hexdigest()) != URI_FIXTURE_CONSTRUCTED_METHOD:
            return None
        # The exact import and method pins are checked; the AST also proves that the
        # URI is the same explicit userinfo rejection fixture assembled by the standard library.
        components = []
        for assignment, identifier in zip(
            function.body[2:5], ("proxy_user", "proxy_password", "proxy_host"), strict=True
        ):
            if (
                not isinstance(assignment, ast.Assign)
                or len(assignment.targets) != 1
                or not isinstance(assignment.targets[0], ast.Name)
                or assignment.targets[0].id != identifier
                or not isinstance(assignment.value, ast.Constant)
                or type(assignment.value.value) is not str
                or re.fullmatch(r"[A-Za-z0-9._-]{1,64}", assignment.value.value) is None
            ):
                return None
            components.append(assignment.value.value)
        expected = ast.parse(
            'credentialed_proxy = urlunsplit(("http", f"{proxy_user}:{proxy_password}@{proxy_host}", "", "", ""))'
        ).body[0]
        if ast.dump(function.body[5], include_attributes=False) != ast.dump(expected, include_attributes=False):
            return None
        loop = function.body[6]
        if not isinstance(loop, ast.For) or not isinstance(loop.iter, ast.Tuple) or len(loop.iter.elts) != 4:
            return None
        route = ast.parse('{"https": credentialed_proxy}', mode="eval").body
        if ast.dump(loop.iter.elts[2], include_attributes=False) != ast.dump(route, include_attributes=False):
            return None
        user, password, host = components
        if not host.endswith(".invalid"):
            return None
        literal = urlunsplit(("http", f"{user}:{password}@{host}", "", "", "")).encode("ascii")
        if literal in body:
            return None
        return literal
    except (SyntaxError, ValueError, UnicodeError, RecursionError):
        return None


def authored_uri_fixture(path: str, historic: bytes, current: bytes, literal: bytes, line: int) -> str:
    if path != URI_FIXTURE_PATH or not exact_fixture_literal(historic, literal, line):
        return "UNASSESSED"
    if (
        (len(current), hashlib.sha256(current).hexdigest()) == URI_FIXTURE_BODY
        and exact_fixture_literal(current, literal, None)
    ) or constructed_fixture_literal(current) == literal:
        return URI_FIXTURE_STATE
    return "UNASSESSED"


def uri_source_path_shape(path: str) -> str:
    """Classify path structure, not the content or authority of a source role."""
    if not canonical_git_path(path):
        return "UNASSESSED"
    group = source_group(path)
    name = path.rsplit("/", 1)[-1].casefold()
    if group == "tests" or (
        group == "tools" and (name.startswith("test_") or name.endswith(("_test.py", ".tests.ps1", "_tests.ps1")))
    ):
        return "TEST_PATH_SHAPE"
    if group == "tools" and name.endswith((".py", ".ps1", ".psm1", ".sh", ".bat", ".cmd")):
        return "TOOL_SOURCE_PATH_SHAPE"
    return "OTHER_PATH_SHAPE"


def uri_literal_structure(literal: bytes) -> tuple[str, str]:
    """Recognize bounded HTTP(S) syntax; never resolve or verify a host or credential."""
    invalid = ("MALFORMED_OR_UNSUPPORTED", "UNASSESSED")
    if not 0 < len(literal) <= MAX_SOURCE_LITERAL_BYTES:
        return invalid
    try:
        text = literal.decode("ascii")
        if re.fullmatch(r"[A-Za-z0-9._~:/?#\[\]@!$&'()*+,;=%-]+", text) is None or re.search(
            r"%(?![0-9A-Fa-f]{2})", text
        ):
            return invalid
        parsed = urlsplit(text)
        if parsed.scheme not in ("http", "https") or not parsed.netloc or parsed.netloc.count("@") > 1:
            return invalid
        authority = parsed.netloc.rsplit("@", 1)[-1]
        if authority.startswith("["):
            if re.fullmatch(r"\[[0-9A-Fa-f:.]+\](?::[0-9]+)?", authority) is None:
                return invalid
        elif re.fullmatch(r"[A-Za-z0-9.-]+(?::[0-9]+)?", authority) is None:
            return invalid
        if (
            "@" in parsed.netloc
            and re.fullmatch(r"[A-Za-z0-9._~!$&'()*+,;=:%-]*", parsed.netloc.partition("@")[0]) is None
        ):
            return invalid
        hostname = parsed.hostname
        if not hostname or "%" in hostname:
            return invalid
        # Reading the property also validates the optional decimal port and extent.
        if parsed.port is not None and not 1 <= parsed.port <= 65535:
            return invalid
        host = hostname.lower()
        try:
            address = ipaddress.ip_address(host)
        except ValueError:
            normalized = host.removesuffix(".")
            if len(normalized) > 253 or not all(
                re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?", label) for label in normalized.split(".")
            ):
                return invalid
            if normalized == "localhost" or normalized.endswith(".localhost"):
                host_class = "LOOPBACK"
            elif normalized.rsplit(".", 1)[-1] in ("test", "invalid", "example") or any(
                normalized == suffix or normalized.endswith("." + suffix)
                for suffix in ("example.com", "example.net", "example.org")
            ):
                host_class = "RESERVED_NAME"
            else:
                host_class = "OTHER_HOST"
        else:
            if address.is_loopback:
                host_class = "LOOPBACK"
            elif any(
                address in ipaddress.ip_network(network)
                for network in ("192.0.2.0/24", "198.51.100.0/24", "203.0.113.0/24", "2001:db8::/32")
            ):
                host_class = "DOCUMENTATION_ADDRESS"
            else:
                host_class = "OTHER_HOST"
        if parsed.username is None:
            shape = "HTTP_NO_USERINFO"
        elif parsed.username and parsed.password:
            shape = "HTTP_USER_AND_PASSWORD"
        elif parsed.username and parsed.password is None:
            shape = "HTTP_USER_ONLY"
        else:
            shape = "HTTP_OTHER_USERINFO"
        return shape, host_class
    except (UnicodeError, ValueError):
        return invalid


class UnresolvedSourceReceipt:
    """Private, value-free source observations for exact unresolved review occurrences."""

    def __init__(self, review: PublicFixtureReview):
        self.review = review
        self.root = review.root
        self.rows = []
        self.total = 0
        self.head = self.current_head()

    def git(self, args, data=None):
        # Use fixed protected Linux Git, no shell, user path in command
        # arguments, network fallback, or raw diagnostic publication.
        env = {
            "PATH": os.defpath,
            "LANG": "C",
            "LC_ALL": "C",
            "GIT_CONFIG_NOSYSTEM": "1",
            "GIT_CONFIG_GLOBAL": os.devnull,
            "GIT_NO_LAZY_FETCH": "1",
            "GIT_TERMINAL_PROMPT": "0",
            "GIT_NO_REPLACE_OBJECTS": "1",
            "GIT_OPTIONAL_LOCKS": "0",
        }
        if sys.platform != "linux":
            raise ValueError("Source observation unavailable")
        git = Path("/usr/bin/git")
        before = git.lstat()

        def fingerprint(info):
            return (
                info.st_dev,
                info.st_ino,
                info.st_size,
                info.st_mtime_ns,
                info.st_ctime_ns,
                info.st_mode,
                info.st_uid,
            )

        if (
            git.resolve(strict=True) != git
            or not stat.S_ISREG(before.st_mode)
            or before.st_uid == os.geteuid()
            or before.st_mode & 0o022
            or not before.st_mode & 0o111
            or os.access(git, os.W_OK)
        ):
            raise ValueError("Source observation unavailable")
        result = subprocess.run(
            [str(git), *args],
            cwd=self.root,
            env=env,
            input=data,
            stdin=subprocess.DEVNULL if data is None else None,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=5,
            check=False,
        )
        if fingerprint(git.lstat()) != fingerprint(before) or result.returncode:
            raise ValueError("Source observation unavailable")
        return result.stdout

    def current_head(self):
        try:
            raw = self.git(["rev-parse", "--verify", "HEAD"])
            if re.fullmatch(rb"(?:[a-f0-9]{40}|[a-f0-9]{64})\n", raw):
                return raw[:-1].decode("ascii")
        except (OSError, ValueError, RuntimeError, subprocess.SubprocessError):
            pass
        return None

    def objects(self, references):
        raw = self.git(
            ["cat-file", "--batch-check=%(objectname) %(objecttype) %(objectsize)"], b"\n".join(references) + b"\n"
        )
        if len(raw) > 4096 or not raw.endswith(b"\n"):
            raise ValueError("Source observation unavailable")
        lines = raw.splitlines()
        if len(lines) != 2:
            raise ValueError("Source observation unavailable")
        identities = []
        for line, reference in zip(lines, references, strict=True):
            if line == reference + b" missing":
                identities.append(None)
                continue
            match = re.fullmatch(rb"([a-f0-9]{40}|[a-f0-9]{64}) (blob|tree|commit|tag) (0|[1-9][0-9]{0,18})", line)
            if match is None:
                raise ValueError("Source observation unavailable")
            oid, kind, size = match.groups()
            identities.append((oid.decode("ascii"), kind.decode("ascii"), int(size)))
        return identities

    def identities(self, commit: str, path: str):
        if self.head is None or not canonical_git_path(path):
            raise ValueError("Source observation unavailable")
        if not re.fullmatch(r"(?:[a-f0-9]{40}|[a-f0-9]{64})", commit):
            raise ValueError("Source observation unavailable")
        revisions = (commit, self.head)
        for oid, identified in zip(revisions, self.objects([oid.encode("ascii") for oid in revisions]), strict=True):
            if identified is None or identified[:2] != (oid, "commit"):
                raise ValueError("Source observation unavailable")
        return self.objects([f"{oid}:{path}".encode() for oid in revisions])

    def blob(self, identity):
        oid, kind, size = identity
        if kind != "blob" or not 0 <= size <= MAX_SOURCE_JOIN_BYTES:
            raise ValueError("Source observation unavailable")
        body = self.git(["cat-file", "blob", oid])
        if len(body) != size:
            raise ValueError("Source observation unavailable")
        return body

    def observe(self, record: dict) -> None:
        self.total += 1
        if len(self.rows) >= MAX_UNRESOLVED_SOURCE_ROWS:
            return
        source = record["SourceMetadata"]["Data"]["Git"]
        path = source["file"]
        value = record.get("RawV2")
        literal = value.encode("utf-8") if isinstance(value, str) else b""
        if len(literal) > MAX_SOURCE_LITERAL_BYTES:
            literal = b""
        matches = [review for review in self.review.reviews if review["archive_path"] == path]
        cohort_bits = {
            "docs/security-nltk-ssrf-fixture-review-2026-10-05.md": 1,
            "docs/security-crawl4ai-public-proxy-review-2026-10-05.md": 2,
            "docs/security-crawl4ai-public-test-review-2026-10-06.md": 4,
        }
        cohort_mask = sum({cohort_bits.get(review["evidence"], 0) for review in matches})
        row = {
            "detector_id": metadata_integer(record["DetectorType"]),
            "verified": record["Verified"],
            "verification_error": bool(record.get("VerificationError")),
            "reviewed": False,
            "source_group": source_group(path),
            "known_review_path": bool(matches),
            "known_review_cohort_mask": cohort_mask,
            "known_review_line": any(review["line"] == source["line"] for review in matches),
            "literal_admitted": bool(literal),
            "known_review_digest": bool(literal)
            and any(hashlib.sha256(literal).hexdigest() == review["raw_v2_sha256"] for review in matches),
            "current_state": "UNASSESSED",
            "literal_state": "UNASSESSED",
            "uri_structure": "UNASSESSED",
            "uri_host_class": "UNASSESSED",
            "uri_source_path_shape": "UNASSESSED",
            "uri_fixture_identity": "UNASSESSED",
        }
        self.rows.append(row)
        try:
            historic, current = self.identities(source["commit"], path)
            if historic is None or historic[1] != "blob":
                row["current_state"] = "HISTORICAL_UNAVAILABLE"
                return
            if current is None:
                row["current_state"] = "ABSENT_PATH"
            elif current[1] != "blob":
                row["current_state"] = "NON_BLOB"
            elif historic == current:
                row["current_state"] = "SAME_BLOB"
            else:
                row["current_state"] = "CHANGED_BLOB"
            # A scanner may decode a compressed or escaped value. Never
            # conclude absence from a failed direct historical literal match.
            if not literal:
                return
            old = self.blob(historic)
            if literal not in old:
                row["literal_state"] = "NOT_DIRECT_IN_HISTORICAL"
            elif current is None:
                row["literal_state"] = "HISTORICAL_DIRECT_PATH_ABSENT"
            elif current[1] == "blob":
                new = old if historic == current else self.blob(current)
                present = literal in new
                row["literal_state"] = "BOTH_DIRECT" if present else "HISTORICAL_ONLY_DIRECT"
            if row["detector_id"] == 17 and row["literal_state"] in (
                "BOTH_DIRECT",
                "HISTORICAL_ONLY_DIRECT",
                "HISTORICAL_DIRECT_PATH_ABSENT",
            ):
                row["uri_structure"], row["uri_host_class"] = uri_literal_structure(literal)
                row["uri_source_path_shape"] = uri_source_path_shape(path)
                if (
                    row["literal_state"] in ("BOTH_DIRECT", "HISTORICAL_ONLY_DIRECT")
                    and not row["verified"]
                    and row["uri_structure"] == "HTTP_USER_AND_PASSWORD"
                    and row["uri_host_class"] == "RESERVED_NAME"
                    and row["uri_source_path_shape"] == "TEST_PATH_SHAPE"
                ):
                    row["uri_fixture_identity"] = authored_uri_fixture(path, old, new, literal, source["line"])
        except (OSError, ValueError, RuntimeError, subprocess.SubprocessError):
            # Preserve the original unresolved review verdict; no raw path,
            # object identity, value or exception is ever serialized.
            pass

    def publish(self, destination: Path) -> None:
        stable = self.head is not None and self.head == self.current_head()
        if not stable:
            for row in self.rows:
                row["current_state"] = row["literal_state"] = "UNASSESSED"
                row["uri_structure"] = row["uri_host_class"] = row["uri_source_path_shape"] = "UNASSESSED"
                row["uri_fixture_identity"] = "UNASSESSED"
        if self.total != self.review.total - self.review.reviewed:
            raise ValueError("Unresolved source observation count differs")
        report = {
            "schema": 3,
            "head_stable": stable,
            "total_unresolved": self.total,
            "omitted": self.total - len(self.rows),
            "rows": self.rows,
        }
        flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_NOFOLLOW", 0)
        with os.fdopen(os.open(destination, flags, 0o600), "w", encoding="utf-8") as stream:
            json.dump(report, stream, indent=2)
            stream.write("\n")


# Purpose: Validate scanner-owned numeric metadata without accepting booleans or unbounded integers.
# Inputs: Untrusted JSON metadata. Outputs: A bounded nonnegative integer or a value-free error.
def metadata_integer(value: object) -> int:
    if type(value) is not int or not 0 <= value <= (1 << 63) - 1:
        raise ValueError("Invalid numeric finding metadata")
    return value


# Purpose: Retain each finding's detector and reproducible location, never its raw or auxiliary secret data.
# Inputs: An untrusted TruffleHog Git JSON record. Outputs: An allowlisted public report or a value-free error.
def redact_finding(record: object) -> dict:
    if not isinstance(record, dict) or type(record.get("Verified")) is not bool:
        raise ValueError("Invalid finding record")
    detector = metadata_integer(record.get("DetectorType"))
    source = record["SourceMetadata"]["Data"]["Git"]
    if not isinstance(source, dict):
        raise ValueError("Missing Git finding location")
    commit = source.get("commit")
    path = source.get("file")
    if not isinstance(commit, str) or re.fullmatch(r"(?:[0-9a-f]{40}|[0-9a-f]{64})", commit) is None:
        raise ValueError("Invalid Git finding commit")
    if not isinstance(path, str) or not path or len(path) > 32767:
        raise ValueError("Invalid Git finding path")
    return {
        "schema_version": 1,
        "detector_id": detector,
        "verified": record["Verified"],
        "verification_error": bool(record.get("VerificationError")),
        "location": {
            "commit": commit,
            "line": metadata_integer(source.get("line")),
            # A filename can itself contain a secret; resolve its digest in a private local scan.
            "path_sha256": hashlib.sha256(path.encode("utf-8")).hexdigest(),
        },
    }


# Purpose: Redact a JSONL stream before any scanner record reaches a log or artifact.
# Inputs: Binary scanner stdout and a text destination. Outputs: Safe JSONL and the finding count; bounds each record.
def redact_stream(
    source: BinaryIO,
    destination: TextIO,
    review: PublicFixtureReview | None = None,
    unresolved_source: UnresolvedSourceReceipt | None = None,
) -> int:
    count = 0
    while raw := source.readline(MAX_RECORD_BYTES + 1):
        if len(raw) > MAX_RECORD_BYTES:
            raise ValueError("Finding record exceeds the publication limit")
        if not raw.strip():
            continue
        record = decode_record(raw.decode("utf-8"))
        safe = redact_finding(record)
        destination.write(json.dumps(safe, ensure_ascii=True, separators=(",", ":")) + "\n")
        if review is not None:
            approved = review.consider(record)
            if unresolved_source is not None and not approved:
                unresolved_source.observe(record)
        count += 1
    return count


# Purpose: Fail closed on unreadable reports without echoing JSON, parser context, paths, or exception values.
# Inputs: Scanner JSONL on stdin. Outputs: Redacted stdout, fixed diagnostics, and nonzero on redaction failure.
def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scanner-image")
    parser.add_argument("--review-report", type=Path)
    parser.add_argument("--unresolved-source-report", type=Path)
    arguments = parser.parse_args()
    try:
        if bool(arguments.scanner_image) != bool(arguments.review_report):
            raise ValueError("Review requires both scanner identity and report")
        review = PublicFixtureReview(Path.cwd(), arguments.scanner_image) if arguments.scanner_image else None
        unresolved_source = None
        if arguments.unresolved_source_report is not None:
            if (
                review is None
                or arguments.unresolved_source_report.name != "trufflehog-unresolved-source.json"
                or arguments.unresolved_source_report.parent != arguments.review_report.parent
            ):
                raise ValueError("Invalid unresolved source report destination")
            unresolved_source = UnresolvedSourceReceipt(review)
        count = redact_stream(sys.stdin.buffer, sys.stdout, review, unresolved_source)
        sys.stdout.flush()
        if review is not None:
            review.publish(arguments.review_report)
        if unresolved_source is not None:
            unresolved_source.publish(arguments.unresolved_source_report)
    except (
        ValueError,
        TypeError,
        KeyError,
        OSError,
        RuntimeError,
        EOFError,
        subprocess.SubprocessError,
        zipfile.BadZipFile,
        tarfile.TarError,
    ):
        print("TruffleHog report redaction failed; untrusted record details were not published.", file=sys.stderr)
        return 2
    print(f"TruffleHog report redaction completed: {count} finding(s).", file=sys.stderr)
    if review is not None:
        if review.total != review.reviewed:
            return 3
        if review.total:
            return 4
    return 0


if __name__ == "__main__":
    sys.exit(main())
