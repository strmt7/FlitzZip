#Requires -Version 7.0
# Exercise internal CPU packages on a clean Windows machine. The caller owns the built ZIP and MSI.
param([switch]$DisposableMachine)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
if (-not $DisposableMachine) { throw 'Installing the CPU validation package requires -DisposableMachine.' }
$repo = Split-Path -Parent $PSScriptRoot
$relativeNote = 'notes/' + [char]0x0394 + '.txt'
. (Join-Path $PSScriptRoot 'version.ps1')
. (Join-Path $PSScriptRoot 'package_runtime.ps1')
. (Join-Path $PSScriptRoot 'native_test_selection.ps1')
Import-Module (Join-Path $PSScriptRoot 'msi_database.psm1') -Force
Import-Module (Join-Path $PSScriptRoot 'msi_process.psm1') -Force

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

# Restore both archives through this consumer. An occupied last file must still be counted by compact inspection.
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
    # The expected conflict code must not become the calling workflow step's exit status.
    $global:LASTEXITCODE = 0
}

# Use one verbose log per transaction. An unsuccessful repair or uninstall remains attributable to its phase.
function Invoke-DistributionMsi {
    param([string]$Phase, [string]$Verb)
    $log = Join-Path $evidence "$Phase.log"
    Invoke-CheckedMsiExec -Phase $Phase -Arguments @($Verb, $msi, '/qn', '/norestart', '/L*v', $log) -LogPath $log
}

$principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
$installedRoot = Join-Path $env:ProgramFiles 'FlitzZip'
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator) -or
    @(Get-MsiRelatedProduct).Count -or (Test-Path -LiteralPath $installedRoot)) {
    throw 'CPU distribution validation requires an elevated, clean disposable machine.'
}
$version = Resolve-FlitzZipProjectVersion -RepoRoot $repo
$base = Get-FlitzZipPackageBase -PackageVersion $version
$portable = Join-Path $repo "out/$base-portable.zip"
$msi = Join-Path $repo "out/$base.msi"
$identity = Assert-MsiUpgradeContract -Path $msi -ExpectedScope perMachine
if ([string]::IsNullOrWhiteSpace($identity.ProductCode)) { throw 'Expected an MSI ProductCode.' }
$payload = Get-FlitzZipPortablePayload -Path $portable
$commit = git -C $repo rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $commit -cnotmatch '^[0-9a-f]{40}$') { throw 'Cannot identify package source.' }
$evidence = (New-Item -ItemType Directory -Path (Join-Path $repo ('out/cpu-distribution-' + [guid]::NewGuid().ToString('N')))).FullName
$scratch = (New-Item -ItemType Directory -Path (Join-Path $evidence 'work')).FullName
$source = Join-Path $scratch 'source'
$null = New-Item -ItemType Directory -Path (Join-Path $source 'notes'), (Join-Path $source 'empty')
[IO.File]::WriteAllBytes((Join-Path $source 'empty.bin'), [byte[]]@())
$fixture = Join-Path $source $relativeNote
[IO.File]::WriteAllBytes($fixture, [byte[]]@(0, 3, 10, 13, 128, 255))
$fixtureHash = (Get-FileHash -LiteralPath $fixture).Hash
$standardZip = Join-Path $scratch 'independent.zip'
[IO.Compression.ZipFile]::CreateFromDirectory($source, $standardZip)
$nativeArchive = Join-Path $source 'backup.flzip'
$sentinel = Join-Path $installedRoot 'user-owned.txt'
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
        $wireCheck = Join-Path $PSScriptRoot 'native_wire_interop.py'
        & python -B $wireCheck --cli $cli --work-root $workspace | Tee-Object -FilePath (Join-Path $evidence 'native-wire.log')
        if ($LASTEXITCODE -ne 0) { throw "Packaged FLZIP wire and recovery checks failed with exit code $LASTEXITCODE." }
        & (Join-Path $PSScriptRoot 'format_matrix_smoke.ps1') -Configuration Release -CliPath $cli -WorkRoot $workspace
    }
    try {
        Invoke-DistributionMsi 'install' '/i'
        Test-DistributionRestore -PackageRoot $installedRoot -Phase 'installed'
        [IO.File]::WriteAllText($sentinel, 'Keep this file.')
        # Force repair to reconstruct actual installed product bytes.
        Remove-Item -LiteralPath (Join-Path $installedRoot 'bin/flitzzip_cli.exe') -Force
        Invoke-DistributionMsi 'repair' '/fa'
        Test-DistributionRestore -PackageRoot $installedRoot -Phase 'repaired'
    } finally {
        if ((Get-MsiRegistrationState -ProductCode $identity.ProductCode) -eq 5) { Invoke-DistributionMsi 'uninstall' '/x' }
    }
    Assert-FlitzZipUninstalledPayload -PackageRoot $installedRoot -Payload $payload
    if (@(Get-MsiRelatedProduct).Count -or [IO.File]::ReadAllText($sentinel) -cne 'Keep this file.') {
        throw 'Uninstall changed the unrelated file or left the product registered.'
    }
    [ordered]@{
        schema = 'flitzzip.cpu-distribution.v1'; sourceCommit = $commit; version = $version; passed = $true
        productCode = $identity.ProductCode; scope = 'perMachine'; payloadFiles = $payload.get_Count()
        portableSha256 = (Get-FileHash -LiteralPath $portable).Hash.ToLowerInvariant()
        msiSha256 = (Get-FileHash -LiteralPath $msi).Hash.ToLowerInvariant()
        guiSha256 = $payload['bin/FlitzZip.exe'].sha256
        cliSha256 = $payload['bin/flitzzip_cli.exe'].sha256
        fixtureSha256 = $fixtureHash.ToLowerInvariant(); nativeArchiveSha256 = (Get-FileHash -LiteralPath $nativeArchive).Hash.ToLowerInvariant()
        verifiedConsumers = @('portable', 'installed', 'repaired'); uninstalled = $true
        independentlyCheckedFlzipVersions = @(1, 6)
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidence 'result.json') -Encoding utf8
    Write-Output "CPU distribution validation passed. Evidence: $evidence"
} finally {
    if (Test-Path -LiteralPath $sentinel) { Remove-Item -LiteralPath $sentinel -Force }
    if ((Test-Path -LiteralPath $installedRoot) -and -not @(Get-ChildItem -LiteralPath $installedRoot -Force).Count) {
        Remove-Item -LiteralPath $installedRoot
    }
    Remove-Item -LiteralPath $scratch -Recurse -Force
}
