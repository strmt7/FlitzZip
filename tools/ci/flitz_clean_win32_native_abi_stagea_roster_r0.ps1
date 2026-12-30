# Original exact fixed26 private StageA role and geometry plan; no provider discovery.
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
function Get-AbiStockPlan($roles, $dirs) {
    Need ($roles.Count -eq 26) 'ROLE_COUNT'
    Need ($dirs.Count -eq 6) 'ROLE_DIR'
    [string[]]$names = @('PWSH', 'SMA', 'CL', 'C1XX', 'C2', 'C1_DLL', 'MSPDB', 'WINDOWS', 'WINTERNL', 'ACLAPI', 'FILEAPI', 'SDKDDKVER', 'SDK_LICENSE', 'SDK_NOTICES', 'WINBASE', 'MINWINBASE', 'WINNT', 'HANDLEAPI', 'NTSTATUS', 'SECURITYBASEAPI', 'PROCESSTHREADSAPI', 'CSTDDEF', 'CSTDINT', 'TYPE_TRAITS', 'BIT', 'CLIMITS')
    [string[]]$keys = @('role','path','bytes','sha','git1','git256','version','cap','peKind')
    $paths = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    [long]$known = 0; [long]$knownBytes = 0; [long]$maxBytes = 0
    [long]$peCount = 0; [long]$peBytes = 0; [long]$gitCount = 0; [long]$marks = 0
    for ($i = 0; $i -lt $roles.Count; $i++) {
        $row = $roles[$i]
        Need ($row -is [Collections.IDictionary] -and $row.Count -eq $keys.Count) 'ROLE_SHAPE'
        foreach ($key in $row.Keys) { Need ($key -is [string] -and (Test-ExactMember $key $keys)) 'ROLE_SHAPE' }
        foreach ($key in @('role','path','sha','git1','git256','version','peKind')) {
            Need ($row[$key] -is [string]) 'ROLE_SHAPE'
        }
        Need ($row.bytes -is [long] -and $row.cap -is [long]) 'ROLE_SHAPE'
        Need (Exact $row.role $names[$i]) 'ROLE_ROSTER'
        Need (Test-StockPath $row.path) 'ROLE_PATH'
        Need ($paths.Add($row.path)) 'ROLE_ALIAS'
        Need (Exact $row.path (Get-AbiExpectedPath $row.role)) 'ROLE_PATH'
        [long]$expectedCap = 2097152
        if ($i -lt 7) { $expectedCap = 67108864L }
        Need ($row.cap -eq $expectedCap) 'ROLE_PIN'
        $expectedKind = 'NONE'
        if (Exact $row.role 'CL') { $expectedKind = 'EXE' }
        if (Test-ExactMember $row.role @('C1XX','C2','C1_DLL','MSPDB')) { $expectedKind = 'DLL' }
        Need (Exact $row.peKind $expectedKind) 'ROLE_PE_KIND'
        $expectedVersion = ''
        if (Test-ExactMember $row.role @('CL','C1XX','C2')) { $expectedVersion = '19.52.37032.0' }
        if (Exact $row.role 'MSPDB') { $expectedVersion = '14.52.37032.0' }
        Need (Exact $row.version $expectedVersion) 'ROLE_PIN'
        [long]$charge = $row.cap
        $expectGit = Test-ExactMember $row.role @('WINDOWS','FILEAPI','WINBASE','MINWINBASE','WINNT','HANDLEAPI')
        if ($i -lt 19) {
            Need ($row.bytes -gt 0L -and $row.bytes -le $row.cap -and
                $row.sha -cmatch '\A[0-9a-f]{64}\z') 'ROLE_PIN'
            $known++; $knownBytes += $row.bytes; $charge = $row.bytes
        } else {
            Need ($row.bytes -eq 0L -and (Exact $row.sha '') -and (Exact $row.version '') -and
                (Exact $row.peKind 'NONE')) 'ROLE_PIN'
        }
        if ($expectGit) {
            Need ($row.git1 -cmatch '\A[0-9a-f]{40}\z' -and
                $row.git256 -cmatch '\A[0-9a-f]{64}\z') 'ROLE_PIN'
            $gitCount++
        } else { Need ((Exact $row.git1 '') -and (Exact $row.git256 '')) 'ROLE_PIN' }
        if (!(Exact $row.peKind 'NONE')) {
            Need ($row.bytes -gt 0L -and $row.bytes -le 12683576L) 'ROLE_PIN'
            $peCount++; $peBytes += $row.bytes
        }
        Need ($charge -gt 0L -and $charge -le (66897869L - $maxBytes)) 'ROLE_TOTAL'
        $maxBytes += $charge
        $marks += 4L * $row.path.Substring(3).Split('\').Count + 5L
    }
    [long]$dirMarks = 0
    foreach ($dir in $dirs) {
        Need (Test-StockPath $dir.path) 'ROLE_DIR'
        $dirMarks += 4L * ($dir.path.Substring(3).Split('\').Count + 1L)
    }
    Need ($known -eq 19L -and $knownBytes -eq 52217805L -and $maxBytes -eq 66897869L -and
        $peCount -eq 5L -and $peBytes -eq 29957232L -and $gitCount -eq 6L -and
        $marks -eq 986L -and $dirMarks -eq 200L -and (2L * $maxBytes) -eq 133795738L) 'ROLE_TOTAL'
    return [ordered]@{known=$known; knownBytes=$knownBytes; maxBytes=$maxBytes; peCount=$peCount;
        peBytes=$peBytes; gitCount=$gitCount; markCalls=($marks + $dirMarks); readBytes=(2L * $maxBytes)}
}
