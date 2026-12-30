# Original private Release CPU workload consumer. Fresh R1 source continuity.
# Existing hosted build receipt and original fixtures only; no package or timing.
param([ValidateSet('Run', 'PreBuild', 'ProfileTest', 'T2', 'T2ProfileTest', 'Study', 'StudyProfileTest')][string]$Mode = 'Run')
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
}
$script:fixtureStrong = '83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055'
$script:t2Enabled = $false
$script:t2Parent = '0000000000000000000000000000000000000000'
$script:studyEnabled = $false
$script:studyParent = '0000000000000000000000000000000000000000'
$script:studyRepeatStrong = '2002dddef56824603edbb0b5892db449d2102a094fab5b93882ffad735673346'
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

function Invoke-LeanChild([string]$Program, [string[]]$Argument, [int]$OutputCap) {
    Assert-LeanCondition (!$script:state.unknown -and $script:state.attempts -lt $script:state.attemptLimit -and
        $Argument.Count -gt 0 -and $Argument.Count -le 24 -and
        ($OutputCap -in @(131072, 6291456) -or ((Test-LeanExact $Mode 'Study') -and $OutputCap -eq 4096))) `
        'CHILD_PRECHECK'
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

function Assert-LeanStudyArchive($Archive) {
    Assert-LeanCondition ($Archive -is [array] -and $Archive.Count -eq 4 -and
        (Test-LeanT2Integer $Archive[0]) -and [decimal]$Archive[0] -gt 0 -and [decimal]$Archive[0] -le 134217728L -and
        $Archive[1] -is [string] -and $Archive[1] -cmatch '\A[0-9a-f]{64}\z' -and
        $Archive[2] -is [string] -and $Archive[2] -cmatch '\A[0-9a-f]{40}\z' -and
        $Archive[3] -is [string] -and $Archive[3] -cmatch '\A[0-9a-f]{64}\z') 'STUDY_ARCHIVE'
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

function Invoke-LeanStudyPrice([string]$Name, [string]$StudyKind, [string]$ArchivePath, $ArchivePin) {
    Assert-LeanStudyArchive $ArchivePin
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
        Assert-LeanStudyArchive $row.archive
        $shape = Get-LeanStudyShape $label
        Assert-LeanCondition ($row.archive[0] -eq $shape.priorArchive -and
            $row.stage -cmatch ('\Acase-' + [regex]::Escape($label) + '-[a-z0-9_]{8}\z')) 'STUDY_BASELINE_PRICE'
        Enter-LeanStudyPhase (45L + $i) 'STUDY_BASELINE_INSPECT' 60000L
        $archivePath = $script:arena + '\' + $row.stage + '\archive.flzip'
        $price = Invoke-LeanStudyPrice $label 'BASE' $archivePath $row.archive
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
        Assert-LeanStudyArchive $checked.archive
        $digest = $checked.archive[1]
        Enter-LeanStudyPhase ($child + 4L) 'STUDY_INSPECT' 60000L
        $price = Invoke-LeanStudyPrice $label $StudyKind $archivePath $checked.archive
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
        Assert-LeanStudyArchive $after.archive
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


try {
    if (Test-LeanExact $Mode 'ProfileTest') { Test-LeanAuthorityControl; Test-LeanChildWaitControl; exit 0 }
    if (Test-LeanExact $Mode 'T2ProfileTest') { Test-LeanT2Control; exit 0 }
    if (Test-LeanExact $Mode 'StudyProfileTest') { Test-LeanStudyControl; exit 0 }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'Study') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'StudyProfileTest')) {
        Assert-LeanCondition (Test-LeanExact $Mode 'Study') 'STUDY_MODE'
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
        if (Test-LeanExact $Mode 'Study') {
            Confirm-LeanStudyStage $label $generated.stage
            if ($script:state.ordinal -in @(2, 3, 4)) {
                Assert-LeanCondition ($script:state.studyBaseline.Count -eq $script:state.ordinal - 2) 'STUDY_BASELINE_ORDER'
                Assert-LeanStudySource $generated.source $label
                Assert-LeanStudyArchive $checked.archive
                $script:state.studyBaseline.Add([pscustomobject]@{ label = $label; stage = $generated.stage
                    source = $generated.source; archive = $checked.archive })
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
