$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "flitzzip_verification.psm1") -Force

# Purpose: Throw a readable assertion failure for verification selector tests.
# Inputs: `Condition` is the assertion result and `Message` describes the expected behavior.
# Outputs: Throws when `Condition` is false.
function Assert-Selector {
    param(
        [bool]$Condition,
        [Parameter(Mandatory = $true)][string]$Message
    )

    if (-not $Condition) {
        throw "verification selector assertion failed: $Message"
    }
}

# Purpose: Return command ids from a verification plan.
# Inputs: `Plan` is produced by `Get-FlitzZipVerificationPlan`.
# Outputs: Returns local required command ids.
function Get-RequiredCommandId {
    param([Parameter(Mandatory = $true)]$Plan)

    return @($Plan.requiredLocalCommands | ForEach-Object { $_.id })
}

# Every owned CMake input accepted by lint routing must actually select that lane,
# including tests and newly introduced modules outside the top-level cmake folder.
foreach ($cmakePath in @('tests/cmake/test_zstd_probe_outputs.cmake',
        'tests/zstd/ProbeOutput.cmake', 'tools/fixture.cmake',
        'tests/fixture/CMakeLists.txt')) {
    $cmakeLintPlan = Get-FlitzZipVerificationPlan -ChangedPath @($cmakePath)
    Assert-Selector ('language-lint' -in (Get-RequiredCommandId $cmakeLintPlan)) "owned CMake input requires lint: $cmakePath"
}

foreach ($lintInput in @('.github/requirements/requirements-lint-windows.in',
        '.github/requirements/requirements-lint-windows.txt')) {
    $lintInputPlan = Get-FlitzZipVerificationPlan -ChangedPath @($lintInput)
    Assert-Selector ($lintInputPlan.scope.touchesLintSurface -and
        'language-lint' -in (Get-RequiredCommandId $lintInputPlan)) "lint dependency input must execute its local consumer: $lintInput"
    Assert-Selector (@($lintInputPlan.requiredLocalCommands | Where-Object {
        $_.id -in @('release-build', 'unit-tests', 'gui-smoke', 'package-smoke')
    }).Count -eq 0) "lint dependency input must not rebuild or execute unrelated native products: $lintInput"
}

# Purpose: Admit the unfiltered Windows push and ordinary PR path list; other workflows retain their shared alias.
# Inputs: Fixed workflow identity and source text. Outputs: The ordered owned path-list match or assertion refusal.
function Get-OwnedWorkflowPathFilter {
    param([string]$Workflow, [string]$Text)

    if ($Workflow -ceq 'windows-ci') {
        $filter = [regex]::Match($Text, '(?m)^  push:\r?\n  pull_request:\r?\n    paths:\r?\n(?<paths>(?:      - [^\r\n]+\r?\n)+)')
        Assert-Selector ($filter.Success -and -not $Text.Contains('&native-inputs') -and
            -not $Text.Contains('*native-inputs')) 'Windows push is unfiltered; the affected PR filter must remain exact and unanchored'
    } else {
        $filter = [regex]::Match($Text, '(?m)^    paths: &(?<anchor>[\w-]+)\r?\n(?<paths>(?:      - [^\r\n]+\r?\n)+)')
        Assert-Selector $filter.Success "owned workflow must declare a bounded anchored filter: $Workflow"
        $alias = "    paths: *$($filter.Groups['anchor'].Value)"
        Assert-Selector ($Text.Contains($alias)) "push and PR must share the same filter: $Workflow"
    }
    return $filter
}

# Purpose: Apply the exact Windows PR path list, including its ordered direct HIP exclusion.
# Inputs: The admitted path-list match and changed path. Outputs: PR-only admission, not the unconditional main push.
function Test-OwnedWindowsPrPath {
    param([System.Text.RegularExpressions.Match]$Filter, [string]$Path)

    $admitted = $false
    foreach ($line in ($Filter.Groups['paths'].Value -split '\r?\n')) {
        if (-not $line) { continue }
        $glob = $line.Substring(8).Trim("'")
        $negative = $glob.StartsWith('!')
        if ($negative) { $glob = $glob.Substring(1) }
        Assert-Selector ($glob -notmatch '[!\[\]?]') 'Windows PR fixture reader supports only owned literal/star globs'
        $pattern = [regex]::Escape($glob).Replace('\*\*', 'DOUBLE_STAR').Replace('\*', '[^/]*').Replace('DOUBLE_STAR', '.*')
        if ($Path -cmatch ('^' + $pattern + '$')) { $admitted = -not $negative }
    }
    return $admitted
}

$ownedWindowsPrFixture = "  push:`n  pull_request:`n    paths:`n      - src/**`n      - '!src/gpu/*.hip.cpp'`n"
foreach ($ownedNewLine in @("`n", "`r`n")) {
    $ownedFixture = $ownedWindowsPrFixture.Replace("`n", $ownedNewLine)
    $ownedFound = Get-OwnedWorkflowPathFilter windows-ci $ownedFixture
    Assert-Selector ($ownedFound.Groups['paths'].Value -ceq ("      - src/**" + $ownedNewLine + "      - '!src/gpu/*.hip.cpp'" + $ownedNewLine)) 'ordinary Windows PR path list preserves exact ordered exclusions'
    Assert-Selector (Test-OwnedWindowsPrPath $ownedFound 'src/core/checksum.hpp') 'Windows PR positive source path admitted'
    Assert-Selector (-not (Test-OwnedWindowsPrPath $ownedFound 'src/gpu/hip_codec.hip.cpp')) 'Windows PR direct HIP source exclusion retained'
    Assert-Selector (Test-OwnedWindowsPrPath $ownedFound 'src/gpu/nested/hip_codec.hip.cpp') 'Windows PR single-star exclusion does not span a nested slash'
    Assert-Selector (-not (Test-OwnedWindowsPrPath $ownedFound 'docs/unrelated.md')) 'Windows PR unrelated path remains excluded'
}
foreach ($ownedInvalid in @(
    $ownedWindowsPrFixture.Replace('    paths:', '    paths: &native-inputs'),
    $ownedWindowsPrFixture.Replace('    paths:', '    paths: *native-inputs'),
    $ownedWindowsPrFixture.Replace("  push:`n", "  push:`n    paths:`n      - src/**`n"),
    $ownedWindowsPrFixture.Replace("      - src/**`n      - '!src/gpu/*.hip.cpp'`n", ''),
    ($ownedWindowsPrFixture + "# Unexpected alias *native-inputs`n")
)) {
    $ownedRefused = $false
    try { $null = Get-OwnedWorkflowPathFilter windows-ci $ownedInvalid }
    catch {
        if ($_.Exception.Message -cne 'verification selector assertion failed: Windows push is unfiltered; the affected PR filter must remain exact and unanchored') { throw }
        $ownedRefused = $true
    }
    Assert-Selector $ownedRefused 'invalid Windows push/PR path-list fixture refused'
}
$ownedSharedFixture = "  push:`n    paths: &shared-inputs`n      - src/**`n  pull_request:`n    paths: *shared-inputs`n"
$ownedSharedFound = Get-OwnedWorkflowPathFilter rocm-qualification $ownedSharedFixture
Assert-Selector ($ownedSharedFound.Groups['anchor'].Value -ceq 'shared-inputs' -and
    $ownedSharedFound.Groups['paths'].Value -ceq "      - src/**`n") 'other workflow retains shared push/PR alias path list'
$ownedSharedRefused = $false
try { $null = Get-OwnedWorkflowPathFilter rocm-qualification ($ownedSharedFixture.Replace('*shared-inputs', '*foreign-inputs')) }
catch {
    if ($_.Exception.Message -cne 'verification selector assertion failed: push and PR must share the same filter: rocm-qualification') { throw }
    $ownedSharedRefused = $true
}
Assert-Selector $ownedSharedRefused 'other workflow rejects a missing matching alias'

# Purpose: Read the affected PR path filter from the owned workflow fixtures.
# Inputs: Repository-relative workflow name and a candidate changed path.
# Outputs: Returns PR path admission (ordered Windows exclusions or existing shared positive globs); Windows push coverage is separate.
function Test-OwnedWorkflowPathFilter {
    param([string]$Workflow, [string]$Path)

    $root = Split-Path -Parent $PSScriptRoot
    $source = Get-Content -LiteralPath (Join-Path $root ".github/workflows/$Workflow.yml") -Raw
    $filter = Get-OwnedWorkflowPathFilter $Workflow $source
    if ($Workflow -ceq 'windows-ci') {
        return Test-OwnedWindowsPrPath $filter $Path
    }
    foreach ($line in ($filter.Groups['paths'].Value -split '\r?\n')) {
        if (-not $line) { continue }
        $glob = $line.Substring(8)
        # Admit this exact trigger-only ASCII case roster, not generic bracket syntax.
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]/**'") {
            if ($Path -cmatch '^([cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT])/') { return $true }
            continue
        }
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[cC][rR][eE][aA][tT][eE]/**'") {
            if ($Path -cmatch '^([cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[cC][rR][eE][aA][tT][eE])/') { return $true }
            continue
        }
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[rR][eE][sS][eE][aA][rR][cC][hH]/**'") {
            if ($Path -cmatch '^([rR][eE][sS][eE][aA][rR][cC][hH])/') { return $true }
            continue
        }
        # The optional graph prefix and its checker are ASCII trigger-only families.
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[uU][sS][eE][rR]_[rR][oO][oO][tT]/**'") {
            if ($Path -cmatch '^[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[uU][sS][eE][rR]_[rR][oO][oO][tT]/') { return $true }
            continue
        }
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[tT][oO][oO][lL][sS]/[tT][eE][sS][tT]_[cC][lL][eE][aA][nN]_[uU][sS][eE][rR]_[rR][oO][oO][tT]_[gG][rR][aA][pP][hH]_[cC][oO][nN][tT][rR][aA][cC][tT].[pP][yY]'") {
            if ($Path -cmatch '^[tT][oO][oO][lL][sS]/[tT][eE][sS][tT]_[cC][lL][eE][aA][nN]_[uU][sS][eE][rR]_[rR][oO][oO][tT]_[gG][rR][aA][pP][hH]_[cC][oO][nN][tT][rR][aA][cC][tT]\.[pP][yY]$') { return $true }
            continue
        }
        # The distinct Win32 source graph owns precisely these two trigger globs.
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[uU][sS][eE][rR]_[rR][oO][oO][tT]_[wW][iI][nN]32/**'") {
            if ($Path -cmatch '^[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[uU][sS][eE][rR]_[rR][oO][oO][tT]_[wW][iI][nN]32/') { return $true }
            continue
        }
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[tT][oO][oO][lL][sS]/[tT][eE][sS][tT]_[cC][lL][eE][aA][nN]_[wW][iI][nN]32_[rR][eE][aA][dD][oO][nN][lL][yY]_[gG][rR][aA][pP][hH]_[cC][oO][nN][tT][rR][aA][cC][tT].[pP][yY]'") {
            if ($Path -cmatch '^[tT][oO][oO][lL][sS]/[tT][eE][sS][tT]_[cC][lL][eE][aA][nN]_[wW][iI][nN]32_[rR][eE][aA][dD][oO][nN][lL][yY]_[gG][rR][aA][pP][hH]_[cC][oO][nN][tT][rR][aA][cC][tT]\.[pP][yY]$') { return $true }
            continue
        }
        # Exactly two additional GUI trigger-only prefix globs.
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[uU][sS][eE][rR]_[rR][oO][oO][tT]_[wW][iI][nN]32_[gG][uU][iI]/**'") {
            if ($Path -cmatch '^[cC][lL][eE][aA][nN]_[pP][rR][oO][dD][uU][cC][tT]_[uU][sS][eE][rR]_[rR][oO][oO][tT]_[wW][iI][nN]32_[gG][uU][iI]/') { return $true }
            continue
        }
        if ($Workflow -ceq 'component-contracts' -and
            $glob -ceq "'[iI][nN][cC][lL][uU][dD][eE]/[fF][lL][iI][tT][zZ]/[uU][iI]/**'") {
            if ($Path -cmatch '^[iI][nN][cC][lL][uU][dD][eE]/[fF][lL][iI][tT][zZ]/[uU][iI]/') { return $true }
            continue
        }
        # The exact adapter and product-operation paths have ASCII case-family trigger-only globs.
        if ($Workflow -ceq 'component-contracts' -and $glob -cin @(
                "'[iI][nN][cC][lL][uU][dD][eE]/[fF][lL][iI][tT][zZ]/[cC][oO][mM][mM][eE][rR][cC][eE]/[sS][tT][oO][rR][eE]_[eE][nN][tT][iI][tT][lL][eE][mM][eE][nN][tT]_[aA][dD][aA][pP][tT][eE][rR]_[rR]0.[hH][pP][pP]'",
                "'[tT][eE][sS][tT][sS]/[sS][tT][oO][rR][eE]_[eE][nN][tT][iI][tT][lL][eE][mM][eE][nN][tT]_[aA][dD][aA][pP][tT][eE][rR]_[rR]0_[tT][eE][sS][tT][sS].[cC][pP][pP]'",
                "'[tT][eE][sS][tT][sS]/[sS][tT][oO][rR][eE]_[pP][rR][oO][dD][uU][cC][tT]_[oO][pP][eE][rR][aA][tT][iI][oO][nN]_[pP][oO][lL][iI][cC][yY]_[rR]0_[tT][eE][sS][tT][sS].[cC][pP][pP]'",
                "'[iI][nN][cC][lL][uU][dD][eE]/[fF][lL][iI][tT][zZ]/[cC][oO][mM][mM][eE][rR][cC][eE]/[sS][tT][oO][rR][eE]_[pP][rR][oO][dD][uU][cC][tT]_[oO][pP][eE][rR][aA][tT][iI][oO][nN]_[pP][oO][lL][iI][cC][yY]_[rR]0.[hH][pP][pP]'")) {
            $shape = $glob.Substring(1, $glob.Length - 2).Replace('.', '\.')
            if ($Path -cmatch ('^' + $shape + '$')) { return $true }
            continue
        }
        Assert-Selector ($glob -notmatch '[!\[\]?]') "fixture reader supports only owned positive literal/star globs: $Workflow"
        if ($Path -clike $glob) { return $true }
    }
    return $false
}

# Purpose: Test that a plan contains a required local command id.
# Inputs: `Plan` is a verification plan and `Id` is the expected command id.
# Outputs: Returns true when the command is present.
function Test-RequiredCommand {
    param(
        [Parameter(Mandatory = $true)]$Plan,
        [Parameter(Mandatory = $true)][string]$Id
    )

    return @($Plan.requiredLocalCommands | Where-Object { $_.id -eq $Id }).Count -gt 0
}

# Purpose: Test that a plan selects a post-push workflow.
# Inputs: `Plan` is a verification plan and `Name` is the expected workflow name.
# Outputs: Returns true when the workflow is selected.
function Test-Workflow {
    param(
        [Parameter(Mandatory = $true)]$Plan,
        [Parameter(Mandatory = $true)][string]$Name
    )

    return @($Plan.postPushWorkflows | Where-Object { $_ -eq $Name }).Count -gt 0
}

# Existing and optional isolated commerce CTest source roles are exact native/security/contract inputs.
foreach ($commercePath in @('include/flitz/commerce/store_entitlement_gate.hpp',
        'include/flitz/commerce/store_feature_policy.hpp', 'include/flitz/commerce/store_provider_owner_model.hpp',
        'tests/store_entitlement_gate_tests.cpp', 'tests/store_feature_policy_tests.cpp',
        'tests/store_provider_owner_model_tests.cpp', 'tests/commerce/CMakeLists.txt',
        'include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
        'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')) {
    $commercePlan = Get-FlitzZipVerificationPlan -ChangedPath @($commercePath)
    Assert-Selector (-not $commercePlan.scope.requiresClassificationReview -and
        $commercePlan.scope.touchesCpp -and $commercePlan.scope.touchesNativeBuildInputs -and
        $commercePlan.scope.touchesLintSurface -and $commercePlan.scope.touchesSecurityBoundary) "Exact commerce source role: $commercePath"
    foreach ($id in @('release-build', 'unit-tests', 'language-lint', 'security-scan',
            'native-build-receipt-tests', 'native-selection-contracts', 'native-ci-contracts')) {
        Assert-Selector (Test-RequiredCommand -Plan $commercePlan -Id $id) "Commerce role retains required consumer: $commercePath/$id"
    }
    foreach ($workflow in @('windows-ci', 'component-contracts', 'security', 'lint')) {
        Assert-Selector (Test-Workflow -Plan $commercePlan -Name $workflow) "Commerce role retains workflow: $commercePath/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $commercePath) "Commerce role must trigger offline contracts: $commercePath"
    $commerceCommand = @($commercePlan.requiredLocalCommands | Where-Object id -CEQ 'unit-tests')
    Assert-Selector ($commerceCommand.Count -eq 1 -and 'tools/test.ps1' -in $commerceCommand[0].arguments) "Commerce CTest must retain broad native execution: $commercePath"
}
# Newer commerce roles are ordinal exact; prior commerce paths retain their existing policy.
foreach ($adapterPair in @(
        @('include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'Include/flitz/commerce/store_entitlement_adapter_r0.hpp'),
        @('tests/store_entitlement_adapter_r0_tests.cpp', 'tests/Store_entitlement_adapter_r0_tests.cpp'),
        @('include/flitz/commerce/store_product_operation_policy_r0.hpp', 'Include/flitz/commerce/store_product_operation_policy_r0.hpp'),
        @('tests/store_product_operation_policy_r0_tests.cpp', 'tests/Store_product_operation_policy_r0_tests.cpp'))) {
    $exactAdapter = $adapterPair[0]
    $aliasAdapter = $adapterPair[1]
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'windows-ci' -Path $exactAdapter) `
        "Exact adapter reaches Windows build: $exactAdapter"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $aliasAdapter) `
        "Case alias still triggers review: $aliasAdapter"
    $aliasScope = Get-FlitzZipVerificationScope -ChangedPath @($aliasAdapter)
    Assert-Selector ($aliasScope.pathCount -eq 1 -and $aliasScope.requiresClassificationReview -and
        $aliasAdapter -cin $aliasScope.unknownPaths) "Adapter case alias alone stays HOLD: $aliasAdapter"
    foreach ($firstAdapter in @($exactAdapter, $aliasAdapter)) {
        $secondAdapter = if ($firstAdapter -ceq $exactAdapter) { $aliasAdapter } else { $exactAdapter }
        $scopeAdapter = Get-FlitzZipVerificationScope -ChangedPath @($firstAdapter, $secondAdapter)
        Assert-Selector ($scopeAdapter.pathCount -eq 2 -and $scopeAdapter.requiresClassificationReview -and
            $aliasAdapter -cin $scopeAdapter.unknownPaths -and $exactAdapter -cnotin $scopeAdapter.unknownPaths) `
            "Adapter exact and alias must both survive either input order: $firstAdapter"
        $rejectedAdapter = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath @($firstAdapter, $secondAdapter) | Out-Null }
        catch {
            if ($_.Exception.Message -like '*Classify these changed paths*' -and
                $_.Exception.Message.Contains($aliasAdapter)) { $rejectedAdapter = $true }
            else { throw }
        }
        Assert-Selector $rejectedAdapter "Adapter case alias may not select a plan: $firstAdapter"
        $rejectedAdapter = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath @($firstAdapter, $secondAdapter) -SuspectGlobalBug | Out-Null }
        catch {
            if ($_.Exception.Message -like '*Classify these changed paths*' -and
                $_.Exception.Message.Contains($aliasAdapter)) { $rejectedAdapter = $true }
            else { throw }
        }
        Assert-Selector $rejectedAdapter "Adapter case alias may not use global fallback: $firstAdapter"
    }
}
$ignoredPathChar = [string][char]0x00ad
foreach ($exactAdapter in @('include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
        'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')) {
    $prefix = if ($exactAdapter.Contains('entitlement_')) { 'entitlement_' } else { 'product_' }
    $ignoredAdapter = $exactAdapter.Replace($prefix, ($prefix + $ignoredPathChar))
    Assert-Selector ($ignoredAdapter -ieq $exactAdapter -and
        -not [StringComparer]::Ordinal.Equals($ignoredAdapter, $exactAdapter)) 'Invented linguistic alias is not ordinal.'
    foreach ($inputAdapter in @(@($ignoredAdapter, $exactAdapter), @($exactAdapter, $ignoredAdapter))) {
        $scopeAdapter = Get-FlitzZipVerificationScope -ChangedPath $inputAdapter
        Assert-Selector ($scopeAdapter.pathCount -eq 2 -and $scopeAdapter.requiresClassificationReview -and
            @($scopeAdapter.unknownPaths | Where-Object { [StringComparer]::Ordinal.Equals($_, $ignoredAdapter) }).Count -eq 1) `
            'New adapter linguistic alias survives mixed classification and remains unknown.'
        $rejectedAdapter = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath $inputAdapter -SuspectGlobalBug | Out-Null }
        catch {
            if ($_.Exception.Message -like '*Classify these changed paths*' -and
                $_.Exception.Message.Contains($ignoredAdapter)) { $rejectedAdapter = $true }
            else { throw }
        }
        Assert-Selector $rejectedAdapter 'Adapter linguistic alias may not select a global plan.'
    }
    $aloneAdapter = Get-FlitzZipVerificationScope -ChangedPath @($ignoredAdapter)
    Assert-Selector ($aloneAdapter.pathCount -eq 1 -and $aloneAdapter.requiresClassificationReview) `
        'Adapter linguistic alias alone remains unknown.'
}
foreach ($nearAdapter in @('include/flitz/commerce/store_entitlement_adapter_r0_extra.hpp',
        'include/flitz/commerce/store_product_operation_policy_r0_extra.hpp')) {
    $nearAdapterScope = Get-FlitzZipVerificationScope -ChangedPath @($nearAdapter)
    Assert-Selector ($nearAdapterScope.requiresClassificationReview -and
        $nearAdapter -cin $nearAdapterScope.unknownPaths) 'Near commerce header must not become a commerce role.'
    Assert-Selector (-not (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $nearAdapter)) `
        'The exact commerce trigger must not admit a near header.'
}
# The exact independent clean seed is its own mandatory source contract.
foreach ($cleanPath in @('clean_product/CMakeLists.txt', 'clean_product/flzip_raw_core.hpp',
        'clean_product/flzip_raw_core.cpp', 'clean_product/flzip_raw_contract.cpp',
        'clean_product/flzip_raw_v3_fixture_restore.hpp', 'clean_product/flzip_raw_cross_contract.cpp',
        'clean_product/flzip_raw_multi.hpp', 'clean_product/flzip_raw_multi.cpp',
        'clean_product/flzip_raw_multi_contract.cpp', 'clean_product/flzip_raw_extract.hpp',
        'clean_product/flzip_raw_extract.cpp', 'clean_product/flzip_raw_extract_controller.hpp',
        'clean_product/flzip_raw_extract_contract.cpp',
        'clean_product/flzip_raw_extract_native_tree.hpp',
        'clean_product/flzip_raw_extract_native_tree_contract.cpp',
        'clean_product/flzip_raw_extract_win32_directory_records.hpp',
        'clean_product/flzip_raw_extract_win32_directory_records_contract.cpp',
        'clean_product/flzip_raw_extract_win32_transport.hpp',
        'clean_product/flzip_raw_extract_win32_hosted_parent.hpp',
        'clean_product/flzip_raw_extract_win32_hosted_fixture.cpp',
        'clean_product/README.md', 'clean_product_create/CMakeLists.txt', 'clean_product_create/README.md',
        'clean_product_create/flzip_raw_create.hpp', 'clean_product_create/flzip_raw_create.cpp',
        'clean_product_create/flzip_raw_create_controller.hpp',
        'clean_product_create/flzip_raw_create_contract.cpp', 'clean_product_create/flzip_raw_create_native_shape.hpp',
        'clean_product_create/flzip_raw_create_native_shape_contract.cpp',
        'clean_product_create/flzip_raw_create_win32_records.hpp',
        'clean_product_create/flzip_raw_create_win32_records_contract.cpp',
        'clean_product_create/flzip_raw_create_win32_owner_policy.hpp',
        'clean_product_create/flzip_raw_create_win32_owner_policy_contract.cpp',
        'clean_product_create/flzip_raw_create_win32_transport.hpp',
        'clean_product_create/flzip_raw_create_win32_transport_compile_contract.cpp',
        'research/clean_archive_compression/CMakeLists.txt',
        'research/clean_archive_compression/README.md',
        'research/clean_archive_compression/flzip_compression_plan.hpp',
        'research/clean_archive_compression/flzip_compression_plan.cpp',
        'research/clean_archive_compression/flzip_compression_plan_contract.cpp',
        'research/clean_archive_compression/flzip_complete_archive.hpp',
        'research/clean_archive_compression/flzip_complete_archive.cpp',
        'research/clean_archive_compression/flzip_complete_archive_contract.cpp',
        'research/clean_raw_fill/CMakeLists.txt',
        'research/clean_raw_fill/README.md',
        'research/clean_raw_fill/flzip_raw_fill.hpp',
        'research/clean_raw_fill/flzip_raw_fill.cpp',
        'research/clean_raw_fill/flzip_raw_fill_contract.cpp',
        'research/clean_archive_transactions/CMakeLists.txt',
        'research/clean_archive_transactions/README.md',
        'research/clean_archive_transactions/flzip_decoded_roster.hpp',
        'research/clean_archive_transactions/flzip_decoded_roster.cpp',
        'research/clean_archive_transactions/flzip_decoded_roster_contract.cpp',
        'research/clean_archive_transactions/flzip_fill_transactions.hpp',
        'research/clean_archive_transactions/flzip_fill_transactions.cpp',
        'research/clean_archive_transactions/flzip_fill_transactions_contract.cpp')) {
    $cleanPlan = Get-FlitzZipVerificationPlan -ChangedPath @($cleanPath)
    Assert-Selector (-not $cleanPlan.scope.requiresClassificationReview -and
        $cleanPlan.scope.touchesCleanRawSeed -and $cleanPlan.scope.touchesLintSurface -and
        $cleanPlan.scope.touchesSecurityBoundary) "Exact original clean source role: $cleanPath"
    Assert-Selector (-not $cleanPlan.scope.touchesCpp -and -not $cleanPlan.scope.touchesNativeBuildInputs -and
        -not $cleanPlan.scope.touchesProductionSource -and -not $cleanPlan.scope.touchesPackaging) "Clean source does not become legacy build input: $cleanPath"
    foreach ($id in @('clean-raw-seed-contracts', 'language-lint', 'scanner-preflight', 'security-scan',
            'verification-selector-self-test', 'ci-tool-contracts-tests', 'lint-routing-tests')) {
        Assert-Selector (Test-RequiredCommand -Plan $cleanPlan -Id $id) "Clean source retains required contract: $cleanPath/$id"
    }
    $cleanContract = @($cleanPlan.requiredLocalCommands | Where-Object id -CEQ 'clean-raw-seed-contracts')
    Assert-Selector ($cleanContract.Count -eq 1 -and ($cleanContract[0].arguments -join '|') -ceq
        '-3|-B|-m|unittest|tools.test_clean_raw_seed_contract|tools.test_clean_raw_create_contract') "Both exact clean source contracts are selected: $cleanPath"
    foreach ($id in @('release-build', 'unit-tests', 'package-smoke', 'installer-authoring-contracts', 'msi-version-contracts')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $cleanPlan -Id $id)) "Clean-only must not admit legacy or MSI: $cleanPath/$id"
    }
    foreach ($workflow in @('component-contracts', 'security', 'lint')) {
        Assert-Selector (Test-Workflow -Plan $cleanPlan -Name $workflow) "Clean role retains workflow: $cleanPath/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $cleanPath) "Clean role must trigger its mandatory source contracts: $cleanPath"
}
# The own seed contract and its exact route controls are mutually tested source dependencies.
foreach ($cleanControl in @('tools/test_clean_raw_seed_contract.py', 'tools/test_clean_raw_create_contract.py',
        'tools/flitzzip_verification.psm1',
        'tools/test_verification_selector.ps1')) {
    $controlPlan = Get-FlitzZipVerificationPlan -ChangedPath @($cleanControl)
    Assert-Selector (-not $controlPlan.scope.requiresClassificationReview -and
        -not $controlPlan.scope.fullEscalationRequired) "Exact clean source control remains a focused route: $cleanControl"
    foreach ($id in @('clean-raw-seed-contracts', 'verification-selector-self-test', 'ci-tool-contracts-tests',
            'lint-routing-tests')) {
        Assert-Selector (Test-RequiredCommand -Plan $controlPlan -Id $id) "Clean source control tests all related routing contracts: $cleanControl/$id"
    }
    foreach ($id in @('release-build', 'unit-tests', 'package-smoke', 'installer-authoring-contracts', 'msi-version-contracts')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $controlPlan -Id $id)) "Clean control-only must not admit legacy or MSI: $cleanControl/$id"
    }
}
# The complete user-root graph uses a separate exact source-only lane.
$userRootPaths = @(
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
foreach ($path in $userRootPaths) {
    $plan = Get-FlitzZipVerificationPlan -ChangedPath $path
    if (-not $plan.scope.touchesCleanUserRoot -or -not $plan.scope.touchesLintSurface -or
        -not $plan.scope.touchesSecurityBoundary -or $plan.scope.requiresClassificationReview -or
        $plan.scope.touchesCpp -or $plan.scope.touchesProductionSource -or
        $plan.scope.touchesNativeBuildInputs -or $plan.scope.touchesPackaging) {
        throw "User-root graph must remain source-only: $path"
    }
    $commands = @($plan.requiredLocalCommands | Where-Object {
        [StringComparer]::Ordinal.Equals($_.id, 'clean-user-root-graph-source-contracts')
    })
    if ($commands.Count -ne 1 -or $commands[0].executable -cne 'py' -or
        ($commands[0].arguments -join '|') -cne '-3|-B|-m|unittest|tools.test_clean_user_root_graph_contract') {
        throw "Required exact graph source contract missing: $path"
    }
    foreach ($id in @('language-lint', 'scanner-preflight', 'security-scan',
            'verification-selector-self-test', 'ci-tool-contracts-tests', 'lint-routing-tests')) {
        Assert-Selector (Test-RequiredCommand -Plan $plan -Id $id) "Graph retains required contract: $path/$id"
    }
    foreach ($workflow in @('component-contracts', 'security', 'lint')) {
        Assert-Selector (Test-Workflow -Plan $plan -Name $workflow) "Graph retains workflow: $path/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path) "Graph role must trigger source contracts: $path"
    foreach ($id in @('unit-tests', 'release-build', 'gui-smoke', 'package-smoke',
            'installer-authoring-contracts', 'msi-version-contracts', 'short-fuzz-smoke', 'ram-benchmark-sweep')) {
        if ($id -cin @($plan.requiredLocalCommands.id)) { throw "Legacy command $id selected: $path" }
    }
}
foreach ($rawRole in @('clean_product/flzip_raw_multi.cpp', 'clean_product/flzip_raw_multi.hpp',
        'clean_product_create/flzip_raw_create.cpp', 'clean_product_create/flzip_raw_create.hpp',
        'clean_product_create/flzip_raw_create_controller.hpp')) {
    $graphPlan = Get-FlitzZipVerificationPlan -ChangedPath $rawRole
    if ('clean-user-root-graph-source-contracts' -cnotin @($graphPlan.requiredLocalCommands.id)) {
        throw "Graph must recheck the existing exact Raw donor: $rawRole"
    }
}
$ignoredGraphChar = [string][char]0x00ad
$asciiGraphForeign = @('clean_product_user_root/foreign.hpp',
    'Clean_Product_User_Root/flzip_clean_cli.cpp', 'clean_product_user_root/Flzip_clean_cli.cpp',
    'clean_product_user_root/flzip_clean_cli.cpp.bak', 'Tools/test_clean_user_root_graph_contract.py',
    'clean_product_user_root/Flzip_user_root_join_records.hpp',
    'clean_product_user_root/flzip_user_root_create_handoff_native.cpp')
foreach ($foreign in $asciiGraphForeign) {
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $foreign) "Graph alias must trigger classification HOLD: $foreign"
}
$graphForeign = $asciiGraphForeign + @('clean_product_user_root',
    ('tools/test_clean_user_root_graph_contract.py'.Replace('user_', ('user_' + $ignoredGraphChar))),
    ('clean_product_user_root/flzip_clean_cli.cpp'.Replace('clean_', ('clean_' + $ignoredGraphChar))),
    ('clean_product_user_root/flzip_user_root_join_records.hpp'.Replace('join_', ('join_' + $ignoredGraphChar))))
foreach ($foreign in $graphForeign) {
    $foreignScope = Get-FlitzZipVerificationScope -ChangedPath $foreign
    if (-not $foreignScope.requiresClassificationReview -or $foreignScope.touchesCleanUserRoot -or
        @($foreignScope.unknownPaths | Where-Object { [StringComparer]::Ordinal.Equals($_, $foreign) }).Count -ne 1) {
        throw "Unknown graph role or alias admitted: $foreign"
    }
    foreach ($ordered in @(
        @{ Paths = @('clean_product_user_root/flzip_clean_cli.cpp', $foreign) },
        @{ Paths = @($foreign, 'clean_product_user_root/flzip_clean_cli.cpp') })) {
        $blocked = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath $ordered.Paths -SuspectGlobalBug | Out-Null }
        catch { $blocked = $true }
        if (-not $blocked) { throw "Graph alias or unexpected role bypassed classification: $foreign" }
    }
}

foreach ($graphRepresentation in @('clean_product_user_root/flzip_clean_cli.cpp ',
        ' clean_product_user_root/flzip_clean_cli.cpp', 'clean_product_user_root/flzip_clean_cli.cpp/',
        'tools/test_clean_user_root_graph_contract.py ')) {
    $blocked = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath $graphRepresentation | Out-Null }
    catch { $blocked = $true }
    if (-not $blocked) { throw 'Normalized graph spelling bypassed the exact path boundary.' }
}

# The independent Win32 engineering graph is a fixed source-only lane.
$win32ReadOnlyPaths = @(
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
foreach ($path in $win32ReadOnlyPaths) {
    $plan = Get-FlitzZipVerificationPlan -ChangedPath $path
    if (-not $plan.scope.touchesCleanWin32ReadOnly -or $plan.scope.touchesCleanUserRoot -or
        -not $plan.scope.touchesLintSurface -or -not $plan.scope.touchesSecurityBoundary -or
        $plan.scope.requiresClassificationReview -or $plan.scope.touchesCpp -or
        $plan.scope.touchesProductionSource -or $plan.scope.touchesNativeBuildInputs -or $plan.scope.touchesPackaging) {
        throw "Win32 read-only graph must remain distinct source-only: $path"
    }
    $commands = @($plan.requiredLocalCommands | Where-Object {
        [StringComparer]::Ordinal.Equals($_.id, 'clean-win32-readonly-graph-source-contracts')
    })
    if ($commands.Count -ne 1 -or $commands[0].executable -cne 'py' -or
        ($commands[0].arguments -join '|') -cne '-3|-B|-m|unittest|tools.test_clean_win32_readonly_graph_contract') {
        throw "Required exact Win32 source contract missing: $path"
    }
    foreach ($id in @('language-lint', 'scanner-preflight', 'security-scan',
            'verification-selector-self-test', 'ci-tool-contracts-tests', 'lint-routing-tests')) {
        Assert-Selector (Test-RequiredCommand -Plan $plan -Id $id) "Win32 graph retains required contract: $path/$id"
    }
    foreach ($workflow in @('component-contracts', 'security', 'lint')) {
        Assert-Selector (Test-Workflow -Plan $plan -Name $workflow) "Win32 graph retains workflow: $path/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path) "Win32 source role must trigger source contracts: $path"
    foreach ($id in @('clean-user-root-graph-source-contracts', 'unit-tests', 'release-build', 'gui-smoke', 'package-smoke',
            'installer-authoring-contracts', 'msi-version-contracts', 'short-fuzz-smoke', 'ram-benchmark-sweep')) {
        if ($id -cin @($plan.requiredLocalCommands.id)) { throw "Unrelated or native command $id selected: $path" }
    }
}
foreach ($sharedWin32Role in @(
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
        'clean_product_user_root/flzip_user_root_win32_records.hpp'
    )) {
    $plan = Get-FlitzZipVerificationPlan -ChangedPath $sharedWin32Role
    if (-not $plan.scope.touchesCleanWin32ReadOnly -or
        'clean-win32-readonly-graph-source-contracts' -cnotin @($plan.requiredLocalCommands.id) -or
        'clean-user-root-graph-source-contracts' -cnotin @($plan.requiredLocalCommands.id) -or
        'unit-tests' -cin @($plan.requiredLocalCommands.id) -or
        'installer-authoring-contracts' -cin @($plan.requiredLocalCommands.id)) {
        throw "Exact shared input must retain both source contracts without legacy build: $sharedWin32Role"
    }
}
$asciiWin32Foreign = @('clean_product_user_root_win32/foreign.hpp',
    'Clean_Product_User_Root_Win32/flzip_clean_windows_readonly_main.cpp',
    'clean_product_user_root_win32/Flzip_user_root_win32_archive_calls.hpp',
    'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp.bak',
    'Tools/test_clean_win32_readonly_graph_contract.py',
    'clean_product_user_root_win32/flzip_user_root_archive_output.cpp')
foreach ($foreign in $asciiWin32Foreign) {
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $foreign) "Win32 alias must trigger classification HOLD: $foreign"
}
foreach ($outsideWin32Trigger in @('clean_product_user_root_win320/foreign.hpp',
        'Tools/test_clean_win32_readonly_graph_contract.py.bak')) {
    Assert-Selector (-not (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $outsideWin32Trigger)) `
        "Near-name Win32 paths must not be admitted by the exact trigger-only fixture: $outsideWin32Trigger"
}
$win32Foreign = $asciiWin32Foreign + @('clean_product_user_root_win32',
    ('tools/test_clean_win32_readonly_graph_contract.py'.Replace('win32_', ('win32_' + $ignoredGraphChar))),
    ('clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp'.Replace('clean_', ('clean_' + $ignoredGraphChar))))
foreach ($foreign in $win32Foreign) {
    $foreignScope = Get-FlitzZipVerificationScope -ChangedPath $foreign
    if (-not $foreignScope.requiresClassificationReview -or $foreignScope.touchesCleanWin32ReadOnly -or
        @($foreignScope.unknownPaths | Where-Object { [StringComparer]::Ordinal.Equals($_, $foreign) }).Count -ne 1) {
        throw "Unknown Win32 source role or alias admitted: $foreign"
    }
    foreach ($ordered in @(
        @{ Paths = @('clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp', $foreign) },
        @{ Paths = @($foreign, 'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp') })) {
        $blocked = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath $ordered.Paths -SuspectGlobalBug | Out-Null }
        catch { $blocked = $true }
        if (-not $blocked) { throw "Win32 source alias bypassed classification: $foreign" }
    }
}
foreach ($win32Representation in @('clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp ',
        ' clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp',
        'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp/',
        'tools/test_clean_win32_readonly_graph_contract.py ')) {
    $blocked = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath $win32Representation | Out-Null }
    catch { $blocked = $true }
    if (-not $blocked) { throw 'Normalized Win32 source spelling bypassed the exact path boundary.' }
}

# The exact new GUI roles use the existing optional source graph contract.
# Policy headers additionally retain all of their prior native commerce checks.
foreach ($guiSharedPolicy in @(
        'include/flitz/commerce/store_entitlement_adapter_r0.hpp',
        'include/flitz/commerce/store_entitlement_gate.hpp',
        'include/flitz/commerce/store_product_operation_policy_r0.hpp'
    )) {
    $guiSharedPlan = Get-FlitzZipVerificationPlan -ChangedPath $guiSharedPolicy
    foreach ($id in @('clean-win32-readonly-graph-source-contracts', 'release-build', 'unit-tests',
            'language-lint', 'security-scan', 'native-build-receipt-tests', 'native-selection-contracts',
            'native-ci-contracts')) {
        Assert-Selector (Test-RequiredCommand -Plan $guiSharedPlan -Id $id) "GUI shared policy keeps consumer: $guiSharedPolicy/$id"
    }
    foreach ($workflow in @('windows-ci', 'component-contracts', 'security', 'lint')) {
        Assert-Selector (Test-Workflow -Plan $guiSharedPlan -Name $workflow) "GUI shared policy keeps workflow: $guiSharedPolicy/$workflow"
    }
}
$guiJointPlan = Get-FlitzZipVerificationPlan -ChangedPath @(
    'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp',
    'include/flitz/ui/standard_win32_shell_r0.hpp',
    'include/flitz/commerce/store_entitlement_adapter_r0.hpp',
    'include/flitz/commerce/store_entitlement_gate.hpp',
    'include/flitz/commerce/store_product_operation_policy_r0.hpp'
)
foreach ($id in @('clean-win32-readonly-graph-source-contracts', 'release-build', 'unit-tests', 'language-lint', 'security-scan')) {
    Assert-Selector (Test-RequiredCommand -Plan $guiJointPlan -Id $id) "GUI and commerce joint consumer: $id"
}
$guiAsciiForeign = @(
    'clean_product_user_root_win32_gui/foreign.hpp',
    'Clean_Product_User_Root_Win32_Gui/flzip_clean_readonly_gui_main.cpp',
    'clean_product_user_root_win32_gui/Flzip_clean_readonly_gui_main.cpp',
    'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp.bak',
    'clean_product_user_root_win32_gui/foreign.cpp',
    'clean_product_user_root_win32_gui/CMakeLists.TXT',
    'clean_product_user_root_win32_gui/Readme.md',
    'Include/flitz/ui/standard_win32_shell_r0.hpp',
    'include/flitz/UI/standard_win32_shell_r0.hpp',
    'include/flitz/ui/Standard_win32_shell_r0.hpp',
    'include/flitz/ui/standard_win32_shell_r0.hpp.bak',
    'include/flitz/ui/foreign.hpp'
)
foreach ($foreign in $guiAsciiForeign) {
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $foreign) "GUI alias must trigger classification HOLD: $foreign"
}
foreach ($foreign in @(
    'clean_product_user_root_win32_gui0/foreign.hpp',
    'clean_product_user_root_win32_guides/foreign.hpp',
    'include/flitz/ui0/foreign.hpp',
    'include/flitz/uid/standard_win32_shell_r0.hpp'
    )) {
    Assert-Selector (-not (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $foreign)) "Near-name GUI path must not enter trigger family: $foreign"
    $foreignScope = Get-FlitzZipVerificationScope -ChangedPath $foreign
    Assert-Selector ($foreignScope.requiresClassificationReview -and -not $foreignScope.touchesCleanWin32ReadOnly) "Near-name GUI path remains unknown: $foreign"
}
$guiForeign = $guiAsciiForeign + @('clean_product_user_root_win32_gui', 'include/flitz/ui',
    ('clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp'.Replace('clean_', ('clean_' + $ignoredGraphChar))),
    ('clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp'.Replace('flzip_', ('flzip_' + $ignoredGraphChar))),
    ('include/flitz/ui/standard_win32_shell_r0.hpp'.Replace('/ui/', ('/u' + $ignoredGraphChar + 'i/'))),
    ('include/flitz/ui/standard_win32_shell_r0.hpp'.Replace('standard_', ('standard_' + $ignoredGraphChar))))
foreach ($foreign in $guiForeign) {
    $foreignScope = Get-FlitzZipVerificationScope -ChangedPath $foreign
    if (-not $foreignScope.requiresClassificationReview -or $foreignScope.touchesCleanWin32ReadOnly -or
        @($foreignScope.unknownPaths | Where-Object { [StringComparer]::Ordinal.Equals($_, $foreign) }).Count -ne 1) {
        throw "Unknown GUI source role or alias admitted: $foreign"
    }
    foreach ($ordered in @(
        @{ Paths = @('clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp', $foreign) },
        @{ Paths = @($foreign, 'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp') })) {
        $scope = Get-FlitzZipVerificationScope -ChangedPath $ordered.Paths
        Assert-Selector ($scope.pathCount -eq 2 -and $scope.requiresClassificationReview -and
            @($scope.unknownPaths | Where-Object { [StringComparer]::Ordinal.Equals($_, $foreign) }).Count -eq 1) "GUI alias survives either order: $foreign"
        $blocked = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath $ordered.Paths -SuspectGlobalBug | Out-Null }
        catch { $blocked = $true }
        if (-not $blocked) { throw "GUI source alias bypassed classification: $foreign" }
    }
}
foreach ($guiRepresentation in @(
    ' clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp',
    'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp ',
    'clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp/',
    ' include/flitz/ui/standard_win32_shell_r0.hpp',
    'include/flitz/ui/standard_win32_shell_r0.hpp ',
    'include/flitz/ui/standard_win32_shell_r0.hpp/',
    ' clean_product_user_root_win32_gui/CMakeLists.txt',
    'clean_product_user_root_win32_gui/README.md '
    )) {
    $blocked = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath $guiRepresentation | Out-Null }
    catch { $blocked = $true }
    if (-not $blocked) { throw 'Normalized GUI source spelling bypassed the exact path boundary.' }
}

foreach ($foreignClean in @('clean_product/foreign.hpp', 'Clean_Product/flzip_raw_core.cpp',
        'Clean_Product/flzip_raw_cross_contract.cpp', 'clean_product/Flzip_raw_v3_fixture_restore.hpp',
        'Clean_Product/flzip_raw_multi.cpp', 'clean_product/Flzip_raw_multi_contract.cpp',
        'Clean_Product/flzip_raw_extract.cpp', 'clean_product/Flzip_raw_extract_contract.cpp',
        'Clean_Product/flzip_raw_extract_native_tree.hpp',
        'clean_product/Flzip_raw_extract_native_tree_contract.cpp',
        'clean_product/flzip_raw_extract_native_tree.cpp',
        'Clean_Product/flzip_raw_extract_win32_directory_records.hpp',
        'clean_product/Flzip_raw_extract_win32_directory_records_contract.cpp',
        'Clean_Product/flzip_raw_extract_win32_transport.hpp',
        'clean_product/Flzip_raw_extract_win32_hosted_parent.hpp',
        'Clean_Product/flzip_raw_extract_win32_hosted_fixture.cpp', 'clean_product_create/foreign.hpp',
        'Clean_Product_Create/flzip_raw_create.cpp', 'clean_product_create/Flzip_raw_create_contract.cpp',
        'clean_product_create/Flzip_raw_create_native_shape.hpp', 'clean_product_create/flzip_raw_create_native_shape_contract.Cpp',
        'Clean_Product_Create/flzip_raw_create_win32_records.hpp',
        'clean_product_create/Flzip_raw_create_win32_records_contract.cpp',
        'Clean_Product_Create/flzip_raw_create_win32_owner_policy.hpp',
        'clean_product_create/Flzip_raw_create_win32_owner_policy_contract.cpp',
        'Clean_Product_Create/flzip_raw_create_win32_transport.hpp',
        'clean_product_create/Flzip_raw_create_win32_transport_compile_contract.cpp',
        'clean_product_create/flzip_raw_create_win32_transport_contract.cpp',
        'clean_product_create/flzip_raw_create_win32_records.cpp',
        'research/clean_archive_compression/foreign.hpp', 'Research/clean_archive_compression/flzip_compression_plan.cpp',
        'research/clean_archive_compression/Flzip_compression_plan.cpp', 'research/clean_archive_compression',
        'Research/clean_archive_compression/flzip_complete_archive.cpp',
        'research/clean_archive_compression/Flzip_complete_archive.cpp',
        'research/clean_raw_fill/foreign.hpp', 'Research/clean_raw_fill/flzip_raw_fill.cpp',
        'research/clean_raw_fill/Flzip_raw_fill.cpp', 'research/clean_raw_fill',
        'clean_product/Flzip_raw_extract_controller.hpp', 'clean_product_create/Flzip_raw_create_controller.hpp',
        'research/clean_archive_transactions/foreign.hpp', 'Research/clean_archive_transactions/flzip_fill_transactions.cpp',
        'research/clean_archive_transactions/Flzip_decoded_roster.hpp', 'research/clean_archive_transactions')) {
    $unknownClean = Get-FlitzZipVerificationScope -ChangedPath @($foreignClean)
    Assert-Selector ($unknownClean.requiresClassificationReview -and
        $foreignClean -cin $unknownClean.unknownPaths -and -not $unknownClean.touchesCleanRawSeed) "Unreviewed clean source stays HOLD: $foreignClean"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $foreignClean) "Unknown clean source must trigger classification HOLD: $foreignClean"
}
foreach ($nonCleanTrigger in @('Clean_Product_Creator/foreign.hpp', 'clean_product_creator/foreign.hpp',
        'clean_product_create')) {
    Assert-Selector (-not (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $nonCleanTrigger)) `
        "Case trigger cannot admit a sibling or bare directory: $nonCleanTrigger"
}
# The shared original CPU block source has an exact standalone review boundary.
$sharedResearch = @(
    'research/common_cpu_block/CMakeLists.txt',
    'research/common_cpu_block/README.md',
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
foreach ($sharedPath in $sharedResearch) {
    $sharedPlan = Get-FlitzZipVerificationPlan -ChangedPath @($sharedPath)
    Assert-Selector (-not $sharedPlan.scope.requiresClassificationReview -and
        $sharedPlan.scope.touchesLintSurface -and $sharedPlan.scope.touchesSecurityBoundary) `
        "Shared research source requires exact lint and security review: $sharedPath"
    foreach ($id in @('shared-common-cpu-block-source-contracts', 'clean-raw-seed-contracts', 'lint-routing-tests',
            'verification-selector-self-test', 'ci-tool-contracts-tests')) {
        Assert-Selector (Test-RequiredCommand -Plan $sharedPlan -Id $id) "Shared source contract missing: $sharedPath/$id"
    }
    foreach ($id in @('release-build', 'unit-tests', 'package-smoke', 'gui-smoke', 'ram-benchmark-sweep')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $sharedPlan -Id $id)) "Shared research is not product dispatch: $sharedPath/$id"
    }
    foreach ($workflow in @('component-contracts', 'security', 'lint')) {
        Assert-Selector (Test-Workflow -Plan $sharedPlan -Name $workflow) "Shared source workflow missing: $sharedPath/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $sharedPath) `
        "Shared source must trigger offline contracts: $sharedPath"
}
foreach ($foreignShared in @('research/common_cpu_block/foreign.hpp',
        'Research/common_cpu_block/block_codec_v1.hpp',
        'research/common_cpu_block/Block_codec_v1.hpp',
        'research/common_cpu_block/block_codec_v1.hpp.bak',
        'research/common_cpu_block/Owned_paid_record_lane_v1.cpp',
        'research/common_cpu_block/owned_paid_record_lane_v1.HPP',
        'research/common_cpu_block/owned_paid_record_lane_v1.cpp.bak',
        'research/common_cpu_block/owned_paid_record_lane_v1_backup.cpp',
        'research/common_cpu_block/Test_owned_paid_record_lane_v1.cpp',
        'research/common_cpu_block/test_owned_paid_record_lane_v1.cpp.bak',
        'research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.Hpp')) {
    $unknownShared = Get-FlitzZipVerificationScope -ChangedPath @($foreignShared)
    Assert-Selector ($unknownShared.requiresClassificationReview -and
        $foreignShared -cin $unknownShared.unknownPaths) "Unreviewed research source stays HOLD: $foreignShared"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $foreignShared) `
        "Unreviewed research source still triggers classification: $foreignShared"
}
foreach ($outsideShared in @('researcher/foreign.hpp', 'Research_Other/foreign.hpp', 'research')) {
    Assert-Selector (-not (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $outsideShared)) `
        "Shared research trigger cannot admit a sibling or bare directory: $outsideShared"
}
foreach ($sharedPair in @(
        @('research/common_cpu_block/block_codec_v1.hpp', 'Research/common_cpu_block/block_codec_v1.hpp'),
        @('research/common_cpu_block/owned_paid_record_lane_v1.hpp', 'research/common_cpu_block/owned_paid_record_lane_v1.HPP'))) {
    $sharedExact = $sharedPair[0]
    $sharedAlias = $sharedPair[1]
    foreach ($firstShared in @($sharedExact, $sharedAlias)) {
        $secondShared = if ($firstShared -ceq $sharedExact) { $sharedAlias } else { $sharedExact }
        $mixedShared = Get-FlitzZipVerificationScope -ChangedPath @($firstShared, $secondShared)
        Assert-Selector ($mixedShared.pathCount -eq 2 -and $mixedShared.requiresClassificationReview -and
            $sharedAlias -cin $mixedShared.unknownPaths) "Mixed exact and case alias stays HOLD: $firstShared"
        $rejectedShared = $false
        try { Get-FlitzZipVerificationPlan -ChangedPath @($firstShared, $secondShared) | Out-Null }
        catch {
            if ($_.Exception.Message -like '*Classify these changed paths*' -and
                $_.Exception.Message.Contains($sharedAlias)) { $rejectedShared = $true }
            else { throw }
        }
        Assert-Selector $rejectedShared "Mixed research case alias may not select a plan: $firstShared"
    }
}
$sharedControlPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/test_shared_common_cpu_block_contract.py')
Assert-Selector (Test-RequiredCommand -Plan $sharedControlPlan -Id 'shared-common-cpu-block-source-contracts') `
    'Shared source contract changes must select the same offline contract.'

$cleanExact = 'clean_product/flzip_raw_core.cpp'
$cleanAlias = 'Clean_Product/flzip_raw_core.cpp'
foreach ($first in @($cleanExact, $cleanAlias)) {
    $second = if ($first -ceq $cleanExact) { $cleanAlias } else { $cleanExact }
    $mixedClean = Get-FlitzZipVerificationScope -ChangedPath @($first, $second)
    Assert-Selector ($mixedClean.pathCount -eq 2 -and $mixedClean.touchesCleanRawSeed -and
        $mixedClean.requiresClassificationReview -and $cleanAlias -cin $mixedClean.unknownPaths) "Mixed exact and case alias stays HOLD in either order: $first"
    $rejectedClean = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath @($first, $second) | Out-Null }
    catch {
        if ($_.Exception.Message -like '*Classify these changed paths*' -and
            $_.Exception.Message.Contains($cleanAlias)) { $rejectedClean = $true }
        else { throw }
    }
    Assert-Selector $rejectedClean "Mixed clean route must refuse before command selection: $first"
}
$createExact = 'clean_product_create/flzip_raw_create.cpp'
$createAlias = 'Clean_Product_Create/flzip_raw_create.cpp'
foreach ($first in @($createExact, $createAlias)) {
    $second = if ($first -ceq $createExact) { $createAlias } else { $createExact }
    $mixedClean = Get-FlitzZipVerificationScope -ChangedPath @($first, $second)
    Assert-Selector ($mixedClean.pathCount -eq 2 -and $mixedClean.touchesCleanRawSeed -and
        $mixedClean.requiresClassificationReview -and $createAlias -cin $mixedClean.unknownPaths) "Mixed exact and case alias stays HOLD in either order: $first"
    $rejectedClean = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath @($first, $second) | Out-Null }
    catch {
        if ($_.Exception.Message -like '*Classify these changed paths*' -and
            $_.Exception.Message.Contains($createAlias)) { $rejectedClean = $true }
        else { throw }
    }
    Assert-Selector $rejectedClean "Mixed clean route must refuse before command selection: $first"
}
$compressionExact = 'research/clean_archive_compression/flzip_compression_plan.cpp'
$compressionAlias = 'Research/clean_archive_compression/flzip_compression_plan.cpp'
foreach ($first in @($compressionExact, $compressionAlias)) {
    $second = if ($first -ceq $compressionExact) { $compressionAlias } else { $compressionExact }
    $mixedClean = Get-FlitzZipVerificationScope -ChangedPath @($first, $second)
    Assert-Selector ($mixedClean.pathCount -eq 2 -and $mixedClean.touchesCleanRawSeed -and
        $mixedClean.requiresClassificationReview -and $compressionAlias -cin $mixedClean.unknownPaths) "Mixed exact and case alias stays HOLD in either order: $first"
    $rejectedClean = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath @($first, $second) | Out-Null }
    catch {
        if ($_.Exception.Message -like '*Classify these changed paths*' -and
            $_.Exception.Message.Contains($compressionAlias)) { $rejectedClean = $true }
        else { throw }
    }
    Assert-Selector $rejectedClean "Mixed clean route must refuse before command selection: $first"
}
$rawFillExact = 'research/clean_raw_fill/flzip_raw_fill.cpp'
$rawFillAlias = 'Research/clean_raw_fill/flzip_raw_fill.cpp'
foreach ($first in @($rawFillExact, $rawFillAlias)) {
    $second = if ($first -ceq $rawFillExact) { $rawFillAlias } else { $rawFillExact }
    $mixedClean = Get-FlitzZipVerificationScope -ChangedPath @($first, $second)
    Assert-Selector ($mixedClean.pathCount -eq 2 -and $mixedClean.touchesCleanRawSeed -and
        $mixedClean.requiresClassificationReview -and $rawFillAlias -cin $mixedClean.unknownPaths) "Mixed exact and case alias stays HOLD in either order: $first"
    $rejectedClean = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath @($first, $second) | Out-Null }
    catch {
        if ($_.Exception.Message -like '*Classify these changed paths*' -and
            $_.Exception.Message.Contains($rawFillAlias)) { $rejectedClean = $true }
        else { throw }
    }
    Assert-Selector $rejectedClean "Mixed clean route must refuse before command selection: $first"
}
$transactionExact = 'research/clean_archive_transactions/flzip_fill_transactions.cpp'
$transactionAlias = 'Research/clean_archive_transactions/flzip_fill_transactions.cpp'
foreach ($first in @($transactionExact, $transactionAlias)) {
    $second = if ($first -ceq $transactionExact) { $transactionAlias } else { $transactionExact }
    $mixedClean = Get-FlitzZipVerificationScope -ChangedPath @($first, $second)
    Assert-Selector ($mixedClean.pathCount -eq 2 -and $mixedClean.touchesCleanRawSeed -and
        $mixedClean.requiresClassificationReview -and $transactionAlias -cin $mixedClean.unknownPaths) "Mixed exact and case alias stays HOLD in either order: $first"
    $rejectedClean = $false
    try { Get-FlitzZipVerificationPlan -ChangedPath @($first, $second) | Out-Null }
    catch {
        if ($_.Exception.Message -like '*Classify these changed paths*' -and
            $_.Exception.Message.Contains($transactionAlias)) { $rejectedClean = $true }
        else { throw }
    }
    Assert-Selector $rejectedClean "Mixed clean route must refuse before command selection: $first"
}
$unknownInclude = Get-FlitzZipVerificationScope -ChangedPath @('include/foreign.hpp')
Assert-Selector ($unknownInclude.requiresClassificationReview -and
    'include/foreign.hpp' -cin $unknownInclude.unknownPaths) 'Unreviewed include paths remain classification HOLD'

# Purpose: Test that a plan selects a long-running post-push workflow for observation.
# Inputs: `Plan` is a verification plan and `Name` is the expected workflow name.
# Outputs: Returns true when the long-running workflow is selected.
function Test-LongRunningWorkflow {
    param(
        [Parameter(Mandatory = $true)]$Plan,
        [Parameter(Mandatory = $true)][string]$Name
    )

    return @($Plan.longRunningPostPushWorkflows | Where-Object { $_ -eq $Name }).Count -gt 0
}

# Purpose: Invoke the workflow waiter in a no-network mode for selector smoke coverage.
# Inputs: `Arguments` are passed to `wait_relevant_workflows.ps1`.
# Outputs: Returns the native process exit code.
function Invoke-WaiterSmoke {
    param([string[]]$Arguments)

    $startInfo = [System.Diagnostics.ProcessStartInfo]::new()
    $startInfo.FileName = "powershell"
    $startInfo.WorkingDirectory = (Split-Path -Parent $PSScriptRoot)
    $startInfo.UseShellExecute = $false
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $allArguments = @(
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        (Join-Path $PSScriptRoot "wait_relevant_workflows.ps1")
    ) + @($Arguments)
    $startInfo.Arguments = (@($allArguments) | ForEach-Object { '"' + ([string]$_ -replace '"', '\"') + '"' }) -join " "

    $process = [System.Diagnostics.Process]::Start($startInfo)
    $process.WaitForExit()
    return $process.ExitCode
}

$emptyPaths = @(Select-FlitzZipUniquePath -Path @($null, "", " "))
foreach ($path in @('README.md', 'src/cli/main.cpp', 'docs/benchmarks/data/new-study.json', 'tools/scanner_preflight.py')) {
    $preflightPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $preflightPlan -Id 'scanner-preflight') "changed publication inputs require actual scanner preflight: $path"
}
$preflightToolPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/scanner_preflight.py')
Assert-Selector (Test-RequiredCommand -Plan $preflightToolPlan -Id 'scanner-preflight-tests') 'scanner admission changes require boundary contracts'
foreach ($path in @('tools/bootstrap_scanners.py', 'tools/test_bootstrap_scanners.py', '.github/requirements/gitleaks-packaging.json')) {
    $bootstrapPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $bootstrapPlan -Id 'scanner-preflight-tests') "scanner bootstrap changes require offline provenance and cache contracts: $path"
}
Assert-Selector (-not (Test-RequiredCommand -Plan $preflightToolPlan -Id 'release-build')) 'scanner admission alone must not rebuild the app'
Assert-Selector (-not (Test-FlitzZipToolContractCommand -Command ([pscustomobject]@{id='scanner-preflight'}))) 'offline contracts must not pretend to execute provisioned detectors'
foreach ($workflow in @('fuzzing', 'greenbone-openvas-vulnetix')) {
    $source = Get-Content -LiteralPath (Join-Path (Split-Path -Parent $PSScriptRoot) ".github/workflows/$workflow.yml") -Raw
    Assert-Selector ($source -match '(?m)^  workflow_dispatch:\s*$') "final qualification must support manual dispatch when path filters omit a run: $workflow"
}
Assert-Selector ($emptyPaths.Count -eq 0) "clean git output must normalize to an empty path set without binding errors"

foreach ($path in @('tools/fuzz_resources.ps1', 'tools/test_fuzz_resources.ps1',
        'tools/fuzz_memory.py', 'tools/test_fuzz_memory.py')) {
    $resourcePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (-not $resourcePlan.scope.fullEscalationRequired) 'fuzz resource boundaries require focused resource contracts'
    $resourceContract = if ($path -match '\.ps1$') { 'fuzz-resource-tests' } else { 'fuzz-memory-tests' }
    Assert-Selector (Test-RequiredCommand -Plan $resourcePlan -Id $resourceContract) 'changed resource mechanism must retain its regressions'
    $expectsIntegration = $path -notmatch '/test_'
    Assert-Selector ((Test-RequiredCommand -Plan $resourcePlan -Id 'short-fuzz-smoke') -eq $expectsIntegration) 'production resource changes require actual sanitizer admission; test-only changes do not'
}

$docsPlan = Get-FlitzZipVerificationPlan -ChangedPath @("docs/targeted-verification.md")
Assert-Selector $docsPlan.scope.docsOnly "docs-only changes must be classified as docsOnly"
Assert-Selector (-not $docsPlan.scope.fullEscalationRequired) "docs-only changes must not escalate"
Assert-Selector ((Get-RequiredCommandId -Plan $docsPlan).Count -eq 3) "docs-only changes must require hygiene, actual scanner admission and language lint"
Assert-Selector (Test-RequiredCommand -Plan $docsPlan -Id 'scanner-preflight') 'documentation inputs must retain actual detector admission'
Assert-Selector (Test-RequiredCommand -Plan $docsPlan -Id "language-lint") "docs-only changes must run markdown lint through the language linter"
Assert-Selector (-not (Test-RequiredCommand -Plan $docsPlan -Id "lint-routing-tests")) "docs-only changes must not rerun unchanged routing implementation tests"
$contributingPlan = Get-FlitzZipVerificationPlan -ChangedPath @('CONTRIBUTING.md')
Assert-Selector ($contributingPlan.scope.docsOnly -and
    ((Get-RequiredCommandId -Plan $contributingPlan) -join '|') -eq
    ((Get-RequiredCommandId -Plan $docsPlan) -join '|')) 'contribution guidance must receive the complete documentation checks without native work'
$lintPlan = Get-FlitzZipVerificationPlan -ChangedPath @("tools/lint.ps1")
Assert-Selector (Test-RequiredCommand -Plan $lintPlan -Id "lint-routing-tests") "linter implementation changes must test production file routing"
$base64Index = [Array]::IndexOf([object[]]$docsPlan.requiredLocalCommands[0].arguments, "-ChangedPathBase64")
Assert-Selector ($base64Index -ge 0) "hygiene command must use deterministic Base64 JSON path handoff"
$decodedPaths = [System.Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($docsPlan.requiredLocalCommands[0].arguments[$base64Index + 1])) | ConvertFrom-Json
Assert-Selector (@($decodedPaths)[0] -eq "docs/targeted-verification.md") "hygiene command must receive the exact planned changed path"
Assert-Selector (Test-Workflow -Plan $docsPlan -Name "lint") "docs-only changes must select the fast lint workflow"
Assert-Selector (-not $docsPlan.workflowWaitPolicy.deferAllowed) "unspecified checkpoint must default to final acceptance"
Assert-Selector ($docsPlan.workflowWaitPolicy.recommendedMode -eq "final") "final docs acceptance must require relevant lint"

foreach ($path in @('IMPLEMENTATION_PLAN.md', '.github/copilot-instructions.md',
        '.agents/skills/flitzzip-build-test/SKILL.md', 'mcp/README.md')) {
    $guidancePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $guidancePlan -Id 'language-lint') "first-party Markdown must reach the actual language linter: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $guidancePlan -Id 'release-build')) "guidance changes must not rebuild native products: $path"
    Assert-Selector (-not $guidancePlan.scope.fullEscalationRequired) "guidance changes retain targeted verification: $path"
}
$vendorGuidanceScope = Get-FlitzZipVerificationScope -ChangedPath @('third_party/upstream/lz4/README.md')
Assert-Selector (-not $vendorGuidanceScope.touchesLintSurface) 'Markdown routing must preserve the existing upstream-document formatting boundary'

$sourcePlan = Get-FlitzZipVerificationPlan -ChangedPath @("src/core/checksum.cpp")
Assert-Selector (Test-RequiredCommand -Plan $sourcePlan -Id "language-lint") "C++ source changes must run the language linter"
Assert-Selector (Test-RequiredCommand -Plan $sourcePlan -Id "release-build") "C++ source changes must build"
Assert-Selector (Test-RequiredCommand -Plan $sourcePlan -Id "unit-tests") "C++ source changes must run tests"
Assert-Selector (Test-RequiredCommand -Plan $sourcePlan -Id "changed-refactor-audit") "C++ source changes must run changed refactor audit"
Assert-Selector (Test-Workflow -Plan $sourcePlan -Name "windows-ci") "C++ source changes must wait for windows-ci"
Assert-Selector ($sourcePlan.manualLocalCommands.Count -eq 0) "ordinary non-performance source changes must not require manual benchmark sweeps"
Assert-Selector (-not $sourcePlan.workflowWaitPolicy.deferAllowed) "final source acceptance must not defer workflow waiting"
Assert-Selector ($sourcePlan.workflowWaitPolicy.recommendedMode -eq "final") "source acceptance must recommend final wait"

foreach ($path in @('src/cli/main.cpp', 'tests/cpp/test_windows_compatibility.cpp', 'src/gpu/hip_device.cpp', 'src/gzip/gzip_stream.cpp',
        'src/app/main_window_archive_support.cpp', 'CMakeLists.txt', 'cmake/PatchZstdLegacy.cmake')) {
    $productionPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-Workflow -Plan $productionPlan -Name 'security') "native source and build changes must qualify current scanner results: $path"
    Assert-Selector $productionPlan.postPushAuditRequired "successful workflow jobs do not establish an empty current findings list: $path"
}
$packagingAuditPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/package.ps1')
Assert-Selector $packagingAuditPlan.postPushAuditRequired 'a selected security workflow must be followed by its findings audit'

$entropyPlan = Get-FlitzZipVerificationPlan -ChangedPath @('src/gpu/hip_codec_static_prefix.hip.cpp', 'src/gpu/hip_codec_adaptive_prefix.hip.cpp')
$entropyCommand = @($entropyPlan.requiredLocalCommands | Where-Object id -eq 'unit-tests')
Assert-Selector ($entropyCommand.Count -eq 1 -and 'tools/native_component_tests.ps1' -in $entropyCommand[0].arguments) 'reviewed encoder mechanisms must select the component driver once'
Assert-Selector (-not (Test-FlitzZipToolContractCommand -Command $entropyCommand[0])) 'native component execution must not enter the offline tool lane'
foreach ($testPath in @('tests/cpp/test_zip_compat.cpp', 'tests/cpp/test_archive_roundtrip.cpp', 'tests/cpp/test_path_safety.cpp')) {
    $testOnlyPlan = Get-FlitzZipVerificationPlan -ChangedPath @($testPath)
    Assert-Selector (Test-RequiredCommand -Plan $testOnlyPlan -Id 'native-selection-contracts') "registered test changes must validate reviewed cohort consistency: $testPath"
    Assert-Selector (Test-Workflow -Plan $testOnlyPlan -Name 'component-contracts') "registered-test consistency must be enforced and awaited on GitHub: $testPath"
    $testCommand = @($testOnlyPlan.requiredLocalCommands | Where-Object id -eq 'unit-tests')[0]
    Assert-Selector ('tools/native_component_tests.ps1' -in $testCommand.arguments) "registered test edits select their own cases: $testPath"
    foreach ($id in @('compatibility-interop-smoke', 'format-matrix-smoke', 'short-fuzz-smoke', 'gui-smoke', 'package-smoke')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $testOnlyPlan -Id $id)) "test-only edits must not select unrelated product work: $testPath / $id"
    }
}
foreach ($path in @('src/core/worker_budget.hpp', 'src/core/parallel_ranges.hpp', 'src/core/path_text.hpp',
        'tests/portable/CMakeLists.txt', 'tests/cpp/test_cpu_scheduling.cpp', 'tests/cpp/test_main.cpp',
        'tests/cpp/test_util.hpp', 'CMakeLists.txt', 'tools/test_cpu_scheduling.ps1',
        'tools/native_test_selection.ps1', 'tools/cmake_toolchain.ps1', 'tools/cmake-toolchain.sha256',
        '.github/workflows/component-contracts.yml')) {
    $plan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    $command = @($plan.requiredLocalCommands | Where-Object id -CEQ 'cpu-scheduling-tests')
    Assert-Selector ($command.Count -eq 1 -and (Test-FlitzZipToolContractCommand -Command $command[0])) "local and hosted verification must run the scheduler cases for $path"
    Assert-Selector ((Test-Workflow -Plan $plan -Name 'component-contracts') -and
        (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path)) "hosted push and PR filters must admit scheduler input $path"
}
foreach ($path in @('src/core/checksum.cpp', 'tests/cpp/test_zip_compat.cpp', 'docs/development/building.md')) {
    $plan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not (Test-RequiredCommand -Plan $plan -Id 'cpu-scheduling-tests')) "unrelated changes must not run scheduler tests for $path"
}
$nativeToolPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/native_test_selection.ps1', 'tools/native_component_tests.ps1')
foreach ($oraclePath in @('tools/rans_model_oracle.py', 'tools/test_rans_model_oracle.py', 'tests/cpp/rans_model_fixtures.hpp')) {
    $oraclePlan = Get-FlitzZipVerificationPlan -ChangedPath @($oraclePath) -Checkpoint intermediate
    $oracleContracts = @($oraclePlan.requiredLocalCommands | Where-Object id -eq 'rans-model-oracle-contracts')
    Assert-Selector ($oracleContracts.Count -eq 1) "model oracle inputs must select their exact arithmetic contracts: $oraclePath"
    Assert-Selector (Test-FlitzZipToolContractCommand -Command $oracleContracts[0]) "model oracle belongs to the offline lane: $oraclePath"
    Assert-Selector (Test-Workflow -Plan $oraclePlan -Name 'component-contracts') "model oracle contracts must run on GitHub: $oraclePath"
    if ($oraclePath.StartsWith('tools/')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $oraclePlan -Id 'release-build')) "offline oracle edits must not rebuild native products: $oraclePath"
        Assert-Selector (-not (Test-RequiredCommand -Plan $oraclePlan -Id 'unit-tests')) "offline oracle edits must not invoke measured native execution: $oraclePath"
    } else {
        Assert-Selector (Test-RequiredCommand -Plan $oraclePlan -Id 'release-build') 'changed compiled goldens still require their native build'
        Assert-Selector (Test-RequiredCommand -Plan $oraclePlan -Id 'unit-tests') 'changed compiled goldens still require actual native consumers'
    }
}
$folderCachePlan = Get-FlitzZipVerificationPlan -ChangedPath @('src/app/folder_size_cache.hpp')
$folderCacheCommand = @($folderCachePlan.requiredLocalCommands | Where-Object id -eq 'unit-tests')
Assert-Selector ($folderCacheCommand.Count -eq 1 -and 'tools/native_component_tests.ps1' -in $folderCacheCommand[0].arguments) 'private cache selects its complete native cohort once'
foreach ($id in @('release-build', 'scanner-preflight', 'gui-smoke', 'changed-refactor-audit')) {
    Assert-Selector (Test-RequiredCommand -Plan $folderCachePlan -Id $id) "cache mapping preserves independent production qualification: $id"
}
foreach ($monitorPath in @('src/app/cpu_sampling.hpp', 'src/app/pdh_percentage_sampler.hpp',
        'src/app/performance_counters.hpp', 'src/app/graph_series.hpp', 'src/app/main_window_monitor.cpp')) {
    $monitorPlan = Get-FlitzZipVerificationPlan -ChangedPath @($monitorPath)
    $monitorTests = @($monitorPlan.requiredLocalCommands | Where-Object id -eq 'unit-tests')
    Assert-Selector ($monitorTests.Count -eq 1 -and 'tools/native_component_tests.ps1' -in $monitorTests[0].arguments) "reviewed monitor inputs select their native consumers: $monitorPath"
    foreach ($id in @('release-build', 'scanner-preflight', 'gui-smoke', 'changed-refactor-audit')) {
        Assert-Selector (Test-RequiredCommand -Plan $monitorPlan -Id $id) "monitor changes preserve their owning gate: $monitorPath / $id"
    }
    Assert-Selector ((Test-Workflow -Plan $monitorPlan -Name 'windows-ci') -and
        (Test-Workflow -Plan $monitorPlan -Name 'security') -and $monitorPlan.postPushAuditRequired) "monitor changes retain hosted native/security acceptance: $monitorPath"
}
Assert-Selector (Test-RequiredCommand -Plan $nativeToolPlan -Id 'native-selection-contracts') 'component driver changes require actual selection/execution contracts'
Assert-Selector (-not (Test-RequiredCommand -Plan $nativeToolPlan -Id 'unit-tests')) 'component driver contracts do not require an unchanged native suite'
$nativeRunnerPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tests/cpp/test_main.cpp')
Assert-Selector (Test-RequiredCommand -Plan $nativeRunnerPlan -Id 'native-runner-contracts') 'runner source changes require compiled production registry contracts'
Assert-Selector (-not (Test-RequiredCommand -Plan $nativeRunnerPlan -Id 'unit-tests')) 'runner-only edits must not repeat unrelated codec cases'
$sharedNativePlan = Get-FlitzZipVerificationPlan -ChangedPath @('src/gpu/hip_codec_support.hpp', 'tools/rocm_toolchain.ps1')
Assert-Selector (-not (Test-RequiredCommand -Plan $sharedNativePlan -Id 'rocm-toolchain-tests')) 'full native driver already executes compiler contracts'
$componentToolPlan = Get-FlitzZipVerificationPlan -ChangedPath @('src/gpu/hip_codec_static_prefix.hip.cpp', 'tools/rocm_toolchain.ps1')
Assert-Selector (Test-RequiredCommand -Plan $componentToolPlan -Id 'rocm-toolchain-tests') 'component driver must retain separately changed compiler contracts'

$gpuPlan = Get-FlitzZipVerificationPlan -ChangedPath @("src/gpu/dictionary_candidate.cpp")
Assert-Selector $gpuPlan.scope.touchesPerformance "GPU codec changes must retain performance verification"
Assert-Selector (($gpuPlan.requiredLocalCommands | Where-Object id -eq 'unit-tests').command -match 'native_component_tests\.ps1') 'reviewed dictionary mechanism must execute its canonical component cohort'
Assert-Selector (-not (Test-Workflow -Plan $gpuPlan -Name "benchmark-graph")) "GPU source alone must not wait for a path-filtered graph workflow"

foreach ($path in @('tools/flitzzip_verification.psm1', 'tools/native_ci.ps1', 'tools/ci_native_plan.ps1')) {
    $routing = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $routing -Id 'security-scan') "routing owns security admission: $path"
    Assert-Selector ((Test-Workflow -Plan $routing -Name 'security') -and $routing.postPushAuditRequired) `
        "routing changes retain hosted analysis and exact-source audit: $path"
}

foreach ($case in @(
    @('.github/workflows/fuzzing.yml', $true), @('.clusterfuzzlite/build.sh', $true),
    @('tools/test_fuzz_build.py', $true), @('fuzz/archive_index_fuzzer.cpp', $true),
    @('src/ar/ar_adapter.cpp', $true), @('src/ar/ar_reader.hpp', $true),
    @('src/core/checksum.cpp', $true), @('src/iso/iso_adapter.cpp', $true),
    @('third_party/miniz/miniz.c', $true), @('src/gpu/hip_codec.hip.cpp', $false),
    @('src/app/main_window.cpp', $false), @('src/zip/zip_adapter.cpp', $false),
    @('tools/agent_context.py', $false), @('docs/targeted-verification.md', $false)
)) {
    $selected = Test-LongRunningWorkflow -Plan (Get-FlitzZipVerificationPlan -ChangedPath @($case[0])) -Name 'fuzzing'
    Assert-Selector ($selected -eq $case[1]) "hosted fuzz input ownership: $($case[0])"
    Assert-Selector ((Test-OwnedWorkflowPathFilter -Workflow fuzzing -Path $case[0]) -eq $selected) "fuzz planner/trigger parity: $($case[0])"
}
$root = Split-Path -Parent $PSScriptRoot
$fuzzBuild = Get-Content -LiteralPath (Join-Path $root '.clusterfuzzlite/build.sh') -Raw
foreach ($dependency in [regex]::Matches($fuzzBuild, '(?:src|fuzz|third_party)/[\w./-]+\.(?:cpp|c|hpp|h)\b')) {
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow fuzzing -Path $dependency.Value) "actual declared fuzzer input must trigger hosted fuzzing: $($dependency.Value)"
}
foreach ($case in @(
    @('.github/openvas/resolve_config.cjs', $true), @('.github/workflows/greenbone-openvas-vulnetix.yml', $true),
    @('.github/workflows/greenbone-openvas-live.yml', $true), @('.github/requirements/requirements-gvm-tools-linux.txt', $true),
    @('tools/agent_context.py', $false), @('src/core/checksum.cpp', $false), @('docs/targeted-verification.md', $false)
)) {
    $selected = Test-Workflow -Plan (Get-FlitzZipVerificationPlan -ChangedPath @($case[0])) -Name 'greenbone-openvas-vulnetix'
    Assert-Selector ($selected -eq $case[1]) "offline Greenbone input ownership: $($case[0])"
    Assert-Selector ((Test-OwnedWorkflowPathFilter -Workflow greenbone-openvas-vulnetix -Path $case[0]) -eq $selected) "Greenbone planner/trigger parity: $($case[0])"
}

$archivePlan = Get-FlitzZipVerificationPlan -ChangedPath @("src/zip/zip_adapter.cpp")
Assert-Selector (Test-RequiredCommand -Plan $archivePlan -Id "security-scan") "archive parser changes must run security scan"
Assert-Selector (Test-RequiredCommand -Plan $archivePlan -Id "compatibility-interop-smoke") "archive parser changes must run external compatibility interop smoke"
Assert-Selector (Test-RequiredCommand -Plan $archivePlan -Id "format-matrix-smoke") "archive parser changes must run the registry-wide format matrix smoke"
Assert-Selector (Test-RequiredCommand -Plan $archivePlan -Id "short-fuzz-smoke") "archive parser changes must run short fuzz smoke"
Assert-Selector (-not (Test-Workflow -Plan $archivePlan -Name "fuzzing")) "archive parser changes must not block normal waits on fuzzing"
Assert-Selector (-not (Test-LongRunningWorkflow -Plan $archivePlan -Name "fuzzing")) "ZIP is not compiled by the hosted fuzz build and must not start unrelated sanitizer jobs"

foreach ($interopInput in @('tools/compatibility_interop_smoke.ps1', 'tools/native_wire_interop.py',
        'src/core/archive_blocks.cpp', 'src/core/archive_blocks.hpp', 'src/core/archive_block_types.hpp')) {
    $interopPlan = Get-FlitzZipVerificationPlan -ChangedPath @($interopInput) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $interopPlan -Id 'compatibility-interop-smoke') "interop inputs must run their smoke: $interopInput"
}

# Shared archive workflow inputs must reach the matrix locally and on the hosted build.
$archiveWorkflowInputs = [ordered]@{
    'src/core/archive_inspection.cpp' = 'parser'
    'src/core/archive_inspection.hpp' = 'parser'
    'src/core/archive_stream_progress.hpp' = 'parser'
    'src/core/pinned_archive_input.hpp' = 'parser'
    'src/core/archive_input_range.hpp' = 'parser'
    'src/core/archive_operations.cpp' = 'routing'
    'src/core/archive_operations.hpp' = 'routing'
    'src/cli/main.cpp' = 'cli'
    'src/cli/inspection_output.hpp' = 'cli'
    'src/cli/json_output.hpp' = 'cli'
    'src/cli/verification_output.hpp' = 'cli'
    'src/cli/usage_output.hpp' = 'cli'
}
foreach ($path in $archiveWorkflowInputs.Keys) {
    $expectedInterop = $archiveWorkflowInputs[$path] -ne 'cli'
    $expectedParser = $archiveWorkflowInputs[$path] -eq 'parser'
    $archiveWorkflow = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $archiveWorkflow -Id 'format-matrix-smoke') "archive workflow inputs require the format matrix: $path"
    Assert-Selector ((Test-RequiredCommand -Plan $archiveWorkflow -Id 'compatibility-interop-smoke') -eq $expectedInterop) "archive readers and routing require independent interoperability: $path"
    Assert-Selector ((Test-RequiredCommand -Plan $archiveWorkflow -Id 'short-fuzz-smoke') -eq $expectedParser) "archive reader inputs retain their short fuzz check: $path"
    Assert-Selector (Test-Workflow -Plan $archiveWorkflow -Name 'windows-ci') "archive workflow inputs require the hosted Windows run: $path"
    $hostedArchiveWorkflow = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Release
    Assert-Selector ($hostedArchiveWorkflow.build -and $hostedArchiveWorkflow.formatMatrix) "hosted matrix keeps its native build producer: $path"
}

$guiPlan = Get-FlitzZipVerificationPlan -ChangedPath @("src/app/main_window.cpp")
Assert-Selector (Test-RequiredCommand -Plan $guiPlan -Id "gui-smoke") "GUI changes must run GUI smoke"
Assert-Selector (Test-Workflow -Plan $guiPlan -Name "windows-ci") "GUI changes must wait for windows-ci"

$guiHelperPlan = Get-FlitzZipVerificationPlan -ChangedPath @("tools/FlitzZip.GuiSmoke.Ui.psm1")
Assert-Selector $guiHelperPlan.scope.touchesGui "GUI smoke helpers must be classified as GUI changes"
Assert-Selector (Test-RequiredCommand -Plan $guiHelperPlan -Id "gui-smoke") "GUI smoke helper changes must exercise the GUI"
Assert-Selector (Test-Workflow -Plan $guiHelperPlan -Name "windows-ci") "GUI smoke helper changes must select Windows CI"
foreach ($driver in @('tools/gui_smoke.ps1', 'tools/FlitzZip.GuiSmoke.Ui.psm1', 'tools/FlitzZip.GuiSmoke.Pickers.psm1', 'tools/FlitzZip.GuiSmoke.Hover.psm1', 'tools/FlitzZip.GuiSmoke.Restore.psm1')) {
    $driverPlan = Get-FlitzZipVerificationPlan -ChangedPath @($driver)
    foreach ($id in @('scanner-preflight', 'gui-native-receipt', 'gui-smoke')) {
        Assert-Selector (Test-RequiredCommand -Plan $driverPlan -Id $id) "GUI driver retains real qualification: $driver / $id"
    }
    foreach ($id in @('release-build', 'unit-tests')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $driverPlan -Id $id)) "GUI driver must not repeat unchanged native production: $driver / $id"
    }
    $receipt = @($driverPlan.requiredLocalCommands | Where-Object id -eq 'gui-native-receipt')[0]
    foreach ($argument in @('tools.native_build_receipt', 'validate', '--configuration', 'Release', '--require-hip')) {
        Assert-Selector ($argument -in $receipt.arguments) "GUI driver admission must validate source-current HIP artifacts: $argument"
    }
    $ids = @($driverPlan.requiredLocalCommands.id)
    Assert-Selector ([Array]::IndexOf($ids, 'gui-native-receipt') -lt [Array]::IndexOf($ids, 'gui-smoke')) 'Receipt admission precedes launching the GUI'
    foreach ($product in @('src/app/main_window.cpp', 'resources/brand/flitzzip-logo.svg', 'tools/generate_brand_logo_header.ps1')) {
        $mixedPlan = Get-FlitzZipVerificationPlan -ChangedPath @($driver, $product)
        foreach ($id in @('release-build', 'unit-tests', 'gui-smoke')) {
            Assert-Selector (Test-RequiredCommand -Plan $mixedPlan -Id $id) "Mixed driver/product changes preserve native qualification: $product / $id"
        }
    }
    $fullDriverPlan = Get-FlitzZipVerificationPlan -ChangedPath @($driver) -SuspectGlobalBug
    foreach ($id in @('release-build', 'unit-tests', 'gui-smoke')) {
        Assert-Selector (Test-RequiredCommand -Plan $fullDriverPlan -Id $id) "Explicit full qualification remains available for GUI drivers: $id"
    }
}

foreach ($path in @("src/core/archive_name_encoding.cpp", "src/core/archive_name_encoding.hpp")) {
    $encodingPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector $encodingPlan.scope.touchesArchiveParser "archive name decoding must be classified as a parser boundary: $path"
    Assert-Selector (Test-RequiredCommand -Plan $encodingPlan -Id "format-matrix-smoke") "name decoding changes must run the format matrix: $path"
    Assert-Selector (Test-LongRunningWorkflow -Plan $encodingPlan -Name "fuzzing") "name decoding changes must observe fuzzing: $path"
}

$componentCases = @(
    @('.clusterfuzzlite/build.sh', 'short-fuzz-smoke'),
    @('.clusterfuzzlite/local_smoke.sh', 'fuzz-memory-tests'),
    @('.clusterfuzzlite/Dockerfile', 'fuzz-resource-tests'),
    @('.clusterfuzzlite/project.yaml', 'short-fuzz-smoke'),
    @('tools/test_verification_selector.ps1', 'verification-selector-self-test'),
    @('tools/build_parallelism.ps1', 'build-parallelism-test'),
    @('tools/test_build_parallelism.ps1', 'build-parallelism-test'),
    @('tools/analyze_hip_trace.py', 'hip-api-trace-tests'),
    @('tools/test_hip_trace.py', 'hip-api-trace-tests'),
    @('tools/refactor_audit.ps1', 'refactor-audit-tests'),
    @('tools/test_refactor_audit.ps1', 'refactor-audit-tests'),
    @('tools/security_scan.ps1', 'security-scan-tests'),
    @('tools/test_security_scan.ps1', 'security-scan-tests'),
    @('.github/scanner-governance-baseline.json', 'github-post-push-audit-tests')
)
foreach ($path in @('.clusterfuzzlite/build.sh', '.clusterfuzzlite/local_smoke.sh',
        '.clusterfuzzlite/Dockerfile', '.clusterfuzzlite/project.yaml', '.semgrepignore')) {
    $contractPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-Workflow -Plan $contractPlan -Name 'component-contracts') "mechanism changes must select hosted contracts: $path"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path) "selected contracts must actually run on push and PR: $path"
}
foreach ($case in $componentCases) {
    $componentPlan = Get-FlitzZipVerificationPlan -ChangedPath @($case[0])
    Assert-Selector (-not $componentPlan.scope.fullEscalationRequired) "tool changes must select component contracts, not all product checks: $($case[0])"
    Assert-Selector (Test-RequiredCommand -Plan $componentPlan -Id $case[1]) "required component contract missing: $($case[0])"
    Assert-Selector (-not (Test-RequiredCommand -Plan $componentPlan -Id 'gui-smoke')) "tool changes must not launch the GUI: $($case[0])"
    Assert-Selector (-not (Test-RequiredCommand -Plan $componentPlan -Id 'package-smoke')) "tool changes must not package the product: $($case[0])"
}

foreach ($path in @('tools/analyze_hip_trace.py', 'tools/test_hip_trace.py')) {
    $tracePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    foreach ($id in @('release-build', 'unit-tests', 'benchmark-tooling-tests', 'ram-benchmark-sweep')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $tracePlan -Id $id)) "offline HIP trace tools must not rerun native workloads or graph checks: $path, $id"
    }
    Assert-Selector (Test-Workflow -Plan $tracePlan -Name 'component-contracts') "trace contracts must run on the hosted component path: $path"
}

$cmakeManifestPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/cmake-toolchain.sha256')
foreach ($path in @('tools/cmake_toolchain.ps1', 'tools/cmake-toolchain.sha256')) {
    $cmakeProducerPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $cmakeProducerPlan -Id 'package-smoke') "CMake/CPack changes require their portable package consumer: $path"
    Assert-Selector (Test-RequiredCommand -Plan $cmakeProducerPlan -Id 'msi-identity-smoke') "CMake/CPack changes require their MSI authoring consumer: $path"
    $packageCommands = @($cmakeProducerPlan.requiredLocalCommands | Where-Object { $_.id -eq 'package-smoke' })
    Assert-Selector ($packageCommands.Count -eq 1 -and '-CreateMsi' -in $packageCommands[0].arguments) "CMake/CPack changes must author an actual MSI: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $cmakeProducerPlan -Id 'gui-smoke')) "CMake changes must not launch the GUI: $path"
}
$cmakeTestOnlyPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/test_cmake_toolchain.ps1')
Assert-Selector (-not (Test-RequiredCommand -Plan $cmakeTestOnlyPlan -Id 'package-smoke')) 'CMake test-only changes must not package unchanged product inputs'
Assert-Selector $cmakeManifestPlan.scope.touchesVerification 'CMake provenance must be classified as verification input'
Assert-Selector (Test-RequiredCommand -Plan $cmakeManifestPlan -Id 'release-build') 'Changed CMake provenance requires a native build'
Assert-Selector (Test-RequiredCommand -Plan $cmakeManifestPlan -Id 'cmake-toolchain-tests') 'Changed CMake provenance requires its direct contracts'
foreach ($workflow in @('windows-ci', 'rocm-qualification', 'zstd-sanitizers')) {
    Assert-Selector (Test-Workflow -Plan $cmakeManifestPlan -Name $workflow) "CMake provenance must select $workflow"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow $workflow -Path 'tools/cmake-toolchain.sha256') "CMake provenance must trigger $workflow"
}

$workflowPlan = Get-FlitzZipVerificationPlan -ChangedPath @(".github/workflows/security-code-scanning.yml")
foreach ($path in @('tools/native_build_provenance.py', 'tools/native_build_receipt.py',
        'tools/test_native_build_provenance.py', 'tools/test_native_build_receipt.py')) {
    $receiptPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector $receiptPlan.scope.touchesVerification "Receipt producer/consumer changes require verification coverage: $path"
    Assert-Selector (Test-RequiredCommand -Plan $receiptPlan -Id 'native-build-receipt-tests') "Receipt contracts must be executable: $path"
    $expectsBuild = $path -match '^tools/native_build_'
    Assert-Selector ((Test-RequiredCommand -Plan $receiptPlan -Id 'release-build') -eq $expectsBuild) "only production receipt inputs require rebuilding artifacts: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $receiptPlan -Id 'unit-tests')) "receipt-only changes must not rerun unrelated codec tests: $path"
}
foreach ($path in @('tools/rocm_toolchain.ps1', 'tools/bootstrap_rocm_sdk.py', 'tools/test_bootstrap_rocm_sdk.py',
        'tools/test_rocm_toolchain.ps1', 'tools/rocm-sdk-lock.json', 'tools/compile_hip_object.ps1',
        'tools/process_environment.ps1', 'tools/test_process_environment.ps1')) {
    $rocmPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector $rocmPlan.scope.touchesVerification "ROCm build/provisioning inputs require compiler and verifier coverage: $path"
    $expectedContract = switch -Regex ($path) {
        'bootstrap_rocm_sdk|rocm-sdk-lock' { 'rocm-bootstrap-tests'; break }
        'process_environment' { 'process-environment-tests'; break }
        default { 'rocm-toolchain-tests' }
    }
    Assert-Selector (Test-RequiredCommand -Plan $rocmPlan -Id $expectedContract) "ROCm changes require their component contracts: $path"
    $expectsBuild = $path -notmatch '/test_'
    Assert-Selector ((Test-RequiredCommand -Plan $rocmPlan -Id 'release-build') -eq $expectsBuild) "only production build inputs require rebuilding artifacts: $path"
}
Assert-Selector (Test-RequiredCommand -Plan $workflowPlan -Id "security-scan") "workflow changes must run security scan"
Assert-Selector (Test-Workflow -Plan $workflowPlan -Name "lint") "workflow changes must wait for lint"
Assert-Selector (-not (Test-Workflow -Plan $workflowPlan -Name "benchmark-graph")) "scanner workflow changes must not dispatch unrelated graph validation"
Assert-Selector (Test-Workflow -Plan $workflowPlan -Name "security") "workflow changes must wait for security"
Assert-Selector (Test-Workflow -Plan $workflowPlan -Name "scorecard") "workflow changes must wait for scorecard"
Assert-Selector $workflowPlan.postPushAuditRequired "workflow changes must require post-push audit"
$benchmarkPlan = Get-FlitzZipVerificationPlan -ChangedPath @("docs/benchmarks/data/neutron-canterbury.json")
Assert-Selector (Test-Workflow -Plan $benchmarkPlan -Name "benchmark-graph") "benchmark records must wait for graph regeneration"
Assert-Selector (Test-RequiredCommand -Plan $benchmarkPlan -Id "benchmark-tooling-tests") "benchmark data must retain graph contracts"
$svgPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/render_svg_graph.py', 'tools/test_svg_graph.py', 'resources/benchmarks/chart-template.svg')
Assert-Selector (-not $svgPlan.scope.requiresClassificationReview) 'shared SVG document changes must have an explicit graph classification'
$svgTests = @($svgPlan.requiredLocalCommands | Where-Object { $_.id -eq 'benchmark-tooling-tests' })
Assert-Selector ($svgTests.Count -eq 1 -and $svgTests[0].arguments -contains 'tools.test_svg_graph') 'shared SVG document changes must run their passive-markup contracts'
Assert-Selector (Test-Workflow -Plan $svgPlan -Name 'benchmark-graph') 'shared SVG document changes must select hosted byte-exact graph checks'
Assert-Selector (-not (Test-RequiredCommand -Plan $svgPlan -Id 'release-build')) 'shared SVG documentation tooling must not trigger a product rebuild'
foreach ($path in @('docs/benchmarks/corpora.md', 'docs/benchmarks/study-methodology.md')) {
    $benchmarkNarrativePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not (Test-RequiredCommand -Plan $benchmarkNarrativePlan -Id 'benchmark-tooling-tests')) "benchmark narrative alone must not rerun unchanged graph contracts: $path"
    Assert-Selector (-not (Test-Workflow -Plan $benchmarkNarrativePlan -Name 'benchmark-graph')) "benchmark narrative alone must not wait for a path-filtered graph workflow: $path"
    Assert-Selector (Test-RequiredCommand -Plan $benchmarkNarrativePlan -Id 'changed-hygiene') "benchmark narrative retains source hygiene: $path"
    Assert-Selector (Test-RequiredCommand -Plan $benchmarkNarrativePlan -Id 'language-lint') "benchmark narrative retains documentation lint: $path"
}
$benchmarkCorpusPinPlan = Get-FlitzZipVerificationPlan -ChangedPath @('docs/benchmarks/corpora/household-power-source.json')
Assert-Selector (-not (Test-Workflow -Plan $benchmarkCorpusPinPlan -Name 'benchmark-graph')) 'corpus configuration is not measurement graph input'
Assert-Selector (-not (Test-RequiredCommand -Plan $benchmarkCorpusPinPlan -Id 'benchmark-tooling-tests')) 'corpus configuration does not select unrelated graph contracts'
Assert-Selector (Test-RequiredCommand -Plan $benchmarkCorpusPinPlan -Id 'benchmark-corpus-acquisition-test') 'nested source pins retain acquisition contracts'
Assert-Selector (Test-Workflow -Plan $benchmarkCorpusPinPlan -Name 'security') 'download configuration retains hosted scanner coverage'
foreach ($path in @('.github/scanner-metadata-reviews.csv', 'tools/scanner_metadata_review.py', 'tools/test_scanner_metadata_review.py')) {
    $metadataReviewPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $metadataReviewPlan -Id 'scanner-metadata-review-tests') "metadata review inputs retain exact snapshot contracts: $path"
    Assert-Selector (Test-Workflow -Plan $metadataReviewPlan -Name 'security') "metadata review inputs retain hosted scans: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $metadataReviewPlan -Id 'release-build')) "metadata review alone must not build the product: $path"
}
foreach ($path in @("tools/benchmark_cache.py", "tools/test_benchmark_cache.py", "tools/benchmark_comparators.py", "tools/test_benchmark_comparators.py", "tools/benchmark_permissions.json", "docs/benchmark-permissions.md", "docs/benchmark-research.md", "docs/comparative-benchmark-methodology.md")) {
    $benchmarkToolPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $benchmarkToolPlan -Id "benchmark-tooling-tests") "benchmark tools and policies require offline validation: $path"
    Assert-Selector (Test-Workflow -Plan $benchmarkToolPlan -Name "benchmark-graph") "benchmark tooling changes must select graph validation: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $benchmarkToolPlan -Id "release-build")) "benchmark tooling alone must not rebuild the application: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $benchmarkToolPlan -Id "gui-smoke")) "benchmark tooling alone must not launch the GUI: $path"
}
Assert-Selector (Test-RequiredCommand -Plan $workflowPlan -Id "secret-report-tests") "workflow changes must test secret artifact redaction"
foreach ($path in @('.github/gitleaks.toml', 'tools/test_gitleaks_policy.py')) {
    $secretPolicyPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $secretPolicyPlan -Id 'gitleaks-policy-tests') "checksum policy must test its narrow exceptions: $path"
    Assert-Selector (Test-Workflow -Plan $secretPolicyPlan -Name 'security') "checksum policy must exercise the hosted secret scanners: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $secretPolicyPlan -Id 'release-build')) "secret scanner policy alone must not rebuild the product: $path"
}
Assert-Selector (Test-RequiredCommand -Plan $workflowPlan -Id "scanner-coverage-tests") "workflow changes must test complete scanner coverage evidence"
Assert-Selector (Test-RequiredCommand -Plan $workflowPlan -Id 'semgrep-findings-tests') 'workflow changes must test exact Semgrep finding admission'
Assert-Selector (Test-RequiredCommand -Plan $workflowPlan -Id "devskim-provenance-tests") "workflow changes must test exact scanner package provenance"
Assert-Selector (Test-RequiredCommand -Plan $workflowPlan -Id "devskim-report-tests") "workflow changes must test lossless scanner report publication"
Assert-Selector (-not (Test-RequiredCommand -Plan $workflowPlan -Id "greenbone-config-tests")) "scanner workflow changes must not test an unrelated broker"

foreach ($path in @(".semgrepignore", "tools/semgrep_coverage.py", "tools/test_semgrep_coverage.py")) {
    $coveragePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $coveragePlan -Id "scanner-coverage-tests") "coverage changes must run their offline regressions: $path"
    Assert-Selector (Test-Workflow -Plan $coveragePlan -Name "security") "coverage changes must exercise the real scanner report: $path"
    Assert-Selector (Test-RequiredCommand -Plan $coveragePlan -Id "security-scan") "scanner coverage inputs must retain local security policy enforcement: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $coveragePlan -Id "release-build")) "coverage metadata changes alone must not rebuild the product: $path"
}

foreach ($path in @('tools/executable_path.py', 'tools/test_executable_path.py')) {
    $executablePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    foreach ($id in @('executable-path-contracts', 'settings-evolution-contracts', 'benchmark-tooling-tests',
        'scanner-coverage-tests', 'scanner-preflight-tests', 'scanner-metadata-review-tests',
        'scanner-hosted-review-tests', 'secret-report-tests', 'agent-context-contracts')) {
        Assert-Selector (Test-RequiredCommand -Plan $executablePlan -Id $id) "shared command resolution must qualify its actual consumer: $path/$id"
    }
    Assert-Selector (-not (Test-RequiredCommand -Plan $executablePlan -Id 'release-build')) "tool lookup contracts must not rebuild the product: $path"
    Assert-Selector (Test-Workflow -Plan $executablePlan -Name 'component-contracts') "tool lookup contracts must run in hosted CI: $path"
    Assert-Selector (Test-Workflow -Plan $executablePlan -Name 'benchmark-graph') "tool lookup must retain Linux consumer qualification: $path"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'benchmark-graph' -Path $path) "Linux lookup qualification must trigger for its source/tests: $path"
}

foreach ($path in @('tools/semgrep_findings.py', 'tools/test_semgrep_findings.py', '.github/scanner-false-positive-reviews.csv')) {
    $findingPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $findingPlan -Id 'semgrep-findings-tests') "finding-gate inputs must run direct admission tests: $path"
    Assert-Selector (Test-Workflow -Plan $findingPlan -Name 'security') "finding-gate changes must exercise the hosted scan: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $findingPlan -Id 'release-build')) "finding admission alone must not rebuild the product: $path"
}

foreach ($path in @("tools/devskim_provenance.py", "tools/test_devskim_provenance.py", ".github/requirements/devskim-packaging.json")) {
    $provenancePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $provenancePlan -Id "devskim-provenance-tests") "scanner provenance changes must run their offline regressions: $path"
    Assert-Selector (Test-Workflow -Plan $provenancePlan -Name "security") "scanner provenance changes must exercise the real installation: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $provenancePlan -Id "release-build")) "scanner metadata changes alone must not rebuild the product: $path"
}
foreach ($path in @("tools/devskim_report.py", "tools/test_devskim_report.py")) {
    $reportPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $reportPlan -Id "devskim-report-tests") "report changes must run their offline regressions: $path"
    Assert-Selector (Test-Workflow -Plan $reportPlan -Name "security") "report changes must exercise hosted SARIF validation: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $reportPlan -Id "release-build")) "scanner report changes alone must not rebuild the product: $path"
}

$privateWheelPaths = @('tools/flitz_semgrep_private_wheel_body_child.py', 'tools/flitz_semgrep_private_wheel_body_parent.py',
        'tools/flitz_semgrep_private_wheel_inventory.py', 'tools/test_flitz_semgrep_private_wheel_inventory.py',
        'tools/flitz_semgrep_private_wheel_stock.py', 'tools/test_flitz_semgrep_private_wheel_stock.py',
        'tools/flitz_private_held_source_loader.py', 'tools/test_flitz_private_held_source_loader.py',
        '.github/workflows/security-code-scanning.yml')
$privateWheelArguments = @('-3', '-B', '-m', 'unittest', 'tools.test_flitz_semgrep_private_wheel_inventory',
    'tools.test_flitz_semgrep_private_wheel_stock', 'tools.test_flitz_private_held_source_loader')
foreach ($path in $privateWheelPaths) {
    $privateWheelPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not $privateWheelPlan.scope.requiresClassificationReview) "known private wheel source path: $path"
    $privateWheelCommands = @($privateWheelPlan.requiredLocalCommands | Where-Object { $_.id -ceq 'private-wheel-inert-source-contracts' })
    Assert-Selector ($privateWheelCommands.Count -eq 1) "private wheel source requires one exact offline contract: $path"
    $privateWheelCommand = $privateWheelCommands[0]
    Assert-Selector ($privateWheelCommand.executable -ceq 'py' -and $privateWheelCommand.stage -ceq 'local' -and
        $privateWheelCommand.requirement -ceq 'required' -and
        (@($privateWheelCommand.arguments) -join '|') -ceq ($privateWheelArguments -join '|')) "private wheel test command identity changed: $path"
    foreach ($workflow in @('component-contracts', 'lint', 'security')) {
        Assert-Selector (Test-Workflow -Plan $privateWheelPlan -Name $workflow) "private wheel source requires hosted $workflow coverage: $path"
    }
    foreach ($id in @('release-build', 'unit-tests', 'gui-smoke', 'package-smoke')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $privateWheelPlan -Id $id)) "private wheel tests must not invoke unrelated product command $id"
    }
}
foreach ($path in @('tools/flitz_semgrep_private_wheel_body_child.py.bak',
        'tools/flitz_private_held_source_loader_extra.py', 'docs/fixed70-private-wheel.md')) {
    $privateWheelOtherPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not (Test-RequiredCommand -Plan $privateWheelOtherPlan -Id 'private-wheel-inert-source-contracts')) "unrelated path must not admit private wheel tests: $path"
}

foreach ($path in @('tools/pillow_security_wheel_build.py', 'tools/pillow_security_wheel_qualification.py',
        'tools/test_pillow_runtime_observation.py', '.github/workflows/pillow-security-wheel-qualification.yml',
        '.github/workflows/pillow-security-stock-qualification.yml')) {
    $pillowPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not $pillowPlan.scope.requiresClassificationReview) "known Pillow qualification path: $path"
    Assert-Selector (Test-RequiredCommand -Plan $pillowPlan -Id 'pillow-runtime-observation-tests') "Pillow diagnostics require offline contracts: $path"
    Assert-Selector (Test-Workflow -Plan $pillowPlan -Name 'component-contracts') "Pillow diagnostics require hosted offline contracts: $path"
    Assert-Selector (Test-Workflow -Plan $pillowPlan -Name 'lint') "Pillow diagnostic source requires lint: $path"
    if ($path -clike 'tools/*') {
        Assert-Selector (-not (Test-RequiredCommand -Plan $pillowPlan -Id 'release-build')) "Pillow tool tests must not rebuild the product: $path"
    }
}

foreach ($path in @("tools/test_semgrep_installation.py", "tools/test_semgrep_runtime.py", "tools/semgrep_distribution.py", "tools/test_semgrep_distribution.py", "tools/atomic_file.py", "tools/test_atomic_file.py", "tools/semgrep_lock.py", "tools/test_semgrep_lock.py", "tools/scanner_requirements.py", "tools/scanner_dependency_snapshot.py", "tools/test_scanner_dependency_snapshot.py", ".github/requirements/semgrep-distribution.json", ".github/requirements/requirements-semgrep-linux.in", ".github/requirements/requirements-semgrep-linux.txt", ".github/workflows/security-code-scanning.yml")) {
    $scannerPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $scannerPlan -Id "scanner-installation-tests") "scanner changes require official pin, hash and production-install regressions: $path"
    Assert-Selector (Test-Workflow -Plan $scannerPlan -Name "security") "scanner changes require Linux runtime checks in the hosted security workflow: $path"
}

foreach ($path in @('tools/atomic_file.py', 'tools/test_atomic_file.py', 'tools/semgrep_lock.py', 'tools/test_semgrep_lock.py')) {
    $bindingPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $bindingPlan -Id 'semgrep-lock-contracts') "artifact publication changes require binding and atomic failure controls: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $bindingPlan -Id 'release-build')) "tool artifact publication must not rebuild the product: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $bindingPlan -Id 'unit-tests')) "tool artifact publication must retain its offline consumer scope: $path"
    Assert-Selector (-not $bindingPlan.scope.fullEscalationRequired) "new publication helpers must have explicit scope: $path"
}

foreach ($path in @("tools/redact_trufflehog.py", "tools/test_redact_trufflehog.py", "tools/scan_trufflehog.sh",
        ".github/scanner-secret-reviews.json", ".github/scanner-secret-reviews-crawl4ai.json",
        ".github/scanner-secret-reviews-crawl4ai-tests.json",
        "third_party/upstream/nltk/source.zip")) {
    $redactionPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not $redactionPlan.scope.fullEscalationRequired) "secret report changes require their contracts, not product-wide tests: $path"
    Assert-Selector (Test-RequiredCommand -Plan $redactionPlan -Id "secret-report-tests") "redaction changes must execute their regressions: $path"
    Assert-Selector (Test-Workflow -Plan $redactionPlan -Name "security") "redaction changes must require hosted scanner validation: $path"
}

foreach ($directory in @('docs', 'docs/history/security')) {
    foreach ($reviewName in @('nltk-ssrf-fixture', 'crawl4ai-public-proxy', 'crawl4ai-public-test')) {
        $path = "$directory/security-$reviewName-review-2026-10-06.md"
        $evidencePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
        Assert-Selector (Test-RequiredCommand -Plan $evidencePlan -Id 'secret-report-tests') "evidence relocation must exercise the actual review consumer: $path"
        Assert-Selector (Test-Workflow -Plan $evidencePlan -Name 'security') "evidence relocation retains hosted secret scanning: $path"
        Assert-Selector (-not (Test-RequiredCommand -Plan $evidencePlan -Id 'release-build')) "evidence relocation must not rebuild unchanged native source: $path"
        Assert-Selector (-not (Test-RequiredCommand -Plan $evidencePlan -Id 'unit-tests')) "evidence relocation must not repeat unchanged native tests: $path"
    }
}
$securityGuidePlan = Get-FlitzZipVerificationPlan -ChangedPath @('SECURITY.md')
Assert-Selector $securityGuidePlan.scope.docsOnly 'the security contact policy is a known documentation input'
Assert-Selector (Test-RequiredCommand -Plan $securityGuidePlan -Id 'language-lint') 'security policy prose retains lint'
$designReferencePlan = Get-FlitzZipVerificationPlan -ChangedPath @('resources/design/flitzzip-ui-reference.png')
Assert-Selector $designReferencePlan.scope.docsOnly 'design reference artwork is documentation, not native UI rendering input'
Assert-Selector (-not $designReferencePlan.scope.touchesGui) 'design reference updates must not launch the GUI'
foreach ($id in @('release-build', 'unit-tests', 'gui-smoke')) {
    Assert-Selector (-not (Test-RequiredCommand -Plan $designReferencePlan -Id $id)) "design reference alone must not execute product work: $id"
}
$productArtworkPlan = Get-FlitzZipVerificationPlan -ChangedPath @('resources/brand/flitzzip-logo.svg')
Assert-Selector $productArtworkPlan.scope.touchesGui 'actual product artwork retains GUI verification'
foreach ($path in @('docs/performance-block-size-validation.md', 'docs/compression-level-and-benchmark-suite.md')) {
    $performanceGuidePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (-not $performanceGuidePlan.scope.touchesPerformance) 'prose edits are not changes to measured execution'
    Assert-Selector ($performanceGuidePlan.manualLocalCommands.Count -eq 0) 'performance guide edits must not repeat an unchanged native benchmark'
}
foreach ($path in @('docs/benchmarks/data/neutron-canterbury.json', 'docs/benchmarks/data/neutron-pythia14m.json')) {
    $publishedStudyPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $publishedStudyPlan -Id 'neutron-public-corpus-test') 'current Neutron measurements require their exact publication consumer'
    Assert-Selector (-not (Test-RequiredCommand -Plan $publishedStudyPlan -Id 'release-build')) 'publication checks do not rebuild or repeat measured workloads'
}
$activeReviewPlan = Get-FlitzZipVerificationPlan -ChangedPath @('docs/security-reviews/nltk-public-fixture.md')
Assert-Selector (Test-RequiredCommand -Plan $activeReviewPlan -Id 'secret-report-tests') 'active security evidence retains its exact source consumer after relocation'

$packagingPlan = Get-FlitzZipVerificationPlan -ChangedPath @("CMakeLists.txt")
foreach ($guardPath in @('tools/zstd_rewrite_policy.ps1', 'tools/test_zstd_rewrite_policy.ps1',
        'cmake/ZstdRawBlockWriter.c', 'cmake/ZstdLegacyStreamV05.c', 'tests/cpp/test_zstd_bounds.cpp',
        'tools/security_scan.ps1', 'tools/verify_change_hygiene.ps1')) {
    $guardPlan = Get-FlitzZipVerificationPlan -ChangedPath @($guardPath)
    Assert-Selector (Test-RequiredCommand -Plan $guardPlan -Id 'zstd-rewrite-policy-contracts') "Zstandard recurrence guards must execute for their inputs and consumers: $guardPath"
    Assert-Selector (Test-FlitzZipToolContractCommand -Command @($guardPlan.requiredLocalCommands | Where-Object { $_.id -eq 'zstd-rewrite-policy-contracts' })[0]) "Zstandard guard must project into hosted tool contracts: $guardPath"
}
foreach ($guardPath in @('tools/zstd_rewrite_policy.ps1', 'tools/test_zstd_rewrite_policy.ps1')) {
    $guardPlan = Get-FlitzZipVerificationPlan -ChangedPath @($guardPath)
    Assert-Selector (-not (Test-RequiredCommand -Plan $guardPlan -Id 'release-build')) "policy-only edits must not require unrelated native rebuilds: $guardPath"
    Assert-Selector (Test-Workflow -Plan $guardPlan -Name 'security') "Zstandard guard retains hosted security validation: $guardPath"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $guardPath) "Zstandard guard inputs must trigger hosted contracts: $guardPath"
}
foreach ($sanitizerPath in @('tools/test_zstd_sanitizers.ps1', '.github/workflows/zstd-sanitizers.yml',
        'tools/cmake_toolchain.ps1', 'tools/cmake-toolchain.sha256', 'tools/build_parallelism.ps1', 'tools/local_resources.ps1',
        'tools/process_environment.ps1', 'tools/native_build_provenance.py', 'tests/cpp/test_util.hpp',
        'tests/cpp/test_main.cpp',
        'cmake/ZstdFutureBoundary.c', 'tests/zstd/future/header.c', 'tests/cpp/test_zstd_future.cpp',
        'third_party/upstream/zstd/v1.5.7/zstd-v1.5.7.zip', 'tests/cpp/zstd_legacy_fixture.hpp', 'cmake/ZstdLibrary.cmake',
        'cmake/ZstdTests.cmake', 'cmake/ZstdRawBlockWriter.c', 'tests/zstd/sanitizers/CMakeLists.txt',
        'tests/zstd/sanitizers/asan_control.cpp', 'tests/cmake/test_zstd_asan_control.cmake',
        'tests/cpp/test_zstd_bounds.cpp', 'CMakeLists.txt')) {
    $sanitizerPlan = Get-FlitzZipVerificationPlan -ChangedPath @($sanitizerPath)
    Assert-Selector (Test-RequiredCommand -Plan $sanitizerPlan -Id 'zstd-sanitizer-tests') "Zstandard memory-safety surfaces require qualified sanitizer validation: $sanitizerPath"
    Assert-Selector (-not (Test-FlitzZipToolContractCommand -Command @($sanitizerPlan.requiredLocalCommands | Where-Object { $_.id -eq 'zstd-sanitizer-tests' })[0])) "native sanitizer qualification must not run in offline tool contracts: $sanitizerPath"
    Assert-Selector (Test-Workflow -Plan $sanitizerPlan -Name 'zstd-sanitizers') "sanitizer inputs must select their dedicated hosted workflow: $sanitizerPath"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'zstd-sanitizers' -Path $sanitizerPath) "sanitizer inputs must trigger hosted validation: $sanitizerPath"
}

foreach ($unrelatedPath in @('tools/scanner_preflight.py', '.github/scanner-source-reviews.csv', 'docs/security-code-scanning.md')) {
    $unrelatedPlan = Get-FlitzZipVerificationPlan -ChangedPath @($unrelatedPath)
    Assert-Selector (-not (Test-RequiredCommand -Plan $unrelatedPlan -Id 'zstd-sanitizer-tests')) "unrelated tooling/docs must not rerun native ASan: $unrelatedPath"
    Assert-Selector (-not (Test-OwnedWorkflowPathFilter -Workflow 'zstd-sanitizers' -Path $unrelatedPath)) "unrelated tooling/docs must not trigger the sanitizer workflow: $unrelatedPath"
}
$sanitizerToolPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/test_zstd_sanitizers.ps1')
Assert-Selector (-not (Test-RequiredCommand -Plan $sanitizerToolPlan -Id 'release-build')) 'isolated sanitizer tooling must not select an unrelated product rebuild'
foreach ($metadataPath in @('tools/release_metadata.py', 'tools/test_release_metadata.py')) {
    $metadataPlan = Get-FlitzZipVerificationPlan -ChangedPath @($metadataPath)
    Assert-Selector (Test-RequiredCommand -Plan $metadataPlan -Id 'release-metadata-contracts') "release metadata must run its real behavior contracts: $metadataPath"
    Assert-Selector (Test-RequiredCommand -Plan $metadataPlan -Id 'security-scan') "release metadata retains security policy checks: $metadataPath"
    Assert-Selector (-not (Test-Workflow -Plan $metadataPlan -Name 'windows-ci')) "release metadata has no native compilation consumer: $metadataPath"
    foreach ($id in @('release-build', 'unit-tests', 'package-smoke', 'msi-identity-smoke')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $metadataPlan -Id $id)) "release metadata orchestration must not execute unchanged product work: $metadataPath/$id"
    }
}
foreach ($storePath in @('tools/flitzzip_msix.py', 'tools/test_flitzzip_msix.py',
        'tools/flitzzip_msix_synthetic.py', 'tools/test_flitzzip_msix_synthetic.py')) {
    $storePlan = Get-FlitzZipVerificationPlan -ChangedPath @($storePath)
    Assert-Selector (Test-RequiredCommand -Plan $storePlan -Id 'store-stage-projection-contracts') "Store source must run synthetic projection contracts: $storePath"
    Assert-Selector (Test-Workflow -Plan $storePlan -Name 'component-contracts') "Store source must route to independent offline contracts: $storePath"
    Assert-Selector (-not (Test-Workflow -Plan $storePlan -Name 'cpu-package-validation')) "Store-only source must not trigger unrelated native packaging: $storePath"
    $storeCommand = @($storePlan.requiredLocalCommands | Where-Object id -CEQ 'store-stage-projection-contracts')
    Assert-Selector ($storeCommand.Count -eq 1 -and $storeCommand[0].executable -ceq 'py' -and
        ($storeCommand[0].arguments -join '|') -ceq '-3|-B|-m|unittest|discover|-s|tools|-p|test_flitzzip_msix*.py') "Store source selects exact original synthetic tests: $storePath"
}
$c3Paths = @('tools/c3_runtime_build_evidence.py', 'tools/test_c3_runtime_build_evidence.py')
foreach ($c3Path in $c3Paths) {
    $c3Plan = Get-FlitzZipVerificationPlan -ChangedPath @($c3Path)
    Assert-Selector ($c3Plan.scope.touchesVerification -and -not $c3Plan.scope.requiresClassificationReview -and
        -not $c3Plan.scope.touchesCpp -and -not $c3Plan.scope.touchesNativeBuildInputs -and
        -not $c3Plan.scope.touchesPackaging) "C3 role is an exact offline verification input: $c3Path"
    Assert-Selector (Test-RequiredCommand -Plan $c3Plan -Id 'c3-independent-runtime-evidence-tests') "C3 role requires direct model tests: $c3Path"
    $c3Command = @($c3Plan.requiredLocalCommands | Where-Object id -CEQ 'c3-independent-runtime-evidence-tests')
    Assert-Selector ($c3Command.Count -eq 1 -and $c3Command[0].stage -ceq 'local' -and
        $c3Command[0].requirement -ceq 'required' -and $c3Command[0].executable -ceq 'py' -and
        ($c3Command[0].arguments -join '|') -ceq '-3|-B|-m|unittest|discover|-s|tools|-p|test_c3_runtime_build_evidence.py') "C3 offline exact command: $c3Path"
    foreach ($workflow in @('component-contracts', 'lint', 'security')) {
        Assert-Selector (Test-Workflow -Plan $c3Plan -Name $workflow) "C3 retains verification workflow: $c3Path/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $c3Path) "C3 source triggers component contracts: $c3Path"
    foreach ($workflow in @('windows-ci', 'rocm-qualification', 'cpu-package-validation')) {
        Assert-Selector (-not (Test-Workflow -Plan $c3Plan -Name $workflow)) "C3 source must not trigger native product workflow: $c3Path/$workflow"
    }
    foreach ($id in @('release-build', 'unit-tests', 'package-smoke', 'msi-identity-smoke', 'gui-smoke', 'native-build-receipt-tests')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $c3Plan -Id $id)) "C3 model must not invoke unrelated product or legacy receipt: $c3Path/$id"
    }
}
$c3Combined = Get-FlitzZipVerificationPlan -ChangedPath $c3Paths
Assert-Selector (@($c3Combined.requiredLocalCommands | Where-Object id -CEQ 'c3-independent-runtime-evidence-tests').Count -eq 1) 'C3 pair selects exactly one offline contract'
$c3Near = Get-FlitzZipVerificationPlan -ChangedPath @('tools/c3_runtime_build_evidence_fixture.py')
Assert-Selector (-not (Test-RequiredCommand -Plan $c3Near -Id 'c3-independent-runtime-evidence-tests')) 'C3 near-name does not select exact contract'
$c3Legacy = Get-FlitzZipVerificationPlan -ChangedPath @('tools/test_native_build_receipt.py')
Assert-Selector ((Test-RequiredCommand -Plan $c3Legacy -Id 'native-build-receipt-tests') -and
    -not (Test-RequiredCommand -Plan $c3Legacy -Id 'c3-independent-runtime-evidence-tests')) 'Existing native receipt independent of C3 model'
$cliOutcomePaths = @('tools/cli_outcome_contract.py', 'tools/test_cli_outcome_contract.py')
foreach ($cliOutcomePath in $cliOutcomePaths) {
    $cliOutcomePlan = Get-FlitzZipVerificationPlan -ChangedPath @($cliOutcomePath)
    Assert-Selector ($cliOutcomePlan.scope.touchesVerification -and -not $cliOutcomePlan.scope.requiresClassificationReview -and
        -not $cliOutcomePlan.scope.touchesCpp -and -not $cliOutcomePlan.scope.touchesNativeBuildInputs -and
        -not $cliOutcomePlan.scope.touchesPackaging) "CLI outcome role is an exact offline verification input: $cliOutcomePath"
    Assert-Selector (Test-RequiredCommand -Plan $cliOutcomePlan -Id 'cli-original-outcome-contract-tests') "CLI outcome role requires direct model tests: $cliOutcomePath"
    $cliOutcomeCommand = @($cliOutcomePlan.requiredLocalCommands | Where-Object id -CEQ 'cli-original-outcome-contract-tests')
    Assert-Selector ($cliOutcomeCommand.Count -eq 1 -and $cliOutcomeCommand[0].stage -ceq 'local' -and
        $cliOutcomeCommand[0].requirement -ceq 'required' -and $cliOutcomeCommand[0].executable -ceq 'py' -and
        ($cliOutcomeCommand[0].arguments -join '|') -ceq '-3|-B|-m|unittest|discover|-s|tools|-p|test_cli_outcome_contract.py') "CLI outcome exact offline command: $cliOutcomePath"
    foreach ($workflow in @('component-contracts', 'lint', 'security')) {
        Assert-Selector (Test-Workflow -Plan $cliOutcomePlan -Name $workflow) "CLI outcome retains verification workflow: $cliOutcomePath/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $cliOutcomePath) "CLI outcome source triggers component contracts: $cliOutcomePath"
    foreach ($workflow in @('windows-ci', 'rocm-qualification', 'cpu-package-validation')) {
        Assert-Selector (-not (Test-Workflow -Plan $cliOutcomePlan -Name $workflow)) "CLI outcome source must not trigger native product workflow: $cliOutcomePath/$workflow"
    }
    foreach ($contractId in @('release-build', 'unit-tests', 'package-smoke', 'msi-identity-smoke', 'gui-smoke', 'native-build-receipt-tests', 'c3-independent-runtime-evidence-tests')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $cliOutcomePlan -Id $contractId)) "CLI outcome model must not invoke unrelated product or legacy receipt: $cliOutcomePath/$contractId"
    }
}
$cliOutcomeCombined = Get-FlitzZipVerificationPlan -ChangedPath $cliOutcomePaths
Assert-Selector (@($cliOutcomeCombined.requiredLocalCommands | Where-Object id -CEQ 'cli-original-outcome-contract-tests').Count -eq 1) 'CLI outcome pair selects exactly one offline contract'
$cliOutcomeNear = Get-FlitzZipVerificationPlan -ChangedPath @('tools/cli_outcome_contract_fixture.py')
Assert-Selector (-not (Test-RequiredCommand -Plan $cliOutcomeNear -Id 'cli-original-outcome-contract-tests')) 'CLI outcome near-name does not select exact contract'
$cliOutcomeLegacy = Get-FlitzZipVerificationPlan -ChangedPath @('tools/test_memory_benchmark_plan.ps1')
Assert-Selector (-not (Test-RequiredCommand -Plan $cliOutcomeLegacy -Id 'cli-original-outcome-contract-tests')) 'Existing memory benchmark independent of CLI outcome model'
$cliOutcomeC3 = Get-FlitzZipVerificationPlan -ChangedPath @($cliOutcomePaths + $c3Paths)
foreach ($contractId in @('cli-original-outcome-contract-tests', 'c3-independent-runtime-evidence-tests')) {
    Assert-Selector (@($cliOutcomeC3.requiredLocalCommands | Where-Object id -CEQ $contractId).Count -eq 1) "CLI outcome and C3 each select exactly one independent contract: $contractId"
}
$lz4GitPaths = @('tools/lz4_git_source_receipt.py', 'tools/test_lz4_git_source_receipt.py')
foreach ($lz4GitPath in $lz4GitPaths) {
    $lz4GitPlan = Get-FlitzZipVerificationPlan -ChangedPath @($lz4GitPath)
    Assert-Selector ($lz4GitPlan.scope.touchesVerification -and -not $lz4GitPlan.scope.requiresClassificationReview -and
        -not $lz4GitPlan.scope.touchesCpp -and -not $lz4GitPlan.scope.touchesNativeBuildInputs -and
        -not $lz4GitPlan.scope.touchesPackaging) "LZ4 Git-source role is an exact offline verification input: $lz4GitPath"
    Assert-Selector (Test-RequiredCommand -Plan $lz4GitPlan -Id 'lz4-immutable-git-source-tests') "LZ4 Git-source role requires direct model tests: $lz4GitPath"
    $lz4GitCommand = @($lz4GitPlan.requiredLocalCommands | Where-Object id -CEQ 'lz4-immutable-git-source-tests')
    Assert-Selector ($lz4GitCommand.Count -eq 1 -and $lz4GitCommand[0].stage -ceq 'local' -and
        $lz4GitCommand[0].requirement -ceq 'required' -and $lz4GitCommand[0].executable -ceq 'py' -and
        ($lz4GitCommand[0].arguments -join '|') -ceq '-3|-B|-m|unittest|discover|-s|tools|-p|test_lz4_git_source_receipt.py') "LZ4 Git-source exact offline command: $lz4GitPath"
    foreach ($workflow in @('component-contracts', 'lint', 'security')) {
        Assert-Selector (Test-Workflow -Plan $lz4GitPlan -Name $workflow) "LZ4 Git-source retains verification workflow: $lz4GitPath/$workflow"
    }
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $lz4GitPath) "LZ4 Git-source triggers component contracts: $lz4GitPath"
    foreach ($workflow in @('windows-ci', 'rocm-qualification', 'cpu-package-validation')) {
        Assert-Selector (-not (Test-Workflow -Plan $lz4GitPlan -Name $workflow)) "LZ4 Git-source role must not trigger native product workflow: $lz4GitPath/$workflow"
    }
    foreach ($contractId in @('release-build', 'unit-tests', 'package-smoke', 'msi-identity-smoke', 'gui-smoke', 'native-build-receipt-tests', 'vendor-import-contracts', 'c3-independent-runtime-evidence-tests', 'cli-original-outcome-contract-tests')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $lz4GitPlan -Id $contractId)) "LZ4 Git-source role must not invoke unrelated product or legacy proof: $lz4GitPath/$contractId"
    }
}
$lz4GitCombined = Get-FlitzZipVerificationPlan -ChangedPath $lz4GitPaths
Assert-Selector (@($lz4GitCombined.requiredLocalCommands | Where-Object id -CEQ 'lz4-immutable-git-source-tests').Count -eq 1) 'LZ4 Git-source pair selects exactly one offline contract'
$lz4GitNear = Get-FlitzZipVerificationPlan -ChangedPath @('tools/lz4_git_source_receipt_fixture.py')
Assert-Selector (-not (Test-RequiredCommand -Plan $lz4GitNear -Id 'lz4-immutable-git-source-tests')) 'LZ4 Git-source near-name does not select exact contract'
$lz4GitLegacy = Get-FlitzZipVerificationPlan -ChangedPath @('tools/vendor_imports.py')
Assert-Selector ((Test-RequiredCommand -Plan $lz4GitLegacy -Id 'vendor-import-contracts') -and
    -not (Test-RequiredCommand -Plan $lz4GitLegacy -Id 'lz4-immutable-git-source-tests')) 'Existing archive import remains independent of the Git-source model'
$lz4GitUnion = Get-FlitzZipVerificationPlan -ChangedPath @($lz4GitPaths + 'tools/vendor_imports.py')
foreach ($contractId in @('vendor-import-contracts', 'lz4-immutable-git-source-tests')) {
    Assert-Selector (@($lz4GitUnion.requiredLocalCommands | Where-Object id -CEQ $contractId).Count -eq 1) "Existing archive and new Git-source models each select one contract: $contractId"
}
foreach ($releaseLicensePath in @('tools/flitzzip_msix_release_license.py', 'tools/test_flitzzip_msix_release_license.py',
        '.github/workflows/release.yml')) {
    $releaseLicensePlan = Get-FlitzZipVerificationPlan -ChangedPath @($releaseLicensePath)
    Assert-Selector (Test-RequiredCommand -Plan $releaseLicensePlan -Id 'store-stage-projection-contracts') "Release-only license relation requires offline byte controls: $releaseLicensePath"
}
$storeRoutePlan = Get-FlitzZipVerificationPlan -ChangedPath @('.github/workflows/cpu-package-validation.yml')
Assert-Selector (Test-RequiredCommand -Plan $storeRoutePlan -Id 'store-stage-projection-contracts') 'Store route source requires independent projection contracts'
Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path '.github/workflows/cpu-package-validation.yml') 'Store route source triggers offline contract verification'
$cpuWorkflowSource = Get-Content -LiteralPath (Join-Path (Split-Path -Parent $PSScriptRoot) '.github/workflows/cpu-package-validation.yml') -Raw
$portableJob = [regex]::Match($cpuWorkflowSource, '(?ms)^  restore:\r?\n.*?(?=^  store-development:)')
$storeJob = [regex]::Match($cpuWorkflowSource, '(?ms)^  store-development:\r?\n.*?(?=^  legacy-msi-rights:)')
$legacyJob = [regex]::Match($cpuWorkflowSource, '(?ms)^  legacy-msi-rights:\r?\n.*?(?=^  cpu-research:)')
Assert-Selector ($portableJob.Success -and $storeJob.Success -and $legacyJob.Success) 'CPU package selection preserves independent portable, Store and legacy lanes'
Assert-Selector ($portableJob.Value.Contains('FLITZ_CPU_PORTABLE_VALIDATION state=OBSERVED') -and
    $portableJob.Value.Contains('store=HOLD_UNASSESSED msi=HOLD_UNASSESSED') -and
    $portableJob.Value -notmatch '(?m)^\s+(?:run: )?tools/install_wix\.ps1\s*$' -and
    $portableJob.Value -notmatch '(?m)^\s+uses: actions/setup-dotnet@') 'Portable correctness does not acquire WiX or imply shipping'
Assert-Selector ($storeJob.Value.Contains('needs.restore.result == ''success''') -and
    $storeJob.Value.Contains('FLITZ_STORE_MSIX state=HOLD') -and
    $storeJob.Value.Contains('package=NO signing=NO submission=NO') -and
    $storeJob.Value -match '(?m)^\s+exit 78\s*$' -and $storeJob.Value -notmatch '(?m)^\s+uses:') 'Store eligibility is an explicit blocking observation with no tool acquisition'
Assert-Selector ($legacyJob.Value.Contains('inputs.legacy_msi_rights') -and
    $legacyJob.Value.Contains('GITHUB_TRIGGERING_ACTOR') -and
    $legacyJob.Value.Contains('FLITZ_LEGACY_MSI state=HOLD') -and
    $legacyJob.Value.Contains('license_acceptance=NO acquisition=NO') -and
    $legacyJob.Value -match '(?m)^\s+exit 78\s*$' -and $legacyJob.Value -notmatch '(?m)^\s+uses:') 'Legacy MSI quarantine requires exact owner and does not execute or acquire tools'
foreach ($releasePath in @('.github/workflows/release.yml', 'tools/release_workflow_policy.ps1',
        'tools/test_release_workflow_policy.ps1')) {
    $releasePlan = Get-FlitzZipVerificationPlan -ChangedPath @($releasePath)
    Assert-Selector (Test-RequiredCommand -Plan $releasePlan -Id 'release-workflow-contracts') "release policy must run its actual safeguards: $releasePath"
    Assert-Selector (Test-RequiredCommand -Plan $releasePlan -Id 'security-scan') "release policy must retain repository security checks: $releasePath"
    foreach ($id in @('release-build', 'unit-tests', 'msi-identity-smoke', 'package-smoke')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $releasePlan -Id $id)) "release orchestration alone must not execute unchanged product work: $releasePath/$id"
    }
    Assert-Selector (-not (Test-Workflow -Plan $releasePlan -Name 'windows-ci')) "release orchestration alone must not require a native CI run: $releasePath"
    Assert-Selector (Test-Workflow -Plan $releasePlan -Name 'security') "release policy retains hosted security audits: $releasePath"
    if ($releasePath -eq '.github/workflows/release.yml') {
        Assert-Selector (Test-Workflow -Plan $releasePlan -Name 'scorecard') 'release workflow changes retain hosted Scorecard'
    }
}
foreach ($producerPath in @('CMakeLists.txt', 'tools/package.ps1')) {
    $producerPlan = Get-FlitzZipVerificationPlan -ChangedPath @($producerPath)
    foreach ($id in @('release-build', 'msi-identity-smoke', 'package-smoke')) {
        Assert-Selector (Test-RequiredCommand -Plan $producerPlan -Id $id) "actual release producers retain artifact qualification: $producerPath/$id"
    }
}
foreach ($pchPath in @('cmake/FlitzZipPrecompiledHeaders.cmake', 'tests/cmake/precompiled_headers/contract.c',
        'tools/test_precompiled_headers.ps1')) {
    $pchPlan = Get-FlitzZipVerificationPlan -ChangedPath @($pchPath)
    Assert-Selector (Test-RequiredCommand -Plan $pchPlan -Id 'precompiled-header-tests') "PCH strategy changes must qualify actual mixed-language consumers: $pchPath"
    Assert-Selector (Test-Workflow -Plan $pchPlan -Name 'component-contracts') "PCH contracts must run in hosted CI: $pchPath"
}
foreach ($releasePath in @('.github/workflows/release.yml')) {
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $releasePath) "release policy inputs must trigger hosted component contracts: $releasePath"
}
foreach ($inputPath in @('LICENSE', 'LICENSES/AGPL-3.0-historical-root.txt', 'resources/licenses/license-notices.json')) {
    $inputPlan = Get-FlitzZipVerificationPlan -ChangedPath @($inputPath)
    Assert-Selector $inputPlan.scope.touchesNativeBuildInputs "compiled license inputs must retain build identity: $inputPath"
    Assert-Selector (Test-RequiredCommand -Plan $inputPlan -Id 'release-build') "compiled license inputs must rebuild their actual outputs: $inputPath"
    Assert-Selector (Test-Workflow -Plan $inputPlan -Name 'windows-ci') "compiled license inputs must retain hosted build coverage: $inputPath"
}


Assert-Selector (Test-RequiredCommand -Plan $packagingPlan -Id "msi-identity-smoke") "packaging changes must run MSI identity smoke"
Assert-Selector (Test-RequiredCommand -Plan $packagingPlan -Id "package-smoke") "packaging changes must run package smoke"
Assert-Selector (Test-Workflow -Plan $packagingPlan -Name "windows-ci") "packaging changes must wait for windows-ci"

$packageInputs = @('CMakeLists.txt', 'tools/test_cpu_distribution.ps1', 'tools/package_runtime.ps1', 'tools/process_environment.ps1',
        'tools/gui_smoke.ps1', 'tools/FlitzZip.GuiSmoke.Ui.psm1', 'src/app/restore_accessibility.cpp', 'src/app/restore_automation.cpp', 'src/app/extract_preview.hpp', 'src/app/extract_preflight.hpp',
        'src/app/keyboard_focus.hpp', 'src/app/navigation_rail.hpp', 'src/app/main_window_extract_jobs.cpp', 'src/app/main_window_focus.cpp', 'src/app/main_window_state.hpp',
        'src/app/dropdown_layout.hpp', 'src/app/local_time.hpp', 'src/app/queue_metadata.cpp', 'src/app/queue_metadata.hpp',
        'src/app/settings_file.cpp', 'src/app/settings_json.cpp', 'src/app/settings_json.hpp', 'src/app/settings_storage.hpp',
        'src/core/archive.cpp', 'src/core/archive.hpp', 'src/core/archive_file_reuse.hpp', 'src/core/archive_member_selection.hpp',
        'src/core/path_safety.cpp', 'src/core/path_safety.hpp', 'tests/cpp/test_archive_roundtrip.cpp', 'tests/cpp/test_path_safety.cpp',
        'src/core/archive_format.cpp', 'src/core/archive_format.hpp', 'tests/cpp/test_archive_format.cpp',
        'src/core/archive_operations.cpp', 'src/core/archive_operations.hpp', 'src/core/file_publish.cpp', 'src/core/file_publish.hpp',
        'src/core/file_manifest.cpp', 'src/core/file_manifest.hpp', 'tests/cpp/test_file_manifest.cpp',
        'src/core/integrity.cpp', 'src/core/integrity.hpp', 'tests/cpp/test_integrity.cpp',
        'src/cli/main.cpp', 'src/cli/format_output.hpp', 'src/cli/inspection_output.hpp', 'src/cli/json_output.hpp',
        'src/cli/statistics_output.hpp', 'src/cli/usage_output.hpp', 'src/cli/verification_output.hpp',
        'src/cab/cab_adapter.cpp', 'src/cab/cab_format.cpp', 'src/cab/cab_file_descriptor.hpp', 'tests/cpp/test_cab_compat.cpp',
        'src/sevenzip/sevenzip_adapter.cpp', 'src/sevenzip/sevenzip_adapter.hpp', 'third_party/lzma_sdk/C/7zDec.c',
        'src/wim/wim_adapter.cpp', 'src/wim/wim_adapter.hpp', 'tests/cpp/test_wim_compat.cpp',
        'src/zip/zip_adapter.cpp', 'src/zip/zip_adapter.hpp', 'tests/cpp/test_zip_compat.cpp',
        'third_party/miniz/miniz_tinfl.c', 'third_party/miniz/miniz_tinfl.h', 'tests/cpp/test_sevenzip_compat.cpp',
        'tests/cpp/test_main_window_extraction.cpp', 'tests/cpp/test_main_window_automation.cpp', 'tests/cpp/native_accessibility_apartment.hpp',
        'tests/cpp/test_queue_metadata.cpp', 'tests/cpp/test_log_retention.cpp', 'tests/cpp/test_settings_migration.cpp',
        'tools/native_wire_interop.py', 'tools/format_matrix_smoke.ps1',
        'tools/research/numeric_probe.cpp', 'src/core/structured/numeric_decimal.hpp', 'tests/cpp/test_structured_codec.cpp', 'tests/cpp/test_lag16.cpp', 'tests/cpp/test_packed_archive.cpp', 'tests/cpp/test_compact_index.cpp', 'tests/cpp/test_zstd_prefix.cpp', 'tests/cpp/test_history_archive.cpp', 'src/core/archive_history_index.cpp', 'src/core/archive_history_decode.cpp', 'src/core/archive_history_encode.cpp', 'src/zstd/zstd_prefix_codec.cpp', 'src/core/archive_index_codec.cpp', 'src/core/archive_index_lanes.cpp', 'src/core/archive_encode_batch.cpp', 'src/core/archive_inspection.hpp',
        'tests/cpp/test_archive_block_version.cpp', 'tests/cpp/test_archive_metadata_failures.cpp',
        'src/core/archive_block_version.hpp', 'src/zstd/zstd_runtime.cpp', 'docs/native-structured-block.md',
        'src/core/lzma2_codec.cpp', 'tests/cpp/test_lzma2_codec.cpp', 'cmake/NativeSdkEncoders.cmake', 'docs/native-lzma2-block.md',
        'src/core/ppmd_codec.cpp', 'tests/cpp/test_ppmd_codec.cpp', 'docs/native-ppmd-block.md',
        'tools/build.ps1', 'tools/test.ps1', 'tools/install_wix.ps1', 'tools/version.ps1', 'cmake/flitzzip_wix_patch.xml',
        '.github/workflows/cpu-package-validation.yml', 'docs/cli.md',
        'docs/development/release-implementation-plan.md', 'docs/development-context.md',
        'src/cli/memory_benchmark.cpp', 'tools/agent_context.py')
# Every tracked input admitted by the hosted CPU package filter must also route through the local planner.
$trackedPackagePaths = @(git -C (Split-Path -Parent $PSScriptRoot) -c core.quotepath=false ls-files)
if ($LASTEXITCODE -ne 0) { throw 'Cannot inventory tracked CPU package inputs.' }
$packageInputs += @($trackedPackagePaths | Where-Object { Test-OwnedWorkflowPathFilter -Workflow 'cpu-package-validation' -Path $_ })
foreach ($path in ($packageInputs | Sort-Object -Unique)) {
    $packagePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    $expected = $path -notin @('docs/development-context.md', 'src/cli/memory_benchmark.cpp', 'tools/agent_context.py')
    Assert-Selector ((Test-Workflow -Plan $packagePlan -Name 'cpu-package-validation') -eq $expected) "route actual CPU package inputs: $path"
    Assert-Selector ((Test-OwnedWorkflowPathFilter -Workflow 'cpu-package-validation' -Path $path) -eq $expected) "CPU package event range: $path"
}

$mcpPlan = Get-FlitzZipVerificationPlan -ChangedPath @("mcp/flitzzip_mcp.py")
foreach ($agentToolPath in @("tools/agent_context.py", "tools/test_agent_context.py", "tools/atomic_file.py", "tools/test_atomic_file.py", "tools/cocoindex_agent_search.py", "tools/test_cocoindex_agent_search.py", "tools/requirements/cocoindex-code.in", "tools/requirements/cocoindex-code.txt", "tools/requirements/requirements-cocoindex-code.in", "tools/requirements/requirements-cocoindex-code.txt")) {
    $agentToolPlan = Get-FlitzZipVerificationPlan -ChangedPath @($agentToolPath)
    Assert-Selector (-not $agentToolPlan.scope.fullEscalationRequired) "agent context and routing changes require their own contracts"
    Assert-Selector (Test-RequiredCommand -Plan $agentToolPlan -Id "agent-context-contracts") "agent tool changes must exercise real context and search receipt contracts"
    Assert-Selector (-not (Test-RequiredCommand -Plan $agentToolPlan -Id "verification-selector-self-test")) "unchanged planner must not be retested for an agent tool implementation change"
}
Assert-Selector (-not $mcpPlan.scope.fullEscalationRequired) "MCP changes must target bounded child contracts"
Assert-Selector (Test-RequiredCommand -Plan $mcpPlan -Id "mcp-python-compile") "MCP changes must compile Python"
Assert-Selector (Test-RequiredCommand -Plan $mcpPlan -Id "mcp-bounded-child-tests") "MCP changes must test bounded child execution"
Assert-Selector (-not (Test-RequiredCommand -Plan $mcpPlan -Id "verification-selector-self-test")) "MCP implementation changes must not retest an unchanged planner"
Assert-Selector (Test-RequiredCommand -Plan $mcpPlan -Id 'crawl4ai-contracts') 'process ownership changes must verify the crawler consumer'
Assert-Selector (Test-RequiredCommand -Plan $mcpPlan -Id 'neutron-public-corpus-test') 'process ownership changes must verify the Neutron controller consumer'
foreach ($corpusPath in @('tools/neutron_corpus_benchmark.py', 'tools/neutron_corpus_ipc.py', 'tools/test_neutron_corpus_benchmark.py')) {
    $corpusPlan = Get-FlitzZipVerificationPlan -ChangedPath @($corpusPath)
    Assert-Selector (Test-RequiredCommand -Plan $corpusPlan -Id 'neutron-public-corpus-test') 'RAM corpus exchange changes require their actual offline consumer'
    Assert-Selector (-not (Test-RequiredCommand -Plan $corpusPlan -Id 'release-build')) 'offline corpus contracts must not launch a native build'
}
foreach ($crawlerPath in @('tools/crawl4ai_tool.py', 'tools/crawl4ai_research.py', 'tools/test_crawl4ai_tool.py', 'tools/json_input.py',
        'tools/crawl4ai_source_build.py', 'tools/test_crawl4ai_source_build.py',
        'tools/crawl4ai_download_opener.py', 'tools/test_crawl4ai_downloads.py', 'third_party/upstream/crawl4ai/0.9.5/build.json',
        'tools/nltk_distribution.py', 'tools/python_wheel.py', 'tools/test_nltk_distribution.py', 'tools/test_nltk_model_security.py',
        'third_party/upstream/nltk/README.md', 'tools/requirements/python-build.txt',
        'tools/crawl4ai_sites.json', 'tools/requirements/crawl4ai.in', 'tools/requirements/crawl4ai.txt', 'docs/crawl4ai.md')) {
    $crawlerPlan = Get-FlitzZipVerificationPlan -ChangedPath @($crawlerPath)
    Assert-Selector (Test-RequiredCommand -Plan $crawlerPlan -Id 'crawl4ai-contracts') "crawler inputs require offline contracts: $crawlerPath"
    Assert-Selector (-not $crawlerPlan.scope.fullEscalationRequired) "crawler integration does not imply native product changes: $crawlerPath"
    foreach ($id in @('release-build', 'native-tests', 'gui-smoke', 'verification-selector-self-test')) {
        $expected = $id -eq 'release-build' -and $crawlerPath -eq 'tools/json_input.py'
        Assert-Selector ((Test-RequiredCommand -Plan $crawlerPlan -Id $id) -eq $expected) "crawler inputs must retain only their actual native dependency coverage: $crawlerPath / $id"
    }
}
$crawlerRuntimePlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/crawl4ai_tool.py')
$crawlerContract = @($crawlerRuntimePlan.requiredLocalCommands | Where-Object { $_.id -eq 'crawl4ai-contracts' })[0]
Assert-Selector ($crawlerContract.executable -eq 'powershell' -and
    @($crawlerContract.arguments) -contains 'tools/run_locked_python_tests.ps1') 'crawler contract must select a qualified Python runtime'
foreach ($crawlerSourcePath in @('tools/crawl4ai_source_build.py', 'tools/test_crawl4ai_source_build.py',
        'tools/crawl4ai_download_opener.py', 'tools/test_crawl4ai_downloads.py', 'third_party/upstream/crawl4ai/0.9.5/build.json')) {
    $sourcePlan = Get-FlitzZipVerificationPlan -ChangedPath @($crawlerSourcePath)
    Assert-Selector (Test-RequiredCommand -Plan $sourcePlan -Id 'crawl4ai-source-contracts') 'crawler source changes require the actual source/platform contract'
    Assert-Selector (-not (Test-Workflow -Plan $sourcePlan -Name 'crawl4ai-security')) 'qualified research setup must not select a retired continuous workflow'
    Assert-Selector (-not (Test-RequiredCommand -Plan $sourcePlan -Id 'release-build')) 'crawler source changes do not build the archive application'
}
$sourceContract = @($sourcePlan.requiredLocalCommands | Where-Object { $_.id -eq 'crawl4ai-source-contracts' })[0]
Assert-Selector ($sourceContract.executable -eq 'powershell' -and
    @($sourceContract.arguments) -contains 'tools/run_locked_python_tests.ps1') 'crawler source contract must select a qualified Python runtime'
foreach ($nltkPath in @('tools/nltk_distribution.py', 'tools/python_wheel.py', 'tools/test_nltk_distribution.py', 'tools/test_nltk_model_security.py',
        'tools/requirements/python-build.txt', 'tools/requirements/crawl4ai.txt', 'third_party/upstream/nltk/README.md')) {
    $nltkPlan = Get-FlitzZipVerificationPlan -ChangedPath @($nltkPath)
    Assert-Selector (Test-RequiredCommand -Plan $nltkPlan -Id 'nltk-distribution-contracts') "NLTK source admission requires offline contracts: $nltkPath"
    Assert-Selector (-not (Test-Workflow -Plan $nltkPlan -Name 'crawl4ai-security')) "NLTK installation admission must not select a retired continuous workflow: $nltkPath"
    foreach ($productId in @('release-build', 'unit-tests', 'gui-smoke', 'package-smoke')) {
        Assert-Selector (-not (Test-RequiredCommand -Plan $nltkPlan -Id $productId)) "NLTK tooling changes must not invoke unrelated product work: $productId"
    }
}
foreach ($licensePath in @('tools/license_inventory.py', 'tools/test_license_inventory.py', 'docs/licenses/development-notices.json')) {
    $licensePlan = Get-FlitzZipVerificationPlan -ChangedPath @($licensePath)
    Assert-Selector (Test-RequiredCommand -Plan $licensePlan -Id 'license-inventory-contracts') "license inventory inputs require their contracts: $licensePath"
    Assert-Selector (-not (Test-RequiredCommand -Plan $licensePlan -Id 'release-build')) 'development notice checks must not build the product'
}

# Close the exact tracked legal-policy namespace without admitting unknown future files.
# Preserve the existing root build boundary and bind the archived application
# notice; the other exact policy/terms files require inventory and security checks.
foreach ($legalPath in @('LICENSE', 'LICENSING.md', 'LICENSES/Flitz-Noncommercial-1.0.txt',
        'LICENSES/AGPL-3.0.txt', 'LICENSES/AGPL-3.0-historical-root.txt')) {
    $legalPlan = Get-FlitzZipVerificationPlan -ChangedPath @($legalPath) -Checkpoint intermediate
    Assert-Selector (-not $legalPlan.scope.requiresClassificationReview) "known legal path requires classification: $legalPath"
    Assert-Selector ($legalPlan.scope.touchesSecurityBoundary -and -not $legalPlan.scope.docsOnly) "legal path cannot be treated as ordinary documentation: $legalPath"
    Assert-Selector (Test-RequiredCommand -Plan $legalPlan -Id 'license-inventory-contracts') "legal path requires license inventory: $legalPath"
    Assert-Selector (Test-Workflow -Plan $legalPlan -Name 'component-contracts') "legal path requires its hosted contract: $legalPath"
    Assert-Selector (Test-Workflow -Plan $legalPlan -Name 'security') "legal path retains security policy review: $legalPath"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $legalPath) "legal path must trigger actual hosted contract: $legalPath"
    $compiled = $legalPath -cin @('LICENSE', 'LICENSES/AGPL-3.0-historical-root.txt')
    Assert-Selector ($legalPlan.scope.touchesNativeBuildInputs -eq $compiled) "legal versus compiled scope differs: $legalPath"
    Assert-Selector ((Test-RequiredCommand -Plan $legalPlan -Id 'release-build') -eq $compiled) "compiled legal build boundary differs: $legalPath"
    Assert-Selector ((Test-Workflow -Plan $legalPlan -Name 'windows-ci') -eq $compiled) "compiled legal hosted boundary differs: $legalPath"
}
foreach ($unknownLegalPath in @('LICENSES/Unreviewed.txt', 'LICENSING.md.bak', 'LICENSES/Flitz-Noncommercial-1.0.txt.extra')) {
    $unknownLegal = Get-FlitzZipVerificationScope -ChangedPath @($unknownLegalPath)
    Assert-Selector ($unknownLegal.requiresClassificationReview -and $unknownLegal.unknownPaths.Count -eq 1 -and $unknownLegal.unknownPaths[0] -ceq $unknownLegalPath) "unknown legal path must remain fail-closed: $unknownLegalPath"
}

$focusedVerifierPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/flitzzip_verification.psm1')
Assert-Selector (-not $focusedVerifierPlan.scope.fullEscalationRequired) 'planner changes must execute routing contracts without global escalation'
foreach ($id in @('release-build', 'unit-tests', 'gui-smoke', 'package-smoke', 'short-fuzz-smoke')) {
    Assert-Selector (-not (Test-RequiredCommand -Plan $focusedVerifierPlan -Id $id)) "planner-only changes must not select unrelated product command: $id"
}
# Explicit broad coverage remains available; this fixture is not the default tooling plan.
$verifierPlan = Get-FlitzZipVerificationPlan -ChangedPath @("tools/flitzzip_verification.psm1") -SuspectGlobalBug
foreach ($runnerPath in @('tools/verify_changes.ps1', 'tools/test_verification_runner.ps1')) {
    $runnerPlan = Get-FlitzZipVerificationPlan -ChangedPath @($runnerPath) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $runnerPlan -Id 'verification-runner-tests') "runner changes must execute actual failure-propagation contracts: $runnerPath"
}
Assert-Selector $verifierPlan.scope.fullEscalationRequired "verification tool changes must escalate"
Assert-Selector (Test-RequiredCommand -Plan $verifierPlan -Id "verification-selector-self-test") "verification tool changes must self-test selector"
Assert-Selector (Test-RequiredCommand -Plan $verifierPlan -Id "msi-identity-smoke") "full escalation must include MSI identity smoke"
Assert-Selector (Test-RequiredCommand -Plan $verifierPlan -Id "package-smoke") "full escalation must include package smoke"
Assert-Selector (Test-RequiredCommand -Plan $verifierPlan -Id "compatibility-interop-smoke") "full escalation must include external compatibility interop smoke"
Assert-Selector (Test-RequiredCommand -Plan $verifierPlan -Id "format-matrix-smoke") "full escalation must include the registry-wide format matrix smoke"
Assert-Selector (Test-Workflow -Plan $verifierPlan -Name "greenbone-openvas-vulnetix") "full escalation must include Greenbone/Vulnetix workflow"
Assert-Selector (Test-LongRunningWorkflow -Plan $verifierPlan -Name "fuzzing") "full escalation must observe fuzzing without making it a normal blocking wait"
Assert-Selector $verifierPlan.workflowWaitPolicy.immediateRequired "verification changes must require immediate final workflow waiting"
Assert-Selector (-not $verifierPlan.workflowWaitPolicy.deferAllowed) "verification changes must not allow deferred workflow waiting by default"

foreach ($path in @('docs/targeted-verification.md', 'src/core/checksum.cpp', '.github/workflows/security-code-scanning.yml',
        'mcp/flitzzip_mcp.py', '.agents/skills/flitzzip-build-test/SKILL.md', 'tools/flitzzip_verification.psm1')) {
    $finalPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint final
    $intermediatePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector $intermediatePlan.workflowWaitPolicy.deferAllowed "intermediate checkpoints must permit nonblocking observation: $path"
    Assert-Selector (-not $intermediatePlan.workflowWaitPolicy.immediateRequired) "intermediate checkpoints must not force final waiting: $path"
    Assert-Selector $intermediatePlan.workflowWaitPolicy.finalRequired "intermediate checkpoints must retain final acceptance: $path"
    Assert-Selector ($intermediatePlan.workflowWaitPolicy.recommendedMode -eq 'opportunistic') "intermediate checkpoints must sample once: $path"
    foreach ($field in @('scope', 'requiredLocalCommands', 'manualLocalCommands', 'allPostPushWorkflows', 'postPushAuditRequired')) {
        $finalValue = ConvertTo-Json -InputObject $finalPlan.$field -Depth 8 -Compress
        $intermediateValue = ConvertTo-Json -InputObject $intermediatePlan.$field -Depth 8 -Compress
        Assert-Selector ($finalValue -eq $intermediateValue) "checkpoint timing must not change $field coverage: $path"
    }
}
$fullIntermediate = Get-FlitzZipVerificationPlan -ChangedPath @('README.md') -SuspectGlobalBug -Checkpoint intermediate
Assert-Selector ($fullIntermediate.scope.fullEscalationRequired -and $fullIntermediate.workflowWaitPolicy.deferAllowed) `
    'full local escalation must not imply blocking intermediate remote waiting'

foreach ($path in @('tools/github_post_push_audit.ps1', 'tools/test_github_post_push_audit.ps1',
        'tools/scanner_metadata_review.py', 'tools/test_scanner_metadata_review.py', '.github/scanner-source-reviews.csv',
        'tools/scanner_hosted_review.py', 'tools/test_scanner_hosted_review.py', '.github/scanner-hosted-reviews.csv', '.github/scanner-hosted-approval.csv', '.github/scanner-false-positive-reviews.csv')) {
    $auditPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    if ($path.StartsWith('tools/')) {
        Assert-Selector $auditPlan.scope.touchesVerification "post-push audit changes are verification tooling: $path"
    }
    Assert-Selector (-not $auditPlan.scope.fullEscalationRequired) "post-push audit changes must target API failure contracts: $path"
    Assert-Selector (Test-RequiredCommand -Plan $auditPlan -Id "github-post-push-audit-tests") "post-push audit changes must run their offline regressions: $path"
}

foreach ($path in @('tools/scanner_hosted_review.py', 'tools/test_scanner_hosted_review.py',
        '.github/scanner-hosted-reviews.csv', '.github/scanner-hosted-approval.csv', '.github/scanner-false-positive-reviews.csv', 'tools/scanner_metadata_review.py', 'tools/github_post_push_audit.ps1')) {
    $hostedReviewPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    Assert-Selector (Test-RequiredCommand -Plan $hostedReviewPlan -Id 'scanner-hosted-review-tests') "hosted review producers and consumers must run expiry contracts: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $hostedReviewPlan -Id 'release-build')) "hosted admission tooling must not repeat an unchanged native build: $path"
}

$unknownScope = Get-FlitzZipVerificationScope -ChangedPath @('unexpected/new-area.file')
Assert-Selector $unknownScope.requiresClassificationReview 'unknown paths require classification before execution'
Assert-Selector (-not $unknownScope.fullEscalationRequired) 'unknown paths are not evidence that unrelated checks are relevant'
$unknownRejected = $false
try { Get-FlitzZipVerificationPlan -ChangedPath @('unexpected/new-area.file') | Out-Null }
catch { $unknownRejected = $_.Exception.Message -match 'Classify these changed paths' }
Assert-Selector $unknownRejected 'unknown paths must fail planning rather than silently omit checks'
$manyDocs = @(1..30 | ForEach-Object { "docs/fixture-$_.md" })
$manyDocsPlan = Get-FlitzZipVerificationPlan -ChangedPath $manyDocs
Assert-Selector (-not $manyDocsPlan.scope.fullEscalationRequired) 'path count alone must not turn a documentation batch into product testing'
Assert-Selector ($manyDocsPlan.requiredLocalCommands.Count -eq 3) 'documentation batches retain hygiene, actual scanner admission and language lint'

$forcedPlan = Get-FlitzZipVerificationPlan -ChangedPath @("docs/targeted-verification.md") -SuspectGlobalBug
Assert-Selector $forcedPlan.scope.fullEscalationRequired "SuspectGlobalBug must escalate even for docs"
Assert-Selector (Test-RequiredCommand -Plan $forcedPlan -Id "security-scan") "forced full profile must include security scan"
Assert-Selector (Test-RequiredCommand -Plan $forcedPlan -Id "benchmark-reporting-test") "full verification must cover typed benchmark reporting"
$benchmarkPlan = Get-FlitzZipVerificationPlan -ChangedPath @("tools/bench.ps1")
Assert-Selector (Test-RequiredCommand -Plan $benchmarkPlan -Id "benchmark-reporting-test") "benchmark changes must test reporting without running timing workloads"
$sizeComparisonPlan = Get-FlitzZipVerificationPlan -ChangedPath @("tools/compare_format_sizes.ps1")
Assert-Selector ((Test-RequiredCommand -Plan $sizeComparisonPlan -Id "benchmark-reporting-test") -and
    (Test-Workflow -Plan $sizeComparisonPlan -Name "component-contracts")) "size-comparison profile changes must run local and hosted reporting contracts"
$benchmarkCommand = @($benchmarkPlan.manualLocalCommands | Where-Object { $_.id -eq 'ram-benchmark-sweep' })
Assert-Selector ($benchmarkCommand.Count -eq 1 -and $benchmarkCommand[0].arguments[3] -eq '-Command' -and
    $benchmarkCommand[0].arguments[4] -match '-BlockSizeKiB 256,512,1024,2048,4096,8192,16384$') `
    'benchmark sweep must use PowerShell expression binding for its integer array'
$arrayProbe = '& { param([int[]]$BlockSizeKiB) $expected = @(256,512,1024,2048,4096,8192,16384); if ($BlockSizeKiB.Count -ne $expected.Count) { exit 7 }; for ($i = 0; $i -lt $expected.Count; $i++) { if ($BlockSizeKiB[$i] -ne $expected[$i]) { exit 7 } } } -BlockSizeKiB 256,512,1024,2048,4096,8192,16384'
& powershell -NoProfile -Command $arrayProbe | Out-Null
Assert-Selector ($LASTEXITCODE -eq 0) 'benchmark sweep integer array must bind as seven values under powershell -Command'

foreach ($mode in @('defer', 'opportunistic')) {
    Assert-Selector ((Invoke-WaiterSmoke -Arguments @('-ChangedPath', 'README.md', '-Mode', $mode, '-FinalCommit')) -ne 0) `
        'final commit must reject every nonblocking mode before accessing GitHub'
}
Assert-Selector ((Invoke-WaiterSmoke -Arguments @('-ChangedPath', 'README.md', '-FinalCommit', '-SkipPostPushAudit')) -ne 0) `
    'final commit must reject the legacy audit-skip switch'
$parseErrors = $null
$waiterAst = [Management.Automation.Language.Parser]::ParseFile((Join-Path $PSScriptRoot 'wait_relevant_workflows.ps1'), [ref]$null, [ref]$parseErrors)
Assert-Selector ($parseErrors.Count -eq 0) 'waiter functions must parse before isolated tests'
foreach ($definition in $waiterAst.FindAll({ param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] }, $false)) {
    . ([scriptblock]::Create($definition.Extent.Text))
}
$olderCancelled = [pscustomobject]@{
    databaseId = 100; workflowName = "lint"; status = "completed"; conclusion = "cancelled"; url = "https://example.test/100"
}
$newerRunning = [pscustomobject]@{
    databaseId = 101; workflowName = "lint"; status = "in_progress"; conclusion = ""; url = "https://example.test/101"
}
$duplicateStatus = Test-SelectedWorkflowCompletion -Runs @($olderCancelled, $newerRunning) -WorkflowName @("lint")
Assert-Selector ($duplicateStatus.failed.Count -eq 0 -and $duplicateStatus.running.Count -eq 1) "newer active run must supersede older cancelled run"
$newerRunning.status = "completed"
$newerRunning.conclusion = "success"
$duplicateStatus = Test-SelectedWorkflowCompletion -Runs @($olderCancelled, $newerRunning) -WorkflowName @("lint")
Assert-Selector $duplicateStatus.complete "newer successful run must supersede older cancelled run"
$newerRunning.conclusion = "failure"
$duplicateStatus = Test-SelectedWorkflowCompletion -Runs @($newerRunning, $olderCancelled) -WorkflowName @("lint")
Assert-Selector ($duplicateStatus.failed.Count -eq 1) "newer failed run must not be hidden by response ordering"
$newerCancelled = [pscustomobject]@{
    databaseId = 102; workflowName = "lint"; status = "completed"; conclusion = "cancelled"; url = "https://example.test/102"
}
$newerRunning.status = "in_progress"
$newerRunning.conclusion = ""
$duplicateStatus = Test-SelectedWorkflowCompletion -Runs @($newerCancelled, $newerRunning) -WorkflowName @("lint")
Assert-Selector ($duplicateStatus.failed.Count -eq 0 -and $duplicateStatus.running.Count -eq 1) "newer cancelled duplicate must not hide an active same-commit run"
$newerRunning.status = "completed"
$newerRunning.conclusion = "success"
$duplicateStatus = Test-SelectedWorkflowCompletion -Runs @($newerCancelled, $newerRunning) -WorkflowName @("lint")
Assert-Selector $duplicateStatus.complete "newer cancelled duplicate must not hide a successful same-commit run"
$duplicateStatus = Test-SelectedWorkflowCompletion -Runs @($newerCancelled, $olderCancelled) -WorkflowName @("lint")
Assert-Selector ($duplicateStatus.failed.Count -eq 1) "all-cancelled workflow runs must still fail closed"

$corpusPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/benchmark_corpus.py', 'tools/benchmark_corpus.ps1', 'tools/test_benchmark_corpus.py')
Assert-Selector (($corpusPlan.requiredLocalCommands.id -contains 'benchmark-corpus-admission-test') -and
    ($corpusPlan.requiredLocalCommands.id -contains 'benchmark-reporting-test') -and
    ($corpusPlan.requiredLocalCommands.id -notcontains 'unit-tests') -and
    ($corpusPlan.requiredLocalCommands.id -notcontains 'benchmark-tooling-tests')) 'corpus admission changes must select their own contracts and controller, without unrelated native or graph suites'

$acquisitionPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/acquire_benchmark_corpus.py', 'tools/test_acquire_benchmark_corpus.py')
Assert-Selector (($acquisitionPlan.requiredLocalCommands.id -contains 'benchmark-corpus-acquisition-test') -and
    ($acquisitionPlan.requiredLocalCommands.id -notcontains 'unit-tests') -and
    ($acquisitionPlan.requiredLocalCommands.id -notcontains 'release-build')) 'corpus acquisition must select its admission and publication contracts without unrelated product builds or native tests'

$binaryPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/test_memory_benchmark_corpus.ps1')
Assert-Selector (($binaryPlan.requiredLocalCommands.id -contains 'binary-corpus-transport-tests') -and
    ($binaryPlan.requiredLocalCommands.id -notcontains 'release-build') -and
    ($binaryPlan.requiredLocalCommands.id -notcontains 'unit-tests')) 'binary adapter changes must invoke their actual offline consumer without unrelated native work'

$runtimePlan = Get-FlitzZipVerificationPlan -ChangedPath @('tools/package_runtime.ps1', 'tools/test_package_runtime.ps1')
Assert-Selector (($runtimePlan.requiredLocalCommands.id -contains 'package-runtime-contracts') -and
    ($runtimePlan.requiredLocalCommands.id -notcontains 'unit-tests') -and
    ($runtimePlan.requiredLocalCommands.id -notcontains 'release-build')) 'isolated package runtime policy changes require their own actual contracts without rebuilding the product'

foreach ($auditedPath in @('tools/package.ps1', 'tools/package_runtime.ps1', 'tools/test_package_runtime.ps1', 'tools/test_msi_identity.ps1')) {
    $auditedPlan = Get-FlitzZipVerificationPlan -ChangedPath @($auditedPath)
    Assert-Selector (Test-RequiredCommand -Plan $auditedPlan -Id 'changed-refactor-audit') `
        "Changed PowerShell functions must retain their size/complexity gate: $auditedPath"
}

foreach ($inputPath in @('tools/FlitzZip.GuiSmoke.Ui.psm1', 'tools/FlitzZip.GuiSmoke.Pickers.psm1', 'tools/FlitzZip.GuiSmoke.Hover.psm1', 'tools/FlitzZip.GuiSmoke.Restore.psm1', 'tools/fixtures/gui_mouse_delivery_contract.ps1', 'tools/fixtures/gui_hover_observation_contract.ps1')) {
    $deliveryPlan = Get-FlitzZipVerificationPlan -ChangedPath @($inputPath) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $deliveryPlan -Id 'native-coverage-contracts') 'GUI mouse delivery inputs must select their actual acknowledgement and cleanup regression'
    Assert-Selector (-not (Test-RequiredCommand -Plan $deliveryPlan -Id 'release-build')) 'GUI delivery contracts must not silently compile the product'
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $inputPath) 'hosted tool contracts must admit both the actual GUI helper and its transport fixture'
}

foreach ($path in @('resources/settings/settings-v4.schema.json', 'tests/fixtures/settings/current-v4.json',
        'tools/settings_contract.py')) {
    $profilePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $profilePlan -Id 'settings-evolution-contracts') 'profile contract inputs must execute compatibility tests'
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path) 'hosted compatibility contracts must include schema and history fixtures'
}
foreach ($path in @('cmake/FlitzZipMsiVersion.cmake', 'cmake/FlitzZipPackageVersion.cmake',
        'tools/fixtures/package_version.cmake', 'tools/fixtures/package_version_identity.ps1')) {
    $versionPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $versionPlan -Id 'msi-version-contracts') "package version parsing and MSI ordering require their boundary controls: $path"
}
$installerPlan = Get-FlitzZipVerificationPlan -ChangedPath @('tests/installer/lifecycle/fail_upgrade.c') -Checkpoint intermediate
Assert-Selector (Test-RequiredCommand -Plan $installerPlan -Id 'installer-authoring-contracts') 'installer fixture code requires actual compiled protocol controls'
Assert-Selector (-not (Test-RequiredCommand -Plan $installerPlan -Id 'unit-tests')) 'separate installer fixture code must not select unrelated product tests'
Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path 'tests/installer/lifecycle/fail_upgrade.c') 'hosted contracts must admit installer fixture changes'

foreach ($path in @('tools/deepsource_inventory.py', 'tools/test_deepsource_inventory.py', 'tools/json_input.py')) {
    $inventoryPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $inventoryPlan -Id 'deepsource-inventory-contracts') 'DeepSource inventory inputs must execute pagination and evidence contracts'
    Assert-Selector ((Test-RequiredCommand -Plan $inventoryPlan -Id 'release-build') -eq ($path -eq 'tools/json_input.py')) 'only the shared native import decoder also requires a product rebuild'
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path) 'hosted contracts must admit inventory inputs'
}

foreach ($path in @('tools/vendor_imports.py', 'tools/json_input.py', 'tools/test_vendor_imports.py')) {
    $importPlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $importPlan -Id 'vendor-import-contracts') "import proof dependencies require their rejection contracts: $path"
    $production = $path -ne 'tools/test_vendor_imports.py'
    Assert-Selector ((Test-RequiredCommand -Plan $importPlan -Id 'release-build') -eq $production) "only production import proof changes invalidate native builds: $path"
    Assert-Selector (-not (Test-RequiredCommand -Plan $importPlan -Id 'unit-tests')) "import proof tooling must not select unrelated codec tests: $path"
    foreach ($workflow in @('windows-ci', 'rocm-qualification')) {
        Assert-Selector ((Test-Workflow -Plan $importPlan -Name $workflow) -eq $production) "import proof admission must agree locally and remotely: $path / $workflow"
        if ($production) {
            Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow $workflow -Path $path) "native workflow filters must admit the import proof dependency: $path / $workflow"
        }
    }
}

foreach ($path in @('tools/verify_license_notices.ps1', 'tools/generate_license_notices_header.ps1')) {
    $noticePlan = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-Selector (Test-RequiredCommand -Plan $noticePlan -Id 'license-inventory-contracts') "notice consumers require their actual version/source regression contracts: $path"
    Assert-Selector (Test-OwnedWorkflowPathFilter -Workflow 'component-contracts' -Path $path) "hosted filters must admit notice consumer contracts: $path"
}

Write-Output "Verification selector self-test passed."
