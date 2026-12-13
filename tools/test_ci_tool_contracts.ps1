param([switch]$AgentPlanOnly)

$ErrorActionPreference = 'Stop'
$runner = Join-Path $PSScriptRoot 'ci_tool_contracts.ps1'

# Purpose: Check the actual CI projection using representative classified paths without executing its commands.
# Inputs: Paths and required IDs; PythonArgs checks the exact ID set and the first required ID's arguments.
function Assert-CiContractPlan {
    param([string[]]$Path, [string[]]$Required, [string[]]$PythonArgs = @())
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
    if ($PythonArgs.Count) {
        if ($commands.Count -ne $Required.Count -or @($ids | Where-Object { $_ -cnotin $Required }).Count) {
            throw "Wrong CI contract set for $Path"
        }
        $python = @($commands | Where-Object { $_.id -ceq $Required[0] })
        if ($python.Count -ne 1 -or $python[0].executable -cne 'py' -or
                $python[0].arguments.Count -ne $PythonArgs.Count -or
                -not [string]::Equals(($python[0].arguments -join [char]0), ($PythonArgs -join [char]0),
                    [StringComparison]::Ordinal)) {
            throw "Wrong Python contract for $Path"
        }
    }
}

$agentPolicies = @('caveman', 'cocoindex-code-search', 'flitzzip-security') | ForEach-Object {
    ".agents/skills/$_/agents/openai.yaml"
}
$startupArgs = @('-3', '-B', '-m', 'unittest', '-k', 'test_startup_', 'tools.test_agent_context')
# All tools/ changes retain the native CI routing contract alongside the agent contract.
$agentIds = @('agent-context-contracts', 'native-ci-contracts')
$agentArgs = @('-3', '-m', 'unittest', 'tools.test_agent_context', 'tools.test_cocoindex_agent_search')
foreach ($path in $agentPolicies) {
    Assert-CiContractPlan -Path $path -Required 'agent-startup-contracts' -PythonArgs $startupArgs
}
Assert-CiContractPlan -Path $agentPolicies -Required 'agent-startup-contracts' -PythonArgs $startupArgs
Assert-CiContractPlan -Path 'tools/cocoindex_agent_search.py' -Required $agentIds -PythonArgs $agentArgs
foreach ($other in @('tools/agent_context.py', 'tools/requirements/requirements-cocoindex-code.txt')) {
    Assert-CiContractPlan -Path ($agentPolicies + $other) -Required $agentIds -PythonArgs $agentArgs
}
if ($AgentPlanOnly) { Write-Output 'Agent CI policy plans passed.'; return }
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
Assert-CiContractPlan -Path 'tools/build.ps1' -Required @('native-build-receipt-tests', 'rocm-toolchain-tests')
Assert-CiContractPlan -Path 'cmake/FlitzZipPrecompiledHeaders.cmake' -Required @('precompiled-header-tests')
Assert-CiContractPlan -Path 'tests/cmake/precompiled_headers/contract.c' -Required @('precompiled-header-tests')
Assert-CiContractPlan -Path 'src/core/checksum.cpp' -Required @()
Assert-CiContractPlan -Path 'tools/verify_changes.ps1' -Required @('verification-runner-tests')
Assert-CiContractPlan -Path 'tools/security_scan.ps1' -Required @('security-scan-tests')
Assert-CiContractPlan -Path 'tools/test_security_scan.ps1' -Required @('security-scan-tests')
Assert-CiContractPlan -Path '.semgrepignore' -Required @('scanner-coverage-tests')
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
            @{ Path = 'tools/test_package_runtime.ps1'; Selected = 'false' })) {
        [IO.File]::WriteAllText($output, '')
        $null = & $runner -ChangedPath $case.Path -PlanOnly -GitHubOutput $output
        $signal = @(Get-Content -LiteralPath $output | Where-Object { $_ -like 'installer_lifecycle=*' })
        if ($signal.Count -ne 1 -or $signal[0] -cne "installer_lifecycle=$($case.Selected)") {
            throw "Wrong disposable installer qualification selection for $($case.Path)."
        }
    }
    & git -C $fixtureRoot init --quiet
    & git -C $fixtureRoot config user.name 'Contract Fixture'
    & git -C $fixtureRoot config user.email 'fixture@example.invalid'
    Set-Content -LiteralPath (Join-Path $fixtureRoot 'SECURITY.md') -Value 'Inherited security policy'
    & git -C $fixtureRoot add SECURITY.md
    & git -C $fixtureRoot commit --quiet -m 'Default branch fixture'
    & git -C $fixtureRoot update-ref refs/remotes/origin/main HEAD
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
