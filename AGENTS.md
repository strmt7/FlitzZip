# FlitzZip Agent Instructions

This is the repository entry point. Detailed rules remain normative in
[the operating guide](docs/agent-operating-guide.md); use the reading map below
to load only the relevant sections. Moving a rule into the guide does not make
it optional. Do not duplicate that guide into prompts, skills, or new policy files. Re-read instructions when they change or when the task enters a new
domain, not after every unchanged checkpoint.

## Mission And Boundaries

FlitzZip is a Windows-native C++20 archive application. AMD HIP is the only
approved current GPU compute boundary and the preferred product route. A future
non-HIP compatibility route for older hardware requires separate authorization,
exact output-equivalence, runtime and platform qualification; neither CPU nor
software rendering is evidence of GPU execution. `.flzip` is its versioned native format;
compatibility formats use their documented in-process adapters. CPU fallback
must never masquerade as required-HIP compression. Preserve format semantics
and capability limits in `docs/archive-format-support.md` and
`docs/native-flzip-format.md`.

Use FlitzZip and `.flzip` consistently in active interfaces, artifacts and
documentation. Predecessor names belong only to explicitly tested migration
inputs or immutable evidence; do not reintroduce old command aliases. Preserve
wire signatures and upgrade identities when a naming change does not change
the underlying format or product lineage.

- Use Windows-native PowerShell, CMake, MSVC, and optional HIP. Do not use WSL
  unless the maintainer explicitly requests it.
- Preserve unrelated working-tree changes. Never use destructive Git commands
  without explicit authorization. Stage only intentional source/docs/config.
- Develop and publish on `main`. Do not create development branches or pull
  requests unless the maintainer explicitly authorizes an exception for that task.
- Do not commit credentials, tokens, personal paths, host identities, build
  artifacts, crash dumps, or generated binaries. Pinned provenance archives
  under `third_party/upstream/**` are the only tracked archive exception.
- Keep tokens out of remotes and config. Use short-lived authentication only
  for a single push. Never expose credentials in output or documents.
- Run local builds and tests with the [documented tools](docs/agent-operating-guide.md#build-and-test-commands)
  under normal host protections. Respect memory limits. Local verification does
  not itself require release signing or a custom supervisor. Preserve the
  mandatory skill and research-routing policies below; use the relevant tools.
- Do not stop, reconfigure, or interfere with unrelated host work. Defer only
  benchmark timing when substantial CPU/GPU/RAM/storage contention makes the
  measurement unreliable; ordinary correctness work need not wait for idle.
- Follow the [owned-work lifecycle](docs/agent-operating-guide.md#owned-work-and-cleanup)
  for task-created processes, containers, jobs and host registrations. Account
  for cleanup on success, failure and cancellation; do not leave unrequested
  background services, scheduled tasks or other persistent host work.
- Work as one agent. Do not spawn, fork, delegate, or fan out model workers
  unless the maintainer explicitly reverses that rule for a specific task.
  The sole standing exception is the Codex Security vulnerability scanner:
  invoke it on demand only, when explicitly requested by the maintainer. Use
  its serial or one-worker path when supported honestly. Spawn workers only
  when that requested scan genuinely requires delegation or the maintainer
  explicitly authorizes it, using the minimum worker count. Other skills'
  delegation recommendations must be executed serially here.
- Do not add Actions `environment:` blocks or `deployment:` keys. Workflows
  must not create deployment records. Private scanner configuration belongs
  behind the documented OIDC broker, never directly in workflow YAML.
- Use pinned, provenance-recorded dependencies. New runtime dependencies need
  maintainer approval and rationale. Do not edit upstream provenance archives.
- Target future end-user distribution through the Microsoft Store only: a
  free base application and separately approved premium features purchased
  through the Store. No alternative payment integration or direct owner/user
  development-build delivery. Keep new-work premium admission separate from
  existing-data access, integrity, recovery, cancellation and safe completion.
  A customer purchase requires an explicit user action in the official Store
  UI. Development agents must not make purchases, submit or publish without
  explicit maintainer authorization. Historical and engineering package checks
  are not product
  release authorization. Qualification includes exact shipped code, dependency
  rights, package identity/signing and supported Windows with Smart App Control
  enabled; unresolved rights or paid prerequisites remain blocking.
- Preserve the canonical `flitzzip-logo-mark` artwork. Product text must use
  the existing native rendering system; read the GUI rules before UI changes.
- Do not launch the GUI for routine automated work. For requested UI work,
  announce the smoke test first and do not build/package while its GUI runs.

## Shared development tools (mandatory)

FlitzZip, FlitzFS and FlitzRAM use the same mandatory development tool roles.
These are development requirements, not product runtime dependencies.

- Caveman and CocoIndex are mandatory. Apply the Caveman concise internal
  communication method on every task; preserve exact evidence, negation,
  safety and technical detail, and use normal clear public prose. A reviewed
  prompt-only profile does not require a hook, external service or runtime.
- Use the latest independently qualified, pinned local CocoIndex Code profile
  first for broad conceptual code navigation. Bind its reviewed provider and
  private cache to the current source, limit results, retain actual-use and
  freshness evidence, and confirm matches against the source. Direct source
  reads and exact searches such as `rg` remain authoritative for identifiers,
  paths, counts and technical claims. Never overwrite another repository's
  registration, credentials or index.
- Use an independently qualified, pinned self-hosted Crawl4AI profile first
  for supported web-page reading and crawling. Use documented upstream
  configuration, robots checks, finite limits and URL, status, text, version and
  digest evidence. Search remains available for discovery; use exact native
  transports for API, package, source and license bytes. Search snippets are
  not evidence. Do not use an external LLM, personal account or
  browser profile, stealth, challenge or access-control bypass to obtain research content.
- Missing, blocked, unqualified or unsupported tools must be recorded as
  a specific HOLD, not a successful invocation, waiver or removal. Use a
  permitted direct primary-source or exact-search alternative after a
  measured unavailable or unsupported result, retain the failed evidence
  and continue unaffected work. Do not rerun endlessly or infer authority
  from an unavailable tool.
- Where a required profile is absent, establish the exact latest publisher
  candidate, its dependency closure, license and zero-fee eligibility before
  proposing the repository-local integration. Keep the currently qualified
  version distinct from a newer unqualified candidate. Provisioning,
  acquisition, automatic hooks and shared caches require their own authorized
  scope; no implicit install, paid prerequisite, product redistribution,
  license bypass or deletion of an existing development tool is authorized
  by this rule. Preserve prior source grants and independent build/test lanes.

- Apply `.agents/skills/caveman/SKILL.md` and use
  `.agents/skills/cocoindex-code-search/SKILL.md` first for broad conceptual
  code navigation. The current [development context](docs/development-context.md)
  defines bounded startup, actual-use evidence and freshness checks.
- Use the self-hosted [Crawl4AI research tool](docs/crawl4ai.md) for web-page
  reading and crawling first. Invoke its documented portable launcher only
  within the authorized, qualified tool scope; do not authorize a new
  installation implicitly. Preserve access failures and use the permitted
  alternative under the operating guide only for a measured restriction or
  unsupported result, not a bypass. Search remains available for discovery;
  the guide defines evidence, diagnosis and access boundaries.

## Required Reading

Read `README.md`, the active `IMPLEMENTATION_PLAN.md` and the relevant source before editing. Read the criteria for each affected work package. Use the table below to select exact headings in the [operating guide](docs/agent-operating-guide.md) and the linked domain material. Read every applicable row. Broad or uncertain changes require the complete **Non-Negotiable Boundaries** section and all affected domains.

| Work | Required guide sections and domain documents |
| --- | --- |
| Any source change | Working Environment And Source Control; Verification And Source Use; Engineering Quality Baseline; Coding Standards; Required Function Documentation |
| Installing pinned tools or accepting required tool agreements, changing product or upstream notices, their manifest or generator | Toolchain Agreements; Desktop Dialogs And License Notices for notices |
| Locating modules or dependencies | Mission and the complete Project Map entries for the module and its dependencies. Read the full Project Map for discovery, cross-component work or uncertain ownership |
| GUI, state, input, drawing, settings | Desktop Dialogs And License Notices; Desktop Debugging, Input And Branding; GUI Rules; `docs/debugging-strategy.md`; `docs/design.md`; persisted preferences also require `docs/development/persistence-and-upgrades.md` |
| Archive formats, parsing, create/extract, overwrite | Format And Detection Boundaries; Mission; Security Rules; `docs/archive-format-support.md`; `docs/native-flzip-format.md` when native format/detection changes |
| CPU/GPU performance, compression policy, benchmarks | Compression Backends And Performance; Build And Test Commands; `docs/performance-block-size-validation.md`; `docs/compression-level-and-benchmark-suite.md`; `docs/gpu-accelerated-ui-and-codec-research.md` |
| Alternative GPU building blocks | Performance row plus `docs/compression-backend-evaluation.md` |
| Tools, workflows, MCP, skills, agent routing | Refactoring And Workflow Changes; Toolchain Agreements when accepting tool agreements; Security Rules; Git Workflow; `docs/engineering-learning-loop.md` |
| DeepSource inventory and triage | `.agents/skills/flitzzip-security/SKILL.md`; `docs/security-code-scanning.md#retrieve-every-active-occurrence`; use `tools/deepsource_inventory.py`, requiring its complete source-matched manifest rather than a capped CLI export |
| Installer, packaging, release, versioning | Toolchain Agreements; Desktop Dialogs And License Notices for installer UI or notices; Security Rules; Git Workflow; `docs/release.md`; `docs/development/persistence-and-upgrades.md` |
| Refactoring or automatic cleanup | Refactoring And Workflow Changes; `docs/refactoring-governance.md`; run `tools/refactor_audit.ps1` before broad cleanup |
| Bug investigation, intermittent failures, coverage gaps | Desktop Debugging, Input And Branding for broad bug hunting or GUI issues; `.agents/skills/flitzzip-test-investigation/SKILL.md`; `docs/debugging-strategy.md#investigation-contract`; `docs/code-coverage.md#meaningful-tests` |
| New archive-product behavior | Product Comparisons; `docs/product-behavior-audit.md` and the affected domain rows; do not copy reference code/UI |
| Documentation only | The domain rules for claims being changed, including Desktop Debugging, Input And Branding for artwork and Refactoring And Workflow Changes for README logos or CI badges; do not load unrelated source domains |
| Commit, push, final handoff | Git Workflow; Agent Workflow; `docs/targeted-verification.md` |

## Change And Verification Loop

Inspect `git status --short`. Run `tools\verification_plan.ps1 -IncludeUntracked` and `tools\verify_changes.ps1 -IncludeUntracked` for working-tree changes. Read command roles before execution. Offline contracts stay offline. Classify unknown paths, test the changed behavior and its direct callers, and use `-Full` when the impact warrants it. Record deferred checks explicitly. [Targeted verification](docs/targeted-verification.md)

- Apply the code, function-documentation, complexity and coverage requirements to each change, including local vendor adaptations. Unmodified imports require exact-source proof. Inspect siblings of a confirmed defect and retain a reproducer and recurrence guard. Preserve review scope when code moves. [Refactoring governance](docs/refactoring-governance.md#verified-upstream-imports) · [Learning loop](docs/engineering-learning-loop.md) · [Exact-source reviews](docs/security-source-remediation-redesign.md) · [Coverage acceptance](docs/code-coverage.md#release-acceptance)
- Run independent readers for writer changes, the format matrix for routing or adapter changes, and all-page GUI smoke and screenshot review for GUI changes. Follow the shared-host and RAM-only measurement rules. Compare equal efforts, complete archive sizes and real HIP telemetry. Repeat noisy differences before making performance claims. Product builds require HIP. [Build and test commands](docs/agent-operating-guide.md#build-and-test-commands)
- Select `-Checkpoint intermediate` while development continues, sample the exact pushed SHA once and retain pending results. Use `-Checkpoint final` and the final wait and audit for handoff or release. Retain all locally required checks for both. Follow release criteria and exact-version replacement authorization. [Git workflow](docs/agent-operating-guide.md#git-workflow) · [Release qualification](docs/release.md#acceptance-criteria)

## Context And Token Efficiency

Use [development context](docs/development-context.md) across source, documents,
MCP, research and verification. Inspect outlines and selected report fields first;
read the exact required source next. Retain complete logs locally and return bounded
results with explicit omissions and continuations. Reuse only evidence whose
relevant identities still match. Keep one current local continuation note; durable
rules belong in their canonical guide and executable contracts. Never reduce code
quality, required coverage, security checks or evidence to save tokens.

## Communication

Report blocking tool/service errors immediately with the exact returned cause,
affected work, and next actionable step. Distinguish access-check failures from
eligibility denials. Keep unrelated work moving; do not retry unchanged failures
without new evidence. Report verified outcomes, remaining work, deferred gates,
and measurement limits without promising universal compatibility, zero bugs,
or unmeasured speedups.
