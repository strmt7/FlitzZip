param([string]$Mode)
# Original readable StageA source owner. No stock or candidate code before exact source custody.
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
function Need([bool]$Ok, [string]$Reason) {
    if (!$Ok) { throw [InvalidOperationException]::new($Reason) }
}
function Exact([string]$A, [string]$B) {
    return [String]::Equals($A, $B, [StringComparison]::Ordinal)
}
function Same-Path([string]$A, [string]$B) {
    return [String]::Equals($A, $B, [StringComparison]::OrdinalIgnoreCase)
}
function Member-Exact([string]$Value, [string[]]$Names) {
    foreach ($name in $Names) { if (Exact $Value $name) { return $true } }
    return $false
}
function Test-HostedAuthority([Collections.IDictionary]$E) {
    $fixed = [ordered]@{
        GITHUB_REPOSITORY = 'strmt7/FlitzZip'
        GITHUB_REPOSITORY_OWNER = 'strmt7'
        GITHUB_ACTOR = 'strmt7'
        GITHUB_TRIGGERING_ACTOR = 'strmt7'
        GITHUB_EVENT_NAME = 'push'
        GITHUB_REF = 'refs/heads/main'
        GITHUB_REF_TYPE = 'branch'
        GITHUB_RUN_ATTEMPT = '1'
        GITHUB_SERVER_URL = 'https://github.com'
        GITHUB_API_URL = 'https://api.github.com'
        GITHUB_WORKFLOW_REF = ('strmt7/FlitzZip/.github/workflows/' +
            'clean-create-win32-native-abi-stagea.yml@refs/heads/main')
        RUNNER_ENVIRONMENT = 'github-hosted'
        RUNNER_OS = 'Windows'
        RUNNER_ARCH = 'X64'
        ImageVersion = '20261213.340.1'
        FLITZ_ZIP_STOCK_PUBLIC = 'true'
        FLITZ_ZIP_STOCK_CREATED = 'false'
        FLITZ_ZIP_STOCK_DELETED = 'false'
        FLITZ_ZIP_STOCK_FORCED = 'false'
    }
    $shaKeys = @('GITHUB_SHA', 'GITHUB_WORKFLOW_SHA', 'FLITZ_ZIP_STOCK_AFTER',
        'FLITZ_ZIP_STOCK_BEFORE', 'FLITZ_ZIP_STOCK_REQUIRED_PARENT')
    if ($null -eq $E -or $E.Count -ne $fixed.Count + $shaKeys.Count) { return $false }
    foreach ($key in $E.Keys) {
        if ($key -isnot [string] -or !(Member-Exact $key ([string[]](@($fixed.Keys) + $shaKeys)))) {
            return $false
        }
    }
    foreach ($key in $fixed.Keys) {
        if (!$E.Contains($key) -or $E[$key] -isnot [string] -or !(Exact $E[$key] $fixed[$key])) {
            return $false
        }
    }
    foreach ($key in $shaKeys) {
        if (!$E.Contains($key) -or $E[$key] -isnot [string] -or
            $E[$key] -cnotmatch '\A[0-9a-f]{40}\z' -or (Exact $E[$key] ('0' * 40))) { return $false }
    }
    return ((Exact $E.GITHUB_SHA $E.GITHUB_WORKFLOW_SHA) -and
        (Exact $E.GITHUB_SHA $E.FLITZ_ZIP_STOCK_AFTER) -and
        (Exact $E.FLITZ_ZIP_STOCK_BEFORE $E.FLITZ_ZIP_STOCK_REQUIRED_PARENT) -and
        !(Exact $E.GITHUB_SHA $E.FLITZ_ZIP_STOCK_BEFORE))
}
function Get-AuthorityNames {
    return [string[]]@('GITHUB_REPOSITORY', 'GITHUB_REPOSITORY_OWNER', 'GITHUB_ACTOR',
        'GITHUB_TRIGGERING_ACTOR', 'GITHUB_EVENT_NAME', 'GITHUB_REF', 'GITHUB_REF_TYPE',
        'GITHUB_RUN_ATTEMPT', 'GITHUB_SERVER_URL', 'GITHUB_API_URL', 'GITHUB_WORKFLOW_REF',
        'RUNNER_ENVIRONMENT', 'RUNNER_OS', 'RUNNER_ARCH', 'ImageVersion', 'FLITZ_ZIP_STOCK_PUBLIC',
        'FLITZ_ZIP_STOCK_CREATED', 'FLITZ_ZIP_STOCK_DELETED', 'FLITZ_ZIP_STOCK_FORCED',
        'GITHUB_SHA', 'GITHUB_WORKFLOW_SHA', 'FLITZ_ZIP_STOCK_AFTER',
        'FLITZ_ZIP_STOCK_BEFORE', 'FLITZ_ZIP_STOCK_REQUIRED_PARENT')
}
function Require([bool]$good,[string]$reason){if(-not $good){throw $reason}}
function Sha([byte[]]$bytes){[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()}
function Path-MarkRaw([string]$path,[bool]$directory){
  $f=Get-Item -LiteralPath $path -ErrorAction Stop
  Require ($f.PSIsContainer -eq $directory -and ([long]$f.Attributes -band 0x455640L) -eq 0) 'PATH_CLASS'
  Require ([string]::Equals($f.FullName,$path,[StringComparison]::Ordinal)) 'PATH_NAME'
  if(-not $directory){
    $link=$f.PSObject.Properties['LinkType']
    Require ($null-ne$link -and [string]::IsNullOrEmpty([string]$link.Value)) 'PATH_LINK'
  }
  if($directory){return [pscustomobject]@{bytes=0L;created=$f.CreationTimeUtc.Ticks;write=0L;attrs=[long]$f.Attributes}}
  [pscustomobject]@{bytes=[long]$f.Length;created=$f.CreationTimeUtc.Ticks;write=$f.LastWriteTimeUtc.Ticks;attrs=[long]$f.Attributes}
}
function Same-Mark($a,$b){
  $a.bytes-eq$b.bytes -and $a.created-eq$b.created -and $a.write-eq$b.write -and $a.attrs-eq$b.attrs
}
function Fixed-LexicalPath([string]$path){
  Require ($path.Length-ge3 -and $path.Length-le240 -and
      $path-cmatch'\A[A-Za-z]:\\(?:[A-Za-z0-9._+() -]+\\)*[A-Za-z0-9._+() -]*\z') 'PATH_LEXICAL'
  foreach($part in $path.Substring(3).Split('\')){
    if($part-ceq''){Require ($path.Length-eq3) 'PATH_COMPONENT';continue}
    Require ($part-cne'.' -and $part-cne'..' -and -not $part.EndsWith('.') -and -not $part.EndsWith(' ')) 'PATH_COMPONENT'
    $stem=$part.Split('.')[0].TrimEnd(' ')
    Require ($stem-inotmatch'\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\z') 'PATH_DOS_DEVICE'
  }
  $p=[IO.Path]::GetFullPath($path)
  Require ([string]::Equals($p,$path,[StringComparison]::Ordinal)) 'PATH_LEXICAL'
  return $p
}
function Dir-Chain([string]$path){
  $p=Fixed-LexicalPath $path
  $names=[Collections.Generic.List[string]]::new()
  $rootFound=$false
  # Discover only lexical parent names first. No filesystem observation
  # precedes validation of the root and every ancestor in root-to-leaf order.
  for($i=0;$i-lt32;$i++){
    $names.Add($p)
    $parent=[IO.Directory]::GetParent($p)
    if($null-eq$parent){
      Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
      $rootFound=$true;break
    }
    $p=Fixed-LexicalPath $parent.FullName
  }
  Require $rootFound 'DIRECTORY_CAP'
  $all=[Collections.Generic.List[object]]::new()
  for($i=$names.Count-1;$i-ge0;$i--){
    $name=$names[$i]
    $all.Add([pscustomobject]@{path=$name;mark=(Path-MarkRaw $name $true)})
  }
  return ,$all.ToArray()
}
function Path-Mark([string]$path,[bool]$directory){
  $p=Fixed-LexicalPath $path
  $parent=[IO.Directory]::GetParent($p)
  if($null-ne$parent){
    $null=Dir-Chain $parent.FullName
  }else{
    Require ($directory -and $p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
  }
  # The leaf is observed only after the closed root-to-parent walk.
  return Path-MarkRaw $p $directory
}
function Repeat-Chains($chains){
  $previous=$null
  foreach($r in $chains){
    $p=Fixed-LexicalPath $r.path
    $parent=[IO.Directory]::GetParent($p)
    if($null-eq$parent){
      Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
    }else{
      Require ($null-ne$previous -and
          [string]::Equals($previous,$parent.FullName,[StringComparison]::Ordinal)) 'DIRECTORY_ORDER'
    }
    Require (Same-Mark $r.mark (Path-MarkRaw $p $true)) 'DIRECTORY_REPEAT'
    $previous=$p
  }
}


# Exact tracked source-owner primitives, derived from the previously reviewed
# original FS same-held parser source. No arbitrary path or code acquisition.
function Path-Equal([string]$a,[string]$b){[string]::Equals($a,$b,[StringComparison]::Ordinal)}
function Require-FixedNtfs([string]$path){
  $p=Fixed-LexicalPath $path
  $volume=$p.Substring(0,3)
  $d=[IO.DriveInfo]::new($volume)
  Require ((Path-Equal $d.Name $volume) -and $d.IsReady -and $d.DriveType-eq[IO.DriveType]::Fixed -and $d.DriveFormat-ceq'NTFS') 'LOCAL_NTFS'
}
function OuterActorRead($slot,[int]$expectedSize){
  Require ($null-ne$slot.stream -and $slot.stream.Length-eq$expectedSize -and
      $expectedSize-ge1 -and $expectedSize-le65536) 'ACTOR_EXTENT'
  Repeat-Chains $slot.parents
  Require (Same-Mark $slot.mark (Path-Mark $slot.path $false)) 'ACTOR_MARK'
  $raw=[byte[]]::new($expectedSize)
  $slot.stream.Position=0;$slot.stream.ReadExactly($raw,0,$raw.Length)
  Require ($slot.stream.ReadByte()-eq-1 -and $slot.stream.Position-eq$expectedSize -and $slot.stream.Length-eq$expectedSize) 'ACTOR_EOF'
  Repeat-Chains $slot.parents
  Require (Same-Mark $slot.mark (Path-Mark $slot.path $false)) 'ACTOR_MARK'
  return ,$raw
}
function OuterActorSame([byte[]]$a,[byte[]]$b){
  if($null-eq$a -or $null-eq$b -or $a.Length-ne$b.Length -or $a.Length-le0 -or $a.Length-gt65536){return $false}
  for($i=0;$i-lt$a.Length;$i++){if($a[$i]-ne$b[$i]){return $false}}
  return $true
}
function OuterActorPin([byte[]]$raw,[int]$extent,[string]$strong,[string]$native,[string]$native256){
  Require ($raw.Length-eq$extent -and (Sha $raw)-ceq$strong) 'ACTOR_PIN'
  $prefix=[Text.Encoding]::ASCII.GetBytes(('blob '+$extent.ToString([Globalization.CultureInfo]::InvariantCulture)+[char]0))
  $framed=[byte[]]::new($prefix.Length+$raw.Length)
  try{
    [Array]::Copy($prefix,0,$framed,0,$prefix.Length)
    [Array]::Copy($raw,0,$framed,$prefix.Length,$raw.Length)
    $n1=[Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($framed)).ToLowerInvariant()
    $n256=Sha $framed
    Require ($n1-ceq$native -and $n256-ceq$native256) 'ACTOR_NATIVE_PIN'
  }finally{[Array]::Clear($framed,0,$framed.Length);[Array]::Clear($prefix,0,$prefix.Length)}
}
function Require-StageASourceEntry([string]$Mode) {
    Require ((Exact $Mode 'neutral') -or (Exact $Mode 'live')) 'MODE'
    $e = [ordered]@{}
    foreach ($key in (Get-AuthorityNames)) { $e.Add($key, [Environment]::GetEnvironmentVariable($key)) }
    Require (Test-HostedAuthority $e) 'ENTRY'
    Require ((Exact ([Environment]::GetEnvironmentVariable('GITHUB_ACTIONS')) 'true') -and
        (Exact ([Environment]::GetEnvironmentVariable('ImageOS')) 'win25-vs2026') -and
        [string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable('GH_TOKEN')) -and
        [string]::IsNullOrEmpty([Environment]::GetEnvironmentVariable('GITHUB_TOKEN')) -and
        [Environment]::OSVersion.Version.Build -eq 26100 -and
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -eq
            [Runtime.InteropServices.Architecture]::X64 -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq
            [Runtime.InteropServices.Architecture]::X64 -and
        (Exact $PSVersionTable.PSEdition 'Core') -and
        (Exact ($PSVersionTable.PSVersion.ToString()) '7.6.11') -and
        $ExecutionContext.SessionState.LanguageMode -eq 'FullLanguage' -and
        (Exact $PSHOME 'C:\Program Files\PowerShell\7')) 'HOST_SOURCE_PROFILE'
    $neutral = [Environment]::GetEnvironmentVariable('FLITZ_ABI_NEUTRAL_SUCCESS')
    if (Exact $Mode 'live') { Require (Exact $neutral 'success') 'NEUTRAL_GATE' }
    else { Require (Exact $neutral 'not-applicable') 'NEUTRAL_GATE' }
}
function Convert-StageACanonical([byte[]]$raw, $lfPin) {
    $text = [Text.UTF8Encoding]::new($false,$true).GetString($raw)
    Require ($text.Length -eq $raw.Length -and $text.IndexOf([char]0) -lt 0) 'SOURCE_TEXT'
    $newline = [string][char]10
    $crlf = [string][char]13 + [char]10
    Require ($text.Contains($crlf)) 'SOURCE_TRANSPORT'
    $lf = $text.Replace($crlf,$newline)
    Require ($lf.IndexOf([char]13) -lt 0 -and $lf.EndsWith($newline) -and
        (Exact ($lf.Replace($newline,$crlf)) $text)) 'SOURCE_TRANSPORT'
    [byte[]]$canonical = [Text.Encoding]::UTF8.GetBytes($lf)
    try { OuterActorPin $canonical $lfPin[0] $lfPin[1] $lfPin[2] $lfPin[3] }
    finally { [Array]::Clear($canonical) }
    return $lf
}
function Get-StageASourceRoles {
    return ,@(
        [ordered]@{role='common';path='tools\ci\flitz_clean_win32_native_abi_stagea_common_r0.ps1';
            raw=@(7694,'c1b9971ff163a10379772edf59e3ed2054fc92e2490f335d632791864a653b6d','9036523e8a71256a9b41f7e5cc0dc7323c48fd02','ada0f3efbcf0bd96f2e8281b7052bf35b9714b8024df56622ae8d3e59ad00ab4');
            lf=@(7547,'758199954faaac660d445c95695aae1a23b2463b2c9d772ee21d7145b9dda2d4','9b8a050e88fbd05d953952b501bb91182f0665a7','d92596d13a76483921475b189075362f04dca72837f1fbf76819c860e41df4c4')},
        [ordered]@{role='roster';path='tools\ci\flitz_clean_win32_native_abi_stagea_roster_r0.ps1';
            raw=@(14833,'2992bf5eb6fce6262f82942b0e51d93653ce1443267a3ed5fd0d15d52e5543b3','fc2f06f8d9d52cc84ba2566c34c77d1ec6f72cb7','696452a62067d5c99080845ac030b1c02b90a01d2f52ca54b0f19c39d82fc67f');
            lf=@(14640,'0b548e3a57f29a42982398c9e91613629750c5ae37ebd2255a2b551c1fe0e1c2','41ea7950cd8643ac8ed5f11345a9d6bc97972ea4','1e510127b9a92ad82c356fd2c43242eb89f14d81cc6c960815cef85dca1786c9')},
        [ordered]@{role='pe';path='tools\ci\flitz_clean_win32_native_abi_stagea_pe_r0.ps1';
            raw=@(14014,'8a5c8ed2ef437c3ee8c7f4cbfc82e1898120d800065e327b9da62b40010a6b3d','5f89659910161c56d50e5d685be3a8c4600c4787','98fd9bd91fedb8b7d15cef4d40a196de55e01563ce80787f302153c6a7849c8b');
            lf=@(13757,'bad33fdbdb568bb542e3df1cc0655feefd551378c0308b4cc60076ef4ea2f9d1','0704546abf40e9e1d0859db47a203f463b3267f0','548412614e70172f221e7aa79fa1db7658a2e86cb19395865b58414a8f5f906b')},
        [ordered]@{role='live';path='tools\ci\flitz_clean_win32_native_abi_stagea_live_r0.ps1';
            raw=@(24849,'a6ac486f83800e58b7d134acb801fbccd6d7687758633cebebcd0edfb3f289c2','4729fc53fdf5e87d60a298e63b3b09113c799efa','87afca9bed431b3735682190311c2c773cf191a9dd92869404ae03021a86f1e1');
            lf=@(24420,'3376245efd45f724d61443603773cd52ee0b6a878e05aadb086e5ca6770e0f32','ff0bc3657e256bc7ded7ed6f6b34fca7a3104d96','0aadd832c89eb7799e0916f32416ba6d84da9bae6ff4b6a47f3c58d87ea094ec')},
        [ordered]@{role='neutral';path='tools\ci\flitz_clean_win32_native_abi_stagea_neutral_r0.ps1';
            raw=@(5299,'67b15bce021d9104ef35ae1f26b63007c6cdab0094f99dc88035914990666a80','099f34eb6bfe7dd3738d9303199990fb4eee7f55','c032383e019a006aedc5d398ff795f126e79c843800caa2eebb80312cdf49f19');
            lf=@(5198,'2f1467dc219d5e09556da877a603f25d2d19278e3393885b68dba67df3f6b366','dd4f0aeaf6380d1ad9a2490b11f4c6c8b67fdea0','2155b7c7072043d5a88a1c24445d02da39724b09236eb1abbf0eb8f02b64003b')},
        [ordered]@{role='fixtures';path='tools\ci\flitz_clean_win32_native_abi_stagea_fixtures_r0.json';
            raw=@(24866,'3a0cb442fa1d51c8c0ed7bb7f72ecaf12689c2c9b67855e43c55e21867fa6663','0af0c9351441e226d0bc069219677ab2ba20a96b','2e3a9e5fbd0ef77f1c8cfc1a51f939c94fd78be073df2dd67dc97d7cd67bfd64');
            lf=@(23934,'96c8b0616cd217a511a22493119d1c30d9ad1699bd703ad5cb6cd79866bf19a1','b6b9297ee2be094cb4cf865fad3f83ab0b667424','0dc9f32dd684e4937ed9f8d089f69718486110440f7caef230b8564950217b97')}
    )
}
function Confirm-StageAProgram([string]$text, $pin, [string[]]$names) {
    [byte[]]$raw = [Text.Encoding]::UTF8.GetBytes($text)
    try { OuterActorPin $raw $pin[0] $pin[1] $pin[2] $pin[3] }
    finally { [Array]::Clear($raw) }
    $tokens = $null; $errors = $null
    $tree = [Management.Automation.Language.Parser]::ParseInput($text,[ref]$tokens,[ref]$errors)
    Require ($null-ne$tree -and $tree.GetType()-eq[Management.Automation.Language.ScriptBlockAst] -and
        $null-ne$tokens -and $tokens.GetType()-eq[Management.Automation.Language.Token[]] -and
        $tokens.Count-gt0 -and $tokens.Count-le100000 -and $null-ne$errors -and
        $errors.GetType()-eq[Management.Automation.Language.ParseError[]] -and $errors.Count-eq0) 'SOURCE_AST'
    $found = @($tree.EndBlock.Statements | Where-Object {
        $_ -is [Management.Automation.Language.FunctionDefinitionAst]
    })
    Require ($found.Count -eq $names.Count) 'SOURCE_AST_ROSTER'
    for ($i=0; $i-lt$names.Count; $i++) {
        Require (Exact $found[$i].Name $names[$i]) 'SOURCE_AST_ROSTER'
    }
    return $tokens.Count
}

$slots = [Collections.Generic.List[object]]::new(6)
$seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$texts = [ordered]@{}
$unknown = $false
$childAttempt = $false
$childReturnInvalid = $false
$closed = 0
$readPasses = 0
[long]$readBytes = 0
[long]$namedRaw = 0
[long]$namedLf = 0
$phase = 'AUTHORITY'
try {
    Require-StageASourceEntry $Mode
    $workspace = Fixed-LexicalPath ([Environment]::GetEnvironmentVariable('GITHUB_WORKSPACE'))
    Require ($workspace.EndsWith('\FlitzZip\FlitzZip',[StringComparison]::Ordinal)) 'WORKSPACE'
    Require-FixedNtfs $workspace
    $roles = Get-StageASourceRoles
    Require ($roles.Count -eq 6) 'SOURCE_ROSTER'
    $phase = 'SOURCE_ACQUIRE'
    foreach ($role in $roles) {
        Require ($role.raw.Count -eq 4 -and $role.lf.Count -eq 4 -and
            $role.raw[0] -gt 0 -and $role.raw[0] -le 32768 -and $role.lf[0] -gt 0 -and
            $role.lf[0] -le $role.raw[0] -and $role.raw[0] -le (131072L-$namedRaw)) 'SOURCE_CAP'
        $path = Fixed-LexicalPath ([IO.Path]::Combine($workspace,$role.path))
        Require ($path.StartsWith(($workspace+'\'),[StringComparison]::Ordinal) -and $seen.Add($path)) 'SOURCE_ROSTER'
        $parents = Dir-Chain ([IO.Path]::GetDirectoryName($path))
        $mark = Path-Mark $path $false
        Require ($mark.bytes -eq $role.raw[0]) 'SOURCE_EXTENT'
        $slot = [ordered]@{role=$role.role;path=$path;parents=$parents;mark=$mark;stream=$null;
            rawPin=$role.raw;lfPin=$role.lf;raw=$null}
        $slots.Add($slot)
        Repeat-Chains $slot.parents
        Require (Same-Mark $slot.mark (Path-Mark $slot.path $false)) 'ACTOR_MARK'
        $namedRaw += $role.raw[0]; $namedLf += $role.lf[0]
        $unknown = $true
        $slot.stream = [IO.File]::Open($slot.path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        Require ($slot.stream -is [IO.FileStream] -and $slot.stream.CanRead -and
            !$slot.stream.CanWrite -and $slot.stream.CanSeek -and
            (Exact $slot.stream.Name $slot.path) -and $slot.stream.Length -eq $role.raw[0]) 'ACTOR_OWNER'
        $slot.raw = OuterActorRead $slot $role.raw[0]
        OuterActorPin $slot.raw $role.raw[0] $role.raw[1] $role.raw[2] $role.raw[3]
        $readPasses++; $readBytes += $role.raw[0]
        [byte[]]$again = OuterActorRead $slot $role.raw[0]
        Require (OuterActorSame $slot.raw $again) 'ACTOR_REPEAT'
        [Array]::Clear($again); $again = $null
        $readPasses++; $readBytes += $role.raw[0]
        $unknown = $false
    }
    Require ($namedRaw -eq 91555L -and $namedLf -eq 89496L -and $slots.Count -eq 6) 'SOURCE_ROSTER'
    $phase = 'SOURCE_REPEAT'
    foreach ($slot in $slots) {
        $unknown = $true
        [byte[]]$again = OuterActorRead $slot $slot.rawPin[0]
        Require (OuterActorSame $slot.raw $again) 'ACTOR_REPEAT'
        [Array]::Clear($again); $again = $null
        $readPasses++; $readBytes += $slot.rawPin[0]
        $unknown = $false
    }
    $phase = 'SOURCE_CLOSE'
    for ($i=$slots.Count-1; $i-ge0; $i--) {
        $slot = $slots[$i]
        $unknown = $true
        $slot.stream.Dispose()
        $slot.stream = $null
        $closed++
        $unknown = $false
    }
    Require ($closed -eq 6 -and $readPasses -eq 18 -and $readBytes -eq 274665L -and !$unknown) 'SOURCE_TERMINAL'
    $phase = 'SOURCE_CANONICAL'
    foreach ($slot in $slots) {
        Repeat-Chains $slot.parents
        Require (Same-Mark $slot.mark (Path-Mark $slot.path $false)) 'ACTOR_MARK'
        $texts.Add($slot.role,(Convert-StageACanonical $slot.raw $slot.lfPin))
        [Array]::Clear($slot.raw)
        $slot.raw = $null
    }
    Require ($texts.Count -eq 6) 'SOURCE_ROSTER'
    $phase = 'SOURCE_PARSE'
    $lf = [string][char]10
    $actorText = $texts.common+$texts.roster+$texts.pe+$texts.live
    $pureText = 'param([string]$FixtureText)'+$lf+$texts.common+$texts.roster+$texts.pe+$texts.neutral+
        $lf+'Test-Neutral'+$lf+'Test-AbiRoleControls'+$lf+'Test-AbiPeContract $FixtureText'+$lf
    $actorTokens = Confirm-StageAProgram $actorText @(60364,'bcd4dbd9eb0415612ee859be7aaa98d83523728f4e01233db010bda68b64a7d6','78750d27744ffaad6395d554b8b4801357782963','a1bfd178769b314b1a8902694f51fb357fc16f3f7cb936c0a6ec8e30b1e7dad7') @('Need','Exact','Same-Path','Member-Exact','Hex','Test-StockPath','Test-HostedAuthority','Get-AuthorityNames','Test-WriteMask','Test-Neutral','Get-AbiExpectedPath','Get-AbiStockRoles','Get-AbiStockDirectories','Get-AbiStockPlan','Test-AbiPeZero','Get-AbiPeSpan','Get-AbiPeGeometry','Get-AbiPeModule','Test-AbiPeSymbol','Get-AbiPeThunks','Get-AbiPeDirect','Get-AbiPeDelay','Read-AbiPeMetadata','Gate-Time','Sid-Class','Get-StockMark','Equal-Mark','Get-StockChain','Repeat-StockChain','Get-AbiHostedCapacity','Read-AbiStockDigest','Read-AbiFixedStock','Add-AbiPublicLine')
    $pureTokens = Confirm-StageAProgram $pureText @(41237,'29ddf602ceed612bf27307922536912209ab9814d4b570075a3188ba57af8f18','fe85ed756dff6631c9f0514036b02b074f4ae479','902587233468f7cf8fedfc018868af4ed542568be1ea31b59309d85a1b56c43e') @('Need','Exact','Same-Path','Member-Exact','Hex','Test-StockPath','Test-HostedAuthority','Get-AuthorityNames','Test-WriteMask','Test-Neutral','Get-AbiExpectedPath','Get-AbiStockRoles','Get-AbiStockDirectories','Get-AbiStockPlan','Test-AbiPeZero','Get-AbiPeSpan','Get-AbiPeGeometry','Get-AbiPeModule','Test-AbiPeSymbol','Get-AbiPeThunks','Get-AbiPeDirect','Get-AbiPeDelay','Read-AbiPeMetadata','Copy-AbiRoleRows','Test-AbiRoleControls','Test-AbiPeContract')
    Write-Output ('ZIP_NATIVE_ABI_STAGEA_SOURCE_READY mode='+$Mode+' roles=6 passes=18 readBytes=274665' +
        ' knownClose=6 rawCRLF=91555 canonicalLF=89496 actorTokens='+$actorTokens+' pureTokens='+$pureTokens+
        ' fileIdentity=UNASSESSED sourceOnly=YES')
    if (Exact $Mode 'neutral') {
        $phase='NEUTRAL'
        $block = [ScriptBlock]::Create($pureText)
        $childAttempt = $true
        $result = @(& $block -FixtureText $texts.fixtures)
        $childReturnInvalid = $true
        [string[]]$expected = @(
            'ZIP_NATIVE_ABI_STAGEA_AUTHORITY_NEUTRAL authority=1 refused=50 path=3/10 masks=120 actualFile=0 compiler=0',
            'ZIP_NATIVE_ABI_STAGEA_ROLE_NEUTRAL positive=1 refused=11 stock=NO compile=NO',
            'ZIP_NATIVE_ABI_STAGEA_PE_NEUTRAL positive=4 refused=52 invented=YES stock=NO loader=NO compile=NO')
        Require ($result.Count -eq $expected.Count) 'NEUTRAL_RESULT'
        for($i=0;$i-lt$expected.Count;$i++){
            Require ($result[$i] -is [string] -and (Exact $result[$i] $expected[$i])) 'NEUTRAL_RESULT'
        }
        $childReturnInvalid = $false
        foreach($row in $result){Write-Output $row}
        Write-Output 'ZIP_NATIVE_ABI_STAGEA_NEUTRAL_COMPLETE stock=NO compile=NO loader=NO raw=NO'
        exit 0
    }
    $phase='ACTOR'
    $block = [ScriptBlock]::Create($actorText)
    $global:LASTEXITCODE = $null
    $childAttempt = $true
    & $block
    $childReturnInvalid = $true
    Require ($global:LASTEXITCODE -is [int] -and $global:LASTEXITCODE -in @(0,78,79)) 'ACTOR_RETURN_SHAPE'
    $childReturnInvalid = $false
    exit $global:LASTEXITCODE
} catch {
    $why = $_.Exception.Message
    [string[]]$reasons = @('MODE','ENTRY','HOST_SOURCE_PROFILE','NEUTRAL_GATE','WORKSPACE','LOCAL_NTFS',
        'PATH_CLASS','PATH_NAME','PATH_LINK','PATH_LEXICAL','PATH_COMPONENT','PATH_DOS_DEVICE',
        'DIRECTORY_ROOT','DIRECTORY_CAP','DIRECTORY_ORDER','DIRECTORY_REPEAT','SOURCE_ROSTER','SOURCE_CAP',
        'SOURCE_EXTENT','SOURCE_TERMINAL','ACTOR_EXTENT','ACTOR_MARK','ACTOR_EOF','ACTOR_PIN',
        'ACTOR_NATIVE_PIN','ACTOR_REPEAT','ACTOR_OWNER','SOURCE_TEXT','SOURCE_TRANSPORT',
        'SOURCE_AST','SOURCE_AST_ROSTER','NEUTRAL_RESULT','ACTOR_RETURN_SHAPE')
    if ($childAttempt) {
        $why='SOURCE_MANAGED_UNKNOWN'
        if ($childReturnInvalid) { $why='RETURN_SHAPE' }
    } elseif (!(Member-Exact $why $reasons)) { $why='SOURCE_MANAGED_UNKNOWN' }
    $unretired = $childAttempt -or $unknown -or (@($slots | Where-Object { $null-ne$_.stream }).Count -ne 0)
    $safeMode = 'UNASSESSED'
    if ((Exact $Mode 'neutral') -or (Exact $Mode 'live')) { $safeMode = $Mode }
    Write-Output ('ZIP_NATIVE_ABI_STAGEA_SOURCE_HOLD phase='+$phase+' reason='+$why+
        ' mode='+$safeMode+' sourceCloseKnown='+$closed+' unknown='+[int]$unretired+' raw=NO')
    if($unretired){exit 79}
    exit 78
}
