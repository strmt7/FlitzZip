# Original fixed hosted stock CPython metadata census. No Python execution, import,
# loader, acquisition, compiler, signing, network, or stock-body export.
# Managed path/stream/ACL observation only, not native FileId or loader closure.
[CmdletBinding()]
param()

Microsoft.PowerShell.Core\Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$Root = 'C:\hostedtoolcache\windows\Python\3.14.11\x64'
$FileCap = 64MB
$AggregateCap = 256MB
$EntryCap = 16384
$RoleCap = 8192
$DepthCap = 24
$BodyCap = 4MB
$RejectAttributes = 0x451640
$TrustedOwners = @(
    'S-1-5-18',
    'S-1-5-32-544',
    'S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464'
)
$script:State = [ordered]@{
    status = 'HOLD_STOCK_PYTHON_METADATA'
    phase = 'fixed-run'
    predicate = $null
    pendingOrdinal = -1
    pendingRelativeRole = $null
    pendingAttributes = $null
    pendingForbiddenMask = $null
    pendingWouldExcludeDirectory = $null
    metadataSubphase = $null
    image = '20261213.340.1'
    stockRoot = $Root
    metadataOnly = $true
    pythonExecution = 'NO'
    compiler = 'NO'
    acquisition = 'NO'
    provider = 'NO'
    loader = 'NO'
    rights = 'UNASSESSED'
    nativeFileId = 'UNASSESSED'
    hardlinkTopology = 'UNASSESSED'
    completeImportClosure = 'UNASSESSED'
    effectiveAccess = 'UNASSESSED'
}
$Utf8 = [Text.UTF8Encoding]::new($false, $true)
$script:FirstUnprotected = $null

function Assert-CensusPredicate([bool]$Condition, [string]$Reason) {
    if (!$Condition) {
        $script:State.predicate = $Reason
        throw [InvalidOperationException]::new('fixed census predicate')
    }
}

function Get-CensusSha([byte[]]$Body) {
    return [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Body)).ToLowerInvariant()
}

function Convert-CensusJson($Value) {
    return [System.Text.Json.JsonSerializer]::Serialize([object]$Value, $Value.GetType(), [System.Text.Json.JsonSerializerOptions]::new())
}

function Get-CensusStamp([IO.FileSystemInfo]$Info) {
    $Info.Refresh()
    Assert-CensusPredicate ($Info.Exists -and (([int]$Info.Attributes -band $RejectAttributes) -eq 0) -and $null -eq $Info.LinkTarget) 'ordinary present object'
    $Directory = $Info -is [IO.DirectoryInfo]
    Assert-CensusPredicate ((($Info.Attributes -band [IO.FileAttributes]::Directory) -ne 0) -eq $Directory) 'ordinary object kind'
    $Length = if ($Directory) { -1L } else { [long]$Info.Length }
    return [ordered]@{
        attributes = [int]$Info.Attributes
        length = $Length
        creationUtc = $Info.CreationTimeUtc.Ticks
        lastWriteUtc = $Info.LastWriteTimeUtc.Ticks
    }
}

function Get-CensusAccess([IO.FileSystemInfo]$Info, [bool]$Directory, [string]$Role) {
    $Acl = [IO.FileSystemAclExtensions]::GetAccessControl($Info)
    $Owner = $Acl.GetOwner([Security.Principal.SecurityIdentifier]).Value
    $Rules = $Acl.GetAccessRules($true, $true, [Security.Principal.SecurityIdentifier])
    Assert-CensusPredicate ($Rules.Count -gt 0 -and $Rules.Count -le 128) 'bounded ordinary stock ACL'
    $Raw = [Security.AccessControl.RawSecurityDescriptor]::new($Acl.GetSecurityDescriptorBinaryForm(), 0)
    Assert-CensusPredicate ($null -ne $Raw.Owner -and $Raw.Owner.Value -ceq $Owner -and ($Raw.ControlFlags -band [Security.AccessControl.ControlFlags]::DiscretionaryAclPresent) -ne 0 -and $null -ne $Raw.DiscretionaryAcl -and $Raw.DiscretionaryAcl.Count -le 128) 'bounded present stock DACL'
    $Protected = $Owner -cin $TrustedOwners
    $First = $null
    for ($Ordinal = 0; $Ordinal -lt $Rules.Count; $Ordinal++) {
        $Rule = $Rules[$Ordinal]
        if ($Rule.AccessControlType -eq [Security.AccessControl.AccessControlType]::Allow -and $Rule.IdentityReference.Value -cnotin $TrustedOwners) {
            $Mask = [long]$Rule.FileSystemRights -band 0x500d0156L
            if ($Mask -ne 0) {
                $Protected = $false
                if ($null -eq $First) {
                    $Sid = $Rule.IdentityReference.Value
                    $Category = if ($Sid -ceq 'S-1-3-0') { 'CREATOR_OWNER' }
                    elseif ($Sid -ceq 'S-1-3-1') { 'CREATOR_GROUP' }
                    elseif ($Sid -ceq 'S-1-5-32-545') { 'BUILTIN_USERS' }
                    elseif ($Sid -ceq 'S-1-5-11') { 'AUTHENTICATED_USERS' }
                    elseif ($Sid -ceq 'S-1-1-0') { 'EVERYONE' }
                    else { 'OTHER_NON_STOCK' }
                    $First = [ordered]@{
                        ordinal = $Ordinal
                        category = $Category
                        mask = $Mask
                        inherited = [bool]$Rule.IsInherited
                        inheritanceFlags = [int]$Rule.InheritanceFlags
                        propagationFlags = [int]$Rule.PropagationFlags
                    }
                }
            }
        }
    }
    # Reject unclassified/conditional ACE forms rather than letting an access
    # rule projection hide a raw ACL entry. No inherited creator exception.
    foreach ($Ace in $Raw.DiscretionaryAcl) {
        if ($Ace -isnot [Security.AccessControl.CommonAce] -or $Ace.IsCallback -or $Ace.AceQualifier -notin @([Security.AccessControl.AceQualifier]::AccessAllowed, [Security.AccessControl.AceQualifier]::AccessDenied)) {
            $Protected = $false
            if ($null -eq $First) { $First = [ordered]@{ category = 'UNCLASSIFIED_RAW_ACE' } }
            continue
        }
        if ($Ace.AceQualifier -eq [Security.AccessControl.AceQualifier]::AccessAllowed -and $Ace.SecurityIdentifier.Value -cnotin $TrustedOwners -and ([long]$Ace.AccessMask -band 0x500d0156L) -ne 0) {
            $Protected = $false
            if ($null -eq $First) { $First = [ordered]@{ category = 'RAW_NONSTOCK_WRITE' } }
        }
    }
    if (!$Protected -and $null -eq $script:FirstUnprotected) {
        $script:FirstUnprotected = [ordered]@{
            role = $Role
            directory = $Directory
            trustedOwner = ($Owner -cin $TrustedOwners)
            ruleCount = $Rules.Count
            firstNonStock = $First
        }
    }
    $Sections = [Security.AccessControl.AccessControlSections]::Owner -bor [Security.AccessControl.AccessControlSections]::Group -bor [Security.AccessControl.AccessControlSections]::Access
    $Sddl = $Acl.GetSecurityDescriptorSddlForm($Sections)
    $OwnerRole = if ($Owner -cin $TrustedOwners) { $Owner } else { 'UNASSESSED_NONSTOCK_OWNER' }
    return [ordered]@{
        owner = $OwnerRole
        sddlSha256 = Get-CensusSha ($Utf8.GetBytes($Sddl))
        binaryAclSha256 = Get-CensusSha ($Acl.GetSecurityDescriptorBinaryForm())
        ruleCount = $Rules.Count
        protected = $Protected
    }
}

function Get-CensusDirectory([string]$Path, [string]$Role) {
    $Info = [IO.DirectoryInfo]::new($Path)
    $Before = Get-CensusStamp $Info
    $Access = Get-CensusAccess $Info $true $Role
    $After = Get-CensusStamp $Info
    Assert-CensusPredicate ((Convert-CensusJson $Before) -ceq (Convert-CensusJson $After)) 'directory stamp repeat'
    return [ordered]@{ role = $Role; stamp = $Before; access = $Access }
}

function Assert-CensusAncestor([string]$Directory) {
    $Current = [IO.DirectoryInfo]::new($Directory)
    $Depth = 0
    while ($null -ne $Current) {
        Assert-CensusPredicate (++$Depth -le 32) 'ordinary ancestor depth'
        $null = Get-CensusStamp $Current
        $Current = $Current.Parent
    }
}

function Get-CensusHash([IO.FileStream]$Stream, [long]$Length) {
    Assert-CensusPredicate ($Length -ge 0 -and $Stream.Length -eq $Length) 'held body extent'
    $null = $Stream.Seek(0, [IO.SeekOrigin]::Begin)
    $Hash = [Security.Cryptography.IncrementalHash]::CreateHash([Security.Cryptography.HashAlgorithmName]::SHA256)
    try {
        $Buffer = [byte[]]::new(65536)
        $Remaining = $Length
        while ($Remaining -gt 0) {
            $Want = [int][Math]::Min($Remaining, $Buffer.Length)
            $Count = $Stream.Read($Buffer, 0, $Want)
            Assert-CensusPredicate ($Count -gt 0 -and $Count -le $Want) 'exact held body read'
            $Hash.AppendData($Buffer, 0, $Count)
            $Remaining -= $Count
        }
        Assert-CensusPredicate ($Stream.ReadByte() -eq -1 -and $Stream.Length -eq $Length -and $Stream.Position -eq $Length) 'exact held body EOF'
        return [Convert]::ToHexString($Hash.GetHashAndReset()).ToLowerInvariant()
    }
    finally { $Hash.Dispose() }
}

function Get-CensusPeHeader([IO.FileStream]$Stream, [long]$Length, [bool]$Dll) {
    Assert-CensusPredicate ($Length -ge 128) 'mandatory PE body extent'
    $null = $Stream.Seek(0, [IO.SeekOrigin]::Begin)
    $Dos = [byte[]]::new(64)
    $Stream.ReadExactly($Dos, 0, $Dos.Length)
    Assert-CensusPredicate ($Dos[0] -eq 77 -and $Dos[1] -eq 90) 'mandatory DOS signature'
    $Offset = [BitConverter]::ToUInt32($Dos, 60)
    Assert-CensusPredicate ($Offset -ge 64 -and $Offset -le 1MB -and $Offset -le $Length - 26) 'mandatory PE offset'
    $null = $Stream.Seek($Offset, [IO.SeekOrigin]::Begin)
    $Header = [byte[]]::new(26)
    $Stream.ReadExactly($Header, 0, $Header.Length)
    $Machine = [BitConverter]::ToUInt16($Header, 4)
    $Sections = [BitConverter]::ToUInt16($Header, 6)
    $Optional = [BitConverter]::ToUInt16($Header, 20)
    $Flags = [BitConverter]::ToUInt16($Header, 22)
    $Magic = [BitConverter]::ToUInt16($Header, 24)
    Assert-CensusPredicate ([BitConverter]::ToUInt32($Header, 0) -eq 0x4550 -and $Machine -eq 0x8664 -and $Sections -gt 0 -and $Sections -le 96 -and $Optional -ge 2 -and $Optional -le $Length - $Offset - 24 -and $Magic -eq 0x20b -and ((($Flags -band 0x2000) -ne 0) -eq $Dll) -and ($Flags -band 2) -ne 0) 'mandatory nominal AMD64 PE32 plus header'
    return [ordered]@{ machine = $Machine; sections = $Sections; magic = $Magic; dll = $Dll }
}

function Get-CensusFile([string]$Path, [string]$Role, [long]$Length) {
    $Info = [IO.FileInfo]::new($Path)
    Assert-CensusAncestor $Info.DirectoryName
    $Before = Get-CensusStamp $Info
    Assert-CensusPredicate ($Before.length -eq $Length) 'selected extent before open'
    $Access = Get-CensusAccess $Info $false $Role
    $Stream = [IO.FileStream]::new($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        $Hash = Get-CensusHash $Stream $Length
        $Pe = $null
        if ($Role -ceq 'python.exe' -or $Role -ceq 'python314.dll') {
            $Pe = Get-CensusPeHeader $Stream $Length ($Role -ceq 'python314.dll')
        }
        Assert-CensusAncestor $Info.DirectoryName
        $After = Get-CensusStamp $Info
        $AccessAfter = Get-CensusAccess $Info $false $Role
        Assert-CensusPredicate ((Convert-CensusJson $Before) -ceq (Convert-CensusJson $After) -and (Convert-CensusJson $Access) -ceq (Convert-CensusJson $AccessAfter)) 'named stock stamp and ACL repeat'
        Assert-CensusPredicate ((Get-CensusHash $Stream $Length) -ceq $Hash) 'same held full body repeat'
        Assert-CensusAncestor $Info.DirectoryName
        Assert-CensusPredicate ((Convert-CensusJson (Get-CensusStamp $Info)) -ceq (Convert-CensusJson $Before) -and (Convert-CensusJson (Get-CensusAccess $Info $false $Role)) -ceq (Convert-CensusJson $Access)) 'final named stock repeat'
        return [ordered]@{ role = $Role; stamp = $Before; access = $Access; sha256 = $Hash; nominalPe = $Pe }
    }
    finally { $Stream.Dispose() }
}

function Assert-CensusName([string]$Name) {
    Assert-CensusPredicate ($Name.Length -gt 0 -and $Name.Length -le 120 -and $Name -cmatch '\A[A-Za-z0-9._+() -]+\z' -and !$Name.EndsWith('.') -and !$Name.EndsWith(' ') -and !$Name.StartsWith(' ') -and $Name -cnotin @('.', '..') -and $Name -notmatch '^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\.|$)') 'bounded ordinary ASCII role component'
}

function Get-CensusKey($Map) {
    $Keys = [string[]]@($Map.Keys)
    [Array]::Sort($Keys, [StringComparer]::Ordinal)
    return $Keys
}

function Get-CensusTraversal([bool]$Repeat, $Previous) {
    $Files = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    $Dirs = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    $Excluded = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    $Aliases = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::Ordinal)
    $Seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $Stack = [Collections.Generic.Stack[object]]::new()
    $Stack.Push([ordered]@{ path = $Root; role = ''; depth = 0 })
    $Entries = 0
    $Aggregate = 0L
    while ($Stack.Count -gt 0) {
        $Pending = $Stack.Pop()
        Assert-CensusPredicate ($Pending.depth -le $DepthCap) 'bounded selected traversal depth'
        Assert-CensusAncestor $Pending.path
        $Directory = Get-CensusDirectory $Pending.path $Pending.role
        if ($Repeat) {
            Assert-CensusPredicate ($Previous.dirs.ContainsKey($Pending.role) -and (Convert-CensusJson $Directory) -ceq (Convert-CensusJson $Previous.dirs[$Pending.role])) 'selected directory roster repeat'
        }
        $Dirs.Add($Pending.role, $Directory)
        # Incremental enumerator; only finite selected branches are visited.
        foreach ($Path in [IO.Directory]::EnumerateFileSystemEntries($Pending.path)) {
            Assert-CensusPredicate (++$Entries -le $EntryCap) 'bounded selected entry count'
            $script:State.pendingOrdinal = $Entries - 1
            $script:State.pendingRelativeRole = $null
            $script:State.pendingAttributes = $null
            $script:State.pendingForbiddenMask = $null
            $script:State.pendingWouldExcludeDirectory = $null
            $Name = [IO.Path]::GetFileName($Path)
            Assert-CensusName $Name
            $Role = if ($Pending.role.Length -eq 0) { $Name } else { $Pending.role + '/' + $Name }
            Assert-CensusPredicate ($Role.Length -le 1024 -and $Seen.Add($Role) -and $Path -ceq [IO.Path]::Combine($Pending.path, $Name)) 'exact unique selected role'
            $script:State.pendingRelativeRole = $Role
            Assert-CensusAncestor $Pending.path
            $Attributes = [IO.File]::GetAttributes($Path)
            # Diagnostic of the same ordinary attribute predicate only.
            # A would-be excluded directory is NOT exempted from this gate.
            $script:State.pendingAttributes = [int]$Attributes
            $script:State.pendingForbiddenMask = [int]$Attributes -band $RejectAttributes
            $script:State.pendingWouldExcludeDirectory = (($Attributes -band [IO.FileAttributes]::Directory) -ne 0) -and (
                ($Pending.depth -eq 0 -and $Name -cnotin @('Lib', 'DLLs')) -or $Role -ceq 'Lib/site-packages')
            # The exact actions/python-versions 3.14.11 package source plans
            # this extra launcher alias (win-setup-template.ps1 line 153).
            # Actual 0090 observed only attributes 0x420, not tag or target.
            # The dormant qualification selects absolute python.exe instead.
            # No LinkTarget, stream, canonicalization, target or ACL query on
            # this exact non-selected role; every other ordinary gate remains.
            if ($Pending.depth -eq 0 -and $Name -ieq 'python3.exe') {
                Assert-CensusPredicate ($Name -ceq 'python3.exe' -and $Role -ceq 'python3.exe' -and [int]$Attributes -eq 0x420) 'fixed nonselected launcher alias attributes'
                $Alias = [ordered]@{
                    role = 'python3.exe'
                    attributes = 0x420
                    disposition = 'NONSELECTED_REPARSE_METADATA_ONLY'
                }
                Assert-CensusAncestor $Pending.path
                Assert-CensusPredicate ([int][IO.File]::GetAttributes($Path) -eq 0x420) 'fixed nonselected launcher alias repeat'
                if ($Repeat) {
                    Assert-CensusPredicate ($Previous.aliases.ContainsKey($Role) -and (Convert-CensusJson $Alias) -ceq (Convert-CensusJson $Previous.aliases[$Role])) 'fixed nonselected launcher alias roster repeat'
                }
                $Aliases.Add($Role, $Alias)
                continue
            }
            Assert-CensusPredicate (([int]$Attributes -band $RejectAttributes) -eq 0) 'ordinary selected entry attributes'
            if (($Attributes -band [IO.FileAttributes]::Directory) -ne 0) {
                $Skip = ($Pending.depth -eq 0 -and $Name -cnotin @('Lib', 'DLLs')) -or $Role -ceq 'Lib/site-packages'
                if ($Skip) {
                    $ExcludedRole = [ordered]@{ role = $Role; stamp = Get-CensusStamp ([IO.DirectoryInfo]::new($Path)) }
                    if ($Repeat) {
                        Assert-CensusPredicate ($Previous.excluded.ContainsKey($Role) -and (Convert-CensusJson $ExcludedRole) -ceq (Convert-CensusJson $Previous.excluded[$Role])) 'excluded directory metadata repeat'
                    }
                    Assert-CensusPredicate ((Convert-CensusJson (Get-CensusStamp ([IO.DirectoryInfo]::new($Path)))) -ceq (Convert-CensusJson $ExcludedRole.stamp)) 'excluded directory stamp repeat'
                    $Excluded.Add($Role, $ExcludedRole)
                }
                else {
                    $Stack.Push([ordered]@{ path = $Path; role = $Role; depth = $Pending.depth + 1 })
                }
                continue
            }
            Assert-CensusPredicate ($Files.Count -lt $RoleCap) 'bounded selected file count'
            $Stamp = Get-CensusStamp ([IO.FileInfo]::new($Path))
            $Length = [long]$Stamp.length
            Assert-CensusPredicate ($Length -ge 0 -and $Length -le $FileCap -and $Length -le $AggregateCap - $Aggregate) 'bounded selected body reservation'
            $Aggregate += $Length
            if ($Repeat) {
                Assert-CensusPredicate ($Previous.files.ContainsKey($Role) -and $Previous.files[$Role].stamp.length -eq $Length) 'selected file role extent repeat'
            }
            $File = Get-CensusFile $Path $Role $Length
            if ($Repeat) {
                Assert-CensusPredicate ((Convert-CensusJson $File) -ceq (Convert-CensusJson $Previous.files[$Role])) 'selected file body metadata repeat'
            }
            $Files.Add($Role, $File)
        }
        Assert-CensusPredicate ((Convert-CensusJson (Get-CensusDirectory $Pending.path $Pending.role)) -ceq (Convert-CensusJson $Directory)) 'directory after traversal repeat'
    }
    Assert-CensusPredicate ($Aliases.Count -eq 1 -and $Aliases.ContainsKey('python3.exe')) 'fixed nonselected launcher alias present'
    if ($Repeat) {
        Assert-CensusPredicate ($Previous.entries -eq $Entries -and $Previous.aggregate -eq $Aggregate -and $Previous.files.Count -eq $Files.Count -and $Previous.dirs.Count -eq $Dirs.Count -and $Previous.excluded.Count -eq $Excluded.Count -and $Previous.aliases.Count -eq $Aliases.Count) 'complete finite roster repeat'
    }
    return [ordered]@{ files = $Files; dirs = $Dirs; excluded = $Excluded; aliases = $Aliases; entries = $Entries; aggregate = $Aggregate }
}

function Get-CensusPublicDirectory($Directory) {
    return [ordered]@{
        role = $Directory.role
        owner = $Directory.access.owner
        aclSha256 = $Directory.access.sddlSha256
        protected = $Directory.access.protected
    }
}

function Get-CensusPublicFile($File) {
    return [ordered]@{
        role = $File.role
        bytes = $File.stamp.length
        sha256 = $File.sha256
        owner = $File.access.owner
        aclSha256 = $File.access.sddlSha256
        protected = $File.access.protected
        nominalPe = $File.nominalPe
    }
}

function Get-CensusAncestorRoster {
    $Current = [IO.DirectoryInfo]::new($Root)
    $Rows = [Collections.Generic.List[object]]::new()
    $Ordinal = 0
    while ($null -ne $Current) {
        $Rows.Add((Get-CensusDirectory $Current.FullName ('ancestor-' + $Ordinal)))
        Assert-CensusPredicate (++$Ordinal -le 8) 'bounded fixed ancestor roster'
        $Current = $Current.Parent
    }
    Assert-CensusPredicate ($Rows.Count -eq 6) 'exact fixed root depth'
    return $Rows.ToArray()
}

function Get-CensusPathPresence([string]$Path) {
    $Parent = [IO.Path]::GetDirectoryName($Path)
    Assert-CensusAncestor $Parent
    try { $Attributes = [IO.File]::GetAttributes($Path) }
    catch [IO.FileNotFoundException] { return $false }
    catch [IO.DirectoryNotFoundException] { throw [InvalidOperationException]::new('fixed parent disappeared') }
    Assert-CensusPredicate (([int]$Attributes -band $RejectAttributes) -eq 0) 'ordinary path configuration entry'
    return $true
}

try {
    Assert-CensusPredicate ($PSVersionTable.PSVersion.ToString() -ceq '7.6.11' -and $env:ImageOS -ceq 'win25-vs2026' -and $env:ImageVersion -ceq '20261213.340.1' -and $env:RUNNER_ARCH -ceq 'X64' -and $env:RUNNER_TOOL_CACHE -ceq 'C:\hostedtoolcache\windows') 'fixed hosted stock image'
    Assert-CensusPredicate ($env:GITHUB_REPOSITORY -ceq 'strmt7/FlitzZip' -and $env:GITHUB_REF -ceq 'refs/heads/main' -and $env:GITHUB_EVENT_NAME -ceq 'push' -and $env:GITHUB_SHA -cmatch '^[0-9a-f]{40}$') 'fixed public development source event'
    $script:State.phase = 'fixed-root'
    $Drive = [IO.DriveInfo]::new('C:\')
    Assert-CensusPredicate ($Drive.IsReady -and $Drive.DriveType -eq [IO.DriveType]::Fixed -and [IO.Path]::GetFullPath($Root) -ceq $Root) 'fixed ordinary DOS drive root'
    Assert-CensusAncestor $Root
    $Ancestor = @(Get-CensusAncestorRoster)
    $ConfigPaths = @(
        [IO.Path]::Combine($Root, 'python._pth'),
        [IO.Path]::Combine($Root, 'python314._pth'),
        [IO.Path]::Combine($Root, 'pyvenv.cfg'),
        [IO.Path]::Combine([IO.Path]::GetDirectoryName($Root), 'pyvenv.cfg')
    )
    $Config = @($ConfigPaths | ForEach-Object { Get-CensusPathPresence $_ })
    $script:State.phase = 'first-stock-roster'
    $First = Get-CensusTraversal $false $null
    Assert-CensusPredicate ($First.files.ContainsKey('python.exe') -and $First.files.ContainsKey('python314.dll') -and $First.dirs.ContainsKey('Lib') -and $First.dirs.ContainsKey('DLLs')) 'mandatory selected interpreter roles'
    $script:State.phase = 'repeat-stock-roster'
    $Second = Get-CensusTraversal $true $First
    $AncestorAfter = @(Get-CensusAncestorRoster)
    Assert-CensusPredicate ((Convert-CensusJson $Ancestor) -ceq (Convert-CensusJson $AncestorAfter)) 'fixed ancestor roster repeat'
    $ConfigAfter = @($ConfigPaths | ForEach-Object { Get-CensusPathPresence $_ })
    Assert-CensusPredicate ((Convert-CensusJson $Config) -ceq (Convert-CensusJson $ConfigAfter) -and $Drive.IsReady -and $Drive.DriveType -eq [IO.DriveType]::Fixed) 'fixed root configuration repeat'
    $script:State.pendingOrdinal = -1
    $script:State.pendingRelativeRole = $null
    $script:State.pendingAttributes = $null
    $script:State.pendingForbiddenMask = $null
    $script:State.pendingWouldExcludeDirectory = $null
    $script:State.phase = 'closed-selected-metadata'
    $script:State.metadataSubphase = 'receipt-assembly'
    $Receipt = [ordered]@{
        schema = 1
        root = $Root
        image = '20261213.340.1'
        files = @(
            $script:State.metadataSubphase = 'files-keys'
            $script:State.pendingOrdinal = -1
            (Get-CensusKey $Second.files) | ForEach-Object {
                $script:State.metadataSubphase = 'files-projection'
                $script:State.pendingOrdinal = $script:State.pendingOrdinal + 1
                Get-CensusPublicFile $Second.files[$_]
            }
        )
        directories = @(
            $script:State.metadataSubphase = 'dirs-keys'
            $script:State.pendingOrdinal = -1
            (Get-CensusKey $Second.dirs) | ForEach-Object {
                $script:State.metadataSubphase = 'dirs-projection'
                $script:State.pendingOrdinal = $script:State.pendingOrdinal + 1
                Get-CensusPublicDirectory $Second.dirs[$_]
            }
        )
        excludedDirectories = @(
            $script:State.metadataSubphase = 'excluded-keys'
            $script:State.pendingOrdinal = -1
            (Get-CensusKey $Second.excluded) | ForEach-Object {
                $script:State.metadataSubphase = 'excluded-projection'
                $script:State.pendingOrdinal = $script:State.pendingOrdinal + 1
                [ordered]@{ role = $_; attributes = $Second.excluded[$_].stamp.attributes }
            }
        )
        excludedAliases = @(
            $script:State.metadataSubphase = 'aliases-keys'
            $script:State.pendingOrdinal = -1
            (Get-CensusKey $Second.aliases) | ForEach-Object {
                $script:State.metadataSubphase = 'aliases-projection'
                $script:State.pendingOrdinal = $script:State.pendingOrdinal + 1
                $Second.aliases[$_]
            }
        )
        ancestors = @(
            $script:State.metadataSubphase = 'ancestors-projection'
            $script:State.pendingOrdinal = -1
            $AncestorAfter | ForEach-Object {
                $script:State.pendingOrdinal = $script:State.pendingOrdinal + 1
                Get-CensusPublicDirectory $_
            }
            $script:State.pendingOrdinal = -1
            $script:State.metadataSubphase = 'receipt-assembly'
        )
        pathConfigurationPresent = $ConfigAfter
        entries = $Second.entries
        bodyBytes = $Second.aggregate
        metadataOnly = $true
    }
    $script:State.pendingOrdinal = -1
    $script:State.metadataSubphase = 'receipt-json'
    $ReceiptJson = Convert-CensusJson $Receipt
    $script:State.metadataSubphase = 'receipt-utf8'
    $Encoded = $Utf8.GetBytes($ReceiptJson)
    $script:State.metadataSubphase = 'receipt-bound'
    Assert-CensusPredicate ($Encoded.Length -gt 0 -and $Encoded.Length -le $BodyCap) 'bounded metadata receipt'
    $script:State.metadataSubphase = 'receipt-summary'
    $script:State.roleCount = $Second.files.Count
    $script:State.directoryCount = $Second.dirs.Count
    $script:State.excludedCount = $Second.excluded.Count
    $script:State.excludedAliasCount = $Second.aliases.Count
    $script:State.entries = $Second.entries
    $script:State.bodyBytes = $Second.aggregate
    $script:State.receiptBytes = $Encoded.Length
    $script:State.metadataSubphase = 'receipt-summary-hash'
    $script:State.receiptSha256 = Get-CensusSha $Encoded
    $script:State.metadataSubphase = 'receipt-summary'
    $script:State.firstUnprotected = $script:FirstUnprotected
    $script:State.pathConfigurationPresent = $ConfigAfter
    $script:State.receiptParts = [int][Math]::Ceiling($Encoded.Length / 8192.0)
    $script:State.metadataSubphase = 'receipt-parts'
    for ($Offset = 0; $Offset -lt $Encoded.Length; $Offset += 8192) {
        $Length = [Math]::Min(8192, $Encoded.Length - $Offset)
        ('PYTHON_STOCK_METADATA_PART ' + ($Offset / 8192) + ' ' + [Convert]::ToBase64String($Encoded, $Offset, $Length))
    }
    $script:State.metadataSubphase = 'receipt-classification'
    if ($null -ne $script:FirstUnprotected) {
        $script:State.predicate = 'selected ordinary stock ACL not admitted'
    }
    elseif ($ConfigAfter -contains $true) {
        $script:State.predicate = 'selected path configuration present'
    }
    else {
        $script:State.status = 'OBSERVED_PROTECTED_PYTHON_STOCK_METADATA_ONLY'
    }
}
catch {
    if ($null -eq $script:State.predicate) { $script:State.predicate = 'stock metadata operation refused' }
}
('PYTHON_STOCK_METADATA_RESULT ' + (Convert-CensusJson $script:State))
if ($script:State.status -cne 'OBSERVED_PROTECTED_PYTHON_STOCK_METADATA_ONLY') { throw [InvalidOperationException]::new('fixed stock Python metadata HOLD') }
