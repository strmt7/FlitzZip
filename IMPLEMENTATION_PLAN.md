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

The latest packaged Windows CPU build is `440cec4`. The package passed 1,499 native cases, all 8 CTest suites and the 36-format public matrix, including the independent Deflate 7z archive. Its CLI restored the expected bytes from the portable, installed and repaired distributions and passed independent FLZIP v1 and v6 readback. The run checked 136 payload files, launched the installed and repaired Start Menu shortcuts, uninstalled the MSI and retained 13 desktop captures. The package receipt now includes the format-matrix and desktop transcripts. Windows 2025 Release and the Windows 2022 Debug native tests passed. The exact source catalog binds 1,232 tracked files and 202 Windows-target compilation units. [Candidate source](https://github.com/strmt7/FlitzZip/commit/440cec48f3882bac202d2f6535848289cc3b55b8) · [CPU package job](https://github.com/strmt7/FlitzZip/actions/runs/47076615608/job/144149418049) · [Package receipt](https://github.com/strmt7/FlitzZip/actions/runs/47076615608/artifacts/15706560201) · [Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/47076615490)

Windows 2022 retained the `440cec4` native coverage report before the later policy check failed. The report executed 22,895 of 25,374 measured lines. The vendored decoder falls outside this report's changed-line scope. The native Deflate case and packaged matrix exercised it through the public operation. [Exact coverage artifact](https://github.com/strmt7/FlitzZip/actions/runs/47076615490/artifacts/15707685633) · [Coverage interpretation](docs/code-coverage.md#review-a-candidate-range)

Disposable Windows runs on `440cec4` and `dfaaf01` each passed all 13 MSI transactions, including repair, upgrades, rollback and downgrade refusal. The `dfaaf01` production package passed 1,498 native cases, 8 CTest suites and 36 format routes. Its Windows UI Automation journey exercised destination selection, both overwrite choices, preview, restore and the disabled encoding field. The repository policy scan failed after Windows 2022 retained native coverage. [Current installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47080426372/artifacts/15706860117) · [Earlier package receipt](https://github.com/strmt7/FlitzZip/actions/runs/47070734541/artifacts/15702691707) · [Earlier installer transactions](https://github.com/strmt7/FlitzZip/actions/runs/47073758243/artifacts/15704280470) · [Earlier Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/47070734680)

Native coverage for `b4062df..dfaaf01` executed 214 of 252 measured changed lines. One changed header was absent from the report. All measured core inspection changes executed. The remaining desktop paths include fallback focus when a popup becomes unavailable, accessibility property notifications and provider error handling. The real package exercised the overwrite controls and disabled encoding state as a separate desktop smoke. The enabled encoding choices and same-path TAR-to-ZIP replacement belong in that journey next. [Native coverage](https://github.com/strmt7/FlitzZip/actions/runs/47070734680/artifacts/15703699640) · [Coverage comparison](docs/code-coverage.md#review-a-candidate-range)

The `b4062df` predecessor passed Windows 2025 Release and Windows 2022 Debug. Native coverage executed all 29 measured changed lines and omitted one edited header. The authored index maps 174,012 lines in 695 files against the 1,232 tracked files. [Native coverage](https://github.com/strmt7/FlitzZip/actions/runs/47065755108/artifacts/15701568971)

Three Extract eligibility queries over five ZIP files produced 30 foreground content opens on the previous build. The Queue worker performed 10 content opens during its initial scan on `b4062df`. The same three queries performed zero foreground content opens after admission. The visible desktop displayed TAR for a renamed `.zip`, offered UTF-8 and restored the expected filename and bytes. A native regression verified the selector became unavailable after replacing that file with a ZIP at the same path.

Preview uses one source format decision for the inventory and overwrite check. Its regression failed on `b4062df` when a Gzip input disappeared, then passed with the original open error in both views. The ZIP trace recorded two fewer content opens per archive, and four strict CLI cases had identical output and exit behavior. The native combo box exposes the encoding field alongside Overwrite policy. Twelve focused native cases passed. A live MSAA client selected UTF-8, returned to Format default and observed the field close and become disabled after a ZIP replaced a TAR. The packaged Windows check and the physical Narrator session qualify their own environments. [Desktop implementation and verification](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)

`440cec4` adds 7z Deflate through the raw inflater shared with ZIP and Gzip. An ordinary archive from libarchive 3.8.11 supplied the original failure and the packaged regression. The Win64 CLI passed seven independent libarchive exchanges and a multi-window 7z restore with 1,426,123 decoded bytes. The 7-Zip 26.06 controls also verified and restored exact filenames and bytes, including nine combinations of Deflate and a final filter. The CLI retained its DLL import set. Thirty-four Gzip cases passed under Wine. Three native Windows file-lock cases failed identically on both Wine builds and passed in the hosted registry. The original failed package kept only the FLZIP readback log. The current package retains matrix and desktop transcripts, and local PowerShell checks preserved partial output and original errors. [7z methods](https://www.7-zip.org/7z.html) · [Package rehearsal](docs/development/persistence-and-upgrades.md#rehearsing-the-cpu-distribution)

The follow-up retains the SDK's verified folder across validation and publication on the same pinned source. Win64 traces under Wine reproduced the reduction in bytes returned by archive reads for one-folder LZMA2 (1,816,630 to 928,921) and Deflate (1,817,304 to 929,258). A PPMd fixture went from 1,865,680 to 953,447. The three-folder Deflate control stayed at 1,826,719. All four fixtures restored the same 887,526 bytes and all 30 native 7z tests passed, including cancellation. The package workflow and local selector now both admit changes to the 7z reader, shared inflater and exported fixture. They agreed for all 79 eligible paths and 283 nearby paths outside the filter. [Archive verification steps](docs/development/release-implementation-plan.md#3-prove-backup-and-restore-through-public-commands) · [Verification routing](docs/targeted-verification.md)

The follow-up desktop smoke runs all three encoding choices through UI Automation and checks each value through MSAA. The CLI created and identified both test archives locally. A private Win64 GUI replay confirmed each value, chooser closure, disabled state and loss of chooser focus after same-path ZIP replacement. Its embedded C# client compiled against the Windows .NET Framework accessibility references. The full packaged client still requires its next hosted Windows run. [Desktop acceptance steps](docs/development/release-implementation-plan.md#automated-desktop-procedure)

| `440cec4` internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `4eb14163ea9657d20201ebd4dbee318e944d38f65f8a5a1cd82639ee8930a1dd` |
| Per-machine MSI | `5100005b0ccd7b6575ae1a7e16b018619cfe7cb9b59636e8ec56f09317c06167` |
| Portable GUI | `c7b52e299efd8bac5fd1a9977a0044f234b720ee9d746a3f576d8131eb7e1d92` |
| Portable CLI | `ec7ddae192573432724a632bca2341201e420cdb8610ed9ba0f0b0944a9531a7` |
| Corresponding-source ZIP | `d3b75c8995f6af3eb059339e245645aaf37394b9a1a26454e7b12c55799cdf04` |

### TAR qualification at `034e4b0`

The TAR interoperability and architecture evidence below comes from `034e4b0`. The [previous restore qualification](https://github.com/strmt7/FlitzZip/blob/a2908c445014bb1e1546c9b11419abe1faac39c4/IMPLEMENTATION_PLAN.md) records the original queue, settings, CPU effort and desktop trials. [Candidate source](https://github.com/strmt7/FlitzZip/commit/034e4b042eef616756535f4e702f2905f3b157fc) · [Detailed implementation plan](docs/development/release-implementation-plan.md)

| Area | Observed result |
| --- | --- |
| Windows correctness | Windows 2025 Release succeeded. Windows 2022 Debug passed 9 CTest suites and uploaded native coverage. The later repository policy scan failed. Specialist acceptance remains open. [Windows jobs](https://github.com/strmt7/FlitzZip/actions/runs/46949470378) · [Coverage artifact](https://github.com/strmt7/FlitzZip/actions/runs/46949470378/artifacts/15645578918) |
| CPU distribution | The package job passed 1,495 native cases, 8 CTest suites and the 36-format public CLI matrix, including the independent TAR and TAR.GZ fixture. The portable, installed and repaired CLIs restored the expected bytes. The installer preserved preferences and user files, and both installed and repaired Start Menu shortcuts launched. Evidence includes 13 desktop captures from the packaged Windows run and 136 checked payload files. [Package job](https://github.com/strmt7/FlitzZip/actions/runs/46949210948/job/143705608192) · [Distribution evidence](https://github.com/strmt7/FlitzZip/actions/runs/46949210948/artifacts/15644801736) |
| Cross-platform TAR | A bsdtar export with 5 files and 5 directories recovered directly with `--name-encoding utf8` while the source tree was offline. The earlier Windows default recovered the bytes under 2 of the 5 exact file names. Python-authored USTAR fixtures also passed through all six CLI TAR routes. GNU long names, declared PAX paths and the `BINARY` case were exercised. An isolated desktop session restored the expected names through a mixed TAR/CPIO batch using both the per-format default and the explicit UTF-8 choice. [CLI examples](docs/cli.md) · [POSIX.1-2024 pax](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html) · [Libarchive 3.8.11 charset options](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/archive_read_set_options.3) |
| Restore diagnostics | The original test identified a TAR callback that reported raw metadata bytes where the inventory already had UTF-8. Both filtered and plain restore now report the inventory name. The Windows package fixture initially failed copying a GNU member into a deeply nested test directory. The exporter now uses the shared Windows path helper. Local Win64 qualification exported at 304 characters and restored at up to 322 characters. [Original package failure](https://github.com/strmt7/FlitzZip/actions/runs/46945143213/job/143691130192) · [Repair](https://github.com/strmt7/FlitzZip/commit/034e4b042eef616756535f4e702f2905f3b157fc) |
| Architecture and coverage | The source catalog binds 1,232 tracked files to their Git blobs. The authored index maps 173,984 physical lines in 695 code and configuration files, including 49,212 in-scope app lines. A separate dependency index maps 118,535 lines in 196 C, C++, header and assembly files, including 33 Zstandard build adaptations with upstream and compiled-source digests. The Windows-target compiler accepted 202 in-scope product and test translation units. Native coverage executed all 104 measured changed lines, with four changed headers absent from the coverage report. [Coverage interpretation](docs/code-coverage.md#review-a-candidate-range) |
| Research | The source register records 83 requests and 71 distinct accepted sources, including Win32 code pages, the current libarchive reader and POSIX.1-2024. The project keeps compatibility behavior and reproduction steps in one product guide per audience. [Windows code pages](https://learn.microsoft.com/en-us/windows/win32/intl/code-pages) · [Research and handoff](docs/development/release-implementation-plan.md#5-keep-research-refactoring-and-handoff-inexpensive) |

| Internal CPU artifact | SHA-256 |
| --- | --- |
| Portable ZIP | `d6c122e5a1ea2cbc88cb2edfa36f97347e573e944d9f1203b0ef601c182431b1` |
| Per-machine MSI | `ac0d5f9aa4a65de760aaf93ce4f1b718f6e801295a64e95a40d18cb5488131fd` |
| Portable GUI | `959cb1ec151a8a1a3b9d356d9c4b40e5327d21c10f95d77c0bedb361ec9a3c2a` |
| Portable CLI | `39ac0477e9db906c3121f0a54dd2d7c3f346c9c49dec8ff2cbe39ed083ecbd89` |
| Corresponding-source ZIP | `89fad1cc8a4be35e6b599eae8ac53c93c1c6d7f79bd4ce3a583278a763d4e6ce` |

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

Run the combined package with the SDK cache reuse and the extended encoding smoke. Keep the three-folder 7z control and the solid archive read traces with the native cancellation results. In the packaged desktop, confirm the renamed TAR, three encoding choices, same-path ZIP replacement, disappeared checked input and overwrite decision. Record the package identities and native coverage for the exact source before the physical Narrator session. [Detailed acceptance procedure](docs/development/release-implementation-plan.md#2-make-the-restore-decision-accurate-on-the-desktop)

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
