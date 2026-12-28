# Purpose: Run affected offline development contracts through the canonical planner.
# Inputs: Explicit paths or a Git comparison range; PlanOnly requests portable command metadata.
# Outputs: Executes selected contracts or emits their JSON array; never builds or measures the product.
param(
    [string]$BaseRef = '',
    [string]$HeadRef = 'HEAD',
    [string[]]$ChangedPath = @(),
    [switch]$InitialPush,
    [switch]$FullContracts,
    [switch]$HostedEvent,
    [string]$EventName = '',
    [string]$PushBase = '',
    [string]$PushForced = '',
    [string]$PrBase = '',
    [string]$PushRef = '',
    [string]$DefaultBranch = '',
    [switch]$PlanOnly,
    [switch]$HostedInstallerAuthoringSplit,
    [string]$GitHubOutput = ''
)

$ErrorActionPreference = 'Stop'
if ($HostedInstallerAuthoringSplit.IsPresent -and -not $GitHubOutput) {
    throw 'Hosted installer authoring split requires a separate job output.'
}
Import-Module (Join-Path $PSScriptRoot 'flitzzip_verification.psm1') -Force

# Purpose: Select real Crawl4AI resolution only when its installation inputs change.
# Inputs: Canonical changed paths. Outputs: True for a crawler lock/provider/recipe or this integration workflow change.
function Test-FlitzZipResearchLockChange {
    param([string[]]$Paths)
    foreach ($path in $Paths) {
        if ($path.Replace('\', '/') -match ('^(tools/requirements/(crawl4ai|python-build)\.(in|txt)$|' +
            'tools/(crawl4ai_tool|crawl4ai_source_build|python_wheel|nltk_distribution|crawl4ai_download_opener)\.py$|' +
            'third_party/upstream/(crawl4ai|nltk)/|\.github/workflows/component-contracts\.yml$)')) {
            return $true
        }
    }
    return $false
}

# Purpose: Select a new branch's changes against its default-branch ancestor, without scanning inherited files again.
# Inputs: Checkout root, GitHub's default branch, and initial-push head. Outputs: Changed paths; fails on missing history.
function Get-FlitzZipInitialPushPath {
    param([string]$Root, [string]$DefaultBranch, [string]$HeadRef = 'HEAD')
    if (-not $DefaultBranch -or $DefaultBranch.StartsWith('-')) { throw 'Missing or invalid default branch.' }
    $reference = "refs/remotes/origin/$DefaultBranch"
    & git -C $Root check-ref-format $reference
    if ($LASTEXITCODE -ne 0) { throw 'Invalid default-branch reference.' }
    $base = @(& git -C $Root merge-base $HeadRef $reference)
    if ($LASTEXITCODE -ne 0 -or $base.Count -ne 1 -or $base[0] -notmatch '^[0-9a-f]{40}$') {
        throw 'Cannot establish initial-push ancestry; comparison history is required.'
    }
    $paths = @(& git -C $Root diff --name-only --diff-filter=ACDMRTUX $base[0] $HeadRef)
    if ($LASTEXITCODE -ne 0) { throw 'Cannot enumerate initial-push changed paths.' }
    return $paths
}

# Purpose: Keep the exact installer-authoring contract independently accountable.
# Inputs: Trusted planner command descriptors; outputs the pure ordered subset and the exact held authoring role.
function Get-FlitzZipHostedInstallerAuthoringPlan {
    param([object[]]$Contracts)
    $installer = @($Contracts | Where-Object { $_.id -ceq 'installer-authoring-contracts' })
    if ($installer.Count -gt 1) { throw 'Duplicate installer authoring contract.' }
    if ($installer.Count -eq 1) {
        $command = $installer[0]
        $argv = @($command.arguments)
        if ($command.executable -cne 'pwsh' -or $command.stage -cne 'local' -or
            $command.requirement -cne 'required' -or $argv.Count -ne 3 -or
            $argv[0] -cne '-NoProfile' -or $argv[1] -cne '-File' -or
            $argv[2] -cne 'tools/test_installer_lifecycle.ps1') {
            throw 'Unexpected installer authoring contract identity.'
        }
    }
    return [pscustomobject]@{
        independent = @($Contracts | Where-Object { $_.id -cne 'installer-authoring-contracts' })
        installerAuthoring = ($installer.Count -eq 1)
    }
}

# Purpose: Identify the exact native sanitizer contract owned by its separate build lane.
# Inputs: One complete planner command descriptor. Outputs: True only for the existing native sanitizer invocation.
function Test-FlitzZipSeparateNativeSanitizerContract {
    param([Parameter(Mandatory = $true)]$Command)
    if ($Command.id -isnot [string] -or $Command.stage -isnot [string] -or
        $Command.executable -isnot [string] -or $Command.requirement -isnot [string]) { return $false }
    $argv = @($Command.arguments)
    return ($Command.id -ceq 'zstd-sanitizer-tests' -and $Command.stage -ceq 'local' -and
        $Command.executable -ceq 'powershell' -and $Command.requirement -ceq 'required' -and
        $argv.Count -eq 5 -and $argv[0] -is [string] -and $argv[0] -ceq '-NoProfile' -and
        $argv[1] -is [string] -and $argv[1] -ceq '-ExecutionPolicy' -and
        $argv[2] -is [string] -and $argv[2] -ceq 'Bypass' -and
        $argv[3] -is [string] -and $argv[3] -ceq '-File' -and
        $argv[4] -is [string] -and $argv[4] -ceq 'tools/test_zstd_sanitizers.ps1')
}

# Purpose: Select an exact hosted comparison or conservative full contract lane.
# Inputs: Provider event scalars and a local-only positive commit-reachability observation.
# Outputs: A closed route name; a missing prior never means zero checks.
function Get-FlitzZipComponentComparisonMode {
    param([string]$ProviderEvent, [string]$Base, [string]$Forced, [bool]$DefaultPush, [bool]$BaseReachable)
    if ($ProviderEvent -ceq 'workflow_dispatch') { return 'parent' }
    if ($ProviderEvent -cne 'push' -and $ProviderEvent -cne 'pull_request') { throw 'Invalid component event.' }
    if ($Base -and $Base -cnotmatch '^[0-9a-f]{40}$') { throw 'Invalid comparison commit.' }
    if ($ProviderEvent -ceq 'push') {
        if ($Forced -cne 'true' -and $Forced -cne 'false') { throw 'Invalid push force flag.' }
        if ($Forced -ceq 'true') { return 'full' }
        if (-not $Base -or $Base -cmatch '^0{40}$') {
            if ($DefaultPush) { return 'full' }
            return 'initial'
        }
    } elseif (-not $Base -or $Base -cmatch '^0{40}$') {
        throw 'Missing pull-request comparison commit.'
    }
    if ($BaseReachable) { return 'range' }
    return 'full'
}

# Purpose: Admit only a complete bounded list of positively reachable commit IDs.
# Inputs: Validated comparison/head SHA, exit code and exact Git rev-list lines.
# Outputs: True only for an exact positively reachable local commit.
function Test-FlitzZipComponentReachableCommitResponse {
    param([string]$ComparisonSha, [string]$HeadSha, $StatusCode, [object[]]$ResponseLines)
    if ($ComparisonSha -cnotmatch '^[0-9a-f]{40}$' -or $ComparisonSha -cmatch '^0{40}$' -or
        $HeadSha -cnotmatch '^[0-9a-f]{40}$' -or $HeadSha -cmatch '^0{40}$' -or
        $StatusCode -isnot [int] -or $StatusCode -ne 0 -or
        $ResponseLines.Count -lt 1 -or $ResponseLines.Count -gt 16384) { throw 'Invalid reachable comparison response.' }
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($row in $ResponseLines) {
        if ($row -isnot [string] -or $row -cnotmatch '^[0-9a-f]{40}$' -or $row -cmatch '^0{40}$' -or
            -not $seen.Add($row)) { throw 'Invalid reachable comparison response.' }
    }
    if (-not $seen.Contains($HeadSha)) { throw 'Current head is absent from reachable comparison response.' }
    return $seen.Contains($ComparisonSha)
}

# Purpose: Admit only a positively reachable local commit, never fetch a rewritten prior.
# Inputs: A validated native commit SHA. Outputs: False means not proved reachable, not proof of absence.
function Test-FlitzZipComponentLocalCommit {
    param([string]$Base)
    if ($Base -cnotmatch '^[0-9a-f]{40}$' -or $Base -cmatch '^0{40}$') { throw 'Invalid local comparison commit.' }
    $PSNativeCommandUseErrorActionPreference = $false
    $headRows = @(& git --no-lazy-fetch --no-replace-objects rev-parse --verify HEAD 2>&1)
    if ($LASTEXITCODE -ne 0 -or $headRows.Count -ne 1 -or $headRows[0] -isnot [string] -or
        $headRows[0] -cnotmatch '^[0-9a-f]{40}$' -or $headRows[0] -cmatch '^0{40}$') {
        throw 'Invalid local current head.'
    }
    # The cap + 1 sentinel cannot authorize a truncated inventory. This uses
    # native argv only, avoiding the legacy PowerShell stdin transport seam.
    $reachable = @(& git --no-lazy-fetch --no-replace-objects rev-list --all --max-count=16385 2>&1)
    $status = $LASTEXITCODE
    if (Test-FlitzZipComponentReachableCommitResponse -ComparisonSha $Base -HeadSha $headRows[0] `
            -StatusCode $status -ResponseLines $reachable) { return $true }
    # A separate positive object observation can reject an explicit noncommit.
    # cat-file -e's negative result does not prove absence: the primary
    # reachable inventory already requires full checks for this comparison.
    $existence = @(& git --no-lazy-fetch --no-replace-objects cat-file -e $Base 2>&1)
    $status = $LASTEXITCODE
    if ($existence.Count -ne 0 -or $status -isnot [int] -or $status -notin @(0, 1)) {
        throw 'Invalid local object observation.'
    }
    if ($status -eq 0) {
        $kind = @(& git --no-lazy-fetch --no-replace-objects cat-file -t $Base 2>&1)
        if ($LASTEXITCODE -ne 0 -or $kind.Count -ne 1 -or $kind[0] -isnot [string] -or
            $kind[0] -cnotin @('commit', 'tree', 'blob', 'tag')) { throw 'Invalid local object type.' }
        if ($kind[0] -cne 'commit') { throw 'Local comparison object is not a commit.' }
    }
    return $false
}

if ($HostedEvent.IsPresent) {
    if ($BaseRef -or $ChangedPath.Count -or $InitialPush.IsPresent -or $FullContracts.IsPresent -or $HeadRef -cne 'HEAD') {
        throw 'Hosted event cannot also supply explicit comparison inputs.'
    }
    $eventBase = if ($EventName -ceq 'pull_request') { $PrBase } else { $PushBase }
    $available = $false
    if (($EventName -ceq 'pull_request' -or ($EventName -ceq 'push' -and $PushForced -ceq 'false')) -and
        $eventBase -cmatch '^[0-9a-f]{40}$' -and $eventBase -cnotmatch '^0{40}$') {
        $available = Test-FlitzZipComponentLocalCommit -Base $eventBase
    }
    $mode = Get-FlitzZipComponentComparisonMode -ProviderEvent $EventName -Base $eventBase -Forced $PushForced `
        -DefaultPush:($PushRef -ceq "refs/heads/$DefaultBranch") -BaseReachable:$available
    switch ($mode) {
        'range' { $BaseRef = $eventBase }
        'parent' { $BaseRef = 'HEAD~1' }
        'initial' { $InitialPush = [switch]$true }
        'full' {
            $ChangedPath = @(& git --no-lazy-fetch ls-files)
            if ($LASTEXITCODE -ne 0 -or $ChangedPath.Count -eq 0) { throw 'Cannot enumerate full current component inputs.' }
            $FullContracts = [switch]$true
        }
        default { throw 'Invalid component comparison route.' }
    }
}

if ($FullContracts.IsPresent -and ($BaseRef -or $InitialPush.IsPresent -or $ChangedPath.Count -eq 0)) {
    throw 'Full component checks require explicit current paths without a prior comparison.'
}

if ($InitialPush.IsPresent) {
    if ($BaseRef -or $ChangedPath.Count) { throw 'Initial push cannot also supply a comparison range or paths.' }
    $ChangedPath = @(Get-FlitzZipInitialPushPath -Root (Split-Path -Parent $PSScriptRoot) -DefaultBranch $DefaultBranch -HeadRef $HeadRef)
    if ($ChangedPath.Count -eq 0) {
        if ($GitHubOutput) {
            Add-Content -LiteralPath $GitHubOutput -Value @(
                'research_lock_changed=false', 'installer_lifecycle=false', 'installer_authoring=false') -Encoding utf8
        }
        if ($PlanOnly.IsPresent) { Write-Output '[]' } else { Write-Output 'Initial branch contains no changes relative to its default-branch ancestor.' }
        return
    }
}
$plan = Get-FlitzZipVerificationPlan -ChangedPath $ChangedPath -BaseRef $BaseRef -HeadRef $HeadRef -Checkpoint intermediate `
    -SuspectGlobalBug:$FullContracts
if ($FullContracts.IsPresent -and $plan.scope.requiresClassificationReview) {
    throw 'Full component check has unclassified current paths.'
}
# Keep the complete canonical plan for PlanOnly and ordinary local callers.
$contracts = @($plan.requiredLocalCommands | Where-Object { Test-FlitzZipToolContractCommand -Command $_ })
if ($FullContracts.IsPresent) {
    # The canonical broad native plan may omit helper tests that tools/test.ps1
    # already runs. This component-only lane does not run that native driver.
    $known = [System.Collections.Generic.Dictionary[string, object]]::new([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($command in $contracts) {
        if ($known.ContainsKey($command.id)) { throw 'Duplicate full component contract.' }
        $known.Add($command.id, $command)
    }
    $separateNative = 0
    foreach ($command in @(Get-FlitzZipToolVerificationCommand -Scope $plan.scope -Paths $plan.scope.paths)) {
        if (-not (Test-FlitzZipToolContractCommand -Command $command)) {
            if (-not (Test-FlitzZipSeparateNativeSanitizerContract -Command $command)) {
                throw 'Invalid full component contract.'
            }
            $separateNative += 1
            if ($separateNative -ne 1) { throw 'Invalid full component contract.' }
            continue
        }
        if ($known.ContainsKey($command.id)) {
            # Different rules may explain the same invocation; never silently
            # deduplicate a different command under an existing contract id.
            $existing = $known[$command.id]
            $oldArguments = @($existing.arguments)
            $newArguments = @($command.arguments)
            if ($existing.id -cne $command.id -or $existing.stage -cne $command.stage -or
                $existing.executable -cne $command.executable -or $existing.requirement -cne $command.requirement -or
                $oldArguments.Count -ne $newArguments.Count) { throw 'Conflicting full component contract.' }
            for ($i = 0; $i -lt $oldArguments.Count; $i++) {
                if ($oldArguments[$i] -cne $newArguments[$i]) { throw 'Conflicting full component argument.' }
            }
        } else {
            $known.Add($command.id, $command)
            $contracts += $command
        }
    }
    if ($separateNative -ne 1) { throw 'Missing separately owned native sanitizer contract.' }
    if ($contracts.Count -eq 0) { throw 'Full component check cannot be empty.' }
}
$hosted = Get-FlitzZipHostedInstallerAuthoringPlan -Contracts $contracts
if ($GitHubOutput) {
    $needsResolution = ($FullContracts.IsPresent -or (Test-FlitzZipResearchLockChange -Paths $plan.scope.paths)).ToString().ToLowerInvariant()
    Add-Content -LiteralPath $GitHubOutput -Value "research_lock_changed=$needsResolution" -Encoding utf8
    $needsInstaller = $FullContracts.IsPresent -or 'installer-authoring-contracts' -in $plan.requiredLocalCommands.id -or
        '.github/workflows/component-contracts.yml' -in $plan.scope.paths
    Add-Content -LiteralPath $GitHubOutput -Value ('installer_lifecycle=' + $needsInstaller.ToString().ToLowerInvariant()) -Encoding utf8
    Add-Content -LiteralPath $GitHubOutput -Value ('installer_authoring=' + $hosted.installerAuthoring.ToString().ToLowerInvariant()) -Encoding utf8
}
# The dedicated lint/security lanes own their policy scans. This lane runs
# actual offline mechanism contracts, never product builds or measurements.
if ($PlanOnly.IsPresent) {
    ConvertTo-Json -InputObject $contracts -Depth 5
    return
}
Write-Output "Tool contract plan: $($contracts.id -join ', ')"
if ($HostedInstallerAuthoringSplit.IsPresent) {
    $contracts = @($hosted.independent)
    if ($hosted.installerAuthoring) {
        Write-Output 'Installer authoring requires its independently reported licensed-tool eligibility job.'
    }
}
foreach ($command in $contracts) {
    Invoke-FlitzZipVerificationCommand -Command $command
}
if ($HostedInstallerAuthoringSplit.IsPresent) {
    Write-Output "Independent tool contracts passed. Commands executed: $($contracts.Count)."
} else {
    Write-Output "Tool contracts passed. Commands executed: $($contracts.Count)."
}
