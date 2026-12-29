$ErrorActionPreference = 'Stop'
$temporaryRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
$repo = Join-Path $temporaryRoot ('flitzzip-policy-scan-' + [Guid]::NewGuid().ToString('N'))
$tokens = $null
$errors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile(
    (Join-Path $PSScriptRoot 'security_scan.ps1'), [ref]$tokens, [ref]$errors)
if ($errors.Count) { throw 'Policy scanner contains PowerShell syntax errors.' }
$processPolicy = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Test-InstallerProcessPolicy'
}, $false)
if (-not $processPolicy) { throw 'Shared MSI transport policy is missing.' }
. ([ScriptBlock]::Create($processPolicy.Extent.Text))
$sourceRoot = Split-Path -Parent $PSScriptRoot

$greenbonePolicy = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq 'Assert-GreenboneTargetBrokerText'
}, $false)
if ($null -eq $greenbonePolicy) { throw 'Greenbone scan-only authorization contract is missing.' }
$greenboneWorkflow = [IO.File]::ReadAllText((Join-Path $sourceRoot '.github/workflows/greenbone-openvas-live.yml')).Replace("`r`n", "`n")
$greenboneResolver = [IO.File]::ReadAllText((Join-Path $sourceRoot '.github/openvas/resolve_config.cjs')).Replace("`r`n", "`n")
# Test the helper source itself in both repository and Windows checkout newline forms.
$greenboneDefinitionLf = $greenbonePolicy.Extent.Text.Replace("`r`n", "`n")
foreach ($greenboneDefinition in @($greenboneDefinitionLf, $greenboneDefinitionLf.Replace("`n", "`r`n"))) {
    . ([ScriptBlock]::Create($greenboneDefinition))
    foreach ($dataEol in @("`n", "`r`n")) {
        $workflowInput = $greenboneWorkflow.Replace("`n", $dataEol)
        $resolverInput = $greenboneResolver.Replace("`n", $dataEol)
        Assert-GreenboneTargetBrokerText -WorkflowText $workflowInput -ResolverText $resolverInput
        foreach ($mutation in @(
                @('workflow', 'const { resolveScanConfig }', 'const { resolveConfig }'),
                @('workflow', 'await resolveScanConfig(core);', 'await resolveConfig(core);'),
                @('workflow', 'await resolveScanConfig(core);', 'await resolveScanConfig(core); await resolveConfig(core);'),
                @('workflow', 'GREENBONE_EFFECTIVE_TARGET: ${{ steps.config.outputs.target }}', 'GREENBONE_EFFECTIVE_TARGET: ${{ inputs.target }}'),
                @('workflow', '"$GREENBONE_EFFECTIVE_TARGET"', '"$GREENBONE_TARGET_INPUT"'),
                @('workflow', '          exit 78', '          exit 0'),
                @('workflow', '      - name: Hold retired live supplier upload', '      - name: Skip retired supplier upload'),
                @('workflow', '        # Prior audited action: Vulnetix/cli@', '        uses: Vulnetix/cli@'),
                @('workflow', '        # Prior audited action: Vulnetix/cli@', '        uses: Vulnesis/cli@'),
                @('workflow', '        # Retain this mandatory failure', '        continue-on-error: true # Retain this mandatory failure'),
                @('resolver', 'const SCAN_SCOPE = "greenbone-scan-only-v1";', 'const SCAN_SCOPE = "legacy";'),
                @('resolver', 'target_input: targetRequest,', 'target_input: "unchecked",'),
                @('resolver', '...(scanOnly ? { configuration_scope: SCAN_SCOPE } : {}),', '...{},'),
                @('resolver', 'return resolveConfigForScope(core, environment, fetcher, writer, true);', 'return resolveConfigForScope(core, environment, fetcher, writer, false);'),
                @('resolver', 'target: get("greenbone_target"),', 'target: targetRequest,')
            )) {
            $changedWorkflow = $workflowInput
            $changedResolver = $resolverInput
            if ($mutation[0] -eq 'workflow') {
                if (-not $changedWorkflow.Contains($mutation[1])) { throw 'Unbound Greenbone workflow control.' }
                $changedWorkflow = $changedWorkflow.Replace($mutation[1], $mutation[2])
            } else {
                if (-not $changedResolver.Contains($mutation[1])) { throw 'Unbound Greenbone resolver control.' }
                $changedResolver = $changedResolver.Replace($mutation[1], $mutation[2])
            }
            $refused = $false
            try {
                Assert-GreenboneTargetBrokerText -WorkflowText $changedWorkflow -ResolverText $changedResolver
            } catch {
                if ($_.Exception.Message -notmatch '^Greenbone (workflow|target input)') { throw }
                $refused = $true
            }
            if (-not $refused) { throw 'Greenbone static policy accepted an invalid directed control.' }
        }
    }
}

. (Join-Path $PSScriptRoot 'readme_cover_policy.ps1')
Assert-FlitzZipReadmeCover -RepoRoot $sourceRoot

# Purpose: Prove a single independent cover-policy mutation is rejected.
# Inputs: Text, mutation label, validation function and optional dark flag.
# Outputs: Throws if altered input is accepted; does not execute or render any artwork.
function Assert-ReadmeCoverRejection {
    param([string]$Label, [string]$Text, [switch]$Markup, [switch]$Dark)

    try {
        if ($Markup) {
            Assert-FlitzZipReadmeCoverMarkup -Text $Text
        } else {
            Assert-FlitzZipReadmeCoverSvg -Text $Text -Dark:$Dark
        }
    } catch {
        if ($_.Exception.Message -notmatch 'README cover|FlitzZip README cover') { throw }
        return
    }
    throw "README cover policy accepted an invalid control: $Label."
}

$coverReadme = [IO.File]::ReadAllText((Join-Path $sourceRoot 'README.md'))
$coverReadmeLf = $coverReadme.Replace("`r`n", "`n")
Assert-FlitzZipReadmeCoverMarkup -Text $coverReadmeLf
Assert-FlitzZipReadmeCoverMarkup -Text $coverReadmeLf.Replace("`n", "`r`n")
Assert-ReadmeCoverRejection -Label 'cover inside a comment' -Text "<!--`n$coverReadme" -Markup
$oldDependabot = '[![Dependencies: Dependabot](https://img.shields.io/static/v1?label=Dependencies&message=Dependabot&color=555&style=flat)](https://github.com/strmt7/FlitzZip/security/dependabot)'
$badgeEnd = '<!-- END FLITZ BADGES -->'
if (-not $coverReadme.Contains($badgeEnd)) { throw 'Unbound badge roster control.' }
Assert-ReadmeCoverRejection -Label 'legacy redundant Dependencies badge' -Text $coverReadme.Replace($badgeEnd, ($oldDependabot + "`n" + $badgeEnd)) -Markup
$navJoin = ' ' + [char]0x00B7 + ' '
$readmeNav = @('[README](README.md)', '[License](LICENSING.md)', '[Contributing](CONTRIBUTING.md)', '[Security](SECURITY.md)', '[Documentation](docs/README.md)') -join $navJoin
$otherNav = @('[README](README.md)', '[Contributing](CONTRIBUTING.md)', '[License](LICENSING.md)', '[Security](SECURITY.md)', '[Documentation](docs/README.md)') -join $navJoin
if (-not $coverReadme.Contains($readmeNav)) { throw 'Unbound navigation-order control.' }
Assert-ReadmeCoverRejection -Label 'different README navigation order' -Text $coverReadme.Replace($readmeNav, $otherNav) -Markup

foreach ($mutation in @(
        @('left alignment', 'align="left"', 'align="center"'),
        @('dark media', '(prefers-color-scheme: dark)', '(prefers-color-scheme: light)'),
        @('dark source', 'flitzzip-cover-dark.svg', 'flitzzip-cover-light.svg'),
        @('light fallback', 'flitzzip-cover-light.svg', 'flitzzip-logo.svg'),
        @('accessibility', 'alt="FlitzZip logo"', 'alt=""'),
        @('display width', 'width="760"', 'width="759"'),
        @('license badge color', 'color=orange&style=flat', 'color=blue&style=flat'),
        @('commit activity label', 'label=Commits&style=flat', 'label=Commit%20activity&style=flat'),
        @('workflow security badge alt', '[![Workflow security]', '[![Code scanning]'),
        @('workflow security badge label', 'label=Workflow%20security&style=flat', 'label=Code%20scanning&style=flat'),
        @('workflow security shield source', '/status/strmt7/FlitzZip/flitz-workflow-security.yml?', '/status/strmt7/FlitzZip/security-code-scanning.yml?'),
        @('workflow security link target', '(https://github.com/strmt7/FlitzZip/actions/workflows/flitz-workflow-security.yml)', '(https://github.com/strmt7/FlitzZip/actions/workflows/security-code-scanning.yml)'),
        @('fifth navigation link', '[Documentation](docs/README.md)', '[Documentation](README.md)'),
        @('license navigation target', '[License](LICENSING.md)', '[License](README.md)')
    )) {
    if (-not $coverReadme.Contains($mutation[1])) { throw "Unbound README cover control: $($mutation[0])." }
    Assert-ReadmeCoverRejection -Label $mutation[0] -Text $coverReadme.Replace($mutation[1], $mutation[2]) -Markup
}

$coverLight = [IO.File]::ReadAllText((Join-Path $sourceRoot 'docs/brand/flitzzip-cover-light.svg'))
$coverDark = [IO.File]::ReadAllText((Join-Path $sourceRoot 'docs/brand/flitzzip-cover-dark.svg'))
Assert-ReadmeCoverRejection -Label 'theme swap light' -Text $coverDark
Assert-ReadmeCoverRejection -Label 'theme swap dark' -Text $coverLight -Dark
$reviewedDarkPanel = '<rect width="2000" height="640" fill="#11151b"/>'
if (-not $coverDark.Contains($reviewedDarkPanel)) { throw 'Unbound dark panel control.' }
Assert-ReadmeCoverRejection -Label 'dark panel shortened to old width' -Text $coverDark.Replace($reviewedDarkPanel, '<rect width="1772" height="640" fill="#11151b"/>') -Dark
foreach ($mutation in @(
        @('canvas size', 'height="640"', 'height="639"'),
        @('canonical icon', 'M84 0 L168 42 L84 84 L0 42 Z', 'M84 0 L168 43 L84 84 L0 42 Z'),
        @('wordmark ink', '#15171c', '#f5f7fa'),
        @('unequal wordmark axes', 'matrix(0.956084763612 0 0 0.956084763612 31.6189701997 42.1292608125)', 'matrix(0.956084763612 0 0 0.950000000000 31.6189701997 42.1292608125)'),
        @('wordmark baseline', 'matrix(0.956084763612 0 0 0.956084763612 31.6189701997 42.1292608125)', 'matrix(0.956084763612 0 0 0.956084763612 31.6189701997 41.1292608125)'),
        @('wordmark skew', 'matrix(0.956084763612 0 0 0.956084763612 31.6189701997 42.1292608125)', 'matrix(0.956084763612 0.01 0 0.956084763612 31.6189701997 42.1292608125)'),
        @('missing wordmark transform', ' transform="matrix(0.956084763612 0 0 0.956084763612 31.6189701997 42.1292608125)"', ''),
        @('horizontal rule', '</svg>', '<path d="M280 188 H904" stroke="#ff303a"/></svg>'),
        @('tagline', '</svg>', '<text>ULTRAFAST GPU-ACCELERATED ARCHIVAL SOFTWARE</text></svg>'),
        @('unexpected drawing source', '</svg>', '<image href="docs/local.svg"/></svg>')
    )) {
    if (-not $coverLight.Contains($mutation[1])) { throw "Unbound SVG cover control: $($mutation[0])." }
    Assert-ReadmeCoverRejection -Label $mutation[0] -Text $coverLight.Replace($mutation[1], $mutation[2])
}

$coverOutlineMatch = [regex]::Match($coverLight, '<path id="flitzzip-wordmark"[^>]+ d="([^"]+)"')
if (-not $coverOutlineMatch.Success) { throw 'Unbound reviewed wordmark controls.' }
$coverOutline = $coverOutlineMatch.Groups[1].Value
Assert-ReadmeCoverRejection -Label 'syntax-only non-outline' -Text $coverLight.Replace($coverOutline, 'MZ')
Assert-ReadmeCoverRejection -Label 'degenerate invisible outline' -Text $coverLight.Replace($coverOutline, 'M0 0Z')

$osvLockFunction = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq 'Assert-ToolRequirementScanCoverage'
}, $false)
if ($null -eq $osvLockFunction) { throw 'OSV tool-lock coverage admission is missing.' }
. ([ScriptBlock]::Create($osvLockFunction.Extent.Text))
$wirePolicy = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Test-SdkWireCompilationPolicy'
}, $false)
if (-not $wirePolicy) { throw 'SDK consumer compilation policy is missing.' }
. ([ScriptBlock]::Create($wirePolicy.Extent.Text))
$clusterSource = [IO.File]::ReadAllText((Join-Path $sourceRoot '.clusterfuzzlite/build.sh'))
$cmakeSource = [IO.File]::ReadAllText((Join-Path $sourceRoot 'CMakeLists.txt'))
Test-SdkWireCompilationPolicy -ClusterBuild $clusterSource -CMakeLists $cmakeSource
foreach ($mutation in @(
        @('fuzz', '"${CXX_FLAGS[@]}"', '$CXXFLAGS'),
        @('fuzz', 'CpuArchByteAccess.cpp', 'missing-wire.cpp'),
        @('cmake', 'third_party/lzma_sdk/C/CpuArchByteAccess.cpp', 'missing-wire.cpp'),
        @('cmake', 'INTERPROCEDURAL_OPTIMIZATION_RELEASE', 'INTERPROCEDURAL_OPTIMIZATION_DEBUG')
    )) {
    $changedCluster = $clusterSource
    $changedCMake = $cmakeSource
    if ($mutation[0] -eq 'fuzz') {
        if (-not $clusterSource.Contains($mutation[1])) { throw 'SDK consumer control did not bind actual fuzz source.' }
        $changedCluster = $clusterSource.Replace($mutation[1], $mutation[2])
    } else {
        if (-not $cmakeSource.Contains($mutation[1])) { throw 'SDK consumer control did not bind actual CMake source.' }
        $changedCMake = $cmakeSource.Replace($mutation[1], $mutation[2])
    }
    $rejected = $false
    try { Test-SdkWireCompilationPolicy -ClusterBuild $changedCluster -CMakeLists $changedCMake }
    catch { $rejected = $_.Exception.Message -ceq 'SDK typed wire access must be compiled into native and sanitizer consumers with Release MSVC optimization.' }
    if (-not $rejected) { throw 'SDK consumer policy admitted an independently broken compiler contract.' }
}
$workflowSource = [IO.File]::ReadAllText((Join-Path $sourceRoot '.github/workflows/release.yml'))
$processSource = [IO.File]::ReadAllText((Join-Path $sourceRoot 'tools/msi_process.psm1'))
Test-InstallerProcessPolicy -ReleaseAction $workflowSource -MsiProcessSource $processSource
foreach ($mutation in @(
        @('module', '[int]$TimeoutSeconds = 300', '[int]$TimeoutSeconds = 0'),
        @('module', 'WaitForExit($TimeoutSeconds * 1000)', 'WaitForExit()'),
        @('module', '.ArgumentList.Add($argument)', '.Arguments = $argument'),
        @('workflow', 'Import-Module ./tools/msi_process.psm1 -Force', '# removed import'),
        @('workflow', 'tools/test_installer_lifecycle.ps1 -Full -DisposableMachine', '# removed matrix'),
        @('workflow', 'Assert-FlitzZipMsiPackageVersion -PackageVersion', 'UnreviewedVersion -PackageVersion')
    )) {
    $changedWorkflow = $workflowSource
    $changedProcess = $processSource
    if ($mutation[0] -eq 'module') {
        if (-not $processSource.Contains($mutation[1])) { throw 'MSI transport control did not find its source.' }
        $changedProcess = $processSource.Replace($mutation[1], $mutation[2])
    } else {
        if (-not $workflowSource.Contains($mutation[1])) { throw 'MSI workflow control did not find its source.' }
        $changedWorkflow = $workflowSource.Replace($mutation[1], $mutation[2])
    }
    $rejected = $false
    try { Test-InstallerProcessPolicy -ReleaseAction $changedWorkflow -MsiProcessSource $changedProcess }
    catch { $rejected = $true }
    if (-not $rejected) { throw 'MSI policy accepted a missing native transport or qualification guard.' }
}
$function = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq 'Test-ExternalComparisonNamePolicy'
}, $false)
if ($null -eq $function) { throw 'Production comparison policy is missing.' }
$policy = [ScriptBlock]::Create($function.Extent.Text + [Environment]::NewLine + 'Test-ExternalComparisonNamePolicy')

$dotnetFunction = $ast.Find({ param($node)
    $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq 'Assert-ExactDotnetSdkVersion'
}, $false)
if ($null -eq $dotnetFunction) { throw 'Exact .NET SDK workflow policy is missing.' }
$dotnetPolicy = [ScriptBlock]::Create(
    $dotnetFunction.Extent.Text + [Environment]::NewLine +
    'Assert-ExactDotnetSdkVersion -Line $candidate -WorkflowPath fixture.yml -LineNumber 1')
foreach ($candidate in @('  dotnet-version: "10.0.402"', 'dotnet-version: 8.0.426 # released', 'steps: []')) {
    & $dotnetPolicy
}
foreach ($candidate in @('dotnet-version: "10.0.x"', 'dotnet-version: "10.0"', 'dotnet-version: ${{ env.SDK }}')) {
    $rejected = $false
    try { & $dotnetPolicy }
    catch {
        if ($_.Exception.Message -notlike '*exact published version*') { throw }
        $rejected = $true
    }
    if (-not $rejected) { throw "Floating .NET SDK selector was accepted: $candidate" }
}

# Purpose: Reject traversal outside the production policy's source boundary before filesystem enumeration.
# Inputs: The production function's real enumeration call. Outputs: Actual source files or an explicit boundary failure.
$enumerationGuard = {
    [CmdletBinding()]
    param([string]$Path, [string]$LiteralPath, [switch]$Recurse, [switch]$File, [switch]$Force)
    $selected = if ($LiteralPath) { $LiteralPath } else { $Path }
    if ($selected -notin @((Join-Path $repo 'src'), (Join-Path $repo 'include'))) {
        throw 'Policy attempted to enumerate outside its source boundary.'
    }
    Microsoft.PowerShell.Management\Get-ChildItem @PSBoundParameters
}
# Inject the guard only into this isolated invocation; never replace a host cmdlet.
$fixtureFunctions = @{'Get-ChildItem' = $enumerationGuard}

try {
    if (Test-Path -LiteralPath $repo) { throw 'Test fixture already exists.' }
    foreach ($directory in @('src/nested', 'include', 'out')) {
        [IO.Directory]::CreateDirectory((Join-Path $repo $directory)) | Out-Null
    }
    # Use the actual detector and router sources. Never execute the complete policy scanner in this fixture.
    $guiFunction = $ast.Find({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
            $node.Name -eq 'Test-GuiSecurityResultPolicy'
    }, $false)
    if ($null -eq $guiFunction) { throw 'GUI security result policy is missing.' }
    $guiCheck = $guiFunction.Body.GetScriptBlock()
    $page = 'src/app/main_window_page_clicks.cpp'
    $support = 'src/app/main_window_archive_support.cpp'
    $routes = 'src/core/archive_operations.cpp'
    foreach ($relative in @($page, $support, $routes)) {
        $path = Join-Path $repo $relative
        [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path)) | Out-Null
        [IO.File]::WriteAllText($path, [IO.File]::ReadAllText((Join-Path $sourceRoot $relative)))
    }
    & $guiCheck
    foreach ($mutation in @(
        @($page, '#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE',
            '#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE)', 'branch projection'),
        @($page, '#if !defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) || !FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE',
            '#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE)', 'branch projection'),
        @($page, 'require_store_candidate_archive_path_available(format, pinned.path());',
            'require_store_candidate_archive_path_available(format, source);', 'branch projection'),
        @($page, '#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE',
            'x#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE',
            'branch projection'),
        @($page, '#endif', '#endifXYZ', 'branch projection'),
        @($page, '            const auto source_name = path_diagnostic_utf8(pinned.path().filename());',
            "#if EXTRA`n#endif`n            const auto source_name = path_diagnostic_utf8(pinned.path().filename());",
            'branch projection'),
        @($page, '#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE',
            ("#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE`n" +
            "            const auto format = detect_archive_format(pinned.path());`n" +
            "            require_store_candidate_archive_path_available(format, pinned.path());`n" +
            "#endif`n#if defined(FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE) && FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE"),
            'branch projection'),
        @($page, '            if (integrity) {', '            if (false) {', 'pinned review'),
        @($support, '    require_store_candidate_archive_path_available(archive_format, archive);',
            '    require_store_candidate_archive_path_available(archive_format, elsewhere);', 'GUI dispatch'),
        @($page, 'format, pinned.path(), gpu_required,', 'format, source, gpu_required,', 'pinned review'),
        @($page, 'security_payload_integrity = SecurityCheckState::Passed;',
            'security_payload_integrity = failed_state;', 'pinned review'),
        @($page, 'security_payload_integrity = failed_state;', 'security_payload_integrity = {};', 'pinned review'),
        @($support, 'archive_verifier_for(archive_format)', 'archive_verifier_for(ArchiveFormat::Zip)', 'GUI dispatch'),
        @($support, 'return verify(archive,', 'return {}; // return verify(archive,', 'GUI dispatch'),
        @($support, 'return extract_detected_archive(', 'return {}; return extract_detected_archive(', 'GUI dispatch'),
        @($support, 'discard.staging_directory()', 'app_storage_directory()', 'GUI dispatch'),
        @($routes, '.format = ArchiveFormat::FlitzZip,', '.format = ArchiveFormat::Zip,', 'FlitzZip route'),
        @($routes, '.verify = verify_native,', '.verify = nullptr,', 'FlitzZip route'),
        @($routes, 'if (store_candidate_disables_archive_format(format))', 'if (false)', 'route lookup'),
        @($routes, 'if (store_candidate_disables_archive_format(format))',
            'if (store_candidate_disables_archive_format(ArchiveFormat::Zip))', 'route lookup'),
        @($routes, 'find(kArchiveRoutes, format,', 'find(kArchiveRoutes, ArchiveFormat::Zip,', 'route lookup'),
        @($routes, 'return route ? route->verify : nullptr;', 'return nullptr;', 'route lookup'),
        @($routes, 'return verify_flzip(archive, options.native, progress);', 'return {};', 'native verifier')
    )) {
        $path = Join-Path $repo $mutation[0]
        $original = [IO.File]::ReadAllText($path)
        $changed = $original.Replace($mutation[1], $mutation[2])
        if ($changed -ceq $original) { throw "GUI route fixture failed to bind $($mutation[1])." }
        try {
            [IO.File]::WriteAllText($path, $changed)
            $rejected = $false
            try { & $guiCheck }
            catch {
                if ($_.Exception.Message -cne "Security-page archive validation lost $($mutation[3]).") { throw }
                $rejected = $true
            }
            if (-not $rejected) { throw "GUI policy admitted a detached $($mutation[3])." }
        } finally {
            [IO.File]::WriteAllText($path, $original)
        }
    }
    & $guiCheck
    $locks = Join-Path $repo 'tools/requirements'
    [IO.Directory]::CreateDirectory($locks) | Out-Null
    foreach ($name in @('requirements-cocoindex-code.txt', 'crawl4ai.txt')) {
        [IO.File]::WriteAllText((Join-Path $locks $name), 'fixture==1.0')
    }
    $workflow = [IO.File]::ReadAllText((Join-Path $sourceRoot '.github/workflows/security-code-scanning.yml'))
    $typed = '--lockfile=requirements.txt:tools/requirements/crawl4ai.txt'
    if (-not $workflow.Contains($typed)) { throw 'OSV negative controls must bind the actual typed parser argument.' }
    $noticePath = '.github/requirements/semgrep-security3-upstream-LICENSE.txt'
    $notice = [IO.File]::ReadAllBytes((Join-Path $sourceRoot $noticePath))
    $noticeFixture = Join-Path $repo $noticePath
    [IO.Directory]::CreateDirectory((Split-Path -Parent $noticeFixture)) | Out-Null
    [IO.File]::WriteAllBytes($noticeFixture, $notice)
    Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $workflow
    [byte[]]$damaged = $notice.Clone()
    $damaged[0] = $damaged[0] -bxor 1
    foreach ($mutation in @('same-length', 'empty')) {
        if ($mutation -ceq 'same-length') {
            [IO.File]::WriteAllBytes($noticeFixture, $damaged)
        } else {
            [IO.File]::WriteAllBytes($noticeFixture, [byte[]]@())
        }
        $rejected = $false
        try { Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $workflow }
        catch {
            if ($_.Exception.Message -cne 'OSV known Semgrep upstream license notice has changed.') { throw }
            $rejected = $true
        }
        if (-not $rejected) { throw 'OSV tool-lock coverage admitted an altered known notice.' }
    }
    [IO.File]::WriteAllBytes($noticeFixture, $notice)
    $wrongRole = Join-Path $locks 'semgrep-security3-upstream-LICENSE.txt'
    [IO.File]::WriteAllBytes($wrongRole, $notice)
    $rejected = $false
    try { Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $workflow }
    catch {
        if ($_.Exception.Message -notlike '*OSV cannot discover*tools/requirements/semgrep-security3-upstream-LICENSE.txt*') {
            throw
        }
        $rejected = $true
    }
    if (-not $rejected) { throw 'OSV tool-lock coverage admitted a notice at an unlisted role.' }
    Remove-Item -LiteralPath $wrongRole
    Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $workflow
    foreach ($changedWorkflow in @(
            $workflow.Replace($typed, '--lockfile=requirements.txt:tools/requirements/unrelated.txt'),
            $workflow.Replace($typed, "# $typed"),
            ($workflow.Replace($typed, '# omitted') + "`n  unrelated-job:`n        $typed`n"),
            $workflow.Replace('        --recursive', '        # --recursive'),
            $workflow.Replace('        ./', '        third_party/'),
            $workflow.Replace('  osv-scanner:', '  unrelated-scanner:')
        )) {
        $rejected = $false
        try { Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $changedWorkflow }
        catch {
            if ($_.Exception.Message -notlike '*OSV*') { throw }
            $rejected = $true
        }
        if (-not $rejected) { throw 'OSV tool-lock coverage admitted a missing or inactive scan argument.' }
    }
    foreach ($name in @('unlisted.txt', 'nested/unlisted.txt')) {
        $unlisted = Join-Path $locks $name
        [IO.Directory]::CreateDirectory((Split-Path -Parent $unlisted)) | Out-Null
        [IO.File]::WriteAllText($unlisted, 'fixture==1.0')
        $rejected = $false
        try { Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $workflow }
        catch {
            if ($_.Exception.Message -notlike '*OSV cannot discover*unlisted.txt*') { throw }
            $rejected = $true
        }
        if (-not $rejected) { throw 'OSV tool-lock coverage missed an unlisted nonstandard filename.' }
        $explicit = $workflow.Replace('        ./', "        --lockfile=requirements.txt:tools/requirements/$name`n        ./")
        Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $explicit
        Remove-Item -LiteralPath $unlisted
    }
    Assert-ToolRequirementScanCoverage -Root $repo -WorkflowText $workflow
    [IO.File]::WriteAllText((Join-Path $repo 'src/nested/clean.cpp'), 'ordinary product text')
    [IO.File]::WriteAllText((Join-Path $repo 'out/report.txt'), ('ban' + 'dizip'))
    $policy.InvokeWithContext($fixtureFunctions, $null)
    foreach ($name in @('src/nested/.private.cpp', 'include/fixture.hpp')) {
        $path = Join-Path $repo $name
        [IO.File]::WriteAllText($path, ('ban' + 'dizip'))
        $rejected = $false
        try { $policy.InvokeWithContext($fixtureFunctions, $null) }
        catch {
            if ($_.Exception.Message -notlike '*Competitor branding belongs in benchmark research*') { throw }
            $rejected = $true
        }
        if (-not $rejected) { throw "Source policy missed $name" }
        [IO.File]::WriteAllText($path, 'ordinary product text')
    }
    $policy.InvokeWithContext($fixtureFunctions, $null)
    $hygieneAst = [Management.Automation.Language.Parser]::ParseFile(
        (Join-Path $PSScriptRoot 'verify_change_hygiene.ps1'), [ref]$tokens, [ref]$errors)
    if ($errors.Count) { throw 'Changed-file hygiene contains PowerShell syntax errors.' }
    $binaryFunction = $hygieneAst.Find({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and
            $node.Name -eq 'Test-ChangedBinaryPolicy'
    }, $false)
    if ($null -eq $binaryFunction) { throw 'Production binary admission is missing.' }
    $binaryPolicy = [ScriptBlock]::Create(
        $binaryFunction.Extent.Text + [Environment]::NewLine + 'Test-ChangedBinaryPolicy -Path $candidate')
    foreach ($candidate in @('src/built.whl', 'third_party/upstream/fixture/built.WHL')) {
        $path = Join-Path $repo $candidate
        [IO.Directory]::CreateDirectory((Split-Path -Parent $path)) | Out-Null
        [IO.File]::WriteAllText($path, 'inert built-package fixture')
        $rejected = $false
        try { & $binaryPolicy }
        catch {
            if ($_.Exception.Message -notlike '*Generated binary artifact is not allowed*') { throw }
            $rejected = $true
        }
        if (-not $rejected) { throw "Binary admission missed $candidate" }
        Remove-Item -LiteralPath $path
        & $binaryPolicy
    }
    $candidate = 'third_party/upstream/fixture/source.tar.gz'
    [IO.File]::WriteAllText((Join-Path $repo $candidate), 'inert source-archive fixture')
    & $binaryPolicy
    Write-Output 'Policy scan traversal and source-detection controls passed.'
} finally {
    if (Test-Path -LiteralPath $repo) {
        $resolved = [IO.Path]::GetFullPath((Get-Item -LiteralPath $repo).FullName)
        $prefix = $temporaryRoot.TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar + 'flitzzip-policy-scan-'
        if ($resolved -cne $repo -or -not $resolved.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
            throw 'Refusing cleanup outside the exact test fixture.'
        }
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
