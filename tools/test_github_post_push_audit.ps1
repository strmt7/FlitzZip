$ErrorActionPreference = 'Stop'
$auditReplies = [System.Collections.Generic.Queue[object]]::new()
$auditScenarioCount = 0
$auditGitRemote = 'https://github.com/fixture/repository.git'
$auditGitExitCode = 0
$auditAnalysisExitCode = 0
$auditAnalysisPages = @{}
$auditBranchExitCode = 0
$auditCheckoutCommit = 'a' * 40
$auditSourceAnalysis = ConvertTo-Json -InputObject @(
    @{ tool = 'CodeQL'; category = '/language:c-cpp'; commit_sha = ('a' * 40); error = ''; warning = '' },
    @{ tool = 'CodeQL'; category = '/language:c-cpp/configuration:hip-host'; commit_sha = ('a' * 40); error = ''; warning = '' },
    @{ tool = 'devskim'; category = 'devskim'; commit_sha = ('a' * 40); error = ''; warning = '' }
) -Compress
$auditDefaultSourceAnalysis = $auditSourceAnalysis
$auditDeepSourceExitCode = 0
$auditDeepSourcePages = @{}
$auditDeepSourceRepository = 'fixture/repository'
$auditDeepSourceStatuses = @(
    @{ id = 1; context = 'DeepSource: C & C++'; analyzer = 'cxx' },
    @{ id = 2; context = 'DeepSource: Python'; analyzer = 'python' },
    @{ id = 3; context = 'DeepSource: Shell'; analyzer = 'shell' },
    @{ id = 4; context = 'DeepSource: Docker'; analyzer = 'docker' },
    @{ id = 5; context = 'DeepSource: Secrets'; analyzer = 'secrets' }
) | ForEach-Object {
    @{ id = $_.id; context = $_.context; state = 'success'; creator = @{ login = 'deepsource-io[bot]'; type = 'Bot' }
        target_url = "https://app.deepsource.com/gh/fixture/repository/run/11111111-1111-4111-8111-111111111111/$($_.analyzer)/" }
}
$auditDefaultDeepSourceJson = ConvertTo-Json -InputObject @($auditDeepSourceStatuses) -Depth 4 -Compress

# Purpose: Exercise repository resolution without reading or altering real Git configuration.
# Inputs: Only the production remote.origin.url query is accepted; scoped fixture values supply its result.
# Outputs: Returns mock remote text and status or rejects an unexpected Git command.
function Invoke-TestGitRemote {
    if ($args.Count -eq 5 -and $args[0] -eq '-C' -and
        $args[1] -eq (Split-Path -Parent $PSScriptRoot) -and
        $args[2] -eq 'rev-parse' -and $args[3] -eq '--verify' -and
        $args[4] -in @('HEAD^{commit}', (('a' * 40) + '^{commit}'), (('b' * 40) + '^{commit}'))) {
        if ($args[4] -eq (('b' * 40) + '^{commit}')) {
            $global:LASTEXITCODE = 1
            return ''
        }
        $global:LASTEXITCODE = 0
        if ($args[4] -eq 'HEAD^{commit}') { return $auditCheckoutCommit }
        return ('a' * 40)
    }
    if ($args.Count -ne 5 -or $args[0] -ne '-C' -or
        $args[1] -ne (Split-Path -Parent $PSScriptRoot) -or
        ($args[2..4] -join ' ') -ne 'config --get remote.origin.url') {
        throw 'Unexpected Git command during audit tests.'
    }
    $global:LASTEXITCODE = $auditGitExitCode
    return $auditGitRemote
}
Set-Alias -Name git -Value Invoke-TestGitRemote -Scope Script

# Purpose: Replace GitHub CLI calls with ordered offline responses for the production audit.
# Inputs: The implicit command arguments must request the next fixture endpoint.
# Outputs: Emits the fixture response and sets the same process-status variable used by a native CLI.
function Invoke-TestGitHub {
    $statusEndpoint = '^repos/' + [regex]::Escape($auditDeepSourceRepository) + '/commits/a{40}/statuses\?per_page=100&page=(\d+)$'
    if ($args.Count -eq 2 -and $args[0] -eq 'api' -and $args[1] -cmatch $statusEndpoint) {
        $global:LASTEXITCODE = $auditDeepSourceExitCode
        if ($auditDeepSourcePages.ContainsKey([int]$matches[1])) { return $auditDeepSourcePages[[int]$matches[1]] }
        return $auditDefaultDeepSourceJson.Replace('fixture/repository', $auditDeepSourceRepository)
    }
    if ($args.Count -ge 2 -and $args[0] -eq 'api' -and
        $args[1] -in @('repos/fixture/repository', 'repos/strmt7/FlitzZip')) {
        $global:LASTEXITCODE = $auditBranchExitCode
        return 'main'
    }
    if ($args.Count -ge 2 -and $args[0] -eq 'api' -and
        $args[1] -like 'repos/*/code-scanning/analyses?ref=refs%2Fheads%2Fmain&per_page=100&page=*&direction=desc') {
        $global:LASTEXITCODE = $auditAnalysisExitCode
        if ($args[1] -match '&page=(\d+)&direction=desc' -and $auditAnalysisPages.ContainsKey([int]$matches[1])) {
            return $auditAnalysisPages[[int]$matches[1]]
        }
        return $auditSourceAnalysis
    }
    if ($auditReplies.Count -eq 0) {
        throw 'Unexpected GitHub CLI call during offline audit testing.'
    }
    $reply = $auditReplies.Dequeue()
    if ($args.Count -lt 2 -or $args[0] -ne 'api' -or $args[1] -notlike $reply.Endpoint) {
        throw 'The audit called an unexpected API endpoint.'
    }
    $global:LASTEXITCODE = $reply.ExitCode
    return $reply.Body
}
Set-Alias -Name gh -Value Invoke-TestGitHub -Scope Script

# Purpose: Describe one offline GitHub CLI result without making a network request.
# Inputs: Endpoint wildcard, native exit status, and response body.
# Outputs: Returns a queue entry consumed by Invoke-TestGitHub.
function Get-ApiReply {
    param([string]$Endpoint, [int]$ExitCode = 0, [AllowNull()][string]$Body)
    return [pscustomobject]@{ Endpoint = $Endpoint; ExitCode = $ExitCode; Body = $Body }
}

# Purpose: Run the actual audit with bounded mock responses and assert its pass/fail decision.
# Inputs: Scenario label, API fixtures, expected error, optional all-state selection and new report destination.
# Outputs: Throws on false success, unexpected failure, or unconsumed API responses.
function Test-AuditCase {
    param(
        [string]$Name, [object[]]$Responses, [string]$Failure = '',
        [switch]$IncludeHistory, [string]$HistoryReportPath = '',
        [AllowEmptyString()][string]$Repository = 'fixture/repository', [string]$Commit = '',
        [object[]]$DismissedResponses = @(), [switch]$SourceAnalysisFailure, [switch]$DeepSourceFailure
    )
    $script:auditDeepSourceRepository = if ($Repository) { $Repository } else { 'fixture/repository' }
    $auditReplies.Clear()
    foreach ($response in $Responses) { $auditReplies.Enqueue($response) }
    if (-not $IncludeHistory -and ($Failure -eq '' -or $Failure.Contains('Unresolved code-scanning') -or
            $Failure.Contains('First 12 examples') -or $DismissedResponses.Count -gt 0 -or $SourceAnalysisFailure -or
            $DeepSourceFailure)) {
        if ($DismissedResponses.Count -gt 0) {
            foreach ($response in $DismissedResponses) { $auditReplies.Enqueue($response) }
        } else {
            $resolvedRepository = if ($Repository) { $Repository } else { 'fixture/repository' }
            $auditReplies.Enqueue((Get-ApiReply "repos/$resolvedRepository/code-scanning/alerts?state=dismissed&*" 0 '[]'))
        }
    }
    $message = ''
    try {
        $script:lastAuditOutput = @(& (Join-Path $PSScriptRoot 'github_post_push_audit.ps1') `
            -Repository $Repository -Commit $Commit -IncludeHistory:$IncludeHistory `
            -HistoryReportPath $HistoryReportPath 6>&1) -join "`n"
    } catch {
        $message = $_.Exception.Message
    }
    $script:lastAuditMessage = $message
    if (($Failure -eq '' -and $message -ne '') -or ($Failure -ne '' -and -not $message.Contains($Failure))) {
        throw "Post-push audit regression: $Name returned an unexpected decision: $message"
    }
    if ($auditReplies.Count -ne 0) {
        throw "Post-push audit regression: $Name left expected API calls untested."
    }
    $script:auditScenarioCount += 1
    Write-Output "Post-push audit scenario passed: $Name"
}

$deployments = 'repos/fixture/repository/deployments'
$alerts = 'repos/fixture/repository/code-scanning/alerts*'
$emptyDeployments = Get-ApiReply $deployments 0 '0'
$emptyAlerts = Get-ApiReply $alerts 0 '[]'
$approvedAlert = [pscustomobject]@{ number = 1; state = 'open'; tool = @{ name = 'Scorecard' }; rule = @{ id = 'CodeReviewID' } }
$approvedJson = ConvertTo-Json -InputObject @($approvedAlert) -Depth 5 -Compress
$unapprovedJson = '[{"number":2,"state":"open","tool":{"name":"CodeQL"},"rule":{"id":"cpp/test-rule"}}]'

# Both entry points must retain the same checkout-bound, non-disclosing resolver.
foreach ($entryPoint in @('github_post_push_audit.ps1', 'wait_relevant_workflows.ps1')) {
    $tokens = $null
    $parseErrors = $null
    $ast = [System.Management.Automation.Language.Parser]::ParseFile(
        (Join-Path $PSScriptRoot $entryPoint), [ref]$tokens, [ref]$parseErrors)
    if ($parseErrors.Count -ne 0) { throw 'GitHub entry point failed to parse.' }
    $definitions = @($ast.FindAll({ param($node)
        $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
            $node.Name -eq 'Resolve-GitHubRepository'
    }, $true))
    $calls = @($ast.FindAll({ param($node)
        $node -is [System.Management.Automation.Language.CommandAst] -and
            $node.GetCommandName() -eq 'Resolve-GitHubRepository'
    }, $true))
    $imports = @($ast.FindAll({ param($node)
        $node -is [System.Management.Automation.Language.CommandAst] -and
            $node.InvocationOperator -eq [System.Management.Automation.Language.TokenKind]::Dot -and
            $node.Extent.Text.Contains("'github_repository.ps1'")
    }, $true))
    if ($definitions.Count -ne 0 -or $imports.Count -ne 1 -or $calls.Count -ne 1 -or
        $calls[0].Extent.Text -notmatch '-RepositoryRoot\s+\$repoRoot') {
        throw "GitHub entry point bypassed the shared checkout-bound resolver: $entryPoint"
    }
    $script:auditScenarioCount += 1
}

# Exercise both JSON integer representations even on a host with only one PowerShell runtime.
# The complete audit cases below still use the real JSON parser and tracked policy.
$schemaTokens = $null
$schemaParseErrors = $null
$schemaAst = [System.Management.Automation.Language.Parser]::ParseFile(
    (Join-Path $PSScriptRoot 'github_post_push_audit.ps1'), [ref]$schemaTokens, [ref]$schemaParseErrors)
$schemaFunction = $schemaAst.Find({ param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq 'Get-AcceptedGovernanceAlert'
}, $true)
if ($schemaParseErrors.Count -ne 0 -or $null -eq $schemaFunction) { throw 'Governance schema contract is unavailable.' }
$schemaPath = Join-Path (Split-Path -Parent $PSScriptRoot) '.github/scanner-governance-baseline.json'
$schemaAlerts = '[{"number":71,"tool":{"name":"Scorecard"},"rule":{"id":"CodeReviewID"}}]' | ConvertFrom-Json
foreach ($schemaValue in @([int]1, [long]1, [double]1, '1', $true, $null, [long]2)) {
    $schemaVariables = [System.Collections.Generic.List[System.Management.Automation.PSVariable]]::new()
    $schemaVariables.Add([System.Management.Automation.PSVariable]::new('schemaValue', $schemaValue))
    $schemaAccepted = $false
    try {
        $schemaResult = @($schemaFunction.Body.GetScriptBlock().InvokeWithContext(
            @{ 'ConvertFrom-Json' = {
                param([Parameter(ValueFromPipeline = $true)][string]$InputObject)
                process {
                    $parsedPolicy = Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $InputObject
                    $parsedPolicy.schema_version = $schemaValue
                    $parsedPolicy
                }
            } },
            $schemaVariables,
            @('strmt7/FlitzZip', $schemaAlerts, $schemaPath)))
        $schemaAccepted = $schemaResult.Count -eq 1 -and $schemaResult[0] -eq 71
    } catch {
        if ($_.Exception.ToString() -notlike '*Invalid governance baseline policy.*') { throw }
    }
    $schemaExpected = ($schemaValue -is [int] -or $schemaValue -is [long]) -and $schemaValue -eq 1
    if ($schemaAccepted -ne $schemaExpected) { throw 'Governance schema rejected a supported integer or admitted another type.' }
}

Test-AuditCase 'empty successful snapshot' @($emptyDeployments, $emptyAlerts)
Test-AuditCase 'ambiguous commit rejected before API work' @() 'requires a full commit SHA' -Commit HEAD
Test-AuditCase 'unavailable full commit rejected before API work' @() 'Cannot resolve the requested checkout commit' -Commit ('b' * 40)
foreach ($remote in @('https://github.com/fixture/repository.git', 'https://github.com/fixture/repository',
        'git@github.com:fixture/repository.git', 'ssh://git@github.com/fixture/repository.git',
        'HTTPS://GITHUB.COM/fixture/repository.GIT')) {
    $auditGitRemote = $remote
    Test-AuditCase 'credential-free remote resolves expected repository' @($emptyDeployments, $emptyAlerts) -Repository ''
}
foreach ($remote in @('https://examplegithub.com/fixture/repository.git', 'https://github.com.bad.invalid/fixture/repository.git',
        ('https://' + 'fixture-user:fixture-value' + '@github.com/fixture/repository.git'),
        'https://github.com/./repository', 'https://github.com/fixture/..',
        'https://github.com/fixture/repository.git?query=1', 'https://github.com:443/fixture/repository.git',
        'ssh://other@github.com/fixture/repository.git', 'git@github.com:fixture/repository/extra',
        "https://github.com/fixture/repository.git`n", "https://github.com/fixture/repository.git`r")) {
    $auditGitRemote = $remote
    Test-AuditCase 'untrusted or credential-bearing remote rejected' @() 'Cannot parse GitHub repository' -Repository ''
    if ($lastAuditMessage.Contains($remote)) { throw 'Rejected remote value leaked into audit diagnostics.' }
}
foreach ($override in @('fixture/..', './repository', "fixture/repository`n", 'fixture/repository/extra')) {
    Test-AuditCase 'malformed explicit repository rejected' @() 'Repository must use owner/repo form.' -Repository $override
    if ($lastAuditMessage.Contains($override)) { throw 'Rejected repository override leaked into audit diagnostics.' }
}
$auditGitRemote = 'https://github.com/fixture/repository.git'
$auditGitExitCode = 1
Test-AuditCase 'failed remote query cannot use plausible output' @() 'reading remote.origin.url failed' -Repository ''
$auditGitExitCode = 0
$auditGitRemote = ''
Test-AuditCase 'empty remote query rejected' @() 'remote.origin.url is unset' -Repository ''
Test-AuditCase 'previously accepted governance alert remains blocking' @($emptyDeployments, (Get-ApiReply $alerts 0 $approvedJson)) 'Unresolved code-scanning'
Test-AuditCase 'exact maintainer governance baseline passes without deleting reports' @(
    (Get-ApiReply 'repos/strmt7/FlitzZip/deployments' 0 '0'),
    (Get-ApiReply 'repos/strmt7/FlitzZip/code-scanning/alerts*' 0 `
        '[{"number":71,"state":"open","tool":{"name":"Scorecard"},"rule":{"id":"CodeReviewID"}},{"number":73,"state":"open","tool":{"name":"Scorecard"},"rule":{"id":"CIIBestPracticesID"}}]')
) -Repository 'strmt7/FlitzZip'
if ($lastAuditOutput -notlike '*Accepted governance baseline: 2. Raw open alerts retained: 2.*') {
    throw 'Passing audit hid the accepted governance observations.'
}
foreach ($changedIdentity in @(
    '{"number":72,"state":"open","tool":{"name":"Scorecard"},"rule":{"id":"CodeReviewID"}}',
    '{"number":71,"state":"open","tool":{"name":"CodeQL"},"rule":{"id":"CodeReviewID"}}',
    '{"number":71,"state":"open","tool":{"name":"Scorecard"},"rule":{"id":"DangerousWorkflowID"}}',
    '{"number":73,"state":"open","tool":{"name":"Scorecard"},"rule":{"id":"CodeReviewID"}}'
)) {
    Test-AuditCase 'baseline does not admit changed report identities' @(
        (Get-ApiReply 'repos/strmt7/FlitzZip/deployments' 0 '0'),
        (Get-ApiReply 'repos/strmt7/FlitzZip/code-scanning/alerts*' 0 ("[$changedIdentity]"))
    ) 'Unresolved code-scanning alerts are open: 1.' -Repository 'strmt7/FlitzZip'
}
Test-AuditCase 'baseline cannot hide an additional source finding' @(
    (Get-ApiReply 'repos/strmt7/FlitzZip/deployments' 0 '0'),
    (Get-ApiReply 'repos/strmt7/FlitzZip/code-scanning/alerts*' 0 `
        '[{"number":71,"state":"open","tool":{"name":"Scorecard"},"rule":{"id":"CodeReviewID"}},{"number":100,"state":"open","tool":{"name":"CodeQL"},"rule":{"id":"cpp/test-rule"}}]')
) 'Unresolved code-scanning alerts are open: 1.' -Repository 'strmt7/FlitzZip'
Test-AuditCase 'unapproved finding' @($emptyDeployments, (Get-ApiReply $alerts 0 $unapprovedJson)) 'Unresolved code-scanning'
$priorityJson = '[{"number":100,"state":"open","tool":{"name":"CodeQL"},"rule":{"id":"cpp/quality"}},' +
    '{"number":2,"state":"open","tool":{"name":"CodeQL"},"rule":{"id":"cpp/critical","security_severity_level":"critical"}},' +
    '{"number":3,"state":"open","tool":{"name":"CodeQL"},"rule":{"id":"cpp/high","security_severity_level":"high"}}]'
Test-AuditCase 'critical examples precede newer quality alerts' @($emptyDeployments, (Get-ApiReply $alerts 0 $priorityJson)) ("First 12 examples (at most):`n2 CodeQL/cpp/critical no file`n3 CodeQL/cpp/high no file`n100 CodeQL/cpp/quality no file")
Test-AuditCase 'existing deployment' @((Get-ApiReply $deployments 0 '1')) 'deployments are forbidden'
Test-AuditCase 'failed deployments with zero body' @((Get-ApiReply $deployments 1 '0')) 'deployments API failed'
Test-AuditCase 'failed alerts with empty array body' @($emptyDeployments, (Get-ApiReply $alerts 1 '[]')) 'code-scanning API failed'
Test-AuditCase 'failed deployments without body' @((Get-ApiReply $deployments 1 '')) 'deployments API failed'
Test-AuditCase 'failed alerts without body' @($emptyDeployments, (Get-ApiReply $alerts 1 '')) 'code-scanning API failed'
foreach ($invalid in @('', 'invalid', '-1', '999999999999999999999')) {
    Test-AuditCase 'invalid deployments count' @((Get-ApiReply $deployments 0 $invalid)) 'invalid deployment count'
}
Test-AuditCase 'empty alerts response' @($emptyDeployments, (Get-ApiReply $alerts 0 '')) 'empty code-scanning response'
Test-AuditCase 'invalid alerts JSON' @($emptyDeployments, (Get-ApiReply $alerts 0 '{')) 'invalid code-scanning JSON'
foreach ($invalid in @('null', '{}', '0')) {
    Test-AuditCase 'invalid alerts root' @($emptyDeployments, (Get-ApiReply $alerts 0 $invalid)) 'non-array code-scanning response'
}
foreach ($invalid in @('[null]', '[[]]', '[{}]')) {
    Test-AuditCase 'invalid alert record' @($emptyDeployments, (Get-ApiReply $alerts 0 $invalid)) 'invalid code-scanning record'
}
$fullPage = ConvertTo-Json -InputObject @((1..100) | ForEach-Object {
    [pscustomobject]@{ number = $_; state = 'open'; tool = @{ name = 'Scorecard' }; rule = @{ id = 'CodeReviewID' } }
}) -Depth 5 -Compress
$secondPageFinding = $unapprovedJson.Replace('"number":2', '"number":101')
Test-AuditCase 'complete pagination retains every governance finding' @($emptyDeployments, (Get-ApiReply $alerts 0 $fullPage), $emptyAlerts) 'Unresolved code-scanning alerts are open: 100.'
Test-AuditCase 'unapproved finding on second page' @($emptyDeployments, (Get-ApiReply $alerts 0 $fullPage), (Get-ApiReply $alerts 0 $secondPageFinding)) 'Unresolved code-scanning'
Test-AuditCase 'failed second page' @($emptyDeployments, (Get-ApiReply $alerts 0 $fullPage), (Get-ApiReply $alerts 1 '[]')) 'code-scanning API failed'
Test-AuditCase 'repeated page rejects incomplete evidence' @($emptyDeployments, (Get-ApiReply $alerts 0 $fullPage), (Get-ApiReply $alerts 0 $fullPage)) 'duplicate alert'
Test-AuditCase 'duplicate within a page rejected' @($emptyDeployments, (Get-ApiReply $alerts 0 ('[' + ($approvedJson.TrimStart('[').TrimEnd(']')) + ',' + ($approvedJson.TrimStart('[').TrimEnd(']')) + ']'))) 'duplicate alert'
Test-AuditCase 'missing incident state rejected' @($emptyDeployments, (Get-ApiReply $alerts 0 ($unapprovedJson.Replace('"state":"open",', '')))) 'invalid code-scanning record'
foreach ($state in @('fixed', 'dismissed')) {
    $closedJson = $unapprovedJson.Replace('"open"', ('"' + $state + '"'))
    Test-AuditCase 'closed result in open-only query' @($emptyDeployments, (Get-ApiReply $alerts 0 $closedJson)) 'non-open alert'
}
foreach ($state in @('closed', 'unknown', '')) {
    $invalidJson = $unapprovedJson.Replace('"open"', ('"' + $state + '"'))
    Test-AuditCase 'invalid incident state' @($emptyDeployments, (Get-ApiReply $alerts 0 $invalidJson)) 'invalid code-scanning record'
}
Test-AuditCase 'non-string state rejected' @($emptyDeployments, (Get-ApiReply $alerts 0 ($unapprovedJson.Replace('"state":"open"', '"state":["open"]')))) 'invalid code-scanning record'
$historyEndpoint = 'repos/fixture/repository/code-scanning/alerts?per_page=*'
$historyJson = '[{"number":2,"state":"fixed","tool":{"name":"CodeQL"},"rule":{"id":"cpp/test-rule"}},' +
    '{"number":3,"state":"dismissed","tool":{"name":"CodeQL"},"rule":{"id":"cpp/test-rule"},"dismissed_reason":"false positive",' +
    '"dismissed_comment":"private reviewer text must not be exported","most_recent_instance":{"location":{"path":"src/sample.cpp","start_line":12},"commit_sha":"fixture-commit","category":"c-cpp"}}]'
Test-AuditCase 'all-state history preserves closed states' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $historyJson)) -IncludeHistory
Test-AuditCase 'empty complete history' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 '[]')) -IncludeHistory
Test-AuditCase 'unapproved history entry still blocks' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $unapprovedJson)) 'Unresolved code-scanning' -IncludeHistory
Test-AuditCase 'all-state later page retained' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $fullPage), (Get-ApiReply $historyEndpoint 0 ($historyJson.Replace('"number":2', '"number":101').Replace('"number":3', '"number":102')))) 'Unresolved code-scanning alerts are open: 100.' -IncludeHistory
Test-AuditCase 'all-state partial history fails' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $fullPage), (Get-ApiReply $historyEndpoint 1 '[]')) 'code-scanning API failed' -IncludeHistory
Test-AuditCase 'missing history authorization for report' @() 'requires IncludeHistory' -HistoryReportPath 'unused.json'

$currentDismissed = '[{"number":77,"state":"dismissed","tool":{"name":"CodeQL"},"rule":{"id":"cpp/stack-address-escape"},' +
    '"most_recent_instance":{"state":"dismissed","commit_sha":"' + ('a' * 40) + '","location":{"path":"src/sample.cpp"}}}]'
$dismissedEndpoint = 'repos/fixture/repository/code-scanning/alerts?state=dismissed&*'
Test-AuditCase 'current dismissed source blocks without any open alert' @($emptyDeployments, $emptyAlerts) `
    'Active dismissed findings: 1.' -DismissedResponses @((Get-ApiReply $dismissedEndpoint 0 $currentDismissed))
Test-AuditCase 'historical dismissed source is not a current finding' @($emptyDeployments, $emptyAlerts) `
    -DismissedResponses @((Get-ApiReply $dismissedEndpoint 0 ($currentDismissed.Replace(('a' * 40), ('b' * 40)))))
Test-AuditCase 'closed dismissed instance is not currently reproduced' @($emptyDeployments, $emptyAlerts) `
    -DismissedResponses @((Get-ApiReply $dismissedEndpoint 0 ($currentDismissed.Replace('"state":"dismissed","commit_sha"', '"state":"fixed","commit_sha"'))))
Test-AuditCase 'current dismissed source blocks in full history too' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $currentDismissed)) `
    'Active dismissed findings: 1.' -IncludeHistory
Test-AuditCase 'dismissed query failure cannot mean closure' @($emptyDeployments, $emptyAlerts) `
    'code-scanning API failed' -DismissedResponses @((Get-ApiReply $dismissedEndpoint 1 '[]'))
Test-AuditCase 'wrong state in dismissed query rejected' @($emptyDeployments, $emptyAlerts) `
    'non-dismissed alert' -DismissedResponses @((Get-ApiReply $dismissedEndpoint 0 $unapprovedJson))
$dismissedPage = $fullPage.Replace('"state":"open"', '"state":"dismissed"')
Test-AuditCase 'dismissed pagination cannot repeat or hide current findings' @($emptyDeployments, $emptyAlerts) `
    'duplicate alert' -DismissedResponses @((Get-ApiReply $dismissedEndpoint 0 $dismissedPage), (Get-ApiReply $dismissedEndpoint 0 $dismissedPage))

foreach ($invalidAnalysis in @('[]', '{}', '[null]', $auditDefaultSourceAnalysis.Replace('"warning":""', '"warning":"partial coverage"'))) {
    $auditSourceAnalysis = $invalidAnalysis
    $expected = if ($invalidAnalysis -eq '[]') { 'source analyses are unavailable' }
    elseif ($invalidAnalysis -eq '{}') { 'Invalid source-analysis inventory' }
    elseif ($invalidAnalysis -eq '[null]') { 'Invalid source-analysis identity' }
    else { 'incomplete-coverage warnings' }
    Test-AuditCase 'missing or malformed source analysis cannot establish closure' @($emptyDeployments, $emptyAlerts) `
        $expected -SourceAnalysisFailure
}
$auditSourceAnalysis = $auditDefaultSourceAnalysis
$auditBranchExitCode = 1
Test-AuditCase 'failed default-branch API cannot establish source coverage' @($emptyDeployments, $emptyAlerts) `
    'Cannot resolve the default branch' -SourceAnalysisFailure
$auditBranchExitCode = 0
$auditAnalysisExitCode = 1
Test-AuditCase 'failed analysis API cannot use plausible output' @($emptyDeployments, $emptyAlerts) `
    'source-analysis inventory failed' -SourceAnalysisFailure
$auditAnalysisExitCode = 0
$unrelatedAnalysis = @{ tool = 'other'; category = 'unrelated'; commit_sha = ('b' * 40); error = ''; warning = '' }
$auditAnalysisPages[1] = ConvertTo-Json -InputObject @(@(1..100 | ForEach-Object { $unrelatedAnalysis })) -Compress
$auditAnalysisPages[2] = $auditDefaultSourceAnalysis
try {
    Test-AuditCase 'complete source roles are discovered on a later analysis page' @($emptyDeployments, $emptyAlerts)
} finally { $auditAnalysisPages.Clear() }
$staleAnalyses = $auditDefaultSourceAnalysis | ConvertFrom-Json
$staleAnalyses[0].commit_sha = 'b' * 40
$auditSourceAnalysis = ConvertTo-Json -InputObject @($staleAnalyses) -Compress
$cppReuseOutput = '{"codeql_cpp":false,"codeql_hip_host":false,"whole_database":true}'
$cppReuseExitCode = 0

# Purpose: Exercise the actual audit's source-reuse decision without bypassing it through historical reviews.
# Inputs: Only the complete C++ selector CLI and exact prior analysis SHA are accepted.
# Outputs: The selected equivalence fixture; any different command fails the test.
function Invoke-TestCppAnalysisReuse {
    if ($args.Count -ne 8 -or ($args[0..6] -join ' ') -ne '-3 -B -m tools.cpp_security_plan --event push --push-base' -or
        $args[7] -ne ('b' * 40)) { throw 'Unexpected CodeQL equivalence command.' }
    $global:LASTEXITCODE = $cppReuseExitCode
    return $cppReuseOutput
}
Set-Alias -Name py -Value Invoke-TestCppAnalysisReuse -Scope Script
try {
    $reusedFinding = $currentDismissed.Replace(('a' * 40), ('b' * 40)).Replace(
        '"state":"dismissed","commit_sha"', '"category":"/language:c-cpp","state":"dismissed","commit_sha"')
    Test-AuditCase 'unchanged-input CodeQL reuse keeps reproduced dismissed findings blocking' @($emptyDeployments, $emptyAlerts) `
        'Active dismissed findings: 1.' -DismissedResponses @((Get-ApiReply $dismissedEndpoint 0 $reusedFinding))
    $cppReuseExitCode = 1
    Test-AuditCase 'failed selector cannot admit plausible unchanged-input output' @($emptyDeployments, $emptyAlerts) `
        'Cannot establish CodeQL source/configuration equivalence' -SourceAnalysisFailure
    $cppReuseExitCode = 0
    $auditCheckoutCommit = 'b' * 40
    Test-AuditCase 'reuse cannot compare inputs against a different checkout commit' @($emptyDeployments, $emptyAlerts) `
        'requires the requested commit at checkout HEAD' -Commit ('a' * 40) -SourceAnalysisFailure
    $auditCheckoutCommit = 'a' * 40
    foreach ($cppReuseOutput in @('{"codeql_cpp":true,"codeql_hip_host":true,"whole_database":true}',
            '{"codeql_cpp":false,"codeql_hip_host":false,"whole_database":1}', '{}')) {
        Test-AuditCase 'changed or unverified inputs cannot reuse CodeQL closure' @($emptyDeployments, $emptyAlerts) `
            'stale for changed native/query inputs' -SourceAnalysisFailure
    }
} finally {
    Remove-Item -LiteralPath Alias:py
    $cppReuseExitCode = 0
    $auditCheckoutCommit = 'a' * 40
    $auditSourceAnalysis = $auditDefaultSourceAnalysis
}
$staleAnalyses = $auditDefaultSourceAnalysis | ConvertFrom-Json
$staleAnalyses[2].commit_sha = 'b' * 40
$auditSourceAnalysis = ConvertTo-Json -InputObject @($staleAnalyses) -Compress
Test-AuditCase 'DevSkim requires the requested commit' @($emptyDeployments, $emptyAlerts) `
    'DevSkim analysis does not cover' -SourceAnalysisFailure
$auditSourceAnalysis = $auditDefaultSourceAnalysis

# Purpose: Reject any attempted invocation of the retired source admission path.
# Inputs: Historically accepted/malformed output, status and snapshot-count fixtures.
# Outputs: Throws on invocation; every actual audit must decide closure without consulting these fixtures.
function Invoke-TestSourceReview {
    throw "A completion audit must never consult source admission: output=$sourceReply, status=$sourceExitCode, count=$sourceSnapshotCount."
}
$sourceCommit = 'a' * 40
$sourceExitCode = 0
$sourceSnapshotCount = 1
$sourceReply = '[77]'
$sourceJson = '[{"number":77,"state":"open","tool":{"name":"devskim"},"rule":{"id":"DS121708"}}]'
Set-Alias -Name py -Value Invoke-TestSourceReview -Scope Script
try {
    Test-AuditCase 'historically approved source remains blocking' @($emptyDeployments, (Get-ApiReply $alerts 0 $sourceJson)) 'Unresolved code-scanning alerts are open: 1.' -Commit $sourceCommit
    $sourceSnapshotCount = 2
    $mixedJson = $sourceJson.TrimEnd(']') + ',' + $unapprovedJson.TrimStart('[')
    Test-AuditCase 'all producers remain blocking despite historical approval' @($emptyDeployments, (Get-ApiReply $alerts 0 $mixedJson)) 'Unresolved code-scanning alerts are open: 2.' -Commit $sourceCommit
    $sourceSnapshotCount = 1
    foreach ($invalidReply in @('[2]', '["77"]', '77', '{}', 'null', '[77,77]')) {
        $sourceReply = $invalidReply
        Test-AuditCase 'admission output cannot influence actual closure' @($emptyDeployments, (Get-ApiReply $alerts 0 $sourceJson)) 'Unresolved code-scanning alerts are open: 1.' -Commit $sourceCommit
    }
    $sourceReply = '[77]'
    $sourceExitCode = 1
    Test-AuditCase 'admission status cannot influence actual closure' @($emptyDeployments, (Get-ApiReply $alerts 0 $sourceJson)) 'Unresolved code-scanning alerts are open: 1.' -Commit $sourceCommit
} finally {
    Remove-Item -LiteralPath Alias:py
}

# Purpose: Exercise the authorized exact-review decision without consulting historical cohorts.
# Inputs: The real audit CLI arguments and retained raw snapshot, with controlled matcher responses.
# Outputs: Bounded fixture output/status; a wrong snapshot, repository or command fails the test.
function Invoke-TestCurrentReview {
    if ($args.Count -ne 11 -or ($args[0..4] -join ' ') -ne '-3 -B -m tools.scanner_metadata_review --hosted-alerts' -or
            $args[6] -ne '--commit' -or $args[7] -ne ('a' * 40) -or $args[8] -ne '--current-reviews' -or
            $args[9] -ne '--repository' -or $args[10] -ne 'fixture/repository') {
        throw 'Unexpected current finding review command.'
    }
    $snapshot = Get-Content -LiteralPath $args[5] -Raw | ConvertFrom-Json
    $incident = @($snapshot | Where-Object number -eq 77)
    if ($snapshot.Count -ne $currentSnapshotCount -or $incident.Count -ne 1 -or
            $incident[0].state -ne 'open' -or $incident[0].tool.version -ne 'fixture-version') {
        throw 'Current finding review lost raw report identity or state.'
    }
    $global:LASTEXITCODE = $currentReviewExitCode
    return $currentReviewReply
}
$currentReviewExitCode = 0
$currentSnapshotCount = 1
$currentReviewReply = '{"reviewed_findings":[77]}'
$reviewableJson = '[{"number":77,"state":"open","tool":{"name":"CodeQL","version":"fixture-version"},"rule":{"id":"cpp/test-rule"}}]'
$emptyDismissed = Get-ApiReply $dismissedEndpoint 0 '[]'
Set-Alias -Name py -Value Invoke-TestCurrentReview -Scope Script
try {
    Test-AuditCase 'current exact false positive passes with raw report retained' @($emptyDeployments, (Get-ApiReply $alerts 0 $reviewableJson))
    if (-not $lastAuditOutput.Contains('Raw open alerts retained: 1.')) { throw 'Reviewed raw finding disappeared from audit output.' }
    $currentSnapshotCount = 2
    $mixedReviewable = $reviewableJson.TrimEnd(']') + ',' + $unapprovedJson.TrimStart('[')
    Test-AuditCase 'exact review leaves every other report blocking' @($emptyDeployments, (Get-ApiReply $alerts 0 $mixedReviewable)) `
        'Unresolved code-scanning alerts are open: 1.'
    $currentSnapshotCount = 1
    $currentReviewReply = '{"reviewed_findings":[]}'
    Test-AuditCase 'expired exact review keeps source blocking' @($emptyDeployments, (Get-ApiReply $alerts 0 $reviewableJson)) `
        'Unresolved code-scanning alerts are open: 1.'
    foreach ($currentReviewReply in @('{"reviewed_findings":[2]}', '{"reviewed_findings":["77"]}',
            '{"reviewed_findings":[77,77]}', '{"reviewed_findings":77}', '{"reviewed_findings":null}',
            '{"reviewed_findings":[77],"extra":true}', '{"reviewed_metadata":[77]}')) {
        Test-AuditCase 'unbound or malformed review decision cannot pass' @($emptyDeployments, (Get-ApiReply $alerts 0 $reviewableJson)) `
            'Current finding review returned' -DismissedResponses @($emptyDismissed)
    }
    $currentReviewReply = '{"reviewed_findings":[77]}'
    $currentReviewExitCode = 1
    Test-AuditCase 'failed matcher cannot admit plausible exact decision' @($emptyDeployments, (Get-ApiReply $alerts 0 $reviewableJson)) `
        'Current finding review failed' -DismissedResponses @($emptyDismissed)
} finally {
    Remove-Item -LiteralPath Alias:py
}

$reportRoot = Join-Path ([IO.Path]::GetTempPath()) ('flitzzip-history-audit-' + [Guid]::NewGuid().ToString('N'))
$reportPath = Join-Path $reportRoot 'history.json'
try {
    Test-AuditCase 'history report export' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $historyJson)) -IncludeHistory -HistoryReportPath $reportPath
    $report = Get-Content -LiteralPath $reportPath -Raw | ConvertFrom-Json
    if ($report.schema_version -ne 1 -or $report.total -ne 2 -or $report.open -ne 0 -or
        $report.fixed -ne 1 -or $report.dismissed -ne 1 -or $report.rules.Count -ne 1 -or
        $report.incidents.Count -ne 2 -or $report.incidents[1].analysis_commit -ne 'fixture-commit' -or
        $report.incidents[1].path -ne 'src/sample.cpp' -or $report.incidents[1].line -ne 12 -or
        (Get-Content -LiteralPath $reportPath -Raw).Contains('private reviewer text')) {
        throw 'History report lost evidence, conflated states, or exported private reviewer text.'
    }
    $bytesBefore = [IO.File]::ReadAllBytes($reportPath)
    Test-AuditCase 'existing report cannot be overwritten' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $historyJson)) 'already exists' -IncludeHistory -HistoryReportPath $reportPath
    if ([Convert]::ToBase64String([IO.File]::ReadAllBytes($reportPath)) -ne [Convert]::ToBase64String($bytesBefore)) {
        throw 'An existing history report was changed.'
    }
    $blockedPath = Join-Path $reportRoot 'blocked.json'
    Test-AuditCase 'blocked audit retains history evidence' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $unapprovedJson)) 'Unresolved code-scanning' -IncludeHistory -HistoryReportPath $blockedPath
    if (-not (Test-Path -LiteralPath $blockedPath -PathType Leaf)) { throw 'Blocked history evidence was lost.' }
    Test-AuditCase 'non-JSON report rejected' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $historyJson)) '.json extension' -IncludeHistory -HistoryReportPath (Join-Path $reportRoot 'invalid.txt')
    Push-Location $reportRoot
    try {
        $auditGitRemote = 'https://github.com/fixture/repository.git'
        Test-AuditCase 'auto repository stays checkout-bound from another folder' @($emptyDeployments, $emptyAlerts) -Repository ''
        Test-AuditCase 'relative report follows PowerShell location' @($emptyDeployments, (Get-ApiReply $historyEndpoint 0 $historyJson)) -IncludeHistory -HistoryReportPath 'nested-relative/history.json'
        if (-not (Test-Path -LiteralPath (Join-Path $reportRoot 'nested-relative/history.json') -PathType Leaf)) {
            throw 'Relative history report was not created under the caller PowerShell location.'
        }
    } finally {
        Pop-Location
    }
} finally {
    # This UUID path was created only by these fixtures; never remove caller-supplied paths.
    $resolvedRoot = [IO.Path]::GetFullPath($reportRoot)
    $temporaryParent = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd([IO.Path]::DirectorySeparatorChar)
    if ([IO.Path]::GetDirectoryName($resolvedRoot) -ne $temporaryParent) {
        throw 'History fixture cleanup escaped its temporary parent.'
    }
    if (Test-Path -LiteralPath $resolvedRoot) { Remove-Item -LiteralPath $resolvedRoot -Recurse -Force }
}
try {
    foreach ($state in @('pending', 'failure', 'error')) {
        $changed = @($auditDeepSourceStatuses) + @(@{ id = 99; context = 'DeepSource: Python'; state = $state
            creator = @{ login = 'deepsource-io[bot]'; type = 'Bot' }
            target_url = 'https://app.deepsource.com/gh/fixture/repository/run/11111111-1111-4111-8111-111111111111/python/' })
        $auditDeepSourcePages[1] = ConvertTo-Json -InputObject $changed -Depth 4 -Compress
        Test-AuditCase "latest DeepSource $state defeats old success" @($emptyDeployments, $emptyAlerts) 'DeepSource analysis is missing or not successful' -DeepSourceFailure
    }
    $auditDeepSourcePages[1] = ConvertTo-Json -InputObject @($auditDeepSourceStatuses[0..3]) -Depth 4 -Compress
    Test-AuditCase 'missing DeepSource analyzer' @($emptyDeployments, $emptyAlerts) 'DeepSource analysis is missing or not successful' -DeepSourceFailure
    foreach ($mutation in @('producer', 'state', 'url', 'duplicate', 'id')) {
        # Windows PowerShell decorates parsed array roots; enumerate members before mutating and reserializing.
        $changed = @(foreach ($entry in ($auditDefaultDeepSourceJson | ConvertFrom-Json)) { $entry })
        switch ($mutation) {
            'producer' { $changed[0].creator.login = 'unrelated-producer' }
            'state' { $changed[0].state = 'skipped' }
            'url' { $changed[0].target_url = $changed[0].target_url.Replace('fixture/repository', 'foreign/repository') }
            'duplicate' { $changed += $changed[0] }
            'id' { $changed[0].id = $true }
        }
        $auditDeepSourcePages[1] = ConvertTo-Json -InputObject $changed -Depth 4 -Compress
        $expected = switch ($mutation) {
            { $_ -in @('producer', 'state') } { 'invalid state or producer' }
            'url' { 'expected repository and analyzer run' }
            default { 'malformed or duplicated' }
        }
        Test-AuditCase "DeepSource rejects $mutation evidence" @($emptyDeployments, $emptyAlerts) $expected -DeepSourceFailure
    }
    $auditDeepSourcePages[1] = '{}'
    Test-AuditCase 'DeepSource non-array response' @($emptyDeployments, $emptyAlerts) 'non-array DeepSource commit statuses' -DeepSourceFailure
    $auditDeepSourceExitCode = 1
    Test-AuditCase 'DeepSource API failure' @($emptyDeployments, $emptyAlerts) 'GitHub DeepSource status API failed' -DeepSourceFailure
    $auditDeepSourceExitCode = 0
    $auditDeepSourcePages.Clear()
    $padding = @(for ($statusId = 10; $statusId -lt 110; $statusId++) { @{ id = $statusId; context = 'unrelated CI' } })
    $auditDeepSourcePages[1] = ConvertTo-Json -InputObject $padding -Compress
    $auditDeepSourcePages[2] = $auditDefaultDeepSourceJson
    Test-AuditCase 'DeepSource statuses beyond first page' @($emptyDeployments, $emptyAlerts)
} finally {
    $auditDeepSourcePages.Clear()
    $auditDeepSourceExitCode = 0
}
$global:LASTEXITCODE = 0
Write-Output "Post-push audit offline regression tests passed ($auditScenarioCount scenarios)."
