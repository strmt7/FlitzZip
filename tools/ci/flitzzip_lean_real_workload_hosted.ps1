# Original private Release CPU workload consumer. Fresh R1 source continuity.
# Existing hosted build receipt and original fixtures only; no package or timing.
param([ValidateSet('Run', 'PreBuild', 'ProfileTest')][string]$Mode = 'Run')
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$script:state = [ordered]@{
    phase = 'AUTHORITY'; reason = 'HOST_PROFILE'; unknown = $false
    ordinal = 0; attempts = 0; knownClose = 0; completed = 0
    lastExit = -1; lastOut = 0; lastError = 0
    elapsed = [Diagnostics.Stopwatch]::StartNew()
    children = [Collections.Generic.List[object]]::new(45)
    childLimit = 120000L; pathRole = 'NONE'; pathOrdinal = 0; leafClass = 'NOT_OBSERVED'
    sourceClass = 'NOT_OBSERVED'
}
$script:fixtureStrong = '83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055'

function Test-LeanExact($Left, $Right) {
    return ($Left -is [string] -and $Right -is [string] -and [StringComparer]::Ordinal.Equals($Left, $Right))
}

function Assert-LeanCondition([bool]$Condition, [string]$Reason) {
    if (!$Condition) {
        $script:state.reason = $Reason
        throw 'LEAN_REFUSAL'
    }
}

function Assert-LeanDeadline($Watch) {
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt 600000L -and
        $Watch.ElapsedMilliseconds -lt $script:state.childLimit) 'DEADLINE'
}

function Get-LeanLeafClass($Leaf, $Name) {
    if (Test-LeanExact $Leaf ($Name + '.exe')) { return 'ORDINAL_EXACT' }
    if (Test-LeanExact $Leaf ($Name + '.EXE')) { return 'EXTENSION_UPPERCASE_EXACT' }
    return 'OTHER'
}

function Get-LeanSourceClass($Value) {
    if ($null -eq $Value) { return 'NULL' }
    if ($Value -is [string]) { return 'STRING' }
    if ($Value -is [array]) {
        if ($Value.Count -eq 0) { return 'ARRAY_EMPTY' }
        if ($Value.Count -eq 1) { return 'ARRAY_ONE' }
        if ($Value.Count -le 8) { return 'ARRAY_TWO_TO_EIGHT' }
        return 'ARRAY_OVER_EIGHT'
    }
    return 'OTHER'
}

function Test-LeanCacheProfile($Image, $Version, $Cache) {
    return ((Test-LeanExact $Image 'win25-vs2026') -and (Test-LeanExact $Version '20261213.340.1') -and
        (Test-LeanExact $Cache 'C:\hostedtoolcache\windows'))
}

function Get-LeanStockOwner($Sid) {
    if (Test-LeanExact $Sid 'S-1-5-18') { return 'SYSTEM' }
    if (Test-LeanExact $Sid 'S-1-5-32-544') { return 'ADMIN' }
    if (Test-LeanExact $Sid 'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464') {
        return 'INSTALLER'
    }
    return 'OTHER'
}

function Get-LeanApplication([string]$Name, [string]$Role) {
    # Previous ambient discovery retained only as a diagnostic for Python; Git admission remains strict.
    $script:state.pathRole = $Role
    $script:state.pathOrdinal = 0
    $script:state.leafClass = 'NOT_OBSERVED'
    $script:state.sourceClass = 'NOT_OBSERVED'
    $script:state.reason = 'PATH_COMMAND'
    $app = Get-Command $Name -CommandType Application -ErrorAction Stop
    $path = $app.Source
    $script:state.sourceClass = Get-LeanSourceClass $path
    Assert-LeanCondition (Test-LeanExact $script:state.sourceClass 'STRING') 'PATH_SOURCE_TYPE'
    $script:state.reason = 'PATH_QUALIFIED'
    Assert-LeanCondition ([IO.Path]::IsPathFullyQualified($path)) 'PATH_QUALIFIED'
    Assert-LeanCondition ($path.StartsWith('C:\', [StringComparison]::Ordinal)) 'PATH_ROOT'
    $script:state.reason = 'PATH_LEAF'
    $script:state.leafClass = Get-LeanLeafClass ([IO.Path]::GetFileName($path)) $Name
    Assert-LeanCondition (Test-LeanExact $script:state.leafClass 'ORDINAL_EXACT') 'PATH_LEAF'
    $script:state.reason = 'PATH_FULL'
    Assert-LeanCondition (Test-LeanExact ([IO.Path]::GetFullPath($path)) $path) 'PATH_FULL'
    $cursor = $path
    while ($null -ne $cursor) {
        Assert-LeanCondition ($script:state.pathOrdinal -lt 32) 'PATH_CHAIN_CAP'
        $script:state.pathOrdinal++
        $script:state.reason = 'PATH_CHAIN_ITEM'
        $item = Get-Item -LiteralPath $cursor -Force -ErrorAction Stop
        Assert-LeanCondition (Test-LeanExact $item.FullName $cursor) 'PATH_CHAIN_NAME'
        Assert-LeanCondition (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'PATH_CHAIN_REPARSE'
        Assert-LeanCondition (((Test-LeanExact $cursor $path) -and $item -is [IO.FileInfo]) -or
            (!(Test-LeanExact $cursor $path) -and $item -is [IO.DirectoryInfo])) 'PATH_CHAIN_KIND'
        $script:state.reason = 'PATH_CHAIN_PARENT'
        $cursor = [IO.Path]::GetDirectoryName($cursor)
    }
    $script:state.reason = 'PATH_ADMITTED'
    return $path
}

function Write-LeanDefaultPythonObservation {
    # Refusal here is the old policy's observation, never admission of this executable.
    try {
        $null = Get-LeanApplication 'python' 'DEFAULT_PYTHON'
        $status = 'ADMITTED_NAME_ONLY'
    } catch { $status = 'REFUSED' }
    Write-Output (('ZIP_LEAN_DEFAULT_PYTHON_R1A status={0} reason={1} pathOrdinal={2} leaf={3} ' +
            'execution=NO raw=NO sourceClass={4}') -f $status, $script:state.reason, $script:state.pathOrdinal,
        $script:state.leafClass, $script:state.sourceClass)
}

function Write-LeanDefaultGitObservation {
    # Same prior ambient admission is now an observation only, never executable authority.
    try {
        $null = Get-LeanApplication 'git' 'DEFAULT_GIT'
        $status = 'ADMITTED_NAME_ONLY'
    } catch { $status = 'REFUSED' }
    Write-Output (('ZIP_LEAN_DEFAULT_GIT_R1A status={0} reason={1} pathOrdinal={2} leaf={3} ' +
            'execution=NO raw=NO sourceClass={4}') -f $status, $script:state.reason, $script:state.pathOrdinal,
        $script:state.leafClass, $script:state.sourceClass)
}

function Get-LeanStockMark([string]$Path, [string]$Kind) {
    $script:state.reason = 'STOCK_ITEM'
    $item = Get-Item -LiteralPath $Path -Force -ErrorAction Stop
    Assert-LeanCondition (Test-LeanExact $item.FullName $Path) 'STOCK_NAME'
    Assert-LeanCondition (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'STOCK_REPARSE'
    Assert-LeanCondition (((Test-LeanExact $Kind 'DIRECTORY') -and $item -is [IO.DirectoryInfo]) -or
        (!(Test-LeanExact $Kind 'DIRECTORY') -and $item -is [IO.FileInfo])) 'STOCK_KIND'
    $extent = -1L
    if (!(Test-LeanExact $Kind 'DIRECTORY')) {
        $link = $item.PSObject.Properties['LinkType']
        Assert-LeanCondition ($null -ne $link -and [string]::IsNullOrEmpty([string]$link.Value)) 'STOCK_ALIAS'
        $extent = [long]$item.Length
        Assert-LeanCondition (((Test-LeanExact $Kind 'COMPLETE') -and $extent -eq 0L) -or
            ((Test-LeanExact $Kind 'EXECUTABLE') -and $extent -gt 0L -and $extent -le 1048576L) -or
            ((Test-LeanExact $Kind 'GIT_EXECUTABLE') -and $extent -gt 0L -and $extent -le 16777216L)) 'STOCK_EXTENT'
    }
    $script:state.reason = 'STOCK_ACL'
    $acl = Get-Acl -LiteralPath $Path -ErrorAction Stop
    $sid = $acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    $owner = Get-LeanStockOwner $sid
    Assert-LeanCondition (!(Test-LeanExact $owner 'OTHER')) 'STOCK_OWNER'
    $raw = $acl.GetSecurityDescriptorBinaryForm()
    Assert-LeanCondition ($raw -is [byte[]] -and $raw.Length -ge 20 -and $raw.Length -le 65536) 'STOCK_ACL_SHAPE'
    return [ordered]@{
        created = [long]$item.CreationTimeUtc.Ticks; modified = [long]$item.LastWriteTimeUtc.Ticks
        attributes = [int]$item.Attributes; bytes = $extent; owner = $owner
        acl = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($raw)).ToLowerInvariant()
    }
}

function Get-LeanPythonStock {
    $script:state.pathRole = 'FIXED_PYTHON'
    $script:state.pathOrdinal = 0
    $script:state.leafClass = 'NOT_OBSERVED'
    $script:state.sourceClass = 'NOT_OBSERVED'
    Assert-LeanCondition (Test-LeanCacheProfile $env:ImageOS $env:ImageVersion $env:RUNNER_TOOL_CACHE) 'STOCK_PROFILE'
    # Exact published image cache; no setup action or download branch, and no ambient fallback.
    $rows = @(
        @('C:\', 'DIRECTORY'),
        @('C:\hostedtoolcache', 'DIRECTORY'),
        @('C:\hostedtoolcache\windows', 'DIRECTORY'),
        @('C:\hostedtoolcache\windows\Python', 'DIRECTORY'),
        @('C:\hostedtoolcache\windows\Python\3.13.17', 'DIRECTORY'),
        @('C:\hostedtoolcache\windows\Python\3.13.17\x64', 'DIRECTORY'),
        @('C:\hostedtoolcache\windows\Python\3.13.17\x64.complete', 'COMPLETE'),
        @('C:\hostedtoolcache\windows\Python\3.13.17\x64\python.exe', 'EXECUTABLE')
    )
    $marks = [Collections.Generic.List[object]]::new(8)
    foreach ($row in $rows) {
        $script:state.pathOrdinal++
        $marks.Add((Get-LeanStockMark $row[0] $row[1]))
    }
    return ,$marks.ToArray()
}

function Get-LeanGitStock {
    $script:state.pathRole = 'FIXED_GIT'
    $script:state.pathOrdinal = 0
    $script:state.leafClass = 'NOT_OBSERVED'
    $script:state.sourceClass = 'NOT_OBSERVED'
    Assert-LeanCondition (Test-LeanCacheProfile $env:ImageOS $env:ImageVersion $env:RUNNER_TOOL_CACHE) 'STOCK_PROFILE'
    # Exact same-image checkout Git path already observed on the existing hosted build route.
    $rows = @(
        @('C:\', 'DIRECTORY'),
        @('C:\Program Files', 'DIRECTORY'),
        @('C:\Program Files\Git', 'DIRECTORY'),
        @('C:\Program Files\Git\bin', 'DIRECTORY'),
        @('C:\Program Files\Git\bin\git.exe', 'GIT_EXECUTABLE')
    )
    $marks = [Collections.Generic.List[object]]::new(5)
    foreach ($row in $rows) {
        $script:state.pathOrdinal++
        $marks.Add((Get-LeanStockMark $row[0] $row[1]))
    }
    return ,$marks.ToArray()
}

function Test-LeanGitVersion($Value) {
    return ((Test-LeanExact $Value ('git version 2.56.1.windows.2' + [char]10)) -or
        (Test-LeanExact $Value ('git version 2.56.1.windows.2' + [char]13 + [char]10)))
}

function Test-LeanStockRepeat($Before, $After, [int]$ExpectedCount = 8) {
    if ($ExpectedCount -notin @(5, 8) -or $Before.Count -ne $ExpectedCount -or $After.Count -ne $ExpectedCount) {
        return $false
    }
    for ($i = 0; $i -lt $ExpectedCount; $i++) {
        foreach ($key in @('created', 'modified', 'attributes', 'bytes')) {
            if ($Before[$i][$key] -ne $After[$i][$key]) { return $false }
        }
        foreach ($key in @('owner', 'acl')) {
            if (!(Test-LeanExact $Before[$i][$key] $After[$i][$key])) { return $false }
        }
    }
    return $true
}

function Test-LeanAuthorityControl {
    $script:state.reason = 'PROFILE_CONTROL'
    $good = @('win25-vs2026', '20261213.340.1', 'C:\hostedtoolcache\windows')
    Assert-LeanCondition (Test-LeanCacheProfile @good) 'PROFILE_CONTROL'
    foreach ($changed in @(
        @(0, 'win25'), @(0, 'WIN25-VS2026'), @(1, '20261213.340.2'), @(1, 20261213),
        @(2, 'D:\hostedtoolcache\windows'), @(2, 'C:\hostedtoolcache\Windows'), @(2, $null)
    )) {
        $v = @($good[0], $good[1], $good[2]); $v[$changed[0]] = $changed[1]
        Assert-LeanCondition (!(Test-LeanCacheProfile @v)) 'PROFILE_CONTROL'
    }
    foreach ($row in @(
        @('python.exe', 'python', 'ORDINAL_EXACT'), @('python.EXE', 'python', 'EXTENSION_UPPERCASE_EXACT'),
        @('PYTHON.EXE', 'python', 'OTHER'), @('python.Exe', 'python', 'OTHER'),
        @('python', 'python', 'OTHER'), @($null, 'python', 'OTHER'),
        @('git.exe', 'git', 'ORDINAL_EXACT'), @('git.EXE', 'git', 'EXTENSION_UPPERCASE_EXACT'),
        @('Git.exe', 'git', 'OTHER'), @('git.exe', 'python', 'OTHER')
    )) {
        Assert-LeanCondition (Test-LeanExact (Get-LeanLeafClass $row[0] $row[1]) $row[2]) 'LEAF_CONTROL'
    }
    foreach ($row in @(
        @('S-1-5-18', 'SYSTEM'), @('S-1-5-32-544', 'ADMIN'),
        @('S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464', 'INSTALLER'),
        @('s-1-5-18', 'OTHER'), @('S-1-5-32-545', 'OTHER'), @('S-1-5-18 ', 'OTHER'), @($null, 'OTHER')
    )) {
        Assert-LeanCondition (Test-LeanExact (Get-LeanStockOwner $row[0]) $row[1]) 'OWNER_CONTROL'
    }
    $before = @(); $after = @()
    for ($i = 0; $i -lt 8; $i++) {
        $before += [ordered]@{created = 1L; modified = 2L; attributes = 0; bytes = -1L; owner = 'SYSTEM'; acl = 'x'}
        $after += [ordered]@{created = 1L; modified = 2L; attributes = 0; bytes = -1L; owner = 'SYSTEM'; acl = 'x'}
    }
    Assert-LeanCondition (Test-LeanStockRepeat $before $after) 'REPEAT_CONTROL'
    foreach ($key in @('created', 'modified', 'attributes', 'bytes', 'owner', 'acl')) {
        $old = $after[7][$key]
        $after[7][$key] = if ($old -is [string]) { 'changed' } else { $old + 1 }
        Assert-LeanCondition (!(Test-LeanStockRepeat $before $after)) 'REPEAT_CONTROL'
        $after[7][$key] = $old
    }
    Assert-LeanCondition (!(Test-LeanStockRepeat $before $after[0..6])) 'REPEAT_CONTROL'
    # Closed typed observations only; never choose one entry of an ambient array.
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass $null) 'NULL') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass 'x') 'STRING') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass @()) 'ARRAY_EMPTY') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass @('x')) 'ARRAY_ONE') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass @('x', 'y')) 'ARRAY_TWO_TO_EIGHT') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass @(1..9)) 'ARRAY_OVER_EIGHT') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanExact (Get-LeanSourceClass 4) 'OTHER') 'SOURCE_CONTROL'
    Assert-LeanCondition (Test-LeanGitVersion ('git version 2.56.1.windows.2' + [char]10)) 'GIT_VERSION_CONTROL'
    Assert-LeanCondition (Test-LeanGitVersion ('git version 2.56.1.windows.2' + [char]13 + [char]10)) 'GIT_VERSION_CONTROL'
    foreach ($value in @('git version 2.56.1.windows.2', ('git version 2.56.1.windows.1' + [char]10),
            ('Git version 2.56.1.windows.2' + [char]10), ('git version 2.56.1.windows.2' + [char]10 + [char]10),
            ('git version 2.56.1.windows.2 ' + [char]10), $null)) {
        Assert-LeanCondition (!(Test-LeanGitVersion $value)) 'GIT_VERSION_CONTROL'
    }
    Assert-LeanCondition (Test-LeanStockRepeat $before[0..4] $after[0..4] 5) 'GIT_REPEAT_CONTROL'
    Assert-LeanCondition (!(Test-LeanStockRepeat $before[0..4] $after[0..3] 5)) 'GIT_REPEAT_CONTROL'
    Assert-LeanCondition (!(Test-LeanStockRepeat $before[0..4] $after[0..4] 4)) 'GIT_REPEAT_CONTROL'
    Write-Output 'ZIP_LEAN_AUTHORITY_PURE_R1A PASS profile=8 leaf=10 owner=7 repeat=8 stock=NO native=NO raw=NO'
    Write-Output 'ZIP_LEAN_FIXED_GIT_PURE_R1D PASS sourceClass=7 gitVersion=8 gitRepeat=3 stock=NO native=NO raw=NO'
}

function Invoke-LeanChild([string]$Program, [string[]]$Argument, [int]$OutputCap) {
    Assert-LeanCondition (!$script:state.unknown -and $script:state.attempts -lt 45 -and
        $Argument.Count -gt 0 -and $Argument.Count -le 24 -and
        $OutputCap -in @(131072, 6291456)) 'CHILD_PRECHECK'
    $slot = [ordered]@{
        process = $null; start = $null; capture = [Collections.Generic.List[object]]::new(2)
        watch = [Diagnostics.Stopwatch]::StartNew()
        attempted = $false; signaled = $false; exitKnown = $false
        code = -1; processClosed = $false; knownClose = $false
    }
    $script:state.children.Add($slot)
    $script:state.unknown = $true
    $script:state.reason = 'CHILD_SETUP'
    foreach ($cap in @($OutputCap, 131072)) {
        $slot.capture.Add([ordered]@{
            reader = $null; stream = $null; task = $null
            buffer = [byte[]]::new($cap + 1); used = 0; returned = -1; eof = $false; closed = $false
        })
    }
    Assert-LeanDeadline $slot.watch
    $slot.start = [Diagnostics.ProcessStartInfo]::new()
    $start = $slot.start
    $start.FileName = $Program
    $start.WorkingDirectory = $script:checkout
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.Environment.Clear()
    foreach ($key in $script:childEnvironment.Keys) {
        $start.Environment.Add($key, $script:childEnvironment[$key])
    }
    Assert-LeanCondition ($start.Environment.Count -eq $script:childEnvironment.Count) 'CHILD_ENV'
    foreach ($arg in $Argument) {
        Assert-LeanCondition ($arg -is [string] -and $arg.Length -le 512 -and
            !$arg.Contains([char]0)) 'CHILD_ARGUMENT'
        $start.ArgumentList.Add($arg)
    }
    Assert-LeanCondition ($start.ArgumentList.Count -eq $Argument.Count) 'CHILD_ARGUMENT'
    for ($i = 0; $i -lt $Argument.Count; $i++) {
        Assert-LeanCondition (Test-LeanExact $start.ArgumentList[$i] $Argument[$i]) 'CHILD_ARGUMENT'
    }
    Assert-LeanDeadline $slot.watch
    $slot.process = [Diagnostics.Process]::new()
    $proc = $slot.process
    $proc.StartInfo = $start
    Assert-LeanDeadline $slot.watch
    $script:state.reason = 'CHILD_START'
    $slot.attempted = $true
    $script:state.attempts++
    Assert-LeanCondition ($proc.Start()) 'CHILD_START'
    Assert-LeanDeadline $slot.watch
    $script:state.reason = 'CHILD_READER'
    $slot.capture[0].reader = $proc.StandardOutput
    Assert-LeanDeadline $slot.watch
    $slot.capture[1].reader = $proc.StandardError
    Assert-LeanDeadline $slot.watch
    Assert-LeanCondition ($null -ne $slot.capture[0].reader -and $null -ne $slot.capture[1].reader -and
        ![Object]::ReferenceEquals($slot.capture[0].reader, $slot.capture[1].reader)) 'CHILD_READER'
    foreach ($cell in $slot.capture) {
        Assert-LeanDeadline $slot.watch
        $cell.stream = $cell.reader.BaseStream
        Assert-LeanDeadline $slot.watch
        Assert-LeanCondition ($null -ne $cell.stream) 'CHILD_STREAM'
    }
    Assert-LeanCondition (![Object]::ReferenceEquals($slot.capture[0].stream, $slot.capture[1].stream)) 'CHILD_STREAM'
    $script:state.reason = 'CHILD_READ'
    foreach ($cell in $slot.capture) {
        Assert-LeanDeadline $slot.watch
        $cell.task = $cell.stream.ReadAsync($cell.buffer, 0, $cell.buffer.Length)
        Assert-LeanDeadline $slot.watch
    }
    while ($true) {
        Assert-LeanDeadline $slot.watch
        foreach ($cell in $slot.capture) {
            Assert-LeanDeadline $slot.watch
            if ($cell.eof -or !$cell.task.IsCompleted) { continue }
            # Retain exact returned count and pre-owned bounded bytes before the post-call clock.
            $cell.returned = $cell.task.GetAwaiter().GetResult()
            Assert-LeanCondition ($cell.returned -is [int] -and $cell.returned -ge 0 -and
                $cell.returned -le ($cell.buffer.Length - $cell.used)) 'CHILD_READ'
            $cell.used += $cell.returned
            Assert-LeanDeadline $slot.watch
            Assert-LeanCondition ($cell.used -lt $cell.buffer.Length) 'CHILD_OUTPUT_CAP'
            if ($cell.returned -eq 0) { $cell.eof = $true; continue }
            $cell.task = $cell.stream.ReadAsync($cell.buffer, $cell.used, $cell.buffer.Length - $cell.used)
            Assert-LeanDeadline $slot.watch
        }
        Assert-LeanDeadline $slot.watch
        if ($slot.capture[0].eof -and $slot.capture[1].eof -and $proc.HasExited) { break }
        [Threading.Thread]::Sleep(10)
    }
    Assert-LeanDeadline $slot.watch
    $script:state.reason = 'CHILD_WAIT'
    $slot.signaled = $proc.WaitForExit(0)
    Assert-LeanDeadline $slot.watch
    Assert-LeanCondition ($slot.signaled -and $slot.capture[0].eof -and $slot.capture[1].eof) 'CHILD_WAIT'
    $slot.code = $proc.ExitCode
    $slot.exitKnown = $true
    Assert-LeanDeadline $slot.watch
    $script:state.reason = 'CHILD_RETIRE'
    foreach ($cell in $slot.capture) {
        Assert-LeanDeadline $slot.watch
        $cell.reader.Dispose()
        $cell.closed = $true
        Assert-LeanDeadline $slot.watch
    }
    $proc.Dispose()
    $slot.processClosed = $true
    Assert-LeanDeadline $slot.watch
    Assert-LeanCondition ($slot.signaled -and $slot.exitKnown -and $slot.processClosed -and
        $slot.capture[0].closed -and $slot.capture[1].closed) 'CHILD_RETIRE'
    $slot.knownClose = $true
    $script:state.knownClose++
    $script:state.unknown = $false
    $script:state.lastExit = $slot.code
    $script:state.lastOut = $slot.capture[0].used
    $script:state.lastError = $slot.capture[1].used
    $script:state.reason = 'CHILD_NONZERO'
    if ($slot.code -eq 79) {
        $script:state.unknown = $true
        $script:state.reason = 'CHILD_UNKNOWN'
    } elseif ($slot.code -eq 78 -and (Test-LeanExact $Program $script:python) -and $slot.capture[1].used -le 128) {
        $text = [Text.UTF8Encoding]::new($false, $true).GetString(
            $slot.capture[1].buffer, 0, $slot.capture[1].used)
        $allowed = @(
            'ALLOCATION_UNIT', 'ARCHIVE_EMPTY', 'ARCHIVE_PRE_POST', 'ARCHIVE_STAGE_FINAL',
            'ARGS', 'CANONICAL_FILE', 'CANONICAL_PATH', 'CASE',
            'CASE_COUNTS', 'CASE_ROSTER', 'DEDUP_GROUP', 'DEDUP_PATH',
            'EXPECTED_DIRECTORY', 'EXPECTED_FILE', 'EXPECTED_PATHS', 'EXTRACT_WRAPPER',
            'EXTRACT_WRAPPER_FINAL', 'FILE_ADMISSION', 'FIXED_VOLUME', 'FIXTURE_BODY',
            'FRESH_STAGE', 'HOSTED_PROFILE', 'HOSTED_SOURCE_ROOT', 'HOST_CONTROL',
            'HOST_DONOR_PIN', 'HOST_DONOR_REPEAT', 'HOST_DONOR_ROSTER', 'HOST_FINAL_ROSTER',
            'HOST_FIXTURE_PIN', 'HOST_MANIFEST_CRLF', 'HOST_MANIFEST_INVERSE', 'HOST_RUN',
            'HOST_STAGED_FIXTURE', 'HOST_STAGED_MANIFEST', 'HOST_STAGE_ROSTER', 'JSON_DUPLICATE',
            'LEAF', 'MANIFEST_PIN', 'MISSING_PATH', 'MIXED_GROUP',
            'MIXED_PATH', 'MODE_ROSTER', 'OWN_SOURCE_DONOR', 'PLAIN_DIRECTORY',
            'PRIVATE_FREE_RESERVE', 'RECEIPT_SHA', 'RELATIVE', 'RELATIVE_PARTS',
            'SMALL_GROUP', 'SMALL_PATH', 'SOURCE_FINAL', 'SOURCE_PRE_POST',
            'STAGE_ARGUMENT', 'STAGE_RECEIPT', 'STAGE_ROSTER', 'TREE_WIRE',
            'UNEXPECTED_PATH', 'VOLUME_GEOMETRY', 'WINDOWS_PRIVATE_VOLUME', 'WRITE_CAP')
        if ($text -cmatch '\AZIP_WORKLOAD HOLD ([A-Z_]{1,48})\r?\n\z') {
            foreach ($candidate in $allowed) {
                if (Test-LeanExact $candidate $Matches[1]) { $script:state.reason = $candidate }
            }
        }
    }
    Assert-LeanCondition ($slot.code -eq 0) $script:state.reason
    return $slot
}

function Complete-LeanChild($Slot) {
    Assert-LeanCondition (!$script:state.unknown -and $Slot.knownClose -and $Slot.code -eq 0) 'CHILD_BUFFER'
    foreach ($cell in $Slot.capture) {
        [Array]::Clear($cell.buffer)
        $cell.buffer = $null
        $cell.reader = $null
        $cell.stream = $null
        $cell.task = $null
    }
    $Slot.process = $null
    $Slot.start = $null
}

function Invoke-LeanReceipt([string[]]$Argument, [int]$OutputCap = 131072) {
    $slot = Invoke-LeanChild -Program $script:python -Argument $Argument -OutputCap $OutputCap
    $script:state.reason = 'RECEIPT_SHAPE'
    Assert-LeanCondition ($slot.capture[1].used -eq 0) 'RECEIPT_STDERR'
    $body = [Text.UTF8Encoding]::new($false, $true).GetString(
        $slot.capture[0].buffer, 0, $slot.capture[0].used)
    Assert-LeanCondition ($body.StartsWith('{', [StringComparison]::Ordinal) -and
        $body.EndsWith([string][char]10, [StringComparison]::Ordinal) -and
        !$body.Contains([char]0) -and @($body.Split([char]10)).Count -eq 2) 'RECEIPT_SHAPE'
    $value = ConvertFrom-Json -InputObject $body -AsHashtable -Depth 100
    Complete-LeanChild $slot
    return $value
}

function Invoke-LeanVersionCheck {
    $versionProgram = 'import sys,struct; ' +
        'ok=(sys.implementation.name=="cpython" and tuple(sys.version_info[:3])==(3,13,17) ' +
        'and sys.version_info.releaselevel=="final" and sys.version_info.serial==0 and struct.calcsize("P")==8 ' +
        'and sys.flags.isolated==1 and sys.dont_write_bytecode ' +
        'and sys.executable==r"C:\hostedtoolcache\windows\Python\3.13.17\x64\python.exe"); ' +
        'sys.exit(78) if not ok else sys.stdout.buffer.write(b"ZIP_LEAN_FIXED_PYTHON_R1A PASS\n")'
    $slot = Invoke-LeanChild -Program $script:python -Argument @('-I', '-B', '-c', $versionProgram) -OutputCap 131072
    $script:state.reason = 'STOCK_VERSION_RECEIPT'
    $value = [Text.UTF8Encoding]::new($false, $true).GetString($slot.capture[0].buffer, 0, $slot.capture[0].used)
    Assert-LeanCondition ($slot.capture[1].used -eq 0 -and
        (Test-LeanExact $value ('ZIP_LEAN_FIXED_PYTHON_R1A PASS' + [char]10))) 'STOCK_VERSION_RECEIPT'
    Complete-LeanChild $slot
}

function Invoke-LeanGitVersionCheck {
    $slot = Invoke-LeanChild -Program $script:git -Argument @('--version') -OutputCap 131072
    $script:state.reason = 'GIT_VERSION_RECEIPT'
    $value = [Text.UTF8Encoding]::new($false, $true).GetString($slot.capture[0].buffer, 0, $slot.capture[0].used)
    Assert-LeanCondition ($slot.capture[1].used -eq 0 -and (Test-LeanGitVersion $value)) 'GIT_VERSION_RECEIPT'
    Complete-LeanChild $slot
}

function Get-LeanBuildReceipt {
    $value = Invoke-LeanReceipt -OutputCap 6291456 -Argument @(
        '-E', '-s', '-B', '-m', 'tools.native_build_receipt', 'validate-execution',
        '--configuration', 'Release', '--target', 'flitzzip_cli', '--artifact', 'build/Release/flitzzip_cli.exe')
    Assert-LeanCondition ((Test-LeanExact $value.recipe.configuration 'Release') -and
        (Test-LeanExact $value.recipe.FLITZZIP_ENABLE_HIP 'OFF') -and
        (Test-LeanExact $value.receipt.status 'successful') -and
        $value.receipt_sha256 -cmatch '\A[0-9a-f]{64}\z' -and
        $value.inputs_sha256 -cmatch '\A[0-9a-f]{64}\z' -and $value.executables.Count -eq 1) 'BUILD_RECEIPT'
    $app = $value.executables[0]
    Assert-LeanCondition ((Test-LeanExact $app.target 'flitzzip_cli') -and
        (Test-LeanExact $app.path 'build/Release/flitzzip_cli.exe') -and
        $app.sha256 -cmatch '\A[0-9a-f]{64}\z') 'BUILD_EXECUTABLE'
    return [ordered]@{receipt = $value.receipt_sha256; inputs = $value.inputs_sha256; executable = $app.sha256}
}

function Assert-LeanSource($Source, $Case) {
    Assert-LeanCondition ($Source.Count -eq 6 -and $Source.files -eq $Case[1] -and
        $Source.directories -eq $Case[2] -and $Source.bytes -eq $Case[3] -and
        $Source.wireBytes -eq $Case[4] -and $Source.wireSha256 -cmatch '\A[0-9a-f]{64}\z' -and
        $Source.sameViewMarkSha256 -cmatch '\A[0-9a-f]{64}\z') 'SOURCE_SHAPE'
}

function Assert-LeanStage($Value, [string]$Mode, [string]$Name, [string[]]$Entry, $Source, $Case) {
    Assert-LeanCondition ((Test-LeanExact $Value.state $Mode) -and (Test-LeanExact $Value.stage $Name) -and
        (Test-LeanExact ($Value.stageEntries -join '|') ($Entry -join '|'))) 'STAGE_SHAPE'
    Assert-LeanSource $Value.source $Case
    foreach ($key in @('files', 'directories', 'bytes', 'wireBytes')) {
        Assert-LeanCondition ($Source[$key] -eq $Value.source[$key]) 'SOURCE_REPEAT'
    }
    foreach ($key in @('wireSha256', 'sameViewMarkSha256')) {
        Assert-LeanCondition (Test-LeanExact $Source[$key] $Value.source[$key]) 'SOURCE_REPEAT'
    }
}

function Invoke-LeanProduct([string[]]$Argument) {
    $slot = Invoke-LeanChild -Program $script:cli -Argument $Argument -OutputCap 131072
    Complete-LeanChild $slot
}

try {
    if (Test-LeanExact $Mode 'ProfileTest') { Test-LeanAuthorityControl; exit 0 }
    Assert-LeanCondition ((Test-LeanExact $env:GITHUB_ACTIONS 'true') -and
        (Test-LeanExact $env:GITHUB_REPOSITORY 'strmt7/FlitzZip') -and
        (Test-LeanExact $env:GITHUB_REPOSITORY_OWNER 'strmt7') -and (Test-LeanExact $env:GITHUB_ACTOR 'strmt7') -and
        (Test-LeanExact $env:GITHUB_TRIGGERING_ACTOR 'strmt7') -and
        (Test-LeanExact $env:GITHUB_EVENT_NAME 'push') -and (Test-LeanExact $env:GITHUB_REF 'refs/heads/main') -and
        (Test-LeanExact $env:GITHUB_RUN_ATTEMPT '1') -and $env:GITHUB_RUN_ID -cmatch '\A[1-9][0-9]{0,19}\z' -and
        (Test-LeanExact $env:GITHUB_WORKSPACE 'D:\a\FlitzZip\FlitzZip') -and
        (Test-LeanExact $env:RUNNER_TEMP 'D:\a\_temp') -and
        (Test-LeanExact $env:FLITZZIP_CONFIGURATION 'Release') -and $IsWindows -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq 'X64' -and
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -eq 'X64') 'HOST_PROFILE'
    $script:checkout = $env:GITHUB_WORKSPACE
    Assert-LeanCondition ((Test-LeanExact (Get-Location).Path $script:checkout) -and
        (Test-LeanExact $PSScriptRoot ($script:checkout + '\tools\ci'))) 'HOST_CHECKOUT'
    $drive = [IO.DriveInfo]::new('D:\')
    Assert-LeanCondition ($drive.IsReady -and $drive.DriveType -eq [IO.DriveType]::Fixed -and
        (Test-LeanExact $drive.DriveFormat 'NTFS') -and $drive.AvailableFreeSpace -ge 3221225472L) 'CAPACITY'
    $script:arena = $env:RUNNER_TEMP + '\flitzzip-lean-' + $env:GITHUB_RUN_ID + '-1'
    if (Test-LeanExact $Mode 'PreBuild') {
        Write-LeanDefaultPythonObservation
        Write-LeanDefaultGitObservation
    }
    else { Assert-LeanCondition (Test-LeanExact $env:FLITZZIP_LEAN_AUTHORITY 'success') 'AUTHORITY_RECEIPT' }
    $script:python = 'C:\hostedtoolcache\windows\Python\3.13.17\x64\python.exe'
    $script:git = 'C:\Program Files\Git\bin\git.exe'
    $stockBefore = Get-LeanPythonStock
    $gitBefore = Get-LeanGitStock
    if (Test-LeanExact $Mode 'PreBuild') {
        $script:state.pathRole = 'FIXED_PYTHON'
        $script:state.pathOrdinal = 8
        $script:state.leafClass = 'ORDINAL_EXACT'
        $script:state.childLimit = 30000L
        $script:childEnvironment = [ordered]@{
            SystemRoot = 'C:\Windows'; WINDIR = 'C:\Windows'; SystemDrive = 'C:'
            PATH = ([IO.Path]::GetDirectoryName($script:python) + ';' + [IO.Path]::GetDirectoryName($script:git) +
                ';C:\Windows\System32;C:\Windows')
            GIT_CONFIG_NOSYSTEM = '1'; GIT_CONFIG_GLOBAL = 'NUL'; GIT_TERMINAL_PROMPT = '0'; GIT_OPTIONAL_LOCKS = '0'
        }
        Invoke-LeanVersionCheck
        $stockAfter = Get-LeanPythonStock
        Assert-LeanCondition (Test-LeanStockRepeat $stockBefore $stockAfter) 'STOCK_REPEAT'
        $script:state.pathRole = 'FIXED_GIT'
        $script:state.pathOrdinal = 5
        $script:state.leafClass = 'ORDINAL_EXACT'
        Invoke-LeanGitVersionCheck
        $gitAfter = Get-LeanGitStock
        Assert-LeanCondition ((Test-LeanStockRepeat $gitBefore $gitAfter 5) -and $script:state.attempts -eq 2 -and
            $script:state.knownClose -eq 2 -and !$script:state.unknown) 'GIT_STOCK_REPEAT'
        Write-Output ('ZIP_LEAN_AUTHORITY_R1D PASS pythonRoles=8 gitRoles=5 python=3.13.17 git=2.56.1.windows.2 ' +
            'arch=X64 children=2 knownClose=2 defaultExecution=NO networkSetup=NO ' +
            'physicalIdentity=UNASSESSED effectiveACL=UNASSESSED raw=NO')
        exit 0
    }
    $script:state.pathRole = 'NONE'
    $script:childEnvironment = [ordered]@{
        SystemRoot = 'C:\Windows'; WINDIR = 'C:\Windows'; SystemDrive = 'C:'
        PATH = ([IO.Path]::GetDirectoryName($script:python) + ';' + [IO.Path]::GetDirectoryName($script:git) +
            ';C:\Windows\System32;C:\Windows')
        TEMP = $script:arena; TMP = $script:arena
        GIT_CONFIG_NOSYSTEM = '1'; GIT_CONFIG_GLOBAL = 'NUL'; GIT_TERMINAL_PROMPT = '0'; GIT_OPTIONAL_LOCKS = '0'
        GITHUB_ACTIONS = 'true'; GITHUB_REPOSITORY = 'strmt7/FlitzZip'; GITHUB_REPOSITORY_OWNER = 'strmt7'
        GITHUB_ACTOR = 'strmt7'; GITHUB_TRIGGERING_ACTOR = 'strmt7'; GITHUB_EVENT_NAME = 'push'
        GITHUB_REF = 'refs/heads/main'; GITHUB_RUN_ATTEMPT = '1'; GITHUB_RUN_ID = $env:GITHUB_RUN_ID
        GITHUB_WORKSPACE = $script:checkout; RUNNER_TEMP = 'D:\a\_temp'
        FLITZZIP_LEAN_FIXTURE_SHA = $script:fixtureStrong
    }
    $script:state.phase = 'STAGE'
    $trackedFixture = $script:checkout + '\tools\ci\flitzzip_lean_real_workload_fixture.py'
    $staged = Invoke-LeanReceipt -Argument @('-I', '-B', $trackedFixture, 'hosted-stage')
    Assert-LeanCondition ((Test-LeanExact $staged.state 'HOSTED_STAGE_READY') -and $staged.files -eq 17 -and
        $staged.bytes -eq 248852 -and (Test-LeanExact $staged.fixtureSha256 $script:fixtureStrong) -and
        $staged.manifestPin.Count -eq 2 -and $staged.manifestPin[0] -eq 832079 -and
        (Test-LeanExact $staged.manifestPin[1] '4e0058af1ac8abab07efa24dda9039830d535b5174cf3f00b9138f182bebb783')) 'STAGE_PIN'
    $fixture = $script:arena + '\workload_fixture.py'
    $script:cli = $script:checkout + '\build\Release\flitzzip_cli.exe'
    $script:state.phase = 'BUILD_RECEIPT_PRE'
    $build = Get-LeanBuildReceipt
    $caseTable = @(
        @('empty_and_metadata', 4, 3, 0, 362),
        @('tiny_256', 256, 17, 8320, 22931),
        @('small_4096', 4096, 65, 8390656, 376501),
        @('duplicates_and_near_257', 257, 10, 1052672, 23760),
        @('mixed_structured_96', 96, 18, 8388608, 9142),
        @('exact_current_first_party_source_17', 17, 3, 248852, 2260)
    )
    $totalFiles = 0
    $totalDirectories = 0
    $totalBytes = 0L
    foreach ($case in $caseTable) {
        $script:state.ordinal++
        $label = $case[0]
        $script:state.phase = 'GENERATE'
        $generated = Invoke-LeanReceipt -Argument @('-I', '-B', $fixture, 'generate', $label)
        Assert-LeanCondition ((Test-LeanExact $generated.state 'FIXTURE_GENERATED') -and
            $generated.stage -cmatch ('\Acase-' + [regex]::Escape($label) + '-[a-z0-9_]{8}\z') -and
            $generated.receiptSha256 -cmatch '\A[0-9a-f]{64}\z') 'FIXTURE_GENERATED'
        Assert-LeanSource $generated.source $case
        $base = @('-I', '-B', $fixture)
        $suffix = @($label, $generated.stage, $generated.receiptSha256)
        $dir = $script:arena + '\' + $generated.stage
        $source = $dir + '\source'
        $archive = $dir + '\archive.flzip'
        $extract = $dir + '\extract'
        $script:state.phase = 'SOURCE_VERIFY'
        $before = Invoke-LeanReceipt -Argument ($base + 'verify-source' + $suffix)
        Assert-LeanStage $before 'verify-source' $generated.stage @('receipt.json', 'source') $generated.source $case
        $script:state.phase = 'COMPRESS'
        Invoke-LeanProduct @('compress', '--format', 'flzip', '--force-cpu', '--compression-level', '5',
            '--workers', '2', '--inflight', '2', '--verify-after-write', '--output', $archive, '--', $source)
        $script:state.phase = 'ARCHIVE_CHECK'
        $checked = Invoke-LeanReceipt -Argument ($base + 'check-archive' + $suffix)
        $archiveEntries = @('archive.flzip', 'receipt.json', 'source')
        Assert-LeanStage $checked 'check-archive' $generated.stage $archiveEntries $generated.source $case
        Assert-LeanCondition ($checked.archive.Count -eq 4 -and $checked.archive[0] -gt 0 -and
            $checked.archive[0] -le 134217728L -and $checked.archive[1] -cmatch '\A[0-9a-f]{64}\z' -and
            $checked.archive[2] -cmatch '\A[0-9a-f]{40}\z' -and
            $checked.archive[3] -cmatch '\A[0-9a-f]{64}\z') 'ARCHIVE_SCHEMA'
        $digest = $checked.archive[1]
        $script:state.phase = 'VERIFY'
        Invoke-LeanProduct @('verify', '--force-cpu', '--workers', '2', '--inflight', '2',
            '--sha256', '--expect-sha256', $digest, '--', $archive)
        $script:state.phase = 'EXTRACT'
        Invoke-LeanProduct @('extract', '--force-cpu', '--workers', '2', '--inflight', '2',
            '--validate-before-publish', '--expect-sha256', $digest, '--output', $extract, '--', $archive)
        $script:state.phase = 'EXTRACT_VERIFY'
        $after = Invoke-LeanReceipt -Argument ($base + 'verify-extract' + $suffix + $digest)
        $extractEntries = @('archive.flzip', 'extract', 'receipt.json', 'source')
        Assert-LeanStage $after 'verify-extract' $generated.stage $extractEntries $generated.source $case
        Assert-LeanSource $after.extract $case
        Assert-LeanCondition ((Test-LeanExact ($after.archive -join '|') ($checked.archive -join '|')) -and
            (Test-LeanExact $after.extract.wireSha256 $generated.source.wireSha256)) 'EXTRACT_MISMATCH'
        if ($script:state.ordinal -eq 6) {
            $repeat = $after.hostSourceRepeat
            Assert-LeanCondition ((Test-LeanExact $repeat.state 'HOSTED_SOURCE_REPEAT') -and $repeat.files -eq 17 -and
                $repeat.bytes -eq 248852 -and (Test-LeanExact $repeat.fixtureSha256 $script:fixtureStrong) -and
                (Test-LeanExact ($repeat.manifestPin -join '|') ($staged.manifestPin -join '|'))) 'HOST_SOURCE_REPEAT'
        }
        $totalFiles += $case[1]
        $totalDirectories += $case[2]
        $totalBytes += $case[3]
        $script:state.completed++
        Write-Output ("ZIP_LEAN_CASE_R1 ordinal={0} files={1} dirs={2} bytes={3} archiveBytes={4} verified=YES forceCPU=YES" -f
            $script:state.ordinal, $case[1], $case[2], $case[3], $checked.archive[0])
    }
    $script:state.phase = 'BUILD_RECEIPT_POST'
    $finalBuild = Get-LeanBuildReceipt
    $stockAfter = Get-LeanPythonStock
    Assert-LeanCondition (Test-LeanStockRepeat $stockBefore $stockAfter) 'STOCK_REPEAT'
    $gitAfter = Get-LeanGitStock
    Assert-LeanCondition (Test-LeanStockRepeat $gitBefore $gitAfter 5) 'GIT_STOCK_REPEAT'
    $script:state.pathRole = 'NONE'
    Assert-LeanCondition ((Test-LeanExact $finalBuild.receipt $build.receipt) -and
        (Test-LeanExact $finalBuild.inputs $build.inputs) -and
        (Test-LeanExact $finalBuild.executable $build.executable) -and
        $totalFiles -eq 4726 -and $totalDirectories -eq 116 -and $totalBytes -eq 18089108L -and
        $script:state.completed -eq 6 -and $script:state.attempts -eq 45 -and $script:state.knownClose -eq 45 -and
        !$script:state.unknown) 'TERMINAL_RECEIPT'
    Write-Output ('ZIP_LEAN_WORKLOAD_R1 PASS cases=6 files=4726 dirs=116 bytes=18089108 ' +
        'caseChildren=42 stageChildren=1 receiptChildren=2 knownClose=45 sourceDonors=17 cpu=FORCED gpu=NO ' +
        'timing=NO package=NO upload=NO user=NO physicalIdentity=UNASSESSED')
    exit 0
} catch {
    $status = if ($script:state.unknown) { 'UNKNOWN' } else { 'HOLD' }
    if (Test-LeanExact $script:state.phase 'AUTHORITY') {
        Write-Output (('ZIP_LEAN_AUTHORITY_R1A status={0} mode={1} reason={2} pathRole={3} pathOrdinal={4} ' +
                'leaf={5} raw=NO sourceClass={6}') -f $status, $Mode, $script:state.reason, $script:state.pathRole,
            $script:state.pathOrdinal, $script:state.leafClass, $script:state.sourceClass)
    }
    $code = if ($script:state.unknown) { 79 } else { 78 }
    Write-Output (("{0} phase={1} reason={2} ordinal={3} attempts={4} knownClose={5} completed={6} " +
        'lastKnownExit={7} lastOutBytes={8} lastErrBytes={9} retain=YES gpu=NO package=NO raw=NO') -f
        ('ZIP_LEAN_WORKLOAD_R1 ' + $status), $script:state.phase, $script:state.reason, $script:state.ordinal,
        $script:state.attempts, $script:state.knownClose, $script:state.completed,
        $script:state.lastExit, $script:state.lastOut, $script:state.lastError)
    exit $code
}
