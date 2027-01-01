$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'flitzzip_verification.psm1') -Force
. (Join-Path $PSScriptRoot 'native_process_arguments.ps1')

# Purpose: Reject missing hosted routing, policy or backend qualification evidence.
# Inputs: Condition describes an expected invariant; Message identifies the affected boundary.
# Outputs: Throws on a false assertion.
function Assert-NativeCi {
    param([bool]$Condition, [string]$Message)
    if (-not $Condition) { throw "Native CI contract failed: $Message" }
}

# Full CTest includes exact historical migration fixtures. Require complete history
# in the actual checkout step, rather than accepting a similarly named field elsewhere.
function Test-NativeCiCompleteCheckout {
    param([string]$Source)
    $checkouts = [regex]::Matches($Source, '(?m)^      - name: Checkout\r?\n(?:        [^\r\n]*\r?\n)*')
    return $checkouts.Count -eq 1 -and $checkouts[0].Value -match '(?m)^          fetch-depth: 0\r?$'
}

# Purpose: Require actual CTest invocations to stop after failure, without admitting a flag in a comment or string.
# Inputs: PowerShell source from the native driver or controlled policy mutations.
# Outputs: True only for parseable source with CTest commands whose literal arguments all retain fail-fast behavior.
function Test-NativeCTestFailFast {
    param([string]$Source)
    $tokens = $null
    $errors = $null
    $ast = [Management.Automation.Language.Parser]::ParseInput($Source, [ref]$tokens, [ref]$errors)
    if ($errors.Count) { return $false }
    $commands = @($ast.FindAll({
        param($node)
        $node -is [Management.Automation.Language.CommandAst] -and
        $node.CommandElements[0] -is [Management.Automation.Language.VariableExpressionAst] -and
        $node.CommandElements[0].VariablePath.UserPath -eq 'ctestExe'
    }, $true))
    if (-not $commands.Count) { return $false }
    foreach ($command in $commands) {
        $flags = @($command.CommandElements | Where-Object {
            $_ -is [Management.Automation.Language.StringConstantExpressionAst]
        } | ForEach-Object { $_.Value })
        if ('--stop-on-failure' -notin $flags) { return $false }
    }
    return $true
}

Assert-NativeCi (Test-NativeCTestFailFast (Get-Content (Join-Path $PSScriptRoot 'test.ps1') -Raw)) 'native CTest failure must stop downstream work'
Assert-NativeCi (Test-NativeCTestFailFast '& $ctestExe --output-on-failure --stop-on-failure') 'valid CTest fail-fast control'
Assert-NativeCi (-not (Test-NativeCTestFailFast "# --stop-on-failure`n& `$ctestExe --output-on-failure")) 'comment cannot replace CTest fail-fast behavior'
Assert-NativeCi (-not (Test-NativeCTestFailFast 'Write-Output "& $ctestExe --stop-on-failure"')) 'displayed command cannot replace CTest execution'

# This partial source check is paired with live public archive-operation smoke.
function Test-NativeKernelProbeContract {
    param([string]$Source)
    $tokens = $null
    $errors = $null
    $ast = [Management.Automation.Language.Parser]::ParseInput($Source, [ref]$tokens, [ref]$errors)
    if ($errors.Count) { return $false }
    $functions = @($ast.FindAll({
        param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -ceq 'Invoke-KernelBoundaryProbe'
    }, $true))
    if ($functions.Count -ne 1) { return $false }
    $parameters = @($functions[0].Body.ParamBlock.Parameters | Where-Object { $_.Name.VariablePath.UserPath -ceq 'Command' })
    if ($parameters.Count -ne 1) { return $false }
    $sets = @($parameters[0].Attributes | Where-Object { $_.TypeName.FullName -ceq 'ValidateSet' })
    if ($sets.Count -ne 1) { return $false }
    $values = @($sets[0].PositionalArguments)
    if ($values.Count -ne 4 -or @($values | Where-Object {
                $_ -isnot [Management.Automation.Language.StringConstantExpressionAst]
            }).Count) { return $false }
    $verbs = @($values | ForEach-Object { $_.Value })
    foreach ($expected in @('dependency-check', 'compress', 'verify', 'extract')) {
        if (@($verbs | Where-Object { $_ -ceq $expected }).Count -ne 1) { return $false }
    }
    $measured = @($ast.FindAll({
        param($node)
        $node -is [Management.Automation.Language.StringConstantExpressionAst] -and
        $node.Value -match '^\s*(memory-benchmark|benchmark-suite)(\s|$)'
    }, $true))
    return $measured.Count -eq 0
}

$kernelProbeSource = Get-Content (Join-Path $PSScriptRoot 'test_hip_kernel_boundary.ps1') -Raw
$kernelVerbs = "[ValidateSet('dependency-check', 'compress', 'verify', 'extract')]"
Assert-NativeCi (Test-NativeKernelProbeContract $kernelProbeSource) 'kernel smoke permits ordinary operations only'
Assert-NativeCi (-not (Test-NativeKernelProbeContract $kernelProbeSource.Replace($kernelVerbs, ''))) 'missing command admission is rejected'
Assert-NativeCi (-not (Test-NativeKernelProbeContract $kernelProbeSource.Replace($kernelVerbs,
            "[ValidateSet('dependency-check', 'compress', 'verify', 'extract', 'memory-benchmark')]"))) 'measurement verb cannot enter kernel smoke'
Assert-NativeCi (-not (Test-NativeKernelProbeContract ($kernelProbeSource + [Environment]::NewLine +
            '& $cli ''memory-benchmark --force-cpu'''))) 'direct measurement cannot bypass probe admission'
Assert-NativeCi (Test-NativeKernelProbeContract ($kernelProbeSource + [Environment]::NewLine +
            '# memory-benchmark is forbidden here')) 'comments do not masquerade as executed commands'

# Native parsing is independent of the quoting implementation. Release shell
# storage even if managed allocation or conversion fails.
Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
namespace FlitzZip.Tests {
    public static class NativeArgumentOracle {
        [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
        [DllImport("shell32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        private static extern IntPtr CommandLineToArgvW(string commandLine, out int count);
        [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
        [DllImport("kernel32.dll")]
        private static extern IntPtr LocalFree(IntPtr block);
        public static string[] Parse(string commandLine) {
            int count;
            IntPtr block = CommandLineToArgvW(commandLine, out count);
            if (block == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());
            try {
                string[] result = new string[count];
                for (int index = 0; index < count; ++index)
                    result[index] = Marshal.PtrToStringUni(Marshal.ReadIntPtr(block, index * IntPtr.Size));
                return result;
            } finally { LocalFree(block); }
        }
    }
}
'@

# The unquoted control must lose identity on the same vectors that production
# quoting preserves. No product build or workload runs.
function Test-NativeArgumentRoundTrip {
    param([scriptblock]$Quote)
    $values = @('', 'simple', 'two words', ('tab' + [char]9 + 'value'), 'Q:\',
        'Q:\trailing path\', '"quoted"', 'slashes\\"quote', '\\server\share\',
        ('Unicode-' + [char]0x03BB + '-' + [char]0x6F22), 'Q:\backslashes\\')
    $arguments = @($values | ForEach-Object { & $Quote $_ })
    $parsed = [FlitzZip.Tests.NativeArgumentOracle]::Parse('probe.exe ' + ($arguments -join ' '))
    if ($parsed.Count -ne $values.Count + 1) { return $false }
    for ($index = 0; $index -lt $values.Count; ++$index) {
        if ($parsed[$index + 1] -cne $values[$index]) { return $false }
    }
    return $true
}
Assert-NativeCi (Test-NativeArgumentRoundTrip { param($value) ConvertTo-FlitzZipWindowsArgument -Value $value }) 'native argument bytes survive shared quoting'
Assert-NativeCi (-not (Test-NativeArgumentRoundTrip { param($value) $value })) 'unquoted control loses argument identity'
$nullArgumentRejected = $false
try { $null = ConvertTo-FlitzZipWindowsArgument -Value ('left' + [char]0 + 'right') }
catch {
    if ($_.Exception.Message -notlike '*null character*') { throw }
    $nullArgumentRejected = $true
}
Assert-NativeCi $nullArgumentRejected 'embedded null is rejected before command creation'

$script:NativeCiWorkflowRules = @{}


# Purpose: Verify the actual Windows unfiltered push/ordinary PR path list separately from other shared aliases.
# Inputs: Fixed workflow identity and source text. Outputs: The exact ordered path-list match or a typed refusal.
function Get-NativeCiWorkflowPathFilter {
    param([string]$Workflow, [string]$Text)
    if ($Workflow -ceq 'windows-ci') {
        $filter = [regex]::Match($Text, '(?m)^  push:\r?\n  pull_request:\r?\n    paths:\r?\n(?<paths>(?:      - [^\r\n]+\r?\n)+)')
        Assert-NativeCi ($filter.Success -and -not $Text.Contains('&native-inputs') -and
            -not $Text.Contains('*native-inputs')) 'Windows push is unfiltered and PR retains the exact affected path roster without an unused anchor'
    } else {
        $filter = [regex]::Match($Text, '(?m)^    paths: &(?<anchor>[\w-]+)\r?\n(?<paths>(?:      - [^\r\n]+\r?\n)+)')
        Assert-NativeCi $filter.Success "owned affected PR path filter: $Workflow"
        Assert-NativeCi ($Text.Contains("    paths: *$($filter.Groups['anchor'].Value)")) "shared event path filter: $Workflow"
    }
    return $filter
}

$nativePrFixture = "  push:`n  pull_request:`n    paths:`n      - src/**`n      - '!src/dev/**'`n"
foreach ($newLine in @("`n", "`r`n")) {
    $fixture = $nativePrFixture.Replace("`n", $newLine)
    $found = Get-NativeCiWorkflowPathFilter windows-ci $fixture
    Assert-NativeCi ($found.Groups['paths'].Value -ceq ("      - src/**" + $newLine + "      - '!src/dev/**'" + $newLine)) 'ordinary Windows PR path list keeps exact order and exclusions'
}
foreach ($invalid in @(
    $nativePrFixture.Replace('    paths:', '    paths: &native-inputs'),
    $nativePrFixture.Replace('    paths:', '    paths: *native-inputs'),
    $nativePrFixture.Replace("  push:`n", "  push:`n    paths:`n      - src/**`n"),
    $nativePrFixture.Replace("      - src/**`n      - '!src/dev/**'`n", ''),
    ($nativePrFixture + "# Unexpected alias *native-inputs`n")
)) {
    $refused = $false
    try { $null = Get-NativeCiWorkflowPathFilter windows-ci $invalid }
    catch {
        if ($_.Exception.Message -cne 'Native CI contract failed: Windows push is unfiltered and PR retains the exact affected path roster without an unused anchor') { throw }
        $refused = $true
    }
    Assert-NativeCi $refused 'invalid Windows push/PR path-list fixture refused'
}

$sharedFilterFixture = "  push:`n    paths: &shared-inputs`n      - src/**`n  pull_request:`n    paths: *shared-inputs`n"
$sharedFound = Get-NativeCiWorkflowPathFilter rocm-qualification $sharedFilterFixture
Assert-NativeCi ($sharedFound.Groups['anchor'].Value -ceq 'shared-inputs' -and
    $sharedFound.Groups['paths'].Value -ceq "      - src/**`n") 'other workflow retains shared push/PR alias path list'
$sharedRefused = $false
try { $null = Get-NativeCiWorkflowPathFilter rocm-qualification ($sharedFilterFixture.Replace('*shared-inputs', '*foreign-inputs')) }
catch {
    if ($_.Exception.Message -cne 'Native CI contract failed: shared event path filter: rocm-qualification') { throw }
    $sharedRefused = $true
}
Assert-NativeCi $sharedRefused 'other workflow still rejects a missing matching alias'

# Purpose: Apply the actual owned affected PR filters, including ordered exclusions.
# Inputs: Workflow and Path are checkout-relative fixtures with literal/star path syntax.
# Outputs: Returns affected filter admission; Windows main push coverage has its own unconditional route.
function Test-NativeCiWorkflowPath {
    param([string]$Workflow, [string]$Path)
    # Freeze the owned rules once per test invocation, including the alias proof.
    if (-not $script:NativeCiWorkflowRules.ContainsKey($Workflow)) {
        $root = Split-Path -Parent $PSScriptRoot
        $text = Get-Content -LiteralPath (Join-Path $root ".github/workflows/$Workflow.yml") -Raw
        $filter = Get-NativeCiWorkflowPathFilter $Workflow $text
        $script:NativeCiWorkflowRules[$Workflow] = @(
            foreach ($line in ($filter.Groups['paths'].Value -split '\r?\n')) {
                if (-not $line) { continue }
                $glob = $line.Substring(8).Trim("'")
                $negative = $glob.StartsWith('!')
                if ($negative) { $glob = $glob.Substring(1) }
                Assert-NativeCi ($glob -notmatch '[!\[\]?]') "unsupported fixture path syntax: $Workflow"
                $pattern = [regex]::Escape($glob).Replace('\*\*', 'DOUBLE_STAR').Replace('\*', '[^/]*').Replace('DOUBLE_STAR', '.*')
                [pscustomobject]@{ pattern = "^$pattern`$"; negative = $negative }
            }
        )
    }
    $admitted = $false
    foreach ($rule in $script:NativeCiWorkflowRules[$Workflow]) {
        if ($Path -cmatch $rule.pattern) { $admitted = -not $rule.negative }
    }
    return $admitted
}

foreach ($path in @('src/gpu/hip_codec.hip.cpp', 'src/gpu/hip_codec_static_prefix.hip.cpp',
        'src/gpu/hip_codec_adaptive_prefix.hip.cpp', 'src/gpu/hip_dictionary_matcher.hip.cpp',
        'src/gpu/hip_sparse_pattern.hip.cpp', 'src/gpu/hip_rans.hip.cpp')) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path, 'docs/design.md')
    Assert-NativeCi (-not $selection.windows -and $selection.rocm) "HIP implementation requires actual HIP compilation: $path"
}
foreach ($path in @('CMakeLists.txt', 'cmake/ResolveHipArchitecture.cmake', 'src/core/checksum.hpp',
        'src/gpu/hip_device.cpp', 'src/gpu/hip_codec_support.hpp', 'tools/build.ps1',
        'tools/rocm-sdk-lock.json', 'tools/cmake-toolchain.sha256', 'tools/compile_hip_object.ps1', 'tools/native_build_receipt.py',
        'third_party/lzma_sdk/CpuArch.c', 'tests/cpp/test_zip_compat.cpp',
        'tests/cmake/runtime_identity/CMakeLists.txt', 'tests/zstd/RawBlockProbe.cmake')) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi ($selection.windows -and $selection.rocm) "shared/native ABI inputs retain both builds: $path"
}
foreach ($path in @('src/core/checksum.cpp', 'src/app/main_window_controls.cpp',
        'tools/gui_smoke.ps1', 'resources/brand/fixture.svg', 'LICENSE', 'LICENSES/AGPL-3.0-historical-root.txt')) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi ($selection.windows -and -not $selection.rocm) "CPU mechanisms avoid unrelated SDK provisioning: $path"
}
foreach ($path in @('docs/design.md', 'resources/design/fixture.svg', 'tools/native_ci.ps1')) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $selection.windows -and -not $selection.rocm) "tool/docs contracts do not require product builds: $path"
}
foreach ($path in @('tools/native_test_selection.ps1', 'tools/test.ps1')) {
    $absenceSelection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $absenceSelection.windows -and $absenceSelection.rocm) "HIP absence inputs retain their real no-device consumer: $path"
}
$mixed = Get-FlitzZipHostedWorkflowSelection -Paths @('src/gpu/hip_codec.hip.cpp', 'src/core/checksum.cpp')
Assert-NativeCi ($mixed.windows -and $mixed.rocm) 'mixed CPU/HIP batches retain both compile boundaries'
$root = Split-Path -Parent $PSScriptRoot
$tracked = @(& git -C $root -c core.quotepath=false ls-files --)
Assert-NativeCi ($LASTEXITCODE -eq 0 -and $tracked.Count -gt 0) 'complete tracked path inventory is required'
foreach ($legalPath in @('LICENSE', 'LICENSING.md', 'LICENSES/Flitz-Noncommercial-1.0.txt',
        'LICENSES/AGPL-3.0.txt', 'LICENSES/AGPL-3.0-historical-root.txt')) {
    Assert-NativeCi ($legalPath -cin $tracked) "current tracked legal path is missing: $legalPath"
    $legalScope = Get-FlitzZipVerificationScope -ChangedPath @($legalPath)
    Assert-NativeCi (-not $legalScope.requiresClassificationReview) "initial native scope must classify actual legal path: $legalPath"
    $legalSelection = Get-FlitzZipHostedWorkflowSelection -Paths @($legalPath)
    $compiled = $legalPath -cin @('LICENSE', 'LICENSES/AGPL-3.0-historical-root.txt')
    Assert-NativeCi ($legalSelection.windows -eq $compiled -and -not $legalSelection.rocm) "legal path native build scope differs: $legalPath"
}
# Fixed real-workload source inputs select a Release CPU producer only.
$leanInput = @('tools/ci/flitzzip_lean_real_workload_hosted.ps1',
    'tools/ci/flitzzip_lean_real_workload_fixture.py', 'tools/ci/flitzzip_lean_real_workload_manifest.json')
foreach ($path in $leanInput) {
    $selected = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi ($selected.windows -and -not $selected.rocm -and
        (Test-NativeCiWorkflowPath windows-ci $path) -and -not (Test-NativeCiWorkflowPath rocm-qualification $path)) `
        "real workload input retains exact CPU trigger: $path"
    $release = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Release
    Assert-NativeCi ($release.build -and $release.leanWorkload -and -not $release.coverage -and
        $release.testMode -eq 'none' -and -not $release.formatMatrix -and -not $release.gpuExecutionQualified) `
        "real workload uses its one Release CPU producer: $path"
    foreach ($configuration in @('Debug', 'RelWithDebInfo')) {
        $other = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration $configuration
        Assert-NativeCi (-not $other.build -and -not $other.leanWorkload -and -not $other.coverage) `
            "real workload does not create another configuration: $path"
    }
}
foreach ($path in @('Tools/ci/flitzzip_lean_real_workload_hosted.ps1',
        'tools/ci/flitzzip_lean_real_workload_hosted.ps1.bak',
        'tools/ci/flitzzip_lean_real_workload_other.py',
        ('tools/ci/flitzzip_lean_real_workload_hosted' + [char]0x00AD + '.ps1'))) {
    $near = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $near.windows -and -not $near.rocm -and
        -not (Test-NativeCiWorkflowPath windows-ci $path)) "no neighbouring workload route: $path"
}
Assert-NativeCi ((Get-FlitzZipHostedNativePlan -Paths @('src/zip/zip_adapter.cpp') -Configuration Release).leanWorkload) `
    'affected actual format matrix retains CPU real-workload verification'
Assert-NativeCi (-not (Get-FlitzZipHostedNativePlan -Paths @('src/zip/zip_adapter.cpp') -Configuration Debug).leanWorkload) `
    'Debug product tests retain their existing coverage without duplicate workload'
$leanProfile = & py -3 -B (Join-Path $PSScriptRoot 'ci/flitzzip_lean_real_workload_fixture.py') host-profile-test
Assert-NativeCi ($LASTEXITCODE -eq 0 -and $leanProfile -ceq
    'ZIP_LEAN_HOSTED_PROFILE_R1 cases=17 pass=1 refused=16 native=NO') 'fixed host path and authority controls remain pure'
# T2 remains fixture/pure-only by default; no hosted native producer or product action.
$t2Source = 'tools/ci/flitzzip_lean_t2_workload_fixture.py'
$t2Test = 'tools/test_native_ci.ps1'
foreach ($path in @($t2Source, 'Tools/ci/flitzzip_lean_t2_workload_fixture.py',
        "$t2Source.bak", 'tools/ci/flitzzip_lean_t2_workload_other.py',
        ('tools/ci/flitzzip_lean_t2_workload_fixture' + [char]0x00AD + '.py'), $t2Test)) {
    $selected = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $selected.windows -and -not $selected.rocm -and
        -not (Test-NativeCiWorkflowPath windows-ci $path) -and
        -not (Test-NativeCiWorkflowPath rocm-qualification $path)) "T2 fixture-only source never selects native workflows: $path"
    foreach ($configuration in @('Debug', 'Release', 'RelWithDebInfo')) {
        $other = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration $configuration
        Assert-NativeCi (-not $other.build -and -not $other.leanWorkload -and -not $other.coverage -and
            $other.testMode -eq 'none' -and -not $other.formatMatrix -and -not $other.gpuExecutionQualified) `
            "T2 fixture-only source never creates a native producer or consumer: $path"
    }
}
$componentWorkflow = Get-Content -LiteralPath (Join-Path $root '.github/workflows/component-contracts.yml') -Raw
Assert-NativeCi ([regex]::Matches($componentWorkflow, '(?m)^      - tools/\*\*\r?$').Count -eq 1 -and
    $componentWorkflow.Contains('    paths: &contract-inputs') -and $componentWorkflow.Contains('    paths: *contract-inputs')) `
    'owned component tool filter includes exact T2 source and existing pure test'
foreach ($path in @($t2Source, $t2Test)) {
    $policy = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-NativeCi (@($policy.requiredLocalCommands | Where-Object { $_.id -ceq 'native-ci-contracts' }).Count -eq 1 -and
        $policy.postPushWorkflows -ccontains 'component-contracts' -and
        $policy.postPushWorkflows -cnotcontains 'windows-ci' -and $policy.postPushWorkflows -cnotcontains 'rocm-qualification') `
        "T2 exact owned paths select only the existing pure native CI contract, never a native workflow: $path"
}
$t2Profile = @(& py -3 -B (Join-Path $PSScriptRoot 'ci/flitzzip_lean_t2_workload_fixture.py') profile-test)
$t2Expected = ('ZIP_T2_PURE PASS files=100000 dirs=1100 bytes=80370000 wireBytes=8861700 ' +
    'charge=9 host=13 writeClose=8 writes=NO archive=NO native=NO raw=NO')
Assert-NativeCi ($LASTEXITCODE -eq 0 -and $t2Profile.Count -eq 1 -and $t2Profile[0] -is [string] -and
    [StringComparer]::Ordinal.Equals($t2Profile[0], $t2Expected)) 'T2 exact formula and authority profile remains pure'
# The independent final Study repeat helper remains profile-only in ordinary component contracts.
$studySource = 'tools/ci/flitzzip_lean_study_final_repeat.py'
$studyTest = 'tools/test_native_ci.ps1'
foreach ($path in @($studySource, 'Tools/ci/flitzzip_lean_study_final_repeat.py',
        "$studySource.bak", 'tools/ci/flitzzip_lean_study_final_other.py',
        ('tools/ci/flitzzip_lean_study_final_repeat' + [char]0x00AD + '.py'), $studyTest)) {
    $selected = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $selected.windows -and -not $selected.rocm -and
        -not (Test-NativeCiWorkflowPath windows-ci $path) -and
        -not (Test-NativeCiWorkflowPath rocm-qualification $path)) "Study source never selects native workflows: $path"
    foreach ($configuration in @('Debug', 'Release', 'RelWithDebInfo')) {
        $other = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration $configuration
        Assert-NativeCi (-not $other.build -and -not $other.leanWorkload -and -not $other.coverage -and
            $other.testMode -eq 'none' -and -not $other.formatMatrix -and -not $other.gpuExecutionQualified) `
            "Study source never creates a native producer or consumer: $path"
    }
}
Assert-NativeCi ([regex]::Matches($componentWorkflow, '(?m)^      - tools/\*\*\r?$').Count -eq 1 -and
    $componentWorkflow.Contains('    paths: &contract-inputs') -and $componentWorkflow.Contains('    paths: *contract-inputs')) `
    'owned component tool filter includes exact Study source and existing pure test'
foreach ($path in @($studySource, $studyTest)) {
    $policy = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-NativeCi (@($policy.requiredLocalCommands | Where-Object { $_.id -ceq 'native-ci-contracts' }).Count -eq 1 -and
        $policy.postPushWorkflows -ccontains 'component-contracts' -and
        $policy.postPushWorkflows -cnotcontains 'windows-ci' -and $policy.postPushWorkflows -cnotcontains 'rocm-qualification') `
        "Study exact owned paths select only the existing pure native CI contract, never a native workflow: $path"
}
$studyProfile = @(& py -3 -B (Join-Path $PSScriptRoot 'ci/flitzzip_lean_study_final_repeat.py') profile-test)
$studyExpected = ('ZIP_LEAN_STUDY_REPEAT_PURE_R1 roster=11 rosterPass=2 rosterRefused=9 pair=11 pairPass=1 ' +
    'pairRefused=10 manifest=6 manifestPass=1 manifestRefused=5 files=NO native=NO raw=NO')
Assert-NativeCi ($LASTEXITCODE -eq 0 -and $studyProfile.Count -eq 1 -and $studyProfile[0] -is [string] -and
    [StringComparer]::Ordinal.Equals($studyProfile[0], $studyExpected)) 'Study final repeat controls remain pure'
# The original Compact17 fixture helper remains profile-only in ordinary component contracts.
$compactSource = 'tools/ci/flitzzip_compact17_archive_fixture.py'
$compactTest = 'tools/test_native_ci.ps1'
foreach ($path in @($compactSource, 'Tools/ci/flitzzip_compact17_archive_fixture.py',
        "$compactSource.bak", 'tools/ci/flitzzip_compact17_archive_other.py',
        ('tools/ci/flitzzip_compact17_archive_fixture' + [char]0x00AD + '.py'), $compactTest)) {
    $selected = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $selected.windows -and -not $selected.rocm -and
        -not (Test-NativeCiWorkflowPath windows-ci $path) -and
        -not (Test-NativeCiWorkflowPath rocm-qualification $path)) "Compact17 source never selects native workflows: $path"
    foreach ($configuration in @('Debug', 'Release', 'RelWithDebInfo')) {
        $other = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration $configuration
        Assert-NativeCi (-not $other.build -and -not $other.leanWorkload -and -not $other.coverage -and
            $other.testMode -eq 'none' -and -not $other.formatMatrix -and -not $other.gpuExecutionQualified) `
            "Compact17 source never creates a native producer or consumer: $path"
    }
}
Assert-NativeCi ([regex]::Matches($componentWorkflow, '(?m)^      - tools/\*\*\r?$').Count -eq 1 -and
    $componentWorkflow.Contains('    paths: &contract-inputs') -and $componentWorkflow.Contains('    paths: *contract-inputs')) `
    'owned component tool filter includes exact Compact17 source and existing pure test'
foreach ($path in @($compactSource, $compactTest)) {
    $policy = Get-FlitzZipVerificationPlan -ChangedPath @($path) -Checkpoint intermediate
    Assert-NativeCi (@($policy.requiredLocalCommands | Where-Object { $_.id -ceq 'native-ci-contracts' }).Count -eq 1 -and
        $policy.postPushWorkflows -ccontains 'component-contracts' -and
        $policy.postPushWorkflows -cnotcontains 'windows-ci' -and $policy.postPushWorkflows -cnotcontains 'rocm-qualification') `
        "Compact17 exact owned paths select only the existing pure native CI contract, never a native workflow: $path"
}
$compactProfile = @(& py -3 -B (Join-Path $PSScriptRoot 'ci/flitzzip_compact17_archive_fixture.py') profile-test)
$compactExpected = ('ZIP_COMPACT17_FIXTURE_PURE PASS frames=7 archives=31 wire=95045 members=98 targets=47 files=305 restored=5349 ' +
    'codec=NO native=NO io=NO')
Assert-NativeCi ($LASTEXITCODE -eq 0 -and $compactProfile.Count -eq 1 -and $compactProfile[0] -is [string] -and
    [StringComparer]::Ordinal.Equals($compactProfile[0], $compactExpected)) 'Compact17 exact fixture controls remain pure'
$missingInputs = @()
foreach ($workflow in @('windows-ci', 'rocm-qualification')) {
    $notTriggered = @($tracked | Where-Object { -not (Test-NativeCiWorkflowPath $workflow $_) })
    if ($notTriggered.Count -eq 0) { continue }
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths $notTriggered
    $property = if ($workflow -eq 'windows-ci') { 'windows' } else { 'rocm' }
    if ($selection.$property) {
        $orphans = @($notTriggered | Where-Object {
            (Get-FlitzZipHostedWorkflowSelection -Paths @($_)).$property
        })
        $missingInputs += "${workflow}: $($orphans -join ', ')"
    }
}
Assert-NativeCi ($missingInputs.Count -eq 0) "required native inputs must trigger their owned workflows: $($missingInputs -join '; ')"
Push-Location $root
try {
    $collectorInputsJson = & py -3 -c 'import json; from tools.native_coverage import SCENARIO_INPUTS; print(json.dumps(SCENARIO_INPUTS))'
    Assert-NativeCi ($LASTEXITCODE -eq 0) 'collector input discovery must remain an offline import'
    $collectorInputs = $collectorInputsJson | ConvertFrom-Json
} finally {
    Pop-Location
}
foreach ($path in $collectorInputs) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi $selection.windows "every frozen host collector input requires its CPU measurement consumer: $path"
    Assert-NativeCi (Test-NativeCiWorkflowPath windows-ci $path) "collector input must trigger the actual workflow: $path"
    $coveragePlan = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Debug
    Assert-NativeCi ($coveragePlan.build -and $coveragePlan.coverage) "collector input must select hosted coverage and its build: $path"
    # The JSON decoder is shared with the native build receipt and provenance.
    $sharedBuildInput = $path -ceq 'tools/json_input.py'
    Assert-NativeCi ($selection.rocm -eq $sharedBuildInput) "only the shared build input also selects SDK compilation: $path"
}
foreach ($path in @('tools/release_metadata.py', 'tools/test_release_metadata.py')) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi (-not $selection.windows -and -not $selection.rocm) "release metadata is consumed by release orchestration, not native compilation: $path"
}
$cmake = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
$hipSources = @([regex]::Matches($cmake, 'src/gpu/[\w_]+\.hip\.cpp') | ForEach-Object Value | Sort-Object -Unique)
Assert-NativeCi ($hipSources.Count -gt 0) 'CMake must expose HIP translation unit inputs'
$paths = @($hipSources) + @('src/core/checksum.cpp', 'src/core/checksum.hpp', 'src/gpu/hip_codec_support.hpp',
    'src/gpu/nested/future.hip.cpp', 'tests/cpp/test_zip_compat.cpp', 'CMakeLists.txt',
    'tools/compile_hip_object.ps1', 'tools/process_environment.ps1', 'tools/build.ps1',
    'tools/native_build_provenance.py', 'tools/native_build_receipt.py', 'tools/bootstrap_rocm_sdk.py',
    'tools/rocm-sdk-lock.json', 'tools/native_ci.ps1', 'tools/gui_smoke.ps1', 'resources/design/fixture.svg',
    'docs/design.md', '.github/workflows/windows-ci.yml', '.github/workflows/rocm-qualification.yml',
    'tools/native_coverage.py', 'tools/native_coverage_report.py', 'tools/native-coverage-toolchain.json',
    'tools/test_native_coverage.py', 'tools/release_metadata.py', 'tools/test_release_metadata.py',
    'mcp/test_flitzzip_mcp.py', 'include/flitz/commerce/store_entitlement_gate.hpp',
    'include/flitz/commerce/store_feature_policy.hpp', 'include/flitz/commerce/store_provider_owner_model.hpp',
    'tests/store_entitlement_gate_tests.cpp', 'tests/store_feature_policy_tests.cpp',
    'tests/store_provider_owner_model_tests.cpp', 'tests/commerce/CMakeLists.txt',
    'include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
    'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp') + $collectorInputs
foreach ($path in $paths) {
    $selection = Get-FlitzZipHostedWorkflowSelection -Paths @($path)
    Assert-NativeCi ((Test-NativeCiWorkflowPath windows-ci $path) -eq $selection.windows) "CPU planner/filter parity: $path"
    Assert-NativeCi ((Test-NativeCiWorkflowPath rocm-qualification $path) -eq $selection.rocm) "HIP planner/filter parity: $path"
}
foreach ($case in @(
    @{ path = 'tests/cpp/test_dictionary_block.cpp'; build = $true; mode = 'component'; matrix = $false },
    @{ path = 'tests/cpp/test_sparse_pattern_block.cpp'; build = $true; mode = 'component'; matrix = $false },
    @{ path = 'tests/cpp/test_zip_compat.cpp'; build = $true; mode = 'component'; matrix = $false },
    @{ path = 'include/flitz/commerce/store_entitlement_gate.hpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'tests/store_entitlement_gate_tests.cpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'include/flitz/commerce/store_feature_policy.hpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'include/flitz/commerce/store_provider_owner_model.hpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'tests/store_feature_policy_tests.cpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'tests/store_provider_owner_model_tests.cpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'tests/commerce/CMakeLists.txt'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'include/flitz/commerce/store_entitlement_adapter_r0.hpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'tests/store_entitlement_adapter_r0_tests.cpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'include/flitz/commerce/store_product_operation_policy_r0.hpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'tests/store_product_operation_policy_r0_tests.cpp'; build = $true; mode = 'full'; matrix = $false },
    @{ path = 'src/zip/zip_adapter.cpp'; build = $true; mode = 'full'; matrix = $true },
    @{ path = 'tests/cpp/test_main.cpp'; build = $true; mode = 'none'; matrix = $false },
    @{ path = '.github/workflows/windows-ci.yml'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'tools/native_coverage.py'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'tools/native_coverage_report.py'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'tools/native-coverage-toolchain.json'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'tools/test_native_coverage.py'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'fuzz/flitzzip.dict'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'fuzz/flitzzip_ar_fuzzer.options'; build = $false; mode = 'none'; matrix = $false },
    @{ path = '.clusterfuzzlite/local_smoke.sh'; build = $false; mode = 'none'; matrix = $false },
    @{ path = 'docs/design.md'; build = $false; mode = 'none'; matrix = $false }
)) {
    $plan = Get-FlitzZipHostedNativePlan -Paths @($case.path)
    Assert-NativeCi ($plan.build -eq $case.build -and $plan.testMode -eq $case.mode -and
        $plan.formatMatrix -eq $case.matrix -and -not $plan.gpuExecutionQualified) "canonical native projection: $($case.path)"
    Assert-NativeCi (-not $plan.coverage) "Release lane does not duplicate symbols-based coverage: $($case.path)"
    Assert-NativeCi ($plan.build -or ($plan.testMode -eq 'none' -and -not $plan.formatMatrix)) `
        "native consumers must retain their build producer: $($case.path)"
}
foreach ($path in @('fuzz/flitzzip.dict', 'fuzz/flitzzip_ar_fuzzer.options', '.clusterfuzzlite/local_smoke.sh')) {
    $fuzz = Get-FlitzZipVerificationPlan -ChangedPath @($path)
    $ids = @($fuzz.requiredLocalCommands | ForEach-Object id)
    Assert-NativeCi ('short-fuzz-smoke' -in $ids -and 'security-scan' -in $ids) `
        "fuzz-only work keeps its real sanitizer and security consumers: $path"
}
$mixedFuzz = Get-FlitzZipHostedNativePlan -Paths @('fuzz/flitzzip.dict', 'src/ar/ar_adapter.cpp')
Assert-NativeCi ($mixedFuzz.build -and $mixedFuzz.testMode -eq 'full' -and $mixedFuzz.formatMatrix) `
    'mixed parser and fuzz inputs retain product compilation, tests and interoperability'
# Compact index codec is a product parser boundary, not just generic native input.
foreach ($codecPath in @('src/core/archive_index_codec.cpp', 'src/core/archive_index_codec.hpp')) {
    $codecScope = Get-FlitzZipVerificationScope -ChangedPath @($codecPath)
    Assert-NativeCi (
        $codecScope.touchesArchiveParser -and $codecScope.touchesSecurityBoundary -and
        $codecScope.touchesProductionSource -and -not $codecScope.requiresClassificationReview
    ) "compact index codec retains its parser and security boundary: $codecPath"
    $codecPlan = Get-FlitzZipVerificationPlan -ChangedPath @($codecPath) -Checkpoint intermediate
    $codecIds = @($codecPlan.requiredLocalCommands | ForEach-Object id)
    foreach ($requiredId in @('release-build', 'unit-tests', 'compatibility-interop-smoke',
            'format-matrix-smoke', 'short-fuzz-smoke', 'security-scan')) {
        Assert-NativeCi (@($codecIds | Where-Object { $_ -ceq $requiredId }).Count -eq 1) "compact index exact consumer: $codecPath $requiredId"
    }
    $codecWorkflow = Get-FlitzZipHostedWorkflowSelection -Paths @($codecPath)
    $codecHeader = $codecPath -ceq 'src/core/archive_index_codec.hpp'
    Assert-NativeCi (
        $codecWorkflow.windows -and ($codecWorkflow.rocm -eq $codecHeader) -and
        (Test-NativeCiWorkflowPath windows-ci $codecPath) -and
        ((Test-NativeCiWorkflowPath rocm-qualification $codecPath) -eq $codecHeader) -and
        (Test-NativeCiWorkflowPath cpu-package-validation $codecPath)
    ) "compact index codec keeps existing workflow path filters: $codecPath"
    $codecRelease = Get-FlitzZipHostedNativePlan -Paths @($codecPath) -Configuration Release
    Assert-NativeCi (
        $codecRelease.build -and $codecRelease.testMode -ceq 'full' -and
        $codecRelease.formatMatrix -and $codecRelease.securityPolicy -and $codecRelease.leanWorkload -and
        -not $codecRelease.coverage -and -not $codecRelease.gpuExecutionQualified
    ) "compact index codec keeps full Release tests and its affected format/real-file route: $codecPath"
    $codecDebug = Get-FlitzZipHostedNativePlan -Paths @($codecPath) -Configuration Debug
    Assert-NativeCi (
        $codecDebug.build -and $codecDebug.testMode -ceq 'full' -and
        $codecDebug.formatMatrix -and $codecDebug.securityPolicy -and $codecDebug.coverage -and
        -not $codecDebug.leanWorkload -and -not $codecDebug.gpuExecutionQualified
    ) "compact index codec keeps full Debug coverage without duplicate workload: $codecPath"
}
foreach ($codecNear in @('src/core/archive_index_codec_extra.cpp', 'src/core/archive_index_codec.cpp.bak',
        'src/core/archive_index_codec.hpp.bak', 'src/core/Archive_index_codec.cpp')) {
    $codecNearScope = Get-FlitzZipVerificationScope -ChangedPath @($codecNear)
    $codecNearPlan = Get-FlitzZipVerificationPlan -ChangedPath @($codecNear) -Checkpoint intermediate
    $codecNearIds = @($codecNearPlan.requiredLocalCommands | ForEach-Object id)
    Assert-NativeCi (
        -not $codecNearScope.touchesArchiveParser -and -not $codecNearScope.touchesSecurityBoundary -and
        'compatibility-interop-smoke' -notin $codecNearIds -and 'format-matrix-smoke' -notin $codecNearIds -and
        'short-fuzz-smoke' -notin $codecNearIds -and 'security-scan' -notin $codecNearIds
    ) "no newly broadened parser route for a neighbouring path: $codecNear"
}
$orphanRejected = & (Get-Module flitzzip_verification) {
    # Purpose: Supply an invalid consumer-only plan to the actual hosted projection.
    # Inputs: The actual README-only, non-full intermediate projection. Outputs: An invalid matrix-only plan.
    function Get-FlitzZipVerificationPlan {
        param([string[]]$ChangedPath, [switch]$SuspectGlobalBug, [string]$Checkpoint)
        if ($ChangedPath.Count -ne 1 -or $ChangedPath[0] -ne 'README.md' -or
            $SuspectGlobalBug.IsPresent -or $Checkpoint -ne 'intermediate') {
            throw 'Unexpected orphan-plan fixture context.'
        }
        [pscustomobject]@{ requiredLocalCommands = @([pscustomobject]@{ id = 'format-matrix-smoke' }) }
    }
    foreach ($force in @($false, $true)) {
        $configuration = if ($force) { 'Debug' } else { 'Release' }
        $refused = $false
        try {
            [void](Get-FlitzZipHostedNativePlan -Paths @('README.md') -Configuration $configuration -RequireCurrentNativeCoverage:$force)
        } catch {
            $refused = $_.Exception.Message -ceq 'Hosted native consumers require their build producer.'
        }
        if (-not $refused) { return $false }
    }
    return $true
}
Assert-NativeCi $orphanRejected 'current-main coverage cannot mask an invalid original consumer-only plan'
foreach ($path in (@('.github/workflows/windows-ci.yml', '.github/codecov.yml') + $collectorInputs)) {
    $collector = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Debug
    Assert-NativeCi ($collector.build -and $collector.coverage -and $collector.testMode -eq 'none' -and
        -not $collector.formatMatrix) "collector or integration changes require one real hosted measurement: $path"
    foreach ($configuration in @('Release', 'RelWithDebInfo')) {
        $optimized = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration $configuration
        Assert-NativeCi (-not $optimized.coverage) 'optimized builds must not publish distorted line coverage'
    }
}
# Every canonical Debug main coverage admission must preserve original affected
# consumer selection, including QA/docs and HIP-only cases.
foreach ($path in @('docs/design.md', 'tools/ci/flitz_workflow_size_guard.py', 'src/gpu/hip_codec.hip.cpp',
        'tests/cpp/test_dictionary_block.cpp', 'src/zip/zip_adapter.cpp')) {
    $ordinary = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Debug
    $fresh = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Debug -RequireCurrentNativeCoverage
    Assert-NativeCi ($fresh.build -and $fresh.coverage -and -not $fresh.gpuExecutionQualified) "fresh Debug collector required: $path"
    foreach ($field in @('testMode', 'testCommand', 'formatMatrix', 'leanWorkload', 'securityPolicy', 'configuration', 'gpuExecutionQualified')) {
        Assert-NativeCi ((ConvertTo-Json -InputObject $ordinary.$field -Depth 8 -Compress) -ceq
            (ConvertTo-Json -InputObject $fresh.$field -Depth 8 -Compress)) "affected consumer unchanged: $path/$field"
    }
}
foreach ($configuration in @('Release', 'RelWithDebInfo')) {
    $refused = $false
    try { Get-FlitzZipHostedNativePlan -Paths @('README.md') -Configuration $configuration -RequireCurrentNativeCoverage | Out-Null }
    catch { $refused = $_.Exception.Message -ceq 'Current-main native coverage is restricted to the Debug configuration.' }
    Assert-NativeCi $refused "optimized coverage authority refused: $configuration"
}
$full = Get-FlitzZipHostedNativePlan -Paths @('README.md') -Full
Assert-NativeCi ($full.build -and $full.testMode -eq 'full' -and $full.formatMatrix -and $full.securityPolicy) 'explicit broad/manual qualification remains complete'
foreach ($path in @('tests/cpp/test_dictionary_block.cpp', 'src/zip/zip_adapter.cpp')) {
    $symbols = Get-FlitzZipHostedNativePlan -Paths @($path) -Configuration Debug
    $position = [Array]::IndexOf($symbols.testCommand.arguments, '-Configuration')
    Assert-NativeCi ($symbols.configuration -eq 'Debug' -and
        $symbols.testCommand.arguments[$position + 1] -eq 'Debug' -and
        $symbols.testCommand.command.Contains('-Configuration Debug')) 'unoptimized coverage build and selected tests must agree'
}
$manual = Get-FlitzZipNativeCiEvent -EventName workflow_dispatch
Assert-NativeCi $manual.full 'manual dispatch is explicit broad qualification'
$initial = Get-FlitzZipNativeCiEvent -EventName push -PushBase ('0' * 40)
Assert-NativeCi ('CMakeLists.txt' -in $initial.paths -and -not $initial.full) 'initial pushes classify all tracked inputs'
$initialPlan = Get-FlitzZipHostedNativePlan -Paths $initial.paths
Assert-NativeCi ($initialPlan.build -and $initialPlan.testMode -eq 'full' -and
    $initialPlan.formatMatrix -and $initialPlan.securityPolicy) 'initial pushes must produce a complete executable plan for every tracked input'
$base = git rev-parse HEAD~1
if ($LASTEXITCODE -ne 0) { throw 'Event contract requires the checked-out comparison history.' }
$push = Get-FlitzZipNativeCiEvent -EventName push -PushBase $base
$pr = Get-FlitzZipNativeCiEvent -EventName pull_request -PullRequestBase $base
Assert-NativeCi (($push.paths -join '|') -eq ($pr.paths -join '|')) 'push/PR use the complete authoritative range'
$targetedManual = Get-FlitzZipNativeCiEvent -EventName workflow_dispatch -DispatchBase $base
Assert-NativeCi (-not $targetedManual.full -and ($targetedManual.paths -join '|') -eq ($push.paths -join '|')) 'reviewed manual ranges use the same canonical comparison without blanket qualification'
foreach ($invalid in @('', 'HEAD~1', 'invalid', ('0' * 40))) {
    $rejected = $false
    try { Get-FlitzZipNativeCiEvent -EventName pull_request -PullRequestBase $invalid | Out-Null } catch { $rejected = $true }
    Assert-NativeCi $rejected 'missing/malformed event bases must fail instead of testing a guessed range'
    if ($invalid) {
        $rejected = $false
        try { Get-FlitzZipNativeCiEvent -EventName workflow_dispatch -DispatchBase $invalid | Out-Null } catch { $rejected = $true }
        Assert-NativeCi $rejected 'manual ranges reject non-SHA and zero bases'
    }
}
$rejected = $false
try { Get-FlitzZipNativeCiEvent -EventName push -PushBase $base -DispatchBase $base | Out-Null } catch { $rejected = $true }
Assert-NativeCi $rejected 'manual comparison metadata cannot replace a push event base'
# Exercise the exact entrypoint's event/ref/repository/head gate without launching native work.
$envNames = @('GITHUB_EVENT_NAME', 'GITHUB_REF', 'GITHUB_REPOSITORY', 'GITHUB_SHA')
$savedEnv = @{}
foreach ($name in $envNames) { $savedEnv[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
try {
    $env:GITHUB_EVENT_NAME = 'push'; $env:GITHUB_REF = 'refs/heads/main'; $env:GITHUB_REPOSITORY = 'strmt7/FlitzZip'
    $head = @(& git rev-parse HEAD)
    Assert-NativeCi ($LASTEXITCODE -eq 0 -and $head.Count -eq 1 -and $head[0] -cmatch '\A[0-9a-f]{40}\z') 'exact current fixture head'
    $env:GITHUB_SHA = $head[0]
    $entry = Join-Path $PSScriptRoot 'ci_native_plan.ps1'
    $freshOutput = @(& $entry -EventName push -PushBase $base -Configuration Debug -RequireCurrentNativeCoverage)
    $freshPlan = $freshOutput[-1] | ConvertFrom-Json
    Assert-NativeCi ($freshPlan.native_build -and $freshPlan.native_coverage -and -not $freshPlan.gpu_execution_qualified) 'current event entrypoint selects full collector'
    foreach ($mismatch in @(
            @{ name = 'GITHUB_EVENT_NAME'; value = 'pull_request' },
            @{ name = 'GITHUB_REF'; value = 'refs/heads/not-main' },
            @{ name = 'GITHUB_REPOSITORY'; value = 'fixture/other' },
            @{ name = 'GITHUB_SHA'; value = 'not-a-commit' })) {
        $currentValue = [Environment]::GetEnvironmentVariable($mismatch.name, 'Process')
        [Environment]::SetEnvironmentVariable($mismatch.name, $mismatch.value, 'Process')
        $refused = $false
        try { & $entry -EventName push -PushBase $base -Configuration Debug -RequireCurrentNativeCoverage | Out-Null }
        catch { $refused = $_.Exception.Message -ceq 'Current-main native coverage requires the exact hosted main push and Debug configuration.' }
        finally { [Environment]::SetEnvironmentVariable($mismatch.name, $currentValue, 'Process') }
        Assert-NativeCi $refused "incorrect event authority refused: $($mismatch.name)"
    }
    $env:GITHUB_SHA = if ($head[0] -ceq ('0' * 40)) { '1' * 40 } else { '0' * 40 }
    $refused = $false
    try { & $entry -EventName push -PushBase $base -Configuration Debug -RequireCurrentNativeCoverage | Out-Null }
    catch { $refused = $_.Exception.Message -ceq 'Current-main native coverage requires the exact checked-out event commit.' }
    Assert-NativeCi $refused 'stale event head cannot earn current native coverage'
} finally {
    foreach ($name in $envNames) { [Environment]::SetEnvironmentVariable($name, $savedEnv[$name], 'Process') }
}
$workflow = Get-Content -LiteralPath (Join-Path $root '.github/workflows/windows-ci.yml') -Raw
Assert-NativeCi ($workflow -cmatch '(?m)^  push:\r?\n  pull_request:\r?\n    paths:\r?$' -and
    -not $workflow.Contains('&native-inputs') -and -not $workflow.Contains('*native-inputs') -and
    $workflow.Contains('if: ${{ toJSON(github.event.repository.private) == ''false'' }}') -and
    $workflow.Contains("matrix.coverage && github.event_name == 'push' && github.ref == 'refs/heads/main'") -and
    $workflow.Contains("github.repository == 'strmt7/FlitzZip' && toJSON(github.event.repository.private) == 'false'") -and
    [regex]::Matches($workflow, [regex]::Escape('-RequireCurrentNativeCoverage:($env:REQUIRE_CURRENT_NATIVE_COVERAGE -ceq ''true'')')).Count -eq 2) 'sole public main Debug authority is passed to plan and test'
foreach ($output in @('native_build', 'native_tests', 'native_coverage', 'format_matrix', 'policy_scan', 'lean_workload')) {
    Assert-NativeCi ($workflow.Contains("steps.native_plan.outputs.$output == 'true'")) "actual workflow honors $output admission"
}
Assert-NativeCi ($workflow.Contains('fetch-depth: 0')) 'the event base must be available'
Assert-NativeCi ($workflow.Contains('configuration: Debug') -and $workflow.Contains('configuration: Release') -and
    [regex]::Matches($workflow, '-Configuration \$env:FLITZZIP_CONFIGURATION').Count -eq 4 -and
    $workflow.Contains('--configuration $env:FLITZZIP_CONFIGURATION')) 'build, test, receipt and matrix use the selected configuration'
Assert-NativeCi ([regex]::Matches($workflow, 'DISPATCH_BASE: \$\{\{ inputs\.comparison_base \}\}').Count -eq 2 -and
    [regex]::Matches($workflow, '-DispatchBase \$env:DISPATCH_BASE').Count -eq 2) 'planning and execution share the reviewed manual base'
Assert-NativeCi ($workflow.Contains('tools/security_scan.ps1') -and $workflow.Contains("matrix.os == 'windows-2022'")) 'selected policy checks remain without duplicating compiler-independent scans'
Assert-NativeCi ($workflow.Contains("!(matrix.coverage && steps.native_plan.outputs.native_coverage == 'true')")) 'the matrix runs inside Debug coverage or standalone, never both'
Assert-NativeCi ($workflow.Contains('python -B -m tools.native_coverage_report') -and
    $workflow.Contains('python -B -m tools.native_coverage_report --verify-provider-unique-lines-v2') -and
    $workflow.Contains("steps.native_coverage_verify.outcome == 'success'") -and
    $workflow.Contains("steps.native_coverage_provider_verify.outcome == 'success'") -and
    ($workflow.IndexOf('- name: Measure native CPU coverage') -lt $workflow.IndexOf('- name: Verify native CPU coverage evidence')) -and
    ($workflow.IndexOf('- name: Verify native CPU coverage evidence') -lt $workflow.IndexOf('- name: Verify native CPU provider projection')) -and
    ($workflow.IndexOf('- name: Verify native CPU provider projection') -lt $workflow.IndexOf('- name: Upload measured coverage to Codecov')) -and
    $workflow.Contains('codecov/codecov-action@84b928902c8a96b3233d9019a0c1384c2a593d32') -and
    $workflow.Contains('files: out/coverage/native-unique-lines.lcov') -and
    $workflow.Contains('flags: native_cpu_unique_line_v2') -and $workflow.Contains('disable_file_fixes: true') -and
    -not $workflow.Contains('files: out/coverage/native.xml') -and
    -not [regex]::IsMatch($workflow, '(?m)^\s*flags:\s*native_cpu\s*$') -and
    $workflow.Contains('out/coverage/*.lcov')) 'actual native coverage verification and exact versioned canonical provider gate precede the sole line-only upload'
$hipWorkflow = Get-Content -LiteralPath (Join-Path $root '.github/workflows/rocm-qualification.yml') -Raw
Assert-NativeCi ($hipWorkflow.Contains('--require-hip') -and $hipWorkflow.Contains("inputs.runner || 'windows-2025-vs2026'")) 'automatic HIP compilation uses an explicit runner and actual required-HIP receipt'
Assert-NativeCi (Test-NativeCiCompleteCheckout $hipWorkflow) 'HIP correctness requires exact historical fixtures from a complete checkout'
foreach ($invalidCheckout in @(
        $hipWorkflow.Replace('          fetch-depth: 0', '          fetch-depth: 1'),
        $hipWorkflow.Replace('          fetch-depth: 0', '          fetch-tags: true'),
        ($hipWorkflow.Replace('          fetch-depth: 0', '          fetch-depth: 1') + "`n      - name: unrelated`n        run: |`n          fetch-depth: 0`n"),
        ($hipWorkflow + "`n      - name: Checkout`n        with:`n          fetch-depth: 0`n")
    )) {
    Assert-NativeCi (-not (Test-NativeCiCompleteCheckout $invalidCheckout)) 'shallow, missing, unrelated or ambiguous checkout metadata must fail'
}
$entry = Join-Path $PSScriptRoot 'ci_native_plan.ps1'
$rejected = $false
try { & $entry -ChangedPath 'tests/cpp/test_dictionary_block.cpp' -DispatchBase $base | Out-Null } catch { $rejected = $true }
Assert-NativeCi $rejected 'the real entry rejects ignored manual comparison metadata'
$fixtureRoot = Join-Path ([IO.Path]::GetTempPath()) ('flitzzip-native-ci-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $fixtureRoot | Out-Null
$outputPath = Join-Path $fixtureRoot 'outputs.txt'
try {
    $metadata = (& $entry -ChangedPath 'tests/cpp/test_dictionary_block.cpp' -GitHubOutput $outputPath | ConvertFrom-Json)
    Assert-NativeCi ($metadata.native_test_mode -eq 'component' -and -not $metadata.gpu_execution_qualified) 'real entry emits explicit CPU-only component metadata'
    $outputs = @(Get-Content -LiteralPath $outputPath)
    Assert-NativeCi (($outputs -join '|') -eq 'native_build=true|native_tests=true|native_coverage=false|format_matrix=false|policy_scan=false|lean_workload=false') 'actual GitHub output values are fixed booleans'
} finally {
    if (Test-Path -LiteralPath $outputPath) { Remove-Item -LiteralPath $outputPath }
    Remove-Item -LiteralPath $fixtureRoot
}
# Bind the production executor to a controlled command boundary; no product workload is launched.
. (Join-Path $PSScriptRoot 'native_ci.ps1')
$script:NativeCiCommands = [Collections.Generic.List[object]]::new()
$script:NativeCiFailure = $false

# Purpose: Observe the production hosted executor's exact command without running native code.
# Inputs: Command is its canonical descriptor; fixture state can fail the single command boundary.
# Outputs: Captures one invocation or throws the original controlled diagnostic.
function Invoke-FlitzZipVerificationCommand {
    param($Command)
    $script:NativeCiCommands.Add($Command)
    if ($script:NativeCiFailure) { throw 'Native CI controlled execution failure.' }
}

$component = Get-FlitzZipHostedNativePlan -Paths @('tests/cpp/test_dictionary_block.cpp')
$original = $component.testCommand.arguments -join '|'
Invoke-FlitzZipHostedNativeTest -Plan $component | Out-Null
Assert-NativeCi ($script:NativeCiCommands.Count -eq 1 -and
    '-CpuOnlyValidation' -in $script:NativeCiCommands[0].arguments -and
    ($component.testCommand.arguments -join '|') -eq $original) 'component execution explicitly labels CPU mode without mutating the plan'
$script:NativeCiCommands.Clear()
Invoke-FlitzZipHostedNativeTest -Plan $full | Out-Null
Assert-NativeCi ($script:NativeCiCommands.Count -eq 1 -and '-CpuOnlyValidation' -notin $script:NativeCiCommands[0].arguments) 'broad execution retains the existing driver once'
$script:NativeCiCommands.Clear()
Invoke-FlitzZipHostedNativeTest -Plan (Get-FlitzZipHostedNativePlan -Paths @('docs/design.md')) | Out-Null
Assert-NativeCi ($script:NativeCiCommands.Count -eq 0) 'no selected native mechanism launches no native command'
$script:NativeCiFailure = $true
$rejected = $false
try { Invoke-FlitzZipHostedNativeTest -Plan $component | Out-Null } catch { $rejected = $_.Exception.Message -eq 'Native CI controlled execution failure.' }
Assert-NativeCi ($rejected -and $script:NativeCiCommands.Count -eq 1) 'native command failure remains terminal and preserves its original cause'
Write-Output 'ZIP_CURRENT_MAIN_NATIVE_COVERAGE PASS pure_cases=5 optimized_refusals=2 orphan_refusals=2 exact_entry=1 authority_refusals=5 measured=NO provider=NO'
Write-Output 'Hosted native event, projection, trigger parity, conditional policy and qualification contracts passed.'
