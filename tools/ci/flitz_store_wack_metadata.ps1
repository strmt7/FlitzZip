param([switch]$MetadataOnly)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
Set-StrictMode -Version Latest
$samples=[Collections.Generic.List[object]]::new()
function Need([bool]$ok,[string]$why){if(!$ok){throw [InvalidOperationException]::new($why)}}
function Gate([string]$label){
 $cpu=@(Get-CimInstance -ClassName Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'" -Property PercentProcessorTime)
 $mem=@(Get-CimInstance -ClassName Win32_OperatingSystem -Property FreePhysicalMemory)
 Need ($cpu.Count-eq1 -and $mem.Count-eq1) 'GATE_SHAPE'
 $rawLoad=$cpu[0].PercentProcessorTime;$rawFree=$mem[0].FreePhysicalMemory
 Need ($null-ne$rawLoad -and $null-ne$rawFree -and ($rawLoad-is[uint16] -or $rawLoad-is[uint32] -or $rawLoad-is[uint64]) -and ($rawFree-is[uint16] -or $rawFree-is[uint32] -or $rawFree-is[uint64])) 'GATE_NUMERIC_TYPE'
 Need ($rawLoad-le100 -and $rawFree-le[long]::MaxValue) 'GATE_NUMERIC_RANGE'
 $load=[int]$rawLoad;$free=[long]$rawFree
 $samples.Add([ordered]@{phase=$label;cpuPercent=$load;freeKiB=$free;limit=40})
 Need ($load-ge0 -and $load-le40 -and $free-ge12582912L) 'RESOURCE_HOLD'
}
$script:acquireUnknown=$false
$script:retireUnknown=$false
$script:retireOwner=$null
$script:knownClose=0
$script:uncertain=$null
$rows=[Collections.Generic.List[object]]::new()
$script:stage='INITIAL'
function Close-WackOwner($owner){
    Need ($null-ne$owner -and -not $script:acquireUnknown -and -not $script:retireUnknown -and
          $null-eq$script:retireOwner) 'OWNER_STATE'
    # Retain exact known owner before the sole retirement attempt. On throw,
    # retain this slot and unknown state; no retry or next owner is admitted.
    $script:retireOwner=$owner
    $script:retireUnknown=$true
    $script:retireOwner.Dispose()
    $script:retireUnknown=$false
    $script:retireOwner=$null
    $script:knownClose+=1
}
function Attr([string]$path){
    try{return [pscustomobject]@{present=$true;bits=[IO.File]::GetAttributes($path)}}
    catch [IO.FileNotFoundException]{return [pscustomobject]@{present=$false;bits=$null}}
    catch [IO.DirectoryNotFoundException]{return [pscustomobject]@{present=$false;bits=$null}}
}
function Get-WackDirectoryMark([string]$path){
    $x=Attr $path
    if(-not $x.present){return [pscustomobject]@{present=$false;stamp=$null}}
    Need (($x.bits-band[IO.FileAttributes]::Directory)-ne0 -and
          ($x.bits-band[IO.FileAttributes]::ReparsePoint)-eq0) 'PARENT_ATTR'
    $f=[IO.DirectoryInfo]::new($path);$f.Refresh()
    Need ($f.Exists -and [string]::Equals($f.FullName,$path,[StringComparison]::OrdinalIgnoreCase)) 'PARENT_MARK'
    return [pscustomobject]@{present=$true;stamp=($x.bits.ToString()+'|'+$f.CreationTimeUtc.Ticks.ToString()+'|'+$f.LastWriteTimeUtc.Ticks.ToString())}
}
function Get-WackFileMark([string]$path){
    $a=Attr $path
    if(-not $a.present){return [pscustomobject]@{present=$false;stamp=$null;bytes=0L}}
    Need (($a.bits-band[IO.FileAttributes]::Directory)-eq0 -and
          ($a.bits-band[IO.FileAttributes]::ReparsePoint)-eq0) 'LEAF_ATTR'
    $f=[IO.FileInfo]::new($path);$f.Refresh()
    Need ($f.Exists -and [string]::Equals($f.FullName,$path,[StringComparison]::OrdinalIgnoreCase) -and
          $f.Length-gt0 -and $f.Length-le4194304L) 'LEAF_MARK'
    return [pscustomobject]@{present=$true;bytes=[long]$f.Length;
        stamp=($a.bits.ToString()+'|'+$f.Length.ToString()+'|'+$f.CreationTimeUtc.Ticks.ToString()+'|'+$f.LastWriteTimeUtc.Ticks.ToString())}
}
function Read-Exact([IO.FileStream]$s,[int]$n){
    Need ($n-gt0 -and $n-le4194304 -and $s.Length-eq$n) 'HELD_GEOMETRY'
    $s.Position=0
    $b=[byte[]]::new($n);$off=0
    while($off-lt$n){
        $count=[Math]::Min(65536,$n-$off)
        $v=$s.Read($b,$off,$count)
        Need ($v-gt0 -and $v-le$count) 'HELD_READ'
        $off+=$v
    }
    Need ($s.ReadByte()-eq-1 -and $s.Length-eq$n) 'HELD_EOF'
    return ,$b
}
function Get-WackPeKind([byte[]]$b){
    Need ($b.Length-ge64 -and [BitConverter]::IsLittleEndian -and $b[0]-eq77 -and $b[1]-eq90) 'PE_GEOMETRY'
    $off=[BitConverter]::ToUInt32($b,60)
    Need ($off-ge64 -and $off-le($b.Length-26)) 'PE_GEOMETRY'
    $i=[int]$off
    Need ([BitConverter]::ToUInt32($b,$i)-eq17744) 'PE_GEOMETRY'
    $machine=[BitConverter]::ToUInt16($b,$i+4)
    $optionalSize=[BitConverter]::ToUInt16($b,$i+20)
    Need ($optionalSize-ge2 -and $optionalSize-le($b.Length-$i-24)) 'PE_GEOMETRY'
    $magic=[BitConverter]::ToUInt16($b,$i+24)
    if($machine-eq332 -and $magic-eq267){return 'PE32_X86'}
    if($machine-eq34404 -and $magic-eq523){return 'PE32_PLUS_X64'}
    if($machine-eq43620 -and $magic-eq523){return 'PE32_PLUS_ARM64'}
    return 'PE_OTHER_UNASSESSED'
}
function Get-WackRoleObservation($r){
    $before=Get-WackFileMark $r.path
    if(-not $before.present){return [ordered]@{role=$r.role;state='ABSENT_LEAF';bytes=0;sha256='NONE';pe='NONE'}}
    $stream=$null
    try{
        $script:acquireUnknown=$true
        $candidate=[IO.FileStream]::new($r.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        if($null-eq$candidate -or $candidate.GetType()-ne[IO.FileStream]){$script:uncertain=$candidate;throw [InvalidOperationException]::new('OWNER_UNKNOWN')}
        $stream=$candidate;$script:acquireUnknown=$false
        Need ($stream.Length-eq$before.bytes) 'ROLE_EXTENT'
        $a=Read-Exact $stream ([int]$before.bytes)
        $b=Read-Exact $stream ([int]$before.bytes)
        Need ($a-is[byte[]] -and $b-is[byte[]] -and $a.Length-eq$b.Length) 'HELD_ARRAY'
        $h1=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($a)).ToLowerInvariant()
        $h2=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($b)).ToLowerInvariant()
        Need ($h1-ceq$h2) 'HELD_REPEAT'
        $pe=Get-WackPeKind $a
        Need ((Get-WackFileMark $r.path).stamp-ceq$before.stamp) 'MARK_REPEAT'
        $row=[ordered]@{role=$r.role;state='PRESENT_METADATA_ONLY';bytes=$before.bytes;sha256=$h1;pe=$pe}
    }finally{
        if($null-ne$stream){
            Close-WackOwner $stream
            $stream=$null
        }
    }
    Need ((Get-WackFileMark $r.path).stamp-ceq$before.stamp) 'POST_MARK'
    return $row
}
function Get-WackSessionPoint {
    $p=$null;$id=$null
    try{
        $script:acquireUnknown=$true
        $candidate=[Diagnostics.Process]::GetCurrentProcess()
        if($null-eq$candidate -or $candidate.GetType()-ne[Diagnostics.Process]){$script:uncertain=$candidate;throw [InvalidOperationException]::new('OWNER_UNKNOWN')}
        $p=$candidate;$script:acquireUnknown=$false
        $sid=$p.SessionId
        Need ($sid-is[int] -and $sid-ge0) 'SESSION_ID'
        $session=if($sid-eq0){'ZERO'}else{'NONZERO'}
        $interactive=[Environment]::UserInteractive
    }finally{if($null-ne$p){Close-WackOwner $p;$p=$null}}
    try{
        $script:acquireUnknown=$true
        $candidate=[Security.Principal.WindowsIdentity]::GetCurrent()
        if($null-eq$candidate -or $candidate.GetType()-ne[Security.Principal.WindowsIdentity]){$script:uncertain=$candidate;throw [InvalidOperationException]::new('OWNER_UNKNOWN')}
        $id=$candidate;$script:acquireUnknown=$false
        $principal=[Security.Principal.WindowsPrincipal]::new($id)
        $admin=$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    }finally{if($null-ne$id){Close-WackOwner $id;$id=$null}}
    Need ($interactive-is[bool] -and $admin-is[bool]) 'SESSION_TYPE'
    return [ordered]@{processSession=$session;userInteractive=$interactive;adminRole=$admin;
        activeWtsSession='UNASSESSED';effectiveElevation='UNASSESSED';uac='UNASSESSED';display='UNASSESSED'}
}
$parents=[string[]]@('C:\','C:\Program Files (x86)','C:\Program Files (x86)\Windows Kits',
    'C:\Program Files (x86)\Windows Kits\10','C:\Program Files (x86)\Windows Kits\10\App Certification Kit')
$roles=@(
    [pscustomobject]@{role='WACK_APP_CERT';path='C:\Program Files (x86)\Windows Kits\10\App Certification Kit\appcert.exe'},
    [pscustomobject]@{role='WACK_UI';path='C:\Program Files (x86)\Windows Kits\10\App Certification Kit\appcertui.exe'},
    [pscustomobject]@{role='WACK_MAKEAPPX';path='C:\Program Files (x86)\Windows Kits\10\App Certification Kit\makeappx.exe'}
)
$session=$null
try{
    Need ($MetadataOnly.IsPresent) 'EXPLICIT_METADATA_ONLY_REQUIRED'
    Gate 'INITIAL';Start-Sleep -Seconds 2;Gate 'IMMEDIATE'
    $script:stage='HOST'
    Need ($PSVersionTable.PSEdition-ceq'Core' -and $PSVersionTable.PSVersion.Major-eq7 -and
       $PSVersionTable.PSVersion.Minor-eq7 -and $PSVersionTable.PSVersion.Patch-eq0 -and
       [Environment]::Is64BitProcess -and [Environment]::Is64BitOperatingSystem -and [Environment]::OSVersion.Platform-eq[PlatformID]::Win32NT -and
       [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and
       [Runtime.InteropServices.RuntimeInformation]::OSArchitecture-eq[Runtime.InteropServices.Architecture]::X64) 'EXPECTED_HOST_RUNTIME'
    Gate 'PRE_SESSION';$script:stage='SESSION';$session=Get-WackSessionPoint
    Gate 'PRE_PARENT';$script:stage='PARENT';$parentMarks=[Collections.Generic.List[object]]::new()
    $missing=-1
    for($i=0;$i-lt$parents.Count;$i++){
        $m=Get-WackDirectoryMark $parents[$i]
        $parentMarks.Add($m)
        if(-not $m.present){$missing=$i;break}
    }
    if($missing-ge0){
        foreach($r in $roles){$rows.Add([ordered]@{role=$r.role;state='ABSENT_ANCESTOR';ancestorOrdinal=$missing;bytes=0;sha256='NONE';pe='NONE'})}
    }else{
        for($i=0;$i-lt$roles.Count;$i++){
            Gate ('PRE_ROLE_'+$i);$script:stage='ROLE'
            $rows.Add((Get-WackRoleObservation $roles[$i]))
        }
    }
    $script:stage='POST_PARENT'
    for($i=0;$i-lt$parentMarks.Count;$i++){
        $m=Get-WackDirectoryMark $parents[$i]
        Need ($m.present-eq$parentMarks[$i].present -and $m.stamp-ceq$parentMarks[$i].stamp) 'PARENT_REPEAT'
    }
    Gate 'POST'
    Need ($rows.Count-eq3 -and -not $script:acquireUnknown -and -not $script:retireUnknown -and
          $null-eq$script:retireOwner) 'OWNER_FINAL'
    $present=@($rows.Where({$_['state']-ceq'PRESENT_METADATA_ONLY'})).Count
    Need ($script:knownClose-eq(2+$present)) 'OWNER_COUNT'
    $candidate=if($present-eq3){'STOCK_PRESENT_CANDIDATE'}else{'STOCK_INCOMPLETE'}
    [ordered]@{state='OBSERVED_INERT_ONLY';candidate=$candidate;roles=$rows;
        session=$session;load=$samples;knownManagedDispose=$script:knownClose;
        activeWtsSession='UNASSESSED';fileId='UNASSESSED';authenticode='UNASSESSED';
        runtimeClosure='UNASSESSED';rights='UNASSESSED';wackEligible='UNASSESSED';
        toolInvoked=$false;package=$false;install=$false;settings=$false;sign=$false;submission=$false;successor=$false} | ConvertTo-Json -Depth 6 -Compress
}catch{
    $reason=$_.Exception.Message
    if($reason-cnotin@('EXPLICIT_METADATA_ONLY_REQUIRED','GATE_SHAPE','GATE_NUMERIC_TYPE','GATE_NUMERIC_RANGE','RESOURCE_HOLD','EXPECTED_HOST_RUNTIME','OWNER_STATE','OWNER_UNKNOWN','PARENT_ATTR','PARENT_MARK','LEAF_ATTR','LEAF_MARK','HELD_GEOMETRY','HELD_READ','HELD_EOF','PE_GEOMETRY','ROLE_EXTENT','HELD_ARRAY','HELD_REPEAT','MARK_REPEAT','POST_MARK','SESSION_ID','SESSION_TYPE','PARENT_REPEAT','OWNER_FINAL','OWNER_COUNT')){$reason='MANAGED_UNKNOWN'}
    [ordered]@{state='HOLD';phase=$script:stage;reason=$reason;load=$samples;knownManagedDispose=$script:knownClose;
        acquireUnknown=$script:acquireUnknown;retireUnknown=$script:retireUnknown;roles=$rows.Count;
        toolInvoked=$false;package=$false;install=$false;settings=$false;successor=$false} | ConvertTo-Json -Depth 5 -Compress
    exit 78
}
