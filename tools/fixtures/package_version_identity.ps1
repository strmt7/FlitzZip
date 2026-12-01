$ErrorActionPreference = 'Stop'
. (Join-Path (Split-Path -Parent $PSScriptRoot) 'version.ps1')

# Purpose: Require the intended metadata or CLI check to reject an identity mismatch.
# Inputs: Probe and expected diagnostic prefix. Outputs: Throws on acceptance or unrelated failure.
function Assert-VersionIdentityRejection {
    param([scriptblock]$Probe, [string]$Diagnostic)
    try { & $Probe } catch {
        if ($_.Exception.Message.StartsWith($Diagnostic, [StringComparison]::Ordinal)) { return }
        throw
    }
    throw "Expected version identity rejection: $Diagnostic"
}

$version = '3.4.5-beta.1'
$other = '3.4.5-BETA.1'
$root = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("flitzzip-version-" + [guid]::NewGuid().ToString('N')))
try {
    Set-Content -LiteralPath (Join-Path $root.FullName 'CMakeCache.txt') -Value "FLITZZIP_PACKAGE_VERSION:STRING=$version"
    foreach ($sample in @(
        @{ Requested = $version; ArtifactVersion = $version; Diagnostic = '' }
        @{ Requested = $other; ArtifactVersion = $version; Diagnostic = 'Requested package version' }
        @{ Requested = $version; ArtifactVersion = $other; Diagnostic = 'CPack package file name' }
    )) {
        Set-Content -LiteralPath (Join-Path $root.FullName 'CPackConfig.cmake') -Value @(
            "set(CPACK_PACKAGE_FILE_NAME `"FlitzZip-$($sample.ArtifactVersion)-win64`")"
            'set(CPACK_PACKAGE_VERSION "3.4.5")'
        )
        $check = { Assert-FlitzZipPackageVersionMatchesBuild -BuildRoot $root.FullName -PackageVersion $sample.Requested }
        if ($sample.Diagnostic) { Assert-VersionIdentityRejection -Probe $check -Diagnostic $sample.Diagnostic }
        else { & $check }
    }
} finally {
    Remove-Item -LiteralPath $root.FullName -Recurse -Force
}

$line = "FlitzZip $version"
Assert-FlitzZipCliVersion -Lines @($line) -ExitCode 0 -PackageVersion $version
foreach ($sample in @(
    @{ Lines = @("FlitzZip $other"); Status = 0 }
    @{ Lines = @(); Status = 0 }
    @{ Lines = @($line, $line); Status = 0 }
    @{ Lines = @($line); Status = 1 }
)) {
    Assert-VersionIdentityRejection -Diagnostic 'CLI --version must report' -Probe {
        Assert-FlitzZipCliVersion -Lines $sample.Lines -ExitCode $sample.Status -PackageVersion $version
    }
}
Write-Output 'Portable package and CLI version identity controls passed.'
