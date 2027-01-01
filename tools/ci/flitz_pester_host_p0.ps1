# Original source-only P0 trusted-host observation. No invocation on file load.
# The separate owner admits a genuine hosted Windows PowerShell 5.1 process,
# exact source bytes, bounded output and natural terminal. It never imports
# project modules, Pester, or the candidate PowerShell 7 process.
function Assert-P0Gate([bool]$Ok,[string]$Tag) {
    if (-not $Ok) {throw [System.InvalidOperationException]::new($Tag)}
}
function ConvertTo-P0Hex([byte[]]$Bytes) {
    return [BitConverter]::ToString($Bytes).Replace('-','').ToLowerInvariant()
}
function Get-P0Digest([byte[]]$Data) {
    $sha=[System.Security.Cryptography.SHA256]::Create()
    try {return (ConvertTo-P0Hex ($sha.ComputeHash($Data)))} finally {$sha.Dispose()}
}
function Assert-P0Path([string]$Path,[bool]$LastDirectory) {
    Assert-P0Gate ($Path -cmatch '^C:\\(?:[^\\/:*?"<>|]+\\)*[^\\/:*?"<>|]+$' -and $Path.Length -le 240) 'fixed-path'
    Assert-P0Gate ([System.IO.Path]::GetFullPath($Path) -ceq $Path) 'fixed-path-normal'
    Assert-P0Gate ([System.IO.DriveInfo]::new('C:\').DriveType -eq [System.IO.DriveType]::Fixed) 'fixed-drive'
    $parts=$Path.Substring(3).Split('\')
    $prefix='C:\'
    for ($i=-1;$i -lt $parts.Length;$i++) {
        if ($i -ge 0) {
            $part=$parts[$i]
            Assert-P0Gate ($part -cnotin @('.','..') -and -not $part.EndsWith('.') -and -not $part.EndsWith(' ')) 'fixed-component'
            $prefix=[System.IO.Path]::Combine($prefix,$part)
        }
        $attributes=[System.IO.File]::GetAttributes($prefix)
        Assert-P0Gate (($attributes -band [System.IO.FileAttributes]::ReparsePoint) -eq 0 -and
                 ($attributes -band [System.IO.FileAttributes]::Device) -eq 0) 'plain-path'
        $directory=($attributes -band [System.IO.FileAttributes]::Directory) -ne 0
        Assert-P0Gate ($directory -eq ($i -lt $parts.Length - 1 -or $LastDirectory)) 'plain-kind'
    }
}
function Get-P0Stamp([string]$Path) {
    Assert-P0Path $Path $false
    $info=[System.IO.FileInfo]::new($Path)
    $info.Refresh()
    Assert-P0Gate ($info.Exists -and $info.FullName -ceq $Path -and $info.Length -gt 0) 'file-metadata'
    return ,@([string]$info.Length,[string][int]$info.Attributes,
              [string]$info.CreationTimeUtc.Ticks,[string]$info.LastWriteTimeUtc.Ticks)
}
function Confirm-P0Stamp([string[]]$A,[string[]]$B) {
    Assert-P0Gate ($A.Length -eq $B.Length) 'stamp-count'
    for ($i=0;$i -lt $A.Length;$i++) {Assert-P0Gate ($A[$i] -ceq $B[$i]) 'stamp-change'}
}
function Read-P0Digest([System.IO.FileStream]$Stream,[long]$Length) {
    Assert-P0Gate ($Length -gt 0 -and $Length -le 67108864L -and $Stream.Length -eq $Length) 'held-extent'
    Assert-P0Gate ($Stream.Seek(0,[System.IO.SeekOrigin]::Begin) -eq 0) 'held-seek'
    $sha=[System.Security.Cryptography.SHA256]::Create()
    $buf=[byte[]]::new(65536)
    try {
        $left=$Length
        $calls=0
        while ($left -gt 0) {
            $want=[int][Math]::Min(65536L,$left)
            $got=$Stream.Read($buf,0,$want)
            $calls++
            Assert-P0Gate ($got -gt 0 -and $got -le $want -and $calls -le 4096) 'held-short'
            $null=$sha.TransformBlock($buf,0,$got,$buf,0)
            $left-=$got
        }
        Assert-P0Gate ($Stream.ReadByte() -eq -1 -and $Stream.Length -eq $Length -and $Stream.Position -eq $Length) 'held-eof'
        $null=$sha.TransformFinalBlock([byte[]]::new(0),0,0)
        return [ordered]@{sha256=(ConvertTo-P0Hex $sha.Hash);readCalls=$calls+1;bytes=$Length;eof=1}
    } finally {$sha.Dispose()}
}
function Get-P0Role([string]$Label,[string]$Path,[bool]$Signed,[bool]$NeedTimestamp,
                    [long]$ExpectedLength,[System.Management.Automation.CmdletInfo]$SignatureCommand) {
    Assert-P0Gate ($Label -cmatch '^[a-z0-9-]{1,48}$') 'role-label'
    $initial=Get-P0Stamp $Path
    $length=[long]$initial[0]
    Assert-P0Gate ($length -eq $ExpectedLength -and $length -le 67108864L) 'role-extent'
    $stream=[System.IO.FileStream]::new($Path,[System.IO.FileMode]::Open,[System.IO.FileAccess]::Read,
        [System.IO.FileShare]::Read,65536,[System.IO.FileOptions]::SequentialScan)
    try {
        Confirm-P0Stamp $initial (Get-P0Stamp $Path)
        $first=Read-P0Digest $stream $length
        $thumb='NONE';$leaf='NONE';$timestamp='NONE';$kind='DATA';$status='OBSERVED'
        if ($Label -ceq 'ps7-executable') {
            $versionInfo=[System.Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
            Assert-P0Gate ($versionInfo.ProductVersion -cmatch '^7\.6\.11(?:[.+][A-Za-z0-9.-]{1,128})?$') 'candidate-version-metadata'
        }
        if ($Signed) {
            # No certificate install, policy change, new binary or explicit network API.
            # The trusted Windows OS Authenticode engine may itself use network/cache.
            $found=@(& $SignatureCommand -LiteralPath $Path -ErrorAction Stop)
            Assert-P0Gate ($found.Count -eq 1) 'sig-count'
            $sig=$found[0]
            Assert-P0Gate ($sig.Status.ToString() -ceq 'Valid' -and $null -ne $sig.SignerCertificate -and
                     $sig.Path -ceq $Path) 'sig-status'
            $kind=$sig.SignatureType.ToString()
            Assert-P0Gate ($kind -cin @('Authenticode','Catalog')) 'sig-kind'
            $cert=$sig.SignerCertificate
            Assert-P0Gate ($cert.GetNameInfo([System.Security.Cryptography.X509Certificates.X509NameType]::SimpleName,$false) -ceq 'Microsoft Corporation') 'sig-publisher'
            $thumb=$cert.Thumbprint.ToUpperInvariant()
            Assert-P0Gate ($thumb -cmatch '^[A-F0-9]{40}$' -and $cert.RawData.Length -gt 0 -and $cert.RawData.Length -le 65536) 'sig-certificate'
            $leaf=Get-P0Digest $cert.RawData
            if ($null -ne $sig.TimeStamperCertificate) {
                $ts=$sig.TimeStamperCertificate.RawData
                Assert-P0Gate ($ts.Length -gt 0 -and $ts.Length -le 65536) 'sig-timestamp-extent'
                $timestamp=Get-P0Digest $ts
            }
            Assert-P0Gate (-not $NeedTimestamp -or $timestamp -cne 'NONE') 'sig-timestamp'
            $status='VALID_OS'
        }
        Confirm-P0Stamp $initial (Get-P0Stamp $Path)
        $second=Read-P0Digest $stream $length
        Assert-P0Gate ($first.sha256 -ceq $second.sha256 -and $first.bytes -eq $second.bytes -and
                 $first.eof -eq 1 -and $second.eof -eq 1) 'held-repeat'
        Confirm-P0Stamp $initial (Get-P0Stamp $Path)
    } finally {$stream.Dispose()}
    Confirm-P0Stamp $initial (Get-P0Stamp $Path)
    return [ordered]@{label=$Label;path=$Path;stamp=$initial;length=$length;sha256=$first.sha256;
        signed=$Signed;status=$status;signatureType=$kind;thumbprint=$thumb;leafSha256=$leaf;
        timestampSha256=$timestamp;readCalls=($first.readCalls+$second.readCalls);eof=2;knownClose=1}
}
function Invoke-FlitzPester590HostP0 {
    # This first substrate is the standard hosted Windows OS and inbox PowerShell,
    # not a self-certifying candidate. Never claim whole runtime or OS attestation.
    $ErrorActionPreference='Stop'
    $oldModulePath=$env:PSModulePath
    $oldAutoload=$PSModuleAutoLoadingPreference
    try {
        Assert-P0Gate ($PSVersionTable.PSEdition -ceq 'Desktop' -and $PSVersionTable.PSVersion.Major -eq 5 -and
                 $PSVersionTable.PSVersion.Minor -eq 1 -and [Environment]::Is64BitProcess) 'bootstrap-runtime'
        Assert-P0Gate ($env:GITHUB_ACTIONS -ceq 'true' -and $env:RUNNER_ENVIRONMENT -ceq 'github-hosted' -and
                 $env:RUNNER_OS -ceq 'Windows' -and $env:RUNNER_ARCH -ceq 'X64' -and
                 $env:GITHUB_EVENT_NAME -ceq 'push' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and
                 $env:GITHUB_ACTOR -ceq 'strmt7' -and $env:GITHUB_TRIGGERING_ACTOR -ceq 'strmt7' -and
                 $env:GITHUB_RUN_ATTEMPT -ceq '1') 'bootstrap-provider'
        $expectedRepoId=if ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip') {'1269047288'} elseif (
            $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzFS') {'1449269445'} elseif (
            $env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzRAM') {'1519938174'} else {throw [System.InvalidOperationException]::new('bootstrap-repo')}
        Assert-P0Gate ($env:GITHUB_REPOSITORY_ID -ceq $expectedRepoId -and $env:GITHUB_RUN_ID -cmatch '^[1-9][0-9]{0,31}$' -and
                 $env:GITHUB_SHA -cmatch '^[a-f0-9]{40}$' -and $env:GITHUB_WORKFLOW_SHA -ceq $env:GITHUB_SHA -and
                 $null -eq $env:GH_TOKEN -and $null -eq $env:GITHUB_TOKEN) 'bootstrap-event'
        Assert-P0Gate (@('20261213.363.1','20261213.394.1','20261213.340.1') -ccontains $env:ImageVersion) 'bootstrap-image'
        $image=if ($env:ImageVersion -ceq '20261213.394.1') {'win22'} elseif ($env:ImageVersion -ceq '20261213.340.1') {'win25-vs2026'} else {'win25'}
        Assert-P0Gate ($env:ImageOS -ceq $image) 'bootstrap-image-os'
        $inbox='C:\Windows\System32\WindowsPowerShell\v1.0'
        $process=[System.Diagnostics.Process]::GetCurrentProcess()
        try {
            Assert-P0Gate ($process.MainModule.FileName -ceq ($inbox+'\powershell.exe') -and $PSHOME -ceq $inbox) 'bootstrap-exe'
        } finally {$process.Dispose()}
        $argsSeen=[Environment]::GetCommandLineArgs()
        Assert-P0Gate ($argsSeen -ccontains '-NoProfile' -and $argsSeen -ccontains '-NonInteractive' -and
                 $argsSeen -ccontains '-File' -and -not ($argsSeen -icontains '-ExecutionPolicy')) 'bootstrap-args'
        Assert-P0Gate (@(Get-Module -Name Pester -All).Count -eq 0) 'bootstrap-no-pester'
        # Restrict the process-only module search to the existing inbox stock.
        # This is the explicit bootstrap trust base; its self-observation is not
        # an independent proof of the operating system.
        Assert-P0Path ($inbox+'\Modules') $true
        $env:PSModulePath=$inbox+'\Modules'
        $PSModuleAutoLoadingPreference='All'
        $cmds=@(Get-Command -Name 'Microsoft.PowerShell.Security\Get-AuthenticodeSignature' -CommandType Cmdlet -ErrorAction Stop)
        Assert-P0Gate ($cmds.Count -eq 1 -and $cmds[0] -is [System.Management.Automation.CmdletInfo]) 'bootstrap-command'
        $cmd=$cmds[0]
        Assert-P0Gate ($cmd.Source -ceq 'Microsoft.PowerShell.Security' -and
                 $cmd.ImplementingType.FullName -ceq 'Microsoft.PowerShell.Commands.GetAuthenticodeSignatureCommand') 'bootstrap-command-origin'
        $loc=$cmd.ImplementingType.Assembly.Location
        $fixedSecurity=@(
            ($inbox+'\Microsoft.PowerShell.Security.dll'),
            'C:\Windows\Microsoft.NET\assembly\GAC_MSIL\Microsoft.PowerShell.Security\v4.0_3.0.0.0__31bf3856ad364e35\Microsoft.PowerShell.Security.dll'
        )
        Assert-P0Gate ($fixedSecurity -ccontains $loc) 'bootstrap-security-location'
        $PSModuleAutoLoadingPreference='None'
        $candidate='C:\Program Files\PowerShell\7'
        # Finite initial candidate role set only; P1 must independently observe
        # loaded runtime/cmdlet/compile closure before native helper/Pester import.
        # No discovery of arbitrary candidate names or supplier access.
        $roles=@(
            @('inbox-powershell',($inbox+'\powershell.exe'),$true,$false),
            @('inbox-authenticode-cmdlet',$loc,$true,$false),
            @('ps7-executable',($candidate+'\pwsh.exe'),$true,$true),
            @('ps7-managed-entry',($candidate+'\pwsh.dll'),$true,$true),
            @('ps7-engine',($candidate+'\System.Management.Automation.dll'),$true,$true),
            @('ps7-security-cmdlets',($candidate+'\Microsoft.PowerShell.Security.dll'),$true,$true),
            @('ps7-utility-cmdlets',($candidate+'\Microsoft.PowerShell.Commands.Utility.dll'),$true,$true),
            @('ps7-management-cmdlets',($candidate+'\Microsoft.PowerShell.Commands.Management.dll'),$true,$true),
            @('ps7-hostfxr',($candidate+'\hostfxr.dll'),$true,$true),
            @('ps7-hostpolicy',($candidate+'\hostpolicy.dll'),$true,$true),
            @('ps7-coreclr',($candidate+'\coreclr.dll'),$true,$true),
            @('ps7-clrjit',($candidate+'\clrjit.dll'),$true,$true),
            @('ps7-corelib',($candidate+'\System.Private.CoreLib.dll'),$true,$true),
            @('ps7-roslyn',($candidate+'\Microsoft.CodeAnalysis.dll'),$true,$true),
            @('ps7-roslyn-csharp',($candidate+'\Microsoft.CodeAnalysis.CSharp.dll'),$true,$true),
            @('ps7-security-manifest',($candidate+'\Modules\Microsoft.PowerShell.Security\Microsoft.PowerShell.Security.psd1'),$true,$true),
            @('ps7-utility-manifest',($candidate+'\Modules\Microsoft.PowerShell.Utility\Microsoft.PowerShell.Utility.psd1'),$true,$true),
            @('ps7-management-manifest',($candidate+'\Modules\Microsoft.PowerShell.Management\Microsoft.PowerShell.Management.psd1'),$true,$true),
            @('ps7-deps',($candidate+'\pwsh.deps.json'),$false,$false),
            @('ps7-runtimeconfig',($candidate+'\pwsh.runtimeconfig.json'),$false,$false)
        )
        Assert-P0Gate ($roles.Count -eq 20) 'bootstrap-role-count'
        $seen=[System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        $stamps=[System.Collections.Generic.List[object]]::new()
        $sum=0L
        foreach ($role in $roles) {
            Assert-P0Gate ($role.Count -eq 4 -and $seen.Add([string]$role[1])) 'bootstrap-unique-role'
            $stamp=Get-P0Stamp ([string]$role[1])
            $size=[long]$stamp[0]
            Assert-P0Gate ($size -le 67108864L -and $sum -le 268435456L - $size) 'bootstrap-total-cap'
            $sum+=$size;$stamps.Add($stamp)
        }
        $results=[System.Collections.Generic.List[object]]::new()
        for ($i=0;$i -lt $roles.Count;$i++) {
            $role=$roles[$i]
            $row=Get-P0Role ([string]$role[0]) ([string]$role[1]) ([bool]$role[2]) ([bool]$role[3]) ([long]$stamps[$i][0]) $cmd
            Confirm-P0Stamp $stamps[$i] $row.stamp
            $results.Add($row)
        }
        for ($i=$roles.Count-1;$i -ge 0;$i--) {Confirm-P0Stamp $stamps[$i] (Get-P0Stamp ([string]$roles[$i][1]))}
        Assert-P0Gate (@(Get-Module -Name Pester -All).Count -eq 0 -and $results.Count -eq 20) 'bootstrap-no-pester-final'
        # Emit a complete finite scalar receipt only after every known close and
        # reverse name/metadata rejoin. No body, secret, arbitrary path or diagnostic.
        $lines=[System.Collections.Generic.List[string]]::new()
        foreach ($row in $results) {
            $lines.Add(('FLITZ_PS7_STOCK_ROLE label={0} bytes={1} sha256={2} signature={3} type={4} thumb={5} certsha256={6} timestampsha256={7} reads={8} eof=2 managed_close=1' -f
                $row.label,$row.length,$row.sha256,$row.status,$row.signatureType,$row.thumbprint,
                $row.leafSha256,$row.timestampSha256,$row.readCalls))
        }
        $lines.Add(('FLITZ_PS7_STOCK_P0 PASS roles=20 signed=18 data_only=2 bytes={0} image={1} image_os={2} managed_close=20 candidate_ps7_exec=NO pester=NO full_runtime=UNASSESSED native_file_id=SEPARATE os_bootstrap=TRUSTED_PROVIDER os_signature_network=UNASSESSED' -f
            $sum,$env:ImageVersion,$image))
        return [ordered]@{rc=0;lines=$lines.ToArray()}
    } catch {
        # No error text, raw signature values or partial success. An ambiguous
        # closure or unexpected roster has no next stage.
        return [ordered]@{rc=78;lines=[string[]]@('FLITZ_PS7_STOCK_P0 HOLD no_successor=YES')}
    } finally {
        $env:PSModulePath=$oldModulePath
        $PSModuleAutoLoadingPreference=$oldAutoload
    }
}
