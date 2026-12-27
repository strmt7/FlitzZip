# Purpose: Validate the exact two-theme FlitzZip documentation cover sources.
# Inputs: Root README and the exact local SVG assets; the product SVG is independent.
# Outputs: Throws on invalid markup or artwork; does not execute or render an SVG.

# Purpose: Check that the README opens with the left-aligned cover, exact badges and navigation.
# Inputs: Complete README text.
# Outputs: Throws if the reviewed cover, badge roster or navigation prefix differs.
function Assert-FlitzZipReadmeCoverMarkup {
    param([Parameter(Mandatory = $true)][string]$Text)

    $navigation = @(
        '[README](README.md)'
        '[License](LICENSING.md)'
        '[Contributing](CONTRIBUTING.md)'
        '[Security](SECURITY.md)'
        '[Documentation](docs/README.md)'
    ) -join (' ' + [char]0x00B7 + ' ')
    $expected = @(
        '<p align="left">'
        '  <picture>'
        '    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/flitzzip-cover-dark.svg">'
        '    <img src="docs/brand/flitzzip-cover-light.svg" alt="FlitzZip logo" width="760">'
        '  </picture>'
        '</p>'
        ''
        '<!-- BEGIN FLITZ BADGES -->'
        '[![License: mixed license scope; see licensing index](https://img.shields.io/static/v1?label=License&message=Mixed%20license&color=orange&style=flat)](LICENSING.md)'
        '[![Windows checks](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzZip/windows-ci.yml?branch=main&event=push&label=Windows%20checks&style=flat)](https://github.com/strmt7/FlitzZip/actions/workflows/windows-ci.yml)'
        '[![Code scanning](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzZip/security-code-scanning.yml?branch=main&label=Code%20scanning&style=flat)](https://github.com/strmt7/FlitzZip/actions/workflows/security-code-scanning.yml)'
        '[![Lint](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzZip/lint.yml?branch=main&event=push&label=Lint&style=flat)](https://github.com/strmt7/FlitzZip/actions/workflows/lint.yml)'
        '[![Commits](https://img.shields.io/github/commit-activity/m/strmt7/FlitzZip?label=Commits&style=flat)](https://github.com/strmt7/FlitzZip/commits/main)'
        '<!-- END FLITZ BADGES -->'
        ''
        $navigation
        ''
        ''
    ) -join "`n"
    if (-not $Text.Replace("`r`n", "`n").StartsWith($expected, [StringComparison]::Ordinal)) {
        throw 'README cover must be the exact left-aligned two-theme block, followed by the reviewed badge roster and navigation.'
    }
}

# Purpose: Require an exact SVG element and attribute vocabulary.
# Inputs: Expected local element name, attribute values and actual XML element.
# Outputs: Throws for missing, added or changed data; ignores attribute ordering only.
function Assert-FlitzZipCoverElement {
    param(
        [Parameter(Mandatory = $true)][System.Xml.XmlElement]$Element,
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][hashtable]$Attributes
    )

    if ($Element.Name -cne $Name -or $Element.NamespaceURI -cne 'http://www.w3.org/2000/svg' -or
        $Element.Attributes.Count -ne $Attributes.Count) {
        throw "Unexpected FlitzZip README cover element or attributes: expected $Name."
    }
    foreach ($attribute in $Attributes.Keys) {
        if (-not $Element.HasAttribute($attribute) -or $Element.GetAttribute($attribute) -cne $Attributes[$attribute]) {
            throw "Incorrect FlitzZip README cover attribute: $Name.$attribute."
        }
    }
}

# Purpose: Validate one bounded documentation-only SVG without running it.
# Inputs: SVG text and whether this is the dark cover.
# Outputs: Throws for wrong layout, altered icon, external resources or extra drawing elements.
function Assert-FlitzZipReadmeCoverSvg {
    param(
        [Parameter(Mandatory = $true)][string]$Text,
        [switch]$Dark
    )

    $settings = [System.Xml.XmlReaderSettings]::new()
    $settings.DtdProcessing = [System.Xml.DtdProcessing]::Prohibit
    $settings.XmlResolver = $null
    $settings.MaxCharactersInDocument = 65536
    $inputText = [System.IO.StringReader]::new($Text)
    try {
        $reader = [System.Xml.XmlReader]::Create($inputText, $settings)
        try {
            $document = [System.Xml.XmlDocument]::new()
            $document.XmlResolver = $null
            $document.Load($reader)
        } finally {
            $reader.Dispose()
        }
    } finally {
        $inputText.Dispose()
    }

    foreach ($node in $document.ChildNodes) {
        if ($node.NodeType -notin @([System.Xml.XmlNodeType]::XmlDeclaration, [System.Xml.XmlNodeType]::Element)) {
            throw 'README cover must not contain XML instructions or other top-level content.'
        }
    }
    $root = $document.DocumentElement
    Assert-FlitzZipCoverElement -Element $root -Name 'svg' -Attributes @{
        xmlns = 'http://www.w3.org/2000/svg'; width = '2000'; height = '640'
        viewBox = '0 0 2000 640'; role = 'img'; 'aria-labelledby' = 'title desc'
    }
    $expectedCount = if ($Dark) { 5 } else { 4 }
    $children = @($root.ChildNodes | Where-Object { $_ -is [System.Xml.XmlElement] })
    if ($children.Count -ne $expectedCount -or $root.ChildNodes.Count -ne $children.Count) {
        throw 'README cover must contain only its accessible labels, expected background, mark and wordmark.'
    }
    Assert-FlitzZipCoverElement -Element $children[0] -Name 'title' -Attributes @{ id = 'title' }
    Assert-FlitzZipCoverElement -Element $children[1] -Name 'desc' -Attributes @{ id = 'desc' }
    if ($children[0].InnerText -cne 'FlitzZip' -or [string]::IsNullOrWhiteSpace($children[1].InnerText) -or
        $children[0].ChildNodes.Count -ne 1 -or $children[1].ChildNodes.Count -ne 1 -or
        $children[0].FirstChild.NodeType -ne [System.Xml.XmlNodeType]::Text -or
        $children[1].FirstChild.NodeType -ne [System.Xml.XmlNodeType]::Text) {
        throw 'README cover requires a FlitzZip title and a plain-text description.'
    }

    $markIndex = 2
    $wordmarkColor = '#15171c'
    if ($Dark) {
        Assert-FlitzZipCoverElement -Element $children[2] -Name 'rect' -Attributes @{
            width = '2000'; height = '640'; fill = '#11151b'
        }
        if ($children[2].HasChildNodes) { throw 'README cover background must not contain drawing children.' }
        $markIndex = 3
        $wordmarkColor = '#f5f7fa'
    }
    $mark = $children[$markIndex]
    Assert-FlitzZipCoverElement -Element $mark -Name 'g' -Attributes @{
        id = 'flitzzip-logo-mark'; transform = 'translate(140 60) scale(2.5)'; fill = 'none'
        stroke = '#ff303a'; 'stroke-width' = '16'; 'stroke-linejoin' = 'round'; 'stroke-linecap' = 'round'
    }
    $layers = @(
        'M84 0 L168 42 L84 84 L0 42 Z'
        'M84 62 L168 104 L84 146 L0 104 Z'
        'M84 124 L168 166 L84 208 L0 166 Z'
    )
    if ($mark.ChildNodes.Count -ne $layers.Count) { throw 'README cover must contain exactly three archive layers.' }
    for ($index = 0; $index -lt $layers.Count; $index++) {
        $layer = $mark.ChildNodes.Item($index)
        Assert-FlitzZipCoverElement -Element $layer -Name 'path' -Attributes @{
            id = "flitzzip-logo-layer-$($index + 1)"; d = $layers[$index]
        }
        if ($layer.HasChildNodes) { throw 'README cover archive layers must not contain drawing children.' }
    }

    $wordmark = $children[$markIndex + 1]
    $outline = $wordmark.GetAttribute('d')
    Assert-FlitzZipCoverElement -Element $wordmark -Name 'path' -Attributes @{
        id = 'flitzzip-wordmark'; fill = $wordmarkColor; 'fill-rule' = 'evenodd'
        transform = 'matrix(0.956084763612 0 0 0.956084763612 31.6189701997 42.1292608125)'; d = $outline
    }
    if ($wordmark.HasChildNodes) { throw 'README cover wordmark must be a standalone outline.' }
    # Both themes must use the exact same reviewed Segoe UI Bold drawing, not merely path-shaped text.
    $sha256 = [System.Security.Cryptography.SHA256]::Create()
    try {
        $digest = [BitConverter]::ToString($sha256.ComputeHash([Text.Encoding]::UTF8.GetBytes($outline))).Replace('-', '')
    } finally {
        $sha256.Dispose()
    }
    if ($digest -cne '2AD1E14329BC5F45C5FDCDBD09E6CFEB849617F8C0E2CD3B4A2941A766A698FF') {
        throw 'README cover wordmark must match the reviewed outline shared by both themes.'
    }
}

# Purpose: Enforce the rendered README cover without changing product branding.
# Inputs: Repository root; paths are fixed and cover bytes are size-bounded before parsing.
# Outputs: Returns silently on success; throws on missing or invalid coverage.
function Assert-FlitzZipReadmeCover {
    param([Parameter(Mandatory = $true)][string]$RepoRoot)

    Assert-FlitzZipReadmeCoverMarkup -Text ([IO.File]::ReadAllText((Join-Path $RepoRoot 'README.md')))
    foreach ($directory in @('docs', 'docs/brand')) {
        $folder = Get-Item -LiteralPath (Join-Path $RepoRoot $directory) -ErrorAction Stop
        if ($folder -isnot [IO.DirectoryInfo] -or ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'README covers must be stored under ordinary local documentation directories.'
        }
    }
    foreach ($scheme in @('light', 'dark')) {
        $path = Join-Path $RepoRoot "docs/brand/flitzzip-cover-$scheme.svg"
        $file = Get-Item -LiteralPath $path -ErrorAction Stop
        if ($file -isnot [IO.FileInfo] -or $file.Length -gt 65536 -or
            ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Expected a bounded FlitzZip README $scheme cover SVG."
        }
        Assert-FlitzZipReadmeCoverSvg -Text ([IO.File]::ReadAllText($file.FullName)) -Dark:($scheme -eq 'dark')
    }
}
