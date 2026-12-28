# Fixed same-job WIM successor: stock/source metadata only, forced HOLD.
# No compiler, CMake, acquisition, candidate, CTest, loader, or user data.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$WarningPreference='Stop'
$script:Stage='entry'
$script:Ordinal=0
$script:Unknown=$false
$script:KnownClose=0
$script:Charged=0L
$script:Owner=[object[]]::new(40)
for($slotIndex=0;$slotIndex-lt$script:Owner.Length;$slotIndex++){
    $script:Owner[$slotIndex]=[ordered]@{stream=$null;handle=$null;retired=$false}
}
$ExpectedBefore='0000000000000000000000000000000000000000'
function Assert-CleanStock([bool]$Condition) {
    if(!$Condition){throw 'CLEAN_STOCK_FIXED_HOLD'}
}
function Test-CleanStockRoot([string]$Path) {
    if($Path-cnotmatch'\A[A-Z]:\\[A-Za-z0-9._-]+(?:\\[A-Za-z0-9._-]+)*\z' -or
        $Path.Length-gt180){return $false}
    foreach($part in $Path.Substring(3).Split([char]92)){
        if($part-cin@('.','..') -or $part.EndsWith('.',[StringComparison]::Ordinal) -or
            [regex]::IsMatch($part,'\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:[.]|\z)',
                ([Text.RegularExpressions.RegexOptions]::IgnoreCase -bor
                 [Text.RegularExpressions.RegexOptions]::CultureInvariant))){return $false}
    }
    return $true
}
function Get-CleanStockMark([string]$Path) {
    Assert-CleanStock ([IO.Path]::IsPathFullyQualified($Path) -and
        [IO.Path]::GetFullPath($Path).Equals($Path,[StringComparison]::OrdinalIgnoreCase) -and
        $Path.Length-le1024)
    $d=[IO.Directory]::GetParent($Path);$depth=0
    while($null-ne$d){
        Assert-CleanStock (++$depth-le32)
        $attr=[IO.File]::GetAttributes($d.FullName)
        Assert-CleanStock (($attr-band[IO.FileAttributes]::Directory)-ne0 -and
            ([uint32]$attr-band0x455e40)-eq0)
        $d=$d.Parent
    }
    $f=[IO.FileInfo]::new($Path);$f.Refresh()
    Assert-CleanStock ($f.Exists -and ($f.Attributes-band[IO.FileAttributes]::Directory)-eq0 -and
        ([uint32]$f.Attributes-band0x455e40)-eq0 -and
        $f.FullName.Equals($Path,[StringComparison]::OrdinalIgnoreCase) -and
        $f.Length-ge1 -and $f.Length-le268435456L)
    return [ordered]@{bytes=[long]$f.Length;created=$f.CreationTimeUtc.Ticks;
        changed=$f.LastWriteTimeUtc.Ticks;attributes=[uint32]$f.Attributes}
}
function Test-CleanStockMark($A,$B) {
    return ($A.bytes-eq$B.bytes -and $A.created-eq$B.created -and
        $A.changed-eq$B.changed -and $A.attributes-eq$B.attributes)
}
function Get-CleanStockDigest([IO.FileStream]$Stream,[long]$Length) {
    Assert-CleanStock ($Stream.Length-eq$Length)
    $Stream.Position=0
    $sha=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Stream)).ToLowerInvariant()
    Assert-CleanStock ($Stream.Position-eq$Length -and $Stream.ReadByte()-eq-1 -and $Stream.Length-eq$Length)
    return $sha
}
function Close-CleanStockRole([int]$Slot) {
    Assert-CleanStock (!$script:Unknown -and $Slot-ge0 -and $Slot-lt$script:Owner.Length)
    $o=$script:Owner[$Slot]
    Assert-CleanStock ($null-ne$o.stream -and $null-ne$o.handle -and !$o.retired)
    # Managed direct-owner disposal only: no kernel-wide/hostile atomic claim.
    $script:Unknown=$true
    $o.stream.Dispose()
    Assert-CleanStock ($o.handle.IsClosed)
    $o.stream=$null;$o.handle=$null;$o.retired=$true
    $script:Unknown=$false;$script:KnownClose++
}
function Read-CleanStockRole([int]$Slot,[string]$Path) {
    Assert-CleanStock (!$script:Unknown -and $Slot-ge0 -and $Slot-lt$script:Owner.Length)
    $o=$script:Owner[$Slot]
    Assert-CleanStock ($null-eq$o.stream -and $null-eq$o.handle -and !$o.retired)
    $mark=Get-CleanStockMark $Path
    Assert-CleanStock ($mark.bytes-le536870912L-$script:Charged)
    $script:Charged+=$mark.bytes
    try {
        # The preallocated owner is in place before acquisition, and all later
        # operations stop if acquisition or retirement cannot be classified.
        $script:Unknown=$true
        $o.stream=[IO.FileStream]::new($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        $o.handle=$o.stream.SafeFileHandle
        Assert-CleanStock (!$o.handle.IsClosed -and !$o.handle.IsInvalid)
        $script:Unknown=$false
        Assert-CleanStock ((Test-CleanStockMark $mark (Get-CleanStockMark $Path)))
        $first=Get-CleanStockDigest $o.stream $mark.bytes
        $second=Get-CleanStockDigest $o.stream $mark.bytes
        Assert-CleanStock ($first-ceq$second -and
            (Test-CleanStockMark $mark (Get-CleanStockMark $Path)))
        $result=[ordered]@{bytes=$mark.bytes;sha256=$first}
    } finally {
        if(!$script:Unknown -and $null-ne$o.stream){Close-CleanStockRole $Slot}
    }
    Assert-CleanStock (!$script:Unknown -and $o.retired -and
        (Test-CleanStockMark $mark (Get-CleanStockMark $Path)))
    return $result
}
try {
    Assert-CleanStock ($ExpectedBefore-cmatch'\A[0-9a-f]{40}\z' -and
        $ExpectedBefore-cne'0000000000000000000000000000000000000000' -and
        $IsWindows -and [Environment]::Is64BitProcess -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and
        $PSVersionTable.PSEdition-ceq'Core' -and $PSVersionTable.PSVersion.ToString()-ceq'7.6.11' -and
        $ExecutionContext.SessionState.LanguageMode.ToString()-ceq'FullLanguage' -and
        $env:GITHUB_REPOSITORY-ceq'strmt7/FlitzZip' -and $env:GITHUB_REPOSITORY_OWNER-ceq'strmt7' -and
        $env:GITHUB_ACTOR-ceq'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR-ceq'strmt7' -and
        $env:FLITZ_CLEAN_NATIVE_TRIGGERING-ceq'strmt7' -and
        $env:GITHUB_EVENT_NAME-ceq'push' -and $env:GITHUB_REF-ceq'refs/heads/main' -and
        $env:FLITZ_CLEAN_NATIVE_PRIVATE-ceq'false' -and $env:FLITZ_CLEAN_NATIVE_FORCED-ceq'false' -and
        $env:FLITZ_CLEAN_NATIVE_CREATED-ceq'false' -and $env:FLITZ_CLEAN_NATIVE_DELETED-ceq'false' -and
        $env:GITHUB_RUN_ATTEMPT-ceq'1' -and $env:GITHUB_SHA-cmatch'\A[0-9a-f]{40}\z' -and
        $env:GITHUB_WORKFLOW_SHA-ceq$env:GITHUB_SHA -and
        $env:GITHUB_WORKFLOW_REF-ceq'strmt7/FlitzZip/.github/workflows/wim-classic-candidate-ci.yml@refs/heads/main' -and
        $env:FLITZ_CLEAN_NATIVE_AFTER-ceq$env:GITHUB_SHA -and
        $env:FLITZ_CLEAN_NATIVE_BEFORE-ceq$ExpectedBefore -and
        $env:FLITZ_CLEAN_NATIVE_EXPECTED-ceq$ExpectedBefore -and
        $env:FLITZ_CLEAN_NATIVE_WIM_OUTCOME-ceq'success' -and
        $env:RUNNER_ENVIRONMENT-ceq'github-hosted' -and $env:RUNNER_OS-ceq'Windows' -and
        $env:RUNNER_ARCH-ceq'X64' -and $env:ImageOS-ceq'win25-vs2026' -and
        $env:ImageVersion-cmatch'\A[0-9.]{1,64}\z' -and
        $env:GITHUB_RUN_ID-cmatch'\A[1-9][0-9]{0,19}\z')
    $repo=$env:GITHUB_WORKSPACE;$temp=$env:RUNNER_TEMP
    Assert-CleanStock ((Test-CleanStockRoot $repo)-and (Test-CleanStockRoot $temp)-and
        $repo-ine$temp -and !$repo.StartsWith($temp+'\',[StringComparison]::OrdinalIgnoreCase) -and
        !$temp.StartsWith($repo+'\',[StringComparison]::OrdinalIgnoreCase))
    foreach($n in @('FLITZ_CLEAN_NATIVE_TRIGGERING','FLITZ_CLEAN_NATIVE_PRIVATE','FLITZ_CLEAN_NATIVE_FORCED',
        'FLITZ_CLEAN_NATIVE_CREATED','FLITZ_CLEAN_NATIVE_DELETED','FLITZ_CLEAN_NATIVE_BEFORE',
        'FLITZ_CLEAN_NATIVE_AFTER','FLITZ_CLEAN_NATIVE_EXPECTED','FLITZ_CLEAN_NATIVE_WIM_OUTCOME')){
        Remove-Item -LiteralPath ('Env:'+$n)
        Assert-CleanStock ($null-eq[Environment]::GetEnvironmentVariable($n,'Process'))
    }
    $self=[Diagnostics.Process]::GetCurrentProcess()
    try{$imagePath=$self.MainModule.FileName}finally{$self.Dispose()}
    $smaPath=[System.Management.Automation.PSObject].Assembly.Location
    Assert-CleanStock ($imagePath-ieq'C:\Program Files\PowerShell\7\pwsh.exe' -and
        $smaPath-ieq'C:\Program Files\PowerShell\7\System.Management.Automation.dll')
    $null=Get-CleanStockMark $imagePath
    $null=Get-CleanStockMark $smaPath
    # Reuse the already materialized fixed same-job tool path; no Find-CMake.
    $cmakeRoot=$repo+'\out\tools\cmake-4.5.0\cmake-4.5.0-windows-x86_64'
    $cmake=$cmakeRoot+'\bin\cmake.exe'
    $sourceRoles=@(
    ,@('clean_product/CMakeLists.txt',
        5146L,'75bd0b0eb2328c2bdb34acffca7c3c8cbc3a7d193f20b459b4378d45454add1a',
        5146L,'75bd0b0eb2328c2bdb34acffca7c3c8cbc3a7d193f20b459b4378d45454add1a')
    ,@('clean_product/flzip_raw_multi.cpp',
        15362L,'3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1',
        15362L,'3371ee018df31b09312175673074da07f33b3b080f1dbc5e10aca4840b0349a1')
    ,@('clean_product/flzip_raw_multi.hpp',
        2451L,'60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847',
        2451L,'60d389996b730e626215f19eca47ac4b51c5f604744566909813fec450e62847')
    ,@('clean_product/flzip_raw_extract.cpp',
        15739L,'315f4c2acc194207bcd3b28bd2af09ae00f5357f6549df9e968cedda801caa91',
        15739L,'315f4c2acc194207bcd3b28bd2af09ae00f5357f6549df9e968cedda801caa91')
    ,@('clean_product/flzip_raw_extract.hpp',
        6808L,'9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22',
        6808L,'9d9e00410aaea326a14f17b4216883da87ea42c3d351d6d595b66555c4b9fe22')
    ,@('clean_product/flzip_raw_extract_native_tree.hpp',
        32053L,'8e407976b941c292cd03020fb0fa1d6f97d79853990e3f10bf5171f49add0eb6',
        32053L,'8e407976b941c292cd03020fb0fa1d6f97d79853990e3f10bf5171f49add0eb6')
    ,@('clean_product/flzip_raw_extract_win32_directory_records.hpp',
        6856L,'a1a6586a47b06b70a2a8b20075df6e4266dd23ddfc1e5ecf2b2ce7f536f5d912',
        6856L,'a1a6586a47b06b70a2a8b20075df6e4266dd23ddfc1e5ecf2b2ce7f536f5d912')
    ,@('clean_product/flzip_raw_extract_win32_transport.hpp',
        22917L,'d0f5c768f39be5ab1fafe2d80b1da71303b811e08adc8547e84af0a6bf3a7903',
        22917L,'d0f5c768f39be5ab1fafe2d80b1da71303b811e08adc8547e84af0a6bf3a7903')
    ,@('clean_product/flzip_raw_extract_win32_hosted_parent.hpp',
        21558L,'c2b0f054cc134c9d7e4c40886f4bff63b87cc422d398cb36244a03fd4eb1f9ed',
        21558L,'c2b0f054cc134c9d7e4c40886f4bff63b87cc422d398cb36244a03fd4eb1f9ed')
    ,@('clean_product/flzip_raw_extract_win32_hosted_fixture.cpp',
        13590L,'dfc7bcd8784ca7cfd0bc1987f9c684f8dc80e9321e3eae0c028328377b94b345',
        13590L,'dfc7bcd8784ca7cfd0bc1987f9c684f8dc80e9321e3eae0c028328377b94b345')
    ,@('clean_product/flzip_raw_core.cpp',
        5691L,'75d6cca6777df646063ff74ce5dc1896236798827db46c2c520bf037aa1191dd',
        5691L,'75d6cca6777df646063ff74ce5dc1896236798827db46c2c520bf037aa1191dd')
    ,@('clean_product/flzip_raw_core.hpp',
        1251L,'92bb57438f81040e003359f8645c2451e0b4038f2b9c6d63ea17ad18bf547710',
        1251L,'92bb57438f81040e003359f8645c2451e0b4038f2b9c6d63ea17ad18bf547710')
    ,@('clean_product/flzip_raw_contract.cpp',
        5617L,'66eee43a583df63d050f6a410af6a520e429e99d5a4705730f8ee270a2d2dd25',
        5617L,'66eee43a583df63d050f6a410af6a520e429e99d5a4705730f8ee270a2d2dd25')
    ,@('clean_product/flzip_raw_cross_contract.cpp',
        8744L,'5603b08dcbb08f57021be7dc9d57042fe4cca31b7deaf871146a70d655e21bb9',
        8744L,'5603b08dcbb08f57021be7dc9d57042fe4cca31b7deaf871146a70d655e21bb9')
    ,@('clean_product/flzip_raw_v3_fixture_restore.hpp',
        2738L,'7e60eb3aedb69afd9e0e7000913557769e8758a4cacb953b2128610c539f2a9b',
        2738L,'7e60eb3aedb69afd9e0e7000913557769e8758a4cacb953b2128610c539f2a9b')
    ,@('clean_product/flzip_raw_multi_contract.cpp',
        17465L,'8542f9bdd9301ec1b52cae53a009466ed86df3a3801f329e9f8e86cbb525f525',
        17465L,'8542f9bdd9301ec1b52cae53a009466ed86df3a3801f329e9f8e86cbb525f525')
    ,@('clean_product/flzip_raw_extract_contract.cpp',
        35994L,'d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac',
        35994L,'d64ac19b2e82db006dd7c539d0833d30da8b7124f90b23b12afc9d21c25ce4ac')
    ,@('clean_product/flzip_raw_extract_native_tree_contract.cpp',
        22362L,'5224a2199408a621f03eeef3c87c2443d18965a42dd6d23fed9730596111b7ae',
        22362L,'5224a2199408a621f03eeef3c87c2443d18965a42dd6d23fed9730596111b7ae')
    ,@('clean_product/flzip_raw_extract_win32_directory_records_contract.cpp',
        8155L,'4d513b74744aab41c2e2b74fabbb48846845d78464825c8e17290005022a8eee',
        8155L,'4d513b74744aab41c2e2b74fabbb48846845d78464825c8e17290005022a8eee')
    ,@('.gitattributes',
        3880L,'30512f1aa20b2f1a521ec41b875413e329bd7a4c8f96a18e70591020146af383',
        3981L,'27df01cebe57be22a51bab382729b3ac74cd559ec056b7954be079a27579849e')
    ,@('tools/cmake_toolchain.ps1',
        11210L,'a0d8ad46a7788c31c1755d299a369866fbd3e7153a33f40fa47db39c6b0a4329',
        11417L,'478cdb0b67cd3e1afc80f52ec33dcbaf5abc806714b81a7216430a20081853e7')
    ,@('tools/cmake-toolchain.sha256',
        642L,'ae7f169833e643818377c2b0d009914ac02a7780823348c10315096af96dc08c',
        649L,'01805e6ff3732ba0f9c2e2aa48667f9272ba70a7dd88b87126db9fafb052e6c7')
    )
    $stockRoles=@(
    ,@('CMAKE',$cmake,14083144L,'c89a6846728928b703cf93db6028965087b1671e308ebaf3bc267cb6da7ef9f7')
    ,@('CMAKE_ABI',($cmakeRoot+'\share\cmake-4.5\Modules\CMakeCompilerABI.h'),
        0L,'d53452a8ba090db8ffb22bd4f405e4ed4643a49b3ae538145b8cb127bb57cc69')
    ,@('CMAKE_MODULE',($cmakeRoot+'\share\cmake-4.5\Modules\CMakeDetermineSystem.cmake'),
        10748L,'b4a331bdce9ad9f64375c38d91d3c013b7ced49cceeb0ab4ef716f455628949f')
    ,@('MSBUILD','C:\Program Files\Microsoft Visual Studio\18\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe',
        395568L,'f60fca5efe8dd240cca54e7d47e856b92184dda7e29f681933ac7184f1246fb2')
    ,@('CL','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\cl.exe',
        784232L,'d8c46a127d398eba987caecda686ec54f8563774535d364a784aaffac7daadee')
    ,@('C1XX','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c1xx.dll',
        12583264L,'b81dee743af12f5447d091b132a15613e3ab28aeae69b3c16c708101a7926691')
    ,@('C2','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c2.dll',
        12683576L,'edec5bd39cd78cf31137e7a387f94753dc69b5a1ed5a16725a61aa1bfbe67580')
    ,@('LINK','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\link.exe',
        3592544L,'5aaf9365fabd86eb2a7f3fccd85c835e1453c462a93d44270058ba583414c276')
    ,@('CVTRES','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\cvtres.exe',
        46536L,'3ff5863a972cfffd3761161d1ae70c2f663723e84c8c37b3a66661c765207c97')
    ,@('RC','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\rc.exe',
        55736L,'9e2ee68da28b3318f50a9f1008d64567a9b402bda384a007a9b71a3f16bd011b')
    ,@('MT','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe',
        1976744L,'fa74dd31612c78de40169599640fb955ef9ccb9f2dfabf80f100022ff1b8bc22')
    ,@('LIB_TOOL','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\lib.exe',
        0L,'')
    ,@('NTDLL_LIB','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\ntdll.lib',
        0L,'')
    ,@('ADVAPI32_LIB','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\advapi32.lib',
        0L,'')
    ,@('KERNEL32_LIB','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\kernel32.lib',
        0L,'')
    ,@('WINDOWS_H','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\Windows.h',
        0L,'')
    ,@('WINTERNL_H','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\winternl.h',
        0L,'')
    ,@('ACLAPI_H','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\um\AclAPI.h',
        0L,'')
    )
    Assert-CleanStock ($sourceRoles.Count-eq22 -and $stockRoles.Count-eq18)
    $script:Stage='source'
    $paths=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach($role in $sourceRoles){
        $path=$repo+'\'+$role[0].Replace('/','\')
        Assert-CleanStock ($paths.Add($path))
        $observed=Read-CleanStockRole $script:Ordinal $path
        Assert-CleanStock (($observed.bytes-eq$role[1] -and $observed.sha256-ceq$role[2]) -or
            ($observed.bytes-eq$role[3] -and $observed.sha256-ceq$role[4]))
        $script:Ordinal++
    }
    $script:Stage='stock'
    $observations=[Collections.Generic.List[object]]::new()
    $knownExpected=0;$priorMatches=0;$newUnpinned=0
    foreach($role in $stockRoles){
        $path=$role[1];Assert-CleanStock ($paths.Add($path))
        $observed=Read-CleanStockRole $script:Ordinal $path
        $known=$role[3].Length-eq64
        $match=$false
        if($known){
            $knownExpected++
            $match=($observed.sha256-ceq$role[3] -and ($role[2]-eq0 -or $observed.bytes-eq$role[2]))
            if($match){$priorMatches++}
        }else{$newUnpinned++}
        $observations.Add([ordered]@{role=$role[0];bytes=$observed.bytes;sha256=$observed.sha256;
            priorExpected=$known;priorMatch=$match})
        $script:Ordinal++
    }
    Assert-CleanStock ($script:Ordinal-eq40 -and $script:KnownClose-eq40 -and
        !$script:Unknown -and $knownExpected-eq11 -and $newUnpinned-eq7)
    $receipt=[ordered]@{schema=1;state='FIXED_STOCK_METADATA_ONLY_HOLD';sourceRoles=22;stockRoles=18;
        knownClose=40;priorExpected=$knownExpected;priorMatches=$priorMatches;newUnpinned=$newUnpinned;
        heldBytes=$script:Charged;image='WIN25_VS2026';stockPS='7.6.11';rows=$observations.ToArray();
        configure=$false;build=$false;test=$false;candidate=$false;loader=$false;acquisition=$false;
        rawPaths=$false;rawBodies=$false;store=$false}
    Write-Output ('FLITZ_CLEAN_NATIVE_STOCK_METADATA '+(ConvertTo-Json -InputObject $receipt -Compress -Depth 6))
    # No stock/loader authority from hashes alone. Always stop.
    exit 78
} catch {
    Write-Output ('HOLD clean_native_stock_metadata stage='+$script:Stage+' ordinal='+$script:Ordinal+
        ' close_known='+$script:KnownClose+' unknown='+[int]$script:Unknown)
    exit 78
}
