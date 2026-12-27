# Release implementation plan

The target is the existing FlitzZip 0.8.0 source for Windows 11 x64. A user should be able to make a second backup in the same folder, see what restoring it would replace, and recover the original bytes on another supported PC using its CPU. This plan follows that journey through the CLI, desktop and installed product. Preserve the historical portable ZIP and MSI engineering rehearsals and their exact receipts. They do not authorize a new MSI build, paid prerequisite, package installation or release. The current distribution target is the zero-upfront-fee direct Microsoft Store MSIX route in [section 4a](#4a-current-direct-msix-route). The maintainer owns physical AMD qualification and the decision to release. [Historical candidate scope](../beta-readiness.md) · [Release acceptance](../release.md#acceptance-criteria)

## Qualification record

The status on GitHub records the latest tested source, CPU qualification, package digests and outstanding approvals. A source checkout also carries that record in its root `IMPLEMENTATION_PLAN.md`. The procedures below are available in the installed manual. GitHub-hosted tests run on Windows Server 2022. The interactive procedure below uses Windows 11. GitHub retains development artifacts for seven days. Save the relevant receipts before expiry or rerun their recorded commands at the same source. The earlier archive integration, installer and desktop qualification is available with its original job links and digests. [Current status](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md#current-assessment) · [Hosted CPU runs](https://github.com/strmt7/FlitzZip/actions/workflows/cpu-package-validation.yml?query=branch%3Amain) · [Earlier qualification](https://github.com/strmt7/FlitzZip/blob/37ccd52191fef3c8a22a677daa6b5845fdb16557/docs/development/release-implementation-plan.md#qualification-record)

The separate non-installed compression research does not change the
0.8.0 release format or default policy. Its exact structured and
JSON comparison evidence, native-machine performance gates and
versioned integration handoff are in the
[structured-profile promotion plan](structured-profile-promotion.md).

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
   - Once both archives are readable, move the second file out of reach. Check that Preview and Start both identify the missing path and withhold the entire batch. Put a folder at the missing path and verify that both controls still identify the checked input. Remove the folder, restore the file under its original name and compare both outputs. A folder first admitted as a folder stays outside the archive batch. Check the clipped explanation with the physical pointer over the visible window. The hidden native controller checks field text, accessibility, admission and restored bytes. Repeat through the packaged app, leave the file missing, uncheck its row and verify the explicitly selected subset. For an access error, inject an unavailable metadata result and verify the first affected path follows queue order.
   - The file-attribute query runs on the metadata worker. The UI uses its last completed observation. At execution, the extraction job opens the included paths again. The disabled controls expose the same explanation through MSAA Description and UI Automation HelpText. [Windows file attributes](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfileattributesexw) · [MSAA Description](https://learn.microsoft.com/en-us/windows/win32/winauto/description-property) · [UI Automation HelpText](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.helptextproperty?view=windowsdesktop-10.0)
2. Under **Ask before overwriting**, inspect supported inputs off the window thread. Treat an existing directory as reusable, name the file that would be replaced and report an occupied parent or incompatible type before extraction. Include the source archive's own path and hard-link aliases in the blocked cases. For an input without inventory support, keep the existing occupied-destination confirmation.
3. Route a decision to the window thread. Keep Stop and close responsive during the scan. Verify that dismissing the modal preserves the existing files, focus returns to a usable control and a retry starts with fresh state. Exercise a destination that changes between the scan, the confirmation and the write. The extraction code must repeat its own admission checks.
4. Extend the same information to a browsable contents view. Group members by source and actual batch destination, render only visible rows, support keyboard navigation and expose file kind, declared size and destination state. In a mixed selection, identify the individual input whose contents could not be enumerated. Changing the queue, encoding or destination invalidates prior results.
5. Run the Windows 11 procedure below. Include two colliding archive names in a separate batch check. [Desktop implementation details](archive-workflow-roadmap.md#desktop-inventory-and-restore-preview)

The Queue worker owns the Extract form's member encoding hint. Its display snapshot combines regular file status with bounded format detection for archive candidates. Paint, keyboard focus and the dropdown consult the same batch result. Preview and Start detect again when opening their pinned sources. Keep the queue row type and archive format independent so a folder replacing a checked file still blocks the batch. [Win32 message queues](https://learn.microsoft.com/en-us/windows/win32/winmsg/about-messages-and-message-queues) · [Microsoft guidance on window responsiveness](https://learn.microsoft.com/en-us/windows/win32/win7appqual/preventing-hangs-in-windows-applications)

For desktop coverage, use a USTAR with an ordinary `.zip` suffix and an actual ZIP in the same queue. Require the encoding selector to become available when the renamed TAR is checked, then disable it after the file is replaced at the same path by a ZIP and the cache refreshes. Repeat with a checked archive moved offline and confirm it still blocks Preview and Start. Trace the selected paths during steady paint and focus after metadata arrives. The foreground queries should create no content opens. Preserve the format and payload checks in the resulting restore. [TAR encoding qualification](#3-prove-backup-and-restore-through-public-commands)

Preview and overwrite preflight use one format decision from their pinned inspection source. Exercise a mixed ZIP and Gzip queue with an explicit UTF-8 choice. ZIP should still list its contents, while a readable Gzip stream should report that its inventory is unavailable. Remove the Gzip input after queue admission and require the affected row to report an open error. Verify that the destination stays untouched and that strict CLI inspection retains its diagnostics for unsupported readers and encoding options. [CLI inventory and destination checks](../cli.md)

The encoding selector and overwrite selector share one native combo box provider. The encoding field remains visible and disabled for an ineligible batch. Capture the UI Automation and MSAA descendants of Extract with a checked TAR and a checked ZIP. The original MSAA trace exposed the overwrite field and omitted the encoding field.

1. Reuse the existing combo box role, selection, expansion and focus behavior. Give each field its own stable identity and share layout and current value with the painted control. Keep the existing overwrite, queue and preview identifiers stable across the change.
2. Assert that an eligible TAR exposes **Format default**, **UTF-8** and **Windows ANSI**. Expanding without selecting should preserve the current value. Selecting by keyboard or automation should select the same visible row. Changing the queue to ZIP should make the field unavailable. Test that an open chooser closes when its source becomes ineligible.
3. Exercise the packaged UI through both UI Automation and MSAA before the physical Narrator session. Check expanded bounds at compact and normal sizes, focus when returning from Preview and the absence of source or destination changes during selection. Record announced values on the two physical displays during the interactive procedure. [Win32 combo box contract](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-supportcomboboxcontroltype) · [Selection events](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-implementingselection)

### Automated desktop procedure

Run the packaged recovery scenario from `tools/gui_smoke.ps1`. Its focused implementation is `tools/FlitzZip.GuiSmoke.Restore.psm1`. Start with an Explorer-supplied archive, open and cancel both Queue pickers, uncheck the input and configure Destination. Check that Preview and Start are visible, disabled and outside keyboard focus. Open both overwrite choices through UI Automation and confirm each value through MSAA. Add a TAR named `.zip` through the real file picker and choose all three encoding values. Reopen the chooser, replace the TAR with a ZIP at the same path and verify that both accessibility interfaces report it closed and disabled. Remove that checked ZIP, replace it with a directory and verify both restore actions report the source change. Uncheck the peer and complete the New, File exists, Cancel and Allow cases on the original archive. Compare the restored file, original archive and unrelated sentinel with independently recorded bytes. [UI Automation control patterns](https://learn.microsoft.com/en-us/dotnet/api/system.windows.automation.automationelement.getcurrentpattern?view=windowsdesktop-10.0) · [MSAA object states](https://learn.microsoft.com/en-us/windows/win32/winauto/object-state-constants) · [MSAA values](https://learn.microsoft.com/en-us/windows/win32/winauto/value-property)

The message-window provider tests in `tests/cpp/test_main_window_automation.cpp` verify child identity, absolute expand and collapse requests, selection and stale actions. The real controller tests in `tests/cpp/test_main_window_extraction.cpp` drive the painted controls through Windows accessibility, restore a file and check that Stop permits a clean retry. The 2,048-member case exercises end-of-list navigation, visible bounds and a clipped filename tooltip. Windows 11 Narrator speech and physical mixed-monitor behavior remain interactive checks.

Run the native controls from the repository root with a matching Release build. The focused desktop test accepts the portable GUI executable. Its default FLZIP case uses the CLI next to it. Its CAB case uses Windows Makecab and repeats the same preview, cancellation and overwrite checks. Run it in an interactive session.

```powershell
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_queue_pickers_populate_the_painted_rows'
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_navigation_opens_extract_and_rejects_stale_pages'
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_stop_preserves_destination_and_allows_retry'
& .\build\Release\flitzzip_tests.exe '=main_window_automation_hit_test_agrees_with_fractional_negative_screen_bounds'
& .\build\Release\flitzzip_tests.exe '=main_window_extract_preview_accessible_members_and_actions'
& .\build\Release\flitzzip_tests.exe '=main_window_accessible_overwrite_confirmation_cancel_retry_and_allow'
& .\build\Release\flitzzip_tests.exe '=main_window_restore_automation_root_tracks_views_and_rejects_stale_actions'
& .\build\Release\flitzzip_tests.exe '=queue_metadata_never_offers_a_partial_batch_while_a_checked_archive_is_pending'
& .\build\Release\flitzzip_tests.exe '=queue_metadata_blocks_a_batch_until_missing_or_unavailable_archives_recover_or_are_unchecked'
& .\build\Release\flitzzip_tests.exe '=queue_metadata_withholds_a_former_archive_replaced_by_a_folder'
& .\build\Release\flitzzip_tests.exe '=main_window_extract_missing_checked_archive_blocks_both_actions_until_recovery'
& .\build\Release\flitzzip_tests.exe '=main_window_automation_overwrite_combo_owns_choices_and_orders_absolute_requests'
& .\build\Release\flitzzip_tests.exe '=settings_storage_unchanged_apply_preserves_profile_and_recovery_bytes'
& .\build\Release\flitzzip_tests.exe '=settings_storage_serializes_racing_writers'
& .\build\Release\flitzzip_tests.exe '=local_event_time_uses_historical_windows_zone_rules'
.\tools\gui_smoke.ps1 -Configuration Release -RestorePreviewOnly -ScreenshotPath out/desktop-preview/Queue.png
# Exercise an extracted package from the same source.
.\tools\gui_smoke.ps1 -RestorePreviewOnly -CaptureFittedPages -GuiExecutable $portableGui -ScreenshotPath out/portable-preview/Queue.png
.\tools\gui_smoke.ps1 -RestorePreviewOnly -RestorePreviewFormat Cab -GuiExecutable $portableGui -ScreenshotPath out/portable-preview/Cab-Queue.png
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
4. With Preview open, move the window to a differently scaled monitor positioned left of or above the primary monitor. Select the same member again using Narrator and pointer input. Capture both views and check the same member, the correct destination, readable text and usable keyboard focus. Escape should return to **Preview** on the Extract form. Use the [many-member fixture](#check-scrolling-and-stop-during-destination-review) for the separate scrollbar check.
5. Create a collision and save its hash. Reopen Preview and record the `File exists` announcement for the same member. Return to Extract and activate **Start**. Record the named replacement and initial **Cancel** focus. Run the hash check below once after pressing Enter on **Cancel** and again after retrying with Escape. Record where focus returns each time. Choose **Allow overwrite** on a fresh attempt.

   ```powershell
   [IO.File]::WriteAllText($target, 'Keep these bytes.')
   $existing = (Get-FileHash -LiteralPath $target).Hash
   ```

   ```powershell
   if ((Get-FileHash -LiteralPath $target -ErrorAction Stop).Hash -cne $existing) {
       throw 'Cancelling changed the existing file.'
   }
   ```

6. Change the destination to `$alternate` and verify Preview reports that path and `New`. Restore there, compare the second file with `$expected`, and compare the primary destination's unrelated file and ZIP with `$sentinelHash` and `$archiveHash`.

   ```powershell
   $other = Join-Path $alternate $member
   if ((Get-FileHash -LiteralPath $target).Hash -cne $expected -or
       (Get-FileHash -LiteralPath $other).Hash -cne $expected -or
       (Get-FileHash -LiteralPath $sentinel).Hash -cne $sentinelHash -or
       (Get-FileHash -LiteralPath $archive).Hash -cne $archiveHash) {
       throw 'The restored files, ZIP or unrelated fixture failed the byte comparison.'
   }
   ```

7. Leave the sample ZIP checked and create a directory where its member would be written in a fresh destination. Choose `$blockedDestination` and open Preview. At both display scales, record the archive's `Blocked: 1` count, the member's `Type conflict` state and the destination label. Close Preview and run the directory check. [Destination states](../using-flitzzip.md#extract-an-archive)

   ```powershell
   $blockedDestination = Join-Path $root 'blocked-restore'
   $blockedTarget = Join-Path $blockedDestination $member
   [void][IO.Directory]::CreateDirectory($blockedTarget)
   ```

   ```powershell
   if (-not (Test-Path -LiteralPath $blockedTarget -PathType Container) -or
       @(Get-ChildItem -LiteralPath $blockedTarget -Force -ErrorAction Stop).Count -ne 0) {
       throw 'Preview changed the directory occupying the member path.'
   }
   ```

8. For the Unicode Path ZIP case, set `FLITZZIP_TEST_FIXTURE_EXPORT` to an unused directory in a PowerShell session at the matching source checkout. Run `flitzzip_tests.exe '=zip_unicode_path_extra_field_matches_inventory_and_restore_names'` using its Release path. The test exports the ZIP under `archive` and its checked output under `expected`. Compare the displayed Japanese filename with `inspect --json`, then compare the restored filename and bytes with the export. Include a filename with an emoji when checking the list and details. Record the Windows build and installed fonts if the exact filenames restore but the display uses placeholders. [Windows 11 fonts](https://learn.microsoft.com/en-us/typography/fonts/windows_11_font_list)

#### Check scrolling and Stop during destination review

In the same PowerShell session, create a ZIP with 32,768 short files. The file count gives the destination review work to do, and each filename has an identifiable position in Preview.

```powershell
$reviewCount = 32768
$reviewArchive = Join-Path $root 'destination review.zip'
$reviewDestination = Join-Path $root 'review restore'
$reviewFirst = 'review-00000 & status.txt'
$reviewLast = 'review-{0:D5} & status.txt' -f ($reviewCount - 1)
$reviewTarget = Join-Path $reviewDestination $reviewFirst
[void][IO.Directory]::CreateDirectory($reviewDestination)
[IO.File]::WriteAllText($reviewTarget, 'Keep these review bytes.')
$reviewTargetHash = (Get-FileHash -LiteralPath $reviewTarget -ErrorAction Stop).Hash
Add-Type -AssemblyName System.IO.Compression
$zip = [IO.Compression.ZipFile]::Open($reviewArchive, [IO.Compression.ZipArchiveMode]::Create)
try {
    $bytes = [Text.Encoding]::UTF8.GetBytes('Destination review fixture.')
    $stamp = [DateTimeOffset]::new(2024, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
    for ($i = 0; $i -lt $reviewCount; ++$i) {
        $name = 'review-{0:D5} & status.txt' -f $i
        $entry = $zip.CreateEntry($name, [IO.Compression.CompressionLevel]::NoCompression)
        $entry.LastWriteTime = $stamp
        $stream = $entry.Open()
        try { $stream.Write($bytes, 0, $bytes.Length) }
        finally { $stream.Dispose() }
    }
} finally { $zip.Dispose() }
$reviewArchiveHash = (Get-FileHash -LiteralPath $reviewArchive -ErrorAction Stop).Hash
```

1. Check only `$reviewArchive` in Queue. Choose `$reviewDestination` and **Ask before overwriting**. Open Preview. At both display scales, scroll by pointer, use Home then Down for the first member and End for the last. Confirm `$reviewFirst` reports `File exists`, `$reviewLast` reports `New`, and the member label stays readable. Save a capture from each display.
2. Leave Preview and choose **Start**. Activate **Stop** while progress reads `Checking destination`. Wait for the operation to end and run the byte check below. If the overwrite prompt appears first, cancel it and retry. For a longer review, repeat fixture setup in a fresh `$root` with `$reviewCount = 65536`. Record the Stop attempt as inconclusive if every review finishes before Stop.
3. After a successful Stop, choose **Start** again. Confirm the new overwrite prompt names `$reviewTarget` and gives initial focus to **Cancel**. Cancel it and run the same byte check. Record the observed phases and where focus returned after Stop and Cancel.

```powershell
$reviewEntries = @(Get-ChildItem -LiteralPath $reviewDestination -Force -ErrorAction Stop)
if ($reviewEntries.Count -ne 1 -or $reviewEntries[0].Name -cne $reviewFirst -or
    (Get-FileHash -LiteralPath $reviewTarget -ErrorAction Stop).Hash -cne $reviewTargetHash -or
    (Get-FileHash -LiteralPath $reviewArchive -ErrorAction Stop).Hash -cne $reviewArchiveHash) {
    throw 'Destination review changed the source ZIP or the destination contents.'
}
```

#### Record desktop acceptance

Keep one record with the tested source revision, package and GUI SHA-256, Windows build, display scales, and monitor positions. For each row, record what Narrator spoke, what the app showed, and where focus landed. Attach both display captures and retain the PowerShell results. Record any mismatch with the tested input and action.

| Checkpoint | Evidence to retain |
| --- | --- |
| Queue or Extract with no checked archive | Picker labels, unavailable actions and overwrite choices |
| New member on each monitor | Member name, destination, status and focus after Escape |
| Existing member and both cancel routes | Replacement name, initial focus, unchanged hash and returned focus |
| Explicit Allow and second destination | Recovered hashes, unrelated file hash and source archive hash |
| Blocked member on each monitor | Archive count, member conflict and unchanged directory |
| Unicode Path and emoji | Displayed names, inventory names and restored bytes |
| Many-member Preview on each monitor | First and last names, states, scroll position and captures |
| Stop during destination review and fresh Start | File count, archive hash, progress phase, unchanged destination and retry prompt |

The session passes when the user can distinguish new, existing and blocked members before writing, observed focus stays usable across the display boundary, and the final restore respects the recorded choice when filesystem state changes.

## 3. Prove backup and restore through public commands

**Owner and dependency.** The archive and CLI owners can complete source and hosted CPU work independently of the desktop. Use the operation registry as the capability list. Drive the real CLI on a temporary filesystem with the same fixture manifest for independent comparison. [Format support](../archive-format-support.md) · [CLI reference](../cli.md)

1. Start with one regular file, a nested tree, an empty directory and an unrelated same-name file. Place the existing archive and a hard link to it beneath the source. Back up twice. Independently enumerate the archive after both runs, then compare relative names and extracted bytes with the original manifest. Repeat with the backup path explicitly selected as an input. Record the refusal or exclusion that the public contract promises.
   For large inventories, `inspect --summary --json` returns the complete totals and destination decision without printing every member. A 2,048-entry ZIP produced 205,130 bytes of full JSON and 341 bytes of summary JSON for a missing destination. An occupied last member still returned exit code 1.

2. Set `--verify-after-write`. Interrupt before the replacement is published, compare the old archive's digest, check private outputs are removed, then retry. Exercise an independent reader for plain and wrapped containers and a public decoder for standalone streams. Compare complete archive bytes only where the writer promises determinism.
3. For FLZIP, inspect the version and method inventory, verify on the CPU, extract with the expected source digest and compare all files. Preserve old readable versions. Run `python -B tools/native_wire_interop.py --cli $packagedCli` with 64-bit Python and the packaged libzstd DLL. The tool also inspects a frozen v1 archive and checks its five restored bytes. Exercise a wrong expected digest against an occupied and a missing destination. An eligible overwrite of a regular file must not authorize replacing a directory or the source archive. [Native wire format](../native-flzip-format.md)
4. For compatibility formats, check the boundary described by the registry. Read a DEB as an outer AR container, RPM through its CPIO contents and supported wrapper, and ISO through its declared extents. Distinguish metadata, complete payload reads, available checksums and decoded-byte counts. For a format without a direct verifier, report the existing capability accurately. [Adapter contracts](../compatibility-stream-contracts.md)
5. Re-run the packaged executable against the same manifest. With the source test runner available for independent fixture export, `tools/format_matrix_smoke.ps1 -Configuration Release -CliPath $packagedCli` targets the staged CLI. Record the CLI digest, source test-runner identity and matrix result. Check that the README PowerShell examples work from the documented directory.

6. Recheck identification independently of compression. The Windows matrix in `tools/format_matrix_smoke.ps1` writes an extensionless stream from fixed bytes, verifies its compressed and decoded lengths and compares the restored literal byte. A separate Win64 run used all 16 skippable identifiers, a chain of metadata frames, two suffixed controls and two ambiguous inputs. The previous CLI restored 2 of 19 valid inputs. The repaired CLI restored all 19 with byte-for-byte agreement with libzstd. The two ambiguous inputs returned unknown. The Windows Debug report executed all 17 mapped changed lines in the probe. Where metadata extends beyond the probe, the filename hint still applies. [RFC 8878 §3.1.2](https://www.rfc-editor.org/rfc/rfc8878.html#section-3.1.2) · [LZ4 frame format](https://github.com/lz4/lz4/blob/dev/doc/lz4_Frame_format.md)

7. Exercise cross-platform TAR filenames using a second producer. Write an unmarked USTAR with accented and Japanese names. Repeat across TAR, Gzip, Bzip2, XZ, Lzip and Zstandard. On a Western Windows code page, record the default inventory, check that explicit `system` agrees, then use `utf8` for inventory, verification and extraction. Compare the restored relative names and payload hashes with the producer's manifest. Each progress callback naming a member should use the same UTF-8 path as the inventory. Repeat with a GNU long name, a UTF-8 PAX path and a PAX path with `hdrcharset=BINARY`. Check the desktop's **Format default**, **UTF-8** and reset choices. A pre-existing destination file should be reported under the same name the restore uses. Run the packaged format matrix from its normal nested staging directory. Confirm that a GNU long name makes the absolute export path exceed 260 UTF-16 units and that both the plain and Gzip CLI routes restore the exported bytes. [CLI procedure](../cli.md) · [POSIX.1-2024 pax](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html)

8. Include a 7z archive written with libarchive 3.8.11 and explicit Deflate. Check both the single-file fixture and a mixed tree whose packed payload exceeds 256 KiB. Inventory the paths, verify exact decoded bytes and restore through the public CLI. Compare both filenames and payloads against the independent producer. Repeat with 7-Zip 26.06 at `-m0=Deflate` and `-m0=BCJ -m1=Deflate`, using files with an accented name and encoded headers. Keep the packed and decoded lengths checked independently and confirm the CLI import list stays stable when the shared inflater is linked. [7z compression methods](https://www.7-zip.org/7z.html) · [libarchive writer](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/archive_write_set_format_7zip.c)

9. Create four 7z archives over the same files using `-m0=LZMA2 -ms=on`, `-m0=Deflate -ms=on`, `-m0=PPMd -ms=on` and `-m0=Deflate -ms=off`. Confirm the folder counts with `7zz l -slt`, then trace the bytes returned by input reads during extraction. The solid fixtures should reuse the validated folder across publication. Compare the three restored filenames and payloads, and run the cancellation and retry cases against the same adapter. Record read counts separately from elapsed time. [7z solid compression](https://www.7-zip.org/7z.html) · [SDK folder cache](https://github.com/ip7z/7zip/blob/26.06/C/7zArcIn.c)

   For a multi-folder optimization, start with the CLI's existing `--validate-before-publish` route. Trace the decoder and output writes through the shared directory transaction. A single-pass candidate must finish every folder before merging, preserve an occupied destination when a late folder fails, remove the private tree on cancellation and restore identical bytes on retry. Measure extra staging and filesystem work alongside decoder reads before changing the normal restore path. [Private publication option](../cli.md#commands-and-options)

**Done when** a second backup contains the intended files exactly once, refusing or cancelling an operation preserves prior data, and an independent restore confirms the public result.

## 4. Qualify installation on a disposable Windows host

**Historical MSI engineering rehearsal, not the current Store gate.** The following procedure preserves the earlier installer fixture, supported CMake, Visual Studio and pinned WiX toolchain contracts. Its ZIP and MSI comparisons describe the historical route. They are not a prerequisite to the current direct MSIX lane, and no new paid dependency or MSI execution is authorized by this record. GitHub-hosted Windows jobs run on fresh virtual machines. Retain the logs and results before the VM disappears. [Hosted runners](https://docs.github.com/en/actions/concepts/runners/github-hosted-runners) · [Historical installer rules](../release.md#msi-maintenance-and-updates)

1. Run `tools/test_installer_lifecycle.ps1` for compiled authoring. On the clean disposable runner run `tools/test_installer_lifecycle.ps1 -Full -DisposableMachine`. Exercise initial install, repair, direct and skipped-version upgrades, failed upgrade rollback, downgrade rejection and uninstall using the existing fixture sequence. Record product codes, selected path and the outcome of each transaction. [Major upgrades](https://learn.microsoft.com/en-us/windows/win32/msi/major-upgrades) · [Rollback](https://learn.microsoft.com/en-us/windows/win32/msi/rollback-installation)
2. Check the installed file set and bytes after every transition. Include an obsolete file removed by the new package and an unrelated user-owned sentinel. After uninstall, inspect every declared package path. Include a negative control where a secondary owned file remains even though the CLI executable is gone. Keep the fixture result separate from the result for production payloads.
3. When the source settles, produce the portable ZIP and MSI together through the documented packaging path. Compare each declared executable, DLL, manual and notice with the staging manifest. Compare public version spelling with the executable and filenames, and numeric MSI ordering with the supported upgrade policy. Run the corresponding-source step from the release workflow against the exact candidate commit. Record the inventories and SHA-256 of the portable ZIP, MSI and source ZIP. [Artifact contents](../release.md#release-artifacts) · [Version and settings compatibility](persistence-and-upgrades.md)
4. Start the staged and installed products on a supported Windows machine with no available GPU. Run CPU recovery and inspect the reported capabilities. Verify both registered shortcuts, launch using the actual Start Menu link, remove the owned links and CLI, then verify `/fas` repair and launch again. After uninstall, compare both independent user-file and preference hashes and check the product's links are gone. A user-facing discrepancy reopens the packaging stage. [Distribution procedure](persistence-and-upgrades.md#rehearsing-the-cpu-distribution)

**Historical acceptance:** both actual distributions contain the declared files and the installer passes the transaction matrix on disposable Windows with the logs bound to those exact inputs. This does not qualify the Store package.

## 4a. Current direct MSIX route

1. Keep `FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE` explicit and off by default. Stage A selects the Windows x64 CPU/GUI source graph, disables the legacy wimlib and classic engineering routes, and does not install. The original implementation must establish separately qualified WIM/ESD/SWM capabilities before claiming them in this profile. Preserve the existing engineering paths and the archive version contracts.
2. Qualify the exact Stage B payload from one fresh build: the candidate executable roles, permitted runtime, exact original branding and component notice set, bounded manifest and PE import relation. Keep unresolved external imports, source title, compiler/runtime rights and real loader behavior separate. The [payload plan](../../resources/store/original-store-candidate-payload-plan.json) is a source contract, not an installed package or rights receipt.
3. Use an admitted inbox or already available free toolchain for the direct MSIX path. Verify the resulting private package and independently read its exact manifest and payload. No new paid signing dependency, custom driver, third-party supplier acquisition or historical WiX requirement is admitted by this plan. Keep source identity, complete bytes, rights notices and negative controls bound to each candidate.
4. Require separate successful supported Windows installation, CPU recovery, accessibility, update and user-data preservation checks before retail eligibility. Device and Smart App Control acceptance, source/title and runtime/tool rights, actual Store certification and the paid-feature mechanism are distinct gates. Only the maintainer may decide submission or publication; no package installation or submission is authorized by this section.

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
- Compare a winter and a summer UTC instant in History and in the persistent log. An Eastern-zone Win64 comparison found that both displays printed 07:34 in July for 12:34 UTC. The expected local time was 08:34. Exercise both sides of the spring gap, the repeated autumn hour, disabled daylight saving and the former US March rule. The tests use explicit zone data and leave the machine’s settings alone. [Windows file-time conversion](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-filetimetolocalfiletime) · [Windows dynamic time zones](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex)

1. Select one unfinished user outcome. Locate the shared implementation and its callers. Preserve behavior at the public entry points before consolidating code. For streaming changes, bound working storage and check cancellation, decoder finish and retry using a fixed fixture. Record an allocation or copy reduction as such. [Work package criteria](work-package-criteria.md)
2. For a fresh task, run `python tools/agent_context.py startup`, then request the section for the work at hand. For example, `python tools/agent_context.py outline docs/development/release-implementation-plan.md --match installation` locates just the packaging stage. Keep one canonical procedure and link to it. Compare the selected context size using the same tokenizer, then verify every required instruction and selector case is still reachable. [Context tools](../development-context.md)
3. Develop with one worker on `main` and publish coherent increments there. Record the parent, new commit and test command, including failures and deliberate skips. When correcting a failed run, validate the original comparison range for affected consumers as well as the narrow repair. Keep raw logs, generated archives and machine-specific paths outside version control.
4. For the maintainer's GPU handoff, record source and binary identities, driver, supported architecture and the CPU recovery control. The maintainer runs real-device correctness, failure recovery and any authorized measurements. Keep the experimental Neutron wire extension inactive until its own admission criteria are met. Preserve numeric efforts 1–9 and previously readable archives. [Device work](hip-device-coverage.md) · [Neutron criteria](work-package-criteria.md#n01--integrated-correctness-before-adoption)
5. Assemble the candidate record when the affected code, desktop, distribution, hardware and separately owned acceptance work is complete. List actual commands, platform, result, artifact SHA-256, source commit, omissions and the person who can close each one. The final decision about a tag or publication belongs to the maintainer. [Acceptance criteria](../release.md#acceptance-criteria)
