# Purpose: Run affected offline development contracts through the canonical planner.
# Inputs: Explicit paths or a Git comparison range; PlanOnly requests portable command metadata.
# Outputs: Executes selected contracts or emits their JSON array; never builds or measures the product.
param(
    [string]$BaseRef = '',
    [string]$HeadRef = 'HEAD',
    [string[]]$ChangedPath = @(),
    [switch]$InitialPush,
    [string]$DefaultBranch = '',
    [switch]$PlanOnly,
    [string]$GitHubOutput = ''
)

$ErrorActionPreference = 'Stop'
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

if ($InitialPush.IsPresent) {
    if ($BaseRef -or $ChangedPath.Count) { throw 'Initial push cannot also supply a comparison range or paths.' }
    $ChangedPath = @(Get-FlitzZipInitialPushPath -Root (Split-Path -Parent $PSScriptRoot) -DefaultBranch $DefaultBranch -HeadRef $HeadRef)
    if ($ChangedPath.Count -eq 0) {
        if ($PlanOnly.IsPresent) { Write-Output '[]' } else { Write-Output 'Initial branch contains no changes relative to its default-branch ancestor.' }
        return
    }
}
$plan = Get-FlitzZipVerificationPlan -ChangedPath $ChangedPath -BaseRef $BaseRef -HeadRef $HeadRef -Checkpoint intermediate
if ($GitHubOutput) {
    $needsResolution = (Test-FlitzZipResearchLockChange -Paths $plan.scope.paths).ToString().ToLowerInvariant()
    Add-Content -LiteralPath $GitHubOutput -Value "research_lock_changed=$needsResolution" -Encoding utf8
    $needsInstaller = 'installer-authoring-contracts' -in $plan.requiredLocalCommands.id -or
        '.github/workflows/component-contracts.yml' -in $plan.scope.paths
    Add-Content -LiteralPath $GitHubOutput -Value ('installer_lifecycle=' + $needsInstaller.ToString().ToLowerInvariant()) -Encoding utf8
}
# The dedicated lint/security lanes own their policy scans. This lane runs
# actual offline mechanism contracts, never product builds or measurements.
$contracts = @($plan.requiredLocalCommands | Where-Object { Test-FlitzZipToolContractCommand -Command $_ })
if ($PlanOnly.IsPresent) {
    ConvertTo-Json -InputObject $contracts -Depth 5
    return
}
Write-Output "Tool contract plan: $($contracts.id -join ', ')"
foreach ($command in $contracts) {
    Invoke-FlitzZipVerificationCommand -Command $command
}
Write-Output "Tool contracts passed. Commands executed: $($contracts.Count)."
