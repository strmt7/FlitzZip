# Genuine stock database create/readback tests. No msiexec, registration, repair or signing.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or -not $IsWindows -or
    $PSVersionTable.PSEdition -cne 'Core') {
    throw 'Development MSI test requires standard hosted Windows.'
}
Import-Module (Join-Path $PSScriptRoot 'msi_database.psm1') -Force
Import-Module (Join-Path $PSScriptRoot 'msi_development_database.psm1') -Force

function Assert-DevelopmentMsi {
    param([bool]$Condition, [string]$Label)
    if (-not $Condition) { throw "Development MSI contract failed: $Label" }
}
function Assert-DevelopmentMsiRejected {
    param([scriptblock]$Action, [string]$Expected)
    $message = ''
    try { & $Action | Out-Null } catch { $message = $_.Exception.Message }
    Assert-DevelopmentMsi ($message.Contains($Expected)) 'expected refusal'
}
# Retain a bounded typed observation of the original failing stock call.
# Only already pinned authored roles and fixed source positions may be named.
function Get-DevelopmentMsiFailure {
    param([Parameter(Mandatory)][Management.Automation.ErrorRecord]$Failure)
    $knownPaths = [ordered]@{
        author = (Join-Path $PSScriptRoot 'msi_development_database.psm1')
        test = (Join-Path $PSScriptRoot 'test_msi_development_database.ps1')
    }
    $knownFunctions = @('Invoke-FlitzMsiDevelopmentSql', 'Add-FlitzMsiDevelopmentTable',
        'Set-FlitzMsiDevelopmentSummary', 'Assert-FlitzMsiDevelopmentRoot',
        'Get-FlitzMsiDevelopmentGuid', 'New-FlitzMsiDevelopmentDatabase', '<ScriptBlock>')
    $operationLines = [ordered]@{
        '11' = 'ViewOpen'; '13' = 'ViewExecuteNoRecord'; '18' = 'RecordCreate'; '19' = 'RecordCreate'
        '24' = 'RecordIntegerData'; '25' = 'RecordIntegerData'; '27' = 'RecordStringData'; '28' = 'RecordStringData'
        '31' = 'ViewExecuteRecord'; '34' = 'RecordRelease'; '36' = 'ViewClose'; '37' = 'ViewRelease'
        '94' = 'SummaryOpen'; '110' = 'SummaryProperty'; '111' = 'SummaryProperty'; '113' = 'SummaryPersist'
        '115' = 'SummaryRelease'; '179' = 'InstallerCreate'; '181' = 'DatabaseOpen'; '182' = 'DatabaseOpen'
        '286' = 'DatabaseCommit'; '289' = 'OwnerRelease'
    }
    $tableLines = [ordered]@{
        '183' = 'Property'; '194' = 'Directory'; '201' = 'Component'; '206' = 'Feature'
        '211' = 'FeatureComponents'; '216' = 'File'; '219' = 'Media'; '222' = 'Registry'; '226' = 'Shortcut'
        '230' = 'Upgrade'; '234' = 'LaunchCondition'; '237' = 'AppSearch'; '240' = 'Signature'
        '241' = 'RegLocator'; '244' = 'CustomAction'; '247' = 'InstallUISequence'; '257' = 'InstallExecuteSequence'
    }
    $stack = [string]$Failure.ScriptStackTrace
    $stackTruncated = $stack.Length -gt 16384
    $entries = @()
    if (-not $stackTruncated) { $entries = @($stack -split '\r?\n') }
    if ($entries.Count -gt 16) { $stackTruncated = $true }
    $frames = [Collections.Generic.List[object]]::new()
    $unknown = 0
    foreach ($entry in ($entries | Select-Object -First 16)) {
        $match = [regex]::Match($entry, '^at (?<name>[^,]{1,100}), (?<path>.+): line (?<line>[1-9][0-9]{0,5})$')
        $role = $null
        if ($match.Success) {
            foreach ($key in $knownPaths.Keys) {
                if ($match.Groups['path'].Value -ieq $knownPaths[$key]) { $role = $key; break }
            }
        }
        if ($null -ne $role -and $match.Groups['name'].Value -cin $knownFunctions) {
            $frames.Add([ordered]@{ role = $role; name = $match.Groups['name'].Value;
                line = [int]$match.Groups['line'].Value })
        } else { $unknown += 1 }
    }
    $invocation = $null
    if ($null -ne $Failure.InvocationInfo) {
        $info = $Failure.InvocationInfo
        foreach ($key in $knownPaths.Keys) {
            if ($info.ScriptName -ieq $knownPaths[$key] -and $info.ScriptLineNumber -gt 0 -and
                $info.ScriptLineNumber -le 100000 -and $info.OffsetInLine -ge 0 -and $info.OffsetInLine -le 100000) {
                $invocation = [ordered]@{ role = $key; line = [int]$info.ScriptLineNumber; column = [int]$info.OffsetInLine }
                break
            }
        }
    }
    $operation = 'UNMAPPED'
    $table = 'UNMAPPED'
    foreach ($position in (@($invocation) + @($frames.ToArray()))) {
        if ($null -eq $position -or $position.role -cne 'author') { continue }
        $key = [string]$position.line
        if ($operation -ceq 'UNMAPPED' -and $operationLines.Contains($key)) { $operation = $operationLines[$key] }
        if ($table -ceq 'UNMAPPED' -and $tableLines.Contains($key)) { $table = $tableLines[$key] }
    }
    $chain = [Collections.Generic.List[object]]::new()
    $ex = $Failure.Exception
    while ($null -ne $ex -and $chain.Count -lt 8) {
        $class = switch -CaseSensitive ($ex.GetType().FullName) {
            'System.Runtime.InteropServices.COMException' { 'COM' }
            'System.Management.Automation.MethodInvocationException' { 'METHOD' }
            'System.Reflection.TargetInvocationException' { 'REFLECTION' }
            'System.Management.Automation.RuntimeException' { 'RUNTIME' }
            'System.InvalidOperationException' { 'INVALID_OPERATION' }
            default { 'OTHER' }
        }
        $chain.Add([ordered]@{ class = $class; hresult = [int]$ex.HResult })
        $ex = $ex.InnerException
    }
    return [ordered]@{ state = 'OBSERVED_ORIGINAL_AUTHOR_FAILURE'; operation = $operation; table = $table;
        invocation = $invocation; frames = $frames.ToArray(); unknownFrames = $unknown;
        stackTruncated = $stackTruncated; errorChain = $chain.ToArray(); chainTruncated = ($null -ne $ex) }
}
function Get-DevelopmentMsiSummary {
    param([string]$Path)
    $installer = $database = $summary = $null
    try {
        $installer = New-Object -ComObject WindowsInstaller.Installer
        $database = $installer.GetType().InvokeMember('OpenDatabase', 'InvokeMethod', $null, $installer, @($Path, [int]0))
        $summary = $database.GetType().InvokeMember('SummaryInformation', 'GetProperty', $null, $database, @([int]0))
        $result = [ordered]@{}
        foreach ($id in @(1, 2, 7, 9, 14, 15, 18, 19)) {
            $result[[string]$id] = $summary.GetType().InvokeMember('Property', 'GetProperty', $null, $summary, @([int]$id))
        }
        return $result
    } finally {
        foreach ($owner in @($summary, $database, $installer)) {
            if ($owner) { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($owner) }
        }
    }
}
function Get-DevelopmentMsiFilePin {
    param([string]$Path)
    $item = Get-Item -LiteralPath $Path
    Assert-DevelopmentMsi (-not $item.PSIsContainer -and -not ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -and
        $item.Length -le 4MB) 'bounded ordinary development file'
    $before = $item.Length
    $bytes = [IO.File]::ReadAllBytes($item.FullName)
    $after = Get-Item -LiteralPath $Path
    Assert-DevelopmentMsi ($bytes.Length -eq $before -and $after.Length -eq $before -and
        $after.LastWriteTimeUtc -eq $item.LastWriteTimeUtc) 'stable development file'
    return [ordered]@{ bytes = $bytes.Length; sha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant() }
}

$temp = (Get-Item -LiteralPath $env:RUNNER_TEMP).FullName
$root = Join-Path $temp ('flitz-msi-contract-' + [Guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $root
Assert-DevelopmentMsiRejected { New-FlitzMsiDevelopmentDatabase -Root $temp -Confirm:$false } 'fresh owned empty'
$preview = @(New-FlitzMsiDevelopmentDatabase -Root $root -WhatIf -Confirm:$false)
Assert-DevelopmentMsi ($preview.Count -eq 0 -and
    @([IO.Directory]::EnumerateFileSystemEntries($root)).Count -eq 0) 'outer WhatIf leaves root empty'
$authorModule = @(Get-Module -Name 'msi_development_database')
Assert-DevelopmentMsi ($authorModule.Count -eq 1 -and
    $authorModule[0].Path -ceq (Join-Path $PSScriptRoot 'msi_development_database.psm1')) 'exact private author module'
$summaryPreview = & ($authorModule[0]) {
    Set-FlitzMsiDevelopmentSummary -Database $null -PackageCode '{00000000-0000-0000-0000-000000000000}' -WhatIf -Confirm:$false
}
Assert-DevelopmentMsi ($summaryPreview -is [bool] -and -not $summaryPreview -and
    @([IO.Directory]::EnumerateFileSystemEntries($root)).Count -eq 0) 'summary WhatIf refuses before COM'
try { $items = @(New-FlitzMsiDevelopmentDatabase -Root $root -Confirm:$false) }
catch {
    $observed = Get-DevelopmentMsiFailure -Failure $_
    Write-Output ('FLITZ_MSI_DEVELOPMENT_COM_HOLD ' + (ConvertTo-Json -InputObject $observed -Depth 6 -Compress))
    exit 78
}
Assert-DevelopmentMsi ($items.Count -eq 2 -and $items[0].generation -eq 1 -and $items[1].generation -eq 2) 'two fixtures'
Assert-DevelopmentMsi ($items[0].upgradeCode -ceq $items[1].upgradeCode -and $items[0].product -cne $items[1].product -and
    $items[0].packageCode -cne $items[1].packageCode) 'exact shared lineage and distinct product/package identities'
Assert-DevelopmentMsi ($items[0].upgradeCode -cne '{8E0D80F6-859D-4FE9-B082-F0D8048A8B57}') 'isolated non-product family'
$results = @()
$priorComponents = $null
foreach ($fixture in $items) {
    $path = $fixture.path
    $before = Get-DevelopmentMsiFilePin -Path $path
    $raw = [IO.File]::ReadAllBytes($path)
    Assert-DevelopmentMsi ([Convert]::ToHexString($raw[0..7]) -ceq 'D0CF11E0A1B11AE1') 'compound-file signature'
    # Existing real production upgrade reader defaults remain unchanged; a
    # development fixture can only pass with its own explicitly bound family.
    Assert-DevelopmentMsiRejected { Assert-MsiUpgradeContract -Path $path } 'Installer lineage'
    Assert-DevelopmentMsiRejected { Assert-MsiDevelopmentUpgradeContract -Path $path `
        -ExpectedUpgradeCode '{8E0D80F6-859D-4FE9-B082-F0D8048A8B57}' } 'Development MSI family policy'
    Assert-DevelopmentMsiRejected { Assert-MsiDevelopmentUpgradeContract -Path $fixture.payload `
        -ExpectedUpgradeCode $fixture.upgradeCode } 'Development MSI fixture path'
    $properties = Assert-MsiDevelopmentUpgradeContract -Path $path -ExpectedUpgradeCode $fixture.upgradeCode
    Assert-DevelopmentMsi ($properties.ProductCode -ceq $fixture.product -and
        $properties.ProductVersion -ceq $fixture.version -and $properties.ProductLanguage -ceq '1033') 'actual product metadata'
    $summary = Get-DevelopmentMsiSummary -Path $path
    Assert-DevelopmentMsi ($summary['1'] -eq 1252 -and $summary['2'] -ceq 'Installation Database' -and
        $summary['7'] -ceq 'x64;1033' -and $summary['9'] -ceq $fixture.packageCode -and
        $summary['14'] -eq 200 -and $summary['15'] -eq 0 -and $summary['18'] -ceq 'Flitz original database development tool' -and
        $summary['19'] -eq 0) 'actual package summary'
    $expectedCounts = [ordered]@{
        Property = 9; Directory = 5; Component = 3; Feature = 3; FeatureComponents = 3; File = 1; Media = 1
        Registry = 2; Shortcut = 2; Upgrade = 2; LaunchCondition = 1; AppSearch = 1; Signature = 0
        RegLocator = 1; CustomAction = 1; InstallUISequence = 8; InstallExecuteSequence = 24
    }
    $tables = @{}
    foreach ($table in $expectedCounts.Keys) {
        $rows = @(Get-MsiTable -Path $path -Table $table)
        Assert-DevelopmentMsi ($rows.Count -eq $expectedCounts[$table]) "actual $table roster"
        $tables[$table] = $rows
    }
    $dir = @($tables.Directory | Where-Object Directory -CEQ 'INSTALL_ROOT')
    Assert-DevelopmentMsi ($dir.Count -eq 1 -and $dir[0].Directory_Parent -ceq 'ProgramFiles64Folder' -and
        $dir[0].DefaultDir -ceq 'FLTZSYN|Flitz Synthetic Fixture:.') 'actual loose source and target directory'
    $components = @($tables.Component | Sort-Object Component | ForEach-Object { "$($_.Component)|$($_.ComponentId)|$($_.KeyPath)" })
    Assert-DevelopmentMsi (@($components | Select-Object -Unique).Count -eq 3) 'unique actual components'
    if ($priorComponents) { Assert-DevelopmentMsi (($components -join '|') -ceq ($priorComponents -join '|')) 'component identity across upgrade' }
    $priorComponents = $components
    Assert-DevelopmentMsi (@($tables.Feature | Where-Object { $_.Feature -ceq 'Main' -and $_.Level -ceq '1' }).Count -eq 1 -and
        @($tables.Feature | Where-Object { $_.Feature -in @('DesktopShortcut', 'StartMenuShortcut') -and $_.Level -ceq '200' }).Count -eq 2 -and
        @($tables.FeatureComponents | Where-Object { $_.Feature_ -ceq 'Main' -and $_.Component_ -ceq 'PayloadComponent' }).Count -eq 1) 'actual optional feature topology'
    $file = $tables.File[0]
    $payload = [IO.File]::ReadAllBytes($fixture.payload)
    $expected = [Text.Encoding]::ASCII.GetBytes("Flitz inert fixture generation $($fixture.generation)." + [char]10)
    Assert-DevelopmentMsi ([Convert]::ToHexString($payload) -ceq [Convert]::ToHexString($expected) -and
        $file.FileName -ceq 'payload.txt' -and [int]$file.FileSize -eq $payload.Length -and
        [int]$file.Attributes -eq 8704 -and $file.Sequence -ceq '1') 'actual loose vital payload'
    Assert-DevelopmentMsi ($tables.Media[0].LastSequence -ceq '1' -and $tables.Media[0].Cabinet -ceq '') 'actual media'
    Assert-DevelopmentMsi (@($tables.Shortcut | Where-Object { $_.Target -ceq '[#PayloadFile]' -and $_.WkDir -ceq 'INSTALL_ROOT' }).Count -eq 2 -and
        @($tables.Shortcut | Where-Object { $_.Directory_ -in @('DesktopFolder', 'ProgramMenuFolder') }).Count -eq 2) 'actual context shortcuts'
    Assert-DevelopmentMsi (@($tables.CustomAction | Where-Object { $_.Type -ceq '51' -and $_.Source -ceq 'ARPINSTALLLOCATION' }).Count -eq 1) 'no executable custom action'
    Assert-DevelopmentMsi (@(Get-MsiRelatedProduct -UpgradeCode $fixture.upgradeCode).Count -eq 0) 'no registered synthetic product'
    $after = Get-DevelopmentMsiFilePin -Path $path
    Assert-DevelopmentMsi ($before.sha256 -ceq $after.sha256 -and $before.bytes -eq $after.bytes) 'unchanged read-only MSI'
    $results += [ordered]@{ generation = $fixture.generation; version = $fixture.version; database = $after;
        payload = (Get-DevelopmentMsiFilePin -Path $fixture.payload); tables = $expectedCounts.Count }
}
Assert-DevelopmentMsiRejected { New-FlitzMsiDevelopmentDatabase -Root $root -Confirm:$false } 'fresh owned empty'
Assert-DevelopmentMsi (@([IO.Directory]::EnumerateFileSystemEntries($root)).Count -eq 2) 'closed two fixture directories'
foreach ($folder in @('v1', 'v2')) {
    $names = @(Get-ChildItem -LiteralPath (Join-Path $root $folder) | Select-Object -ExpandProperty Name | Sort-Object)
    Assert-DevelopmentMsi (($names -join '|') -ceq 'fixture.msi|payload.txt') 'closed two exact package roles'
}
Write-Output ('FLITZ_MSI_DEVELOPMENT_DATABASE ' + ([ordered]@{ state = 'OBSERVED_TWO_STOCK_DATABASES';
    packages = $results; preview = 'TWO_REFUSALS_NO_MUTATION'; install = 'NO'; signing = 'NO'; wix = 'NO'; retail = 'UNASSESSED' } | ConvertTo-Json -Depth 6 -Compress))
