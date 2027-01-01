# Dormant source-only owner for trusted standard-hosted Windows P0.
# A separate reviewed root one-shot workflow must pin this owner and the P0
# source before invoking its function. No candidate executable or Pester runs.
function Assert-P0OGate([bool]$Ok,[string]$Tag) {
    if (-not $Ok) {throw [System.InvalidOperationException]::new($Tag)}
}
function Get-P0ODigest([byte[]]$Bytes) {
    $sha=[System.Security.Cryptography.SHA256]::Create()
    try {return [BitConverter]::ToString($sha.ComputeHash($Bytes)).Replace('-','').ToLowerInvariant()}
    finally {$sha.Dispose()}
}
function Assert-P0OPath([string]$Path,[bool]$LastDirectory) {
    Assert-P0OGate ($Path -cmatch '^[CD]:\\(?:[A-Za-z0-9._ -]+\\)*[A-Za-z0-9._ -]+$' -and
              $Path.Length -le 240 -and [System.IO.Path]::GetFullPath($Path) -ceq $Path) 'path-lexical'
    $prefix=$Path.Substring(0,3)
    Assert-P0OGate ([System.IO.DriveInfo]::new($prefix).DriveType -eq [System.IO.DriveType]::Fixed) 'path-drive'
    $parts=$Path.Substring(3).Split('\')
    for ($i=-1;$i -lt $parts.Length;$i++) {
        if ($i -ge 0) {
            $part=$parts[$i]
            Assert-P0OGate ($part -cnotin @('.','..') -and -not $part.EndsWith('.') -and -not $part.EndsWith(' ') -and
                      $part -inotmatch '^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$)') 'path-component'
            $prefix=[System.IO.Path]::Combine($prefix,$part)
        }
        $a=[System.IO.File]::GetAttributes($prefix)
        Assert-P0OGate (($a -band [System.IO.FileAttributes]::ReparsePoint) -eq 0 -and
                  ($a -band [System.IO.FileAttributes]::Device) -eq 0) 'path-shape'
        Assert-P0OGate ((($a -band [System.IO.FileAttributes]::Directory) -ne 0) -eq
                  ($i -lt $parts.Length-1 -or $LastDirectory)) 'path-kind'
    }
}
function Get-P0OStamp([string]$Path) {
    Assert-P0OPath $Path $false
    $info=[System.IO.FileInfo]::new($Path);$info.Refresh()
    Assert-P0OGate ($info.Exists -and $info.FullName -ceq $Path -and $info.Length -gt 0) 'file-shape'
    return ,@([string]$info.Length,[string][int]$info.Attributes,
        [string]$info.CreationTimeUtc.Ticks,[string]$info.LastWriteTimeUtc.Ticks)
}
function Confirm-P0OStamp([string[]]$A,[string[]]$B) {
    Assert-P0OGate ($A.Length -eq $B.Length) 'stamp-count'
    for ($i=0;$i -lt $A.Length;$i++) {Assert-P0OGate ($A[$i] -ceq $B[$i]) 'stamp-change'}
}
function Read-P0OPass([System.IO.FileStream]$Stream,[int]$Extent) {
    Assert-P0OGate ($Extent -gt 0 -and $Extent -le 1048576 -and $Stream.Length -eq $Extent -and
              $Stream.Seek(0,[System.IO.SeekOrigin]::Begin) -eq 0) 'read-extent'
    $data=[byte[]]::new($Extent);$offset=0;$calls=0
    while ($offset -lt $Extent) {
        $want=[Math]::Min(65536,$Extent-$offset)
        $n=$Stream.Read($data,$offset,$want);$calls++
        Assert-P0OGate ($n -gt 0 -and $n -le $want -and $calls -le 64) 'read-bounded'
        $offset+=$n
    }
    Assert-P0OGate ($Stream.ReadByte() -eq -1 -and $Stream.Length -eq $Extent -and
              $Stream.Position -eq $Extent) 'read-eof'
    return ,$data
}
function Read-P0OFile([string]$Path,[int]$Cap) {
    Assert-P0OGate ($Cap -gt 0 -and $Cap -le 1048576) 'read-cap'
    $stamp=Get-P0OStamp $Path;$size=[long]$stamp[0]
    Assert-P0OGate ($size -gt 0 -and $size -le $Cap) 'file-cap'
    $stream=[System.IO.FileStream]::new($Path,[System.IO.FileMode]::Open,[System.IO.FileAccess]::Read,
        [System.IO.FileShare]::Read,65536,[System.IO.FileOptions]::SequentialScan)
    try {
        Confirm-P0OStamp $stamp (Get-P0OStamp $Path)
        $first=Read-P0OPass $stream ([int]$size);$second=Read-P0OPass $stream ([int]$size)
        $hash=Get-P0ODigest $first
        Assert-P0OGate ($hash -ceq (Get-P0ODigest $second)) 'file-repeat'
        Confirm-P0OStamp $stamp (Get-P0OStamp $Path)
    } finally {$stream.Dispose()}
    Confirm-P0OStamp $stamp (Get-P0OStamp $Path)
    return [ordered]@{data=$first;bytes=$size;sha=$hash;stamp=$stamp;close=1;eof=2}
}
function Confirm-P0OFile([string]$Path,[int]$Cap,$Before) {
    $after=Read-P0OFile $Path $Cap
    Confirm-P0OStamp $Before.stamp $after.stamp
    Assert-P0OGate ($Before.bytes -eq $after.bytes -and $Before.sha -ceq $after.sha -and
              $Before.close -eq 1 -and $after.close -eq 1 -and $Before.eof -eq 2 -and $after.eof -eq 2) 'file-rejoin'
}
function Confirm-P0ORoster([string]$Stage,[bool]$ExpectChild) {
    Assert-P0OPath $Stage $true
    $enumerator=[System.IO.Directory]::EnumerateFileSystemEntries($Stage).GetEnumerator()
    try {
        $has=$enumerator.MoveNext()
        if ($ExpectChild) {
            Assert-P0OGate ($has -and $enumerator.Current -ceq ($Stage+'\invoke.ps1') -and -not $enumerator.MoveNext()) 'stage-roster'
        } else {Assert-P0OGate (-not $has) 'stage-roster'}
    } finally {$enumerator.Dispose()}
}
function ConvertTo-P0OAscii([byte[]]$Bytes) {
    foreach ($b in $Bytes) {Assert-P0OGate ($b -gt 0 -and $b -lt 128) 'ascii-wire'}
    return [System.Text.Encoding]::ASCII.GetString($Bytes)
}
function Exit-P0OUnknown {
    # Never signal/kill an ambiguous child or launch a successor.
    # Hosted outer job deadline owns eventual containment; no retry.
    try {Microsoft.PowerShell.Utility\Write-Information -MessageData 'FLITZ_PESTER_P0_OWNER UNKNOWN no_successor=YES' -InformationAction Continue -ErrorAction Stop}
    finally {[Environment]::Exit(79)}
}
function Read-P0OChildPipe([System.Diagnostics.Process]$Process) {
    # Both raw streams progress concurrently; no decoded line truncation.
    $outStream=$Process.StandardOutput.BaseStream;$errStream=$Process.StandardError.BaseStream
    $outBuf=[byte[]]::new(4096);$errBuf=[byte[]]::new(4096)
    $outMem=[System.IO.MemoryStream]::new();$errMem=[System.IO.MemoryStream]::new()
    $watch=[System.Diagnostics.Stopwatch]::StartNew();$outDone=$false;$errDone=$false
    try {
        $ot=$outStream.ReadAsync($outBuf,0,$outBuf.Length)
        $et=$errStream.ReadAsync($errBuf,0,$errBuf.Length)
        while (-not ($outDone -and $errDone -and $Process.HasExited)) {
            if ($watch.ElapsedMilliseconds -ge 180000) {Exit-P0OUnknown}
            if (-not $outDone -and $ot.IsCompleted) {
                $n=$ot.GetAwaiter().GetResult()
                if ($n -lt 0 -or $n -gt $outBuf.Length -or $outMem.Length+$n -gt 16384) {Exit-P0OUnknown}
                if ($n -eq 0) {$outDone=$true} else {
                    $outMem.Write($outBuf,0,$n);$ot=$outStream.ReadAsync($outBuf,0,$outBuf.Length)
                }
            }
            if (-not $errDone -and $et.IsCompleted) {
                $n=$et.GetAwaiter().GetResult()
                if ($n -lt 0 -or $n -gt $errBuf.Length -or $errMem.Length+$n -gt 4096) {Exit-P0OUnknown}
                if ($n -eq 0) {$errDone=$true} else {
                    $errMem.Write($errBuf,0,$n);$et=$errStream.ReadAsync($errBuf,0,$errBuf.Length)
                }
            }
            [System.Threading.Thread]::Sleep(10)
        }
        if ($watch.ElapsedMilliseconds -ge 180000) {Exit-P0OUnknown}
        Assert-P0OGate ($Process.WaitForExit(0) -and $outDone -and $errDone) 'process-terminal'
        return [ordered]@{rc=$Process.ExitCode;stdout=$outMem.ToArray();stderr=$errMem.ToArray();eof=2}
    } finally {$watch.Stop();$outMem.Dispose();$errMem.Dispose()}
}
function Confirm-P0OEvent([byte[]]$Bytes,[string]$Repo,[long]$Id,[string]$Parent,[string]$Head) {
    # Trusted provider event only, not a general duplicate-key JSON parser.
    $utf8=[System.Text.UTF8Encoding]::new($false,$true)
    $eventRecord=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject ($utf8.GetString($Bytes)) -ErrorAction Stop
    Assert-P0OGate ($eventRecord -is [System.Management.Automation.PSCustomObject] -and
              $eventRecord.before -is [string] -and $eventRecord.before -ceq $Parent -and
              $eventRecord.after -is [string] -and $eventRecord.after -ceq $Head -and
              $eventRecord.ref -is [string] -and $eventRecord.ref -ceq 'refs/heads/main') 'event-head'
    foreach ($v in @($eventRecord.created,$eventRecord.deleted,$eventRecord.forced,$eventRecord.repository.private)) {
        Assert-P0OGate ($v -is [bool] -and -not $v) 'event-boolean'
    }
    Assert-P0OGate (($eventRecord.repository.id -is [int] -or $eventRecord.repository.id -is [long]) -and
              [long]$eventRecord.repository.id -eq $Id -and $eventRecord.repository.full_name -ceq $Repo -and
              $eventRecord.repository.default_branch -ceq 'main' -and
              $eventRecord.sender.login -ceq 'strmt7' -and
              ($eventRecord.sender.id -is [int] -or $eventRecord.sender.id -is [long]) -and
              [long]$eventRecord.sender.id -eq 28989754L -and $eventRecord.head_commit.id -ceq $Head) 'event-identity'
}
function Read-P0OReceipt([byte[]]$Stdout,[string]$Version,[string]$Image) {
    $t=ConvertTo-P0OAscii $Stdout;$lf=[string][char]10;$cr=[string][char]13;$crlf=$cr+$lf
    Assert-P0OGate ($t.EndsWith($crlf) -and -not $t.Replace($crlf,'').Contains($lf) -and
              -not $t.Replace($crlf,'').Contains($cr)) 'receipt-crlf'
    $lines=$t.Split([string[]]@($crlf),[System.StringSplitOptions]::None)
    Assert-P0OGate ($lines.Count -eq 22 -and $lines[21] -ceq '') 'receipt-count'
    $names=@('inbox-powershell','inbox-authenticode-cmdlet','ps7-executable','ps7-managed-entry',
        'ps7-engine','ps7-security-cmdlets','ps7-utility-cmdlets','ps7-management-cmdlets',
        'ps7-hostfxr','ps7-hostpolicy','ps7-coreclr','ps7-clrjit','ps7-corelib','ps7-roslyn',
        'ps7-roslyn-csharp','ps7-security-manifest','ps7-utility-manifest','ps7-management-manifest',
        'ps7-deps','ps7-runtimeconfig')
    $pattern='^FLITZ_PS7_STOCK_ROLE label=([a-z0-9-]{1,48}) bytes=([1-9][0-9]{0,8}) sha256=([a-f0-9]{64}) signature=(VALID_OS|OBSERVED) type=(Authenticode|Catalog|DATA) thumb=([A-F0-9]{40}|NONE) certsha256=([a-f0-9]{64}|NONE) timestampsha256=([a-f0-9]{64}|NONE) reads=([1-9][0-9]{0,4}) eof=2 managed_close=1$'
    $sum=0L
    for ($i=0;$i -lt 20;$i++) {
        Assert-P0OGate ($lines[$i] -cmatch $pattern) 'receipt-row'
        $m=$Matches;$extent=[long]$m[2];$reads=[int]$m[9]
        $minReads=2L*([long][Math]::Ceiling($extent/65536.0)+1L)
        Assert-P0OGate ($m[1] -ceq $names[$i] -and $extent -le 67108864L -and
                  $sum -le 268435456L-$extent -and $reads -ge $minReads -and $reads -le 8194) 'receipt-role'
        if ($i -lt 18) {
            Assert-P0OGate ($m[4] -ceq 'VALID_OS' -and $m[5] -cin @('Authenticode','Catalog') -and
                      $m[6] -cne 'NONE' -and $m[7] -cne 'NONE' -and
                      ($i -lt 2 -or $m[8] -cne 'NONE')) 'receipt-signature'
        } else {
            Assert-P0OGate ($m[4] -ceq 'OBSERVED' -and $m[5] -ceq 'DATA' -and
                      $m[6] -ceq 'NONE' -and $m[7] -ceq 'NONE' -and $m[8] -ceq 'NONE') 'receipt-data'
        }
        $sum+=$extent
    }
    $expected='FLITZ_PS7_STOCK_P0 PASS roles=20 signed=18 data_only=2 bytes={0} image={1} image_os={2} managed_close=20 candidate_ps7_exec=NO pester=NO full_runtime=UNASSESSED native_file_id=SEPARATE os_bootstrap=TRUSTED_PROVIDER os_signature_network=UNASSESSED' -f $sum,$Version,$Image
    Assert-P0OGate ($lines[20] -ceq $expected) 'receipt-final'
    return [ordered]@{lines=$lines;bytes=$sum;sha=(Get-P0ODigest $Stdout)}
}
function Invoke-FlitzPester590HostedOwner {
    param([string]$ExpectedRepo,[string]$ExpectedParent,[string]$ExpectedImage,
        [int]$ExpectedOwnerBytes,[string]$ExpectedOwnerSha,[string]$ExpectedOuterCommand,[string]$ExpectedNamedScript)
    $ErrorActionPreference='Stop';$attempted=$false;$closed=$false;$ownerProcess=$null;$ownerStage='owner-bootstrap'
    $originalModulePath=$env:PSModulePath;$originalAutoload=$PSModuleAutoLoadingPreference
    try {
        $inbox='C:\Windows\System32\WindowsPowerShell\v1.0';$exe=$inbox+'\powershell.exe'
        Assert-P0OGate ($PSVersionTable.PSEdition -ceq 'Desktop' -and
                  $PSVersionTable.PSVersion.Major -eq 5 -and $PSVersionTable.PSVersion.Minor -eq 1 -and
                  [Environment]::Is64BitProcess -and $PSHOME -ceq $inbox) 'owner-bootstrap'
        $proc=[System.Diagnostics.Process]::GetCurrentProcess()
        try {Assert-P0OGate ($proc.MainModule.FileName -ceq $exe) 'owner-executable'} finally {$proc.Dispose()}
        $ownerStage='owner-command'
        $argv=[Environment]::GetCommandLineArgs()
        Assert-P0OGate ($ExpectedOuterCommand.Length -gt 0 -and $ExpectedOuterCommand.Length -le 16384 -and
                  $argv.Count -eq 6 -and $argv[0] -ceq $exe -and $argv[1] -ceq '-NoLogo' -and
                  $argv[2] -ceq '-NoProfile' -and $argv[3] -ceq '-NonInteractive' -and
                  $argv[4] -ceq '-Command' -and $argv[5] -ceq $ExpectedOuterCommand) 'owner-command'
        Assert-P0OGate ($ExpectedNamedScript.EndsWith('.ps1',[StringComparison]::Ordinal) -and
                  [System.IO.Path]::GetDirectoryName($ExpectedNamedScript) -ceq $env:RUNNER_TEMP) 'owner-named-script'
        $original=$ExpectedNamedScript.Substring(0,$ExpectedNamedScript.Length-4)
        Assert-P0OGate ([System.IO.Path]::GetDirectoryName($original) -ceq $env:RUNNER_TEMP -and
                  [System.IO.Path]::GetFileName($original) -cmatch '^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$' -and
                  $ExpectedOuterCommand.EndsWith((" '"+$original+"'"),[StringComparison]::Ordinal)) 'owner-named-argv'
        Assert-P0OPath $ExpectedNamedScript $false;Assert-P0OPath $original $false
        $ownerStage='owner-authority'
        Assert-P0OGate ($ExpectedParent -cmatch '^[a-f0-9]{40}$' -and $ExpectedParent -cne ('0'*40) -and
                  $ExpectedOwnerBytes -gt 0 -and $ExpectedOwnerBytes -le 65536 -and
                  $ExpectedOwnerSha -cmatch '^[a-f0-9]{64}$') 'owner-literal'
        $repoId=if ($ExpectedRepo -ceq 'strmt7/FlitzZip') {1269047288L} elseif (
            $ExpectedRepo -ceq 'strmt7/FlitzFS') {1449269445L} elseif (
            $ExpectedRepo -ceq 'strmt7/FlitzRAM') {1519938174L} else {throw [System.InvalidOperationException]::new('repo')}
        $image=if ($ExpectedImage -ceq '20261213.394.1') {'win22'} elseif (
            $ExpectedImage -ceq '20261213.363.1') {'win25'} elseif (
            $ExpectedImage -ceq '20261213.340.1') {'win25-vs2026'} else {throw [System.InvalidOperationException]::new('image')}
        Assert-P0OGate ($env:GITHUB_ACTIONS -ceq 'true' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
                  $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and
                  $env:GITHUB_EVENT_NAME -ceq 'push' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and
                  $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and
                  $env:GITHUB_ACTOR_ID -ceq '28989754' -and $env:GITHUB_RUN_ATTEMPT -ceq '1' -and
                  $env:GITHUB_REPOSITORY -ceq $ExpectedRepo -and $env:GITHUB_REPOSITORY_ID -ceq [string]$repoId -and
                  $env:GITHUB_RUN_ID -cmatch '^[1-9][0-9]{0,31}$' -and
                  $env:GITHUB_SHA -cmatch '^[a-f0-9]{40}$' -and $env:GITHUB_SHA -cne $ExpectedParent -and
                  $env:GITHUB_WORKFLOW_SHA -ceq $env:GITHUB_SHA -and
                  $env:ImageVersion -ceq $ExpectedImage -and $env:ImageOS -ceq $image -and
                  $null -eq $env:GH_TOKEN -and $null -eq $env:GITHUB_TOKEN) 'owner-provider'
        $ownerStage='owner-inbox'
        Assert-P0OPath $exe $false;Assert-P0OPath ($inbox+'\Modules') $true
        $env:PSModulePath=$inbox+'\Modules';$PSModuleAutoLoadingPreference='All'
        Assert-P0OGate (@(Get-Module -Name Pester -All).Count -eq 0) 'owner-no-pester'
        $work=$env:GITHUB_WORKSPACE;$temp=$env:RUNNER_TEMP
        Assert-P0OPath $work $true;Assert-P0OPath $temp $true
        Assert-P0OGate ($work -cne $temp -and -not $temp.StartsWith($work+'\',[StringComparison]::OrdinalIgnoreCase) -and
                  -not $work.StartsWith($temp+'\',[StringComparison]::OrdinalIgnoreCase)) 'owner-separate-temp'
        $ownerStage='owner-event'
        $eventPath=$temp+'\_github_workflow\event.json'
        Assert-P0OGate ($env:GITHUB_EVENT_PATH -ceq $eventPath) 'owner-event-path'
        $eventRecord=Read-P0OFile $eventPath 1048576
        Confirm-P0OEvent $eventRecord.data $ExpectedRepo $repoId $ExpectedParent $env:GITHUB_SHA
        $PSModuleAutoLoadingPreference='None'
        $ownerStage='owner-source'
        $ownerPath=$work+'\tools\ci\flitz_pester_host_owner.ps1';$sourcePath=$work+'\tools\ci\flitz_pester_host_p0.ps1'
        $owner=Read-P0OFile $ownerPath 65536
        Assert-P0OGate ($owner.bytes -eq $ExpectedOwnerBytes -and $owner.sha -ceq $ExpectedOwnerSha) 'owner-source-pin'
        $source=Read-P0OFile $sourcePath 16384
        $ownerStage='owner-child-source'
        $suffixLines=[string[]]@(
            '$r=Invoke-FlitzPester590HostP0',
            'if ($r -isnot [System.Collections.Specialized.OrderedDictionary] -or $r.rc -isnot [int] -or $r.rc -notin @(0,78) -or $r.lines -isnot [string[]]) {exit 78}',
            'if (($r.rc -eq 0 -and $r.lines.Count -ne 21) -or ($r.rc -eq 78 -and $r.lines.Count -ne 1)) {exit 78}',
            'foreach ($line in $r.lines) {if ($line.Length -gt 1024 -or $line -match ''[\r\n]'') {exit 78}}',
            'foreach ($line in $r.lines) {$line}',
            'exit $r.rc'
        )
        if ($source.bytes -eq 15547 -and $source.sha -ceq 'bc25a20be08a0a02fefe64ee0e963684e0357b7794e15bc006786f093379eb8d') {
            $suffix=($suffixLines -join [char]10)+[char]10
            $childBytes=15974;$childSha='2877e28367c9fed46c6d92d64fe4f56417dbef5e0176095aab25f12fdaf913b2'
        } elseif ($source.bytes -eq 15779 -and $source.sha -ceq '0914af4ede9076227b02671000dd20a84764e9cc9b7cdf2302af774066965a76') {
            $crlf=[string][char]13+[char]10
            $suffix=($suffixLines -join $crlf)+$crlf
            $childBytes=16212;$childSha='28c1481e98191de19e3d33a8d760ae88622932648c3b348651dfb82ec3edfdaa'
        } else {throw [System.InvalidOperationException]::new('P0-source-pin')}
        $tail=[System.Text.Encoding]::ASCII.GetBytes($suffix)
        $payload=[byte[]]::new($source.bytes+$tail.Length)
        [Array]::Copy($source.data,0,$payload,0,$source.bytes);[Array]::Copy($tail,0,$payload,$source.bytes,$tail.Length)
        Assert-P0OGate ($payload.Length -eq $childBytes -and (Get-P0ODigest $payload) -ceq $childSha) 'P0-child-pin'
        $ownerStage='owner-stage-create'
        $stage=$temp+'\flitz-pester-host-p0-'+[Guid]::NewGuid().ToString('N')
        # Fresh GUID, provider-owned namespace; not a hostile namespace claim.
        Assert-P0OGate (-not [System.IO.Directory]::Exists($stage) -and -not [System.IO.File]::Exists($stage)) 'stage-new'
        $null=[System.IO.Directory]::CreateDirectory($stage)
        Assert-P0OPath $stage $true
        Confirm-P0ORoster $stage $false
        $ownerStage='owner-child-create'
        $child=$stage+'\invoke.ps1'
        $stream=[System.IO.FileStream]::new($child,[System.IO.FileMode]::CreateNew,[System.IO.FileAccess]::Write,
            [System.IO.FileShare]::None,65536,[System.IO.FileOptions]::WriteThrough)
        try {$stream.Write($payload,0,$payload.Length);$stream.Flush($true)} finally {$stream.Dispose()}
        $created=Read-P0OFile $child 16384
        Assert-P0OGate ($created.bytes -eq $childBytes -and $created.sha -ceq $childSha) 'child-readback'
        $ownerStage='owner-child-plan'
        $psi=[System.Diagnostics.ProcessStartInfo]::new();$psi.FileName=$exe
        $psi.Arguments='-NoLogo -NoProfile -NonInteractive -File "'+$child+'"'
        $psi.UseShellExecute=$false;$psi.CreateNoWindow=$true
        $psi.RedirectStandardInput=$true;$psi.RedirectStandardOutput=$true;$psi.RedirectStandardError=$true;$psi.WorkingDirectory=$stage
        $psi.EnvironmentVariables.Clear()
        foreach ($k in @('GITHUB_ACTIONS','RUNNER_ENVIRONMENT','RUNNER_OS','RUNNER_ARCH','GITHUB_EVENT_NAME',
            'GITHUB_REF','GITHUB_ACTOR','GITHUB_TRIGGERING_ACTOR','GITHUB_RUN_ATTEMPT','GITHUB_REPOSITORY',
            'GITHUB_REPOSITORY_ID','GITHUB_RUN_ID','GITHUB_SHA','GITHUB_WORKFLOW_SHA','ImageVersion','ImageOS')) {
            $psi.EnvironmentVariables[$k]=[Environment]::GetEnvironmentVariable($k)
        }
        $psi.EnvironmentVariables['SystemRoot']='C:\Windows';$psi.EnvironmentVariables['WINDIR']='C:\Windows'
        $psi.EnvironmentVariables['SystemDrive']='C:';$psi.EnvironmentVariables['PATH']='C:\Windows\System32;C:\Windows'
        $psi.EnvironmentVariables['PSModulePath']=$inbox+'\Modules'
        $psi.EnvironmentVariables['TEMP']=$stage;$psi.EnvironmentVariables['TMP']=$stage
        Confirm-P0OFile $ownerPath 65536 $owner;Confirm-P0OFile $sourcePath 16384 $source
        Confirm-P0OFile $eventPath 1048576 $eventRecord;Confirm-P0OFile $child 16384 $created
        $ownerStage='owner-child-launch'
        $ownerProcess=[System.Diagnostics.Process]::new();$ownerProcess.StartInfo=$psi
        $attempted=$true;Assert-P0OGate ($ownerProcess.Start()) 'child-start'
        $ownerProcess.StandardInput.Close()
        $result=Read-P0OChildPipe $ownerProcess
        Assert-P0OGate ($result.eof -eq 2 -and $ownerProcess.HasExited) 'child-terminal'
        $ownerStage='owner-child-closed'
        $closed=$true;$ownerProcess.Dispose();$ownerProcess=$null
        Confirm-P0OFile $ownerPath 65536 $owner;Confirm-P0OFile $sourcePath 16384 $source
        Confirm-P0OFile $eventPath 1048576 $eventRecord;Confirm-P0OFile $child 16384 $created
        Confirm-P0ORoster $stage $true
        Assert-P0OGate (@(Get-Module -Name Pester -All).Count -eq 0) 'owner-post'
        $ownerStage='owner-child-result'
        Assert-P0OGate ($result.rc -eq 0 -and $result.stderr.Length -eq 0) 'child-refused'
        $ownerStage='owner-child-receipt'
        $receipt=Read-P0OReceipt $result.stdout $ExpectedImage $image
        $lines=[System.Collections.Generic.List[string]]::new()
        for ($i=0;$i -lt 21;$i++) {$lines.Add($receipt.lines[$i])}
        $lines.Add(('FLITZ_PESTER_P0_OWNER PASS roles=20 child_stdout_bytes={0} child_stdout_sha256={1} child_stderr_bytes=0 child_source_sha256={2} natural_rc=0 eof=2 source_event_rejoin=YES no_candidate_exec=YES pester=NO provider_stock_only=YES' -f
            $result.stdout.Length,$receipt.sha,$childSha))
        return [ordered]@{rc=0;lines=$lines.ToArray()}
    } catch {
        if ($attempted -and -not $closed) {Exit-P0OUnknown}
        return [ordered]@{rc=78;lines=[string[]]@(('FLITZ_PESTER_P0_OWNER HOLD stage={0} no_successor=YES' -f $ownerStage))}
    } finally {
        $env:PSModulePath=$originalModulePath;$PSModuleAutoLoadingPreference=$originalAutoload
    }
}
