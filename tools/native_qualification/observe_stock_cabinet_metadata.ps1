# Original nonshipping standard public-hosted x64 stock Cabinet metadata witness.
# Only inert SDK/header/archive/PE and protected stock signature observation.
# No Cabinet load by actor, compiler, linker, generated file, package, user data or product.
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
                $fixedInherited=$role -cin @('sdk-um','sdk-um-lib','stock-powershell-root','stock-security-module-root')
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
function Get-ProbeCmdlet([string]$qualified,[string]$name,[string]$module,[string]$dll){
    $found=@(Microsoft.PowerShell.Core\Get-Command -Name $qualified -ErrorAction Stop)
    Assert-ProbePredicate ($found.Count -eq 1 -and $found[0] -is [System.Management.Automation.CmdletInfo] -and $found[0].Name -ceq $name -and $found[0].ModuleName -ceq $module) 'exact stock cmdlet identity'
    $c=$found[0]
    Assert-ProbePredicate ([string]::Equals($c.ImplementingType.Assembly.Location,[IO.Path]::Combine($script:psRoot,$dll),[StringComparison]::OrdinalIgnoreCase)) 'exact stock cmdlet implementation'
    return $c
}

function Get-ProbeSignerChain([Security.Cryptography.X509Certificates.X509Certificate2]$cert){
    $chain=[Security.Cryptography.X509Certificates.X509Chain]::new()
    try{
        $policy=$chain.ChainPolicy
        $policy.RevocationMode=[Security.Cryptography.X509Certificates.X509RevocationMode]::Online
        $policy.RevocationFlag=[Security.Cryptography.X509Certificates.X509RevocationFlag]::ExcludeRoot
        $policy.VerificationFlags=[Security.Cryptography.X509Certificates.X509VerificationFlags]::NoFlag
        $policy.TrustMode=[Security.Cryptography.X509Certificates.X509ChainTrustMode]::System
        $policy.UrlRetrievalTimeout=[TimeSpan]::FromSeconds(15)
        [void]$policy.ApplicationPolicy.Add([Security.Cryptography.Oid]::new('1.3.6.1.5.5.7.3.3'))
        $watch=[Diagnostics.Stopwatch]::StartNew()
        $valid=$chain.Build($cert)
        $ms=$watch.ElapsedMilliseconds
        Assert-ProbeCondition ($chain.ChainElements.Count -gt 0 -and $chain.ChainElements.Count -le 12 -and $chain.ChainStatus.Count -le 24) 'bounded signer chain'
        $chainRows=[Collections.Generic.List[object]]::new()
        $flags=[Collections.Generic.List[string]]::new()
        foreach($statusRow in $chain.ChainStatus){$flags.Add($statusRow.Status.ToString())}
        foreach($element in $chain.ChainElements){
            $m=Get-ProbeCertificate $element.Certificate
            Assert-ProbeCondition ($element.ChainElementStatus.Count -le 24) 'bounded chain element statuses'
            $elementFlags=[Collections.Generic.List[string]]::new()
            foreach($statusRow in $element.ChainElementStatus){$elementFlags.Add($statusRow.Status.ToString())}
            $chainRows.Add([ordered]@{simpleName=$m.simpleName;derSHA256=$m.derSHA256;flags=$elementFlags.ToArray()})
        }
        return ,([ordered]@{valid=$valid;elapsedMilliseconds=$ms;flags=$flags.ToArray();elements=$chainRows.ToArray();policy='ONLINE_EXCLUDE_ROOT_NO_FLAG_SYSTEM_CODE_SIGNING'})
    }finally{$chain.Dispose()}
}

function Get-ProbeCertificate([Security.Cryptography.X509Certificates.X509Certificate2]$cert){
    Assert-ProbeCondition ($null -ne $cert) 'selected stock certificate present'
    $der=$cert.RawData
    Assert-ProbeCondition ($der -is [byte[]] -and $der.Length -gt 0 -and $der.Length -le 1MB) 'bounded selected certificate extent'
    $name=$cert.GetNameInfo([Security.Cryptography.X509Certificates.X509NameType]::SimpleName,$false)
    $issuerName=$cert.GetNameInfo([Security.Cryptography.X509Certificates.X509NameType]::SimpleName,$true)
    $subject=$cert.Subject;$issuer=$cert.Issuer;$thumb=$cert.Thumbprint
    foreach($value in @($name,$issuerName,$subject,$issuer)){
        Assert-ProbeCondition ($value -is [string] -and $value -cmatch '^[\x20-\x7E]{1,512}$') 'bounded printable selected certificate field'
    }
    Assert-ProbeCondition ($thumb -is [string] -and $thumb -cmatch '^[0-9A-Fa-f]{40}$') 'bounded selected certificate thumbprint'
    $from=$cert.NotBefore.ToUniversalTime().Ticks;$until=$cert.NotAfter.ToUniversalTime().Ticks
    Assert-ProbeCondition ($from -gt 0 -and $until -gt $from) 'selected certificate date geometry'
    return ,([ordered]@{simpleName=$name;issuerSimpleName=$issuerName;subject=$subject;issuer=$issuer;thumbprintSHA1=$thumb.ToUpperInvariant();derBytes=$der.Length;derSHA256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($der)).ToLowerInvariant();notBeforeUtcTicks=$from;notAfterUtcTicks=$until})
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

function Get-ProbeSignature($h,$command,$observation){
    $sig=$null
    try{
        $watch=[Diagnostics.Stopwatch]::StartNew()
        $received=@(& $command -LiteralPath $h.file.FullName -ErrorAction Stop)
        Assert-ProbePredicate ($received.Count -eq 1 -and $received[0] -is [System.Management.Automation.Signature] -and
            $watch.ElapsedMilliseconds -le 30000) 'one bounded stock role signature observation'
        $sig=$received[0]
        Assert-ProbePredicate ([string]::Equals($sig.Path,$h.file.FullName,[StringComparison]::OrdinalIgnoreCase) -and
            $sig.Status -is [System.Management.Automation.SignatureStatus] -and
            $sig.SignatureType -is [System.Management.Automation.SignatureType]) 'exact selected stock signature identity'
        $observation.signature=[ordered]@{status=$sig.Status.ToString();kind=$sig.SignatureType.ToString();signer=$null;chain=$null}
        if($sig.SignerCertificate -is [Security.Cryptography.X509Certificates.X509Certificate2]){
            $observation.signature.signer=Get-ProbeCertificate $sig.SignerCertificate
        }
        Assert-ProbePredicate ($observation.signature.status -ceq 'Valid' -and
            $observation.signature.kind -cin @('Authenticode','Catalog') -and
            $null -ne $observation.signature.signer) 'ordinary selected signature valid'
        $observation.signature.chain=Get-ProbeSignerChain $sig.SignerCertificate
        $c=$observation.signature.chain
        Assert-ProbePredicate ($c.valid -and $c.elapsedMilliseconds -le 30000 -and $c.flags.Count -eq 0) 'ordinary current online chain valid'
        foreach($element in $c.elements){Assert-ProbePredicate ($element.flags.Count -eq 0) 'ordinary chain element statuses empty'}
        # Observation only: this does not accept a leaf, publisher, chain,
        # role or loader for a later compiler or runtime.
    }finally{
        if($null -ne $sig){
            if($null -ne $sig.SignerCertificate){$sig.SignerCertificate.Dispose()}
            if($null -ne $sig.TimeStamperCertificate -and ![object]::ReferenceEquals($sig.TimeStamperCertificate,$sig.SignerCertificate)){$sig.TimeStamperCertificate.Dispose()}
        }
    }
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
    Assert-ProbePredicate ($cap -gt 0 -and $n -gt 0 -and $n -le $cap -and $script:stock.Count -lt 8 -and $script:reservedBytes -le (40MB-$n)) 'bounded fixed role aggregate'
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
function Read-ProbeArchiveSymbol([byte[]]$b,[long]$start,[long]$end){
    Assert-ProbePredicate ($start -ge 0 -and $start -lt $end -and $end -le $b.LongLength) 'bounded COFF import string interval'
    for($i=$start;$i -lt $end -and $i-$start -le 256;$i++){
        if($b[$i] -eq 0){
            Assert-ProbePredicate ($i -gt $start) 'nonempty COFF import string'
            return ,([ordered]@{value=[Text.Encoding]::ASCII.GetString($b,[int]$start,[int]($i-$start));next=$i+1})
        }
        Assert-ProbePredicate ($b[$i] -ge 33 -and $b[$i] -le 126) 'bounded printable COFF import string'
    }
    Assert-ProbePredicate $false 'bounded terminated COFF import string'
}
function Read-ProbeArchive([byte[]]$b,[string[]]$required,[switch]$CensusOnly,$OrdinalExports=$null){
    Assert-ProbePredicate ($b.LongLength -ge 8 -and $b.LongLength -le 4MB -and
        [Text.Encoding]::ASCII.GetString($b,0,8) -ceq ('!<arch>'+[char]10)) 'exact ordinary COFF archive magic'
    Assert-ProbePredicate ($required.Count -eq 10 -and ([Collections.Generic.HashSet[string]]::new($required,[StringComparer]::Ordinal)).Count -eq 10) 'closed required Cabinet API roster'
    $hits=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $census=$null;$sourceCounts=$null
    if($null -ne $OrdinalExports){
        Assert-ProbePredicate (!$CensusOnly -and $script:result.phase -cin @('authored-inert-format-controls','held-Cabinet-import-ordinal-admission') -and
            $OrdinalExports.module -ceq 'cabinet.dll' -and $OrdinalExports.loader -ceq 'UNASSESSED' -and
            $OrdinalExports.closure -ceq 'NOMINAL_ONLY' -and $OrdinalExports.required.Count -eq 10) 'closed exact ordinal import evidence'
        $exportOrdinals=[Collections.Generic.HashSet[long]]::new()
        for($slot=0;$slot -lt $required.Count;$slot++){
            $row=$OrdinalExports.required[$slot]
            Assert-ProbePredicate ($row.name -ceq $required[$slot] -and $row.kind -ceq 'DIRECT_EXECUTABLE' -and
                $row.ordinal -ge 1 -and $row.ordinal -le 65535 -and $exportOrdinals.Add([long]$row.ordinal)) 'exact unique direct named export ordinal roster'
        }
    }
    if($CensusOnly){
        Assert-ProbePredicate ($script:result.phase -cin @('authored-inert-format-controls','held-Cabinet-import-census-only')) 'closed diagnostic archive phase'
        $census=[Collections.Generic.List[object]]::new();$sourceCounts=[int[]]::new(10)
    }
    $memberCount=0;$shortCount=0;$otherCount=0;$linkerCount=0;$nameCount=0;$at=8L
    while($at -lt $b.LongLength){
        $memberCount++
        Assert-ProbePredicate ($memberCount -le 32768 -and $at -le $b.LongLength-60 -and
            $b[$at+58] -eq 96 -and $b[$at+59] -eq 10) 'bounded archive member header'
        for($i=0;$i -lt 58;$i++){
            Assert-ProbePredicate ($b[$at+$i] -ge 32 -and $b[$at+$i] -le 126) 'printable archive header field'
        }
        $name=[Text.Encoding]::ASCII.GetString($b,[int]$at,16).TrimEnd(' ')
        $field=[Text.Encoding]::ASCII.GetString($b,[int]($at+48),10).TrimEnd(' ')
        $size=0L
        Assert-ProbePredicate ($name.Length -gt 0 -and $field -cmatch '^[0-9]{1,10}$' -and
            [long]::TryParse($field,[Globalization.NumberStyles]::None,[Globalization.CultureInfo]::InvariantCulture,[ref]$size)) 'bounded archive member size field'
        $payload=$at+60
        Assert-ProbePredicate ($size -gt 0 -and $size -le $b.LongLength-$payload) 'complete archive payload interval'
        $end=$payload+$size
        if($name -ceq '/'){
            $linkerCount++
            Assert-ProbePredicate ($linkerCount -le 2 -and $memberCount -eq $linkerCount) 'only two leading archive linker members'
        }elseif($name -ceq '//'){
            $nameCount++
            Assert-ProbePredicate ($nameCount -eq 1 -and $linkerCount -eq 2) 'one archive long-name table after linker members'
        }else{
            Assert-ProbePredicate ($linkerCount -eq 2 -and $size -ge 20) 'bounded ordinary or short COFF member'
            $sig1=Read-ProbeU16 $b $payload;$sig2=Read-ProbeU16 $b ($payload+2);$ver=Read-ProbeU16 $b ($payload+4)
            if($sig1 -eq 0 -and $sig2 -eq 65535 -and $ver -eq 0){
                $shortCount++
                $machine=Read-ProbeU16 $b ($payload+6);$dataBytes=Read-ProbeU32 $b ($payload+12)
                $ordinalOrHint=Read-ProbeU16 $b ($payload+16);$typeBits=Read-ProbeU16 $b ($payload+18)
                $importType=$typeBits -band 3L;$nameType=($typeBits -shr 2) -band 7L
                Assert-ProbePredicate ($machine -eq 34404 -and $dataBytes -eq $size-20 -and
                    $dataBytes -ge 4 -and ($typeBits -band 0xffe0L) -eq 0 -and $importType -le 2 -and $nameType -le 4) 'exact bounded x64 short import header'
                $symbol=Read-ProbeArchiveSymbol $b ($payload+20) $end;$module=Read-ProbeArchiveSymbol $b $symbol.next $end
                Assert-ProbePredicate ($module.value -cmatch '^[A-Za-z0-9_.-]{1,124}\.dll$' -and $module.value -cnotmatch '\.\.') 'bounded nominal short import module'
                $effective=$null
                if($nameType -eq 4){
                    $export=Read-ProbeArchiveSymbol $b $module.next $end
                    Assert-ProbePredicate ($export.next -eq $end) 'exact EXPORTAS short import payload'
                    $effective=$export.value
                }else{
                    Assert-ProbePredicate ($module.next -eq $end) 'exact two-string short import payload'
                    if($nameType -ne 0){
                        $effective=$symbol.value
                        if($nameType -cin @(2,3) -and $effective -cmatch '^[?@_]'){$effective=$effective.Substring(1)}
                        if($nameType -eq 3){
                            $suffix=$effective.IndexOf('@',[StringComparison]::Ordinal)
                            if($suffix -ge 0){$effective=$effective.Substring(0,$suffix)}
                        }
                    }
                }
                # Default named semantics are preserved exactly. The new
                # explicit mode admits only a source symbol joined to the
                # held direct named export's actual ordinal, never a hint.
                if($symbol.value -cin $required -or ($null -ne $effective -and $effective -cin $required)){
                    $exactRequired=($importType -eq 0 -and $nameType -cin @(1,2,3,4) -and
                        $symbol.value -cin $required -and $effective -ceq $symbol.value -and
                        [string]::Equals($module.value,'Cabinet.dll',[StringComparison]::OrdinalIgnoreCase) -and
                        !$hits.ContainsKey($symbol.value))
                    $ordinalSlot=-1
                    if($null -ne $OrdinalExports){
                        for($slot=0;$slot -lt $required.Count;$slot++){
                            if($symbol.value -ceq $required[$slot]){$ordinalSlot=$slot;break}
                        }
                        $exactRequired=($importType -eq 0 -and $nameType -eq 0 -and $null -eq $effective -and
                            $ordinalSlot -ge 0 -and $ordinalOrHint -eq $OrdinalExports.required[$ordinalSlot].ordinal -and
                            [string]::Equals($module.value,'Cabinet.dll',[StringComparison]::OrdinalIgnoreCase) -and
                            !$hits.ContainsKey($symbol.value))
                    }
                    if($CensusOnly){
                        Assert-ProbePredicate ($census.Count -lt 20) 'bounded required-member diagnostic census'
                        $sourceOrdinal=-1;$effectiveOrdinal=-1
                        for($requiredOrdinal=0;$requiredOrdinal -lt $required.Count;$requiredOrdinal++){
                            if($symbol.value -ceq $required[$requiredOrdinal]){$sourceOrdinal=$requiredOrdinal}
                            if($null -ne $effective -and $effective -ceq $required[$requiredOrdinal]){
                                $effectiveOrdinal=$requiredOrdinal
                            }
                        }
                        Assert-ProbePredicate ($sourceOrdinal -ge 0 -or $effectiveOrdinal -ge 0) 'closed diagnostic required roster match'
                        $rawUnique=$false
                        if($sourceOrdinal -ge 0){
                            $rawUnique=$sourceCounts[$sourceOrdinal] -eq 0
                            $sourceCounts[$sourceOrdinal]++
                        }
                        $census.Add([ordered]@{
                            memberOrdinal=$memberCount;importType=$importType;nameType=$nameType;hintOrOrdinal=$ordinalOrHint;
                            sourceRequiredOrdinal=$sourceOrdinal;effectiveRequiredOrdinal=$effectiveOrdinal;
                            code=($importType -eq 0);named=($nameType -cin @(1,2,3,4));
                            requiredSource=($symbol.value -cin $required);identity=($effective -ceq $symbol.value);
                            cabinetModule=[string]::Equals($module.value,'Cabinet.dll',[StringComparison]::OrdinalIgnoreCase);
                            uniqueRawSource=$rawUnique;originalNamedPredicateLocal=$exactRequired})
                        if($exactRequired){$hits.Add($symbol.value,$true)}
                    }else{
                        if(!$exactRequired -and $script:result.phase -ceq 'held-Cabinet-import-archive'){
                            # Only the actual first failing required-member predicate is
                            # diagnosed. No raw symbol, module, member body or path escapes.
                            $symbolOrdinal=-1;$effectiveOrdinal=-1
                            for($requiredOrdinal=0;$requiredOrdinal -lt $required.Count;$requiredOrdinal++){
                                if($symbol.value -ceq $required[$requiredOrdinal]){$symbolOrdinal=$requiredOrdinal}
                                if($null -ne $effective -and $effective -ceq $required[$requiredOrdinal]){
                                    $effectiveOrdinal=$requiredOrdinal
                                }
                            }
                            $script:result.archiveRequiredFailure=[ordered]@{
                                memberOrdinal=$memberCount;importType=$importType;nameType=$nameType;hintOrOrdinal=$ordinalOrHint;
                                sourceRequiredOrdinal=$symbolOrdinal;effectiveRequiredOrdinal=$effectiveOrdinal;
                                code=($importType -eq 0);named=($nameType -cin @(1,2,3,4));
                                requiredSource=($symbol.value -cin $required);identity=($effective -ceq $symbol.value);
                                cabinetModule=[string]::Equals($module.value,'Cabinet.dll',[StringComparison]::OrdinalIgnoreCase);
                                unique=(!$hits.ContainsKey($symbol.value))}
                        }
                        if($null -eq $OrdinalExports){
                            Assert-ProbePredicate $exactRequired 'exact unique required Cabinet CODE named short import'
                        }else{
                            Assert-ProbePredicate $exactRequired 'exact unique required Cabinet CODE ordinal and named-export join'
                        }
                        $slice=[byte[]]::new([int]$size);[Array]::Copy($b,[int]$payload,$slice,0,$slice.Length)
                        $member=[ordered]@{name=$symbol.value;ordinal=$memberCount;offset=$payload;bytes=$size;
                            sha256=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($slice)).ToLowerInvariant();
                            importType=$importType;nameType=$nameType;hint=$ordinalOrHint;module='cabinet.dll';effectiveName=$effective}
                        if($null -ne $OrdinalExports){
                            [void]$member.Remove('hint');$member['importOrdinal']=$ordinalOrHint
                            $member['namedExportOrdinal']=$OrdinalExports.required[$ordinalSlot].ordinal
                            $member['binding']='ORDINAL_EXACT_NAMED_EXPORT'
                        }
                        $hits.Add($symbol.value,$member)
                    }
                }
            }else{
                # Long/pseudo COFF members are census only, not selected link proof.
                Assert-ProbePredicate ($sig1 -eq 34404 -or ($sig1 -eq 0 -and $sig2 -eq 65535 -and
                    $ver -ge 2 -and (Read-ProbeU16 $b ($payload+6)) -eq 34404)) 'ordinary x64 COFF member signature'
                $otherCount++
            }
        }
        if(($size % 2) -eq 1){
            Assert-ProbePredicate ($end -lt $b.LongLength -and $b[$end] -eq 10) 'exact archive odd member newline pad'
            $end++
        }
        $at=$end
    }
    if($CensusOnly){
        Assert-ProbePredicate ($at -eq $b.LongLength -and $linkerCount -eq 2 -and
            $memberCount -eq $linkerCount+$nameCount+$shortCount+$otherCount) 'complete exact diagnostic Cabinet archive geometry'
        return ,([ordered]@{members=$memberCount;linkerMembers=$linkerCount;longNameTables=$nameCount;
            shortImports=$shortCount;otherCOFF=$otherCount;requiredRows=$census.ToArray();
            originalAdmission='NOT_PERFORMED';linkSelection='UNASSESSED'})
    }
    Assert-ProbePredicate ($at -eq $b.LongLength -and $linkerCount -eq 2 -and
        $memberCount -eq $linkerCount+$nameCount+$shortCount+$otherCount -and $hits.Count -eq 10) 'complete exact required Cabinet archive census'
    return ,([ordered]@{members=$memberCount;linkerMembers=$linkerCount;longNameTables=$nameCount;
        shortImports=$shortCount;otherCOFF=$otherCount;required=@(foreach($name in $required){$hits[$name]});linkSelection='UNASSESSED'})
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
function Read-ProbeCabinetExport([byte[]]$b,[string[]]$required){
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
        [string]::Equals((Read-ProbeExportString $b $sections $headers $moduleRva $exportEnd),'Cabinet.dll',[StringComparison]::OrdinalIgnoreCase) -and
        $functionCount -ge 1 -and $functionCount -le 8192 -and $nameCount -ge 10 -and $nameCount -le 8192 -and
        $baseOrdinal+$functionCount -le 65536) 'bounded exact Cabinet named export roster'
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
    Assert-ProbePredicate ($hits.Count -eq 10) 'complete ten required exact named Cabinet exports'
    return ,([ordered]@{geometry=$geometry;module='cabinet.dll';baseOrdinal=$baseOrdinal;functionCount=$functionCount;
        namedCount=$nameCount;required=@(foreach($name in $required){$hits[$name]});loader='UNASSESSED';closure='NOMINAL_ONLY'})
}

# Inert raw-table crosscheck only. Microsoft PE/COFF NameType=0 means
# ordinal, and the PE named export ordinal is its base plus EAT index.
# A matching numeric observation does not establish a selected link or loader.
function Get-ProbeOrdinalCensus($archive,$exports,[string[]]$required){
    Assert-ProbePredicate ($archive.originalAdmission -ceq 'NOT_PERFORMED' -and $archive.requiredRows.Count -le 20 -and
        $required.Count -eq 10 -and $exports.required.Count -eq 10 -and $exports.loader -ceq 'UNASSESSED') 'closed raw archive and PE diagnostic inputs'
    $slots=[Collections.Generic.List[object]]::new()
    for($i=0;$i -lt $required.Count;$i++){
        $export=$exports.required[$i]
        Assert-ProbePredicate ($export.name -ceq $required[$i] -and $export.ordinal -ge 0 -and $export.ordinal -le 65535 -and
            $export.kind -cin @('DIRECT_EXECUTABLE','FORWARDER')) 'exact fixed named raw PE export diagnostic slot'
        $rows=[Collections.Generic.List[object]]::new()
        foreach($member in $archive.requiredRows){
            if($member.sourceRequiredOrdinal -ne $i -and $member.effectiveRequiredOrdinal -ne $i){continue}
            $ordinalMatches=$null
            if($member.nameType -eq 0){
                $ordinalMatches=($member.sourceRequiredOrdinal -eq $i -and $member.code -and $member.cabinetModule -and
                    $member.hintOrOrdinal -eq $export.ordinal)
            }
            $rows.Add([ordered]@{
                memberOrdinal=$member.memberOrdinal;importType=$member.importType;nameType=$member.nameType;
                hintOrOrdinal=$member.hintOrOrdinal;sourceRequiredOrdinal=$member.sourceRequiredOrdinal;
                effectiveRequiredOrdinal=$member.effectiveRequiredOrdinal;code=$member.code;named=$member.named;
                requiredSource=$member.requiredSource;identity=$member.identity;cabinetModule=$member.cabinetModule;
                uniqueRawSource=$member.uniqueRawSource;originalNamedPredicateLocal=$member.originalNamedPredicateLocal;
                ordinalMatchesExactNamedExport=$ordinalMatches})
        }
        $slots.Add([ordered]@{requiredOrdinal=$i;exportOrdinal=$export.ordinal;exportKind=$export.kind;
            memberCount=$rows.Count;members=$rows.ToArray()})
    }
    return ,([ordered]@{slots=$slots.ToArray();originalAdmission='NOT_PERFORMED';linkSelection='UNASSESSED';loader='UNASSESSED'})
}

# Authored in-memory archive and PE fixtures. No installed archive data used.
function Get-ProbeFixtureMember([string]$name,[byte[]]$body){
    $field=$name.PadRight(16)+'0'.PadRight(12)+'0'.PadRight(6)+'0'.PadRight(6)+'0'.PadRight(8)+
        $body.Length.ToString([Globalization.CultureInfo]::InvariantCulture).PadRight(10)+[char]96+[char]10
    Assert-ProbePredicate ($field.Length -eq 60 -and $body.Length -gt 0) 'authored archive fixture header'
    $list=[Collections.Generic.List[byte]]::new()
    $list.AddRange([Text.Encoding]::ASCII.GetBytes($field));$list.AddRange($body)
    if(($body.Length % 2) -eq 1){$list.Add(10)}
    return ,$list.ToArray()
}
function Get-ProbeFixtureImport([string]$name,[string]$module,[uint16]$typeBits,[string]$exportName,[uint16]$ordinalHint=0){
    $text=$name+[char]0+$module+[char]0
    if((($typeBits -shr 2) -band 7) -eq 4){$text+=$exportName+[char]0}
    $payload=[Text.Encoding]::ASCII.GetBytes($text);$body=[byte[]]::new(20+$payload.Length)
    [Array]::Copy([BitConverter]::GetBytes([uint16]65535),0,$body,2,2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]34404),0,$body,6,2)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$payload.Length),0,$body,12,4)
    [Array]::Copy([BitConverter]::GetBytes($ordinalHint),0,$body,16,2)
    [Array]::Copy([BitConverter]::GetBytes($typeBits),0,$body,18,2)
    [Array]::Copy($payload,0,$body,20,$payload.Length)
    return ,(Get-ProbeFixtureMember 'cabinet.dll/' $body)
}
function Get-ProbeFixtureArchive([string[]]$required,[int]$variant){
    $list=[Collections.Generic.List[byte]]::new()
    $list.AddRange([Text.Encoding]::ASCII.GetBytes('!<arch>'+[char]10))
    $list.AddRange((Get-ProbeFixtureMember '/' ([byte[]]@(0,0,0,0))))
    $list.AddRange((Get-ProbeFixtureMember '/' ([byte[]]@(0,0,0,0))))
    for($i=0;$i -lt $required.Count;$i++){
        if($i -eq 0 -and $variant -cin @(1,18)){continue}
        $name=$required[$i];$module='Cabinet.dll';$typeBits=[uint16]4;$exportName='';$ordinalHint=[uint16]0
        if($i -eq 0 -and $variant -eq 2){$module='Other.dll'}
        if($i -eq 0 -and $variant -eq 3){$typeBits=[uint16]5}
        if($i -eq 0 -and $variant -eq 4){$typeBits=[uint16]36}
        if($i -eq 0 -and $variant -eq 5){$name=$required[1]}
        if($i -eq 0 -and $variant -eq 9){$typeBits=[uint16]8}
        if($i -eq 0 -and $variant -eq 10){$typeBits=[uint16]12}
        if($i -eq 0 -and $variant -eq 11){$typeBits=[uint16]16;$exportName=$name}
        if($i -eq 0 -and $variant -eq 12){$typeBits=[uint16]16;$exportName='WrongExport'}
        if($i -eq 0 -and $variant -cin @(13,14)){$typeBits=[uint16]0;$ordinalHint=[uint16]($variant-12)}
        if($variant -cin @(15,16,17,18,19,20,21,22)){
            $typeBits=[uint16]0;$ordinalHint=[uint16]($i+1)
            if($i -eq 0){
                if($variant -eq 16){$ordinalHint=[uint16]2}
                if($variant -eq 17){$name=$required[1];$ordinalHint=[uint16]2}
                if($variant -eq 19){$module='Other.dll'}
                if($variant -eq 20){$typeBits=[uint16]1}
                if($variant -eq 21){$typeBits=[uint16]4}
                if($variant -eq 22){$typeBits=[uint16]32}
            }
        }
        $list.AddRange((Get-ProbeFixtureImport $name $module $typeBits $exportName $ordinalHint))
    }
    return ,$list.ToArray()
}
function Test-ProbeArchive([string[]]$required){
    $good=Get-ProbeFixtureArchive $required 0;$row=Read-ProbeArchive $good $required
    Assert-ProbePredicate ($row.members -eq 12 -and $row.shortImports -eq 10 -and $row.otherCOFF -eq 0 -and
        $row.required.Count -eq 10 -and $row.linkSelection -ceq 'UNASSESSED') 'authored full short import positive'
    foreach($variant in @(9,10,11)){
        $named=Read-ProbeArchive (Get-ProbeFixtureArchive $required $variant) $required
        Assert-ProbePredicate ($named.required[0].nameType -eq ($variant-7) -and
            $named.required[0].effectiveName -ceq $required[0]) 'authored exact effective named import positive'
    }
    $refused=0
    foreach($i in @(1,2,3,4,5,6,7,8,12)){
        if($i -le 5){$bad=Get-ProbeFixtureArchive $required $i}
        elseif($i -eq 6){$bad=[byte[]]$good.Clone();$bad[0]=0}
        elseif($i -eq 7){$bad=[byte[]]$good.Clone();$bad[8+58]=0}
        elseif($i -eq 8){$bad=[byte[]]::new($good.Length-1);[Array]::Copy($good,0,$bad,0,$bad.Length)}
        else{$bad=Get-ProbeFixtureArchive $required 12}
        $failed=$false
        try{[void](Read-ProbeArchive $bad $required)}
        catch [InvalidOperationException]{
            Assert-ProbePredicate ($null -ne $script:result.predicate) 'typed authored archive grammar refusal'
            $failed=$true
        }
        Assert-ProbePredicate $failed 'authored malformed short import refused'
        $refused++;$script:result.predicate=$null
    }
    Assert-ProbePredicate ($refused -eq 9) 'complete authored archive grammar control census'
    return ,([ordered]@{positive=4;negative=$refused;linkSelection='UNASSESSED'})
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
    Copy-ProbeFixtureU32 $b ($export+20) 10
    Copy-ProbeFixtureU32 $b ($export+24) 10
    Copy-ProbeFixtureU32 $b ($export+28) 4160
    Copy-ProbeFixtureU32 $b ($export+32) 4224
    Copy-ProbeFixtureU32 $b ($export+36) 4288
    Copy-ProbeFixtureText $b 768 'Cabinet.dll'
    for($i=0;$i -lt $required.Count;$i++){
        Copy-ProbeFixtureU32 $b (576+4*$i) (5376+4*$i)
        Copy-ProbeFixtureU32 $b (640+4*$i) (4384+32*$i)
        Copy-ProbeFixtureU16 $b (704+2*$i) $i
        Copy-ProbeFixtureText $b (800+32*$i) $required[$i]
    }
    return ,$b
}
function Test-ProbeExport([string[]]$required){
    $good=Get-ProbeFixturePE $required;$positive=Read-ProbeCabinetExport $good $required
    Assert-ProbePredicate ($positive.required.Count -eq 10 -and $positive.functionCount -eq 10 -and
        $positive.namedCount -eq 10 -and $positive.required[0].ordinal -eq 1 -and
        $positive.required[0].kind -ceq 'DIRECT_EXECUTABLE') 'authored exact direct PE export positive'
    $forward=[byte[]]$good.Clone();Copy-ProbeFixtureU32 $forward 576 4784;Copy-ProbeFixtureText $forward 1200 'Other.Example'
    $observed=Read-ProbeCabinetExport $forward $required
    Assert-ProbePredicate ($observed.required[0].kind -ceq 'FORWARDER' -and
        $observed.required[0].forwarder -ceq 'Other.Example') 'authored finite nominal PE forwarder positive'
    $refused=0
    for($i=0;$i -lt 6;$i++){
        $bad=[byte[]]$good.Clone()
        if($i -eq 0){Copy-ProbeFixtureU16 $bad 704 10}
        elseif($i -eq 1){Copy-ProbeFixtureU32 $bad 640 4416}
        elseif($i -eq 2){$bad[800]=88}
        elseif($i -eq 3){Copy-ProbeFixtureU32 $bad 428 0}
        elseif($i -eq 4){Copy-ProbeFixtureU32 $bad 544 4160}
        else {Copy-ProbeFixtureU32 $bad 576 4784;Copy-ProbeFixtureText $bad 1200 'not-forwarder'}
        $failed=$false
        try{[void](Read-ProbeCabinetExport $bad $required)}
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

function Test-ProbeOrdinalCensus([string[]]$required){
    $exports=Read-ProbeCabinetExport (Get-ProbeFixturePE $required) $required
    foreach($variant in @(13,14,1,5,0)){
        $archive=Read-ProbeArchive (Get-ProbeFixtureArchive $required $variant) $required -CensusOnly
        $join=Get-ProbeOrdinalCensus $archive $exports $required
        Assert-ProbePredicate ($join.slots.Count -eq 10 -and $join.originalAdmission -ceq 'NOT_PERFORMED' -and
            $join.linkSelection -ceq 'UNASSESSED' -and $join.loader -ceq 'UNASSESSED') 'authored diagnostic only ten slots'
        $first=$join.slots[0];$second=$join.slots[1]
        if($variant -cin @(13,14)){
            Assert-ProbePredicate ($first.memberCount -eq 1 -and $first.exportOrdinal -eq 1 -and
                $first.members[0].nameType -eq 0 -and $first.members[0].hintOrOrdinal -eq ($variant-12) -and
                $first.members[0].ordinalMatchesExactNamedExport -eq ($variant -eq 13) -and
                !$first.members[0].originalNamedPredicateLocal) 'authored exact ordinal match or contradiction diagnostic'
        }elseif($variant -eq 1){
            Assert-ProbePredicate ($first.memberCount -eq 0 -and $archive.requiredRows.Count -eq 9) 'authored missing diagnostic slot'
        }elseif($variant -eq 5){
            Assert-ProbePredicate ($first.memberCount -eq 0 -and $second.memberCount -eq 2 -and
                $second.members[0].uniqueRawSource -and !$second.members[1].uniqueRawSource) 'authored duplicate diagnostic slot'
        }else{
            Assert-ProbePredicate ($first.memberCount -eq 1 -and $first.members[0].originalNamedPredicateLocal -and
                $null -eq $first.members[0].ordinalMatchesExactNamedExport) 'authored original named observation only'
        }
    }
    $bad=Get-ProbeFixtureArchive $required 0;$bad[0]=0;$refused=$false
    try{[void](Read-ProbeArchive $bad $required -CensusOnly)}
    catch [InvalidOperationException]{
        Assert-ProbePredicate ($script:result.predicate -ceq 'exact ordinary COFF archive magic') 'authored diagnostic structural refusal'
        $refused=$true
    }
    Assert-ProbePredicate $refused 'authored malformed diagnostic archive refused'
    $script:result.predicate=$null
    return ,([ordered]@{observations=5;structuralRefusals=1;originalAdmission='NOT_PERFORMED'})
}

# Separate explicit nominal ordinal admission, not a linker or loader test.
function Test-ProbeOrdinalAdmission([string[]]$required){
    $base=Get-ProbeFixturePE $required
    $exports=Read-ProbeCabinetExport $base $required
    $accepted=Read-ProbeArchive (Get-ProbeFixtureArchive $required 15) $required -OrdinalExports $exports
    Assert-ProbePredicate ($accepted.required.Count -eq 10 -and $accepted.members -eq 12 -and
        $accepted.shortImports -eq 10 -and $accepted.linkSelection -ceq 'UNASSESSED') 'authored exact ordinal-only required member positive'
    for($i=0;$i -lt 10;$i++){
        $member=$accepted.required[$i]
        Assert-ProbePredicate ($member.name -ceq $required[$i] -and $member.importType -eq 0 -and $member.nameType -eq 0 -and
            $member.importOrdinal -eq ($i+1) -and $member.namedExportOrdinal -eq ($i+1) -and
            $member.binding -ceq 'ORDINAL_EXACT_NAMED_EXPORT' -and $null -eq $member.effectiveName) 'authored exact ordinal-only binding row'
    }
    $refused=0
    foreach($variant in @(16,17,18,19,20,21,22,23,24)){
        $archive=Get-ProbeFixtureArchive $required 15;$selected=$exports
        if($variant -le 22){$archive=Get-ProbeFixtureArchive $required $variant}
        elseif($variant -eq 23){
            $forward=[byte[]]$base.Clone();Copy-ProbeFixtureU32 $forward 576 4784;Copy-ProbeFixtureText $forward 1200 'Other.Example'
            $selected=Read-ProbeCabinetExport $forward $required
        }else{
            $alias=[byte[]]$base.Clone();Copy-ProbeFixtureU16 $alias 706 0
            $selected=Read-ProbeCabinetExport $alias $required
        }
        $failed=$false
        try{[void](Read-ProbeArchive $archive $required -OrdinalExports $selected)}
        catch [InvalidOperationException]{
            Assert-ProbePredicate ($null -ne $script:result.predicate) 'typed authored ordinal admission refusal'
            $failed=$true
        }
        Assert-ProbePredicate $failed 'authored malformed ordinal join refused'
        $refused++;$script:result.predicate=$null
    }
    Assert-ProbePredicate ($refused -eq 9) 'complete authored ordinal admission refusals'
    return ,([ordered]@{positive=1;negative=$refused;linkSelection='UNASSESSED';loader='UNASSESSED'})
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
$oldModulePath=$env:PSModulePath;$PSModuleAutoLoadingPreference='None';$modulePathChanged=$false
$required=[string[]]@('CreateCompressor','SetCompressorInformation','QueryCompressorInformation','Compress','CloseCompressor',
    'CreateDecompressor','SetDecompressorInformation','QueryDecompressorInformation','Decompress','CloseDecompressor')
$result=[ordered]@{schema='FLITZ_ZIP_LZMS_STOCK_CABINET_METADATA_R1';status='HOLD';phase='host';source=$env:GITHUB_SHA;
    image=$env:ImageVersion;predicate=$null;accessRole=$null;deniedAccess=$null;postFailure=$null;
    directories=@();nonEffectiveCreatorOwner=@();nonEffectiveCreatorOwnerRepeated=0;roles=@();
    archiveControls=$null;exportControls=$null;ordinalCensusControls=$null;ordinalAdmissionControls=$null;header=$null;archive=$null;
    archiveRequiredFailure=$null;archiveCensusOnly=$null;ordinalCrosscheck=$null;archiveDiagnosticFailure=$null;cabinet=$null;
    reservedBytes=0;observedBytes=0;compile='NO';link='NO';cabinetLoadByActor='NO';preexistingCabinetModule='UNASSESSED';
    nativeComparator='NO';CMake='NO';dependencyAcquisition='NO';signaturePolicy='ORDINAL_METADATA_ONLY_NO_SIGNATURE';
    artifactUpload='NO';userData='NO';shipping='NO';ESD='UNASSESSED';rights='UNASSESSED';
    completeLoaderGraph='UNASSESSED';SACOn='UNASSESSED'}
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
    $result.phase='authored-inert-format-controls'
    $result.archiveControls=Test-ProbeArchive $required;$result.exportControls=Test-ProbeExport $required
    $result.ordinalCensusControls=Test-ProbeOrdinalCensus $required
    $result.ordinalAdmissionControls=Test-ProbeOrdinalAdmission $required
    $result.phase='exact-current-stock-directory-metadata'
    $directorySpecs=@(
        @('sdk-um','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('sdk-um-lib','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('system32','C:\Windows\System32','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464','76df4d7bffd291b13d653fdda9ec51e51b101b1e2964d023f2f2ce023557724b'),
        @('stock-powershell-root','C:\Program Files\PowerShell\7','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767'),
        @('stock-security-module-root','C:\Program Files\PowerShell\7\Modules\Microsoft.PowerShell.Security','S-1-5-18','52b8277d44877e0515f42a033473ef75491917bc9ea53704ba16698e06a33767')
    )
    foreach($spec in $directorySpecs){Get-ProbeDirectory $spec[0] $spec[1] $spec[2] $spec[3]}
    Assert-ProbePredicate ($rootRows.Count -eq 5) 'complete exact five prior observed current roots'
    $result.phase='exact-current-stock-engine'
    $engineSpecs=@(
        @('engine/pwsh.exe','C:\Program Files\PowerShell\7\pwsh.exe',301344,'d654a4b483453f5dde56c8529100387e3996023dce1c4b414156fdc0cc44b734','7.6.11.500','S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/System.Management.Automation.dll','C:\Program Files\PowerShell\7\System.Management.Automation.dll',19674936,'f650c1e47a91991bb2abea37f1cbd3bc73c17d28c096d91f25896f37e0c34fcf','7.6.11.500','S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/Modules/Microsoft.PowerShell.Security/Microsoft.PowerShell.Security.psd1','C:\Program Files\PowerShell\7\Modules\Microsoft.PowerShell.Security\Microsoft.PowerShell.Security.psd1',15415,'fcf6ceab40a322289e03dbbf5ec67b66f0d1e28b3fa36c17d24aba58cf0fb1e0','','S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/Microsoft.PowerShell.Security.dll','C:\Program Files\PowerShell\7\Microsoft.PowerShell.Security.dll',345888,'d74f408d35e40acbecdd44901ec9cf203ad7ecfc8bf11d4fbf8918a7f08f1651','7.6.11.500','S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e'),
        @('engine/Modules/Microsoft.PowerShell.Security/Security.types.ps1xml','C:\Program Files\PowerShell\7\Modules\Microsoft.PowerShell.Security\Security.types.ps1xml',20149,'0f6fbb5936c00f2dd5a572158c8bc6984037ad0b88d11a342dbf9156e7c0f871','','S-1-5-18','240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e')
    )
    foreach($spec in $engineSpecs){[void](Open-ProbeRole $spec[1] $spec[0] $spec[2] $spec[3] $spec[4] 32MB $spec[5] $spec[6])}
    Assert-ProbePredicate ($stock.Count -eq 5 -and $stockBytes -eq 20357732 -and $reservedBytes -eq $stockBytes) 'exact prior five role aggregate'
    Assert-ProbePredicate ($ExecutionContext.SessionState.LanguageMode.ToString() -ceq 'FullLanguage' -and
        [string]::Equals($PSHOME,$psRoot,[StringComparison]::OrdinalIgnoreCase)) 'exact ordinary stock PowerShell home'
    $proc=[Diagnostics.Process]::GetCurrentProcess()
    try{Assert-ProbePredicate ($proc.Id -eq $PID -and
        [string]::Equals($proc.MainModule.FileName,[IO.Path]::Combine($psRoot,'pwsh.exe'),[StringComparison]::OrdinalIgnoreCase)) 'exact loaded stock engine'}
    finally{$proc.Dispose()}
    Assert-ProbePredicate ([string]::Equals([System.Management.Automation.Language.Parser].Assembly.Location,
        [IO.Path]::Combine($psRoot,'System.Management.Automation.dll'),[StringComparison]::OrdinalIgnoreCase)) 'exact loaded stock SMA'
    $result.phase='fixed-current-Cabinet-role-metadata'
    $sdkOwner='S-1-5-18';$systemOwner='S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'
    $header=Open-ProbeRole 'C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\compressapi.h' 'sdk-um/compressapi.h' 0 '' '' 64KB $sdkOwner ''
    $library=Open-ProbeRole 'C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\Cabinet.lib' 'sdk-um-lib/Cabinet.lib' 0 '' '' 4MB $sdkOwner ''
    $cabinet=Open-ProbeRole 'C:\Windows\System32\Cabinet.dll' 'system32/Cabinet.dll' 0 '' '*' 8MB $systemOwner ''
    Assert-ProbePredicate ($stock.Count -eq 8 -and $stockRows.Count -eq 8 -and $stockBytes -eq
        (20357732L+$header.row.bytes+$library.row.bytes+$cabinet.row.bytes) -and $stockBytes -eq $reservedBytes) 'exact complete closed role aggregate'
    $result.phase='exact-held-Cabinet-header'
    $headerBody=Read-ProbeBody $header 64KB;$headerText=[Text.UTF8Encoding]::new($false,$true).GetString($headerBody)
    Assert-ProbePredicate (!$headerText.Contains([char]0)) 'ordinary bounded SDK header text'
    $headerNames=[Collections.Generic.List[object]]::new()
    foreach($api in $required){
        $count=[regex]::Matches($headerText,('(?<![A-Za-z0-9_])'+[regex]::Escape($api)+'\s*\(')).Count
        Assert-ProbePredicate ($count -eq 1) 'exact fixed SDK header API-name occurrence'
        $headerNames.Add([ordered]@{name=$api;count=$count})
    }
    $result.header=[ordered]@{role=$header.row.role;apiNameOccurrence=$headerNames.ToArray();declarationEquivalence='UNASSESSED'}
    $result.phase='exact-prior-held-Cabinet-diagnostic-inputs'
    Assert-ProbePredicate ($header.row.bytes -eq 4452 -and $header.row.sha256 -ceq 'b5790ca2284379703b731cdf5e2aff65a91329e3b0d6e98925f9239c26ab225c' -and
        $library.row.bytes -eq 6736 -and $library.row.sha256 -ceq '1c8e9d609af94ade90cb1e7375c0c3e57a7c49843d7ab96b270781e8ee5632ef' -and
        $cabinet.row.bytes -eq 195072 -and $cabinet.row.sha256 -ceq '796d5ee7c215f4bca2b6f934c93dbda7f1612954ed58664e9e246e0fb2ee3ace') 'exact previous measured held Cabinet inputs'
    # Only the three exact bodies measured by R1d are admitted here. The old
    # diagnostic first strict refusal remains a separate retained actual.
    $libraryBody=Read-ProbeBody $library 4MB
    $result.phase='held-Cabinet-export-ordinal-admission'
    $exports=Read-ProbeCabinetExport (Read-ProbeBody $cabinet 8MB) $required
    $expectedOrdinals=@(30,31,32,33,35,40,41,42,43,45)
    for($slot=0;$slot -lt $required.Count;$slot++){
        Assert-ProbePredicate ($exports.required[$slot].name -ceq $required[$slot] -and
            $exports.required[$slot].kind -ceq 'DIRECT_EXECUTABLE' -and
            $exports.required[$slot].ordinal -eq $expectedOrdinals[$slot]) 'exact prior same-body Cab export ordinal roster'
    }
    $result.phase='held-Cabinet-import-ordinal-admission'
    $archive=Read-ProbeArchive $libraryBody $required -OrdinalExports $exports
    Assert-ProbePredicate ($archive.members -eq 31 -and $archive.linkerMembers -eq 2 -and $archive.longNameTables -eq 0 -and
        $archive.shortImports -eq 26 -and $archive.otherCOFF -eq 3 -and $archive.required.Count -eq 10 -and
        $archive.linkSelection -ceq 'UNASSESSED') 'exact prior same-body Cabinet archive census'
    for($slot=0;$slot -lt $required.Count;$slot++){
        $member=$archive.required[$slot]
        Assert-ProbePredicate ($member.name -ceq $required[$slot] -and $member.importType -eq 0 -and $member.nameType -eq 0 -and
            $member.importOrdinal -eq $expectedOrdinals[$slot] -and $member.namedExportOrdinal -eq $expectedOrdinals[$slot] -and
            $member.binding -ceq 'ORDINAL_EXACT_NAMED_EXPORT' -and $null -eq $member.effectiveName) 'exact prior same-body nominal required ordinal join'
    }
    $result.archive=$archive;$result.cabinet=$exports
    # No signature policy, loader, selected link, compiler, Cabinet API or
    # version-equivalence claim in this fixed exact metadata-only phase.
    $result.phase='complete-nominal-Cabinet-ordinal-metadata'
    $result.status='OBSERVED_CABINET_ORDINAL_NOMINAL_METADATA_ONLY'
}catch{
    $result.status='HOLD';$failure=$_.Exception.GetType().FullName
    $result.failureType=if($failure -cmatch '^[A-Za-z0-9_.+]{1,160}$'){$failure}else{'OTHER'}
    $result.hresult=[int]$_.Exception.HResult
    $id=$_.FullyQualifiedErrorId;$result.errorId=if($id -cmatch '^[A-Za-z0-9_.+,-]{1,160}$'){$id}else{'OTHER'}
    $result.errorLine=$_.InvocationInfo.ScriptLineNumber
}finally{
    if($modulePathChanged){$env:PSModulePath=$oldModulePath}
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
Assert-ProbePredicate ($json.Length -gt 0 -and $json.Length -le 49152) 'bounded typed probe receipt'
'FLITZ_LZMS_STOCK_CABINET_METADATA '+$json
if($result.status -cne 'OBSERVED_CABINET_ORDINAL_NOMINAL_METADATA_ONLY'){throw [InvalidOperationException]::new('fixed staged stock Cabinet metadata HOLD')}
