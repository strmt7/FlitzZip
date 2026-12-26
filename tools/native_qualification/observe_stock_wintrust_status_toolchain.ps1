# Original inert hosted stock metadata for the distinct status-only WinVerifyTrust verifier.
# No compiler, linker, generated file, provider or signature API, new supplier,
# download, product, owner data or vendor body export. Exact held managed
# full-body/path metadata only; no native FileId/hard-link or loader claim.
Microsoft.PowerShell.Core\Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
function Assert-ProbePredicate([bool]$ok,[string]$reason){if(!$ok){$script:result.predicate=$reason;throw [InvalidOperationException]::new('fixed admission predicate')}}

function Get-ProbeStamp([IO.FileInfo]$f){
    $f.Refresh()
    $forbidden=[IO.FileAttributes]::Directory -bor [IO.FileAttributes]::ReparsePoint -bor
        [IO.FileAttributes]::Offline -bor [IO.FileAttributes]::Device
    Assert-ProbePredicate ($f.Exists -and (($f.Attributes -band $forbidden) -eq 0) -and
        $null -eq $f.LinkTarget) 'regular ordinary named file metadata'
    return ('{0}|{1}|{2}|{3}' -f $f.Length,$f.CreationTimeUtc.Ticks,$f.LastWriteTimeUtc.Ticks,[int]$f.Attributes)
}

function Assert-ProbeAncestor([string]$p){
    $d=[IO.DirectoryInfo]::new([IO.Path]::GetDirectoryName($p));$n=0
    while($null -ne $d){
        $d.Refresh();Assert-ProbePredicate ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) -and
            $null -eq $d.LinkTarget) 'exact ordinary non-reparse ancestor'
        $d=$d.Parent;$n++;Assert-ProbePredicate ($n -le 16) 'ancestor bound'
    }
}

function Get-ProbeHash([IO.FileStream]$s,[long]$n){
    Assert-ProbePredicate ($s.Length -eq $n) 'exact held extent'
    $s.Position=0;$h=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($s)).ToLowerInvariant()
    Assert-ProbePredicate ($s.Position -eq $n -and $s.ReadByte() -eq -1 -and $s.Length -eq $n) 'exact held read and EOF'
    return $h
}

function Confirm-ProbeBody($heldRole){
    Assert-ProbePredicate ((Get-ProbeHash $heldRole.stream $heldRole.row.bytes) -ceq $heldRole.row.sha256 -and (Get-ProbeStamp $heldRole.file) -ceq $heldRole.row.stamp) 'same exact held body'
    Assert-ProbeAncestor $heldRole.file.FullName;$heldRole.row.repeat=$true
}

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
                # Twelve actual inherited stock root tuples, and two
                # actual explicit tuples. No membership by path prefix.
                $fixedInherited=$role -cin @('compiler-bin','sdk-bin','sdk-shared','sdk-um','msvc-lib',
                    'sdk-ucrt-lib','sdk-um-lib','stock-powershell-root','stock-security-module-root',
                    'include-root-0','include-root-1','include-root-4')
                $fixedExplicit=$role -ceq 'system32' -or $role -ceq 'netfx64-fixed-delay-root'
                $ruleCount=if($role -ceq 'netfx64-fixed-delay-root'){17}else{13}
                if($directory -and $sid -ceq 'S-1-3-0' -and !$isCurrent -and
                    $inherit -eq 3 -and $propagate -eq 2 -and $mask -eq 268435456L -and $rules.Count -eq $ruleCount -and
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
function Get-ProbeDirectoryStamp([IO.DirectoryInfo]$d){
    $d.Refresh()
    Assert-ProbePredicate ($d.Exists -and (($d.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0) -and
        $null -eq $d.LinkTarget) 'ordinary named directory metadata'
    return ('{0}|{1}|{2}' -f $d.CreationTimeUtc.Ticks,$d.LastWriteTimeUtc.Ticks,[int]$d.Attributes)
}

function Get-ProbeRelativePath([string]$root,[string]$relative,[bool]$header){
    Assert-ProbePredicate ($relative.Length -gt 0 -and $relative.Length -le 160) 'bounded exact relative role'
    if($header){
        Assert-ProbePredicate ($relative -cmatch '^[A-Za-z0-9_.\-]+(\\[A-Za-z0-9_.\-]+)?$') 'ordinary exact header path spelling'
        $normalized=$relative
    }else{
        Assert-ProbePredicate ($relative -cmatch '^[A-Za-z0-9_.-]+(/[A-Za-z0-9_.-]+){0,5}$') 'ordinary exact stock path spelling'
        $normalized=$relative.Replace('/','\')
    }
    foreach($part in $normalized.Split([char]92)){
        Assert-ProbePredicate ($part.Length -ge 1 -and $part.Length -le 80 -and $part -cnotin @('.','..') -and
            !$part.EndsWith('.',[StringComparison]::Ordinal)) 'bounded ordinary path component'
    }
    $path=[IO.Path]::Combine($root,$normalized)
    Assert-ProbePredicate ([IO.Path]::IsPathFullyQualified($path) -and [IO.Path]::GetFullPath($path) -ceq $path -and
        $path.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)) 'exact fixed relative role path'
    return $path
}

function Get-ProbeJsonText($object,[string]$name){
    $value=$object.GetProperty($name)
    Assert-ProbePredicate ($value.ValueKind -eq [System.Text.Json.JsonValueKind]::String) 'fixed manifest string kind'
    return $value.GetString()
}

function Get-ProbeJsonLong($object,[string]$name){
    $value=$object.GetProperty($name)
    Assert-ProbePredicate ($value.ValueKind -eq [System.Text.Json.JsonValueKind]::Number) 'fixed manifest number kind'
    return $value.GetInt64()
}

function Get-ProbeManifestBody([IO.FileStream]$source){
    Assert-ProbePredicate ($source.Length -eq 52545) 'exact bound manifest extent'
    $source.Position=0;$body=[byte[]]::new([int]$source.Length)
    $source.ReadExactly($body,0,$body.Length)
    Assert-ProbePredicate ($source.ReadByte() -eq -1 -and $source.Length -eq $body.Length -and
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant() -ceq
            'a8fac0dd038531289a27b6bb2e5f7f34f7ca164a6bbb1dbda9d126af5d76db0b') 'exact bound manifest body'
    foreach($b in $body){Assert-ProbePredicate ($b -gt 0 -and $b -lt 128) 'ASCII exact manifest transport'}
    return ,$body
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
function Open-ProbeRole([string]$path,[string]$role,[long]$bytes,[string]$sha,[string]$version,[long]$cap,[string]$owner,[string]$aclSha){
    Assert-ProbePredicate ($script:pathSeen.Add($path) -and $script:roleSeen.Add($role)) 'unique fixed named role path and role'
    $header=$role.StartsWith('header-root-',[StringComparison]::Ordinal)
    if($header){
        $historicalHeader=$role -cin @('header-root-4/wintrust.h','header-root-4/softpub.h','header-root-4/wincrypt.h')
        Assert-ProbePredicate (($historicalHeader -and $owner -ceq 'S-1-5-18' -and
            $aclSha -ceq '240cb608f43e53449d5cc872ad0e8093377d2ccfa8bb8a04de2bdce5b0c2891e') -or
            (!$historicalHeader -and $owner -ceq '' -and $aclSha -ceq '')) 'exact three historical header access pins only'
        Assert-ProbePredicate ($version -ceq '' -and
            (($role -ceq 'header-root-1/bit' -and $bytes -eq 0 -and $sha -ceq '' -and $cap -eq 1MB) -or
            ($bytes -gt 0 -and $sha -cmatch '^[a-f0-9]{64}$' -and $cap -eq 2MB))) 'exact header extent policy'
    }else{
        Assert-ProbePredicate ($bytes -gt 0 -and $sha -cmatch '^[a-f0-9]{64}$' -and $owner -cne '' -and
            $aclSha -cmatch '^[a-f0-9]{64}$' -and
            (($role -ceq 'sdk-ucrt-lib/libucrt.lib' -and $bytes -eq 43370172 -and
                $sha -ceq 'c3a20426b5142bfd0848468a3b95c47440759f0391ef2764e5020672811803cb' -and $cap -eq 43370172) -or
             ($role -cne 'sdk-ucrt-lib/libucrt.lib' -and $cap -eq 32MB))) 'exact known stock extent policy'
    }
    Assert-ProbePredicate ([IO.Path]::IsPathFullyQualified($path) -and [IO.Path]::GetFullPath($path) -ceq $path) 'exact ordinary role path'
    Assert-ProbeAncestor $path
    $file=[IO.FileInfo]::new($path);$stamp=Get-ProbeStamp $file;$n=$file.Length
    Assert-ProbePredicate ($cap -gt 0 -and $n -gt 0 -and $n -le $cap -and $script:stock.Count -lt 245 -and
        $script:reservedBytes -le (192MB-$n)) 'bounded fixed role aggregate'
    $script:reservedBytes+=$n
    Assert-ProbePredicate ($bytes -eq 0 -or $bytes -eq $n) 'exact previously observed role extent'
    $access=Get-ProbeAccess $file 'fixed-stock-file'
    Assert-ProbePredicate (($owner -ceq '' -or $access.owner -ceq $owner) -and
        ($aclSha -ceq '' -or $access.sha256 -ceq $aclSha)) 'exact known or newly protected fixed header owner/ACL'
    $stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        $hash=Get-ProbeHash $stream $n
        Assert-ProbePredicate ($sha -ceq '' -or $hash -ceq $sha) 'exact previously observed role digest'
        $actual=[Diagnostics.FileVersionInfo]::GetVersionInfo($path).FileVersion
        Assert-ProbePredicate ($null -eq $actual -or $actual -ceq '' -or $actual -cmatch '^[\x20-\x7e]{1,160}$') 'bounded stock version'
        Assert-ProbePredicate ([string]$actual -ceq $version) 'exact selected stock or empty header version predicate'
        Assert-ProbePredicate ((Get-ProbeStamp $file) -ceq $stamp) 'same held named metadata after open and body'
        $row=[ordered]@{role=$role;bytes=$n;sha256=$hash;stamp=$stamp;owner=$access.owner;aclSha256=$access.sha256;fileVersion=$actual;repeat=$false}
        $h=[ordered]@{file=$file;stream=$stream;row=$row}
        $script:stock.Add($h);$script:stockRows.Add($row);$script:stockBytes+=$n
        return ,$h
    }catch{$stream.Dispose();throw}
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
$pathSeen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$roleSeen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$manifestStream=$null;$manifestDocument=$null;$manifestBytes=$null;$manifestStamp=$null;$manifestPath=$null
$result=[ordered]@{schema='FLITZ_ZIP_LZMS_WINTRUST_STATUS_STOCK_TOOLCHAIN_METADATA_R1';status='HOLD';phase='host';
    source=$env:GITHUB_SHA;image=$env:ImageVersion;predicate=$null;accessRole=$null;deniedAccess=$null;postFailure=$null;
    directories=@();nonEffectiveCreatorOwner=@();nonEffectiveCreatorOwnerRepeated=0;roles=@();
    manifestRepeat=$false;pendingOrdinal=-1;stockCount=0;knownHeaderCount=0;newFixedHeaderCount=0;
    stockRoleBytes=0;knownHeaderBytes=0;newFixedHeaderBytes=0;
    reservedBytes=0;observedBytes=0;compile='NO';link='NO';codeGeneration='NO';
    cabinetLoadByActor='NO';winTrustLoadByActor='NO';winTrustAPI='NO';cabinetAPI='NO';
    signature='NO';catalog='NO';chain='NO';explicitNetwork='NO';dependencyAcquisition='NO';
    vendorBodies='NO';userData='NO';shipping='NO';rights='UNASSESSED';completeLoaderGraph='UNASSESSED';
    includeClosure='UNASSESSED';nativeFileId='UNASSESSED';hardLinkCardinality='UNASSESSED';SACOn='UNASSESSED'}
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
        'strmt7/FlitzZip/.github/workflows/wim-lzms-wintrust-status-stock.yml@refs/heads/main') 'exact separate status-only toolchain metadata workflow'
    $result.phase='exact-bound-manifest'
    $repo=[IO.Path]::GetFullPath($env:GITHUB_WORKSPACE).TrimEnd('\')
    $manifestPath=[IO.Path]::Combine($repo,'tools\native_qualification\wim_lzms_wintrust_status_stock_roles.json')
    Assert-ProbeAncestor $manifestPath
    $manifestFile=[IO.FileInfo]::new($manifestPath);$manifestStamp=Get-ProbeStamp $manifestFile
    $manifestStream=[IO.File]::Open($manifestPath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    [byte[]]$manifestBytes=Get-ProbeManifestBody $manifestStream
    Assert-ProbePredicate ((Get-ProbeStamp $manifestFile) -ceq $manifestStamp) 'same held exact manifest metadata'
    $manifestDocument=[System.Text.Json.JsonDocument]::Parse([Text.UTF8Encoding]::new($false,$true).GetString($manifestBytes))
    $manifest=$manifestDocument.RootElement
    $image=$manifest.GetProperty('image')
    Assert-ProbePredicate ((Get-ProbeJsonText $image 'ImageVersion') -ceq $env:ImageVersion -and
        (Get-ProbeJsonText $image 'ImageOS') -ceq $env:ImageOS -and
        (Get-ProbeJsonText $image 'PowerShell') -ceq $PSVersionTable.PSVersion.ToString() -and
        (Get-ProbeJsonLong $image 'OSBuild') -eq 26100 -and
        (Get-ProbeJsonText $image 'architecture') -ceq 'X64' -and
        (Get-ProbeJsonText $image 'msvc') -ceq '14.52.37025' -and
        (Get-ProbeJsonText $image 'sdk') -ceq '10.0.26100.0') 'exact prior manifest stock image'
    $msvc='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025'
    $kits='C:\Program Files (x86)\Windows Kits\10'
    $sdk=[IO.Path]::Combine($kits,'Include\10.0.26100.0')
    $roots=[ordered]@{
        'compiler-bin'=[IO.Path]::Combine($msvc,'bin\Hostx64\x64')
        'sdk-bin'=[IO.Path]::Combine($kits,'bin\10.0.26100.0\x64')
        'sdk-shared'=[IO.Path]::Combine($sdk,'shared')
        'sdk-um'=[IO.Path]::Combine($sdk,'um')
        'msvc-lib'=[IO.Path]::Combine($msvc,'lib\x64')
        'sdk-ucrt-lib'=[IO.Path]::Combine($kits,'Lib\10.0.26100.0\ucrt\x64')
        'sdk-um-lib'=[IO.Path]::Combine($kits,'Lib\10.0.26100.0\um\x64')
        'system32'='C:\Windows\System32'
        'engine'=$psRoot
        'netfx64'='C:\Windows\Microsoft.NET\Framework64\v4.0.30319'
    }
    $includeRoots=@([IO.Path]::Combine($msvc,'include'),[IO.Path]::Combine($sdk,'ucrt'),
        $roots['sdk-shared'],$roots['sdk-um'],[IO.Path]::Combine($sdk,'winrt'))
    $counts=$manifest.GetProperty('counts')
    Assert-ProbePredicate ((Get-ProbeJsonLong $counts 'stock') -eq 58 -and
        (Get-ProbeJsonLong $counts 'stockBytes') -eq 163307466L -and
        (Get-ProbeJsonLong $counts 'knownHeaders') -eq 186 -and
        (Get-ProbeJsonLong $counts 'knownHeaderBytes') -eq 9429009L -and
        (Get-ProbeJsonLong $counts 'knownAggregate') -eq 172736475L -and
        (Get-ProbeJsonLong $counts 'maxWithFixedBit') -eq 173785051L -and
        (Get-ProbeJsonLong $counts 'aggregateCap') -eq 192MB -and
        (Get-ProbeJsonLong $counts 'headerPerRoleCap') -eq 2MB -and
        (Get-ProbeJsonLong $counts 'stockPerRoleCap') -eq 32MB -and
        (Get-ProbeJsonLong ($counts.GetProperty('stockPerRoleExactExceptions')) 'sdk-ucrt-lib/libucrt.lib') -eq 43370172L) 'exact independent manifest count and cap geometry'
    $paths=$manifest.GetProperty('paths')
    Assert-ProbePredicate ((Get-ProbeJsonText $paths 'compilerBin') -ceq $roots['compiler-bin'] -and
        (Get-ProbeJsonText $paths 'sdkBin') -ceq $roots['sdk-bin']) 'exact manifest tool roots'
    $manifestRoots=$paths.GetProperty('sourceRoots')
    Assert-ProbePredicate ($manifestRoots.GetArrayLength() -eq 5) 'exact five protected source roots'
    $rootIndex=0
    foreach($pathPin in $manifestRoots.EnumerateArray()){
        Assert-ProbePredicate ($pathPin.GetString() -ceq $includeRoots[$rootIndex]) 'exact ordered manifest source root'
        $rootIndex++
    }
    $directoryMap=[ordered]@{
        'compiler-bin'=$roots['compiler-bin'];'sdk-bin'=$roots['sdk-bin']
        'sdk-shared'=$roots['sdk-shared'];'sdk-um'=$roots['sdk-um'];'msvc-lib'=$roots['msvc-lib']
        'sdk-ucrt-lib'=$roots['sdk-ucrt-lib'];'sdk-um-lib'=$roots['sdk-um-lib'];'system32'=$roots['system32']
        'stock-powershell-root'=$psRoot
        'stock-security-module-root'=[IO.Path]::Combine($psRoot,'Modules\Microsoft.PowerShell.Security')
        'netfx64-fixed-delay-root'=$roots['netfx64']
        'include-root-0'=$includeRoots[0];'include-root-1'=$includeRoots[1];'include-root-4'=$includeRoots[4]
    }
    $result.phase='exact-current-stock-directory-metadata'
    $directoryPins=$manifest.GetProperty('directories')
    Assert-ProbePredicate ($directoryPins.GetArrayLength() -eq 14 -and $directoryMap.Count -eq 14) 'closed fourteen protected roots'
    $directoryIndex=0;$directoryNames=@($directoryMap.Keys)
    foreach($row in $directoryPins.EnumerateArray()){
        $result.pendingOrdinal=$directoryIndex
        $role=Get-ProbeJsonText $row 'role'
        Assert-ProbePredicate ($role -ceq $directoryNames[$directoryIndex]) 'exact ordered prior root role'
        Get-ProbeDirectory $role $directoryMap[$role] (Get-ProbeJsonText $row 'owner') (Get-ProbeJsonText $row 'aclSha256')
        $directoryIndex++
    }
    $result.pendingOrdinal=-1
    Assert-ProbePredicate ($rootRows.Count -eq 14 -and $nonEffectiveCreatorOwner.Count -eq 14) 'closed prior protector and non-effective placeholder roster'
    $result.phase='fixed-stock-role-metadata'
    $specs=$manifest.GetProperty('stock')
    Assert-ProbePredicate ($specs.GetArrayLength() -eq 58) 'closed fifty-eight exact known stock roles'
    $heldByRole=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach($row in $specs.EnumerateArray()){
        $result.pendingOrdinal=$result.stockCount
        $role=Get-ProbeJsonText $row 'role'
        $slash=$role.IndexOf('/')
        Assert-ProbePredicate ($slash -ge 1 -and $slash -lt $role.Length-1) 'exact stock role geometry'
        $rootName=$role.Substring(0,$slash);$relative=$role.Substring($slash+1)
        Assert-ProbePredicate ($rootName -cin @($roots.Keys) -and
            ($rootName -ceq 'engine' -or !$relative.Contains('/'))) 'closed exact stock root and relative role'
        $path=Get-ProbeRelativePath $roots[$rootName] $relative $false
        $cap=if($role -ceq 'sdk-ucrt-lib/libucrt.lib'){43370172L}else{32MB}
        $value=$row.GetProperty('fileVersion')
        Assert-ProbePredicate ($value.ValueKind -in @([System.Text.Json.JsonValueKind]::Null,
            [System.Text.Json.JsonValueKind]::String)) 'exact prior version kind'
        $version=if($value.ValueKind -eq [System.Text.Json.JsonValueKind]::Null){''}else{$value.GetString()}
        $h=Open-ProbeRole $path $role (Get-ProbeJsonLong $row 'bytes') (Get-ProbeJsonText $row 'sha256') $version $cap (Get-ProbeJsonText $row 'owner') (Get-ProbeJsonText $row 'aclSha256')
        $heldByRole.Add($role,$h)
        $result.stockRoleBytes+=$h.row.bytes;$result.stockCount++
    }
    $result.pendingOrdinal=-1
    Assert-ProbePredicate ($heldByRole.Count -eq 58 -and $stock.Count -eq 58 -and
        $result.stockCount -eq 58 -and $result.stockRoleBytes -eq 163307466L) 'exact complete stock body census'
    Assert-ProbePredicate ($ExecutionContext.SessionState.LanguageMode.ToString() -ceq 'FullLanguage' -and
        [string]::Equals($PSHOME,$psRoot,[StringComparison]::OrdinalIgnoreCase)) 'exact ordinary stock PowerShell home'
    $proc=[Diagnostics.Process]::GetCurrentProcess()
    try{Assert-ProbePredicate ($proc.Id -eq $PID -and
        [string]::Equals($proc.MainModule.FileName,[IO.Path]::Combine($psRoot,'pwsh.exe'),[StringComparison]::OrdinalIgnoreCase)) 'exact loaded stock engine'}
    finally{$proc.Dispose()}
    Assert-ProbePredicate ([string]::Equals([System.Management.Automation.Language.Parser].Assembly.Location,
        [IO.Path]::Combine($psRoot,'System.Management.Automation.dll'),[StringComparison]::OrdinalIgnoreCase)) 'exact loaded stock SMA'
    $result.phase='fixed-previous-header-role-metadata'
    $headers=$manifest.GetProperty('knownHeaders')
    Assert-ProbePredicate ($headers.GetArrayLength() -eq 186) 'closed prior known header roster'
    $headerCountByRoot=[int[]]::new(5)
    foreach($row in $headers.EnumerateArray()){
        $result.pendingOrdinal=$result.knownHeaderCount
        $rootOrdinal=Get-ProbeJsonLong $row 'root'
        Assert-ProbePredicate ($rootOrdinal -ge 1 -and $rootOrdinal -le 5) 'bounded fixed header root ordinal'
        $relative=Get-ProbeJsonText $row 'relative'
        $path=Get-ProbeRelativePath $includeRoots[$rootOrdinal-1] $relative $true
        $role='header-root-'+$rootOrdinal+'/'+$relative.Replace('\','/')
        $headerOwner='';$headerACL=''
        if($role -cin @('header-root-4/wintrust.h','header-root-4/softpub.h','header-root-4/wincrypt.h')){
            $headerOwner=Get-ProbeJsonText $row 'owner'
            $headerACL=Get-ProbeJsonText $row 'aclSha256'
        }
        $h=Open-ProbeRole $path $role (Get-ProbeJsonLong $row 'bytes') (Get-ProbeJsonText $row 'sha256') '' 2MB $headerOwner $headerACL
        $heldByRole.Add($role,$h)
        $headerCountByRoot[$rootOrdinal-1]++
        $result.knownHeaderBytes+=$h.row.bytes;$result.knownHeaderCount++
    }
    $result.pendingOrdinal=-1
    Assert-ProbePredicate ($result.knownHeaderCount -eq 186 -and $result.knownHeaderBytes -eq 9429009L -and
        [string]::Join(',',([string[]]$headerCountByRoot)) -ceq '71,31,26,58,0') 'complete exact known header body census'
    $result.phase='one-fixed-unobserved-header-metadata'
    $result.pendingOrdinal=0
    $pending=$manifest.GetProperty('pendingFixedHeader')
    Assert-ProbePredicate ((Get-ProbeJsonLong $pending 'root') -eq 1 -and
        (Get-ProbeJsonText $pending 'relative') -ceq 'bit' -and (Get-ProbeJsonLong $pending 'bytesCap') -eq 1MB -and
        $pending.GetProperty('sha256').ValueKind -eq [System.Text.Json.JsonValueKind]::Null) 'sole fixed unobserved header role'
    $bit=Open-ProbeRole (Get-ProbeRelativePath $includeRoots[0] 'bit' $true) 'header-root-1/bit' 0 '' '' 1MB '' ''
    $heldByRole.Add('header-root-1/bit',$bit)
    $result.newFixedHeaderCount=1;$result.newFixedHeaderBytes=$bit.row.bytes
    $result.pendingOrdinal=-1
    Assert-ProbePredicate ($stock.Count -eq 245 -and $stockRows.Count -eq 245 -and $heldByRole.Count -eq 245 -and
        $roleSeen.Count -eq 245 -and $pathSeen.Count -eq 245 -and
        $result.stockRoleBytes+$result.knownHeaderBytes+$result.newFixedHeaderBytes -eq $stockBytes -and
        $reservedBytes -eq $stockBytes -and $stockBytes -le 173785051L) 'complete bounded fixed exact body metadata only'
    $result.phase='complete-status-only-toolchain-stock-metadata'
    $result.status='OBSERVED_STATUS_ONLY_VERIFIER_STOCK_TOOLCHAIN_METADATA_ONLY'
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
            Assert-ProbePredicate ($a.owner -ceq $dir.owner -and $a.sha256 -ceq $dir.aclSha256 -and
                (Get-ProbeDirectoryStamp ([IO.DirectoryInfo]::new($dir.path))) -ceq $dir.stamp) 'same protected selected root metadata and post-access'
            $dir.row.repeat=$true
        }catch{$result.status='HOLD';$dir.row.repeat=$false;if($null -eq $result.postFailure){$result.postFailure=[ordered]@{role=$dir.role;hresult=[int]$_.Exception.HResult}}}
    }
    if($null -ne $manifestStream){
        try{
            if($null -ne $manifestBytes){
                [byte[]]$repeatManifest=Get-ProbeManifestBody $manifestStream
                Assert-ProbePredicate ((Get-ProbeStamp ([IO.FileInfo]::new($manifestPath))) -ceq $manifestStamp -and
                    [Convert]::ToBase64String($repeatManifest) -ceq [Convert]::ToBase64String($manifestBytes)) 'same held exact manifest post-body'
                Assert-ProbeAncestor $manifestPath
                $result.manifestRepeat=$true
            }
        }catch{$result.status='HOLD';if($null -eq $result.postFailure){$result.postFailure=[ordered]@{role='manifest';hresult=[int]$_.Exception.HResult}}}
        finally{$manifestStream.Dispose()}
    }
    if($null -ne $manifestDocument){$manifestDocument.Dispose()}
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
Assert-ProbePredicate ($json.Length -gt 0 -and [Text.Encoding]::UTF8.GetByteCount($json) -le 131072) 'bounded typed probe receipt'
'FLITZ_LZMS_WINTRUST_STATUS_STOCK_TOOLCHAIN_METADATA '+$json
if($result.status -cne 'OBSERVED_STATUS_ONLY_VERIFIER_STOCK_TOOLCHAIN_METADATA_ONLY'){
    throw [InvalidOperationException]::new('fixed status-only toolchain stock metadata HOLD')
}
