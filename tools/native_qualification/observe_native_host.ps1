# Original first-party hosted Windows metadata intake only.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$WarningPreference = 'Stop'
$script:Stage = 'entry'
$PolicyBytes = 3800
$PolicyCheckoutBytes = 3912
$PolicyCheckoutSha = '1EB9B9FD2F0571D7504AFA1C5837998318C5ED0ED343A10B6AEA80497EDF5059'
$PolicySha = '383F8BA69D55F01FEAD594AA32EF79B016AC2852110495E1AF4A14655C046184'

function Assert-Condition([bool]$Condition) {
    if (!$Condition) { throw [InvalidOperationException]::new('fixed metadata scope HOLD') }
}
function Assert-PlainText([object]$Value, [int]$Limit) {
    Assert-Condition ($Value -is [string] -and $Value.Length -gt 0 -and $Value.Length -le $Limit)
    Assert-Condition ($Value -cnotmatch '[^\x20-\x7E]')
}
function Assert-PlainPath([string]$Path) {
    Assert-Condition ([IO.Path]::IsPathFullyQualified($Path))
    Assert-Condition ([IO.Path]::GetFullPath($Path) -ceq $Path)
    $nested = [IO.Directory]::GetParent($Path)
    while ($null -ne $nested) {
        $a = [IO.File]::GetAttributes($nested.FullName)
        Assert-Condition (($a -band [IO.FileAttributes]::Directory) -ne 0)
        Assert-Condition (($a -band [IO.FileAttributes]::ReparsePoint) -eq 0)
        $nested = $nested.Parent
    }
    $a = [IO.File]::GetAttributes($Path)
    Assert-Condition (($a -band [IO.FileAttributes]::ReparsePoint) -eq 0)
    Assert-Condition (($a -band [IO.FileAttributes]::Directory) -eq 0)
}
function Get-StableFileHash([string]$Path, [long]$Maximum, [long]$Exact = -1) {
    Assert-PlainPath $Path
    $info = [IO.FileInfo]::new($Path)
    $stamp = $info.LastWriteTimeUtc.Ticks
    $extent = $info.Length
    Assert-Condition ($extent -ge 0 -and $extent -le $Maximum)
    if ($Exact -ge 0) { Assert-Condition ($extent -eq $Exact) }
    $stream = [IO.FileStream]::new($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        Assert-Condition ($stream.Length -eq $extent)
        $digest = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream))
        Assert-Condition ($stream.Position -eq $extent -and $stream.ReadByte() -eq -1)
        Assert-Condition ($stream.Length -eq $extent)
    } finally { $stream.Dispose() }
    Assert-PlainPath $Path
    $after = [IO.FileInfo]::new($Path)
    Assert-Condition ($after.Length -eq $extent -and $after.LastWriteTimeUtc.Ticks -eq $stamp)
    [ordered]@{ bytes=$extent; sha256=$digest; stamp=$stamp }
}
function Get-AclMetadata([string]$Path) {
    # Metadata from these fixed group ACEs cannot establish effective
    # access. Do not output raw principals or infer protection.
    $acl = Microsoft.PowerShell.Security\Get-Acl -LiteralPath $Path
    $rules = @($acl.GetAccessRules($true,$true,[Security.Principal.SecurityIdentifier]))
    Assert-Condition ($rules.Count -le 256)
    $mask = [int64](
        [Security.AccessControl.FileSystemRights]::WriteData -bor
        [Security.AccessControl.FileSystemRights]::AppendData -bor
        [Security.AccessControl.FileSystemRights]::WriteExtendedAttributes -bor
        [Security.AccessControl.FileSystemRights]::WriteAttributes -bor
        [Security.AccessControl.FileSystemRights]::Delete -bor
        [Security.AccessControl.FileSystemRights]::ChangePermissions -bor
        [Security.AccessControl.FileSystemRights]::TakeOwnership
    )
    $writes = 0
    foreach ($r in $rules) {
        if ($r.IdentityReference.Value -cin @('S-1-1-0','S-1-5-11','S-1-5-32-545') -and
            $r.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and
            (([int64]$r.FileSystemRights -band $mask) -ne 0)) { $writes++ }
    }
    [ordered]@{ observed=$true; ruleCount=$rules.Count; threeGroupAllowWriteCount=$writes;
                effectiveAccess='UNASSESSED' }
}
function Get-FixedRole([string]$Role,[string]$Path,[bool]$GetVersion) {
    Assert-PlainText $Role 64
    Assert-Condition ($Path.StartsWith('C:\',[StringComparison]::OrdinalIgnoreCase))
    try { $a = [IO.File]::GetAttributes($Path) }
    catch [IO.FileNotFoundException] {
        return [ordered]@{ role=$Role; state='ABSENT_LEAF'; nativeQualified=$false }
    }
    catch [IO.DirectoryNotFoundException] {
        return [ordered]@{ role=$Role; state='ABSENT_ANCESTOR'; nativeQualified=$false }
    }
    Assert-Condition (($a -band [IO.FileAttributes]::Directory) -eq 0)
    $one = Get-StableFileHash $Path (128MB)
    $acl = Get-AclMetadata $Path
    # Authenticode chain/revocation/AIA transport is not yet admitted in
    # this hosted metadata-only cohort. Do not query or disable it here.
    $sig = if ($GetVersion) {
        [ordered]@{ status='UNASSESSED_CHAIN_TRANSPORT_NOT_APPROVED' }
    } else { [ordered]@{ status='NOT_APPLICABLE' } }
    $version = if ($GetVersion) { [Diagnostics.FileVersionInfo]::GetVersionInfo($Path).FileVersion } else { $null }
    if ([string]::IsNullOrEmpty($version)) { $version = $null }
    else { Assert-PlainText $version 96 }
    $two = Get-StableFileHash $Path (128MB) $one.bytes
    Assert-Condition ($two.sha256 -ceq $one.sha256 -and $two.stamp -eq $one.stamp)
    [ordered]@{ role=$Role; state='OBSERVED_FILE'; bytes=$one.bytes; sha256=$one.sha256;
      signature=$sig; version=$version; acl=$acl; nativeQualified=$false }
}
function Get-LiveObserver([string]$Role,[string]$Path) {
    $r = Get-FixedRole $Role $Path $true
    Assert-Condition ($r.state -ceq 'OBSERVED_FILE')
    Assert-Condition ($r.signature.status -ceq 'UNASSESSED_CHAIN_TRANSPORT_NOT_APPROVED')
    return $r
}
try {
    Assert-Condition ($args.Count -eq 0)
    Assert-Condition ([Environment]::Is64BitProcess -and $IsWindows)
    Assert-Condition ([Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq [Runtime.InteropServices.Architecture]::X64)
    Assert-Condition ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and $env:GITHUB_EVENT_NAME -ceq 'workflow_dispatch')
    Assert-Condition ($env:FLITZ_PUBLIC_REPOSITORY -ceq 'true' -and $env:GITHUB_RUN_ATTEMPT -ceq '1')
    Assert-Condition ($env:GITHUB_REF -ceq 'refs/heads/main' -and $env:GITHUB_SHA -cmatch '^[0-9a-f]{40}$')
    Assert-Condition ($env:GITHUB_WORKFLOW_SHA -ceq $env:GITHUB_SHA)
    Assert-Condition ($env:RUNNER_ENVIRONMENT -ceq 'github-hosted')
    Assert-Condition ($env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64')
    Assert-PlainText $env:ImageOS 64
    Assert-PlainText $env:ImageVersion 64
    Assert-Condition ($env:ImageOS -cmatch '^[A-Za-z0-9_.-]+$' -and $env:ImageVersion -cmatch '^[A-Za-z0-9_.-]+$')
    $script:Stage = 'controller-policy'
    $policy = [IO.Path]::Combine($PSScriptRoot,'lzma-seven-candidate-policy.json')
    $p = Get-StableFileHash $policy 65536 $PolicyCheckoutBytes
    Assert-Condition ($p.sha256 -ceq $PolicyCheckoutSha)
    $pf = [IO.FileStream]::new($policy,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try {
        Assert-Condition ($pf.Length -eq $PolicyCheckoutBytes)
        $body = [byte[]]::new($PolicyCheckoutBytes)
        $pf.ReadExactly($body,0,$body.Length)
        Assert-Condition ($pf.ReadByte() -eq -1)
        Assert-Condition ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)) -ceq $PolicyCheckoutSha)
    } finally { $pf.Dispose() }
    $encoding = [Text.UTF8Encoding]::new($false,$true)
    $checkoutText = $encoding.GetString($body)
    $lf = [string][char]10
    $crlf = [string][char]13 + $lf
    $canonical = $checkoutText.Replace($crlf,$lf)
    Assert-Condition ($canonical.Replace($lf,$crlf) -ceq $checkoutText)
    $canonicalBytes = $encoding.GetBytes($canonical)
    Assert-Condition ($canonicalBytes.Length -eq $PolicyBytes)
    Assert-Condition ([Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($canonicalBytes)) -ceq $PolicySha)
    $j = $canonical | ConvertFrom-Json -AsHashtable
    Assert-Condition ($j.schema -ceq 'flitz-native-candidate-policy/1' -and $j.scope -ceq 'LZMA_OWNED_STREAMS_R2_7')
    Assert-Condition ($j.repository -ceq 'strmt7/FlitzZip' -and $j.objectFormat -ceq 'sha1')
    Assert-Condition ($j.changes.Count -eq 7)
    Assert-Condition ($j.guard.phase -ceq 'WINDOWS_HOST_METADATA_ONLY')
    foreach ($k in @('candidateObjectCreation','candidateFetch','nativeToolExecution','nativeActorQualified',
                      'ordinaryTransportQualified','completeDescendantSupervision','nativeFixtureQualified',
                      'fullProductQualified','publicArtifactUpload')) {
        Assert-Condition ($j.guard[$k] -is [bool] -and !$j.guard[$k])
    }
    $script:Stage = 'live-observer'
    $self = [Diagnostics.Process]::GetCurrentProcess()
    try { $image=$self.MainModule.FileName } finally { $self.Dispose() }
    $sma = [System.Management.Automation.PSObject].Assembly.Location
    Assert-Condition ($image -is [string] -and $sma -is [string])
    Assert-Condition ($image -ieq 'C:\Program Files\PowerShell\7\pwsh.exe')
    Assert-Condition ($sma -ieq 'C:\Program Files\PowerShell\7\System.Management.Automation.dll')
    # Exact current process image and loaded assembly location metadata only.
    # This is not a signer-chain or loaded image page identity attestation.
    $live = @((Get-LiveObserver 'actual_loaded_pwsh' $image), (Get-LiveObserver 'actual_loaded_SMA' $sma))
    $script:Stage = 'fixed-role-metadata'
    $git = 'C:\Program Files\Git'
    $vs = 'C:\Program Files\Microsoft Visual Studio\18\Enterprise'
    $sdk = 'C:\Program Files (x86)\Windows Kits\10'
    $cm = 'C:\Program Files\CMake\bin'
    $msvc = [IO.Path]::Combine($vs,'VC\Tools\MSVC\14.52.37025\bin\Hostx64\x64')
    $vcbin = [IO.Path]::Combine($vs,'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin')
    $fixed = [ordered]@{
        git_cmd=@("$git\cmd\git.exe",$true)
        git_ucrt=@("$git\ucrt64\bin\git.exe",$true)
        git_ucrt_https=@("$git\ucrt64\libexec\git-core\git-remote-https.exe",$true)
        git_ucrt_https_bin=@("$git\ucrt64\bin\git-remote-https.exe",$true)
        git_mingw=@("$git\mingw64\bin\git.exe",$true)
        git_mingw_https=@("$git\mingw64\libexec\git-core\git-remote-https.exe",$true)
        git_mingw_https_bin=@("$git\mingw64\bin\git-remote-https.exe",$true)
        git_ca=@("$git\mingw64\etc\ssl\certs\ca-bundle.crt",$false)
        git_ucrt_ca=@("$git\ucrt64\etc\ssl\certs\ca-bundle.crt",$false)
        cmd_system=@('C:\Windows\System32\cmd.exe',$true)
        cl=@("$msvc\cl.exe",$true)
        link=@("$msvc\link.exe",$true)
        c1=@("$msvc\c1.dll",$true)
        c1xx=@("$msvc\c1xx.dll",$true)
        c2=@("$msvc\c2.dll",$true)
        mspdbcore=@("$msvc\mspdbcore.dll",$true)
        mspdbsrv=@("$msvc\mspdbsrv.exe",$true)
        msbuild=@("$vs\MSBuild\Current\Bin\amd64\MSBuild.exe",$true)
        msbuild_config=@("$vs\MSBuild\Current\Bin\amd64\MSBuild.exe.config",$false)
        vc_project_default=@("$vs\MSBuild\Microsoft\VC\v170\Microsoft.Cpp.Default.props",$false)
        vc_project_props=@("$vs\MSBuild\Microsoft\VC\v170\Microsoft.Cpp.props",$false)
        vc_project_targets=@("$vs\MSBuild\Microsoft\VC\v170\Microsoft.Cpp.targets",$false)
        sdk28000_rc=@("$sdk\bin\10.0.28000.0\x64\rc.exe",$true)
        sdk28000_rcdll=@("$sdk\bin\10.0.28000.0\x64\rcdll.dll",$true)
        sdk28000_mt=@("$sdk\bin\10.0.28000.0\x64\mt.exe",$true)
        sdk28000_windows_h=@("$sdk\Include\10.0.28000.0\um\Windows.h",$false)
        sdk28000_bcrypt_h=@("$sdk\Include\10.0.28000.0\shared\bcrypt.h",$false)
        sdk26100_rc=@("$sdk\bin\10.0.26100.0\x64\rc.exe",$true)
        sdk26100_rcdll=@("$sdk\bin\10.0.26100.0\x64\rcdll.dll",$true)
        sdk26100_mt=@("$sdk\bin\10.0.26100.0\x64\mt.exe",$true)
        sdk26100_windows_h=@("$sdk\Include\10.0.26100.0\um\Windows.h",$false)
        sdk26100_bcrypt_h=@("$sdk\Include\10.0.26100.0\shared\bcrypt.h",$false)
        cmake_standalone=@("$cm\cmake.exe",$true)
        ctest_standalone=@("$cm\ctest.exe",$true)
        cpack_standalone=@("$cm\cpack.exe",$true)
        cmake_vs=@("$vcbin\cmake.exe",$true)
        ctest_vs=@("$vcbin\ctest.exe",$true)
        cpack_vs=@("$vcbin\cpack.exe",$true)
    }
    Assert-Condition ($fixed.Count -eq 38)
    $rows = [Collections.Generic.List[object]]::new()
    foreach ($entry in $fixed.GetEnumerator()) {
        $script:Stage = 'fixed-role-' + $entry.Key
        $rows.Add((Get-FixedRole $entry.Key $entry.Value[0] $entry.Value[1]))
    }
    $script:Stage = 'retired-metadata'
    $liveAgain = @((Get-LiveObserver 'actual_loaded_pwsh' $image), (Get-LiveObserver 'actual_loaded_SMA' $sma))
    Assert-Condition (($live | ConvertTo-Json -Compress -Depth 8) -ceq ($liveAgain | ConvertTo-Json -Compress -Depth 8))
    $policyAgain=Get-StableFileHash $policy 65536 $PolicyCheckoutBytes
    Assert-Condition ($policyAgain.sha256 -ceq $PolicyCheckoutSha -and $policyAgain.stamp -eq $p.stamp)
    $out = [ordered]@{
        schema='flitz-native-candidate-host-metadata/1'
        state='METADATA_OBSERVED_NATIVE_HELD'
        sourceCommit=$env:GITHUB_SHA
        imageOS=$env:ImageOS
        imageVersion=$env:ImageVersion
        liveObserverMetadata=$live
        observerPathClass='PROGRAMFILES_POWERSHELL7_FIXED'
        observerSignatureChain='UNASSESSED_CHAIN_TRANSPORT_NOT_APPROVED'
        roleMetadata=$rows.ToArray()
        fixedRoles=38
        candidatePolicySHA256=$PolicySha
        candidatePolicyCheckoutSHA256=$PolicyCheckoutSha
        policyChanges=7
        candidateFetch=$false
        nativeToolExecution=$false
        fullActorQualified=$false
        signatureChainQualified=$false
        signatureChainTransportQualified=$false
        rightsQualified=$false
        storageAncestryTrust='UNASSESSED'
        completeProcessSupervisor='UNASSESSED'
        publicRawArtifactUpload=$false
    }
    # Fixed public role metadata only. No raw host paths, ACL principals,
    # credentials, environment dump, tool command output or candidate bytes.
    [Console]::WriteLine(($out | ConvertTo-Json -Compress -Depth 9))
    exit 0
} catch {
    [Console]::WriteLine('HOLD native_candidate_host_metadata stage='+$script:Stage)
    exit 78
}
