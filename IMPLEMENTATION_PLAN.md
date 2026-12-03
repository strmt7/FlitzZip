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

The latest packaged Windows CPU build is `1743c05`. The package passed 1,499 native cases, all 8 CTest suites and the 36-format public matrix, including the independent Deflate 7z archive. Its CLI restored the expected bytes from the portable, installed and repaired distributions and passed independent FLZIP v1 and v6 readback. The run checked 136 payload files, launched the installed and repaired Start Menu shortcuts, uninstalled the MSI and retained 13 desktop captures. The existing-file screenshot shows `Existing files: 1`, and the desktop transcript records matching restored bytes after cancellation and approval. Windows 2025 Release, Windows 2022 Debug and the hosted component contracts passed. The exact source catalog binds 1,232 tracked files, indexes 174,471 authored code and configuration lines across 695 files, and checks 202 Windows-target compilation units. [Candidate source](https://github.com/strmt7/FlitzZip/commit/1743c051099bc0a3afa488119589fca22c70a248) · [CPU package job](https://github.com/strmt7/FlitzZip/actions/runs/47089642144/job/144194842402) · [Package receipt](https://github.com/strmt7/FlitzZip/actions/runs/47089642144/artifacts/15710119824) · [Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/47089642162) · [Component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47089642179/job/144194842750)

Windows Debug native coverage executed 22,893 of 25,370 measured lines. All six measured product lines changed since `9996ba2` executed. The edited header is absent from the coverage artifact. The native model tests exercise the new field and the separate MSAA test checks the resulting summary. [Exact coverage artifact](https://github.com/strmt7/FlitzZip/actions/runs/47089642162/artifacts/15711219144) · [Coverage interpretation](docs/code-coverage.md#review-a-candidate-range)

The packaged desktop exercised all three encoding values. UI Automation and MSAA confirmed the chooser closed and became disabled after ZIP replaced a selected TAR at the same path. The source-matched Windows installer run passed all 13 MSI transactions across five packages, including repair, upgrades, rollback and downgrade refusal. [Desktop acceptance steps](docs/development/release-implementation-plan.md#automated-desktop-procedure) · [Current installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47090504172/artifacts/15711640118) · [Earlier installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47087071367/artifacts/15708687090)

`1743c05` reports ordinary existing files separately from paths that block restore. Six focused native cases passed. The previous formatter failed both new summary assertions, including the MSAA archive row test. A mixed ZIP showed `Existing files: 1` alongside `Blocked: 1` at 100% and 150% scaling in an isolated Win64 smoke under Wine. A separate ZIP64 fixture filled the 250,000 visible member rows. The next archive still reported one existing file and one blocked path with zero member rows shown. Both exercises preserved the source and destination bytes. The CLI policy checks kept their existing JSON counts and conflict exit status. [Restore preview](docs/using-flitzzip.md#extract-an-archive) · [Windows accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing)

| `1743c05` internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `cb7b258d62d5846c185b448675fbfefeca1e9fd2cab7682c80cfa580fe802743` |
| Per-machine MSI | `ecea7e317add7e001550a1d3fb871b868b0b7154422987e96611f945dec60f21` |
| Portable GUI | `38935a0ff7949f7ca1f85ab9761f85b72481fca148c3551abcd2d5015022a81b` |
| Portable CLI | `25ab95e458d49f6cbf1155f097442ec0d70bcf37ea55309db7a02be9fc1ba711` |
| Corresponding-source ZIP | `9cbbfc359ba7115960ef50e7b33c9a77d21aa5d37cea1e04d8db4ab0dc74e0ed` |

### Earlier CPU qualification

- `440cec4` added Deflate 7z from an independent libarchive fixture. `04bb4fc` reused verified solid 7z folders. Three one-folder LZMA2, Deflate and PPMd fixtures returned about 49% fewer bytes from archive reads. The three-folder Deflate control returned the same count. Four public staged restores matched the original bytes and all 30 native 7z tests passed. [7z and Windows coverage record](https://github.com/strmt7/FlitzZip/blob/9996ba254f71da1347beb1064d3df60332ba563d/IMPLEMENTATION_PLAN.md#current-assessment)
- `034e4b0` restored exact filenames and bytes from independent GNU, PAX, USTAR and TAR.GZ archives. Its Windows fixture exercised a path beyond 260 UTF-16 units. The earlier assessment records the package digests, independent readers, source catalog and 71 distinct research sources. [TAR qualification and digests](https://github.com/strmt7/FlitzZip/blob/9996ba254f71da1347beb1064d3df60332ba563d/IMPLEMENTATION_PLAN.md#tar-qualification-at-034e4b0)
- `dfaaf01` unified archive inspection for Preview and overwrite review. The previous qualification records the removed duplicate source opens, changed-line coverage, full encoding chooser checks and remaining desktop fallback paths. [Restore and encoding qualification](https://github.com/strmt7/FlitzZip/blob/9996ba254f71da1347beb1064d3df60332ba563d/IMPLEMENTATION_PLAN.md#current-assessment) · [Desktop implementation and verification](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)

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

A two-member ZIP rehearsal at `1743c05` found one occupied target. `inspect --summary --json` identified the conflict with exit code 1 and preserved the destination. `extract --validate-before-publish` also returned 1 and preserved it. Direct `extract` returned 1 after publishing the earlier new member. Both extraction modes restored the expected bytes after explicit overwrite approval. Keep the inspection, staged refusal and approved restore in the public CLI qualification. [Inspection and destination checks](docs/cli.md#check-readiness-and-inspect-archives) · [Staged extraction option](docs/cli.md#commands-and-options)

## Next Coherent Round

Obtain the portable ZIP or MSI from the maintainer's release-candidate build for the physical Narrator session. The internal CPU Actions artifact contains the qualification receipt, logs and screenshots. Use that evidence as the automated comparison for the renamed TAR, encoding choices, same-path ZIP replacement, disappeared checked input and overwrite decision. Keep the three-folder 7z control and solid archive read traces with the native cancellation results. [Release build and package](docs/release.md) · [Detailed acceptance procedure](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)

1. **Complete the Windows 11 desktop session.** Record the release-candidate source, package SHA-256 and executable SHA-256 before launching it. Use the Start Menu for the installed copy or `bin/FlitzZip.exe` from the extracted portable ZIP. Use Explorer and the keyboard to open Queue, uncheck the archive, choose Destination, recheck and preview. Move a second checked archive offline and put a folder at its path. Record how Narrator identifies both transitions, then restore the file or uncheck its row. Record Narrator’s actual announcements for new and existing members and both overwrite choices. Cancel, verify the existing bytes, retry and approve. Move the window between differently scaled physical displays, including one to the left of the primary display. Record the focus target, scale, result and any mismatch. [Interactive procedure](docs/development/release-implementation-plan.md#interactive-windows-11-procedure)

   With **Ask before overwriting** selected, the existing target should announce `Existing files: 1` for the archive and `File exists` for its member. After finishing the hash comparisons in the interactive procedure, create a directory where the ZIP would write the same file in a fresh destination:

   ```powershell
   $blockedDestination = Join-Path $root 'blocked-restore'
   $blockedTarget = Join-Path $blockedDestination $member
   New-Item -ItemType Directory -Path $blockedTarget -Force -ErrorAction Stop | Out-Null
   ```

   Choose `$blockedDestination`, reopen Preview and record the archive’s `Blocked: 1` and the member’s `Type conflict` announcements at each scale. Exit Preview and confirm `Test-Path -LiteralPath $blockedTarget -PathType Container` returns `True`. [Per-monitor scaling](https://learn.microsoft.com/en-us/windows/win32/hidpi/high-dpi-desktop-application-development-on-windows) · [Narrator guide](https://support.microsoft.com/en-us/accessibility/windows/narrator/complete-guide-to-narrator)

2. **Triage remaining evidence by changed behavior.** Reproduce the original comparison range with `python -B -m tools.coverage_delta` and its `--details` option. Map each affected outcome to a direct test, independent consumer or the outstanding desktop session. Preserve the uncovered path and line when a check remains open. If code changes, rerun the original journey and compare the replacement package and source identities. [Coverage procedure](docs/code-coverage.md#review-a-candidate-range)
3. **Repeat the package checks for changed distribution inputs.** Preserve the expected SHA-256 values outside the build tree. On disposable Windows hosts repeat portable and installed restoration, repair, shortcut launch, upgrade rollback and uninstall. Compare the restored files and the user preferences. The current receipts qualify the source in the assessment table. [Distribution procedure](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)
4. **Return separately owned work to its maintainers.** The AMD owner supplies device correctness, failure recovery and coverage on real hardware. The assigned policy owner confirms final-SHA checks and specialist admission. Specialist documentation owners have 19 source-only references to qualify in the installed manuals. The release maintainer reviews the candidate record before deciding whether to publish. [Release criteria](docs/release.md#acceptance-criteria)

## Q01 And U01 — Candidate Review And User Experience

Review changed archive, desktop, runtime and installation workflows. [Criteria](docs/development/work-package-criteria.md#q01-and-u01--candidate-review-and-user-experience)

## C01 — Complete-Size Effort Contracts

Independent readers recovered all 360 earlier compatibility outputs across five fixtures, eight writers and efforts 1–9. A repeated 401,408-byte input grew by seven bytes for ZIP and Gzip at effort 4.

Python independently restored another 54 ZIP and Gzip outputs in an earlier trial across three deterministic inputs and all nine efforts. A 431,112-byte JSON Lines file occupied 26,447 bytes in ZIP at effort 7 and 26,466 at effort 9. Gzip grew from 26,333 to 26,352. Framing stayed at 132 bytes for ZIP and 18 for Gzip across the nine efforts. The 19-byte difference was in the DEFLATE payload. Obtaining the lower candidate by re-encoding would process all 431,112 input bytes a second time for each format. Further optimization should demonstrate reusable work or a worthwhile size and time tradeoff on representative backups. [Pinned miniz encoder](https://github.com/richgel999/miniz/blob/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_tdef.c) · [Effort criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts) · [Compression settings](docs/using-flitzzip.md#choose-compression-settings)

A follow-up independently restored 176 ZIP and Gzip outputs. Across the nine main fixtures, a 64 KiB prefix chose the larger complete archive in 8 of 18 format comparisons. Three 64 KiB samples reduced that to 2 of 18. Two 496,648-byte inputs began with the same 64 KiB but needed opposite choices. Their ZIP outputs favored effort 7 by 19 bytes for the JSON Lines tail and effort 9 by 103 bytes for the C++ tail. Gzip produced the same differences. Four of 11 inputs also had different decoded DEFLATE block boundaries at efforts 7 and 9. The next prototype needs a common-boundary test and complete-frame accounting before it can reuse lower-effort work. [DEFLATE blocks and dictionaries](https://www.rfc-editor.org/rfc/rfc1951.html) · [Prototype acceptance](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts)

A Win64 miniz prototype also split both effort streams at synchronized boundaries. An independent decoder restored all 99 streams, and each unforced control matched the CLI's payload size. At 64 KiB boundaries, choosing between two efforts across the same boundaries saved at most two bytes over the better single effort. The boundary change itself produced larger gains on some inputs and added up to 151 bytes on others. The two-effort prototype processed the full input twice. [Pinned encoder](https://github.com/richgel999/miniz/blob/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_tdef.c) · [Deflate tuning](https://zlib.net/manual.html#Advanced)

### DEFLATE prototype

1. Reproduce the equal-prefix pair and the four unequal block layouts. Capture the decoded span and actual bit length of every emitted block before changing the parser.
2. Measure single-effort boundary policies before comparing lower- and higher-effort candidates from a common boundary with the same preceding dictionary. Account for header bits, Huffman tables, stored-block alignment, payload and final wrapper bytes. Keep any reused token state within the existing memory budget. [DEFLATE block format](https://www.rfc-editor.org/rfc/rfc1951.html#section-3.2)
3. Check independent ZIP and Gzip readback, complete sizes for efforts 1–9 and cancellation before replacing an archive. Compare mixed, already compressed and repeated data. Record the additional input work alongside complete size and time on a representative corpus before adopting a new policy. [Effort criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts)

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
