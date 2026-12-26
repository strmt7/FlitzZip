[CmdletBinding()]
param(
    [int]$MaxFileLines = 1200,
    [int]$MaxFunctionLines = 180,
    [int]$MaxComplexityMarkers = 45,
    [switch]$ChangedOnly,
    [string]$GitBase = "",
    [switch]$FailOnFindings
)

# Purpose: Audit FlitzZip source files for refactoring candidates without modifying the tree.
# Inputs: Threshold parameters define large-file, large-function, and complexity-marker limits; `ChangedOnly` limits hard gates to edited line ranges.
# Outputs: Prints parseable findings and exits nonzero only when `FailOnFindings` is set and findings exist.
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$sourceExtensions = @(".c", ".cc", ".cpp", ".h", ".hpp", ".ps1", ".psm1")
$skipFragments = @(
    "\.git\",
    "\build\",
    "\out\",
    "\resources\design\"
)
$changedLineRangesByPath = @{}
$untrackedGitPaths = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$script:AuditMaxFileLines = $MaxFileLines
$script:AuditMaxFunctionLines = $MaxFunctionLines
$script:AuditMaxComplexityMarkers = $MaxComplexityMarkers
$script:AuditChangedOnly = $ChangedOnly
$script:AuditGitBase = $GitBase
$script:AuditFailOnFindings = $FailOnFindings
$script:CppLiteralPattern = '\b(?:u8|u|U|L)?R"(?<Raw>[^ ()\\\r\n]{0,16})\([\s\S]*?\)\k<Raw>"|"(?:\\.|[^"\\])*"|''(?:\\.|[^''\\])*'''
$script:AuditCanonicalSources = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)

# Purpose: Refuse every non-exact immutable Git-source receipt before the existing numeric classification.
# Inputs: Trusted verifier output; the only admitted receipt identity is the pinned LZ4 v1.12.0 source relation.
# Outputs: Returns silently for an exact primitive receipt, otherwise throws. It does not validate source bytes itself.
function Assert-ExactImmutableGitIdentity {
    param([object]$Identity)
    $Expected = @('third_party/lz4/LICENSE', 'third_party/lz4/lz4.c', 'third_party/lz4/lz4.h')
    $fields = @('schema_version', 'component', 'version', 'proof_kind', 'repository', 'tag',
        'commit', 'root', 'tree_ledger_sha256', 'selected_ledger_sha256', 'selected_bytes',
        'publisher_origin', 'archive_equivalent', 'local_signature_verified', 'canonical_paths',
        'adapted_paths', 'source_sha256')
    if ($Identity -isnot [System.Management.Automation.PSCustomObject]) {
        throw 'Verified immutable Git import returned an unknown relation type.'
    }
    $actualFields = @($Identity.PSObject.Properties.Name)
    if ($actualFields.Count -ne $fields.Count -or @($fields | Where-Object { $_ -cnotin $actualFields }).Count) {
        throw 'Verified immutable Git import returned an unknown relation inventory.'
    }
    foreach ($field in @('component', 'version', 'proof_kind', 'repository', 'tag', 'commit', 'root',
        'tree_ledger_sha256', 'selected_ledger_sha256', 'publisher_origin')) {
        if ($Identity.PSObject.Properties[$field].Value -isnot [string]) {
            throw 'Verified immutable Git import returned an unknown relation field type.'
        }
    }
    if (($Identity.schema_version -isnot [int] -and $Identity.schema_version -isnot [long]) -or
        $Identity.schema_version -ne 2 -or $Identity.component -cne 'lz4' -or
        $Identity.version -cne '1.12.0' -or $Identity.proof_kind -cne 'immutable-git-source' -or
        $Identity.repository -cne 'lz4/lz4' -or $Identity.tag -cne 'v1.12.0' -or
        $Identity.commit -cne '36f36d0f3e59668936da3d2b3a48e85cd1613062' -or
        $Identity.root -cne '101bba2a69186ae16d4e9cf900821f57c049a336' -or
        $Identity.tree_ledger_sha256 -cne '8df6e98afdd6739e03462da1a81a5aeb5e20c42430c5acc48cab6d6de925a4da' -or
        $Identity.selected_ledger_sha256 -cne 'b5ab1521d87792ad409d79ec3e89adbf6d729cd0dedf6e9d98a54081a27be459' -or
        ($Identity.selected_bytes -isnot [int] -and $Identity.selected_bytes -isnot [long]) -or
        $Identity.selected_bytes -ne 195517 -or
        $Identity.publisher_origin -cne 'OFFICIAL_API_OBSERVATION_EXTERNAL_TRUST' -or
        $Identity.archive_equivalent -isnot [bool] -or $Identity.archive_equivalent -or
        $Identity.local_signature_verified -isnot [bool] -or $Identity.local_signature_verified -or
        $Identity.canonical_paths -isnot [array] -or @($Identity.canonical_paths).Count -ne $Expected.Count -or
        $Identity.adapted_paths -isnot [array] -or @($Identity.adapted_paths).Count -ne 0 -or
        @($Identity.canonical_paths | Where-Object { $_ -isnot [string] }).Count -or
        ($Identity.canonical_paths -join '|') -cne ($Expected -join '|')) {
        throw 'Verified immutable Git import returned an unknown or incomplete relation.'
    }
    $hashes = [ordered]@{
        'third_party/lz4/LICENSE' = '8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c'
        'third_party/lz4/lz4.c' = '65cbd7c7c6f5a5748ddd11696e3951c5b0552bea1487d716e330b04e3f9d55cd'
        'third_party/lz4/lz4.h' = 'b91d321af29c09be42637a36eaecd84b23b29f7228ba063b88ef6bf1c1937e06'
    }
    if ($Identity.source_sha256 -isnot [System.Management.Automation.PSCustomObject]) {
        throw 'Verified immutable Git import lacks its source digest roster.'
    }
    $actualHashes = @($Identity.source_sha256.PSObject.Properties.Name)
    if ($actualHashes.Count -ne $hashes.Count -or
        @($hashes.Keys | Where-Object { $_ -cnotin $actualHashes }).Count) {
        throw 'Verified immutable Git import lacks its exact source digest roster.'
    }
    foreach ($path in $hashes.Keys) {
        $value = $Identity.source_sha256.PSObject.Properties[$path].Value
        if ($value -isnot [string] -or $value -cne $hashes[$path]) {
            throw 'Verified immutable Git import source digest differs.'
        }
    }
}

# Classify only the complete, independently proven LZ4 library import. The
# archive proof remains unchanged; immutable Git proof is a distinct schema.
# Local adaptations and missing or invalid proof never grant numeric classification.
# All scanner inputs remain unchanged.
function Get-CanonicalUpstreamSource {
    param([object[]]$Files)
    $result = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $candidates = @($Files | Where-Object {
        (ConvertTo-GitRelativePath -Path $_.FullName) -in @('third_party/lz4/lz4.c', 'third_party/lz4/lz4.h')
    })
    $proof = Join-Path $PSScriptRoot 'vendor_imports.py'
    if (-not $candidates.Count -or -not (Test-Path -LiteralPath $proof -PathType Leaf)) { return ,$result }
    $python = Get-Command py -CommandType Application -ErrorAction Stop | Select-Object -First 1 -ExpandProperty Source
    $output = @(& $python -3 $proof --root $repo)
    if ($LASTEXITCODE -ne 0) { throw 'Verified upstream import proof failed; no numeric-gate exemption is available.' }
    $identity = ($output -join [Environment]::NewLine) | ConvertFrom-Json
    $expected = @('third_party/lz4/LICENSE', 'third_party/lz4/lz4.c', 'third_party/lz4/lz4.h')
    if ($identity.component -cne 'lz4') {
        throw 'Verified upstream import proof returned an unknown identity.'
    }
    if ($identity.schema_version -ne 1) {
        Assert-ExactImmutableGitIdentity -Identity $identity
    }
    if ($identity.canonical_paths.Count) {
        if ($identity.adapted_paths.Count -or @($identity.canonical_paths).Count -ne $expected.Count -or
            @($expected | Where-Object { $_ -cnotin $identity.canonical_paths }).Count) {
            throw 'Verified upstream import proof returned an incomplete source inventory.'
        }
        foreach ($path in $expected) { [void]$result.Add($path) }
    }
    return ,$result
}

# Purpose: Return a repository-relative path for stable audit output.
# Inputs: `Path` is an absolute or relative filesystem path.
# Outputs: Returns a path relative to the repository root when possible.
function ConvertTo-RepoRelativePath {
    param([Parameter(Mandatory = $true)][string]$Path)

    $full = [IO.Path]::GetFullPath($Path)
    $root = [IO.Path]::GetFullPath($repo).TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar)
    if ($full.StartsWith($root, [StringComparison]::OrdinalIgnoreCase)) {
        return $full.Substring($root.Length).TrimStart([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar)
    }
    return $full
}

# Purpose: Convert a filesystem path to a repository-relative Git path.
# Inputs: `Path` is a source-controlled path under the repository root.
# Outputs: Returns a slash-separated path suitable for `git diff` arguments.
function ConvertTo-GitRelativePath {
    param([Parameter(Mandatory = $true)][string]$Path)

    return (ConvertTo-RepoRelativePath -Path $Path).Replace("\", "/")
}

# Purpose: Decide whether an audit path is generated, vendored, or intentionally outside refactoring scope.
# Inputs: `Path` is an absolute filesystem path.
# Outputs: Returns true for skipped paths.
function Test-SkippedPath {
    param([Parameter(Mandatory = $true)][string]$Path)

    $normalized = "\" + (ConvertTo-RepoRelativePath -Path $Path).Replace("/", "\")
    # Changed vendor code has the same function gates as owned code; full cleanup inventories retain provenance scope.
    if (-not $script:AuditChangedOnly -and $normalized.StartsWith("\third_party\", [StringComparison]::OrdinalIgnoreCase)) {
        return $true
    }
    foreach ($fragment in $skipFragments) {
        if ($normalized.IndexOf($fragment, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
            return $true
        }
    }
    return $false
}

# Purpose: Read Git evidence without shell quoting, locale, or native-status ambiguity.
# Inputs: Arguments contains individual Git arguments; AllowFailure is only for revision probes.
# Outputs: Returns UTF-8 output and exit status, or throws on timeout or a required Git failure.
function Invoke-AuditGit {
    param([string[]]$Arguments, [switch]$AllowFailure)

    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = (Get-Command git -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
    $start.WorkingDirectory = $repo
    $start.Arguments = ($Arguments | ForEach-Object {
        '"' + [regex]::Replace([regex]::Replace($_, '(\\*)"', '$1$1\"'), '(\\+)$', '$1$1') + '"'
    }) -join " "
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [Text.Encoding]::UTF8
    $start.StandardErrorEncoding = [Text.Encoding]::UTF8
    $process = [Diagnostics.Process]::Start($start)
    try {
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(30000)) {
            $process.Kill()
            throw "Git exceeded the refactor audit's 30-second command deadline."
        }
        $output = $stdout.GetAwaiter().GetResult()
        $stderr.GetAwaiter().GetResult() | Out-Null
        if ($process.ExitCode -ne 0 -and -not $AllowFailure) {
            throw "Git failed during refactor auditing (exit=$($process.ExitCode), command=$($Arguments[0]))."
        }
        return [pscustomobject]@{ Output = $output; ExitCode = $process.ExitCode }
    } finally {
        $process.Dispose()
    }
}

# Purpose: Decode a NUL-delimited Git path inventory without losing Unicode or spaces.
# Inputs: Arguments selects a Git path-list command with its -z option.
# Outputs: Returns each exact repository-relative path, failing if Git cannot produce the inventory.
function Get-AuditGitPath {
    param([string[]]$Arguments)

    $result = Invoke-AuditGit -Arguments $Arguments
    return $result.Output.Split([char[]]@([char]0), [StringSplitOptions]::RemoveEmptyEntries)
}

# Purpose: Verify that a Git revision is available for changed-code auditing.
# Inputs: `Revision` is a Git revision expression.
# Outputs: Returns true when Git can resolve the revision to a commit.
function Test-GitRevisionAvailable {
    param([Parameter(Mandatory = $true)][string]$Revision)

    $result = Invoke-AuditGit -Arguments @("rev-parse", "--verify", "--quiet", "--end-of-options", "$Revision^{commit}") -AllowFailure
    return $result.ExitCode -eq 0
}

# Purpose: Select the comparison base for changed-only audit mode.
# Inputs: None; uses explicit `GitBase`, uncommitted work, or the previous commit.
# Outputs: Returns a Git base revision, or an empty string when no comparison is possible.
function Resolve-ChangedAuditBase {
    if (-not [string]::IsNullOrWhiteSpace($script:AuditGitBase)) {
        if (-not (Test-GitRevisionAvailable -Revision $script:AuditGitBase)) {
            throw "The requested refactor audit comparison revision is unavailable."
        }
        return $script:AuditGitBase
    }
    $status = Invoke-AuditGit -Arguments @("status", "--porcelain", "--untracked-files=normal")
    if ($status.Output -and (Test-GitRevisionAvailable -Revision "HEAD")) {
        return "HEAD"
    }
    if (Test-GitRevisionAvailable -Revision "HEAD~1") {
        return "HEAD~1"
    }
    return ""
}

# Purpose: Inventory actual repository source without descending into ignored workspace copies.
# Inputs: Base selects a changed-only comparison; an empty base audits all tracked and new source.
# Outputs: Returns existing source files once, retaining tracked files even when ignore rules match.
function Get-AuditSourceFile {
    param([string]$Base = "")

    $untracked = @(Get-AuditGitPath -Arguments @("ls-files", "--others", "--exclude-standard", "-z", "--"))
    foreach ($path in $untracked) {
        $script:untrackedGitPaths.Add($path) | Out-Null
    }
    if ([string]::IsNullOrEmpty($Base)) {
        $paths = @(Get-AuditGitPath -Arguments @("ls-files", "--cached", "-z", "--")) + $untracked
    } else {
        $paths = @(Get-AuditGitPath -Arguments @("diff", "--no-ext-diff", "--name-only", "--diff-filter=ACMR", "-z", $Base, "--")) + $untracked
    }
    $seen = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($path in $paths) {
        if (-not $seen.Add($path)) {
            continue
        }
        $full = Join-Path $repo $path
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
            continue
        }
        $extension = [IO.Path]::GetExtension($full).ToLowerInvariant()
        if ($sourceExtensions -contains $extension -and -not (Test-SkippedPath -Path $full)) {
            Get-Item -LiteralPath $full
        }
    }
}

# Purpose: Return added/modified line ranges for one changed file.
# Inputs: `Base` is the Git comparison revision and `Path` is an existing source file.
# Outputs: Returns one-based inclusive line ranges in the new file.
function Get-ChangedLineRange {
    param(
        [AllowEmptyString()][string]$Base,
        [Parameter(Mandatory = $true)][string]$Path
    )

    $gitPath = ConvertTo-GitRelativePath -Path $Path
    if ([string]::IsNullOrEmpty($Base) -or $script:untrackedGitPaths.Contains($gitPath)) {
        return [pscustomobject]@{ Start = 1; End = [int]::MaxValue }
    }
    $diff = Invoke-AuditGit -Arguments @("diff", "--unified=0", "--no-ext-diff", $Base, "--", $gitPath)
    $ranges = New-Object System.Collections.Generic.List[object]
    $oldCode = $null
    $isCpp = [IO.Path]::GetExtension($Path) -notin @('.ps1', '.psm1')
    $diffLines = @($diff.Output -split "\r?\n")
    for ($index = 0; $index -lt $diffLines.Count; ++$index) {
        $line = $diffLines[$index]
        $match = [regex]::Match($line, "^@@ -(?<old>\d+)(?:,\d+)? \+(\d+)(?:,(\d+))? @@")
        if (-not $match.Success) {
            continue
        }
        $start = [int]$match.Groups[1].Value
        $length = if ($match.Groups[2].Success) { [int]$match.Groups[2].Value } else { 1 }
        if ($length -le 0) {
            # Comment-only removal belongs to the following contract/function. Code removal stays at
            # the preceding cursor, so deleting an entire function cannot implicate its unchanged neighbor.
            $commentsOnly = $true
            $oldIndex = [int]$match.Groups['old'].Value - 1
            for ($next = $index + 1; $next -lt $diffLines.Count -and $diffLines[$next] -notmatch '^@@'; ++$next) {
                if (-not $diffLines[$next].StartsWith('-')) { continue }
                if ($null -eq $oldCode) {
                    $blob = Invoke-AuditGit -Arguments @('cat-file', 'blob', ("${Base}:" + $gitPath))
                    $withoutComments = if ($isCpp) {
                        Get-CppUncommentedText -Text $blob.Output
                    } else {
                        (Get-PowerShellAuditProjection -Text $blob.Output).WithoutComments
                    }
                    $oldCode = @($withoutComments -split '\r?\n')
                }
                $removed = $oldCode[$oldIndex++]
                if ($removed -notmatch '^\s*(#|$)') {
                    $commentsOnly = $false
                    break
                }
            }
            if ($commentsOnly) { ++$start }
            $length = 1
        }
        $ranges.Add([pscustomobject]@{
            Start = $start
            End = $start + $length - 1
        })
    }
    return $ranges.ToArray()
}

# Purpose: Decide whether an audit finding intersects edited lines in changed-only mode.
# Inputs: `Path`, `StartLine`, and `EndLine` describe the candidate finding range.
# Outputs: Returns true for full-audit mode or when an edited line falls inside the range.
function Test-FindingChangedLineIntersection {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][int]$StartLine,
        [Parameter(Mandatory = $true)][int]$EndLine
    )

    if (-not $script:AuditChangedOnly) {
        return $true
    }
    $relative = ConvertTo-RepoRelativePath -Path $Path
    $ranges = $script:changedLineRangesByPath[$relative]
    if ($null -eq $ranges) {
        return $false
    }
    foreach ($range in $ranges) {
        if ($EndLine -ge $range.Start -and $StartLine -le $range.End) {
            return $true
        }
    }
    return $false
}

# Purpose: Count brace delta in a source line for approximate function-size tracking.
# Inputs: `Line` is a single source line.
# Outputs: Returns open-brace count minus close-brace count.
function Get-BraceDelta {
    param([Parameter(Mandatory = $true)][AllowEmptyString()][string]$Line)

    $delta = 0
    $inSingleQuote = $false
    $inDoubleQuote = $false
    $escaped = $false
    foreach ($char in $Line.ToCharArray()) {
        if ($escaped) {
            $escaped = $false
            continue
        }
        if ($char -eq [char]92 -and $inDoubleQuote) {
            $escaped = $true
            continue
        }
        if ($char -eq [char]39 -and -not $inDoubleQuote) {
            $inSingleQuote = -not $inSingleQuote
            continue
        }
        if ($char -eq [char]34 -and -not $inSingleQuote) {
            $inDoubleQuote = -not $inDoubleQuote
            continue
        }
        if ($inSingleQuote -or $inDoubleQuote) {
            continue
        }
        if ($char -eq "{") {
            ++$delta
        } elseif ($char -eq "}") {
            --$delta
        }
    }
    return $delta
}

# Purpose: Count simple branch and boolean markers as a rough complexity signal.
# Inputs: `Lines` is a function body slice.
# Outputs: Returns a non-authoritative marker count for refactoring triage.
function Measure-ComplexityMarker {
    param([Parameter(Mandatory = $true)][AllowEmptyCollection()][AllowEmptyString()][string[]]$Lines)

    $count = 0
    foreach ($line in $Lines) {
        $count += ([regex]::Matches($line, "\b(if|for|while|case|catch)\b")).Count
        $count += ([regex]::Matches($line, "&&|\|\|")).Count
    }
    return $count
}

# Mask real comments while preserving line boundaries and quoted literals, including raw strings.
# A masked line retains the surrounding code, so trailing comments never make a statement part of the next contract.
function Get-CppUncommentedText {
    param([string]$Text)

    $pattern = '(?<Comment>/\*[\s\S]*?\*/|//[^\r\n]*)|' + $script:CppLiteralPattern
    return [regex]::Replace($Text, $pattern, [Text.RegularExpressions.MatchEvaluator]{
        param($match)
        if ($match.Groups['Comment'].Success) { return [regex]::Replace($match.Value, '[^\r\n]+', ' ') }
        return $match.Value
    })
}

# Purpose: Locate a constructor declaration across parenthesized and braced member initializers.
# Inputs: Masked source lines and the opening body-brace line.
# Outputs: The bounded declaration start or -1; initializer calls never acquire a separate contract.
function Get-CppConstructorStart {
    param([string[]]$Lines, [int]$Index)

    $initializer = '[A-Za-z_][\w:<>]*\s*(?:\([^;{}]*\)|\{[^;{}]*\})'
    $pattern = '^(?:(?:explicit|constexpr|inline)\s+)*(?:[A-Za-z_]\w*::)*[A-Za-z_]\w*\s*\([^;{}]*\)\s*' +
        '(?:noexcept(?:\([^;{}]*\))?\s*)?:(?!:)\s*' + $initializer +
        '(?:\s*,\s*' + $initializer + ')*\s*\{\s*$'
    for ($start = $Index; $start -ge [Math]::Max(0, $Index - 12); --$start) {
        if ($Lines[$start] -match ';') { break }
        if ([string]::IsNullOrWhiteSpace($Lines[$start])) { continue }
        $signature = ($Lines[$start..$Index] -join ' ').Trim()
        if ($signature -match $pattern) {
            if ($start -gt 0 -and $Lines[$start - 1].Trim() -match '^template\s*<.*>\s*$') { --$start }
            return $start
        }
    }
    return -1
}

# Purpose: Locate a C/C++ definition's signature for either same-line or next-line opening braces.
# Inputs: Masked source lines and candidate brace line; attributes/constraints remain in declarations, controls are excluded.
# Outputs: Signature start index, or -1 when the candidate is not a recognized function definition.
function Get-CppSignatureStart {
    param([string[]]$Lines, [int]$Index)

    $candidate = $Lines[$Index].Trim()
    if ($candidate -notmatch '\{\s*$') { return -1 }
    $constructorStart = Get-CppConstructorStart -Lines $Lines -Index $Index
    if ($constructorStart -ge 0) { return $constructorStart }
    $start = $Index
    $balance = ([regex]::Matches($candidate, '\(')).Count - ([regex]::Matches($candidate, '\)')).Count
    # An initializer call is part of its constructor, not a separate function declaration.
    if ($balance -lt 0 -or $candidate -eq '{' -or $candidate -match '^:(?!:)|^requires\b' -or
        $candidate -notmatch '\b[A-Za-z_]\w*\s*\(') {
        for ($i = $Index - 1; $i -ge [Math]::Max(0, $Index - 12); --$i) {
            $line = $Lines[$i].Trim()
            if (-not $line) { continue }
            if ($line -match '[;{}]') { break }
            $start = $i
            $balance += ([regex]::Matches($line, '\(')).Count - ([regex]::Matches($line, '\)')).Count
            if ($balance -eq 0 -and $line -notmatch '^requires\b' -and $line -match '\b[A-Za-z_]\w*\s*\(') { break }
        }
    }
    # clang-format can place a qualified return type on its own line when a
    # signature is long. It belongs to the declaration, not a documentation barrier.
    if ($start -gt 0) {
        $prefix = $Lines[$start - 1].Trim()
        $prefix = [regex]::Replace($prefix, '\[\[[^\[\]]*\]\]', '').Trim()
        if ($prefix -match '^[A-Za-z_][\w:\s<>,*&]*$' -and $prefix -notmatch '(?<!:):(?!:)' -and
            $prefix -notmatch '^(return|throw|break|continue|goto|if|else|for|while|switch|case|default|requires|template|concept)\b') {
            --$start
        }
    }
    while ($start -gt [Math]::Max(0, $Index - 12) -and
        $Lines[$start - 1].Trim() -match '^(\[\[[^\[\]]*\]\]\s*)+$') {
        --$start
    }
    if ($start -gt 0 -and $Lines[$start - 1].Trim() -eq 'extern') {
        # The projection masks the linkage string; keep a separate extern "C"
        # line with its declaration so the preceding contract remains adjacent.
        --$start
    }
    $signature = (($Lines[$start..$Index] -join ' ').Trim())
    $classification = [regex]::Replace($signature, '\[\[[^\[\]]*\]\]', '').Trim()
    # A trailing constraint's boolean operators are predicates, not evidence of
    # a control statement. Classify the declarator while retaining its full span.
    $declaration = [regex]::Replace($signature, '\brequires\b[^{]*(?=\{\s*$)', '')
    if ($classification -match '^\}?\s*(if|else|for|while|switch|catch|TEST_CASE)\b' -or
        $classification -match '\bconcept\s+[A-Za-z_]\w*\s*=' -or
        $declaration -match '\]\s*\(' -or $declaration -match '(^|\s)(==|!=|<=|>=|&&|\|\|)(\s|$)' -or
        $declaration -notmatch '\b[A-Za-z_]\w*\s*\([^;{}]*\)\s*(const\s*)?(noexcept\s*)?(->[^{}]*)?\{\s*$') {
        return -1
    }
    # Ordinary requires-clauses, including wrapped predicates, are part of the
    # template declaration. Do not borrow across statements or definition braces.
    for ($i = $start - 1; $i -ge [Math]::Max(0, $start - 12); --$i) {
        $prefix = $Lines[$i].Trim()
        if ($prefix -match '^template\s*<.*>\s*$') {
            $constraint = if ($i -eq $start - 1) { '' } else { ($Lines[($i + 1)..($start - 1)] -join ' ').Trim() }
            if (-not $constraint -or ($constraint -match '^requires\b' -and $constraint -notmatch '[;{}]')) {
                $start = $i
            }
            break
        }
        if ($prefix -match '[;{}]') { break }
    }
    return $start
}

# Recognize the declaration prefix independently of statements after its opening
# brace. The existing signature recognizer can look back through two bounded
# declaration spans and adjacent prefixes; this small window retains that context
# without copying the complete file for every brace. Initializer/lambda/control
# braces still have to pass the same declaration classification.
function Get-CppFunctionStart {
    param([string[]]$Lines, [int]$Index)

    $candidate = $Lines[$Index]
    $braces = [regex]::Matches($candidate, '\{')
    if ($braces.Count -eq 0) { return -1 }
    $contextStart = [Math]::Max(0, $Index - 32)
    $context = @($Lines[$contextStart..$Index])
    foreach ($brace in $braces) {
        $context[-1] = $candidate.Substring(0, $brace.Index + 1)
        $signature = Get-CppSignatureStart -Lines $context -Index ($context.Count - 1)
        if ($signature -ge 0) { return $contextStart + $signature }
    }
    return -1
}

# Purpose: Include the immediately preceding contract in a changed function's finding range.
# Inputs: Raw lines and signature start; preceding executable statements terminate the range.
# Outputs: First contract/blank line index, bounded to the sixteen-line documentation window.
function Get-CppContractStart {
    param([string[]]$Lines, [string[]]$WithoutComments, [int]$Index)

    $start = $Index
    for ($i = $Index - 1; $i -ge [Math]::Max(0, $Index - 16); --$i) {
        if ([string]::IsNullOrWhiteSpace($Lines[$i])) { continue }
        if ($WithoutComments[$i] -notmatch '^\s*(#|$)') { break }
        $start = $i
    }
    return $start
}

# Purpose: Add one audit finding to the shared collection.
# Inputs: `Findings` is the mutable finding list and the remaining arguments describe the finding.
# Outputs: Appends a structured object to `Findings`.
function Add-RefactorFinding {
    param(
        [Parameter(Mandatory = $true)][AllowEmptyCollection()][System.Collections.Generic.List[object]]$Findings,
        [Parameter(Mandatory = $true)][string]$Category,
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][int]$Line,
        [int]$EndLine = 0,
        [Parameter(Mandatory = $true)][string]$Detail
    )

    if ($EndLine -le 0) {
        $EndLine = $Line
    }
    if (-not (Test-FindingChangedLineIntersection -Path $Path -StartLine $Line -EndLine $EndLine)) {
        return
    }
    $Findings.Add([pscustomobject]@{
        Category = $Category
        Path = ConvertTo-RepoRelativePath -Path $Path
        Line = $Line
        Detail = $Detail
        UpstreamImport = ($Category -in @('large-function', 'complex-function') -and
            $script:AuditCanonicalSources.Contains((ConvertTo-GitRelativePath -Path $Path)))
    })
}

# Purpose: Audit C/C++ files for function size and complexity review boundaries.
# Inputs: `Path` is one source file and `Findings` is the mutable output list.
# Outputs: Adds findings for large functions and high marker counts; documentation semantics require review.
function Test-CppFile {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [AllowEmptyCollection()][AllowEmptyString()][string[]]$Lines,
        [Parameter(Mandatory = $true)][AllowEmptyCollection()][System.Collections.Generic.List[object]]$Findings
    )

    $text = Get-CppUncommentedText -Text ([string]::Join("`n", $Lines))
    $withoutComments = @($text -split "`n")
    $code = @([regex]::Replace($text, $script:CppLiteralPattern, [Text.RegularExpressions.MatchEvaluator]{
        param($match)
        return [regex]::Replace($match.Value, '[^\r\n]+', ' ')
    }) -split "`n")
    for ($i = 0; $i -lt $lines.Count; ++$i) {
        $signatureStart = Get-CppFunctionStart -Lines $code -Index $i
        if ($signatureStart -lt 0) { continue }
        $findingStart = (Get-CppContractStart -Lines $Lines -WithoutComments $withoutComments -Index $signatureStart) + 1
        $depth = 0
        $body = New-Object System.Collections.Generic.List[string]
        for ($j = $i; $j -lt $lines.Count; ++$j) {
            $body.Add($code[$j])
            $depth += Get-BraceDelta -Line $code[$j]
            if ($depth -eq 0) {
                break
            }
        }
        $lineCount = $j - $signatureStart + 1
        $markers = Measure-ComplexityMarker -Lines $body.ToArray()
        if ($lineCount -gt $script:AuditMaxFunctionLines) {
            Add-RefactorFinding -Findings $Findings -Category "large-function" -Path $Path -Line $findingStart -EndLine ($j + 1) -Detail "$lineCount lines"
        }
        if ($markers -gt $script:AuditMaxComplexityMarkers) {
            Add-RefactorFinding -Findings $Findings -Category "complex-function" -Path $Path -Line $findingStart -EndLine ($j + 1) -Detail "$markers markers"
        }
        $i = $j
    }
}

# Use native token extents to mask only actual PowerShell comments. Preserve commands and quoted content on the same line.
function Get-PowerShellAuditProjection {
    param([string]$Text)

    $tokens = $null
    $errors = $null
    $ast = [Management.Automation.Language.Parser]::ParseInput($Text, [ref]$tokens, [ref]$errors)
    $withoutComments = [Text.StringBuilder]::new($Text.Length)
    $offset = 0
    foreach ($token in $tokens) {
        if ($token.Kind -ne [Management.Automation.Language.TokenKind]::Comment) { continue }
        $start = $token.Extent.StartOffset
        [void]$withoutComments.Append($Text, $offset, $start - $offset)
        [void]$withoutComments.Append([regex]::Replace($token.Text, '[^\r\n]+', ' '))
        $offset = $token.Extent.EndOffset
    }
    [void]$withoutComments.Append($Text, $offset, $Text.Length - $offset)
    return [pscustomobject]@{ Ast = $ast; Errors = $errors; WithoutComments = $withoutComments.ToString() }
}

# Purpose: Audit scripts and modules using native function and comment boundaries.
# Inputs: Path is one PowerShell source and Findings is the mutable result list.
# Outputs: Rejects syntax errors and records changed function size and complexity.
function Test-PowerShellFile {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [AllowEmptyCollection()][AllowEmptyString()][string[]]$Lines,
        [Parameter(Mandatory = $true)][AllowEmptyCollection()][System.Collections.Generic.List[object]]$Findings
    )
    $projection = Get-PowerShellAuditProjection -Text ([string]::Join("`n", $Lines))
    if ($projection.Errors.Count) {
        foreach ($parseError in $projection.Errors) {
            Add-RefactorFinding -Findings $Findings -Category 'invalid-syntax' -Path $Path -Line $parseError.Extent.StartLineNumber -EndLine $parseError.Extent.EndLineNumber -Detail $parseError.ErrorId
        }
        return
    }
    $withoutComments = @($projection.WithoutComments -split "`n")
    $functions = $projection.Ast.FindAll({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst]
    }, $true)
    foreach ($function in $functions) {
        $first = $function.Extent.StartLineNumber - 1
        $last = $function.Extent.EndLineNumber - 1
        $contract = $first
        while ($contract -gt 0 -and [string]::IsNullOrWhiteSpace($withoutComments[$contract - 1])) { --$contract }
        $lineCount = $last - $first + 1
        $markers = Measure-ComplexityMarker -Lines $lines[$first..$last]
        if ($lineCount -gt $script:AuditMaxFunctionLines) {
            Add-RefactorFinding -Findings $Findings -Category 'large-function' -Path $Path -Line ($contract + 1) -EndLine ($last + 1) -Detail "$lineCount lines"
        }
        if ($markers -gt $script:AuditMaxComplexityMarkers) {
            Add-RefactorFinding -Findings $Findings -Category 'complex-function' -Path $Path -Line ($contract + 1) -EndLine ($last + 1) -Detail "$markers markers"
        }
    }
}

$findings = [System.Collections.Generic.List[object]]::new()
if ($script:AuditChangedOnly) {
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
        throw "git is required for changed-only refactor auditing."
    }
    $base = Resolve-ChangedAuditBase
    $files = @(Get-AuditSourceFile -Base $base)
    foreach ($file in $files) {
        $relative = ConvertTo-RepoRelativePath -Path $file.FullName
        $script:changedLineRangesByPath[$relative] = @(Get-ChangedLineRange -Base $base -Path $file.FullName)
    }
} else {
    $files = @(Get-AuditSourceFile)
}

$script:AuditCanonicalSources = Get-CanonicalUpstreamSource -Files $files
foreach ($file in $files) {
    $lines = [IO.File]::ReadAllLines($file.FullName)
    if ($lines.Count -gt $script:AuditMaxFileLines) {
        Add-RefactorFinding -Findings $findings -Category "large-file" -Path $file.FullName -Line 1 -Detail "$($lines.Count) lines"
    }
    if ($file.Extension -in @(".ps1", ".psm1")) {
        Test-PowerShellFile -Path $file.FullName -Lines $lines -Findings $findings
    } else {
        Test-CppFile -Path $file.FullName -Lines $lines -Findings $findings
    }
}

if ($findings.Count -eq 0) {
    Write-Output "refactor_audit status=clean"
    return
}

foreach ($finding in ($findings | Sort-Object Path, Line, Category)) {
    $prefix = if ($finding.UpstreamImport) { 'upstream_refactor_lead' } else { 'refactor_finding' }
    Write-Output ("{0} category={1} path=""{2}"" line={3} detail=""{4}""" -f $prefix, $finding.Category, $finding.Path, $finding.Line, $finding.Detail)
}
$blocking = @($findings | Where-Object { -not $_.UpstreamImport }).Count
$upstream = $findings.Count - $blocking
if ($blocking -eq 0) {
    Write-Output "refactor_audit status=clean upstream_review_leads=$upstream"
    return
}
Write-Output "refactor_audit status=findings count=$blocking upstream_review_leads=$upstream"
if ($script:AuditFailOnFindings) {
    exit 1
}
