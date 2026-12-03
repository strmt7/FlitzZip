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

The latest packaged Windows CPU build is `5437291`. It passed 1,501 native cases, all 8 CTest suites and all 36 format routes, including the Unicode Path ZIP and Deflate 7z fixtures. The package check verified independent FLZIP v1 and v6 readback, portable and installed restore, MSI repair, both Start Menu shortcut launches, and uninstall. It checked 136 payload files and retained 13 desktop captures. Windows Release, Debug native tests and component contracts passed. [Candidate source](https://github.com/strmt7/FlitzZip/commit/54372910fa271c0754eb38c0eeee1fa916cfad5a) · [CPU package job](https://github.com/strmt7/FlitzZip/actions/runs/47105053827/job/144248537660) · [Package receipt](https://github.com/strmt7/FlitzZip/actions/runs/47105053827/artifacts/15720518051) · [Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/47105053807) · [Component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47105053866/job/144248537974)

Windows Debug native coverage executed 22,958 of 25,440 measured lines and 44 of 47 measured changed lines. The zero-length, cross-window and short-refill return paths were unexercised in that report. A separate public fixture used consecutive headers at offsets 0 and 4,091 and matched the independent inventory under Wine. The Windows job retained coverage before the affected repository policy step failed. The assigned policy owner has that gate. The source catalog binds 1,232 tracked files, indexes 174,748 authored code and configuration lines across 695 files, and checks 202 Windows-target compilation units. [Exact coverage report](https://github.com/strmt7/FlitzZip/actions/runs/47105053807/artifacts/15721740400) · [Coverage interpretation](docs/code-coverage.md#review-a-candidate-range)

On Windows with MSVC, the 2,049-member reverse-order fixture recorded 2,054 process reads and 1,175,096 bytes in miniz header validation. Full FlitzZip inspection recorded 59 reads and 246,840 bytes. The comparisons use the same fixture and process, and the test checks the exact member names, byte counts and order. The source-matched disposable installer replay passed all 13 transactions across five packages. [Native package log](https://github.com/strmt7/FlitzZip/actions/runs/47105053827/job/144248537660) · [Installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47105515743/artifacts/15716529451)

The packaged desktop exercised the three encoding choices, then both UI Automation and MSAA confirmed that the chooser closed and became disabled after ZIP replaced a selected TAR at the same path. The earlier Unicode ZIP preview found the exact destination name. Wine substituted placeholder glyphs for Japanese characters and the emoji. The native Windows 11 rendering check remains part of the interactive session. [Desktop acceptance steps](docs/development/release-implementation-plan.md#automated-desktop-procedure) · [Windows font linking](https://learn.microsoft.com/en-us/globalization/fonts-layout/fonts#font-linking-and-gdi)

| `5437291` internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `10ee1b9e0f568afb8387cfa65aa940aa35fe0cb866acd0d46e59706a00678e56` |
| Per-machine MSI | `c9b67935de2ca51ee995e14bf5bcb84c4a896a8d530c43b48a928c9d9cca1433` |
| Portable GUI | `c01b2f9c56097a1477b215ab04e6f52d5b9cc6e7c682e4afbfff6176abd52bce` |
| Portable CLI | `5894e05641b00f493bc12d385187f63836c6f6b57d2dd754c5fdc307aa357027` |
| Corresponding-source ZIP | `221f55a10b277e7cb1f634d93258017872b563c0289cdf3aaa3f28b002a8510e` |

### Earlier CPU qualification

- `d5a126e` recovered Unicode Path names from ZIP and ZIPX records. Independent Commons Compress fixtures preserved exact Unicode names and restored bytes. `06f6284` isolated installer-only concurrency, and both workflow modes passed while their jobs overlapped. [ZIP and workflow qualification](https://github.com/strmt7/FlitzZip/blob/296f78e8077c172e883349aced6e1f8ca2024b5b/IMPLEMENTATION_PLAN.md#current-assessment)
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

`5437291` reduces ZIP inspection reads with one 4 KiB aligned window in the existing pinned file reader. The window activates when two successive local headers share it. The adapter delegates requests outside the window to the original callback and restores that callback before closing. A 64 KiB trial over-read the shuffled and paired controls. The 4 KiB implementation kept read call and byte counts unchanged on shuffled, sparse and paired controls. Win64 traces under Wine recorded 25,016 to 810 reads for 25,000 ascending headers, 2,064 to 62 for reversed directory order, and 70,018 to 2,242 for the ZIP64 control. All six inventory summaries matched the previous CLI. [ZIP format rules](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT) · [Earlier read-window prototypes](https://github.com/strmt7/FlitzZip/blob/296f78e8077c172e883349aced6e1f8ca2024b5b/IMPLEMENTATION_PLAN.md#c02--cpu-codec-and-streaming-efficiency)

The native test checks directory order, a header crossing a window, cancellation, rename and immediate reopen. A full shuffled inventory of 12,001 members matched both the previous CLI and the independent producer, including a 4,520-byte pathname. An independent compressed archive restored 6,291,550 bytes and 15 paths through both direct and staged extraction. The desktop preview model exercised the 250,000-visible-row limit and retained the complete destination counts in the following archive.

A verification prototype reused the window across ZIP header validation and payload readback. Under Wine, the 12,000-member control fell from 24,017 reads to 724, the reverse control from 6,160 to 108, and the 70,000-member ZIP64 control from 140,019 to 4,126. Verification reports matched across five layouts. The focused native suite, independent large-member digest, and rename and reopen after cancellation passed. Before adopting this scope, reproduce the controls on MSVC with process I/O counters. Review callback restoration before reader close and when a callback exception interrupts verification. For extraction, separately qualify publication and cancellation through the actual packaged CLI. [Windows I/O counters](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-io_counters)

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
