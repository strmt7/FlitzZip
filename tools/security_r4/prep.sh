set -euo pipefail
set +x
umask 077
hold() { printf 'FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R4_OUTER HOLD phase=%s successor=NO\n' "$1"; exit 78; }
[[ -z "${LD_LIBRARY_PATH:-}" && -z "${LD_PRELOAD:-}" && -z "${LD_AUDIT:-}" &&
   -z "${BASH_ENV:-}" && -z "${ENV:-}" && -z "${GLIBC_TUNABLES:-}" ]] || hold step-loader-environment
unset LD_LIBRARY_PATH LD_PRELOAD LD_AUDIT BASH_ENV ENV GLIBC_TUNABLES
ld_names=("${!LD_@}")
(( ${#ld_names[@]} == 0 )) || hold step-other-loader-environment
unset PYTHONPATH PYTHONHOME PYTHONUSERBASE SSLKEYLOGFILE
export PATH=/usr/bin:/bin
[[ "${LANG:-}" == C.UTF-8 && "${LC_ALL:-}" == C.UTF-8 ]] || hold step-locale
expected_workflow=strmt7/FlitzZip/.github/workflows/security-code-scanning.yml@refs/heads/main
[[ "${GITHUB_ACTIONS:-}" == true && "${RUNNER_ENVIRONMENT:-}" == github-hosted &&
   "${RUNNER_OS:-}" == Linux && "${RUNNER_ARCH:-}" == X64 &&
   "${GITHUB_REPOSITORY:-}" == strmt7/FlitzZip && "${GITHUB_REF:-}" == refs/heads/main &&
   "${GITHUB_EVENT_NAME:-}" == push && "${GITHUB_RUN_ATTEMPT:-}" == 1 &&
   "${GITHUB_ACTOR:-}" == strmt7 && "${GITHUB_TRIGGERING_ACTOR:-}" == strmt7 &&
   "${GITHUB_WORKFLOW_REF:-}" == "$expected_workflow" &&
   "${ImageOS:-}" == ubuntu26 && ( "${ImageVersion:-}" == 20261214.36.1 || "${ImageVersion:-}" == 20261220.41.1 ) &&
   "${EXPECTED_MAIN:-}" =~ ^[0-9a-f]{40}$ && "$EXPECTED_MAIN" != 0000000000000000000000000000000000000000 &&
   "${EXPECTED_PARENT:-}" == 3f5282f21dc0a5e305027e754b19db2cd79b6dd7 &&
   "${GITHUB_SHA:-}" == "$EXPECTED_MAIN" && "${GITHUB_WORKFLOW_SHA:-}" == "$EXPECTED_MAIN" ]] ||
  hold provider
[[ -f /usr/bin/gnustat && ! -L /usr/bin/gnustat && -x /usr/bin/gnustat ]] || hold stock-bootstrap-type
read -r uid mode links < <(/usr/bin/gnustat -c '%u %a %h' -- /usr/bin/gnustat) || hold stock-bootstrap-stat
[[ "$uid" == 0 && "$links" == 1 && "$mode" =~ ^[0-7]{3,4}$ ]] || hold stock-bootstrap-owner
(( (8#$mode & 8#7022) == 0 )) || hold stock-bootstrap-mode
protected_parent() {
  local directory="$1" puid pmode
  while :; do
    [[ -d "$directory" && ! -L "$directory" && ! -w "$directory" ]] || hold stock-directory-type
    read -r puid pmode < <(/usr/bin/gnustat -c '%u %a' -- "$directory") || hold stock-directory-stat
    [[ "$puid" == 0 && "$pmode" =~ ^[0-7]{3,4}$ ]] || hold stock-directory-owner
    (( (8#$pmode & 8#7022) == 0 )) || hold stock-directory-mode
    [[ "$directory" == / ]] && break
    directory="${directory%/*}"
    [[ -n "$directory" ]] || directory=/
  done
}
protected_regular() {
  local path="$1" ruid rmode rlinks
  [[ "$path" == /usr/* && -f "$path" && ! -L "$path" && ! -w "$path" ]] || hold stock-file-type
  protected_parent "${path%/*}"
  read -r ruid rmode rlinks < <(/usr/bin/gnustat -c '%u %a %h' -- "$path") || hold stock-file-stat
  [[ "$ruid" == 0 && "$rlinks" == 1 && "$rmode" =~ ^[0-7]{3,4}$ ]] || hold stock-file-owner
  (( (8#$rmode & 8#7022) == 0 )) || hold stock-file-mode
}
for role in bash gnustat gnureadlink gnusha256sum git gnumktemp gnuenv gnumkdir gnurealpath python3.14; do
  path="/usr/bin/$role"
  protected_regular "$path"
  [[ -x "$path" && ! -w "$path" ]] || hold stock-tool-executable
done
[[ "$(/usr/bin/gnureadlink -- "/proc/$$/exe")" == /usr/bin/bash ]] || hold stock-shell
# Shell startup has already occurred. Reject any observed mapped nonstock
# path before starting the inert actor. No installed loader implementation claim.
shell_maps() {
  local address perms offset device inode mapping resolved count=0
  local -A seen=()
  while IFS=' ' read -r address perms offset device inode mapping; do
    count=$((count + 1))
    (( count <= 256 )) || hold shell-map-cap
    [[ -z "$mapping" || "$mapping" == \[*\] ]] && continue
    [[ "$mapping" =~ ^/[A-Za-z0-9._+/-]+$ && ${#mapping} -le 1024 ]] || hold shell-map-shape
    resolved=$(/usr/bin/gnurealpath -- "$mapping") || hold shell-map-canonical
    [[ "$resolved" == /usr/* ]] || hold shell-map-stock
    if [[ -z "${seen[$resolved]+set}" ]]; then
      protected_regular "$resolved"
      seen["$resolved"]=1
    fi
  done < "/proc/$$/maps"
  (( ${#seen[@]} >= 2 && ${#seen[@]} <= 64 )) || hold shell-map-count
  [[ "${seen[/usr/bin/bash]:-}" == 1 ]] || hold shell-map-executable
}
stock_python() {
  local size digest
  protected_regular /usr/bin/python3.14
  [[ -x /usr/bin/python3.14 && ! -w /usr/bin/python3.14 ]] || hold stock-python-type
  read -r size < <(/usr/bin/gnustat -c '%s' -- /usr/bin/python3.14) || hold stock-python-stat
  read -r digest _ < <(/usr/bin/gnusha256sum -- /usr/bin/python3.14) || hold stock-python-digest
  [[ "$size" == 7468968 && "$digest" == be9a2a5eada8c89c1c399fdfb8397179e877c20d8db0739c802f726d4d0e69fd ]] || hold stock-python-digest
}
stock_python
shell_maps
[[ "$GITHUB_WORKSPACE" == /home/runner/work/FlitzZip/FlitzZip &&
   "$RUNNER_TEMP" == /home/runner/work/_temp && "$PWD" == "$GITHUB_WORKSPACE" &&
   "$(/usr/bin/gnurealpath -- "$GITHUB_WORKSPACE")" == "$GITHUB_WORKSPACE" &&
   "$(/usr/bin/gnurealpath -- "$RUNNER_TEMP")" == "$RUNNER_TEMP" ]] || hold workspace
actor_size=10161
actor_sha=85877197d46951a48fb960af074157b80af536e4f66d6de1e798a4bb08a1ab69
module_size=33093
module_sha=d414150e5c45d494873076ea2eb73ba9d2d6b881534cc4f5ca3c8f9f145b478d
test_size=27918
test_sha=65193acf1a06bac011690255271f30a2a8fc2a73b47ee1a9cb8b9baf745ba6db
git_stock=(/usr/bin/gnuenv -i PATH=/usr/bin:/bin HOME=/nonexistent GIT_CONFIG_NOSYSTEM=1
  GIT_CONFIG_GLOBAL=/dev/null GIT_NO_REPLACE_OBJECTS=1 GIT_OPTIONAL_LOCKS=0 GIT_NO_LAZY_FETCH=1
  GIT_TERMINAL_PROMPT=0 /usr/bin/git -C "$GITHUB_WORKSPACE" -c core.fsmonitor=false -c core.hooksPath=/dev/null)
verify_source() {
  local path="$GITHUB_WORKSPACE/$1" extent="$2" expected="$3" actual
  [[ -f "$path" && ! -L "$path" && "$(/usr/bin/gnurealpath -- "$path")" == "$path" &&
     "$(/usr/bin/gnustat -c '%s' -- "$path")" == "$extent" ]] || hold exact-source-role
  read -r actual _ < <(/usr/bin/gnusha256sum -- "$path") || hold exact-source-digest
  [[ "$actual" == "$expected" ]] || hold exact-source-digest
}
verify_sources() {
  local head dirty extent commit_text line parent_count=0
  head=$("${git_stock[@]}" rev-parse --verify HEAD) || hold exact-head
  [[ "$head" == "$EXPECTED_MAIN" && "$GITHUB_SHA" == "$EXPECTED_MAIN" &&
     "$GITHUB_WORKFLOW_SHA" == "$EXPECTED_MAIN" ]] || hold exact-head
  extent=$("${git_stock[@]}" cat-file -s "$head") || hold exact-parent-extent
  [[ "$extent" =~ ^[0-9]{1,4}$ ]] && (( 10#$extent <= 8192 )) || hold exact-parent-extent
  commit_text=$("${git_stock[@]}" cat-file -p "$head") || hold exact-parent
  while IFS= read -r line; do
    [[ -n "$line" ]] || break
    if [[ "$line" == parent\ * ]]; then
      parent_count=$((parent_count + 1))
      [[ "$line" == "parent $EXPECTED_PARENT" ]] || hold exact-parent
    fi
  done <<< "$commit_text"
  (( parent_count == 1 )) || hold exact-parent
  # The existing scan's SARIF is an intentionally untracked generated output.
  # Require tracked source unchanged; no untracked source participates.
  dirty=$("${git_stock[@]}" status --porcelain=v1 --untracked-files=no) || hold exact-tracked-source
  [[ -z "$dirty" ]] || hold exact-tracked-source
  verify_source tools/semgrep_active_wcmatch_held.py "$actor_size" "$actor_sha"
  verify_source tools/semgrep_active_wcmatch_qualification.py "$module_size" "$module_sha"
  verify_source tools/semgrep_active_wcmatch_qualification_pure_tests.py "$test_size" "$test_sha"
  verify_source .github/requirements/semgrep-distribution.json 1409 54e3dedb25d999ef4304ce27ba6b83f4253cb2c2e68064d79e03aa687b49fef3
  verify_source tools/semgrep_distribution.py 12625 6091fc7fa0c2355d46e186893aa3d74f80290fce371e3c90314f4675272fab2b
  verify_source .github/requirements/requirements-semgrep-linux.txt 80779 f119927e9e858449b64e57a7c002243a676c87655d4b7f8c704a4d2449cbbe49
  verify_source tools/semgrep_active_wcmatch_bootstrap_r4.py 73095 9ac26b4ea101c4847e57f012be1f1d659d57d3d9d0d53016dfb8c0775e97116f
  verify_source .github/requirements/semgrep-security3-upstream-LICENSE.txt 26526 20c17d8b8c48a600800dfd14f95d5cb9ff47066a9641ddeab48dc54aec96e331
}
verify_sources
stage=$(/usr/bin/gnumktemp -d "$RUNNER_TEMP/flitz-semgrep-wcmatch-r4-held-XXXXXXXX") || hold private-stage
/usr/bin/gnumkdir -m 700 -- "$stage/home" "$stage/tmp" || hold private-stage
flags=(PATH=/usr/bin:/bin "HOME=$stage/home" "TMPDIR=$stage/tmp" LANG=C.UTF-8 LC_ALL=C.UTF-8)
/usr/bin/gnuenv -i "${flags[@]}" /usr/bin/python3.14 -I -S -B - "$stage" "$GITHUB_OUTPUT" <<'FLITZ_R4_PREP'
import errno
import fcntl
import json
import os
import re
import stat
import sys
from pathlib import Path

TEMP = Path("/home/runner/work/_temp")
DIRECTORY = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW | os.O_CLOEXEC
OPEN_OUTPUT = os.O_WRONLY | os.O_APPEND | os.O_NOFOLLOW | os.O_CLOEXEC | os.O_NONBLOCK

def need(ok):
    if not ok:
        raise ValueError("fixed stage refusal")

def mark(value):
    return [value.st_dev, value.st_ino, value.st_mode, value.st_uid, value.st_gid,
            value.st_nlink, value.st_size, value.st_ctime_ns, value.st_mtime_ns]

def names(fd, cap):
    result = set()
    with os.scandir(fd) as rows:
        for row in rows:
            need(len(result) < cap and row.name not in result)
            result.add(row.name)
    return result

def retire(fd):
    os.close(fd)
    try:
        fcntl.fcntl(fd, fcntl.F_GETFD)
    except OSError as error:
        need(error.errno == errno.EBADF)
    else:
        need(False)

def observe():
    owned = []
    stage_rows = []
    try:
        need(len(sys.argv) == 3 and sys.argv[0] == "-" and sys.flags.isolated
             and sys.flags.no_site and sys.flags.dont_write_bytecode
             and sys.executable == "/usr/bin/python3.14"
             and os.getuid() == os.geteuid() > 0 and os.getgid() == os.getegid())
        for fd in (0, 1, 2):
            fcntl.fcntl(fd,fcntl.F_GETFD)
        stage, output = map(Path, sys.argv[1:])
        need(stage.parent == TEMP and re.fullmatch(r"flitz-semgrep-wcmatch-r4-held-[A-Za-z0-9]{8}", stage.name)
             and stage.resolve(strict=True) == stage
             and output.parent == TEMP / "_runner_file_commands" and output.resolve(strict=True) == output
             and re.fullmatch(r"set_output_[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}", output.name))
        owner = (os.getuid(), os.getgid())

        def take(fd):
            need(fd >= 3 and fd not in owned)
            owned.append(fd)
            need(fcntl.fcntl(fd, fcntl.F_GETFD) == fcntl.FD_CLOEXEC)
            return fd

        stage_fd = take(os.open(stage, DIRECTORY))
        for path, fd in ((stage, stage_fd), (stage / "home", take(os.open("home", DIRECTORY, dir_fd=stage_fd))),
                         (stage / "tmp", take(os.open("tmp", DIRECTORY, dir_fd=stage_fd)))):
            m = mark(os.fstat(fd))
            need(stat.S_ISDIR(m[2]) and stat.S_IMODE(m[2]) == 0o700 and tuple(m[3:5]) == owner
                 and m == mark(path.lstat()) and m[5] >= 2)
            if path != stage:
                need(m == mark(os.stat(path.name, dir_fd=stage_fd, follow_symlinks=False)))
            stage_rows.append((path, fd, m))
        need(len({tuple(m[:2]) for _, _, m in stage_rows}) == 3
             and names(stage_fd, 3) == {"home", "tmp"}
             and not names(stage_rows[1][1], 1) and not names(stage_rows[2][1], 1))
        out_dir = take(os.open(output.parent, DIRECTORY))
        dm = mark(os.fstat(out_dir))
        need(stat.S_ISDIR(dm[2]) and tuple(dm[3:5]) == owner and not dm[2] & 0o7022
             and dm == mark(output.parent.lstat()))
        out_fd = take(os.open(output.name, OPEN_OUTPUT, dir_fd=out_dir))
        om = mark(os.fstat(out_fd))
        need(stat.S_ISREG(om[2]) and tuple(om[3:5]) == owner and om[5] == 1 and om[6] == 0
             and not om[2] & 0o7022 and om == mark(output.lstat())
             and om == mark(os.stat(output.name, dir_fd=out_dir, follow_symlinks=False)))
        need(len({tuple(m[:2]) for _, _, m in stage_rows} | {tuple(dm[:2]), tuple(om[:2])}) == 5)
        payload = ("stage=" + str(stage) + "\nmark=" +
                   json.dumps([m for _, _, m in stage_rows], separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
        need(0 < len(payload) <= 1024)
        at = 0
        while at < len(payload):
            wrote = os.write(out_fd, payload[at:])
            need(0 < wrote <= len(payload) - at)
            at += wrote
        current = mark(os.fstat(out_fd))
        need(current[:6] == om[:6] and current[6] == len(payload)
             and current == mark(output.lstat())
             and current == mark(os.stat(output.name, dir_fd=out_dir, follow_symlinks=False))
             and dm == mark(os.fstat(out_dir)) == mark(output.parent.lstat()))
        for path, fd, m in stage_rows:
            need(m == mark(os.fstat(fd)) == mark(path.lstat()))
            if path != stage:
                need(m == mark(os.stat(path.name, dir_fd=stage_fd, follow_symlinks=False)))
        need(names(stage_fd, 3) == {"home", "tmp"}
             and not names(stage_rows[1][1], 1) and not names(stage_rows[2][1], 1))
    finally:
        known = True
        for fd in reversed(owned):
            try:
                retire(fd)
            except (OSError, ValueError):
                known = False
        need(known)

try:
    observe()
except Exception:
    print("FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R4_PREP HOLD stage=metadata successor=NO", flush=True)
    raise SystemExit(78) from None
print("FLITZ_SEMGREP_ACTIVE_MINIMAL_HELD_R4_PREP stage=SEALED_ROUTE_READY knownLocalClose=YES activation=NO successor=NO", flush=True)
FLITZ_R4_PREP
verify_sources
stock_python
shell_maps
