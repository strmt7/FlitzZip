"""Provider-independent coverage summary from exact current GitHub run artifacts."""

import argparse
import hashlib
import io
import json
import os
import re
import stat
import struct
import subprocess
import urllib.error
import urllib.parse
import urllib.request
import zipfile
import zlib
from pathlib import Path

from flitz_coverage_produce import Hold as ProducerHold
from flitz_coverage_produce import config_read, immutable_file, inside, source_inventory, tracked_config, wire
from flitz_coverage_validate import Refusal as ValidatorRefusal
from flitz_coverage_validate import regular_read

MIB = 1024 * 1024
REPOS = {"strmt7/FlitzZip", "strmt7/FlitzFS", "strmt7/FlitzRAM"}
LANE = re.compile(r"[a-z0-9][a-z0-9-]{0,62}\Z")
HEAD = re.compile(r"[0-9a-f]{40}\Z")
SHA = re.compile(r"[0-9a-f]{64}\Z")
UINT = re.compile(rb"(?:0|[1-9][0-9]{0,19})\Z")
CAPS = {
    "coverage.lcov": 64 * MIB,
    "coverage.receipt.json": 16 * MIB,
    "coverage-inventory.json": 16 * MIB,
    "producer.json": 16 * MIB,
}
ARCHIVE_CAP = 128 * MIB
TOTAL_ARCHIVE_CAP = 512 * MIB
LINE_CAP = 2_000_000


class Refusal(ValueError):
    """Fixed refusal; never disclose raw artifact contents, paths or credentials."""


def need(ok, reason):
    if not ok:
        raise Refusal(reason)


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def pairs(items):
    result = {}
    for key, value in items:
        need(key not in result, "json-duplicate")
        result[key] = value
    return result


def decode(raw, canonical=False):
    value = json.loads(raw.decode("ascii" if canonical else "utf-8"), object_pairs_hook=pairs)
    need(type(value) is dict, "json-object")
    if canonical:
        need(wire(value) == raw, "json-canonical")
    return value


def positive(value):
    return type(value) is int and 0 < value < 2**63


def count(value):
    return type(value) is int and 0 <= value < 2**64


def exact_keys(value, keys):
    need(type(value) is dict and set(value) == set(keys.split()), "object-fields")


def labels(values):
    need(type(values) is list and all(type(x) is str and LANE.fullmatch(x) for x in values), "lane-label")
    need(values == sorted(set(values)) and len(values) <= 64, "lane-roster")
    return values


def artifact_name(ctx, lane):
    return f"flitz-coverage-{lane}-{ctx['run']}-{ctx['attempt']}"


def context(env):
    repo, head = env.get("GITHUB_REPOSITORY"), env.get("GITHUB_SHA")
    need(repo in REPOS and type(head) is str and HEAD.fullmatch(head), "context-repo-head")
    need(env.get("GITHUB_API_URL") == "https://api.github.com", "context-api")
    need(env.get("GITHUB_EVENT_NAME") == "push" and env.get("GITHUB_REF") == "refs/heads/main", "context-event")
    for key in ("GITHUB_RUN_ID", "GITHUB_RUN_ATTEMPT", "GITHUB_REPOSITORY_ID"):
        need(re.fullmatch(r"[1-9][0-9]{0,18}", env.get(key, "")), "context-id")
    ctx = {
        "repo": repo,
        "head": head,
        "run": int(env["GITHUB_RUN_ID"]),
        "attempt": int(env["GITHUB_RUN_ATTEMPT"]),
        "repo_id": int(env["GITHUB_REPOSITORY_ID"]),
        "build": env.get("FLITZ_COVERAGE_BUILD_RESULT"),
    }
    need(ctx["build"] in ("success", "failure"), "context-build")
    event = decode(immutable_file(Path(env["GITHUB_EVENT_PATH"]), 16 * MIB))
    need(
        event["ref"] == "refs/heads/main"
        and event["after"] == head
        and event["repository"]["private"] is False
        and event["repository"]["full_name"] == repo
        and type(event["repository"]["id"]) is int
        and event["repository"]["id"] == ctx["repo_id"],
        "context-event-bind",
    )
    root = Path(env["GITHUB_WORKSPACE"]).resolve(strict=True)
    env = dict(env)
    env.pop("FLITZ_COVERAGE_API_TOKEN", None)
    raw = tracked_config(root, "tools/ci/flitz_coverage_config.json", env)
    cfg, config_hash = config_read(inside(root, "tools/ci/flitz_coverage_config.json"), raw)
    need(cfg["repo"] == repo.split("/")[-1], "context-config")
    enabled = labels(sorted(name for name, lane in cfg["native_lanes"].items() if lane["enabled"] is True))
    disabled = labels(sorted(set(cfg["native_lanes"]) - set(enabled)))
    need(enabled and len(enabled) + len(disabled) <= 64, "context-enabled")
    matrix = decode(env["FLITZ_COVERAGE_MATRIX"].encode("ascii"))
    expected = [
        {"lane": name, "os": "ubuntu-26.04" if cfg["native_lanes"][name]["platform"] == "linux" else "windows-2025"}
        for name in enabled
    ]
    need(matrix == {"include": expected}, "context-matrix")
    actual, inv = source_inventory(root, cfg, env)
    need(actual == head, "context-checkout")
    maintained = {p: row for p, row in inv.items() if row["class"] == "maintained" and row["language"] == "native"}
    need(maintained, "context-maintained")
    return ctx, config_hash, enabled, disabled, inv, maintained


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def list_exact_artifact(ctx, lane, token):
    need(type(token) is str and re.fullmatch(r"[\x21-\x7e]{20,512}", token), "api-token-shape")
    name = artifact_name(ctx, lane)
    query = urllib.parse.urlencode({"name": name, "per_page": 2})
    url = f"https://api.github.com/repos/{ctx['repo']}/actions/runs/{ctx['run']}/artifacts?{query}"
    req = urllib.request.Request(
        url,
        headers={
            "Accept": "application/vnd.github+json",
            "Authorization": "Bearer " + token,
            "X-GitHub-Api-Version": "2026-03-10",
        },
        method="GET",
    )
    opener = urllib.request.build_opener(NoRedirect(), urllib.request.ProxyHandler({}))
    with opener.open(req, timeout=10) as response:
        need(response.status == 200 and response.geturl() == url, "api-response")
        raw = response.read(MIB + 1)
        need(0 < len(raw) <= MIB and not response.read(1), "api-size")
    return select_artifact(ctx, lane, decode(raw))


def select_artifact(ctx, lane, value):
    exact_keys(value, "total_count artifacts")
    rows = value["artifacts"]
    need(
        type(rows) is list and type(value["total_count"]) is int and value["total_count"] == len(rows) <= 1,
        "api-roster",
    )
    if not rows:
        return None
    row = rows[0]
    run = row["workflow_run"]
    need(
        row["name"] == artifact_name(ctx, lane)
        and row["expired"] is False
        and positive(row["id"])
        and positive(row["size_in_bytes"])
        and row["size_in_bytes"] <= ARCHIVE_CAP
        and type(row["digest"]) is str
        and re.fullmatch(r"sha256:[0-9a-f]{64}", row["digest"])
        and type(run["id"]) is int
        and run["id"] == ctx["run"]
        and type(run["repository_id"]) is int
        and run["repository_id"] == ctx["repo_id"]
        and type(run["head_repository_id"]) is int
        and run["head_repository_id"] == ctx["repo_id"]
        and run["head_branch"] == "main"
        and run["head_sha"] == ctx["head"],
        "api-artifact-bind",
    )
    return {"lane": lane, "id": row["id"], "bytes": row["size_in_bytes"], "sha256": row["digest"][7:]}


def manifest(ctx, config_hash, enabled, disabled, rows):
    need(type(rows) is list and all(type(row) is dict for row in rows), "manifest-rows")
    lanes, ids, hashes = set(), set(), set()
    for row in rows:
        exact_keys(row, "lane id bytes sha256")
        need(
            row["lane"] in enabled
            and row["lane"] not in lanes
            and positive(row["id"])
            and row["id"] not in ids
            and positive(row["bytes"])
            and row["bytes"] <= ARCHIVE_CAP
            and type(row["sha256"]) is str
            and SHA.fullmatch(row["sha256"])
            and row["sha256"] not in hashes,
            "manifest-role",
        )
        lanes.add(row["lane"])
        ids.add(row["id"])
        hashes.add(row["sha256"])
    need(sum(row["bytes"] for row in rows) <= TOTAL_ARCHIVE_CAP, "manifest-size")
    need(ctx["build"] != "success" or lanes == set(enabled), "missing-artifact-after-success")
    return {
        "schema": "flitz-native-coverage-summary-index-v1",
        "context": ctx,
        "config_sha256": config_hash,
        "enabled": enabled,
        "disabled": disabled,
        "artifacts": sorted(rows, key=lambda row: row["lane"]),
    }


def raw_archives(directory, records):
    expected = {row["sha256"]: row for row in records}
    files = []
    need(not directory.is_symlink(), "archive-directory")
    if directory.exists():
        need(directory.resolve(strict=True) == directory and directory.is_dir(), "archive-directory")
        for count_entries, entry in enumerate(directory.iterdir(), start=1):
            need(count_entries <= len(expected), "archive-count")
            need(entry.resolve(strict=True) == entry and not entry.is_symlink(), "archive-path")
            if entry.is_file():
                files.append(entry)
            else:
                need(entry.is_dir(), "archive-path")
                before = len(files)
                for child in entry.iterdir():
                    need(
                        child.resolve(strict=True) == child and not child.is_symlink() and child.is_file(),
                        "archive-path",
                    )
                    files.append(child)
                    need(len(files) == before + 1 and len(files) <= len(expected), "archive-count")
                need(len(files) == before + 1, "archive-count")
            need(len(files) <= len(expected), "archive-count")
    need(len(files) == len(expected), "archive-count")
    seen = set()
    for path in files:
        observed = path.lstat()
        need(observed.st_nlink == 1 and observed.st_size in {r["bytes"] for r in records}, "archive-file-shape")
        extent, sha, _, raw = regular_read(path, ARCHIVE_CAP, retain=True)
        need(
            raw is not None and sha in expected and sha not in seen and extent == expected[sha]["bytes"],
            "archive-digest-size",
        )
        seen.add(sha)
        yield expected[sha]["lane"], unpack(raw)
    need(seen == set(expected), "archive-roster")


def unpack(raw):
    need(22 <= len(raw) <= ARCHIVE_CAP, "zip-extent")
    # Standard non-split, bounded central directory. The actual hosted wire
    # must satisfy this exact grammar; no generic extraction.
    p = raw.rfind(b"PK\x05\x06", max(0, len(raw) - 65557))
    need(p >= 0 and p + 22 <= len(raw), "zip-eocd")
    magic, disk, cd_disk, local_count, total_count, cd_size, cd_start, comment = struct.unpack_from("<4s4H2LH", raw, p)
    need(
        magic == b"PK\x05\x06"
        and disk == cd_disk == 0
        and local_count == total_count == len(CAPS)
        and 0 < cd_size <= 65536
        and cd_start + cd_size == p
        and comment == 0
        and p + 22 == len(raw),
        "zip-layout",
    )
    with zipfile.ZipFile(io.BytesIO(raw)) as archive:
        infos = archive.infolist()
        need(len(infos) == len(CAPS) and {i.filename for i in infos} == set(CAPS), "zip-roster")
        result = {}
        for info in infos:
            mode = (info.external_attr >> 16) & 0xFFFF
            need(
                info.orig_filename == info.filename
                and not info.is_dir()
                and stat.S_IFMT(mode) in (0, stat.S_IFREG)
                and not (info.flag_bits & 1)
                and info.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)
                and 0 < info.file_size <= CAPS[info.filename]
                and 0 < info.compress_size <= ARCHIVE_CAP
                and 0 <= info.header_offset < cd_start,
                "zip-member-shape",
            )
            with archive.open(info) as stream:
                body = stream.read(info.file_size + 1)
                need(len(body) == info.file_size and not stream.read(1), "zip-member-size")
            result[info.filename] = body
        return result


def number(raw):
    need(UINT.fullmatch(raw) is not None, "lcov-integer")
    value = int(raw)
    need(value < 2**64, "lcov-integer")
    return value


def report_lines(raw, allowed):
    need(0 < len(raw) <= CAPS["coverage.lcov"] and raw.endswith(b"\n"), "lcov-size")
    need(b"\r" not in raw and b"\x00" not in raw and raw.count(b"\n") <= LINE_CAP, "lcov-shape")
    rows = raw[:-1].split(b"\n")
    result, at = {}, 0
    while at < len(rows):
        need(rows[at].startswith(b"SF:"), "lcov-source")
        path = rows[at][3:].decode("ascii")
        need(path in allowed and path not in result, "lcov-source")
        need(not result or path > next(reversed(result)), "lcov-source-order")
        at += 1
        data = {}
        while at < len(rows) and rows[at].startswith(b"DA:"):
            pieces = rows[at][3:].split(b",")
            need(len(pieces) == 2, "lcov-detail")
            line, hits = map(number, pieces)
            need(0 < line <= allowed[path]["lines"] and (not data or line > next(reversed(data))), "lcov-detail")
            data[line] = hits
            at += 1
        need(bool(data), "lcov-empty-file")
        lf, lh = len(data), sum(value > 0 for value in data.values())
        expected = [f"LF:{lf}".encode(), f"LH:{lh}".encode(), b"end_of_record"]
        need(rows[at : at + 3] == expected, "lcov-totals")
        result[path] = data
        at += 3
    need(result and any(hits > 0 for data in result.values() for hits in data.values()), "lcov-no-hit")
    return result


def paths(values, allowed):
    need(type(values) is list and all(type(p) is str and p in allowed for p in values), "source-roster")
    need(values == sorted(set(values)), "source-roster-order")
    return set(values)


def verify_bundle(ctx, config_hash, lane, inv, maintained, bundle):
    need(set(bundle) == set(CAPS), "bundle-roster")
    receipt = decode(bundle["coverage.receipt.json"], canonical=True)
    inventory = decode(bundle["coverage-inventory.json"], canonical=True)
    producer = decode(bundle["producer.json"], canonical=True)
    report = bundle["coverage.lcov"]
    repo = ctx["repo"].split("/")[-1]
    run = {"id": str(ctx["run"]), "attempt": ctx["attempt"], "job": "build"}
    for obj in (receipt, inventory, producer):
        need(obj["repo"] == repo and obj["head"] == ctx["head"] and obj["lane"] == lane, "bundle-identity")
    need(
        receipt["run"] == inventory["run"] == run
        and type(receipt["run"]["attempt"]) is type(inventory["run"]["attempt"]) is int,
        "bundle-run",
    )
    need(
        receipt["schema"] == "flitz-native-coverage-receipt-v2"
        and inventory["schema"] == "flitz-coverage-source-inventory-v1"
        and producer["schema"] == "flitz-native-coverage-producer-v1"
        and producer["state"] == "CAPTURE_COMPLETE"
        and producer["config_sha256"] == config_hash
        and receipt["producer_sha256"] == digest(bundle["producer.json"])
        and receipt["scope_sha256"] == producer["scope_sha256"]
        and SHA.fullmatch(receipt["scope_sha256"])
        and receipt["compiler"]["id"] in ("clang", "clang-cl")
        and receipt["compiler"]["toolchain_sha256"] == digest(wire(producer["tools"]))
        and receipt["counts_scoped_to_one_profile"] is True
        and receipt["carryforward_allowed"] is False
        and receipt["functions_uploaded"] is False
        and receipt["upload_performed"] is False
        and producer["upload"] is producer["actual_mount"] is producer["physical_gpu"] is False
        and inventory["all_other_languages_and_platforms_not_counted"] is True
        and receipt["coverage_mode"] == "line-only-unique-da"
        and receipt["branches_uploaded"] is False
        and type(receipt["report_bytes"]) is int
        and receipt["report_bytes"] == len(report)
        and receipt["report_sha256"] == digest(report),
        "bundle-receipt",
    )
    # Exact current physical and native input roster must match; future
    # differing platform checkouts require separate qualified normalization.
    need(inventory["files"] == [inv[p] for p in sorted(inv)], "bundle-current-source")
    compiled = paths(inventory["compiled_maintained_native"], maintained)
    uncompiled = paths(inventory["uncompiled_maintained_native"], maintained)
    need(
        compiled and compiled.isdisjoint(uncompiled) and compiled | uncompiled == set(maintained),
        "bundle-source-scope",
    )
    need(
        type(receipt["source_inventory_count"]) is int
        and receipt["source_inventory_count"] == len(maintained)
        and type(receipt["compiled_source_count"]) is int
        and receipt["compiled_source_count"] == len(compiled)
        and receipt["uncompiled_sources"] == sorted(uncompiled),
        "bundle-source-counts",
    )
    profiles = receipt["profile_inputs"]
    need(
        type(profiles) is list
        and len(profiles) == 1
        and digest(wire(profiles)) == receipt["profile_inputs_sha256"]
        and producer["profdata"] == {k: profiles[0][k] for k in ("bytes", "sha256")}
        and positive(profiles[0]["bytes"])
        and SHA.fullmatch(profiles[0]["sha256"]),
        "bundle-profile",
    )
    for source, key in (("empty", "empty"), ("observed", "measured")):
        need(
            producer[source] == {"bytes": receipt[key + "_bytes"], "sha256": receipt[key + "_sha256"]}
            and positive(receipt[key + "_bytes"])
            and SHA.fullmatch(receipt[key + "_sha256"]),
            "bundle-raw-receipt",
        )
    testsets = {}
    for key in ("registered", "passed", "skipped"):
        values = receipt[key + "_tests"]
        need(
            type(values) is list
            and all(type(x) is str and 0 < len(x) <= 128 for x in values)
            and values == sorted(set(values))
            and type(producer["tests"][key]) is int
            and producer["tests"][key] == len(values),
            "bundle-tests",
        )
        testsets[key] = set(values)
    need(
        testsets["passed"]
        and testsets["passed"].isdisjoint(testsets["skipped"])
        and testsets["passed"] | testsets["skipped"] == testsets["registered"],
        "bundle-tests",
    )
    data = report_lines(report, {p: maintained[p] for p in compiled})
    no_map = paths(receipt["compiled_without_mapping"], maintained)
    no_lines = paths(receipt["mapped_without_uploaded_lines"], maintained)
    need(
        set(data).isdisjoint(no_map)
        and set(data).isdisjoint(no_lines)
        and no_map.isdisjoint(no_lines)
        and set(data) | no_map | no_lines == compiled,
        "bundle-mapped-scope",
    )
    need(type(receipt["files"]) is list and len(receipt["files"]) == len(data), "bundle-file-count")
    for row, (path, lines) in zip(receipt["files"], data.items(), strict=True):
        exact_keys(row, "path lines lines_hit branches branches_hit function_rows function_rows_hit")
        need(
            row["path"] == path
            and type(row["lines"]) is int
            and row["lines"] == len(lines)
            and type(row["lines_hit"]) is int
            and row["lines_hit"] == sum(value > 0 for value in lines.values())
            and row["branches"] is row["branches_hit"] is None
            and count(row["function_rows"])
            and count(row["function_rows_hit"])
            and row["function_rows_hit"] <= row["function_rows"],
            "bundle-file-scalar",
        )
    totals = receipt["totals"]
    exact_keys(totals, "lines lines_hit branches branches_hit function_rows function_rows_hit")
    need(
        totals["branches"] is totals["branches_hit"] is None
        and all(
            type(totals[key]) is int and totals[key] == sum(row[key] for row in receipt["files"])
            for key in ("lines", "lines_hit", "function_rows", "function_rows_hit")
        ),
        "bundle-totals",
    )
    discrepancies = paths(receipt["summary_discrepancy_paths"], maintained)
    need(discrepancies <= compiled, "bundle-discrepancies")
    return {
        "data": data,
        "compiled": compiled,
        "mapped": set(data) | no_lines,
        "discrepancies": len(discrepancies),
        "passed": len(testsets["passed"]),
        "skipped": len(testsets["skipped"]),
    }


def fraction(data):
    lines = sum(len(rows) for rows in data.values())
    hits = sum(value > 0 for rows in data.values() for value in rows.values())
    return hits, lines


def chart(hits, lines):
    need(0 <= hits <= lines, "summary-fraction")
    if not lines:
        return "not measured"
    # Exact floor to whole hundredths; never round up an observed percentage.
    scaled = hits * 10000 // lines
    filled = hits * 20 // lines
    return f"{hits}/{lines} ({scaled // 100}.{scaled % 100:02d}%) " + ("#" * filled + "." * (20 - filled))


def render(ctx, enabled, disabled, maintained, results):
    need(set(results) <= set(enabled), "summary-lanes")
    all_data, compiled, mapped = {}, set(), set()
    rows = []
    for lane in enabled:
        if lane not in results:
            rows.append(f"| {lane} | NO VALIDATED ARTIFACT | — | — | — | — |")
            continue
        row = results[lane]
        hits, lines = fraction(row["data"])
        rows.append(
            f"| {lane} | VALIDATED | {chart(hits, lines)} | {len(row['compiled'])} | "
            f"{row['passed']}/{row['skipped']} | {row['discrepancies']} |"
        )
        compiled |= row["compiled"]
        mapped |= row["mapped"]
        for path, data in row["data"].items():
            union = all_data.setdefault(path, {})
            for line, value in data.items():
                union[line] = max(union.get(line, 0), value)
        need(sum(len(row) for row in all_data.values()) <= LINE_CAP, "summary-union-cap")
    hits, lines = fraction(all_data)
    disabled_text = ", ".join(disabled) if disabled else "none"
    text = [
        "## First-party native coverage (this GitHub run)",
        f"- Exact commit: {ctx['head']}, run {ctx['run']}, attempt {ctx['attempt']}",
        f"- Matrix build: **{ctx['build']}**; validated {len(results)}/{len(enabled)} enabled scopes.",
        f"- Deduplicated measured lines: **{chart(hits, lines)}**.",
        f"- Maintained native roles: {len(maintained)}; compiled {len(compiled)}, mapped {len(mapped)}, "
        f"uncompiled in validated scopes {len(maintained) - len(compiled)}.",
        "- A missing artifact is not a zero coverage result. The denominator is measured instrumentable lines only, "
        "not all project lines.",
        "- Counts are unioned by exact current source path and line, taking max hits, never adding overlapping lanes.",
        "- Native branch/detail receipts are separate; no cross-profile branch merge or branch percentage is claimed. "
        "Provider upload and processing are not asserted by this summary.",
        "",
        "| Scope | Evidence | Unique measured lines | Compiled roles | Tests passed/skipped | "
        "Native/detail mismatches |",
        "|---|---|---|---:|---:|---:|",
        *rows,
        "",
        f"Not enabled: {disabled_text}.",
        "",
    ]
    result = "\n".join(text).encode("utf-8")
    need(len(result) <= 65536, "summary-size")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("index", "render"), required=True)
    args = parser.parse_args()
    env = dict(os.environ)
    try:
        ctx, config_hash, enabled, disabled, inv, maintained = context(env)
        temp = Path(env["RUNNER_TEMP"]).resolve(strict=True)
        work = temp / "flitz-coverage-summary"
        target = work / "index.json"
        if args.mode == "index":
            work.mkdir(mode=0o700)
            rows = []
            for lane in enabled:
                row = list_exact_artifact(ctx, lane, env.get("FLITZ_COVERAGE_API_TOKEN"))
                if row is not None:
                    rows.append(row)
            exact = manifest(ctx, config_hash, enabled, disabled, rows)
            raw = wire(exact)
            with target.open("xb") as stream:
                stream.write(raw)
            need(immutable_file(target, MIB) == raw, "manifest-readback")
            ids = ",".join(str(row["id"]) for row in exact["artifacts"])
            with Path(env["GITHUB_OUTPUT"]).open("a", encoding="ascii") as output:
                output.write(f"artifact_ids={ids}\nmanifest_sha256={digest(raw)}\n")
        else:
            need(work.resolve(strict=True) == work, "manifest-directory")
            raw = immutable_file(target, MIB)
            need(digest(raw) == env.get("FLITZ_COVERAGE_MANIFEST_SHA256"), "manifest-digest")
            exact = decode(raw, canonical=True)
            need(exact == manifest(ctx, config_hash, enabled, disabled, exact["artifacts"]), "manifest-current")
            results = {}
            total_details = 0
            for lane, bundle in raw_archives(work / "archives", exact["artifacts"]):
                need(lane not in results, "bundle-duplicate")
                row = verify_bundle(ctx, config_hash, lane, inv, maintained, bundle)
                total_details += fraction(row["data"])[1]
                need(total_details <= LINE_CAP, "summary-total-detail-cap")
                results[lane] = row
            report = render(ctx, enabled, disabled, maintained, results)
            with Path(env["GITHUB_STEP_SUMMARY"]).open("ab") as output:
                output.write(report)
        print(f"COVERAGE_SUMMARY {args.mode.upper()} PASS", flush=True)
        return 0
    except (
        Refusal,
        ProducerHold,
        ValidatorRefusal,
        OSError,
        ValueError,
        TypeError,
        KeyError,
        IndexError,
        AttributeError,
        OverflowError,
        subprocess.TimeoutExpired,
        urllib.error.URLError,
        zipfile.BadZipFile,
        zipfile.LargeZipFile,
        struct.error,
        zlib.error,
    ):
        print(f"COVERAGE_SUMMARY {args.mode.upper()} HOLD", flush=True)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
