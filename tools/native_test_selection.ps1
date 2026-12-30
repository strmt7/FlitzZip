# Purpose: Decode canonical changed-path metadata consistently across Windows PowerShell and PowerShell 7.
# Inputs: Base64 contains a UTF-8 JSON array of normalized checkout-relative path strings.
# Outputs: Returns path strings; rejects malformed encoding, non-array JSON and unsafe or empty paths.
function ConvertFrom-FlitzZipNativeSelectionPath {
    param([Parameter(Mandatory = $true)][string]$Base64)
    $text = [Text.UTF8Encoding]::new($false, $true).GetString([Convert]::FromBase64String($Base64))
    if (-not $text.TrimStart().StartsWith('[')) { throw 'Native selection requires a JSON path array.' }
    $parsed = ConvertFrom-Json -InputObject $text
    $paths = @($parsed)
    if (-not $paths.Count -or @($paths | Where-Object { $_ -isnot [string] -or
                [string]::IsNullOrWhiteSpace($_) -or $_ -match '(^/|\\|(^|/)\.\.(/|$)|:)' }).Count) {
        throw 'Native selection requires normalized checkout-relative changed paths.'
    }
    return $paths
}

# Purpose: Prevent source inventories from selecting registrations absent in a supported Windows build.
# Inputs: Text and Source identify a registered test source; only positive Windows platform guards are known.
# Outputs: Rejects conditional registrations with unknown configuration truth; conditions inside test bodies remain valid.
function Assert-FlitzZipNativeRegistrationCondition {
    param([string]$Text, [string]$Source)
    $conditions = [Collections.Generic.List[bool]]::new()
    foreach ($line in ($Text -split '\r?\n')) {
        if ($line -match '^\s*#\s*(if|ifdef|ifndef)\b(?<condition>.*)$') {
            $directive = $Matches[1]
            $condition = $Matches['condition'].Trim()
            $known = ($directive -eq 'ifdef' -and $condition -eq '_WIN32') -or
                ($directive -eq 'if' -and $condition -match '^defined\s*\(\s*_WIN32\s*\)$')
            $conditions.Add(-not $known)
        } elseif ($line -match '^\s*#\s*(else|elif)\b') {
            if (-not $conditions.Count) { throw "Unbalanced native test condition: $Source" }
            $conditions[$conditions.Count - 1] = $true
        } elseif ($line -match '^\s*#\s*endif\b') {
            if (-not $conditions.Count) { throw "Unbalanced native test condition: $Source" }
            $conditions.RemoveAt($conditions.Count - 1)
        } elseif ($line -match '^\s*TEST_CASE\s*\(' -and $conditions.Contains($true)) {
            throw "Native test registration has an unsupported build condition: $Source"
        }
    }
    if ($conditions.Count) { throw "Unbalanced native test condition: $Source" }
}

# Purpose: Read the Windows release target's initial and conditional native test sources.
# Inputs: Root is a checkout containing the CMake object target and TEST_CASE registrations.
# Outputs: Returns unique source/name records; rejects unsupported target statements and duplicate registrations.
function Get-FlitzZipNativeTestInventory {
    param([string]$Root = (Split-Path -Parent $PSScriptRoot))
    $cmake = Get-Content -LiteralPath (Join-Path $Root 'CMakeLists.txt') -Raw
    $target = [regex]::Match($cmake, '(?s)add_library\(\s*flitzzip_test_objects\s+OBJECT(?<sources>.*?)\)')
    if (-not $target.Success) { throw 'Cannot resolve the native test object target; review its registration.' }
    $extensions = @([regex]::Matches($cmake, '(?ms)^\s*target_sources\(\s*flitzzip_test_objects\s+PRIVATE(?<sources>.*?)\)'))
    $targetStatements = @([regex]::Matches($cmake, '(?m)^\s*target_sources\(\s*flitzzip_test_objects\b'))
    if ($extensions.Count -ne $targetStatements.Count) {
        throw 'Unsupported native test object target_sources statement; review its registration.'
    }
    $sourceTexts = @($target.Groups['sources'].Value) + @($extensions | ForEach-Object { $_.Groups['sources'].Value })
    $sources = @($sourceTexts | ForEach-Object { [regex]::Matches($_, 'tests/cpp/[\w/-]+\.cpp') |
            ForEach-Object { $_.Value } } | Sort-Object -Unique)
    if (-not $sources.Count) { throw 'Native test object target contains no registered test sources.' }
    $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($source in $sources) {
        $text = Get-Content -LiteralPath (Join-Path $Root $source) -Raw
        Assert-FlitzZipNativeRegistrationCondition -Text $text -Source $source
        $cases = [regex]::Matches($text, '(?m)^TEST_CASE\((?<name>\w+)(?:, TestExecutionRole::(?<role>Correctness|Measurement))?\)\s*\{')
        if ($cases.Count -ne [regex]::Matches($text, '(?m)^\s*TEST_CASE\s*\(').Count) {
            throw "Native test source contains unsupported registration syntax: $source"
        }
        if (-not $cases.Count -and $source -ne 'tests/cpp/test_main.cpp') {
            throw "Registered test source has no recognized cases: $source"
        }
        foreach ($case in $cases) {
            $name = $case.Groups['name'].Value
            if (-not $names.Add($name)) { throw "Duplicate native test registration: $name" }
            $role = if ($case.Groups['role'].Success) { $case.Groups['role'].Value } else { 'Correctness' }
            [pscustomobject]@{ source = $source; name = $name; role = $role }
        }
    }
}

# Admit every registered CTest suite before the restricted driver launches any
# test. Extra non-role labels are permitted; missing/ambiguous execution roles,
# duplicate names or a new mixed registry require an explicit implementation review.
function Assert-FlitzZipCTestExecutionInventory {
    param([Parameter(Mandatory = $true)]$Inventory)
    if ($Inventory.kind -cne 'ctestInfo' -or $Inventory.version.major -ne 1 -or
        $Inventory.tests -isnot [array] -or -not $Inventory.tests.Count) {
        throw 'Correctness-only CTest requires a complete version-one test inventory.'
    }
    $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $mixed = 0
    $correctness = 0
    foreach ($test in $Inventory.tests) {
        if ($test.name -isnot [string] -or [string]::IsNullOrWhiteSpace($test.name) -or -not $names.Add($test.name)) {
            throw 'Correctness-only CTest requires unique nonempty suite names.'
        }
        $properties = @($test.properties | Where-Object name -CEQ 'LABELS')
        $roles = @($properties | ForEach-Object { $_.value } | Where-Object {
            $_ -cin @('correctness', 'measurement', 'mixed-native')
        })
        if ($properties.Count -ne 1 -or $properties[0].value -isnot [array] -or $roles.Count -ne 1) {
            throw "CTest suite has an unclassified or ambiguous execution role: $($test.name)"
        }
        if ($roles[0] -ceq 'mixed-native') {
            if ($test.name -cne 'flitzzip_tests') { throw 'Unsupported mixed CTest registry.' }
            ++$mixed
        } elseif ($test.name -ceq 'flitzzip_tests') {
            throw 'The native registry must retain its mixed CTest role.'
        } elseif ($roles[0] -ceq 'correctness') { ++$correctness }
    }
    if ($mixed -ne 1 -or -not $correctness) {
        throw 'Correctness-only CTest requires the mixed registry and separate correctness suites.'
    }
}

# Purpose: Select reviewed native mechanisms and changed test sources without guessing dependency coverage.
# Inputs: Paths are normalized checkout-relative changes; Full explicitly requests broad qualification.
# Outputs: Returns a deduplicated component cohort or the unchanged full driver for unmapped native inputs.
function Get-FlitzZipNativeTestSelection {
    param([string[]]$Paths, [switch]$Full, [string]$Root = (Split-Path -Parent $PSScriptRoot))
    foreach ($path in @($Paths)) {
        foreach ($exact in @('include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
                'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')) {
            if (-not [StringComparer]::Ordinal.Equals($path, $exact) -and
                ([StringComparer]::OrdinalIgnoreCase.Equals($path, $exact) -or $path -ieq $exact)) {
                throw 'Store commerce control requires an exact ordinal source path.'
            }
        }
    }
    $broad = [pscustomobject]@{ mode = 'full'; components = @(); tests = @(); requireHip = $false }
    if ($Full.IsPresent) { return $broad }
    $definitions = @(
        @{ id = 'rans-reader'; requireHip = $false; paths = @(
               'src/core/rans_block.cpp', 'src/core/rans_block.hpp', 'src/core/byte_region.hpp', 'tests/cpp/rans_fixtures.hpp')
           rules = @(@{ source = 'tests/cpp/test_rans_block.cpp'; pattern = '^gpu_rans_reader_' }) },
        @{ id = 'private-neutron-cpu'; requireHip = $false; paths = @(
               'src/core/private_neutron_rans_trial.hpp', 'src/core/private_neutron_rans_encoder.hpp',
               'src/core/rans_block.cpp', 'src/core/rans_block.hpp',
               'src/core/byte_region.hpp', 'tests/cpp/rans_fixtures.hpp')
           rules = @(@{ source = 'tests/cpp/test_rans_block.cpp'; pattern = '^private_neutron_' }) },
        @{ id = 'rans-device'; requireHip = $true; paths = @(
               'src/core/rans_block.cpp', 'src/core/rans_block.hpp', 'src/core/byte_region.hpp',
               'tests/cpp/rans_fixtures.hpp', 'src/gpu/hip_rans.cpp', 'src/gpu/hip_rans.hpp',
               'src/gpu/hip_rans.hip.cpp', 'src/gpu/rans_decode_plan.hpp')
           rules = @(
               @{ source = 'tests/cpp/test_gpu_rans_decode.cpp'; pattern = '^gpu_rans_kernel_' },
               @{ source = 'tests/cpp/test_gpu_rans_operation.cpp'; pattern = '^gpu_rans_operation_' }) },
        @{ id = 'byte-region'; requireHip = $false; paths = @('src/core/byte_region.hpp')
           rules = @(@{ source = 'tests/cpp/test_byte_region.cpp'; pattern = '^byte_region_' }) },
        @{ id = 'rans-counts'; requireHip = $true; paths = @(
               'src/gpu/hip_rans_counts.hip.cpp', 'src/gpu/rans_count_plan.hpp',
               'src/gpu/hip_rans_statistics.cpp', 'src/gpu/hip_rans_statistics.hpp',
               'tests/cpp/rans_gpu_fixtures.hpp')
           rules = @(@{ source = 'tests/cpp/test_gpu_rans_counts.cpp'; pattern = '^gpu_rans_counts_' }) },
        @{ id = 'rans-models'; requireHip = $true; paths = @(
               'src/gpu/rans_model_plan.hpp', 'src/gpu/hip_rans_models.hip.cpp', 'src/gpu/hip_rans_encode.hip.cpp',
               'tests/cpp/rans_gpu_fixtures.hpp', 'tests/cpp/rans_model_fixtures.hpp',
               'tests/cpp/rans_stream_fixtures.hpp')
           rules = @(
               @{ source = 'tests/cpp/test_gpu_rans_models.cpp'; pattern = '^gpu_rans_models_' },
               @{ source = 'tests/cpp/test_gpu_rans_streams.cpp'; pattern = '^gpu_rans_streams_' }) },
        @{ id = 'rans-encoder'; requireHip = $true; paths = @(
               'src/gpu/hip_rans_encoder.cpp', 'src/gpu/hip_rans_encoder.hpp',
               'src/gpu/hip_rans_statistics.cpp', 'src/gpu/hip_rans_statistics.hpp',
               'src/gpu/hip_rans_counts.hip.cpp', 'src/gpu/rans_count_plan.hpp',
               'src/gpu/hip_rans_models.hip.cpp', 'src/gpu/hip_rans_encode.hip.cpp', 'src/gpu/rans_model_plan.hpp',
               'src/gpu/hip_rans.cpp', 'src/gpu/hip_rans.hpp', 'src/gpu/hip_rans.hip.cpp', 'src/gpu/rans_decode_plan.hpp',
               'src/core/rans_block.cpp', 'src/core/rans_block.hpp', 'src/core/byte_region.hpp',
               'tests/cpp/rans_fixtures.hpp', 'tests/cpp/rans_gpu_fixtures.hpp')
           rules = @(@{ source = 'tests/cpp/test_gpu_rans_encoder.cpp'; pattern = '^gpu_rans_encoder_' }) },
        @{ id = 'folder-size-cache'; requireHip = $false; paths = @('src/app/folder_size_cache.hpp')
           rules = @(@{ source = 'tests/cpp/test_folder_size_cache.cpp'; pattern = '^' }) },
        @{ id = 'gui-monitor'; requireHip = $false; paths = @(
               'src/app/cpu_sampling.hpp', 'src/app/pdh_percentage_sampler.hpp',
               'src/app/performance_counters.hpp', 'src/app/graph_series.hpp', 'src/app/main_window_monitor.cpp')
           rules = @(
               @{ source = 'tests/cpp/test_system_layout.cpp'; pattern = '^' },
               @{ source = 'tests/cpp/test_resource_usage.cpp'; pattern = '^' }) },
        @{ id = 'sevenzip-parser'; requireHip = $false; paths = @('third_party/lzma_sdk/C/7zArcIn.c')
           rules = @(
               @{ source = 'tests/cpp/test_sevenzip_compat.cpp'; pattern = '^' },
               @{ source = 'tests/cpp/test_sevenzip_ppmd.cpp'; pattern = '^' }) },
        @{ id = 'hip-entropy-encode'; requireHip = $true; paths = @('src/gpu/hip_codec_static_prefix.hip.cpp', 'src/gpu/hip_codec_adaptive_prefix.hip.cpp')
           rules = @(
               @{ source = 'tests/cpp/test_flzip_gpu_prefix.cpp'; pattern = '^flzip_(prefix_reference|gpu_(prefix_|huffman_|entropy_efforts_|efforts_preserve_dictionary_)|required_gpu_(prefix_|huffman_))' },
               @{ source = 'tests/cpp/test_gpu_block_batch.cpp'; pattern = '^gpu_block_batch_hip_identity$' }) },
        @{ id = 'hip-sparse-candidate'; requireHip = $true; paths = @('src/gpu/sparse_pattern_candidate.cpp', 'src/gpu/hip_sparse_pattern.hip.cpp')
           rules = @(
               @{ source = 'tests/cpp/test_sparse_pattern_block.cpp'; pattern = '^(sparse_pattern_|long_sparse_pattern_)' },
               @{ source = 'tests/cpp/test_archive_roundtrip.cpp'; pattern = '^flzip_(sparse_pattern_cpu_reader_roundtrip|long_sparse_pattern_v7_reader_roundtrip|long_sparse_pattern_writer_selects_v7)$' },
               @{ source = 'tests/cpp/test_flzip_gpu_prefix.cpp'; pattern = '^flzip_gpu_(entropy_efforts_preserve_per_block_winners|efforts_preserve_dictionary_candidates_after_entropy_gain)$' }) },
        @{ id = 'hip-dictionary-codec'; requireHip = $true; paths = @('src/gpu/hip_dictionary_matcher.hip.cpp')
           rules = @(
               @{ source = 'tests/cpp/test_dictionary_matcher.cpp'; pattern = '^dictionary_(?!.*_(benchmark|reference)_opt_in$|interop_export_)' },
               @{ source = 'tests/cpp/test_archive_roundtrip.cpp'; pattern = '^flzip_(gpu_dictionary_(writer_levels_and_roundtrip|mixed_and_archive_roundtrip)|required_gpu_encoder_emits_no_cpu_deflate_blocks)$' },
               @{ source = 'tests/cpp/test_flzip_gpu_prefix.cpp'; pattern = '^flzip_gpu_(entropy_efforts_preserve_per_block_winners|efforts_preserve_dictionary_candidates_after_entropy_gain|prefix_candidate_selection_is_per_block|prefix_levels_compact_shifted_alphabet)$' }) },
        @{ id = 'hip-dictionary-candidate'; requireHip = $true; paths = @('src/gpu/dictionary_candidate.cpp')
           rules = @(
               @{ source = 'tests/cpp/test_dictionary_matcher.cpp'; pattern = '^dictionary_(segmented_records_large_block_roundtrip|off_grid_segmented_records_roundtrip|adjacent_periodic_blocks_preserve_encoded_bytes|periodic_group_probe_falls_back_without_byte_changes|periodic_efforts_preserve_size_order|periodic_candidate_independent_block_decode|mixed_periodic_distances_roundtrip|production_chunk_crc_and_decode)$' },
               @{ source = 'tests/cpp/test_archive_roundtrip.cpp'; pattern = '^flzip_(gpu_dictionary_(writer_levels_and_roundtrip|mixed_and_archive_roundtrip)|required_gpu_encoder_emits_no_cpu_deflate_blocks)$' },
               @{ source = 'tests/cpp/test_flzip_gpu_prefix.cpp'; pattern = '^flzip_gpu_(entropy_efforts_preserve_per_block_winners|efforts_preserve_dictionary_candidates_after_entropy_gain|prefix_candidate_selection_is_per_block|prefix_levels_compact_shifted_alphabet)$' }) }
    )
    # Only these exact research-path headers feed the native WIM fixture closure.
    # Their change alongside a mapped test source must not narrow coverage.
    $nativeWimFixtureInputs = @('tools/research/classic_wim_reference/wim_raw_writer.hpp',
        'tools/research/classic_wim_reference/wim_raw_owned_decode.hpp',
        'tools/research/classic_wim_reference/wim_security_dentry_reference_fixture.hpp')
    if (@($Paths | Where-Object { $_ -in $nativeWimFixtureInputs }).Count) { return $broad }
    $native = @($Paths | Where-Object { $_ -match '^(src|tests|fuzz)/|^CMakeLists\.txt$|^cmake/|^third_party/|^include/flitz/commerce/(?:store_entitlement_gate|store_feature_policy|store_provider_owner_model)\.hpp$|^(?-i:include/flitz/commerce/(?:store_entitlement_adapter_r0|store_product_operation_policy_r0)\.hpp)$' })
    if (-not $native.Count) { return $broad }
    # This provider-neutral admission header is consumed by the production WIM
    # adapter. Keep the existing broad native qualification, not only the new
    # isolated metadata tests; direct test-source edits still select their cases.
    if ('src/wim/wim_inventory_admission.hpp' -in $native -or
        @($native | Where-Object { $_ -like 'src/wim/classic/*' -or
                $_ -eq 'src/wim/wim_cabinet_codec.hpp' }).Count) { return $broad }
    if ($native.Count -eq 1 -and $native[0] -eq 'tests/cpp/test_main.cpp') {
        return [pscustomobject]@{ mode = 'runner'; components = @('native-test-runner'); tests = @(); requireHip = $false }
    }
    $components = @($definitions | Where-Object { @($_.paths | Where-Object { $_ -in $native }).Count -gt 0 })
    $mapped = @($components | ForEach-Object { $_.paths })
    $testSources = @($native | Where-Object { $_ -match '^tests/cpp/test_\w+\.cpp$' -and $_ -ne 'tests/cpp/test_main.cpp' })
    if (@($native | Where-Object { $_ -notin $mapped -and $_ -notin $testSources }).Count) { return $broad }
    $inventory = @(Get-FlitzZipNativeTestInventory -Root $Root)
    foreach ($source in $testSources) {
        if ($source -notin $inventory.source) { return $broad }
    }
    $selected = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($component in $components) {
        foreach ($rule in $component.rules) {
            $matchedCases = @($inventory | Where-Object { $_.source -eq $rule.source -and $_.name -match $rule.pattern })
            if (-not $matchedCases.Count) { throw "Native component has no matching tests: $($component.id) / $($rule.source)" }
            foreach ($case in $matchedCases) { [void]$selected.Add($case.name) }
        }
    }
    foreach ($test in @($inventory | Where-Object { $_.source -in $testSources })) { [void]$selected.Add($test.name) }
    if (-not $selected.Count) { throw 'Native component selection is empty; review changed mechanisms.' }
    # Classify actual changed sources conservatively, including newly registered device suites.
    # A build guard or capability probe can skip assertions; admission must surround their execution.
    $hipSources = @($testSources | Where-Object {
        $text = Get-Content -LiteralPath (Join-Path $Root $_) -Raw
        $text -match '(?m)^\s*#\s*(?:if|ifdef|ifndef|elif)\b[^\r\n]*\bFLITZZIP_ENABLE_HIP\b|\b(?:query_gpu_info|hip_kernel_api|hip_device_available|require_hip_device_ready)\s*\('
    })
    return [pscustomobject]@{ mode = 'component'; components = @($components | ForEach-Object { $_.id }) + $testSources
        tests = @($selected | Sort-Object)
        roles = @($inventory | Where-Object { $selected.Contains($_.name) } | Select-Object name, role)
        requireHip = (@($components | Where-Object { $_.requireHip }).Count -gt 0 -or @($testSources | Where-Object { $_ -in $hipSources }).Count -gt 0) }
}

# Project a source-admitted component cohort without changing caller metadata.
# Restricted execution requires one exact known role per selected name before
# dispatch or backend access; an unknown/missing role can never become a skip.
function Get-FlitzZipNativeExecutionSelection {
    param([Parameter(Mandatory = $true)]$Selection, [switch]$CorrectnessOnly)
    if ($Selection.mode -ne 'component' -or -not $Selection.tests.Count -or
        @($Selection.tests | Sort-Object -Unique).Count -ne $Selection.tests.Count -or
        @($Selection.tests | Where-Object { $_ -isnot [string] -or [string]::IsNullOrWhiteSpace($_) }).Count) {
        throw 'Native component execution requires a nonempty unique selection.'
    }
    if (-not $CorrectnessOnly.IsPresent) {
        return [pscustomobject]@{ tests = @($Selection.tests); deferred = @() }
    }
    $roles = [Collections.Generic.Dictionary[string, string]]::new([StringComparer]::Ordinal)
    foreach ($entry in @($Selection.roles)) {
        if ($null -eq $entry -or $entry.name -isnot [string] -or
            $entry.name -cnotin $Selection.tests -or $entry.role -cnotin @('Correctness', 'Measurement') -or
            $roles.ContainsKey($entry.name)) {
            throw 'Restricted native component execution requires complete unique execution roles.'
        }
        $roles.Add($entry.name, $entry.role)
    }
    if ($roles.Count -ne $Selection.tests.Count) {
        throw 'Restricted native component execution requires complete unique execution roles.'
    }
    return [pscustomobject]@{
        tests = @($Selection.tests | Where-Object { $roles[$_] -ceq 'Correctness' })
        deferred = @($Selection.tests | Where-Object { $roles[$_] -ceq 'Measurement' })
    }
}

# Purpose: Require a compiled, available HIP backend before and after GPU-dependent component cases.
# Inputs: Cli is receipt-validated; CpuOnlyValidation explicitly requires a backend compiled without HIP.
# Outputs: Requires actual HIP readiness normally, or rejects any HIP backend in declared CPU-only validation.
function Assert-FlitzZipNativeSelectionHip {
    param([Parameter(Mandatory = $true)][string]$Cli, [switch]$CpuOnlyValidation)
    $PSNativeCommandUseErrorActionPreference = $false
    $info = @(& $Cli gpu-info)
    if ($CpuOnlyValidation.IsPresent) {
        if ($LASTEXITCODE -ne 1 -or $info -notcontains 'hip_compiled=false' -or $info -notcontains 'available=false') {
            throw 'CPU-only native validation requires a CPU-only binary; GPU qualification cannot be bypassed.'
        }
        return
    }
    if ($LASTEXITCODE -ne 0 -or $info -notcontains 'hip_compiled=true' -or $info -notcontains 'available=true') {
        throw 'Native HIP component selection requires a compiled HIP backend and an available device.'
    }
}

# Purpose: Admit HIP-enabled hardware-absence tests without accepting CPU-only artifacts or dependency failures.
# Inputs: Cli is receipt-validated; documented dependency statuses 11/12 and coherent capability fields are required.
# Outputs: Emits diagnostics, normalizes only admitted absence statuses, and propagates every other failure.
function Assert-FlitzZipNativeHipAbsence {
    param([Parameter(Mandatory = $true)][string]$Cli)
    $PSNativeCommandUseErrorActionPreference = $false
    $diagnostics = @(& $Cli dependency-check)
    $exitCode = $LASTEXITCODE
    $diagnostics
    if ($exitCode -notin @(11, 12) -or $diagnostics -notcontains 'hip_compiled=true' -or
        $diagnostics -notcontains 'available=false') {
        throw 'HIP absence qualification requires an HIP-enabled binary and admitted runtime/device absence.'
    }
    $global:LASTEXITCODE = 0
}

# Run the canonical receipt reader without letting shell-native stderr policy
# replace its original diagnostic. Preferences stay local to this function.
function Invoke-FlitzZipNativeReceiptAdmission {
    param([Parameter(Mandatory = $true)][string[]]$Arguments)
    $PSNativeCommandUseErrorActionPreference = $false
    $ErrorActionPreference = 'Continue'
    $output = @(& py -3 (Join-Path $PSScriptRoot 'native_build_receipt.py') @Arguments 2>&1)
    $status = $LASTEXITCODE
    if ($status -ne 0) { throw "Native executable admission failed: $($output -join [Environment]::NewLine)" }
    return ($output -join [Environment]::NewLine) | ConvertFrom-Json -ErrorAction Stop
}

# Admit executable paths through the current CMake/source/output receipt before
# any backend probe or case runs. Return canonical names from that receipt.
function Get-FlitzZipNativeExecutionAdmission {
    param([Parameter(Mandatory = $true)][string]$TestRunner, [string]$Cli,
          [switch]$RequireCli, [switch]$RequireHip,
          [ValidateSet('', 'Debug', 'Release', 'RelWithDebInfo')][string]$Configuration = '')
    $admissionRoot = Split-Path -Parent $PSScriptRoot
    $arguments = @('validate-execution',
        '--root', $admissionRoot, '--target', 'flitzzip_tests', '--artifact', $TestRunner)
    if ($RequireCli.IsPresent) {
        if ([string]::IsNullOrWhiteSpace($Cli)) { throw 'Native backend admission requires an explicit CLI.' }
        $arguments += @('--target', 'flitzzip_cli', '--artifact', $Cli)
    }
    if ($RequireHip.IsPresent) { $arguments += '--require-hip' }
    if ($Configuration) { $arguments += @('--configuration', $Configuration) }
    $metadata = Invoke-FlitzZipNativeReceiptAdmission -Arguments $arguments
    $runner = @($metadata.executables | Where-Object target -CEQ 'flitzzip_tests')
    $cliTarget = @($metadata.executables | Where-Object target -CEQ 'flitzzip_cli')
    if ($runner.Count -ne 1 -or ($RequireCli.IsPresent -and $cliTarget.Count -ne 1)) {
        throw 'Native executable admission returned an incomplete target selection.'
    }
    [pscustomobject]@{TestRunner = (Join-Path $admissionRoot $runner[0].path);
        Cli = $(if ($RequireCli.IsPresent) { Join-Path $admissionRoot $cliTarget[0].path } else { $Cli });
        Receipt = $metadata}
}


# The four common controls are isolated default-built correctness CTests.
# Resolve one exact fixed role without launching it or admitting a path.
function Get-FlitzZipStoreControlCTestCommand {
    param([Parameter(Mandatory = $true)]$Inventory, [switch]$FeaturePolicy, [switch]$ProviderOwner,
          [switch]$EntitlementAdapter)
    if (($FeaturePolicy.IsPresent -and $ProviderOwner.IsPresent) -or
        ($EntitlementAdapter.IsPresent -and ($FeaturePolicy.IsPresent -or $ProviderOwner.IsPresent))) {
        throw 'A Store control requires one exact role.'
    }
    $name = if ($EntitlementAdapter.IsPresent) { 'flitz_store_entitlement_adapter_r0' } elseif ($ProviderOwner.IsPresent) { 'flitz_store_provider_owner_model' } elseif ($FeaturePolicy.IsPresent) { 'flitz_store_feature_policy' } else { 'flitz_store_entitlement_gate' }
    $description = if ($EntitlementAdapter.IsPresent) { 'Store entitlement adapter CTest' } elseif ($ProviderOwner.IsPresent) { 'Store provider owner CTest' } elseif ($FeaturePolicy.IsPresent) { 'Store feature policy CTest' } else { 'Store entitlement CTest' }
    if ($EntitlementAdapter.IsPresent) {
        $suite = @($Inventory.tests | Where-Object {
                $_.name -is [string] -and [StringComparer]::Ordinal.Equals($_.name, $name) })
        $suiteAliases = @($Inventory.tests | Where-Object {
                $_.name -is [string] -and -not [StringComparer]::Ordinal.Equals($_.name, $name) -and
                ([StringComparer]::OrdinalIgnoreCase.Equals($_.name, $name) -or $_.name -ieq $name) })
        if ($suiteAliases.Count) { throw "$description requires one exact standalone executable command." }
    } else {
        $suite = @($Inventory.tests | Where-Object name -CEQ $name)
    }
    if ($suite.Count -ne 1 -or $suite[0].command -isnot [array] -or $suite[0].command.Count -ne 1 -or
        $suite[0].command[0] -isnot [string] -or -not [IO.Path]::IsPathRooted($suite[0].command[0])) {
        throw "$description requires one exact standalone executable command."
    }
    if ($EntitlementAdapter.IsPresent) {
        $labels = @($suite[0].properties | Where-Object {
                $_.name -is [string] -and [StringComparer]::Ordinal.Equals($_.name, 'LABELS') })
        $labelAliases = @($suite[0].properties | Where-Object {
                $_.name -is [string] -and -not [StringComparer]::Ordinal.Equals($_.name, 'LABELS') -and
                ([StringComparer]::OrdinalIgnoreCase.Equals($_.name, 'LABELS') -or $_.name -ieq 'LABELS') })
        if ($labelAliases.Count -or $labels.Count -ne 1 -or $labels[0].value -isnot [array] -or
            $labels[0].value.Count -ne 1 -or $labels[0].value[0] -isnot [string] -or
            -not [StringComparer]::Ordinal.Equals($labels[0].value[0], 'correctness')) {
            throw "$description requires its exact correctness role."
        }
    } else {
        $labels = @($suite[0].properties | Where-Object name -CEQ 'LABELS')
        if ($labels.Count -ne 1 -or $labels[0].value -isnot [array] -or
            $labels[0].value.Count -ne 1 -or $labels[0].value[0] -cne 'correctness') {
            throw "$description requires its exact correctness role."
        }
    }
    return [IO.Path]::GetFullPath($suite[0].command[0])
}

function Get-FlitzZipStoreEntitlementCTestCommand {
    param([Parameter(Mandatory = $true)]$Inventory)
    return Get-FlitzZipStoreControlCTestCommand -Inventory $Inventory
}

function Get-FlitzZipStoreFeaturePolicyCTestCommand {
    param([Parameter(Mandatory = $true)]$Inventory)
    return Get-FlitzZipStoreControlCTestCommand -Inventory $Inventory -FeaturePolicy
}

function Get-FlitzZipStoreProviderOwnerCTestCommand {
    param([Parameter(Mandatory = $true)]$Inventory)
    return Get-FlitzZipStoreControlCTestCommand -Inventory $Inventory -ProviderOwner
}

function Get-FlitzZipStoreEntitlementAdapterCTestCommand {
    param([Parameter(Mandatory = $true)]$Inventory)
    return Get-FlitzZipStoreControlCTestCommand -Inventory $Inventory -EntitlementAdapter
}

# Match one required standalone command against the already admitted current
# executable inventory. This is a pure receipt join, not another invocation.
function Assert-FlitzZipStoreControlReceipt {
    param([Parameter(Mandatory = $true)]$Admission,
          [Parameter(Mandatory = $true)][string]$Root,
          [Parameter(Mandatory = $true)][string]$Command, [switch]$FeaturePolicy, [switch]$ProviderOwner,
          [switch]$EntitlementAdapter)
    if (($FeaturePolicy.IsPresent -and $ProviderOwner.IsPresent) -or
        ($EntitlementAdapter.IsPresent -and ($FeaturePolicy.IsPresent -or $ProviderOwner.IsPresent))) {
        throw 'A Store control requires one exact role.'
    }
    $name = if ($EntitlementAdapter.IsPresent) { 'flitz_store_entitlement_adapter_r0_tests' } elseif ($ProviderOwner.IsPresent) { 'flitz_store_provider_owner_model_tests' } elseif ($FeaturePolicy.IsPresent) { 'flitz_store_feature_policy_tests' } else { 'flitz_store_entitlement_gate_tests' }
    $description = if ($EntitlementAdapter.IsPresent) { 'Store entitlement adapter CTest' } elseif ($ProviderOwner.IsPresent) { 'Store provider owner CTest' } elseif ($FeaturePolicy.IsPresent) { 'Store feature policy CTest' } else { 'Store entitlement CTest' }
    if ($EntitlementAdapter.IsPresent) {
        $target = @($Admission.executables | Where-Object {
                $_.target -is [string] -and [StringComparer]::Ordinal.Equals($_.target, $name) })
        $targetAliases = @($Admission.executables | Where-Object {
                $_.target -is [string] -and -not [StringComparer]::Ordinal.Equals($_.target, $name) -and
                ([StringComparer]::OrdinalIgnoreCase.Equals($_.target, $name) -or $_.target -ieq $name) })
        if ($targetAliases.Count) { throw "$description must use its exact receipt-admitted target." }
    } else {
        $target = @($Admission.executables | Where-Object target -CEQ $name)
    }
    if ($target.Count -ne 1 -or $target[0].path -isnot [string] -or
        -not [StringComparer]::OrdinalIgnoreCase.Equals(
            [IO.Path]::GetFullPath((Join-Path $Root $target[0].path)), $Command)) {
        throw "$description must use its exact receipt-admitted target."
    }
}

function Assert-FlitzZipStoreEntitlementReceipt {
    param([Parameter(Mandatory = $true)]$Admission,
          [Parameter(Mandatory = $true)][string]$Root,
          [Parameter(Mandatory = $true)][string]$Command)
    Assert-FlitzZipStoreControlReceipt -Admission $Admission -Root $Root -Command $Command
}

function Assert-FlitzZipStoreFeaturePolicyReceipt {
    param([Parameter(Mandatory = $true)]$Admission,
          [Parameter(Mandatory = $true)][string]$Root,
          [Parameter(Mandatory = $true)][string]$Command)
    Assert-FlitzZipStoreControlReceipt -Admission $Admission -Root $Root -Command $Command -FeaturePolicy
}

function Assert-FlitzZipStoreProviderOwnerReceipt {
    param([Parameter(Mandatory = $true)]$Admission,
          [Parameter(Mandatory = $true)][string]$Root,
          [Parameter(Mandatory = $true)][string]$Command)
    Assert-FlitzZipStoreControlReceipt -Admission $Admission -Root $Root -Command $Command -ProviderOwner
}

function Assert-FlitzZipStoreEntitlementAdapterReceipt {
    param([Parameter(Mandatory = $true)]$Admission,
          [Parameter(Mandatory = $true)][string]$Root,
          [Parameter(Mandatory = $true)][string]$Command)
    Assert-FlitzZipStoreControlReceipt -Admission $Admission -Root $Root -Command $Command -EntitlementAdapter
}

# CTest's generated commands are the execution authority. Build-owned executable
# commands must also be present in the current receipt; external controller tools
# retain their separate toolchain qualification. This never launches a test.
function Assert-FlitzZipCTestExecutableAdmission {
    param([Parameter(Mandatory = $true)]$Inventory,
          [string]$Root = (Split-Path -Parent $PSScriptRoot),
          [ValidateSet('', 'Debug', 'Release', 'RelWithDebInfo')][string]$Configuration = '',
          [string]$ExpectedReceiptSha256 = '', [switch]$RequireStoreEntitlement)
    # Retain the three prior exact roles and their refusal order before admitting the fourth.
    $storeCommand = if ($RequireStoreEntitlement.IsPresent) { Get-FlitzZipStoreEntitlementCTestCommand -Inventory $Inventory }
    $featureCommand = if ($RequireStoreEntitlement.IsPresent) { Get-FlitzZipStoreFeaturePolicyCTestCommand -Inventory $Inventory }
    $providerCommand = if ($RequireStoreEntitlement.IsPresent) { Get-FlitzZipStoreProviderOwnerCTestCommand -Inventory $Inventory }
    if ($RequireStoreEntitlement.IsPresent -and
        ([StringComparer]::OrdinalIgnoreCase.Equals($storeCommand, $featureCommand) -or
         [StringComparer]::OrdinalIgnoreCase.Equals($storeCommand, $providerCommand) -or
         [StringComparer]::OrdinalIgnoreCase.Equals($featureCommand, $providerCommand))) {
        throw 'Store commerce CTests require distinct standalone executable commands.'
    }
    $adapterCommand = if ($RequireStoreEntitlement.IsPresent) {
        Get-FlitzZipStoreEntitlementAdapterCTestCommand -Inventory $Inventory
    }
    if ($RequireStoreEntitlement.IsPresent -and
        ([StringComparer]::OrdinalIgnoreCase.Equals($storeCommand, $adapterCommand) -or
         [StringComparer]::OrdinalIgnoreCase.Equals($featureCommand, $adapterCommand) -or
         [StringComparer]::OrdinalIgnoreCase.Equals($providerCommand, $adapterCommand))) {
        throw 'Store commerce CTests require distinct standalone executable commands.'
    }
    $binaryPrefix = [IO.Path]::GetFullPath((Join-Path $Root 'build')).TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
    $artifacts = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($suite in $Inventory.tests) {
        $command = @($suite.command)
        if (-not $command.Count -or $command[0] -isnot [string] -or
            [string]::IsNullOrWhiteSpace($command[0]) -or -not [IO.Path]::IsPathRooted($command[0])) {
            throw "CTest admission requires a resolved command: $($suite.name)"
        }
        $path = [IO.Path]::GetFullPath($command[0])
        if ($path.StartsWith($binaryPrefix, [StringComparison]::OrdinalIgnoreCase) -and
            [IO.Path]::GetExtension($path) -ieq '.exe') { $null = $artifacts.Add($path) }
    }
    if ($RequireStoreEntitlement.IsPresent) {
        if (-not $artifacts.Contains($storeCommand)) {
            throw 'Store entitlement CTest executable is outside the current build inventory.'
        }
        if (-not $artifacts.Contains($featureCommand)) {
            throw 'Store feature policy CTest executable is outside the current build inventory.'
        }
        if (-not $artifacts.Contains($providerCommand)) {
            throw 'Store provider owner CTest executable is outside the current build inventory.'
        }
        if (-not $artifacts.Contains($adapterCommand)) {
            throw 'Store entitlement adapter CTest executable is outside the current build inventory.'
        }
    }
    if (-not $artifacts.Count) { return }
    $arguments = @('validate-execution', '--root', $Root)
    if ($Configuration) { $arguments += @('--configuration', $Configuration) }
    foreach ($path in @($artifacts | Sort-Object)) { $arguments += @('--artifact', $path) }
    $admitted = Invoke-FlitzZipNativeReceiptAdmission -Arguments $arguments
    if ($ExpectedReceiptSha256 -and $admitted.receipt_sha256 -cne $ExpectedReceiptSha256) {
        throw 'CTest and direct native executables require the same build receipt.'
    }
    if (@($admitted.executables).Count -ne $artifacts.Count) { throw 'CTest executable admission is incomplete.' }
    if ($RequireStoreEntitlement.IsPresent) {
        Assert-FlitzZipStoreEntitlementReceipt -Admission $admitted -Root $Root -Command $storeCommand
        Assert-FlitzZipStoreFeaturePolicyReceipt -Admission $admitted -Root $Root -Command $featureCommand
        Assert-FlitzZipStoreProviderOwnerReceipt -Admission $admitted -Root $Root -Command $providerCommand
        Assert-FlitzZipStoreEntitlementAdapterReceipt -Admission $admitted -Root $Root -Command $adapterCommand
    }
}

# Purpose: Execute exact cases once, optionally retaining ordinary assertion failures for a development batch.
# Inputs: Validated selection/binaries; CpuOnlyValidation requires HIP OFF. CorrectnessOnly explicitly defers source-admitted measurement roles.
# Outputs: Throws for any failure; batch mode continues only after a complete one-case assertion result and retained
# backend readiness. Registry disagreement, process failure and unavailable hardware always stop execution.
function Invoke-FlitzZipNativeTestSelection {
    param([Parameter(Mandatory = $true)]$Selection,
          [Parameter(Mandatory = $true)][string]$TestRunner, [string]$Cli, [switch]$CpuOnlyValidation,
          [switch]$ContinueAfterAssertionFailure, [switch]$CorrectnessOnly,
          [ValidateSet('', 'Debug', 'Release', 'RelWithDebInfo')][string]$Configuration = '')
    $execution = Get-FlitzZipNativeExecutionSelection -Selection $Selection -CorrectnessOnly:$CorrectnessOnly
    foreach ($name in $execution.deferred) { Write-Output "DEFERRED native measurement case: $name" }
    if (-not $execution.tests.Count) {
        Write-Output "DEFERRED native component cohort: no correctness cases; measurement cases=$($execution.deferred.Count)."
        return
    }
    $failures = [Collections.Generic.List[string]]::new()
    $requiresBackendCheck = $Selection.requireHip -or $CpuOnlyValidation.IsPresent
    $admission = Get-FlitzZipNativeExecutionAdmission -TestRunner $TestRunner -Cli $Cli `
        -RequireCli:$requiresBackendCheck -RequireHip:($Selection.requireHip -and -not $CpuOnlyValidation.IsPresent) `
        -Configuration $Configuration
    if ($CpuOnlyValidation.IsPresent) { Assert-FlitzZipCpuValidationReceipt -Receipt $admission.Receipt }
    $TestRunner = [string]$admission.TestRunner
    $Cli = [string]$admission.Cli
    Write-Output "Native execution receipt: $($admission.Receipt.receipt_sha256)."
    $backendCheckCurrent = $false
    if ($Selection.requireHip -or $CpuOnlyValidation.IsPresent) { Assert-FlitzZipNativeSelectionHip -Cli $Cli -CpuOnlyValidation:$CpuOnlyValidation }
    foreach ($name in $execution.tests) {
        $output = @(& $TestRunner "=$name")
        $exitCode = $LASTEXITCODE
        $output
        $backendCheckCurrent = $false
        $ran = @($output | Where-Object { $_ -match '^\[RUN \] ' })
        $summaries = @($output | Where-Object { $_ -match '^\d+ tests, \d+ failed$' })
        $complete = $ran.Count -eq 1 -and $ran[0] -ceq "[RUN ] $name" -and $summaries.Count -eq 1
        if ($complete -and $exitCode -eq 0 -and $summaries[0] -ceq '1 tests, 0 failed') { continue }
        if ($ContinueAfterAssertionFailure.IsPresent -and $complete -and $exitCode -eq 1 -and
            $summaries[0] -ceq '1 tests, 1 failed') {
            $failures.Add($name)
            if ($requiresBackendCheck) {
                Assert-FlitzZipNativeSelectionHip -Cli $Cli -CpuOnlyValidation:$CpuOnlyValidation
                $backendCheckCurrent = $true
            }
            continue
        }
        throw "Selected native case did not run exactly once and pass: $name (exit $exitCode)."
    }
    if ($requiresBackendCheck -and -not $backendCheckCurrent) {
        Assert-FlitzZipNativeSelectionHip -Cli $Cli -CpuOnlyValidation:$CpuOnlyValidation
    }
    if ($failures.Count) { throw "Native batch assertion failures: $($failures -join ', ')." }
    if ($CpuOnlyValidation.IsPresent) {
        Write-Output "CPU-only component validation completed: $($execution.tests.Count) invocations; GPU assertions are not qualified."
    }
    if ($CorrectnessOnly.IsPresent) {
        Write-Output "Native component correctness passed: $($execution.tests.Count) cases; measurement cases deferred=$($execution.deferred.Count); components=$($Selection.components -join ',')."
    } elseif (-not $CpuOnlyValidation.IsPresent) {
        Write-Output "Native component tests passed: $($Selection.tests.Count) cases; components=$($Selection.components -join ',')."
    }
}

# Purpose: Prevent hosted CPU validation from weakening a required-HIP product invocation.
# Inputs: Receipt is already validated against current files and output bytes.
# Outputs: Rejects CPU-only mode unless the successful build explicitly configured HIP OFF.
function Assert-FlitzZipCpuValidationReceipt {
    param([Parameter(Mandatory = $true)]$Receipt)
    if ($Receipt.recipe.FLITZZIP_ENABLE_HIP -ne 'OFF') {
        throw 'CPU-only native validation requires a receipt configured with HIP OFF.'
    }
}
