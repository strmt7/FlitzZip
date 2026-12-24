#Requires -Version 7.0
# Exercise internal CPU packages on a clean Windows machine. The caller owns the built ZIP and MSI.
# PortableOnly uses the same portable checks without opening an MSI or inspecting installed state.
param([switch]$DisposableMachine, [switch]$PortableOnly)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
if (-not $DisposableMachine) { throw 'Installing the CPU validation package requires -DisposableMachine.' }
$repo = Split-Path -Parent $PSScriptRoot
$relativeNote = 'notes/' + [char]0x0394 + '.txt'
. (Join-Path $PSScriptRoot 'version.ps1')
. (Join-Path $PSScriptRoot 'package_runtime.ps1')
. (Join-Path $PSScriptRoot 'native_test_selection.ps1')
. (Join-Path $PSScriptRoot 'process_environment.ps1')
if (-not $PortableOnly) {
    Import-Module (Join-Path $PSScriptRoot 'msi_database.psm1') -Force
    Import-Module (Join-Path $PSScriptRoot 'msi_process.psm1') -Force
}

# Compare the restored namespace, empty directory, empty file and original binary bytes independently of the CLI.
function Assert-RestoredTree {
    param([string]$Root, [string]$ExpectedHash)
    $names = @(Get-ChildItem -LiteralPath $Root -Force -Recurse | ForEach-Object {
        [IO.Path]::GetRelativePath($Root, $_.FullName).Replace('\', '/')
    })
    $expected = @('empty', 'empty.bin', 'notes', $relativeNote)
    if (@(Compare-Object $expected $names -CaseSensitive).Count -or
        -not (Test-Path -LiteralPath (Join-Path $Root 'empty') -PathType Container) -or
        (Get-Item -LiteralPath (Join-Path $Root 'empty.bin')).Length -ne 0 -or
        (Get-FileHash -LiteralPath (Join-Path $Root $relativeNote)).Hash -cne $ExpectedHash) {
        throw 'Restored paths or file bytes differ from the independent fixture.'
    }
}

# Purpose: Exercise packaged CAB preview, verification and staged restore with an independently created cabinet.
# Inputs: `Cli` identifies the package consumer and `Phase` names its private destination.
# Outputs: Checks the declared member, digest-qualified readback, exact restored bytes and read-only conflict result.
function Test-DistributionCab {
    param([string]$Cli, [string]$Phase)
    $output = Join-Path $scratch "$Phase-cab"
    $previewArgs = @('inspect', '--json', '--expect-sha256', $cabHash, '--output', $output, '--', $cabArchive)
    $preview = & $Cli @previewArgs
    if ($LASTEXITCODE -ne 0) { throw "CAB preview failed during $Phase." }
    $report = $preview | ConvertFrom-Json
    if ($report.format -cne 'cab' -or $report.payload -cne 'unchecked' -or $report.source_sha256 -cne $cabHash -or
        $report.entries -ne 1 -or $report.members[0].path -cne $cabMember -or $report.members[0].size -ne 6 -or
        $report.members[0].destination_status -cne 'available' -or (Test-Path -LiteralPath $output)) {
        throw "CAB preview did not match the independent fixture during $Phase."
    }
    $readback = & $Cli verify --json --expect-sha256 $cabHash -- $cabArchive
    if ($LASTEXITCODE -ne 0) { throw "CAB verification failed during $Phase." }
    $verified = $readback | ConvertFrom-Json
    if ($verified.format -cne 'cab' -or $verified.readback -cne 'complete' -or $verified.entries -ne 1 -or
        $verified.decoded_bytes -ne 6 -or $verified.source_sha256 -cne $cabHash -or
        $verified.source_sha256_match -ne $true -or (Test-Path -LiteralPath $output)) {
        throw "CAB verification did not match the independent fixture during $Phase."
    }
    Invoke-FlitzZipPackageTool -FilePath $Cli -Operation 'Restore CAB' -Arguments @(
        'extract', '--validate-before-publish', '--expect-sha256', $cabHash, '--output', $output, '--', $cabArchive
    )
    $preview = & $Cli @previewArgs
    if ($LASTEXITCODE -ne 1) { throw "Occupied CAB restore should report a conflict during $Phase." }
    $report = $preview | ConvertFrom-Json
    if ($report.destination.blocked_members -ne 1 -or $report.members[0].destination_status -cne 'existing-file' -or
        (Get-FileHash -LiteralPath (Join-Path $output $cabMember)).Hash -cne $fixtureHash) {
        throw "CAB restore or conflict preview differed during $Phase."
    }
    Write-Output "Verified CAB preview, readback and staged restore from the $Phase package."
}

# Purpose: Exercise WIM verification with the installed or portable app-local runtime.
# Inputs: `Cli` identifies the package consumer and `Phase` labels its result.
# Outputs: Checks the standalone fixture's source digest and independently known entry and byte counts.
function Test-DistributionWim {
    param([string]$Cli, [string]$Phase)
    $archive = Join-Path $repo 'tests/fixtures/wim/basic.wim'
    $digest = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    $readback = & $Cli verify --json --expect-sha256 $digest -- $archive
    if ($LASTEXITCODE -ne 0) { throw "WIM verification failed during $Phase." }
    $verified = $readback | ConvertFrom-Json
    if ($verified.format -cne 'wim' -or $verified.readback -cne 'complete' -or $verified.entries -ne 3 -or
        $verified.decoded_bytes -ne 17 -or $verified.archive_bytes -ne (Get-Item -LiteralPath $archive).Length -or
        $verified.source_sha256_match -ne $true -or $verified.source_sha256 -cne $digest) {
        throw "WIM verification did not match the independent fixture during $Phase."
    }
    Write-Output "Verified WIM readback from the $Phase package."
}

# Restore the fixtures through this consumer. Compact inspection must count an occupied last file.
function Test-DistributionRestore {
    param([string]$PackageRoot, [string]$Phase)
    $cli = Join-Path $PackageRoot 'bin/flitzzip_cli.exe'
    Assert-FlitzZipPackagedRuntime -PackageRoot $PackageRoot -HipEnabled $false
    Assert-FlitzZipInstalledPayload -PackageRoot $PackageRoot -Payload $payload
    Assert-FlitzZipNativeSelectionHip -Cli $cli -CpuOnlyValidation
    foreach ($archive in @($nativeArchive, $standardZip)) {
        $native = $archive -eq $nativeArchive
        $mode = if ($native) { @('--force-cpu') } else { @() }
        $format = [IO.Path]::GetExtension($archive).TrimStart('.')
        $output = Join-Path $scratch "$Phase-$format"
        Invoke-FlitzZipPackageTool -FilePath $cli -Operation "Verify $format" -Arguments (@('verify') + $mode + $archive)
        Invoke-FlitzZipPackageTool -FilePath $cli -Operation "Restore $format" -Arguments (@('extract') + $mode + @('--output', $output, $archive))
        if ($native -and (@(Get-ChildItem -LiteralPath $output -Force).Name -join '/') -cne 'source') {
            throw 'Native restore produced an unexpected top-level layout.'
        }
        $tree = if ($native) { Join-Path $output 'source' } else { $output }
        Assert-RestoredTree -Root $tree -ExpectedHash $fixtureHash
        $inspection = & $cli inspect --summary --json --output $output -- $archive
        if ($LASTEXITCODE -ne 1) { throw "Occupied $format restore should report a conflict." }
        $report = $inspection | ConvertFrom-Json
        if ($report.members_omitted -ne $true -or $report.destination.blocked_members -ne 2) {
            throw "Compact inspection missed a restored $format file."
        }
        Assert-RestoredTree -Root $tree -ExpectedHash $fixtureHash
    }
    Test-DistributionWim -Cli $cli -Phase $Phase
    Test-DistributionCab -Cli $cli -Phase $Phase
    $wireCheck = Join-Path $PSScriptRoot 'native_wire_interop.py'
    $wireLog = if ($Phase -eq 'portable') { 'native-wire.log' } else { "$Phase-native-wire.log" }
    & python -B $wireCheck --cli $cli --work-root $scratch |
        Tee-Object -FilePath (Join-Path $evidence $wireLog)
    if ($LASTEXITCODE -ne 0) { throw "Packaged FLZIP wire and recovery checks failed during $Phase." }
    # The expected conflict code must not become the calling workflow step's exit status.
    $global:LASTEXITCODE = 0
}

# Use one verbose log per transaction. An unsuccessful repair or uninstall remains attributable to its phase.
function Invoke-DistributionMsi {
    param([string]$Phase, [string]$Verb)
    $log = Join-Path $evidence "$Phase.log"
    Invoke-CheckedMsiExec -Phase $Phase -Arguments @($Verb, $msi, '/qn', '/norestart', '/L*v', $log) -LogPath $log
}

# Read the actual link files through Windows Shell. Feature state alone does not establish a usable target.
function Assert-DistributionShortcut {
    param([string]$ProductCode, [Collections.IDictionary]$Paths, [string]$Gui)
    $bin = Split-Path -Parent $Gui
    $shell = New-Object -ComObject WScript.Shell
    try {
        foreach ($feature in $Paths.Keys) {
            $path = $Paths[$feature]
            if ((Get-MsiRegistrationState -ProductCode $ProductCode -Feature $feature) -ne 3 -or
                -not (Test-Path -LiteralPath $path -PathType Leaf)) {
                throw "The product MSI did not install $feature and its shortcut."
            }
            $link = $shell.CreateShortcut($path)
            try {
                $target = [Environment]::ExpandEnvironmentVariables($link.TargetPath)
                $directory = [Environment]::ExpandEnvironmentVariables($link.WorkingDirectory).TrimEnd([char[]]'\/')
                if ($target -ine $Gui -or $directory -ine $bin -or $link.Arguments) {
                    throw "$feature does not launch the installed FlitzZip GUI from its binary directory."
                }
            } finally { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($link) }
        }
    } finally { $null = [Runtime.InteropServices.Marshal]::FinalReleaseComObject($shell) }
}

# Open the actual .lnk through Windows Shell, observe the installed GUI, then close the owned process.
function Test-DistributionShortcutLaunch {
    param([string]$Shortcut, [string]$Gui, [string]$ProfileRoot)
    $start = [Diagnostics.ProcessStartInfo]::new($Shortcut)
    $start.UseShellExecute = $true
    $expectedGui = $Gui
    $settings = @{
        TEMP = $ProfileRoot
        TMP = $ProfileRoot
        FLITZZIP_GUI_SMOKE_SETTINGS_REDIRECT = '1'
        FLITZZIP_GUI_SMOKE_AUTO_CLOSE_MS = '30000'
        FLITZZIP_GUI_SMOKE_CLOSE_FILE = $null
    }
    Invoke-FlitzZipProcessEnvironment -Settings $settings -Action {
        $process = [Diagnostics.Process]::Start($start)
        if (-not $process) { throw 'Opening the Start Menu shortcut did not create an application process.' }
        try {
            $wait = [Diagnostics.Stopwatch]::StartNew()
            while (-not $process.HasExited -and $wait.ElapsedMilliseconds -lt 15000) {
                $process.Refresh()
                if ($process.MainWindowHandle -ne [IntPtr]::Zero) { break }
                Start-Sleep -Milliseconds 100
            }
            if ($process.HasExited -or $process.MainWindowHandle -eq [IntPtr]::Zero -or
                $process.MainModule.FileName -ine $expectedGui) {
                throw 'The Start Menu shortcut did not show a window from the installed FlitzZip executable.'
            }
            if (-not $process.CloseMainWindow() -or -not $process.WaitForExit(10000) -or $process.ExitCode -ne 0) {
                throw 'The installed desktop application did not close normally.'
            }
        } finally {
            try {
                if (-not $process.HasExited) {
                    $process.Kill()
                    if (-not $process.WaitForExit(5000)) { throw 'The owned shortcut launch did not terminate.' }
                }
            } finally { $process.Dispose() }
        }
    }
}

if (-not $PortableOnly) {
    $principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
    $installedRoot = Join-Path $env:ProgramFiles 'FlitzZip'
    $installedGui = Join-Path $installedRoot 'bin/FlitzZip.exe'
    $shortcuts = [ordered]@{
        DesktopShortcutFeature = Join-Path ([Environment]::GetFolderPath('CommonDesktopDirectory')) 'FlitzZip.lnk'
        StartMenuShortcutFeature = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'FlitzZip/FlitzZip.lnk'
    }
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator) -or
        @(Get-MsiRelatedProduct).Count -or (Test-Path -LiteralPath $installedRoot) -or
        @($shortcuts.Values | Where-Object { Test-Path -LiteralPath $_ }).Count) {
        throw 'CPU distribution validation requires an elevated, clean disposable machine.'
    }
}
$version = Resolve-FlitzZipProjectVersion -RepoRoot $repo
$base = Get-FlitzZipPackageBase -PackageVersion $version
$portable = Join-Path $repo "out/$base-portable.zip"
if (-not $PortableOnly) {
    $msi = Join-Path $repo "out/$base.msi"
    $identity = Assert-MsiUpgradeContract -Path $msi -ExpectedScope perMachine
    if ([string]::IsNullOrWhiteSpace($identity.ProductCode)) { throw 'Expected an MSI ProductCode.' }
}
$payload = Get-FlitzZipPortablePayload -Path $portable
$guidePaths = @{
    cliGuideSha256 = 'docs/cli.md'
    desktopGuideSha256 = 'docs/development/release-implementation-plan.md'
}
$guideHashes = @{}
foreach ($key in $guidePaths.Keys) {
    $path = $guidePaths[$key]
    $hash = (Get-FileHash -LiteralPath (Join-Path $repo $path) -ErrorAction Stop).Hash.ToLowerInvariant()
    if (!$payload.ContainsKey($path) -or $payload[$path].sha256 -cne $hash) {
        throw "The packaged guide must match this checkout: $path"
    }
    $guideHashes[$key] = $hash
}
$commit = git -C $repo rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $commit -cnotmatch '^[0-9a-f]{40}$') { throw 'Cannot identify package source.' }
if ($PortableOnly) {
    foreach ($directory in @($repo, (Join-Path $repo 'out'))) {
        $item = Get-Item -LiteralPath $directory -Force
        if (-not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Portable CPU evidence must use owned regular directories.'
        }
    }
    $evidence = (New-Item -ItemType Directory -Path (Join-Path $repo ('out/cpu-portable-distribution-' + [guid]::NewGuid().ToString('N')))).FullName
} else {
    $evidence = (New-Item -ItemType Directory -Path (Join-Path $repo ('out/cpu-distribution-' + [guid]::NewGuid().ToString('N')))).FullName
}
$scratch = (New-Item -ItemType Directory -Path (Join-Path $evidence 'work')).FullName
if (-not $PortableOnly) {
    $profileRoot = (New-Item -ItemType Directory -Path (Join-Path $scratch 'gui-profile')).FullName
    $preferences = Join-Path $profileRoot 'FlitzZip/gui-smoke-settings.json'
}
$source = Join-Path $scratch 'source'
$null = New-Item -ItemType Directory -Path (Join-Path $source 'notes'), (Join-Path $source 'empty')
[IO.File]::WriteAllBytes((Join-Path $source 'empty.bin'), [byte[]]@())
$fixture = Join-Path $source $relativeNote
[IO.File]::WriteAllBytes($fixture, [byte[]]@(0, 3, 10, 13, 128, 255))
$fixtureHash = (Get-FileHash -LiteralPath $fixture).Hash
$standardZip = Join-Path $scratch 'independent.zip'
[IO.Compression.ZipFile]::CreateFromDirectory($source, $standardZip)
$cabMember = 'cab-data.bin'
$cabSource = Join-Path $scratch $cabMember
$cabArchive = Join-Path $scratch 'independent.cab'
Copy-Item -LiteralPath $fixture -Destination $cabSource
Invoke-FlitzZipPackageTool -FilePath (Join-Path $env:SystemRoot 'System32/makecab.exe') `
    -Operation 'Create independent CAB' -Arguments @($cabSource, $cabArchive)
$cabHash = (Get-FileHash -LiteralPath $cabArchive).Hash.ToLowerInvariant()
$nativeArchive = Join-Path $source 'backup.flzip'
if (-not $PortableOnly) {
    $sentinel = Join-Path $installedRoot 'user-owned.txt'
}
try {
    Invoke-FlitzZipPortableSmoke -ArchivePath $portable -WorkRoot $scratch -Confirm:$false -Test {
        param($packageRoot, $workspace)
        $cli = Join-Path $packageRoot 'bin/flitzzip_cli.exe'
        foreach ($attempt in 1..2) {
            Invoke-FlitzZipPackageTool -FilePath $cli -Operation "Native backup $attempt" -Arguments @(
                'compress', '--format', 'flzip', '--force-cpu', '--verify-after-write', '--output', $nativeArchive, $source
            )
        }
        Test-DistributionRestore -PackageRoot $packageRoot -Phase 'portable'
        $matrixLog = Join-Path $evidence 'format-matrix.log'
        try {
            & (Join-Path $PSScriptRoot 'format_matrix_smoke.ps1') -Configuration Release -CliPath $cli -WorkRoot $workspace |
                Tee-Object -LiteralPath $matrixLog
        } catch {
            $_ | Out-String | Add-Content -LiteralPath $matrixLog -ErrorAction Continue
            throw
        }
    }
    if ($PortableOnly) {
        [ordered]@{
            schema = 'flitzzip.cpu-portable-distribution.v1'; sourceCommit = $commit; version = $version; passed = $true
            scope = 'portable-only'; payloadFiles = $payload.get_Count()
            portableSha256 = (Get-FileHash -LiteralPath $portable).Hash.ToLowerInvariant()
            guiSha256 = $payload['bin/FlitzZip.exe'].sha256
            cliSha256 = $payload['bin/flitzzip_cli.exe'].sha256
            cliGuideSha256 = $guideHashes.cliGuideSha256
            desktopGuideSha256 = $guideHashes.desktopGuideSha256
            fixtureSha256 = $fixtureHash.ToLowerInvariant(); nativeArchiveSha256 = (Get-FileHash -LiteralPath $nativeArchive).Hash.ToLowerInvariant()
            cabArchiveSha256 = $cabHash
            verifiedConsumers = @('portable'); msiValidation = 'HOLD_UNASSESSED'
            independentlyCheckedFlzipVersions = @(1, 6, 9, 10, 11)
            stagedMemberRecoveryVersions = @(1, 6, 11)
        } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence 'result.json') -Encoding utf8
        Write-Output "Portable CPU distribution validation passed. MSI unassessed. Evidence: $evidence"
    } else {
        try {
            Invoke-DistributionMsi 'install' '/i'
            Test-DistributionRestore -PackageRoot $installedRoot -Phase 'installed'
            Assert-DistributionShortcut -ProductCode $identity.ProductCode -Paths $shortcuts -Gui $installedGui
            Test-DistributionShortcutLaunch -Shortcut $shortcuts.StartMenuShortcutFeature -Gui $installedGui -ProfileRoot $profileRoot
            $preferencesHash = (Get-FileHash -LiteralPath $preferences).Hash.ToLowerInvariant()
            [IO.File]::WriteAllText($sentinel, 'Keep this file.')
            # Exercise repair of the CLI, both recovery guides and both Shell links.
            $missingGuides = @($guidePaths.Values | ForEach-Object { Join-Path $installedRoot $_ })
            Remove-Item -LiteralPath (@((Join-Path $installedRoot 'bin/flitzzip_cli.exe')) + $missingGuides +
                @($shortcuts.Values)) -Force
            Invoke-DistributionMsi 'repair' '/fas'
            Test-DistributionRestore -PackageRoot $installedRoot -Phase 'repaired'
            Assert-DistributionShortcut -ProductCode $identity.ProductCode -Paths $shortcuts -Gui $installedGui
            Test-DistributionShortcutLaunch -Shortcut $shortcuts.StartMenuShortcutFeature -Gui $installedGui -ProfileRoot $profileRoot
            if ((Get-FileHash -LiteralPath $preferences).Hash.ToLowerInvariant() -cne $preferencesHash) {
                throw 'Repair or subsequent startup changed the existing preferences.'
            }
            Write-Output 'Installed and repaired Start Menu shortcuts launched the packaged desktop app.'
        } finally {
            if ((Get-MsiRegistrationState -ProductCode $identity.ProductCode) -eq 5) { Invoke-DistributionMsi 'uninstall' '/x' }
        }
        Assert-FlitzZipUninstalledPayload -PackageRoot $installedRoot -Payload $payload
        if (@(Get-MsiRelatedProduct).Count -or @($shortcuts.Values | Where-Object { Test-Path -LiteralPath $_ }).Count -or
            [IO.File]::ReadAllText($sentinel) -cne 'Keep this file.' -or
            (Get-FileHash -LiteralPath $preferences).Hash.ToLowerInvariant() -cne $preferencesHash) {
            throw 'Uninstall kept installer-owned state or changed unrelated user data.'
        }
        [ordered]@{
            schema = 'flitzzip.cpu-distribution.v1'; sourceCommit = $commit; version = $version; passed = $true
            productCode = $identity.ProductCode; scope = 'perMachine'; payloadFiles = $payload.get_Count()
            portableSha256 = (Get-FileHash -LiteralPath $portable).Hash.ToLowerInvariant()
            msiSha256 = (Get-FileHash -LiteralPath $msi).Hash.ToLowerInvariant()
            guiSha256 = $payload['bin/FlitzZip.exe'].sha256
            cliSha256 = $payload['bin/flitzzip_cli.exe'].sha256
            cliGuideSha256 = $guideHashes.cliGuideSha256
            desktopGuideSha256 = $guideHashes.desktopGuideSha256
            fixtureSha256 = $fixtureHash.ToLowerInvariant(); nativeArchiveSha256 = (Get-FileHash -LiteralPath $nativeArchive).Hash.ToLowerInvariant()
            cabArchiveSha256 = $cabHash
            verifiedConsumers = @('portable', 'installed', 'repaired'); uninstalled = $true
            independentlyCheckedFlzipVersions = @(1, 6, 9, 10, 11)
            stagedMemberRecoveryVersions = @(1, 6, 11)
            verifiedShortcutFeatures = @($shortcuts.Keys)
            startMenuLaunches = @('installed', 'repaired'); userPreferencesSha256 = $preferencesHash
        } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence 'result.json') -Encoding utf8
        Write-Output "CPU distribution validation passed. Evidence: $evidence"
    }
} finally {
    if ($PortableOnly) {
        $owned = Get-Item -LiteralPath $scratch -Force
        $resolved = [IO.Path]::GetFullPath($owned.FullName)
        if ($resolved -cne [IO.Path]::GetFullPath($scratch) -or
            [IO.Path]::GetDirectoryName($resolved) -cne [IO.Path]::GetFullPath($evidence) -or
            -not $owned.PSIsContainer -or ($owned.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Refusing redirected portable CPU evidence cleanup.'
        }
        Remove-Item -LiteralPath $resolved -Recurse -Force
    } else {
        if (Test-Path -LiteralPath $sentinel) { Remove-Item -LiteralPath $sentinel -Force }
        if ((Test-Path -LiteralPath $installedRoot) -and -not @(Get-ChildItem -LiteralPath $installedRoot -Force).Count) {
            Remove-Item -LiteralPath $installedRoot
        }
        Remove-Item -LiteralPath $scratch -Recurse -Force
    }
}
