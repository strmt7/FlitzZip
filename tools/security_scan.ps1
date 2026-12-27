$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'release_workflow_policy.ps1')
. (Join-Path $PSScriptRoot 'readme_cover_policy.ps1')
. (Join-Path $PSScriptRoot 'zstd_rewrite_policy.ps1')
Assert-ZstdRewritePolicy -RepoRoot $repo

$secretPatterns = @(
    "ghp_[A-Za-z0-9_]{30,}",
    "github_pat_[A-Za-z0-9_]+",
    "sk-[A-Za-z0-9]{20,}",
    "AKIA[0-9A-Z]{16}"
)

$excludedRoots = @(
    (Join-Path $repo ".git"),
    (Join-Path $repo ".psmodules"),
    (Join-Path $repo ".ruff_cache"),
    (Join-Path $repo ".venv-lint"),
    (Join-Path $repo "build"),
    (Join-Path $repo "out"),
    (Join-Path $repo "skills"),
    (Join-Path $repo ".vs")
)
$excludedFragments = @(
    "\__pycache__\"
)

# Purpose: Decide whether a file is generated local state outside source/security scanning scope.
# Inputs: `Path` is a candidate absolute file path under the repository.
# Outputs: Returns true for build products, local tool caches, Python bytecode caches, and ignored generated folders.
function Test-ExcludedScanPath {
    param([Parameter(Mandatory = $true)][string]$Path)

    $full = [IO.Path]::GetFullPath($Path)
    foreach ($root in $excludedRoots) {
        $normalizedRoot = [IO.Path]::GetFullPath($root).TrimEnd(
            [IO.Path]::DirectorySeparatorChar,
            [IO.Path]::AltDirectorySeparatorChar)
        if ($full.Equals($normalizedRoot, [System.StringComparison]::OrdinalIgnoreCase) -or
            $full.StartsWith($normalizedRoot + [IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase) -or
            $full.StartsWith($normalizedRoot + [IO.Path]::AltDirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase)) {
            return $true
        }
    }
    foreach ($fragment in $excludedFragments) {
        if ($full.IndexOf($fragment, [System.StringComparison]::OrdinalIgnoreCase) -ge 0) {
            return $true
        }
    }
    return $false
}

# Purpose: Verify the exact live scan-only Greenbone broker route and retained supplier HOLD.
# Inputs: First-party workflow and broker-resolver source text only.
# Outputs: Throws a fixed value-free diagnostic; never invokes either route or accesses a broker.
function Assert-GreenboneTargetBrokerText {
    param([string]$WorkflowText, [string]$ResolverText)
    $text = $WorkflowText.Replace("`r`n", "`n")
    $resolver = $ResolverText.Replace("`r`n", "`n")
    $scriptBlock = @'
        with:
          script: |
            const { resolveScanConfig } = require('./.github/openvas/resolve_config.cjs');
            await resolveScanConfig(core);
'@
    $supplierHold = @'
      - name: Hold retired live supplier upload
        if: ${{ !cancelled() && steps.scan.conclusion == 'success' }}
        # Prior audited action: Vulnetix/cli@397ab8905b860c351d75a8fea222de8413989fbc (v4.24.6).
        # Prior interface: org-id, api-key, version 4.24.6, verify-provenance true, task upload.
        # Prior upload-file: reports/openvas/openvas-report.sarif.
        # A scan-only broker must not provide retired supplier credentials.
        # Retain this mandatory failure until exact supplier provenance and zero-fee rights qualify.
        shell: bash
        run: |
          set -euo pipefail
          printf '%s\n' 'FLITZ_VULNETIX_LIVE state=HOLD reason=retired-publisher-release legacy_version=4.24.6 supplier_execution=NO service_request=NO supplier_credential_consumption=NO successor=NO'
          exit 78
'@
    foreach ($snippet in @($scriptBlock,
            'GREENBONE_EFFECTIVE_TARGET: ${{ steps.config.outputs.target }}',
            '"$GREENBONE_EFFECTIVE_TARGET"', $supplierHold)) {
        if ([regex]::Matches($text, [regex]::Escape($snippet.Replace("`r`n", "`n"))).Count -ne 1) {
            throw "Greenbone workflow must use exact scan-only broker authorization and retain the supplier HOLD."
        }
    }
    if ($text -match '\bresolveConfig\b' -or
        $text -match '(?im)^\s*uses\s*:\s*(?:Vulnetix|Vulnesis)/cli@' -or
        $text -match '(?im)^\s*continue-on-error\s*:' -or
        $text -match '\$(?:\{)?GREENBONE_TARGET_INPUT\b') {
        throw "Greenbone workflow must not invoke the legacy supplier route or bypass broker-authorized targets."
    }
    $scanOnlyReturn = @'
async function resolveScanConfig(core, environment = process.env, fetcher = globalThis.fetch, writer = fs) {
    return resolveConfigForScope(core, environment, fetcher, writer, true);
}
'@
    foreach ($snippet in @('const SCAN_SCOPE = "greenbone-scan-only-v1";',
            'const targetRequest = environment.GREENBONE_TARGET_INPUT || "";',
            'target_input: targetRequest,',
            '...(scanOnly ? { configuration_scope: SCAN_SCOPE } : {}),',
            'const values = scanOnly ? parseScanConfiguration(config) : parseConfiguration(config);',
            $scanOnlyReturn)) {
        if ([regex]::Matches($resolver, [regex]::Escape($snippet.Replace("`r`n", "`n"))).Count -ne 1) {
            throw "Greenbone target input must remain a request to the distinct scan-only broker."
        }
    }
    # Both historic and scan-only parsers consume broker-returned targets.
    if ([regex]::Matches($resolver, [regex]::Escape('target: get("greenbone_target"),')).Count -ne 2 -or
        $resolver -match '\btarget\s*:\s*(environment\.|targetRequest)') {
        throw "Greenbone workflow input must not bypass broker target authorization."
    }
}

# Purpose: Read the maintained source and apply the exact static contract above.
# Inputs: Current repository files only. Outputs: Throws on invalid source; no live scan.
function Assert-GreenboneTargetBrokerAuthorization {
    $workflow = Join-Path $repo ".github\workflows\greenbone-openvas-live.yml"
    if (-not (Test-Path -LiteralPath $workflow)) {
        return
    }
    $text = Get-Content -LiteralPath $workflow -Raw
    $resolver = Get-Content -LiteralPath (Join-Path $repo ".github/openvas/resolve_config.cjs") -Raw
    Assert-GreenboneTargetBrokerText -WorkflowText $text -ResolverText $resolver
}

# Purpose: Verify release instructions stay version-agnostic except for product metadata.
# Inputs: Reads repository release instructions and agent policy text.
# Outputs: Throws when manual-release examples hardcode a SemVer value.
function Assert-ReleaseDocUseVersionPlaceholder {
    $releaseDocs = Join-Path $repo "docs\release.md"
    $agentPolicy = Join-Path $repo "AGENTS.md"
    if (-not (Test-Path -LiteralPath $releaseDocs) -or -not (Test-Path -LiteralPath $agentPolicy)) {
        throw "Release documentation and AGENTS.md must exist for release-version placeholder validation."
    }

    $releaseText = Get-Content -LiteralPath $releaseDocs -Raw
    $agentText = Get-Content -LiteralPath $agentPolicy -Raw
    if ($releaseText -match 'release_version=\d+\.\d+\.\d+') {
        throw "docs/release.md must use <new-semver> or <existing-semver> placeholders, not hardcoded release_version examples."
    }
    if ($releaseText -match 'replacement_acknowledgement="replace \d+\.\d+\.\d+"') {
        throw "docs/release.md must use a placeholder replacement acknowledgement, not a hardcoded version."
    }
    if ($agentText -match 'replace \d+\.\d+\.\d+') {
        throw "AGENTS.md must not hardcode release-replacement version examples."
    }
}

# Purpose: Verify development transfer diagnostics stay RAM-only and GPU-proof oriented.
# Inputs: Reads the development transfer diagnostic tool and documentation.
# Outputs: Throws when the diagnostic stops enforcing zero disk writes or required HIP telemetry.
function Assert-DevelopmentTransferDiagnostic {
    $tool = Join-Path $repo "tools\transfer_diagnostics.ps1"
    $doc = Join-Path $repo "docs\development-transfer-diagnostics.md"
    if (-not (Test-Path -LiteralPath $tool) -or -not (Test-Path -LiteralPath $doc)) {
        throw "Development transfer diagnostics tool and documentation must both exist."
    }
    $toolText = Get-Content -LiteralPath $tool -Raw
    foreach ($requiredSnippet in @(
            "memory-benchmark",
            "--force-cpu",
            "--require-gpu",
            "memory_only",
            "disk_write_bytes",
            "gpu_h2d_bytes",
            "gpu_d2h_bytes",
            "gpu_device_allocation_bytes",
            "gpu_kernel_launches")) {
        if ($toolText -notmatch [regex]::Escape($requiredSnippet)) {
            throw "Development transfer diagnostics must keep RAM-only CPU/GPU transfer proof: $requiredSnippet"
        }
    }
    $docText = Get-Content -LiteralPath $doc -Raw
    if ($docText -notmatch 'development-only' -or $docText -notmatch 'disk_write_bytes=0') {
        throw "Development transfer diagnostics documentation must state the development-only and zero-disk-write contract."
    }
}

# Purpose: Enumerate source-controlled scan candidates without descending excluded generated roots.
# Inputs: None; reads the repository root and applies `Test-ExcludedScanPath` before recursion.
# Outputs: Returns file objects that should be scanned for secret-like content.
function Get-SecurityScanFile {
    $rootItems = Get-ChildItem -LiteralPath $repo -Force -ErrorAction Stop
    foreach ($item in $rootItems) {
        if (Test-ExcludedScanPath -Path $item.FullName) {
            continue
        }
        if ($item.PSIsContainer) {
            Get-ChildItem -LiteralPath $item.FullName -Recurse -File -Force -ErrorAction Stop | Where-Object {
                -not (Test-ExcludedScanPath -Path $_.FullName)
            }
        } else {
            $item
        }
    }
}

$files = Get-SecurityScanFile

foreach ($file in $files) {
    $text = Get-Content -LiteralPath $file.FullName -Raw -ErrorAction SilentlyContinue
    if ($null -eq $text) { continue }
    foreach ($pattern in $secretPatterns) {
        if ($text -match $pattern) {
            throw "Potential secret pattern found in $($file.FullName)"
        }
    }
}

# Reuse the same complete source inventory instead of traversing generated
# trees a second time. Both checks retain the identical exclusion policy.
$forbidden = $files | Where-Object { $_.Extension -in @('.pdb', '.ilk', '.obj', '.exe', '.dll', '.whl') }
if ($forbidden) {
    throw "Build artifacts found outside build directory: $($forbidden[0].FullName)"
}

# Purpose: Reject floating .NET SDK selectors that can resolve to unpublished artifacts.
# Inputs: One workflow line and its source location. Outputs: Returns on non-SDK or exact-version lines; otherwise throws.
function Assert-ExactDotnetSdkVersion {
    param([string]$Line, [string]$WorkflowPath, [int]$LineNumber)
    if ($Line -notmatch '^\s*dotnet-version\s*:') { return }
    if ($Line -notmatch '^\s*dotnet-version\s*:\s*["'']?\d+\.\d+\.\d+["'']?\s*(?:#.*)?$') {
        throw "Workflow .NET SDK must use an exact published version: $WorkflowPath`:$LineNumber"
    }
}

# Purpose: Require OSV discovery or an active typed parser argument for every tool dependency lock.
# Inputs: Repository root and the current security workflow's literal OSV argument block.
# Outputs: Throws on missing recursive coverage or an undiscoverable lock; never changes scanner scope.
function Assert-ToolRequirementScanCoverage {
    param([string]$Root, [string]$WorkflowText)

    $job = [regex]::Match($WorkflowText, '(?ms)^  osv-scanner:[ ]*\r?\n(?<body>.*?)(?=^  [^ \r\n]|\z)')
    $block = [regex]::Match($job.Groups['body'].Value,
        '(?m)^      scan-args:[ ]*\|[-+]?[ ]*\r?\n(?<args>(?:        [^\r\n]*(?:\r?\n|\z))+)')
    if (-not $job.Success -or -not $block.Success) { throw 'OSV must retain its reviewed literal scan argument block.' }
    $arguments = @($block.Groups['args'].Value -split '\r?\n' | ForEach-Object { $_.Trim() })
    if ($arguments -cnotcontains '--recursive' -or $arguments -cnotcontains './') {
        throw 'OSV must retain recursive scanning from the repository root.'
    }
    foreach ($directory in @('.github/requirements', 'tools/requirements')) {
        $folder = Join-Path $Root $directory
        if (-not (Test-Path -LiteralPath $folder -PathType Container)) { continue }
        $prefix = [IO.Path]::GetFullPath($Root).TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
        $pending = [Collections.Generic.Stack[string]]::new()
        $pending.Push($folder)
        while ($pending.Count) {
            $current = Get-Item -LiteralPath $pending.Pop() -Force
            if ($current.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'OSV lock inventory refuses linked directories.' }
            foreach ($file in @(Get-ChildItem -LiteralPath $current.FullName -Force)) {
                if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'OSV lock inventory refuses linked entries.' }
                if ($file.PSIsContainer) { $pending.Push($file.FullName); continue }
                if ($file.Extension -ine '.txt') { continue }
                $relative = $file.FullName.Substring($prefix.Length).Replace([IO.Path]::DirectorySeparatorChar, [char]'/')
                # This one exact untouched publisher license is a notice, not a dependency lock.
                # All other .txt files still require ordinary OSV discovery or an active typed argument.
                if ($relative -ceq '.github/requirements/semgrep-security3-upstream-LICENSE.txt') {
                    if ($file.Length -ne 26526) { throw 'OSV known Semgrep upstream license notice has changed.' }
                    $noticeDigest = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
                    $file.Refresh()
                    if ($file.Length -ne 26526 -or
                        ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
                        $noticeDigest -cne '20C17D8B8C48A600800DFD14F95D5CB9FF47066A9641DDEAB48DC54AEC96E331') {
                        throw 'OSV known Semgrep upstream license notice has changed.'
                    }
                    continue
                }
                if ($file.Name -cmatch '^requirements(?:-[a-z0-9][a-z0-9-]*)?\.txt$') { continue }
                if ($arguments -cnotcontains "--lockfile=requirements.txt:$relative") {
                    throw "OSV cannot discover tool dependency lock: $relative. Use requirements-*.txt or an active typed argument."
                }
            }
        }
    }
}

# Purpose: Verify workflow policy rules that prevent deployments, suppressed failures, and source-scan blind spots.
# Inputs: Reads tracked GitHub workflow/configuration files from `.github`.
# Outputs: Throws when workflow policy is violated; otherwise returns normally.
function Test-WorkflowSecurityPolicy {
    $workflowRoots = @(
        (Join-Path $repo ".github\workflows"),
        (Join-Path $repo ".github\actions")
    ) | Where-Object { Test-Path -LiteralPath $_ }

    $workflowFiles = foreach ($root in $workflowRoots) {
        Get-ChildItem -Path $root -Recurse -File -Include *.yml,*.yaml
    }

    foreach ($file in $workflowFiles) {
        $lines = Get-Content -LiteralPath $file.FullName
        for ($i = 0; $i -lt $lines.Count; ++$i) {
            $line = $lines[$i]
            Assert-ExactDotnetSdkVersion -Line $line -WorkflowPath $file.FullName -LineNumber ($i + 1)
            if ($line -match '^\s*environment\s*:') {
                throw "Workflow environment blocks are forbidden because they can create GitHub deployment records: $($file.FullName):$($i + 1)"
            }
            if ($line -match '^\s*deployment\s*:') {
                throw "Workflow deployment keys are forbidden in this repository: $($file.FullName):$($i + 1)"
            }
            if ($line -match 'continue-on-error\s*:\s*true') {
                throw "Workflow soft-fail behavior is forbidden in $($file.FullName):$($i + 1)"
            }
            if ($line -match '(--exclude|skip-dirs|ignore-globs|paths-ignore).*(src|tests|tools|third_party|\.github)') {
                throw "Workflow scanner exclusion covers source-controlled code in $($file.FullName):$($i + 1)"
            }
            if ($line -match 'Install-PackageProvider\s+-Name\s+NuGet') {
                throw "Workflow must not rely on Install-PackageProvider NuGet bootstrap; use hash-checked package installation: $($file.FullName):$($i + 1)"
            }
            if ($line -match '^\s*uses:\s+(?!\./)(?<action>[^@\s]+)@(?<reference>[^\s#]+)' -and
                $Matches.reference -notmatch '^[0-9a-f]{40}$') {
                throw "Third-party workflow actions must use an immutable 40-character commit SHA: $($file.FullName):$($i + 1)"
            }
        }
        Assert-NoGithubContextInRunBlock -Path $file.FullName -Lines $lines
    }

    $securityWorkflow = Join-Path $repo ".github\workflows\security-code-scanning.yml"
    if (Test-Path -LiteralPath $securityWorkflow) {
        $securityWorkflowText = Get-Content -LiteralPath $securityWorkflow -Raw
        Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $securityWorkflowText
        if ($securityWorkflowText -match 'languages\s*:\s*c-cpp' -and $securityWorkflowText -match 'build-mode\s*:\s*none') {
            throw "CodeQL C++ must not use build-mode none; manual Windows build tracing is required to avoid parser-artifact alerts."
        }
        foreach ($requiredSnippet in @(
                'runs-on: windows-2022',
                'build-mode: manual',
                'tools/build.ps1 -Configuration Release -CpuOnlyValidation',
                'tools/build.ps1 -Configuration Release -HipArch gfx1201',
                'name: CodeQL C++ (CPU)',
                'name: CodeQL C++ (HIP host)',
                'FLITZZIP_CODEQL_CONFIGURATION: cpu',
                'FLITZZIP_CODEQL_CONFIGURATION: hip-host',
                'steps: &cpp-analysis-steps',
                'steps: *cpp-analysis-steps',
                "if: env.FLITZZIP_CODEQL_CONFIGURATION == 'cpu'",
                "if: env.FLITZZIP_CODEQL_CONFIGURATION == 'hip-host'",
                "'/language:c-cpp' || '/language:c-cpp/configuration:hip-host'",
                'name: codeql-cpp-raw-${{ env.FLITZZIP_CODEQL_CONFIGURATION }}-${{ github.sha }}')) {
            if ($securityWorkflowText -notmatch [regex]::Escape($requiredSnippet)) {
                throw "CodeQL C++ workflow is missing required manual Windows build setting: $requiredSnippet"
            }
        }
    }

    $codeqlConfig = Join-Path $repo ".github\codeql\codeql-config.yml"
    if (Test-Path -LiteralPath $codeqlConfig) {
        $text = Get-Content -LiteralPath $codeqlConfig -Raw
        if ($text -match 'paths-ignore\s*:') {
            throw "CodeQL paths-ignore is forbidden because it can hide source findings: $codeqlConfig"
        }
    }

    $semgrepIgnore = Join-Path $repo ".semgrepignore"
    if (Test-Path -LiteralPath $semgrepIgnore) {
        $activePatterns = Get-Content -LiteralPath $semgrepIgnore | Where-Object {
            $trimmed = $_.Trim()
            $trimmed -and -not $trimmed.StartsWith("#")
        }
        if ($activePatterns) {
            throw ".semgrepignore must not contain active ignore patterns: $semgrepIgnore"
        }
    }

    Assert-ReleaseReplacementSafeguard -RepoRoot $repo
    Assert-ReleaseWorkflowIdentity -RepoRoot $repo
    Assert-ReleaseValidationIsolation -RepoRoot $repo
    Assert-ReleaseSourceDirectory -RepoRoot $repo
    Assert-GreenboneTargetBrokerAuthorization
    Assert-ReleaseNotesDoNotDuplicateTitle -RepoRoot $repo
    Assert-ReleaseDocUseVersionPlaceholder
}

# Purpose: Return the count of leading spaces before the first non-space character.
# Inputs: `Line` is one workflow YAML line.
# Outputs: Returns an indentation count used for block-scalar boundary checks.
function Get-LeadingSpaceCount {
    param([AllowEmptyString()][string]$Line)

    $match = [regex]::Match($Line, '^\s*')
    return $match.Value.Length
}

# Purpose: Test whether one workflow YAML line references untrusted GitHub context.
# Inputs: `Line` is a single workflow YAML line.
# Outputs: Returns true when the line contains a GitHub context expression.
function Test-GithubContextInterpolation {
    param([AllowEmptyString()][string]$Line)

    $expressionPrefix = [regex]::Escape('$') + [regex]::Escape(([string][char]123) + ([string][char]123))
    return $Line -match ($expressionPrefix + '\s*github\.')
}

# Purpose: Reject direct GitHub context interpolation inside workflow `run` scripts.
# Inputs: `Path` identifies the workflow file and `Lines` contains its text.
# Outputs: Throws when a run block can be vulnerable to script injection.
function Assert-NoGithubContextInRunBlock {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][AllowEmptyString()][string[]]$Lines
    )

    $inRunBlock = $false
    $runIndent = -1
    for ($i = 0; $i -lt $Lines.Count; ++$i) {
        $line = $Lines[$i]
        $trimmed = $line.Trim()
        if ($inRunBlock -and $trimmed.Length -gt 0 -and (Get-LeadingSpaceCount -Line $line) -le $runIndent) {
            $inRunBlock = $false
        }
        if ($inRunBlock -and (Test-GithubContextInterpolation -Line $line)) {
            throw "Workflow run block interpolates github context directly. Use env indirection instead: $($Path):$($i + 1)"
        }
        if ($line -match '^(\s*)run\s*:\s*(\||>|$)') {
            $inRunBlock = $true
            $runIndent = $Matches[1].Length
        } elseif ($line -match '^\s*run\s*:' -and (Test-GithubContextInterpolation -Line $line)) {
            throw "Workflow run command interpolates github context directly. Use env indirection instead: $($Path):$($i + 1)"
        }
    }
}

Test-WorkflowSecurityPolicy
Assert-ReleaseDocUseVersionPlaceholder
Assert-DevelopmentTransferDiagnostic

# Purpose: Verify README badges avoid known flaky GitHub API-backed shields.
# Inputs: Reads `README.md`.
# Outputs: Throws when the license badge depends on the shields GitHub license endpoint.
function Test-ReadmeBadgePolicy {
    $readme = Get-Content -LiteralPath (Join-Path $repo "README.md") -Raw
    if ($readme -match 'img\.shields\.io/github/license/strmt7/FlitzZip') {
        throw "README license badge must use the static mixed-license badge to avoid shields GitHub API token-pool failures."
    }
}

Test-ReadmeBadgePolicy
Assert-FlitzZipReadmeCover -RepoRoot $repo

# Purpose: Permit comparator research while keeping competitor branding out of product source.
# Inputs: Scans owned source/include text outside generated and build folders.
# Outputs: Throws when branding enters product code; benchmark tools and docs are permitted.
function Test-ExternalComparisonNamePolicy {
    $forbiddenNames = @(
        ("ban" + "dizip"),
        ("ban" + "disoft")
    )
    $textExtensions = @(
        ".md", ".txt", ".ps1", ".psm1", ".yml", ".yaml", ".json", ".cmake",
        ".cpp", ".hpp", ".h", ".c", ".rc", ".wxs", ".xml", ".svg", ".py", ".js", ".cjs", ".mjs"
    )
    $policyFiles = foreach ($directory in @('src', 'include')) {
        $sourceRoot = Join-Path $repo $directory
        if (Test-Path -LiteralPath $sourceRoot -PathType Container) {
            Get-ChildItem -LiteralPath $sourceRoot -Recurse -File -Force -ErrorAction Stop | Where-Object {
                $textExtensions -contains $_.Extension.ToLowerInvariant()
            }
        }
    }
    foreach ($file in $policyFiles) {
        $text = Get-Content -LiteralPath $file.FullName -Raw -ErrorAction SilentlyContinue
        if ($null -eq $text) { continue }
        foreach ($name in $forbiddenNames) {
            if ($text.IndexOf($name, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
                throw "Competitor branding belongs in benchmark research, not product source: $($file.FullName)"
            }
        }
    }
}

Test-ExternalComparisonNamePolicy

# Purpose: Verify FlitzZip-owned UI cannot expose copyable text surfaces or window-wide drop affordances.
# Inputs: Reads native GUI source files.
# Outputs: Throws when app-owned UI uses clipboard APIs, editable text controls, or full-window drop registration.
function Test-GuiOwnedSurfacePolicy {
    $appSources = Get-ChildItem -LiteralPath (Join-Path $repo "src\app") -File -Recurse -Include *.cpp,*.hpp,*.h,*.rc
    $sourceText = ($appSources | ForEach-Object { Get-Content -LiteralPath $_.FullName -Raw }) -join "`n"
    if ($sourceText.Contains('DragAcceptFiles(hwnd_, TRUE)') -or $sourceText.Contains('WS_EX_ACCEPTFILES')) {
        throw "FlitzZip-owned drag/drop must be accepted only by the Queue OLE drop target, not the full HWND."
    }
    if ($sourceText.Contains('ChangeWindowMessageFilterEx')) {
        throw "FlitzZip must not weaken UIPI message filtering for drag/drop or legacy shell messages."
    }
    foreach ($requiredDropBoundary in @(
        'kMaxShellDropPayloadBytes',
        'kMaxQueueItems',
        'is_supported_local_drop_path',
        'kMaxFolderSizeEntries',
        'kMaxFolderSizeDuration'
    )) {
        if (-not $sourceText.Contains($requiredDropBoundary)) {
            throw "Queue drag/drop and metadata work must remain local-only and resource-bounded; missing $requiredDropBoundary."
        }
    }
    if (-not $sourceText.Contains('is_copy_accelerator')) {
        throw "FlitzZip-owned UI must consume text-copy accelerators before page-specific key handling."
    }
    if ($sourceText -match 'OpenClipboard|SetClipboardData|GetClipboardData|CreateWindowExW[^\r\n]*(EDIT|RICHEDIT)|CreateWindowW[^\r\n]*(EDIT|RICHEDIT)') {
        throw "FlitzZip-owned UI must not expose selectable text controls or clipboard APIs."
    }
}

Test-GuiOwnedSurfacePolicy

# Purpose: Verify Security-page result claims are bound to exact archive validation work.
# Inputs: Reads the joined native GUI source.
# Outputs: Throws when fixed success labels or existence-only verification can reach the user.
function Test-GuiSecurityResultPolicy {
    $appSources = Get-ChildItem -LiteralPath (Join-Path $repo "src\app") -File -Recurse -Include *.cpp,*.hpp,*.h
    $sourceText = ($appSources | ForEach-Object { Get-Content -LiteralPath $_.FullName -Raw }) -join "`n"
    if ($sourceText.Contains('{L"Path safety", L"Safe"') -or
        $sourceText.Contains('{L"CRC metadata", L"Verified"')) {
        throw "Security-page status rows must never claim fixed path or CRC success."
    }
    foreach ($requiredResultBoundary in @(
        'pin_source_file(source)',
        'validate_detected_archive(',
        'DirectoryPublishTransaction discard',
        'SecurityCheckState::Passed',
        'SecurityCheckState::Failed',
        'SecurityCheckState::Incomplete'
    )) {
        if (-not $sourceText.Contains($requiredResultBoundary)) {
            throw "Security-page results must be backed by exact-byte archive validation; missing $requiredResultBoundary."
        }
    }

    # Purpose: Bind each step to its actual definition, not comments, declarations or calls elsewhere.
    # Inputs: Reviewed C++ and exact definition prefix; only the security review admits two fixed build branches.
    # Outputs: Normalized code with string contents omitted, projected separately for each reviewed build mode.
    function Get-VerificationBody {
        param([string]$Source, [string]$Definition,
            [ValidateSet('None', 'Legacy', 'Candidate')][string]$ReviewProjection = 'None')

        $code = $Source -creplace '"(?:\\.|[^"\\\r\n])*"', '""'
        $code = $code -creplace '(?s)/\*.*?\*/|//[^\r\n]*', ' '
        $pattern = '(?ms)^' + [regex]::Escape($Definition) + '[^;{]*\{(?<body>.*?)^\}'
        $blocks = [regex]::Matches($code, $pattern)
        if ($blocks.Count -ne 1) {
            throw "Missing, duplicate or conditional archive validation definition: $Definition."
        }
        $body = $blocks[0].Groups['body'].Value
        if ($ReviewProjection -cne 'None') {
            # No general preprocessor interpretation: admit the exact two complementary source blocks
            # in this one definition only, then reject every remaining directive.
            if ($Definition -cne 'void MainWindow::run_security_review(') {
                throw 'Security-page archive validation lost branch projection.'
            }
            $body = $body.Replace("`r`n", "`n")
            $condition = 'FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE'
            $detect = '            const auto format = detect_archive_format(pinned.path());'
            $require = '            require_store_candidate_archive_path_available(format, pinned.path());'
            $candidateBlock = @('', "#if defined($condition) && $condition", $detect, $require, '#endif', '') -join "`n"
            $legacyBlock = @('', "#if !defined($condition) || !$condition", $detect, '#endif', '') -join "`n"
            $first = $body.IndexOf($candidateBlock, [StringComparison]::Ordinal)
            $second = $body.IndexOf($legacyBlock, [StringComparison]::Ordinal)
            if ($first -lt 0 -or $second -le $first -or
                $body.LastIndexOf($candidateBlock, [StringComparison]::Ordinal) -ne $first -or
                $body.LastIndexOf($legacyBlock, [StringComparison]::Ordinal) -ne $second) {
                throw 'Security-page archive validation lost branch projection.'
            }
            if ($ReviewProjection -ceq 'Candidate') {
                $body = $body.Replace($candidateBlock, ("`n" + $detect + "`n" + $require + "`n")).Replace($legacyBlock, "`n")
            } else {
                $body = $body.Replace($candidateBlock, "`n").Replace($legacyBlock, ("`n" + $detect + "`n"))
            }
            if ($body -cmatch '(?m)^\s*#') {
                throw 'Security-page archive validation lost branch projection.'
            }
        } elseif ($blocks[0].Value -cmatch '(?m)^\s*#') {
            throw "Missing, duplicate or conditional archive validation definition: $Definition."
        }
        return ($body.Trim() -creplace '\s+', ' ' -creplace '\( ', '(')
    }

    $page = [IO.File]::ReadAllText((Join-Path $repo 'src/app/main_window_page_clicks.cpp'))
    $support = [IO.File]::ReadAllText((Join-Path $repo 'src/app/main_window_archive_support.cpp'))
    $routes = [IO.File]::ReadAllText((Join-Path $repo 'src/core/archive_operations.cpp'))
    $review = Get-VerificationBody $page 'void MainWindow::run_security_review(' 'Legacy'
    $candidateReview = Get-VerificationBody $page 'void MainWindow::run_security_review(' 'Candidate'
    foreach ($projected in @($review, $candidateReview)) {
        $pin = $projected.IndexOf(('for (const auto& source : sources) { stage = SecurityReviewStage::Archive; ' +
            'const auto pinned = pin_source_file(source);'), [StringComparison]::Ordinal)
        $validationCall = 'const auto stats = validate_detected_archive(format, pinned.path(), gpu_required,'
        $dispatch = $projected.IndexOf($validationCall, [StringComparison]::Ordinal)
        $passed = $projected.IndexOf(('} { std::lock_guard lock(mutex_); ' +
            'state_.security_archive_paths = SecurityCheckState::Passed; ' +
            'state_.security_payload_integrity = SecurityCheckState::Passed;'), [StringComparison]::Ordinal)
        if ($pin -lt 0 -or $dispatch -le $pin -or $passed -le $dispatch -or
            $projected.LastIndexOf($validationCall, [StringComparison]::Ordinal) -ne $dispatch -or
            -not $projected.Contains(('state_.security_archive_paths = failed_state; ' +
                'state_.security_payload_integrity = failed_state;'))) {
            throw 'Security-page archive validation lost pinned review.'
        }
    }

    $legacyDispatch = 'const auto format = detect_archive_format(pinned.path()); ' + $validationCall
    $legacyPosition = $review.IndexOf($legacyDispatch, [StringComparison]::Ordinal)
    $legacyPin = $review.IndexOf('const auto pinned = pin_source_file(source);', [StringComparison]::Ordinal)
    $legacyIntegrity = $review.IndexOf('if (integrity) {', [StringComparison]::Ordinal)
    $legacyDefender = $review.IndexOf('if (defender) {', [StringComparison]::Ordinal)
    if ($legacyPin -lt 0 -or $legacyIntegrity -le $legacyPin -or $legacyDefender -le $legacyIntegrity -or
        $legacyPosition -le $legacyDefender) {
        throw 'Security-page archive validation lost pinned review.'
    }

    $candidateGate = 'const auto pinned = pin_source_file(source); ' +
        'const auto format = detect_archive_format(pinned.path()); ' +
        'require_store_candidate_archive_path_available(format, pinned.path());'
    $candidatePosition = $candidateReview.IndexOf($candidateGate, [StringComparison]::Ordinal)
    $integrityPosition = $candidateReview.IndexOf('if (integrity) {', [StringComparison]::Ordinal)
    $defenderPosition = $candidateReview.IndexOf('if (defender) {', [StringComparison]::Ordinal)
    $dispatchPosition = $candidateReview.IndexOf($validationCall, [StringComparison]::Ordinal)
    if ($candidatePosition -lt 0 -or $integrityPosition -le $candidatePosition -or
        $defenderPosition -le $integrityPosition -or $dispatchPosition -le $defenderPosition) {
        throw 'Security-page archive validation lost pinned review.'
    }

    $validation = Get-VerificationBody $support 'OperationStats validate_detected_archive('
    if ($validation -cne ('require_store_candidate_archive_path_available(archive_format, archive); ' +
            'if (const auto verify = archive_verifier_for(archive_format)) { ' +
            'return verify(archive, {.native = {.gpu_required = gpu_required}, .name_encoding = name_encoding}, ' +
            'progress_callback); } DirectoryPublishTransaction discard(app_storage_directory() / ""); ' +
            'return extract_detected_archive(archive_format, archive, discard.staging_directory(), ' +
            'gpu_required, true, progress_callback, name_encoding);')) {
        throw 'Security-page archive validation lost GUI dispatch.'
    }

    # FlitzZip must own this verifier. Another format registering it cannot satisfy the check.
    $table = Get-VerificationBody $routes 'constexpr auto kArchiveRoutes ='
    $row = '\{\.format = ArchiveFormat::FlitzZip,'
    if ([regex]::Matches($table, $row).Count -ne 1 -or
        $table -cnotmatch ($row + '(?:[^{}]|\{\})*?\.verify = verify_native[,}]')) {
        throw 'Security-page archive validation lost FlitzZip route.'
    }
    $find = Get-VerificationBody $routes 'const ArchiveRoute* route_for('
    $lookup = Get-VerificationBody $routes 'ArchiveVerifier archive_verifier_for('
    if ($find -cne ('if (store_candidate_disables_archive_format(format)) return nullptr; ' +
            'const auto match = std::ranges::find(kArchiveRoutes, format, &ArchiveRoute::format); ' +
            'return match == kArchiveRoutes.end() ? nullptr : &*match;') -or
        $lookup -cne 'const auto* route = route_for(format); return route ? route->verify : nullptr;') {
        throw 'Security-page archive validation lost route lookup.'
    }
    $native = Get-VerificationBody $routes 'OperationStats verify_native('
    if ($native -cne 'return verify_flzip(archive, options.native, progress);') {
        throw 'Security-page archive validation lost native verifier.'
    }
}

Test-GuiSecurityResultPolicy

# Purpose: Verify CAB extraction cannot let the FDI callback open arbitrary local paths.
# Inputs: Reads the Windows CAB adapter source.
# Outputs: Throws when the FDI open callback falls back to `_open(pszFile)`.
function Test-CabFdiOpenPolicy {
    $cabAdapter = Join-Path $repo "src\cab\cab_adapter.cpp"
    $sourceText = Get-Content -LiteralPath $cabAdapter -Raw
    if ($sourceText -match 'return\s+static_cast<INT_PTR>\(_open\(pszFile') {
        throw "CAB FDI open callback must fail closed for non-virtual cabinet paths instead of opening attacker-named local paths."
    }
    if ($sourceText -notmatch 'CAB decompressor requested an unexpected external cabinet path') {
        throw "CAB FDI open callback must record an explicit error for unexpected external cabinet paths."
    }
}

Test-CabFdiOpenPolicy

# Purpose: Verify product runtime loading does not trust mutable HIP_PATH environment state.
# Inputs: Reads the Windows HIP device loader source.
# Outputs: Throws when runtime code falls back to HIP_PATH for DLL loading.
function Test-HipRuntimeLoadPolicy {
    $hipLoader = Join-Path $repo "src\gpu\hip_device.cpp"
    $sourceText = Get-Content -LiteralPath $hipLoader -Raw
    if ($sourceText -match 'GetEnvironmentVariableW\s*\(\s*L"HIP_PATH"') {
        throw "Product runtime HIP loading must not trust HIP_PATH. HIP_PATH is build-tooling input only."
    }
    foreach ($requiredRuntimeBoundary in @(
        'FOLDERID_ProgramFiles',
        'FILE_FLAG_OPEN_REPARSE_POINT',
        'WinVerifyTrust',
        'LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR',
        'LOAD_LIBRARY_SEARCH_SYSTEM32',
        'GetModuleFileNameW'
    )) {
        if (-not $sourceText.Contains($requiredRuntimeBoundary)) {
            throw "Product runtime HIP loading must pin, authenticate, and verify an absolute trusted installation path; missing $requiredRuntimeBoundary."
        }
    }
}

Test-HipRuntimeLoadPolicy

# Purpose: Verify app-local compatibility DLLs remain pinned to their recorded build provenance at runtime.
# Inputs: Reads the shared runtime loader plus Zstandard and wimlib call sites.
# Outputs: Throws when loading can race replacement, skip SHA-256, broaden dependency search, or substitute another module.
function Test-AppLocalRuntimeLoadPolicy {
    $trustedRuntime = Get-Content -LiteralPath (Join-Path $repo "src\core\trusted_runtime.cpp") -Raw
    foreach ($requiredBoundary in @(
            'pin_source_file(dll_path)',
            'hash_file(source.path(), IntegrityMode::Sha256)',
            'LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32',
            'std::filesystem::equivalent(source.path(), loaded_path')) {
        if (-not $trustedRuntime.Contains($requiredBoundary)) {
            throw "App-local runtime loading must pin and hash the exact DLL, restrict dependency search, and verify the loaded object; missing $requiredBoundary."
        }
    }

    $zstdRuntime = Get-Content -LiteralPath (Join-Path $repo "src\zstd\zstd_runtime.cpp") -Raw
    if (-not $zstdRuntime.Contains(
            'load_trusted_app_local_runtime(kZstdDllName, FLITZZIP_ZSTD_RUNTIME_DLL_SHA256)')) {
        throw "Zstandard must use the checksum-pinned app-local runtime loader."
    }
    $wimAdapter = Get-Content -LiteralPath (Join-Path $repo "src\wim\wim_adapter.cpp") -Raw
    if (-not $wimAdapter.Contains(
            'load_trusted_app_local_runtime(kWimlibDllName, FLITZZIP_WIMLIB_RUNTIME_DLL_SHA256)')) {
        throw "wimlib must use the checksum-pinned app-local runtime loader."
    }
}

Test-AppLocalRuntimeLoadPolicy

# Purpose: Verify the local MCP bounds child output while it is produced and contains descendant processes.
# Inputs: Reads the repository-local MCP implementation and verification selector.
# Outputs: Throws when child execution can buffer unbounded streams or skip its containment regressions.
function Test-McpChildExecutionPolicy {
    $mcpSource = Get-Content -LiteralPath (Join-Path $repo "mcp\flitzzip_mcp.py") -Raw
    foreach ($requiredBoundary in @(
        'MAX_CHILD_OUTPUT_BYTES',
        'MAX_REQUEST_CHARACTERS',
        'subprocess.Popen',
        'class BoundedOutput',
        'class ChildContainment',
        'TerminateJobObject',
        'output_limit_exceeded',
        'timed_out'
    )) {
        if (-not $mcpSource.Contains($requiredBoundary)) {
            throw "Local MCP child execution must remain stream-bounded and process-tree contained; missing $requiredBoundary."
        }
    }
    if ($mcpSource -match 'subprocess\.run\([^\)]*capture_output\s*=\s*True') {
        throw "Local MCP must not buffer complete child stdout/stderr with subprocess.run(capture_output=True)."
    }
    $verificationSelector = Get-Content -LiteralPath (Join-Path $repo "tools\flitzzip_verification.psm1") -Raw
    if (-not $verificationSelector.Contains('mcp-bounded-child-tests')) {
        throw "MCP changes must route through bounded child-output and descendant-containment tests."
    }
}

Test-McpChildExecutionPolicy

# Purpose: Verify GUI shell launches do not depend on executable search order.
# Inputs: Reads the main-window command source.
# Outputs: Throws when Explorer is launched by bare executable name.
function Test-GuiShellLaunchPolicy {
    $commandSource = Join-Path $repo "src\app\main_window_commands.cpp"
    $sourceText = Get-Content -LiteralPath $commandSource -Raw
    if ($sourceText -match 'ShellExecuteW\([^;]*L"explorer\.exe"') {
        throw "GUI shell actions must resolve explorer.exe to an absolute trusted Windows path before ShellExecuteW."
    }
    if ($sourceText -notmatch 'GetWindowsDirectoryW') {
        throw "GUI shell actions must resolve Explorer through the Windows directory API."
    }
}

Test-GuiShellLaunchPolicy

& (Join-Path $repo "tools\verify_brand_assets.ps1")

& (Join-Path $repo "tools\verify_license_notices.ps1")

& (Join-Path $repo "tools\refactor_audit.ps1") -ChangedOnly -MaxFunctionLines 120 -MaxComplexityMarkers 35 -FailOnFindings

# Purpose: Verify CMake release MSI identity and UI defaults.
# Inputs: CMakeLists is the repository CMake source text.
# Outputs: Throws when CMake MSI metadata can drift from the product contract.
function Test-InstallerCMakePolicy {
    param([Parameter(Mandatory = $true)][string]$CMakeLists)

    if ($cmakeLists -notmatch 'set\(FLITZZIP_MSI_INSTALL_SCOPE\s+"perMachine"') {
        throw "CMakeLists.txt must default FLITZZIP_MSI_INSTALL_SCOPE to perMachine for product MSI releases."
    }
    if ($cmakeLists -notmatch 'set\(CPACK_WIX_ROOT_FOLDER_ID\s+"ProgramFiles<64>Folder"\)') {
        throw "CMakeLists.txt must set CPACK_WIX_ROOT_FOLDER_ID to ProgramFiles<64>Folder for release MSIs."
    }
    if ($cmakeLists -notmatch 'set\(CPACK_PACKAGE_VENDOR\s+"Efstratios Mitridis"\)') {
        throw "CMakeLists.txt must set the release MSI publisher to Efstratios Mitridis."
    }
    if ($cmakeLists -notmatch 'set\(FLITZZIP_WIX_UPGRADE_GUID\s+"8E0D80F6-859D-4FE9-B082-F0D8048A8B57"\)') {
        throw "CMakeLists.txt must keep FlitzZip's stable MSI UpgradeCode in one explicit variable."
    }
    if ($cmakeLists -notmatch 'FLITZZIP_WIX_PRODUCT_CODE_SEED[\s\S]*FLITZZIP_PACKAGE_NUMERIC_VERSION[\s\S]*FLITZZIP_MSI_INSTALL_SCOPE[\s\S]*FLITZZIP_MSI_PRODUCT_IDENTITY') {
        throw "CMakeLists.txt must seed the MSI ProductCode from package numeric version, install scope, and package identity."
    }
    if ($cmakeLists -notmatch 'string\(SHA256\s+FLITZZIP_WIX_PRODUCT_CODE_HASH[\s\S]*FLITZZIP_WIX_PRODUCT_CODE_SEED') {
        throw "CMakeLists.txt must derive the MSI ProductCode from a SHA-256 identity seed."
    }
    if ($cmakeLists -notmatch 'string\(SUBSTRING\s+"\$\{FLITZZIP_WIX_PRODUCT_CODE_HASH\}"[\s\S]*string\(TOUPPER\s+"\$\{FLITZZIP_WIX_PRODUCT_GUID\}"') {
        throw "CMakeLists.txt must format the SHA-256-derived MSI ProductCode as an uppercase GUID."
    }
    if ($cmakeLists -notmatch 'set\(CPACK_WIX_PRODUCT_GUID\s+"\$\{FLITZZIP_WIX_PRODUCT_GUID\}"\)') {
        throw "CMakeLists.txt must pass the deterministic MSI ProductCode to CPack WiX."
    }
    if ($cmakeLists -match 'CPACK_CREATE_DESKTOP_LINKS') {
        throw "Desktop shortcuts must be an optional MSI feature, not unconditional CPACK_CREATE_DESKTOP_LINKS."
    }
    if ($cmakeLists -notmatch 'set\(CPACK_WIX_UI_REF\s+"WixUI_FeatureTree"\)') {
        throw "CMakeLists.txt must use the WiX feature tree so Create Desktop shortcut is user-selectable."
    }
    if ($cmakeLists -notmatch 'set\(CPACK_WIX_PRODUCT_ICON\s+"\$\{CMAKE_CURRENT_SOURCE_DIR\}/resources/app/flitzzip\.ico"\)') {
        throw "CMakeLists.txt must set CPACK_WIX_PRODUCT_ICON to the canonical FlitzZip icon for Add/Remove Programs."
    }
    if ($cmakeLists -notmatch 'flitzzip_desktop_shortcut\.wxs' -or $cmakeLists -notmatch 'flitzzip_wix_patch\.xml') {
        throw "CMakeLists.txt must include the optional shortcut WiX source and patch files."
    }
}

# Purpose: Verify optional MSI shortcut WiX fragments remain user-selectable.
# Inputs: DesktopShortcut and DesktopPatch are the WiX source and patch text.
# Outputs: Throws when shortcut options stop being explicit MSI features.
function Test-InstallerShortcutPolicy {
    param(
        [Parameter(Mandatory = $true)][string]$DesktopShortcut,
        [Parameter(Mandatory = $true)][string]$DesktopPatch
    )

    if ($desktopShortcut -notmatch 'CM_SHORTCUT_DESKTOP_OPTIONAL' -or $desktopShortcut -notmatch 'DesktopFolder') {
        throw "Optional desktop shortcut WiX source must define the MSI-owned DesktopFolder shortcut component."
    }
    if ($desktopShortcut -notmatch 'CM_SHORTCUT_START_MENU_OPTIONAL' -or $desktopShortcut -notmatch 'ProgramMenuFolder' -or $desktopShortcut -notmatch 'CM_REMOVE_FLITZZIP_PROGRAM_MENU_FOLDER') {
        throw "Optional Start Menu WiX source must define the MSI-owned ProgramMenuFolder shortcut component and uninstall cleanup."
    }
    if ($desktopShortcut -notmatch 'Software\\Efstratios Mitridis\\FlitzZip') {
        throw "Optional shortcut registry markers must use the Efstratios Mitridis publisher key."
    }
    if ($desktopPatch -notmatch 'Create Desktop shortcut' -or $desktopPatch -notmatch 'ComponentRef Id="CM_SHORTCUT_DESKTOP_OPTIONAL"') {
        throw "WiX patch must expose the Create Desktop shortcut feature and reference its component."
    }
    if ($desktopPatch -notmatch 'Create Start Menu entry' -or $desktopPatch -notmatch 'ComponentRef Id="CM_SHORTCUT_START_MENU_OPTIONAL"') {
        throw "WiX patch must expose the Create Start Menu entry feature and reference its component."
    }
}

# Purpose: Verify build/package scripts preserve MSI identity validation.
# Inputs: Script text from build, package, MSI identity, and verifier routing.
# Outputs: Throws when local or release packaging can miss MSI identity checks.
function Test-InstallerPackagingScriptPolicy {
    param(
        [Parameter(Mandatory = $true)][string]$BuildScript,
        [Parameter(Mandatory = $true)][string]$PackageScript,
        [Parameter(Mandatory = $true)][string]$MsiIdentityTool,
        [Parameter(Mandatory = $true)][string]$VerificationSelector
    )

    if ($buildScript -notmatch '\[string\]\$MsiInstallScope\s*=\s*"perMachine"') {
        throw "tools/build.ps1 must default -MsiInstallScope to perMachine. Use explicit perUser only for local non-admin tests."
    }
    if ($buildScript -notmatch '\[string\]\$MsiProductIdentity\s*=' -or $buildScript -notmatch 'FLITZZIP_MSI_PRODUCT_IDENTITY=\$MsiProductIdentity') {
        throw "tools/build.ps1 must pass an explicit MSI product identity into CMake ProductCode derivation."
    }

    if ($packageScript -notmatch 'Read-MsiProperty\s+-MsiPath\s+\$msi\s+-Name\s+"ProductCode"' -or $packageScript -notmatch 'CPACK_WIX_PRODUCT_GUID') {
        throw "tools/package.ps1 must verify the generated MSI ProductCode against CPack's deterministic ProductCode."
    }
    if ($packageScript -notmatch 'Read-MsiProperty\s+-MsiPath\s+\$msi\s+-Name\s+"UpgradeCode"' -or $packageScript -notmatch 'CPACK_WIX_UPGRADE_GUID') {
        throw "tools/package.ps1 must verify the generated MSI UpgradeCode before publishing."
    }

    if ($msiIdentityTool -notmatch 'Same-version replacement identity did not change the MSI ProductCode' -or $msiIdentityTool -notmatch 'Patch-version update did not change the MSI ProductCode') {
        throw "tools/test_msi_identity.ps1 must verify same-build stability, same-version replacement identity changes, and patch-version ProductCode changes."
    }
    if ($verificationSelector -notmatch 'msi-identity-smoke' -or $verificationSelector -notmatch 'tools/test_msi_identity\.ps1') {
        throw "Packaging verification must route through tools/test_msi_identity.ps1."
    }
}

# Purpose: Keep whole-SDK provisioning bounded and isolated from product launch environments.
# Inputs: WorkflowText is hosted workflow text; reads the shared repository provisioning implementation.
# Outputs: Throws when provisioning, finite resource guards or compiler-only environment isolation are absent.
function Test-RocmProvisioningPolicy {
    param([Parameter(Mandatory = $true)][string]$WorkflowText)
    if ($WorkflowText -notmatch 'python\s+tools/bootstrap_rocm_sdk\.py' -or
        $WorkflowText -match 'HIP_SDK_INSTALLER|setx\s') {
        throw 'Hosted HIP builds must use the complete pinned distribution provisioner without global installation changes.'
    }
    if ($WorkflowText -notmatch 'Join-Path\s+\$env:RUNNER_TOOL_CACHE' -or
        $WorkflowText -notmatch 'bootstrap_rocm_sdk\.py\s+--parent\s+\$sdkParent' -or
        $WorkflowText -notmatch '(?:-HipPath\s+\$env:HIP_PATH|\$buildArgs\.HipPath\s*=\s*\$env:HIP_PATH)') {
        throw 'Hosted HIP jobs must provision their pinned SDK in the external tool cache and pass that root explicitly.'
    }
    if ($WorkflowText -match 'GITHUB_ENV[^\r\n]*(?:LLVM_PATH|HIP_DEVICE_LIB_PATH)') {
        throw 'Compiler-only ROCm environment must not persist into hosted product execution.'
    }
    $provisioner = [IO.File]::ReadAllText((Join-Path $repo 'tools/bootstrap_rocm_sdk.py'))
    foreach ($pattern in @('time\.monotonic\(\)\s*\+\s*[1-9][0-9]*',
            'timeout\s*=\s*[1-9][0-9]*', 'timeout_seconds\s*=\s*[1-9][0-9]*',
            'run_bounded_command', 'total\s*>\s*lock\["archive_bytes"\]', 'validate_member', 'SHA-256 mismatch')) {
        if ($provisioner -notmatch $pattern) {
            throw "Whole-SDK provisioning lost a required lifetime, byte, archive or containment guard: $pattern"
        }
    }
}

# Purpose: Check the real shared MSI transport and its required release consumers.
# Inputs: Workflow and module source. Outputs: Rejects missing deadlines, argument serialization or matrix wiring.
function Test-InstallerProcessPolicy {
    param([string]$ReleaseAction, [string]$MsiProcessSource)
    if ($ReleaseAction -notmatch 'Import-Module\s+\./tools/msi_process\.psm1\s+-Force') {
        throw 'Release MSI qualification must import its reviewed shared process module.'
    }
    foreach ($pattern in @('\[int\]\$TimeoutSeconds\s*=\s*300',
            'WaitForExit\(\$TimeoutSeconds\s*\*\s*1000\)', '\.ArgumentList\.Add\(\$argument\)',
            'installer or elevation prompt was left unanswered')) {
        if ($MsiProcessSource -notmatch $pattern) { throw "Shared MSI transport lost required policy: $pattern" }
    }
    if ($ReleaseAction -notmatch 'tools/test_installer_lifecycle\.ps1\s+-Full\s+-DisposableMachine') {
        throw 'Release qualification must run the disposable transactional installer matrix.'
    }
    if ($ReleaseAction -notmatch 'Assert-FlitzZipMsiPackageVersion\s+-PackageVersion') {
        throw 'MSI version ordering must be validated before the release build.'
    }
}

# Purpose: Verify release workflow MSI validation uses per-machine bounded paths.
# Inputs: ReleaseAction is the workflow YAML; MsiProcessSource is its shared invocation module.
# Outputs: Throws when hosted release validation can publish unchecked MSI output.
function Test-InstallerReleaseActionPolicy {
    param([Parameter(Mandatory = $true)][string]$ReleaseAction,
        [Parameter(Mandatory = $true)][string]$MsiProcessSource)

    if ($releaseAction -notmatch 'MsiInstallScope\s*=\s*"perMachine"') {
        throw "Release workflow must pass MsiInstallScope=perMachine for published MSI artifacts."
    }
    if ($releaseAction -notmatch '\$expectedCli\s*=\s*Join-Path\s+\$env:ProgramFiles\s+"FlitzZip\\bin\\flitzzip_cli\.exe"') {
        throw "Release workflow must validate the installed CLI under Program Files."
    }
    if ($releaseAction -match 'Start-Process\s+-FilePath\s+\$installer[^\r\n]*-Wait') {
        throw "HIP SDK installer launches in the release workflow must use a bounded WaitForExit timeout, not unbounded Start-Process -Wait."
    }
    if ($releaseAction -match 'Start-Process\s+(?:-FilePath\s+)?msiexec\.exe[^\r\n]*-Wait') {
        throw "Release MSI smoke tests must use a bounded WaitForExit timeout, not unbounded Start-Process -Wait."
    }
    Test-RocmProvisioningPolicy -WorkflowText $ReleaseAction
    Test-InstallerProcessPolicy -ReleaseAction $ReleaseAction -MsiProcessSource $MsiProcessSource
    if ($releaseAction -notmatch 'MSI repair' -or $releaseAction -notmatch 'flitzzip-msi-repair-dependency-check\.txt') {
        throw "Release MSI smoke tests must repair the just-installed MSI and run dependency-check after repair."
    }
}

# Purpose: Verify release MSI defaults remain aligned with the installer contract.
# Inputs: Reads installer-related CMake, WiX, script, and workflow text.
# Outputs: Throws when the release MSI can drift from the per-machine contract.
function Test-InstallerScopePolicy {
    $cmakeLists = Get-Content -LiteralPath (Join-Path $repo "CMakeLists.txt") -Raw
    Test-InstallerCMakePolicy -CMakeLists $cmakeLists

    $desktopShortcut = Get-Content -LiteralPath (Join-Path $repo "cmake\flitzzip_desktop_shortcut.wxs") -Raw
    $desktopPatch = Get-Content -LiteralPath (Join-Path $repo "cmake\flitzzip_wix_patch.xml") -Raw
    Test-InstallerShortcutPolicy -DesktopShortcut $desktopShortcut -DesktopPatch $desktopPatch

    $buildScript = Get-Content -LiteralPath (Join-Path $repo "tools\build.ps1") -Raw
    $packageScript = Get-Content -LiteralPath (Join-Path $repo "tools\package.ps1") -Raw
    $msiIdentityTool = Get-Content -LiteralPath (Join-Path $repo "tools\test_msi_identity.ps1") -Raw
    $verificationSelector = Get-Content -LiteralPath (Join-Path $repo "tools\flitzzip_verification.psm1") -Raw
    Test-InstallerPackagingScriptPolicy `
        -BuildScript $buildScript `
        -PackageScript $packageScript `
        -MsiIdentityTool $msiIdentityTool `
        -VerificationSelector $verificationSelector

    $releaseAction = Get-Content -LiteralPath (Join-Path $repo '.github/workflows/release.yml') -Raw
    $msiProcessSource = Get-Content -LiteralPath (Join-Path $repo 'tools/msi_process.psm1') -Raw
    Test-InstallerReleaseActionPolicy -ReleaseAction $releaseAction -MsiProcessSource $msiProcessSource
}

# Purpose: Keep SDK wire code in native and sanitizer consumers with explicit compiler argument boundaries.
# Inputs: Complete trusted fuzz-build and CMake source text. Outputs: Rejects missing, unquoted or unoptimized consumers.
function Test-SdkWireCompilationPolicy {
    param([string]$ClusterBuild, [string]$CMakeLists)
    if ($ClusterBuild -match '(?m)^\s*"\$(?:CC|CXX)"\s+\$(?:CFLAGS|CXXFLAGS)(?:\s|$)' -or
        $ClusterBuild -notmatch '(?s)"\$CXX"\s+"\$\{CXX_FLAGS\[@\]\}"[^\n]*\n[^\n]*CpuArchByteAccess\.cpp' -or
        $CMakeLists -notmatch 'third_party/lzma_sdk/C/CpuArchByteAccess\.cpp' -or
        $CMakeLists -notmatch 'INTERPROCEDURAL_OPTIMIZATION_RELEASE\s+TRUE') {
        throw 'SDK typed wire access must be compiled into native and sanitizer consumers with Release MSVC optimization.'
    }
}

# Purpose: Keep local sanitizer instrumentation, publication dependencies, and Docker failure propagation mandatory.
# Inputs: Reads fuzz scripts/targets, SDK byte accessors, and CMake registration.
# Outputs: Throws when a fuzzer omits required instrumentation or dependencies, or native failures can be masked.
function Test-FuzzHarnessPolicy {
    $fuzzScript = Get-Content -LiteralPath (Join-Path $repo "tools\fuzz.ps1") -Raw
    if ($fuzzScript -notmatch 'if\s*\(\$LASTEXITCODE\s+-ne\s+0\)\s*\{\s*throw') {
        throw "tools/fuzz.ps1 must convert a failed Docker build or smoke run into a failing PowerShell exit."
    }
    if ($fuzzScript -notmatch 'bash \.clusterfuzzlite/local_smoke\.sh \$fuzzRuns' -or
        $fuzzScript -match 'bash\s+-lc\s+\$script') {
        throw "The local fuzz driver must execute a mounted script, not pass script text through native quoting."
    }
    if ($fuzzScript -notmatch '--memory \$memoryLimit --memory-swap \$memoryLimit' -or
        $fuzzScript -notmatch 'Resolve-FlitzZipFuzzMemoryBudget' -or
        $fuzzScript -notmatch 'FLITZZIP_FUZZ_MEMORY_MIB=\$memoryMiB' -or
        $fuzzScript -match '--(?:cpus|cpu-quota|cpuset-cpus|oom-kill-disable)\b') {
        throw 'Local fuzzing must enforce admitted RAM with no swap, CPU cap, or disabled OOM safeguards.'
    }
    $seedScript = Get-Content -LiteralPath (Join-Path $repo ".clusterfuzzlite\local_smoke.sh") -Raw
    if ($seedScript.Contains("`r") -or $seedScript -notmatch 'ET\.fromstring\(toc\)') {
        throw "The local fuzz seed script must use LF and validate its XAR XML before fuzzing."
    }
    if ($seedScript -notmatch 'python3 tools/fuzz_memory\.py verify --budget-mib' -or
        $seedScript.IndexOf('python3 tools/fuzz_memory.py verify') -gt $seedScript.IndexOf('bash .clusterfuzzlite/build.sh')) {
        throw 'Local fuzzing must verify enforced cgroup limits before building the sanitizer harness.'
    }
    if ($seedScript -notmatch 'sanitizer_flags="-fsanitize=address,undefined,fuzzer-no-link -fno-sanitize-recover=all"' -or
        $seedScript -notmatch 'export CFLAGS="\$\{CFLAGS:\?[^}]+\} \$sanitizer_flags"' -or
        $seedScript -notmatch 'export CXXFLAGS="\$\{CXXFLAGS:\?[^}]+\} \$sanitizer_flags"' -or
        $seedScript -notmatch 'symbols="\$\(llvm-nm "\$target"\)"' -or
        $seedScript -notmatch '__asan_init\$' -or
        $seedScript -notmatch '__ubsan_handle_type_mismatch_v1\$') {
        throw "Local fuzz smoke must instrument C and C++ with nonrecovering ASan/UBSan and check every target's sanitizer runtimes."
    }

    $clusterBuild = Get-Content -LiteralPath (Join-Path $repo ".clusterfuzzlite\build.sh") -Raw
    if ($clusterBuild -notmatch 'if \[\[ "\$\{SANITIZER:-\}" == "undefined" \]\]; then' -or
        $clusterBuild -notmatch 'alignment_flags="-fsanitize=alignment -fno-sanitize-recover=alignment"' -or
        $clusterBuild -notmatch 'export CFLAGS="\$CFLAGS \$alignment_flags"' -or
        $clusterBuild -notmatch 'export CXXFLAGS="\$CXXFLAGS \$alignment_flags"') {
        throw "Hosted undefined-sanitizer builds must enable nonrecovering alignment checks for C and C++."
    }
    if ($clusterBuild -notmatch 'MINIZ_SOURCE="third_party/miniz"' -or
        $clusterBuild -match 'MINIZ_UPSTREAM_SOURCE|prepare_upstream_miniz' -or
        $clusterBuild -notmatch '-DFLITZZIP_MINIZ_FUZZ_ALLOCATOR=1') {
        throw "Miniz sanitizer targets must exercise the patched production source with its test-only allocator."
    }
    $compileBlocks = [regex]::Matches($clusterBuild, '(?ms)^"\$CXX".*?(?=^"\$CXX"|\z)')
    foreach ($match in $compileBlocks) {
        if ($match.Value -match 'src/core/file_publish\.cpp' -and $match.Value -notmatch 'src/core/file_manifest\.cpp') {
            throw ".clusterfuzzlite/build.sh must link file_manifest.cpp beside every standalone file_publish.cpp target."
        }
    }

    $cmakeLists = Get-Content -LiteralPath (Join-Path $repo "CMakeLists.txt") -Raw
    if ($cmakeLists -notmatch '(?s)add_executable\(\s*flitzzip_iso_fuzzer.*?src/core/file_manifest\.cpp.*?\)') {
        throw "The standalone CMake ISO fuzzer must link file_manifest.cpp with file_publish.cpp."
    }
    $sdkAccess = Get-Content -LiteralPath (Join-Path $repo "third_party\lzma_sdk\C\CpuArch.h") -Raw
    $sdkAccess += Get-Content -LiteralPath (Join-Path $repo "third_party\lzma_sdk\C\CpuArchByteAccess.h") -Raw
    $sdkAccess += Get-Content -LiteralPath (Join-Path $repo "third_party\lzma_sdk\C\CpuArchByteAccess.cpp") -Raw
    $sdkAccess = [regex]::Replace($sdkAccess, '(?s)/\*.*?\*/|(?m)//[^\r\n]*', '')
    if ($sdkAccess -match '\*\s*\(\s*(?:const\s+)?UInt(?:16|32|64)\s*\*\s*\)') {
        throw "SDK wire accessors must not dereference typed integer pointer casts; preserve byte-defined endian access."
    }
    if ($sdkAccess -match '\b(?:memcpy|memmove|Z7_GetNative[0-9]+|Z7_SetNative[0-9]+)\s*\(') {
        throw 'SDK wire fields require explicit endian decoding/encoding, without native representation copies.'
    }
    Test-SdkWireCompilationPolicy -ClusterBuild $clusterBuild -CMakeLists $cmakeLists
    $sdkChecks = Get-Content -LiteralPath (Join-Path $repo 'tests/cpp/sdk_byte_access_checks.hpp') -Raw
    if ($sdkChecks -notmatch 'check_sdk_argument_evaluation<UInt16>' -or
        $sdkChecks -notmatch 'check_sdk_argument_evaluation<UInt32>' -or
        $sdkChecks -notmatch 'check_sdk_argument_evaluation<UInt64>') {
        throw 'SDK wire operations must retain argument evaluation regressions for every width.'
    }
    $sevenzipFuzzer = Get-Content -LiteralPath (Join-Path $repo "fuzz\sevenzip_fuzzer.cpp") -Raw
    if ($sevenzipFuzzer -notmatch 'sdk_byte_access_checks\.hpp' -or
        $sevenzipFuzzer -notmatch 'verify_sdk_unaligned_access\(\)' -or
        $sevenzipFuzzer -notmatch 'verify_sdk_aligned_access\(\)' -or
        $cmakeLists -notmatch 'tests/cpp/test_sdk_byte_access\.cpp') {
        throw "SDK endian/alignment byte-oracle regressions must remain wired into Windows unit tests and Linux sanitizer fuzzing."
    }
}

Test-FuzzHarnessPolicy
Test-InstallerScopePolicy

# Normalize handled native-command exit codes so pwsh returns the logical scan result.
$global:LASTEXITCODE = 0
Write-Output "Security scan passed."
