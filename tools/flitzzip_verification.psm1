$Script:FlitzZipVerificationRepoRoot = Split-Path -Parent $PSScriptRoot
$Script:FlitzZipReviewEvidencePattern = '^docs/(?:(?:history/security/)?security-(?:nltk-ssrf-fixture|crawl4ai-public-(?:proxy|test))-review-[0-9-]+|security-reviews/[^/]+)\.md$'
$Script:FlitzZipAgentToolPattern = '^tools/(?:(?:agent_context|test_agent_context|atomic_file|test_atomic_file|cocoindex_agent_search|test_cocoindex_agent_search)\.py|requirements/(?:requirements-)?cocoindex-code\.(?:in|txt))$'
$Script:FlitzZipCommerceControlPattern = '^(include/flitz/commerce/(?:store_entitlement_gate|store_feature_policy|store_provider_owner_model)\.hpp|tests/(?:store_entitlement_gate|store_feature_policy|store_provider_owner_model)_tests\.cpp|tests/commerce/CMakeLists\.txt|(?-i:include/flitz/commerce/store_entitlement_adapter_r0\.hpp|tests/store_entitlement_adapter_r0_tests\.cpp|include/flitz/commerce/store_product_operation_policy_r0\.hpp|tests/store_product_operation_policy_r0_tests\.cpp))$'
$Script:FlitzZipCommerceAdapterPaths = @('include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
    'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')
$Script:FlitzZipCleanRawSeedPattern = '^(?-i:(?:clean_product/(?:CMakeLists\.txt|flzip_raw_core\.(?:hpp|cpp)|flzip_raw_contract\.cpp|flzip_raw_v3_fixture_restore\.hpp|flzip_raw_cross_contract\.cpp|flzip_raw_multi\.(?:hpp|cpp)|flzip_raw_multi_contract\.cpp|flzip_raw_extract\.(?:hpp|cpp)|flzip_raw_extract_controller\.hpp|flzip_raw_extract_contract\.cpp|flzip_raw_extract_native_tree\.hpp|flzip_raw_extract_native_tree_contract\.cpp|flzip_raw_extract_win32_directory_records\.hpp|flzip_raw_extract_win32_directory_records_contract\.cpp|flzip_raw_extract_win32_transport\.hpp|flzip_raw_extract_win32_hosted_parent\.hpp|flzip_raw_extract_win32_hosted_fixture\.cpp|README\.md)|clean_product_create/(?:CMakeLists\.txt|README\.md|flzip_raw_create\.(?:hpp|cpp)|flzip_raw_create_controller\.hpp|flzip_raw_create_contract\.cpp|flzip_raw_create_native_shape(?:\.hpp|_contract\.cpp)|flzip_raw_create_win32_(?:records(?:\.hpp|_contract\.cpp)|owner_policy(?:\.hpp|_contract\.cpp)|transport(?:\.hpp|_compile_contract\.cpp)))|research/clean_archive_compression/(?:CMakeLists\.txt|README\.md|flzip_compression_plan\.(?:hpp|cpp)|flzip_compression_plan_contract\.cpp|flzip_complete_archive\.(?:hpp|cpp)|flzip_complete_archive_contract\.cpp)|research/clean_raw_fill/(?:CMakeLists\.txt|README\.md|flzip_raw_fill\.(?:hpp|cpp)|flzip_raw_fill_contract\.cpp)|research/clean_archive_transactions/(?:CMakeLists\.txt|README\.md|flzip_decoded_roster\.(?:hpp|cpp)|flzip_decoded_roster_contract\.cpp|flzip_fill_transactions\.(?:hpp|cpp)|flzip_fill_transactions_contract\.cpp)))$'
$Script:FlitzZipSharedCpuBlockPattern = '^(?-i:(?:research/common_cpu_block/(?:CMakeLists\.txt|README\.md|block_codec_v1\.cpp|block_codec_v1\.hpp|block_codec_v1_fast_nomatch\.hpp|block_codec_v1_fast_nomatch_tests\.cpp|block_codec_v1_public_consumer\.cpp|block_codec_v1_test_fixtures\.hpp|block_codec_v1_tests\.cpp|block_codec_v1_wire\.hpp|owned_paid_record_lane_v1\.(?:cpp|hpp)|test_owned_paid_record_lane_v1\.cpp)|research/decimal_lane/adaptive_context/(?:adaptive_context_frame\.hpp|adaptive_context_oracle\.hpp|adaptive_context_reference\.hpp|phrase_dependency_profile\.hpp)|research/decimal_lane/context_rank/(?:context_rank_frame\.hpp|context_rank_frame_oracle\.hpp|context_rank_oracle\.hpp|context_rank_reference\.hpp|cr_jl_oracle\.hpp|cr_jl_reference\.hpp|cr_jl_types\.hpp|cr_joint_literal_frame\.hpp|cr_joint_literal_frame_oracle\.hpp|cr_joint_residual_frame\.hpp|cr_joint_residual_frame_oracle\.hpp|cr_joint_residual_oracle\.hpp|cr_joint_residual_reference\.hpp|cr_joint_schedule_frame\.hpp|cr_joint_schedule_frame_oracle\.hpp|cr_joint_schedule_oracle\.hpp|cr_joint_schedule_reference\.hpp|cr_joint_tail_frame\.hpp|cr_joint_tail_frame_oracle\.hpp|cr_jt_oracle\.hpp|cr_jt_reference\.hpp|cr_jt_types\.hpp)|research/private_app_cpu/owned_clean_phrase/(?:owned_phrase_primitives\.hpp|owned_v2_sha256\.hpp|owned_wire_primitives\.hpp)))$'
$Script:FlitzZipCleanUserRootPaths = @(
    'clean_product_user_root/CMakeLists.txt',
    'clean_product_user_root/README.md',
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
    'tools/test_clean_user_root_graph_contract.py'
)
$Script:FlitzZipCleanUserRootPattern = '\A(?-i:' + (($Script:FlitzZipCleanUserRootPaths | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')\z'
$Script:FlitzZipWin32ReadOnlyPaths = @(
    'clean_product_user_root_win32/CMakeLists.txt',
    'clean_product_user_root_win32/README.md',
    'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp',
    'clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp',
    'clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp',
    'tools/test_clean_win32_readonly_graph_contract.py',
    'clean_product_user_root_win32_gui/CMakeLists.txt',
    'clean_product_user_root_win32_gui/README.md',
    'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp',
    'include/flitz/ui/standard_win32_shell_r0.hpp'
)
$Script:FlitzZipWin32ReadOnlyPattern = '\A(?-i:' + (($Script:FlitzZipWin32ReadOnlyPaths | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')\z'
$Script:FlitzZipWin32ReadOnlySharedPaths = @(
    'clean_product/flzip_raw_multi.cpp',
    'clean_product/flzip_raw_multi.hpp',
    'clean_product_user_root/flzip_clean_cli.cpp',
    'clean_product_user_root/flzip_clean_cli.hpp',
    'clean_product_user_root/flzip_user_root_archive_reader.cpp',
    'clean_product_user_root/flzip_user_root_archive_reader.hpp',
    'clean_product_user_root/flzip_user_root_native_adapter_backend.hpp',
    'clean_product_user_root/flzip_user_root_native_adapter_records.cpp',
    'clean_product_user_root/flzip_user_root_native_adapter_records.hpp',
    'clean_product_user_root/flzip_user_root_snapshot.cpp',
    'clean_product_user_root/flzip_user_root_snapshot.hpp',
    'clean_product_user_root/flzip_user_root_win32_records.cpp',
    'clean_product_user_root/flzip_user_root_win32_records.hpp',
    'include/flitz/commerce/store_entitlement_adapter_r0.hpp',
    'include/flitz/commerce/store_entitlement_gate.hpp',
    'include/flitz/commerce/store_product_operation_policy_r0.hpp'
)
$Script:FlitzZipWin32ReadOnlySharedPattern = '\A(?-i:' + (($Script:FlitzZipWin32ReadOnlySharedPaths | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')\z'
$Script:FlitzZipPrivateWheelPattern = '^tools/(?:flitz_semgrep_private_wheel_body_(?:child|parent)|(?:test_)?flitz_semgrep_private_wheel_(?:inventory|stock)|(?:test_)?flitz_private_held_source_loader)\.py$'
. (Join-Path $PSScriptRoot 'local_resources.ps1')
. (Join-Path $PSScriptRoot 'native_test_selection.ps1')
. (Join-Path $PSScriptRoot 'native_ci.ps1')

# Purpose: Convert a path to the repository-relative slash form used by the verification classifier.
# Inputs: `Path` may be absolute, relative, slash-separated, or backslash-separated.
# Outputs: Returns a normalized relative path string.
function ConvertTo-FlitzZipRelativePath {
    param([Parameter(Mandatory = $true)][string]$Path)

    $trimmed = $Path.Trim()
    if ([string]::IsNullOrWhiteSpace($trimmed)) {
        return ""
    }
    $normalized = $trimmed -replace "\\", "/"
    $repo = ($Script:FlitzZipVerificationRepoRoot -replace "\\", "/").TrimEnd("/")
    if ([System.IO.Path]::IsPathRooted($trimmed)) {
        $full = ([System.IO.Path]::GetFullPath($trimmed) -replace "\\", "/")
        if ($full.StartsWith($repo + "/", [System.StringComparison]::OrdinalIgnoreCase)) {
            $normalized = $full.Substring($repo.Length + 1)
        } else {
            $normalized = $full
        }
    }
    while ($normalized.StartsWith("./", [System.StringComparison]::Ordinal)) {
        $normalized = $normalized.Substring(2)
    }
    return $normalized.Trim("/")
}

# Purpose: Preserve reviewed exact adapter and product-operation paths and refuse spelling aliases without recasting older roles.
# Inputs: A normalized path and optional exact-only mode. Outputs: membership in the exact or refusal-only family.
function Test-FlitzZipCommerceAdapterPathFamily {
    param([string]$Path, [switch]$ExactOnly)
    foreach ($exact in $Script:FlitzZipCommerceAdapterPaths) {
        if ([StringComparer]::Ordinal.Equals($Path, $exact)) { return $true }
        # The inherited linguistic comparison is used only to detect foreign aliases, never to admit one.
        if (-not $ExactOnly.IsPresent -and
            ([StringComparer]::OrdinalIgnoreCase.Equals($Path, $exact) -or $Path -ieq $exact)) { return $true }
    }
    return $false
}

# Exact optional graph roles; linguistic/case comparisons only detect a foreign spelling to refuse.
function Test-FlitzZipCleanUserRootPathFamily {
    param([string]$Path, [switch]$ExactOnly)

    foreach ($exact in $Script:FlitzZipCleanUserRootPaths) {
        if ([StringComparer]::Ordinal.Equals($Path, $exact)) { return $true }
        if (-not $ExactOnly.IsPresent -and
            ([StringComparer]::OrdinalIgnoreCase.Equals($Path, $exact) -or $Path -ieq $exact)) { return $true }
    }
    if ($ExactOnly.IsPresent) { return $false }
    $slash = $Path.IndexOf('/')
    $root = if ($slash -ge 0) { $Path.Substring(0, $slash) } else { $Path }
    return ([StringComparer]::OrdinalIgnoreCase.Equals($root, 'clean_product_user_root') -or
        $root -ieq 'clean_product_user_root')
}

# Distinct exact optional Win32 read-only source graph; foreign spellings are refusal-only.
function Test-FlitzZipWin32ReadOnlyPathFamily {
    param([string]$Path, [switch]$ExactOnly)

    foreach ($exact in $Script:FlitzZipWin32ReadOnlyPaths) {
        if ([StringComparer]::Ordinal.Equals($Path, $exact)) { return $true }
        if (-not $ExactOnly.IsPresent -and
            ([StringComparer]::OrdinalIgnoreCase.Equals($Path, $exact) -or $Path -ieq $exact)) { return $true }
    }
    if ($ExactOnly.IsPresent) { return $false }
    $slash = $Path.IndexOf('/')
    $root = if ($slash -ge 0) { $Path.Substring(0, $slash) } else { $Path }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($root, 'clean_product_user_root_win32') -or
        $root -ieq 'clean_product_user_root_win32' -or
        [StringComparer]::OrdinalIgnoreCase.Equals($root, 'clean_product_user_root_win32_gui') -or
        $root -ieq 'clean_product_user_root_win32_gui') { return $true }
    # The new GUI header directory is a closed refusal-only family; exact
    # positive admission remains the literal roster above.
    $parts = $Path.Split('/')
    return ($parts.Count -ge 3 -and
        ([StringComparer]::OrdinalIgnoreCase.Equals($parts[0], 'include') -or $parts[0] -ieq 'include') -and
        ([StringComparer]::OrdinalIgnoreCase.Equals($parts[1], 'flitz') -or $parts[1] -ieq 'flitz') -and
        ([StringComparer]::OrdinalIgnoreCase.Equals($parts[2], 'ui') -or $parts[2] -ieq 'ui'))
}

# Purpose: Return a stable unique path list from arbitrary path text.
# Inputs: `Path` contains raw path strings that may include empty values or duplicates.
# Outputs: Returns sorted repository-relative path strings.
function Select-FlitzZipUniquePath {
    param([string[]]$Path)

    $set = New-Object "System.Collections.Generic.HashSet[string]" ([System.StringComparer]::OrdinalIgnoreCase)
    # The reviewed clean/shared namespaces and two new adapter paths retain foreign case variants.
    $cleanSet = New-Object "System.Collections.Generic.HashSet[string]" ([System.StringComparer]::Ordinal)
    foreach ($item in @($Path)) {
        if ([string]::IsNullOrWhiteSpace($item)) {
            continue
        }
        $relative = ConvertTo-FlitzZipRelativePath -Path $item
        if (-not [string]::IsNullOrWhiteSpace($relative)) {
            if ((Test-FlitzZipCleanUserRootPathFamily -Path $relative) -or
                (Test-FlitzZipWin32ReadOnlyPathFamily -Path $relative)) {
                # Normalized graph paths may not hide changed Git spelling at their edges.
                if (-not [StringComparer]::Ordinal.Equals($item, $item.Trim()) -or
                    ($item -replace '\\', '/').EndsWith('/', [StringComparison]::Ordinal)) {
                    throw 'Unexpected clean user-root path representation.'
                }
                if ([IO.Path]::IsPathRooted($item)) {
                    $resolved = ([IO.Path]::GetFullPath($item) -replace '\\', '/')
                    $repoRoot = ($Script:FlitzZipVerificationRepoRoot -replace '\\', '/').TrimEnd('/')
                    if (-not $resolved.StartsWith($repoRoot + '/', [StringComparison]::OrdinalIgnoreCase)) {
                        throw 'Clean user-root path is outside the repository.'
                    }
                }
            }
            if ($relative -match '^(?i:clean_product(?:_create)?|research)(?:/|$)' -or
                (Test-FlitzZipCommerceAdapterPathFamily -Path $relative) -or
                (Test-FlitzZipCleanUserRootPathFamily -Path $relative) -or
                (Test-FlitzZipWin32ReadOnlyPathFamily -Path $relative)) {
                [void]$cleanSet.Add($relative)
            } else {
                [void]$set.Add($relative)
            }
        }
    }
    $combined = @($set | ForEach-Object { $_ }) + @($cleanSet | ForEach-Object { $_ })
    return @($combined | Sort-Object)
}

# Purpose: Resolve changed paths from explicit input or git diff state.
# Inputs: `ChangedPath` overrides discovery; `BaseRef`/`HeadRef` select a git range; `IncludeUntracked` includes untracked local files.
# Outputs: Returns sorted repository-relative changed paths.
function Get-FlitzZipChangedPath {
    param(
        [string[]]$ChangedPath = @(),
        [string]$BaseRef = "",
        [string]$HeadRef = "HEAD",
        [switch]$IncludeUntracked
    )

    if (@($ChangedPath).Count -gt 0) {
        return Select-FlitzZipUniquePath -Path $ChangedPath
    }

    $paths = @()
    Push-Location $Script:FlitzZipVerificationRepoRoot
    try {
        if (-not [string]::IsNullOrWhiteSpace($BaseRef)) {
            $gitArgs = @("diff", "--name-only", "--diff-filter=ACDMRTUX", $BaseRef)
            if (-not [string]::IsNullOrWhiteSpace($HeadRef)) {
                $gitArgs += $HeadRef
            }
            $paths += & git @gitArgs
        } else {
            $paths += & git diff --name-only --diff-filter=ACDMRTUX
            $paths += & git diff --cached --name-only --diff-filter=ACDMRTUX
            if ($IncludeUntracked.IsPresent) {
                $paths += & git ls-files --others --exclude-standard
            }
        }
    } finally {
        Pop-Location
    }
    return Select-FlitzZipUniquePath -Path $paths
}

# Purpose: Test whether any changed path matches one of the supplied regular expressions.
# Inputs: `Path` is the normalized path set and `Pattern` contains anchored regular expressions.
# Outputs: Returns true when at least one path matches.
function Test-FlitzZipAnyPath {
    param(
        [string[]]$Path,
        [string[]]$Pattern
    )

    foreach ($pathItem in @($Path)) {
        foreach ($patternItem in @($Pattern)) {
            if ($pathItem -match $patternItem) {
                return $true
            }
        }
    }
    return $false
}

# Purpose: Test whether every changed path matches at least one supplied regular expression.
# Inputs: `Path` is the normalized path set and `Pattern` contains anchored regular expressions.
# Outputs: Returns true for an empty path set or when all paths are classified.
function Test-FlitzZipAllPath {
    param(
        [string[]]$Path,
        [string[]]$Pattern
    )

    foreach ($pathItem in @($Path)) {
        $matched = $false
        foreach ($patternItem in @($Pattern)) {
            if ($pathItem -match $patternItem) {
                $matched = $true
                break
            }
        }
        if (-not $matched) {
            return $false
        }
    }
    return $true
}

# Purpose: Build one executable verification command descriptor.
# Inputs: Command metadata, executable name, argv, and rationale.
# Outputs: Returns an ordered object suitable for JSON output and execution.
function Get-FlitzZipVerificationCommand {
    param(
        [Parameter(Mandatory = $true)][string]$Id,
        [Parameter(Mandatory = $true)][string]$Stage,
        [Parameter(Mandatory = $true)][string]$Executable,
        [string[]]$Arguments = @(),
        [Parameter(Mandatory = $true)][string]$Reason,
        [ValidateSet("required", "manual")][string]$Requirement = "required"
    )

    $quoted = @($Executable) + @($Arguments) | ForEach-Object {
        if ($_ -match '\s') {
            '"' + ($_ -replace '"', '\"') + '"'
        } else {
            $_
        }
    }
    return [pscustomobject][ordered]@{
        id = $Id
        stage = $Stage
        requirement = $Requirement
        executable = $Executable
        arguments = @($Arguments)
        command = ($quoted -join " ")
        reason = $Reason
    }
}

# Purpose: Add a command to a mutable list only once by command id.
# Inputs: `List` is an ArrayList, `Seen` is a HashSet of ids, and `Command` is a command descriptor.
# Outputs: Mutates `List` and `Seen` when the command id is new.
function Add-FlitzZipVerificationCommand {
    param(
        [Parameter(Mandatory = $true)]$List,
        [Parameter(Mandatory = $true)]$Seen,
        [Parameter(Mandatory = $true)]$Command
    )

    if ($Seen.Add([string]$Command.id)) {
        [void]$List.Add($Command)
    }
}

# Purpose: Detect whether the current git diff for selected files changes performance-sensitive text.
# Inputs: `Path` is the normalized path set and `Pattern` contains regexes for benchmark/performance terms.
# Outputs: Returns true when a staged or unstaged added/removed line matches; returns false when no matching diff is available.
function Test-FlitzZipDiffLine {
    param(
        [string[]]$Path,
        [string[]]$Pattern
    )

    $candidatePaths = @($Path | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
    if ($candidatePaths.Count -eq 0) {
        return $false
    }

    Push-Location $Script:FlitzZipVerificationRepoRoot
    try {
        foreach ($pathItem in $candidatePaths) {
            $diffLines = @()
            $diffLines += & git diff --unified=0 -- $pathItem
            $diffLines += & git diff --cached --unified=0 -- $pathItem
            foreach ($line in $diffLines) {
                if ($line -notmatch '^[+-]' -or $line -match '^(\+\+\+|---)') {
                    continue
                }
                foreach ($patternItem in @($Pattern)) {
                    if ($line -match $patternItem) {
                        return $true
                    }
                }
            }
        }
    } finally {
        Pop-Location
    }
    return $false
}

# Purpose: Keep path classification and supported language coverage together without executing checks.
# Inputs: None; patterns describe repository-owned paths and the linter's existing vendor boundary.
# Outputs: Returns fresh documentation, known-path and lint pattern arrays for one verification scope.
function Get-FlitzZipVerificationPathPolicy {
    return [pscustomobject]@{
        cmakeToolchain = @('^tools/cmake_toolchain\.ps1$', '^tools/cmake-toolchain\.sha256$')
        documentation = @(
            '^AGENTS\.md$',
            '^SECURITY\.md$',
            '^README\.md$',
            '^CONTRIBUTING\.md$',
            '^IMPLEMENTATION_PLAN\.md$',
            '^docs/',
            '^resources/design/.*\.(png|jpe?g|svg)$',
            '^\.github/copilot-instructions\.md$',
            '^\.agents/skills/.*\.md$'
        )
        known = @(
            '^AGENTS\.md$',
            '^SECURITY\.md$',
            '^README\.md$',
            '^CONTRIBUTING\.md$',
            '^IMPLEMENTATION_PLAN\.md$',
            '^LICENSE(\.md)?$',
            '^LICENSING\.md$',
            '^LICENSES/Flitz-Noncommercial-1\.0\.txt$',
            '^LICENSES/AGPL-3\.0\.txt$', '^LICENSES/AGPL-3\.0-historical-root\.txt$',
            '^CMakeLists\.txt$',
            '^cmake/',
            '^docs/',
            '^src/',
            $Script:FlitzZipCommerceControlPattern,
            $Script:FlitzZipCleanRawSeedPattern,
            $Script:FlitzZipSharedCpuBlockPattern,
            $Script:FlitzZipCleanUserRootPattern,
            $Script:FlitzZipWin32ReadOnlyPattern,
            '^tests/',
            '^fuzz/',
            '^tools/',
            '^mcp/',
            '^\.agents/',
            '^\.github/',
            '^\.clang-format$',
            '^\.pymarkdown\.json$',
            '^\.ruff\.toml$',
            '^\.semgrepignore$',
            '^\.yamllint$',
            '^\.git(ignore|attributes)$',
            '^\.clusterfuzzlite/',
            '^resources/',
            '^third_party/'
        )
        lint = @(
            '^\.clang-format$',
            '^\.github/requirements/requirements-lint-windows\.(in|txt)$',
            '^\.github/.*\.ya?ml$',
            '^\.github/workflows/lint\.yml$',
            '^\.pymarkdown\.json$',
            '^\.ruff\.toml$',
            '^\.yamllint$',
            '^(?!third_party/).*\.md$',
            '^mcp/.*\.py$',
            '^tools/.*\.(ps1|psm1|py)$',
            '^(?!third_party/)(?:.*/)?CMakeLists\.txt$',
            '^(?!third_party/).*\.cmake$',
            '^cmake/',
            '^(src|tests|fuzz|tools)/.*\.(c|cc|cpp|h|hpp)$',
            $Script:FlitzZipCommerceControlPattern,
            $Script:FlitzZipCleanRawSeedPattern,
            $Script:FlitzZipSharedCpuBlockPattern,
            $Script:FlitzZipCleanUserRootPattern,
            $Script:FlitzZipWin32ReadOnlyPattern
        )
    }
}

# Purpose: Classify changed paths into verification-relevant FlitzZip risk areas.
# Inputs: `ChangedPath` is a normalized path set and `SuspectGlobalBug` forces full escalation.
# Outputs: Returns a scope object with booleans, unknown paths, and escalation reasons.
function Get-FlitzZipVerificationScope {
    param(
        [string[]]$ChangedPath,
        [switch]$SuspectGlobalBug
    )

    $paths = Select-FlitzZipUniquePath -Path $ChangedPath
    $patterns = Get-FlitzZipVerificationPathPolicy
    $unknown = @()
    foreach ($path in $paths) {
        if ((Test-FlitzZipCommerceAdapterPathFamily -Path $path) -and
            -not (Test-FlitzZipCommerceAdapterPathFamily -Path $path -ExactOnly)) {
            $unknown += $path
        } elseif ((Test-FlitzZipCleanUserRootPathFamily -Path $path) -and
            -not (Test-FlitzZipCleanUserRootPathFamily -Path $path -ExactOnly)) {
            $unknown += $path
        } elseif ((Test-FlitzZipWin32ReadOnlyPathFamily -Path $path) -and
            -not (Test-FlitzZipWin32ReadOnlyPathFamily -Path $path -ExactOnly)) {
            $unknown += $path
        } elseif (-not (Test-FlitzZipAnyPath -Path @($path) -Pattern $patterns.known)) {
            $unknown += $path
        }
    }

    $touchesWorkflow = Test-FlitzZipAnyPath -Path $paths -Pattern @('^\.github/(workflows|actions|codeql|requirements|openvas)/', '^\.github/dependabot\.yml$')
    $touchesVerification = Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^\.github/scanner-governance-baseline\.json$',
        '^tools/(zstd_rewrite_policy|test_zstd_rewrite_policy)\.ps1$',
        '^tools/test_zstd_sanitizers\.ps1$',
        '^tools/(release_workflow_policy|test_release_workflow_policy)\.ps1$',
        '^tools/(release_metadata|test_release_metadata)\.py$',
        '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|test_verification_runner\.ps1|ci_tool_contracts\.ps1|test_ci_tool_contracts\.ps1|verification_plan\.ps1|verify_changes\.ps1|verify_change_hygiene\.ps1|wait_relevant_workflows\.ps1|security_scan\.ps1|github_post_push_audit\.ps1|refactor_audit\.ps1|format_matrix_smoke\.ps1|test_msi_identity\.ps1|test\.ps1|build\.ps1|fuzz\.ps1)$',
        '^tools/(executable_path|test_executable_path)\.py$',
        '^tools/(redact_trufflehog|test_redact_trufflehog)\.py$',
        '^tools/(deepsource_inventory|test_deepsource_inventory)\.py$',
        '^tools/test_gitleaks_policy\.py$',
        '^tools/(scanner_preflight|test_scanner_preflight|scanner_metadata_review|test_scanner_metadata_review|scanner_hosted_review|test_scanner_hosted_review|semgrep_findings|test_semgrep_findings)\.py$',
        $Script:FlitzZipPrivateWheelPattern,
        '^tools/(pillow_security_wheel_(build|qualification)|test_pillow_runtime_observation)\.py$',
        '^tools/scan_trufflehog\.sh$',
        '^tools/(build_parallelism|test_build_parallelism|local_resources|test_workflow_checkpoint)\.ps1$',
        '^tools/(rocm_toolchain|test_rocm_toolchain|compile_hip_object|hip_architecture|test_hip_architecture)\.ps1$',
        '^tools/(bootstrap_rocm_sdk|test_bootstrap_rocm_sdk)\.py$',
        '^tools/(native_build_(provenance|receipt)|test_native_build_(provenance|receipt)|vendor_imports|test_vendor_imports)\.py$',
        '^tools/(c3_runtime_build_evidence|test_c3_runtime_build_evidence)\.py$',
        '^tools/test_clean_raw_(?:seed|create)_contract\.py$',
        '^tools/test_shared_common_cpu_block_contract\.py$',
        '\A(?-i:tools/test_clean_user_root_graph_contract\.py)\z',
        '\A(?-i:tools/test_clean_win32_readonly_graph_contract\.py)\z',
        '^tools/(cli_outcome_contract|test_cli_outcome_contract)\.py$',
        '^tools/(lz4_git_source_receipt|test_lz4_git_source_receipt)\.py$',
        '^tools/(process_environment|test_process_environment)\.ps1$',
        '^tools/rocm-sdk-lock\.json$',
        '^tools/cmake-toolchain\.sha256$',
        '^tools/(fuzz_resources|test_fuzz_resources)\.ps1$',
        '^tools/(fuzz_memory|test_fuzz_memory)\.py$',
        $Script:FlitzZipAgentToolPattern,
        '^tools/(crawl4ai_tool|crawl4ai_research|crawl4ai_source_build|test_crawl4ai_source_build|crawl4ai_download_opener|test_crawl4ai_downloads|test_crawl4ai_tool|json_input|python_wheel|nltk_distribution|test_nltk_distribution|test_nltk_model_security|license_inventory|test_license_inventory)\.py$',
        '^tools/(crawl4ai_sites\.json|requirements/(crawl4ai|python-build)\.(in|txt))$',
        '^third_party/upstream/(nltk|crawl4ai)/',
        '^tools/test_github_post_push_audit\.ps1$',
        '^tools/test_refactor_audit\.ps1$',
        '^tools/(native_test_selection|native_component_tests|test_native_selection|test_native_runner)\.ps1$',
        '^tools/(native_ci|ci_native_plan|test_native_ci)\.ps1$',
        '^tools/(native_coverage(_report)?|test_native_coverage)\.py$', '^tools/native-coverage-toolchain\.json$',
        '^tools/(hip_coverage(_export|_registration|_toolchain|_product|_images|_measure)?|test_hip_coverage(_registration|_product|_measure)?)\.py$',
        '^tools/hip-coverage-toolchain\.json$',
        '^tools/hip_registration_native_checks\.py$',
        '^tools/hip_profile_registration/', '^tools/fixtures/hip_coverage_probe\.hip\.cpp$',
        '^tools/(cpp_security_plan|test_cpp_security_plan)\.py$',
        '^\.clusterfuzzlite/(build\.sh|local_smoke\.sh|Dockerfile|project\.yaml)$',
        '^mcp/',
        '^\.agents/skills/'
    )
    $touchesCpp = Test-FlitzZipAnyPath -Path $paths -Pattern @('^(src|fuzz)/.*\.(cpp|hpp|c|h|rc)$', '^tests/(?!installer/).*\.(cpp|hpp|c|h|rc)$', '^CMakeLists\.txt$', '^cmake/', '^third_party/(?!upstream/)', $Script:FlitzZipCommerceControlPattern)
    $touchesCleanRawSeed = Test-FlitzZipAnyPath -Path $paths -Pattern @($Script:FlitzZipCleanRawSeedPattern)
    $touchesSharedCpuBlockResearch = Test-FlitzZipAnyPath -Path $paths -Pattern @($Script:FlitzZipSharedCpuBlockPattern)
    $touchesCleanUserRoot = Test-FlitzZipAnyPath -Path $paths -Pattern @($Script:FlitzZipCleanUserRootPattern)
    $touchesCleanWin32ReadOnly = Test-FlitzZipAnyPath -Path $paths -Pattern @($Script:FlitzZipWin32ReadOnlyPattern, $Script:FlitzZipWin32ReadOnlySharedPattern)
    $touchesNativeBuildInputs = Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^LICENSE$', '^LICENSES/AGPL-3\.0-historical-root\.txt$', '^tests/', '^resources/licenses/', $Script:FlitzZipCommerceControlPattern,
        '^tools/(build|compile_hip_object|hip_architecture|rocm_toolchain|process_environment|cmake_toolchain|build_parallelism|local_resources|version|generate_brand_logo_header|generate_license_notices_header)\.ps1$',
        '^tools/flitzzip_brand_logo\.psm1$', '^tools/(native_build_(provenance|receipt)|vendor_imports|json_input)\.py$',
        '^tools/(rocm-sdk-lock\.json|bootstrap_rocm_sdk\.py|cmake-toolchain\.sha256)$'
    )
    $touchesProductionSource = Test-FlitzZipAnyPath -Path $paths -Pattern @('^src/', '^CMakeLists\.txt$', '^cmake/', '^third_party/(?!upstream/)')
    $touchesArchiveParser = Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^src/(ar|arc|arj|base64|bzip2|cab|cpio|gzip|hqx|iso|lha|lzip|lzma|macbinary|rpm|sevenzip|tar|unix_compress|uue|wim|xar|xxe|xz|zip|zstd)/',
        '^src/core/(archive|archive_format|archive_index|archive_inspection|archive_input_range|archive_name_encoding|archive_stream_progress|file_manifest|file_publish|path_safety|pinned_archive_input|result|progress)\.',
        '\A(?-i:src/core/archive_index_codec\.(?:cpp|hpp))\z'
    )
    $touchesSecurityBoundary = $touchesArchiveParser -or $touchesCleanRawSeed -or $touchesSharedCpuBlockResearch -or $touchesCleanUserRoot -or $touchesCleanWin32ReadOnly -or (Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^fuzz/',
        '^\.clusterfuzzlite/',
        '^tools/(flitzzip_verification\.psm1|(native_ci|ci_native_plan)\.ps1)$',
        '^LICENSE$', '^LICENSING\.md$', '^LICENSES/Flitz-Noncommercial-1\.0\.txt$',
        '^LICENSES/AGPL-3\.0\.txt$', '^LICENSES/AGPL-3\.0-historical-root\.txt$',
        '^\.semgrepignore$',
        '^src/core/(defender_scan|integrity|path_safety|file_publish)\.',
        '^tools/(security_scan|github_post_push_audit|verify_change_hygiene|wait_relevant_workflows|release_workflow_policy|test_release_workflow_policy)\.ps1$',
        '^tools/native_component_tests\.ps1$',
        $Script:FlitzZipCommerceControlPattern,
        '^tools/(release_metadata|test_release_metadata)\.py$',
        '^tools/(test_semgrep_installation|test_semgrep_runtime|semgrep_distribution|test_semgrep_distribution|semgrep_lock|test_semgrep_lock|atomic_file|test_atomic_file|scanner_requirements|scanner_dependency_snapshot|test_scanner_dependency_snapshot|semgrep_coverage|test_semgrep_coverage|semgrep_findings|test_semgrep_findings|devskim_provenance|test_devskim_provenance|devskim_report|test_devskim_report|devskim_scope|test_devskim_scope)\.py$',
        $Script:FlitzZipPrivateWheelPattern,
        '^tools/test_gitleaks_policy\.py$',
        '^tools/(scanner_preflight|test_scanner_preflight)\.py$',
        '^tools/(pillow_security_wheel_(build|qualification)|test_pillow_runtime_observation)\.py$',
        '^tools/(scanner_metadata_review|test_scanner_metadata_review|scanner_hosted_review|test_scanner_hosted_review)\.py$',
        '^docs/benchmarks/corpora/.*\.json$',
        $Script:FlitzZipReviewEvidencePattern,
        '^\.github/'
    ))
    $touchesGui = Test-FlitzZipAnyPath -Path $paths -Pattern @('^src/app/', '^resources/(app|brand)/', '^tools/(gui_smoke|generate_app_icon|generate_brand_logo_header|verify_brand_assets)\.ps1$', '^tools/FlitzZip\.GuiSmoke\.[^/]+\.psm1$')
    $touchesBrand = Test-FlitzZipAnyPath -Path $paths -Pattern @('^resources/brand/', '^resources/app/', '^tools/(generate_app_icon|generate_brand_logo_header|verify_brand_assets)\.ps1$', '^src/app/flitzzip_brand_logo')
    $touchesPackaging = Test-FlitzZipAnyPath -Path $paths -Pattern (@('^CMakeLists\.txt$', '^cmake/', '^tools/(package|install_wix|build|version|test_installer_lifecycle)\.(ps1|py)$', '^tools/msi_(database|process)\.psm1$', '^tests/installer/') + $patterns.cmakeToolchain)
    $touchesLintSurface = Test-FlitzZipAnyPath -Path $paths -Pattern $patterns.lint
    $touchesBenchmarkCliDiff = (Test-FlitzZipAnyPath -Path $paths -Pattern @('^src/cli/main\.cpp$')) -and (Test-FlitzZipDiffLine -Path @("src/cli/main.cpp") -Pattern @('benchmark', 'throughput', 'compression.?level', 'block.?size', 'workers', 'inflight', 'gpu'))
    $touchesPerformance = $touchesBenchmarkCliDiff -or (Test-FlitzZipAnyPath -Path $paths -Pattern @('^src/gpu/', '^src/core/(archive|archive_blocks|archive_block_types|resource_limits)\.', '^tools/(bench|gpu_|storage_smoke)'))
    $touchesMcp = Test-FlitzZipAnyPath -Path $paths -Pattern @('^mcp/.*\.py$')
    $docsOnly = (@($paths).Count -gt 0) -and (Test-FlitzZipAllPath -Path $paths -Pattern $patterns.documentation)

    $reasons = @()
    if ($SuspectGlobalBug.IsPresent) { $reasons += "caller marked the codebase as globally suspicious" }

    return [pscustomobject][ordered]@{
        paths = @($paths)
        pathCount = @($paths).Count
        docsOnly = $docsOnly
        touchesWorkflow = $touchesWorkflow
        touchesVerification = $touchesVerification
        touchesCpp = $touchesCpp
        touchesCleanRawSeed = $touchesCleanRawSeed
        touchesCleanUserRoot = $touchesCleanUserRoot
        touchesCleanWin32ReadOnly = $touchesCleanWin32ReadOnly
        touchesNativeBuildInputs = $touchesNativeBuildInputs
        touchesProductionSource = $touchesProductionSource
        touchesArchiveParser = $touchesArchiveParser
        touchesSecurityBoundary = $touchesSecurityBoundary
        touchesGui = $touchesGui
        touchesBrand = $touchesBrand
        touchesPackaging = $touchesPackaging
        touchesLintSurface = $touchesLintSurface
        touchesPerformance = $touchesPerformance
        touchesMcp = $touchesMcp
        unknownPaths = @($unknown)
        requiresClassificationReview = (@($unknown).Count -gt 0)
        fullEscalationRequired = (@($reasons).Count -gt 0)
        fullEscalationReasons = @($reasons)
    }
}

# Purpose: Declare persistence and installer protocol contracts independently of product execution.
# Inputs: None. Outputs: Canonical path rules and their non-installing command descriptors.
function Get-FlitzZipPersistenceContractDefinition {
    return @(
        @{ Pattern = @('^tools/msi_(database|process)\.psm1$', '^tools/(test_installer_lifecycle|install_wix|package_runtime|version|cmake_toolchain)\.ps1$',
                '^tools/cmake-toolchain\.sha256$', '^tests/installer/', '^cmake/(flitzzip_desktop_shortcut\.wxs|flitzzip_wix_patch\.xml|FlitzZipMsiVersion\.cmake)$', '^CMakeLists\.txt$')
           Command = (Get-FlitzZipVerificationCommand -Id 'installer-authoring-contracts' -Stage 'local' -Executable 'pwsh' -Arguments @('-NoProfile', '-File', 'tools/test_installer_lifecycle.ps1') -Reason 'compile only small installer protocol fixtures and inspect their MSI tables/mutation controls; never build or install the product') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', '^tools/(settings_contract|test_settings_contract)\.py$', '^resources/settings/', '^tests/fixtures/settings/', '^src/app/settings_(json|profile|migration)\.', '^src/app/main_window_archive_support\.cpp$', '^\.github/requirements/requirements-contracts\.(in|txt)$')
           Command = (Get-FlitzZipVerificationCommand -Id 'settings-evolution-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/run_locked_python_tests.ps1', '-Modules', 'tools.test_settings_contract') -Reason 'persisted identities, immutable historical fixtures and direct migration paths must remain compatible') }
        @{ Pattern = @('^tools/(gui_settings_choices|test_gui_settings_choices|gui_smoke)\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id 'gui-settings-choice-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_gui_settings_choices.ps1') -Reason 'native GUI gestures must use semantic profile identifiers and reject unknown values') }
        @{ Pattern = @('^tools/(version|test_msi_version|package)\.ps1$', '^cmake/FlitzZip(Msi|Package)Version\.cmake$', '^tools/fixtures/package_version(\.cmake|_identity\.ps1)$', '^CMakeLists\.txt$')
           Command = (Get-FlitzZipVerificationCommand -Id 'msi-version-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_msi_version.ps1') -Reason 'PowerShell and CMake must accept the same display versions and enforce numeric Windows Installer ordering and bounds') }
    )
}

# Keep the import-proof consumer separate from native compilation and scanner behavior.
function Get-FlitzZipVendorImportContractDefinition {
    return @{
        Pattern = @('^tools/(vendor_imports|test_vendor_imports|json_input)\.py$', '^tools/(refactor_audit|test_refactor_audit)\.ps1$', '^third_party/lz4/', '^third_party/upstream/lz4/')
        Command = (Get-FlitzZipVerificationCommand -Id 'vendor-import-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_vendor_imports') -Reason 'numeric-gate ownership must require complete archive proof and reject local adaptations, ambiguous provenance and first-party exemptions')
    }
}

# Purpose: Declare ordered scanner, artifact, finding and broker contracts.
# Inputs: Canonical module patterns. Outputs: Rule descriptors only; no tools or scans execute here.
function Get-FlitzZipScannerContractDefinition {
    return @(
        @{ Pattern = @('^\.github/(workflows/security-code-scanning\.yml|requirements/|codeql/)', '^tools/(test_semgrep_installation|test_semgrep_runtime|semgrep_distribution|test_semgrep_distribution|semgrep_lock|test_semgrep_lock|atomic_file|test_atomic_file|scanner_requirements|scanner_dependency_snapshot|test_scanner_dependency_snapshot)\.py$', '^tools/run_locked_python_tests\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "scanner-installation-tests" -Stage "local" -Executable "powershell" -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/run_locked_python_tests.ps1', '-Modules', 'tools.test_semgrep_installation,tools.test_semgrep_distribution,tools.test_scanner_dependency_snapshot') -Reason "scanner provenance, packaging integrity, complete dependency hashes, installed graph reporting and the normal production install must remain aligned through a hash-locked isolated Python runtime; real Linux runtime and coverage checks remain mandatory in the security workflow") }
        @{ Pattern = @('^tools/(atomic_file|test_atomic_file|semgrep_lock|test_semgrep_lock|semgrep_distribution|test_semgrep_distribution|scanner_requirements)\.py$', '^\.github/requirements/(semgrep-distribution\.json|requirements-semgrep-linux\.(in|txt))$')
           Command = (Get-FlitzZipVerificationCommand -Id 'semgrep-lock-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_atomic_file', 'tools.test_semgrep_lock') -Reason 'target-specific resolution must retain every reviewed scanner artifact and preserve prior source bytes through validation and atomic publication failures') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', '^\.semgrepignore$', '^\.github/(workflows/security-code-scanning\.yml|requirements/|codeql/)', '^tools/(semgrep_coverage|test_semgrep_coverage)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id "scanner-coverage-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_semgrep_coverage") -Reason "scanner admission must be compared with complete tracked inventory without hiding diagnostics or publishing source snippets") }
        @{ Pattern = @('^\.github/workflows/security-code-scanning\.yml$', '^\.github/scanner-false-positive-reviews\.csv$', '^tools/(semgrep_findings|test_semgrep_findings|scanner_hosted_review|test_scanner_hosted_review)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'semgrep-findings-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_semgrep_findings') -Reason 'same-run Semgrep JSON and SARIF must retain every unreviewed finding as blocking while binding individual decisions to current source and scanner context') }
        @{ Pattern = @('^\.github/(workflows/security-code-scanning\.yml|requirements/|codeql/)', '^tools/(devskim_provenance|test_devskim_provenance)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id "devskim-provenance-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_devskim_provenance") -Reason "scanner download limits and exact size/hash verification must use one canonical provenance record") }
        @{ Pattern = @('^\.github/(workflows/security-code-scanning\.yml|requirements/|codeql/)', '^tools/(devskim_report|test_devskim_report)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id "devskim-report-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_devskim_report") -Reason "SARIF publication must preserve all findings, repair only empty optional excerpts, and reject unexpected source content") }
        @{ Pattern = @('^\.github/gitleaks\.toml$', '^\.github/workflows/security-code-scanning\.yml$', '^tools/test_gitleaks_policy\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'gitleaks-policy-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_gitleaks_policy') -Reason 'reviewed checksum exceptions must retain default rules and reject authentication fields, changed values and unrelated paths') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', '^tools/(bootstrap_scanners|test_bootstrap_scanners|scanner_preflight|test_scanner_preflight)\.py$', '^\.github/requirements/(gitleaks-packaging|devskim-packaging)\.json$')
           Command = (Get-FlitzZipVerificationCommand -Id 'scanner-preflight-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_bootstrap_scanners', 'tools.test_scanner_preflight') -Reason 'pinned scanner installation, cache repair and changed-file admission must retain exact provenance, bounded resources and complete finding rejection') }
        @{ Pattern = @('^\.github/workflows/security-code-scanning\.yml$', '^tools/(devskim_scope|test_devskim_scope|scanner_preflight)\.py$', '^docs/benchmarks/data/')
           Command = (Get-FlitzZipVerificationCommand -Id 'devskim-scope-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_devskim_scope') -Reason 'passive report exclusions must fail on code, tests, acquisition configuration, malformed data and redirects while retaining other scanner inputs') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', '^\.github/scanner-(metadata-reviews|source-reviews|hosted-reviews|hosted-approval|false-positive-reviews)\.csv$', '^tools/hip[_-]coverage[_-]toolchain\.(json|py)$', '^tools/(scanner_preflight|scanner_metadata_review|test_scanner_metadata_review|scanner_hosted_review|test_scanner_hosted_review)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'scanner-metadata-review-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_scanner_metadata_review') -Reason 'approved exact metadata/source dispositions must retain raw findings and reject stale bytes, other locations, unknown evidence and unrelated rules') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', '^\.github/scanner-(hosted-(reviews|approval)|false-positive-reviews)\.csv$', '^tools/hip[_-]coverage[_-]toolchain\.(json|py)$', '^tools/(scanner_preflight|scanner_metadata_review|test_scanner_metadata_review|scanner_hosted_review|test_scanner_hosted_review)\.py$', '^tools/github_post_push_audit\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id 'scanner-hosted-review-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_scanner_hosted_review') -Reason 'individual hosted decisions must expire on source/caller/query changes while preserving raw reports and rejecting unrelated or broadened findings') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', '^\.github/(workflows/security-code-scanning\.yml|requirements/|codeql/)', '^\.github/scanner-secret-reviews(?:-crawl4ai(?:-tests)?)?\.json$', '^third_party/upstream/(nltk|crawl4ai)/', '^tools/(redact_trufflehog|test_redact_trufflehog)\.py$', '^tools/scan_trufflehog\.sh$', $Script:FlitzZipReviewEvidencePattern)
           Command = (Get-FlitzZipVerificationCommand -Id "secret-report-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_redact_trufflehog") -Reason "scanner artifacts must retain findings without publishing secrets or identities") }
        @{ Pattern = @($Script:FlitzZipPrivateWheelPattern, '^\.github/workflows/security-code-scanning\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'private-wheel-inert-source-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_flitz_semgrep_private_wheel_inventory', 'tools.test_flitz_semgrep_private_wheel_stock', 'tools.test_flitz_private_held_source_loader') -Reason 'fixed private wheel source, count-only inert inventory, exact stock relations and held-source loader require their offline synthetic tests; no wheel, supplier or product execution') }
        @{ Pattern = @('^tools/(pillow_security_wheel_(build|qualification)|test_pillow_runtime_observation)\.py$', '^\.github/workflows/pillow-security-(wheel|stock)-qualification\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'pillow-runtime-observation-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_pillow_runtime_observation') -Reason 'private runtime refusal reports must retain closed predicate/index and exact child receipt without exporting raw streams or executing a supplier') }
        @{ Pattern = @('^\.github/openvas/', '^\.github/workflows/greenbone-openvas-vulnetix\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id "greenbone-config-tests" -Stage "local" -Executable "node" -Arguments @("--test", ".github/openvas/resolve_config.test.cjs") -Reason "broker configuration must remain bounded, masked, and authorized before publishing step outputs") }
    )
}

# Purpose: Route development-tool contracts to their changed mechanism and direct consumers.
# Inputs: Classified scope and canonical changed paths; explicit broad coverage selects every contract.
# Outputs: Returns command descriptors without launching builds, tools or measurements.
function Get-FlitzZipToolVerificationCommand {
    param([Parameter(Mandatory = $true)]$Scope, [string[]]$Paths)
    $definitions = @(Get-FlitzZipPersistenceContractDefinition) + @(Get-FlitzZipVendorImportContractDefinition) + @(
        @{ Pattern = @($Script:FlitzZipSharedCpuBlockPattern, '^tools/test_shared_common_cpu_block_contract\.py$',
                '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|test_ci_tool_contracts\.ps1|lint\.ps1|test_lint_routing\.ps1)$',
                '^\.github/workflows/component-contracts\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'shared-common-cpu-block-source-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_shared_common_cpu_block_contract') -Reason 'exact standalone original source roster and synchronization checks; no native build, product, timing or device execution') }
        @{ Pattern = @($Script:FlitzZipCleanUserRootPattern,
                '\A(?-i:clean_product/flzip_raw_multi\.(?:cpp|hpp)|clean_product_create/(?:flzip_raw_create\.(?:cpp|hpp)|flzip_raw_create_controller\.hpp))\z',
                '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|test_ci_tool_contracts\.ps1|lint\.ps1|test_lint_routing\.ps1)$',
                '^\.github/workflows/component-contracts\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'clean-user-root-graph-source-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_clean_user_root_graph_contract') -Reason 'exact default-off isolated original user-root graph and source roles; no native build, device or product execution') }
        @{ Pattern = @($Script:FlitzZipWin32ReadOnlyPattern, $Script:FlitzZipWin32ReadOnlySharedPattern,
                '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|test_ci_tool_contracts\.ps1|lint\.ps1|test_lint_routing\.ps1)$',
                '^\.github/workflows/component-contracts\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'clean-win32-readonly-graph-source-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_clean_win32_readonly_graph_contract') -Reason 'exact distinct default-off Windows read-only source graph; no native build, device or product execution') }
        @{ Pattern = @('^tools/(rans_model_oracle|test_rans_model_oracle)\.py$', '^tests/cpp/rans_model_fixtures\.hpp$')
           Command = (Get-FlitzZipVerificationCommand -Id 'rans-model-oracle-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_rans_model_oracle') -Reason 'GPU model goldens must remain reproducible from independent exact arithmetic on a fresh clone; corruption controls are offline and do not replace required-HIP qualification') }
        @{ Pattern = @('^tools/(deepsource_inventory|test_deepsource_inventory|json_input)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'deepsource-inventory-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_deepsource_inventory') -Reason 'complete occurrence pagination, source identity, authentication boundaries and partial-failure evidence require offline contracts; no hosted credentials or scan is needed') }
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'executable-path-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_executable_path') -Reason 'native command lookup must ignore implicit current-directory shadows, reject relative paths and retain real Git consumers') }
        @{ Pattern = @('^tools/(release_metadata|test_release_metadata)\.py$', '^CMakeLists\.txt$', '^\.github/workflows/release\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'release-metadata-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_release_metadata') -Reason 'release versions, tag collisions and Actions exports require independent boundary tests and the real metadata CLI without publishing a release') }
        @{ Pattern = @('^tools/(flitzzip_msix(_synthetic|_release_license)?|test_flitzzip_msix(_synthetic|_release_license)?)\.py$', '^\.github/workflows/cpu-package-validation\.yml$', '^\.github/workflows/release\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'store-stage-projection-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'discover', '-s', 'tools', '-p', 'test_flitzzip_msix*.py') -Reason 'Store manifest and private synthetic payload projection require exact roster, active runtime refusal, no-overwrite and source custody contracts without package creation or supplier execution') }
        @{ Pattern = @('^tools/(c3_runtime_build_evidence|test_c3_runtime_build_evidence)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'c3-independent-runtime-evidence-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'discover', '-s', 'tools', '-p', 'test_c3_runtime_build_evidence.py') -Reason 'independent requirements-based runtime-receipt model must retain its synthetic identity, scope, parser, lifetime and fail-closed controls without native producer or package execution') }
        @{ Pattern = @('^tools/(cli_outcome_contract|test_cli_outcome_contract)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'cli-original-outcome-contract-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'discover', '-s', 'tools', '-p', 'test_cli_outcome_contract.py') -Reason 'original requirements-based CLI outcome model must retain free recovery, explicit backend, bounded plan and fail-closed output controls without executing a product or changing its default') }
        @{ Pattern = @('^tools/(lz4_git_source_receipt|test_lz4_git_source_receipt)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'lz4-immutable-git-source-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'discover', '-s', 'tools', '-p', 'test_lz4_git_source_receipt.py') -Reason 'immutable Git source identity needs bounded native tree reconstruction, exact selected members and independent authority controls without archive equivalence, supplier execution or a product dependency change') }
        @{ Pattern = @('^tools/(hip_coverage(_export|_registration|_toolchain|_product|_images|_measure)?|test_hip_coverage(_registration|_product|_measure)?)\.py$', '^tools/hip-coverage-toolchain\.json$', '^tools/hip_registration_native_checks\.py$', '^tools/hip_profile_registration/', '^tools/fixtures/hip_coverage_probe\.hip\.cpp$', '^tools/native_coverage\.py$', '^mcp/flitzzip_mcp\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'hip-coverage-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_hip_coverage', 'tools.test_hip_coverage_registration', 'tools.test_hip_coverage_product', 'tools.test_hip_coverage_measure') -Reason 'device coverage must reject incorrect hit/miss controls, foreign images, incomplete registrations and changed source; offline tests do not execute a GPU or rebuild the product') }
        @{ Pattern = @('^tools/(native_coverage(_report)?|test_native_coverage|(test_)?coverage_delta)\.py$', '^tools/native-coverage-toolchain\.json$', '^tools/(native_build_(receipt|provenance)|json_input)\.py$', '^tools/FlitzZip\.GuiSmoke\.[^/]+\.psm1$', '^tools/fixtures/gui_(mouse_delivery|hover_observation)_contract\.ps1$', '^mcp/flitzzip_mcp\.py$', '^\.github/workflows/windows-ci\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'native-coverage-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_native_coverage', 'tools.test_coverage_delta') -Reason 'coverage normalization, collector identity and failure propagation require offline contracts; the existing Windows CI lane measures actual native coverage') }
        @{ Pattern = @('^tools/(test_zstd_sanitizers|cmake_toolchain|build_parallelism|local_resources|process_environment)\.ps1$', '^tools/native_build_provenance\.py$', '^tools/cmake-toolchain\.sha256$', '^\.github/workflows/zstd-sanitizers\.yml$', '^third_party/upstream/zstd/', '^tests/cpp/(zstd_legacy_fixture|test_util)\.hpp$', '^tests/cpp/test_main\.cpp$', '^cmake/(PatchZstdLegacy\.cmake|Zstd.*\.(c|cmake))$', '^tests/(cpp/test_zstd.*\.cpp|zstd/|cmake/test_zstd)', '^CMakeLists\.txt$')
           Command = (Get-FlitzZipVerificationCommand -Id 'zstd-sanitizer-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_zstd_sanitizers.ps1') -Reason 'dependency memory and ownership rewrites require instrumented canonical-source tests and qualified Windows ASan controls in an isolated validation build') }
        @{ Pattern = @('^\.github/workflows/zstd-sanitizers\.yml$', '^tools/test_zstd_sanitizers\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id 'verification-selector-self-test' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_verification_selector.ps1') -Reason 'native sanitizer workflow changes must preserve affected-source coverage and offline-contract isolation') }
        @{ Pattern = @('^tools/(zstd_rewrite_policy|test_zstd_rewrite_policy|verify_change_hygiene|security_scan)\.ps1$', '^cmake/(PatchZstdLegacy\.cmake|Zstd.*\.(c|cmake))$', '^tests/(cpp/test_zstd.*\.cpp|zstd/|cmake/test_zstd)', '^CMakeLists\.txt$')
           Command = (Get-FlitzZipVerificationCommand -Id 'zstd-rewrite-policy-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_zstd_rewrite_policy.ps1') -Reason 'known extent, nullable-buffer, allocation and patch-dispatch defects require source recurrence mutation controls') }
        @{ Pattern = @('^tools/(release_workflow_policy|test_release_workflow_policy|security_scan|verify_change_hygiene)\.ps1$', '^tools/msi_process\.psm1$', '^\.github/workflows/release\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'release-workflow-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_release_workflow_policy.ps1') -Reason 'release action identity and replacement/title safeguards require their offline contracts without publishing artifacts') }
        @{ Pattern = @('^tools/(cpp_security_plan|test_cpp_security_plan)\.py$', '^tools/github_post_push_audit\.ps1$', '^\.github/workflows/security-code-scanning\.yml$', $Script:FlitzZipCommerceControlPattern)
           Command = (Get-FlitzZipVerificationCommand -Id 'cpp-security-plan-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_cpp_security_plan') -Reason 'C++ analysis routing must retain the whole native/query closure, complete Git ranges and unconditional scheduled/manual scans without rebuilding unchanged inputs') }
        @{ Pattern = @('^tools/', '^\.github/workflows/(windows-ci|rocm-qualification)\.yml$', '^\.github/codecov\.yml$', $Script:FlitzZipCommerceControlPattern)
           Command = (Get-FlitzZipVerificationCommand -Id 'native-ci-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_native_ci.ps1') -Reason 'tool additions and edits must retain complete native producer/event-filter parity; the offline routing contracts do not build or measure the product') }
        @{ Pattern = @('^CMakeLists\.txt$', '^tests/portable/', '^src/core/(parallel_ranges|path_text|worker_budget)\.hpp$',
               '^tests/cpp/(test_cpu_scheduling\.cpp|test_main\.cpp|test_util\.hpp)$', '^tools/(test_cpu_scheduling|native_test_selection|cmake_toolchain)\.ps1$',
               '^tools/cmake-toolchain\.sha256$', '^\.github/workflows/component-contracts\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'cpu-scheduling-tests' -Stage 'local' -Executable 'pwsh' -Arguments @('-NoProfile', '-File', 'tools/test_cpu_scheduling.ps1') -Reason 'build the standalone CPU target and exercise every worker-budget and parallel-range case registered in the Windows suite') }
        @{ Pattern = @('^tests/cpp/test_main\.cpp$', '^tools/test_native_runner\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id 'native-runner-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_native_runner.ps1') -Reason 'the exact production test runner must preserve default/substring selection and reject invalid exact filters') }
        @{ Pattern = @('^tools/(native_test_selection|native_component_tests|test_native_selection)\.ps1$', '^tools/flitzzip_verification\.psm1$', '^CMakeLists\.txt$', '^tests/cpp/.*\.(cpp|hpp)$', $Script:FlitzZipCommerceControlPattern)
           Command = (Get-FlitzZipVerificationCommand -Id 'native-selection-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_native_selection.ps1') -Reason 'native component selection must preserve registry coverage, exact execution, HIP readiness and failure propagation') }
        @{ Pattern = @('^tools/(ci_tool_contracts|test_ci_tool_contracts)\.ps1$', '^\.github/workflows/(component-contracts|windows-ci)\.yml$', '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1)$', $Script:FlitzZipCleanRawSeedPattern, $Script:FlitzZipSharedCpuBlockPattern, $Script:FlitzZipCleanUserRootPattern, $Script:FlitzZipWin32ReadOnlyPattern, '^tools/test_clean_raw_(?:seed|create)_contract\.py$', '^tools/test_shared_common_cpu_block_contract\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'ci-tool-contracts-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_ci_tool_contracts.ps1') -Reason 'CI projection must retain affected tool contracts without executing product or timing workloads') }
        @{ Pattern = @('^tools/(rocm_toolchain|test_rocm_toolchain|compile_hip_object|build)\.ps1$', '^tools/rocm-sdk-lock\.json$', '^\.github/workflows/(rocm-qualification|release)\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'rocm-toolchain-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_rocm_toolchain.ps1') -Reason 'changed compiler scoping requires the production ROCm environment contracts') }
        @{ Pattern = @('^tools/(hip_architecture|test_hip_architecture|compile_hip_object|build)\.ps1$', '^cmake/ResolveHipArchitecture\.cmake$')
           Command = (Get-FlitzZipVerificationCommand -Id 'hip-architecture-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_hip_architecture.ps1') -Reason 'changed target resolution requires explicit and portable architecture contracts') }
        @{ Pattern = @('^tools/(process_environment|test_process_environment|build|compile_hip_object|rocm_toolchain)\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id 'process-environment-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_process_environment.ps1') -Reason 'changed build environment ownership requires exact restoration contracts') }
        @{ Pattern = @('^CMakeLists\.txt$', '^cmake/FlitzZipPrecompiledHeaders\.cmake$', '^tests/cmake/precompiled_headers/', '^tools/(test_precompiled_headers|build)\.ps1$', '^\.github/workflows/windows-ci\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'precompiled-header-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_precompiled_headers.ps1') -Reason 'private standard-only PCH must preserve mixed-language compilation, independent target policies and disabled-build parity') }
        @{ Pattern = @('^tools/(cmake_toolchain|test_cmake_toolchain|build)\.ps1$', '^tools/cmake-toolchain\.sha256$')
           Command = (Get-FlitzZipVerificationCommand -Id 'cmake-toolchain-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_cmake_toolchain.ps1') -Reason 'changed CMake discovery requires official toolchain and path contracts') }
        @{ Pattern = @('^tools/(lint|test_lint_routing)\.ps1$', '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|verification_plan\.ps1|verify_changes\.ps1)$', $Script:FlitzZipCommerceControlPattern, $Script:FlitzZipCleanRawSeedPattern, $Script:FlitzZipSharedCpuBlockPattern, $Script:FlitzZipCleanUserRootPattern, $Script:FlitzZipWin32ReadOnlyPattern, '^tools/test_clean_raw_(?:seed|create)_contract\.py$', '^tools/test_shared_common_cpu_block_contract\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id "lint-routing-tests" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_lint_routing.ps1") -Reason "changed/all/configuration lint routing must retain newly added files and cover owned CMake fixtures") }
        @{ Pattern = @('^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|verification_plan\.ps1|verify_changes\.ps1)$', '^\.github/workflows/(fuzzing|greenbone-openvas-vulnetix)\.yml$', $Script:FlitzZipCommerceControlPattern, $Script:FlitzZipCleanRawSeedPattern, $Script:FlitzZipSharedCpuBlockPattern, $Script:FlitzZipCleanUserRootPattern, $Script:FlitzZipWin32ReadOnlyPattern, '^tools/test_clean_raw_(?:seed|create)_contract\.py$', '^tools/test_shared_common_cpu_block_contract\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id "verification-selector-self-test" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_verification_selector.ps1") -Reason "verification tooling or full escalation requires classifier scenario self-tests") }
        @{ Pattern = @('^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|verification_plan\.ps1|verify_changes\.ps1)$', '^tools/test_verification_runner\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "verification-runner-tests" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_verification_runner.ps1") -Reason "runner failures must stop immediately without executing unrelated or repeated commands") }
        @{ Pattern = @('^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|verification_plan\.ps1|verify_changes\.ps1)$', '^tools/(wait_relevant_workflows|test_workflow_checkpoint)\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "workflow-checkpoint-tests" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_workflow_checkpoint.ps1") -Reason "intermediate observations must fail on real errors, record pending checks, and preserve final acceptance") }
        @{ Pattern = @('^tools/(build|build_parallelism|test_build_parallelism|local_resources|process_environment|test_process_environment)\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "build-parallelism-test" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_build_parallelism.ps1") -Reason "build scheduling must honor explicit job counts and bound default shared-host load") }
        @{ Pattern = @('^tools/(bootstrap_rocm_sdk|test_bootstrap_rocm_sdk)\.py$', '^tools/rocm-sdk-lock\.json$')
           Command = (Get-FlitzZipVerificationCommand -Id "rocm-bootstrap-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_bootstrap_rocm_sdk") -Reason "whole SDK provisioning must reject unsafe archives and changed installations without host changes") }
        @{ Pattern = @('^tools/(analyze_hip_trace|test_hip_trace)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'hip-api-trace-tests' -Stage 'local' -Executable 'py' -Arguments @('-3', '-m', 'unittest', 'tools.test_hip_trace') -Reason 'offline HIP trace parsing must preserve complete-call pairing, explicit untimed status-query accounting and sanitized output without rerunning native workloads') }
        @{ Pattern = @('^\.clusterfuzzlite/', '^tools/(fuzz|fuzz_resources|test_fuzz_resources|local_resources)\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "fuzz-resource-tests" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_fuzz_resources.ps1") -Reason "local fuzz admission must fit Windows and Docker-host RAM without CPU caps") }
        @{ Pattern = @('^\.clusterfuzzlite/', '^tools/(fuzz_memory|test_fuzz_memory)\.py$', '^tools/fuzz\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "fuzz-memory-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_fuzz_memory") -Reason "local fuzzing must verify real cgroup RAM and zero-swap limits before compiling") }
        @{ Pattern = @('^tools/(github_post_push_audit|test_github_post_push_audit|wait_relevant_workflows)\.ps1$', '^tools/(scanner_metadata_review|test_scanner_metadata_review|scanner_hosted_review|test_scanner_hosted_review)\.py$', '^\.github/scanner-(source-reviews|hosted-reviews|hosted-approval|false-positive-reviews)\.csv$', '^\.github/scanner-governance-baseline\.json$')
           Command = (Get-FlitzZipVerificationCommand -Id "github-post-push-audit-tests" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_github_post_push_audit.ps1") -Reason "post-push audits must reject unavailable API evidence, including partial pagination") }
        @{ Pattern = @('^tools/(refactor_audit|test_refactor_audit)\.ps1$', '^tools/(vendor_imports|test_vendor_imports)\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id "refactor-audit-tests" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_refactor_audit.ps1") -Reason "source audits must include new and changed files without traversing ignored workspace copies") }
        @{ Pattern = @('^tools/(security_scan|test_security_scan)\.ps1$', '^tools/msi_process\.psm1$', '^\.github/workflows/release\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'security-scan-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_security_scan.ps1') -Reason 'source policy enumeration must stay within its intended roots while detecting nested and hidden source violations') }
        @{ Pattern = @('^tools/(bench|compare_format_sizes|test_benchmark_reporting|benchmark_statistics|benchmark_corpus|test_memory_benchmark_plan)\.ps1$', '^tools/(benchmark_corpus|test_benchmark_corpus)\.py$', '^src/cli/(main|memory_benchmark).*\.(cpp|hpp)$')
           Command = (Get-FlitzZipVerificationCommand -Id "benchmark-reporting-test" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_benchmark_reporting.ps1") -Reason "benchmark reporting must preserve typed results and unavailable counter values without running a timed workload") }
        @{ Pattern = @('^tools/(benchmark_corpus|test_benchmark_corpus)\.py$', '^tools/benchmark_corpus\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id "benchmark-corpus-admission-test" -Stage "local" -Executable "py" -Arguments @('-3', '-m', 'unittest', 'tools.test_benchmark_corpus') -Reason "corpus inputs must use the shared permission boundary and freeze exact payload and provenance bytes") }
        @{ Pattern = @('^tools/(acquire_benchmark_corpus|test_acquire_benchmark_corpus)\.py$', '^docs/benchmarks/(data/)?corpora/.*\.json$', '^tools/benchmark_permissions\.json$')
           Command = (Get-FlitzZipVerificationCommand -Id "benchmark-corpus-acquisition-test" -Stage "local" -Executable "py" -Arguments @('-3', '-m', 'unittest', 'tools.test_acquire_benchmark_corpus') -Reason "reviewed corpus acquisition must bound network and decoded bytes, authenticate complete sources and preserve literal rows without overwrites") }
        @{ Pattern = @('^tools/(neutron_corpus_(benchmark|ipc)|test_neutron_corpus_benchmark)\.py$', '^docs/benchmarks/corpora/neutron-public-corpora\.json$', '^docs/benchmarks/data/neutron-(canterbury|pythia14m)\.json$', '^tools/benchmark_permissions\.json$', '^mcp/flitzzip_mcp\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'neutron-public-corpus-test' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_neutron_corpus_benchmark') -Reason 'public Neutron corpora must preserve the complete canonical inventory and binary RAM input with bounded acquisition, process I/O and honest HIP telemetry; this offline contract never rebuilds or benchmarks') }
        @{ Pattern = @('^tools/(test_memory_benchmark_corpus|test_binary_corpus_transport|benchmark_statistics)\.ps1$')
           Command = (Get-FlitzZipVerificationCommand -Id 'binary-corpus-transport-tests' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_binary_corpus_transport.ps1', '-AllRuntimes') -Reason 'binary corpus pipes must preserve exact bytes and restore ambient encoding under Windows PowerShell and PowerShell 7; this offline contract never builds or benchmarks') }
    ) + @(Get-FlitzZipScannerContractDefinition) + @(
        @{ Pattern = @('^tools/(executable_path|test_executable_path)\.py$', $Script:FlitzZipAgentToolPattern, '^\.agents/skills/(caveman|cocoindex-code-search)/', '^AGENTS\.md$')
           Command = (Get-FlitzZipVerificationCommand -Id "agent-context-contracts" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_agent_context", "tools.test_cocoindex_agent_search") -Reason "mandatory skills, bounded source reads, note freshness and real semantic-routing receipts require executable contracts") }
        @{ Pattern = @('^tools/(crawl4ai_tool|crawl4ai_research|crawl4ai_source_build|test_crawl4ai_source_build|crawl4ai_download_opener|test_crawl4ai_downloads|test_crawl4ai_tool|json_input|python_wheel|nltk_distribution|test_nltk_distribution|test_nltk_model_security)\.py$', '^tools/(crawl4ai_sites\.json|requirements/(crawl4ai|python-build)\.(in|txt))$', '^third_party/upstream/(nltk|crawl4ai)/', '^docs/crawl4ai\.md$', '^docs/licenses/', '^AGENTS\.md$', '^mcp/flitzzip_mcp\.py$')
           Command = (Get-FlitzZipVerificationCommand -Id 'crawl4ai-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/run_locked_python_tests.ps1', '-Modules', 'tools.test_crawl4ai_tool') -Reason 'crawler integration must use upstream APIs, portable external installation and honest source-bound extraction results under a supported Python; contracts never install the crawler, launch browsers, crawl or build') }
        @{ Pattern = @('^tools/(crawl4ai_source_build|test_crawl4ai_source_build|crawl4ai_download_opener|test_crawl4ai_downloads|crawl4ai_tool|python_wheel|nltk_distribution)\.py$', '^tools/requirements/(crawl4ai|python-build)\.(in|txt)$', '^third_party/upstream/crawl4ai/')
           Command = (Get-FlitzZipVerificationCommand -Id 'crawl4ai-source-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/run_locked_python_tests.ps1', '-Modules', 'tools.test_crawl4ai_source_build') -Reason 'portable crawler source acquisition, exact runtime delta and actual no-follow platform opening require direct supported-Python contracts; the pinned source may be downloaded on an empty tool cache, and the installed HTTP consumer is tested in the isolated runtime and platform matrix') }
        @{ Pattern = @('^tools/(python_wheel|nltk_distribution|test_nltk_distribution|test_nltk_model_security|crawl4ai_tool)\.py$', '^tools/requirements/(crawl4ai|python-build)\.(in|txt)$', '^third_party/upstream/(nltk|crawl4ai)/', '^\.github/workflows/security-code-scanning\.yml$', '^\.github/dependabot\.yml$')
           Command = (Get-FlitzZipVerificationCommand -Id 'nltk-distribution-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_nltk_distribution') -Reason 'official dependency provenance, installed source integrity, retained licenses and shared wheel packaging require offline contracts; installed model regressions and normal dependency resolution qualify the isolated crawler') }
        @{ Pattern = @('^tools/(license_inventory|test_license_inventory)\.py$', '^tools/(verify_license_notices|generate_license_notices_header)\.ps1$', '^docs/licenses/', '^resources/licenses/', '^third_party/', '^tools/benchmark_permissions\.json$', '^AGENTS\.md$', '^LICENSE$', '^LICENSING\.md$', '^LICENSES/Flitz-Noncommercial-1\.0\.txt$', '^LICENSES/AGPL-3\.0\.txt$', '^LICENSES/AGPL-3\.0-historical-root\.txt$')
           Command = (Get-FlitzZipVerificationCommand -Id 'license-inventory-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_license_inventory') -Reason 'all vendored roots and retained development notices must have explicit coverage; unknown rights and native source/rebuild obligations remain visible') }
        @{ Pattern = @('^mcp/')
           Command = (Get-FlitzZipVerificationCommand -Id "mcp-python-compile" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "py_compile", "mcp/flitzzip_mcp.py") -Reason "MCP Python changes require syntax validation") }
        @{ Pattern = @('^mcp/')
           Command = (Get-FlitzZipVerificationCommand -Id "mcp-bounded-child-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "discover", "-s", "mcp", "-p", "test_flitzzip_mcp.py") -Reason "MCP changes require output, timeout, and descendant-containment regressions without shadowing the installed SDK") }
    )
    foreach ($definition in $definitions) {
        if ($Scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $Paths -Pattern $definition.Pattern)) {
            $definition.Command
        }
    }
}

# Describe the real ZIP and MSI authoring consumers when the CMake/CPack
# distribution changes. This only selects arguments; it never installs a product.
function Get-FlitzZipPackageSmokeCommand {
    param([string[]]$Paths)
    $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/package.ps1', '-Configuration', 'Release')
    $policy = Get-FlitzZipVerificationPathPolicy
    if (Test-FlitzZipAnyPath -Path $Paths -Pattern $policy.cmakeToolchain) {
        $arguments += '-CreateMsi'
    }
    return Get-FlitzZipVerificationCommand -Id 'package-smoke' -Stage 'local' -Executable 'powershell' -Arguments $arguments -Reason 'installer, CPack, versioning, or broad changes require package validation'
}

# Purpose: Select local checks without changing coverage for remote checkpoint timing.
# Inputs: Scope and Paths describe the classified change; TouchesBenchmarkGraph selects graph tests; tool contracts use explicit dependency routing.
# Outputs: Returns the ordered, deduplicated required local command descriptors.
function Get-FlitzZipLocalVerificationCommand {
    param(
        [Parameter(Mandatory = $true)]$Scope,
        [string[]]$Paths,
        [bool]$TouchesBenchmarkGraph
    )
    $local = New-Object System.Collections.ArrayList
    $seen = New-Object "System.Collections.Generic.HashSet[string]" ([System.StringComparer]::OrdinalIgnoreCase)
    $hygieneArguments = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/verify_change_hygiene.ps1")
    if (@($paths).Count -gt 0) {
        $hygieneArguments += "-ChangedPathBase64"
        $jsonPaths = ConvertTo-Json -InputObject @($paths) -Compress
        $hygieneArguments += [Convert]::ToBase64String([System.Text.Encoding]::UTF8.GetBytes($jsonPaths))
    }

    Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "changed-hygiene" -Stage "local" -Executable "powershell" -Arguments $hygieneArguments -Reason "always scan changed files for secrets, forbidden workflow deployment keys, generated binaries, and comparison-name policy")
    if ($paths.Count -gt 0) {
        $scannerArguments = @('-3', '-m', 'tools.scanner_preflight')
        if (-not [string]::IsNullOrWhiteSpace($BaseRef)) { $scannerArguments += @('--base', $BaseRef) }
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id 'scanner-preflight' -Stage 'local' -Executable 'py' -Arguments $scannerArguments -Reason 'run the pinned secret/DevSkim detectors on frozen changed publication inputs before expensive verification or push')
    }

    if ($scope.touchesLintSurface -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "language-lint" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/lint.ps1", "-CppMode", "Changed", "-IncludeUntracked") -Reason "changed docs, workflow, script, CMake, or C/C++ surfaces require the fast language linter lane")
    }
    if ($scope.touchesCleanRawSeed -or $scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $paths -Pattern @(
            $Script:FlitzZipSharedCpuBlockPattern,
            '^tools/test_clean_raw_(?:seed|create)_contract\.py$',
            '^tools/(flitzzip_verification\.psm1|test_verification_selector\.ps1|test_ci_tool_contracts\.ps1|lint\.ps1|test_lint_routing\.ps1)$',
            '^\.github/workflows/component-contracts\.yml$'))) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id 'clean-raw-seed-contracts' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'unittest', 'tools.test_clean_raw_seed_contract', 'tools.test_clean_raw_create_contract') -Reason 'exact isolated original Raw, archive-create, compression-plan and Raw/Fill rosters, separate graphs and fixed source contracts; no legacy build or installer')
    }
    if ($touchesBenchmarkGraph -or $scope.fullEscalationRequired) {
        $benchmarkTests = @('-3', '-m', 'unittest', 'tools.test_benchmark_graph',
            'tools.test_svg_graph',
            'tools.test_archive_comparison', 'tools.test_comparison_graph', 'tools.test_tradeoff_graph',
            'tools.test_native_tradeoff_graph', 'tools.test_benchmark_comparators', 'tools.test_benchmark_cache')
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "benchmark-tooling-tests" -Stage "local" -Executable "py" -Arguments $benchmarkTests -Reason "benchmark permissions, cache identity and graph contracts require offline tests, never a timed workload")
    }
    if ($scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $paths -Pattern @('^tools/(native_build_(provenance|receipt)|test_native_build_(provenance|receipt))\.py$', '^tools/build\.ps1$', $Script:FlitzZipCommerceControlPattern))) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "native-build-receipt-tests" -Stage "local" -Executable "py" -Arguments @("-3", "-m", "unittest", "tools.test_native_build_provenance", "tools.test_native_build_receipt") -Reason "native invocation receipts must reject stale source/output bytes, active or incomplete attempts and required-HIP fallback while preserving evidence")
    }
    if ($scope.touchesCpp -or $scope.touchesProductionSource -or $scope.touchesBrand -or $scope.touchesPackaging -or $scope.touchesNativeBuildInputs -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "release-build" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/build.ps1", "-Configuration", "Release") -Reason "compiled product, CMake, package, GUI, or broad verification changes require a Release build")
    } elseif ($scope.touchesGui) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id 'gui-native-receipt' -Stage 'local' -Executable 'py' -Arguments @('-3', '-B', '-m', 'tools.native_build_receipt', 'validate', '--configuration', 'Release', '--require-hip') -Reason 'GUI drivers require source-current HIP binaries and output identities before exercising actual interactions; missing or stale builds fail admission')
    }
    if ($scope.touchesCpp -or $scope.touchesProductionSource -or $scope.touchesBrand -or $scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $paths -Pattern @('^tools/test\.ps1$'))) {
        $nativeSelection = Get-FlitzZipNativeTestSelection -Paths $paths -Full:$scope.fullEscalationRequired
        $usesFullNativeDriver = $nativeSelection.mode -eq 'full'
        if ($nativeSelection.mode -eq 'runner') {
            Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id 'native-runner-contracts' -Stage 'local' -Executable 'powershell' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test_native_runner.ps1') -Reason 'native test runner changes require its controlled exact/substring/default registry contracts')
        } elseif ($usesFullNativeDriver) {
            $nativeArguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/test.ps1', '-Configuration', 'Release')
            $nativeReason = 'unmapped/shared native dependencies or explicit broad qualification require the full native driver'
        } else {
            $pathJson = ConvertTo-Json -InputObject @($paths) -Compress
            $encodedPaths = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($pathJson))
            $nativeArguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'tools/native_component_tests.ps1', '-Configuration', 'Release', '-ChangedPathBase64', $encodedPaths)
            $nativeReason = "reviewed native components: $($nativeSelection.components -join ', '); $($nativeSelection.tests.Count) unique cases"
        }
        if ($nativeSelection.mode -ne 'runner') {
            Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id 'unit-tests' -Stage 'local' -Executable 'powershell' -Arguments $nativeArguments -Reason $nativeReason)
        }
    }
    $touchesAuditedFunctions = Test-FlitzZipAnyPath -Path $scope.paths -Pattern @('\.(c|cc|cpp|h|hpp|ps1|psm1)$')
    if ($touchesAuditedFunctions -or $scope.touchesCpp -or $scope.touchesProductionSource -or $scope.touchesVerification -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "changed-refactor-audit" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/refactor_audit.ps1", "-ChangedOnly", "-MaxFunctionLines", "120", "-MaxComplexityMarkers", "35", "-FailOnFindings") -Reason "changed source and verification code must stay small and reviewable; substantive contracts receive source review")
    }
    if ($scope.touchesSecurityBoundary -or $scope.touchesWorkflow -or $scope.touchesPackaging -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "security-scan" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/security_scan.ps1") -Reason "security boundaries, workflows, packaging, or verifier changes require repository policy checks")
    }
    if ($scope.touchesGui -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "gui-smoke" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/gui_smoke.ps1", "-Configuration", "Release") -Reason "GUI or broad changes require all tabs, buttons, toggles, dropdowns, drag/drop, and screenshots")
    }
    if ($scope.touchesBrand -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "brand-assets" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/verify_brand_assets.ps1") -Reason "brand assets changed or broad verification requires logo single-source-of-truth validation")
    }
    $touchesArchiveRouting = Test-FlitzZipAnyPath -Path $paths -Pattern @('^src/core/archive_operations\.(cpp|hpp)$')
    $touchesArchiveCli = Test-FlitzZipAnyPath -Path $paths -Pattern @('^src/cli/(main\.cpp|(inspection_output|json_output|usage_output|verification_output)\.hpp)$')
    $touchesInteropInput = Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^tools/(compatibility_interop_smoke\.ps1|native_wire_interop\.py)$',
        '^src/core/(archive_blocks\.(cpp|hpp)|archive_block_types\.hpp)$'
    )
    if ($scope.touchesArchiveParser -or $touchesArchiveRouting -or $touchesInteropInput -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "compatibility-interop-smoke" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/compatibility_interop_smoke.ps1", "-Configuration", "Release") -Reason "archive changes must exercise independent standard container readers and the native CPU wire fixture")
    }
    if ($scope.touchesArchiveParser -or $touchesArchiveRouting -or $touchesArchiveCli -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "format-matrix-smoke" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/format_matrix_smoke.ps1", "-Configuration", "Release") -Reason "archive format, routing, and CLI changes must exercise the registered operations and validation behavior")
    }
    if ($scope.touchesArchiveParser -or $scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $paths -Pattern @('^fuzz/', '^\.clusterfuzzlite/', '^tools/(fuzz|fuzz_resources)\.ps1$', '^tools/fuzz_memory\.py$'))) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "short-fuzz-smoke" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/fuzz.ps1", "-Runs", "16") -Reason "archive parser or broad changes require a bounded sanitizer/fuzzer smoke")
    }
    if ($scope.touchesPackaging -or $scope.fullEscalationRequired -or
        (Test-FlitzZipAnyPath -Path $paths -Pattern @('^tools/(package_runtime|test_package_runtime)\.ps1$'))) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "package-runtime-contracts" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_package_runtime.ps1") -Reason "package integrity and hardware absence must remain separate admission decisions")
    }
    if ($scope.touchesPackaging -or $scope.fullEscalationRequired) {
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipVerificationCommand -Id "msi-identity-smoke" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "tools/test_msi_identity.ps1") -Reason "installer identity changes require deterministic ProductCode and stable UpgradeCode coverage")
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command (Get-FlitzZipPackageSmokeCommand -Paths $Paths)
    }
    foreach ($command in @(Get-FlitzZipToolVerificationCommand -Scope $Scope -Paths $Paths)) {
        # tools/test.ps1 already executes these identical helper contracts before CTest.
        if ($seen.Contains('unit-tests') -and $usesFullNativeDriver -and $command.id -in @('rocm-toolchain-tests',
                'hip-architecture-tests', 'process-environment-tests', 'cmake-toolchain-tests')) { continue }
        Add-FlitzZipVerificationCommand -List $local -Seen $seen -Command $command
    }
    return @($local)
}

# Purpose: Separate the timing of remote acceptance from local verification coverage.
# Inputs: Checkpoint is intermediate/final; Scope and workflow counts describe required remote gates.
# Outputs: Returns explicit pending/final wait policy; no test or audit requirement is removed.
function Get-FlitzZipWorkflowWaitPolicy {
    param(
        [ValidateSet('intermediate', 'final')][string]$Checkpoint,
        [Parameter(Mandatory = $true)]$Scope,
        [int]$WorkflowCount,
        [int]$LongRunningCount
    )
    $hasRemoteGates = ($WorkflowCount -gt 0 -or $LongRunningCount -gt 0)
    $isIntermediate = ($Checkpoint -eq 'intermediate')
    $reasons = @()
    if ($Scope.touchesWorkflow) { $reasons += 'workflow or scanner configuration changed' }
    if ($Scope.touchesVerification) { $reasons += 'verification tooling, MCP, or agent skills changed' }
    if ($Scope.fullEscalationRequired) { $reasons += 'full verification escalation is required' }
    return [pscustomobject][ordered]@{
        checkpoint = $Checkpoint
        immediateRequired = ($hasRemoteGates -and -not $isIntermediate)
        deferAllowed = $isIntermediate
        recommendedMode = if (-not $hasRemoteGates) { 'none' } elseif ($isIntermediate) { 'opportunistic' } else { 'final' }
        finalRequired = $hasRemoteGates
        longRunningNormallyDeferred = ($LongRunningCount -gt 0 -and $isIntermediate)
        reasons = @($reasons)
    }
}

# Purpose: Identify the offline tool-contract lane without admitting product or timing commands.
# Inputs: One trusted planner command descriptor. Outputs: True only for mechanism contracts or MCP syntax.
function Test-FlitzZipToolContractCommand {
    param([Parameter(Mandatory = $true)]$Command)
    return $Command.id -notin @('unit-tests', 'zstd-sanitizer-tests') -and
        ($Command.id -match '(-tests|-test|-contracts)$' -or $Command.id -eq 'mcp-python-compile')
}

# Purpose: Build a targeted local and post-push verification plan from changed paths.
# Inputs: ChangedPath or git range describes the change; SuspectGlobalBug forces full local coverage;
#         Checkpoint controls only when remote acceptance blocks development (safe default: final).
# Outputs: Returns scope, required/manual commands, workflows, audit requirements and checkpoint policy.
function Get-FlitzZipVerificationPlan {
    param(
        [string[]]$ChangedPath = @(),
        [string]$BaseRef = "",
        [string]$HeadRef = "HEAD",
        [switch]$IncludeUntracked,
        [switch]$SuspectGlobalBug,
        [ValidateSet('intermediate', 'final')][string]$Checkpoint = 'final'
    )
    $paths = Get-FlitzZipChangedPath -ChangedPath $ChangedPath -BaseRef $BaseRef -HeadRef $HeadRef -IncludeUntracked:$IncludeUntracked
    $scope = Get-FlitzZipVerificationScope -ChangedPath $paths -SuspectGlobalBug:$SuspectGlobalBug
    $adapterAliases = @($scope.unknownPaths | Where-Object { Test-FlitzZipCommerceAdapterPathFamily -Path $_ })
    $userRootUnknown = @($scope.unknownPaths | Where-Object { Test-FlitzZipCleanUserRootPathFamily -Path $_ })
    $win32ReadOnlyUnknown = @($scope.unknownPaths | Where-Object { Test-FlitzZipWin32ReadOnlyPathFamily -Path $_ })
    if ($adapterAliases.Count -or $userRootUnknown.Count -or $win32ReadOnlyUnknown.Count -or
        ($scope.requiresClassificationReview -and -not $SuspectGlobalBug.IsPresent)) {
        throw "Classify these changed paths before selecting component checks: $($scope.unknownPaths -join ', ')"
    }
    $touchesBenchmarkGraph = Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^tools/(executable_path|test_executable_path)\.py$',
        '^docs/benchmarks/data/', '^resources/benchmarks/',
        '^docs/(benchmarks/README|neutron-public-corpus-benchmark)\.md$',
        '^docs/(comparative-benchmark-methodology|benchmark-permissions|benchmark-research)\.md$',
        '^tools/(neutron_corpus_(benchmark|ipc)|test_neutron_corpus_benchmark)\.py$',
        '^tools/(render_.*graph|test_.*graph|run_archive_comparison|test_archive_comparison|benchmark_comparators|test_benchmark_comparators|benchmark_cache|test_benchmark_cache)\.py$',
        '^tools/benchmark_permissions\.json$'
    )
    $local = @(Get-FlitzZipLocalVerificationCommand -Scope $scope -Paths $paths -TouchesBenchmarkGraph $touchesBenchmarkGraph)
    $manual = New-Object System.Collections.ArrayList
    $manualSeen = New-Object "System.Collections.Generic.HashSet[string]" ([System.StringComparer]::OrdinalIgnoreCase)

    if ($scope.touchesPerformance -or $scope.fullEscalationRequired) {
        $benchmarkExpression = "& './tools/bench.ps1' -Configuration Release -SizeMiB 10240 -Profile Mixed -CompressionLevel 5 -Iterations 1 -BlockSizeKiB 256,512,1024,2048,4096,8192,16384"
        Add-FlitzZipVerificationCommand -List $manual -Seen $manualSeen -Command (Get-FlitzZipVerificationCommand -Id "ram-benchmark-sweep" -Stage "local" -Executable "powershell" -Arguments @("-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", $benchmarkExpression) -Reason "performance-sensitive changes need the RAM-only CPU/GPU benchmark sweep before making speed claims" -Requirement "manual")
    }

    $workflows = New-Object System.Collections.ArrayList
    $longRunningWorkflows = New-Object System.Collections.ArrayList
    $workflowSeen = New-Object "System.Collections.Generic.HashSet[string]" ([System.StringComparer]::OrdinalIgnoreCase)
    $longRunningSeen = New-Object "System.Collections.Generic.HashSet[string]" ([System.StringComparer]::OrdinalIgnoreCase)
    $hostedNative = Get-FlitzZipHostedWorkflowSelection -Paths $paths -Full:$scope.fullEscalationRequired
    foreach ($pair in @(
        @('zstd-sanitizers', (@($local | Where-Object { $_.id -eq 'zstd-sanitizer-tests' }).Count -gt 0)),
        @("component-contracts", (@($local | Where-Object { Test-FlitzZipToolContractCommand -Command $_ }).Count -gt 0)),
        @("lint", ($scope.touchesLintSurface -or $scope.touchesWorkflow -or $scope.touchesVerification -or $scope.fullEscalationRequired)),
        @("benchmark-graph", ($touchesBenchmarkGraph -or $scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $paths -Pattern @('^\.github/workflows/benchmark-graph\.yml$', '^tools/(native_build_(provenance|receipt)|test_native_build_(provenance|receipt))\.py$')))),
        @('cpu-package-validation', (Test-FlitzZipAnyPath -Path $paths -Pattern @(
            '^\.github/workflows/cpu-package-validation\.yml$', '^CMakeLists\.txt$',
            '^tools/research/',
            '^docs/(cli|native-flzip-format|native-structured-block|native-lzma2-block|native-ppmd-block|development/release-implementation-plan)\.md$',
            '^src/app/(restore_accessibility|restore_automation|extract_preview|queue_metadata|settings_json)\.[^/]+$',
            '^src/app/(extract_preflight|local_time|keyboard_focus|dropdown_layout|navigation_rail|settings_storage)\.hpp$',
            '^src/app/(settings_file\.cpp|main_window[^/]*)$',
            '^src/cli/(main\.cpp|(format|inspection|json|statistics|usage|verification)_output\.hpp)$',
            '^src/core/(archive|archive_blocks|archive_block_types|archive_block_version|archive_index|archive_index_codec|archive_index_lanes|archive_history_index|archive_history_decode|archive_history_encode|archive_inspection|archive_encode_batch|decoded_chunk|archive_format|archive_operations|file_manifest|file_publish|integrity|path_safety)\.[^/]+$',
            '^src/core/structured/', '^src/core/(lzma2|ppmd)_[^/]+$', '^src/zstd/zstd_(runtime|prefix_codec)\.[^/]+$', '^src/gpu/gpu_codec\.[^/]+$',
            '^src/core/(archive_file_reuse|archive_member_selection)\.hpp$',
            '^src/cab/',
            '^src/(sevenzip/sevenzip_adapter|wim/wim_adapter|zip/zip_adapter)\.[^/]+$', '^third_party/lzma_sdk/C/7zDec\.c$', '^third_party/miniz/miniz_tinfl\.[^/]+$',
            '^tests/cpp/native_accessibility_apartment\.hpp$',
            '^tests/cpp/test_(archive_format|archive_roundtrip|archive_block_version|archive_metadata_failures|structured_codec|lag16|packed_archive|compact_index|zstd_prefix|history_archive|lzma2_codec|ppmd_codec|cab_compat|file_manifest|integrity|main_window_extraction|main_window_automation|path_safety|queue_metadata|log_retention|settings_migration|sevenzip_compat|wim_compat|zip_compat)\.cpp$',
            '^tools/native_wire_interop\.py$', '^tools/FlitzZip\.GuiSmoke\.[^/]+\.psm1$',
            '^tools/(build|format_matrix_smoke|gui_smoke|install_wix|package|package_runtime|process_environment|test|test_cpu_distribution|version)\.ps1$',
            '^tools/msi_(database|process)\.psm1$',
            '^cmake/(NativeSdkEncoders\.cmake|FlitzZipMsiVersion\.cmake|flitzzip_wix_patch\.xml|flitzzip_desktop_shortcut\.wxs)$'))),
        @('windows-ci', $hostedNative.windows),
        @('rocm-qualification', $hostedNative.rocm),
        @("security", ($scope.touchesCpp -or $scope.touchesProductionSource -or $scope.touchesSecurityBoundary -or $scope.touchesWorkflow -or $scope.touchesPackaging -or $scope.touchesVerification -or $scope.fullEscalationRequired)),
        @("greenbone-openvas-vulnetix", ($scope.fullEscalationRequired -or (Test-FlitzZipAnyPath -Path $paths -Pattern @('^\.github/openvas/', '^\.github/workflows/greenbone-openvas-(vulnetix|live)\.yml$', '^\.github/requirements/requirements-gvm-tools-linux\.txt$')))),
        @("scorecard", ($scope.touchesWorkflow -or $scope.fullEscalationRequired))
    )) {
        if ($pair[1] -and $workflowSeen.Add([string]$pair[0])) {
            [void]$workflows.Add([string]$pair[0])
        }
    }
    $touchesHostedFuzzInputs = Test-FlitzZipAnyPath -Path $paths -Pattern @(
        '^\.github/workflows/fuzzing\.yml$', '^\.clusterfuzzlite/', '^fuzz/', '^tools/test_fuzz_build\.py$',
        '^src/(core|ar|arc|arj|cab|cpio|gzip|iso|lha|lzip|lzma|macbinary|rpm|sevenzip|xar)/',
        '^third_party/(miniz|lzma_sdk|lhasa)/'
    )
    if (($touchesHostedFuzzInputs -or $scope.fullEscalationRequired) -and $longRunningSeen.Add("fuzzing")) {
        [void]$longRunningWorkflows.Add("fuzzing")
    }

    $postPushAuditRequired = $workflowSeen.Contains('security')
    $waitPolicy = Get-FlitzZipWorkflowWaitPolicy -Checkpoint $Checkpoint -Scope $scope `
        -WorkflowCount $workflows.Count -LongRunningCount $longRunningWorkflows.Count

    return [pscustomobject][ordered]@{
        scope = $scope
        requiredLocalCommands = @($local)
        manualLocalCommands = @($manual)
        postPushWorkflows = @($workflows)
        longRunningPostPushWorkflows = @($longRunningWorkflows)
        allPostPushWorkflows = @(@($workflows) + @($longRunningWorkflows))
        postPushAuditRequired = $postPushAuditRequired
        workflowWaitPolicy = $waitPolicy
        generatedAtUtc = [DateTime]::UtcNow.ToString("o")
    }
}

# Purpose: Invoke one curated verification command from a plan.
# Inputs: `Command` is produced by `Get-FlitzZipVerificationPlan`.
# Outputs: Throws on insufficient RAM or a non-zero exit; correctness children inherit below-normal priority.
function Invoke-FlitzZipVerificationCommand {
    param([Parameter(Mandatory = $true)]$Command)

    Push-Location $Script:FlitzZipVerificationRepoRoot
    try {
        Write-Output "verification command=$($Command.id) reason=$($Command.reason)"
        if ($Command.id -in @('release-build', 'unit-tests', 'short-fuzz-smoke', 'gui-smoke', 'package-smoke')) {
            $available = Get-FlitzZipAvailableMemoryMiB
            $budget = Resolve-FlitzZipLocalMemoryBudget -AvailableMiB $available
            Write-Output "local resource admission available_mib=$available budget_mib=$budget"
        }
        if ($Command.id -eq 'ram-benchmark-sweep') {
            & $Command.executable @($Command.arguments)
        } else {
            Invoke-FlitzZipBackgroundWork { & $Command.executable @($Command.arguments) }
        }
        $exitCode = $LASTEXITCODE
        if ($exitCode -ne 0) {
            throw "Verification command '$($Command.id)' failed with exit code $exitCode."
        }
    } finally {
        Pop-Location
    }
}

Export-ModuleMember -Function `
    ConvertTo-FlitzZipRelativePath, `
    Select-FlitzZipUniquePath, `
    Get-FlitzZipChangedPath, `
    Test-FlitzZipAnyPath, `
    Test-FlitzZipAllPath, `
    Get-FlitzZipVerificationScope, `
    Get-FlitzZipVerificationPlan, `
    Get-FlitzZipVerificationCommand, `
    Get-FlitzZipHostedWorkflowSelection, `
    Get-FlitzZipHostedNativePlan, `
    Get-FlitzZipNativeCiEvent, `
    Invoke-FlitzZipHostedNativeTest, `
    Assert-FlitzZipCpuValidationReceipt, `
    Test-FlitzZipToolContractCommand, `
    Get-FlitzZipToolVerificationCommand, `
    Invoke-FlitzZipVerificationCommand
