# Release implementation plan

The target is FlitzZip 0.8.0 for Windows 11 x64. A user should be able to make a second backup in the same folder, see what restoring it would replace, and recover the original bytes on another supported PC using its CPU. This plan follows that journey through the CLI, desktop and installed product. The maintainer owns physical AMD qualification and the decision to release. [Candidate scope](../beta-readiness.md) · [Release acceptance](../release.md#acceptance-criteria)

## Qualification record

The status on GitHub records the latest tested source, CPU qualification, package digests and outstanding approvals. A source checkout also carries that record in its root `IMPLEMENTATION_PLAN.md`. The procedures below are available in the installed manual. GitHub-hosted tests run on Windows Server 2022. The interactive procedure below uses Windows 11. GitHub retains development artifacts for seven days. Save the relevant receipts before expiry or rerun their recorded commands at the same source. The earlier archive integration, installer and desktop qualification is available with its original job links and digests. [Current status](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md#current-assessment) · [Hosted CPU runs](https://github.com/strmt7/FlitzZip/actions/workflows/cpu-package-validation.yml?query=branch%3Amain) · [Earlier qualification](https://github.com/strmt7/FlitzZip/blob/37ccd52191fef3c8a22a677daa6b5845fdb16557/docs/development/release-implementation-plan.md#qualification-record)

## Source review and architecture

The baseline source review used `9cec44b`. Its Git tree contains 1,227 tracked files and 377,463 physical lines of text, including tests, documentation, recorded benchmarks and third-party material. Of 297 files under `src/`, the review covered 238 CPU product files and 48,610 physical lines. The 59 paths reserved for specialist work have inventory entries. The line index records Git blob IDs, named functions, direct includes, compiler diagnostics and the Windows coverage result for each measured line. A function appearing in the index has not necessarily run. [Reviewed source](https://github.com/strmt7/FlitzZip/tree/9cec44b9ffd23eaaf66661a8ed023fd1baf840fd)

| Area | Design decision and verification |
| --- | --- |
| Desktop and CLI | Keep archive decisions in the shared core. The window now projects accessible controls in its own translation unit. Queue exposes Add files and Add folder. Both use the keyboard and pointer commands to open the shell pickers. Drawing, keyboard focus, pointer input and Windows accessibility share the navigation rail geometry. The worker owns extraction and cancellation. The UI thread validates a posted action against the current view before dispatch. Test the path from Queue through cancellation and retry. |
| Core and archive adapters | The CLI and desktop have no direct include dependency on a concrete compatibility adapter. The core dispatch code selects the adapter, and the adapters use shared I/O and archive contracts. The source inventory found 763 resolved direct include edges and no file-level cycles. The adapter-to-core and core-to-adapter dependencies meet at the operation registry. A shared-core change still needs consumer tests across formats. |
| Container readers and writers | AR, ARC, ARJ, CAB, CPIO, ISO, LHA, RPM, 7z, TAR, WIM, XAR and ZIP have different inventory, extraction and verification capabilities. Test a format through the registry, CLI and an independent reader where available. Keep output replacement, duplicate names and byte recovery in the fixture. The installed matrix covers 36 public format routes. |
| Stream and encoding adapters | Base64, BZip2, Gzip, BinHex, Lzip, LZMA, MacBinary, Unix compress, UUE, XXE, XZ and Zstandard share stream contracts. Keep each decoder's end-of-stream rules and byte counts in its adapter. For Zstandard, continue past complete shared metadata frames and require an ordinary frame signature within the existing probe. The public matrix restores an independently authored, extensionless stream. Separate LZMA streams and the dictionary-boundary regression exercise verification. [Stream contracts](../compatibility-stream-contracts.md) |
| Persistence and timestamp tests | The settings-race test accepts the documented lock contention and stale revision outcomes and propagates other failures. The ZIP test compares the archived timestamp with a separately chosen UTC instant. A two-hour shift failed the new assertion. The Windows CRT supports the Unicode path used by the fixture. [Windows timestamp API](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/utime-utime32-utime64-wutime-wutime32-wutime64?view=msvc-170) |
| Release and development tools | The refactoring audit correctly attributes changed block comments and deleted documentation in C++ and PowerShell. A raw string containing a fake declaration stays outside the function inventory. Across 234 product files the prior code rescanned 99,322,428 UTF-16 code units before comment matches. The new implementation eliminates those prefix rescans. Its 53 regression fixtures passed. [Refactoring governance](../refactoring-governance.md) |

Use the following sequence for the next source change.

1. Enumerate the commit with `git ls-tree -r --full-tree`. Compile the product with the configured include paths and retain dependency files. The Win64 compiler accepted all 89 product and 111 test translation units. Every eligible native product source or header appeared in the dependency records.
   - A structural pass indexed 2,062 named definitions, parsed both XML manifests and resolved the resource script’s references. It covered all 48,610 lines. Its unpreprocessed C++ grammar reported 201 recovery events in 62 files, including Windows calling conventions and default arguments.
   - Of the 2,062 named definitions, 1,970 had at least one measured executable line. The CPU tests ran 21,312 of the 23,623 measured lines attributed to those definitions. For handoff, look up an affected function and its unexecuted lines alongside the corresponding assertions.
   - A supplemental compiler pass recorded 122 distinct diagnostics, including 114 for omitted aggregate initializers. The index retains each location and flag. Language parsers also checked 79 Python, 90 PowerShell, 32 JSON, 10 YAML and 2 TOML files. [Clang options](https://clang.llvm.org/docs/ClangCommandLineReference.html) · [CMake code model](https://cmake.org/cmake/help/latest/manual/cmake-file-api.7.html)
2. Inspect the affected operation from its entry point to publication. Select a positive case and a refusal, cancellation or retry that exercises the same production path. Save the original failure, then run that case against the repaired implementation. The desktop regressions reproduced an inaccessible navigation rail, an incorrectly active gutter, a missing Stop action, an incorrect hit near a negative screen boundary and missing Queue file and folder pickers. The hit test used the bounds from the real UI Automation provider. The Queue test invoked both pickers and compared the two resulting painted rows. [Windows button requirements](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-supportbuttoncontroltype) · [Virtual screen coordinates](https://learn.microsoft.com/en-us/windows/win32/gdi/the-virtual-screen)
3. Run the affected packaged workflow and collect the Debug coverage artifact. Use the committed comparison command with the original base and the artifact's metadata. It checks the ZIP, XML and exact native build inputs before reading changed lines. Review unreported files, measured zero-hit lines and deletion-only edits. Add `--details` when line numbers are needed. [Coverage comparison](../code-coverage.md#review-a-candidate-range)
4. Use the hosted installer and desktop procedure below for the production package. Record physical Windows 11 acceptance separately. The automated receipt identifies its runner, input and package. Microsoft recommends testing with assistive technology. Its current Narrator guide covers navigation, focus and reading modes. [Windows accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing) · [Narrator guide](https://support.microsoft.com/en-us/accessibility/windows/narrator/complete-guide-to-narrator)

## 1. Get current Windows CPU evidence

**Owner and dependency.** A developer with GitHub Actions access can complete this stage during the GPU outage. Start from the pushed checkpoint. Record the event comparison base, head, Windows image, Visual Studio generator, configuration and exact job URL. Use the steps inside each job to distinguish an executed native test from a filtered-out step.

1. Select the complete changed range. Use `tools/verification_plan.ps1 -BaseRef $base -HeadRef $head -Checkpoint intermediate`. For production paths, check the selected native binary, test roles, format matrix, GUI or tooling consumers against the edits. Preserve the comparison base when publishing a narrowly scoped repair.
2. Read the first failing step in each configuration. Preserve its diagnostic and input. For an executable-selection failure, inspect the fixture's produced target map, then the script that consumes it. Reproduce the same request and verify that a missing required target still fails after the fix. For a compile failure, build the affected target with the same compiler and configuration and rerun its real consumer.
3. Use the existing CPU build and hosted selector on supported Windows. Give `$base` and `$head` full commit IDs available in the checkout. Run this at `$head`. The selector chooses the native consumers for that comparison.

   ```powershell
   tools/build.ps1 -Configuration Release -CpuOnlyValidation
   python tools/native_build_receipt.py validate --configuration Release
   tools/ci_native_plan.ps1 -BaseRef $base -HeadRef $head -Configuration Release -RunTests
   ```

   When a complete CPU correctness pass is needed, run `tools/test.ps1 -Configuration Release -CorrectnessOnly -CpuOnlyValidation` after the CPU build. It checks the build receipt and CPU backend before and after the correctness suites. The existing required-HIP command retains its own admission.

4. For scheduler changes, configure `tests/portable` in a clean build directory. Build, run the four named CTest cases and compare the reported names with the registered cases. Check worker limits, balanced ranges and joining workers before a thrown exception returns to the caller. A selector change needs a matching header change and an unrelated-path control. The four portable scheduler cases passed against this source on Linux with GCC 14.2 Release and Clang 23 Debug. [Portable build commands](building.md#cpu-scheduling-tests-on-a-development-host) · [CTest options](https://cmake.org/cmake/help/latest/manual/ctest.1.html)
5. Record which Windows 2022 Debug and Windows 2025 Release jobs actually built and ran. Associate a failing case and its repair with separate SHAs. A retry of an infrastructure interruption keeps the first result and its reason. Use `tools/wait_relevant_workflows.ps1 -Commit $head -Mode opportunistic` to sample during development. [Hosted test selection](../targeted-verification.md#hosted-native-work)

The local Win64/Wine replay could run the new archive and desktop regressions. Its existing native-filename test failed on both the previous and current classifier when the fixture used unpaired UTF-16 units. The WinRT settings-race test also requires the Windows runtime. Both cases passed in the full hosted Windows registry. The Windows argument-quoting contract uses `shell32` and passed in its hosted component job. The aggregate local verification command stops at its Windows-only scanner preflight on Linux. Ordinary hygiene, language lint and CPU tests have their own results. [Windows component contracts](https://github.com/strmt7/FlitzZip/actions/runs/46880862953/job/143459218073)

**Done when** the affected supported configurations compile, the executable receipts match, the selected product and tool tests finish, and any unexecuted platform case has a named owner and environment.

## 2. Make the restore decision accurate on the desktop

**Owner and dependency.** Desktop and archive code share the inventory and destination rules. Use the Extract page, the existing owned background job, `src/app/main_window_extract_jobs.cpp` and `src/core/archive_inspection.cpp`. The CLI's `inspect --json --output` report supplies an independent public comparison for the desktop decisions. [Destination states](../cli.md#check-readiness-and-inspect-archives)

1. Hold the second checked ZIP's first metadata read open. Preview and Start must remain unavailable until every selected archive candidate has a known type. Uncheck the pending ZIP and verify the first becomes available. Check both again, release the read and compare both outputs in queue order. Capture the checked inputs, destination, encoding and overwrite preference together. Resolve batch output paths with the same destination helper that will extract them. Include two archives with the same stem, an uncreated root, an unrelated file and a file with the same relative member path.
2. Under **Ask before overwriting**, inspect supported inputs off the window thread. Treat an existing directory as reusable, name the file that would be replaced and report an occupied parent or incompatible type before extraction. Include the source archive's own path and hard-link aliases in the blocked cases. For an input without inventory support, keep the existing occupied-destination confirmation.
3. Route a decision to the window thread. Keep Stop and close responsive during the scan. Verify that dismissing the modal preserves the existing files, focus returns to a usable control and a retry starts with fresh state. Exercise a destination that changes between the scan, the confirmation and the write. The extraction code must repeat its own admission checks.
4. Extend the same information to a browsable contents view. Group members by source and actual batch destination, render only visible rows, support keyboard navigation and expose file kind, declared size and destination state. In a mixed selection, identify the individual input whose contents could not be enumerated. Changing the queue, encoding or destination invalidates prior results.
5. Run the Windows 11 procedure below. Include two colliding archive names in a separate batch check. [Desktop implementation details](archive-workflow-roadmap.md#desktop-inventory-and-restore-preview)

### Automated desktop procedure

Run the packaged recovery scenario from `tools/gui_smoke.ps1`. Its focused implementation is `tools/FlitzZip.GuiSmoke.Restore.psm1`. Start with an Explorer-supplied archive, open and cancel both Queue pickers, uncheck the input and configure Destination. Check that Preview and Start are visible, disabled and outside keyboard focus. Open both overwrite choices through UI Automation and read the selected value back from the same combo box. Reselect the archive and complete the New, File exists, Cancel and Allow cases. Compare the restored file, original archive and unrelated sentinel with independently recorded bytes.

The message-window provider tests in `tests/cpp/test_main_window_automation.cpp` verify child identity, absolute expand and collapse requests, selection and stale actions. The real controller tests in `tests/cpp/test_main_window_extraction.cpp` drive the painted controls through Windows accessibility, restore a file and check that Stop permits a clean retry. The 2,048-member case exercises end-of-list navigation, visible bounds and a clipped filename tooltip. Windows 11 Narrator speech and physical mixed-monitor behavior remain interactive checks.

Run the native controls from the repository root with a matching Release build. The focused desktop test accepts the portable GUI executable and uses the CLI next to it to make one fixture. Run it in an interactive session.

```powershell
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_queue_pickers_populate_the_painted_rows'
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_navigation_opens_extract_and_rejects_stale_pages'
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_stop_preserves_destination_and_allows_retry'
& .\build\Release\flitzzip_tests.exe '=main_window_automation_hit_test_agrees_with_fractional_negative_screen_bounds'
& .\build\Release\flitzzip_tests.exe '=main_window_extract_preview_accessible_members_and_actions'
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_overwrite_confirmation_cancel_retry_and_allow'
& .\build\Release\flitzzip_tests.exe '=main_window_restore_automation_root_tracks_views_and_rejects_stale_actions'
& .\build\Release\flitzzip_tests.exe '=queue_metadata_never_offers_a_partial_batch_while_a_checked_archive_is_pending'
& .\build\Release\flitzzip_tests.exe '=main_window_automation_overwrite_combo_owns_choices_and_orders_absolute_requests'
& .\build\Release\flitzzip_tests.exe '=settings_storage_unchanged_apply_preserves_profile_and_recovery_bytes'
.\tools\gui_smoke.ps1 -Configuration Release -RestorePreviewOnly -ScreenshotPath out/desktop-preview/Queue.png
# Exercise an extracted package from the same source.
.\tools\gui_smoke.ps1 -RestorePreviewOnly -CaptureFittedPages -GuiExecutable $portableGui -ScreenshotPath out/portable-preview/Queue.png
```

### Interactive Windows 11 procedure

With Narrator running, visit Extract before checking any archive. Choose a destination and note how Narrator announces the unavailable actions. Expand Overwrite policy, hear each choice, close without changing it and confirm the current value. Reopen, select the other choice, then restore **Ask before overwriting** before the file-replacement exercise. Repeat across the monitor boundary and record the scale of each display and the spoken control names.

1. Use the candidate's actual GUI and record its SHA-256, Windows build, two display scales and where the app initially opened. Select two different scales, such as 100% and 150%. Start Windows Narrator and retain the exact spoken text or an audio capture for the controls below. [Display settings](https://support.microsoft.com/en-us/windows/hardware/display-graphics/change-your-screen-resolution-and-layout-in-windows) · [Narrator guide](https://support.microsoft.com/en-us/accessibility/windows/narrator/complete-guide-to-narrator) · [Per-monitor DPI](https://learn.microsoft.com/en-us/windows/win32/hidpi/high-dpi-desktop-application-development-on-windows)
2. Create an independent ZIP and two owned destinations. Keep this PowerShell session open to compare hashes as you work.

   ```powershell
   $root = Join-Path ([IO.Path]::GetTempPath()) ('FlitzZip-desktop-' + [Guid]::NewGuid().ToString('N'))
   $inputDir = Join-Path $root 'input'
   $destination = Join-Path $root 'restore'
   $alternate = Join-Path $root 'restore again'
   New-Item -ItemType Directory -Path $inputDir, $destination, $alternate -ErrorAction Stop | Out-Null
   $member = 'report ' + [char]0x00FC + ' & status.txt'
   $payload = Join-Path $inputDir $member
   $target = Join-Path $destination $member
   $sentinel = Join-Path $destination 'unrelated.txt'
   $archive = Join-Path $root 'restore sample.zip'
   [IO.File]::WriteAllText($payload, 'Expected archive contents.')
   [IO.File]::WriteAllText($sentinel, 'Unrelated fixture contents.')
   Add-Type -AssemblyName System.IO.Compression.FileSystem
   [IO.Compression.ZipFile]::CreateFromDirectory($inputDir, $archive)
   $expected = (Get-FileHash -LiteralPath $payload).Hash
   $sentinelHash = (Get-FileHash -LiteralPath $sentinel).Hash
   $archiveHash = (Get-FileHash -LiteralPath $archive).Hash
   ```

3. First open an empty Queue from the Start Menu. Have Narrator locate **Add files** and **Add folder**, accept an owned input in each, and confirm the two rows. Close the app. Use File Explorer's **Open with** on `$archive` and verify exactly one archive is checked in Queue. Open **Extract**, select `$destination` and choose **Ask before overwriting**. Reach **Preview** with Tab and activate it with Enter. Use End to select the member. Record the full member name, archive-to-destination label, `New` state and `Test-Path -LiteralPath $target` returning `False`.
4. With Preview open, move the window to a differently scaled monitor positioned left of or above the primary monitor. Select the same member again using Narrator and pointer input. Capture both views and check the same member, the correct destination, readable text and usable keyboard focus. Use a multi-entry archive for a separate scrollbar check at both scales. Escape should return to **Preview** on the Extract form.
5. Create a collision and save the hash below. Reopen Preview and record the `File exists` announcement for the same member. Return to Extract and activate **Start**. Record the named replacement and initial **Cancel** focus. Press Enter to cancel. Compare the target with `$existing` and record where focus returns. Retry with Escape once, then choose **Allow overwrite** on a fresh attempt and compare the target with `$expected`.

   ```powershell
   [IO.File]::WriteAllText($target, 'Keep these bytes.')
   $existing = (Get-FileHash -LiteralPath $target).Hash
   ```

6. Change the destination to `$alternate` and verify Preview reports that path and `New`. Restore there, compare the second file with `$expected`, and compare the primary destination's unrelated file and ZIP with `$sentinelHash` and `$archiveHash`. For a separate active-operation check, use a larger valid ZIP, activate **Stop** while the destination review is running and confirm a fresh Start evaluates the destination again. Record the archive and observed phase with any failure.

   ```powershell
   $other = Join-Path $alternate $member
   if ((Get-FileHash -LiteralPath $target).Hash -cne $expected -or
       (Get-FileHash -LiteralPath $other).Hash -cne $expected -or
       (Get-FileHash -LiteralPath $sentinel).Hash -cne $sentinelHash -or
       (Get-FileHash -LiteralPath $archive).Hash -cne $archiveHash) {
       throw 'The restored files, ZIP or unrelated fixture failed the byte comparison.'
   }
   ```

**Done when** the user can distinguish a new file, a replacement and a blocked path before writing, and the final restore respects the decision even when filesystem state changes.

## 3. Prove backup and restore through public commands

**Owner and dependency.** The archive and CLI owners can complete source and hosted CPU work independently of the desktop. Use the operation registry as the capability list. Drive the real CLI on a temporary filesystem with the same fixture manifest for independent comparison. [Format support](../archive-format-support.md) · [CLI reference](../cli.md)

1. Start with one regular file, a nested tree, an empty directory and an unrelated same-name file. Place the existing archive and a hard link to it beneath the source. Back up twice. Independently enumerate the archive after both runs, then compare relative names and extracted bytes with the original manifest. Repeat with the backup path explicitly selected as an input. Record the refusal or exclusion that the public contract promises.
   For large inventories, `inspect --summary --json` returns the complete totals and destination decision without printing every member. A 2,048-entry ZIP produced 205,130 bytes of full JSON and 341 bytes of summary JSON for a missing destination. An occupied last member still returned exit code 1.

2. Set `--verify-after-write`. Interrupt before the replacement is published, compare the old archive's digest, check private outputs are removed, then retry. Exercise an independent reader for plain and wrapped containers and a public decoder for standalone streams. Compare complete archive bytes only where the writer promises determinism.
3. For FLZIP, inspect the version and method inventory, verify on the CPU, extract with the expected source digest and compare all files. Preserve old readable versions. Run `python -B tools/native_wire_interop.py --cli $packagedCli` with 64-bit Python and the packaged libzstd DLL. The tool also inspects a frozen v1 archive and checks its five restored bytes. Exercise a wrong expected digest against an occupied and a missing destination. An eligible overwrite of a regular file must not authorize replacing a directory or the source archive. [Native wire format](../native-flzip-format.md)
4. For compatibility formats, check the boundary described by the registry. Read a DEB as an outer AR container, RPM through its CPIO contents and supported wrapper, and ISO through its declared extents. Distinguish metadata, complete payload reads, available checksums and decoded-byte counts. For a format without a direct verifier, report the existing capability accurately. [Adapter contracts](../compatibility-stream-contracts.md)
5. Re-run the packaged executable against the same manifest. With the source test runner available for independent fixture export, `tools/format_matrix_smoke.ps1 -Configuration Release -CliPath $packagedCli` targets the staged CLI. Record the CLI digest, source test-runner identity and matrix result. Check that the README PowerShell examples work from the documented directory.

6. Recheck identification independently of compression. The Windows matrix in `tools/format_matrix_smoke.ps1` writes an extensionless stream from fixed bytes, verifies its compressed and decoded lengths and compares the restored literal byte. A separate Win64 run used all 16 skippable identifiers, a chain of metadata frames, two suffixed controls and two ambiguous inputs. The previous CLI restored 2 of 19 valid inputs. The repaired CLI restored all 19 with byte-for-byte agreement with libzstd. The two ambiguous inputs returned unknown. The Windows Debug report executed all 17 mapped changed lines in the probe. Where metadata extends beyond the probe, the filename hint still applies. [RFC 8878 §3.1.2](https://www.rfc-editor.org/rfc/rfc8878.html#section-3.1.2) · [LZ4 frame format](https://github.com/lz4/lz4/blob/dev/doc/lz4_Frame_format.md)

**Done when** a second backup contains the intended files exactly once, refusing or cancelling an operation preserves prior data, and an independent restore confirms the public result.

## 4. Qualify installation on a disposable Windows host

**Owner and dependency.** Installer fixture transactions can run now on a fresh elevated Windows runner with the supported CMake, Visual Studio and pinned WiX toolchain. Distribution acceptance later needs the actual ZIP and MSI built from one chosen source. GitHub-hosted Windows jobs run on fresh virtual machines. Retain the logs and results before the VM disappears. [Hosted runners](https://docs.github.com/en/actions/concepts/runners/github-hosted-runners) · [Installer rules](../release.md#msi-maintenance-and-updates)

1. Run `tools/test_installer_lifecycle.ps1` for compiled authoring. On the clean disposable runner run `tools/test_installer_lifecycle.ps1 -Full -DisposableMachine`. Exercise initial install, repair, direct and skipped-version upgrades, failed upgrade rollback, downgrade rejection and uninstall using the existing fixture sequence. Record product codes, selected path and the outcome of each transaction. [Major upgrades](https://learn.microsoft.com/en-us/windows/win32/msi/major-upgrades) · [Rollback](https://learn.microsoft.com/en-us/windows/win32/msi/rollback-installation)
2. Check the installed file set and bytes after every transition. Include an obsolete file removed by the new package and an unrelated user-owned sentinel. After uninstall, inspect every declared package path. Include a negative control where a secondary owned file remains even though the CLI executable is gone. Keep the fixture result separate from the result for production payloads.
3. When the source settles, produce the portable ZIP and MSI together through the documented packaging path. Compare each declared executable, DLL, manual and notice with the staging manifest. Compare public version spelling with the executable and filenames, and numeric MSI ordering with the supported upgrade policy. Run the corresponding-source step from the release workflow against the exact candidate commit. Record the inventories and SHA-256 of the portable ZIP, MSI and source ZIP. [Artifact contents](../release.md#release-artifacts) · [Version and settings compatibility](persistence-and-upgrades.md)
4. Start the staged and installed products on a supported Windows machine with no available GPU. Run CPU recovery and inspect the reported capabilities. Verify both registered shortcuts, launch using the actual Start Menu link, remove the owned links and CLI, then verify `/fas` repair and launch again. After uninstall, compare both independent user-file and preference hashes and check the product's links are gone. A user-facing discrepancy reopens the packaging stage. [Distribution procedure](persistence-and-upgrades.md#rehearsing-the-cpu-distribution)

**Done when** both actual distributions contain the declared files and the installer passes the transaction matrix on disposable Windows with the logs bound to those exact inputs.

## 5. Keep research, refactoring and handoff inexpensive

7-Zip 26.06 offers Windows shell and command-line integration. Explorer offers compressed-folder browsing. Restic 0.20.0 documents restore dry runs and independent data readback. These set concrete comparison tasks for FlitzZip. A named replacement, verified second backup and CPU recovery are outcomes a tester can observe. Broader claims about compression and speed require workload-specific measurements on comparable hardware. [Explorer](https://support.microsoft.com/en-us/windows/zip-and-unzip-files-8d28fa72-f2f9-712f-67df-f80cf89fd4e5) · [7-Zip](https://www.7-zip.org/) · [Restic restore](https://restic.readthedocs.io/en/stable/050_restore.html#dry-runs) · [Restic verification](https://restic.readthedocs.io/en/stable/045_working_with_repos.html)

Eight research rounds requested 39 distinct primary-source pages. Thirty-four passed both retrieval and content checks. Five returned unavailable or unexpected content and supplied no factual basis for the changes below.

- Microsoft's July 2026 accessibility testing guidance and its native button and point-provider interfaces informed the Queue, Stop and monitor cases. The painted bounds supply an independent oracle for fractional hits on a negative virtual screen. The automated tests cover page navigation, Queue intake and restore. Other custom controls have different accessibility coverage. [Accessibility testing](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/accessibility-testing) · [UI Automation rectangle](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationcore/ns-uiautomationcore-uiarect) · [Win32 rectangle hit testing](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-ptinrect)
- The C++ lexical grammar and PowerShell comment rules informed the changed-function audit. Its fixtures include removal-only edits, help blocks, trailing comments and quoted raw examples. [C++ comments](https://eel.is/c++draft/lex.comment) · [PowerShell comments](https://learn.microsoft.com/en-us/powershell/module/microsoft.powershell.core/about/about_comments)
- Git defines zero-context hunk ranges. GitHub's artifact metadata identifies the bytes, source branch and workflow head. FlitzZip additionally checks the native build fingerprint against the committed tree. For `703d86f`, the compact comparison used 1,400 bytes of JSON in place of reading the 1,798,355-byte normalized XML. It preserved the coverage totals and identified a deletion-only edit that an earlier report had omitted. [Git diff](https://git-scm.com/docs/git-diff) · [GitHub artifacts](https://docs.github.com/en/rest/actions/artifacts)

- Borg 1.4.5 documents a dry-run extraction mode. Restic documents restore previews and independent verification. FlitzZip’s acceptance case names the destination collision, checks that cancellation preserves an existing file, and compares restored bytes on approval. The packaged test exercises that decision with keyboard and assistive-technology interfaces. [Borg extract](https://borgbackup.readthedocs.io/en/stable/usage/extract.html) · [Restic restore](https://restic.readthedocs.io/en/stable/050_restore.html)
- The Zstandard and LZ4 maintainers document the same 16 skippable frame identifiers. This supplied both an interoperability fixture and an ambiguity control. Libarchive 3.8.11 and the 7-Zip SDK supplied current reference points for independent container and stream readback. [Zstandard frame format](https://github.com/facebook/zstd/blob/dev/doc/zstd_compression_format.md) · [LZ4 frame format](https://github.com/lz4/lz4/blob/dev/doc/lz4_Frame_format.md) · [Libarchive 3.8.11](https://github.com/libarchive/libarchive/releases/tag/v3.8.11)

Five follow-up research rounds requested 15 pages. Fourteen passed the crawler's content checks. The GNU tar synopsis returned an access challenge and supplied no evidence. Three recent upstream releases provided versioned comparison points. Restic 0.20.0 describes partial hard-link recovery, 7-Zip 26.06 describes split-file support, and libarchive 3.8.11 provides a versioned upstream reference for reader behavior. These cases narrow the interoperability questions a tester can answer. [Restic release](https://github.com/restic/restic/releases/tag/v0.20.0) · [7-Zip release](https://github.com/ip7z/7zip/releases/tag/26.06) · [Libarchive release](https://github.com/libarchive/libarchive/releases/tag/v3.8.11)

- Use Microsoft's native combo-box, selection and expansion contracts for the overwrite field. Verify that changing the setting leaves the destination alone until Start, that button availability agrees with keyboard behavior before selection, after selection and during a restore, and that closing the popup preserves the selected value. [Combo box](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-supportcomboboxcontroltype) · [Expansion](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-implementingexpandcollapse) · [Element availability](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-automation-element-propids)
- For Saved Settings, prepare a formatted current-generation profile with an opaque large integer and a distinct recovery copy. Apply without edits and compare both files byte for byte. Change one preference and verify the previous exact revision becomes the recovery copy. Attempt a stale Apply and an unsupported schema and confirm both preserve the files. The file transaction is in `src/app/settings_file.cpp`. The OS validates each full JSON document. Escaped member names use that same JSON parser. [Profile transaction](persistence-and-upgrades.md) · [Windows JSON parser](https://learn.microsoft.com/en-us/uwp/api/windows.data.json.jsonobject.tryparse?view=winrt-26100) · [File flushing](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-flushfilebuffers)

1. Select one unfinished user outcome. Locate the shared implementation and its callers. Preserve behavior at the public entry points before consolidating code. For streaming changes, bound working storage and check cancellation, decoder finish and retry using a fixed fixture. Record an allocation or copy reduction as such. [Work package criteria](work-package-criteria.md)
2. For a fresh task, run `python tools/agent_context.py startup`, then request the section for the work at hand. For example, `python tools/agent_context.py outline docs/development/release-implementation-plan.md --match installation` locates just the packaging stage. Keep one canonical procedure and link to it. Compare the selected context size using the same tokenizer, then verify every required instruction and selector case is still reachable. [Context tools](../development-context.md)
3. Develop with one worker on `main` and publish coherent increments there. Record the parent, new commit and test command, including failures and deliberate skips. When correcting a failed run, validate the original comparison range for affected consumers as well as the narrow repair. Keep raw logs, generated archives and machine-specific paths outside version control.
4. For the maintainer's GPU handoff, record source and binary identities, driver, supported architecture and the CPU recovery control. The maintainer runs real-device correctness, failure recovery and any authorized measurements. Keep the experimental Neutron wire extension inactive until its own admission criteria are met. Preserve numeric efforts 1–9 and previously readable archives. [Device work](hip-device-coverage.md) · [Neutron criteria](work-package-criteria.md#n01--integrated-correctness-before-adoption)
5. Assemble the candidate record when the affected code, desktop, distribution, hardware and separately owned acceptance work is complete. List actual commands, platform, result, artifact SHA-256, source commit, omissions and the person who can close each one. The final decision about a tag or publication belongs to the maintainer. [Acceptance criteria](../release.md#acceptance-criteria)
