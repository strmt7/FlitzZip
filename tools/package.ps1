param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Configuration = "Release",
    [string]$PackageVersion = "",
    [switch]$AllowCpuValidationPackage,
    [switch]$CreateMsi
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo "build"
$stage = Join-Path $repo "out\install-$Configuration"
. (Join-Path $PSScriptRoot "version.ps1")
. (Join-Path $PSScriptRoot "cmake_toolchain.ps1")
. (Join-Path $PSScriptRoot "package_runtime.ps1")
if ($CreateMsi) {
    Assert-FlitzZipWixZeroFeeAdmission
    Import-Module (Join-Path $PSScriptRoot 'msi_database.psm1') -Force
}

$PackageVersion = Resolve-FlitzZipPackageVersion -RepoRoot $repo -RequestedVersion $PackageVersion
if ($CreateMsi) { $null = Assert-FlitzZipMsiPackageVersion -PackageVersion $PackageVersion }
$packageBase = Get-FlitzZipPackageBase -PackageVersion $PackageVersion
$package = Join-Path $repo "out\$packageBase-portable.zip"
# Purpose: Ensure WiX v7 has an explicit maintainer EULA acceptance before MSI creation.
# Inputs: WixPath is the resolved wix.exe path.
# Outputs: Accepts the configured EULA for the current user profile or throws when the repository variable is absent.
function Confirm-WixEula {
    param([string]$WixPath)
    Assert-FlitzZipWixZeroFeeAdmission
    if ($env:FLITZZIP_ACCEPT_WIX_OSMF_EULA -ne "wix7") {
        throw "MSI packaging with WiX v7 requires FLITZZIP_ACCEPT_WIX_OSMF_EULA=wix7 after accepting the WiX OSMF EULA."
    }
    & $WixPath eula accept $env:FLITZZIP_ACCEPT_WIX_OSMF_EULA
    if ($LASTEXITCODE -ne 0) {
        throw "WiX EULA acceptance command failed."
    }
}

# Purpose: Install the pinned WiX UI extension required by CPack's WiX generator.
# Inputs: WixPath and Extension are the qualified checkout-local tool and exact extension version.
# Outputs: Makes `WixToolset.UI.wixext` available to WiX or throws on install failure.
function Install-WixUiExtension {
    param([string]$WixPath, [string]$Extension)
    Assert-FlitzZipWixZeroFeeAdmission
    & $WixPath extension add --global $Extension
    if ($LASTEXITCODE -ne 0) {
        throw "WiX UI extension installation failed."
    }
}

# Purpose: Read one MSI Property table value through the Windows Installer API.
# Inputs: `MsiPath` is the generated MSI path and `Name` is the property key.
# Outputs: Returns the property value, or throws when the property cannot be queried.
function Read-MsiProperty {
    param(
        [string]$MsiPath,
        [string]$Name
    )
    $rows = @(Get-MsiTable -Path $MsiPath -Table Property | Where-Object { $_.Property -ceq $Name })
    if ($rows.Count -ne 1) { throw "MSI property '$Name' is missing or ambiguous in $MsiPath." }
    return $rows[0].Value
}

# Purpose: Normalize MSI and CPack GUID strings before comparing installer identity.
# Inputs: GuidText is a GUID with or without braces.
# Outputs: Returns the canonical uppercase braced GUID or throws when the text is not a GUID.
function Format-MsiGuid {
    param(
        [Parameter(Mandatory = $true)]
        [string]$GuidText
    )

    $parsed = [System.Guid]::Parse($GuidText.Trim().Trim("{", "}"))
    return ("{0:B}" -f $parsed).ToUpperInvariant()
}

if (-not (Test-Path $build)) {
    throw "Build directory not found. Run tools/build.ps1 first."
}

$cachePath = Join-Path $build "CMakeCache.txt"
if (-not (Test-Path -LiteralPath $cachePath)) {
    throw "CMake cache not found. Run tools/build.ps1 first."
}
$cacheLines = Get-Content -LiteralPath $cachePath
Assert-FlitzZipLegacyInstallGraph -CacheLines $cacheLines
Assert-FlitzZipPackageVersionMatchesBuild -BuildRoot $build -PackageVersion $PackageVersion
$hipEntry = $cacheLines | Where-Object { $_ -match '^FLITZZIP_ENABLE_HIP:[^=]+=.+$' } | Select-Object -First 1
$hipEnabled = $hipEntry -match '=ON$'
if (-not $hipEnabled -and -not $AllowCpuValidationPackage) {
    throw "Refusing to package a CPU-only FlitzZip build. Rebuild with AMD HIP enabled, or pass -AllowCpuValidationPackage only for internal CI validation artifacts that will not be released."
}

foreach ($directory in @($repo, (Join-Path $repo 'out'), $stage)) {
    if ((Test-Path -LiteralPath $directory) -and
        ((Get-Item -LiteralPath $directory -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'Refusing packaging through a redirected workspace or staging directory.'
    }
}
$expectedStage = [IO.Path]::GetFullPath((Join-Path $repo "out/install-$Configuration"))
if ([IO.Path]::GetFullPath($stage) -cne $expectedStage) {
    throw 'Package staging directory is outside its exact owned workspace location.'
}
if (Test-Path -LiteralPath $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stage | Out-Null
$cmake = Find-CMake -RepoRoot $repo
& $cmake --install $build --config $Configuration --prefix $stage
if ($LASTEXITCODE -ne 0) { throw "Package staging failed: $LASTEXITCODE" }
$installedPayload = Get-FlitzZipInstalledPayload -StageRoot $stage -InstallManifest (Join-Path $build 'install_manifest.txt')
& (Join-Path $PSScriptRoot 'verify_license_notices.ps1') -PackageRoot $stage
Assert-FlitzZipPackagedRuntime -PackageRoot $stage -HipEnabled $hipEnabled

$cli = Join-Path $stage "bin\flitzzip_cli.exe"
if (-not (Test-Path -LiteralPath $cli)) {
    throw "Staged CLI was not produced: $cli"
}
if ($hipEnabled) {
    $manifest = Join-Path $stage "flitzzip-runtime-dependencies.json"
    if (-not (Test-Path -LiteralPath $manifest)) {
        throw "HIP runtime dependency manifest was not staged: $manifest"
    }
    if (Get-Variable PSNativeCommandUseErrorActionPreference -ErrorAction SilentlyContinue) {
        $PSNativeCommandUseErrorActionPreference = $false
    }
    $dependencyOutput = & $cli dependency-check 2>&1
    $dependencyExit = $LASTEXITCODE
    # Build-machine diagnostics belong in validation logs, never in the install payload.
    $dependencyOutput | Write-Output
    Assert-FlitzZipHipDependencyState -Output $dependencyOutput -ExitCode $dependencyExit
}

New-Item -ItemType Directory -Force -Path (Split-Path -Parent $package) | Out-Null
$package = Publish-FlitzZipGeneratedPackage -OutputDirectory (Join-Path $repo 'out') `
    -FileName (Split-Path -Leaf $package) -Generate {
        param($candidate)
        New-FlitzZipPortablePackage -Path $candidate -Payload $installedPayload -Confirm:$false
    } -Validate {
        param($candidate)
        Assert-FlitzZipPortablePayload -Path $candidate -Payload $installedPayload
    }
Write-Output "Created $package"

$zipHash = Get-FileHash -Algorithm SHA256 -LiteralPath $package
Set-Content -LiteralPath "$package.sha256" -Value "$($zipHash.Hash.ToLowerInvariant())  $(Split-Path -Leaf $package)"
Write-Output "Created $package.sha256"

if ($CreateMsi) {
    $cpack = Join-Path (Split-Path -Parent $cmake) "cpack.exe"
    if (-not (Test-Path $cpack)) {
        throw "CPack was not found next to CMake at $cmake."
    }
    Invoke-FlitzZipWixEnvironment -RepoRoot $repo -Action {
        param($wix, $extension)
        Confirm-WixEula -WixPath $wix
        Install-WixUiExtension -WixPath $wix -Extension $extension
        $wixArguments = @(Get-FlitzZipWixUiArgument -RepoRoot $repo)
        $msi = Publish-FlitzZipGeneratedPackage -OutputDirectory (Join-Path $repo 'out') `
            -FileName "$packageBase.msi" -Generate {
                param($candidate)
                Invoke-FlitzZipPackageTool -FilePath $cpack -Operation 'MSI generation' -Arguments (@(
                    '-G', 'WIX', '-C', $Configuration, '--config', (Join-Path $build 'CPackConfig.cmake'),
                    '-B', (Split-Path -Parent $candidate)) + $wixArguments)
            } -Validate {
                param($msi)
                $expectedScope = Read-FlitzZipCMakeCacheValue -BuildRoot $build -Name 'FLITZZIP_MSI_INSTALL_SCOPE'
                $null = Assert-MsiUpgradeContract -Path $msi -ExpectedScope $expectedScope
                $expectedProductVersion = Read-FlitzZipCPackValue -BuildRoot $build -Name "CPACK_PACKAGE_VERSION"
                $expectedProductCode = Format-MsiGuid -GuidText (Read-FlitzZipCPackValue -BuildRoot $build -Name "CPACK_WIX_PRODUCT_GUID")
                $expectedUpgradeCode = Format-MsiGuid -GuidText (Read-FlitzZipCPackValue -BuildRoot $build -Name "CPACK_WIX_UPGRADE_GUID")
                $manufacturer = Read-MsiProperty -MsiPath $msi -Name "Manufacturer"
                if ($manufacturer -ne "Efstratios Mitridis") {
                    throw "MSI Manufacturer was '$manufacturer'; expected 'Efstratios Mitridis'."
                }
                $productVersion = Read-MsiProperty -MsiPath $msi -Name "ProductVersion"
                if ($productVersion -ne $expectedProductVersion) {
                    throw "MSI ProductVersion was '$productVersion'; expected '$expectedProductVersion'."
                }
                $productCode = Format-MsiGuid -GuidText (Read-MsiProperty -MsiPath $msi -Name "ProductCode")
                if ($productCode -ne $expectedProductCode) {
                    throw "MSI ProductCode was '$productCode'; expected deterministic product code '$expectedProductCode'."
                }
                $upgradeCode = Format-MsiGuid -GuidText (Read-MsiProperty -MsiPath $msi -Name "UpgradeCode")
                if ($upgradeCode -ne $expectedUpgradeCode) {
                    throw "MSI UpgradeCode was '$upgradeCode'; expected stable upgrade code '$expectedUpgradeCode'."
                }
        }
        $msiHash = Get-FileHash -Algorithm SHA256 -LiteralPath $msi
        Set-Content -LiteralPath "$msi.sha256" -Value "$($msiHash.Hash.ToLowerInvariant())  $(Split-Path -Leaf $msi)"
        Write-Output "Created $msi"
        Write-Output "Created $msi.sha256"
    }
}
