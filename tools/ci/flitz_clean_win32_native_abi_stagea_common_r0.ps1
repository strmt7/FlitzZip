# Original FlitzZip hosted fixed26 AMD64 native ABI StageA metadata-only observation.
# This source has no compiler invocation, write, checkout, token, or acquisition.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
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
function Test-SamePath([string]$A, [string]$B) {
    return [String]::Equals($A, $B, [StringComparison]::OrdinalIgnoreCase)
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
function Test-WriteMask([long]$Mask, [bool]$Allow, [bool]$InheritOnly, [string]$Class) {
    return (!$Allow -or $InheritOnly -or ($Mask -band 0x500d0156L) -eq 0L -or
        (Test-ExactMember $Class @('SYSTEM', 'ADMIN', 'INSTALLER')))
}
function Test-Neutral {
    $valid = [ordered]@{
        GITHUB_REPOSITORY = 'strmt7/FlitzZip'; GITHUB_REPOSITORY_OWNER = 'strmt7'
        GITHUB_ACTOR = 'strmt7'; GITHUB_TRIGGERING_ACTOR = 'strmt7'; GITHUB_EVENT_NAME = 'push'
        GITHUB_REF = 'refs/heads/main'; GITHUB_REF_TYPE = 'branch'; GITHUB_RUN_ATTEMPT = '1'
        GITHUB_SERVER_URL = 'https://github.com'; GITHUB_API_URL = 'https://api.github.com'
        GITHUB_WORKFLOW_REF = ('strmt7/FlitzZip/.github/workflows/' +
            'clean-create-win32-native-abi-stagea.yml@refs/heads/main')
        RUNNER_ENVIRONMENT = 'github-hosted'; RUNNER_OS = 'Windows'; RUNNER_ARCH = 'X64'
        ImageVersion = '20261213.340.1'
        FLITZ_ZIP_STOCK_PUBLIC = 'true'; FLITZ_ZIP_STOCK_CREATED = 'false'
        FLITZ_ZIP_STOCK_DELETED = 'false'; FLITZ_ZIP_STOCK_FORCED = 'false'
        GITHUB_SHA = '2' * 40; GITHUB_WORKFLOW_SHA = '2' * 40; FLITZ_ZIP_STOCK_AFTER = '2' * 40
        FLITZ_ZIP_STOCK_BEFORE = '1' * 40; FLITZ_ZIP_STOCK_REQUIRED_PARENT = '1' * 40
    }
    Need (Test-HostedAuthority $valid) 'KAT_AUTH'
    $refused = 0
    foreach ($key in (Get-AuthorityNameList)) {
        $copy = [ordered]@{}
        foreach ($k in $valid.Keys) { if (!(Exact $k $key)) { $copy.Add($k, $valid[$k]) } }
        Need (!(Test-HostedAuthority $copy)) 'KAT_AUTH'; $refused++
        $copy.Add($key, ([string]$valid[$key] + [char]0))
        Need (!(Test-HostedAuthority $copy)) 'KAT_AUTH'; $refused++
    }
    foreach ($badKey in @('github_sha', ('GITHUB_SHA' + [char]0))) {
        $copy = [ordered]@{}
        foreach ($k in $valid.Keys) { if (!(Exact $k 'GITHUB_SHA')) { $copy.Add($k, $valid[$k]) } }
        $copy.Add($badKey, $valid.GITHUB_SHA)
        Need (!(Test-HostedAuthority $copy)) 'KAT_AUTH'; $refused++
    }
    foreach ($path in @('C:\', 'C:\Program Files (x86)\Windows Kits\10', 'C:\A\CONSOLE .txt')) {
        Need (Test-StockPath $path) 'KAT_PATH'
    }
    foreach ($path in @('D:\A', 'C:\A\CON .txt', 'C:\A\COM1  .txt', 'C:\A\..', 'C:\A:stream',
        'C:\A\B ', 'C:\A\\B', 'C:\A\B.', '\\?\C:\A', ('C:\A\' + [char]0x03b1))) {
        Need (!(Test-StockPath $path)) 'KAT_PATH'
    }
    $maskCases = 0
    foreach ($class in @('SYSTEM', 'ADMIN', 'INSTALLER', 'OTHER', 'CURRENT', ('OTHER' + [char]0))) {
        foreach ($mask in @(0L, 0x00010116L, 0x500d0156L, 0x00000001L, 0x10000000L)) {
            foreach ($allow in @($true, $false)) {
                foreach ($inheritOnly in @($true, $false)) {
                    $write = $mask -eq 0x00010116L -or $mask -eq 0x500d0156L -or $mask -eq 0x10000000L
                    $priv = Exact $class 'SYSTEM'; $priv = $priv -or (Exact $class 'ADMIN') -or
                        (Exact $class 'INSTALLER')
                    Need ((Test-WriteMask $mask $allow $inheritOnly $class) -eq
                        (!$write -or !$allow -or $inheritOnly -or $priv)) 'KAT_ACL'
                    $maskCases++
                }
            }
        }
    }
    Need ($refused -eq 50 -and $maskCases -eq 120) 'KAT_COUNT'
    Write-Output 'ZIP_NATIVE_ABI_STAGEA_AUTHORITY_NEUTRAL authority=1 refused=50 path=3/10 masks=120 actualFile=0 compiler=0'
}

