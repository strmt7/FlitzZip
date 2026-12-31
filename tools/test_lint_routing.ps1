$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path -LiteralPath (Join-Path $repo 'CMakeLists.txt') -PathType Leaf)) {
    throw 'Lint routing requires the repository root.'
}
$tokens = $null
$parseErrors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile(
    (Join-Path $PSScriptRoot 'lint.ps1'), [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -ne 0) { throw 'Lint script did not parse.' }

# Exercise trusted production helpers without executing the linter entry point.
foreach ($definition in $ast.FindAll({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst]
}, $false)) {
    . ([scriptblock]::Create($definition.Extent.Text))
}
$assignment = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.AssignmentStatementAst] -and
    $node.Left -is [Management.Automation.Language.VariableExpressionAst] -and
    $node.Left.VariablePath.UserPath -eq 'cmakeFiles'
}, $true)
if ($null -eq $assignment) { throw 'CMake lint routing was not found.' }
$call = $assignment.Right.Find({ param($node)
    $node -is [Management.Automation.Language.CommandAst] -and
    $node.GetCommandName() -eq 'Get-LintTargetFile'
}, $true)

# Purpose: Read one literal routing argument from the actual production call.
# Inputs: Name identifies an existing parameter; call is the trusted parsed CMake selector.
# Outputs: Returns its literal value, or fails instead of inventing a duplicate routing policy.
function Get-LintRoutingLiteral {
    param([Parameter(Mandatory = $true)][string]$Name)
    $elements = $call.CommandElements
    for ($index = 0; $index -lt $elements.Count - 1; ++$index) {
        if ($elements[$index] -is [Management.Automation.Language.CommandParameterAst] -and
            $elements[$index].ParameterName -eq $Name) {
            return $elements[$index + 1].SafeGetValue()
        }
    }
    throw "Missing literal lint-routing argument: $Name"
}

$filePattern = @(Get-LintRoutingLiteral -Name 'FilePattern')
$allPathspec = @(Get-LintRoutingLiteral -Name 'AllPathspec')
$expected = @('CMakeLists.txt', 'cmake/WriteRuntimeIdentity.cmake',
    'tests/cmake/test_zstd_legacy_patch.cmake', 'tools/fixture.cmake',
    'tests/fixture/CMakeLists.txt', 'clean_product/CMakeLists.txt', 'clean_product_create/CMakeLists.txt',
    'research/clean_archive_compression/CMakeLists.txt',
    'research/clean_raw_fill/CMakeLists.txt', 'research/clean_archive_transactions/CMakeLists.txt',
    'clean_product_user_root/CMakeLists.txt', 'clean_product_user_root_win32/CMakeLists.txt',
    'clean_product_user_root_win32_gui/CMakeLists.txt')
$excluded = @('third_party/vendor/CMakeLists.txt', 'third_party/vendor/file.cmake', 'docs/guide.md')
$selected = @(Get-LintTargetFile -ChangedPath ($expected + $excluded) `
    -AllPathspec $allPathspec -FilePattern $filePattern)
if (($selected -join '|') -ne (($expected | Sort-Object -Unique) -join '|')) {
    throw 'Changed CMake routing omitted owned files or included upstream/other files.'
}

$newPath = 'tests/cmake/not-yet-tracked.cmake'
$all = @(Get-LintTargetFile -ChangedPath @($newPath, $excluded[1]) `
    -AllPathspec $allPathspec -FilePattern $filePattern -ForceAll)
if ($all -notcontains $newPath -or $all -notcontains 'CMakeLists.txt' -or
    $all -notcontains 'clean_product_user_root/CMakeLists.txt' -or
    $all -notcontains 'clean_product_user_root_win32/CMakeLists.txt' -or
    $all -notcontains 'clean_product_user_root_win32_gui/CMakeLists.txt' -or
    $all -contains $excluded[1] -or $all.Count -ne @($all | Sort-Object -Unique).Count) {
    throw 'Expanded CMake routing lost a new file, included upstream code or duplicated targets.'
}
$configuration = @(Get-LintTargetFile -ChangedPath @('.ruff.toml', 'tools/new_fixture.py') `
    -AllPathspec @('tools/*.py') -FilePattern @('^tools/.*\.py$') `
    -ConfigPattern @('^\.ruff\.toml$'))
if ($configuration -notcontains 'tools/new_fixture.py' -or
    $configuration -notcontains 'tools/test_benchmark_graph.py') {
    throw 'A configuration-triggered whole-language pass lost a new source file.'
}
Write-Output 'Lint routing changed/all/configuration/new-file checks passed.'

foreach ($path in @('.github/requirements/requirements-lint-windows.in',
        '.github/requirements/requirements-lint-windows.txt',
        '.github/workflows/lint.yml', 'tools/bootstrap_lint_env.ps1', 'tools/lint.ps1')) {
    if (-not (Test-LintToolchainChange -Path @($path))) {
        throw "Changed linter inputs must qualify existing language consumers: $path"
    }
    $targets = @(Get-LintTargetFile -ChangedPath @($path, 'tools/new_fixture.py') `
        -AllPathspec @('tools/*.py') -FilePattern @('^tools/.*\.py$') `
        -ForceAll:(Test-LintToolchainChange -Path @($path)))
    if ($targets -notcontains 'tools/test_benchmark_graph.py' -or $targets -notcontains 'tools/new_fixture.py') {
        throw 'Toolchain qualification lost an existing or newly changed consumer.'
    }
}
if (Test-LintToolchainChange -Path @('docs/release.md', 'tools/crawl4ai_tool.py')) {
    throw 'Unrelated documentation or component changes must retain targeted lint.'
}

$sharedCpp = @(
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
$cppExpected = @('src/core/example.cpp', 'tests/cpp/example.cpp', 'fuzz/example.cpp',
    'tools/fixtures/hip_coverage_probe.hip.cpp', 'tools/new_native_tool.hpp',
    'include/flitz/commerce/store_entitlement_gate.hpp', 'include/flitz/commerce/store_feature_policy.hpp',
    'include/flitz/commerce/store_provider_owner_model.hpp',
    'include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
    'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp',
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
    'clean_product_create/flzip_raw_create_contract.cpp', 'clean_product_create/flzip_raw_create_native_shape.hpp',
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
    'research/clean_archive_transactions/flzip_fill_transactions_contract.cpp') + $sharedCpp
$userRootCpp = @(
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
)
$cppExpected += $userRootCpp
$ignoredLintChar = [string][char]0x00ad
$adapterLintAliases = @(
    'include/flitz/commerce/store_entitlement_adapter_r0.hpp'.Replace('entitlement_', ('entitlement_' + $ignoredLintChar)),
    'tests/store_entitlement_adapter_r0_tests.cpp'.Replace('entitlement_', ('entitlement_' + $ignoredLintChar)),
    'include/flitz/commerce/store_product_operation_policy_r0.hpp'.Replace('product_', ('product_' + $ignoredLintChar)),
    'tests/store_product_operation_policy_r0_tests.cpp'.Replace('product_', ('product_' + $ignoredLintChar)))
$graphLintForeign = @('clean_product_user_root/foreign.hpp', 'Clean_Product_User_Root/flzip_clean_cli.cpp',
    'clean_product_user_root/Flzip_clean_cli.cpp', 'clean_product_user_root/flzip_clean_cli.cpp.bak',
    'clean_product_user_root/Flzip_user_root_join_records.hpp',
    'clean_product_user_root/flzip_user_root_create_handoff_native.cpp',
    ('clean_product_user_root/flzip_clean_cli.cpp'.Replace('clean_', ('clean_' + $ignoredLintChar))),
    ('clean_product_user_root/flzip_user_root_join_records.hpp'.Replace('join_', ('join_' + $ignoredLintChar))),
    'clean_product_user_root_win32/foreign.hpp', 'Clean_Product_User_Root_Win32/flzip_clean_windows_readonly_main.cpp',
    'clean_product_user_root_win32/Flzip_user_root_win32_archive_calls.hpp',
    'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp.bak',
    'clean_product_user_root_win32/flzip_user_root_archive_output.cpp',
    ('clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp'.Replace('clean_', ('clean_' + $ignoredLintChar))),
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
    'include/flitz/ui/foreign.hpp',
    'clean_product_user_root_win32_gui',
    'include/flitz/ui',
    'clean_product_user_root_win32_gui/CMakeLists.txt',
    'clean_product_user_root_win32_gui/README.md',
    'clean_product_user_root_win32_gui0/foreign.hpp',
    'clean_product_user_root_win32_guides/foreign.hpp',
    'include/flitz/ui0/foreign.hpp',
    'include/flitz/uid/standard_win32_shell_r0.hpp',
    ('clean_product_user_root_win32_gui/flzip_clean_readonly_gui_main.cpp'.Replace('clean_', ('clean_' + $ignoredLintChar))),
    ('include/flitz/ui/standard_win32_shell_r0.hpp'.Replace('standard_', ('standard_' + $ignoredLintChar))))
$cppSelected = @(Select-FlitzZipCppLintFile -Path ($cppExpected + @('third_party/vendor/example.cpp',
    'docs/example.md', 'include/foreign.hpp', 'clean_product/foreign.hpp',
    'Include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/Store_entitlement_adapter_r0_tests.cpp',
    'include/flitz/commerce/store_entitlement_adapter_r0_extra.hpp',
    'Include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/Store_product_operation_policy_r0_tests.cpp',
    'include/flitz/commerce/store_product_operation_policy_r0_extra.hpp',
    'Clean_Product/flzip_raw_core.cpp', 'Clean_Product/flzip_raw_cross_contract.cpp',
    'clean_product/Flzip_raw_v3_fixture_restore.hpp', 'clean_product/Flzip_raw_multi.hpp',
    'Clean_Product/flzip_raw_multi_contract.cpp', 'clean_product/Flzip_raw_extract.hpp',
    'Clean_Product/flzip_raw_extract_contract.cpp',
    'Clean_Product/flzip_raw_extract_native_tree.hpp',
    'clean_product/Flzip_raw_extract_native_tree_contract.cpp',
    'clean_product/flzip_raw_extract_native_tree.cpp',
    'Clean_Product/flzip_raw_extract_win32_directory_records.hpp',
    'clean_product/Flzip_raw_extract_win32_directory_records_contract.cpp',
    'Clean_Product/flzip_raw_extract_win32_transport.hpp',
    'clean_product/Flzip_raw_extract_win32_hosted_parent.hpp',
    'Clean_Product/flzip_raw_extract_win32_hosted_fixture.cpp', 'clean_product/README.md',
    'clean_product_create/foreign.hpp', 'Clean_Product_Create/flzip_raw_create.cpp',
    'clean_product_create/Flzip_raw_create_contract.cpp', 'clean_product_create/Flzip_raw_create_native_shape.hpp',
    'clean_product_create/flzip_raw_create_native_shape_contract.Cpp',
    'Clean_Product_Create/flzip_raw_create_win32_records.hpp',
    'clean_product_create/Flzip_raw_create_win32_records_contract.cpp',
    'Clean_Product_Create/flzip_raw_create_win32_owner_policy.hpp',
    'clean_product_create/Flzip_raw_create_win32_owner_policy_contract.cpp',
    'Clean_Product_Create/flzip_raw_create_win32_transport.hpp',
    'clean_product_create/Flzip_raw_create_win32_transport_compile_contract.cpp',
    'clean_product_create/flzip_raw_create_win32_transport_contract.cpp',
    'clean_product_create/flzip_raw_create_win32_records.cpp', 'clean_product_create/README.md',
    'clean_product/Flzip_raw_extract_controller.hpp', 'clean_product_create/Flzip_raw_create_controller.hpp',
    'research/clean_archive_transactions/foreign.hpp', 'Research/clean_archive_transactions/flzip_fill_transactions.cpp',
    'research/clean_archive_transactions/Flzip_decoded_roster.hpp', 'research/clean_archive_transactions/README.md',
    'research/common_cpu_block/foreign.hpp', 'Research/common_cpu_block/block_codec_v1.hpp',
    'research/common_cpu_block/Block_codec_v1.cpp', 'research/common_cpu_block/README.md',
    'research/common_cpu_block/Owned_paid_record_lane_v1.cpp',
    'research/common_cpu_block/owned_paid_record_lane_v1.HPP',
    'research/common_cpu_block/owned_paid_record_lane_v1.cpp.bak',
    'research/common_cpu_block/owned_paid_record_lane_v1_backup.cpp',
    'research/common_cpu_block/Test_owned_paid_record_lane_v1.cpp',
    'research/common_cpu_block/test_owned_paid_record_lane_v1.cpp.bak') + $adapterLintAliases + $graphLintForeign))
if (($cppSelected -join '|') -ne (($cppExpected | Sort-Object -Unique) -join '|')) {
    throw 'Owned development C++ fixtures must receive the same format checks as native sources.'
}
foreach ($adapterLintRole in @('include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
        'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')) {
    if (@($cppSelected | Where-Object { [StringComparer]::Ordinal.Equals($_, $adapterLintRole) }).Count -ne 1) {
        throw 'The new adapter lint roles require exact Git path spelling.'
    }
}
foreach ($foreignAdapterLint in (@('Include/flitz/commerce/store_entitlement_adapter_r0.hpp',
        'tests/Store_entitlement_adapter_r0_tests.cpp',
        'Include/flitz/commerce/store_product_operation_policy_r0.hpp',
        'tests/Store_product_operation_policy_r0_tests.cpp') + $adapterLintAliases)) {
    if (@($cppSelected | Where-Object { [StringComparer]::Ordinal.Equals($_, $foreignAdapterLint) }).Count) {
        throw 'The new adapter lint roles may not include a foreign alias.'
    }
}

foreach ($graphRole in $userRootCpp) {
    if (@($cppSelected | Where-Object { [StringComparer]::Ordinal.Equals($_, $graphRole) }).Count -ne 1) {
        throw "Graph lint role lost exact spelling: $graphRole"
    }
}
foreach ($foreignRole in $graphLintForeign) {
    if (@(Select-FlitzZipCppLintFile -Path @($foreignRole)).Count -ne 0 -or
        @($cppSelected | Where-Object { [StringComparer]::Ordinal.Equals($_, $foreignRole) }).Count -ne 0) {
        throw "Graph lint admitted foreign role: $foreignRole"
    }
}

# Zero, one and several pipeline results must retain an exact Boolean under strict callers.
& {
    Set-StrictMode -Version 3
    $patterns = @('^\.ruff\.toml$', '^\.clang-format$')
    if ((Test-LintConfigChange -Path @('README.md') -Pattern $patterns) -or
        -not (Test-LintConfigChange -Path @('.ruff.toml') -Pattern $patterns) -or
        -not (Test-LintConfigChange -Path @('.ruff.toml', '.clang-format') -Pattern $patterns)) {
        throw 'Strict lint configuration routing lost its zero/one/multiple result boundary.'
    }
}

# Inspect the actual All-mode tracked roster; not a duplicate selector policy.
$cppAssignment = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.AssignmentStatementAst] -and
    $node.Left -is [Management.Automation.Language.VariableExpressionAst] -and
    $node.Left.VariablePath.UserPath -eq 'allCppFiles'
}, $true)
if ($null -eq $cppAssignment) { throw 'All C++ lint routing was not found.' }
$cppCall = $cppAssignment.Right.Find({ param($node)
    $node -is [Management.Automation.Language.CommandAst] -and
    $node.GetCommandName() -eq 'Get-TrackedLintFile'
}, $true)
if ($null -eq $cppCall) { throw 'All C++ tracked source routing was not found.' }
$cppSpecs = @()
$cppElements = $cppCall.CommandElements
for ($index = 0; $index -lt $cppElements.Count - 1; ++$index) {
    if ($cppElements[$index] -is [Management.Automation.Language.CommandParameterAst] -and
        $cppElements[$index].ParameterName -eq 'Pathspec') {
        $cppSpecs = @($cppElements[$index + 1].SafeGetValue())
        break
    }
}
$cleanCpp = @('clean_product/flzip_raw_core.hpp', 'clean_product/flzip_raw_core.cpp',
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
    'clean_product_create/flzip_raw_create_contract.cpp', 'clean_product_create/flzip_raw_create_native_shape.hpp',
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
    'research/clean_archive_transactions/flzip_fill_transactions_contract.cpp')
$allOwnedCpp = @(Select-FlitzZipCppLintFile -Path @(Get-TrackedLintFile -Pathspec $cppSpecs))
foreach ($graphRole in $userRootCpp) {
    if (@($cppSpecs | Where-Object { [StringComparer]::Ordinal.Equals($_, $graphRole) }).Count -ne 1 -or
        @($allOwnedCpp | Where-Object { [StringComparer]::Ordinal.Equals($_, $graphRole) }).Count -ne 1) {
        throw "All-mode graph role missing: $graphRole"
    }
}
foreach ($cleanPath in ($cleanCpp + $sharedCpp + @('include/flitz/commerce/store_entitlement_adapter_r0.hpp',
        'include/flitz/commerce/store_product_operation_policy_r0.hpp'))) {
    if ($cleanPath -cnotin $cppSpecs -or $cleanPath -cnotin $allOwnedCpp) {
        throw "All-mode C++ lint omitted qualified clean source: $cleanPath"
    }
}

# Exact neutral resolution controls; no command or formatter is invoked here.
$resolverRows = @(
    @{ Id = 'HOSTED_DEFAULT'; Expected = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Refused = $false; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOSTED_EXPLICIT'; Expected = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Refused = $false; Arguments = @{
        RequestedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $true; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOSTED_WINDOWS_CASE'; Expected = 'c:\hostedtoolcache\windows\python\3.14.8\x64\scripts\clang-format.exe'; Refused = $false; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'c:\hostedtoolcache\windows\python\3.14.8\x64\scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'c:\hostedtoolcache\windows\python\3.14.8\x64'
    } },
    @{ Id = 'LOCAL_CONFIGURED'; Expected = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; Refused = $false; Arguments = @{
        RequestedPath = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; ResolvedPath = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $true; Hosted = $false; Actions = '';
        RunnerEnvironment = ''; RunnerOS = '';
        RunnerArch = ''; PythonLocation = ''
    } },
    @{ Id = 'LOCAL_DEFAULT'; Expected = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; Refused = $false; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $false; Actions = '';
        RunnerEnvironment = ''; RunnerOS = '';
        RunnerArch = ''; PythonLocation = ''
    } },
    @{ Id = 'LOCAL_POSIX'; Expected = '/usr/bin/clang-format'; Refused = $false; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = '/usr/bin/clang-format'; Application = $true;
        Windows = $false; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $false; Actions = '';
        RunnerEnvironment = ''; RunnerOS = '';
        RunnerArch = ''; PythonLocation = ''
    } },
    @{ Id = 'NOT_APPLICATION'; Expected = 'COMMAND_TYPE'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $false;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'EMPTY_PATH'; Expected = 'PATH_IDENTITY'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = ''; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'NONCANONICAL'; Expected = 'PATH_IDENTITY'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $false;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'CMD_INTERPRETER'; Expected = 'PATH_IDENTITY'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.cmd'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'LOCAL_ROOTED_MISMATCH'; Expected = 'REQUESTED_PATH'; Refused = $true; Arguments = @{
        RequestedPath = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $true; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_PLATFORM'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $false; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_ACTIONS'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'false';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_RUNNER'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'self-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_OS'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Linux';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_ARCH'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'ARM64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_WRONG_ROOT'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\other\Python\3.14.8\x64'
    } },
    @{ Id = 'HOST_ROOT_TRAILING'; Expected = 'HOSTED_CONTEXT'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64\'
    } },
    @{ Id = 'HOST_WRONG_WINNER'; Expected = 'HOSTED_PATH'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = 'D:\Flitz\.venv-lint\Scripts\clang-format.exe'; Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } },
    @{ Id = 'CONTROL_IN_PATH'; Expected = 'PATH_IDENTITY'; Refused = $true; Arguments = @{
        RequestedPath = 'clang-format'; ResolvedPath = ('C:\hostedtoolcache\windows\Python\3.14.8\x64\Scripts\clang-format.exe' + [char]10); Application = $true;
        Windows = $true; CanonicalAbsolute = $true;
        RequestedRooted = $false; Hosted = $true; Actions = 'true';
        RunnerEnvironment = 'github-hosted'; RunnerOS = 'Windows';
        RunnerArch = 'X64'; PythonLocation = 'C:\hostedtoolcache\windows\Python\3.14.8\x64'
    } }
)
foreach ($resolverRow in $resolverRows) {
    $resolverArguments = $resolverRow.Arguments
    $resolverResult = ''
    $resolverError = ''
    try { $resolverResult = Confirm-FlitzZipCppFormatIdentity @resolverArguments }
    catch { $resolverError = $_.Exception.Message }
    if ($resolverRow.Refused) {
        if ($resolverError -cne $resolverRow.Expected -or $resolverResult -ne '') {
            throw "Formatter identity refusal changed: $($resolverRow.Id)"
        }
    } elseif ($resolverError -ne '' -or $resolverResult -cne $resolverRow.Expected) {
        throw "Formatter identity admission changed: $($resolverRow.Id)"
    }
}

# Exercise the exact production argv planner, without launching a formatter.
function Assert-FlitzZipCppBatchProjection {
    param([string]$ExecutablePath, [string[]]$ExpectedFiles, [object[]]$Batches)
    $projected = [System.Collections.Generic.List[string]]::new()
    foreach ($batch in @($Batches)) {
        $argv = @($batch.Arguments)
        if ($argv.Count -lt 3 -or $argv.Count -gt 130 -or
            $argv[0] -cne '--dry-run' -or $argv[1] -cne '--Werror') {
            throw 'Clang-format batch flags or file-count bounds changed.'
        }
        [long]$independentUnits = 1 + (2 * [long]$ExecutablePath.Length + 3)
        foreach ($arg in $argv) { $independentUnits += 2 * [long]$arg.Length + 3 }
        if ($batch.Units -ne $independentUnits -or $independentUnits -gt 24000) {
            throw 'Clang-format UTF-16 command-line budget changed.'
        }
        for ($argIndex = 2; $argIndex -lt $argv.Count; ++$argIndex) {
            $projected.Add($argv[$argIndex])
        }
    }
    if ($projected.Count -ne $ExpectedFiles.Count) { throw 'Clang-format batch projection lost or duplicated files.' }
    for ($fileIndex = 0; $fileIndex -lt $ExpectedFiles.Count; ++$fileIndex) {
        if (-not [StringComparer]::Ordinal.Equals($projected[$fileIndex], $ExpectedFiles[$fileIndex])) {
            throw 'Clang-format batch projection changed exact file order or spelling.'
        }
    }
}
$batchExecutable = 'C:\Program Files\LLVM\bin\clang-format.exe'
$shortBatchFiles = @(0..256 | ForEach-Object { "src/lint batch/fixture-$_.cpp" })
$shortBatches = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files $shortBatchFiles)
Assert-FlitzZipCppBatchProjection -ExecutablePath $batchExecutable -ExpectedFiles $shortBatchFiles -Batches $shortBatches
if ($shortBatches.Count -ne 3 -or $shortBatches[0].Arguments.Count -ne 130 -or
    $shortBatches[1].Arguments.Count -ne 130 -or $shortBatches[2].Arguments.Count -ne 3) {
    throw 'Clang-format 128-file boundary changed.'
}
# Independent exact arithmetic: executable 42 code units, base128; two
# file lengths 5966 and 5967 produce 24000 including NUL and all flags.
$boundaryFirst = 'src/' + ('a' * 5958) + '.cpp'
$boundarySecond = 'src/' + ('b' * 5959) + '.cpp'
$atBudgetFiles = @($boundaryFirst, $boundarySecond)
$atBudget = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files $atBudgetFiles)
Assert-FlitzZipCppBatchProjection -ExecutablePath $batchExecutable -ExpectedFiles $atBudgetFiles -Batches $atBudget
if ($atBudget.Count -ne 1 -or $atBudget[0].Units -ne 24000) { throw 'Clang-format exact budget edge changed.' }
$overBudgetFiles = @($boundaryFirst, ('src/' + ('b' * 5960) + '.cpp'))
$overBudget = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files $overBudgetFiles)
Assert-FlitzZipCppBatchProjection -ExecutablePath $batchExecutable -ExpectedFiles $overBudgetFiles -Batches $overBudget
if ($overBudget.Count -ne 2) { throw 'Clang-format budget-plus-one argument did not start a new batch.' }
$maxSingle = 'src/' + ('x' * 11926) + '.cpp'
$one = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files @($maxSingle))
Assert-FlitzZipCppBatchProjection -ExecutablePath $batchExecutable -ExpectedFiles @($maxSingle) -Batches $one
if ($one.Count -ne 1 -or $one[0].Units -ne 23999) { throw 'Clang-format single-argument boundary changed.' }
$unicodeFile = 'src/' + [char]0xd83d + [char]0xde00 + '.cpp'
$unicode = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files @($unicodeFile))
Assert-FlitzZipCppBatchProjection -ExecutablePath $batchExecutable -ExpectedFiles @($unicodeFile) -Batches $unicode
if ($unicode[0].Units -ne 151) { throw 'Clang-format UTF-16 surrogate accounting changed.' }
if (@(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files @()).Count -ne 0) {
    throw 'An empty clang-format plan must not launch stdin.'
}
$invalidBatchCases = @(
    [pscustomobject]@{ files = @('src/a.cpp', 'src/a.cpp') },
    [pscustomobject]@{ files = @('src/a.cpp', '') },
    [pscustomobject]@{ files = @('src/a.cpp', '-option') },
    [pscustomobject]@{ files = @('src/a.cpp', '@response') },
    [pscustomobject]@{ files = @('src/a.cpp', 'src/b"ad.cpp') },
    [pscustomobject]@{ files = @('src/a.cpp', ("src/b" + [char]10 + "ad.cpp")) },
    [pscustomobject]@{ files = @('src/a.cpp', ('src/' + ('x' * 11927) + '.cpp')) }
)
foreach ($invalid in $invalidBatchCases) {
    $rejected = $false
    try { Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files $invalid.files | Out-Null }
    catch { $rejected = $true }
    if (-not $rejected) { throw 'Clang-format admitted an invalid complete argument plan.' }
}
$realBatches = @(Get-FlitzZipCppFormatBatchPlan -ExecutablePath $batchExecutable -Files $allOwnedCpp)
Assert-FlitzZipCppBatchProjection -ExecutablePath $batchExecutable -ExpectedFiles $allOwnedCpp -Batches $realBatches
Write-Output 'Clang-format bounded argv projection retained every owned path and check flag.'

# Exercise the production grammar gate with the parser error that analyzer lint
# failed to report, without executing either fixture.
$fixture = Join-Path ([IO.Path]::GetTempPath()) ('flitzzip-lint-' + [guid]::NewGuid().ToString('N') + '.ps1')
try {
    [IO.File]::WriteAllText($fixture, 'Write-Output "${case}: valid"')
    Assert-PowerShellSyntax -Path $fixture
    [IO.File]::WriteAllText($fixture, 'Write-Output "$case: invalid"')
    $rejected = $false
    try { Assert-PowerShellSyntax -Path $fixture | Out-Null } catch { $rejected = $true }
    if (-not $rejected) { throw 'PowerShell lint admitted an invalid interpolation grammar.' }
    Write-Output 'PowerShell grammar checks admitted valid source and rejected invalid interpolation.'
} finally {
    if (Test-Path -LiteralPath $fixture) { Remove-Item -LiteralPath $fixture }
}
