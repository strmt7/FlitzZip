$script:state = [ordered]@{
    phase='AUTHORITY'; unknown=$false; fileReserved=$false; hashReserved=0; peReserved=$false
    file=$null; digestRaw=$null; digestGit1=$null; digestGit256=$null; buffer=$null; peBody=$null
    fileReads=0L; bytesRead=0L; namedBytes=0L; closeFiles=0; closeHashes=0; peParsed=0; peBytes=0L
    directories=0; roles=0; directoryHolds=0; roleOrdinal=0; markCalls=0
    start=[Diagnostics.Stopwatch]::StartNew()
}
function Assert-AbiStageATime {
    Need ($script:state.start.ElapsedMilliseconds -lt 120000L) 'TIME'
}
function Get-SidClass([string]$Sid) {
    if (Exact $Sid 'S-1-5-18') { return 'SYSTEM' }
    if (Exact $Sid 'S-1-5-32-544') { return 'ADMIN' }
    if (Exact $Sid 'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464') {
        return 'INSTALLER'
    }
    return 'OTHER'
}
function Get-StockMark([string]$Path, [bool]$Directory) {
    Assert-AbiStageATime
    Need ((Test-StockPath $Path) -and $script:state.markCalls -lt 1200) 'MARK_CAP'
    $script:state.markCalls++
    $item = Microsoft.PowerShell.Management\Get-Item -LiteralPath $Path -Force -ErrorAction Stop
    Need ($null -ne $item -and (Exact $item.FullName $Path) -and
        $item.PSIsContainer -eq $Directory) 'NAMED_KIND'
    $attributes = [long]$item.Attributes
    Need (($attributes -band 0x455640L) -eq 0L) 'NAMED_ATTR'
    if (!$Directory) {
        $link = $item.PSObject.Properties['LinkType']
        Need ($null -ne $link -and [string]::IsNullOrEmpty([string]$link.Value)) 'NAMED_ALIAS'
    }
    $acl = Microsoft.PowerShell.Security\Get-Acl -LiteralPath $Path -ErrorAction Stop
    $raw = $acl.GetSecurityDescriptorBinaryForm()
    Need ($raw -is [byte[]] -and $raw.Length -gt 0 -and $raw.Length -le 65536) 'ACL_EXTENT'
    $descriptor = [Security.AccessControl.RawSecurityDescriptor]::new($raw, 0)
    Need ($descriptor.BinaryLength -eq $raw.Length -and $null -ne $descriptor.Owner -and
        $null -ne $descriptor.DiscretionaryAcl -and $descriptor.DiscretionaryAcl.Count -le 128 -and
        ($descriptor.ControlFlags -band
            [Security.AccessControl.ControlFlags]::DiscretionaryAclPresent) -ne 0) 'ACL_SHAPE'
    $owner = $acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    Need (Exact $owner $descriptor.Owner.Value) 'ACL_OWNER_VIEW'
    $rules = $acl.GetAccessRules($true, $true, [Security.Principal.SecurityIdentifier])
    Need ($null -ne $rules -and $rules.Count -le 128) 'ACL_COUNT'
    $rawOther = 0; $projectedOther = 0; [long]$rawMask = 0; [long]$projectedMask = 0
    foreach ($ace in $descriptor.DiscretionaryAcl) {
        Need ($ace -is [Security.AccessControl.CommonAce] -and !$ace.IsCallback -and
            $null -ne $ace.SecurityIdentifier -and ([int]$ace.AceFlags -band 0xe0) -eq 0 -and
            $ace.AceQualifier -in @([Security.AccessControl.AceQualifier]::AccessAllowed,
                [Security.AccessControl.AceQualifier]::AccessDenied)) 'ACL_ACE'
        $allow = $ace.AceQualifier -eq [Security.AccessControl.AceQualifier]::AccessAllowed
        $inheritOnly = ($ace.AceFlags -band [Security.AccessControl.AceFlags]::InheritOnly) -ne 0
        $mask = [long]$ace.AccessMask -band 0xffffffffL
        if (!(Test-WriteMask $mask $allow $inheritOnly (Get-SidClass $ace.SecurityIdentifier.Value))) {
            $rawOther++; $rawMask = $rawMask -bor ($mask -band 0x500d0156L)
        }
    }
    foreach ($rule in $rules) {
        Need ($rule.IdentityReference -is [Security.Principal.SecurityIdentifier] -and
            $rule.AccessControlType -in @([Security.AccessControl.AccessControlType]::Allow,
                [Security.AccessControl.AccessControlType]::Deny)) 'ACL_RULE'
        $allow = $rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow
        $inheritOnly = ($rule.PropagationFlags -band
            [Security.AccessControl.PropagationFlags]::InheritOnly) -ne 0
        $mask = [long]$rule.FileSystemRights -band 0xffffffffL
        if (!(Test-WriteMask $mask $allow $inheritOnly (Get-SidClass $rule.IdentityReference.Value))) {
            $projectedOther++; $projectedMask = $projectedMask -bor ($mask -band 0x500d0156L)
        }
    }
    Need ($rawOther -eq $projectedOther -and $rawMask -eq $projectedMask) 'ACL_VIEW'
    $ownerClass = Get-SidClass $owner
    $length = -1L; $modified = [long]$item.LastWriteTimeUtc.Ticks
    if (!$Directory) { $length = [long]$item.Length }
    return [ordered]@{
        path = $item.FullName; attributes = $attributes; created = [long]$item.CreationTimeUtc.Ticks
        modified = $modified; bytes = $length; owner = $owner; acl = (Hex $raw)
        ownerClass = $ownerClass; other = $rawOther; mask = $rawMask
        fence = (($rawOther -eq 0) -and (Test-ExactMember $ownerClass @('SYSTEM', 'ADMIN', 'INSTALLER')))
    }
}
function Test-EqualMark($A, $B) {
    return ((Exact $A.path $B.path) -and $A.attributes -eq $B.attributes -and
        $A.created -eq $B.created -and $A.modified -eq $B.modified -and $A.bytes -eq $B.bytes -and
        (Exact $A.owner $B.owner) -and (Exact $A.acl $B.acl) -and
        (Exact $A.ownerClass $B.ownerClass) -and $A.other -eq $B.other -and
        $A.mask -eq $B.mask -and $A.fence -eq $B.fence)
}
function Get-StockChain([string]$Path) {
    Need ((Test-StockPath $Path) -and !(Exact $Path 'C:\')) 'CHAIN_PATH'
    $parts = $Path.Substring(3).Split('\')
    Need ($parts.Count -ge 1 -and $parts.Count -le 16) 'CHAIN_CAP'
    $result = [Collections.Generic.List[object]]::new(17)
    $prefix = 'C:\'
    $result.Add((Get-StockMark $prefix $true))
    foreach ($part in $parts) {
        $prefix = [IO.Path]::Combine($prefix, $part)
        $result.Add((Get-StockMark $prefix $true))
    }
    return ,$result.ToArray()
}
function Assert-StockChainRepeat($Before) {
    Need ($Before.Count -ge 2 -and $Before.Count -le 17) 'CHAIN_CAP'
    $after = Get-StockChain $Before[-1].path
    Need ($after.Count -eq $Before.Count) 'CHAIN_REPEAT'
    for ($i = 0; $i -lt $after.Count; $i++) {
        Need (Test-EqualMark $Before[$i] $after[$i]) 'CHAIN_REPEAT'
    }
}
function Get-AbiHostedCapacity {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    [long]$peakCpu = 0
    [long]$lowestFree = [long]::MaxValue
    for ($i = 0; $i -lt 2; $i++) {
        $cpu = @(CimCmdlets\Get-CimInstance -ClassName Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'" -OperationTimeoutSec 5 -ErrorAction Stop)
        $os = @(CimCmdlets\Get-CimInstance -ClassName Win32_OperatingSystem -OperationTimeoutSec 5 -ErrorAction Stop)
        Need ($clock.ElapsedMilliseconds -lt 24000L -and $cpu.Count -eq 1 -and $os.Count -eq 1 -and
            (Exact $cpu[0].Name '_Total') -and (Exact $os[0].BuildNumber '26100') -and
            $cpu[0].PercentProcessorTime -is [uint64] -and $cpu[0].PercentProcessorTime -le 40UL -and
            $os[0].FreePhysicalMemory -is [uint64] -and $os[0].TotalVisibleMemorySize -is [uint64] -and
            $os[0].FreePhysicalMemory -ge 4194304UL -and
            $os[0].FreePhysicalMemory -le $os[0].TotalVisibleMemorySize -and
            $os[0].TotalVisibleMemorySize -le [long]::MaxValue) 'HOST_RESOURCE'
        $peakCpu = [Math]::Max($peakCpu, [long]$cpu[0].PercentProcessorTime)
        $lowestFree = [Math]::Min($lowestFree, [long]$os[0].FreePhysicalMemory)
    }
    return [ordered]@{maxCpu=$peakCpu; freeKiB=$lowestFree}
}
function Read-AbiStockDigest([long]$Length, [bool]$Capture) {
    Assert-AbiStageATime
    Need ($script:state.unknown -and $script:state.fileReserved -and $null -ne $script:state.file -and
        $script:state.hashReserved -eq 0 -and $null -eq $script:state.digestRaw -and
        $null -eq $script:state.digestGit1 -and $null -eq $script:state.digestGit256 -and
        $null -eq $script:state.buffer -and $Length -gt 0L -and
        $Length -le (134217728L - $script:state.bytesRead)) 'HASH_CAP'
    if ($Capture) {
        Need (!$script:state.peReserved -and $null -eq $script:state.peBody -and
            $Length -le 12683576L) 'PE_BODY_CAP'
        $script:state.peReserved = $true
        $script:state.peBody = [byte[]]::new([int]$Length)
    }
    $script:state.hashReserved = 1
    $script:state.digestRaw = [Security.Cryptography.IncrementalHash]::CreateHash(
        [Security.Cryptography.HashAlgorithmName]::SHA256)
    $script:state.hashReserved = 2
    $script:state.digestGit1 = [Security.Cryptography.IncrementalHash]::CreateHash(
        [Security.Cryptography.HashAlgorithmName]::SHA1)
    $script:state.hashReserved = 3
    $script:state.digestGit256 = [Security.Cryptography.IncrementalHash]::CreateHash(
        [Security.Cryptography.HashAlgorithmName]::SHA256)
    Need ($script:state.digestRaw -is [Security.Cryptography.IncrementalHash] -and
        $script:state.digestGit1 -is [Security.Cryptography.IncrementalHash] -and
        $script:state.digestGit256 -is [Security.Cryptography.IncrementalHash] -and
        (-not [Object]::ReferenceEquals($script:state.digestRaw, $script:state.digestGit1)) -and
        (-not [Object]::ReferenceEquals($script:state.digestRaw, $script:state.digestGit256)) -and
        (-not [Object]::ReferenceEquals($script:state.digestGit1, $script:state.digestGit256))) 'HASH_OWNER'
    [byte[]]$head = [Text.Encoding]::ASCII.GetBytes(
        'blob ' + $Length.ToString([Globalization.CultureInfo]::InvariantCulture) + [char]0)
    Need ($head.Length -ge 7 -and $head.Length -le 32 -and $head[-1] -eq 0) 'HASH_FRAME'
    $script:state.digestGit1.AppendData($head)
    $script:state.digestGit256.AppendData($head)
    $script:state.buffer = [byte[]]::new(65536)
    $script:state.file.Position = 0L
    [long]$left = $Length
    [long]$at = 0
    while ($left -gt 0L) {
        Assert-AbiStageATime
        [int]$want = [int][Math]::Min(65536L, $left)
        [int]$got = $script:state.file.Read($script:state.buffer, 0, $want)
        Need ($got -gt 0 -and $got -le $want) 'FILE_READ'
        $script:state.digestRaw.AppendData($script:state.buffer, 0, $got)
        $script:state.digestGit1.AppendData($script:state.buffer, 0, $got)
        $script:state.digestGit256.AppendData($script:state.buffer, 0, $got)
        if ($Capture) {
            Need ($at -le $Length -and $got -le ($Length - $at)) 'PE_BODY_CAP'
            [Array]::Copy($script:state.buffer, 0, $script:state.peBody, [int]$at, $got)
        }
        $at += $got
        $left -= $got
    }
    Need ($at -eq $Length -and $script:state.file.ReadByte() -eq -1 -and
        $script:state.file.Position -eq $Length -and $script:state.file.Length -eq $Length) 'FILE_EOF'
    [byte[]]$h0 = $script:state.digestRaw.GetHashAndReset()
    [byte[]]$h1 = $script:state.digestGit1.GetHashAndReset()
    [byte[]]$h2 = $script:state.digestGit256.GetHashAndReset()
    Need ($h0.Length -eq 32 -and $h1.Length -eq 20 -and $h2.Length -eq 32) 'HASH_SHAPE'
    $pin = [ordered]@{sha256=[Convert]::ToHexString($h0).ToLowerInvariant();
        git1=[Convert]::ToHexString($h1).ToLowerInvariant();
        git256=[Convert]::ToHexString($h2).ToLowerInvariant()}
    $script:state.digestGit256.Dispose()
    $script:state.digestGit256 = $null
    $script:state.hashReserved = 2
    $script:state.closeHashes++
    $script:state.digestGit1.Dispose()
    $script:state.digestGit1 = $null
    $script:state.hashReserved = 1
    $script:state.closeHashes++
    $script:state.digestRaw.Dispose()
    $script:state.digestRaw = $null
    $script:state.hashReserved = 0
    $script:state.closeHashes++
    [Array]::Clear($script:state.buffer)
    $script:state.buffer = $null
    [Array]::Clear($head)
    $script:state.fileReads++
    $script:state.bytesRead += $Length
    return $pin
}
function Read-AbiFixedStock($Role) {
    Assert-AbiStageATime
    Need (!$script:state.unknown -and !$script:state.fileReserved -and
        $script:state.hashReserved -eq 0 -and !$script:state.peReserved -and
        $null -eq $script:state.peBody -and $null -eq $script:state.file) 'FILE_IDLE'
    $parent = [IO.Path]::GetDirectoryName($Role.path)
    $chain = Get-StockChain $parent
    Need ($chain[-1].fence) 'FILE_PARENT_ACL'
    $before = Get-StockMark $Role.path $false
    Need ($before.fence -and $before.bytes -gt 0L -and $before.bytes -le $Role.cap -and
        $before.bytes -le (66897869L - $script:state.namedBytes) -and
        (2L * $before.bytes) -le (134217728L - $script:state.bytesRead)) 'FILE_LEAF'
    $known = $Role.bytes -gt 0L
    Need ((!$known) -or ($Role.bytes -eq $before.bytes)) 'PRIOR_EXTENT'
    $capture = !(Exact $Role.peKind 'NONE')
    Need ((!$capture) -or ($known -and $before.bytes -le 12683576L)) 'PE_BODY_CAP'
    Assert-StockChainRepeat $chain
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $script:state.namedBytes += $before.bytes
    $script:state.fileReserved = $true
    $script:state.unknown = $true
    $script:state.file = [IO.File]::Open($Role.path, [IO.FileMode]::Open,
        [IO.FileAccess]::Read, [IO.FileShare]::Read)
    Need ($script:state.file -is [IO.FileStream] -and $script:state.file.CanRead -and
        !$script:state.file.CanWrite -and $script:state.file.CanSeek -and
        (Exact $script:state.file.Name $Role.path) -and
        $script:state.file.Length -eq $before.bytes) 'FILE_HELD'
    Assert-StockChainRepeat $chain
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $first = Read-AbiStockDigest $before.bytes $capture
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $second = Read-AbiStockDigest $before.bytes $false
    Need ((Exact $first.sha256 $second.sha256) -and (Exact $first.git1 $second.git1) -and
        (Exact $first.git256 $second.git256)) 'FILE_HASH_REPEAT'
    $versionMatch = $true
    if (!(Exact $Role.version '')) {
        $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($Role.path)
        $versionMatch = Exact $version.FileVersion $Role.version
    }
    Assert-StockChainRepeat $chain
    Need (Test-EqualMark $before (Get-StockMark $Role.path $false)) 'FILE_REPEAT'
    $script:state.file.Dispose()
    $script:state.file = $null
    $script:state.fileReserved = $false
    $script:state.closeFiles++
    $script:state.unknown = $false
    $pinMatch = $known -and $Role.bytes -eq $before.bytes -and (Exact $Role.sha $first.sha256)
    if (!(Exact $Role.git1 '')) {
        $pinMatch = $pinMatch -and (Exact $Role.git1 $first.git1) -and (Exact $Role.git256 $first.git256)
    }
    $script:state.roles++
    $pe = $null
    if ($capture) {
        Need ($script:state.peReserved -and $script:state.peBody -is [byte[]] -and
            $script:state.peBody.Length -eq $before.bytes -and !$script:state.fileReserved -and
            !$script:state.unknown -and $script:state.hashReserved -eq 0) 'PE_BODY_OWNER'
        try {
            Need ($pinMatch) 'PRIOR_PIN'
            Need ($versionMatch) 'PRIOR_VERSION'
            Need (Exact (Hex $script:state.peBody) $first.sha256) 'PE_BODY_HASH'
            Assert-AbiStageATime
            $pe = Read-AbiPeRecord $script:state.peBody (Exact $Role.peKind 'DLL')
            Assert-AbiStageATime
            $script:state.peParsed++
            $script:state.peBytes += $before.bytes
        } finally {
            # No file or digest owner remains. Pure metadata refusal has
            # no external owner cleanup, successor, or raw body output.
            [Array]::Clear($script:state.peBody)
            $script:state.peBody = $null
            $script:state.peReserved = $false
        }
    }
    return [ordered]@{role=$Role.role; bytes=$before.bytes; sha256=$first.sha256;
        git1=$first.git1; git256=$first.git256; oldPin=$known; pinMatch=$pinMatch;
        versionMatch=$versionMatch; closeKnown=$true; pe=$pe}
}
function Add-AbiPublicLine([Collections.Generic.List[string]]$lines, [string]$line, $budget) {
    Need ($lines.Count -lt 1317 -and $line.Length -gt 0 -and $line.Length -le 512 -and
        ($line.Length + 1L) -le (524288L - $budget.chars)) 'OUTPUT_CAP'
    $budget.chars += $line.Length + 1L
    $lines.Add($line)
}
try {
    Test-Neutral
    $e = [ordered]@{}
    foreach ($key in (Get-AuthorityNameList)) { $e.Add($key, [Environment]::GetEnvironmentVariable($key)) }
    Need (Test-HostedAuthority $e) 'EVENT_AUTHORITY'
    $roles = Get-AbiStockRoster
    $specs = Get-AbiStockDirectoryRoster
    $plan = Get-AbiStockPlan $roles $specs
    $script:state.phase = 'HOST'
    Assert-AbiStageATime
    Need ([Runtime.InteropServices.RuntimeInformation]::IsOSPlatform(
        [Runtime.InteropServices.OSPlatform]::Windows) -and
        [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -eq
            [Runtime.InteropServices.Architecture]::X64 -and
        [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture -eq
            [Runtime.InteropServices.Architecture]::X64 -and
        [Environment]::OSVersion.Version.Build -eq 26100 -and
        (Exact $PSVersionTable.PSEdition 'Core') -and
        (Exact ($PSVersionTable.PSVersion.ToString()) '7.6.11')) 'HOST_PROFILE'
    $ps = 'C:\Program Files\PowerShell\7'
    $smaPath = $ps + '\System.Management.Automation.dll'
    $loadedSma = [System.Management.Automation.PSObject].Assembly.Location
    Need ((Exact ([Environment]::ProcessPath) ($ps + '\pwsh.exe')) -and
        (Exact $loadedSma $smaPath)) 'HOST_RUNTIME'
    $capacity = Get-AbiHostedCapacity
    $drive = [IO.DriveInfo]::new('C')
    Need ($drive.IsReady -and $drive.DriveType -eq [IO.DriveType]::Fixed -and
        (Exact $drive.DriveFormat 'NTFS') -and $drive.AvailableFreeSpace -ge 2147483648L) 'HOST_VOLUME'
    $chains = [Collections.Generic.List[object]]::new(6)
    $dirRows = [Collections.Generic.List[object]]::new(6)
    $script:state.phase = 'DIRECTORIES'
    foreach ($spec in $specs) {
        $chain = Get-StockChain $spec.path
        Assert-StockChainRepeat $chain
        $last = $chain[-1]
        $chains.Add($chain)
        if (!$last.fence) { $script:state.directoryHolds++ }
        $dirRows.Add([ordered]@{role=$spec.role; nodes=$chain.Count; ownerClass=$last.ownerClass;
            otherAllows=$last.other; mask=('{0:x8}' -f $last.mask); strict=$last.fence; known=$true})
        $script:state.directories++
    }
    foreach ($chain in $chains) { Assert-StockChainRepeat $chain }
    Need ($script:state.directories -eq 6 -and $script:state.directoryHolds -eq 0) 'DIRECTORY_ACL'
    $script:state.phase = 'FILES'
    $rows = [Collections.Generic.List[object]]::new(26)
    foreach ($role in $roles) {
        $script:state.roleOrdinal++
        $observation = Read-AbiFixedStock $role
        $rows.Add($observation)
        Need ((!$observation.oldPin) -or $observation.pinMatch) 'PRIOR_PIN'
        Need ($observation.versionMatch) 'PRIOR_VERSION'
    }
    foreach ($chain in $chains) { Assert-StockChainRepeat $chain }
    Assert-AbiStageATime
    Need (!$script:state.unknown -and !$script:state.fileReserved -and
        $script:state.hashReserved -eq 0 -and !$script:state.peReserved -and
        $null -eq $script:state.file -and $null -eq $script:state.digestRaw -and
        $null -eq $script:state.digestGit1 -and $null -eq $script:state.digestGit256 -and
        $null -eq $script:state.buffer -and $null -eq $script:state.peBody -and
        $script:state.roles -eq 26 -and $script:state.fileReads -eq 52 -and
        $script:state.closeFiles -eq 26 -and $script:state.closeHashes -eq 156 -and
        $script:state.peParsed -eq 5 -and $script:state.peBytes -eq $plan.peBytes -and
        $script:state.markCalls -eq $plan.markCalls -and
        $script:state.bytesRead -eq (2L * $script:state.namedBytes) -and
        $script:state.bytesRead -le $plan.readBytes -and $script:state.namedBytes -le $plan.maxBytes) 'TERMINAL'
    $script:state.phase = 'RECEIPT'
    $lines = [Collections.Generic.List[string]]::new(1317)
    $budget = [ordered]@{chars=0L}
    foreach ($dir in $dirRows) {
        Add-AbiPublicLine $lines ('ZIP_ABI_STAGEA_DIRECTORY ' + ($dir | ConvertTo-Json -Depth 3 -Compress)) $budget
    }
    $digit = 0
    foreach ($row in $rows) {
        $digit++
        $file = [ordered]@{ordinal=$digit;role=$row.role;bytes=$row.bytes;sha256=$row.sha256;
            git1=$row.git1;git256=$row.git256;oldPin=$row.oldPin;pinMatch=$row.pinMatch;
            versionMatch=$row.versionMatch;closeKnown=$row.closeKnown}
        Add-AbiPublicLine $lines ('ZIP_ABI_STAGEA_ROLE ' + ($file | ConvertTo-Json -Depth 3 -Compress)) $budget
        if ($null -ne $row.pe) {
            $p = $row.pe
            $summary = [ordered]@{role=$row.role;machine=$p.machine;pe=$p.pe;dll=$p.dll;
                sections=$p.sections;imageBytes=$p.imageBytes;direct=$p.direct.Count;delay=$p.delay.Count;
                symbols=$p.totalSymbols;stringBytes=$p.stringBytes;symbolNames=$p.symbolNames;
                loader=$p.loader}
            Add-AbiPublicLine $lines ('ZIP_ABI_STAGEA_PE ' + ($summary | ConvertTo-Json -Depth 3 -Compress)) $budget
            foreach ($kind in @('direct','delay')) {
                $moduleOrdinal = 0
                foreach ($entry in $p[$kind]) {
                    $moduleOrdinal++
                    $module = [ordered]@{role=$row.role;table=$kind;ordinal=$moduleOrdinal;
                        name=$entry.name;named=$entry.named;ordinalImports=$entry.ordinal;count=$entry['count']}
                    if (Exact $kind 'delay') {
                        $module.Add('bound',$entry.bound)
                        $module.Add('unload',$entry.unload)
                        $module.Add('handleRaw',$entry.handleRaw)
                    }
                    Add-AbiPublicLine $lines ('ZIP_ABI_STAGEA_MODULE ' + ($module | ConvertTo-Json -Depth 3 -Compress)) $budget
                }
            }
        }
    }
    Need ($lines.Count -ge 42 -and $digit -eq 26) 'OUTPUT_CAP'
    Assert-AbiStageATime
    foreach ($line in $lines) { Write-Output $line }
    Write-Output ('ZIP_NATIVE_ABI_STAGEA_OBSERVED directories=6 roles=26 prior=19 new=7 passes=52 knownFile=26' +
        ' knownHash=156 pe=5 bodyBytes=' + $script:state.bytesRead + ' namedBytes=' + $script:state.namedBytes +
        ' peBytes=' + $script:state.peBytes + ' markCalls=' + $script:state.markCalls +
        ' maxCpu=' + $capacity.maxCpu + ' freeKiB=' + $capacity.freeKiB +
        ' fileIdentity=UNASSESSED effectiveAcl=UNASSESSED loader=UNASSESSED' +
        ' rights=UNASSESSED stageB=HOLD compile=0 writes=0')
    exit 0
} catch {
    $reason = $_.Exception.Message
    $reasons = @(
        'ACL_ACE','ACL_COUNT','ACL_EXTENT','ACL_OWNER_VIEW','ACL_RULE','ACL_SHAPE','ACL_VIEW',
        'CHAIN_CAP','CHAIN_PATH','CHAIN_REPEAT','DIRECTORY_ACL','EVENT_AUTHORITY',
        'FILE_EOF','FILE_HASH_REPEAT','FILE_HELD','FILE_IDLE','FILE_LEAF','FILE_PARENT_ACL',
        'FILE_READ','FILE_REPEAT','HASH_CAP','HASH_SHAPE','HASH_FRAME','HASH_OWNER','HOST_PROFILE',
        'HOST_RESOURCE','HOST_RUNTIME','HOST_VOLUME','KAT_ACL','KAT_AUTH','KAT_COUNT','KAT_PATH',
        'MARK_CAP','NAMED_ALIAS','NAMED_ATTR','NAMED_KIND','PRIOR_EXTENT','PRIOR_PIN','PRIOR_VERSION',
        'ROLE_COUNT','ROLE_DIR','ROLE_SHAPE','ROLE_ROSTER','ROLE_PATH','ROLE_ALIAS','ROLE_PIN',
        'ROLE_PE_KIND','ROLE_TOTAL','PE_BODY_CAP','PE_BODY_OWNER','PE_BODY_HASH','PE_EXTENT',
        'PE_MZ','PE_OFFSET','PE_MACHINE','PE_PROFILE','PE_IMAGE','PE_SECTION_VIRTUAL','PE_SECTION_RAW',
        'PE_SECTION_ALIAS','PE_DIRECTORY_PAIR','PE_DIRECTORY_PROFILE','PE_DIRECTORY_ALIAS','PE_WORK',
        'IMPORT_GEOMETRY','IMPORT_TERMINATOR','IMPORT_DESCRIPTOR','IMPORT_MODULE',
        'IMPORT_MODULE_DUPLICATE','IMPORT_THUNK','IMPORT_SYMBOL','IMPORT_IAT','IMPORT_IAT_DIRECTORY',
        'DELAY_GEOMETRY','DELAY_TERMINATOR','DELAY_DESCRIPTOR','DELAY_MODULE','DELAY_MODULE_DUPLICATE',
        'DELAY_HANDLE','DELAY_THUNK','DELAY_SYMBOL','DELAY_IAT','DELAY_AUX','TERMINAL','TIME','OUTPUT_CAP'
    )
    if (!(Test-ExactMember $reason $reasons)) { $reason = 'MANAGED_UNKNOWN' }
    $unknown = $script:state.unknown -or $script:state.fileReserved -or
        ($script:state.hashReserved -gt 0) -or $script:state.peReserved
    Write-Output ('ZIP_NATIVE_ABI_STAGEA_HOLD phase=' + $script:state.phase + ' reason=' + $reason +
        ' roleOrdinal=' + $script:state.roleOrdinal + ' directories=' + $script:state.directories +
        ' roles=' + $script:state.roles + ' passes=' + $script:state.fileReads +
        ' knownFile=' + $script:state.closeFiles + ' knownHash=' + $script:state.closeHashes +
        ' pe=' + $script:state.peParsed + ' unknown=' + [int]$unknown + ' compile=0 writes=0')
    if ($unknown) { exit 79 }
    exit 78
}
