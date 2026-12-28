# One-event private physical original-classic Store candidate; never packages or installs.
# Parent zero is dormant. A separately reviewed exact event must rebind the actual main parent.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ExpectedParent = '0000000000000000000000000000000000000000'
# Fixed source-only trial mode; no caller/environment selector. Native rearm is separate.
$R9PureOnly = $true

$ClassicPhysicalSourceRoles = @(
    ,@('resources/licenses/store-candidate-license-notices.json',1715L,'258546f114cdab3edc3a1bbf9cc212514dad60d6f366e76debf59b8d2987fbbf')
    ,@('LICENSES/AGPL-3.0-historical-root.txt',34495L,'30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237')
    ,@('SECURITY.md',3311L,'8cc186a17e163f33444ff2ee9a2e8de399005c60ed1718a08ad6812e173ed912')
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
    ,@('resources/brand/flitzzip-logo.svg',1157L,'cde0d6551f81a0c85fb1ad2804cd2a57baf49da3aae88ad9772e4934d55ab576')
    ,@('resources/store/original-store-classic-candidate-cli.md',2128L,'8114112ceeb951bf1ddb126c96a62dd3cfb3d854084e5f7cdff9212fbff338da')
    ,@('resources/store/original-store-classic-candidate-archive-format-support.md',1832L,'cef0d1b7954ce87185cec7933a74288a643e098e219336153f17863c03feb3e1')
    ,@('resources/store/original-store-classic-candidate-payload-plan.json',4429L,'7f523231be0041a0f23533e07c2f0bcec7cf5bb2b503a3af15553216c5fd4660')
    ,@('tools/ci/flitzzip_original_store_classic_private_payload.py',8795L,'5a288325e8aca06d330d208c00ee3c87318234fe348b134eb9dae01327be4bf8')
    ,@('tools/ci/flitzzip_original_store_classic_materialize.py',9184L,'eb948ee1b66c40fa987e0bb8e0c479af0a4b82a177d2a1fc3279922b23cf417b')
    ,@('tools/ci/flitzzip_original_store_stage_b_materialize.py',21169L,'8304923f597d4ff17ba80138f934b7a767034b95e7ef83ecd4078a3509f03a8d')
    ,@('tools/flitzzip_msix.py',54137L,'378d264c6bc17373636bd28dfa3116774dac23232af03bbd16cdb698e5cecf56')
    ,@('tools/ci/flitzzip_original_store_stage_b.py',18997L,'51d8d985794e897aebdb8b55f5989a27975ff2bbdd71348e160422c651707b8c')
    ,@('tools/ci/flitzzip_original_store_stage_b_producers.py',8247L,'b2c14800f84b11db83b6c33b548770589a7d273199d69a77f020c79187402cf5')
    ,@('tools/native_qualification/original_store_classic_zstd_source_receipt.ps1',135342L,'b568be26a8ad3791aa2ef540cbaaf5a29328550a37d76e7ab71fdc89975558d4')
    ,@('tools/native_qualification/zstd_same_build_source_relation.json',62837L,'680ffcb9de5bffedb3b45f4c3a0fe0632be54a8c743ca4e8ed361efc06af3308')
)
$ClassicPhysicalInputRoles = @(
    ,@('catalog.bin','resources/licenses/store-candidate-license-notices.json',1715L,'258546f114cdab3edc3a1bbf9cc212514dad60d6f366e76debf59b8d2987fbbf')
    ,@('root-license.bin','LICENSES/AGPL-3.0-historical-root.txt',34495L,'30e03737a2ee94f4af2303fbf90aae55a93a026b7046b9aa5702d537227e9237')
    ,@('security.bin','SECURITY.md',3311L,'8cc186a17e163f33444ff2ee9a2e8de399005c60ed1718a08ad6812e173ed912')
    ,@('miniz-license.bin','third_party/miniz/LICENSE',1184L,'0115478d567121238cf6cc1c0c361926cf07a49d9e4c9e66da97fac6a01646b3')
    ,@('miniz-component.bin','third_party/miniz/COMPONENT-NOTICES.txt',5350L,'13c8d42bc8f91e587407dd28eade0394a720ab4ccea7c5fd977655246b423f2d')
    ,@('bzip2-license.bin','third_party/bzip2/LICENSE',1891L,'67fc67381a47fe66f07b5f6705472d26314e6bcdf949f92c2cdde64521bbfdce')
    ,@('xz-license.bin','third_party/xz_embedded/COPYING',663L,'d9ff4f089509582e7b197e86f3d2d66948b89169f27c1f2349eb0d1ed4459309')
    ,@('lzma-license.bin','third_party/lzma_sdk/LICENSE',15835L,'c01275a6f589734943fae41acff8ed833fdbd7fffb7b3b22d46af9eec00e8138')
    ,@('lz4-license.bin','third_party/lz4/LICENSE',1311L,'8b58c446121a109ccf32edc094bba3010a3d85e4ee3702950db55e4d3e87736c')
    ,@('lz4-component.bin','third_party/lz4/COMPONENT-NOTICES.txt',3997L,'694846f3053289bd6c3e864246f0610e6da3dc380d0d8466aac91012422dd442')
    ,@('zstd-license.bin','third_party/zstd/LICENSE',1549L,'7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8')
    ,@('zstd-component-1.bin','third_party/zstd/COMPONENT-NOTICES-1.txt',41868L,'36471a7d64ddd9b991f5499325d7a12630f1fc2edf668af622a888781ce3d53b')
    ,@('zstd-component-2.bin','third_party/zstd/COMPONENT-NOTICES-2.txt',41723L,'e60bd1bbc2bc1d556d3da836f1e6119ca3fd3d24a51f7425ede0d1f1fa2e3e4f')
    ,@('lhasa-license.bin','third_party/lhasa/COPYING.md',752L,'bf7b055c63205cfc1fea175ea7638f7e7f237bab3eabf2a9fd2bb5c8872edefb')
    ,@('lhasa-component.bin','third_party/lhasa/COMPONENT-NOTICES.txt',5433L,'81d89a877a75867b644c48a6867e86f0f980ab282b0c26e26e42097f288108e7')
    ,@('mark.svg.bin','resources/brand/flitzzip-logo.svg',1157L,'cde0d6551f81a0c85fb1ad2804cd2a57baf49da3aae88ad9772e4934d55ab576')
    ,@('cli-doc.bin','resources/store/original-store-classic-candidate-cli.md',2128L,'8114112ceeb951bf1ddb126c96a62dd3cfb3d854084e5f7cdff9212fbff338da')
    ,@('format-doc.bin','resources/store/original-store-classic-candidate-archive-format-support.md',1832L,'cef0d1b7954ce87185cec7933a74288a643e098e219336153f17863c03feb3e1')
)
$ClassicPhysicalCodeRoles = @(
    ,@('flitzzip_original_store_classic_private_payload.py','tools/ci/flitzzip_original_store_classic_private_payload.py',8795L,'5a288325e8aca06d330d208c00ee3c87318234fe348b134eb9dae01327be4bf8')
    ,@('flitzzip_original_store_classic_materialize.py','tools/ci/flitzzip_original_store_classic_materialize.py',9184L,'eb948ee1b66c40fa987e0bb8e0c479af0a4b82a177d2a1fc3279922b23cf417b')
    ,@('flitzzip_original_store_stage_b_materialize.py','tools/ci/flitzzip_original_store_stage_b_materialize.py',21169L,'8304923f597d4ff17ba80138f934b7a767034b95e7ef83ecd4078a3509f03a8d')
    ,@('flitzzip_msix.py','tools/flitzzip_msix.py',54137L,'378d264c6bc17373636bd28dfa3116774dac23232af03bbd16cdb698e5cecf56')
    ,@('flitzzip_original_store_stage_b.py','tools/ci/flitzzip_original_store_stage_b.py',18997L,'51d8d985794e897aebdb8b55f5989a27975ff2bbdd71348e160422c651707b8c')
    ,@('flitzzip_original_store_stage_b_producers.py','tools/ci/flitzzip_original_store_stage_b_producers.py',8247L,'b2c14800f84b11db83b6c33b548770589a7d273199d69a77f020c79187402cf5')
)
$ClassicPhysicalJoins = @(
    ,@('gui.bin','bin/FlitzZip.exe')
    ,@('cli.bin','bin/flitzzip_cli.exe')
    ,@('zstd.bin','bin/libzstd.dll')
    ,@('catalog.bin','licenses/license-notices.json')
    ,@('root-license.bin','LICENSE')
    ,@('security.bin','SECURITY.md')
    ,@('cli-doc.bin','docs/cli.md')
    ,@('format-doc.bin','docs/archive-format-support.md')
    ,@('miniz-license.bin','licenses/third_party/miniz/LICENSE')
    ,@('miniz-component.bin','licenses/third_party/miniz/COMPONENT-NOTICES.txt')
    ,@('bzip2-license.bin','licenses/third_party/bzip2/LICENSE')
    ,@('xz-license.bin','licenses/third_party/xz_embedded/COPYING')
    ,@('lzma-license.bin','licenses/third_party/lzma_sdk/LICENSE')
    ,@('lz4-license.bin','licenses/third_party/lz4/LICENSE')
    ,@('lz4-component.bin','licenses/third_party/lz4/COMPONENT-NOTICES.txt')
    ,@('zstd-license.bin','licenses/third_party/zstd/LICENSE')
    ,@('zstd-component-1.bin','licenses/third_party/zstd/COMPONENT-NOTICES-1.txt')
    ,@('zstd-component-2.bin','licenses/third_party/zstd/COMPONENT-NOTICES-2.txt')
    ,@('lhasa-license.bin','licenses/third_party/lhasa/COPYING.md')
    ,@('lhasa-component.bin','licenses/third_party/lhasa/COMPONENT-NOTICES.txt')
    ,@('root-license.bin','licenses/LICENSES/AGPL-3.0-historical-root.txt')
)
$ClassicPhysicalTargets = @(
    'bin/FlitzZip.exe'
    'bin/flitzzip_cli.exe'
    'bin/libzstd.dll'
    'flitzzip-runtime-dependencies.json'
    'licenses/license-notices.json'
    'LICENSE'
    'SECURITY.md'
    'docs/cli.md'
    'docs/archive-format-support.md'
    'resources/brand/msix/StoreLogo.png'
    'resources/brand/msix/Square44x44Logo.png'
    'resources/brand/msix/Square150x150Logo.png'
    'licenses/LICENSES/AGPL-3.0-historical-root.txt'
    'licenses/third_party/miniz/LICENSE'
    'licenses/third_party/miniz/COMPONENT-NOTICES.txt'
    'licenses/third_party/bzip2/LICENSE'
    'licenses/third_party/xz_embedded/COPYING'
    'licenses/third_party/lzma_sdk/LICENSE'
    'licenses/third_party/lz4/LICENSE'
    'licenses/third_party/lz4/COMPONENT-NOTICES.txt'
    'licenses/third_party/zstd/LICENSE'
    'licenses/third_party/zstd/COMPONENT-NOTICES-1.txt'
    'licenses/third_party/zstd/COMPONENT-NOTICES-2.txt'
    'licenses/third_party/lhasa/COPYING.md'
    'licenses/third_party/lhasa/COMPONENT-NOTICES.txt'
)

$ClassicPythonRoles = @(
    @(0,'required-native','python.exe'),
    @(1,'required-native','python312.dll'),
    @(2,'required-native','DLLs\_elementtree.pyd'),
    @(3,'required-native','DLLs\pyexpat.pyd'),
    @(4,'required-native','DLLs\_hashlib.pyd'),
    @(5,'required-native','DLLs\libcrypto-3.dll'),
    @(6,'optional-companion','python3.dll'),
    @(7,'optional-companion','vcruntime140.dll'),
    @(8,'optional-companion','vcruntime140_1.dll'),
    @(9,'optional-companion','DLLs\libssl-3.dll'),
    @(10,'optional-companion','LICENSE.txt'),
    @(11,'required-source','Lib\hashlib.py'),
    @(12,'required-source','Lib\re\__init__.py'),
    @(13,'required-source','Lib\re\_compiler.py'),
    @(14,'required-source','Lib\re\_parser.py'),
    @(15,'required-source','Lib\re\_constants.py'),
    @(16,'required-source','Lib\re\_casefix.py'),
    @(17,'required-source','Lib\struct.py'),
    @(18,'required-source','Lib\xml\__init__.py'),
    @(19,'required-source','Lib\xml\etree\__init__.py'),
    @(20,'required-source','Lib\xml\etree\ElementTree.py'),
    @(21,'required-source','Lib\xml\etree\ElementPath.py'),
    @(22,'required-source','Lib\xml\parsers\__init__.py'),
    @(23,'required-source','Lib\xml\parsers\expat.py'),
    @(24,'required-source','Lib\dataclasses.py'),
    @(25,'required-source','Lib\pathlib.py'),
    @(26,'required-source','Lib\json\__init__.py'),
    @(27,'required-source','Lib\json\decoder.py'),
    @(28,'required-source','Lib\json\encoder.py'),
    @(29,'required-source','Lib\json\scanner.py'),
    @(30,'required-source','Lib\os.py'),
    @(31,'required-source','Lib\stat.py'),
    @(32,'required-source','Lib\ntpath.py'),
    @(33,'required-source','Lib\genericpath.py'),
    @(34,'required-source','Lib\fnmatch.py'),
    @(35,'required-source','Lib\urllib\parse.py'),
    @(36,'required-source','Lib\ipaddress.py'),
    @(37,'required-source','Lib\enum.py'),
    @(38,'required-source','Lib\types.py'),
    @(39,'required-source','Lib\functools.py'),
    @(40,'required-source','Lib\collections\__init__.py'),
    @(41,'required-source','Lib\collections\abc.py'),
    @(42,'required-source','Lib\_collections_abc.py'),
    @(43,'required-source','Lib\abc.py'),
    @(44,'required-source','Lib\copy.py'),
    @(45,'required-source','Lib\copyreg.py'),
    @(46,'required-source','Lib\keyword.py'),
    @(47,'required-source','Lib\inspect.py'),
    @(48,'required-source','Lib\dis.py'),
    @(49,'required-source','Lib\opcode.py'),
    @(50,'required-source','Lib\linecache.py'),
    @(51,'required-source','Lib\token.py'),
    @(52,'required-source','Lib\tokenize.py'),
    @(53,'required-source','Lib\contextlib.py'),
    @(54,'required-source','Lib\weakref.py'),
    @(55,'required-source','Lib\warnings.py'),
    @(56,'required-source','Lib\io.py'),
    @(57,'required-source','Lib\codecs.py'),
    @(58,'required-source','Lib\encodings\__init__.py'),
    @(59,'required-source','Lib\encodings\aliases.py'),
    @(60,'required-source','Lib\encodings\utf_8.py'),
    @(61,'absent-shadow','python312.zip'),
    @(62,'absent-shadow','python312._pth'),
    @(63,'absent-shadow','python._pth'),
    @(64,'absent-shadow','pyvenv.cfg'),
    @(65,'absent-shadow','Lib\sitecustomize.py'),
    @(66,'absent-shadow','Lib\usercustomize.py'),
    @(67,'absent-parent-shadow','pyvenv.cfg')
)
$ClassicPythonPriorShape = @(
    ,@(0,$true,104952L,32,6)
    ,@(1,$true,6945272L,32,6)
    ,@(2,$true,135160L,32,7)
    ,@(3,$true,205304L,32,7)
    ,@(4,$true,68976L,32,7)
    ,@(5,$true,5231472L,32,7)
    ,@(6,$true,70376L,32,6)
    ,@(7,$true,120400L,32,6)
    ,@(8,$true,49776L,32,6)
    ,@(9,$true,794992L,32,7)
    ,@(10,$true,36874L,32,6)
    ,@(11,$true,9602L,32,7)
    ,@(12,$true,16700L,32,8)
    ,@(13,$true,27169L,32,8)
    ,@(14,$true,42281L,32,8)
    ,@(15,$true,6150L,32,8)
    ,@(16,$true,5550L,32,8)
    ,@(17,$true,272L,32,7)
    ,@(18,$true,577L,32,8)
    ,@(19,$true,1638L,32,9)
    ,@(20,$true,76102L,32,9)
    ,@(21,$true,14420L,32,9)
    ,@(22,$true,175L,32,9)
    ,@(23,$true,256L,32,9)
    ,@(24,$true,63673L,32,7)
    ,@(25,$true,52487L,32,7)
    ,@(26,$true,14379L,32,8)
    ,@(27,$true,12882L,32,8)
    ,@(28,$true,16518L,32,8)
    ,@(29,$true,2507L,32,8)
    ,@(30,$true,41980L,32,7)
    ,@(31,$true,5680L,32,7)
    ,@(32,$true,32762L,32,7)
    ,@(33,$true,5468L,32,7)
    ,@(34,$true,6184L,32,7)
    ,@(35,$true,46938L,32,8)
    ,@(36,$true,81504L,32,7)
    ,@(37,$true,83648L,32,7)
    ,@(38,$true,11326L,32,7)
    ,@(39,$true,38949L,32,7)
    ,@(40,$true,53970L,32,8)
    ,@(41,$true,122L,32,8)
    ,@(42,$true,33262L,32,7)
    ,@(43,$true,6726L,32,7)
    ,@(44,$true,8704L,32,7)
    ,@(45,$true,7831L,32,7)
    ,@(46,$true,1137L,32,7)
    ,@(47,$true,130558L,32,7)
    ,@(48,$true,31032L,32,7)
    ,@(49,$true,13667L,32,7)
    ,@(50,$true,5985L,32,7)
    ,@(51,$true,2654L,32,7)
    ,@(52,$true,22164L,32,7)
    ,@(53,$true,28437L,32,7)
    ,@(54,$true,22187L,32,7)
    ,@(55,$true,22507L,32,7)
    ,@(56,$true,3681L,32,7)
    ,@(57,$true,37999L,32,7)
    ,@(58,$true,6058L,32,8)
    ,@(59,$true,16228L,32,8)
    ,@(60,$true,1047L,32,8)
    ,@(61,$false,0L,0,6)
    ,@(62,$false,0L,0,6)
    ,@(63,$false,0L,0,6)
    ,@(64,$false,0L,0,6)
    ,@(65,$false,0L,0,7)
    ,@(66,$false,0L,0,7)
    ,@(67,$false,0L,0,5)
)
function Assert-MetadataGate([bool]$Ok) {
    if (!$Ok) { throw 'METADATA_GATE' }
}
function Get-FullPath([string]$Path) {
    Assert-MetadataGate (![string]::IsNullOrWhiteSpace($Path) -and $Path.Length -le 1024)
    Assert-MetadataGate ($Path -cmatch '\A[A-Za-z]:\\(?:[^<>:"/\\|?*\x00-\x1f]+\\?)*\z' -and
        !$Path.EndsWith(' ') -and $Path -cnotmatch '(?:\A|\\)\.{1,2}(?:\\|\z)')
    foreach ($component in $Path.Substring(3).Split('\')) {
        Assert-MetadataGate ($component -cnotmatch '[ .]\z')
    }
    return [IO.Path]::GetFullPath($Path)
}
function Test-StockPath([string]$A, [string]$B) {
    return [string]::Equals((Get-FullPath $A),(Get-FullPath $B),[StringComparison]::OrdinalIgnoreCase)
}
function Get-DirectoryMark([string]$Path) {
    $fixed = Get-FullPath $Path
    $row = Get-Item -LiteralPath $fixed -Force
    Assert-MetadataGate ($row -is [IO.DirectoryInfo] -and $row.PSIsContainer -eq $true -and
        (Test-StockPath $row.FullName $fixed) -and
        (([uint32]$row.Attributes -band 0x10) -ne 0) -and
        (([uint32]$row.Attributes -band 0x455e40) -eq 0))
    return ('{0}:{1}:{2}' -f [uint32]$row.Attributes,$row.CreationTimeUtc.Ticks,$row.LastWriteTimeUtc.Ticks)
}
function Get-ParentReceipt([string]$Path) {
    $fixed = Get-FullPath $Path
    $roster = [Collections.Generic.List[string]]::new()
    $parent = [IO.Path]::GetDirectoryName($fixed)
    while (![string]::IsNullOrEmpty($parent)) {
        Assert-MetadataGate ($roster.Count -lt 32)
        $roster.Add((Get-FullPath $parent))
        $next = [IO.Path]::GetDirectoryName($parent)
        Assert-MetadataGate ($next -cne $parent)
        $parent = $next
    }
    Assert-MetadataGate ($roster.Count -ge 1 -and
        (Test-StockPath $roster[$roster.Count-1] ([IO.Path]::GetPathRoot($fixed))))
    $mark = [Collections.Generic.List[string]]::new()
    for ($i = $roster.Count-1; $i -ge 0; --$i) {
        $mark.Add((Get-DirectoryMark $roster[$i]))
    }
    return ,$mark.ToArray()
}
function Get-LiteralAttributeReceipt([string]$Path) {
    try {
        $raw = [IO.File]::GetAttributes($Path)
        return [ordered]@{ present = $true; attributes = [uint32]$raw }
    } catch {
        $ex = $_.Exception
        for ($i = 0; $i -lt 3 -and $ex -is [System.Management.Automation.MethodInvocationException]; ++$i) {
            Assert-MetadataGate ($null -ne $ex.InnerException)
            $ex = $ex.InnerException
        }
        if ($ex -is [IO.FileNotFoundException]) {
            return [ordered]@{ present = $false; attributes = [uint32]0 }
        }
        throw
    }
}
function Get-LeafReceipt([string]$Path,[string]$Kind,[int]$Ordinal) {
    $pathFixed = Get-FullPath $Path
    $parents = Get-ParentReceipt $pathFixed
    Assert-MetadataGate ($parents.Count -ge 1)
    $pre = Get-LiteralAttributeReceipt $pathFixed
    if (!$pre.present) {
        Assert-MetadataGate ($Kind -cin @('optional-companion','absent-shadow','absent-parent-shadow'))
        Assert-MetadataGate (($parents | ConvertTo-Json -Compress) -ceq
            ((Get-ParentReceipt $pathFixed) | ConvertTo-Json -Compress))
        $post = Get-LiteralAttributeReceipt $pathFixed
        Assert-MetadataGate (!$post.present -and
            (($parents | ConvertTo-Json -Compress) -ceq ((Get-ParentReceipt $pathFixed) | ConvertTo-Json -Compress)))
        return [ordered]@{ ordinal = $Ordinal; roleClass = $Kind; present = $false; bytes = 0
            attributes = 0; created = 0; modified = 0; parentDepth = $parents.Count }
    }
    Assert-MetadataGate ($Kind -cin @('required-native','optional-companion','required-source'))
    $item = Get-Item -LiteralPath $pathFixed -Force
    Assert-MetadataGate ($item -is [IO.FileInfo] -and $item.PSIsContainer -eq $false -and
        (Test-StockPath $item.FullName $pathFixed) -and
        $pre.attributes -eq [uint32]$item.Attributes -and
        (($pre.attributes -band 0x455e50) -eq 0))
    $length = [long]$item.Length
    $created = $item.CreationTimeUtc.Ticks
    $modified = $item.LastWriteTimeUtc.Ticks
    Assert-MetadataGate ($length -gt 0 -and $length -le 67108864)
    Assert-MetadataGate (($parents | ConvertTo-Json -Compress) -ceq
        ((Get-ParentReceipt $pathFixed) | ConvertTo-Json -Compress))
    $post = Get-LiteralAttributeReceipt $pathFixed
    $again = Get-Item -LiteralPath $pathFixed -Force
    Assert-MetadataGate ($post.present -and $post.attributes -eq $pre.attributes -and
        $again -is [IO.FileInfo] -and $again.PSIsContainer -eq $false -and
        (Test-StockPath $again.FullName $pathFixed) -and
        [uint32]$again.Attributes -eq $pre.attributes -and
        [long]$again.Length -eq $length -and $again.CreationTimeUtc.Ticks -eq $created -and
        $again.LastWriteTimeUtc.Ticks -eq $modified -and
        (($parents | ConvertTo-Json -Compress) -ceq ((Get-ParentReceipt $pathFixed) | ConvertTo-Json -Compress)))
    return [ordered]@{ ordinal = $Ordinal; roleClass = $Kind; present = $true; bytes = $length
        attributes = $pre.attributes; created = $created; modified = $modified; parentDepth = $parents.Count }
}
function Get-RoleReceipt([string]$Root) {
    $out = [Collections.Generic.List[object]]::new()
    $total = [long]0
    $rootParents = Get-ParentReceipt $Root
    $rootMark = Get-DirectoryMark $Root
    foreach ($row in $ClassicPythonRoles) {
        $script:ordinal = [int]$row[0]
        $kind = [string]$row[1]
        $relative = [string]$row[2]
        Assert-MetadataGate ($relative -cmatch '\A[A-Za-z0-9_.-]+(?:\\[A-Za-z0-9_.-]+)*\z' -and
            $relative -cnotmatch '(?:\A|\\)\.{1,2}(?:\\|\z)')
        $base = if ($kind -ceq 'absent-parent-shadow') { [IO.Path]::GetDirectoryName($Root) } else { $Root }
        $fixed = Get-FullPath ([IO.Path]::Combine($base,$relative))
        Assert-MetadataGate ($fixed.StartsWith($base+'\',[StringComparison]::OrdinalIgnoreCase))
        $receipt = Get-LeafReceipt $fixed $kind $script:ordinal
        Assert-MetadataGate ($receipt.bytes -ge 0 -and $receipt.bytes -le 268435456-$total)
        $total += [long]$receipt.bytes
        $out.Add($receipt)
    }
    Assert-MetadataGate ($out.Count -eq 68 -and
        (($rootParents | ConvertTo-Json -Compress) -ceq ((Get-ParentReceipt $Root) | ConvertTo-Json -Compress)) -and
        (Get-DirectoryMark $Root) -ceq $rootMark)
    return [ordered]@{ rows = $out.ToArray(); nominalBytes = $total }
}
function Assert-PriorShape($Observation) {
    Assert-MetadataGate ($Observation.rows.Count -eq 68 -and $ClassicPythonPriorShape.Count -eq 68 -and
        $Observation.nominalBytes -eq 14937287L)
    for ($i=0; $i -lt 68; ++$i) {
        $row = $Observation.rows[$i]; $prior = $ClassicPythonPriorShape[$i]
        $script:ordinal = $i
        Assert-MetadataGate ($prior[0] -eq $i -and $row.ordinal -eq $i -and
            $row.roleClass -ceq [string]$ClassicPythonRoles[$i][1] -and $row.present -eq $prior[1] -and
            $row.bytes -eq $prior[2] -and $row.attributes -eq $prior[3] -and $row.parentDepth -eq $prior[4])
    }
}
function Get-StockRootDigest([string]$Root) {
    $raw = [Text.UTF8Encoding]::new($false,$true).GetBytes((Get-FullPath $Root).ToUpperInvariant())
    try { return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($raw)).ToLowerInvariant() }
    finally {
        try { [Array]::Clear($raw,0,$raw.Length) }
        catch { $script:classicStockCloseKnown=$false; throw }
    }
}
$ClassicPythonStrong = @(
    '4d6f5f81a4bca11191c4c7c6b43632694d0a4ce74e068619d8fdc161d469859a'
    '9a0e3435aaa680d868150f87ab3e388ad2eebc22f87e036155c7b4eda8cd2120'
    '5009a9a53c03ef8387443b5cf6ce08e5c3a79727466a0b931c5bbca915bf89ca'
    'd615e193d1affcdbfe504e90d3621cbdcff94bf72b79d899126534507fd6d27a'
    '03d233dbace599168eaffec823de6ed7beec8c2a4ebfe9b8a3d8e042a59af3ba'
    'ccfffddcd3defb8d899026298af9af43bc186130f8483d77e97c93233d5f27d7'
    'fb975a606e7fbf74f64260e3f60c3490b4f74a183c0926fd6ed1ac4c52ac7b1c'
    '052ad6a20d375957e82aa6a3c441ea548d89be0981516ca7eb306e063d5027f4'
    '6a99bc0128e0c7d6cbbf615fcc26909565e17d4ca3451b97f8987f9c6acbc6c8'
    '007142039f04d04e0ed607bda53de095e5bc6a8a10d26ecedde94ea7d2d7eefe'
    'e502c6b880ff58d614901495a9009c136539cd0b1e2a2abb8fc00b934c203419'
    'f0c8900585062c567a283cb782c3c867f86c38516e30f1f98a04ffa775b9a013'
    '778cdca1fe51cddb7671d7a158c6bdecee1b7967e9f4a0ddf41cfb5320568c42'
    '618f17add086b1dc5314a4e68e9b02a7072cbfb0a401791fd5963dabcd03098c'
    'bcc84f06d54e2d28506350a60bc1aaaa0efda4221f4ceeb05b2d0f48c712c479'
    '8df304954ca75dcd98b9f1f5e3cb5347adc6eaccfc461a94ab914e1b0085e9ab'
    'b0dee234e5f8096fc9c1b035ec52d0b1b50cc1f3aea20b360b8be902e53ac752'
    'eadbcc540c3b6496e52449e712eca3694e31e1d935af0f1e26cff0e3cc370945'
    '8e7bc2b8a9974751e0bf0be8e8fd3c116fb0ed2ff2e372f693a7e3659a46f8dc'
    'a2006c512205ba0e5c96b2a4bdcff89bfdd02f18ef076f3e1fc70f11ced93423'
    'bd8570fa4b3c22dcdb7510ae02a98d6a87d317007cdb8402cc16ca19fa4350ef'
    '9cf2c5248524016c9044bdfe5f81ac1c9ad6edc0a04ac8433a33ead7f7d52413'
    'd78a708d6cfdccd02037debb3e65d5815c82a0ba66eec2aabac29ac730b5d230'
    '4fccb4bc00f1ba7baac14413b180c87a34a77d49a854f1ad9fbca199dfc2ddeb'
    '3a445bf68189aa04546431ff21084971adfe07bf0bf6639105472c855d0e053b'
    'cd1557dedcaa1be0459cd59760c5ebac83a3e412e0e1b5bc0b1a82a19563a090'
    'feb17670e443e5db2723f217727dcc5d5e155c40e4e6935b16061c88542f24e7'
    '9f4cc83197bf1b13fee3ce71a044a4b4987a7eeecd8768206abd31a78e0a3d16'
    '497cc84d2b3936f2a25ec6e561a9a3266c4bc4c9661f5841c3b6ec31eaa0edb9'
    'b2577f9db9f69a0a27f251776349238b17b8b214a01128e7477b0f7d8e24a186'
    'c1549bf7ce4acf22f760f5076149afa5250faf24bcab9515890f590ee78d927b'
    'e514fd41e2933dd1f06be315fb42a62e67b33d04571435a4815a18f490e0f6ce'
    'e62526627fe0129120e452f99b05b84965a57451e5ad8d29f0d5f3276cc2c489'
    'c540a28c560234d4d00d3451dfdde05b404f81a38bde87086ce8773021e1cc1b'
    '146d27a2853cd14c95ee49cc6130b9f84e2a56618dd1be695cddb20489460425'
    '8e1026b2de5fb7ef9265bf512b6ba11923c3a8bfa48a8b2158475c07c255e1a1'
    '98e5d9e9235c4381265d84d3b4d8125822cbfbe352e747190c8be877f6cec2d5'
    '5f6126ee55609a8fc27be206803703597e2efdcaad1fb80ab975ecd0e63cd6aa'
    'd7ce485ecd8d4d1531d8f710e538b4d1a49378afacb6ff9231e48c645a9fa95e'
    'f0ca5dd563498f8971e410fe9f37083cfcff2052a0f48efcfbe07d6975754864'
    '58d1f234b7845ff280f8a195a795f206bc62ce42732caecaf06e6a133ddd6f15'
    '7ad86878712fc6682863f12208f4ced5daf2dd82b6ff5ed58207de29d0efa410'
    'd0c7b4810d0d6e22968223599e2051aa2148c8ce435cad8798644e7b682a9147'
    'd51c54428495cd62a5da4360315fa84f692b5aa9db21be986b3e14a83f7cf288'
    '4a28a8fae74106d128ddeed0b59ef38deab2f7b8b9d3bd006130c3cf75b42d34'
    'ea2363638fe83e8e5b007013a821841371a615d99414b3c2f8f19152ca109a07'
    '1f28f509383273238ad86eda04a96343fa0dc10eeaf3189439959d75cdac0a0b'
    '07ff418cda6eb3f187cdb83b51e7da34e9524ed3cb68235dbcd0efcbde49014c'
    '123add22ba17877928a397a279ec7f59c822bbfc6a381423955d8fdf7e47fa54'
    '3edc2765efb81769f13e958c742f77159cfe6466d2298f656c5a31274ee6537d'
    '30af1d7d7d3c999bb1ee983f3228f8964b5d59ded653ab018d31b73f25a2576f'
    'b4324f039278fa84f7a6fd0b9c51190216ac0cac19e5b1ea4282d8919a114693'
    'f386e9870735b6ba7ce4893c0faf0475fe5b6a5f47da7d717433fc488a7bb3b0'
    'a53b1db774f19c6b1e4320c2bc64058c49e3fba58b20b9c1158e5a8d02069890'
    '6721c34ba3c404bf4a443890ed374b546a870c958935a6aa4fdf634876a5a980'
    '0cdd7709b5f38f2a3a1d84893d5d652eaaffd96fb1182e953513998ed09a2e34'
    'd70646d9c063dd0ac4293591639de75a100731d9f091f916fbca4857cd8a044e'
    '000cf1d683c677ed3de6d8e284376f81def4b91f93d68ee41bdf07c4e04cea77'
    '8b997e9f7beef09de01c34ac34191866d3ab25e17164e08f411940b070bc3e74'
    '1893cfb597bc5eafd38ef03ac85d8874620112514eb42660408811929cc0d6f8'
    '9c54c7db8ce0722ca4ddb5f45d4e170357e37991afb3fcdc091721bf6c09257e'
    $null
    $null
    $null
    $null
    $null
    $null
    $null
)

function Get-StockHoldDigest($Witness) {
    $stream = $Witness.stream
    $path = $Witness.path
    $expected = $Witness.expected
    $preText = $Witness.preText
    $parentText = $Witness.parentText
    Assert-MetadataGate ($stream.Length -eq [long]$expected.bytes -and
        (ConvertTo-Json -InputObject (Get-LeafReceipt $path $expected.roleClass $expected.ordinal) -Compress) -ceq $preText -and
        (ConvertTo-Json -InputObject (Get-ParentReceipt $path) -Compress) -ceq $parentText)
    $stream.Position = 0
    $first = Hex ([Security.Cryptography.SHA256]::HashData($stream))
    Assert-MetadataGate ($stream.Position -eq [long]$expected.bytes -and $stream.ReadByte() -eq -1 -and
        $first -ceq $Witness.sha256 -and
        (ConvertTo-Json -InputObject (Get-LeafReceipt $path $expected.roleClass $expected.ordinal) -Compress) -ceq $preText)
    $stream.Position = 0
    $second = Hex ([Security.Cryptography.SHA256]::HashData($stream))
    Assert-MetadataGate ($stream.Position -eq [long]$expected.bytes -and $stream.ReadByte() -eq -1 -and
        $stream.Length -eq [long]$expected.bytes -and $first -ceq $second -and
        (ConvertTo-Json -InputObject (Get-LeafReceipt $path $expected.roleClass $expected.ordinal) -Compress) -ceq $preText -and
        (ConvertTo-Json -InputObject (Get-ParentReceipt $path) -Compress) -ceq $parentText)
}

function Open-ClassicPythonRoleSet($Owned) {
    $toolcache = Get-FullPath $env:RUNNER_TOOL_CACHE
    Assert-MetadataGate ((Test-StockPath $toolcache $env:AGENT_TOOLSDIRECTORY) -and
        !$toolcache.EndsWith('\') -and $toolcache.Length -le 512)
    $fixed = Get-FullPath ([IO.Path]::Combine($toolcache,'Python','3.12.10','x64'))
    $rootDigest = Get-StockRootDigest $fixed
    Assert-MetadataGate ($rootDigest -ceq '62f37c1fa6423438e8831efe8672e8351041449b5218f22b7ba541a26f85a129')
    $first = Get-RoleReceipt $fixed
    Assert-PriorShape $first
    $second = Get-RoleReceipt $fixed
    Assert-PriorShape $second
    $firstText = ConvertTo-Json -InputObject $first -Depth 6 -Compress
    Assert-MetadataGate (($second | ConvertTo-Json -Depth 6 -Compress) -ceq $firstText -and
        $ClassicPythonStrong.Count -eq 68 -and $Owned.Count -eq 0)
    $reserved = 0L
    foreach ($row in $first.rows) {
        $script:ordinal = [int]$row.ordinal
        $sha = $ClassicPythonStrong[$script:ordinal]
        if (!$row.present) { Assert-MetadataGate ($null -eq $sha); continue }
        Assert-MetadataGate ($sha -cmatch '\A[0-9a-f]{64}\z' -and
            $row.bytes -gt 0 -and $row.bytes -le 67108864L -and $row.bytes -le 14937287L-$reserved)
        $reserved += [long]$row.bytes
    }
    Assert-MetadataGate ($reserved -eq 14937287L)
    foreach ($row in $first.rows) {
        if (!$row.present) { continue }
        $script:ordinal = [int]$row.ordinal
        $role = $ClassicPythonRoles[$script:ordinal]
        $path = Get-FullPath ([IO.Path]::Combine($fixed,[string]$role[2]))
        Assert-MetadataGate ($path.StartsWith($fixed+'\',[StringComparison]::OrdinalIgnoreCase) -and
            $role[0] -eq $row.ordinal -and $role[1] -ceq $row.roleClass)
        $parents = Get-ParentReceipt $path
        $preText = ConvertTo-Json -InputObject $row -Compress
        Assert-MetadataGate ((ConvertTo-Json -InputObject (Get-LeafReceipt $path $row.roleClass $row.ordinal) -Compress) -ceq $preText)
        # Reserve the complete witness before opening a direct file owner.
        $witness = [ordered]@{
            stream = $null; path = $path; expected = $row; preText = $preText
            parentText = ConvertTo-Json -InputObject $parents -Compress
            sha256 = $ClassicPythonStrong[$script:ordinal]
        }
        $Owned.Add($witness)
        $stream = $null
        try {
            $stream = [IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
            $witness.stream = $stream
        } catch {
            $script:classicStockCloseKnown = $false
            if ($null -ne $stream) {
                try { $stream.Dispose() } catch { $script:classicStockCloseKnown = $false }
                $witness.stream = $null
            }
            throw
        }
        Get-StockHoldDigest $witness
    }
    Assert-MetadataGate ($Owned.Count -eq 61 -and
        (ConvertTo-Json -InputObject (Get-RoleReceipt $fixed) -Depth 6 -Compress) -ceq $firstText)
    return [ordered]@{ root = $fixed; firstText = $firstText; executable = $Owned[0].path }
}

function Assert-ClassicPythonRoleSet($State,$Owned) {
    Assert-MetadataGate ($Owned.Count -eq 61 -and
        (ConvertTo-Json -InputObject (Get-RoleReceipt $State.root) -Depth 6 -Compress) -ceq $State.firstText)
    foreach ($witness in $Owned) { Get-StockHoldDigest $witness }
    Assert-MetadataGate ((ConvertTo-Json -InputObject (Get-RoleReceipt $State.root) -Depth 6 -Compress) -ceq $State.firstText)
}

function Close-ClassicPythonRoleSet($Owned) {
    for ($i=$Owned.Count-1; $i -ge 0; --$i) {
        $witness=$Owned[$i]
        if ($null -eq $witness.stream) { continue }
        try {
            $witness.stream.Dispose()
            $witness.stream=$null
            $expected=$witness.expected
            Assert-MetadataGate ((ConvertTo-Json -InputObject (Get-LeafReceipt $witness.path $expected.roleClass $expected.ordinal) -Compress) -ceq
                $witness.preText -and
                (ConvertTo-Json -InputObject (Get-ParentReceipt $witness.path) -Compress) -ceq $witness.parentText)
        } catch { $script:classicStockCloseKnown = $false }
    }
    $Owned.Clear()
    Assert-MetadataGate ($script:classicStockCloseKnown)
}


# Parent-side physical input/output custody for the separate private classic profile.
# Caller precharges all19 input bytes before creating any private input directories.
# Not native FileId/ACL, hostile-concurrency, loader, package or release evidence.
function Get-PhysicalParentReceipt([string]$Path) {
    # Root-to-leaf preflight, with only our separately reserved payload-stage
    # root's intended child-creation mtime omitted. Never omit source or
    # other ancestor timestamps. This is nominal, not native identity.
    $fixed=Get-FullPath $Path
    $roster=[Collections.Generic.List[string]]::new()
    $parent=[IO.Path]::GetDirectoryName($fixed)
    while (![string]::IsNullOrEmpty($parent)) {
        Assert-Gate ($roster.Count -lt 32)
        $roster.Add((Get-FullPath $parent))
        $next=[IO.Path]::GetDirectoryName($parent)
        Assert-Gate ($next -cne $parent)
        $parent=$next
    }
    Assert-Gate ($roster.Count -ge 1 -and
        (Test-StockPath $roster[$roster.Count-1] ([IO.Path]::GetPathRoot($fixed))))
    $marks=[Collections.Generic.List[string]]::new()
    for ($i=$roster.Count-1; $i -ge 0; --$i) {
        $mark=Get-DirectoryMark $roster[$i]
        if (Test-StockPath $roster[$i] $script:classicOwnedPayloadRoot) {
            $mark=$mark.Substring(0,$mark.LastIndexOf(':'))
        }
        $marks.Add($mark)
    }
    return ,$marks.ToArray()
}
function Assert-PhysicalPin($Witness) {
    $stream = $Witness.stream
    $path = $Witness.path
    $mark = $Witness.mark
    $parent = $Witness.parent
    $length = $Witness.bytes
    Assert-Gate ($stream.Length -eq $length -and (Mark (Ordinary $path $false)) -ceq $mark -and
        (ConvertTo-Json -InputObject (Get-PhysicalParentReceipt $path) -Compress) -ceq $parent)
    $stream.Position = 0
    $first = Hex ([Security.Cryptography.SHA256]::HashData($stream))
    Assert-Gate ($stream.Position -eq $length -and $stream.ReadByte() -eq -1 -and $first -ceq $Witness.sha256 -and
        (Mark (Ordinary $path $false)) -ceq $mark)
    $stream.Position = 0
    $second = Hex ([Security.Cryptography.SHA256]::HashData($stream))
    Assert-Gate ($stream.Position -eq $length -and $stream.ReadByte() -eq -1 -and
        $first -ceq $second -and $stream.Length -eq $length -and (Mark (Ordinary $path $false)) -ceq $mark -and
        (ConvertTo-Json -InputObject (Get-PhysicalParentReceipt $path) -Compress) -ceq $parent)
}
function Open-PhysicalPin([string]$Path,[long]$Length,[string]$Strong,$Owned) {
    Assert-Gate ($Length -gt 0 -and $Length -le 33554432L -and $Strong -cmatch '\A[0-9a-f]{64}\z' -and
        $Owned.Count -lt 128)
    $fullPath=Get-FullPath $Path
    $parents=Get-PhysicalParentReceipt $fullPath
    $item=Ordinary $fullPath $false
    Assert-Gate ($item -is [IO.FileInfo] -and $item.Length -eq $Length)
    $markBefore=Mark $item
    # Complete the witness and register its empty owner slot before Open.
    $witness=[ordered]@{
        stream=$null; path=$fullPath; bytes=$Length; sha256=$Strong; mark=$markBefore
        parent=ConvertTo-Json -InputObject $parents -Compress
    }
    $Owned.Add($witness)
    $stream=$null
    try {
        $stream=[IO.File]::Open($fullPath,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        $witness.stream=$stream
    } catch {
        $script:classicPhysicalCloseKnown=$false
        if ($null -ne $stream) {
            try { $stream.Dispose() } catch { $script:classicPhysicalCloseKnown=$false }
            $witness.stream=$null
        }
        throw
    }
    Assert-PhysicalPin $witness
    return $witness
}
function Copy-PhysicalPin($Witness,[string]$Destination) {
    Assert-PhysicalPin $Witness
    $null=Get-ParentReceipt $Destination
    $missing=Get-LiteralAttributeReceipt $Destination
    Assert-Gate (!$missing.present)
    $written=0L
    $buffer=[byte[]]::new(65536)
    try {
        try { $out=[IO.File]::Open($Destination,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
        try {
            $Witness.stream.Position=0
            while ($written -lt $Witness.bytes) {
                $want=[int][Math]::Min([long]$buffer.Length,[long]$Witness.bytes-$written)
                $got=$Witness.stream.Read($buffer,0,$want)
                Assert-Gate ($got -gt 0 -and $got -le $want)
                $out.Write($buffer,0,$got)
                $written+=$got
            }
            Assert-Gate ($Witness.stream.ReadByte() -eq -1 -and $out.Length -eq $Witness.bytes)
            $out.Flush($true)
        } finally {
            try { $out.Dispose() } catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    } finally {
        try { [Array]::Clear($buffer,0,$buffer.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
    Assert-PhysicalPin $Witness
    # The containing input directory is still being populated. Only after
    # its complete roster is sealed will a continuous destination pin be opened.
    $after=Read-Role $Destination $Witness.bytes
    Assert-Gate ($after.bytes -eq $Witness.bytes -and $after.sha256 -ceq $Witness.sha256)
}
function Close-PhysicalPinSet($Owned) {
    for ($i=$Owned.Count-1; $i -ge 0; --$i) {
        $witness=$Owned[$i]
        if ($null -eq $witness.stream) { continue }
        try {
            $witness.stream.Dispose()
            $witness.stream=$null
            Assert-Gate ((Mark (Ordinary $witness.path $false)) -ceq $witness.mark -and
                (ConvertTo-Json -InputObject (Get-PhysicalParentReceipt $witness.path) -Compress) -ceq $witness.parent)
        } catch { $script:classicPhysicalCloseKnown=$false }
    }
    $Owned.Clear()
    Assert-Gate ($script:classicPhysicalCloseKnown)
}

function Assert-DirectGate([bool]$Ok,[string]$Label) {
    if (!$Ok) {
        $script:classicDirectCause=$Label
        throw 'CLASSIC_DIRECT_GATE'
    }
}
function Invoke-ClassicPythonDirect([string]$exe,[string[]]$arguments,[string]$cwd,[hashtable]$variables,[int]$milliseconds){
    Assert-DirectGate (-not $script:unknownDirect -and $script:directCount -lt 1 -and $milliseconds -eq 240000 -and $script:buildWatch.ElapsedMilliseconds-lt2400000) 'DIRECT_SCOPE'
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe;$start.WorkingDirectory=$cwd;$start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true;$start.RedirectStandardInput=$true;$start.CreateNoWindow=$true
    $start.Environment.Clear()
    foreach($k in $variables.Keys){$start.Environment[$k]=[string]$variables[$k]}
    foreach($arg in $arguments){$start.ArgumentList.Add($arg)}
    $p=[Diagnostics.Process]::new();$p.StartInfo=$start
    $script:unknownDirect=$true;$script:directCount++
    $watch=[Diagnostics.Stopwatch]::StartNew()
    Assert-DirectGate ($p.Start()) 'DIRECT_START'
    $p.StandardInput.Close()
    # Process.Close leaves caller-accessed SyncMode readers to their owner.
    # Retain exactly these two readers; their BaseStreams are borrowed.
    $stdoutOwner=$p.StandardOutput
    $stderrOwner=$p.StandardError
    $out=[byte[]]::new(1048577);$err=[byte[]]::new(65537)
    $states=@(
      [pscustomobject]@{stream=$stdoutOwner.BaseStream;buffer=$out;limit=1048576;used=0;eof=$false;task=$null},
      [pscustomobject]@{stream=$stderrOwner.BaseStream;buffer=$err;limit=65536;used=0;eof=$false;task=$null}
    )
    foreach($s in $states){
        Assert-DirectGate ($s.buffer.Length-eq($s.limit+1) -and $s.limit-in@(1048576,65536)) 'DIRECT_BUFFER_GEOMETRY'
        $s.task=$s.stream.ReadAsync($s.buffer,0,$s.buffer.Length)
    }
    while($true){
        foreach($s in $states){
            if($s.eof -or -not $s.task.IsCompleted){continue}
            $n=[int]$s.task.GetAwaiter().GetResult()
            Assert-DirectGate ($n -ge 0 -and $n -le $s.buffer.Length-$s.used) 'DIRECT_READ'
            if($n -eq 0){$s.eof=$true;continue}
            $s.used+=$n
            Assert-DirectGate ($s.used-le$s.limit) 'DIRECT_OUTPUT_CAP'
            $next=$s.buffer.Length-$s.used
            Assert-DirectGate ($next-gt0) 'DIRECT_POSITIVE_READ'
            $s.task=$s.stream.ReadAsync($s.buffer,$s.used,$next)
        }
        if($states[0].eof -and $states[1].eof -and $p.HasExited){break}
        Assert-DirectGate ($watch.ElapsedMilliseconds -lt $milliseconds -and $script:buildWatch.ElapsedMilliseconds-lt2400000) 'DIRECT_DEADLINE'
        [Threading.Thread]::Sleep(10)
    }
    # Measured R5: HasExited and dual EOF can precede the process-handle signal.
    # Preserve the first zero-wait observation; at most one bounded natural wait
    # only if it is false, with unchanged local and aggregate deadlines.
    $localMs=$watch.ElapsedMilliseconds;$localGood=$localMs -lt $milliseconds
    $globalMs=-1L;$globalGood=$false;$wait0Called=$false;$wait0Good=$false
    $waitBound=0;$waitCalled=$false;$waitGood=$false
    $preWaitLocal=-1L;$preWaitGlobal=-1L;$postLocal=-1L;$postGlobal=-1L
    if($localGood){
        $globalMs=$script:buildWatch.ElapsedMilliseconds;$globalGood=$globalMs-lt2400000
        if($globalGood){
            $wait0Called=$true;$wait0Good=$p.WaitForExit(0);$waitGood=$wait0Good
            if(-not $wait0Good){
                $preWaitLocal=$watch.ElapsedMilliseconds;$preWaitGlobal=$script:buildWatch.ElapsedMilliseconds
                $remaining=[Math]::Min([long]$milliseconds-$preWaitLocal,2400000L-$preWaitGlobal)
                $bounded=[Math]::Min(250L,$remaining-1L)
                if($bounded-gt0){
                    $waitBound=[int]$bounded;$waitCalled=$true;$waitGood=$p.WaitForExit($waitBound)
                }
            }
        }
    }
    $postLocal=$watch.ElapsedMilliseconds;$postGlobal=$script:buildWatch.ElapsedMilliseconds
    $postGood=$postLocal-lt$milliseconds -and $postGlobal-lt2400000
    $retireGood=$localGood -and $globalGood -and $waitGood -and $postGood
    if($waitCalled -or -not $retireGood){
        Write-Information -InformationAction Continue -MessageData ("CLASSIC_DIRECT_RETIRE_SIGNAL ordinal={0} local_ms={1} aggregate_ms={2} wait0_called={3} wait0_signaled={4} pre_wait_local_ms={5} pre_wait_aggregate_ms={6} wait_ms={7} wait_called={8} bounded_wait_signaled={9} post_local_ms={10} post_aggregate_ms={11} post_within={12} retire_gate={13} stdout_eof=1 stderr_eof=1 has_exited_observed=1" -f
            $script:ordinal,$localMs,$globalMs,[int]$wait0Called,[int]$wait0Good,$preWaitLocal,$preWaitGlobal,$waitBound,[int]$waitCalled,[int]($waitCalled -and $waitGood),$postLocal,$postGlobal,[int]$postGood,[int]$retireGood)
    }
    # Even a signaled wait cannot create an exit receipt after either deadline.
    Assert-DirectGate ($retireGood) 'DIRECT_RETIRE'
    $result=[pscustomobject]@{code=$p.ExitCode;stdout=$script:utf8.GetString($out,0,$states[0].used);stderr=$script:utf8.GetString($err,0,$states[1].used);outBytes=$states[0].used;errBytes=$states[1].used}
    Assert-DirectGate ($script:directBytes -le (67108864L-$result.outBytes-$result.errBytes)) 'DIRECT_AGGREGATE'
    $script:directBytes+=$result.outBytes+$result.errBytes
    # All reads are complete and the same direct process handle signaled.
    # A close failure is sticky; still attempt the other two owner closes.
    try { $stdoutOwner.Dispose() }
    finally {
        try { $stderrOwner.Dispose() }
        finally { $p.Dispose() }
    }
    $script:unknownDirect=$false
    return $result
}


function Get-CanonicalClassicSource([string]$Path,[string]$Role) {
    $pin=if ($Role -ceq 'graph') {
        [ordered]@{path='tools/native_qualification/original_store_classic_graph_core.ps1'
            rawBytes=36949;rawSha='6999de19803988cbb026d3164ab6194025252fc425602e5e7258871defe1a862'
            canonicalBytes=36392;canonicalSha='c08f20c91230d1fc065cb715718e87264fb175056036e343af690e8f94613716'}
    } elseif ($Role -ceq 'zstd') {
        [ordered]@{path='tools/native_qualification/original_store_classic_zstd_source_receipt.ps1'
            rawBytes=135342;rawSha='b568be26a8ad3791aa2ef540cbaaf5a29328550a37d76e7ab71fdc89975558d4'
            canonicalBytes=133242;canonicalSha='109e548f5dc2cf47316fb332059f64fa47b1c618f1ac127b3402d19c854611bd'}
    } else { throw 'CLASSIC_SOURCE_ROLE' }
    $fixed=Get-FullPath $Path
    Assert-MetadataGate (Test-StockPath $fixed (Join-Path $Repo $pin.path))
    $before=Get-LeafReceipt $fixed 'required-source' -1
    $beforeText=ConvertTo-Json -InputObject $before -Compress
    $parents=ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress
    Assert-MetadataGate ($before.present -and $before.bytes -eq $pin.rawBytes)
    $raw=[byte[]]::new([int]$pin.rawBytes)
    try {
        try { $stream=[IO.File]::Open($fixed,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
        try {
            Assert-MetadataGate ($stream.Length -eq $raw.Length)
            $stream.ReadExactly($raw,0,$raw.Length)
            $strong=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($raw)).ToLowerInvariant()
            Assert-MetadataGate ($stream.ReadByte() -eq -1 -and $strong -ceq $pin.rawSha -and
                (ConvertTo-Json -InputObject (Get-LeafReceipt $fixed 'required-source' -1) -Compress) -ceq $beforeText)
            $stream.Position=0
            $again=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream)).ToLowerInvariant()
            Assert-MetadataGate ($stream.ReadByte() -eq -1 -and $strong -ceq $again -and
                (ConvertTo-Json -InputObject (Get-LeafReceipt $fixed 'required-source' -1) -Compress) -ceq $beforeText)
            $source=[Text.UTF8Encoding]::new($false,$true).GetString($raw)
            Assert-MetadataGate (!$source.Contains([char]0) -and !$source.Contains([char]0xfeff) -and
                $source -cnotmatch '(?<!\r)\n|\r(?!\n)')
            $source=$source.Replace(([string][char]13+[char]10),[string][char]10)
            $canonical=[Text.UTF8Encoding]::new($false,$true).GetBytes($source)
            try {
                Assert-MetadataGate ($canonical.Length -eq $pin.canonicalBytes -and
                    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($canonical)).ToLowerInvariant() -ceq
                    $pin.canonicalSha)
            } finally {
                try { [Array]::Clear($canonical,0,$canonical.Length) }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
            $tokens=$null; $errors=$null
            $program=[System.Management.Automation.Language.Parser]::ParseInput($source,[ref]$tokens,[ref]$errors)
            Assert-MetadataGate ($errors.Count -eq 0)
            if ($Role -ceq 'zstd') {
                $expected=@(
                    'Assert-ZstdRelationGate', 'Read-ZstdFixedRole', 'Read-ZstdRelationText',
                    'Convert-ZstdFixedRcNoticeText',
                    'Get-ZstdExpectedSourceSet', 'Get-ZstdProjectSourceReceipt', 'Get-ZstdOwnedDirectoryReceipt',
                    'Test-ZstdSourceRoster', 'Get-ZstdNoticePresenceCode', 'Test-ZstdRemovedNoticeAbsence',
                    'Test-ZstdNoticePresence', 'Get-ZstdPatchedSourceReceipt',
                    'Get-ZstdGraphCompileReceipt', 'Read-ZstdTrackingText', 'Get-ZstdTrackingPathCode',
                    'Get-ZstdExtendedObjectAlias', 'Write-ZstdTrackingPathHold', 'Convert-ZstdTrackingGroup',
                    'Convert-ZstdTrackingMemberGroup', 'Get-ZstdTargetTracking', 'Get-ZstdExpectedObjectRow',
                    'Get-ZstdTargetProject',
                    'Test-ZstdWithinPath', 'Test-ZstdCompileTracking', 'Get-ZstdLinkInputCode', 'Get-ZstdLinkInputDetail',
                    'Assert-ZstdNlsGate', 'Get-ZstdNlsDigest', 'Test-ZstdNlsDigest', 'Get-ZstdNlsOwnerClass',
                    'Test-ZstdNlsOwnerClass', 'Get-ZstdNlsAclReceipt', 'Get-ZstdNlsNamedReceipt', 'Assert-ZstdNlsHeldRepeat',
                    'Test-ZstdNlsStockReceipt', 'Get-ZstdNlsStockReceipt', 'Test-ZstdNlsPath', 'Test-ZstdLinkTracking',
                    'Get-ZstdObjectReceipt', 'Get-ZstdEvidenceDigest', 'Get-ZstdBuildTrackingReceipt',
                    'Get-ZstdStagedReceipt','Test-ZstdSyntheticRelation'
                )
                $declared=@($program.EndBlock.Statements)
                Assert-MetadataGate ($null -eq $program.BeginBlock -and $null -eq $program.ProcessBlock -and
                    $null -eq $program.DynamicParamBlock -and $declared.Count -eq $expected.Count -and $expected.Count -eq 43)
                for ($i=0; $i -lt $expected.Count; ++$i) {
                    Assert-MetadataGate ($declared[$i] -is [Management.Automation.Language.FunctionDefinitionAst] -and
                        $declared[$i].Name -ceq $expected[$i])
                }
            }
            $selected=[ScriptBlock]::Create($source)
        } finally {
            try { $stream.Dispose() } catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
        Assert-MetadataGate ((ConvertTo-Json -InputObject (Get-LeafReceipt $fixed 'required-source' -1) -Compress) -ceq $beforeText -and
            (ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parents)
        return $selected
    } finally {
        try { [Array]::Clear($raw,0,$raw.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
}

function New-ClassicPrivateDirectory {
    [CmdletBinding(SupportsShouldProcess=$true,ConfirmImpact='Low')]
    param([string]$Path)
    Assert-Gate (!$PSBoundParameters.ContainsKey('Confirm') -and
        ($ConfirmPreference -in @([Management.Automation.ConfirmImpact]::High,
            [Management.Automation.ConfirmImpact]::None)))
    $null=Get-ParentReceipt $Path
    Assert-Gate (!(Get-LiteralAttributeReceipt $Path).present)
    Assert-Gate ($PSCmdlet.ShouldProcess($Path,'Create fixed private directory'))
    $null=New-Item -ItemType Directory -Path $Path
    $null=Get-DirectoryMark $Path
}

function Assert-ClassicDirectoryRoster([string]$Path,[string[]]$Names) {
    Assert-Gate ($Names.Count -gt 0 -and $Names.Count -le 25)
    $null=Get-ParentReceipt $Path
    $prior=Get-DirectoryMark $Path
    $expected=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($name in $Names) { Assert-Gate ($expected.Add($name)) }
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $items=[IO.Directory]::EnumerateFileSystemEntries($Path).GetEnumerator()
    try {
        while ($items.MoveNext()) {
            $name=[IO.Path]::GetFileName($items.Current)
            Assert-Gate ($seen.Count -lt $expected.Count -and $expected.Contains($name) -and $seen.Add($name))
        }
    } finally {
        try { $items.Dispose() } catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
    Assert-Gate ($seen.SetEquals($expected) -and (Get-DirectoryMark $Path) -ceq $prior)
}

function Write-ClassicPrivateBody([string]$Path,[byte[]]$Raw,[long]$Cap) {
    Assert-Gate ($Raw.Length -gt 0 -and $Raw.Length -le $Cap -and $Cap -le 65536)
    $null=Get-ParentReceipt $Path
    Assert-Gate (!(Get-LiteralAttributeReceipt $Path).present)
    $strong=Hex ([Security.Cryptography.SHA256]::HashData($Raw))
    try { $stream=[IO.File]::Open($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None) }
    catch { $script:classicPhysicalCloseKnown=$false; throw }
    try {
        $stream.Write($Raw,0,$Raw.Length)
        Assert-Gate ($stream.Length -eq $Raw.Length)
        $stream.Flush($true)
    } finally {
        try { $stream.Dispose() } catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
    $obs=Read-Role $Path $Raw.Length
    Assert-Gate ($obs.bytes -eq $Raw.Length -and $obs.sha256 -ceq $strong)
    return [ordered]@{ bytes=$obs.bytes; sha256=$obs.sha256 }
}

function Write-ClassicJson([string]$Path,$Value,[long]$Cap) {
    $serialized=ConvertTo-Json -InputObject $Value -Depth 6 -Compress
    $raw=[Text.UTF8Encoding]::new($false,$true).GetBytes($serialized)
    try { return (Write-ClassicPrivateBody $Path $raw $Cap) }
    finally {
        try { [Array]::Clear($raw,0,$raw.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
}

function Write-ClassicPlan([string]$Path,$Source) {
    Assert-PhysicalPin $Source
    Assert-Gate ($Source.bytes -eq 4429 -and $Source.sha256 -ceq '7f523231be0041a0f23533e07c2f0bcec7cf5bb2b503a3af15553216c5fd4660')
    $raw=[byte[]]::new(4429)
    try {
        $Source.stream.Position=0
        $Source.stream.ReadExactly($raw,0,$raw.Length)
        Assert-Gate ($Source.stream.ReadByte() -eq -1 -and
            (Hex ([Security.Cryptography.SHA256]::HashData($raw))) -ceq $Source.sha256)
        $text=[Text.UTF8Encoding]::new($false,$true).GetString($raw)
        Assert-Gate (!$text.Contains([char]0) -and !$text.Contains([char]0xfeff) -and
            $text -cnotmatch '(?<!\r)\n|\r(?!\n)')
        $text=$text.Replace(([string][char]13+[char]10),[string][char]10)
        $canonical=[Text.UTF8Encoding]::new($false,$true).GetBytes($text)
        try {
            Assert-Gate ($canonical.Length -eq 4278 -and
                (Hex ([Security.Cryptography.SHA256]::HashData($canonical))) -ceq 'add30d39faf28eca15e77fbdf174f217a2d5d0cb9cfd4fe87137b51f33ed287f')
            return (Write-ClassicPrivateBody $Path $canonical 4278)
        } finally {
            try { [Array]::Clear($canonical,0,$canonical.Length) }
            catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    } finally {
        try { [Array]::Clear($raw,0,$raw.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
        Assert-PhysicalPin $Source
    }
}

function Assert-ClassicJsonNode($Element,[int]$Depth,$Counter) {
    $Counter.value++
    Assert-Gate ($Depth -le 16 -and $Counter.value -le 32768)
    switch ($Element.ValueKind) {
        ([System.Text.Json.JsonValueKind]::Object) {
            # Reject exact and case-alias duplicate keys before conversion.
            $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
            foreach ($member in $Element.EnumerateObject()) {
                Assert-Gate ($member.Name.Length -gt 0 -and $member.Name.Length -le 128 -and $names.Add($member.Name))
                Assert-ClassicJsonNode $member.Value ($Depth+1) $Counter
            }
        }
        ([System.Text.Json.JsonValueKind]::Array) {
            Assert-Gate ($Element.GetArrayLength() -le 4096)
            foreach ($member in $Element.EnumerateArray()) { Assert-ClassicJsonNode $member ($Depth+1) $Counter }
        }
        ([System.Text.Json.JsonValueKind]::String) {
            Assert-Gate ($Element.GetString().Length -le 2048)
        }
        ([System.Text.Json.JsonValueKind]::Number) {
            $number=0L
            Assert-Gate ($Element.GetRawText() -cmatch '\A(?:0|[1-9][0-9]{0,18})\z' -and
                $Element.TryGetInt64([ref]$number))
        }
        ([System.Text.Json.JsonValueKind]::True) {}
        ([System.Text.Json.JsonValueKind]::False) {}
        ([System.Text.Json.JsonValueKind]::Null) {}
        default { Assert-Gate $false }
    }
}
function Convert-ClassicChildReceipt($Result) {
    Assert-Gate ($Result.code -eq 0 -and $Result.errBytes -eq 0 -and $Result.stderr.Length -eq 0 -and
        $Result.outBytes -gt 0 -and $Result.outBytes -le 262144+64)
    $line=$Result.stdout
    $match=[regex]::Match($line,'\AFLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD ([\x20-\x7e]{1,262144})(?:\r\n|\n)\z')
    Assert-Gate ($match.Success -and $match.Groups[1].Value.Length -le 262144)
    $json=$match.Groups[1].Value
    $options=[System.Text.Json.JsonDocumentOptions]::new()
    $options.MaxDepth=16
    $options.AllowTrailingCommas=$false
    $options.CommentHandling=[System.Text.Json.JsonCommentHandling]::Disallow
    $document=[System.Text.Json.JsonDocument]::Parse($json,$options)
    try {
        Assert-Gate ($document.RootElement.ValueKind -eq [System.Text.Json.JsonValueKind]::Object)
        $counter=[ordered]@{value=0}
        Assert-ClassicJsonNode $document.RootElement 0 $counter
        return (ConvertFrom-Json -InputObject $json -AsHashtable -Depth 16)
    } finally {
        try { $document.Dispose() } catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
}
function Assert-ClassicKeySet($Value,[string[]]$Keys) {
    Assert-Gate ($Value -is [Collections.IDictionary] -and $Value.Count -eq $Keys.Count)
    foreach ($key in $Value.Keys) { Assert-Gate ($key -is [string] -and $key -cin $Keys) }
}
function Assert-ClassicInteger($Value,[long]$Min,[long]$Max) {
    Assert-Gate (($Value -is [long] -or $Value -is [int]) -and $Value -ge $Min -and $Value -le $Max)
}

function Get-ClassicPayloadObservation($Value,$Context,$GraphPin,$InputPins,[string]$Payload,$OutputOwned) {
    Assert-ClassicKeySet $Value @('state','profile','head','run','graphSha256','graphReceiptSha256',
        'noticeHeaderBytes','noticeHeaderSha256','roles','pe','localImports','externalImports','logos',
        'bytes','inputRoles','wimEsdSwm','aclApply','hip','loader','nativeFileId','effectiveAcl','rights',
        'title','releaseReady','install','package','sign','submit')
    Assert-ClassicInteger $Value.noticeHeaderBytes 1 2097152
    Assert-ClassicInteger $Value.inputRoles 22 22
    foreach ($key in @('state','profile','head','run','graphSha256','graphReceiptSha256','noticeHeaderSha256','wimEsdSwm')) {
        Assert-Gate ($Value[$key] -is [string])
    }
    Assert-Gate ($Value.state -ceq 'PRIVATE_ORIGINAL_CLASSIC_PAYLOAD_MATERIALIZED_IMPORT_NAMES_UNRESOLVED' -and
        $Value.profile -ceq 'original-store-classic-candidate' -and $Value.head -ceq $env:EXPECTED_MAIN -and
        $Value.run -ceq $env:GITHUB_RUN_ID -and $Value.graphSha256 -ceq $Context.graph.graphSha256 -and
        $Value.graphReceiptSha256 -ceq $GraphPin.sha256 -and
        $Value.noticeHeaderBytes -eq $Context.notice.bytes -and $Value.noticeHeaderSha256 -ceq $Context.notice.sha256 -and
        $Value.wimEsdSwm -ceq 'BOUNDED_CLASSIC_WIM_ONLY_NOT_PARITY' -and $Value.inputRoles -eq 22)
    foreach ($key in @('aclApply','hip','releaseReady','install','package','sign','submit')) {
        Assert-Gate ($Value[$key] -is [bool] -and $Value[$key] -eq $false)
    }
    foreach ($key in @('loader','nativeFileId','effectiveAcl','rights','title')) {
        Assert-Gate ($Value[$key] -is [string] -and $Value[$key] -ceq 'UNASSESSED')
    }
    Assert-Gate ($Value.roles -is [array] -and $Value.roles.Count -eq 25 -and $ClassicPhysicalTargets.Count -eq 25)
    $rolePins=[ordered]@{}
    $sum=0L
    for ($i=0; $i -lt 25; ++$i) {
        $row=$Value.roles[$i]
        $target=$ClassicPhysicalTargets[$i]
        Assert-ClassicKeySet $row @('path','bytes','sha256')
        Assert-Gate ($row.path -is [string] -and $row.path -ceq $target -and
            $row.sha256 -is [string] -and $row.sha256 -cmatch '\A[0-9a-f]{64}\z')
        $cap=if ($i -lt 3) {33554432L} else {2097152L}
        Assert-ClassicInteger $row.bytes 1 $cap
        Assert-Gate ($row.bytes -le 67108864L-$sum)
        $sum+=[long]$row.bytes
        $rolePins[$target]=[ordered]@{bytes=[long]$row.bytes;sha256=$row.sha256}
    }
    Assert-ClassicInteger $Value.bytes 1 67108864
    Assert-Gate ($sum -eq $Value.bytes -and $ClassicPhysicalJoins.Count -eq 21)
    foreach ($join in $ClassicPhysicalJoins) {
        $expected=$InputPins[$join[0]]
        $actual=$rolePins[$join[1]]
        Assert-Gate ($null -ne $expected -and $null -ne $actual -and $actual.bytes -eq $expected.bytes -and
            $actual.sha256 -ceq $expected.sha256)
    }

    # Independently join the finite normal/delay tables to the reported local
    # and external rosters. A runtime-loaded DLL need not be a PE import.
    Assert-Gate ($Value.pe -is [array] -and $Value.pe.Count -eq 3)
    $local=[Collections.Generic.List[object]]::new()
    $external=[Collections.Generic.List[object]]::new()
    for ($i=0; $i -lt 3; ++$i) {
        $row=$Value.pe[$i]
        Assert-ClassicKeySet $row @('role','direct','delay','manifest_sha256')
        Assert-Gate ($row.role -ceq $ClassicPhysicalTargets[$i])
        if ($i -lt 2) { Assert-Gate ($row.manifest_sha256 -cmatch '\A[0-9a-f]{64}\z') }
        else { Assert-Gate ($null -eq $row.manifest_sha256) }
        $symbols=0L
        foreach ($kind in @('direct','delay')) {
            Assert-Gate ($row[$kind] -is [array] -and $row[$kind].Count -le 128)
            $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            foreach ($item in $row[$kind]) {
                Assert-ClassicKeySet $item @('name','symbols','ordinals')
                Assert-Gate ($item.name -is [string] -and $item.name -cmatch '\A[a-z0-9][a-z0-9_.-]{0,123}\.dll\z' -and
                    $names.Add($item.name) -and $item.name -cnotmatch 'wimlib' -and
                    $item.name -cnotin @('libwim-15.dll','amdhip64.dll','hiprtc.dll','flitzzip_hip_kernel.dll'))
                Assert-ClassicInteger $item.symbols 1 16384
                Assert-Gate ($item.symbols -le 16384L-$symbols)
                $symbols+=[long]$item.symbols
                Assert-ClassicInteger $item.ordinals 0 $item.symbols
                if ($item.name -ceq 'libzstd.dll') {
                    Assert-Gate ($i -lt 2)
                    $local.Add(@($row.role,$kind,'bin/libzstd.dll'))
                } else {
                    $category=if ($item.name -cmatch '\A(?:api|ext)-ms-[a-z0-9-]+-l[0-9]+-[0-9]+-[0-9]+\.dll\z') {
                        'API_SET_UNRESOLVED'
                    } else { 'EXTERNAL_UNRESOLVED' }
                    $external.Add(@($row.role,$kind,$item.name,$category))
                }
            }
        }
    }
    Assert-Gate ($Value.localImports -is [array] -and $Value.externalImports -is [array] -and
        (ConvertTo-Json -InputObject $Value.localImports -Depth 5 -Compress) -ceq
        (ConvertTo-Json -InputObject $local.ToArray() -Depth 5 -Compress) -and
        (ConvertTo-Json -InputObject $Value.externalImports -Depth 5 -Compress) -ceq
        (ConvertTo-Json -InputObject $external.ToArray() -Depth 5 -Compress))
    Assert-Gate ($Value.logos -is [array] -and $Value.logos.Count -eq 3)
    $logoSizes=@(50,44,150)
    for ($i=0; $i -lt 3; ++$i) {
        $logo=$Value.logos[$i]
        Assert-Gate ($logo -is [array] -and $logo.Count -eq 3 -and $logo[0] -eq $logoSizes[$i] -and
            $logo[1] -cmatch '\A[0-9a-f]{64}\z' -and $logo[2] -ceq $rolePins[$ClassicPhysicalTargets[9+$i]].sha256)
    }

    # Construct the exact case-sensitive directory roster from fixed targets.
    $directories=[ordered]@{'.'=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)}
    foreach ($target in $ClassicPhysicalTargets) {
        $parts=$target.Split('/')
        $relative='.'
        for ($i=0; $i -lt $parts.Count; ++$i) {
            $null=$directories[$relative].Add($parts[$i])
            if ($i -eq $parts.Count-1) { break }
            $relative=if ($relative -ceq '.') {$parts[$i]} else {$relative+'/'+$parts[$i]}
            if (!$directories.Contains($relative)) {
                $directories[$relative]=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            }
        }
    }
    foreach ($relative in $directories.Keys) {
        $directory=if ($relative -ceq '.') {$Payload} else {Join-Path $Payload ($relative.Replace('/','\'))}
        Assert-ClassicDirectoryRoster $directory ([string[]]@($directories[$relative]))
    }
    foreach ($target in $ClassicPhysicalTargets) {
        $pin=$rolePins[$target]
        $file=Join-Path $Payload ($target.Replace('/','\'))
        $null=Open-PhysicalPin $file $pin.bytes $pin.sha256 $OutputOwned
    }
    Assert-Gate ($OutputOwned.Count -eq 25)
    foreach ($witness in $OutputOwned) { Assert-PhysicalPin $witness }
    foreach ($relative in $directories.Keys) {
        $directory=if ($relative -ceq '.') {$Payload} else {Join-Path $Payload ($relative.Replace('/','\'))}
        Assert-ClassicDirectoryRoster $directory ([string[]]@($directories[$relative]))
    }
    return [ordered]@{roles=$Value.roles; pe=$Value.pe; localImports=$Value.localImports
        externalImports=$Value.externalImports; logos=$Value.logos; bytes=$sum; directories=$directories.Count}
}

$ClassicPhysicalBootstrap = @'
import sys
import os
import hashlib


def refuse(reason):
    print("FLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD_HOLD " + reason + " successor=NO package=NO", flush=True)
    raise SystemExit(78)


def need(ok, reason):
    if not ok:
        refuse(reason)


def read_entry(path):
    try:
        stream = open(path, "rb")
    except OSError:
        refuse("BOOTSTRAP_ENTRY_OPEN")
    read_failed = False
    try:
        try:
            data = stream.read(9185)
        except OSError:
            read_failed = True
    finally:
        try:
            stream.close()
        except OSError:
            refuse("BOOTSTRAP_ENTRY_CLOSE")
    need(stream.closed is True, "BOOTSTRAP_ENTRY_CLOSE")
    need(not read_failed, "BOOTSTRAP_ENTRY_READ")
    need(type(data) is bytes and len(data) == 9184, "BOOTSTRAP_ENTRY_EXTENT")
    need(hashlib.sha256(data).hexdigest() == "eb948ee1b66c40fa987e0bb8e0c479af0a4b82a177d2a1fc3279922b23cf417b",
         "BOOTSTRAP_ENTRY_SHA")
    return data


need(len(sys.argv) == 13 and sys.version_info[:3] == (3, 12, 10), "BOOTSTRAP_ARGV_VERSION")
need(sys.platform == "win32" and sys.maxsize == (1 << 63) - 1, "BOOTSTRAP_PLATFORM")
need(sys.flags.isolated == 1 and sys.flags.ignore_environment == 1, "BOOTSTRAP_ISOLATION")
need(sys.flags.no_site == 1 and sys.flags.dont_write_bytecode == 1 and sys.flags.utf8_mode == 1, "BOOTSTRAP_FLAGS")
entry, driver, cache, python_root = sys.argv[1:5]
need(all(os.path.isabs(p) for p in (entry, driver, cache, python_root)), "BOOTSTRAP_ABSOLUTE")
norm = lambda p: os.path.normcase(os.path.abspath(p))
need(norm(os.path.dirname(entry)) == norm(driver), "BOOTSTRAP_ENTRY_PARENT")
need(os.path.basename(entry) == "flitzzip_original_store_classic_materialize.py", "BOOTSTRAP_ENTRY_NAME")
need(sys.pycache_prefix is not None and norm(sys.pycache_prefix) == norm(cache), "BOOTSTRAP_CACHE_PREFIX")
need(not os.path.lexists(cache), "BOOTSTRAP_CACHE_EXISTS")
need(all(norm(p) == norm(python_root) for p in (sys.prefix, sys.exec_prefix, sys.base_prefix, sys.base_exec_prefix)), "BOOTSTRAP_PREFIX")
need(1 <= len(sys.path) <= 8 and all(os.path.isabs(p) for p in sys.path), "BOOTSTRAP_SEARCH_SHAPE")
search = [norm(p) for p in sys.path]
root = norm(python_root)
unique = len(set(search)) == len(search)
inside = False
if unique:
    try:
        inside = all(os.path.commonpath((root, p)) == root for p in search)
    except ValueError:
        inside = False
need(unique and inside, "BOOTSTRAP_SEARCH_ROOT")
need(norm(os.path.join(python_root, "Lib")) in search and norm(os.path.join(python_root, "DLLs")) in search, "BOOTSTRAP_SEARCH_REQUIRED")
sys.path.insert(0, driver)
sys.argv = [entry, *sys.argv[5:]]
data = read_entry(entry)
exec(compile(data, entry, "exec", dont_inherit=True), {"__name__": "__main__", "__file__": entry, "__package__": None})
'@


$Phase='event'
$script:classicGraphPhase='not-started'
$script:classicStockCloseKnown=$true
$script:classicPhysicalCloseKnown=$true
$script:classicDirectCause='NONE'
$script:classicChildCause='NOT_RUN'
$script:classicChildCode=-1
$script:unknownDirect=$false
$script:directCount=0
$script:directBytes=0L
$script:utf8=[Text.UTF8Encoding]::new($false,$true)
$script:ordinal=-1
$script:buildWatch=[Diagnostics.Stopwatch]::StartNew()
$classicSourceOwned=[Collections.Generic.List[object]]::new()
$classicStagedOwned=[Collections.Generic.List[object]]::new()
$classicOutputOwned=[Collections.Generic.List[object]]::new()
$classicPythonOwned=[Collections.Generic.List[object]]::new()
$stageClassicPhysicalOutcome=255
try {
    Assert-MetadataGate ($ExpectedParent -cmatch '\A[0-9a-f]{40}\z' -and
        $env:STORECLASSICPHYSICAL_BEFORE -ceq $ExpectedParent -and $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and
        $env:GITHUB_REF -ceq 'refs/heads/main' -and $env:GITHUB_EVENT_NAME -ceq 'push' -and
        $env:STORECLASSICPHYSICAL_PUBLIC -ceq 'true' -and $env:GITHUB_RUN_ATTEMPT -ceq '1' -and
        $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and
        $env:STORECLASSICPHYSICAL_CREATED -ceq 'false' -and $env:STORECLASSICPHYSICAL_DELETED -ceq 'false' -and
        $env:STORECLASSICPHYSICAL_FORCED -ceq 'false' -and $env:STORECLASSICPHYSICAL_AFTER -ceq $env:EXPECTED_MAIN -and
        $env:GITHUB_WORKFLOW_REF -ceq 'strmt7/FlitzZip/.github/workflows/wim-original-store-classic-private-payload.yml@refs/heads/main' -and
        $env:GITHUB_WORKFLOW_SHA -ceq $env:EXPECTED_MAIN -and $env:GITHUB_SHA -ceq $env:EXPECTED_MAIN -and
        $env:EXPECTED_MAIN -cmatch '\A[0-9a-f]{40}\z' -and $env:GITHUB_RUN_ID -cmatch '\A[0-9]{1,20}\z' -and
        $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and $env:RUNNER_OS -ceq 'Windows' -and
        $env:RUNNER_ARCH -ceq 'X64' -and $env:ImageOS -ceq 'win25-vs2026' -and
        $env:ImageVersion -ceq '20261213.340.1' -and [Environment]::OSVersion.Version.Build -eq 26100 -and
        $PSVersionTable.PSEdition -ceq 'Core' -and $PSVersionTable.PSVersion.ToString() -ceq '7.6.11')
    $Repo=Get-FullPath (Get-Location).Path
    $null=Get-ParentReceipt $Repo
    $null=Get-DirectoryMark $Repo
    Assert-MetadataGate (Test-StockPath $Repo $env:GITHUB_WORKSPACE)
    $Phase='core'
    $core=Get-CanonicalClassicSource (Join-Path $Repo 'tools\native_qualification\original_store_classic_graph_core.ps1') 'graph'
    . $core
    $core=$null
    $zstdHelper=Get-CanonicalClassicSource (Join-Path $Repo 'tools\native_qualification\original_store_classic_zstd_source_receipt.ps1') 'zstd'
    . $zstdHelper
    $zstdHelper=$null
    if (!$R9PureOnly) { Test-Checkout }
    $Phase='source'
    $zstdPure=Test-ZstdSyntheticRelation
    Assert-Gate ($zstdPure.graphPositive -eq 1 -and $zstdPure.trackingPositive -eq 6 -and
        $zstdPure.stagePositive -eq 1 -and $zstdPure.compileC -eq 37 -and $zstdPure.compileCXX -eq 3 -and
        $zstdPure.resource -eq 1 -and $zstdPure.compileResourceGroups -eq 82 -and $zstdPure.linkGroups -eq 2 -and
        $zstdPure.parserRefusals -eq 5 -and $zstdPure.compileRefusals -eq 7 -and $zstdPure.linkRefusals -eq 6 -and
        $zstdPure.graphRefusals -eq 4 -and $zstdPure.stageRefusals -eq 2 -and
        !$zstdPure.targetIo -and !$zstdPure.process -and !$zstdPure.package)
    Write-Output 'FLITZ_STORE_CLASSIC_ZSTD_RELATION_PURE graph=1 tracking=6 stage=1 parser_refusals=5 compile_refusals=7 link_refusals=6 graph_refusals=4 stage_refusals=2 process=0 package=0'
    if ($R9PureOnly) {
        # The existing pinned checkout action staged only immutable source.
        # This source-fixed branch never enters graph, stock or target paths.
        Assert-Gate ($script:classicGraphPhase -ceq 'not-started' -and
            $script:directCount -eq 0 -and $script:directBytes -eq 0L -and !$script:unknownDirect -and
            $script:classicChildCode -eq -1 -and $script:classicChildCause -ceq 'NOT_RUN' -and
            $script:classicPhysicalCloseKnown -and $script:classicStockCloseKnown -and
            $classicSourceOwned.Count -eq 0 -and $classicStagedOwned.Count -eq 0 -and
            $classicOutputOwned.Count -eq 0 -and $classicPythonOwned.Count -eq 0 -and
            $stageClassicPhysicalOutcome -eq 255)
        Write-Output 'FLITZ_STORE_CLASSIC_ZSTD_R9_PURE_ONLY state=PASS graph=0 stock=0 target_io=0 direct=0 package=0 known_close=1 source_checkout=1'
        $global:LASTEXITCODE=0
        $stageClassicPhysicalOutcome=0
    } else {
        Assert-Gate ($ClassicPhysicalSourceRoles.Count -eq 27 -and $ClassicPhysicalInputRoles.Count -eq 18 -and
            $ClassicPhysicalCodeRoles.Count -eq 6 -and $ClassicPhysicalTargets.Count -eq 25)
        $extraSourceBefore=Get-RolePinReceipt $ClassicPhysicalSourceRoles $false
        $zstdContext=Get-ZstdExpectedSourceSet $Repo
        $zstdContext.Add('ambientNlsBefore',(Get-ZstdNlsStockReceipt))
        $Phase='graph'
        $context=Invoke-ClassicBuildReceipt $Repo $zstdContext
        Assert-Gate ($context.receipt.state -ceq 'OBSERVED_ORIGINAL_STORE_CLASSIC_GRAPH_AND_SYNTHETIC_FIXTURE' -and
            $context.receipt.configure -eq 0 -and $context.receipt.build -eq 0 -and $context.receipt.fixture -eq 0 -and
            $context.binaries.Count -eq 4 -and $context.notice.roles -eq 13 -and $null -ne $context.zstd -and
            $context.graph.graphSha256 -cmatch '\A[0-9a-f]{64}\z' -and
            (Get-RolePinReceipt $ClassicPhysicalSourceRoles $false) -ceq $extraSourceBefore)
        $Phase='reserve'
        $Build=$context.build
        $release=Join-Path $Build 'Release'
        $temp=Get-FullPath $env:RUNNER_TEMP
        $null=Get-ParentReceipt $temp
        $null=Get-DirectoryMark $temp
        $script:classicOwnedPayloadRoot=Join-Path $temp ('flitzzip-original-store-classic-private-'+$env:GITHUB_RUN_ID)
        $inputRoot=Join-Path $script:classicOwnedPayloadRoot 'input'
        $driverRoot=Join-Path $temp ('flitzzip-original-store-classic-driver-'+$env:GITHUB_RUN_ID)
        $auxRoot=Join-Path $temp ('flitzzip-original-store-classic-aux-'+$env:GITHUB_RUN_ID)
        $cache=Join-Path $auxRoot 'cache'
        $headerPath=Join-Path $Build 'generated\Release\zstd_runtime_identity.hpp'
        $header=Read-Role $headerPath 4096
        $headerText='#pragma once'+[char]10+'#define FLITZZIP_ZSTD_RUNTIME_DLL_SHA256 "'+
            $context.binaries['libzstd.dll'].sha256+'"'+[char]10
        $headerLF=[Text.UTF8Encoding]::new($false,$true).GetBytes($headerText)
        $headerCRLF=[Text.UTF8Encoding]::new($false,$true).GetBytes($headerText.Replace([string][char]10,([string][char]13+[char]10)))
        try {
            $headerLFStrong=Hex ([Security.Cryptography.SHA256]::HashData($headerLF))
            $headerCRLFStrong=Hex ([Security.Cryptography.SHA256]::HashData($headerCRLF))
            Assert-Gate (($header.bytes -eq $headerLF.Length -and $header.sha256 -ceq $headerLFStrong) -or
                ($header.bytes -eq $headerCRLF.Length -and $header.sha256 -ceq $headerCRLFStrong))
        } finally {
            try { [Array]::Clear($headerLF,0,$headerLF.Length) }
            catch { $script:classicPhysicalCloseKnown=$false; throw }
            finally {
                try { [Array]::Clear($headerCRLF,0,$headerCRLF.Length) }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
        }
        $sourceRows=[Collections.Generic.List[object]]::new()
        foreach ($row in @(@('gui.bin','FlitzZip.exe'),@('cli.bin','flitzzip_cli.exe'),@('zstd.bin','libzstd.dll'))) {
            $pin=$context.binaries[$row[1]]
            $sourceRows.Add([ordered]@{name=$row[0];path=Join-Path $release $row[1];bytes=$pin.bytes
                sha256=$pin.sha256;mark=$pin.mark})
        }
        foreach ($row in $ClassicPhysicalInputRoles) {
            $sourceRows.Add([ordered]@{name=$row[0];path=Join-Path $Repo ($row[1].Replace('/','\'));bytes=$row[2]
                sha256=$row[3];mark=$null})
        }
        $sourceRows.Add([ordered]@{name='zstd-header.bin';path=$headerPath;bytes=$header.bytes
            sha256=$header.sha256;mark=$header.mark})
        $inputNames=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        $inputBytes=0L
        foreach ($row in $sourceRows) {
            $cap=if ($row.name -cin @('gui.bin','cli.bin','zstd.bin')) {33554432L} else {2097152L}
            Assert-Gate ($inputNames.Add($row.name) -and $row.bytes -gt 0 -and $row.bytes -le $cap -and
                $row.bytes -le 67108864L-$inputBytes -and $row.sha256 -cmatch '\A[0-9a-f]{64}\z')
            $inputBytes+=[long]$row.bytes
        }
        Assert-Gate ($sourceRows.Count -eq 22 -and $inputNames.Count -eq 22 -and $inputBytes -le 67108864L)
        $Phase='private-root'
        # The four private directories are reserved only after full22 precharge.
        New-ClassicPrivateDirectory $script:classicOwnedPayloadRoot
        New-ClassicPrivateDirectory $inputRoot
        New-ClassicPrivateDirectory $driverRoot
        New-ClassicPrivateDirectory $auxRoot
        $Phase='stock-python'
        $pythonState=Open-ClassicPythonRoleSet $classicPythonOwned
        $Phase='source-holds'
        $inputPins=[ordered]@{}
        $inputOwners=[ordered]@{}
        foreach ($row in $sourceRows) {
            $held=Open-PhysicalPin $row.path $row.bytes $row.sha256 $classicSourceOwned
            if ($null -ne $row.mark) { Assert-Gate ($held.mark -ceq $row.mark) }
            $inputOwners[$row.name]=$held
            $inputPins[$row.name]=[ordered]@{bytes=$held.bytes;sha256=$held.sha256}
        }
        $fixtureName='flitzzip_wim_store_classic_candidate_tests.exe'
        $fixturePin=$context.binaries[$fixtureName]
        $fixtureOwner=Open-PhysicalPin (Join-Path $release $fixtureName) $fixturePin.bytes $fixturePin.sha256 $classicSourceOwned
        Assert-Gate ($fixtureOwner.mark -ceq $fixturePin.mark)
        $codeOwners=[ordered]@{}
        foreach ($row in $ClassicPhysicalCodeRoles) {
            $codeOwners[$row[0]]=Open-PhysicalPin (Join-Path $Repo ($row[1].Replace('/','\'))) $row[2] $row[3] $classicSourceOwned
        }
        $planSource=Open-PhysicalPin (Join-Path $Repo 'resources\store\original-store-classic-candidate-payload-plan.json') 4429 '7f523231be0041a0f23533e07c2f0bcec7cf5bb2b503a3af15553216c5fd4660' $classicSourceOwned
        Assert-Gate ($classicSourceOwned.Count -eq 30)
        $Phase='input-copy'
        foreach ($row in $sourceRows) {
            Copy-PhysicalPin $inputOwners[$row.name] (Join-Path $inputRoot $row.name)
        }
        foreach ($row in $ClassicPhysicalCodeRoles) {
            Copy-PhysicalPin $codeOwners[$row[0]] (Join-Path $driverRoot $row[0])
        }
        $Phase='controls'
        $pinPath=Join-Path $inputRoot 'input-pins.json'
        $pinFile=Write-ClassicJson $pinPath $inputPins 16384
        $planPath=Join-Path $script:classicOwnedPayloadRoot 'classic-plan.json'
        $planFile=Write-ClassicPlan $planPath $planSource
        $graphPath=Join-Path $script:classicOwnedPayloadRoot 'classic-graph.json'
        $graphFile=Write-ClassicJson $graphPath $context.receipt 65536
        $inputRoster=[string[]](@($sourceRows | ForEach-Object {$_.name})+@('input-pins.json'))
        $codeRoster=[string[]]@($ClassicPhysicalCodeRoles | ForEach-Object {$_[0]})
        Assert-ClassicDirectoryRoster $inputRoot $inputRoster
        Assert-ClassicDirectoryRoster $driverRoot $codeRoster
        Assert-ClassicDirectoryRoster $script:classicOwnedPayloadRoot @('input','classic-plan.json','classic-graph.json')
        foreach ($row in $sourceRows) {
            $pin=$inputPins[$row.name]
            $null=Open-PhysicalPin (Join-Path $inputRoot $row.name) $pin.bytes $pin.sha256 $classicStagedOwned
        }
        foreach ($row in $ClassicPhysicalCodeRoles) {
            $null=Open-PhysicalPin (Join-Path $driverRoot $row[0]) $row[2] $row[3] $classicStagedOwned
        }
        $null=Open-PhysicalPin $pinPath $pinFile.bytes $pinFile.sha256 $classicStagedOwned
        $null=Open-PhysicalPin $planPath $planFile.bytes $planFile.sha256 $classicStagedOwned
        $null=Open-PhysicalPin $graphPath $graphFile.bytes $graphFile.sha256 $classicStagedOwned
        Assert-Gate ($classicStagedOwned.Count -eq 31)
        foreach ($witness in $classicSourceOwned) { Assert-PhysicalPin $witness }
        foreach ($witness in $classicStagedOwned) { Assert-PhysicalPin $witness }
        Assert-ClassicPythonRoleSet $pythonState $classicPythonOwned
        $Phase='direct'
        Assert-Gate ($env:SystemRoot -ceq 'C:\Windows' -and $env:windir -ceq 'C:\Windows' -and
            (Test-StockPath $pythonState.executable (Join-Path $pythonState.root 'python.exe')) -and
            !(Get-LiteralAttributeReceipt $cache).present)
        $variables=@{
            SystemRoot='C:\Windows'; windir='C:\Windows'; SystemDrive='C:'
            PATH='C:\Windows\System32;C:\Windows;'+$pythonState.root+';'+(Join-Path $pythonState.root 'DLLs')
            TEMP=$auxRoot; TMP=$auxRoot
        }
        $entry=Join-Path $driverRoot 'flitzzip_original_store_classic_materialize.py'
        $driverArgv=[string[]]@('-I','-B','-S','-X','utf8','-X',('pycache_prefix='+$cache),'-c',$ClassicPhysicalBootstrap,
            $entry,$driverRoot,$cache,$pythonState.root,$script:classicOwnedPayloadRoot,$temp,$env:EXPECTED_MAIN,
            $env:GITHUB_RUN_ID,$context.graph.graphSha256,$graphFile.sha256,[string]$context.notice.bytes,$context.notice.sha256)
        $processResult=Invoke-ClassicPythonDirect $pythonState.executable $driverArgv $driverRoot $variables 240000
        Assert-Gate (!$script:unknownDirect -and $script:directCount -eq 1)
        $script:classicChildCode=[int]$processResult.code
        $script:classicChildCause='UNCLASSIFIED'
        if ($processResult.code -eq 78 -and $processResult.errBytes -eq 0) {
            $hold=[regex]::Match($processResult.stdout,
                '\AFLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD_HOLD ([A-Z_]{1,80}) successor=NO package=NO(?:\r\n|\n)\z')
            if ($hold.Success) { $script:classicChildCause=$hold.Groups[1].Value }
            elseif ($processResult.outBytes -eq 0) { $script:classicChildCause='EMPTY_78' }
        }
        $Phase='receipt'
        $value=Convert-ClassicChildReceipt $processResult
        $payload=Join-Path $script:classicOwnedPayloadRoot 'payload'
        $observed=Get-ClassicPayloadObservation $value $context $graphFile $inputPins $payload $classicOutputOwned
        $Phase='repeat'
        Test-Checkout
        $zstdGraphAfter=$null
        $graphAfter=Read-Graph $Build $zstdContext ([ref]$zstdGraphAfter)
        Assert-Gate ((Get-ZstdEvidenceDigest $zstdGraphAfter) -ceq
            (Get-ZstdEvidenceDigest $context.zstd.graphCompile))
        $zstdProofAfter=Get-ZstdBuildTrackingReceipt $Repo $Build $zstdContext $context.zstd.expected `
            $context.zstd.sourceBefore $context.zstd.patchedBefore $context.zstd.projectBefore $zstdGraphAfter $context.binaries
        Assert-Gate ((Get-ZstdEvidenceDigest $zstdProofAfter) -ceq (Get-ZstdEvidenceDigest $context.zstd.proof))
        $zstdStage=Get-ZstdStagedReceipt $zstdProofAfter $observed $context
        Assert-Gate ((Get-RolePinReceipt $StockRoles $true) -ceq $context.stockBefore -and
            (Get-RolePinReceipt $SourceRoles $false) -ceq $context.sourceBefore -and
            (Get-RolePinReceipt $ClassicPhysicalSourceRoles $false) -ceq $extraSourceBefore -and
            ($graphAfter | ConvertTo-Json -Compress) -ceq ($context.graph | ConvertTo-Json -Compress) -and
            ((Get-BinaryReceipt $Build) | ConvertTo-Json -Depth 4 -Compress) -ceq ($context.binaries | ConvertTo-Json -Depth 4 -Compress) -and
            ((Get-ClassicNoticeReceipt $Build) | ConvertTo-Json -Compress) -ceq ($context.notice | ConvertTo-Json -Compress))
        Assert-Generated $Build
        Assert-ClassicDirectoryRoster $inputRoot $inputRoster
        Assert-ClassicDirectoryRoster $driverRoot $codeRoster
        Assert-ClassicDirectoryRoster $script:classicOwnedPayloadRoot @('input','classic-plan.json','classic-graph.json','payload')
        Assert-Gate (!(Get-LiteralAttributeReceipt $cache).present)
        $auxItems=[IO.Directory]::EnumerateFileSystemEntries($auxRoot).GetEnumerator()
        try { Assert-Gate (!$auxItems.MoveNext()) }
        finally {
            try { $auxItems.Dispose() } catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
        foreach ($witness in $classicSourceOwned) { Assert-PhysicalPin $witness }
        foreach ($witness in $classicStagedOwned) { Assert-PhysicalPin $witness }
        foreach ($witness in $classicOutputOwned) { Assert-PhysicalPin $witness }
        Assert-ClassicPythonRoleSet $pythonState $classicPythonOwned
        $Phase='close'
        # Retire separate lists in reverse acquisition order. Any close unknown
        # remains sticky and cannot be accepted by the outer actor.
        Close-PhysicalPinSet $classicOutputOwned
        Close-PhysicalPinSet $classicStagedOwned
        Close-PhysicalPinSet $classicSourceOwned
        Close-ClassicPythonRoleSet $classicPythonOwned
        Assert-Gate ($script:classicPhysicalCloseKnown -and $script:classicStockCloseKnown -and !$script:unknownDirect -and
            $classicOutputOwned.Count -eq 0 -and $classicStagedOwned.Count -eq 0 -and
            $classicSourceOwned.Count -eq 0 -and $classicPythonOwned.Count -eq 0 -and $stageClassicPhysicalOutcome -eq 255)
        $result=[ordered]@{
            state='OBSERVED_PRIVATE_ORIGINAL_STORE_CLASSIC_PAYLOAD'; head=$env:EXPECTED_MAIN; run=$env:GITHUB_RUN_ID
            graph=$context.receipt; graphReceiptSha256=$graphFile.sha256; stockPythonRoles=68; stockPythonHeld=61
            inputBytes=$inputBytes; inputRoles=22; payloadRoles=25; parentInputJoins=21; privateOutput=$observed
            zstdPure=$zstdPure; zstdSameBuild=$zstdStage
            direct=1; directCode=$processResult.code; dualEof=$true; stderrBytes=$processResult.errBytes
            ownedCloseKnown=$true; ordinarySameBuild=$true; completeLoader='UNASSESSED'; nativeFileId='UNASSESSED'
            effectiveAcl='UNASSESSED'; sdkRuntimeRights='UNASSESSED'; title='UNASSESSED'; releaseReady=$false
            materialized=$true; install=$false; package=$false; sign=$false; submit=$false
        }
        $resultText=ConvertTo-Json -InputObject $result -Depth 12 -Compress
        Assert-Gate ($resultText.Length -le 524288)
        Write-Output ('FLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD_PARENT '+$resultText)
        $global:LASTEXITCODE=0
        $stageClassicPhysicalOutcome=0
    }
} catch {
    $stageClassicPhysicalOutcome=78
    $zstdCause=if ($_.Exception.Message -cmatch '\A_ZSTD_[A-Z_]{1,60}\z') {$_.Exception.Message} else {'UNASSESSED'}
    # Do not release our held custody early while direct child retirement is
    # unknown. No successor, path deletion or external cleanup request; only
    # disposable runner teardown can end that unknown scope.
    if (!$script:unknownDirect) {
        foreach ($owned in @($classicOutputOwned,$classicStagedOwned,$classicSourceOwned)) {
            try { Close-PhysicalPinSet $owned } catch { $script:classicPhysicalCloseKnown=$false }
        }
        try { Close-ClassicPythonRoleSet $classicPythonOwned } catch { $script:classicStockCloseKnown=$false }
    }
    $allowed=@('event','core','source','graph','reserve','private-root','stock-python','source-holds',
        'input-copy','controls','direct','receipt','repeat','close')
    $label=if ($Phase -cin $allowed) {$Phase} else {'unknown'}
    $graphLabel=if ($script:classicGraphPhase -cin @('not-started','stock','private-root','configure','graph','build',
        'binaries','notice','fixture','repeat')) {$script:classicGraphPhase} else {'unknown'}
    $cause=if ($script:classicDirectCause -cmatch '\A[A-Z_]{1,48}\z') {$script:classicDirectCause} else {'UNKNOWN'}
    $childCause=if ($script:classicChildCause -cmatch '\A[A-Z0-9_]{1,80}\z') {$script:classicChildCause} else {'UNKNOWN'}
    $where=if ($script:ordinal -ge -1 -and $script:ordinal -lt 68) {$script:ordinal} else {-1}
    Write-Output ('FLITZ_STORE_CLASSIC_PRIVATE_PAYLOAD_PARENT '+(@{
        state='HOLD'; phase=$label; graphPhase=$graphLabel; ordinal=$where; directCause=$cause
        childCode=$script:classicChildCode; childCause=$childCause; zstdCause=$zstdCause
        direct=$script:directCount; directRetired=(!$script:unknownDirect -and $script:directCount -eq 1)
        stockCloseKnown=(!$script:unknownDirect -and $script:classicStockCloseKnown)
        physicalCloseKnown=(!$script:unknownDirect -and $script:classicPhysicalCloseKnown)
        successor=$false; materialized='UNASSESSED'; releaseReady=$false; install=$false; package=$false
        sign=$false; submit=$false } | ConvertTo-Json -Compress))
    exit $stageClassicPhysicalOutcome
}
