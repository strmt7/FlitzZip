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

The latest packaged Windows CPU build is `d5a126e`. It passed 1,500 native cases, all 8 CTest suites and all 36 format routes. The packaged CLI listed, verified and restored the Unicode Path ZIP fixture and the independent Deflate 7z archive. Its CLI restored the expected bytes from the portable, installed and repaired distributions and passed independent FLZIP v1 and v6 readback. The run checked 136 payload files, launched both Start Menu shortcuts, uninstalled the MSI and retained 13 desktop captures. Windows Release, Debug native tests and the component-contract rerun passed. The source catalog binds 1,232 tracked files, indexes 174,564 authored code and configuration lines across 695 files, and checks 202 Windows-target compilation units. [Candidate source](https://github.com/strmt7/FlitzZip/commit/d5a126ece054f045afdf7cf87f9b2a2086406304) · [CPU package job](https://github.com/strmt7/FlitzZip/actions/runs/47097940136/job/144223790591) · [Package receipt](https://github.com/strmt7/FlitzZip/actions/runs/47097940136/artifacts/15715726402) · [Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/47097940073) · [Component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47097940115/attempts/2)

Windows Debug native coverage executed 22,917 of 25,396 measured lines and 29 of 30 measured changed lines. The incomplete extra-field fallback at `src/zip/zip_adapter.cpp:53` was unexercised. Windows CI retained the report before the later affected repository policy step failed. The assigned policy owner has that gate. [Exact coverage report](https://github.com/strmt7/FlitzZip/actions/runs/47097940073/artifacts/15716650657) · [Coverage interpretation](docs/code-coverage.md#review-a-candidate-range)

`d5a126e` recovers UTF-8 filenames from supported ZIP and ZIPX Unicode Path metadata. The previous Win64 build listed and restored the fallback filename in the same fixture. All 19 focused native cases passed with the change, covering the checksum fallback, legacy CP437, and explicitly flagged UTF-8. A ZIP from Apache Commons Compress 1.28.0 verified and restored 59 bytes under two exact names, including a nested emoji filename. Both direct and staged extraction passed. A Win64 inspection trace for 25,000 members recorded the same 25,016 archive reads and 104,491,139 bytes read before and after the change. [ZIP filename rules](docs/archive-format-support.md#zip-member-names) · [Commons Compress ZIP guide](https://commons.apache.org/proper/commons-compress/zip.html)

The desktop preview matched an existing destination using the recovered Japanese name. Wine mapped the application font to Liberation Sans and drew placeholders for Japanese characters and the emoji. A separate Wine probe found the Japanese glyphs by selecting Noto Sans CJK JP. Windows 11 rendering remains part of the interactive session. [Windows font linking](https://learn.microsoft.com/en-us/globalization/fonts-layout/fonts#font-linking-and-gdi)

The packaged desktop exercised all three encoding values. UI Automation and MSAA confirmed the chooser closed and became disabled after ZIP replaced a selected TAR at the same path. The source-matched Windows installer run passed all 13 MSI transactions across five packages, including repair, upgrades, rollback and downgrade refusal. [Desktop acceptance steps](docs/development/release-implementation-plan.md#automated-desktop-procedure) · [Installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47098310992/artifacts/15715750391)

`06f6284` assigns installer-only replays a separate concurrency group. The first replay on `d5a126e` cancelled the overlapping component run, which passed on retry. With the new group, the manual installer job started while the component tests were still running. Both workflows passed, and the installer-only receipt recorded all 13 transactions. [Workflow change](https://github.com/strmt7/FlitzZip/commit/06f6284e29afd064b03f1be4b31b3d02aa9f0f93) · [Component checks](https://github.com/strmt7/FlitzZip/actions/runs/47100120105) · [Overlapping installer replay](https://github.com/strmt7/FlitzZip/actions/runs/47100266617/artifacts/15715940579)

`1743c05` reports ordinary existing files separately from paths that block restore. Six focused native cases passed. The previous formatter failed both new summary assertions, including the MSAA archive row test. A mixed ZIP showed `Existing files: 1` alongside `Blocked: 1` at 100% and 150% scaling in an isolated Win64 smoke under Wine. A separate ZIP64 fixture filled the 250,000 visible member rows. The next archive still reported one existing file and one blocked path with zero member rows shown. Both exercises preserved the source and destination bytes. The CLI policy checks kept their existing JSON counts and conflict exit status. [Restore preview](docs/using-flitzzip.md#extract-an-archive) · [Windows accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing)

| `d5a126e` internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `1e8ef1237aa502e92935823e80263109431535e6f3041fd9b2c6de64f3752a07` |
| Per-machine MSI | `c302ee19978f39c63c700fa3f9979c7286118d0db8a9d6851345ec49eaa43820` |
| Portable GUI | `f60b8a3bc146d311c1fb8378114f7e9bde9a15e0ef41655a1961ac4b7a642ca9` |
| Portable CLI | `e31507e0ba201d80f8d790bf8f4ed3c8ca1ead8b0e79ff6085a747d2e56c7a17` |
| Corresponding-source ZIP | `6bdb7f296758a7e698794c2dbc17a60b2c0756666833f9932930f49fd2a29861` |

### Earlier CPU qualification

- `1743c05` qualified the clearer desktop overwrite preview, both supported scaling checks under Wine, the packaged Windows journey and the full MSI transaction suite. [Desktop preview qualification and exact package digests](https://github.com/strmt7/FlitzZip/blob/cfea1e36b7bf01c5e46dcd011753aa775c5192eb/IMPLEMENTATION_PLAN.md#current-assessment)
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

   Repeat Preview with the Unicode Path ZIP fixture. In a PowerShell session at the matching source checkout, set `FLITZZIP_TEST_FIXTURE_EXPORT` to a fresh folder and run `.\build\Release\flitzzip_tests.exe '=zip_unicode_path_extra_field_matches_inventory_and_restore_names'`. The test exports the ZIP under `archive` and the verified output tree under `expected`. Compare the displayed Japanese filename with `inspect --json` and verify the restored path and bytes. Include a filename with an emoji when checking the candidate's glyphs in the list and details. Record the Windows build and installed fonts if the exact filenames restore but the display uses placeholders. [Windows 11 fonts](https://learn.microsoft.com/en-us/typography/fonts/windows_11_font_list)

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

A separate ZIP inspection prototype tested a 64 KiB read window under Wine. An unbuffered reader reduced bytes read but tripled the number of reads. A window starting at each request worked for ascending member offsets and read 134,426,717 bytes on the 2,048-member reverse-order control, up from 8,597,661. Aligning the window to archive-relative offsets reduced the same reverse control to 17 reads and 596,083 bytes. The 25,000-member control fell from 25,016 reads to 48, and the 70,000-member ZIP64 control fell from 70,018 to 107. Both retained identical inventory totals. The aligned prototype passed all 19 focused native cases. These are I/O counts from a Win64 executable under Wine. [ZIP format rules](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT)

1. Reproduce the ascending, reverse-order and ZIP64 controls in the MSVC Windows build. Record archive bytes read, calls, elapsed time and working memory for inspection, verification and extraction. Include archives with large compressed members to check streaming behavior.
2. Limit cache ownership to one read-only file-backed archive. Compare bounded archive offsets, window crossings, short reads, cancellation and closed readers with the existing implementation. Keep the existing behavior for external streams and readers opened for modification.
3. Verify identical inventory and restored bytes before adopting the window. Repeat the native cases and the packaged format matrix against the proposed implementation. Preserve the original and revised traces so the choice can be reviewed on the same fixtures.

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
