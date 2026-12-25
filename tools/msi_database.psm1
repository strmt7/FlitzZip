# Purpose: Read a bounded MSI table without installing, configuring or repairing any registered product.
# Inputs: Existing package and an allowlisted table. Outputs: String-valued row dictionaries; releases all COM owners.
function Get-MsiTable {
    param([Parameter(Mandatory = $true)][string]$Path,
        [ValidateSet('Property', 'Upgrade', 'InstallExecuteSequence', 'InstallUISequence', 'Registry', 'LaunchCondition',
            'CustomAction', 'Binary', 'AppSearch', 'RegLocator', 'Directory', 'Component', 'Feature', 'FeatureComponents',
            'File', 'Media', 'Shortcut', 'Signature')][string]$Table)
    $columns = @(switch ($Table) {
        'Property' { @('Property', 'Value') }
        'Upgrade' { @('UpgradeCode', 'VersionMin', 'VersionMax', 'Language', 'Attributes', 'Remove', 'ActionProperty') }
        'InstallExecuteSequence' { @('Action', 'Condition', 'Sequence') }
        'InstallUISequence' { @('Action', 'Condition', 'Sequence') }
        'Registry' { @('Registry', 'Root', 'Key', 'Name', 'Value', 'Component_') }
        'LaunchCondition' { @('Condition', 'Description') }
        'CustomAction' { @('Action', 'Type', 'Source', 'Target') }
        'Binary' { @('Name') }
        'AppSearch' { @('Property', 'Signature_') }
        'RegLocator' { @('Signature_', 'Root', 'Key', 'Name', 'Type') }
        'Directory' { @('Directory', 'Directory_Parent', 'DefaultDir') }
        'Component' { @('Component', 'ComponentId', 'Directory_', 'Attributes', 'Condition', 'KeyPath') }
        'Feature' { @('Feature', 'Feature_Parent', 'Title', 'Description', 'Display', 'Level', 'Directory_', 'Attributes') }
        'FeatureComponents' { @('Feature_', 'Component_') }
        'File' { @('File', 'Component_', 'FileName', 'FileSize', 'Version', 'Language', 'Attributes', 'Sequence') }
        'Media' { @('DiskId', 'LastSequence', 'DiskPrompt', 'Cabinet', 'VolumeLabel', 'Source') }
        'Shortcut' { @('Shortcut', 'Directory_', 'Name', 'Component_', 'Target', 'Arguments', 'Description', 'Hotkey',
            'Icon_', 'IconIndex', 'ShowCmd', 'WkDir', 'DisplayResourceDLL', 'DisplayResourceId',
            'DescriptionResourceDLL', 'DescriptionResourceId') }
        'Signature' { @('Signature', 'FileName', 'MinVersion', 'MaxVersion', 'MinSize', 'MaxSize', 'MinDate', 'MaxDate', 'Languages') }
    })
    $installer = $database = $view = $record = $null
    try {
        $installer = New-Object -ComObject WindowsInstaller.Installer
        $database = $installer.GetType().InvokeMember('OpenDatabase', 'InvokeMethod', $null, $installer, @($Path, [int]0))
        $query = 'SELECT ' + (($columns | ForEach-Object { '`' + $_ + '`' }) -join ',') + ' FROM `' + $Table + '`'
        $view = $database.GetType().InvokeMember('OpenView', 'InvokeMethod', $null, $database, @($query))
        $null = $view.GetType().InvokeMember('Execute', 'InvokeMethod', $null, $view, $null)
        for ($index = 0; $index -lt 4096; ++$index) {
            $record = $view.GetType().InvokeMember('Fetch', 'InvokeMethod', $null, $view, $null)
            if (-not $record) { return }
            try {
                $row = @{}
                for ($column = 0; $column -lt $columns.Count; ++$column) {
                    $row[$columns[$column]] = $record.GetType().InvokeMember('StringData', 'GetProperty', $null, $record, @([int]($column + 1)))
                }
                Write-Output $row
            } finally { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($record); $record = $null }
        }
        throw 'MSI inspection exceeded the bounded row budget.'
    } finally {
        if ($view) { $null = $view.GetType().InvokeMember('Close', 'InvokeMethod', $null, $view, $null) }
        foreach ($owner in @($record, $view, $database, $installer)) {
            if ($owner) { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($owner) }
        }
    }
}

# Published per-machine upgrades must recover the previous chosen directory before
# either interactive or silent costing, then register the resolved location for
# the next direct upgrade. Inspect the linked MSI tables, not generated XML text.
function Assert-MsiInstallLocationContract {
    param([Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string]$RelatedProperty)
    $search = @(Get-MsiTable -Path $Path -Table AppSearch | Where-Object Property -CEQ 'INSTALL_ROOT')
    $locators = @(Get-MsiTable -Path $Path -Table RegLocator)
    if ($search.Count -ne 1) { throw 'MSI install location requires one linked registry search.' }
    $locator = @($locators | Where-Object Signature_ -CEQ $search[0].Signature_)
    $expectedKey = "Software\Microsoft\Windows\CurrentVersion\Uninstall\[$RelatedProperty]"
    if ($locator.Count -ne 1 -or $locator[0].Root -cne '2' -or $locator[0].Type -cne '18' -or
        $locator[0].Key -cne $expectedKey -or $locator[0].Name -cne 'InstallLocation') {
        throw 'MSI install location must read the related x64 machine product registration.'
    }
    foreach ($table in @('InstallUISequence', 'InstallExecuteSequence')) {
        $sequence = @{}
        foreach ($row in @(Get-MsiTable -Path $Path -Table $table)) { $sequence[$row.Action] = $row }
        foreach ($action in @('FindRelatedProducts', 'AppSearch', 'CostInitialize')) {
            if (-not $sequence.ContainsKey($action) -or [int]$sequence[$action].Sequence -le 0 -or
                $sequence[$action].Condition -cne '') {
                throw 'MSI install location requires unconditional detection and search before costing.'
            }
        }
        if ([int]$sequence.FindRelatedProducts.Sequence -ge [int]$sequence.AppSearch.Sequence -or
            [int]$sequence.AppSearch.Sequence -ge [int]$sequence.CostInitialize.Sequence) {
            throw 'MSI install location requires unconditional detection and search before costing.'
        }
    }
    $setter = @(Get-MsiTable -Path $Path -Table CustomAction | Where-Object Source -CEQ 'ARPINSTALLLOCATION')
    if ($setter.Count -ne 1 -or $setter[0].Type -cne '51' -or $setter[0].Target -cne '[INSTALL_ROOT]' -or
        -not $sequence.ContainsKey($setter[0].Action) -or -not $sequence.ContainsKey('CostFinalize') -or
        -not $sequence.ContainsKey('InstallValidate') -or $sequence[$setter[0].Action].Condition -cne '' -or
        [int]$sequence[$setter[0].Action].Sequence -le [int]$sequence.CostFinalize.Sequence -or
        [int]$sequence[$setter[0].Action].Sequence -ge [int]$sequence.InstallValidate.Sequence) {
        throw 'MSI install location must publish the resolved directory after costing.'
    }
}

# Purpose: Verify actual compiled upgrade, rollback, feature migration and shortcut-context policy.
# Inputs: Compiled package and expected machine or internal user scope. Outputs: Metadata; rejects policy drift.
function Assert-MsiUpgradeContract {
    param([Parameter(Mandatory = $true)][string]$Path,
        [ValidateSet('perMachine', 'perUser')][string]$ExpectedScope = 'perMachine')
    Assert-MsiUpgradeContractForIdentity -Path $Path -ExpectedScope $ExpectedScope `
        -ExpectedUpgradeCode '{8E0D80F6-859D-4FE9-B082-F0D8048A8B57}'
}

# The production contract above has exactly its original public parameters and
# fixed product family. This distinct reader accepts only owned synthetic MSI
# database fixtures; it cannot be selected as a production installer gate.
function Assert-MsiDevelopmentUpgradeContract {
    param([Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)]
        [ValidatePattern('^\{[0-9A-Fa-f]{8}(-[0-9A-Fa-f]{4}){3}-[0-9A-Fa-f]{12}\}$')]
        [string]$ExpectedUpgradeCode)
    if ($ExpectedUpgradeCode -ieq '{8E0D80F6-859D-4FE9-B082-F0D8048A8B57}' -or
        $env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or -not $IsWindows) {
        throw 'Development MSI family policy refuses production or non-hosted scope.'
    }
    if (-not [IO.Path]::IsPathFullyQualified($Path) -or [IO.Path]::GetFullPath($Path) -cne $Path -or
        [string]::IsNullOrEmpty($env:RUNNER_TEMP)) {
        throw 'Development MSI fixture path is not a canonical owned role.'
    }
    $folder = [IO.Path]::GetDirectoryName($Path)
    $root = [IO.Path]::GetDirectoryName($folder)
    if ([IO.Path]::GetFileName($Path) -cne 'fixture.msi' -or
        [IO.Path]::GetFileName($folder) -cnotin @('v1', 'v2') -or
        [IO.Path]::GetFileName($root) -cnotmatch '^flitz-msi-contract-[a-f0-9]{32}$' -or
        [IO.Path]::GetDirectoryName($root) -cne [IO.Path]::GetFullPath($env:RUNNER_TEMP)) {
        throw 'Development MSI fixture path is outside the exact owned runner-temp role.'
    }
    $item = Get-Item -LiteralPath $Path -ErrorAction Stop
    if ($item.FullName -cne $Path -or $item.PSIsContainer -or
        ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        $item.Length -lt 512 -or $item.Length -gt 4MB) {
        throw 'Development MSI fixture path has an unexpected file identity.'
    }
    $parent = $item.Directory
    while ($parent) {
        if ($parent.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Development MSI fixture path has a redirected ancestor.'
        }
        $parent = $parent.Parent
    }
    Assert-MsiUpgradeContractForIdentity -Path $Path -ExpectedScope perMachine -ExpectedUpgradeCode $ExpectedUpgradeCode
}

function Assert-MsiUpgradeContractForIdentity {
    param([Parameter(Mandatory = $true)][string]$Path,
        [ValidateSet('perMachine', 'perUser')][string]$ExpectedScope = 'perMachine',
        [Parameter(Mandatory = $true)][string]$ExpectedUpgradeCode)
    $properties = @{}
    foreach ($row in @(Get-MsiTable -Path $Path -Table Property)) { $properties[$row.Property] = $row.Value }
    $allUsers = if ($ExpectedScope -eq 'perMachine') { '1' } else { '' }
    if ($properties.UpgradeCode -ine $ExpectedUpgradeCode -or
        [string]$properties.ALLUSERS -cne $allUsers) {
        throw 'Installer lineage or published/internal installation scope changed.'
    }
    $sequence = @{}
    foreach ($row in @(Get-MsiTable -Path $Path -Table InstallExecuteSequence)) { $sequence[$row.Action] = [int]$row.Sequence }
    if (-not $sequence.ContainsKey('RemoveExistingProducts') -or
        $sequence.RemoveExistingProducts -le $sequence.InstallInitialize -or
        $sequence.RemoveExistingProducts -ge $sequence.ProcessComponents -or
        $sequence.MigrateFeatureStates -le $sequence.FindRelatedProducts) {
        throw 'Major upgrades must migrate features and remove old products inside the rollback transaction.'
    }
    $upgrade = @(Get-MsiTable -Path $Path -Table Upgrade)
    $remove = @($upgrade | Where-Object { ([int]$_.Attributes -band 2) -eq 0 })
    $detect = @($upgrade | Where-Object { ([int]$_.Attributes -band 2) -ne 0 })
    if ($remove.Count -ne 1 -or $detect.Count -ne 1 -or $remove[0].VersionMin -ne '' -or
        $remove[0].VersionMax -ne $properties.ProductVersion -or ([int]$remove[0].Attributes -band 513) -ne 513 -or
        $detect[0].VersionMin -ne $properties.ProductVersion -or ([int]$detect[0].Attributes -band 256) -ne 0) {
        throw 'MSI upgrade ranges must cover all older/equal versions and detect every newer version.'
    }
    $conditions = @(Get-MsiTable -Path $Path -Table LaunchCondition)
    if (-not @($conditions | Where-Object { $_.Condition.Contains($detect[0].ActionProperty) }).Count) {
        throw 'Newer-product detection has no launch condition preventing downgrade.'
    }
    $markers = @(Get-MsiTable -Path $Path -Table Registry | Where-Object {
        $_.Name -in @('desktop_shortcut', 'start_menu_entry')
    })
    if ($markers.Count -ne 2 -or @($markers | Where-Object { $_.Root -ne '-1' }).Count) {
        throw 'Optional shortcut ownership must follow the installation context (HKMU).'
    }
    if ($ExpectedScope -eq 'perMachine') {
        Assert-MsiInstallLocationContract -Path $Path -RelatedProperty $remove[0].ActionProperty
    }
    return [pscustomobject]$properties
}

# Purpose: Inspect one known product/feature registration without triggering MSI consistency repair.
# Inputs: ProductCode and optional Feature name. Outputs: Native INSTALLSTATE integer; releases the COM client.
function Get-MsiRegistrationState {
    param([Parameter(Mandatory = $true)][string]$ProductCode, [string]$Feature = '')
    $installer = New-Object -ComObject WindowsInstaller.Installer
    try {
        if ($Feature) {
            return $installer.GetType().InvokeMember('FeatureState', 'GetProperty', $null, $installer, @($ProductCode, $Feature))
        }
        return $installer.GetType().InvokeMember('ProductState', 'GetProperty', $null, $installer, @($ProductCode))
    } finally { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($installer) }
}

# Purpose: Refuse lifecycle testing alongside a real installation of this product family.
# Inputs: Stable family GUID. Outputs: Related ProductCodes only, with no installation side effects.
function Get-MsiRelatedProduct {
    param([string]$UpgradeCode = '{8E0D80F6-859D-4FE9-B082-F0D8048A8B57}')
    $installer = $products = $null
    try {
        $installer = New-Object -ComObject WindowsInstaller.Installer
        $products = $installer.GetType().InvokeMember('RelatedProducts', 'GetProperty', $null, $installer, @($UpgradeCode))
        foreach ($product in $products) { Write-Output ([string]$product) }
    } finally {
        foreach ($owner in @($products, $installer)) {
            if ($owner -and [Runtime.InteropServices.Marshal]::IsComObject($owner)) {
                $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($owner)
            }
        }
    }
}

Export-ModuleMember -Function Get-MsiTable, Assert-MsiUpgradeContract, Assert-MsiDevelopmentUpgradeContract, Get-MsiRegistrationState, Get-MsiRelatedProduct
