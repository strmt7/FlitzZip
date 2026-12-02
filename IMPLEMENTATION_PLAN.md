# FlitzZip Implementation Plan

## Current Milestone

Prepare FlitzZip 0.8.0 for Windows 11 x64. Development on `main` can qualify
archive operations, desktop recovery and installation on the CPU while the
maintainer's AMD machine is unavailable. The maintainer owns GPU implementation,
real-device validation and the decision to tag or publish a HIP-enabled beta.
[Release criteria](docs/release.md#acceptance-criteria) ·
[Coverage acceptance](docs/code-coverage.md#release-acceptance)

Read [agent instructions](AGENTS.md) before execution. Keep one current ignored
continuation note with source identities, evidence paths and the next action.
Completed chronological reports belong in local artifacts and Git history.

## Current Assessment

The latest complete CPU qualification tested `9cec44b` on 2 December 2026. Its portable and installed programs ran with CPU fallback. The implementation plan gives the architecture decisions, fixtures, commands and remaining acceptance steps. [Qualified source](https://github.com/strmt7/FlitzZip/commit/9cec44b9ffd23eaaf66661a8ed023fd1baf840fd) · [Detailed plan](docs/development/release-implementation-plan.md)

| Area | Evidence from the product and its consumers |
| --- | --- |
| Windows correctness | The CPU package job passed 1,483 native cases, all 8 CTest suites and the 36-format public matrix. Windows 2025 Release passed its selected tests. The Debug build, CPU tests and coverage succeeded. Its separately owned repository policy step failed. [Package job](https://github.com/strmt7/FlitzZip/actions/runs/46880862713/job/143459217042) · [Release job](https://github.com/strmt7/FlitzZip/actions/runs/46880863135/job/143459219336) · [Debug job](https://github.com/strmt7/FlitzZip/actions/runs/46880863135/job/143459218605) |
| Desktop recovery | Queue exposes both file pickers and every page to Windows accessibility. The portable smoke opened and cancelled the real Windows shell dialogs, navigated to Extract and checked the named destination, member state, cancellation and approved recovery. Native tests verified that Stop preserves an existing target, retry writes the expected bytes and fractional coordinates hit the correct control on a negative virtual screen. The artifact includes 12 captures of all eight pages and restore decisions at a 1,008 × 689 client size and 96 DPI. [Package receipt and captures](https://github.com/strmt7/FlitzZip/actions/runs/46880862713/artifacts/15604022681) |
| Archive interoperability | The packaged CLI restored an independently authored extensionless Zstandard stream with leading metadata. A separate public Win64 comparison restored 19 of 19 valid inputs and rejected both ambiguous controls. Earlier qualification covered all 13 writers, 42 independent readbacks across 12 compatibility writers and repeat backups with nine directory writers. A 2,048-member ZIP produced a 341-byte summary. LZMA verification removed 131,073 bytes of copying in its fixed comparison. [Archive procedures](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands) · [LZMA contract](docs/compatibility-stream-contracts.md#extraction-boundary-inventory) |
| Installation | All 136 declared files matched. Portable, installed and repaired CLIs recovered a repeated FLZIP backup and an independent ZIP. FLZIP wire versions 1 and 6 passed independent byte checks. Start Menu launch worked before and after repair. Uninstall preserved the preferences and unrelated user file. A separate fixture exercised 13 installer transactions, including rollback, upgrades and downgrade refusal. [Distribution procedure](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution) · [Transaction logs](https://github.com/strmt7/FlitzZip/actions/runs/46777091856/artifacts/15554513264) |
| Source and architecture | The corresponding-source ZIP matched all 1,227 tracked files byte for byte. The full tree contains 377,463 physical text lines. The CPU product index covers 48,610 lines across 238 files. All 235 eligible native sources and headers reached a Windows-target compiler, and all 200 product and test translation units passed. [Source review](docs/development/release-implementation-plan.md#source-review-and-architecture) |
| Debug coverage | The CPU tests executed 22,517 of 24,929 measured executable lines across 198 files. For `11396b5..9cec44b`, 3,754 of 4,332 mapped changed lines ran. The report lists 96 unmeasured sources. 24 changed files were absent and 6 had no mapped changed line. Interactive GUI-host and device collection have separate scopes. [Coverage artifact](https://github.com/strmt7/FlitzZip/actions/runs/46880863135/artifacts/15602544366) · [Reproduce the comparison](docs/code-coverage.md#review-a-candidate-range) |

| Internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `c0cd96a472145f6dc60b6474c8a2875c0f1c25be33c4eebcffe9b62cd409a0d3` |
| Per-machine MSI | `e10f161d01a63ec3c5a2461ce8c08b4606ec4a6d50000d123f23f635e28afd55` |
| Portable GUI | `cba4c1c3bb50e3857aef5782eaf4ca3b778a36db88595ff2142a9f23c6178541` |
| Portable CLI | `1d10877df041d678d5f7804b7b4b2e52905c5e3777437e762b36a2c40b2e99fb` |
| Corresponding-source ZIP | `86f6893cb8bdb5fa0e4eb893560a6b285b93f63542f2e8114720df39f04a5e63` |

For a later candidate, find its CPU package run by full commit ID. Compare the receipt’s `sourceCommit` and binaries with the selected artifacts. Use the original comparison base and downloaded GitHub metadata with `tools.coverage_delta`. Its default output contains totals and missing scopes. Add `--details` to locate individual uncovered lines. Historical receipts qualify their recorded inputs. [Coverage procedure](docs/code-coverage.md#review-a-candidate-range)

## Release Blockers

1. **Freeze the candidate.** Record the source, complete comparison range,
   runtime inputs, toolchain and executable identities. Review the affected
   Q01/U01 user journeys and changed-line coverage, including every relevant
   unmeasured file. [Qualification criteria](docs/development/work-package-criteria.md)
2. **Finish interactive and hardware acceptance.** On Windows 11 record Explorer,
   Narrator, keyboard focus, mixed-monitor DPI and restore decisions. The
   maintainer runs real AMD/HIP correctness, failure recovery and device
   coverage. Benchmarks and corpus studies require separate authorization.
3. **Qualify the final artifacts.** Build the candidate ZIP and MSI together.
   Compare the payload, notices, digests and corresponding source. Run the
   portable recovery matrix and disposable installer lifecycle, including
   repairs, upgrades, rollback and uninstall. [Distribution procedure](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)
4. **Complete separately owned admission.** The security owner resolves the
   affected repository policy failure and completes the required final-SHA
   audit and security work. Maintain existing coverage and governance
   criteria. [Release rules](docs/release.md#acceptance-criteria)
5. **Present the decision.** Provide the maintainer with the tested package
   identities, support scope, coverage, known limitations and remaining
   risks. The maintainer authorizes a tag or publication.

## Execution Order

Select the affected commands with the [verification planner](docs/targeted-verification.md).
Keep the original comparison range when repairing a failure. Record the original
regression, passing public consumer, source identity and executable digests.
Rebuild the distribution when an installed manual changes. The
[coverage policy](docs/code-coverage.md#release-acceptance) defines how to
record missing scopes.

## Product priorities from the repository review

Prioritize an accurate restore decision, a repeatable verified backup and CPU
recovery from the distributed product. The [delivery plan](docs/development/release-implementation-plan.md)
orders the work and gives each step a fixture, an owner and an observable result.
The [archive workflow roadmap](docs/development/archive-workflow-roadmap.md)
owns format-specific design and the desktop inventory contract.

## Next Coherent Round

1. For a new source change, select the affected Windows CPU commands and
   replay any regression through the same public consumer. Retain the package,
   format-matrix and coverage receipts for that source.
   [Windows qualification](docs/development/release-implementation-plan.md#1-get-current-windows-cpu-evidence)
2. Complete the interactive Windows 11 session. Record exactly what Narrator
   announces for a new file, existing file and overwrite decision. Cancel,
   retry, restore and move the window between differently scaled monitors.
   [Desktop procedure](docs/development/release-implementation-plan.md#interactive-windows-11-procedure)
3. Once the maintainer selects the candidate, rerun public recovery, exact
   distribution checks and the installer lifecycle against its paired artifacts.
   [Archive acceptance](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands) · [Installer acceptance](docs/development/release-implementation-plan.md#4-qualify-installation-on-a-disposable-windows-host)
4. The maintainer qualifies the physical AMD hardware and obtains the separately
   owned acceptance evidence before deciding whether to publish.
   [Handoff](docs/development/release-implementation-plan.md#5-keep-research-refactoring-and-handoff-inexpensive)

N01 requires its private correctness prerequisites before public kind-14/version-12
emission can be considered. N02 requires separate authorization for a representative
size and speed study. Keep the current release on the documented wire format.

The detailed implementation and acceptance criteria live together in the [work package guide](docs/development/work-package-criteria.md). Read each affected package before implementation.

## Q01 And U01 — Candidate Review And User Experience

Review changed archive, desktop, runtime and installation workflows. [Criteria](docs/development/work-package-criteria.md#q01-and-u01--candidate-review-and-user-experience)

## C01 — Complete-Size Effort Contracts

Independent readers recovered all 360 compatibility outputs across five fixed
fixtures, eight writers and levels 1–9. On a repeated 401,408-byte input, ZIP
grew from 1,979 to 1,986 bytes and Gzip from 1,861 to 1,868 between levels 3 and
4. Use these cases to check complete-size selection and count its extra encoder
work before proposing a change. The user guide describes the existing effort
contract. [Criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts) ·
[Compression settings](docs/using-flitzzip.md#choose-compression-settings)

## C02 — CPU Codec And Streaming Efficiency

Check CPU method selection, codec work and streaming archive operations. [Criteria](docs/development/work-package-criteria.md#c02--cpu-codec-and-streaming-efficiency)

## Approved Entropy Extension

The pending native entropy extension has separate correctness and adoption criteria. [Criteria](docs/development/work-package-criteria.md#approved-entropy-extension)

### N01 — Integrated Correctness Before Adoption

Require integrated correctness before adopting the proposed format extension. [Criteria](docs/development/work-package-criteria.md#n01--integrated-correctness-before-adoption)

### N02 — Representative Effectiveness And Research

Evaluate representative workloads before making size or speed claims. [Criteria](docs/development/work-package-criteria.md#n02--representative-effectiveness-and-research)

## B00, B01, B02 And B03 — Build And Observation Contracts

Qualify build behavior, observation modes and executable identity. [Criteria](docs/development/work-package-criteria.md#b00-b01-b02-and-b03--build-and-observation-contracts)

## D01, R01 And T01 — Dependencies, Analysis And Portable Tools

Maintain dependency, analysis and developer-tool contracts. [Criteria](docs/development/work-package-criteria.md#d01-r01-and-t01--dependencies-analysis-and-portable-tools)

## Batch Decisions And Resumption

Keep a change when a relevant consumer demonstrates the repair or improvement.
Record the outcome of a disproved hypothesis or the prerequisite for blocked work.
Resume it when source, behavior or external evidence changes. Keep N01/N02 and
remaining C01/C02 optimization research open under their own criteria. Use the
candidate's actual receipts and the release criteria for the publication decision.
