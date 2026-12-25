Microsoft.PowerShell.Core\Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$InputOwner=$null
$root='C:\Program Files\PowerShell\7'
$sdk='C:\Windows\System32\Dism'
$system='C:\Windows\System32'
$tool=$system+'\dism.exe'
$expected=@{
    'basic.wim'=@{bytes=1715;image='SuperZipBasic';size=17;hash='73dbaeadd71d6a9a498d477fbebf67a503a9a2c71f517c0e6765999d6fbde05c';data='TVNXSU0AAADQAAAAAA0BAIAAAAAAAAAA5+Oz3GRcTXncVR2b5fVPWwEAAQABAAAAlgAAAAAAAAIRAwAAAAAAAJYAAAAAAAAADAMAAAAAAAKnAwAAAAAAAAwDAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAGhlbGxvIHdpbXdpbS1yb290CAAAAAAAAABoAAAAAAAAABAAAAD/////eAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA+G7BcMX93AEZ5MFwxf3cARnkwXDF/dwBAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAiAAAAAAAAAAQAAAA/////5gBAAAAAAAAAAAAAAAAAAAAAAAAAAAAAPhuwXDF/dwBJAvCcMX93AEkC8Jwxf3cAQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAMAAwAbgBlAHMAdABlAGQAAABuAGUAcwB0AGUAZAAAAAAAAAAAAJAAAAAAAAAAIAAAAP////8AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAZ5MFwxf3cARnkwXDF/dwBGeTBcMX93AEPksn1e0DM5o7j2zRWnoI0wJpMGgAAAAAAAAAAAAAAAAAAEAAQAHIAbwBvAHQALgB0AHgAdAAAAHIAbwBvAHQALgB0AHgAdAAAAAAAAAAAAAAAAAAAAAAAkAAAAAAAAAAgAAAA/////wAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACQLwnDF/dwBJAvCcMX93AEkC8Jwxf3cAWPF7kfdbmSAmgRqu7CuWtmsFuh+AAAAAAAAAAAAAAAAAAASABIAaABlAGwAbABvAC4AdAB4AHQAAABoAGUAbABsAG8ALgB0AHgAdAAAAAAAAAAAAAAAAAAwAgAAAAAAAuEAAAAAAAAAMAIAAAAAAAABAAEAAACW+aMpqO4YuJWKzlX/RE3uxBr7zgkAAAAAAAAA0AAAAAAAAAAJAAAAAAAAAAEAAQAAAGPF7kfdbmSAmgRqu7CuWtmsFuh+CAAAAAAAAADZAAAAAAAAAAgAAAAAAAAAAQABAAAAD5LJ9XtAzOaO49s0Vp6CNMCaTBr//jwAVwBJAE0APgA8AEkATQBBAEcARQAgAEkATgBEAEUAWAA9ACIAMQAiAD4APABOAEEATQBFAD4AUwB1AHAAZQByAFoAaQBwAEIAYQBzAGkAYwA8AC8ATgBBAE0ARQA+ADwARABJAFIAQwBPAFUATgBUAD4AMgA8AC8ARABJAFIAQwBPAFUATgBUAD4APABGAEkATABFAEMATwBVAE4AVAA+ADIAPAAvAEYASQBMAEUAQwBPAFUATgBUAD4APABUAE8AVABBAEwAQgBZAFQARQBTAD4AMQA3ADwALwBUAE8AVABBAEwAQgBZAFQARQBTAD4APABIAEEAUgBEAEwASQBOAEsAQgBZAFQARQBTAD4AMAA8AC8ASABBAFIARABMAEkATgBLAEIAWQBUAEUAUwA+ADwAQwBSAEUAQQBUAEkATwBOAFQASQBNAEUAPgA8AEgASQBHAEgAUABBAFIAVAA+ADAAeAAwADEARABDAEYARABDADUAPAAvAEgASQBHAEgAUABBAFIAVAA+ADwATABPAFcAUABBAFIAVAA+ADAAeAA3ADAAQwAzAEEANQBCADMAPAAvAEwATwBXAFAAQQBSAFQAPgA8AC8AQwBSAEUAQQBUAEkATwBOAFQASQBNAEUAPgA8AEwAQQBTAFQATQBPAEQASQBGAEkAQwBBAFQASQBPAE4AVABJAE0ARQA+ADwASABJAEcASABQAEEAUgBUAD4AMAB4ADAAMQBEAEMARgBEAEMANQA8AC8ASABJAEcASABQAEEAUgBUAD4APABMAE8AVwBQAEEAUgBUAD4AMAB4ADcAMABDADMAQQA1AEIAMwA8AC8ATABPAFcAUABBAFIAVAA+ADwALwBMAEEAUwBUAE0ATwBEAEkARgBJAEMAQQBUAEkATwBOAFQASQBNAEUAPgA8AC8ASQBNAEEARwBFAD4APABUAE8AVABBAEwAQgBZAFQARQBTAD4AOQAzADUAPAAvAFQATwBUAEEATABCAFkAVABFAFMAPgA8AC8AVwBJAE0APgA='}
    'writer.wim'=@{bytes=1901;image='Flitz Raw Writer';size=16;hash='c1f42d2fe3b19c40f318bf6c4b283b89adaea7ab02262ee309487bce515a8f13';data='TVNXSU0AAADQAAAAAA0BAIAAAAAAAAAAASNFZ4mrze8QIDBAUGBwgAEAAQABAAAAlgAAAAAAAALDAwAAAAAAAJYAAAAAAAAAFAMAAAAAAAJZBAAAAAAAABQDAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAABAgP/YWxwaGEKCAAAAAAAAABoAAAAAAAAABAAAAD/////eAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAFAwDKv93AEBUDAMq/3cAQJQMAyr/dwBAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAeAAAAAAAAAAQAAAA/////+gBAAAAAAAAAAAAAAAAAAAAAAAAAAAAAApQMAyr/dwBC1AwDKv93AEMUDAMq/3cAQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAoAZQBtAHAAdAB5AAAAAAAAAAAAeAAAAAAAAAAQAAAA//////ABAAAAAAAAAAAAAAAAAAAAAAAAAAAAABRQMAyr/dwBFVAwDKv93AEWUDAMq/3cAQAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAwAbgBlAHMAdABlAGQAAAAAAAAAeAAAAAAAAAAgAAAA/////wAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAADJQMAyr/dwBM1AwDKv93AE0UDAMq/3cAamRRoLy2+vPjBuUx1IMohpdWZKeAAAAAAAAAAAAAAAAAAAAABAAcgBvAG8AdAAuAGIAaQBuAAAAAAAAAAAAAAAAAAAAAAAAAHgAAAAAAAAAIAAAAP////8AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAeUDAMq/3cAR9QMAyr/dwBIFAwDKv93AGpkUaC8tvrz4wblMdSDKIaXVmSngAAAAAAAAAAAAAAAAAAAAAKAGEALgBiAGkAbgAAAAAAAAAAAHgAAAAAAAAAIAAAAP////8AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAoUDAMq/3cASlQMAyr/dwBKlAwDKv93AHQRs2bf/t2YeRJaDMT1B9vwz4xMAAAAAAAAAAAAAAAAAAAAAAKAGIALgB0AHgAdAAAAAAAAAAAAAAAAAAAAAAA6AIAAAAAAALbAAAAAAAAAOgCAAAAAAAAAQABAAAAgoPOjbg+v8lVTVTgp5d65ydtNrYFAAAAAAAAANAAAAAAAAAABQAAAAAAAAABAAIAAACpkUaC8tvrz4wblMdSDKIaXVmSngYAAAAAAAAA1QAAAAAAAAAGAAAAAAAAAAEAAQAAANBGzZt/+3Zh5EloMxPUH2/DPjEw//48AFcASQBNAD4APABJAE0AQQBHAEUAIABJAE4ARABFAFgAPQAiADEAIgA+ADwATgBBAE0ARQA+AEYAbABpAHQAegAgAFIAYQB3ACAAVwByAGkAdABlAHIAPAAvAE4AQQBNAEUAPgA8AEQASQBSAEMATwBVAE4AVAA+ADMAPAAvAEQASQBSAEMATwBVAE4AVAA+ADwARgBJAEwARQBDAE8AVQBOAFQAPgAzADwALwBGAEkATABFAEMATwBVAE4AVAA+ADwAVABPAFQAQQBMAEIAWQBUAEUAUwA+ADEANgA8AC8AVABPAFQAQQBMAEIAWQBUAEUAUwA+ADwASABBAFIARABMAEkATgBLAEIAWQBUAEUAUwA+ADAAPAAvAEgAQQBSAEQATABJAE4ASwBCAFkAVABFAFMAPgA8AEMAUgBFAEEAVABJAE8ATgBUAEkATQBFAD4APABIAEkARwBIAFAAQQBSAFQAPgAwAHgAMAAxAEQAQwBGAEQAQQBCADwALwBIAEkARwBIAFAAQQBSAFQAPgA8AEwATwBXAFAAQQBSAFQAPgAwAHgAMABDADMAMAA1ADAAMAAwADwALwBMAE8AVwBQAEEAUgBUAD4APAAvAEMAUgBFAEEAVABJAE8ATgBUAEkATQBFAD4APABMAEEAUwBUAE0ATwBEAEkARgBJAEMAQQBUAEkATwBOAFQASQBNAEUAPgA8AEgASQBHAEgAUABBAFIAVAA+ADAAeAAwADEARABDAEYARABBAEIAPAAvAEgASQBHAEgAUABBAFIAVAA+ADwATABPAFcAUABBAFIAVAA+ADAAeAAwAEMAMwAwADUAMAAwADIAPAAvAEwATwBXAFAAQQBSAFQAPgA8AC8ATABBAFMAVABNAE8ARABJAEYASQBDAEEAVABJAE8ATgBUAEkATQBFAD4APAAvAEkATQBBAEcARQA+ADwAVABPAFQAQQBMAEIAWQBUAEUAUwA+ADEAMQAxADMAPAAvAFQATwBUAEEATABCAFkAVABFAFMAPgA8AC8AVwBJAE0APgA='}
}
$result=[ordered]@{schema='FLITZ_HOSTED_DISM_WIM_METADATA_R1';status='HOLD';phase='host';predicate=$null;exceptionType=$null;error=$null;host=$null;effectiveAdministrator=$false;tool=$null;dependencies=@();contracts=@();staticScope='DIRECT_AND_RECURSIVE_DISM_NAMED; OS_TRANSITIVE_AND_LOADED_MODULE_SET_UNASSESSED';stage=$null;payload=@();current=$null;commands=@();processGroup='UNASSESSED';engine=@();protectedDirectories=@();directoryDiagnostics=@();aclDiagnostic=$null;nonEffectiveCreatorOwner=$false;nonEffectiveCreatorOwnerOrdinals=@();protectedCommands=@();lookupRestored=$false;metadataOnly=$true;payloadVerified='NO';apply='NO';mount='NO';servicing='NO';providerEffects='ORDINARY_WINDOWS_TRUST_AUTHORIZED';policyChange='NO'}
$held=[Collections.Generic.List[object]]::new()
$privateHeld=[Collections.Generic.List[object]]::new()
$roles=[Collections.Generic.List[object]]::new()
$contracts=[Collections.Generic.SortedSet[string]]::new([StringComparer]::Ordinal)
$seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$commands=[Collections.Generic.List[object]]::new()
$oldModulePath=$env:PSModulePath;$lookupChanged=$false;$getSig=$null
$queue=[Collections.Generic.Queue[object]]::new()
$charge=[int64]0
$engineCharge=[int64]0
$proc=$null
$stageDir=$null
function Need([bool]$ok,[string]$reason){if(!$ok){$script:result.predicate=$reason;throw [InvalidOperationException]::new('fixed admission predicate')}}
function Phase([string]$step){$script:result.phase=$step}
function Hex([byte[]]$body){return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant()}
function Parents([string]$path){
    $d=[IO.DirectoryInfo]::new([IO.Path]::GetDirectoryName($path))
    $count=0
    while($null -ne $d){
        $d.Refresh()
        Need ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'exact non-reparse ancestor'
        $count++
        Need ($count -le 16) 'ancestor bound'
        $d=$d.Parent
    }
    return $count
}
function Stamp([IO.FileInfo]$f){
    $f.Refresh()
    Need ($f.Exists -and (($f.Attributes -band ([IO.FileAttributes]::ReparsePoint -bor [IO.FileAttributes]::Directory)) -eq 0)) 'regular body'
    return ('{0}|{1}|{2}|{3}' -f $f.Length,$f.CreationTimeUtc.Ticks,$f.LastWriteTimeUtc.Ticks,[int]$f.Attributes)
}
function Get-ClosedAclSidClass([string]$sid){
    switch -CaseSensitive ($sid){
        'S-1-3-0' {'creator-owner';break}
        'S-1-3-1' {'creator-group';break}
        'S-1-3-4' {'owner-rights';break}
        'S-1-1-0' {'everyone';break}
        'S-1-5-11' {'authenticated-users';break}
        'S-1-5-32-545' {'builtin-users';break}
        'S-1-5-32-546' {'builtin-guests';break}
        'S-1-15-2-1' {'all-app-packages';break}
        'S-1-15-2-2' {'all-restricted-app-packages';break}
        default {'other';break}
    }
}
function Test-ClosedAclSidClass(){
    $samples=@(
        @('S-1-3-0','creator-owner'),@('S-1-3-1','creator-group'),@('S-1-3-4','owner-rights'),
        @('S-1-1-0','everyone'),@('S-1-5-11','authenticated-users'),
        @('S-1-5-32-545','builtin-users'),@('S-1-5-32-546','builtin-guests'),
        @('S-1-15-2-1','all-app-packages'),@('S-1-15-2-2','all-restricted-app-packages'),
        @('S-1-5-21-1-2-3-4','other')
    )
    foreach($sample in $samples){Assert-ReceiptBound ((Get-ClosedAclSidClass $sample[0]) -ceq $sample[1])}
    return 'FLITZ_STOCK_DISM_ACL_CLASS_CONTROL closed=10 exact=YES admission_change=NO'
}
function Test-ExactCreatorOwnerAcl([int]$ordinal,[string]$path,[bool]$isDirectory,[string]$ruleSid,[long]$rights,[int]$inheritance,[int]$propagation,[bool]$isInherited,[bool]$isAllow,[int]$wrapperCount,[string]$owner,[byte[]]$descriptor){
    # Only the three measured non-effective inheritable templates on their exact
    # attached directories. INHERIT_ONLY_ACE does not govern access to that
    # object; INHERITED_ACE records origin, not effective access.
    if($ordinal -eq 0 -and $path -ceq 'C:\Program Files' -and !$isInherited){
        $expectedFlags=0x0B
    }elseif($isInherited -and (($ordinal -eq 1 -and $path -ceq 'C:\Program Files\PowerShell') -or
        ($ordinal -eq 2 -and $path -ceq 'C:\Program Files\PowerShell\7'))){
        $expectedFlags=0x1B
    }else{
        return $false
    }
    if(!$isDirectory -or $ruleSid -cne 'S-1-3-0' -or $rights -ne 0x10000000L -or
        $inheritance -ne 3 -or $propagation -ne 2 -or !$isAllow -or
        $wrapperCount -ne 1 -or $null -eq $descriptor -or $descriptor.Length -lt 20 -or $descriptor.Length -gt 65536){
        return $false
    }
    try{
        $raw=[Security.AccessControl.RawSecurityDescriptor]::new($descriptor,0)
        if($raw.BinaryLength -ne $descriptor.Length -or $null -eq $raw.Owner -or $raw.Owner.Value -cne $owner -or
            ($raw.ControlFlags -band [Security.AccessControl.ControlFlags]::DiscretionaryAclPresent) -eq 0 -or
            $null -eq $raw.DiscretionaryAcl -or $raw.DiscretionaryAcl.Count -lt 1 -or $raw.DiscretionaryAcl.Count -gt 128){
            return $false
        }
        $count=0
        foreach($ace in $raw.DiscretionaryAcl){
            if($ace -is [Security.AccessControl.KnownAce] -and $ace.SecurityIdentifier.Value -ceq 'S-1-3-0' -and
                ([long]$ace.AccessMask -band 0x500d0156L) -ne 0){
                # Reject any duplicate or conflicting same-SID write-like raw ACE.
                if($ace.GetType() -ne [Security.AccessControl.CommonAce] -or $ace.IsCallback -or
                    $ace.AceType -ne [Security.AccessControl.AceType]::AccessAllowed -or
                    $ace.AceQualifier -ne [Security.AccessControl.AceQualifier]::AccessAllowed -or
                    [int]$ace.AceFlags -ne $expectedFlags -or [long]$ace.AccessMask -ne 0x10000000L){
                    return $false
                }
                $count++
            }
        }
        return ($count -eq 1)
    }catch{return $false}
}
function ConvertTo-CreatorOwnerControlDescriptor([Security.AccessControl.GenericAce[]]$rules,[string]$owner='S-1-5-18',[bool]$includeDacl=$true){
    # Owned in-memory descriptor only; never observes or sets filesystem ACLs.
    $dacl=$null
    if($includeDacl){
        $dacl=[Security.AccessControl.RawAcl]::new([byte]4,$rules.Count)
        for($i=0;$i -lt $rules.Count;$i++){$dacl.InsertAce($i,$rules[$i])}
    }
    $sid=[Security.Principal.SecurityIdentifier]::new($owner)
    $flags=[Security.AccessControl.ControlFlags]::None
    if($includeDacl){$flags=[Security.AccessControl.ControlFlags]::DiscretionaryAclPresent}
    $raw=[Security.AccessControl.RawSecurityDescriptor]::new($flags,$sid,$sid,$null,$dacl)
    $bytes=[byte[]]::new($raw.BinaryLength)
    $raw.GetBinaryForm($bytes,0)
    return ,$bytes
}
function Test-ExactCreatorOwnerControl(){
    $sid=[Security.Principal.SecurityIdentifier]::new('S-1-3-0')
    $allow=[Security.AccessControl.AceQualifier]::AccessAllowed
    $deny=[Security.AccessControl.AceQualifier]::AccessDenied
    $flags=[Security.AccessControl.AceFlags]11
    $good=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000000,$sid,$false,$null)
    $fixed=@{ordinal=0;path='C:\Program Files';isDirectory=$true;ruleSid='S-1-3-0';rights=0x10000000L;
        inheritance=3;propagation=2;isInherited=$false;isAllow=$true;wrapperCount=1;owner='S-1-5-18';
        descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good))}
    Assert-ReceiptBound (Test-ExactCreatorOwnerAcl @fixed)
    $count=0
    foreach($case in @(
        @{k='ordinal';v=1},@{k='path';v='C:\Program Files\PowerShell'},@{k='isDirectory';v=$false},
        @{k='ruleSid';v='S-1-5-21-1-2-3-4'},@{k='rights';v=0x10000002L},
        @{k='inheritance';v=1},@{k='inheritance';v=2},@{k='propagation';v=0},
        @{k='isInherited';v=$true},@{k='isAllow';v=$false},@{k='wrapperCount';v=2},
        @{k='owner';v='S-1-5-32-544'},@{k='descriptor';v=$null},@{k='descriptor';v=[byte[]]::new(19)},
        @{k='descriptor';v=[byte[]]::new(65537)},@{k='descriptor';v=[byte[]]::new(32)}
    )){
        $candidate=$fixed.Clone();$candidate[$case.k]=$case.v
        Assert-ReceiptBound (!(Test-ExactCreatorOwnerAcl @candidate));$count++
    }
    $badFlags=[Security.AccessControl.CommonAce]::new([Security.AccessControl.AceFlags]3,$allow,0x10000000,$sid,$false,$null)
    $inherited=[Security.AccessControl.CommonAce]::new([Security.AccessControl.AceFlags]27,$allow,0x10000000,$sid,$false,$null)
    $wrongMask=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000002,$sid,$false,$null)
    $denied=[Security.AccessControl.CommonAce]::new($flags,$deny,0x10000000,$sid,$false,$null)
    $callback=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000000,$sid,$true,[byte[]]::new(4))
    $object=[Security.AccessControl.ObjectAce]::new($flags,$allow,0x10000000,$sid,
        [Security.AccessControl.ObjectAceFlags]::ObjectAceTypePresent,[Guid]::Empty,[Guid]::Empty,$false,$null)
    $mapped=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000000,[Security.Principal.SecurityIdentifier]::new('S-1-5-21-1-2-3-4'),$false,$null)
    foreach($bad in @($badFlags,$inherited,$wrongMask,$denied,$callback,$object,$mapped)){
        $candidate=$fixed.Clone();$candidate.descriptor=ConvertTo-CreatorOwnerControlDescriptor @($bad)
        Assert-ReceiptBound (!(Test-ExactCreatorOwnerAcl @candidate));$count++
    }
    foreach($row in @(
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good,$good))},
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good,$wrongMask))},
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good) 'S-1-5-32-544')},
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @() 'S-1-5-18' $false)}
    )){
        $candidate=$fixed.Clone();$candidate.descriptor=$row.descriptor
        Assert-ReceiptBound (!(Test-ExactCreatorOwnerAcl @candidate));$count++
    }
    Assert-ReceiptBound ($count -eq 27)
    return 'FLITZ_STOCK_DISM_CREATOR_OWNER_CONTROL positive=1 refusals=27 in_memory=YES no_acl_write=YES'
}
function Test-ExactInheritedCreatorOwnerControl(){
    $sid=[Security.Principal.SecurityIdentifier]::new('S-1-3-0')
    $allow=[Security.AccessControl.AceQualifier]::AccessAllowed
    $deny=[Security.AccessControl.AceQualifier]::AccessDenied
    $flags=[Security.AccessControl.AceFlags]27
    $good=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000000,$sid,$false,$null)
    foreach($fixedRole in @(
        @{ordinal=1;path='C:\Program Files\PowerShell';otherOrdinal=2;otherPath='C:\Program Files\PowerShell\7'},
        @{ordinal=2;path='C:\Program Files\PowerShell\7';otherOrdinal=1;otherPath='C:\Program Files\PowerShell'}
    )){
    $fixed=@{ordinal=$fixedRole.ordinal;path=$fixedRole.path;isDirectory=$true;ruleSid='S-1-3-0';rights=0x10000000L;
        inheritance=3;propagation=2;isInherited=$true;isAllow=$true;wrapperCount=1;owner='S-1-5-18';
        descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good))}
    Assert-ReceiptBound (Test-ExactCreatorOwnerAcl @fixed)
    $count=0
    foreach($case in @(
        @{k='ordinal';v=0},@{k='ordinal';v=$fixedRole.otherOrdinal},@{k='path';v='C:\Program Files'},
        @{k='path';v=$fixedRole.otherPath},@{k='isDirectory';v=$false},
        @{k='ruleSid';v='S-1-5-21-1-2-3-4'},@{k='rights';v=0x10000002L},
        @{k='inheritance';v=1},@{k='inheritance';v=2},@{k='propagation';v=0},
        @{k='isInherited';v=$false},@{k='isAllow';v=$false},@{k='wrapperCount';v=2},
        @{k='owner';v='S-1-5-32-544'},@{k='descriptor';v=$null}
    )){
        $candidate=$fixed.Clone();$candidate[$case.k]=$case.v
        Assert-ReceiptBound (!(Test-ExactCreatorOwnerAcl @candidate));$count++
    }
    $explicit=[Security.AccessControl.CommonAce]::new([Security.AccessControl.AceFlags]11,$allow,0x10000000,$sid,$false,$null)
    $effective=[Security.AccessControl.CommonAce]::new([Security.AccessControl.AceFlags]19,$allow,0x10000000,$sid,$false,$null)
    $wrongMask=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000002,$sid,$false,$null)
    $denied=[Security.AccessControl.CommonAce]::new($flags,$deny,0x10000000,$sid,$false,$null)
    $callback=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000000,$sid,$true,[byte[]]::new(4))
    $object=[Security.AccessControl.ObjectAce]::new($flags,$allow,0x10000000,$sid,
        [Security.AccessControl.ObjectAceFlags]::ObjectAceTypePresent,[Guid]::Empty,[Guid]::Empty,$false,$null)
    $mapped=[Security.AccessControl.CommonAce]::new($flags,$allow,0x10000000,[Security.Principal.SecurityIdentifier]::new('S-1-5-21-1-2-3-4'),$false,$null)
    foreach($bad in @($explicit,$effective,$wrongMask,$denied,$callback,$object,$mapped)){
        $candidate=$fixed.Clone();$candidate.descriptor=ConvertTo-CreatorOwnerControlDescriptor @($bad)
        Assert-ReceiptBound (!(Test-ExactCreatorOwnerAcl @candidate));$count++
    }
    foreach($row in @(
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good,$good))},
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good,$effective))},
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @($good) 'S-1-5-32-544')},
        @{descriptor=(ConvertTo-CreatorOwnerControlDescriptor @() 'S-1-5-18' $false)}
    )){
        $candidate=$fixed.Clone();$candidate.descriptor=$row.descriptor
        Assert-ReceiptBound (!(Test-ExactCreatorOwnerAcl @candidate));$count++
    }
    Assert-ReceiptBound ($count -eq 26)
    }
    return 'FLITZ_STOCK_DISM_INHERITED_CREATOR_OWNER_CONTROL positive=2 refusals=52 in_memory=YES no_acl_write=YES'
}
function Get-RoleAclStamp($f,[bool]$engine=$false,[int]$directoryOrdinal=-1){
    $acl=[IO.FileSystemAclExtensions]::GetAccessControl($f)
    $owner=$acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    $sections=[Security.AccessControl.AccessControlSections]::Owner -bor [Security.AccessControl.AccessControlSections]::Group -bor [Security.AccessControl.AccessControlSections]::Access
    $sddl=$acl.GetSecurityDescriptorSddlForm($sections)
    Need ($sddl.Length -gt 0 -and $sddl.Length -le 16384) 'bounded ACL'
    $ti='S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'
    $owners=@('S-1-5-18',$ti)
    if($engine){$owners+=@('S-1-5-32-544')}
    Need ($owner -cin $owners) 'protected role owner'
    $rules=$acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier])
    Need ($rules.Count -gt 0 -and $rules.Count -le 128) 'bounded role ACL'
    $creatorWriteCount=0
    foreach($rule in $rules){
        if($rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and
            $rule.IdentityReference.Value -ceq 'S-1-3-0' -and ([long]$rule.FileSystemRights -band 0x500d0156L) -ne 0){
            $creatorWriteCount++
        }
    }
    foreach($rule in $rules){
        if($rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and $rule.IdentityReference.Value -cnotin @('S-1-5-18','S-1-5-32-544',$ti)){
            $masked=[long]$rule.FileSystemRights -band 0x500d0156L
            if($masked -ne 0 -and $f -is [IO.DirectoryInfo] -and $rule.IdentityReference.Value -ceq 'S-1-3-0' -and
                (($directoryOrdinal -eq 0 -and $f.FullName -ceq 'C:\Program Files') -or
                 ($directoryOrdinal -eq 1 -and $f.FullName -ceq 'C:\Program Files\PowerShell') -or
                 ($directoryOrdinal -eq 2 -and $f.FullName -ceq 'C:\Program Files\PowerShell\7'))){
                [byte[]]$binary=$acl.GetSecurityDescriptorBinaryForm()
                $candidate=@{
                    ordinal=$directoryOrdinal;path=$f.FullName;isDirectory=$true;ruleSid=$rule.IdentityReference.Value
                    rights=([long]$rule.FileSystemRights -band 4294967295L);inheritance=[int]$rule.InheritanceFlags
                    propagation=[int]$rule.PropagationFlags;isInherited=[bool]$rule.IsInherited;isAllow=$true
                    wrapperCount=$creatorWriteCount;owner=$owner;descriptor=$binary
                }
                if(Test-ExactCreatorOwnerAcl @candidate){
                    $script:result.nonEffectiveCreatorOwner=$true
                    if($directoryOrdinal -cnotin $script:result.nonEffectiveCreatorOwnerOrdinals){
                        $script:result.nonEffectiveCreatorOwnerOrdinals+=@($directoryOrdinal)
                    }
                    continue
                }
            }
            if($masked -ne 0 -and $directoryOrdinal -ge 0 -and $directoryOrdinal -lt 7 -and $null -eq $script:result.aclDiagnostic){
                # Report only a fixed directory ordinal and a closed SID class;
                # Every write-like ACE except the three exact corroborated directory templates is refused below.
                $script:result.aclDiagnostic=[ordered]@{
                    directoryOrdinal=$directoryOrdinal
                    sidClass=(Get-ClosedAclSidClass $rule.IdentityReference.Value)
                    rightsMask=([long]$rule.FileSystemRights -band 4294967295L)
                    writeLikeMask=$masked
                    inheritanceMask=[int]$rule.InheritanceFlags
                    propagationMask=[int]$rule.PropagationFlags
                    isInherited=[bool]$rule.IsInherited
                }
            }
            Need (([long]$rule.FileSystemRights -band 0x500d0156L) -eq 0) 'no untrusted write-like allow ACE'
        }
    }
    return ,([ordered]@{owner=$owner;sddlSha256=(Hex ([Text.Encoding]::UTF8.GetBytes($sddl)))})
}
function Get-FixedProtectedDirectoryPath(){
    return ,@('C:\Program Files','C:\Program Files\PowerShell',$root,($root+'\Modules'),($root+'\Modules\Microsoft.PowerShell.Security'),$system,$sdk)
}
function Get-ClosedProtectedDirectoryFailure([string]$predicate){
    if($predicate -cin @('exact non-reparse ancestor','ancestor bound','exact protected directory','bounded ACL',
        'protected role owner','bounded role ACL','no untrusted write-like allow ACE')){
        return $predicate
    }
    return 'directory-observation-exception'
}
function Test-ClosedProtectedDirectoryFailure(){
    foreach($known in @('exact non-reparse ancestor','ancestor bound','exact protected directory','bounded ACL',
        'protected role owner','bounded role ACL','no untrusted write-like allow ACE')){
        Assert-ReceiptBound ((Get-ClosedProtectedDirectoryFailure $known) -ceq $known)
    }
    Assert-ReceiptBound ((Get-ClosedProtectedDirectoryFailure '') -ceq 'directory-observation-exception')
    Assert-ReceiptBound ((Get-ClosedProtectedDirectoryFailure 'private authored diagnostic') -ceq 'directory-observation-exception')
    return 'FLITZ_STOCK_DISM_DIRECTORY_DIAGNOSTIC_CONTROL closed=7 other=2 raw_paths=NO'
}
function Get-ProtectedDirectoryDiagnosticSet(){
    # Fixed read-only diagnostics are not admission receipts. The actual
    # protected directory set is independently admitted below.
    $paths=Get-FixedProtectedDirectoryPath
    Need ($paths.Count -eq 7) 'exact protected directory roster'
    $rows=[Collections.Generic.List[object]]::new()
    $savedPredicate=$script:result.predicate
    $savedDiagnostic=$script:result.aclDiagnostic
    $savedTemplate=$script:result.nonEffectiveCreatorOwner
    $savedOrdinals=$script:result.nonEffectiveCreatorOwnerOrdinals
    for($i=0;$i -lt $paths.Count;$i++){
        $path=$paths[$i]
        $script:result.predicate=$null
        $script:result.aclDiagnostic=$null
        $script:result.nonEffectiveCreatorOwner=$false
        $script:result.nonEffectiveCreatorOwnerOrdinals=@()
        $row=[ordered]@{ordinal=$i;state='HOLD';predicate=$null;acl=$null;recognizedTemplate=$false}
        try{
            [void](Parents ([IO.Path]::Combine($path,'fixed-boundary')))
            $d=[IO.DirectoryInfo]::new($path)
            Need ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'exact protected directory'
            [void](Get-RoleAclStamp $d ($path.StartsWith('C:\Program Files',[StringComparison]::OrdinalIgnoreCase)) $i)
            $row.state='PASS'
        }catch{
            $row.predicate=Get-ClosedProtectedDirectoryFailure $script:result.predicate
        }finally{
            $row.acl=$script:result.aclDiagnostic
            $row.recognizedTemplate=$script:result.nonEffectiveCreatorOwner
            $script:result.predicate=$savedPredicate
            $script:result.aclDiagnostic=$savedDiagnostic
            $script:result.nonEffectiveCreatorOwner=$savedTemplate
            $script:result.nonEffectiveCreatorOwnerOrdinals=$savedOrdinals
        }
        $rows.Add($row)
    }
    return ,@($rows.ToArray())
}
function Get-ProtectedDirectorySet(){
    $rows=[Collections.Generic.List[object]]::new()
    foreach($path in (Get-FixedProtectedDirectoryPath)){
        [void](Parents ([IO.Path]::Combine($path,'fixed-boundary')))
        $d=[IO.DirectoryInfo]::new($path)
        Need ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'exact protected directory'
        $acl=Get-RoleAclStamp $d ($path.StartsWith('C:\Program Files',[StringComparison]::OrdinalIgnoreCase)) $rows.Count
        $rows.Add([ordered]@{path=$path;creationUtcTicks=$d.CreationTimeUtc.Ticks.ToString([Globalization.CultureInfo]::InvariantCulture);owner=$acl.owner;aclSha256=$acl.sddlSha256})
    }
    return ,@($rows.ToArray())
}
function Assert-ProtectedDirectorySet(){
    $current=Get-ProtectedDirectorySet
    $prior=$script:result.protectedDirectories
    Need ($current.Count -eq $prior.Count) 'exact repeated protected directory count'
    for($i=0;$i -lt $prior.Count;$i++){
        foreach($key in @('path','creationUtcTicks','owner','aclSha256')){
            Need ($current[$i][$key] -ceq $prior[$i][$key]) 'exact repeated protected directory metadata'
        }
    }
}
function Read-Held([IO.FileStream]$stream,[int64]$n){
    Need ($n -gt 0 -and $n -le 64MB -and $stream.Length -eq $n) 'held extent'
    $body=[byte[]]::new([int]$n);$stream.Position=0
    $stream.ReadExactly($body,0,$body.Length)
    Need ($stream.Length -eq $n -and $stream.ReadByte() -eq -1) 'exact EOF'
    return ,$body
}
function Assert-RepeatedRole($r){
    $f=[IO.FileInfo]::new($r.record.path)
    Need ((Stamp $f) -ceq $r.record.stamp -and (Parents $r.record.path) -eq $r.record.ancestors) 'protected role repeated path'
    $acl=Get-RoleAclStamp $f ($r.record.path.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase))
    Need ($acl.owner -ceq $r.record.owner -and $acl.sddlSha256 -ceq $r.record.aclSha256) 'protected role repeated ACL metadata'
    Need ((Hex (Read-Held $r.stream $r.record.bytes)) -ceq $r.record.sha256) 'protected role repeated held content'
}
function U16([byte[]]$b,[long]$p){Need ($p -ge 0 -and $p -le $b.Length-2) 'PE16';return [BitConverter]::ToUInt16($b,[int]$p)}
function U32([byte[]]$b,[long]$p){Need ($p -ge 0 -and $p -le $b.Length-4) 'PE32';return [BitConverter]::ToUInt32($b,[int]$p)}
function Offset([byte[]]$b,$sections,[long]$rva,[long]$count){
    Need ($rva -ge 0 -and $count -gt 0) 'PE range'
    $sectionMatches=@()
    foreach($s in $sections){
        if($rva -ge $s.virtual -and $rva-$s.virtual -lt $s.rawsize -and $count -le $s.rawsize-($rva-$s.virtual)){
            $sectionMatches+=@([long]$s.raw+($rva-$s.virtual))
        }
    }
    Need ($sectionMatches.Count -eq 1 -and $sectionMatches[0] -ge 0 -and $sectionMatches[0] -le $b.Length-$count) 'unique file-backed PE RVA'
    return [long]$sectionMatches[0]
}
function Get-ImportDllName([byte[]]$b,$sections,[long]$rva){
    $start=Offset $b $sections $rva 1
    $end=$start
    while($end-$start -lt 128){
        $off=Offset $b $sections ($rva+$end-$start) 1
        Need ($off -eq $end) 'contiguous PE string'
        if($b[$end] -eq 0){break}
        Need ($b[$end] -ge 0x21 -and $b[$end] -le 0x7e) 'ASCII DLL name'
        $end++
    }
    Need ($end -gt $start -and $end-$start -lt 128 -and $b[$end] -eq 0) 'DLL name terminator'
    $name=[Text.Encoding]::ASCII.GetString($b,[int]$start,[int]($end-$start))
    Need ($name -cmatch '^[A-Za-z0-9._-]{1,120}\.[Dd][Ll][Ll]$' -and !$name.Contains('..')) 'plain DLL basename'
    return $name.ToLowerInvariant()
}
function Imports([byte[]]$b){
    Need ($b.Length -ge 512 -and $b[0] -eq 0x4d -and $b[1] -eq 0x5a) 'PE DOS'
    $pe=[long](U32 $b 60)
    Need ($pe -ge 64 -and $pe -le $b.Length-24 -and (U32 $b $pe) -eq 0x4550 -and (U16 $b ($pe+4)) -eq 0x8664) 'PE AMD64'
    $n=[int](U16 $b ($pe+6));$optSize=[int](U16 $b ($pe+20));$opt=$pe+24
    Need ($n -ge 1 -and $n -le 96 -and $optSize -ge 240 -and $opt+$optSize -le $b.Length -and (U16 $b $opt) -eq 0x20b -and (U32 $b ($opt+108)) -ge 16) 'PE32+ directories'
    $table=$opt+$optSize
    Need ($table+40*$n -le $b.Length) 'PE section table'
    $sections=@()
    for($i=0;$i -lt $n;$i++){
        $p=$table+40*$i
        $va=[long](U32 $b ($p+12));$rawsize=[long](U32 $b ($p+16));$raw=[long](U32 $b ($p+20))
        Need ($rawsize -eq 0 -or ($raw -ge 0 -and $raw -le $b.Length-$rawsize)) 'PE section extent'
        $sections+=@([ordered]@{virtual=$va;rawsize=$rawsize;raw=$raw})
    }
    $names=[Collections.Generic.SortedSet[string]]::new([StringComparer]::Ordinal)
    foreach($index in @(1,13)){
        $rva=[long](U32 $b ($opt+112+8*$index));$nbytes=[long](U32 $b ($opt+116+8*$index))
        if($rva -eq 0 -and $nbytes -eq 0){continue}
        $stride=if($index -eq 1){20}else{32}
        Need ($rva -gt 0 -and $nbytes -ge $stride -and $nbytes -le 65536) 'PE import directory extent'
        $start=Offset $b $sections $rva $nbytes
        $ended=$false
        for($delta=0;$delta+$stride -le $nbytes;$delta+=$stride){
            $p=$start+$delta;$zero=$true
            for($k=0;$k -lt $stride;$k+=4){if((U32 $b ($p+$k)) -ne 0){$zero=$false}}
            if($zero){$ended=$true;break}
            if($index -eq 13){Need ((U32 $b $p) -eq 1) 'delay import RVA profile';$nrva=U32 $b ($p+4)}
            else{$nrva=U32 $b ($p+12)}
            $name=Get-ImportDllName $b $sections $nrva
            [void]$names.Add($name)
            Need ($names.Count -le 128) 'finite import roster'
        }
        Need $ended 'terminated import directory'
    }
    return @($names)
}
function Add-HeldEngineRole([string]$name,[long]$size=0,[string]$sha=''){
    $path=[IO.Path]::Combine($root,$name)
    $anc=Parents $path
    $f=[IO.FileInfo]::new($path);$stamp=Stamp $f
    $acl=Get-RoleAclStamp $f $true
    $n=[long]$f.Length
    Need ($n -gt 0 -and $n -le 64MB -and $n -le 128MB-$script:engineCharge -and ($size -eq 0 -or $n -eq $size)) 'bounded exact engine/module role'
    $script:engineCharge+=$n
    $record=$null
    $stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        $digest=Hex (Read-Held $stream $n)
        Need ($sha -ceq '' -or $digest -ceq $sha) 'exact previously observed host identity'
        $row=[ordered]@{path=$path;bytes=$n;stamp=$stamp;ancestors=$anc;owner=$acl.owner;aclSha256=$acl.sddlSha256;sha256=$digest;signer=$null}
        $record=[pscustomobject]@{stream=$stream;record=$row};$script:held.Add($record)
        Assert-RepeatedRole $record
        $script:result.engine+=@($row)
    }catch{if(!$script:held.Contains($record)){$stream.Dispose()};throw}
}
function CommandIdentity([string]$qualified,[string]$name,[string]$module,[string]$dll){
    $found=@(Microsoft.PowerShell.Core\Get-Command -Name $qualified -ErrorAction Stop)
    Need ($found.Count -eq 1 -and $found[0] -is [System.Management.Automation.CmdletInfo] -and $found[0].Name -ceq $name -and $found[0].ModuleName -ceq $module) 'exact stock CmdletInfo identity'
    $c=$found[0]
    Need ([string]::Equals($c.ImplementingType.Assembly.Location,[IO.Path]::Combine($root,$dll),[StringComparison]::OrdinalIgnoreCase)) 'exact stock implementing assembly'
    $script:commands.Add([ordered]@{name=$name;module=$module;implementation=$dll})
    return $c
}
function Admit([string]$path,[bool]$isTool,[bool]$inspectImports){
    Need ($script:held.Count -lt 64 -and [IO.Path]::GetFullPath($path) -ceq $path) 'finite exact dependency role'
    $anc=Parents $path
    $f=[IO.FileInfo]::new($path);$stamp=Stamp $f;$n=[long]$f.Length
    Need ($n -gt 0 -and $n -le 64MB -and $n -le 256MB-$script:charge) 'dependency byte charge'
    $script:charge+=$n
    $acl=Get-RoleAclStamp $f
    $stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    $row=[ordered]@{path=$path;bytes=$n;stamp=$stamp;ancestors=$anc;owner=$acl.owner;aclSha256=$acl.sddlSha256;sha256=$null;version=$null;signer=$null;imports=@()}
    $record=[pscustomobject]@{stream=$stream;record=$row}
    $script:held.Add($record)
    $body=Read-Held $stream $n
    $row.sha256=Hex $body
    $ver=[Diagnostics.FileVersionInfo]::GetVersionInfo($path)
    $row.version=('{0}.{1}.{2}.{3}' -f $ver.FileMajorPart,$ver.FileMinorPart,$ver.FileBuildPart,$ver.FilePrivatePart)
    if($isTool){
        Need ([string]::Equals($path,$tool,[StringComparison]::OrdinalIgnoreCase) -and $ver.FileMajorPart -eq 10 -and [string]::Equals($ver.OriginalFilename,'dism.exe',[StringComparison]::OrdinalIgnoreCase)) 'exact inbox DISM executable role/version'
    }
    if([string]::Equals($path,$system+'\WIMGAPI.dll',[StringComparison]::OrdinalIgnoreCase)){
        Need ($ver.FileMajorPart -eq 10 -and [string]::Equals($ver.OriginalFilename,'WIMGAPI.dll',[StringComparison]::OrdinalIgnoreCase)) 'exact current inbox WIMGAPI role/version'
    }
    $received=@(& $script:getSig -LiteralPath $path -ErrorAction Stop)
    Need ($received.Count -eq 1 -and $received[0].Status.ToString() -ceq 'Valid' -and $null -ne $received[0].SignerCertificate) 'ordinary signature VALID'
    $cert=$received[0].SignerCertificate
    Need ($cert.Subject.Length -le 512 -and $cert.Issuer.Length -le 512 -and $cert.Subject -match '(?i)(^|,\s*)O=Microsoft Corporation(,|$)' -and $cert.Thumbprint -cmatch '^[0-9A-Fa-f]{40,64}$') 'Microsoft certificate subject metadata'
    $row.signer=[ordered]@{status='Valid';subject=$cert.Subject;issuer=$cert.Issuer;thumbprint=$cert.Thumbprint}
    if($inspectImports){$row.imports=@(Imports $body)}
    Assert-RepeatedRole $record
    if($isTool){$script:result.tool=$row}else{$script:roles.Add($row)}
    return $row
}
function Resolve-ImportSet($row){
    foreach($name in $row.imports){
        if($name -cmatch '^(api-ms-win-|ext-ms-win-)[a-z0-9.-]+\.dll$'){
            [void]$script:contracts.Add($name)
            Need ($script:contracts.Count -le 256) 'finite Windows API contract roster'
            continue
        }
        $candidates=@()
        foreach($parent in @($sdk,$system)){
            $p=[IO.Path]::Combine($parent,$name)
            try{$attributes=[IO.File]::GetAttributes($p)}catch [IO.FileNotFoundException]{continue}
            Need (($attributes -band [IO.FileAttributes]::Directory) -eq 0) 'named DLL candidate is a file'
            $candidates+=@([pscustomobject]@{path=$p;recurse=$parent -ceq $sdk})
        }
        Need ($candidates.Count -ge 1 -and $candidates.Count -le 2) 'no unqualified DLL lookup'
        foreach($c in $candidates){
            if($script:seen.Add($c.path)){$script:queue.Enqueue($c)}
        }
        Need ($script:seen.Count -le 63) 'finite dependency candidates'
    }
}
function Get-PrivateAclStamp($item,[string]$owner,[bool]$rootStage){
    $acl=[IO.FileSystemAclExtensions]::GetAccessControl($item)
    Need ($acl.GetOwner([Security.Principal.SecurityIdentifier]).Value -ceq $owner) 'same private owner'
    if($rootStage){Need $acl.AreAccessRulesProtected 'private stage ACL protected'}
    $rules=$acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier])
    Need ($rules.Count -eq 2) 'private ACL exact rule count'
    $inherit=[Security.AccessControl.InheritanceFlags]::None
    if($item -is [IO.DirectoryInfo]){$inherit=[Security.AccessControl.InheritanceFlags]::ContainerInherit -bor [Security.AccessControl.InheritanceFlags]::ObjectInherit}
    $got=@()
    foreach($r in $rules){
        Need (!$r.IsInherited -and $r.InheritanceFlags -eq $inherit -and $r.PropagationFlags -eq [Security.AccessControl.PropagationFlags]::None) 'private ACL exact rule geometry'
        Need ($r.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and $r.FileSystemRights -eq [Security.AccessControl.FileSystemRights]::FullControl) 'private ACL full only'
        $got+=@($r.IdentityReference.Value)
    }
    Need ($owner -cne 'S-1-5-18' -and $got -contains $owner -and $got -contains 'S-1-5-18') 'private ACL principals'
    $sections=[Security.AccessControl.AccessControlSections]::Owner -bor [Security.AccessControl.AccessControlSections]::Group -bor [Security.AccessControl.AccessControlSections]::Access
    return (Hex ([Text.Encoding]::UTF8.GetBytes($acl.GetSecurityDescriptorSddlForm($sections))))
}
function Open-HeldPrivateRole([string]$p,[long]$n,[string]$sha,[string]$owner){
    $f=[IO.FileInfo]::new($p);$stamp=Stamp $f;[void](Parents $p)
    Need ($f.Length -eq $n) 'private exact extent'
    $acl=Get-PrivateAclStamp $f $owner $true
    $stream=[IO.File]::Open($p,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        $body=Read-Held $stream $n
        Need ((Hex $body) -ceq $sha -and (Stamp $f) -ceq $stamp) 'private exact held body'
        $record=[pscustomobject]@{stream=$stream;path=$p;bytes=$n;sha256=$sha;stamp=$stamp;aclSha256=$acl;owner=$owner}
        $script:privateHeld.Add($record)
        return ,([ordered]@{body=$body;stamp=$stamp;aclSha256=$acl})
    }catch{$stream.Dispose();throw}
}
function Assert-HeldPrivateRole($r){
    $f=[IO.FileInfo]::new($r.path);[void](Parents $r.path)
    Need ((Stamp $f) -ceq $r.stamp -and (Get-PrivateAclStamp $f $r.owner $true) -ceq $r.aclSha256 -and (Hex (Read-Held $r.stream $r.bytes)) -ceq $r.sha256) 'same private held role'
}
function Close-Payload([string]$payload,[string]$owner){
    [void](Parents ([IO.Path]::Combine($payload,'fixed-boundary')))
    $info=[IO.DirectoryInfo]::new($payload)
    Need ($info.Exists -and (($info.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'exact non-reparse payload directory'
    [void](Get-PrivateAclStamp $info $owner $true)
    $rows=@($info.EnumerateFileSystemInfos())
    Need ($rows.Count -eq 2) 'closed exact WIM data directory'
    foreach($row in $rows){
        Need ($row -is [IO.FileInfo] -and $row.Name -cin @('basic.wim','writer.wim') -and (($row.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0)) 'exact non-reparse WIM data role'
    }
}

function Write-PrivateFile([string]$path,[byte[]]$body){
    [void](Parents $path)
    Need (![IO.File]::Exists($path) -and ![IO.Directory]::Exists($path)) 'absent private file'
    $file=[IO.FileInfo]::new($path)
    $sid=[Security.Principal.SecurityIdentifier]::new($InputOwner)
    $security=[Security.AccessControl.FileSecurity]::new()
    $security.SetOwner($sid);$security.SetAccessRuleProtection($true,$false)
    foreach($principal in @($sid,[Security.Principal.SecurityIdentifier]::new('S-1-5-18'))){
        $security.AddAccessRule([Security.AccessControl.FileSystemAccessRule]::new($principal,[Security.AccessControl.FileSystemRights]::FullControl,[Security.AccessControl.AccessControlType]::Allow))
    }
    $stream=[IO.FileSystemAclExtensions]::Create($file,[IO.FileMode]::CreateNew,[Security.AccessControl.FileSystemRights]::FullControl,[IO.FileShare]::Read,4096,[IO.FileOptions]::None,$security)
    try{
        $stream.Write($body,0,$body.Length);$stream.Flush()
        if($body.Length -eq 0){Need ($stream.Length -eq 0 -and $stream.ReadByte() -eq -1) 'exact empty private stream'}
        else{Need ((Hex (Read-Held $stream $body.Length)) -ceq (Hex $body)) 'same private write readback'}
        [void](Stamp $file);[void](Get-PrivateAclStamp $file $InputOwner $true)
    }finally{$stream.Dispose()}
}
function New-PrivateDirectory {
    [CmdletBinding(SupportsShouldProcess=$true,ConfirmImpact='Low')]
    param([string]$path)
    [void](Parents $path)
    Need (![IO.Directory]::Exists($path) -and ![IO.File]::Exists($path)) 'absent private directory'
    Need ($PSCmdlet.ShouldProcess('owned private synthetic directory','Create')) 'private directory creation not confirmed'
    $sid=[Security.Principal.SecurityIdentifier]::new($InputOwner)
    $security=[Security.AccessControl.DirectorySecurity]::new()
    $security.SetOwner($sid);$security.SetAccessRuleProtection($true,$false)
    $inherit=[Security.AccessControl.InheritanceFlags]::ContainerInherit -bor [Security.AccessControl.InheritanceFlags]::ObjectInherit
    foreach($principal in @($sid,[Security.Principal.SecurityIdentifier]::new('S-1-5-18'))){
        $security.AddAccessRule([Security.AccessControl.FileSystemAccessRule]::new($principal,[Security.AccessControl.FileSystemRights]::FullControl,$inherit,[Security.AccessControl.PropagationFlags]::None,[Security.AccessControl.AccessControlType]::Allow))
    }
    $d=[IO.FileSystemAclExtensions]::CreateDirectory($security,$path)
    Need ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) -and @($d.EnumerateFileSystemInfos()).Count -eq 0) 'fresh empty non-reparse private directory'
    [void](Get-PrivateAclStamp $d $InputOwner $true)
}
function Initialize-CaptureState($base){
    $buffer=[byte[]]::new(4096);$memory=[IO.MemoryStream]::new()
    return [pscustomobject]@{base=$base;buffer=$buffer;memory=$memory;pending=$base.ReadAsync($buffer,0,$buffer.Length);eof=$false}
}
function Read-CaptureChunk($state){
    if($state.eof -or !$state.pending.IsCompleted){return}
    $n=$state.pending.GetAwaiter().GetResult()
    if($n -eq 0){$state.eof=$true;return}
    Need ($n -gt 0 -and $n -le $state.buffer.Length -and $n -le 32768-$state.memory.Length) 'native capture bound'
    $state.memory.Write($state.buffer,0,$n)
    $state.pending=$state.base.ReadAsync($state.buffer,0,$state.buffer.Length)
}
# Own finite receipt shape. Never reflect on the ETS adapter or serialize an
# arbitrary object graph. The original source result remains the sole receipt.
function Assert-ReceiptBound([bool]$ok){
    if(!$ok){throw [InvalidOperationException]::new('fixed primitive receipt bound')}
}
function Write-ReceiptValue([System.Text.Json.Utf8JsonWriter]$Writer,[object]$Value,[int]$Depth,[hashtable]$Budget){
    Assert-ReceiptBound ($Depth -ge 0 -and $Depth -le 12 -and $Budget.nodes -lt 8192)
    $Budget.nodes++
    if($null -eq $Value){
        $Writer.WriteNullValue()
    }else{
        $base=$Value.PSObject.BaseObject
        Assert-ReceiptBound ($null -ne $base)
        $kind=$base.GetType()
        if($kind -eq [string]){
            Assert-ReceiptBound ($base.Length -le 4096)
            $Writer.WriteStringValue([string]$base)
        }elseif($kind -eq [bool]){
            $Writer.WriteBooleanValue([bool]$base)
        }elseif($kind -in @([int16],[int32],[int64],[sbyte])){
            $Writer.WriteNumberValue([long]$base)
        }elseif($kind -in @([uint16],[uint32],[uint64],[byte])){
            $Writer.WriteNumberValue([uint64]$base)
        }elseif($kind -eq [Collections.Specialized.OrderedDictionary] -or $kind -eq [Collections.Hashtable]){
            Assert-ReceiptBound ($base.Count -le 64)
            $Writer.WriteStartObject()
            foreach($key in $base.Keys){
                Assert-ReceiptBound ($key -is [string] -and $key -cmatch '^[A-Za-z][A-Za-z0-9_]{0,63}$')
                $Writer.WritePropertyName([string]$key)
                Write-ReceiptValue $Writer ($base[$key]) ($Depth+1) $Budget
            }
            $Writer.WriteEndObject()
        }elseif($kind -eq [object[]] -or $kind -eq [string[]]){
            Assert-ReceiptBound ($base.Length -le 256)
            $Writer.WriteStartArray()
            foreach($element in $base){Write-ReceiptValue $Writer $element ($Depth+1) $Budget}
            $Writer.WriteEndArray()
        }else{throw [InvalidOperationException]::new('fixed primitive receipt type')}
    }
    # The output is bounded before a result is returned. A single bounded
    # scalar write and writer buffering may transiently reserve more storage.
    Assert-ReceiptBound ($Writer.BytesCommitted+$Writer.BytesPending -le 48000)
}
function ConvertTo-PrimitiveReceipt([object]$Record){
    $memory=[IO.MemoryStream]::new()
    $writer=$null
    try{
        $writer=[System.Text.Json.Utf8JsonWriter]::new($memory,[System.Text.Json.JsonWriterOptions]::new())
        $budget=@{nodes=0}
        Write-ReceiptValue $writer $Record 0 $budget
        $writer.Flush()
        Assert-ReceiptBound ($memory.Length -gt 0 -and $memory.Length -le 48000 -and $budget.nodes -le 8192)
        return [Text.UTF8Encoding]::new($false,$true).GetString($memory.ToArray())
    }finally{
        if($null -ne $writer){$writer.Dispose()}
        $memory.Dispose()
    }
}
function Assert-ReceiptRefusal([object]$Record){
    $refused=$false
    try{$null=ConvertTo-PrimitiveReceipt $Record}
    catch{
        $errorText=$_.Exception.Message
        $refused=$errorText -cin @('fixed primitive receipt bound','fixed primitive receipt type')
    }
    Assert-ReceiptBound $refused
}
function Test-PrimitiveReceipt(){
    $wrapped=[System.Management.Automation.PSObject]::AsPSObject('synthetic')
    $record=[ordered]@{wrapped=$wrapped;items=@(([long](-7)),([uint64]16),$true,$null,[ordered]@{quote='a"b'});nested=@{count=2}}
    $raw=ConvertTo-PrimitiveReceipt $record
    $doc=[System.Text.Json.JsonDocument]::Parse([string]$raw,[System.Text.Json.JsonDocumentOptions]::new())
    try{
        $r=$doc.RootElement;$items=$r.GetProperty('items')
        Assert-ReceiptBound ($r.GetProperty('wrapped').GetString() -ceq 'synthetic' -and $items.GetArrayLength() -eq 5)
        Assert-ReceiptBound ($items[0].GetInt64() -eq -7 -and $items[1].GetUInt64() -eq 16 -and $items[2].GetBoolean())
        Assert-ReceiptBound ($items[3].ValueKind -eq [System.Text.Json.JsonValueKind]::Null -and $items[4].GetProperty('quote').GetString() -ceq 'a"b')
        Assert-ReceiptBound ($r.GetProperty('nested').GetProperty('count').GetInt32() -eq 2)
    }finally{$doc.Dispose()}
    Assert-ReceiptRefusal ([Version]::new(1,2))
    Assert-ReceiptRefusal ('x'*4097)
    Assert-ReceiptRefusal ([object[]]::new(257))
    $cycle=[ordered]@{link=$null};$cycle.link=$cycle
    try{Assert-ReceiptRefusal $cycle}finally{$cycle.link=$null}
    $long=[object[]]::new(16)
    for($i=0;$i -lt $long.Length;$i++){$long[$i]='x'*4096}
    Assert-ReceiptRefusal $long
    return 'FLITZ_STOCK_DISM_PRIMITIVE_RECEIPT_CONTROL positive=1 refusals=5 source=ORIGINAL no_native_execution=YES'
}
# Emit ordinary success-stream strings using language expressions, without
# resolving an additional cmdlet before the protected module admission.
# Each pure control must return exactly its one fixed string.
function Write-ExactControlMarker([object[]]$Observed,[string]$Expected){
    Assert-ReceiptBound ($Observed.Count -eq 1 -and $Observed[0] -is [string] -and $Observed[0] -ceq $Expected)
    return [string]($Observed[0])
}
try{Write-ExactControlMarker @(Test-PrimitiveReceipt) 'FLITZ_STOCK_DISM_PRIMITIVE_RECEIPT_CONTROL positive=1 refusals=5 source=ORIGINAL no_native_execution=YES'}catch{
    [string]'HOLD stock_dism_wim_metadata stage=receipt-control'
    exit 78
}
try{Write-ExactControlMarker @(Test-ClosedAclSidClass) 'FLITZ_STOCK_DISM_ACL_CLASS_CONTROL closed=10 exact=YES admission_change=NO'}catch{
    [string]'HOLD stock_dism_wim_metadata stage=acl-diagnostic-control'
    exit 78
}
try{
    Write-ExactControlMarker @(Test-ExactCreatorOwnerControl) 'FLITZ_STOCK_DISM_CREATOR_OWNER_CONTROL positive=1 refusals=27 in_memory=YES no_acl_write=YES'
    Write-ExactControlMarker @(Test-ExactInheritedCreatorOwnerControl) 'FLITZ_STOCK_DISM_INHERITED_CREATOR_OWNER_CONTROL positive=2 refusals=52 in_memory=YES no_acl_write=YES'
    Write-ExactControlMarker @(Test-ClosedProtectedDirectoryFailure) 'FLITZ_STOCK_DISM_DIRECTORY_DIAGNOSTIC_CONTROL closed=7 other=2 raw_paths=NO'
}catch{
    [string]'HOLD stock_dism_wim_metadata stage=creator-owner-control'
    exit 78
}
try{
    Need ($IsWindows -and [Environment]::Is64BitProcess -and $PSVersionTable.PSVersion.ToString() -ceq '7.6.11' -and $ExecutionContext.SessionState.LanguageMode.ToString() -ceq 'FullLanguage' -and [string]::Equals($PSHOME,$root,[StringComparison]::OrdinalIgnoreCase)) 'exact stock hosted PowerShell engine'
    Need ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and $env:GITHUB_EVENT_NAME -ceq 'workflow_dispatch' -and $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and $env:GITHUB_RUN_ATTEMPT -ceq '1' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and $env:ImageOS -ceq 'win25-vs2026') 'exact owner standard hosted role'
    Need ($env:FLITZ_PUBLIC_REPOSITORY -ceq 'true' -and $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzZip/.github/workflows/wim-stock-dism-metadata-qualification.yml@refs/heads/main') 'exact owner public workflow role'
    Need ($env:FLITZ_EXPECTED_MAIN -cmatch '^[0-9a-f]{40}$' -and $env:GITHUB_SHA -ceq $env:FLITZ_EXPECTED_MAIN -and $env:GITHUB_WORKFLOW_SHA -ceq $env:FLITZ_EXPECTED_MAIN) 'exact immutable workflow and checkout head'
    $self=[Diagnostics.Process]::GetCurrentProcess()
    try{
        Need ($self.Id -eq $PID -and [string]::Equals($self.MainModule.FileName,$root+'\pwsh.exe',[StringComparison]::OrdinalIgnoreCase)) 'exact current process'
        $result.host=[ordered]@{image=$env:ImageOS;pid=$PID;birthUtcTicks=$self.StartTime.ToUniversalTime().Ticks.ToString([Globalization.CultureInfo]::InvariantCulture);version=$PSVersionTable.PSVersion.ToString();build=[Environment]::OSVersion.Version.Build;head=$env:FLITZ_EXPECTED_MAIN}
    }finally{$self.Dispose()}
    Need ([string]::Equals([System.Management.Automation.Language.Parser].Assembly.Location,$root+'\System.Management.Automation.dll',[StringComparison]::OrdinalIgnoreCase)) 'actual loaded SMA'
    Phase 'existing-administrator-token'
    $identity=[Security.Principal.WindowsIdentity]::GetCurrent()
    try{
        $principal=[Security.Principal.WindowsPrincipal]::new($identity)
        $result.effectiveAdministrator=$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
        Need $result.effectiveAdministrator 'existing effective administrator token required; no elevation'
        $InputOwner=$identity.User.Value
        Need ($InputOwner -cmatch '^S-1-[0-9-]{3,184}$' -and $InputOwner -cne 'S-1-5-18') 'exact current ordinary user owner'
    }finally{$identity.Dispose()}
    Phase 'host-windows-roots'
    Need ([string]::Equals($env:SystemRoot,'C:\Windows',[StringComparison]::OrdinalIgnoreCase) -and [string]::Equals($env:windir,'C:\Windows',[StringComparison]::OrdinalIgnoreCase)) 'exact current Windows roots'
    Phase 'protected-directory-diagnostic'
    $result.directoryDiagnostics=Get-ProtectedDirectoryDiagnosticSet
    foreach($directoryRow in $result.directoryDiagnostics){
        if($directoryRow.state -cne 'PASS'){
            $result.aclDiagnostic=$directoryRow.acl
            Need $false $directoryRow.predicate
        }
    }
    Phase 'exact-held-engine'
    $result.protectedDirectories=Get-ProtectedDirectorySet
    Add-HeldEngineRole 'pwsh.exe' 301344 'd654a4b483453f5dde56c8529100387e3996023dce1c4b414156fdc0cc44b734'
    Add-HeldEngineRole 'pwsh.dll'
    Add-HeldEngineRole 'System.Management.Automation.dll' 19674936 'f650c1e47a91991bb2abea37f1cbd3bc73c17d28c096d91f25896f37e0c34fcf'
    Add-HeldEngineRole 'coreclr.dll'
    Add-HeldEngineRole 'Modules\Microsoft.PowerShell.Security\Microsoft.PowerShell.Security.psd1'
    Add-HeldEngineRole 'Microsoft.PowerShell.Security.dll'
    Add-HeldEngineRole 'Modules\Microsoft.PowerShell.Security\Security.types.ps1xml'
    Need ($held.Count -eq 7) 'exact seven held engine/module roles'
    $selectors=@('DOTNET_STARTUP_HOOKS','DOTNET_ADDITIONAL_DEPS','DOTNET_SHARED_STORE','CORECLR_ENABLE_PROFILING','CORECLR_PROFILER','CORECLR_PROFILER_PATH','CORECLR_PROFILER_PATH_32','CORECLR_PROFILER_PATH_64','COR_ENABLE_PROFILING','COR_PROFILER','COR_PROFILER_PATH','COR_PROFILER_PATH_32','COR_PROFILER_PATH_64','DEVPATH','__COMPAT_LAYER')
    foreach($n in $selectors){Need ([string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable($n,'Process'))) 'named startup injection selector present'}
    $PSModuleAutoLoadingPreference='None'
    $env:PSModulePath=[IO.Path]::Combine($root,'Modules');$lookupChanged=$true
    $null=CommandIdentity 'Microsoft.PowerShell.Core\Get-Command' 'Get-Command' 'Microsoft.PowerShell.Core' 'System.Management.Automation.dll'
    $import=CommandIdentity 'Microsoft.PowerShell.Core\Import-Module' 'Import-Module' 'Microsoft.PowerShell.Core' 'System.Management.Automation.dll'
    & $import -Name ([IO.Path]::Combine($root,'Modules\Microsoft.PowerShell.Security\Microsoft.PowerShell.Security.psd1')) -Scope Local -ErrorAction Stop
    $getSig=CommandIdentity 'Microsoft.PowerShell.Security\Get-AuthenticodeSignature' 'Get-AuthenticodeSignature' 'Microsoft.PowerShell.Security' 'Microsoft.PowerShell.Security.dll'
    Need ($commands.Count -eq 3 -and $PSModuleAutoLoadingPreference -ceq 'None' -and $env:PSModulePath -ceq [IO.Path]::Combine($root,'Modules')) 'exact fixed signer command resolution'
    $result.protectedCommands=@($commands.ToArray())
    Phase 'protected-engine-signatures'
    foreach($r in $held){
        if([IO.Path]::GetExtension($r.record.path) -cin @('.exe','.dll')){
            $received=@(& $getSig -LiteralPath $r.record.path -ErrorAction Stop)
            Need ($received.Count -eq 1 -and $received[0].Status.ToString() -ceq 'Valid' -and $null -ne $received[0].SignerCertificate) 'ordinary protected engine signature VALID'
            $cert=$received[0].SignerCertificate
            Need ($cert.Subject.Length -le 512 -and $cert.Issuer.Length -le 512 -and $cert.Subject -match '(?i)(^|,\s*)O=Microsoft Corporation(,|$)' -and $cert.Thumbprint -cmatch '^[0-9A-Fa-f]{40,64}$') 'Microsoft certificate subject metadata'
            $r.record.signer=[ordered]@{status='Valid';subject=$cert.Subject;issuer=$cert.Issuer;thumbprint=$cert.Thumbprint}
        }
        Assert-RepeatedRole $r
    }
    Assert-ProtectedDirectorySet
    Phase 'stock-tool-and-dependency-admission'
    $toolRow=Admit $tool $true $true
    [void]$seen.Add($tool)
    foreach($fixed in @($sdk+'\DismCore.dll',$sdk+'\WimProvider.dll',$sdk+'\DismHost.exe',$system+'\DismApi.dll',$system+'\WIMGAPI.dll')){
        Need ($seen.Add($fixed)) 'unique fixed inbox imaging role'
        $queue.Enqueue([pscustomobject]@{path=$fixed;recurse=$fixed.StartsWith($sdk+'\',[StringComparison]::OrdinalIgnoreCase)})
    }
    Resolve-ImportSet $toolRow
    while($queue.Count -ne 0){
        $item=$queue.Dequeue()
        $row=Admit $item.path $false $item.recurse
        if($item.recurse){Resolve-ImportSet $row}
    }
    [Environment]::SetEnvironmentVariable('PSModulePath',$oldModulePath,'Process')
    Need ([string]::Equals($env:PSModulePath,$oldModulePath,[StringComparison]::Ordinal)) 'original module path restored before child'
    $lookupChanged=$false;$result.lookupRestored=$true
    Phase 'fresh-private-synthetic-payload'
    Assert-ProtectedDirectorySet
    foreach($r in $held){Assert-RepeatedRole $r}
    $temp=[IO.Path]::GetFullPath($env:RUNNER_TEMP).TrimEnd('\')
    Need ([string]::Equals($temp,$env:RUNNER_TEMP.TrimEnd('\'),[StringComparison]::OrdinalIgnoreCase) -and [IO.Directory]::Exists($temp)) 'exact hosted private temp root'
    [void](Parents ([IO.Path]::Combine($temp,'fixed-boundary')))
    $stage=[IO.Path]::Combine($temp,'flitz-zip-dism-wim-synthetic-r1-'+[guid]::NewGuid().ToString('N'))
    New-PrivateDirectory $stage
    $stageDir=[IO.DirectoryInfo]::new($stage)
    $result.stage='OWNED_PRIVATE_EPHEMERAL'
    $payload=[IO.Path]::Combine($stage,'payload')
    New-PrivateDirectory $payload
    foreach($name in @('basic.wim','writer.wim')){
        $r=$expected[$name]
        $data=[Convert]::FromBase64String($r.data)
        Need ($data.Length -eq $r.bytes -and (Hex $data) -ceq $r.hash) 'exact authored binary source'
        $path=[IO.Path]::Combine($payload,$name)
        Write-PrivateFile $path $data
        $observed=Open-HeldPrivateRole $path $r.bytes $r.hash $InputOwner
        $result.payload+=@([ordered]@{name=$name;bytes=$r.bytes;sha256=$r.hash;stamp=$observed.stamp;aclSha256=$observed.aclSha256})
    }
    Need ($privateHeld.Count -eq 2) 'complete exact synthetic data roles'
    Close-Payload $payload $InputOwner
    $work=[IO.Path]::Combine($stage,'dism-metadata')
    New-PrivateDirectory $work
    foreach($name in @('basic.wim','writer.wim')){
        Phase ('metadata-'+$name)
        $base=[IO.Path]::Combine($work,$name)
        New-PrivateDirectory $base
        $tmp=[IO.Path]::Combine($base,'scratch')
        New-PrivateDirectory $tmp
        $log=[IO.Path]::Combine($base,'dism.log')
        Write-PrivateFile $log ([byte[]]::new(0))
        $image=[IO.Path]::Combine($payload,$name)
        $argv=@('/Get-ImageInfo',('/ImageFile:'+$image),'/Index:1','/English',('/LogPath:'+$log),'/LogLevel:1',('/ScratchDir:'+$tmp))
        $current=[ordered]@{name=$name;args=@('/Get-ImageInfo','/ImageFile:<owned synthetic>','/Index:1','/English','/LogPath:<owned log>','/LogLevel:1','/ScratchDir:<owned scratch>');launch='NO';pid=$null;birthUtcTicks=$null;directExit=$null;dualEOF=$false;directRetired=$false;directTerminationRequested=$false;directPostFailureWait=$null;capture=$null;metadata=$null;log=$null}
        $result.current=$current
        $info=[Diagnostics.ProcessStartInfo]::new()
        $info.FileName=$tool;$info.WorkingDirectory=$base;$info.UseShellExecute=$false
        $info.RedirectStandardOutput=$true;$info.RedirectStandardError=$true;$info.RedirectStandardInput=$true;$info.CreateNoWindow=$true
        foreach($arg in $argv){$info.ArgumentList.Add($arg)}
        foreach($v in $selectors){Need ([string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable($v,'Process'))) 'same startup injection selectors'}
        foreach($kv in @(@('TEMP',$tmp),@('TMP',$tmp),@('PATH',$system+';'+$sdk))){$info.Environment[$kv[0]]=$kv[1]}
        $proc=[Diagnostics.Process]::new();$proc.StartInfo=$info
        Need ($proc.Start()) 'ordinary direct start'
        $current.launch='DIRECT_STARTED';$current.pid=$proc.Id
        $current.birthUtcTicks=$proc.StartTime.ToUniversalTime().Ticks.ToString([Globalization.CultureInfo]::InvariantCulture)
        $proc.StandardInput.Close()
        $out=Initialize-CaptureState $proc.StandardOutput.BaseStream;$err=Initialize-CaptureState $proc.StandardError.BaseStream
        $timer=[Diagnostics.Stopwatch]::StartNew()
        while(!$proc.HasExited -or !$out.eof -or !$err.eof){
            Need ($timer.ElapsedMilliseconds -lt 60000) 'direct wait or EOF deadline'
            Read-CaptureChunk $out;Read-CaptureChunk $err
            if(!$proc.HasExited -or !$out.eof -or !$err.eof){[Threading.Thread]::Sleep(10)}
        }
        Need ($proc.WaitForExit(0) -and $out.eof -and $err.eof) 'known direct retirement and both EOF'
        $current.directExit=$proc.ExitCode;$current.dualEOF=$true;$current.directRetired=$true
        $ob=$out.memory.ToArray();$eb=$err.memory.ToArray()
        Write-PrivateFile ([IO.Path]::Combine($base,'direct.stdout')) $ob
        Write-PrivateFile ([IO.Path]::Combine($base,'direct.stderr')) $eb
        $current.capture=[ordered]@{stdoutBytes=$ob.Length;stdoutSHA256=(Hex $ob);stderrBytes=$eb.Length;stderrSHA256=(Hex $eb)}
        Need ($ob.Length+$eb.Length -le 8192) 'bounded exact returned streams'
        Need ($current.directExit -eq 0 -and $eb.Length -eq 0) 'actual DISM metadata failed; raw retained'
        $encoding=if($ob.Length -ge 2 -and (($ob[0] -eq 255 -and $ob[1] -eq 254) -or $ob[1] -eq 0)){
            Need ($ob.Length%2 -eq 0) 'bounded UTF16 geometry'
            [Text.UnicodeEncoding]::new($false,$false,$true)
        }else{[Text.UTF8Encoding]::new($false,$true)}
        $text=$encoding.GetString($ob).TrimStart([char]0xfeff)
        Need (!$text.Contains([char]0)) 'exact decoded metadata text'
        $n=[regex]::Matches($text,'(?m)^[ \t]*Name[ \t]*:[ \t]*(.*?)[ \t]*\r?$')
        $i=[regex]::Matches($text,'(?m)^[ \t]*Index[ \t]*:[ \t]*([0-9]{1,3})[ \t]*\r?$')
        $z=[regex]::Matches($text,'(?m)^[ \t]*Size[ \t]*:[ \t]*([0-9]{1,3})[ \t]+bytes[ \t]*\r?$')
        Need ($i.Count -eq 1 -and $i[0].Groups[1].Value -ceq '1' -and $n.Count -eq 1 -and $z.Count -eq 1) 'exact metadata labels'
        $size=[uint64]::Parse($z[0].Groups[1].Value,[Globalization.CultureInfo]::InvariantCulture)
        Need ($n[0].Groups[1].Value -ceq $expected[$name].image -and $size -eq $expected[$name].size) 'exact image index/name/logical size'
        $current.metadata=[ordered]@{index=1;name=$n[0].Groups[1].Value;logicalBytes=$size}
        $f=[IO.FileInfo]::new($log);$mark=Stamp $f;[void](Parents $log)
        Need ($f.Length -ge 0 -and $f.Length -le 1MB) 'bounded private DISM log'
        $current.log=[ordered]@{bytes=$f.Length;stamp=$mark;aclSha256=(Get-PrivateAclStamp $f $InputOwner $true);content='NOT_READ'}
        foreach($r in $privateHeld){Assert-HeldPrivateRole $r}
        Close-Payload $payload $InputOwner
        $result.commands+=@($current);$result.current=$null
        $proc.Dispose();$proc=$null
    }
    foreach($r in $held){Assert-RepeatedRole $r}
    Assert-ProtectedDirectorySet
    Need ($result.commands.Count -eq 2) 'both fixed metadata comparisons'
    $result.status='DIRECT_METADATA_COMPARISON_OBSERVED'
    Phase 'complete'
}catch{
    $result.exceptionType=$_.Exception.GetType().FullName
    $i=$_.FullyQualifiedErrorId;$l=$_.InvocationInfo.ScriptLineNumber
    $result.error=@{id=$(if($i -cmatch '^[A-Za-z0-9_.,-]{1,160}$'){$i});line=$(if($l -is [int] -and $l -ge 1 -and $l -le 1024){$l})}
    # No successor; exact direct object only.
    if($null -ne $proc -and $null -ne $result.current -and $result.current.launch -ceq 'DIRECT_STARTED' -and !$result.current.directRetired){
        try{
            if(!$proc.HasExited){
                $result.current.directTerminationRequested=$true
                $proc.Kill($false)
                $result.current.directPostFailureWait=$proc.WaitForExit(5000)
            }else{$result.current.directPostFailureWait=$proc.WaitForExit(0)}
        }catch{$result.current.directPostFailureWait='UNASSESSED'}
    }
}finally{
    if($lookupChanged){
        try{[Environment]::SetEnvironmentVariable('PSModulePath',$oldModulePath,'Process');$result.lookupRestored=[string]::Equals($env:PSModulePath,$oldModulePath,[StringComparison]::Ordinal)}
        catch{$result.lookupRestored=$false}
    }
    if($null -ne $proc){$proc.Dispose()}
    foreach($r in $held){$r.stream.Dispose()}
    foreach($r in $privateHeld){$r.stream.Dispose()}
}
$result.dependencies=@($roles.ToArray());$result.contracts=@($contracts)
try{$raw=ConvertTo-PrimitiveReceipt $result}catch{
    [string]'HOLD stock_dism_wim_metadata stage=receipt-serialization'
    exit 78
}
if($null -ne $stageDir){Write-PrivateFile ([IO.Path]::Combine($stageDir.FullName,'dism-receipt.json')) ([Text.Encoding]::UTF8.GetBytes($raw+"`n"))}
Need ($raw.Length -le 48000) 'bounded returned receipt; full private receipt retained if stage created'
[string]$raw
if($result.status -cne 'DIRECT_METADATA_COMPARISON_OBSERVED'){exit 1}
