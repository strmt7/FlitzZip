# Exact invented-only StageA pure controls; never call actual actor or stock owner.
function Copy-AbiRoleRoster($rows) {
    $out = [Collections.Generic.List[object]]::new($rows.Count)
    foreach ($row in $rows) {
        $copy = [ordered]@{}
        foreach ($key in $row.Keys) { $copy.Add($key, $row[$key]) }
        $out.Add($copy)
    }
    return ,$out.ToArray()
}
function Test-AbiRoleControlSet {
    $roles = Get-AbiStockRoster
    $dirs = Get-AbiStockDirectoryRoster
    $plan = Get-AbiStockPlan $roles $dirs
    Need ($plan.known -eq 19L -and $plan.knownBytes -eq 52217805L -and $plan.peCount -eq 5L -and
        $plan.peBytes -eq 29957232L -and $plan.markCalls -eq 1186L -and $plan.readBytes -eq 133795738L) 'KAT_ROLE'
    [string[]]$expected = @('ROLE_COUNT','ROLE_ALIAS','ROLE_ALIAS','ROLE_PATH','ROLE_PIN','ROLE_PIN',
        'ROLE_PIN','ROLE_PE_KIND','ROLE_TOTAL','ROLE_ROSTER','ROLE_PATH')
    $refused = 0
    for ($i = 0; $i -lt $expected.Count; $i++) {
        $r = Copy-AbiRoleRoster $roles
        switch ($i) {
            0 { $r = $r[0..24] }
            1 { $r[1].path = $r[0].path }
            2 { $r[1].path = 'C:\' + $r[0].path.Substring(3).ToLowerInvariant() }
            3 { $r[1].path = 'C:\\A\\..\\B' }
            4 { $r[0].bytes = $r[0].cap + 1L }
            5 { $r[19].sha = 'a' * 64 }
            6 { $r[0].git1 = 'a' * 40 }
            7 { $r[2].peKind = 'NONE' }
            8 { $r[0].bytes = $r[0].bytes + 1L }
            9 { $r[0].role = 'OTHER' }
            10 { $r[1].path = 'C:\Program Files\PowerShell\7\invented.dll' }
        }
        $why = ''
        try { $null = Get-AbiStockPlan $r $dirs }
        catch { $why = $_.Exception.Message }
        Need (Exact $why $expected[$i]) 'KAT_ROLE'
        $refused++
    }
    Need ($refused -eq 11) 'KAT_ROLE'
    Write-Output 'ZIP_NATIVE_ABI_STAGEA_ROLE_NEUTRAL positive=1 refused=11 stock=NO compile=NO'
}
function Test-AbiPeContract([string]$text) {
    Need (Exact (Hex ([Text.Encoding]::UTF8.GetBytes($text))) '96c8b0616cd217a511a22493119d1c30d9ad1699bd703ad5cb6cd79866bf19a1') 'KAT_PE_FIXTURE'
    $fixture = ConvertFrom-Json -InputObject $text -AsHashtable -Depth 12 -ErrorAction Stop
    Need ($fixture.baseHexChunks.Count -eq 64) 'KAT_PE_FIXTURE'
    foreach ($chunk in $fixture.baseHexChunks) {
        Need ($chunk -is [string] -and $chunk -cmatch '\A[0-9a-f]{64}\z') 'KAT_PE_FIXTURE'
    }
    [byte[]]$base = [Convert]::FromHexString(($fixture.baseHexChunks -join ''))
    Need ($base.Length -eq 2048 -and (Exact (Hex $base) $fixture.baseSha) -and
        $fixture.cases.Count -eq 56) 'KAT_PE_FIXTURE'
    $positive = 0
    $refused = 0
    foreach ($case in $fixture.cases) {
        [byte[]]$raw = $base.Clone()
        foreach ($patch in $case.patches) {
            [byte[]]$bytes = [Convert]::FromHexString($patch.hex)
            [long]$offset = $patch.offset
            Need ($offset -ge 0L -and $offset -le $raw.Length -and $bytes.Length -gt 0 -and
                $bytes.Length -le ($raw.Length - $offset)) 'KAT_PE_FIXTURE'
            [Array]::Copy($bytes, 0, $raw, [int]$offset, $bytes.Length)
        }
        Need (Exact (Hex $raw) $case.sha) 'KAT_PE_FIXTURE'
        $why = ''
        $got = $null
        try { $got = Read-AbiPeRecord $raw $case.expectedDll }
        catch { $why = $_.Exception.Message }
        if (Exact $case.reason 'OBSERVED') {
            Need ((Exact $why '') -and $null -ne $got -and
                (Exact $got.machine 'AMD64') -and (Exact $got.pe 'PE32+') -and
                $got.dll -eq $case.expectedDll -and $got.sections -eq $case.expected.sections -and
                $got.imageBytes -eq $case.expected.imageBytes -and
                $got.totalSymbols -eq $case.expected.totalSymbols -and
                $got.stringBytes -eq $case.expected.stringBytes -and
                $got.direct.Count -eq $case.expected.direct.Count -and
                $got.delay.Count -eq $case.expected.delay.Count -and
                (Exact $got.symbolNames 'NOT_EMITTED') -and (Exact $got.loader 'UNASSESSED')) 'KAT_PE_RESULT'
            for ($i = 0; $i -lt $got.direct.Count; $i++) {
                $g = $got.direct[$i]; $e = $case.expected.direct[$i]
                Need ((Exact $g.name $e[0]) -and $g.named -eq $e[1] -and
                    $g.ordinal -eq $e[2] -and $g['count'] -eq $e[3]) 'KAT_PE_RESULT'
            }
            for ($i = 0; $i -lt $got.delay.Count; $i++) {
                $g = $got.delay[$i]; $e = $case.expected.delay[$i]
                Need ((Exact $g.name $e[0]) -and $g.named -eq $e[1] -and
                    $g.ordinal -eq $e[2] -and $g['count'] -eq $e[3] -and $g.bound -eq $e[4] -and
                    $g.unload -eq $e[5] -and $g.handleRaw -eq $e[6]) 'KAT_PE_RESULT'
            }
            $positive++
        } else {
            Need ($null -eq $got -and (Exact $why $case.reason)) 'KAT_PE_RESULT'
            $refused++
        }
        [Array]::Clear($raw)
    }
    Need ($positive -eq 4 -and $refused -eq 52 -and (Exact (Hex $base) $fixture.baseSha)) 'KAT_PE_RESULT'
    [Array]::Clear($base)
    Write-Output 'ZIP_NATIVE_ABI_STAGEA_PE_NEUTRAL positive=4 refused=52 invented=YES stock=NO loader=NO compile=NO'
}

function Test-AbiRuntimeProfileControl {
    $cases = @(
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$true},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.EXE';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$true},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.Exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.eXe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\PWSH.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\program files\PowerShell\7\pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\6\pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:/Program Files/PowerShell/7/pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='\\?\C:\Program Files\PowerShell\7\pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe ';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process=('C:\Program Files\PowerShell\7\pwsh.exe'+[char]0);
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process=$null;
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process=123;
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.DLL'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.EXE';
            sma='C:\Program Files\PowerShell\6\System.Management.Automation.dll'; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma=$null; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.EXE';
            sma=''; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma=123; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma='C:\Program Files\PowerShell\7\System.Management.Automation.dll '; expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma=('C:\Program Files\PowerShell\7\System.Management.Automation.dll'+[char]0); expected=$false},
        [ordered]@{process='C:\Program Files\PowerShell\7\pwsh.exe';
            sma=('C:\Program Files\PowerShell\7\System.Management.Aut'+[char]0x03bf+'mation.dll'); expected=$false}
    )
    Need ($cases.Count -eq 22) 'KAT_RUNTIME_PROFILE'
    $positive = 0
    $refused = 0
    foreach ($case in $cases) {
        $got = Test-AbiRuntimeProfile $case.process $case.sma
        Need ($got -is [bool] -and $got -eq $case.expected) 'KAT_RUNTIME_PROFILE'
        if ($got) { $positive++ } else { $refused++ }
    }
    Need ($positive -eq 2 -and $refused -eq 20) 'KAT_RUNTIME_PROFILE'
    Write-Output 'ZIP_NATIVE_ABI_STAGEA_RUNTIME_PROFILE_NEUTRAL positive=2 refused=20 exactOnly=YES stock=NO compile=NO loader=NO raw=NO'
}
