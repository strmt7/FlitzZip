# Dormant source-only owner for trusted standard-hosted Windows P0.
# A separate reviewed root one-shot workflow must pin this owner and the P0
# source before invoking its function. No candidate executable or Pester runs.
function P0O-Need([bool]$Ok,[string]$Tag) {
    if (-not $Ok) {throw [System.InvalidOperationException]::new($Tag)}
}
function P0O-Sha([byte[]]$Bytes) {
    $sha=[System.Security.Cryptography.SHA256]::Create()
    try {return [BitConverter]::ToString($sha.ComputeHash($Bytes)).Replace('-','').ToLowerInvariant()}
    finally {$sha.Dispose()}
}
function P0O-Plain([string]$Path,[bool]$LastDirectory) {
    P0O-Need ($Path -cmatch '^[CD]:\\(?:[A-Za-z0-9._ -]+\\)*[A-Za-z0-9._ -]+$' -and
              $Path.Length -le 240 -and [System.IO.Path]::GetFullPath($Path) -ceq $Path) 'path-lexical'
    $prefix=$Path.Substring(0,3)
    P0O-Need ([System.IO.DriveInfo]::new($prefix).DriveType -eq [System.IO.DriveType]::Fixed) 'path-drive'
    $parts=$Path.Substring(3).Split('\')
    for ($i=-1;$i -lt $parts.Length;$i++) {
        if ($i -ge 0) {
            $part=$parts[$i]
            P0O-Need ($part -cnotin @('.','..') -and -not $part.EndsWith('.') -and -not $part.EndsWith(' ') -and
                      $part -inotmatch '^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\.|$)') 'path-component'
            $prefix=[System.IO.Path]::Combine($prefix,$part)
        }
        $a=[System.IO.File]::GetAttributes($prefix)
        P0O-Need (($a -band [System.IO.FileAttributes]::ReparsePoint) -eq 0 -and
                  ($a -band [System.IO.FileAttributes]::Device) -eq 0) 'path-shape'
        P0O-Need ((($a -band [System.IO.FileAttributes]::Directory) -ne 0) -eq
                  ($i -lt $parts.Length-1 -or $LastDirectory)) 'path-kind'
    }
}
function P0O-Stamp([string]$Path) {
    P0O-Plain $Path $false
    $info=[System.IO.FileInfo]::new($Path);$info.Refresh()
    P0O-Need ($info.Exists -and $info.FullName -ceq $Path -and $info.Length -gt 0) 'file-shape'
    return ,@([string]$info.Length,[string][int]$info.Attributes,
        [string]$info.CreationTimeUtc.Ticks,[string]$info.LastWriteTimeUtc.Ticks)
}
function P0O-Same([string[]]$A,[string[]]$B) {
    P0O-Need ($A.Length -eq $B.Length) 'stamp-count'
    for ($i=0;$i -lt $A.Length;$i++) {P0O-Need ($A[$i] -ceq $B[$i]) 'stamp-change'}
}
function P0O-ReadPass([System.IO.FileStream]$Stream,[int]$Extent) {
    P0O-Need ($Extent -gt 0 -and $Extent -le 1048576 -and $Stream.Length -eq $Extent -and
              $Stream.Seek(0,[System.IO.SeekOrigin]::Begin) -eq 0) 'read-extent'
    $data=[byte[]]::new($Extent);$offset=0;$calls=0
    while ($offset -lt $Extent) {
        $want=[Math]::Min(65536,$Extent-$offset)
        $n=$Stream.Read($data,$offset,$want);$calls++
        P0O-Need ($n -gt 0 -and $n -le $want -and $calls -le 64) 'read-bounded'
        $offset+=$n
    }
    P0O-Need ($Stream.ReadByte() -eq -1 -and $Stream.Length -eq $Extent -and
              $Stream.Position -eq $Extent) 'read-eof'
    return ,$data
}
function P0O-Read([string]$Path,[int]$Cap) {
    P0O-Need ($Cap -gt 0 -and $Cap -le 1048576) 'read-cap'
    $stamp=P0O-Stamp $Path;$size=[long]$stamp[0]
    P0O-Need ($size -gt 0 -and $size -le $Cap) 'file-cap'
    $stream=[System.IO.FileStream]::new($Path,[System.IO.FileMode]::Open,[System.IO.FileAccess]::Read,
        [System.IO.FileShare]::Read,65536,[System.IO.FileOptions]::SequentialScan)
    try {
        P0O-Same $stamp (P0O-Stamp $Path)
        $first=P0O-ReadPass $stream ([int]$size);$second=P0O-ReadPass $stream ([int]$size)
        $hash=P0O-Sha $first
        P0O-Need ($hash -ceq (P0O-Sha $second)) 'file-repeat'
        P0O-Same $stamp (P0O-Stamp $Path)
    } finally {$stream.Dispose()}
    P0O-Same $stamp (P0O-Stamp $Path)
    return [ordered]@{data=$first;bytes=$size;sha=$hash;stamp=$stamp;close=1;eof=2}
}
function P0O-Rejoin([string]$Path,[int]$Cap,$Before) {
    $after=P0O-Read $Path $Cap
    P0O-Same $Before.stamp $after.stamp
    P0O-Need ($Before.bytes -eq $after.bytes -and $Before.sha -ceq $after.sha -and
              $Before.close -eq 1 -and $after.close -eq 1 -and $Before.eof -eq 2 -and $after.eof -eq 2) 'file-rejoin'
}
function P0O-Roster([string]$Stage,[bool]$ExpectChild) {
    P0O-Plain $Stage $true
    $enumerator=[System.IO.Directory]::EnumerateFileSystemEntries($Stage).GetEnumerator()
    try {
        $has=$enumerator.MoveNext()
        if ($ExpectChild) {
            P0O-Need ($has -and $enumerator.Current -ceq ($Stage+'\invoke.ps1') -and -not $enumerator.MoveNext()) 'stage-roster'
        } else {P0O-Need (-not $has) 'stage-roster'}
    } finally {$enumerator.Dispose()}
}
function P0O-Ascii([byte[]]$Bytes) {
    foreach ($b in $Bytes) {P0O-Need ($b -gt 0 -and $b -lt 128) 'ascii-wire'}
    return [System.Text.Encoding]::ASCII.GetString($Bytes)
}
function P0O-Unknown {
    # Never signal/kill an ambiguous child or launch a successor.
    # Hosted outer job deadline owns eventual containment; no retry.
    [Console]::WriteLine('FLITZ_PESTER_P0_OWNER UNKNOWN no_successor=YES')
    [Environment]::Exit(79)
}
function P0O-Pipes([System.Diagnostics.Process]$Process) {
    # Both raw streams progress concurrently; no decoded line truncation.
    $outStream=$Process.StandardOutput.BaseStream;$errStream=$Process.StandardError.BaseStream
    $outBuf=[byte[]]::new(4096);$errBuf=[byte[]]::new(4096)
    $outMem=[System.IO.MemoryStream]::new();$errMem=[System.IO.MemoryStream]::new()
    $watch=[System.Diagnostics.Stopwatch]::StartNew();$outDone=$false;$errDone=$false
    try {
        $ot=$outStream.ReadAsync($outBuf,0,$outBuf.Length)
        $et=$errStream.ReadAsync($errBuf,0,$errBuf.Length)
        while (-not ($outDone -and $errDone -and $Process.HasExited)) {
            if ($watch.ElapsedMilliseconds -ge 180000) {P0O-Unknown}
            if (-not $outDone -and $ot.IsCompleted) {
                $n=$ot.GetAwaiter().GetResult()
                if ($n -lt 0 -or $n -gt $outBuf.Length -or $outMem.Length+$n -gt 16384) {P0O-Unknown}
                if ($n -eq 0) {$outDone=$true} else {
                    $outMem.Write($outBuf,0,$n);$ot=$outStream.ReadAsync($outBuf,0,$outBuf.Length)
                }
            }
            if (-not $errDone -and $et.IsCompleted) {
                $n=$et.GetAwaiter().GetResult()
                if ($n -lt 0 -or $n -gt $errBuf.Length -or $errMem.Length+$n -gt 4096) {P0O-Unknown}
                if ($n -eq 0) {$errDone=$true} else {
                    $errMem.Write($errBuf,0,$n);$et=$errStream.ReadAsync($errBuf,0,$errBuf.Length)
                }
            }
            [System.Threading.Thread]::Sleep(10)
        }
        if ($watch.ElapsedMilliseconds -ge 180000) {P0O-Unknown}
        P0O-Need ($Process.WaitForExit(0) -and $outDone -and $errDone) 'process-terminal'
        return [ordered]@{rc=$Process.ExitCode;stdout=$outMem.ToArray();stderr=$errMem.ToArray();eof=2}
    } finally {$watch.Stop();$outMem.Dispose();$errMem.Dispose()}
}
function P0O-Event([byte[]]$Bytes,[string]$Repo,[long]$Id,[string]$Parent,[string]$Head) {
    # Trusted provider event only, not a general duplicate-key JSON parser.
    $utf8=[System.Text.UTF8Encoding]::new($false,$true)
    $event=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject ($utf8.GetString($Bytes)) -ErrorAction Stop
    P0O-Need ($event -is [System.Management.Automation.PSCustomObject] -and
              $event.before -is [string] -and $event.before -ceq $Parent -and
              $event.after -is [string] -and $event.after -ceq $Head -and
              $event.ref -is [string] -and $event.ref -ceq 'refs/heads/main') 'event-head'
    foreach ($v in @($event.created,$event.deleted,$event.forced,$event.repository.private)) {
        P0O-Need ($v -is [bool] -and -not $v) 'event-boolean'
    }
    P0O-Need (($event.repository.id -is [int] -or $event.repository.id -is [long]) -and
              [long]$event.repository.id -eq $Id -and $event.repository.full_name -ceq $Repo -and
              $event.repository.default_branch -ceq 'main' -and
              $event.sender.login -ceq 'strmt7' -and
              ($event.sender.id -is [int] -or $event.sender.id -is [long]) -and
              [long]$event.sender.id -eq 28989754L -and $event.head_commit.id -ceq $Head) 'event-identity'
}
function P0O-Receipt([byte[]]$Stdout,[string]$Version,[string]$Image) {
    $t=P0O-Ascii $Stdout;$lf=[string][char]10;$cr=[string][char]13;$crlf=$cr+$lf
    P0O-Need ($t.EndsWith($crlf) -and -not $t.Replace($crlf,'').Contains($lf) -and
              -not $t.Replace($crlf,'').Contains($cr)) 'receipt-crlf'
    $lines=$t.Split([string[]]@($crlf),[System.StringSplitOptions]::None)
    P0O-Need ($lines.Count -eq 22 -and $lines[21] -ceq '') 'receipt-count'
    $names=@('inbox-powershell','inbox-authenticode-cmdlet','ps7-executable','ps7-managed-entry',
        'ps7-engine','ps7-security-cmdlets','ps7-utility-cmdlets','ps7-management-cmdlets',
        'ps7-hostfxr','ps7-hostpolicy','ps7-coreclr','ps7-clrjit','ps7-corelib','ps7-roslyn',
        'ps7-roslyn-csharp','ps7-security-manifest','ps7-utility-manifest','ps7-management-manifest',
        'ps7-deps','ps7-runtimeconfig')
    $pattern='^FLITZ_PS7_STOCK_ROLE label=([a-z0-9-]{1,48}) bytes=([1-9][0-9]{0,8}) sha256=([a-f0-9]{64}) signature=(VALID_OS|OBSERVED) type=(Authenticode|Catalog|DATA) thumb=([A-F0-9]{40}|NONE) certsha256=([a-f0-9]{64}|NONE) timestampsha256=([a-f0-9]{64}|NONE) reads=([1-9][0-9]{0,4}) eof=2 managed_close=1$'
    $sum=0L
    for ($i=0;$i -lt 20;$i++) {
        P0O-Need ($lines[$i] -cmatch $pattern) 'receipt-row'
        $m=$Matches;$extent=[long]$m[2];$reads=[int]$m[9]
        $minReads=2L*([long][Math]::Ceiling($extent/65536.0)+1L)
        P0O-Need ($m[1] -ceq $names[$i] -and $extent -le 67108864L -and
                  $sum -le 268435456L-$extent -and $reads -ge $minReads -and $reads -le 8194) 'receipt-role'
        if ($i -lt 18) {
            P0O-Need ($m[4] -ceq 'VALID_OS' -and $m[5] -cin @('Authenticode','Catalog') -and
                      $m[6] -cne 'NONE' -and $m[7] -cne 'NONE' -and
                      ($i -lt 2 -or $m[8] -cne 'NONE')) 'receipt-signature'
        } else {
            P0O-Need ($m[4] -ceq 'OBSERVED' -and $m[5] -ceq 'DATA' -and
                      $m[6] -ceq 'NONE' -and $m[7] -ceq 'NONE' -and $m[8] -ceq 'NONE') 'receipt-data'
        }
        $sum+=$extent
    }
    $expected='FLITZ_PS7_STOCK_P0 PASS roles=20 signed=18 data_only=2 bytes={0} image={1} image_os={2} managed_close=20 candidate_ps7_exec=NO pester=NO full_runtime=UNASSESSED native_file_id=SEPARATE os_bootstrap=TRUSTED_PROVIDER os_signature_network=UNASSESSED' -f $sum,$Version,$Image
    P0O-Need ($lines[20] -ceq $expected) 'receipt-final'
    return [ordered]@{lines=$lines;bytes=$sum;sha=(P0O-Sha $Stdout)}
}
function Invoke-FlitzPester590HostedOwner {
    param([string]$ExpectedRepo,[string]$ExpectedParent,[string]$ExpectedImage,
        [int]$ExpectedOwnerBytes,[string]$ExpectedOwnerSha)
    $ErrorActionPreference='Stop';$attempted=$false;$closed=$false;$ownerProcess=$null
    $originalModulePath=$env:PSModulePath;$originalAutoload=$PSModuleAutoLoadingPreference
    try {
        $inbox='C:\Windows\System32\WindowsPowerShell\v1.0';$exe=$inbox+'\powershell.exe'
        P0O-Need ($PSVersionTable.PSEdition -ceq 'Desktop' -and
                  $PSVersionTable.PSVersion.Major -eq 5 -and $PSVersionTable.PSVersion.Minor -eq 1 -and
                  [Environment]::Is64BitProcess -and $PSHOME -ceq $inbox) 'owner-bootstrap'
        $proc=[System.Diagnostics.Process]::GetCurrentProcess()
        try {P0O-Need ($proc.MainModule.FileName -ceq $exe) 'owner-executable'} finally {$proc.Dispose()}
        $argv=[Environment]::GetCommandLineArgs()
        P0O-Need ($argv -ccontains '-NoProfile' -and $argv -ccontains '-NonInteractive' -and
                  $argv -ccontains '-File' -and -not ($argv -icontains '-ExecutionPolicy')) 'owner-command'
        P0O-Need ($ExpectedParent -cmatch '^[a-f0-9]{40}$' -and $ExpectedParent -cne ('0'*40) -and
                  $ExpectedOwnerBytes -gt 0 -and $ExpectedOwnerBytes -le 65536 -and
                  $ExpectedOwnerSha -cmatch '^[a-f0-9]{64}$') 'owner-literal'
        $repoId=if ($ExpectedRepo -ceq 'strmt7/FlitzZip') {1269047288L} elseif (
            $ExpectedRepo -ceq 'strmt7/FlitzFS') {1449269445L} elseif (
            $ExpectedRepo -ceq 'strmt7/FlitzRAM') {1519938174L} else {throw [System.InvalidOperationException]::new('repo')}
        $image=if ($ExpectedImage -ceq '20261213.394.1') {'win22'} elseif (
            $ExpectedImage -ceq '20261213.363.1') {'win25'} else {throw [System.InvalidOperationException]::new('image')}
        P0O-Need ($env:GITHUB_ACTIONS -ceq 'true' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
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
        P0O-Plain $exe $false;P0O-Plain ($inbox+'\Modules') $true
        $env:PSModulePath=$inbox+'\Modules';$PSModuleAutoLoadingPreference='All'
        P0O-Need (@(Get-Module -Name Pester -All).Count -eq 0) 'owner-no-pester'
        $work=$env:GITHUB_WORKSPACE;$temp=$env:RUNNER_TEMP
        P0O-Plain $work $true;P0O-Plain $temp $true
        P0O-Need ($work -cne $temp -and -not $temp.StartsWith($work+'\',[StringComparison]::OrdinalIgnoreCase) -and
                  -not $work.StartsWith($temp+'\',[StringComparison]::OrdinalIgnoreCase)) 'owner-separate-temp'
        $eventPath=$temp+'\_github_workflow\event.json'
        P0O-Need ($env:GITHUB_EVENT_PATH -ceq $eventPath) 'owner-event-path'
        $event=P0O-Read $eventPath 1048576
        P0O-Event $event.data $ExpectedRepo $repoId $ExpectedParent $env:GITHUB_SHA
        $PSModuleAutoLoadingPreference='None'
        $ownerPath=$work+'\tools\ci\flitz_pester_host_owner.ps1';$sourcePath=$work+'\tools\ci\flitz_pester_host_p0.ps1'
        $owner=P0O-Read $ownerPath 65536
        P0O-Need ($owner.bytes -eq $ExpectedOwnerBytes -and $owner.sha -ceq $ExpectedOwnerSha) 'owner-source-pin'
        $source=P0O-Read $sourcePath 16384
        if ($source.bytes -eq 15045 -and $source.sha -ceq '216faa062932a467367c98d0100b1daf81052319a8ea01b178b364be20a05da6') {
            $suffix='exit (Invoke-FlitzPester590HostP0)'+[char]10
            $childBytes=15080;$childSha='2b590e0eedbec9b71a3ebb19810389727811b7a229460f385e574a388f583843'
        } elseif ($source.bytes -eq 15277 -and $source.sha -ceq 'cd326b7aadc330eeb68bfbb8604f986e0639fd9c45f0d5ef98a40d948a994c11') {
            $suffix='exit (Invoke-FlitzPester590HostP0)'+[char]13+[char]10
            $childBytes=15313;$childSha='d80ad267ba0720b3d2bb9063be9aa9a3e3e77f65c0aeaa52ef79bff33b5ff6a2'
        } else {throw [System.InvalidOperationException]::new('P0-source-pin')}
        $tail=[System.Text.Encoding]::ASCII.GetBytes($suffix)
        $payload=[byte[]]::new($source.bytes+$tail.Length)
        [Array]::Copy($source.data,0,$payload,0,$source.bytes);[Array]::Copy($tail,0,$payload,$source.bytes,$tail.Length)
        P0O-Need ($payload.Length -eq $childBytes -and (P0O-Sha $payload) -ceq $childSha) 'P0-child-pin'
        $stage=$temp+'\flitz-pester-host-p0-'+[Guid]::NewGuid().ToString('N')
        # Fresh GUID, provider-owned namespace; not a hostile namespace claim.
        P0O-Need (-not [System.IO.Directory]::Exists($stage) -and -not [System.IO.File]::Exists($stage)) 'stage-new'
        $null=[System.IO.Directory]::CreateDirectory($stage)
        P0O-Plain $stage $true
        P0O-Roster $stage $false
        $child=$stage+'\invoke.ps1'
        $stream=[System.IO.FileStream]::new($child,[System.IO.FileMode]::CreateNew,[System.IO.FileAccess]::Write,
            [System.IO.FileShare]::None,65536,[System.IO.FileOptions]::WriteThrough)
        try {$stream.Write($payload,0,$payload.Length);$stream.Flush($true)} finally {$stream.Dispose()}
        $created=P0O-Read $child 16384
        P0O-Need ($created.bytes -eq $childBytes -and $created.sha -ceq $childSha) 'child-readback'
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
        P0O-Rejoin $ownerPath 65536 $owner;P0O-Rejoin $sourcePath 16384 $source
        P0O-Rejoin $eventPath 1048576 $event;P0O-Rejoin $child 16384 $created
        $ownerProcess=[System.Diagnostics.Process]::new();$ownerProcess.StartInfo=$psi
        $attempted=$true;P0O-Need ($ownerProcess.Start()) 'child-start'
        $ownerProcess.StandardInput.Close()
        $result=P0O-Pipes $ownerProcess
        P0O-Need ($result.eof -eq 2 -and $ownerProcess.HasExited) 'child-terminal'
        $closed=$true;$ownerProcess.Dispose();$ownerProcess=$null
        P0O-Rejoin $ownerPath 65536 $owner;P0O-Rejoin $sourcePath 16384 $source
        P0O-Rejoin $eventPath 1048576 $event;P0O-Rejoin $child 16384 $created
        P0O-Roster $stage $true
        P0O-Need (@(Get-Module -Name Pester -All).Count -eq 0) 'owner-post'
        P0O-Need ($result.rc -eq 0 -and $result.stderr.Length -eq 0) 'child-refused'
        $receipt=P0O-Receipt $result.stdout $ExpectedImage $image
        for ($i=0;$i -lt 21;$i++) {[Console]::WriteLine($receipt.lines[$i])}
        [Console]::WriteLine(('FLITZ_PESTER_P0_OWNER PASS roles=20 child_stdout_bytes={0} child_stdout_sha256={1} child_stderr_bytes=0 child_source_sha256={2} natural_rc=0 eof=2 source_event_rejoin=YES no_candidate_exec=YES pester=NO provider_stock_only=YES' -f
            $result.stdout.Length,$receipt.sha,$childSha))
        return 0
    } catch {
        if ($attempted -and -not $closed) {P0O-Unknown}
        [Console]::WriteLine('FLITZ_PESTER_P0_OWNER HOLD no_successor=YES')
        return 78
    } finally {
        $env:PSModulePath=$originalModulePath;$PSModuleAutoLoadingPreference=$originalAutoload
    }
}
