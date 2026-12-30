# Original fixed Windows AMD64 compile-only engineering source.
# First-party StageA named metadata primitives retained from their existing lineage.
# Exact pinned source composition required; no link, native runtime or release.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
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
function Get-AbiExpectedPath([string]$role) {
    $ps = 'C:\Program Files\PowerShell\7'
    $vc = 'C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025'
    $sdk = 'C:\Program Files (x86)\Windows Kits\10'
    $paths = [ordered]@{
        PWSH = ($ps + '\pwsh.exe')
        SMA = ($ps + '\System.Management.Automation.dll')
        CL = ($vc + '\bin\Hostx64\x64\cl.exe')
        C1XX = ($vc + '\bin\Hostx64\x64\c1xx.dll')
        C2 = ($vc + '\bin\Hostx64\x64\c2.dll')
        C1_DLL = ($vc + '\bin\Hostx64\x64\c1.dll')
        MSPDB = ($vc + '\bin\Hostx64\x64\mspdb140.dll')
        WINDOWS = ($sdk + '\Include\10.0.26100.0\um\Windows.h')
        WINTERNL = ($sdk + '\Include\10.0.26100.0\um\winternl.h')
        ACLAPI = ($sdk + '\Include\10.0.26100.0\um\aclapi.h')
        FILEAPI = ($sdk + '\Include\10.0.26100.0\um\fileapi.h')
        SDKDDKVER = ($sdk + '\Include\10.0.26100.0\shared\sdkddkver.h')
        SDK_LICENSE = ($sdk + '\Licenses\10.0.26100.0\sdk_license.rtf')
        SDK_NOTICES = ($sdk + '\Licenses\10.0.26100.0\sdk_third_party_notices.rtf')
        WINBASE = ($sdk + '\Include\10.0.26100.0\um\winbase.h')
        MINWINBASE = ($sdk + '\Include\10.0.26100.0\um\minwinbase.h')
        WINNT = ($sdk + '\Include\10.0.26100.0\um\winnt.h')
        HANDLEAPI = ($sdk + '\Include\10.0.26100.0\um\handleapi.h')
        NTSTATUS = ($sdk + '\Include\10.0.26100.0\shared\ntstatus.h')
        SECURITYBASEAPI = ($sdk + '\Include\10.0.26100.0\um\securitybaseapi.h')
        PROCESSTHREADSAPI = ($sdk + '\Include\10.0.26100.0\um\processthreadsapi.h')
        CSTDDEF = ($vc + '\include\cstddef')
        CSTDINT = ($vc + '\include\cstdint')
        TYPE_TRAITS = ($vc + '\include\type_traits')
        BIT = ($vc + '\include\bit')
        CLIMITS = ($vc + '\include\climits')
    }
    Need ($paths.Contains($role)) 'ROLE_ROSTER'
    return $paths[$role]
}
function Get-AbiStockRoster {
    return ,@(
        [ordered]@{role='PWSH';path='C:\Program Files\PowerShell\7\pwsh.exe';
            bytes=301344L;sha='d654a4b483453f5dde56c8529100387e3996023dce1c4b414156fdc0cc44b734';git1='';
            git256='';version='';cap=67108864L;peKind='NONE'},
        [ordered]@{role='SMA';path='C:\Program Files\PowerShell\7\System.Management.Automation.dll';
            bytes=19674936L;sha='f650c1e47a91991bb2abea37f1cbd3bc73c17d28c096d91f25896f37e0c34fcf';git1='';
            git256='';version='';cap=67108864L;peKind='NONE'},
        [ordered]@{role='CL';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\cl.exe';
            bytes=784232L;sha='d8c46a127d398eba987caecda686ec54f8563774535d364a784aaffac7daadee';git1='';
            git256='';version='19.52.37032.0';cap=67108864L;peKind='EXE'},
        [ordered]@{role='C1XX';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c1xx.dll';
            bytes=12583264L;sha='b81dee743af12f5447d091b132a15613e3ab28aeae69b3c16c708101a7926691';git1='';
            git256='';version='19.52.37032.0';cap=67108864L;peKind='DLL'},
        [ordered]@{role='C2';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c2.dll';
            bytes=12683576L;sha='edec5bd39cd78cf31137e7a387f94753dc69b5a1ed5a16725a61aa1bfbe67580';git1='';
            git256='';version='19.52.37032.0';cap=67108864L;peKind='DLL'},
        [ordered]@{role='C1_DLL';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c1.dll';
            bytes=3511608L;sha='afc642f7f1f8aa0b872ce021ad5539689425f2b6a8338bdf017063d069ea1f14';git1='';
            git256='';version='';cap=67108864L;peKind='DLL'},
        [ordered]@{role='MSPDB';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\mspdb140.dll';
            bytes=394552L;sha='5c9ff582676e863ce621c03c38fe7da512de6e57d4e2a5662c96bfa5dc30af65';git1='';
            git256='';version='14.52.37032.0';cap=67108864L;peKind='DLL'},
        [ordered]@{role='WINDOWS';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\Windows.h';
            bytes=7511L;sha='b337d661d03a4abefb7b86a2742ce1ad5d19b57cd8b858bd13e7bbcc1dbeeaaa';git1='1c3b55ad5fc4d69d39bdc5b53fa47d48722bcf23';
            git256='16ea3ad7f8717476bbef09f8726af8b7a241711440693e2dccf3c968f07d4f44';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='WINTERNL';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\winternl.h';
            bytes=30360L;sha='a43424486349c38f697c009512dfe4eb8fca733d7665afab42f50752170b9785';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='ACLAPI';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\aclapi.h';
            bytes=21344L;sha='963251e7ffd638a9e93e60e22b0ee95abf858e846dcc49d6b1df61ae0c59270b';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='FILEAPI';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\fileapi.h';
            bytes=40460L;sha='f8927178c75de487c0e57f044a215e455522bf6eaa0b660421be09cd06ae05a1';git1='8b41fa60ce5b6bc114acbdab9299947d7c71031b';
            git256='42e308c4e0f060a89fce713af6db6fa833ac1d3863fe28e57fe66852b8c907ae';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='SDKDDKVER';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared\sdkddkver.h';
            bytes=11565L;sha='2472140e0a4d56595743bb74002a51aee9b58667bd178fc43742e19debfeb774';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='SDK_LICENSE';path='C:\Program Files (x86)\Windows Kits\10\Licenses\10.0.26100.0\sdk_license.rtf';
            bytes=248573L;sha='0f4a26ac9dc50066f8a1bfeaaf3f092d1b9e4791df5487b9f3c31e7c3dc4d7f5';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='SDK_NOTICES';path='C:\Program Files (x86)\Windows Kits\10\Licenses\10.0.26100.0\sdk_third_party_notices.rtf';
            bytes=22279L;sha='ebb6640a8246b39b70322c5cec9aad7a71e86ea7b86c9c604d3a7f3ff1b30e89';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='WINBASE';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\winbase.h';
            bytes=272738L;sha='1e27239cda673a4b6c8f4295a3a0a8c3b87892eb7a593922eb11e0f22e602318';git1='5c732f8f2691a0425c458a238fdb86e9fb6a8fc9';
            git256='64a280a3f22b9664872a17e4c5e6b90726c816a2d1ae0b85f3490e64a781d33c';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='MINWINBASE';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\minwinbase.h';
            bytes=13973L;sha='7d1408f4b8eeba96ae45892209132258cde80cab6dab192b4cceea591972c78b';git1='f45ca72379477d76da22039031ddc485daebad73';
            git256='95f5a4b038e7356a135edf01ff16b8940c4b713cb278f8c9a9372add5a05c807';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='WINNT';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\winnt.h';
            bytes=904340L;sha='797b974b2c95697bcb28a4c1d7ca33d9b0be602b4e0b28118fb1edf770d82d21';git1='a781eac08a6e16642328de94dbed961d321b5070';
            git256='814f62989f48d4c9289ec295bbb52f0a1909f95168a9b866178966d0ecb77576';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='HANDLEAPI';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\handleapi.h';
            bytes=2578L;sha='c967fdf1a98e4ce8d501dae26b905f6452173b2be1c25e6aa2e5eeae415369cc';git1='0036bec591ae8ebeb7ca23046a41561faa6b74da';
            git256='a156e05d2b8a09078284e60fcf0d619f3a3491d283e7c579eb3118525365df25';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='NTSTATUS';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared\ntstatus.h';
            bytes=708572L;sha='966271a59c8af0ebf21c53c9dbd4588de16565bb4cf92799a7f7c9272e43d1b2';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='SECURITYBASEAPI';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\securitybaseapi.h';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='PROCESSTHREADSAPI';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\processthreadsapi.h';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='CSTDDEF';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include\cstddef';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='CSTDINT';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include\cstdint';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='TYPE_TRAITS';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include\type_traits';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='BIT';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include\bit';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'},
        [ordered]@{role='CLIMITS';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include\climits';
            bytes=0L;sha='';git1='';
            git256='';version='';cap=2097152L;peKind='NONE'}
    )
}
function Get-AbiStockDirectoryRoster {
    return ,@(
        [ordered]@{role='VC_BIN';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64'},
        [ordered]@{role='VC_INCLUDE';path='C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\include'},
        [ordered]@{role='SDK_BIN';path='C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64'},
        [ordered]@{role='SDK_UCRT';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\ucrt'},
        [ordered]@{role='SDK_SHARED';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared'},
        [ordered]@{role='SDK_UM';path='C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um'}
    )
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
    Need ((Test-StockPath $Path) -and $script:state.markCalls -lt 800000L) 'MARK_CAP'
    $script:state.markCalls++
    $item = Microsoft.PowerShell.Management\Get-Item -LiteralPath $Path -Force -ErrorAction Stop
    Need ($null -ne $item -and (Exact $item.FullName $Path) -and
        $item.PSIsContainer -eq $Directory) 'NAMED_KIND'
    $attributes = [long]$item.Attributes
    Need (($attributes -band 0x455640L) -eq 0L) 'NAMED_ATTR'
    if (!$Directory) {
        $link = $item.PSObject.Properties['LinkType']
        Need ($null -ne $link -and [string]::IsNullOrEmpty([string]$link.Value)) 'NAMED_ALIAS'
    }
    $acl = Microsoft.PowerShell.Security\Get-Acl -LiteralPath $Path -ErrorAction Stop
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
        $cpu = @(CimCmdlets\Get-CimInstance -ClassName Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'" -OperationTimeoutSec 5 -ErrorAction Stop)
        $os = @(CimCmdlets\Get-CimInstance -ClassName Win32_OperatingSystem -OperationTimeoutSec 5 -ErrorAction Stop)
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

# Original direct compile-only engineering actor, source draft.
# Existing first-party pure contract and fixed StageA metadata helpers precede
# this module in the exact hashed script composition. No default, link, or
# runtime admission. Stock receipt unqualified is an unconditional early HOLD.
$script:state=[ordered]@{
    phase='AUTHORITY'; unknown=$false; childActive=$false; capture=$null; digestSlot=$null
    enumSlot=$null; directoryReservation=$null; held=[Collections.Generic.List[object]]::new(2107)
    byPath=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
    children=[Collections.Generic.List[object]]::new(8); markCalls=0L; hashReads=0L; hashBytes=0L
    fixedBytes=0L; sourceBytes=0L; jsonBytes=0L; objectBytes=0L; readsKnown=0L
    sourceHeld=0; fixedHeld=0; outputHeld=0; dynamicHeld=0; knownClose=0
    directCount=0; childKnown=0; completed=0; rawIncludes=0; projectIncludes=0; directRequired=0
    stockOccurrences=0; stockRepeats=0; stockUniqueByTu=0; aggregateChildOut=0L
    stockUnion=$null; stockDirs=$null; expectedRoot=$null; outRoot=$null; scratchRoot=$null; arenaChain=$null
    retirementAttempted=$false; lastExit=-1; lastOutBytes=0; lastErrBytes=0; receipts=[Collections.Generic.List[object]]::new(8)
    start=[Diagnostics.Stopwatch]::StartNew(); failureClass='KNOWN_HOLD'; stockReady=$false
}
function Assert-AbiStageATime {
    Need ($script:state.start.ElapsedMilliseconds -lt 1500000L) 'ACTOR_DEADLINE'
}
function Assert-Compile8Idle {
    Need (!$script:state.unknown -and !$script:state.childActive -and
        $null-eq$script:state.digestSlot -and $null-eq$script:state.enumSlot -and
        $null-eq$script:state.directoryReservation -and $null-eq$script:state.capture -and
        $null-eq$script:ZipCompile8JsonOwner) 'OWNER_STATE'
    Assert-AbiStageATime
}
function Get-Compile8LocalPath([string]$Path) {
    Need ((Test-ZipCompile8LexicalPath $Path) -or $Path-cmatch'\A[A-Z]:\\\z') 'PATH_LEXICAL'
    Need ((Exact ([IO.Path]::GetFullPath($Path)) $Path) -and $Path.Length-le240) 'PATH_LEXICAL'
    return $Path
}
function Get-Compile8LocalMark([string]$Path,[bool]$Directory) {
    Assert-AbiStageATime
    Need ($script:state.markCalls-lt800000L) 'MARK_CAP'
    $script:state.markCalls++
    $path=Get-Compile8LocalPath $Path
    $item=Microsoft.PowerShell.Management\Get-Item -LiteralPath $path -Force -ErrorAction Stop
    Need ($null-ne$item -and (Exact $item.FullName $path) -and $item.PSIsContainer-eq$Directory -and
        ([long]$item.Attributes-band0x455640L)-eq0L) 'NAMED_KIND'
    [long]$extent=0;[long]$modified=0
    if(!$Directory){
        $link=$item.PSObject.Properties['LinkType']
        Need ($null-ne$link -and [string]::IsNullOrEmpty([string]$link.Value)) 'NAMED_ALIAS'
        $extent=[long]$item.Length;$modified=[long]$item.LastWriteTimeUtc.Ticks
        Need ($extent-ge0L) 'NAMED_EXTENT'
    }
    # Directory mtime can legitimately change when private generated files are
    # created. It is not part of this separately scoped ordinary named mark.
    return [ordered]@{path=$path;directory=$Directory;bytes=$extent;modified=$modified;
        created=[long]$item.CreationTimeUtc.Ticks;attributes=[long]$item.Attributes}
}
function Test-Compile8LocalMarkEquality($A,$B) {
    return ((Exact $A.path $B.path) -and $A.directory-eq$B.directory -and
        $A.bytes-eq$B.bytes -and $A.modified-eq$B.modified -and
        $A.created-eq$B.created -and $A.attributes-eq$B.attributes)
}
function Get-Compile8LocalChain([string]$Path) {
    $p=Get-Compile8LocalPath $Path
    $result=[Collections.Generic.List[object]]::new(33)
    $prefix=$p.Substring(0,3)
    $result.Add((Get-Compile8LocalMark $prefix $true))
    if($p.Length-gt3){
        $parts=$p.Substring(3).Split('\')
        Need ($parts.Count-le32) 'CHAIN_CAP'
        foreach($part in $parts){
            $prefix=[IO.Path]::Combine($prefix,$part)
            $result.Add((Get-Compile8LocalMark $prefix $true))
        }
    }
    Need ((Exact $prefix $p) -and $result.Count-ge1 -and $result.Count-le33) 'CHAIN_PATH'
    return ,$result.ToArray()
}
function Confirm-Compile8LocalChain($Before) {
    Need ($Before.Count-ge1 -and $Before.Count-le33) 'CHAIN_CAP'
    $after=Get-Compile8LocalChain $Before[-1].path
    Need ($before.Count-eq$after.Count) 'CHAIN_REPEAT'
    for($i=0;$i-lt$Before.Count;$i++){
        Need (Test-Compile8LocalMarkEquality $Before[$i] $after[$i]) 'CHAIN_REPEAT'
    }
}
function Assert-Compile8NtfsVolume([string]$Path) {
    $p=Get-Compile8LocalPath $Path
    $d=[IO.DriveInfo]::new($p.Substring(0,3))
    Need ($d.IsReady -and $d.DriveType-eq[IO.DriveType]::Fixed -and
        (Exact $d.DriveFormat 'NTFS') -and (Exact $d.Name $p.Substring(0,3)) -and
        $d.AvailableFreeSpace-ge2147483648L) 'HOST_VOLUME'
}
function Get-Compile8NamedRole([string]$Path,[string]$Kind,[long]$Cap) {
    Assert-Compile8Idle
    Need ($Kind-cin@('SOURCE','FIXED','DYNAMIC','JSON','OBJ') -and $Cap-ge1 -and $Cap-le67108864L) 'ROLE_KIND'
    $p=Get-Compile8LocalPath $Path
    $parent=[IO.Path]::GetDirectoryName($p)
    Need (![string]::IsNullOrEmpty($parent)) 'ROLE_PARENT'
    $stock=$Kind-cin@('FIXED','DYNAMIC')
    if($stock){
        $parents=Get-StockChain $parent
        Need $parents[-1].fence 'STOCK_PARENT_ACL'
        $mark=Get-StockMark $p $false
        Need $mark.fence 'STOCK_FILE_ACL'
    }else{
        $parents=Get-Compile8LocalChain $parent
        $mark=Get-Compile8LocalMark $p $false
    }
    Need ($mark.bytes-ge0L -and $mark.bytes-le$Cap -and
        ($mark.bytes-gt0L -or $Kind-ceq'DYNAMIC')) 'ROLE_EXTENT'
    return [pscustomobject]@{path=$p;kind=$Kind;stock=$stock;parents=$parents;mark=$mark;cap=$Cap;
        stream=$null;pin=$null;closed=$false;slotReserved=$false}
}
function Confirm-Compile8NamedMark($Role) {
    Assert-AbiStageATime
    if($Role.stock){
        Assert-StockChainRepeat $Role.parents
        Need (Test-EqualMark $Role.mark (Get-StockMark $Role.path $false)) 'HELD_MARK'
    }else{
        Confirm-Compile8LocalChain $Role.parents
        Need (Test-Compile8LocalMarkEquality $Role.mark (Get-Compile8LocalMark $Role.path $false)) 'HELD_MARK'
    }
}
function Test-Compile8Pin($A,$B) {
    return ($null-ne$A -and $null-ne$B -and $A.bytes-eq$B.bytes -and
        (Exact $A.sha256 $B.sha256) -and (Exact $A.git1 $B.git1) -and (Exact $A.git256 $B.git256))
}
function Get-Compile8HeldPin($Role,[bool]$Capture) {
    Assert-Compile8Idle
    $script:state.unknown=$true
    Need ($Role.slotReserved -and !$Role.closed -and $Role.stream-is[IO.FileStream] -and
        $Role.stream.CanRead -and !$Role.stream.CanWrite -and $Role.stream.CanSeek -and
        (Exact $Role.stream.Name $Role.path) -and $Role.stream.Length-eq$Role.mark.bytes) 'ROLE_STREAM'
    Confirm-Compile8NamedMark $Role
    $script:state.unknown=$false
    [long]$extent=$Role.mark.bytes
    Need ($extent-ge0L -and $extent-le$Role.cap -and
        $script:state.hashReads-lt40000L -and $extent-le(4294967296L-$script:state.hashBytes)) 'READ_WORK_CAP'
    Need (!$Capture -or ($Role.kind-cin@('JSON','OBJ') -and $extent-gt0L -and $extent-le16777216L)) 'CAPTURE_SCOPE'
    $script:state.unknown=$true
    Confirm-Compile8NamedMark $Role
    $slot=[ordered]@{role=$Role;hashes=[Collections.Generic.List[object]]::new(3);
        buffer=$null;capture=$null;reserved=0;digestClose=0}
    $script:state.digestSlot=$slot
    $script:state.hashBytes+=$extent;$script:state.hashReads++
    $slot.buffer=[byte[]]::new(65536)
    if($Capture){$slot.capture=[byte[]]::new([int]$extent)}
    foreach($alg in @([Security.Cryptography.HashAlgorithmName]::SHA256,
            [Security.Cryptography.HashAlgorithmName]::SHA1,[Security.Cryptography.HashAlgorithmName]::SHA256)){
        Assert-AbiStageATime
        $slot.reserved++
        $h=[Security.Cryptography.IncrementalHash]::CreateHash($alg)
        $slot.hashes.Add($h)
        Need ($h-is[Security.Cryptography.IncrementalHash]) 'HASH_OWNER'
    }
    [byte[]]$head=[Text.Encoding]::ASCII.GetBytes(
        'blob '+$extent.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0)
    $slot.hashes[1].AppendData($head);$slot.hashes[2].AppendData($head)
    $Role.stream.Position=0L
    [long]$at=0
    while($at-lt$extent){
        Assert-AbiStageATime
        [int]$want=[int][Math]::Min(65536L,$extent-$at)
        [int]$got=$Role.stream.Read($slot.buffer,0,$want)
        Need ($got-ge1 -and $got-le$want) 'ROLE_READ'
        foreach($h in $slot.hashes){$h.AppendData($slot.buffer,0,$got)}
        if($Capture){[Array]::Copy($slot.buffer,0,$slot.capture,[int]$at,$got)}
        $at+=$got
        Assert-AbiStageATime
    }
    Need ($at-eq$extent -and $Role.stream.ReadByte()-eq-1 -and
        $Role.stream.Length-eq$extent -and $Role.stream.Position-eq$extent) 'ROLE_EOF'
    $pin=[ordered]@{bytes=$extent;sha256='';git1='';git256=''}
    $keys=@('sha256','git1','git256')
    for($i=0;$i-lt3;$i++){
        Assert-AbiStageATime
        [byte[]]$d=$slot.hashes[$i].GetHashAndReset()
        $expected=if($i-eq1){20}else{32}
        Need ($d.Length-eq$expected) 'HASH_SHAPE'
        $pin[$keys[$i]]=[Convert]::ToHexString($d).ToLowerInvariant()
    }
    for($i=2;$i-ge0;$i--){
        Assert-AbiStageATime
        $slot.hashes[$i].Dispose()
        $slot.hashes[$i]=$null
        $slot.digestClose++
        Assert-AbiStageATime
    }
    Need ($slot.reserved-eq3 -and $slot.digestClose-eq3) 'HASH_CLOSE'
    Confirm-Compile8NamedMark $Role
    if($Capture){
        Need ((Hex $slot.capture)-ceq$pin.sha256) 'CAPTURE_PIN'
        $script:state.capture=$slot.capture
    }
    [Array]::Clear($slot.buffer)
    $slot.buffer=$null;$slot.capture=$null
    $script:state.digestSlot=$null
    $script:state.readsKnown++
    $script:state.unknown=$false
    return $pin
}
function Open-Compile8NamedRole($Role,$Expected) {
    Assert-Compile8Idle
    Need ($script:state.held.Count-lt2107 -and !$script:state.byPath.ContainsKey($Role.path) -and
        !$Role.slotReserved -and $null-eq$Role.stream) 'ROLE_ROSTER'
    $extent=$Role.mark.bytes
    if($null-ne$Expected){Need ($extent-eq$Expected.bytes) 'ROLE_EXPECTED_EXTENT'}
    switch -CaseSensitive ($Role.kind){
        'SOURCE' { Need ($script:state.sourceHeld-lt17 -and $extent-le(248852L-$script:state.sourceBytes)) 'SOURCE_CAP';$script:state.sourceBytes+=$extent;$script:state.sourceHeld++ }
        'FIXED' { Need ($script:state.fixedHeld-lt26 -and $extent-le(66897869L-$script:state.fixedBytes)) 'STOCK_CAP';$script:state.fixedBytes+=$extent;$script:state.fixedHeld++ }
        'DYNAMIC' { Need ($script:state.dynamicHeld-lt2048 -and $null-ne$script:state.stockUnion.pending) 'STOCK_CAP';$script:state.dynamicHeld++ }
        'JSON' { Need ($extent-le(16777216L-$script:state.jsonBytes) -and $script:state.outputHeld-lt16) 'OUTPUT_CAP';$script:state.jsonBytes+=$extent;$script:state.outputHeld++ }
        'OBJ' { Need ($extent-le(134217728L-$script:state.objectBytes) -and $script:state.outputHeld-lt16) 'OUTPUT_CAP';$script:state.objectBytes+=$extent;$script:state.outputHeld++ }
        default { throw 'ROLE_KIND' }
    }
    $script:state.held.Add($Role)
    $script:state.byPath.Add($Role.path,$Role)
    $Role.slotReserved=$true
    $script:state.unknown=$true
    Confirm-Compile8NamedMark $Role
    $Role.stream=[IO.File]::Open($Role.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    Need ($Role.stream-is[IO.FileStream] -and $Role.stream.CanRead -and !$Role.stream.CanWrite -and
        $Role.stream.CanSeek -and (Exact $Role.stream.Name $Role.path) -and
        $Role.stream.Length-eq$Role.mark.bytes) 'ROLE_STREAM'
    Confirm-Compile8NamedMark $Role
    $script:state.unknown=$false
    $Role.pin=Get-Compile8HeldPin $Role $false
    $again=Get-Compile8HeldPin $Role $false
    if(!(Test-Compile8Pin $Role.pin $again)){
        $script:state.unknown=$true;throw 'HELD_PIN_CHANGED'
    }
    if($null-ne$Expected){Need (Test-Compile8Pin $Role.pin $Expected) 'ROLE_EXPECTED_PIN'}
}
function Confirm-Compile8HeldRole($Role) {
    $pin=Get-Compile8HeldPin $Role $false
    if(!(Test-Compile8Pin $Role.pin $pin)){
        $script:state.unknown=$true;throw 'HELD_PIN_CHANGED'
    }
}
function Read-Compile8OutputBody($Role) {
    $pin=Get-Compile8HeldPin $Role $true
    if(!(Test-Compile8Pin $Role.pin $pin)){
        $script:state.unknown=$true;throw 'HELD_PIN_CHANGED'
    }
    Need ($script:state.capture-is[byte[]] -and
        $script:state.capture.LongLength-eq$Role.pin.bytes) 'CAPTURE_SCOPE'
    return ,$script:state.capture
}
function Complete-Compile8OutputCapture {
    Need (!$script:state.unknown -and $null-eq$script:ZipCompile8JsonOwner -and
        $null-ne$script:state.capture) 'CAPTURE_SCOPE'
    # Synchronous parsing completed, no retained parser owner.
    [Array]::Clear($script:state.capture)
    $script:state.capture=$null
}

function Assert-Compile8Absent([string]$Path) {
    $absent=$false
    try {
        $null=Microsoft.PowerShell.Management\Get-Item -LiteralPath $Path -Force -ErrorAction Stop
    } catch {
        if($_.Exception-is[System.Management.Automation.ItemNotFoundException] -and
            $_.CategoryInfo.Category-eq[System.Management.Automation.ErrorCategory]::ObjectNotFound){
            $absent=$true
        }else{throw 'PRIVATE_ABSENCE_UNKNOWN'}
    }
    Need $absent 'PRIVATE_EXISTS'
}
function Initialize-Compile8PrivateRoot {
    Assert-Compile8Idle
    $temp=Get-Compile8LocalPath ([Environment]::GetEnvironmentVariable('RUNNER_TEMP'))
    # This is an exact proposed standard hosted runner root, not a local-user
    # temp fallback. A different image/profile or temp root refuses.
    Need (Exact $temp 'D:\a\_temp') 'PRIVATE_ROOT'
    Assert-Compile8NtfsVolume $temp
    $parents=Get-Compile8LocalChain $temp
    $id=[Environment]::GetEnvironmentVariable('GITHUB_RUN_ID')
    $attempt=[Environment]::GetEnvironmentVariable('GITHUB_RUN_ATTEMPT')
    Need ($id-cmatch'\A[1-9][0-9]{0,19}\z' -and (Exact $attempt '1')) 'PRIVATE_EVENT'
    $root=Get-Compile8LocalPath ([IO.Path]::Combine($temp,('flitzzip-clean-compile8-'+$id+'-'+$attempt)))
    $out=Get-Compile8LocalPath ([IO.Path]::Combine($root,'output'))
    $scratch=Get-Compile8LocalPath ([IO.Path]::Combine($root,'scratch'))
    Confirm-Compile8LocalChain $parents
    Assert-Compile8Absent $root
    foreach($path in @($root,$out,$scratch)){
        Assert-AbiStageATime
        $parent=[IO.Path]::GetDirectoryName($path)
        $chain=Get-Compile8LocalChain $parent
        Assert-Compile8Absent $path
        $script:state.directoryReservation=[ordered]@{path=$path;result=$null;chain=$chain}
        $script:state.unknown=$true
        $script:state.directoryReservation.result=Microsoft.PowerShell.Management\New-Item -ItemType Directory -Path $path -ErrorAction Stop
        Need ($script:state.directoryReservation.result-is[IO.DirectoryInfo] -and
            (Exact $script:state.directoryReservation.result.FullName $path)) 'PRIVATE_CREATE'
        Confirm-Compile8LocalChain $chain
        $null=Get-Compile8LocalChain $path
        $script:state.directoryReservation=$null
        $script:state.unknown=$false
    }
    $script:state.expectedRoot=$root
    $script:state.outRoot=$out
    $script:state.scratchRoot=$scratch
    $script:state.arenaChain=Get-Compile8LocalChain $out
}
function Assert-Compile8OutputRoster([int]$Completed) {
    Assert-Compile8Idle
    Need ($Completed-ge0 -and $Completed-le8 -and $null-ne$script:state.arenaChain) 'OUTPUT_ROSTER'
    $wanted=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    for($i=1;$i-le$Completed;$i++){
        $stem='zip-clean-'+$i.ToString('D2',[Globalization.CultureInfo]::InvariantCulture)
        Need ($wanted.Add($stem+'.obj') -and $wanted.Add($stem+'.json')) 'OUTPUT_ROSTER'
    }
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $script:state.unknown=$true
    Confirm-Compile8LocalChain $script:state.arenaChain
    $script:state.unknown=$true
    foreach($role in $script:state.held){
        if($role.kind-cin@('SOURCE','FIXED')){Confirm-Compile8NamedMark $role}
    }
    $script:state.unknown=$false
    $slot=[ordered]@{owner=$null;attempted=$true;knownClose=$false}
    $script:state.enumSlot=$slot
    $slot.owner=[IO.Directory]::EnumerateFileSystemEntries($script:state.outRoot).GetEnumerator()
    Need ($null-ne$slot.owner -and $slot.owner-is[IDisposable]) 'OUTPUT_ENUM_OWNER'
    $bad=$false;$eof=$false
    for($i=0;$i-le$wanted.Count;$i++){
        Assert-AbiStageATime
        $more=$slot.owner.MoveNext()
        if(!$more){$eof=$true;break}
        if($i-ge$wanted.Count -or $slot.owner.Current-isnot[string]){$bad=$true;break}
        $p=$slot.owner.Current
        # Reject any unexpected name before observing it as a file or directory.
        if(!(Test-ZipCompile8LexicalPath $p) -or
            !(Exact ([IO.Path]::GetDirectoryName($p)) $script:state.outRoot)){$bad=$true;break}
        $name=[IO.Path]::GetFileName($p)
        if(!$wanted.Contains($name) -or !$seen.Add($name)){$bad=$true;break}
        $null=Get-Compile8LocalMark $p $false
    }
    Assert-AbiStageATime
    $slot.owner.Dispose()
    $slot.knownClose=$true;$slot.owner=$null
    $script:state.enumSlot=$null
    Confirm-Compile8LocalChain $script:state.arenaChain
    $script:state.unknown=$false
    if($bad -or !$eof -or !$seen.SetEquals($wanted)){
        $script:state.failureClass='OUTPUT_UNEXPECTED_RETAINED'
        throw 'OUTPUT_ROSTER'
    }
}
function Get-Compile8ExactVector($Command,[string[]]$Includes,[int]$Ordinal) {
    Need ($Ordinal-ge1 -and $Ordinal-le8 -and $Command.ordinal-eq$Ordinal -and
        $Includes.Count-eq7 -and $Command.argvTemplate.Count-eq27) 'DIRECT_VECTOR'
    $prefix=@('/nologo','/c','/TP','/std:c++20','/EHsc','/permissive-','/W4','/WX','/utf-8','/MD','/X',
        '/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/DWINVER=0x0A00','/DNTDDI_VERSION=NTDDI_WIN11_GE')
    $stem='zip-clean-'+$Ordinal.ToString('D2',[Globalization.CultureInfo]::InvariantCulture)
    Need ((Exact $Command.objectLeaf ($stem+'.obj')) -and
        (Exact $Command.dependencyLeaf ($stem+'.json'))) 'DIRECT_LEAVES'
    $src=Get-Compile8LocalPath $Command.source
    Need ($script:state.byPath.ContainsKey($src) -and
        (Exact $script:state.byPath[$src].path $src) -and
        $script:state.byPath[$src].kind-ceq'SOURCE' -and $src.EndsWith('.cpp',[StringComparison]::Ordinal)) 'DIRECT_SOURCE'
    $obj=[IO.Path]::Combine($script:state.outRoot,$Command.objectLeaf)
    $deps=[IO.Path]::Combine($script:state.outRoot,$Command.dependencyLeaf)
    $vec=[Collections.Generic.List[string]]::new(27)
    foreach($flag in $prefix){$vec.Add($flag)}
    foreach($include in $Includes){$vec.Add('/I'+$include)}
    $vec.Add('/Fo'+$obj);$vec.Add('/sourceDependencies');$vec.Add($deps);$vec.Add($src)
    Need ($vec.Count-eq27) 'DIRECT_ARGC'
    for($i=0;$i-lt27;$i++){
        $expect=$Command.argvTemplate[$i].Replace('{ownedOut}',$script:state.outRoot)
        Need (Exact $vec[$i] $expect) 'DIRECT_VECTOR'
    }
    return [pscustomobject]@{ordinal=$Ordinal;argv=$vec.ToArray();obj=$obj;deps=$deps;source=$src}
}
function Assert-Compile8ChildTime($Watch) {
    Assert-AbiStageATime
    Need ($Watch.ElapsedMilliseconds-lt120000L) 'CHILD_DEADLINE'
}
function Invoke-Compile8Direct($Vector,[string]$Cl,[string]$Bin,[string]$SdkBin) {
    Assert-Compile8Idle
    Need ($script:state.stockReady -and $script:state.directCount-eq$script:state.completed -and
        $script:state.directCount-lt8 -and $Vector.ordinal-eq($script:state.directCount+1) -and
        $Vector.argv.Count-eq27 -and $script:state.byPath.ContainsKey($Cl) -and
        (Exact $script:state.byPath[$Cl].path $Cl) -and
        $script:state.byPath[$Cl].kind-ceq'FIXED') 'DIRECT_AUTHORITY'
    # Source, named stock and private output chain checks precede child birth.
    $capacity=Get-AbiHostedCapacity
    Assert-Compile8NtfsVolume 'C:\'
    Assert-Compile8NtfsVolume $script:state.expectedRoot
    Confirm-Compile8LocalChain $script:state.arenaChain
    $slot=[ordered]@{ordinal=$Vector.ordinal;start=$null;process=$null;stdoutReader=$null;stderrReader=$null;
        states=[Collections.Generic.List[object]]::new(2);watch=[Diagnostics.Stopwatch]::StartNew()
        startAttempted=$false;natural=$false;exitKnown=$false;stdoutClosed=$false;stderrClosed=$false;
        processClosed=$false;knownClose=$false;exitCode=-1}
    $script:state.children.Add($slot)
    $script:state.childActive=$true;$script:state.unknown=$true
    foreach($i in 0,1){
        $slot.states.Add([ordered]@{stream=$null;task=$null;buffer=[byte[]]::new(262145);used=0;eof=$false})
    }
    Assert-Compile8ChildTime $slot.watch
    $slot.start=[Diagnostics.ProcessStartInfo]::new()
    $start=$slot.start
    $start.FileName=$Cl
    $start.WorkingDirectory=$script:state.scratchRoot
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.RedirectStandardError=$true
    $start.Environment.Clear()
    $variables=[ordered]@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';
        PATH=($Bin+';'+$SdkBin+';C:\Windows\System32;C:\Windows');
        TEMP=$script:state.scratchRoot;TMP=$script:state.scratchRoot;VSLANG='1033'}
    foreach($key in $variables.Keys){$start.Environment.Add($key,$variables[$key])}
    Need ($start.Environment.Count-eq7) 'DIRECT_ENVIRONMENT'
    foreach($arg in $Vector.argv){$start.ArgumentList.Add($arg)}
    Need ($start.ArgumentList.Count-eq27) 'DIRECT_ARGC'
    for($i=0;$i-lt27;$i++){Need (Exact $start.ArgumentList[$i] $Vector.argv[$i]) 'DIRECT_VECTOR'}
    Assert-Compile8ChildTime $slot.watch
    $slot.process=[Diagnostics.Process]::new();$p=$slot.process
    $p.StartInfo=$start
    Assert-Compile8ChildTime $slot.watch
    $slot.startAttempted=$true
    $script:state.directCount++
    Need ($p.Start()) 'CHILD_START'
    Assert-Compile8ChildTime $slot.watch
    $slot.stdoutReader=$p.StandardOutput
    Assert-Compile8ChildTime $slot.watch
    $slot.stderrReader=$p.StandardError
    Need ($null-ne$slot.stdoutReader -and $null-ne$slot.stderrReader -and
        ![Object]::ReferenceEquals($slot.stdoutReader,$slot.stderrReader)) 'CHILD_READERS'
    Assert-Compile8ChildTime $slot.watch
    $slot.states[0].stream=$slot.stdoutReader.BaseStream
    Assert-Compile8ChildTime $slot.watch
    $slot.states[1].stream=$slot.stderrReader.BaseStream
    Need ($null-ne$slot.states[0].stream -and $null-ne$slot.states[1].stream -and
        ![Object]::ReferenceEquals($slot.states[0].stream,$slot.states[1].stream)) 'CHILD_STREAMS'
    foreach($s in $slot.states){
        Assert-Compile8ChildTime $slot.watch
        Need ($s.buffer.Length-eq262145 -and $null-eq$s.task) 'CHILD_BUFFER'
        $s.task=$s.stream.ReadAsync($s.buffer,0,$s.buffer.Length)
        Assert-Compile8ChildTime $slot.watch
    }
    while($true){
        Assert-Compile8ChildTime $slot.watch
        foreach($s in $slot.states){
            Assert-Compile8ChildTime $slot.watch
            if($s.eof -or !$s.task.IsCompleted){continue}
            [int]$n=$s.task.GetAwaiter().GetResult()
            Assert-Compile8ChildTime $slot.watch
            Need ($n-ge0 -and $n-le($s.buffer.Length-$s.used)) 'CHILD_READ'
            if($n-eq0){$s.eof=$true;continue}
            $s.used+=$n
            Need ($s.used-le262144) 'CHILD_OUTPUT_CAP'
            $s.task=$s.stream.ReadAsync($s.buffer,$s.used,$s.buffer.Length-$s.used)
            Assert-Compile8ChildTime $slot.watch
        }
        Assert-Compile8ChildTime $slot.watch
        if($slot.states[0].eof -and $slot.states[1].eof -and $p.HasExited){break}
        [Threading.Thread]::Sleep(10)
    }
    Assert-Compile8ChildTime $slot.watch
    $signaled=$p.WaitForExit(0)
    Assert-Compile8ChildTime $slot.watch
    if(!$signaled){
        $remaining=[Math]::Min(120000L-$slot.watch.ElapsedMilliseconds,
            1500000L-$script:state.start.ElapsedMilliseconds)
        $bounded=[Math]::Min(250L,$remaining-1L)
        Need ($bounded-gt0L) 'CHILD_DEADLINE'
        $signaled=$p.WaitForExit([int]$bounded)
        Assert-Compile8ChildTime $slot.watch
    }
    Need ($signaled -and $slot.states[0].eof -and $slot.states[1].eof) 'CHILD_NATURAL'
    $slot.natural=$true
    Assert-Compile8ChildTime $slot.watch
    $slot.exitCode=$p.ExitCode
    $slot.exitKnown=$true
    Assert-Compile8ChildTime $slot.watch
    $slot.stdoutReader.Dispose();$slot.stdoutClosed=$true
    Assert-Compile8ChildTime $slot.watch
    $slot.stderrReader.Dispose();$slot.stderrClosed=$true
    Assert-Compile8ChildTime $slot.watch
    $p.Dispose();$slot.processClosed=$true
    Assert-Compile8ChildTime $slot.watch
    Need ($slot.natural -and $slot.exitKnown -and $slot.stdoutClosed -and
        $slot.stderrClosed -and $slot.processClosed) 'CHILD_CLOSE'
    $slot.knownClose=$true
    $script:state.childKnown++
    $out=$slot.states[0].used;$err=$slot.states[1].used
    Need ($out-ge0 -and $err-ge0 -and ($out+$err)-le(4194304L-$script:state.aggregateChildOut)) 'CHILD_OUTPUT_CAP'
    $script:state.aggregateChildOut+=$out+$err
    foreach($s in $slot.states){[Array]::Clear($s.buffer);$s.buffer=$null;$s.task=$null;$s.stream=$null}
    $slot.stdoutReader=$null;$slot.stderrReader=$null;$slot.process=$null;$slot.start=$null
    $script:state.childActive=$false;$script:state.unknown=$false
    return [pscustomobject]@{code=$slot.exitCode;outBytes=$out;errBytes=$err;
        natural=$true;knownClose=$true;maxCpu=$capacity.maxCpu;freeKiB=$capacity.freeKiB}
}

function Assert-Compile8Authority($Manifest) {
    $fixed=[ordered]@{
        GITHUB_ACTIONS='true';GITHUB_REPOSITORY='strmt7/FlitzZip';GITHUB_REPOSITORY_OWNER='strmt7';
        GITHUB_ACTOR='strmt7';GITHUB_TRIGGERING_ACTOR='strmt7';GITHUB_EVENT_NAME='push';
        GITHUB_REF='refs/heads/main';GITHUB_REF_TYPE='branch';GITHUB_RUN_ATTEMPT='1';
        GITHUB_SERVER_URL='https://github.com';GITHUB_API_URL='https://api.github.com';
        GITHUB_WORKFLOW_REF='strmt7/FlitzZip/.github/workflows/clean-readonly-win32-compile8-actual.yml@refs/heads/main';
        RUNNER_ENVIRONMENT='github-hosted';RUNNER_OS='Windows';RUNNER_ARCH='X64';
        ImageOS='win25-vs2026';ImageVersion='20261213.340.1';
        FLITZ_ZIP_COMPILE8_LIVE_PUBLIC='true';FLITZ_ZIP_COMPILE8_LIVE_CREATED='false';
        FLITZ_ZIP_COMPILE8_LIVE_DELETED='false';FLITZ_ZIP_COMPILE8_LIVE_FORCED='false';
        FLITZ_ZIP_COMPILE8_LIVE_NEUTRAL_SUCCESS='success';FLITZ_ZIP_COMPILE8_LIVE_SOURCE_SUCCESS='success'
    }
    foreach($key in $fixed.Keys){Need (Exact ([Environment]::GetEnvironmentVariable($key)) $fixed[$key]) 'EVENT_AUTHORITY'}
    $sha=[ordered]@{}
    foreach($key in @('GITHUB_SHA','GITHUB_WORKFLOW_SHA','FLITZ_ZIP_COMPILE8_LIVE_AFTER',
            'FLITZ_ZIP_COMPILE8_LIVE_BEFORE','FLITZ_ZIP_COMPILE8_LIVE_REQUIRED_PARENT')){
        $value=[Environment]::GetEnvironmentVariable($key)
        Need ($value-cmatch'\A[0-9a-f]{40}\z' -and $value-cne('0'*40)) 'EVENT_AUTHORITY'
        $sha.Add($key,$value)
    }
    Need ((Exact $sha.GITHUB_SHA $sha.GITHUB_WORKFLOW_SHA) -and
        (Exact $sha.GITHUB_SHA $sha.FLITZ_ZIP_COMPILE8_LIVE_AFTER) -and
        (Exact $sha.FLITZ_ZIP_COMPILE8_LIVE_BEFORE $sha.FLITZ_ZIP_COMPILE8_LIVE_REQUIRED_PARENT) -and
        !(Exact $sha.GITHUB_SHA $sha.FLITZ_ZIP_COMPILE8_LIVE_BEFORE)) 'EVENT_AUTHORITY'
    Need ([string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable('GH_TOKEN')) -and
        [string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable('GITHUB_TOKEN')) -and
        [Runtime.InteropServices.RuntimeInformation]::IsOSPlatform([Runtime.InteropServices.OSPlatform]::Windows) -and
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and
        [Environment]::OSVersion.Version.Build-eq26100 -and
        (Exact $PSVersionTable.PSEdition 'Core') -and (Exact ($PSVersionTable.PSVersion.ToString()) '7.6.11') -and
        $ExecutionContext.SessionState.LanguageMode-eq'FullLanguage' -and
        (Exact $PSHOME 'C:\Program Files\PowerShell\7')) 'HOST_PROFILE'
    $smaLocation=[System.Management.Automation.PSObject].Assembly.Location
    $processPath=[Environment]::ProcessPath
    Need (Test-AbiRuntimeProfile $processPath $smaLocation) 'HOST_PROFILE'
    Need ((Exact ([Environment]::GetEnvironmentVariable('GITHUB_WORKSPACE')) $Manifest.profile.workspace) -and
        (Exact $Manifest.profile.workspace 'D:\a\FlitzZip\FlitzZip')) 'WORKSPACE'
}
function Get-Compile8ExpectedPin($Row) {
    Need ($Row.Count-eq4 -and ($Row[0]-is[int] -or $Row[0]-is[long]) -and $Row[0]-ge1 -and
        $Row[1]-is[string] -and $Row[1]-cmatch'\A[0-9a-f]{64}\z' -and
        $Row[2]-is[string] -and $Row[2]-cmatch'\A[0-9a-f]{40}\z' -and
        $Row[3]-is[string] -and $Row[3]-cmatch'\A[0-9a-f]{64}\z') 'MANIFEST_PIN'
    return [ordered]@{bytes=[long]$Row[0];sha256=$Row[1];git1=$Row[2];git256=$Row[3]}
}
function Test-Compile8StockManifest($Manifest) {
    Need ($Manifest.schema-eq1 -and $Manifest.stageAStockRows.Count-eq26 -and
        $Manifest.sourceRoles.Count-eq17 -and $Manifest.commands.Count-eq8 -and
        $Manifest.projectRoots.Count-eq3 -and $Manifest.stockRoots.Count-eq4) 'MANIFEST_SHAPE'
    $base=Get-AbiStockRoster
    $missing=0
    [long]$bytes=0
    for($i=0;$i-lt26;$i++){
        $a=$base[$i];$b=$Manifest.stageAStockRows[$i]
        Need ($b.Count-eq9 -and (Exact $a.role $b.role) -and (Exact $a.path $b.path) -and
            (Exact $a.version $b.version) -and (Exact $a.peKind $b.peKind) -and
            $b.cap-eq$a.cap -and ($b.bytes-is[int] -or $b.bytes-is[long]) -and
            $b.bytes-ge0 -and $b.bytes-le$a.cap) 'MANIFEST_FIXED_ROLE'
        if($a.bytes-gt0L){
            Need ($b.bytes-eq$a.bytes -and (Exact $b.sha $a.sha) -and
                ((Exact $a.git1 '') -or (Exact $a.git1 $b.git1)) -and
                ((Exact $a.git256 '') -or (Exact $a.git256 $b.git256))) 'MANIFEST_PRIOR_PIN'
        }
        if($b.bytes-eq0L){
            Need ($a.bytes-eq0L -and (Exact $b.sha '') -and
                (Exact $b.git1 '') -and (Exact $b.git256 '')) 'MANIFEST_FIXED_ROLE'
            $missing++
        }else{
            Need ($b.sha-cmatch'\A[0-9a-f]{64}\z') 'MANIFEST_PRIOR_PIN'
            $bytes+=[long]$b.bytes
            Need ($bytes-le66897869L) 'STOCK_CAP'
        }
    }
    Need ($Manifest.qualifiedStageAReceipt-is[bool] -and
        ($Manifest.stageAObservedMissing-is[int] -or $Manifest.stageAObservedMissing-is[long]) -and
        $Manifest.stageAObservedMissing-eq$missing) 'MANIFEST_STAGEA'
    if(!$Manifest.qualifiedStageAReceipt){
        Need ($missing-eq7 -and (Exact $Manifest.stageAReceiptSHA256 ('0'*64))) 'MANIFEST_STAGEA'
        return $false
    }
    Need ($missing-eq0 -and $bytes-eq52421448L -and
        (Exact $Manifest.stageAReceiptSHA256 '2bc91c49f2a502e736a5e635ed55bace693205e118bc2862fba8abc263c52c82')) 'MANIFEST_STAGEA'
    foreach($row in $Manifest.stageAStockRows){
        $null=Get-Compile8ExpectedPin @($row.bytes,$row.sha,$row.git1,$row.git256)
    }
    return $true
}
function Assert-Compile8ProjectManifest($Manifest) {
    $hostProfile=$Manifest.profile
    Need ((Exact $hostProfile.ImageOS 'win25-vs2026') -and (Exact $hostProfile.ImageVersion '20261213.340.1') -and
        (Exact $hostProfile.runnerLabel 'windows-2025') -and (Exact $hostProfile.PowerShell '7.6.11') -and
        $hostProfile.windowsBuild-eq26100 -and (Exact $hostProfile.workspace 'D:\a\FlitzZip\FlitzZip') -and
        (Exact $hostProfile.vcDirectory 'C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025') -and
        (Exact $hostProfile.sdkDirectory 'C:\Program Files (x86)\Windows Kits\10') -and
        (Exact $hostProfile.sdkVersion '10.0.26100.0') -and (Exact $hostProfile.clVersion '19.52.37032.0') -and
        (Exact $hostProfile.clPath ($hostProfile.vcDirectory+'\bin\Hostx64\x64\cl.exe'))) 'MANIFEST_HOST'
    $roots=@(($hostProfile.workspace+'\clean_product'),($hostProfile.workspace+'\clean_product_user_root'),
        ($hostProfile.workspace+'\clean_product_user_root_win32'))
    $stock=@(($hostProfile.vcDirectory+'\include'),($hostProfile.sdkDirectory+'\Include\10.0.26100.0\ucrt'),
        ($hostProfile.sdkDirectory+'\Include\10.0.26100.0\shared'),($hostProfile.sdkDirectory+'\Include\10.0.26100.0\um'))
    for($i=0;$i-lt3;$i++){Need (Exact $roots[$i] $Manifest.projectRoots[$i]) 'MANIFEST_INCLUDES'}
    for($i=0;$i-lt4;$i++){Need (Exact $stock[$i] $Manifest.stockRoots[$i]) 'MANIFEST_INCLUDES'}
    # Exact first-party role roster is fixed independently of emitted compiler JSON.
    $sourceNames=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    [long]$sourceBytes=0
    foreach($r in $Manifest.sourceRoles){
        Need ($r.Count-eq2 -and $r.path-is[string] -and $r.pins.Count-eq4 -and
            $sourceNames.Add($r.path)) 'MANIFEST_SOURCE'
        $path=$hostProfile.workspace+'\'+$r.path
        Need ((Test-ZipCompile8LexicalPath $path) -and
            ($r.path-cmatch'\Aclean_product(?:_user_root(?:_win32)?)?\\[A-Za-z0-9_]+\.(?:cpp|hpp)\z' -or
                (Exact $r.path 'clean_product_user_root_win32\CMakeLists.txt'))) 'MANIFEST_SOURCE'
        $pin=Get-Compile8ExpectedPin $r.pins
        $sourceBytes+=$pin.bytes
    }
    Need ($sourceNames.Count-eq17 -and $sourceBytes-eq248852L) 'MANIFEST_SOURCE'
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    [int]$projects=0;[int]$required=0
    for($i=0;$i-lt8;$i++){
        $command=$Manifest.commands[$i]
        Need ($command.ordinal-eq($i+1) -and $command.argvTemplate.Count-eq27 -and
            $command.source-is[string] -and (Test-ZipCompile8LexicalPath $command.source) -and
            $command.source.StartsWith(($hostProfile.workspace+'\'),[StringComparison]::Ordinal) -and
            $sourceNames.Contains($command.source.Substring($hostProfile.workspace.Length+1)) -and
            $seen.Add($command.source) -and $command.projectPaths.Count-eq$command.projectHeaders.Count) 'MANIFEST_COMMAND'
        [string[]]$own=$command.projectPaths
        [string[]]$req=@($command.directSystemUnion|ForEach-Object{$_.path})
        Assert-ZipCompile8DependencyProfile $command.source $own $stock $req
        foreach($entry in $command.directSystemUnion){
            $cls=Get-ZipCompile8DependencyClass $entry.path $own $stock
            Need ($cls.region-ceq'STOCK' -and $cls.root-eq$entry.rootOrdinal -and
                (Exact ([IO.Path]::GetFileName($entry.path)) $entry.include)) 'MANIFEST_DIRECT_STOCK'
        }
        foreach($header in $own){
            Need ($header.StartsWith(($hostProfile.workspace+'\'),[StringComparison]::Ordinal) -and
                $sourceNames.Contains($header.Substring($hostProfile.workspace.Length+1))) 'MANIFEST_PROJECT'
        }
        $projects+=$own.Count;$required+=$req.Count
    }
    Need ($seen.Count-eq8 -and $projects-eq34 -and $required-eq93) 'MANIFEST_GRAPH'
}
function Open-Compile8SourceAndStock($Manifest) {
    Assert-Compile8Idle
    $script:state.stockUnion=Get-ZipCompile8EmptyStockUnion
    $hostProfile=$Manifest.profile
    Assert-Compile8NtfsVolume $hostProfile.workspace
    Assert-Compile8NtfsVolume 'C:\'
    $script:state.stockDirs=[Collections.Generic.List[object]]::new(6)
    foreach($spec in (Get-AbiStockDirectoryRoster)){
        $chain=Get-StockChain $spec.path
        Need $chain[-1].fence 'STOCK_DIRECTORY_ACL'
        Assert-StockChainRepeat $chain
        $script:state.stockDirs.Add($chain)
    }
    Need ($script:state.stockDirs.Count-eq6) 'STOCK_DIRECTORY_ACL'
    foreach($spec in $Manifest.sourceRoles){
        $path=Get-Compile8LocalPath ($hostProfile.workspace+'\'+$spec.path)
        $pin=Get-Compile8ExpectedPin $spec.pins
        $r=Get-Compile8NamedRole $path 'SOURCE' 1048576L
        Open-Compile8NamedRole $r $pin
    }
    Need ($script:state.sourceHeld-eq17 -and $script:state.sourceBytes-eq248852L) 'SOURCE_ROSTER'
    $script:state.phase='FIXED_STOCK'
    foreach($row in $Manifest.stageAStockRows){
        $r=Get-Compile8NamedRole $row.path 'FIXED' ([long]$row.cap)
        $want=Get-Compile8ExpectedPin @($row.bytes,$row.sha,$row.git1,$row.git256)
        Open-Compile8NamedRole $r $want
        if(!(Exact $row.version '')){
            $script:state.unknown=$true
            Confirm-Compile8NamedMark $r
            $ver=[Diagnostics.FileVersionInfo]::GetVersionInfo($r.path)
            Need ($null-ne$ver -and $ver.FileVersion-is[string]) 'STOCK_VERSION'
            $versionExact=Exact $ver.FileVersion $row.version
            Confirm-Compile8NamedMark $r
            $script:state.unknown=$false
            Need $versionExact 'STOCK_VERSION'
        }
        for($i=0;$i-lt4;$i++){
            if($r.path.StartsWith(($Manifest.stockRoots[$i]+'\'),[StringComparison]::Ordinal)){
                Add-ZipCompile8KnownFixedStock $script:state.stockUnion $r.path ([int]$i) $r.pin.bytes $r.pin.sha256
            }
        }
    }
    Need ($script:state.fixedHeld-eq26 -and $script:state.fixedBytes-eq52421448L) 'FIXED_STOCK_ROSTER'
    $script:state.stockReady=$true
}
function Confirm-Compile8FixedInput {
    Assert-Compile8Idle
    $script:state.unknown=$true
    foreach($chain in $script:state.stockDirs){Assert-StockChainRepeat $chain}
    $script:state.unknown=$false
    foreach($r in $script:state.held){
        if($r.kind-cin@('SOURCE','FIXED')){Confirm-Compile8HeldRole $r}
    }
}
function Join-Compile8DynamicStock($Observed) {
    Need ($null-ne$script:state.stockUnion -and !$script:state.stockUnion.unknown -and
        $null-eq$script:state.stockUnion.pending) 'STOCK_UNION'
    foreach($spec in $Observed.privateStockRoles){
        Assert-Compile8Idle
        $path=$spec.path
        $root=[int]$spec.root
        if($script:state.byPath.ContainsKey($path)){
            $r=$script:state.byPath[$path]
            Need ($r.kind-cin@('FIXED','DYNAMIC')) 'STOCK_UNION'
            # Raw alternate spelling is a known refusal before any named read.
            if(Exact $r.path $path){
                # Existing stable named mark and held extent before logical charge;
                # a changed fixed/seen identity is sticky even at exhausted caps.
                $script:state.unknown=$true
                Confirm-Compile8NamedMark $r
                Need ($r.stream-is[IO.FileStream] -and $r.stream.Length-eq$r.pin.bytes) 'HELD_MARK'
                $script:state.unknown=$false
            }
            $action=Invoke-ZipCompile8StockReservation $script:state.stockUnion $path $root $r.pin.bytes
            Need ($action-cin@('REPEAT','REUSE_FIXED') -and (Exact $r.path $path)) 'STOCK_UNION'
            Confirm-Compile8HeldRole $r
            Complete-ZipCompile8StockReservation $script:state.stockUnion $r.pin.sha256
        }else{
            $r=Get-Compile8NamedRole $path 'DYNAMIC' 2097152L
            $action=Invoke-ZipCompile8StockReservation $script:state.stockUnion $path $root ([long]$r.mark.bytes)
            Need (Exact $action 'NEW') 'STOCK_UNION'
            Open-Compile8NamedRole $r $null
            Complete-ZipCompile8StockReservation $script:state.stockUnion $r.pin.sha256
        }
        Need ($script:state.stockUnion.distinct-le2048 -and $script:state.stockUnion.bytes-le67108864L -and
            $script:state.stockUnion.bytes-le(134217728L-$script:state.fixedBytes)) 'STOCK_CAP'
    }
}
function Read-Compile8Generated($Vector,$Command,[string[]]$StockRoots) {
    Assert-Compile8Idle
    $json=Get-Compile8NamedRole $Vector.deps 'JSON' 2097152L
    Open-Compile8NamedRole $json $null
    $body=Read-Compile8OutputBody $json
    try {
        [string[]]$own=$Command.projectPaths
        [string[]]$required=@($Command.directSystemUnion|ForEach-Object{$_.path})
        $receipt=Read-ZipCompile8DependencyReceipt $body $Vector.source $own $StockRoots $required
    } catch {
        if($null-eq$script:ZipCompile8JsonOwner -and !$script:state.unknown){Complete-Compile8OutputCapture}
        throw
    }
    Complete-Compile8OutputCapture
    Need ($script:state.rawIncludes-le(16384L-$receipt.raw) -and $receipt.project-eq$own.Count) 'DEPS_AGGREGATE'
    Join-Compile8DynamicStock $receipt
    $obj=Get-Compile8NamedRole $Vector.obj 'OBJ' 16777216L
    Open-Compile8NamedRole $obj $null
    $body=Read-Compile8OutputBody $obj
    try { $coff=Get-ZipCompile8CoffHeader $body }
    catch {
        if(!$script:state.unknown){Complete-Compile8OutputCapture}
        throw
    }
    Complete-Compile8OutputCapture
    Need (!$coff.prelinkAdmission) 'COFF_SCOPE'
    $script:state.rawIncludes+=$receipt.raw
    $script:state.projectIncludes+=$receipt.project
    $script:state.directRequired+=$required.Count
    $script:state.stockUniqueByTu+=$receipt.stock
    $script:state.stockRepeats+=$receipt.stockRepeat
    $script:state.stockOccurrences+=$receipt.stock+$receipt.stockRepeat
    return [pscustomobject]@{ordinal=$Vector.ordinal;raw=$receipt.raw;project=$receipt.project;
        stockUnique=$receipt.stock;stockRepeat=$receipt.stockRepeat;directRequired=$required.Count;
        objectBytes=$obj.pin.bytes;objectSha=$obj.pin.sha256;jsonBytes=$json.pin.bytes;jsonSha=$json.pin.sha256;
        coffSections=$coff.sections;coffBounded=[int]$coff.boundedSymbols;
        coffTerminal=[int]$coff.terminalStringExtent}
}
function Complete-Compile8HeldRole([bool]$Verify) {
    Assert-Compile8Idle
    Need (($null-eq$script:state.stockUnion -or (!$script:state.stockUnion.unknown -and
        $null-eq$script:state.stockUnion.pending)) -and !$script:state.retirementAttempted) 'OWNER_STATE'
    $script:state.retirementAttempted=$true
    if($Verify){
        foreach($r in $script:state.held){Confirm-Compile8HeldRole $r}
        $script:state.unknown=$true
        foreach($chain in $script:state.stockDirs){Assert-StockChainRepeat $chain}
        $script:state.unknown=$false
    }
    for($i=$script:state.held.Count-1;$i-ge0;$i--){
        Assert-AbiStageATime
        $r=$script:state.held[$i]
        $script:state.unknown=$true
        Need ($r.slotReserved -and !$r.closed -and $r.stream-is[IO.FileStream]) 'OWNER_STATE'
        if($Verify){Confirm-Compile8NamedMark $r}
        $r.stream.Dispose();$r.stream=$null;$r.closed=$true;$script:state.knownClose++
        Assert-AbiStageATime
        $script:state.unknown=$false
    }
    Need ($script:state.knownClose-eq$script:state.held.Count) 'OWNER_STATE'
}

try {
    # Fixed pinned, reviewed manifest text is supplied by the separately
    # authorized source holder. The exact genuine named metadata26 receipt
    # supplies all pins; physical identity, effective ACL and loader remain
    # unassessed. Fresh source/stock and host gates precede every compile.
    $manifest=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $ManifestText -AsHashtable -Depth 64
    Need ($manifest-is[Collections.IDictionary]) 'MANIFEST_SHAPE'
    if(!(Test-Compile8StockManifest $manifest)){
        Write-Output 'ZIP_CLEAN_WIN32_COMPILE8 HOLD phase=AUTHORITY reason=STAGEA_RECEIPT_REQUIRED missing=7 stock=NO compile=0 link=0 raw=NO'
        return 78
    }
    Assert-Compile8ProjectManifest $manifest
    Assert-Compile8Authority $manifest
    $script:state.phase='LOAD'
    $null=Get-AbiHostedCapacity
    $script:state.phase='SOURCE'
    Open-Compile8SourceAndStock $manifest
    $script:state.phase='PRIVATE'
    Initialize-Compile8PrivateRoot
    Assert-Compile8OutputRoster 0
    [string[]]$includes=@($manifest.projectRoots)+@($manifest.stockRoots)
    [string[]]$stockRoots=$manifest.stockRoots
    $cl=$manifest.profile.clPath
    $bin=$manifest.profile.vcDirectory+'\bin\Hostx64\x64'
    $sdkBin=$manifest.profile.sdkDirectory+'\bin\10.0.26100.0\x64'
    for($i=0;$i-lt8;$i++){
        Assert-Compile8Idle
        Need ($script:state.completed-eq$i -and $script:state.directCount-eq$i -and
            $script:state.childKnown-eq$i -and $null-eq$script:state.stockUnion.pending -and
            !$script:state.stockUnion.unknown) 'COMPILE_SEQUENCE'
        $script:state.phase='INPUT_REPEAT'
        Confirm-Compile8FixedInput
        Assert-Compile8OutputRoster $i
        $vector=Get-Compile8ExactVector $manifest.commands[$i] $includes ($i+1)
        $script:state.phase='DIRECT'
        $child=Invoke-Compile8Direct $vector $cl $bin $sdkBin
        Need ($child.natural -and $child.knownClose) 'CHILD_CLOSE'
        $script:state.lastExit=$child.code
        $script:state.lastOutBytes=$child.outBytes;$script:state.lastErrBytes=$child.errBytes
        if($child.code-ne0){
            $script:state.failureClass='CHILD_KNOWN_BAD'
            throw 'CHILD_EXIT'
        }
        $script:state.phase='OUTPUT'
        Confirm-Compile8FixedInput
        Assert-Compile8OutputRoster ($i+1)
        $receipt=Read-Compile8Generated $vector $manifest.commands[$i] $stockRoots
        Need ($receipt.ordinal-eq($i+1) -and $script:state.outputHeld-eq(2*($i+1))) 'OUTPUT_RECEIPT'
        Assert-Compile8OutputRoster ($i+1)
        $script:state.receipts.Add([ordered]@{
            ordinal=$receipt.ordinal;exit=0;natural=1;knownClose=1;outBytes=$child.outBytes;errBytes=$child.errBytes;
            rawIncludes=$receipt.raw;project=$receipt.project;directRequired=$receipt.directRequired;
            stockUnique=$receipt.stockUnique;stockRepeat=$receipt.stockRepeat;
            objectBytes=$receipt.objectBytes;objectSha=$receipt.objectSha;jsonBytes=$receipt.jsonBytes;jsonSha=$receipt.jsonSha;
            coffSections=$receipt.coffSections;coffBounded=$receipt.coffBounded;coffTerminal=$receipt.coffTerminal})
        $script:state.completed++
    }
    $script:state.phase='FINAL'
    Need ($script:state.completed-eq8 -and $script:state.directCount-eq8 -and $script:state.childKnown-eq8 -and
        $script:state.receipts.Count-eq8 -and $script:state.sourceHeld-eq17 -and $script:state.fixedHeld-eq26 -and
        $script:state.outputHeld-eq16 -and $script:state.sourceBytes-eq248852L -and
        $script:state.projectIncludes-eq34 -and $script:state.directRequired-eq93 -and
        $script:state.rawIncludes-eq($script:state.projectIncludes+$script:state.stockOccurrences) -and
        $script:state.stockOccurrences-eq($script:state.stockUniqueByTu+$script:state.stockRepeats) -and
        $script:state.rawIncludes-le16384 -and $script:state.stockUnion.distinct-le2048 -and
        $script:state.stockUnion.bytes-le67108864L -and
        $script:state.stockUnion.bytes-le(134217728L-$script:state.fixedBytes)) 'COMPILE_TERMINAL'
    Assert-Compile8OutputRoster 8
    $script:state.phase='RETIRE'
    Complete-Compile8HeldRole $true
    Assert-AbiStageATime
    Need (!$script:state.unknown -and !$script:state.childActive -and
        $script:state.knownClose-eq($script:state.sourceHeld+$script:state.fixedHeld+
            $script:state.dynamicHeld+$script:state.outputHeld) -and
        $script:state.knownClose-eq$script:state.held.Count -and
        $script:state.hashReads-eq$script:state.readsKnown) 'COMPILE_TERMINAL'
    # Emit only bounded fixed-role metadata. Bodies, path strings, stdout and
    # stderr never leave the actor. Artifacts remain private runner scratch,
    # no upload and no deletion; runner terminal disposal is unassessed.
    foreach($receipt in $script:state.receipts){
        $line='ZIP_CLEAN_WIN32_COMPILE8_CHILD '+($receipt|Microsoft.PowerShell.Utility\ConvertTo-Json -Depth 3 -Compress)
        Need ($line.Length-le768) 'RECEIPT_CAP'
        Write-Output $line
    }
    Write-Output ('ZIP_CLEAN_WIN32_COMPILE8 OBSERVED_COMPILE_ONLY children=8 natural=8 knownChildClose=8' +
        ' sources=16 cmake=1 project=34 directRequired=93 outputs=16 rawIncludes='+$script:state.rawIncludes+
        ' stockUniqueByTu='+$script:state.stockUniqueByTu+' stockRepeats='+$script:state.stockRepeats+
        ' stockDistinct='+$script:state.stockUnion.distinct+' stockLogicalBytes='+$script:state.stockUnion.bytes+
        ' fixedNamedBytes='+$script:state.fixedBytes+' jsonLogicalBytes='+$script:state.jsonBytes+
        ' objLogicalBytes='+$script:state.objectBytes+' knownClose='+$script:state.knownClose+
        ' hashReads='+$script:state.hashReads+' readWorkBytes='+$script:state.hashBytes+
        ' markCalls='+$script:state.markCalls+
        ' fileIdentity=UNASSESSED loader=UNASSESSED actualOpen=UNASSESSED link=NO runtime=NO package=NO raw=NO')
    return 0
} catch {
    $why=$_.Exception.Message
    $allowed=@('MANIFEST_SHAPE','MANIFEST_FIXED_ROLE','MANIFEST_PRIOR_PIN','MANIFEST_STAGEA','MANIFEST_PIN',
        'MANIFEST_HOST','MANIFEST_INCLUDES','MANIFEST_SOURCE','MANIFEST_COMMAND','MANIFEST_PROJECT','MANIFEST_DIRECT_STOCK',
        'MANIFEST_GRAPH','EVENT_AUTHORITY','HOST_PROFILE','WORKSPACE','HOST_RESOURCE','HOST_VOLUME','PATH_LEXICAL',
        'MARK_CAP','NAMED_KIND','NAMED_ALIAS','NAMED_ATTR','NAMED_EXTENT','CHAIN_CAP','CHAIN_PATH','CHAIN_REPEAT',
        'ACL_EXTENT','ACL_SHAPE','ACL_OWNER_VIEW','ACL_COUNT','ACL_ACE','ACL_RULE','ACL_VIEW','STOCK_PARENT_ACL',
        'STOCK_FILE_ACL','STOCK_DIRECTORY_ACL','STOCK_VERSION','ROLE_KIND','ROLE_PARENT','ROLE_EXTENT',
        'ROLE_ROSTER','ROLE_EXPECTED_EXTENT','ROLE_EXPECTED_PIN','ROLE_STREAM','ROLE_READ','ROLE_EOF',
        'HELD_MARK','HELD_PIN_CHANGED','READ_WORK_CAP','CAPTURE_SCOPE','CAPTURE_PIN','HASH_OWNER','HASH_SHAPE',
        'HASH_CLOSE','SOURCE_CAP','SOURCE_ROSTER','STOCK_CAP','FIXED_STOCK_ROSTER','OUTPUT_CAP','PRIVATE_ROOT',
        'PRIVATE_EVENT','PRIVATE_EXISTS','PRIVATE_ABSENCE_UNKNOWN','PRIVATE_CREATE','OUTPUT_ROSTER','OUTPUT_ENUM_OWNER',
        'DIRECT_VECTOR','DIRECT_LEAVES','DIRECT_SOURCE','DIRECT_ARGC','DIRECT_AUTHORITY','DIRECT_ENVIRONMENT',
        'CHILD_DEADLINE','CHILD_START','CHILD_READERS','CHILD_STREAMS','CHILD_BUFFER','CHILD_READ','CHILD_OUTPUT_CAP',
        'CHILD_NATURAL','CHILD_CLOSE','CHILD_EXIT','JSON_ENVELOPE','JSON_KEYS','JSON_OWNER_UNKNOWN','DEPS_VERSION',
        'DEPS_SOURCE','DEPS_PATH','DEPS_MODULE','DEPS_COUNT','DEPS_ROLE','DEPS_PROJECT_DUP','DEPS_STOCK_ALIAS',
        'DEPS_PROJECT_SET','DEPS_STOCK_REQUIRED','DEPS_PROFILE','DEPS_GLOBAL_ALIAS','DEPS_HEADER_CAP','DEPS_DISTINCT_CAP',
        'DEPS_BYTE_CAP','DEPS_EXTENT_TYPE_OR_RANGE','UNKNOWN_ROLE_CHANGED','DEPS_AGGREGATE','STOCK_UNION',
        'COFF_EXTENT','COFF_HEADER','COFF_SCOPE','COMPILE_SEQUENCE','OUTPUT_RECEIPT','COMPILE_TERMINAL',
        'ACTOR_DEADLINE','OWNER_STATE','RECEIPT_CAP')
    $typed=Test-ExactMember $why $allowed
    if(!$typed){$why='MANAGED_UNKNOWN'}
    $unknown=$script:state.unknown -or $script:state.childActive -or
        $null-ne$script:state.digestSlot -or $null-ne$script:state.enumSlot -or
        $null-ne$script:state.directoryReservation -or $null-ne$script:ZipCompile8JsonOwner -or
        ($null-ne$script:state.stockUnion -and ($script:state.stockUnion.unknown -or
            $null-ne$script:state.stockUnion.pending)) -or !$typed
    if(!$unknown -and !$script:state.retirementAttempted -and $script:state.held.Count-gt0){
        try {
            if($null-ne$script:state.capture){Complete-Compile8OutputCapture}
            Complete-Compile8HeldRole $false
        } catch { $unknown=$true }
    }
    if($script:state.retirementAttempted -and $script:state.knownClose-ne$script:state.held.Count){$unknown=$true}
    Write-Output ('ZIP_CLEAN_WIN32_COMPILE8 HOLD phase='+$script:state.phase+' reason='+$why+
        ' failureClass='+$script:state.failureClass+' unknown='+[int]$unknown+
        ' childAttempts='+$script:state.directCount+' childKnownClose='+$script:state.childKnown+
        ' lastKnownExit='+$script:state.lastExit+' lastOutBytes='+$script:state.lastOutBytes+
        ' lastErrBytes='+$script:state.lastErrBytes+' completed='+$script:state.completed+
        ' sourceHeld='+$script:state.sourceHeld+' fixedHeld='+$script:state.fixedHeld+
        ' dynamicHeld='+$script:state.dynamicHeld+' outputHeld='+$script:state.outputHeld+
        ' knownClose='+$script:state.knownClose+' retainScratch=YES link=NO runtime=NO package=NO raw=NO')
    if($unknown){return 79}
    return 78
}
