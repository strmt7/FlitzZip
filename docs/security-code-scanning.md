# Security Code Scanning

FlitzZip uses automatic GitHub security workflows adapted for a native Windows
C++ app. The workflows are source-controlled, SHA-pinned where GitHub Actions
are used, and default to read-only repository permissions.

## DeepSource analysis

The [DeepSource GitHub integration](https://app.deepsource.com/gh/strmt7/FlitzZip)
automatically analyzes commits and pull requests. Repository settings live in
**Settings > Code Review**, following the provider's
[dashboard configuration](https://docs.deepsource.com/docs/platform/reference/core-analyzers).
No local installation, developer token or additional Actions workflow is required.
The service manages its analyzer versions; retain the actual run and commit
identity with a finding rather than claiming a locally pinned analyzer version.

Keep C/C++, Python, Shell and Docker analysis enabled, with C++20 selected and
Python's supported `3.x.x` setting. Do not claim DeepSource PowerShell coverage
without a supported analyzer and a completed run. An unavailable or skipped
analyzer remains an explicit limitation; the existing native PowerShell lint
lane remains required. Enable secrets detection separately.
Classify `tests/**`, `fuzz/**`, `mcp/test_*.py`, `tools/test_*.py` and
`tools/test_*.ps1` as tests. These patterns
provide analysis context and do not exclude files. Keep the exclusion list empty.
Automatic code formatters remain off: the repository's pinned formatting tools
own that behavior.

For a new fork or restored integration, grant the GitHub application access to
the intended repository, configure those analyzers and patterns, then enable code
review. Review generated configuration before saving it; do not accept generated
vendor, test or source exclusions. Manual analyzer configuration is the provider's
documented alternative when automatic detection fails.

Before final acceptance, inspect the **exact pushed commit's** DeepSource results
in GitHub's commit statuses and the linked analysis run. C/C++, Python, Shell,
Docker and Secrets must finish successfully; review PowerShell's execution status
as well. A missing, pending, errored or skipped scan is not a successful scan.
The post-push audit verifies these five statuses from the official DeepSource bot,
including paginated reanalysis history, and requires each analyzer's latest result
to pass. This uses the existing final audit rather than another Actions workflow.
The dashboard's aggregate issue count or a successful unrelated workflow cannot
establish acceptance. Preserve original findings and fix their shared causes,
including test and build-tool defects. A dashboard ignore alone cannot establish
an exact-source false-positive disposition under the
[source-remediation contract](security-source-remediation-redesign.md).

Successful change checks do not close older reports. Before repository-wide
triage or release review, retrieve the complete active default-branch inventory
using the procedure below. Commit-status acceptance and backlog disposition are
separate obligations; neither proves the other.

DeepSource supplements the existing CodeQL, Semgrep, secret, dependency and native
analysis lanes. Its source analysis does not establish device-kernel execution,
complete dependency coverage or runtime correctness. Retain the existing scanners
and direct behavioral regressions.

### Retrieve every active occurrence

Use `tools/deepsource_inventory.py`, which calls the documented
[repository occurrence API](https://docs.deepsource.com/docs/developers/api/repository)
directly. It needs Python 3.13 or newer and only the standard library. Use the
host's Python executable; `py -3` below is the Windows launcher. Authenticate
once with the [official CLI](https://docs.deepsource.com/docs/developers/cli/usage)
using `deepsource auth login`, or supply `DEEPSOURCE_TOKEN` through the host's
secret-management mechanism. Do not put tokens in commands, reports or Git.
The default CLI configuration is resolved from the current user's home;
`--config` accepts another installation's configuration file. An explicit
environment token takes precedence. Private DeepSource server credentials are
refused by this cloud client rather than forwarded to another host.

```powershell
py -3 tools/deepsource_inventory.py --repository OWNER/REPOSITORY --commit FULL_DEFAULT_BRANCH_SHA --output out/deepsource-review
```

Use a **new** output directory and the full published default-branch SHA. The
tool identifies itself as `FlitzZip-DeepSource-Audit/1.0`, verifies HTTPS normally,
refuses redirects and makes no automatic retries. This is an honest application
identifier, not a browser identity or challenge bypass. If access is denied,
retain the error and resolve service access; do not impersonate another client,
disable TLS verification or scrape a personal browser session's credentials.

The client traverses `issueOccurrences` with `first`/`after` until `hasNextPage`
is false. It preserves native occurrence IDs, messages, rules, severity, paths
and columns, including multiple reports at the same line. It rejects duplicate
IDs, missing or repeated cursors, partial GraphQL errors, changed repository,
commit, completed analysis run or analyzer configuration, count drift, and
traversal/response budget exhaustion. It refuses unfinished, cancelled, timed-out
or skipped analyses; a finished analysis that reports findings can be retrieved
without treating its quality result as passing. It reconciles the collected
count with native `totalCount` and checks the commit
and count once more at completion. A page is bounded to 4 MiB and 45 seconds;
`--max-pages` can reduce the default 1,000-page budget. Hitting any budget means
incomplete evidence, never a passing truncated inventory.

Inspect `manifest.json` first: require `complete: true`, the intended repository
and commit, the expected analyzer configuration, and the expected count.
`findings.json` is the normalized full list; the native pages and final
observation remain alongside it with their digests.
Failures retain available raw pages and an incomplete manifest. Keep these
changing reports under ignored local evidence, not in skills or policy files.
Review bounded groups by rule/category/path, then confirm each affected source.
Do not rerun an unchanged export merely to rediscover its locations.
An unexpected analyzer-wide disappearance requires investigation of that
analyzer's execution and scope; retain the previous reports until reconciled.
Disappearance from an export alone does not prove a source defect was fixed.

The API does not promise an atomic snapshot or expose a pinned analyzer version.
Stable commit/count checks cannot detect every equal-count concurrent change.
Capture after the exact commit's analyses finish, retain their run identities,
and repeat only if analysis, source or configuration changes invalidate the
snapshot. This captures active source occurrences, not ignored findings or
dependency vulnerabilities; their existing audit procedures still apply.

The CLI's `issues --default-branch --limit 0` is not a complete export: the
inspected CLI paginates issue groups but leaves their nested occurrence pages
untraversed. Its commit-scoped issue query is also capped. Path filters cannot
recover rows discarded before filtering. Use the repository tool for complete
retrieval and the CLI/dashboard for individual run details. Its offline tests
run through the existing component-contract lane; no additional scan workflow
or credentials in CI are required.

## Tool dependency discovery

Name new tool inputs and locks `requirements-<tool>.in` and
`requirements-<tool>.txt` under the existing requirements directories so OSV's
recursive scan discovers the locks. Existing nonstandard filenames require an
active typed `--lockfile=requirements.txt:<path>` argument in the OSV job.
The policy scanner checks both requirements directories recursively, rejects
linked entries and inactive declarations, and requires the root scan to remain
enabled. Confirm each new lock appears in the actual hosted scanner log;
a successful job alone does not establish manifest coverage.

## Installed Scanner Dependencies

Semgrep's reviewed local packaging revision is built from pinned upstream wheels;
it is not published on PyPI. Dependabot's resolver cannot install that local
version by itself and can retain an older dependency graph after a resolution
failure. Its earlier OpenTelemetry alert therefore must be checked against both
the current lock and the actual installed scanner environment.

The existing security workflow now reports the complete normally resolved,
hash-locked scanner environment through GitHub's
[dependency submission API](https://docs.github.com/en/rest/dependency-graph/dependency-submission).
It observes installed distribution metadata, checks every version against the
canonical lock, and follows active platform and transitive-extra dependency
edges. Every explicitly pinned package remains present, including the exact
local Semgrep version. Scanner dependencies are labelled as development tools.
No vulnerable package is removed from reporting or manually dismissed.

A separate default-branch job receives only the immutable artifact from that
workflow run. Before publication it validates the complete inventory, exact
source/run identity, generator, lock and distribution recipe. Only that job has
the `contents: write` permission required by GitHub's API; the scanner retains
read-only contents access. An installation or admission failure prevents graph
publication. A later SAST finding does not discard a successfully qualified graph.
GitHub documents that [user-submitted snapshots take precedence](https://docs.github.com/en/rest/dependency-graph/dependency-submission)
for the same manifest. Fresh hosted execution must establish actual submission
and alert status; local contracts alone do not establish closure.

## Scanner Input Roles

Folder names alone do not establish security relevance. Product code, tests,
build-time source templates, scanner configuration and acquisition manifests
remain security inputs wherever they live. Secret/privacy detectors still
cover passive documents and measurements. Measurement producers and plotting
scripts belong in code directories; passive reports belong in the validated
data directory. New executable or unknown files there fail role admission
instead of inheriting a blanket directory exception.

Historical source and hosted review ledgers are informational evidence only.
They cannot admit a source finding. Separately, the maintainer has authorized
individually proven false positives through the current exact-source review
contract. That contract binds the alert, source, relevant callers, location,
scanner and review evidence; any changed identity requires a fresh review.
Do not reseal historical ledgers to make changed source pass. Raw reports,
locations, rule identities and producer categories remain complete. Follow the
[source remediation requirements](security-source-remediation-redesign.md).

The hosted audit applies that current source-review contract, separate exact
public-integrity metadata contracts, and the maintainer's
[governance baseline](../.github/scanner-governance-baseline.json).
Metadata and governance contracts cannot accept source-code findings. Current
acceptance depends on fresh analysis or proven unchanged native/query inputs,
not an old dismissal. A false-positive disposition does not repair a defect.

### Prevention Strategy and Research

The pre-publication changed-function gate covers edited vendor C/C++, both brace
styles, complete contracts and long-function body documentation. It operates on
actual changed functions; it does not suppress queries or replace native tests.
The scanner preflight freezes changed publication bytes and uses the pinned
detectors. Hosted acceptance still requires the exact analyzed commit.
On supported Windows development hosts, its first changed-file run downloads
the pinned Gitleaks release ZIP and DevSkim NuGet package into an ignored
repository cache, checks their complete byte lengths and SHA-256 digests before
execution, and installs DevSkim from that verified package through an isolated
local-only NuGet feed. A .NET SDK must be available. Later runs reuse validated
tools; explicit executable paths remain available for controlled environments.
The pins are recorded in `.github/requirements/gitleaks-packaging.json` and
`.github/requirements/devskim-packaging.json`. Source and report acceptance is
unchanged by tool provisioning.

GitHub documents that [stable file paths and SARIF fingerprints](https://docs.github.com/en/code-security/reference/code-scanning/sarif-files/sarif-support)
prevent duplicate alerts across runs. Preserve paths, rule IDs, categories and
fingerprints when modifying scanners; never invent fingerprints to hide results.
GitHub's [incremental-analysis guidance](https://docs.github.com/en/code-security/how-tos/find-and-fix-code-vulnerabilities/scan-from-the-command-line/incremental-analysis)
states that CodeQL Actions handle incremental analysis automatically, and CLI
overlays require no-build extraction. FlitzZip retains its traced native build
and generated dependency coverage; switching to no-build extraction or filtering
results to edited lines would not provide equivalent acceptance evidence here.
The existing [security-and-quality suite](https://docs.github.com/en/code-security/concepts/code-scanning/codeql/codeql-query-suites)
retains both security and maintainability checks. Microsoft's
[native analysis guidance](https://learn.microsoft.com/en-us/cpp/code-quality/using-the-cpp-core-guidelines-checkers?view=msvc-170)
supports automated type/resource checks, but adding another analyzer is not
evidence that existing findings were repaired. Retain the pinned working tools
and their production regressions before adding new overlapping diagnostics.

`docs/benchmarks/data/` contains passive measurement reports only. DevSkim's
code-pattern analysis excludes that whole directory after
`tools/devskim_scope.py` validates its role. The shared local/hosted boundary
rejects source files, test files, unknown record kinds, malformed JSON,
corpus acquisition configuration, reparse redirects and resource overruns.
This is an input contract, not a rule suppression or a finding filter.
The real pinned matcher contract verifies that source, tests, configuration,
`bin/` code and nested lookalike paths retain findings, including checkout names
with punctuation. JSON options preserve array boundaries. The pinned matcher's
single-character placeholders apply only to its already selected absolute
scan-root prefix; fixed directory depth and the literal report suffix keep
neighboring inputs outside the exclusion.

Corpus download descriptors live in `docs/benchmarks/corpora/` and remain
scanned. Production source, vendored compiled source, test code and fixtures,
tools, workflows and other configuration remain in code analysis. Gitleaks
and TruffleHog still scan report data and Git history; generated metadata can
contain leaked credentials and therefore has no folder-level secret exemption.
The existing exact public-checksum exceptions retain field/value constraints.

Local preflight retains every raw finding. Its metadata review ledger records
only individually approved public integrity matches in corpus descriptors, Gitleaks
policy, the benchmark-permission manifest and the development-notice manifest.
The typed contract also recognizes public Git provenance in an exact NLTK
source-build recipe. A commit review must bind the path, JSON project and commit
fields, original source archive name and official NLTK codeload URL to the same
value. The existing checksum-only CSV remains supported; typed records distinguish
SHA-256 values from Git commit identifiers.
A model-artifact commit review additionally binds the exact corpus or permission
manifest, the complete reviewed file hash and the highlighted public commit.
The corpus role requires the Pythia14M inert-file descriptor, original
`model.safetensors` name and official EleutherAI immutable artifact URL. The
permission role requires that same sole reviewed version and the official
EleutherAI and Hugging Face evidence URLs. These roles require individual
authorization; recognition alone does not activate a disposition.
A verdict requires the exact metadata path, rule, highlighted value and complete
reviewed file hash. Source and test paths cannot enter this ledger; changed
contents and other findings remain blocking. CSV keeps the review records
readable without changing the scanned source values. Recognizing a metadata role
does not authorize a review record.
This local admission does not dismiss hosted alerts or qualify release security.
The post-push audit independently revalidates existing public-integrity approvals
against the requested commit's ledger and source blobs. It checks dismissed
reports reproduced on that commit. Source/test findings require a repair or the
separate [individually proven false-positive contract](security-source-remediation-redesign.md#acceptance-and-recurrence);
the public-metadata path cannot admit them.
The pinned DevSkim writer emits zero-based UTF-16 columns; the reader uses that
producer's exact coordinate contract, verified against its raw character offsets
and [upstream writer](https://github.com/microsoft/DevSkim/blob/ea92e6f3cc/DevSkim-DotNet/Microsoft.DevSkim.CLI/Writers/SarifWriter.cs).
It does not adjust reports, expand approvals or infer matches from nearby text.

A successful analysis with the same DevSkim category can update obsolete
findings automatically. Final acceptance requires the hosted result and fresh
alert audit; a local scope check alone does not prove closure. Earlier manual
metadata dispositions remain visible in GitHub's audit history.

## Automatic Workflows

The C++ CodeQL jobs have stable names: `CodeQL C++ (CPU)` and
`CodeQL C++ (HIP host)`. They share one step definition through a
[YAML alias](https://docs.github.com/en/actions/reference/workflows-and-actions/reusing-workflow-configurations#yaml-anchors-and-aliases),
with separate complete builds and analysis categories. Their names stay
readable when skipped, without an unevaluated matrix expression. Inspect the
successful `Select whole-database C++ analysis` job for its reason and analysis
commit identities. Reuse requires both complete, successful analysis jobs;
the skipped labels alone do not establish coverage or closure.

- `.github/workflows/security-code-scanning.yml` runs source and dependency
  security scans on push, weekly schedule, and manual dispatch.
- `.github/workflows/scorecard.yml` runs OSSF Scorecard on the default branch,
  weekly schedule, and manual dispatch. Scorecard is isolated because the action
  rejects non-default branch push refs.
- `.github/workflows/greenbone-openvas-vulnetix.yml` runs a Greenbone/OpenVAS
  integration audit on push and pull request.
- `.github/workflows/greenbone-openvas-live.yml` runs the authorized live
  network scan on weekly schedule and manual dispatch because it requires
  private scanner infrastructure, a Vulnetix organization, and an approved
  target.
- `.github/workflows/lint.yml` runs language linters for the languages used in
  this repository: C/C++ formatting, PowerShell static analysis, Python helper
  lint/format checks, YAML workflow linting, Markdown linting, and CMake
  linting. Push and pull-request runs are change-aware; weekly and manual runs
  check all owned files. Markdown includes root documents and agent skills,
  not only README and `docs/`. Upstream vendor formatting is not rewritten to
  enforce FlitzZip style; its compiled/source security checks remain active.
- `.github/workflows/dependency-review.yml` runs Dependency Review on pull
  request only.
- `.github/workflows/release.yml` is manual-only and runs release build,
  packaging, install smoke tests, repository security scan, and publication.
  Product releases are HIP-enabled and use the complete SDK pinned in
  `tools/rocm-sdk-lock.json`. The WiX v7 EULA acknowledgement variable remains
  required as documented in `docs/release.md`.
- `.github/dependabot.yml` keeps GitHub Actions and hash-locked Python scanner
  dependencies visible through Dependabot pull requests.

## Scanner Coverage

| Scanner | Purpose | Output |
| --- | --- | --- |
| CodeQL C++ | Separate manual Windows whole-repository CPU and change-aware HIP-host databases; archive parsers, paths, CLI, UI and vendored C/C++ remain covered in each configuration; not HIP device-kernel extraction | GitHub code scanning |
| CodeQL Actions | Workflow injection and Actions misuse | GitHub code scanning |
| Language linters | C/C++ style drift, PowerShell warnings, Python helper lint/format issues, YAML workflow issues, Markdown issues, and CMake style problems | Workflow check |
| actionlint | GitHub Actions schema and expression validation | Workflow check |
| zizmor | GitHub Actions security analysis through a hash-locked `requirements-*.txt` wheel install | SARIF upload |
| Trivy | Filesystem dependency, config, secret, and license scan | SARIF upload |
| Semgrep | Cross-language SAST through a hash-locked install, unrestricted source scope, and same-run coverage/diagnostic evidence | SARIF upload and coverage artifact |
| DevSkim | Microsoft security anti-pattern scanning through a version/hash-verified `Microsoft.CST.DevSkim.CLI` package | SARIF upload |
| OSV Scanner | Known dependency vulnerability scan | GitHub code scanning |
| Grype | Independent filesystem dependency vulnerability scan | SARIF upload |
| Gitleaks | Full git history and working-tree secret scan | Workflow step status; detailed JSON kept only inside the job |
| TruffleHog | Independent full git history secret scan | Workflow step status; detailed JSONL and review records kept only inside the job |
| Dependency Review | Blocks vulnerable dependency changes on PRs | PR-only workflow |
| OSSF Scorecard | Default-branch repository supply-chain security posture | SARIF upload |
| Greenbone/OpenVAS | Always-on scanner integration audit plus scheduled/manual network vulnerability scan through hash-locked `requirements-*.txt` GVM tools for authorized targets | XML/JSON/SARIF artifact and Vulnetix upload |
| Vulnetix | External vulnerability-management upload for authorized live OpenVAS results | Vulnetix project |

Semgrep produces JSON coverage evidence and SARIF in the same invocation. The
scanner retains `--error`: its finding-only exit status is accepted only after
`tools/semgrep_findings.py` compares both complete outputs with the committed
individual review ledger and the live source, callers, tests and scanner recipe.
Every unmatched, changed, duplicated or malformed finding still fails the job;
fatal scanner exits also fail. Nonfatal parser and matcher diagnostics remain
in the coverage evidence and require separate review. Raw SARIF is uploaded even when this gate rejects a
finding. This implements Semgrep's documented [finding exit-code contract](https://docs.semgrep.dev/cli-reference/#exit-codes)
without disabling a rule or dropping a report.

The coverage artifact compares `paths.scanned` with **all** Git-tracked paths,
including deeply nested files, tests, vendor files, and agent skills; it does
not inherit an extension, directory, or depth exclusion from the old log-only
scope listings. Missing C/C++/Python/JavaScript/YAML source is a failing gate.
All other unscanned tracked files remain listed, not silently classified as
safe. Binary provenance archives, unsupported languages, and files admitted
with parser/matcher diagnostics need their appropriate independent review.
Admission is not successful parsing, sufficient rule coverage, or proof of
safety. The artifact retains diagnostic types and paths, but not diagnostic
messages, matched source snippets, or scanner-authentication material.

Inline Semgrep and DevSkim comment suppression is disabled; the empty `.semgrepignore` and
`--no-git-ignore` scope remain intact. The coverage tool's offline tests run
in both Windows CI and the security job. HIP-enabled product tests, kernel
source review, and release validation remain separate from hosted CPU-only
CodeQL. Do not describe the latter as device-kernel analysis.

DevSkim 1.0.100 was checked against the official stable GitHub release and
NuGet package on 2026-10-01. Its pinned package is downloaded with bounded
HTTPS-only curl, verified by exact size and SHA-256, then installed through a
local-only NuGet source. `.github/requirements/devskim-packaging.json` owns
the version, measured package size, and digest; `tools/devskim_provenance.py`
derives curl's byte ceiling from that same record. Offline tests cover invalid
metadata, truncation, growth, corruption, and streaming chunk boundaries.
Hosted .NET setup uses exact SDK versions verified against Microsoft's release
metadata. Floating selectors can resolve before their corresponding SDK assets
are published; the workflow policy rejects them. Update an SDK pin only after
confirming the exact platform asset exists and running its affected workflow.
An isolated empty NuGet cache and cleared fallback folders prevent reuse of
a different same-version package. The configuration follows
[NuGet's documented lookup order](https://learn.microsoft.com/en-us/nuget/reference/nuget-config-file#fallbackpackagefolders-section).

The pinned [upstream SARIF writer](https://github.com/microsoft/DevSkim/blob/ea92e6f3cc1a1482c39afbe2060aba7f77b74c48/DevSkim-DotNet/Microsoft.DevSkim.CLI/Writers/SarifWriter.cs)
emits empty rendered snippets when `--skip-excerpts` is active. Its serializer
omits the required rendered `text`, so GitHub rejects the report against
[SARIF 2.1.0](https://docs.oasis-open.org/sarif/sarif/v2.1.0/cos02/schemas/sarif-schema-2.1.0.json).
`tools/devskim_report.py` removes only these empty optional physical-region
snippets. It preserves every finding, location, message, severity, and
fingerprint; nonempty or unknown snippet content fails publication. Raw scanner
output stays in runner temporary storage, and only the completed report is
published atomically. Offline regressions cover metadata parity, malformed
reports, bounded resources, overwrite refusal, and publication failures.
GitHub's complete SARIF schema validation remains enabled. This adapter is
not a finding filter, and successful upload does not establish zero alerts.

The upstream generic hexadecimal-literal rule remains enabled;
upgrading the CLI does not establish that public-digest matches are secrets
or that all old findings were fixed. Locally defined scanner jobs have explicit time budgets;
Each CodeQL C++ configuration has a 90-minute job budget. The separate jobs
compile and analyze their complete inputs independently. A timeout is a failed
gate, never clean-scan evidence.

## Finding Triage

The stable NLTK distribution's `sha256` is public integrity metadata for the
unmodified official `v3.10.4` GitHub wheel. Its size and digest were recomputed
from the downloaded asset; comparison with the same-version PyPI wheel found
identical Python and license files, with differences only in metadata ordering
and its corresponding wheel record. The six development-notice hashes were
independently recomputed from their retained license files. Their values remain
unchanged; the notice manifest now identifies the stable NLTK asset. Under the
maintainer's authorization for individually proven false positives, the metadata
ledger binds these seven DS173237 matches to the complete current manifests.
Raw reports remain retained. Changed bytes or values expire each review; no
source-code report or unmatched value is admitted by this metadata contract.

The current benchmark permission manifest retains the three individually
reviewed 7-Zip 26.06 binary integrity roles (`7za.exe`, `7za.dll`, `7zxa.dll`)
and the same Pythia14M public source revision. Their values and named roles
were compared with the exact prior reviewed manifest; only the 7-Zip review
date changed in that subject. The current metadata review binds those four
existing values to the current complete manifest and refuses unrelated or
duplicate value locations. This is a metadata-role revalidation, not a new
download, binary qualification, license grant, or scanner alert dismissal.

**Historical-only benchmark metadata review (not active).** The prior
Zstd 1.5.7 standalone comparator value is absent from the current manifest,
which identifies Zstd 1.6.0. Preserve the exact old review below as historical
evidence; it is not included in the active metadata review ledger. No new
comparator digest is admitted by this change. The reviewed historical source
is `tools/benchmark_permissions.json` at commit
`7023420e5918de59776e05a162a8ac7a2c914079`, Git blob
`dfbb444e81531b8585bee837ac9d7b6254058189`, 12,773 bytes with SHA-256
`d4759f5925bbe8ba05e9466e2677031667caa3fa90127e177a1bbf7db5998435`.

```csv
path,rule,input_sha256,public_value,value_kind,evidence
tools/benchmark_permissions.json,DS173237,d4759f5925bbe8ba05e9466e2677031667caa3fa90127e177a1bbf7db5998435,8076aae03feac7c66b319579e82172eed168deed2a3f25e5e2d3c60f55e84111,sha256,docs/security-code-scanning.md#finding-triage
```

The four `sha256`/`derived_sha256` values in the current Semgrep distribution
manifest are public artifact integrity metadata, not authentication material.
Both original wheels were checked against the pinned official distribution
bytes; both derived hashes were recomputed by the deterministic builder after
the exact reviewed dependency metadata changes. The metadata ledger binds these
four values to the complete current manifest. Raw DS173237 reports remain
retained, and a changed manifest or value expires the corresponding review.

The [coverage collector integrity review](security-reviews/coverage-integrity.md)
documents individually recomputed public installer and runtime hashes under the
maintainer's authorization for exact proven false positives. The metadata ledger
binds each value to the complete manifest; raw reports remain retained and no
source-code rule is suppressed.

The [HIP coverage provenance review](security-reviews/hip-coverage-provenance.md)
identifies the public ROCm LLVM commit in the shared profiler toolchain manifest.
Its exact value, complete manifest hash, official source URL and typed metadata
role are required for admission. Build and qualification retain the same revision
pin; source code and tests cannot inherit this metadata disposition.

The [individual Crawl4AI public-example review](security-reviews/crawl4ai-public-proxies.md)
records the maintainer's exact authorization for four historical URI examples
and their public integrity identities. Its separate approval cohort preserves
the original NLTK ledger bytes and bindings. Metadata admission requires the
complete cohort hash and exact approved digest; source, location, value or
scanner changes expire the relevant review. Every sanitized raw finding is
retained, and no source-code vulnerability is closed by these dispositions.

The [6 October public-test review](security-reviews/crawl4ai-public-tests.md)
records four separately authorized parser/filter fixtures and their five public
integrity values. Its independent cohort preserves both earlier ledgers. The
consumer binds actual member/source locations separately from reported archive
attributions, and rejects verified credentials or any unmatched identity.

The maintainer approved the ten exact integrity metadata records in
[the 5 October review](https://github.com/strmt7/FlitzZip/blob/37e8bc1f03bfc02aa74b5ed12d8f303126df67b2/docs/history/security/security-public-checksum-review-2026-10-05.md). These
cover original corpus, comparator binary and license-notice hashes. Raw reports
remain intact, changed file bytes or values expire admission, and source/test
findings cannot use this metadata ledger. This approval does not dismiss hosted
alerts or close unresolved legal, source, GPU or release obligations.

The [NLTK public commit review](https://github.com/strmt7/FlitzZip/blob/37e8bc1f03bfc02aa74b5ed12d8f303126df67b2/docs/history/security/security-nltk-public-commit-review-2026-10-05.md)
documents one additional provenance report. Its status and individual maintainer
authorization are recorded in that review; the admission ledger cannot inherit
the earlier checksum approvals for this separate value.

The [latest individual review](https://github.com/strmt7/FlitzZip/blob/37e8bc1f03bfc02aa74b5ed12d8f303126df67b2/docs/history/security/security-finding-review-2026-10-03.md#latest-individual-metadata-triage)
records five metadata/namespace false-positive dispositions at `ed3ea0f`.
Each has its own source/producer evidence and GitHub audit comment. They are
not automatic closures or code-finding exemptions; all remaining source and
test findings stay in the review queue.

Keep all scanners enabled and retain their raw reports. A green workflow means
the scanner completed, not that GitHub has zero open alerts. Inspect alerts for
the exact pushed SHA and record whether each result is actionable, a verified
false positive, or unresolved. Do not alter application code or remove
reproducibility data just to reduce an alert count.

DevSkim rule `DS173237` matches quoted hexadecimal strings of at least 30
characters, including ordinary benchmark SHA-256 digests and commit IDs.
The current 7-Zip comparator binary hashes have [individual provenance and
execution review](benchmark-permissions.md#7-zip-comparator-installation);
the metadata ledger binds each highlighted value to the complete manifest.
Before marking an individual result false positive, verify the highlighted
value and its structured field (`*_sha256` or `source_commit`) against the
record producer; historical Silesia `md5` metadata and pinned SHA-256 corpus
constants require the same provenance check. Require the Gitleaks
history/working-tree and TruffleHog history jobs to pass. An unfamiliar field, token-shaped surrounding
context, or failed secret scan remains open for investigation. Rule `DS137138`
can also flag the mandatory `http://www.w3.org/2000/svg` XML namespace;
validate the exact namespace and its use before triage. Never blanket-disable
either rule. Dismiss confirmed false positives with a specific GitHub audit
comment; do not dismiss unresolved findings or change the source to evade a
pattern.

The October 3 beta records contain two source-file SHA-256 fields whose names
include `sdk_byte_access`. Gitleaks' generic API-key detector reported 32
occurrences. Each digest matches both its recorded Git blob and current source
bytes. The maintainer authorized exclusions for verified metadata only, with
actual code findings retained. `.github/gitleaks.toml` extends every default
rule and admits only those two exact filename/digest pairs within the guarded
passive report directory, without date-specific filenames. Changed values,
authentication fields, extra same-line
content and unrelated paths remain detectable. The pinned 8.30.1 scanner passed
the complete local history with this policy and five real scanner boundary
checks; hosted history and working-tree acceptance still require a new run.
DevSkim uses the separate input-role contract above; this checksum policy does
not alter DevSkim rules or suppress any code findings.

On October 3, 2026, [alert 1742](https://github.com/strmt7/FlitzZip/security/code-scanning/1742)
was confirmed to match the public ROCm archive SHA-256 pin, which
`download_archive` verifies against archive bytes. [Alert 1743](https://github.com/strmt7/FlitzZip/security/code-scanning/1743)
matched HTTP metadata in a negative redirect test; `NoRedirect.redirect_request`
unconditionally raises before network I/O, while production downloads require
HTTPS. Both dispositions reviewed source at `be30316` and required the passing
Gitleaks history/working-tree and TruffleHog history steps in
[security run 37100463323](https://github.com/strmt7/FlitzZip/actions/runs/37100463323).
Each alert has its own evidence comment. No rule, scan scope or test was removed.

On October 3, [alert 1754](https://github.com/strmt7/FlitzZip/security/code-scanning/1754)
and [alert 1753](https://github.com/strmt7/FlitzZip/security/code-scanning/1753)
were individually confirmed to match the pinned `archive_sha256` and
`member.sha256` in `household-power-source.json` at `5c1101f`. These are locally
observed public dataset digests, not credentials or publisher-signed hashes.
The actual acquisition authenticated the complete 20,640,916-byte official ZIP
and its 132,960,755-byte member, including complete-member CRC. The producer in
`tools/acquire_benchmark_corpus.py` compares complete bytes against these fields
before writing excerpts. Gitleaks history/working-tree and TruffleHog history
passed for the exact SHA in
[run 37114057563](https://github.com/strmt7/FlitzZip/actions/runs/37114057563).
Both alerts have specific false-positive comments within GitHub's 280-character
limit; the initial oversized comment was rejected before changing any alert.
The subsequent audit still reported 209 unapproved open alerts. No broader
disposition, scanner exclusion or source-pin removal followed this review.

## Scanner Dependency Remediation

The Semgrep environment is CI/development tooling. It is not shipped with the
native FlitzZip application. Its complete dependency graph is hash-locked in
`.github/requirements/requirements-semgrep-linux.txt`; installation uses normal
resolution followed by `pip check`, actual consumer regressions, and the full
scanner with its tracked coverage audit.

[The MCP session-retention advisory](https://github.com/modelcontextprotocol/python-sdk/security/advisories/GHSA-84m7-p3x7-pcfv)
is fixed in official MCP 1.30.0. Semgrep 1.185.0 still requires exactly MCP
1.29.0, so those official distributions cannot be installed together normally.
The repository identifies its narrow downstream packaging revision as
`semgrep==1.185.0+flitzzip.security1`. This is not an official Semgrep release.
The pinned artifact manifest records the original and derived Linux/Windows
x64 wheels. `tools/semgrep_distribution.py` validates the complete original
wheel and RECORD, then changes only the distribution version and the exact reviewed
MCP and OpenTelemetry requirements. Scanner source, executables, unrelated requirements, executable permissions, licenses
and notices remain unchanged. The version displayed by scanner code continues
to identify its upstream source; installed distribution metadata identifies the
downstream packaging revision.

The current rebase uses [Semgrep 1.185.0](https://github.com/semgrep/semgrep/releases/tag/v1.185.0)
and retains the existing packaging repair. Its resolved Linux dependency cohort
is qualified through a normal hash-checked installation, installed-consumer tests
and a complete source scan. The native scanner and Python package must report the
same upstream version. Package resolution alone does not establish compatibility.
The upstream release also restricts Windows subprocess lookup to fully qualified
`PATH` directories, preventing implicit execution from the scanned directory.

Activate the scanner environment before invoking its CLI and retain that
environment's executable directory first in `PATH` for later workflow steps.
Semgrep's native entry point can redispatch `pysemgrep` by basename; an absolute
initial command alone does not bind that child to the same installation.
The runtime gate independently checks the Python package, packaged native engine,
CLI, JSON and SARIF versions against the admitted upstream identity. It rejects
an older scanner selected through inherited `PATH`, even when installation
metadata and the fixture finding counts appear correct. This follows the normal
[virtual-environment activation contract](https://docs.python.org/3.14/library/venv.html#how-venvs-work).

The OpenTelemetry tracestate parsing advisory GHSA-xcq7-p3pf-p88h is fixed in
official API 1.45.1. Semgrep 1.185.0 still pins the affected 1.37 family.
The same explicitly authorized packaging exception now installs the coordinated
official API/SDK/OTLP 1.45.2 and requests/threading instrumentation 0.66b2 cohort.
This is an exact reviewed change, not a general resolver override. The complete
lock records the complete reviewed resolved cohort. Runtime qualification exercises a
bounded hostile-header parser regression, the scanner's real resource/exporter
consumers with an intercepted HTTP transport, and the existing scanner/MCP/JWT
controls. Linux execution remains required on the pushed revision.

The builder generates standard wheel records and deterministic stored ZIP members.
It checks the derived digest before publication and refuses existing output
directories. CI installs that exact wheel with the official fixed MCP release
through normal hash-checked dependency resolution. It does not edit an installed
environment or suppress the advisory. PyJWT remains on its official fixed release;
its malformed-token and actual Semgrep token-verifier regressions remain required.

The packaging contract tests corrupt source records, metadata drift, unsafe member
names, network extent/hash mismatches, output collisions and Windows/Linux metadata
line endings. Runtime tests and the full hosted scan qualify the actual consumer;
an offline packaging test alone does not establish compatibility or alert closure.
Retire this packaging revision when a compatible official Semgrep release passes
the same installation, runtime and scanner coverage checks. Historical experiments
remain in Git history and ignored local evidence, not in the current instructions.

Local Linux verification uses the same steps as CI, in fresh owned directories:

```sh
python -m unittest tools.test_semgrep_installation tools.test_semgrep_distribution
python -m tools.semgrep_distribution --output /tmp/flitzzip-semgrep-distribution
python -m venv /tmp/flitzzip-semgrep
/tmp/flitzzip-semgrep/bin/python -m pip install --require-hashes --only-binary=:all: --find-links /tmp/flitzzip-semgrep-distribution -r .github/requirements/requirements-semgrep-linux.txt
/tmp/flitzzip-semgrep/bin/python -m pip check
/tmp/flitzzip-semgrep/bin/python -m unittest tools.test_semgrep_runtime
```

Hosted remediation is complete only after the exact pushed commit passes its
scanner workflows and the post-push audit verifies the current alert instances.

## Required GitHub Repository Settings

Enable these in `strmt7/FlitzZip`:

1. `Settings > Code security and analysis > Code scanning`.
2. `Settings > Code security and analysis > Dependabot alerts`.
3. `Settings > Code security and analysis > Secret scanning`.
4. `Settings > Code security and analysis > Private vulnerability reporting`.
5. Branch protection or rulesets requiring `windows-ci`, `security`, and
   `Greenbone/OpenVAS integration audit` checks before protected-branch updates.
   The `scorecard` workflow is repository-level and runs on the default branch,
   not on pull-request refs.

## Greenbone/OpenVAS OIDC Broker

This integration qualifies an explicitly authorized network service, when one
is operated separately. The desktop application has no declared network-service
release target, so an unconfigured live scanner is not a desktop package gate.
The repository still requires its offline integration contracts and every product
source, dependency and package scan. A live run requires the configuration below
and fails when it is missing; it must never report an unperformed scan as passed.

Greenbone/OpenVAS is a real network scanner. It needs an authorized target and
a reachable Greenbone GMP endpoint. Do not point it at systems you do not own
or have explicit permission to scan.

Direct GitHub repository secrets are intentionally not used by the live scan
workflow. Zizmor correctly requires secret-consuming jobs to use dedicated
GitHub Actions environments, and Actions environments create deployment records.
Deployment records are forbidden in this repository, so private scanner
credentials must be resolved through an external OIDC broker.

Required repository variables:

- `GREENBONE_SECRET_PROVIDER_URL`: HTTPS endpoint for the scanner configuration
  broker. The broker must validate the GitHub OIDC token claims before returning
  any private scanner settings.
- `GREENBONE_SECRET_PROVIDER_AUDIENCE`: Optional OIDC audience. Defaults to
  `flitzzip-openvas`.

The broker must return this JSON object after validating the OIDC token:

```json
{
  "greenbone_host": "scanner.example",
  "greenbone_username": "flitzzip-ci",
  "greenbone_password": "redacted",
  "greenbone_target": "authorized-target.example",
  "greenbone_port": "9390",
  "greenbone_scan_config_id": "daba56c8-73ec-11df-a475-002264764cea",
  "greenbone_scanner_id": "08b69003-5fc2-4037-a479-93b440211c73",
  "greenbone_port_list_id": "",
  "greenbone_max_minutes": "180",
  "greenbone_delete_task": "true",
  "vulnetix_org_id": "<organization UUID>",
  "vulnetix_api_key": "<hexadecimal API key>"
}
```

Required returned fields:

- `greenbone_host`: Greenbone/GVM host reachable from GitHub Actions.
- `greenbone_username`: Greenbone user with permission to create targets,
  create tasks, start tasks, read reports, and delete temporary tasks.
- `greenbone_password`: Password for `greenbone_username`.
- `greenbone_target`: Authorized host, IP, or CIDR to scan by default. A
  manual `workflow_dispatch` target is a request for broker authorization, not
  an override. Only the broker-returned target becomes the effective scan target.
- `vulnetix_org_id`: Vulnetix organization UUID for uploading OpenVAS results.
- `vulnetix_api_key`: Hexadecimal API key used by the pinned action to
  authenticate and verify access before uploading the complete SARIF report.
  The resolver validates and masks both fields before emitting any outputs.

Optional returned fields:

- `greenbone_port`: GMP TLS port. Defaults to `9390`.
- `greenbone_scan_config_id`: Scan config UUID. Defaults to the Greenbone
  "Full and fast" UUID used in the official scripting examples.
- `greenbone_scanner_id`: Scanner UUID. Defaults to the OpenVAS scanner UUID
  used in the official scripting examples.
- `greenbone_port_list_id`: Optional port-list UUID if your Greenbone setup
  requires an explicit list.
- `greenbone_max_minutes`: Maximum scan wait time. Defaults to `180`.
- `greenbone_delete_task`: Whether to delete the temporary scan task and target
  after report collection or failure cleanup. Defaults to `true`.

Create the repository variables through the GitHub UI:

1. Open `https://github.com/strmt7/FlitzZip`.
2. Go to `Settings > Secrets and variables > Actions`.
3. Add each required value under `Variables`.

Do not create a GitHub Actions environment for this workflow. FlitzZip
workflows must never create deployment records, and scanner credentials must
stay outside GitHub Actions.

Create the same repository variables with GitHub CLI:

```powershell
gh variable set GREENBONE_SECRET_PROVIDER_URL -R strmt7/FlitzZip --body https://scanner-broker.example/flitzzip/openvas
gh variable set GREENBONE_SECRET_PROVIDER_AUDIENCE -R strmt7/FlitzZip --body flitzzip-openvas
```

The variable values are non-secret broker routing metadata. Do not put
Greenbone passwords, scanner targets, or Vulnetix organization IDs in GitHub
variables.

## Operational Rules

- The FlitzZip lint stack is intentionally language-specific. It uses
  `clang-format` for owned C/C++ files, PSScriptAnalyzer for PowerShell, Ruff
  for Python helper scripts, yamllint for GitHub YAML, pymarkdownlnt for
  Markdown, and cmakelang for CMake. The Python/Docker reference repository
  pattern of separate Ruff/Mypy/Vulture/Super-Linter lanes is useful as a CI
  shape, but FlitzZip does not run linters for languages or container surfaces
  that are not part of this Windows-native C++ product.
- CodeQL C++ uses `build-mode: manual` on `windows-2022` with
  `tools/build.ps1 -Configuration Release -CpuOnlyValidation`. Build-free C/C++
  analysis under-modeled FlitzZip's Win32, GDI+, HIP-boundary, and vendored C
  sources and produced parser-artifact alerts such as namespace qualifiers,
  macros, and typed pointer arithmetic being reported as code issues. Manual
  Windows tracing is the default security signal because it uses real compiler
  inputs. Native/query input changes and broad qualifications also compile the HIP
  configuration in its own complete database, retaining CPU branches and covering
  HIP-only host orchestration and trusted module admission. Mutually exclusive
  definitions must not be merged: identical static registrar constructors can
  otherwise refer to only one variant of a conditionally compiled test callback.
  The CPU analysis keeps `/language:c-cpp`; HIP uses the additional stable
  `/language:c-cpp/configuration:hip-host` category. Both retain complete SARIF
  and the security-extended/security-and-quality suites. A failed planner admits
  both configurations. Device-kernel
  extraction is not claimed; the six-target compile lane, source scanners,
  kernel review and actual GPU tests retain that separate coverage.
- Do not split CodeQL C++ by FlitzZip subdirectory. Subdirectory-parallel CodeQL
  can be useful for independent interpreted-language monorepos, but FlitzZip is
  one C++ product whose archive parser, path validation, CLI, GUI, and GPU
  boundary share data flow. Partial C++ databases can hide cross-component
  vulnerabilities.
- The generated Win32 logo header is deterministic visual geometry validated by
  `tools\verify_brand_assets.ps1`; keep it covered by the manual Windows build
  database and do not add CodeQL path exclusions for generated source.
- The maintainer's [governance baseline](../.github/scanner-governance-baseline.json)
  accepts the exact CodeReview and CII Best Practices reports as a pass. The
  audit binds repository, alert number, producer and rule; other identities
  remain outside this baseline. It retains raw reports and does not claim peer review or
  certification was completed. Source fixes require fresh analysis of the
  repaired revision; this baseline cannot admit a source finding.
- After every push that changes security, workflows, dependencies, packaging, or
  release artifacts, run:

  ```powershell
  tools\github_post_push_audit.ps1
  ```

  The audit checks that no GitHub deployment records exist and that no
  code-scanning alerts remain open. It retains complete pagination and history.
- For a requested review of current and resolved incidents, run the same audit
  with `-IncludeHistory -HistoryReportPath out/security/history-review.json`.
  Use a new filename for each refresh; existing reports are never overwritten.
  It queries every state once, saves minimal incident evidence and rule/state
  totals, then applies the unchanged open-alert gate. An unresolved finding still
  fails the command after its report is saved. Ordinary post-push checks remain
  open-only to avoid repeatedly downloading the entire history.
  See [the review and recurrence map](https://github.com/strmt7/FlitzZip/blob/37e8bc1f03bfc02aa74b5ed12d8f303126df67b2/docs/history/security/code-scanning-history-review.md).
- The push and pull-request lane validates the workflow, hash-locked Greenbone
  tools, and GMP script contract without touching a network target.
- The scheduled/manual live scan lane fails closed with an explicit report when
  the OIDC broker is absent or omits required Greenbone/Vulnetix settings. It
  does not claim a host scan succeeded.
- The live scan lane fails when Greenbone reports any critical, high, medium,
  or low vulnerability count.
- Pull requests do not run the live network scan. The live lane is scheduled
  and manual-only.
- Scanner scope must not be narrowed only to silence findings. Any exclusion
  needs a documented false-positive or generated-file rationale.
- DevSkim runs through the .NET CLI package instead of the container action so
  security CI does not depend on building the action image from Microsoft
  Container Registry during every run. This is a scanner execution hardening,
  not a scan-scope reduction.
- `.semgrepignore` is intentionally present with comments only. It overrides
  Semgrep's default ignore list so tests and vendored code are scanned.
- Security findings should be fixed at the root cause. Suppressions are allowed
  only after the evidence is documented in this runbook or an issue.
- Workflows must never create GitHub deployment records. GitHub Actions
  `environment:` blocks and `deployment:` keys are forbidden by local security
  checks.
- Workflow `run` blocks must not interpolate `${{ github.* }}` directly. Put
  untrusted GitHub context values in `env:` and quote the environment variables
  inside the shell script. This is enforced locally by changed-file hygiene and
  repo-wide security scans.
- Refresh GitHub Security tab alerts after every security remediation push.
