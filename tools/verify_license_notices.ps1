param([string]$PackageRoot = '')

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$manifestPath = Join-Path $repo "resources\licenses\license-notices.json"
$generatorPath = Join-Path $repo "tools\generate_license_notices_header.ps1"

# Derive a display label from canonical imported-component metadata. This checks
# component/version identity only; the import verifier separately proves archive
# and source bytes. Reject structured or malformed versions before interpolation.
function Get-ImportedLicenseNoticeTitle {
    param(
        [Parameter(Mandatory = $true)]$Metadata,
        [Parameter(Mandatory = $true)][string]$Component,
        [Parameter(Mandatory = $true)][string]$Prefix
    )
    if ($Metadata -isnot [pscustomobject] -or $Metadata.component -isnot [string] -or
        $Metadata.component -cne $Component -or $Metadata.version -isnot [string] -or
        $Metadata.version -cnotmatch '^[0-9]+\.[0-9]+\.[0-9]+$') {
        throw 'Imported license notice requires a canonical component and release version.'
    }
    return "$Prefix $($Metadata.version)"
}

# Purpose: Assert that generated license notices are built from recorded source files only.
# Inputs: None; reads the license manifest and generator from the repository.
# Outputs: Throws on missing notice sources, stale generation failures, or GUI integration regressions.
function Test-LicenseNoticeGeneration {
    if (-not (Test-Path -LiteralPath $manifestPath)) {
        throw "License notice manifest is missing."
    }
    if (-not (Test-Path -LiteralPath $generatorPath)) {
        throw "License notice generator is missing."
    }
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    $lz4Import = Get-Content -LiteralPath (Join-Path $repo 'third_party/lz4/upstream.json') -Raw | ConvertFrom-Json
    $lz4Title = Get-ImportedLicenseNoticeTitle -Metadata $lz4Import -Component 'lz4' -Prefix 'LZ4'
    $requiredTitles = @(
        "FlitzZip",
        "miniz 3.1.2",
        "miniz component notices",
        "bzip2 1.0.8",
        "XZ Embedded",
        "LZMA SDK 26.06",
        $lz4Title,
        "LZ4 component notices",
        "Zstandard 1.5.7",
        "Zstandard component notices (1 of 2)",
        "Zstandard component notices (2 of 2)",
        "Lhasa 0.6.0",
        "Lhasa component notices",
        "wimlib 1.14.5",
        "wimlib dual-license terms",
        "wimlib LGPL alternative",
        "libdivsufsort-lite"
    )
    $titles = @($manifest.notices | ForEach-Object { [string]$_.title })
    foreach ($title in $requiredTitles) {
        if ($titles -notcontains $title) {
            throw "License notice manifest is missing required notice '$title'."
        }
    }
    $lz4Notice = @($manifest.notices | Where-Object { $_.title -ceq $lz4Title })
    if ($lz4Notice.Count -ne 1 -or [string]$lz4Notice[0].source -cne 'third_party/lz4/LICENSE') {
        throw 'The imported LZ4 notice must uniquely identify its checked-in upstream license text.'
    }
    $componentNoticeSources = @(
        @{ Title = 'miniz component notices'; Source = 'third_party/miniz/COMPONENT-NOTICES.txt' },
        @{ Title = 'LZ4 component notices'; Source = 'third_party/lz4/COMPONENT-NOTICES.txt' },
        @{ Title = 'Zstandard component notices (1 of 2)'; Source = 'third_party/zstd/COMPONENT-NOTICES-1.txt' },
        @{ Title = 'Zstandard component notices (2 of 2)'; Source = 'third_party/zstd/COMPONENT-NOTICES-2.txt' },
        @{ Title = 'Lhasa component notices'; Source = 'third_party/lhasa/COMPONENT-NOTICES.txt' }
    )
    foreach ($componentNoticeSource in $componentNoticeSources) {
        $componentNotice = @($manifest.notices | Where-Object { $_.title -ceq $componentNoticeSource.Title })
        if ($componentNotice.Count -ne 1 -or [string]$componentNotice[0].source -cne $componentNoticeSource.Source) {
            throw 'The component notice must uniquely identify its checked-in complete source notice text.'
        }
    }
    $flitzZipNotice = @($manifest.notices | Where-Object { $_.title -ceq "FlitzZip" })
    if ($flitzZipNotice.Count -ne 1 -or
        [string]$flitzZipNotice[0].source -cne 'LICENSES/AGPL-3.0-historical-root.txt') {
        throw "The FlitzZip notice must use the exact retained historical application license."
    }
    if ([string]$flitzZipNotice[0].group -cne "FlitzZip") {
        throw "The retained application license must be the only notice in the FlitzZip tab."
    }
    $misgrouped = @($manifest.notices | Where-Object {
            ($_.title -cne "FlitzZip" -and [string]$_.group -cne "Other") -or
            ($_.title -ceq "FlitzZip" -and [string]$_.group -cne "FlitzZip")
        })
    if ($misgrouped.Count -ne 0) {
        throw "Every non-application license notice must be grouped under the Other tab."
    }
    $archiveBacked = @($manifest.notices | Where-Object {
            ($_.PSObject.Properties.Name -contains "archive") -or
            ($_.PSObject.Properties.Name -contains "entry") -or
            ($_.PSObject.Properties.Name -contains "archive_sha256") -or
            -not ($_.PSObject.Properties.Name -contains "source")
        })
    if ($archiveBacked.Count -ne 0) {
        throw "License notices must use source-controlled text files, not build-time archive extraction."
    }
    $lzmaNotice = @($manifest.notices | Where-Object { $_.title -eq "LZMA SDK 26.06" } | Select-Object -First 1)
    if (-not $lzmaNotice -or [string]$lzmaNotice.source -ne "third_party/lzma_sdk/LICENSE") {
        throw "The LZMA SDK notice must use the checked-in upstream license text."
    }
    $wimNotice = @($manifest.notices | Where-Object { $_.title -eq "wimlib 1.14.5" })
    if ($wimNotice.Count -ne 1 -or [string]$wimNotice[0].source -ne "third_party/wimlib/COPYING.GPLv3.txt") {
        throw "The distributed wimlib notice must preserve the selected upstream GPLv3 license option."
    }
    $tempHeader = Join-Path $env:TEMP ("flitzzip-license-notices-" + [guid]::NewGuid().ToString("N") + ".hpp")
    try {
        & $generatorPath -ManifestPath $manifestPath -RepoRoot $repo -OutputPath $tempHeader
        if (-not (Test-Path -LiteralPath $tempHeader)) {
            throw "License notice generator did not produce the expected header."
        }
        $generated = Get-Content -LiteralPath $tempHeader -Raw
        foreach ($title in $requiredTitles) {
            if (-not $generated.Contains($title)) {
                throw "Generated license notice header is missing '$title'."
            }
        }
    } finally {
        if (Test-Path -LiteralPath $tempHeader) {
            Remove-Item -LiteralPath $tempHeader -Force -ErrorAction Stop
        }
    }
}

# Purpose: Assert that the About page exposes generated notices through the FlitzZip modal system.
# Inputs: None; scans GUI source contracts.
# Outputs: Throws when the GUI can drift to handwritten notices or platform-default dialogs.
function Test-LicenseNoticeGuiContract {
    $sources = @(
        (Join-Path $repo "src\app\main_window_license_dialog.cpp"),
        (Join-Path $repo "src\app\main_window_pages.cpp"),
        (Join-Path $repo "src\app\main_window_state.hpp"),
        (Join-Path $repo "src\app\main_window.hpp")
    )
    foreach ($source in $sources) {
        if (-not (Test-Path -LiteralPath $source)) {
            throw "License notice GUI source is missing: $source"
        }
    }
    $dialogSource = Get-Content -LiteralPath (Join-Path $repo "src\app\main_window_license_dialog.cpp") -Raw
    if ($dialogSource -notmatch '#include "flitzzip_license_notices\.hpp"') {
        throw "License dialog must include the generated notice header."
    }
    if ($dialogSource -match 'GNU GENERAL PUBLIC LICENSE|BSD License|ISC License|public domain by Igor Pavlov') {
        throw "License dialog must not hand-embed license text; use the generated notices."
    }
    if ($dialogSource -notmatch 'kLicenseNotices') {
        throw "License dialog must read from kLicenseNotices."
    }
    foreach ($requiredSnippet in @('license_notices_tab_rects', 'select_license_notices_tab', 'notice.group')) {
        if (-not $dialogSource.Contains($requiredSnippet)) {
            throw "License dialog must expose data-driven FlitzZip/Other notice tabs; missing $requiredSnippet."
        }
    }
    if ($dialogSource -match 'CreateWindowExW.*(EDIT|RICHEDIT)|OpenClipboard|SetClipboardData|WM_COPY') {
        throw "License dialog must render non-selectable text and must not expose clipboard copy paths."
    }
    $aboutSource = Get-Content -LiteralPath (Join-Path $repo "src\app\main_window_pages.cpp") -Raw
    if (-not $aboutSource.Contains('L"Licenses"')) {
        throw "About page must expose a Licenses button."
    }
}

# Purpose: Verify that installed notice text matches every recorded original license exactly.
# Inputs: An existing installer/portable staging root; no files are modified.
# Outputs: Throws on an omitted, linked, or modified notice or a different notice manifest.
function Test-LicensePackage {
    param([Parameter(Mandatory = $true)][string]$Root)

    $package = [IO.Path]::GetFullPath($Root)
    $installedManifest = Join-Path $package 'licenses\license-notices.json'
    if (-not (Test-Path -LiteralPath $installedManifest -PathType Leaf) -or
        (Get-FileHash -LiteralPath $installedManifest).Hash -ne
        (Get-FileHash -LiteralPath $manifestPath).Hash) {
        throw 'Packaged license manifest is missing or differs from the reviewed source.'
    }
    $applicationLicense = Join-Path $package 'LICENSE'
    $historicalLicense = Join-Path $repo 'LICENSES/AGPL-3.0-historical-root.txt'
    if (-not (Test-Path -LiteralPath $applicationLicense -PathType Leaf) -or
        ((Get-Item -LiteralPath $applicationLicense).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        (Get-FileHash -LiteralPath $applicationLicense).Hash -cne (Get-FileHash -LiteralPath $historicalLicense).Hash) {
        throw 'Packaged application license differs from the retained historical text.'
    }
    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    foreach ($notice in $manifest.notices) {
        $relative = [string]$notice.source
        if ([IO.Path]::IsPathRooted($relative) -or $relative -match '(^|[\\/])\.\.([\\/]|$)') {
            throw "License source must be repository-relative: $relative"
        }
        $installed = Join-Path $package (Join-Path 'licenses' $relative)
        if (-not (Test-Path -LiteralPath $installed -PathType Leaf)) {
            throw "Packaged license text is missing: $relative"
        }
        if ((Get-Item -LiteralPath $installed).Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Packaged license text must not be linked: $relative"
        }
        if ((Get-FileHash -LiteralPath $installed).Hash -ne
            (Get-FileHash -LiteralPath (Join-Path $repo $relative)).Hash) {
            throw "Packaged license text differs from the original: $relative"
        }
    }
}

Test-LicenseNoticeGeneration
Test-LicenseNoticeGuiContract
if ($PackageRoot) { Test-LicensePackage -Root $PackageRoot }
Write-Output "License notice verification passed."
