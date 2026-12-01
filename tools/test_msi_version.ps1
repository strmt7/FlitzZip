$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'version.ps1')
. (Join-Path $PSScriptRoot 'cmake_toolchain.ps1')
$repo = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'fixtures/package_version_identity.ps1')
$cmake = Find-CMake -RepoRoot $repo
$policy = Join-Path $repo 'cmake/FlitzZipMsiVersion.cmake'
# Purpose: Check that native version validation rejected the requested value for the expected reason.
# Inputs: CMake script arguments and expected policy diagnostic. Outputs: Throws on success or a different error.
function Assert-CMakeVersionRejection {
    param([string[]]$Arguments, [string]$Diagnostic)
    # Windows PowerShell 5 presents redirected native stderr as error records.
    $savedErrorAction = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $output = & $cmake @Arguments 2>&1
        $nativeExit = $LASTEXITCODE
    } finally { $ErrorActionPreference = $savedErrorAction }
    if ($nativeExit -eq 0 -or ($output -join "`n") -notmatch $Diagnostic) {
        throw "Expected '$Diagnostic' from cmake $($Arguments -join ' '), got $nativeExit and $output"
    }
}

$displayPolicy = Join-Path $repo 'cmake/FlitzZipPackageVersion.cmake'
$numericFixture = Join-Path $PSScriptRoot 'fixtures/package_version.cmake'
foreach ($value in @('12.34.56', '12.34.56-0', '12.34.56-1beta', '12.34.56-01beta',
        '12.34.56-alpha.01beta', '12.34.56-001a.2-z', '12.34.56--')) {
    if ((Assert-FlitzZipPackageVersion -Version $value) -cne $value -or
        (Get-FlitzZipNumericPackageVersion -PackageVersion $value) -cne '12.34.56') {
        throw "Display or numeric package version changed: $value"
    }
    & $cmake "-DFLITZZIP_PACKAGE_VERSION=$value" '-DEXPECTED_NUMERIC_VERSION=12.34.56' -P $numericFixture
    if ($LASTEXITCODE -ne 0) { throw "CMake rejected a valid display version: $value" }
}
foreach ($value in @('01.2.3', '1.2.3-01', '1.2.3-a.01', '1.2.3-a..b', '1.2.3-',
        '1.2.3+build', '1.2.3-a_b', ('1.2.3-' + [char]0x212A))) {
    $rejected = $false
    try { $null = Assert-FlitzZipPackageVersion -Version $value } catch { $rejected = $true }
    if (-not $rejected) { throw "Invalid display version accepted: $value" }
    Assert-CMakeVersionRejection -Arguments @("-DFLITZZIP_PACKAGE_VERSION=$value", '-P', $displayPolicy) `
        -Diagnostic 'FLITZZIP_PACKAGE_VERSION must be SemVer'
}
foreach ($value in @('0.0.0', '0.8.0', '1.0.0', '31.4.128', '255.255.65535')) {
    if ((Assert-FlitzZipMsiPackageVersion -PackageVersion $value) -cne $value) { throw 'MSI version changed.' }
    & $cmake '-DCPACK_GENERATOR=WIX' "-DCPACK_FLITZZIP_PACKAGE_VERSION=$value" -P $policy
    if ($LASTEXITCODE -ne 0) { throw "CPack rejected a valid MSI version: $value" }
}
foreach ($value in @('256.0.0', '1.256.0', '1.0.65536', '99999999999999999999.0.0',
        '1.0.0-beta.1', '1.0.0-01beta', '1.0.0-rc.1', '1.0.0.1', '01.0.0', 'v1.0.0', 'latest')) {
    $rejected = $false
    try { $null = Assert-FlitzZipMsiPackageVersion -PackageVersion $value } catch { $rejected = $true }
    if (-not $rejected) { throw "Unsafe installer version accepted: $value" }
    Assert-CMakeVersionRejection -Arguments @('-DCPACK_GENERATOR=WIX', "-DCPACK_FLITZZIP_PACKAGE_VERSION=$value", '-P', $policy) `
        -Diagnostic 'MSI (requires|version)'
}
& $cmake '-DCPACK_GENERATOR=ZIP' '-DCPACK_FLITZZIP_PACKAGE_VERSION=1.0.0-beta.1' -P $policy
if ($LASTEXITCODE -ne 0) { throw 'Portable developer builds lost SemVer support.' }
$global:LASTEXITCODE = 0
Write-Output 'Portable display versions and MSI numeric ordering and bounds contracts passed.'
