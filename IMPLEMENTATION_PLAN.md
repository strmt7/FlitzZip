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

The internal Windows CPU packages and native coverage were built from `f1ead29` on 2 December 2026. The status ledger is the only file committed after that candidate. The maintainer owns release approval. [Candidate source](https://github.com/strmt7/FlitzZip/commit/f1ead299ea32480593444b99896870abceac37a9) · [Implementation steps](docs/development/release-implementation-plan.md)

| Area | Observed result |
| --- | --- |
| Windows correctness | The package job passed 1,491 native cases, all 8 CTest suites and a 36-format public CLI matrix. Windows 2025 Release passed all 9 CTest suites. The Debug build, test and coverage steps passed. Its `Affected repository policy scan` step failed. [Package job](https://github.com/strmt7/FlitzZip/actions/runs/46917653799/job/143590019870) · [Release job](https://github.com/strmt7/FlitzZip/actions/runs/46917653758/job/143590022366) · [Debug job](https://github.com/strmt7/FlitzZip/actions/runs/46917653758/job/143590021623) |
| Restore decisions | An empty Extract page exposes Destination and the availability of Preview, Start and Stop. A checked archive still awaiting metadata holds the entire batch. Unchecking it permits the ready subset. The packaged app exercised Destination while the archive was unchecked, both overwrite choices through Windows UI Automation, cancellation and approved recovery. Native tests verified stale actions, original order and destination bytes. The archive Queue uses known filename extensions. The CLI identifies formats from content. [Desktop procedure](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop) · [Package receipt and 12 captures](https://github.com/strmt7/FlitzZip/actions/runs/46917653799/artifacts/15625237798) |
| Preferences and History | Unchanged Apply preserves the exact current JSON and its existing recovery copy. Two competing edits retain the winner and the preceding revision. Tests cover Unicode member names, future schema refusal and stale revisions. History and file logs use the Windows rules for the event date. The native tests exercised the 2006 and 2007 US transition rules, a calendar-year boundary, a spring gap and an autumn fold. [Settings transactions](docs/development/persistence-and-upgrades.md) · [Windows dynamic time zones](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex) |
| Distribution | All 136 declared files matched. Portable, installed and repaired CLIs restored a repeated FLZIP backup and an independent ZIP. Wire versions 1 and 6 passed independent byte checks. Start Menu launch succeeded before and after repair. Uninstall preserved user files. A separate disposable host exercised 13 MSI transactions across 5 fixture products, including failed-upgrade rollback. [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/46917653799/artifacts/15625237798) · [Installer logs](https://github.com/strmt7/FlitzZip/actions/runs/46917788886/artifacts/15626445822) |
| Independent CPU paths | A GUI-disabled Win64 build linked both CLI and tests. Its CLI identified an independently written extensionless ZIP, verified 4,874 decoded bytes, preserved the existing destination on refusal and restored exact bytes plus an empty file after approval. Twenty-two focused native cases passed in that build under Wine. All four portable scheduler cases passed with GCC 14.2 Release and Clang 23.1.6 Debug. Earlier archive work exercised all 13 writers, 42 independent readbacks across 12 compatibility writers and repeat backups with nine directory writers. [Public archive checks](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands) |
| Source and architecture | The corresponding-source ZIP matched all 1,232 tracked files byte for byte. The tree contained 378,395 physical text lines. The CPU product index classified 49,046 lines across 240 files and located 2,077 named definitions. The Windows-target compiler accepted 90 product and 112 test translation units. The literal first-party include graph had 770 edges and no cycles. The structural parser reported 204 recovery records in 62 files. The line index distinguishes compiler evidence, executed lines, unmeasured code and separately owned files. [Review method](docs/development/release-implementation-plan.md#source-review-and-architecture) |
| Debug coverage | The CPU suite executed 22,708 of 25,183 measured executable lines across 200 files. The collector lists 96 unmeasured sources. In `11396b5..f1ead29`, 4,031 of 4,682 mapped changed lines ran. 25 changed production files were absent from the coverage report and 7 had no mapped changed line. The source review maps those 32 paths to actual consumer checks, removed lines or separate ownership. The downloaded native artifact includes executable-line hits and scope omissions. [Native coverage](https://github.com/strmt7/FlitzZip/actions/runs/46917653758/artifacts/15628902330) · [Reproduce the comparison](docs/code-coverage.md#review-a-candidate-range) |
| Research and maintenance | Sixty primary-source requests produced 54 accepted responses across 53 distinct URLs. Windows accessibility, storage and calendar contracts informed regressions. Recent releases of restic, 7-Zip and libarchive supplied interoperability comparison points. Measuring with `o200k_base`, the GUI smoke driver fell from 51,390 to 47,909 tokens. The independently readable restore module is 3,386 tokens. These counts describe the source files. [Research and context procedure](docs/development/release-implementation-plan.md#5-keep-research-refactoring-and-handoff-inexpensive) |
| Installed documentation | A CMake installation contained 91 Markdown files. Of the original 409 relative links and images, 62 pointed outside the installed payload. The nine general manuals now have working GitHub destinations for all 43 affected references. The other 19 belong to specialist manuals. The remaining 347 relative destinations resolve in the installation, including 73 checked heading links from general manuals. All 12 named native commands in the desktop procedure match registered tests. [Installed user guide](docs/using-flitzzip.md) · [Manual link repair](https://github.com/strmt7/FlitzZip/commit/f381ec6776cc465d4453c14f69804b6d49e1d46f) |

| Internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `bde58dfc4b503c8cc1725533163715586c5a39680930484f6d94d7a47ca0d7f8` |
| Per-machine MSI | `29ed4cfd6d502f0140c2369219c1b353db19d864f2e23752a5ef294550e25cfc` |
| Portable GUI | `55b61268157aa0672293fa72ffdfc8bf0eee26bb616a9fdc2ed7d005f8e71b40` |
| Portable CLI | `7b64159a8526d9aee62a1f05ee11823743f8e2884fa9f38dc3bcf83a73ce3fec` |
| Corresponding-source ZIP | `b29e9e9a658887d4393d6c28dd62e2e3c6e53b64b2d88989ae51b09e52b31ad1` |

Two earlier results explain the retry and repair history. On `1de08c9`, one Windows 2022 package attempt timed out sending a History mouse click. Its retry passed all 1,487 cases on the same source. The cause of the timeout remains unconfirmed. On `12ca02d`, both Windows CI hosts exposed a writer-race fixture whose second draft matched the defaults. `c2b62ea` gives the writers distinct edits and separately asserts that an unchanged Apply leaves a missing backup absent. The candidate passed both regression cases. [First History attempt](https://github.com/strmt7/FlitzZip/actions/runs/46903752332/job/143540120129) · [Same-source retry](https://github.com/strmt7/FlitzZip/actions/runs/46903752332/job/143550053585) · [Writer-race failure](https://github.com/strmt7/FlitzZip/actions/runs/46911638105/job/143568432060) · [Fixture repair](https://github.com/strmt7/FlitzZip/commit/c2b62ea15fca23e8830f79b324003ae429830a0e)

## Release Blockers

1. **Windows 11 desktop acceptance.** The package exercises real Windows shell and accessibility interfaces. A person using Narrator and two physical displays at different scales must still complete the interactive procedure and record what the user actually hears and sees.
2. **Hardware and specialist acceptance.** The maintainer owns real AMD/HIP correctness, failure recovery and device coverage. The assigned policy owner resolves the candidate’s failed repository policy check and confirms the final specialist audit. Each owner records their result against the final source and binaries.
3. **Release decision.** The release maintainer reviews outstanding changed behaviors and the applicable coverage, package and platform evidence. A subsequent change to product or distribution inputs requires corresponding fresh evidence. [Release criteria](docs/release.md#acceptance-criteria) · [Coverage acceptance](docs/code-coverage.md#release-acceptance)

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

1. **Complete the Windows 11 desktop session.** Start from the package and executable identities above. Use Explorer and the keyboard to open Queue, uncheck the archive, choose Destination, recheck and preview. Record Narrator’s actual announcements for new and existing members and both overwrite choices. Cancel, verify the existing bytes, retry and approve. Move the window between differently scaled physical displays, including one to the left of the primary display. Record the focus target, scale, result and any mismatch. [Interactive procedure](docs/development/release-implementation-plan.md#interactive-windows-11-procedure)
2. **Triage remaining evidence by changed behavior.** Reproduce the original comparison range with `python -B -m tools.coverage_delta` and its `--details` option. Map each affected outcome to a direct test, independent consumer or the outstanding desktop session. Preserve the uncovered path and line when a check remains open. If code changes, rerun the original journey and compare the replacement package and source identities. [Coverage procedure](docs/code-coverage.md#review-a-candidate-range)
3. **Repeat the package checks for changed distribution inputs.** Preserve the expected SHA-256 values outside the build tree. On disposable Windows hosts repeat portable and installed restoration, repair, shortcut launch, upgrade rollback and uninstall. Compare the restored files and the user preferences. The current receipts qualify the source in the assessment table. [Distribution procedure](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)
4. **Return separately owned work to its maintainers.** The AMD owner supplies device correctness, failure recovery and coverage on real hardware. The assigned policy owner confirms final-SHA checks and specialist admission. Specialist documentation owners have 19 source-only references to qualify in the installed manuals. The release maintainer reviews the candidate record before deciding whether to publish. [Release criteria](docs/release.md#acceptance-criteria)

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
