"""Bounded private Gitleaks report presence/count observation, not a scan gate.

The existing scanner and exit remain unchanged. The count receipt remains unchanged.
An explicitly requested locator may emit only independently tracked path/rule/native
commit/coordinates. No report body, digest, credential, match, raw exception or
completeness/secret validity claim is emitted. A report may be partial.
"""

import contextlib
import errno
import fcntl
import hashlib
import json
import math
import os
import re
import select
import signal
import stat
import subprocess
import sys
import time
from pathlib import Path

MAX_REPORT = 16 * 1024 * 1024
MAX_FINDINGS = 10000
MAX_FIELDS = 128
REPORTS = {"git": "gitleaks-git.json", "dir": "gitleaks-dir.json"}
# Exact default v8.30.1 rule IDs; repository policy only narrows generic-api-key.
# No report-supplied rule value is exported without exact membership.
RULE_IDS = frozenset(
    (
        "1password-secret-key",
        "1password-service-account-token",
        "adafruit-api-key",
        "adobe-client-id",
        "adobe-client-secret",
        "age-secret-key",
        "airtable-api-key",
        "airtable-personnal-access-token",
        "algolia-api-key",
        "alibaba-access-key-id",
        "alibaba-secret-key",
        "anthropic-admin-api-key",
        "anthropic-api-key",
        "artifactory-api-key",
        "artifactory-reference-token",
        "asana-client-id",
        "asana-client-secret",
        "atlassian-api-token",
        "authress-service-client-access-key",
        "aws-access-token",
        "aws-amazon-bedrock-api-key-long-lived",
        "aws-amazon-bedrock-api-key-short-lived",
        "azure-ad-client-secret",
        "beamer-api-token",
        "bitbucket-client-id",
        "bitbucket-client-secret",
        "bittrex-access-key",
        "bittrex-secret-key",
        "cisco-meraki-api-key",
        "clickhouse-cloud-api-secret-key",
        "clojars-api-token",
        "cloudflare-api-key",
        "cloudflare-global-api-key",
        "cloudflare-origin-ca-key",
        "codecov-access-token",
        "cohere-api-token",
        "coinbase-access-token",
        "confluent-access-token",
        "confluent-secret-key",
        "contentful-delivery-api-token",
        "curl-auth-header",
        "curl-auth-user",
        "databricks-api-token",
        "datadog-access-token",
        "defined-networking-api-token",
        "digitalocean-access-token",
        "digitalocean-pat",
        "digitalocean-refresh-token",
        "discord-api-token",
        "discord-client-id",
        "discord-client-secret",
        "doppler-api-token",
        "droneci-access-token",
        "dropbox-api-token",
        "dropbox-long-lived-api-token",
        "dropbox-short-lived-api-token",
        "duffel-api-token",
        "dynatrace-api-token",
        "easypost-api-token",
        "easypost-test-api-token",
        "etsy-access-token",
        "facebook-access-token",
        "facebook-page-access-token",
        "facebook-secret",
        "fastly-api-token",
        "finicity-api-token",
        "finicity-client-secret",
        "finnhub-access-token",
        "flickr-access-token",
        "flutterwave-encryption-key",
        "flutterwave-public-key",
        "flutterwave-secret-key",
        "flyio-access-token",
        "frameio-api-token",
        "freemius-secret-key",
        "freshbooks-access-token",
        "gcp-api-key",
        "generic-api-key",
        "github-app-token",
        "github-fine-grained-pat",
        "github-oauth",
        "github-pat",
        "github-refresh-token",
        "gitlab-cicd-job-token",
        "gitlab-deploy-token",
        "gitlab-feature-flag-client-token",
        "gitlab-feed-token",
        "gitlab-incoming-mail-token",
        "gitlab-kubernetes-agent-token",
        "gitlab-oauth-app-secret",
        "gitlab-pat",
        "gitlab-pat-routable",
        "gitlab-ptt",
        "gitlab-rrt",
        "gitlab-runner-authentication-token",
        "gitlab-runner-authentication-token-routable",
        "gitlab-scim-token",
        "gitlab-session-cookie",
        "gitter-access-token",
        "gocardless-api-token",
        "grafana-api-key",
        "grafana-cloud-api-token",
        "grafana-service-account-token",
        "harness-api-key",
        "hashicorp-tf-api-token",
        "hashicorp-tf-password",
        "heroku-api-key",
        "heroku-api-key-v2",
        "hubspot-api-key",
        "huggingface-access-token",
        "huggingface-organization-api-token",
        "infracost-api-token",
        "intercom-api-key",
        "intra42-client-secret",
        "jfrog-api-key",
        "jfrog-identity-token",
        "jwt",
        "jwt-base64",
        "kraken-access-token",
        "kubernetes-secret-yaml",
        "kucoin-access-token",
        "kucoin-secret-key",
        "launchdarkly-access-token",
        "linear-api-key",
        "linear-client-secret",
        "linkedin-client-id",
        "linkedin-client-secret",
        "lob-api-key",
        "lob-pub-api-key",
        "looker-client-id",
        "looker-client-secret",
        "mailchimp-api-key",
        "mailgun-private-api-token",
        "mailgun-pub-key",
        "mailgun-signing-key",
        "mapbox-api-token",
        "mattermost-access-token",
        "maxmind-license-key",
        "messagebird-api-token",
        "messagebird-client-id",
        "microsoft-teams-webhook",
        "netlify-access-token",
        "new-relic-browser-api-token",
        "new-relic-insert-key",
        "new-relic-user-api-id",
        "new-relic-user-api-key",
        "notion-api-token",
        "npm-access-token",
        "nuget-config-password",
        "nytimes-access-token",
        "octopus-deploy-api-key",
        "okta-access-token",
        "openai-api-key",
        "openshift-user-token",
        "perplexity-api-key",
        "pkcs12-file",
        "plaid-api-token",
        "plaid-client-id",
        "plaid-secret-key",
        "planetscale-api-token",
        "planetscale-oauth-token",
        "planetscale-password",
        "postman-api-token",
        "prefect-api-token",
        "private-key",
        "privateai-api-token",
        "pulumi-api-token",
        "pypi-upload-token",
        "rapidapi-access-token",
        "readme-api-token",
        "rubygems-api-token",
        "scalingo-api-token",
        "sendbird-access-id",
        "sendbird-access-token",
        "sendgrid-api-token",
        "sendinblue-api-token",
        "sentry-access-token",
        "sentry-org-token",
        "sentry-user-token",
        "settlemint-application-access-token",
        "settlemint-personal-access-token",
        "settlemint-service-access-token",
        "shippo-api-token",
        "shopify-access-token",
        "shopify-custom-access-token",
        "shopify-private-app-access-token",
        "shopify-shared-secret",
        "sidekiq-secret",
        "sidekiq-sensitive-url",
        "slack-app-token",
        "slack-bot-token",
        "slack-config-access-token",
        "slack-config-refresh-token",
        "slack-legacy-bot-token",
        "slack-legacy-token",
        "slack-legacy-workspace-token",
        "slack-user-token",
        "slack-webhook-url",
        "snyk-api-token",
        "sonar-api-token",
        "sourcegraph-access-token",
        "square-access-token",
        "squarespace-access-token",
        "stripe-access-token",
        "sumologic-access-id",
        "sumologic-access-token",
        "telegram-bot-api-token",
        "travisci-access-token",
        "twilio-api-key",
        "twitch-api-token",
        "twitter-access-secret",
        "twitter-access-token",
        "twitter-api-key",
        "twitter-api-secret",
        "twitter-bearer-token",
        "typeform-api-token",
        "vault-batch-token",
        "vault-service-token",
        "yandex-access-token",
        "yandex-api-key",
        "yandex-aws-access-token",
        "zendesk-secret-key",
    )
)
MAX_LOCATORS = 16
MAX_LOCATOR_PATH = 512
LOCATOR_GIT = Path("/usr/bin/git")
LOCATOR_REPOSITORY = "strmt7/FlitzZip"
LOCATOR_BASE = (
    "--no-pager",
    "--no-replace-objects",
    "--no-lazy-fetch",
    "--no-optional-locks",
    "--literal-pathspecs",
    "-c",
    "protocol.allow=never",
    "-c",
    "core.hooksPath=/dev/null",
    "-c",
    "core.fsmonitor=false",
)
LOCATOR_ENV = {
    "PATH": "/usr/bin:/bin",
    "HOME": "/nonexistent",
    "LANG": "C",
    "LC_ALL": "C",
    "GIT_CONFIG_NOSYSTEM": "1",
    "GIT_CONFIG_SYSTEM": "/dev/null",
    "GIT_CONFIG_GLOBAL": "/dev/null",
    "GIT_NO_REPLACE_OBJECTS": "1",
    "GIT_NO_LAZY_FETCH": "1",
    "GIT_OPTIONAL_LOCKS": "0",
    "GIT_LITERAL_PATHSPECS": "1",
    "GIT_TERMINAL_PROMPT": "0",
    "GIT_PROTOCOL_FROM_USER": "0",
}
# Exact local Git context diagnostics; only public fixed ordinals and finite phases.
GIT_CONTEXT_REASONS = frozenset(
    (
        "LOCATOR_GIT_CONTEXT_ROOT_ABSOLUTE",
        "LOCATOR_GIT_CONTEXT_ROOT_CANONICAL",
        "LOCATOR_GIT_CONTEXT_PRE_STOCK",
        "LOCATOR_GIT_CONTEXT_POST_NATURAL",
        "LOCATOR_GIT_CONTEXT_POST_STOCK",
        "LOCATOR_GIT_CONTEXT_FINAL_DEADLINE",
        "LOCATOR_GIT_CONTEXT_FINAL_STOCK",
        "LOCATOR_GIT_WORKTREE_CONFIG_FILE",
        "LOCATOR_GIT_WORKTREE_CONFIG_REPEAT",
        "LOCATOR_GIT_WORKTREE_CONFIG_SHAPE",
        "LOCATOR_GIT_WORKTREE_CONFIG_SECTION",
        "LOCATOR_GIT_WORKTREE_CONFIG_KEY",
        "LOCATOR_GIT_WORKTREE_CONFIG_VALUE",
        "LOCATOR_GIT_WORKTREE_CONFIG_COVERAGE",
        *(
            f"LOCATOR_GIT_CONTEXT_D{ordinal}_{predicate}"
            for ordinal in range(6)
            for predicate in ("KIND", "OWNER", "MODE", "CANONICAL")
        ),
        *(f"LOCATOR_GIT_CONTEXT_A{ordinal}_PRESENT" for ordinal in range(7)),
        *(
            f"LOCATOR_GIT_CONTEXT_F{ordinal}_{predicate}"
            for ordinal in range(2)
            for predicate in ("KIND", "OWNER", "LINK", "MODE")
        ),
        *(f"LOCATOR_GIT_CONTEXT_{phase}_ROW{ordinal}" for phase in ("PRE", "POST", "FINAL") for ordinal in range(8)),
        *(
            f"LOCATOR_GIT_CONTEXT_{phase}_{predicate}"
            for phase in ("PRE", "POST", "FINAL")
            for predicate in ("CONFIG_MARK", "CONFIG_BYTES", "WORKTREE_CONFIG", "REPEAT")
        ),
    )
)
GIT_COMMAND_CLASSES = (
    "HEAD_VERIFY",
    "OBJECT_FORMAT",
    "SHALLOW_STATE",
    "HISTORY_VERIFY",
    "ANCESTRY",
    "TREE_MEMBER",
    "INDEX_MEMBER",
)
GIT_NATURAL_CLASSES = ("EXIT_1", "EXIT_128", "EXIT_129", "EXIT_OTHER", "SIGNAL", "OTHER")
GIT_COMMAND_REASONS = frozenset(
    f"LOCATOR_GIT_COMMAND_{role}_{category}" for role in GIT_COMMAND_CLASSES for category in GIT_NATURAL_CLASSES
)
LOCATOR_REASONS = frozenset(
    (
        "LOCATOR_COUNT",
        "LOCATOR_RULE",
        "LOCATOR_PATH",
        "LOCATOR_COORDINATES",
        "LOCATOR_NATIVE",
        "LOCATOR_SYMLINK",
        "LOCATOR_DUPLICATE",
        "LOCATOR_EVENT",
        "LOCATOR_GIT_STOCK",
        "LOCATOR_GIT_CONFIG",
        "LOCATOR_GIT_CONTEXT",
        "LOCATOR_GIT_OUTPUT",
        "LOCATOR_GIT_RETIRE",
        "LOCATOR_GIT_DEADLINE",
        "LOCATOR_GIT_COMMAND",
        "LOCATOR_TREE",
        "LOCATOR_INDEX",
        "LOCATOR_WORKTREE",
        "LOCATOR_REPORT_REPEAT",
        "LOCATOR_UNCLASSIFIED",
        "REPORT_UNASSESSED",
        *GIT_CONTEXT_REASONS,
        *GIT_COMMAND_REASONS,
    )
)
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


class LocatorRefusal(ValueError):
    def __init__(self, code: str) -> None:
        super().__init__(code if code in LOCATOR_REASONS else "LOCATOR_UNCLASSIFIED")
        self.code = code if code in LOCATOR_REASONS else "LOCATOR_UNCLASSIFIED"


def locator_need(ok: bool, code: str) -> None:
    if not ok:
        raise LocatorRefusal(code)


def locator_path(value: str) -> str:
    locator_need(type(value) is str and 0 < len(value) <= MAX_LOCATOR_PATH, "LOCATOR_PATH")
    # Go WalkDir normally returns a clean relative path; allow exactly one explicit ./.
    path = value[2:] if value.startswith("./") else value
    parts = path.split("/")
    locator_need(
        1 <= len(parts) <= 32
        and all(
            re.fullmatch(r"[A-Za-z0-9._+@()-]{1,128}", part) is not None
            and part not in (".", "..")
            and part.lower() != ".git"
            for part in parts
        ),
        "LOCATOR_PATH",
    )
    return path


def native_commit(value: str) -> str:
    locator_need(
        type(value) is str and re.fullmatch(r"[0-9a-f]{40}", value) is not None and value != "0" * 40, "LOCATOR_NATIVE"
    )
    return value


def locator_rows(lane: str, raw: bytes, count: int, event: str) -> list[dict]:
    # The existing private parser validates the complete report before projection.
    locator_need(
        report_count(lane, raw) == count and type(count) is int and 0 <= count <= MAX_LOCATORS, "LOCATOR_COUNT"
    )
    event = native_commit(event)
    if count == 0:
        return []
    report = json.loads(raw.decode("utf-8"), object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    result = []
    seen = set()
    for row in report:
        rule = row["RuleID"]
        locator_need(rule in RULE_IDS, "LOCATOR_RULE")
        locator_need(row["SymlinkFile"] == "", "LOCATOR_SYMLINK")
        path = locator_path(row["File"])
        commit = native_commit(row["Commit"]) if lane == "git" else event
        a, b, c, d = (row["StartLine"], row["EndLine"], row["StartColumn"], row["EndColumn"])
        locator_need(
            1 <= a <= b <= 2147483647 and 1 <= c <= 2147483647 and 1 <= d <= 2147483647 and (a < b or c <= d),
            "LOCATOR_COORDINATES",
        )
        key = rule, path, commit, a, b, c, d
        locator_need(key not in seen, "LOCATOR_DUPLICATE")
        seen.add(key)
        result.append(
            {
                "ruleId": rule,
                "path": path,
                "nativeCommit": commit,
                "startLine": a,
                "endLine": b,
                "startColumn": c,
                "endColumn": d,
            }
        )
    locator_need(len(result) == count, "LOCATOR_COUNT")
    return result


def git_config(raw: bytes) -> None:
    """Closed local checkout grammar; no include, helper, promisor or protocol overrides."""
    locator_need(
        type(raw) is bytes
        and 0 < len(raw) <= 16384
        and raw.endswith(b"\n")
        and raw.count(b"\n") <= 128
        and b"\r" not in raw
        and b"\0" not in raw
        and b"\\" not in raw
        and all(x in (9, 10) or 32 <= x <= 126 for x in raw),
        "LOCATOR_GIT_CONFIG",
    )
    sections = {
        b"core": {
            b"repositoryformatversion": {b"0"},
            b"filemode": {b"true", b"false"},
            b"bare": {b"false"},
            b"logallrefupdates": {b"true"},
            b"symlinks": {b"true", b"false"},
            b"ignorecase": {b"false"},
            b"sparsecheckout": {b"false"},
            b"sparsecheckoutcone": {b"false"},
        },
        b'remote "origin"': {
            b"url": {b"https://github.com/strmt7/FlitzZip", b"https://github.com/strmt7/FlitzZip.git"},
            b"fetch": {
                b"+refs/heads/*:refs/remotes/origin/*",
                b"+refs/heads/main:refs/remotes/origin/main",
                b"+refs/tags/*:refs/tags/*",
            },
        },
        b'branch "main"': {b"remote": {b"origin"}, b"merge": {b"refs/heads/main"}},
        b"gc": {b"auto": {b"0"}},
        b"maintenance": {b"auto": {b"false", b"0"}},
        b'http "https://github.com/"': {},
    }
    section = None
    opened = set()
    seen = set()
    for line in raw.split(b"\n"):
        line = line.strip(b" \t")
        if not line:
            continue
        if line.startswith(b"["):
            locator_need(
                line.endswith(b"]") and line[1:-1] in sections and line[1:-1] not in opened, "LOCATOR_GIT_CONFIG"
            )
            section = line[1:-1]
            opened.add(section)
            continue
        match = re.fullmatch(rb"([A-Za-z]+)[ \t]*=[ \t]*([^ \t]+)", line)
        locator_need(section is not None and match is not None, "LOCATOR_GIT_CONFIG")
        key, value = match.group(1).lower(), match.group(2)
        locator_need(key in sections[section] and value in sections[section][key], "LOCATOR_GIT_CONFIG")
        identity = section, key, value if key == b"fetch" else None
        locator_need(identity not in seen, "LOCATOR_GIT_CONFIG")
        seen.add(identity)
    locator_need(
        (b"core", b"repositoryformatversion", None) in seen
        and (b"core", b"bare", None) in seen
        and (b'remote "origin"', b"url", None) in seen,
        "LOCATOR_GIT_CONFIG",
    )


def protected_git() -> tuple:
    locator_need(
        sys.platform == "linux" and os.geteuid() > 0 and LOCATOR_GIT.resolve(strict=True) == LOCATOR_GIT,
        "LOCATOR_GIT_STOCK",
    )
    rows = []
    for path in (*reversed(LOCATOR_GIT.parents), LOCATOR_GIT):
        row = path.lstat()
        locator_need(
            row.st_uid == row.st_gid == 0
            and not row.st_mode & 0o7022
            and not os.access(path, os.W_OK, effective_ids=True, follow_symlinks=False),
            "LOCATOR_GIT_STOCK",
        )
        if path == LOCATOR_GIT:
            locator_need(
                stat.S_ISREG(row.st_mode)
                and row.st_nlink == 1
                and 0 < row.st_size <= 64 * 1024 * 1024
                and os.access(path, os.X_OK, effective_ids=True, follow_symlinks=False),
                "LOCATOR_GIT_STOCK",
            )
        else:
            locator_need(stat.S_ISDIR(row.st_mode) and row.st_nlink >= 1, "LOCATOR_GIT_STOCK")
        rows.append((path, mark(row)))
    return tuple(rows)


def private_config(path: Path) -> tuple:
    row = path.lstat()
    locator_need(
        stat.S_ISREG(row.st_mode)
        and row.st_uid == os.geteuid()
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and 0 < row.st_size <= 16384,
        "LOCATOR_GIT_CONFIG",
    )
    stamp = mark(row)
    fd = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        locator_need(mark(os.fstat(fd)) == stamp, "LOCATOR_GIT_CONFIG")
        raw = read_exact(fd, row.st_size)
        os.lseek(fd, 0, os.SEEK_SET)
        locator_need(
            read_exact(fd, row.st_size) == raw and mark(os.fstat(fd)) == stamp == mark(path.lstat()),
            "LOCATOR_GIT_CONFIG",
        )
        git_config(raw)
    finally:
        os.close(fd)
        locator_need(closed(fd), "LOCATOR_GIT_RETIRE")
    # The raw local config is private, compared only inside this process.
    return stamp, raw


def worktree_config(raw: bytes) -> None:
    """Only the fixed disabled sparse checkout/index settings left by checkout."""
    locator_need(
        type(raw) is bytes
        and 0 < len(raw) <= 512
        and raw.endswith(b"\n")
        and raw.count(b"\n") <= 12
        and all(x in (9, 10) or 32 <= x <= 126 for x in raw),
        "LOCATOR_GIT_WORKTREE_CONFIG_SHAPE",
    )
    sections = {b"core": {b"sparsecheckout", b"sparsecheckoutcone"}, b"index": {b"sparse"}}
    section = None
    opened = set()
    seen = set()
    for line in raw.split(b"\n"):
        line = line.strip(b" \t")
        if not line:
            continue
        if line.startswith(b"["):
            locator_need(
                line.endswith(b"]") and line[1:-1] in sections and line[1:-1] not in opened,
                "LOCATOR_GIT_WORKTREE_CONFIG_SECTION",
            )
            section = line[1:-1]
            opened.add(section)
            continue
        match = re.fullmatch(rb"([A-Za-z]+)[ \t]*=[ \t]*([^ \t]+)", line)
        locator_need(section is not None and match is not None, "LOCATOR_GIT_WORKTREE_CONFIG_SHAPE")
        key, value = match.group(1).lower(), match.group(2)
        identity = section, key
        locator_need(key in sections[section] and identity not in seen, "LOCATOR_GIT_WORKTREE_CONFIG_KEY")
        locator_need(value == b"false", "LOCATOR_GIT_WORKTREE_CONFIG_VALUE")
        seen.add(identity)
    locator_need(
        seen == {(section, key) for section, keys in sections.items() for key in keys},
        "LOCATOR_GIT_WORKTREE_CONFIG_COVERAGE",
    )


def private_worktree_config(path: Path) -> tuple | None:
    """Absent or one same-held, bounded inert worktree config; never output contents."""
    try:
        row = path.lstat()
    except FileNotFoundError:
        return None
    locator_need(
        stat.S_ISREG(row.st_mode)
        and row.st_uid == os.geteuid()
        and row.st_nlink == 1
        and not row.st_mode & 0o7022
        and 0 < row.st_size <= 512
        and path.resolve(strict=True) == path,
        "LOCATOR_GIT_WORKTREE_CONFIG_FILE",
    )
    stamp = mark(row)
    fd = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW | os.O_NONBLOCK)
    try:
        locator_need(mark(os.fstat(fd)) == stamp, "LOCATOR_GIT_WORKTREE_CONFIG_REPEAT")
        try:
            raw = read_exact(fd, row.st_size)
            os.lseek(fd, 0, os.SEEK_SET)
            repeated = read_exact(fd, row.st_size)
        except Refusal:
            raise LocatorRefusal("LOCATOR_GIT_WORKTREE_CONFIG_REPEAT") from None
        locator_need(
            repeated == raw and mark(os.fstat(fd)) == stamp == mark(path.lstat()),
            "LOCATOR_GIT_WORKTREE_CONFIG_REPEAT",
        )
        worktree_config(raw)
    finally:
        os.close(fd)
        locator_need(closed(fd), "LOCATOR_GIT_RETIRE")
    return stamp, raw


def git_context(root: Path) -> tuple:
    locator_need(root.is_absolute(), "LOCATOR_GIT_CONTEXT_ROOT_ABSOLUTE")
    locator_need(root.resolve(strict=True) == root, "LOCATOR_GIT_CONTEXT_ROOT_CANONICAL")
    git = root / ".git"
    rows = []
    for ordinal, path in enumerate(
        (root, git, git / "objects", git / "objects/info", git / "objects/pack", git / "refs")
    ):
        row = path.lstat()
        locator_need(stat.S_ISDIR(row.st_mode), f"LOCATOR_GIT_CONTEXT_D{ordinal}_KIND")
        locator_need(row.st_uid == os.geteuid(), f"LOCATOR_GIT_CONTEXT_D{ordinal}_OWNER")
        locator_need(not row.st_mode & 0o022, f"LOCATOR_GIT_CONTEXT_D{ordinal}_MODE")
        locator_need(path.resolve(strict=True) == path, f"LOCATOR_GIT_CONTEXT_D{ordinal}_CANONICAL")
        rows.append((path, mark(row)))
    for ordinal, relative in enumerate(
        (
            "commondir",
            "config.worktree",
            "shallow",
            "info/grafts",
            "objects/info/alternates",
            "objects/info/http-alternates",
            "index.lock",
        )
    ):
        # The sole measured checkout residue is independently admitted below;
        # every other fixed absence predicate remains unchanged.
        if ordinal != 1:
            locator_need(not os.path.lexists(git / relative), f"LOCATOR_GIT_CONTEXT_A{ordinal}_PRESENT")
    for ordinal, relative in enumerate(("HEAD", "index")):
        path = git / relative
        row = path.lstat()
        locator_need(stat.S_ISREG(row.st_mode), f"LOCATOR_GIT_CONTEXT_F{ordinal}_KIND")
        locator_need(row.st_uid == os.geteuid(), f"LOCATOR_GIT_CONTEXT_F{ordinal}_OWNER")
        locator_need(row.st_nlink == 1, f"LOCATOR_GIT_CONTEXT_F{ordinal}_LINK")
        locator_need(not row.st_mode & 0o7022, f"LOCATOR_GIT_CONTEXT_F{ordinal}_MODE")
        rows.append((path, mark(row)))
    # The common config still forbids extensions and include/auth settings.
    # Git reads config.worktree only with the worktreeConfig extension enabled.
    # Even inert residue must be exact, held and repeated before a Git child.
    common = private_config(git / "config")
    residue = private_worktree_config(git / "config.worktree")
    return tuple(rows), (*common, residue)


def git_context_repeat(root: Path, expected: tuple, phase: str) -> None:
    """The same exact equality; on refusal identify only the first fixed role or config class."""
    locator_need(phase in ("PRE", "POST", "FINAL"), "LOCATOR_UNCLASSIFIED")
    observed = git_context(root)
    if observed == expected:
        return
    for ordinal in range(8):
        locator_need(observed[0][ordinal] == expected[0][ordinal], f"LOCATOR_GIT_CONTEXT_{phase}_ROW{ordinal}")
    locator_need(observed[1][0] == expected[1][0], f"LOCATOR_GIT_CONTEXT_{phase}_CONFIG_MARK")
    locator_need(observed[1][1] == expected[1][1], f"LOCATOR_GIT_CONTEXT_{phase}_CONFIG_BYTES")
    locator_need(observed[1][2] == expected[1][2], f"LOCATOR_GIT_CONTEXT_{phase}_WORKTREE_CONFIG")
    raise LocatorRefusal(f"LOCATOR_GIT_CONTEXT_{phase}_REPEAT")


def worktree_metadata(root: Path, relative: str) -> tuple:
    locator_need(locator_path(relative) == relative, "LOCATOR_PATH")
    path = root
    result = []
    components = relative.split("/")
    for index, name in enumerate(components):
        path = path / name
        row = path.lstat()
        locator_need(row.st_uid == os.geteuid() and not row.st_mode & 0o7022, "LOCATOR_WORKTREE")
        if index + 1 == len(components):
            locator_need(stat.S_ISREG(row.st_mode) and row.st_nlink == 1, "LOCATOR_WORKTREE")
        else:
            locator_need(stat.S_ISDIR(row.st_mode), "LOCATOR_WORKTREE")
        result.append((path, mark(row)))
    locator_need(path.resolve(strict=True) == path, "LOCATOR_WORKTREE")
    return tuple(result)


def git_args(args: tuple[str, ...]) -> str:
    locator_need(type(args) is tuple and all(type(value) is str for value in args), "LOCATOR_GIT_COMMAND")
    if args == ("rev-parse", "--verify", "HEAD^{commit}"):
        return "HEAD_VERIFY"
    if args == ("rev-parse", "--show-object-format"):
        return "OBJECT_FORMAT"
    if args == ("rev-parse", "--is-shallow-repository"):
        return "SHALLOW_STATE"
    if len(args) == 3 and args[:2] == ("rev-parse", "--verify"):
        locator_need(args[2].endswith("^{commit}"), "LOCATOR_GIT_COMMAND")
        native_commit(args[2][:-9])
        return "HISTORY_VERIFY"
    if len(args) == 4 and args[:2] == ("merge-base", "--is-ancestor"):
        native_commit(args[2])
        native_commit(args[3])
        return "ANCESTRY"
    if len(args) == 7 and args[:4] == ("ls-tree", "-r", "-z", "--full-tree") and args[5] == "--":
        native_commit(args[4])
        locator_need(locator_path(args[6]) == args[6], "LOCATOR_GIT_COMMAND")
        return "TREE_MEMBER"
    if len(args) == 5 and args[:4] == ("ls-files", "--stage", "-z", "--"):
        locator_need(locator_path(args[4]) == args[4], "LOCATOR_GIT_COMMAND")
        return "INDEX_MEMBER"
    raise LocatorRefusal("LOCATOR_GIT_COMMAND")


def git_natural_reason(role: str, rc: int) -> str | None:
    # Nonzero natural exit status remains a refusal. Only finite fixed classes
    # are emitted; arguments, paths, commits, stderr and report rows stay private.
    locator_need(role in GIT_COMMAND_CLASSES, "LOCATOR_GIT_COMMAND")
    if type(rc) is int and rc == 0:
        return None
    if type(rc) is int:
        if rc in (1, 128, 129):
            category = f"EXIT_{rc}"
        elif 1 <= rc <= 255:
            category = "EXIT_OTHER"
        elif -255 <= rc < 0:
            category = "SIGNAL"
        else:
            category = "OTHER"
    else:
        category = "OTHER"
    code = f"LOCATOR_GIT_COMMAND_{role}_{category}"
    locator_need(code in GIT_COMMAND_REASONS, "LOCATOR_GIT_COMMAND")
    return code


def git_output(root: Path, context: tuple, stock: tuple, args: tuple[str, ...], deadline: float) -> bytes:
    """One direct read-only Git child, privately bounded stdout and known retirement."""
    command_role = git_args(args)
    locator_need(
        hasattr(os, "pidfd_open") and hasattr(signal, "pidfd_send_signal") and time.monotonic() < deadline,
        "LOCATOR_GIT_DEADLINE",
    )
    locator_need(protected_git() == stock, "LOCATOR_GIT_CONTEXT_PRE_STOCK")
    git_context_repeat(root, context, "PRE")
    child = None
    pidfd = None
    natural = False
    close_ok = True
    output = bytearray()
    end = min(deadline, time.monotonic() + 5)
    try:
        locator_need(time.monotonic() < end, "LOCATOR_GIT_DEADLINE")
        child = subprocess.Popen(
            (str(LOCATOR_GIT), *LOCATOR_BASE, "--git-dir=" + str(root / ".git"), "--work-tree=" + str(root), *args),
            cwd=root,
            env=LOCATOR_ENV,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            shell=False,
            close_fds=True,
        )
        pidfd = os.pidfd_open(child.pid, 0)
        locator_need(
            fcntl.fcntl(pidfd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC and child.stdout is not None, "LOCATOR_GIT_RETIRE"
        )
        fd = child.stdout.fileno()
        os.set_blocking(fd, False)
        poller = select.poll()
        poller.register(fd, select.POLLIN | select.POLLHUP | select.POLLERR)
        while True:
            remaining = end - time.monotonic()
            locator_need(remaining > 0, "LOCATOR_GIT_DEADLINE")
            if not poller.poll(max(1, min(250, math.ceil(remaining * 1000)))):
                continue
            try:
                data = os.read(fd, min(4096, 1025 - len(output)))
            except BlockingIOError:
                continue
            if not data:
                break
            output.extend(data)
            locator_need(len(output) <= 1024, "LOCATOR_GIT_OUTPUT")
        remaining = end - time.monotonic()
        locator_need(remaining > 0, "LOCATOR_GIT_DEADLINE")
        rc = child.wait(timeout=remaining)
        natural = True
        reason = git_natural_reason(command_role, rc)
        locator_need(reason is None, reason or "LOCATOR_GIT_COMMAND")
    except subprocess.TimeoutExpired:
        raise LocatorRefusal("LOCATOR_GIT_DEADLINE") from None
    finally:
        if child is not None:
            if not natural:
                try:
                    # Only the still-held direct child identity may be retired on refusal.
                    if child.poll() is None and pidfd is not None:
                        with contextlib.suppress(ProcessLookupError):
                            signal.pidfd_send_signal(pidfd, signal.SIGKILL)
                    # Still require the direct wait below.
                    child.wait(timeout=2)
                except (OSError, subprocess.TimeoutExpired):
                    close_ok = False
            if child.stdout is not None:
                try:
                    fd = child.stdout.fileno()
                    child.stdout.close()
                    close_ok = closed(fd) and close_ok
                except (ValueError, OSError):
                    close_ok = False
        if pidfd is not None:
            try:
                os.close(pidfd)
                close_ok = closed(pidfd) and close_ok
            except OSError:
                close_ok = False
        locator_need(close_ok, "LOCATOR_GIT_RETIRE")
    locator_need(natural, "LOCATOR_GIT_CONTEXT_POST_NATURAL")
    locator_need(protected_git() == stock, "LOCATOR_GIT_CONTEXT_POST_STOCK")
    git_context_repeat(root, context, "POST")
    return bytes(output)


def tree_member(raw: bytes, path: str) -> tuple[bytes, bytes]:
    locator_need(locator_path(path) == path and type(raw) is bytes and len(raw) <= 1024, "LOCATOR_TREE")
    match = re.fullmatch(rb"(100644|100755) blob ([0-9a-f]{40})\t" + re.escape(path.encode("ascii")) + rb"\0", raw)
    locator_need(match is not None and match.group(2) != b"0" * 40, "LOCATOR_TREE")
    return match.group(1), match.group(2)


def index_member(raw: bytes, path: str, expected: tuple[bytes, bytes]) -> None:
    locator_need(locator_path(path) == path and type(raw) is bytes and len(raw) <= 1024, "LOCATOR_INDEX")
    match = re.fullmatch(rb"(100644|100755) ([0-9a-f]{40}) 0\t" + re.escape(path.encode("ascii")) + rb"\0", raw)
    locator_need(match is not None and match.groups() == expected, "LOCATOR_INDEX")


def prove_rows(lane: str, event: str, rows: list[dict], query, working) -> None:
    head = (event + "\n").encode("ascii")
    locator_need(
        query(("rev-parse", "--verify", "HEAD^{commit}")) == head
        and query(("rev-parse", "--show-object-format")) == b"sha1\n"
        and query(("rev-parse", "--is-shallow-repository")) == b"false\n",
        "LOCATOR_EVENT",
    )
    checked = {event}
    for row in rows:
        path, commit = row["path"], row["nativeCommit"]
        if commit not in checked:
            locator_need(
                query(("rev-parse", "--verify", commit + "^{commit}")) == (commit + "\n").encode("ascii"),
                "LOCATOR_NATIVE",
            )
            locator_need(query(("merge-base", "--is-ancestor", commit, event)) == b"", "LOCATOR_NATIVE")
            checked.add(commit)
        meta = working(path) if lane == "dir" else None
        member = tree_member(query(("ls-tree", "-r", "-z", "--full-tree", commit, "--", path)), path)
        if lane == "dir":
            locator_need(commit == event, "LOCATOR_NATIVE")
            index_member(query(("ls-files", "--stage", "-z", "--", path)), path, member)
            locator_need(working(path) == meta, "LOCATOR_WORKTREE")
    locator_need(query(("rev-parse", "--verify", "HEAD^{commit}")) == head, "LOCATOR_EVENT")


def locator_receipt(
    lane: str, scanner_rc: int, count: int | None, state: str, reason: str, rows: list[dict] | None = None
) -> dict:
    return {
        "lane": lane,
        "scannerRc": scanner_rc,
        "scannerExitPreserved": True,
        "reportedCount": count,
        "state": state,
        "reason": reason,
        "coverage": "UNASSESSED",
        "rows": [] if rows is None else rows,
    }


def observe_locator(root: Path, lane: str, scanner_rc: int, raw: bytes, count: int) -> dict:
    if count == 0:
        return locator_receipt(lane, scanner_rc, count, "NO_ROWS", "NO_REPORTED_ROWS")
    try:
        locator_need(scanner_rc == 1 and count <= MAX_LOCATORS, "LOCATOR_COUNT")
        locator_need(
            os.environ.get("GITHUB_REPOSITORY") == LOCATOR_REPOSITORY
            and os.environ.get("GITHUB_WORKSPACE") == str(root),
            "LOCATOR_EVENT",
        )
        event = native_commit(os.environ.get("GITHUB_SHA"))
        rows = locator_rows(lane, raw, count, event)
        stock = protected_git()
        context = git_context(root)
        deadline = time.monotonic() + 20
        prove_rows(
            lane,
            event,
            rows,
            lambda args: git_output(root, context, stock, args, deadline),
            lambda path: worktree_metadata(root, path),
        )
        locator_need(time.monotonic() < deadline, "LOCATOR_GIT_CONTEXT_FINAL_DEADLINE")
        locator_need(protected_git() == stock, "LOCATOR_GIT_CONTEXT_FINAL_STOCK")
        git_context_repeat(root, context, "FINAL")
        return locator_receipt(lane, scanner_rc, count, "LOCATORS_OBSERVED", "TRACKED_PATH_METADATA_ONLY", rows)
    except LocatorRefusal as exc:
        return locator_receipt(lane, scanner_rc, count, "HOLD", exc.code)
    except (OSError, ValueError, RecursionError, OverflowError, TypeError, IndexError):
        return locator_receipt(lane, scanner_rc, count, "HOLD", "LOCATOR_UNCLASSIFIED")


def observe_pair(
    root: Path, lane: str, scanner_rc: int, token: str, *, locators: bool = False
) -> tuple[dict, dict | None]:
    need(type(lane) is str and lane in REPORTS, "LANE")
    need(type(scanner_rc) is int and 0 <= scanner_rc <= 255, "SCANNER_RC")
    try:
        ident = validate_token(token, lane)
        with Directories(root) as dirs:
            need(dirs.identity() == ident, "PRECHECK")
            raw = private_report(dirs, lane)
            count = report_count(lane, raw)
            dirs.repeat()
            locator = None
            if locators:
                try:
                    locator = observe_locator(root, lane, scanner_rc, raw, count)
                except Exception:
                    locator = locator_receipt(lane, scanner_rc, count, "HOLD", "LOCATOR_UNCLASSIFIED")
                try:
                    locator_need(private_report(dirs, lane) == raw, "LOCATOR_REPORT_REPEAT")
                except (Refusal, LocatorRefusal, OSError, ValueError):
                    locator = locator_receipt(lane, scanner_rc, count, "HOLD", "LOCATOR_REPORT_REPEAT")
                dirs.repeat()
        if scanner_rc == 0:
            relation = "RC0_COUNT0" if count == 0 else "RC0_POSITIVE_UNEXPECTED"
        elif scanner_rc == 1:
            relation = "RC1_REPORTED_MATCHES" if count else "RC1_NO_REPORTED_MATCHES"
        else:
            relation = "OTHER_EXIT"
        return receipt(lane, scanner_rc, "REPORT_OBSERVED", count, relation), locator
    except Refusal as exc:
        return receipt(lane, scanner_rc, "HOLD", None, exc.code), (
            locator_receipt(lane, scanner_rc, None, "HOLD", "REPORT_UNASSESSED") if locators else None
        )
    except (OSError, ValueError, RecursionError, OverflowError, TypeError):
        return receipt(lane, scanner_rc, "HOLD", None, "UNCLASSIFIED"), (
            locator_receipt(lane, scanner_rc, None, "HOLD", "REPORT_UNASSESSED") if locators else None
        )


def observe(root: Path, lane: str, scanner_rc: int, token: str) -> dict:
    return observe_pair(root, lane, scanner_rc, token)[0]


# Additive count-only local all-ref history-membership diagnostic.
# The ordinary Gitleaks report/locator route above is unchanged.
MEMBERSHIP_MAX_REFS = 32
MEMBERSHIP_MAX_REF_BYTES = 16384
MEMBERSHIP_TOKEN_MAX = 2048
MEMBERSHIP_REF_ARGS = (
    "for-each-ref",
    "--sort=refname",
    "--format=%(objectname)%00%(refname)%00%(objecttype)%00%(*objectname)%00%(*objecttype)%00%(symref)",
)
MEMBERSHIP_MAIN_REFS = frozenset(("refs/heads/main", "refs/remotes/origin/main", "refs/remotes/origin/HEAD"))
MEMBERSHIP_REASONS = frozenset(
    (
        "REF_EMPTY",
        "REF_LIMIT",
        "REF_SHAPE",
        "REF_OBJECT",
        "REF_ORDER",
        "REF_NAME",
        "REF_TYPE",
        "REF_ALIAS",
        "REF_MAIN",
        "REF_CONTRADICTION",
        "REF_SUBSET",
        "ROW",
        "TREE",
        "HISTORY",
        "GIT_ARGS",
        "GIT_CONTEXT",
        "GIT_NONZERO",
        "GIT_OUTPUT",
        "GIT_TIME",
        "GIT_RETIRE",
        "EVENT",
        "TOKEN",
        "REPORT",
        "UNCLASSIFIED",
    )
)


class MembershipRefusal(ValueError):
    def __init__(self, code: str):
        super().__init__(code)
        self.code = code


class MembershipUnknown(RuntimeError):
    """A possibly entered Git owner or context retirement is not known closed."""


def membership_need(ok: bool, code: str) -> None:
    if ok is not True:
        raise MembershipRefusal(code)


def membership_native(value: str) -> str:
    membership_need(
        type(value) is str and re.fullmatch(r"[0-9a-f]{40}", value) is not None and value != "0" * 40, "REF_OBJECT"
    )
    return value


def membership_name(value: str) -> bool:
    if (
        type(value) is not str
        or len(value) > 256
        or re.fullmatch(r"(refs/heads/|refs/remotes/origin/|refs/tags/)[A-Za-z0-9._/-]+", value) is None
    ):
        return False
    return (
        ".." not in value
        and not value.endswith(".")
        and all(part and not part.startswith(".") and not part.endswith(".lock") for part in value.split("/"))
    )


def membership_refs(raw: bytes, event: str, *, allow_empty: bool, full: bool) -> tuple:
    membership_native(event)
    membership_need(type(raw) is bytes and type(allow_empty) is bool and type(full) is bool, "REF_SHAPE")
    membership_need(len(raw) <= MEMBERSHIP_MAX_REF_BYTES, "REF_LIMIT")
    if not raw:
        membership_need(allow_empty and not full, "REF_EMPTY")
        return ()
    membership_need(raw.endswith(b"\n") and all(x in (0, 10) or 32 <= x <= 126 for x in raw), "REF_SHAPE")
    lines = raw[:-1].split(b"\n")
    membership_need(len(lines) <= MEMBERSHIP_MAX_REFS, "REF_LIMIT")
    rows = []
    previous = ""
    for wire in lines:
        cells = wire.decode("ascii").split("\0")
        membership_need(len(cells) == 6, "REF_SHAPE")
        obj, name, kind, peeled, peeled_type, sym = cells
        membership_native(obj)
        membership_need(membership_name(name), "REF_NAME")
        membership_need(previous < name, "REF_ORDER")
        previous = name
        if kind == "tag":
            membership_need(name.startswith("refs/tags/") and peeled_type == "commit" and not sym, "REF_TYPE")
            membership_native(peeled)
        else:
            membership_need(kind == "commit" and not peeled and not peeled_type, "REF_TYPE")
        if sym:
            membership_need(
                name == "refs/remotes/origin/HEAD" and sym == "refs/remotes/origin/main" and kind == "commit",
                "REF_ALIAS",
            )
        else:
            membership_need(name != "refs/remotes/origin/HEAD", "REF_ALIAS")
        rows.append(tuple(cells))
    if full:
        mapping = {row[1]: row for row in rows}
        alias = mapping.get("refs/remotes/origin/HEAD")
        target = mapping.get("refs/remotes/origin/main")
        if alias is not None:
            membership_need(target is not None and alias[0] == target[0] and target[2] == "commit", "REF_ALIAS")
        found = [mapping[name] for name in MEMBERSHIP_MAIN_REFS if name in mapping]
        membership_need(bool(found) and all(row[0] == event and row[2] == "commit" for row in found), "REF_MAIN")
    return tuple(rows)


def membership_context(call, *args):
    try:
        return call(*args)
    except LocatorRefusal as exc:
        if exc.code in ("LOCATOR_GIT_RETIRE", "LOCATOR_GIT_CONTEXT_POST_NATURAL"):
            raise MembershipUnknown() from None
        raise MembershipRefusal("GIT_CONTEXT") from None
    except (OSError, subprocess.SubprocessError):
        # The inherited context reader may have entered a file/owner closure.
        raise MembershipUnknown() from None


def membership_args(args: tuple) -> tuple[str, int]:
    membership_need(type(args) is tuple and all(type(item) is str for item in args), "GIT_ARGS")
    if args == MEMBERSHIP_REF_ARGS:
        return "REFS", MEMBERSHIP_MAX_REF_BYTES
    if len(args) == 4 and args[:3] == MEMBERSHIP_REF_ARGS and args[3].startswith("--contains="):
        membership_native(args[3][11:])
        return "CONTAINS", MEMBERSHIP_MAX_REF_BYTES
    try:
        role = git_args(args)
    except LocatorRefusal:
        raise MembershipRefusal("GIT_ARGS") from None
    membership_need(
        role in ("HEAD_VERIFY", "OBJECT_FORMAT", "SHALLOW_STATE", "HISTORY_VERIFY", "ANCESTRY", "TREE_MEMBER"),
        "GIT_ARGS",
    )
    return role, 1024


def membership_qualify(child):
    if (
        type(child.pid) is not int
        or child.pid <= 0
        or child.stdout is None
        or child.stderr is None
        or child.stdout.closed
        or child.stderr.closed
    ):
        raise MembershipUnknown()
    pidfd = os.pidfd_open(child.pid, 0)
    descriptors = (child.stdout.fileno(), child.stderr.fileno(), pidfd)
    if (
        len(set(descriptors)) != 3
        or any(fcntl.fcntl(fd, fcntl.F_GETFD) != fcntl.FD_CLOEXEC for fd in descriptors)
        or any(not stat.S_ISFIFO(os.fstat(fd).st_mode) for fd in descriptors[:2])
    ):
        raise MembershipUnknown()
    witness = os.waitid(os.P_PIDFD, pidfd, os.WEXITED | os.WNOHANG | os.WNOWAIT)
    if witness is not None and witness.si_pid != child.pid:
        raise MembershipUnknown()
    return pidfd, descriptors[:2]


def membership_collect(child, descriptors, cap, end):
    pending = set(descriptors)
    buffers = {fd: bytearray() for fd in descriptors}
    caps = {descriptors[0]: cap, descriptors[1]: 1024}
    poller = select.poll()
    for fd in descriptors:
        os.set_blocking(fd, False)
        poller.register(fd, select.POLLIN | select.POLLHUP | select.POLLERR)
    while pending:
        remaining = end - time.monotonic()
        if remaining <= 0:
            raise MembershipRefusal("GIT_TIME")
        for fd, events in poller.poll(max(1, min(250, math.ceil(remaining * 1000)))):
            if fd not in pending or events & select.POLLNVAL:
                raise MembershipUnknown()
            try:
                raw = os.read(fd, min(4096, caps[fd] + 1 - len(buffers[fd])))
            except BlockingIOError:
                continue
            if not raw:
                poller.unregister(fd)
                pending.remove(fd)
            else:
                buffers[fd].extend(raw)
                membership_need(len(buffers[fd]) <= caps[fd], "GIT_OUTPUT")
    remaining = end - time.monotonic()
    if remaining <= 0:
        raise MembershipRefusal("GIT_TIME")
    try:
        rc = child.wait(timeout=remaining)
    except subprocess.TimeoutExpired:
        raise MembershipRefusal("GIT_TIME") from None
    if type(rc) is not int or child.returncode != rc:
        raise MembershipUnknown()
    return rc, bytes(buffers[descriptors[0]]), bytes(buffers[descriptors[1]])


def membership_signal_direct(pidfd):
    try:
        signal.pidfd_send_signal(pidfd, signal.SIGKILL)
    except ProcessLookupError:
        return


def membership_retire(child, pidfd, descriptors, *, natural: bool):
    try:
        if not natural:
            if child.returncode is None:
                membership_signal_direct(pidfd)
            rc = child.wait(timeout=2)
            if type(rc) is not int or child.returncode != rc:
                raise MembershipUnknown()
        for stream, fd in zip((child.stdout, child.stderr), descriptors, strict=True):
            if stream.fileno() != fd or stream.close() is not None or not stream.closed or not closed(fd):
                raise MembershipUnknown()
        if os.close(pidfd) is not None or not closed(pidfd):
            raise MembershipUnknown()
    except Exception:
        raise MembershipUnknown() from None


def membership_transport(root: Path, context: tuple, stock: tuple, args: tuple, deadline: float) -> tuple:
    role, cap = membership_args(args)
    membership_need(
        hasattr(os, "pidfd_open")
        and hasattr(os, "P_PIDFD")
        and hasattr(os, "waitid")
        and hasattr(signal, "pidfd_send_signal")
        and time.monotonic() < deadline
        and signal.getsignal(signal.SIGCHLD) == signal.SIG_DFL
        and len(os.listdir("/proc/self/task")) == 1,
        "GIT_CONTEXT",
    )
    membership_need(membership_context(protected_git) == stock, "GIT_CONTEXT")
    membership_context(git_context_repeat, root, context, "PRE")
    end = min(deadline, time.monotonic() + 5)
    membership_need(time.monotonic() < end, "GIT_TIME")
    # Constructor entry is potentially entered. No cleanup or successor with an
    # unqualified child, even if a convenient exception would suggest no child.
    try:
        child = subprocess.Popen(
            (str(LOCATOR_GIT), *LOCATOR_BASE, "--git-dir=" + str(root / ".git"), "--work-tree=" + str(root), *args),
            cwd=root,
            env=LOCATOR_ENV,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            shell=False,
            close_fds=True,
        )
        pidfd, descriptors = membership_qualify(child)
    except Exception:
        raise MembershipUnknown() from None
    natural = False
    try:
        rc, output, error = membership_collect(child, descriptors, cap, end)
        natural = True
    except MembershipRefusal:
        membership_retire(child, pidfd, descriptors, natural=False)
        raise
    except Exception:
        membership_retire(child, pidfd, descriptors, natural=False)
        raise MembershipUnknown() from None
    membership_retire(child, pidfd, descriptors, natural=natural)
    membership_need(error == b"", "GIT_NONZERO")
    membership_need(time.monotonic() < deadline, "GIT_TIME")
    membership_need(membership_context(protected_git) == stock, "GIT_CONTEXT")
    membership_context(git_context_repeat, root, context, "POST")
    membership_need(type(rc) is int and (rc == 0 or role == "ANCESTRY" and rc == 1), "GIT_NONZERO")
    return rc, output


def membership_query(query, args: tuple) -> tuple:
    role, cap = membership_args(args)
    result = query(args)
    membership_need(type(result) is tuple and len(result) == 2, "GIT_OUTPUT")
    rc, raw = result
    membership_need(type(rc) is int and (rc == 0 or role == "ANCESTRY" and rc == 1), "GIT_NONZERO")
    membership_need(type(raw) is bytes and len(raw) <= cap, "GIT_OUTPUT")
    if role == "ANCESTRY":
        membership_need(raw == b"", "GIT_OUTPUT")
    return rc, raw


def membership_snapshot(query, event: str) -> tuple:
    expected = (event + "\n").encode("ascii")
    membership_need(
        membership_query(query, ("rev-parse", "--verify", "HEAD^{commit}")) == (0, expected)
        and membership_query(query, ("rev-parse", "--show-object-format")) == (0, b"sha1\n")
        and membership_query(query, ("rev-parse", "--is-shallow-repository")) == (0, b"false\n"),
        "EVENT",
    )
    _, raw = membership_query(query, MEMBERSHIP_REF_ARGS)
    refs = membership_refs(raw, event, allow_empty=False, full=True)
    return raw, refs


def membership_counts(event: str, rows: list, refs: tuple, query) -> tuple:
    membership_native(event)
    membership_need(type(rows) is list and 0 < len(rows) <= MAX_LOCATORS and type(refs) is tuple, "ROW")
    cache = {event: "main"}
    counts = {"main": 0, "nonmain": 0, "unknown": 0}
    distinct = set()
    for row in rows:
        membership_need(type(row) is dict and "path" in row and "nativeCommit" in row, "ROW")
        path, commit = row["path"], row["nativeCommit"]
        try:
            membership_need(locator_path(path) == path, "ROW")
        except LocatorRefusal:
            raise MembershipRefusal("ROW") from None
        membership_native(commit)
        distinct.add(commit)
        if commit not in cache:
            membership_need(
                membership_query(query, ("rev-parse", "--verify", commit + "^{commit}"))
                == (0, (commit + "\n").encode("ascii")),
                "HISTORY",
            )
            rc, _ = membership_query(query, ("merge-base", "--is-ancestor", commit, event))
            if rc == 0:
                cache[commit] = "main"
            else:
                _, raw = membership_query(query, (*MEMBERSHIP_REF_ARGS, "--contains=" + commit))
                matches = membership_refs(raw, event, allow_empty=True, full=False)
                membership_need(all(row in refs for row in matches), "REF_SUBSET")
                membership_need(all(row[1] not in MEMBERSHIP_MAIN_REFS for row in matches), "REF_CONTRADICTION")
                cache[commit] = "nonmain" if matches else "unknown"
        _, member = membership_query(query, ("ls-tree", "-r", "-z", "--full-tree", commit, "--", path))
        try:
            tree_member(member, path)
        except LocatorRefusal:
            raise MembershipRefusal("TREE") from None
        counts[cache[commit]] += 1
    membership_need(sum(counts.values()) == len(rows), "ROW")
    return counts["main"], counts["nonmain"], counts["unknown"], len(distinct)


def membership_digest(value: object) -> str:
    def normalize(item):
        if type(item) is bytes:
            return ["bytes", len(item), hashlib.sha256(item).hexdigest()]
        if type(item) is type(Path("/")):
            return ["path", str(item)]
        if item is None or type(item) in (str, int, bool):
            return item
        membership_need(type(item) in (tuple, list), "GIT_CONTEXT")
        return [normalize(child) for child in item]

    return hashlib.sha256(canonical_token(normalize(value)).encode("ascii")).hexdigest()


def membership_event(root: Path) -> str:
    membership_need(
        os.environ.get("GITHUB_REPOSITORY") == LOCATOR_REPOSITORY
        and os.environ.get("GITHUB_WORKSPACE") == str(root)
        and os.environ.get("GITHUB_REF") == "refs/heads/main",
        "EVENT",
    )
    return membership_native(os.environ.get("GITHUB_SHA"))


def before_membership(root: Path) -> str:
    event = membership_event(root)
    base = before(root, "git")
    stock = membership_context(protected_git)
    context = membership_context(git_context, root)
    deadline = time.monotonic() + 20

    def query(args):
        return membership_transport(root, context, stock, args, deadline)

    raw, refs = membership_snapshot(query, event)
    membership_need(time.monotonic() < deadline and membership_context(protected_git) == stock, "GIT_CONTEXT")
    membership_context(git_context_repeat, root, context, "FINAL")
    token = canonical_token(
        {
            "schema": "GITLEAKS_MEMBERSHIP_R1",
            "baseToken": base,
            "eventSHA256": hashlib.sha256(event.encode("ascii")).hexdigest(),
            "stockSHA256": membership_digest(stock),
            "contextSHA256": membership_digest(context),
            "refsSHA256": hashlib.sha256(raw).hexdigest(),
            "refCount": len(refs),
        }
    )
    membership_need(len(token) <= MEMBERSHIP_TOKEN_MAX, "TOKEN")
    return token


def membership_token(token: str) -> dict:
    membership_need(type(token) is str and 0 < len(token) <= MEMBERSHIP_TOKEN_MAX, "TOKEN")
    try:
        row = json.loads(token, object_pairs_hook=strict_pairs, parse_constant=reject_constant)
    except (ValueError, RecursionError, OverflowError):
        raise MembershipRefusal("TOKEN") from None
    keys = {"schema", "baseToken", "eventSHA256", "stockSHA256", "contextSHA256", "refsSHA256", "refCount"}
    membership_need(
        type(row) is dict
        and set(row) == keys
        and row["schema"] == "GITLEAKS_MEMBERSHIP_R1"
        and type(row["baseToken"]) is str
        and canonical_token(row) == token,
        "TOKEN",
    )
    membership_need(type(row["refCount"]) is int and 0 < row["refCount"] <= MEMBERSHIP_MAX_REFS, "TOKEN")
    membership_need(
        all(
            type(row[k]) is str and re.fullmatch(r"[0-9a-f]{64}", row[k]) is not None
            for k in ("eventSHA256", "stockSHA256", "contextSHA256", "refsSHA256")
        ),
        "TOKEN",
    )
    return row


def membership_receipt(scanner_rc: int, state: str, reason: str, count, classes=None) -> dict:
    membership_need(
        type(scanner_rc) is int
        and 0 <= scanner_rc <= 255
        and type(state) is str
        and state in ("HOLD", "UNKNOWN", "MEMBERSHIP_OBSERVED", "MEMBERSHIP_UNRESOLVED")
        and (reason in MEMBERSHIP_REASONS or reason == "TRACKED_PATH_AND_REF_MEMBERSHIP_ONLY")
        and (count is None or type(count) is int and 0 <= count <= MAX_FINDINGS),
        "REPORT",
    )
    if state in ("HOLD", "UNKNOWN"):
        membership_need(classes is None and (state != "UNKNOWN" or reason == "GIT_RETIRE"), "REPORT")
    else:
        membership_need(
            scanner_rc == 1
            and type(count) is int
            and 0 < count <= MAX_LOCATORS
            and type(classes) is tuple
            and len(classes) == 4
            and all(type(x) is int and 0 <= x <= count for x in classes)
            and sum(classes[:3]) == count
            and 0 < classes[3] <= count
            and (state == "MEMBERSHIP_UNRESOLVED") == (classes[2] > 0),
            "REPORT",
        )
    main_rows, nonmain, unknown, commits = (None, None, None, None) if classes is None else classes
    return {
        "schema": "GITLEAKS_MEMBERSHIP_R1",
        "scannerRc": scanner_rc,
        "scannerExitPreserved": True,
        "state": state,
        "reason": reason,
        "reportedCount": count,
        "mainRows": main_rows,
        "nonmainRows": nonmain,
        "unknownRows": unknown,
        "distinctCommits": commits,
        "coverage": "UNASSESSED",
        "secretValidity": "UNASSESSED",
    }


def after_membership(root: Path, scanner_rc: int, token: str) -> dict:
    count = None
    sticky_unknown = False

    def sticky(call, *args):
        nonlocal sticky_unknown
        try:
            return call(*args)
        except MembershipUnknown:
            sticky_unknown = True
            raise

    try:
        membership_need(type(scanner_rc) is int and 0 <= scanner_rc <= 255, "REPORT")
        record = membership_token(token)
        event = membership_event(root)
        membership_need(hashlib.sha256(event.encode("ascii")).hexdigest() == record["eventSHA256"], "EVENT")
        ident = validate_token(record["baseToken"], "git")
        with Directories(root) as dirs:
            membership_need(dirs.identity() == ident, "REPORT")
            private = private_report(dirs, "git")
            count = report_count("git", private)
            dirs.repeat()
            membership_need(scanner_rc == 1 and 0 < count <= MAX_LOCATORS, "REPORT")
            rows = locator_rows("git", private, count, event)
            stock = sticky(membership_context, protected_git)
            context = sticky(membership_context, git_context, root)
            membership_need(
                membership_digest(stock) == record["stockSHA256"]
                and membership_digest(context) == record["contextSHA256"],
                "GIT_CONTEXT",
            )
            deadline = time.monotonic() + 20

            def query(args):
                return sticky(membership_transport, root, context, stock, args, deadline)

            raw, refs = membership_snapshot(query, event)
            membership_need(
                hashlib.sha256(raw).hexdigest() == record["refsSHA256"] and len(refs) == record["refCount"],
                "REF_SUBSET",
            )
            classes = membership_counts(event, rows, refs, query)
            membership_need(membership_snapshot(query, event) == (raw, refs), "REF_SUBSET")
            membership_need(
                time.monotonic() < deadline and sticky(membership_context, protected_git) == stock, "GIT_CONTEXT"
            )
            sticky(membership_context, git_context_repeat, root, context, "FINAL")
            membership_need(private_report(dirs, "git") == private, "REPORT")
            dirs.repeat()
        state = "MEMBERSHIP_UNRESOLVED" if classes[2] else "MEMBERSHIP_OBSERVED"
        return membership_receipt(scanner_rc, state, "TRACKED_PATH_AND_REF_MEMBERSHIP_ONLY", count, classes)
    except MembershipUnknown:
        raise
    except MembershipRefusal as exc:
        if sticky_unknown:
            raise MembershipUnknown() from None
        return membership_receipt(scanner_rc, "HOLD", exc.code, count)
    except (Refusal, LocatorRefusal, OSError, ValueError, RecursionError, OverflowError, TypeError, IndexError):
        if sticky_unknown:
            raise MembershipUnknown() from None
        return membership_receipt(scanner_rc, "HOLD", "UNCLASSIFIED", count)
    except Exception:
        if sticky_unknown:
            raise MembershipUnknown() from None
        raise


def public_locator_counts(lane: str, scanner_rc: int, report: object, locator: object, *, event: object = None) -> dict:
    """Summarize already-qualified private locators without printing or retaining their identities."""
    need(type(lane) is str and lane in REPORTS, "LANE")
    need(type(scanner_rc) is int and 0 <= scanner_rc <= 255, "SCANNER_RC")
    result = {
        "schema": "GITLEAKS_LOCATOR_PUBLIC_COUNTS_R2",
        "lane": lane,
        "scannerRc": scanner_rc,
        "scannerExitPreserved": True,
        "reportedCount": None,
        "metadataEligibleCount": None,
        "distinctCommitCount": None,
        "distinctRuleCount": None,
        "distinctPathDigestCount": None,
        "distinctPrivateGroupCount": None,
        "state": "HOLD",
        "reason": "METADATA_SCHEMA",
        "coverage": "UNASSESSED",
        "credentialValidity": "UNASSESSED",
    }

    def exact_fields(value: object, fields: set[str]) -> bool:
        return type(value) is dict and all(type(key) is str for key in value) and value.keys() == fields

    def joined(value: dict) -> bool:
        return (
            type(value["lane"]) is str
            and value["lane"] == lane
            and type(value["scannerRc"]) is int
            and value["scannerRc"] == scanner_rc
            and value["scannerExitPreserved"] is True
            and type(value["state"]) is str
            and type(value["reason"]) is str
            and type(value["coverage"]) is str
            and value["coverage"] == "UNASSESSED"
        )

    def hold_counts(reason: str) -> dict:
        return dict(result, reason=reason)

    common = {"lane", "scannerRc", "scannerExitPreserved", "reportedCount", "state", "reason", "coverage"}
    if not exact_fields(report, common | {"reportPresence"}) or not joined(report):
        return result
    if type(report["reportPresence"]) is not str:
        return result
    count = report["reportedCount"]
    if report["state"] != "REPORT_OBSERVED":
        if report["state"] == "HOLD" and count is None:
            return hold_counts("REPORT_UNASSESSED")
        return result
    if report["reportPresence"] != "PRESENT" or type(count) is not int or not 0 <= count <= MAX_FINDINGS:
        return result
    relation = (
        "RC0_COUNT0"
        if scanner_rc == 0 and count == 0
        else "RC0_POSITIVE_UNEXPECTED"
        if scanner_rc == 0
        else "RC1_REPORTED_MATCHES"
        if scanner_rc == 1 and count
        else "RC1_NO_REPORTED_MATCHES"
        if scanner_rc == 1
        else "OTHER_EXIT"
    )
    if report["reason"] != relation:
        return result
    result["reportedCount"] = count
    if not (scanner_rc == 0 and count == 0 or scanner_rc == 1 and count > 0):
        return hold_counts("RC_COUNT_NOT_EXACT")
    if not exact_fields(locator, common | {"rows"}) or not joined(locator):
        return result
    if type(locator["reportedCount"]) is not int or locator["reportedCount"] != count:
        return result
    rows = locator["rows"]
    if type(rows) is not list:
        return result
    if count == 0:
        if locator["state"] != "NO_ROWS" or locator["reason"] != "NO_REPORTED_ROWS" or rows:
            return hold_counts("LOCATOR_NOT_QUALIFIED")
        return dict(
            result,
            metadataEligibleCount=0,
            distinctCommitCount=0,
            distinctRuleCount=0,
            distinctPathDigestCount=0,
            distinctPrivateGroupCount=0,
            state="NO_REPORTED_ROWS",
            reason="NO_REPORTED_ROWS",
        )
    if (
        count > MAX_LOCATORS
        or locator["state"] != "LOCATORS_OBSERVED"
        or locator["reason"] != "TRACKED_PATH_METADATA_ONLY"
        or len(rows) != count
    ):
        return hold_counts("LOCATOR_NOT_QUALIFIED")

    # The existing private owner has already proved same-event tracked ordinary-path membership.
    # These groups are transient; neither the keys nor the canonical path or coordinates are returned.
    groups: dict[tuple[str, str, str], int] = {}
    paths_by_digest: dict[str, str] = {}
    seen = set()
    try:
        if lane == "dir":
            event = native_commit(event)
        fields = {"ruleId", "path", "nativeCommit", "startLine", "endLine", "startColumn", "endColumn"}
        for row in rows:
            if not exact_fields(row, fields):
                return result
            rule = row["ruleId"]
            if type(rule) is not str or rule not in RULE_IDS:
                return result
            path = locator_path(row["path"])
            commit = native_commit(row["nativeCommit"])
            if path != row["path"] or lane == "dir" and commit != event:
                return result
            positions = tuple(row[key] for key in ("startLine", "endLine", "startColumn", "endColumn"))
            if not all(type(value) is int and 1 <= value <= 2147483647 for value in positions):
                return result
            start, end, left, right = positions
            if start > end or start == end and left > right:
                return result
            raw_key = (commit, rule, path, *positions)
            if raw_key in seen:
                return hold_counts("LOCATOR_NOT_QUALIFIED")
            seen.add(raw_key)
            digest = hashlib.sha256(path.encode("ascii")).hexdigest()
            if type(digest) is not str or re.fullmatch(r"[0-9a-f]{64}", digest) is None:
                return result
            if digest in paths_by_digest and paths_by_digest[digest] != path:
                return result
            paths_by_digest[digest] = path
            key = (commit, rule, digest)
            groups[key] = groups.get(key, 0) + 1
    except (LocatorRefusal, ValueError, TypeError, OverflowError):
        return result
    if sum(groups.values()) != count:
        return result
    summary = dict(
        result,
        metadataEligibleCount=count,
        distinctCommitCount=len({key[0] for key in groups}),
        distinctRuleCount=len({key[1] for key in groups}),
        distinctPathDigestCount=len(paths_by_digest),
        distinctPrivateGroupCount=len(groups),
        state="METADATA_COUNTS_OBSERVED",
        reason="TRACKED_PATH_METADATA_ONLY",
    )
    return summary if len(canonical_token(summary)) <= 2048 else result


def main(argv: list[str]) -> int:
    if argv == ["before-membership", "git"]:
        try:
            print(before_membership(Path.cwd()), flush=True)
            return 0
        except MembershipUnknown:
            return 79
        except Exception:
            return 78
    if len(argv) == 4 and argv[:2] == ["after-membership", "git"]:
        if re.fullmatch(r"0|[1-9][0-9]{0,2}", argv[2]) is None or int(argv[2]) > 255:
            return 78
        try:
            result = after_membership(Path.cwd(), int(argv[2]), argv[3])
        except MembershipUnknown:
            result = membership_receipt(int(argv[2]), "UNKNOWN", "GIT_RETIRE", None)
            print("GITLEAKS_NONMAIN_MEMBERSHIP " + canonical_token(result), flush=True)
            return 79
        except Exception:
            result = membership_receipt(int(argv[2]), "HOLD", "UNCLASSIFIED", None)
        print("GITLEAKS_NONMAIN_MEMBERSHIP " + canonical_token(result), flush=True)
        return 0
    if len(argv) == 2 and argv[0] == "before" and argv[1] in REPORTS:
        try:
            print(before(Path.cwd(), argv[1]), flush=True)
            return 0
        except Exception:
            return 78
    if len(argv) in (4, 5) and argv[0] == "after" and argv[1] in REPORTS:
        locators = len(argv) == 5 and argv[4] == "locators"
        if len(argv) == 5 and not locators:
            return 78
        if re.fullmatch(r"0|[1-9][0-9]{0,2}", argv[2]) is None or int(argv[2]) > 255:
            return 78
        try:
            result, locator = observe_pair(Path.cwd(), argv[1], int(argv[2]), argv[3], locators=locators)
        except Exception:
            result = receipt(argv[1], int(argv[2]), "HOLD", None, "UNCLASSIFIED")
            locator = locator_receipt(argv[1], int(argv[2]), None, "HOLD", "REPORT_UNASSESSED") if locators else None
        print("GITLEAKS_REPORT_OBSERVATION " + canonical_token(result), flush=True)
        if locators:
            counts = public_locator_counts(
                argv[1],
                int(argv[2]),
                result,
                locator,
                event=os.environ.get("GITHUB_SHA") if argv[1] == "dir" else None,
            )
            print("GITLEAKS_LOCATOR_OBSERVATION " + canonical_token(counts), flush=True)
        return 0
    return 78


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
