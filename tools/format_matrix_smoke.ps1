param(
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Configuration = "Release",
    [string]$WorkRoot = $env:TEMP,
    [string]$CliPath = ""
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot 'native_process_arguments.ps1')
if (Get-Variable PSNativeCommandUseErrorActionPreference -ErrorAction SilentlyContinue) {
    $PSNativeCommandUseErrorActionPreference = $false
}

$repo = Split-Path -Parent $PSScriptRoot
$cli = if ($CliPath) { [IO.Path]::GetFullPath($CliPath) } else { Join-Path $repo "build\$Configuration\flitzzip_cli.exe" }
if (-not (Test-Path -LiteralPath $cli)) {
    throw "CLI binary not found: $cli. Build or stage the package before selecting its CLI."
}
$testRunner = Join-Path $repo "build\$Configuration\flitzzip_tests.exe"
if (-not (Test-Path -LiteralPath $testRunner)) {
    throw "Native fixture test binary not found. Run tools/build.ps1 first."
}

# Purpose: Execute one matrix command without leaking its native exit code to the host shell.
# Inputs: FilePath/Arguments select the executable; optional fixture paths select export and working directory.
# Outputs: Returns exit code and captured lines; throws on launch failure or the two-minute deadline.
function Invoke-MatrixProcess {
    param([string]$FilePath, [string[]]$Arguments, [string]$FixtureRoot = "", [string]$WorkingDirectory = "")

    $start = [System.Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $FilePath
    $start.Arguments = (($Arguments | ForEach-Object { ConvertTo-FlitzZipWindowsArgument -Value $_ }) -join ' ')
    $start.WorkingDirectory = if ($WorkingDirectory) { $WorkingDirectory } else { $repo }
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $start.StandardErrorEncoding = [System.Text.Encoding]::UTF8
    $start.EnvironmentVariables.Remove('FLITZZIP_TEST_FIXTURE_EXPORT')
    if ($FixtureRoot) { $start.EnvironmentVariables['FLITZZIP_TEST_FIXTURE_EXPORT'] = $FixtureRoot }
    $process = [System.Diagnostics.Process]::Start($start)
    try {
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(120000)) {
            $process.Kill()
            [void]$process.WaitForExit(5000)
            throw "Matrix command timed out: $FilePath"
        }
        $outText = $stdout.GetAwaiter().GetResult()
        $errText = $stderr.GetAwaiter().GetResult()
        $output = $outText + "`n" + $errText
        return [pscustomobject]@{
            ExitCode = $process.ExitCode
            Stdout = $outText
            Stderr = $errText
            Output = @($output -split '\r?\n' | Where-Object { $_.Length -gt 0 })
        }
    } finally {
        $process.Dispose()
    }
}

# Purpose: Run the FlitzZip CLI and fail with captured output on nonzero exit.
# Inputs: Arguments are passed verbatim, Label names the operation, and WorkingDirectory selects an owned fixture.
# Outputs: Returns combined output lines or throws with the native exit code.
function Invoke-FlitzZipMatrixCommand {
    param(
        [string[]]$Arguments = @(),
        [Parameter(Mandatory = $true)][string]$Label,
        [string]$WorkingDirectory = ""
    )

    $result = Invoke-MatrixProcess -FilePath $cli -Arguments $Arguments -WorkingDirectory $WorkingDirectory
    if ($result.ExitCode -ne 0) {
        throw "$Label failed with exit code $($result.ExitCode). Output: $($result.Output -join "`n")"
    }
    return @($result.Output)
}

# Purpose: Run a FlitzZip CLI command that must fail with a specific diagnostic fragment.
# Inputs: Arguments, diagnostic fragment, label and optional owned fixture working directory.
# Outputs: Returns normally only when the command fails and reports the expected text.
function Invoke-ExpectedMatrixFailure {
    param(
        [string[]]$Arguments = @(),
        [Parameter(Mandatory = $true)][string]$Label,
        [Parameter(Mandatory = $true)][string]$ExpectedText,
        [string]$WorkingDirectory = ""
    )

    $result = Invoke-MatrixProcess -FilePath $cli -Arguments $Arguments -WorkingDirectory $WorkingDirectory
    $output = $result.Output
    if ($result.ExitCode -eq 0) {
        throw "$Label unexpectedly succeeded. Output: $($output -join "`n")"
    }
    if (($output -join "`n") -notmatch [regex]::Escape($ExpectedText)) {
        throw "$Label failed without expected diagnostic '$ExpectedText'. Output: $($output -join "`n")"
    }
}

# Purpose: Require archive consumers to reject a mutable archive before reporting results or creating a destination.
# Inputs: Format labels a valid owned archive; Arguments is its real CLI command with an absent OutputRoot.
# Outputs: Proves exact source-lock refusal, unchanged archive bytes and no output; always releases the held writer.
function Test-MatrixSourceAdmission {
    param(
        [string]$Format,
        [string]$Archive,
        [string]$OutputRoot,
        [string[]]$Arguments
    )

    if (Test-Path -LiteralPath $OutputRoot) { throw "Source-admission fixture must start without output: $Format" }
    $before = (Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash
    $writer = $null
    try {
        $sharing = [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete
        $writer = [IO.File]::Open($Archive, [IO.FileMode]::Open, [IO.FileAccess]::Write, $sharing)
        $result = Invoke-MatrixProcess -FilePath $cli -Arguments $Arguments
    } finally {
        if ($null -ne $writer) { $writer.Dispose() }
    }
    $message = $result.Output -join "`n"
    if ($result.ExitCode -ne 1 -or $message -notmatch [regex]::Escape('cannot lock source file:') -or
        @($result.Output | Where-Object { $_ -match '^(entries=|format=)' }).Count -ne 0) {
        throw "Mutable $Format source was not rejected at source admission: $message"
    }
    if (Test-Path -LiteralPath $OutputRoot) { throw "Mutable $Format source created extraction output." }
    $after = (Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash
    if ($before -cne $after) { throw "Source-admission probe changed the $Format archive." }
    Write-Output "format_matrix source_admission=$Format status=passed output_created=false source_unchanged=true"
}

# Purpose: Reject invalid archive and resource arguments before publication or native execution.
# Inputs: Root is an owned temporary fixture directory; all payloads together remain below 4 KiB.
# Outputs: Checks exact failure causes, unchanged existing bytes and absence of unexpected output files.
function Test-MatrixCliArgumentRejection {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $source = Join-Path $Root '--not-a-real-option'
    $sentinel = Join-Path $Root 'existing.zip'
    [IO.File]::WriteAllText($source, 'a real filename must not turn a misspelled option into an input')
    [IO.File]::WriteAllText($sentinel, 'existing archive bytes must survive argument rejection')
    $original = (Get-FileHash -LiteralPath $sentinel -Algorithm SHA256).Hash
    $create = @('compress', '--format', 'zip', '--output', (Join-Path $Root 'unexpected.zip'))
    Invoke-ExpectedMatrixFailure -Arguments ($create + '--not-a-real-option') -WorkingDirectory $Root `
        -Label 'Compression option typo with a matching existing filename' -ExpectedText 'unknown compress argument'
    $cases = [Collections.Generic.List[object]]::new()
    foreach ($command in @('compress', 'extract', 'verify')) {
        foreach ($value in @('', '-1', '+1', '1x', '0x10', ' 1', '4294967296', '18446744073709551616')) {
            $cases.Add(@{ args = @($command, '--workers', $value); cause = 'invalid value for --workers' })
        }
        foreach ($option in @('--workers', '--inflight')) {
            $cases.Add(@{ args = @($command, $option); cause = "missing value for $option" })
        }
        $cases.Add(@{ args = @($command, '--not-a-real-option'); cause = "unknown $command argument" })
    }
    foreach ($command in @('compress', 'memory-benchmark', 'benchmark-suite')) {
        foreach ($value in @('', '-1', '0', '10', '2147483648', '1x')) {
            $cases.Add(@{ args = @($command, '--compression-level', $value); cause = 'invalid value for --compression-level' })
        }
        foreach ($value in @('0', '255', '257', '4294967295')) {
            $cases.Add(@{ args = @($command, '--block-size-kib', $value); cause = 'unsupported block size' })
        }
        foreach ($option in @('--compression-level', '--block-size-kib')) {
            $cases.Add(@{ args = @($command, $option); cause = "missing value for $option" })
        }
    }
    foreach ($command in @('gpu-diagnostic', 'memory-benchmark', 'benchmark-suite')) {
        $cases.Add(@{ args = @($command, '--not-a-real-option'); cause = "unknown $command argument" })
    }
    foreach ($value in @('0', '31', '2147483648')) {
        $cases.Add(@{ args = @('gpu-diagnostic', '--seconds', $value); cause = 'invalid value for --seconds' })
    }
    foreach ($command in @('compress', 'extract')) {
        foreach ($option in @('--format', '--output')) {
            $cases.Add(@{ args = @($command, $option); cause = "missing value for $option" })
        }
        $cases.Add(@{ args = @($command, '--require-gpu', '--force-cpu', '--output', $sentinel, $source); cause = 'mutually exclusive' })
    }
    $cases.Add(@{ args = @('verify', '--require-gpu', '--force-cpu', $source); cause = 'mutually exclusive' })
    $cases.Add(@{ args = @('inspect', '--name-encoding'); cause = 'missing value for --name-encoding' })
    $cases.Add(@{ args = @('inspect', '--name-encoding', 'guess'); cause = '--name-encoding must be' })
    $cases.Add(@{ args = @('inspect', '--name-encoding', 'utf8', '--name-encoding', 'system'); cause = 'only one --name-encoding' })
    $cases.Add(@{ args = @('inspect', '--name-encoding', 'utf8', $sentinel); cause = '--name-encoding is supported only' })
    $cases.Add(@{ args = @('verify', '--z-alignment'); cause = 'missing value for --z-alignment' })
    $cases.Add(@{ args = @('verify', '--z-alignment', 'guess'); cause = '--z-alignment expects' })
    $cases.Add(@{ args = @('verify', '--z-alignment', 'standard', '--z-alignment', 'standard', $sentinel); cause = 'only one --z-alignment' })
    $cases.Add(@{ args = @('extract', '--z-alignment'); cause = 'missing value for --z-alignment' })
    $cases.Add(@{ args = @('extract', '--z-alignment', 'guess'); cause = '--z-alignment expects' })
    $cases.Add(@{ args = @('extract', '--format', 'zip', '--z-alignment', 'standard', '--output', (Join-Path $Root 'unexpected'), $sentinel); cause = '--z-alignment is supported only' })
    $cases.Add(@{ args = @('compress', '--format', 'auto', '--output', $sentinel, $source); cause = 'only supported for extraction' })
    $cases.Add(@{ args = @('compress', '--format', 'invalid', '--output', $sentinel, $source); cause = 'unknown archive format' })
    $cases.Add(@{ args = @('compress', '--neutron-star', '--force-cpu'); cause = 'excludes --force-cpu' })
    $cases.Add(@{ args = @('compress', '--neutron-star', '--compression-level', '8'); cause = 'requires compression level 9' })
    $cases.Add(@{ args = @('compress', '--neutron-star', '--format', 'zip', '--output', $sentinel, $source); cause = 'only for native FLZIP' })
    foreach ($case in $cases) {
        Invoke-ExpectedMatrixFailure -Arguments $case.args -Label ($case.args -join ' ') -ExpectedText $case.cause
    }
    foreach ($topic in @('compress', 'extract', 'verify', 'inspect', 'identify', 'formats', 'dependency-check',
            'gpu-info', 'gpu-diagnostic', 'memory-benchmark', 'benchmark-suite')) {
        $prefix = @(Invoke-FlitzZipMatrixCommand -Arguments @('help', $topic) -Label "help $topic")
        $suffix = @(Invoke-FlitzZipMatrixCommand -Arguments @($topic, '--help') -Label "$topic help")
        if (($prefix -join "`n") -cne ($suffix -join "`n") -or
            -not ($suffix -match "^  flitzzip_cli $([regex]::Escape($topic))(?: |$)")) {
            throw "Command help differs or lacks usage for $topic."
        }
    }
    foreach ($arguments in @(
            @('help', 'unknown-command'), @('help', 'verify', 'extra'), @('--help', 'extra'), @('--version', 'extra'), @('formats', 'extra'),
            @('gpu-info', 'extra'), @('dependency-check', 'extra'), @('identify'),
            @('compress'), @('extract'), @('verify'), @('not-a-command')
        )) {
        $result = Invoke-MatrixProcess -FilePath $cli -Arguments $arguments
        if ($result.ExitCode -ne 2 -or ($result.Output -join "`n") -notmatch 'Usage:') {
            throw "Invalid command shape did not report usage with exit code 2: $arguments"
        }
    }
    if ((Get-FileHash -LiteralPath $sentinel -Algorithm SHA256).Hash -cne $original -or
        @(Get-ChildItem -LiteralPath $Root -Force).Count -ne 2) {
        throw 'Argument rejection changed existing bytes or published unexpected output.'
    }
    Write-Output "cli_arguments rejection_cases=$($cases.Count + 11) status=passed"
}

# Purpose: Select the explicit Win32 path spelling used by a matrix destination fixture.
# Inputs: Path is a filesystem path beneath the owned matrix workspace.
# Outputs: Returns the absolute extended drive or UNC path.
function ConvertTo-MatrixExtendedPath {
    param([string]$Path)
    $absolute = [IO.Path]::GetFullPath($Path)
    if ($absolute.StartsWith('\\?\')) { return $absolute }
    if ($absolute.StartsWith('\\')) { return '\\?\UNC\' + $absolute.Substring(2) }
    return '\\?\' + $absolute
}

# Purpose: Write an independent stored ZIP fixture record with optional time metadata.
# Inputs: Writer appends little-endian bytes. Member supplies the admitted name, payload, CRC and extra fields.
# DosDateTime is the packed DOS timestamp. Central selects the indexed record for a written local header.
# Outputs: Emits one local entry with payload or one central entry with the recorded offset.
function Write-MatrixZipTimeFixtureRecord {
    param([IO.BinaryWriter]$Writer, [hashtable]$Member, [uint32]$DosDateTime, [switch]$Central)
    $name = if ($Member.Directory) { $Member.Name + '/' } else { $Member.Name }
    $nameBytes = [Text.Encoding]::UTF8.GetBytes($name)
    $extra = if ($Central) { ,$Member.CentralExtra } else { ,$Member.LocalExtra }
    if ($Central) {
        $Writer.Write([uint32]0x02014B50)
        $Writer.Write([uint16]20)
    } else {
        $Writer.Write([uint32]0x04034B50)
    }
    $Writer.Write([uint16]20)
    $Writer.Write([uint16]0x800)
    $Writer.Write([uint16]0)
    $Writer.Write($DosDateTime)
    $Writer.Write([uint32]$Member.Crc)
    $Writer.Write([uint32]$Member.Bytes.Length)
    $Writer.Write([uint32]$Member.Bytes.Length)
    $Writer.Write([uint16]$nameBytes.Length)
    $Writer.Write([uint16]$extra.Length)
    if ($Central) {
        $Writer.Write([uint16]0)
        $Writer.Write([uint16]0)
        $Writer.Write([uint16]0)
        $attributes = if ($Member.Directory) { 0x10 } else { 0 }
        $Writer.Write([uint32]$attributes)
        $Writer.Write([uint32]$Member.Offset)
    }
    $Writer.Write($nameBytes)
    $Writer.Write([byte[]]$extra)
    if (-not $Central) { $Writer.Write([byte[]]$Member.Bytes) }
}

# Purpose: Build a UTC ZIP fixture independently of the product writer.
# Inputs: None. The fixture uses fixed UTC dates and a standard CRC-32 check string.
# Outputs: Returns archive bytes, with local Extended Timestamp and central NTFS fields, and expected readbacks.
function Get-MatrixZipUtcTimeFixture {
    $dos = [DateTimeOffset]::new(2042, 1, 2, 3, 4, 6, [TimeSpan]::Zero)
    $seconds = $dos.AddSeconds(1)
    $precise = $dos.AddTicks(4567899)
    $dosDate = (($dos.Year - 1980) -shl 9) -bor ($dos.Month -shl 5) -bor $dos.Day
    $dosTime = ($dos.Hour -shl 11) -bor ($dos.Minute -shl 5) -bor ($dos.Second -shr 1)
    $dosDateTime = [uint32](($dosDate -shl 16) -bor $dosTime)
    $fileTime = [BitConverter]::GetBytes($precise.ToFileTime())
    $unixSeconds = [BitConverter]::GetBytes([uint32]$seconds.ToUnixTimeSeconds())
    [byte[]]$ntfs = @(10, 0, 32, 0, 0, 0, 0, 0, 1, 0, 24, 0) + $fileTime + [byte[]]::new(16)
    [byte[]]$extended = @(0x55, 0x54, 5, 0, 1) + $unixSeconds
    [byte[]]$empty = @()
    # The standard CRC-32 check string gives both fixture files an independently known CRC.
    $payload = [Text.Encoding]::ASCII.GetBytes('123456789')
    $files = @(
        @{ Name = "utc/future-$([char]0x4FDD)$([char]0x5B58).bin"; Directory = $false; Time = $seconds; Bytes = $payload
            Crc = 3421780262; LocalExtra = $extended; CentralExtra = $empty }
        @{ Name = 'utc/precise.bin'; Directory = $false; Time = $precise; Bytes = $payload
            Crc = 3421780262; LocalExtra = $empty; CentralExtra = $ntfs }
    )
    $directories = @(
        @{ Name = 'utc'; Directory = $true; Time = $precise; Bytes = $empty
            Crc = 0; LocalExtra = $empty; CentralExtra = $ntfs }
        @{ Name = 'empty-utc'; Directory = $true; Time = $seconds; Bytes = $empty
            Crc = 0; LocalExtra = $extended; CentralExtra = $empty }
    )
    $stream = [IO.MemoryStream]::new()
    $writer = [IO.BinaryWriter]::new($stream)
    try {
        $members = $files + $directories
        foreach ($member in $members) {
            $member['Offset'] = $stream.Position
            Write-MatrixZipTimeFixtureRecord -Writer $writer -Member $member -DosDateTime $dosDateTime
        }
        $centralOffset = $stream.Position
        foreach ($member in $members) {
            Write-MatrixZipTimeFixtureRecord -Writer $writer -Member $member -DosDateTime $dosDateTime -Central
        }
        $centralSize = $stream.Position - $centralOffset
        $writer.Write([uint32]0x06054B50)
        $writer.Write([uint16]0)
        $writer.Write([uint16]0)
        $writer.Write([uint16]$members.Count)
        $writer.Write([uint16]$members.Count)
        $writer.Write([uint32]$centralSize)
        $writer.Write([uint32]$centralOffset)
        $writer.Write([uint16]0)
        $bytes = $stream.ToArray()
    } finally { $writer.Dispose() }
    return @{ Bytes = $bytes; Files = $files; Directories = $directories }
}

# Purpose: Restore one independent ZIP through both CLI publication modes.
# Inputs: Root owns both new destinations, Archive is the fixture and Files and Directories contain expected metadata.
# Outputs: Requires matching payloads and modification times at destinations of at least 320 UTF-16 units.
function Test-MatrixZipTimeFixtureReadback {
    param([string]$Root, [string]$Archive, [array]$Files, [array]$Directories)
    New-Item -ItemType Directory -Path $Root | Out-Null
    # ZIP DOS dates are local. Fix the child CRT's timezone so raw DOS fields have exact UTC expectations.
    $previousTimeZone = $env:TZ
    try {
        $env:TZ = 'UTC0'
        foreach ($mode in @('direct', 'staged')) {
            $destination = Join-Path $Root $mode
            while ($destination.Length -lt 320) {
                $destination = [IO.Path]::Combine($destination, 'restore-' + ('p' * 48))
            }
            $extended = ConvertTo-MatrixExtendedPath -Path $destination
            if ([IO.Directory]::Exists($extended)) { throw "ZIP date fixture destination already exists: $mode" }
            $options = if ($mode -eq 'staged') { @('--validate-before-publish') } else { @() }
            Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label "ZIP timestamp restore ($mode)" `
                -Arguments (@('extract', '--output', $extended) + $options + @('--', $archive)) | Out-Null
            foreach ($file in $files) {
                $member = $file.Name.Replace('/', [IO.Path]::DirectorySeparatorChar)
                $restored = [IO.Path]::Combine($extended, $member)
                $bytes = [IO.File]::ReadAllBytes($restored)
                if ([BitConverter]::ToString($bytes) -cne [BitConverter]::ToString($file.Bytes) -or
                    [IO.File]::GetLastWriteTimeUtc($restored) -ne $file.Time.UtcDateTime) {
                    throw "ZIP timestamp restore changed the payload or date for $($file.Name) ($mode)."
                }
            }
            foreach ($directory in $directories) {
                $restored = [IO.Path]::Combine($extended, $directory.Name)
                if ([IO.Directory]::GetLastWriteTimeUtc($restored) -ne $directory.Time.UtcDateTime) {
                    throw "ZIP timestamp restore changed the date for directory $($directory.Name) ($mode)."
                }
            }
        }
    } finally { $env:TZ = $previousTimeZone }
}

# Purpose: Exercise legacy DOS and extended UTC ZIP dates at long Windows destinations.
# Inputs: Root is a new matrix fixture directory for independent archives and restores.
# Outputs: Requires exact bytes, file times and explicit directory times in both modes.
function Test-MatrixZipTimestampRestore {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $archive = Join-Path $Root 'dos-dates.zip'
    $files = @(
        @{ Name = 'historic.dat'; Time = [DateTimeOffset]::new(1980, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
            Bytes = [byte[]]@(0, 0x3C, 0xFF) }
        @{ Name = "nested/future-$([char]0x4FDD)$([char]0x5B58).dat"; Time = [DateTimeOffset]::new(2107, 12, 31, 23, 59, 58, [TimeSpan]::Zero)
            Bytes = [byte[]]@(0x5A, 0, 0xAC, 0xFF) }
    )
    $directories = @(
        @{ Name = 'nested'; Time = $files[1].Time }
        @{ Name = 'empty'; Time = $files[0].Time }
    )
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::Open($archive, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in $files) {
            $entry = $zip.CreateEntry($file.Name, [IO.Compression.CompressionLevel]::Optimal)
            $entry.LastWriteTime = $file.Time
            $stream = $entry.Open()
            try { $stream.Write($file.Bytes, 0, $file.Bytes.Length) }
            finally { $stream.Dispose() }
        }
        foreach ($directory in $directories) {
            $entry = $zip.CreateEntry($directory.Name + '/')
            $entry.LastWriteTime = $directory.Time
        }
    } finally { $zip.Dispose() }
    Test-MatrixZipTimeFixtureReadback -Root (Join-Path $Root 'dos') -Archive $archive -Files $files -Directories $directories
    Write-Output 'zip_timestamp_restore modes=2 readbacks=4 path_units_at_least=320 status=passed'
    Write-Output 'zip_directory_timestamp_restore modes=2 readbacks=4 path_units_at_least=320 status=passed'

    $utcArchive = Join-Path $Root 'utc-dates.zipx'
    $utc = Get-MatrixZipUtcTimeFixture
    [IO.File]::WriteAllBytes($utcArchive, $utc.Bytes)
    Test-MatrixZipTimeFixtureReadback -Root (Join-Path $Root 'utc') -Archive $utcArchive `
        -Files $utc.Files -Directories $utc.Directories
    Write-Output 'zip_utc_timestamp_restore modes=2 file_readbacks=4 directory_readbacks=4 path_units_at_least=320 status=passed'
}

# Purpose: Preserve literal option-shaped filenames through the standard end-of-options boundary.
# Inputs: Root is an owned fixture directory; two tiny files and one ZIP are created and read back independently.
# Outputs: Compression, verification and extraction agree on positional arguments; extra archives remain rejected.
function Test-MatrixCliLiteralPath {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    foreach ($name in @('--output', 'space and trailing.txt')) {
        [IO.File]::WriteAllText((Join-Path $Root $name), "literal fixture: $name")
    }
    $archive = Join-Path $Root '--archive.zip'
    $creation = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Literal path compression' `
        -Arguments @('compress', '--format', 'zip', '--verify-after-write', '--sha256', '--output', $archive,
            '--', '--output', 'space and trailing.txt')
    $archiveHash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    $verification = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Literal path verification' `
        -Arguments @('verify', '--sha256', '--', '--archive.zip')
    if ($creation -cnotcontains "integrity_sha256=$archiveHash" -or $verification -cnotcontains "integrity_sha256=$archiveHash") {
        throw 'CLI SHA-256 disagrees with the independent digest.'
    }
    $jsonVerification = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Literal path JSON verification' `
        -Arguments @('verify', '--json', '--sha256', '--', '--archive.zip') | ConvertFrom-Json
    if ($jsonVerification.source_sha256 -cne $archiveHash -or $jsonVerification.readback -cne 'complete' -or
        $null -ne $jsonVerification.source_sha256_match -or $jsonVerification.entries -ne 2) {
        throw 'CLI JSON verification did not report completed readback and the independent source digest.'
    }
    foreach ($lines in @($creation, $verification)) {
        if ($lines[-1] -cnotmatch '^entries=2 ') { throw 'CLI completed before the requested integrity check finished.' }
    }
    $output = Join-Path $Root 'readback'
    $restored = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Literal path extraction' `
        -Arguments @('extract', '--output', $output, '--sha256', '--validate-before-publish', '--', '--archive.zip')
    $alternate = Join-Path $Root 'extended-readback'
    $extended = ConvertTo-MatrixExtendedPath -Path $alternate
    $extendedRestore = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Extended path extraction' `
        -Arguments @('extract', '--output', $extended, '--sha256', '--validate-before-publish', '--', '--archive.zip')
    $outputDigest = @($restored | Where-Object { $_ -cmatch '^output_integrity_sha256=[0-9a-f]{64}$' })
    if ($outputDigest.Count -ne 1 -or $extendedRestore -cnotcontains $outputDigest[0]) {
        throw 'Extended restore did not report the same output directory digest.'
    }
    foreach ($name in @('--output', 'space and trailing.txt')) {
        Test-MatrixFileMatch -ExpectedFile (Join-Path $Root $name) -ActualFile (Join-Path $output $name)
        Test-MatrixFileMatch -ExpectedFile (Join-Path $Root $name) -ActualFile (Join-Path $alternate $name)
    }
    $inventory = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Literal path inventory' `
        -Arguments @('inspect', '--', '--archive.zip')
    if ($inventory.Count -ne 3 -or $inventory[0] -cnotmatch '^format=zip metadata=validated payload=unchecked entries=2 ' -or
        $inventory[1] -cnotmatch "^file`t[0-9]+`t--output$" -or $inventory[2] -cnotmatch "^file`t[0-9]+`tspace and trailing\.txt$") {
        throw 'CLI archive inventory lost an option-shaped or space-containing member.'
    }
    Invoke-ExpectedMatrixFailure -WorkingDirectory $Root -Arguments @('inspect', '--guess', $archive) `
        -Label 'Unknown inspection option' -ExpectedText 'unknown inspect argument'
    Invoke-ExpectedMatrixFailure -WorkingDirectory $Root -Arguments @('inspect', '--', $archive, $archive) `
        -Label 'Extra inspection input' -ExpectedText 'inspect accepts exactly one archive'
    $absent = Join-Path $Root 'unused-destination'
    $preview = Invoke-FlitzZipMatrixCommand -WorkingDirectory $Root -Label 'Missing restore destination preview' `
        -Arguments @('inspect', '--output', $absent, '--', '--archive.zip')
    if ($preview[0] -cnotmatch 'destination_root=available blocked_members=0$' -or
        $preview[-1] -cnotmatch "`tavailable$" -or (Test-Path -LiteralPath $absent)) {
        throw 'Read-only preview failed to describe a missing destination.'
    }
    $conflicts = Invoke-MatrixProcess -FilePath $cli -WorkingDirectory $Root `
        -Arguments @('inspect', '--output', $output, '--', '--archive.zip')
    if ($conflicts.ExitCode -ne 1 -or $conflicts.Output[0] -cnotmatch 'destination_root=existing-directory blocked_members=2$' -or
        $conflicts.Output[-1] -cnotmatch "`texisting-file$") {
        throw 'Read-only preview failed to report the existing destination files.'
    }
    foreach ($name in @('--output', 'space and trailing.txt')) {
        Test-MatrixFileMatch -ExpectedFile (Join-Path $Root $name) -ActualFile (Join-Path $output $name)
    }
    Invoke-ExpectedMatrixFailure -WorkingDirectory $Root -Arguments @('inspect', '--output') `
        -Label 'Missing destination option value' -ExpectedText 'missing value for --output'
    Test-MatrixSourceAdmission -Format 'inspect-zip' -Archive $archive -OutputRoot $absent `
        -Arguments @('inspect', '--output', $absent, $archive)
    $unexpectedExtraction = Join-Path $Root 'unexpected-empty-operand'
    foreach ($command in @('extract', 'verify', 'inspect')) {
        $commandArguments = @($command)
        if ($command -eq 'extract') { $commandArguments += @('--output', $unexpectedExtraction) }
        elseif ($command -eq 'verify') { $commandArguments += '--json' }
        $invalidOperands = @(
            @('--'),
            @('--', '--archive.zip', '--archive.zip'),
            @($archive, '--', '--archive.zip'),
            @('', $archive),
            @($archive, ''),
            @('', '--', '--archive.zip'),
            @('--', '')
        )
        foreach ($tail in $invalidOperands) {
            Invoke-ExpectedMatrixFailure -WorkingDirectory $Root -Arguments ($commandArguments + $tail) `
                -Label "Literal path count for $command" -ExpectedText "$command accepts exactly one archive"
        }
    }
    if (Test-Path -LiteralPath $unexpectedExtraction) {
        throw 'An invalid archive argument created an extraction destination.'
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -cne $archiveHash) {
        throw 'Verification or extraction modified its source archive.'
    }
    Write-Output 'cli_arguments literal_paths=passed independent_sha256=passed'
    Write-Output 'cli_arguments nonempty_archive_operand=passed'
}

# Purpose: Qualify opt-in inspection and completion ordering on hosts with or without usable Microsoft Defender.
# Inputs: An owned tiny fixture, both verifiable formats and the actual local scanner state; no security settings change.
# Outputs: Checks independent hashes, unchanged verify inputs, scan-state/exit agreement and completion only on success.
function Test-MatrixCliInspection {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $source = Join-Path $Root 'payload.txt'
    [IO.File]::WriteAllText($source, 'Benign CLI inspection fixture.')
    foreach ($format in @('zip', 'flzip')) {
        $mode = if ($format -eq 'flzip') { @('--force-cpu') } else { @() }
        $control = Join-Path $Root "control.$format"
        $unflagged = Invoke-FlitzZipMatrixCommand -Label "Unflagged $format control" `
            -Arguments (@('compress', '--format', $format, '--output', $control) + $mode + $source)
        if (($unflagged -join "`n") -match '(?m)^(defender_|integrity_)') { throw 'Unrequested inspection executed.' }
        foreach ($command in @('compress', 'verify')) {
            $archive = if ($command -eq 'verify') { $control } else { Join-Path $Root "flagged.$format" }
            $before = if ($command -eq 'verify') { (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash }
            $arguments = @($command, '--sha256', '--defender-scan') + $mode
            $arguments += if ($command -eq 'compress') { @('--format', $format, '--output', $archive, $source) } else { @($archive) }
            $result = Invoke-MatrixProcess -FilePath $cli -Arguments $arguments
            $fields = @($result.Output | Where-Object { $_ -cmatch '^defender_(attempted|clean|timed_out|exit_code)=' })
            if ($fields.Count -ne 4) { throw "$command $format did not report the complete Defender result." }
            $clean = $fields -ccontains 'defender_attempted=true' -and $fields -ccontains 'defender_clean=true' -and
                $fields -ccontains 'defender_timed_out=false' -and $fields -ccontains 'defender_exit_code=0'
            $expectedExit = if ($clean) { 0 } else { 1 }
            $statistics = @($result.Output | Where-Object { $_ -cmatch '^entries=' })
            if ($result.ExitCode -ne $expectedExit -or ($clean -and $statistics.Count -ne 1) -or
                (-not $clean -and $statistics.Count -ne 0)) { throw "$command $format scan and completion states disagree." }
            $after = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
            if ($command -eq 'verify' -and $before -cne $after) { throw 'Read-only verification changed its archive.' }
            if ($clean -and ($result.Output[-1] -cnotmatch '^entries=1 ' -or
                    $result.Output -cnotcontains "integrity_sha256=$($after.ToLowerInvariant())")) {
                throw "$command $format reported completion before the requested checks or returned a wrong digest."
            }
            Write-Output "cli_inspection command=$command format=$format contract=passed defender_clean=$clean"
        }
    }
}

# Parse a JSON report from a real CLI process, keeping stderr and the native exit status independent.
function Test-MatrixJsonInspection {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $name = [char]::ConvertFromUtf32(0x1F4C1) + ' proof.txt'
    $source = Join-Path $Root $name
    $archive = Join-Path $Root '--json'
    [IO.File]::WriteAllBytes($source, [byte[]]@(0, 1, 200, 255))
    Invoke-FlitzZipMatrixCommand -Label 'Create JSON inspection fixture' `
        -Arguments @('compress', '--format', 'zip', '--output', $archive, $source) | Out-Null

    $literal = Invoke-MatrixProcess -FilePath $cli -WorkingDirectory $Root -Arguments @('inspect', '--json', '--', '--json')
    $report = ConvertFrom-Json -InputObject $literal.Stdout
    if ($literal.ExitCode -ne 0 -or $literal.Stderr -or $report.schema_version -ne 1 -or $report.format -cne 'zip' -or
        $report.metadata -cne 'validated' -or $report.payload -cne 'unchecked' -or $report.entries -ne 1 -or
        $report.archive_bytes -ne (Get-Item -LiteralPath $archive).Length -or $report.declared_output_bytes -ne 4 -or
        $null -ne $report.destination -or $null -ne $report.source_sha256 -or $report.compression_stream_validated -ne $false -or
        $report.checked_member_payloads -ne 0 -or $report.members.Count -ne 1 -or
        $report.members[0].kind -cne 'file' -or $report.members[0].path -cne $name -or $report.members[0].size -ne 4 -or
        $null -ne $report.members[0].destination_status) {
        throw 'JSON inspection changed the unsigned byte counts, UTF-8 member, or validation state.'
    }

    $destination = Join-Path $Root 'restore'
    $destinationArgs = @('--output', $destination, '--', $archive)
    $inspect = @('inspect', '--json') + $destinationArgs
    $clear = Invoke-MatrixProcess -FilePath $cli -Arguments $inspect
    $available = ConvertFrom-Json -InputObject $clear.Stdout
    if ($clear.ExitCode -ne 0 -or $clear.Stderr -or (Test-Path -LiteralPath $destination) -or
        $available.destination.root_status -cne 'available' -or $available.destination.blocked_members -ne 0 -or
        $available.destination.has_conflicts -ne $false -or $available.members[0].destination_status -cne 'available') {
        throw 'JSON inspection must describe a missing destination without creating it.'
    }
    New-Item -ItemType Directory -Path $destination | Out-Null
    $collision = Join-Path $destination $name
    [IO.File]::WriteAllText($collision, 'keep this file')
    $blocked = Invoke-MatrixProcess -FilePath $cli -Arguments $inspect
    $conflicts = ConvertFrom-Json -InputObject $blocked.Stdout
    if ($blocked.ExitCode -ne 1 -or $blocked.Stderr -or $conflicts.destination.root_status -cne 'existing-directory' -or
        $conflicts.destination.blocked_members -ne 1 -or $conflicts.destination.has_conflicts -ne $true -or
        $conflicts.members[0].destination_status -cne 'existing-file' -or
        [IO.File]::ReadAllText($collision) -cne 'keep this file') {
        throw 'JSON inspection must report conflicts without replacing any file.'
    }

    $summary = Invoke-MatrixProcess -FilePath $cli -Arguments (@('inspect', '--json', '--summary') + $destinationArgs)
    $compact = ConvertFrom-Json -InputObject $summary.Stdout
    if ($summary.ExitCode -ne $blocked.ExitCode -or $summary.Stderr -or $compact.members_omitted -ne $true -or
        $compact.PSObject.Properties.Name -ccontains 'members' -or $compact.entries -ne $conflicts.entries -or
        $compact.destination.blocked_members -ne 1 -or $compact.destination.has_conflicts -ne $true) {
        throw 'Summary inspection must check every destination and omit only the member listing.'
    }

    $replacement = @('--overwrite', '--output', $destination, '--', $archive)
    $preview = Invoke-MatrixProcess -FilePath $cli -Arguments (@('inspect', '--json') + $replacement)
    $plan = ConvertFrom-Json -InputObject $preview.Stdout
    if ($preview.ExitCode -ne 0 -or $preview.Stderr -or $plan.destination.blocked_members -ne 0 -or
        $plan.destination.has_conflicts -ne $false -or $plan.destination.replacement_members -ne 1 -or
        $plan.members[0].destination_status -cne 'replace-existing-file' -or
        [IO.File]::ReadAllText($collision) -cne 'keep this file') {
        throw 'The overwrite preview must report the eligible replacement and preserve its bytes.'
    }
    $text = Invoke-MatrixProcess -FilePath $cli -Arguments (@('inspect') + $replacement)
    if ($text.ExitCode -ne 0 -or $text.Stderr -or $text.Output[0] -cnotmatch 'blocked_members=0 replacement_members=1$' -or
        $text.Output[1] -cne ("file`t4`t" + $name + "`treplace-existing-file")) {
        throw 'Text and JSON overwrite previews must agree.'
    }
    $textSummary = Invoke-MatrixProcess -FilePath $cli -Arguments (@('inspect', '--summary') + $replacement)
    if ($textSummary.ExitCode -ne 0 -or $textSummary.Stderr -or $textSummary.Output.Count -ne 1 -or
        $textSummary.Output[0] -cne $text.Output[0]) {
        throw 'Text summary must report the complete overwrite decision in one line.'
    }
    $blockedRoot = Invoke-MatrixProcess -FilePath $cli `
        -Arguments @('inspect', '--json', '--overwrite', '--output', $collision, '--', $archive)
    $rootPlan = ConvertFrom-Json -InputObject $blockedRoot.Stdout
    if ($blockedRoot.ExitCode -ne 1 -or $blockedRoot.Stderr -or $rootPlan.destination.has_conflicts -ne $true -or
        $rootPlan.destination.root_status -cne 'conflicting-type' -or $rootPlan.destination.replacement_members -ne 0) {
        throw 'Explicit overwrite must keep a regular file at the destination root blocked.'
    }
    $sourceRestore = Join-Path $Root 'source-archive-restore'
    New-Item -ItemType Directory -Path $sourceRestore | Out-Null
    $sourceCollision = Join-Path $sourceRestore $name
    Copy-Item -LiteralPath $archive -Destination $sourceCollision
    $originalDigest = (Get-FileHash -LiteralPath $sourceCollision -Algorithm SHA256).Hash
    $sourcePlanResult = Invoke-MatrixProcess -FilePath $cli `
        -Arguments @('inspect', '--json', '--overwrite', '--output', $sourceRestore, $sourceCollision)
    $sourcePlan = ConvertFrom-Json -InputObject $sourcePlanResult.Stdout
    if ($sourcePlanResult.ExitCode -ne 1 -or $sourcePlanResult.Stderr -or
        $sourcePlan.members[0].destination_status -cne 'source-archive' -or
        $sourcePlan.destination.blocked_members -ne 1 -or $sourcePlan.destination.replacement_members -ne 0) {
        throw 'The preview must block replacement of the selected archive.'
    }
    $sourceExtraction = Invoke-MatrixProcess -FilePath $cli `
        -Arguments @('extract', '--overwrite', '--validate-before-publish', '--output', $sourceRestore, $sourceCollision)
    if ($sourceExtraction.ExitCode -ne 1 -or $sourceExtraction.Stdout -or
        $sourceExtraction.Stderr -cnotmatch 'extraction publication target is the source archive' -or
        (Get-FileHash -LiteralPath $sourceCollision -Algorithm SHA256).Hash -cne $originalDigest -or
        @(Get-ChildItem -LiteralPath $sourceRestore -Force).Count -ne 1) {
        throw 'Staged restore must preserve the selected archive and remove its quarantine.'
    }

    $invalid = Invoke-MatrixProcess -FilePath $cli -Arguments @('inspect', '--json', '--overwrite', (Join-Path $Root 'missing.zip'))
    if ($invalid.ExitCode -ne 1 -or $invalid.Stdout -or $invalid.Stderr -cnotmatch 'inspect --overwrite requires --output') {
        throw 'An overwrite preview must require a destination before opening its source.'
    }

    $damaged = Join-Path $Root 'damaged.zip'
    [IO.File]::WriteAllBytes($damaged, [byte[]]@(0x50, 0x4b, 3, 4))
    $failure = Invoke-MatrixProcess -FilePath $cli -Arguments @('inspect', '--json', $damaged)
    if ($failure.ExitCode -ne 1 -or $failure.Stdout -or !$failure.Stderr) {
        throw 'JSON inspection wrote a report for an unadmitted archive.'
    }
}

# Check completed verification reports through the public CLI and an independent file hash.
function Test-MatrixJsonVerification {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $source = Join-Path $Root 'payload.bin'
    $archive = Join-Path $Root '--proof.zip'
    $payload = [byte[]]@(1, 0, 172, 255, 18)
    [IO.File]::WriteAllBytes($source, $payload)
    Invoke-FlitzZipMatrixCommand -Label 'Create JSON verification fixture' `
        -Arguments @('compress', '--format', 'zip', '--output', $archive, $source) | Out-Null
    $digest = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
    $cases = @(
        @{ Flags = @(); SourceHash = $null; Matched = $null }
        @{ Flags = @('--sha256'); SourceHash = $digest.ToLowerInvariant(); Matched = $null }
        @{ Flags = @('--sha256', '--expect-sha256', $digest); SourceHash = $digest.ToLowerInvariant(); Matched = $true }
    )
    $verify = @('verify', '--json')
    foreach ($case in $cases) {
        $result = Invoke-MatrixProcess -FilePath $cli -WorkingDirectory $Root `
            -Arguments ($verify + $case.Flags + @('--', '--proof.zip'))
        if ($result.ExitCode -ne 0 -or $result.Stderr) { throw 'JSON verification failed on an admitted archive.' }
        $report = ConvertFrom-Json -InputObject $result.Stdout
        if ($report.schema_version -ne 1 -or $report.format -cne 'zip' -or $report.readback -cne 'complete' -or
            $report.entries -ne 1 -or $report.archive_bytes -ne (Get-Item -LiteralPath $archive).Length -or
            $report.decoded_bytes -ne $payload.Length -or $report.gpu_used -ne $false -or
            $report.source_sha256 -cne $case.SourceHash -or $report.source_sha256_match -ne $case.Matched -or
            $null -ne $report.defender_scan) {
            throw 'JSON verification lost the completed counts or produced an unrequested integrity result.'
        }
    }

    $scan = Invoke-MatrixProcess -FilePath $cli `
        -Arguments ($verify + @('--expect-sha256', $digest, '--defender-scan', $archive))
    if ($scan.ExitCode -eq 0) {
        $report = ConvertFrom-Json -InputObject $scan.Stdout
        if ($scan.Stderr -or $report.defender_scan -cne 'clean' -or $report.source_sha256_match -ne $true) {
            throw 'JSON verification did not report both successful source checks.'
        }
    } elseif ($scan.ExitCode -ne 1 -or $scan.Stdout -or !$scan.Stderr) {
        throw 'A Defender refusal emitted a partial success report.'
    }

    $damaged = Join-Path $Root 'damaged.zip'
    $bytes = [IO.File]::ReadAllBytes($archive)
    $payloadOffset = 30 + [BitConverter]::ToUInt16($bytes, 26) + [BitConverter]::ToUInt16($bytes, 28)
    $bytes[$payloadOffset] = $bytes[$payloadOffset] -bxor 1
    [IO.File]::WriteAllBytes($damaged, $bytes)
    $damagedDigest = (Get-FileHash -LiteralPath $damaged -Algorithm SHA256).Hash
    $failures = @(
        @{ Flags = @(); Error = 'accepts exactly one archive' }
        @{ Flags = @('--expect-sha256', ('0' * 64), $archive); Error = 'SHA-256 does not match' }
        @{ Flags = @('--expect-sha256', $damagedDigest, $damaged); Error = 'ZIP entry payload failed verification' }
    )
    foreach ($case in $failures) {
        $result = Invoke-MatrixProcess -FilePath $cli -Arguments ($verify + $case.Flags)
        if ($result.ExitCode -ne 1 -or $result.Stdout -or $result.Stderr -cnotmatch $case.Error) {
            throw 'Failed JSON verification emitted output or lost its error diagnostic.'
        }
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -cne $digest -or
        (Get-ChildItem -LiteralPath $Root).Count -ne 3) {
        throw 'JSON verification altered the source or created output files.'
    }
}

# Check expected archive bytes and decoder integrity as separate parts of one CLI operation.
function Test-MatrixExpectedDigest {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $source = Join-Path $Root 'payload.txt'
    [IO.File]::WriteAllText($source, 'Independent archive identity and readback fixture.')
    $wrongDigest = '0' * 64
    foreach ($format in @('flzip', 'zip', 'tar', 'ar', 'cpio', 'cpio.gz', 'zst')) {
        $archive = Join-Path $Root "control.$format"
        $mode = if ($format -eq 'flzip') { @('--force-cpu') } else { @() }
        Invoke-FlitzZipMatrixCommand -Label "Expected digest fixture $format" `
            -Arguments (@('compress', '--format', $format, '--output', $archive) + $mode + $source) | Out-Null
        $digest = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
        $encoding = if (Test-MatrixNameEncoding -Key $format) { @('--name-encoding', 'utf8') } else { @() }
        $ok = Invoke-FlitzZipMatrixCommand -Label "Matching digest $format" `
            -Arguments (@('verify', '--sha256', '--expect-sha256', $digest.ToUpperInvariant()) +
                $mode + $encoding + $archive)
        if (@($ok | Where-Object { $_ -ceq "integrity_sha256=$($digest.ToLowerInvariant())" }).Count -ne 1 -or
            $ok -cnotcontains 'integrity_sha256_match=true' -or $ok[-1] -cnotmatch '^entries=1 ') {
            throw "Expected digest match did not report complete verification: $format"
        }
        $failure = Invoke-MatrixProcess -FilePath $cli `
            -Arguments (@('verify', '--expect-sha256', $wrongDigest) + $mode + $archive)
        if ($failure.ExitCode -ne 1 -or @($failure.Output).Count -ne 1 -or
            $failure.Output[0] -cnotmatch 'archive SHA-256 does not match the expected digest') {
            throw "Wrong digest did not fail before verification completion: $format"
        }
        if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -cne $digest) {
            throw 'Verification changed the expected archive bytes.'
        }
    }

    $cpio = Join-Path $Root 'control.cpio.gz'
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--name-encoding', 'utf8', '--name-encoding', 'system', $cpio) `
        -Label 'Repeated verification encoding' -ExpectedText 'verify accepts only one --name-encoding'
    $zip = Join-Path $Root 'control.zip'
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--name-encoding', 'utf8', $zip) `
        -Label 'Encoding option on ZIP verification' -ExpectedText '--name-encoding is not supported for verification'

    $damaged = Join-Path $Root 'damaged.zip'
    $bytes = [IO.File]::ReadAllBytes((Join-Path $Root 'control.zip'))
    $payloadOffset = 30 + [BitConverter]::ToUInt16($bytes, 26) + [BitConverter]::ToUInt16($bytes, 28)
    $bytes[$payloadOffset] = $bytes[$payloadOffset] -bxor 1
    [IO.File]::WriteAllBytes($damaged, $bytes)
    $damagedDigest = (Get-FileHash -LiteralPath $damaged -Algorithm SHA256).Hash
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--expect-sha256', $damagedDigest, $damaged) `
        -Label 'Matching digest with damaged ZIP payload' -ExpectedText 'ZIP entry payload failed verification'
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--expect-sha256', 'xyz', $damaged) `
        -Label 'Malformed expected digest' -ExpectedText 'requires exactly 64 hexadecimal digits'
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--expect-sha256', $damagedDigest, '--expect-sha256', $wrongDigest, $damaged) `
        -Label 'Repeated expected digest' -ExpectedText 'only one --expect-sha256 value'

    $tar = Join-Path $Root 'source.tar.gz'
    Invoke-FlitzZipMatrixCommand -Label 'Create hashed TAR inspection fixture' `
        -Arguments @('compress', '--format', 'tar.gz', '--output', $tar, $source) | Out-Null
    $tarDigest = (Get-FileHash -LiteralPath $tar -Algorithm SHA256).Hash
    $preview = Invoke-MatrixProcess -FilePath $cli -Arguments @('inspect', '--json', '--expect-sha256', $tarDigest, $tar)
    $report = ConvertFrom-Json -InputObject $preview.Stdout
    if ($preview.ExitCode -ne 0 -or $preview.Stderr -or $report.format -cne 'tar.gz' -or
        $report.source_sha256 -cne $tarDigest.ToLowerInvariant() -or $report.payload -cne 'unchecked' -or
        $report.compression_stream_validated -ne $true) {
        throw 'JSON inspection failed to separate the source digest, wrapper check and payload status.'
    }

    $tarReadback = Invoke-FlitzZipMatrixCommand -Label 'Matching compressed TAR digest' `
        -Arguments @('verify', '--expect-sha256', $tarDigest, $tar)
    if ($tarReadback -cnotcontains 'integrity_sha256_match=true' -or
        $tarReadback[-1] -cnotmatch "\boutput_bytes=$((Get-Item -LiteralPath $source).Length)(?: |$)") {
        throw 'Compressed TAR verification must report the matching digest and decoded bytes.'
    }
    $damagedTar = Join-Path $Root 'damaged.tar.gz'
    $tarBytes = [IO.File]::ReadAllBytes($tar)
    $trailer = $tarBytes.Length - 8
    $tarBytes[$trailer] = $tarBytes[$trailer] -bxor 1
    [IO.File]::WriteAllBytes($damagedTar, $tarBytes)
    $damagedTarDigest = (Get-FileHash -LiteralPath $damagedTar -Algorithm SHA256).Hash
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--expect-sha256', $damagedTarDigest, $damagedTar) `
        -Label 'Matching digest with damaged Gzip checksum' -ExpectedText 'Gzip CRC32 verification failed'

    $damagedZstd = Join-Path $Root 'damaged.zst'
    $zstdBytes = [IO.File]::ReadAllBytes((Join-Path $Root 'control.zst'))
    $zstdBytes[$zstdBytes.Length - 1] = $zstdBytes[$zstdBytes.Length - 1] -bxor 1
    [IO.File]::WriteAllBytes($damagedZstd, $zstdBytes)
    $damagedZstdDigest = (Get-FileHash -LiteralPath $damagedZstd -Algorithm SHA256).Hash
    Invoke-ExpectedMatrixFailure -Arguments @('verify', '--expect-sha256', $damagedZstdDigest, $damagedZstd) `
        -Label 'Matching digest with damaged Zstandard checksum' -ExpectedText 'Zstandard decompression failed'

    $malformed = Join-Path $Root 'incomplete.zip'
    [IO.File]::WriteAllBytes($malformed, [byte[]]@(0x50, 0x4b, 3, 4))
    $mismatch = Invoke-MatrixProcess -FilePath $cli -Arguments @('inspect', '--json', '--expect-sha256', $wrongDigest, $malformed)
    if ($mismatch.ExitCode -ne 1 -or $mismatch.Stdout -or $mismatch.Stderr -cnotmatch 'SHA-256 does not match the expected digest') {
        throw 'Inspection must reject the source digest before admitting the inventory.'
    }
}

# Check the pinned source digest before either direct or staged extraction can publish output.
function Test-MatrixExpectedDigestExtraction {
    param([string]$Root)
    New-Item -ItemType Directory -Path $Root | Out-Null
    $source = Join-Path $Root 'payload.txt'
    [IO.File]::WriteAllBytes($source, [byte[]]@(9, 8, 201, 255))
    $sourceDigest = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    $archive = Join-Path $Root '--expect-sha256'
    Invoke-FlitzZipMatrixCommand -Label 'Create source-matched ZIP fixture' `
        -Arguments @('compress', '--format', 'zip', '--output', $archive, $source) | Out-Null
    $expected = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
    $wrong = '0' * 64
    $destination = Join-Path $Root 'restore'
    $restore = @('extract', '--output', $destination, '--validate-before-publish')
    $wrongSource = @('--sha256', '--expect-sha256', $wrong, '--', '--expect-sha256')
    $failure = Invoke-MatrixProcess -FilePath $cli -WorkingDirectory $Root -Arguments ($restore + $wrongSource)
    if ($failure.ExitCode -ne 1 -or $failure.Stdout -or $failure.Stderr -cnotmatch 'SHA-256 does not match' -or
        (Test-Path -LiteralPath $destination)) {
        throw 'A source digest mismatch must leave the restore directory absent.'
    }

    $ok = Invoke-FlitzZipMatrixCommand -Label 'Restore a matched ZIP archive' -WorkingDirectory $Root `
        -Arguments ($restore + @('--sha256', '--expect-sha256', $expected.ToUpperInvariant(), '--', '--expect-sha256'))
    $restored = Join-Path $destination 'payload.txt'
    if (@($ok | Where-Object { $_ -ceq "integrity_sha256=$($expected.ToLowerInvariant())" }).Count -ne 1 -or
        $ok -cnotcontains 'integrity_sha256_match=true' -or $ok -cnotcontains 'output_integrity_target=directory' -or
        (Get-FileHash -LiteralPath $restored -Algorithm SHA256).Hash -cne $sourceDigest) {
        throw 'Expected-digest extraction must report one matched source, the requested output hash and exact bytes.'
    }
    [IO.File]::WriteAllText($restored, 'preserve this destination')
    $protected = Invoke-MatrixProcess -FilePath $cli -WorkingDirectory $Root `
        -Arguments (@('extract', '--output', $destination, '--overwrite') + $wrongSource)
    if ($protected.ExitCode -ne 1 -or $protected.Stdout -or $protected.Stderr -cnotmatch 'SHA-256 does not match' -or
        [IO.File]::ReadAllText($restored) -cne 'preserve this destination') {
        throw 'A source digest mismatch must protect existing files even when overwrite is requested.'
    }

    foreach ($format in @('tar.gz', 'flzip')) {
        $candidate = Join-Path $Root "source.$format"
        $mode = if ($format -eq 'flzip') { @('--force-cpu') } else { @() }
        Invoke-FlitzZipMatrixCommand -Label "Create source-matched $format fixture" `
            -Arguments (@('compress', '--format', $format, '--output', $candidate) + $mode + $source) | Out-Null
        $candidateDigest = (Get-FileHash -LiteralPath $candidate -Algorithm SHA256).Hash
        [IO.File]::WriteAllText($restored, 'replace this destination')
        $matched = Invoke-FlitzZipMatrixCommand -Label "Restore a matched $format archive" `
            -Arguments ($restore + @('--overwrite', '--expect-sha256', $candidateDigest) + $mode + $candidate)
        if ($matched -cnotcontains 'integrity_sha256_match=true' -or
            (Get-FileHash -LiteralPath $restored -Algorithm SHA256).Hash -cne $sourceDigest) {
            throw "A matched $format source must use its existing extraction and overwrite policy."
        }
    }

    $damaged = Join-Path $Root 'damaged.zip'
    $bytes = [IO.File]::ReadAllBytes($archive)
    $payloadOffset = 30 + [BitConverter]::ToUInt16($bytes, 26) + [BitConverter]::ToUInt16($bytes, 28)
    $bytes[$payloadOffset] = $bytes[$payloadOffset] -bxor 1
    [IO.File]::WriteAllBytes($damaged, $bytes)
    $damagedDigest = (Get-FileHash -LiteralPath $damaged -Algorithm SHA256).Hash
    $rejectedDestination = Join-Path $Root 'unpublished'
    $reject = @('extract', '--output', $rejectedDestination, '--validate-before-publish')
    $rejected = Invoke-MatrixProcess -FilePath $cli -Arguments ($reject + @('--expect-sha256', $damagedDigest, $damaged))
    if ($rejected.ExitCode -ne 1 -or $rejected.Stdout -or $rejected.Stderr -cnotmatch 'failed to decode ZIP entry payload' -or
        ((Test-Path -LiteralPath $rejectedDestination) -and
         @(Get-ChildItem -LiteralPath $rejectedDestination -Force).Count -ne 0)) {
        throw 'A matched digest must still leave a corrupt ZIP payload unpublished.'
    }
    Invoke-ExpectedMatrixFailure -Arguments ($reject + @('--expect-sha256', 'xyz', $damaged)) `
        -Label 'Malformed extraction digest' -ExpectedText 'requires exactly 64 hexadecimal digits'
    Invoke-ExpectedMatrixFailure -Arguments ($reject + @('--expect-sha256', $damagedDigest, '--expect-sha256', $wrong, $damaged)) `
        -Label 'Repeated extraction digest' -ExpectedText 'extract accepts only one --expect-sha256 value'
}

# Purpose: Exercise exact FLZIP, ZIP and ZIPX member recovery through the packaged CLI.
# Inputs: Root is an owned fixture directory; CLI output and the original source bytes are independent oracles.
# Outputs: Requires one matching staged file per format and refusals that leave no staged or final output.
function Test-MatrixMemberExtraction {
    param([string]$Root)
    $source = Join-Path $Root 'tree'
    $nested = Join-Path $source 'reports'
    New-Item -ItemType Directory -Path $nested -Force | Out-Null
    $filename = "caf$([char]0xE9) sales.csv"
    $member = "tree/reports/$filename"
    $selected = Join-Path $nested $filename
    [IO.File]::WriteAllBytes($selected, [byte[]]@(10, 200, 39, 255))
    [IO.File]::WriteAllText((Join-Path $source 'unrelated.txt'), 'unselected text')

    foreach ($format in @('flzip', 'zip', 'zipx')) {
        $archive = Join-Path $Root "capture.$format"
        $cpu = @()
        if ($format -eq 'flzip') { $cpu = @('--force-cpu') }
        if ($format -eq 'zipx') {
            Copy-Item -LiteralPath (Join-Path $Root 'capture.zip') -Destination $archive
        } else {
            Invoke-FlitzZipMatrixCommand -Label "Create $format member recovery fixture" `
                -Arguments (@('compress', '--format', $format, '--output', $archive) + $cpu + @('--', $source)) | Out-Null
        }
        $inspection = Invoke-FlitzZipMatrixCommand -Label "Inspect $format member recovery fixture" `
            -Arguments @('inspect', '--json', '--', $archive) | ConvertFrom-Json
        $reported = @($inspection.members | Where-Object { $_.path -ceq $member -and $_.kind -ceq 'file' })
        if ($reported.Count -ne 1) { throw "Inspection must report the exact Unicode member path in $format." }

        $output = Join-Path $Root "selected-$format"
        $restore = @('extract', '--validate-before-publish', '--member', $reported[0].path, '--output', $output)
        $result = @(Invoke-FlitzZipMatrixCommand -Label "Restore a single inspected $format member" `
            -Arguments ($restore + $cpu + @('--', $archive)))
        if ($result.Count -ne 1 -or $result[0] -cnotmatch '^entries=1 input_bytes=\d+ output_bytes=4 .+ scope=member$' -or
            @(Get-ChildItem -LiteralPath $output -File -Recurse).Count -ne 1) {
            throw "Selective restore of $format must report and publish only one four-byte member."
        }
        Test-MatrixFileMatch -ExpectedFile $selected -ActualFile (Join-Path $output $member)

        $absent = Join-Path $Root "absent-$format"
        $reject = @('extract', '--validate-before-publish', '--output', $absent, '--member')
        Invoke-ExpectedMatrixFailure -Arguments ($reject + @('tree/reports', $archive)) `
            -Label "$format directory as member selector" -ExpectedText 'member is a directory'
        Invoke-ExpectedMatrixFailure -Arguments ($reject + @($member.ToUpperInvariant(), $archive)) `
            -Label "$format wrong case member selector" -ExpectedText 'member not found'
        Invoke-ExpectedMatrixFailure -Arguments ($reject + @($member, '--member', $member, $archive)) `
            -Label 'Repeated member selector' -ExpectedText '--member accepts one file per extraction'
        if ((Test-Path -LiteralPath $absent) -and @(Get-ChildItem -LiteralPath $absent -Force).Count) {
            throw 'Rejected member selection must leave no staged or final output.'
        }
    }

    $tar = Join-Path $Root 'capture.tar'
    Invoke-FlitzZipMatrixCommand -Label 'Create TAR member rejection fixture' `
        -Arguments @('compress', '--format', 'tar', '--output', $tar, '--', $source) | Out-Null
    $absent = Join-Path $Root 'tar-absent'
    Invoke-ExpectedMatrixFailure -Arguments @('extract', '--output', $absent, '--member', $member, $tar) `
        -Label 'TAR member selection' -ExpectedText '--member requires FLZIP, ZIP, or supported ZIPX'
    if (Test-Path -LiteralPath $absent) { throw 'Unsupported member selection must leave the destination absent.' }
}

# Purpose: Verify the packaged CPU snapshot and streaming deduplicating writers and option refusals.
# Inputs: Owned fixture directory; small exact copies and larger exact/near copies beyond the default cache.
# Outputs: Requires smaller complete archives, successful readback, original paths and preserved bytes.
function Test-MatrixNativeDeduplication {
    param([string]$Root)
    $source = Join-Path $Root 'tree'
    New-Item -ItemType Directory -Path $source -Force | Out-Null
    $payload = [byte[]]::new(32768)
    [Random]::new(1827).NextBytes($payload)
    foreach ($name in @('first.bin', 'second.bin')) {
        [IO.File]::WriteAllBytes((Join-Path $source $name), $payload)
    }
    $normal = Join-Path $Root 'normal.flzip'
    $deduplicated = Join-Path $Root 'deduplicated.flzip'
    $create = @('compress', '--force-cpu', '--verify-after-write')
    Invoke-FlitzZipMatrixCommand -Label 'Create non-deduplicated FLZIP' `
        -Arguments ($create + @('--output', $normal, '--', $source)) | Out-Null
    Invoke-FlitzZipMatrixCommand -Label 'Create deduplicated FLZIP' `
        -Arguments ($create + @('--deduplicate', '--output', $deduplicated, '--', $source)) | Out-Null
    if ((Get-Item -LiteralPath $deduplicated).Length -ge (Get-Item -LiteralPath $normal).Length) {
        throw 'Two identical nonempty native files must produce a smaller deduplicated archive.'
    }
    $restored = Join-Path $Root 'restored'
    Invoke-FlitzZipMatrixCommand -Label 'Restore a deduplicated FLZIP' `
        -Arguments @('extract', '--force-cpu', '--output', $restored, '--', $deduplicated) | Out-Null
    Test-MatrixDirectoryMatch -ExpectedRoot $source -ActualRoot (Join-Path $restored 'tree')

    $expanded = Join-Path $Root 'expanded-cache.flzip'
    Invoke-FlitzZipMatrixCommand -Label 'Create with explicit deduplication cache' `
        -Arguments ($create + @('--deduplicate', '--deduplicate-cache-mib', '48', '--output', $expanded, '--', $source)) | Out-Null
    if ((Get-FileHash -LiteralPath $expanded -Algorithm SHA256).Hash -ne
        (Get-FileHash -LiteralPath $deduplicated -Algorithm SHA256).Hash) {
        throw 'A larger cache must preserve the complete archive for this default-eligible input.'
    }

    $largeSource = Join-Path $Root 'large-tree'
    New-Item -ItemType Directory -Path $largeSource -Force | Out-Null
    $largePayload = [byte[]]::new(9MB)
    [Random]::new(3531).NextBytes($largePayload)
    [IO.File]::WriteAllBytes((Join-Path $largeSource 'a-first.bin'), $largePayload)
    [IO.File]::WriteAllBytes((Join-Path $largeSource 'c-repeat.bin'), $largePayload)
    $largePayload[1MB] = $largePayload[1MB] -bxor 1
    [IO.File]::WriteAllBytes((Join-Path $largeSource 'b-near.bin'), $largePayload)
    $largeNormal = Join-Path $Root 'large-normal.flzip'
    $largeStreamed = Join-Path $Root 'large-streamed.flzip'
    $largeCreate = $create + @('--deduplicate', '--workers', '1', '--compression-level', '1')
    Invoke-FlitzZipMatrixCommand -Label 'Create beyond the default snapshot cache' `
        -Arguments ($largeCreate + @('--output', $largeNormal, '--', $largeSource)) | Out-Null
    Invoke-FlitzZipMatrixCommand -Label 'Create with streaming exact deduplication' `
        -Arguments ($largeCreate + @('--deduplicate-streaming', '--output', $largeStreamed, '--', $largeSource)) | Out-Null
    if ((Get-Item -LiteralPath $largeStreamed).Length -ge (Get-Item -LiteralPath $largeNormal).Length) {
        throw 'Streaming deduplication must avoid the repeated extent beyond the default cache.'
    }
    $largeRestored = Join-Path $Root 'large-restored'
    Invoke-FlitzZipMatrixCommand -Label 'Restore streaming deduplication archive' `
        -Arguments @('extract', '--force-cpu', '--output', $largeRestored, '--', $largeStreamed) | Out-Null
    Test-MatrixDirectoryMatch -ExpectedRoot $largeSource -ActualRoot (Join-Path $largeRestored 'large-tree')

    $rejected = Join-Path $Root 'rejected.flzip'
    $options = @('compress', '--deduplicate', '--output', $rejected)
    Invoke-ExpectedMatrixFailure -Arguments ($options + @('--format', 'zip', '--', $source)) `
        -Label 'ZIP deduplication' -ExpectedText 'only for native FLZIP compression'
    Invoke-ExpectedMatrixFailure -Arguments ($options + @('--', $source)) `
        -Label 'Deduplication without CPU selection' -ExpectedText 'requires forced CPU compression'
    Invoke-ExpectedMatrixFailure -Arguments ($create + @('--deduplicate-cache-mib', '48', '--output', $rejected, '--', $source)) `
        -Label 'Cache without deduplication' -ExpectedText 'requires --deduplicate'
    Invoke-ExpectedMatrixFailure -Arguments ($create + @('--deduplicate-streaming', '--output', $rejected, '--', $source)) `
        -Label 'Streaming without deduplication' -ExpectedText 'requires --deduplicate'
    Invoke-ExpectedMatrixFailure -Arguments ($options + @('--deduplicate-streaming', '--format', 'zip', '--', $source)) `
        -Label 'Streaming ZIP deduplication' -ExpectedText 'only for native FLZIP compression'
    foreach ($invalid in @('0', '23', '385')) {
        Invoke-ExpectedMatrixFailure -Arguments ($create + @('--deduplicate', '--deduplicate-cache-mib', $invalid, '--output', $rejected, '--', $source)) `
            -Label "Invalid deduplication cache $invalid" -ExpectedText 'between 24 and 384 MiB'
    }
    if (Test-Path -LiteralPath $rejected) { throw 'Rejected deduplication must leave the archive absent.' }
}

# Purpose: Parse one `flitzzip_cli formats` line into structured metadata.
# Inputs: `Line` is one machine-readable registry record.
# Outputs: Returns a format object or throws when the CLI contract changes.
function ConvertFrom-FormatRegistryLine {
    param([Parameter(Mandatory = $true)][string]$Line)

    $pattern = '^format=(?<key>\S+) display="(?<display>[^"]*)" extensions="(?<extensions>[^"]*)" can_create=(?<create>true|false) can_extract=(?<extract>true|false) gpu_native=(?<gpu>true|false) bundled_native=(?<bundled>true|false)$'
    if ($Line -notmatch $pattern) {
        throw "Unexpected format registry line: $Line"
    }
    [pscustomobject]@{
        Key = $Matches.key
        Display = $Matches.display
        Extensions = $Matches.extensions
        CanCreate = ($Matches.create -eq "true")
        CanExtract = ($Matches.extract -eq "true")
        GpuNative = ($Matches.gpu -eq "true")
        BundledNative = ($Matches.bundled -eq "true")
    }
}

# Check one JSON document against the independently validated text registry.
function Test-MatrixJsonCapability {
    param(
        [Parameter(Mandatory = $true)][string[]]$BaseRows,
        [Parameter(Mandatory = $true)][string[]]$OperationRows
    )

    $lines = @(Invoke-FlitzZipMatrixCommand -Arguments @('formats', '--json') -Label 'JSON format catalog')
    if ($lines.Count -ne 1) { throw 'Expected one JSON format catalog document.' }
    $catalog = $lines[0] | ConvertFrom-Json
    $version = $catalog.schema_version
    if (($version -isnot [int] -and $version -isnot [long]) -or $version -ne 1 -or
        $catalog.formats -isnot [array] -or $catalog.formats.Count -ne $BaseRows.Count) {
        throw 'Unexpected JSON format catalog schema or size.'
    }

    for ($index = 0; $index -lt $BaseRows.Count; $index++) {
        $text = ConvertFrom-FormatRegistryLine -Line $BaseRows[$index]
        $row = $catalog.formats[$index]
        if ($row.format -cne $text.Key -or $row.display -cne $text.Display -or $row.extensions -isnot [array] -or
            ($row.extensions -join ',') -cne $text.Extensions) {
            throw "Unexpected JSON format metadata for $($text.Key)."
        }
        $flags = [regex]::Matches($OperationRows[$index], ' (?<key>[a-z_]+)=(?<value>true|false)(?= |$)')
        if ($flags.Count -ne 10) { throw "Unexpected flag count for $($text.Key)." }
        foreach ($flag in $flags) {
            $key = $flag.Groups['key'].Value
            $expected = $flag.Groups['value'].Value -ceq 'true'
            $value = $row.PSObject.Properties[$key].Value
            if ($value -isnot [bool] -or $value -ne $expected) {
                throw "Unexpected JSON format capability '$key' for $($text.Key)."
            }
        }
    }
}

# Check one-file format detection, including binary signatures and literal option names.
function Test-MatrixJsonIdentification {
    param([Parameter(Mandatory = $true)][string]$Root)

    New-Item -ItemType Directory -Path $Root | Out-Null
    $catalog = (Invoke-FlitzZipMatrixCommand -Arguments @('formats', '--json') -Label 'Identification catalog') | ConvertFrom-Json
    $zip = [byte[]]::new(22)
    $zip[0], $zip[1], $zip[2], $zip[3] = 0x50, 0x4B, 0x05, 0x06
    $unicode = [string][char]0x65E5 + [char]0x672C + ' sample.bin'
    # A shared skippable frame carries four metadata bytes. The ordinary Zstandard frame stores one literal 'a'.
    $framed = [byte[]](0x5F, 0x2A, 0x4D, 0x18, 4, 0, 0, 0, 0x28, 0xB5, 0x2F, 0xFD,
        0x28, 0xB5, 0x2F, 0xFD, 0x20, 1, 9, 0, 0, 0x61)
    $cases = @(
        @{ Name = $unicode; Key = 'zip'; Bytes = $zip },
        @{ Name = 'misleading.rar'; Key = 'zip'; Bytes = $zip },
        @{ Name = 'metadata-stream'; Key = 'zst'; Bytes = $framed },
        @{ Name = '--json'; Key = 'zip'; Bytes = $zip },
        @{ Name = '--'; Key = 'zip'; Bytes = $zip },
        @{ Name = 'recognized.bin'; Key = 'rar'; Bytes = [byte[]](0x52, 0x61, 0x72, 0x21, 0x1A, 0x07, 0x01, 0x00) },
        @{ Name = 'split.SWM'; Key = 'swm'; Bytes = [byte[]]@() }
    )
    foreach ($case in $cases) {
        [IO.File]::WriteAllBytes((Join-Path $Root $case.Name), $case.Bytes)
        $arguments = @('identify', '--json')
        if ($case.Name.StartsWith('--')) { $arguments += '--' }
        $result = Invoke-MatrixProcess -FilePath $cli -Arguments ($arguments + $case.Name) -WorkingDirectory $Root
        if ($result.ExitCode -ne 0 -or $result.Stderr -or $result.Output.Count -ne 1) {
            throw "Expected one JSON identification result for $($case.Name)."
        }
        $detected = $result.Stdout | ConvertFrom-Json
        $expected = $catalog.formats | Where-Object format -CEQ $case.Key
        $version = $detected.schema_version
        if (($version -isnot [int] -and $version -isnot [long]) -or $version -ne 1 -or
            @($detected.PSObject.Properties).Count -ne (@($expected.PSObject.Properties).Count + 1)) {
            throw "Unexpected identification schema for $($case.Name)."
        }
        foreach ($field in $expected.PSObject.Properties) {
            $actual = $detected.PSObject.Properties[$field.Name]
            if ($null -eq $actual -or (ConvertTo-Json -Compress -InputObject $actual.Value) -cne
                (ConvertTo-Json -Compress -InputObject $field.Value)) {
                throw "Unexpected identification field '$($field.Name)' for $($case.Name)."
            }
        }
    }

    $readback = Invoke-FlitzZipMatrixCommand -Arguments @('verify', '--json', 'metadata-stream') -WorkingDirectory $Root -Label 'Zstandard metadata frame readback' | ConvertFrom-Json
    if ($readback.decoded_bytes -ne 1 -or $readback.archive_bytes -ne $framed.Length) {
        throw 'Verification must count the stored literal and the complete framed stream.'
    }
    Invoke-FlitzZipMatrixCommand -Arguments @('extract', '--output', 'decoded', 'metadata-stream') -WorkingDirectory $Root -Label 'Extract renamed Zstandard stream' | Out-Null
    $restored = @(Get-ChildItem -LiteralPath (Join-Path $Root 'decoded') -File -Recurse)
    if ($restored.Count -ne 1 -or [BitConverter]::ToString([IO.File]::ReadAllBytes($restored[0].FullName)) -cne '61') {
        throw 'The renamed Zstandard stream must restore exactly one literal a.'
    }

    $text = Invoke-FlitzZipMatrixCommand -Arguments @('identify', '--', '--json') -WorkingDirectory $Root -Label 'Literal text identification'
    if ($text -cne 'format=zip display="ZIP (.zip)" can_create=true can_extract=true gpu_native=false bundled_native=true') {
        throw 'Literal text identification changed its historical fields.'
    }
    [IO.File]::WriteAllText((Join-Path $Root 'unknown.bin'), 'ordinary file')
    [IO.File]::WriteAllBytes((Join-Path $Root 'document.docx'), $zip)
    foreach ($name in @('unknown.bin', 'document.docx')) {
        $result = Invoke-MatrixProcess -FilePath $cli -Arguments @('identify', '--json', $name) -WorkingDirectory $Root
        if ($result.ExitCode -ne 1 -or $result.Stdout -or !$result.Stderr.Contains("unable to detect archive format: $name")) {
            throw "Unknown format detection must preserve its diagnostic for $name."
        }
    }
    foreach ($invalid in @(@('--json'), @('--json', '--json'), @('--json', '--json', $unicode), @('--json', '--'), @('--json', $unicode, '--json'))) {
        $result = Invoke-MatrixProcess -FilePath $cli -Arguments (@('identify') + $invalid) -WorkingDirectory $Root
        if ($result.ExitCode -ne 2 -or $result.Stderr -or !$result.Stdout.Contains('Usage:')) {
            throw "Invalid identify arguments must return usage with code 2: $invalid"
        }
    }
}

# Verify discovery against the format matrix's independent acceptance expectations.
function Test-MatrixOperationCapability {
    param([Parameter(Mandatory = $true)][string[]]$BaseRows)

    $extended = @(Invoke-FlitzZipMatrixCommand -Arguments @('formats', '--operations') -Label 'archive operation capabilities')
    if ($extended.Count -ne $BaseRows.Count) { throw 'Operation capability row count changed.' }
    $inspect = @('flzip', 'zip', 'zipx', 'tar', 'tar.gz', 'tar.bz2', 'tar.xz', 'tar.lz', 'tar.zst',
        'xar', 'cpio', 'cpio.gz', 'ar', 'deb', '7z', 'iso', 'rpm', 'cab', 'wim')
    $verify = @('flzip', 'zip', 'zipx', '7z', 'gz', 'bz2', 'zst', 'xz', 'lz', 'z', 'lzma',
        'tar', 'tar.gz', 'tar.bz2', 'tar.xz', 'tar.lz', 'tar.zst', 'cpio', 'cpio.gz', 'ar', 'deb', 'xar', 'rpm', 'iso', 'cab',
        'lha', 'wim', 'arc', 'arj')
    $capabilityFields = ' can_inspect={0} can_verify={1} can_verify_after_write={2}' +
        ' accepts_compression_level={3} extract_name_encoding={4} inspect_name_encoding={5}'
    for ($index = 0; $index -lt $BaseRows.Count; $index++) {
        $key = (ConvertFrom-FormatRegistryLine -Line $BaseRows[$index]).Key
        $nameEncoding = Test-MatrixNameEncoding -Key $key
        $details = $capabilityFields -f ($key -in $inspect), ($key -in $verify),
            (Test-MatrixWriteVerification -Key $key), (Test-MatrixLevelAwareFormat -Key $key),
            $nameEncoding, ($key -in $inspect -and $nameEncoding)
        if ($extended[$index] -cne ($BaseRows[$index] + $details.ToLowerInvariant())) {
            throw "Unexpected operation capabilities for $key."
        }
    }
    Test-MatrixJsonCapability -BaseRows $BaseRows -OperationRows $extended
}

# Purpose: Keep public encoding discovery and command checks tied to an independent format list.
# Inputs: Registry key. Outputs: True for readers that accept a choice for unmarked member names.
function Test-MatrixNameEncoding {
    param([string]$Key)
    return $Key -in @('tar', 'tar.gz', 'tar.bz2', 'tar.xz', 'tar.lz', 'tar.zst', 'ar', 'deb', 'cpio', 'cpio.gz', 'rpm')
}

# Independent expectation for writers that verify private output before publication.
function Test-MatrixWriteVerification {
    param([string]$Key)
    return $Key -in @('flzip', 'zip', 'tar', 'tar.gz', 'tar.bz2', 'tar.zst',
        'cpio', 'cpio.gz', 'ar', 'gz', 'bz2', 'zst', 'z')
}

# Replacing an archive inside its source tree must keep later backups bounded to the selected files.
function Test-MatrixRepeatedDirectoryBackup {
    param([Parameter(Mandatory = $true)][string]$Root)

    foreach ($format in @('flzip', 'zip', 'tar', 'tar.gz', 'tar.bz2', 'tar.zst', 'cpio', 'cpio.gz', 'ar')) {
        $work = Join-Path $Root $format
        $tree = Join-Path $work 'tree'
        $sibling = Join-Path $tree 'nested'
        New-Item -ItemType Directory -Force -Path $sibling | Out-Null
        $name = "backup.$format"
        $output = Join-Path $tree $name
        [IO.File]::WriteAllText((Join-Path $tree 'payload.txt'), 'saved data')
        [IO.File]::WriteAllText((Join-Path $sibling $name), 'different data')
        $create = @('compress', '--format', $format, '--output', $output)
        if ($format -eq 'flzip') { $create += '--force-cpu' }
        foreach ($iteration in 1..2) {
            Invoke-FlitzZipMatrixCommand -Arguments ($create + $tree) -Label "Directory backup $iteration for $format" | Out-Null
            $lines = Invoke-FlitzZipMatrixCommand -Arguments @('inspect', '--json', $output) -Label "Inspect backup $iteration for $format"
            $rows = ($lines | ConvertFrom-Json).members
            $paths = @($rows | Where-Object kind -CEQ 'file' | ForEach-Object { $_.path })
            if ($paths.Count -ne 2 -or $paths -cnotcontains 'tree/payload.txt' -or $paths -cnotcontains "tree/nested/$name") {
                throw "$format included its own output or omitted a selected file on backup $iteration."
            }
        }
        $restore = Join-Path $work 'restored'
        $extract = @('extract', '--output', $restore)
        if ($format -eq 'flzip') { $extract += '--force-cpu' }
        Invoke-FlitzZipMatrixCommand -Arguments ($extract + $output) -Label "Restore repeated $format backup" | Out-Null
        if ([IO.File]::ReadAllText((Join-Path $restore 'tree/payload.txt')) -cne 'saved data' -or
            [IO.File]::ReadAllText((Join-Path $restore "tree/nested/$name")) -cne 'different data') {
            throw "$format restored unexpected bytes from the repeated backup."
        }
        $before = (Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash
        Invoke-ExpectedMatrixFailure -Arguments ($create + $output) -Label "Explicit $format output used as a source" -ExpectedText 'archive output was explicitly selected as a source'
        if ((Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash -cne $before) {
            throw "$format changed the previous archive after rejecting its explicit selection."
        }
    }
}

# Purpose: Exercise Unicode process arguments and filename roundtrips through the real CLI.
# Inputs: `Root` is a test-owned workspace below the matrix's checked temporary directory.
# Outputs: Verifies supported Unicode container paths, including identify and native verify, with tiny fixtures.
function Test-MatrixUnicodePath {
    param([Parameter(Mandatory = $true)][string]$Root)

    $unicode = [string][char]0x65E5 + [char]0x672C
    $tree = Join-Path $Root ($unicode + ' source')
    $nested = Join-Path $tree ('caf' + [char]0xE9)
    New-Item -ItemType Directory -Force -Path $nested | Out-Null
    $name = [char]::ConvertFromUtf32(0x1F4C1) + '.txt'
    [System.IO.File]::WriteAllText((Join-Path $nested $name), 'Unicode CLI payload')
    foreach ($format in @('flzip', 'zip', 'tar', 'tar.gz', 'tar.bz2', 'tar.zst', 'cpio', 'cpio.gz', 'ar')) {
        $archive = Join-Path $Root ($unicode + '.' + $format)
        $destination = Join-Path $Root ($unicode + '-out-' + $format)
        $create = @('compress', '--format', $format, '--output', $archive)
        $extract = @('extract', '--output', $destination)
        if ($format -eq 'flzip') {
            $create += @('--force-cpu', '--verify-after-write')
            $extract += '--force-cpu'
        } elseif (Test-MatrixWriteVerification -Key $format) {
            $create += '--verify-after-write'
        }
        Invoke-FlitzZipMatrixCommand -Arguments ($create + $tree) -Label "Unicode create $format" | Out-Null
        if ((Get-MatrixIdentifiedFormat -Archive $archive) -ne $format) {
            throw "Unicode identification mismatch: $format"
        }
        Invoke-FlitzZipMatrixCommand -Arguments ($extract + $archive) -Label "Unicode extract $format" | Out-Null
        Test-MatrixDirectoryMatch -ExpectedRoot $tree -ActualRoot (Join-Path $destination (Split-Path -Leaf $tree))
        if (Test-MatrixNameEncoding -Key $format) {
            Invoke-FlitzZipMatrixCommand -Arguments ($extract + @('--overwrite', '--name-encoding', 'utf8', $archive)) -Label "Explicit UTF-8 $format" | Out-Null
            Test-MatrixDirectoryMatch -ExpectedRoot $tree -ActualRoot (Join-Path $destination (Split-Path -Leaf $tree))
        } else {
            Invoke-ExpectedMatrixFailure -Arguments ($extract + @('--name-encoding', 'utf8', $archive)) -Label "Unsupported encoding option $format" -ExpectedText '--name-encoding is supported only'
        }
        Invoke-ExpectedMatrixFailure -Arguments ($extract + @('--name-encoding', 'guess', $archive)) -Label "Invalid encoding option $format" -ExpectedText '--name-encoding must be'
        if ($format -eq 'flzip') {
            Invoke-FlitzZipMatrixCommand -Arguments @('verify', '--force-cpu', $archive) -Label 'Unicode native verify' | Out-Null
        } elseif ($format -eq 'zip') {
            Invoke-FlitzZipMatrixCommand -Arguments @('verify', $archive) -Label 'Unicode ZIP verify' | Out-Null
        }
        $inventory = Invoke-FlitzZipMatrixCommand -Arguments @('inspect', $archive) -Label "Unicode inventory $format"
        $entry = "$(Split-Path -Leaf $tree)/$(Split-Path -Leaf $nested)/$name"
        $size = (Get-Item -LiteralPath (Join-Path $nested $name)).Length
        $entryCount = if ($format -eq 'ar') { 1 } else { 3 }
        if ($inventory.Count -ne ($entryCount + 1) -or
            $inventory[0] -cnotmatch "^format=$([regex]::Escape($format)) metadata=validated payload=unchecked entries=$entryCount " -or
            $inventory[-1] -cne "file`t$size`t$entry") {
            throw "CLI Unicode archive inventory mismatch: $format"
        }
        $wrapped = $format.StartsWith('tar.') -or $format -eq 'cpio.gz'
        if (($inventory[0] -cmatch ' compression_stream=validated$') -ne $wrapped) {
            throw "CLI compression stream validation was misreported: $format"
        }
        Write-Output "format_matrix unicode_paths=$format status=passed verification=cli_roundtrip"
    }
}

# Purpose: Verify non-default member decoding through public inventory, verification and extraction.
# Inputs: Native tests export expected files and independently built archives under Root.
# Outputs: Exact filenames and bytes must match for both package aliases and Gzip wrappers.
function Test-MatrixLegacyName {
    param([Parameter(Mandatory = $true)][string]$Root)

    foreach ($family in @('ar', 'cpio', 'rpm', 'tar')) {
        $export = Join-Path $Root $family
        $testName = switch ($family) {
            'ar' { 'ar_legacy_member_names_all_layouts' }
            'cpio' { 'cpio_legacy_member_names_both_passes' }
            'rpm' { 'rpm_member_names_encoding_forwarding' }
            'tar' { 'tar_unmarked_ustar_and_gnu_names_follow_the_encoding_choice' }
        }
        $fixture = Invoke-MatrixProcess -FilePath $testRunner -Arguments @($testName) -FixtureRoot $export
        if ($fixture.ExitCode -ne 0) { throw "Legacy fixture failed: $($fixture.Output -join '`n')" }
        $archive = @(Get-ChildItem -LiteralPath (Join-Path $export 'archive') -File)
        if ($archive.Count -ne 1) { throw 'Legacy fixture must export exactly one archive.' }
        $formats = switch ($family) {
            'ar' { @('ar', 'deb') }
            'cpio' { @('cpio', 'cpio.gz') }
            'rpm' { @('rpm') }
            'tar' { @('tar', 'tar.gz') }
        }
        $encoding = if ($family -eq 'tar') { 'utf8' } else { 'system' }
        foreach ($format in $formats) {
            $inputArchive = $archive[0].FullName
            if ($format -in @('cpio.gz', 'tar.gz')) {
                $inputArchive = Join-Path $export "fixture.$format"
                Invoke-FlitzZipMatrixCommand -Arguments @('compress', '--format', 'gz', '--output', $inputArchive, $archive[0].FullName) -Label "$format Gzip wrapper" | Out-Null
            } elseif ($format -eq 'deb') {
                $inputArchive = Join-Path $export 'fixture.deb'
                Copy-Item -LiteralPath $archive[0].FullName -Destination $inputArchive
            }
            foreach ($mode in @($format, 'auto')) {
                $destination = Join-Path $export "output-$format-$mode"
                Invoke-FlitzZipMatrixCommand -Arguments @('extract', '--format', $mode, '--name-encoding', $encoding, '--output', $destination, $inputArchive) -Label "Legacy $format mode=$mode" | Out-Null
                Test-MatrixDirectoryMatch -ExpectedRoot (Join-Path $export 'expected') -ActualRoot $destination
            }
            $inventory = Invoke-FlitzZipMatrixCommand -Arguments @('inspect', '--name-encoding', $encoding, $inputArchive) `
                -Label "Legacy filename inventory $format"
            $expectedRoot = Join-Path $export 'expected'
            $expectedFiles = @(Get-ChildItem -LiteralPath $expectedRoot -Recurse -File | ForEach-Object {
                $relative = (ConvertTo-MatrixRelativePath -Root $expectedRoot -Path $_.FullName).Replace('\', '/')
                "file`t$($_.Length)`t$relative"
            })
            $actualFiles = @($inventory | Where-Object { $_ -clike "file`t*" })
            if ($null -ne (Compare-Object -ReferenceObject $expectedFiles -DifferenceObject $actualFiles -CaseSensitive)) {
                throw "CLI legacy filename inventory mismatch: $format"
            }
            $readback = Invoke-FlitzZipMatrixCommand -Arguments @('verify', '--json', '--name-encoding', $encoding, $inputArchive) `
                -Label "Legacy filename readback $format" | ConvertFrom-Json
            $bytes = (Get-ChildItem -LiteralPath $expectedRoot -File -Recurse | Measure-Object -Property Length -Sum).Sum
            if ($readback.format -cne $format -or $readback.readback -cne 'complete' -or $readback.decoded_bytes -ne $bytes) {
                throw "CLI legacy filename readback mismatch: $format"
            }
            Write-Output "format_matrix legacy_names=$format status=passed verification=cli_fixture"
        }
    }
}

# Purpose: Create deterministic file and tree fixtures for archive roundtrip checks.
# Inputs: `Root` is the temporary workspace root.
# Outputs: Returns paths for a nested source tree and single-file source directory.
function Initialize-FormatMatrixFixture {
    param([Parameter(Mandatory = $true)][string]$Root)

    $tree = Join-Path $Root "matrix-tree"
    New-Item -ItemType Directory -Force -Path (Join-Path $tree "nested\empty-dir") | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $tree "alpha.txt"), "alpha archive matrix payload`n")
    [System.IO.File]::WriteAllText((Join-Path $tree "nested\beta file.txt"), "beta archive matrix payload`n")
    [System.IO.File]::WriteAllBytes((Join-Path $tree "empty.bin"), [byte[]]::new(0))
    $binary = [byte[]]::new(16384)
    for ($i = 0; $i -lt $binary.Length; $i += 1) {
        $binary[$i] = [byte](($i * 37 + [Math]::Floor($i / 11)) -band 0xFF)
    }
    [System.IO.File]::WriteAllBytes((Join-Path $tree "nested\mixed.bin"), $binary)

    $singleRoot = Join-Path $Root "single"
    New-Item -ItemType Directory -Force -Path $singleRoot | Out-Null
    [pscustomobject]@{
        Tree = $tree
        SingleRoot = $singleRoot
    }
}

# Purpose: Return a stable relative path for a filesystem item below a root.
# Inputs: `Root` is the base directory and `Path` is a contained item path.
# Outputs: Returns a backslash-normalized relative path.
function ConvertTo-MatrixRelativePath {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string]$Path
    )

    $prefix = [System.IO.Path]::GetFullPath($Root).TrimEnd('\')
    $full = [System.IO.Path]::GetFullPath($Path)
    return $full.Substring($prefix.Length).TrimStart('\')
}

# Purpose: List relative paths of directories or regular files below a root.
# Inputs: `Root` is the directory and `Kind` selects `Directory` or `File`.
# Outputs: Returns sorted relative paths.
function Get-MatrixRelativeItem {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [ValidateSet("Directory", "File")][string]$Kind = "File"
    )

    if (-not (Test-Path -LiteralPath $Root)) {
        return @()
    }
    $items = Get-ChildItem -LiteralPath $Root -Recurse -Force |
        Where-Object { if ($Kind -eq "Directory") { $_.PSIsContainer } else { -not $_.PSIsContainer } } |
        ForEach-Object { ConvertTo-MatrixRelativePath -Root $Root -Path $_.FullName } |
        Sort-Object
    return @($items)
}

# Purpose: Verify two directory trees have identical directories, files, and file bytes.
# Inputs: `ExpectedRoot` and `ActualRoot` are directory trees to compare.
# Outputs: Throws on missing paths, extra paths, or SHA-256 mismatch.
function Test-MatrixDirectoryMatch {
    param(
        [Parameter(Mandatory = $true)][string]$ExpectedRoot,
        [Parameter(Mandatory = $true)][string]$ActualRoot,
        [bool]$CompareDirectories = $true
    )

    $kinds = if ($CompareDirectories) { @("Directory", "File") } else { @("File") }
    foreach ($kind in $kinds) {
        $expected = @(Get-MatrixRelativeItem -Root $ExpectedRoot -Kind $kind)
        $actual = @(Get-MatrixRelativeItem -Root $ActualRoot -Kind $kind)
        $expectedText = $expected -join "`n"
        $actualText = $actual -join "`n"
        if ($expectedText -ne $actualText) {
            throw "Directory comparison failed for $kind paths. Expected: $expectedText Actual: $actualText"
        }
    }

    foreach ($relative in Get-MatrixRelativeItem -Root $ExpectedRoot -Kind File) {
        $expectedPath = Join-Path $ExpectedRoot $relative
        $actualPath = Join-Path $ActualRoot $relative
        $expectedHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $expectedPath).Hash
        $actualHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $actualPath).Hash
        if ($expectedHash -ne $actualHash) {
            throw "File bytes differ for $relative"
        }
    }
}

# Purpose: Verify two regular files have identical bytes.
# Inputs: `ExpectedFile` and `ActualFile` are files to hash.
# Outputs: Throws on missing files or SHA-256 mismatch.
function Test-MatrixFileMatch {
    param(
        [Parameter(Mandatory = $true)][string]$ExpectedFile,
        [Parameter(Mandatory = $true)][string]$ActualFile
    )

    if (-not (Test-Path -LiteralPath $ActualFile -PathType Leaf)) {
        throw "Expected extracted file was not created: $ActualFile"
    }
    $expectedHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $ExpectedFile).Hash
    $actualHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $ActualFile).Hash
    if ($expectedHash -ne $actualHash) {
        throw "File bytes differ for $ActualFile"
    }
}

# Purpose: Build a safe filesystem token from a format key.
# Inputs: `Key` is a CLI archive format key.
# Outputs: Returns a filename-safe token.
function ConvertTo-MatrixToken {
    param([Parameter(Mandatory = $true)][string]$Key)

    return ($Key -replace '[^A-Za-z0-9]+', '-').Trim('-')
}

# Purpose: Return whether a create format accepts compression-level flags.
# Inputs: `Key` is a CLI archive format key.
# Outputs: Returns true for level-aware encoders.
function Test-MatrixLevelAwareFormat {
    param([Parameter(Mandatory = $true)][string]$Key)

    return @("flzip", "zip", "tar.gz", "tar.bz2", "tar.zst", "gz", "bz2", "zst", "cpio.gz") -contains $Key
}

# Purpose: Return whether a create format requires exactly one regular-file source.
# Inputs: `Key` is a CLI archive format key.
# Outputs: Returns true for single-stream encoders.
function Test-MatrixSingleFileFormat {
    param([Parameter(Mandatory = $true)][string]$Key)

    return @("gz", "bz2", "zst", "z") -contains $Key
}

# Purpose: Return whether a format promises empty-directory preservation in this smoke fixture.
# Inputs: `Key` is a CLI archive format key.
# Outputs: Returns false for regular-file-only containers such as Unix AR.
function Test-MatrixDirectoryPreservingFormat {
    param([Parameter(Mandatory = $true)][string]$Key)

    return $Key -ne "ar"
}

# Purpose: Create one source file whose name matches the archive-derived extraction name.
# Inputs: `SingleRoot`, `Token`, and `Extension` identify the path.
# Outputs: Returns the single source file path.
function Initialize-MatrixSingleSource {
    param(
        [Parameter(Mandatory = $true)][string]$SingleRoot,
        [Parameter(Mandatory = $true)][string]$Token,
        [Parameter(Mandatory = $true)][string]$Extension
    )

    $baseName = "payload-$Token.bin"
    $source = Join-Path $SingleRoot $baseName
    $payload = [byte[]]::new(32768)
    for ($i = 0; $i -lt $payload.Length; $i += 1) {
        $payload[$i] = [byte](($i * 19 + $Token.Length + [Math]::Floor($i / 7)) -band 0xFF)
    }
    [System.IO.File]::WriteAllBytes($source, $payload)
    [pscustomobject]@{
        Source = $source
        ArchiveName = "$baseName$Extension"
        ExtractedName = $baseName
    }
}

# Purpose: Parse the `format=` value from `flitzzip_cli identify` output.
# Inputs: `Archive` is the archive path to identify.
# Outputs: Returns the detected format key.
function Get-MatrixIdentifiedFormat {
    param([Parameter(Mandatory = $true)][string]$Archive)

    $identified = Invoke-FlitzZipMatrixCommand -Arguments @("identify", $Archive) -Label "identify $Archive"
    if (($identified -join "`n") -notmatch 'format=(?<key>\S+)') {
        throw "Could not parse identify output for $Archive. Output: $($identified -join "`n")"
    }
    return $Matches.key
}

# Purpose: Return a passing-fixture test for an extract-only format.
# Inputs: `Key` is a CLI archive format key.
# Outputs: Returns the exact native test name or `$null` when coverage is missing.
function Get-MatrixExtractOnlyTestName {
    param([Parameter(Mandatory = $true)][string]$Key)

    $coverage = @{
        "zipx" = "zipx_extracts_zip_compatible_records"
        "7z" = "sevenzip_unicode_names_extract_and_overwrite"
        "tar.xz" = "tar_xz_extracts_files_and_directories"
        "tar.lz" = "tar_lzip_extracts_files_and_directories"
        "b64" = "base64_compat_roundtrip"
        "xz" = "xz_extracts_single_file_fixture"
        "lzma" = "lzma_extracts_single_file_fixture"
        "lz" = "lzip_extracts_single_file_fixture"
        "cab" = "cab_extraction_reads_uncompressed_payload"
        "iso" = "iso_extraction_reads_basic_iso9660_files_and_directories"
        "arj" = "arj_extracts_stored_files_and_directories"
        "arc" = "arc_extracts_unpacked_files"
        "hqx" = "hqx_extracts_data_fork_and_discards_resource_fork"
        "macbinary" = "macbinary_extracts_data_fork_and_discards_resource_fork"
        "xxe" = "xxe_compat_roundtrip"
        "uue" = "uue_compat_roundtrip"
        "lha" = "lha_extraction_reads_nested_payload"
        "wim" = "wim_unicode_names_extract_and_overwrite"
        "xar" = "xar_unicode_names_extract_and_overwrite"
        "deb" = "deb_outer_container_extracts_with_native_ar_adapter"
        "rpm" = "rpm_extraction_reads_gzip_cpio_payload"
    }
    return $coverage[$Key]
}

# Purpose: Check CAB restore through the public CLI with deep Unicode Windows paths.
# Inputs: Root owns the test paths. Archive and Expected supply the exported cabinet and its expected files.
# Outputs: Checks both publication modes against the independent source digest and expected member bytes.
function Test-MatrixCabExtendedPathReadback {
    param([string]$Root, [string]$Archive, [string]$Expected)

    $deep = [IO.Path]::GetFullPath($Root)
    $component = 'restore-' + [char]0x03A9 + [char]::ConvertFromUtf32(0x1F4E6) + ('p' * 40)
    while ($deep.Length -lt 412) {
        $deep = [IO.Path]::Combine($deep, $component)
    }
    $extended = ConvertTo-MatrixExtendedPath -Path $deep
    [void][IO.Directory]::CreateDirectory($extended)
    $source = [IO.Path]::Combine($extended, 'source.cab')
    [IO.File]::Copy($Archive, $source)
    $digest = (Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash
    $files = @(Get-MatrixRelativeItem -Root $Expected -Kind File)
    foreach ($mode in @('direct', 'staged')) {
        $destination = [IO.Path]::Combine($extended, $mode)
        $options = if ($mode -eq 'staged') { @('--validate-before-publish') } else { @() }
        Invoke-FlitzZipMatrixCommand -Label "Extended CAB restore ($mode)" -Arguments (
            @('extract', '--output', $destination, '--expect-sha256', $digest) + $options + @('--', $source)
        ) | Out-Null
        $restored = [IO.Directory]::GetFiles($destination, '*', [IO.SearchOption]::AllDirectories)
        if ($restored.Length -ne $files.Count) { throw "Extended CAB restore changed the file count ($mode)." }
        foreach ($file in $files) {
            $expectedBytes = [IO.File]::ReadAllBytes([IO.Path]::Combine($Expected, $file))
            $restoredBytes = [IO.File]::ReadAllBytes([IO.Path]::Combine($destination, $file))
            if ([BitConverter]::ToString($expectedBytes) -cne [BitConverter]::ToString($restoredBytes)) {
                throw "Extended CAB restore changed the contents of $file ($mode)."
            }
        }
        Write-Output "format_matrix cab_extended_restore=$mode source_path_units=$($source.Length) destination_path_units=$($destination.Length) status=passed"
    }
}

# Purpose: Exercise a restore fixture through its native test and public CLI paths.
# Inputs: A registry row, its owned matrix directory, and an optional independent fixture test.
# Outputs: Checks direct and private publication, rejecting missing fixtures, byte/tree mismatches, or wrong overwrite behavior.
function Test-MatrixRestoreFixture {
    param([Parameter(Mandatory = $true)]$Format, [string]$Work, [string]$FixtureTest)

    $name = if ($FixtureTest) { $FixtureTest } else { Get-MatrixExtractOnlyTestName -Key $Format.Key }
    if (-not $name) { throw "Extract-only format $($Format.Key) is missing a fixture test mapping." }
    $token = ConvertTo-MatrixToken -Key $Format.Key
    $export = Join-Path $Work "fixture-$token"
    $result = Invoke-MatrixProcess -FilePath $testRunner -Arguments @($name) -FixtureRoot $export
    if ($result.ExitCode -ne 0 -or $result.Output -cnotcontains "[PASS] $name" -or
        $result.Output -cnotcontains '1 tests, 0 failed') {
        throw "Fixture test $name did not pass exactly once. Output: $($result.Output -join "`n")"
    }
    $archiveRoot = Join-Path $export "archive"
    $expected = Join-Path $export "expected"
    $archives = @(Get-ChildItem -LiteralPath $archiveRoot -File)
    if ($archives.Count -ne 1 -or -not (Test-Path -LiteralPath $expected -PathType Container)) {
        throw "Fixture test $name did not export one archive and its verified output tree. Rebuild the test binary."
    }
    $archive = $archives[0].FullName
    if ((Get-MatrixIdentifiedFormat -Archive $archive) -ne $Format.Key) {
        throw "CLI identification disagrees with the $($Format.Key) fixture."
    }
    if ($Format.Key -in @('zip', 'tar.xz', 'tar.lz', 'xar', 'deb', '7z', 'iso', 'rpm', 'cab', 'wim')) {
        $inventory = Invoke-FlitzZipMatrixCommand -Arguments @('inspect', $archive) -Label "Fixture inventory $($Format.Key)"
        $expectedFiles = @(Get-ChildItem -LiteralPath $expected -Recurse -File | ForEach-Object {
            $relative = (ConvertTo-MatrixRelativePath -Root $expected -Path $_.FullName).Replace('\', '/')
            "file`t$($_.Length)`t$relative"
        })
        $actualFiles = @($inventory | Where-Object { $_ -clike "file`t*" })
        if ($inventory[0] -cnotmatch '^format=\S+ metadata=validated payload=unchecked ' -or
            ($inventory[0] -cmatch ' compression_stream=validated$') -ne ($Format.Key.StartsWith('tar.') -or $Format.Key -eq 'rpm') -or
            $null -ne (Compare-Object -ReferenceObject $expectedFiles -DifferenceObject $actualFiles -CaseSensitive)) {
            throw "CLI fixture inventory mismatch: $($Format.Key)"
        }
        $blockedInspection = Join-Path $export 'inspection-source-admission'
        Test-MatrixSourceAdmission -Format "inspect-$($Format.Key)" -Archive $archive -OutputRoot $blockedInspection `
            -Arguments @('inspect', '--output', $blockedInspection, $archive)
    } elseif ($Format.Key -eq 'arc') {
        Invoke-ExpectedMatrixFailure -Arguments @('inspect', $archive) `
            -Label 'Unsupported archive inspection' -ExpectedText 'archive inspection is currently supported only'
    }
    if ($Format.Key -in @('zip', '7z', 'xz', 'lz', 'lzma', 'tar.xz', 'tar.lz', 'xar', 'rpm', 'iso', 'cab', 'lha', 'wim', 'arc', 'arj')) {
        $digest = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
        $expectedBytes = (Get-ChildItem -LiteralPath $expected -Recurse -File | Measure-Object -Property Length -Sum).Sum
        $verified = Invoke-FlitzZipMatrixCommand -Label "$($Format.Key) fixture readback" `
            -Arguments @('verify', '--expect-sha256', $digest, $archive)
        if ($verified -cnotcontains 'integrity_sha256_match=true' -or
            $verified[-1] -cnotmatch "\boutput_bytes=$expectedBytes(?: |$)") {
            throw "$($Format.Key) readback did not match the independent source digest and restored byte count."
        }
        $blockedVerification = Join-Path $export 'verification-source-admission'
        Test-MatrixSourceAdmission -Format "verify-$($Format.Key)" -Archive $archive -OutputRoot $blockedVerification `
            -Arguments @('verify', $archive)
    }
    $blockedOutput = Join-Path $export 'source-admission-blocked'
    Test-MatrixSourceAdmission -Format $Format.Key -Archive $archive -OutputRoot $blockedOutput `
        -Arguments @('extract', '--format', $Format.Key, '--output', $blockedOutput, $archive)
    foreach ($mode in @('auto', $Format.Key)) {
        $output = Join-Path $export "extract-$mode"
        $arguments = @('extract', '--format', $mode, '--output', $output, $archive)
        if ($mode -ne 'auto') { $arguments += '--validate-before-publish' }
        Invoke-FlitzZipMatrixCommand -Arguments $arguments -Label "fixture extract $($Format.Key) mode=$mode" | Out-Null
        Test-MatrixDirectoryMatch -ExpectedRoot $expected -ActualRoot $output
        Invoke-ExpectedMatrixFailure -Arguments $arguments -Label "fixture overwrite refusal $($Format.Key)" -ExpectedText 'refusing to overwrite'
        Test-MatrixDirectoryMatch -ExpectedRoot $expected -ActualRoot $output
        $overwrite = @('extract', '--format', $mode, '--overwrite', '--output', $output, $archive)
        if ($mode -ne 'auto') { $overwrite += '--validate-before-publish' }
        Invoke-FlitzZipMatrixCommand -Arguments $overwrite -Label "fixture overwrite $($Format.Key) mode=$mode" | Out-Null
        Test-MatrixDirectoryMatch -ExpectedRoot $expected -ActualRoot $output
    }
    if ($Format.Key -eq 'cab') {
        Test-MatrixCabExtendedPathReadback -Root (Join-Path $export 'extended') -Archive $archive -Expected $expected
    }
    $sourceExtension = @($Format.Extensions -split ',' |
        Where-Object { $archive.EndsWith($_, [System.StringComparison]::OrdinalIgnoreCase) } |
        Sort-Object -Property Length -Descending | Select-Object -First 1)
    # A header-detected fixture (for example MacBinary .bin) need not use an advertised alias.
    $suffix = if ($sourceExtension.Count -eq 1) { $sourceExtension[0] } else { [System.IO.Path]::GetExtension($archive) }
    $baseName = $archives[0].Name.Substring(0, $archives[0].Name.Length - $suffix.Length)
    foreach ($alias in ($Format.Extensions -split ',')) {
        $aliasRoot = Join-Path $export ("alias" + $alias)
        New-Item -ItemType Directory -Path $aliasRoot | Out-Null
        $aliasArchive = Join-Path $aliasRoot ("$baseName$alias")
        Copy-Item -LiteralPath $archive -Destination $aliasArchive
        if ((Get-MatrixIdentifiedFormat -Archive $aliasArchive) -ne $Format.Key) {
            throw "Alias $alias did not identify as $($Format.Key)."
        }
        $output = Join-Path $export ("alias-output" + $alias)
        Invoke-FlitzZipMatrixCommand -Arguments @('extract', '--format', 'auto', '--output', $output, $aliasArchive) -Label "fixture alias $alias" | Out-Null
        Test-MatrixDirectoryMatch -ExpectedRoot $expected -ActualRoot $output
    }
    $kind = if ($Format.CanCreate) { 'fixture_restore' } else { 'extract_only' }
    Write-Output "format_matrix ${kind}=$($Format.Key) status=passed verification=cli_fixture test=$name"
}

$rootPrefix = [System.IO.Path]::GetFullPath($WorkRoot).TrimEnd('\', '/') + [System.IO.Path]::DirectorySeparatorChar
$work = [System.IO.Path]::GetFullPath((Join-Path $rootPrefix ("flitzzip-format-matrix-" + [guid]::NewGuid().ToString("N"))))
if (-not $work.StartsWith($rootPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Matrix temporary directory escaped the requested workspace."
}
New-Item -ItemType Directory -Force -Path $work | Out-Null
try {
    Test-MatrixCliArgumentRejection -Root (Join-Path $work 'argument-rejection')
    Test-MatrixCliLiteralPath -Root (Join-Path $work 'literal-paths')
    Test-MatrixZipTimestampRestore -Root (Join-Path $work 'zip-timestamps')
    Test-MatrixRepeatedDirectoryBackup -Root (Join-Path $work 'repeated-directory-backup')
    Test-MatrixCliInspection -Root (Join-Path $work 'inspections')
    Test-MatrixJsonInspection -Root (Join-Path $work 'json-inspection')
    Test-MatrixJsonVerification -Root (Join-Path $work 'json-verification')
    Test-MatrixExpectedDigest -Root (Join-Path $work 'expected-digest')
    Test-MatrixExpectedDigestExtraction -Root (Join-Path $work 'expected-digest-extraction')
    Test-MatrixMemberExtraction -Root (Join-Path $work 'native-member-extraction')
    Test-MatrixNativeDeduplication -Root (Join-Path $work 'native-deduplication')
    Test-MatrixUnicodePath -Root (Join-Path $work 'unicode')
    Test-MatrixLegacyName -Root (Join-Path $work 'legacy-names')
    $fixtures = Initialize-FormatMatrixFixture -Root (Join-Path $work "fixtures")
    $archives = Join-Path $work "archives"
    New-Item -ItemType Directory -Force -Path $archives | Out-Null
    $formatRows = @(Invoke-FlitzZipMatrixCommand -Arguments @('formats') -Label 'format registry')
    Test-MatrixOperationCapability -BaseRows $formatRows
    Test-MatrixJsonIdentification -Root (Join-Path $work 'json-identification')
    $formats = @($formatRows | ForEach-Object { ConvertFrom-FormatRegistryLine -Line $_ })

    foreach ($format in $formats) {
        $token = ConvertTo-MatrixToken -Key $format.Key
        $extension = (($format.Extensions -split ",")[0]).Trim()
        if ($format.CanCreate) {
            $single = Test-MatrixSingleFileFormat -Key $format.Key
            if ($single) {
                $singleSource = Initialize-MatrixSingleSource -SingleRoot $fixtures.SingleRoot -Token $token -Extension $extension
                $source = $singleSource.Source
                $archive = Join-Path $archives $singleSource.ArchiveName
                $expectedOutput = Join-Path (Join-Path $work "extract-$token") $singleSource.ExtractedName
            } else {
                $source = $fixtures.Tree
                $archive = Join-Path $archives ("archive-$token$extension")
                $expectedOutput = Join-Path (Join-Path $work "extract-$token") (Split-Path -Leaf $fixtures.Tree)
            }

            $createArgs = @("compress", "--format", $format.Key)
            if ($format.Key -eq "flzip") {
                $createArgs += @("--force-cpu", "--verify-after-write")
            } elseif (Test-MatrixWriteVerification -Key $format.Key) {
                $createArgs += '--verify-after-write'
            }
            if (Test-MatrixLevelAwareFormat -Key $format.Key) {
                $createArgs += @("--compression-level", "5")
            }
            $createArgs += @("--output", $archive, $source)
            Invoke-FlitzZipMatrixCommand -Arguments $createArgs -Label "create $($format.Key)" | Out-Null

            $detected = Get-MatrixIdentifiedFormat -Archive $archive
            if ($detected -ne $format.Key) {
                throw "Identify detected $detected for $archive; expected $($format.Key)"
            }
            if (Test-MatrixWriteVerification -Key $format.Key) {
                $readback = @(Invoke-FlitzZipMatrixCommand -Arguments @('verify', $archive) -Label "verify $($format.Key)")
                if ($format.Key -in @('gz', 'bz2', 'zst', 'z') -and
                    $readback[-1] -cnotmatch "\boutput_bytes=$((Get-Item -LiteralPath $source).Length)(?: |$)") {
                    throw "$($format.Key) readback did not report the expected decoded bytes."
                }
                Invoke-ExpectedMatrixFailure -Arguments @('verify', '--not-a-real-option', $archive) `
                    -Label "unknown verify option $($format.Key)" -ExpectedText 'unknown verify argument'
                Invoke-ExpectedMatrixFailure -Arguments @('verify', $archive, $archive) `
                    -Label "multiple verify inputs $($format.Key)" -ExpectedText 'verify accepts exactly one archive'
            }
            if ($format.Key -eq 'zip') {
                Invoke-ExpectedMatrixFailure -Arguments @('verify', '--workers', '0', $archive) `
                    -Label 'ZIP verify native tuning refusal' -ExpectedText 'does not support FLZIP GPU'
            }

            $extractRoot = Split-Path -Parent $expectedOutput
            $extractArgs = @("extract", "--format", "auto", "--output", $extractRoot)
            if ($format.Key -eq "flzip") {
                $extractArgs += @("--force-cpu")
            }
            $extractArgs += @($archive)
            Test-MatrixSourceAdmission -Format $format.Key -Archive $archive -OutputRoot $extractRoot -Arguments $extractArgs
            if ($format.Key -eq 'flzip') {
                Invoke-ExpectedMatrixFailure -Arguments (@('extract', '--not-a-real-option') + $extractArgs[1..($extractArgs.Count - 1)]) `
                    -Label 'Unknown extraction option' -ExpectedText 'unknown extract argument'
                Invoke-ExpectedMatrixFailure -Arguments ($extractArgs + $archive) `
                    -Label 'Multiple extraction inputs' -ExpectedText 'extract accepts exactly one archive'
            }
            Invoke-FlitzZipMatrixCommand -Arguments $extractArgs -Label "extract $($format.Key)" | Out-Null
            if ($single) {
                Test-MatrixFileMatch -ExpectedFile $source -ActualFile $expectedOutput
            } else {
                Test-MatrixDirectoryMatch `
                    -ExpectedRoot $source `
                    -ActualRoot $expectedOutput `
                    -CompareDirectories (Test-MatrixDirectoryPreservingFormat -Key $format.Key)
            }
            if ($format.Key -eq 'z') {
                $standardRoot = Join-Path $work 'unix-compress-explicit-standard'
                Invoke-FlitzZipMatrixCommand -Arguments @('verify', '--z-alignment', 'standard', $archive) `
                    -Label 'Explicit standard Unix Compress readback' | Out-Null
                Invoke-FlitzZipMatrixCommand -Arguments @('extract', '--z-alignment', 'standard', '--output', $standardRoot, $archive) `
                    -Label 'Explicit standard Unix Compress extraction' | Out-Null
                Test-MatrixFileMatch -ExpectedFile $source -ActualFile (Join-Path $standardRoot (Split-Path -Leaf $source))
            }

            Invoke-ExpectedMatrixFailure `
                -Arguments $extractArgs `
                -Label "overwrite refusal $($format.Key)" `
                -ExpectedText "refusing to overwrite"
            Invoke-ExpectedMatrixFailure `
                -Arguments ($extractArgs + '--validate-before-publish') `
                -Label "private publication overwrite refusal $($format.Key)" `
                -ExpectedText "refusing to overwrite"
            $overwriteArgs = @("extract", "--format", "auto", "--overwrite", "--validate-before-publish", "--output", $extractRoot)
            if ($format.Key -eq "flzip") {
                $overwriteArgs += @("--force-cpu")
            }
            $overwriteArgs += @($archive)
            Invoke-FlitzZipMatrixCommand -Arguments $overwriteArgs -Label "overwrite extract $($format.Key)" | Out-Null
            if ($single) {
                Test-MatrixFileMatch -ExpectedFile $source -ActualFile $expectedOutput
            } else {
                Test-MatrixDirectoryMatch -ExpectedRoot $source -ActualRoot $expectedOutput `
                    -CompareDirectories (Test-MatrixDirectoryPreservingFormat -Key $format.Key)
            }

            if ($format.Key -eq "flzip") {
                Invoke-FlitzZipMatrixCommand -Arguments @("verify", "--force-cpu", $archive) -Label "verify flzip" | Out-Null
            }

            $aliases = @($format.Extensions -split "," | Select-Object -Skip 1)
            foreach ($alias in $aliases) {
                $aliasArchive = Join-Path $archives ("alias-$token$alias")
                Copy-Item -LiteralPath $archive -Destination $aliasArchive -Force
                $aliasDetected = Get-MatrixIdentifiedFormat -Archive $aliasArchive
                if ($aliasDetected -ne $format.Key) {
                    throw "Alias $alias detected $aliasDetected; expected $($format.Key)"
                }
            }

            if ($single) {
                $second = Join-Path $fixtures.SingleRoot "second-source.bin"
                [System.IO.File]::WriteAllText($second, "second")
                Invoke-ExpectedMatrixFailure `
                    -Arguments @("compress", "--format", $format.Key, "--output", (Join-Path $archives "multi-$token$extension"), $source, $second) `
                    -Label "single-source rejection $($format.Key)" `
                    -ExpectedText "requires exactly one regular-file source"
            }

            if (-not (Test-MatrixLevelAwareFormat -Key $format.Key)) {
                Invoke-ExpectedMatrixFailure `
                    -Arguments @("compress", "--format", $format.Key, "--compression-level", "9", "--output", (Join-Path $archives "level-$token$extension"), $source) `
                    -Label "compression-level rejection $($format.Key)" `
                    -ExpectedText "does not support compression-level flags"
            } else {
                foreach ($level in @("1", "2", "3", "4", "6", "7", "8", "9")) {
                    $levelRoot = Join-Path $work "level-$level-$token"
                    New-Item -ItemType Directory -Path $levelRoot | Out-Null
                    $levelArchive = Join-Path $levelRoot (Split-Path -Leaf $archive)
                    $levelArgs = @("compress", "--format", $format.Key)
                    if ($format.Key -eq "flzip") {
                        $levelArgs += @("--force-cpu")
                    }
                    $levelArgs += @("--compression-level", $level, "--output", $levelArchive, $source)
                    Invoke-FlitzZipMatrixCommand -Arguments $levelArgs -Label "level $level create $($format.Key)" | Out-Null
                    $levelDetected = Get-MatrixIdentifiedFormat -Archive $levelArchive
                    if ($levelDetected -ne $format.Key) {
                        throw "Level $level archive detected $levelDetected; expected $($format.Key)"
                    }
                    $levelOutput = Join-Path $levelRoot "output"
                    $levelExtract = @("extract", "--format", "auto", "--output", $levelOutput)
                    if ($format.Key -eq "flzip") { $levelExtract += "--force-cpu" }
                    $levelExtract += $levelArchive
                    Invoke-FlitzZipMatrixCommand -Arguments $levelExtract -Label "level $level extract $($format.Key)" | Out-Null
                    $levelExpected = Join-Path $levelOutput (Split-Path -Leaf $source)
                    if ($single) {
                        Test-MatrixFileMatch -ExpectedFile $source -ActualFile $levelExpected
                    } else {
                        Test-MatrixDirectoryMatch -ExpectedRoot $source -ActualRoot $levelExpected `
                            -CompareDirectories (Test-MatrixDirectoryPreservingFormat -Key $format.Key)
                    }
                }
                Write-Output "format_matrix compression_levels=$($format.Key) levels=1-9 status=passed verification=cli_roundtrip"
            }

            if ($format.Key -eq 'zip') {
                Test-MatrixRestoreFixture -Format $format -Work $work `
                    -FixtureTest 'zip_unicode_path_extra_field_matches_inventory_and_restore_names'
                Test-MatrixRestoreFixture -Format $format -Work (Join-Path $work 'zip64-descriptors') `
                    -FixtureTest 'zip64_verification_admits_small_members_with_32_bit_descriptors'
                Write-Output 'format_matrix zip64_small_member_descriptors=passed'
            }
            Write-Output "format_matrix create_extract=$($format.Key) status=passed archive_bytes=$((Get-Item -LiteralPath $archive).Length)"
        } else {
            Invoke-ExpectedMatrixFailure `
                -Arguments @("compress", "--format", $format.Key, "--output", (Join-Path $archives "unsupported-$token.bin"), $fixtures.Tree) `
                -Label "unsupported create $($format.Key)" `
                -ExpectedText "recognized but not yet implemented for create"
        }

        if (-not $format.CanExtract) {
            $dummy = Join-Path $archives ("unsupported-$token$extension")
            [System.IO.File]::WriteAllText($dummy, "unsupported")
            Invoke-ExpectedMatrixFailure `
                -Arguments @("extract", "--format", $format.Key, "--output", (Join-Path $work "unsupported-extract-$token"), $dummy) `
                -Label "unsupported extract $($format.Key)" `
                -ExpectedText "recognized but not yet implemented for extract"
        } elseif (-not $format.CanCreate) {
            Test-MatrixRestoreFixture -Format $format -Work $work
            if ($format.Key -eq '7z') {
                Test-MatrixRestoreFixture -Format $format -Work (Join-Path $work 'deflate') `
                    -FixtureTest 'sevenzip_deflate_archive_lists_verifies_and_restores'
            }
        }
    }
} finally {
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Output "Format matrix smoke passed for $($formats.Count) registered formats."
