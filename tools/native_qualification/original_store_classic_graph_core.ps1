# Maintained original-classic private graph core, extracted from the frozen native-qualified actor.
# Call only from the fixed hosted actor after its independent event and source admission.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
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
    ,@('CMakeLists.txt',76734L,'f1a3e492d2cb558ed3bd6762808e16e779baece2a1a88ce546657901ffa72e7c')
    ,@('src/core/archive_format.cpp',38318L,'f690cd6ac6fc640003bd79ee219a8948210d6fd8f3af66d8a144fa4d4cfad6ce')
    ,@('src/core/archive_format.hpp',4992L,'fb1e1745a457495caff4fc49038e445bd77d3cd94cdba7576667fd92154547c2')
    ,@('src/core/archive_operations.cpp',21468L,'a2f1e89fb80aceb1754da6ab3b27f86d094e4b34801017030ee8a664247e2c8c')
    ,@('src/core/archive_inspection.cpp',11888L,'fccc04565099c07581c4bf6a9072d29c885e62568ca7acdaac2c5c1efd05c55a')
    ,@('src/cli/main.cpp',68411L,'0fd2709bac5df60dfee3ea0e5a44ccc0ec929d9f1ea12ea25fab52bdcd6c9de2')
    ,@('src/app/main_window_extract_jobs.cpp',30896L,'470195ac16a9f493dcd0bb3ad229dde647e7d0a2d516bfb3ecf0973d59b8a9fc')
    ,@('src/app/main_window_page_clicks.cpp',25945L,'a6b11843c59874268ac8c023a5c2c87843d093ce3ea60bc9c70c96f12896026c')
    ,@('src/app/main_window_archive_support.cpp',45868L,'64ac2d37b822ec13b36ba94bc788b7d5c1418d8d6c67b3b1fdcec83ed273b3ba')
    ,@('src/wim/wim_adapter.cpp',170915L,'b5378553ab95c63c934b554d6ca4e1906b8253ff3461c424bf75af16824602ad')
    ,@('tests/cpp/test_wim_original_only.cpp',21527L,'781d920f3680d0f5f8e4731c428ea415cd8e052814dbc7f99593a409bba87660')
    ,@('resources/licenses/store-candidate-license-notices.json',1715L,'258546f114cdab3edc3a1bbf9cc212514dad60d6f366e76debf59b8d2987fbbf')
    ,@('resources/licenses/license-notices.json',2264L,'be770750786f161cb08d4b7f8ac5ca2c2b65e81c3cb01d2db6f931c7da1d0d8e')
    ,@('docs/development/original-store-classic-wim-candidate.md',4250L,'396d8aa16e63d42f424d70f0056f6f8444ae30effc27d4f82a2c2bb0aa64d960')
    ,@('src/wim/classic/wim_classic_data_bindings.hpp',9909L,'a9429a3691ec57718bfa09fcbf7166b8d46194f0345edcd6ff2c0eb5d3bbf15e')
    ,@('src/wim/classic/wim_classic_directory_stream.hpp',11861L,'f84edac6ebeb3d0fba8f30775f3f87151e121dde5a746f1749299938559a4972')
    ,@('src/wim/classic/wim_classic_multi_image_inventory.hpp',14154L,'05ee98f8986457018de17146955a4e2b9ee245af300e0d263a2c95e370aaa897')
    ,@('src/wim/classic/wim_classic_multi_image_security_reference_inventory.hpp',16611L,'083e907919329a123c4859c963a549e02328cbba0cd06c70975aee9b9850a472')
    ,@('src/wim/classic/wim_classic_ordinary_attribute_payload_bindings.hpp',10743L,'6cfa73f13ae49f0938bf639b6ee431441e9dedaaf853698faabb247a733e870e')
    ,@('src/wim/classic/wim_classic_owned.hpp',7999L,'21bac92331b30c57fc964c03bc2425bec3881d125b6ca0fcbd9b515612e6f693')
    ,@('src/wim/classic/wim_classic_resource_stream.hpp',20983L,'ab7e4b3e218d4a261a6a83078b00a87ebe483ef7e3bffffd5d20f8df8ee3d015')
    ,@('src/wim/classic/wim_classic_security_reference_inventory.hpp',9606L,'e7512f349898bc62cd772f4abb7aee0a72ba9908331787ca001c2fd729823dc8')
    ,@('src/wim/classic/wim_classic_streamed_inventory.hpp',10175L,'d989169e1dd6b7805a56876ce18433f77d0838cc089dcc30891927fedd826724')
    ,@('src/wim/classic/wim_classic_unicode_data_bindings.hpp',9249L,'97bf5a00fcbee81ceb21678969c7dd8933f53769dee0619b45ce8edfaef3491f')
    ,@('src/wim/classic/wim_ingress.hpp',12117L,'f1116ca8b612da50f59253ecf8532736e8b8735dac0d576078b7cd643f0153a6')
    ,@('src/wim/classic/wim_legacy_sha1.hpp',4569L,'178229ece151b1b8e00d63dc453483d4e57d5bf59b8b2b1542bcce69ce0fd396')
    ,@('src/wim/classic/wim_legacy_sha1_stream.hpp',6767L,'25462be1bfa6167f3207aaffdee9a49d722f1949568fffdd38083bf18391b235')
    ,@('src/wim/classic/wim_lzx32_decode.hpp',15137L,'e2351a401f3d93a28d835badac36f507ceef19837b8a817fa583bcd37a303065')
    ,@('src/wim/classic/wim_raw_metadata.hpp',23894L,'479daea686709cf296226e6832b0644a0ee18374835890c338926e466294c749')
    ,@('src/wim/classic/wim_raw_owned_decode.hpp',3251L,'bea4a0139b713559a926ace484b866ddd04836b1e94ee8e2089bfe713d52225f')
    ,@('src/wim/classic/wim_security_dentry_references.hpp',17174L,'66d1a1af27c0e0dccb18c5e8a82db80734b1dbac2647a8a28ff9dbc2edc0b57a')
    ,@('src/wim/classic/wim_security_descriptor_inner.hpp',8492L,'0e0fee30e95121b713a223b2d122474593fbec7bc1e2514363de3edeeebd841a')
    ,@('src/wim/classic/wim_security_table_prefix.hpp',5921L,'ce14cb7986e1f502283ac737997ca61cb2e610cd7bcf66b09054f63fef54ae24')
    ,@('src/wim/wim_adapter.hpp',7083L,'3750c1fbd90dd247e17c756731ba5c4ced3204af0475299e2841ebecee32cf25')
    ,@('src/wim/wim_cabinet_codec.hpp',4980L,'750723442021a435cf22c775e9efe2a3ca6218e781350541171069b6df8315a9')
    ,@('src/wim/wim_inventory_admission.hpp',5656L,'6a081465e308450f27178df36f4e286e2b3ec132537c717bab953ae4192c48b2')
    ,@('tests/cpp/wim_cabinet_xpress_fixture.hpp',11705L,'bba5340957aab0ef45354935461a8950a3e75053363fa9f9d097c9c399289e6d')
    ,@('tests/cpp/wim_streamed_extraction_fixture.hpp',7952L,'f7a6396c2eab82c9571e2c315dff9965589a371ad7fbc76509696af437e72228')
    ,@('tests/cpp/wim_streamed_unicode_fixture.hpp',7291L,'d56f2beb3b6f90bf1b996baea976db159dc7852742e31ca3673c4b97e1fa2ead')
    ,@('tools/research/classic_wim_reference/wim_raw_writer.hpp',12617L,'29716f9758bdaae409878a6227b55b22426824e02f6739e86f87843ab60886ce')
    ,@('tools/research/classic_wim_reference/wim_raw_owned_decode.hpp',209L,'f10c8c09741ca925310d78cf4192c54221f3ac71781485a4119376b31a824f4a')
    ,@('tools/generate_license_notices_header.ps1',6810L,'81fafb0ec31b502a9cb43f2f2e24a013820ea168100d9bd5422b554498d6d0e8')
    ,@('LICENSES/AGPL-3.0-historical-root.txt',34495L,'30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237')
    ,@('third_party/miniz/LICENSE',1184L,'0115478d567121238cf6cc1c0c361926cf07a49d9e4c9e66da97fac6a01646b3')
    ,@('third_party/miniz/COMPONENT-NOTICES.txt',5350L,'13c8d42bc8f91e587407dd28eade0394a720ab4ccea7c5fd977655246b423f2d')
    ,@('third_party/bzip2/LICENSE',1891L,'67fc67381a47fe66f07b5f6705472d26314e6bcdf949f92c2cdde64521bbfdce')
    ,@('third_party/xz_embedded/COPYING',663L,'d9ff4f089509582e7b197e86f3d2d66948b89169f27c1f2349eb0d1ed4459309')
    ,@('third_party/lzma_sdk/LICENSE',15835L,'c01275a6f589734943fae41acff8ed833fdbd7fffb7b3b22d46af9eec00e8138')
    ,@('third_party/lz4/LICENSE',1311L,'8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c')
    ,@('third_party/lz4/COMPONENT-NOTICES.txt',3997L,'694846f3053289bd6c3e864246f0610e6da3dc380d0d8466aac91012422dd442')
    ,@('third_party/zstd/LICENSE',1549L,'7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8')
    ,@('third_party/zstd/COMPONENT-NOTICES-1.txt',41868L,'36471a7d64ddd9b991f5499325d7a12630f1fc2edf668af622a888781ce3d53b')
    ,@('third_party/zstd/COMPONENT-NOTICES-2.txt',41723L,'e60bd1bbc2bc1d556d3da836f1e6119ca3fd3d24a51f7425ede0d1f1fa2e3e4f')
    ,@('third_party/lhasa/COPYING.md',752L,'bf7b055c63205cfc1fea175ea7638f7e7f237bab3eabf2a9fd2bb5c8872edefb')
    ,@('third_party/lhasa/COMPONENT-NOTICES.txt',5433L,'81d89a877a75867b644c48a6867e86f0f980ab282b0c26e26e42097f288108e7')
)
function Assert-Gate([bool]$Ok) {
    if (!$Ok) { throw 'STORE_CLASSIC_GATE' }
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
        Assert-Gate ($size -gt 0 -and $size -le 268435456)
        $held = Read-Role $path ([long]$size)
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
function Read-Graph([string]$Build,$ZstdContext=$null,[ref]$ZstdGraphOut) {
    Assert-Gate (($null -eq $ZstdContext) -eq ($null -eq $ZstdGraphOut))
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
    $roots = @('flitzzip_cli','FlitzZip','flitzzip_wim_store_classic_candidate_tests')
    $queue = [Collections.Generic.Queue[string]]::new()
    foreach ($rootName in $roots) {
        $rootEntries = @($targets.Values | Where-Object { $_.name -ceq $rootName })
        Assert-Gate ($rootEntries.Count -eq 1); $queue.Enqueue($rootEntries[0].id)
    }
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $sourceCount = 0
    $coreCount = 0
    $profileCxxGroups = [ordered]@{
        flitzzip_core = 0; flitzzip_cli = 0; FlitzZip = 0; flitzzip_gui = 0
        flitzzip_wim_store_classic_candidate_tests = 0
    }
    $adapterCount = 0
    $fixtureCount = 0
    $zstdCount = 0
    $forbidden = '(?i)wimlib|libwim-15|amdhip64|hiprtc|flitzzip_gpu_hip|src[/\\]wim[/\\]wim_store_unavailable\.cpp'
    while ($queue.Count -gt 0) {
        $id = $queue.Dequeue()
        if (!$seen.Add($id)) { continue }
        Assert-Gate ($seen.Count -le 128 -and $targets.ContainsKey($id))
        $entry = $targets[$id]
        $obj = Read-Json ([string]$entry.jsonFile)
        Assert-Gate ($obj.id -ceq $id -and $obj.name -ceq $entry.name -and $obj.name -notmatch $forbidden)
        if ($obj.name -ceq 'flitzzip_core') { $coreCount++ }
        if ($obj.name -ceq 'libzstd_shared') {
            $zstdCount++
            if ($null -ne $ZstdContext) {
                Assert-Gate ($null -eq $ZstdGraphOut.Value)
                $ZstdGraphOut.Value=Get-ZstdGraphCompileReceipt $Repo $Build $ZstdContext $obj
            }
        }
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
                if ($normal -ceq 'src/wim/wim_adapter.cpp') {
                    Assert-Gate ($obj.name -ceq 'flitzzip_core'); $adapterCount++
                }
                if ($normal -ceq 'tests/cpp/test_wim_original_only.cpp') {
                    Assert-Gate ($obj.name -ceq 'flitzzip_wim_store_classic_candidate_tests'); $fixtureCount++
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
                if ($obj.name -cin @($profileCxxGroups.Keys) -and $group.language -ceq 'CXX') {
                    $profileCxxGroups[$obj.name]++
                    foreach ($define in @('FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=1',
                        'FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE=1',
                        'FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=0','FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=1',
                        'FLITZZIP_ENABLE_HIP=0')) {
                        $macro = $define.Substring(0,$define.IndexOf('='))
                        $defined = @($group.defines | Where-Object { $_.define -is [string] -and
                            ($_.define -ceq $macro -or
                             $_.define.StartsWith($macro+'=',[StringComparison]::Ordinal)) })
                        Assert-Gate ($defined.Count -eq 1 -and $defined[0].define -ceq $define)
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
    Assert-Gate ($coreCount -eq 1 -and @($profileCxxGroups.Values | Where-Object { $_ -le 0 }).Count -eq 0 -and
        $adapterCount -eq 1 -and $fixtureCount -eq 1 -and $zstdCount -eq 1 -and
        ($null -eq $ZstdContext -or $null -ne $ZstdGraphOut.Value))
    $cacheMap = $objects['cache-v2'].entries
    $flags = [ordered]@{
        FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE = 'ON'; FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING = 'OFF'
        FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE = 'ON'
        FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE = 'ON'; FLITZZIP_ENABLE_HIP = 'OFF'
        FLITZZIP_BUILD_GUI = 'ON'; FLITZZIP_BUILD_TESTS = 'ON'; FLITZZIP_BUILD_CPU_RESEARCH = 'OFF'
        FLITZZIP_BUILD_FUZZERS = 'OFF'; FLITZZIP_HIP_COVERAGE_MANIFEST = ''
        _FLITZZIP_CONFIGURED_WIM_GRAPH_PROFILE = 'original-store-classic-candidate'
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
    Assert-Gate ($guard.text.Contains('message(FATAL_ERROR "Original Store candidate stage A cannot install")') -and
        $guard.text.Contains('message(FATAL_ERROR "Classic WIM candidate builds cannot install")'))
    foreach ($stale in @('wimlib-1.14.5-win64-runtime','runtime-base.json','CPackConfig.cmake',
        'CPackSourceConfig.cmake','install_manifest.txt','libwim-15.dll','flitzzip-runtime-dependencies.json')) {
        Assert-Gate (!(Test-Path -LiteralPath (Join-Path $Build $stale)))
    }
    foreach ($config in @('Debug','Release','RelWithDebInfo','MinSizeRel')) {
        foreach ($stale in @('libwim-15.dll','flitzzip-runtime-dependencies.json')) {
            Assert-Gate (!(Test-Path -LiteralPath (Join-Path (Join-Path $Build $config) $stale)))
        }
    }
    foreach ($name in @('flitzzip_cli','FlitzZip','flitzzip_wim_store_classic_candidate_tests')) {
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
function Get-ClassicNoticeReceipt([string]$Build) {
    # Exact expected generated text independently reconstructed from the thirteen
    # fixed candidate notice sources and the pinned generator. No text output.
    $path = Join-Path $Build 'generated/flitzzip_license_notices.hpp'
    $held = Read-Role $path 158167L
    Assert-Gate ($held.bytes -eq 158167L -and
        $held.sha256 -ceq 'd5f63f8e6841133377a7f2a0f03af4d2ea4785d06b0d38c4fdd8fa76175afae2')
    return [ordered]@{ roles = 13; bytes = $held.bytes; sha256 = $held.sha256; mark = $held.mark }
}
function Get-BinaryReceipt([string]$Build) {
    $release = Join-Path $Build 'Release'
    $null = Ordinary $release $true
    $result = [ordered]@{}
    foreach ($name in @('flitzzip_cli.exe','FlitzZip.exe','libzstd.dll','flitzzip_wim_store_classic_candidate_tests.exe')) {
        $result[$name] = Read-PeRole (Join-Path $release $name) ($name -ceq 'libzstd.dll')
    }
    return $result
}
function Invoke-ClassicBuildReceipt([string]$Repo,$ZstdContext=$null) {
    Assert-Gate ((Test-ExactPath $Repo $env:GITHUB_WORKSPACE) -and
        $env:EXPECTED_MAIN -cmatch '\A[0-9a-f]{40}\z' -and $env:GITHUB_RUN_ID -cmatch '\A[1-9][0-9]{0,19}\z')
    Test-Checkout
    $script:classicGraphPhase = 'stock'
    $stockBefore = Get-RolePinReceipt $StockRoles $true
    $sourceBefore = Get-RolePinReceipt $SourceRoles $false
    Assert-Gate ($StockRoles.Count -eq 10 -and $SourceRoles.Count -eq 55)
    $zstdSourceBefore=$null
    if ($null -ne $ZstdContext) { $zstdSourceBefore=Get-ZstdProjectSourceReceipt $Repo $ZstdContext }
    $script:classicGraphPhase = 'private-root'
    $temp = (Ordinary $env:RUNNER_TEMP $true).FullName
    $Build = Join-Path $temp ('flitzzip-original-store-classic-' + $env:GITHUB_RUN_ID)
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
    $script:classicGraphPhase = 'configure'
    $cmake = [string]$StockRoles[0][1]
    $configure = @('-S',$Repo,'-B',$Build,'-G','Visual Studio 18 2026','-A','x64',
        '-T','v145,host=x64,version=14.52.37025',
        '-DCMAKE_GENERATOR_INSTANCE=C:\Program Files\Microsoft Visual Studio\18\Enterprise',
        '-DFLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=ON','-DFLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=OFF',
        '-DFLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE=ON',
        '-DFLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=ON','-DFLITZZIP_ENABLE_HIP=OFF',
        '-DFLITZZIP_BUILD_GUI=ON','-DFLITZZIP_BUILD_TESTS=ON','-DFLITZZIP_BUILD_CPU_RESEARCH=OFF',
        '-DFLITZZIP_BUILD_FUZZERS=OFF','-DFLITZZIP_HIP_COVERAGE_MANIFEST=',
        '-DCMAKE_VS_NUGET_PACKAGE_RESTORE=OFF','-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF',
        '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF','-DFETCHCONTENT_FULLY_DISCONNECTED=ON')
    $configureResult = Invoke-Owned $cmake $configure
    Test-Checkout
    Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $stockBefore -and
        (Get-RolePinReceipt $SourceRoles $false) -ceq $sourceBefore)
    $script:classicGraphPhase = 'graph'
    $zstdGraphBefore=$null
    $zstdExpected=$null
    $zstdPatchedBefore=$null
    $zstdProjectBefore=$null
    if ($null -ne $ZstdContext) {
        $graph=Read-Graph $Build $ZstdContext ([ref]$zstdGraphBefore)
        $zstdExpected=Get-ZstdExpectedObjectRows $Repo $Build $ZstdContext
        $zstdPatchedBefore=Get-ZstdPatchedSourceReceipt $Repo $Build $ZstdContext $true
        $zstdProjectBefore=Get-ZstdTargetProject $Build $zstdExpected
    } else { $graph=Read-Graph $Build }
    Assert-Generated $Build
    $script:classicGraphPhase = 'build'
    $buildArgs = @('--build',$Build,'--config','Release','--target','flitzzip_cli','FlitzZip',
        'flitzzip_wim_store_classic_candidate_tests','--parallel','2','--resolve-package-references=off')
    $buildResult = Invoke-Owned $cmake $buildArgs
    Test-Checkout
    Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $stockBefore -and
        (Get-RolePinReceipt $SourceRoles $false) -ceq $sourceBefore)
    Assert-Generated $Build
    $zstdGraphAfter=$null
    if ($null -ne $ZstdContext) {
        $graphAfter=Read-Graph $Build $ZstdContext ([ref]$zstdGraphAfter)
        Assert-Gate ((Get-ZstdEvidenceDigest $zstdGraphAfter) -ceq (Get-ZstdEvidenceDigest $zstdGraphBefore))
    } else { $graphAfter=Read-Graph $Build }
    Assert-Gate (($graphAfter | ConvertTo-Json -Compress) -ceq ($graph | ConvertTo-Json -Compress))
    $script:classicGraphPhase = 'binaries'
    $binaries = Get-BinaryReceipt $Build
    $script:classicGraphPhase = 'notice'
    $notice = Get-ClassicNoticeReceipt $Build
    $script:classicGraphPhase = 'fixture'
    $fixture = Join-Path (Join-Path $Build 'Release') 'flitzzip_wim_store_classic_candidate_tests.exe'
    $fixtureResult = Invoke-Owned -File $fixture -Argv ([string[]]@()) -Fixture $true
    $marker = 'FLITZ_WIM_ORIGINAL_STORE_CLASSIC_CANDIDATE state=PASS positive_archives=5 ordinary_inspect=5 generic_inspect=5 explicit_inspect=5 ordinary_verify=5 generic_verify=5 explicit_verify=5 ordinary_extract=5 generic_extract=5 explicit_extract=5 refused_archives=4 ordinary_generic_refusals=24 aliases=4 alias_refusals=28 alias_callbacks=0 alias_metadata=8 legacy_disabled_refusals=3 legacy_module=ABSENT parity=NO acl_apply=NO install=NO shipping=NO'
    Assert-Gate ($fixtureResult.lines -eq 1 -and $fixtureResult.fixture.Count -eq 1 -and $fixtureResult.fixture[0] -ceq $marker)
    $script:classicGraphPhase = 'repeat'
    Test-Checkout
    Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $stockBefore -and
        (Get-RolePinReceipt $SourceRoles $false) -ceq $sourceBefore)
    Assert-Generated $Build
    $zstdGraphFinal=$null
    if ($null -ne $ZstdContext) {
        $graphFinal=Read-Graph $Build $ZstdContext ([ref]$zstdGraphFinal)
        Assert-Gate ((Get-ZstdEvidenceDigest $zstdGraphFinal) -ceq (Get-ZstdEvidenceDigest $zstdGraphBefore))
    } else { $graphFinal=Read-Graph $Build }
    Assert-Gate (($graphFinal | ConvertTo-Json -Compress) -ceq ($graph | ConvertTo-Json -Compress) -and
        ((Get-BinaryReceipt $Build) | ConvertTo-Json -Depth 4 -Compress) -ceq
        ($binaries | ConvertTo-Json -Depth 4 -Compress) -and
        ((Get-ClassicNoticeReceipt $Build) | ConvertTo-Json -Compress) -ceq
        ($notice | ConvertTo-Json -Compress))
    $receipt = [ordered]@{
        state = 'OBSERVED_ORIGINAL_STORE_CLASSIC_GRAPH_AND_SYNTHETIC_FIXTURE'
        stockRoles = 10; sourceRoles = 55; graph = $graph; configure = $configureResult.code
        build = $buildResult.code; fixture = $fixtureResult.code; exactMarker = $marker
        peRoles = @($binaries.Keys | ForEach-Object { [ordered]@{
            role = $_; bytes = $binaries[$_].bytes; sha256 = $binaries[$_].sha256 } })
        noticeRoles = $notice.roles; noticeHeaderBytes = $notice.bytes; noticeHeaderSha256 = $notice.sha256
        wimEsdSwm = 'BOUNDED_CLASSIC_WIM_ONLY_NOT_PARITY'; hip = 'DISABLED'
        legacyRuntime = 'ABSENT_FIXED_BUILD_PATHS_AND_FIXTURE_MODULE'
        toolRights = 'UNASSESSED'; completeLinkOrImportClosure = 'UNASSESSED'; title = 'UNASSESSED'
        nativeFileIdentity = 'UNASSESSED'; effectiveAcl = 'UNASSESSED'; sac = 'UNASSESSED'
        store = 'UNASSESSED'; install = $false; package = $false; sign = $false; submit = $false
    }
    $zstd=$null
    if ($null -ne $ZstdContext) {
        $proof=Get-ZstdBuildTrackingReceipt $Repo $Build $ZstdContext $zstdExpected `
            $zstdSourceBefore $zstdPatchedBefore $zstdProjectBefore $zstdGraphFinal $binaries
        $zstd=[ordered]@{proof=$proof;expected=$zstdExpected;sourceBefore=$zstdSourceBefore
            patchedBefore=$zstdPatchedBefore;projectBefore=$zstdProjectBefore;graphCompile=$zstdGraphFinal}
    }
    return [ordered]@{
        build = $Build; graph = $graph; binaries = $binaries; notice = $notice
        receipt = $receipt; sourceBefore = $sourceBefore; stockBefore = $stockBefore; zstd=$zstd
    }
}
