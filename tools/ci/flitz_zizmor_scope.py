"""Original tracked workflow scope and unchanged zizmor SARIF admission.

No scanner import, installation, report rewrite, upload, finding suppression,
repository execution or history access. Hosting and upload are separate steps.
"""

import hashlib
import io
import json
import os
import re
import select
import stat
import subprocess
import sys
import time
import zipfile
from email.parser import BytesParser
from email.policy import default
from pathlib import Path

REPOS = {"strmt7/FlitzZip": "sha1", "strmt7/FlitzFS": "sha1", "strmt7/FlitzRAM": "sha256"}
WF = ".github/workflows/"
OWN = WF + "flitz-workflow-security.yml"
LOCK = ".github/requirements/requirements-zizmor-linux.txt"
ACTOR = "tools/ci/flitz_zizmor_scope.py"
TEST = "tools/ci/test_flitz_zizmor_scope.py"
CONFIG = (".github/zizmor.yml", ".github/zizmor.yaml", "zizmor.yml", "zizmor.yaml")
PATH = re.compile(r"\.github/workflows/[A-Za-z0-9][A-Za-z0-9._-]{0,127}\.ya?ml\Z")
RULE = re.compile(r"zizmor/[a-z0-9][a-z0-9-]{0,95}\Z")
VERSION = "1.33.1"
WHEEL = "zizmor-1.33.1-py3-none-manylinux_2_28_x86_64.whl"
WHEEL_SHA = "49eb92a95347e7da58c3123e4d5b297dbb6fe8ecc328e9db68df14c08e25e151"
LOCK_SHA = "eb430659131c4bd266b86afc3a3c1107df5a99b3822acbb2fece57cf1624fd72"
LICENSE_SHA = "a6fd1bd18da7cec8284639d5b0d351b90934317be1b9f9ea94a077621c6f35af"
SCHEMA = "https://docs.oasis-open.org/sarif/sarif/v2.1.0/os/schemas/sarif-schema-2.1.0.json"
FILE_CAP = 1024 * 1024
TREE_CAP = 256 * 1024
TOTAL_CAP = 16 * 1024 * 1024
REPORT_CAP = 8 * 1024 * 1024
MAX_FILES = 256
MAX_RESULTS = 5000

# Exact public audit family names from zizmor v1.33.1's documented catalogue.
# Never echo a report's identifiers; unmatched names have one closed bucket.
KNOWN_RULE_FAMILIES = (
    "adhoc-packages",
    "anonymous-definition",
    "archived-uses",
    "artipacked",
    "bot-conditions",
    "cache-poisoning",
    "concurrency-limits",
    "dangerous-triggers",
    "dangerous-checkout",
    "dependabot-cooldown",
    "dependabot-execution",
    "excessive-permissions",
    "forbidden-uses",
    "github-app",
    "github-env",
    "hardcoded-container-credentials",
    "impostor-commit",
    "insecure-commands",
    "insecure-url-scheme",
    "known-vulnerable-actions",
    "misfeature",
    "obfuscation",
    "overprovisioned-secrets",
    "ref-confusion",
    "ref-version-mismatch",
    "secrets-inherit",
    "secrets-outside-env",
    "self-hosted-runner",
    "self-repository",
    "stale-action-refs",
    "superfluous-actions",
    "template-injection",
    "typosquat-uses",
    "undocumented-permissions",
    "unpinned-images",
    "unpinned-tools",
    "unpinned-uses",
    "unredacted-secrets",
    "unsound-condition",
    "unsound-contains",
    "unsound-ternary",
    "use-trusted-publishing",
)
RULE_FAMILY = {"zizmor/" + name: name.upper().replace("-", "_") for name in KNOWN_RULE_FAMILIES}
FAMILY_LABELS = tuple(RULE_FAMILY.values()) + ("UNKNOWN",)
NATIVE_SEVERITIES = ("informational", "low", "medium", "high", "unknown")
# Exact upstream v1.33.1 finding enum and SARIF result mapping.
SOURCE_SEVERITY = {
    "Informational": ("review", "note", "informational"),
    "Low": ("fail", "note", "low"),
    "Medium": ("fail", "warning", "medium"),
    "High": ("fail", "error", "high"),
}


class Hold(ValueError):
    """Fixed typed refusal; never include a source, URI, or report body."""


def need(ok, reason):
    if not ok:
        raise Hold(reason)


def digest(body):
    return hashlib.sha256(body).hexdigest()


def native(body, fmt):
    need(fmt in ("sha1", "sha256"), "NATIVE_FORMAT")
    return hashlib.new(fmt, b"blob " + str(len(body)).encode("ascii") + b"\0" + body).hexdigest()


def canonical(value):
    return (json.dumps(value, ensure_ascii=True, sort_keys=True, separators=(",", ":")) + "\n").encode()


def unique_object(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "JSON_DUPLICATE")
        out[key] = value
    return out


def reject_constant(_value):
    raise Hold("JSON_CONSTANT")


def parse_json(raw, cap):
    need(type(raw) is bytes and 0 < len(raw) <= cap, "JSON_EXTENT")
    # Conservative structural work ceiling, including punctuation in strings.
    need(sum(raw.count(bytes((item,))) for item in (91, 123, 44, 58)) <= 500000, "JSON_WORK")
    return json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=unique_object, parse_constant=reject_constant)


def mark(info):
    return (
        info.st_dev,
        info.st_ino,
        info.st_mode,
        info.st_nlink,
        info.st_uid,
        info.st_gid,
        info.st_size,
        info.st_mtime_ns,
        info.st_ctime_ns,
    )


def directory(path):
    need(path.is_absolute() and path.resolve(strict=True) == path, "DIRECTORY_PATH")
    info = path.lstat()
    need(stat.S_ISDIR(info.st_mode), "DIRECTORY_TYPE")
    return mark(info)


def read_exact(fd, size):
    os.lseek(fd, 0, os.SEEK_SET)
    result = bytearray()
    while len(result) < size:
        block = os.read(fd, min(65536, size - len(result)))
        need(bool(block), "FILE_SHORT")
        result.extend(block)
    need(os.read(fd, 1) == b"", "FILE_EOF")
    return bytes(result)


def held(path, cap):
    need(path.is_absolute() and path.resolve(strict=True) == path, "FILE_PATH")
    first = path.lstat()
    need(stat.S_ISREG(first.st_mode) and first.st_nlink == 1 and 0 < first.st_size <= cap, "FILE_SHAPE")
    expected = mark(first)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
    try:
        need(mark(os.fstat(fd)) == expected, "FILE_FIRST")
        a = read_exact(fd, first.st_size)
        need(read_exact(fd, first.st_size) == a, "FILE_REPEAT")
        need(mark(os.fstat(fd)) == expected == mark(path.lstat()), "FILE_MARK")
    finally:
        os.close(fd)
    need(mark(path.lstat()) == expected, "FILE_POST")
    return a


def write_once(path, body):
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600)
    try:
        pending = memoryview(body)
        while pending:
            n = os.write(fd, pending)
            need(n > 0, "WRITE_PROGRESS")
            pending = pending[n:]
    finally:
        os.close(fd)
    need(held(path, max(1, len(body))) == body, "WRITE_REPEAT")


def git_bytes(root, args, cap):
    env = {
        "PATH": "/usr/bin:/bin",
        "LC_ALL": "C",
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": "/dev/null",
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_NO_LAZY_FETCH": "1",
        "GIT_TERMINAL_PROMPT": "0",
        "GIT_OPTIONAL_LOCKS": "0",
    }
    proc = subprocess.Popen(
        ["/usr/bin/git", *args],
        cwd=root,
        env=env,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        close_fds=True,
    )
    deadline = time.monotonic() + 15
    output = bytearray()
    try:
        need(proc.stdout is not None, "GIT_PIPE")
        fd = proc.stdout.fileno()
        while True:
            remaining = deadline - time.monotonic()
            need(remaining > 0 and bool(select.select([fd], [], [], remaining)[0]), "GIT_DEADLINE")
            chunk = os.read(fd, min(65536, cap + 1 - len(output)))
            if not chunk:
                break
            output.extend(chunk)
            need(len(output) <= cap, "GIT_OUTPUT_CAP")
        need(proc.wait(timeout=max(0.01, deadline - time.monotonic())) == 0, "GIT_RESULT")
        return bytes(output)
    finally:
        # Direct child only. A wait/kill/close exception remains a HOLD; no
        # successor scanner or publisher runs after a failed gate.
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=5)
        if proc.stdout is not None:
            proc.stdout.close()


def tree_rows(raw, fmt):
    need(fmt in ("sha1", "sha256"), "NATIVE_FORMAT")
    width = 40 if fmt == "sha1" else 64
    need(type(raw) is bytes and 0 < len(raw) <= TREE_CAP and raw.endswith(b"\0"), "TREE_EXTENT")
    rows = {}
    needle = re.compile(rb"100644 blob ([a-f0-9]{%d}) +([0-9]+)\t(.+)" % width)
    for record in raw[:-1].split(b"\0"):
        match = needle.fullmatch(record)
        need(match is not None, "TREE_ROLE")
        oid, size, path = match.groups()
        name = path.decode("ascii", "strict")
        need(PATH.fullmatch(name) is not None and name not in rows and 0 < int(size) <= FILE_CAP, "TREE_PATH")
        rows[name] = (oid.decode(), int(size))
        need(len(rows) <= MAX_FILES, "TREE_COUNT")
    need(OWN in rows and sum(size for _, size in rows.values()) <= TOTAL_CAP, "TREE_SCOPE")
    return dict(sorted(rows.items()))


def bound_context(env):
    repo = env.get("GITHUB_REPOSITORY")
    need(
        repo in REPOS
        and env.get("GITHUB_REF") == "refs/heads/main"
        and env.get("FLITZ_PUBLIC") == "false"
        and env.get("GITHUB_ACTIONS") == "true"
        and env.get("RUNNER_ENVIRONMENT") == "github-hosted"
        and env.get("RUNNER_OS") == "Linux"
        and env.get("RUNNER_ARCH") == "X64"
        and env.get("GITHUB_EVENT_NAME") in ("push", "schedule", "workflow_dispatch")
        and env.get("GITHUB_WORKFLOW_REF") == repo + "/" + OWN + "@refs/heads/main",
        "EVENT",
    )
    fmt = REPOS[repo]
    head = env.get("GITHUB_SHA", "")
    width = 40 if fmt == "sha1" else 64
    need(
        re.fullmatch(rf"[a-f0-9]{{{width}}}", head) is not None
        and head != "0" * width
        and head == env.get("GITHUB_WORKFLOW_SHA"),
        "SUBJECT",
    )
    run = env.get("GITHUB_RUN_ID", "")
    attempt = env.get("GITHUB_RUN_ATTEMPT", "")
    need(
        re.fullmatch(r"[1-9][0-9]{0,31}", run) is not None and re.fullmatch(r"[1-9][0-9]{0,3}", attempt) is not None,
        "RUN",
    )
    root = Path(env["GITHUB_WORKSPACE"])
    temp = Path(env["RUNNER_TEMP"])
    directory(root)
    directory(temp)
    need(not root.is_relative_to(temp) and not temp.is_relative_to(root), "ROOT_RELATION")
    scratch = temp / ("flitz-zizmor-" + run + "-" + attempt)
    directory(scratch)
    need(stat.S_IMODE(scratch.lstat().st_mode) == 0o700 and scratch.lstat().st_uid == os.getuid(), "SCRATCH")
    return repo, fmt, head, root, scratch


def observe(repo, fmt, head, root):
    def get(args, cap=4096):
        return git_bytes(root, args, cap)

    need(
        get(["rev-parse", "--verify", "HEAD"]).decode().strip() == head
        and get(["rev-parse", "--show-object-format=storage"]).decode().strip() == fmt,
        "CHECKOUT",
    )
    tree = get(["rev-parse", "--verify", "HEAD^{tree}"]).decode().strip()
    need(re.fullmatch(rf"[a-f0-9]{{{len(head)}}}", tree) is not None, "TREE_ID")
    # No configuration that disables/remaps/ignores audits is admitted.
    need(
        get(["ls-tree", "-r", "-z", "--full-tree", head, "--", *CONFIG], TREE_CAP) == b""
        and all(not os.path.lexists(root / name) for name in CONFIG),
        "CONFIG_UNREVIEWED",
    )
    lock = held(root / LOCK, 4096)
    need(len(lock) == 1092 and digest(lock) == LOCK_SHA, "LOCK_PIN")
    workflow_dir = root / ".github" / "workflows"
    directory(root / ".github")
    dir_mark = directory(workflow_dir)
    rows = tree_rows(get(["ls-tree", "-r", "-l", "-z", "--full-tree", head, "--", ".github/workflows"], TREE_CAP), fmt)
    need(sorted(os.listdir(workflow_dir)) == sorted(name[len(WF) :] for name in rows), "WORKING_ROSTER")
    sources = {}
    records = []
    for name, (oid, size) in rows.items():
        raw = held(root / name, FILE_CAP)
        need(len(raw) == size and native(raw, fmt) == oid, "SOURCE_PIN")
        source = raw.decode("utf-8", "strict")
        sources[name] = source
        records.append({"path": name, "bytes": size, "sha256": digest(raw), "native": oid})
    need(
        dir_mark == directory(workflow_dir) and get(["rev-parse", "--verify", "HEAD"]).decode().strip() == head,
        "SOURCE_POST",
    )
    return {
        "schema": "flitz-zizmor-workflows-v1",
        "repo": repo,
        "native": fmt,
        "head": head,
        "tree": tree,
        "lock": LOCK_SHA,
        "version": VERSION,
        "rows": records,
    }, sources


def wheel_admission(scratch):
    folder = scratch / "wheels"
    directory(folder)
    need(os.listdir(folder) == [WHEEL], "WHEEL_ROSTER")
    raw = held(folder / WHEEL, 16 * 1024 * 1024)
    need(digest(raw) == WHEEL_SHA, "WHEEL_PIN")
    # The upstream package declares a binary wheel with no runtime Python
    # dependency. Inspect its actual metadata and retained MIT notice before
    # the separate installer is eligible. No wheel member is extracted here.
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        members = archive.infolist()
        names = [entry.filename for entry in members]
        need(
            0 < len(names) <= 128
            and len({name.casefold() for name in names}) == len(names)
            and sum(entry.file_size for entry in members) <= 64 * 1024 * 1024
            and all(
                not entry.flag_bits & 1
                and not entry.filename.startswith("/")
                and stat.S_IFMT(entry.external_attr >> 16) in (0, stat.S_IFREG, stat.S_IFDIR)
                and entry.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)
                and "\\" not in entry.filename
                and all(part not in ("", ".", "..") for part in entry.filename.rstrip("/").split("/"))
                for entry in members
            ),
            "WHEEL_SHAPE",
        )
        meta = "zizmor-1.33.1.dist-info/METADATA"
        notices = [
            name
            for name in ("zizmor-1.33.1.dist-info/licenses/LICENSE", "zizmor-1.33.1.dist-info/license_files/LICENSE")
            if name in names
        ]
        exe = "zizmor-1.33.1.data/scripts/zizmor"
        need(
            meta in names
            and len(notices) == 1
            and exe in names
            and archive.getinfo(meta).file_size <= 65536
            and archive.getinfo(notices[0]).file_size == 1109
            and 64 <= archive.getinfo(exe).file_size <= 64 * 1024 * 1024,
            "WHEEL_METADATA_ROLE",
        )
        notice = notices[0]
        msg = BytesParser(policy=default).parsebytes(archive.read(meta))
        need(
            msg["Name"] == "zizmor"
            and msg["Version"] == VERSION
            and (msg["License-Expression"] == "MIT" or msg["License"] == "MIT")
            and not msg.get_all("Requires-Dist")
            and digest(archive.read(notice)) == LICENSE_SHA,
            "WHEEL_METADATA",
        )
        binary = archive.read(exe)
        need(
            binary[:6] == b"\x7fELF\x02\x01" and int.from_bytes(binary[18:20], "little") == 62, "WHEEL_EXECUTABLE_SHAPE"
        )
    return {
        "bytes": len(raw),
        "sha256": WHEEL_SHA,
        "notice": LICENSE_SHA,
        "executable_bytes": len(binary),
        "executable_sha256": digest(binary),
    }


def installed_admission(scratch, receipt):
    binary = scratch / "venv" / "bin" / "zizmor"
    raw = held(binary, 64 * 1024 * 1024)
    need(
        len(raw) == receipt["executable_bytes"]
        and digest(raw) == receipt["executable_sha256"]
        and bool(binary.lstat().st_mode & stat.S_IXUSR),
        "INSTALLED_PIN",
    )
    return {"bytes": len(raw), "sha256": digest(raw)}


def check_location(location, sources):
    need(
        type(location) is dict and set(location) == {"logicalLocations", "message", "physicalLocation"},
        "SARIF_LOCATION",
    )
    need(
        type(location["message"]) is dict
        and set(location["message"]) == {"text"}
        and type(location["message"]["text"]) is str,
        "SARIF_MESSAGE",
    )
    logical = location["logicalLocations"]
    need(
        type(logical) is list
        and len(logical) == 1
        and type(logical[0]) is dict
        and set(logical[0]) == {"properties"}
        and type(logical[0]["properties"]) is dict
        and set(logical[0]["properties"]) == {"symbolic"},
        "SARIF_LOGICAL",
    )
    physical = location["physicalLocation"]
    need(type(physical) is dict and set(physical) == {"artifactLocation", "region"}, "SARIF_PHYSICAL")
    art = physical["artifactLocation"]
    need(
        type(art) is dict and set(art) == {"uri"} and type(art["uri"]) is str and art["uri"] in sources,
        "SARIF_URI_SCOPE",
    )
    source = sources[art["uri"]]
    region = physical["region"]
    need(
        type(region) is dict
        and set(region) == {"startLine", "endLine", "startColumn", "endColumn", "snippet", "sourceLanguage"}
        and region["sourceLanguage"] == "yaml",
        "SARIF_REGION",
    )
    sl, el, sc, ec = (region[k] for k in ("startLine", "endLine", "startColumn", "endColumn"))
    lines = source.split("\n")
    need(
        all(type(v) is int for v in (sl, el, sc, ec))
        and 1 <= sl <= el <= len(lines)
        and 1 <= sc <= len(lines[sl - 1].encode()) + 1
        and 1 <= ec <= len(lines[el - 1].encode()) + 1
        and (sl, sc) <= (el, ec),
        "SARIF_COORDINATES",
    )
    snippet = region["snippet"]
    need(
        type(snippet) is dict
        and set(snippet) == {"text"}
        and type(snippet["text"]) is str
        and snippet["text"] in source,
        "SARIF_SNIPPET",
    )


def validate_sarif(raw, sources, *, with_families=False):
    need(type(with_families) is bool, "SARIF_FAMILY_MODE")
    report = parse_json(raw, REPORT_CAP)
    need(
        type(report) is dict
        and set(report) == {"$schema", "runs", "version"}
        and report["$schema"] == SCHEMA
        and report["version"] == "2.1.0"
        and type(report["runs"]) is list
        and len(report["runs"]) == 1,
        "SARIF_ROOT",
    )
    run = report["runs"][0]
    need(
        type(run) is dict
        and set(run) == {"invocations", "results", "tool"}
        and type(run["invocations"]) is list
        and len(run["invocations"]) == 1
        and type(run["invocations"][0]) is dict
        and set(run["invocations"][0]) == {"executionSuccessful"}
        and run["invocations"][0]["executionSuccessful"] is True,
        "SARIF_INVOCATION",
    )
    tool = run["tool"]
    need(type(tool) is dict and set(tool) == {"driver"}, "SARIF_TOOL")
    driver = tool["driver"]
    fields = {"downloadUri", "informationUri", "name", "semanticVersion", "version"}
    need(
        type(driver) is dict
        and (set(driver) == fields or set(driver) == fields | {"rules"})
        and driver.get("name") == "zizmor"
        and driver.get("downloadUri") == "https://github.com/zizmorcore/zizmor"
        and driver.get("informationUri") == "https://docs.zizmor.sh"
        and driver.get("version") == VERSION
        and driver.get("semanticVersion") == VERSION,
        "SARIF_VERSION",
    )
    rules = driver.get("rules", [])
    results = run["results"]
    need(
        type(rules) is list and len(rules) <= 256 and type(results) is list and len(results) <= MAX_RESULTS,
        "SARIF_COUNT",
    )
    ids = set()
    for entry in rules:
        need(
            type(entry) is dict
            and type(entry.get("id")) is str
            and RULE.fullmatch(entry["id"]) is not None
            and entry["id"] not in ids,
            "SARIF_RULE",
        )
        ids.add(entry["id"])
    found = set()
    count = {"note": 0, "warning": 0, "error": 0}
    families = (
        {
            label: {"sarif": dict.fromkeys(count, 0), "nativeSeverity": dict.fromkeys(NATIVE_SEVERITIES, 0)}
            for label in FAMILY_LABELS
        }
        if with_families
        else None
    )
    for result in results:
        need(
            type(result) is dict
            and set(result) == {"codeFlows", "kind", "level", "locations", "message", "properties", "ruleId"}
            and result["kind"] in ("review", "fail")
            and type(result["level"]) is str
            and result["level"] in count
            and type(result["ruleId"]) is str
            and result["ruleId"] in ids
            and (result["kind"] == "fail" or result["level"] == "note"),
            "SARIF_RESULT",
        )
        need(
            type(result["message"]) is dict
            and set(result["message"]) == {"text"}
            and type(result["message"]["text"]) is str
            and type(result["properties"]) is dict
            and set(result["properties"]) == {"zizmor/confidence", "zizmor/severity", "zizmor/persona"},
            "SARIF_RESULT_METADATA",
        )
        found.add(result["ruleId"])
        count[result["level"]] += 1
        if families is not None:
            family = RULE_FAMILY.get(result["ruleId"], "UNKNOWN")
            severity = result["properties"]["zizmor/severity"]
            source = SOURCE_SEVERITY.get(severity) if type(severity) is str else None
            # Preserve the admitted result and its actual SARIF level. An
            # unknown or contradictory property is not evidence of native severity.
            native_severity = (
                source[2] if source is not None and source[:2] == (result["kind"], result["level"]) else "unknown"
            )
            families[family]["sarif"][result["level"]] += 1
            families[family]["nativeSeverity"][native_severity] += 1
        locations = result["locations"]
        need(type(locations) is list and len(locations) == 1, "SARIF_PRIMARY")
        check_location(locations[0], sources)
        flows = result["codeFlows"]
        need(
            type(flows) is list
            and len(flows) == 1
            and type(flows[0]) is dict
            and set(flows[0]) == {"threadFlows"}
            and type(flows[0]["threadFlows"]) is list
            and len(flows[0]["threadFlows"]) == 1,
            "SARIF_FLOW",
        )
        thread = flows[0]["threadFlows"][0]
        need(
            type(thread) is dict
            and set(thread) == {"locations"}
            and type(thread["locations"]) is list
            and 1 <= len(thread["locations"]) <= 100,
            "SARIF_THREAD",
        )
        for entry in thread["locations"]:
            need(
                type(entry) is dict
                and set(entry) == {"importance", "location"}
                and entry["importance"] in ("essential", "important"),
                "SARIF_THREAD_LOCATION",
            )
            check_location(entry["location"], sources)
    need(found == ids, "SARIF_RULE_JOIN")
    if families is None:
        return count
    # Every admitted result appears exactly once in both closed dimensions.
    need(
        all(sum(row["sarif"][level] for row in families.values()) == count[level] for level in count)
        and all(sum(row["sarif"].values()) == sum(row["nativeSeverity"].values()) for row in families.values()),
        "SARIF_FAMILY_JOIN",
    )
    rows = [
        {"family": label, **families[label]}
        for label in FAMILY_LABELS
        if label == "UNKNOWN" or sum(families[label]["sarif"].values()) > 0
    ]
    return count, {
        "coverage": "WORKFLOW_YAML_ONLY",
        "results": sum(count.values()),
        "families": rows,
        "unknownRuleResults": sum(families["UNKNOWN"]["sarif"].values()),
        "unknownNativeSeverityResults": sum(row["nativeSeverity"]["unknown"] for row in families.values()),
        "rawIdentifiersOutput": False,
        "rawMessagesOutput": False,
        "alertWrites": False,
    }


def main():
    phase = "START"
    try:
        need(len(sys.argv) == 2 and sys.argv[1] in ("prepare", "wheel", "installed", "verify"), "ARGV")
        phase = sys.argv[1]
        repo, fmt, head, root, scratch = bound_context(os.environ)
        manifest, sources = observe(repo, fmt, head, root)
        packed = canonical(manifest)
        scope = scratch / "scope.json"
        roster = scratch / "roster.txt"
        listing = ("\n".join(sources) + "\n").encode("ascii")
        if phase == "prepare":
            write_once(scope, packed)
            write_once(roster, listing)
            print(
                "FLITZ_ZIZMOR_SCOPE state=READY files="
                + str(len(sources))
                + " scope_sha256="
                + digest(packed)
                + " coverage=WORKFLOW_YAML_ONLY"
            )
        else:
            need(held(scope, TREE_CAP) == packed and held(roster, TREE_CAP) == listing, "SCOPE_REPEAT")
            if phase == "wheel":
                receipt = wheel_admission(scratch)
                write_once(scratch / "wheel.json", canonical(receipt))
                print(
                    "FLITZ_ZIZMOR_WHEEL state=ADMITTED version="
                    + VERSION
                    + " metadata=MIT notice=EXACT runtime=UNASSESSED"
                )
            else:
                receipt = wheel_admission(scratch)
                need(held(scratch / "wheel.json", 4096) == canonical(receipt), "WHEEL_REPEAT")
                executable = canonical(installed_admission(scratch, receipt))
                if phase == "installed":
                    write_once(scratch / "installed.json", executable)
                    print("FLITZ_ZIZMOR_EXECUTABLE state=ADMITTED wheel_member=EXACT runtime=UNASSESSED")
                    return 0
                need(held(scratch / "installed.json", 4096) == executable, "INSTALLED_REPEAT")
                raw = held(scratch / "results.sarif", REPORT_CAP)
                count, family_summary = validate_sarif(raw, sources, with_families=True)
                print(
                    "FLITZ_ZIZMOR_REPORT state=UPLOAD_READY files="
                    + str(len(sources))
                    + " results="
                    + str(sum(count.values()))
                    + " note="
                    + str(count["note"])
                    + " warning="
                    + str(count["warning"])
                    + " error="
                    + str(count["error"])
                    + " bytes="
                    + str(len(raw))
                    + " sha256="
                    + digest(raw)
                    + " coverage=WORKFLOW_YAML_ONLY findings_are_not_scan_status=YES"
                )
                print("FLITZ_ZIZMOR_FAMILY_COUNTS_R1 " + canonical(family_summary).decode("ascii").rstrip("\n"))
    except (
        Hold,
        OSError,
        UnicodeError,
        ValueError,
        TypeError,
        KeyError,
        IndexError,
        RuntimeError,
        subprocess.SubprocessError,
        zipfile.BadZipFile,
    ) as error:
        reason = error.args[0] if type(error) is Hold and error.args else "MANAGED"
        print("FLITZ_ZIZMOR_HOLD phase=" + phase + " reason=" + reason + " upload=NO", file=sys.stderr)
        return 78
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
