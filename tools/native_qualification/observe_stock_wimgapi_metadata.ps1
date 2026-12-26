# Original nonshipping standard public-hosted x64 WIMGAPI fixed metadata observation.
# No WIM/provider API, signer, compiler/linker, package acquisition, vendor body export or product.
Microsoft.PowerShell.Core\Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Assert-ProbePredicate([bool]$ok,[string]$reason){if(!$ok){$script:result.predicate=$reason;throw [InvalidOperationException]::new('fixed admission predicate')}}

function Get-ProbeStamp([IO.FileInfo]$f){
    $f.Refresh()
    Assert-ProbePredicate ($f.Exists -and $null -eq $f.LinkTarget -and
        (($f.Attributes -band ([IO.FileAttributes]::Directory -bor [IO.FileAttributes]::ReparsePoint -bor
            [IO.FileAttributes]::Device -bor [IO.FileAttributes]::Offline)) -eq 0) -and
        (([long]$f.Attributes -band 0x00450200L) -eq 0)) 'regular stable ordinary named file without sparse/virtual/recall'
    return ('{0}|{1}|{2}|{3}' -f $f.Length,$f.CreationTimeUtc.Ticks,$f.LastWriteTimeUtc.Ticks,[int]$f.Attributes)
}

function Assert-ProbeAncestor([string]$p){
    $d=[IO.DirectoryInfo]::new([IO.Path]::GetDirectoryName($p));$n=0
    while($null -ne $d){
        $d.Refresh();Assert-ProbePredicate ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'exact non-reparse ancestor'
        $d=$d.Parent;$n++;Assert-ProbePredicate ($n -le 16) 'ancestor bound'
    }
}

function Get-ProbeHash([IO.FileStream]$s,[long]$n){
    Assert-ProbePredicate ($s.Length -eq $n) 'exact held extent'
    $s.Position=0;$h=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($s)).ToLowerInvariant()
    Assert-ProbePredicate ($s.Position -eq $n -and $s.Length -eq $n) 'exact held read'
    return $h
}

function Confirm-ProbeBody($heldRole){
    Assert-ProbePredicate ((Get-ProbeStamp $heldRole.file) -ceq $heldRole.row.stamp) 'same ordinary named role before held repeat'
    Assert-ProbePredicate ((Get-ProbeHash $heldRole.stream $heldRole.row.bytes) -ceq $heldRole.row.sha256 -and (Get-ProbeStamp $heldRole.file) -ceq $heldRole.row.stamp) 'same exact held body'
    Assert-ProbeAncestor $heldRole.file.FullName;$heldRole.row.repeat=$true
}

function Assert-ProbeCondition([bool]$ok,[string]$reason){Assert-ProbePredicate $ok $reason}

function Get-ProbeAccess([IO.FileSystemInfo]$f,[string]$role){
    $script:result.accessRole=$role
    $acl=[IO.FileSystemAclExtensions]::GetAccessControl($f)
    $owner=$acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    $ti='S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'
    $trusted=@('S-1-5-18','S-1-5-32-544',$ti)
    Assert-ProbePredicate ($owner -cin $trusted) 'stock role owner'
    $rules=$acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier])
    Assert-ProbePredicate ($rules.Count -gt 0 -and $rules.Count -le 128) 'bounded stock ACL rules'
    for($ordinal=0;$ordinal -lt $rules.Count;$ordinal++){
        $rule=$rules[$ordinal]
        if($rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and $rule.IdentityReference.Value -cnotin $trusted){
            $mask=[long]$rule.FileSystemRights -band 0x500d0156L
            if($mask -ne 0){
                $sid=$rule.IdentityReference.Value
                $current=[Security.Principal.WindowsIdentity]::GetCurrent()
                try{$isCurrent=$null -ne $current.User -and $sid -ceq $current.User.Value}finally{$current.Dispose()}
                $category=if($isCurrent){'CURRENT_PRINCIPAL'}
                elseif($sid -ceq 'S-1-5-32-545'){'BUILTIN_USERS'}
                elseif($sid -ceq 'S-1-5-11'){'AUTHENTICATED_USERS'}
                elseif($sid -ceq 'S-1-1-0'){'EVERYONE'}
                elseif($sid -ceq 'S-1-15-2-1'){'APPLICATION_PACKAGES'}
                elseif($sid -ceq 'S-1-15-2-2'){'RESTRICTED_APP_PACKAGES'}
                elseif($sid -ceq 'S-1-3-0'){'CREATOR_OWNER'}
                elseif($sid -ceq 'S-1-3-1'){'CREATOR_GROUP'}
                else{'OTHER_NON_STOCK'}
                $inherit=[int]$rule.InheritanceFlags
                $propagate=[int]$rule.PropagationFlags
                $directory=$f -is [IO.DirectoryInfo]
                $observation=[ordered]@{
                    role=$role;ordinal=$ordinal;ruleCount=$rules.Count;
                    category=$category;currentPrincipal=$isCurrent;writeLikeMask=$mask;
                    inherited=[bool]$rule.IsInherited;directory=$directory;
                    inheritanceFlags=$inherit;propagationFlags=$propagate
                }
                # A CREATOR_OWNER inherit-only placeholder does not control
                # access to this attached directory (Microsoft ACE_HEADER
                # and ACE inheritance rules). No exception for files, mapped
                # creator SIDs, effective ACEs or any other principal. All
                # selected files retain the original independent check.
                $fixedInherited=$role -cin @('sdk-um','sdk-um-lib')
                $fixedExplicit=$role -ceq 'system32'
                if($directory -and $sid -ceq 'S-1-3-0' -and !$isCurrent -and
                    $inherit -eq 3 -and $propagate -eq 2 -and $mask -eq 268435456L -and $rules.Count -eq 13 -and
                    (($fixedInherited -and $rule.IsInherited -and $ordinal -eq 8) -or
                    ($fixedExplicit -and !$rule.IsInherited -and $ordinal -eq 0))){
                    # Exact prior current-image directory receipt and ordinary
                    # raw inherit-only placeholder; no file/effective/other SID.
                    $raw=[Security.AccessControl.RawSecurityDescriptor]::new($acl.GetSecurityDescriptorBinaryForm(),0)
                    Assert-ProbePredicate ($raw.Owner.Value -ceq $owner -and
                        ($raw.ControlFlags -band [Security.AccessControl.ControlFlags]::DiscretionaryAclPresent) -ne 0 -and
                        $null -ne $raw.DiscretionaryAcl -and $raw.DiscretionaryAcl.Count -le 128) 'exact ordinary bounded directory DACL'
                    $wantFlags=if($fixedInherited){27}else{11}
                    $matchesRaw=0
                    foreach($ace in $raw.DiscretionaryAcl){
                        if($ace -is [Security.AccessControl.KnownAce] -and $ace.SecurityIdentifier.Value -ceq 'S-1-3-0'){
                            Assert-ProbePredicate ($ace -is [Security.AccessControl.CommonAce] -and !$ace.IsCallback -and
                                $ace.AceQualifier -eq [Security.AccessControl.AceQualifier]::AccessAllowed -and
                                [int]$ace.AceFlags -eq $wantFlags -and
                                $ace.AccessMask -eq [int]$rule.FileSystemRights) 'one exact ordinary raw directory placeholder ACE'
                            $matchesRaw++
                        }
                    }
                    Assert-ProbePredicate ($matchesRaw -eq 1) 'exact one raw directory placeholder'
                    # Repeated checks of the exact directory and rule do not
                    # enlarge a receipt roster. Acceptance itself is unchanged.
                    $key=$f.FullName+'|'+$ordinal+'|'+$rules.Count+'|'+$mask+'|'+$rule.IsInherited+'|'+$inherit+'|'+$propagate
                    if($script:nonEffectiveCreatorOwnerKeys.Add($key)){
                        Assert-ProbePredicate ($script:nonEffectiveCreatorOwner.Count -lt 64) 'bounded distinct non-effective directory placeholder receipts'
                        $script:nonEffectiveCreatorOwner.Add($observation)
                    }else{$script:nonEffectiveCreatorOwnerRepeated++}
                    continue
                }
                $script:result.deniedAccess=$observation
                Assert-ProbePredicate $false 'no untrusted stock write-like allow ACE'
            }
        }
    }
    $sec=[Security.AccessControl.AccessControlSections]::Owner -bor [Security.AccessControl.AccessControlSections]::Group -bor [Security.AccessControl.AccessControlSections]::Access
    $sddl=$acl.GetSecurityDescriptorSddlForm($sec)
    Assert-ProbePredicate ($sddl.Length -gt 0 -and $sddl.Length -le 16384) 'bounded stock ACL'
    return ,([ordered]@{owner=$owner;sha256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($sddl))).ToLowerInvariant()})
}

function Read-ProbeU16([byte[]]$b,[long]$at){
    Assert-ProbeCondition ($at -ge 0 -and $at -le $b.LongLength-2) 'bounded PE u16'
    return [long][BitConverter]::ToUInt16($b,[int]$at)
}

function Read-ProbeU32([byte[]]$b,[long]$at){
    Assert-ProbeCondition ($at -ge 0 -and $at -le $b.LongLength-4) 'bounded PE u32'
    return [long][BitConverter]::ToUInt32($b,[int]$at)
}

function Get-ProbePeOffset([byte[]]$b,$sections,[long]$headers,[long]$rva,[long]$n){
    Assert-ProbeCondition ($rva -ge 0 -and $n -gt 0 -and $rva+$n -le 4294967296L) 'bounded PE RVA interval'
    if($rva -lt $headers){
        Assert-ProbeCondition ($rva+$n -le $headers -and $rva+$n -le $b.LongLength) 'header-backed RVA interval'
        return $rva
    }
    $count=0;$off=-1L
    foreach($z in $sections){
        if($rva -ge $z.va -and $rva-$z.va -lt $z.span){
            $delta=$rva-$z.va
            Assert-ProbeCondition ($delta+$n -le $z.rawSize -and $z.raw+$delta+$n -le $b.LongLength) 'RVA wholly raw-backed'
            $off=$z.raw+$delta;$count++
        }
    }
    Assert-ProbeCondition ($count -eq 1) 'exact unique RVA mapping'
    return $off
}

function Read-ProbePeName([byte[]]$b,$sections,[long]$headers,[long]$rva){
    $nameBytes=[Collections.Generic.List[byte]]::new()
    for($i=0;$i -le 128;$i++){
        $v=$b[(Get-ProbePeOffset $b $sections $headers ($rva+$i) 1)]
        if($v -eq 0){
            $name=[Text.Encoding]::ASCII.GetString($nameBytes.ToArray())
            Assert-ProbeCondition ($name -match '\A[A-Za-z0-9._-]{1,124}\.dll\z') 'bounded nominal DLL import name'
            return $name.ToLowerInvariant()
        }
        Assert-ProbeCondition ($v -ge 32 -and $v -le 126 -and $i -lt 128) 'bounded ASCII PE name'
        $nameBytes.Add($v)
    }
    Assert-ProbeCondition $false 'PE name termination'
}

function Read-ProbePeImportName([byte[]]$b,$sections,[long]$headers,[long]$rva,[long]$size,[bool]$delay){
    Assert-ProbeCondition (($rva -eq 0) -eq ($size -eq 0)) 'consistent import directory extent'
    $list=[Collections.Generic.List[string]]::new()
    if($rva -eq 0){return ,$list.ToArray()}
    $width=if($delay){32}else{20}
    Assert-ProbeCondition ($size -ge $width -and $size -le 1MB) 'bounded import directory'
    $null=Get-ProbePeOffset $b $sections $headers $rva $size
    $terminated=$false
    for($i=0;$i -lt 512 -and ($i+1)*$width -le $size;$i++){
        $off=Get-ProbePeOffset $b $sections $headers ($rva+$i*$width) $width
        $any=$false
        for($k=0;$k -lt $width;$k+=4){if((Read-ProbeU32 $b ($off+$k)) -ne 0){$any=$true}}
        if(!$any){$terminated=$true;break}
        if($delay){
            Assert-ProbeCondition ((Read-ProbeU32 $b $off) -eq 1) 'delay descriptor RVA form only'
            $nameRva=Read-ProbeU32 $b ($off+4)
        }else{$nameRva=Read-ProbeU32 $b ($off+12)}
        Assert-ProbeCondition ($nameRva -gt 0) 'nonzero import name RVA'
        $list.Add((Read-ProbePeName $b $sections $headers $nameRva))
    }
    Assert-ProbeCondition $terminated 'bounded import descriptor terminator'
    return ,$list.ToArray()
}

function Get-ProbePeGeometry([byte[]]$b){
    Assert-ProbeCondition ([BitConverter]::IsLittleEndian -and $b.LongLength -ge 64 -and $b.LongLength -le 128MB -and (Read-ProbeU16 $b 0) -eq 23117) 'exact supported DOS extent'
    $pe=Read-ProbeU32 $b 60
    Assert-ProbeCondition ($pe -ge 64 -and $pe+24 -le $b.LongLength -and (Read-ProbeU32 $b $pe) -eq 17744) 'bounded PE signature'
    $machine=Read-ProbeU16 $b ($pe+4);$count=Read-ProbeU16 $b ($pe+6);$optSize=Read-ProbeU16 $b ($pe+20)
    $opt=$pe+24;$table=$opt+$optSize
    Assert-ProbeCondition ($machine -eq 34404 -and $count -ge 1 -and $count -le 96 -and $optSize -ge 112 -and $table+40*$count -le $b.LongLength -and (Read-ProbeU16 $b $opt) -eq 523) 'bounded x64 PE32+ section table'
    $headers=Read-ProbeU32 $b ($opt+60);$sizeImage=Read-ProbeU32 $b ($opt+56);$dirs=Read-ProbeU32 $b ($opt+108)
    Assert-ProbeCondition ($headers -ge $table+40*$count -and $headers -le $b.LongLength -and $sizeImage -ge $headers -and $dirs -ge 14 -and $dirs -le 16 -and 112+8*$dirs -le $optSize) 'exact PE header and directory extent'
    $sections=[Collections.Generic.List[object]]::new()
    for($i=0;$i -lt $count;$i++){
        $at=$table+40*$i
        $vs=Read-ProbeU32 $b ($at+8);$va=Read-ProbeU32 $b ($at+12);$rs=Read-ProbeU32 $b ($at+16);$raw=Read-ProbeU32 $b ($at+20)
        $span=[Math]::Max($vs,$rs)
        Assert-ProbeCondition ($span -gt 0 -and $va -ge $headers -and $va+$span -le $sizeImage) 'bounded nonheader virtual section'
        Assert-ProbeCondition ($rs -eq 0 -or ($raw -ge $headers -and $raw+$rs -le $b.LongLength)) 'bounded raw section'
        foreach($old in $sections){
            Assert-ProbeCondition ($va+$span -le $old.va -or $old.va+$old.span -le $va) 'disjoint virtual sections'
            Assert-ProbeCondition ($rs -eq 0 -or $old.rawSize -eq 0 -or $raw+$rs -le $old.raw -or $old.raw+$old.rawSize -le $raw) 'disjoint raw sections'
        }
        $sections.Add(@{va=$va;span=$span;raw=$raw;rawSize=$rs})
    }
    $impR=Read-ProbeU32 $b ($opt+120);$impN=Read-ProbeU32 $b ($opt+124)
    $delayR=Read-ProbeU32 $b ($opt+216);$delayN=Read-ProbeU32 $b ($opt+220)
    $imp=Read-ProbePeImportName $b $sections $headers $impR $impN $false
    $delay=Read-ProbePeImportName $b $sections $headers $delayR $delayN $true
    $certAt=Read-ProbeU32 $b ($opt+144);$certN=Read-ProbeU32 $b ($opt+148)
    Assert-ProbeCondition (($certAt -eq 0) -eq ($certN -eq 0)) 'consistent certificate file extent'
    $certRows=[Collections.Generic.List[object]]::new()
    if($certN -gt 0){
        Assert-ProbeCondition ($certAt -ge $headers -and ($certAt % 8) -eq 0 -and $certN -le 8MB -and $certAt+$certN -le $b.LongLength) 'bounded attribute certificate file interval'
        foreach($z in $sections){Assert-ProbeCondition ($z.rawSize -eq 0 -or $z.raw+$z.rawSize -le $certAt -or $certAt+$certN -le $z.raw) 'certificate file interval disjoint image raw'}
        $pos=$certAt;$end=$certAt+$certN
        while($pos -lt $end){
            Assert-ProbeCondition ($certRows.Count -lt 16 -and $pos+8 -le $end) 'bounded WIN_CERTIFICATE roster'
            $len=Read-ProbeU32 $b $pos;$rev=Read-ProbeU16 $b ($pos+4);$kind=Read-ProbeU16 $b ($pos+6)
            $aligned=$len+((8-($len % 8)) % 8)
            Assert-ProbeCondition ($len -ge 8 -and $pos+$aligned -le $end) 'bounded aligned WIN_CERTIFICATE'
            $certRows.Add([ordered]@{bytes=$len;revision=$rev;certificateType=$kind})
            $pos+=$aligned
        }
        Assert-ProbeCondition ($pos -eq $end) 'complete certificate geometry'
    }
    return ,([ordered]@{machine=$machine;sections=$count;imports=$imp;delayImports=$delay;certificateBytes=$certN;certificates=$certRows.ToArray();signer='UNASSESSED';trust='UNASSESSED';dependencyClosure='UNASSESSED'})
}

function Get-ProbeDirectoryStamp([IO.DirectoryInfo]$d){
    $d.Refresh()
    Assert-ProbePredicate ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) -and
        $null -eq $d.LinkTarget) 'ordinary named directory metadata'
    return ('{0}|{1}|{2}' -f $d.CreationTimeUtc.Ticks,$d.LastWriteTimeUtc.Ticks,[int]$d.Attributes)
}
function Get-ProbeDirectory([string]$role,[string]$path,[string]$owner,[string]$sha){
    Assert-ProbePredicate ([IO.Path]::IsPathFullyQualified($path) -and [IO.Path]::GetFullPath($path) -ceq $path) 'exact stock directory path'
    Assert-ProbePredicate ($script:dirSeen.Add($path)) 'unique fixed protected directory path'
    Assert-ProbeAncestor ([IO.Path]::Combine($path,'boundary'))
    $directory=[IO.DirectoryInfo]::new($path)
    $stamp=Get-ProbeDirectoryStamp $directory
    $a=Get-ProbeAccess $directory $role
    Assert-ProbePredicate ($a.owner -ceq $owner -and $a.sha256 -ceq $sha) 'exact prior selected directory access'
    $row=[ordered]@{role=$role;owner=$a.owner;aclSha256=$a.sha256;repeat=$false}
    $script:directoryReceipts.Add($row)
    $script:rootRows.Add([ordered]@{role=$role;path=$path;owner=$a.owner;aclSha256=$a.sha256;stamp=$stamp;row=$row})
}


# Fixed stock and prior include body metadata only. No arbitrary role input.
function Get-ProbePathPresence([string]$path){
    Assert-ProbePredicate ([IO.Path]::IsPathFullyQualified($path) -and [IO.Path]::GetFullPath($path) -ceq $path) 'exact ordinary role path'
    Assert-ProbeAncestor $path
    try{
        $a=[IO.File]::GetAttributes($path)
        Assert-ProbePredicate (($a -band ([IO.FileAttributes]::Directory -bor [IO.FileAttributes]::ReparsePoint -bor
            [IO.FileAttributes]::Device -bor [IO.FileAttributes]::Offline)) -eq 0 -and
            (([long]$a -band 0x00450200L) -eq 0)) 'ordinary present fixed role without sparse/virtual/recall'
        return $true
    }catch{
        $errorValue=$_.Exception
        for($i=0;$i -lt 2 -and $errorValue -is [System.Management.Automation.MethodInvocationException] -and
            $null -ne $errorValue.InnerException;$i++){$errorValue=$errorValue.InnerException}
        if($errorValue.GetType() -eq [IO.FileNotFoundException]){
            Assert-ProbeAncestor $path
            return $false
        }
        throw
    }
}
function Get-ProbeVersionRecord([string]$path){
    $v=[Diagnostics.FileVersionInfo]::GetVersionInfo($path)
    $text=[string]$v.FileVersion
    Assert-ProbePredicate ($text -ceq '' -or $text -cmatch '^[\x20-\x7e]{1,160}$') 'bounded stock version'
    return ,([ordered]@{text=$text;parts=@($v.FileMajorPart,$v.FileMinorPart,$v.FileBuildPart,$v.FilePrivatePart)})
}
function Open-ProbeWimRole([string]$path,[int]$label,[long]$cap){
    Assert-ProbePredicate ($label -ge 0 -and $label -lt 3 -and $cap -eq @(16MB,2MB,4MB)[$label] -and
        $script:roleSeen.Add($label) -and $script:pathSeen.Add($path)) 'exact distinct fixed role and cap'
    Assert-ProbePredicate (Get-ProbePathPresence $path) 'present fixed role remains present'
    $file=[IO.FileInfo]::new($path);$stamp=Get-ProbeStamp $file;$n=$file.Length
    Assert-ProbePredicate ($n -gt 0 -and $n -le $cap -and $script:stock.Count -lt 3 -and
        $script:reservedBytes -le (22MB-$n)) 'bounded fixed role aggregate'
    $script:reservedBytes+=$n
    $access=Get-ProbeAccess $file 'fixed-stock-file'
    $stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        $hash=Get-ProbeHash $stream $n
        $version=Get-ProbeVersionRecord $path
        if($label -eq 0){
            Assert-ProbePredicate ($version.text -cne '' -and $version.parts[0] -eq 10 -and
                $version.parts[1] -eq 0 -and $version.parts[2] -eq 26100 -and
                $version.parts[3] -ge 0) 'observed OS-build-matched WIMGAPI version metadata'
        }else{
            Assert-ProbePredicate ($version.text -ceq '') 'fixed nonimage SDK role version absent'
        }
        Assert-ProbePredicate ((Get-ProbeStamp $file) -ceq $stamp) 'same held named metadata after open and body'
        $row=[ordered]@{label=$label;bytes=$n;sha256=$hash;stamp=$stamp;owner=$access.owner;aclSha256=$access.sha256;
            fileVersion=$version.text;versionParts=$version.parts;repeat=$false}
        $h=[ordered]@{file=$file;stream=$stream;row=$row}
        $script:stock.Add($h);$script:stockRows.Add($row);$script:stockBytes+=$n
        return ,$h
    }catch{$stream.Dispose();throw}
}
function Confirm-ProbeWimRole($h){
    Confirm-ProbeBody $h
    Assert-ProbeAncestor $h.file.FullName
    $access=Get-ProbeAccess $h.file 'repeat-stock-file'
    $version=Get-ProbeVersionRecord $h.file.FullName
    Assert-ProbePredicate ($access.owner -ceq $h.row.owner -and $access.sha256 -ceq $h.row.aclSha256 -and
        $version.text -ceq $h.row.fileVersion -and [string]::Join(',',$version.parts) -ceq
        [string]::Join(',',$h.row.versionParts)) 'same held WIMGAPI role access and version metadata'
}
function Get-ProbeTextHeader([byte[]]$body){
    Assert-ProbePredicate ($body.LongLength -gt 0 -and $body.LongLength -le 2MB) 'bounded fixed header extent'
    $text=[Text.UTF8Encoding]::new($false,$true).GetString($body)
    Assert-ProbePredicate ($text.Length -gt 0 -and $text[0] -ne [char]0xfeff -and
        $text.IndexOf([char]0) -lt 0 -and ![regex]::IsMatch($text,'[\x01-\x08\x0b\x0c\x0e-\x1f]')) 'bounded ordinary UTF-8 header text'
    $lines=$text.Split([char]10)
    Assert-ProbePredicate ($lines.Length -gt 0 -and $lines.Length -le 65536) 'bounded header line roster'
    foreach($line in $lines){Assert-ProbePredicate ($line.Length -le 16384) 'bounded header line extent'}
    $tokens=@('WIM_GENERIC_READ','WIM_OPEN_EXISTING','WIM_COMPRESS_NONE','WIM_OPENED_EXISTING','WIM_FLAG_NO_APPLY',
        'WIM_FLAG_FILEINFO','WIM_MSG_PROCESS','WIM_MSG_FILEINFO','WIM_MSG_QUERY_ABORT','WIM_MSG_SUCCESS',
        'WIM_MSG_ABORT_IMAGE','INVALID_CALLBACK_VALUE','WIMGetMessageCallbackCount')
    $presence=[Collections.Generic.List[bool]]::new()
    foreach($token in $tokens){$presence.Add([regex]::IsMatch($text,'(?<![A-Za-z0-9_])'+[regex]::Escape($token)+'(?![A-Za-z0-9_])'))}
    return ,([ordered]@{lines=$lines.Length;fixedTokenTextPresence=$presence.ToArray();declarations='UNASSESSED';numericValues='UNASSESSED';ABI='UNASSESSED'})
}
function Get-ProbeArchiveMagic([byte[]]$body){
    Assert-ProbePredicate ($body.LongLength -ge 8 -and $body.LongLength -le 4MB -and
        [Text.Encoding]::ASCII.GetString($body,0,8) -ceq ("!<arch>"+[char]10)) 'ordinary archive magic and bounded role'
    return ,([ordered]@{ordinaryMagic=$true;members='UNASSESSED';importBinding='UNASSESSED'})
}
function Assert-ProbePresenceRoster($rows){
    Assert-ProbePredicate ($rows.Count -eq 3) 'complete finite path presence roster'
    $total=0L
    for($i=0;$i -lt 3;$i++){
        $row=$rows[$i]
        $cap=@(16MB,2MB,4MB)[$i]
        Assert-ProbePredicate ($row.label -eq $i -and
            (($row.state -ceq 'PRESENT' -and [long]$row.bytes -gt 0 -and [long]$row.bytes -le $cap) -or
             ($i -gt 0 -and $row.state -ceq 'ABSENT' -and [long]$row.bytes -eq 0))) 'exact labeled required/optional extent and presence'
        Assert-ProbePredicate ($total -le 22MB-[long]$row.bytes) 'checked role total'
        $total+=[long]$row.bytes
    }
    return $total
}
function Test-ProbePresenceRoster {
    $positive=0;$negative=0
    for($mask=0;$mask -lt 4;$mask++){
        $rows=@(
            [ordered]@{label=0;state='PRESENT';bytes=16MB},
            [ordered]@{label=1;state=$(if($mask -band 1){'PRESENT'}else{'ABSENT'});bytes=$(if($mask -band 1){2MB}else{0})},
            [ordered]@{label=2;state=$(if($mask -band 2){'PRESENT'}else{'ABSENT'});bytes=$(if($mask -band 2){4MB}else{0})})
        $extent=Assert-ProbePresenceRoster $rows
        Assert-ProbePredicate ($extent -eq 16MB+$rows[1].bytes+$rows[2].bytes) 'authored exact optional presence geometry'
        $positive++
    }
    for($i=0;$i -lt 7;$i++){
        $rows=@([ordered]@{label=0;state='PRESENT';bytes=1},[ordered]@{label=1;state='ABSENT';bytes=0},
            [ordered]@{label=2;state='PRESENT';bytes=1})
        if($i -eq 0){$rows[0].state='ABSENT';$rows[0].bytes=0}
        elseif($i -eq 1){$rows[1].label=0}
        elseif($i -eq 2){$rows[2].label=3}
        elseif($i -eq 3){$rows[2].state='UNKNOWN'}
        elseif($i -eq 4){$rows[1].bytes=1}
        elseif($i -eq 5){$rows[2].bytes=4MB+1}
        else{$rows[0].bytes=0}
        $failed=$false
        try{[void](Assert-ProbePresenceRoster $rows)}catch [InvalidOperationException]{
            Assert-ProbePredicate ($null -ne $script:result.predicate) 'typed authored presence refusal'
            $failed=$true
        }
        Assert-ProbePredicate $failed 'authored invalid presence refused'
        $negative++;$script:result.predicate=$null
    }
    Assert-ProbePredicate ($positive -eq 4 -and $negative -eq 7) 'complete authored presence controls'
    return ,([ordered]@{positive=$positive;negative=$negative})
}
function Read-ProbeBody($h,[long]$cap){
    Assert-ProbePredicate ($h.row.bytes -gt 0 -and $h.row.bytes -le $cap -and
        (Get-ProbeStamp $h.file) -ceq $h.row.stamp) 'bounded ordinary selected inert body'
    $body=[byte[]]::new([int]$h.row.bytes);$h.stream.Position=0;$h.stream.ReadExactly($body,0,$body.Length)
    Assert-ProbePredicate ($h.stream.ReadByte() -eq -1 -and $h.stream.Length -eq $body.Length -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant() -ceq $h.row.sha256 -and
        (Get-ProbeStamp $h.file) -ceq $h.row.stamp) 'exact complete held inert body'
    return ,$body
}
function Read-ProbeExportString([byte[]]$b,$sections,[long]$headers,[long]$rva,[long]$ceiling){
    Assert-ProbePredicate ($rva -gt 0 -and $ceiling -gt $rva) 'bounded PE export string interval'
    $list=[Collections.Generic.List[byte]]::new()
    for($i=0;$i -le 256 -and $i -lt $ceiling-$rva;$i++){
        $v=$b[(Get-ProbePeOffset $b $sections $headers ($rva+$i) 1)]
        if($v -eq 0){
            Assert-ProbePredicate ($list.Count -gt 0) 'nonempty PE export string'
            return [Text.Encoding]::ASCII.GetString($list.ToArray())
        }
        Assert-ProbePredicate ($v -ge 33 -and $v -le 126 -and $i -lt 256) 'bounded printable PE export string'
        $list.Add($v)
    }
    Assert-ProbePredicate $false 'bounded terminated PE export string'
}
function Read-ProbeWimExport([byte[]]$b,[string[]]$required){
    Assert-ProbePredicate ($required.Count -eq 11 -and [string]::Join('|',$required) -ceq
        'WIMCreateFile|WIMCloseHandle|WIMGetImageCount|WIMSetTemporaryPath|WIMLoadImage|WIMRegisterMessageCallback|WIMUnregisterMessageCallback|WIMGetMessageCallbackCount|WIMApplyImage|WIMGetImageInformation|WIMGetAttributes') 'exact closed WIMGAPI export names'
    $geometry=Get-ProbePeGeometry $b
    $pe=Read-ProbeU32 $b 60;$opt=$pe+24
    $characteristics=Read-ProbeU16 $b ($pe+22)
    Assert-ProbePredicate (($characteristics -band 0x2002L) -eq 0x2002L) 'ordinary x64 PE executable DLL characteristics'
    $headers=Read-ProbeU32 $b ($opt+60);$sizeImage=Read-ProbeU32 $b ($opt+56)
    $table=$opt+(Read-ProbeU16 $b ($pe+20));$sections=[Collections.Generic.List[object]]::new()
    for($i=0;$i -lt $geometry.sections;$i++){
        $at=$table+40*$i
        $virtual=Read-ProbeU32 $b ($at+8);$va=Read-ProbeU32 $b ($at+12)
        $rawSize=Read-ProbeU32 $b ($at+16);$raw=Read-ProbeU32 $b ($at+20)
        $sections.Add(@{va=$va;span=[Math]::Max($virtual,$rawSize);raw=$raw;rawSize=$rawSize;
            executable=((Read-ProbeU32 $b ($at+36)) -band 0x20000000L) -ne 0})
    }
    $exportRva=Read-ProbeU32 $b ($opt+112);$exportBytes=Read-ProbeU32 $b ($opt+116)
    Assert-ProbePredicate ($exportRva -gt 0 -and $exportBytes -ge 40 -and $exportBytes -le 1MB -and
        $exportRva+$exportBytes -le $sizeImage) 'bounded PE export directory'
    $exportEnd=$exportRva+$exportBytes;$at=Get-ProbePeOffset $b $sections $headers $exportRva $exportBytes
    $moduleRva=Read-ProbeU32 $b ($at+12);$baseOrdinal=Read-ProbeU32 $b ($at+16)
    $functionCount=Read-ProbeU32 $b ($at+20);$nameCount=Read-ProbeU32 $b ($at+24)
    $functionRva=Read-ProbeU32 $b ($at+28);$nameRva=Read-ProbeU32 $b ($at+32);$ordinalRva=Read-ProbeU32 $b ($at+36)
    Assert-ProbePredicate ($moduleRva -ge $exportRva -and $moduleRva -lt $exportEnd -and
        [string]::Equals((Read-ProbeExportString $b $sections $headers $moduleRva $exportEnd),'wimgapi.dll',[StringComparison]::OrdinalIgnoreCase) -and
        $functionCount -ge 1 -and $functionCount -le 8192 -and $nameCount -ge 1 -and $nameCount -le 8192 -and
        $baseOrdinal+$functionCount -le 65536) 'bounded exact WIMGAPI named export roster'
    Assert-ProbePredicate ($functionRva -ge $exportRva+40 -and 4*$functionCount -le $exportEnd-$functionRva -and
        $nameRva -ge $exportRva+40 -and 4*$nameCount -le $exportEnd-$nameRva -and
        $ordinalRva -ge $exportRva+40 -and 2*$nameCount -le $exportEnd-$ordinalRva -and
        ($functionRva+4*$functionCount -le $nameRva -or $nameRva+4*$nameCount -le $functionRva) -and
        ($functionRva+4*$functionCount -le $ordinalRva -or $ordinalRva+2*$nameCount -le $functionRva) -and
        ($nameRva+4*$nameCount -le $ordinalRva -or $ordinalRva+2*$nameCount -le $nameRva)) 'bounded disjoint contained PE export arrays'
    $functions=Get-ProbePeOffset $b $sections $headers $functionRva (4*$functionCount)
    $names=Get-ProbePeOffset $b $sections $headers $nameRva (4*$nameCount)
    $ordinals=Get-ProbePeOffset $b $sections $headers $ordinalRva (2*$nameCount)
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $hits=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $priorName=$null
    for($i=0;$i -lt $nameCount;$i++){
        $rva=Read-ProbeU32 $b ($names+4*$i)
        Assert-ProbePredicate ($rva -ge $exportRva -and $rva -lt $exportEnd) 'contained PE export name'
        $name=Read-ProbeExportString $b $sections $headers $rva $exportEnd;$index=Read-ProbeU16 $b ($ordinals+2*$i)
        Assert-ProbePredicate ($seen.Add($name) -and $index -lt $functionCount -and
            ($null -eq $priorName -or [StringComparer]::Ordinal.Compare($priorName,$name) -lt 0)) 'unique sorted named export and bounded ordinal index'
        $priorName=$name
        if($name -cnotin $required){continue}
        $target=Read-ProbeU32 $b ($functions+4*$index)
        Assert-ProbePredicate ($target -gt 0 -and $target -lt $sizeImage) 'bounded required named export target'
        $kind='DIRECT_EXECUTABLE';$forward=$null
        if($target -ge $exportRva -and $target -lt $exportEnd){
            $kind='FORWARDER';$forward=Read-ProbeExportString $b $sections $headers $target $exportEnd
            Assert-ProbePredicate ($forward -cmatch '^[A-Za-z0-9_-]{1,128}\.(?:[A-Za-z0-9_?$@-]{1,128}|#[0-9]{1,5})$') 'bounded nominal required forwarder'
        }else{
            [void](Get-ProbePeOffset $b $sections $headers $target 1)
            $hitsExec=0
            foreach($section in $sections){
                if($target -ge $section.va -and $target-$section.va -lt $section.rawSize -and $section.executable){$hitsExec++}
            }
            Assert-ProbePredicate ($hitsExec -eq 1) 'exact required direct executable export target'
        }
        $hits.Add($name,[ordered]@{ordinal=$baseOrdinal+$index;index=$index;kind=$kind;rva=$target})
    }
    $rows=[Collections.Generic.List[object]]::new()
    for($label=0;$label -lt $required.Count;$label++){
        $name=$required[$label]
        if($hits.ContainsKey($name)){
            $row=$hits[$name]
            $rows.Add([ordered]@{label=$label;ordinal=$row.ordinal;index=$row.index;kind=$row.kind;rva=$row.rva})
        }else{
            $rows.Add([ordered]@{label=$label;ordinal=-1;index=-1;kind='MISSING';rva=0})
        }
    }
    return ,([ordered]@{machine=$geometry.machine;sections=$geometry.sections;module='wimgapi.dll';
        baseOrdinal=$baseOrdinal;functionCount=$functionCount;namedCount=$nameCount;roles=$rows.ToArray();
        loader='UNASSESSED';closure='NOMINAL_ONLY'})
}
function Assert-ProbeRequiredExportSet($observation){
    Assert-ProbePredicate ($observation.roles.Count -eq 11) 'closed WIMGAPI export observation'
    $indexes=[Collections.Generic.HashSet[long]]::new()
    $targets=[Collections.Generic.HashSet[long]]::new()
    for($i=0;$i -lt 9;$i++){
        $row=$observation.roles[$i]
        $script:result.pendingExport=$i
        Assert-ProbePredicate ($row.label -eq $i -and $row.kind -ceq 'DIRECT_EXECUTABLE' -and
            $row.ordinal -eq $observation.baseOrdinal+$row.index -and $row.index -ge 0 -and
            $row.rva -gt 0 -and $indexes.Add([long]$row.index) -and $targets.Add([long]$row.rva)) 'required direct distinct WIMGAPI nominal exports'
    }
    $script:result.pendingExport=-1
}
function Copy-ProbeFixtureU16([byte[]]$body,[int]$at,[uint16]$value){
    [Array]::Copy([BitConverter]::GetBytes($value),0,$body,$at,2)
}
function Copy-ProbeFixtureU32([byte[]]$body,[int]$at,[uint32]$value){
    [Array]::Copy([BitConverter]::GetBytes($value),0,$body,$at,4)
}
function Copy-ProbeFixtureText([byte[]]$body,[int]$at,[string]$value){
    $encoded=[Text.Encoding]::ASCII.GetBytes($value+[char]0)
    [Array]::Copy($encoded,0,$body,$at,$encoded.Length)
}

function Get-ProbeFixturePe([string[]]$required,[int]$optional,[int]$omit=-1){
    Assert-ProbePredicate ($optional -ge 0 -and $optional -le 2 -and $omit -ge -1 -and $omit -lt 9) 'bounded authored export fixture roster'
    $b=[byte[]]::new(3584)
    Copy-ProbeFixtureU16 $b 0 23117
    Copy-ProbeFixtureU32 $b 60 128
    Copy-ProbeFixtureU32 $b 128 17744
    Copy-ProbeFixtureU16 $b 132 34404
    Copy-ProbeFixtureU16 $b 134 1
    Copy-ProbeFixtureU16 $b 148 240
    Copy-ProbeFixtureU16 $b 150 8194
    $opt=152
    Copy-ProbeFixtureU16 $b $opt 523
    Copy-ProbeFixtureU32 $b ($opt+56) 8192
    Copy-ProbeFixtureU32 $b ($opt+60) 512
    Copy-ProbeFixtureU32 $b ($opt+108) 16
    Copy-ProbeFixtureU32 $b ($opt+112) 4096
    Copy-ProbeFixtureU32 $b ($opt+116) 1024
    $section=392
    Copy-ProbeFixtureU32 $b ($section+8) 3072
    Copy-ProbeFixtureU32 $b ($section+12) 4096
    Copy-ProbeFixtureU32 $b ($section+16) 3072
    Copy-ProbeFixtureU32 $b ($section+20) 512
    Copy-ProbeFixtureU32 $b ($section+36) 536870912
    $selected=[Collections.Generic.List[string]]::new()
    for($i=0;$i -lt 9+$optional;$i++){if($i -ne $omit){$selected.Add($required[$i])}}
    [string[]]$ordered=$selected.ToArray()
    [Array]::Sort($ordered,[StringComparer]::Ordinal)
    $export=512
    Copy-ProbeFixtureU32 $b ($export+12) 4352
    Copy-ProbeFixtureU32 $b ($export+16) 1
    Copy-ProbeFixtureU32 $b ($export+20) 11
    Copy-ProbeFixtureU32 $b ($export+24) $ordered.Length
    Copy-ProbeFixtureU32 $b ($export+28) 4160
    Copy-ProbeFixtureU32 $b ($export+32) 4224
    Copy-ProbeFixtureU32 $b ($export+36) 4288
    Copy-ProbeFixtureText $b 768 'wimgapi.dll'
    for($i=0;$i -lt 11;$i++){Copy-ProbeFixtureU32 $b (576+4*$i) (5376+4*$i)}
    for($i=0;$i -lt $ordered.Length;$i++){
        Copy-ProbeFixtureU32 $b (640+4*$i) (4384+32*$i)
        Copy-ProbeFixtureU16 $b (704+2*$i) ([Array]::IndexOf($required,$ordered[$i]))
        Copy-ProbeFixtureText $b (800+32*$i) $ordered[$i]
    }
    return ,$b
}
function Test-ProbeExport([string[]]$required){
    $positive=0;$refused=0
    for($optional=0;$optional -le 2;$optional++){
        $good=Get-ProbeFixturePe $required $optional
        $observation=Read-ProbeWimExport $good $required
        Assert-ProbeRequiredExportSet $observation
        Assert-ProbePredicate ($observation.functionCount -eq 11 -and $observation.namedCount -eq 9+$optional -and
            $observation.roles[0].ordinal -eq 1 -and $observation.roles[8].ordinal -eq 9 -and
            $observation.roles[9].kind -ceq $(if($optional -ge 1){'DIRECT_EXECUTABLE'}else{'MISSING'}) -and
            $observation.roles[10].kind -ceq $(if($optional -eq 2){'DIRECT_EXECUTABLE'}else{'MISSING'})) 'authored fixed required and optional export positive'
        $positive++
    }
    $good=Get-ProbeFixturePe $required 2
    # A forwarder is observed nominally but never accepted for a direct call.
    $forward=[byte[]]$good.Clone();Copy-ProbeFixtureU32 $forward 576 4784;Copy-ProbeFixtureText $forward 1200 'Other.Example'
    $observation=Read-ProbeWimExport $forward $required
    Assert-ProbePredicate ($observation.roles[0].kind -ceq 'FORWARDER' -and $observation.roles[0].rva -eq 4784) 'authored nominal forwarder classification'
    for($i=0;$i -lt 10;$i++){
        $bad=[byte[]]$good.Clone()
        if($i -eq 0){Copy-ProbeFixtureU16 $bad 704 11}
        elseif($i -eq 1){Copy-ProbeFixtureU32 $bad 640 (Read-ProbeU32 $bad 644)}
        elseif($i -eq 2){$bad[768]=88}
        elseif($i -eq 3){Copy-ProbeFixtureU32 $bad 428 0}
        elseif($i -eq 4){Copy-ProbeFixtureU32 $bad 544 4160}
        elseif($i -eq 5){Copy-ProbeFixtureU32 $bad 576 4784;Copy-ProbeFixtureText $bad 1200 'not-forwarder'}
        elseif($i -eq 6){$bad=Get-ProbeFixturePe $required 2 0}
        elseif($i -eq 7){$bad=[byte[]]$forward.Clone()}
        elseif($i -eq 8){
            for($n=0;$n -lt 11;$n++){if((Read-ProbeU16 $bad (704+2*$n)) -eq 0){Copy-ProbeFixtureU16 $bad (704+2*$n) 1}}
        }else{Copy-ProbeFixtureU32 $bad 576 (Read-ProbeU32 $bad 580)}
        $failed=$false
        try{
            $observation=Read-ProbeWimExport $bad $required
            Assert-ProbeRequiredExportSet $observation
        }catch [InvalidOperationException]{
            Assert-ProbePredicate ($null -ne $script:result.predicate) 'typed authored WIMGAPI PE refusal'
            $failed=$true
        }
        Assert-ProbePredicate $failed 'authored WIMGAPI PE refusal'
        $refused++;$script:result.predicate=$null;$script:result.pendingExport=-1
    }
    Assert-ProbePredicate ($positive -eq 3 -and $refused -eq 10) 'complete authored WIMGAPI export controls'
    return ,([ordered]@{positive=$positive;nominalForwarder=1;negative=$refused;loader='UNASSESSED'})
}

$stock=[Collections.Generic.List[object]]::new()
$stockRows=[Collections.Generic.List[object]]::new()
$stockBytes=0L;$reservedBytes=0L
$rootRows=[Collections.Generic.List[object]]::new()
$directoryReceipts=[Collections.Generic.List[object]]::new()
$dirSeen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$roleSeen=[Collections.Generic.HashSet[int]]::new()
$pathSeen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$nonEffectiveCreatorOwner=[Collections.Generic.List[object]]::new()
$nonEffectiveCreatorOwnerKeys=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$nonEffectiveCreatorOwnerRepeated=0
$presence=[Collections.Generic.List[object]]::new()
$PSModuleAutoLoadingPreference='None'
$required=@('WIMCreateFile','WIMCloseHandle','WIMGetImageCount','WIMSetTemporaryPath','WIMLoadImage','WIMRegisterMessageCallback','WIMUnregisterMessageCallback','WIMGetMessageCallbackCount','WIMApplyImage','WIMGetImageInformation','WIMGetAttributes')
$result=[ordered]@{schema='FLITZ_ZIP_WIMGAPI_STOCK_METADATA_R1';status='HOLD';phase='host';pendingRole=-1;pendingExport=-1;
    source=$env:GITHUB_SHA;image=$env:ImageVersion;predicate=$null;accessRole=$null;deniedAccess=$null;postFailure=$null;
    directories=@();nonEffectiveCreatorOwner=@();nonEffectiveCreatorOwnerRepeated=0;roles=@();presence=@();
    exportControls=$null;presenceControls=$null;header=$null;archive=$null;nominalWimgapi=$null;
    reservedBytes=0;observedBytes=0;compile='NO';link='NO';codeGeneration='NO';wimgapiLoadByActor='NO';
    wimgapiAPI='NO';signature='NO';catalog='NO';chain='NO';explicitNetwork='NO';dependencyAcquisition='NO';
    vendorBodies='NO';userData='NO';shipping='NO';rights='UNASSESSED';completeLoaderGraph='UNASSESSED';
    nativeFileId='UNASSESSED';hardLinkCardinality='UNASSESSED';SACOn='UNASSESSED';optionalSDK='UNASSESSED'}
try{
    Assert-ProbePredicate ($IsWindows -and [Environment]::Is64BitProcess -and [BitConverter]::IsLittleEndian -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq [Runtime.InteropServices.Architecture]::X64 -and
        $PSVersionTable.PSVersion.ToString() -ceq '7.6.11' -and [Environment]::OSVersion.Version.Build -eq 26100 -and
        $env:ImageOS -ceq 'win25-vs2026' -and $env:ImageVersion -ceq '20261213.340.1') 'exact prior genuine standard hosted image'
    Assert-ProbePredicate ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and $env:GITHUB_EVENT_NAME -ceq 'push' -and
        $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and
        $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:REPOSITORY_PRIVATE -ceq 'false' -and $env:PUSH_FORCED -ceq 'false' -and
        $env:PUSH_DELETED -ceq 'false' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and $env:RUNNER_OS -ceq 'Windows' -and
        $env:RUNNER_ARCH -ceq 'X64' -and $env:GITHUB_SHA -cmatch '^[0-9a-f]{40}$' -and
        $env:GITHUB_WORKFLOW_SHA -ceq $env:GITHUB_SHA -and $env:PUSH_AFTER -ceq $env:GITHUB_SHA) 'exact own-main ordinary public event'
    foreach($name in @('CL','_CL_','LINK','_LINK_','DOTNET_STARTUP_HOOKS','DOTNET_ADDITIONAL_DEPS','DOTNET_SHARED_STORE','CORECLR_ENABLE_PROFILING','CORECLR_PROFILER','CORECLR_PROFILER_PATH','CORECLR_PROFILER_PATH_32','CORECLR_PROFILER_PATH_64','COR_ENABLE_PROFILING','COR_PROFILER','COR_PROFILER_PATH','COR_PROFILER_PATH_32','COR_PROFILER_PATH_64','DEVPATH','__COMPAT_LAYER')){
        Assert-ProbePredicate ([string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable($name,'Process'))) 'no named ambient startup selectors'
    }
    Assert-ProbePredicate ([string]::Equals($env:SystemRoot,'C:\Windows',[StringComparison]::OrdinalIgnoreCase) -and
        [string]::Equals($env:windir,'C:\Windows',[StringComparison]::OrdinalIgnoreCase)) 'exact current Windows roots'
    Assert-ProbePredicate ($env:GITHUB_WORKFLOW_REF -ceq
        'strmt7/FlitzZip/.github/workflows/wim-wimgapi-stock-metadata.yml@refs/heads/main') 'exact separate WIMGAPI metadata workflow'
    $result.phase='authored-inert-metadata-controls'
    $result.presenceControls=Test-ProbePresenceRoster
    $result.exportControls=Test-ProbeExport $required
    $result.phase='exact-current-stock-directory-metadata'
    $directorySpecs=@(
        @('system32','C:\Windows\System32','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','76df4d7bffd291b13d653fdda9ec51e51b101b1e2964d023f2f2ce023557724b'),
        @('sdk-um','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('sdk-um-lib','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767')
    )
    foreach($spec in $directorySpecs){Get-ProbeDirectory $spec[0] $spec[1] $spec[2] $spec[3]}
    Assert-ProbePredicate ($rootRows.Count -eq 3 -and $nonEffectiveCreatorOwner.Count -eq 3) 'complete exact three protected stock root roles'
    $result.phase='fixed-stock-role-metadata'
    $specs=@(
        @('C:\Windows\System32\wimgapi.dll',16MB),
        @('C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\wimgapi.h',2MB),
        @('C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\wimgapi.lib',4MB)
    )
    for($i=0;$i -lt $specs.Count;$i++){
        $result.pendingRole=$i
        $path=$specs[$i][0];$cap=[long]$specs[$i][1]
        Assert-ProbePredicate ([IO.Path]::GetDirectoryName($path) -ceq $rootRows[$i].path -and
            (Get-ProbeDirectoryStamp ([IO.DirectoryInfo]::new($rootRows[$i].path))) -ceq $rootRows[$i].stamp) 'same fixed selected ordinary parent before role'
        $checked=Get-ProbePathPresence $path
        if(!$checked){
            $presence.Add([ordered]@{label=$i;path=$path;state='ABSENT';bytes=0;repeat=$false})
            Assert-ProbePredicate ($i -gt 0) 'required WIMGAPI role present'
            continue
        }
        $h=Open-ProbeWimRole $path $i $cap
        $presence.Add([ordered]@{label=$i;path=$path;state='PRESENT';bytes=$h.row.bytes;repeat=$false})
        $body=Read-ProbeBody $h $cap
        if($i -eq 0){$result.nominalWimgapi=Read-ProbeWimExport $body $required}
        elseif($i -eq 1){$result.header=Get-ProbeTextHeader $body}
        else{$result.archive=Get-ProbeArchiveMagic $body}
        $body=$null
    }
    $result.pendingRole=-1
    $total=Assert-ProbePresenceRoster $presence
    Assert-ProbePredicate ($total -eq $stockBytes -and $stockBytes -eq $reservedBytes -and
        $stock.Count -eq $stockRows.Count -and $stock.Count -eq $roleSeen.Count -and
        $stock.Count -eq $pathSeen.Count) 'complete fixed role body census'
    $result.phase='nominal-required-export-join'
    Assert-ProbeRequiredExportSet $result.nominalWimgapi
    $result.optionalSDK=if($presence[1].state -ceq 'PRESENT' -and $presence[2].state -ceq 'PRESENT'){'PRESENT_METADATA_ONLY'}
        else{'ONE_OR_BOTH_ABSENT_AT_FIXED_PATH'}
    $result.phase='complete-wimgapi-stock-nominal-metadata'
    $result.status='OBSERVED_WIMGAPI_INBOX_NOMINAL_METADATA_ONLY'
}catch{
    $result.status='HOLD';$failure=$_.Exception.GetType().FullName
    $result.failureType=if($failure -cmatch '^[A-Za-z0-9_.+]{1,160}$'){$failure}else{'OTHER'}
    $result.hresult=[int]$_.Exception.HResult
    $id=$_.FullyQualifiedErrorId;$result.errorId=if($id -cmatch '^[A-Za-z0-9_.+,-]{1,160}$'){$id}else{'OTHER'}
    $result.errorLine=$_.InvocationInfo.ScriptLineNumber
}finally{
    $firstPredicate=$result.predicate;$firstPhase=$result.phase;$firstAccess=$result.accessRole;$firstDenied=$result.deniedAccess
    $firstRole=$result.pendingRole;$firstExport=$result.pendingExport
    foreach($h in $stock){
        try{
            Confirm-ProbeWimRole $h
            foreach($p in $presence){if($p.label -eq $h.row.label){$p.repeat=$true}}
        }catch{$h.row.repeat=$false;$result.status='HOLD';if($null -eq $result.postFailure){$result.postFailure=[ordered]@{label=$h.row.label;hresult=[int]$_.Exception.HResult}}}
        finally{$h.stream.Dispose()}
    }
    foreach($p in $presence){
        if($p.state -ceq 'ABSENT'){
            try{Assert-ProbePredicate (!(Get-ProbePathPresence $p.path)) 'same exact fixed absent path';$p.repeat=$true}
            catch{$result.status='HOLD';$p.repeat=$false;if($null -eq $result.postFailure){$result.postFailure=[ordered]@{label=$p.label;hresult=[int]$_.Exception.HResult}}}
        }
    }
    foreach($dir in $rootRows){
        try{
            Assert-ProbeAncestor ([IO.Path]::Combine($dir.path,'boundary'))
            $access=Get-ProbeAccess ([IO.DirectoryInfo]::new($dir.path)) $dir.role
            Assert-ProbePredicate ($access.owner -ceq $dir.owner -and $access.sha256 -ceq $dir.aclSha256 -and
                (Get-ProbeDirectoryStamp ([IO.DirectoryInfo]::new($dir.path))) -ceq $dir.stamp) 'same protected selected root metadata and post-access'
            $dir.row.repeat=$true
        }catch{$result.status='HOLD';$dir.row.repeat=$false;if($null -eq $result.postFailure){$result.postFailure=[ordered]@{directory=$dir.role;hresult=[int]$_.Exception.HResult}}}
    }
    $result.predicate=$firstPredicate;$result.phase=$firstPhase;$result.accessRole=$firstAccess;$result.deniedAccess=$firstDenied
    $result.pendingRole=$firstRole;$result.pendingExport=$firstExport
    $result.directories=$directoryReceipts.ToArray()
    $publicRoles=[Collections.Generic.List[object]]::new()
    foreach($row in $stockRows){
        $publicRoles.Add([ordered]@{label=$row.label;bytes=$row.bytes;sha256=$row.sha256;owner=$row.owner;
            aclSha256=$row.aclSha256;fileVersion=$row.fileVersion;versionParts=$row.versionParts;repeat=$row.repeat})
    }
    $result.roles=$publicRoles.ToArray()
    $publicPresence=[Collections.Generic.List[object]]::new()
    foreach($p in $presence){$publicPresence.Add([ordered]@{label=$p.label;state=$p.state;bytes=$p.bytes;repeat=$p.repeat})}
    $result.presence=$publicPresence.ToArray()
    $result.nonEffectiveCreatorOwner=$nonEffectiveCreatorOwner.ToArray();$result.nonEffectiveCreatorOwnerRepeated=$nonEffectiveCreatorOwnerRepeated
    $result.reservedBytes=$reservedBytes;$result.observedBytes=$stockBytes
}
$json=[System.Text.Json.JsonSerializer]::Serialize([object]$result,[Collections.Specialized.OrderedDictionary],[System.Text.Json.JsonSerializerOptions]::new())
Assert-ProbePredicate ($json.Length -gt 0 -and $json.Length -le 65536) 'bounded typed probe receipt'
'FLITZ_ZIP_WIMGAPI_STOCK_METADATA '+$json
if($result.status -cne 'OBSERVED_WIMGAPI_INBOX_NOMINAL_METADATA_ONLY'){
    throw [InvalidOperationException]::new('fixed staged stock WIMGAPI metadata HOLD')
}
