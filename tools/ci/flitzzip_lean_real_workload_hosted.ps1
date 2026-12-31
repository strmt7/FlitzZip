# Original private Release CPU workload consumer. Fresh R1 source continuity.
# Existing hosted build receipt and original fixtures only; no package or timing.
param([ValidateSet('Run', 'PreBuild', 'ProfileTest', 'T2', 'T2ProfileTest', 'Study', 'StudyProfileTest', 'Compact17', 'Compact17ProfileTest')][string]$Mode = 'Run')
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
    stageLimit = 600000L; attemptLimit = 45; t2Phase = 0
    studyDocument = $null; studyStages = $null; studyBaseline = $null; studyCompleted = 0
    compactDocument = $null; compactFile = $null; compactBody = $null; compactErr = $null; compactExpected = $null
    compactReadKnown = 0; compactReadBytes = 0L; compactReadCalls = 0L
}
$script:fixtureStrong = '168609daf2b5198437a7faaba8a6fbb1dcb622c434091ac5bf22225ac8975d7e'
$script:t2Enabled = $false
$script:t2Parent = '0000000000000000000000000000000000000000'
$script:studyEnabled = $false
$script:studyParent = '0000000000000000000000000000000000000000'
$script:compactEnabled = $false
$script:compactParent = '0000000000000000000000000000000000000000'
$script:compactStrong = '3829341fd92924cbab214e95fb4444c21c808cc2776c6e58ee6144ffce1bc217'
$script:studyRepeatStrong = '0ff2a4536eca67eab2df30c42dcc2e3dba6a9a648cac54cbea30c6b9d28e362a'
$script:t2Strong = '5d2a9ca6d63a3d9120b5f3e4f082190d39db5c3a2ed8650a4e14237eee9c995b'
$script:t2Wire = '4a5a2bbfa59803af44fe153d014ffa9bc0ca8d12f6a5b0ae76eee4e2bcc0282e'
$script:t2Sizes = @(0, 1, 7, 31, 63, 255, 512, 1024, 2048, 4096)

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
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit -and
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

# The Windows HasExited property may observe an exit code before the process handle is signaled.
# Keep the already-owned process and both drained captures until the bounded signal observation succeeds.
function Read-LeanChildSignal($Slot) {
    Assert-LeanCondition ($Slot.capture.Count -eq 2 -and $Slot.capture[0].eof -is [bool] -and
        $Slot.capture[0].eof -and $Slot.capture[1].eof -is [bool] -and $Slot.capture[1].eof) 'CHILD_WAIT_STREAM'
    Assert-LeanCondition ($script:state.unknown -is [bool] -and $script:state.unknown -and
        $null -ne $Slot.process) 'CHILD_WAIT_OWNER'
    Assert-LeanDeadline $Slot.watch
    $script:state.reason = 'CHILD_WAIT'
    $Slot.signaled = $Slot.process.WaitForExit(0)
    Assert-LeanDeadline $Slot.watch
    Assert-LeanCondition ($Slot.signaled -is [bool]) 'CHILD_WAIT_TYPE'
    return $Slot.signaled
}

function Read-LeanChildExitCode($Slot) {
    Assert-LeanCondition ($Slot.signaled -is [bool] -and $Slot.signaled) 'CHILD_WAIT'
    Assert-LeanCondition ($Slot.capture.Count -eq 2 -and $Slot.capture[0].eof -is [bool] -and
        $Slot.capture[0].eof -and $Slot.capture[1].eof -is [bool] -and $Slot.capture[1].eof) 'CHILD_WAIT_STREAM'
    Assert-LeanCondition ($script:state.unknown -is [bool] -and $script:state.unknown -and
        $null -ne $Slot.process) 'CHILD_WAIT_OWNER'
    Assert-LeanDeadline $Slot.watch
    $script:state.reason = 'CHILD_EXIT_CODE'
    $Slot.code = $Slot.process.get_ExitCode()
    Assert-LeanDeadline $Slot.watch
    Assert-LeanCondition ($Slot.code -is [int]) 'CHILD_EXIT_CODE_TYPE'
    $Slot.exitKnown = $true
}

# These members are installed only on a private synthetic object in ProfileTest.
function Get-LeanWaitFixture($Row, $Watch, $Stage) {
    $observations = [Collections.Generic.List[object]]::new(3)
    $exitObservation = 'NONE'
    foreach ($value in $Row.observations) {
        if ($value -is [string] -and $value.StartsWith('exit:', [StringComparison]::Ordinal)) {
            Assert-LeanCondition (Test-LeanExact $exitObservation 'NONE') 'CHILD_WAIT_CONTROL'
            $exitObservation = $value
        } else {
            if ($value -is [long]) { $value = [int]$value }
            $observations.Add($value)
        }
    }
    $fake = [pscustomobject]@{
        observations = $observations; exitObservation = $exitObservation
        waits = 0; exitGets = 0; watch = $Watch; stage = $Stage; deadline = $Row.deadline
    }
    Add-Member -InputObject $fake -MemberType ScriptMethod -Name WaitForExit -Value {
        param($Milliseconds)
        if ($Milliseconds -isnot [int] -or $Milliseconds -ne 0) { throw 'FAKE_WAIT_ARGUMENT' }
        $this.waits++
        if ($this.waits -gt $this.observations.Count) { throw 'FAKE_WAIT_ROSTER' }
        $observed = $this.observations[$this.waits - 1]
        if ($observed -is [string] -and [StringComparer]::Ordinal.Equals($observed, 'wait:throw')) {
            throw 'FAKE_WAIT_THROW'
        }
        if ([StringComparer]::Ordinal.Equals($this.deadline, 'child equal after wait')) {
            $this.watch.ElapsedMilliseconds = 10L
        }
        if ([StringComparer]::Ordinal.Equals($this.deadline, 'stage equal after wait')) {
            $this.stage.ElapsedMilliseconds = 20L
        }
        if ($observed -is [array]) { return ,$observed }
        return $observed
    }
    Add-Member -InputObject $fake -MemberType ScriptMethod -Name get_ExitCode -Value {
        $this.exitGets++
        if ([StringComparer]::Ordinal.Equals($this.deadline, 'child equal after exit getter')) {
            $this.watch.ElapsedMilliseconds = 10L
        }
        if ([StringComparer]::Ordinal.Equals($this.deadline, 'stage equal after exit getter')) {
            $this.stage.ElapsedMilliseconds = 20L
        }
        switch -CaseSensitive ($this.exitObservation) {
            'exit:throw' { throw 'FAKE_EXIT_THROW' }
            'exit:null' { return $null }
            'exit:int32:0' { return [int]0 }
            'exit:int32:78' { return [int]78 }
            'exit:int32:79' { return [int]79 }
            'exit:int32:259' { return [int]259 }
            'exit:int64:0' { return [long]0 }
            'exit:bool:true' { return $true }
            'exit:string:0' { return '0' }
            default { throw 'FAKE_EXIT_ROSTER' }
        }
    }
    return $fake
}

function Test-LeanWaitValue($Actual, $Expected, [string]$Role) {
    if (Test-LeanExact $Expected 'unset') {
        if (Test-LeanExact $Role 'signal') { return ($Actual -is [bool] -and !$Actual) }
        return ($Actual -is [int] -and $Actual -eq -1)
    }
    if (Test-LeanExact $Expected 'int64:0') { return ($Actual -is [long] -and $Actual -eq 0L) }
    if (Test-LeanExact $Expected 'string:0') { return (Test-LeanExact $Actual '0') }
    if ($null -eq $Expected) { return ($null -eq $Actual) }
    if ($Expected -is [bool]) { return ($Actual -is [bool] -and $Actual -eq $Expected) }
    if ($Expected -is [int] -or $Expected -is [long]) { return ($Actual -is [int] -and $Actual -eq $Expected) }
    if ($Expected -is [array]) {
        return ($Actual -is [array] -and $Actual.Count -eq 2 -and $Expected.Count -eq 2 -and
            $Actual[0] -is [bool] -and $Actual[1] -is [bool] -and
            $Actual[0] -eq $Expected[0] -and $Actual[1] -eq $Expected[1])
    }
    return (Test-LeanExact $Actual $Expected)
}

function Invoke-LeanWaitFixtureClock($Fake) {
    switch -CaseSensitive ($Fake.deadline) {
        'stage equal before first' { $Fake.stage.ElapsedMilliseconds = 20L }
        'child equal before first' { $Fake.watch.ElapsedMilliseconds = 10L }
        'child equal before third' {
            if ($Fake.waits -eq 2) { $Fake.watch.ElapsedMilliseconds = 10L }
        }
        'stage equal before second' {
            if ($Fake.waits -eq 1) { $Fake.stage.ElapsedMilliseconds = 20L }
        }
    }
}

function Test-LeanChildWaitControl {
    $fixture = @'
[
  {
    "code": 0,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": true,
    "expected": "KNOWN_CODE",
    "name": "W01_IMMEDIATE_TRUE",
    "observations": [
      true,
      "exit:int32:0"
    ],
    "purpose": "True signal then exact Int32 0, no close in helper",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": 0,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": true,
    "expected": "KNOWN_CODE",
    "name": "W02_FALSE_TRUE",
    "observations": [
      false,
      true,
      "exit:int32:0"
    ],
    "purpose": "Pending same process then true, no exit getter on pending",
    "signaled": true,
    "waitCalls": 2
  },
  {
    "code": "unset",
    "deadline": "child equal before third",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W03_FALSE_FALSE_PRE_CHILD_DEADLINE",
    "observations": [
      false,
      false
    ],
    "purpose": "No third wait or exit getter after exact original bound",
    "signaled": false,
    "waitCalls": 2
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      false,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_STREAM",
    "name": "W04_STDOUT_NOT_EOF",
    "observations": [],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      false
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_STREAM",
    "name": "W05_STDERR_NOT_EOF",
    "observations": [],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      "true",
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_STREAM",
    "name": "W06_WRONG_EOF_TYPE",
    "observations": [],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_OWNER",
    "name": "W07_NULL_OWNED_PROCESS",
    "observations": [],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "stage equal before first",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W08_PRE_STAGE_DEADLINE",
    "observations": [],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "child equal before first",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W09_PRE_CHILD_DEADLINE",
    "observations": [],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT",
    "name": "W10_WAIT_THROW",
    "observations": [
      "wait:throw"
    ],
    "purpose": "",
    "signaled": "unset",
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_TYPE",
    "name": "W11_WAIT_NULL",
    "observations": [
      null
    ],
    "purpose": "",
    "signaled": null,
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_TYPE",
    "name": "W12_WAIT_INT",
    "observations": [
      1
    ],
    "purpose": "",
    "signaled": 1,
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_TYPE",
    "name": "W13_WAIT_STRING",
    "observations": [
      "True"
    ],
    "purpose": "",
    "signaled": "True",
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT_TYPE",
    "name": "W14_WAIT_ARRAY",
    "observations": [
      [
        true,
        false
      ]
    ],
    "purpose": "",
    "signaled": [
      true,
      false
    ],
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "child equal after wait",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W15_POST_TRUE_CHILD_DEADLINE",
    "observations": [
      true
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "stage equal after wait",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W16_POST_FALSE_STAGE_DEADLINE",
    "observations": [
      false
    ],
    "purpose": "",
    "signaled": false,
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "CHILD_WAIT",
    "name": "W17_EXIT_WITHOUT_TRUE",
    "observations": [
      "exit:no-signal"
    ],
    "purpose": "",
    "signaled": false,
    "waitCalls": 0
  },
  {
    "code": "unset",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "CHILD_EXIT_CODE",
    "name": "W18_EXIT_THROW",
    "observations": [
      true,
      "exit:throw"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": null,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "CHILD_EXIT_CODE_TYPE",
    "name": "W19_EXIT_NULL",
    "observations": [
      true,
      "exit:null"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": "int64:0",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "CHILD_EXIT_CODE_TYPE",
    "name": "W20_EXIT_INT64",
    "observations": [
      true,
      "exit:int64:0"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": true,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "CHILD_EXIT_CODE_TYPE",
    "name": "W21_EXIT_BOOL",
    "observations": [
      true,
      "exit:bool:true"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": "string:0",
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "CHILD_EXIT_CODE_TYPE",
    "name": "W22_EXIT_STRING",
    "observations": [
      true,
      "exit:string:0"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": 0,
    "deadline": "child equal after exit getter",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W23_EXIT_POST_CHILD_DEADLINE",
    "observations": [
      true,
      "exit:int32:0"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": 78,
    "deadline": "stage equal after exit getter",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W24_EXIT_POST_STAGE_DEADLINE",
    "observations": [
      true,
      "exit:int32:78"
    ],
    "purpose": "",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": 78,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": true,
    "expected": "KNOWN_CODE",
    "name": "W25_KNOWN_EXIT_78",
    "observations": [
      true,
      "exit:int32:78"
    ],
    "purpose": "Existing outer 78 behavior unchanged",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": 79,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": true,
    "expected": "KNOWN_CODE",
    "name": "W26_KNOWN_EXIT_79",
    "observations": [
      true,
      "exit:int32:79"
    ],
    "purpose": "Existing outer 79 sticky unknown after known process close unchanged",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": 259,
    "deadline": "none",
    "eof": [
      true,
      true
    ],
    "exitGets": 1,
    "exitKnown": true,
    "expected": "KNOWN_CODE",
    "name": "W27_KNOWN_EXIT_259",
    "observations": [
      true,
      "exit:int32:259"
    ],
    "purpose": "Actual terminal signal required, valid Int32 including 259",
    "signaled": true,
    "waitCalls": 1
  },
  {
    "code": "unset",
    "deadline": "stage equal before second",
    "eof": [
      true,
      true
    ],
    "exitGets": 0,
    "exitKnown": false,
    "expected": "DEADLINE",
    "name": "W28_POST_FALSE_THEN_PRE_STAGE",
    "observations": [
      false
    ],
    "purpose": "",
    "signaled": false,
    "waitCalls": 1
  }
]
'@
    # The JSON fixture includes exactly one trailing LF in the frozen bytes.
    $normal = $fixture.Replace([string][char]13 + [char]10, [string][char]10)
    Assert-LeanCondition (!$normal.Contains([char]13) -and ((Test-LeanExact $fixture $normal) -or
        (Test-LeanExact $fixture ($normal.Replace([string][char]10, [string][char]13 + [char]10))))) 'CHILD_WAIT_FIXTURE'
    $fixtureBytes = [Text.UTF8Encoding]::new($false, $true).GetBytes($normal + [char]10)
    Assert-LeanCondition ($fixtureBytes.Length -eq 9380 -and
        (Test-LeanExact ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($fixtureBytes)).ToLowerInvariant()) `
            '4d0b17b4d62d327e5665f342659fe439dd9b7672dd82e9e3732b30bd77b375c7')) 'CHILD_WAIT_FIXTURE'
    $controls = ConvertFrom-Json -InputObject $normal -AsHashtable -Depth 8
    Assert-LeanCondition ($controls.Count -eq 28) 'CHILD_WAIT_CONTROL'
    $original = $script:state
    $known = 0; $refused = 0
    try {
        foreach ($row in $controls) {
            $watch = [pscustomobject]@{ ElapsedMilliseconds = 0L }
            $stage = [pscustomobject]@{ ElapsedMilliseconds = 0L }
            $script:state = [ordered]@{
                elapsed = $stage; stageLimit = 20L; childLimit = 10L
                unknown = $true; reason = 'CHILD_WAIT_CONTROL'
            }
            $fake = Get-LeanWaitFixture $row $watch $stage
            $slot = [ordered]@{
                process = $fake; watch = $watch
                capture = @([ordered]@{ eof = $row.eof[0] }, [ordered]@{ eof = $row.eof[1] })
                signaled = $false; code = -1; exitKnown = $false
            }
            if (Test-LeanExact $row.name 'W07_NULL_OWNED_PROCESS') { $slot.process = $null }
            $observed = 'CHILD_WAIT_CONTROL'
            try {
                if (!(Test-LeanExact $row.name 'W17_EXIT_WITHOUT_TRUE')) {
                    while ($true) {
                        Invoke-LeanWaitFixtureClock $fake
                        Assert-LeanCondition ($fake.waits -le 3) 'CHILD_WAIT_CONTROL'
                        if (Read-LeanChildSignal $slot) { break }
                    }
                }
                Read-LeanChildExitCode $slot
                $observed = 'KNOWN_CODE'
            } catch {
                $observed = $script:state.reason
            }
            Assert-LeanCondition ((Test-LeanExact $observed $row.expected) -and $fake.waits -eq $row.waitCalls -and
                $fake.exitGets -eq $row.exitGets -and $slot.exitKnown -is [bool] -and
                $slot.exitKnown -eq $row.exitKnown -and $script:state.unknown -and
                (Test-LeanWaitValue $slot.signaled $row.signaled 'signal') -and
                (Test-LeanWaitValue $slot.code $row.code 'code')) ('CHILD_WAIT_CONTROL_' + $row.name)
            if (Test-LeanExact $observed 'KNOWN_CODE') { $known++ } else { $refused++ }
        }
    } catch {
        $original.reason = $script:state.reason
        throw
    } finally {
        # The installed object and clocks are synthetic only, with no child or native owner.
        $script:state = $original
    }
    Assert-LeanCondition ($known -eq 5 -and $refused -eq 23) 'CHILD_WAIT_CONTROL_DENOMINATOR'
    Write-Output 'ZIP_LEAN_CHILD_WAIT_PURE_R0 PASS cases=28 knownCode=5 refused=23 actualProcess=NO native=NO raw=NO'
}

function Invoke-LeanChild([string]$Program, [string[]]$Argument, [int]$OutputCap, $ExpectedExit = 0) {
    Assert-LeanCompact17ExitScope $Program $ExpectedExit
    Assert-LeanCondition (!$script:state.unknown -and $script:state.attempts -lt $script:state.attemptLimit -and
        $Argument.Count -gt 0 -and $Argument.Count -le 24 -and
        ($OutputCap -in @(131072, 6291456) -or ((Test-LeanExact $Mode 'Study') -and $OutputCap -eq 4096))) `
        'CHILD_PRECHECK'
    $slot = [ordered]@{
        process = $null; start = $null; capture = [Collections.Generic.List[object]]::new(2)
        watch = [Diagnostics.Stopwatch]::StartNew()
        attempted = $false; signaled = $false; exitKnown = $false
        code = -1; processClosed = $false; knownClose = $false; expectedExit = $ExpectedExit; program = $Program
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
        if ($slot.capture[0].eof -and $slot.capture[1].eof) {
            if (Read-LeanChildSignal $slot) { break }
        }
        [Threading.Thread]::Sleep(10)
    }
    Assert-LeanDeadline $slot.watch
    Read-LeanChildExitCode $slot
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
    } elseif ($slot.code -eq 78 -and (Test-LeanExact $Mode 'T2') -and
        (Test-LeanExact $Program $script:python) -and $slot.capture[1].used -le 128) {
        $text = [Text.UTF8Encoding]::new($false, $true).GetString(
            $slot.capture[1].buffer, 0, $slot.capture[1].used)
        $allowed = @(
            'ALLOCATION_UNIT', 'ARCHIVE_DENOMINATOR', 'ARCHIVE_EMPTY', 'ARCHIVE_PRE_POST',
            'ARGS', 'CANONICAL_FILE', 'CANONICAL_PATH', 'CHARGE_CONTROL',
            'CLOUD_SCOPE', 'DIRECTORY_ROSTER', 'EXTRACT_DENOMINATOR', 'FILE_ADMISSION',
            'FILE_BODY', 'FILE_EXTENT', 'FIXED_VOLUME', 'FORMULA_SIZE',
            'FORMULA_WIRE', 'GENERATE_DENOMINATOR', 'HOSTED_PROFILE', 'HOSTED_ROOT',
            'HOST_CONTROL', 'HOST_STAGE_DENOMINATOR', 'HOST_STAGE_PIN', 'HOST_STAGE_REPEAT',
            'HOST_STAGE_SCOPE', 'JSON_DUPLICATE', 'PLAIN_DIRECTORY', 'PRIVATE_FREE_RESERVE',
            'RECEIPT_SHA', 'RETAIN_CAP', 'ROSTER_SHAPE', 'SOURCE_FINAL',
            'SOURCE_PRE_POST', 'SOURCE_SCOPE', 'STAGE_RECEIPT', 'TREE_WIRE',
            'VERIFY_DENOMINATOR', 'VOLUME_GEOMETRY', 'WINDOWS_VOLUME', 'WRITE_CAP',
            'WRITE_CLOSE_CONTROL', 'WRITE_READBACK'
        )
        if ($text -cmatch '\AZIP_T2 HOLD ([A-Z_]{1,48})\r?\n\z') {
            foreach ($candidate in $allowed) {
                if (Test-LeanExact $candidate $Matches[1]) { $script:state.reason = $candidate }
            }
        }
    } elseif ($slot.code -eq 78 -and !(Test-LeanExact $Mode 'T2') -and
        (Test-LeanExact $Program $script:python) -and $slot.capture[1].used -le 128) {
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
    Assert-LeanCondition ($slot.code -eq $ExpectedExit) $script:state.reason
    return $slot
}

function Complete-LeanChild($Slot, $ExpectedExit = 0) {
    Assert-LeanCompact17ExitScope $Slot.program $ExpectedExit
    Assert-LeanCondition (!$script:state.unknown -and $Slot.knownClose -and $Slot.code -eq $ExpectedExit -and
        $Slot.expectedExit -is [int] -and $Slot.expectedExit -eq $ExpectedExit) 'CHILD_BUFFER'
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


# Second-tier private fixture/metadata consumer. Default-off; old T1 owner graph is reused.
function Get-LeanT2GuardReason($Enabled, $FixedParent, $EventParent, $EventName, $RefName, $Attempt,
    $Configuration, $Checkout, $Authority, $BuildReceipt, $TierOne) {
    if ($Enabled -isnot [bool] -or !$Enabled) { return 'GUARD_DISABLED' }
    if ($FixedParent -isnot [string] -or $FixedParent -cnotmatch '\A[0-9a-f]{40}\z' -or
        (Test-LeanExact $FixedParent '0000000000000000000000000000000000000000')) { return 'GUARD_PARENT' }
    if (!(Test-LeanExact $FixedParent $EventParent)) { return 'GUARD_EVENT_PARENT' }
    if (!(Test-LeanExact $EventName 'push') -or !(Test-LeanExact $RefName 'refs/heads/main') -or
        !(Test-LeanExact $Attempt '1') -or !(Test-LeanExact $Configuration 'Release')) { return 'GUARD_CONTEXT' }
    if (!(Test-LeanExact $Checkout 'success') -or !(Test-LeanExact $Authority 'success') -or
        !(Test-LeanExact $BuildReceipt 'success') -or !(Test-LeanExact $TierOne 'success')) { return 'GUARD_OUTCOME' }
    return 'ACCEPT'
}

function Test-LeanT2Integer($Raw) {
    return ($null -ne $Raw -and ($Raw -is [byte] -or $Raw -is [sbyte] -or $Raw -is [int16] -or
        $Raw -is [uint16] -or $Raw -is [int] -or $Raw -is [uint32] -or $Raw -is [long] -or $Raw -is [uint64]))
}

function Assert-LeanT2Count($Value, [long]$Expected) {
    Assert-LeanCondition ((Test-LeanT2Integer $Value) -and [decimal]$Value -eq $Expected) 'T2_COUNT'
}

function Assert-LeanT2KeySet($Value, [string[]]$Keys) {
    Assert-LeanCondition ($Value -is [Collections.IDictionary] -and $Value.Count -eq $Keys.Count) 'T2_KEYS'
    $remaining = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($expected in $Keys) { Assert-LeanCondition ($remaining.Add($expected)) 'T2_KEYS' }
    foreach ($key in $Value.Keys) {
        Assert-LeanCondition ($key -is [string] -and $remaining.Remove($key)) 'T2_KEYS'
    }
    Assert-LeanCondition ($remaining.Count -eq 0) 'T2_KEYS'
}

function Assert-LeanT2Capacity {
    $script:state.reason = 'T2_MEMORY_SHAPE'
    $osRow = @(Get-CimInstance -ClassName Win32_OperatingSystem -ErrorAction Stop)
    Assert-LeanCondition ($osRow.Count -eq 1 -and $null -ne $osRow[0]) 'T2_MEMORY_SHAPE'
    $free = $osRow[0].FreePhysicalMemory
    Assert-LeanCondition ((Test-LeanT2Integer $free) -and [decimal]$free -ge 4194304 -and
        [decimal]$free -le [long]::MaxValue) 'T2_MEMORY_CAPACITY'
    $drive = [IO.DriveInfo]::new('D:\')
    Assert-LeanCondition ($drive.IsReady -and $drive.DriveType -eq [IO.DriveType]::Fixed -and
        (Test-LeanExact $drive.DriveFormat 'NTFS') -and $drive.AvailableFreeSpace -ge 2147483648L) 'T2_DISK_CAPACITY'
}

function Enter-LeanT2Phase([string]$Name) {
    $phases = @('BUILD_RECEIPT_PRE', 'HOSTED_STAGE', 'GENERATE', 'SOURCE_VERIFY', 'COMPRESS', 'ARCHIVE_CHECK',
        'INSPECT_FULL', 'VERIFY', 'EXTRACT', 'EXTRACT_VERIFY', 'BUILD_RECEIPT_POST')
    $limits = @(120000L, 30000L, 900000L, 600000L, 900000L, 600000L, 300000L, 900000L, 900000L,
        1500000L, 120000L)
    $ordinal = $script:state.t2Phase
    Assert-LeanCondition ($ordinal -ge 0 -and $ordinal -lt $phases.Count -and
        (Test-LeanExact $Name $phases[$ordinal]) -and $script:state.attempts -eq $ordinal -and
        $script:state.knownClose -eq $ordinal -and !$script:state.unknown) 'T2_PHASE'
    $script:state.phase = $Name
    $script:state.childLimit = $limits[$ordinal]
    $script:state.t2Phase++
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'DEADLINE'
    Assert-LeanT2Capacity
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'DEADLINE'
}

function Assert-LeanT2Budget($Budget) {
    Assert-LeanT2KeySet $Budget @('allocationUnit', 'conservativeCharge', 'freeBefore', 'requiredReserve')
    $unit = $Budget.allocationUnit
    Assert-LeanCondition ((Test-LeanT2Integer $unit) -and [decimal]$unit -ge 512 -and
        [decimal]$unit -le 2097152) 'T2_BUDGET'
    $n = [long]$unit
    Assert-LeanCondition (($n -band ($n - 1L)) -eq 0) 'T2_BUDGET'
    $cost = 0L
    foreach ($size in $script:t2Sizes) {
        $units = [long][Math]::Ceiling($size / $n)
        if ($units -lt 1L) { $units = 1L }
        $cost += $units * $n
    }
    $charge = 2L * (10000L * $cost + 1104L * $n) + 134217728L + 16777216L
    Assert-LeanT2Count $Budget.conservativeCharge $charge
    Assert-LeanT2Count $Budget.requiredReserve 2147483648L
    Assert-LeanCondition ((Test-LeanT2Integer $Budget.freeBefore) -and
        [decimal]$Budget.freeBefore -ge ($charge + 2147483648L) -and
        [decimal]$Budget.freeBefore -le [long]::MaxValue) 'T2_BUDGET'
}

function Assert-LeanT2Owner($Owner, [long]$Dirs, [long]$Writes, [long]$Reads, [long]$Scans) {
    Assert-LeanT2KeySet $Owner @('directoriesCreated', 'writesClosed', 'readsClosed', 'scansClosed')
    Assert-LeanT2Count $Owner.directoriesCreated $Dirs
    Assert-LeanT2Count $Owner.writesClosed $Writes
    Assert-LeanT2Count $Owner.readsClosed $Reads
    Assert-LeanT2Count $Owner.scansClosed $Scans
}

function Assert-LeanT2Source($Source) {
    Assert-LeanT2KeySet $Source @('files', 'directories', 'bytes', 'wireBytes', 'wireSha256', 'sameViewMarkSha256')
    Assert-LeanT2Count $Source.files 100000L
    Assert-LeanT2Count $Source.directories 1100L
    Assert-LeanT2Count $Source.bytes 80370000L
    Assert-LeanT2Count $Source.wireBytes 8861700L
    Assert-LeanCondition ((Test-LeanExact $Source.wireSha256 $script:t2Wire) -and
        $Source.sameViewMarkSha256 -is [string] -and $Source.sameViewMarkSha256 -cmatch '\A[0-9a-f]{64}\z') 'T2_SOURCE'
}

function Assert-LeanT2SourceRepeat($Value, $Source, [string]$ExpectedMode) {
    Assert-LeanCondition ((Test-LeanExact $Value.state $ExpectedMode) -and
        (Test-LeanExact $Value.stage 'case-tiny-varied-100k')) 'T2_STAGE'
    Assert-LeanT2Source $Value.source
    Assert-LeanCondition (Test-LeanExact $Value.source.sameViewMarkSha256 $Source.sameViewMarkSha256) 'T2_SOURCE_REPEAT'
}

function Assert-LeanT2Archive($Archive) {
    Assert-LeanT2KeySet $Archive @('bytes', 'sha256')
    Assert-LeanCondition ((Test-LeanT2Integer $Archive.bytes) -and [decimal]$Archive.bytes -gt 0 -and
        [decimal]$Archive.bytes -le 134217728L -and $Archive.sha256 -is [string] -and
        $Archive.sha256 -cmatch '\A[0-9a-f]{64}\z') 'T2_ARCHIVE'
}

function Get-LeanT2RowResult([string]$Reason, [int]$Slot = -1, [string]$Kind = '', [int]$Extent = 0) {
    return [pscustomobject]@{ reason = $Reason; slot = $Slot; kind = $Kind; bytes = $Extent }
}

function Get-LeanT2Row($Line) {
    if ($Line -isnot [string] -or $Line.Length -lt 1 -or $Line.Length -gt 128 -or
        $Line -cmatch '[^\x09\x20-\x7e]') { return (Get-LeanT2RowResult 'ROW_SHAPE') }
    $fields = $Line.Split([char]9)
    if ($fields.Length -ne 3) { return (Get-LeanT2RowResult 'ROW_SHAPE') }
    $kind = $fields[0]
    if (!(Test-LeanExact $kind 'directory') -and !(Test-LeanExact $kind 'file')) {
        return (Get-LeanT2RowResult 'ROW_KIND')
    }
    if ($fields[1] -cnotmatch '\A(?:0|[1-9][0-9]{0,3})\z') { return (Get-LeanT2RowResult 'ROW_SIZE') }
    $path = $fields[2]
    $slot = -1
    $size = 0
    if (Test-LeanExact $kind 'directory') {
        if (Test-LeanExact $path 'source') { $slot = 0 }
        elseif ($path -cmatch '\Asource/g([0-9]{3})\z') {
            $g = [int]$Matches[1]
            if ($g -ge 100) { return (Get-LeanT2RowResult 'ROW_RANGE') }
            $slot = 1 + $g
        } elseif ($path -cmatch '\Asource/g([0-9]{3})/s([0-9]{2})\z') {
            $g = [int]$Matches[1]; $s = [int]$Matches[2]
            if ($g -ge 100 -or $s -ge 10) { return (Get-LeanT2RowResult 'ROW_RANGE') }
            $slot = 101 + 10 * $g + $s
        } else { return (Get-LeanT2RowResult 'ROW_PATH') }
    } else {
        if ($path -cmatch '\Asource/g([0-9]{3})/s([0-9]{2})/f([0-9]{3})\.bin\z') {
            $g = [int]$Matches[1]; $s = [int]$Matches[2]; $f = [int]$Matches[3]
        } else { return (Get-LeanT2RowResult 'ROW_PATH') }
        if ($g -ge 100 -or $s -ge 10 -or $f -ge 100) { return (Get-LeanT2RowResult 'ROW_RANGE') }
        $slot = 1101 + 1000 * $g + 100 * $s + $f
        $size = $script:t2Sizes[$f % 10]
    }
    if (!(Test-LeanExact $fields[1] ($size.ToString([Globalization.CultureInfo]::InvariantCulture)))) {
        return (Get-LeanT2RowResult 'ROW_SIZE_MISMATCH')
    }
    return (Get-LeanT2RowResult 'OK' $slot $kind $size)
}

function Get-LeanT2Summary([long]$ArchiveBytes, [string]$Digest) {
    return ('format=flzip metadata=validated payload=unchecked entries=101101 archive_bytes=' +
        $ArchiveBytes.ToString([Globalization.CultureInfo]::InvariantCulture) +
        ' declared_output_bytes=80370000 source_sha256=' + $Digest)
}

function Get-LeanT2InspectionReason($Body, $ArchiveBytes, $Digest) {
    if ($Body -isnot [byte[]] -or $Body.Length -le 0 -or $Body.Length -gt 6291456 -or
        !(Test-LeanT2Integer $ArchiveBytes) -or [decimal]$ArchiveBytes -le 0 -or
        [decimal]$ArchiveBytes -gt 134217728L -or $Digest -isnot [string] -or $Digest -cnotmatch '\A[0-9a-f]{64}\z') {
        return 'CAPTURE_SHAPE'
    }
    try { $message = [Text.UTF8Encoding]::new($false, $true).GetString($Body) }
    catch { return 'ASCII_SHAPE' }
    if ($message -cmatch '[^\x09\x0a\x0d\x20-\x7e]') { return 'ASCII_SHAPE' }
    if (!$message.EndsWith([string][char]10, [StringComparison]::Ordinal)) { return 'FINAL_NEWLINE' }
    $normal = $message.Replace("`r`n", "`n")
    if ($normal.Contains([char]13)) { return 'NEWLINE_CLASS' }
    $lineCount = $normal.Length - $normal.Replace("`n", '').Length
    $removed = $message.Length - $normal.Length
    if ($removed -ne 0 -and $removed -ne $lineCount) { return 'NEWLINE_CLASS' }
    if ($lineCount -ne 101102) { return 'ROW_COUNT' }
    $lines = $normal.Split([char]10)
    if ($lines.Length -ne 101103 -or $lines[$lines.Length - 1].Length -ne 0) { return 'ROW_COUNT' }
    if (!(Test-LeanExact $lines[0] (Get-LeanT2Summary $ArchiveBytes $Digest))) { return 'SUMMARY' }
    $seen = [bool[]]::new(101101)
    $files = 0; $dirs = 0; $bytes = 0L
    for ($i = 1; $i -le 101101; $i++) {
        $row = Get-LeanT2Row $lines[$i]
        if (!(Test-LeanExact $row.reason 'OK')) { return $row.reason }
        if ($seen[$row.slot]) { return 'DUPLICATE_MEMBER' }
        $seen[$row.slot] = $true
        if (Test-LeanExact $row.kind 'directory') { $dirs++ } else { $files++; $bytes += $row.bytes }
    }
    if ($files -ne 100000 -or $dirs -ne 1101 -or $bytes -ne 80370000L) { return 'ROW_TOTAL' }
    foreach ($bit in $seen) { if (!$bit) { return 'MISSING_MEMBER' } }
    return 'ACCEPT'
}

function Get-LeanT2FixtureListing([long]$ArchiveBytes, [string]$Digest) {
    $sb = [Text.StringBuilder]::new(3380618, 3481720)
    $null = $sb.Append((Get-LeanT2Summary $ArchiveBytes $Digest) + "`n")
    $null = $sb.Append("directory`t0`tsource`n")
    $invariant = [Globalization.CultureInfo]::InvariantCulture
    for ($g = 0; $g -lt 100; $g++) {
        $group = 'source/g' + $g.ToString('D3', $invariant)
        $null = $sb.Append("directory`t0`t$group`n")
        for ($s = 0; $s -lt 10; $s++) {
            $shard = $group + '/s' + $s.ToString('D2', $invariant)
            $null = $sb.Append("directory`t0`t$shard`n")
            for ($f = 0; $f -lt 100; $f++) {
                $size = $script:t2Sizes[$f % 10].ToString($invariant)
                $leaf = $shard + '/f' + $f.ToString('D3', $invariant) + '.bin'
                $null = $sb.Append("file`t$size`t$leaf`n")
            }
        }
    }
    return $sb.ToString()
}

function Test-LeanT2Control {
    $script:state.reason = 'T2_CONTROL'
    $guardFixture = @'
[
  {
    "expected": "ACCEPT",
    "name": "EXACT",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_DISABLED",
    "name": "FALSE",
    "values": [
      false,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_DISABLED",
    "name": "NUMERIC_ENABLE",
    "values": [
      1,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_PARENT",
    "name": "ZERO_PARENT",
    "values": [
      true,
      "0000000000000000000000000000000000000000",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_PARENT",
    "name": "UPPER_PARENT",
    "values": [
      true,
      "ABCDEF0123456789ABCDEF0123456789ABCDEF01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_EVENT_PARENT",
    "name": "WRONG_PARENT",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "ffffffffffffffffffffffffffffffffffffffff",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_EVENT_PARENT",
    "name": "NULL_ACTUAL",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      null,
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_EVENT_PARENT",
    "name": "NUMERIC_ACTUAL",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      1,
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_CONTEXT",
    "name": "WRONG_EVENT",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "pull_request",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_CONTEXT",
    "name": "WRONG_REF",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/other",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_CONTEXT",
    "name": "ATTEMPT_TWO",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "2",
      "Release",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_CONTEXT",
    "name": "DEBUG",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Debug",
      "success",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_OUTCOME",
    "name": "CHECKOUT_FAILURE",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "failure",
      "success",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_OUTCOME",
    "name": "AUTHORITY_SKIP",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "skipped",
      "success",
      "success"
    ]
  },
  {
    "expected": "GUARD_OUTCOME",
    "name": "BUILD_CANCEL",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "cancelled",
      "success"
    ]
  },
  {
    "expected": "GUARD_OUTCOME",
    "name": "T1_CASE_ALIAS",
    "values": [
      true,
      "abcdef0123456789abcdef0123456789abcdef01",
      "abcdef0123456789abcdef0123456789abcdef01",
      "push",
      "refs/heads/main",
      "1",
      "Release",
      "success",
      "success",
      "success",
      "Success"
    ]
  }
]
'@ | ConvertFrom-Json -NoEnumerate
    $fixture = @'
{
  "rows": [
    {
      "expectedReason": "OK",
      "row": "directory\t0\tsource",
      "slot": 0
    },
    {
      "expectedReason": "OK",
      "row": "directory\t0\tsource/g000",
      "slot": 1
    },
    {
      "expectedReason": "OK",
      "row": "directory\t0\tsource/g099",
      "slot": 100
    },
    {
      "expectedReason": "OK",
      "row": "directory\t0\tsource/g000/s00",
      "slot": 101
    },
    {
      "expectedReason": "OK",
      "row": "directory\t0\tsource/g099/s09",
      "slot": 1100
    },
    {
      "expectedReason": "OK",
      "row": "file\t0\tsource/g000/s00/f000.bin",
      "slot": 1101
    },
    {
      "expectedReason": "OK",
      "row": "file\t1\tsource/g000/s00/f001.bin",
      "slot": 1102
    },
    {
      "expectedReason": "OK",
      "row": "file\t4096\tsource/g099/s09/f099.bin",
      "slot": 101100
    },
    {
      "expectedReason": "ROW_KIND",
      "row": "FILE\t0\tsource/g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_SIZE",
      "row": "file\t00\tsource/g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_SIZE",
      "row": "file\t-1\tsource/g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_SIZE",
      "row": "file\t10000\tsource/g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_SIZE_MISMATCH",
      "row": "file\t1\tsource/g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_SIZE_MISMATCH",
      "row": "directory\t1\tsource",
      "slot": null
    },
    {
      "expectedReason": "ROW_PATH",
      "row": "file\t0\tSource/g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_PATH",
      "row": "file\t0\tsource\\g000/s00/f000.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_RANGE",
      "row": "directory\t0\tsource/g100",
      "slot": null
    },
    {
      "expectedReason": "ROW_RANGE",
      "row": "directory\t0\tsource/g000/s10",
      "slot": null
    },
    {
      "expectedReason": "ROW_RANGE",
      "row": "file\t0\tsource/g000/s00/f100.bin",
      "slot": null
    },
    {
      "expectedReason": "ROW_PATH",
      "row": "directory\t0\tsource/",
      "slot": null
    },
    {
      "expectedReason": "ROW_SHAPE",
      "row": "file\t0\tsource/g000/s00/f000.bin\textra",
      "slot": null
    },
    {
      "expectedReason": "ROW_SHAPE",
      "row": "file\t0\tsource/g000/s00/f000.bi\u0000",
      "slot": null
    }
  ],
  "full": [
    {
      "expectedReason": "ACCEPT",
      "name": "FULL_LF",
      "rawBytes": 3380618,
      "sha256": "ca3e6101202adc7009740b12330d1ed1be8ae805ef42e677bc1dc675aa3b418a"
    },
    {
      "expectedReason": "ACCEPT",
      "name": "FULL_CRLF",
      "rawBytes": 3481720,
      "sha256": "7b0e84042bdc6674d0978d235fb14de7e890d3c0b8f5792b59495ae50265f540"
    },
    {
      "expectedReason": "DUPLICATE_MEMBER",
      "name": "DUP_FINAL",
      "rawBytes": 3380602,
      "sha256": "c22e54cbf6cbe97b87b4312f6d1e871b73c1dad5317c0c4846853bfde55ce801"
    },
    {
      "expectedReason": "ROW_COUNT",
      "name": "DROP_FINAL",
      "rawBytes": 3380583,
      "sha256": "7c6161936afbf35d481566476cbfe0908d1b3414b135ea68ce2aa1573989c35b"
    },
    {
      "expectedReason": "ROW_COUNT",
      "name": "EXTRA_FINAL",
      "rawBytes": 3380637,
      "sha256": "4280c035fa061a76f4d93e47da75ed3b6a11d05441db38c9f7ba93e0fe1fad62"
    },
    {
      "expectedReason": "NEWLINE_CLASS",
      "name": "MIXED_NEWLINE",
      "rawBytes": 3380619,
      "sha256": "0b7cd279c119a22660426be9508b00ab9e0505a3896189acca709ee966c25f2f"
    },
    {
      "expectedReason": "FINAL_NEWLINE",
      "name": "TRUNCATE_FINAL_NEWLINE",
      "rawBytes": 3380617,
      "sha256": "35ce9d9d7d1131a2e5118f42a0492eb72e40e95146e5a2011e63e130645aa992"
    },
    {
      "expectedReason": "SUMMARY",
      "name": "SUMMARY_SHA",
      "rawBytes": 3380618,
      "sha256": "0218f8c973d81d3104778fbaa24674376ab7333d44bab1bbe3dc94d576c86203"
    },
    {
      "expectedReason": "SUMMARY",
      "name": "SUMMARY_COUNT",
      "rawBytes": 3380618,
      "sha256": "df3f04b5e4ee8151b524c3c8aa4ce9778cf047b69929e7f4d1ba619e3baf1d3d"
    },
    {
      "expectedReason": "SUMMARY",
      "name": "SUMMARY_EXTENT",
      "rawBytes": 3380618,
      "sha256": "44603bb77e777c18fabb7f820148267c1ab910e3f87cfcd83a8a6d905c3e3da9"
    },
    {
      "expectedReason": "ROW_SIZE_MISMATCH",
      "name": "BODY_FIRST_SIZE",
      "rawBytes": 3380618,
      "sha256": "79df22a5fb6ee27831a52075ffce4c5a811d9b7ac9e94d64e98c935cfd951952"
    },
    {
      "expectedReason": "ROW_PATH",
      "name": "BODY_FIRST_CASE",
      "rawBytes": 3380618,
      "sha256": "0696d2f2949655e70fdbe83021f30dc5a5acf5d14880ec5e6c982b8f8a94fbdb"
    },
    {
      "expectedReason": "ASCII_SHAPE",
      "name": "BODY_NUL",
      "rawBytes": 3380618,
      "sha256": "3e940431288ef6b6cac78a8eaf62612a76f94cb4cba826eb83cf6b15d7c4cef3"
    },
    {
      "expectedReason": "ROW_SHAPE",
      "name": "BODY_EMPTY",
      "rawBytes": 3380600,
      "sha256": "9de2cda1be3e8a064e7d2749ce11244c345c37f18596b4844e101742e81d0db7"
    }
  ],
  "fakeArchive": {
    "bytes": 134217728,
    "label": "invented pure summary only, no archive body or external data",
    "sha256": "52858cdf499605f836b4f6fb43adc28b7238264098c5044353f53438d5bb3fec"
  }
}
'@ | ConvertFrom-Json -NoEnumerate
    $guardPass = 0; $guardRefuse = 0
    foreach ($item in $guardFixture) {
        $v = $item.values
        $actual = Get-LeanT2GuardReason $v[0] $v[1] $v[2] $v[3] $v[4] $v[5] $v[6] $v[7] $v[8] $v[9] $v[10]
        Assert-LeanCondition (Test-LeanExact $actual $item.expected) 'T2_GUARD_CONTROL'
        if (Test-LeanExact $actual 'ACCEPT') { $guardPass++ } else { $guardRefuse++ }
    }
    $rowPass = 0; $rowRefuse = 0
    foreach ($item in $fixture.rows) {
        $actual = Get-LeanT2Row $item.row
        Assert-LeanCondition (Test-LeanExact $actual.reason $item.expectedReason) 'T2_ROW_CONTROL'
        if (Test-LeanExact $actual.reason 'OK') {
            Assert-LeanCondition ($actual.slot -eq $item.slot) 'T2_ROW_CONTROL'
            $rowPass++
        } else {
            Assert-LeanCondition ($null -eq $item.slot -and $actual.slot -eq -1) 'T2_ROW_CONTROL'
            $rowRefuse++
        }
    }
    $whole = Get-LeanT2FixtureListing $fixture.fakeArchive.bytes $fixture.fakeArchive.sha256
    $rootRow = "directory`t0`tsource`n"
    $firstFile = "file`t0`tsource/g000/s00/f000.bin`n"
    $lastFile = "file`t4096`tsource/g099/s09/f099.bin`n"
    $lf = $whole.IndexOf([char]10)
    $firstEnd = $whole.IndexOf($firstFile, [StringComparison]::Ordinal) + $firstFile.Length - 2
    Assert-LeanCondition ($lf -eq 198 -and $firstEnd -eq 300 -and
        $whole.EndsWith($lastFile, [StringComparison]::Ordinal)) 'T2_CONTROL_WIRE'
    $fullPass = 0; $fullRefuse = 0
    foreach ($item in $fixture.full) {
        $variant = $null
        switch -CaseSensitive ($item.name) {
            'FULL_LF' { $variant = $whole }
            'FULL_CRLF' { $variant = $whole.Replace("`n", "`r`n") }
            'DUP_FINAL' { $variant = $whole.Substring(0, $whole.Length - $lastFile.Length) + $rootRow }
            'DROP_FINAL' { $variant = $whole.Substring(0, $whole.Length - $lastFile.Length) }
            'EXTRA_FINAL' { $variant = $whole + $rootRow }
            'MIXED_NEWLINE' { $variant = $whole.Insert($lf, "`r") }
            'TRUNCATE_FINAL_NEWLINE' { $variant = $whole.Substring(0, $whole.Length - 1) }
            'SUMMARY_SHA' { $variant = $whole.Replace($fixture.fakeArchive.sha256,
                    ('0' + $fixture.fakeArchive.sha256.Substring(1))) }
            'SUMMARY_COUNT' { $variant = $whole.Replace('entries=101101', 'entries=101100') }
            'SUMMARY_EXTENT' { $variant = $whole.Replace('archive_bytes=134217728', 'archive_bytes=134217727') }
            'BODY_FIRST_SIZE' { $variant = $whole.Replace($firstFile, "file`t1`tsource/g000/s00/f000.bin`n") }
            'BODY_FIRST_CASE' { $variant = $whole.Replace($firstFile, "file`t0`tSource/g000/s00/f000.bin`n") }
            'BODY_NUL' { $variant = $whole.Substring(0, $firstEnd) + [char]0 + $whole.Substring($firstEnd + 1) }
            'BODY_EMPTY' { $variant = $whole.Replace($rootRow, "`n") }
            default { Assert-LeanCondition $false 'T2_CONTROL_NAME' }
        }
        $body = [Text.UTF8Encoding]::new($false, $true).GetBytes($variant)
        $observed = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant()
        Assert-LeanCondition ($body.Length -eq $item.rawBytes -and
            (Test-LeanExact $observed $item.sha256)) 'T2_CONTROL_PIN'
        $actual = Get-LeanT2InspectionReason $body $fixture.fakeArchive.bytes $fixture.fakeArchive.sha256
        Assert-LeanCondition (Test-LeanExact $actual $item.expectedReason) 'T2_FULL_CONTROL'
        if (Test-LeanExact $actual 'ACCEPT') { $fullPass++ } else { $fullRefuse++ }
        $variant = $null; $body = $null
    }
    Assert-LeanCondition ($guardPass -eq 1 -and $guardRefuse -eq 15 -and $rowPass -eq 8 -and $rowRefuse -eq 14 -and
        $fullPass -eq 2 -and $fullRefuse -eq 12) 'T2_CONTROL_DENOMINATOR'
    Write-Output ('ZIP_T2_NATIVE_PURE_R0 PASS guard=16 positive=1 refusal=15 rows=22 positive=8 refusal=14 ' +
        'full=14 positive=2 refusal=12 entries=101101 stock=NO native=NO raw=NO')
}

function Invoke-LeanT2Native($StockBefore, $GitBefore) {
    $script:state.phase = 'T2_ENTRY'
    $script:cli = $script:checkout + '\build\Release\flitzzip_cli.exe'
    $tracked = $script:checkout + '\tools\ci\flitzzip_lean_t2_workload_fixture.py'
    $fixture = $script:arena + '\workload_fixture_t2.py'
    $base = @('-I', '-B', $fixture)
    $dir = $script:arena + '\case-tiny-varied-100k'
    $source = $dir + '\source'; $archive = $dir + '\archive.flzip'; $extract = $dir + '\extract'

    Enter-LeanT2Phase 'BUILD_RECEIPT_PRE'
    $build = Get-LeanBuildReceipt
    Enter-LeanT2Phase 'HOSTED_STAGE'
    $staged = Invoke-LeanReceipt -Argument @('-I', '-B', $tracked, 'hosted-stage')
    Assert-LeanT2KeySet $staged @('state', 'source', 'budget', 'owner')
    Assert-LeanCondition (Test-LeanExact $staged.state 'ZIP_T2_HOSTED_STAGE_READY') 'T2_STAGED'
    Assert-LeanT2KeySet $staged.source @('bytes', 'sha256')
    Assert-LeanT2Count $staged.source.bytes 26973L
    Assert-LeanCondition (Test-LeanExact $staged.source.sha256 $script:t2Strong) 'T2_STAGED_PIN'
    Assert-LeanT2Budget $staged.budget
    Assert-LeanT2Owner $staged.owner 1 1 3 1

    Enter-LeanT2Phase 'GENERATE'
    $generated = Invoke-LeanReceipt -Argument ($base + 'generate')
    Assert-LeanT2KeySet $generated @('state', 'stage', 'receiptSha256', 'source', 'budget', 'owner')
    Assert-LeanCondition ((Test-LeanExact $generated.state 'ZIP_T2_GENERATED') -and
        (Test-LeanExact $generated.stage 'case-tiny-varied-100k') -and
        $generated.receiptSha256 -is [string] -and $generated.receiptSha256 -cmatch '\A[0-9a-f]{64}\z') 'T2_GENERATED'
    Assert-LeanT2Source $generated.source
    Assert-LeanT2Budget $generated.budget
    Assert-LeanT2Owner $generated.owner 1102 100001 200001 1104
    $receipt = $generated.receiptSha256

    Enter-LeanT2Phase 'SOURCE_VERIFY'
    $before = Invoke-LeanReceipt -Argument ($base + @('verify-source', $receipt))
    Assert-LeanT2KeySet $before @('state', 'stage', 'source', 'budget', 'owner')
    Assert-LeanT2SourceRepeat $before $generated.source 'verify-source'
    Assert-LeanT2Budget $before.budget
    Assert-LeanT2Owner $before.owner 0 0 100001 1103

    Enter-LeanT2Phase 'COMPRESS'
    Invoke-LeanProduct @('compress', '--format', 'flzip', '--force-cpu', '--compression-level', '5',
        '--workers', '2', '--inflight', '2', '--verify-after-write', '--output', $archive, '--', $source)
    Enter-LeanT2Phase 'ARCHIVE_CHECK'
    $checked = Invoke-LeanReceipt -Argument ($base + @('check-archive', $receipt))
    Assert-LeanT2KeySet $checked @('state', 'stage', 'source', 'archive', 'budget', 'owner')
    Assert-LeanT2SourceRepeat $checked $generated.source 'check-archive'
    Assert-LeanT2Archive $checked.archive
    Assert-LeanT2Budget $checked.budget
    Assert-LeanT2Owner $checked.owner 0 0 100002 1103
    $digest = $checked.archive.sha256

    Enter-LeanT2Phase 'INSPECT_FULL'
    $slot = Invoke-LeanChild -Program $script:cli -Argument @('inspect', '--expect-sha256', $digest, '--', $archive) `
        -OutputCap 6291456
    Assert-LeanCondition ($slot.capture[1].used -eq 0 -and $slot.capture[0].used -gt 0 -and
        $slot.capture[0].used -le 3481720) 'T2_INSPECT_CAPTURE'
    $body = [byte[]]::new($slot.capture[0].used)
    [Array]::Copy($slot.capture[0].buffer, $body, $body.Length)
    $script:state.reason = 'T2_INSPECT'
    $result = Get-LeanT2InspectionReason $body $checked.archive.bytes $digest
    Assert-LeanCondition (Test-LeanExact $result 'ACCEPT') ('T2_INSPECT_' + $result)
    [Array]::Clear($body)
    Complete-LeanChild $slot
    Write-Output ('ZIP_T2_INSPECT_R0 PASS entries=101101 files=100000 dirs=1101 logicalBytes=80370000 ' +
        'metadata=VALIDATED payload=UNCHECKED raw=NO')

    Enter-LeanT2Phase 'VERIFY'
    Invoke-LeanProduct @('verify', '--force-cpu', '--workers', '2', '--inflight', '2',
        '--sha256', '--expect-sha256', $digest, '--', $archive)
    Enter-LeanT2Phase 'EXTRACT'
    Invoke-LeanProduct @('extract', '--force-cpu', '--workers', '2', '--inflight', '2',
        '--validate-before-publish', '--expect-sha256', $digest, '--output', $extract, '--', $archive)
    Enter-LeanT2Phase 'EXTRACT_VERIFY'
    $after = Invoke-LeanReceipt -Argument ($base + @('verify-extract', $receipt, $digest))
    Assert-LeanT2KeySet $after @('state', 'stage', 'source', 'archive', 'extract', 'owner')
    Assert-LeanT2SourceRepeat $after $generated.source 'verify-extract'
    Assert-LeanT2Source $after.extract
    Assert-LeanT2Archive $after.archive
    Assert-LeanCondition ((Test-LeanExact $after.archive.sha256 $digest) -and
        $after.archive.bytes -eq $checked.archive.bytes) 'T2_ARCHIVE_REPEAT'
    Assert-LeanT2Owner $after.owner 0 0 300003 3308

    Enter-LeanT2Phase 'BUILD_RECEIPT_POST'
    $finalBuild = Get-LeanBuildReceipt
    $stockAfter = Get-LeanPythonStock
    $gitAfter = Get-LeanGitStock
    Assert-LeanCondition ((Test-LeanStockRepeat $StockBefore $stockAfter) -and
        (Test-LeanStockRepeat $GitBefore $gitAfter 5) -and
        (Test-LeanExact $finalBuild.receipt $build.receipt) -and
        (Test-LeanExact $finalBuild.inputs $build.inputs) -and
        (Test-LeanExact $finalBuild.executable $build.executable) -and
        $script:state.t2Phase -eq 11 -and $script:state.attempts -eq 11 -and $script:state.knownClose -eq 11 -and
        !$script:state.unknown -and $script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'T2_TERMINAL'
    $script:state.completed = 1
    Write-Output (('ZIP_T2_NATIVE_R0 PASS files=100000 dirs=1100 bytes=80370000 archiveBytes={0} ' +
            'entries=101101 inspect=YES verify=YES extract=YES children=11 knownClose=11 cpu=FORCED gpu=NO ' +
            'timing=NO package=NO upload=NO user=NO physicalIdentity=UNASSESSED raw=NO') -f $checked.archive.bytes)
}

# Original private matched T1 archive price observation. No default, device, timing or release change.
function Get-LeanStudyGuardReason($Enabled, $FixedParent, $EventParent, $EventName, $RefName, $Attempt,
    $Configuration, $Checkout, $Authority, $BuildReceipt, $TierTwoEnabled, $TierTwoParent) {
    if ($Enabled -isnot [bool] -or !$Enabled) { return 'STUDY_DISABLED' }
    if ($FixedParent -isnot [string] -or $FixedParent -cnotmatch '\A[0-9a-f]{40}\z' -or
        (Test-LeanExact $FixedParent '0000000000000000000000000000000000000000')) { return 'STUDY_PARENT' }
    if (!(Test-LeanExact $FixedParent $EventParent)) { return 'STUDY_EVENT_PARENT' }
    if ($TierTwoEnabled -isnot [bool] -or $TierTwoEnabled -or
        !(Test-LeanExact $TierTwoParent '0000000000000000000000000000000000000000')) { return 'STUDY_EXCLUSIVE' }
    if (!(Test-LeanExact $EventName 'push') -or !(Test-LeanExact $RefName 'refs/heads/main') -or
        !(Test-LeanExact $Attempt '1') -or !(Test-LeanExact $Configuration 'Release')) { return 'STUDY_CONTEXT' }
    if (!(Test-LeanExact $Checkout 'success') -or !(Test-LeanExact $Authority 'success') -or
        !(Test-LeanExact $BuildReceipt 'success')) { return 'STUDY_OUTCOME' }
    return 'ACCEPT'
}

function Get-LeanStudyShape([string]$Label) {
    if (Test-LeanExact $Label 'tiny_256') {
        return [pscustomobject]@{ files = 256L; dirs = 17L; logical = 8320L; entries = 274L; nonempty = 256L
            paths = 6675L; priorArchive = 26590L; wireBytes = 22931L
            wire = 'a8fdca8772dc15dfadffadc4324312beb6d5fc1a97a650146fe574dcfc54d6ca' }
    }
    if (Test-LeanExact $Label 'small_4096') {
        return [pscustomobject]@{ files = 4096L; dirs = 65L; logical = 8390656L; entries = 4162L; nonempty = 4096L
            paths = 107604L; priorArchive = 2553297L; wireBytes = 376501L
            wire = '13e1c6f7df0fcbe217bffd9426a00bac1303832feffdcea4229d462719e75216' }
    }
    if (Test-LeanExact $Label 'duplicates_and_near_257') {
        return [pscustomobject]@{ files = 257L; dirs = 10L; logical = 1052672L; entries = 268L; nonempty = 257L
            paths = 6855L; priorArchive = 1073569L; wireBytes = 23760L
            wire = '65a423b056ff368763d3d8fce860815de7db30413f6ca123b1ce9e07afef4e36' }
    }
    throw 'STUDY_SHAPE_INVARIANT'
}

function Get-LeanStudyResult([string]$Reason, [long]$Archive = 0L, [long]$Payload = 0L,
    [long]$RawIndex = 0L, [long]$StoredIndex = 0L, [long]$Version = 0L, [long]$Packed = 0L, [long]$Groups = 0L) {
    return [pscustomobject]@{ reason = $Reason; archive = $Archive; payload = $Payload; rawIndex = $RawIndex
        storedIndex = $StoredIndex; version = $Version; packed = $Packed; groups = $Groups }
}

function Get-LeanStudyPropertyMap($Element, [string[]]$Required, [string[]]$Optional) {
    if ($Element.ValueKind -ne [System.Text.Json.JsonValueKind]::Object) { return $null }
    $allowed = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($key in @($Required + $Optional)) { $null = $allowed.Add($key) }
    $map = [Collections.Generic.Dictionary[string, System.Text.Json.JsonElement]]::new([StringComparer]::Ordinal)
    foreach ($property in $Element.EnumerateObject()) {
        if (!$allowed.Contains($property.Name) -or $map.ContainsKey($property.Name)) { return $null }
        $map.Add($property.Name, $property.Value)
    }
    foreach ($key in $Required) { if (!$map.ContainsKey($key)) { return $null } }
    return ,$map
}

function Get-LeanStudyUInt($Element) {
    if ($Element.ValueKind -ne [System.Text.Json.JsonValueKind]::Number -or
        $Element.GetRawText() -cnotmatch '\A(?:0|[1-9][0-9]{0,18})\z') { return -1L }
    $value = 0L
    if (!$Element.TryGetInt64([ref]$value) -or $value -lt 0L) { return -1L }
    return $value
}

function Test-LeanStudyText($Element, [string]$Expected) {
    return ($Element.ValueKind -eq [System.Text.Json.JsonValueKind]::String -and
        (Test-LeanExact ($Element.GetString()) $Expected))
}

function Read-LeanStudyPrice($Root, [string]$Label, [string]$StudyKind, [long]$ArchiveBytes, [string]$Digest) {
    $required = @('schema_version', 'format', 'wire_version', 'block_methods', 'metadata', 'payload', 'entries',
        'archive_bytes', 'declared_output_bytes', 'checked_member_payloads', 'compression_stream_validated',
        'source_sha256', 'destination', 'members_omitted')
    $optional = @('packed_members', 'packed_groups', 'decoded_index_bytes', 'stored_index_bytes', 'index_representation')
    if ($Root.ValueKind -ne [System.Text.Json.JsonValueKind]::Object) { return (Get-LeanStudyResult 'JSON_SYNTAX') }
    $map = Get-LeanStudyPropertyMap $Root $required $optional
    if ($null -eq $map) { return (Get-LeanStudyResult 'JSON_KEYS') }
    if ($map['block_methods'].ValueKind -ne [System.Text.Json.JsonValueKind]::Array) {
        return (Get-LeanStudyResult 'JSON_TYPES')
    }
    $methodArray = [Collections.Generic.List[object]]::new(17)
    foreach ($element in $map['block_methods'].EnumerateArray()) {
        if ($element.ValueKind -ne [System.Text.Json.JsonValueKind]::Object) {
            return (Get-LeanStudyResult 'JSON_TYPES')
        }
        $method = Get-LeanStudyPropertyMap $element @('id', 'blocks') @()
        if ($null -eq $method) { return (Get-LeanStudyResult 'JSON_KEYS') }
        if ($methodArray.Count -ge 17) { return (Get-LeanStudyResult 'METHOD_SHAPE') }
        $methodArray.Add($method)
    }
    $numbers = [ordered]@{}
    foreach ($name in @('schema_version', 'wire_version', 'entries', 'archive_bytes', 'declared_output_bytes',
            'checked_member_payloads', 'packed_members', 'packed_groups', 'decoded_index_bytes', 'stored_index_bytes')) {
        if (!$map.ContainsKey($name)) { continue }
        $value = Get-LeanStudyUInt $map[$name]
        if ($value -lt 0L) { return (Get-LeanStudyResult 'JSON_TYPES') }
        $numbers.Add($name, $value)
    }
    foreach ($name in @('format', 'metadata', 'payload', 'source_sha256', 'index_representation')) {
        if ($map.ContainsKey($name) -and $map[$name].ValueKind -ne [System.Text.Json.JsonValueKind]::String) {
            return (Get-LeanStudyResult 'JSON_TYPES')
        }
    }
    foreach ($name in @('compression_stream_validated', 'members_omitted')) {
        if ($map[$name].ValueKind -notin @([System.Text.Json.JsonValueKind]::True, [System.Text.Json.JsonValueKind]::False)) {
            return (Get-LeanStudyResult 'JSON_TYPES')
        }
    }
    $methods = [Collections.Generic.List[object]]::new(17)
    foreach ($method in $methodArray) {
        $id = Get-LeanStudyUInt $method['id']
        $count = Get-LeanStudyUInt $method['blocks']
        if ($id -lt 0L -or $count -lt 0L) { return (Get-LeanStudyResult 'JSON_TYPES') }
        $methods.Add([pscustomobject]@{ id = $id; count = $count })
    }
    $shape = Get-LeanStudyShape $Label
    if ($numbers.schema_version -ne 1L -or !(Test-LeanStudyText $map['format'] 'flzip') -or
        !(Test-LeanStudyText $map['metadata'] 'validated') -or !(Test-LeanStudyText $map['payload'] 'unchecked') -or
        $numbers.entries -ne $shape.entries -or $numbers.archive_bytes -ne $ArchiveBytes -or
        $numbers.declared_output_bytes -ne $shape.logical -or $numbers.checked_member_payloads -ne 0L -or
        $map['compression_stream_validated'].ValueKind -ne [System.Text.Json.JsonValueKind]::False -or
        $map['members_omitted'].ValueKind -ne [System.Text.Json.JsonValueKind]::True -or
        $map['destination'].ValueKind -ne [System.Text.Json.JsonValueKind]::Null -or
        !(Test-LeanStudyText $map['source_sha256'] $Digest)) { return (Get-LeanStudyResult 'SUMMARY') }
    $version = $numbers.wire_version
    $density = Test-LeanExact $StudyKind 'PACKED_DENSITY_COMPACT'
    $compactProfile = $density -or (Test-LeanExact $StudyKind 'COMPACT') -or (Test-LeanExact $StudyKind 'EXACT_DEDUP_COMPACT')
    $versions = @(3L, 5L, 6L, 16L, 17L)
    if ($density) { $versions += @(12L, 13L, 14L, 15L) }
    if ($version -notin $versions) { return (Get-LeanStudyResult 'METHOD_SHAPE') }
    $ids = @(0L, 1L, 2L, 3L, 7L, 8L)
    if ($density) { $ids += @(14L, 15L, 16L) }
    $minimum = @{ 0L = 1L; 1L = 1L; 2L = 1L; 3L = 1L; 7L = 5L; 8L = 6L; 14L = 12L; 15L = 13L; 16L = 14L }
    $total = 0L; $cpu = 0L; $last = -1L
    foreach ($method in $methods) {
        if ($method.id -notin $ids -or $method.id -le $last -or $method.count -le 0L -or
            $method.count -gt $shape.nonempty -or $version -lt $minimum[$method.id]) {
            return (Get-LeanStudyResult 'METHOD_SHAPE')
        }
        $last = $method.id
        $total += $method.count
        if ($method.id -in @(2L, 8L, 14L, 15L, 16L)) { $cpu += $method.count }
    }
    if ($total -ne $shape.nonempty) { return (Get-LeanStudyResult 'METHOD_TOTAL') }
    $packed = 0L; $groups = 0L
    $havePacked = $map.ContainsKey('packed_members'); $haveGroups = $map.ContainsKey('packed_groups')
    if ($havePacked -ne $haveGroups) { return (Get-LeanStudyResult 'PACKED_SHAPE') }
    if ($havePacked) {
        $packed = $numbers.packed_members; $groups = $numbers.packed_groups
        if (!$density -or $packed -lt 2L -or $packed -gt $shape.nonempty -or $packed -gt $cpu -or
            $groups -lt 1L -or $groups -gt $packed -or 2L * $groups -gt $packed -or
            $packed -gt 256L * $groups -or $version -notin @(16L, 17L)) {
            return (Get-LeanStudyResult 'PACKED_SHAPE')
        }
    } elseif ($version -eq 16L) { return (Get-LeanStudyResult 'PACKED_SHAPE') }
    $rawIndex = 12L + 35L * $shape.entries + $shape.paths + 18L * ($total - ($packed - $groups)) +
        8L * $groups + 4L * ($packed - $groups)
    $storedIndex = $rawIndex
    $compactCount = 0
    foreach ($name in @('decoded_index_bytes', 'stored_index_bytes', 'index_representation')) {
        if ($map.ContainsKey($name)) { $compactCount++ }
    }
    if ($compactCount -notin @(0, 3)) { return (Get-LeanStudyResult 'COMPACT_SHAPE') }
    if ($compactCount -eq 3) {
        $storedIndex = $numbers.stored_index_bytes
        if (!$compactProfile -or $version -ne 17L -or $numbers.decoded_index_bytes -ne $rawIndex -or
            $rawIndex -lt 4096L -or $rawIndex -gt 8388608L -or $storedIndex -lt 25L -or
            $storedIndex -gt $rawIndex - 1024L -or 10L * $storedIndex -gt 9L * $rawIndex -or
            (!(Test-LeanStudyText $map['index_representation'] 'plain') -and
                !(Test-LeanStudyText $map['index_representation'] 'lanes'))) {
            return (Get-LeanStudyResult 'COMPACT_SHAPE')
        }
    } elseif ($version -eq 17L) { return (Get-LeanStudyResult 'COMPACT_SHAPE') }
    $payload = $ArchiveBytes - $storedIndex - 24L
    if ($payload -lt 0L -or $payload -gt $shape.logical) { return (Get-LeanStudyResult 'PRICE') }
    return (Get-LeanStudyResult 'ACCEPT' $ArchiveBytes $payload $rawIndex $storedIndex $version $packed $groups)
}

function Get-LeanStudyPrice($Body, [string]$Label, [string]$StudyKind, $ArchiveBytes, $Digest) {
    if ($Body -isnot [byte[]] -or $Body.Length -le 0 -or $Body.Length -gt 4096 -or
        !(Test-LeanT2Integer $ArchiveBytes) -or [decimal]$ArchiveBytes -le 0 -or
        [decimal]$ArchiveBytes -gt 134217728L -or $Digest -isnot [string] -or $Digest -cnotmatch '\A[0-9a-f]{64}\z') {
        return (Get-LeanStudyResult 'CAPTURE')
    }
    $last = $Body.Length - 1
    if ($Body[$last] -ne 10) { return (Get-LeanStudyResult 'CAPTURE') }
    if ($last -gt 0 -and $Body[$last - 1] -eq 13) { $last-- }
    if ($last -lt 1) { return (Get-LeanStudyResult 'CAPTURE') }
    for ($i = 0; $i -lt $last; $i++) {
        if ($Body[$i] -lt 32 -or $Body[$i] -gt 126) { return (Get-LeanStudyResult 'CAPTURE') }
    }
    if ($Body[0] -ne 123 -or $Body[$last - 1] -ne 125) { return (Get-LeanStudyResult 'JSON_SYNTAX') }
    $text = [Text.Encoding]::ASCII.GetString($Body, 0, $last)
    $options = [System.Text.Json.JsonDocumentOptions]::new()
    $options.MaxDepth = 6
    $options.AllowTrailingCommas = $false
    $options.CommentHandling = [System.Text.Json.JsonCommentHandling]::Disallow
    Assert-LeanCondition (!$script:state.unknown -and $null -eq $script:state.studyDocument) 'STUDY_PARSER_OWNER'
    $script:state.unknown = $true
    $script:state.reason = 'STUDY_JSON_PARSE'
    try { $script:state.studyDocument = [System.Text.Json.JsonDocument]::Parse($text, $options) }
    catch {
        if ($null -eq $script:state.studyDocument -and ($_.Exception -is [System.Text.Json.JsonException] -or
                $_.Exception.InnerException -is [System.Text.Json.JsonException])) {
            $script:state.unknown = $false
            return (Get-LeanStudyResult 'JSON_SYNTAX')
        }
        throw
    }
    $script:state.reason = 'STUDY_JSON_READ'
    $result = Read-LeanStudyPrice $script:state.studyDocument.RootElement $Label $StudyKind $ArchiveBytes $Digest
    Assert-LeanCondition ($null -ne $result -and $result.reason -is [string]) 'STUDY_JSON_RESULT'
    $script:state.reason = 'STUDY_JSON_CLOSE'
    $closed = $script:state.studyDocument.Dispose()
    Assert-LeanCondition ($null -eq $closed) 'STUDY_JSON_CLOSE'
    $script:state.studyDocument = $null
    $script:state.unknown = $false
    return $result
}

function Assert-LeanStudySource($Source, [string]$Label) {
    $shape = Get-LeanStudyShape $Label
    Assert-LeanT2KeySet $Source @('files', 'directories', 'bytes', 'wireBytes', 'wireSha256', 'sameViewMarkSha256')
    Assert-LeanT2Count $Source.files $shape.files
    Assert-LeanT2Count $Source.directories $shape.dirs
    Assert-LeanT2Count $Source.bytes $shape.logical
    Assert-LeanT2Count $Source.wireBytes $shape.wireBytes
    Assert-LeanCondition ((Test-LeanExact $Source.wireSha256 $shape.wire) -and
        $Source.sameViewMarkSha256 -is [string] -and $Source.sameViewMarkSha256 -cmatch '\A[0-9a-f]{64}\z') 'STUDY_SOURCE'
}

function Assert-LeanStudyArchive($Archive, $Schema, [string]$Reason = 'STUDY_ARCHIVE') {
    Assert-LeanCondition ((Test-LeanExact $Schema 'ZIP_LEAN_PRIVATE_ARCHIVE_STRONG_R2') -and
        $Archive -is [array] -and $Archive.Count -eq 3 -and
        (Test-LeanT2Integer $Archive[0]) -and [decimal]$Archive[0] -gt 0 -and [decimal]$Archive[0] -le 134217728L -and
        $Archive[1] -is [string] -and $Archive[1] -cmatch '\A[0-9a-f]{64}\z' -and
        $Archive[2] -is [string] -and $Archive[2] -cmatch '\A[0-9a-f]{64}\z') $Reason
}

function Confirm-LeanStudyStage([string]$Label, [string]$Name) {
    Assert-LeanCondition ($Name -cmatch ('\Acase-' + [regex]::Escape($Label) + '-[a-z0-9_]{8}\z') -and
        $script:state.studyStages.Count -lt 12) 'STUDY_STAGE'
    foreach ($old in $script:state.studyStages) {
        Assert-LeanCondition (!(Test-LeanExact $old $Name)) 'STUDY_STAGE_DUPLICATE'
    }
    $script:state.studyStages.Add($Name)
}

function Enter-LeanStudyPhase([long]$Ordinal, [string]$Name, [long]$Milliseconds) {
    Assert-LeanCondition ((Test-LeanExact $Mode 'Study') -and $Ordinal -ge 45L -and $Ordinal -lt 98L -and
        $script:state.attempts -eq $Ordinal -and $script:state.knownClose -eq $Ordinal -and
        !$script:state.unknown -and $Milliseconds -in @(60000L, 120000L, 180000L)) 'STUDY_PHASE'
    $script:state.phase = $Name
    $script:state.childLimit = $Milliseconds
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'DEADLINE'
    Assert-LeanT2Capacity
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'DEADLINE'
}

function Invoke-LeanStudyPrice([string]$Name, [string]$StudyKind, [string]$ArchivePath, $ArchivePin, $ArchivePinSchema) {
    Assert-LeanStudyArchive $ArchivePin $ArchivePinSchema
    $slot = Invoke-LeanChild -Program $script:cli -Argument @('inspect', '--json', '--summary', '--expect-sha256',
        $ArchivePin[1], '--', $ArchivePath) -OutputCap 4096
    Assert-LeanCondition ($slot.capture[1].used -eq 0 -and $slot.capture[0].used -gt 0 -and
        $slot.capture[0].used -le 4096) 'STUDY_INSPECT_CAPTURE'
    $body = [byte[]]::new($slot.capture[0].used)
    [Array]::Copy($slot.capture[0].buffer, $body, $body.Length)
    $result = Get-LeanStudyPrice $body $Name $StudyKind $ArchivePin[0] $ArchivePin[1]
    Assert-LeanCondition (Test-LeanExact $result.reason 'ACCEPT') ('STUDY_INSPECT_' + $result.reason)
    [Array]::Clear($body)
    Complete-LeanChild $slot
    return $result
}

function Write-LeanStudyPrice([string]$Kind, [int]$Ordinal, [string]$Label, [string]$StudyKind, $Price) {
    Write-Output (('ZIP_T1_STUDY_PRICE_R0 {0} ordinal={1} case={2} profile={3} archiveBytes={4} payloadBytes={5} ' +
            'rawIndexBytes={6} storedIndexBytes={7} footerBytes=24 wireVersion={8} packedMembers={9} packedGroups={10} ' +
            'metadata=VALIDATED payload=VERIFIED extract=YES cpu=FORCED timing=NO raw=NO') -f $Kind, $Ordinal,
        $Label, $StudyKind, $Price.archive, $Price.payload, $Price.rawIndex, $Price.storedIndex, $Price.version,
        $Price.packed, $Price.groups)
}

function Invoke-LeanStudyNative([string]$Fixture, $Build, $Staged, $StockBefore, $GitBefore) {
    Assert-LeanCondition ($script:state.attempts -eq 45 -and $script:state.knownClose -eq 45 -and
        $script:state.completed -eq 6 -and $script:state.studyStages.Count -eq 6 -and
        $script:state.studyBaseline.Count -eq 3 -and !$script:state.unknown -and
        $script:state.elapsed.ElapsedMilliseconds -lt 600000L) 'STUDY_BASELINE'
    $script:state.stageLimit = 6600000L
    $script:state.attemptLimit = 98
    $script:state.children.Capacity = 98
    $baselineOrder = @('tiny_256', 'small_4096', 'duplicates_and_near_257')
    $baselinePrice = [Collections.Generic.List[object]]::new(3)
    for ($i = 0; $i -lt 3; $i++) {
        $label = $baselineOrder[$i]
        $row = $script:state.studyBaseline[$i]
        Assert-LeanCondition (Test-LeanExact $row.label $label) 'STUDY_BASELINE_ORDER'
        Assert-LeanStudySource $row.source $label
        Assert-LeanStudyArchive $row.archive $row.archivePinSchema
        $shape = Get-LeanStudyShape $label
        Assert-LeanCondition ($row.archive[0] -eq $shape.priorArchive -and
            $row.stage -cmatch ('\Acase-' + [regex]::Escape($label) + '-[a-z0-9_]{8}\z')) 'STUDY_BASELINE_PRICE'
        Enter-LeanStudyPhase (45L + $i) 'STUDY_BASELINE_INSPECT' 60000L
        $archivePath = $script:arena + '\' + $row.stage + '\archive.flzip'
        $price = Invoke-LeanStudyPrice $label 'BASE' $archivePath $row.archive $row.archivePinSchema
        $baselinePrice.Add($price)
        Write-LeanStudyPrice 'BASE' ($i + 1) $label 'BASE' $price
    }
    $treatment = @(
        @('tiny_256', 'COMPACT', 0, @('--compact-index')),
        @('small_4096', 'COMPACT', 1, @('--compact-index')),
        @('duplicates_and_near_257', 'EXACT_DEDUP', 2, @('--deduplicate')),
        @('duplicates_and_near_257', 'EXACT_DEDUP_COMPACT', 2, @('--deduplicate', '--compact-index')),
        @('duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 2, @('--cpu-packed', '--compact-index')),
        @('tiny_256', 'PACKED_DENSITY_COMPACT', 0, @('--cpu-packed', '--compact-index'))
    )
    $base = @('-I', '-B', $Fixture)
    $files = 0L; $logical = 0L; $completed = 0
    for ($i = 0; $i -lt 6; $i++) {
        $label = $treatment[$i][0]; $StudyKind = $treatment[$i][1]; $baseIndex = $treatment[$i][2]
        $shape = Get-LeanStudyShape $label
        $case = @($label, $shape.files, $shape.dirs, $shape.logical, $shape.wireBytes)
        $child = 48L + 8L * $i
        Enter-LeanStudyPhase $child 'STUDY_GENERATE' 60000L
        $generated = Invoke-LeanReceipt -Argument ($base + @('generate', $label))
        Assert-LeanCondition ((Test-LeanExact $generated.state 'FIXTURE_GENERATED') -and
            $generated.stage -is [string] -and
            $generated.stage -cmatch ('\Acase-' + [regex]::Escape($label) + '-[a-z0-9_]{8}\z') -and
            $generated.receiptSha256 -is [string] -and $generated.receiptSha256 -cmatch '\A[0-9a-f]{64}\z') 'STUDY_GENERATED'
        Assert-LeanStudySource $generated.source $label
        $suffix = @($label, $generated.stage, $generated.receiptSha256)
        $dir = $script:arena + '\' + $generated.stage
        $source = $dir + '\source'; $archivePath = $dir + '\archive.flzip'; $extract = $dir + '\extract'
        Enter-LeanStudyPhase ($child + 1L) 'STUDY_SOURCE_VERIFY' 60000L
        $before = Invoke-LeanReceipt -Argument ($base + 'verify-source' + $suffix)
        Assert-LeanStage $before 'verify-source' $generated.stage @('receipt.json', 'source') $generated.source $case
        Assert-LeanStudySource $before.source $label
        Enter-LeanStudyPhase ($child + 2L) 'STUDY_COMPRESS' 180000L
        $compress = @('compress', '--format', 'flzip', '--force-cpu', '--compression-level', '5',
            '--workers', '2', '--inflight', '2', '--verify-after-write') + @($treatment[$i][3]) +
            @('--output', $archivePath, '--', $source)
        Invoke-LeanProduct $compress
        Enter-LeanStudyPhase ($child + 3L) 'STUDY_ARCHIVE_CHECK' 60000L
        $checked = Invoke-LeanReceipt -Argument ($base + 'check-archive' + $suffix)
        Assert-LeanStage $checked 'check-archive' $generated.stage @('archive.flzip', 'receipt.json', 'source') `
            $generated.source $case
        Assert-LeanStudySource $checked.source $label
        Assert-LeanStudyArchive $checked.archive $checked.archivePinSchema
        $digest = $checked.archive[1]
        Enter-LeanStudyPhase ($child + 4L) 'STUDY_INSPECT' 60000L
        $price = Invoke-LeanStudyPrice $label $StudyKind $archivePath $checked.archive $checked.archivePinSchema
        Enter-LeanStudyPhase ($child + 5L) 'STUDY_VERIFY' 180000L
        Invoke-LeanProduct @('verify', '--force-cpu', '--workers', '2', '--inflight', '2',
            '--sha256', '--expect-sha256', $digest, '--', $archivePath)
        Enter-LeanStudyPhase ($child + 6L) 'STUDY_EXTRACT' 180000L
        Invoke-LeanProduct @('extract', '--force-cpu', '--workers', '2', '--inflight', '2',
            '--validate-before-publish', '--expect-sha256', $digest, '--output', $extract, '--', $archivePath)
        Enter-LeanStudyPhase ($child + 7L) 'STUDY_EXTRACT_VERIFY' 120000L
        $after = Invoke-LeanReceipt -Argument ($base + 'verify-extract' + $suffix + $digest)
        Assert-LeanStage $after 'verify-extract' $generated.stage @('archive.flzip', 'extract', 'receipt.json', 'source') `
            $generated.source $case
        Assert-LeanStudySource $after.source $label
        Assert-LeanStudySource $after.extract $label
        Assert-LeanStudyArchive $after.archive $after.archivePinSchema
        Assert-LeanCondition ((Test-LeanExact ($after.archive -join '|') ($checked.archive -join '|')) -and
            (Test-LeanExact $after.extract.wireSha256 $generated.source.wireSha256) -and
            (Test-LeanExact $script:state.studyBaseline[$baseIndex].label $label) -and
            (Test-LeanExact $script:state.studyBaseline[$baseIndex].source.wireSha256 $generated.source.wireSha256)) `
            'STUDY_EXTRACT_MISMATCH'
        Confirm-LeanStudyStage $label $generated.stage
        $files += $shape.files; $logical += $shape.logical; $completed++
        $script:state.studyCompleted = $completed
        Write-LeanStudyPrice 'TREATMENT' ($i + 1) $label $StudyKind $price
        Write-Output (('ZIP_T1_STUDY_MATCH_R0 ordinal={0} baselineArchiveBytes={1} treatmentArchiveBytes={2} ' +
                'sameWire=YES verify=YES extract=YES raw=NO') -f ($i + 1), $baselinePrice[$baseIndex].archive, $price.archive)
    }
    Enter-LeanStudyPhase 96L 'STUDY_SOURCE_REPEAT' 60000L
    $repeatSource = $script:checkout + '\tools\ci\flitzzip_lean_study_final_repeat.py'
    Assert-LeanCondition (!$script:childEnvironment.Contains('FLITZZIP_LEAN_STUDY_REPEAT_SHA')) 'STUDY_SOURCE_REPEAT'
    $null = $script:childEnvironment.Add('FLITZZIP_LEAN_STUDY_REPEAT_SHA', $script:studyRepeatStrong)
    $repeat = Invoke-LeanReceipt -Argument (@('-I', '-B', $repeatSource, 'hosted-study-repeat') +
        @($script:state.studyStages))
    $null = $script:childEnvironment.Remove('FLITZZIP_LEAN_STUDY_REPEAT_SHA')
    Assert-LeanCondition (!$script:childEnvironment.Contains('FLITZZIP_LEAN_STUDY_REPEAT_SHA')) 'STUDY_SOURCE_REPEAT'
    Assert-LeanT2KeySet $repeat @('state', 'files', 'bytes', 'fixtureSha256', 'manifestPin', 'caseCount', 'rootNames')
    Assert-LeanCondition ((Test-LeanExact $repeat.state 'HOSTED_STUDY_SOURCE_REPEAT') -and
        (Test-LeanExact $repeat.fixtureSha256 $script:fixtureStrong) -and
        (Test-LeanExact ($repeat.manifestPin -join '|') ($Staged.manifestPin -join '|'))) 'STUDY_SOURCE_REPEAT'
    Assert-LeanT2Count $repeat.files 17L
    Assert-LeanT2Count $repeat.bytes 248852L
    Assert-LeanT2Count $repeat.caseCount 12L
    Assert-LeanT2Count $repeat.rootNames 15L
    Enter-LeanStudyPhase 97L 'STUDY_BUILD_RECEIPT_POST' 120000L
    $finalBuild = Get-LeanBuildReceipt
    $stockAfter = Get-LeanPythonStock
    $gitAfter = Get-LeanGitStock
    Assert-LeanCondition ((Test-LeanStockRepeat $StockBefore $stockAfter) -and
        (Test-LeanStockRepeat $GitBefore $gitAfter 5) -and
        (Test-LeanExact $finalBuild.receipt $Build.receipt) -and (Test-LeanExact $finalBuild.inputs $Build.inputs) -and
        (Test-LeanExact $finalBuild.executable $Build.executable) -and $files -eq 5379L -and $logical -eq 11565312L -and
        $completed -eq 6 -and $script:state.studyStages.Count -eq 12 -and $script:state.attempts -eq 98 -and
        $script:state.knownClose -eq 98 -and !$script:state.unknown -and $null -eq $script:state.studyDocument -and
        $script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'STUDY_TERMINAL'
    Write-Output ('ZIP_T1_STUDY_R0 PASS bases=3 treatments=6 treatmentFiles=5379 treatmentBytes=11565312 ' +
        'children=98 knownClose=98 sourceRepeat=YES buildRepeat=YES cpu=FORCED gpu=NO timing=NO package=NO ' +
        'upload=NO user=NO physicalIdentity=UNASSESSED raw=NO')
}

function Test-LeanStudyControl {
    $guards = @(
        @('ACCEPT', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_DISABLED', @($false, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_DISABLED', @('true', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_PARENT', @($true, '0000000000000000000000000000000000000000', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_PARENT', @($true, 'AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_EVENT_PARENT', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_CONTEXT', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'pull_request', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_CONTEXT', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/other', '1', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_CONTEXT', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '2', 'Release', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_CONTEXT', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Debug', 'success', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_OUTCOME', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'skipped', 'success', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_OUTCOME', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'failure', 'success', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_OUTCOME', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'cancelled', $false, '0000000000000000000000000000000000000000')),
        @('STUDY_EXCLUSIVE', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $true, '0000000000000000000000000000000000000000')),
        @('STUDY_EXCLUSIVE', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', 'false', '0000000000000000000000000000000000000000')),
        @('STUDY_EXCLUSIVE', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa')),
        @('STUDY_EXCLUSIVE', @($true, 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'push', 'refs/heads/main', '1', 'Release', 'success', 'success', 'success', $false, $null))
    )
    foreach ($row in $guards) {
        $argv = $row[1]
        $actual = Get-LeanStudyGuardReason @argv
        Assert-LeanCondition (Test-LeanExact $actual $row[0]) 'STUDY_GUARD_CONTROL'
    }
    $controls = @(
        @('TINY_BASE', 'tiny_256', 'BASE', 26590L, 'ACCEPT', 459L, 'a8c3dd0c7fe950a187f646176159677906c38b9b609e7fe8d4231b31e42432e3',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            26590L, 5681L, 20885L, 20885L),
        @('TINY_COMPACT', 'tiny_256', 'COMPACT', 7705L, 'ACCEPT', 544L, '2d3adec4ce3b6e985510c803987917fc5f42d157d024a93e9f4abae6130c7561',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sImRlY29kZWRf' +
                'aW5kZXhfYnl0ZXMiOjIwODg1LCJzdG9yZWRfaW5kZXhfYnl0ZXMiOjIwMDAsImluZGV4X3JlcHJlc2VudGF0aW9uIjoibGFuZXMiLCJtZXRhZGF0' +
                'YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVzIjoyNzQsImFyY2hpdmVfYnl0ZXMiOjc3MDUsImRlY2xhcmVkX291' +
                'dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            7705L, 5681L, 20885L, 2000L),
        @('DUP_DEDUP', 'duplicates_and_near_257', 'EXACT_DEDUP', 582049L, 'ACCEPT', 399L, 'dc4ae88d5fdf24b4c92e995033c723fb8e9994b9a8040a1a5f10cc3aba481015',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjI1N31dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVzIjoyNjgsImFyY2hpdmVfYnl0ZXMi' +
                'OjU4MjA0OSwiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3Ry' +
                'ZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            582049L, 561152L, 20873L, 20873L),
        @('DUP_DEDUP_COMPACT', 'duplicates_and_near_257', 'EXACT_DEDUP_COMPACT', 564176L, 'ACCEPT', 485L, '30b46cb03dd8ba4c0b6f6bb533d5eaee40797b08cd9e10b2a092ea6d98b72520',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoyNTd9XSwiZGVjb2RlZF9pbmRleF9ieXRlcyI6MjA4NzMsInN0b3JlZF9pbmRleF9ieXRlcyI6MzAwMCwiaW5kZXhfcmVwcmVzZW50YXRp' +
                'b24iOiJsYW5lcyIsIm1ldGFkYXRhIjoidmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI2OCwiYXJjaGl2ZV9ieXRl' +
                'cyI6NTY0MTc2LCJkZWNsYXJlZF9vdXRwdXRfYnl0ZXMiOjEwNTI2NzIsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9z' +
                'dHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            564176L, 561152L, 20873L, 3000L),
        @('DUP_PACKED_COMPACT', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 41524L, 'ACCEPT', 543L, '6fb8821b1b624ea7203695412dc32c2876d704cb8eb1090fcaf0486210f25197',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxfSx7ImlkIjo4LCJibG9ja3MiOjI1Nn1dLCJkZWNvZGVkX2luZGV4X2J5dGVzIjoxNzMxMSwic3RvcmVkX2luZGV4X2J5dGVzIjoxNTAw' +
                'LCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwicGFja2VkX21lbWJlcnMiOjI1NiwicGFja2VkX2dyb3VwcyI6MSwibWV0YWRhdGEiOiJ2' +
                'YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6MjY4LCJhcmNoaXZlX2J5dGVzIjo0MTUyNCwiZGVjbGFyZWRfb3V0cHV0' +
                'X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            41524L, 40000L, 17311L, 1500L),
        @('TINY_PACKED_NO_COMPACT', 'tiny_256', 'PACKED_DENSITY_COMPACT', 18347L, 'ACCEPT', 435L, '9ce56c92521519ae3a64f02d7705104f3524b4e1307397a268e6f793f1952c8b',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE2LCJibG9ja19tZXRob2RzIjpbeyJpZCI6OCwiYmxv' +
                'Y2tzIjoyNTZ9XSwicGFja2VkX21lbWJlcnMiOjI1NiwicGFja2VkX2dyb3VwcyI6MSwibWV0YWRhdGEiOiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoi' +
                'dW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoxODM0NywiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjo4MzIwLCJjaGVja2Vk' +
                'X21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNf' +
                'b21pdHRlZCI6dHJ1ZX0K'),
            18347L, 1000L, 17323L, 17323L),
        @('DUP_DENSITY_NO_PACK', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 820897L, 'ACCEPT', 423L, '3361ff9894ad6a52d91e6796a13540c01d7fb4848925448c9788a84ff08f7f03',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE1LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMjl9LHsiaWQiOjE0LCJibG9ja3MiOjEyOH1dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRy' +
                'aWVzIjoyNjgsImFyY2hpdmVfYnl0ZXMiOjgyMDg5NywiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXls' +
                'b2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1' +
                'ZX0K'),
            820897L, 800000L, 20873L, 20873L),
        @('CPU_SPARSE_HISTORICAL_WIRE', 'tiny_256', 'COMPACT', 26590L, 'ACCEPT', 416L, 'c749eba6e0915f0e799c6fc41fcfada7a6c360d172c6eff1c23a236822eca73e',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjUsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjI0MH0seyJpZCI6NywiYmxvY2tzIjoxNn1dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVz' +
                'IjoyNzQsImFyY2hpdmVfYnl0ZXMiOjI2NTkwLCJkZWNsYXJlZF9vdXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjow' +
                'LCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFh' +
                'MWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            26590L, 5681L, 20885L, 20885L),
        @('NO_TERMINAL_LF', 'tiny_256', 'BASE', 26590L, 'CAPTURE', 458L, '4283d329e9a76c9e5d1f5a27ff1b4d20c818f868f1bdc15d13e3545bb3cb0a0d',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0='),
            0L, 0L, 0L, 0L),
        @('TWO_LINES', 'tiny_256', 'BASE', 26590L, 'CAPTURE', 460L, '0aab5c9137664dc2b09cda79234df11a3f73b24a401694f1a7f783d2cee96660',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0KCg=='),
            0L, 0L, 0L, 0L),
        @('NONASCII', 'tiny_256', 'BASE', 26590L, 'CAPTURE', 461L, '3b66a47b7e690132bb78058935dbf4a1be5de54baeb7c82fc69476b400056ef9',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6wq1pcCIsIndpcmVfdmVyc2lvbiI6MywiYmxvY2tfbWV0aG9kcyI6W3siaWQiOjAsImJs' +
                'b2NrcyI6MTAwfSx7ImlkIjoxLCJibG9ja3MiOjIwfSx7ImlkIjoyLCJibG9ja3MiOjEyMH0seyJpZCI6MywiYmxvY2tzIjoxNn1dLCJtZXRhZGF0' +
                'YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVzIjoyNzQsImFyY2hpdmVfYnl0ZXMiOjI2NTkwLCJkZWNsYXJlZF9v' +
                'dXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwi' +
                'c291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJk' +
                'ZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('OVERCAP', 'tiny_256', 'BASE', 26590L, 'CAPTURE', 4555L, 'cf82a90f98723091ac97e9692fe1e542d1d371f1d62cf7ad8e22296f2dfebee9',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0gICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAgICAg' +
                'ICAgICAgICAgICAgICAgICAgCg=='),
            0L, 0L, 0L, 0L),
        @('BAD_JSON', 'tiny_256', 'BASE', 26590L, 'JSON_SYNTAX', 9L, 'be6ea72b92754fa6512eb938f70bfb3bf875eda29a8c5cb06d19cd783a77dc4d',
            ('e2Jyb2tlbn0K'),
            0L, 0L, 0L, 0L),
        @('DUP_KEY', 'tiny_256', 'BASE', 26590L, 'JSON_KEYS', 478L, 'b5176741728cb932a677ba1038166ddc2203f6d8275a15eb73625359382f4cc8',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwic2NoZW1hX3ZlcnNpb24iOjEsImZvcm1hdCI6ImZsemlwIiwid2lyZV92ZXJzaW9uIjozLCJibG9ja19tZXRo' +
                'b2RzIjpbeyJpZCI6MCwiYmxvY2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9j' +
                'a3MiOjE2fV0sIm1ldGFkYXRhIjoidmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6' +
                'MjY1OTAsImRlY2xhcmVkX291dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92' +
                'YWxpZGF0ZWQiOmZhbHNlLCJzb3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFh' +
                'MWExYTFhMWExYTFhMSIsImRlc3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('EXTRA_HISTORY_KEY', 'tiny_256', 'BASE', 26590L, 'JSON_KEYS', 477L, '6779dfede15b70151a0a01f6e1111f933a2290726f1271c9a152143579538f8a',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZSwiaGlzdG9yeV91bml0cyI6MX0K'),
            0L, 0L, 0L, 0L),
        @('MISSING_KEY', 'tiny_256', 'BASE', 26590L, 'JSON_KEYS', 440L, '6e8284786efaab1dbbadcf267638bcbff273b8857dd05c1c4ca585bae4b290e0',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwibWVt' +
                'YmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('BOOL_SIZE', 'tiny_256', 'BASE', 26590L, 'JSON_TYPES', 458L, '7bead0abe80c8aa52269d657784ccfe685630e222a56c0ef4f27b120e464b4b3',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjp0cnVlLCJkZWNsYXJlZF9vdXRw' +
                'dXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291' +
                'cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0' +
                'aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('FLOAT_SIZE', 'tiny_256', 'BASE', 26590L, 'JSON_TYPES', 461L, 'a2766e6a2b885859d78e2374bf316e0958b0d38b3e511af097f7b4cab7bb05ca',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LjAsImFyY2hpdmVfYnl0ZXMiOjI2NTkwLCJkZWNsYXJlZF9v' +
                'dXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwi' +
                'c291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJk' +
                'ZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('STRING_COUNT', 'tiny_256', 'BASE', 26590L, 'JSON_TYPES', 461L, '076a9ec289a31fe04078994e4376e5ac8eb0457ba2d442fbe760e86fda89363c',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6IjI3NCIsImFyY2hpdmVfYnl0ZXMiOjI2NTkwLCJkZWNsYXJlZF9v' +
                'dXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwi' +
                'c291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJk' +
                'ZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('WRONG_DIGEST', 'tiny_256', 'BASE', 26590L, 'SUMMARY', 459L, '6a29fb4279bcc44111b5cf536d6d5b5400d8a6a41307c6afac50182d04640dd8',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiIwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('WRONG_ENTRY_COUNT', 'tiny_256', 'BASE', 26590L, 'SUMMARY', 459L, '8eaf34655423ef820ee93b7eb811378bbadb906920e1c67271a2fc929abc16d9',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6MjczLCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('WRONG_ARCHIVE_EXTENT', 'tiny_256', 'BASE', 26590L, 'SUMMARY', 459L, '6bf091d673c88b48eea50fa141224bd91af0cbd424c2cdcab44a1f8f0f6f0112',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MSwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('PAYLOAD_CHECKED', 'tiny_256', 'BASE', 26590L, 'SUMMARY', 463L, '04515c52d99f31f1f3d8bcb959e946ef0809a524194a7585eadf0c60d9489012',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoibWVtYmVyLWNoZWNrcyIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6MjY1OTAsImRlY2xhcmVk' +
                'X291dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNl' +
                'LCJzb3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIs' +
                'ImRlc3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('DESTINATION_NOT_NULL', 'tiny_256', 'BASE', 26590L, 'SUMMARY', 457L, '5d2dfceb5ffa72280877f57d9e6c695f7861cfe9e4195f45e2eb08af9c9f13f5',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOnt9LCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('MEMBERS_NOT_OMITTED', 'tiny_256', 'BASE', 26590L, 'SUMMARY', 460L, '53b7d61dcfdc899733390dcd6a584c1a154d5eb185b001a58182cf2ca4bc198c',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6ZmFsc2V9Cg=='),
            0L, 0L, 0L, 0L),
        @('GFX_METHOD_NOT_CPU_ROUTE', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 459L, 'd3fbde5f6062e75ba00438640c113cc6a671f95b349ca7076319be143cd67605',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6NCwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('METHOD_ORDER', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 459L, 'ceec155178fc35014975874d0a500b1d312b86b91ace485f00fba926daa16ee0',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjozLCJibG9j' +
                'a3MiOjE2fSx7ImlkIjoyLCJibG9ja3MiOjEyMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MCwiYmxvY2tzIjoxMDB9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('METHOD_DUPLICATE', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 459L, '1474e9549c24a019634d54d7d6d7bbd69f17c4d01dba6eeccd74279f2d3358ee',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MCwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('METHOD_ZERO_COUNT', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 457L, 'c8ce42d7b5b3c8e354d8fbe2c4135bbbae39bffda90195cf984cc77c3b284ae8',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sIm1ldGFkYXRhIjoi' +
                'dmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6MjY1OTAsImRlY2xhcmVkX291dHB1' +
                'dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJzb3Vy' +
                'Y2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRlc3Rp' +
                'bmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('METHOD_TOTAL', 'tiny_256', 'BASE', 26590L, 'METHOD_TOTAL', 458L, '58c47ea77bee1b8d2311b97ba15c4cea438171b3ea2bdc15d4819d17fac243de',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjk5fSx7ImlkIjoxLCJibG9ja3MiOjIwfSx7ImlkIjoyLCJibG9ja3MiOjEyMH0seyJpZCI6MywiYmxvY2tzIjoxNn1dLCJtZXRhZGF0YSI6' +
                'InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVzIjoyNzQsImFyY2hpdmVfYnl0ZXMiOjI2NTkwLCJkZWNsYXJlZF9vdXRw' +
                'dXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291' +
                'cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0' +
                'aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('METHOD_VERSION_MIN', 'tiny_256', 'COMPACT', 26590L, 'METHOD_SHAPE', 416L, '6ca169483d5b0b8f170ba556fd64d839ab6cbe77b59e2580bc060f6425e6bbe0',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjI0MH0seyJpZCI6NywiYmxvY2tzIjoxNn1dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVz' +
                'IjoyNzQsImFyY2hpdmVfYnl0ZXMiOjI2NTkwLCJkZWNsYXJlZF9vdXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjow' +
                'LCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFh' +
                'MWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('PACKED_PAIR_MISSING', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 41524L, 'PACKED_SHAPE', 525L, '1053816a2b8ffc5282bd7fec56736b150cab1ffdc5483c937d394d4f70f9ff93',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxfSx7ImlkIjo4LCJibG9ja3MiOjI1Nn1dLCJkZWNvZGVkX2luZGV4X2J5dGVzIjoxNzMxMSwic3RvcmVkX2luZGV4X2J5dGVzIjoxNTAw' +
                'LCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwicGFja2VkX21lbWJlcnMiOjI1NiwibWV0YWRhdGEiOiJ2YWxpZGF0ZWQiLCJwYXlsb2Fk' +
                'IjoidW5jaGVja2VkIiwiZW50cmllcyI6MjY4LCJhcmNoaXZlX2J5dGVzIjo0MTUyNCwiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjoxMDUyNjcyLCJj' +
                'aGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1l' +
                'bWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('PACKED_GROUP_GEOMETRY', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 41524L, 'PACKED_SHAPE', 541L, 'f1acf071d5d5b68ae33eeaabb1d7c5f71c12807199a8f063b54e20899ed67c60',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxfSx7ImlkIjo4LCJibG9ja3MiOjI1Nn1dLCJkZWNvZGVkX2luZGV4X2J5dGVzIjoxNzMxMSwic3RvcmVkX2luZGV4X2J5dGVzIjoxNTAw' +
                'LCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwicGFja2VkX21lbWJlcnMiOjEsInBhY2tlZF9ncm91cHMiOjEsIm1ldGFkYXRhIjoidmFs' +
                'aWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI2OCwiYXJjaGl2ZV9ieXRlcyI6NDE1MjQsImRlY2xhcmVkX291dHB1dF9i' +
                'eXRlcyI6MTA1MjY3MiwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJzb3Vy' +
                'Y2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRlc3Rp' +
                'bmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('PACKED_WHEN_FORBIDDEN', 'tiny_256', 'BASE', 26590L, 'PACKED_SHAPE', 496L, 'd282aad8f77f7aed81e592ec9bf939a2dabb58d652f3e02b40ef40e5f515f00d',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZSwicGFja2VkX21lbWJlcnMiOjIsInBhY2tlZF9ncm91cHMiOjF9Cg=='),
            0L, 0L, 0L, 0L),
        @('COMPACT_PAIR_MISSING', 'tiny_256', 'COMPACT', 7705L, 'COMPACT_SHAPE', 518L, '8e2425927cc4ff56168f5391116ccd3cc50f0ef924bc3c7b8953e1be9b33ba5d',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sImRlY29kZWRf' +
                'aW5kZXhfYnl0ZXMiOjIwODg1LCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwibWV0YWRhdGEiOiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoi' +
                'dW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjo3NzA1LCJkZWNsYXJlZF9vdXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRf' +
                'bWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFh' +
                'MWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19v' +
                'bWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('COMPACT_VERSION', 'tiny_256', 'COMPACT', 7705L, 'COMPACT_SHAPE', 543L, 'ffa143c7a115f62ff6915ae05a1618dbc0bf9ec5de785db28a69fe0bf5804507',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwiZGVjb2RlZF9p' +
                'bmRleF9ieXRlcyI6MjA4ODUsInN0b3JlZF9pbmRleF9ieXRlcyI6MjAwMCwiaW5kZXhfcmVwcmVzZW50YXRpb24iOiJsYW5lcyIsIm1ldGFkYXRh' +
                'IjoidmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6NzcwNSwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('COMPACT_RAW_MISMATCH', 'tiny_256', 'COMPACT', 7705L, 'COMPACT_SHAPE', 544L, '02cfcab7642bd3932d8aaac149463898461652c0f4539eca6cf173049be50444',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sImRlY29kZWRf' +
                'aW5kZXhfYnl0ZXMiOjIwODg0LCJzdG9yZWRfaW5kZXhfYnl0ZXMiOjIwMDAsImluZGV4X3JlcHJlc2VudGF0aW9uIjoibGFuZXMiLCJtZXRhZGF0' +
                'YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVzIjoyNzQsImFyY2hpdmVfYnl0ZXMiOjc3MDUsImRlY2xhcmVkX291' +
                'dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('COMPACT_MIN_SAVINGS', 'tiny_256', 'COMPACT', 7705L, 'COMPACT_SHAPE', 545L, 'd771d1176b65aec360ca02876efd658d9897921f976c1e644af6a6c7b93f19ea',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sImRlY29kZWRf' +
                'aW5kZXhfYnl0ZXMiOjIwODg1LCJzdG9yZWRfaW5kZXhfYnl0ZXMiOjIwODAwLCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwibWV0YWRh' +
                'dGEiOiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjo3NzA1LCJkZWNsYXJlZF9v' +
                'dXRwdXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwi' +
                'c291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJk' +
                'ZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('COMPACT_REPR', 'tiny_256', 'COMPACT', 7705L, 'COMPACT_SHAPE', 542L, '28b7e606cd9d4e0964afb40894676c1b20f9d4c2c93e8b242c599dca998dcab3',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sImRlY29kZWRf' +
                'aW5kZXhfYnl0ZXMiOjIwODg1LCJzdG9yZWRfaW5kZXhfYnl0ZXMiOjIwMDAsImluZGV4X3JlcHJlc2VudGF0aW9uIjoicmF3IiwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjo3NzA1LCJkZWNsYXJlZF9vdXRw' +
                'dXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291' +
                'cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0' +
                'aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('COMPACT_TOO_SMALL', 'tiny_256', 'COMPACT', 7705L, 'COMPACT_SHAPE', 542L, '241d5a6702def12383b66a3471e1daf319e228da3b758029db398498ca597454',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sImRlY29kZWRf' +
                'aW5kZXhfYnl0ZXMiOjIwODg1LCJzdG9yZWRfaW5kZXhfYnl0ZXMiOjI0LCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjo3NzA1LCJkZWNsYXJlZF9vdXRw' +
                'dXRfYnl0ZXMiOjgzMjAsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkIjpmYWxzZSwic291' +
                'cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTEiLCJkZXN0' +
                'aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            0L, 0L, 0L, 0L),
        @('PRICE_NEGATIVE_PAYLOAD', 'tiny_256', 'BASE', 20000L, 'PRICE', 459L, '58798b4b8f0ac5bbaa90a868aa4aa8f3d310bd6919fe09d8ee74de1c8129efbb',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyMDAwMCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('PRICE_PAYLOAD_OVER_LOGICAL', 'tiny_256', 'BASE', 30000L, 'PRICE', 459L, 'be58bf0b77756c9dad6fb718d83b5a8104771fac80c324f2e58a0d78fff73043',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjozMDAwMCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('TINY_BASE_CRLF', 'tiny_256', 'BASE', 26590L, 'ACCEPT', 460L, '4dcaf32a160357eafb78264fb5cdc7d9c48c33f2ed428a1513a91b47164f1513',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0NCg=='),
            26590L, 5681L, 20885L, 20885L),
        @('UINT_NEGATIVE_ZERO', 'tiny_256', 'BASE', 26590L, 'JSON_TYPES', 460L, '6d5e64fd4745a00198079bad5c9522d446fb2afa34d52aee3ea2f2694a542c5b',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6LTAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('UINT_SCIENTIFIC', 'tiny_256', 'BASE', 26590L, 'JSON_TYPES', 460L, '405b1fd82bbc31a732964af271ac0f44d7a5f909c4df33d8f2285a63f10e0759',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5ZTEsImRlY2xhcmVkX291' +
                'dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('UINT_NEGATIVE_ONE', 'tiny_256', 'BASE', 26590L, 'JSON_TYPES', 460L, '1e3b466173015cc19aaa89c8e3a9b2264b0163d5d162bfa87b37d5f7288af662',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6LTEsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('UINT_LEADING_ZERO', 'tiny_256', 'BASE', 26590L, 'JSON_SYNTAX', 460L, '2deb43718c80d4ca72c79bf78223349f562276642fd65af44b2de965a43ea5f8',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjMsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MDAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('PACKED_ALL_RAW', 'tiny_256', 'PACKED_DENSITY_COMPACT', 18347L, 'PACKED_SHAPE', 435L, 'f68b6c09f75ec41d8cfef79dc8e0f3389fd7eb9332e077ebbf956eb6b7da6701',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE2LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoyNTZ9XSwicGFja2VkX21lbWJlcnMiOjI1NiwicGFja2VkX2dyb3VwcyI6MSwibWV0YWRhdGEiOiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoi' +
                'dW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoxODM0NywiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjo4MzIwLCJjaGVja2Vk' +
                'X21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNf' +
                'b21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('PACKED_INSUFFICIENT_CPU', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 41524L, 'PACKED_SHAPE', 543L, '1f178f9e1674f3b35806f11753ee108267bb750e12647877d935e4da4d7dfcc7',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoyfSx7ImlkIjo4LCJibG9ja3MiOjI1NX1dLCJkZWNvZGVkX2luZGV4X2J5dGVzIjoxNzMxMSwic3RvcmVkX2luZGV4X2J5dGVzIjoxNTAw' +
                'LCJpbmRleF9yZXByZXNlbnRhdGlvbiI6ImxhbmVzIiwicGFja2VkX21lbWJlcnMiOjI1NiwicGFja2VkX2dyb3VwcyI6MSwibWV0YWRhdGEiOiJ2' +
                'YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6MjY4LCJhcmNoaXZlX2J5dGVzIjo0MTUyNCwiZGVjbGFyZWRfb3V0cHV0' +
                'X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('PACKED_MIXED_CPU_EXACT', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 41524L, 'ACCEPT', 563L, '9d544343ce50c6c694ff40f62561c9df29871b55682ca8d5a50e37dfac38effc',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxfSx7ImlkIjoyLCJibG9ja3MiOjF9LHsiaWQiOjgsImJsb2NrcyI6MjU1fV0sImRlY29kZWRfaW5kZXhfYnl0ZXMiOjE3MzExLCJzdG9y' +
                'ZWRfaW5kZXhfYnl0ZXMiOjE1MDAsImluZGV4X3JlcHJlc2VudGF0aW9uIjoibGFuZXMiLCJwYWNrZWRfbWVtYmVycyI6MjU2LCJwYWNrZWRfZ3Jv' +
                'dXBzIjoxLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRyaWVzIjoyNjgsImFyY2hpdmVfYnl0ZXMiOjQx' +
                'NTI0LCJkZWNsYXJlZF9vdXRwdXRfYnl0ZXMiOjEwNTI2NzIsImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzIjowLCJjb21wcmVzc2lvbl9zdHJlYW1f' +
                'dmFsaWRhdGVkIjpmYWxzZSwic291cmNlX3NoYTI1NiI6ImExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTEiLCJkZXN0aW5hdGlvbiI6bnVsbCwibWVtYmVyc19vbWl0dGVkIjp0cnVlfQo='),
            41524L, 40000L, 17311L, 1500L),
        @('STANDARD_DENSITY_VERSION', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 460L, 'ef973844d5e7472ff37652eaa8876fc44b9328dceb13e2d87c19d44a2c2fa951',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjEyLCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sIm1ldGFkYXRh' +
                'IjoidmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6MjY1OTAsImRlY2xhcmVkX291' +
                'dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('STANDARD_HISTORY_VERSION', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 460L, 'bc2cd38ae84c3db29bc2e1a49ba5bd0d8c65bf7eb684eaf641abdd6f51845029',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE4LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sIm1ldGFkYXRh' +
                'IjoidmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6MjY1OTAsImRlY2xhcmVkX291' +
                'dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('STANDARD_GAP_VERSION', 'tiny_256', 'BASE', 26590L, 'METHOD_SHAPE', 459L, '3d03c30fd0b94ab1c868d44e08fadcf2bb1b42d6e20ad1ba0ec6b9334a0d3054',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjQsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MiwiYmxvY2tzIjoxMjB9LHsiaWQiOjMsImJsb2NrcyI6MTZ9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            0L, 0L, 0L, 0L),
        @('DENSITY_GAP_VERSION', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 820897L, 'METHOD_SHAPE', 423L, '81a97d0ed502f7f4a704ad55677a3ca3dca6a852e08c98373fbb09fccbfd2caa',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjExLCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMjl9LHsiaWQiOjE0LCJibG9ja3MiOjEyOH1dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRy' +
                'aWVzIjoyNjgsImFyY2hpdmVfYnl0ZXMiOjgyMDg5NywiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXls' +
                'b2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1' +
                'ZX0K'),
            0L, 0L, 0L, 0L),
        @('DENSITY_HISTORY_VERSION', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 820897L, 'METHOD_SHAPE', 423L, '698d3f28891a5152e58e990d9a0cb03959510fc7eaa687838574eb8e410bc030',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE4LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMjl9LHsiaWQiOjE0LCJibG9ja3MiOjEyOH1dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRy' +
                'aWVzIjoyNjgsImFyY2hpdmVfYnl0ZXMiOjgyMDg5NywiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXls' +
                'b2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1' +
                'ZX0K'),
            0L, 0L, 0L, 0L),
        @('PACKED_VERSION_NO_PAIR', 'duplicates_and_near_257', 'PACKED_DENSITY_COMPACT', 820897L, 'PACKED_SHAPE', 423L, '5b6eebae7c0513786621d883ba409ca797396b8be9870caf2682246206f9aedf',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE2LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMjl9LHsiaWQiOjE0LCJibG9ja3MiOjEyOH1dLCJtZXRhZGF0YSI6InZhbGlkYXRlZCIsInBheWxvYWQiOiJ1bmNoZWNrZWQiLCJlbnRy' +
                'aWVzIjoyNjgsImFyY2hpdmVfYnl0ZXMiOjgyMDg5NywiZGVjbGFyZWRfb3V0cHV0X2J5dGVzIjoxMDUyNjcyLCJjaGVja2VkX21lbWJlcl9wYXls' +
                'b2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNvdXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWEx' +
                'YTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVzdGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1' +
                'ZX0K'),
            0L, 0L, 0L, 0L),
        @('COMPACT_VERSION_NO_TRIPLE', 'tiny_256', 'BASE', 26590L, 'COMPACT_SHAPE', 460L, 'a6ded11fff085cee7e01f85500b1f1bba7f4c0f729f710b18c72444eb954f43c',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjE3LCJibG9ja19tZXRob2RzIjpbeyJpZCI6MCwiYmxv' +
                'Y2tzIjoxMDB9LHsiaWQiOjEsImJsb2NrcyI6MjB9LHsiaWQiOjIsImJsb2NrcyI6MTIwfSx7ImlkIjozLCJibG9ja3MiOjE2fV0sIm1ldGFkYXRh' +
                'IjoidmFsaWRhdGVkIiwicGF5bG9hZCI6InVuY2hlY2tlZCIsImVudHJpZXMiOjI3NCwiYXJjaGl2ZV9ieXRlcyI6MjY1OTAsImRlY2xhcmVkX291' +
                'dHB1dF9ieXRlcyI6ODMyMCwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHMiOjAsImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWQiOmZhbHNlLCJz' +
                'b3VyY2Vfc2hhMjU2IjoiYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMSIsImRl' +
                'c3RpbmF0aW9uIjpudWxsLCJtZW1iZXJzX29taXR0ZWQiOnRydWV9Cg=='),
            0L, 0L, 0L, 0L),
        @('STANDARD_VERSION6', 'tiny_256', 'BASE', 26590L, 'ACCEPT', 459L, '2d422f08b7b2d05f54ae450ab085e40b765db9f72556eceb9fdb725c195b7c5a',
            ('eyJzY2hlbWFfdmVyc2lvbiI6MSwiZm9ybWF0IjoiZmx6aXAiLCJ3aXJlX3ZlcnNpb24iOjYsImJsb2NrX21ldGhvZHMiOlt7ImlkIjowLCJibG9j' +
                'a3MiOjEwMH0seyJpZCI6MSwiYmxvY2tzIjoyMH0seyJpZCI6MywiYmxvY2tzIjoxNn0seyJpZCI6OCwiYmxvY2tzIjoxMjB9XSwibWV0YWRhdGEi' +
                'OiJ2YWxpZGF0ZWQiLCJwYXlsb2FkIjoidW5jaGVja2VkIiwiZW50cmllcyI6Mjc0LCJhcmNoaXZlX2J5dGVzIjoyNjU5MCwiZGVjbGFyZWRfb3V0' +
                'cHV0X2J5dGVzIjo4MzIwLCJjaGVja2VkX21lbWJlcl9wYXlsb2FkcyI6MCwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZCI6ZmFsc2UsInNv' +
                'dXJjZV9zaGEyNTYiOiJhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExYTFhMWExIiwiZGVz' +
                'dGluYXRpb24iOm51bGwsIm1lbWJlcnNfb21pdHRlZCI6dHJ1ZX0K'),
            26590L, 5681L, 20885L, 20885L)
    )
    $accepted = 0; $refused = 0
    $digest = 'a1' * 32
    foreach ($row in $controls) {
        $body = [Convert]::FromBase64String($row[7])
        Assert-LeanCondition ($body.Length -eq $row[5] -and
            (Test-LeanExact ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant()) `
                $row[6])) 'STUDY_FIXTURE_PIN'
        $result = Get-LeanStudyPrice $body $row[1] $row[2] $row[3] $digest
        Assert-LeanCondition ((Test-LeanExact $result.reason $row[4]) -and !$script:state.unknown -and
            $null -eq $script:state.studyDocument) ('STUDY_CONTROL_' + $row[0])
        if (Test-LeanExact $result.reason 'ACCEPT') {
            Assert-LeanCondition ($result.archive -eq $row[8] -and $result.payload -eq $row[9] -and
                $result.rawIndex -eq $row[10] -and $result.storedIndex -eq $row[11]) 'STUDY_CONTROL_PRICE'
            $accepted++
        } else { $refused++ }
    }
    Assert-LeanCondition ($guards.Count -eq 17 -and $controls.Count -eq 58 -and $accepted -eq 11 -and
        $refused -eq 47) 'STUDY_CONTROL_COUNT'
    Write-Output ('ZIP_T1_STUDY_PURE_R0 PASS guard=17 positive=1 refusal=16 parser=58 positive=11 refusal=47 ' +
        'stock=NO native=NO raw=NO')
}


# Original bounded compact-index v17 read qualification. No writer/default/format change.
function Get-LeanCompact17GuardReason($Enabled, $FixedParent, $EventParent, $EventName, $RefName, $Attempt,
    $Configuration, $Checkout, $Authority, $BuildReceipt, $TierOne, $TierTwoEnabled, $TierTwoParent,
    $StudyEnabled, $StudyParent) {
    $zero = '0000000000000000000000000000000000000000'
    if ($Enabled -isnot [bool] -or !$Enabled) { return 'COMPACT17_DISABLED' }
    if ($FixedParent -isnot [string] -or $FixedParent -cnotmatch '\A[0-9a-f]{40}\z' -or
        (Test-LeanExact $FixedParent $zero)) { return 'COMPACT17_PARENT' }
    if (!(Test-LeanExact $FixedParent $EventParent)) { return 'COMPACT17_EVENT_PARENT' }
    if ($TierTwoEnabled -isnot [bool] -or $TierTwoEnabled -or !(Test-LeanExact $TierTwoParent $zero) -or
        $StudyEnabled -isnot [bool] -or $StudyEnabled -or !(Test-LeanExact $StudyParent $zero)) {
        return 'COMPACT17_EXCLUSIVE'
    }
    if (!(Test-LeanExact $EventName 'push') -or !(Test-LeanExact $RefName 'refs/heads/main') -or
        !(Test-LeanExact $Attempt '1') -or !(Test-LeanExact $Configuration 'Release')) { return 'COMPACT17_CONTEXT' }
    if (!(Test-LeanExact $Checkout 'success') -or !(Test-LeanExact $Authority 'success') -or
        !(Test-LeanExact $BuildReceipt 'success') -or !(Test-LeanExact $TierOne 'success')) {
        return 'COMPACT17_OUTCOME'
    }
    return 'ACCEPT'
}

function Get-LeanCompact17ExitReason($ModeValue, $ProgramRole, $Phase, $Ordinal, $Requested, $RowExpected) {
    if ($Requested -is [int] -and $Requested -eq 0) { return 'ACCEPT' }
    if ($Requested -is [int] -and $Requested -eq 1 -and $RowExpected -is [int] -and $RowExpected -eq 1 -and
        (Test-LeanExact $ModeValue 'Compact17') -and (Test-LeanExact $ProgramRole 'CLI') -and
        (Test-LeanExact $Phase 'COMPACT17_PRODUCT') -and $Ordinal -is [int] -and
        $Ordinal -in @(21, 22, 23, 24, 26, 27, 28, 29, 30, 31, 33, 34, 35, 36, 37, 38, 39,
            40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56)) {
        return 'ACCEPT'
    }
    return 'EXPECTED_EXIT_SCOPE'
}

function Assert-LeanCompact17ExitScope($Program, $ExpectedExit) {
    # Old modes and all old callers still require exactly zero.
    if ($ExpectedExit -is [int] -and $ExpectedExit -eq 0) { return }
    $role = 'OTHER'
    if ((Test-LeanExact $Mode 'Compact17') -and (Test-LeanExact $Program $script:cli)) { $role = 'CLI' }
    $argv = @($Mode, $role, $script:state.phase, $script:state.ordinal, $ExpectedExit, $script:state.compactExpected)
    $result = Get-LeanCompact17ExitReason @argv
    Assert-LeanCondition (Test-LeanExact $result 'ACCEPT') $result
}

function Get-LeanCompact17Frame($Body, [int]$Maximum) {
    if ($Body -isnot [byte[]] -or $Body.Length -le 1 -or $Body.Length -gt $Maximum) { return $null }
    $end = $Body.Length - 1
    if ($Body[$end] -ne 10) { return $null }
    if ($end -gt 0 -and $Body[$end - 1] -eq 13) { $end-- }
    if ($end -lt 1) { return $null }
    for ($i = 0; $i -lt $end; $i++) {
        if ($Body[$i] -lt 32 -or $Body[$i] -gt 126) { return $null }
    }
    return [Text.Encoding]::ASCII.GetString($Body, 0, $end)
}

function Test-LeanCompact17Kind($Element, [string]$Kind) {
    return (Test-LeanExact ($Element.ValueKind.ToString()) $Kind)
}

function Test-LeanCompact17Bool($Element) {
    return ($Element.ValueKind -in @([System.Text.Json.JsonValueKind]::True, [System.Text.Json.JsonValueKind]::False))
}

function Test-LeanCompact17UIntSet($Map, [string[]]$Names) {
    foreach ($name in $Names) { if ((Get-LeanStudyUInt $Map[$name]) -lt 0L) { return $false } }
    return $true
}

function Test-LeanCompact17TextSet($Map, [string[]]$Names) {
    foreach ($name in $Names) {
        if (!(Test-LeanCompact17Kind $Map[$name] 'String')) { return $false }
    }
    return $true
}

function Get-LeanCompact17InspectReason($Root, $Meta) {
    $keys = @('schema_version', 'format', 'wire_version', 'block_methods', 'metadata', 'payload', 'entries',
        'archive_bytes', 'declared_output_bytes', 'checked_member_payloads', 'compression_stream_validated',
        'source_sha256', 'destination', 'members')
    if ($Meta.version -eq 17) { $keys += @('decoded_index_bytes', 'stored_index_bytes', 'index_representation') }
    $map = Get-LeanStudyPropertyMap $Root $keys @()
    if ($null -eq $map) { return 'JSON_KEYS' }
    $numbers = @('schema_version', 'wire_version', 'entries', 'archive_bytes', 'declared_output_bytes', 'checked_member_payloads')
    $strings = @('format', 'metadata', 'payload', 'source_sha256')
    if (!(Test-LeanCompact17UIntSet $map $numbers) -or !(Test-LeanCompact17TextSet $map $strings) -or
        !(Test-LeanCompact17Bool $map['compression_stream_validated'])) { return 'JSON_TYPES' }
    if ((Get-LeanStudyUInt $map['schema_version']) -ne 1L -or
        (Get-LeanStudyUInt $map['wire_version']) -ne $Meta.version -or
        (Get-LeanStudyUInt $map['entries']) -ne 98L -or (Get-LeanStudyUInt $map['archive_bytes']) -ne $Meta.archiveBytes -or
        (Get-LeanStudyUInt $map['declared_output_bytes']) -ne 1718L -or
        (Get-LeanStudyUInt $map['checked_member_payloads']) -ne 0L -or
        !(Test-LeanStudyText $map['format'] 'flzip') -or !(Test-LeanStudyText $map['metadata'] 'validated') -or
        !(Test-LeanStudyText $map['payload'] 'unchecked') -or !(Test-LeanStudyText $map['source_sha256'] $Meta.sha256) -or
        !(Test-LeanCompact17Kind $map['compression_stream_validated'] 'False') -or
        !(Test-LeanCompact17Kind $map['destination'] 'Null')) { return 'SUMMARY' }
    if (!(Test-LeanCompact17Kind $map['block_methods'] 'Array')) { return 'JSON_TYPES' }
    if ($map['block_methods'].GetArrayLength() -ne 1) { return 'METHOD_SHAPE' }
    $method = $null
    foreach ($element in $map['block_methods'].EnumerateArray()) {
        $method = Get-LeanStudyPropertyMap $element @('id', 'blocks') @()
    }
    if ($null -eq $method) { return 'JSON_KEYS' }
    if (!(Test-LeanCompact17UIntSet $method @('id', 'blocks'))) { return 'JSON_TYPES' }
    if ((Get-LeanStudyUInt $method['id']) -ne 0L -or (Get-LeanStudyUInt $method['blocks']) -ne 96L) {
        return 'METHOD_SHAPE'
    }
    if ($Meta.version -eq 17) {
        if (!(Test-LeanCompact17UIntSet $map @('decoded_index_bytes', 'stored_index_bytes')) -or
            !(Test-LeanCompact17TextSet $map @('index_representation'))) { return 'JSON_TYPES' }
        if ((Get-LeanStudyUInt $map['decoded_index_bytes']) -ne 7209L -or
            (Get-LeanStudyUInt $map['stored_index_bytes']) -ne $Meta.storedIndex -or
            !(Test-LeanStudyText $map['index_representation'] $Meta.representation)) { return 'COMPACT_SHAPE' }
    }
    if (!(Test-LeanCompact17Kind $map['members'] 'Array') -or $map['members'].GetArrayLength() -ne 98) {
        return 'MEMBER_COUNT'
    }
    $i = 0
    foreach ($member in $map['members'].EnumerateArray()) {
        $item = Get-LeanStudyPropertyMap $member @('kind', 'path', 'size', 'destination_status') @()
        if ($null -eq $item) { return 'JSON_KEYS' }
        if (!(Test-LeanCompact17UIntSet $item @('size')) -or !(Test-LeanCompact17TextSet $item @('kind', 'path'))) {
            return 'JSON_TYPES'
        }
        $kind = 'file'; $size = 0L
        if ($i -eq 0) { $kind = 'directory'; $path = 'folder' }
        elseif ($i -eq 1) { $path = 'folder/empty.txt' }
        else {
            $index = $i - 2
            $path = 'folder/member-' + $index.ToString('D3', [Globalization.CultureInfo]::InvariantCulture) + '.bin'
            $size = if ($index -lt 10) { 17L } else { 18L }
        }
        if (!(Test-LeanStudyText $item['kind'] $kind) -or !(Test-LeanStudyText $item['path'] $path) -or
            (Get-LeanStudyUInt $item['size']) -ne $size -or
            !(Test-LeanCompact17Kind $item['destination_status'] 'Null')) { return 'MEMBER_VALUE' }
        $i++
    }
    if ($i -ne 98) { return 'MEMBER_COUNT' }
    return 'ACCEPT'
}

function Get-LeanCompact17VerifyReason($Root, $Meta) {
    $keys = @('schema_version', 'format', 'readback', 'entries', 'archive_bytes', 'decoded_bytes',
        'gpu_used', 'source_sha256', 'source_sha256_match', 'defender_scan')
    $map = Get-LeanStudyPropertyMap $Root $keys @()
    if ($null -eq $map) { return 'JSON_KEYS' }
    if (!(Test-LeanCompact17UIntSet $map @('schema_version', 'entries', 'archive_bytes', 'decoded_bytes')) -or
        !(Test-LeanCompact17TextSet $map @('format', 'readback', 'source_sha256')) -or
        !(Test-LeanCompact17Bool $map['gpu_used']) -or !(Test-LeanCompact17Bool $map['source_sha256_match'])) {
        return 'JSON_TYPES'
    }
    if ((Get-LeanStudyUInt $map['schema_version']) -ne 1L -or (Get-LeanStudyUInt $map['entries']) -ne 98L -or
        (Get-LeanStudyUInt $map['archive_bytes']) -ne $Meta.archiveBytes -or
        (Get-LeanStudyUInt $map['decoded_bytes']) -ne 1718L -or
        !(Test-LeanStudyText $map['format'] 'flzip') -or !(Test-LeanStudyText $map['readback'] 'complete') -or
        !(Test-LeanStudyText $map['source_sha256'] $Meta.sha256) -or
        !(Test-LeanCompact17Kind $map['gpu_used'] 'False') -or
        !(Test-LeanCompact17Kind $map['source_sha256_match'] 'True') -or
        !(Test-LeanCompact17Kind $map['defender_scan'] 'Null')) { return 'SUMMARY' }
    return 'ACCEPT'
}

function Get-LeanCompact17Result([string]$Reason, $RootLexemes = $null, $ReceiptSHA = $null) {
    return [pscustomobject]@{ reason = $Reason; rootLexemes = $RootLexemes; receiptSHA = $ReceiptSHA }
}

function Get-LeanCompact17StageResult($Root, [string]$Family, $Meta) {
    $keys = @('archiveCount', 'archiveBytes', 'state', 'source', 'owner', 'root')
    $final = Test-LeanExact $Family 'FINAL'
    if ($final) { $keys += @('receiptSHA', 'successTargets', 'refusedTargetsAbsent', 'restoredFiles', 'restoredBytes') }
    else { $keys += 'receipt' }
    $map = Get-LeanStudyPropertyMap $Root $keys @()
    if ($null -eq $map) { return (Get-LeanCompact17Result 'JSON_KEYS') }
    $source = Get-LeanStudyPropertyMap $map['source'] @('bytes', 'sha256') @()
    $owner = Get-LeanStudyPropertyMap $map['owner'] @('directoriesCreated', 'writesClosed', 'readsClosed', 'scansClosed') @()
    if ($null -eq $source -or $null -eq $owner) { return (Get-LeanCompact17Result 'JSON_KEYS') }
    $numbers = @('archiveCount', 'archiveBytes')
    if ($final) { $numbers += @('successTargets', 'refusedTargetsAbsent', 'restoredFiles', 'restoredBytes') }
    if (!(Test-LeanCompact17UIntSet $map $numbers) -or !(Test-LeanCompact17TextSet $map @('state')) -or
        !(Test-LeanCompact17UIntSet $source @('bytes')) -or !(Test-LeanCompact17TextSet $source @('sha256')) -or
        !(Test-LeanCompact17UIntSet $owner @('directoriesCreated', 'writesClosed', 'readsClosed', 'scansClosed'))) {
        return (Get-LeanCompact17Result 'JSON_TYPES')
    }
    $state = if ($final) { 'ZIP_COMPACT17_HOSTED_FINAL_READY' } else { 'ZIP_COMPACT17_HOSTED_STAGE_READY' }
    if ((Get-LeanStudyUInt $map['archiveCount']) -ne 31L -or (Get-LeanStudyUInt $map['archiveBytes']) -ne 95045L -or
        !(Test-LeanStudyText $map['state'] $state) -or (Get-LeanStudyUInt $source['bytes']) -ne 50862L -or
        !(Test-LeanStudyText $source['sha256'] $script:compactStrong)) { return (Get-LeanCompact17Result 'SUMMARY') }
    if ($final -and ((Get-LeanStudyUInt $map['successTargets']) -ne 17L -or
            (Get-LeanStudyUInt $map['refusedTargetsAbsent']) -ne 30L -or
            (Get-LeanStudyUInt $map['restoredFiles']) -ne 305L -or
            (Get-LeanStudyUInt $map['restoredBytes']) -ne 5349L)) { return (Get-LeanCompact17Result 'SUMMARY') }
    $counts = if ($final) { @(0, 0, 339, 37) } else { @(3, 32, 34, 3) }
    $n = 0
    foreach ($key in @('directoriesCreated', 'writesClosed', 'readsClosed', 'scansClosed')) {
        if ((Get-LeanStudyUInt $owner[$key]) -ne $counts[$n]) { return (Get-LeanCompact17Result 'OWNER_COUNT') }
        $n++
    }
    if (!(Test-LeanCompact17Kind $map['root'] 'Array') -or $map['root'].GetArrayLength() -ne 3) {
        return (Get-LeanCompact17Result 'ROOT_SHAPE')
    }
    $lexemes = [Collections.Generic.List[string]]::new(3)
    foreach ($element in $map['root'].EnumerateArray()) {
        if (!(Test-LeanCompact17Kind $element 'Number')) { return (Get-LeanCompact17Result 'ROOT_SHAPE') }
        $raw = $element.GetRawText()
        if ($raw -cnotmatch '\A(?:0|[1-9][0-9]{0,38})\z' -or
            ($raw.Length -eq 39 -and [StringComparer]::Ordinal.Compare($raw, '340282366920938463463374607431768211455') -gt 0) -or
            ($lexemes.Count -eq 1 -and (Test-LeanExact $raw '0'))) { return (Get-LeanCompact17Result 'ROOT_SHAPE') }
        $lexemes.Add($raw)
    }
    if ($final) {
        if ($null -eq $Meta.rootLexemes -or $Meta.rootLexemes.Count -ne 3) { return (Get-LeanCompact17Result 'ROOT_DRIFT') }
        for ($i = 0; $i -lt 3; $i++) {
            if (!(Test-LeanExact $lexemes[$i] $Meta.rootLexemes[$i])) { return (Get-LeanCompact17Result 'ROOT_DRIFT') }
        }
        if (!(Test-LeanStudyText $map['receiptSHA'] $Meta.receiptSHA)) { return (Get-LeanCompact17Result 'RECEIPT_PIN') }
        $sha = $map['receiptSHA'].GetString()
    } else {
        if (!(Test-LeanCompact17Kind $map['receipt'] 'Array') -or $map['receipt'].GetArrayLength() -ne 2) {
            return (Get-LeanCompact17Result 'RECEIPT_PIN')
        }
        $receipt = [Collections.Generic.List[System.Text.Json.JsonElement]]::new(2)
        foreach ($element in $map['receipt'].EnumerateArray()) { $receipt.Add($element) }
        $extent = Get-LeanStudyUInt $receipt[0]
        if ($extent -lt 1L -or $extent -gt 65536L -or !(Test-LeanCompact17Kind $receipt[1] 'String')) {
            return (Get-LeanCompact17Result 'RECEIPT_PIN')
        }
        $sha = $receipt[1].GetString()
        if ($sha -cnotmatch '\A[0-9a-f]{64}\z') { return (Get-LeanCompact17Result 'RECEIPT_PIN') }
    }
    return (Get-LeanCompact17Result 'ACCEPT' ($lexemes.ToArray()) $sha)
}

function Read-LeanCompact17Json($Body, [string]$Family, $Meta) {
    $text = Get-LeanCompact17Frame $Body 131072
    if ($null -eq $text) { return (Get-LeanCompact17Result 'FRAME') }
    if (!$text.StartsWith('{', [StringComparison]::Ordinal) -or !$text.EndsWith('}', [StringComparison]::Ordinal)) {
        return (Get-LeanCompact17Result 'JSON_SYNTAX')
    }
    $option = [System.Text.Json.JsonDocumentOptions]::new()
    $option.MaxDepth = 6
    $option.AllowTrailingCommas = $false
    $option.CommentHandling = [System.Text.Json.JsonCommentHandling]::Disallow
    Assert-LeanCondition (!$script:state.unknown -and $null -eq $script:state.compactDocument) 'COMPACT17_JSON_OWNER'
    $script:state.unknown = $true
    $script:state.reason = 'COMPACT17_JSON_PARSE'
    try { $script:state.compactDocument = [System.Text.Json.JsonDocument]::Parse($text, $option) }
    catch {
        if ($null -eq $script:state.compactDocument -and ($_.Exception -is [System.Text.Json.JsonException] -or
                $_.Exception.InnerException -is [System.Text.Json.JsonException])) {
            $script:state.unknown = $false
            return (Get-LeanCompact17Result 'JSON_SYNTAX')
        }
        throw
    }
    $script:state.reason = 'COMPACT17_JSON_READ'
    $root = $script:state.compactDocument.RootElement
    if (Test-LeanExact $Family 'INSPECT') {
        $result = Get-LeanCompact17Result (Get-LeanCompact17InspectReason $root $Meta)
    } elseif (Test-LeanExact $Family 'VERIFY') {
        $result = Get-LeanCompact17Result (Get-LeanCompact17VerifyReason $root $Meta)
    } else {
        Assert-LeanCondition ($Family -cin @('STAGE', 'FINAL')) 'COMPACT17_JSON_FAMILY'
        $result = Get-LeanCompact17StageResult $root $Family $Meta
    }
    Assert-LeanCondition ($null -ne $result -and $result.reason -is [string]) 'COMPACT17_JSON_RESULT'
    $script:state.reason = 'COMPACT17_JSON_CLOSE'
    $closed = $script:state.compactDocument.Dispose()
    Assert-LeanCondition ($null -eq $closed) 'COMPACT17_JSON_CLOSE'
    $script:state.compactDocument = $null
    $script:state.unknown = $false
    return $result
}

function Get-LeanCompact17RefusalReason($Code, $Out, $ErrorBody, $Expected) {
    if ($Code -isnot [int] -or $Code -ne 1) { return 'REFUSAL_EXIT' }
    if ($Out -isnot [byte[]] -or $Out.Length -ne 0) { return 'REFUSAL_STDOUT' }
    $text = Get-LeanCompact17Frame $ErrorBody 128
    if ($null -eq $text) { return 'REFUSAL_FRAME' }
    if (!(Test-LeanExact $text $Expected)) { return 'REFUSAL_REASON' }
    return 'ACCEPT'
}

function Get-LeanCompact17Schedule {
    [pscustomobject]@{ ordinal = 0; operation = 'inspect'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $false
        diagnostic = $null
        meta = [pscustomobject]@{ archiveBytes = 8951; sha256 = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; version = 16; storedIndex = $null; representation = $null }
        argv = @(
            'inspect', '--json', '--expect-sha256', '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77',
            '--', '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 1; operation = 'verify'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $false
        diagnostic = $null
        meta = [pscustomobject]@{ archiveBytes = 8951; sha256 = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; version = 16 }
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77', '--', '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 2; operation = 'full-extract'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:02>', '--expect-sha256',
            '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77', '--', '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 3; operation = 'selected-extract'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:03>', '--member',
            'folder/member-000.bin', '--expect-sha256', '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77', '--',
            '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 4; operation = 'selected-extract'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:04>', '--member',
            'folder/member-047.bin', '--expect-sha256', '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77', '--',
            '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 5; operation = 'selected-extract'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:05>', '--member',
            'folder/member-095.bin', '--expect-sha256', '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77', '--',
            '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 6; operation = 'selected-extract'; archive = 'v16.flzip'; bytes = 8951
        digest = '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:06>', '--member',
            'folder/empty.txt', '--expect-sha256', '651533bb9a450531438fb847db2a08792545dbabced1b460e8c7edaf24ce8c77', '--',
            '<owned-fixed-archive:v16.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 7; operation = 'inspect'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $false
        diagnostic = $null
        meta = [pscustomobject]@{ archiveBytes = 2619; sha256 = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; version = 17; storedIndex = 877; representation = 'plain' }
        argv = @(
            'inspect', '--json', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771',
            '--', '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 8; operation = 'verify'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $false
        diagnostic = $null
        meta = [pscustomobject]@{ archiveBytes = 2619; sha256 = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; version = 17 }
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--', '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 9; operation = 'full-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:09>', '--expect-sha256',
            '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--', '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 10; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:10>', '--member',
            'folder/member-000.bin', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 11; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:11>', '--member',
            'folder/member-047.bin', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 12; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:12>', '--member',
            'folder/member-095.bin', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 13; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:13>', '--member',
            'folder/empty.txt', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 14; operation = 'inspect'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $false
        diagnostic = $null
        meta = [pscustomobject]@{ archiveBytes = 2329; sha256 = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; version = 17; storedIndex = 587; representation = 'lanes' }
        argv = @(
            'inspect', '--json', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984',
            '--', '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 15; operation = 'verify'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $false
        diagnostic = $null
        meta = [pscustomobject]@{ archiveBytes = 2329; sha256 = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; version = 17 }
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--', '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 16; operation = 'full-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:16>', '--expect-sha256',
            '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--', '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 17; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:17>', '--member',
            'folder/member-000.bin', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 18; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:18>', '--member',
            'folder/member-047.bin', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 19; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:19>', '--member',
            'folder/member-095.bin', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 20; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:20>', '--member',
            'folder/empty.txt', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 21; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 1; target = $true
        diagnostic = 'error: archive member is a directory: folder'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:21>', '--member',
            'folder/', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 22; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 1; target = $true
        diagnostic = 'error: archive member not found: folder/not-present.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:22>', '--member',
            'folder/not-present.bin', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 23; operation = 'selected-extract'; archive = 'v17-plain.flzip'; bytes = 2619
        digest = '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771'; expectedExit = 1; target = $true
        diagnostic = 'error: archive member not found: folder/Member-047.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:23>', '--member',
            'folder/Member-047.bin', '--expect-sha256', '519194b17c06f073f852d5af1896440f0f8ada7410eb598180cb759bdcc0d771', '--',
            '<owned-fixed-archive:v17-plain.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 24; operation = 'verify'; archive = 'v17-plain-payload-other.flzip'; bytes = 2619
        digest = '1e61dbfff5db77cf32970266bf265e27dbd51914026737b2f0c320c05396aab7'; expectedExit = 1; target = $false
        diagnostic = 'error: CRC mismatch while verifying: folder/member-000.bin'
        meta = $null
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            '1e61dbfff5db77cf32970266bf265e27dbd51914026737b2f0c320c05396aab7', '--', '<owned-fixed-archive:v17-plain-payload-other.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 25; operation = 'selected-extract'; archive = 'v17-plain-payload-other.flzip'; bytes = 2619
        digest = '1e61dbfff5db77cf32970266bf265e27dbd51914026737b2f0c320c05396aab7'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:25>', '--member',
            'folder/member-047.bin', '--expect-sha256', '1e61dbfff5db77cf32970266bf265e27dbd51914026737b2f0c320c05396aab7', '--',
            '<owned-fixed-archive:v17-plain-payload-other.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 26; operation = 'verify'; archive = 'v17-plain-payload-target.flzip'; bytes = 2619
        digest = 'b47f57b2c1a8e092cb6904c3396489989e0b67a839affd76798a012d22b887c5'; expectedExit = 1; target = $false
        diagnostic = 'error: CRC mismatch while verifying: folder/member-047.bin'
        meta = $null
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            'b47f57b2c1a8e092cb6904c3396489989e0b67a839affd76798a012d22b887c5', '--', '<owned-fixed-archive:v17-plain-payload-target.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 27; operation = 'selected-extract'; archive = 'v17-plain-payload-target.flzip'; bytes = 2619
        digest = 'b47f57b2c1a8e092cb6904c3396489989e0b67a839affd76798a012d22b887c5'; expectedExit = 1; target = $true
        diagnostic = 'error: CRC mismatch while extracting: folder/member-047.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:27>', '--member',
            'folder/member-047.bin', '--expect-sha256', 'b47f57b2c1a8e092cb6904c3396489989e0b67a839affd76798a012d22b887c5', '--',
            '<owned-fixed-archive:v17-plain-payload-target.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 28; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 1; target = $true
        diagnostic = 'error: archive member is a directory: folder'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:28>', '--member',
            'folder/', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 29; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 1; target = $true
        diagnostic = 'error: archive member not found: folder/not-present.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:29>', '--member',
            'folder/not-present.bin', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 30; operation = 'selected-extract'; archive = 'v17-lanes.flzip'; bytes = 2329
        digest = '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984'; expectedExit = 1; target = $true
        diagnostic = 'error: archive member not found: folder/Member-047.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:30>', '--member',
            'folder/Member-047.bin', '--expect-sha256', '0286e61cc8982295ec653312a29b8fae27e355291a631cefaae2f46bbc1a7984', '--',
            '<owned-fixed-archive:v17-lanes.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 31; operation = 'verify'; archive = 'v17-lanes-payload-other.flzip'; bytes = 2329
        digest = '2ed6e3c9b2da0423658ac34fcac6f91441cd15bfc42166be109d34eb5bf5092f'; expectedExit = 1; target = $false
        diagnostic = 'error: CRC mismatch while verifying: folder/member-000.bin'
        meta = $null
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            '2ed6e3c9b2da0423658ac34fcac6f91441cd15bfc42166be109d34eb5bf5092f', '--', '<owned-fixed-archive:v17-lanes-payload-other.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 32; operation = 'selected-extract'; archive = 'v17-lanes-payload-other.flzip'; bytes = 2329
        digest = '2ed6e3c9b2da0423658ac34fcac6f91441cd15bfc42166be109d34eb5bf5092f'; expectedExit = 0; target = $true
        diagnostic = $null
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:32>', '--member',
            'folder/member-047.bin', '--expect-sha256', '2ed6e3c9b2da0423658ac34fcac6f91441cd15bfc42166be109d34eb5bf5092f', '--',
            '<owned-fixed-archive:v17-lanes-payload-other.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 33; operation = 'verify'; archive = 'v17-lanes-payload-target.flzip'; bytes = 2329
        digest = 'e9e24b8ead535f4b297e05e6c571fe75fa817c516b2a745ce0af762df79c5c93'; expectedExit = 1; target = $false
        diagnostic = 'error: CRC mismatch while verifying: folder/member-047.bin'
        meta = $null
        argv = @(
            'verify', '--json', '--force-cpu', '--expect-sha256',
            'e9e24b8ead535f4b297e05e6c571fe75fa817c516b2a745ce0af762df79c5c93', '--', '<owned-fixed-archive:v17-lanes-payload-target.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 34; operation = 'selected-extract'; archive = 'v17-lanes-payload-target.flzip'; bytes = 2329
        digest = 'e9e24b8ead535f4b297e05e6c571fe75fa817c516b2a745ce0af762df79c5c93'; expectedExit = 1; target = $true
        diagnostic = 'error: CRC mismatch while extracting: folder/member-047.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:34>', '--member',
            'folder/member-047.bin', '--expect-sha256', 'e9e24b8ead535f4b297e05e6c571fe75fa817c516b2a745ce0af762df79c5c93', '--',
            '<owned-fixed-archive:v17-lanes-payload-target.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 35; operation = 'selected-extract'; archive = 'plain-F01.flzip'; bytes = 2619
        digest = '02381a1aedbff27b03bad6a48635790edbf14afcd6da0f5dfc0acb506fda59d4'; expectedExit = 1; target = $true
        diagnostic = 'error: archive footer is missing'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:35>', '--member',
            'folder/member-047.bin', '--expect-sha256', '02381a1aedbff27b03bad6a48635790edbf14afcd6da0f5dfc0acb506fda59d4', '--',
            '<owned-fixed-archive:plain-F01.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 36; operation = 'selected-extract'; archive = 'plain-F02.flzip'; bytes = 2619
        digest = '536a0f7b913b8c7321a630bafca12ffd1843a40c84f6fbf8e393db69cdc36756'; expectedExit = 1; target = $true
        diagnostic = 'error: unsupported archive footer version'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:36>', '--member',
            'folder/member-047.bin', '--expect-sha256', '536a0f7b913b8c7321a630bafca12ffd1843a40c84f6fbf8e393db69cdc36756', '--',
            '<owned-fixed-archive:plain-F02.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 37; operation = 'selected-extract'; archive = 'plain-F03.flzip'; bytes = 2619
        digest = '385c3aaa77b2c5a8e6f4aea26efd51eb993d8ecf5b26531883b0352201081bed'; expectedExit = 1; target = $true
        diagnostic = 'error: unsupported archive footer version'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:37>', '--member',
            'folder/member-047.bin', '--expect-sha256', '385c3aaa77b2c5a8e6f4aea26efd51eb993d8ecf5b26531883b0352201081bed', '--',
            '<owned-fixed-archive:plain-F03.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 38; operation = 'selected-extract'; archive = 'plain-F04.flzip'; bytes = 2619
        digest = '7e49db3e3a389c94f46d034f285f3ea4b35576b1fdf33e3774a6dca5b1b4a465'; expectedExit = 1; target = $true
        diagnostic = 'error: archive index does not end at footer'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:38>', '--member',
            'folder/member-047.bin', '--expect-sha256', '7e49db3e3a389c94f46d034f285f3ea4b35576b1fdf33e3774a6dca5b1b4a465', '--',
            '<owned-fixed-archive:plain-F04.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 39; operation = 'selected-extract'; archive = 'plain-F05.flzip'; bytes = 2619
        digest = 'ad74c97b5ae132268ae3d40a52558db461a926e8c3171895e5b7fa4c2509a8e7'; expectedExit = 1; target = $true
        diagnostic = 'error: archive index does not end at footer'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:39>', '--member',
            'folder/member-047.bin', '--expect-sha256', 'ad74c97b5ae132268ae3d40a52558db461a926e8c3171895e5b7fa4c2509a8e7', '--',
            '<owned-fixed-archive:plain-F05.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 40; operation = 'selected-extract'; archive = 'plain-C01.flzip'; bytes = 2619
        digest = '4210dbafb797922219609cb396c2f220cd8c53dfd762dd5bc1ecb606a4a780fa'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index envelope differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:40>', '--member',
            'folder/member-047.bin', '--expect-sha256', '4210dbafb797922219609cb396c2f220cd8c53dfd762dd5bc1ecb606a4a780fa', '--',
            '<owned-fixed-archive:plain-C01.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 41; operation = 'selected-extract'; archive = 'plain-C02.flzip'; bytes = 2619
        digest = '9d7ea790e2ea551d95f9594b64d3bea2798b261dbbecb81cc45653e2777a6244'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index envelope differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:41>', '--member',
            'folder/member-047.bin', '--expect-sha256', '9d7ea790e2ea551d95f9594b64d3bea2798b261dbbecb81cc45653e2777a6244', '--',
            '<owned-fixed-archive:plain-C02.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 42; operation = 'selected-extract'; archive = 'plain-C03.flzip'; bytes = 2619
        digest = '517ca62d575fa01baf3993922e7a1e4c8767330ebe731cd4155ba9059aa88ad4'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:42>', '--member',
            'folder/member-047.bin', '--expect-sha256', '517ca62d575fa01baf3993922e7a1e4c8767330ebe731cd4155ba9059aa88ad4', '--',
            '<owned-fixed-archive:plain-C03.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 43; operation = 'selected-extract'; archive = 'plain-C04.flzip'; bytes = 2619
        digest = '7a0eff6fe6a34e3a0ab047c081965bfc1faa406a1a5da4e7ccff263a1de0ca56'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:43>', '--member',
            'folder/member-047.bin', '--expect-sha256', '7a0eff6fe6a34e3a0ab047c081965bfc1faa406a1a5da4e7ccff263a1de0ca56', '--',
            '<owned-fixed-archive:plain-C04.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 44; operation = 'selected-extract'; archive = 'plain-C05.flzip'; bytes = 2619
        digest = 'cdedc61b47052530a9e88d6c7b676c3eb884c1e7ff148b04878d296c3db57671'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:44>', '--member',
            'folder/member-047.bin', '--expect-sha256', 'cdedc61b47052530a9e88d6c7b676c3eb884c1e7ff148b04878d296c3db57671', '--',
            '<owned-fixed-archive:plain-C05.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 45; operation = 'selected-extract'; archive = 'plain-C06.flzip'; bytes = 2619
        digest = '5acf47d9b6debf7fdcf03b4cb3bed8bd87fc56d6db2e9833452d16784f442cba'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:45>', '--member',
            'folder/member-047.bin', '--expect-sha256', '5acf47d9b6debf7fdcf03b4cb3bed8bd87fc56d6db2e9833452d16784f442cba', '--',
            '<owned-fixed-archive:plain-C06.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 46; operation = 'selected-extract'; archive = 'plain-C07.flzip'; bytes = 2619
        digest = '93258f9c0203803363c908ed807e89ca4e2794141af6c85f0015c8fcd311ba65'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:46>', '--member',
            'folder/member-047.bin', '--expect-sha256', '93258f9c0203803363c908ed807e89ca4e2794141af6c85f0015c8fcd311ba65', '--',
            '<owned-fixed-archive:plain-C07.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 47; operation = 'selected-extract'; archive = 'plain-C08.flzip'; bytes = 5838
        digest = '16070056be231d9e090e13584f08df60a3b6b508fc935b281d1899626bfb5290'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:47>', '--member',
            'folder/member-047.bin', '--expect-sha256', '16070056be231d9e090e13584f08df60a3b6b508fc935b281d1899626bfb5290', '--',
            '<owned-fixed-archive:plain-C08.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 48; operation = 'selected-extract'; archive = 'plain-C09.flzip'; bytes = 2619
        digest = '5fd6af16e008f5b589fdcff7f21a62387dbeb4b85cd6e3924ca494070b55d1ca'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:48>', '--member',
            'folder/member-047.bin', '--expect-sha256', '5fd6af16e008f5b589fdcff7f21a62387dbeb4b85cd6e3924ca494070b55d1ca', '--',
            '<owned-fixed-archive:plain-C09.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 49; operation = 'selected-extract'; archive = 'plain-C10.flzip'; bytes = 2619
        digest = '34658b463bed3c2d4131d7d2f098e5164b2e7def8b35749342bddaf7d4d39da7'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index CRC differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:49>', '--member',
            'folder/member-047.bin', '--expect-sha256', '34658b463bed3c2d4131d7d2f098e5164b2e7def8b35749342bddaf7d4d39da7', '--',
            '<owned-fixed-archive:plain-C10.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 50; operation = 'selected-extract'; archive = 'plain-C11.flzip'; bytes = 2620
        digest = 'ccf5703a5e3047d262a7f0f841c243620fec507b0b1ebbf5d838fc7e276050eb'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index frame extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:50>', '--member',
            'folder/member-047.bin', '--expect-sha256', 'ccf5703a5e3047d262a7f0f841c243620fec507b0b1ebbf5d838fc7e276050eb', '--',
            '<owned-fixed-archive:plain-C11.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 51; operation = 'selected-extract'; archive = 'plain-C12.flzip'; bytes = 2619
        digest = '8890148e3e035c0778fc96ca054c0f84d8980e9a1011b45bf2c46d508e8bd937'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index decoded version differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:51>', '--member',
            'folder/member-047.bin', '--expect-sha256', '8890148e3e035c0778fc96ca054c0f84d8980e9a1011b45bf2c46d508e8bd937', '--',
            '<owned-fixed-archive:plain-C12.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 52; operation = 'selected-extract'; archive = 'plain-C13.flzip'; bytes = 2619
        digest = '881b9406e73d4159cd5c37cf10625e008f768c8b4ffe517129702d272fe22da6'; expectedExit = 1; target = $true
        diagnostic = 'error: archive contains duplicate entry path: folder/member-000.bin'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:52>', '--member',
            'folder/member-047.bin', '--expect-sha256', '881b9406e73d4159cd5c37cf10625e008f768c8b4ffe517129702d272fe22da6', '--',
            '<owned-fixed-archive:plain-C13.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 53; operation = 'selected-extract'; archive = 'lanes-L01.flzip'; bytes = 2329
        digest = '6ba927b63d6bf881bce991fd7ad81e9506760080f41f8bd4acedbfb16acde9d8'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index lane framing differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:53>', '--member',
            'folder/member-047.bin', '--expect-sha256', '6ba927b63d6bf881bce991fd7ad81e9506760080f41f8bd4acedbfb16acde9d8', '--',
            '<owned-fixed-archive:lanes-L01.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 54; operation = 'selected-extract'; archive = 'lanes-L02.flzip'; bytes = 2331
        digest = '3670e2f5bb957a54db23da26fe9bb78fcaebcfca68e794e055682d8aa4cd1f35'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index lane is incomplete'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:54>', '--member',
            'folder/member-047.bin', '--expect-sha256', '3670e2f5bb957a54db23da26fe9bb78fcaebcfca68e794e055682d8aa4cd1f35', '--',
            '<owned-fixed-archive:lanes-L02.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 55; operation = 'selected-extract'; archive = 'lanes-L03.flzip'; bytes = 2329
        digest = 'aa14084078cd78d81bd1939ec3a37a1e561215a6eaf7277a63e890b7beadc2ea'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index lane count differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:55>', '--member',
            'folder/member-047.bin', '--expect-sha256', 'aa14084078cd78d81bd1939ec3a37a1e561215a6eaf7277a63e890b7beadc2ea', '--',
            '<owned-fixed-archive:lanes-L03.flzip>'
        )
    }
    [pscustomobject]@{ ordinal = 56; operation = 'selected-extract'; archive = 'lanes-L04.flzip'; bytes = 2329
        digest = '6aa871f91ba857c0746ff964d571d5a09a2c75604aa66c32b0129605acdf6797'; expectedExit = 1; target = $true
        diagnostic = 'error: compact index frame extent differs'
        meta = $null
        argv = @(
            'extract', '--format', 'flzip', '--force-cpu',
            '--validate-before-publish', '--output', '<fresh-absent-private-destination:56>', '--member',
            'folder/member-047.bin', '--expect-sha256', '6aa871f91ba857c0746ff964d571d5a09a2c75604aa66c32b0129605acdf6797', '--',
            '<owned-fixed-archive:lanes-L04.flzip>'
        )
    }
}

function Get-LeanCompact17ControlFixture {
    # Original invented neutral fixtures only; exact compact JSON projection, no supplier data.
    $encoded = [string]::Concat([string[]]@(
        'eyJjb3VudHMiOnsiZXhwZWN0ZWRFeGl0TmVnYXRpdmUiOjcsImV4cGVjdGVkRXhpdFBvc2l0aXZlIjozLCJmcmFtaW5nIjozLCJn',
        'dWFyZE5lZ2F0aXZlIjoyMCwiZ3VhcmRQb3NpdGl2ZSI6MSwicGFyc2VyTmVnYXRpdmVFeGFjdCI6NjEsInBhcnNlclBvc2l0aXZl',
        'Ijo4LCJyZWZ1c2FsTmVnYXRpdmUiOjcsInJlZnVzYWxQb3NpdGl2ZSI6MzR9LCJleHBlY3RlZEV4aXRBZG1pc3Npb24iOlt7ImV4',
        'cGVjdCI6IkFDQ0VQVCIsIm1vZGUiOiJSdW4iLCJvcmRpbmFsIjowLCJwaGFzZSI6IlZFUklGWSIsInByb2dyYW0iOiJDTEkiLCJy',
        'ZXF1ZXN0ZWQiOjAsInJvd0V4cGVjdGVkIjpudWxsfSx7ImV4cGVjdCI6IkFDQ0VQVCIsIm1vZGUiOiJDb21wYWN0MTciLCJvcmRp',
        'bmFsIjowLCJwaGFzZSI6IkNPTVBBQ1QxN19QUk9EVUNUIiwicHJvZ3JhbSI6IkNMSSIsInJlcXVlc3RlZCI6MCwicm93RXhwZWN0',
        'ZWQiOjB9LHsiZXhwZWN0IjoiQUNDRVBUIiwibW9kZSI6IkNvbXBhY3QxNyIsIm9yZGluYWwiOjIxLCJwaGFzZSI6IkNPTVBBQ1Qx',
        'N19QUk9EVUNUIiwicHJvZ3JhbSI6IkNMSSIsInJlcXVlc3RlZCI6MSwicm93RXhwZWN0ZWQiOjF9LHsiZXhwZWN0IjoiRVhQRUNU',
        'RURfRVhJVF9TQ09QRSIsIm1vZGUiOiJSdW4iLCJvcmRpbmFsIjoyMSwicGhhc2UiOiJWRVJJRlkiLCJwcm9ncmFtIjoiQ0xJIiwi',
        'cmVxdWVzdGVkIjoxLCJyb3dFeHBlY3RlZCI6MX0seyJleHBlY3QiOiJFWFBFQ1RFRF9FWElUX1NDT1BFIiwibW9kZSI6IlQyIiwi',
        'b3JkaW5hbCI6MjEsInBoYXNlIjoiQ09NUEFDVDE3X1BST0RVQ1QiLCJwcm9ncmFtIjoiQ0xJIiwicmVxdWVzdGVkIjoxLCJyb3dF',
        'eHBlY3RlZCI6MX0seyJleHBlY3QiOiJFWFBFQ1RFRF9FWElUX1NDT1BFIiwibW9kZSI6IkNvbXBhY3QxNyIsIm9yZGluYWwiOjIx',
        'LCJwaGFzZSI6IkNPTVBBQ1QxN19QUk9EVUNUIiwicHJvZ3JhbSI6IlBZVEhPTiIsInJlcXVlc3RlZCI6MSwicm93RXhwZWN0ZWQi',
        'OjF9LHsiZXhwZWN0IjoiRVhQRUNURURfRVhJVF9TQ09QRSIsIm1vZGUiOiJDb21wYWN0MTciLCJvcmRpbmFsIjoyMSwicGhhc2Ui',
        'OiJCVUlMRF9SRUNFSVBUX1BSRSIsInByb2dyYW0iOiJDTEkiLCJyZXF1ZXN0ZWQiOjEsInJvd0V4cGVjdGVkIjoxfSx7ImV4cGVj',
        'dCI6IkVYUEVDVEVEX0VYSVRfU0NPUEUiLCJtb2RlIjoiQ29tcGFjdDE3Iiwib3JkaW5hbCI6MCwicGhhc2UiOiJDT01QQUNUMTdf',
        'UFJPRFVDVCIsInByb2dyYW0iOiJDTEkiLCJyZXF1ZXN0ZWQiOjEsInJvd0V4cGVjdGVkIjoxfSx7ImV4cGVjdCI6IkVYUEVDVEVE',
        'X0VYSVRfU0NPUEUiLCJtb2RlIjoiQ29tcGFjdDE3Iiwib3JkaW5hbCI6MjEsInBoYXNlIjoiQ09NUEFDVDE3X1BST0RVQ1QiLCJw',
        'cm9ncmFtIjoiQ0xJIiwicmVxdWVzdGVkIjoxLCJyb3dFeHBlY3RlZCI6MH0seyJleHBlY3QiOiJFWFBFQ1RFRF9FWElUX1NDT1BF',
        'IiwibW9kZSI6IkNvbXBhY3QxNyIsIm9yZGluYWwiOjIxLCJwaGFzZSI6IkNPTVBBQ1QxN19QUk9EVUNUIiwicHJvZ3JhbSI6IkNM',
        'SSIsInJlcXVlc3RlZCI6Miwicm93RXhwZWN0ZWQiOjF9XSwiZnJhbWluZyI6W3siYXBwZW5kIjoiXG4iLCJiYXNlIjoiSU5TUEVD',
        'VDAwIiwiZXhwZWN0IjoiRlJBTUUiLCJwaW4iOls4NTAwLCJhZDk5NWVlZWY4ZmIxNWNkNzI4YWFjZGQzMjgwMjU2MDU2MGZkNThh',
        'YTk3NDI5ZGRmZDM2ZWI2MWU3OGRkOGI4IiwiZjgyZTJlYjgwOGJlOTEyMTY0YzgxMDAwZjM4ZTQzM2ZhZDJhOWY0OCIsIjM5MDI2',
        'ZTMwMTUxYjU0MDI2M2UyNGZjYjAxNDA2NDQ2NGNhZmZjNzZjYjM1NDQwMzc4ZDZiNDNkZTZiYmQ2ZTYiXX0seyJhcHBlbmQiOiJc',
        'dTAwMDAiLCJiYXNlIjoiVkVSSUZZMDEiLCJleHBlY3QiOiJGUkFNRSIsInBpbiI6WzI2NCwiMzcwNzAwMTY5MTVmZGU1YjI1NDQ2',
        'ZThhYTQzNTFlNzMwY2YwZDMxZGM5ODkxOWEwYjIyYTc5ODQ0ZGE3ODlkOSIsImE3NzYxN2Q3YTI5OWQzMzJjNDIxMTMxMDA5MTFj',
        'YTg1M2I0OWQ2ZTkiLCIzN2NiNzNiMWMxYTIxNjNiYjczODMzNDg0NDUwZmI0N2I3ODMzYzdkZGFmN2EzN2U5ZDg3MGZkOWFiNjYx',
        'NTk4Il19LHsiYXBwZW5kIjoiXG4iLCJiYXNlIjoiU1RBR0UiLCJleHBlY3QiOiJGUkFNRSIsInBpbiI6WzQyNywiNWZhY2YwZjMy',
        'YTgwMzU5Nzk3YTJhYzNkOGU0NGI3NGQ1OWFlZjg4YWE5OTUxYWZlZWU3NGZkMmI0ZDdhNDk3ZCIsImQ2ZjRhZjkyZWNlODg1ODM3',
        'MTY0YzBlOTcyMWE2ODVmNDc4MmJmMTEiLCJlZmZjYmYxMDM1MGJlNDhlOGI0NGE5N2NlMDRlYjQ1NTA4Yjc1MzI1ZWVjYzhjY2Y5',
        'NTA5ZmRlM2ExYTQwN2QzIl19XSwiZ3VhcmRCYXNlIjp7ImF0dGVtcHQiOiIxIiwiYXV0aG9yaXR5Ijoic3VjY2VzcyIsImJ1aWxk',
        'UmVjZWlwdCI6InN1Y2Nlc3MiLCJjaGVja291dCI6InN1Y2Nlc3MiLCJjb25maWd1cmF0aW9uIjoiUmVsZWFzZSIsImVuYWJsZWQi',
        'OnRydWUsImV2ZW50TmFtZSI6InB1c2giLCJldmVudFBhcmVudCI6ImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWEiLCJmaXhlZFBhcmVudCI6ImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWEiLCJyZWZOYW1lIjoi',
        'cmVmcy9oZWFkcy9tYWluIiwic3R1ZHlFbmFibGVkIjpmYWxzZSwic3R1ZHlQYXJlbnQiOiIwMDAwMDAwMDAwMDAwMDAwMDAwMDAw',
        'MDAwMDAwMDAwMDAwMDAwMDAwIiwidGllck9uZSI6InN1Y2Nlc3MiLCJ0aWVyVHdvRW5hYmxlZCI6ZmFsc2UsInRpZXJUd29QYXJl',
        'bnQiOiIwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwIn0sImd1YXJkUm93cyI6W3siZXhwZWN0IjoiQUND',
        'RVBUIiwiZmllbGQiOm51bGwsInZhbHVlIjpudWxsfSx7ImV4cGVjdCI6IkNPTVBBQ1QxN19ESVNBQkxFRCIsImZpZWxkIjoiZW5h',
        'YmxlZCIsInZhbHVlIjpmYWxzZX0seyJleHBlY3QiOiJDT01QQUNUMTdfRElTQUJMRUQiLCJmaWVsZCI6ImVuYWJsZWQiLCJ2YWx1',
        'ZSI6InRydWUifSx7ImV4cGVjdCI6IkNPTVBBQ1QxN19ESVNBQkxFRCIsImZpZWxkIjoiZW5hYmxlZCIsInZhbHVlIjpudWxsfSx7',
        'ImV4cGVjdCI6IkNPTVBBQ1QxN19QQVJFTlQiLCJmaWVsZCI6ImZpeGVkUGFyZW50IiwidmFsdWUiOiIwMDAwMDAwMDAwMDAwMDAw',
        'MDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwIn0seyJleHBlY3QiOiJDT01QQUNUMTdfUEFSRU5UIiwiZmllbGQiOiJmaXhlZFBhcmVu',
        'dCIsInZhbHVlIjoiQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQUFBQSJ9LHsiZXhwZWN0IjoiQ09NUEFDVDE3',
        'X1BBUkVOVCIsImZpZWxkIjoiZml4ZWRQYXJlbnQiLCJ2YWx1ZSI6ImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYSJ9LHsiZXhwZWN0IjoiQ09NUEFDVDE3X0VWRU5UX1BBUkVOVCIsImZpZWxkIjoiZXZlbnRQYXJlbnQiLCJ2YWx1ZSI6ImJi',
        'YmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmIifSx7ImV4cGVjdCI6IkNPTVBBQ1QxN19FWENMVVNJVkUiLCJm',
        'aWVsZCI6InRpZXJUd29FbmFibGVkIiwidmFsdWUiOnRydWV9LHsiZXhwZWN0IjoiQ09NUEFDVDE3X0VYQ0xVU0lWRSIsImZpZWxk',
        'IjoidGllclR3b0VuYWJsZWQiLCJ2YWx1ZSI6ImZhbHNlIn0seyJleHBlY3QiOiJDT01QQUNUMTdfRVhDTFVTSVZFIiwiZmllbGQi',
        'OiJ0aWVyVHdvUGFyZW50IiwidmFsdWUiOiJhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhIn0seyJleHBl',
        'Y3QiOiJDT01QQUNUMTdfRVhDTFVTSVZFIiwiZmllbGQiOiJzdHVkeUVuYWJsZWQiLCJ2YWx1ZSI6dHJ1ZX0seyJleHBlY3QiOiJD',
        'T01QQUNUMTdfRVhDTFVTSVZFIiwiZmllbGQiOiJzdHVkeVBhcmVudCIsInZhbHVlIjoiYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYSJ9LHsiZXhwZWN0IjoiQ09NUEFDVDE3X0NPTlRFWFQiLCJmaWVsZCI6ImV2ZW50TmFtZSIsInZhbHVl',
        'IjoicHVsbF9yZXF1ZXN0In0seyJleHBlY3QiOiJDT01QQUNUMTdfQ09OVEVYVCIsImZpZWxkIjoicmVmTmFtZSIsInZhbHVlIjoi',
        'cmVmcy9oZWFkcy9vdGhlciJ9LHsiZXhwZWN0IjoiQ09NUEFDVDE3X0NPTlRFWFQiLCJmaWVsZCI6ImF0dGVtcHQiLCJ2YWx1ZSI6',
        'IjIifSx7ImV4cGVjdCI6IkNPTVBBQ1QxN19DT05URVhUIiwiZmllbGQiOiJjb25maWd1cmF0aW9uIiwidmFsdWUiOiJEZWJ1ZyJ9',
        'LHsiZXhwZWN0IjoiQ09NUEFDVDE3X09VVENPTUUiLCJmaWVsZCI6ImNoZWNrb3V0IiwidmFsdWUiOiJza2lwcGVkIn0seyJleHBl',
        'Y3QiOiJDT01QQUNUMTdfT1VUQ09NRSIsImZpZWxkIjoiYXV0aG9yaXR5IiwidmFsdWUiOiJmYWlsdXJlIn0seyJleHBlY3QiOiJD',
        'T01QQUNUMTdfT1VUQ09NRSIsImZpZWxkIjoiYnVpbGRSZWNlaXB0IiwidmFsdWUiOiJjYW5jZWxsZWQifSx7ImV4cGVjdCI6IkNP',
        'TVBBQ1QxN19PVVRDT01FIiwiZmllbGQiOiJ0aWVyT25lIiwidmFsdWUiOiJza2lwcGVkIn1dLCJuZWdhdGl2ZUV4YWN0UmVwbGFj',
        'ZW1lbnRzIjpbeyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiSlNPTl9LRVlTIiwiaWQiOiJOMDEiLCJu',
        'ZXciOiJcInNjaGVtYV92ZXJzaW9uXCI6MSxcInNjaGVtYV92ZXJzaW9uXCI6MSIsIm9sZCI6Ilwic2NoZW1hX3ZlcnNpb25cIjox',
        'Iiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg1MTksImM5ZTFhZDA1NTRiYWUzMDgyZTEyOWM2NWMxNmY0M2JhYWJmOTQwZWMzNzlmMDAx',
        'Y2Q4MzU5OTZlMjU4NDAwMjMiLCJhNDA0YjRmMGFiODdkOTIxODlkYjY5MzQzODEzMDQzNmVlMmNhNDc5IiwiZjMwZmExODlmMDZm',
        'NjVhZjU4MzYyODI5YmNlODFkZGNkM2UyNjczNWE3YTE3ZDhiODMwZjlhNTM5ZWE0OWRhZSJdLCJsZiI6Wzg1MTgsIjcxMGNiMzI0',
        'YjY3MmE1NTZlNzg4YjcyNWI2MGRjZGQ4MDI5OGUwYjM3OThjZjUwYmVlZjVkZTg4MDY1ZDAwOWEiLCIwNTBiZTViZDYwZWY4YjVh',
        'MmY4MGMxOGYyNDlmZWZjN2Q5YzQwMzcyIiwiYWIyYjcwZDE4NzQ1ZjllNjAyM2UxZjA3MDUyN2FjNzgyZWI1MTNhMWNmNjgwYWI4',
        'YzllYjMyN2IxN2ZiZGM0MiJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiSlNPTl9UWVBFUyIs',
        'ImlkIjoiTjAyIiwibmV3IjoiXCJzY2hlbWFfdmVyc2lvblwiOjEuMCIsIm9sZCI6Ilwic2NoZW1hX3ZlcnNpb25cIjoxIiwid2ly',
        'ZVBpbnMiOnsiY3JsZiI6Wzg1MDIsImJmZWQ0NDcwOGNkMGY1ZmM0ZjJlNjAxNGY2NGExNjVmMTY2NDQ1ZTE0YzBlNzE4ZWQ4ODdl',
        'NmEwM2FmNGMyMGUiLCJhODRiN2Q1Nzc3MTJkZjczZWFmNGRkMDQzMjU4NDJiMGYxNTZlODRhIiwiYjllN2FlMTk3ODc3YzQ4MmIy',
        'Mjc1ZmQ2YTQyYWRhNzA3NDkyMTdiYTU5YmY5YTY3MDJkM2VhNGM2OTcxNjE4YSJdLCJsZiI6Wzg1MDEsIjczMzc4MDdiZGVmYmU4',
        'MzE5NmY4YzkzNTczOGNkMGY4ZGFmNTExZWVjN2EzOTdhZWM0NDQ3NGFkYTZiMTVmOWIiLCJhN2U3NmJhNDU0NjNmMWNiM2M5MzNh',
        'YWQyOTI2Mjc1OWRhMzcxYzc5IiwiNjYzY2ZmNjc4MTNmYjI2OTQ1MzUzMWMxZjJjOWZjNTExYzA5YjZmNzJiOTMzMWJmZjJkZjc2',
        'ZjVhZmNlYzBkMSJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjAz',
        'IiwibmV3IjoiXCJzY2hlbWFfdmVyc2lvblwiOjIiLCJvbGQiOiJcInNjaGVtYV92ZXJzaW9uXCI6MSIsIndpcmVQaW5zIjp7ImNy',
        'bGYiOls4NTAwLCJhMDFhZGZmY2M2MmQ3ODExZjk4NDA2NWViMjUwOTIxZjg1ZmU3MWRkYzU0YzE4ZDU5YzcyMTFlNTUxZWY4MDUw',
        'IiwiZjJjMDRhYjExNWZjODhlYzY3OWVlMDM2NTI2MmIxYmRiNWFhYzgwNyIsIjhmNjE5MTNhNTBkZThmMTlmMTZkOGYyZjQ4ZTUy',
        'M2YyOWE3NTA4NTNmY2M1N2Q0N2NiZGUzODRiOTM1NDI2NGYiXSwibGYiOls4NDk5LCIxYmZiZWUzY2QyMWU3MjVlZDAyYzMzNTIz',
        'YWUzYjdiZmMyZDZjMTc1NjcxNzI0YjZkNzRmMmNjZWIwY2ZkMTk5IiwiNDI1NDRmZWU2OGJiNDg0NzYwYmJiZjk4NWJhZjRlNjEx',
        'MWE4ZGZkMyIsIjRkZjc1MzNiNzEyM2IyNzVhODQyYzQ5NDkzNzUxYTExNjU3Yzc4ZWNjMGJlZWM4OGNlZjFjNTZiZTMxYWEwNGUi',
        'XX19LHsiYmFzZSI6IklOU1BFQ1QwMCIsImNvdW50IjoxLCJleHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik4wNCIsIm5ldyI6Ilwi',
        'Zm9ybWF0XCI6XCJ6aXBcIiIsIm9sZCI6IlwiZm9ybWF0XCI6XCJmbHppcFwiIiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg0OTgsIjVh',
        'M2ZkZWQyMzQ3ZjlhYjdjODI0MGU3YzgxMDI0N2M0OGEzOTAwMmVmYWEzNjliMmY1YWU0OWI3ZDdlNDMyMDAiLCI2OGIzODNiYTY0',
        'ZjgwYjYxZDU1MGUyMmJlZTAxODY4ZGNmNzBiYmU1IiwiZmZiMTcwYTcwMjY0ZTcwNDA0ZTE4ZWI5OTE3NTAwOTUyZDBiNGMzNmU5',
        'MzNjZWUxNWYxZDQwNzc1YjE3OTBjYiJdLCJsZiI6Wzg0OTcsImU4ODZkMjJhMjY2YjBjMTU5YTEwYWZlYjcyNzM0MTVhOGQzZWZj',
        'Nzg1MDkzMmI5ZGFjZTMxNDJlMGIyNDZiYzYiLCI3YTcwOTc5YmY3MzdjZjc1YmMwZjA1NDZjYjJhNWE5Y2IzZmFkMDlmIiwiNWE0',
        'MGQzODlkZjhmZWExZjNmYzY1MDg1YzY0YTdiYjU5Njg1YTg2ZDAwMjMxN2RkOWY1ZTQ5NzAwZjBhZjhhMyJdfX0seyJiYXNlIjoi',
        'SU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjA1IiwibmV3IjoiXCJtZXRhZGF0YVwiOlwi',
        'dW5jaGVja2VkXCIiLCJvbGQiOiJcIm1ldGFkYXRhXCI6XCJ2YWxpZGF0ZWRcIiIsIndpcmVQaW5zIjp7ImNybGYiOls4NTAwLCI2',
        'NGU3YzRkY2JmNDE3NTczNWI2Mzc3NGI3MWIwNzEwZWY3ODIyMWIxN2ZhZThkYzg5MmFlYTdkY2FiZjBkOTIyIiwiYWRmYjA2MmNl',
        'M2VkOGIyMmMzY2E1ZDI3Njk5ODNlYzhlMjVlYTlmOSIsImRiZjAxMDA0MTlmNTc0OTY3YjU4ZThhYWVkNDkzNjc4OTU0MjBlYTY3',
        'NmQ2NDU0OThjNTEzY2ZkOGI0NGE1ZTYiXSwibGYiOls4NDk5LCI3ZmM1MDU4YzBiM2Y0NmZmOTQ2NjNjYjQ2MzkzOGI3NDhiZDBk',
        'YjhjNTZjM2E1NjliYTEwYjAyODY2ZmVkNzI1IiwiYjhjMWFlNmU5ZDYxYzIzNTcwMTUwNWMwYTI5YzhmOWNhZjM4NTM0MCIsIjMy',
        'MjQ1NWFkZTMyOGJjZmNjYzM3ZjVjY2ZkNzBkMTZhNjliNzQzNjg4MDVmM2Q4ZWRkMzI4OWY0ZjkwYmEyZDIiXX19LHsiYmFzZSI6',
        'IklOU1BFQ1QwMCIsImNvdW50IjoxLCJleHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik4wNiIsIm5ldyI6IlwicGF5bG9hZFwiOlwi',
        'bWVtYmVyLWNoZWNrc1wiIiwib2xkIjoiXCJwYXlsb2FkXCI6XCJ1bmNoZWNrZWRcIiIsIndpcmVQaW5zIjp7ImNybGYiOls4NTA0',
        'LCI0ZTY0NmVkYjllMDA0Mzg2ZWVlN2FkMzhjZWMzMGNkYzFlNzQ5YmI2MjZhNzdhYWU3MzgwNGE1ZGY0ZTA2MWEzIiwiMzZhZTFk',
        'NmFiMTM1OTg2ZjVhODM2ZGZmYTU0YTE1OTU1YTVmODM3OCIsImMxYzM3ZTZhYzcwMTNlN2M2OTM5YjlmOTI5Mzk4MGQ5MzkwMzkz',
        'NDY1OGYxNGI3NTEzNTAyZTU3N2ZiZTQ4ZjIiXSwibGYiOls4NTAzLCI0MWQwOTQwYjY2YTcwODc3NWU2MTdjM2RjYWZmYzUwODAz',
        'NDQ4MTVkYTlhNzE3MzZjN2ZlYWM1MDU5MjliZDFjIiwiMzIzMjU3OGVmYjU5NTI4MThlMTVmNzMyZWFjMTAwYWExMDVlMTY4NiIs',
        'ImE2MWM5YTVhYmNkN2M3MzRhMzkzNTQ1YTU5MjVmNDQyMDNkYWQ4MDhlNGQ2YjkwMTNjNmZmNDY0NTFmZTQ4YWQiXX19LHsiYmFz',
        'ZSI6IklOU1BFQ1QwMCIsImNvdW50IjoxLCJleHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik4wNyIsIm5ldyI6IlwiZW50cmllc1wi',
        'Ojk3Iiwib2xkIjoiXCJlbnRyaWVzXCI6OTgiLCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwMCwiMjdiOTAwYmUzYzA1YmRhYWY2OThl',
        'MDI4NDkwYTI1NmU3YWU5MDAyOGRhYTE3MGNkOGNkODAzMzQ3YmVhNzgwMiIsIjJhMDEyMTk5MzZhZjMwOTRkMjI2MDc4MmM0NDJm',
        'MTA3NzgyMTk0NGIiLCI0ZjBiNGI1OWYwZDAzNDMyMjY2NDdhNDBkMjNhMmNkZmZkNzI3ZTBjNDA0NGQxNWZkNzJkYmIzOTY0Y2Ji',
        'OGRkIl0sImxmIjpbODQ5OSwiNWQxMTcxOGU4ZWVhZTc5YTkwOTFmMjZjYjliZjVhNzRiMmY1MjhkZWQ5OTllM2NiMjU3MzE1N2Zj',
        'ZDc5NWNjYSIsIjRjZmRjODIzMDdmY2ZlYjhmYjY5ZmFiYWEyMmI1YzYwODA4ZWYwNjAiLCI4NDdiMjQwNjg2N2ZlOGI0NWQ0N2Zk',
        'MDA3ZDA1OWJmZTJlZGZlMWNkYzg0Y2U1OWQ2YzViNzI5ZmRiYTE4MjM5Il19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6',
        'MSwiZXhwZWN0ZWQiOiJTVU1NQVJZIiwiaWQiOiJOMDgiLCJuZXciOiJcImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzXCI6MSIsIm9s',
        'ZCI6IlwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHNcIjowIiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg1MDAsIjYzZWZiZDc1YzQzYTc2',
        'N2I0ZjM2NDQ1ZGM0NDNkNjBhMTA0MjVlOWIwYWQ3OGYyMGUyNjg3MDQxYmQzMDE4YzIiLCIyYjUyMDc2NzBhNDc5OGQ3ZWIzZTdi',
        'NGE2NTNkM2EwNThiZWE2N2E0IiwiNmRhYmY4MTZkZmRlYjcxNzRlNTM2MDVkODk3ZDZlZjcxYmZlZTgzOTZjYjQyN2M2ODg4NmU1',
        'YmRmMGZhODM2OSJdLCJsZiI6Wzg0OTksImM2MDg5ZDQzYjJjMzZiOWQ0NjcxZjNlZTM5YjA1MGU5OGFhYjU4NTA1NzMxYzcwNDRm',
        'MDU2NmUwN2RhMzU0NmUiLCJjZGY1NWU0ODIyYjZhMTc1MWZhNjBmYWQzOTgzNjVmYTdlMjllYmZhIiwiNmEzZDAwYTY2NzMwYjk3',
        'YTlkYTg3MTQ4NGYyNjdkZDllYjdjMDEzMzlhZjgwNjAyNzM4NWE0ZWQ5ZjQ5Y2JkZSJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwi',
        'Y291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjA5IiwibmV3IjoiXCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRh',
        'dGVkXCI6dHJ1ZSIsIm9sZCI6IlwiY29tcHJlc3Npb25fc3RyZWFtX3ZhbGlkYXRlZFwiOmZhbHNlIiwid2lyZVBpbnMiOnsiY3Js',
        'ZiI6Wzg0OTksIjM3MWZjZWE2ZGQyMjcxM2M1MGNmOTkyOTlhM2YyM2U3YmIxYjk1Zjg1ZDY3OTMzYWI3MjA5YTE0MmZmNDI1Yzgi',
        'LCJlZjhjY2FiNDYyZTcxMzBkMjIwMDliZjg5ZTliMDNmNmE1NjQyMDFiIiwiNTg5OGYyMDQ1ZTQxNGJmMTkzMjU0OGI3ZDFhNGM3',
        'N2Q4YTk5MDJjOGQ4ZjdiMGFlNTI1ZDUyYzY0MWVkYmEzMiJdLCJsZiI6Wzg0OTgsIjgwZDUzYmZiYjMzYTgwZWVmZjM2NzA5Y2Rm',
        'ZGExMDIwNzEwYTg1MTExNjQxOWJjMjlmMmIxZTY1MzQ2ODBjZDEiLCIyYzNmNGQ4YzYwYjIwNjQ3ZjNiMTBiYmI5NTNkOTlhMDky',
        'N2FkM2MwIiwiZjA2NzA4ZGNlNTVlMzNjZDQ0MGE0ZGJhOGM2YjYzMDhhMmM4ODQyNDljNzkwOWEzYjFiYTgwZjY1ODNmYjA5YyJd',
        'fX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjEwIiwibmV3IjoiXCJz',
        'b3VyY2Vfc2hhMjU2XCI6XCIwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAwMDAw',
        'MDAwMDAwXCIiLCJvbGQiOiJcInNvdXJjZV9zaGEyNTZcIjpcIjY1MTUzM2JiOWE0NTA1MzE0MzhmYjg0N2RiMmEwODc5MjU0NWRi',
        'YWJjZWQxYjQ2MGU4YzdlZGFmMjRjZThjNzdcIiIsIndpcmVQaW5zIjp7ImNybGYiOls4NTAwLCJmNzUxNzhlMDA0NjBmNWIxZTZj',
        'MzI0ZTIzNzZkYWY2M2I5N2RhYTJjNjIzYzdjYjE3NDBhM2E2MmNlZTg5N2RmIiwiMGE2MWQwYzM1OGIyOGQ0MmMxOTI4ZWFmZDQ0',
        'OTViNzg2YWU1MDIwOSIsIjFiZjJjMzlmMTFkMzc0YTU5MjYyYzY5Y2VjMGNhODkwNzU0YjU5NGYyZjcxNGMzNGZlMDZhYmUxMjQ3',
        'Njg4MGUiXSwibGYiOls4NDk5LCJmZGExYTYxYzBlY2E1NmE2NDUyZTQ0ZmIyZWJkM2I4NzFlOTZkYjlhZGE0MDAyNzUyOTk2ZjZk',
        'YjY5OTZlNGQxIiwiMDQ4ZjQ3NzYzMmE1ZDdhMjY4NTE1YTc0ZDg5Njk3ZmZiYjgyYWYxZCIsIjMxZmUzZDAxOTMzOWRlODZlNjRl',
        'ODk4Zjg5Zjc5Y2FkZjIyOWZlN2Y4MDlhMTIwNmQzNjczNTIwZTVlYTE4ZmMiXX19LHsiYmFzZSI6IklOU1BFQ1QwMCIsImNvdW50',
        'IjoxLCJleHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik4xMSIsIm5ldyI6IlwiZGVzdGluYXRpb25cIjp7fSxcIm1lbWJlcnNcIiIs',
        'Im9sZCI6IlwiZGVzdGluYXRpb25cIjpudWxsLFwibWVtYmVyc1wiIiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg0OTgsImNlZTM3OTIy',
        'M2M5NDBjNGRhYzY0NDBlOGQwNzU2ODQxYWE3ODA5NGNhOTk2OGI5M2Y5ZWUwOGE5YTE4YWI3MjgiLCJiNmM3NGQyNWMyMzhlZTI1',
        'NmFmNThlNWFkYjMwMWU4ZThhMjYwNmU1IiwiODljMTlmOTUxMDM4Y2Q1OGUzNTliZDUwOTVhNzFjZTNhMWZiZTY4YjQ5NGI0N2Qz',
        'Y2Q5MTllZjE1NzFiNmNiMSJdLCJsZiI6Wzg0OTcsIjMyOThkYmE0NGQ2YjhjZWRkMWY0MzBiYjZjNmM4YWVhZjExYTUzM2I5MzBl',
        'MDZiMmQ2Mzg0NGNhNGVlNzM2ZDkiLCIxNTY5ZjFhZTVlMTYzNmQwNDBmZTRkODNlZWE1NzllNzNjNmUyMzZhIiwiYzVlYzlmNTdj',
        'NWExYzYyMGRkY2ZhMmNhYzE1YzhkNjMyNjNlMGQ1MjcwYzFmNjRkMTM2ZTQ1YjVmNzAwZjg1OSJdfX0seyJiYXNlIjoiSU5TUEVD',
        'VDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjEyIiwibmV3IjoiXCJ3aXJlX3ZlcnNpb25cIjoxNyIs',
        'Im9sZCI6Ilwid2lyZV92ZXJzaW9uXCI6MTYiLCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwMCwiMmQxYmVjZmNkMGUxMWUxMWUyYTI1',
        'YzA4MmMxZGQ5MWIwNGEzNDliNzhkMDlmODUyNTQ3Y2NiNmIwMzRkYTUyYiIsImRjMmM5NTZlODYyODY5ZmViMDA1MmIxMGFjMmFm',
        'OWViZmVjODQ2YTgiLCJiNTc3NmY2NTg0NTg5NzllNTcwNmMwOWJjZGUyMTU1MTQyYTdlNGQwN2UwOTkzNmU0ZTA2OTgwZGRhY2Rj',
        'NDU4Il0sImxmIjpbODQ5OSwiZDRkNGU1NTBiMTI1NTVkOWVkMmM3MWFhZGFkNjJmY2E5ZWI3ODIzNjk3MTdhYjExMDA4YjdlOTRl',
        'ZjljOGFiYiIsIjIzY2NlM2ZlYzg1YjRkNzQxMDZlZTY1M2NlMDRmNjAzNzE1NWExNmQiLCI1ZmZlYTA5NTdmOTRlZmZhNzMwMDMy',
        'NzFhNzVlNjIwMDkzOGEzMzk2ZmQ5YzcwOWMwODYzNDI1NDc2NGJlYmVlIl19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6',
        'MSwiZXhwZWN0ZWQiOiJNRVRIT0RfU0hBUEUiLCJpZCI6Ik4xMyIsIm5ldyI6IlwiYmxvY2tfbWV0aG9kc1wiOlt7XCJpZFwiOjAs',
        'XCJibG9ja3NcIjo5NX1dIiwib2xkIjoiXCJibG9ja19tZXRob2RzXCI6W3tcImlkXCI6MCxcImJsb2Nrc1wiOjk2fV0iLCJ3aXJl',
        'UGlucyI6eyJjcmxmIjpbODUwMCwiOTgwNDlhMGE2Y2UwMjg5NDRkOGRiMDFkMTVkNjkwYmI1MTA0NTg4ZGY2NDYxMTA0MDk0YTM0',
        'M2NjYjc1Y2ZlNiIsIjFjNmNmMjkwYzVkYTRiODI0MjE5MWQ5Yzk0ZDUyZjQ5YjAxZDljMjciLCIyNjdkYTA1OTFlNGQ0NGYyYTcw',
        'NzAxNjMyZjBlZWUyN2U0NWVmZWNkNjkyOWQxNTQ0NWQwNDAxZjAxY2M1ZjUwIl0sImxmIjpbODQ5OSwiM2I3YzA2MDI4YzI3ODAx',
        'YTNiMWMxMDZiMGFiZTUyMGUyNTM4ZTUzY2NkYTYzYjUwMmRkZWIzNTcwMDMyYzg3MiIsIjk2NjA5MzYzMDU3YTA3Zjk1ODZlZGM1',
        'MWVmMTFmOTQ3ODYyNTQwZWIiLCIzNzE1YTA5NGUzYWVjYTAyYTE3ZGJkNjdjY2IzYzBiMDViMTlmYWM5YmFhZjUwNTM1NTIzMjg1',
        'OTliYWM3Mzc0Il19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX1RZUEVTIiwiaWQiOiJO',
        'MTQiLCJuZXciOiJcImJsb2NrX21ldGhvZHNcIjpbe1wiaWRcIjpcIjBcIixcImJsb2Nrc1wiOjk2fV0iLCJvbGQiOiJcImJsb2Nr',
        'X21ldGhvZHNcIjpbe1wiaWRcIjowLFwiYmxvY2tzXCI6OTZ9XSIsIndpcmVQaW5zIjp7ImNybGYiOls4NTAyLCIzNTEyY2Y1MTRj',
        'NzdkYTExNTFhYWNkODQ0MWIxZDdlZDJjYzMxNGQwNmY1ZGIwNmFiZmUyNWRlMDZmMzIzMTU3IiwiNGFjMmE1ZTNlYTY2MmIzZTU2',
        'NzUxMGI1MjBmNzc2YWEyMzgxNTQ1MyIsImFlMGQ1ZjdmZDA0ZWJhOTczNTgzNDRjYzY0YjkxOTIwNGQ5MWViNzgzNGRjMWUxZjRl',
        'NmY3NDBiNzNhM2EzOTUiXSwibGYiOls4NTAxLCIxODQ4MzU4MDk0NjdhZmU4Njg1MGU0NGU0ZDM2ZGY3MDA3MDcxZTBmYjlmYjI4',
        'MzJmYTRjM2I2ZmM2ZmJlNzQ0IiwiOTRhM2ExYmQ1ZDQ4ZTA4NmMzNjIxZDE3YjRhZmI1ZDAyYWRhOTcyMCIsIjU4YmJhODc2YzE5',
        'MWI2MmZhN2MzOWU5ZjM2NDQ0ZDFiNzE1ZWU5YmZkMzRiZTk2NTI5MjgwODQ3ZDE3ZTQzOTQiXX19LHsiYmFzZSI6IklOU1BFQ1Qw',
        'MCIsImNvdW50IjoxLCJleHBlY3RlZCI6IkpTT05fS0VZUyIsImlkIjoiTjE1IiwibmV3IjoiXCJibG9ja19tZXRob2RzXCI6W3tc',
        'ImlkXCI6MCxcImlkXCI6MCxcImJsb2Nrc1wiOjk2fV0iLCJvbGQiOiJcImJsb2NrX21ldGhvZHNcIjpbe1wiaWRcIjowLFwiYmxv',
        'Y2tzXCI6OTZ9XSIsIndpcmVQaW5zIjp7ImNybGYiOls4NTA3LCIzNWVlNTJmMTA2Y2FhNjhhOWMwMjg3MDIwN2JhYzkyMjE5ZWU0',
        'YzVkYWU1ZDRhYTBmYTJmNzBkM2QxMDBjMjI0IiwiYjJkZjU2ZGJlNmFlYzA2NzM4Nzg2NDJhMGIxNjUwOWVkOGMzOGUzOSIsIjlj',
        'YTRlM2Y1NTY0Mzg1ZmUwMTQ4NDU2YTY2ODJkNDk1OWIzN2QxNTEyYjNmMTBhNWE4ZTMyMDAxZGE4NDc3NDkiXSwibGYiOls4NTA2',
        'LCIzZGRkMDVhNjM5OGJjYTY5ZmJkM2QxMGEzMjQ4MmQxM2E0MjFlYzllMjM1M2EyZDM1ZmI0MmIyMzhiMTE0ZGNhIiwiMTU3NTli',
        'MWNkNzdhZDM1NzIyMjNmNTdhMjJlYmE4YmZiM2U5YTk0MSIsIjhmZjM2OWQ2YzRhNzIxNDcwYTkzNjdmNTQzOWM4ZTEyNDE3Nzc0',
        'Y2NhM2Y2NjYyZDUxZTI3YWQ2NWFjNzdlM2QiXX19LHsiYmFzZSI6IklOU1BFQ1QwMCIsImNvdW50IjoxLCJleHBlY3RlZCI6Ik1F',
        'VEhPRF9TSEFQRSIsImlkIjoiTjE2IiwibmV3IjoiXCJibG9ja19tZXRob2RzXCI6W3tcImlkXCI6MSxcImJsb2Nrc1wiOjk2fV0i',
        'LCJvbGQiOiJcImJsb2NrX21ldGhvZHNcIjpbe1wiaWRcIjowLFwiYmxvY2tzXCI6OTZ9XSIsIndpcmVQaW5zIjp7ImNybGYiOls4',
        'NTAwLCIyZWNiMjI3NzgxY2YzNzRlZTQ1ZTYyMmE5OTkwMWIzNWFjYjM5MzAzMDJlZWIzNzA1M2RiM2U4NmIzN2EyOGVhIiwiMzE5',
        'Yjk0ZmU1YzUxODYyZjhiNDg1Y2ZhZTRkZWFiOTQ3NDVjM2M1NCIsImIyZWYyNWE5MDIzZjNiNGY0ZGE5MTQ4Y2YzNzY4ZGVhZGFh',
        'ZDg3M2IzZDdmOTI3MTc1MGRiZTg0YjczM2IzYWYiXSwibGYiOls4NDk5LCI5NmIwMDUyNmE4ZmQ4Y2E3ZmQ3OTJhOTExYjI5NzM4',
        'Y2QzODAwNDdkNWY1YjFkY2Y3YWJkNDUyODQxZGFmYzVlIiwiZGRkMDI1MDEzMGYzZDYzMDQwYWU4ZDQ1ZmU1N2IzYzEzZjcyNTI5',
        'MSIsIjk2NjY3Y2U5ODIxMWY1MjRkY2M3NTE4NzgxMjQ5NzRiY2QwYjAxMmIzY2EwMGNkOGY0MWRiNWQyNWE2YWFiNDMiXX19LHsi',
        'YmFzZSI6IklOU1BFQ1QwMCIsImNvdW50IjoxLCJleHBlY3RlZCI6IkpTT05fS0VZUyIsImlkIjoiTjE3IiwibmV3IjoiXCJ3aXJl',
        'X3ZlcnNpb25cIjoxNixcImRlY29kZWRfaW5kZXhfYnl0ZXNcIjo3MjA5Iiwib2xkIjoiXCJ3aXJlX3ZlcnNpb25cIjoxNiIsIndp',
        'cmVQaW5zIjp7ImNybGYiOls4NTI3LCJjNzc1MmIxZDAzZmU3MzEzOTk5MDU0MWRjNzI2ZTlmZTA5NDI4OTg0NGNjNGFlNjkxMWE4',
        'ZTkyODhjZTM2MzRhIiwiZmEwYzM3MjNlZjZhMTIyZTVkZGQzMWVlOWZiNTQxMDM3OTIxODA4OSIsImY5OGFlMDAyNjU2ODQzNTZh',
        'Mjg4OGMwYmM4YjVlOWEyYmQzYmZjZmRhMjlhNjRjMjUyZjk1NmQzZThhOTE5NTciXSwibGYiOls4NTI2LCI2NjExYjMxOTE0ODQ3',
        'ZWU2NzYzYWNhMGQ1ODUxZmNhNGM5MjYxOWQwM2RjYmMwYWJkYmJlYzIwYzkxMTRhOTYxIiwiNjY3MmQ1MzA0ZjRkNWQ2OWM0OWU1',
        'NDFmNDRhMDdmY2MwYTVmZWY5ZiIsIjkzNDE2NDE0ZWRjZDIxZGI0NDI1ZmEwMDU0Y2Y3NTQ4ZThmZjVkODI0ZTgyNDIwMmM3Yjdh',
        'NDNhMTY3ZDNkOTYiXX19LHsiYmFzZSI6IklOU1BFQ1QwNyIsImNvdW50IjoxLCJleHBlY3RlZCI6IkpTT05fS0VZUyIsImlkIjoi',
        'TjE4IiwibmV3IjoiIiwib2xkIjoiXCJkZWNvZGVkX2luZGV4X2J5dGVzXCI6NzIwOSwiLCJ3aXJlUGlucyI6eyJjcmxmIjpbODU1',
        'NiwiOWE5MDgyMWI0NDNjMzZlNjkxNTJmMjc0YmY4ZjkzZWRjOTNlMmUxYTM5ZGExYjFiNWM1YjljZTU1ZWY3NThjZCIsImM4OGY4',
        'N2Q0ZmFlYjk0ZjEyMmU3ZmNhMTFkMjZlYTUwN2ZjZTM5NTIiLCI0MThhMTgzODNlZjM1M2QzYjA3MjAxN2MwMzI1NjczNjM1ODk4',
        'MDcyNTNlYzVhYzhkODRiYjcyZWQyYjEwM2I5Il0sImxmIjpbODU1NSwiYzYyOWM2ZjZlYWZhOTdhOTg1NGJiYjk4MDM1NmFiMjVm',
        'M2I5MjUxYzg1YmJmZGVlMThlYjhlOWJiZjFmMzMwMyIsImIzYzBkYTQzYmUzNjFiZTU3YTkxNmNhMjFkZmIxNjY4NDNjODRkZDUi',
        'LCJmZGE0MTc3MDE5Mzk2MTE1MjE2NTc1Y2NlNjI2MDExYWY1NjhhNmUzY2U2MDkwY2YzNWRkNzgyOGM1MDMzZGY3Il19fSx7ImJh',
        'c2UiOiJJTlNQRUNUMDciLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJDT01QQUNUX1NIQVBFIiwiaWQiOiJOMTkiLCJuZXciOiJcInN0',
        'b3JlZF9pbmRleF9ieXRlc1wiOjg3OCIsIm9sZCI6Ilwic3RvcmVkX2luZGV4X2J5dGVzXCI6ODc3Iiwid2lyZVBpbnMiOnsiY3Js',
        'ZiI6Wzg1ODMsImE5YzMwYTJhZDM3NTY1NDdjNDExZjhmOGIwNzk4MjMzZTVjYWNmOWNlMjY2NzFmNzMwZDdkYTMzYzhjMGNmZGEi',
        'LCJhNDMzNjI2NTg1Y2IzODAwYjA4NDc3MWQxYmUwZDAyNzc2OTViODgyIiwiNjU2OGVhMmQ3ODEzNjgxNmVkMWQ3MGE1YmE5NzI5',
        'NWNkMWM5M2U3YzQxNmI0NzQ5N2M3ZmE1YmQ2OTU4NDg3MiJdLCJsZiI6Wzg1ODIsImQ2NGQ4MjczNjI4Yzg1N2ViMTBlMzEzMDAw',
        'MjEwNmMyMTdlY2NkZTM2OGYyNzRkNzU0Njk2ZDhhYTA0ZWY1OTgiLCJhMDQyZmQ4OGY3YmI0ZTc0NTk2NjMxYTBhNjk2MDI0NWYz',
        'YTYyN2ZjIiwiMGZmNjc2ZDhjMDBhMmRlNTdmZWI0NmMzYzk2ZTAyNTE1MDg1ZjA1ZTBlOGE3Y2NmOGI4OTMzZTYzNmNiNTY4MSJd',
        'fX0seyJiYXNlIjoiSU5TUEVDVDA3IiwiY291bnQiOjEsImV4cGVjdGVkIjoiQ09NUEFDVF9TSEFQRSIsImlkIjoiTjIwIiwibmV3',
        'IjoiXCJpbmRleF9yZXByZXNlbnRhdGlvblwiOlwibGFuZXNcIiIsIm9sZCI6IlwiaW5kZXhfcmVwcmVzZW50YXRpb25cIjpcInBs',
        'YWluXCIiLCJ3aXJlUGlucyI6eyJjcmxmIjpbODU4MywiYWU3MTVlNGU5ZWVhZTQ5Mzc1NTRlMDYyYjBhMThiYWIxZTU3NWE2MDU5',
        'YTYzZTZmMDI2ZTgyYWNjNmI2YzEzZCIsIjYzNzRmNWI4MDM1MjA2NzVhMzcwODMzZjEyYjY1YzQ5Y2RhYWJlMzgiLCJiNzQ3OTdi',
        'NDc0MzQ5ZTg4ZWQ1MTk5NmI4NmUyMmJjYjRkOGZhNzQzMjMyNjQxOWVmYjg5MjQzNjYwMDAxYmJkIl0sImxmIjpbODU4MiwiMDAw',
        'YTIwM2FlOGRiMGMxNDZiOWQ4YzdlYjUyNzBlMmI1NzdlZTg5YzAxNGI1MzY2MTcxNWUwNmY0Y2E2MWY2MiIsIjNkNzIzNzI2MTM5',
        'NTQwZjlmNDU2YmMxYTQ2MDQxZmU1ZTYyZjQyMGYiLCJjNDY0OGY1Y2ZhNWI0NWUwNjllZjIxZTBjYjlhM2JkODc0NDAwMDUyNTIx',
        'MTRjNzA5NzMyYjRmNDA1NjQ2ZGIzIl19fSx7ImJhc2UiOiJJTlNQRUNUMTQiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX1RZ',
        'UEVTIiwiaWQiOiJOMjEiLCJuZXciOiJcImRlY29kZWRfaW5kZXhfYnl0ZXNcIjpcIjcyMDlcIiIsIm9sZCI6IlwiZGVjb2RlZF9p',
        'bmRleF9ieXRlc1wiOjcyMDkiLCJ3aXJlUGlucyI6eyJjcmxmIjpbODU4NSwiODllNzJiNmI0NThhMWIzZTU5NDA3OTg4MjY5ZTA0',
        'NTdjNzA4Y2VhOGEzMmMzZDI2ZGJlODJhMzY2ZjllMGQ0YiIsIjE1NDEyZDM5NTFkZGVjYmVjOGQyYjk5OTUxZGM0MjA5MzA2NDc3',
        'OGQiLCJiMDg3YTE5YTU3NzkwZWE5YTIwODUyZGFkNzYyZjBiOTYxNDg5ZjVmZmU2N2ZkMTE2MGZkNmUzMDM2MDA0YzZhIl0sImxm',
        'IjpbODU4NCwiMjM3Y2MyNmExZWFlZjE0NTY2NGQ3MTBhYjQxZTBmNmRkOTNlZGE1NGE5ZTRhNWMwZDI4YTc0NWM0NzZjMThiOCIs',
        'ImM0ZmIzMGE3ODNkMTEwMjU3ZTI5M2YzN2VhMzY1MjAwNDgyNDBiOTYiLCJhMWI2YzEzOTVhOTcxY2U0MmQ4NWMyMTUyNmYxNzJl',
        'ZmU0ZTI3M2U4MGYyNTg0Y2VlOGZlNWZlZTkwMDgxZjVjIl19fSx7ImJhc2UiOiJJTlNQRUNUMTQiLCJjb3VudCI6MSwiZXhwZWN0',
        'ZWQiOiJDT01QQUNUX1NIQVBFIiwiaWQiOiJOMjIiLCJuZXciOiJcImluZGV4X3JlcHJlc2VudGF0aW9uXCI6XCJwbGFpblwiIiwi',
        'b2xkIjoiXCJpbmRleF9yZXByZXNlbnRhdGlvblwiOlwibGFuZXNcIiIsIndpcmVQaW5zIjp7ImNybGYiOls4NTgzLCIwMWJjNGNm',
        'YzhjYjM5NzMxOWQ3NDczZDRhNjcyYjRhYTg4NTZmOTNhNjBjMWNjNDdmM2VhMDI0ZTQwN2JlY2UwIiwiMWQ4YmU2OTg4ODAzMWEy',
        'OGI5MjQwZWZjNjgzMDM1M2FmYTNhYjU5NiIsImI0MjVmNGMyZjQ1MmEyZGJjZDc5MWY2NzY4MDNkOWE1YzA3ZjQzOTU3NzliNzEx',
        'Y2YzYjA5YjU4YmFiOGYyOTUiXSwibGYiOls4NTgyLCI3NjMwYjc3YzM3ZDU4NjcxZWI4YjQxZTRjYjg4NTY1NDMxNDE2NGUzMWQ3',
        'ZTJjZTI1MDIxZTNhYWMwZjBlYzU1IiwiOWQ1ZmU2MDFmMzU3Yzc4ZmY5NzhhMmQ1YmExZWYxMGY4ZmZhZjM3NSIsImUxMDc1M2E4',
        'MDNiODgxYmFiOTUxZTFlMzAxOTZlZjdhZjk1YThmOTkzY2M4MWZlMDI2YzVhZWY1MWEyN2JhZmIiXX19LHsiYmFzZSI6IklOU1BF',
        'Q1QxNCIsImNvdW50IjoxLCJleHBlY3RlZCI6IkpTT05fS0VZUyIsImlkIjoiTjIzIiwibmV3IjoiXCJjaGVja2VkX21lbWJlcl9w',
        'YXlsb2Fkc1wiOjAsXCJoaXN0b3J5X3VuaXRzXCI6MCIsIm9sZCI6IlwiY2hlY2tlZF9tZW1iZXJfcGF5bG9hZHNcIjowIiwid2ly',
        'ZVBpbnMiOnsiY3JsZiI6Wzg2MDEsIjdkNzFjYTU0ZGEzMGM4YWQzNTFkNzFmYjJjMjc5OWY0ZTE1OThkODU1ZGExZDFjYzczYjdk',
        'YzVjMTZlODM1YTEiLCIyYmJjNWYyM2UyZmU3NTJhNGQ1YjYzYjgzZGQ4N2M5ZmNiM2VkNDljIiwiNzk4YTE0MGQwYWU2NWVlNGFi',
        'MzJhZjlmNzY2MGMxYjhhYmViNDcxNjhiNzU0OTQwOTFhZGMyZjcxNTlhZGRlNyJdLCJsZiI6Wzg2MDAsIjY2YzY2MDdiN2ZhZjk2',
        'MzY4ZGQwMWE1YTJjMWFiNTY5ZTRjNDQzYzA3MjZkNjhjNTk2OTg3MDA0MDdhNjA1YjQiLCI3NDhmMjM2MjdjZWQ1NDk1MTk3YjU0',
        'MzE2ZTM5MThlNDkwN2MxZjFkIiwiZjRiZDNiMTY1MWUxNDg0ODM1ZjY1MDQ0NDhhNzIyN2VlZmFmZTQwOGZkZDgxMmNlNzEyZWFl',
        'MmY5ZjZlMmRlNCJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiTUVNQkVSX0NPVU5UIiwiaWQi',
        'OiJOMjQiLCJuZXciOiIiLCJvbGQiOiJ7XCJraW5kXCI6XCJkaXJlY3RvcnlcIixcInBhdGhcIjpcImZvbGRlclwiLFwic2l6ZVwi',
        'OjAsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSwiLCJ3aXJlUGlucyI6eyJjcmxmIjpbODQyOCwiNDI0MzFlNDE0ZDU4MTJm',
        'ZjhiNGIyNTk2NjI2NTA4OWM4NWQ4MTJjZmFmMjYwNjc3NWJlOWNmMDBmYzdmZTY0YSIsImM3ZTlhYjIyNjVlZmM0ZTNhOTE4ZjRh',
        'ZGNhNjU5MDdjNjljMTBkMzAiLCI2MWUwMDM0NWE2NDY3Y2RhYTRkM2FjZjBlNmQ1YzYzMmM0YWZiNGRmYTY3Y2NkZTAzODYyYjQy',
        'OTNiZDE0OTk1Il0sImxmIjpbODQyNywiOGE1Mzc2MTg2NjI2YzAxZmJhNjcxMmExYjc0NzVjY2JhZjJjZjM3YjY5NTU1OTA5NjI0',
        'MmYxMjVmZTAyYTc4OCIsIjNiNDNhYjIyOGU2MmQ0ODAyNGZmZjVlNzA1MjNkNjY0ZTc5Yzk3OWUiLCJkZjZhY2Y4YTUzNzM5Mzhj',
        'ZWRmYzMxNzgzZTNiMDIwZWIyYzRjMWU5YjhiYWVmMzdhNzI0MjhmYzVlZTY0NGJlIl19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJj',
        'b3VudCI6MSwiZXhwZWN0ZWQiOiJNRU1CRVJfVkFMVUUiLCJpZCI6Ik4yNSIsIm5ldyI6IntcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9lbXB0eS50eHRcIixcInNpemVcIjowLFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwi',
        'OlwiZGlyZWN0b3J5XCIsXCJwYXRoXCI6XCJmb2xkZXJcIixcInNpemVcIjowLFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0i',
        'LCJvbGQiOiJ7XCJraW5kXCI6XCJkaXJlY3RvcnlcIixcInBhdGhcIjpcImZvbGRlclwiLFwic2l6ZVwiOjAsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvZW1wdHkudHh0XCIsXCJzaXplXCI6',
        'MCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9Iiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg1MDAsImNhMTY2YWU3YzkxMTZmMDNk',
        'N2FkMGNmZDZjMjk3ZTJhOTY5MDkwOWM0ZWI0YmYxMzJjYjE0YmI4MzE1Njc0ZTUiLCIyMGU2Njg5ZTEwNDBhMDIzZmVmMWRkNzEz',
        'MWE4ODJiYTBkZTA4YjhkIiwiMTM3ZWJiZDlmNDhhYjRhN2ZkYTVjYTQxOTc0NmE1YTEyZjM1OTA0NDcwZjE5YmVlNDY5NjA4OWY2',
        'M2I0ZWY0YSJdLCJsZiI6Wzg0OTksIjUyYzZiYzZiMDg0MWNmOWUxMjExOWE1NjM3YzQzZjMzNDU2NjVkYWI1YWEzMzQ5N2UxMjFk',
        'MTVhMzE1NTBiYmIiLCJkNzc2NDAwNTM3MzQwYTFmZjk0MjY5MTY5ZTYxM2Y4NDdjZWE3OGU1IiwiZWM0NzVjNDk5ZDY4YzBmZDdk',
        'YTYyMmM3YTRlMzY1MjA2NzM0MDRkYWI1MTA4NDU0ZDRjNTdjNWM1ZDFmZGYxMCJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291',
        'bnQiOjEsImV4cGVjdGVkIjoiTUVNQkVSX1ZBTFVFIiwiaWQiOiJOMjYiLCJuZXciOiJ7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRo',
        'XCI6XCJmb2xkZXIvbWVtYmVyLTAwMC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9Iiwib2xk',
        'Ijoie1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDAuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSIsIndpcmVQaW5zIjp7ImNybGYiOls4NTAwLCJjYTYxZjdlZTVlNDAyNmE3ZjBjMzRiNzk3',
        'ZDUxY2Y4MTRmNzJkMjRiNzE0MjM3YWNjYmYxNjYzYjQxNjU5NDFlIiwiMDVmNDEzOGYzMDZhMDk5MGFmNTNiOGE2NmNmMmFiNGQy',
        'YzUwN2ExMiIsImM0M2I3ZjlhNTk0Mjg3M2M3M2YzZjRmOTNjNGY3ZmQ4ZDFkMWQ5ZmE5Y2Q2NzVlMDE3MDM1ZTVjNjkyY2Y0OTEi',
        'XSwibGYiOls4NDk5LCI1NDJkNzI5MDU0ODg4NTQ4MTJmZGNhNjM4ODQ1NTgwOTJhOWIyN2Q0Yzg3OTYyYjA1ZTA0ZGQ3ZTY3OWYz',
        'ZTM3IiwiOWZjNjFiNjA5ZmI5NDIxZGMzNWY1NTBkZDQ1ZGYzYTQ1Y2M4YWFmZSIsIjQzM2NiZjliMThhM2M4YmU5NzRkZWQ3NjRi',
        'ZDA1NzhjMzk5NGZlZTk3NzUwN2E3NGRkNjAyODMxN2NiYzMwN2EiXX19LHsiYmFzZSI6IklOU1BFQ1QwMCIsImNvdW50IjoxLCJl',
        'eHBlY3RlZCI6Ik1FTUJFUl9WQUxVRSIsImlkIjoiTjI3IiwibmV3Ijoie1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL01lbWJlci0wMDAuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSIsIm9sZCI6IntcImtp',
        'bmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAwLmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25f',
        'c3RhdHVzXCI6bnVsbH0iLCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwMCwiZGQ5NGNkYTgxYWQ2YjE2YmQxNjE5MDc2MjFjOTAyYTI4',
        'MTlmN2RiYjg3ZDk3NWVhNjFjZmFkOGM4ZjY0ODkyOSIsIjU4ODE0ZGFmMzI0MTg2NWE3NDA3Y2JiZWQxNzgyZGRjYWZmYWJiZGYi',
        'LCI2YjA2NTM5ZDFlNzgwMjI1MDM4OTJmNTI0NDE0YmZhMjc0ZWViNDkxYTk5YzA1ZWEyMmE2NDFmZDEwNTFjZTdjIl0sImxmIjpb',
        'ODQ5OSwiMDQ1M2U0MDI4NDdhMGIyZGUyMDJlOWU4OWU2ZThjOGY0ODUzY2VmMzMxY2E5ZmJhZjA0YzljOTc0OTY3MjA2OCIsImNj',
        'OGJhNjE0ZTk5YWE0MmNmMTljM2RkNTBkOGM4N2IxNTZmMjBhZTgiLCJkNzc5YmVkZmM5MGVjNDljMWQyM2E3YjE0NTdlNTAzOWMx',
        'ODM4MmMxNDYwNDFlNTgxOWIyMTNmMGJkMzRlNjAzIl19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6MSwiZXhwZWN0ZWQi',
        'OiJNRU1CRVJfVkFMVUUiLCJpZCI6Ik4yOCIsIm5ldyI6IntcImtpbmRcIjpcImRpcmVjdG9yeVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wMDAuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSIsIm9sZCI6IntcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAwLmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0iLCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwNSwiZTliMWIxYTgyMjk4YzRjNWI2MzM1M2I2NWEyZDhlM2Y0ZGE0',
        'MGYwNTA2OWNmMzQyNzZlNDg2MTM4NjczMjNkYyIsIjE3ZjUzZDFlMmI0MDJjZWE4MDFhMjFkZWFiNzIxNjgyMzFjZTAxMTUiLCIy',
        'N2NmMmQxOTJjNDliMGEzZThjNWI3NTliMGUxMmM4NDNkNTFiYjc1MDMwZjM0ZDFhOGNmNGQzZTA4MDQzZjljIl0sImxmIjpbODUw',
        'NCwiOTliNWZmM2Y0YTNmNDgzNzY4NzhkMTgyYzkxNzY5OGVlODY5ZmJhNjc3MWQ1ZWJlMGU0Yjg1ZDY2NmRmNWY5ZSIsIjIyZDJj',
        'OGMyNGVhNGJmZjkwNjIzYzFmMDZkMWU4MmQ3NjZkNTFiNzciLCJiM2FlY2NkMjcyNGVlYjcwOGFmNzc3NDNlMGNhMjdlZDQ3YzRk',
        'NzA5MjE0YjQ0MTE2ZmU3YTk5Mzk4Njk0ZTA4Il19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJK',
        'U09OX1RZUEVTIiwiaWQiOiJOMjkiLCJuZXciOiJ7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAw',
        'MC5iaW5cIixcInNpemVcIjpcIjE3XCIsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSIsIm9sZCI6IntcImtpbmRcIjpcImZp',
        'bGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAwLmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6',
        'bnVsbH0iLCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwMiwiZGUwMzNmNTQxZTk0YmQzZWVmOWY5NTA5MTk1OTA0MmVlMzBmYjNkYjFl',
        'ZjIzZjAzNTM0OTMxMGFlYWZhOTdmNyIsIjFjMjE0YjFiMjIxOTMyNzcyZWNkMGUyYzk3ZThkZWQwNTM0ODNiMjciLCJiZTdhNjM0',
        'Y2Q0M2ZhOWJjYzUwZmE2NWRjZjQ4NjM1MTBlYTI5NGVlN2I4YzI0OTcwZTE4Zjc3ZjU3NDgyZDZlIl0sImxmIjpbODUwMSwiNTQ1',
        'MjlhY2Y1Mzc0ZjYxYjBlZjA0MDQxODRjNGFmY2JlNzQ5ZDIwN2YwNTI2YTc3ZTJiZDhkMDkyODUzYjZiOCIsIjY5NjJlN2YzNjFk',
        'MzQwZDE4NmQ4Y2JkYWJiNDU0ZDkwMmVlNmY1MWUiLCIyY2VmNjQ3M2NhNjc1MDc2OTVjZDRmYjk5MDhhZDM1MDZjN2EyNGZlNGI0',
        'ZmUwOTliM2I2NzcxY2VjMGU2ODkwIl19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX0tF',
        'WVMiLCJpZCI6Ik4zMCIsIm5ldyI6IntcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAwLmJpblwi',
        'LFwic2l6ZVwiOjE3LFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0iLCJvbGQiOiJ7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwMC5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9Iiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg1MTAsIjg5ZDJiN2E5MDhhYzFlZTM5Mzk4OWE1NmY4Mzc1ODYyZjdmMjA0MWI3',
        'ZTMxMzViNTBlOTU3MTVhMmZlNTdmZDkiLCI4NTBhZWRjYTk2NjdjZjNiYWQ2NDgyMjAyYjdlMWNkMjY2MTBkM2QzIiwiYjdlZmEz',
        'ZjQxMzI5ZWIwZTdiMTc3OGMxODU3N2E4YTE3NGRkNmJmMzkxMmVlNWYxODg3ZjhmM2UwYzBhMDdkMiJdLCJsZiI6Wzg1MDksIjM0',
        'OTdmM2VmOTk0NWNlZDQ2YzM2MTY2OWY5NWExMmJhZmU2OGRlYmJlMjFhZTcwMzMzZjllZWZmY2JkYWUwNjIiLCI1ODA2NjBmNzEy',
        'MDMwZTJlNzg0ODM4ODA5N2JkZDdiYWFiMDExMjg5IiwiZWVmZTg4YmRkYWJhZDhhY2ZiZjUzMzUxODQ0ZDI3NmJmZWEyMmQzMDI2',
        'MTNlY2U4NWY1N2ZmNzQzMjBhZGMzYSJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiTUVNQkVS',
        'X1ZBTFVFIiwiaWQiOiJOMzEiLCJuZXciOiJ7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwMC5i',
        'aW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOlwiYXZhaWxhYmxlXCJ9Iiwib2xkIjoie1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDAuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSIsIndpcmVQaW5zIjp7ImNybGYiOls4NTA3LCIwYjYxYTFjMjI0ZmUyZTViZTg4ODU5MWUwNThhMmQ3NjU5ZTkyN2Mw',
        'MDY0YmM0ZDMwMzc4ODY0ZDk0ZWVjNzlhIiwiMTQzMTBlNTMxMzQ5YTEyNWY0NWQ1MWE4MDdiOWU0ZjM5Y2YxZGIzZSIsIjhjOTM5',
        'MDUzYWVmYjRjNDYwN2FjZGU3NTk1M2I1OThmNDI0ZGYzZTMwMzUxZDkzY2NiMmUzYmNlZDcyYzdhZjQiXSwibGYiOls4NTA2LCJm',
        'MTA5MTZjMzM1MzcyYWNkNmY0Mjk3ZDAyNGU4MTVkYzhhOWNlZmZmYTU0NmU0NzRlZjk5ZWZlOGE0Nzc1MTZlIiwiMDM4NjRlMmRh',
        'MjQ3ZjIwZDE4MWQ0ZjkwMDczMWM5ZWFlZjZiODNlYSIsIjI0ODZkMTdkMDZjZDhkM2NlYWNiYzBlN2FiYmJlYjg4YjNkZjZiMTRj',
        'NWM5ZmNkOTc1YzI5YzAzNWM0N2NjMGUiXX19LHsiYmFzZSI6IklOU1BFQ1QwMCIsImNvdW50IjoxLCJleHBlY3RlZCI6Ik1FTUJF',
        'Ul9WQUxVRSIsImlkIjoiTjMyIiwibmV3Ijoie1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDEu',
        'YmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSIsIm9sZCI6IntcImtpbmRcIjpcImZpbGVcIixc',
        'InBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAwLmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0i',
        'LCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwMCwiY2NlZmY0MTdhM2Y3NzFmNDIxY2M0ZjA4NmFiNmMxZWY5YTU0ODk0NDNlM2RkMWI5',
        'ZThkNzI0NDU0ZWM1MmZlMSIsIjQ2OTcyYTgyZDczNDBmMDJmZjE2MWMxNjBiZDczNmY1YTI1ZmNhNmEiLCI0MjYwN2Q1YWI4N2Y5',
        'ODY2NjU4ODE2Y2FjMWY3Mzg1YjM3ZDNjNzc3M2NiNDA5MDc2M2Y1OTNlZDc1OGIxNGJkIl0sImxmIjpbODQ5OSwiMjdmZTYyYzcz',
        'ZTViY2ZmMmU5MzA5YjQ3MTIwOWI5MzE3MTYzNTBhMjYwOTRiNjQ5YThjMWM2MmUyOWFkYzk5MyIsImFkNDEyNWU3MzJjYzIyYzNh',
        'MTYxZWUzZWIzNDExMzdhMjM5ZmZjMDciLCJjZmU1NjBjNDRiNjk4YTNjMGJlY2U0MWY2YzFhODQ0YTc0YTAyYTJmMjdmMjRkOGZh',
        'NjdkYTQxMjQ5MmRlZWU3Il19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX1NZTlRBWCIs',
        'ImlkIjoiTjMzIiwibmV3IjoiXCJzY2hlbWFfdmVyc2lvblwiOjAxIiwib2xkIjoiXCJzY2hlbWFfdmVyc2lvblwiOjEiLCJ3aXJl',
        'UGlucyI6eyJjcmxmIjpbODUwMSwiZGJkMjNiZWNiNjQ4MzUwODZmZTcxMTNlYTc3ZDNkN2Y3ODlhYTc2ZTAyNGVkOWJkNDNkZTlj',
        'ZDIzOWEwNTZmYyIsIjQyODMxZjliZGY0MjMwYzQyYjUxOTE4NGViOGY5YWJiYzJiYzBkYzAiLCJiOTdiNTk4YmYyZDIzZTI1ZmVk',
        'OWRhNzViNWZmNDkwNThlZjdhYTg5ZTZiMDAyNDkxYWRmNTk1ZjdjZDIxMjc0Il0sImxmIjpbODUwMCwiMWYwOGZlMDQyM2ViMmRm',
        'YmY3NTdkMzczYmUzN2MwOTYwNDdmYTNmOWRkMzJhMDQxNjE1NmRjNWRmN2IwZjBmYiIsIjkwMWYxODM5MzlhMTQyNjZkZjczYjJm',
        'YmI3NmNjZDlkNDhlYzUzNzAiLCI0ZTk2ZWVhMGM5MGNjYzFmMTRlOTIzYTY3NTM3NmJjMDNmM2Q0OGZjMmZmN2JkMTI5ZWYzMDgx',
        'MWVmZDlmM2I4Il19fSx7ImJhc2UiOiJJTlNQRUNUMDAiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX1RZUEVTIiwiaWQiOiJO',
        'MzQiLCJuZXciOiJcInNjaGVtYV92ZXJzaW9uXCI6dHJ1ZSIsIm9sZCI6Ilwic2NoZW1hX3ZlcnNpb25cIjoxIiwid2lyZVBpbnMi',
        'OnsiY3JsZiI6Wzg1MDMsIjMxYzE1YzJlOTM5ZTJiZWE5NmUwZGUwODg1ZDdjMTZjYWRlZDJjMjg5YjZkNzY1ZGM4YTNhMjAwNzJh',
        'OGEyOGUiLCIyNWRkMjliNWQ1NzA2ZTM5ZjQyNzFmYzYyYjkwZmQxMTFkZTA0YThjIiwiYzM5Mjk5ZTdjOGU5NDVjZGU2ZTAwODdm',
        'NzIwYTYyZjUzZTE5N2ExNDMwN2MwMWIxMjczNTIzZjg0ZmFjYjlmZSJdLCJsZiI6Wzg1MDIsIjM5NWNlMjQ4ZGMzNzQ1NzljN2Y5',
        'MjE2YTM1NDNlNWEzNWE3MDcwZDM5NDkwYmEyYWY5MmY1Y2QyMTViNzY1Y2EiLCI2MmIwZmFjYmEyY2FiNmUzMDBhNTk1MzUwYWI1',
        'YWM0ZTJkMzFkN2M1IiwiM2RkZmQzYjE3MDc3YzRmYTE2NTg1YzIwMDE0ZTNiNDhhZTNhYWQ2Y2EzZWIyMTg4ZjBkMGJlMzZkMjk1',
        'NDVlMiJdfX0seyJiYXNlIjoiSU5TUEVDVDAwIiwiY291bnQiOjEsImV4cGVjdGVkIjoiSlNPTl9LRVlTIiwiaWQiOiJOMzUiLCJu',
        'ZXciOiJcInNjaGVtYV92ZXJzaW9uXCI6MSxcIm5ld1wiOjAiLCJvbGQiOiJcInNjaGVtYV92ZXJzaW9uXCI6MSIsIndpcmVQaW5z',
        'Ijp7ImNybGYiOls4NTA4LCJkMmMxMmJhODAwMWVkZmI2MzhlZGI4M2VkMjliYmQ1ZDJiMjZjOTVhZTZiMjc1ZjYyOWQ2Zjk2ZjZm',
        'YzQ2MWY2IiwiOGFkNTNhMjdmOWQ0NjQ3YjA1ZmFlNjVhYjQ2ZTZiZGEzZWVlNzI2ZiIsImFlYmM4YjZiYzRiMGM0MzA1Y2QwNjVk',
        'YjY4M2RlY2E5NTdlMjJmY2NhZjM2MTFlNGNkOWVkMDg4Yjg1YTQwMTUiXSwibGYiOls4NTA3LCI0N2JjYTJhZmIxYzQxZDFkODdl',
        'ZDUxZGEyMGYwOGQ0MjNlZjMwNWZhNGViMzVhMWEzZDEyYWZhNWQ1YTJlZDdmIiwiNTRlNGE5NGI4Y2NiNjBiZThkZjFhNTk0M2E2',
        'MjJjMzVmYzNjMWUyZCIsIjA4YzNlZTdlZDQ0NDJmNWRkMTY0YzdlYWMxODRhNjQ5ZDNiNDhmYjE2NjJiZjBmMGNmMjE3MTk0NjJh',
        'ZmQ0NGYiXX19LHsiYmFzZSI6IlZFUklGWTAxIiwiY291bnQiOjEsImV4cGVjdGVkIjoiSlNPTl9LRVlTIiwiaWQiOiJOMzYiLCJu',
        'ZXciOiJcInNjaGVtYV92ZXJzaW9uXCI6MSxcInNjaGVtYV92ZXJzaW9uXCI6MSIsIm9sZCI6Ilwic2NoZW1hX3ZlcnNpb25cIjox',
        'Iiwid2lyZVBpbnMiOnsiY3JsZiI6WzI4MywiMjJiMzBhMWJlNzE3MjFmZTJlZDk2NjllNzVmMmRmOWFkNzFmYjUwZjQyOTIxOGM2',
        'NGQ1OTdmOGYwY2Y1YjhjZCIsIjU0YWZkOGYzYjE0M2M2MzNiNTAyZjVmYTY5N2NlNWZiZWRjYTlmZTciLCJmMTM2ZGZiNmM4ZmZl',
        'MjQ5OGE2NjcwOWEwMGEwOTc4OGQ1NWU4YTRhZTFjNDc1ZjdmNjg4ODc2NDIyNGYzMjNiIl0sImxmIjpbMjgyLCI0MjBmZTdhZTRi',
        'MDQxYjQyM2Y5ODg4NWJjODgzNGM0MThmYTc5Njc3MTRkYzA0ZDViYjBkMjA2ZThlZTgyOTA0IiwiY2ExNWQ5MGRmNTZjMzJlYjgx',
        'NTFkZGFhZTNjODViNGY1YTFlOTUzNCIsImNjMzVjODFhZjYwYzAxOWY1NmM3N2Q4MDJmNmQ0MGZkOGNhODhiYjJmNmM0N2I0MGY5',
        'ZGFjY2U3ZGI5YjliZjUiXX19LHsiYmFzZSI6IlZFUklGWTAxIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoi',
        'TjM3IiwibmV3IjoiXCJncHVfdXNlZFwiOnRydWUiLCJvbGQiOiJcImdwdV91c2VkXCI6ZmFsc2UiLCJ3aXJlUGlucyI6eyJjcmxm',
        'IjpbMjYzLCJjOTVjZjRmZjc5YjRkZTVkMmViNzFlODY4MWUyZjk5MGEwOGE5YWIzODY5YjNiN2UzNzk1NmNkYTFjMzMwODk3Iiwi',
        'MTMyM2E4YWFkYjU2OGUzNmIxMzFmMTZiYWUwOTI5MTJiNGU2NjE2NSIsIjM0MGEyYjllYjgzNGQ5Y2YxNzVkMjI2ZmZkY2NlYjQ4',
        'MzFmODQyZjdkOGViY2ExNGQxYjY1MjdhNzdhYTA3NTkiXSwibGYiOlsyNjIsIjhjNmMwNGZkYzFhYWU4ZWM1NmFhYjQ5ZjlkMDk2',
        'YjYyOTk5YTIxYWJiMjllMjE1ODkxZWM0Yzk0NmY2YTVjY2MiLCIxYmRhMjZiNzA1ZWU4N2ZmNjg1MWI1YjYwZjZjNzRkYjYwZDY4',
        'NGZlIiwiNmQxNGJhYzEzZDI3NjZhM2I0NmRiOTNkMWNiOGYxZjYxNWM0ZmMyMDM2YjJhMDFlNjgxYTBlM2U2OWM2NmFlMSJdfX0s',
        'eyJiYXNlIjoiVkVSSUZZMDEiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX1RZUEVTIiwiaWQiOiJOMzgiLCJuZXciOiJcInNv',
        'dXJjZV9zaGEyNTZfbWF0Y2hcIjpudWxsIiwib2xkIjoiXCJzb3VyY2Vfc2hhMjU2X21hdGNoXCI6dHJ1ZSIsIndpcmVQaW5zIjp7',
        'ImNybGYiOlsyNjQsIjQ1YjNiOTJkYzQyNTgzZGFhYWIwMmI0ZGM1YzY5MjE3ODM0OGEwNTZhYWViMjU3ZmIzNzczMTc2ZGY3Yjlj',
        'ODciLCIzY2FiYTE3Y2JmNmYwNjUzZDQ1ZmNlYTE3YmJmY2EwMzA5NTg4OGFmIiwiMTQ5OGMyOWIxM2U2MDI1YTlmNzQ4NTYwNjc2',
        'MzExOWVlZmViMDMxNzQ2YzBlN2NkN2U1YmM3NzVhOWI3NTgxYiJdLCJsZiI6WzI2MywiN2QwMTM4ODFlY2U1MDkzYWI1YjM5ZWY1',
        'OTE3MGEwOWRjYmZmNTYwZTMwMjA5MTgyN2MzMzdkNTFmNGRkMDNlNiIsImY2NDMzY2UyYjI1ZGY5MTU4ODk2N2QyM2VkNjgxYTVh',
        'YjA1YmQ4Y2MiLCI1OTAxYmExZjdhMWY3YzU5YTg1ZDY4ZDQ5ZjFmNzI1Njc3YWVmNDJjMTcxOWYyMDVjZTU1NmJiYjViYzFjNzhi',
        'Il19fSx7ImJhc2UiOiJWRVJJRlkwMSIsImNvdW50IjoxLCJleHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik4zOSIsIm5ldyI6Ilwi',
        'ZGVjb2RlZF9ieXRlc1wiOjE3MTciLCJvbGQiOiJcImRlY29kZWRfYnl0ZXNcIjoxNzE4Iiwid2lyZVBpbnMiOnsiY3JsZiI6WzI2',
        'NCwiNDJiZTQyODM3ZDA0MjJjYjdhYmYyNzQ0OTM5OWQxMjViMzE2ODU3MjY1Y2QxMGRhZThmNWYxNmFlNjdlYzZkYiIsIjZmOGM0',
        'NTIyMmQ1NTM4ODcwZjhhNTkyNWE2OGE4MThhYTgyOWExNDMiLCI2OGRmMGFmMjdjZTFlMWI5YzdkZWM2NDY0MzY3ZWRjMmU1YmY4',
        'NTM2OGY1OWY0ZTBlNWVmNDU5OTk5ZDY0MjBiIl0sImxmIjpbMjYzLCI3N2E4NDk3ZTQxNGMwNDRkOWExYWYxZDNlMzMyMWQyY2Rl',
        'ZTE1MzZhYzNkYWFmNWI4ZWEzODQxZWY5NmE5ODcwIiwiNTM3MGRjODJlNmU1OTBjZDdlMTcyYzZmMDg3MmE0MmYzNDZhZTMzMiIs',
        'IjgyYTVmODhlMzY5YWVkZmZjMDFiMzdmZjEwOWE0NGY4MGU1MWNjMzFiNzMwY2MwZTNmOTllOGFkMTQwZGY2ZDAiXX19LHsiYmFz',
        'ZSI6IlZFUklGWTAxIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjQwIiwibmV3IjoiXCJyZWFkYmFja1wi',
        'OlwicGFydGlhbFwiIiwib2xkIjoiXCJyZWFkYmFja1wiOlwiY29tcGxldGVcIiIsIndpcmVQaW5zIjp7ImNybGYiOlsyNjMsIjhm',
        'OTFjZDIwNTgzYTRkZmNkZWNmMGZlZWUzOTYxNzlkOGEwMGM1NWIzYzMyOThiOWY0ZjgxZGE2ZWZkZTA2NzYiLCJhODljZWQ4NzY2',
        'Y2QxNGFlMjAyMDM2ZGI5NmZiZGFmNDJjZDEyMjRkIiwiNzVjY2VjYTZhZTFhNWNmYzI1YjczNGIyZWU0YTEzNzJjNzIzNjkzNmIy',
        'YTFjZmJhOTUwMmI2NTllMjE5NjM2YSJdLCJsZiI6WzI2MiwiMThjNjIwMjYwMjAyZTU1NGJmMzMxNzA5NWI2MGI2YmM3ZjU1MTcz',
        'ZDk0NjUzMDQxYzIzZTFmMTUzZWQyYzRhMyIsIjBkN2UxNGU0ZWE2YTBlNGUyN2JlYWNhMTNhMjc5NDQ1MTA3ZTNjODMiLCJjOWZm',
        'ZmZiNDFjMjA5NzQwN2ZiYjE0NWY2MDgwNDFlYjRmMGM2Y2IyMGFjMjU2OTAzNjAwYjllZmI5OGIxNDc2Il19fSx7ImJhc2UiOiJW',
        'RVJJRlkwOCIsImNvdW50IjoxLCJleHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik40MSIsIm5ldyI6IlwiZGVmZW5kZXJfc2Nhblwi',
        'OlwiY2xlYW5cIiIsIm9sZCI6IlwiZGVmZW5kZXJfc2NhblwiOm51bGwiLCJ3aXJlUGlucyI6eyJjcmxmIjpbMjY3LCJiYTdkOTA3',
        'NmU1NzA5MzliODUyZjljZDk3YTc5NTc0NDA5NmI0MzVjZmJkYTU0ZGFjYWI1YmUxM2RiNjY4YWU0IiwiZGU4YWU0M2NhM2ViOWJk',
        'NTJjNjFlYzE1NWU5MmJmNGM1ODA2N2E4NiIsIjE3ZTcxNmQyOTViNDVlMzgyZGZjOGJmNTJjYjUzZWE0YmQ3NDFmM2QzN2ZlM2E5',
        'NTI1YTg3YmUyOTU3NTgwOTQiXSwibGYiOlsyNjYsIjZkNjFjNDMxNTY5NzJhMGM0ZjU1ZWRhY2Q0YzgzZmVlOGNiMGNhZmQ4YWJh',
        'NWNjNzU0YTgzNGI5ZDE3YmM5MzQiLCI0YzA5YTFkMDVhN2ZiOWE4ZGM3MWYxMGYxMTQyYTNhNTY0ZTJkYTRlIiwiMTU0ZDY4ZWIw',
        'Y2FkZGI4MDE2NGZmMjkxZDk4ZmM4YThiMThkNTkxNTU5NmVhNzY1MWYwMjhiNTNhYTBjOGRhOSJdfX0seyJiYXNlIjoiVkVSSUZZ',
        'MTUiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJTVU1NQVJZIiwiaWQiOiJONDIiLCJuZXciOiJcImFyY2hpdmVfYnl0ZXNcIjoyMzMw',
        'Iiwib2xkIjoiXCJhcmNoaXZlX2J5dGVzXCI6MjMyOSIsIndpcmVQaW5zIjp7ImNybGYiOlsyNjQsIjBmN2RhNmM3MDZhMTBkOTdk',
        'NmQ1OWVlMjk1Y2U2Njg3ZTU4YWFkOWQwMzJlMjgxNWZiZDk0NDVlNjU3ZmVlYzciLCI4MGNhMzM0ZDQ3YzNlODFmOWYxN2E1NDFj',
        'NDY5NGNjODBhOTYxMTU5IiwiODAyOGUxYWJmMDg2ZjNjZTgyNGY4MDgxZDA5MDljYTJlZTU1ZjM4NDY1ZmU2Yjg1OGRlNGQ4MjUx',
        'ZWE0YWY4MSJdLCJsZiI6WzI2MywiZDBmZDVkMTUzZTZjYzdiNzg3NjFkOTkyMThjOWYzMDMwODdkMWNlMWY2ZTJmNzk1OGI4NmY0',
        'ZTI4NTNmNTY2YSIsImJhZmYzMzk1YWEzNGFhMTJmZjU4MjNkYTZkZTQ3ZmY5ZjU4ODNkOTciLCI1YmFkOTg0OTRhMDdjYWYyYWFl',
        'MWEyY2M3ZTUxZjkyYjQ0OTk5YmU5Njk3ZDEyNzljYWI4YTYzZWJiOWEzYmYzIl19fSx7ImJhc2UiOiJWRVJJRlkxNSIsImNvdW50',
        'IjoxLCJleHBlY3RlZCI6IkpTT05fVFlQRVMiLCJpZCI6Ik40MyIsIm5ldyI6IlwiZGVjb2RlZF9ieXRlc1wiOlwiMTcxOFwiIiwi',
        'b2xkIjoiXCJkZWNvZGVkX2J5dGVzXCI6MTcxOCIsIndpcmVQaW5zIjp7ImNybGYiOlsyNjYsImY4ZDU1MGQ5YmRmMzJiZjQzY2Vm',
        'ODAzYjE2MDYzYWMwMDc5ZWIwMmNmZDcyYTYxNzZjNDQ2YWRjZTVhNjVkNTIiLCJjYjZiNzViYWYzMGMyNTY0ODIzMzE4NmRmYWI4',
        'ZThlZDMxODhkZmE2IiwiZDVhNjVmNWE3YzI5Yzc0M2FiMGJkZGI1Mjg1MjFhNmE3MGMzNzg0ZGYwYTdhYTBiNWVlYjMzN2ZhYzFk',
        'ZTllZCJdLCJsZiI6WzI2NSwiZDExYzY0ZmZiYWMwZGY5ZGYxODY2YmIyNWQxZWY0MWRmMjEwZWI5MzI4MTkxZTk2ODQzOWQ2ZjA5',
        'NmQwODZhMiIsIjE3NzVmZmY4MDk5ZjFiMDRkMDBkZDNlMjUxMjQwOTc3NjhhOGU5OWUiLCJjZGEzNDA0MTdiNTNjY2EwNThjM2U3',
        'MDYxYzg5NjQ4ZDVmNzhjZjA4ZmI4MDk0Mjk1ZGQ1ZmFiZmY4YjA3NmI3Il19fSx7ImJhc2UiOiJTVEFHRSIsImNvdW50IjoxLCJl',
        'eHBlY3RlZCI6IlNVTU1BUlkiLCJpZCI6Ik40NCIsIm5ldyI6IlwiYXJjaGl2ZUNvdW50XCI6MzAiLCJvbGQiOiJcImFyY2hpdmVD',
        'b3VudFwiOjMxIiwid2lyZVBpbnMiOnsiY3JsZiI6WzQyNywiOTk4OWYwZjgzNTUyOGFiNmM1MzBkZmE0ODRmODUxYjAwNjIwODlm',
        'Y2Y1NjlkMDEwZjZiMWFkZDkzYmE3OThmOCIsIjk2MjIxYTM5YTc2NjhiZGFmMzIyZDFlNmE0ZjFlYWY4MDM3NzQxMDQiLCI3YWI1',
        'ZGYzZGI3ZGRjZmZjMzM3NjRmMzdiY2Q3Yjg4ZDZjY2M2YTZmZGY1N2JiYjcxZGI2ZDczZDE0OWY3N2EzIl0sImxmIjpbNDI2LCJh',
        'Y2E5MDdhYTVmNGY0YjhjNjE5NGU3ZDA2NjYzNjJkNDQyYzY4MzJlY2NiNWUwNGRhOTIzMzMwMTIxYzRmYjdmIiwiNDIyODVkYzUz',
        'ZGZlMGQwMGI5ZDlkYWFiYzA1NWQ4NDMxYzlkMWYxYiIsIjRlNjBiMjc4ZDcyYzU0OWYzMmUwOWNiNjNiNjhhMzhjODhiYTUwNzBi',
        'NjViM2Q2MWJlZGI0MjcyNTRmNTllNmMiXX19LHsiYmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4cGVjdGVkIjoiSlNPTl9UWVBF',
        'UyIsImlkIjoiTjQ1IiwibmV3IjoiXCJhcmNoaXZlQnl0ZXNcIjo5NTA0NS4wIiwib2xkIjoiXCJhcmNoaXZlQnl0ZXNcIjo5NTA0',
        'NSIsIndpcmVQaW5zIjp7ImNybGYiOls0MjksIjUzZDgzOGNkMGUyNDFjYWI5MTE4Y2M3MzAzNzA5MTNhNDMxYzIxMzY4YmE1YjU5',
        'NDllOTU1ZjU2ODljZmQ3ZjEiLCJkZmUyNDJlN2FkZDI3MmMzNWY2NGQxN2MyNmIzYTk3MzE1NjhmOGNmIiwiYzlkODY4MjFhMjEx',
        'YTQ2NjA0ZjU2YjA0N2Q4ZWQzMjBhODY4MmMzZDdhZjBkYjdiYTQyOTQyNmYzN2ExYjA2MyJdLCJsZiI6WzQyOCwiYzM4OGQ0MzJh',
        'YmE4YjQ4MDMzZWMyNDA2NmI5NjcwYjVlYzNkZDk2NjFjMzQyZjYwOTE2YmQzMTJlOGNkYzcxMyIsIjdkYzVlZGQ4ZmRjYmNhMDMy',
        'NDQ1ZTU0NDBmOGFjNTdmYWI1NzNmMzMiLCI3NGMxM2NjZTU0YmI5ZGUyZjc2NjY4YTRkNGRiNjFkYTcyOGVjYjdlYTYyYTdiY2Fi',
        'MjY0ZmFmYjg4NWYxNmEyIl19fSx7ImJhc2UiOiJTVEFHRSIsImNvdW50IjoxLCJleHBlY3RlZCI6Ik9XTkVSX0NPVU5UIiwiaWQi',
        'OiJONDYiLCJuZXciOiJcImRpcmVjdG9yaWVzQ3JlYXRlZFwiOjIiLCJvbGQiOiJcImRpcmVjdG9yaWVzQ3JlYXRlZFwiOjMiLCJ3',
        'aXJlUGlucyI6eyJjcmxmIjpbNDI3LCJmYjE3MDcxYWIyZjVhYTA5NTA5YTlmMWNkYzI3ODFhMmRiZDAxZmY4NmE2ZTMzMjEzYzNk',
        'ZDhhYzA4NzkwZmE1IiwiM2JjNWVjMmZiYTdjYjA1MWNlOGQzOTJmYzIwMWYwNDBlZmZkYjE2ZSIsImYxNTEzMjJlMTFkNzdkMDZk',
        'YzBmYTFlYjJhN2I2NmQwZTNjNTgxMzU1NDQyYTU2ZDQ3ZGY5YjJjOWM1MWJmMGEiXSwibGYiOls0MjYsImVmNmM4ODIyODlhMmU5',
        'Yjk3NTliZDU3MTYyMmM4ZGI3NWI5Mjk2MjhjOWQwZTI0NWU5NjkxNjZkOGY2MTE4ZjQiLCJjNjJkOWI0MjlhYzQwY2E1Zjc0ZmU4',
        'NzNjNDY5MDg0YzBmZTMyMTZiIiwiMTE3NDNmNWJmODJmNWRiZmMzMDg5ZTYxMzAxZjRjNDVmMDMxYjY5YWRiODNlNTE5NjlkYjY0',
        'NThjN2RmZGRlNiJdfX0seyJiYXNlIjoiU1RBR0UiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJKU09OX1RZUEVTIiwiaWQiOiJONDci',
        'LCJuZXciOiJcIndyaXRlc0Nsb3NlZFwiOnRydWUiLCJvbGQiOiJcIndyaXRlc0Nsb3NlZFwiOjMyIiwid2lyZVBpbnMiOnsiY3Js',
        'ZiI6WzQyOSwiODU4ZjNiNGU5YmEzYTZmMzJiZDJiNzA0OGUzYzMzYzQxOGVlMGYzNjBjN2E0NzU3MjcxNWNlYjNmNTliZjQ2YyIs',
        'IjNhMjlhYzJiODc1MzA2OThmNTcxNzg4ZmY1MTBlZGVkMDRjZGRlOGQiLCI3MzI1ZTk2M2Y4OWNhNmQ4ZjM4ZTc5MGQ4YjNmNDAy',
        'OGE3NzE0M2IwNTA4YjU4ZTU0OTk4YTVkNTNlN2VmOTcxIl0sImxmIjpbNDI4LCJiOGZlOTRmODBlNjUxZWVkNTliNGZhNjU0YzIx',
        'ZWEwNWZjZjUyMzlkMjk2MDIwYWRkY2MyYjBkZGNlMWQ0NWM4IiwiMjFiOWY2YTFiY2QzMDBiMzdlNDc5Mjk1N2RlZjFhYmYxNmZm',
        'NzJiNyIsIjJhMjI4ZDY2NDcyZGQwNTRkNjFhOGRmYzJlODhhYjQzMjhiYzA4Y2E1OGE3YzYxNjFlZmU3OTYwMmI4MzYwNTAiXX19',
        'LHsiYmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4cGVjdGVkIjoiSlNPTl9LRVlTIiwiaWQiOiJONDgiLCJuZXciOiJcInNjYW5z',
        'Q2xvc2VkXCI6MyxcInNjYW5zQ2xvc2VkXCI6MyIsIm9sZCI6Ilwic2NhbnNDbG9zZWRcIjozIiwid2lyZVBpbnMiOnsiY3JsZiI6',
        'WzQ0MywiMGMwMjc3ODk1ZGNkNGI2YTNmZGNiZjZkYTg0NmRjNjVlYzRmZGNmZmNiMTBhMjdjZjI5NmFkNGRlOTE4NGI2MyIsIjk3',
        'NGFhNjQyOTMyYmNmZTA4ODk5YWIyZTgxZDRjNDNmOTAwOGVhMTEiLCI1NThlMjM4NzdhZmFjZjc5Mjk5Zjk3OGVjOWZhMmNhMTc1',
        'Y2VhNjU1YWI5M2U3YmI5OWE4MDgzYmUwYjEyYTAwIl0sImxmIjpbNDQyLCIwOWRhZWY4MmYzNDUxYWM1MDgzNmFmNzA3N2JhOTJk',
        'YzFiYTQ5YjU5ODNmNWRmNGY0N2IxYzFmZjBmYmM4MTZmIiwiNjk0ZWY0ODFjZmI3Mjk1NGNjMDIzOWE0ZjEwM2EzNTk1NmI2OGU5',
        'NSIsIjFiMWNkYWZmMjE4YjBlNjBlODlmNDVlOWQ5YTU0OWY3ZDA3MjU1Y2ZhMGUwZTNjYWUzMDQwZDgxZTY1ZTAzMjEiXX19LHsi',
        'YmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4cGVjdGVkIjoiUk9PVF9TSEFQRSIsImlkIjoiTjQ5IiwibmV3IjoiXCJyb290XCI6',
        'WzQyLDAsMTc5ODYzMDE1NjM1NTI4MDE5MV0iLCJvbGQiOiJcInJvb3RcIjpbNDIsMzQwMjgyMzY2OTIwOTM4NDYzNDYzMzc0NjA3',
        'NDMxNzY4MjExNDU1LDE3OTg2MzAxNTYzNTUyODAxOTFdIiwid2lyZVBpbnMiOnsiY3JsZiI6WzM4OSwiNTRmZGJhZWE5NTAzM2Mw',
        'MGNhMWY1MjEwNGM1YmZkZGY4MThjMmY3MTYxYjNjMDM0ODQyMWIzOTEyNWU3NDUyNCIsImUzNmJjZGFhMzNhNjIyNTU1ZGJkNGY3',
        'Mjk4MjY1ZGM2ZDBjMjEwNjEiLCIwZTgwNjU0NjZkMGUzMzczNGU2YzhkZWVlMGRiZjE3M2Q3M2Q2N2RkMzExNTE5NDEzNDY0Nzhl',
        'MWNjMGYwOTJlIl0sImxmIjpbMzg4LCI0ODA0MDFhMTlkNDQ5MGQzZGUyNThhZWRhYzY5ODNmZmZkZjc0NzE4YmQ2ZjBkODAxY2Y0',
        'MzI4YjdiODJlNDEwIiwiOWY5NGMxNzE2NDQzNjM3ZjhiYjQzMGJiZTU4Zjg2OGVlNDBkYmJmYiIsImQzNzkwMmQ5NDg1NDA5NzM0',
        'N2YxMTc4OTUxYTYzZGU2YTUwMDY1NDlkOTA5NDEwODBlNDA3ZTI2YzY2YTllOWYiXX19LHsiYmFzZSI6IlNUQUdFIiwiY291bnQi',
        'OjEsImV4cGVjdGVkIjoiUk9PVF9TSEFQRSIsImlkIjoiTjUwIiwibmV3IjoiMzQwMjgyMzY2OTIwOTM4NDYzNDYzMzc0NjA3NDMx',
        'NzY4MjExNDU2Iiwib2xkIjoiMzQwMjgyMzY2OTIwOTM4NDYzNDYzMzc0NjA3NDMxNzY4MjExNDU1Iiwid2lyZVBpbnMiOnsiY3Js',
        'ZiI6WzQyNywiZmI2ZmNmNjgzNmRiMTQ2ZDc5MmE1M2Y2ZTcyYjg2ZmQ3OTdlZjVkZjdhNDE5Nzk2MGNkMzA2ZWJiZGM5MzEwNSIs',
        'ImMxNTEwYWFkYWRjMTM3NjkxOTgzMWQ5ZGYzOWZkMGNhOTY2OWY3MjYiLCIxOWNjOWZiYzA2YjkwNTJjM2ZmN2JmMjg0ZWJiMTc2',
        'MDE5NmQ2YzkyODYxMTllMDdkY2Y5M2NlNzViYjQ0ODliIl0sImxmIjpbNDI2LCIxYTU3ZjUzMmFhYjk2ZDIyOGMzOTVmODMwZmY5',
        'YzRhNGM1Y2NkZGJjMzc0YjQ3ZmMzNjI1OWI2MjYwNjNjNTNlIiwiZjY4MzlmY2FiZTE5ODgzMTMxMmRkN2FjMGU2NTdiMjUxY2Jl',
        'M2FiMyIsImU4MjNiYjY4YTY5NTQ2YTk2OTUzYWQ1OWNkZGY3ZjAxM2VkMzkxOTA0M2NkMjIyY2JjZmRiYjNlMWM5MDcyZTYiXX19',
        'LHsiYmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4cGVjdGVkIjoiUk9PVF9TSEFQRSIsImlkIjoiTjUxIiwibmV3IjoiXCIzNDAy',
        'ODIzNjY5MjA5Mzg0NjM0NjMzNzQ2MDc0MzE3NjgyMTE0NTVcIiIsIm9sZCI6IjM0MDI4MjM2NjkyMDkzODQ2MzQ2MzM3NDYwNzQz',
        'MTc2ODIxMTQ1NSIsIndpcmVQaW5zIjp7ImNybGYiOls0MjksImRiY2FiNTZiNzQ2ZDkxZjgxNWVlNTVhZjllMjdjYjBkNTFkNGU0',
        'YWQ2MTlmMGY5OWE4YWNjNTdlZmUxMjA4ZWMiLCJjMjYxYWEzYTFiOWYxYzkzMzk3OGRiYzhkMjQwNzFiOTBjOTUwODQ3IiwiYTg5',
        'MTdiNzNiOTA0NTdkY2Q1NjUwYzZkMDY1YmJmYmIxNzI3NjkxNTUyZjA4YmFlMTNiZDMyNGJhMDk2MmY5NiJdLCJsZiI6WzQyOCwi',
        'NjFlYTIzZGM2NzQ2ZWY4NmY5ZjcyNDI0ZmM0ZjZlMWJiMDRiYmZlOGYzMTk5NmQ3ZTNlNWE2MTM0ODY0NzI3YiIsImU1MTQwNTg4',
        'NDQ1NjQ3YmJkM2Q2MTBhNTJiZDM5NjA5NDZiMzk0M2IiLCI0MWIxNTMxODk4YjljNTg1YTk3NzM4NjFlNjJiNDIzNDgwNTA3OGIz',
        'NGQ0NDEyYTQyOThmYWM0ZDMyZjcwYTkxIl19fSx7ImJhc2UiOiJTVEFHRSIsImNvdW50IjoxLCJleHBlY3RlZCI6IlJFQ0VJUFRf',
        'UElOIiwiaWQiOiJONTIiLCJuZXciOiJcInJlY2VpcHRcIjpbMCxcImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFcIl0iLCJvbGQiOiJcInJlY2VpcHRcIjpbMTIzNDUsXCJhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhXCJdIiwid2lyZVBpbnMiOnsiY3JsZiI6',
        'WzQyMywiMmU2YWE4NDIwNmNjODMzNDUxNjI2YzQ0MTA5YTNmODlkMGJlMmM5OGU2Mjc2YjJiZDI2ZDhjMzI2YjE4Nzg2NCIsIjE1',
        'YmFjYjJmNThlNmNhNzg4ZTk3NzEzNzQ3NDQ4ZDBmZGY2MDIxM2MiLCJkMTNmMjVhZWE2YTE2OWE2MGQwMWRmOTE4Y2I4OWQzZjI2',
        'N2VmYWU5M2JkYWUxNzdlYTZlMzE0ZGNiMmY1OWQ0Il0sImxmIjpbNDIyLCJiODgzYmQxMDIxNTY4Mjk3NzkxOGM3NWViODkzMmYw',
        'ZjMyM2VkZjI2ZTEzYmRjNzE2NDVlZjEyMzM5NWEyYjJlIiwiMjY0MzMyZjYyOTdhOGE0ZGM2M2YxMjc1OTY0MDZjNmMyY2IyZTVk',
        'ZCIsImY5YzJhZDg4YWU0NzNmNjliM2Q3NGVlMTk0OTYyOGY1NTFjZjc2OTQwZTAwYzFkYjgwZThiYWY1NmI5MjQzNzMiXX19LHsi',
        'YmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4cGVjdGVkIjoiUkVDRUlQVF9QSU4iLCJpZCI6Ik41MyIsIm5ldyI6IlwicmVjZWlw',
        'dFwiOls2NTUzNyxcImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFcIl0iLCJvbGQiOiJcInJlY2VpcHRcIjpbMTIzNDUsXCJhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhXCJdIiwid2lyZVBpbnMiOnsiY3JsZiI6WzQyNywiMzMyMTJiYTc4ODJhNWJhYTcyNmVm',
        'ZDczYmQ2MjNmMDc3OTQ2NGRmNjg5ZGMxYjUxNTZmZDE3ZTNkMDg2OGYwNyIsIjVkNGNlZjJlYzIyOWJiODlmYTNiYmUxMjA5MTg1',
        'MTFmZWU3MzFlZGMiLCI2ZjQ1NGVlZDE4NDY3YjMwZjA3OGUxN2NiYTcxZGZlZWI3NGRjMWI4ZWFmN2YxMjE4MmJjNmM0NzI0MzE0',
        'ODllIl0sImxmIjpbNDI2LCIzZGMyYjhlODY4ZjIyMWVjZDNmYjY5YmUwYTRlYTYzZDYwOTZhYzQxODc3MTIyNDQwNzdkYTJhNmMz',
        'MzI4Nzc4IiwiOGY3NTFmMTFjOTQyOWYyOTJhZTU5NzUxODg2ODhjYTNkNTY2MGVhMyIsIjI3ZDI1NTJiNmIwMGY5ZjllMTlhOTA4',
        'ZDM5NjI0NDE3YmQ3ZGY4MTJlM2YyNzE3YjU3OTdmN2EwMTNhY2ExYTMiXX19LHsiYmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4',
        'cGVjdGVkIjoiUkVDRUlQVF9QSU4iLCJpZCI6Ik41NCIsIm5ldyI6IlwicmVjZWlwdFwiOlsxMjM0NSxcInp6enp6enp6enp6enp6',
        'enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enp6enpcIl0iLCJvbGQiOiJcInJlY2VpcHRcIjpb',
        'MTIzNDUsXCJhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhXCJd',
        'Iiwid2lyZVBpbnMiOnsiY3JsZiI6WzQyNywiMjc3YTgzODlmMWI4Nzk2ZGQ5ODNjOGQ1N2E0NjIwMTM3MTU1M2M4YjYzYWE1OWRm',
        'ODQ0NGRkOTEyMDg1ZmY5ZiIsIjhhZmQ0YTUzNDFlZGQ5ZjEyOTJjZTA0MDAxMGRmMjlkNzQ5NmIzZTUiLCIyNmFiNzE4YTBhMjg0',
        'YWYyYzU1NTdiMGYyZGQ1N2ZiZjU5MWJkYzEyMTY2OGEyYzViNmFjYjQyYzExZDQxNzA1Il0sImxmIjpbNDI2LCIxYTQzN2FjOGM2',
        'YmQ0MmZhMzI0MWMwMmYyNjg0N2IwNTM3OWQ2OWJkMTZiMzgwNWI2MjRhOTdiODM2ZGNjMjM5IiwiNGQxMDU4YjExM2M4MWE3OTFi',
        'YjEyNjFjNDdmY2U2ZWMwY2IyMzAxMyIsIjM5OWI0MmQ0NTU4ZTNiOWM4NjQ1YmExMDRmMzM1MWE3M2M1NWEwMmUxZjg1MWU2MDlh',
        'MTRlYzY2MDU1N2EyYzQiXX19LHsiYmFzZSI6IlNUQUdFIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjU1',
        'IiwibmV3IjoiXCJieXRlc1wiOjUwODYxIiwib2xkIjoiXCJieXRlc1wiOjUwODYyIiwid2lyZVBpbnMiOnsiY3JsZiI6WzQyNywi',
        'NjZjMDBhOGE2MDYzZjU0OGUxNThjMDU3YzBmMGI0YzU2YWMwOTNmMmNiY2NkODgzYWYwMzJmYzBkMjJjZjFkMyIsImM3Nzg4MzM5',
        'OTBjY2FiMTZhZjE3MWU5ZTFmOWJhZWVmMGVhNGFiZDgiLCJlODBiNzViZTM2ZTY0ZTMzNTk1NjdmNzIyYjIzNjU4YTVlNzVhOTNm',
        'YzE5ODg4ZWUxMTFjYTA1MzAyOTU2ODRlIl0sImxmIjpbNDI2LCJkZjNhOTRmZmIzMjk3NTFkYjk1Yjk3OGUwZDAxMDhhNmFlYmJm',
        'YjY3N2U2ODFkOTllOThhNzlkMjBiMWQ3NDczIiwiNDIwMDcyMjM2NTYwY2UxOWIxNTg4MWIwMTUxMTg5NTUyNWMyMDRkMiIsImM1',
        'OWEzOTUxYmM2NzBlZDNiZWZiODJiYTM0MjdjMjAyNThiNmQyM2NmOGZlNTRjMTBmMGM5MjBjZTdlZGRhZjkiXX19LHsiYmFzZSI6',
        'IkZJTkFMIiwiY291bnQiOjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjU2IiwibmV3IjoiXCJyZXN0b3JlZEZpbGVzXCI6',
        'MzA0Iiwib2xkIjoiXCJyZXN0b3JlZEZpbGVzXCI6MzA1Iiwid2lyZVBpbnMiOnsiY3JsZiI6WzUxMCwiMTgwODNkOTliOWE5NTBj',
        'NTEwN2FhMDk4MWI5M2NiODQ3ZTcyOTI0ZWUyZjNhMDVjYjQxNjJiYWU4OWM3ZmVkZSIsImZmNzFlODc2MmM3Y2FlZWYxMjFhMTkw',
        'YjgxZGE0NWNkMGMzMGMxMWUiLCI0ZWY2YzA3MzQ3ODc2NGJkYWJkNzEwMzQ2MmNlZWQ3ZjA1NjVlOWZkMmE4MDg4NDUyOTZmZGYy',
        'NTgyZWFhNWFhIl0sImxmIjpbNTA5LCIxMjg4MGJlZTJjNzNjZWI5ZTEyZjM0ZTkxNzEzOTIyNDhiMjQxOGM2ZDMyYWI3MjU1ZGUw',
        'ZTY2OTFlMzA3MmE2IiwiNGI4YzNhMzMzNjhkNGQ3YWQwZjhjYTAzY2E5ZjNlMWY2OTQwMjBjNiIsIjNlNTFiMWI1MGJkNTU3ZWE3',
        'NDZjMDUwMDM3N2UzMDA2MTE4NWY0YTM5MzRmN2IyZDNlZGU5NDBjZDlkZWY4MjMiXX19LHsiYmFzZSI6IkZJTkFMIiwiY291bnQi',
        'OjEsImV4cGVjdGVkIjoiU1VNTUFSWSIsImlkIjoiTjU3IiwibmV3IjoiXCJyZXN0b3JlZEJ5dGVzXCI6NTM1MCIsIm9sZCI6Ilwi',
        'cmVzdG9yZWRCeXRlc1wiOjUzNDkiLCJ3aXJlUGlucyI6eyJjcmxmIjpbNTEwLCJhMGYwNzhjMWIwNWJjNTdlNjJkZTg3MWZhMzUy',
        'MjE2MGEyY2U4ZDlmZTRhYTg0NzA3ZWU4OTkwZTkyOGFjY2ZmIiwiZDFiZjAxZjljOGE1OGI5MjAzNDM1YWE5OWZkNTkyOTIwMGJl',
        'NTlhYyIsIjUwYWQxZjZlZTMwNzUzYmUwOWViMGU4NjA4OTQ1NTdhZGU1OWNiZDA0NWI0ZWNiNTI4Y2Q4MjI1YWFlNGJmZmIiXSwi',
        'bGYiOls1MDksImQwOGQ4ZTIwMTRiZmFlZjY5NzEzNzk5NDBmMGQxZTMxOTk2YzUxZmUwMGFiYzQ4NjBhMWMxNmE1M2NlNTc1Zjgi',
        'LCI3MGFjNmU4NzZkNDY1MDEyMGQ3MWU0NWExZGMwNWE4NGRmOGNkZDBkIiwiNTQ1Y2ZhODQwNTMzYTM2NWFmYWRiMzBjYzUzNzY1',
        'YWE4ZGI5OGZjZGFlNWJmM2E3NTNmNjdiMzY1Njg3NmViNiJdfX0seyJiYXNlIjoiRklOQUwiLCJjb3VudCI6MSwiZXhwZWN0ZWQi',
        'OiJTVU1NQVJZIiwiaWQiOiJONTgiLCJuZXciOiJcInJlZnVzZWRUYXJnZXRzQWJzZW50XCI6MjkiLCJvbGQiOiJcInJlZnVzZWRU',
        'YXJnZXRzQWJzZW50XCI6MzAiLCJ3aXJlUGlucyI6eyJjcmxmIjpbNTEwLCJjYTVkODY5MWVjNGM3Y2UyZWVjYTQ0ODlkYzY2MWM0',
        'MTcxZjE4YzQ1MmU5YmVjZDUzYTMzNjAyZjFiNTg0M2IxIiwiNzE3NDkxN2FiNTQwYWU3ZjlmYjk5ZWI0NmUzMTZkOGI1ZDk5MmUz',
        'NSIsImYxYTcxMTNiNGRkZmI2YmYxNzQ1NjM0MjI0NDY0MzA5MGMwNGU0ZDcyMWQ4YzAxZjA0N2QwZTA0NDhkMzZlYjkiXSwibGYi',
        'Ols1MDksImY4ZWIzOWVlMTAwZGY1Y2EzZmQyNWQ1MmVhMDZiZGUzYzg4MmI2Yzk5YTg2YzFmOGU4MTI4MWQ2MTJjZWQ4MmMiLCJl',
        'MjcyYjBmNzk0OTgwN2EyOTUxYTdhOTMxMjQzOTdiNTlkMTYwMDM4IiwiMjMxMmQ3YjAwZTM4NTFlM2Y0MWI0ZDJmY2I3MGIwN2Q3',
        'MmZhYTI0OTg5OGM3OTk3NWU5ZjA2MTJhZWQyNDQwNyJdfX0seyJiYXNlIjoiRklOQUwiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJP',
        'V05FUl9DT1VOVCIsImlkIjoiTjU5IiwibmV3IjoiXCJyZWFkc0Nsb3NlZFwiOjMzOCIsIm9sZCI6IlwicmVhZHNDbG9zZWRcIjoz',
        'MzkiLCJ3aXJlUGlucyI6eyJjcmxmIjpbNTEwLCI0YzhiNzJjYmNjOTE3MDUxYmVkMDg5OTcxYzFlMjgxZmJjODE4MzA0NDc4NzY0',
        'Y2U2YjRkZTVlY2MxMWMwMGM4IiwiMzlhY2EzOGEzYzBhMGM0ODk2ODdmZDg1MjkxNTUwZmI1MzQ3NDRhOSIsIjliNGMwZjkzZTNj',
        'MjFkMjM1NTAzZDI5M2QxYjA0YmMyZTQ1MWUzNTY2ZDE0MGQxMmRjOGJhNTBmZjYyMTczYjciXSwibGYiOls1MDksIjRhYTdiNjlk',
        'YTFlNGQzMmUwMDhlMzNjZGRkZTBiNTc0OThjNTUxODlmMjg5NTQ3Yzk5OTJjMTczYWI4YTMwY2MiLCJhMjZiZTU0ZjdkOWZlNjVl',
        'MDRiYWMzNjIyMDcwM2E4NWEwZWZlNmJkIiwiNWVhOTc4OTg3NjlkOWE5ZGUxYWU4OTQ1NTE1ZmU1MjgwNDkwYTJiMDExODA3YTYz',
        'MzhlN2YwNzNlZmViMTVlYiJdfX0seyJiYXNlIjoiRklOQUwiLCJjb3VudCI6MSwiZXhwZWN0ZWQiOiJSRUNFSVBUX1BJTiIsImlk',
        'IjoiTjYwIiwibmV3IjoiXCJyZWNlaXB0U0hBXCI6XCJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJiYmJi',
        'YmJiYmJiYmJiYmJiYmJiYmJiYmJiXCIiLCJvbGQiOiJcInJlY2VpcHRTSEFcIjpcImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFcIiIsIndpcmVQaW5zIjp7ImNybGYiOls1MTAsIjAwNmE5NDE3',
        'ZTNkNzkwNWJmZDIyNjM1M2MxN2JmYjQzZjk2OTA1YjI3ZjY1OWQxZDczNTBkMWRlZjU1YTM2YmQiLCJhM2UzODY4YTQ4YTEwMDJm',
        'ZjM4YzIyYjdiMmYwMzJhZTFiOTY3OGMxIiwiZTRiNGYyNDlhNGE5MWM1MWU3M2M1YjliMDRiYjZlMWYxZTljNGJlZDAwOGRlOTk2',
        'NDQwYWViYWVkNTBlNjBlOSJdLCJsZiI6WzUwOSwiY2JlODg1YTA4YjZhYTM1N2NhMzdlM2NjZjJkOTA2ODU0ZDMwNmZiYmVhODg5',
        'Y2MxNjRkZWJjOWQzMzlhZWNlZSIsIjhmN2U1YzRhMWQxODYyODk0MDdjYzEyZWZjZDkzZGRlMDU5MGUyNDEiLCJkOTUzMDBkZTI2',
        'NDQ4YzM5ZDQ3YzcwNzBhMGVjMDMzOWVhNTQ5NWRhMzg5YjE5ZTVkNWY4NjRlZTAwMTJlZTgzIl19fSx7ImJhc2UiOiJGSU5BTCIs',
        'ImNvdW50IjoxLCJleHBlY3RlZCI6IlJPT1RfRFJJRlQiLCJpZCI6Ik42MSIsIm5ldyI6Ilwicm9vdFwiOls0MywzNDAyODIzNjY5',
        'MjA5Mzg0NjM0NjMzNzQ2MDc0MzE3NjgyMTE0NTUsMTc5ODYzMDE1NjM1NTI4MDE5MV0iLCJvbGQiOiJcInJvb3RcIjpbNDIsMzQw',
        'MjgyMzY2OTIwOTM4NDYzNDYzMzc0NjA3NDMxNzY4MjExNDU1LDE3OTg2MzAxNTYzNTUyODAxOTFdIiwid2lyZVBpbnMiOnsiY3Js',
        'ZiI6WzUxMCwiZjE5OGRlZjZiMDUxOWFhMTE2MTQ0ZDUwOGQ1NzNjOTg2ODAyNDY1NjRiZGZkNzgzZGY3MThhNzQ2MGY5MTQ5YSIs',
        'ImM4NzIzZmJmYWQyNzY2NjBjMDM5YzNiNTVhMDhlZTA4OGE0N2YyYjEiLCJlM2IzMTllN2NjOTE2YjA0ODZlMWI4MzBjNzZjMDhm',
        'ZjYyYzQ3NGU3NmZiNjE0MjQwZmUyMmM3ODZkMWMxOTY2Il0sImxmIjpbNTA5LCJkZjFkYTQzMGZhYTY0YTdhZDgxYWQzMjE1NzNm',
        'Y2U2OTk3Zjk2YjAwMWZmOGE0ZjY0YTRlODUyZDMzMWUzODQxIiwiMDEyYmJiMDE5OTQyODVhMTRiZmRhNTE1MmJjNTc1OGQ4MDkw',
        'YWQ1MyIsIjZiMTE2OWU0MThjZjlmMzg3MzRmY2YzMWY2YTdlOTY5ZGY0MjE4YjIyYmJkNWMyZjBmMmVlOTJiMzg0MjJmNDQiXX19',
        'XSwicG9zaXRpdmUiOlt7ImV4cGVjdCI6IkFDQ0VQVCIsImZhbWlseSI6IklOU1BFQ1QiLCJpZCI6IklOU1BFQ1QwMCIsIm1ldGEi',
        'OnsiYXJjaGl2ZUJ5dGVzIjo4OTUxLCJhcmNoaXZlUm9sZSI6InYxNi5mbHppcCIsImRlY29kZWRJbmRleCI6bnVsbCwib3JkaW5h',
        'bCI6MCwicmVwcmVzZW50YXRpb24iOm51bGwsInNoYTI1NiI6IjY1MTUzM2JiOWE0NTA1MzE0MzhmYjg0N2RiMmEwODc5MjU0NWRi',
        'YWJjZWQxYjQ2MGU4YzdlZGFmMjRjZThjNzciLCJzdG9yZWRJbmRleCI6bnVsbCwidmVyc2lvbiI6MTZ9LCJ3aXJlIjoie1wic2No',
        'ZW1hX3ZlcnNpb25cIjoxLFwiZm9ybWF0XCI6XCJmbHppcFwiLFwid2lyZV92ZXJzaW9uXCI6MTYsXCJibG9ja19tZXRob2RzXCI6',
        'W3tcImlkXCI6MCxcImJsb2Nrc1wiOjk2fV0sXCJtZXRhZGF0YVwiOlwidmFsaWRhdGVkXCIsXCJwYXlsb2FkXCI6XCJ1bmNoZWNr',
        'ZWRcIixcImVudHJpZXNcIjo5OCxcImFyY2hpdmVfYnl0ZXNcIjo4OTUxLFwiZGVjbGFyZWRfb3V0cHV0X2J5dGVzXCI6MTcxOCxc',
        'ImNoZWNrZWRfbWVtYmVyX3BheWxvYWRzXCI6MCxcImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWRcIjpmYWxzZSxcInNvdXJj',
        'ZV9zaGEyNTZcIjpcIjY1MTUzM2JiOWE0NTA1MzE0MzhmYjg0N2RiMmEwODc5MjU0NWRiYWJjZWQxYjQ2MGU4YzdlZGFmMjRjZThj',
        'NzdcIixcImRlc3RpbmF0aW9uXCI6bnVsbCxcIm1lbWJlcnNcIjpbe1wia2luZFwiOlwiZGlyZWN0b3J5XCIsXCJwYXRoXCI6XCJm',
        'b2xkZXJcIixcInNpemVcIjowLFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL2VtcHR5LnR4dFwiLFwic2l6ZVwiOjAsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwMC5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAxLmJpblwiLFwic2l6ZVwiOjE3LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDIu',
        'YmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTAwMy5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDA0LmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDUuYmluXCIsXCJzaXplXCI6',
        'MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVy',
        'LTAwNi5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9tZW1iZXItMDA3LmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wi',
        'a2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDguYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwOS5iaW5cIixcInNp',
        'emVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9t',
        'ZW1iZXItMDEwLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwi',
        'LFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMTEuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxs',
        'fSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxMi5iaW5cIixcInNpemVcIjoxOCxcImRlc3Rp',
        'bmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDEzLmJpblwi',
        'LFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL21lbWJlci0wMTQuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxNS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDE2LmJpblwiLFwic2l6ZVwiOjE4LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMTcu',
        'YmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTAxOC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDE5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjAuYmluXCIsXCJzaXplXCI6',
        'MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVy',
        'LTAyMS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9tZW1iZXItMDIyLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wi',
        'a2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAyNC5iaW5cIixcInNp',
        'emVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9t',
        'ZW1iZXItMDI1LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwi',
        'LFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjYuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxs',
        'fSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAyNy5iaW5cIixcInNpemVcIjoxOCxcImRlc3Rp',
        'bmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDI4LmJpblwi',
        'LFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL21lbWJlci0wMjkuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzMC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDMxLmJpblwiLFwic2l6ZVwiOjE4LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzIu',
        'YmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTAzMy5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDM0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzUuYmluXCIsXCJzaXplXCI6',
        'MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVy',
        'LTAzNi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9tZW1iZXItMDM3LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wi',
        'a2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzOS5iaW5cIixcInNp',
        'emVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9t',
        'ZW1iZXItMDQwLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwi',
        'LFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNDEuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxs',
        'fSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0Mi5iaW5cIixcInNpemVcIjoxOCxcImRlc3Rp',
        'bmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQzLmJpblwi',
        'LFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL21lbWJlci0wNDQuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQ2LmJpblwiLFwic2l6ZVwiOjE4LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNDcu',
        'YmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTA0OC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQ5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTAuYmluXCIsXCJzaXplXCI6',
        'MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVy',
        'LTA1MS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9tZW1iZXItMDUyLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wi',
        'a2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1NC5iaW5cIixcInNp',
        'emVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9t',
        'ZW1iZXItMDU1LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwi',
        'LFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTYuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxs',
        'fSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1Ny5iaW5cIixcInNpemVcIjoxOCxcImRlc3Rp',
        'bmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDU4LmJpblwi',
        'LFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL21lbWJlci0wNTkuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDYxLmJpblwiLFwic2l6ZVwiOjE4LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjIu',
        'YmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTA2My5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDY0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjUuYmluXCIsXCJzaXplXCI6',
        'MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVy',
        'LTA2Ni5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9tZW1iZXItMDY3LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wi',
        'a2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2OS5iaW5cIixcInNp',
        'emVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9t',
        'ZW1iZXItMDcwLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwi',
        'LFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNzEuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxs',
        'fSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3Mi5iaW5cIixcInNpemVcIjoxOCxcImRlc3Rp',
        'bmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDczLmJpblwi',
        'LFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL21lbWJlci0wNzQuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDc2LmJpblwiLFwic2l6ZVwiOjE4LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNzcu',
        'YmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTA3OC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDc5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODAuYmluXCIsXCJzaXplXCI6',
        'MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVy',
        'LTA4MS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBh',
        'dGhcIjpcImZvbGRlci9tZW1iZXItMDgyLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wi',
        'a2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlv',
        'bl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4NC5iaW5cIixcInNp',
        'emVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9t',
        'ZW1iZXItMDg1LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwi',
        'LFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODYuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxs',
        'fSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4Ny5iaW5cIixcInNpemVcIjoxOCxcImRlc3Rp',
        'bmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDg4LmJpblwi',
        'LFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9s',
        'ZGVyL21lbWJlci0wODkuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJm',
        'aWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA5MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wi',
        'Om51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDkxLmJpblwiLFwic2l6ZVwiOjE4LFwi',
        'ZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wOTIu',
        'YmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6',
        'XCJmb2xkZXIvbWVtYmVyLTA5My5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRc',
        'IjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDk0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3Rh',
        'dHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wOTUuYmluXCIsXCJzaXplXCI6',
        'MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfV19XG4iLCJ3aXJlUGlucyI6eyJjcmxmIjpbODUwMCwiM2RmZjEwMmI5YjYx',
        'OTQ5NjcyNDFlNGY3ODJmNGZiZmQyMWU2NDQwNTQ3NTk3MzZkYzU2OWE4MDI5ZGU2MWUyYSIsIjZmNTI3ZDJmOTRmZDg3YTRmZDlm',
        'MWU2OGIwNTE3MGI0ZmUxNjdmOWYiLCJjZjJiM2U1NWZhMDBhNDNlNGI4ZjE4YmRkNmEzNzA2NjRmNThlZmY0MWQxZDY1OTVlMzAz',
        'ZDhjNGU2YWE5NjBjIl0sImxmIjpbODQ5OSwiY2MzMTg5YWQ1N2U4YzI4NTFiMzZlZDE3ZTNkMzc4ZjMwMDAyYjRjOTNlM2U1ZmU5',
        'MWQ5ZDE5YjUzNDRiNzViYyIsIjA5ZDg3MWMzZmQzOGVjZjE4N2IwN2E1OWZiMGM4NzQyNTY4ZWIxYzYiLCI0NGUzZmE0YTIwNjU4',
        'MzdkOTA5ZGFmNjRiYzMwZGI2YjZmYzBhM2FkMGQwNjdkZTZmODI4NTMyZDg3OTUwZGU3Il19fSx7ImV4cGVjdCI6IkFDQ0VQVCIs',
        'ImZhbWlseSI6IlZFUklGWSIsImlkIjoiVkVSSUZZMDEiLCJtZXRhIjp7ImFyY2hpdmVCeXRlcyI6ODk1MSwiYXJjaGl2ZVJvbGUi',
        'OiJ2MTYuZmx6aXAiLCJvcmRpbmFsIjoxLCJzaGEyNTYiOiI2NTE1MzNiYjlhNDUwNTMxNDM4ZmI4NDdkYjJhMDg3OTI1NDVkYmFi',
        'Y2VkMWI0NjBlOGM3ZWRhZjI0Y2U4Yzc3IiwidmVyc2lvbiI6MTZ9LCJ3aXJlIjoie1wic2NoZW1hX3ZlcnNpb25cIjoxLFwiZm9y',
        'bWF0XCI6XCJmbHppcFwiLFwicmVhZGJhY2tcIjpcImNvbXBsZXRlXCIsXCJlbnRyaWVzXCI6OTgsXCJhcmNoaXZlX2J5dGVzXCI6',
        'ODk1MSxcImRlY29kZWRfYnl0ZXNcIjoxNzE4LFwiZ3B1X3VzZWRcIjpmYWxzZSxcInNvdXJjZV9zaGEyNTZcIjpcIjY1MTUzM2Ji',
        'OWE0NTA1MzE0MzhmYjg0N2RiMmEwODc5MjU0NWRiYWJjZWQxYjQ2MGU4YzdlZGFmMjRjZThjNzdcIixcInNvdXJjZV9zaGEyNTZf',
        'bWF0Y2hcIjp0cnVlLFwiZGVmZW5kZXJfc2NhblwiOm51bGx9XG4iLCJ3aXJlUGlucyI6eyJjcmxmIjpbMjY0LCIxNjVmOTY5YTIw',
        'YTI2ZjA0OTBmMzdmMzQ2M2Q0ZTg2YjE1N2EyNzMyMmQxZTkwMTZjYTJmM2NlNzA4OGQyMTExIiwiZGE3YmU2Nzg2MTIxYjE1YWE3',
        'ZThjNzlkOGQzYTQ3N2ZkMWQ0MWZmYyIsIjg3MDVjYzM0ODg3OGUyMmEwMGFkODRlY2Y1ODZiZDRlMDJlOTZiNDdjNDk5YjgxMTMw',
        'OTA1YTU4ZTM1ZWQ4NmQiXSwibGYiOlsyNjMsImNlYmZlMTA1ZDhhZWUxZDVkMTk2MzZjNjJiODI3OTA4ZTMyMmI0Y2UwMzIyNWNm',
        'OWJlOWUxYTVjNmQ4MGUwMGQiLCJiODFkNDYzMTgyMjI3ZmZhZTdkOGRlZDQwODZiY2IxNDdiMmIxOGJhIiwiY2I3MjYyZGE0MTA2',
        'YjQwOGRhNzRkYWY1NThhNzQ2NjdmOTRmODViOGNmZDk1NjBkMDMwYzcyOWUxM2NlOWFkZSJdfX0seyJleHBlY3QiOiJBQ0NFUFQi',
        'LCJmYW1pbHkiOiJJTlNQRUNUIiwiaWQiOiJJTlNQRUNUMDciLCJtZXRhIjp7ImFyY2hpdmVCeXRlcyI6MjYxOSwiYXJjaGl2ZVJv',
        'bGUiOiJ2MTctcGxhaW4uZmx6aXAiLCJkZWNvZGVkSW5kZXgiOjcyMDksIm9yZGluYWwiOjcsInJlcHJlc2VudGF0aW9uIjoicGxh',
        'aW4iLCJzaGEyNTYiOiI1MTkxOTRiMTdjMDZmMDczZjg1MmQ1YWYxODk2NDQwZjBmOGFkYTc0MTBlYjU5ODE4MGNiNzU5YmRjYzBk',
        'NzcxIiwic3RvcmVkSW5kZXgiOjg3NywidmVyc2lvbiI6MTd9LCJ3aXJlIjoie1wic2NoZW1hX3ZlcnNpb25cIjoxLFwiZm9ybWF0',
        'XCI6XCJmbHppcFwiLFwid2lyZV92ZXJzaW9uXCI6MTcsXCJibG9ja19tZXRob2RzXCI6W3tcImlkXCI6MCxcImJsb2Nrc1wiOjk2',
        'fV0sXCJkZWNvZGVkX2luZGV4X2J5dGVzXCI6NzIwOSxcInN0b3JlZF9pbmRleF9ieXRlc1wiOjg3NyxcImluZGV4X3JlcHJlc2Vu',
        'dGF0aW9uXCI6XCJwbGFpblwiLFwibWV0YWRhdGFcIjpcInZhbGlkYXRlZFwiLFwicGF5bG9hZFwiOlwidW5jaGVja2VkXCIsXCJl',
        'bnRyaWVzXCI6OTgsXCJhcmNoaXZlX2J5dGVzXCI6MjYxOSxcImRlY2xhcmVkX291dHB1dF9ieXRlc1wiOjE3MTgsXCJjaGVja2Vk',
        'X21lbWJlcl9wYXlsb2Fkc1wiOjAsXCJjb21wcmVzc2lvbl9zdHJlYW1fdmFsaWRhdGVkXCI6ZmFsc2UsXCJzb3VyY2Vfc2hhMjU2',
        'XCI6XCI1MTkxOTRiMTdjMDZmMDczZjg1MmQ1YWYxODk2NDQwZjBmOGFkYTc0MTBlYjU5ODE4MGNiNzU5YmRjYzBkNzcxXCIsXCJk',
        'ZXN0aW5hdGlvblwiOm51bGwsXCJtZW1iZXJzXCI6W3tcImtpbmRcIjpcImRpcmVjdG9yeVwiLFwicGF0aFwiOlwiZm9sZGVyXCIs',
        'XCJzaXplXCI6MCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRl',
        'ci9lbXB0eS50eHRcIixcInNpemVcIjowLFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDAuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwMS5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAyLmJpblwiLFwi',
        'c2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wMDMuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwNC5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDA1LmJpblwiLFwic2l6ZVwiOjE3LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDYuYmlu',
        'XCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJm',
        'b2xkZXIvbWVtYmVyLTAwNy5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpc',
        'ImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDA4LmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVz',
        'XCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDkuYmluXCIsXCJzaXplXCI6MTcs',
        'XCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAx',
        'MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhc',
        'IjpcImZvbGRlci9tZW1iZXItMDExLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2lu',
        'ZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMTIuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9z',
        'dGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxMy5iaW5cIixcInNpemVc',
        'IjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1i',
        'ZXItMDE0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMTUuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxNi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDE3LmJpblwiLFwi',
        'c2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wMTguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxOS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDIwLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjEuYmlu',
        'XCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJm',
        'b2xkZXIvbWVtYmVyLTAyMi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpc',
        'ImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDIzLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVz',
        'XCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjQuYmluXCIsXCJzaXplXCI6MTgs',
        'XCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAy',
        'NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhc',
        'IjpcImZvbGRlci9tZW1iZXItMDI2LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2lu',
        'ZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjcuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9z',
        'dGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAyOC5iaW5cIixcInNpemVc',
        'IjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1i',
        'ZXItMDI5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzAuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzMS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDMyLmJpblwiLFwi',
        'c2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wMzMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzNC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDM1LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzYuYmlu',
        'XCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJm',
        'b2xkZXIvbWVtYmVyLTAzNy5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpc',
        'ImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDM4LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVz',
        'XCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzkuYmluXCIsXCJzaXplXCI6MTgs',
        'XCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0',
        'MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhc',
        'IjpcImZvbGRlci9tZW1iZXItMDQxLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2lu',
        'ZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNDIuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9z',
        'dGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0My5iaW5cIixcInNpemVc',
        'IjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1i',
        'ZXItMDQ0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNDUuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0Ni5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQ3LmJpblwiLFwi',
        'c2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wNDguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0OS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDUwLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTEuYmlu',
        'XCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJm',
        'b2xkZXIvbWVtYmVyLTA1Mi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpc',
        'ImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDUzLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVz',
        'XCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTQuYmluXCIsXCJzaXplXCI6MTgs',
        'XCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1',
        'NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhc',
        'IjpcImZvbGRlci9tZW1iZXItMDU2LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2lu',
        'ZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTcuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9z',
        'dGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1OC5iaW5cIixcInNpemVc',
        'IjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1i',
        'ZXItMDU5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjAuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2MS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDYyLmJpblwiLFwi',
        'c2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wNjMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2NC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDY1LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjYuYmlu',
        'XCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJm',
        'b2xkZXIvbWVtYmVyLTA2Ny5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpc',
        'ImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDY4LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVz',
        'XCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjkuYmluXCIsXCJzaXplXCI6MTgs',
        'XCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3',
        'MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhc',
        'IjpcImZvbGRlci9tZW1iZXItMDcxLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2lu',
        'ZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNzIuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9z',
        'dGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3My5iaW5cIixcInNpemVc',
        'IjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1i',
        'ZXItMDc0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNzUuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3Ni5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDc3LmJpblwiLFwi',
        'c2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wNzguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3OS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDgwLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODEuYmlu',
        'XCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJm',
        'b2xkZXIvbWVtYmVyLTA4Mi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpc',
        'ImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDgzLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVz',
        'XCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODQuYmluXCIsXCJzaXplXCI6MTgs',
        'XCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4',
        'NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhc',
        'IjpcImZvbGRlci9tZW1iZXItMDg2LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2lu',
        'ZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODcuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9z',
        'dGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4OC5iaW5cIixcInNpemVc',
        'IjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1i',
        'ZXItMDg5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwi',
        'cGF0aFwiOlwiZm9sZGVyL21lbWJlci0wOTAuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7',
        'XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA5MS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0',
        'aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDkyLmJpblwiLFwi',
        'c2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L21lbWJlci0wOTMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxl',
        'XCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA5NC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51',
        'bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDk1LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVz',
        'dGluYXRpb25fc3RhdHVzXCI6bnVsbH1dfVxuIiwid2lyZVBpbnMiOnsiY3JsZiI6Wzg1ODMsIjFmYWE2YTlhMmNkODBlZWFiYmJj',
        'ZWE1NGQxZDAyZTQ2MzU2MDU5NTgzMTRhZDhjYTRmNjE0MDM0NTMyNWZkMmMiLCJlYWMwZDc3MGUzYmMyZGZlZTU3YjljZDRkMjM5',
        'MDU1ZWM3NDQ3YzA5IiwiMDIyZTUxY2UyZDQ1NzBhZTMyOTZlNjI1NTkzNWMzOTY1ZDNiMjZkZmUxYjc1NTVkNWZjNGZkY2JkYjU3',
        'OTIwYyJdLCJsZiI6Wzg1ODIsImRiMzc5MjcyNDM2MTAwZGM5ZDkzYWJkMmFmZDQ1YTkwMzEzNWYyZDFlMDFmZDA2OWM0ZDc1ODZk',
        'NDViMmNlNjQiLCJiOTkzMzU1OGM4ZjY0NDY3ODNiMjY4NTkyOTllYWE2Y2I4NmFhMzEwIiwiMjc1ODg2MTUzNTgyNzBlYTJjZDhh',
        'MjJlMmRlNTBiNTIxMjVlMTlkZDZhMjdmNDhkOGMwZjBiZmNmNTQ2NDA0ZiJdfX0seyJleHBlY3QiOiJBQ0NFUFQiLCJmYW1pbHki',
        'OiJWRVJJRlkiLCJpZCI6IlZFUklGWTA4IiwibWV0YSI6eyJhcmNoaXZlQnl0ZXMiOjI2MTksImFyY2hpdmVSb2xlIjoidjE3LXBs',
        'YWluLmZsemlwIiwib3JkaW5hbCI6OCwic2hhMjU2IjoiNTE5MTk0YjE3YzA2ZjA3M2Y4NTJkNWFmMTg5NjQ0MGYwZjhhZGE3NDEw',
        'ZWI1OTgxODBjYjc1OWJkY2MwZDc3MSIsInZlcnNpb24iOjE3fSwid2lyZSI6IntcInNjaGVtYV92ZXJzaW9uXCI6MSxcImZvcm1h',
        'dFwiOlwiZmx6aXBcIixcInJlYWRiYWNrXCI6XCJjb21wbGV0ZVwiLFwiZW50cmllc1wiOjk4LFwiYXJjaGl2ZV9ieXRlc1wiOjI2',
        'MTksXCJkZWNvZGVkX2J5dGVzXCI6MTcxOCxcImdwdV91c2VkXCI6ZmFsc2UsXCJzb3VyY2Vfc2hhMjU2XCI6XCI1MTkxOTRiMTdj',
        'MDZmMDczZjg1MmQ1YWYxODk2NDQwZjBmOGFkYTc0MTBlYjU5ODE4MGNiNzU5YmRjYzBkNzcxXCIsXCJzb3VyY2Vfc2hhMjU2X21h',
        'dGNoXCI6dHJ1ZSxcImRlZmVuZGVyX3NjYW5cIjpudWxsfVxuIiwid2lyZVBpbnMiOnsiY3JsZiI6WzI2NCwiODc5NmRhNDcwMWJl',
        'ODc5NDY4YTg5ZmY1OTQ4MmM5ZjNkZGU3ZTcyN2ZiN2RlYjk0NmU3OTQ1N2Y2ZWFiYjgyNCIsIjBkYjVjN2ViM2MxOTEwYTlkNWY0',
        'NjdjYmViYzczMWMwMjljNDcwYTMiLCJiNjljODMxMjhiNDJiYjhhZDliZjlkNjFjNGExNWU4MWQyMzI4MjE2ZWU1NzhmZjk3YThj',
        'ZGYxNTZiOWUxZDgyIl0sImxmIjpbMjYzLCI0MWNlNjJiNDdlYmJiNjk0ZTZhNzVjODRhZmMyZWYxNDU2ODRlMDNiODZlMjMzNTRk',
        'OThmYjU1YWQ4MzA1YjkxIiwiZDNhY2EwNWQ4MGE0NWE3MDZjMDUwYWUzNjNlZjAwNjZjMGQ1ODJhYiIsIjBiMzU1ZDJiZmVhYjE2',
        'ZjYxOTY1MzE2Y2UyMGQwNjM5YmNlMzM3NzlkZWMzZjRjMjRmYzhjN2QxNjBjZmExMGMiXX19LHsiZXhwZWN0IjoiQUNDRVBUIiwi',
        'ZmFtaWx5IjoiSU5TUEVDVCIsImlkIjoiSU5TUEVDVDE0IiwibWV0YSI6eyJhcmNoaXZlQnl0ZXMiOjIzMjksImFyY2hpdmVSb2xl',
        'IjoidjE3LWxhbmVzLmZsemlwIiwiZGVjb2RlZEluZGV4Ijo3MjA5LCJvcmRpbmFsIjoxNCwicmVwcmVzZW50YXRpb24iOiJsYW5l',
        'cyIsInNoYTI1NiI6IjAyODZlNjFjYzg5ODIyOTVlYzY1MzMxMmEyOWI4ZmFlMjdlMzU1MjkxYTYzMWNlZmFhZTJmNDZiYmMxYTc5',
        'ODQiLCJzdG9yZWRJbmRleCI6NTg3LCJ2ZXJzaW9uIjoxN30sIndpcmUiOiJ7XCJzY2hlbWFfdmVyc2lvblwiOjEsXCJmb3JtYXRc',
        'IjpcImZsemlwXCIsXCJ3aXJlX3ZlcnNpb25cIjoxNyxcImJsb2NrX21ldGhvZHNcIjpbe1wiaWRcIjowLFwiYmxvY2tzXCI6OTZ9',
        'XSxcImRlY29kZWRfaW5kZXhfYnl0ZXNcIjo3MjA5LFwic3RvcmVkX2luZGV4X2J5dGVzXCI6NTg3LFwiaW5kZXhfcmVwcmVzZW50',
        'YXRpb25cIjpcImxhbmVzXCIsXCJtZXRhZGF0YVwiOlwidmFsaWRhdGVkXCIsXCJwYXlsb2FkXCI6XCJ1bmNoZWNrZWRcIixcImVu',
        'dHJpZXNcIjo5OCxcImFyY2hpdmVfYnl0ZXNcIjoyMzI5LFwiZGVjbGFyZWRfb3V0cHV0X2J5dGVzXCI6MTcxOCxcImNoZWNrZWRf',
        'bWVtYmVyX3BheWxvYWRzXCI6MCxcImNvbXByZXNzaW9uX3N0cmVhbV92YWxpZGF0ZWRcIjpmYWxzZSxcInNvdXJjZV9zaGEyNTZc',
        'IjpcIjAyODZlNjFjYzg5ODIyOTVlYzY1MzMxMmEyOWI4ZmFlMjdlMzU1MjkxYTYzMWNlZmFhZTJmNDZiYmMxYTc5ODRcIixcImRl',
        'c3RpbmF0aW9uXCI6bnVsbCxcIm1lbWJlcnNcIjpbe1wia2luZFwiOlwiZGlyZWN0b3J5XCIsXCJwYXRoXCI6XCJmb2xkZXJcIixc',
        'InNpemVcIjowLFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVy',
        'L2VtcHR5LnR4dFwiLFwic2l6ZVwiOjAsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwMC5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDAxLmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDIuYmluXCIsXCJz',
        'aXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTAwMy5iaW5cIixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDA0LmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDUuYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwNi5iaW5c',
        'IixcInNpemVcIjoxNyxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZv',
        'bGRlci9tZW1iZXItMDA3LmJpblwiLFwic2l6ZVwiOjE3LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMDguYmluXCIsXCJzaXplXCI6MTcsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAwOS5iaW5cIixcInNpemVcIjoxNyxc',
        'ImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDEw',
        'LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL21lbWJlci0wMTEuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5k',
        'XCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxMi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0',
        'YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDEzLmJpblwiLFwic2l6ZVwi',
        'OjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJl',
        'ci0wMTQuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAxNS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDE2LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMTcuYmluXCIsXCJz',
        'aXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTAxOC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDE5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjAuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAyMS5iaW5c',
        'IixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZv',
        'bGRlci9tZW1iZXItMDIyLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMjMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAyNC5iaW5cIixcInNpemVcIjoxOCxc',
        'ImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDI1',
        'LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL21lbWJlci0wMjYuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5k',
        'XCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAyNy5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0',
        'YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDI4LmJpblwiLFwic2l6ZVwi',
        'OjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJl',
        'ci0wMjkuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzMC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDMxLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzIuYmluXCIsXCJz',
        'aXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTAzMy5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDM0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzUuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzNi5iaW5c',
        'IixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZv',
        'bGRlci9tZW1iZXItMDM3LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wMzguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTAzOS5iaW5cIixcInNpemVcIjoxOCxc',
        'ImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQw',
        'LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL21lbWJlci0wNDEuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5k',
        'XCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0Mi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0',
        'YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQzLmJpblwiLFwic2l6ZVwi',
        'OjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJl',
        'ci0wNDQuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA0NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQ2LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNDcuYmluXCIsXCJz',
        'aXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTA0OC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDQ5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTAuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1MS5iaW5c',
        'IixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZv',
        'bGRlci9tZW1iZXItMDUyLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNTMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1NC5iaW5cIixcInNpemVcIjoxOCxc',
        'ImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDU1',
        'LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL21lbWJlci0wNTYuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5k',
        'XCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA1Ny5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0',
        'YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDU4LmJpblwiLFwic2l6ZVwi',
        'OjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJl',
        'ci0wNTkuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDYxLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjIuYmluXCIsXCJz',
        'aXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTA2My5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDY0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjUuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2Ni5iaW5c',
        'IixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZv',
        'bGRlci9tZW1iZXItMDY3LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNjguYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA2OS5iaW5cIixcInNpemVcIjoxOCxc',
        'ImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDcw',
        'LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL21lbWJlci0wNzEuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5k',
        'XCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3Mi5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0',
        'YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDczLmJpblwiLFwic2l6ZVwi',
        'OjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJl',
        'ci0wNzQuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA3NS5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDc2LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wNzcuYmluXCIsXCJz',
        'aXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTA3OC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDc5LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODAuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4MS5iaW5c',
        'IixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZv',
        'bGRlci9tZW1iZXItMDgyLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwi',
        'ZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wODMuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNc',
        'IjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4NC5iaW5cIixcInNpemVcIjoxOCxc',
        'ImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDg1',
        'LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwi',
        'OlwiZm9sZGVyL21lbWJlci0wODYuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5k',
        'XCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA4Ny5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0',
        'YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDg4LmJpblwiLFwic2l6ZVwi',
        'OjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJl',
        'ci0wODkuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJw',
        'YXRoXCI6XCJmb2xkZXIvbWVtYmVyLTA5MC5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtc',
        'ImtpbmRcIjpcImZpbGVcIixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDkxLmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRp',
        'b25fc3RhdHVzXCI6bnVsbH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wOTIuYmluXCIsXCJz',
        'aXplXCI6MTgsXCJkZXN0aW5hdGlvbl9zdGF0dXNcIjpudWxsfSx7XCJraW5kXCI6XCJmaWxlXCIsXCJwYXRoXCI6XCJmb2xkZXIv',
        'bWVtYmVyLTA5My5iaW5cIixcInNpemVcIjoxOCxcImRlc3RpbmF0aW9uX3N0YXR1c1wiOm51bGx9LHtcImtpbmRcIjpcImZpbGVc',
        'IixcInBhdGhcIjpcImZvbGRlci9tZW1iZXItMDk0LmJpblwiLFwic2l6ZVwiOjE4LFwiZGVzdGluYXRpb25fc3RhdHVzXCI6bnVs',
        'bH0se1wia2luZFwiOlwiZmlsZVwiLFwicGF0aFwiOlwiZm9sZGVyL21lbWJlci0wOTUuYmluXCIsXCJzaXplXCI6MTgsXCJkZXN0',
        'aW5hdGlvbl9zdGF0dXNcIjpudWxsfV19XG4iLCJ3aXJlUGlucyI6eyJjcmxmIjpbODU4MywiNTgwNzdlMzU3OTU2OTJlMTU1OWUx',
        'M2ZlNDFjY2JmYjY1YzJlNzIxMDQ2YWYyY2JmNjA4YmI2YzY3NTdjMTkwMyIsIjI4ZDg2OWIxYTkyNDNjOWI4OGZlY2JkNTUwMzUx',
        'NTJlMDFhMjBkODQiLCJlZjZkYTFhNzU1ZTI2NjBjOTYyMWU4ZDc2Y2FiZDhhYTE1ZDJmMmRjODUwMzlhNDkwZDFhYTI2MDA4Njdl',
        'ZjAyIl0sImxmIjpbODU4MiwiN2VjMGQxMGY1YWRjZTI2ZDVhMGQyNWQ1YTYxNGIyMGM3MjZlNGZhYzI1MWFmNWI0N2ZlMGVhYTk2',
        'OTczYTI4YiIsIjViYmI1NThjNDAyZDNmNjY3ODk2NDJjZjQxNzk2NTRkYThjNGQ4NjUiLCIwNGI1MjQyMGFmZDI0MTdjNDc4Yjlj',
        'ZTI4YjcxZDUzNGYzYTI5OTMwZjRiNzFlNDMzNDM0Yjc4ZjM5MDRiNTExIl19fSx7ImV4cGVjdCI6IkFDQ0VQVCIsImZhbWlseSI6',
        'IlZFUklGWSIsImlkIjoiVkVSSUZZMTUiLCJtZXRhIjp7ImFyY2hpdmVCeXRlcyI6MjMyOSwiYXJjaGl2ZVJvbGUiOiJ2MTctbGFu',
        'ZXMuZmx6aXAiLCJvcmRpbmFsIjoxNSwic2hhMjU2IjoiMDI4NmU2MWNjODk4MjI5NWVjNjUzMzEyYTI5YjhmYWUyN2UzNTUyOTFh',
        'NjMxY2VmYWFlMmY0NmJiYzFhNzk4NCIsInZlcnNpb24iOjE3fSwid2lyZSI6IntcInNjaGVtYV92ZXJzaW9uXCI6MSxcImZvcm1h',
        'dFwiOlwiZmx6aXBcIixcInJlYWRiYWNrXCI6XCJjb21wbGV0ZVwiLFwiZW50cmllc1wiOjk4LFwiYXJjaGl2ZV9ieXRlc1wiOjIz',
        'MjksXCJkZWNvZGVkX2J5dGVzXCI6MTcxOCxcImdwdV91c2VkXCI6ZmFsc2UsXCJzb3VyY2Vfc2hhMjU2XCI6XCIwMjg2ZTYxY2M4',
        'OTgyMjk1ZWM2NTMzMTJhMjliOGZhZTI3ZTM1NTI5MWE2MzFjZWZhYWUyZjQ2YmJjMWE3OTg0XCIsXCJzb3VyY2Vfc2hhMjU2X21h',
        'dGNoXCI6dHJ1ZSxcImRlZmVuZGVyX3NjYW5cIjpudWxsfVxuIiwid2lyZVBpbnMiOnsiY3JsZiI6WzI2NCwiMmY1ODJhYTE1ZDUz',
        'MTQ4ZmQ4ZmMxNTc1ZmQ5ZDk5ZGFjNWIzNDlhN2RlODdiOGJhYmI0MWUyODliNDdhMmRiOSIsIjJiMWY4NjYyM2UwYjE2MTNjYjZk',
        'ZjY1MGVlZmYxYmZjODc1NDkxYmMiLCIzZWU2NWU5MDg1ODU0MGIxYjdiODQ3MTc4NDM4MGJmZjhmZTNlODBhYzBhODBhY2Y0ZWM0',
        'YmU4NmMxNmIzNzZjIl0sImxmIjpbMjYzLCI3OGIxYjU0MGEwMzg2OGQ5M2IxZjliYThmM2FlNzAzM2ZmODA2YWQwODM5Njc2ZGZl',
        'NTAzODE3NzJkMzliMDY3IiwiOTIxODRkN2Y1MGNkODJmZWJhZjAxMDg2MmU2NDcyYTQxMWY1NTk4OSIsImFlYmQ2NmM0ZjllM2Iz',
        'ZjUyZDQ3ZWFjYTU3ZjNmYjM4N2M1YWE4NTRhNzUwMGE4ZTEyZjBiMTU2YzliNDBiM2EiXX19LHsiZXhwZWN0IjoiQUNDRVBUIiwi',
        'ZmFtaWx5IjoiU1RBR0UiLCJpZCI6IlNUQUdFIiwibWV0YSI6eyJyZWNlaXB0U0hBIjoiYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYSIsInJvb3RMZXhlbWVzIjpbIjQyIiwiMzQwMjgyMzY2OTIw',
        'OTM4NDYzNDYzMzc0NjA3NDMxNzY4MjExNDU1IiwiMTc5ODYzMDE1NjM1NTI4MDE5MSJdfSwid2lyZSI6IntcImFyY2hpdmVCeXRl',
        'c1wiOjk1MDQ1LFwiYXJjaGl2ZUNvdW50XCI6MzEsXCJvd25lclwiOntcImRpcmVjdG9yaWVzQ3JlYXRlZFwiOjMsXCJyZWFkc0Ns',
        'b3NlZFwiOjM0LFwic2NhbnNDbG9zZWRcIjozLFwid3JpdGVzQ2xvc2VkXCI6MzJ9LFwicmVjZWlwdFwiOlsxMjM0NSxcImFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFcIl0sXCJyb290XCI6WzQy',
        'LDM0MDI4MjM2NjkyMDkzODQ2MzQ2MzM3NDYwNzQzMTc2ODIxMTQ1NSwxNzk4NjMwMTU2MzU1MjgwMTkxXSxcInNvdXJjZVwiOntc',
        'ImJ5dGVzXCI6NTA4NjIsXCJzaGEyNTZcIjpcIjM4MjkzNDFmZDkyOTI0Y2JhYjIxNGU5NWZiNDQ0NGMyMWM4MDhjYzI3NzZjNmU1',
        'OGVlNjE0NGZmY2UxYmMyMTdcIn0sXCJzdGF0ZVwiOlwiWklQX0NPTVBBQ1QxN19IT1NURURfU1RBR0VfUkVBRFlcIn1cbiIsIndp',
        'cmVQaW5zIjp7ImNybGYiOls0MjcsIjBjODMxYjYxYTM5M2YzNzc3ZmYxZDI0MmMwNmI0NjExOGE2ZDY2YzZiNzU1YmFiMzUwOTky',
        'ODI0MTYyM2E2ZTciLCI4YzhhYWRlNzQ2MzgzNTZlNDc3ZWU1ZWM4ZWJiNzcwNTIyMGU3YjM1IiwiNWQ5MGE5ZTdkNmU5MjNhZDk0',
        'OWY2NjQwODQwNGRiZDI3ZjVlOWIzNmRlNzY5OTM5ZGU1M2YxOGU4ZjI4ODY2YiJdLCJsZiI6WzQyNiwiZDlkODg2NjE1MTFhYTIw',
        'ODg1NTVkODgxZjZhMDljZDk0ZjkwNzE3ZjE0Y2NiMzYzNmIyNGI0OWQzOGE3YmQyOSIsImQ1YjE1YTUzNjUyZmY5NjYyNzlhMDNh',
        'ZDEzMDI1OTZlZGUwYTliMTMiLCJjYjYyMDY1MmYwYTQzMTUzMjllNTFjNjgwODRlYjFkMTM5ZGQ0NWY3MGI4NGRhY2QxNmM2MjNl',
        'M2I0NGE3ZDc0Il19fSx7ImV4cGVjdCI6IkFDQ0VQVCIsImZhbWlseSI6IkZJTkFMIiwiaWQiOiJGSU5BTCIsIm1ldGEiOnsicmVj',
        'ZWlwdFNIQSI6ImFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWEi',
        'LCJyb290TGV4ZW1lcyI6WyI0MiIsIjM0MDI4MjM2NjkyMDkzODQ2MzQ2MzM3NDYwNzQzMTc2ODIxMTQ1NSIsIjE3OTg2MzAxNTYz',
        'NTUyODAxOTEiXX0sIndpcmUiOiJ7XCJhcmNoaXZlQnl0ZXNcIjo5NTA0NSxcImFyY2hpdmVDb3VudFwiOjMxLFwib3duZXJcIjp7',
        'XCJkaXJlY3Rvcmllc0NyZWF0ZWRcIjowLFwicmVhZHNDbG9zZWRcIjozMzksXCJzY2Fuc0Nsb3NlZFwiOjM3LFwid3JpdGVzQ2xv',
        'c2VkXCI6MH0sXCJyZWNlaXB0U0hBXCI6XCJhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFh',
        'YWFhYWFhYWFhYWFhYWFhXCIsXCJyZWZ1c2VkVGFyZ2V0c0Fic2VudFwiOjMwLFwicmVzdG9yZWRCeXRlc1wiOjUzNDksXCJyZXN0',
        'b3JlZEZpbGVzXCI6MzA1LFwicm9vdFwiOls0MiwzNDAyODIzNjY5MjA5Mzg0NjM0NjMzNzQ2MDc0MzE3NjgyMTE0NTUsMTc5ODYz',
        'MDE1NjM1NTI4MDE5MV0sXCJzb3VyY2VcIjp7XCJieXRlc1wiOjUwODYyLFwic2hhMjU2XCI6XCIzODI5MzQxZmQ5MjkyNGNiYWIy',
        'MTRlOTVmYjQ0NDRjMjFjODA4Y2MyNzc2YzZlNThlZTYxNDRmZmNlMWJjMjE3XCJ9LFwic3RhdGVcIjpcIlpJUF9DT01QQUNUMTdf',
        'SE9TVEVEX0ZJTkFMX1JFQURZXCIsXCJzdWNjZXNzVGFyZ2V0c1wiOjE3fVxuIiwid2lyZVBpbnMiOnsiY3JsZiI6WzUxMCwiN2U3',
        'YTZlZjE0MTVjOGMwZWRhZDcyYjU5YTE0MDVkYzdiM2ZmYTk1YTY0OTYyZTEyNzk5ZTRkNDhlNWU0NzQ5MCIsIjYyYzNmYTg4NWUx',
        'OWEyMzMzMjE5ZmE1YjIwZDk4YzA0ODcwMzZhYWIiLCIzNzIzZDhmZWMzYTJmM2I4ODMwYjIzMjEyN2Y5MTJjMzMxYTcyMmQyMDJk',
        'ODk2M2JiNWY5ZmQzN2Q3NDY3OTcyIl0sImxmIjpbNTA5LCI1MjNkZTMxMTE0NjY4N2FhMGE1OTg0ZDg0NDQ4YzBlZTRlMmY1MmFl',
        'Mzg0OTlmZDI2OTAxZjYzMTc4N2I2MzdhIiwiYzlkYjI3MGQ3MjI0MGVkNGYzYTczMmJjMjZjMDlkNWI3Yjc4N2NjNCIsImNkZDZj',
        'MmRkZGY3MmEwMmM0MmJkYmVmMDhkZDYxYjY2MDIzY2Y4NGFhNTk3Y2JkYmQzYjYxNzg3MGY0YzAxYjAiXX19XSwicmVmdXNhbE5l',
        'Z2F0aXZlIjpbeyJiYXNlIjoiUjIxIiwiZXhwZWN0IjoiUkVGVVNBTF9FWElUIiwia2luZCI6InJjIiwidmFsdWUiOjB9LHsiYmFz',
        'ZSI6IlIyMSIsImV4cGVjdCI6IlJFRlVTQUxfRVhJVCIsImtpbmQiOiJyYyIsInZhbHVlIjo3OX0seyJiYXNlIjoiUjIxIiwiZXhw',
        'ZWN0IjoiUkVGVVNBTF9TVERPVVQiLCJraW5kIjoic3Rkb3V0IiwidmFsdWUiOiJ4In0seyJiYXNlIjoiUjIxIiwiZXhwZWN0Ijoi',
        'UkVGVVNBTF9GUkFNRSIsImtpbmQiOiJzdGRlcnJfYXBwZW5kIiwidmFsdWUiOiJleHRyYVxuIn0seyJiYXNlIjoiUjIxIiwiZXhw',
        'ZWN0IjoiUkVGVVNBTF9SRUFTT04iLCJraW5kIjoic3RkZXJyX3JlcGxhY2UiLCJ2YWx1ZSI6ImVycm9yOiBub3QgdGhlIGZpcnN0',
        'IHJlYXNvblxuIn0seyJiYXNlIjoiUjIxIiwiZXhwZWN0IjoiUkVGVVNBTF9GUkFNRSIsImtpbmQiOiJzdGRlcnJfcmVtb3ZlX2xm',
        'IiwidmFsdWUiOm51bGx9LHsiYmFzZSI6IlIyMSIsImV4cGVjdCI6IlJFRlVTQUxfRlJBTUUiLCJraW5kIjoic3RkZXJyX2FwcGVu',
        'ZCIsInZhbHVlIjoiXHUwMDAwIn1dLCJyZWZ1c2FscyI6W3siYXJjaGl2ZVJvbGUiOiJ2MTctcGxhaW4uZmx6aXAiLCJleHBlY3Qi',
        'OiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlIyMSIsIm5v',
        'VW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjoyMSwic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmVfbWVtYmVy',
        'X3NlbGVjdGlvbi5ocHAiLCJzb3VyY2VTSEFBY3R1YWwiOiI1MTkxOTRiMTdjMDZmMDczZjg1MmQ1YWYxODk2NDQwZjBmOGFkYTc0',
        'MTBlYjU5ODE4MGNiNzU5YmRjYzBkNzcxIiwic3RkZXJyTEYiOiJlcnJvcjogYXJjaGl2ZSBtZW1iZXIgaXMgYSBkaXJlY3Rvcnk6',
        'IGZvbGRlclxuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzQ2LCJhNTJlYTFhNTYzZmNlNmNlY2QwNjk0MTU3YWVh',
        'YTQ4NmJiYTE2Y2Y0ODljYjgyNjZmM2MxNjQ5M2YxYmQ4OWYzIiwiMDhkNTFlOWI1ZTRjYTkyOWEyZDZjNWVmZWNlMWFhN2ZkMjI3',
        'OGE2YyIsImMyNDkyZDdiZmFkNzczYWVlYTczZGY5ODIxNTQyNWE3MWY0NGMwZWIyZDYyZTVkOGZhNWZiMWZkNjc4NjFkZGYiXSwi',
        'bGYiOls0NSwiZTU5NTA3ODE2YjJkNDk1NzZiMzg5YTJmNTNhZDdhODg4OTMzN2RiYjBhZGFkM2RmMGE1ZDFjYjBiYzljYTc5ZCIs',
        'ImU0OGU0ZDIyMDkzMGE3OWRlMzcyNTA1OGMxMTNkYjAyY2NhNmQ5ZjMiLCI0NjQ5NjQ1OTc0YTNkN2ExNjc4MjE1YTMwYjFiOTA1',
        'ZTBlNWVmOTk3ZWRkNzNkMDg1ZTcxMDI0MzIwMzliZGMzIl19fSx7ImFyY2hpdmVSb2xlIjoidjE3LXBsYWluLmZsemlwIiwiZXhw',
        'ZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6dHJ1ZSwiaWQiOiJSMjIi',
        'LCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6MjIsInNvdXJjZVJvbGUiOiJzcmMvY29yZS9hcmNoaXZlX21l',
        'bWJlcl9zZWxlY3Rpb24uaHBwIiwic291cmNlU0hBQWN0dWFsIjoiNTE5MTk0YjE3YzA2ZjA3M2Y4NTJkNWFmMTg5NjQ0MGYwZjhh',
        'ZGE3NDEwZWI1OTgxODBjYjc1OWJkY2MwZDc3MSIsInN0ZGVyckxGIjoiZXJyb3I6IGFyY2hpdmUgbWVtYmVyIG5vdCBmb3VuZDog',
        'Zm9sZGVyL25vdC1wcmVzZW50LmJpblxuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzU3LCI5NTIzOGY4NWFhYTQx',
        'MDFkYTJlYjY1YWEwZTM0YTAzZjk0NTc2NjgwMWM0ZDM1ODNlYjE1NGRlMjJjN2MyY2JkIiwiYjc0ODViMjVmYjYxOWNhMjQ0MDEz',
        'MGIyYTY5NTQ2ZjgxYjQyN2U5NCIsIjk5MTQzYTRlNWRmMmIxYWNmMzY3MDdiZDNlM2JjMjBiZWQ5MzdmOWMzZDA2MTAyMjYyOTIz',
        'OWY1MTg0YTk0NTAiXSwibGYiOls1NiwiZWU4MmFkODM1NGVjZTc1ZGVlYzQ1MGJjYzhjODEyNjE0MjA0Yjk2ZjExM2Q4ZTdmMjIx',
        'NGE0MmQ2NTAzMWRhZiIsIjE2OTQ1ZTExYzY3MWRlOTdmNGRiYzM5ZDdjMWU2MTlhM2QwYWU3OWMiLCJkNjNlNTZmNzM4YWMyYTE4',
        'ODBiYTMwYzg0Mjc5MmJlZDdjZDZjZjY3YjJjYWIwMzM1YjlkMTk1YjAxMDA0ZGIzIl19fSx7ImFyY2hpdmVSb2xlIjoidjE3LXBs',
        'YWluLmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6',
        'dHJ1ZSwiaWQiOiJSMjMiLCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6MjMsInNvdXJjZVJvbGUiOiJzcmMv',
        'Y29yZS9hcmNoaXZlX21lbWJlcl9zZWxlY3Rpb24uaHBwIiwic291cmNlU0hBQWN0dWFsIjoiNTE5MTk0YjE3YzA2ZjA3M2Y4NTJk',
        'NWFmMTg5NjQ0MGYwZjhhZGE3NDEwZWI1OTgxODBjYjc1OWJkY2MwZDc3MSIsInN0ZGVyckxGIjoiZXJyb3I6IGFyY2hpdmUgbWVt',
        'YmVyIG5vdCBmb3VuZDogZm9sZGVyL01lbWJlci0wNDcuYmluXG4iLCJzdGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbNTYs',
        'IjdlYTUyMzMxNjQzOWJlZTM0YmU4YmQ4NDNhN2EzZTM4NWExOGFlNWIxMjBmYjBmMDJjMGVmYmZjYjQ2NDY2MzIiLCJmMDk1MWZm',
        'MTFjMjE0MmNkZjQxMTRkNjM2ZmE0MjJmZmM0YTRhNDljIiwiNGU5ODU3YjgzMDQ5NmVlYzE1ZDM3OWUyYzAzN2FiNDAxZWMxYzMx',
        'ODFkYWIzNjZhMGMyODY2Yzk4N2ViMDUxMCJdLCJsZiI6WzU1LCJhNjdjOWY1NmViOGI4MTc2MjY5NTA2NWZlMjQ2ODM2MGY3MDQ3',
        'MDIyYzMwMmMyMTRmZTJkMmEyMDNiNjNjMDBlIiwiMDk5ZTA0ZGY5YTEzOTU1NWU3MjkyMzdiYzlkZTVjYWFlMWFmMTE1NiIsIjRm',
        'MTYyODU3MzZmNzE1MDdhZDE1Y2M0ZmNkODhiOGU1OWEyNDFiYWQwZGUyMjQwMzk3NTgwNjcxNmU0MzQzZWQiXX19LHsiYXJjaGl2',
        'ZVJvbGUiOiJ2MTctcGxhaW4tcGF5bG9hZC1vdGhlci5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6MSwi',
        'ZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOmZhbHNlLCJpZCI6IlIyNCIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJv',
        'cmRpbmFsIjoyNCwic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmUuY3BwIiwic291cmNlU0hBQWN0dWFsIjoiMWU2MWRiZmZm',
        'NWRiNzdjZjMyOTcwMjY2YmYyNjVlMjdkYmQ1MTkxNDAyNjczN2IyZjBjMzIwYzA1Mzk2YWFiNyIsInN0ZGVyckxGIjoiZXJyb3I6',
        'IENSQyBtaXNtYXRjaCB3aGlsZSB2ZXJpZnlpbmc6IGZvbGRlci9tZW1iZXItMDAwLmJpblxuIiwic3Rkb3V0IjpbXSwid2lyZVBp',
        'bnMiOnsiY3JsZiI6WzYwLCI3ZDEyOGQ5N2RhNjVjZjNhNjAzNzQyNDUyZTM0Yjk5NzZmMDYyMmY0OWIxY2U0ZGQ5NTc4YmJiM2Nk',
        'NGE1ZTg5IiwiZDU0NGI3NGRmMDE4NGNlZDQ0YzViMGZiNjViMDhjN2Y1NDkwOTA5YyIsImMzOTNlNjdjMGM4M2E5NDA3MjQ2ZWE2',
        'OWNiN2JkMTAwZTA0ZWNlMWQ3NGMwY2VhZjgyOTY2N2JkNjA3MjkwOTciXSwibGYiOls1OSwiOWUxYjRiY2YzZTYxNzAzMGFkNTk0',
        'MDY1MDYwMzAwZTBhYTJjZGU0ZDJmZTZmNDM2MzMyNWFkMTFmZWIwMDRhYyIsIjAwMzNhZTUwNGJlNTNjNjliZDMyOGRiN2UyNmFl',
        'ZTkxN2E1MDcxOWMiLCIwYjAzMmU5MWM1OGFmOTBlMjAwMWY0OWE1MWVlMDE4YjFiMDE2ZTczN2UwM2IwODg2ZGM2M2VjZjM4YzFi',
        'MjNhIl19fSx7ImFyY2hpdmVSb2xlIjoidjE3LXBsYWluLXBheWxvYWQtdGFyZ2V0LmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwi',
        'ZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6ZmFsc2UsImlkIjoiUjI2Iiwibm9VbnRydXN0ZWRS',
        'YXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjI2LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZS5jcHAiLCJzb3VyY2VTSEFB',
        'Y3R1YWwiOiJiNDdmNTdiMmMxYThlMDkyY2I2OTA0YzMzOTY0ODk5ODllMGI2N2E4MzlhZmZkNzY3OThhMDEyZDIyYjg4N2M1Iiwi',
        'c3RkZXJyTEYiOiJlcnJvcjogQ1JDIG1pc21hdGNoIHdoaWxlIHZlcmlmeWluZzogZm9sZGVyL21lbWJlci0wNDcuYmluXG4iLCJz',
        'dGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbNjAsImIzNTBkMGM2ZTNjYTc3MTVkODE1NGFlM2VhMmE1Zjc4YzZkYmEwM2I5',
        'ODc5ZWRlN2Y0ZTQ0OGU2YWUxNWUzMTQiLCJmZmQ2MzBmYzM2YmQ3MmM1MGIwZjdlNjMzN2Y1YjljYzAyMmYwODI0IiwiNTAyZGQw',
        'MjRmNmU2M2Q1OTA4ZmM1MDQ3ODEzYTc0ZmZiYmUyOWU3NDgwYjMwODFiODk4MTRmZDFkNGFiYjJjOSJdLCJsZiI6WzU5LCI0Zjgz',
        'NjIwNmMwY2JlYzliOGE0MTcxN2M5MmVjNjY4ODEwM2JhMGE2Zjc5YmU2NjY1YmIxNDAzZWM4OTNiNTc5IiwiODJmYzQ5YzFmYzJk',
        'ZmZhMjE0Y2QyMmQxZWNjYWFjODNjNjBjMDBkZSIsImE4YjU2YzUwNjIyMmVhMzVmYjFjOGNjZjMzZTllZDUxMmJkM2FkYTZlNTE1',
        'YzAzMzMxMjAxZDA1ZTU2YTdhNDQiXX19LHsiYXJjaGl2ZVJvbGUiOiJ2MTctcGxhaW4tcGF5bG9hZC10YXJnZXQuZmx6aXAiLCJl',
        'eHBlY3QiOiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlIy',
        'NyIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjoyNywic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmUu',
        'Y3BwIiwic291cmNlU0hBQWN0dWFsIjoiYjQ3ZjU3YjJjMWE4ZTA5MmNiNjkwNGMzMzk2NDg5OTg5ZTBiNjdhODM5YWZmZDc2Nzk4',
        'YTAxMmQyMmI4ODdjNSIsInN0ZGVyckxGIjoiZXJyb3I6IENSQyBtaXNtYXRjaCB3aGlsZSBleHRyYWN0aW5nOiBmb2xkZXIvbWVt',
        'YmVyLTA0Ny5iaW5cbiIsInN0ZG91dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOls2MSwiZTE0MzVhMjJiZmM4NTEwM2Y5ODk0YWQ1',
        'NGQyYThiNTA2NDc2YTkzNThiYjY2ZDBhMmYzMzYxMWY3OWE3NTlmZiIsImNhYzgxOGEwYjIxOTIwMDVkMmM1MmFjNTI5YzczMGRk',
        'N2JiNDNmMzQiLCI2MzBkYjJmZTE1MzVhMDZhOTg1MGNhOTRlOGUwNzFkNmM5MWVjNDJkNTE1ODczNmQ0YjcwYmRlOTczMjk4ZDk0',
        'Il0sImxmIjpbNjAsImJkNzc0NTgzY2E0YjE0ZmMyZjQ0ZWY3MGY1YjRiYWY2NGNmMmFjN2M3NWI1MGJlMmUwMmIxZjkwMTcxNTFl',
        'ZDEiLCJjNTRkYWU5NTI5M2MzMzUxNmE5YWVlODM0NzhhZTYwMGJjZGY4MzdhIiwiM2Q3ZWRmOWQwNDUxZTkzM2ZkMTg1OWU2ZDk1',
        'MzE3ZmI5ZWU0Y2Y5YmM1OTI5NzFlOGRmZTdiZTJkZmY3OTcxYSJdfX0seyJhcmNoaXZlUm9sZSI6InYxNy1sYW5lcy5mbHppcCIs',
        'ImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoi',
        'UjI4Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjI4LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2',
        'ZV9tZW1iZXJfc2VsZWN0aW9uLmhwcCIsInNvdXJjZVNIQUFjdHVhbCI6IjAyODZlNjFjYzg5ODIyOTVlYzY1MzMxMmEyOWI4ZmFl',
        'MjdlMzU1MjkxYTYzMWNlZmFhZTJmNDZiYmMxYTc5ODQiLCJzdGRlcnJMRiI6ImVycm9yOiBhcmNoaXZlIG1lbWJlciBpcyBhIGRp',
        'cmVjdG9yeTogZm9sZGVyXG4iLCJzdGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbNDYsImE1MmVhMWE1NjNmY2U2Y2VjZDA2',
        'OTQxNTdhZWFhNDg2YmJhMTZjZjQ4OWNiODI2NmYzYzE2NDkzZjFiZDg5ZjMiLCIwOGQ1MWU5YjVlNGNhOTI5YTJkNmM1ZWZlY2Ux',
        'YWE3ZmQyMjc4YTZjIiwiYzI0OTJkN2JmYWQ3NzNhZWVhNzNkZjk4MjE1NDI1YTcxZjQ0YzBlYjJkNjJlNWQ4ZmE1ZmIxZmQ2Nzg2',
        'MWRkZiJdLCJsZiI6WzQ1LCJlNTk1MDc4MTZiMmQ0OTU3NmIzODlhMmY1M2FkN2E4ODg5MzM3ZGJiMGFkYWQzZGYwYTVkMWNiMGJj',
        'OWNhNzlkIiwiZTQ4ZTRkMjIwOTMwYTc5ZGUzNzI1MDU4YzExM2RiMDJjY2E2ZDlmMyIsIjQ2NDk2NDU5NzRhM2Q3YTE2NzgyMTVh',
        'MzBiMWI5MDVlMGU1ZWY5OTdlZGQ3M2QwODVlNzEwMjQzMjAzOWJkYzMiXX19LHsiYXJjaGl2ZVJvbGUiOiJ2MTctbGFuZXMuZmx6',
        'aXAiLCJleHBlY3QiOiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJp',
        'ZCI6IlIyOSIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjoyOSwic291cmNlUm9sZSI6InNyYy9jb3JlL2Fy',
        'Y2hpdmVfbWVtYmVyX3NlbGVjdGlvbi5ocHAiLCJzb3VyY2VTSEFBY3R1YWwiOiIwMjg2ZTYxY2M4OTgyMjk1ZWM2NTMzMTJhMjli',
        'OGZhZTI3ZTM1NTI5MWE2MzFjZWZhYWUyZjQ2YmJjMWE3OTg0Iiwic3RkZXJyTEYiOiJlcnJvcjogYXJjaGl2ZSBtZW1iZXIgbm90',
        'IGZvdW5kOiBmb2xkZXIvbm90LXByZXNlbnQuYmluXG4iLCJzdGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbNTcsIjk1MjM4',
        'Zjg1YWFhNDEwMWRhMmViNjVhYTBlMzRhMDNmOTQ1NzY2ODAxYzRkMzU4M2ViMTU0ZGUyMmM3YzJjYmQiLCJiNzQ4NWIyNWZiNjE5',
        'Y2EyNDQwMTMwYjJhNjk1NDZmODFiNDI3ZTk0IiwiOTkxNDNhNGU1ZGYyYjFhY2YzNjcwN2JkM2UzYmMyMGJlZDkzN2Y5YzNkMDYx',
        'MDIyNjI5MjM5ZjUxODRhOTQ1MCJdLCJsZiI6WzU2LCJlZTgyYWQ4MzU0ZWNlNzVkZWVjNDUwYmNjOGM4MTI2MTQyMDRiOTZmMTEz',
        'ZDhlN2YyMjE0YTQyZDY1MDMxZGFmIiwiMTY5NDVlMTFjNjcxZGU5N2Y0ZGJjMzlkN2MxZTYxOWEzZDBhZTc5YyIsImQ2M2U1NmY3',
        'MzhhYzJhMTg4MGJhMzBjODQyNzkyYmVkN2NkNmNmNjdiMmNhYjAzMzViOWQxOTViMDEwMDRkYjMiXX19LHsiYXJjaGl2ZVJvbGUi',
        'OiJ2MTctbGFuZXMuZmx6aXAiLCJleHBlY3QiOiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJl',
        'cXVpcmVkIjp0cnVlLCJpZCI6IlIzMCIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjozMCwic291cmNlUm9s',
        'ZSI6InNyYy9jb3JlL2FyY2hpdmVfbWVtYmVyX3NlbGVjdGlvbi5ocHAiLCJzb3VyY2VTSEFBY3R1YWwiOiIwMjg2ZTYxY2M4OTgy',
        'Mjk1ZWM2NTMzMTJhMjliOGZhZTI3ZTM1NTI5MWE2MzFjZWZhYWUyZjQ2YmJjMWE3OTg0Iiwic3RkZXJyTEYiOiJlcnJvcjogYXJj',
        'aGl2ZSBtZW1iZXIgbm90IGZvdW5kOiBmb2xkZXIvTWVtYmVyLTA0Ny5iaW5cbiIsInN0ZG91dCI6W10sIndpcmVQaW5zIjp7ImNy',
        'bGYiOls1NiwiN2VhNTIzMzE2NDM5YmVlMzRiZThiZDg0M2E3YTNlMzg1YTE4YWU1YjEyMGZiMGYwMmMwZWZiZmNiNDY0NjYzMiIs',
        'ImYwOTUxZmYxMWMyMTQyY2RmNDExNGQ2MzZmYTQyMmZmYzRhNGE0OWMiLCI0ZTk4NTdiODMwNDk2ZWVjMTVkMzc5ZTJjMDM3YWI0',
        'MDFlYzFjMzE4MWRhYjM2NmEwYzI4NjZjOTg3ZWIwNTEwIl0sImxmIjpbNTUsImE2N2M5ZjU2ZWI4YjgxNzYyNjk1MDY1ZmUyNDY4',
        'MzYwZjcwNDcwMjJjMzAyYzIxNGZlMmQyYTIwM2I2M2MwMGUiLCIwOTllMDRkZjlhMTM5NTU1ZTcyOTIzN2JjOWRlNWNhYWUxYWYx',
        'MTU2IiwiNGYxNjI4NTczNmY3MTUwN2FkMTVjYzRmY2Q4OGI4ZTU5YTI0MWJhZDBkZTIyNDAzOTc1ODA2NzE2ZTQzNDNlZCJdfX0s',
        'eyJhcmNoaXZlUm9sZSI6InYxNy1sYW5lcy1wYXlsb2FkLW90aGVyLmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRF',
        'eGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6ZmFsc2UsImlkIjoiUjMxIiwibm9VbnRydXN0ZWRSYXdFeHBvcnQi',
        'OnRydWUsIm9yZGluYWwiOjMxLCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZS5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiIy',
        'ZWQ2ZTNjOWIyZGEwNDIzNjU4YWMzNGZjYWM2ZjkxNDQxY2QxNWJmYzQyMTY2YmUxMDlkMzRlYjViZjUwOTJmIiwic3RkZXJyTEYi',
        'OiJlcnJvcjogQ1JDIG1pc21hdGNoIHdoaWxlIHZlcmlmeWluZzogZm9sZGVyL21lbWJlci0wMDAuYmluXG4iLCJzdGRvdXQiOltd',
        'LCJ3aXJlUGlucyI6eyJjcmxmIjpbNjAsIjdkMTI4ZDk3ZGE2NWNmM2E2MDM3NDI0NTJlMzRiOTk3NmYwNjIyZjQ5YjFjZTRkZDk1',
        'NzhiYmIzY2Q0YTVlODkiLCJkNTQ0Yjc0ZGYwMTg0Y2VkNDRjNWIwZmI2NWIwOGM3ZjU0OTA5MDljIiwiYzM5M2U2N2MwYzgzYTk0',
        'MDcyNDZlYTY5Y2I3YmQxMDBlMDRlY2UxZDc0YzBjZWFmODI5NjY3YmQ2MDcyOTA5NyJdLCJsZiI6WzU5LCI5ZTFiNGJjZjNlNjE3',
        'MDMwYWQ1OTQwNjUwNjAzMDBlMGFhMmNkZTRkMmZlNmY0MzYzMzI1YWQxMWZlYjAwNGFjIiwiMDAzM2FlNTA0YmU1M2M2OWJkMzI4',
        'ZGI3ZTI2YWVlOTE3YTUwNzE5YyIsIjBiMDMyZTkxYzU4YWY5MGUyMDAxZjQ5YTUxZWUwMThiMWIwMTZlNzM3ZTAzYjA4ODZkYzYz',
        'ZWNmMzhjMWIyM2EiXX19LHsiYXJjaGl2ZVJvbGUiOiJ2MTctbGFuZXMtcGF5bG9hZC10YXJnZXQuZmx6aXAiLCJleHBlY3QiOiJB',
        'Q0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjpmYWxzZSwiaWQiOiJSMzMiLCJub1Vu',
        'dHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6MzMsInNvdXJjZVJvbGUiOiJzcmMvY29yZS9hcmNoaXZlLmNwcCIsInNv',
        'dXJjZVNIQUFjdHVhbCI6ImU5ZTI0YjhlYWQ1MzVmNGIyOTdlMDVlNmM1NzFmZTc1ZmE4MTdjNTE2YjJhNzQ1Y2UwYWY3NjJkZjc5',
        'YzVjOTMiLCJzdGRlcnJMRiI6ImVycm9yOiBDUkMgbWlzbWF0Y2ggd2hpbGUgdmVyaWZ5aW5nOiBmb2xkZXIvbWVtYmVyLTA0Ny5i',
        'aW5cbiIsInN0ZG91dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOls2MCwiYjM1MGQwYzZlM2NhNzcxNWQ4MTU0YWUzZWEyYTVmNzhj',
        'NmRiYTAzYjk4NzllZGU3ZjRlNDQ4ZTZhZTE1ZTMxNCIsImZmZDYzMGZjMzZiZDcyYzUwYjBmN2U2MzM3ZjViOWNjMDIyZjA4MjQi',
        'LCI1MDJkZDAyNGY2ZTYzZDU5MDhmYzUwNDc4MTNhNzRmZmJiZTI5ZTc0ODBiMzA4MWI4OTgxNGZkMWQ0YWJiMmM5Il0sImxmIjpb',
        'NTksIjRmODM2MjA2YzBjYmVjOWI4YTQxNzE3YzkyZWM2Njg4MTAzYmEwYTZmNzliZTY2NjViYjE0MDNlYzg5M2I1NzkiLCI4MmZj',
        'NDljMWZjMmRmZmEyMTRjZDIyZDFlY2NhYWM4M2M2MGMwMGRlIiwiYThiNTZjNTA2MjIyZWEzNWZiMWM4Y2NmMzNlOWVkNTEyYmQz',
        'YWRhNmU1MTVjMDMzMzEyMDFkMDVlNTZhN2E0NCJdfX0seyJhcmNoaXZlUm9sZSI6InYxNy1sYW5lcy1wYXlsb2FkLXRhcmdldC5m',
        'bHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUs',
        'ImlkIjoiUjM0Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjM0LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUv',
        'YXJjaGl2ZS5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiJlOWUyNGI4ZWFkNTM1ZjRiMjk3ZTA1ZTZjNTcxZmU3NWZhODE3YzUxNmIy',
        'YTc0NWNlMGFmNzYyZGY3OWM1YzkzIiwic3RkZXJyTEYiOiJlcnJvcjogQ1JDIG1pc21hdGNoIHdoaWxlIGV4dHJhY3Rpbmc6IGZv',
        'bGRlci9tZW1iZXItMDQ3LmJpblxuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzYxLCJlMTQzNWEyMmJmYzg1MTAz',
        'Zjk4OTRhZDU0ZDJhOGI1MDY0NzZhOTM1OGJiNjZkMGEyZjMzNjExZjc5YTc1OWZmIiwiY2FjODE4YTBiMjE5MjAwNWQyYzUyYWM1',
        'MjljNzMwZGQ3YmI0M2YzNCIsIjYzMGRiMmZlMTUzNWEwNmE5ODUwY2E5NGU4ZTA3MWQ2YzkxZWM0MmQ1MTU4NzM2ZDRiNzBiZGU5',
        'NzMyOThkOTQiXSwibGYiOls2MCwiYmQ3NzQ1ODNjYTRiMTRmYzJmNDRlZjcwZjViNGJhZjY0Y2YyYWM3Yzc1YjUwYmUyZTAyYjFm',
        'OTAxNzE1MWVkMSIsImM1NGRhZTk1MjkzYzMzNTE2YTlhZWU4MzQ3OGFlNjAwYmNkZjgzN2EiLCIzZDdlZGY5ZDA0NTFlOTMzZmQx',
        'ODU5ZTZkOTUzMTdmYjllZTRjZjliYzU5Mjk3MWU4ZGZlN2JlMmRmZjc5NzFhIl19fSx7ImFyY2hpdmVSb2xlIjoicGxhaW4tRjAx',
        'LmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6dHJ1',
        'ZSwiaWQiOiJSMzUiLCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6MzUsInNvdXJjZVJvbGUiOiJzcmMvY29y',
        'ZS9hcmNoaXZlLmNwcCIsInNvdXJjZVNIQUFjdHVhbCI6IjAyMzgxYTFhZWRiZmYyN2IwM2JhZDZhNDg2MzU3OTBlZGJmMTRhZmNk',
        'NmRhMGY1ZGZjMGFjYjUwNmZkYTU5ZDQiLCJzdGRlcnJMRiI6ImVycm9yOiBhcmNoaXZlIGZvb3RlciBpcyBtaXNzaW5nXG4iLCJz',
        'dGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbMzQsIjJmZTQ0MDA4ODk4ZDAzZTM3NmVmYjFmYzFmMWU2MmViYTYwZGJkMDU0',
        'YzJjZTRmNGQwNzVkNWIyMjI2ZjBjNDIiLCIzZWJhYTFlNGNmMGUwMjY3MjU3MDc0OTA4NmViNzdiMjIzZTE5MGYwIiwiMmRhZTVm',
        'NmQxYTFjZjllYTNlZDU2M2NlMTFkZWJiNWFhMGFkMmJmYWQ5Mzk3ZGQxMDY0MzBkN2NjYTQ0NTU2MSJdLCJsZiI6WzMzLCIwYmFl',
        'Nzk0NGIyNThlZmQ5Yjg0MGNkZjI5ZDIzZTY1Y2EzY2IyNTY3Y2Q3MzczN2FhZWQ5MTVlYjlmYjAwNGIzIiwiNjAyMTFjNGQwNzVl',
        'MjNkZjc2Zjg0OGZmZWUwYzBjNDQyOTViOWJlNiIsIjgzM2Y0MWE3YzNiYjVlNDA1ZjJkMTMxZDM1YzZjMjBhODZmNmM5ZjY3Y2Yw',
        'ZDM0YWMwYzc2MjgyYmYzMjlmODEiXX19LHsiYXJjaGl2ZVJvbGUiOiJwbGFpbi1GMDIuZmx6aXAiLCJleHBlY3QiOiJBQ0NFUFQi',
        'LCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlIzNiIsIm5vVW50cnVzdGVk',
        'UmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjozNiwic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmUuY3BwIiwic291cmNlU0hB',
        'QWN0dWFsIjoiNTM2YTBmN2I5MTNiOGM3MzIxYTYzMGJhZmNhMTJmZmQxODQzYTQwYzg0ZjZmYmY4ZTM5M2RiNjljZGMzNjc1NiIs',
        'InN0ZGVyckxGIjoiZXJyb3I6IHVuc3VwcG9ydGVkIGFyY2hpdmUgZm9vdGVyIHZlcnNpb25cbiIsInN0ZG91dCI6W10sIndpcmVQ',
        'aW5zIjp7ImNybGYiOls0MywiYzc5YjQ3MTFiNTZjMGExNTA0ODZhZjdkMDg1MDBiZWQxMDJjZWYyOGM5ZjgwYzQzOWEwOTM3OTRj',
        'NDAzOTcyYiIsIjNlMjU5ZWYxZjlkNDRlM2U3Nzg4MjliYzNiZWU0ZTZmOTg3YjA1YjMiLCIxNWVhMDFjODNmZDU4OWE4YTVhMDI3',
        'NWEzZmRkOGQzZDA0Y2U2ZjlkZDMxMGZjYWI4NWNlZWZjM2M2M2UxNTBkIl0sImxmIjpbNDIsImZiNzk1MWVkZmJkZGZlZTAxNzE3',
        'M2EyMGVjMGUwMmVlYzQwNzYxYzQ4ZDViY2FkYjJjZGJhZDZiZmUxMzY1YjkiLCIxM2Y1Mjk3ZjMzYzgwNTgxMDIzZDY2M2NjOGM5',
        'ZWIyYzg1NjUzMmI4IiwiYTI5ZjAxODExZjM1YTNjNmYwZTE4YTI0MzA4YTgzNzQ0YjBmNTI0ZWRlZWRlYzZhNjlhNGIyMWM5MjQ0',
        'M2I4MSJdfX0seyJhcmNoaXZlUm9sZSI6InBsYWluLUYwMy5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6',
        'MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjM3Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUs',
        'Im9yZGluYWwiOjM3LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZS5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiIzODVjM2Fh',
        'YTc3YjJjNWE4ZTZmNGFlYTI2ZWZkNTFlYjk5M2Q4ZWNmNWIyNjUzMTg4M2IwMzUyMjAxMDgxYmVkIiwic3RkZXJyTEYiOiJlcnJv',
        'cjogdW5zdXBwb3J0ZWQgYXJjaGl2ZSBmb290ZXIgdmVyc2lvblxuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzQz',
        'LCJjNzliNDcxMWI1NmMwYTE1MDQ4NmFmN2QwODUwMGJlZDEwMmNlZjI4YzlmODBjNDM5YTA5Mzc5NGM0MDM5NzJiIiwiM2UyNTll',
        'ZjFmOWQ0NGUzZTc3ODgyOWJjM2JlZTRlNmY5ODdiMDViMyIsIjE1ZWEwMWM4M2ZkNTg5YThhNWEwMjc1YTNmZGQ4ZDNkMDRjZTZm',
        'OWRkMzEwZmNhYjg1Y2VlZmMzYzYzZTE1MGQiXSwibGYiOls0MiwiZmI3OTUxZWRmYmRkZmVlMDE3MTczYTIwZWMwZTAyZWVjNDA3',
        'NjFjNDhkNWJjYWRiMmNkYmFkNmJmZTEzNjViOSIsIjEzZjUyOTdmMzNjODA1ODEwMjNkNjYzY2M4YzllYjJjODU2NTMyYjgiLCJh',
        'MjlmMDE4MTFmMzVhM2M2ZjBlMThhMjQzMDhhODM3NDRiMGY1MjRlZGVlZGVjNmE2OWE0YjIxYzkyNDQzYjgxIl19fSx7ImFyY2hp',
        'dmVSb2xlIjoicGxhaW4tRjA0LmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFi',
        'c2VuY2VSZXF1aXJlZCI6dHJ1ZSwiaWQiOiJSMzgiLCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6MzgsInNv',
        'dXJjZVJvbGUiOiJzcmMvY29yZS9hcmNoaXZlLmNwcCIsInNvdXJjZVNIQUFjdHVhbCI6IjdlNDlkYjNlM2EzODljOTRmNDZkMDM0',
        'ZjI4NWYzZWE0YjM1NTc2YjFmZGYzM2UzNzc0YTZkY2E1YjFiNGE0NjUiLCJzdGRlcnJMRiI6ImVycm9yOiBhcmNoaXZlIGluZGV4',
        'IGRvZXMgbm90IGVuZCBhdCBmb290ZXJcbiIsInN0ZG91dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOls0NSwiNTk5MWU5MTJkNzk1',
        'NzM5MDI4NjNjNWM5MjliM2QzNmE4NzQyYzE2MWQ5MTc1NzEwY2FhODk5NTZmYjMzNTQ4MCIsImU0YTVlNzkwOTNiYTkxOWRmMTA3',
        'MTYzYjlmZjI4YjNmMDNmYzdjOWMiLCJmYTk5ZDA2ZTk2NDNjZDQ4OWMwZjc5MzM5MDllODkxMTVmOWJmNWU2ZTExZTk1MzVkNTQz',
        'ZGZjYzIwNWE1MmMyIl0sImxmIjpbNDQsImQ5ZmU1ZDk3ODAxOWM4MTRlYzQ1YWI1ZGVmY2RlOTJmNzA4NWIxMjE1YmUxOWU2YTg4',
        'MDZkZjRmNGFiOWM0MTIiLCJkM2IwYjIzYWI3NjMzM2VmZDQ4MzkwOTYwZGMxNGQ1YzhmNWMxMjY0IiwiNDRiYTk4Mzc3ZTc0ZDk2',
        'NGJjNjMxYTlhZTU3NzA4MWMxNjE1NjA5ZDNmNjhkYTIzZGUxZGUwNmI2ODQwYTMwYSJdfX0seyJhcmNoaXZlUm9sZSI6InBsYWlu',
        'LUYwNS5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQi',
        'OnRydWUsImlkIjoiUjM5Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjM5LCJzb3VyY2VSb2xlIjoic3Jj',
        'L2NvcmUvYXJjaGl2ZS5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiJhZDc0Yzk3YjVhZTEzMjI2OGFlM2Q0MGE1MjU1OGRiNDYxYTky',
        'NmU4YzMxNzE4OTVlNWI3ZmE0YzI1MDlhOGU3Iiwic3RkZXJyTEYiOiJlcnJvcjogYXJjaGl2ZSBpbmRleCBkb2VzIG5vdCBlbmQg',
        'YXQgZm9vdGVyXG4iLCJzdGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbNDUsIjU5OTFlOTEyZDc5NTczOTAyODYzYzVjOTI5',
        'YjNkMzZhODc0MmMxNjFkOTE3NTcxMGNhYTg5OTU2ZmIzMzU0ODAiLCJlNGE1ZTc5MDkzYmE5MTlkZjEwNzE2M2I5ZmYyOGIzZjAz',
        'ZmM3YzljIiwiZmE5OWQwNmU5NjQzY2Q0ODljMGY3OTMzOTA5ZTg5MTE1ZjliZjVlNmUxMWU5NTM1ZDU0M2RmY2MyMDVhNTJjMiJd',
        'LCJsZiI6WzQ0LCJkOWZlNWQ5NzgwMTljODE0ZWM0NWFiNWRlZmNkZTkyZjcwODViMTIxNWJlMTllNmE4ODA2ZGY0ZjRhYjljNDEy',
        'IiwiZDNiMGIyM2FiNzYzMzNlZmQ0ODM5MDk2MGRjMTRkNWM4ZjVjMTI2NCIsIjQ0YmE5ODM3N2U3NGQ5NjRiYzYzMWE5YWU1Nzcw',
        'ODFjMTYxNTYwOWQzZjY4ZGEyM2RlMWRlMDZiNjg0MGEzMGEiXX19LHsiYXJjaGl2ZVJvbGUiOiJwbGFpbi1DMDEuZmx6aXAiLCJl',
        'eHBlY3QiOiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlI0',
        'MCIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjo0MCwic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmVf',
        'aW5kZXhfY29kZWMuY3BwIiwic291cmNlU0hBQWN0dWFsIjoiNDIxMGRiYWZiNzk3OTIyMjE5NjA5Y2IzOTZjMmYyMjBjZDhjNTNk',
        'ZmQ3NjJkZDViYzFlY2I2MDZhNGE3ODBmYSIsInN0ZGVyckxGIjoiZXJyb3I6IGNvbXBhY3QgaW5kZXggZW52ZWxvcGUgZGlmZmVy',
        'c1xuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzM5LCIyZDUwYTI0ZTMyMmJlZGNkZGYwN2IwMmY0MDYxYjZhYTA3',
        'YmNkYmJkYTkxZTQ2NzZkMDUzM2I4ODEyZmNhZDk4IiwiZjI4YzgzZDUwNDdiZDc5ZDcyMDc2ZmVmNmJmNmMxM2UyOTcwOGI4ZSIs',
        'IjY2NmE1NDU2MTA2M2JlM2VjM2U3NzRlZGIxMzEzODY1YjVlODhmNjdkNDk5MjgxNjFhMzdiODg4YzBiMGMzMTkiXSwibGYiOlsz',
        'OCwiN2YwOWViNTM2NjI5M2U1MzRmMzU1YzNjNjZhM2E2MTZjYjVlYTkxMDRjNTBlZjk5YjUyMzE3MDM2Nzc5ZTkxNCIsImY2MTAw',
        'ZDhmMjNlMjc4MDc2N2JiOGRiZmU4YjhlMDY1OTNjNzA2MDYiLCI1YWViZDg3NzNiMWQzNWYwOTk2OGVlOGE5YjYxNjgyYjI4YTJm',
        'OGM5ODA0MjNjMDYxMTFmZGY0M2IxMTljYTgzIl19fSx7ImFyY2hpdmVSb2xlIjoicGxhaW4tQzAyLmZsemlwIiwiZXhwZWN0Ijoi',
        'QUNDRVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6dHJ1ZSwiaWQiOiJSNDEiLCJub1Vu',
        'dHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6NDEsInNvdXJjZVJvbGUiOiJzcmMvY29yZS9hcmNoaXZlX2luZGV4X2Nv',
        'ZGVjLmNwcCIsInNvdXJjZVNIQUFjdHVhbCI6IjlkN2VhNzkwZTJlYTU1MWQ5NWY5NTk0YjY0ZDNiZWEyNzk4YjI2MWRiYmVjYjgx',
        'Y2M0NTY1M2UyNzc3YTYyNDQiLCJzdGRlcnJMRiI6ImVycm9yOiBjb21wYWN0IGluZGV4IGVudmVsb3BlIGRpZmZlcnNcbiIsInN0',
        'ZG91dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOlszOSwiMmQ1MGEyNGUzMjJiZWRjZGRmMDdiMDJmNDA2MWI2YWEwN2JjZGJiZGE5',
        'MWU0Njc2ZDA1MzNiODgxMmZjYWQ5OCIsImYyOGM4M2Q1MDQ3YmQ3OWQ3MjA3NmZlZjZiZjZjMTNlMjk3MDhiOGUiLCI2NjZhNTQ1',
        'NjEwNjNiZTNlYzNlNzc0ZWRiMTMxMzg2NWI1ZTg4ZjY3ZDQ5OTI4MTYxYTM3Yjg4OGMwYjBjMzE5Il0sImxmIjpbMzgsIjdmMDll',
        'YjUzNjYyOTNlNTM0ZjM1NWMzYzY2YTNhNjE2Y2I1ZWE5MTA0YzUwZWY5OWI1MjMxNzAzNjc3OWU5MTQiLCJmNjEwMGQ4ZjIzZTI3',
        'ODA3NjdiYjhkYmZlOGI4ZTA2NTkzYzcwNjA2IiwiNWFlYmQ4NzczYjFkMzVmMDk5NjhlZThhOWI2MTY4MmIyOGEyZjhjOTgwNDIz',
        'YzA2MTExZmRmNDNiMTE5Y2E4MyJdfX0seyJhcmNoaXZlUm9sZSI6InBsYWluLUMwMy5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIs',
        'ImV4cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjQyIiwibm9VbnRydXN0ZWRS',
        'YXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjQyLCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9pbmRleF9jb2RlYy5jcHAi',
        'LCJzb3VyY2VTSEFBY3R1YWwiOiI1MTdjYTYyZDU3NWZhMDFiYWYzOTkzOTIyZTdhMWU0Yzg3NjczMzBlYmU3MzFjZDQxNTViYTkw',
        'NTlhYTg4YWQ0Iiwic3RkZXJyTEYiOiJlcnJvcjogY29tcGFjdCBpbmRleCBleHRlbnQgZGlmZmVyc1xuIiwic3Rkb3V0IjpbXSwi',
        'd2lyZVBpbnMiOnsiY3JsZiI6WzM3LCJjZDY1MWFhMWU3NmQwMjU5MTU5OGExMDBmOWQ4YWYzYTg1NjM0ZDU2MGQxNGIxMTFiMzdj',
        'OTc4ZjlkNDY3NWY0IiwiOWZhMDVlMDRiZTJlZGQyNDRhMjI3NTgwODYzNzVlZDBkNDk5OTU4NCIsImU2MmZkZmVhMDA0MTE2MDZj',
        'ODkxYjI3MzM5M2I4ZTA5Njg5NDg1ZDYzOGI0YzEwOTBmZWEyZTFiNjQ3ZTg3ZjkiXSwibGYiOlszNiwiYTU0YWZiODg3NGQwMDdk',
        'MGQyZThlZjIxYTUwN2RlYzZjYWJhYjRmYmYwZmI4NzBmNWI0YWYyMTUxZGQyYzgyYiIsIjNlNjM0MTFlY2IwMDRiOWYzZGFhNmNm',
        'NDM3NTA0MmIzMTg5ZmYxMzEiLCIwMDMzYWFlNjExMjY5OTNlMTFiN2VkOTU4YjQ5MzRlMDBkODhlNjNjMWYyZGM2N2MwMjk2ODAx',
        'YzYzN2Q1NWFlIl19fSx7ImFyY2hpdmVSb2xlIjoicGxhaW4tQzA0LmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRF',
        'eGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6dHJ1ZSwiaWQiOiJSNDMiLCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6',
        'dHJ1ZSwib3JkaW5hbCI6NDMsInNvdXJjZVJvbGUiOiJzcmMvY29yZS9hcmNoaXZlX2luZGV4X2NvZGVjLmNwcCIsInNvdXJjZVNI',
        'QUFjdHVhbCI6IjdhMGVmZjZmZTZhMzRlM2EwYWIwNDdjMDgxOTY1YmZjMWZhYTQwNmExYTVkYTRlN2NjZmYyNjNhMWRlMGNhNTYi',
        'LCJzdGRlcnJMRiI6ImVycm9yOiBjb21wYWN0IGluZGV4IGV4dGVudCBkaWZmZXJzXG4iLCJzdGRvdXQiOltdLCJ3aXJlUGlucyI6',
        'eyJjcmxmIjpbMzcsImNkNjUxYWExZTc2ZDAyNTkxNTk4YTEwMGY5ZDhhZjNhODU2MzRkNTYwZDE0YjExMWIzN2M5NzhmOWQ0Njc1',
        'ZjQiLCI5ZmEwNWUwNGJlMmVkZDI0NGEyMjc1ODA4NjM3NWVkMGQ0OTk5NTg0IiwiZTYyZmRmZWEwMDQxMTYwNmM4OTFiMjczMzkz',
        'YjhlMDk2ODk0ODVkNjM4YjRjMTA5MGZlYTJlMWI2NDdlODdmOSJdLCJsZiI6WzM2LCJhNTRhZmI4ODc0ZDAwN2QwZDJlOGVmMjFh',
        'NTA3ZGVjNmNhYmFiNGZiZjBmYjg3MGY1YjRhZjIxNTFkZDJjODJiIiwiM2U2MzQxMWVjYjAwNGI5ZjNkYWE2Y2Y0Mzc1MDQyYjMx',
        'ODlmZjEzMSIsIjAwMzNhYWU2MTEyNjk5M2UxMWI3ZWQ5NThiNDkzNGUwMGQ4OGU2M2MxZjJkYzY3YzAyOTY4MDFjNjM3ZDU1YWUi',
        'XX19LHsiYXJjaGl2ZVJvbGUiOiJwbGFpbi1DMDUuZmx6aXAiLCJleHBlY3QiOiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZp',
        'bmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlI0NCIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRp',
        'bmFsIjo0NCwic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmVfaW5kZXhfY29kZWMuY3BwIiwic291cmNlU0hBQWN0dWFsIjoi',
        'Y2RlZGM2MWI0NzA1MjUzMGE5ZTg4ZDZjN2I2NzZjM2ViODg0YzFlN2ZmMTQ4YjA0ODc4ZDI5NmMzZGI1NzY3MSIsInN0ZGVyckxG',
        'IjoiZXJyb3I6IGNvbXBhY3QgaW5kZXggZXh0ZW50IGRpZmZlcnNcbiIsInN0ZG91dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOlsz',
        'NywiY2Q2NTFhYTFlNzZkMDI1OTE1OThhMTAwZjlkOGFmM2E4NTYzNGQ1NjBkMTRiMTExYjM3Yzk3OGY5ZDQ2NzVmNCIsIjlmYTA1',
        'ZTA0YmUyZWRkMjQ0YTIyNzU4MDg2Mzc1ZWQwZDQ5OTk1ODQiLCJlNjJmZGZlYTAwNDExNjA2Yzg5MWIyNzMzOTNiOGUwOTY4OTQ4',
        'NWQ2MzhiNGMxMDkwZmVhMmUxYjY0N2U4N2Y5Il0sImxmIjpbMzYsImE1NGFmYjg4NzRkMDA3ZDBkMmU4ZWYyMWE1MDdkZWM2Y2Fi',
        'YWI0ZmJmMGZiODcwZjViNGFmMjE1MWRkMmM4MmIiLCIzZTYzNDExZWNiMDA0YjlmM2RhYTZjZjQzNzUwNDJiMzE4OWZmMTMxIiwi',
        'MDAzM2FhZTYxMTI2OTkzZTExYjdlZDk1OGI0OTM0ZTAwZDg4ZTYzYzFmMmRjNjdjMDI5NjgwMWM2MzdkNTVhZSJdfX0seyJhcmNo',
        'aXZlUm9sZSI6InBsYWluLUMwNi5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRB',
        'YnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjQ1Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjQ1LCJz',
        'b3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9pbmRleF9jb2RlYy5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiI1YWNmNDdkOWI2',
        'ZGViZjdmZGNmMDNiNGNiM2JlZDhiZDg3ZmM1NmQ2ZGIyZTk4MzM0NTJkMTY3ODRmNDQyY2JhIiwic3RkZXJyTEYiOiJlcnJvcjog',
        'Y29tcGFjdCBpbmRleCBleHRlbnQgZGlmZmVyc1xuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzM3LCJjZDY1MWFh',
        'MWU3NmQwMjU5MTU5OGExMDBmOWQ4YWYzYTg1NjM0ZDU2MGQxNGIxMTFiMzdjOTc4ZjlkNDY3NWY0IiwiOWZhMDVlMDRiZTJlZGQy',
        'NDRhMjI3NTgwODYzNzVlZDBkNDk5OTU4NCIsImU2MmZkZmVhMDA0MTE2MDZjODkxYjI3MzM5M2I4ZTA5Njg5NDg1ZDYzOGI0YzEw',
        'OTBmZWEyZTFiNjQ3ZTg3ZjkiXSwibGYiOlszNiwiYTU0YWZiODg3NGQwMDdkMGQyZThlZjIxYTUwN2RlYzZjYWJhYjRmYmYwZmI4',
        'NzBmNWI0YWYyMTUxZGQyYzgyYiIsIjNlNjM0MTFlY2IwMDRiOWYzZGFhNmNmNDM3NTA0MmIzMTg5ZmYxMzEiLCIwMDMzYWFlNjEx',
        'MjY5OTNlMTFiN2VkOTU4YjQ5MzRlMDBkODhlNjNjMWYyZGM2N2MwMjk2ODAxYzYzN2Q1NWFlIl19fSx7ImFyY2hpdmVSb2xlIjoi',
        'cGxhaW4tQzA3LmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1',
        'aXJlZCI6dHJ1ZSwiaWQiOiJSNDYiLCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6NDYsInNvdXJjZVJvbGUi',
        'OiJzcmMvY29yZS9hcmNoaXZlX2luZGV4X2NvZGVjLmNwcCIsInNvdXJjZVNIQUFjdHVhbCI6IjkzMjU4ZjljMDIwMzgwMzM2M2M5',
        'MDhlZDgwN2U4OWNhNGUyNzk0MTQxYWY2Yzg1ZjAwMTVjOGZjZDMxMWJhNjUiLCJzdGRlcnJMRiI6ImVycm9yOiBjb21wYWN0IGlu',
        'ZGV4IGV4dGVudCBkaWZmZXJzXG4iLCJzdGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbMzcsImNkNjUxYWExZTc2ZDAyNTkx',
        'NTk4YTEwMGY5ZDhhZjNhODU2MzRkNTYwZDE0YjExMWIzN2M5NzhmOWQ0Njc1ZjQiLCI5ZmEwNWUwNGJlMmVkZDI0NGEyMjc1ODA4',
        'NjM3NWVkMGQ0OTk5NTg0IiwiZTYyZmRmZWEwMDQxMTYwNmM4OTFiMjczMzkzYjhlMDk2ODk0ODVkNjM4YjRjMTA5MGZlYTJlMWI2',
        'NDdlODdmOSJdLCJsZiI6WzM2LCJhNTRhZmI4ODc0ZDAwN2QwZDJlOGVmMjFhNTA3ZGVjNmNhYmFiNGZiZjBmYjg3MGY1YjRhZjIx',
        'NTFkZDJjODJiIiwiM2U2MzQxMWVjYjAwNGI5ZjNkYWE2Y2Y0Mzc1MDQyYjMxODlmZjEzMSIsIjAwMzNhYWU2MTEyNjk5M2UxMWI3',
        'ZWQ5NThiNDkzNGUwMGQ4OGU2M2MxZjJkYzY3YzAyOTY4MDFjNjM3ZDU1YWUiXX19LHsiYXJjaGl2ZVJvbGUiOiJwbGFpbi1DMDgu',
        'Zmx6aXAiLCJleHBlY3QiOiJBQ0NFUFQiLCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVl',
        'LCJpZCI6IlI0NyIsIm5vVW50cnVzdGVkUmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjo0Nywic291cmNlUm9sZSI6InNyYy9jb3Jl',
        'L2FyY2hpdmVfaW5kZXhfY29kZWMuY3BwIiwic291cmNlU0hBQWN0dWFsIjoiMTYwNzAwNTZiZTIzMWQ5ZTA5MGUxMzU4NGYwOGRm',
        'NjBhM2I2YjUwOGZjOTM1YjI4MWQxODk5NjI2YmZiNTI5MCIsInN0ZGVyckxGIjoiZXJyb3I6IGNvbXBhY3QgaW5kZXggZXh0ZW50',
        'IGRpZmZlcnNcbiIsInN0ZG91dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOlszNywiY2Q2NTFhYTFlNzZkMDI1OTE1OThhMTAwZjlk',
        'OGFmM2E4NTYzNGQ1NjBkMTRiMTExYjM3Yzk3OGY5ZDQ2NzVmNCIsIjlmYTA1ZTA0YmUyZWRkMjQ0YTIyNzU4MDg2Mzc1ZWQwZDQ5',
        'OTk1ODQiLCJlNjJmZGZlYTAwNDExNjA2Yzg5MWIyNzMzOTNiOGUwOTY4OTQ4NWQ2MzhiNGMxMDkwZmVhMmUxYjY0N2U4N2Y5Il0s',
        'ImxmIjpbMzYsImE1NGFmYjg4NzRkMDA3ZDBkMmU4ZWYyMWE1MDdkZWM2Y2FiYWI0ZmJmMGZiODcwZjViNGFmMjE1MWRkMmM4MmIi',
        'LCIzZTYzNDExZWNiMDA0YjlmM2RhYTZjZjQzNzUwNDJiMzE4OWZmMTMxIiwiMDAzM2FhZTYxMTI2OTkzZTExYjdlZDk1OGI0OTM0',
        'ZTAwZDg4ZTYzYzFmMmRjNjdjMDI5NjgwMWM2MzdkNTVhZSJdfX0seyJhcmNoaXZlUm9sZSI6InBsYWluLUMwOS5mbHppcCIsImV4',
        'cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjQ4',
        'Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUsIm9yZGluYWwiOjQ4LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9p',
        'bmRleF9jb2RlYy5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiI1ZmQ2YWYxNmUwMDhmNWI1ODlmZGNmZjdmMjFhNjIzODdkYmViNGI4',
        'NWNkNmUzOTI0Y2E0OTQwNzBiNTVkMWNhIiwic3RkZXJyTEYiOiJlcnJvcjogY29tcGFjdCBpbmRleCBleHRlbnQgZGlmZmVyc1xu',
        'Iiwic3Rkb3V0IjpbXSwid2lyZVBpbnMiOnsiY3JsZiI6WzM3LCJjZDY1MWFhMWU3NmQwMjU5MTU5OGExMDBmOWQ4YWYzYTg1NjM0',
        'ZDU2MGQxNGIxMTFiMzdjOTc4ZjlkNDY3NWY0IiwiOWZhMDVlMDRiZTJlZGQyNDRhMjI3NTgwODYzNzVlZDBkNDk5OTU4NCIsImU2',
        'MmZkZmVhMDA0MTE2MDZjODkxYjI3MzM5M2I4ZTA5Njg5NDg1ZDYzOGI0YzEwOTBmZWEyZTFiNjQ3ZTg3ZjkiXSwibGYiOlszNiwi',
        'YTU0YWZiODg3NGQwMDdkMGQyZThlZjIxYTUwN2RlYzZjYWJhYjRmYmYwZmI4NzBmNWI0YWYyMTUxZGQyYzgyYiIsIjNlNjM0MTFl',
        'Y2IwMDRiOWYzZGFhNmNmNDM3NTA0MmIzMTg5ZmYxMzEiLCIwMDMzYWFlNjExMjY5OTNlMTFiN2VkOTU4YjQ5MzRlMDBkODhlNjNj',
        'MWYyZGM2N2MwMjk2ODAxYzYzN2Q1NWFlIl19fSx7ImFyY2hpdmVSb2xlIjoicGxhaW4tQzEwLmZsemlwIiwiZXhwZWN0IjoiQUND',
        'RVBUIiwiZXhwZWN0ZWRFeGl0IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6dHJ1ZSwiaWQiOiJSNDkiLCJub1VudHJ1',
        'c3RlZFJhd0V4cG9ydCI6dHJ1ZSwib3JkaW5hbCI6NDksInNvdXJjZVJvbGUiOiJzcmMvY29yZS9hcmNoaXZlX2luZGV4X2NvZGVj',
        'LmNwcCIsInNvdXJjZVNIQUFjdHVhbCI6IjM0NjU4YjQ2M2JlZDNjMmQ0MTMxZDdkMmYwOThlNTE2NGIyZTdkZWY4YjM1NzQ5MzQy',
        'YmRkYWY3ZDRkMzlkYTciLCJzdGRlcnJMRiI6ImVycm9yOiBjb21wYWN0IGluZGV4IENSQyBkaWZmZXJzXG4iLCJzdGRvdXQiOltd',
        'LCJ3aXJlUGlucyI6eyJjcmxmIjpbMzQsIjNjYmI5ODhkNzg2MDUyNmI3OTA5MTYwNGRkNTVkNjU3ZjgwNjZjZDYzOGQ5ZjkxMjVh',
        'NjQwMmMzOTRlY2JmNjgiLCI5Y2MxNjIyMDQyMGUxNGViYjBjNjIzZTBhOTg4YmY5YzYzMDAxZTA0IiwiZmQ1YTZlYTg0ZjVmYWY4',
        'NDJjOGJjMmFhZmE2ODNlZTAyMDUwYzIwMWQxNjdiNjllZTIwNDhmNmMzZjFkYjJlMSJdLCJsZiI6WzMzLCJjYTdhNDRlOWJkZWRh',
        'MDc2ZGU5ZmJkMjZkZWMyOTFhYzExOTYwNmFhODQ0Y2UzODdmNzA5M2Q2NmFkYzFmYWMwIiwiOTVkMjQ4ZDM1MTgzZWFkNWViODZh',
        'NzQzNGQ4YzdhODhkZDNlMjc2MiIsImU2MDg3ZWRlOGY4MGY1MTUxMTcyMTQ5NmY3NDU2MmNmYjI3Mjc1ODkwYWYxNTQ4MGNiNjJm',
        'MjE4ZDBlZjU3OTgiXX19LHsiYXJjaGl2ZVJvbGUiOiJwbGFpbi1DMTEuZmx6aXAiLCJleHBlY3QiOiJBQ0NFUFQiLCJleHBlY3Rl',
        'ZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlI1MCIsIm5vVW50cnVzdGVkUmF3RXhwb3J0',
        'Ijp0cnVlLCJvcmRpbmFsIjo1MCwic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmVfaW5kZXhfY29kZWMuY3BwIiwic291cmNl',
        'U0hBQWN0dWFsIjoiY2NmNTcwM2E1ZTMwNDdkMjYyYTdmMGY4NDFjMjQzNjIwZmVjNTA3YjBiMWViYmY1ZDgzOGZjN2UyNzYwNTBl',
        'YiIsInN0ZGVyckxGIjoiZXJyb3I6IGNvbXBhY3QgaW5kZXggZnJhbWUgZXh0ZW50IGRpZmZlcnNcbiIsInN0ZG91dCI6W10sIndp',
        'cmVQaW5zIjp7ImNybGYiOls0MywiMTQzMTVhNjhiNDI1ZmQ4ODVhMTMxOTZhZjg0ODEyOTRkNWRmYTUzODIwNDUxMGZmM2E0ZjMx',
        'ZmQ2N2YyYTQ2YyIsIjE1YTRhYTE5Nzc4MzA4YTBhZmZlYmVhZDhkN2ZhMDQ3NTY5NjM5YzAiLCI0N2VmZGE3YWI4NzZjYjhkMThi',
        'YjdhYTA3MTdmYzE4MTYwOGQwODg2MWZmYTA3NDY1Y2IwZjEzMTliZDUyMGJiIl0sImxmIjpbNDIsIjAwZjg2MDdiYmMwMDljNzM1',
        'MDFhZGFhODc4NjZhMDhhMDk4YWU5Y2U1MTRiNGNkOGJjNmRjNDdjZDQwMDNkNTUiLCJlNmRkNDI2ZjMzM2JjZjg3N2IwYWEyYjI5',
        'YWZmYjM0YmUxMTgwNjlmIiwiZjZlOWQ0N2IwN2ZiY2QzNTM0NTliM2E3Zjc2ZDQ0YzNmYTI5MTI3NDNkZWVmODY3ZDQ5MjNjNTg3',
        'ZjJkMWNhOSJdfX0seyJhcmNoaXZlUm9sZSI6InBsYWluLUMxMi5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhp',
        'dCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjUxIiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRy',
        'dWUsIm9yZGluYWwiOjUxLCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9pbmRleF9jb2RlYy5jcHAiLCJzb3VyY2VTSEFB',
        'Y3R1YWwiOiI4ODkwMTQ4ZTNlMDM1YzA3NzhmYzk2Y2EwNTRjMGY4NGQ4OTgwZTlhMTAxMWI0NWJmMmM0NmQ1MDhlOGJkOTM3Iiwi',
        'c3RkZXJyTEYiOiJlcnJvcjogY29tcGFjdCBpbmRleCBkZWNvZGVkIHZlcnNpb24gZGlmZmVyc1xuIiwic3Rkb3V0IjpbXSwid2ly',
        'ZVBpbnMiOnsiY3JsZiI6WzQ2LCIyMTRlNDdmYWVmYTJmNDIzZDgxODI5NjE3ZjllMTgxZGEzZTA0ZWIyY2M4MjkzNGYxOGExNTA2',
        'NjVlZjExNDUwIiwiMzYxZmRhM2YxMDdlNzFlMzVkOTkwMWNkZDUxZDNjNDBiYjQ5ZTg2NCIsImI2NGNjOWE0MjU1Yjk4MGM2ZmQx',
        'NGFhNTQ0ZGYzMTU3OGMwOTJmZTExNGE3MWM0YjVlMTU3ZDBiNzVkMDVjNmIiXSwibGYiOls0NSwiM2NmNGQzMWNkMzA1OWMzYjc4',
        'OGNkZGRiMmFiOTY4OTA3Y2I0NDkzODM0YmYwN2ZiMjRmNTU2NjYwYWM0NzQ3NCIsImU4N2Q5MmIzMzE1MTRiYzAxMWVkYmQzMGJh',
        'NDM5MzM4OGFhMzIwN2EiLCI4M2RhMjMxYjQ3MGQ1NTA0NjJmZDJlZTU1MTRjMGY1ODJiODhiM2JlMDg0YThlMmNhNDZjM2QwYjdj',
        'MDlmMzdmIl19fSx7ImFyY2hpdmVSb2xlIjoicGxhaW4tQzEzLmZsemlwIiwiZXhwZWN0IjoiQUNDRVBUIiwiZXhwZWN0ZWRFeGl0',
        'IjoxLCJmaW5hbFRhcmdldEFic2VuY2VSZXF1aXJlZCI6dHJ1ZSwiaWQiOiJSNTIiLCJub1VudHJ1c3RlZFJhd0V4cG9ydCI6dHJ1',
        'ZSwib3JkaW5hbCI6NTIsInNvdXJjZVJvbGUiOiJzcmMvY29yZS9wYXRoX3NhZmV0eS5jcHAiLCJzb3VyY2VTSEFBY3R1YWwiOiI4',
        'ODFiOTQwNmU3M2Q0MTU5Y2Q1YzM3Y2YxMDYyNWUwMDhmNzY4YzhiNGZmZTUxNzEyOTcwMmQyNzJmZTIyZGE2Iiwic3RkZXJyTEYi',
        'OiJlcnJvcjogYXJjaGl2ZSBjb250YWlucyBkdXBsaWNhdGUgZW50cnkgcGF0aDogZm9sZGVyL21lbWJlci0wMDAuYmluXG4iLCJz',
        'dGRvdXQiOltdLCJ3aXJlUGlucyI6eyJjcmxmIjpbNjksImU2ZTQ0NWUzNDk5NDY0ZWY4MGY4ZDNkZTk3ODM5YjI0YTkzODIyYjAz',
        'YTEyYWJhODY0M2M5NmI1NmIyNTA2ZWIiLCJkMmQ4ZDM1ZTliOWZlYmZlZjE5NWYxNjZiYzQ1ZDEzNDM1ZjkxZWZjIiwiMzAxZDYw',
        'YWNjN2U3YjkwNmEzYWUyNWRhYWIzYTg1ZTFlYWY4NzgxMGM0MGZjMWU3ZDA1ZjZiNmYyNjE4MjY0MCJdLCJsZiI6WzY4LCJiNmQ2',
        'ODVjYzNiMTZmZjNhMDRiNDI1YWQ1MjlkNjAwMzNkMDNmMzlhMDljMWZkZjllMGQxNTFkZGVkZjU1NWMyIiwiOTk0MzQzN2MxMzY5',
        'Yzk4YTEzYmM4YjQyZTU2NDUzN2U1YjliOGY4MiIsIjVkYWJlMDFhOTI0NWY1ZWFmMWNhYzVjNGJjZmMyOTBhMjhjODdjNzcxMmFm',
        'MTc2YTkwNzI0ZDYxZjFmMGZhMGUiXX19LHsiYXJjaGl2ZVJvbGUiOiJsYW5lcy1MMDEuZmx6aXAiLCJleHBlY3QiOiJBQ0NFUFQi',
        'LCJleHBlY3RlZEV4aXQiOjEsImZpbmFsVGFyZ2V0QWJzZW5jZVJlcXVpcmVkIjp0cnVlLCJpZCI6IlI1MyIsIm5vVW50cnVzdGVk',
        'UmF3RXhwb3J0Ijp0cnVlLCJvcmRpbmFsIjo1Mywic291cmNlUm9sZSI6InNyYy9jb3JlL2FyY2hpdmVfaW5kZXhfbGFuZXMuY3Bw',
        'Iiwic291cmNlU0hBQWN0dWFsIjoiNmJhOTI3YjYzZDZiZjg4MWJjZTk5MWZkN2FkODFlOTUwNjc2MDA4MGY0MWY4YmQ0YWNlZGJm',
        'YjE2YWNkZTlkOCIsInN0ZGVyckxGIjoiZXJyb3I6IGNvbXBhY3QgaW5kZXggbGFuZSBmcmFtaW5nIGRpZmZlcnNcbiIsInN0ZG91',
        'dCI6W10sIndpcmVQaW5zIjp7ImNybGYiOls0MywiYTFhYjMxYmE4NjUzMzVjN2M5MzRmODMyMmZjMGUxZDYzZDAxOWNkOWI1NDQ2',
        'N2E5M2Y0MzM1N2YwYzBlMzY4MiIsIjI1NWE2MmYyYmFiYmQ1MmU3ZjFlMDA2OTNmZGEyZDQzYmJjZGNiOTQiLCI0YzNkNTViZTJj',
        'ZDU5NjQ3ODVhODE0MGM3MDVkODc0NjlmZWYwZTBlZmJlZWY0YzkzY2I1NzQ5MGYyM2VjOTA5Il0sImxmIjpbNDIsIjdiZTNmMzMw',
        'MmUzODIzNmQzNTE2MzlkNmEzZWQ3MWJlOGU2ZjdlYzdlMWU0NTgzZjBjMWY5ZWQ0ZTliMjllMWMiLCJhYjdjMmNkYzk3N2MwYTI2',
        'YjMzOWQ4Yjc2NjMzZDY4YTE0MmE1NmQ1IiwiYmQ5YzhmMWRhOTFlYmFlMTVkYzcxMmNmNGMwZDA5ZmFiOTQ2ZGIzMzYwZDczZmRh',
        'OWExMjQ0ZDc0NzJkNTQ4ZCJdfX0seyJhcmNoaXZlUm9sZSI6ImxhbmVzLUwwMi5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4',
        'cGVjdGVkRXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjU0Iiwibm9VbnRydXN0ZWRSYXdF',
        'eHBvcnQiOnRydWUsIm9yZGluYWwiOjU0LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9pbmRleF9sYW5lcy5jcHAiLCJz',
        'b3VyY2VTSEFBY3R1YWwiOiIzNjcwZTJmNWJiOTU3YTU0ZGIyM2RhMjZmZTliYjc4ZmNhZWJjZmNhNjhlNzk0ZTA1NTY4MmQ4YWE0',
        'Y2QxZjM1Iiwic3RkZXJyTEYiOiJlcnJvcjogY29tcGFjdCBpbmRleCBsYW5lIGlzIGluY29tcGxldGVcbiIsInN0ZG91dCI6W10s',
        'IndpcmVQaW5zIjp7ImNybGYiOls0MSwiODg1OWFhYTdiNmJkYmRlMTNhNGE5ZGI5MGMwMDRiNTg4Y2I3YjY3MmViMmVlYWE4YTAz',
        'NTEzOTAyMzg3NDIxYiIsIjUzNGNlYmIzMDA0ZTQ4NDQxMjk1MGM5OWE4YTk0YjY3YTE4OWNhMWYiLCIxMWMyM2M1YzFiNjRiM2Vi',
        'NTY4YjVhMTcxNTNmOTgzMTc4MTQyZDkxNTIzZGIxOTUyNTA1NzllMGExNDI5M2NjIl0sImxmIjpbNDAsIjg1NTJmMDNkMzAyZmVj',
        'NGM1ODQ5YmJhYmZlOTc0YWVjOTkzMTNmNWExNWFmYTNjYzljMGZiNDUwM2E5ZjcxYWEiLCJhNWUyN2QzZWI0NGQyY2RjMzY5Y2Rj',
        'MDU5NWY1ZTQyMGZiN2ZmZmJiIiwiNjFkN2NmN2M4YWZhNWQ2Mjg1MjdmMGUwMTg5MTFiNTYwMDczZmQ2OTQ3Nzg0MjFjMGM0M2Vl',
        'MGQwOTZmYjY4ZSJdfX0seyJhcmNoaXZlUm9sZSI6ImxhbmVzLUwwMy5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVk',
        'RXhpdCI6MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjU1Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQi',
        'OnRydWUsIm9yZGluYWwiOjU1LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9pbmRleF9sYW5lcy5jcHAiLCJzb3VyY2VT',
        'SEFBY3R1YWwiOiJhYTE0MDg0MDc4Y2Q3OGQ4MWJkMTkzOWVjM2EzN2ExZTU2MTIxNWE2ZWFmNzI3N2E2M2U4OTBiN2JlYWRjMmVh',
        'Iiwic3RkZXJyTEYiOiJlcnJvcjogY29tcGFjdCBpbmRleCBsYW5lIGNvdW50IGRpZmZlcnNcbiIsInN0ZG91dCI6W10sIndpcmVQ',
        'aW5zIjp7ImNybGYiOls0MSwiYzUyMDNjZjI3MDExMzFlMjQyNTA4MTE0MWZiNzRjOWJkYzM0NDIzMjhmNzljZmYwMmMyZmJjOWVk',
        'YWNlYmFhOCIsIjI3YThkMDE1YzNkZjQ4MDliODgwOTFhN2Y4ODY1OTE2MTEwMjg5ZjkiLCIzNGFiMzY3YmM3MjRkZjRhNmFjNDdj',
        'NmU2YTEyNjY0ZTMwMTdiMGIwMWQxY2RkMzVkNjBkNzllNzQ5MjhkNGExIl0sImxmIjpbNDAsImQxMWNlMTk1OTkwZWE3MDMwZjFj',
        'NjE2OTlmM2Y3YTg1NjQ5OTUyZWRkMDczNzdmOWMyNjYyN2UwMzJkMGEzZmQiLCJkZTllODIyYWNjYjJlYzg5NTM4NjEzNGU4NGZi',
        'ZWY1ZTIwNjEwY2E4IiwiY2EzNTExZjAyZTEzNjI3YTI1OTU2N2UxZjAyMjIwZTYxZjEzOGUxYTE4ZWQwZWRiMTExOWM3YTAwZmM2',
        'ZTdhZiJdfX0seyJhcmNoaXZlUm9sZSI6ImxhbmVzLUwwNC5mbHppcCIsImV4cGVjdCI6IkFDQ0VQVCIsImV4cGVjdGVkRXhpdCI6',
        'MSwiZmluYWxUYXJnZXRBYnNlbmNlUmVxdWlyZWQiOnRydWUsImlkIjoiUjU2Iiwibm9VbnRydXN0ZWRSYXdFeHBvcnQiOnRydWUs',
        'Im9yZGluYWwiOjU2LCJzb3VyY2VSb2xlIjoic3JjL2NvcmUvYXJjaGl2ZV9pbmRleF9jb2RlYy5jcHAiLCJzb3VyY2VTSEFBY3R1',
        'YWwiOiI2YWE4NzFmOTFiYTg1N2MwNzQ2ZmY5NjRkNTcxZDVhMDlhMmM3NTYwNGFhNjZjMzJiMDEyOTYwNWFjZGY2Nzk3Iiwic3Rk',
        'ZXJyTEYiOiJlcnJvcjogY29tcGFjdCBpbmRleCBmcmFtZSBleHRlbnQgZGlmZmVyc1xuIiwic3Rkb3V0IjpbXSwid2lyZVBpbnMi',
        'OnsiY3JsZiI6WzQzLCIxNDMxNWE2OGI0MjVmZDg4NWExMzE5NmFmODQ4MTI5NGQ1ZGZhNTM4MjA0NTEwZmYzYTRmMzFmZDY3ZjJh',
        'NDZjIiwiMTVhNGFhMTk3NzgzMDhhMGFmZmViZWFkOGQ3ZmEwNDc1Njk2MzljMCIsIjQ3ZWZkYTdhYjg3NmNiOGQxOGJiN2FhMDcx',
        'N2ZjMTgxNjA4ZDA4ODYxZmZhMDc0NjVjYjBmMTMxOWJkNTIwYmIiXSwibGYiOls0MiwiMDBmODYwN2JiYzAwOWM3MzUwMWFkYWE4',
        'Nzg2NmEwOGEwOThhZTljZTUxNGI0Y2Q4YmM2ZGM0N2NkNDAwM2Q1NSIsImU2ZGQ0MjZmMzMzYmNmODc3YjBhYTJiMjlhZmZiMzRi',
        'ZTExODA2OWYiLCJmNmU5ZDQ3YjA3ZmJjZDM1MzQ1OWIzYTdmNzZkNDRjM2ZhMjkxMjc0M2RlZWY4NjdkNDkyM2M1ODdmMmQxY2E5',
        'Il19fV0sInNjaGVtYSI6ImZsaXR6LXppcC1jb21wYWN0MTctbmF0aXZlNTctbmV1dHJhbC1wYXJzZXItY29udHJvbHMtc291cmNl',
        'ZnJlZS1SMCIsInNjb3BlIjoiSW52ZW50ZWQgZmluaXRlIHNvdXJjZS1kZXJpdmVkIHBhcnNlci9ndWFyZCByZWNlaXB0IGNvbnRy',
        'b2xzIG9ubHkuIEFsbCByYXcgcG9zaXRpdmUgYXJjaGl2ZSBkaWdlc3RzL2V4dGVudCBjdXJyZW50IGV4YWN0IG1lYXN1cmVkIHBy',
        'ZXZpb3VzIGdlbmVyYXRlZCBvd24gYXJjaGl2ZXM7IG5vIGN1cnJlbnQgcHJvZHVjdCBKU09OL2FjdHVhbCBmYWlsdXJlIGRpYWdu',
        'b3NpcyBjbGFpbWVkLiBGaXhlZCBmcmFtZSBMRi9DUkxGIGFuZCBleGFjdCBmdWxsIHJhdyBtdXRhdGVkIHBpbnMuIE5vIGNhbmRp',
        'ZGF0ZSBleGVjdXRpb24vYXJjaGl2ZSBnZW5lcmF0aW9uL2hvc3QvYWN0dWFsLiJ9'
    ))
    $bytes = [Convert]::FromBase64String($encoded)
    Assert-LeanCompact17ControlPin $bytes @(101523, '2c8fe63837719db99688b3885b536828945f541f6d78f071521dd01582f945c7')
    return (ConvertFrom-Json -InputObject ([Text.Encoding]::ASCII.GetString($bytes)) -AsHashtable -Depth 20)
}

function Enter-LeanCompact17Phase([string]$Name, [int]$Attempt, [long]$Milliseconds) {
    Assert-LeanCondition (!$script:state.unknown -and $script:state.attempts -eq $Attempt -and
        $script:state.knownClose -eq $Attempt -and $script:state.elapsed.ElapsedMilliseconds -lt 2400000L -and
        $Name -cin @('BUILD_RECEIPT_PRE', 'COMPACT17_STAGE', 'COMPACT17_PRODUCT', 'COMPACT17_FINAL', 'BUILD_RECEIPT_POST') -and
        $Milliseconds -in @(30000L, 60000L, 120000L)) 'COMPACT17_PHASE'
    $script:state.phase = $Name
    $script:state.childLimit = $Milliseconds
    Assert-LeanT2Capacity
    Assert-LeanCondition ($script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'COMPACT17_DEADLINE'
}

function Get-LeanCompact17NamedMark([string]$Path, [bool]$Directory) {
    Assert-LeanCondition (Test-LeanExact ([IO.Path]::GetFullPath($Path)) $Path) 'COMPACT17_PATH'
    $item = Get-Item -LiteralPath $Path -Force -ErrorAction Stop
    Assert-LeanCondition ((Test-LeanExact $item.FullName $Path) -and
        ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) 'COMPACT17_NAME'
    if ($Directory) {
        Assert-LeanCondition ($item -is [IO.DirectoryInfo]) 'COMPACT17_DIRECTORY'
        return [pscustomobject]@{ created = $item.CreationTimeUtc.Ticks; attrs = [int]$item.Attributes }
    }
    Assert-LeanCondition ($item -is [IO.FileInfo]) 'COMPACT17_FILE'
    $link = $item.PSObject.Properties['LinkType']
    Assert-LeanCondition ($null -ne $link -and [string]::IsNullOrEmpty([string]$link.Value)) 'COMPACT17_ALIAS'
    return [pscustomobject]@{ created = $item.CreationTimeUtc.Ticks; attrs = [int]$item.Attributes
        modified = $item.LastWriteTimeUtc.Ticks; bytes = $item.Length }
}

function Get-LeanCompact17ParentMark([string]$Role) {
    Assert-LeanCondition ($Role -cin @('archives', 'results')) 'COMPACT17_DIRECTORY_ROLE'
    $marks = [Collections.Generic.List[object]]::new(4)
    foreach ($path in @('D:\a', 'D:\a\_temp', $script:arena, ($script:arena + '\' + $Role))) {
        $marks.Add((Get-LeanCompact17NamedMark $path $true))
    }
    return ,($marks.ToArray())
}

function Test-LeanCompact17ParentRepeat($Before, $After) {
    if ($Before.Count -ne 4 -or $After.Count -ne 4) { return $false }
    for ($i = 0; $i -lt 4; $i++) {
        if ($Before[$i].created -ne $After[$i].created -or $Before[$i].attrs -ne $After[$i].attrs) { return $false }
    }
    return $true
}

function Assert-LeanCompact17Absent([string]$Path) {
    $pattern = '\A' + [regex]::Escape($script:arena + '\results\case-') + '[0-9]{2}\z'
    Assert-LeanCondition ($Path -cmatch $pattern) 'COMPACT17_TARGET_SCOPE'
    $before = Get-LeanCompact17ParentMark 'results'
    $missing = $false
    try { $null = [IO.File]::GetAttributes($Path) }
    catch {
        if ($_.Exception -is [IO.FileNotFoundException] -or $_.Exception.InnerException -is [IO.FileNotFoundException] -or
            $_.Exception -is [IO.DirectoryNotFoundException] -or $_.Exception.InnerException -is [IO.DirectoryNotFoundException]) {
            $missing = $true
        } else { throw }
    }
    $after = Get-LeanCompact17ParentMark 'results'
    Assert-LeanCondition ($missing -and (Test-LeanCompact17ParentRepeat $before $after)) 'COMPACT17_TARGET_ABSENCE'
}

function Assert-LeanCompact17Archive($Row, [string]$Path) {
    Assert-LeanCondition (!$script:state.unknown -and $null -eq $script:state.compactFile -and
        $Row.bytes -is [int] -and $Row.bytes -ge 1 -and $Row.bytes -le 8951 -and
        $Row.digest -is [string] -and $Row.digest -cmatch '\A[0-9a-f]{64}\z' -and
        $Row.archive -cmatch '\A[A-Za-z0-9-]{1,32}\.flzip\z' -and
        (Test-LeanExact $Path ($script:arena + '\archives\' + $Row.archive))) 'COMPACT17_ARCHIVE_SCOPE'
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $parents = Get-LeanCompact17ParentMark 'archives'
    $before = Get-LeanCompact17NamedMark $Path $false
    Assert-LeanCondition ($before.bytes -eq $Row.bytes) 'COMPACT17_ARCHIVE_EXTENT'
    $script:state.compactFile = [ordered]@{
        stream = $null; bytes = [byte[]]::new($Row.bytes); eof = [byte[]]::new(1)
        used = 0; calls = 0; returned = $null; disposed = $null; didDispose = $false
    }
    $owned = $script:state.compactFile
    $script:state.reason = 'COMPACT17_ARCHIVE_OPEN'
    $script:state.unknown = $true
    Assert-LeanDeadline $watch
    $owned.stream = [IO.FileStream]::new($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    Assert-LeanDeadline $watch
    Assert-LeanCondition ($owned.stream.Length -eq $Row.bytes -and $owned.stream.Position -eq 0L) 'COMPACT17_ARCHIVE_EXTENT'
    $script:state.reason = 'COMPACT17_ARCHIVE_READ'
    while ($owned.used -lt $Row.bytes) {
        $remaining = $Row.bytes - $owned.used
        Assert-LeanCondition ($owned.calls -lt $Row.bytes) 'COMPACT17_ARCHIVE_READ_BOUND'
        Assert-LeanDeadline $watch
        $owned.calls++
        $owned.returned = $owned.stream.Read($owned.bytes, $owned.used, $remaining)
        Assert-LeanDeadline $watch
        Assert-LeanCondition ($owned.returned -is [int] -and $owned.returned -gt 0 -and
            $owned.returned -le $remaining) 'COMPACT17_ARCHIVE_READ'
        $owned.used += $owned.returned
    }
    Assert-LeanDeadline $watch
    $owned.calls++
    $owned.returned = $owned.stream.Read($owned.eof, 0, 1)
    Assert-LeanDeadline $watch
    Assert-LeanCondition ($owned.returned -is [int] -and $owned.returned -eq 0 -and
        $owned.stream.Length -eq $Row.bytes -and $owned.stream.Position -eq $Row.bytes) 'COMPACT17_ARCHIVE_EOF'
    $digest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($owned.bytes)).ToLowerInvariant()
    Assert-LeanCondition (Test-LeanExact $digest $Row.digest) 'COMPACT17_ARCHIVE_PIN'
    $script:state.reason = 'COMPACT17_ARCHIVE_CLOSE'
    Assert-LeanDeadline $watch
    $owned.disposed = $owned.stream.Dispose()
    $owned.didDispose = $true
    Assert-LeanDeadline $watch
    Assert-LeanCondition ($null -eq $owned.disposed) 'COMPACT17_ARCHIVE_CLOSE'
    $after = Get-LeanCompact17NamedMark $Path $false
    $repeat = Get-LeanCompact17ParentMark 'archives'
    Assert-LeanDeadline $watch
    Assert-LeanCondition ($before.created -eq $after.created -and $before.modified -eq $after.modified -and
        $before.attrs -eq $after.attrs -and $before.bytes -eq $after.bytes -and
        $owned.didDispose -and (Test-LeanCompact17ParentRepeat $parents $repeat)) 'COMPACT17_ARCHIVE_REPEAT'
    $script:state.compactReadBytes += $owned.used
    $script:state.compactReadCalls += $owned.calls
    $script:state.compactReadKnown++
    [Array]::Clear($owned.bytes); [Array]::Clear($owned.eof)
    $script:state.compactFile = $null
    $script:state.unknown = $false
}

function Copy-LeanCompact17Capture($Cell) {
    Assert-LeanCondition ($Cell.closed -and $Cell.eof -and $Cell.used -is [int] -and $Cell.used -ge 0 -and
        $Cell.used -le 131072 -and $Cell.buffer -is [byte[]]) 'COMPACT17_CAPTURE'
    $copy = [byte[]]::new($Cell.used)
    [Array]::Copy($Cell.buffer, $copy, $Cell.used)
    return ,$copy
}

function Read-LeanCompact17ChildJson($Slot, [string]$Family, $Meta) {
    Assert-LeanCondition (!$script:state.unknown -and $Slot.knownClose -and $Slot.code -is [int] -and
        $Slot.code -eq 0 -and $Slot.capture[1].used -eq 0 -and $null -eq $script:state.compactBody) 'COMPACT17_CAPTURE'
    $script:state.compactBody = Copy-LeanCompact17Capture $Slot.capture[0]
    Assert-LeanDeadline $Slot.watch
    $result = Read-LeanCompact17Json $script:state.compactBody $Family $Meta
    Assert-LeanDeadline $Slot.watch
    Assert-LeanCondition (Test-LeanExact $result.reason 'ACCEPT') ('COMPACT17_' + $result.reason)
    [Array]::Clear($script:state.compactBody)
    $script:state.compactBody = $null
    Complete-LeanChild $Slot
    return $result
}

function Invoke-LeanCompact17Native($StockBefore, $GitBefore) {
    $script:cli = $script:checkout + '\build\Release\flitzzip_cli.exe'
    $tracked = $script:checkout + '\tools\ci\flitzzip_compact17_archive_fixture.py'
    Enter-LeanCompact17Phase 'BUILD_RECEIPT_PRE' 0 120000L
    $build = Get-LeanBuildReceipt
    Enter-LeanCompact17Phase 'COMPACT17_STAGE' 1 60000L
    $slot = Invoke-LeanChild -Program $script:python -Argument @('-I', '-B', $tracked, 'hosted-stage') -OutputCap 131072
    $stage = Read-LeanCompact17ChildJson $slot 'STAGE' $null
    $schedule = @(Get-LeanCompact17Schedule)
    Assert-LeanCondition ($schedule.Count -eq 57 -and $stage.rootLexemes.Count -eq 3) 'COMPACT17_SCHEDULE'
    $positive = 0; $refused = 0; $targets = 0; $absent = 0; $inspected = 0; $verified = 0
    foreach ($row in $schedule) {
        Assert-LeanCondition ($row.ordinal -is [int] -and $row.ordinal -eq $script:state.attempts - 2) 'COMPACT17_ORDER'
        Enter-LeanCompact17Phase 'COMPACT17_PRODUCT' ($row.ordinal + 2) 30000L
        $script:state.ordinal = $row.ordinal
        $script:state.compactExpected = $row.expectedExit
        $archive = $script:arena + '\archives\' + $row.archive
        $destination = $null
        if ($row.target) {
            $destination = $script:arena + '\results\case-' + $row.ordinal.ToString('D2', [Globalization.CultureInfo]::InvariantCulture)
            Assert-LeanCompact17Absent $destination
        }
        Assert-LeanCompact17Archive $row $archive
        $argument = [Collections.Generic.List[string]]::new(20)
        $archiveToken = '<owned-fixed-archive:' + $row.archive + '>'
        $targetToken = '<fresh-absent-private-destination:' + $row.ordinal.ToString('D2', [Globalization.CultureInfo]::InvariantCulture) + '>'
        $archiveUses = 0; $targetUses = 0
        foreach ($arg in $row.argv) {
            if (Test-LeanExact $arg $archiveToken) { $argument.Add($archive); $archiveUses++ }
            elseif ($row.target -and (Test-LeanExact $arg $targetToken)) { $argument.Add($destination); $targetUses++ }
            else {
                Assert-LeanCondition ($arg -is [string] -and !$arg.StartsWith('<', [StringComparison]::Ordinal)) 'COMPACT17_ARGUMENT'
                $argument.Add($arg)
            }
        }
        Assert-LeanCondition ($archiveUses -eq 1 -and $targetUses -eq [int]$row.target) 'COMPACT17_ARGUMENT'
        $slot = Invoke-LeanChild -Program $script:cli -Argument ($argument.ToArray()) -OutputCap 131072 -ExpectedExit $row.expectedExit
        if ($row.expectedExit -eq 1) {
            Assert-LeanCondition ($null -eq $script:state.compactBody -and $null -eq $script:state.compactErr -and
                !$script:state.unknown -and $slot.knownClose) 'COMPACT17_CAPTURE'
            $script:state.compactBody = Copy-LeanCompact17Capture $slot.capture[0]
            $script:state.compactErr = Copy-LeanCompact17Capture $slot.capture[1]
            $reason = Get-LeanCompact17RefusalReason $slot.code $script:state.compactBody $script:state.compactErr $row.diagnostic
            Assert-LeanCondition (Test-LeanExact $reason 'ACCEPT') ('COMPACT17_' + $reason)
            if ($row.target) { Assert-LeanCompact17Absent $destination; $absent++ }
            Assert-LeanDeadline $slot.watch
            [Array]::Clear($script:state.compactBody); [Array]::Clear($script:state.compactErr)
            $script:state.compactBody = $null; $script:state.compactErr = $null
            Complete-LeanChild $slot -ExpectedExit 1
            $refused++
        } else {
            if (Test-LeanExact $row.operation 'inspect') {
                $null = Read-LeanCompact17ChildJson $slot 'INSPECT' $row.meta
                $inspected++
            } elseif (Test-LeanExact $row.operation 'verify') {
                $null = Read-LeanCompact17ChildJson $slot 'VERIFY' $row.meta
                $verified++
            } else {
                Assert-LeanCondition ($row.target -and $row.operation -cin @('full-extract', 'selected-extract')) 'COMPACT17_OPERATION'
                Assert-LeanDeadline $slot.watch
                Complete-LeanChild $slot
                $targets++
            }
            $positive++
        }
        $script:state.compactExpected = $null
        $script:state.completed++
    }
    Enter-LeanCompact17Phase 'COMPACT17_FINAL' 59 60000L
    $slot = Invoke-LeanChild -Program $script:python -Argument @('-I', '-B', $tracked, 'hosted-final', $stage.receiptSHA) -OutputCap 131072
    $null = Read-LeanCompact17ChildJson $slot 'FINAL' $stage
    Enter-LeanCompact17Phase 'BUILD_RECEIPT_POST' 60 120000L
    $finalBuild = Get-LeanBuildReceipt
    $stockAfter = Get-LeanPythonStock
    $gitAfter = Get-LeanGitStock
    Assert-LeanCondition ((Test-LeanStockRepeat $StockBefore $stockAfter) -and (Test-LeanStockRepeat $GitBefore $gitAfter 5) -and
        (Test-LeanExact $finalBuild.receipt $build.receipt) -and (Test-LeanExact $finalBuild.inputs $build.inputs) -and
        (Test-LeanExact $finalBuild.executable $build.executable) -and $positive -eq 23 -and $refused -eq 34 -and
        $targets -eq 17 -and $absent -eq 30 -and $inspected -eq 3 -and $verified -eq 3 -and
        $script:state.attempts -eq 61 -and $script:state.knownClose -eq 61 -and $script:state.completed -eq 57 -and
        $script:state.compactReadKnown -eq 57 -and $script:state.compactReadBytes -eq 191609L -and
        $script:state.compactReadCalls -ge 114L -and $script:state.compactReadCalls -le 191666L -and
        !$script:state.unknown -and $null -eq $script:state.compactFile -and $null -eq $script:state.compactDocument -and
        $null -eq $script:state.compactBody -and $null -eq $script:state.compactErr -and
        $script:state.elapsed.ElapsedMilliseconds -lt $script:state.stageLimit) 'COMPACT17_TERMINAL'
    Write-Output ('ZIP_COMPACT17_NATIVE57_R0 PASS archives=31 wire=95045 inspect=3 verify=3 extract=17 ' +
        'refusal=34 absentTargets=30 restoredFiles=305 restoredBytes=5349 children=61 knownClose=61 ownArchiveReads=57 ' +
        'metadata=VALIDATED cpu=FORCED gpu=NO osColdCache=UNASSESSED timing=NO package=NO upload=NO ' +
        'physicalIdentity=UNASSESSED user=NO raw=NO')
}

function Assert-LeanCompact17ControlPin($Bytes, $Pin) {
    $ok = ($Bytes -is [byte[]] -and $Bytes.Length -eq $Pin[0] -and
        (Test-LeanExact ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes)).ToLowerInvariant()) $Pin[1]))
    Assert-LeanCondition $ok 'COMPACT17_CONTROL_PIN'
}

function Test-LeanCompact17Control {
    $fixture = Get-LeanCompact17ControlFixture
    $positives = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    $positive = 0; $negative = 0; $frameCount = 0; $refusal = 0; $refusalNegative = 0; $guard = 0; $exit = 0
    foreach ($row in $fixture.positive) {
        $positives.Add($row.id, $row)
        foreach ($ending in @('lf', 'crlf')) {
            $wire = $row.wire
            if (Test-LeanExact $ending 'crlf') { $wire = $wire.Substring(0, $wire.Length - 1) + [char]13 + [char]10 }
            $bytes = [Text.Encoding]::ASCII.GetBytes($wire)
            Assert-LeanCompact17ControlPin $bytes $row.wirePins[$ending]
            $result = Read-LeanCompact17Json $bytes $row.family $row.meta
            Assert-LeanCondition (Test-LeanExact $result.reason $row.expect) ('COMPACT17_CONTROL_' + $row.id)
            if ($row.family -cin @('STAGE', 'FINAL')) {
                Assert-LeanCondition ((Test-LeanExact ($result.rootLexemes -join '|') ($row.meta.rootLexemes -join '|')) -and
                    (Test-LeanExact $result.receiptSHA $row.meta.receiptSHA)) 'COMPACT17_CONTROL_ROOT'
            }
            $positive++
        }
    }
    foreach ($row in $fixture.negativeExactReplacements) {
        $base = $positives[$row.base]
        Assert-LeanCondition ([regex]::Matches($base.wire, [regex]::Escape($row.old)).Count -eq $row.count) 'COMPACT17_CONTROL_REPLACE'
        $wire = $base.wire.Replace($row.old, $row.new)
        foreach ($ending in @('lf', 'crlf')) {
            $text = $wire
            if (Test-LeanExact $ending 'crlf') { $text = $text.Substring(0, $text.Length - 1) + [char]13 + [char]10 }
            $bytes = [Text.Encoding]::ASCII.GetBytes($text)
            Assert-LeanCompact17ControlPin $bytes $row.wirePins[$ending]
            $result = Read-LeanCompact17Json $bytes $base.family $base.meta
            Assert-LeanCondition (Test-LeanExact $result.reason $row.expected) ('COMPACT17_CONTROL_' + $row.id)
            $negative++
        }
    }
    foreach ($row in $fixture.framing) {
        $base = $positives[$row.base]
        $bytes = [Text.Encoding]::ASCII.GetBytes($base.wire + $row.append)
        Assert-LeanCompact17ControlPin $bytes $row.pin
        $result = Read-LeanCompact17Json $bytes $base.family $base.meta
        Assert-LeanCondition (Test-LeanExact $result.reason $row.expect) 'COMPACT17_CONTROL_FRAME'
        $frameCount++
    }
    $refusals = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    $schedule = @(Get-LeanCompact17Schedule)
    foreach ($row in $fixture.refusals) {
        $refusals.Add($row.id, $row)
        $fixed = $schedule[$row.ordinal]
        $expected = $row.stderrLF.Substring(0, $row.stderrLF.Length - 1)
        $same = ($fixed.ordinal -eq $row.ordinal -and $fixed.expectedExit -eq 1 -and
            (Test-LeanExact $fixed.archive $row.archiveRole) -and (Test-LeanExact $fixed.digest $row.sourceSHAActual) -and
            (Test-LeanExact $fixed.diagnostic $expected) -and $fixed.target -eq $row.finalTargetAbsenceRequired)
        Assert-LeanCondition $same 'COMPACT17_CONTROL_SCHEDULE'
        foreach ($ending in @('lf', 'crlf')) {
            $text = $row.stderrLF
            if (Test-LeanExact $ending 'crlf') { $text = $expected + [char]13 + [char]10 }
            $bytes = [Text.Encoding]::ASCII.GetBytes($text)
            Assert-LeanCompact17ControlPin $bytes $row.wirePins[$ending]
            $result = Get-LeanCompact17RefusalReason 1 ([byte[]]::new(0)) $bytes $expected
            Assert-LeanCondition (Test-LeanExact $result $row.expect) ('COMPACT17_CONTROL_' + $row.id)
            $refusal++
        }
    }
    foreach ($row in $fixture.refusalNegative) {
        $base = $refusals[$row.base]
        $code = 1; $out = [byte[]]::new(0); $text = $base.stderrLF
        $expected = $text.Substring(0, $text.Length - 1)
        switch -CaseSensitive ($row.kind) {
            'rc' { $code = [int]$row.value }
            'stdout' { $out = [Text.Encoding]::ASCII.GetBytes($row.value) }
            'stderr_append' { $text += $row.value }
            'stderr_replace' { $text = $row.value }
            'stderr_remove_lf' { $text = $expected }
            default { Assert-LeanCondition $false 'COMPACT17_CONTROL_KIND' }
        }
        $result = Get-LeanCompact17RefusalReason $code $out ([Text.Encoding]::ASCII.GetBytes($text)) $expected
        Assert-LeanCondition (Test-LeanExact $result $row.expect) 'COMPACT17_CONTROL_REFUSAL'
        $refusalNegative++
    }
    foreach ($row in $fixture.guardRows) {
        $value = @{}
        foreach ($key in $fixture.guardBase.Keys) { $value.Add($key, $fixture.guardBase[$key]) }
        if ($null -ne $row.field) { $value[$row.field] = $row.value }
        $argv = @($value.enabled, $value.fixedParent, $value.eventParent, $value.eventName, $value.refName, $value.attempt,
            $value.configuration, $value.checkout, $value.authority, $value.buildReceipt, $value.tierOne,
            $value.tierTwoEnabled, $value.tierTwoParent, $value.studyEnabled, $value.studyParent)
        $result = Get-LeanCompact17GuardReason @argv
        Assert-LeanCondition (Test-LeanExact $result $row.expect) 'COMPACT17_CONTROL_GUARD'
        $guard++
    }
    foreach ($row in $fixture.expectedExitAdmission) {
        $fixedExit = if ($null -eq $row.rowExpected) { $null } else { [int]$row.rowExpected }
        $argv = @($row.mode, $row.program, $row.phase, [int]$row.ordinal, [int]$row.requested, $fixedExit)
        $result = Get-LeanCompact17ExitReason @argv
        Assert-LeanCondition (Test-LeanExact $result $row.expect) 'COMPACT17_CONTROL_EXIT'
        $exit++
    }
    $same = ($positive -eq 16 -and $negative -eq 122 -and $frameCount -eq 3 -and $refusal -eq 68 -and
        $refusalNegative -eq 7 -and $guard -eq 21 -and $exit -eq 10 -and $schedule.Count -eq 57 -and
        $null -eq $script:state.compactDocument -and !$script:state.unknown -and $script:state.attempts -eq 0)
    Assert-LeanCondition $same 'COMPACT17_CONTROL_DENOMINATOR'
    Write-Output ('ZIP_COMPACT17_NATIVE57_PURE_R0 PASS guard=1+20 json=8+61 lfcrlf=138 framing=3 refusal=34+7 ' +
        'refusalLFCRLF=68 expectedExit=3+7 schedule=57 child=NO host=NO io=NO native=NO raw=NO')
}

try {
    if (Test-LeanExact $Mode 'ProfileTest') { Test-LeanAuthorityControl; Test-LeanChildWaitControl; exit 0 }
    if (Test-LeanExact $Mode 'T2ProfileTest') { Test-LeanT2Control; exit 0 }
    if (Test-LeanExact $Mode 'StudyProfileTest') { Test-LeanStudyControl; exit 0 }
    if (Test-LeanExact $Mode 'Compact17ProfileTest') { Test-LeanCompact17Control; exit 0 }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Compact17') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Compact17ProfileTest')) {
        Assert-LeanCondition (Test-LeanExact $Mode 'Compact17') 'COMPACT17_MODE'
        $guardArgs = @($script:compactEnabled, $script:compactParent, $env:FLITZZIP_COMPACT17_PARENT,
            $env:GITHUB_EVENT_NAME, $env:GITHUB_REF, $env:GITHUB_RUN_ATTEMPT, $env:FLITZZIP_CONFIGURATION,
            $env:FLITZZIP_COMPACT17_CHECKOUT, $env:FLITZZIP_LEAN_AUTHORITY, $env:FLITZZIP_COMPACT17_BUILD_RECEIPT,
            $env:FLITZZIP_LEAN_T1, $script:t2Enabled, $script:t2Parent, $script:studyEnabled, $script:studyParent)
        $reason = Get-LeanCompact17GuardReason @guardArgs
        Assert-LeanCondition (Test-LeanExact $reason 'ACCEPT') $reason
        $script:state.stageLimit = 2400000L
        $script:state.attemptLimit = 61
    }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Study') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'StudyProfileTest')) {
        Assert-LeanCondition (Test-LeanExact $Mode 'Study') 'STUDY_MODE'
        Assert-LeanCondition ($script:compactEnabled -is [bool] -and !$script:compactEnabled -and
            (Test-LeanExact $script:compactParent '0000000000000000000000000000000000000000')) 'COMPACT17_EXCLUSIVE'
        $reason = Get-LeanStudyGuardReason $script:studyEnabled $script:studyParent $env:FLITZZIP_LEAN_STUDY_PARENT `
            $env:GITHUB_EVENT_NAME $env:GITHUB_REF $env:GITHUB_RUN_ATTEMPT $env:FLITZZIP_CONFIGURATION `
            $env:FLITZZIP_LEAN_STUDY_CHECKOUT $env:FLITZZIP_LEAN_AUTHORITY $env:FLITZZIP_LEAN_STUDY_BUILD_RECEIPT `
            $script:t2Enabled $script:t2Parent
        Assert-LeanCondition (Test-LeanExact $reason 'ACCEPT') $reason
        $script:state.studyStages = [Collections.Generic.List[string]]::new(12)
        $script:state.studyBaseline = [Collections.Generic.List[object]]::new(3)
    }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'T2') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'T2ProfileTest')) {
        Assert-LeanCondition (Test-LeanExact $Mode 'T2') 'T2_MODE'
        Assert-LeanCondition ($script:compactEnabled -is [bool] -and !$script:compactEnabled -and
            (Test-LeanExact $script:compactParent '0000000000000000000000000000000000000000')) 'COMPACT17_EXCLUSIVE'
        Assert-LeanCondition ($script:studyEnabled -is [bool] -and !$script:studyEnabled -and
            (Test-LeanExact $script:studyParent '0000000000000000000000000000000000000000')) 'STUDY_EXCLUSIVE'
        $reason = Get-LeanT2GuardReason $script:t2Enabled $script:t2Parent $env:FLITZZIP_LEAN_T2_PARENT `
            $env:GITHUB_EVENT_NAME $env:GITHUB_REF $env:GITHUB_RUN_ATTEMPT $env:FLITZZIP_CONFIGURATION `
            $env:FLITZZIP_LEAN_T2_CHECKOUT $env:FLITZZIP_LEAN_AUTHORITY $env:FLITZZIP_LEAN_T2_BUILD_RECEIPT `
            $env:FLITZZIP_LEAN_T1
        Assert-LeanCondition (Test-LeanExact $reason 'ACCEPT') $reason
        $script:state.stageLimit = 7200000L
        $script:state.attemptLimit = 11
    }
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
    if (Test-LeanExact $Mode 'T2') {
        $script:arena = $env:RUNNER_TEMP + '\flitzzip-lean-t2-' + $env:GITHUB_RUN_ID + '-1'
    }
    if (Test-LeanExact $Mode 'Compact17') {
        $script:arena = $env:RUNNER_TEMP + '\flitzzip-compact17-' + $env:GITHUB_RUN_ID + '-1'
    }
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
    if (Test-LeanExact $Mode 'Compact17') {
        $null = $script:childEnvironment.Remove('FLITZZIP_LEAN_FIXTURE_SHA')
        $null = $script:childEnvironment.Add('FLITZZIP_COMPACT17_FIXTURE_SHA', $script:compactStrong)
        Invoke-LeanCompact17Native $stockBefore $gitBefore
        exit 0
    }
    if (Test-LeanExact $Mode 'T2') {
        $null = $script:childEnvironment.Remove('FLITZZIP_LEAN_FIXTURE_SHA')
        $null = $script:childEnvironment.Add('FLITZZIP_T2_FIXTURE_SHA', $script:t2Strong)
        Invoke-LeanT2Native $stockBefore $gitBefore
        exit 0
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
        Assert-LeanStudyArchive $checked.archive $checked.archivePinSchema 'ARCHIVE_SCHEMA'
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
        Assert-LeanStudyArchive $after.archive $after.archivePinSchema 'ARCHIVE_SCHEMA'
        Assert-LeanCondition ((Test-LeanExact ($after.archive -join '|') ($checked.archive -join '|')) -and
            (Test-LeanExact $after.extract.wireSha256 $generated.source.wireSha256)) 'EXTRACT_MISMATCH'
        if ($script:state.ordinal -eq 6) {
            $repeat = $after.hostSourceRepeat
            Assert-LeanCondition ((Test-LeanExact $repeat.state 'HOSTED_SOURCE_REPEAT') -and $repeat.files -eq 17 -and
                $repeat.bytes -eq 248852 -and (Test-LeanExact $repeat.fixtureSha256 $script:fixtureStrong) -and
                (Test-LeanExact ($repeat.manifestPin -join '|') ($staged.manifestPin -join '|'))) 'HOST_SOURCE_REPEAT'
        }
        if (Test-LeanExact $Mode 'Study') {
            Confirm-LeanStudyStage $label $generated.stage
            if ($script:state.ordinal -in @(2, 3, 4)) {
                Assert-LeanCondition ($script:state.studyBaseline.Count -eq $script:state.ordinal - 2) 'STUDY_BASELINE_ORDER'
                Assert-LeanStudySource $generated.source $label
                Assert-LeanStudyArchive $checked.archive $checked.archivePinSchema
                $script:state.studyBaseline.Add([pscustomobject]@{ label = $label; stage = $generated.stage
                    source = $generated.source; archive = $checked.archive; archivePinSchema = $checked.archivePinSchema })
            }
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
    if (Test-LeanExact $Mode 'Study') { Invoke-LeanStudyNative $fixture $build $staged $stockBefore $gitBefore }
    exit 0
} catch {
    $status = if ($script:state.unknown) { 'UNKNOWN' } else { 'HOLD' }
    if (Test-LeanExact $script:state.phase 'AUTHORITY') {
        Write-Output (('ZIP_LEAN_AUTHORITY_R1A status={0} mode={1} reason={2} pathRole={3} pathOrdinal={4} ' +
                'leaf={5} raw=NO sourceClass={6}') -f $status, $Mode, $script:state.reason, $script:state.pathRole,
            $script:state.pathOrdinal, $script:state.leafClass, $script:state.sourceClass)
    }
    $code = if ($script:state.unknown) { 79 } else { 78 }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Compact17') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Compact17ProfileTest')) {
        Write-Output (('ZIP_COMPACT17_NATIVE57_R0 {0} phase={1} reason={2} ordinal={3} attempts={4} knownClose={5} ' +
                'completed={6} lastKnownExit={7} lastOutBytes={8} lastErrBytes={9} retain=YES gpu=NO package=NO raw=NO') -f
            $status, $script:state.phase, $script:state.reason, $script:state.ordinal, $script:state.attempts,
            $script:state.knownClose, $script:state.completed, $script:state.lastExit, $script:state.lastOut, $script:state.lastError)
        exit $code
    }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Study') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'StudyProfileTest')) {
        Write-Output (('ZIP_T1_STUDY_R0 {0} phase={1} reason={2} attempts={3} knownClose={4} ' +
                'completed={5} lastKnownExit={6} lastOutBytes={7} lastErrBytes={8} retain=YES ' +
                'gpu=NO package=NO raw=NO') -f $status, $script:state.phase, $script:state.reason,
            $script:state.attempts, $script:state.knownClose, $script:state.studyCompleted,
            $script:state.lastExit, $script:state.lastOut, $script:state.lastError)
        exit $code
    }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'T2') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'T2ProfileTest')) {
        Write-Output (('ZIP_T2_NATIVE_R0 {0} phase={1} reason={2} attempts={3} knownClose={4} ' +
                'completed={5} lastKnownExit={6} lastOutBytes={7} lastErrBytes={8} retain=YES gpu=NO package=NO raw=NO') -f
            $status, $script:state.phase, $script:state.reason, $script:state.attempts, $script:state.knownClose,
            $script:state.completed, $script:state.lastExit, $script:state.lastOut, $script:state.lastError)
        exit $code
    }
    Write-Output (("{0} phase={1} reason={2} ordinal={3} attempts={4} knownClose={5} completed={6} " +
        'lastKnownExit={7} lastOutBytes={8} lastErrBytes={9} retain=YES gpu=NO package=NO raw=NO') -f
        ('ZIP_LEAN_WORKLOAD_R1 ' + $status), $script:state.phase, $script:state.reason, $script:state.ordinal,
        $script:state.attempts, $script:state.knownClose, $script:state.completed,
        $script:state.lastExit, $script:state.lastOut, $script:state.lastError)
    exit $code
}
