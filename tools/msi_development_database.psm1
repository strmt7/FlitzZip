# Original development-only stock Windows Installer database authoring.
# No install, registration, repair, WiX, downloaded SDK, signing or retail package claim.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Invoke-FlitzMsiDevelopmentSql {
    param([Parameter(Mandatory)][object]$Database, [Parameter(Mandatory)][string]$Sql,
        [AllowNull()][object]$Installer = $null, [AllowNull()][object[]]$Values = $null)
    $view = $record = $null
    try {
        $view = $Database.GetType().InvokeMember('OpenView', 'InvokeMethod', $null, $Database, @($Sql))
        if ($null -eq $Values) {
            $null = $view.GetType().InvokeMember('Execute', 'InvokeMethod', $null, $view, $null)
        } else {
            if ($null -eq $Installer -or $Values.Count -lt 1 -or $Values.Count -gt 32) {
                throw 'Invalid bounded development MSI record.'
            }
            $record = $Installer.GetType().InvokeMember('CreateRecord', 'InvokeMethod', $null, $Installer,
                @([int]$Values.Count))
            for ($i = 0; $i -lt $Values.Count; ++$i) {
                $value = $Values[$i]
                if ($null -eq $value) { continue }
                if ($value -is [int]) {
                    $null = $record.GetType().InvokeMember('IntegerData', 'SetProperty', $null, $record,
                        @([int]($i + 1), $value))
                } elseif ($value -is [string] -and $value.Length -le 1024 -and $value -cmatch '^[ -~]*$') {
                    $null = $record.GetType().InvokeMember('StringData', 'SetProperty', $null, $record,
                        @([int]($i + 1), $value))
                } else { throw 'Invalid development MSI field.' }
            }
            $null = $view.GetType().InvokeMember('Execute', 'InvokeMethod', $null, $view, @($record))
        }
    } finally {
        if ($record) { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($record) }
        if ($view) {
            try { $null = $view.GetType().InvokeMember('Close', 'InvokeMethod', $null, $view, $null) }
            finally { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($view) }
        }
    }
}

# The only caller supplies fixed original table definitions. Identifiers and
# column types are closed; data values use the stock parameter-record interface.
function Add-FlitzMsiDevelopmentTable {
    param([object]$Database, [object]$Installer, [string]$Name, [string[]]$ColumnSpecs,
        [string[]]$Keys, [AllowEmptyCollection()][object[]]$Rows)
    if ($Name -cnotmatch '^[A-Za-z][A-Za-z0-9_]{0,71}$' -or
        $ColumnSpecs.Count -lt 1 -or $ColumnSpecs.Count -gt 32 -or
        $Keys.Count -lt 1 -or $Keys.Count -gt $ColumnSpecs.Count -or $Rows.Count -gt 128) {
        throw 'Invalid development MSI table geometry.'
    }
    $quoted = [string][char]96
    $columns = @()
    $schema = @()
    foreach ($spec in $ColumnSpecs) {
        $parts = $spec.Split(':', 2)
        if ($parts.Count -ne 2 -or $parts[0] -cnotmatch '^[A-Za-z][A-Za-z0-9_]{0,71}$' -or
            $parts[1] -cnotmatch '^(?:CHAR\([1-9][0-9]{0,2}\)|LONGCHAR|SHORT|LONG)(?: NOT NULL)?(?: LOCALIZABLE)?$' -or
            $parts[0] -cin $columns) {
            throw 'Invalid development MSI column definition.'
        }
        $columns += $parts[0]
        $schema += ($quoted + $parts[0] + $quoted + ' ' + $parts[1])
    }
    if (@($Keys | Select-Object -Unique).Count -ne $Keys.Count -or
        @($Keys | Where-Object { $_ -cnotin $columns }).Count -ne 0) {
        throw 'Invalid development MSI primary key.'
    }
    $keySql = ($Keys | ForEach-Object { $quoted + $_ + $quoted }) -join ','
    $table = $quoted + $Name + $quoted
    Invoke-FlitzMsiDevelopmentSql -Database $Database -Sql ('CREATE TABLE ' + $table + ' (' +
        ($schema -join ', ') + ' PRIMARY KEY ' + $keySql + ')')
    $names = ($columns | ForEach-Object { $quoted + $_ + $quoted }) -join ','
    $parameters = (@('?') * $columns.Count) -join ','
    $query = 'INSERT INTO ' + $table + ' (' + $names + ') VALUES (' + $parameters + ')'
    foreach ($row in $Rows) {
        if ($row -isnot [hashtable] -or $row.Count -ne 1 -or -not $row.ContainsKey('Values') -or
            $row['Values'].Count -ne $Columns.Count) {
            throw 'Invalid development MSI row geometry.'
        }
        Invoke-FlitzMsiDevelopmentSql -Database $Database -Sql $query -Installer $Installer -Values $row['Values']
    }
}

function Set-FlitzMsiDevelopmentSummary {
    [CmdletBinding(SupportsShouldProcess=$true, ConfirmImpact='Medium')]
    param([object]$Database, [string]$PackageCode)
    if (-not $PSCmdlet.ShouldProcess('Set summary metadata on the admitted synthetic MSI database',
        'Set summary metadata on the admitted synthetic MSI database?', 'Flitz synthetic MSI development')) {
        return $false
    }
    $summary = $null
    try {
        $summary = $Database.GetType().InvokeMember('SummaryInformation', 'GetProperty', $null, $Database, @([int]16))
        $fields = [ordered]@{
            '1' = [int]1252
            '2' = 'Installation Database'
            '3' = 'Flitz synthetic MSI development fixture'
            '4' = 'Flitz development fixture'
            '5' = 'Installer, MSI, Development'
            '6' = 'Synthetic inert database; not a retail package.'
            '7' = 'x64;1033'
            '9' = $PackageCode
            '14' = [int]200
            '15' = [int]0
            '18' = 'Flitz original database development tool'
            '19' = [int]0
        }
        foreach ($id in $fields.Keys) {
            $null = $summary.GetType().InvokeMember('Property', 'SetProperty', $null, $summary,
                @([int]$id, $fields[$id]))
        }
        $null = $summary.GetType().InvokeMember('Persist', 'InvokeMethod', $null, $summary, $null)
    } finally {
        if ($summary) { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($summary) }
    }
    return $true
}

function Assert-FlitzMsiDevelopmentRoot {
    param([Parameter(Mandatory)][string]$Root)
    if (-not [IO.Path]::IsPathFullyQualified($Root) -or [IO.Path]::GetFullPath($Root) -cne $Root) {
        throw 'Development MSI requires an absolute canonical output root.'
    }
    $item = Get-Item -LiteralPath $Root -ErrorAction Stop
    $temp = Get-Item -LiteralPath $env:RUNNER_TEMP -ErrorAction Stop
    if (-not $item.PSIsContainer -or $item.Name -cnotmatch '^flitz-msi-contract-[a-f0-9]{32}$' -or
        $item.FullName -cne $Root -or $item.Parent.FullName -cne $temp.FullName -or
        @([IO.Directory]::EnumerateFileSystemEntries($item.FullName)).Count -ne 0) {
        throw 'Development MSI requires a fresh owned empty runner-temp child.'
    }
    $parent = $item
    while ($parent) {
        if ($parent.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Development MSI refuses a redirected output ancestor.'
        }
        $parent = $parent.Parent
    }
}

function Get-FlitzMsiDevelopmentGuid {
    return ('{' + [Guid]::NewGuid().ToString('D').ToUpperInvariant() + '}')
}

function New-FlitzMsiDevelopmentDatabase {
    [CmdletBinding(SupportsShouldProcess=$true, ConfirmImpact='Medium')]
    param([Parameter(Mandatory)][string]$Root)
    Assert-FlitzMsiDevelopmentRoot -Root $Root
    if ($env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or -not $IsWindows -or
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne [Runtime.InteropServices.Architecture]::X64) {
        throw 'Development MSI authoring requires a standard hosted Windows x64 environment.'
    }
    if (-not $PSCmdlet.ShouldProcess('Create two owned synthetic MSI development database fixtures',
        'Create two owned synthetic MSI development database fixtures?', 'Flitz synthetic MSI development')) {
        return
    }
    $family = Get-FlitzMsiDevelopmentGuid
    $components = @(Get-FlitzMsiDevelopmentGuid; Get-FlitzMsiDevelopmentGuid; Get-FlitzMsiDevelopmentGuid)
    $publishedFamily = '{8E0D80F6-859D-4FE9-B082-F0D8048A8B57}'
    if ($family -ceq $publishedFamily -or @($components | Select-Object -Unique).Count -ne 3) {
        throw 'Development MSI identity collision.'
    }
    $result = @()
    foreach ($generation in @(1, 2)) {
        $product = Get-FlitzMsiDevelopmentGuid
        $packageCode = Get-FlitzMsiDevelopmentGuid
        $version = "$generation.0.0"
        $folder = Join-Path $Root "v$generation"
        $null = New-Item -ItemType Directory -Path $folder -ErrorAction Stop -Confirm:$false
        $payloadPath = Join-Path $folder 'payload.txt'
        $payload = [Text.Encoding]::ASCII.GetBytes("Flitz inert fixture generation $generation." + [char]10)
        $stream = [IO.File]::Open($payloadPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
        try { $stream.Write($payload, 0, $payload.Length); $stream.Flush($true) }
        finally { $stream.Dispose() }
        $path = Join-Path $folder 'fixture.msi'
        if (Test-Path -LiteralPath $path) { throw 'Development MSI refuses existing output.' }
        $installer = $database = $null
        try {
            $installer = New-Object -ComObject WindowsInstaller.Installer
            # msiOpenDatabaseModeCreate = 3; no transaction on an existing database.
            $database = $installer.OpenDatabase(
                [string]$path, [int]3)
            Add-FlitzMsiDevelopmentTable $database $installer 'Property' @('Property:CHAR(72) NOT NULL', 'Value:LONGCHAR NOT NULL LOCALIZABLE') @('Property') @(
                @{ Values = @('ProductCode', $product) }
                @{ Values = @('UpgradeCode', $family) }
                @{ Values = @('ProductName', 'Flitz Synthetic Development Fixture') }
                @{ Values = @('Manufacturer', 'Flitz Development Fixture') }
                @{ Values = @('ProductVersion', $version) }
                @{ Values = @('ProductLanguage', '1033') }
                @{ Values = @('ALLUSERS', '1') }
                @{ Values = @('INSTALLLEVEL', '1') }
                @{ Values = @('SecureCustomProperties', 'OLD_SYNTHETIC_PRODUCTS;NEWER_SYNTHETIC_PRODUCTS;INSTALL_ROOT') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Directory' @('Directory:CHAR(72) NOT NULL', 'Directory_Parent:CHAR(72)', 'DefaultDir:CHAR(255) NOT NULL LOCALIZABLE') @('Directory') @(
                @{ Values = @('TARGETDIR', $null, 'SourceDir') }
                @{ Values = @('ProgramFiles64Folder', 'TARGETDIR', '.') }
                @{ Values = @('INSTALL_ROOT', 'ProgramFiles64Folder', 'FLTZSYN|Flitz Synthetic Fixture:.') }
                @{ Values = @('DesktopFolder', 'TARGETDIR', '.') }
                @{ Values = @('ProgramMenuFolder', 'TARGETDIR', '.') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Component' @('Component:CHAR(72) NOT NULL', 'ComponentId:CHAR(38)', 'Directory_:CHAR(72) NOT NULL', 'Attributes:SHORT NOT NULL', 'Condition:CHAR(255)', 'KeyPath:CHAR(72)') @('Component') @(
                @{ Values = @('PayloadComponent', $components[0], 'INSTALL_ROOT', [int]256, $null, 'PayloadFile') }
                @{ Values = @('DesktopComponent', $components[1], 'DesktopFolder', [int]260, $null, 'DesktopMarker') }
                @{ Values = @('StartMenuComponent', $components[2], 'ProgramMenuFolder', [int]260, $null, 'StartMenuMarker') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Feature' @('Feature:CHAR(38) NOT NULL', 'Feature_Parent:CHAR(38)', 'Title:CHAR(64) LOCALIZABLE', 'Description:CHAR(255) LOCALIZABLE', 'Display:SHORT', 'Level:SHORT NOT NULL', 'Directory_:CHAR(72)', 'Attributes:SHORT NOT NULL') @('Feature') @(
                @{ Values = @('Main', $null, 'Fixture payload', 'Inert development text', [int]1, [int]1, 'INSTALL_ROOT', [int]8) }
                @{ Values = @('DesktopShortcut', 'Main', 'Desktop shortcut', 'Optional fixture shortcut', [int]2, [int]200, $null, [int]8) }
                @{ Values = @('StartMenuShortcut', 'Main', 'Start menu shortcut', 'Optional fixture shortcut', [int]3, [int]200, $null, [int]8) }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'FeatureComponents' @('Feature_:CHAR(38) NOT NULL', 'Component_:CHAR(72) NOT NULL') @('Feature_', 'Component_') @(
                @{ Values = @('Main', 'PayloadComponent') }
                @{ Values = @('DesktopShortcut', 'DesktopComponent') }
                @{ Values = @('StartMenuShortcut', 'StartMenuComponent') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'File' @('File:CHAR(72) NOT NULL', 'Component_:CHAR(72) NOT NULL', 'FileName:CHAR(255) NOT NULL LOCALIZABLE', 'FileSize:LONG NOT NULL', 'Version:CHAR(72)', 'Language:CHAR(20)', 'Attributes:SHORT', 'Sequence:SHORT NOT NULL') @('File') @(
                @{ Values = @('PayloadFile', 'PayloadComponent', 'payload.txt', [int]$payload.Length, $null, $null, [int]8704, [int]1) }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Media' @('DiskId:SHORT NOT NULL', 'LastSequence:SHORT NOT NULL', 'DiskPrompt:CHAR(64) LOCALIZABLE', 'Cabinet:CHAR(255)', 'VolumeLabel:CHAR(32)', 'Source:CHAR(72)') @('DiskId') @(
                @{ Values = @([int]1, [int]1, $null, $null, $null, $null) }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Registry' @('Registry:CHAR(72) NOT NULL', 'Root:SHORT NOT NULL', 'Key:LONGCHAR NOT NULL LOCALIZABLE', 'Name:CHAR(255) LOCALIZABLE', 'Value:LONGCHAR LOCALIZABLE', 'Component_:CHAR(72) NOT NULL') @('Registry') @(
                @{ Values = @('DesktopMarker', [int]-1, "Software\FlitzDevelopmentFixture\$family", 'desktop_shortcut', '#1', 'DesktopComponent') }
                @{ Values = @('StartMenuMarker', [int]-1, "Software\FlitzDevelopmentFixture\$family", 'start_menu_entry', '#1', 'StartMenuComponent') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Shortcut' @('Shortcut:CHAR(72) NOT NULL', 'Directory_:CHAR(72) NOT NULL', 'Name:CHAR(128) NOT NULL LOCALIZABLE', 'Component_:CHAR(72) NOT NULL', 'Target:CHAR(72) NOT NULL', 'Arguments:CHAR(255)', 'Description:CHAR(255) LOCALIZABLE', 'Hotkey:SHORT', 'Icon_:CHAR(72)', 'IconIndex:SHORT', 'ShowCmd:SHORT', 'WkDir:CHAR(72)', 'DisplayResourceDLL:CHAR(255)', 'DisplayResourceId:SHORT', 'DescriptionResourceDLL:CHAR(255)', 'DescriptionResourceId:SHORT') @('Shortcut') @(
                @{ Values = @('DesktopFixture', 'DesktopFolder', 'FLSYN|Flitz Synthetic Fixture', 'DesktopComponent', '[#PayloadFile]', $null, 'Inert text fixture', $null, $null, $null, [int]1, 'INSTALL_ROOT', $null, $null, $null, $null) }
                @{ Values = @('StartMenuFixture', 'ProgramMenuFolder', 'FLSYN|Flitz Synthetic Fixture', 'StartMenuComponent', '[#PayloadFile]', $null, 'Inert text fixture', $null, $null, $null, [int]1, 'INSTALL_ROOT', $null, $null, $null, $null) }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Upgrade' @('UpgradeCode:CHAR(38) NOT NULL', 'VersionMin:CHAR(20)', 'VersionMax:CHAR(20)', 'Language:CHAR(255)', 'Attributes:LONG NOT NULL', 'Remove:CHAR(255)', 'ActionProperty:CHAR(72) NOT NULL') @('UpgradeCode', 'VersionMin', 'VersionMax', 'Language', 'Attributes') @(
                @{ Values = @($family, $null, $version, $null, [int]513, $null, 'OLD_SYNTHETIC_PRODUCTS') }
                @{ Values = @($family, $version, $null, $null, [int]2, $null, 'NEWER_SYNTHETIC_PRODUCTS') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'LaunchCondition' @('Condition:CHAR(255) NOT NULL', 'Description:CHAR(255) NOT NULL LOCALIZABLE') @('Condition') @(
                @{ Values = @('NOT NEWER_SYNTHETIC_PRODUCTS', 'A newer development fixture is installed.') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'AppSearch' @('Property:CHAR(72) NOT NULL', 'Signature_:CHAR(72) NOT NULL') @('Property', 'Signature_') @(
                @{ Values = @('INSTALL_ROOT', 'PreviousInstallLocation') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'Signature' @('Signature:CHAR(72) NOT NULL', 'FileName:CHAR(255) NOT NULL LOCALIZABLE', 'MinVersion:CHAR(20)', 'MaxVersion:CHAR(20)', 'MinSize:LONG', 'MaxSize:LONG', 'MinDate:LONG', 'MaxDate:LONG', 'Languages:CHAR(255)') @('Signature') @()
            Add-FlitzMsiDevelopmentTable $database $installer 'RegLocator' @('Signature_:CHAR(72) NOT NULL', 'Root:SHORT NOT NULL', 'Key:CHAR(255) NOT NULL', 'Name:CHAR(255)', 'Type:SHORT') @('Signature_') @(
                @{ Values = @('PreviousInstallLocation', [int]2, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\[OLD_SYNTHETIC_PRODUCTS]', 'InstallLocation', [int]18) }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'CustomAction' @('Action:CHAR(72) NOT NULL', 'Type:SHORT NOT NULL', 'Source:CHAR(72)', 'Target:CHAR(255)') @('Action') @(
                @{ Values = @('PublishInstallLocation', [int]51, 'ARPINSTALLLOCATION', '[INSTALL_ROOT]') }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'InstallUISequence' @('Action:CHAR(72) NOT NULL', 'Condition:CHAR(255)', 'Sequence:SHORT') @('Action') @(
                @{ Values = @('FindRelatedProducts', $null, [int]25) }
                @{ Values = @('AppSearch', $null, [int]50) }
                @{ Values = @('LaunchConditions', $null, [int]100) }
                @{ Values = @('CostInitialize', $null, [int]800) }
                @{ Values = @('FileCost', $null, [int]900) }
                @{ Values = @('CostFinalize', $null, [int]1000) }
                @{ Values = @('MigrateFeatureStates', $null, [int]1200) }
                @{ Values = @('ExecuteAction', $null, [int]1300) }
            )
            Add-FlitzMsiDevelopmentTable $database $installer 'InstallExecuteSequence' @('Action:CHAR(72) NOT NULL', 'Condition:CHAR(255)', 'Sequence:SHORT') @('Action') @(
                @{ Values = @('FindRelatedProducts', $null, [int]25) }
                @{ Values = @('AppSearch', $null, [int]50) }
                @{ Values = @('LaunchConditions', $null, [int]100) }
                @{ Values = @('CostInitialize', $null, [int]800) }
                @{ Values = @('FileCost', $null, [int]900) }
                @{ Values = @('CostFinalize', $null, [int]1000) }
                @{ Values = @('PublishInstallLocation', $null, [int]1100) }
                @{ Values = @('MigrateFeatureStates', $null, [int]1200) }
                @{ Values = @('InstallValidate', $null, [int]1400) }
                @{ Values = @('InstallInitialize', $null, [int]1500) }
                @{ Values = @('RemoveExistingProducts', $null, [int]1510) }
                @{ Values = @('ProcessComponents', $null, [int]1600) }
                @{ Values = @('UnpublishFeatures', $null, [int]1800) }
                @{ Values = @('RemoveRegistryValues', $null, [int]2600) }
                @{ Values = @('RemoveShortcuts', $null, [int]3200) }
                @{ Values = @('RemoveFiles', $null, [int]3500) }
                @{ Values = @('InstallFiles', $null, [int]4000) }
                @{ Values = @('CreateShortcuts', $null, [int]4500) }
                @{ Values = @('WriteRegistryValues', $null, [int]5000) }
                @{ Values = @('RegisterUser', $null, [int]6000) }
                @{ Values = @('RegisterProduct', $null, [int]6100) }
                @{ Values = @('PublishFeatures', $null, [int]6300) }
                @{ Values = @('PublishProduct', $null, [int]6400) }
                @{ Values = @('InstallFinalize', $null, [int]6600) }
            )
            if (-not (Set-FlitzMsiDevelopmentSummary -Database $database -PackageCode $packageCode -Confirm:$false)) {
                throw 'Development MSI summary change was not admitted.'
            }
            $null = $database.GetType().InvokeMember('Commit', 'InvokeMethod', $null, $database, $null)
        } finally {
            foreach ($owner in @($database, $installer)) {
                if ($owner) { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($owner) }
            }
        }
        $output = Get-Item -LiteralPath $path -ErrorAction Stop
        if ($output.PSIsContainer -or ($output.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            $output.Length -lt 512 -or $output.Length -gt 4MB) {
            throw 'Unexpected development MSI database.'
        }
        $result += [pscustomobject]@{
            generation = $generation; product = $product; packageCode = $packageCode
            upgradeCode = $family; version = $version; path = $path; payload = $payloadPath
        }
    }
    return $result
}

Export-ModuleMember -Function New-FlitzMsiDevelopmentDatabase
