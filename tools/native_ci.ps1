# Purpose: Identify the frozen host collector dependency closure without admitting unrelated product builds.
# Inputs: Normalized changed paths. Outputs: True for the producer, its owned configuration and scenario helpers.
function Test-FlitzZipNativeCoverageInput {
    param([string[]]$Paths)
    return Test-FlitzZipAnyPath -Path $Paths -Pattern @(
        '^\.github/workflows/windows-ci\.yml$', '^\.github/codecov\.yml$', '^mcp/flitzzip_mcp\.py$',
        '^tools/native_coverage(_report)?\.py$', '^tools/native-coverage-toolchain\.json$',
        '^tools/test_memory_benchmark_(plan|corpus)\.ps1$',
        '^tools/(bench|benchmark_statistics|benchmark_corpus|format_matrix_smoke)\.ps1$')
}

# Purpose: Select only the three owned private real-workload test inputs.
# Inputs: Exact normalized paths; case aliases and neighbouring files select no work.
# Outputs: True for the fixed source/manifest/controller roles only.
function Test-FlitzZipLeanWorkloadInput {
    param([string[]]$Paths)
    $owned = @(
        'tools/ci/flitzzip_lean_real_workload_hosted.ps1',
        'tools/ci/flitzzip_lean_real_workload_fixture.py',
        'tools/ci/flitzzip_lean_real_workload_manifest.json')
    foreach ($path in $Paths) {
        foreach ($candidate in $owned) {
            if ([StringComparer]::Ordinal.Equals($candidate, $path)) { return $true }
        }
    }
    return $false
}

# Purpose: Route hosted compilation to actual CPU and HIP source boundaries.
# Inputs: Paths are normalized changes; Full explicitly admits both compile qualifications.
# Outputs: Returns CPU/HIP workflow admission without substituting CPU tests for device compilation.
function Get-FlitzZipHostedWorkflowSelection {
    param([string[]]$Paths, [switch]$Full)
    $cpuPaths = @($Paths | Where-Object { $_ -notmatch '^src/gpu/[^/]+\.hip\.cpp$' })
    $cpu = Get-FlitzZipVerificationScope -ChangedPath $cpuPaths
    $windows = $Full.IsPresent -or $cpu.touchesCpp -or $cpu.touchesProductionSource -or
        $cpu.touchesGui -or $cpu.touchesPackaging -or $cpu.touchesNativeBuildInputs -or
        (Test-FlitzZipNativeCoverageInput -Paths $Paths) -or (Test-FlitzZipLeanWorkloadInput -Paths $Paths)
    $rocm = $Full.IsPresent -or (Test-FlitzZipAnyPath -Path $Paths -Pattern @(
        '^\.github/workflows/rocm-qualification\.yml$', '^CMakeLists\.txt$', '^cmake/',
        '^src/gpu/', '^src/core/[^/]+\.hpp$', '^third_party/', '^tests/(cpp|cmake|zstd)/',
        '^tools/(build|test|native_test_selection|compile_hip_object|hip_architecture|rocm_toolchain|process_environment|cmake_toolchain|build_parallelism|local_resources)\.ps1$',
        '^tools/(bootstrap_rocm_sdk|native_build_provenance|native_build_receipt|vendor_imports|json_input)\.py$', '^tools/rocm-sdk-lock\.json$',
        '^tools/cmake-toolchain\.sha256$'
    ))
    return [pscustomobject]@{ windows = $windows; rocm = $rocm }
}

# Purpose: Project hosted native work from the canonical planner instead of repeating every product check.
# Inputs: Paths describe the event range, Full selects broad work, and Configuration selects built outputs.
# The explicit main-push coverage authority supplies RequireCurrentNativeCoverage for Debug only.
# Outputs: Returns build/test/matrix decisions and the trusted command, or rejects an orphan consumer; launches no workload.
function Get-FlitzZipHostedNativePlan {
    param([string[]]$Paths, [switch]$Full, [switch]$RequireCurrentNativeCoverage,
          [ValidateSet('Debug', 'Release', 'RelWithDebInfo')][string]$Configuration = 'Release')
    if ($RequireCurrentNativeCoverage.IsPresent -and $Configuration -cne 'Debug') {
        throw 'Current-main native coverage is restricted to the Debug configuration.'
    }
    $plan = Get-FlitzZipVerificationPlan -ChangedPath $Paths -SuspectGlobalBug:$Full -Checkpoint intermediate
    # Collector dependencies exercise measurement/upload; local planning remains offline.
    $coverageChanged = Test-FlitzZipNativeCoverageInput -Paths $Paths
    $leanInput = Test-FlitzZipLeanWorkloadInput -Paths $Paths
    $affectedBuild = ($coverageChanged -and $Configuration -eq 'Debug') -or
        ($leanInput -and $Configuration -ceq 'Release') -or
        @($plan.requiredLocalCommands | Where-Object id -eq 'release-build').Count -gt 0
    $unit = @($plan.requiredLocalCommands | Where-Object id -eq 'unit-tests')
    $mode = 'none'
    $command = $null
    if ($unit.Count) {
        if ($unit.Count -ne 1) { throw 'Hosted native plan requires exactly one native test command.' }
        $command = $unit[0]
        $mode = if ('tools/native_component_tests.ps1' -in $command.arguments) { 'component' } else { 'full' }
        $arguments = @($command.arguments)
        $position = [Array]::IndexOf($arguments, '-Configuration')
        if ($position -lt 0 -or $position + 1 -ge $arguments.Count -or
            @($arguments | Where-Object { $_ -eq '-Configuration' }).Count -ne 1) {
            throw 'The native command must select exactly one build configuration.'
        }
        $arguments[$position + 1] = $Configuration
        $command = Get-FlitzZipVerificationCommand -Id $command.id -Stage $command.stage `
            -Executable $command.executable -Arguments $arguments -Reason $command.reason -Requirement $command.requirement
    }
    $formatMatrix = @($plan.requiredLocalCommands | Where-Object id -eq 'format-matrix-smoke').Count -gt 0
    if (($mode -ne 'none' -or $formatMatrix) -and -not $affectedBuild) {
        throw 'Hosted native consumers require their build producer.'
    }
    # Keep the existing affected producer/consumer validation above. Only the
    # already qualified full collector is added for an otherwise unrelated main push.
    $build = $affectedBuild -or $RequireCurrentNativeCoverage.IsPresent
    $leanWorkload = $Configuration -ceq 'Release' -and ($leanInput -or $formatMatrix)
    return [pscustomobject]@{
        build = $build
        coverage = $build -and $Configuration -eq 'Debug'
        testMode = $mode; testCommand = $command
        formatMatrix = $formatMatrix
        leanWorkload = $leanWorkload
        securityPolicy = @($plan.requiredLocalCommands | Where-Object id -eq 'security-scan').Count -gt 0
        configuration = $Configuration
        gpuExecutionQualified = $false
    }
}

# Purpose: Resolve a complete trusted Git event range without accepting shell expressions as revisions.
# Inputs: EventName and complete event SHAs; manual runs are broad unless DispatchBase selects a reviewed range.
# Outputs: Returns changed paths and broad intent; rejects missing/malformed bases or unavailable Git evidence.
function Get-FlitzZipNativeCiEvent {
    param([ValidateSet('push', 'pull_request', 'workflow_dispatch')][string]$EventName,
          [string]$PushBase, [string]$PullRequestBase, [string]$DispatchBase)
    if ($DispatchBase -and $EventName -ne 'workflow_dispatch') { throw 'A manual comparison base requires workflow_dispatch.' }
    if ($EventName -eq 'workflow_dispatch' -and -not $DispatchBase) { return [pscustomobject]@{ paths = @('README.md'); full = $true } }
    $base = if ($EventName -eq 'pull_request') { $PullRequestBase }
        elseif ($EventName -eq 'workflow_dispatch') { $DispatchBase } else { $PushBase }
    if ($base -notmatch '^[0-9a-f]{40}$' -or ($EventName -ne 'push' -and $base -match '^0{40}$')) {
        throw 'Hosted native selection requires a valid complete event base SHA.'
    }
    if ($base -match '^0{40}$') {
        $paths = @(git ls-files)
        if ($LASTEXITCODE -ne 0) { throw 'Cannot enumerate initial native event inputs.' }
    } else {
        $paths = @(Get-FlitzZipChangedPath -BaseRef $base -HeadRef HEAD)
    }
    return [pscustomobject]@{ paths = $paths; full = $false }
}

# Purpose: Execute only the hosted CPU native command selected from the actual change range.
# Inputs: Plan is canonical projection; component commands receive explicit CPU-only validation.
# Outputs: Runs selected tests once or reports none; hardware qualification always remains false.
function Invoke-FlitzZipHostedNativeTest {
    param([Parameter(Mandatory = $true)]$Plan)
    if ($Plan.testMode -eq 'none') { Write-Output 'No native runtime tests selected; affected mechanism contracts run in the component lane.'; return }
    if (-not $Plan.build -or $Plan.testMode -notin @('component', 'full') -or $Plan.testCommand.id -ne 'unit-tests') {
        throw 'Invalid hosted native execution plan.'
    }
    $command = $Plan.testCommand.PSObject.Copy()
    if ($Plan.testMode -eq 'component') { $command.arguments = @($command.arguments) + '-CpuOnlyValidation' }
    Write-Output 'Hosted CPU-only validation: GPU execution is not qualified.'
    Invoke-FlitzZipVerificationCommand -Command $command
}
