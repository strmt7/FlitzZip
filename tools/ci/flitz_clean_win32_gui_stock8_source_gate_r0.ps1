# Source-only dormant GUI held-event relation. No process or file acquisition.
# A separately reviewed current-event, stock Git, and held-source owner is
# mandatory before any future import or actual stock metadata operation.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$script:GuiHeldEventEnabled = $false
$script:GuiHeldRequiredParent = '0000000000000000000000000000000000000000'
$script:GuiHeldStockGitQualified = $false

function Test-GuiHeldExactString($Value,$Expected) {
    return ($Value -is [string] -and $Expected -is [string] -and [string]::Equals($Value,$Expected,[StringComparison]::Ordinal))
}
function Test-GuiHeldPositiveOid($Value) {
    return ($Value -is [string] -and $Value -cmatch '\A[0-9a-f]{40}\z' -and $Value -cne '0000000000000000000000000000000000000000')
}
function Test-GuiHeldExactKeySet($Value,[string[]]$Names) {
    if($Value -isnot [Collections.IDictionary] -or $Value.Count -ne $Names.Count) {return $false}
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($key in $Value.Keys) {
        if($key -isnot [string] -or -not $seen.Add($key)) {return $false}
    }
    foreach($name in $Names) {if(-not $seen.Contains($name)) {return $false}}
    return $true
}
function Get-GuiHeldEventDecision($Enabled,$RequiredParent,$EventRecord) {
    if($Enabled -isnot [bool] -or $RequiredParent -isnot [string]) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    if(-not $Enabled) {
        if($RequiredParent -ceq '0000000000000000000000000000000000000000') {return 'KNOWN_DORMANT_NO_ENTRY'}
        return 'KNOWN_PRE_ENTRY_REFUSAL'
    }
    if(-not (Test-GuiHeldPositiveOid $RequiredParent)) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    $names=@('repository','owner','event','ref','refType','actor','triggeringActor','attempt','private','visibility',
        'created','deleted','forced','before','after','sha','workflowSha','workflowRef','workspace')
    if(-not (Test-GuiHeldExactKeySet $EventRecord $names)) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    $fixed=[ordered]@{
        repository='strmt7/FlitzZip';owner='strmt7';event='push';ref='refs/heads/main';refType='branch';
        actor='strmt7';triggeringActor='strmt7';attempt='1';visibility='public';
        workflowRef='strmt7/FlitzZip/.github/workflows/clean-readonly-win32-gui-stock8-metadata.yml@refs/heads/main';
        workspace='D:\a\FlitzZip\FlitzZip'
    }
    foreach($name in $fixed.Keys) {if(-not (Test-GuiHeldExactString $EventRecord[$name] $fixed[$name])) {return 'KNOWN_PRE_ENTRY_REFUSAL'}}
    foreach($name in @('private','created','deleted','forced')) {
        if($EventRecord[$name] -isnot [bool] -or $EventRecord[$name]) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    }
    foreach($name in @('before','after','sha','workflowSha')) {
        if(-not (Test-GuiHeldPositiveOid $EventRecord[$name])) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    }
    if($EventRecord.before -cne $RequiredParent -or $EventRecord.before -ceq $EventRecord.after -or
       $EventRecord.after -cne $EventRecord.sha -or $EventRecord.sha -cne $EventRecord.workflowSha) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    return 'PRELIMINARY_EVENT_ONLY'
}
function Get-GuiHeldGitPlan($Before,$Head) {
    # Literal, read-only argv records. This function never starts a child.
    if(-not (Test-GuiHeldPositiveOid $Before) -or -not (Test-GuiHeldPositiveOid $Head) -or $Before -ceq $Head) {throw 'GUI_HELD_GIT_OID'}
    $prefix=[string[]]@('C:\Program Files\Git\bin\git.exe','--no-optional-locks','--no-replace-objects','--literal-pathspecs','-C','D:\a\FlitzZip\FlitzZip')
    $records=@(
        [ordered]@{role='version';argv=[string[]]($prefix+@('--version'));stdoutCap=128;stderrCap=8192},
        [ordered]@{role='checkedOut';argv=[string[]]($prefix+@('rev-parse','--verify','HEAD^{commit}'));stdoutCap=128;stderrCap=8192},
        [ordered]@{role='singleParent';argv=[string[]]($prefix+@('rev-list','--parents','-n','1',$Head));stdoutCap=128;stderrCap=8192},
        [ordered]@{role='headTree';argv=[string[]]($prefix+@('rev-parse','--verify',($Head+'^{tree}')));stdoutCap=128;stderrCap=8192},
        [ordered]@{role='priorLeafRows';argv=[string[]]($prefix+@('ls-tree','-r','-z','--full-tree',$Before));stdoutCap=262144;stderrCap=8192},
        [ordered]@{role='currentLeafRows';argv=[string[]]($prefix+@('ls-tree','-r','-z','--full-tree',$Head));stdoutCap=262144;stderrCap=8192},
        [ordered]@{role='exactDiff';argv=[string[]]($prefix+@('diff-tree','--no-commit-id','--raw','-z','-r','--no-renames','--no-abbrev',$Before,$Head,'--'));stdoutCap=4096;stderrCap=8192}
    )
    return ,$records
}
function Test-GuiHeldPath($Path) {
    if($Path -isnot [string] -or $Path.Length -lt 1 -or $Path.Length -gt 130 -or
       $Path -cnotmatch '\A[A-Za-z0-9._+/@ -]+\z') {return $false}
    $parts=$Path.Split([char]'/')
    if($parts.Count -gt 6) {return $false}
    foreach($part in $parts) {
        if($part.Length -lt 1 -or $part -ceq '.' -or $part -ceq '..' -or
           $part.EndsWith('.', [StringComparison]::Ordinal) -or $part.EndsWith(' ', [StringComparison]::Ordinal) -or
           $part.Equals('.git',[StringComparison]::OrdinalIgnoreCase)) {return $false}
    }
    return $true
}
function ConvertFrom-GuiHeldRowSet($Raw,$ExpectedCount,$ExpectedBytes) {
    # The current exact native roster contains only ordinary 100644 ASCII paths.
    if($Raw -isnot [byte[]] -or $ExpectedCount -isnot [int] -or $ExpectedBytes -isnot [int] -or
       $ExpectedCount -lt 1 -or $ExpectedCount -gt 2024 -or $ExpectedBytes -lt 1 -or $ExpectedBytes -gt 262144 -or
       $Raw.Length -ne $ExpectedBytes -or $Raw[$Raw.Length-1] -ne 0) {throw 'GUI_HELD_ROW_EXTENT'}
    foreach($byte in $Raw) {if($byte -ne 0 -and $byte -ne 9 -and ($byte -lt 32 -or $byte -gt 126)) {throw 'GUI_HELD_ROW_ASCII'}}
    $lines=[Text.Encoding]::ASCII.GetString($Raw).Split([char]0)
    if($lines.Count -ne ($ExpectedCount+1) -or $lines[-1] -cne '') {throw 'GUI_HELD_ROW_COUNT'}
    $rows=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    $prefixes=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::OrdinalIgnoreCase)
    $previous=$null
    for($i=0;$i -lt $ExpectedCount;$i++) {
        $line=$lines[$i]
        $m=[regex]::Match($line,'\A100644 blob ([0-9a-f]{40})\t(.+)\z',[Text.RegularExpressions.RegexOptions]::CultureInvariant)
        if(-not $m.Success) {throw 'GUI_HELD_ROW_GRAMMAR'}
        $id=$m.Groups[1].Value;$path=$m.Groups[2].Value
        if(-not (Test-GuiHeldPositiveOid $id) -or -not (Test-GuiHeldPath $path) -or $rows.ContainsKey($path)) {throw 'GUI_HELD_ROW_PATH'}
        if($null -ne $previous -and [string]::CompareOrdinal($previous,$path) -ge 0) {throw 'GUI_HELD_ROW_ORDER'}
        $previous=$path
        $parts=$path.Split([char]'/')
        for($n=1;$n -le $parts.Count;$n++) {
            $prefix=[string]::Join('/',[string[]]$parts[0..($n-1)])
            if($prefixes.ContainsKey($prefix)) {
                if($prefixes[$prefix] -cne $prefix) {throw 'GUI_HELD_ROW_CASEFOLD'}
            }else {$prefixes.Add($prefix,$prefix)}
        }
        $rows.Add($path,$id)
    }
    foreach($path in $rows.Keys) {
        $parts=$path.Split([char]'/')
        for($n=1;$n -lt $parts.Count;$n++) {
            if($rows.ContainsKey([string]::Join('/',[string[]]$parts[0..($n-1)]))) {throw 'GUI_HELD_ROW_FILE_PARENT'}
        }
    }
    return ,$rows
}
function Get-GuiHeldNativeHash($Kind,$Raw) {
    # SHA-1 is only the native Git object identity; strong SHA-256 is separate.
    if($Kind -isnot [string] -or ($Kind -cne 'tree' -and $Kind -cne 'blob') -or $Raw -isnot [byte[]] -or $Raw.Length -gt 262144) {throw 'GUI_HELD_HASH_SCOPE'}
    $header=[Text.Encoding]::ASCII.GetBytes($Kind+' '+$Raw.Length.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0)
    $wire=[byte[]]($header+$Raw)
    return [ordered]@{strong=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Raw)).ToLowerInvariant();
        native=[Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($wire)).ToLowerInvariant();
        git256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($wire)).ToLowerInvariant()}
}
function Get-GuiHeldTreeNode($Node,$Depth) {
    if($Depth -isnot [int] -or $Depth -lt 0 -or $Depth -gt 5 -or $Node.Count -lt 1 -or $Node.Count -gt 2024) {throw 'GUI_HELD_TREE_DEPTH'}
    $keyToName=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    foreach($name in $Node.Keys) {
        $entry=$Node[$name]
        $sortKey=if($entry.kind -ceq 'TREE'){$name+'/'}else{$name}
        $keyToName.Add($sortKey,$name)
    }
    $keys=[string[]]@($keyToName.Keys);[Array]::Sort($keys,[StringComparer]::Ordinal)
    $body=[Collections.Generic.List[byte]]::new()
    foreach($key in $keys) {
        $name=$keyToName[$key];$entry=$Node[$name]
        if($entry.kind -ceq 'TREE') {
             $mode='40000';$id=Get-GuiHeldTreeNode $entry.rows ($Depth+1)
        }elseif($entry.kind -ceq 'BLOB') {$mode='100644';$id=$entry.id}
        else {throw 'GUI_HELD_TREE_KIND'}
        if(-not (Test-GuiHeldPositiveOid $id)) {throw 'GUI_HELD_TREE_ID'}
        $body.AddRange([Text.Encoding]::ASCII.GetBytes($mode+' '+$name+[char]0))
        $body.AddRange([Convert]::FromHexString($id))
        if($body.Count -gt 262144) {throw 'GUI_HELD_TREE_CAP'}
    }
    return (Get-GuiHeldNativeHash 'tree' $body.ToArray()).native
}
function Get-GuiHeldTreeRoot($Rows) {
    if($Rows -isnot [Collections.Generic.Dictionary[string,string]] -or $Rows.Count -lt 1 -or $Rows.Count -gt 2024) {throw 'GUI_HELD_TREE_ROWS'}
    $root=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($path in $Rows.Keys) {
        $parts=$path.Split([char]'/');$node=$root
        for($i=0;$i -lt ($parts.Count-1);$i++) {
            $name=$parts[$i]
            if(-not $node.ContainsKey($name)) {$node.Add($name,@{kind='TREE';rows=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)})}
            if($node[$name].kind -cne 'TREE') {throw 'GUI_HELD_TREE_COLLISION'}
            $node=$node[$name].rows
        }
        if($node.ContainsKey($parts[-1])) {throw 'GUI_HELD_TREE_COLLISION'}
        $node.Add($parts[-1],@{kind='BLOB';id=$Rows[$path]})
    }
    return (Get-GuiHeldTreeNode $root 0)
}
function Get-GuiHeldTreeDecision($Head,$Before,$HeadTree,$BeforeTree,$Closed,$OldRaw,$NewRaw,$Count,$Bytes,$Diff,$ParentLine) {
    # Only complete already-retired synthetic/source-owner captures accepted.
    # No stock Git executable or actual child is invoked by this source.
    if($Closed -isnot [bool] -or -not $Closed) {return 'STICKY_UNKNOWN79'}
    try {
        foreach($oid in @($Head,$Before,$HeadTree,$BeforeTree)) {if(-not (Test-GuiHeldPositiveOid $oid)) {throw 'GUI_HELD_TREE_OID'}}
        if($Head -ceq $Before -or $ParentLine -isnot [string] -or $ParentLine -cne ($Head+' '+$Before+[char]10)) {throw 'GUI_HELD_PARENT'}
        $old=ConvertFrom-GuiHeldRowSet $OldRaw $Count $Bytes
        $new=ConvertFrom-GuiHeldRowSet $NewRaw $Count $Bytes
        if((Get-GuiHeldTreeRoot $old) -cne $BeforeTree -or (Get-GuiHeldTreeRoot $new) -cne $HeadTree) {throw 'GUI_HELD_TREE_ROOT'}
        $paths=[string[]]@('.github/workflows/clean-readonly-win32-gui-stock8-metadata.yml','tools/ci/flitz_clean_win32_gui_stock8_metadata_r0.ps1')
        $changed=[Collections.Generic.List[string]]::new()
        foreach($path in $old.Keys) {
            if(-not $new.ContainsKey($path)) {throw 'GUI_HELD_MISSING_ROW'}
            if($old[$path] -cne $new[$path]) {$changed.Add($path)}
        }
        if($changed.Count -ne 2 -or -not $changed.Contains($paths[0]) -or -not $changed.Contains($paths[1])) {throw 'GUI_HELD_CHANGED_ROSTER'}
        $expected=[Collections.Generic.List[byte]]::new()
        foreach($path in $paths) {
            $entry=':100644 100644 '+$old[$path]+' '+$new[$path]+' M'+[char]0+$path+[char]0
            $expected.AddRange([Text.Encoding]::ASCII.GetBytes($entry))
        }
        if($Diff -isnot [byte[]] -or $Diff.Length -ne 315 -or
           [Convert]::ToHexString($Diff) -cne [Convert]::ToHexString($expected.ToArray())) {throw 'GUI_HELD_DIFF_EXACT'}
        return 'PRELIMINARY_TREE_RELATION_ONLY'
    }catch {return 'KNOWN_GIT_REFUSAL_AFTER_RETIRE'}
}
function Get-GuiHeldRetiredGitDecision($Receipts,$Head,$Before,$HeadTree,$BeforeTree,$Count,$Bytes) {
    # All entered primitive ownership is checked before any known policy
    # refusal. Pure control relation only; not a direct-process receipt.
    if($Receipts -isnot [array] -or $Receipts.Count -ne 7) {return 'STICKY_UNKNOWN79'}
    $names=@('role','natural','stdoutClosed','stderrClosed','processClosed','stdout','stderr')
    $stdoutCaps=[int[]]@(128,128,128,128,262144,262144,4096)
    for($i=0;$i -lt $Receipts.Count;$i++) {
        $r=$Receipts[$i]
        if(-not (Test-GuiHeldExactKeySet $r $names) -or $r.role -isnot [string] -or $r.natural -isnot [int] -or
           $r.natural -lt 0 -or $r.natural -gt 255 -or $r.stdout -isnot [byte[]] -or $r.stderr -isnot [byte[]]) {return 'STICKY_UNKNOWN79'}
        if($r.stdout.Length -gt $stdoutCaps[$i] -or $r.stderr.Length -gt 8192) {return 'STICKY_UNKNOWN79'}
        foreach($key in @('stdoutClosed','stderrClosed','processClosed')) {
            if($r[$key] -isnot [bool] -or -not $r[$key]) {return 'STICKY_UNKNOWN79'}
        }
    }
    try {
        $plan=Get-GuiHeldGitPlan $Before $Head
        if($plan -isnot [array] -or $plan.Count -ne 7) {return 'STICKY_UNKNOWN79'}
        for($i=0;$i -lt $plan.Count;$i++) {
            $spec=$plan[$i]
            if($spec.stdoutCap -isnot [int] -or $spec.stderrCap -isnot [int] -or $spec.stdoutCap -ne $stdoutCaps[$i] -or $spec.stderrCap -ne 8192) {return 'STICKY_UNKNOWN79'}
        }
        for($i=0;$i -lt $Receipts.Count;$i++) {
            $r=$Receipts[$i];$spec=$plan[$i]
            if($r.role -cne $spec.role -or $r.natural -ne 0 -or $r.stderr.Length -ne 0) {return 'KNOWN_GIT_REFUSAL_AFTER_RETIRE'}
        }
        foreach($i in @(0,1,2,3)) {
            foreach($byte in $Receipts[$i].stdout) {if($byte -ne 10 -and ($byte -lt 32 -or $byte -gt 126)) {throw 'GUI_HELD_GIT_ASCII'}}
        }
        $a=[Text.Encoding]::ASCII
        if($a.GetString($Receipts[0].stdout) -cne ('git version 2.56.1.windows.2'+[char]10) -or
           $a.GetString($Receipts[1].stdout) -cne ($Head+[char]10) -or
           $a.GetString($Receipts[3].stdout) -cne ($HeadTree+[char]10)) {return 'KNOWN_GIT_REFUSAL_AFTER_RETIRE'}
        return Get-GuiHeldTreeDecision $Head $Before $HeadTree $BeforeTree $true $Receipts[4].stdout $Receipts[5].stdout $Count $Bytes $Receipts[6].stdout ($a.GetString($Receipts[2].stdout))
    }catch {return 'KNOWN_GIT_REFUSAL_AFTER_RETIRE'}
}
function Get-GuiHeldCanonicalByteVector($Raw,$Role) {
    if($Raw -isnot [byte[]] -or $Role -isnot [string] -or $Role -cnotin @('carrier','helper','workflow')) {throw 'GUI_HELD_SOURCE_ROLE'}
    $cap=if($Role -ceq 'carrier'){98304}else{65536}
    if($Raw.Length -lt 1 -or $Raw.Length -gt $cap -or $Raw[-1] -ne 10) {throw 'GUI_HELD_SOURCE_EXTENT'}
    foreach($byte in $Raw) {if($byte -eq 0 -or $byte -gt 126 -or ($byte -lt 32 -and $byte -cnotin @(9,10,13))) {throw 'GUI_HELD_SOURCE_ASCII'}}
    $lf=[Collections.Generic.List[byte]]::new()
    for($i=0;$i -lt $Raw.Length;$i++) {
        $byte=$Raw[$i]
        if($Role -ceq 'workflow') {
            if($byte -eq 13) {throw 'GUI_HELD_SOURCE_EOL'}
            $lf.Add($byte)
        }else {
            if($byte -eq 13) {
                if($i+1 -ge $Raw.Length -or $Raw[$i+1] -ne 10) {throw 'GUI_HELD_SOURCE_EOL'}
                $i++;$lf.Add([byte]10)
            }elseif($byte -eq 10) {throw 'GUI_HELD_SOURCE_EOL'}else {$lf.Add($byte)}
        }
    }
    return ,($lf.ToArray())
}
function Test-GuiHeldSourcePin($Raw,$Role,$ExpectedTransport,$ExpectedLF) {
    try {
        foreach($pin in @($ExpectedTransport,$ExpectedLF)) {
            if(-not (Test-GuiHeldExactKeySet $pin @('bytes','strong','native','git256')) -or
               $pin.bytes -isnot [int] -or $pin.bytes -lt 1 -or
               $pin.strong -isnot [string] -or $pin.strong -cnotmatch '\A[0-9a-f]{64}\z' -or
               -not (Test-GuiHeldPositiveOid $pin.native) -or $pin.git256 -isnot [string] -or
               $pin.git256 -cnotmatch '\A[0-9a-f]{64}\z') {return $false}
        }
        $lf=Get-GuiHeldCanonicalByteVector $Raw $Role
        $rawHash=Get-GuiHeldNativeHash 'blob' $Raw
        $lfHash=Get-GuiHeldNativeHash 'blob' $lf
        return ($Raw.Length -eq $ExpectedTransport.bytes -and $rawHash.strong -ceq $ExpectedTransport.strong -and
            $rawHash.native -ceq $ExpectedTransport.native -and $rawHash.git256 -ceq $ExpectedTransport.git256 -and
            $lf.Length -eq $ExpectedLF.bytes -and $lfHash.strong -ceq $ExpectedLF.strong -and
            $lfHash.native -ceq $ExpectedLF.native -and $lfHash.git256 -ceq $ExpectedLF.git256)
    }catch {return $false}
}
function Get-GuiHeldSourceDecision($KnownClosed,$ExactPin,$StockQualified) {
    if($KnownClosed -isnot [bool] -or -not $KnownClosed -or $ExactPin -isnot [bool] -or $StockQualified -isnot [bool]) {return 'STICKY_UNKNOWN79'}
    if(-not $ExactPin) {return 'KNOWN_SOURCE_REFUSAL_AFTER_RETIRE'}
    if(-not $StockQualified) {return 'KNOWN_PRE_ENTRY_REFUSAL'}
    return 'PRELIMINARY_SOURCE_RELATION_ONLY'
}
function Get-GuiHeldReadDecision($Requested,$Returned,$Eof) {
    if($Requested -isnot [int] -or $Returned -isnot [int] -or $Eof -isnot [bool]) {return 'STICKY_UNKNOWN79'}
    if($Eof) {if($Requested -eq 1 -and $Returned -eq 0){return 'KNOWN_EOF_ONLY'};return 'STICKY_UNKNOWN79'}
    if($Requested -lt 1 -or $Requested -gt 65536 -or $Returned -ne $Requested) {return 'STICKY_UNKNOWN79'}
    return 'KNOWN_EXACT_PROGRESS_ONLY'
}
function Get-GuiHeldCloseDecision($DisposeEmpty,$CanRead,$CanWrite,$CanSeek,$ExactPost) {
    foreach($value in @($DisposeEmpty,$CanRead,$CanWrite,$CanSeek,$ExactPost)) {if($value -isnot [bool]) {return 'STICKY_UNKNOWN79'}}
    if($DisposeEmpty -and -not $CanRead -and -not $CanWrite -and -not $CanSeek -and $ExactPost) {return 'KNOWN_CLOSE_ONLY'}
    return 'STICKY_UNKNOWN79'
}
function Get-GuiHeldLatchDecision($Phase,$Invoked,$Sticky) {
    if($Phase -isnot [string] -or $Invoked -isnot [bool] -or $Sticky -isnot [bool] -or $Sticky) {return 'STICKY_UNKNOWN79'}
    switch -CaseSensitive ($Phase) {
        'FRESH' {if(-not $Invoked){return 'KNOWN_DORMANT_NO_ENTRY'}}
        'KNOWN_METADATA' {if($Invoked){return 'KNOWN_CONSUMED_NO_SUCCESSOR'}}
        'KNOWN_REFUSAL' {return 'KNOWN_CONSUMED_NO_SUCCESSOR'}
        'ENTERED' {return 'STICKY_UNKNOWN79'}
    }
    return 'STICKY_UNKNOWN79'
}
# Deliberate unconditional refusal; no execution path to Git, source holders,
# stock helper or any Windows API. Future carrier ownership must be qualified
# independently and an exact new source revision approved before activation.
if($script:GuiHeldEventEnabled -isnot [bool] -or $script:GuiHeldEventEnabled -or
   $script:GuiHeldStockGitQualified -isnot [bool] -or $script:GuiHeldStockGitQualified -or
   $script:GuiHeldRequiredParent -cne '0000000000000000000000000000000000000000') {throw 'GUI_HELD_EVENT_DORMANT_LATCH_CONTRADICTION'}
throw [InvalidOperationException]::new('GUI_HELD_EVENT_DORMANT_SOURCE_ONLY')
