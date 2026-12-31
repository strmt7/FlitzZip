$ErrorActionPreference = 'Stop'
$runner = Join-Path $PSScriptRoot 'ci_tool_contracts.ps1'

# Purpose: Check the actual CI projection using representative classified paths without executing its commands.
# Inputs: Changed path and the required offline mechanism ids. Outputs: Fails on omissions or product admission.
function Assert-CiContractPlan {
    param([string]$Path, [string[]]$Required)
    $json = @(& $runner -ChangedPath $Path -PlanOnly) -join [Environment]::NewLine
    $parsed = ConvertFrom-Json -InputObject $json
    $commands = @($parsed)
    $ids = @($commands | ForEach-Object { $_.id })
    foreach ($id in $Required) {
        if ($id -notin $ids) { throw "CI projection lost $id for $Path" }
    }
    foreach ($id in @('release-build', 'unit-tests', 'gui-smoke', 'package-smoke',
            'short-fuzz-smoke', 'ram-benchmark-sweep', 'security-scan', 'language-lint', 'zstd-sanitizer-tests')) {
        if ($id -in $ids) { throw "CI tool lane admitted unrelated product command $id for $Path" }
    }
    if (@($ids | Sort-Object -Unique).Count -ne $ids.Count) {
        throw "CI projection repeats a contract for $Path"
    }
}

Assert-CiContractPlan -Path 'tools/cocoindex_agent_search.py' -Required @('agent-context-contracts')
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
        'research/clean_archive_transactions/flzip_fill_transactions_contract.cpp',
        'tools/test_clean_raw_seed_contract.py',
        'tools/test_clean_raw_create_contract.py')) {
    Assert-CiContractPlan -Path $cleanPath -Required @('clean-raw-seed-contracts')
    $cleanJson = @(& $runner -ChangedPath $cleanPath -PlanOnly) -join [Environment]::NewLine
    $cleanCommands = @(ConvertFrom-Json -InputObject $cleanJson)
    if ('installer-authoring-contracts' -cin @($cleanCommands.id) -or
        'msi-version-contracts' -cin @($cleanCommands.id)) {
        throw "Clean source admitted legacy installer work: $cleanPath"
    }
}
# Windows PowerShell may emit a parsed JSON array as one pipeline object.
# Assign first, then enumerate the value exactly as Assert-CiContractPlan does.
# These two fixed data-only controls exercise the exact ordinal descriptor
# predicate on both one-element and two-element arrays in the actual runtime.
foreach ($jsonShape in @(
        @{ Json = '[{"id":"clean-user-root-graph-source-contracts"}]'; Count = 1 },
        @{ Json = '[{"id":"unrelated"},{"id":"clean-user-root-graph-source-contracts"}]'; Count = 2 })) {
    $shapeParsed = ConvertFrom-Json -InputObject $jsonShape.Json
    $shapeCommands = @($shapeParsed)
    $shapeExact = @($shapeCommands | Where-Object {
        [StringComparer]::Ordinal.Equals($_.id, 'clean-user-root-graph-source-contracts')
    })
    if ($shapeCommands.Count -ne $jsonShape.Count -or $shapeExact.Count -ne 1 -or
        @($shapeCommands | Where-Object { $_ -is [array] -or $_.id -isnot [string] }).Count -ne 0) {
        throw 'Fixed graph JSON descriptor array shape changed.'
    }
}
# User-root graph requires the exact source contract, never a product command.
foreach ($graphPath in @(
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
    )) {
    Assert-CiContractPlan -Path $graphPath -Required @('clean-user-root-graph-source-contracts')
    $graphJson = @(& $runner -ChangedPath $graphPath -PlanOnly) -join [Environment]::NewLine
    $graphParsed = ConvertFrom-Json -InputObject $graphJson
    $graphCommands = @($graphParsed)
    $exactGraph = @($graphCommands | Where-Object {
        [StringComparer]::Ordinal.Equals($_.id, 'clean-user-root-graph-source-contracts')
    })
    if ($exactGraph.Count -ne 1 -or $exactGraph[0].executable -cne 'py' -or
        ($exactGraph[0].arguments -join '|') -cne '-3|-B|-m|unittest|tools.test_clean_user_root_graph_contract' -or
        'installer-authoring-contracts' -cin @($graphCommands.id) -or
        'msi-version-contracts' -cin @($graphCommands.id)) {
        $graphExactExecutable = $exactGraph.Count -eq 1 -and $exactGraph[0].executable -ceq 'py'
        $graphExactArguments = $exactGraph.Count -eq 1 -and
            ($exactGraph[0].arguments -join '|') -ceq '-3|-B|-m|unittest|tools.test_clean_user_root_graph_contract'
        $graphInstallerAuthoring = 'installer-authoring-contracts' -cin @($graphCommands.id)
        $graphMsiVersion = 'msi-version-contracts' -cin @($graphCommands.id)
        Write-Output ("GRAPH_ROUTE_TYPED_REFUSAL commands=$($graphCommands.Count) exact=$($exactGraph.Count) " +
            "executable=$graphExactExecutable arguments=$graphExactArguments " +
            "authoring=$graphInstallerAuthoring msiVersion=$graphMsiVersion")
        throw "Graph source contract or independent installer boundary changed: $graphPath"
    }
}
foreach ($rawRole in @('clean_product/flzip_raw_multi.cpp', 'clean_product/flzip_raw_multi.hpp',
        'clean_product_create/flzip_raw_create.cpp', 'clean_product_create/flzip_raw_create.hpp',
        'clean_product_create/flzip_raw_create_controller.hpp')) {
    Assert-CiContractPlan -Path $rawRole -Required @('clean-user-root-graph-source-contracts')
}
# Independent Win32 source-only route with exact Windows PowerShell array handling.
foreach ($nativeArray in @(
        @{ Json = '[{"id":"clean-win32-readonly-graph-source-contracts"}]'; Count = 1 },
        @{ Json = '[{"id":"unrelated"},{"id":"clean-win32-readonly-graph-source-contracts"}]'; Count = 2 })) {
    $nativeParsed = ConvertFrom-Json -InputObject $nativeArray.Json
    $nativeCommands = @($nativeParsed)
    if ($nativeCommands.Count -ne $nativeArray.Count -or @($nativeCommands | Where-Object {
        [StringComparer]::Ordinal.Equals($_.id, 'clean-win32-readonly-graph-source-contracts')
    }).Count -ne 1) { throw 'Win32 source route fixed array shape changed.' }
}
foreach ($nativePath in @(
        'clean_product_user_root_win32/CMakeLists.txt',
        'clean_product_user_root_win32/README.md',
        'clean_product_user_root_win32/flzip_clean_windows_readonly_main.cpp',
        'clean_product_user_root_win32/flzip_user_root_win32_archive_calls.cpp',
        'clean_product_user_root_win32/flzip_user_root_win32_archive_calls.hpp',
        'tools/test_clean_win32_readonly_graph_contract.py'
    )) {
    Assert-CiContractPlan -Path $nativePath -Required @('clean-win32-readonly-graph-source-contracts')
    $nativeJson = @(& $runner -ChangedPath $nativePath -PlanOnly) -join [Environment]::NewLine
    $nativeParsed = ConvertFrom-Json -InputObject $nativeJson
    $nativeCommands = @($nativeParsed)
    $exactNative = @($nativeCommands | Where-Object {
        [StringComparer]::Ordinal.Equals($_.id, 'clean-win32-readonly-graph-source-contracts')
    })
    if ($exactNative.Count -ne 1 -or $exactNative[0].executable -cne 'py' -or
        ($exactNative[0].arguments -join '|') -cne '-3|-B|-m|unittest|tools.test_clean_win32_readonly_graph_contract' -or
        'clean-user-root-graph-source-contracts' -cin @($nativeCommands.id) -or
        'installer-authoring-contracts' -cin @($nativeCommands.id) -or
        'msi-version-contracts' -cin @($nativeCommands.id)) {
        throw "Win32 source contract or independent installer boundary changed: $nativePath"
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
    Assert-CiContractPlan -Path $sharedWin32Role -Required @(
        'clean-user-root-graph-source-contracts', 'clean-win32-readonly-graph-source-contracts')
}
foreach ($sharedPath in @('research/common_cpu_block/block_codec_v1.cpp',
        'research/common_cpu_block/CMakeLists.txt', 'research/common_cpu_block/README.md',
        'research/common_cpu_block/owned_paid_record_lane_v1.cpp',
        'research/common_cpu_block/owned_paid_record_lane_v1.hpp',
        'research/common_cpu_block/test_owned_paid_record_lane_v1.cpp',
        'research/decimal_lane/context_rank/cr_jl_types.hpp',
        'research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp',
        'tools/test_shared_common_cpu_block_contract.py')) {
    Assert-CiContractPlan -Path $sharedPath -Required @('shared-common-cpu-block-source-contracts')
}
Assert-CiContractPlan -Path 'tools/package.ps1' -Required @('package-runtime-contracts', 'native-ci-contracts')
Assert-CiContractPlan -Path 'tools/future_native_input.ps1' -Required @('native-ci-contracts')
Assert-CiContractPlan -Path 'resources/settings/settings-v4.schema.json' -Required @('settings-evolution-contracts')
Assert-CiContractPlan -Path 'tests/fixtures/settings/current-v4.json' -Required @('settings-evolution-contracts')
Assert-CiContractPlan -Path 'tools/gui_settings_choices.ps1' -Required @('gui-settings-choice-contracts')
Assert-CiContractPlan -Path 'tools/msi_process.psm1' -Required @('release-workflow-contracts')
Assert-CiContractPlan -Path 'tools/msi_database.psm1' -Required @('installer-authoring-contracts')
Assert-CiContractPlan -Path 'tests/installer/lifecycle/CMakeLists.txt' -Required @('installer-authoring-contracts')
Assert-CiContractPlan -Path 'mcp/flitzzip_mcp.py' -Required @('mcp-python-compile', 'mcp-bounded-child-tests')
Assert-CiContractPlan -Path 'tools/test_native_build_receipt.py' -Required @('native-build-receipt-tests')
Assert-CiContractPlan -Path 'tools/c3_runtime_build_evidence.py' -Required @('c3-independent-runtime-evidence-tests')
Assert-CiContractPlan -Path 'tools/test_c3_runtime_build_evidence.py' -Required @('c3-independent-runtime-evidence-tests')
Assert-CiContractPlan -Path 'tools/cli_outcome_contract.py' -Required @('cli-original-outcome-contract-tests')
Assert-CiContractPlan -Path 'tools/test_cli_outcome_contract.py' -Required @('cli-original-outcome-contract-tests')
Assert-CiContractPlan -Path 'tools/lz4_git_source_receipt.py' -Required @('lz4-immutable-git-source-tests')
Assert-CiContractPlan -Path 'tools/test_lz4_git_source_receipt.py' -Required @('lz4-immutable-git-source-tests')
Assert-CiContractPlan -Path 'tools/build.ps1' -Required @('native-build-receipt-tests', 'rocm-toolchain-tests')
Assert-CiContractPlan -Path 'cmake/FlitzZipPrecompiledHeaders.cmake' -Required @('precompiled-header-tests')
Assert-CiContractPlan -Path 'tests/cmake/precompiled_headers/contract.c' -Required @('precompiled-header-tests')
Assert-CiContractPlan -Path 'src/core/checksum.cpp' -Required @()
Assert-CiContractPlan -Path 'tools/verify_changes.ps1' -Required @('verification-runner-tests')
Assert-CiContractPlan -Path 'tools/security_scan.ps1' -Required @('security-scan-tests')
Assert-CiContractPlan -Path 'tools/test_security_scan.ps1' -Required @('security-scan-tests')
Assert-CiContractPlan -Path '.semgrepignore' -Required @('scanner-coverage-tests')
foreach ($path in @('tools/flitz_semgrep_private_wheel_body_child.py', 'tools/flitz_semgrep_private_wheel_body_parent.py',
        'tools/flitz_semgrep_private_wheel_inventory.py', 'tools/test_flitz_semgrep_private_wheel_inventory.py',
        'tools/flitz_semgrep_private_wheel_stock.py', 'tools/test_flitz_semgrep_private_wheel_stock.py',
        'tools/flitz_private_held_source_loader.py', 'tools/test_flitz_private_held_source_loader.py',
        '.github/workflows/security-code-scanning.yml')) {
    Assert-CiContractPlan -Path $path -Required @('private-wheel-inert-source-contracts')
}
foreach ($path in @('.clusterfuzzlite/build.sh', '.clusterfuzzlite/local_smoke.sh',
        '.clusterfuzzlite/Dockerfile', '.clusterfuzzlite/project.yaml')) {
    Assert-CiContractPlan -Path $path -Required @('fuzz-resource-tests', 'fuzz-memory-tests')
}
Assert-CiContractPlan -Path 'tools/native_component_tests.ps1' -Required @('native-selection-contracts')
foreach ($path in @('tests/cpp/test_sparse_pattern_block.cpp', 'tests/cpp/test_system_layout.cpp', 'tests/cpp/test_util.hpp')) {
    Assert-CiContractPlan -Path $path -Required @('native-selection-contracts')
}
Assert-CiContractPlan -Path 'tests/cpp/test_main.cpp' -Required @('native-runner-contracts')
Assert-CiContractPlan -Path 'tools/native_ci.ps1' -Required @('native-ci-contracts')
Assert-CiContractPlan -Path 'tools/native_coverage.py' -Required @('native-coverage-contracts')
Assert-CiContractPlan -Path 'tools/coverage_delta.py' -Required @('native-coverage-contracts')
Assert-CiContractPlan -Path 'tools/test_coverage_delta.py' -Required @('native-coverage-contracts')
Assert-CiContractPlan -Path 'tools/native_build_provenance.py' -Required @('native-coverage-contracts')
Assert-CiContractPlan -Path 'tools/native-coverage-toolchain.json' -Required @('native-coverage-contracts')
Assert-CiContractPlan -Path 'tools/hip_coverage.py' -Required @('hip-coverage-contracts')
foreach ($path in @('tools/hip_coverage_toolchain.py', 'tools/hip-coverage-toolchain.json')) {
    Assert-CiContractPlan -Path $path -Required @('hip-coverage-contracts', 'scanner-metadata-review-tests', 'scanner-hosted-review-tests')
}
foreach ($path in @('tools/hip_coverage_registration.py', 'tools/test_hip_coverage_registration.py',
        'tools/hip_coverage_product.py', 'tools/test_hip_coverage_product.py',
        'tools/hip_coverage_measure.py', 'tools/hip_coverage_images.py', 'tools/test_hip_coverage_measure.py',
        'tools/hip_profile_registration/build_product.ps1', 'tools/hip_profile_registration/hip_profile_lifecycle.cpp',
        'tools/hip_registration_native_checks.py',
        'tools/hip_profile_registration/CMakeLists.txt', 'tools/hip_profile_registration/hip_profile_registration.cpp')) {
    Assert-CiContractPlan -Path $path -Required @('hip-coverage-contracts')
}
Assert-CiContractPlan -Path 'tools/fixtures/hip_coverage_probe.hip.cpp' -Required @('hip-coverage-contracts')
Assert-CiContractPlan -Path '.github/workflows/rocm-qualification.yml' -Required @('native-ci-contracts', 'rocm-toolchain-tests')
Assert-CiContractPlan -Path '.github/workflows/release.yml' -Required @('release-workflow-contracts')
Assert-CiContractPlan -Path 'tools/release_metadata.py' -Required @('release-metadata-contracts')
Assert-CiContractPlan -Path 'tools/test_release_metadata.py' -Required @('release-metadata-contracts')
Assert-CiContractPlan -Path 'cmake/ZstdLegacyHistoryV05.c' -Required @('zstd-rewrite-policy-contracts')
Assert-CiContractPlan -Path '.github/scanner-source-reviews.csv' -Required @('scanner-metadata-review-tests')
Assert-CiContractPlan -Path '.github/scanner-governance-baseline.json' -Required @('github-post-push-audit-tests')
Assert-CiContractPlan -Path '.github/scanner-secret-reviews.json' -Required @('secret-report-tests')
Assert-CiContractPlan -Path '.github/scanner-secret-reviews-crawl4ai.json' -Required @('secret-report-tests')
Assert-CiContractPlan -Path '.github/scanner-secret-reviews-crawl4ai-tests.json' -Required @('secret-report-tests')
Assert-CiContractPlan -Path 'third_party/upstream/nltk/source.zip' -Required @('secret-report-tests')
Assert-CiContractPlan -Path 'tools/test_memory_benchmark_corpus.ps1' -Required @('binary-corpus-transport-tests')
Assert-CiContractPlan -Path 'tools/cpp_security_plan.py' -Required @('cpp-security-plan-tests')
Assert-CiContractPlan -Path 'tools/crawl4ai_download_opener.py' -Required @('crawl4ai-source-contracts', 'crawl4ai-contracts')
Assert-CiContractPlan -Path 'third_party/upstream/crawl4ai/0.9.5/build.json' -Required @('crawl4ai-source-contracts')
Assert-CiContractPlan -Path '.github/workflows/security-code-scanning.yml' -Required @('cpp-security-plan-tests')

# Load the actual production comparison helper without executing any selected command.
. $runner -ChangedPath 'README.md' -PlanOnly | Out-Null

# Closed event-mode controls on the real helper; no Git history is fetched.
$validPrior = '1' * 40
$zeroPrior = '0' * 40
foreach ($case in @(
        @{ Event = 'push'; Base = $validPrior; Forced = 'false'; Default = $true; Local = $true; Wanted = 'range' },
        @{ Event = 'push'; Base = $validPrior; Forced = 'false'; Default = $true; Local = $false; Wanted = 'full' },
        @{ Event = 'push'; Base = $validPrior; Forced = 'true'; Default = $true; Local = $true; Wanted = 'full' },
        @{ Event = 'push'; Base = $validPrior; Forced = 'true'; Default = $false; Local = $false; Wanted = 'full' },
        @{ Event = 'push'; Base = $zeroPrior; Forced = 'false'; Default = $true; Local = $false; Wanted = 'full' },
        @{ Event = 'push'; Base = $zeroPrior; Forced = 'false'; Default = $false; Local = $false; Wanted = 'initial' },
        @{ Event = 'pull_request'; Base = $validPrior; Forced = 'null'; Default = $false; Local = $true; Wanted = 'range' },
        @{ Event = 'pull_request'; Base = $validPrior; Forced = 'null'; Default = $false; Local = $false; Wanted = 'full' },
        @{ Event = 'workflow_dispatch'; Base = ''; Forced = 'null'; Default = $false; Local = $false; Wanted = 'parent' })) {
    $mode = Get-FlitzZipComponentComparisonMode -ProviderEvent $case.Event -Base $case.Base -Forced $case.Forced `
        -DefaultPush:$case.Default -BaseReachable:$case.Local
    if ($mode -cne $case.Wanted) { throw 'Incorrect component comparison mode.' }
}
foreach ($case in @(
        @{ Event = 'push'; Base = 'HEAD'; Forced = 'true' },
        @{ Event = 'push'; Base = $validPrior; Forced = 'null' },
        @{ Event = 'pull_request'; Base = $zeroPrior; Forced = 'null' },
        @{ Event = 'schedule'; Base = $validPrior; Forced = 'false' })) {
    $refused = $false
    try {
        Get-FlitzZipComponentComparisonMode -ProviderEvent $case.Event -Base $case.Base -Forced $case.Forced `
            -DefaultPush:$true -BaseReachable:$false | Out-Null
    } catch { $refused = $true }
    if (-not $refused) { throw 'Invalid component comparison metadata was admitted.' }
}
# The complete reachable inventory requires the exact current head, unique
# commit IDs and a bounded positive list; absence only means full checks.
$headPrior = '2' * 40
if (-not (Test-FlitzZipComponentReachableCommitResponse -ComparisonSha $validPrior -HeadSha $headPrior `
        -StatusCode 0 -ResponseLines @($headPrior, $validPrior)) -or
    (Test-FlitzZipComponentReachableCommitResponse -ComparisonSha $validPrior -HeadSha $headPrior `
        -StatusCode 0 -ResponseLines @($headPrior))) { throw 'Incorrect reachable comparison response.' }
foreach ($bad in @(
        @{ Code = 1; Rows = @($headPrior) },
        @{ Code = '0'; Rows = @($headPrior, $validPrior) },
        @{ Code = 0; Rows = @() },
        @{ Code = 0; Rows = @($headPrior, $headPrior) },
        @{ Code = 0; Rows = @($validPrior) },
        @{ Code = 0; Rows = @($headPrior, $zeroPrior) },
        @{ Code = 0; Rows = @($headPrior, 'A' * 40) },
        @{ Code = 0; Rows = @($headPrior, "$validPrior commit") },
        @{ Code = 0; Rows = @($headPrior, "$validPrior ") },
        @{ Code = 0; Rows = @($headPrior, 1) },
        @{ Code = 0; Rows = @($headPrior) * 16385 })) {
    $refused = $false
    try {
        Test-FlitzZipComponentReachableCommitResponse -ComparisonSha $validPrior -HeadSha $headPrior `
            -StatusCode $bad.Code -ResponseLines $bad.Rows | Out-Null
    } catch { $refused = $true }
    if (-not $refused) { throw 'Invalid reachable comparison response admitted.' }
}
$fullJson = @(& $runner -ChangedPath 'README.md' -FullContracts -PlanOnly) -join [Environment]::NewLine
$fullParsed = ConvertFrom-Json -InputObject $fullJson
$full = @($fullParsed)
$fullIds = @($full | ForEach-Object { $_.id })
$fullScope = Get-FlitzZipVerificationScope -ChangedPath 'README.md' -SuspectGlobalBug
$declared = @(Get-FlitzZipToolVerificationCommand -Scope $fullScope -Paths $fullScope.paths)
if ($full.Count -eq 0 -or @($fullIds | Sort-Object -Unique).Count -ne $fullIds.Count) {
    throw 'Full component roster is empty or duplicated.'
}
$separateNative = @($declared | Where-Object { -not (Test-FlitzZipToolContractCommand -Command $_) })
if ($separateNative.Count -ne 1 -or -not (Test-FlitzZipSeparateNativeSanitizerContract -Command $separateNative[0]) -or
    'zstd-sanitizer-tests' -cin $fullIds) { throw 'Unexpected separately owned native sanitizer contract.' }
foreach ($field in @('id', 'stage', 'executable', 'requirement')) {
    $wrong = $separateNative[0].PSObject.Copy()
    $wrong.PSObject.Properties[$field].Value = 'unexpected'
    if (Test-FlitzZipSeparateNativeSanitizerContract -Command $wrong) { throw 'Invalid separate native shape admitted.' }
}
$wrong = $separateNative[0].PSObject.Copy()
$wrong.arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'other.ps1')
if (Test-FlitzZipSeparateNativeSanitizerContract -Command $wrong) { throw 'Invalid separate native shape admitted.' }
$wrong.arguments = @($separateNative[0].arguments) + '-Extra'
if (Test-FlitzZipSeparateNativeSanitizerContract -Command $wrong) { throw 'Invalid separate native shape admitted.' }
foreach ($command in $declared) {
    if (Test-FlitzZipSeparateNativeSanitizerContract -Command $command) { continue }
    if (-not (Test-FlitzZipToolContractCommand -Command $command) -or $command.id -cnotin $fullIds) {
        throw 'Full component roster omitted a declared mechanism.'
    }
}
foreach ($id in @('rocm-toolchain-tests', 'hip-architecture-tests', 'process-environment-tests',
        'cmake-toolchain-tests', 'installer-authoring-contracts', 'crawl4ai-source-contracts',
        'clean-user-root-graph-source-contracts', 'clean-win32-readonly-graph-source-contracts')) {
    if ($id -cnotin $fullIds) { throw 'Full component roster omitted an independent contract.' }
}
foreach ($command in $full) {
    if (-not (Test-FlitzZipToolContractCommand -Command $command)) { throw 'Full component roster admitted a product command.' }
}


# Purpose: Confirm the hosted split cannot lose the old canonical contract or block independent ones.
# Inputs: The real unexecuted installer plan; outputs a tested ordered split and fixed refusal controls.
function Assert-HostedInstallerAuthoringSplit {
    param([string[]]$Paths = @('CMakeLists.txt'))
    $json = @(& $runner -ChangedPath $Paths -PlanOnly) -join [Environment]::NewLine
    # Windows PowerShell 5.1 emits a JSON array as one pipeline object; newer
    # PowerShell emits its elements. Assign before normalizing the array.
    $parsed = ConvertFrom-Json -InputObject $json
    $complete = @($parsed)
    $originalIds = @($complete | ForEach-Object { $_.id })
    $installer = @($complete | Where-Object id -ceq 'installer-authoring-contracts')
    $runtime = @($complete | Where-Object id -ceq 'package-runtime-contracts')
    if ($installer.Count -ne 1 -or $runtime.Count -ne 1 -or $complete.Count -lt 2) {
        throw "The real contract roster lacks exact installer or runtime roles: $($originalIds -join ', ')."
    }
    $split = Get-FlitzZipHostedInstallerAuthoringPlan -Contracts $complete
    $expectedIds = @($originalIds | Where-Object { $_ -cne 'installer-authoring-contracts' })
    $actualIds = @($split.independent | ForEach-Object { $_.id })
    if (-not $split.installerAuthoring -or ($actualIds -join ',') -cne ($expectedIds -join ',') -or
        $split.independent.Count -ne ($complete.Count - 1)) { throw 'Hosted split lost independent contract order.' }
    $none = Get-FlitzZipHostedInstallerAuthoringPlan -Contracts @()
    $unrelated = Get-FlitzZipHostedInstallerAuthoringPlan -Contracts @($split.independent)
    if ($none.installerAuthoring -or $none.independent.Count -ne 0 -or $unrelated.installerAuthoring -or
        ($unrelated.independent.id -join ',') -cne ($expectedIds -join ',')) { throw 'Unrelated contracts were changed.' }
    $wrongArguments = $installer[0].PSObject.Copy()
    $wrongArguments.arguments = @('-NoProfile', '-File', 'tools/test_installer_lifecycle.ps1', '-Full')
    $wrongExecutable = $installer[0].PSObject.Copy()
    $wrongExecutable.executable = 'other'
    foreach ($invalid in @(@($installer[0], $installer[0]), @($wrongArguments), @($wrongExecutable))) {
        $rejected = $false
        try { Get-FlitzZipHostedInstallerAuthoringPlan -Contracts $invalid | Out-Null } catch { $rejected = $true }
        if (-not $rejected) { throw 'Unexpected installer contract was admitted.' }
    }
    Write-Output 'Hosted installer authoring split preserves the complete plan and independent contract order.'
}
Assert-HostedInstallerAuthoringSplit
Assert-HostedInstallerAuthoringSplit -Paths @('tools/msi_database.psm1', 'tools/test_package_runtime.ps1')
foreach ($path in @('tools/requirements/crawl4ai.txt', 'tools/requirements/python-build.txt',
        'tools/crawl4ai_tool.py', 'tools/crawl4ai_source_build.py', 'tools/nltk_distribution.py', 'tools/python_wheel.py',
        'tools/crawl4ai_download_opener.py', 'third_party/upstream/crawl4ai/0.9.5/build.json',
        'third_party/upstream/nltk/source.zip', '.github/workflows/component-contracts.yml')) {
    foreach ($candidate in @($path, $path.Replace('/', '\'))) {
        if (-not (Test-FlitzZipResearchLockChange -Paths @('README.md', $candidate))) {
            throw "Dependency integration omitted changed input: $candidate"
        }
    }
}
foreach ($path in @('README.md', 'src/gpu/hip_kernels.hip.cpp', 'tests/cpp/test_integrity.cpp',
        'tools/test_crawl4ai_tool.py', 'tools/native_coverage.py', 'docs/crawl4ai.md',
        'tools/requirements/requirements-cocoindex-code.in', 'tools/requirements/requirements-cocoindex-code.txt')) {
    foreach ($candidate in @($path, $path.Replace('/', '\'))) {
        if (Test-FlitzZipResearchLockChange -Paths @($candidate)) {
            throw "Unrelated development selected dependency resolution: $candidate"
        }
    }
}
$fixtureRoot = Join-Path ([IO.Path]::GetTempPath()) ("flitzzip-ci-ancestry-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $fixtureRoot | Out-Null
try {
    $output = Join-Path $fixtureRoot 'actions-output.txt'
    foreach ($case in @(
            @{ Path = 'tests/installer/lifecycle/CMakeLists.txt'; Selected = 'true' },
            @{ Path = 'cmake/flitzzip_wix_patch.xml'; Selected = 'true' },
            @{ Path = 'tools/package_runtime.ps1'; Selected = 'true' },
            @{ Path = 'tools/install_wix.ps1'; Selected = 'true' },
            @{ Path = 'tools/cmake-toolchain.sha256'; Selected = 'true' },
            @{ Path = '.github/workflows/component-contracts.yml'; Selected = 'true' },
            @{ Path = 'src/core/checksum.cpp'; Selected = 'false' },
            @{ Path = 'tools/test_package_runtime.ps1'; Selected = 'false' },
            @{ Path = 'clean_product/CMakeLists.txt'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_core.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_core.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_v3_fixture_restore.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_cross_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_multi.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_multi.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_multi_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_controller.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_native_tree.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_native_tree_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_win32_directory_records.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_win32_directory_records_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_win32_transport.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_win32_hosted_parent.hpp'; Selected = 'false' },
            @{ Path = 'clean_product/flzip_raw_extract_win32_hosted_fixture.cpp'; Selected = 'false' },
            @{ Path = 'clean_product/README.md'; Selected = 'false' },
            @{ Path = 'clean_product_create/CMakeLists.txt'; Selected = 'false' },
            @{ Path = 'clean_product_create/README.md'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create.hpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create.cpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_controller.hpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_native_shape.hpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_native_shape_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_win32_records.hpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_win32_records_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_win32_owner_policy.hpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_win32_owner_policy_contract.cpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_win32_transport.hpp'; Selected = 'false' },
            @{ Path = 'clean_product_create/flzip_raw_create_win32_transport_compile_contract.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/CMakeLists.txt'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/README.md'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/flzip_compression_plan.hpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/flzip_compression_plan.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/flzip_compression_plan_contract.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/flzip_complete_archive.hpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/flzip_complete_archive.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_compression/flzip_complete_archive_contract.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_raw_fill/CMakeLists.txt'; Selected = 'false' },
            @{ Path = 'research/clean_raw_fill/README.md'; Selected = 'false' },
            @{ Path = 'research/clean_raw_fill/flzip_raw_fill.hpp'; Selected = 'false' },
            @{ Path = 'research/clean_raw_fill/flzip_raw_fill.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_raw_fill/flzip_raw_fill_contract.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/CMakeLists.txt'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/README.md'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/flzip_decoded_roster.hpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/flzip_decoded_roster.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/flzip_decoded_roster_contract.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/flzip_fill_transactions.hpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/flzip_fill_transactions.cpp'; Selected = 'false' },
            @{ Path = 'research/clean_archive_transactions/flzip_fill_transactions_contract.cpp'; Selected = 'false' },
            @{ Path = 'tools/test_clean_raw_seed_contract.py'; Selected = 'false' },
            @{ Path = 'tools/test_clean_raw_create_contract.py'; Selected = 'false' })) {
        [IO.File]::WriteAllText($output, '')
        $null = & $runner -ChangedPath $case.Path -PlanOnly -GitHubOutput $output
        $signal = @(Get-Content -LiteralPath $output | Where-Object { $_ -like 'installer_lifecycle=*' })
        if ($signal.Count -ne 1 -or $signal[0] -cne "installer_lifecycle=$($case.Selected)") {
            throw "Wrong disposable installer qualification selection for $($case.Path)."
        }
        $json = @(& $runner -ChangedPath $case.Path -PlanOnly) -join [Environment]::NewLine
        $parsed = ConvertFrom-Json -InputObject $json
        $complete = @($parsed)
        $expectedAuthoring = ('installer-authoring-contracts' -cin @($complete.id)).ToString().ToLowerInvariant()
        $authoring = @(Get-Content -LiteralPath $output | Where-Object { $_ -like 'installer_authoring=*' })
        if ($authoring.Count -ne 1 -or $authoring[0] -cne "installer_authoring=$expectedAuthoring") {
            throw "Wrong independent installer authoring qualification selection for $($case.Path)."
        }
    }
    & git -C $fixtureRoot init --quiet
    & git -C $fixtureRoot config user.name 'Contract Fixture'
    & git -C $fixtureRoot config user.email 'fixture@example.invalid'
    Set-Content -LiteralPath (Join-Path $fixtureRoot 'SECURITY.md') -Value 'Inherited security policy'
    & git -C $fixtureRoot add SECURITY.md
    & git -C $fixtureRoot commit --quiet -m 'Default branch fixture'
    & git -C $fixtureRoot update-ref refs/remotes/origin/main HEAD
    Push-Location $fixtureRoot
    try {
        $present = @(git rev-parse HEAD)
        if ($LASTEXITCODE -ne 0 -or $present.Count -ne 1 -or $present[0] -cnotmatch '^[0-9a-f]{40}$') {
            throw 'Cannot identify the local comparison fixture.'
        }
        $missing = 'f' * 40
        $presentAvailable = Test-FlitzZipComponentLocalCommit -Base $present[0]
        $missingAvailable = Test-FlitzZipComponentLocalCommit -Base $missing
        if ($presentAvailable -isnot [bool] -or $missingAvailable -isnot [bool] -or
            -not $presentAvailable -or $missingAvailable) {
            $presentClass = if ($presentAvailable -isnot [bool]) { 'NONBOOL' }
            elseif ($presentAvailable) { 'BOOL_TRUE' } else { 'BOOL_FALSE' }
            $missingClass = if ($missingAvailable -isnot [bool]) { 'NONBOOL' }
            elseif ($missingAvailable) { 'BOOL_TRUE' } else { 'BOOL_FALSE' }
            throw "Incorrect local comparison availability: present=$presentClass missing=$missingClass."
        }
        $treeObject = @(git rev-parse 'HEAD^{tree}')
        if ($LASTEXITCODE -ne 0 -or $treeObject.Count -ne 1 -or $treeObject[0] -cnotmatch '^[0-9a-f]{40}$') {
            throw 'Cannot identify the local noncommit comparison fixture.'
        }
        $refused = $false
        try { Test-FlitzZipComponentLocalCommit -Base $treeObject[0] | Out-Null } catch { $refused = $true }
        if (-not $refused) { throw 'Noncommit comparison object was admitted.' }
        $unreachable = @(git -c commit.gpgsign=false commit-tree $treeObject[0] -m 'Unreferenced comparison fixture')
        if ($LASTEXITCODE -ne 0 -or $unreachable.Count -ne 1 -or $unreachable[0] -cnotmatch '^[0-9a-f]{40}$' -or
            $unreachable[0] -ceq $present[0] -or $unreachable[0] -ceq $missing) { throw 'Cannot identify unreferenced commit fixture.' }
        $unreachableAvailable = Test-FlitzZipComponentLocalCommit -Base $unreachable[0]
        if ($unreachableAvailable -isnot [bool] -or $unreachableAvailable) { throw 'Unreferenced commit selected a comparison range.' }
        foreach ($forced in @('true', 'false')) {
            $eventJson = @(& $runner -HostedEvent -EventName 'push' -PushBase $missing -PushForced $forced `
                    -PushRef 'refs/heads/main' -DefaultBranch 'main' -PlanOnly) -join [Environment]::NewLine
            $eventParsed = ConvertFrom-Json -InputObject $eventJson
            $eventPlan = @($eventParsed)
            $eventIds = @($eventPlan.id)
            if ($eventIds.Count -eq 0 -or @($eventIds | Sort-Object -Unique).Count -ne $eventIds.Count) {
                throw 'Missing or forced comparison has an empty or duplicate plan.'
            }
            foreach ($id in $fullIds) {
                if ($id -cnotin $eventIds) { throw 'Missing or forced comparison omitted full component checks.' }
            }
            foreach ($command in $eventPlan) {
                if (-not (Test-FlitzZipToolContractCommand -Command $command)) { throw 'Hosted full plan admitted a product command.' }
            }
        }
    } finally { Pop-Location }
    $empty = @(Get-FlitzZipInitialPushPath -Root $fixtureRoot -DefaultBranch main)
    if ($empty.Count) { throw 'An unchanged initial branch selected inherited files.' }
    New-Item -ItemType Directory -Path (Join-Path $fixtureRoot 'tools/requirements') | Out-Null
    Set-Content -LiteralPath (Join-Path $fixtureRoot 'tools/requirements/crawl4ai.txt') -Value 'fixture==1.0'
    & git -C $fixtureRoot add tools/requirements/crawl4ai.txt
    & git -C $fixtureRoot commit --quiet -m 'Dependency change fixture'
    $paths = @(Get-FlitzZipInitialPushPath -Root $fixtureRoot -DefaultBranch main)
    if ($paths.Count -ne 1 -or $paths[0] -ne 'tools/requirements/crawl4ai.txt') {
        throw 'Initial-push comparison lost the change or admitted inherited files.'
    }
    foreach ($branch in @('missing', 'main:invalid', '-invalid', '')) {
        $rejected = $false
        try { Get-FlitzZipInitialPushPath -Root $fixtureRoot -DefaultBranch $branch 2>$null | Out-Null } catch { $rejected = $true }
        if (-not $rejected) { throw 'Initial-push comparison admitted missing or invalid ancestry.' }
    }
} finally {
    $resolvedFixture = [IO.Path]::GetFullPath($fixtureRoot)
    $temporaryRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if (-not $resolvedFixture.StartsWith($temporaryRoot, [StringComparison]::OrdinalIgnoreCase) -or
        [IO.Path]::GetFileName($resolvedFixture) -notlike 'flitzzip-ci-ancestry-*') { throw 'Unsafe fixture cleanup path.' }
    Remove-Item -LiteralPath $resolvedFixture -Recurse -Force
}
Write-Output 'CI component projection inclusion/exclusion contracts passed.'
