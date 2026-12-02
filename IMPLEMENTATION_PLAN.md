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

The internal Windows CPU packages and native coverage were built from `756d8c4` on 2 December 2026. The status ledger is the only file committed after that candidate. The maintainer owns release approval. [Candidate source](https://github.com/strmt7/FlitzZip/commit/756d8c4e59e71d6cab0ee84be33fc48ee1773ced) · [Implementation steps](docs/development/release-implementation-plan.md)

| Area | Observed result |
| --- | --- |
| Windows correctness | The package job passed 1,494 native cases, all 8 CTest suites and a 36-format public CLI matrix. Windows 2025 Release and Windows 2022 Debug each passed 16 selected native cases. Windows 2022 Debug passed its build, test and coverage steps. [Package job](https://github.com/strmt7/FlitzZip/actions/runs/46934044494/job/143650631202) · [Release job](https://github.com/strmt7/FlitzZip/actions/runs/46934044490/job/143650630456) · [Debug job](https://github.com/strmt7/FlitzZip/actions/runs/46934044490/job/143650630761) |
| Restore decisions | A checked archive holds the entire batch while classification is pending or when it is missing, inaccessible or replaced by a folder. A path first queued as a folder remains an ordinary folder. The field, tooltip, MSAA description and UI Automation help identify the first observed failure. An independent check exercised 5,145 three-row selections across seven input states and all prefixes of the checkbox vector. Availability and file-list calls agreed on each decision and its first blocked row. Successful selections returned every file in queue order. A native window test restored two ZIPs after the missing file returned. The packaged app checked the missing and replacement-folder explanations, unchecked that row, previewed the remaining archive and restored its exact bytes after approval. Empty-queue destination selection, both overwrite choices, cancellation and retry also passed. [Desktop procedure](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop) · [Package receipt and 13 captures](https://github.com/strmt7/FlitzZip/actions/runs/46934044494/artifacts/15635027621) |
| Preferences and History | Unchanged Apply preserves the exact current JSON and its existing recovery copy. Two competing edits retain the winner and the preceding revision. Tests cover Unicode member names, future schema refusal and stale revisions. History and file logs use the Windows rules for the event date. The native tests exercised the 2006 and 2007 US transition rules, a calendar-year boundary, a spring gap and an autumn fold. [Settings transactions](docs/development/persistence-and-upgrades.md) · [Windows dynamic time zones](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex) |
| Distribution | All 136 declared files matched. Portable, installed and repaired CLIs restored a repeated FLZIP backup and an independent ZIP. Wire versions 1 and 6 passed independent byte checks. Start Menu launch succeeded before and after repair. Uninstall preserved user files. A separate disposable host exercised 13 MSI transactions across 5 fixture products, including failed-upgrade rollback. [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/46934044494/artifacts/15635027621) · [Installer logs](https://github.com/strmt7/FlitzZip/actions/runs/46934062947/artifacts/15636156676) |
| Independent CPU paths | The GUI-disabled Win64 CLI and 24 focused native cases passed under Wine. It identified an extensionless ZIP, verified 4,874 decoded bytes and preserved an occupied target on refusal. A second independent ZIP contained a directory, a Unicode name and an empty file. Its full and summary previews agreed on the occupied file. Approved extraction restored all three files and preserved an unrelated file. The four portable scheduler cases passed with GCC Release and Clang Debug and Release. Earlier archive rounds exercised all 13 writers, 42 independent readbacks across 12 compatibility writers and repeat backups with nine directory writers. [Public archive checks](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands) |
| Archive interchange | FlitzZip and bsdtar 3.7.4 restored the same five files and five directories in both directions for ZIP, PAX TAR.GZ and newc CPIO. FlitzZip also verified and restored a bsdtar 7z. The inputs included Japanese and accented filenames, two distinct `Ledger.csv` files and an empty file. On a Western Windows code page, three unmarked UTF-8 USTAR names decoded differently while all five payloads matched. A PAX conversion of that existing archive on a UTF-8 host recovered every original name without accessing the source tree. Use `bsdtar --format=pax -czf recovered.tar.gz '@input.tar.gz'` and restore the new archive. [POSIX pax format](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html) · [TAR reader contract](docs/archive-format-support.md#tar-security-contract) |
| Large restore inventory | The public CLI matched an independent expected size and destination state for 4,128 ZIP rows, including 64 existing files. Its UTF-8 full report measured 420,062 bytes. The summary returned the same conflict count in 353 bytes. Enabling overwrite counted 64 replacements. All three previews preserved the archive and destination bytes. [CLI reporting contract](docs/cli.md#check-readiness-and-inspect-archives) |
| Source and architecture | The corresponding-source ZIP matched all 1,232 materialized Git paths byte for byte. Of these, 208 text files used checkout line-ending conversions. Their text matched the stored Git blobs. Of 378,632 physical text lines, the CPU product index classified 49,100 lines in 240 files and located 2,078 named definitions. The Windows-target compiler accepted 90 product and 112 test units. The literal first-party include graph had 770 edges and no cycles. Of 205 structural parser recovery records, 133 came from empty default arguments and 72 from Windows calling conventions. Clang supplied the original typed declarations for all 72. [Review method](docs/development/release-implementation-plan.md#source-review-and-architecture) |
| Repository-wide line review | The line index covers 173,791 physical lines in 695 authored source and configuration files, including 59,304 lines of tests and fixtures and 52,691 lines of developer tools. Every row identifies its Git file and line. Named declarations and native execution counts are joined where available. The catalog also identifies 184 upstream or vendor paths and 259 separately owned paths. The PowerShell parser accepted 91 files, and the CMake parser accepted every indexed CMake file. [Source review procedure](docs/development/release-implementation-plan.md#source-review-and-architecture) |
| Debug coverage | The CPU suite executed 22,742 of 25,213 measured executable lines across 200 files. The collector lists 96 unmeasured sources. In `11396b5..756d8c4`, 4,062 of 4,713 mapped changed lines ran. 25 changed production files were absent from the coverage report and 6 had no mapped changed line. The source review maps those 31 paths to actual consumer checks, removed lines or separate ownership. Across the two restore fixes, 46 of 51 measured changed lines ran. All 11 mapped changed lines of the file-to-folder repair ran. Four uncovered lines handle an empty selection at job start. The fifth supplies the hover text. The visible-pointer session checked the latter separately. The full range and the focused range retain their separate omissions. [Native coverage](https://github.com/strmt7/FlitzZip/actions/runs/46934044490/artifacts/15635142944) · [Reproduce the comparison](docs/code-coverage.md#review-a-candidate-range) |
| Research and maintenance | Across 74 primary-source requests, 66 passed the content checks, representing 64 distinct URLs. New rounds examined file availability, partial backup reporting, Windows accessibility feedback and the pinned DEFLATE encoder. Microsoft’s pointer-tracking contract informed the visible-window tooltip check. Recent upstream releases of restic, 7-Zip and libarchive supplied comparison points. With the same `o200k_base` tokenizer, the original GUI smoke driver measured 51,390 tokens. The current driver measures 47,909 and the independently readable restore module 4,151. [Research and context procedure](docs/development/release-implementation-plan.md#5-keep-research-refactoring-and-handoff-inexpensive) |
| Installed documentation | A CMake installation contained 91 Markdown files. Of the original 409 relative links and images, 62 pointed outside the installed payload. The nine general manuals now have working GitHub destinations for all 43 affected references. The other 19 belong to specialist manuals. The remaining 347 relative destinations resolve in the installation, including 73 checked heading links from general manuals. All 15 named native commands in the desktop procedure match registered tests. [Installed user guide](docs/using-flitzzip.md) · [Manual link repair](https://github.com/strmt7/FlitzZip/commit/f381ec6776cc465d4453c14f69804b6d49e1d46f) |

| Internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `353eb5b5612733824915741078c863e8ca213ba86212edc28fcc540bc9c57393` |
| Per-machine MSI | `84655cac9110ab7fb05f9b01ff9fac0d7b0a64245ec1030746211aedecd48b6f` |
| Portable GUI | `a6eda60962b68858420bb82c87709b82c4c3a054c6f699c6b5e2229a6cb8ba6a` |
| Portable CLI | `fd0edabf0b9925f68d676b22539baf77eec2ad85edb5305f2bba5d128beeb6d8` |
| Corresponding-source ZIP | `42d0d66a7845bb8839db239e7ff90ebaec422044b2259547571a3ff0e1b2f63b` |

The first repair in `1160047` covered missing and unreadable checked archives. `b193bed` also covered a checked file replaced by a folder. On both Windows Server versions, the hidden-window test then failed at a fixed-pixel assertion while using synthetic hover messages. The candidate exercises hover with a visible window and a positioned pointer. A Win64 session under Wine displayed the folder explanation and the full recovery instruction. The hosted package captured the blocked Extract page and checked both disabled actions’ help through Windows UI Automation. The current native case passes on both Windows Server versions. [Original Windows 2022 failure](https://github.com/strmt7/FlitzZip/actions/runs/46932984193/job/143646793869) · [Original Windows 2025 failure](https://github.com/strmt7/FlitzZip/actions/runs/46932984193/job/143646794524) · [Win32 tracking flags](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-trackmouseevent)

Earlier Windows runs also exposed two independent test issues. On `1de08c9`, one Windows 2022 package attempt timed out sending a History mouse click. Its retry passed all 1,487 cases on the same source. The cause of the timeout remains unconfirmed. On `12ca02d`, both Windows CI hosts exposed a writer-race fixture whose second draft matched the defaults. `c2b62ea` gives the writers distinct edits and separately asserts that an unchanged Apply leaves a missing backup absent. The candidate passed both regression cases. [First History attempt](https://github.com/strmt7/FlitzZip/actions/runs/46903752332/job/143540120129) · [Same-source retry](https://github.com/strmt7/FlitzZip/actions/runs/46903752332/job/143550053585) · [Writer-race failure](https://github.com/strmt7/FlitzZip/actions/runs/46911638105/job/143568432060) · [Fixture repair](https://github.com/strmt7/FlitzZip/commit/c2b62ea15fca23e8830f79b324003ae429830a0e)

## Release Blockers

1. **Windows 11 desktop acceptance.** The package exercises real Windows shell and accessibility interfaces. A person using Narrator and two physical displays at different scales must still complete the interactive procedure and record what the user actually hears and sees.
2. **Hardware and specialist acceptance.** The maintainer owns real AMD/HIP correctness, failure recovery and device coverage. The assigned policy owner confirms the final repository checks and specialist audit. Each owner records their result against the final source and binaries.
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

1. **Complete the Windows 11 desktop session.** Start from the package and executable identities above. Use Explorer and the keyboard to open Queue, uncheck the archive, choose Destination, recheck and preview. Move a second checked archive offline and put a folder at its path. Record how Narrator identifies both transitions, then restore the file or uncheck its row. Record Narrator’s actual announcements for new and existing members and both overwrite choices. Cancel, verify the existing bytes, retry and approve. Move the window between differently scaled physical displays, including one to the left of the primary display. Record the focus target, scale, result and any mismatch. [Interactive procedure](docs/development/release-implementation-plan.md#interactive-windows-11-procedure)
2. **Triage remaining evidence by changed behavior.** Reproduce the original comparison range with `python -B -m tools.coverage_delta` and its `--details` option. Map each affected outcome to a direct test, independent consumer or the outstanding desktop session. Preserve the uncovered path and line when a check remains open. If code changes, rerun the original journey and compare the replacement package and source identities. [Coverage procedure](docs/code-coverage.md#review-a-candidate-range)
3. **Repeat the package checks for changed distribution inputs.** Preserve the expected SHA-256 values outside the build tree. On disposable Windows hosts repeat portable and installed restoration, repair, shortcut launch, upgrade rollback and uninstall. Compare the restored files and the user preferences. The current receipts qualify the source in the assessment table. [Distribution procedure](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)
4. **Return separately owned work to its maintainers.** The AMD owner supplies device correctness, failure recovery and coverage on real hardware. The assigned policy owner confirms final-SHA checks and specialist admission. Specialist documentation owners have 19 source-only references to qualify in the installed manuals. The release maintainer reviews the candidate record before deciding whether to publish. [Release criteria](docs/release.md#acceptance-criteria)

## Q01 And U01 — Candidate Review And User Experience

Review changed archive, desktop, runtime and installation workflows. [Criteria](docs/development/work-package-criteria.md#q01-and-u01--candidate-review-and-user-experience)

## C01 — Complete-Size Effort Contracts

Independent readers recovered all 360 earlier compatibility outputs across five fixtures, eight writers and efforts 1–9. A repeated 401,408-byte input grew by seven bytes for ZIP and Gzip at effort 4.

On the current candidate, Python independently restored another 54 ZIP and Gzip outputs across three deterministic inputs and all nine efforts. A 431,112-byte JSON Lines file occupied 26,447 bytes in ZIP at effort 7 and 26,466 at effort 9. Gzip grew from 26,333 to 26,352. Framing stayed at 132 bytes for ZIP and 18 for Gzip across the nine efforts. The 19-byte difference was in the DEFLATE payload. Obtaining the lower candidate by re-encoding would process all 431,112 input bytes a second time for each format. Further optimization should demonstrate reusable work or a worthwhile size and time tradeoff on representative backups. [Pinned miniz encoder](https://github.com/richgel999/miniz/blob/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_tdef.c) · [Effort criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts) · [Compression settings](docs/using-flitzzip.md#choose-compression-settings)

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
