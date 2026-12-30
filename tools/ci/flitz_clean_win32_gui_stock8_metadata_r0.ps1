
# Private GUI stock8 metadata functions; no top-level stock operation.
# The separate protected neutral carrier invokes only the pure decision functions.
# A later independently qualified hosted event/parent gate must call the live function.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

# Single-shot internal ledger: the external held source/event carrier must
# separately reserve its own entry before importing this exact script.
# No live invocation or native access at top level. Disabled until a distinct,
# root-authorized one-event source gate is reviewed and armed.
if ($null -ne (Get-Variable -Name GuiStock8Owner -Scope Script -ErrorAction SilentlyContinue) -or
    $null -ne (Get-Variable -Name GuiStock8Sticky -Scope Script -ErrorAction SilentlyContinue)) {
    throw [InvalidOperationException]::new('GUI_STOCK8_REIMPORT_REFUSED')
}
$script:GuiStock8Owner = [ordered]@{phase='FRESH';invoked=$false}
$script:GuiStock8Sticky = $false
$script:GuiStock8LiveEnabled = $false
$script:GuiStock8RequiredParent = '0000000000000000000000000000000000000000'

function Get-GuiEntryDecision($Phase, $Authority) {
    if ($Phase -isnot [string] -or $Authority -isnot [bool]) { return 'HELD_UNKNOWN79' }
    if (Exact $Phase 'FRESH') {
        if ($Authority) { return 'ENTERED' }
        return 'KNOWN_REFUSAL78'
    }
    if ((Exact $Phase 'KNOWN_METADATA') -or (Exact $Phase 'KNOWN_REFUSAL78')) {
        return 'REFUSED_CONSUMED'
    }
    return 'HELD_UNKNOWN79'
}
function Get-GuiTerminalDecision($State, $Code, $ValidReceipt, $Invoked, $Sticky) {
    foreach ($cell in @($ValidReceipt,$Invoked,$Sticky)) {
        if ($cell -isnot [bool]) { return 'HELD_UNKNOWN79' }
    }
    if ($Sticky -or !$Invoked -or !$ValidReceipt -or $State -isnot [string] -or
        $Code -isnot [int]) { return 'HELD_UNKNOWN79' }
    if ((Exact $State 'KNOWN_METADATA') -and $Code -eq 0) { return 'KNOWN_METADATA' }
    if ((Exact $State 'KNOWN_REFUSAL') -and $Code -eq 78) { return 'KNOWN_REFUSAL78' }
    return 'HELD_UNKNOWN79'
}
function Get-GuiReadDecision($Requested, $Returned, $Eof) {
    if ($Requested -isnot [int] -or $Returned -isnot [int] -or $Eof -isnot [bool]) {
        return 'HELD_UNKNOWN79'
    }
    if ($Eof) {
        if ($Requested -eq 1 -and $Returned -eq -1) { return 'KNOWN_METADATA' }
        return 'HELD_UNKNOWN79'
    }
    if ($Requested -ge 1 -and $Requested -le 65536 -and $Returned -eq $Requested) {
        return 'KNOWN_METADATA'
    }
    return 'HELD_UNKNOWN79'
}
function Get-GuiCloseDecision($DisposeEmpty, $CanRead, $CanWrite, $CanSeek, $ExactPost) {
    foreach ($cell in @($DisposeEmpty,$CanRead,$CanWrite,$CanSeek,$ExactPost)) {
        if ($cell -isnot [bool]) { return 'HELD_UNKNOWN79' }
    }
    if ($DisposeEmpty -and !$CanRead -and !$CanWrite -and !$CanSeek -and $ExactPost) {
        return 'KNOWN_METADATA'
    }
    return 'HELD_UNKNOWN79'
}
function Get-GuiOwnerJoin($ExactUnique) {
    if ($ExactUnique -is [bool] -and $ExactUnique) { return 'KNOWN_METADATA' }
    return 'HELD_UNKNOWN79'
}
function Get-GuiRootDepth([string]$Root) {
    if (Exact $Root 'C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include') { return 10 }
    foreach ($fixed in @('C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\ucrt',
        'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared',
        'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um')) {
        if (Exact $Root $fixed) { return 7 }
    }
    throw [InvalidOperationException]::new('ROOT_DEPTH')
}
function Test-GuiDormantCarrierAdmission {
    # Never treat this helper as event/source authority by itself; the future
    # exact held-source/job gate is separately mandatory.
    if ($script:GuiStock8LiveEnabled -isnot [bool] -or !$script:GuiStock8LiveEnabled -or
        $script:GuiStock8RequiredParent -isnot [string] -or
        $script:GuiStock8RequiredParent -cnotmatch '\A[0-9a-f]{40}\z' -or
        (Exact $script:GuiStock8RequiredParent '0000000000000000000000000000000000000000')) { return $false }
    return ((Exact $env:GITHUB_REPOSITORY 'strmt7/FlitzZip') -and
        (Exact $env:GITHUB_REF 'refs/heads/main') -and (Exact $env:GITHUB_EVENT_NAME 'push') -and
        (Exact $env:GITHUB_ACTOR 'strmt7') -and (Exact $env:GITHUB_TRIGGERING_ACTOR 'strmt7') -and
        (Exact $env:GITHUB_RUN_ATTEMPT '1') -and
        (Exact $env:FLITZ_GUI_STOCK8_PUBLIC 'true') -and
        (Exact $env:FLITZ_GUI_STOCK8_CREATED 'false') -and
        (Exact $env:FLITZ_GUI_STOCK8_DELETED 'false') -and
        (Exact $env:FLITZ_GUI_STOCK8_FORCED 'false') -and
        (Exact $env:FLITZ_GUI_STOCK8_BEFORE $script:GuiStock8RequiredParent) -and
        $env:GITHUB_SHA -cmatch '\A[0-9a-f]{40}\z' -and
        (Exact $env:FLITZ_GUI_STOCK8_AFTER $env:GITHUB_SHA) -and
        !(Exact $env:GITHUB_SHA $script:GuiStock8RequiredParent) -and
        (Exact $env:GITHUB_WORKFLOW_SHA $env:GITHUB_SHA))
}
function Get-GuiOnceResult($Decision) {
    $code = 79
    if ((Exact $Decision 'KNOWN_REFUSAL78') -or (Exact $Decision 'REFUSED_CONSUMED')) { $code=78 }
    return [ordered]@{state=$Decision;code=$code;successor=$false;raw='NO'}
}
function Test-GuiOneShotOwnerShape($Owner) {
    if ($Owner -isnot [Collections.IDictionary] -or $Owner.Count -ne 2 -or
        !$Owner.Contains('phase') -or !$Owner.Contains('invoked') -or
        $Owner.phase -isnot [string] -or $Owner.invoked -isnot [bool]) { return $false }
    foreach ($key in $Owner.Keys) {
        if ($key -isnot [string] -or (!(Exact $key 'phase') -and !(Exact $key 'invoked'))) { return $false }
    }
    if ((Exact $Owner.phase 'KNOWN_METADATA') -and !$Owner.invoked) { return $false }
    return $true
}
function Get-GuiPreentryDecision($Owner, $Sticky) {
    if ($Sticky -isnot [bool] -or $Sticky -or !(Test-GuiOneShotOwnerShape $Owner) -or
        !(Exact $Owner.phase 'ENTERED') -or $Owner.invoked) { return 'HELD_UNKNOWN79' }
    return 'KNOWN_REFUSAL78'
}

function Invoke-GuiStock8Once {
    # The outer carrier is single-entry and separately verifies exact current
    # source before importing this file. This inner guard is independent of
    # the resettable old stock body counters.
    if ($script:GuiStock8Sticky -isnot [bool] -or $script:GuiStock8Sticky) {
        $script:GuiStock8Sticky=$true
        return (Get-GuiOnceResult 'HELD_UNKNOWN79')
    }
    if (!(Test-GuiOneShotOwnerShape $script:GuiStock8Owner)) {
        $script:GuiStock8Sticky=$true
        return (Get-GuiOnceResult 'HELD_UNKNOWN79')
    }
    $phase = $script:GuiStock8Owner.phase
    if (!(Exact $phase 'FRESH')) {
        $decision=Get-GuiEntryDecision $phase $false
        if (Exact $decision 'HELD_UNKNOWN79') {
            $script:GuiStock8Sticky=$true; $script:GuiStock8Owner.phase='HELD_UNKNOWN79'
        }
        return (Get-GuiOnceResult $decision)
    }
    if ($script:GuiStock8Owner.invoked) {
        $script:GuiStock8Sticky=$true; $script:GuiStock8Owner.phase='HELD_UNKNOWN79'
        return (Get-GuiOnceResult 'HELD_UNKNOWN79')
    }
    $script:GuiStock8Owner.phase='ENTERED'
    if ($args.Count -ne 0 -or !(Test-GuiDormantCarrierAdmission)) {
        $decision=Get-GuiPreentryDecision $script:GuiStock8Owner $script:GuiStock8Sticky
        if (!(Exact $decision 'KNOWN_REFUSAL78')) {
            $script:GuiStock8Sticky=$true
            return (Get-GuiOnceResult 'HELD_UNKNOWN79')
        }
        $script:GuiStock8Owner.phase='KNOWN_REFUSAL78'
        return (Get-GuiOnceResult 'KNOWN_REFUSAL78')
    }
    try {
        $result=Invoke-GuiStock8MetadataProbe
        $valid=$false
        if ($result -is [Collections.IDictionary] -and $result.Contains('state') -and
            $result.Contains('code') -and $result.state -is [string] -and $result.code -is [int]) {
            if ((Exact $result.state 'KNOWN_METADATA') -and $result.code -eq 0) {
                $valid=($result.records -is [array] -and $result.records.Count -eq 8 -and
                    $result.roles -eq 8 -and $result.lookups -eq 26 -and $result.files -eq 8 -and
                    $result.hashes -eq 48 -and $result.reads -eq 16 -and (Exact $result.raw 'NO') -and
                    (Exact $result.stock 'METADATA_ONLY') -and (Exact $result.compiler 'NO') -and
                    (Exact $result.pe 'NO'))
            } elseif ((Exact $result.state 'KNOWN_REFUSAL') -and $result.code -eq 78) {
                $valid=($result.successor -is [bool] -and !$result.successor -and (Exact $result.raw 'NO'))
            }
            $sticky=($script:GuiStock8Sticky -isnot [bool] -or $script:GuiStock8Sticky -or
                !(Exact $script:GuiStock8Owner.phase 'ENTERED'))
            $decision=Get-GuiTerminalDecision $result.state $result.code $valid $script:GuiStock8Owner.invoked $sticky
        } else { $decision='HELD_UNKNOWN79' }
        $script:GuiStock8Owner.phase=$decision
        if (Exact $decision 'KNOWN_METADATA') { return $result }
        if (Exact $decision 'KNOWN_REFUSAL78') { return $result }
        $script:GuiStock8Sticky=$true
        return (Get-GuiOnceResult 'HELD_UNKNOWN79')
    } catch {
        $script:GuiStock8Sticky=$true
        $script:GuiStock8Owner.phase='HELD_UNKNOWN79'
        return (Get-GuiOnceResult 'HELD_UNKNOWN79')
    }
}

function Get-GuiProbeStatus($ParentKnown, $ParentRepeat, $Kind, $ExactMissingType,
    $MissingCategory, $ExactName, $OrdinaryFile, $NoAlias, $RepeatMark) {
    foreach ($cell in @($ParentKnown, $ParentRepeat, $ExactMissingType, $MissingCategory,
        $ExactName, $OrdinaryFile, $NoAlias, $RepeatMark)) {
        if ($cell -isnot [bool]) { return 'UNKNOWN' }
    }
    if ($Kind -isnot [string] -or !$ParentKnown -or !$ParentRepeat) { return 'UNKNOWN' }
    if (Exact $Kind 'MISSING') {
        if ($ExactMissingType -and $MissingCategory -and !$ExactName -and !$OrdinaryFile -and
            !$NoAlias -and !$RepeatMark) { return 'ABSENT' }
        return 'UNKNOWN'
    }
    if ((Exact $Kind 'ITEM') -and !$ExactMissingType -and !$MissingCategory -and
        $ExactName -and $OrdinaryFile -and $NoAlias -and $RepeatMark) { return 'PRESENT_ORDINARY' }
    return 'UNKNOWN'
}
function Get-GuiBodyStatus($Extent, $SameOwner, $Entered, $ExactPost, $CloseKnown) {
    if ($Extent -isnot [long] -or $SameOwner -isnot [bool] -or $Entered -isnot [bool] -or
        $ExactPost -isnot [bool] -or $CloseKnown -isnot [bool]) { return 'HELD_UNKNOWN' }
    if (!$SameOwner) { return 'HELD_UNKNOWN' }
    if (!$Entered) {
        if ($ExactPost -or $CloseKnown) { return 'HELD_UNKNOWN' }
        if ($Extent -le 0L -or $Extent -gt 2097152L) { return 'KNOWN_ROLE_REFUSED' }
        return 'BODY_ADMITTED'
    }
    if ($Extent -ge 1L -and $Extent -le 2097152L -and $ExactPost -and $CloseKnown) {
        return 'KNOWN_METADATA'
    }
    return 'HELD_UNKNOWN'
}
function Resolve-GuiStockRole([int[]]$RootIndices, [scriptblock]$Probe) {
    Need ($RootIndices.Count -eq 1 -or $RootIndices.Count -eq 4) 'LOOKUP_SCOPE'
    if ($RootIndices.Count -eq 1) { Need ($RootIndices[0] -eq 3) 'LOOKUP_SCOPE' }
    else { for ($i=0; $i -lt 4; $i++) { Need ($RootIndices[$i] -eq $i) 'LOOKUP_SCOPE' } }
    $selected = $null; $selectedRoot = $null; $count = 0
    foreach ($rootIndex in $RootIndices) {
        $count++
        $cells = @(& $Probe $rootIndex)
        if ($cells.Count -ne 1 -or $cells[0] -isnot [Collections.IDictionary] -or
            !$cells[0].Contains('state') -or $cells[0].state -isnot [string]) {
            return [ordered]@{verdict='HELD_UNKNOWN'; lookups=$count; selectedRoot=$null; selected=$null}
        }
        $obs = $cells[0]
        if (Exact $obs.state 'ABSENT') { continue }
        if (!(Exact $obs.state 'PRESENT_ORDINARY')) {
            return [ordered]@{verdict='HELD_UNKNOWN'; lookups=$count; selectedRoot=$null; selected=$null}
        }
        if ($null -ne $selected) {
            return [ordered]@{verdict='KNOWN_DUPLICATE'; lookups=$count; selectedRoot=$null; selected=$null}
        }
        $selected = $obs; $selectedRoot = $rootIndex
    }
    if ($null -eq $selected) {
        return [ordered]@{verdict='KNOWN_MISSING'; lookups=$count; selectedRoot=$null; selected=$null}
    }
    return [ordered]@{verdict='UNIQUE'; lookups=$count; selectedRoot=$selectedRoot; selected=$selected}
}
function Test-GuiSelectedChain($A, $B) {
    if ($null -eq $A -or $null -eq $B -or $A.Count -ne $B.Count -or
        $A.Count -lt 2 -or $A.Count -gt 10) { return $false }
    for ($i=0; $i -lt $A.Count; $i++) {
        if (!(Test-EqualMark $A[$i] $B[$i])) { return $false }
    }
    return $true
}
function Get-GuiStockProbe([string]$Root, [string]$Leaf) {
    # Caller reserves outer probe before any attempted primitive. Do not retry.
    $depth=Get-GuiRootDepth $Root
    Need ($script:gui.probeUnknown -and !$script:gui.bodyUnknown -and
        $script:gui.lookups -lt 26 -and $script:gui.probeMarks -le (428-2*$depth-2) -and
        $script:state.markCalls -le (960-2*$depth-2)) 'PROBE_SCOPE'
    Assert-AbiStageATime
    $markStart = $script:state.markCalls
    $script:gui.lookups++
    Need ((Test-StockPath $Root) -and $Leaf -cmatch '\A[A-Za-z0-9_.]+\z') 'PROBE_LEXICAL'
    $path = $Root + '\' + $Leaf
    Need (Test-StockPath $path) 'PROBE_LEXICAL'
    $parents = Get-StockChain $Root
    Need ($parents.Count -eq $depth -and $parents[-1].fence) 'PROBE_PARENT'
    $items = $null
    try {
        $items = @(Microsoft.PowerShell.Management\Get-Item -LiteralPath $path -Force -ErrorAction Stop)
        Assert-AbiStageATime
    } catch {
        # Only exact known missing primitive, with independently repeated parent.
        $missingType = $_.Exception.GetType() -eq [System.Management.Automation.ItemNotFoundException]
        $missingCategory = $_.CategoryInfo.Category -eq [System.Management.Automation.ErrorCategory]::ObjectNotFound
        if (!$missingType -or !$missingCategory) { throw [InvalidOperationException]::new('PROBE_UNKNOWN') }
        Assert-StockChainRepeat $parents
        $stage = Get-GuiProbeStatus $true $true 'MISSING' $missingType $missingCategory $false $false $false $false
        Need (Exact $stage 'ABSENT') 'PROBE_UNKNOWN'
        $script:gui.probeMarks += $script:state.markCalls - $markStart
        Need ($script:gui.probeMarks -le 428 -and $script:state.markCalls -le 960) 'PROBE_CAP'
        $script:gui.probeUnknown = $false
        return [ordered]@{state='ABSENT'}
    }
    Need ($items -is [array] -and $items.Count -eq 1 -and $items[0] -is [IO.FileInfo]) 'PROBE_KIND'
    $item = $items[0]
    Need ($item.FullName -is [string] -and (Exact $item.FullName $path) -and
        $item.PSIsContainer -is [bool] -and !$item.PSIsContainer -and $item.Attributes -is [IO.FileAttributes]) 'PROBE_KIND'
    $attributes = [long]$item.Attributes
    $link = $item.PSObject.Properties['LinkType']
    Need (($attributes -band 0x455640L) -eq 0L -and $null -ne $link -and
        [string]::IsNullOrEmpty([string]$link.Value)) 'PROBE_ALIAS'
    $mark = Get-StockMark $path $false
    Need ($mark.fence -and $mark.bytes -eq [long]$item.Length -and $mark.attributes -eq $attributes -and
        $mark.created -eq [long]$item.CreationTimeUtc.Ticks -and
        $mark.modified -eq [long]$item.LastWriteTimeUtc.Ticks) 'PROBE_MARK'
    Assert-StockChainRepeat $parents
    Need (Test-EqualMark $mark (Get-StockMark $path $false)) 'PROBE_REPEAT'
    $stage = Get-GuiProbeStatus $true $true 'ITEM' $false $false $true $true $true $true
    Need (Exact $stage 'PRESENT_ORDINARY') 'PROBE_UNKNOWN'
    $script:gui.probeMarks += $script:state.markCalls - $markStart
    Need ($script:gui.probeMarks -le 428 -and $script:state.markCalls -le 960) 'PROBE_CAP'
    $script:gui.probeUnknown = $false
    return [ordered]@{state='PRESENT_ORDINARY'; path=$path; chain=$parents; mark=$mark}
}
function Test-GuiHostedMetadataProfile {
    # Distinct exact current event/parent admission is a required future carrier.
    # This profile predicate does not provide event authority or open any stock body.
    return ([OperatingSystem]::IsWindows() -and
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -eq [Runtime.InteropServices.Architecture]::X64 -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq [Runtime.InteropServices.Architecture]::X64 -and
        [Environment]::OSVersion.Version.Build -eq 26100 -and
        (Exact $PSVersionTable.PSVersion.ToString() '7.6.11') -and
        (Exact $env:ImageOS 'win25-vs2026') -and (Exact $env:ImageVersion '20261213.340.1') -and
        (Exact $env:RUNNER_ENVIRONMENT 'github-hosted') -and (Exact $env:RUNNER_OS 'Windows') -and
        (Exact $env:RUNNER_ARCH 'X64') -and (Exact $env:GITHUB_REPOSITORY 'strmt7/FlitzZip') -and
        (Exact $env:GITHUB_WORKSPACE 'D:\a\FlitzZip\FlitzZip'))
}
function Invoke-GuiStock8MetadataProbe {
    # No stock entry except the independently reserved one-shot owner.
    Need ($script:GuiStock8Sticky -is [bool] -and !$script:GuiStock8Sticky -and
        $script:GuiStock8Owner.phase -is [string] -and (Exact $script:GuiStock8Owner.phase 'ENTERED') -and
        $script:GuiStock8Owner.invoked -is [bool] -and !$script:GuiStock8Owner.invoked -and
        (Test-GuiDormantCarrierAdmission)) 'LIVE_ENTRY'
    $script:GuiStock8Owner.invoked=$true
    $script:gui = [ordered]@{probeUnknown=$false;bodyUnknown=$false;ordinal=0;
        lookups=0;probeMarks=0;bodyMarks=0}
    $script:state = [ordered]@{
        phase='GUI_METADATA'; unknown=$false; fileReserved=$false; hashReserved=0; peReserved=$false
        file=$null; digestRaw=$null; digestGit1=$null; digestGit256=$null; buffer=$null; peBody=$null
        fileReads=0L; bytesRead=0L; namedBytes=0L; closeFiles=0; closeHashes=0; peParsed=0; peBytes=0L
        readAttempts=0L; requestedBytes=0L
        directories=0; roles=0; directoryHolds=0; roleOrdinal=0; markCalls=0
        start=[Diagnostics.Stopwatch]::StartNew()
    }
    try {
        Need (Test-GuiHostedMetadataProfile) 'HOST_PROFILE'
        $p = [Environment]::ProcessPath
        $sma = [System.Management.Automation.PSObject].Assembly.Location
        Need (Test-AbiRuntimeProfile $p $sma) 'HOST_RUNTIME'
        $capacity = Get-AbiHostedCapacity
        Need ($capacity.maxCpu -le 40 -and $capacity.freeKiB -ge 4194304L) 'HOST_RESOURCE'
        $roots = @('C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include'
            'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\ucrt'
            'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared'
            'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um')
        $roles = @([ordered]@{role='GUI_DIRECT_MEMORY';leaf='memory';indices=@(0,1,2,3)}
            [ordered]@{role='GUI_DIRECT_OPTIONAL';leaf='optional';indices=@(0,1,2,3)}
            [ordered]@{role='GUI_DIRECT_PROCESS_H';leaf='process.h';indices=@(0,1,2,3)}
            [ordered]@{role='GUI_DIRECT_STRING';leaf='string';indices=@(0,1,2,3)}
            [ordered]@{role='GUI_DIRECT_THREAD';leaf='thread';indices=@(0,1,2,3)}
            [ordered]@{role='GUI_DIRECT_VARIANT';leaf='variant';indices=@(0,1,2,3)}
            [ordered]@{role='GUI_SDK_WINUSER_H';leaf='winuser.h';indices=@(3)}
            [ordered]@{role='GUI_SDK_WINGDI_H';leaf='wingdi.h';indices=@(3)})
        $records = [Collections.Generic.List[object]]::new(8)
        foreach ($role in $roles) {
            $script:gui.ordinal++
            $script:state.roleOrdinal = $script:gui.ordinal
            $probe = {
                param([int]$index)
                Need (!$script:gui.probeUnknown -and !$script:gui.bodyUnknown -and
                    !$script:state.unknown) 'PROBE_IDLE'
                $script:gui.probeUnknown = $true
                Get-GuiStockProbe $roots[$index] $role.leaf
            }
            $selection = Resolve-GuiStockRole ([int[]]$role.indices) $probe
            if (Exact $selection.verdict 'HELD_UNKNOWN') {
                $script:gui.probeUnknown = $true
                throw [InvalidOperationException]::new('PROBE_UNKNOWN')
            }
            if (!(Exact $selection.verdict 'UNIQUE')) {
                return [ordered]@{state='KNOWN_REFUSAL'; code=78; ordinal=$script:gui.ordinal;
                    reason=$selection.verdict; successor=$false; raw='NO'}
            }
            $selected = $selection.selected
            Need (!$script:gui.probeUnknown -and !$script:gui.bodyUnknown -and !$script:state.unknown) 'BODY_IDLE'
            # The exact repeated selected mark is already independently known.
            $bodyAdmission = Get-GuiBodyStatus $selected.mark.bytes $true $false $false $false
            if (Exact $bodyAdmission 'KNOWN_ROLE_REFUSED') {
                return [ordered]@{state='KNOWN_REFUSAL'; code=78; ordinal=$script:gui.ordinal;
                    reason='BODY_EXTENT'; successor=$false;raw='NO'}
            }
            Need (Exact $bodyAdmission 'BODY_ADMITTED') 'BODY_PLAN'
            $depth=Get-GuiRootDepth $roots[$selection.selectedRoot]
            Need ($selected.chain.Count -eq $depth -and
                $script:state.namedBytes -le (16777216L - $selected.mark.bytes) -and
                $script:state.bytesRead -le (33554432L - 2L*$selected.mark.bytes) -and
                $script:gui.bodyMarks -le (418-5*$depth-6) -and
                $script:state.markCalls -le (960-5*$depth-6)) 'BODY_CAP'
            $newRole = [ordered]@{role=$role.role;path=$selected.path;bytes=0L;sha='';git1='';git256='';
                version='';cap=2097152L;peKind='NONE';selectedChain=$selected.chain;selectedMark=$selected.mark}
            $script:gui.bodyUnknown = $true
            $markStart = $script:state.markCalls
            $result = Read-GuiSelectedStock $newRole
            $script:gui.bodyMarks += $script:state.markCalls - $markStart
            Need (!$script:state.unknown -and !$script:state.fileReserved -and $script:state.hashReserved -eq 0 -and
                !$script:state.peReserved -and $null -eq $script:state.file -and
                $null -eq $script:state.peBody -and $null -eq $script:state.buffer -and
                $null -eq $script:state.digestRaw -and $null -eq $script:state.digestGit1 -and
                $null -eq $script:state.digestGit256 -and
                $script:gui.bodyMarks -le 418 -and $script:state.markCalls -le 960 -and
                $result -is [Collections.IDictionary] -and (Exact $result.role $role.role) -and
                $result.bytes -is [long] -and $result.bytes -eq $selected.mark.bytes -and
                $result.oldPin -is [bool] -and !$result.oldPin -and
                $result.pinMatch -is [bool] -and !$result.pinMatch -and
                $result.versionMatch -is [bool] -and $result.versionMatch -and
                $null -eq $result.pe -and $result.sha256 -is [string] -and $result.sha256 -cmatch '\A[0-9a-f]{64}\z' -and
                $result.git1 -is [string] -and $result.git1 -cmatch '\A[0-9a-f]{40}\z' -and
                $result.git256 -is [string] -and $result.git256 -cmatch '\A[0-9a-f]{64}\z') 'BODY_RECEIPT'
            Need ((Exact (Get-GuiBodyStatus $result.bytes $true $true $true $result.closeKnown) 'KNOWN_METADATA') -and
                $script:state.closeFiles -eq $script:gui.ordinal -and
                $script:state.closeHashes -eq 6*$script:gui.ordinal -and
                $script:state.fileReads -eq 2*$script:gui.ordinal -and
                $script:state.roles -eq $script:gui.ordinal) 'BODY_RECEIPT'
            $script:gui.bodyUnknown = $false
            $records.Add([ordered]@{ordinal=$script:gui.ordinal;role=$role.role;root=$selection.selectedRoot;
                bytes=$result.bytes;sha256=$result.sha256;git1=$result.git1;git256=$result.git256;
                oldPin=$false;pinMatch=$false;closeKnown=$true})
        }
        Need ($records.Count -eq 8 -and $script:gui.lookups -eq 26 -and
            $script:state.bytesRead -eq 2L*$script:state.namedBytes -and
            $script:state.namedBytes -le 16777216L -and $script:state.bytesRead -le 33554432L -and
            $script:state.closeFiles -eq 8 -and $script:state.closeHashes -eq 48 -and
            $script:state.fileReads -eq 16 -and $script:state.peParsed -eq 0 -and $script:state.peBytes -eq 0L -and
            $script:state.readAttempts -ge 32L -and $script:state.readAttempts -le 528L -and
            $script:state.requestedBytes -eq ($script:state.bytesRead+16L) -and
            $script:state.requestedBytes -le 33554448L -and
            !$script:gui.probeUnknown -and !$script:gui.bodyUnknown -and !$script:state.unknown) 'FINAL_RECEIPT'
        $receipt = [ordered]@{state='KNOWN_METADATA';code=0;roles=8;lookups=26;
            namedBytes=$script:state.namedBytes;readBytes=$script:state.bytesRead;
            probeMarks=$script:gui.probeMarks;bodyMarks=$script:gui.bodyMarks;files=8;hashes=48;reads=16;
            readAttempts=$script:state.readAttempts;requestedBytes=$script:state.requestedBytes;
            records=$records.ToArray();stock='METADATA_ONLY';compiler='NO';pe='NO';raw='NO'}
        Assert-AbiStageATime
        $rendered = ConvertTo-Json -InputObject $receipt -Compress -Depth 6
        Need ($rendered -is [string] -and $rendered.Length -lt 4096 -and $rendered -cmatch '\A[\x20-\x7e]+\z') 'FINAL_CAP'
        return $receipt
    } catch {
        # No cleanup, retry, successor, raw path or exception body.
        if ($script:gui.probeUnknown -or $script:gui.bodyUnknown -or $script:state.unknown) {
            return [ordered]@{state='HELD_UNKNOWN';code=79;ordinal=$script:gui.ordinal;successor=$false;raw='NO'}
        }
        return [ordered]@{state='KNOWN_REFUSAL';code=78;ordinal=$script:gui.ordinal;
            reason='ADMISSION';successor=$false;raw='NO'}
    }
}

# Exact original existing primitive spans (private, original tracked source unchanged).
function Need([bool]$Ok, [string]$Reason) {
    if (!$Ok) { throw [InvalidOperationException]::new($Reason) }
}
function Exact([string]$A, [string]$B) {
    return [String]::Equals($A, $B, [StringComparison]::Ordinal)
}
function Test-AbiRuntimeProfile([object]$ProcessPath, [object]$SmaLocation) {
    if ($ProcessPath -isnot [string] -or $SmaLocation -isnot [string]) { return $false }
    return (((Exact $ProcessPath 'C:\Program Files\PowerShell\7\pwsh.exe') -or
        (Exact $ProcessPath 'C:\Program Files\PowerShell\7\pwsh.EXE')) -and
        (Exact $SmaLocation 'C:\Program Files\PowerShell\7\System.Management.Automation.dll'))
}
function Test-ExactMember([string]$Value, [string[]]$Names) {
    foreach ($name in $Names) { if (Exact $Value $name) { return $true } }
    return $false
}
function Hex([byte[]]$Bytes) {
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Bytes)).ToLowerInvariant()
}
function Test-StockPath([string]$Path) {
    if (Exact $Path 'C:\') { return $true }
    if ($Path.Length -lt 4 -or $Path.Length -gt 240 -or
        $Path -cnotmatch '\AC:\\[A-Za-z0-9_.() -]+(?:\\[A-Za-z0-9_.() -]+)*\z') { return $false }
    foreach ($part in $Path.Substring(3).Split('\')) {
        if ($part.Length -gt 63 -or $part.StartsWith(' ') -or $part.EndsWith(' ') -or
            $part.EndsWith('.') -or $part -in @('.', '..')) { return $false }
        $base = $part.Split('.')[0].TrimEnd(' ')
        if ($base -match '\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\z') { return $false }
    }
    return $true
}
function Test-WriteMask([long]$Mask, [bool]$Allow, [bool]$InheritOnly, [string]$Class) {
    return (!$Allow -or $InheritOnly -or ($Mask -band 0x500d0156L) -eq 0L -or
        (Test-ExactMember $Class @('SYSTEM', 'ADMIN', 'INSTALLER')))
}
function Assert-AbiStageATime {
    Need ($script:GuiStock8Sticky -is [bool] -and !$script:GuiStock8Sticky -and
        $script:GuiStock8Owner.phase -is [string] -and (Exact $script:GuiStock8Owner.phase 'ENTERED') -and
        $script:GuiStock8Owner.invoked -is [bool] -and $script:GuiStock8Owner.invoked) 'LIVE_STICKY'
    Need ($script:state.start.ElapsedMilliseconds -lt 120000L) 'TIME'
}
function Get-SidClass([string]$Sid) {
    if (Exact $Sid 'S-1-5-18') { return 'SYSTEM' }
    if (Exact $Sid 'S-1-5-32-544') { return 'ADMIN' }
    if (Exact $Sid 'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464') {
        return 'INSTALLER'
    }
    return 'OTHER'
}
function Get-StockMark([string]$Path, [bool]$Directory) {
    Assert-AbiStageATime
    Need ((Test-StockPath $Path) -and $script:state.markCalls -lt 1200) 'MARK_CAP'
    $script:state.markCalls++
    $item = Microsoft.PowerShell.Management\Get-Item -LiteralPath $Path -Force -ErrorAction Stop
    Assert-AbiStageATime
    Need ($null -ne $item -and (Exact $item.FullName $Path) -and
        $item.PSIsContainer -eq $Directory) 'NAMED_KIND'
    $attributes = [long]$item.Attributes
    Need (($attributes -band 0x455640L) -eq 0L) 'NAMED_ATTR'
    if (!$Directory) {
        $link = $item.PSObject.Properties['LinkType']
        Need ($null -ne $link -and [string]::IsNullOrEmpty([string]$link.Value)) 'NAMED_ALIAS'
    }
    $acl = Microsoft.PowerShell.Security\Get-Acl -LiteralPath $Path -ErrorAction Stop
    Assert-AbiStageATime
    $raw = $acl.GetSecurityDescriptorBinaryForm()
    Need ($raw -is [byte[]] -and $raw.Length -gt 0 -and $raw.Length -le 65536) 'ACL_EXTENT'
    $descriptor = [Security.AccessControl.RawSecurityDescriptor]::new($raw, 0)
    Need ($descriptor.BinaryLength -eq $raw.Length -and $null -ne $descriptor.Owner -and
        $null -ne $descriptor.DiscretionaryAcl -and $descriptor.DiscretionaryAcl.Count -le 128 -and
        ($descriptor.ControlFlags -band
            [Security.AccessControl.ControlFlags]::DiscretionaryAclPresent) -ne 0) 'ACL_SHAPE'
    $owner = $acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    Need (Exact $owner $descriptor.Owner.Value) 'ACL_OWNER_VIEW'
    $rules = $acl.GetAccessRules($true, $true, [Security.Principal.SecurityIdentifier])
    Need ($null -ne $rules -and $rules.Count -le 128) 'ACL_COUNT'
    $rawOther = 0; $projectedOther = 0; [long]$rawMask = 0; [long]$projectedMask = 0
    foreach ($ace in $descriptor.DiscretionaryAcl) {
        Need ($ace -is [Security.AccessControl.CommonAce] -and !$ace.IsCallback -and
            $null -ne $ace.SecurityIdentifier -and ([int]$ace.AceFlags -band 0xe0) -eq 0 -and
            $ace.AceQualifier -in @([Security.AccessControl.AceQualifier]::AccessAllowed,
                [Security.AccessControl.AceQualifier]::AccessDenied)) 'ACL_ACE'
        $allow = $ace.AceQualifier -eq [Security.AccessControl.AceQualifier]::AccessAllowed
        $inheritOnly = ($ace.AceFlags -band [Security.AccessControl.AceFlags]::InheritOnly) -ne 0
        $mask = [long]$ace.AccessMask -band 0xffffffffL
        if (!(Test-WriteMask $mask $allow $inheritOnly (Get-SidClass $ace.SecurityIdentifier.Value))) {
            $rawOther++; $rawMask = $rawMask -bor ($mask -band 0x500d0156L)
        }
    }
    foreach ($rule in $rules) {
        Need ($rule.IdentityReference -is [Security.Principal.SecurityIdentifier] -and
            $rule.AccessControlType -in @([Security.AccessControl.AccessControlType]::Allow,
                [Security.AccessControl.AccessControlType]::Deny)) 'ACL_RULE'
        $allow = $rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow
        $inheritOnly = ($rule.PropagationFlags -band
            [Security.AccessControl.PropagationFlags]::InheritOnly) -ne 0
        $mask = [long]$rule.FileSystemRights -band 0xffffffffL
        if (!(Test-WriteMask $mask $allow $inheritOnly (Get-SidClass $rule.IdentityReference.Value))) {
            $projectedOther++; $projectedMask = $projectedMask -bor ($mask -band 0x500d0156L)
        }
    }
    Need ($rawOther -eq $projectedOther -and $rawMask -eq $projectedMask) 'ACL_VIEW'
    $ownerClass = Get-SidClass $owner
    $length = -1L; $modified = [long]$item.LastWriteTimeUtc.Ticks
    if (!$Directory) { $length = [long]$item.Length }
    return [ordered]@{
        path = $item.FullName; attributes = $attributes; created = [long]$item.CreationTimeUtc.Ticks
        modified = $modified; bytes = $length; owner = $owner; acl = (Hex $raw)
        ownerClass = $ownerClass; other = $rawOther; mask = $rawMask
        fence = (($rawOther -eq 0) -and (Test-ExactMember $ownerClass @('SYSTEM', 'ADMIN', 'INSTALLER')))
    }
}
function Test-EqualMark($A, $B) {
    return ((Exact $A.path $B.path) -and $A.attributes -eq $B.attributes -and
        $A.created -eq $B.created -and $A.modified -eq $B.modified -and $A.bytes -eq $B.bytes -and
        (Exact $A.owner $B.owner) -and (Exact $A.acl $B.acl) -and
        (Exact $A.ownerClass $B.ownerClass) -and $A.other -eq $B.other -and
        $A.mask -eq $B.mask -and $A.fence -eq $B.fence)
}
function Get-StockChain([string]$Path) {
    Need ((Test-StockPath $Path) -and !(Exact $Path 'C:\')) 'CHAIN_PATH'
    $parts = $Path.Substring(3).Split('\')
    Need ($parts.Count -ge 1 -and $parts.Count -le 16) 'CHAIN_CAP'
    $result = [Collections.Generic.List[object]]::new(17)
    $prefix = 'C:\'
    $result.Add((Get-StockMark $prefix $true))
    foreach ($part in $parts) {
        $prefix = [IO.Path]::Combine($prefix, $part)
        $result.Add((Get-StockMark $prefix $true))
    }
    return ,$result.ToArray()
}
function Assert-StockChainRepeat($Before) {
    Need ($Before.Count -ge 2 -and $Before.Count -le 17) 'CHAIN_CAP'
    $after = Get-StockChain $Before[-1].path
    Need ($after.Count -eq $Before.Count) 'CHAIN_REPEAT'
    for ($i = 0; $i -lt $after.Count; $i++) {
        Need (Test-EqualMark $Before[$i] $after[$i]) 'CHAIN_REPEAT'
    }
}
function Get-AbiHostedCapacity {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    [long]$peakCpu = 0
    [long]$lowestFree = [long]::MaxValue
    for ($i = 0; $i -lt 2; $i++) {
        Assert-AbiStageATime
        $cpu = @(CimCmdlets\Get-CimInstance -ClassName Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'" -OperationTimeoutSec 5 -ErrorAction Stop)
        Assert-AbiStageATime
        $os = @(CimCmdlets\Get-CimInstance -ClassName Win32_OperatingSystem -OperationTimeoutSec 5 -ErrorAction Stop)
        Assert-AbiStageATime
        Need ($clock.ElapsedMilliseconds -lt 24000L -and $cpu.Count -eq 1 -and $os.Count -eq 1 -and
            (Exact $cpu[0].Name '_Total') -and (Exact $os[0].BuildNumber '26100') -and
            $cpu[0].PercentProcessorTime -is [uint64] -and $cpu[0].PercentProcessorTime -le 40UL -and
            $os[0].FreePhysicalMemory -is [uint64] -and $os[0].TotalVisibleMemorySize -is [uint64] -and
            $os[0].FreePhysicalMemory -ge 4194304UL -and
            $os[0].FreePhysicalMemory -le $os[0].TotalVisibleMemorySize -and
            $os[0].TotalVisibleMemorySize -le [long]::MaxValue) 'HOST_RESOURCE'
        $peakCpu = [Math]::Max($peakCpu, [long]$cpu[0].PercentProcessorTime)
        $lowestFree = [Math]::Min($lowestFree, [long]$os[0].FreePhysicalMemory)
    }
    return [ordered]@{maxCpu=$peakCpu; freeKiB=$lowestFree}
}
function Read-AbiStockDigest([long]$Length, [bool]$Capture) {
    Assert-AbiStageATime
    Need ($script:state.unknown -and $script:state.fileReserved -and $null -ne $script:state.file -and
        $script:state.hashReserved -eq 0 -and $null -eq $script:state.digestRaw -and
        $null -eq $script:state.digestGit1 -and $null -eq $script:state.digestGit256 -and
        $null -eq $script:state.buffer -and $Length -gt 0L -and
        $Length -le (134217728L - $script:state.bytesRead)) 'HASH_CAP'
    if ($Capture) {
        Need (!$script:state.peReserved -and $null -eq $script:state.peBody -and
            $Length -le 12683576L) 'PE_BODY_CAP'
        $script:state.peReserved = $true
        $script:state.peBody = [byte[]]::new([int]$Length)
    }
    $script:state.hashReserved = 1
    $script:state.digestRaw = [Security.Cryptography.IncrementalHash]::CreateHash(
        [Security.Cryptography.HashAlgorithmName]::SHA256)
    Assert-AbiStageATime
    $script:state.hashReserved = 2
    $script:state.digestGit1 = [Security.Cryptography.IncrementalHash]::CreateHash(
        [Security.Cryptography.HashAlgorithmName]::SHA1)
    Assert-AbiStageATime
    $script:state.hashReserved = 3
    $script:state.digestGit256 = [Security.Cryptography.IncrementalHash]::CreateHash(
        [Security.Cryptography.HashAlgorithmName]::SHA256)
    Assert-AbiStageATime
    Need ($null -ne $script:state.digestRaw -and $script:state.digestRaw.GetType() -eq [Security.Cryptography.IncrementalHash] -and
        $null -ne $script:state.digestGit1 -and $script:state.digestGit1.GetType() -eq [Security.Cryptography.IncrementalHash] -and
        $null -ne $script:state.digestGit256 -and $script:state.digestGit256.GetType() -eq [Security.Cryptography.IncrementalHash] -and
        (-not [Object]::ReferenceEquals($script:state.digestRaw, $script:state.digestGit1)) -and
        (-not [Object]::ReferenceEquals($script:state.digestRaw, $script:state.digestGit256)) -and
        (Exact (Get-GuiOwnerJoin (-not [Object]::ReferenceEquals($script:state.digestGit1, $script:state.digestGit256))) 'KNOWN_METADATA')) 'HASH_OWNER'
    [byte[]]$head = [Text.Encoding]::ASCII.GetBytes(
        'blob ' + $Length.ToString([Globalization.CultureInfo]::InvariantCulture) + [char]0)
    Need ($head.Length -ge 7 -and $head.Length -le 32 -and $head[-1] -eq 0) 'HASH_FRAME'
    $script:state.digestGit1.AppendData($head)
    Assert-AbiStageATime
    $script:state.digestGit256.AppendData($head)
    Assert-AbiStageATime
    $script:state.buffer = [byte[]]::new(65536)
    $script:state.file.Position = 0L
    [long]$left = $Length
    [long]$at = 0
    while ($left -gt 0L) {
        Assert-AbiStageATime
        [int]$want = [int][Math]::Min(65536L, $left)
        Need ($script:state.readAttempts -lt 528L -and $script:state.requestedBytes -le (33554448L-$want)) 'READ_PRECHARGE'
        $script:state.readAttempts++; $script:state.requestedBytes += $want
        $got = $script:state.file.Read($script:state.buffer, 0, $want)
        Assert-AbiStageATime
        Need (Exact (Get-GuiReadDecision $want $got $false) 'KNOWN_METADATA') 'FILE_READ'
        $script:state.digestRaw.AppendData($script:state.buffer, 0, $got)
        Assert-AbiStageATime
        $script:state.digestGit1.AppendData($script:state.buffer, 0, $got)
        Assert-AbiStageATime
        $script:state.digestGit256.AppendData($script:state.buffer, 0, $got)
        Assert-AbiStageATime
        if ($Capture) {
            Need ($at -le $Length -and $got -le ($Length - $at)) 'PE_BODY_CAP'
            [Array]::Copy($script:state.buffer, 0, $script:state.peBody, [int]$at, $got)
        }
        $at += $got
        $left -= $got
    }
    Assert-AbiStageATime
    Need ($at -eq $Length -and $script:state.readAttempts -lt 528L -and
        $script:state.requestedBytes -lt 33554448L) 'EOF_PRECHARGE'
    $script:state.readAttempts++; $script:state.requestedBytes++
    $eof=$script:state.file.ReadByte()
    Assert-AbiStageATime
    Need ((Exact (Get-GuiReadDecision ([int]1) $eof $true) 'KNOWN_METADATA') -and
        $script:state.file.Position -eq $Length -and $script:state.file.Length -eq $Length) 'FILE_EOF'
    [byte[]]$h0 = $script:state.digestRaw.GetHashAndReset()
    Assert-AbiStageATime
    [byte[]]$h1 = $script:state.digestGit1.GetHashAndReset()
    Assert-AbiStageATime
    [byte[]]$h2 = $script:state.digestGit256.GetHashAndReset()
    Assert-AbiStageATime
    Need ($h0.Length -eq 32 -and $h1.Length -eq 20 -and $h2.Length -eq 32) 'HASH_SHAPE'
    $pin = [ordered]@{sha256=[Convert]::ToHexString($h0).ToLowerInvariant();
        git1=[Convert]::ToHexString($h1).ToLowerInvariant();
        git256=[Convert]::ToHexString($h2).ToLowerInvariant()}
    Need ((@($script:state.digestGit256.Dispose())).Count -eq 0) 'HASH_DISPOSE'
    Assert-AbiStageATime
    $script:state.digestGit256 = $null
    $script:state.hashReserved = 2
    $script:state.closeHashes++
    Need ((@($script:state.digestGit1.Dispose())).Count -eq 0) 'HASH_DISPOSE'
    Assert-AbiStageATime
    $script:state.digestGit1 = $null
    $script:state.hashReserved = 1
    $script:state.closeHashes++
    Need ((@($script:state.digestRaw.Dispose())).Count -eq 0) 'HASH_DISPOSE'
    Assert-AbiStageATime
    $script:state.digestRaw = $null
    $script:state.hashReserved = 0
    $script:state.closeHashes++
    [Array]::Clear($script:state.buffer)
    $script:state.buffer = $null
    [Array]::Clear($head)
    $script:state.fileReads++
    $script:state.bytesRead += $Length
    return $pin
}
function Read-GuiSelectedStock($Role) {
    Assert-AbiStageATime
    Need (!$script:state.unknown -and !$script:state.fileReserved -and
        $script:state.hashReserved -eq 0 -and !$script:state.peReserved -and
        $null -eq $script:state.peBody -and $null -eq $script:state.file) 'FILE_IDLE'
    $parent = [IO.Path]::GetDirectoryName($Role.path)
    $chain = Get-StockChain $parent
    Need ($chain[-1].fence) 'FILE_PARENT_ACL'
    $before = Get-StockMark $Role.path $false
    Need ((Test-GuiSelectedChain $Role.selectedChain $chain) -and
        (Test-EqualMark $Role.selectedMark $before)) 'SELECTED_MARK_JOIN'
    Need ($before.fence -and $before.bytes -gt 0L -and $before.bytes -le $Role.cap -and
        $before.bytes -le (66897869L - $script:state.namedBytes) -and
        (2L * $before.bytes) -le (134217728L - $script:state.bytesRead)) 'FILE_LEAF'
    $known = $Role.bytes -gt 0L
    Need ((!$known) -or ($Role.bytes -eq $before.bytes)) 'PRIOR_EXTENT'
    $capture = !(Exact $Role.peKind 'NONE')
    Need ((!$capture) -or ($known -and $before.bytes -le 12683576L)) 'PE_BODY_CAP'
    Assert-StockChainRepeat $chain
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $script:state.namedBytes += $before.bytes
    $script:state.fileReserved = $true
    $script:state.unknown = $true
    $script:state.file = [IO.File]::Open($Role.path, [IO.FileMode]::Open,
        [IO.FileAccess]::Read, [IO.FileShare]::Read)
    Assert-AbiStageATime
    Need ($null -ne $script:state.file -and $script:state.file.GetType() -eq [IO.FileStream] -and $script:state.file.CanRead -and
        !$script:state.file.CanWrite -and $script:state.file.CanSeek -and
        (Exact $script:state.file.Name $Role.path) -and
        $script:state.file.Length -eq $before.bytes) 'FILE_HELD'
    Assert-StockChainRepeat $chain
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $first = Read-AbiStockDigest $before.bytes $capture
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $second = Read-AbiStockDigest $before.bytes $false
    Need ((Exact $first.sha256 $second.sha256) -and (Exact $first.git1 $second.git1) -and
        (Exact $first.git256 $second.git256)) 'FILE_HASH_REPEAT'
    $versionMatch = $true
    if (!(Exact $Role.version '')) {
        $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($Role.path)
        $versionMatch = Exact $version.FileVersion $Role.version
    }
    Assert-StockChainRepeat $chain
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $closed=@($script:state.file.Dispose())
    Assert-AbiStageATime
    $canRead=$script:state.file.CanRead; $canWrite=$script:state.file.CanWrite; $canSeek=$script:state.file.CanSeek
    Assert-StockChainRepeat $chain
    $post=Test-EqualMark $before (Get-StockMark $Role.path $false)
    Need (Exact (Get-GuiCloseDecision ($closed.Count -eq 0) $canRead $canWrite $canSeek $post) 'KNOWN_METADATA') 'FILE_POST_CLOSE'
    Assert-AbiStageATime
    $script:state.file = $null
    $script:state.fileReserved = $false
    $script:state.closeFiles++
    $script:state.unknown = $false
    $pinMatch = $known -and $Role.bytes -eq $before.bytes -and (Exact $Role.sha $first.sha256)
    if (!(Exact $Role.git1 '')) {
        $pinMatch = $pinMatch -and (Exact $Role.git1 $first.git1) -and (Exact $Role.git256 $first.git256)
    }
    $script:state.roles++
    $pe = $null
    if ($capture) {
        Need ($script:state.peReserved -and $script:state.peBody -is [byte[]] -and
            $script:state.peBody.Length -eq $before.bytes -and !$script:state.fileReserved -and
            !$script:state.unknown -and $script:state.hashReserved -eq 0) 'PE_BODY_OWNER'
        try {
            Need ($pinMatch) 'PRIOR_PIN'
            Need ($versionMatch) 'PRIOR_VERSION'
            Need (Exact (Hex $script:state.peBody) $first.sha256) 'PE_BODY_HASH'
            Assert-AbiStageATime
            $pe = Read-AbiPeRecord $script:state.peBody (Exact $Role.peKind 'DLL')
            Assert-AbiStageATime
            $script:state.peParsed++
            $script:state.peBytes += $before.bytes
        } finally {
            # No file or digest owner remains. Pure metadata refusal has
            # no external owner cleanup, successor, or raw body output.
            [Array]::Clear($script:state.peBody)
            $script:state.peBody = $null
            $script:state.peReserved = $false
        }
    }
    return [ordered]@{role=$Role.role; bytes=$before.bytes; sha256=$first.sha256;
        git1=$first.git1; git256=$first.git256; oldPin=$known; pinMatch=$pinMatch;
        versionMatch=$versionMatch; closeKnown=$true; pe=$pe}
}
