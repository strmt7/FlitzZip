"""Select whole-database C++ analysis without rebuilding unchanged native inputs."""

import argparse
import json
import re
import subprocess
import threading
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path, PurePosixPath
from urllib.parse import quote

from tools.native_build_provenance import INPUT_FILES, INPUT_ROOTS

ROOT = Path(__file__).resolve().parents[1]
MAX_PATH_BYTES = 4 * 1024 * 1024
POLICY_FILES = {
    ".github/workflows/security-code-scanning.yml",
    "tools/cpp_security_plan.py",
    "tools/test_cpp_security_plan.py",
    ".gitattributes",
    ".gitmodules",
}
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".hxx", ".ipp", ".inl", ".rc", ".cmake"}
CPP_CATEGORIES = ("/language:c-cpp", "/language:c-cpp/configuration:hip-host")


# Purpose: Capture one owned Git stream without allocating an unlimited path inventory.
# Inputs: Binary pipe and fixed metadata limit; no corpus or source payload is read.
# Outputs: Complete bounded bytes or a failure that prevents admission of a skipped analysis.
def read_paths(stream) -> bytes:
    data = bytearray()
    while chunk := stream.read(min(65536, MAX_PATH_BYTES + 1 - len(data))):
        data.extend(chunk)
        if len(data) > MAX_PATH_BYTES:
            raise ValueError("C++ security change inventory exceeds its metadata bound")
    return bytes(data)


# Purpose: Capture one owned CLI's metadata without unbounded output or lifetime.
# Inputs: An explicit argument vector and diagnostic label; no shell or credential arguments are used.
# Outputs: Bounded stdout bytes; process failure, timeout and excess output prevent admission of a skipped analysis.
def capture_metadata(command: list[str], label: str) -> bytes:
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
        timer = threading.Timer(30, process.kill)
        timer.start()
        try:
            with ThreadPoolExecutor(max_workers=2) as pool:
                output = pool.submit(read_paths, process.stdout)
                errors = pool.submit(read_paths, process.stderr)
                try:
                    metadata = output.result(timeout=35)
                    error = errors.result(timeout=5)
                    try:
                        exit_code = process.wait(timeout=5)
                    except subprocess.TimeoutExpired as exception:
                        raise ValueError(f"C++ security {label} timed out") from exception
                    if exit_code != 0:
                        raise ValueError(
                            f"C++ security {label} failed: " + error.decode("utf-8", errors="replace")[:2048]
                        )
                finally:
                    if process.poll() is None:
                        process.kill()
                    process.wait(timeout=5)
        finally:
            timer.cancel()
            timer.join()
    return metadata


# Purpose: Read the complete push range, including deleted and renamed native inputs.
# Inputs: Trusted checkout and validated complete base SHA; external diffs and text conversion are disabled.
# Outputs: Canonical UTF-8 inventory; missing history, timeout, excess output and Git errors fail closed.
def changed_paths(root: Path, base: str) -> list[str]:
    names = capture_metadata(
        [
            "git",
            "-C",
            str(root),
            "diff",
            "--no-ext-diff",
            "--no-textconv",
            "--no-renames",
            "--name-only",
            "-z",
            base,
            "HEAD",
        ],
        "Git range",
    )
    if names and not names.endswith(b"\0"):
        raise ValueError("C++ security Git inventory is not terminated")
    return names.decode("utf-8", errors="strict").rstrip("\0").split("\0") if names else []


# Purpose: Match all native receipt and query inputs without filtering any analysis database.
# Inputs: Complete normalized changes and explicit broad intent; deleted files need no filesystem access.
# Outputs: Whole-database admission; malformed paths prevent an unchanged-input decision.
def select_cpp(paths: list[str], *, full: bool = False) -> dict:
    changed = False
    native_files = {item.casefold() for item in INPUT_FILES}
    native_roots = tuple(root.casefold() + "/" for root in INPUT_ROOTS)
    for name in paths:
        path = PurePosixPath(name)
        if (
            not name
            or path.is_absolute()
            or path.as_posix() != name
            or "\\" in name
            or ":" in name
            or any(part.casefold() in (".", "..", ".git") for part in path.parts)
        ):
            raise ValueError("C++ security inventory contains a noncanonical path")
        canonical = name.casefold()
        changed |= (
            canonical in native_files
            or canonical.startswith(native_roots)
            or path.suffix.casefold() in SOURCE_SUFFIXES
            or canonical in POLICY_FILES
            or any(
                canonical.startswith(prefix)
                for prefix in (".github/codeql/", ".github/actions/", "fuzz/", ".clusterfuzzlite/")
            )
        )
    return {
        "codeql_cpp": full or changed,
        "codeql_hip_host": full or changed,
        "whole_database": True,
        "changed_path_count": len(paths),
        "reason": "explicit full qualification"
        if full
        else "C++ inputs changed"
        if changed
        else "native/query inputs unchanged",
    }


# Purpose: Resolve complete GitHub push evidence and unconditional scheduled/manual analysis intent.
# Inputs: Event, complete push base and checkout; initial pushes require the full database.
# Outputs: Admission record; absent or invalid history raises instead of silently skipping CodeQL.
def event_plan(event: str, base: str, root: Path = ROOT) -> dict:
    if event in ("schedule", "workflow_dispatch"):
        if base:
            raise ValueError("Only a push may supply a C++ security comparison base")
        return select_cpp([], full=True)
    if event != "push" or re.fullmatch(r"[0-9a-f]{40}", base) is None:
        raise ValueError("C++ security push requires a complete event base SHA")
    if base == "0" * 40:
        return select_cpp([], full=True)
    return select_cpp(changed_paths(root, base))


# Purpose: Find the latest CPU and HIP analysis attempts without accepting an older successful attempt over a failure.
# Inputs: Workflow-owned repository/ref identities and the documented newest-first paginated GitHub API.
# Outputs: Required category records; missing roles remain incomplete, and malformed/unavailable evidence raises.
def latest_cpp_analysis(repository: str, reference: str) -> dict:
    if len(repository) > 300 or re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository) is None:
        raise ValueError("C++ security requires a canonical repository identity")
    if len(reference) > 512 or not reference.startswith("refs/heads/") or any(ord(char) < 32 for char in reference):
        raise ValueError("C++ security requires a branch reference")
    latest = {}
    for page in range(1, 33):
        endpoint = (
            f"repos/{repository}/code-scanning/analyses?ref={quote(reference, safe='')}"
            f"&tool_name=CodeQL&per_page=100&page={page}&direction=desc"
        )
        output = capture_metadata(
            ["gh", "api", endpoint, "--jq", "[.[] | {category, commit_sha, error, warning}]"],
            "source-analysis inventory",
        )
        records = json.loads(output)
        if not isinstance(records, list) or len(records) > 100:
            raise ValueError("C++ security source-analysis page is invalid")
        for record in records:
            if (
                not isinstance(record, dict)
                or not isinstance(record.get("category"), str)
                or not isinstance(record.get("commit_sha"), str)
                or re.fullmatch(r"[0-9a-f]{40}", record["commit_sha"]) is None
                or not isinstance(record.get("error"), str)
                or not isinstance(record.get("warning"), str)
            ):
                raise ValueError("C++ security source-analysis identity is invalid")
            category = record["category"]
            if category in CPP_CATEGORIES and category not in latest:
                latest[category] = record
        if len(latest) == len(CPP_CATEGORIES) or len(records) < 100:
            break
    return latest


# Purpose: Require successful CPU/HIP job consumers before reusing uploaded analysis from a potentially cancelled run.
# Inputs: Validated repository/ref and analyzed SHA; metadata comes from the owned security workflow and its jobs.
# Outputs: True only for a completed successful workflow with both complete C++ jobs; malformed requests raise.
def has_qualified_cpp_workflow(repository: str, reference: str, commit: str) -> bool:
    endpoint = f"repos/{repository}/actions/workflows/security-code-scanning.yml/runs?head_sha={commit}&per_page=100"
    output = capture_metadata(
        ["gh", "api", endpoint, "--jq", "[.workflow_runs[] | {id, head_sha, head_branch, status, conclusion}]"],
        "source-analysis workflow inventory",
    )
    runs = json.loads(output)
    if not isinstance(runs, list) or len(runs) > 100:
        raise ValueError("C++ security source-analysis workflow page is invalid")
    for run in runs:
        if (
            not isinstance(run, dict)
            or type(run.get("id")) is not int
            or run["id"] <= 0
            or run.get("head_sha") != commit
            or not isinstance(run.get("head_branch"), str)
            or not isinstance(run.get("status"), str)
            or run.get("conclusion") is not None
            and not isinstance(run["conclusion"], str)
        ):
            raise ValueError("C++ security source-analysis workflow identity is invalid")
        if (
            run["head_branch"] != reference.removeprefix("refs/heads/")
            or run["status"] != "completed"
            or run["conclusion"] != "success"
        ):
            continue
        output = capture_metadata(
            [
                "gh",
                "api",
                f"repos/{repository}/actions/runs/{run['id']}/jobs?filter=latest&per_page=100",
                "--jq",
                "[.jobs[] | {name, status, conclusion}]",
            ],
            "source-analysis job inventory",
        )
        jobs = json.loads(output)
        if (
            not isinstance(jobs, list)
            or len(jobs) > 100
            or any(
                not isinstance(job, dict)
                or not isinstance(job.get("name"), str)
                or not isinstance(job.get("status"), str)
                or job.get("conclusion") is not None
                and not isinstance(job["conclusion"], str)
                for job in jobs
            )
        ):
            raise ValueError("C++ security source-analysis job page is invalid")
        required = ("CodeQL C++ (CPU)", "CodeQL C++ (HIP host)")
        selected = [job for job in jobs if job["name"] in required]
        if (
            len(selected) == len(required)
            and {job["name"] for job in selected} == set(required)
            and all(job["status"] == "completed" and job["conclusion"] == "success" for job in selected)
        ):
            return True
    return False


# Purpose: Carry unfinished native analysis across later pushes instead of forgetting a cancelled build.
# Inputs: Push admission and latest required analysis attempts; comparisons use complete committed native/query inputs.
# Outputs: Reuses completed analysis; missing, failed, warned or stale coverage selects both whole databases.
def qualify_analysis_reuse(plan: dict, repository: str, reference: str, root: Path = ROOT) -> dict:
    if plan["codeql_cpp"]:
        return plan
    latest = latest_cpp_analysis(repository, reference)
    if len(latest) != len(CPP_CATEGORIES) or any(record["error"] or record["warning"] for record in latest.values()):
        return {**select_cpp([], full=True), "reason": "CPU/HIP analysis coverage is incomplete"}
    for commit in {record["commit_sha"] for record in latest.values()}:
        if select_cpp(changed_paths(root, commit))["codeql_cpp"]:
            return {**select_cpp([], full=True), "reason": "native/query inputs changed since CPU/HIP analysis"}
        if not has_qualified_cpp_workflow(repository, reference, commit):
            return {**select_cpp([], full=True), "reason": "CPU/HIP analysis workflow qualification is incomplete"}
    return {**plan, "analysis_commits": {category: record["commit_sha"] for category, record in latest.items()}}


# Purpose: Publish tested whole-database admission through the runner-owned job-output file.
# Inputs: Explicit event/base and optional output path; no shell expression is evaluated.
# Outputs: Lowercase admission, complete configuration matrix and JSON decision, or nonzero failure.
def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--event", choices=("push", "schedule", "workflow_dispatch"), required=True)
    parser.add_argument("--push-base", default="")
    parser.add_argument("--github-output", type=Path)
    parser.add_argument("--repository", default="")
    parser.add_argument("--ref", default="")
    args = parser.parse_args()
    validate_workflow((ROOT / ".github/workflows/security-code-scanning.yml").read_text(encoding="utf-8"))
    plan = event_plan(args.event, args.push_base)
    if bool(args.repository) != bool(args.ref):
        raise ValueError("C++ security analysis reuse requires both repository and branch identities")
    if args.event == "push" and args.repository:
        plan = qualify_analysis_reuse(plan, args.repository, args.ref)
    if args.github_output:
        with args.github_output.open("a", encoding="utf-8", newline="\n") as output:
            output.write(f"codeql_cpp={str(plan['codeql_cpp']).lower()}\n")
            output.write(f"codeql_hip_host={str(plan['codeql_hip_host']).lower()}\n")
    print(json.dumps(plan, sort_keys=True))


# Purpose: Reject a workflow that bypasses license admission or silently retires a configuration.
# Inputs: Actual workflow text, including the shared step and permission definitions.
# Outputs: Returns only on the current held admission and both named CPU/HIP build/category contracts.
def validate_workflow(text: str) -> None:
    jobs = (
        "codeql-license-admission",
        "cpp-security-plan",
        "codeql-cpp-cpu",
        "codeql-cpp-hip-host",
        "codeql-actions",
        "workflow-security",
    )
    headers = [f"\n  {job}:\n" for job in jobs]
    positions = [text.find(header) for header in headers]
    if any(text.count(header) != 1 for header in headers) or positions != sorted(positions):
        raise ValueError("C++ security workflow job boundaries changed")
    admission_start, selector_start, start, hip_start, end, actions_end = positions
    # This is deliberately the exact current refusal, not a configurable permission.
    # A future qualified codebase/CLI profile requires a separately reviewed contract.
    admission = [
        line.rstrip()
        for line in text[admission_start:selector_start].splitlines()
        if line.strip() and not line.lstrip().startswith("#")
    ]
    if admission != [
        "  codeql-license-admission:",
        "    name: CodeQL license scope admission",
        "    runs-on: ubuntu-24.04",
        "    timeout-minutes: 5",
        "    permissions: {}",
        "    steps:",
        "      - name: Require reviewed CodeQL license scope",
        "        shell: bash",
        "        run: |",
        r"          printf '%s\n' 'HOLD: CodeQL source/build profile license eligibility is not established; "
        "no analysis executed.' >&2",
        "          exit 78",
    ]:
        raise ValueError("C++ security must retain the current visible CodeQL license-scope refusal")
    actions = text[end:actions_end]
    if (
        re.findall(r"(?m)^    needs:.*$", actions) != ["    needs: codeql-license-admission"]
        or re.search(r"(?m)^    (?:if|continue-on-error):", actions)
    ):
        raise ValueError("C++ security must require license admission for Actions analysis")
    selector = " ".join(text[selector_start:start].split())
    if any(
        item not in selector
        for item in (
            "security-events: read",
            "actions: read",
            "GH_TOKEN: ${{ github.token }}",
            '--repository "$env:GITHUB_REPOSITORY" --ref "$env:GITHUB_REF"',
        )
    ):
        raise ValueError("C++ security must preserve cancelled-analysis recovery")
    for job, label, configuration, output, reference in (
        (text[start:hip_start], "CPU", "cpu", "codeql_cpp", "&"),
        (text[hip_start:end], "HIP host", "hip-host", "codeql_hip_host", "*"),
    ):
        name = re.findall(r"(?m)^    name: (.+)$", job)
        canonical = " ".join(job.split())
        admission_condition = (
            "    needs: [cpp-security-plan, codeql-license-admission]\n"
            "    if: >-\n"
            "      ${{ !cancelled() && needs.codeql-license-admission.result == 'success' &&\n"
            "          (needs.cpp-security-plan.result != 'success' ||\n"
            f"          needs.cpp-security-plan.outputs.{output} != 'false') }}}}\n"
        )
        required = (
            "runs-on: windows-2022",
            "timeout-minutes: 90",
            f"env: FLITZZIP_CODEQL_CONFIGURATION: {configuration}",
            f"permissions: {reference}cpp-analysis-permissions",
            f"steps: {reference}cpp-analysis-steps",
        )
        if (
            name != [f"CodeQL C++ ({label})"]
            or job.count(admission_condition) != 1
            or len(re.findall(r"(?m)^    (?:needs|if):", job)) != 2
            or re.search(r"(?m)^    continue-on-error:", job)
            or any(item not in canonical for item in required)
        ):
            raise ValueError("C++ security must retain both named, fail-closed analysis jobs")
    validate_analysis_steps(text[start:hip_start])


# Purpose: Preserve the complete traced builds and raw reports shared by the two named analysis jobs.
# Inputs: Actual anchored step/permission definitions. Outputs: Validated build, category and report contract.
def validate_analysis_steps(text: str) -> None:
    canonical = " ".join(text.split())
    required = (
        "actions: read",
        "contents: read",
        "security-events: write",
        "languages: c-cpp build-mode: manual dependency-caching: false",
        "config-file: ./.github/codeql/codeql-config.yml",
        "queries: security-extended,security-and-quality",
        "category: ${{ env.FLITZZIP_CODEQL_CONFIGURATION == 'cpu' && '/language:c-cpp' || "
        "'/language:c-cpp/configuration:hip-host' }}",
        "name: codeql-cpp-raw-${{ env.FLITZZIP_CODEQL_CONFIGURATION }}-${{ github.sha }}",
        "if: always() && steps.analyze_cpp.outcome == 'success'",
        "output: out/codeql-cpp-sarif",
        "path: out/codeql-cpp-sarif/*.sarif",
        "if-no-files-found: error",
    )
    if any(item not in canonical for item in required) or text.count("tools/build.ps1") != 2:
        raise ValueError("C++ security configuration, coverage or report-retention contract changed")
    for step, configuration, arguments in (
        ("Build C++ database input", "cpu", "-CpuOnlyValidation"),
        ("Build HIP host database input", "hip-host", "-HipArch gfx1201 -HipPath $env:HIP_PATH"),
    ):
        expected = (
            f"- name: {step} if: env.FLITZZIP_CODEQL_CONFIGURATION == '{configuration}' "
            f"shell: pwsh run: tools/build.ps1 -Configuration Release {arguments}"
        )
        if expected not in canonical:
            raise ValueError("C++ security must trace one actual complete build per configuration")


if __name__ == "__main__":
    main()
