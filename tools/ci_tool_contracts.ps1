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
$plan = Get-FlitzZipVerificationPlan -ChangedPath $ChangedPath -BaseRef $BaseRef -HeadRef $HeadRef -Checkpoint intermediate
# Keep the complete canonical plan for PlanOnly and ordinary local callers.
$contracts = @($plan.requiredLocalCommands | Where-Object { Test-FlitzZipToolContractCommand -Command $_ })
$hosted = Get-FlitzZipHostedInstallerAuthoringPlan -Contracts $contracts
if ($GitHubOutput) {
    $needsResolution = (Test-FlitzZipResearchLockChange -Paths $plan.scope.paths).ToString().ToLowerInvariant()
    Add-Content -LiteralPath $GitHubOutput -Value "research_lock_changed=$needsResolution" -Encoding utf8
    $needsInstaller = 'installer-authoring-contracts' -in $plan.requiredLocalCommands.id -or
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
