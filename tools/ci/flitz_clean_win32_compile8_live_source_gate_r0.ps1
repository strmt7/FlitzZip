param([string]$Mode)
# Original fixed source gate. Live compile-only only after exact same-event neutral/source and genuine StageA pins.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
function Assert-Compile8GateCondition([bool]$good,[string]$why){if(!$good){throw $why}}
function Test-Compile8GateExact([string]$a,[string]$b){[String]::Equals($a,$b,[StringComparison]::Ordinal)}
function Get-Compile8GateDigest([byte[]]$b){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($b)).ToLowerInvariant()}
function Get-Compile8GatePath([string]$path){
    Assert-Compile8GateCondition ($path.Length-ge3 -and $path.Length-le240 -and
        $path-cmatch'\A[A-Za-z]:\\(?:[A-Za-z0-9._+() -]+\\)*[A-Za-z0-9._+() -]*\z') 'PATH'
    foreach($part in $path.Substring(3).Split('\')){
        if($part-ceq''){Assert-Compile8GateCondition ($path.Length-eq3) 'PATH';continue}
        Assert-Compile8GateCondition ($part.Length-le63 -and $part-cne'.' -and $part-cne'..' -and
            -not $part.StartsWith(' ') -and -not $part.EndsWith(' ') -and -not $part.EndsWith('.') -and
            $part.Split('.')[0].TrimEnd(' ')-inotmatch'\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\z') 'PATH'
    }
    Assert-Compile8GateCondition (Test-Compile8GateExact ([IO.Path]::GetFullPath($path)) $path) 'PATH'
    return $path
}
function Get-Compile8GateMark([string]$path,[bool]$dir){
    $item=Microsoft.PowerShell.Management\Get-Item -LiteralPath $path -Force -ErrorAction Stop
    Assert-Compile8GateCondition ($item.PSIsContainer-eq$dir -and (Test-Compile8GateExact $item.FullName $path) -and
        ([long]$item.Attributes-band0x455640L)-eq0L) 'MARK'
    $bytes=0L;$write=0L
    if(!$dir){
        $link=$item.PSObject.Properties['LinkType']
        Assert-Compile8GateCondition ($null-ne$link -and [string]::IsNullOrEmpty([string]$link.Value)) 'MARK'
        $bytes=[long]$item.Length;$write=[long]$item.LastWriteTimeUtc.Ticks
    }
    return [ordered]@{path=$path;dir=$dir;bytes=$bytes;write=$write;
        created=[long]$item.CreationTimeUtc.Ticks;attrs=[long]$item.Attributes}
}
function Test-Compile8GateMarkEquality($a,$b){
    return ((Test-Compile8GateExact $a.path $b.path)-and $a.dir-eq$b.dir -and $a.bytes-eq$b.bytes -and
        $a.write-eq$b.write -and $a.created-eq$b.created -and $a.attrs-eq$b.attrs)
}
function Get-Compile8GateChain([string]$path){
    $parent=Get-Compile8GatePath ([IO.Path]::GetDirectoryName($path))
    $root=$parent.Substring(0,3)
    $out=[Collections.Generic.List[object]]::new(17)
    $out.Add((Get-Compile8GateMark $root $true))
    if($parent.Length-gt3){
        $parts=$parent.Substring(3).Split('\')
        Assert-Compile8GateCondition ($parts.Count-le16) 'PATH'
        foreach($part in $parts){
            $root=[IO.Path]::Combine($root,$part)
            $out.Add((Get-Compile8GateMark $root $true))
        }
    }
    Assert-Compile8GateCondition (Test-Compile8GateExact $root $parent) 'PATH'
    return ,$out.ToArray()
}
function Confirm-Compile8GateMark($slot){
    foreach($row in $slot.parents){Assert-Compile8GateCondition (Test-Compile8GateMarkEquality $row (Get-Compile8GateMark $row.path $true)) 'MARK'}
    Assert-Compile8GateCondition (Test-Compile8GateMarkEquality $slot.mark (Get-Compile8GateMark $slot.path $false)) 'MARK'
}
function Read-Compile8GateBody($slot,[int]$expected){
    Assert-Compile8GateCondition ($slot.stream-is[IO.FileStream] -and $slot.stream.Length-eq$expected -and
        $expected-ge1 -and $expected-le262144) 'EXTENT'
    Confirm-Compile8GateMark $slot
    [byte[]]$b=[byte[]]::new($expected)
    $slot.stream.Position=0L;$slot.stream.ReadExactly($b,0,$b.Length)
    Assert-Compile8GateCondition ($slot.stream.ReadByte()-eq-1 -and $slot.stream.Position-eq$expected -and
        $slot.stream.Length-eq$expected) 'EOF'
    Confirm-Compile8GateMark $slot
    return ,$b
}
function Assert-Compile8GatePin([byte[]]$b,$expected){
    Assert-Compile8GateCondition ($b.Length-eq$expected[0] -and (Test-Compile8GateExact (Get-Compile8GateDigest $b) $expected[1])) 'PIN'
    [byte[]]$prefix=[Text.Encoding]::ASCII.GetBytes(
        'blob '+$b.Length.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0)
    [byte[]]$frame=[byte[]]::new($prefix.Length+$b.Length)
    try{
        [Array]::Copy($prefix,0,$frame,0,$prefix.Length)
        [Array]::Copy($b,0,$frame,$prefix.Length,$b.Length)
        Assert-Compile8GateCondition ((Test-Compile8GateExact ([Convert]::ToHexString(
            [Security.Cryptography.SHA1]::HashData($frame)).ToLowerInvariant()) $expected[2]) -and
            (Test-Compile8GateExact (Get-Compile8GateDigest $frame) $expected[3])) 'PIN'
    }finally{[Array]::Clear($prefix);[Array]::Clear($frame)}
}
function Assert-Compile8GateEntry([string]$mode){
    $fixed=[ordered]@{
        GITHUB_ACTIONS='true';GITHUB_REPOSITORY='strmt7/FlitzZip';GITHUB_REPOSITORY_OWNER='strmt7'
        GITHUB_ACTOR='strmt7';GITHUB_TRIGGERING_ACTOR='strmt7';GITHUB_EVENT_NAME='push'
        GITHUB_REF='refs/heads/main';GITHUB_REF_TYPE='branch';GITHUB_RUN_ATTEMPT='1'
        GITHUB_SERVER_URL='https://github.com';GITHUB_API_URL='https://api.github.com'
        GITHUB_WORKFLOW_REF='strmt7/FlitzZip/.github/workflows/clean-readonly-win32-compile8-actual.yml@refs/heads/main'
        RUNNER_ENVIRONMENT='github-hosted';RUNNER_OS='Windows';RUNNER_ARCH='X64'
        ImageOS='win25-vs2026';ImageVersion='20261213.340.1'
        FLITZ_ZIP_COMPILE8_LIVE_PUBLIC='true';FLITZ_ZIP_COMPILE8_LIVE_CREATED='false'
        FLITZ_ZIP_COMPILE8_LIVE_DELETED='false';FLITZ_ZIP_COMPILE8_LIVE_FORCED='false'
    }
    foreach($key in $fixed.Keys){
        Assert-Compile8GateCondition (Test-Compile8GateExact ([Environment]::GetEnvironmentVariable($key)) $fixed[$key]) 'ENTRY'
    }
    $sha=[ordered]@{}
    foreach($key in @('GITHUB_SHA','GITHUB_WORKFLOW_SHA','FLITZ_ZIP_COMPILE8_LIVE_AFTER',
                     'FLITZ_ZIP_COMPILE8_LIVE_BEFORE','FLITZ_ZIP_COMPILE8_LIVE_REQUIRED_PARENT')){
        $value=[Environment]::GetEnvironmentVariable($key)
        Assert-Compile8GateCondition ($value-cmatch'\A[0-9a-f]{40}\z' -and $value-cne('0'*40)) 'ENTRY'
        $sha.Add($key,$value)
    }
    Assert-Compile8GateCondition ((Test-Compile8GateExact $sha.GITHUB_SHA $sha.GITHUB_WORKFLOW_SHA)-and
        (Test-Compile8GateExact $sha.GITHUB_SHA $sha.FLITZ_ZIP_COMPILE8_LIVE_AFTER)-and
        (Test-Compile8GateExact $sha.FLITZ_ZIP_COMPILE8_LIVE_BEFORE $sha.FLITZ_ZIP_COMPILE8_LIVE_REQUIRED_PARENT)-and
        !(Test-Compile8GateExact $sha.GITHUB_SHA $sha.FLITZ_ZIP_COMPILE8_LIVE_BEFORE)) 'ENTRY'
    Assert-Compile8GateCondition ([string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable('GH_TOKEN')) -and
        [string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable('GITHUB_TOKEN')) -and
        [Environment]::OSVersion.Version.Build-eq26100 -and
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture-eq[Runtime.InteropServices.Architecture]::X64 -and
        (Test-Compile8GateExact $PSVersionTable.PSEdition 'Core')-and (Test-Compile8GateExact ($PSVersionTable.PSVersion.ToString()) '7.6.11')-and
        $ExecutionContext.SessionState.LanguageMode-eq'FullLanguage' -and
        (Test-Compile8GateExact $PSHOME 'C:\Program Files\PowerShell\7')) 'HOST'
    $success=[Environment]::GetEnvironmentVariable('FLITZ_ZIP_COMPILE8_LIVE_NEUTRAL_SUCCESS')
    $sourceSuccess=[Environment]::GetEnvironmentVariable('FLITZ_ZIP_COMPILE8_LIVE_SOURCE_SUCCESS')
    Assert-Compile8GateCondition (((Test-Compile8GateExact $mode 'neutral') -and (Test-Compile8GateExact $success 'not-applicable') -and
            (Test-Compile8GateExact $sourceSuccess 'not-applicable')) -or
        ((Test-Compile8GateExact $mode 'source') -and (Test-Compile8GateExact $success 'success') -and
            (Test-Compile8GateExact $sourceSuccess 'not-applicable')) -or
        ((Test-Compile8GateExact $mode 'live') -and (Test-Compile8GateExact $success 'success') -and
            (Test-Compile8GateExact $sourceSuccess 'success'))) 'ENTRY'
}
$neutralRole = @(
    [ordered]@{role='actor';path='tools\ci\flitz_clean_win32_compile8_neutral_r0.ps1';
        raw=@(40619,'c9f2731fbbb685df9d288e86409237ce90d045963872a0918a3334fcc5a8ea56','bb7b19be9621d5c19ca2fccf8ae3bd6930bad22b','ccc90572234f7fb6d952979726b95cef990ebf44a2bc1eef20ae2405c7daaf1c');
        lf=@(39803,'9778ee97f2ad1673d814aec5a769ba44c2ebede0a51c3cb5619f9b0bd27b9a73','0f1bb827b32c9aa7c7a15d4f450ea375589be59a','a88e333f18d4605915ad4562bc42b484576ae02dec42295a8f8cfaf6d27c078f')},
    [ordered]@{role='fixtures';path='tools\ci\flitz_clean_win32_compile8_fixtures_r0.json';
        raw=@(178564,'3763e32f5636b65d1bf292cc250d5444e302edc43b2237fe60f1dd8d224b9cfc','266019b59259dfa9b40a1a9219aa73bfedaa43f1','43a4ac649120bb3483b49fd717cad616c532ebe75ddd0377d00c6fba4283c694');
        lf=@(176396,'2f0bc44083a278a301d23d4d2b0e97250c2605e459f120500cb7ee139846e40b','d328df608035bca9e159125746657e3908178865','5368b319c1e89343507cd64c96c8409c8a9a79c48000e1455973ea615af84421')},
    [ordered]@{role='lifecycle';path='tools\ci\flitz_clean_win32_compile8_lifecycle_r0.json';
        raw=@(6988,'523b935030b48a64a7bb90f9c4d8d5c91303572a215af89c1d3be2fde0e22332','ea2ccea2597ea0db998f31fd09cc813f7c72f37a','12660478e5fb52a45856750bb7a76b130d6aa5c23f83952156f4adbeb0a23582');
        lf=@(6740,'5758a65abec19d1ec8fb8f8a8f130885e68f01f4dc7fee5bb5f294a2f738eb70','57e0e100acc6b3a698bb90eebbc27ee434013ffd','690bc2503d21189663f5a7867f65b5c1cae6a23ea10a061374935f57fc139af1')},
    [ordered]@{role='fixed';path='tools\ci\flitz_clean_win32_compile8_fixed_identity_r0d.json';
        raw=@(2653,'fce670a4b6633ddcce57be2011c3582702460eb7e426345e2ed0f7d4e5becfa9','5cc2cf6ca3129637274031335cc321980a44cc03','7455d3e53bc5df81f18f1974d5d315bc4f61f514bb348aab5ccd9a401a9618e1');
        lf=@(2570,'ead2c44b3439ccedd76c23f798761fe825207c8e869bba4a3c5e7e9dbc8d0774','04080c3c3d813aff6a69834dc292d38cd81e2a6c','0bf28bf99ce6e02ef111057b4ed5e40fd1450fd5b0b990ab89ae3da8461de744')}
)
$liveRole = @(
    [ordered]@{role='actor';path='tools\ci\flitz_clean_win32_compile8_neutral_r0.ps1';
        raw=@(40619,'c9f2731fbbb685df9d288e86409237ce90d045963872a0918a3334fcc5a8ea56','bb7b19be9621d5c19ca2fccf8ae3bd6930bad22b','ccc90572234f7fb6d952979726b95cef990ebf44a2bc1eef20ae2405c7daaf1c');
        lf=@(39803,'9778ee97f2ad1673d814aec5a769ba44c2ebede0a51c3cb5619f9b0bd27b9a73','0f1bb827b32c9aa7c7a15d4f450ea375589be59a','a88e333f18d4605915ad4562bc42b484576ae02dec42295a8f8cfaf6d27c078f')},
    [ordered]@{role='live';path='tools\ci\flitz_clean_win32_compile8_live_r0.ps1';
        raw=@(73000,'db0908e84f0fff96c7b263a30e922df914f13c35e7a7949db6ca649f5af9d36e','c01fcf8e0d0e223330e2f06e69baf4b6960c7393','a01167ee37bbee1109fdf5fd733c6f530848e3ef8bee33061e8e562686802e07');
        lf=@(71790,'e4166b8cf8e103d90c84ef26731a5d40d2ce171ecd391780655a0b94236d741c','c665ce01317b7efa741c5f85af173fc9ff8e616d','efcb02ec69f82e1b1e2e95fef593e4583262da69f3edc6694657dcbe3da66da8')},
    [ordered]@{role='manifest';path='tools\ci\flitz_clean_win32_compile8_live_manifest_r0.json';
        raw=@(58355,'d9fa7a0f8791f92c6b41f9ed94801f77aad5d7e9cd17b9f0604f9d243662f55d','29ed587a89d75aba9e486cf5cbfff2a8514e44dd','efae262574e052b6c8dc5cd799503dde080ae55c417f406a9a5d75c6b07123e7');
        lf=@(56981,'ee75e79bb476da336c059d81127820984d80d92baecab65357a2754531aeb7ce','695a15c1b533ff77c3fa6f0cbfbcc8eb193859c8','473c8bfa74c9af809274982c59150de6a9f386c47194a851a510cfbea19e3a63')}
)
$neutralProgramPin=@(40267,'c025deca89695558fd944e054552b5560d3305366af0c640533cd51f32385934','3553851f50b7499e9a55cf08a7b5d4dd5f100c4b','4bf8a3f793b0f0141f3417986a7894e21cc7ab9a2632e75ee603d6c3f0f554d0')
$liveProgramPin=@(111623,'0d3b564b971f000a04d18c79b899d7e9870ae84fd58727df3ef5c353ee091a78','42dd9044521ca13687ad94406347ee36a98a9ba7','4422f0173c51bd4dece31c7e5472becfebc87b224a1221ad9798b6b4712047ba')
$neutralName=@(
    'Assert-ZipCompile8Condition',
    'Test-ZipCompile8LexicalPath',
    'Test-ZipCompile8RawPropertyName',
    'Assert-ZipCompile8ExactKeySet',
    'Get-ZipCompile8String',
    'Test-ZipCompile8JsonLiteral',
    'Get-ZipCompile8DependencyClass',
    'Assert-ZipCompile8DependencyProfile',
    'Get-ZipCompile8DependencyScalarReceipt',
    'Read-ZipCompile8DependencyReceipt',
    'Get-ZipCompile8LE16',
    'Get-ZipCompile8LE32',
    'Get-ZipCompile8CoffHeader',
    'Get-ZipCompile8StockCharge',
    'Get-ZipCompile8EmptyStockUnion',
    'Assert-ZipCompile8LogicalStockName',
    'Add-ZipCompile8KnownFixedStock',
    'Invoke-ZipCompile8RoleChangeRefusal',
    'Invoke-ZipCompile8StockReservation',
    'Complete-ZipCompile8StockReservation',
    'Get-ZipCompile8InitialLifecycle',
    'Step-ZipCompile8Lifecycle',
    'Get-ZipCompile8FixtureBody',
    'Invoke-ZipCompile8DependencyKatSet',
    'Invoke-ZipCompile8CoffKatSet',
    'Get-ZipCompile8FixtureInt64',
    'Get-ZipCompile8FixtureMaximumInt64',
    'Invoke-ZipCompile8StockCapKat',
    'Invoke-ZipCompile8StockSequenceKat',
    'Invoke-ZipCompile8StockUnionKatSet',
    'Invoke-ZipCompile8LifecycleKatSet',
    'Invoke-ZipCompile8Neutral',
    'Invoke-ZipCompile8FixedIdentityKatSet'
)
$liveName=@(
    'Assert-ZipCompile8Condition',
    'Test-ZipCompile8LexicalPath',
    'Test-ZipCompile8RawPropertyName',
    'Assert-ZipCompile8ExactKeySet',
    'Get-ZipCompile8String',
    'Test-ZipCompile8JsonLiteral',
    'Get-ZipCompile8DependencyClass',
    'Assert-ZipCompile8DependencyProfile',
    'Get-ZipCompile8DependencyScalarReceipt',
    'Read-ZipCompile8DependencyReceipt',
    'Get-ZipCompile8LE16',
    'Get-ZipCompile8LE32',
    'Get-ZipCompile8CoffHeader',
    'Get-ZipCompile8StockCharge',
    'Get-ZipCompile8EmptyStockUnion',
    'Assert-ZipCompile8LogicalStockName',
    'Add-ZipCompile8KnownFixedStock',
    'Invoke-ZipCompile8RoleChangeRefusal',
    'Invoke-ZipCompile8StockReservation',
    'Complete-ZipCompile8StockReservation',
    'Get-ZipCompile8InitialLifecycle',
    'Step-ZipCompile8Lifecycle',
    'Get-ZipCompile8FixtureBody',
    'Invoke-ZipCompile8DependencyKatSet',
    'Invoke-ZipCompile8CoffKatSet',
    'Get-ZipCompile8FixtureInt64',
    'Get-ZipCompile8FixtureMaximumInt64',
    'Invoke-ZipCompile8StockCapKat',
    'Invoke-ZipCompile8StockSequenceKat',
    'Invoke-ZipCompile8StockUnionKatSet',
    'Invoke-ZipCompile8LifecycleKatSet',
    'Invoke-ZipCompile8Neutral',
    'Invoke-ZipCompile8FixedIdentityKatSet',
    'Need',
    'Exact',
    'Test-AbiRuntimeProfile',
    'Test-ExactMember',
    'Hex',
    'Test-StockPath',
    'Test-WriteMask',
    'Get-AbiExpectedPath',
    'Get-AbiStockRoster',
    'Get-AbiStockDirectoryRoster',
    'Get-SidClass',
    'Get-StockMark',
    'Test-EqualMark',
    'Get-StockChain',
    'Assert-StockChainRepeat',
    'Get-AbiHostedCapacity',
    'Assert-AbiStageATime',
    'Assert-Compile8Idle',
    'Get-Compile8LocalPath',
    'Get-Compile8LocalMark',
    'Test-Compile8LocalMarkEquality',
    'Get-Compile8LocalChain',
    'Confirm-Compile8LocalChain',
    'Assert-Compile8NtfsVolume',
    'Get-Compile8NamedRole',
    'Confirm-Compile8NamedMark',
    'Test-Compile8Pin',
    'Get-Compile8HeldPin',
    'Open-Compile8NamedRole',
    'Confirm-Compile8HeldRole',
    'Read-Compile8OutputBody',
    'Complete-Compile8OutputCapture',
    'Assert-Compile8Absent',
    'Initialize-Compile8PrivateRoot',
    'Assert-Compile8OutputRoster',
    'Get-Compile8ExactVector',
    'Assert-Compile8ChildTime',
    'Invoke-Compile8Direct',
    'Assert-Compile8Authority',
    'Get-Compile8ExpectedPin',
    'Test-Compile8StockManifest',
    'Assert-Compile8ProjectManifest',
    'Open-Compile8SourceAndStock',
    'Confirm-Compile8FixedInput',
    'Join-Compile8DynamicStock',
    'Read-Compile8Generated',
    'Complete-Compile8HeldRole'
)
$expected=@(
    ('ZIP_CLEAN_WIN32_COMPILE8_PURE R0 PASS deps=5/44 coff=3/7 union=5/8 lifecycle=12 events=79 attempts=24 ' +
     'terminalProbes=24 stock=NO compile=NO link=NO native=NO raw=NO'),
    ('ZIP_CLEAN_WIN32_COMPILE8_FIXED_IDENTITY R0d PASS controls=5 sticky=3 known=2 newComplete=6144 ' +
     'postUnknown=3 stock=NO compile=NO link=NO raw=NO')
)
$clock=[Diagnostics.Stopwatch]::StartNew()
$slots=[Collections.Generic.List[object]]::new(4)
$texts=[ordered]@{}
$unknown=$false;$childAttempt=$false;$childKnown=$false;$closed=0;$passes=0
[long]$bytesRead=0
$phase='AUTHORITY'
$modeLabel='UNADMITTED'
try{
    Assert-Compile8GateEntry $Mode
    $modeLabel=$Mode
    $isNeutral=Test-Compile8GateExact $Mode 'neutral'
    $roles=$liveRole;$names=$liveName;$programPin=$liveProgramPin
    $roleCount=3;$namedExpected=171974L
    if($isNeutral){
        $roles=$neutralRole;$names=$neutralName;$programPin=$neutralProgramPin
        $roleCount=4;$namedExpected=228824L
    }
    Assert-Compile8GateCondition ($roles.Count-eq$roleCount -and $names.Count-eq(33+47*[int](!$isNeutral))) 'SOURCE_ROSTER'
    [long]$planned=0
    foreach($r in $roles){
        Assert-Compile8GateCondition ($r.raw.Count-eq4 -and $r.lf.Count-eq4 -and $r.raw[0]-ge1 -and
            $r.raw[0]-le(262144L-$planned)) 'EXTENT'
        $planned+=$r.raw[0]
    }
    Assert-Compile8GateCondition ($planned-eq$namedExpected) 'SOURCE_ROSTER'
    $workspace=Get-Compile8GatePath ([Environment]::GetEnvironmentVariable('GITHUB_WORKSPACE'))
    Assert-Compile8GateCondition (Test-Compile8GateExact $workspace 'D:\a\FlitzZip\FlitzZip') 'PATH'
    $drive=[IO.DriveInfo]::new($workspace.Substring(0,3))
    Assert-Compile8GateCondition ($drive.IsReady -and $drive.DriveType-eq[IO.DriveType]::Fixed -and
        (Test-Compile8GateExact $drive.DriveFormat 'NTFS')) 'PATH'
    $phase='SOURCE_ACQUIRE'
    foreach($r in $roles){
        Assert-Compile8GateCondition ($clock.ElapsedMilliseconds-lt120000L -and $r.raw.Count-eq4 -and
            $r.lf.Count-eq4 -and $r.raw[0]-ge1 -and $r.raw[0]-le262144 -and
            $r.raw[0]-le(262144L-$bytesRead)) 'EXTENT'
        $path=Get-Compile8GatePath ([IO.Path]::Combine($workspace,$r.path))
        Assert-Compile8GateCondition ($path.StartsWith(($workspace+'\'),[StringComparison]::Ordinal)) 'PATH'
        $parents=Get-Compile8GateChain $path
        $mark=Get-Compile8GateMark $path $false
        Assert-Compile8GateCondition ($mark.bytes-eq$r.raw[0]) 'EXTENT'
        $slot=[ordered]@{role=$r.role;path=$path;mark=$mark;parents=$parents;
            stream=$null;raw=$null;first=$null;again=$null;rawPin=$r.raw;lfPin=$r.lf}
        $slots.Add($slot)
        Confirm-Compile8GateMark $slot
        $unknown=$true
        $slot.stream=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        Assert-Compile8GateCondition ($slot.stream-is[IO.FileStream] -and $slot.stream.CanRead -and
            !$slot.stream.CanWrite -and $slot.stream.CanSeek -and (Test-Compile8GateExact $slot.stream.Name $path)) 'OWNER'
        $slot.first=Read-Compile8GateBody $slot $r.raw[0];Assert-Compile8GatePin $slot.first $r.raw;$passes++
        $slot.again=Read-Compile8GateBody $slot $r.raw[0];Assert-Compile8GatePin $slot.again $r.raw;$passes++
        Assert-Compile8GateCondition ($slot.again.Length-eq$slot.first.Length) 'REPEAT'
        for($i=0;$i-lt$slot.again.Length;$i++){Assert-Compile8GateCondition ($slot.again[$i]-eq$slot.first[$i]) 'REPEAT'}
        [Array]::Clear($slot.again);$slot.again=$null
        $bytesRead+=$r.raw[0]
        $rawText=[Text.UTF8Encoding]::new($false,$true).GetString($slot.first)
        $crlf=[string][char]13+[char]10;$lf=[string][char]10
        Assert-Compile8GateCondition ($rawText.Length-eq$slot.first.Length -and $rawText.IndexOf([char]0)-lt0 -and
            $rawText.Contains($crlf)) 'TEXT'
        $text=$rawText.Replace($crlf,$lf)
        Assert-Compile8GateCondition ($text.IndexOf([char]13)-lt0 -and $text.EndsWith($lf) -and
            (Test-Compile8GateExact ($text.Replace($lf,$crlf)) $rawText)) 'TEXT'
        [byte[]]$canonical=[Text.Encoding]::UTF8.GetBytes($text)
        Assert-Compile8GatePin $canonical $r.lf
        [Array]::Clear($canonical);$canonical=$null
        $texts.Add($r.role,$text)
        $unknown=$false
    }
    Assert-Compile8GateCondition ($slots.Count-eq$roleCount -and $texts.Count-eq$roleCount -and $passes-eq(2*$roleCount) -and
        $bytesRead-eq$namedExpected) 'SOURCE_ROSTER'
    $phase='PARSE'
    if($isNeutral){
        $program='param([string]$FixtureText,[string]$LifecycleText,[string]$FixedText)'+$lf+
            $texts.actor+$lf+
            '$fixture=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $FixtureText -AsHashtable -Depth 64'+$lf+
            '$life=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $LifecycleText -AsHashtable -Depth 64'+$lf+
            '$fixed=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $FixedText -AsHashtable -Depth 64'+$lf+
            'Invoke-ZipCompile8Neutral $fixture $life'+$lf+'Invoke-ZipCompile8FixedIdentityKatSet $fixed'+$lf
    }else{
        $program='param([string]$ManifestText)'+$lf+$texts.actor+$lf+$texts.live
    }
    [byte[]]$programRaw=[Text.Encoding]::UTF8.GetBytes($program)
    Assert-Compile8GatePin $programRaw $programPin
    [Array]::Clear($programRaw);$programRaw=$null
    $tokens=$null;$errors=$null
    $tree=[Management.Automation.Language.Parser]::ParseInput($program,[ref]$tokens,[ref]$errors)
    Assert-Compile8GateCondition ($null-ne$tree -and $tree.GetType()-eq[Management.Automation.Language.ScriptBlockAst] -and
        $null-ne$tokens -and $tokens.GetType()-eq[Management.Automation.Language.Token[]] -and
        $tokens.Count-gt0 -and $tokens.Count-le40000 -and $null-ne$errors -and
        $errors.GetType()-eq[Management.Automation.Language.ParseError[]] -and $errors.Count-eq0) 'AST'
    $found=@($tree.EndBlock.Statements|Where-Object{$_-is[Management.Automation.Language.FunctionDefinitionAst]})
    Assert-Compile8GateCondition ($found.Count-eq$names.Count) 'AST'
    for($i=0;$i-lt$names.Count;$i++){Assert-Compile8GateCondition (Test-Compile8GateExact $found[$i].Name $names[$i]) 'AST'}
    Assert-Compile8GateCondition ($clock.ElapsedMilliseconds-lt120000L) 'TIME'
    if($isNeutral){
        $phase='PURE'
        foreach($slot in $slots){Confirm-Compile8GateMark $slot}
        $block=[ScriptBlock]::Create($program)
        $childAttempt=$true
        $result=@(& $block -FixtureText $texts.fixtures -LifecycleText $texts.lifecycle -FixedText $texts.fixed)
        Assert-Compile8GateCondition ($result.Count-eq2 -and $result[0]-is[string] -and $result[1]-is[string] -and
            (Test-Compile8GateExact $result[0] $expected[0]) -and (Test-Compile8GateExact $result[1] $expected[1])) 'PURE_RESULT'
        $childKnown=$true
        Assert-Compile8GateCondition ($clock.ElapsedMilliseconds-lt120000L) 'TIME'
    }else{
        $phase='STAGEA_RECEIPT'
        $manifest=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject $texts.manifest -AsHashtable -Depth 64
        Assert-Compile8GateCondition ($manifest-is[Collections.IDictionary] -and $manifest.Count-eq14 -and
            ($manifest.schema-is[int] -or $manifest.schema-is[long]) -and $manifest.schema-eq1 -and
            $manifest.qualifiedStageAReceipt-is[bool] -and $manifest.qualifiedStageAReceipt -and
            ($manifest.stageAObservedMissing-is[int] -or $manifest.stageAObservedMissing-is[long]) -and
            $manifest.stageAObservedMissing-eq0 -and $manifest.stageAReceiptSHA256-is[string] -and
            (Test-Compile8GateExact $manifest.stageAReceiptSHA256 '2bc91c49f2a502e736a5e635ed55bace693205e118bc2862fba8abc263c52c82') -and
            (Test-Compile8GateExact $manifest.currentSourceHead '69ef48e21b85d44c7f0a84dad3176f1f39f7f0c5') -and
            (Test-Compile8GateExact $manifest.currentSourceTree '6b00b05a09329926dd02783ce7767fcff6584bc4') -and
            $manifest.sourceRoles.Count-eq17 -and $manifest.commands.Count-eq8 -and
            $manifest.stageAStockRows.Count-eq26 -and $manifest.projectRoots.Count-eq3 -and
            $manifest.stockRoots.Count-eq4) 'STAGEA_RECEIPT'
        $roleName=@('PWSH','SMA','CL','C1XX','C2','C1_DLL','MSPDB','WINDOWS','WINTERNL','ACLAPI',
            'FILEAPI','SDKDDKVER','SDK_LICENSE','SDK_NOTICES','WINBASE','MINWINBASE','WINNT','HANDLEAPI','NTSTATUS',
            'SECURITYBASEAPI','PROCESSTHREADSAPI','CSTDDEF','CSTDINT','TYPE_TRAITS','BIT','CLIMITS')
        [long]$priorBytes=0;[long]$newBytes=0
        for($i=0;$i-lt26;$i++){
            $row=$manifest.stageAStockRows[$i]
            Assert-Compile8GateCondition ($clock.ElapsedMilliseconds-lt120000L -and
                $row-is[Collections.IDictionary] -and $row.Count-eq9 -and
                (Test-Compile8GateExact $row.role $roleName[$i]) -and
                ($row.bytes-is[int] -or $row.bytes-is[long]) -and $row.bytes-gt0L -and $row.bytes-le$row.cap -and
                $row.sha-is[string] -and $row.sha-cmatch'\A[0-9a-f]{64}\z' -and
                $row.git1-is[string] -and $row.git1-cmatch'\A[0-9a-f]{40}\z' -and
                $row.git256-is[string] -and $row.git256-cmatch'\A[0-9a-f]{64}\z') 'STAGEA_RECEIPT'
            if($i-lt19){
                Assert-Compile8GateCondition ($row.bytes-le(52217805L-$priorBytes)) 'STAGEA_RECEIPT'
                $priorBytes+=[long]$row.bytes
            }else{
                Assert-Compile8GateCondition ($row.cap-eq2097152L -and
                    $row.bytes-le(203643L-$newBytes)) 'STAGEA_RECEIPT'
                $newBytes+=[long]$row.bytes
            }
        }
        Assert-Compile8GateCondition ($priorBytes-eq52217805L -and $newBytes-eq203643L -and
            ($priorBytes+$newBytes)-eq52421448L) 'STAGEA_RECEIPT'
    }
    $phase='SOURCE_REPEAT'
    foreach($slot in $slots){
        $unknown=$true
        $slot.again=Read-Compile8GateBody $slot $slot.rawPin[0];Assert-Compile8GatePin $slot.again $slot.rawPin;$passes++
        Assert-Compile8GateCondition ($slot.again.Length-eq$slot.first.Length) 'REPEAT'
        for($i=0;$i-lt$slot.again.Length;$i++){Assert-Compile8GateCondition ($slot.again[$i]-eq$slot.first[$i]) 'REPEAT'}
        [Array]::Clear($slot.again);$slot.again=$null
        $unknown=$false
    }
    $phase='SOURCE_RETIRE'
    for($i=$slots.Count-1;$i-ge0;$i--){
        Assert-Compile8GateCondition ($clock.ElapsedMilliseconds-lt120000L) 'TIME'
        $slot=$slots[$i]
        Confirm-Compile8GateMark $slot
        $unknown=$true
        $slot.stream.Dispose()
        $slot.stream=$null
        $closed++
        $unknown=$false
        Assert-Compile8GateCondition ($clock.ElapsedMilliseconds-lt120000L) 'TIME'
    }
    Assert-Compile8GateCondition ($closed-eq$roleCount -and $passes-eq(3*$roleCount) -and
        (!$isNeutral -or $childKnown) -and !$unknown) 'SOURCE_TERMINAL'
    if($isNeutral){
        foreach($row in $result){Write-Output $row}
        Write-Output ('ZIP_CLEAN_WIN32_COMPILE8_NEUTRAL_SOURCE PASS roles=4 namedCRLF='+$bytesRead+
            ' passes=12 knownClose=4 tokens='+$tokens.Count+
            ' fileIdentity=UNASSESSED stock=NO compile=NO link=NO raw=NO')
        exit 0
    }
    if(Test-Compile8GateExact $Mode 'source'){
        Write-Output ('ZIP_CLEAN_WIN32_COMPILE8_LIVE_SOURCE PASS roles=3 namedCRLF='+$bytesRead+
            ' passes=9 knownClose=3 functions=80 tokens='+$tokens.Count+
            ' stageA=NAMED_METADATA_ONLY missing=0 actorInvoked=NO fileIdentity=UNASSESSED stock=NO compile=0 link=0 raw=NO')
        exit 0
    }
    # Exact pinned program after known source close and same-event gates.
    # Own product source/stock holds precede /c; physical identity unassessed.
    $phase='LIVE_ACTOR'
    $block=[ScriptBlock]::Create($program)
    $global:LASTEXITCODE=$null
    $childAttempt=$true
    $liveResult=@(& $block -ManifestText $texts.manifest)
    $actorCode=$global:LASTEXITCODE
    Assert-Compile8GateCondition ($actorCode-is[int] -and $actorCode-in@(0,78,79)) 'LIVE_RETURN_SHAPE'
    Assert-Compile8GateCondition ($liveResult.Count-ge1 -and $liveResult.Count-le9) 'LIVE_RETURN_SHAPE'
    foreach($line in $liveResult){
        Assert-Compile8GateCondition ($line-is[string] -and $line.Length-ge1 -and $line.Length-le768 -and
            $line-cmatch'\A[ -~]+\z') 'LIVE_RETURN_SHAPE'
    }
    if($actorCode-eq0){
        Assert-Compile8GateCondition ($liveResult.Count-eq9) 'LIVE_RETURN_SHAPE'
        $childPrefix='ZIP_CLEAN_WIN32_COMPILE8_CHILD '
        [string[]]$numKey=@('ordinal','exit','natural','knownClose','outBytes','errBytes','rawIncludes','project',
            'directRequired','stockUnique','stockRepeat','objectBytes','jsonBytes','coffSections','coffBounded','coffTerminal')
        for($i=0;$i-lt8;$i++){
            $line=$liveResult[$i]
            Assert-Compile8GateCondition ($line.StartsWith($childPrefix,[StringComparison]::Ordinal)) 'LIVE_RETURN_SHAPE'
            $row=Microsoft.PowerShell.Utility\ConvertFrom-Json -InputObject (
                $line.Substring($childPrefix.Length)) -AsHashtable -Depth 3
            Assert-Compile8GateCondition ($row-is[Collections.IDictionary] -and $row.Count-eq18) 'LIVE_RETURN_SHAPE'
            foreach($key in $numKey){
                Assert-Compile8GateCondition ($row.Contains($key) -and
                    ($row[$key]-is[int] -or $row[$key]-is[long]) -and $row[$key]-ge0L) 'LIVE_RETURN_SHAPE'
            }
            foreach($key in @('objectSha','jsonSha')){
                Assert-Compile8GateCondition ($row.Contains($key) -and $row[$key]-is[string] -and
                    $row[$key]-cmatch'\A[0-9a-f]{64}\z') 'LIVE_RETURN_SHAPE'
            }
            Assert-Compile8GateCondition ($row.ordinal-eq($i+1) -and $row.exit-eq0 -and
                $row.natural-eq1 -and $row.knownClose-eq1 -and $row.objectBytes-ge1 -and $row.objectBytes-le16777216L -and
                $row.jsonBytes-ge1 -and $row.jsonBytes-le2097152L -and $row.coffSections-ge1 -and
                $row.project-eq$manifest.commands[$i].projectPaths.Count -and
                $row.directRequired-eq$manifest.commands[$i].directSystemUnion.Count -and
                $row.rawIncludes-eq($row.project+$row.stockUnique+$row.stockRepeat) -and
                $row.coffBounded-in@(0,1) -and $row.coffTerminal-in@(0,1)) 'LIVE_RETURN_SHAPE'
        }
        $terminalPattern='\AZIP_CLEAN_WIN32_COMPILE8 OBSERVED_COMPILE_ONLY children=8 natural=8 knownChildClose=8 '+
            'sources=16 cmake=1 project=34 directRequired=93 outputs=16 rawIncludes=[0-9]{1,10} '+
            'stockUniqueByTu=[0-9]{1,10} stockRepeats=[0-9]{1,10} stockDistinct=[0-9]{1,10} '+
            'stockLogicalBytes=[0-9]{1,10} fixedNamedBytes=52421448 jsonLogicalBytes=[0-9]{1,10} '+
            'objLogicalBytes=[0-9]{1,10} knownClose=[0-9]{1,10} hashReads=[0-9]{1,10} readWorkBytes=[0-9]{1,10} '+
            'markCalls=[0-9]{1,10} fileIdentity=UNASSESSED loader=UNASSESSED actualOpen=UNASSESSED '+
            'link=NO runtime=NO package=NO raw=NO\z'
        Assert-Compile8GateCondition ($liveResult[8]-cmatch$terminalPattern) 'LIVE_RETURN_SHAPE'
    }else{
        $unknownText=[string][int]($actorCode-eq79)
        $holdPattern='\AZIP_CLEAN_WIN32_COMPILE8 HOLD phase=[A-Z_]{1,64} reason=[A-Z_]{1,64} '+
            'failureClass=[A-Z_]{1,64} unknown='+$unknownText+' childAttempts=[0-9]{1,10} '+
            'childKnownClose=[0-9]{1,10} lastKnownExit=-?[0-9]{1,10} lastOutBytes=[0-9]{1,10} '+
            'lastErrBytes=[0-9]{1,10} completed=[0-9]{1,10} sourceHeld=[0-9]{1,10} '+
            'fixedHeld=[0-9]{1,10} dynamicHeld=[0-9]{1,10} outputHeld=[0-9]{1,10} '+
            'knownClose=[0-9]{1,10} retainScratch=YES link=NO runtime=NO package=NO raw=NO\z'
        Assert-Compile8GateCondition ($liveResult.Count-eq1 -and $liveResult[0]-cmatch$holdPattern) 'LIVE_RETURN_SHAPE'
    }
    $childKnown=$true
    foreach($line in $liveResult){Write-Output $line}
    exit $actorCode
}catch{
    $reason=$_.Exception.Message
    if($reason-cnotin@('ENTRY','HOST','PATH','MARK','EXTENT','EOF','PIN','OWNER','REPEAT',
        'TEXT','AST','SOURCE_ROSTER','PURE_RESULT','STAGEA_RECEIPT','SOURCE_TERMINAL','TIME','LIVE_RETURN_SHAPE')){
        $reason='MANAGED_UNKNOWN'
    }
    $retained=($slots.Count-gt$closed)
    $unretired=$unknown -or $retained -or ($childAttempt -and !$childKnown)
    Write-Output ('ZIP_CLEAN_WIN32_COMPILE8_SOURCE HOLD mode='+$modeLabel+' phase='+$phase+' reason='+$reason+
        ' passes='+$passes+' knownClose='+$closed+' unknown='+[int]$unretired+
        ' stock=NO_OR_UNASSESSED compile=NO_OR_UNASSESSED link=NO raw=NO')
    if($unretired){exit 79}
    exit 78
}
