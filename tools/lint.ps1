param(
    [ValidateSet("Changed", "All", "Off")]
    [string]$CppMode = "Changed",
    [string]$BaseRef = "",
    [string]$HeadRef = "HEAD",
    [switch]$IncludeUntracked,
    [string]$LintVenvPath = ""
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'readme_cover_policy.ps1')
Assert-FlitzZipReadmeCover -RepoRoot $repo
if ([string]::IsNullOrWhiteSpace($LintVenvPath)) {
    $LintVenvPath = Join-Path $repo ".venv-lint"
}
$localModuleRoot = Join-Path $repo ".psmodules"
if (Test-Path -LiteralPath $localModuleRoot) {
    $env:PSModulePath = "$localModuleRoot;$env:PSModulePath"
}

# Purpose: Resolve a linter executable from the repo-local virtual environment before PATH.
# Inputs: `Name` is the command name and `VenvPath` is the local Python virtual environment root.
# Outputs: Returns a concrete executable path when present, otherwise the original command name.
function Resolve-LintToolPath {
    param(
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][string]$VenvPath
    )

    $scripts = Join-Path $VenvPath "Scripts"
    foreach ($candidate in @("$Name.exe", $Name)) {
        $toolPath = Join-Path $scripts $candidate
        if (Test-Path -LiteralPath $toolPath) {
            return $toolPath
        }
    }
    return $Name
}

# Purpose: Invoke a native command and fail when it returns a non-zero exit code.
# Inputs: `FilePath` is the executable, `Arguments` is argv, and `Label` describes the lint step.
# Outputs: Throws on lint failure; otherwise returns normally.
function Invoke-LintCommand {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string[]]$Arguments,
        [Parameter(Mandatory = $true)][string]$Label
    )

    Write-Output "lint step=$Label"
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Label failed with exit code $LASTEXITCODE."
    }
}

# Purpose: Bound exact clang-format argv below the Windows CreateProcessW limit.
# Inputs: One resolved executable path and the complete ordered, unique file selection.
# Outputs: All planned nonempty batches, preserving every file and the two check flags.
function Get-FlitzZipCppFormatBatchPlan {
    param(
        [Parameter(Mandatory = $true)][string]$ExecutablePath,
        [Parameter(Mandatory = $true)][AllowEmptyCollection()][string[]]$Files
    )

    $maxUnits = 24000
    $maxFiles = 128
    $flags = @('--dry-run', '--Werror')
    if ([string]::IsNullOrWhiteSpace($ExecutablePath) -or $ExecutablePath -match '[\x00-\x1f\x7f"]') {
        throw 'Clang-format executable command-line identity is invalid.'
    }
    # Count UTF-16 code units conservatively, including worst-case quoting,
    # backslash duplication, delimiters, executable and terminating NUL.
    [long]$baseUnits = 1 + (2 * [long]$ExecutablePath.Length + 3)
    foreach ($flag in $flags) {
        $baseUnits += 2 * [long]$flag.Length + 3
    }
    if ($baseUnits -gt $maxUnits) { throw 'Clang-format executable and flags exceed the argument budget.' }

    $seen = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $pending = [System.Collections.Generic.List[string]]::new()
    $batches = [System.Collections.Generic.List[object]]::new()
    [long]$units = $baseUnits
    foreach ($pathItem in @($Files)) {
        if ([string]::IsNullOrWhiteSpace($pathItem) -or $pathItem -match '[\x00-\x1f\x7f"]' -or
            $pathItem.StartsWith('-', [StringComparison]::Ordinal) -or
            $pathItem.StartsWith('@', [StringComparison]::Ordinal) -or -not $seen.Add($pathItem)) {
            throw 'Clang-format requires nonempty unique file arguments, not options, response files or control text.'
        }
        [long]$cost = 2 * [long]$pathItem.Length + 3
        if ($baseUnits + $cost -gt $maxUnits) {
            throw 'One clang-format file argument exceeds the command-line budget.'
        }
        if ($pending.Count -eq $maxFiles -or $units + $cost -gt $maxUnits) {
            $batches.Add([pscustomobject]@{
                Arguments = [string[]]($flags + $pending.ToArray())
                Units = $units
            })
            $pending.Clear()
            $units = $baseUnits
        }
        $pending.Add($pathItem)
        $units += $cost
    }
    if ($pending.Count -gt 0) {
        $batches.Add([pscustomobject]@{
            Arguments = [string[]]($flags + $pending.ToArray())
            Units = $units
        })
    }
    return @($batches.ToArray())
}

# Purpose: Decide the exact default-precedence native path from observed primitives.
# Inputs: Command identity, canonical path, configured request and exact hosted context.
# Outputs: Selected executable path or a closed refusal; no filesystem or command access.
function Confirm-FlitzZipCppFormatIdentity {
    param(
        [string]$RequestedPath, [string]$ResolvedPath, [bool]$Application, [bool]$Windows,
        [bool]$CanonicalAbsolute, [bool]$RequestedRooted, [bool]$Hosted, [string]$Actions,
        [string]$RunnerEnvironment, [string]$RunnerOS, [string]$RunnerArch, [string]$PythonLocation
    )

    if (-not $Application) { throw 'COMMAND_TYPE' }
    if ([string]::IsNullOrWhiteSpace($ResolvedPath) -or -not $CanonicalAbsolute -or
        $ResolvedPath -match '[\x00-\x1f\x7f"]' -or
        ($Windows -and -not $ResolvedPath.EndsWith('.exe', [StringComparison]::OrdinalIgnoreCase))) {
        throw 'PATH_IDENTITY'
    }
    $comparison = if ($Windows) { [StringComparison]::OrdinalIgnoreCase } else { [StringComparison]::Ordinal }
    if ($RequestedRooted -and -not [string]::Equals($RequestedPath, $ResolvedPath, $comparison)) {
        throw 'REQUESTED_PATH'
    }
    if ($Hosted) {
        $expectedPython = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
        if (-not $Windows -or $Actions -cne 'true' -or $RunnerEnvironment -cne 'github-hosted' -or
            $RunnerOS -cne 'Windows' -or $RunnerArch -cne 'X64' -or
            -not [StringComparer]::OrdinalIgnoreCase.Equals($PythonLocation, $expectedPython)) {
            throw 'HOSTED_CONTEXT'
        }
        $expected = $expectedPython + '\Scripts\clang-format.exe'
        if (-not [StringComparer]::OrdinalIgnoreCase.Equals($ResolvedPath, $expected)) {
            throw 'HOSTED_PATH'
        }
    }
    return $ResolvedPath
}

# Purpose: Run the complete clang-format dry-run selection with bounded direct native argv.
# Inputs: Existing linter lookup, complete ordered file selection and original step label.
# Outputs: All known 0/1 batches are checked; any finding or unexpected failure fails the step.
function Invoke-FlitzZipCppFormatBatchPlan {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string[]]$Files,
        [Parameter(Mandatory = $true)][string]$Label
    )

    # Use the actual default command-precedence result (not all matching
    # Application paths). A shadowing alias/function cannot be substituted.
    $command = Get-Command -Name $FilePath -ErrorAction Stop
    $application = $command -is [Management.Automation.ApplicationInfo]
    $resolved = if ($application) { [string]$command.Path } else { '' }
    $windows = [Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT
    $comparison = if ($windows) { [StringComparison]::OrdinalIgnoreCase } else { [StringComparison]::Ordinal }
    $canonical = $false
    if (-not [string]::IsNullOrWhiteSpace($resolved) -and [IO.Path]::IsPathRooted($resolved)) {
        $canonical = [string]::Equals($resolved, [IO.Path]::GetFullPath($resolved), $comparison)
    }
    $hosted = $env:GITHUB_ACTIONS -ceq 'true' -or $env:RUNNER_ENVIRONMENT -ceq 'github-hosted'
    $resolved = Confirm-FlitzZipCppFormatIdentity -RequestedPath $FilePath -ResolvedPath $resolved `
        -Application $application -Windows $windows -CanonicalAbsolute $canonical `
        -RequestedRooted ([IO.Path]::IsPathRooted($FilePath)) -Hosted $hosted -Actions $env:GITHUB_ACTIONS `
        -RunnerEnvironment $env:RUNNER_ENVIRONMENT -RunnerOS $env:RUNNER_OS -RunnerArch $env:RUNNER_ARCH `
        -PythonLocation $env:pythonLocation
    if ($hosted) {
        # The hash-locked pip install belongs to this exact setup-python root.
        # Check only the literal expected directories and executable, no fallback.
        $pythonRoot = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
        foreach ($directory in @($pythonRoot, ($pythonRoot + '\Scripts'))) {
            $item = Get-Item -LiteralPath $directory -Force -ErrorAction Stop
            if ($item -isnot [IO.DirectoryInfo] -or
                ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0 -or
                -not [StringComparer]::OrdinalIgnoreCase.Equals($item.FullName, $directory)) {
                throw 'Clang-format hosted directory identity is invalid.'
            }
        }
        $item = Get-Item -LiteralPath $resolved -Force -ErrorAction Stop
        if ($item -isnot [IO.FileInfo] -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0 -or
            -not [StringComparer]::OrdinalIgnoreCase.Equals($item.FullName, $resolved)) {
            throw 'Clang-format hosted executable identity is invalid.'
        }
    }
    # Fully preflight every argument before the first child. A known formatter
    # status 1 reports findings but must not prevent the remaining files being
    # checked. An unexpected exit or launch exception permits no successor.
    $batches = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $resolved -Files $Files)
    if ($batches.Count -eq 0) { throw 'Clang-format received no owned file batch.' }
    $PSNativeCommandUseErrorActionPreference = $false
    $failed = 0
    $number = 0
    Write-Output "lint step=$Label"
    foreach ($batch in $batches) {
        ++$number
        $argv = $batch.Arguments
        Write-Output "lint batch=$number/$($batches.Count) files=$($argv.Count - 2) units=$($batch.Units)"
        & $resolved @argv
        $status = $LASTEXITCODE
        if ($status -isnot [int] -or $status -notin @(0, 1)) {
            throw "$Label failed with unexpected exit code $status."
        }
        if ($status -eq 1) {
            ++$failed
        }
    }
    if ($failed -gt 0) {
        throw "$Label failed with exit code 1 in $failed of $($batches.Count) batches."
    }
}

# Purpose: Return tracked files matching one or more git pathspecs.
# Inputs: `Pathspec` is passed directly to `git ls-files`.
# Outputs: Returns repository-relative file paths using slash separators.
function Get-TrackedLintFile {
    param([Parameter(Mandatory = $true)][string[]]$Pathspec)

    Push-Location $repo
    try {
        return @(& git ls-files -- @Pathspec)
    } finally {
        Pop-Location
    }
}

# Purpose: Return changed files for language lint targeting.
# Inputs: `BaseRef` and `HeadRef` optionally define a git diff range; `IncludeUntracked` adds new local files.
# Outputs: Returns repository-relative file paths using slash separators.
function Get-ChangedLintFile {
    param(
        [string]$BaseRef,
        [string]$HeadRef,
        [switch]$IncludeUntracked
    )

    Push-Location $repo
    try {
        $paths = @()
        if (-not [string]::IsNullOrWhiteSpace($BaseRef)) {
            if ($BaseRef -match '^0{40}$') {
                $paths += & git ls-files
            } else {
                $gitArgs = @("diff", "--name-only", "--diff-filter=ACMRTUX", $BaseRef)
                if (-not [string]::IsNullOrWhiteSpace($HeadRef)) {
                    $gitArgs += $HeadRef
                }
                $paths += & git @gitArgs
            }
        } else {
            $paths += & git diff --name-only --diff-filter=ACMRTUX
            $paths += & git diff --cached --name-only --diff-filter=ACMRTUX
            if ($IncludeUntracked.IsPresent) {
                $paths += & git ls-files --others --exclude-standard
            }
        }
        return @($paths | Sort-Object -Unique)
    } finally {
        Pop-Location
    }
}

# Purpose: Select files whose repository-relative path matches any regular expression.
# Inputs: `Path` is a path list and `Pattern` is one or more anchored regular expressions.
# Outputs: Returns unique matching paths in stable order.
function Select-LintFile {
    param(
        [string[]]$Path,
        [string[]]$Pattern
    )

    $selected = foreach ($pathItem in @($Path)) {
        foreach ($patternItem in @($Pattern)) {
            if ($pathItem -match $patternItem) {
                $pathItem
                break
            }
        }
    }
    return @($selected | Sort-Object -Unique)
}

# Purpose: Detect whether any changed path requires a whole-language lint pass.
# Inputs: `Path` is a changed path list and `Pattern` names linter config files.
# Outputs: Returns true when a config change should expand the lint scope.
function Test-LintConfigChange {
    param(
        [string[]]$Path,
        [string[]]$Pattern
    )

    return @(Select-LintFile -Path $Path -Pattern $Pattern).Count -gt 0
}

# Purpose: Recheck existing consumers when their linter or routing changes.
# Inputs: Repository-relative changed paths, including new files.
# Outputs: True for shared linter installation, version, workflow or routing inputs.
function Test-LintToolchainChange {
    param([string[]]$Path)

    return Test-LintConfigChange -Path $Path -Pattern @(
        '^\.github/requirements/requirements-lint-windows\.(in|txt)$',
        '^\.github/workflows/lint\.yml$',
        '^tools/(bootstrap_lint_env|lint)\.ps1$')
}

# Purpose: Build a lint target set from changed files, or all tracked files when requested.
# Inputs: Changed paths, all-file pathspecs, file patterns, config patterns, and `ForceAll`.
# Outputs: Returns unique targets, retaining new changed files even when the scope expands to all tracked files.
function Get-LintTargetFile {
    param(
        [string[]]$ChangedPath,
        [string[]]$AllPathspec,
        [string[]]$FilePattern,
        [string[]]$ConfigPattern = @(),
        [switch]$ForceAll
    )

    if ($ForceAll.IsPresent -or (Test-LintConfigChange -Path $ChangedPath -Pattern $ConfigPattern)) {
        $targets = @(Get-TrackedLintFile -Pathspec $AllPathspec)
        $targets += @(Select-LintFile -Path $ChangedPath -Pattern $FilePattern)
        return @($targets | Sort-Object -Unique)
    }
    return Select-LintFile -Path $ChangedPath -Pattern $FilePattern
}

# Purpose: Select C/C++ files owned by FlitzZip rather than vendored upstream code.
# Inputs: `Path` contains repository-relative paths.
# Outputs: Returns source, test, fuzz and development-tool C/C++ files suitable for clang-format checks.
function Select-FlitzZipCppLintFile {
    param([string[]]$Path)

    return @($Path | Where-Object {
            # The isolated portable and Win32 source graphs have an exact C++ roster. Foreign spellings never enter it.
            foreach ($graphRole in @(
                    'clean_product_user_root/flzip_clean_cli.cpp',
                    'clean_product_user_root/flzip_clean_cli.hpp',
                    'clean_product_user_root/flzip_clean_cli_contract.cpp',
                    'clean_product_user_root/flzip_user_root_native_adapter_backend.cpp',
                    'clean_product_user_root/flzip_user_root_native_adapter_backend.hpp',
                    'clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp',
                    'clean_product_user_root/flzip_user_root_native_adapter_records.cpp',
                    'clean_product_user_root/flzip_user_root_native_adapter_records.hpp',
                    'clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot.hpp',
                    'clean_product_user_root/flzip_user_root_snapshot_contract.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp',
                    'clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp',
                    'clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp',
                    'clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp',
                    'clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp',
                    'clean_product_user_root/flzip_user_root_source_borrow.cpp',
                    'clean_product_user_root/flzip_user_root_source_borrow.hpp',
                    'clean_product_user_root/flzip_user_root_source_borrow_contract.cpp',
                    'clean_product_user_root/flzip_user_root_win32_records.cpp',
                    'clean_product_user_root/flzip_user_root_win32_records.hpp',
                    'clean_product_user_root/flzip_user_root_win32_records_contract.cpp',
                    'clean_product_user_root/flzip_complete_archive_hash_contract.cpp',
                    'clean_product_user_root/flzip_user_root_output_stage.hpp',
                    'clean_product_user_root/flzip_user_root_output_stage.cpp',
                    'clean_product_user_root/flzip_user_root_output_stage_contract.cpp',
                    'clean_product_user_root/flzip_user_root_source_roster_contract.cpp',
                    'clean_product_user_root/flzip_user_root_create_handoff.cpp',
                    'clean_product_user_root/flzip_user_root_create_handoff.hpp',
                    'clean_product_user_root/flzip_user_root_create_handoff_contract.cpp',
                    'clean_product_user_root/flzip_user_root_join_fixture.hpp',
                    'clean_product_user_root/flzip_user_root_join_records.cpp',
                    'clean_product_user_root/flzip_user_root_join_records.hpp',
                    'clean_product_user_root/flzip_user_root_join_records_contract.cpp',
                    'clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp',
                    'clean_product_user_root/flzip_user_root_archive_reader.cpp',
                    'clean_product_user_root/flzip_user_root_archive_reader.hpp',
                    'clean_product_user_root/flzip_user_root_archive_reader_contract.cpp',
                    'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp',
                    'clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp',
                    'clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp',
                    'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp',
                    'include/flitz/ui/standard_win32_shell_r0.hpp'
                )) {
                if ([StringComparer]::Ordinal.Equals($_, $graphRole)) { return $true }
            }
            # Newer commerce roles use exact ordinal Git spelling, independent of inherited lint patterns.
            foreach ($adapterRole in @('include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
                    'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')) {
                if ([StringComparer]::Ordinal.Equals($_, $adapterRole)) { return $true }
                if ([StringComparer]::OrdinalIgnoreCase.Equals($_, $adapterRole) -or $_ -ieq $adapterRole) {
                    return $false
                }
            }
            $_ -match '^(src|tests|fuzz|tools)/.*\.(c|cc|cpp|h|hpp)$' -or
            $_ -cin @('include/flitz/commerce/store_entitlement_gate.hpp',
                'include/flitz/commerce/store_feature_policy.hpp',
                'include/flitz/commerce/store_provider_owner_model.hpp',
                'clean_product/flzip_raw_core.hpp', 'clean_product/flzip_raw_core.cpp',
                'clean_product/flzip_raw_contract.cpp', 'clean_product/flzip_raw_v3_fixture_restore.hpp',
                'clean_product/flzip_raw_cross_contract.cpp', 'clean_product/flzip_raw_multi.hpp',
                'clean_product/flzip_raw_multi.cpp', 'clean_product/flzip_raw_multi_contract.cpp',
                'clean_product/flzip_raw_extract.hpp', 'clean_product/flzip_raw_extract.cpp',
                'clean_product/flzip_raw_extract_controller.hpp',
                'clean_product/flzip_raw_extract_contract.cpp',
                'clean_product/flzip_raw_extract_native_tree.hpp',
                'clean_product/flzip_raw_extract_native_tree_contract.cpp',
                'clean_product/flzip_raw_extract_win32_directory_records.hpp',
                'clean_product/flzip_raw_extract_win32_directory_records_contract.cpp',
                'clean_product/flzip_raw_extract_win32_transport.hpp',
                'clean_product/flzip_raw_extract_win32_hosted_parent.hpp',
                'clean_product/flzip_raw_extract_win32_hosted_fixture.cpp',
                'clean_product_create/flzip_raw_create.hpp', 'clean_product_create/flzip_raw_create.cpp',
                'clean_product_create/flzip_raw_create_controller.hpp',
                'clean_product_create/flzip_raw_create_contract.cpp',
                'clean_product_create/flzip_raw_create_native_shape.hpp',
                'clean_product_create/flzip_raw_create_native_shape_contract.cpp',
                'clean_product_create/flzip_raw_create_win32_records.hpp',
                'clean_product_create/flzip_raw_create_win32_records_contract.cpp',
                'clean_product_create/flzip_raw_create_win32_owner_policy.hpp',
                'clean_product_create/flzip_raw_create_win32_owner_policy_contract.cpp',
                'clean_product_create/flzip_raw_create_win32_transport.hpp',
                'clean_product_create/flzip_raw_create_win32_transport_compile_contract.cpp',
                'research/clean_archive_compression/flzip_compression_plan.hpp',
                'research/clean_archive_compression/flzip_compression_plan.cpp',
                'research/clean_archive_compression/flzip_compression_plan_contract.cpp',
                'research/clean_archive_compression/flzip_complete_archive.hpp',
                'research/clean_archive_compression/flzip_complete_archive.cpp',
                'research/clean_archive_compression/flzip_complete_archive_contract.cpp',
                'research/clean_raw_fill/flzip_raw_fill.hpp',
                'research/clean_raw_fill/flzip_raw_fill.cpp',
                'research/clean_raw_fill/flzip_raw_fill_contract.cpp',
                'research/clean_archive_transactions/flzip_decoded_roster.hpp',
                'research/clean_archive_transactions/flzip_decoded_roster.cpp',
                'research/clean_archive_transactions/flzip_decoded_roster_contract.cpp',
                'research/clean_archive_transactions/flzip_fill_transactions.hpp',
                'research/clean_archive_transactions/flzip_fill_transactions.cpp',
                'research/clean_archive_transactions/flzip_fill_transactions_contract.cpp',
                'research/common_cpu_block/block_codec_v1.cpp',
                'research/common_cpu_block/block_codec_v1.hpp',
                'research/common_cpu_block/block_codec_v1_fast_nomatch.hpp',
                'research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp',
                'research/common_cpu_block/block_codec_v1_public_consumer.cpp',
                'research/common_cpu_block/block_codec_v1_test_fixtures.hpp',
                'research/common_cpu_block/block_codec_v1_tests.cpp',
                'research/common_cpu_block/block_codec_v1_wire.hpp',
                'research/common_cpu_block/owned_paid_record_lane_v1.cpp',
                'research/common_cpu_block/owned_paid_record_lane_v1.hpp',
                'research/common_cpu_block/test_owned_paid_record_lane_v1.cpp',
                'research/decimal_lane/adaptive_context/adaptive_context_frame.hpp',
                'research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp',
                'research/decimal_lane/adaptive_context/adaptive_context_reference.hpp',
                'research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp',
                'research/decimal_lane/context_rank/context_rank_frame.hpp',
                'research/decimal_lane/context_rank/context_rank_frame_oracle.hpp',
                'research/decimal_lane/context_rank/context_rank_oracle.hpp',
                'research/decimal_lane/context_rank/context_rank_reference.hpp',
                'research/decimal_lane/context_rank/cr_jl_oracle.hpp',
                'research/decimal_lane/context_rank/cr_jl_reference.hpp',
                'research/decimal_lane/context_rank/cr_jl_types.hpp',
                'research/decimal_lane/context_rank/cr_joint_literal_frame.hpp',
                'research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp',
                'research/decimal_lane/context_rank/cr_joint_residual_frame.hpp',
                'research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp',
                'research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp',
                'research/decimal_lane/context_rank/cr_joint_residual_reference.hpp',
                'research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp',
                'research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp',
                'research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp',
                'research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp',
                'research/decimal_lane/context_rank/cr_joint_tail_frame.hpp',
                'research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp',
                'research/decimal_lane/context_rank/cr_jt_oracle.hpp',
                'research/decimal_lane/context_rank/cr_jt_reference.hpp',
                'research/decimal_lane/context_rank/cr_jt_types.hpp',
                'research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp',
                'research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp',
                'research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp')
        } | Sort-Object -Unique)
}

# Purpose: Reject PowerShell grammar errors before linting or running a script.
# Inputs: Path identifies one owned script/module. Outputs: Throws with parser diagnostics; never executes its contents.
function Assert-PowerShellSyntax {
    param([Parameter(Mandatory = $true)][string]$Path)

    $tokens = $null
    $parseErrors = $null
    $null = [Management.Automation.Language.Parser]::ParseFile($Path, [ref]$tokens, [ref]$parseErrors)
    if ($parseErrors.Count -gt 0) {
        $parseErrors | ForEach-Object { Write-Output $_.ToString() }
        throw "PowerShell syntax errors in ${Path}: $($parseErrors.Count)."
    }
}

# Purpose: Parse PowerShell and run PSScriptAnalyzer, failing on either error class.
# Inputs: `Path` contains PowerShell script/module files to inspect.
# Outputs: Throws when syntax parsing or PSScriptAnalyzer returns findings.
function Invoke-PowerShellLint {
    param([Parameter(Mandatory = $true)][string[]]$Path)

    Write-Output "lint step=powershell-psscriptanalyzer"
    Import-Module PSScriptAnalyzer -ErrorAction Stop
    $findings = foreach ($scriptPath in @($Path)) {
        Assert-PowerShellSyntax -Path $scriptPath
        Invoke-ScriptAnalyzer -Path $scriptPath -Severity Error, Warning
    }
    if ($findings.Count -gt 0) {
        $findings | Format-Table -AutoSize | Out-String | Write-Output
        throw "powershell-psscriptanalyzer found $($findings.Count) issue(s)."
    }
}

Push-Location $repo
try {
    $changedFiles = Get-ChangedLintFile -BaseRef $BaseRef -HeadRef $HeadRef -IncludeUntracked:$IncludeUntracked
    $lintAll = $CppMode -eq "All" -or (Test-LintToolchainChange -Path $changedFiles)

    $pythonFiles = Get-LintTargetFile `
        -ChangedPath $changedFiles `
        -AllPathspec @(".github/openvas/*.py", "mcp/*.py", "tools/*.py") `
        -FilePattern @("^(\.github/openvas|mcp|tools)/.*\.py$") `
        -ConfigPattern @("^\.ruff\.toml$") `
        -ForceAll:$lintAll
    if ($pythonFiles.Count -gt 0) {
        Invoke-LintCommand -FilePath (Resolve-LintToolPath -Name "ruff" -VenvPath $LintVenvPath) -Arguments (@("check") + $pythonFiles) -Label "python-ruff-check"
        Invoke-LintCommand -FilePath (Resolve-LintToolPath -Name "ruff" -VenvPath $LintVenvPath) -Arguments (@("format", "--check") + $pythonFiles) -Label "python-ruff-format"
        if (@($pythonFiles | Where-Object { $_ -in @("tools/cocoindex_agent_search.py", "tools/test_cocoindex_agent_search.py") }).Count -gt 0) {
            Invoke-LintCommand -FilePath "py" -Arguments @("-3", "-m", "unittest", "tools.test_cocoindex_agent_search") -Label "cocoindex-wrapper-tests"
        }
    } else {
        Write-Output "lint step=python-ruff skipped=no-python-files"
    }

    $powershellFiles = Get-LintTargetFile `
        -ChangedPath $changedFiles `
        -AllPathspec @("tools/*.ps1", "tools/*.psm1") `
        -FilePattern @("^tools/.*\.(ps1|psm1)$") `
        -ForceAll:$lintAll
    if ($powershellFiles.Count -gt 0) {
        Invoke-PowerShellLint -Path $powershellFiles
    } else {
        Write-Output "lint step=powershell-psscriptanalyzer skipped=no-powershell-files"
    }

    $yamlFiles = Get-LintTargetFile `
        -ChangedPath $changedFiles `
        -AllPathspec @(".github/*.yml", ".github/*.yaml", ".github/**/*.yml", ".github/**/*.yaml") `
        -FilePattern @("^\.github/.*\.ya?ml$") `
        -ConfigPattern @("^\.yamllint$") `
        -ForceAll:$lintAll
    if ($yamlFiles.Count -gt 0) {
        Invoke-LintCommand -FilePath (Resolve-LintToolPath -Name "yamllint" -VenvPath $LintVenvPath) -Arguments (@("-c", ".yamllint") + $yamlFiles) -Label "yaml-yamllint"
    } else {
        Write-Output "lint step=yaml-yamllint skipped=no-yaml-files"
    }

    $markdownFiles = Get-LintTargetFile `
        -ChangedPath $changedFiles `
        -AllPathspec @("*.md", ":(exclude)third_party/**") `
        -FilePattern @("^(?!third_party/).*\.md$") `
        -ConfigPattern @("^\.pymarkdown\.json$") `
        -ForceAll:$lintAll
    if ($markdownFiles.Count -gt 0) {
        Invoke-LintCommand -FilePath (Resolve-LintToolPath -Name "pymarkdown" -VenvPath $LintVenvPath) -Arguments (@("--config", ".pymarkdown.json", "scan") + $markdownFiles) -Label "markdown-pymarkdown"
    } else {
        Write-Output "lint step=markdown-pymarkdown skipped=no-markdown-files"
    }

    $cmakeFiles = Get-LintTargetFile `
        -ChangedPath $changedFiles `
        -AllPathspec @("*CMakeLists.txt", "*.cmake", ":(exclude)third_party/**") `
        -FilePattern @("^(?!third_party/)(?:.*/)?CMakeLists\.txt$", "^(?!third_party/).*\.cmake$") `
        -ForceAll:$lintAll
    if ($cmakeFiles.Count -gt 0) {
        Invoke-LintCommand -FilePath (Resolve-LintToolPath -Name "cmake-lint" -VenvPath $LintVenvPath) -Arguments $cmakeFiles -Label "cmake-lint"
    } else {
        Write-Output "lint step=cmake-lint skipped=no-cmake-files"
    }

    if ($CppMode -ne "Off") {
        $cppFiles = if ($lintAll) {
            $allCppFiles = @(Get-TrackedLintFile -Pathspec @("src/*", "tests/*", "fuzz/*", "tools/*",
                "include/flitz/commerce/store_entitlement_gate.hpp",
                "include/flitz/commerce/store_feature_policy.hpp",
                "include/flitz/commerce/store_provider_owner_model.hpp",
                "include/flitz/commerce/store_entitlement_adapter_r0.hpp",
                "include/flitz/commerce/store_product_operation_policy_r0.hpp",
                "clean_product/flzip_raw_core.hpp", "clean_product/flzip_raw_core.cpp",
                "clean_product/flzip_raw_contract.cpp", "clean_product/flzip_raw_v3_fixture_restore.hpp",
                "clean_product/flzip_raw_cross_contract.cpp", "clean_product/flzip_raw_multi.hpp",
                "clean_product/flzip_raw_multi.cpp", "clean_product/flzip_raw_multi_contract.cpp",
                "clean_product/flzip_raw_extract.hpp", "clean_product/flzip_raw_extract.cpp",
                "clean_product/flzip_raw_extract_controller.hpp",
                "clean_product/flzip_raw_extract_contract.cpp",
                "clean_product/flzip_raw_extract_native_tree.hpp",
                "clean_product/flzip_raw_extract_native_tree_contract.cpp",
                "clean_product/flzip_raw_extract_win32_directory_records.hpp",
                "clean_product/flzip_raw_extract_win32_directory_records_contract.cpp",
                "clean_product/flzip_raw_extract_win32_transport.hpp",
                "clean_product/flzip_raw_extract_win32_hosted_parent.hpp",
                "clean_product/flzip_raw_extract_win32_hosted_fixture.cpp",
                "clean_product_create/flzip_raw_create.hpp", "clean_product_create/flzip_raw_create.cpp",
                "clean_product_create/flzip_raw_create_controller.hpp",
                "clean_product_create/flzip_raw_create_contract.cpp",
                "clean_product_create/flzip_raw_create_native_shape.hpp",
                "clean_product_create/flzip_raw_create_native_shape_contract.cpp",
                "clean_product_create/flzip_raw_create_win32_records.hpp",
                "clean_product_create/flzip_raw_create_win32_records_contract.cpp",
                "clean_product_create/flzip_raw_create_win32_owner_policy.hpp",
                "clean_product_create/flzip_raw_create_win32_owner_policy_contract.cpp",
                "clean_product_create/flzip_raw_create_win32_transport.hpp",
                "clean_product_create/flzip_raw_create_win32_transport_compile_contract.cpp",
                "research/clean_archive_compression/flzip_compression_plan.hpp",
                "research/clean_archive_compression/flzip_compression_plan.cpp",
                "research/clean_archive_compression/flzip_compression_plan_contract.cpp",
                "research/clean_archive_compression/flzip_complete_archive.hpp",
                "research/clean_archive_compression/flzip_complete_archive.cpp",
                "research/clean_archive_compression/flzip_complete_archive_contract.cpp",
                "research/clean_raw_fill/flzip_raw_fill.hpp",
                "research/clean_raw_fill/flzip_raw_fill.cpp",
                "research/clean_raw_fill/flzip_raw_fill_contract.cpp",
                "research/clean_archive_transactions/flzip_decoded_roster.hpp",
                "research/clean_archive_transactions/flzip_decoded_roster.cpp",
                "research/clean_archive_transactions/flzip_decoded_roster_contract.cpp",
                "research/clean_archive_transactions/flzip_fill_transactions.hpp",
                "research/clean_archive_transactions/flzip_fill_transactions.cpp",
                "research/clean_archive_transactions/flzip_fill_transactions_contract.cpp",
                "research/common_cpu_block/block_codec_v1.cpp",
                "research/common_cpu_block/block_codec_v1.hpp",
                "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp",
                "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp",
                "research/common_cpu_block/block_codec_v1_public_consumer.cpp",
                "research/common_cpu_block/block_codec_v1_test_fixtures.hpp",
                "research/common_cpu_block/block_codec_v1_tests.cpp",
                "research/common_cpu_block/block_codec_v1_wire.hpp",
                "research/common_cpu_block/owned_paid_record_lane_v1.cpp",
                "research/common_cpu_block/owned_paid_record_lane_v1.hpp",
                "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp",
                "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp",
                "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp",
                "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp",
                "research/decimal_lane/context_rank/context_rank_frame.hpp",
                "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp",
                "research/decimal_lane/context_rank/context_rank_oracle.hpp",
                "research/decimal_lane/context_rank/context_rank_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jl_reference.hpp",
                "research/decimal_lane/context_rank/cr_jl_types.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp",
                "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp",
                "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jt_oracle.hpp",
                "research/decimal_lane/context_rank/cr_jt_reference.hpp",
                "research/decimal_lane/context_rank/cr_jt_types.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp",
                "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp",
                "clean_product_user_root/flzip_clean_cli.cpp",
                "clean_product_user_root/flzip_clean_cli.hpp",
                "clean_product_user_root/flzip_clean_cli_contract.cpp",
                "clean_product_user_root/flzip_user_root_native_adapter_backend.cpp",
                "clean_product_user_root/flzip_user_root_native_adapter_backend.hpp",
                "clean_product_user_root/flzip_user_root_native_adapter_backend_contract.cpp",
                "clean_product_user_root/flzip_user_root_native_adapter_records.cpp",
                "clean_product_user_root/flzip_user_root_native_adapter_records.hpp",
                "clean_product_user_root/flzip_user_root_native_adapter_records_contract.cpp",
                "clean_product_user_root/flzip_user_root_snapshot.cpp",
                "clean_product_user_root/flzip_user_root_snapshot.hpp",
                "clean_product_user_root/flzip_user_root_snapshot_contract.cpp",
                "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.cpp",
                "clean_product_user_root/flzip_user_root_snapshot_lexical_fixture.hpp",
                "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.cpp",
                "clean_product_user_root/flzip_user_root_snapshot_plan_fixture.hpp",
                "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.cpp",
                "clean_product_user_root/flzip_user_root_snapshot_positive_fixture.hpp",
                "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.cpp",
                "clean_product_user_root/flzip_user_root_snapshot_trace_fixture.hpp",
                "clean_product_user_root/flzip_user_root_source_borrow.cpp",
                "clean_product_user_root/flzip_user_root_source_borrow.hpp",
                "clean_product_user_root/flzip_user_root_source_borrow_contract.cpp",
                "clean_product_user_root/flzip_user_root_win32_records.cpp",
                "clean_product_user_root/flzip_user_root_win32_records.hpp",
                "clean_product_user_root/flzip_user_root_win32_records_contract.cpp",
                "clean_product_user_root/flzip_complete_archive_hash_contract.cpp",
                "clean_product_user_root/flzip_user_root_output_stage.hpp",
                "clean_product_user_root/flzip_user_root_output_stage.cpp",
                "clean_product_user_root/flzip_user_root_output_stage_contract.cpp",
                "clean_product_user_root/flzip_user_root_source_roster_contract.cpp",
                "clean_product_user_root/flzip_user_root_create_handoff.cpp",
                "clean_product_user_root/flzip_user_root_create_handoff.hpp",
                "clean_product_user_root/flzip_user_root_create_handoff_contract.cpp",
                "clean_product_user_root/flzip_user_root_join_fixture.hpp",
                "clean_product_user_root/flzip_user_root_join_records.cpp",
                "clean_product_user_root/flzip_user_root_join_records.hpp",
                "clean_product_user_root/flzip_user_root_join_records_contract.cpp",
                "clean_product_user_root/flzip_user_root_archive_read_profile_contract.cpp",
                "clean_product_user_root/flzip_user_root_archive_reader.cpp",
                "clean_product_user_root/flzip_user_root_archive_reader.hpp",
                "clean_product_user_root/flzip_user_root_archive_reader_contract.cpp",
                "clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp",
                "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp",
                "clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp",
                "clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp",
                "include/flitz/ui/standard_win32_shell_r0.hpp")) + $changedFiles
            Select-FlitzZipCppLintFile -Path $allCppFiles
        } else {
            Select-FlitzZipCppLintFile -Path $changedFiles
        }
        if ($cppFiles.Count -gt 0) {
            Invoke-FlitzZipCppFormatBatchPlan -FilePath (Resolve-LintToolPath -Name "clang-format" -VenvPath $LintVenvPath) `
                -Files $cppFiles -Label "cpp-clang-format-$CppMode"
        } else {
            Write-Output "lint step=cpp-clang-format-$CppMode skipped=no-owned-cpp-files"
        }
    }
} finally {
    Pop-Location
}
