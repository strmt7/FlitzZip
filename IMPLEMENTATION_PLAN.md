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

The latest packaged Windows CPU build is `d4c768d`. It passed 1,509 native cases, all 8 CTest suites and all 36 format routes, including the Unicode Path ZIP and Deflate 7z fixtures. The package verified independent FLZIP v1 and v6 readback, portable and installed restore, MSI repair, both Start Menu shortcut launches, and uninstall. It checked 136 payload files and retained 13 desktop captures. The Windows Release and Debug native tests passed. [Candidate source](https://github.com/strmt7/FlitzZip/commit/d4c768d882603e2c1e9478b8863e77bc47a8979b) · [CPU package job](https://github.com/strmt7/FlitzZip/actions/runs/47124002577/job/144315283526) · [Package receipt](https://github.com/strmt7/FlitzZip/actions/runs/47124002577/artifacts/15734805167) · [Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/47124002607) · [Component contracts](https://github.com/strmt7/FlitzZip/actions/runs/47124002646/job/144315284554)

Windows Debug native coverage executed 22,976 of 25,452 measured lines and 38 of 38 measured changed lines. The four changed headers contain declarations and extraction context fields. The Windows-target builds checked those interfaces. The Windows job retained coverage before the affected repository policy step failed. The assigned policy owner has the repository gate. The source catalog binds 1,232 tracked files, indexes 175,140 authored code and configuration lines across 695 files, and checks 202 Windows-target compilation units. [Exact coverage report](https://github.com/strmt7/FlitzZip/actions/runs/47124002607/artifacts/15734969705) · [Coverage interpretation](docs/code-coverage.md#review-a-candidate-range)

On Windows with MSVC, Miniz header and payload validation of the 2,049-member reverse-order fixture used 2,056 process reads and 1,240,632 bytes. Full FlitzZip verification used 61 reads and 312,376 bytes. The two routes ran on the same fixture in the same process. FlitzZip inspection recorded 59 reads and 246,840 bytes. The native test checks the actual directory order, decoded totals, and rename and reverify after cancellation. The source-matched disposable installer replay passed all 13 transactions across 5 packages. [Native package log](https://github.com/strmt7/FlitzZip/actions/runs/47124002577/job/144315283526) · [Installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47124125297/artifacts/15733390989)

The packaged desktop exercised the three encoding choices. UI Automation and MSAA confirmed that the chooser closed and became disabled after ZIP replaced a selected TAR at the same path. The earlier Unicode ZIP preview found the exact destination name. Wine substituted placeholder glyphs for Japanese characters and the emoji. The native Windows 11 rendering check remains part of the interactive session. [Desktop acceptance steps](docs/development/release-implementation-plan.md#automated-desktop-procedure) · [Windows font linking](https://learn.microsoft.com/en-us/globalization/fonts-layout/fonts#font-linking-and-gdi)

| `d4c768d` internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `920acec5a6d93a2a7268eeafe19589dc06f95a3731bd8b31c4a6ba8554d810bf` |
| Per-machine MSI | `33ac6404e6ab5ff5d310d3ee6fcc175486745ce6f624ab2fe77252520cc57965` |
| Portable GUI | `4038d10dfd2b7a003d4ac7074382768ead83acd10b88e79190e200c7d346597e` |
| Portable CLI | `dbdb54e75ba02da7db70b5e617361a73f760dad379c54682f849c056b47376d2` |
| Corresponding-source ZIP | `0b470d49c07e327f301b9ccd78ca5360b48fa1181b1eb7059000daa7542698b2` |

### Earlier CPU qualification

- `cbb5709` qualified dense ZIP extraction, early metadata cancellation and completion reporting. Exact MSVC tests, coverage, read controls, installer transactions and archive digests are retained in the previous record. [ZIP restore qualification](https://github.com/strmt7/FlitzZip/blob/dc65d07644e49993799679182c266dfec8b0bcf6/IMPLEMENTATION_PLAN.md#current-assessment)
- `dff2654` extended the ZIP window to read-only verification. All 33 measured changed lines ran in Windows Debug. The matching record retains the MSVC process counters, six ZIP controls, exact package hashes, and installer transactions. [ZIP verification qualification](https://github.com/strmt7/FlitzZip/blob/c58d1eafcbe7c368ac84e50c8e06455efec0935a/IMPLEMENTATION_PLAN.md#current-assessment)
- `5437291` qualified the initial ZIP inspection window. MSVC process reads fell from 2,054 to 59 on the reversed fixture. The matching record retains all five artifact digests, exact coverage and the 13 MSI transactions. [ZIP inspection qualification](https://github.com/strmt7/FlitzZip/blob/5055f899c5d732caaa46a688ea9a1048803a9e38/IMPLEMENTATION_PLAN.md#current-assessment)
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

The window now covers ZIP verification at `dff2654`. The Miniz reader still validates local headers and decoded CRC and size. The window restores the original callback before the archive closes, including on an exception from the progress observer. Six public verification comparisons returned identical JSON under Wine. Read counts changed from 24,017 to 724 on ascending ZIP, 6,160 to 108 on reverse-order ZIP and 140,019 to 4,126 on ZIP64. The shuffled fixture went from 24,589 to 24,418. Sparse and paired controls were identical. An independent Deflate ZIP matched the expected SHA-256 and restored 6,291,550 bytes across 15 paths in direct and staged extraction. Read counters describe the fixture and process I/O. [Pinned Miniz validation](https://raw.githubusercontent.com/richgel999/miniz/77d0dce8627735138c51770d1799a1ef48f2117d/miniz_zip.c) · [Windows I/O counters](https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-io_counters)

Bandizip documents decoded CRC checks and a command-line archive test. PeaZip documents checksum and hash tools, and the 7-Zip decoder provides an archive test. Use FlitzZip's `verify --json --expect-sha256` to record decoded ZIP validation and an independently supplied archive digest in one result. Pair it with `inspect --summary --json` against the proposed destination and a staged restore to confirm the same filenames and bytes through the backup and recovery workflow. [Bandizip integrity test](https://en.bandisoft.com/bandizip/help/archive-test/) · [PeaZip checksum features](https://peazip.github.io/) · [7-Zip test command](https://github.com/ip7z/7zip/blob/main/C/Util/7z/7zMain.c) · [FlitzZip CLI options](docs/cli.md#commands-and-options)

Extraction now uses the local read window at `cbb5709`. Entries with at least 4 KiB of packed data use the original reader to avoid prefetching their headers. The unrestricted trial increased paired-layout reads from 209 to 273. The final CLI read the same 209 calls and 4,508,723 bytes as the baseline. Sparse reads also matched. Archive read counts changed from 401 to 35 on ascending, 784 to 31 on reversed, 1,039 to 939 on shuffled, and 116 to 55 on Deflate controls. Direct and staged restores produced the expected paths, bytes and timestamps on all six fixtures under Wine.

The current ZIP observer can cancel in metadata admission before extraction creates its destination. ZIP creation publishes a completion snapshot after closing private output. A callback can cancel then while preserving the previous archive. Extraction publishes final completed-entry counts. Direct and staged tests interrupt decoding of the fourth member while the read window is active. The direct restore preserves the occupied fourth member. Before the staged merge, cancellation preserves the existing destination files and removes the private output tree. Both routes can rename and retry the same source.

1. Reproduce the verification control on Windows with `flitzzip_tests.exe '=zip_inspection_and_verification_across_read_windows'`. Record the two process-counter rows, directory order, exact counts, cancellation during a decoded entry and immediate reopen. Repeat `verify --json --expect-sha256` on an independent Deflate archive with a large member crossing the window.
2. Reproduce the extraction control. Compare archive-only calls and bytes on both direct and staged extraction, with dense, reverse, sparse, shuffled and compressed controls. Compare restored paths, bytes and timestamps. Interrupt after three members in a dense fixture and preserve the occupied fourth member. Verify that the source can be renamed, the private output is removed and the retry restores all members.
3. Exercise ZIP progress through the preparation and publication boundaries. A preparation callback during membership scanning must be able to cancel before creating a destination. A completion callback after closing a private written ZIP can cancel while preserving the previous archive. Final extraction progress counts files already published to the adapter's destination. Compare an empty member, a directory and an ordinary file with exact retry.

The 7z adapter uses the active private publication transaction at `d4c768d`. After metadata admission, it checks each member's length and available CRC during extraction into the private directory. The transaction starts the final merge after every member validates. Direct restore validates every regular member before writing destination files. Use the exact live staging directory when routing the transaction through the format registry. [Extraction contract](docs/compatibility-stream-contracts.md#native-library-extraction-cancellation)

An independent two-folder archive verified cancellation in the second folder, previous bytes and timestamp, private cleanup and exact retry. Additional native cases checked the active-stage boundary and the desktop route with a Unicode 7z archive. On the 192-folder Deflate control, staged archive reads fell from 780 to 396 and bytes fell from 6,342,343 to 3,196,615. Direct and solid controls matched. In Win64 Debug under Wine, the separate 48 MiB, 16-folder control recorded median elapsed times of 0.490 and 0.367 seconds. Reproduce the comparison using an independent manifest, test both publication policies and record read counters separately from time. [Pinned SDK folder cache](https://github.com/ip7z/7zip/blob/26.06/C/7zArcIn.c)

The next WIM candidate preserves the extended Windows staging prefix when joining a normalized member relative path. It allocates one shared 256 KiB copy window on the first nonempty file and uses the existing reservation lifetime for cleanup. Independent wimlib capture and byte comparisons passed on 514 files through direct and staged extraction. Eight focused tests passed, including mixed file sizes, Unicode names, cancellation and distinct image directories. The local Wine long-path test failed in filesystem canonicalization. A direct 345-character Win32 path probe then reproduced error 234 from GetFinalPathNameByHandleW with both 270- and 32,768-character buffers. The MSVC package passed the same WIM case. Recheck that exact long-path case and the mixed-size regression on the candidate's native Windows package. [Windows long paths](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation) · [WIM stream contracts](docs/compatibility-stream-contracts.md#native-library-extraction-cancellation)

The CLI operand candidate uses one argument contract for extract, verify and inspect. The original CLI accepted an empty argument before a valid archive in extraction and verification. The rebuilt CLI rejected all 12 invalid controls before creating an extraction destination and processed a dash-prefixed archive after `--` in all three commands. The native format matrix now passes the empty strings through its Windows argument encoder. Run that matrix on the exact packaged CLI and check both the diagnostics and the absence of an extraction destination. [CLI argument contract](docs/cli.md)

The LZMA dictionary-output trial passed 18 focused Windows-target tests and restored three independent XZ Utils fixtures exactly. The Debug control showed lower process CPU time on two 32 MiB inputs. Repeating with optimized SDK and adapter objects gave mixed CPU results and small elapsed differences. Defer adoption until a representative Windows Release comparison establishes a useful benefit. Include known-size endings, end markers, dictionary wrap and publication cancellation in that comparison. [Pinned dictionary interface](https://github.com/ip7z/7zip/blob/26.06/C/LzmaDec.h) · [XZ Utils controls](https://tukaani.org/xz/man/xz.1.html)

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
