# Original source-only helper for one existing private candidate build.
# These functions use the existing bounded graph-core Read-Role and path gates.
# They do not invoke CMake, a compiler, linker, loader or product.
function Assert-ZstdRelationGate([bool]$Condition, [string]$Reason) {
    if (!$Condition) {
        if ($Reason -cnotmatch '\A_ZSTD_[A-Z_]{1,60}\z') { throw '_ZSTD_UNKNOWN' }
        throw $Reason
    }
}


function Read-ZstdFixedRole([string]$Path,[long]$Cap,[bool]$WantText=$false) {
    $fixed=Get-FullPath $Path
    $parent=ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress
    try { $held=Read-Role $fixed $Cap $WantText }
    catch { $script:classicPhysicalCloseKnown=$false; throw }
    Assert-ZstdRelationGate ((ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parent) '_ZSTD_SOURCE_PARENT'
    return $held
}
function Read-ZstdRelationText([string]$Path, $Canonical, $Checkout) {
    # Two predeclared representations only. Read-ZstdFixedRole repeats a held stream and
    # exact named file mark; it does not claim a continuous hostile-path witness.
    $role = Read-ZstdFixedRole $Path ([long]$Checkout.bytes) $true
    $lf = ($role.bytes -eq [long]$Canonical.bytes -and $role.sha256 -ceq $Canonical.sha256)
    $crlf = ($role.bytes -eq [long]$Checkout.bytes -and $role.sha256 -ceq $Checkout.sha256)
    Assert-ZstdRelationGate ($lf -or $crlf) '_ZSTD_SOURCE_PIN'
    $text = $role.text
    if (!$lf) {
        $text = $text.Replace("`r`n", "`n")
    }
    Assert-ZstdRelationGate (!$text.Contains([char]13) -and !$text.Contains([char]0)) '_ZSTD_SOURCE_TEXT'
    $bytes = [Text.UTF8Encoding]::new($false,$true).GetBytes($text)
    try {
        Assert-ZstdRelationGate ($bytes.LongLength -eq [long]$Canonical.bytes -and
            (Hex ([Security.Cryptography.SHA256]::HashData($bytes))) -ceq $Canonical.sha256) '_ZSTD_SOURCE_TEXT'
    } finally {
        try { [Array]::Clear($bytes,0,$bytes.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
    return [ordered]@{ text=$text; role=$role }
}

# The one pinned VS resource script has an upstream CRLF transport rule.
# The build receipt retains raw extent/hash; only the notice text becomes LF.
# This function is not an alternate source admission or generic EOL fallback.
function Convert-ZstdFixedRcNoticeText([string]$Text,$Transport) {
    Assert-ZstdRelationGate ($Transport.raw.bytes -gt 0 -and $Transport.raw.bytes -le 2097152 -and
        $Transport.canonical.bytes -gt 0 -and $Transport.lfCount -gt 0 -and
        $Transport.raw.bytes -eq $Transport.canonical.bytes+$Transport.lfCount -and
        $Text.Length -gt 0 -and $Text.Length -le 2097152 -and
        $Transport.raw.sha256 -cmatch '\A[0-9a-f]{64}\z' -and
        $Transport.canonical.sha256 -cmatch '\A[0-9a-f]{64}\z') '_ZSTD_RC_TRANSPORT'
    $utf8=[Text.UTF8Encoding]::new($false,$true)
    Assert-ZstdRelationGate ($utf8.GetByteCount($Text) -eq $Transport.raw.bytes) '_ZSTD_RC_RAW'
    $raw=$null
    $canonical=$null
    $lf=$null
    try {
        $raw=$utf8.GetBytes($Text)
        Assert-ZstdRelationGate ($raw.LongLength -eq $Transport.raw.bytes -and
            (Hex ([Security.Cryptography.SHA256]::HashData($raw))) -ceq $Transport.raw.sha256) '_ZSTD_RC_RAW'
        $withoutPairs=$Text.Replace("`r`n",'')
        Assert-ZstdRelationGate (!$withoutPairs.Contains([char]13) -and !$withoutPairs.Contains([char]10) -and
            !$Text.Contains([char]0) -and !$Text.Contains([char]0xfeff) -and
            $Text.Length-$withoutPairs.Length -eq 2*$Transport.lfCount) '_ZSTD_RC_LINES'
        $lf=$Text.Replace("`r`n","`n")
        Assert-ZstdRelationGate ($utf8.GetByteCount($lf) -eq $Transport.canonical.bytes) '_ZSTD_RC_CANONICAL'
        $canonical=$utf8.GetBytes($lf)
        Assert-ZstdRelationGate ($canonical.LongLength -eq $Transport.canonical.bytes -and
            (Hex ([Security.Cryptography.SHA256]::HashData($canonical))) -ceq $Transport.canonical.sha256) '_ZSTD_RC_CANONICAL'
    } finally {
        try {
            if ($null -ne $canonical) { [Array]::Clear($canonical,0,$canonical.Length) }
        } catch { $script:classicPhysicalCloseKnown=$false; throw }
        finally {
            if ($null -ne $raw) {
                try { [Array]::Clear($raw,0,$raw.Length) }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
        }
    }
    return $lf
}

function Get-ZstdExpectedSourceSet([string]$Repo) {
    $declared = Read-ZstdRelationText (Join-Path $Repo 'tools/native_qualification/zstd_same_build_source_relation.json') `
        @{bytes=61406;sha256='6a6f63f2600e54984894714ec17a37d28d14cc619e2e5e2c8d52b3e70904dcf2'} `
        @{bytes=62837;sha256='51bd38c35fc01da4524dc08326d21aec75319922d6506264dcdff0d31316d7c7'}
    $model = ConvertFrom-Json -AsHashtable -Depth 32 -InputObject $declared.text
    Assert-ZstdRelationGate ($model.schema -ceq 'flitzzip-zstd-same-build-source-relation/1' -and
        $model.source.projectSourceLF.Count -eq 63 -and $model.source.projectBytes -eq 415639 -and
        $model.source.postpatch.unchangedFromEvidence -eq 53 -and $model.source.postpatch.rawUnchangedFromEvidence -eq 52 -and
        $model.source.postpatch.fixedRawTransport.Count -eq 1 -and
        $model.source.postpatch.changed.Count -eq 33 -and $model.source.postpatch.generated.Count -eq 9 -and
        $model.source.postpatch.expectedTotal -eq 95 -and $model.source.compileRoles.Count -eq 40) '_ZSTD_MANIFEST'
    $evidenceRow = $model.source.upstreamEvidence
    $evidenceText = Read-ZstdRelationText (Join-Path $Repo $evidenceRow.path) $evidenceRow.canonical $evidenceRow.checkout
    $evidence = ConvertFrom-Json -AsHashtable -Depth 32 -InputObject $evidenceText.text
    Assert-ZstdRelationGate ($evidence.schema -ceq 'flitzzip-zstd-component-notice-source-evidence/1' -and
        $evidence.publisher.version -ceq '1.5.7' -and $evidence.sourceRoles.Count -eq 86 -and
        $evidence.blocks.Count -eq 57 -and $evidence.noticeFiles.Count -eq 2) '_ZSTD_EVIDENCE'
    $expected = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $fold = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $evidence.sourceRoles) {
        Assert-ZstdRelationGate ($row.path -cmatch '\A(?:lib/(?:common|compress|decompress|dictBuilder|legacy)/[A-Za-z0-9_]+\.[ch]|lib/[A-Za-z0-9_]+\.h|build/VS2010/libzstd-dll/libzstd-dll\.rc)\z' -and
            $fold.Add($row.path) -and $row.bytes -gt 0 -and $row.bytes -le 2097152 -and
            $row.sha256 -cmatch '\A[0-9a-f]{64}\z') '_ZSTD_EVIDENCE_ROLE'
        $expected.Add($row.path,[ordered]@{path=$row.path;bytes=[long]$row.bytes;sha256=$row.sha256;generatedFrom=''})
    }
    $rc=$model.source.postpatch.fixedRawTransport[0]
    Assert-ZstdRelationGate ($rc.Count -eq 6 -and $rc.path -ceq 'build/VS2010/libzstd-dll/libzstd-dll.rc' -and
        $rc.mode -ceq 'EXACT_CRLF_RAW_CANONICAL_LF_NOTICE_ONLY' -and $rc.lfCount -eq 51 -and
        $rc.canonical.Count -eq 4 -and $rc.canonical.bytes -eq 1410 -and
        $rc.canonical.sha256 -ceq '6530fc5d73e62db18585a4cef7255ebf79469564a8e7a6dfe7e786b4c046b075' -and
        $rc.canonical.git1 -ceq '13e8746ffb5bed68a685ff39ca696ef22ce6d08e' -and
        $rc.canonical.git256 -ceq '92a2f4fc6d70918f73f02187e0656237239a1c70a8a91150e05e9d696678d027' -and
        $rc.raw.Count -eq 4 -and $rc.raw.bytes -eq 1461 -and
        $rc.raw.sha256 -ceq 'c5fdd8b7fcd01f11e3d24617fb3f4119f142e33e11676a118b4607c594a337da' -and
        $rc.raw.git1 -ceq '63631037d860f29b5351ae488cc02e1a4b40f075' -and
        $rc.raw.git256 -ceq '16455b4aa8e7587fe271ec76853c6ccc1f3f37baa49bd8f8f3b269eb18c6e83c' -and
        $rc.upstreamAttributes.Count -eq 6 -and $rc.upstreamAttributes.path -ceq '.gitattributes' -and
        $rc.upstreamAttributes.bytes -eq 348 -and $rc.upstreamAttributes.rule -ceq '*.rc text eol=crlf' -and
        $rc.upstreamAttributes.sha256 -ceq '0ee157945a4a1cc81ac5bd2f9d6a985363516201f50cda9602f4a6a16fb778bb' -and
        $rc.upstreamAttributes.git1 -ceq '6212bd405b4a952331871f838c3b878609403e0c' -and
        $rc.upstreamAttributes.git256 -ceq '1a29d6fbd60819b2095dac5669967022abc4785a797313503cad792f5d4a13aa') '_ZSTD_RC_TRANSPORT'
    $rcEvidence=@($evidence.sourceRoles | Where-Object {$_.path -ceq $rc.path})
    Assert-ZstdRelationGate ($rcEvidence.Count -eq 1 -and $expected.ContainsKey($rc.path) -and
        $rcEvidence[0].bytes -eq $rc.canonical.bytes -and $rcEvidence[0].sha256 -ceq $rc.canonical.sha256 -and
        $rcEvidence[0].gitSha1 -ceq $rc.canonical.git1 -and $rcEvidence[0].gitSha256 -ceq $rc.canonical.git256) '_ZSTD_RC_TRANSPORT'
    $changed = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($row in $model.source.postpatch.changed) {
        Assert-ZstdRelationGate ($expected.ContainsKey($row.path) -and $changed.Add($row.path) -and
            $null -eq $row.extent -and $row.sourceSha256 -ceq $expected[$row.path].sha256 -and
            $row.expectedPostpatchSha256 -cmatch '\A[0-9a-f]{64}\z' -and
            $row.expectedPostpatchSha256 -cne $row.sourceSha256) '_ZSTD_TRANSFORM'
        $expected[$row.path]=[ordered]@{path=$row.path;bytes=$null;sha256=$row.expectedPostpatchSha256;generatedFrom=''}
    }
    $generated = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach ($row in $model.source.postpatch.generated) {
        Assert-ZstdRelationGate ($row.path -cmatch '\Alib/(?:common/)?[A-Za-z0-9_]+\.h\z' -and
            $row.from -cmatch '\Alib/(?:common/)?[A-Za-z0-9_]+\.h\z' -and
            $fold.Add($row.path) -and $expected.ContainsKey($row.from) -and $changed.Contains($row.from) -and
            $null -eq $row.expectedExtent -and $row.expectedPostpatchSha256 -cmatch '\A[0-9a-f]{64}\z') '_ZSTD_GENERATED_ROLE'
        $one=[ordered]@{path=$row.path;bytes=$null;sha256=$row.expectedPostpatchSha256;generatedFrom=$row.from}
        $expected.Add($row.path,$one); $generated.Add($row.path,$one)
    }
    # Exactly one upstream occurrence belongs wholly to the independently
    # reconstructed removed XXH3 region. This is a fixed source proof,
    # not an actual read of an intermediate or a generic notice waiver.
    $presenceModel=$model.receipt.noticeSourcePresence
    Assert-ZstdRelationGate ($presenceModel.Count -eq 8 -and
        $presenceModel.upstreamUniquePathBlockPairs -eq 154 -and $presenceModel.retainedOriginalPairs -eq 153 -and
        $presenceModel.removedOriginalPairs -eq 1 -and $presenceModel.generatedLineageAdditionalPairs -eq 12 -and
        $presenceModel.retainedGeneratedPairs -eq 9 -and $presenceModel.removedGeneratedPairs -eq 3 -and
        $presenceModel.accountedTotal -eq 166) '_ZSTD_REMOVED_SCOPE'
    $removed=$model.source.postpatch.removedNoticeRelation
    Assert-ZstdRelationGate ($removed.Count -eq 8 -and
        $removed.mode -ceq 'EXACT_SOURCE_PROVEN_REMOVED_XXH3_ATTRIBUTION' -and
        $removed.blockOrdinal -eq 11 -and $removed.block.Count -eq 5 -and
        $removed.block.part -eq 1 -and $removed.block.offset -eq 9074 -and
        $removed.block.bytes -eq 90 -and
        $removed.block.sha256 -ceq '5716c20c1f285d42ba9f868f824b236537f2d50202172611708d9f2d93c6227b' -and
        $removed.block.location.Count -eq 5 -and $removed.block.location[0] -ceq 'lib/common/xxhash.h' -and
        $removed.block.location[1] -eq 4226 -and $removed.block.location[2] -eq 4226 -and
        $removed.block.location[3] -eq 146541 -and $removed.block.location[4] -eq 146631) '_ZSTD_REMOVED_SCOPE'
    $sourceBlock=$evidence.blocks[11]
    Assert-ZstdRelationGate ($sourceBlock.part -eq $removed.block.part -and
        $sourceBlock.offset -eq $removed.block.offset -and $sourceBlock.bytes -eq $removed.block.bytes -and
        $sourceBlock.sha256 -ceq $removed.block.sha256 -and $sourceBlock.locations.Count -eq 1 -and
        (ConvertTo-Json -InputObject $sourceBlock.locations[0] -Compress) -ceq
        (ConvertTo-Json -InputObject $removed.block.location -Compress)) '_ZSTD_REMOVED_SCOPE'
    $upstream=$removed.upstream
    $preSpecial=$removed.preSpecial
    $interval=$removed.removed
    $intervalPin=$interval.pin
    Assert-ZstdRelationGate ($upstream.Count -eq 4 -and $upstream.bytes -eq 262488 -and
        $upstream.sha256 -ceq '8cb837b21a8fe9a6b9dbcd0961ab16e733bfcbfa9e003f3a496ce07ae80aa8ee' -and
        $upstream.git1 -ceq 'b6af402fdf4c9a39207974448a0525e20631c115' -and
        $upstream.git256 -ceq '4c5df3b9fa6c8f07ecbc8c670b1fb71b71ea11e88dc86b4d0eda82738b8027a3' -and
        $preSpecial.Count -eq 4 -and $preSpecial.bytes -eq 189148 -and
        $preSpecial.sha256 -ceq '012b2e525a28b1345d0c0b636c01a40b9c8a9b99188a8f1fd6161142eeb52072' -and
        $preSpecial.git1 -ceq '52595069d7bd81a8760e6eb036373f297c610e77' -and
        $preSpecial.git256 -ceq 'c18d5ebb55e09c4a87434496d1dc7b51d44894a98f996fb10226075d3e5f1f55' -and
        $interval.Count -eq 4 -and $interval.start -eq 53255 -and $interval.end -eq 189098 -and
        $interval.block11Offset -eq 72254 -and $interval.end -le $preSpecial.bytes -and
        $interval.block11Offset -ge $interval.start -and
        $interval.block11Offset+$removed.block.bytes -le $interval.end -and
        $intervalPin.Count -eq 4 -and $intervalPin.bytes -eq 135843 -and
        $intervalPin.sha256 -ceq 'b41fda02ab65a6998a9d5ecd317ceab83479b3f9c577cf53bfc141ba32e6f60b' -and
        $intervalPin.git1 -ceq '2c6fdaa4e3462261580ca0437bc785a9e4e78182' -and
        $intervalPin.git256 -ceq 'cd456ee742e238771779ce32abaa0dbb93b1b1dd7e92f79d0b2ef38d8d4a39b7' -and
        $intervalPin.bytes -eq $interval.end-$interval.start) '_ZSTD_REMOVED_INTERVAL'
    $upstreamRow=@($evidence.sourceRoles | Where-Object {$_.path -ceq 'lib/common/xxhash.h'})
    Assert-ZstdRelationGate ($upstreamRow.Count -eq 1 -and $upstreamRow[0].bytes -eq $upstream.bytes -and
        $upstreamRow[0].sha256 -ceq $upstream.sha256 -and $upstreamRow[0].gitSha1 -ceq $upstream.git1 -and
        $upstreamRow[0].gitSha256 -ceq $upstream.git256) '_ZSTD_REMOVED_SCOPE'
    $fixedRemovedRoles=@(
        ,@('lib/common/xxhash.h',16890L,'8a8aa3325b1c78b4fc3b02bd29ff173f97f5f08518a682ef028dd0cd56b3ad82',
            '8aec535a6a8145b2539896748e6002562d723ab2','ab454d518c5ac45ba4482e7b2664d1bddd40de17e97fd02a3f2f4937ce388aa8')
        ,@('lib/common/xxhash_public.h',41494L,'c59f7c221de7fc81e4ad8bd846fa4ad0a6aa9786d9d6b171597aaf4192df8d3b',
            'ab74f5c54e59d52a47dc0d0d577ea7e930126705','e836f126a25e02db53c9196ec417c5155cf5ed4dc53339fd77b1fc0fc524751a')
        ,@('lib/common/xxhash_static.h',17281L,'ddbb9277eaae16da08df87b21d4a75ec30aa4b0515d69738bdbd0201d8750ccf',
            'd766268fdaf67806873ccbfca234da91d3e6e0bf','70a56a295413b4c0f3270392c707662f701c5f9ad4bb82d4cc465fe03dae21a8')
        ,@('lib/common/xxhash_implementation.h',53521L,'eb4ad90d196d13bb7688d992fa4dc70448a681fa1db9925de0ff5f75beb39be0',
            'e94d534aa0f675003d8ed8003af0aef69a7492bd','8d810e10015a5b334cf93c64e96aa424afa02323476365dcb7d9738f6cebca78')
    )
    Assert-ZstdRelationGate ($removed.terminalRoles.Count -eq 4 -and
        @($generated.Values | Where-Object {$_.generatedFrom -ceq 'lib/common/xxhash.h'}).Count -eq 3) '_ZSTD_REMOVED_SCOPE'
    for ($i=0; $i -lt 4; ++$i) {
        $row=$removed.terminalRoles[$i];$fixed=$fixedRemovedRoles[$i]
        Assert-ZstdRelationGate ($row.Count -eq 5 -and $row.path -ceq $fixed[0] -and
            $row.bytes -eq $fixed[1] -and $row.sha256 -ceq $fixed[2] -and $row.git1 -ceq $fixed[3] -and
            $row.git256 -ceq $fixed[4] -and $expected.ContainsKey($row.path) -and
            $null -eq $expected[$row.path].bytes -and $expected[$row.path].sha256 -ceq $row.sha256 -and
            (($i -eq 0 -and !$generated.ContainsKey($row.path)) -or
             ($i -gt 0 -and $generated.ContainsKey($row.path) -and
              $generated[$row.path].generatedFrom -ceq 'lib/common/xxhash.h'))) '_ZSTD_REMOVED_SCOPE'
        $expected[$row.path].bytes=[long]$row.bytes
    }
    # Exact raw transport changes one canonical-unchanged RC role only.
    Assert-ZstdRelationGate (!$changed.Contains($rc.path) -and !$generated.ContainsKey($rc.path) -and
        $expected[$rc.path].bytes -eq $rc.canonical.bytes -and
        $expected[$rc.path].sha256 -ceq $rc.canonical.sha256) '_ZSTD_RC_TRANSPORT'
    $expected[$rc.path]=[ordered]@{path=$rc.path;bytes=[long]$rc.raw.bytes;sha256=$rc.raw.sha256;generatedFrom=''}
    Assert-ZstdRelationGate ($expected.Count -eq 95 -and $changed.Count -eq 33 -and
        $generated.Count -eq 9 -and $fold.Count -eq 95) '_ZSTD_SOURCE_COUNT'
    return [ordered]@{model=$model;evidence=$evidence;expected=$expected;generated=$generated;
        manifest=$declared.role;evidenceRole=$evidenceText.role;fixedRcTransport=$rc;removedNotice=$removed}
}

function Get-ZstdProjectSourceReceipt([string]$Repo,$Context) {
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $result=[Collections.Generic.List[object]]::new()
    $sum=0L
    foreach ($row in $Context.model.source.projectSourceLF) {
        Assert-ZstdRelationGate ($row.path -cmatch '\Acmake/(?:PatchZstdLegacy\.cmake|Zstd[A-Za-z0-9_]+\.(?:cmake|c|cpp|h))\z' -and
            $seen.Add($row.path) -and $row.bytes -gt 0 -and $row.bytes -le 2097152 -and
            $row.sha256 -cmatch '\A[0-9a-f]{64}\z' -and $row.bytes -le 2097152L-$sum) '_ZSTD_PROJECT_ROLE'
        $sum += [long]$row.bytes
        $path=Join-Path $Repo $row.path
        $null=Get-ParentReceipt $path
        $held=Read-ZstdFixedRole $path ([long]$row.bytes)
        Assert-ZstdRelationGate ($held.bytes -eq $row.bytes -and $held.sha256 -ceq $row.sha256) '_ZSTD_PROJECT_PIN'
        $result.Add([ordered]@{path=$row.path;bytes=$held.bytes;sha256=$held.sha256;mark=$held.mark})
    }
    Assert-ZstdRelationGate ($result.Count -eq 63 -and $sum -eq 415639) '_ZSTD_PROJECT_COUNT'
    $archive=$Context.model.source.archive
    $archivePath=Join-Path $Repo $archive.path
    $null=Get-ParentReceipt $archivePath
    $archiveRole=Read-ZstdFixedRole $archivePath ([long]$archive.bytes)
    Assert-ZstdRelationGate ($archiveRole.bytes -eq $archive.bytes -and
        $archiveRole.sha256 -ceq $archive.expectedSha256) '_ZSTD_ARCHIVE_PIN'
    $top=$Context.model.source.cmakeLists
    $topRole=Read-ZstdFixedRole (Join-Path $Repo $top.path) ([long]$top.bytes)
    Assert-ZstdRelationGate ($topRole.bytes -eq $top.bytes -and $topRole.sha256 -ceq $top.sha256) '_ZSTD_TOP_PIN'
    $policy=$Context.model.source.currentHistoricalBoundary
    $policyRole=Read-ZstdFixedRole (Join-Path $Repo $policy.path) ([long]$policy.bytes)
    Assert-ZstdRelationGate ($policyRole.bytes -eq $policy.bytes -and $policyRole.sha256 -ceq $policy.sha256) '_ZSTD_POLICY_PIN'
    $notices=[Collections.Generic.List[object]]::new()
    foreach ($row in $Context.model.source.notices) {
        $held=Read-ZstdRelationText (Join-Path $Repo $row.path) $row.canonical $row.checkout
        $notices.Add([ordered]@{path=$row.path;bytes=$held.role.bytes;sha256=$held.role.sha256;mark=$held.role.mark})
    }
    Assert-ZstdRelationGate ($notices.Count -eq 5) '_ZSTD_NOTICE_ROSTER'
    return [ordered]@{roles=$result.ToArray();bytes=$sum;archive=$archiveRole;top=$topRole;
        policy=$policyRole;notices=$notices.ToArray()}
}

function Get-ZstdOwnedDirectoryReceipt([string]$Root) {
    # Only the extracted, separately owned source subtree has stable directory
    # marks. Build/runner-temp parent directories are checked by path admission,
    # not by a false claim that their mtimes cannot change during compilation.
    $directories=@('', 'lib', 'lib/common', 'lib/compress', 'lib/decompress',
        'lib/dictBuilder', 'lib/legacy', 'build', 'build/VS2010', 'build/VS2010/libzstd-dll')
    $marks=[Collections.Generic.List[string]]::new()
    foreach ($name in $directories) {
        $path=if ($name -ceq '') {$Root} else {Join-Path $Root $name}
        $null=Get-ParentReceipt $path
        $marks.Add((Get-DirectoryMark $path))
    }
    return ,$marks.ToArray()
}

function Test-ZstdSourceRoster([string]$Root,$Expected) {
    $actual=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $caseFold=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($dir in @('lib','lib/common','lib/compress','lib/decompress','lib/dictBuilder','lib/legacy')) {
        $path=Join-Path $Root $dir
        $null=Get-ParentReceipt $path
        $null=Get-DirectoryMark $path
        $items=[IO.Directory]::EnumerateFileSystemEntries($path).GetEnumerator()
        $count=0
        try {
            while ($items.MoveNext()) {
                Assert-ZstdRelationGate (++$count -le 256) '_ZSTD_DIRECTORY_ROSTER'
                $leaf=[IO.Path]::GetFileName([string]$items.Current)
                if ($leaf -notmatch '\.[ch]\z') { continue }
                $name=$dir+'/'+$leaf
                $null=Get-ParentReceipt (Join-Path $path $leaf)
                $item=Ordinary (Join-Path $path $leaf) $false
                Assert-ZstdRelationGate ($item -is [IO.FileInfo] -and !$item.PSIsContainer -and
                    $Expected.ContainsKey($name) -and $actual.Add($name) -and $caseFold.Add($name)) '_ZSTD_DIRECTORY_ROLE'
            }
            Assert-ZstdRelationGate ($count -gt 0) '_ZSTD_DIRECTORY_ROSTER'
        } finally {
            try { $items.Dispose() }
            catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    }
    $rc='build/VS2010/libzstd-dll/libzstd-dll.rc'
    Assert-ZstdRelationGate ($Expected.ContainsKey($rc) -and $actual.Add($rc) -and $caseFold.Add($rc) -and
        $actual.Count -eq 95 -and $caseFold.Count -eq 95 -and $actual.SetEquals($Expected.Keys)) '_ZSTD_DIRECTORY_ROSTER'
}

# This diagnostic mirrors the original short-circuit predicates without
# altering the seen set. Its nonzero code never admits a notice.
function Get-ZstdNoticePresenceCode($Texts,$Found,[string]$Path,[string]$Key,[string]$Text) {
    if (!$Texts.ContainsKey($Path)) { return 1 }
    if ($Found.Contains($Key)) { return 2 }
    if (!$Texts[$Path].Contains($Text,[StringComparison]::Ordinal)) { return 4 }
    return 0
}

# Only the fixed source-proven removal branch calls this role relation.
# Every actual text must retain the exact strong terminal role identity and
# omit the one independently pinned removed block; no missing-role success.
function Test-ZstdRemovedNoticeAbsence($FinalRoles,$Texts,$Expected,[string]$Text) {
    Assert-ZstdRelationGate ($FinalRoles.Count -eq 4 -and $Text.Length -gt 0 -and
        $Text.Length -le 65536) '_ZSTD_REMOVED_SCOPE'
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $utf8=[Text.UTF8Encoding]::new($false,$true)
    foreach ($row in $FinalRoles) {
        Assert-ZstdRelationGate ($row.path -is [string] -and $seen.Add($row.path) -and
            $Texts.ContainsKey($row.path) -and $Expected.ContainsKey($row.path) -and
            $row.bytes -gt 0 -and $row.bytes -le 2097152 -and
            $row.sha256 -cmatch '\A[0-9a-f]{64}\z') '_ZSTD_REMOVED_SCOPE'
        Assert-ZstdRelationGate ($Expected[$row.path].bytes -eq $row.bytes -and
            $Expected[$row.path].sha256 -ceq $row.sha256 -and
            $utf8.GetByteCount($Texts[$row.path]) -eq $row.bytes) '_ZSTD_REMOVED_PIN'
        $raw=$utf8.GetBytes($Texts[$row.path])
        try {
            Assert-ZstdRelationGate ($raw.LongLength -eq $row.bytes -and
                (Hex ([Security.Cryptography.SHA256]::HashData($raw))) -ceq $row.sha256) '_ZSTD_REMOVED_PIN'
            Assert-ZstdRelationGate (!$Texts[$row.path].Contains($Text,[StringComparison]::Ordinal)) '_ZSTD_REMOVED_PRESENT'
        } finally {
            try { [Array]::Clear($raw,0,$raw.Length) }
            catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    }
    Assert-ZstdRelationGate ($seen.Count -eq 4) '_ZSTD_REMOVED_SCOPE'
}

function Test-ZstdNoticePresence([string]$Repo, $Context, $Texts) {
    $noticeBuffers=[Collections.Generic.List[byte[]]]::new()
    $found=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $derived=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $removedOriginal=0;$removedGenerated=0
    try {
        foreach ($number in 1,2) {
            $name='third_party/zstd/COMPONENT-NOTICES-'+$number+'.txt'
            $row=@($Context.model.source.notices | Where-Object {$_.path -ceq $name})
            Assert-ZstdRelationGate ($row.Count -eq 1) '_ZSTD_NOTICE_ROLE'
            $held=Read-ZstdRelationText (Join-Path $Repo $name) $row[0].canonical $row[0].checkout
            $noticeBuffers.Add([Text.UTF8Encoding]::new($false,$true).GetBytes($held.text))
        }
        $blockOrdinal=0
        foreach ($block in $Context.evidence.blocks) {
            Assert-ZstdRelationGate ($block.part -in @(1,2) -and $block.offset -ge 0 -and
                $block.bytes -gt 0 -and $block.bytes -le 65536 -and $block.sha256 -cmatch '\A[0-9a-f]{64}\z') '_ZSTD_NOTICE_BLOCK'
            $buffer=$noticeBuffers[[int]$block.part-1]
            Assert-ZstdRelationGate ($block.offset -le $buffer.Length -and
                $block.bytes -le $buffer.Length-$block.offset) '_ZSTD_NOTICE_BLOCK'
            $piece=[byte[]]::new([int]$block.bytes)
            try {
                [Array]::Copy($buffer,[int]$block.offset,$piece,0,$piece.Length)
                Assert-ZstdRelationGate ((Hex ([Security.Cryptography.SHA256]::HashData($piece))) -ceq $block.sha256) '_ZSTD_NOTICE_BLOCK'
                $text=[Text.UTF8Encoding]::new($false,$true).GetString($piece)
                foreach ($location in $block.locations) {
                    $path=[string]$location[0]
                    $key=$path+':'+$block.sha256
                    if ($blockOrdinal -eq $Context.removedNotice.blockOrdinal) {
                        Assert-ZstdRelationGate ($path -ceq 'lib/common/xxhash.h' -and
                            $block.sha256 -ceq $Context.removedNotice.block.sha256 -and
                            $block.bytes -eq $Context.removedNotice.block.bytes -and
                            $found.Add($key) -and $removedOriginal -eq 0) '_ZSTD_REMOVED_SCOPE'
                        Test-ZstdRemovedNoticeAbsence $Context.removedNotice.terminalRoles $Texts $Context.expected $text
                        ++$removedOriginal
                        foreach ($generated in $Context.generated.Values) {
                            if ($generated.generatedFrom -cne $path) { continue }
                            Assert-ZstdRelationGate ($derived.Add($generated.path+':'+$block.sha256)) '_ZSTD_REMOVED_SCOPE'
                            ++$removedGenerated
                        }
                        Assert-ZstdRelationGate ($removedGenerated -eq 3) '_ZSTD_REMOVED_SCOPE'
                        continue
                    }
                    $presenceCode=Get-ZstdNoticePresenceCode $Texts $found $path $key $text
                    if ($presenceCode -ne 0) {
                        $sourceOrdinal=-1
                        for ($sourceIndex=0; $sourceIndex -lt $Context.evidence.sourceRoles.Count; ++$sourceIndex) {
                            if ($Context.evidence.sourceRoles[$sourceIndex].path -ceq $path) {
                                $sourceOrdinal=$sourceIndex
                                break
                            }
                        }
                        if ($blockOrdinal -ge 0 -and $blockOrdinal -lt 57 -and
                            $found.Count -ge 0 -and $found.Count -lt 154 -and
                            $sourceOrdinal -ge -1 -and $sourceOrdinal -lt 86 -and $presenceCode -in @(1,2,4)) {
                            Write-Information -InformationAction Continue -MessageData (
                                'FLITZ_STORE_CLASSIC_ZSTD_NOTICE_PRESENCE HOLD block={0} occurrence={1} source={2} code={3} body_relay=0' -f
                                $blockOrdinal,$found.Count,$sourceOrdinal,$presenceCode)
                        }
                    }
                    Assert-ZstdRelationGate ($Texts.ContainsKey($path) -and $found.Add($key) -and
                        $Texts[$path].Contains($text,[StringComparison]::Ordinal)) '_ZSTD_NOTICE_PRESENCE'
                    foreach ($generated in $Context.generated.Values) {
                        if ($generated.generatedFrom -cne $path) { continue }
                        $newKey=$generated.path+':'+$block.sha256
                        Assert-ZstdRelationGate ($Texts.ContainsKey($generated.path) -and $derived.Add($newKey) -and
                            $Texts[$generated.path].Contains($text,[StringComparison]::Ordinal)) '_ZSTD_GENERATED_NOTICE'
                    }
                }
            } finally {
                try { [Array]::Clear($piece,0,$piece.Length) }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
            $blockOrdinal++
        }
        Assert-ZstdRelationGate ($found.Count -eq 154 -and $derived.Count -eq 12 -and
            $removedOriginal -eq 1 -and $removedGenerated -eq 3) '_ZSTD_NOTICE_COUNT'
        return [ordered]@{upstreamEvidence=154;retainedOriginal=153;removedOriginal=1;
            generatedRelations=12;retainedGenerated=9;removedGenerated=3;
            retainedTotal=162;removedTotal=4;accountedTotal=166}
    } finally {
        foreach ($bytes in $noticeBuffers) {
            try { [Array]::Clear($bytes,0,$bytes.Length) }
            catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    }
}

function Get-ZstdPatchedSourceReceipt([string]$Repo,[string]$Build,$Context,[bool]$CheckNotices) {
    $root=Join-Path $Build 'zstd-v1.5.7-source\zstd-1.5.7'
    $null=Get-ParentReceipt $root
    $before=Get-ZstdOwnedDirectoryReceipt $root
    Test-ZstdSourceRoster $root $Context.expected
    $rows=[Collections.Generic.List[object]]::new()
    $sum=0L
    # Precharge the entire declared set before reading source bodies.
    $names=[string[]]@($Context.expected.Keys)
    [Array]::Sort($names,[StringComparer]::Ordinal)
    foreach ($name in $names) {
        $expected=$Context.expected[$name]
        $path=Join-Path $root ($name.Replace('/','\'))
        $null=Get-ParentReceipt $path
        $item=Ordinary $path $false
        $extent=[long]$item.Length
        # A failed precharge does not admit a source body. Report only
        # the sorted fixed-role ordinal and four finite original conjuncts.
        if (!($extent -gt 0 -and $extent -le 2097152 -and
            $extent -le 16777216L-$sum -and ($null -eq $expected.bytes -or $extent -eq $expected.bytes))) {
            $mask=0
            if ($extent -le 0) { $mask=$mask -bor 1 }
            if ($extent -gt 2097152) { $mask=$mask -bor 2 }
            if ($extent -gt 16777216L-$sum) { $mask=$mask -bor 4 }
            if ($null -ne $expected.bytes -and $extent -ne $expected.bytes) { $mask=$mask -bor 8 }
            $observedBytes=if ($extent -ge 0 -and $extent -le 2097152) {$extent} else {-1L}
            $expectedBytes=if ($null -ne $expected.bytes -and $expected.bytes -gt 0 -and
                $expected.bytes -le 2097152) {[long]$expected.bytes} else {-1L}
            if ($rows.Count -ge 0 -and $rows.Count -lt 95 -and $mask -gt 0 -and $mask -lt 16 -and
                $sum -ge 0 -and $sum -le 16777216L) {
                Write-Information -InformationAction Continue -MessageData (
                    'FLITZ_STORE_CLASSIC_ZSTD_SOURCE_CAP HOLD ordinal={0} mask={1} expected_bytes={2} observed_bytes={3} precharged_bytes={4} body=0' -f
                    $rows.Count,$mask,$expectedBytes,$observedBytes,$sum)
            }
        }
        Assert-ZstdRelationGate ($extent -gt 0 -and $extent -le 2097152 -and
            $extent -le 16777216L-$sum -and ($null -eq $expected.bytes -or $extent -eq $expected.bytes)) '_ZSTD_SOURCE_CAP'
        $sum+=$extent
        $rows.Add([ordered]@{path=$name;full=$item.FullName;bytes=$extent;sha256=$expected.sha256;mark=Mark $item})
    }
    $texts=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    $pins=[Collections.Generic.List[object]]::new()
    foreach ($row in $rows) {
        $held=Read-ZstdFixedRole $row.full ([long]$row.bytes) $CheckNotices
        Assert-ZstdRelationGate ($held.bytes -eq $row.bytes -and $held.sha256 -ceq $row.sha256 -and
            $held.mark -ceq $row.mark) '_ZSTD_POSTPATCH_PIN'
        $pins.Add([ordered]@{path=$row.path;bytes=$held.bytes;sha256=$held.sha256;mark=$held.mark})
        if ($CheckNotices) {
            if ($row.path -ceq $Context.fixedRcTransport.path) {
                Assert-ZstdRelationGate ($row.bytes -eq $Context.fixedRcTransport.raw.bytes -and
                    $row.sha256 -ceq $Context.fixedRcTransport.raw.sha256) '_ZSTD_RC_TRANSPORT'
                $text=Convert-ZstdFixedRcNoticeText $held.text $Context.fixedRcTransport
                $texts.Add($row.path,$text)
            } else { $texts.Add($row.path,$held.text) }
        }
    }
    $presence=if ($CheckNotices) {Test-ZstdNoticePresence $Repo $Context $texts} else {$null}
    Test-ZstdSourceRoster $root $Context.expected
    $after=Get-ZstdOwnedDirectoryReceipt $root
    Assert-ZstdRelationGate ($pins.Count -eq 95 -and
        (ConvertTo-Json -InputObject $before -Compress) -ceq (ConvertTo-Json -InputObject $after -Compress)) '_ZSTD_SOURCE_REPEAT'
    return [ordered]@{pins=$pins.ToArray();bytes=$sum;directory=$after;presence=$presence}
}

function Get-ZstdGraphCompileReceipt([string]$Repo,[string]$Build,$Context,$Target) {
    Assert-ZstdRelationGate ($Target.name -ceq 'libzstd_shared' -and
        $Target.type -ceq 'SHARED_LIBRARY' -and $Target.sources.Count -gt 40 -and
        $Target.sources.Count -le 96 -and $Target.compileGroups.Count -gt 0 -and
        $Target.compileGroups.Count -le 16) '_ZSTD_GRAPH_TARGET'
    $root=Join-Path $Build 'zstd-v1.5.7-source\zstd-1.5.7'
    $expected=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in @($Context.model.source.compileRoles)+@($Context.model.source.resourceRole)) {
        $base=if ($row.language -ceq 'CXX') {$Repo} else {$root}
        $path=Get-FullPath (Join-Path $base $row.path)
        Assert-ZstdRelationGate (!$expected.ContainsKey($path) -and $row.language -cin @('C','CXX','RC')) '_ZSTD_GRAPH_ROLE'
        $expected.Add($path,$row)
    }
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $sourceIndexes=[Collections.Generic.HashSet[int]]::new()
    $counts=[ordered]@{C=0;CXX=0;RC=0}
    $rows=[Collections.Generic.List[object]]::new()
    for ($i=0; $i -lt $Target.sources.Count; ++$i) {
        $source=$Target.sources[$i]
        if (!$source.ContainsKey('compileGroupIndex')) { continue }
        $groupIndex=$source.compileGroupIndex
        $name=[string]$source.path
        Assert-ZstdRelationGate ($groupIndex -is [int] -or $groupIndex -is [long]) '_ZSTD_GRAPH_GROUP'
        Assert-ZstdRelationGate ($groupIndex -ge 0 -and $groupIndex -lt $Target.compileGroups.Count -and
            $source.path -is [string] -and $name.Length -gt 0 -and $name.Length -le 1024 -and
            $name -cnotmatch '(?:\A|[/\\])\.{1,2}(?:[/\\]|\z)') '_ZSTD_GRAPH_PATH'
        $name=$name.Replace('/','\')
        $full=if ([IO.Path]::IsPathFullyQualified($name)) {Get-FullPath $name} else {Get-FullPath (Join-Path $Repo $name)}
        Assert-ZstdRelationGate ($expected.ContainsKey($full) -and $seen.Add($full) -and $sourceIndexes.Add($i)) '_ZSTD_GRAPH_ROLE'
        $group=$Target.compileGroups[$groupIndex]
        $row=$expected[$full]
        Assert-ZstdRelationGate ($group.language -ceq $row.language -and
            @($group.sourceIndexes | Where-Object {$_ -eq $i}).Count -eq 1) '_ZSTD_GRAPH_GROUP'
        $counts[$row.language]++
        $rows.Add([ordered]@{path=$row.path;language=$row.language;object=$row.object;group=[int]$groupIndex})
    }
    $reverse=[Collections.Generic.HashSet[int]]::new()
    for ($index=0; $index -lt $Target.compileGroups.Count; ++$index) {
        $group=$Target.compileGroups[$index]
        Assert-ZstdRelationGate ($group.language -cin @('C','CXX','RC')) '_ZSTD_GRAPH_GROUP'
        foreach ($i in $group.sourceIndexes) {
            Assert-ZstdRelationGate (($i -is [int] -or $i -is [long]) -and $i -ge 0 -and
                $i -lt $Target.sources.Count -and $reverse.Add([int]$i) -and
                $Target.sources[$i].compileGroupIndex -eq $index) '_ZSTD_GRAPH_GROUP'
        }
        if ($group.language -cin @('C','CXX')) {
            foreach ($definition in $Context.model.source.expectedDefinitions) {
                $macro=([string]$definition).Split('=')[0]
                $found=@($group.defines | Where-Object { $_.define -is [string] -and
                    ($_.define -ceq $macro -or $_.define.StartsWith($macro+'=',[StringComparison]::Ordinal)) })
                Assert-ZstdRelationGate ($found.Count -eq 1 -and $found[0].define -ceq $definition) '_ZSTD_GRAPH_DEFINE'
            }
        }
    }
    Assert-ZstdRelationGate ($expected.Count -eq 41 -and $seen.Count -eq 41 -and
        $sourceIndexes.SetEquals($reverse) -and $counts.C -eq 37 -and $counts.CXX -eq 3 -and $counts.RC -eq 1) '_ZSTD_GRAPH_COUNTS'
    $dllPaths=@($Target.artifacts | Where-Object {$_.path -is [string] -and $_.path -match '\.dll\z'})
    Assert-ZstdRelationGate ($dllPaths.Count -eq 1) '_ZSTD_GRAPH_DLL'
    $dll=$dllPaths[0].path.Replace('/','\')
    $dll=if ([IO.Path]::IsPathFullyQualified($dll)) {Get-FullPath $dll} else {Get-FullPath (Join-Path $Build $dll)}
    Assert-ZstdRelationGate (Test-StockPath $dll (Join-Path $Build 'Release\libzstd.dll')) '_ZSTD_GRAPH_DLL'
    return [ordered]@{roles=$rows.ToArray();counts=$counts;dll='Release/libzstd.dll';compileGroups=$Target.compileGroups.Count}
}

function Read-ZstdTrackingText([string]$Path,[long]$Cap) {
    $fixed=Get-FullPath $Path
    $parent=ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress
    $before=Ordinary $fixed $false
    $extent=[long]$before.Length
    $markBefore=Mark $before
    Assert-ZstdRelationGate ($before -is [IO.FileInfo] -and $Cap -gt 0 -and
        $Cap -le 8388608L -and $extent -ge 4 -and ($extent -band 1) -eq 0 -and
        $extent -le $Cap) '_ZSTD_TRACKING_EXTENT'
    $buffer=[byte[]]::new([int]$extent)
    $stream=$null
    try {
        try {
            $stream=[IO.File]::Open($fixed,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        } catch { $script:classicPhysicalCloseKnown=$false; throw }
        Assert-ZstdRelationGate ($stream.Length -eq $extent -and
            (Mark (Ordinary $fixed $false)) -ceq $markBefore -and
            (ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parent) '_ZSTD_TRACKING_HELD'
        $first=Hex ([Security.Cryptography.SHA256]::HashData($stream))
        Assert-ZstdRelationGate ($stream.Position -eq $extent -and $stream.ReadByte() -eq -1 -and
            (Mark (Ordinary $fixed $false)) -ceq $markBefore) '_ZSTD_TRACKING_REPEAT'
        $stream.Position=0
        $offset=0
        while ($offset -lt $buffer.Length) {
            $got=$stream.Read($buffer,$offset,$buffer.Length-$offset)
            Assert-ZstdRelationGate ($got -gt 0 -and $got -le $buffer.Length-$offset) '_ZSTD_TRACKING_READ'
            $offset+=$got
        }
        Assert-ZstdRelationGate ($stream.Position -eq $extent -and $stream.ReadByte() -eq -1 -and
            (Hex ([Security.Cryptography.SHA256]::HashData($buffer))) -ceq $first -and
            $stream.Length -eq $extent -and (Mark (Ordinary $fixed $false)) -ceq $markBefore -and
            (ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parent) '_ZSTD_TRACKING_REPEAT'
        # One explicit transport only for this first observed tracker profile.
        Assert-ZstdRelationGate ($buffer[0] -eq 255 -and $buffer[1] -eq 254) '_ZSTD_TRACKING_BOM'
        $value=[Text.UnicodeEncoding]::new($false,$false,$true).GetString($buffer,2,$buffer.Length-2)
        Assert-ZstdRelationGate (!$value.Contains([char]0) -and !$value.Contains([char]0xfeff)) '_ZSTD_TRACKING_TEXT'
        $receipt=[ordered]@{bytes=$extent;sha256=$first;mark=$markBefore;content=$value}
    } finally {
        try { [Array]::Clear($buffer,0,$buffer.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
        finally {
            if ($null -ne $stream) {
                try { $stream.Dispose() }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
        }
    }
    Assert-ZstdRelationGate ((Mark (Ordinary $fixed $false)) -ceq $markBefore -and
        (ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parent) '_ZSTD_TRACKING_REPEAT'
    return $receipt
}

function Get-ZstdTrackingPathCode([string]$Path) {
    # Diagnostic-only linear mirror of the existing lexical Get-FullPath
    # predicates. Never normalize, open, hash or emit the tracked path.
    $mask=0;$componentOrdinal=-1
    $driveAbsolute=$Path -cmatch '\A[A-Za-z]:\\'
    $prefix=if ([string]::IsNullOrWhiteSpace($Path)) {'EMPTY'}
        elseif ($driveAbsolute) {'DRIVE_ABSOLUTE'}
        elseif ($Path -cmatch '\A[A-Za-z]:') {'DRIVE_RELATIVE'}
        elseif ($Path.StartsWith('\\',[StringComparison]::Ordinal)) {'UNC_OR_DEVICE'}
        elseif ($Path.StartsWith('\',[StringComparison]::Ordinal) -or
                $Path.StartsWith('/',[StringComparison]::Ordinal)) {'ROOTED'}
        else {'RELATIVE'}
    if ([string]::IsNullOrWhiteSpace($Path)) {$mask=$mask -bor 1}
    if ($Path.Length -gt 1024) {
        # The strict original rejects this extent before its lexical regex.
        # Only the constant prefix class and precharged length failure apply.
        $mask=$mask -bor 2
        return [ordered]@{mask=$mask;prefix=$prefix;component=$componentOrdinal}
    }
    $shape=$driveAbsolute
    if ($driveAbsolute) {
        $tail=$Path.Substring(3)
        $shape=!$tail.StartsWith('\',[StringComparison]::Ordinal) -and
            !$tail.Contains('\\',[StringComparison]::Ordinal) -and
            $tail -cnotmatch '[<>:"/|?*\x00-\x1f]'
        $components=$tail.Split([char]92)
        for ($component=0;$component -lt $components.Count;++$component) {
            if ($components[$component] -cmatch '[ .]\z') {
                $mask=$mask -bor 32
                if ($componentOrdinal -lt 0) {$componentOrdinal=$component}
            }
        }
    }
    if (!$shape) {$mask=$mask -bor 4}
    if ($Path.EndsWith(' ',[StringComparison]::Ordinal)) {$mask=$mask -bor 8}
    if ($Path -cmatch '(?:\A|\\)\.{1,2}(?:\\|\z)') {$mask=$mask -bor 16}
    return [ordered]@{mask=$mask;prefix=$prefix;component=$componentOrdinal}
}

function Get-ZstdExtendedObjectAlias([string]$Path,[int]$Kind,[int]$Member,[int]$RootOrdinal,
                                     [int]$AcceptedBefore,$Group,$Expected) {
    # The Win32 extended DOS prefix bypasses automatic parsing. Only a
    # lexical remainder already satisfying the original strict grammar and
    # exactly matching an independently fixed owned object for this CL.write
    # group is related to that existing canonical role. Never open, normalize
    # or derive a filesystem path from a logged value.
    $out=[ordered]@{namespace='ORDINARY';tailMask=-1;object=0;group=0;value=$null}
    if (!$Path.StartsWith('\\',[StringComparison]::Ordinal)) {return $out}
    $out.namespace='UNC_OTHER'
    if ($Path.StartsWith('\\.\',[StringComparison]::Ordinal)) {$out.namespace='DOS_DEVICE';return $out}
    if (!$Path.StartsWith('\\?\',[StringComparison]::Ordinal)) {return $out}
    $tail=$Path.Substring(4)
    if ($tail.StartsWith('UNC\',[StringComparison]::OrdinalIgnoreCase)) {$out.namespace='EXTENDED_UNC';return $out}
    if ($tail.StartsWith('Volume{',[StringComparison]::OrdinalIgnoreCase)) {$out.namespace='EXTENDED_VOLUME';return $out}
    if ($tail -cnotmatch '\A[A-Za-z]:\\') {$out.namespace='EXTENDED_OTHER';return $out}
    $out.namespace='EXTENDED_DOS'
    $code=Get-ZstdTrackingPathCode $tail
    $out.tailMask=$code.mask
    if ($code.mask -ne 0 -or $code.prefix -cne 'DRIVE_ABSOLUTE' -or
        $Kind -ne 1 -or $Member -lt 1 -or $Member -gt 16 -or $RootOrdinal -ne -1 -or
        $AcceptedBefore -lt 0 -or $AcceptedBefore -ge 40 -or $null -eq $Group -or $null -eq $Expected) {
        return $out
    }
    if ($Expected.objects -isnot [Collections.Generic.Dictionary[string,object]] -or
        $Expected.sources -isnot [Collections.Generic.Dictionary[string,object]] -or
        $Expected.objects.Count -ne 41 -or $Expected.sources.Count -ne 41 -or
        !$Expected.objects.ContainsKey($tail)) {return $out}
    $row=$Expected.objects[$tail]
    if ($row.language -cnotin @('C','CXX') -or
        $row.name -cnotmatch '\A[A-Za-z0-9_-]+\.obj\z' -or
        ![string]::Equals($tail,$row.object,[StringComparison]::OrdinalIgnoreCase)) {return $out}
    $out.object=1
    $groupMatchCount=0
    foreach ($rootPath in $Group.roots) {
        if ($Expected.sources.ContainsKey($rootPath) -and
            [string]::Equals($Expected.sources[$rootPath].object,$row.object,[StringComparison]::OrdinalIgnoreCase)) {
            ++$groupMatchCount
        }
    }
    if ($groupMatchCount -ne 1) {return $out}
    $out.group=1
    # Return the independently predeclared canonical object, not the logged
    # remainder. The original strict compile/root/output joins still apply.
    $out.value=$row.object
    return $out
}

function Write-ZstdTrackingPathHold([string]$Path,[int]$Kind,[int]$Member,[int]$Line,[int]$RootOrdinal,
                                   $Alias=$null,[int]$AcceptedBefore=-1) {
    # Only the six predeclared tracking kinds and already bounded indices
    # are eligible. Synthetic/default calls never relay a diagnostic.
    if ($Kind -ge 0 -and $Kind -lt 6 -and $Member -ge 1 -and $Member -le 16 -and
        $Line -ge 0 -and $Line -lt 131072 -and $RootOrdinal -ge -1 -and $RootOrdinal -lt 256) {
        $code=Get-ZstdTrackingPathCode $Path
        if ($code.mask -ge 0 -and $code.mask -le 63 -and $code.component -ge -1 -and
            $code.component -le 1021 -and $code.prefix -cin @(
                'EMPTY','DRIVE_ABSOLUTE','DRIVE_RELATIVE','UNC_OR_DEVICE','ROOTED','RELATIVE')) {
            Write-Information -InformationAction Continue -MessageData (
                'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_PATH HOLD kind={0} member={1} line={2} root_ordinal={3} prefix={4} mask={5} component={6} body_relay=0' -f
                $Kind,$Member,$Line,$RootOrdinal,$code.prefix,$code.mask,$code.component)
            if ($code.prefix -ceq 'UNC_OR_DEVICE') {
                if ($null -eq $Alias) {
                    $Alias=Get-ZstdExtendedObjectAlias $Path $Kind $Member $RootOrdinal $AcceptedBefore $null $null
                }
                if ($Alias.namespace -cin @('EXTENDED_DOS','EXTENDED_UNC','EXTENDED_VOLUME',
                        'EXTENDED_OTHER','DOS_DEVICE','UNC_OTHER') -and $Alias.tailMask -ge -1 -and
                    $Alias.tailMask -le 63 -and $Alias.object -in @(0,1) -and $Alias.group -in @(0,1) -and
                    $AcceptedBefore -ge -1 -and $AcceptedBefore -le 40) {
                    Write-Information -InformationAction Continue -MessageData (
                        'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_ALIAS HOLD namespace={0} tail_mask={1} expected_object={2} expected_group={3} accepted_before={4} body_relay=0' -f
                        $Alias.namespace,$Alias.tailMask,$Alias.object,$Alias.group,$AcceptedBefore)
                }
            }
        }
    }
}

function Convert-ZstdTrackingGroup([string]$Text,[int]$Kind=-1,[int]$Member=-1,$Expected=$null,
                                   [int[]]$AliasCount=$null) {
    # Microsoft read/write tlog grammar: caret roots, pipe-separated full
    # paths, one following path per row. This is intentionally narrower than
    # an arbitrary MSBuild log parser and never resolves or opens its paths.
    Assert-ZstdRelationGate ($Text.Length -le 4194303) '_ZSTD_TRACKING_LINES'
    $lines=$Text.Split([char]10)
    Assert-ZstdRelationGate ($lines.Count -ge 3 -and
        $lines.Count -le 131073 -and $lines[$lines.Count-1] -ceq '') '_ZSTD_TRACKING_LINES'
    $groups=[Collections.Generic.List[object]]::new()
    $current=$null
    $paths=0
    for ($i=0; $i -lt $lines.Count-1; ++$i) {
        $line=$lines[$i]
        Assert-ZstdRelationGate ($line.Length -ge 2 -and $line.Length -le 262144 -and
            $line.EndsWith([string][char]13,[StringComparison]::Ordinal)) '_ZSTD_TRACKING_LINE'
        $line=$line.Substring(0,$line.Length-1)
        Assert-ZstdRelationGate (!$line.Contains([char]13) -and !$line.Contains([char]0)) '_ZSTD_TRACKING_LINE'
        if ($line.StartsWith('^',[StringComparison]::Ordinal)) {
            if ($null -ne $current) {
                Assert-ZstdRelationGate ($current.rows.Count -gt 0) '_ZSTD_TRACKING_EMPTY_GROUP'
            }
            Assert-ZstdRelationGate ($groups.Count -lt 256) '_ZSTD_TRACKING_GROUP_CAP'
            $roots=$line.Substring(1).Split([char]124)
            Assert-ZstdRelationGate ($roots.Count -gt 0 -and $roots.Count -le 256 -and
                $roots.Count -le 131072-$paths) '_ZSTD_TRACKING_ROOT_CAP'
            $fixed=[Collections.Generic.List[string]]::new()
            $rootOrdinal=0
            foreach ($rootPath in $roots) {
                try { $fixed.Add((Get-FullPath $rootPath)) }
                catch {
                    try { Write-ZstdTrackingPathHold $rootPath $Kind $Member $i $rootOrdinal }
                    finally { throw '_ZSTD_TRACKING_PATH' }
                }
                ++$rootOrdinal
            }
            $paths+=$roots.Count
            $current=[ordered]@{roots=$fixed.ToArray();rows=[Collections.Generic.List[string]]::new()}
            $groups.Add($current)
        } else {
            Assert-ZstdRelationGate ($null -ne $current -and $paths -lt 131072 -and
                $current.rows.Count -lt 16384) '_ZSTD_TRACKING_ROW_CAP'
            try { $current.rows.Add((Get-FullPath $line)) }
            catch {
                $accepted=$false;$alias=$null
                $acceptedBefore=if ($null -ne $AliasCount -and $AliasCount.Length -eq 1) {$AliasCount[0]} else {-1}
                try {
                    try {
                        $alias=Get-ZstdExtendedObjectAlias $line $Kind $Member -1 $acceptedBefore $current $Expected
                    } catch {
                        Write-Information -InformationAction Continue -MessageData (
                            'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_ALIAS_INTERNAL HOLD phase=CLASSIFY class=INTERNAL_EXCEPTION body_relay=0')
                        throw
                    }
                    if ($null -ne $alias.value -and $acceptedBefore -ge 0 -and $acceptedBefore -lt 40) {
                        $current.rows.Add($alias.value)
                        $AliasCount[0]=$acceptedBefore+1;$accepted=$true
                    }
                    if (!$accepted) {
                        Write-ZstdTrackingPathHold $line $Kind $Member $i -1 $alias $acceptedBefore
                    }
                } finally {
                    if (!$accepted) {throw '_ZSTD_TRACKING_PATH'}
                }
            }
            $paths++
        }
    }
    Assert-ZstdRelationGate ($groups.Count -gt 0 -and $null -ne $current -and
        $current.rows.Count -gt 0) '_ZSTD_TRACKING_EMPTY_GROUP'
    return ,$groups.ToArray()
}

function Convert-ZstdTrackingMemberGroup([string]$Text,[int]$Kind,[int]$Member,[string]$MemberRole,
                                         $ExpectedMap,[int[]]$AliasCount) {
    # Fixed production member handoff. A log filename cannot replace the
    # independently constructed expected map: PowerShell names ignore case.
    $names=@('CL.read','CL.write','rc.read','rc.write','link.read','link.write')
    Assert-ZstdRelationGate ($Kind -ge 0 -and $Kind -lt $names.Count -and $Member -ge 1 -and $Member -le 16 -and
        $MemberRole -ceq ($names[$Kind]+'.'+$Member+'.tlog')) '_ZSTD_TRACKING_MEMBER_JOIN'
    Assert-ZstdRelationGate ($ExpectedMap -is [Collections.Specialized.OrderedDictionary] -and
        $ExpectedMap.Contains('sources') -and $ExpectedMap.Contains('objects') -and
        $ExpectedMap.sources -is [Collections.Generic.Dictionary[string,object]] -and
        $ExpectedMap.objects -is [Collections.Generic.Dictionary[string,object]] -and
        $ExpectedMap.sources.Count -eq 41 -and $ExpectedMap.objects.Count -eq 41 -and
        $null -ne $AliasCount -and $AliasCount.Length -eq 1 -and
        $AliasCount[0] -ge 0 -and $AliasCount[0] -le 40) '_ZSTD_TRACKING_EXPECTED_MAP'
    $part=Convert-ZstdTrackingGroup $Text $Kind $Member $ExpectedMap $AliasCount
    return ,$part
}

function Get-ZstdTargetTracking([string]$Build,$Expected) {
    $root=Join-Path $Build 'libzstd_shared.dir\Release\libzstd_shared.tlog'
    $null=Get-ParentReceipt $root
    $before=Get-DirectoryMark $root
    $names=@('CL.read','CL.write','rc.read','rc.write','link.read','link.write')
    $groups=[ordered]@{}
    $pins=[Collections.Generic.List[object]]::new()
    $total=0L
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    # Enumerate only the fixed owned directory. Do not recurse or open any
    # path from a log. The bounded roster permits separately numbered logs.
    $enumerator=[IO.Directory]::EnumerateFileSystemEntries($root).GetEnumerator()
    $files=[Collections.Generic.List[string]]::new()
    try {
        while ($enumerator.MoveNext()) {
            Assert-ZstdRelationGate ($files.Count -lt 128) '_ZSTD_TRACKING_ROSTER_CAP'
            $leaf=[IO.Path]::GetFileName([string]$enumerator.Current)
            Assert-ZstdRelationGate ($leaf -cmatch '\A[A-Za-z0-9._-]{1,128}\z' -and $seen.Add($leaf)) '_ZSTD_TRACKING_ROSTER'
            $files.Add($leaf)
        }
    } finally {
        try { $enumerator.Dispose() }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
    $kindOrdinal=-1;[int[]]$aliasCount=@(0)
    foreach ($name in $names) {
        ++$kindOrdinal
        $aggregate=[Collections.Generic.List[object]]::new()
        $regex='\A'+[regex]::Escape($name)+'\.([1-9][0-9]?)\.tlog\z'
        $members=@($files | Where-Object { $_ -match $regex })
        $related=@($files | Where-Object { $_.StartsWith($name+'.',[StringComparison]::OrdinalIgnoreCase) -and
            $_.EndsWith('.tlog',[StringComparison]::OrdinalIgnoreCase) })
        Assert-ZstdRelationGate ($members.Count -gt 0 -and $members.Count -le 16 -and
            $related.Count -eq $members.Count) '_ZSTD_TRACKING_KIND'
        for ($number=1; $number -le $members.Count; ++$number) {
            $expectedMember=$name+'.'+$number+'.tlog'
            $member=@($members | Where-Object { $_ -ieq $expectedMember })
            Assert-ZstdRelationGate ($member.Count -eq 1 -and $total -lt 33554432L) '_ZSTD_TRACKING_NUMBER'
            $role=Read-ZstdTrackingText (Join-Path $root $member[0]) ([Math]::Min(8388608L,33554432L-$total))
            $total+=$role.bytes
            $part=Convert-ZstdTrackingMemberGroup $role.content $kindOrdinal $number $expectedMember $Expected $aliasCount
            Assert-ZstdRelationGate ($aggregate.Count+$part.Count -le 256) '_ZSTD_TRACKING_GROUP_CAP'
            foreach ($group in $part) { $aggregate.Add($group) }
            $pins.Add([ordered]@{role=$expectedMember;bytes=$role.bytes;sha256=$role.sha256;mark=$role.mark})
        }
        $groups[$name]=$aggregate.ToArray()
    }
    Assert-ZstdRelationGate ((Get-DirectoryMark $root) -ceq $before -and
        $pins.Count -ge 6 -and $pins.Count -le 96 -and $total -le 33554432L -and
        $aliasCount[0] -ge 0 -and $aliasCount[0] -le 40) '_ZSTD_TRACKING_REPEAT'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_ALIAS_OBSERVED extended_owned_object_rows={0} body_relay=0' -f $aliasCount[0])
    return [ordered]@{pins=$pins.ToArray();groups=$groups;bytes=$total;directoryMark=$before;
        extendedOwnedObjectRows=$aliasCount[0]}
}

function Get-ZstdExpectedObjectRow([string]$Repo,[string]$Build,$Context) {
    $sourceRoot=Join-Path $Build 'zstd-v1.5.7-source\zstd-1.5.7'
    $objectRoot=Join-Path $Build 'libzstd_shared.dir\Release'
    $rows=[Collections.Generic.List[object]]::new()
    $sources=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
    $objects=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($role in @($Context.model.source.compileRoles)+@($Context.model.source.resourceRole)) {
        $base=if ($role.language -ceq 'CXX') {$Repo} else {$sourceRoot}
        $source=Get-FullPath (Join-Path $base $role.path)
        Assert-ZstdRelationGate ($role.object -cmatch '\A[A-Za-z0-9_-]+\.(?:obj|res)\z' -and
            (($role.language -ceq 'RC') -eq $role.object.EndsWith('.res',[StringComparison]::Ordinal)) -and
            $role.language -cin @('C','CXX','RC')) '_ZSTD_OBJECT_ROLE'
        $object=Get-FullPath (Join-Path $objectRoot $role.object)
        Assert-ZstdRelationGate (!$sources.ContainsKey($source) -and !$objects.ContainsKey($object)) '_ZSTD_OBJECT_ROLE'
        $row=[ordered]@{language=$role.language;source=$source;object=$object;name=$role.object;role=$role.path}
        $sources.Add($source,$row);$objects.Add($object,$row);$rows.Add($row)
    }
    Assert-ZstdRelationGate ($rows.Count -eq 41 -and $sources.Count -eq 41 -and $objects.Count -eq 41) '_ZSTD_OBJECT_COUNT'
    return [ordered]@{rows=$rows.ToArray();sources=$sources;objects=$objects;sourceRoot=$sourceRoot;objectRoot=$objectRoot;buildRoot=(Get-FullPath $Build)}
}

function Get-ZstdTargetProject([string]$Build,$Expected) {
    $path=Join-Path $Build 'libzstd_shared.vcxproj'
    $null=Get-ParentReceipt $path
    $held=Read-ZstdFixedRole $path 8388608 $true
    $settings=[Xml.XmlReaderSettings]::new()
    $settings.DtdProcessing=[Xml.DtdProcessing]::Prohibit
    $settings.XmlResolver=$null; $settings.MaxCharactersInDocument=8388608
    $text=$held.text
    if ($text.StartsWith([string][char]0xfeff,[StringComparison]::Ordinal)) { $text=$text.Substring(1) }
    Assert-ZstdRelationGate (!$text.Contains([char]0xfeff)) '_ZSTD_PROJECT_TEXT'
    $readerText=$null;$readerXml=$null
    try {
        $readerText=[IO.StringReader]::new($text)
        $readerXml=[Xml.XmlReader]::Create($readerText,$settings)
        $xml=[Xml.XmlDocument]::new();$xml.XmlResolver=$null;$xml.Load($readerXml)
        $ns=[Xml.XmlNamespaceManager]::new($xml.NameTable)
        $ns.AddNamespace('m','http://schemas.microsoft.com/developer/msbuild/2003')
        Assert-ZstdRelationGate ($xml.DocumentElement.LocalName -ceq 'Project' -and
            $xml.DocumentElement.NamespaceURI -ceq 'http://schemas.microsoft.com/developer/msbuild/2003' -and
            $xml.SelectNodes("//*[local-name()='PackageReference']").Count -eq 0) '_ZSTD_PROJECT_XML'
        $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        $entries=$xml.SelectNodes('/m:Project/m:ItemGroup/m:ClCompile | /m:Project/m:ItemGroup/m:ResourceCompile',$ns)
        Assert-ZstdRelationGate ($entries.Count -eq 41) '_ZSTD_PROJECT_ROLE_COUNT'
        foreach ($node in $entries) {
            $include=$node.GetAttribute('Include')
            $source=Get-FullPath $include
            Assert-ZstdRelationGate ($node.Attributes.Count -eq 1 -and $node.HasAttribute('Include') -and
                !$node.ParentNode.HasAttribute('Condition') -and
                $node.SelectNodes('m:ExcludedFromBuild',$ns).Count -eq 0 -and
                $Expected.sources.ContainsKey($source) -and $seen.Add($source)) '_ZSTD_PROJECT_ROLE'
            $row=$Expected.sources[$source]
            Assert-ZstdRelationGate (($node.LocalName -ceq 'ResourceCompile') -eq ($row.language -ceq 'RC')) '_ZSTD_PROJECT_LANGUAGE'
            $override=$node.SelectNodes('m:ObjectFileName | m:ResourceOutputFileName',$ns)
            if ($override.Count -ne 0) {
                Assert-ZstdRelationGate ($override.Count -eq 1 -and
                    $override[0].InnerText -ceq ('$(IntDir)'+$row.name)) '_ZSTD_PROJECT_OBJECT_NAME'
            }
        }
        $releaseCondition="'"+'$(Configuration)|$(Platform)'+"'=='Release|x64'"
        $intDirs=@($xml.SelectNodes('/m:Project/m:PropertyGroup/m:IntDir',$ns) |
            Where-Object { $_.GetAttribute('Condition') -ceq $releaseCondition })
        Assert-ZstdRelationGate ($intDirs.Count -eq 1) '_ZSTD_PROJECT_INTDIR'
        $intDir=$intDirs[0].InnerText
        Assert-ZstdRelationGate ($intDir -ceq 'libzstd_shared.dir\Release\' -or
            ($intDir -ceq ($Expected.objectRoot+'\'))) '_ZSTD_PROJECT_INTDIR'
        Assert-ZstdRelationGate ($seen.Count -eq 41 -and $seen.SetEquals($Expected.sources.Keys)) '_ZSTD_PROJECT_ROLE_COUNT'
        $result=[ordered]@{bytes=$held.bytes;sha256=$held.sha256;mark=$held.mark;sourceRoles=41;intDir='libzstd_shared.dir/Release'}
    } finally {
        try {
            if ($null -ne $readerXml) { $readerXml.Dispose() }
        } catch { $script:classicPhysicalCloseKnown=$false; throw }
        finally {
            try {
                if ($null -ne $readerText) { $readerText.Dispose() }
            } catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    }
    return $result
}

function Test-ZstdWithinPath([string]$Path,[string]$Root) {
    return $Path.StartsWith($Root+'\',[StringComparison]::OrdinalIgnoreCase)
}

function Test-ZstdCompileTracking($Groups,$Expected,[bool]$Resource,[bool]$Write,[string]$Repo,$Context) {
    $seenSources=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $seenObjects=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $knownSource=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $seenKnown=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $external=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($name in $Context.expected.Keys) { $null=$knownSource.Add((Get-FullPath (Join-Path $Expected.sourceRoot $name))) }
    foreach ($role in $Context.model.source.projectSourceLF) {
        if ($role.kind -cin @('DIRECT_COMPILE_CXX','PROJECT_HEADER')) {
            $null=$knownSource.Add((Get-FullPath (Join-Path $Repo $role.path)))
        }
    }
    foreach ($group in $Groups) {
        $required=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        foreach ($rootPath in $group.roots) {
            Assert-ZstdRelationGate ($Expected.sources.ContainsKey($rootPath) -and $seenSources.Add($rootPath)) '_ZSTD_TRACKING_COMPILE_ROOT'
            $row=$Expected.sources[$rootPath]
            Assert-ZstdRelationGate ((($row.language -ceq 'RC') -eq $Resource) -and $required.Add($row.object)) '_ZSTD_TRACKING_COMPILE_ROOT'
        }
        if ($Write) {
            $present=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
            foreach ($value in $group.rows) {
                if ($Expected.objects.ContainsKey($value)) {
                    Assert-ZstdRelationGate ($required.Contains($value) -and $present.Add($value) -and
                        $seenObjects.Add($value)) '_ZSTD_TRACKING_OBJECT'
                } else {
                    # Compiler may produce a program database. No unexpected
                    # object/resource or path outside the fixed target directory.
                    Assert-ZstdRelationGate (!$Resource -and (Test-ZstdWithinPath $value $Expected.objectRoot) -and
                        [IO.Path]::GetExtension($value) -iin @('.pdb','.idb')) '_ZSTD_TRACKING_COMPILE_OUTPUT'
                }
            }
            Assert-ZstdRelationGate ($present.SetEquals($required)) '_ZSTD_TRACKING_OBJECT'
        } else {
            foreach ($value in $group.rows) {
                if ($knownSource.Contains($value)) {
                    $null=$seenKnown.Add($value)
                } else {
                    Assert-ZstdRelationGate (!(Test-ZstdWithinPath $value $Expected.sourceRoot) -and
                        !(Test-ZstdWithinPath $value $Repo) -and
                        (!(Test-ZstdWithinPath $value $Expected.buildRoot) -or
                         [IO.Path]::GetExtension($value) -in @('.obj','.res','.pdb','.idb'))) '_ZSTD_TRACKING_UNKNOWN_LOCAL'
                    Assert-ZstdRelationGate ($external.Count -lt 8192 -or $external.Contains($value)) '_ZSTD_TRACKING_EXTERNAL_CAP'
                    $null=$external.Add($value)
                }
            }
        }
    }
    $want=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $Expected.rows) {
        if (($row.language -ceq 'RC') -eq $Resource) { $null=$want.Add($row.source) }
    }
    Assert-ZstdRelationGate ($seenSources.SetEquals($want) -and
        $seenSources.Count -eq $(if ($Resource) {1} else {40}) -and
        (!$Write -or $seenObjects.Count -eq $seenSources.Count)) '_ZSTD_TRACKING_COMPILE_COUNT'
    return [ordered]@{sourceRoots=$seenSources.Count;objectOutputs=$seenObjects.Count;
        knownDependencyPaths=$seenKnown.Count;externalDependencyPaths=$external.Count}
}

function Get-ZstdLinkInputCode([string]$Extension,[int]$ExternalCount,[bool]$AlreadyExternal,
                               [bool]$WithinBuild,[bool]$WithinSource,[bool]$WithinObject) {
    $label='OTHER'
    if ($Extension -ceq '') {$label='NOEXT'}
    else {
        $labels=@('LIB','EXP','DLL','PDB','MANIFEST','RSP','OBJ','RES','DEF','TXT','JSON',
            'EXE','ILK','TLOG','H','C','CPP','RC','XML','BIN')
        foreach ($candidate in $labels) {
            if ($Extension -ieq ('.'+$candidate)) {$label=$candidate;break}
        }
    }
    $mask=0
    if ($label -cnotin @('LIB','EXP','DLL','PDB','MANIFEST','RSP')) {$mask=$mask -bor 1}
    if ($ExternalCount -ge 8192 -and !$AlreadyExternal) {$mask=$mask -bor 2}
    $region=0
    if ($WithinBuild) {$region=$region -bor 1}
    if ($WithinSource) {$region=$region -bor 2}
    if ($WithinObject) {$region=$region -bor 4}
    return [ordered]@{extension=$label;mask=$mask;region=$region;objectLike=[int]($label -cin @('OBJ','RES'))}
}

function Get-ZstdLinkInputDetail([string]$Extension,[string]$Path) {
    # Diagnostic-only exact ASCII suffix and lexical stock-root labels.
    # Neither a root label nor a suffix establishes external input authority.
    $suffix='NONCANONICAL'
    if ($Extension -ceq '') {$suffix='NOEXT'}
    elseif ($Extension -cmatch '\A\.[A-Za-z0-9_+-]{1,16}\z') {$suffix=$Extension}
    $label='OTHER'
    $roots=@(
        ,@('MSVC_PINNED_VERSION','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025')
        ,@('VS_INSTANCE','C:\Program Files\Microsoft Visual Studio\18\Enterprise')
        ,@('SDK26100_BIN','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0')
        ,@('SDK26100_LIB','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0')
        ,@('SDK26100_INCLUDE','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0')
        ,@('WINDOWS_KIT','C:\Program Files (x86)\Windows Kits\10')
        ,@('SYSTEM32','C:\Windows\System32')
        ,@('WINDOWS','C:\Windows')
    )
    foreach ($entry in $roots) {
        if (Test-ZstdWithinPath $Path $entry[1]) {$label=$entry[0];break}
    }
    return [ordered]@{suffix=$suffix;stockRoot=$label}
}

function Assert-ZstdNlsGate([bool]$Condition) {
    Assert-ZstdRelationGate $Condition '_ZSTD_TRACKING_NLS_STOCK'
}

function Get-ZstdNlsDigest([IO.Stream]$Stream,[long]$Expected) {
    Assert-ZstdNlsGate ($Expected -gt 0 -and $Expected -le 8388608L -and $Stream.CanRead -and
        $Stream.CanSeek -and $Stream.Position -eq 0L)
    $buffer=[byte[]]::new(65536)
    $hash=$null
    $digest=$null
    try {
        try {
            $hash=[Security.Cryptography.IncrementalHash]::CreateHash(
                [Security.Cryptography.HashAlgorithmName]::SHA256)
        } catch { $script:classicPhysicalCloseKnown=$false; throw }
        $remaining=$Expected
        while ($remaining -gt 0L) {
            $want=[int][Math]::Min([long]$buffer.Length,$remaining)
            $count=$Stream.Read($buffer,0,$want)
            Assert-ZstdNlsGate ($count -gt 0 -and $count -le $want)
            $hash.AppendData($buffer,0,$count)
            $remaining-=[long]$count
        }
        Assert-ZstdNlsGate ($Stream.Position -eq $Expected -and $Stream.ReadByte() -eq -1)
        $digest=$hash.GetHashAndReset()
        Assert-ZstdNlsGate ($digest.Length -eq 32)
        $hex=[Convert]::ToHexString($digest).ToLowerInvariant()
    } finally {
        try {
            if ($null -ne $digest) {
                try { [Array]::Clear($digest,0,$digest.Length) }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
        } finally {
            try {
                try { [Array]::Clear($buffer,0,$buffer.Length) }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            } finally {
                if ($null -ne $hash) {
                    try { $hash.Dispose() }
                    catch { $script:classicPhysicalCloseKnown=$false; throw }
                }
            }
        }
    }
    Assert-ZstdNlsGate ($script:classicPhysicalCloseKnown -and $hex -cmatch '\A[0-9a-f]{64}\z')
    return $hex
}

function Test-ZstdNlsDigest {
    $fixture=[byte[]]::new(65537)
    for ($i=0; $i -lt $fixture.Length; ++$i) { $fixture[$i]=[byte](($i*17+3) -band 255) }
    $stream=$null
    $refused=0
    try {
        try { $stream=[IO.MemoryStream]::new($fixture,$false) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
        $first=Get-ZstdNlsDigest $stream 65537L
        $stream.Position=0
        $second=Get-ZstdNlsDigest $stream 65537L
        Assert-ZstdNlsGate ($first -ceq '5ea07e7659785552529c03843e59b785822a318d92800a44ed2aa1dc4df61400' -and
            $second -ceq $first -and $stream.Position -eq 65537L)
        foreach ($extent in @(65538L,65536L)) {
            $stream.Position=0
            $caught=$false
            try { $null=Get-ZstdNlsDigest $stream $extent }
            catch {
                Assert-ZstdNlsGate ($_.Exception.Message -ceq '_ZSTD_TRACKING_NLS_STOCK')
                $caught=$true
            }
            Assert-ZstdNlsGate ($caught -and $stream.Position -eq 65537L -and $stream.Length -eq 65537L)
            ++$refused
        }
    } finally {
        try {
            if ($null -ne $stream) {
                try { $stream.Dispose() }
                catch { $script:classicPhysicalCloseKnown=$false; throw }
            }
        } finally {
            try { [Array]::Clear($fixture,0,$fixture.Length) }
            catch { $script:classicPhysicalCloseKnown=$false; throw }
        }
    }
    Assert-ZstdNlsGate ($refused -eq 2 -and $script:classicPhysicalCloseKnown)
    return [ordered]@{positive=1;passes=2;refused=2;window=65536;exactBytes=65537;targetBody=$false}
}

function Get-ZstdNlsOwnerClass([string]$Sid) {
    if ($Sid -ceq 'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464') {
        return 'TRUSTED_INSTALLER'
    }
    if ($Sid -ceq 'S-1-5-18') {return 'LOCAL_SYSTEM'}
    return 'UNASSESSED'
}

function Test-ZstdNlsOwnerClass {
    Assert-ZstdNlsGate ((Get-ZstdNlsOwnerClass 'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464') -ceq
        'TRUSTED_INSTALLER' -and (Get-ZstdNlsOwnerClass 'S-1-5-18') -ceq 'LOCAL_SYSTEM')
    foreach ($sid in @('','S-1-5-32-544','S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478465')) {
        Assert-ZstdNlsGate ((Get-ZstdNlsOwnerClass $sid) -ceq 'UNASSESSED')
    }
    return [ordered]@{positive=2;refused=3;aclApi=$false}
}

function Get-ZstdNlsAclReceipt($Security) {
    Assert-ZstdNlsGate ($Security -is [Security.AccessControl.FileSecurity])
    $owner=$Security.GetOwner([Security.Principal.SecurityIdentifier])
    Assert-ZstdNlsGate ($owner -is [Security.Principal.SecurityIdentifier])
    $ownerClass=Get-ZstdNlsOwnerClass $owner.Value
    Assert-ZstdNlsGate ($ownerClass -cin @('TRUSTED_INSTALLER','LOCAL_SYSTEM'))
    $body=$Security.GetSecurityDescriptorBinaryForm()
    $digest=$null
    try {
        # Access/Owner/Group only, no SACL or effective-access assertion.
        Assert-ZstdNlsGate ($body.Length -ge 20 -and $body.Length -le 131072)
        $raw=[Security.AccessControl.RawSecurityDescriptor]::new($body,0)
        Assert-ZstdNlsGate ($raw.BinaryLength -eq $body.Length -and $null -ne $raw.Owner -and
            $raw.Owner.Value -ceq $owner.Value -and $null -ne $raw.Group -and
            $null -ne $raw.DiscretionaryAcl -and
            ($raw.ControlFlags -band [Security.AccessControl.ControlFlags]::DiscretionaryAclPresent) -ne 0 -and
            $raw.DiscretionaryAcl.Count -ge 1 -and $raw.DiscretionaryAcl.Count -le 512)
        $digest=[Security.Cryptography.SHA256]::HashData($body)
        Assert-ZstdNlsGate ($digest.Length -eq 32)
        $sha=[Convert]::ToHexString($digest).ToLowerInvariant()
        Assert-ZstdNlsGate ($sha -cmatch '\A[0-9a-f]{64}\z')
        return [ordered]@{ownerClass=$ownerClass;bytes=$body.Length;sha256=$sha;aceCount=$raw.DiscretionaryAcl.Count}
    } finally {
        try {
            if ($null -ne $digest) {
                try {[Array]::Clear($digest,0,$digest.Length)}
                catch {$script:classicPhysicalCloseKnown=$false;throw}
            }
        } finally {
            try {[Array]::Clear($body,0,$body.Length)}
            catch {$script:classicPhysicalCloseKnown=$false;throw}
        }
    }
}

function Get-ZstdNlsNamedReceipt {
    $fixed=Get-FullPath 'C:\Windows\Globalization\Sorting\sortdefault.nls'
    Assert-ZstdNlsGate (Test-StockPath $fixed 'C:\Windows\Globalization\Sorting\sortdefault.nls')
    $parents=Get-ParentReceipt $fixed
    $parentText=ConvertTo-Json -InputObject $parents -Compress
    Assert-ZstdNlsGate ($parents.Count -eq 4)
    $pre=Get-LiteralAttributeReceipt $fixed
    Assert-ZstdNlsGate ($pre.present -and (($pre.attributes -band 0x455e50) -eq 0))
    $item=Get-Item -LiteralPath $fixed -Force
    Assert-ZstdNlsGate ($item -is [IO.FileInfo] -and !$item.PSIsContainer -and
        (Test-StockPath $item.FullName $fixed) -and $item.Name -ieq 'sortdefault.nls' -and
        [uint32]$item.Attributes -eq $pre.attributes)
    $length=[long]$item.Length
    $created=$item.CreationTimeUtc.Ticks
    $modified=$item.LastWriteTimeUtc.Ticks
    Assert-ZstdNlsGate ($length -gt 0 -and $length -le 8388608L)
    $acl=Get-ZstdNlsAclReceipt ([IO.FileSystemAclExtensions]::GetAccessControl([IO.FileInfo]$item))
    Assert-ZstdNlsGate ((ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parentText)
    $post=Get-LiteralAttributeReceipt $fixed
    $again=Get-Item -LiteralPath $fixed -Force
    Assert-ZstdNlsGate ($post.present -and $post.attributes -eq $pre.attributes -and
        $again -is [IO.FileInfo] -and !$again.PSIsContainer -and (Test-StockPath $again.FullName $fixed) -and
        $again.Name -ieq 'sortdefault.nls' -and [long]$again.Length -eq $length -and
        [uint32]$again.Attributes -eq $pre.attributes -and $again.CreationTimeUtc.Ticks -eq $created -and
        $again.LastWriteTimeUtc.Ticks -eq $modified)
    Assert-ZstdNlsGate ((ConvertTo-Json -InputObject (Get-ZstdNlsAclReceipt (
        [IO.FileSystemAclExtensions]::GetAccessControl([IO.FileInfo]$again))) -Compress) -ceq
        (ConvertTo-Json -InputObject $acl -Compress) -and
        (ConvertTo-Json -InputObject (Get-ParentReceipt $fixed) -Compress) -ceq $parentText)
    return [ordered]@{bytes=$length;attributes=$pre.attributes;created=$created;modified=$modified;
        parentDepth=$parents.Count;parentText=$parentText;acl=$acl}
}

function Assert-ZstdNlsHeldRepeat([IO.FileStream]$Stream,$Expected,[string]$ExpectedText) {
    Assert-ZstdNlsGate ($Stream.Length -eq [long]$Expected.bytes -and
        (ConvertTo-Json -InputObject (Get-ZstdNlsAclReceipt (
            [IO.FileSystemAclExtensions]::GetAccessControl($Stream))) -Compress) -ceq
            (ConvertTo-Json -InputObject $Expected.acl -Compress) -and
        (ConvertTo-Json -InputObject (Get-ZstdNlsNamedReceipt) -Depth 5 -Compress) -ceq $ExpectedText)
}

function Test-ZstdNlsStockReceipt($Receipt) {
    # A closed typed observation shape. This validates only the independently
    # read fixed stock data role, never arbitrary external tracker strings.
    if ($Receipt -isnot [Collections.Specialized.OrderedDictionary] -or
        [string]::Join('|',[string[]]$Receipt.Keys) -cne
            'role|bytes|sha256|attrs|parentDepth|acl|heldBodyPasses|heldAclPasses|namedRepeat|knownClose|markSha256') {
        return $false
    }
    $acl=$Receipt.acl
    if ($acl -isnot [Collections.Specialized.OrderedDictionary] -or
        [string]::Join('|',[string[]]$acl.Keys) -cne 'ownerClass|bytes|sha256|aceCount') {return $false}
    return ($Receipt.role -is [string] -and $Receipt.role -ceq 'NLS_SORT_DEFAULT' -and
        $Receipt.bytes -is [long] -and $Receipt.bytes -eq 3385740L -and
        $Receipt.sha256 -is [string] -and $Receipt.sha256 -ceq
            '5710c47f5c5c745854e11fc06c8d349cd61d084f5a90937396e88ab762298b67' -and
        $Receipt.attrs -is [uint32] -and $Receipt.attrs -eq 32 -and
        $Receipt.parentDepth -is [int] -and $Receipt.parentDepth -eq 4 -and
        $acl.ownerClass -is [string] -and $acl.ownerClass -ceq 'TRUSTED_INSTALLER' -and
        $acl.bytes -is [int] -and $acl.bytes -eq 248 -and
        $acl.sha256 -is [string] -and $acl.sha256 -ceq
            'b643263616bb2e6cfd85743fbd21f78e4becc259896a0faa46a247477c80ace0' -and
        $acl.aceCount -is [int] -and $acl.aceCount -eq 6 -and
        $Receipt.heldBodyPasses -is [int] -and $Receipt.heldBodyPasses -eq 2 -and
        $Receipt.heldAclPasses -is [int] -and $Receipt.heldAclPasses -eq 3 -and
        $Receipt.namedRepeat -is [bool] -and $Receipt.namedRepeat -and
        $Receipt.knownClose -is [bool] -and $Receipt.knownClose -and
        $Receipt.markSha256 -is [string] -and $Receipt.markSha256 -cmatch '\A[0-9a-f]{64}\z')
}

function Get-ZstdNlsStockReceipt {
    # Exact same fixed role as the prior genuine stock observation. No input
    # path argument, no TLOG-derived path use, no stock load or semantic input
    # claim. Both body and ACL are repeated on this one directly held stream.
    Assert-ZstdNlsGate ($script:classicPhysicalCloseKnown -and
        $env:SystemRoot -ceq 'C:\Windows' -and $env:windir -ceq 'C:\Windows')
    $fixed='C:\Windows\Globalization\Sorting\sortdefault.nls'
    $named=Get-ZstdNlsNamedReceipt
    $namedText=ConvertTo-Json -InputObject $named -Depth 5 -Compress
    Assert-ZstdNlsGate ($named.bytes -eq 3385740L -and $named.attributes -eq 32 -and
        $named.parentDepth -eq 4 -and $named.acl.ownerClass -ceq 'TRUSTED_INSTALLER' -and
        $named.acl.bytes -eq 248 -and $named.acl.aceCount -eq 6 -and $named.acl.sha256 -ceq
            'b643263616bb2e6cfd85743fbd21f78e4becc259896a0faa46a247477c80ace0' -and
        (ConvertTo-Json -InputObject (Get-ZstdNlsNamedReceipt) -Depth 5 -Compress) -ceq $namedText)
    try { $held=[IO.File]::Open($fixed,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read) }
    catch { $script:classicPhysicalCloseKnown=$false;throw }
    try {
        Assert-ZstdNlsHeldRepeat $held $named $namedText
        $first=Get-ZstdNlsDigest $held ([long]$named.bytes)
        Assert-ZstdNlsGate ($first -ceq '5710c47f5c5c745854e11fc06c8d349cd61d084f5a90937396e88ab762298b67')
        Assert-ZstdNlsHeldRepeat $held $named $namedText
        $held.Position=0
        $second=Get-ZstdNlsDigest $held ([long]$named.bytes)
        Assert-ZstdNlsGate ($first -ceq $second)
        Assert-ZstdNlsHeldRepeat $held $named $namedText
    } finally {
        try {$held.Dispose()}
        catch {$script:classicPhysicalCloseKnown=$false;throw}
    }
    Assert-ZstdNlsGate ($script:classicPhysicalCloseKnown -and
        (ConvertTo-Json -InputObject (Get-ZstdNlsNamedReceipt) -Depth 5 -Compress) -ceq $namedText)
    $receipt=[ordered]@{role='NLS_SORT_DEFAULT';bytes=$named.bytes;sha256=$first;
        attrs=$named.attributes;parentDepth=$named.parentDepth;acl=$named.acl;
        heldBodyPasses=2;heldAclPasses=3;namedRepeat=$true;knownClose=$true;
        markSha256=(Get-ZstdEvidenceDigest $named)}
    Assert-ZstdNlsGate (Test-ZstdNlsStockReceipt $receipt)
    return $receipt
}

function Test-ZstdNlsPath([string]$Path) {
    # The tracker parser has independently applied its existing strict path
    # grammar. Compare this row only; never normalize or open its string.
    return [string]::Equals($Path,'C:\Windows\Globalization\Sorting\sortdefault.nls',
        [StringComparison]::OrdinalIgnoreCase)
}

function Test-ZstdLinkTracking($Groups,$Expected,[string]$Build,[bool]$Write,[bool]$Diagnostic=$false,$AmbientNls=$null) {
    # The tracking set is not a loader, static-library-member or symbol proof.
    # No path derived from these groups is opened. Object paths are matched
    # only against the independently fixed 40+1 roster.
    Assert-ZstdRelationGate ($Groups.Count -eq 1) '_ZSTD_TRACKING_LINK_GROUPS'
    Assert-ZstdRelationGate ($null -eq $AmbientNls -or (!$Write -and (Test-ZstdNlsStockReceipt $AmbientNls))) '_ZSTD_TRACKING_NLS_RECEIPT'
    $group=$Groups[0]
    $roots=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $known=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $external=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $dll=Get-FullPath (Join-Path $Build 'Release\libzstd.dll')
    $dllCount=0
    $ambientNlsCount=0
    foreach ($path in $group.roots) {
        Assert-ZstdRelationGate ($roots.Add($path)) '_ZSTD_TRACKING_LINK_DUPLICATE'
        if ($Expected.objects.ContainsKey($path)) { $null=$known.Add($path) }
        else {
            Assert-ZstdRelationGate ([IO.Path]::GetExtension($path) -ieq '.lib') '_ZSTD_TRACKING_LINK_ROOT'
            $null=$external.Add($path)
        }
    }
    $rowOrdinal=-1
    foreach ($path in $group.rows) {
        ++$rowOrdinal
        if ($Write) {
            if (Test-StockPath $path $dll) { ++$dllCount; continue }
            Assert-ZstdRelationGate ((Test-ZstdWithinPath $path $Build) -and
                [IO.Path]::GetExtension($path) -iin @('.lib','.exp','.pdb','.ilk','.manifest')) '_ZSTD_TRACKING_LINK_OUTPUT'
        } else {
            if ($Expected.objects.ContainsKey($path)) { $null=$known.Add($path) }
            elseif ($null -ne $AmbientNls -and (Test-ZstdNlsPath $path)) {
                Assert-ZstdRelationGate ($ambientNlsCount -eq 0) '_ZSTD_TRACKING_NLS_ROW'
                ++$ambientNlsCount
            } else {
                if ($Diagnostic -and !([IO.Path]::GetExtension($path) -in @('.lib','.exp','.dll','.pdb','.manifest','.rsp') -and
                    ($external.Count -lt 8192 -or $external.Contains($path)))) {
                    try {
                        $duplicate=$external.Contains($path)
                        $code=Get-ZstdLinkInputCode ([IO.Path]::GetExtension($path)) $external.Count $duplicate `
                            (Test-ZstdWithinPath $path $Build) (Test-ZstdWithinPath $path $Expected.sourceRoot) `
                            (Test-ZstdWithinPath $path $Expected.objectRoot)
                        $detail=Get-ZstdLinkInputDetail ([IO.Path]::GetExtension($path)) $path
                        if ($rowOrdinal -ge 0 -and $rowOrdinal -lt 16384 -and $external.Count -ge 0 -and
                            $external.Count -le 8192 -and $code.mask -ge 1 -and $code.mask -le 3 -and
                            $code.region -ge 0 -and $code.region -le 7 -and $code.objectLike -in @(0,1) -and
                            $code.extension -cin @('LIB','EXP','DLL','PDB','MANIFEST','RSP','OBJ','RES','DEF','TXT',
                                'JSON','EXE','ILK','TLOG','H','C','CPP','RC','XML','BIN','NOEXT','OTHER') -and
                            ($detail.suffix -cin @('NOEXT','NONCANONICAL') -or
                                $detail.suffix -cmatch '\A\.[A-Za-z0-9_+-]{1,16}\z') -and
                            $detail.stockRoot -cin @('MSVC_PINNED_VERSION','VS_INSTANCE','SDK26100_BIN',
                                'SDK26100_LIB','SDK26100_INCLUDE','WINDOWS_KIT','SYSTEM32','WINDOWS','OTHER')) {
                            Write-Information -InformationAction Continue -MessageData (
                                'FLITZ_STORE_CLASSIC_ZSTD_LINK_INPUT HOLD row={0} extension={1} mask={2} region={3} object_like={4} external_count={5} duplicate={6} suffix={7} stock_root={8} body_relay=0' -f
                                $rowOrdinal,$code.extension,$code.mask,$code.region,$code.objectLike,$external.Count,`
                                [int]$duplicate,$detail.suffix,$detail.stockRoot)
                        }
                    } catch {
                        Write-Information -InformationAction Continue -MessageData (
                            'FLITZ_STORE_CLASSIC_ZSTD_LINK_INPUT_INTERNAL HOLD phase=CLASSIFY class=INTERNAL_EXCEPTION body_relay=0')
                    } finally {
                        throw '_ZSTD_TRACKING_LINK_INPUT'
                    }
                }
                Assert-ZstdRelationGate ([IO.Path]::GetExtension($path) -in @('.lib','.exp','.dll','.pdb','.manifest','.rsp') -and
                    ($external.Count -lt 8192 -or $external.Contains($path))) '_ZSTD_TRACKING_LINK_INPUT'
                $null=$external.Add($path)
            }
        }
    }
    Assert-ZstdRelationGate ($known.Count -eq 41 -and $known.SetEquals($Expected.objects.Keys) -and
        (!$Write -or $dllCount -eq 1)) '_ZSTD_TRACKING_LINK_JOIN'
    Assert-ZstdRelationGate ($ambientNlsCount -eq $(if ($null -ne $AmbientNls) {1} else {0})) '_ZSTD_TRACKING_NLS_COUNT'
    return [ordered]@{objectResources=41;dllOutputs=$dllCount;externalDeclaredPaths=$external.Count;
        ambientNlsDataRows=$ambientNlsCount}
}

function Get-ZstdObjectReceipt($Expected) {
    $root=$Expected.objectRoot
    $null=Get-ParentReceipt $root
    $before=Get-DirectoryMark $root
    $seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $files=[Collections.Generic.List[object]]::new()
    $total=0L
    $iter=[IO.Directory]::EnumerateFileSystemEntries($root).GetEnumerator()
    $count=0
    try {
        while ($iter.MoveNext()) {
            Assert-ZstdRelationGate (++$count -le 256) '_ZSTD_OBJECT_ROSTER_CAP'
            $path=Get-FullPath ([string]$iter.Current)
            if ([IO.Path]::GetExtension($path) -in @('.obj','.res')) {
                Assert-ZstdRelationGate ($Expected.objects.ContainsKey($path) -and $seen.Add($path)) '_ZSTD_OBJECT_ROSTER'
                $null=Get-ParentReceipt $path
                $item=Ordinary $path $false
                $length=[long]$item.Length
                $cap=if ([IO.Path]::GetExtension($path) -ieq '.res') {2097152L} else {16777216L}
                Assert-ZstdRelationGate ($item -is [IO.FileInfo] -and $length -gt 0 -and
                    $length -le $cap -and $length -le 134217728L-$total) '_ZSTD_OBJECT_EXTENT'
                $total+=$length
                $files.Add([ordered]@{path=$path;name=$Expected.objects[$path].name;bytes=$length;mark=Mark $item})
            }
        }
    } finally {
        try { $iter.Dispose() }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
    Assert-ZstdRelationGate ($files.Count -eq 41 -and $seen.SetEquals($Expected.objects.Keys)) '_ZSTD_OBJECT_ROSTER'
    $pins=[Collections.Generic.List[object]]::new()
    foreach ($row in @($files | Sort-Object -Property name -CaseSensitive)) {
        $held=Read-ZstdFixedRole $row.path $row.bytes
        Assert-ZstdRelationGate ($held.bytes -eq $row.bytes -and $held.mark -ceq $row.mark) '_ZSTD_OBJECT_REPEAT'
        $pins.Add([ordered]@{role=$row.name;bytes=$held.bytes;sha256=$held.sha256;mark=$held.mark})
    }
    Assert-ZstdRelationGate ((Get-DirectoryMark $root) -ceq $before) '_ZSTD_OBJECT_REPEAT'
    return [ordered]@{roles=$pins.ToArray();bytes=$total;directoryMark=$before}
}

function Get-ZstdEvidenceDigest($Value) {
    $text=ConvertTo-Json -InputObject $Value -Depth 32 -Compress
    Assert-ZstdRelationGate ($text.Length -le 2097152) '_ZSTD_RECEIPT_CAP'
    $buffer=[Text.UTF8Encoding]::new($false,$true).GetBytes($text)
    try { return (Hex ([Security.Cryptography.SHA256]::HashData($buffer))) }
    finally {
        try { [Array]::Clear($buffer,0,$buffer.Length) }
        catch { $script:classicPhysicalCloseKnown=$false; throw }
    }
}

function Get-ZstdBuildTrackingReceipt([string]$Repo,[string]$Build,$Context,$Expected,
                                      $SourceBefore,$PatchedBefore,$ProjectBefore,$GraphCompile,$Binaries) {
    # Called only after the existing admitted configure/build/fixture receipts,
    # never by an independent build or for a user-owned source directory.
    $fresh=Get-ZstdExpectedSourceSet $Repo
    Assert-ZstdRelationGate ((Get-ZstdEvidenceDigest $fresh.manifest) -ceq (Get-ZstdEvidenceDigest $Context.manifest) -and
        (Get-ZstdEvidenceDigest $fresh.evidenceRole) -ceq (Get-ZstdEvidenceDigest $Context.evidenceRole)) '_ZSTD_RELATION_REPEAT'
    $sourceAfter=Get-ZstdProjectSourceReceipt $Repo $fresh
    $patchedAfter=Get-ZstdPatchedSourceReceipt $Repo $Build $fresh $true
    $projectAfter=Get-ZstdTargetProject $Build $Expected
    Assert-ZstdRelationGate ((Get-ZstdEvidenceDigest $sourceAfter) -ceq (Get-ZstdEvidenceDigest $SourceBefore) -and
        (Get-ZstdEvidenceDigest $patchedAfter) -ceq (Get-ZstdEvidenceDigest $PatchedBefore) -and
        (Get-ZstdEvidenceDigest $projectAfter) -ceq (Get-ZstdEvidenceDigest $ProjectBefore) -and
        $GraphCompile.counts.C -eq 37 -and $GraphCompile.counts.CXX -eq 3 -and
        $GraphCompile.counts.RC -eq 1 -and $GraphCompile.roles.Count -eq 41) '_ZSTD_SOURCE_POSTLINK_REPEAT'
    $tracking=Get-ZstdTargetTracking $Build $Expected
    $compileRead=Test-ZstdCompileTracking $tracking.groups['CL.read'] $Expected $false $false $Repo $fresh
    $compileWrite=Test-ZstdCompileTracking $tracking.groups['CL.write'] $Expected $false $true $Repo $fresh
    $resourceRead=Test-ZstdCompileTracking $tracking.groups['rc.read'] $Expected $true $false $Repo $fresh
    $resourceWrite=Test-ZstdCompileTracking $tracking.groups['rc.write'] $Expected $true $true $Repo $fresh
    # Independently re-observe the same fixed stock role after the existing
    # build and before any tracker row can obtain an ambient data relation.
    Assert-ZstdRelationGate (Test-ZstdNlsStockReceipt $Context.ambientNlsBefore) '_ZSTD_TRACKING_NLS_RECEIPT'
    $ambientNlsAfter=Get-ZstdNlsStockReceipt
    Assert-ZstdRelationGate ((Get-ZstdEvidenceDigest $ambientNlsAfter) -ceq
        (Get-ZstdEvidenceDigest $Context.ambientNlsBefore)) '_ZSTD_TRACKING_NLS_REPEAT'
    $linkRead=Test-ZstdLinkTracking $tracking.groups['link.read'] $Expected $Build $false $true $ambientNlsAfter
    $linkWrite=Test-ZstdLinkTracking $tracking.groups['link.write'] $Expected $Build $true
    $built=Get-ZstdObjectReceipt $Expected
    $dll=Read-ZstdFixedRole (Join-Path $Build 'Release\libzstd.dll') 33554432L
    Assert-ZstdRelationGate ($Binaries.Contains('libzstd.dll') -and
        $dll.bytes -eq $Binaries['libzstd.dll'].bytes -and $dll.sha256 -ceq $Binaries['libzstd.dll'].sha256 -and
        $dll.mark -ceq $Binaries['libzstd.dll'].mark -and $compileRead.sourceRoots -eq 40 -and
        $compileWrite.objectOutputs -eq 40 -and $resourceRead.sourceRoots -eq 1 -and
        $resourceWrite.objectOutputs -eq 1 -and $linkRead.objectResources -eq 41 -and
        $linkWrite.objectResources -eq 41 -and $linkWrite.dllOutputs -eq 1 -and
        $linkRead.ambientNlsDataRows -eq 1 -and $linkWrite.ambientNlsDataRows -eq 0 -and
        $built.roles.Count -eq 41) '_ZSTD_FINAL_BUILD_JOIN'
    return [ordered]@{
        manifest=[ordered]@{bytes=$fresh.manifest.bytes;sha256=$fresh.manifest.sha256;mark=$fresh.manifest.mark}
        evidence=[ordered]@{bytes=$fresh.evidenceRole.bytes;sha256=$fresh.evidenceRole.sha256;mark=$fresh.evidenceRole.mark}
        source=$sourceAfter;patched=$patchedAfter;project=$projectAfter;graph=$GraphCompile
        trackingPins=$tracking.pins;trackingBytes=$tracking.bytes;trackingDirectoryMark=$tracking.directoryMark
        extendedOwnedObjectRows=$tracking.extendedOwnedObjectRows
        compileRead=$compileRead;compileWrite=$compileWrite;resourceRead=$resourceRead;resourceWrite=$resourceWrite
        linkRead=$linkRead;linkWrite=$linkWrite;ambientNlsData=$ambientNlsAfter;
        ambientNlsRepeat=$true;ambientNlsSemanticLinkInput='UNASSESSED';objects=$built;dll=$dll
    }
}

function Get-ZstdStagedReceipt($Proof,$Observation,$Context) {
    $targets=[ordered]@{
        'licenses/license-notices.json'='resources/licenses/store-candidate-license-notices.json'
        'licenses/third_party/zstd/LICENSE'='third_party/zstd/LICENSE'
        'licenses/third_party/zstd/COMPONENT-NOTICES-1.txt'='third_party/zstd/COMPONENT-NOTICES-1.txt'
        'licenses/third_party/zstd/COMPONENT-NOTICES-2.txt'='third_party/zstd/COMPONENT-NOTICES-2.txt'
    }
    $held=[Collections.Generic.List[object]]::new()
    foreach ($path in $targets.Keys) {
        $prior=@($Proof.source.notices | Where-Object { $_.path -ceq $targets[$path] })
        $next=@($Observation.roles | Where-Object { $_.path -ceq $path })
        Assert-ZstdRelationGate ($prior.Count -eq 1 -and $next.Count -eq 1 -and
            $prior[0].bytes -eq $next[0].bytes -and $prior[0].sha256 -ceq $next[0].sha256) '_ZSTD_STAGED_NOTICE_JOIN'
        $held.Add([ordered]@{path=$path;bytes=$next[0].bytes;sha256=$next[0].sha256})
    }
    $runtime=@($Observation.roles | Where-Object { $_.path -ceq 'bin/libzstd.dll' })
    Assert-ZstdRelationGate ($Proof.extendedOwnedObjectRows -is [int] -and
        $Proof.extendedOwnedObjectRows -ge 0 -and $Proof.extendedOwnedObjectRows -le 40 -and
        $runtime.Count -eq 1 -and $runtime[0].bytes -eq $Proof.dll.bytes -and
        $runtime[0].sha256 -ceq $Proof.dll.sha256 -and $Proof.source.roles.Count -eq 63 -and
        $Proof.patched.pins.Count -eq 95 -and $Proof.patched.presence.Count -eq 9 -and
        $Proof.patched.presence.upstreamEvidence -eq 154 -and $Proof.patched.presence.retainedOriginal -eq 153 -and
        $Proof.patched.presence.removedOriginal -eq 1 -and $Proof.patched.presence.generatedRelations -eq 12 -and
        $Proof.patched.presence.retainedGenerated -eq 9 -and $Proof.patched.presence.removedGenerated -eq 3 -and
        $Proof.patched.presence.retainedTotal -eq 162 -and $Proof.patched.presence.removedTotal -eq 4 -and
        $Proof.patched.presence.accountedTotal -eq 166 -and $Context.notice.roles -eq 13 -and
        $Context.notice.sha256 -cmatch '\A[0-9a-f]{64}\z') '_ZSTD_STAGED_RUNTIME_JOIN'
    # All rows are fixed relative roles or counts/digests, never ambient
    # filesystem paths or content. The parent still owns final stage closes.
    return [ordered]@{
        state='OBSERVED_ZSTD_PATCHED_SOURCE_OBJECT_TRACKING_STAGED_DIGEST_RELATION'
        archiveBytes=$Proof.source.archive.bytes;archiveSha256=$Proof.source.archive.sha256
        manifestSha256=$Proof.manifest.sha256;evidenceSha256=$Proof.evidence.sha256
        projectInputs=@($Proof.source.roles | ForEach-Object {[ordered]@{
            path=$_.path;bytes=$_.bytes;sha256=$_.sha256}})
        postpatchSources=@($Proof.patched.pins | ForEach-Object {[ordered]@{
            path=$_.path;bytes=$_.bytes;sha256=$_.sha256}})
        noticeOccurrences=$Proof.patched.presence
        graphCompile=$Proof.graph;projectSha256=$Proof.project.sha256
        tracking=@($Proof.trackingPins | ForEach-Object {[ordered]@{
            role=$_.role;bytes=$_.bytes;sha256=$_.sha256}})
        declaredReads=[ordered]@{compiler=$Proof.compileRead;resource=$Proof.resourceRead;linker=$Proof.linkRead}
        declaredWrites=[ordered]@{compiler=$Proof.compileWrite;resource=$Proof.resourceWrite;linker=$Proof.linkWrite;
            extendedOwnedObjectRows=$Proof.extendedOwnedObjectRows}
        objects=@($Proof.objects.roles | ForEach-Object {[ordered]@{
            role=$_.role;bytes=$_.bytes;sha256=$_.sha256}})
        objectBytes=$Proof.objects.bytes
        dll=[ordered]@{bytes=$runtime[0].bytes;sha256=$runtime[0].sha256}
        stagedNotices=$held.ToArray();noticeHeaderSha256=$Context.notice.sha256
        fullHeldReceiptSha256=(Get-ZstdEvidenceDigest $Proof)
        continuousHostileIdentity='UNASSESSED';completeToolLoader='UNASSESSED'
        completeLinkerSymbols='UNASSESSED';sdkRuntimeRights='UNASSESSED';title='UNASSESSED'
        retail=$false;package=$false;sign=$false;submit=$false
    }
}

function Test-ZstdSyntheticRelation {
    # Fixed synthetic paths only, no named file/registry/process operation.
    # This fixture covers the parser and exact role joins, not native tracker
    # encoding/actual compiler behavior or filesystem lifetime.
    function Convert-ZstdSyntheticTracking($Groups) {
        $text=[Text.StringBuilder]::new()
        foreach ($group in $Groups) {
            $null=$text.Append('^').Append([string]::Join('|',[string[]]$group.roots)).Append([char]13).Append([char]10)
            foreach ($row in $group.rows) { $null=$text.Append($row).Append([char]13).Append([char]10) }
        }
        return $text.ToString()
    }
    # A nested invocation inherits its own function's parameter scope before
    # the fixture scope. Keep the expected reason distinct from $expected,
    # the outer object/source relation consumed by the test scriptblocks.
    [int[]]$pureRefusalCounter=@(0)
    $pureKnownCauses=@(
        '_ZSTD_GRAPH_DEFINE','_ZSTD_GRAPH_DLL','_ZSTD_GRAPH_GROUP','_ZSTD_GRAPH_ROLE',
        '_ZSTD_STAGED_NOTICE_JOIN','_ZSTD_STAGED_RUNTIME_JOIN',
        '_ZSTD_TRACKING_COMPILE_COUNT','_ZSTD_TRACKING_COMPILE_OUTPUT','_ZSTD_TRACKING_COMPILE_ROOT',
        '_ZSTD_TRACKING_EMPTY_GROUP','_ZSTD_TRACKING_LINE','_ZSTD_TRACKING_LINES',
        '_ZSTD_TRACKING_LINK_DUPLICATE','_ZSTD_TRACKING_LINK_GROUPS','_ZSTD_TRACKING_LINK_INPUT',
        '_ZSTD_TRACKING_LINK_JOIN','_ZSTD_TRACKING_LINK_OUTPUT','_ZSTD_TRACKING_LINK_ROOT',
        '_ZSTD_TRACKING_OBJECT','_ZSTD_TRACKING_PATH','_ZSTD_TRACKING_ROW_CAP','_ZSTD_TRACKING_UNKNOWN_LOCAL')
    function Assert-ZstdSyntheticRefusal([scriptblock]$Action,[string]$ExpectedCause) {
        $testOrdinal=$pureRefusalCounter[0]
        Assert-ZstdRelationGate ($testOrdinal -ge 0 -and $testOrdinal -lt 24 -and
            $ExpectedCause -cin $pureKnownCauses) '_ZSTD_PURE_ORDINAL'
        $pureRefusalCounter[0]=$testOrdinal+1
        $refused=$false
        try { $null=& $Action }
        catch {
            if ($_.Exception.Message -cne $ExpectedCause) {
                $actualCause=if ($_.Exception.Message -cin $pureKnownCauses) {$_.Exception.Message} else {'UNCLASSIFIED'}
                $actualClass=switch -CaseSensitive ($_.Exception.GetType().Name) {
                    'RuntimeException' {'RUNTIME';break}
                    'PropertyNotFoundException' {'PROPERTY';break}
                    'MethodInvocationException' {'METHOD';break}
                    'ArgumentException' {'ARGUMENT';break}
                    'InvalidOperationException' {'INVALID_OPERATION';break}
                    default {'OTHER'}
                }
                Write-Information -InformationAction Continue -MessageData (
                    'FLITZ_STORE_CLASSIC_ZSTD_PURE_REFUSAL HOLD ordinal={0} expected={1} actual={2} class={3}' -f
                    $testOrdinal,$ExpectedCause,$actualCause,$actualClass)
            }
            Assert-ZstdRelationGate ($_.Exception.Message -ceq $ExpectedCause) '_ZSTD_PURE_CAUSE'
            $refused=$true
        }
        if (!$refused) {
            Write-Information -InformationAction Continue -MessageData (
                'FLITZ_STORE_CLASSIC_ZSTD_PURE_REFUSAL HOLD ordinal={0} expected={1} actual=ACCEPTED class=NONE' -f
                $testOrdinal,$ExpectedCause)
        }
        Assert-ZstdRelationGate $refused '_ZSTD_PURE_ACCEPTED'
    }
    function Copy-ZstdSyntheticValue($Value) {
        $copy=ConvertFrom-Json -AsHashtable -NoEnumerate -Depth 32 -InputObject (ConvertTo-Json -InputObject $Value -Depth 32 -Compress)
        return ,$copy
    }
    $repo='C:\fixture\repo'
    $build='C:\fixture\build'
    $roles=[Collections.Generic.List[object]]::new()
    $upstream=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    $local=[Collections.Generic.List[object]]::new()
    for ($i=0; $i -lt 37; ++$i) {
        $name='unit'+$i.ToString('D2')
        $path='lib/common/'+$name+'.c'
        $roles.Add([ordered]@{path=$path;language='C';object=$name+'.obj'})
        $upstream.Add($path,$true)
    }
    for ($i=0; $i -lt 3; ++$i) {
        $name='local'+$i.ToString('D2')
        $path='cmake/'+$name+'.cpp'
        $roles.Add([ordered]@{path=$path;language='CXX';object=$name+'.obj'})
        $local.Add([ordered]@{path=$path;kind='DIRECT_COMPILE_CXX'})
    }
    $local.Add([ordered]@{path='cmake/local_header.h';kind='PROJECT_HEADER'})
    $upstream.Add('lib/common/synthetic_header.h',$true)
    $resource=[ordered]@{path='build/VS2010/libzstd-dll/libzstd-dll.rc';language='RC';object='libzstd-dll.res'}
    $upstream.Add($resource.path,$true)
    $defines=@('ZSTD_MULTITHREAD','ZSTD_DLL_EXPORT=1','ZSTD_DISABLE_ASM','ZSTD_HEAPMODE=0',
        'ZSTD_LEGACY_SUPPORT=5','XXH_NAMESPACE=ZSTD_','_CRT_SECURE_NO_WARNINGS')
    $model=[ordered]@{source=[ordered]@{compileRoles=$roles.ToArray();resourceRole=$resource;
        projectSourceLF=$local.ToArray();expectedDefinitions=$defines}}
    $context=[ordered]@{model=$model;expected=$upstream}
    $expected=Get-ZstdExpectedObjectRow $repo $build $context
    $readGroups=[Collections.Generic.List[object]]::new()
    $writeGroups=[Collections.Generic.List[object]]::new()
    $rcRead=$null;$rcWrite=$null
    $graphSources=[Collections.Generic.List[object]]::new()
    $graphIndexes=@(
        ,([Collections.Generic.List[int]]::new())
        ,([Collections.Generic.List[int]]::new())
        ,([Collections.Generic.List[int]]::new())
    )
    $objectRoots=[Collections.Generic.List[string]]::new()
    foreach ($row in $expected.rows) {
        $objectRoots.Add($row.object)
        $header=if ($row.language -ceq 'CXX') {Join-Path $repo 'cmake\local_header.h'}
            else {Join-Path $expected.sourceRoot 'lib\common\synthetic_header.h'}
        $read=[ordered]@{roots=@($row.source);rows=@($header,'C:\fixture\stock\stdio.h')}
        $write=[ordered]@{roots=@($row.source);rows=@($row.object.ToUpperInvariant())}
        $groupIndex=if ($row.language -ceq 'C') {0} elseif ($row.language -ceq 'CXX') {1} else {2}
        $graphIndexes[$groupIndex].Add($graphSources.Count)
        $graphSources.Add([ordered]@{path=$row.source;compileGroupIndex=$groupIndex})
        if ($row.language -ceq 'RC') { $rcRead=$read; $rcWrite=$write }
        else { $readGroups.Add($read); $writeGroups.Add($write) }
    }
    $graphGroups=[Collections.Generic.List[object]]::new()
    foreach ($i in 0,1,2) {
        $lang=@('C','CXX','RC')[$i]
        $flags=@($defines | ForEach-Object {[ordered]@{define=$_}})
        $graphGroups.Add([ordered]@{language=$lang;sourceIndexes=$graphIndexes[$i].ToArray();defines=$flags})
    }
    $target=[ordered]@{
        name='libzstd_shared';type='SHARED_LIBRARY';sources=$graphSources.ToArray()
        compileGroups=$graphGroups.ToArray();artifacts=@([ordered]@{path='Release/libzstd.dll'})
    }
    # Match the actual ConvertFrom-Json -AsHashtable File API node types.
    $target=Copy-ZstdSyntheticValue $target
    $graph=Get-ZstdGraphCompileReceipt $repo $build $context $target
    $readText=Convert-ZstdSyntheticTracking $readGroups.ToArray()
    $writeText=Convert-ZstdSyntheticTracking $writeGroups.ToArray()
    $parsedRead=Convert-ZstdTrackingGroup $readText
    $parsedWrite=Convert-ZstdTrackingGroup $writeText
    $parsedRcRead=Convert-ZstdTrackingGroup (Convert-ZstdSyntheticTracking @($rcRead))
    $parsedRcWrite=Convert-ZstdTrackingGroup (Convert-ZstdSyntheticTracking @($rcWrite))
    $dll=Join-Path $build 'Release\libzstd.dll'
    $linkInput=Convert-ZstdTrackingGroup (Convert-ZstdSyntheticTracking @([ordered]@{
        roots=$objectRoots.ToArray();rows=@('C:\fixture\stock\kernel32.lib')}))
    $linkOutput=Convert-ZstdTrackingGroup (Convert-ZstdSyntheticTracking @([ordered]@{
        roots=$objectRoots.ToArray();rows=@($dll,(Join-Path $build 'Release\libzstd.lib'))}))
    $resultRead=Test-ZstdCompileTracking $parsedRead $expected $false $false $repo $context
    $resultWrite=Test-ZstdCompileTracking $parsedWrite $expected $false $true $repo $context
    $resultRcRead=Test-ZstdCompileTracking $parsedRcRead $expected $true $false $repo $context
    $resultRcWrite=Test-ZstdCompileTracking $parsedRcWrite $expected $true $true $repo $context
    $linkRead=Test-ZstdLinkTracking $linkInput $expected $build $false
    $linkWrite=Test-ZstdLinkTracking $linkOutput $expected $build $true
    Assert-ZstdRelationGate ($graph.roles.Count -eq 41 -and $graph.counts.C -eq 37 -and
        $graph.counts.CXX -eq 3 -and $graph.counts.RC -eq 1 -and $parsedRead.Count -eq 40 -and
        $resultRead.sourceRoots -eq 40 -and $resultRead.knownDependencyPaths -eq 2 -and
        $resultRead.externalDependencyPaths -eq 1 -and $resultWrite.objectOutputs -eq 40 -and
        $resultRcRead.sourceRoots -eq 1 -and $resultRcWrite.objectOutputs -eq 1 -and
        $linkRead.objectResources -eq 41 -and $linkWrite.dllOutputs -eq 1) '_ZSTD_PURE_POSITIVE'
    # Separate fixed ambient data role controls, no named file or OS ACL call.
    $nlsOwnerPure=Test-ZstdNlsOwnerClass
    $nlsDigestPure=Test-ZstdNlsDigest
    Assert-ZstdRelationGate ($nlsOwnerPure.positive -eq 2 -and $nlsOwnerPure.refused -eq 3 -and
        !$nlsOwnerPure.aclApi -and $nlsDigestPure.positive -eq 1 -and $nlsDigestPure.refused -eq 2 -and
        !$nlsDigestPure.targetBody -and $script:classicPhysicalCloseKnown) '_ZSTD_TRACKING_NLS_PURE'
    $fixedNls='C:\Windows\Globalization\Sorting\sortdefault.nls'
    $nlsReceipt=[ordered]@{role='NLS_SORT_DEFAULT';bytes=3385740L;
        sha256='5710c47f5c5c745854e11fc06c8d349cd61d084f5a90937396e88ab762298b67';
        attrs=[uint32]32;parentDepth=4;
        acl=[ordered]@{ownerClass='TRUSTED_INSTALLER';bytes=248;aceCount=6;
            sha256='b643263616bb2e6cfd85743fbd21f78e4becc259896a0faa46a247477c80ace0'};
        heldBodyPasses=2;heldAclPasses=3;namedRepeat=$true;knownClose=$true;markSha256=('a'*64)}
    # Match the exact observed production key order.
    $nlsReceipt.acl=[ordered]@{ownerClass=$nlsReceipt.acl.ownerClass;bytes=$nlsReceipt.acl.bytes;
        sha256=$nlsReceipt.acl.sha256;aceCount=$nlsReceipt.acl.aceCount}
    Assert-ZstdRelationGate ((Test-ZstdNlsStockReceipt $nlsReceipt) -and (Test-ZstdNlsPath $fixedNls) -and
        !(Test-ZstdNlsPath ('\\?\'+$fixedNls))) '_ZSTD_TRACKING_NLS_PURE'
    $nlsGroup=Copy-ZstdSyntheticValue $linkInput
    $nlsGroup[0].rows=@($nlsGroup[0].rows)+@($fixedNls.ToUpperInvariant())
    $nlsObserved=Test-ZstdLinkTracking $nlsGroup $expected $build $false $false $nlsReceipt
    Assert-ZstdRelationGate ($nlsObserved.objectResources -eq 41 -and
        $nlsObserved.externalDeclaredPaths -eq 1 -and $nlsObserved.ambientNlsDataRows -eq 1) '_ZSTD_TRACKING_NLS_PURE'
    $nlsWrongReceipt=[ordered]@{}
    foreach ($key in $nlsReceipt.Keys) { $nlsWrongReceipt.Add($key,$nlsReceipt[$key]) }
    $nlsWrongReceipt.sha256='b'*64
    $nlsDuplicate=Copy-ZstdSyntheticValue $nlsGroup
    $nlsDuplicate[0].rows=@($nlsDuplicate[0].rows)+@($fixedNls)
    $nlsDifferent=Copy-ZstdSyntheticValue $linkInput
    $nlsDifferent[0].rows=@($nlsDifferent[0].rows)+@('C:\Windows\Globalization\Sorting\other.nls')
    $nlsExtra=Copy-ZstdSyntheticValue $nlsGroup
    $nlsExtra[0].rows=@($nlsExtra[0].rows)+@('C:\Windows\Globalization\Sorting\other.nls')
    $nlsRoot=Copy-ZstdSyntheticValue $nlsGroup
    $nlsRoot[0].roots=@($nlsRoot[0].roots)+@($fixedNls)
    $nlsCases=@(
        ,@({Test-ZstdLinkTracking $nlsGroup $expected $build $false},'_ZSTD_TRACKING_LINK_INPUT')
        ,@({Test-ZstdLinkTracking $nlsGroup $expected $build $false $false $nlsWrongReceipt},'_ZSTD_TRACKING_NLS_RECEIPT')
        ,@({Test-ZstdLinkTracking $nlsDuplicate $expected $build $false $false $nlsReceipt},'_ZSTD_TRACKING_NLS_ROW')
        ,@({Test-ZstdLinkTracking $nlsDifferent $expected $build $false $false $nlsReceipt},'_ZSTD_TRACKING_LINK_INPUT')
        ,@({Test-ZstdLinkTracking $nlsExtra $expected $build $false $false $nlsReceipt},'_ZSTD_TRACKING_LINK_INPUT')
        ,@({Test-ZstdLinkTracking $linkInput $expected $build $false $false $nlsReceipt},'_ZSTD_TRACKING_NLS_COUNT')
        ,@({Test-ZstdLinkTracking $linkOutput $expected $build $true $false $nlsReceipt},'_ZSTD_TRACKING_NLS_RECEIPT')
        ,@({Test-ZstdLinkTracking $nlsRoot $expected $build $false $false $nlsReceipt},'_ZSTD_TRACKING_LINK_ROOT')
    )
    $nlsRefused=0
    foreach ($case in $nlsCases) {
        $nlsCause=''
        try { $null=& $case[0] } catch {$nlsCause=$_.Exception.Message}
        Assert-ZstdRelationGate ($nlsCause -ceq $case[1]) '_ZSTD_TRACKING_NLS_PURE'
        ++$nlsRefused
    }
    Assert-ZstdRelationGate ($nlsRefused -eq 8) '_ZSTD_TRACKING_NLS_PURE'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_NLS_PURE owner_positive=2 owner_refused=3 digest_positive=1 digest_refused=2 row_positive=1 row_refused=8 target_io=0 body_relay=0 process=0')
    # Five parser refusals. Each independently leaves its other inputs intact.
    Assert-ZstdSyntheticRefusal {Convert-ZstdTrackingGroup ($readText.Replace([string][char]13,''))} '_ZSTD_TRACKING_LINE'
    Assert-ZstdSyntheticRefusal {Convert-ZstdTrackingGroup ($readText.Substring(0,$readText.Length-1))} '_ZSTD_TRACKING_LINES'
    Assert-ZstdSyntheticRefusal {Convert-ZstdTrackingGroup ('relative'+[char]13+[char]10+'relative'+[char]13+[char]10)} '_ZSTD_TRACKING_ROW_CAP'
    Assert-ZstdSyntheticRefusal {Convert-ZstdTrackingGroup ('^relative'+[char]13+[char]10+'relative'+[char]13+[char]10)} '_ZSTD_TRACKING_PATH'
    Assert-ZstdSyntheticRefusal {Convert-ZstdTrackingGroup ('^C:\fixture\a.c'+[char]13+[char]10+'^C:\fixture\b.c'+[char]13+[char]10+'C:\fixture\b.obj'+[char]13+[char]10)} '_ZSTD_TRACKING_EMPTY_GROUP'
    # Seven compile/RC relation refusals.
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking @($parsedWrite[0],$parsedWrite[0]) $expected $false $true $repo $context} '_ZSTD_TRACKING_COMPILE_ROOT'
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking @($parsedWrite[0]) $expected $false $true $repo $context} '_ZSTD_TRACKING_COMPILE_COUNT'
    $bad=Copy-ZstdSyntheticValue $parsedWrite
    $bad[0].rows=@((Join-Path $expected.objectRoot 'bad.obj'))
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking $bad $expected $false $true $repo $context} '_ZSTD_TRACKING_COMPILE_OUTPUT'
    $bad=Copy-ZstdSyntheticValue $parsedWrite
    $bad[0].rows=@($expected.rows[1].object)
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking $bad $expected $false $true $repo $context} '_ZSTD_TRACKING_OBJECT'
    $bad=Copy-ZstdSyntheticValue $parsedWrite
    $bad[0].rows=@((Join-Path $expected.objectRoot 'known-format.pdb'))
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking $bad $expected $false $true $repo $context} '_ZSTD_TRACKING_OBJECT'
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking $parsedRcWrite $expected $false $true $repo $context} '_ZSTD_TRACKING_COMPILE_ROOT'
    $bad=Copy-ZstdSyntheticValue $parsedRead
    $bad[0].rows=@((Join-Path $expected.sourceRoot 'lib\common\foreign.h'))
    Assert-ZstdSyntheticRefusal {Test-ZstdCompileTracking $bad $expected $false $false $repo $context} '_ZSTD_TRACKING_UNKNOWN_LOCAL'
    # Six linker declared-path refusals.
    $bad=Copy-ZstdSyntheticValue $linkOutput
    $bad[0].roots=@($bad[0].roots[0])
    Assert-ZstdSyntheticRefusal {Test-ZstdLinkTracking $bad $expected $build $true} '_ZSTD_TRACKING_LINK_JOIN'
    $bad=Copy-ZstdSyntheticValue $linkOutput
    $bad[0].roots=@($bad[0].roots)+@($bad[0].roots[0])
    Assert-ZstdSyntheticRefusal {Test-ZstdLinkTracking $bad $expected $build $true} '_ZSTD_TRACKING_LINK_DUPLICATE'
    $bad=Copy-ZstdSyntheticValue $linkOutput
    $bad[0].roots=@($bad[0].roots)+@((Join-Path $expected.objectRoot 'alien.obj'))
    Assert-ZstdSyntheticRefusal {Test-ZstdLinkTracking $bad $expected $build $true} '_ZSTD_TRACKING_LINK_ROOT'
    $bad=Copy-ZstdSyntheticValue $linkOutput
    $bad[0].rows=@((Join-Path $build 'Release\wrong.dll'))
    Assert-ZstdSyntheticRefusal {Test-ZstdLinkTracking $bad $expected $build $true} '_ZSTD_TRACKING_LINK_OUTPUT'
    Assert-ZstdSyntheticRefusal {Test-ZstdLinkTracking @($linkOutput[0],$linkOutput[0]) $expected $build $true} '_ZSTD_TRACKING_LINK_GROUPS'
    $bad=Copy-ZstdSyntheticValue $linkInput
    $bad[0].rows=@('C:\fixture\stock\unexpected.obj')
    Assert-ZstdSyntheticRefusal {Test-ZstdLinkTracking $bad $expected $build $false} '_ZSTD_TRACKING_LINK_INPUT'
    # Diagnostic mirror only; no tracked path is opened or admitted.
    $linkInputCases=@(
        ,@('.lib',0,$false,$false,$false,$false,'LIB',0,0,0)
        ,@('.EXP',8191,$false,$true,$false,$false,'EXP',0,1,0)
        ,@('.dll',0,$false,$true,$true,$false,'DLL',0,3,0)
        ,@('.pdb',8192,$true,$true,$false,$true,'PDB',0,5,0)
        ,@('.manifest',8191,$false,$true,$true,$true,'MANIFEST',0,7,0)
        ,@('.rsp',0,$false,$false,$false,$false,'RSP',0,0,0)
        ,@('.LIB',8192,$true,$true,$false,$false,'LIB',0,1,0)
        ,@('.obj',0,$false,$true,$false,$true,'OBJ',1,5,1)
        ,@('.res',8191,$true,$true,$false,$true,'RES',1,5,1)
        ,@('.def',0,$false,$true,$false,$false,'DEF',1,1,0)
        ,@('',0,$false,$false,$false,$false,'NOEXT',1,0,0)
        ,@('.unknown',0,$false,$false,$false,$false,'OTHER',1,0,0)
        ,@('.lib',8192,$false,$false,$false,$false,'LIB',2,0,0)
        ,@('.OBJ',8192,$false,$false,$false,$false,'OBJ',3,0,1)
    )
    $linkInputClear=0;$linkInputHeld=0
    foreach ($case in $linkInputCases) {
        $code=Get-ZstdLinkInputCode $case[0] $case[1] $case[2] $case[3] $case[4] $case[5]
        Assert-ZstdRelationGate ($code.extension -ceq $case[6] -and $code.mask -eq $case[7] -and
            $code.region -eq $case[8] -and $code.objectLike -eq $case[9]) '_ZSTD_TRACKING_LINK_INPUT_PURE'
        if ($code.mask -eq 0) {++$linkInputClear} else {++$linkInputHeld}
    }
    Assert-ZstdRelationGate ($linkInputClear -eq 7 -and $linkInputHeld -eq 7) '_ZSTD_TRACKING_LINK_INPUT_PURE'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_LINK_INPUT_DIAGNOSTIC_PURE clear=7 held=7 body_relay=0 process=0')
    # Exact suffix grammar and lexical root boundary, with no path IO.
    $detailCases=@(
        ,@('.natvis','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025\bin\fixture.natvis','.natvis','MSVC_PINNED_VERSION')
        ,@('.A+_-0','c:\program files\microsoft visual studio\18\enterprise\fixture.A+_-0','.A+_-0','VS_INSTANCE')
        ,@('.1234567890123456','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\fixture.bin','.1234567890123456','SDK26100_BIN')
        ,@('.LIB','C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\fixture.lib','.LIB','SDK26100_LIB')
        ,@('.h','C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\fixture.h','.h','SDK26100_INCLUDE')
        ,@('.foo','C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0x\fixture.foo','.foo','WINDOWS_KIT')
        ,@('.dll','C:\Windows\System32\fixture.dll','.dll','SYSTEM32')
        ,@('.dll','C:\Windows\System32x\fixture.dll','.dll','WINDOWS')
        ,@('.dll','C:\Windowsx\System32\fixture.dll','.dll','OTHER')
        ,@('','C:\fixture\empty','NOEXT','OTHER')
        ,@('.12345678901234567','C:\fixture\oversize','NONCANONICAL','OTHER')
        ,@('.x/y','C:\fixture\slash','NONCANONICAL','OTHER')
        ,@('.x\y','C:\fixture\backslash','NONCANONICAL','OTHER')
        ,@('.x y','C:\fixture\space','NONCANONICAL','OTHER')
        ,@('.x.y','C:\fixture\dot','NONCANONICAL','OTHER')
        ,@('.','C:\fixture\dot','NONCANONICAL','OTHER')
        ,@(('.'+[char]0x03b1),'C:\fixture\nonascii','NONCANONICAL','OTHER')
        ,@('.x','C:\Program Files\Microsoft Visual Studio\18\Enterprisex\fixture.x','.x','OTHER')
        ,@('.x','C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Tools\MSVC\14.52.37025x\fixture.x','.x','VS_INSTANCE')
        ,@('.x','C:\Program Files (x86)\Windows Kits\10x\fixture.x','.x','OTHER')
    )
    $suffixExact=0;$suffixHeld=0;$suffixEmpty=0
    foreach ($case in $detailCases) {
        $detail=Get-ZstdLinkInputDetail $case[0] $case[1]
        Assert-ZstdRelationGate ($detail.suffix -ceq $case[2] -and $detail.stockRoot -ceq $case[3]) '_ZSTD_TRACKING_LINK_INPUT_DETAIL_PURE'
        if ($detail.suffix -ceq 'NONCANONICAL') {++$suffixHeld}
        elseif ($detail.suffix -ceq 'NOEXT') {++$suffixEmpty}
        else {++$suffixExact}
    }
    Assert-ZstdRelationGate ($suffixExact -eq 12 -and $suffixHeld -eq 7 -and $suffixEmpty -eq 1) '_ZSTD_TRACKING_LINK_INPUT_DETAIL_PURE'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_LINK_INPUT_DETAIL_PURE exact=12 held=7 empty=1 lexical=1 body_relay=0 process=0')
    # Four File API compile relation refusals.
    $broken=Copy-ZstdSyntheticValue $target
    $broken.sources[1].path=$broken.sources[0].path
    Assert-ZstdSyntheticRefusal {Get-ZstdGraphCompileReceipt $repo $build $context $broken} '_ZSTD_GRAPH_ROLE'
    $broken=Copy-ZstdSyntheticValue $target
    $broken.sources[1].compileGroupIndex=1
    Assert-ZstdSyntheticRefusal {Get-ZstdGraphCompileReceipt $repo $build $context $broken} '_ZSTD_GRAPH_GROUP'
    $broken=Copy-ZstdSyntheticValue $target
    $broken.compileGroups[0].defines=@($broken.compileGroups[0].defines[1..6])
    Assert-ZstdSyntheticRefusal {Get-ZstdGraphCompileReceipt $repo $build $context $broken} '_ZSTD_GRAPH_DEFINE'
    $broken=Copy-ZstdSyntheticValue $target
    $broken.artifacts[0].path='Release\foreign.dll'
    Assert-ZstdSyntheticRefusal {Get-ZstdGraphCompileReceipt $repo $build $context $broken} '_ZSTD_GRAPH_DLL'
    # Synthetic parent receipt relation: no file/body ownership is implied.
    $strong='a'*64
    $noticeRows=@(
        ,@('resources/licenses/store-candidate-license-notices.json','licenses/license-notices.json')
        ,@('third_party/zstd/LICENSE','licenses/third_party/zstd/LICENSE')
        ,@('third_party/zstd/COMPONENT-NOTICES-1.txt','licenses/third_party/zstd/COMPONENT-NOTICES-1.txt')
        ,@('third_party/zstd/COMPONENT-NOTICES-2.txt','licenses/third_party/zstd/COMPONENT-NOTICES-2.txt')
    )
    $priorNotices=[Collections.Generic.List[object]]::new()
    $staged=[Collections.Generic.List[object]]::new()
    for ($i=0; $i -lt $noticeRows.Count; ++$i) {
        $priorNotices.Add([ordered]@{path=$noticeRows[$i][0];bytes=$i+1;sha256=$strong;mark='synthetic'})
        $staged.Add([ordered]@{path=$noticeRows[$i][1];bytes=$i+1;sha256=$strong})
    }
    $staged.Add([ordered]@{path='bin/libzstd.dll';bytes=41;sha256=$strong})
    $dataRows=@(0..94 | ForEach-Object {[ordered]@{path=('fixture/'+$_);bytes=1;sha256=$strong}})
    $objectPins=@($expected.rows | ForEach-Object {[ordered]@{role=$_.name;bytes=1;sha256=$strong}})
    $fake=[ordered]@{
        manifest=[ordered]@{sha256=$strong};evidence=[ordered]@{sha256=$strong}
        source=[ordered]@{archive=[ordered]@{bytes=1;sha256=$strong};roles=@($dataRows[0..62]);notices=$priorNotices.ToArray()}
        patched=[ordered]@{pins=$dataRows;presence=[ordered]@{upstreamEvidence=154;retainedOriginal=153;removedOriginal=1;
            generatedRelations=12;retainedGenerated=9;removedGenerated=3;retainedTotal=162;removedTotal=4;accountedTotal=166}}
        project=[ordered]@{sha256=$strong};graph=$graph
        trackingPins=@([ordered]@{role='CL.write.1.tlog';bytes=2;sha256=$strong})
        extendedOwnedObjectRows=0
        compileRead=$resultRead;compileWrite=$resultWrite;resourceRead=$resultRcRead;resourceWrite=$resultRcWrite
        linkRead=$linkRead;linkWrite=$linkWrite;objects=[ordered]@{roles=$objectPins;bytes=41}
        dll=[ordered]@{bytes=41;sha256=$strong}
    }
    $fakeContext=[ordered]@{notice=[ordered]@{roles=13;sha256=$strong}}
    $observation=[ordered]@{roles=$staged.ToArray()}
    $joined=Get-ZstdStagedReceipt $fake $observation $fakeContext
    Assert-ZstdRelationGate ($joined.declaredWrites.extendedOwnedObjectRows -eq 0 -and
        $joined.stagedNotices.Count -eq 4 -and $joined.dll.bytes -eq 41 -and
        !$joined.package -and !$joined.retail -and $joined.title -ceq 'UNASSESSED') '_ZSTD_PURE_STAGE'
    $bad=Copy-ZstdSyntheticValue $observation
    $bad.roles[0].sha256='b'*64
    Assert-ZstdSyntheticRefusal {Get-ZstdStagedReceipt $fake $bad $fakeContext} '_ZSTD_STAGED_NOTICE_JOIN'
    $bad=Copy-ZstdSyntheticValue $observation
    $bad.roles=@($bad.roles[0..3])
    Assert-ZstdSyntheticRefusal {Get-ZstdStagedReceipt $fake $bad $fakeContext} '_ZSTD_STAGED_RUNTIME_JOIN'
    Assert-ZstdRelationGate ($pureRefusalCounter[0] -eq 24) '_ZSTD_PURE_ORDINAL'
    # Separate exact transport controls; the earlier 24 graph/tracking
    # refusals and their ordinal counter remain unchanged.
    $rcLf="A`nB`n"
    $rcRaw="A`r`nB`r`n"
    $rcMixed="A`r`nB`n"
    $rcFixture=[ordered]@{lfCount=2;
        canonical=[ordered]@{bytes=4;sha256='daee1cd25194ae952d046ad9b9c81d3c07dc5332440b58d6d7461b248be56712'};
        raw=[ordered]@{bytes=6;sha256='7b359b528c3d0672038d49338e9988706350600ec5f6514ced57784d5bfa6bda'}}
    Assert-ZstdRelationGate ((Convert-ZstdFixedRcNoticeText $rcRaw $rcFixture) -ceq $rcLf) '_ZSTD_RC_PURE'
    $rcMixedFixture=[ordered]@{lfCount=1;canonical=$rcFixture.canonical;
        raw=[ordered]@{bytes=5;sha256='4251f6fcb362ff199d419e7f08a23653701a09b70b08c10d3d0ed4ed2dbd5b92'}}
    $rcWrongRaw=[ordered]@{lfCount=2;canonical=$rcFixture.canonical;
        raw=[ordered]@{bytes=6;sha256=('0'*64)}}
    $rcWrongCanonical=[ordered]@{lfCount=2;raw=$rcFixture.raw;
        canonical=[ordered]@{bytes=4;sha256=('0'*64)}}
    $rcRefused=0
    foreach ($case in @(
        ,@($rcLf,$rcFixture,'_ZSTD_RC_RAW')
        ,@($rcRaw,$rcWrongRaw,'_ZSTD_RC_RAW')
        ,@($rcMixed,$rcMixedFixture,'_ZSTD_RC_LINES')
        ,@($rcRaw,$rcWrongCanonical,'_ZSTD_RC_CANONICAL')
        ,@(($rcRaw+'x'),$rcFixture,'_ZSTD_RC_RAW')
    )) {
        $refused=$false
        try { $null=Convert-ZstdFixedRcNoticeText $case[0] $case[1] }
        catch {
            Assert-ZstdRelationGate ($_.Exception.Message -ceq $case[2]) '_ZSTD_RC_PURE'
            $refused=$true
        }
        Assert-ZstdRelationGate $refused '_ZSTD_RC_PURE'
        $rcRefused++
    }
    Assert-ZstdRelationGate ($rcRefused -eq 5) '_ZSTD_RC_PURE'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_RC_TRANSPORT_PURE positive=1 refused=5 raw_exact=1 notice_lf=1 generic_waiver=0 process=0')
    # Separate diagnostic controls; no production text or original seen-set mutation.
    $noticeTexts=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    $noticeSeen=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $noticeTexts.Add('fixed/role','before exact synthetic notice after')
    Assert-ZstdRelationGate ($noticeSeen.Add('fixed/role:prior')) '_ZSTD_NOTICE_PURE'
    $noticeCases=@(
        ,@('fixed/role','fixed/role:new','exact synthetic notice',0)
        ,@('absent/role','absent/role:prior','exact synthetic notice',1)
        ,@('fixed/role','fixed/role:prior','absent text',2)
        ,@('fixed/role','fixed/role:new','Exact synthetic notice',4)
    )
    foreach ($case in $noticeCases) {
        Assert-ZstdRelationGate ((Get-ZstdNoticePresenceCode $noticeTexts $noticeSeen $case[0] $case[1] $case[2]) -eq
            $case[3] -and $noticeSeen.Count -eq 1 -and $noticeSeen.Contains('fixed/role:prior') -and
            !$noticeSeen.Contains('fixed/role:new')) '_ZSTD_NOTICE_PURE'
    }
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_NOTICE_DIAGNOSTIC_PURE positive=1 held=3 nonmutating=1 process=0')
    # Separate four-role exact absence controls. This does not modify the
    # upstream notice fixture or the prior graph/RC/diagnostic controls.
    $removedPins=@(
        '9ecf90d6cd1f973dac2c12b8b5dc4bd1c40e9149344ff71831d3f59ee0da1491',
        '73bc1525fb149711444af35c49dbcb0cdd53f48057a675333af9765db6258352',
        '5c9eb992ea1a221367f06ed6efdb5006879d62874bd7f0f0c4ba74ce87703ce6',
        '75d4af1c44994f7c96ddfd534e59158f1db83ed8b5f1f7ce65ecc924bcc6d39e'
    )
    $removedCases=@('', '_ZSTD_REMOVED_SCOPE','_ZSTD_REMOVED_SCOPE','_ZSTD_REMOVED_PIN',
        '_ZSTD_REMOVED_PIN','_ZSTD_REMOVED_PRESENT')
    $removedPositive=0;$removedRefused=0
    for ($case=0;$case -lt $removedCases.Count;++$case) {
        $rTexts=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
        $rExpected=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
        $rRows=[Collections.Generic.List[object]]::new()
        for ($i=0;$i -lt 4;++$i) {
            $name='fixed/role'+$i
            $rTexts.Add($name,('retained role '+$i))
            $rExpected.Add($name,[ordered]@{bytes=15;sha256=$removedPins[$i]})
            $rRows.Add([ordered]@{path=$name;bytes=15;sha256=$removedPins[$i]})
        }
        switch ($case) {
            1 { $null=$rTexts.Remove('fixed/role0') }
            2 { $rRows[1].path='fixed/role0' }
            3 { $rTexts['fixed/role0']='Retained role 0' }
            4 { $rExpected['fixed/role0'].sha256=('0'*64) }
            5 {
                $rTexts['fixed/role0']='removed-only'
                $rExpected['fixed/role0'].bytes=12
                $rExpected['fixed/role0'].sha256='13505fa352bf35b0569060104a5e3e4cefddb99ae41b733fe75ecec756b15620'
                $rRows[0].bytes=12
                $rRows[0].sha256='13505fa352bf35b0569060104a5e3e4cefddb99ae41b733fe75ecec756b15620'
            }
        }
        $removedOutcome=''
        try { Test-ZstdRemovedNoticeAbsence $rRows.ToArray() $rTexts $rExpected 'removed-only' }
        catch { $removedOutcome=$_.Exception.Message }
        Assert-ZstdRelationGate ($removedOutcome -ceq $removedCases[$case]) '_ZSTD_REMOVED_PURE'
        if ($case -eq 0) { ++$removedPositive } else { ++$removedRefused }
    }
    Assert-ZstdRelationGate ($removedPositive -eq 1 -and $removedRefused -eq 5) '_ZSTD_REMOVED_PURE'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_REMOVED_NOTICE_PURE positive=1 refused=5 final_roles=4 exact_absence=1 process=0')
    # Separate diagnostic-only masks. Prior parser refusals are unchanged.
    $pathDiagnosticCases=@(
        ,@('C:\fixture\leaf','DRIVE_ABSOLUTE',0,-1)
        ,@('C:\fixture\','DRIVE_ABSOLUTE',0,-1)
        ,@('','EMPTY',5,-1)
        ,@(' ','EMPTY',13,-1)
        ,@(('C:\'+('a'*1022)),'DRIVE_ABSOLUTE',2,-1)
        ,@('C:relative','DRIVE_RELATIVE',4,-1)
        ,@('\\?\C:\fixture\leaf','UNC_OR_DEVICE',4,-1)
        ,@('\fixture\leaf','ROOTED',4,-1)
        ,@('relative','RELATIVE',4,-1)
        ,@('C:\fixture\leaf ','DRIVE_ABSOLUTE',40,1)
        ,@('C:\.\leaf','DRIVE_ABSOLUTE',48,0)
        ,@('C:\fixture\leaf.','DRIVE_ABSOLUTE',32,1)
        ,@('C:\fixture\\leaf','DRIVE_ABSOLUTE',4,-1)
        ,@('C:\fixture\leaf:stream','DRIVE_ABSOLUTE',4,-1)
    )
    $pathClear=0;$pathHeld=0
    foreach ($case in $pathDiagnosticCases) {
        $code=Get-ZstdTrackingPathCode $case[0]
        Assert-ZstdRelationGate ($code.prefix -ceq $case[1] -and $code.mask -eq $case[2] -and
            $code.component -eq $case[3]) '_ZSTD_TRACKING_PATH_PURE'
        if ($code.mask -eq 0) {++$pathClear} else {++$pathHeld}
    }
    Assert-ZstdRelationGate ($pathClear -eq 2 -and $pathHeld -eq 12) '_ZSTD_TRACKING_PATH_PURE'
    $badRoot='^relative'+[char]13+[char]10+'C:\fixture\leaf'+[char]13+[char]10
    $badRow='^C:\fixture\leaf'+[char]13+[char]10+'relative'+[char]13+[char]10
    foreach ($text in @($badRoot,$badRow)) {
        $strictCause=''
        try {$null=Convert-ZstdTrackingGroup $text}
        catch {$strictCause=$_.Exception.Message}
        Assert-ZstdRelationGate ($strictCause -ceq '_ZSTD_TRACKING_PATH') '_ZSTD_TRACKING_PATH_PURE'
    }
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_PATH_DIAGNOSTIC_PURE clear=2 held=12 strict=2 body_relay=0 process=0')
    # Exact same-group extended DOS object lexical relation, never path I/O.
    $first=$writeGroups[0];$firstObject=$expected.sources[$first.roots[0]].object
    $extended='\\?\'+$firstObject.ToUpperInvariant()
    [int[]]$counts=@(0)
    $expanded=Convert-ZstdTrackingGroup (Convert-ZstdSyntheticTracking @([ordered]@{
        roots=$first.roots;rows=@($extended)})) 1 1 $expected $counts
    Assert-ZstdRelationGate ($expanded.Count -eq 1 -and $expanded[0].rows.Count -eq 1 -and
        $expanded[0].rows[0] -ceq $firstObject -and $counts[0] -eq 1) '_ZSTD_TRACKING_ALIAS_PURE'
    # Exercise the production member handoff, not only the parser itself.
    $memberRole='CL.write.1.tlog'
    [int[]]$memberCounts=@(0)
    $memberWire=Convert-ZstdSyntheticTracking @([ordered]@{roots=$first.roots;rows=@($extended)})
    $joinedMember=Convert-ZstdTrackingMemberGroup $memberWire 1 1 $memberRole $expected $memberCounts
    Assert-ZstdRelationGate ($joinedMember.Count -eq 1 -and $joinedMember[0].rows.Count -eq 1 -and
        $joinedMember[0].rows[0] -ceq $firstObject -and $memberCounts[0] -eq 1) '_ZSTD_TRACKING_MEMBER_PURE'
    $memberCases=@(
        ,@($memberRole,$memberRole,'_ZSTD_TRACKING_EXPECTED_MAP')
        ,@($memberRole,([ordered]@{objects=$expected.objects}),'_ZSTD_TRACKING_EXPECTED_MAP')
        ,@('CL.read.1.tlog',$expected,'_ZSTD_TRACKING_MEMBER_JOIN')
    )
    foreach ($memberCase in $memberCases) {
        [int[]]$badCounts=@(0);$memberCause=''
        try {
            $null=Convert-ZstdTrackingMemberGroup $memberWire 1 1 $memberCase[0] $memberCase[1] $badCounts
        } catch { $memberCause=$_.Exception.Message }
        Assert-ZstdRelationGate ($memberCause -ceq $memberCase[2] -and $badCounts[0] -eq 0) '_ZSTD_TRACKING_MEMBER_PURE'
    }
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_MEMBER_PURE positive=1 refused=3 expected_map=1 process=0 body_relay=0')
    $aliasCases=@(
        ,@($extended,0,1,-1,0,$first,'EXTENDED_DOS',0,0,0)
        ,@($extended,1,1,0,0,$first,'EXTENDED_DOS',0,0,0)
        ,@($extended,1,1,-1,40,$first,'EXTENDED_DOS',0,0,0)
        ,@(('\\?\'+(Join-Path $expected.objectRoot 'bad.obj')),1,1,-1,0,$first,'EXTENDED_DOS',0,0,0)
        ,@(('\\?\'+$writeGroups[1].rows[0]),1,1,-1,0,$first,'EXTENDED_DOS',0,1,0)
        ,@(('\\.\'+$firstObject),1,1,-1,0,$first,'DOS_DEVICE',-1,0,0)
        ,@('\\?\UNC\server\share\leaf.obj',1,1,-1,0,$first,'EXTENDED_UNC',-1,0,0)
        ,@('\\?\Volume{00112233-4455-6677-8899-aabbccddeeff}\leaf.obj',1,1,-1,0,$first,'EXTENDED_VOLUME',-1,0,0)
        ,@('\\?\other\leaf.obj',1,1,-1,0,$first,'EXTENDED_OTHER',-1,0,0)
        ,@('\\server\share\leaf.obj',1,1,-1,0,$first,'UNC_OTHER',-1,0,0)
        ,@(('\\?\'+$expected.objectRoot+'\.\'+[IO.Path]::GetFileName($firstObject)),1,1,-1,0,$first,'EXTENDED_DOS',48,0,0)
        ,@(('\\?\'+$rcWrite.rows[0]),1,1,-1,0,$rcWrite,'EXTENDED_DOS',0,0,0)
    )
    foreach ($case in $aliasCases) {
        $alias=Get-ZstdExtendedObjectAlias $case[0] $case[1] $case[2] $case[3] $case[4] $case[5] $expected
        Assert-ZstdRelationGate ($null -eq $alias.value -and $alias.namespace -ceq $case[6] -and
            $alias.tailMask -eq $case[7] -and $alias.object -eq $case[8] -and $alias.group -eq $case[9]) '_ZSTD_TRACKING_ALIAS_PURE'
    }
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_STORE_CLASSIC_ZSTD_TRACKING_ALIAS_PURE positive=1 refused=12 closed_object_group=1 body_relay=0 process=0')
    return [ordered]@{graphPositive=1;trackingPositive=6;stagePositive=1;compileC=37;compileCXX=3;resource=1;
        compileResourceGroups=82;linkGroups=2;parserRefusals=5;compileRefusals=7;linkRefusals=6;graphRefusals=4;stageRefusals=2;
        targetIo=$false;process=$false;package=$false}
}
