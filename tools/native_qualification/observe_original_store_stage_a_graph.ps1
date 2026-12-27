# Exact original-only Stage A ordinary hosted graph and standalone fixture.
# Dormant source: parent must be rebound to the actual exact Stage A source commit.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ExpectedParent = '553e41b5c38eba0afa6b8b25e58cd6453b2217dd'
$stageAActorOutcome = 255
$StockRoles = @(
    ,@('CMAKE','C:\Program Files\CMake\bin\cmake.exe',14083144L,'c89a6846728928b703cf93db6028965087b1671e308ebaf3bc267cb6da7ef9f7')
    ,@('CMAKE_MODULE','C:\Program Files\CMake\share\cmake-4.5\Modules\CMakeDetermineSystem.cmake',10748L,'b4a331bdce9ad9f64375c38d91d3c013b7ced49cceeb0ab4ef716f455628949f')
    ,@('MSBUILD','C:\Program Files\Microsoft Visual Studio\18\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe',395568L,'f60fca5efe8dd240cca54e7d47e856b92184dda7e29f681933ac7184f1246fb2')
    ,@('CL','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\cl.exe',784232L,'d8c46a127d398eba987caecda686ec54f8563774535d364a784aaffac7daadee')
    ,@('C1XX','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c1xx.dll',12583264L,'b81dee743af12f5447d091b132a15613e3ab28aeae69b3c16c708101a7926691')
    ,@('C2','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\c2.dll',12683576L,'edec5bd39cd78cf31137e7a387f94753dc69b5a1ed5a16725a61aa1bfbe67580')
    ,@('LINK','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\link.exe',3592544L,'5aaf9365fabd86eb2a7f3fccd85c835e1453c462a93d44270058ba583414c276')
    ,@('CVTRES','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64\cvtres.exe',46536L,'3ff5863a972cfffd3761161d1ae70c2f663723e84c8c37b3a66661c765207c97')
    ,@('RC','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\rc.exe',55736L,'9e2ee68da28b3318f50a9f1008d64567a9b402bda384a007a9b71a3f16bd011b')
    ,@('MT','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\mt.exe',1976744L,'fa74dd31612c78de40169599640fb955ef9ccb9f2dfabf80f100022ff1b8bc22')
)
$SourceRoles = @(
    ,@('CMakeLists.txt',72522L,'571d2549b9044137e73ac31558462500f95da4d49d1e1b74bacecce7964b2b88')
    ,@('src/core/archive_format.hpp',4662L,'37ecd518c63cd4b25c721c6d58a400c45545406e2362f326b2e1217eb99a067d')
    ,@('src/core/archive_format.cpp',36693L,'57bf145cf0057f214e29e84d0a842c8132dbca017641b314c6c6512936aa4840')
    ,@('src/core/archive_operations.cpp',21461L,'609eaf5ddf53a7613d9309bfc73afadbba414efcd2a1053aff07c3ae03c6ca02')
    ,@('src/core/archive_inspection.cpp',11875L,'fdc368a32db74a588cbc24c75f0e47e10fb2d4dd0abaf32b217395042df2fc00')
    ,@('src/cli/main.cpp',68368L,'d1ceb9764f094b7d32540e6ad0b5e6e9f336b92984f75f95f0effd39d566daba')
    ,@('src/app/main_window_extract_jobs.cpp',30875L,'e11b05f59761b311543b08d177fee9808fffdb6613b330f880674db33036d6e7')
    ,@('src/app/main_window_archive_support.cpp',45854L,'42b6adc39590d951e61825ed2019268f44a6787baf98d6378a00301d66b29ca9')
    ,@('src/app/main_window_page_clicks.cpp',25932L,'043be0d1b7211d61aaaea20fcc8f6595a8101f2deb77047ef1c9b31f066e4e9f')
    ,@('src/wim/wim_store_unavailable.cpp',3659L,'212c2800175405cc421abca285e54e2b875cb88b38c8551fe31a851048e8747a')
    ,@('tests/cpp/test_wim_store_candidate_unavailable.cpp',8875L,'406804ddda990831fb8c97fa8a96d2c48795578e2b00d377ef9a31e7b4c76026')
    ,@('resources/licenses/store-candidate-license-notices.json',1235L,'3e0ed9dfb3e10a0af8ad6e4cf62d16aa8013a4396704a316205afd1c4edff3fd')
    ,@('resources/store/original-store-candidate-payload-plan.json',3080L,'30d2738a9ac32a9a78a1c5fccfdcfd6459519da8ff59ec4e2acda6aa26387ff8')
    ,@('resources/licenses/license-notices.json',1784L,'7c345c2a3fe15b6164f3c832d85b91a6c78801b182345c4dbecc5d7efe8f39f3')
)

function Assert-Gate([bool]$Ok) {
    if (!$Ok) { throw 'STAGE_A_GATE' }
}
function Full([string]$Path) {
    Assert-Gate (![string]::IsNullOrWhiteSpace($Path) -and $Path.Length -le 1024)
    return [IO.Path]::GetFullPath($Path)
}
function Test-ExactPath([string]$A, [string]$B) {
    return [string]::Equals((Full $A), (Full $B), [StringComparison]::OrdinalIgnoreCase)
}
function Ordinary([string]$Path, [bool]$Directory) {
    $fullPath = Full $Path
    $item = Get-Item -LiteralPath $fullPath -Force
    Assert-Gate ((Test-ExactPath $item.FullName $fullPath) -and
        [bool]$item.PSIsContainer -eq $Directory -and
        (([uint32]$item.Attributes -band 0x455e40) -eq 0))
    $parentPath = [IO.Path]::GetDirectoryName($fullPath)
    $depth = 0
    while (![string]::IsNullOrEmpty($parentPath)) {
        Assert-Gate (++$depth -le 32)
        $parentItem = Get-Item -LiteralPath $parentPath -Force
        Assert-Gate ($parentItem.PSIsContainer -and
            (Test-ExactPath $parentItem.FullName $parentPath) -and
            (([uint32]$parentItem.Attributes -band 0x455e40) -eq 0))
        $next = [IO.Path]::GetDirectoryName($parentPath)
        Assert-Gate ($next -cne $parentPath)
        $parentPath = $next
    }
    return $item
}
function Mark($Item) {
    return ('{0}:{1}:{2}:{3}' -f [uint32]$Item.Attributes,
        [int64]$Item.Length, $Item.CreationTimeUtc.Ticks, $Item.LastWriteTimeUtc.Ticks)
}
function Hex([byte[]]$Bytes) {
    return [Convert]::ToHexString($Bytes).ToLowerInvariant()
}
function Read-Role([string]$Path, [long]$Cap, [bool]$WantText = $false) {
    $before = Ordinary $Path $false
    $markBefore = Mark $before
    $length = [long]$before.Length
    Assert-Gate ($length -gt 0 -and $length -le $Cap -and $Cap -le 268435456)
    if ($WantText) { Assert-Gate ($length -le 8388608) }
    $stream = [IO.File]::Open($before.FullName, [IO.FileMode]::Open,
        [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        Assert-Gate ($stream.Length -eq $length -and (Mark (Ordinary $Path $false)) -ceq $markBefore)
        $first = Hex ([Security.Cryptography.SHA256]::HashData($stream))
        Assert-Gate ($stream.Position -eq $length -and $stream.ReadByte() -eq -1)
        $stream.Position = 0
        $second = Hex ([Security.Cryptography.SHA256]::HashData($stream))
        Assert-Gate ($stream.Position -eq $length -and $stream.ReadByte() -eq -1 -and $first -ceq $second)
        $result = [ordered]@{ bytes = $length; sha256 = $first; mark = $markBefore }
        if ($WantText) {
            $data = [byte[]]::new([int]$length)
            try {
                $stream.Position = 0
                $offset = 0
                while ($offset -lt $data.Length) {
                    $got = $stream.Read($data, $offset, $data.Length - $offset)
                    Assert-Gate ($got -gt 0 -and $got -le $data.Length - $offset)
                    $offset += $got
                }
                Assert-Gate ($stream.ReadByte() -eq -1 -and
                    (Hex ([Security.Cryptography.SHA256]::HashData($data))) -ceq $first)
                $result['text'] = [Text.UTF8Encoding]::new($false, $true).GetString($data)
                Assert-Gate (!$result.text.Contains([char]0))
            } finally { [Array]::Clear($data, 0, $data.Length) }
        }
        Assert-Gate ($stream.Length -eq $length -and (Mark (Ordinary $Path $false)) -ceq $markBefore)
    } finally { $stream.Dispose() }
    Assert-Gate ((Mark (Ordinary $Path $false)) -ceq $markBefore)
    return $result
}
function Get-RolePinReceipt($Roles, [bool]$Stock) {
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $result = [Collections.Generic.List[object]]::new()
    foreach ($role in $Roles) {
        if ($Stock) { $name = $role[0]; $path = $role[1]; $size = $role[2]; $sha = $role[3] }
        else { $name = $role[0]; $path = Join-Path $Repo $name; $size = $role[1]; $sha = $role[2] }
        Assert-Gate ($seen.Add((Full $path)))
        $held = Read-Role $path 268435456
        Assert-Gate ($held.bytes -eq $size -and $held.sha256 -ceq $sha)
        $result.Add([ordered]@{ role = $name; bytes = $held.bytes; sha256 = $held.sha256; mark = $held.mark })
    }
    return ($result.ToArray() | ConvertTo-Json -Depth 4 -Compress)
}
function Test-Checkout {
    $git = (Ordinary 'C:\Program Files\Git\bin\git.exe' $false).FullName
    $headNow = @(& $git rev-parse --verify HEAD)
    Assert-Gate ($LASTEXITCODE -eq 0 -and $headNow.Count -eq 1 -and $headNow[0] -ceq $env:EXPECTED_MAIN)
    $changesNow = @(& $git status --porcelain --untracked-files=no)
    Assert-Gate ($LASTEXITCODE -eq 0 -and $changesNow.Count -eq 0)
}
function Invoke-Owned([string]$File, [string[]]$Argv, [bool]$Fixture = $false) {
    $PSNativeCommandUseErrorActionPreference = $false
    $rows = [Collections.Generic.List[string]]::new()
    $lineCount = 0L
    $utf8Bytes = 0L
    $overflow = $false
    & $File @Argv 2>&1 | ForEach-Object {
        $line = [string]$_
        $lineCount++
        if (!$overflow) {
            if ($line.Length -gt 8192 -or $lineCount -gt 100000) { $overflow = $true }
            else {
                $utf8Bytes += [Text.Encoding]::UTF8.GetByteCount($line)
                if ($utf8Bytes -gt 8388608) { $overflow = $true }
                elseif ($Fixture) {
                    if ($lineCount -gt 16) { $overflow = $true }
                    else { $rows.Add($line) }
                }
            }
        }
    }
    $code = $LASTEXITCODE
    Assert-Gate (!$overflow -and $code -eq 0)
    return [ordered]@{ lines = $lineCount; textBytes = $utf8Bytes; fixture = $rows.ToArray(); code = $code }
}
function Read-Graph([string]$Build) {
    $reply = Join-Path $Build '.cmake\api\v1\reply'
    $null = Ordinary $reply $true
    $jsonFiles = @(Get-ChildItem -LiteralPath $reply -Force)
    Assert-Gate ($jsonFiles.Count -gt 4 -and $jsonFiles.Count -le 1024)
    Assert-Gate (@($jsonFiles | Where-Object { $_.PSIsContainer -or
        $_.Name -cnotmatch '\A[A-Za-z0-9._+@-]{1,180}\.json\z' -or
        (([uint32]$_.Attributes -band 0x455e40) -ne 0) }).Count -eq 0)
    $index = @($jsonFiles | Where-Object { $_.Name -cmatch '\Aindex-.*\.json\z' })
    Assert-Gate ($index.Count -eq 1 -and @($jsonFiles | Where-Object { $_.Name.StartsWith('error-') }).Count -eq 0)
    $read = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $graphBudget = 67108864L
    function Read-Json([string]$Leaf) {
        Assert-Gate ($Leaf -cmatch '\A[A-Za-z0-9._+@-]{1,180}\.json\z')
        Assert-Gate (@($jsonFiles | Where-Object { $_.Name -ceq $Leaf }).Count -eq 1)
        if (!$read.ContainsKey($Leaf)) {
            $already = [long](($read.Values | ForEach-Object { $_.bytes } | Measure-Object -Sum).Sum)
            $remaining = $graphBudget - $already
            Assert-Gate ($already -ge 0 -and $remaining -gt 0 -and $remaining -le $graphBudget)
            $held = Read-Role (Join-Path $reply $Leaf) ([Math]::Min(8388608L, $remaining)) $true
            Assert-Gate ($held.bytes -le $remaining -and $already + $held.bytes -le $graphBudget)
            $object = ConvertFrom-Json -AsHashtable -Depth 64 -InputObject $held.text
            $read.Add($Leaf, [ordered]@{ bytes = $held.bytes; sha256 = $held.sha256; mark = $held.mark; object = $object })
        }
        return $read[$Leaf].object
    }
    $idx = Read-Json $index[0].Name
    Assert-Gate ($idx.cmake.version.string -ceq '4.5.0' -and
        $idx.cmake.generator.name -ceq 'Visual Studio 18 2026' -and $idx.cmake.generator.multiConfig -eq $true -and
        (Test-ExactPath $idx.cmake.paths.cmake $StockRoles[0][1]))
    $replies = @('codemodel-v2','cache-v2','toolchains-v1','cmakeFiles-v1')
    $objects = [ordered]@{}
    foreach ($kind in $replies) {
        $ref = $idx.reply[$kind]
        Assert-Gate ($null -ne $ref -and [string]$ref.jsonFile -cne '')
        $obj = Read-Json ([string]$ref.jsonFile)
        Assert-Gate ($obj.kind -ceq $ref.kind -and $obj.version.major -eq $ref.version.major -and
            $kind -ceq ($obj.kind + '-v' + $obj.version.major))
        $objects[$kind] = $obj
    }
    $code = $objects['codemodel-v2']
    Assert-Gate ((Test-ExactPath $code.paths.source $Repo) -and (Test-ExactPath $code.paths.build $Build))
    $config = @($code.configurations | Where-Object { $_.name -ceq 'Release' })
    Assert-Gate ($config.Count -eq 1 -and $config[0].targets.Count -gt 3 -and $config[0].targets.Count -le 256)
    $targets = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach ($entry in $config[0].targets) {
        Assert-Gate ([string]$entry.id -cmatch '\A[A-Za-z0-9_.:@+-]{1,180}\z' -and !$targets.ContainsKey($entry.id))
        $targets.Add($entry.id,$entry)
    }
    $roots = @('flitzzip_cli','FlitzZip','flitzzip_wim_store_candidate_tests')
    $queue = [Collections.Generic.Queue[string]]::new()
    foreach ($rootName in $roots) {
        $rootEntries = @($targets.Values | Where-Object { $_.name -ceq $rootName })
        Assert-Gate ($rootEntries.Count -eq 1); $queue.Enqueue($rootEntries[0].id)
    }
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $sourceCount = 0
    $coreCount = 0
    $coreCxxGroups = 0
    $stubCount = 0
    $fixtureCount = 0
    $zstdCount = 0
    $forbidden = '(?i)wimlib|libwim-15|amdhip64|hiprtc|flitzzip_gpu_hip|src[/\\]wim[/\\]wim_adapter\.cpp'
    while ($queue.Count -gt 0) {
        $id = $queue.Dequeue()
        if (!$seen.Add($id)) { continue }
        Assert-Gate ($seen.Count -le 128 -and $targets.ContainsKey($id))
        $entry = $targets[$id]
        $obj = Read-Json ([string]$entry.jsonFile)
        Assert-Gate ($obj.id -ceq $id -and $obj.name -ceq $entry.name -and $obj.name -notmatch $forbidden)
        if ($obj.name -ceq 'flitzzip_core') { $coreCount++ }
        if ($obj.name -ceq 'libzstd_shared') { $zstdCount++ }
        if ($null -ne $obj['dependencies']) {
            Assert-Gate ($obj.dependencies.Count -le 256)
            foreach ($dep in $obj.dependencies) {
                Assert-Gate ($targets.ContainsKey($dep.id) -and $queue.Count -lt 4096)
                $queue.Enqueue($dep.id)
            }
        }
        if ($null -ne $obj['sources']) {
            foreach ($source in $obj.sources) {
                Assert-Gate (++$sourceCount -le 4096 -and $source.path -is [string] -and
                    $source.path.Length -le 1024 -and $source.path -notmatch $forbidden)
                $normal = $source.path.Replace('\','/')
                if ($normal -ceq 'src/wim/wim_store_unavailable.cpp') {
                    Assert-Gate ($obj.name -ceq 'flitzzip_core'); $stubCount++
                }
                if ($normal -ceq 'tests/cpp/test_wim_store_candidate_unavailable.cpp') {
                    Assert-Gate ($obj.name -ceq 'flitzzip_wim_store_candidate_tests'); $fixtureCount++
                }
            }
        }
        if ($null -ne $obj['compileGroups']) {
            foreach ($group in $obj.compileGroups) {
                if ($null -ne $group['includes']) {
                    foreach ($include in $group.includes) {
                        Assert-Gate ($include.path -is [string] -and $include.path.Length -le 1024 -and
                            $include.path -notmatch $forbidden)
                    }
                }
                if ($obj.name -ceq 'flitzzip_core' -and $group.language -ceq 'CXX') {
                    $coreCxxGroups++
                    foreach ($define in @('FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=1',
                        'FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=0','FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=0',
                        'FLITZZIP_ENABLE_HIP=0')) {
                        Assert-Gate (@($group.defines | Where-Object { $_.define -ceq $define }).Count -eq 1)
                    }
                }
            }
        }
        if ($null -ne $obj['link'] -and $null -ne $obj.link['commandFragments']) {
            foreach ($fragment in $obj.link.commandFragments) {
                Assert-Gate ($fragment.fragment -is [string] -and $fragment.fragment.Length -le 16384 -and
                    $fragment.fragment -notmatch $forbidden)
            }
        }
    }
    Assert-Gate ($coreCount -eq 1 -and $coreCxxGroups -gt 0 -and $stubCount -eq 1 -and $fixtureCount -eq 1 -and $zstdCount -eq 1)
    $cacheMap = $objects['cache-v2'].entries
    $flags = [ordered]@{
        FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE = 'ON'; FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING = 'OFF'
        FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE = 'OFF'; FLITZZIP_ENABLE_HIP = 'OFF'
        FLITZZIP_BUILD_GUI = 'ON'; FLITZZIP_BUILD_TESTS = 'ON'; FLITZZIP_BUILD_CPU_RESEARCH = 'OFF'
        FLITZZIP_BUILD_FUZZERS = 'OFF'; FLITZZIP_HIP_COVERAGE_MANIFEST = ''
        _FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE = 'original-store-candidate'
        CMAKE_GENERATOR_PLATFORM = 'x64'; CMAKE_VS_NUGET_PACKAGE_RESTORE = 'OFF'
    }
    foreach ($key in $flags.Keys) {
        $matched = @($cacheMap | Where-Object { $_.name -is [string] -and $_.name -ceq $key })
        Assert-Gate ($matched.Count -eq 1 -and $matched[0].value -is [string] -and
            $matched[0].value -ceq $flags[$key])
    }
    $toolchains = $objects['toolchains-v1'].toolchains
    foreach ($language in @('C','CXX')) {
        $tools = @($toolchains | Where-Object { $_.language -ceq $language })
        Assert-Gate ($tools.Count -eq 1 -and $tools[0].compiler.id -ceq 'MSVC' -and
            (Test-ExactPath $tools[0].compiler.path $StockRoles[3][1]))
    }
    $pins = @($read.Keys | Sort-Object -CaseSensitive | ForEach-Object {
        [ordered]@{ leaf = $_; bytes = $read[$_].bytes; sha256 = $read[$_].sha256; mark = $read[$_].mark }
    })
    $graphHash = Hex ([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes(
        ($pins | ConvertTo-Json -Depth 4 -Compress))))
    return [ordered]@{ targets = $seen.Count; sources = $sourceCount; replyFiles = $read.Count; graphSha256 = $graphHash }
}

function Assert-Generated([string]$Build) {
    $guard = Read-Role (Join-Path $Build 'cmake_install.cmake') 8388608 $true
    Assert-Gate ($guard.text.Contains('message(FATAL_ERROR "Original Store candidate stage A cannot install")'))
    foreach ($stale in @('wimlib-1.14.5-win64-runtime','runtime-base.json','CPackConfig.cmake',
        'CPackSourceConfig.cmake','install_manifest.txt','libwim-15.dll','flitzzip-runtime-dependencies.json')) {
        Assert-Gate (!(Test-Path -LiteralPath (Join-Path $Build $stale)))
    }
    foreach ($config in @('Debug','Release','RelWithDebInfo','MinSizeRel')) {
        foreach ($stale in @('libwim-15.dll','flitzzip-runtime-dependencies.json')) {
            Assert-Gate (!(Test-Path -LiteralPath (Join-Path (Join-Path $Build $config) $stale)))
        }
    }
    foreach ($name in @('flitzzip_cli','FlitzZip','flitzzip_wim_store_candidate_tests')) {
        $held = Read-Role (Join-Path $Build ($name + '.vcxproj')) 8388608 $true
        $settings = [Xml.XmlReaderSettings]::new()
        $settings.DtdProcessing = [Xml.DtdProcessing]::Prohibit
        $settings.XmlResolver = $null
        $settings.MaxCharactersInDocument = 8388608
        $projectText = $held.text
        if ($projectText.StartsWith([string][char]0xfeff, [StringComparison]::Ordinal)) {
            $projectText = $projectText.Substring(1)
        }
        Assert-Gate (!$projectText.Contains([char]0xfeff))
        $readerText = [IO.StringReader]::new($projectText)
        $readerXml = [Xml.XmlReader]::Create($readerText,$settings)
        try {
            $xml = [Xml.XmlDocument]::new()
            $xml.XmlResolver = $null
            $xml.Load($readerXml)
            $versions = @($xml.SelectNodes("//*[local-name()='WindowsTargetPlatformVersion']"))
            $toolsets = @($xml.SelectNodes("//*[local-name()='PlatformToolset']"))
            Assert-Gate ($versions.Count -gt 0 -and $toolsets.Count -gt 0 -and
                @($versions | Where-Object { $_.InnerText -cne '10.0.26100.0' }).Count -eq 0 -and
                @($toolsets | Where-Object { $_.InnerText -cne 'v145' }).Count -eq 0 -and
                $xml.SelectNodes("//*[local-name()='PackageReference']").Count -eq 0)
        } finally { $readerXml.Dispose(); $readerText.Dispose() }
    }
}
function Read-PeRole([string]$Path, [bool]$Dll) {
    $obs = Read-Role $Path 268435456
    $stream = [IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        $reader = [IO.BinaryReader]::new($stream,[Text.Encoding]::UTF8,$true)
        try {
            Assert-Gate ($stream.Length -eq $obs.bytes -and $stream.Length -ge 128 -and $reader.ReadUInt16() -eq 0x5a4d)
            $stream.Position = 60
            $pe = [long]$reader.ReadUInt32()
            Assert-Gate ($pe -ge 64 -and $pe -le 65536 -and $pe + 26 -le $stream.Length)
            $stream.Position = $pe
            Assert-Gate ($reader.ReadUInt32() -eq 17744 -and $reader.ReadUInt16() -eq 0x8664)
            $stream.Position = $pe + 20
            $optional = $reader.ReadUInt16()
            $characteristic = $reader.ReadUInt16()
            $actualDll = ($characteristic -band 0x2000) -ne 0
            Assert-Gate ($optional -ge 112 -and $pe + 24 + $optional -le $stream.Length -and
                $actualDll -eq $Dll -and $reader.ReadUInt16() -eq 0x20b)
        } finally { $reader.Dispose() }
    } finally { $stream.Dispose() }
    $after = Read-Role $Path 268435456
    Assert-Gate ($after.bytes -eq $obs.bytes -and $after.sha256 -ceq $obs.sha256 -and $after.mark -ceq $obs.mark)
    return $obs
}
function Get-BinaryReceipt([string]$Build) {
    $release = Join-Path $Build 'Release'
    $null = Ordinary $release $true
    $result = [ordered]@{}
    foreach ($name in @('flitzzip_cli.exe','FlitzZip.exe','libzstd.dll','flitzzip_wim_store_candidate_tests.exe')) {
        $result[$name] = Read-PeRole (Join-Path $release $name) ($name -ceq 'libzstd.dll')
    }
    return $result
}
$Phase = 'event'
try {
    Assert-Gate ($ExpectedParent -cmatch '\A[0-9a-f]{40}\z' -and
        $env:STAGEA_BEFORE -ceq $ExpectedParent -and $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and
        $env:GITHUB_REF -ceq 'refs/heads/main' -and $env:GITHUB_EVENT_NAME -ceq 'push' -and
        $env:STAGEA_PUBLIC -ceq 'true' -and $env:GITHUB_RUN_ATTEMPT -ceq '1' -and
        $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and
        $env:STAGEA_CREATED -ceq 'false' -and $env:STAGEA_DELETED -ceq 'false' -and
        $env:STAGEA_FORCED -ceq 'false' -and $env:STAGEA_AFTER -ceq $env:EXPECTED_MAIN -and
        $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzZip/.github/workflows/wim-original-store-stage-a-hosted-graph.yml@refs/heads/main' -and
        $env:GITHUB_WORKFLOW_SHA -ceq $env:EXPECTED_MAIN -and $env:GITHUB_SHA -ceq $env:EXPECTED_MAIN -and
        $env:EXPECTED_MAIN -cmatch '\A[0-9a-f]{40}\z' -and $env:GITHUB_RUN_ID -cmatch '\A[0-9]{1,20}\z' -and
        $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and $env:RUNNER_OS -ceq 'Windows' -and
        $env:RUNNER_ARCH -ceq 'X64' -and $env:ImageOS -ceq 'win25-vs2026' -and
        $env:ImageVersion -ceq '20261213.340.1' -and [Environment]::OSVersion.Version.Build -eq 26100 -and
        $PSVersionTable.PSEdition -ceq 'Core' -and $PSVersionTable.PSVersion.ToString() -ceq '7.6.11')
    $Repo = (Ordinary (Get-Location).Path $true).FullName
    Assert-Gate (Test-ExactPath $Repo $env:GITHUB_WORKSPACE)
    Test-Checkout
    $Phase = 'stock'
    $stockBefore = Get-RolePinReceipt $StockRoles $true
    $sourceBefore = Get-RolePinReceipt $SourceRoles $false
    Assert-Gate ($StockRoles.Count -eq 10 -and $SourceRoles.Count -eq 14)
    $Phase = 'private-root'
    $temp = (Ordinary $env:RUNNER_TEMP $true).FullName
    $Build = Join-Path $temp ('flitzzip-original-store-stage-a-' + $env:GITHUB_RUN_ID)
    Assert-Gate (!(Test-Path -LiteralPath $Build))
    $null = New-Item -ItemType Directory -Path $Build
    $null = Ordinary $Build $true
    $query = $Build
    foreach ($part in @('.cmake','api','v1','query')) {
        $query = Join-Path $query $part
        Assert-Gate (!(Test-Path -LiteralPath $query))
        $null = New-Item -ItemType Directory -Path $query
        $null = Ordinary $query $true
    }
    foreach ($name in @('codemodel-v2','cache-v2','toolchains-v1','cmakeFiles-v1')) {
        $stream = [IO.File]::Open((Join-Path $query $name),[IO.FileMode]::CreateNew,
            [IO.FileAccess]::Write,[IO.FileShare]::None)
        $stream.Dispose()
    }
    $Phase = 'configure'
    $cmake = [string]$StockRoles[0][1]
    $configure = @('-S',$Repo,'-B',$Build,'-G','Visual Studio 18 2026','-A','x64',
        '-T','v145,host=x64,version=14.52.37025',
        '-DCMAKE_GENERATOR_INSTANCE=C:\Program Files\Microsoft Visual Studio\18\Enterprise',
        '-DFLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=ON','-DFLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=OFF',
        '-DFLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=OFF','-DFLITZZIP_ENABLE_HIP=OFF',
        '-DFLITZZIP_BUILD_GUI=ON','-DFLITZZIP_BUILD_TESTS=ON','-DFLITZZIP_BUILD_CPU_RESEARCH=OFF',
        '-DFLITZZIP_BUILD_FUZZERS=OFF','-DFLITZZIP_HIP_COVERAGE_MANIFEST=',
        '-DCMAKE_VS_NUGET_PACKAGE_RESTORE=OFF','-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF',
        '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF','-DFETCHCONTENT_FULLY_DISCONNECTED=ON')
    $configureResult = Invoke-Owned $cmake $configure
    Test-Checkout
    Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $stockBefore -and
        (Get-RolePinReceipt $SourceRoles $false) -ceq $sourceBefore)
    $Phase = 'graph'
    $graph = Read-Graph $Build
    Assert-Generated $Build
    $Phase = 'build'
    $buildArgs = @('--build',$Build,'--config','Release','--target','flitzzip_cli','FlitzZip',
        'flitzzip_wim_store_candidate_tests','--parallel','2','--resolve-package-references=off')
    $buildResult = Invoke-Owned $cmake $buildArgs
    Test-Checkout
    Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $stockBefore -and
        (Get-RolePinReceipt $SourceRoles $false) -ceq $sourceBefore)
    Assert-Generated $Build
    $graphAfter = Read-Graph $Build
    Assert-Gate (($graphAfter | ConvertTo-Json -Compress) -ceq ($graph | ConvertTo-Json -Compress))
    $Phase = 'binaries'
    $binaries = Get-BinaryReceipt $Build
    $Phase = 'fixture'
    $fixture = Join-Path (Join-Path $Build 'Release') 'flitzzip_wim_store_candidate_tests.exe'
    $fixtureResult = Invoke-Owned -File $fixture -Argv ([string[]]@()) -Fixture $true
    $marker = 'FLITZ_WIM_STORE_CANDIDATE_DISABLED ordinary=4 explicit=48 route=4 magic=3 inspection=6 callbacks=0 output=NO legacy_module=ABSENT retail=UNASSESSED'
    Assert-Gate ($fixtureResult.lines -eq 1 -and $fixtureResult.fixture.Count -eq 1 -and $fixtureResult.fixture[0] -ceq $marker)
    $Phase = 'repeat'
    Test-Checkout
    Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $stockBefore -and
        (Get-RolePinReceipt $SourceRoles $false) -ceq $sourceBefore)
    Assert-Generated $Build
    Assert-Gate (((Read-Graph $Build) | ConvertTo-Json -Compress) -ceq ($graph | ConvertTo-Json -Compress) -and
        ((Get-BinaryReceipt $Build) | ConvertTo-Json -Depth 4 -Compress) -ceq
        ($binaries | ConvertTo-Json -Depth 4 -Compress))
    $receipt = [ordered]@{
        state = 'OBSERVED_ORIGINAL_STORE_STAGE_A_GRAPH_AND_SYNTHETIC_FIXTURE'
        stockRoles = 10; sourceRoles = 14; graph = $graph; configure = $configureResult.code
        build = $buildResult.code; fixture = $fixtureResult.code; exactMarker = $marker
        peRoles = @($binaries.Keys | ForEach-Object { [ordered]@{
            role = $_; bytes = $binaries[$_].bytes; sha256 = $binaries[$_].sha256 } })
        wimEsdSwm = 'DISABLED_NOT_PARITY'; hip = 'DISABLED'; legacyRuntime = 'ABSENT_FIXED_BUILD_PATHS'
        toolRights = 'UNASSESSED'; completeLinkOrImportClosure = 'UNASSESSED'; title = 'UNASSESSED'
        nativeFileIdentity = 'UNASSESSED'; effectiveAcl = 'UNASSESSED'; sac = 'UNASSESSED'
        store = 'UNASSESSED'; install = $false; package = $false; sign = $false; submit = $false
    }
    Assert-Gate ($stageAActorOutcome -eq 255)
    Write-Output ('FLITZ_STORE_STAGE_A_HOSTED_GRAPH ' + ($receipt | ConvertTo-Json -Depth 6 -Compress))
    $stageAActorOutcome = 0
} catch {
    $stageAActorOutcome = 78
    $known = @('event','stock','private-root','configure','graph','build','binaries','fixture','repeat')
    $label = if ($Phase -cin $known) { $Phase } else { 'unknown' }
    Write-Output ('FLITZ_STORE_STAGE_A_HOSTED_GRAPH ' + (@{ state = 'HOLD'; phase = $label
        install = $false; package = $false; sign = $false; submit = $false } | ConvertTo-Json -Compress))
    exit $stageAActorOutcome
}
