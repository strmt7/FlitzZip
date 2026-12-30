# Original private Release CPU workload consumer. Fresh R1 source continuity.
# Existing hosted build receipt and original fixtures only; no package or timing.
param([ValidateSet('Run', 'PreBuild', 'ProfileTest', 'T2', 'T2ProfileTest')][string]$Mode = 'Run')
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
}
$script:fixtureStrong = '83de555ba1f434a46d09ff1cb9fa2a49da804bc4177914609d070370a211c055'
$script:t2Enabled = $false
$script:t2Parent = '0000000000000000000000000000000000000000'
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

try {
    if (Test-LeanExact $Mode 'ProfileTest') { Test-LeanAuthorityControl; Test-LeanChildWaitControl; exit 0 }
    if (Test-LeanExact $Mode 'T2ProfileTest') { Test-LeanT2Control; exit 0 }
    if ([StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'T2') -or
        [StringComparer]::OrdinalIgnoreCase.Equals($Mode, 'T2ProfileTest')) {
        Assert-LeanCondition (Test-LeanExact $Mode 'T2') 'T2_MODE'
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
