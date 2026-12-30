# Original inert PE32+ import/delay metadata shape. No loader, handle, file or OS call.
function Test-AbiPeZero([byte[]]$raw, [long]$at, [long]$length) {
    for ($i = 0L; $i -lt $length; $i++) {
        if ($raw[[int]($at + $i)] -ne 0) { return $false }
    }
    return $true
}
function Get-AbiPeSpan($image, [long]$rva, [long]$size, [bool]$rawNeeded, [string]$reason) {
    Need ($rva -ge 1L -and $size -ge 1L -and $rva -le $image.imageSize -and
        $size -le ($image.imageSize - $rva)) $reason
    $found = $null
    foreach ($section in $image.sections) {
        if ($rva -ge $section.va -and $rva -lt ($section.va + $section.virtualSize)) {
            [long]$delta = $rva - $section.va
            Need ($null -eq $found -and $size -le ($section.virtualSize - $delta)) $reason
            [long]$available = 0
            [long]$offset = 0
            if ($delta -lt $section.rawSize) {
                $available = [Math]::Min(($section.rawSize - $delta), ($section.virtualSize - $delta))
                $offset = $section.raw + $delta
                Need ($offset -le $image.extent -and $available -le ($image.extent - $offset)) $reason
            }
            $rawBacked = $size -le $available
            Need ((!$rawNeeded) -or $rawBacked) $reason
            $found = [ordered]@{offset=$offset; available=$available; rawBacked=$rawBacked}
        }
    }
    Need ($null -ne $found) $reason
    return $found
}
function Get-AbiPeGeometry([byte[]]$raw, [bool]$expectDll) {
    Need ($null -ne $raw -and $raw.Length -ge 512 -and $raw.Length -le 67108864 -and
        [BitConverter]::IsLittleEndian) 'PE_EXTENT'
    Need ($raw[0] -eq 77 -and $raw[1] -eq 90) 'PE_MZ'
    [long]$pe = [BitConverter]::ToUInt32($raw, 60)
    Need ($pe -ge 64L -and $pe -le 4096L -and $pe -le ($raw.Length - 24L)) 'PE_OFFSET'
    Need ([BitConverter]::ToUInt32($raw, [int]$pe) -eq 17744 -and
        [BitConverter]::ToUInt16($raw, [int]($pe + 4L)) -eq 34404) 'PE_MACHINE'
    [long]$sectionCount = [BitConverter]::ToUInt16($raw, [int]($pe + 6L))
    [long]$optionalBytes = [BitConverter]::ToUInt16($raw, [int]($pe + 20L))
    [long]$characteristics = [BitConverter]::ToUInt16($raw, [int]($pe + 22L))
    [long]$opt = $pe + 24L
    Need ($sectionCount -ge 1L -and $sectionCount -le 96L -and $optionalBytes -eq 240L -and
        $optionalBytes -le ($raw.Length - $opt) -and ($characteristics -band 2L) -ne 0 -and
        ((($characteristics -band 0x2000L) -ne 0) -eq $expectDll)) 'PE_PROFILE'
    Need ([BitConverter]::ToUInt16($raw, [int]$opt) -eq 523 -and
        [BitConverter]::ToUInt32($raw, [int]($opt + 108L)) -eq 16) 'PE_PROFILE'
    [long]$sectionStart = $opt + $optionalBytes
    [long]$sectionEnd = $sectionStart + 40L * $sectionCount
    [long]$imageSize = [BitConverter]::ToUInt32($raw, [int]($opt + 56L))
    [long]$headerSize = [BitConverter]::ToUInt32($raw, [int]($opt + 60L))
    Need ($sectionEnd -le $raw.Length -and $headerSize -ge $sectionEnd -and
        $headerSize -le $raw.Length -and $imageSize -ge $headerSize -and
        $imageSize -le 67108864L) 'PE_IMAGE'
    $sections = [Collections.Generic.List[object]]::new([int]$sectionCount)
    for ($i = 0L; $i -lt $sectionCount; $i++) {
        [int]$at = [int]($sectionStart + 40L * $i)
        [long]$vs = [BitConverter]::ToUInt32($raw, $at + 8)
        [long]$va = [BitConverter]::ToUInt32($raw, $at + 12)
        [long]$rs = [BitConverter]::ToUInt32($raw, $at + 16)
        [long]$rp = [BitConverter]::ToUInt32($raw, $at + 20)
        [long]$allocated = [Math]::Max($vs, $rs)
        Need ($vs -ge 1L -and $va -ge $headerSize -and $va -le $imageSize -and
            $allocated -le ($imageSize - $va)) 'PE_SECTION_VIRTUAL'
        if ($rs -gt 0L) {
            Need ($rp -ge $headerSize -and $rp -le $raw.Length -and
                $rs -le ($raw.Length - $rp)) 'PE_SECTION_RAW'
        } else { Need ($rp -eq 0L) 'PE_SECTION_RAW' }
        foreach ($other in $sections) {
            Need ((($va + $allocated) -le $other.va) -or
                (($other.va + $other.allocated) -le $va)) 'PE_SECTION_ALIAS'
            if ($rs -gt 0L -and $other.rawSize -gt 0L) {
                Need ((($rp + $rs) -le $other.raw) -or
                    (($other.raw + $other.rawSize) -le $rp)) 'PE_SECTION_ALIAS'
            }
        }
        $sections.Add([ordered]@{va=$va; virtualSize=$vs; allocated=$allocated; raw=$rp; rawSize=$rs})
    }
    $dirs = [Collections.Generic.List[object]]::new(16)
    for ($i = 0; $i -lt 16; $i++) {
        [int]$at = [int]($opt + 112L + 8L * $i)
        [long]$rva = [BitConverter]::ToUInt32($raw, $at)
        [long]$size = [BitConverter]::ToUInt32($raw, $at + 4)
        Need ((($rva -eq 0L) -and ($size -eq 0L)) -or
            (($rva -gt 0L) -and ($size -gt 0L))) 'PE_DIRECTORY_PAIR'
        $dirs.Add([ordered]@{rva=$rva; size=$size})
    }
    Need ($dirs[11].rva -eq 0L -and $dirs[14].rva -eq 0L) 'PE_DIRECTORY_PROFILE'
    $direct = $dirs[1]; $delay = $dirs[13]
    Need ($direct.rva -gt 0L -and $direct.size -ge 40L -and $direct.size -le 2580L -and
        ($direct.size % 20L) -eq 0L) 'IMPORT_GEOMETRY'
    if ($delay.rva -ne 0L) {
        Need ((($direct.rva + $direct.size) -le $delay.rva) -or
            (($delay.rva + $delay.size) -le $direct.rva)) 'PE_DIRECTORY_ALIAS'
    }
    return [ordered]@{extent=[long]$raw.Length; imageSize=$imageSize; sections=$sections.ToArray();
        dirs=$dirs.ToArray(); dll=$expectDll}
}
function Get-AbiPeModule([byte[]]$raw, $image, [long]$rva, $work, [string]$reason) {
    $span = Get-AbiPeSpan $image $rva 1L $true $reason
    [int]$cap = [int][Math]::Min(128L, $span.available)
    [int]$length = 0
    $terminal = $false
    for ($i = 0; $i -lt $cap; $i++) {
        Need ($work.stringBytes -lt 1048576L) 'PE_WORK'
        $work.stringBytes++
        [int]$value = $raw[[int]($span.offset + $i)]
        if ($value -eq 0) { $terminal = $true; break }
        Need ((($value -ge 48) -and ($value -le 57)) -or
            (($value -ge 65) -and ($value -le 90)) -or
            (($value -ge 97) -and ($value -le 122)) -or ($value -in @(45,46,95))) $reason
        $length++
    }
    Need ($terminal -and $length -ge 5) $reason
    $name = [Text.Encoding]::ASCII.GetString($raw, [int]$span.offset, $length)
    Need ($name -cmatch '\A[A-Za-z0-9][A-Za-z0-9_.-]*\.[dD][lL][lL]\z') $reason
    return $name
}
function Test-AbiPeSymbol([byte[]]$raw, $image, [long]$rva, $work, [string]$reason) {
    $span = Get-AbiPeSpan $image $rva 3L $true $reason
    [int]$cap = [int][Math]::Min(512L, ($span.available - 2L))
    $terminal = $false
    $length = 0
    for ($i = 0; $i -lt $cap; $i++) {
        Need ($work.stringBytes -lt 1048576L) 'PE_WORK'
        $work.stringBytes++
        [int]$value = $raw[[int]($span.offset + 2L + $i)]
        if ($value -eq 0) { $terminal = $true; break }
        Need ($value -ge 33 -and $value -le 126) $reason
        $length++
    }
    Need ($terminal -and $length -ge 1) $reason
}
function Get-AbiPeThunkTable([byte[]]$raw, $image, [long]$rva, $work, [string]$reason,
        [string]$symbolReason) {
    $span = Get-AbiPeSpan $image $rva 8L $true $reason
    [long]$named = 0
    [long]$ordinal = 0
    [long]$count = 0
    $terminal = $false
    for ($i = 0L; $i -le 8192L; $i++) {
        [long]$delta = 8L * $i
        Need ($delta -le ($span.available - 8L)) $reason
        [int]$at = [int]($span.offset + $delta)
        [long]$lo = [BitConverter]::ToUInt32($raw, $at)
        [long]$hi = [BitConverter]::ToUInt32($raw, $at + 4)
        if ($lo -eq 0L -and $hi -eq 0L) {
            $count = $i; $terminal = $true; break
        }
        Need ($i -lt 8192L -and $work.symbols -lt 32768L) 'PE_WORK'
        if ($hi -eq 0x80000000L) {
            Need ($lo -le 65535L) $reason
            $ordinal++
        } else {
            Need ($hi -eq 0L -and $lo -ge 1L -and $lo -le 0x7fffffffL) $reason
            Test-AbiPeSymbol $raw $image $lo $work $symbolReason
            $named++
        }
        $work.symbols++
    }
    Need ($terminal -and $count -ge 1L -and $count -eq ($named + $ordinal)) $reason
    return [ordered]@{count=$count; named=$named; ordinal=$ordinal; offset=$span.offset;
        bytes=(8L * ($count + 1L))}
}
function Get-AbiPeDirect([byte[]]$raw, $image, $work) {
    $dir = $image.dirs[1]
    Need ($dir.rva -gt 0L -and $dir.size -ge 40L -and $dir.size -le 2580L -and
        ($dir.size % 20L) -eq 0L) 'IMPORT_GEOMETRY'
    $span = Get-AbiPeSpan $image $dir.rva $dir.size $true 'IMPORT_GEOMETRY'
    [long]$rows = [long]($dir.size / 20L)
    Need (Test-AbiPeZero $raw ($span.offset + 20L * ($rows - 1L)) 20L) 'IMPORT_TERMINATOR'
    $iatDir = $image.dirs[12]
    if ($iatDir.rva -ne 0L) {
        $null = Get-AbiPeSpan $image $iatDir.rva $iatDir.size $true 'IMPORT_IAT_DIRECTORY'
    }
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $out = [Collections.Generic.List[object]]::new([int]($rows - 1L))
    for ($i = 0L; $i -lt ($rows - 1L); $i++) {
        [int]$at = [int]($span.offset + 20L * $i)
        Need (!(Test-AbiPeZero $raw $at 20L)) 'IMPORT_TERMINATOR'
        [long]$lookup = [BitConverter]::ToUInt32($raw, $at)
        [long]$stamp = [BitConverter]::ToUInt32($raw, $at + 4)
        [long]$forward = [BitConverter]::ToUInt32($raw, $at + 8)
        [long]$nameRva = [BitConverter]::ToUInt32($raw, $at + 12)
        [long]$iatRva = [BitConverter]::ToUInt32($raw, $at + 16)
        Need ($lookup -gt 0L -and $nameRva -gt 0L -and $iatRva -gt 0L -and
            $stamp -eq 0L -and $forward -eq 0L) 'IMPORT_DESCRIPTOR'
        $name = Get-AbiPeModule $raw $image $nameRva $work 'IMPORT_MODULE'
        Need ($seen.Add($name)) 'IMPORT_MODULE_DUPLICATE'
        $thunk = Get-AbiPeThunkTable $raw $image $lookup $work 'IMPORT_THUNK' 'IMPORT_SYMBOL'
        if ($iatDir.rva -ne 0L) {
            Need ($iatRva -ge $iatDir.rva -and $iatRva -le ($iatDir.rva + $iatDir.size) -and
                $thunk.bytes -le ($iatDir.rva + $iatDir.size - $iatRva)) 'IMPORT_IAT_DIRECTORY'
        }
        $iat = Get-AbiPeSpan $image $iatRva $thunk.bytes $true 'IMPORT_IAT'
        for ($j = 0L; $j -lt $thunk.bytes; $j++) {
            Need ($raw[[int]($iat.offset + $j)] -eq $raw[[int]($thunk.offset + $j)]) 'IMPORT_IAT'
        }
        $out.Add([ordered]@{name=$name; named=$thunk.named; ordinal=$thunk.ordinal; count=$thunk['count']})
    }
    return ,$out.ToArray()
}
function Get-AbiPeDelay([byte[]]$raw, $image, $work) {
    $dir = $image.dirs[13]
    if ($dir.rva -eq 0L) { return ,([object[]]@()) }
    Need ($dir.size -ge 64L -and $dir.size -le 4128L -and
        ($dir.size % 32L) -eq 0L) 'DELAY_GEOMETRY'
    $span = Get-AbiPeSpan $image $dir.rva $dir.size $true 'DELAY_GEOMETRY'
    [long]$rows = [long]($dir.size / 32L)
    Need (Test-AbiPeZero $raw ($span.offset + 32L * ($rows - 1L)) 32L) 'DELAY_TERMINATOR'
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $out = [Collections.Generic.List[object]]::new([int]($rows - 1L))
    for ($i = 0L; $i -lt ($rows - 1L); $i++) {
        [int]$at = [int]($span.offset + 32L * $i)
        Need (!(Test-AbiPeZero $raw $at 32L)) 'DELAY_TERMINATOR'
        [long]$attrs = [BitConverter]::ToUInt32($raw, $at)
        [long]$nameRva = [BitConverter]::ToUInt32($raw, $at + 4)
        [long]$handleRva = [BitConverter]::ToUInt32($raw, $at + 8)
        [long]$iatRva = [BitConverter]::ToUInt32($raw, $at + 12)
        [long]$intRva = [BitConverter]::ToUInt32($raw, $at + 16)
        [long]$bound = [BitConverter]::ToUInt32($raw, $at + 20)
        [long]$unload = [BitConverter]::ToUInt32($raw, $at + 24)
        [long]$stamp = [BitConverter]::ToUInt32($raw, $at + 28)
        Need ($attrs -eq 1L -and $nameRva -gt 0L -and $handleRva -gt 0L -and
            $iatRva -gt 0L -and $intRva -gt 0L -and (($stamp -eq 0L) -or ($bound -gt 0L))) 'DELAY_DESCRIPTOR'
        $name = Get-AbiPeModule $raw $image $nameRva $work 'DELAY_MODULE'
        Need ($seen.Add($name)) 'DELAY_MODULE_DUPLICATE'
        $handle = Get-AbiPeSpan $image $handleRva 8L $false 'DELAY_HANDLE'
        $thunk = Get-AbiPeThunkTable $raw $image $intRva $work 'DELAY_THUNK' 'DELAY_SYMBOL'
        $iat = Get-AbiPeSpan $image $iatRva $thunk.bytes $true 'DELAY_IAT'
        for ($j = 0L; $j -lt $thunk['count']; $j++) {
            Need (!(Test-AbiPeZero $raw ($iat.offset + 8L * $j) 8L)) 'DELAY_IAT'
        }
        Need (Test-AbiPeZero $raw ($iat.offset + 8L * $thunk['count']) 8L) 'DELAY_IAT'
        foreach ($auxRva in @($bound, $unload)) {
            if ($auxRva -ne 0L) {
                $aux = Get-AbiPeSpan $image $auxRva $thunk.bytes $true 'DELAY_AUX'
                Need (Test-AbiPeZero $raw ($aux.offset + 8L * $thunk['count']) 8L) 'DELAY_AUX'
            }
        }
        $out.Add([ordered]@{name=$name; named=$thunk.named; ordinal=$thunk.ordinal; count=$thunk['count'];
            bound=($bound -ne 0L); unload=($unload -ne 0L); handleRaw=$handle.rawBacked})
    }
    return ,$out.ToArray()
}
function Read-AbiPeRecord([byte[]]$raw, [bool]$expectDll) {
    $image = Get-AbiPeGeometry $raw $expectDll
    $work = [ordered]@{symbols=0L; stringBytes=0L}
    $direct = Get-AbiPeDirect $raw $image $work
    $delay = Get-AbiPeDelay $raw $image $work
    Need ($direct.Count -ge 1 -and $direct.Count -le 128 -and $delay.Count -le 128 -and
        $work.symbols -ge 1L -and $work.symbols -le 32768L -and
        $work.stringBytes -le 1048576L) 'PE_WORK'
    return [ordered]@{machine='AMD64'; pe='PE32+'; dll=$image.dll; sections=$image.sections.Count;
        imageBytes=$image.imageSize; direct=$direct; delay=$delay; totalSymbols=$work.symbols;
        stringBytes=$work.stringBytes; symbolNames='NOT_EMITTED'; loader='UNASSESSED'}
}
