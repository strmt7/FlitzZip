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

The latest complete CPU distribution rehearsal tested
[`5c34f7a`](https://github.com/strmt7/FlitzZip/commit/5c34f7a20e7ec34208f71067cd6b1454c08cf9dd).
The [detailed plan](docs/development/release-implementation-plan.md) records
the implementation, test commands, criteria and owners. The root status
records the results from that product source. The earlier portable desktop run
reached approval and then stopped because its profile required HIP. The test
now allows CPU fallback through the persisted user setting. The final replay
also checks the selected element returned by UI Automation and the exact arrow
in the archive-to-destination label. [Initial desktop run](https://github.com/strmt7/FlitzZip/actions/runs/46777091722/job/143105315955) ·
[MSVC source character set](https://learn.microsoft.com/en-us/cpp/build/reference/source-charset-set-source-character-set)

C02 now counts LZMA-Alone verification output directly in the SDK dictionary.
The fixed Win64 comparison removed 131,073 bytes of copying from verification.
Extraction kept the same buffer and restored identical bytes. Sixteen focused
tests passed. The public CLI verified 14 independent streams and restored three
selected fixtures, including an archive that crossed compressed input windows.
Debug coverage exercised all 31 mapped executable lines in the adapter change.
[Stream contracts](docs/compatibility-stream-contracts.md#extraction-boundary-inventory)

A package rehearsal passed its format matrix, then Windows reported a nonempty
temporary CPIO directory during cleanup. The retry handles that Windows I/O
result during cleanup, preserves the consumer result and rechecks the owned
directory before removal. The package result below comes from the full replay.
[Original cleanup failure](https://github.com/strmt7/FlitzZip/actions/runs/46834433985/job/143299267967)

| Area | Verified result |
| --- | --- |
| Archive operations | All 13 writers created, verified and restored exact file bytes through the Win64 CLI. The 12 compatibility writers passed 42 independent readbacks. Nine directory writers excluded their own output on repeat backup. Compact inspect emitted 341 bytes of JSON for a 2,048-member ZIP. [Archive evidence](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands) |
| Windows correctness | Hosted CPU validation passed 1,476 native cases, eight CTest suites and the 36-format packaged matrix. Windows 2025 Release passed 9 CTest suites. [CPU package job](https://github.com/strmt7/FlitzZip/actions/runs/46836611776/job/143306510446) · [Release job](https://github.com/strmt7/FlitzZip/actions/runs/46834401915/job/143299150526) |
| Desktop | Native Windows UI Automation selected and enumerated the same preview member, checked New and File exists and the complete Unicode source-to-destination label, cancelled overwrite, approved a retry and restored exact bytes from the packaged GUI at a 1,008 × 689 client size. Four captures show the queue, both preview states and the named confirmation. [Desktop evidence](https://github.com/strmt7/FlitzZip/actions/runs/46836611776/artifacts/15582443905) |
| Distribution | All 136 declared files matched. Portable, installed and repaired CLIs restored the repeated FLZIP backup and an independently produced ZIP. FLZIP wire versions 1 and 6 passed independent byte checks. Uninstall preserved an unrelated file. A separate disposable MSI fixture passed 13 transactions including rollback, upgrades and downgrade refusal. [Distribution receipt](https://github.com/strmt7/FlitzZip/actions/runs/46836611776/artifacts/15582443905) · [Installer logs](https://github.com/strmt7/FlitzZip/actions/runs/46777091856/artifacts/15554513264) |
| Debug coverage | The CPU collector on [`9beedc8`](https://github.com/strmt7/FlitzZip/commit/9beedc8e98bfb34f7dc92ba633d78466de2594d0) recorded 22,297 of 24,766 executable lines in 194 files. Across `11396b5..9beedc8`, 3,534 of 4,145 mapped changed lines ran. The report lists 98 unmeasured sources. It omits 26 changed source files, and 5 other changed files had no mapped changed line. GUI-host and device collection remain open. The separate repository policy step failed after coverage upload. [Policy result](https://github.com/strmt7/FlitzZip/actions/runs/46834401915) · [Source-bound coverage](https://github.com/strmt7/FlitzZip/actions/runs/46834401915/artifacts/15583885086) |

| Internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `5080ef226473cf661f6083422fe9e2d7c331c799a8e039acdc67e2b8cfab5f9c` |
| Per-machine MSI | `170bb5c61e4a5961b8b43ae27d29fdc9ae04190dff31cd3b4cc2e27473e25cea` |
| Portable GUI | `3f9241fb62a43d9db4b34bf2a878a6a44a1ab7a415195aaeaf6a08751b6d97f8` |
| Portable CLI | `9c8a4d046c2372f07260f689a30ee660d66153e536c97b331cbc813992270d63` |

To review a new candidate, find its package run by full commit ID and check the
receipt's `sourceCommit` and executable digests. For coverage, intersect the
new-side `src/` lines from `git diff --unified=0` over the complete range with
`native.xml`. Use `summary.json` for the unmeasured-file list and binary
identities. Keep unmapped lines outside the executable denominator.

```powershell
gh run list --workflow cpu-package-validation.yml --branch main --commit $source
```

Preserve the [streaming boundary inventory](docs/compatibility-stream-contracts.md#extraction-boundary-inventory)
for archive edits. Earlier records retain the historical freeze and PowerShell 5
analyzer crash. Compression and speed comparisons require a representative workload.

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

| Phase | Evidence to carry forward |
| --- | --- |
| Correct a defect on `main` | Original failing case, a sensitive regression control and the passing public consumer. |
| Qualify the complete change | Exact source range, native registry, public format compatibility, affected desktop and coverage results. |
| Test the distribution | Source and package digests, independent byte comparisons, disposable installer logs and evidence of preserved user files. |
| Hand off the candidate | Verified GitHub identity, current hosted results, hardware and security owner decisions, then maintainer authorization. |

Select the affected commands with the [verification planner](docs/targeted-verification.md).
Keep the original comparison range when repairing a failure. Record measurement
and security commands under their existing owners. A change to installed
documentation also changes the payload. Earlier binary evidence applies to
its recorded inputs. The [coverage policy](docs/code-coverage.md#release-acceptance)
defines how to treat missing scopes.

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
   [Desktop procedure](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)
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
