# Original isolated read-only app compile evidence contracts.
# These routines operate on admitted in-memory bytes only. They do not acquire
# a file, invoke a compiler, inspect a native process, or authorize a link.
Set-StrictMode -Version Latest
# Fresh actor initialization only; never reset an existing or unknown owner.
if ($null -ne (Get-Variable -Name ZipCompile8JsonOwner -Scope Script -ErrorAction SilentlyContinue)) {
    throw 'JSON_OWNER_UNKNOWN'
}
$script:ZipCompile8JsonOwner = $null

function Assert-ZipCompile8Condition {
    param([bool]$Condition, [string]$Code)
    if (-not $Condition) { throw $Code }
}

function Test-ZipCompile8LexicalPath {
    param([object]$Value)
    if ($Value -isnot [string] -or $Value.Length -lt 4 -or $Value.Length -gt 240 -or
        $Value -cnotmatch '\A[A-Za-z]:\\(?:[A-Za-z0-9._+() -]+\\)*[A-Za-z0-9._+() -]+\z') {
        return $false
    }
    $parts = $Value.Substring(3).Split('\')
    if ($parts.Length -gt 32) { return $false }
    foreach ($part in $parts) {
        if ($part -ceq '.' -or $part -ceq '..' -or $part.EndsWith('.') -or $part.EndsWith(' ')) {
            return $false
        }
        $stem = $part.Split('.')[0].TrimEnd(' ')
        if ($stem -imatch '\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\z') { return $false }
    }
    return $true
}

function Test-ZipCompile8RawPropertyName {
    param([byte[]]$Body)
    # This runs only after a successful strict JSON parse. Scan quoted tokens
    # without decoding their contents or copying an entire property value.
    [int]$i = 0
    while ($i -lt $Body.Length) {
        if ($Body[$i] -ne 34) { $i++; continue }
        $i++
        $escaped = $false
        while ($i -lt $Body.Length -and $Body[$i] -ne 34) {
            if ($Body[$i] -eq 92) {
                $escaped = $true
                $i += 2
            } else {
                $i++
            }
        }
        Assert-ZipCompile8Condition ($i -lt $Body.Length) 'JSON_ENVELOPE'
        $i++
        [int]$next = $i
        while ($next -lt $Body.Length -and $Body[$next] -cin @(9,10,13,32)) { $next++ }
        if ($escaped -and $next -lt $Body.Length -and $Body[$next] -eq 58) { return $false }
    }
    return $true
}

function Assert-ZipCompile8ExactKeySet {
    param([System.Text.Json.JsonElement]$Node, [string[]]$Names)
    Assert-ZipCompile8Condition ($Node.ValueKind -eq [System.Text.Json.JsonValueKind]::Object) 'JSON_KEYS'
    $wanted = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($name in $Names) { Assert-ZipCompile8Condition ($wanted.Add($name)) 'JSON_KEYS' }
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    [int]$count = 0
    foreach ($property in $Node.EnumerateObject()) {
        Assert-ZipCompile8Condition ($count -lt $Names.Count -and $wanted.Contains($property.Name) -and
            $seen.Add($property.Name)) 'JSON_KEYS'
        $count++
    }
    Assert-ZipCompile8Condition ($count -eq $Names.Count -and $seen.SetEquals($wanted)) 'JSON_KEYS'
}

function Get-ZipCompile8String {
    param([System.Text.Json.JsonElement]$Node, [string]$Code)
    Assert-ZipCompile8Condition ($Node.ValueKind -eq [System.Text.Json.JsonValueKind]::String) $Code
    $value = $Node.GetString()
    Assert-ZipCompile8Condition ($value -is [string]) $Code
    return $value
}

function Test-ZipCompile8JsonLiteral {
    param([System.Text.Json.JsonElement]$Node, [string]$Expected, [string]$Code)
    Assert-ZipCompile8Condition ($Node.ValueKind -eq [System.Text.Json.JsonValueKind]::String) $Code
    return [StringComparer]::Ordinal.Equals($Node.GetString(), $Expected)
}

function Get-ZipCompile8DependencyClass {
    param([string]$Path, [string[]]$Own, [string[]]$StockRoots)
    [int]$ownCount = 0
    [int]$stockCount = 0
    [int]$rootIndex = -1
    foreach ($role in $Own) {
        if ([StringComparer]::OrdinalIgnoreCase.Equals($Path, $role)) { $ownCount++ }
    }
    for ($i = 0; $i -lt $StockRoots.Count; $i++) {
        if ($Path.StartsWith(($StockRoots[$i] + '\'), [StringComparison]::OrdinalIgnoreCase)) {
            $stockCount++
            $rootIndex = $i
        }
    }
    if ($ownCount -eq 1 -and $stockCount -eq 0) {
        return [pscustomobject]@{ region = 'PROJECT'; root = -1 }
    }
    if ($ownCount -ne 0 -or $stockCount -ne 1) { throw 'DEPS_ROLE' }
    $leaf = $Path.Substring($Path.LastIndexOf('\') + 1)
    [int]$dot = $leaf.LastIndexOf('.')
    $extension = 'NOEXT'
    if ($dot -ge 0) { $extension = $leaf.Substring($dot + 1).ToUpperInvariant() }
    Assert-ZipCompile8Condition ($extension -cin @('NOEXT','H','HPP','HXX','INL','INC','TCC','C','CPP','IXX','DEF')) 'DEPS_ROLE'
    return [pscustomobject]@{ region = 'STOCK'; root = $rootIndex }
}

function Assert-ZipCompile8DependencyProfile {
    param([string]$Source, [string[]]$Own, [string[]]$StockRoots, [string[]]$RequiredStock)
    Assert-ZipCompile8Condition ((Test-ZipCompile8LexicalPath $Source) -and
        $Own.Count -ge 1 -and $Own.Count -le 8 -and $StockRoots.Count -eq 4 -and
        $RequiredStock.Count -ge 1 -and $RequiredStock.Count -le 28) 'DEPS_PROFILE'
    $unique = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    Assert-ZipCompile8Condition ($unique.Add($Source)) 'DEPS_PROFILE'
    foreach ($path in @($Own) + @($StockRoots) + @($RequiredStock)) {
        Assert-ZipCompile8Condition ((Test-ZipCompile8LexicalPath $path) -and $unique.Add($path)) 'DEPS_PROFILE'
    }
    foreach ($role in $Own) {
        $cls = Get-ZipCompile8DependencyClass $role $Own $StockRoots
        Assert-ZipCompile8Condition ($cls.region -ceq 'PROJECT') 'DEPS_PROFILE'
    }
    foreach ($role in $RequiredStock) {
        $cls = Get-ZipCompile8DependencyClass $role $Own $StockRoots
        Assert-ZipCompile8Condition ($cls.region -ceq 'STOCK') 'DEPS_PROFILE'
    }
}

function Get-ZipCompile8DependencyScalarReceipt {
    param(
        [System.Text.Json.JsonElement]$Root,
        [byte[]]$Body,
        [string]$Source,
        [string[]]$Own,
        [string[]]$StockRoots,
        [string[]]$RequiredStock
    )
    Assert-ZipCompile8Condition (Test-ZipCompile8RawPropertyName $Body) 'JSON_KEYS'
    Assert-ZipCompile8ExactKeySet $Root @('Version','Data')
    Assert-ZipCompile8Condition (Test-ZipCompile8JsonLiteral ($Root.GetProperty('Version')) '1.2' 'DEPS_VERSION') 'DEPS_VERSION'
    $data = $Root.GetProperty('Data')
    Assert-ZipCompile8ExactKeySet $data @('Source','ProvidedModule','Includes','ImportedModules','ImportedHeaderUnits')
    $observedSource = Get-ZipCompile8String ($data.GetProperty('Source')) 'DEPS_SOURCE'
    Assert-ZipCompile8Condition (Test-ZipCompile8LexicalPath $observedSource) 'DEPS_PATH'
    Assert-ZipCompile8Condition ([StringComparer]::OrdinalIgnoreCase.Equals($observedSource, $Source)) 'DEPS_SOURCE'
    Assert-ZipCompile8Condition (Test-ZipCompile8JsonLiteral ($data.GetProperty('ProvidedModule')) '' 'DEPS_MODULE') 'DEPS_MODULE'
    foreach ($name in @('ImportedModules','ImportedHeaderUnits')) {
        $array = $data.GetProperty($name)
        Assert-ZipCompile8Condition ($array.ValueKind -eq [System.Text.Json.JsonValueKind]::Array -and
            $array.GetArrayLength() -eq 0) 'DEPS_MODULE'
    }
    $includes = $data.GetProperty('Includes')
    Assert-ZipCompile8Condition ($includes.ValueKind -eq [System.Text.Json.JsonValueKind]::Array) 'DEPS_COUNT'
    [int]$total = $includes.GetArrayLength()
    Assert-ZipCompile8Condition ($total -ge 1 -and $total -le 2048) 'DEPS_COUNT'
    $seen = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
    $project = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $stock = [Collections.Generic.List[object]]::new()
    $repeatRoots = [int[]]::new(4)
    [int]$raw = 0
    [int]$repeat = 0
    foreach ($element in $includes.EnumerateArray()) {
        Assert-ZipCompile8Condition ($raw -lt $total) 'DEPS_COUNT'
        $path = Get-ZipCompile8String $element 'DEPS_PATH'
        Assert-ZipCompile8Condition (Test-ZipCompile8LexicalPath $path) 'DEPS_PATH'
        $class = Get-ZipCompile8DependencyClass $path $Own $StockRoots
        if ($seen.ContainsKey($path)) {
            $old = $seen[$path]
            if ($class.region -ceq 'PROJECT') { throw 'DEPS_PROJECT_DUP' }
            Assert-ZipCompile8Condition ($old.region -ceq 'STOCK' -and $old.root -eq $class.root -and
                [StringComparer]::Ordinal.Equals($old.path, $path)) 'DEPS_STOCK_ALIAS'
            $repeatRoots[$class.root]++
            $repeat++
        } else {
            $record = [pscustomobject]@{ path = $path; region = $class.region; root = $class.root }
            $seen.Add($path, $record)
            if ($class.region -ceq 'PROJECT') {
                Assert-ZipCompile8Condition ($project.Add($path)) 'DEPS_PROJECT_DUP'
            } else {
                $stock.Add($record)
            }
        }
        $raw++
    }
    Assert-ZipCompile8Condition ($project.SetEquals($Own)) 'DEPS_PROJECT_SET'
    foreach ($role in $RequiredStock) {
        Assert-ZipCompile8Condition ($seen.ContainsKey($role) -and $seen[$role].region -ceq 'STOCK') 'DEPS_STOCK_REQUIRED'
    }
    [int]$rootSum = 0
    foreach ($n in $repeatRoots) { $rootSum += $n }
    Assert-ZipCompile8Condition ($raw -eq $total -and $seen.Count -eq ($project.Count + $stock.Count) -and
        $raw -eq ($seen.Count + $repeat) -and $rootSum -eq $repeat) 'DEPS_COUNT'
    # Private named roles, not an actual-open or physical identity receipt.
    # No JsonElement or borrowed reference to the document is returned.
    return [pscustomobject]@{
        raw = $raw
        unique = $seen.Count
        project = $project.Count
        stock = $stock.Count
        stockRepeat = $repeat
        repeatByRoot = $repeatRoots
        privateStockRoles = $stock.ToArray()
    }
}

function Read-ZipCompile8DependencyReceipt {
    param([object]$Body, [string]$Source, [string[]]$Own, [string[]]$StockRoots, [string[]]$RequiredStock)
    Assert-ZipCompile8Condition ($null -eq $script:ZipCompile8JsonOwner) 'JSON_OWNER_UNKNOWN'
    Assert-ZipCompile8DependencyProfile $Source $Own $StockRoots $RequiredStock
    Assert-ZipCompile8Condition ($Body -is [byte[]] -and $Body.Length -ge 1 -and $Body.Length -le 2097152) 'JSON_ENVELOPE'
    Assert-ZipCompile8Condition (-not ($Body.Length -ge 3 -and $Body[0] -eq 239 -and
        $Body[1] -eq 187 -and $Body[2] -eq 191)) 'JSON_ENVELOPE'
    # The caller owns immutable bytes and must not mutate them while borrowed.
    # ReadOnlyMemory may remain borrowed by JsonDocument for its full lifetime.
    # Body is retained before construction; no descendant/document escapes.
    $owner = [pscustomobject]@{ phase = 'RESERVED'; body = $Body; document = $null }
    $script:ZipCompile8JsonOwner = $owner
    try {
        $options = [System.Text.Json.JsonDocumentOptions]::new()
        $options.MaxDepth = 32
        $owner.document = [System.Text.Json.JsonDocument]::Parse(
            [System.ReadOnlyMemory[byte]]::new($Body, 0, $Body.Length), $options)
        Assert-ZipCompile8Condition ($null -ne $owner.document) 'JSON_OWNER_UNKNOWN'
        $owner.phase = 'HELD'
    } catch {
        # The documented malformed-input exception returns no document.
        $exception = $_.Exception
        if ($exception -is [System.Management.Automation.MethodInvocationException]) {
            $exception = $exception.InnerException
        }
        if ($exception -is [System.Text.Json.JsonException] -and $null -eq $owner.document) {
            $script:ZipCompile8JsonOwner = $null
            throw 'JSON_ENVELOPE'
        }
        $owner.phase = 'UNKNOWN'
        throw 'JSON_OWNER_UNKNOWN'
    }
    $result = $null
    $refusal = $null
    try {
        $result = Get-ZipCompile8DependencyScalarReceipt $owner.document.RootElement $Body $Source $Own $StockRoots $RequiredStock
    } catch {
        $code = $_.Exception.Message
        if ($code -cnotin @('JSON_ENVELOPE','JSON_KEYS','DEPS_VERSION','DEPS_SOURCE','DEPS_PATH',
                'DEPS_MODULE','DEPS_COUNT','DEPS_ROLE','DEPS_PROJECT_DUP','DEPS_STOCK_ALIAS',
                'DEPS_PROJECT_SET','DEPS_STOCK_REQUIRED')) {
            $owner.phase = 'UNKNOWN'
            throw 'JSON_OWNER_UNKNOWN'
        }
        $refusal = $code
    }
    try {
        $retired = $owner.document.Dispose()
        Assert-ZipCompile8Condition ($null -eq $retired) 'JSON_OWNER_UNKNOWN'
    } catch {
        $owner.phase = 'UNKNOWN'
        throw 'JSON_OWNER_UNKNOWN'
    }
    # Parent storage is retired only after the known document close.
    $script:ZipCompile8JsonOwner = $null
    if ($null -ne $refusal) { throw $refusal }
    return $result
}

function Get-ZipCompile8LE16 {
    param([byte[]]$Body, [long]$At)
    Assert-ZipCompile8Condition ($At -ge 0 -and $At -le ($Body.LongLength - 2)) 'COFF_HEADER'
    return ([long]$Body[$At] + (256L * [long]$Body[$At+1]))
}

function Get-ZipCompile8LE32 {
    param([byte[]]$Body, [long]$At)
    Assert-ZipCompile8Condition ($At -ge 0 -and $At -le ($Body.LongLength - 4)) 'COFF_HEADER'
    return ([long]$Body[$At] + (256L * [long]$Body[$At+1]) +
        (65536L * [long]$Body[$At+2]) + (16777216L * [long]$Body[$At+3]))
}

function Get-ZipCompile8CoffHeader {
    param([object]$Body)
    Assert-ZipCompile8Condition ($Body -is [byte[]] -and $Body.LongLength -ge 60 -and
        $Body.LongLength -le 16777216L) 'COFF_EXTENT'
    [long]$machine = Get-ZipCompile8LE16 $Body 0
    [long]$sections = Get-ZipCompile8LE16 $Body 2
    [long]$optional = Get-ZipCompile8LE16 $Body 16
    [long]$tableEnd = 20L + (40L * $sections)
    Assert-ZipCompile8Condition ($machine -eq 0x8664 -and $sections -ge 1 -and $optional -eq 0 -and
        $tableEnd -le $Body.LongLength) 'COFF_HEADER'
    [long]$ptr = Get-ZipCompile8LE32 $Body 8
    [long]$count = Get-ZipCompile8LE32 $Body 12
    [long]$symbolEnd = $ptr + (18L * $count)
    $bounded = ($count -gt 0 -and $ptr -ge $tableEnd -and $symbolEnd -le ($Body.LongLength - 4))
    $terminal = $false
    if ($bounded) {
        [long]$strings = Get-ZipCompile8LE32 $Body $symbolEnd
        $terminal = ($strings -ge 4 -and ($symbolEnd + $strings) -eq $Body.LongLength)
    }
    return [pscustomobject]@{
        sections = $sections
        boundedSymbols = $bounded
        terminalStringExtent = $terminal
        prelinkAdmission = $false
    }
}

function Get-ZipCompile8StockCharge {
    param([object]$UsedDistinct, [object]$UsedBytes, [object]$Extent)
    Assert-ZipCompile8Condition (($UsedDistinct -is [int] -or $UsedDistinct -is [long]) -and
        $UsedBytes -is [long] -and $Extent -is [long] -and $UsedDistinct -ge 0 -and
        $UsedDistinct -le 2048 -and $UsedBytes -ge 0 -and $UsedBytes -le 67108864L -and
        $Extent -ge 0L) 'DEPS_EXTENT_TYPE_OR_RANGE'
    Assert-ZipCompile8Condition ($Extent -le 2097152L) 'DEPS_HEADER_CAP'
    Assert-ZipCompile8Condition ($UsedDistinct -lt 2048) 'DEPS_DISTINCT_CAP'
    Assert-ZipCompile8Condition ($Extent -le (67108864L - $UsedBytes)) 'DEPS_BYTE_CAP'
    return [pscustomobject]@{
        nextDistinct = [int]($UsedDistinct + 1)
        nextBytes = [long]($UsedBytes + $Extent)
    }
}

function Get-ZipCompile8EmptyStockUnion {
    # Caller-internal scalar authority only. Actual holders, inventories and
    # their immutable identities must be proved separately before calling.
    return [pscustomobject]@{
        seen = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
        fixed = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::OrdinalIgnoreCase)
        distinct = [int]0
        bytes = [long]0
        pending = $null
        unknown = $false
    }
}

function Assert-ZipCompile8LogicalStockName {
    param([object]$Name, [object]$Root)
    # A logical key already checked by the actual dependency path gate.
    # This pure control also admits invented neutral labels A/B/C.
    Assert-ZipCompile8Condition ($Name -is [string] -and $Name.Length -ge 1 -and $Name.Length -le 240 -and
        $Name -cmatch '\A[A-Za-z0-9._+() :\\-]+\z' -and
        $Root -is [int] -and $Root -ge 0 -and $Root -lt 4) 'DEPS_PROFILE'
}

function Add-ZipCompile8KnownFixedStock {
    param([object]$State, [object]$Name, [object]$Root, [object]$Extent, [object]$Digest)
    Assert-ZipCompile8LogicalStockName $Name $Root
    Assert-ZipCompile8Condition (-not $State.unknown -and $null -eq $State.pending -and
        $State.seen.Count -eq 0 -and $State.fixed.Count -lt 26 -and -not $State.fixed.ContainsKey($Name) -and
        $Extent -is [long] -and $Extent -ge 0L -and $Extent -le 2097152L -and $Digest -is [string] -and
        $Digest -cmatch '\A[0-9a-f]{64}\z') 'DEPS_PROFILE'
    $State.fixed.Add($Name, [pscustomobject]@{ path = $Name; root = $Root; extent = $Extent; digest = $Digest })
}

function Invoke-ZipCompile8RoleChangeRefusal {
    param([object]$State)
    $State.unknown = $true
    throw 'UNKNOWN_ROLE_CHANGED'
}

function Invoke-ZipCompile8StockReservation {
    param([object]$State, [object]$Name, [object]$Root, [object]$Extent)
    Assert-ZipCompile8Condition (-not $State.unknown) 'UNKNOWN_ROLE_CHANGED'
    Assert-ZipCompile8Condition ($null -eq $State.pending) 'DEPS_PROFILE'
    Assert-ZipCompile8LogicalStockName $Name $Root
    Assert-ZipCompile8Condition ($Extent -is [long] -and $Extent -ge 0L) 'DEPS_EXTENT_TYPE_OR_RANGE'
    $action = 'NEW'
    $old = $null
    if ($State.seen.ContainsKey($Name)) {
        $old = $State.seen[$Name]
        Assert-ZipCompile8Condition ([StringComparer]::Ordinal.Equals($old.path, $Name)) 'DEPS_GLOBAL_ALIAS'
        if ($old.extent -ne $Extent -or $old.root -ne $Root) { Invoke-ZipCompile8RoleChangeRefusal $State }
        $action = 'REPEAT'
        $charge = [pscustomobject]@{ nextDistinct = $State.distinct; nextBytes = $State.bytes }
    } else {
        if ($State.fixed.ContainsKey($Name)) {
            $old = $State.fixed[$Name]
            Assert-ZipCompile8Condition ([StringComparer]::Ordinal.Equals($old.path, $Name)) 'DEPS_GLOBAL_ALIAS'
            if ($old.extent -ne $Extent -or $old.root -ne $Root) { Invoke-ZipCompile8RoleChangeRefusal $State }
            $action = 'REUSE_FIXED'
        }
        # A known fixed role contradiction wins before a new logical charge.
        $charge = Get-ZipCompile8StockCharge $State.distinct $State.bytes $Extent
    }
    # Reserve the exact charge before the actual adapter opens/reads a body.
    # A second reservation is prohibited until this is known retired.
    $State.pending = [pscustomobject]@{
        path = $Name
        root = $Root
        extent = $Extent
        action = $action
        previous = $old
        nextDistinct = $charge.nextDistinct
        nextBytes = $charge.nextBytes
    }
    return $action
}

function Complete-ZipCompile8StockReservation {
    param([object]$State, [object]$Digest)
    Assert-ZipCompile8Condition (-not $State.unknown -and $null -ne $State.pending) 'UNKNOWN_ROLE_CHANGED'
    if ($Digest -isnot [string] -or $Digest -cnotmatch '\A[0-9a-f]{64}\z') {
        Invoke-ZipCompile8RoleChangeRefusal $State
    }
    $p = $State.pending
    if ($p.action -cin @('REPEAT','REUSE_FIXED')) {
        if ($null -eq $p.previous -or -not [StringComparer]::Ordinal.Equals($p.previous.digest, $Digest)) {
            Invoke-ZipCompile8RoleChangeRefusal $State
        }
    }
    if ($p.action -cin @('NEW','REUSE_FIXED')) {
        Assert-ZipCompile8Condition (-not $State.seen.ContainsKey($p.path)) 'DEPS_PROFILE'
        $State.seen.Add($p.path, [pscustomobject]@{
            path = $p.path
            root = $p.root
            extent = $p.extent
            digest = $Digest
        })
        $State.distinct = $p.nextDistinct
        $State.bytes = $p.nextBytes
    } else {
        Assert-ZipCompile8Condition ($p.action -ceq 'REPEAT' -and $State.distinct -eq $p.nextDistinct -and
            $State.bytes -eq $p.nextBytes) 'DEPS_PROFILE'
    }
    Assert-ZipCompile8Condition ($State.seen.Count -eq $State.distinct) 'DEPS_PROFILE'
    $State.pending = $null
}

function Get-ZipCompile8InitialLifecycle {
    return [pscustomobject]@{ phase = 'PRE'; attempts = [int]0; complete = [int]0; receipt = ''; retain = $false }
}

function Step-ZipCompile8Lifecycle {
    param([object]$State, [string]$TransitionName)
    # Typed synthetic receipt transitions only, never actual ownership claims.
    # Terminal states are sticky: no event can authorize a successor.
    if ($State.phase -ceq 'TERMINAL') { return $false }
    switch -CaseSensitive ($State.phase) {
        'PRE' {
            if ($TransitionName -cin @('HOST_REFUSED','INPUT_REFUSED')) {
                $State.phase = 'TERMINAL'
                $State.receipt = 'KNOWN_HOLD'
            } elseif ($TransitionName -ceq 'READY') {
                $State.phase = 'READY'
            } else { throw 'LIFECYCLE_SHAPE' }
        }
        'READY' {
            Assert-ZipCompile8Condition ($TransitionName -ceq 'START_RESERVED' -and $State.attempts -lt 8 -and
                $State.complete -eq $State.attempts) 'LIFECYCLE_SHAPE'
            $State.attempts++
            $State.phase = 'CHILD'
        }
        'CHILD' {
            if ($TransitionName -cin @('START_UNKNOWN','CHILD_TIMEOUT_OR_NO_EOF','CHILD_CLOSE_UNKNOWN')) {
                $State.phase = 'TERMINAL'
                $State.receipt = 'UNKNOWN'
                $State.retain = $true
            } elseif ($TransitionName -ceq 'CHILD_KNOWN_BAD') {
                $State.phase = 'TERMINAL'
                $State.receipt = 'KNOWN_HOLD'
            } elseif ($TransitionName -ceq 'CHILD_KNOWN_GOOD') {
                $State.phase = 'OUTPUT'
            } else { throw 'LIFECYCLE_SHAPE' }
        }
        'OUTPUT' {
            if ($TransitionName -cin @('OUTPUT_OWNER_UNKNOWN','HELD_INPUT_CHANGED')) {
                $State.phase = 'TERMINAL'
                $State.receipt = 'UNKNOWN'
                $State.retain = $true
            } elseif ($TransitionName -cin @('OUTPUT_DEPENDENCY_REFUSED','OUTPUT_UNEXPECTED')) {
                $State.phase = 'TERMINAL'
                $State.receipt = 'KNOWN_HOLD'
                $State.retain = ($TransitionName -ceq 'OUTPUT_UNEXPECTED')
            } elseif ($TransitionName -ceq 'OUTPUT_KNOWN_COMPLETE') {
                $State.complete++
                Assert-ZipCompile8Condition ($State.complete -eq $State.attempts) 'LIFECYCLE_SHAPE'
                if ($State.complete -eq 8) {
                    $State.phase = 'TERMINAL'
                    $State.receipt = 'OBSERVED_COMPILE_ONLY'
                } else {
                    $State.phase = 'READY'
                }
            } else { throw 'LIFECYCLE_SHAPE' }
        }
        default { throw 'LIFECYCLE_SHAPE' }
    }
    return $true
}

function Get-ZipCompile8FixtureBody {
    param([object]$Case)
    Assert-ZipCompile8Condition ($Case.bodyB64 -is [string] -and $Case.pins.Count -eq 4) 'KAT_PIN'
    try {
        $body = [Convert]::FromBase64String($Case.bodyB64)
    } catch { throw 'KAT_PIN' }
    Assert-ZipCompile8Condition ([StringComparer]::Ordinal.Equals([Convert]::ToBase64String($body), $Case.bodyB64) -and
        $body.LongLength -eq $Case.pins[0] -and $body.LongLength -le 16777216L) 'KAT_PIN'
    $prefix = [Text.Encoding]::ASCII.GetBytes(('blob ' + $body.LongLength.ToString(
        [Globalization.CultureInfo]::InvariantCulture) + [char]0))
    $blob = [byte[]]::new($prefix.Length + $body.Length)
    [Array]::Copy($prefix, 0, $blob, 0, $prefix.Length)
    [Array]::Copy($body, 0, $blob, $prefix.Length, $body.Length)
    $strong = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($body)).ToLowerInvariant()
    $git1 = [Convert]::ToHexString([Security.Cryptography.SHA1]::HashData($blob)).ToLowerInvariant()
    $git256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($blob)).ToLowerInvariant()
    Assert-ZipCompile8Condition ($strong -ceq $Case.pins[1] -and $git1 -ceq $Case.pins[2] -and
        $git256 -ceq $Case.pins[3]) 'KAT_PIN'
    return ,$body
}

function Invoke-ZipCompile8DependencyKatSet {
    param([object]$Fixture)
    [int]$accepted = 0
    [int]$refused = 0
    $p = $Fixture.dependencyProfile
    $own = [string[]]$p.projectHeaders
    $roots = [string[]]$p.stockRoots
    $required = [string[]]$p.requiredStock
    foreach ($case in $Fixture.dependencies) {
        $body = Get-ZipCompile8FixtureBody $case
        $actual = 'OK'
        $receipt = $null
        try {
            $receipt = Read-ZipCompile8DependencyReceipt $body $p.source $own $roots $required
        } catch { $actual = $_.Exception.Message }
        Assert-ZipCompile8Condition ($actual -ceq $case.expect -and $null -eq $script:ZipCompile8JsonOwner) 'KAT_DEPENDENCY'
        if ($actual -ceq 'OK') {
            $counts = $case.counts
            Assert-ZipCompile8Condition ($null -ne $receipt -and $counts.Count -eq 6 -and
                $receipt.raw -eq $counts[0] -and $receipt.unique -eq $counts[1] -and
                $receipt.project -eq $counts[2] -and $receipt.stock -eq $counts[3] -and
                $receipt.stockRepeat -eq $counts[4] -and $receipt.privateStockRoles.Count -eq $receipt.stock -and
                $receipt.repeatByRoot.Count -eq 4 -and $counts[5].Count -eq 4) 'KAT_DEPENDENCY'
            for ($i = 0; $i -lt 4; $i++) {
                Assert-ZipCompile8Condition ($receipt.repeatByRoot[$i] -eq $counts[5][$i]) 'KAT_DEPENDENCY'
            }
            $accepted++
        } else {
            Assert-ZipCompile8Condition ($null -eq $receipt) 'KAT_DEPENDENCY'
            $refused++
        }
    }
    Assert-ZipCompile8Condition ($accepted -eq 5 -and $refused -eq 44) 'KAT_DEPENDENCY'
    return [pscustomobject]@{ positive = $accepted; negative = $refused }
}

function Invoke-ZipCompile8CoffKatSet {
    param([object]$Fixture)
    [int]$accepted = 0
    [int]$refused = 0
    foreach ($case in $Fixture.coff) {
        $body = Get-ZipCompile8FixtureBody $case
        $actual = 'OK_HEADER_ONLY'
        $receipt = $null
        try { $receipt = Get-ZipCompile8CoffHeader $body } catch { $actual = $_.Exception.Message }
        Assert-ZipCompile8Condition ($actual -ceq $case.expect) 'KAT_COFF'
        if ($actual -ceq 'OK_HEADER_ONLY') {
            Assert-ZipCompile8Condition ($null -ne $receipt -and $receipt.sections -eq $case.observation.sections -and
                $receipt.boundedSymbols -eq $case.observation.boundedSymbols -and
                $receipt.terminalStringExtent -eq $case.observation.terminalStringExtent -and
                -not $receipt.prelinkAdmission) 'KAT_COFF'
            $accepted++
        } else {
            Assert-ZipCompile8Condition ($null -eq $receipt) 'KAT_COFF'
            $refused++
        }
    }
    Assert-ZipCompile8Condition ($accepted -eq 3 -and $refused -eq 7) 'KAT_COFF'
    return [pscustomobject]@{ positive = $accepted; negative = $refused }
}

function Get-ZipCompile8FixtureInt64 {
    param([object]$Value)
    Assert-ZipCompile8Condition ($Value -is [int] -or $Value -is [long]) 'KAT_INT64'
    return [long]$Value
}

function Get-ZipCompile8FixtureMaximumInt64 {
    param([object]$Value)
    Assert-ZipCompile8Condition ($Value -is [string] -and $Value -ceq '9223372036854775807') 'KAT_INT64'
    [long]$exact = 0
    Assert-ZipCompile8Condition ([long]::TryParse($Value, [Globalization.NumberStyles]::None,
        [Globalization.CultureInfo]::InvariantCulture, [ref]$exact) -and $exact -eq [long]::MaxValue) 'KAT_INT64'
    return $exact
}

function Invoke-ZipCompile8StockCapKat {
    param([object]$Case)
    $extent = if ($Case.id -ceq 'U11') {
        Assert-ZipCompile8Condition ($Case.scalarType -ceq 'Int64') 'KAT_INT64'
        Get-ZipCompile8FixtureMaximumInt64 $Case.newExtentDecimal
    } else {
        Get-ZipCompile8FixtureInt64 $Case.newExtent
    }
    $usedDistinct = Get-ZipCompile8FixtureInt64 $Case.startDistinct
    $usedBytes = Get-ZipCompile8FixtureInt64 $Case.startBytes
    $actual = 'OK'
    $charge = $null
    try {
        $charge = Get-ZipCompile8StockCharge $usedDistinct $usedBytes $extent
    } catch { $actual = $_.Exception.Message }
    Assert-ZipCompile8Condition ($actual -ceq $Case.expect) 'KAT_STOCK_UNION'
    if ($actual -ceq 'OK') {
        Assert-ZipCompile8Condition ($charge.nextDistinct -eq $Case.afterDistinct -and
            $charge.nextBytes -eq $Case.afterBytes -and $Case.newRead -eq 1) 'KAT_STOCK_UNION'
    } else {
        Assert-ZipCompile8Condition ($null -eq $charge -and $Case.newRead -eq 0) 'KAT_STOCK_UNION'
    }
    return $actual
}

function Invoke-ZipCompile8StockSequenceKat {
    param([object]$Case)
    $state = Get-ZipCompile8EmptyStockUnion
    $sameDigest = 'a' * 64
    $otherDigest = 'b' * 64
    if ($Case.id -ceq 'U12') {
        Assert-ZipCompile8Condition ($Case.startFixed.Count -eq 1 -and $Case.startFixed[0].Count -eq 2) 'KAT_STOCK_UNION'
        $fixedExtent = Get-ZipCompile8FixtureInt64 $Case.startFixed[0][1]
        Add-ZipCompile8KnownFixedStock $state ([string]$Case.startFixed[0][0]) ([int]0) $fixedExtent $sameDigest
    }
    $newReads = [Collections.Generic.List[int]]::new()
    $oldRepeats = [Collections.Generic.List[int]]::new()
    [int]$rawOccurrences = 0
    $actual = 'OK'
    foreach ($tu in $Case.steps) {
        [int]$fresh = 0
        [int]$repeat = 0
        foreach ($row in $tu) {
            Assert-ZipCompile8Condition ($row.Count -cin @(2,3) -and $row[0] -is [string]) 'KAT_STOCK_UNION'
            $name = $row[0]
            $extent = Get-ZipCompile8FixtureInt64 $row[1]
            $digest = $sameDigest
            if ($row.Count -eq 3) {
                Assert-ZipCompile8Condition ($row[2] -cin @('sameDigest','changedDigest')) 'KAT_STOCK_UNION'
                if ($row[2] -ceq 'changedDigest') { $digest = $otherDigest }
            }
            $action = $null
            try {
                $action = Invoke-ZipCompile8StockReservation $state $name ([int]0) $extent
                if ($action -ceq 'NEW') { $fresh++ }
                Complete-ZipCompile8StockReservation $state $digest
                if ($action -ceq 'REPEAT') { $repeat++ }
                $rawOccurrences++
            } catch {
                $actual = $_.Exception.Message
                break
            }
        }
        $newReads.Add($fresh)
        $oldRepeats.Add($repeat)
        if ($actual -cne 'OK') { break }
    }
    Assert-ZipCompile8Condition ($actual -ceq $Case.expect) 'KAT_STOCK_UNION'
    if ($Case.id -ceq 'U12') {
        Assert-ZipCompile8Condition ($state.distinct -eq $Case.dependencyDistinct -and
            $state.bytes -eq $Case.logicalDependencyBytes -and $newReads.Count -eq 1 -and
            $newReads[0] -eq $Case.additionalBodyReads -and
            $state.bytes -eq $Case.retainedCombinedPhysicalLogicalNamedBytes -and
            ($state.bytes + $fixedExtent) -eq $Case.conservativeDisjointCapCharge) 'KAT_STOCK_UNION'
    } elseif ($Case.id -ceq 'U13') {
        Assert-ZipCompile8Condition ($state.distinct -eq $Case.globalDistinct -and
            $state.bytes -eq $Case.logicalBytes -and $newReads[0] -eq $Case.newBodyReads[0] -and
            $rawOccurrences -eq $Case.rawStockOccurrences -and
            $oldRepeats[0] -eq $Case.exactWithinTURepetitions) 'KAT_STOCK_UNION'
    } else {
        Assert-ZipCompile8Condition ($state.distinct -eq $Case.globalDistinct -and $state.bytes -eq $Case.logicalBytes -and
            $newReads.Count -eq $Case.newBodyReads.Count -and $oldRepeats.Count -eq $Case.oldRepeats.Count) 'KAT_STOCK_UNION'
        for ($i = 0; $i -lt $newReads.Count; $i++) {
            Assert-ZipCompile8Condition ($newReads[$i] -eq $Case.newBodyReads[$i] -and
                $oldRepeats[$i] -eq $Case.oldRepeats[$i]) 'KAT_STOCK_UNION'
        }
    }
    if ($actual -ceq 'UNKNOWN_ROLE_CHANGED') {
        Assert-ZipCompile8Condition ($state.unknown -and $Case.retain) 'KAT_STOCK_UNION'
        $before = $state.distinct
        $rejected = $false
        try { $null = Invoke-ZipCompile8StockReservation $state 'D' ([int]0) ([long]1) }
        catch { $rejected = ($_.Exception.Message -ceq 'UNKNOWN_ROLE_CHANGED') }
        Assert-ZipCompile8Condition ($rejected -and $state.distinct -eq $before) 'KAT_STOCK_UNION'
    } else {
        Assert-ZipCompile8Condition (-not $state.unknown -and $null -eq $state.pending) 'KAT_STOCK_UNION'
    }
    return $actual
}

function Invoke-ZipCompile8StockUnionKatSet {
    param([object]$Fixture)
    [int]$accepted = 0
    [int]$refused = 0
    foreach ($case in $Fixture.stockUnion) {
        $actual = if ($case.id -cin @('U05','U06','U07','U08','U09','U10','U11')) {
            Invoke-ZipCompile8StockCapKat $case
        } else {
            Assert-ZipCompile8Condition ($case.id -cin @('U01','U02','U03','U04','U12','U13')) 'KAT_STOCK_UNION'
            Invoke-ZipCompile8StockSequenceKat $case
        }
        if ($actual -ceq 'OK') { $accepted++ } else { $refused++ }
    }
    Assert-ZipCompile8Condition ($accepted -eq 5 -and $refused -eq 8) 'KAT_STOCK_UNION'
    return [pscustomobject]@{ positive = $accepted; negative = $refused }
}

function Invoke-ZipCompile8LifecycleKatSet {
    param([object]$Fixture, [object]$EventFixture)
    Assert-ZipCompile8Condition ($Fixture.lifecycle.Count -eq 12 -and $EventFixture.rows.Count -eq 12) 'KAT_LIFECYCLE'
    [int]$eventCount = 0
    [int]$attempts = 0
    [int]$probes = 0
    for ($i = 0; $i -lt 12; $i++) {
        $summary = $Fixture.lifecycle[$i]
        $case = $EventFixture.rows[$i]
        Assert-ZipCompile8Condition ($summary.name -ceq $case.name -and $summary.childAttempts -eq $case.childAttempts -and
            $summary.receipt -ceq $case.receipt -and $summary.retain -eq $case.retain -and
            -not $summary.successor -and $case.expectNoSuccessor) 'KAT_LIFECYCLE'
        $state = Get-ZipCompile8InitialLifecycle
        foreach ($transitionName in $case.events) {
            Assert-ZipCompile8Condition (Step-ZipCompile8Lifecycle $state $transitionName) 'KAT_LIFECYCLE'
            $eventCount++
        }
        Assert-ZipCompile8Condition ($state.phase -ceq 'TERMINAL' -and $state.attempts -eq $case.childAttempts -and
            $state.receipt -ceq $case.receipt -and $state.retain -eq $case.retain) 'KAT_LIFECYCLE'
        $complete = $state.complete
        foreach ($transitionName in $case.afterTerminalProbe) {
            Assert-ZipCompile8Condition (-not (Step-ZipCompile8Lifecycle $state $transitionName)) 'KAT_LIFECYCLE'
            Assert-ZipCompile8Condition ($state.phase -ceq 'TERMINAL' -and $state.attempts -eq $case.childAttempts -and
                $state.complete -eq $complete -and $state.receipt -ceq $case.receipt -and
                $state.retain -eq $case.retain) 'KAT_LIFECYCLE'
            $probes++
        }
        $attempts += $state.attempts
    }
    Assert-ZipCompile8Condition ($eventCount -eq 79 -and $attempts -eq 24 -and $probes -eq 24) 'KAT_LIFECYCLE'
    return [pscustomobject]@{ rows = 12; events = $eventCount; attempts = $attempts; probes = $probes }
}

function Invoke-ZipCompile8Neutral {
    param([object]$Fixture, [object]$EventFixture)
    # Caller supplies only exact pinned, prevalidated fixture JSON values.
    # No capture of raw paths, input bytes, compiler, stock tools or process.
    Assert-ZipCompile8Condition ($Fixture.schema -eq 1 -and $Fixture.dependencies.Count -eq 49 -and
        $Fixture.coff.Count -eq 10 -and $Fixture.stockUnion.Count -eq 13 -and
        $Fixture.lifecycle.Count -eq 12) 'KAT_PROFILE'
    $deps = Invoke-ZipCompile8DependencyKatSet $Fixture
    $coff = Invoke-ZipCompile8CoffKatSet $Fixture
    $union = Invoke-ZipCompile8StockUnionKatSet $Fixture
    $life = Invoke-ZipCompile8LifecycleKatSet $Fixture $EventFixture
    Assert-ZipCompile8Condition ($null -eq $script:ZipCompile8JsonOwner) 'KAT_OWNER'
    return ('ZIP_CLEAN_WIN32_COMPILE8_PURE R0 PASS deps=' + $deps.positive + '/' + $deps.negative +
        ' coff=' + $coff.positive + '/' + $coff.negative + ' union=' + $union.positive + '/' + $union.negative +
        ' lifecycle=' + $life.rows + ' events=' + $life.events + ' attempts=' + $life.attempts +
        ' terminalProbes=' + $life.probes + ' stock=NO compile=NO link=NO native=NO raw=NO')
}

function Invoke-ZipCompile8FixedIdentityKatSet {
    param([object]$Fixture)
    Assert-ZipCompile8Condition ($Fixture.schema -eq 1 -and $Fixture.rows.Count -eq 5 -and
        $Fixture.fixed.name -ceq 'Anchor' -and $Fixture.fixed.root -eq 0 -and
        $Fixture.fixed.extent -eq 1024 -and $Fixture.fixed.digest -ceq ('a' * 64) -and
        $Fixture.saturation.count -eq 2048 -and $Fixture.saturation.first -eq 0 -and
        $Fixture.saturation.last -eq 2047 -and $Fixture.saturation.root -eq 0 -and
        $Fixture.saturation.extent -eq 1 -and $Fixture.saturation.digest -ceq ('a' * 64)) 'KAT_FIXED_PRECEDENCE'
    [int]$rows = 0
    [int]$sticky = 0
    [int]$known = 0
    [int]$newComplete = 0
    foreach ($case in $Fixture.rows) {
        Assert-ZipCompile8Condition ($case.id -ceq ('P' + ($rows + 1).ToString('D2',
            [Globalization.CultureInfo]::InvariantCulture)) -and $case.saturate -is [bool] -and
            $case.unknown -is [bool] -and $case.pending -is [bool] -and -not $case.pending) 'KAT_FIXED_PRECEDENCE'
        $state = Get-ZipCompile8EmptyStockUnion
        Add-ZipCompile8KnownFixedStock $state 'Anchor' ([int]0) 1024L ('a' * 64)
        if ($case.saturate) {
            for ($i = 0; $i -lt 2048; $i++) {
                $name = 'F' + $i.ToString('D4', [Globalization.CultureInfo]::InvariantCulture)
                $new = Invoke-ZipCompile8StockReservation $state $name ([int]0) 1L
                Assert-ZipCompile8Condition ($new -ceq 'NEW') 'KAT_FIXED_PRECEDENCE'
                Complete-ZipCompile8StockReservation $state ('a' * 64)
                $newComplete++
            }
        }
        $count = $state.distinct
        $bytes = $state.bytes
        $actual = 'OK'
        try {
            $null = Invoke-ZipCompile8StockReservation $state $case.name ([int]$case.root) (
                Get-ZipCompile8FixtureInt64 $case.extent)
        } catch { $actual = $_.Exception.Message }
        Assert-ZipCompile8Condition ($actual -ceq $case.expected -and $state.unknown -eq $case.unknown -and
            $state.distinct -eq $case.distinct -and $state.distinct -eq $count -and
            $state.bytes -eq $case.bytes -and $state.bytes -eq $bytes -and $state.seen.Count -eq $count -and
            $state.fixed.Count -eq 1 -and $state.fixed.ContainsKey('Anchor') -and
            $state.fixed['Anchor'].extent -eq 1024L -and $null -eq $state.pending -and
            -not $state.seen.ContainsKey('Anchor')) 'KAT_FIXED_PRECEDENCE'
        if ($state.unknown) {
            $again = 'OK'
            try {
                $null = Invoke-ZipCompile8StockReservation $state 'Anchor' ([int]0) 1024L
            } catch { $again = $_.Exception.Message }
            Assert-ZipCompile8Condition ($again -ceq 'UNKNOWN_ROLE_CHANGED' -and $state.unknown -and
                $state.distinct -eq $count -and $state.bytes -eq $bytes -and
                $state.seen.Count -eq $count -and $null -eq $state.pending) 'KAT_FIXED_PRECEDENCE'
            $sticky++
        } else {
            $known++
        }
        $rows++
    }
    Assert-ZipCompile8Condition ($rows -eq 5 -and $sticky -eq 3 -and $known -eq 2 -and
        $newComplete -eq 6144 -and $null -eq $script:ZipCompile8JsonOwner) 'KAT_FIXED_PRECEDENCE'
    return ('ZIP_CLEAN_WIN32_COMPILE8_FIXED_IDENTITY R0d PASS controls=5 sticky=3 known=2 ' +
        'newComplete=6144 postUnknown=3 stock=NO compile=NO link=NO raw=NO')
}
