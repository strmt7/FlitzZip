# Build in a fresh directory so concurrent runs and restored timestamps cannot reuse another executable.
# The same cases are registered in the Windows suite and run individually through CTest.
param()
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'native_test_selection.ps1')

$source = 'tests/cpp/test_cpu_scheduling.cpp'
$selection = Get-FlitzZipNativeTestSelection -Paths @($source) -Root $root
if ($selection.mode -cne 'component' -or -not $selection.tests.Count -or $selection.requireHip -or
    @($selection.roles | Where-Object role -CNE 'Correctness').Count) {
    throw 'The portable scheduling cases must belong to the native CPU correctness suite.'
}

$build = Join-Path ([IO.Path]::GetTempPath()) ('flitzzip-cpu-scheduling-' + [guid]::NewGuid().ToString('N'))
$generator = @()
if ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) {
    . (Join-Path $PSScriptRoot 'cmake_toolchain.ps1')
    $cmake = Find-CMake -RepoRoot $root
    $generator = @('-G', (Find-CMakeGenerator -Requested '' -BuildRoot $build), '-A', 'x64')
} else {
    $cmake = (Get-Command cmake -CommandType Application -ErrorAction Stop).Source
}
$ctest = Join-Path (Split-Path -Parent $cmake) ('ctest' + [IO.Path]::GetExtension($cmake))
New-Item -ItemType Directory -Path $build -ErrorAction Stop | Out-Null
try {
    & $cmake -S (Join-Path $root 'tests/portable') -B $build @generator '-DCMAKE_BUILD_TYPE=Release'
    if ($LASTEXITCODE -ne 0) { throw 'CPU scheduling CMake configuration failed.' }
    & $cmake --build $build --config Release
    if ($LASTEXITCODE -ne 0) { throw 'CPU scheduling compilation failed.' }
    $report = Join-Path $build 'scheduling.xml'
    & $ctest --test-dir $build -C Release -L '^correctness$' --no-tests=error --output-on-failure --output-junit $report
    if ($LASTEXITCODE -ne 0) { throw 'CPU scheduling CTest failed.' }

    # CTest can succeed with a disabled or missing case. Match each actual native pass to its CTest registration.
    $cases = @(([xml](Get-Content -LiteralPath $report -Raw)).testsuite.testcase)
    if (Compare-Object -ReferenceObject $selection.tests -DifferenceObject @($cases.name) -CaseSensitive) {
        throw 'Portable CTest registrations differ from the Windows scheduling cases.'
    }
    foreach ($case in $cases) {
        $passes = [regex]::Matches([string]$case.'system-out', '(?m)^\[PASS\] (?<name>\w+)\r?$')
        if ($case.status -cne 'run' -or $passes.Count -ne 1 -or $passes[0].Groups['name'].Value -cne $case.name) {
            throw "CTest did not run its exact native scheduling case: $($case.name)"
        }
    }
} finally {
    Remove-Item -LiteralPath $build -Recurse -Force
}
