# Source-only fixed-role formatter invocation and direct owner derivative.
# Caller must first prove the exact held tool/stock bodies and all owned source,
# style and scratch roles. This module does not establish that authority.
function Assert-FixedFormatGate([bool]$Condition,[string]$Reason) {
    if (!$Condition) {throw $Reason}
}
function Get-FixedCppFormatInvocation([string]$Root,[string]$ToolPath,[string]$Phase,
                                      [int]$RoleOrdinal,[int]$DirectOrdinal) {
    # Fixed local scratch path grammar is lexical only, not a held identity.
    Assert-FixedFormatGate ($Root -cmatch '\A[A-Z]:\\[A-Za-z0-9._-]+(?:\\[A-Za-z0-9._-]+)*\z' -and
        $Root.Length -le 180) 'FORMAT_ROOT_SHAPE'
    foreach ($piece in $Root.Substring(3).Split([char]92)) {
        Assert-FixedFormatGate ($piece -cnotin @('.','..') -and !$piece.EndsWith('.',[StringComparison]::Ordinal)) 'FORMAT_ROOT_SHAPE'
    }
    Assert-FixedFormatGate ($ToolPath -cmatch '\A[A-Z]:\\[A-Za-z0-9._-]+(?:\\[A-Za-z0-9._-]+)*\z' -and
        $ToolPath.Length -le 240 -and [IO.Path]::IsPathFullyQualified($ToolPath) -and
        [IO.Path]::GetFileName($ToolPath) -ceq 'clang-format.exe') 'FORMAT_TOOL_SHAPE'
    foreach ($piece in $ToolPath.Substring(3).Split([char]92)) {
        Assert-FixedFormatGate ($piece -cnotin @('.','..') -and !$piece.EndsWith('.',[StringComparison]::Ordinal)) 'FORMAT_TOOL_SHAPE'
    }
    $roles=@(
        'src/bzip2/bzip2_stream.cpp',
        'src/gzip/gzip_stream.cpp',
        'src/xz/xz_stream.cpp',
        'src/zstd/zstd_stream.cpp',
        'src/lzma/lzma_adapter.cpp',
        'tests/cpp/test_compression_stream_io.cpp',
        'src/core/decoder_window_bounds.hpp',
        'tests/cpp/wim_xpress32_decode.hpp',
        'tests/cpp/wim_xpress32_stock_compare.hpp',
        'tests/cpp/wim_cabinet_stock_tests.cpp'
    )
    Assert-FixedFormatGate ($roles.Count -eq 10 -and $DirectOrdinal -ge 0 -and $DirectOrdinal -lt 31) 'FORMAT_DIRECT_SCOPE'
    $style=[IO.Path]::Combine($Root,'style','.clang-format')
    $work=[IO.Path]::Combine($Root,'work')
    $scratch=[IO.Path]::Combine($Root,'temp')
    $homeDir=[IO.Path]::Combine($Root,'home')
    $variables=[ordered]@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';
        PATH='C:\Windows\System32';TEMP=$scratch;TMP=$scratch;HOME=$homeDir;USERPROFILE=$homeDir}
    $source=$null
    if ($Phase -ceq 'VERSION') {
        Assert-FixedFormatGate ($DirectOrdinal -eq 0 -and $RoleOrdinal -eq -1) 'FORMAT_DIRECT_SEQUENCE'
        $argv=@('--version');$cap=512
    } else {
        $phases=@('XML','FORMAT','REPEAT')
        $phaseOrdinal=[Array]::IndexOf($phases,$Phase)
        Assert-FixedFormatGate ($phaseOrdinal -ge 0 -and $RoleOrdinal -ge 0 -and $RoleOrdinal -lt $roles.Count -and
            $DirectOrdinal -eq (1+3*$RoleOrdinal+$phaseOrdinal)) 'FORMAT_DIRECT_SEQUENCE'
        $base=if ($Phase -ceq 'REPEAT') {'repeat'} else {'input'}
        $source=[IO.Path]::Combine($Root,$base,$roles[$RoleOrdinal].Replace('/',[string][char]92))
        Assert-FixedFormatGate ($source.Length -le 240 -and $style.Length -le 240) 'FORMAT_SOURCE_SHAPE'
        $argv=@(('--style=file:'+$style),'--fallback-style=none','--Werror','--fail-on-incomplete-format')
        if ($Phase -ceq 'XML') {$argv+=@('--output-replacements-xml');$cap=65536}
        else {$cap=196608}
        $argv+=@($source)
    }
    return [ordered]@{tool=$ToolPath;cwd=$work;variables=$variables;arguments=[string[]]$argv;
        source=$source;stdoutCap=$cap;stderrCap=4096;phase=$Phase;roleOrdinal=$RoleOrdinal;directOrdinal=$DirectOrdinal}
}

function Invoke-FixedCppFormatDirect([string]$Root,[string]$ToolPath,[string]$Phase,[int]$RoleOrdinal) {
    Assert-FixedFormatGate (-not $script:formatUnknownDirect -and -not $script:formatFailed -and
        $script:formatDirectCount -ge 0 -and $script:formatDirectCount -lt 31 -and
        $script:formatWatch.ElapsedMilliseconds-lt600000) 'FORMAT_DIRECT_SCOPE'
    # Any refusal after scope admission, even before Start, is sticky.
    $script:formatFailed=$true
    $invocation=Get-FixedCppFormatInvocation $Root $ToolPath $Phase $RoleOrdinal $script:formatDirectCount
    $milliseconds=60000
    $directOrdinal=$script:formatDirectCount
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$invocation.tool;$start.WorkingDirectory=$invocation.cwd;$start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true;$start.RedirectStandardError=$true;$start.RedirectStandardInput=$true;$start.CreateNoWindow=$true
    $start.Environment.Clear()
    foreach($k in $invocation.variables.Keys){$start.Environment[$k]=[string]$invocation.variables[$k]}
    foreach($arg in $invocation.arguments){$start.ArgumentList.Add($arg)}
    $p=[Diagnostics.Process]::new();$p.StartInfo=$start
    $script:formatUnknownDirect=$true;$script:formatDirectCount++
    $watch=[Diagnostics.Stopwatch]::StartNew()
    Assert-FixedFormatGate ($p.Start()) 'FORMAT_DIRECT_START'
    $p.StandardInput.Close()
    # Process.Close leaves caller-accessed SyncMode readers to their owner.
    # Retain exactly these two readers; their BaseStreams are borrowed.
    $stdoutOwner=$p.StandardOutput
    $stderrOwner=$p.StandardError
    $out=[byte[]]::new($invocation.stdoutCap+1);$err=[byte[]]::new($invocation.stderrCap+1)
    $states=@(
      [pscustomobject]@{stream=$stdoutOwner.BaseStream;buffer=$out;limit=$invocation.stdoutCap;used=0;eof=$false;task=$null},
      [pscustomobject]@{stream=$stderrOwner.BaseStream;buffer=$err;limit=$invocation.stderrCap;used=0;eof=$false;task=$null}
    )
    foreach($s in $states){
        Assert-FixedFormatGate ($s.buffer.Length-eq($s.limit+1) -and $s.limit-in@(512,65536,196608,4096)) 'FORMAT_DIRECT_BUFFER_GEOMETRY'
        $s.task=$s.stream.ReadAsync($s.buffer,0,$s.buffer.Length)
    }
    while($true){
        foreach($s in $states){
            if($s.eof -or -not $s.task.IsCompleted){continue}
            $n=[int]$s.task.GetAwaiter().GetResult()
            Assert-FixedFormatGate ($n -ge 0 -and $n -le $s.buffer.Length-$s.used) 'FORMAT_DIRECT_READ'
            if($n -eq 0){$s.eof=$true;continue}
            $s.used+=$n
            Assert-FixedFormatGate ($s.used-le$s.limit) 'FORMAT_DIRECT_OUTPUT_CAP'
            $next=$s.buffer.Length-$s.used
            Assert-FixedFormatGate ($next-gt0) 'FORMAT_DIRECT_POSITIVE_READ'
            $s.task=$s.stream.ReadAsync($s.buffer,$s.used,$next)
        }
        if($states[0].eof -and $states[1].eof -and $p.HasExited){break}
        Assert-FixedFormatGate ($watch.ElapsedMilliseconds -lt $milliseconds -and $script:formatWatch.ElapsedMilliseconds-lt600000) 'FORMAT_DIRECT_DEADLINE'
        [Threading.Thread]::Sleep(10)
    }
    # Measured R5: HasExited and dual EOF can precede the process-handle signal.
    # Preserve the first zero-wait observation; at most one bounded natural wait
    # only if it is false, with unchanged local and aggregate deadlines.
    $localMs=$watch.ElapsedMilliseconds;$localGood=$localMs -lt $milliseconds
    $globalMs=-1L;$globalGood=$false;$wait0Called=$false;$wait0Good=$false
    $waitBound=0;$waitCalled=$false;$waitGood=$false
    $preWaitLocal=-1L;$preWaitGlobal=-1L;$postLocal=-1L;$postGlobal=-1L
    if($localGood){
        $globalMs=$script:formatWatch.ElapsedMilliseconds;$globalGood=$globalMs-lt600000
        if($globalGood){
            $wait0Called=$true;$wait0Good=$p.WaitForExit(0);$waitGood=$wait0Good
            if(-not $wait0Good){
                $preWaitLocal=$watch.ElapsedMilliseconds;$preWaitGlobal=$script:formatWatch.ElapsedMilliseconds
                $remaining=[Math]::Min([long]$milliseconds-$preWaitLocal,600000L-$preWaitGlobal)
                $bounded=[Math]::Min(250L,$remaining-1L)
                if($bounded-gt0){
                    $waitBound=[int]$bounded;$waitCalled=$true;$waitGood=$p.WaitForExit($waitBound)
                }
            }
        }
    }
    $postLocal=$watch.ElapsedMilliseconds;$postGlobal=$script:formatWatch.ElapsedMilliseconds
    $postGood=$postLocal-lt$milliseconds -and $postGlobal-lt600000
    $retireGood=$localGood -and $globalGood -and $waitGood -and $postGood
    if($waitCalled -or -not $retireGood){
        Write-Information -InformationAction Continue -MessageData ("FIXED_CPP_FORMAT_DIRECT_RETIRE_SIGNAL direct_ordinal={0} local_ms={1} aggregate_ms={2} wait0_called={3} wait0_signaled={4} pre_wait_local_ms={5} pre_wait_aggregate_ms={6} wait_ms={7} wait_called={8} bounded_wait_signaled={9} post_local_ms={10} post_aggregate_ms={11} post_within={12} retire_gate={13} stdout_eof=1 stderr_eof=1 has_exited_observed=1" -f
            $directOrdinal,$localMs,$globalMs,[int]$wait0Called,[int]$wait0Good,$preWaitLocal,$preWaitGlobal,$waitBound,[int]$waitCalled,[int]($waitCalled -and $waitGood),$postLocal,$postGlobal,[int]$postGood,[int]$retireGood)
    }
    # Even a signaled wait cannot create an exit receipt after either deadline.
    Assert-FixedFormatGate ($retireGood) 'FORMAT_DIRECT_RETIRE'
    # Copies and all owner retirements are one sticky terminal transaction.
    # A failed copy/clear/close cannot release unknownDirect or a successor.
    $result=$null
    try {
        $stdout=[byte[]]::new($states[0].used)
        [Array]::Copy($out,0,$stdout,0,$states[0].used)
        $result=[pscustomobject]@{code=$p.ExitCode;stdout=$stdout;
            outBytes=$states[0].used;errBytes=$states[1].used;directOrdinal=$directOrdinal}
        Assert-FixedFormatGate ($script:formatDirectBytes -le (3998208L-$result.outBytes) -and
            $script:formatDirectBytes -ge 0) 'FORMAT_DIRECT_AGGREGATE'
        $script:formatDirectBytes+=$result.outBytes
        if ($Phase -ceq 'XML') {
            Assert-FixedFormatGate ($script:formatXmlBytes -ge 0 -and
                $script:formatXmlBytes -le (65536L-$result.outBytes)) 'FORMAT_XML_AGGREGATE'
            $script:formatXmlBytes+=$result.outBytes
        }
    } finally {
        try { [Array]::Clear($out,0,$out.Length) }
        finally {
            try { [Array]::Clear($err,0,$err.Length) }
            finally {
                try { $stdoutOwner.Dispose() }
                finally {
                    try { $stderrOwner.Dispose() }
                    finally { $p.Dispose() }
                }
            }
        }
    }
    $script:formatUnknownDirect=$false
    Assert-FixedFormatGate ($result.code -eq 0 -and $result.errBytes -eq 0 -and
        $result.outBytes -gt 0 -and $result.stdout.Length -eq $result.outBytes) 'FORMAT_DIRECT_RESULT'
    $script:formatFailed=$false
    return $result
}

function Test-FixedCppFormatInvocation {
    # These are lexical synthetic paths only; no file/child access.
    $root='C:\fixture\fixed-format'
    $tool='C:\fixture\clang-format.exe'
    $expectedStyle='--style=file:C:\fixture\fixed-format\style\.clang-format'
    $version=Get-FixedCppFormatInvocation $root $tool 'VERSION' -1 0
    Assert-FixedFormatGate ($version.arguments.Count -eq 1 -and $version.arguments[0] -ceq '--version' -and
        $null -eq $version.source -and $version.stdoutCap -eq 512 -and $version.stderrCap -eq 4096 -and
        $version.directOrdinal -eq 0 -and $version.roleOrdinal -eq -1 -and
        $version.tool -ceq $tool -and $version.cwd -ceq 'C:\fixture\fixed-format\work') 'FORMAT_INVOCATION_PURE'
    $expectedVariables=[ordered]@{SystemRoot='C:\Windows';WINDIR='C:\Windows';SystemDrive='C:';
        PATH='C:\Windows\System32';TEMP='C:\fixture\fixed-format\temp';TMP='C:\fixture\fixed-format\temp';
        HOME='C:\fixture\fixed-format\home';USERPROFILE='C:\fixture\fixed-format\home'}
    Assert-FixedFormatGate ($version.variables.Count -eq 8) 'FORMAT_INVOCATION_PURE'
    foreach ($key in $expectedVariables.Keys) {
        Assert-FixedFormatGate ($version.variables[$key] -ceq $expectedVariables[$key]) 'FORMAT_INVOCATION_PURE'
    }
    $expectedRoles=@(
        'src\bzip2\bzip2_stream.cpp',
        'src\gzip\gzip_stream.cpp',
        'src\xz\xz_stream.cpp',
        'src\zstd\zstd_stream.cpp',
        'src\lzma\lzma_adapter.cpp',
        'tests\cpp\test_compression_stream_io.cpp',
        'src\core\decoder_window_bounds.hpp',
        'tests\cpp\wim_xpress32_decode.hpp',
        'tests\cpp\wim_xpress32_stock_compare.hpp',
        'tests\cpp\wim_cabinet_stock_tests.cpp'
    )
    $positive=1;$directOrdinal=1
    foreach ($role in 0..9) {
        foreach ($kind in @('XML','FORMAT','REPEAT')) {
            $result=Get-FixedCppFormatInvocation $root $tool $kind $role $directOrdinal
            $expectedBase=if ($kind -ceq 'REPEAT') {'C:\fixture\fixed-format\repeat\'} else {'C:\fixture\fixed-format\input\'}
            $expectedSource=$expectedBase+$expectedRoles[$role]
            $argsExpected=@($expectedStyle,'--fallback-style=none','--Werror','--fail-on-incomplete-format')
            $expectedCap=196608
            if ($kind -ceq 'XML') {$argsExpected+=@('--output-replacements-xml');$expectedCap=65536}
            $argsExpected+=@($expectedSource)
            Assert-FixedFormatGate ($result.source -ceq $expectedSource -and $result.stdoutCap -eq $expectedCap -and
                $result.stderrCap -eq 4096 -and $result.phase -ceq $kind -and $result.roleOrdinal -eq $role -and
                $result.directOrdinal -eq $directOrdinal -and $result.arguments.Count -eq $argsExpected.Count -and
                $result.cwd -ceq $version.cwd -and $result.tool -ceq $tool -and $result.variables.Count -eq 8) 'FORMAT_INVOCATION_PURE'
            for ($i=0;$i -lt $argsExpected.Count;++$i) {
                Assert-FixedFormatGate ($result.arguments[$i] -ceq $argsExpected[$i]) 'FORMAT_INVOCATION_PURE'
            }
            foreach ($key in $expectedVariables.Keys) {
                Assert-FixedFormatGate ($result.variables[$key] -ceq $expectedVariables[$key]) 'FORMAT_INVOCATION_PURE'
            }
            ++$positive;++$directOrdinal
        }
    }
    $cases=@(
        ,@('relative',$tool,'VERSION',-1,0,'FORMAT_ROOT_SHAPE')
        ,@('c:\fixture\fixed-format',$tool,'VERSION',-1,0,'FORMAT_ROOT_SHAPE')
        ,@('\\server\share\fixed-format',$tool,'VERSION',-1,0,'FORMAT_ROOT_SHAPE')
        ,@('C:\fixture\..\fixed-format',$tool,'VERSION',-1,0,'FORMAT_ROOT_SHAPE')
        ,@('C:\fixture\fixed-format.',$tool,'VERSION',-1,0,'FORMAT_ROOT_SHAPE')
        ,@(('C:\'+('a'*178)),$tool,'VERSION',-1,0,'FORMAT_ROOT_SHAPE')
        ,@($root,'C:\fixture\other.exe','VERSION',-1,0,'FORMAT_TOOL_SHAPE')
        ,@($root,'\\server\share\clang-format.exe','VERSION',-1,0,'FORMAT_TOOL_SHAPE')
        ,@($root,'clang-format.exe','VERSION',-1,0,'FORMAT_TOOL_SHAPE')
        ,@($root,'C:\fixture\..\clang-format.exe','VERSION',-1,0,'FORMAT_TOOL_SHAPE')
        ,@($root,$tool,'format',0,2,'FORMAT_DIRECT_SEQUENCE')
        ,@($root,$tool,'VERSION',0,0,'FORMAT_DIRECT_SEQUENCE')
        ,@($root,$tool,'VERSION',-1,1,'FORMAT_DIRECT_SEQUENCE')
        ,@($root,$tool,'XML',10,1,'FORMAT_DIRECT_SEQUENCE')
        ,@($root,$tool,'XML',0,2,'FORMAT_DIRECT_SEQUENCE')
        ,@($root,$tool,'REPEAT',9,31,'FORMAT_DIRECT_SCOPE')
        ,@($root,$tool,'XML',-1,1,'FORMAT_DIRECT_SEQUENCE')
    )
    $refused=0
    foreach ($case in $cases) {
        $cause=''
        try {
            $null=Get-FixedCppFormatInvocation $case[0] $case[1] $case[2] $case[3] $case[4]
        } catch { $cause=$_.Exception.Message }
        Assert-FixedFormatGate ($cause -ceq $case[5]) 'FORMAT_INVOCATION_PURE'
        ++$refused
    }
    Assert-FixedFormatGate ($positive -eq 31 -and $directOrdinal -eq 31 -and $refused -eq 17) 'FORMAT_INVOCATION_PURE'
    Write-Information -InformationAction Continue -MessageData (
        'FLITZ_FIXED_CPP_FORMAT_INVOCATION_PURE positive=31 refused=17 direct=0 io=0')
}

