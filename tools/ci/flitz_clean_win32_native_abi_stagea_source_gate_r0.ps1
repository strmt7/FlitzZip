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
function Test-SamePath([string]$A, [string]$B) {
    return [String]::Equals($A, $B, [StringComparison]::OrdinalIgnoreCase)
}
function Test-ExactMember([string]$Value, [string[]]$Names) {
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
        if ($key -isnot [string] -or !(Test-ExactMember $key ([string[]](@($fixed.Keys) + $shaKeys)))) {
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
function Get-AuthorityNameList {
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
function Get-RawPathMark([string]$path,[bool]$directory){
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
function Test-SameMark($a,$b){
  $a.bytes-eq$b.bytes -and $a.created-eq$b.created -and $a.write-eq$b.write -and $a.attrs-eq$b.attrs
}
function Get-FixedLexicalPath([string]$path){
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
function Get-DirectoryChain([string]$path){
  $p=Get-FixedLexicalPath $path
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
    $p=Get-FixedLexicalPath $parent.FullName
  }
  Require $rootFound 'DIRECTORY_CAP'
  $all=[Collections.Generic.List[object]]::new()
  for($i=$names.Count-1;$i-ge0;$i--){
    $name=$names[$i]
    $all.Add([pscustomobject]@{path=$name;mark=(Get-RawPathMark $name $true)})
  }
  return ,$all.ToArray()
}
function Get-PathMark([string]$path,[bool]$directory){
  $p=Get-FixedLexicalPath $path
  $parent=[IO.Directory]::GetParent($p)
  if($null-ne$parent){
    $null=Get-DirectoryChain $parent.FullName
  }else{
    Require ($directory -and $p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
  }
  # The leaf is observed only after the closed root-to-parent walk.
  return Get-RawPathMark $p $directory
}
function Assert-ChainRepeat($chains){
  $previous=$null
  foreach($r in $chains){
    $p=Get-FixedLexicalPath $r.path
    $parent=[IO.Directory]::GetParent($p)
    if($null-eq$parent){
      Require ($p-cmatch'\A[A-Za-z]:\\\z') 'DIRECTORY_ROOT'
    }else{
      Require ($null-ne$previous -and
          [string]::Equals($previous,$parent.FullName,[StringComparison]::Ordinal)) 'DIRECTORY_ORDER'
    }
    Require (Test-SameMark $r.mark (Get-RawPathMark $p $true)) 'DIRECTORY_REPEAT'
    $previous=$p
  }
}


# Exact tracked source-owner primitives, derived from the previously reviewed
# original FS same-held parser source. No arbitrary path or code acquisition.
function Test-EqualPath([string]$a,[string]$b){[string]::Equals($a,$b,[StringComparison]::Ordinal)}
function Assert-FixedNtfsVolume([string]$path){
  $p=Get-FixedLexicalPath $path
  $volume=$p.Substring(0,3)
  $d=[IO.DriveInfo]::new($volume)
  Require ((Test-EqualPath $d.Name $volume) -and $d.IsReady -and $d.DriveType-eq[IO.DriveType]::Fixed -and $d.DriveFormat-ceq'NTFS') 'LOCAL_NTFS'
}
function OuterActorRead($slot,[int]$expectedSize){
  Require ($null-ne$slot.stream -and $slot.stream.Length-eq$expectedSize -and
      $expectedSize-ge1 -and $expectedSize-le65536) 'ACTOR_EXTENT'
  Assert-ChainRepeat $slot.parents
  Require (Test-SameMark $slot.mark (Get-PathMark $slot.path $false)) 'ACTOR_MARK'
  $raw=[byte[]]::new($expectedSize)
  $slot.stream.Position=0;$slot.stream.ReadExactly($raw,0,$raw.Length)
  Require ($slot.stream.ReadByte()-eq-1 -and $slot.stream.Position-eq$expectedSize -and $slot.stream.Length-eq$expectedSize) 'ACTOR_EOF'
  Assert-ChainRepeat $slot.parents
  Require (Test-SameMark $slot.mark (Get-PathMark $slot.path $false)) 'ACTOR_MARK'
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
function Assert-StageASourceEntry([string]$Mode) {
    Require ((Exact $Mode 'neutral') -or (Exact $Mode 'live')) 'MODE'
    $e = [ordered]@{}
    foreach ($key in (Get-AuthorityNameList)) { $e.Add($key, [Environment]::GetEnvironmentVariable($key)) }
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
function Get-StageASourceRoster {
    return ,@(
        [ordered]@{role='common';path='tools\ci\flitz_clean_win32_native_abi_stagea_common_r0.ps1';
            raw=@(7716,'f109df11027dd08d841f2174179bfdd78898901f06e55b919b8a89318aec328b','7624f140753ce45d9f7f36061c1b74ffd329cda1','712558c0f76fe6da582865687dd495c635bde2a76e06d8ebaa989931d18a3bb1');
            lf=@(7569,'3092fe39951874329e73bc9f7cb245e45d4a296791eeeac3a934ae269425a12d','2f7b7ece8406327289f16c452ef65e9961763c45','feb99265340ecc6266a81f029f4aa48ec638308c24e29e78b75e35bb2f2339ad')},
        [ordered]@{role='roster';path='tools\ci\flitz_clean_win32_native_abi_stagea_roster_r0.ps1';
            raw=@(14854,'371386d07bd4d46db5ecc38c21d5361081b0b4e0c77be742312c7e6ab50a7756','c9f697ceaef08f376bf1b7822cdac779da13f1c2','04f821cc9bb60aab09e1e52ad1279a693fa7a1b5722794375e55534aee359883');
            lf=@(14661,'bfb95b7c7678b524595adf9c77704961f19687aa8846dc631c6d685a8b3ee3e7','d98e939a02522bcee83eb86c6760f1ef095d8c07','9d0fdddb21e35c6439790a615b468c9e246bf9a00cc8f8a2e64afcccd718fdc7')},
        [ordered]@{role='pe';path='tools\ci\flitz_clean_win32_native_abi_stagea_pe_r0.ps1';
            raw=@(14024,'612beb31234639d5cb2783c99c683256915ff971c0933a15e66b0e3df0e6cb22','2b467ba145fcbecf2c9e09e9867c2210218acedc','b22774f91b2b1a92f269566b5950f51b49c1c3a235e440f79c2f1138773bd1fa');
            lf=@(13767,'63f6cd17557102e28ff0895667e416693a8893b74e766be6a8afce70bb88c5a5','035a7dd193ae7fd294a3a89b39a4ec383b0564a1','9e62843a7575790a64d98265a8fed264cf44b678df1b33f8e925fbce67c4bc9a')},
        [ordered]@{role='live';path='tools\ci\flitz_clean_win32_native_abi_stagea_live_r0.ps1';
            raw=@(25051,'81faaef06831007f4b44a75c7d13e7f45d7c116e6a25e7f1e0c544686613965c','50b2ab5aea6ea11f329918f7b40bdf9920357f7f','ab3ad8f0998bd363ac4d198f76135124893f6c0e65f3943dd14271d6dda27ecb');
            lf=@(24622,'e66a17752e84c2f05d5f6fb1fd44e688503c264fd8a801407b3752769b0f891c','2cda71db27abe622d9a67b4b2bb6a135213f5f7d','4256dc1af8726d682bafd3875a0d14257548644e99457b187fc09b7b3e07fe8a')},
        [ordered]@{role='neutral';path='tools\ci\flitz_clean_win32_native_abi_stagea_neutral_r0.ps1';
            raw=@(5308,'82e0b100cf032edbf2464ee1b100b869e7eeae9d75dcc7eaec284bc0cae55f85','6ce59139c1a1e5e89225920a265b218197f74ae6','32190dd3683a760cfedcc2b288e765b035955fb22191703e92a4bc8a15d2839d');
            lf=@(5207,'3cf421d678e3a4c89268fc01d41074b512191a5fbed6c8a29f2e9dd789712530','785bbb8db8a5c02b724b7d57e9fc38c7c2714ac2','6c437f35ffcfb47d98e6c1d1164413114ccc061e4524d4405bd0deea76f89098')},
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
    Assert-StageASourceEntry $Mode
    $workspace = Get-FixedLexicalPath ([Environment]::GetEnvironmentVariable('GITHUB_WORKSPACE'))
    Require ($workspace.EndsWith('\FlitzZip\FlitzZip',[StringComparison]::Ordinal)) 'WORKSPACE'
    Assert-FixedNtfsVolume $workspace
    $roles = Get-StageASourceRoster
    Require ($roles.Count -eq 6) 'SOURCE_ROSTER'
    $phase = 'SOURCE_ACQUIRE'
    foreach ($role in $roles) {
        Require ($role.raw.Count -eq 4 -and $role.lf.Count -eq 4 -and
            $role.raw[0] -gt 0 -and $role.raw[0] -le 32768 -and $role.lf[0] -gt 0 -and
            $role.lf[0] -le $role.raw[0] -and $role.raw[0] -le (131072L-$namedRaw)) 'SOURCE_CAP'
        $path = Get-FixedLexicalPath ([IO.Path]::Combine($workspace,$role.path))
        Require ($path.StartsWith(($workspace+'\'),[StringComparison]::Ordinal) -and $seen.Add($path)) 'SOURCE_ROSTER'
        $parents = Get-DirectoryChain ([IO.Path]::GetDirectoryName($path))
        $mark = Get-PathMark $path $false
        Require ($mark.bytes -eq $role.raw[0]) 'SOURCE_EXTENT'
        $slot = [ordered]@{role=$role.role;path=$path;parents=$parents;mark=$mark;stream=$null;
            rawPin=$role.raw;lfPin=$role.lf;raw=$null}
        $slots.Add($slot)
        Assert-ChainRepeat $slot.parents
        Require (Test-SameMark $slot.mark (Get-PathMark $slot.path $false)) 'ACTOR_MARK'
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
    Require ($namedRaw -eq 91819L -and $namedLf -eq 89760L -and $slots.Count -eq 6) 'SOURCE_ROSTER'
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
    Require ($closed -eq 6 -and $readPasses -eq 18 -and $readBytes -eq 275457L -and !$unknown) 'SOURCE_TERMINAL'
    $phase = 'SOURCE_CANONICAL'
    foreach ($slot in $slots) {
        Assert-ChainRepeat $slot.parents
        Require (Test-SameMark $slot.mark (Get-PathMark $slot.path $false)) 'ACTOR_MARK'
        $texts.Add($slot.role,(Convert-StageACanonical $slot.raw $slot.lfPin))
        [Array]::Clear($slot.raw)
        $slot.raw = $null
    }
    Require ($texts.Count -eq 6) 'SOURCE_ROSTER'
    $phase = 'SOURCE_PARSE'
    $lf = [string][char]10
    $actorText = $texts.common+$texts.roster+$texts.pe+$texts.live
    $pureText = 'param([string]$FixtureText)'+$lf+$texts.common+$texts.roster+$texts.pe+$texts.neutral+
        $lf+'Test-Neutral'+$lf+'Test-AbiRoleControlSet'+$lf+'Test-AbiPeContract $FixtureText'+$lf
    $actorTokens = Confirm-StageAProgram $actorText @(60619,'bf4bb578cd884c9644fb8eb76929b4688841195d26ed35a9bf705b2c8da3b723','854b099334a0eb68790d052bf088ef0513c685c4','1d27667d492e737d071c0013197c24d34acc112b072364f994a6180946b500ce') @('Need','Exact','Test-SamePath','Test-ExactMember','Hex','Test-StockPath','Test-HostedAuthority','Get-AuthorityNameList','Test-WriteMask','Test-Neutral','Get-AbiExpectedPath','Get-AbiStockRoster','Get-AbiStockDirectoryRoster','Get-AbiStockPlan','Test-AbiPeZero','Get-AbiPeSpan','Get-AbiPeGeometry','Get-AbiPeModule','Test-AbiPeSymbol','Get-AbiPeThunkTable','Get-AbiPeDirect','Get-AbiPeDelay','Read-AbiPeRecord','Assert-AbiStageATime','Get-SidClass','Get-StockMark','Test-EqualMark','Get-StockChain','Assert-StockChainRepeat','Get-AbiHostedCapacity','Read-AbiStockDigest','Read-AbiFixedStock','Add-AbiPublicLine')
    $pureTokens = Confirm-StageAProgram $pureText @(41301,'2a0cc63a9e822a52d79c61a81c6a2a9220070a6a3fa0b68888fdb86e2cc79d07','58f926f249a5d5b6eafdaeb8a9b6b3eb3f2cb190','2c55afbe09d4b98f17386452b7b4418cdac3ebb7a657dae657bc1572613eca5a') @('Need','Exact','Test-SamePath','Test-ExactMember','Hex','Test-StockPath','Test-HostedAuthority','Get-AuthorityNameList','Test-WriteMask','Test-Neutral','Get-AbiExpectedPath','Get-AbiStockRoster','Get-AbiStockDirectoryRoster','Get-AbiStockPlan','Test-AbiPeZero','Get-AbiPeSpan','Get-AbiPeGeometry','Get-AbiPeModule','Test-AbiPeSymbol','Get-AbiPeThunkTable','Get-AbiPeDirect','Get-AbiPeDelay','Read-AbiPeRecord','Copy-AbiRoleRoster','Test-AbiRoleControlSet','Test-AbiPeContract')
    Write-Output ('ZIP_NATIVE_ABI_STAGEA_SOURCE_READY mode='+$Mode+' roles=6 passes=18 readBytes=275457' +
        ' knownClose=6 rawCRLF=91819 canonicalLF=89760 actorTokens='+$actorTokens+' pureTokens='+$pureTokens+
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
    } elseif (!(Test-ExactMember $why $reasons)) { $why='SOURCE_MANAGED_UNKNOWN' }
    $unretired = $childAttempt -or $unknown -or (@($slots | Where-Object { $null-ne$_.stream }).Count -ne 0)
    $safeMode = 'UNASSESSED'
    if ((Exact $Mode 'neutral') -or (Exact $Mode 'live')) { $safeMode = $Mode }
    Write-Output ('ZIP_NATIVE_ABI_STAGEA_SOURCE_HOLD phase='+$phase+' reason='+$why+
        ' mode='+$safeMode+' sourceCloseKnown='+$closed+' unknown='+[int]$unretired+' raw=NO')
    if($unretired){exit 79}
    exit 78
}
