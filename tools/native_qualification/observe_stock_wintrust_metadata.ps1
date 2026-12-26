# Original nonshipping standard public-hosted x64 stock WinTrust source-role metadata.
# No WinTrust/Cabinet API, signer or catalog verification, compiler, linker,
# provider load by actor, generated file, package, user data or product.
Microsoft.PowerShell.Core\Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Assert-ProbePredicate([bool]$ok,[string]$reason){if(!$ok){$script:result.predicate=$reason;throw [InvalidOperationException]::new('fixed admission predicate')}}

function Get-ProbeStamp([IO.FileInfo]$f){
    $f.Refresh()
    Assert-ProbePredicate ($f.Exists -and (($f.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'regular stable file'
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
                $fixedInherited=$role -cin @('sdk-um','sdk-shared','sdk-um-lib','stock-powershell-root','stock-security-module-root')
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

function Confirm-ProbeRole($h){
    Confirm-ProbeBody $h
    $a=Get-ProbeAccess $h.file 'repeat-stock-file'
    Assert-ProbePredicate ($a.owner -ceq $h.row.owner -and $a.sha256 -ceq $h.row.aclSha256 -and [Diagnostics.FileVersionInfo]::GetVersionInfo($h.file.FullName).FileVersion -ceq $h.row.fileVersion) 'same held stock ACL and version'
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

function Get-ProbeDirectory([string]$role,[string]$path,[string]$owner,[string]$sha){
    Assert-ProbePredicate ([IO.Path]::IsPathFullyQualified($path) -and [IO.Path]::GetFullPath($path) -ceq $path) 'exact stock directory path'
    if(!$script:dirSeen.Add($path)){return}
    Assert-ProbeAncestor ([IO.Path]::Combine($path,'boundary'))
    $a=Get-ProbeAccess ([IO.DirectoryInfo]::new($path)) $role
    Assert-ProbePredicate (($owner -ceq '' -or $a.owner -ceq $owner) -and ($sha -ceq '' -or $a.sha256 -ceq $sha)) 'exact prior selected directory access or current fixed boundary'
    $row=[ordered]@{role=$role;owner=$a.owner;aclSha256=$a.sha256;repeat=$false}
    $script:directoryReceipts.Add($row)
    $script:rootRows.Add([ordered]@{role=$role;path=$path;owner=$a.owner;aclSha256=$a.sha256;row=$row})
}


# Fixed stock role metadata and inert COFF geometry. No arbitrary role input.
function Open-ProbeRole([string]$path,[string]$role,[long]$bytes,[string]$sha,[string]$version,[long]$cap,[string]$owner,[string]$aclSha){
    Assert-ProbePredicate ([IO.Path]::IsPathFullyQualified($path) -and [IO.Path]::GetFullPath($path) -ceq $path) 'exact ordinary role path'
    Assert-ProbeAncestor $path
    $file=[IO.FileInfo]::new($path);$stamp=Get-ProbeStamp $file;$n=$file.Length
    Assert-ProbePredicate ($cap -gt 0 -and $n -gt 0 -and $n -le $cap -and $script:stock.Count -lt 19 -and $script:reservedBytes -le (40MB-$n)) 'bounded fixed role aggregate'
    $script:reservedBytes+=$n
    Assert-ProbePredicate ($bytes -eq 0 -or $bytes -eq $n) 'exact previously observed role extent'
    $access=Get-ProbeAccess $file 'fixed-stock-file'
    Assert-ProbePredicate ($access.owner -ceq $owner -and ($aclSha -ceq '' -or $access.sha256 -ceq $aclSha)) 'exact selected stock owner/ACL predicate'
    $stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        $hash=Get-ProbeHash $stream $n
        Assert-ProbePredicate ($sha -ceq '' -or $hash -ceq $sha) 'exact previously observed role digest'
        $actual=[Diagnostics.FileVersionInfo]::GetVersionInfo($path).FileVersion
        Assert-ProbePredicate ($null -eq $actual -or $actual -ceq '' -or $actual -cmatch '^[\x20-\x7e]{1,160}$') 'bounded stock version'
        Assert-ProbePredicate ($version -ceq '*' -or [string]$actual -ceq $version) 'exact selected stock version predicate'
        $row=[ordered]@{role=$role;bytes=$n;sha256=$hash;stamp=$stamp;owner=$access.owner;aclSha256=$access.sha256;fileVersion=$actual;repeat=$false}
        $h=[ordered]@{file=$file;stream=$stream;row=$row}
        $script:stock.Add($h);$script:stockRows.Add($row);$script:stockBytes+=$n
        return ,$h
    }catch{$stream.Dispose();throw}
}
function Read-ProbeBody($h,[long]$cap){
    Assert-ProbePredicate ($h.row.bytes -gt 0 -and $h.row.bytes -le $cap) 'bounded selected inert body'
    $body=[byte[]]::new([int]$h.row.bytes);$h.stream.Position=0;$h.stream.ReadExactly($body,0,$body.Length)
    Assert-ProbePredicate ($h.stream.ReadByte() -eq -1 -and $h.stream.Length -eq $body.Length -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant() -ceq $h.row.sha256) 'exact complete held inert body'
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
function Read-ProbeWinTrustExport([byte[]]$b,[string[]]$required){
    Assert-ProbePredicate ($required.Count -eq 3 -and [string]::Join('|',$required) -ceq
        'WinVerifyTrust|WTHelperProvDataFromStateData|WTHelperGetProvSignerFromChain') 'exact closed WinTrust export names'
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
        [string]::Equals((Read-ProbeExportString $b $sections $headers $moduleRva $exportEnd),'Wintrust.dll',[StringComparison]::OrdinalIgnoreCase) -and
        $functionCount -ge 1 -and $functionCount -le 8192 -and $nameCount -ge 3 -and $nameCount -le 8192 -and
        $baseOrdinal+$functionCount -le 65536) 'bounded exact WinTrust named export roster'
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
    for($i=0;$i -lt $nameCount;$i++){
        $rva=Read-ProbeU32 $b ($names+4*$i)
        Assert-ProbePredicate ($rva -ge $exportRva -and $rva -lt $exportEnd) 'contained PE export name'
        $name=Read-ProbeExportString $b $sections $headers $rva $exportEnd;$index=Read-ProbeU16 $b ($ordinals+2*$i)
        Assert-ProbePredicate ($seen.Add($name) -and $index -lt $functionCount) 'unique named export and bounded ordinal index'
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
        $hits.Add($name,[ordered]@{name=$name;ordinal=$baseOrdinal+$index;kind=$kind;forwarder=$forward})
    }
    Assert-ProbePredicate ($hits.Count -eq 3) 'complete three required exact named WinTrust exports'
    return ,([ordered]@{geometry=$geometry;module='wintrust.dll';baseOrdinal=$baseOrdinal;functionCount=$functionCount;
        namedCount=$nameCount;required=@(foreach($name in $required){$hits[$name]});loader='UNASSESSED';closure='NOMINAL_ONLY'})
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
function Get-ProbeFixturePE([string[]]$required){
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
    $export=512
    Copy-ProbeFixtureU32 $b ($export+12) 4352
    Copy-ProbeFixtureU32 $b ($export+16) 1
    Copy-ProbeFixtureU32 $b ($export+20) 3
    Copy-ProbeFixtureU32 $b ($export+24) 3
    Copy-ProbeFixtureU32 $b ($export+28) 4160
    Copy-ProbeFixtureU32 $b ($export+32) 4224
    Copy-ProbeFixtureU32 $b ($export+36) 4288
    Copy-ProbeFixtureText $b 768 'Wintrust.dll'
    for($i=0;$i -lt $required.Count;$i++){
        Copy-ProbeFixtureU32 $b (576+4*$i) (5376+4*$i)
        Copy-ProbeFixtureU32 $b (640+4*$i) (4384+32*$i)
        Copy-ProbeFixtureU16 $b (704+2*$i) $i
        Copy-ProbeFixtureText $b (800+32*$i) $required[$i]
    }
    return ,$b
}
function Test-ProbeExport([string[]]$required){
    $good=Get-ProbeFixturePE $required;$positive=Read-ProbeWinTrustExport $good $required
    Assert-ProbePredicate ($positive.required.Count -eq 3 -and $positive.functionCount -eq 3 -and
        $positive.namedCount -eq 3 -and $positive.required[0].ordinal -eq 1 -and
        $positive.required[0].kind -ceq 'DIRECT_EXECUTABLE') 'authored exact direct PE export positive'
    $forward=[byte[]]$good.Clone();Copy-ProbeFixtureU32 $forward 576 4784;Copy-ProbeFixtureText $forward 1200 'Other.Example'
    $observed=Read-ProbeWinTrustExport $forward $required
    Assert-ProbePredicate ($observed.required[0].kind -ceq 'FORWARDER' -and
        $observed.required[0].forwarder -ceq 'Other.Example') 'authored finite nominal PE forwarder positive'
    $refused=0
    for($i=0;$i -lt 6;$i++){
        $bad=[byte[]]$good.Clone()
        if($i -eq 0){Copy-ProbeFixtureU16 $bad 704 3}
        elseif($i -eq 1){Copy-ProbeFixtureU32 $bad 640 4416}
        elseif($i -eq 2){$bad[800]=88}
        elseif($i -eq 3){Copy-ProbeFixtureU32 $bad 428 0}
        elseif($i -eq 4){Copy-ProbeFixtureU32 $bad 544 4160}
        else {Copy-ProbeFixtureU32 $bad 576 4784;Copy-ProbeFixtureText $bad 1200 'not-forwarder'}
        $failed=$false
        try{[void](Read-ProbeWinTrustExport $bad $required)}
        catch [InvalidOperationException]{
            Assert-ProbePredicate ($null -ne $script:result.predicate) 'typed authored PE export refusal'
            $failed=$true
        }
        Assert-ProbePredicate $failed 'authored malformed required PE export refused'
        $refused++;$script:result.predicate=$null
    }
    Assert-ProbePredicate ($refused -eq 6) 'complete authored PE export control census'
    return ,([ordered]@{positive=2;negative=$refused;loader='UNASSESSED'})
}

# Fixed literal metadata only. No preprocessing, declaration equivalence or
# arbitrary role names. Numeric fields below are corroborated by the primary
# Microsoft WINTRUST_DATA and WINTRUST_SIGNATURE_SETTINGS documentation.
function Read-ProbeMacroLiteral([string]$text,[string]$name){
    Assert-ProbePredicate ($name -cmatch '^W(?:TD|SS)_[A-Z0-9_]{1,80}$') 'closed ordinary trust macro name'
    $pattern='(?m)^[ \t]*#[ \t]*define[ \t]+'+[regex]::Escape($name)+'(?=[ \t]|$)([^\r\n]*)\r?$'
    $rows=[regex]::Matches($text,$pattern)
    Assert-ProbePredicate ($rows.Count -eq 1) 'exact one trust macro literal definition'
    $literal=$rows[0].Groups[1].Value.Trim()
    Assert-ProbePredicate ($literal.Length -gt 0 -and $literal.Length -le 512) 'bounded trust macro literal line'
    $slash=$literal.IndexOf('//',[StringComparison]::Ordinal)
    $block=$literal.IndexOf('/*',[StringComparison]::Ordinal)
    if($slash -ge 0 -and ($block -lt 0 -or $slash -lt $block)){
        $literal=$literal.Substring(0,$slash).Trim()
    }elseif($block -ge 0){
        $comment=$literal.Substring($block)
        Assert-ProbePredicate ($comment -cmatch '^/\*(?:[^*]|\*(?!/))*\*/[ \t]*$') 'ordinary trailing trust macro comment'
        $literal=$literal.Substring(0,$block).Trim()
    }
    if($literal.StartsWith('(')){
        Assert-ProbePredicate ($literal.EndsWith(')') -and $literal.Length -ge 3) 'balanced single trust macro literal parens'
        $literal=$literal.Substring(1,$literal.Length-2).Trim()
    }
    $m=[regex]::Match($literal,'^(0[xX][0-9A-Fa-f]{1,8}|0|[1-9][0-9]{0,9})(?:[uU][lL]?|[lL][uU]?)?$')
    Assert-ProbePredicate $m.Success 'exact ordinary decimal or hexadecimal trust macro literal'
    $number=$m.Groups[1].Value
    $value=if($number.StartsWith('0x',[StringComparison]::OrdinalIgnoreCase)){
        [Convert]::ToUInt64($number.Substring(2),16)
    }else{[Convert]::ToUInt64($number,10)}
    Assert-ProbePredicate ($value -le [uint32]::MaxValue) 'bounded trust macro DWORD'
    return $value
}
function Test-ProbeMacroLiteral {
    $one='#define WTD_CACHE_ONLY_URL_RETRIEVAL 0x00001000L // fixed'
    $two='#define WTD_UI_NONE (2U) /* fixed */'
    $three='#define WTD_STATEACTION_CLOSE 0x00000002'+[char]13+[char]10
    Assert-ProbePredicate ((Read-ProbeMacroLiteral $one 'WTD_CACHE_ONLY_URL_RETRIEVAL') -eq 4096 -and
        (Read-ProbeMacroLiteral $two 'WTD_UI_NONE') -eq 2 -and
        (Read-ProbeMacroLiteral $three 'WTD_STATEACTION_CLOSE') -eq 2) 'three authored exact trust macro literal positives'
    $bad=@(
        ('#define WTD_UI_NONE 2' + [char]10 + '#define WTD_UI_NONE 2'),
        '#define WTD_UI_NOBAD 3',
        '#define WTD_UI_NONE (2',
        '#define WTD_UI_NONE 4294967296',
        '#define WTD_UI_NONE 1+1',
        '#define WTD_UI_NONE 02'
    )
    $refused=0
    foreach($row in $bad){
        $failed=$false
        try{[void](Read-ProbeMacroLiteral $row 'WTD_UI_NONE')}
        catch [InvalidOperationException]{
            Assert-ProbePredicate ($null -ne $script:result.predicate) 'typed authored trust macro literal refusal'
            $failed=$true
        }
        Assert-ProbePredicate $failed 'authored malformed trust macro literal refused'
        $refused++;$script:result.predicate=$null
    }
    Assert-ProbePredicate ($refused -eq 6) 'complete authored trust literal control census'
    return ,([ordered]@{positive=3;negative=$refused;preprocessor='NO'})
}
function Get-ProbeHeaderMetadata($h,[long]$cap,[string[]]$symbols,$defines){
    $body=Read-ProbeBody $h $cap
    $text=[Text.Encoding]::Latin1.GetString($body)
    Assert-ProbePredicate (!$text.Contains([char]0)) 'ordinary bounded stock header non-NUL'
    $outSymbols=[Collections.Generic.List[object]]::new()
    foreach($symbol in $symbols){
        Assert-ProbePredicate ($symbol -cmatch '^[A-Za-z_][A-Za-z0-9_]{0,79}$') 'ordinary fixed header symbol'
        $count=[regex]::Matches($text,('(?<![A-Za-z0-9_])'+[regex]::Escape($symbol)+'(?![A-Za-z0-9_])')).Count
        Assert-ProbePredicate ($count -ge 1 -and $count -le 4096) 'bounded fixed header symbol occurrence'
        $outSymbols.Add([ordered]@{name=$symbol;count=$count})
    }
    $outDefines=[Collections.Generic.List[object]]::new()
    foreach($name in $defines.Keys){
        $value=Read-ProbeMacroLiteral $text $name
        Assert-ProbePredicate ($value -eq $defines[$name]) 'exact primary documented trust constant'
        $outDefines.Add([ordered]@{name=$name;value=$value})
    }
    return ,([ordered]@{role=$h.row.role;symbols=$outSymbols.ToArray();defines=$outDefines.ToArray();
        declarationEquivalence='UNASSESSED';preprocessor='NO'})
}

$stock=[Collections.Generic.List[object]]::new()
$stockRows=[Collections.Generic.List[object]]::new()
$stockBytes=0L;$reservedBytes=0L
$rootRows=[Collections.Generic.List[object]]::new()
$directoryReceipts=[Collections.Generic.List[object]]::new()
$dirSeen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$nonEffectiveCreatorOwner=[Collections.Generic.List[object]]::new()
$nonEffectiveCreatorOwnerKeys=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$nonEffectiveCreatorOwnerRepeated=0
$psRoot='C:\Program Files\PowerShell\7'
$PSModuleAutoLoadingPreference='None'
$required=[string[]]@('WinVerifyTrust','WTHelperProvDataFromStateData','WTHelperGetProvSignerFromChain')
$result=[ordered]@{schema='FLITZ_ZIP_LZMS_CACHE_ONLY_WINTRUST_STOCK_METADATA_R1';status='HOLD';phase='host';
    source=$env:GITHUB_SHA;image=$env:ImageVersion;predicate=$null;accessRole=$null;deniedAccess=$null;postFailure=$null;
    directories=@();nonEffectiveCreatorOwner=@();nonEffectiveCreatorOwnerRepeated=0;roles=@();
    macroControls=$null;exportControls=$null;headers=@();wintrust=$null;nominalSystemPE=@();
    priorCabinet=$null;priorArchiveScope='EXACT_BODY_METADATA_JOIN_ONLY_NO_ARCHIVE_PARSE_OR_LINK';
    reservedBytes=0;observedBytes=0;compile='NO';link='NO';cabinetLoadByActor='NO';winTrustLoadByActor='NO';
    winTrustAPI='NO';cabinetAPI='NO';signature='NO';catalog='NO';chain='NO';explicitNetwork='NO';
    dependencyAcquisition='NO';userData='NO';shipping='NO';rights='UNASSESSED';completeLoaderGraph='UNASSESSED';SACOn='UNASSESSED'}
try{
    Assert-ProbePredicate ($IsWindows -and [Environment]::Is64BitProcess -and [BitConverter]::IsLittleEndian -and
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
        'strmt7/FlitzZip/.github/workflows/wim-lzms-stock-wintrust-metadata.yml@refs/heads/main') 'exact separate WinTrust metadata workflow'
    $result.phase='authored-inert-metadata-controls'
    $result.macroControls=Test-ProbeMacroLiteral
    $result.exportControls=Test-ProbeExport $required
    $result.phase='exact-current-stock-directory-metadata'
    $directorySpecs=@(
        @('sdk-um','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('sdk-um-lib','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('system32','C:\Windows\System32','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','76df4d7bffd291b13d653fdda9ec51e51b101b1e2964d023f2f2ce023557724b'),
        @('stock-powershell-root','C:\Program Files\PowerShell\7','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('stock-security-module-root','C:\Program Files\PowerShell\7\Modules\Microsoft.PowerShell.Security','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('sdk-shared','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767')
    )
    foreach($spec in $directorySpecs){Get-ProbeDirectory $spec[0] $spec[1] $spec[2] $spec[3]}
    Assert-ProbePredicate ($rootRows.Count -eq 6) 'complete exact six protected stock root roles'
    $result.phase='fixed-stock-role-metadata'
    $specs=@(
        @('engine/pwsh.exe','C:\Program Files\PowerShell\7\pwsh.exe',301344,'d654a4b483453f5dde56c8529100387e3996023dce1c4b414156fdc0cc44b734','7.6.11.500',32MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/System.Management.Automation.dll','C:\Program Files\PowerShell\7\System.Management.Automation.dll',19674936,'f650c1e47a91991bb2abea37f1cbd3bc73c17d28c096d91f25896f37e0c34fcf','7.6.11.500',32MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/Modules/Microsoft.PowerShell.Security/Microsoft.PowerShell.Security.psd1','C:\Program Files\PowerShell\7\Modules\Microsoft.PowerShell.Security\Microsoft.PowerShell.Security.psd1',15415,'fcf6ceab40a322289e03dbbf5ec67b66f0d1e28b3fa36c17d24aba58cf0fb1e0','',32MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/Microsoft.PowerShell.Security.dll','C:\Program Files\PowerShell\7\Microsoft.PowerShell.Security.dll',345888,'d74f408d35e40acbecdd44901ec9cf203ad7ecfc8bf11d4fbf8918a7f08f1651','7.6.11.500',32MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/Modules/Microsoft.PowerShell.Security/Security.types.ps1xml','C:\Program Files\PowerShell\7\Modules\Microsoft.PowerShell.Security\Security.types.ps1xml',20149,'0f6fbb5936c00f2dd5a572158c8bc6984037ad0b88d11a342dbf9156e7c0f871','',32MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('sdk-um/compressapi.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\compressapi.h',4452,'b5790ca2284379703b731cdf5e2aff65a91329e3b0d6e98925f9239c26ab225c','',64KB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('sdk-um-lib/Cabinet.lib','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\Cabinet.lib',6736,'1c8e9d609af94ade90cb1e7375c0c3e57a7c49843d7ab96b270781e8ee5632ef','',4MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('system32/Cabinet.dll','C:\Windows\System32\Cabinet.dll',195072,'796d5ee7c215f4bca2b6f934c93dbda7f1612954ed58664e9e246e0fb2ee3ace','5.00 (WinBuild.160101.0800)',8MB,'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','7d38fd81335c6ae20e1366a5127456d9b66e3eb34d7385cf9d730508af5a5c9f'),
        @('sdk-um/windows.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\windows.h',7511,'b337d661d03a4abefb7b86a2742ce1ad5d19b57cd8b858bd13e7bbcc1dbeeaaa','',64KB,'S-1-5-18',''),
        @('sdk-um/wintrust.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\wintrust.h',0,'','',1MB,'S-1-5-18',''),
        @('sdk-um/softpub.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\softpub.h',0,'','',256KB,'S-1-5-18',''),
        @('sdk-um/wincrypt.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\wincrypt.h',0,'','',4MB,'S-1-5-18',''),
        @('sdk-shared/bcrypt.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared\bcrypt.h',79906,'0cf4c7a0e55aaaeab9bad8f2ab7b2bfdc20da3b51c1ca2c5ad8919529dbc7526','',1MB,'S-1-5-18',''),
        @('sdk-um-lib/kernel32.lib','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\kernel32.lib',311908,'842f5ce7ad8cf5aab7491b791e7968d2be510ae93f4019d3311797289399d221','',4MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('sdk-um-lib/bcrypt.lib','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\bcrypt.lib',14576,'9fe31df255d17b0339391ff80a71bf2c5d442cc301bd2fe6eeea00b626f10785','',4MB,'S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('system32/kernel32.dll','C:\Windows\System32\kernel32.dll',857856,'ea6ea7ae7fc4c8231e8703a20c669381ef0573122d28cda85fed8ba9d739313b','10.0.26100.33822 (WinBuild.160101.0800)',8MB,'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','7d38fd81335c6ae20e1366a5127456d9b66e3eb34d7385cf9d730508af5a5c9f'),
        @('system32/bcrypt.dll','C:\Windows\System32\bcrypt.dll',195144,'869addb035dca86e5b83c6a014c87627546eac27f114eeb7eb9111d805115e0a','10.0.26100.34029 (WinBuild.160101.0800)',8MB,'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','7d38fd81335c6ae20e1366a5127456d9b66e3eb34d7385cf9d730508af5a5c9f'),
        @('system32/wintrust.dll','C:\Windows\System32\Wintrust.dll',0,'','*',8MB,'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464',''),
        @('system32/crypt32.dll','C:\Windows\System32\Crypt32.dll',0,'','*',8MB,'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','')
    )
    Assert-ProbePredicate ($specs.Count -eq 19) 'closed nineteen stock role specifications'
    $heldByRole=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($spec in $specs){
        $h=Open-ProbeRole $spec[1] $spec[0] $spec[2] $spec[3] $spec[4] $spec[5] $spec[6] $spec[7]
        $heldByRole.Add($spec[0],$h)
    }
    Assert-ProbePredicate ($stock.Count -eq 19 -and $stockRows.Count -eq 19 -and $heldByRole.Count -eq 19 -and
        $reservedBytes -eq $stockBytes -and $stockBytes -le 40MB) 'complete bounded fixed stock role census'
    Assert-ProbePredicate ($ExecutionContext.SessionState.LanguageMode.ToString() -ceq 'FullLanguage' -and
        [string]::Equals($PSHOME,$psRoot,[StringComparison]::OrdinalIgnoreCase)) 'exact ordinary stock PowerShell home'
    $proc=[Diagnostics.Process]::GetCurrentProcess()
    try{Assert-ProbePredicate ($proc.Id -eq $PID -and
        [string]::Equals($proc.MainModule.FileName,[IO.Path]::Combine($psRoot,'pwsh.exe'),[StringComparison]::OrdinalIgnoreCase)) 'exact loaded stock engine'}
    finally{$proc.Dispose()}
    Assert-ProbePredicate ([string]::Equals([System.Management.Automation.Language.Parser].Assembly.Location,
        [IO.Path]::Combine($psRoot,'System.Management.Automation.dll'),[StringComparison]::OrdinalIgnoreCase)) 'exact loaded stock SMA'
    $cabinet=$heldByRole['system32/Cabinet.dll']
    Assert-ProbePredicate ($cabinet.row.fileVersion -ceq '5.00 (WinBuild.160101.0800)' -and
        $cabinet.row.sha256 -ceq '796d5ee7c215f4bca2b6f934c93dbda7f1612954ed58664e9e246e0fb2ee3ace') 'exact prior reported Cabinet version and body'
    $result.priorCabinet=[ordered]@{head='a7b4293efc5e0931a070b91d13b76911251b3242';
        version=$cabinet.row.fileVersion;ordinalScope='PRIOR_EXACT_METADATA_ONLY_NOT_REPEATED'}
    $result.phase='fixed-header-symbol-and-literal-census'
    $macroValues=[ordered]@{WTD_UI_NONE=2;WTD_REVOKE_WHOLECHAIN=1;WTD_CHOICE_FILE=1;
        WTD_STATEACTION_VERIFY=1;WTD_STATEACTION_CLOSE=2;WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT=128;
        WTD_CACHE_ONLY_URL_RETRIEVAL=4096;WTD_DISABLE_MD2_MD4=8192;WSS_VERIFY_SPECIFIC=1}
    $headerRows=[Collections.Generic.List[object]]::new()
    $headerRows.Add((Get-ProbeHeaderMetadata $heldByRole['sdk-um/windows.h'] 64KB ([string[]]@()) ([ordered]@{})))
    $headerRows.Add((Get-ProbeHeaderMetadata $heldByRole['sdk-um/wintrust.h'] 1MB @(
        'WINTRUST_FILE_INFO','WINTRUST_DATA','WINTRUST_SIGNATURE_SETTINGS','WinVerifyTrust',
        'WTHelperProvDataFromStateData','WTHelperGetProvSignerFromChain','CRYPT_PROVIDER_DATA',
        'CRYPT_PROVIDER_SGNR','CRYPT_PROVIDER_CERT') $macroValues))
    $headerRows.Add((Get-ProbeHeaderMetadata $heldByRole['sdk-um/softpub.h'] 256KB @(
        'WINTRUST_ACTION_GENERIC_VERIFY_V2') ([ordered]@{})))
    $headerRows.Add((Get-ProbeHeaderMetadata $heldByRole['sdk-um/wincrypt.h'] 4MB @(
        'CERT_CONTEXT','PCCERT_CONTEXT') ([ordered]@{})))
    $headerRows.Add((Get-ProbeHeaderMetadata $heldByRole['sdk-shared/bcrypt.h'] 1MB @(
        'BCRYPT_SHA256_ALG_HANDLE','BCryptHash') ([ordered]@{})))
    Assert-ProbePredicate ($headerRows.Count -eq 5) 'complete fixed five direct source-header metadata roles'
    $result.headers=$headerRows.ToArray()
    $result.phase='fixed-inbox-wintrust-nominal-exports'
    $result.wintrust=Read-ProbeWinTrustExport (Read-ProbeBody $heldByRole['system32/wintrust.dll'] 8MB) $required
    $result.phase='fixed-inbox-support-nominal-pe'
    $peRows=[Collections.Generic.List[object]]::new()
    foreach($name in @('system32/crypt32.dll','system32/bcrypt.dll','system32/kernel32.dll')){
        $h=$heldByRole[$name]
        $peRows.Add([ordered]@{role=$name;geometry=(Get-ProbePeGeometry (Read-ProbeBody $h 8MB))})
    }
    Assert-ProbePredicate ($peRows.Count -eq 3) 'complete fixed three supporting nominal PE roles'
    $result.nominalSystemPE=$peRows.ToArray()
    $result.phase='complete-cache-only-wintrust-stock-nominal-metadata'
    $result.status='OBSERVED_CACHE_ONLY_WINTRUST_STOCK_NOMINAL_METADATA_ONLY'
}catch{
    $result.status='HOLD';$failure=$_.Exception.GetType().FullName
    $result.failureType=if($failure -cmatch '^[A-Za-z0-9_.+]{1,160}$'){$failure}else{'OTHER'}
    $result.hresult=[int]$_.Exception.HResult
    $id=$_.FullyQualifiedErrorId;$result.errorId=if($id -cmatch '^[A-Za-z0-9_.+,-]{1,160}$'){$id}else{'OTHER'}
    $result.errorLine=$_.InvocationInfo.ScriptLineNumber
}finally{
    $firstPredicate=$result.predicate;$firstPhase=$result.phase;$firstAccess=$result.accessRole;$firstDenied=$result.deniedAccess
    foreach($h in $stock){
        try{Confirm-ProbeRole $h}
        catch{$h.row.repeat=$false;$result.status='HOLD';if($null -eq $result.postFailure){$result.postFailure=[ordered]@{role=$h.row.role;hresult=[int]$_.Exception.HResult}}}
        finally{$h.stream.Dispose()}
    }
    foreach($dir in $rootRows){
        try{
            Assert-ProbeAncestor ([IO.Path]::Combine($dir.path,'boundary'))
            $a=Get-ProbeAccess ([IO.DirectoryInfo]::new($dir.path)) $dir.role
            Assert-ProbePredicate ($a.owner -ceq $dir.owner -and $a.sha256 -ceq $dir.aclSha256) 'same protected selected root post-access'
            $dir.row.repeat=$true
        }catch{$result.status='HOLD';$dir.row.repeat=$false;if($null -eq $result.postFailure){$result.postFailure=[ordered]@{role=$dir.role;hresult=[int]$_.Exception.HResult}}}
    }
    $result.predicate=$firstPredicate;$result.phase=$firstPhase;$result.accessRole=$firstAccess;$result.deniedAccess=$firstDenied
    $result.directories=$directoryReceipts.ToArray()
    # Creation/write times and file attributes remain private identity
    # stamps in the held rows; only the closed role-specific facts leave.
    $publicRoles=[Collections.Generic.List[object]]::new()
    foreach($row in $stockRows){
        $publicRoles.Add([ordered]@{role=$row.role;bytes=$row.bytes;sha256=$row.sha256;owner=$row.owner;
            aclSha256=$row.aclSha256;fileVersion=$row.fileVersion;repeat=$row.repeat})
    }
    $result.roles=$publicRoles.ToArray()
    $result.nonEffectiveCreatorOwner=$nonEffectiveCreatorOwner.ToArray();$result.nonEffectiveCreatorOwnerRepeated=$nonEffectiveCreatorOwnerRepeated
    $result.reservedBytes=$reservedBytes;$result.observedBytes=$stockBytes
}
$json=[System.Text.Json.JsonSerializer]::Serialize([object]$result,[Collections.Specialized.OrderedDictionary],[System.Text.Json.JsonSerializerOptions]::new())
Assert-ProbePredicate ($json.Length -gt 0 -and $json.Length -le 65536) 'bounded typed probe receipt'
'FLITZ_LZMS_CACHE_ONLY_WINTRUST_STOCK_METADATA '+$json
if($result.status -cne 'OBSERVED_CACHE_ONLY_WINTRUST_STOCK_NOMINAL_METADATA_ONLY'){
    throw [InvalidOperationException]::new('fixed staged stock WinTrust metadata HOLD')
}
