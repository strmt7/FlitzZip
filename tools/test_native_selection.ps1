$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'native_test_selection.ps1')
$root = Split-Path -Parent $PSScriptRoot

# Purpose: Reject a violated production-selection contract with a specific diagnostic.
# Inputs: Condition describes the expected behavior; Message labels the affected boundary.
# Outputs: Throws on a false condition.
function Assert-NativeSelection {
    param([bool]$Condition, [string]$Message)
    if (-not $Condition) { throw "Native selection contract failed: $Message" }
}

# Purpose: Require a rejected production operation without executing unrelated product workloads.
# Inputs: Action invokes the production selector or executor; Expected is the relevant error fragment.
# Outputs: Fails if accepted or if the original diagnostic is lost.
function Assert-NativeSelectionRejected {
    param([scriptblock]$Action, [string]$Expected)
    $cause = ''
    try { & $Action | Out-Null } catch { $cause = $_.Exception.Message }
    Assert-NativeSelection ($cause.Contains($Expected)) "Expected rejection '$Expected', received '$cause'"
}

# Follow local test-header dependencies independently of the production selector's
# component rules. Reads stay within the canonical test tree, reject linked or
# oversized inputs, and terminate on include cycles; no native code is executed.
function Get-NativeTestHeaderClosure {
    param([string]$Root, [string]$Source, [hashtable]$TextCache)
    $testPrefix = [IO.Path]::GetFullPath((Join-Path $Root 'tests/cpp')) + [IO.Path]::DirectorySeparatorChar
    $first = [IO.Path]::GetFullPath((Join-Path $Root $Source))
    Assert-NativeSelection ($first.StartsWith($testPrefix, [StringComparison]::OrdinalIgnoreCase)) 'header consumers require canonical registered test paths'
    $pending = [Collections.Generic.Stack[string]]::new()
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    $pending.Push($first)
    while ($pending.Count) {
        $current = $pending.Pop()
        if (-not $seen.Add($current)) { continue }
        Assert-NativeSelection ($seen.Count -le 1024) 'local test-header dependency bound'
        if (-not $TextCache.ContainsKey($current)) {
            $item = Get-Item -LiteralPath $current -ErrorAction Stop
            Assert-NativeSelection (-not $item.PSIsContainer -and
                -not ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -and
                $item.Length -le 1MB) 'test-header evidence must be a bounded regular source file'
            $repoPrefix = [IO.Path]::GetFullPath($Root).TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
            $ancestor = $item.Directory
            while ($ancestor -and $ancestor.FullName.StartsWith($repoPrefix, [StringComparison]::OrdinalIgnoreCase)) {
                Assert-NativeSelection (-not ($ancestor.Attributes -band [IO.FileAttributes]::ReparsePoint)) 'test-header ancestors must stay in the owned source tree'
                $ancestor = $ancestor.Parent
            }
            $TextCache[$current] = [IO.File]::ReadAllText($current, [Text.Encoding]::UTF8)
        }
        foreach ($match in [regex]::Matches($TextCache[$current], '(?m)^[^\S\r\n]*#[^\S\r\n]*include[^\S\r\n]*"([^"\r\n]+)"')) {
            $candidate = [IO.Path]::GetFullPath((Join-Path (Split-Path -Parent $current) $match.Groups[1].Value))
            if ($candidate.StartsWith($testPrefix, [StringComparison]::OrdinalIgnoreCase) -and
                [IO.Path]::GetExtension($candidate) -in @('.h', '.hpp') -and
                (Test-Path -LiteralPath $candidate -PathType Leaf)) {
                $pending.Push($candidate)
            }
        }
    }
    return ,$seen
}

# An independently discovered direct or transitive header consumer must retain
# every registered case in its translation unit and its actual HIP admission.
# Broad selection is safe; this guard catches incomplete component mappings.
function Assert-NativeHeaderConsumersSelected {
    param([string]$Root, [string]$Header, [object]$Selection, [object[]]$Inventory, [hashtable]$TextCache)
    if ($Selection.mode -ceq 'full') { return }
    $headerPath = [IO.Path]::GetFullPath((Join-Path $Root $Header))
    foreach ($group in @($Inventory | Group-Object source)) {
        $closure = Get-NativeTestHeaderClosure -Root $Root -Source $group.Name -TextCache $TextCache
        if (-not $closure.Contains($headerPath)) { continue }
        foreach ($case in $group.Group) {
            Assert-NativeSelection ($case.name -cin $Selection.tests) "mapped header missing registered consumer: $($case.name)"
        }
        $sourcePath = [IO.Path]::GetFullPath((Join-Path $Root $group.Name))
        if ($TextCache[$sourcePath] -match '(?m)^[^\S\r\n]*#[^\S\r\n]*(?:if|ifdef|ifndef|elif)\b[^\r\n]*\bFLITZZIP_ENABLE_HIP\b') {
            Assert-NativeSelection $Selection.requireHip "mapped header dropped HIP admission: $($group.Name)"
        }
    }
}

$entropyPaths = @('src/gpu/hip_codec_static_prefix.hip.cpp', 'src/gpu/hip_codec_adaptive_prefix.hip.cpp')
$encoderExpected = @('gpu_rans_encoder_workspace_counts_padding_all_models_and_returned_payload',
    'gpu_rans_encoder_search_workspace_covers_retained_trial_and_order',
    'gpu_rans_encoder_search_preserves_requested_winner_and_reuses_gpu_models',
    'gpu_rans_encoder_search_conditional_groups_match_fresh_trial_oracle',
    'gpu_rans_encoder_search_reordered_ties_keep_original_priority',
    'gpu_rans_encoder_search_duplicates_preserve_bytes_without_repeating_device_work',
    'gpu_rans_encoder_search_validates_all_options_and_discards_cancelled_winner',
    'gpu_rans_encoder_runtime_constructor_failures_release_acquired_storage',
    'gpu_rans_encoder_runtime_copy_failures_discard_partial_trials_and_recover',
    'gpu_rans_encoder_runtime_clear_failures_discard_partial_trials_and_recover',
    'gpu_rans_encoder_runtime_launch_failures_discard_partial_trials_and_recover',
    'gpu_rans_encoder_runtime_completion_failures_discard_partial_trials_and_recover',
    'gpu_rans_encoder_runtime_failed_child_drain_preserves_error_and_prohibits_reuse',
    'gpu_rans_encoder_runtime_checked_free_failures_retain_ownership_and_budget',
    'gpu_rans_encoder_runtime_buffer_snapshots_allocator_pair_before_acquisition',
    'gpu_rans_encoder_runtime_incomplete_dispatch_is_rejected_before_acquisition',
    'gpu_rans_encoder_actual_counts_models_and_streams_cover_all_options',
    'gpu_rans_encoder_singleton_bytes_strict_ties_and_unconditional_model_reuse',
    'gpu_rans_encoder_invalid_options_preserve_caches_and_minimum_bound_avoids_work',
    'gpu_rans_encoder_losing_stream_bound_stops_before_later_batches_and_reuses_models',
    'gpu_rans_encoder_completed_checkpoints_cancel_discard_and_recover',
    'gpu_rans_encoder_maximum_source_and_odd_alignment_preserve_independent_readback')
foreach ($source in @('src/gpu/hip_rans_encoder.cpp', 'src/gpu/hip_rans_encoder.hpp', 'tests/cpp/test_gpu_rans_encoder.cpp')) {
    $encoder = Get-FlitzZipNativeTestSelection -Paths @($source)
    Assert-NativeSelection ($encoder.mode -ceq 'component' -and $encoder.requireHip -and
        (($encoder.tests | Sort-Object) -join '|') -ceq (($encoderExpected | Sort-Object) -join '|')) 'host encoder inputs require every exact GPU, budget, cancellation and independent readback consumer'
}
$ransExpected = @('gpu_rans_reader_independent_payloads_and_segment_resets',
    'gpu_rans_reader_shared_singleton_fixture_matches_independent_wire',
    'gpu_rans_reader_full_width_singleton_and_complete_sparse_cdf',
    'gpu_rans_reader_all_options_preserve_exact_singleton_state',
    'gpu_rans_reader_maximum_context_inventory_has_bounded_caller_scratch',
    'gpu_rans_reader_non_singleton_maximum_u16_frequency_is_full_width',
    'gpu_rans_reader_rejects_every_truncated_prefix_and_invalid_extent',
    'gpu_rans_reader_rejects_noncanonical_models_and_offsets',
    'gpu_rans_reader_rejects_coded_state_and_missing_context_without_fallback',
    'gpu_rans_reader_rejects_truncated_renormalization_with_valid_framing',
    'gpu_rans_reader_admits_capacity_before_mutation_and_preserves_guards',
    'gpu_rans_reader_rejects_live_aliases_but_allows_unused_scratch_reuse')
$privateNeutronExpected = @('private_neutron_complete_frame_limit_keeps_incumbent_on_tie',
    'private_neutron_strict_complete_improvement_requires_exact_cold_readback',
    'private_neutron_winning_candidate_damage_or_source_mismatch_fails_closed',
    'private_neutron_used_scratch_cannot_modify_original_candidate_or_guards',
    'private_neutron_cpu_rans_encoder_matches_independent_existing_wire',
    'private_neutron_cpu_rans_complete_frame_ties_and_cold_readback',
    'private_neutron_cpu_rans_admission_precedes_callbacks_and_scratch_writes',
    'private_neutron_cpu_rans_all_legal_singleton_profiles_and_maximum_extent')
$ransDeviceExpected = @('gpu_rans_kernel_independent_frames_and_full_width_models',
    'gpu_rans_kernel_all_options_and_maximum_segment_work',
    'gpu_rans_kernel_rejects_uncontained_and_unbounded_plans',
    'gpu_rans_kernel_rejects_model_state_and_stream_faults_then_recovers',
    'gpu_rans_operation_workspace_contract_is_exact_and_bounded',
    'gpu_rans_operation_independent_bytes_device_crc_and_dispatch_boundaries',
    'gpu_rans_operation_checkpoints_see_completed_windows_and_recover',
    'gpu_rans_operation_rejects_later_corruption_without_publishing_or_retaining_scratch',
    'gpu_rans_operation_rejects_extent_alias_and_scratch_errors_before_device_work')
foreach ($source in @('src/core/rans_block.cpp', 'src/core/rans_block.hpp', 'tests/cpp/rans_fixtures.hpp',
        'src/core/byte_region.hpp')) {
    $rans = Get-FlitzZipNativeTestSelection -Paths @($source)
    $expected = @($ransExpected + $privateNeutronExpected + $ransDeviceExpected + $encoderExpected)
    if ($source -ceq 'src/core/byte_region.hpp') {
        $expected += 'byte_region_alias_admission_matches_independent_byte_membership'
    }
    Assert-NativeSelection ($rans.mode -ceq 'component' -and $rans.requireHip -and
        'rans-reader' -in $rans.components -and 'rans-device' -in $rans.components -and
        'private-neutron-cpu' -in $rans.components -and
        (($rans.tests | Sort-Object) -join '|') -ceq (($expected | Sort-Object) -join '|')) 'shared reader and fixture changes retain every CPU and required-HIP consumer'
}
foreach ($source in @('src/core/private_neutron_rans_trial.hpp', 'src/core/private_neutron_rans_encoder.hpp')) {
    $privateNeutron = Get-FlitzZipNativeTestSelection -Paths @($source)
    Assert-NativeSelection ($privateNeutron.mode -ceq 'component' -and !$privateNeutron.requireHip -and
        ($privateNeutron.components -join '|') -ceq 'private-neutron-cpu' -and
        (($privateNeutron.tests | Sort-Object) -join '|') -ceq (($privateNeutronExpected | Sort-Object) -join '|')) 'private CPU complete-frame and encoder headers select every private consumer without HIP'
}
$ransTestSource = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_rans_block.cpp')
Assert-NativeSelection ($ransTestSource.mode -ceq 'component' -and !$ransTestSource.requireHip -and
    (($ransTestSource.tests | Sort-Object) -join '|') -ceq ((@($ransExpected + $privateNeutronExpected) | Sort-Object) -join '|')) 'direct reader test-source edits retain all stock and private CPU registrations'
$wimAdmissionExpected = @('wim_provider_neutral_inventory_preserves_image_paths_sizes_and_times',
    'wim_provider_neutral_inventory_refuses_unsafe_facts_before_provider_callbacks',
    'wim_provider_neutral_inventory_refuses_paths_and_charges_before_publication',
    'wim_materialization_paths_preserve_logical_names_and_image_namespaces',
    'wim_provider_neutral_inventory_keeps_complete_path_set_and_count_gates')
$wimAdmission = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_wim_inventory_admission.cpp')
Assert-NativeSelection ($wimAdmission.mode -ceq 'component' -and !$wimAdmission.requireHip -and
    (($wimAdmission.tests | Sort-Object) -join '|') -ceq (($wimAdmissionExpected | Sort-Object) -join '|')) 'direct WIM provider admission fixture selects exactly its five CPU cases'
foreach ($source in @('src/wim/wim_inventory_admission.hpp', 'src/wim/wim_adapter.cpp', 'src/wim/wim_adapter.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($source)).mode -ceq 'full') "WIM provider inputs retain full native compatibility coverage: $source"
}
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('src/wim/wim_inventory_admission.hpp',
        'tests/cpp/test_wim_inventory_admission.cpp')).mode -ceq 'full') 'WIM production provider changes cannot narrow to metadata tests'
$classicCandidateExpected = @('wim_classic_candidate_explicit_profile_availability',
    'wim_classic_candidate_raw_restore_and_prepublication_refusals',
    'wim_classic_streamed_candidate_held_read_at_inspect_verify',
    'wim_classic_checked_payload_publication', 'wim_classic_checked_empty_payload_publication',
    'wim_classic_materialization_alias_pairs_preserve_verification_and_prevent_output',
    'wim_classic_streamed_extraction_candidate_checked_publish', 'wim_classic_streamed_unicode_candidate_held_inspect_verify',
    'wim_classic_streamed_unicode_extraction_candidate_checked_publish',
    'wim_classic_candidate_valid_compressed_metadata_checked_publish',
    'wim_classic_streamed_multi_image_verification_candidate',
    'wim_classic_streamed_ordinary_attributes_verification_candidate',
    'wim_classic_streamed_ordinary_attributes_payload_candidate',
    'wim_classic_streamed_security_references_verification_candidate')
$classicCandidate = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_wim_classic_candidate.cpp')
Assert-NativeSelection ($classicCandidate.mode -ceq 'component' -and !$classicCandidate.requireHip -and
    (($classicCandidate.tests | Sort-Object) -join '|') -ceq (($classicCandidateExpected | Sort-Object) -join '|')) 'direct classic WIM candidate fixture selects its exact fourteen CPU cases'
$multiSecurityReference = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_wim_multi_security_reference_candidate.cpp')
Assert-NativeSelection ($multiSecurityReference.mode -ceq 'component' -and !$multiSecurityReference.requireHip -and
    @($multiSecurityReference.tests).Count -eq 1 -and
    $multiSecurityReference.tests[0] -ceq 'wim_classic_streamed_multi_image_security_references_verification_candidate') 'direct multi-image security-reference candidate selects its exact CPU case'
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @(
        'tests/cpp/wim_streamed_multi_security_reference_fixture.hpp',
        'tests/cpp/test_wim_multi_security_reference_candidate.cpp')).mode -ceq 'full') 'Shared multi-image security-reference fixture retains full native coverage'
foreach ($source in @('src/wim/classic/wim_classic_owned.hpp','src/wim/classic/wim_raw_metadata.hpp',
        'src/wim/classic/wim_lzx32_decode.hpp','src/wim/classic/wim_classic_streamed_inventory.hpp',
        'src/wim/classic/wim_classic_multi_image_inventory.hpp',
        'src/wim/classic/wim_classic_data_bindings.hpp', 'src/wim/classic/wim_classic_unicode_data_bindings.hpp',
        'src/wim/classic/wim_classic_ordinary_attribute_payload_bindings.hpp',
        'src/wim/classic/wim_classic_security_reference_inventory.hpp',
        'src/wim/classic/wim_classic_multi_image_security_reference_inventory.hpp',
        'src/wim/wim_cabinet_codec.hpp',
        'src/core/file_publish.cpp', 'src/core/file_publish.hpp', 'src/core/integrity.cpp', 'src/core/integrity.hpp',
        'src/core/file_manifest.cpp', 'src/core/file_manifest.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($source)).mode -ceq 'full') "classic WIM source retains full native compatibility coverage: $source"
}
# These three research-path headers are compiled through the exact shared
# native fixture. Mixed direct-test edits cannot narrow that dependency.
foreach ($source in @('tools/research/classic_wim_reference/wim_raw_writer.hpp',
        'tools/research/classic_wim_reference/wim_raw_owned_decode.hpp',
        'tools/research/classic_wim_reference/wim_security_dentry_reference_fixture.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($source)).mode -ceq 'full') "WIM shared native fixture source retains full coverage: $source"
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($source,
            'tests/cpp/test_wim_classic_candidate.cpp')).mode -ceq 'full') "WIM shared native fixture cannot narrow with direct test source: $source"
}
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('src/wim/classic/wim_classic_owned.hpp',
        'tests/cpp/test_wim_classic_candidate.cpp')).mode -ceq 'full') 'classic WIM product source cannot narrow to candidate tests'
$unicodeWimName = 'wim_classic_unicode_empty_candidate_explicit_profile'
$unicodeWim = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_wim_compat.cpp')
Assert-NativeSelection ($unicodeWim.mode -ceq 'component' -and !$unicodeWim.requireHip -and
    @($unicodeWim.tests | Where-Object { $_ -ceq $unicodeWimName }).Count -eq 1) 'direct WIM compatibility source includes the exact Unicode/empty profile'
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('src/wim/classic/wim_raw_metadata.hpp',
        'tests/cpp/test_wim_compat.cpp')).mode -ceq 'full') 'Unicode WIM product source retains full native compatibility coverage'
# The stock Cabinet probe is a standalone correctness CTest, not a component
# registration in flitzzip_tests. Both its provider and its separate executable
# must retain the broad native route, rather than selecting no test.
foreach ($source in @('src/wim/wim_cabinet_codec.hpp', 'tests/cpp/wim_cabinet_stock_tests.cpp',
        'tests/cpp/wim_cabinet_xpress_fixture.hpp', 'tests/cpp/wim_streamed_extraction_fixture.hpp',
        'tests/cpp/wim_streamed_unicode_fixture.hpp', 'tests/cpp/wim_valid_compressed_metadata_fixture.hpp',
        'tests/cpp/wim_streamed_multi_image_fixture.hpp',
        'tests/cpp/wim_streamed_ordinary_attributes_fixture.hpp',
        'tests/cpp/wim_streamed_security_reference_fixture.hpp',
        'tests/cpp/wim_streamed_multi_security_reference_fixture.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($source)).mode -ceq 'full') "Stock WIM Cabinet provider and standalone CTest retain full native coverage: $source"
}
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/wim_valid_compressed_metadata_fixture.hpp',
        'tests/cpp/test_rans_block.cpp')).mode -ceq 'full') 'A shared WIM compressed metadata fixture cannot disappear in a mapped component batch'
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/wim_streamed_multi_image_fixture.hpp',
        'tests/cpp/test_rans_block.cpp')).mode -ceq 'full') 'A shared WIM multi-image fixture cannot disappear in a mapped component batch'
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/wim_streamed_ordinary_attributes_fixture.hpp',
        'tests/cpp/test_rans_block.cpp')).mode -ceq 'full') 'A shared WIM ordinary-attribute fixture cannot disappear in a mapped component batch'
# Existing and optional common commerce controls are separate correctness CTest source roles.
foreach ($source in @('include/flitz/commerce/store_entitlement_gate.hpp',
        'include/flitz/commerce/store_feature_policy.hpp', 'include/flitz/commerce/store_provider_owner_model.hpp',
        'tests/store_entitlement_gate_tests.cpp', 'tests/store_feature_policy_tests.cpp',
        'tests/store_provider_owner_model_tests.cpp', 'tests/commerce/CMakeLists.txt',
        'include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'tests/store_entitlement_adapter_r0_tests.cpp',
        'include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/store_product_operation_policy_r0_tests.cpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($source)).mode -ceq 'full') "Shared commerce CTest retains full native coverage: $source"
}
foreach ($header in @('include/flitz/commerce/store_entitlement_gate.hpp',
        'include/flitz/commerce/store_feature_policy.hpp', 'include/flitz/commerce/store_provider_owner_model.hpp',
        'include/flitz/commerce/store_entitlement_adapter_r0.hpp', 'include/flitz/commerce/store_product_operation_policy_r0.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($header,
            'tests/cpp/test_rans_block.cpp')).mode -ceq 'full') 'A shared commerce header cannot disappear in a mapped component batch'
}
$ignoredNativeChar = [string][char]0x00ad
$nativeAdapterAliases = @('Include/flitz/commerce/store_entitlement_adapter_r0.hpp',
    'tests/Store_entitlement_adapter_r0_tests.cpp',
    'include/flitz/commerce/store_entitlement_adapter_r0.hpp'.Replace('entitlement_', ('entitlement_' + $ignoredNativeChar)),
    'tests/store_entitlement_adapter_r0_tests.cpp'.Replace('entitlement_', ('entitlement_' + $ignoredNativeChar)),
    'Include/flitz/commerce/store_product_operation_policy_r0.hpp', 'tests/Store_product_operation_policy_r0_tests.cpp',
    'include/flitz/commerce/store_product_operation_policy_r0.hpp'.Replace('product_', ('product_' + $ignoredNativeChar)),
    'tests/store_product_operation_policy_r0_tests.cpp'.Replace('product_', ('product_' + $ignoredNativeChar)))
foreach ($aliasAdapter in $nativeAdapterAliases) {
    Assert-NativeSelectionRejected {
        Get-FlitzZipNativeTestSelection -Paths @($aliasAdapter, 'tests/cpp/test_rans_block.cpp')
    } 'exact ordinal source path'
    Assert-NativeSelectionRejected {
        Get-FlitzZipNativeTestSelection -Paths @($aliasAdapter) -Full
    } 'exact ordinal source path'
}
foreach ($source in @('src/gpu/hip_rans.cpp', 'src/gpu/hip_rans.hpp',
        'src/gpu/hip_rans.hip.cpp', 'src/gpu/rans_decode_plan.hpp')) {
    $rans = Get-FlitzZipNativeTestSelection -Paths @($source)
    Assert-NativeSelection ($rans.mode -ceq 'component' -and $rans.requireHip -and
        (($rans.tests | Sort-Object) -join '|') -ceq ((@($ransDeviceExpected + $encoderExpected) | Sort-Object) -join '|')) 'device reader inputs retain exact real-HIP kernel and operation consumers'
}
$ransBroad = Get-FlitzZipNativeTestSelection -Paths @('src/core/rans_block.cpp', 'CMakeLists.txt')
Assert-NativeSelection ($ransBroad.mode -ceq 'full') 'new reader mapping must not narrow CMake qualification'
$countsExpected = @('gpu_rans_counts_match_raw_adjacency_and_every_segment_context',
    'gpu_rans_counts_zero_predecessors_and_disappearing_contexts_reject_omitted_work',
    'gpu_rans_counts_projection_rejects_underflow_and_mass_overflow_then_recovers',
    'gpu_rans_counts_maximum_source_stays_bounded_and_preserves_all_bytes',
    'gpu_rans_counts_invalid_ranges_preserve_tables_and_inactive_guards',
    'gpu_rans_counts_operation_reuses_complete_statistics_across_all_projections',
    'gpu_rans_counts_operation_cancellation_invalidates_partial_caches_and_recovers',
    'gpu_rans_counts_operation_rejects_options_without_poisoning_completed_cache',
    'gpu_rans_counts_operation_maximum_source_and_independent_lifetimes')
foreach ($source in @('src/gpu/hip_rans_counts.hip.cpp', 'src/gpu/rans_count_plan.hpp',
        'src/gpu/hip_rans_statistics.cpp', 'src/gpu/hip_rans_statistics.hpp',
        'tests/cpp/test_gpu_rans_counts.cpp')) {
    $counts = Get-FlitzZipNativeTestSelection -Paths @($source)
    $expected = @($countsExpected)
    if ($source.StartsWith('src/')) { $expected += $encoderExpected }
    Assert-NativeSelection ($counts.mode -ceq 'component' -and $counts.requireHip -and
        (($counts.tests | Sort-Object) -join '|') -ceq (($expected | Sort-Object) -join '|')) 'count inputs retain every exact raw-statistics and fault consumer'
}
$modelsExpected = @('gpu_rans_models_row_mass_admission_rejects_partial_and_forged_metadata',
    'gpu_rans_models_integer_quotas_match_independent_golden_vectors',
    'gpu_rans_models_missing_contexts_and_full_width_singletons_are_explicit',
    'gpu_rans_models_corrupted_order_mass_and_frequencies_reject_before_publication',
    'gpu_rans_models_invalid_launch_and_precision_leave_guarded_storage_unchanged',
    'gpu_rans_streams_singleton_states_match_independent_fixed_bytes',
    'gpu_rans_streams_device_counts_models_and_bytes_cover_every_admitted_option',
    'gpu_rans_streams_invalid_plans_and_corrupted_models_reject_then_recover',
    'gpu_rans_streams_compaction_rejects_corrupt_ranges_before_dense_publication',
    'gpu_rans_streams_maximum_source_bound_and_multiple_dispatches')
foreach ($source in @('src/gpu/rans_model_plan.hpp', 'src/gpu/hip_rans_models.hip.cpp',
        'src/gpu/hip_rans_encode.hip.cpp', 'tests/cpp/rans_model_fixtures.hpp', 'tests/cpp/rans_stream_fixtures.hpp')) {
    $models = Get-FlitzZipNativeTestSelection -Paths @($source)
    $expected = @($modelsExpected)
    if ($source.StartsWith('src/')) { $expected += $encoderExpected }
    Assert-NativeSelection ($models.mode -ceq 'component' -and $models.requireHip -and
        (($models.tests | Sort-Object) -join '|') -ceq (($expected | Sort-Object) -join '|')) 'model and stream inputs retain every exact producer, wire-reader and failure consumer'
}
$sharedRansFixture = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/rans_gpu_fixtures.hpp')
Assert-NativeSelection ($sharedRansFixture.requireHip -and
    (($sharedRansFixture.tests | Sort-Object) -join '|') -ceq ((@($countsExpected + $modelsExpected + $encoderExpected) | Sort-Object) -join '|')) 'shared guarded GPU buffers retain all statistics, model and stream consumers'
foreach ($inputPaths in @(@('tests/cpp/test_dictionary_block.cpp'), $entropyPaths)) {
    $pathJson = ConvertTo-Json -InputObject $inputPaths -Compress
    $encoded = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($pathJson))
    $decoded = @(ConvertFrom-FlitzZipNativeSelectionPath -Base64 $encoded)
    Assert-NativeSelection (($decoded -join '|') -eq ($inputPaths -join '|')) 'single/multiple path array decoding'
}
foreach ($invalidJson in @('"tests/cpp/test_dictionary_block.cpp"', '[]', '[""]', '["../test.cpp"]', '[{}]', '["C:/test.cpp"]')) {
    $encoded = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($invalidJson))
    Assert-NativeSelectionRejected { ConvertFrom-FlitzZipNativeSelectionPath -Base64 $encoded } 'Native selection requires'
}
$entropy = Get-FlitzZipNativeTestSelection -Paths $entropyPaths
$entropyExpected = @(
    'flzip_gpu_efforts_preserve_dictionary_candidates_after_entropy_gain',
    'flzip_gpu_entropy_efforts_preserve_per_block_winners',
    'flzip_gpu_huffman_corruption_is_rejected', 'flzip_gpu_huffman_lookup_requires_exact_extent',
    'flzip_gpu_huffman_replaces_static_prefix_when_smaller',
    'flzip_gpu_huffman_sparse_lookup_validation', 'flzip_gpu_prefix_candidate_selection_is_per_block',
    'flzip_gpu_prefix_levels_compact_shifted_alphabet', 'flzip_gpu_prefix_malformed_codewords_are_rejected',
    'flzip_gpu_prefix_packing_matches_reference', 'flzip_gpu_prefix_segment_boundaries_roundtrip',
    'flzip_prefix_reference_cpu_decode_covers_every_symbol', 'flzip_prefix_reference_known_bytes',
    'flzip_required_gpu_huffman_blocks_honor_compression_level',
    'flzip_required_gpu_prefix_blocks_compress_low_entropy_payload',
    'flzip_required_gpu_prefix_blocks_compress_raw_blocks_inside_mixed_chunk',
    'flzip_required_gpu_prefix_payload_corruption_is_rejected',
    'flzip_required_gpu_prefix_table_corruption_is_rejected', 'gpu_block_batch_hip_identity'
)
Assert-NativeSelection ($entropy.mode -eq 'component' -and $entropy.requireHip -and
    (($entropy.tests | Sort-Object) -join '|') -ceq (($entropyExpected | Sort-Object) -join '|')) 'exact reviewed entropy consumers and required HIP'
Assert-NativeSelection ('flzip_gpu_entropy_efforts_preserve_per_block_winners' -in $entropy.tests -and
    'flzip_gpu_efforts_preserve_dictionary_candidates_after_entropy_gain' -in $entropy.tests) 'direct encoder integration consumers'
Assert-NativeSelection ('flzip_gpu_mixed_materialization_skips_unaligned_prefix_windows' -notin $entropy.tests) 'unrelated manual decoder fixture exclusion'
$sparsePaths = @('src/gpu/sparse_pattern_candidate.cpp', 'src/gpu/hip_sparse_pattern.hip.cpp')
$sparse = Get-FlitzZipNativeTestSelection -Paths $sparsePaths
$sparseExpected = @(
    'flzip_gpu_efforts_preserve_dictionary_candidates_after_entropy_gain',
    'flzip_gpu_entropy_efforts_preserve_per_block_winners',
    'flzip_long_sparse_pattern_v7_reader_roundtrip', 'flzip_long_sparse_pattern_writer_selects_v7',
    'flzip_sparse_pattern_cpu_reader_roundtrip', 'long_sparse_pattern_required_hip_roundtrip',
    'sparse_pattern_block_admits_canonical_payload', 'sparse_pattern_block_rejects_malformed_payload',
    'sparse_pattern_candidate_layout_precedes_device_work',
    'sparse_pattern_field_reader_rejects_truncation_and_wrapping_offsets',
    'sparse_pattern_hip_batch_preserves_block_offsets',
    'sparse_pattern_hip_batch_rejects_prepopulated_output_fields', 'sparse_pattern_long_period_boundaries',
    'sparse_pattern_replacements_validate_complete_internal_results', 'sparse_pattern_required_hip_encode_roundtrip'
)
Assert-NativeSelection ($sparse.mode -eq 'component' -and $sparse.requireHip -and
    (($sparse.tests | Sort-Object) -join '|') -ceq (($sparseExpected | Sort-Object) -join '|')) 'exact reviewed sparse candidate cohort and required HIP'
foreach ($name in @('sparse_pattern_hip_batch_rejects_prepopulated_output_fields',
        'sparse_pattern_hip_batch_preserves_block_offsets', 'long_sparse_pattern_required_hip_roundtrip',
        'flzip_sparse_pattern_cpu_reader_roundtrip', 'flzip_long_sparse_pattern_v7_reader_roundtrip',
        'flzip_long_sparse_pattern_writer_selects_v7',
        'sparse_pattern_field_reader_rejects_truncation_and_wrapping_offsets')) {
    Assert-NativeSelection ($name -in $sparse.tests) "sparse direct admission, layout and archive consumer coverage: $name"
}
$gpuBatch = Get-FlitzZipNativeTestSelection -Paths ($entropyPaths + $sparsePaths)
$expectedBatch = @($entropyExpected + $sparse.tests | Sort-Object -Unique)
Assert-NativeSelection ($gpuBatch.requireHip -and
    (($gpuBatch.tests | Sort-Object) -join '|') -ceq ($expectedBatch -join '|')) 'entropy/sparse batch preserves every consumer without repetition'
$dictionaryPaths = @('src/gpu/dictionary_candidate.cpp')
$dictionary = Get-FlitzZipNativeTestSelection -Paths $dictionaryPaths
Assert-NativeSelection ($dictionary.mode -eq 'component' -and $dictionary.requireHip -and $dictionary.tests.Count -eq 15) 'reviewed dictionary candidate cohort and required HIP'
foreach ($name in @('dictionary_off_grid_segmented_records_roundtrip',
        'dictionary_adjacent_periodic_blocks_preserve_encoded_bytes', 'dictionary_production_chunk_crc_and_decode',
        'flzip_gpu_dictionary_writer_levels_and_roundtrip', 'flzip_required_gpu_encoder_emits_no_cpu_deflate_blocks',
        'flzip_gpu_efforts_preserve_dictionary_candidates_after_entropy_gain')) {
    Assert-NativeSelection ($name -in $dictionary.tests) "dictionary admission, effort, grouping and publication coverage: $name"
}
Assert-NativeSelection ('dictionary_encoder_benchmark_opt_in' -notin $dictionary.tests -and
    'dictionary_decoder_independent_writer_fixture' -notin $dictionary.tests) 'candidate changes exclude opt-in timing and standalone decoder fixtures'
$allCandidates = Get-FlitzZipNativeTestSelection -Paths ($entropyPaths + $sparsePaths + $dictionaryPaths)
$dictionaryCodec = Get-FlitzZipNativeTestSelection -Paths @('src/gpu/hip_dictionary_matcher.hip.cpp')
Assert-NativeSelection ($dictionaryCodec.mode -eq 'component' -and $dictionaryCodec.requireHip) 'reviewed dictionary codec requires its component contracts and HIP'
foreach ($name in @('dictionary_gpu_stable_prefix_order_with_maximum_sentinels',
        'dictionary_gpu_matches_agree_with_exhaustive_reference', 'dictionary_encoder_agrees_with_dense_reference',
        'dictionary_gpu_maximum_batch_is_bounded', 'dictionary_decoder_rejects_incomplete_sequences',
        'dictionary_concurrent_dense_match_table', 'flzip_gpu_dictionary_writer_levels_and_roundtrip')) {
    Assert-NativeSelection ($name -in $dictionaryCodec.tests) "dictionary codec sort/search, decoder, concurrency and direct publication coverage: $name"
}
foreach ($name in @('dictionary_encoder_benchmark_opt_in', 'dictionary_sparse_pattern_reference_opt_in',
        'dictionary_interop_export_preserves_bytes_and_refuses_overwrite')) {
    Assert-NativeSelection ($name -notin $dictionaryCodec.tests) "codec changes do not select unrelated opt-in research or file-export fixtures: $name"
}
$expectedCandidates = @($entropyExpected + $sparse.tests + $dictionary.tests | Sort-Object -Unique)
Assert-NativeSelection ($allCandidates.requireHip -and
    (($allCandidates.tests | Sort-Object) -join '|') -ceq ($expectedCandidates -join '|')) 'candidate batch preserves every consumer without repetition'
foreach ($shared in @('src/gpu/dictionary_candidate.hpp', 'src/gpu/dictionary_matcher.cpp', 'src/gpu/dictionary_device.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths ($dictionaryPaths + $shared)).mode -eq 'full') "unmapped dictionary boundary retains broader coverage: $shared"
}
Assert-NativeSelection ('gpu_block_batch_hip_identity' -notin $sparse.tests -and
    'flzip_gpu_prefix_packing_matches_reference' -notin $sparse.tests) 'sparse changes exclude unrelated encoder and standalone batch fixtures'
foreach ($shared in @('src/gpu/sparse_pattern_candidate.hpp', 'src/gpu/sparse_pattern_device.hpp',
        'src/core/sparse_pattern_block.cpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths ($sparsePaths + $shared)).mode -eq 'full') "unmapped sparse shared/parser input retains broader coverage: $shared"
}
$repeated = Get-FlitzZipNativeTestSelection -Paths ($entropyPaths + $entropyPaths + 'docs/design.md')
Assert-NativeSelection (($repeated.tests -join '|') -eq ($entropy.tests -join '|')) 'batch union deduplicates cases'
foreach ($shared in @('src/gpu/hip_codec_support.hpp', 'src/gpu/hip_codec.hip.cpp', 'CMakeLists.txt',
        'tests/cpp/test_main.cpp', 'tests/cpp/test_util.hpp', 'tests/cpp/test_zstd_bounds.cpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths ($entropyPaths + $shared)).mode -eq 'full') "unmapped/shared inputs retain broad coverage: $shared"
}
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths $entropyPaths -Full).mode -eq 'full') 'explicit full qualification'
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_main.cpp')).mode -eq 'runner') 'runner-only edits select registry contracts'
$inventory = @(Get-FlitzZipNativeTestInventory)
$selectorText = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'native_test_selection.ps1'), [Text.Encoding]::UTF8)
$mappedHeaders = @([regex]::Matches($selectorText, '(?i)tests/cpp/[A-Za-z0-9_./-]+\.h(?:pp)?\b') |
    ForEach-Object Value | Sort-Object -Unique)
$headerTextCache = @{}
foreach ($header in $mappedHeaders) {
    $selection = Get-FlitzZipNativeTestSelection -Paths @($header)
    Assert-NativeHeaderConsumersSelected -Root $root -Header $header -Selection $selection -Inventory $inventory -TextCache $headerTextCache
}
$ctestFixture = @'
{"kind":"ctestInfo","version":{"major":1,"minor":0},"tests":[
{"name":"flitzzip_tests","properties":[{"name":"LABELS","value":["mixed-native"]}]},
{"name":"contracts","properties":[{"name":"LABELS","value":["correctness","dependency"]}]},
{"name":"measured","properties":[{"name":"LABELS","value":["measurement"]}]}]}
'@
Assert-FlitzZipCTestExecutionInventory -Inventory ($ctestFixture | ConvertFrom-Json)
$storePath = Join-Path $root 'build/Release/flitz_store_entitlement_gate_tests.exe'
$storeFixture = [pscustomobject]@{ tests = @(
    [pscustomobject]@{ name = 'flitz_store_entitlement_gate'; command = @($storePath)
        properties = @([pscustomobject]@{ name = 'LABELS'; value = @('correctness') }) }) }
Assert-NativeSelection ((Get-FlitzZipStoreEntitlementCTestCommand -Inventory $storeFixture) -ceq
    [IO.Path]::GetFullPath($storePath)) 'Store entitlement exact standalone CTest command'
foreach ($invalid in @(
        [pscustomobject]@{ tests = @() },
        [pscustomobject]@{ tests = @($storeFixture.tests[0], $storeFixture.tests[0]) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_entitlement_gate'
                command = @($storePath, '--skip'); properties = $storeFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_entitlement_gate'
                command = @('relative.exe'); properties = $storeFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_entitlement_gate'
                command = @($storePath); properties = @([pscustomobject]@{ name = 'LABELS'; value = @('measurement') }) }) })) {
    Assert-NativeSelectionRejected { Get-FlitzZipStoreEntitlementCTestCommand -Inventory $invalid } 'Store entitlement CTest'
}
$storeRelative = 'build/Release/flitz_store_entitlement_gate_tests.exe'
$storeTarget = [pscustomobject]@{ target = 'flitz_store_entitlement_gate_tests'; path = $storeRelative }
Assert-FlitzZipStoreEntitlementReceipt -Admission ([pscustomobject]@{ executables = @($storeTarget) }) `
    -Root $root -Command ([IO.Path]::GetFullPath($storePath))
foreach ($invalid in @(
        [pscustomobject]@{ executables = @() },
        [pscustomobject]@{ executables = @($storeTarget, $storeTarget) },
        [pscustomobject]@{ executables = @([pscustomobject]@{ target = 'other_target'; path = $storeRelative }) },
        [pscustomobject]@{ executables = @([pscustomobject]@{ target = 'flitz_store_entitlement_gate_tests'
                path = 'build/Release/other.exe' }) })) {
    Assert-NativeSelectionRejected {
        Assert-FlitzZipStoreEntitlementReceipt -Admission $invalid -Root $root -Command ([IO.Path]::GetFullPath($storePath))
    } 'Store entitlement CTest'
}
# Exact second fixed role: no missing/duplicate/aliased CTest or receipt target.
$featurePath = Join-Path $root 'build/Release/flitz_store_feature_policy_tests.exe'
$featureFixture = [pscustomobject]@{ tests = @(
    [pscustomobject]@{ name = 'flitz_store_feature_policy'; command = @($featurePath)
        properties = @([pscustomobject]@{ name = 'LABELS'; value = @('correctness') }) }) }
Assert-NativeSelection ((Get-FlitzZipStoreFeaturePolicyCTestCommand -Inventory $featureFixture) -ceq
    [IO.Path]::GetFullPath($featurePath)) 'Store feature policy exact standalone CTest command'
foreach ($invalid in @(
        [pscustomobject]@{ tests = @() },
        [pscustomobject]@{ tests = @($storeFixture.tests[0]) },
        [pscustomobject]@{ tests = @($featureFixture.tests[0], $featureFixture.tests[0]) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_feature_policy'
                command = @($featurePath, '--skip'); properties = $featureFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_feature_policy'
                command = @('relative.exe'); properties = $featureFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_feature_policy'
                command = @($featurePath); properties = @([pscustomobject]@{ name = 'LABELS'; value = @('measurement') }) }) })) {
    Assert-NativeSelectionRejected { Get-FlitzZipStoreFeaturePolicyCTestCommand -Inventory $invalid } 'Store feature policy CTest'
}
$featureRelative = 'build/Release/flitz_store_feature_policy_tests.exe'
$featureTarget = [pscustomobject]@{ target = 'flitz_store_feature_policy_tests'; path = $featureRelative }
Assert-FlitzZipStoreFeaturePolicyReceipt -Admission ([pscustomobject]@{ executables = @($storeTarget, $featureTarget) }) `
    -Root $root -Command ([IO.Path]::GetFullPath($featurePath))
foreach ($invalid in @(
        [pscustomobject]@{ executables = @() },
        [pscustomobject]@{ executables = @($storeTarget) },
        [pscustomobject]@{ executables = @($featureTarget, $featureTarget) },
        [pscustomobject]@{ executables = @([pscustomobject]@{ target = 'flitz_store_feature_policy_tests'
                path = $storeRelative }) })) {
    Assert-NativeSelectionRejected {
        Assert-FlitzZipStoreFeaturePolicyReceipt -Admission $invalid -Root $root -Command ([IO.Path]::GetFullPath($featurePath))
    } 'Store feature policy CTest'
}
# Exact third fixed role: no missing/duplicate/aliased CTest or receipt target.
$providerPath = Join-Path $root 'build/Release/flitz_store_provider_owner_model_tests.exe'
$providerFixture = [pscustomobject]@{ tests = @(
    [pscustomobject]@{ name = 'flitz_store_provider_owner_model'; command = @($providerPath)
        properties = @([pscustomobject]@{ name = 'LABELS'; value = @('correctness') }) }) }
Assert-NativeSelection ((Get-FlitzZipStoreProviderOwnerCTestCommand -Inventory $providerFixture) -ceq
    [IO.Path]::GetFullPath($providerPath)) 'Store provider owner exact standalone CTest command'
foreach ($invalid in @(
        [pscustomobject]@{ tests = @() },
        [pscustomobject]@{ tests = @($storeFixture.tests[0]) },
        [pscustomobject]@{ tests = @($providerFixture.tests[0], $providerFixture.tests[0]) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_provider_owner_model'
                command = @($providerPath, '--skip'); properties = $providerFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_provider_owner_model'
                command = @('relative.exe'); properties = $providerFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_provider_owner_model'
                command = @($providerPath); properties = @([pscustomobject]@{ name = 'LABELS'; value = @('measurement') }) }) })) {
    Assert-NativeSelectionRejected { Get-FlitzZipStoreProviderOwnerCTestCommand -Inventory $invalid } 'Store provider owner CTest'
}
$providerRelative = 'build/Release/flitz_store_provider_owner_model_tests.exe'
$providerTarget = [pscustomobject]@{ target = 'flitz_store_provider_owner_model_tests'; path = $providerRelative }
Assert-FlitzZipStoreProviderOwnerReceipt -Admission ([pscustomobject]@{ executables = @($storeTarget, $providerTarget) }) `
    -Root $root -Command ([IO.Path]::GetFullPath($providerPath))
foreach ($invalid in @(
        [pscustomobject]@{ executables = @() },
        [pscustomobject]@{ executables = @($storeTarget) },
        [pscustomobject]@{ executables = @($providerTarget, $providerTarget) },
        [pscustomobject]@{ executables = @([pscustomobject]@{ target = 'flitz_store_provider_owner_model_tests'
                path = $storeRelative }) })) {
    Assert-NativeSelectionRejected {
        Assert-FlitzZipStoreProviderOwnerReceipt -Admission $invalid -Root $root -Command ([IO.Path]::GetFullPath($providerPath))
    } 'Store provider owner CTest'
}
$adapterPath = Join-Path $root 'build/Release/flitz_store_entitlement_adapter_r0_tests.exe'
$adapterFixture = [pscustomobject]@{ tests = @(
    [pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'; command = @($adapterPath)
        properties = @([pscustomobject]@{ name = 'LABELS'; value = @('correctness') }) }) }
Assert-NativeSelection ((Get-FlitzZipStoreEntitlementAdapterCTestCommand -Inventory $adapterFixture) -ceq
    [IO.Path]::GetFullPath($adapterPath)) 'Store entitlement adapter exact standalone CTest command'
foreach ($invalid in @(
        [pscustomobject]@{ tests = @() },
        [pscustomobject]@{ tests = @($storeFixture.tests[0]) },
        [pscustomobject]@{ tests = @($adapterFixture.tests[0], $adapterFixture.tests[0]) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'Flitz_store_entitlement_adapter_r0'
                command = @($adapterPath); properties = $adapterFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'
                command = @($adapterPath, '--skip'); properties = $adapterFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'
                command = @('relative.exe'); properties = $adapterFixture.tests[0].properties }) },
        [pscustomobject]@{ tests = @([pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'
                command = @($adapterPath); properties = @([pscustomobject]@{ name = 'LABELS'; value = @('measurement') }) }) })) {
    Assert-NativeSelectionRejected { Get-FlitzZipStoreEntitlementAdapterCTestCommand -Inventory $invalid } 'Store entitlement adapter CTest'
}
$ignoredSuiteChar = [string][char]0x00ad
$foreignAdapterName = 'flitz_store_entitlement_' + $ignoredSuiteChar + 'adapter_r0'
$foreignLabelName = 'LA' + $ignoredSuiteChar + 'BELS'
$foreignLabelValue = 'correct' + $ignoredSuiteChar + 'ness'
$foreignAdapterSuite = [pscustomobject]@{ name = $foreignAdapterName; command = @($adapterPath)
    properties = $adapterFixture.tests[0].properties }
$foreignCaseAdapterSuite = [pscustomobject]@{ name = 'Flitz_store_entitlement_adapter_r0'; command = @($adapterPath)
    properties = $adapterFixture.tests[0].properties }
foreach ($foreignSuite in @($foreignAdapterSuite, $foreignCaseAdapterSuite)) {
    foreach ($candidateSuites in @(@($foreignSuite), @($foreignSuite, $adapterFixture.tests[0]),
            @($adapterFixture.tests[0], $foreignSuite))) {
        Assert-NativeSelectionRejected {
            Get-FlitzZipStoreEntitlementAdapterCTestCommand -Inventory ([pscustomobject]@{ tests = $candidateSuites })
        } 'Store entitlement adapter CTest'
    }
}
foreach ($foreignLabel in @(
        @([pscustomobject]@{ name = $foreignLabelName; value = @('correctness') }),
        @([pscustomobject]@{ name = 'LABELS'; value = @($foreignLabelValue) }),
        @([pscustomobject]@{ name = 'LABELS'; value = @(1) }),
        @([pscustomobject]@{ name = 'LABELS'; value = @('correctness') },
            [pscustomobject]@{ name = $foreignLabelName; value = @('correctness') }))) {
    $foreignLabelSuite = [pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'; command = @($adapterPath)
        properties = $foreignLabel }
    Assert-NativeSelectionRejected {
        Get-FlitzZipStoreEntitlementAdapterCTestCommand -Inventory ([pscustomobject]@{ tests = @($foreignLabelSuite) })
    } 'Store entitlement adapter CTest'
}
$adapterRelative = 'build/Release/flitz_store_entitlement_adapter_r0_tests.exe'
$adapterTarget = [pscustomobject]@{ target = 'flitz_store_entitlement_adapter_r0_tests'; path = $adapterRelative }
Assert-FlitzZipStoreEntitlementAdapterReceipt -Admission ([pscustomobject]@{ executables = @($storeTarget, $adapterTarget) }) `
    -Root $root -Command ([IO.Path]::GetFullPath($adapterPath))
foreach ($invalid in @(
        [pscustomobject]@{ executables = @() },
        [pscustomobject]@{ executables = @($storeTarget) },
        [pscustomobject]@{ executables = @($adapterTarget, $adapterTarget) },
        [pscustomobject]@{ executables = @([pscustomobject]@{ target = 'Flitz_store_entitlement_adapter_r0_tests'
                path = $adapterRelative }) },
        [pscustomobject]@{ executables = @([pscustomobject]@{ target = 'flitz_store_entitlement_adapter_r0_tests'
                path = $storeRelative }) })) {
    Assert-NativeSelectionRejected {
        Assert-FlitzZipStoreEntitlementAdapterReceipt -Admission $invalid -Root $root -Command ([IO.Path]::GetFullPath($adapterPath))
    } 'Store entitlement adapter CTest'
}
$foreignAdapterTarget = [pscustomobject]@{ target = ('flitz_store_entitlement_' + $ignoredSuiteChar + 'adapter_r0_tests')
    path = $adapterRelative }
$foreignCaseAdapterTarget = [pscustomobject]@{ target = 'Flitz_store_entitlement_adapter_r0_tests'
    path = $adapterRelative }
foreach ($foreignTarget in @($foreignAdapterTarget, $foreignCaseAdapterTarget)) {
    foreach ($candidateTargets in @(@($foreignTarget), @($foreignTarget, $adapterTarget),
            @($adapterTarget, $foreignTarget))) {
        Assert-NativeSelectionRejected {
            Assert-FlitzZipStoreEntitlementAdapterReceipt -Admission ([pscustomobject]@{ executables = $candidateTargets }) `
                -Root $root -Command ([IO.Path]::GetFullPath($adapterPath))
        } 'Store entitlement adapter CTest'
    }
}
Assert-NativeSelectionRejected {
    Get-FlitzZipStoreControlCTestCommand -Inventory $providerFixture -FeaturePolicy -ProviderOwner
} 'one exact role'
Assert-NativeSelectionRejected {
    Assert-FlitzZipStoreControlReceipt -Admission ([pscustomobject]@{ executables = @($providerTarget) }) `
        -Root $root -Command ([IO.Path]::GetFullPath($providerPath)) -FeaturePolicy -ProviderOwner
} 'one exact role'
foreach ($oldSwitch in @('FeaturePolicy', 'ProviderOwner')) {
    $flags = @{ EntitlementAdapter = $true }
    $flags[$oldSwitch] = $true
    Assert-NativeSelectionRejected {
        Get-FlitzZipStoreControlCTestCommand -Inventory $adapterFixture @flags
    } 'one exact role'
    Assert-NativeSelectionRejected {
        Assert-FlitzZipStoreControlReceipt -Admission ([pscustomobject]@{ executables = @($adapterTarget) }) `
            -Root $root -Command ([IO.Path]::GetFullPath($adapterPath)) @flags
    } 'one exact role'
}
# Missing or aliased commerce commands refuse before the receipt-admission backend.
Assert-NativeSelectionRejected {
    Assert-FlitzZipCTestExecutableAdmission -Inventory $storeFixture -Root $root -RequireStoreEntitlement
} 'Store feature policy CTest'
$missingProvider = [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0]) }
Assert-NativeSelectionRejected {
    Assert-FlitzZipCTestExecutableAdmission -Inventory $missingProvider -Root $root -RequireStoreEntitlement
} 'Store provider owner CTest'
$aliasedFeature = [pscustomobject]@{ name = 'flitz_store_feature_policy'; command = @($storePath)
    properties = $featureFixture.tests[0].properties }
$aliasedProviderStore = [pscustomobject]@{ name = 'flitz_store_provider_owner_model'; command = @($storePath)
    properties = $providerFixture.tests[0].properties }
$aliasedProviderFeature = [pscustomobject]@{ name = 'flitz_store_provider_owner_model'; command = @($featurePath)
    properties = $providerFixture.tests[0].properties }
$caseAliasedProviderFeature = [pscustomobject]@{ name = 'flitz_store_provider_owner_model'; command = @($featurePath.ToUpperInvariant())
    properties = $providerFixture.tests[0].properties }
foreach ($aliasedCommerce in @(
        [pscustomobject]@{ tests = @($storeFixture.tests[0], $aliasedFeature, $providerFixture.tests[0]) },
        [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0], $aliasedProviderStore) },
        [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0], $aliasedProviderFeature) },
        [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0], $caseAliasedProviderFeature) })) {
    Assert-NativeSelectionRejected {
        Assert-FlitzZipCTestExecutableAdmission -Inventory $aliasedCommerce -Root $root -RequireStoreEntitlement
    } 'Store commerce CTests require distinct'
}

$missingAdapter = [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0], $providerFixture.tests[0]) }
Assert-NativeSelectionRejected {
    Assert-FlitzZipCTestExecutableAdmission -Inventory $missingAdapter -Root $root -RequireStoreEntitlement
} 'Store entitlement adapter CTest'
foreach ($aliasAdapterCommand in @($storePath, $featurePath, $providerPath, $providerPath.ToUpperInvariant())) {
    $aliasedAdapterTest = [pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'; command = @($aliasAdapterCommand)
        properties = $adapterFixture.tests[0].properties }
    $aliasedAdapterInventory = [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0],
            $providerFixture.tests[0], $aliasedAdapterTest) }
    Assert-NativeSelectionRejected {
        Assert-FlitzZipCTestExecutableAdmission -Inventory $aliasedAdapterInventory -Root $root -RequireStoreEntitlement
    } 'Store commerce CTests require distinct'
}
$outsideAdapter = [pscustomobject]@{ name = 'flitz_store_entitlement_adapter_r0'
    command = @((Join-Path $root 'outside/flitz_store_entitlement_adapter_r0_tests.exe'))
    properties = $adapterFixture.tests[0].properties }
$outsideAdapterInventory = [pscustomobject]@{ tests = @($storeFixture.tests[0], $featureFixture.tests[0],
        $providerFixture.tests[0], $outsideAdapter) }
Assert-NativeSelectionRejected {
    Assert-FlitzZipCTestExecutableAdmission -Inventory $outsideAdapterInventory -Root $root -RequireStoreEntitlement
} 'Store entitlement adapter CTest executable is outside'

foreach ($invalid in @(
        $ctestFixture.Replace('"major":1', '"major":2'),
        $ctestFixture.Replace('"correctness","dependency"', '"unknown"'),
        $ctestFixture.Replace('"correctness","dependency"', '"correctness","measurement"'),
        $ctestFixture.Replace('["correctness","dependency"]', '"correctness"'),
        $ctestFixture.Replace('"name":"contracts"', '"name":"flitzzip_tests"'),
        $ctestFixture.Replace('"mixed-native"', '"correctness"'),
        $ctestFixture.Replace('"name":"flitzzip_tests"', '"name":"unknown_mixed_registry"'),
        $ctestFixture.Replace('"name":"contracts"', '"name":42'),
        $ctestFixture.Replace('"correctness","dependency"', '"measurement"'),
        '{"kind":"ctestInfo","version":{"major":1},"tests":[]}')) {
    Assert-NativeSelectionRejected { Assert-FlitzZipCTestExecutionInventory -Inventory ($invalid | ConvertFrom-Json) } 'CTest'
}
$measurementExpected = @('flzip_cpu_pattern_decode_benchmark_opt_in',
    'flzip_gpu_pattern_decode_benchmark_opt_in',
    'dictionary_encoder_benchmark_opt_in',
    'dictionary_production_benchmark_opt_in',
    'gpu_block_batch_benchmark_opt_in',
    'memory_benchmark_source_handoff_rejects_stale_metadata_and_recovers',
    'memory_benchmark_cpu_pipeline_is_byte_exact_and_ram_only',
    'memory_benchmark_all_efforts_preserve_corpus_bytes_and_backend_identity',
    'memory_benchmark_neutron_pipeline_requires_real_hip_and_exact_bytes',
    'memory_benchmark_suite_accounts_for_container_overhead')
$measurementActual = @($inventory | Where-Object role -eq 'Measurement' | Select-Object -ExpandProperty name)
Assert-NativeSelection ((($measurementActual | Sort-Object) -join '|') -ceq
    (($measurementExpected | Sort-Object) -join '|')) 'live benchmark pipelines require explicit measurement roles; other correctness cases remain admitted'
$folderCachePath = 'src/app/folder_size_cache.hpp'
$folderCacheExpected = @($inventory | Where-Object source -eq 'tests/cpp/test_folder_size_cache.cpp' |
    Select-Object -ExpandProperty name | Sort-Object)
$folderCache = Get-FlitzZipNativeTestSelection -Paths @($folderCachePath)
Assert-NativeSelection ($folderCache.mode -eq 'component' -and -not $folderCache.requireHip -and
    ($folderCache.tests -join '|') -ceq ($folderCacheExpected -join '|')) 'cache selects every registered lifetime and allocation-failure case'
$folderCacheBatch = Get-FlitzZipNativeTestSelection -Paths @($folderCachePath, $folderCachePath,
    'tests/cpp/test_folder_size_cache.cpp')
Assert-NativeSelection (($folderCacheBatch.tests -join '|') -ceq ($folderCacheExpected -join '|')) 'cache changes and tests form one complete deduplicated cohort'
$folderCacheGpu = Get-FlitzZipNativeTestSelection -Paths (@($folderCachePath) + $entropyPaths)
$folderCacheGpuExpected = @($folderCacheExpected + $entropyExpected | Sort-Object -Unique)
Assert-NativeSelection ($folderCacheGpu.requireHip -and
    ($folderCacheGpu.tests -join '|') -ceq ($folderCacheGpuExpected -join '|')) 'cache selection preserves unrelated required-HIP consumers'
foreach ($shared in @('src/app/main_window.hpp', 'src/app/queue_metadata.hpp', 'src/app/unreviewed_cache.hpp',
        'CMakeLists.txt', 'tests/cpp/test_util.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($folderCachePath, $shared)).mode -eq 'full') "shared or unreviewed cache consumers retain full native qualification: $shared"
}
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @($folderCachePath) -Full).mode -eq 'full') 'explicit full cache qualification remains broad'
$monitorPaths = @('src/app/cpu_sampling.hpp', 'src/app/pdh_percentage_sampler.hpp',
    'src/app/performance_counters.hpp', 'src/app/graph_series.hpp', 'src/app/main_window_monitor.cpp')
$monitorExpected = @($inventory | Where-Object { $_.source -in @('tests/cpp/test_system_layout.cpp',
        'tests/cpp/test_resource_usage.cpp') } | Select-Object -ExpandProperty name | Sort-Object)
foreach ($monitorPath in $monitorPaths) {
    $monitor = Get-FlitzZipNativeTestSelection -Paths @($monitorPath)
    Assert-NativeSelection ($monitor.mode -eq 'component' -and -not $monitor.requireHip -and
        ($monitor.tests -join '|') -ceq ($monitorExpected -join '|')) "complete monitor and accounting consumers: $monitorPath"
}
$monitorBatch = Get-FlitzZipNativeTestSelection -Paths ($monitorPaths + $monitorPaths + 'tests/cpp/test_system_layout.cpp')
Assert-NativeSelection (($monitorBatch.tests -join '|') -ceq ($monitorExpected -join '|')) 'monitor batch retains every case without repetition'
$monitorGpu = Get-FlitzZipNativeTestSelection -Paths ($monitorPaths + $entropyPaths)
$monitorGpuExpected = @($monitorExpected + $entropyExpected | Sort-Object -Unique)
Assert-NativeSelection ($monitorGpu.requireHip -and
    ($monitorGpu.tests -join '|') -ceq ($monitorGpuExpected -join '|')) 'monitor selection cannot discard GPU consumers or hardware admission'
foreach ($shared in @('src/app/main_window.hpp', 'src/app/main_window_state.hpp', 'src/app/unreviewed_monitor.hpp',
        'src/core/resource_usage.cpp', 'CMakeLists.txt', 'tests/cpp/test_util.hpp')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths ($monitorPaths + $shared)).mode -eq 'full') "unreviewed/shared monitor dependencies retain broad coverage: $shared"
}
Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths $monitorPaths -Full).mode -eq 'full') 'explicit full monitor qualification remains broad'
$sevenzip = Get-FlitzZipNativeTestSelection -Paths @('third_party/lzma_sdk/C/7zArcIn.c')
$sevenzipExpected = @($inventory | Where-Object { $_.source -in @('tests/cpp/test_sevenzip_compat.cpp',
        'tests/cpp/test_sevenzip_ppmd.cpp') } | Select-Object -ExpandProperty name | Sort-Object)
Assert-NativeSelection ($sevenzip.mode -eq 'component' -and -not $sevenzip.requireHip -and
    ($sevenzip.tests -join '|') -ceq ($sevenzipExpected -join '|')) '7z header parser selects all registered parser and decoder consumers'
foreach ($shared in @('third_party/lzma_sdk/C/7z.h', 'third_party/lzma_sdk/C/LzmaDec.c', 'third_party/lzma_sdk/C/CpuArch.h')) {
    Assert-NativeSelection ((Get-FlitzZipNativeTestSelection -Paths @('third_party/lzma_sdk/C/7zArcIn.c', $shared)).mode -eq 'full') "shared SDK changes retain broader coverage: $shared"
}
$testPath = 'tests/cpp/test_dictionary_block.cpp'
$testOnly = Get-FlitzZipNativeTestSelection -Paths @($testPath)
$expected = @($inventory | Where-Object source -eq $testPath | Select-Object -ExpandProperty name | Sort-Object)
Assert-NativeSelection ($testOnly.mode -eq 'component' -and -not $testOnly.requireHip -and
    ($testOnly.tests -join '|') -eq ($expected -join '|')) 'registered changed test source coverage'
$combined = Get-FlitzZipNativeTestSelection -Paths ($entropyPaths + $testPath)
Assert-NativeSelection ($combined.requireHip -and $combined.tests.Count -eq ($entropy.tests.Count + $expected.Count)) 'distinct mechanisms form one deduplicated batch'
$guiPaths = @('tests/cpp/test_main_window_extraction.cpp', 'tests/cpp/test_main_window_queue_controls.cpp')
$guiExpected = @($inventory | Where-Object { $_.source -in $guiPaths } | Select-Object -ExpandProperty name | Sort-Object)
$guiSelection = Get-FlitzZipNativeTestSelection -Paths $guiPaths
Assert-NativeSelection ($guiExpected.Count -gt 0 -and $guiSelection.mode -eq 'component' -and
    -not $guiSelection.requireHip -and ($guiSelection.tests -join '|') -ceq ($guiExpected -join '|')) 'conditional GUI target sources select every registered changed case'
$winSource = 'tests/cpp/test_compression_stream_io.cpp'
$winExpected = @($inventory | Where-Object source -eq $winSource | Select-Object -ExpandProperty name | Sort-Object)
$winSelection = Get-FlitzZipNativeTestSelection -Paths @($winSource)
Assert-NativeSelection ($winExpected.Count -gt 0 -and $winSelection.mode -eq 'component' -and
    ($winSelection.tests -join '|') -ceq ($winExpected -join '|')) 'conditional Windows test source remains inventoried'

$ownedRoot = [IO.Path]::GetFullPath((Join-Path $root 'out/native-selection-tests'))
$fixtureRoot = Join-Path $ownedRoot ([guid]::NewGuid().ToString('N'))
$fixtureTests = Join-Path $fixtureRoot 'tests/cpp'
New-Item -ItemType Directory -Path $fixtureTests -Force | Out-Null
try {
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), 'add_library(flitzzip_test_objects OBJECT tests/cpp/test_fixture.cpp)')
    $fixtureSource = Join-Path $fixtureTests 'test_fixture.cpp'
    [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(sample) {}`nTEST_CASE(sample_longer) {}")
    $sharedHeader = Join-Path $fixtureTests 'shared.hpp'
    $nestedHeader = Join-Path $fixtureTests 'nested.HPP'
    [IO.File]::WriteAllText($sharedHeader, "#pragma once`n#include `"nested.HPP`"")
    [IO.File]::WriteAllText($nestedHeader, "#pragma once`n#include `"shared.hpp`"")
    $outsideHeader = Join-Path (Split-Path -Parent $fixtureTests) 'outside.hpp'
    [IO.File]::WriteAllText($outsideHeader, '#pragma once')
    [IO.File]::WriteAllText($fixtureSource, "#include `"nested.HPP`"`n#include `"../outside.hpp`"`nTEST_CASE(sample) {}`nTEST_CASE(sample_longer) {}")
    $outsideClosure = Get-NativeTestHeaderClosure -Root $fixtureRoot -Source 'tests/cpp/test_fixture.cpp' -TextCache @{}
    Assert-NativeSelection (-not $outsideClosure.Contains([IO.Path]::GetFullPath($outsideHeader))) 'test-header traversal must not read outside its declared scope'
    $lateSource = Join-Path $fixtureTests 'test_late.cpp'
    [IO.File]::WriteAllText($lateSource, @'
#include "nested.HPP"
TEST_CASE(late_consumer) {
#if FLITZZIP_ENABLE_HIP
    auto info = query_gpu_info();
#endif
}
'@)
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), 'add_library(flitzzip_test_objects OBJECT tests/cpp/test_fixture.cpp tests/cpp/test_late.cpp)')
    $lateInventory = @(Get-FlitzZipNativeTestInventory -Root $fixtureRoot)
    $incomplete = [pscustomobject]@{ mode = 'component'; tests = @('sample', 'sample_longer'); requireHip = $true }
    $lateCache = @{}
    Assert-NativeSelectionRejected {
        Assert-NativeHeaderConsumersSelected -Root $fixtureRoot -Header 'tests/cpp/shared.hpp' -Selection $incomplete -Inventory $lateInventory -TextCache $lateCache
    } 'missing registered consumer: late_consumer'
    $incomplete.tests += 'late_consumer'
    $incomplete.requireHip = $false
    Assert-NativeSelectionRejected {
        Assert-NativeHeaderConsumersSelected -Root $fixtureRoot -Header 'tests/cpp/shared.hpp' -Selection $incomplete -Inventory $lateInventory -TextCache $lateCache
    } 'dropped HIP admission'
    $incomplete.requireHip = $true
    Assert-NativeHeaderConsumersSelected -Root $fixtureRoot -Header 'tests/cpp/shared.hpp' -Selection $incomplete -Inventory $lateInventory -TextCache $lateCache
    Assert-NativeHeaderConsumersSelected -Root $fixtureRoot -Header 'tests/cpp/shared.hpp' -Selection ([pscustomobject]@{ mode = 'full' }) -Inventory $lateInventory -TextCache $lateCache
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), 'add_library(flitzzip_test_objects OBJECT tests/cpp/test_fixture.cpp)')
    [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(sample) {}`nTEST_CASE(sample_longer) {}")
    $conditionalGui = Join-Path $fixtureTests 'test_gui.cpp'
    [IO.File]::WriteAllText($conditionalGui, 'TEST_CASE(gui_click) {}')
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), @'
add_library(flitzzip_test_objects OBJECT tests/cpp/test_fixture.cpp)
if(TARGET flitzzip_gui)
  target_sources(flitzzip_test_objects PRIVATE tests/cpp/test_gui.cpp)
endif()
'@)
    $conditionalSelection = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_gui.cpp') -Root $fixtureRoot
    Assert-NativeSelection ($conditionalSelection.mode -eq 'component' -and
        ($conditionalSelection.tests -join '|') -ceq 'gui_click') 'conditional GUI target source is selected without a full driver'
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), @'
add_library(flitzzip_test_objects OBJECT tests/cpp/test_fixture.cpp)
target_sources(flitzzip_test_objects PUBLIC tests/cpp/test_gui.cpp)
'@)
    Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'Unsupported native test object target_sources'
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), 'add_library(flitzzip_test_objects OBJECT tests/cpp/test_fixture.cpp)')
    $overlapping = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_fixture.cpp') -Root $fixtureRoot
    Assert-NativeSelection ($overlapping.tests.Count -eq 2) 'overlapping names remain distinct exact cases'
    Assert-NativeSelection (-not $overlapping.requireHip) 'ordinary registered sources do not require a device'
    foreach ($deviceBody in @("#if FLITZZIP_ENABLE_HIP`n// device assertions`n#endif",
            "#if 0`n// inactive branch`n#elif FLITZZIP_ENABLE_HIP`n// device assertions`n#endif",
            'if (!flitzzip::query_gpu_info().available) { return; }',
            'if (!flitzzip::hip_device_available()) { return; }',
            'flitzzip::require_hip_device_ready();',
            'const auto& kernels = flitzzip::hip_kernel_api();')) {
        [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(new_device_boundary) {`n$deviceBody`n}")
        $deviceSelection = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_fixture.cpp') -Root $fixtureRoot
        Assert-NativeSelection ($deviceSelection.mode -eq 'component' -and $deviceSelection.requireHip -and
            ($deviceSelection.tests -join '|') -ceq 'new_device_boundary') 'new device suites cannot pass by skipping HIP'
    }
    foreach ($conditional in @("#if FLITZZIP_ENABLE_HIP`nTEST_CASE(sample) {}`n#endif",
            "#ifdef _WIN32`n#if FLITZZIP_ENABLE_HIP`nTEST_CASE(sample) {}`n#endif`n#endif",
            "#ifdef _WIN32`n#else`nTEST_CASE(sample) {}`n#endif")) {
        [IO.File]::WriteAllText($fixtureSource, $conditional)
        Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'unsupported build condition'
    }
    foreach ($portable in @("#ifdef _WIN32`nTEST_CASE(sample) {}`n#endif",
            "#if defined(_WIN32)`nTEST_CASE(sample) {}`n#endif",
            "TEST_CASE(sample) {`n#if FLITZZIP_ENABLE_HIP`n// optional body`n#endif`n}")) {
        [IO.File]::WriteAllText($fixtureSource, $portable)
        Assert-NativeSelection (@(Get-FlitzZipNativeTestInventory -Root $fixtureRoot).Count -eq 1) 'Windows registration and build-conditional bodies remain compatible'
    }
    [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(sample) {}`n  TEST_CASE(indented) {}")
    Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'unsupported registration syntax'
    [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(sample) {}`nTEST_CASE(sample) {}")
    Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'Duplicate native test registration'
    [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(sample) {}`nTEST_CASE(measured, TestExecutionRole::Measurement) {}")
    $roleInventory = @(Get-FlitzZipNativeTestInventory -Root $fixtureRoot)
    Assert-NativeSelection (($roleInventory.name -join '|') -ceq 'sample|measured' -and
        ($roleInventory.role -join '|') -ceq 'Correctness|Measurement') 'both execution roles retain inventory and exact selection'
    $roleSelection = Get-FlitzZipNativeTestSelection -Paths @('tests/cpp/test_fixture.cpp') -Root $fixtureRoot
    Assert-NativeSelection (($roleSelection.tests -join '|') -ceq 'measured|sample') 'default selection does not lose measurement cases'
    Assert-NativeSelection ((@($roleSelection.roles | Sort-Object name | ForEach-Object { "$($_.name):$($_.role)" }) -join '|') -ceq
        'measured:Measurement|sample:Correctness') 'selection retains exact source-bound roles for restricted execution'
    foreach ($role in @('Unknown', 'static_cast<TestExecutionRole>(42)')) {
        [IO.File]::WriteAllText($fixtureSource, "TEST_CASE(sample) {}`nTEST_CASE(measured, $role) {}")
        Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'unsupported registration syntax'
    }
    [IO.File]::WriteAllText($fixtureSource, '// no registrations')
    Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'no recognized cases'
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), 'add_library(different_target OBJECT test.cpp)')
    Assert-NativeSelectionRejected { Get-FlitzZipNativeTestInventory -Root $fixtureRoot } 'Cannot resolve'
    [IO.File]::WriteAllText((Join-Path $fixtureRoot 'CMakeLists.txt'), @'
add_library(flitzzip_test_objects OBJECT
  tests/cpp/test_sevenzip_compat.cpp
  tests/cpp/test_sevenzip_ppmd.cpp
  tests/cpp/test_fixture.cpp)
'@)
    [IO.File]::WriteAllText((Join-Path $fixtureTests 'test_sevenzip_compat.cpp'),
        "TEST_CASE(sevenzip_input_bounds) {}`nTEST_CASE(shared_seek_bounds) {}")
    [IO.File]::WriteAllText((Join-Path $fixtureTests 'test_sevenzip_ppmd.cpp'), 'TEST_CASE(decoder_owner_cleanup) {}')
    [IO.File]::WriteAllText($fixtureSource, 'TEST_CASE(unrelated_codec) {}')
    $ownedSevenzip = Get-FlitzZipNativeTestSelection -Paths @('third_party/lzma_sdk/C/7zArcIn.c') -Root $fixtureRoot
    $ownedExpected = @('decoder_owner_cleanup', 'sevenzip_input_bounds', 'shared_seek_bounds')
    Assert-NativeSelection ($ownedSevenzip.mode -eq 'component' -and -not $ownedSevenzip.requireHip -and
        ($ownedSevenzip.tests -join '|') -ceq ($ownedExpected -join '|')) 'format-owned parser tests are complete regardless of names and exclude unrelated sources'
} finally {
    $prefix = $ownedRoot.TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    if (-not [IO.Path]::GetFullPath($fixtureRoot).StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Refusing to remove an unverified native-selection fixture.'
    }
    Remove-Item -LiteralPath $fixtureRoot -Recurse -Force
}

# Protocol cases isolate the admission dependency; real admission uses the
# Python real-file regressions and the live native qualification cohort.
$nativeAdmissionOriginal = ${function:Get-FlitzZipNativeExecutionAdmission}
$script:NativeAdmissionCalls = [Collections.Generic.List[string]]::new()
$script:NativeAdmissionReject = $false
function Get-FlitzZipNativeExecutionAdmission {
    param([string]$TestRunner, [string]$Cli, [switch]$RequireCli, [switch]$RequireHip, [string]$Configuration)
    $script:NativeAdmissionCalls.Add("$TestRunner|cli=$($RequireCli.IsPresent)|hip=$($RequireHip.IsPresent)|configuration=$Configuration")
    if ($script:NativeAdmissionReject) { throw 'fixture executable admission rejected' }
    [pscustomobject]@{TestRunner = $TestRunner; Cli = $Cli;
        Receipt = [pscustomobject]@{receipt_sha256 = 'controlled-admission';
            recipe = [pscustomobject]@{FLITZZIP_ENABLE_HIP = $(if ($RequireHip) { 'ON' } else { 'OFF' })}}}
}

$script:NativeFixtureCalls = [Collections.Generic.List[string]]::new()
$script:NativeFixtureMode = 'pass'
$script:NativeFixtureHipMode = 'ready'

# Purpose: Supply controlled CLI readiness output to the actual component executor.
# Inputs: Argument must be gpu-info; fixture state can reject before or after execution.
# Outputs: Records the call and returns the declared compiled/available HIP state.
function Invoke-NativeFixtureCli {
    param([string]$Argument)
    $script:NativeFixtureCalls.Add("cli:$Argument")
    $global:LASTEXITCODE = if ($script:NativeFixtureHipMode -eq 'cpu-only') { 1 }
        elseif ($script:NativeFixtureHipMode -eq 'cpu-error') { 2 } else { 0 }
    $checks = @($script:NativeFixtureCalls | Where-Object { $_ -eq 'cli:gpu-info' }).Count
    if ($script:NativeFixtureHipMode -in @('not-compiled', 'cpu-only', 'cpu-success', 'cpu-error')) { 'hip_compiled=false' } else { 'hip_compiled=true' }
    if ($script:NativeFixtureHipMode -in @('unavailable', 'cpu-only', 'cpu-success', 'cpu-error') -or ($script:NativeFixtureHipMode -eq 'lost' -and $checks -gt 1)) {
        'available=false'
    } else { 'available=true' }
}

# Purpose: Exercise exact success/failure parsing and early-stop behavior without running native workloads.
# Inputs: Name is the requested case; fixture mode alters its process status or registry output.
# Outputs: Records one invocation and emits controlled runner output and exit status.
function Invoke-NativeFixtureCase {
    param([string]$Filter)
    Assert-NativeSelection ($Filter.StartsWith('=')) 'production component calls must use exact selection'
    $Name = $Filter.Substring(1)
    $script:NativeFixtureCalls.Add("case:$Name")
    $assertionFailed = $script:NativeFixtureMode -eq 'assertion-failure' -or
        ($script:NativeFixtureMode -eq 'mixed-failure' -and $Name -eq 'first')
    $global:LASTEXITCODE = if ($script:NativeFixtureMode -eq 'crash') { -1073741819 }
        elseif ($script:NativeFixtureMode -eq 'failure' -or $assertionFailed) { 1 } else { 0 }
    if ($script:NativeFixtureMode -eq 'wrong-name') { '[RUN ] unexpected_case' } else { "[RUN ] $Name" }
    if ($script:NativeFixtureMode -eq 'wrong-count') { '[RUN ] unexpected_second_case'; '2 tests, 0 failed' }
    elseif ($script:NativeFixtureMode -eq 'conflicting-summary') { '1 tests, 1 failed'; '1 tests, 0 failed' }
    elseif ($assertionFailed) { '1 tests, 1 failed' }
    elseif ($script:NativeFixtureMode -ne 'no-summary') { '1 tests, 0 failed' }
}

$controlled = [pscustomobject]@{ mode = 'component'; components = @('fixture'); tests = @('first', 'second'); requireHip = $true }
Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -Configuration Debug | Out-Null
Assert-NativeSelection ($script:NativeAdmissionCalls.Count -eq 1) 'one admission before a nonempty cohort'
Assert-NativeSelection ($script:NativeAdmissionCalls[0] -ceq 'Invoke-NativeFixtureCase|cli=True|hip=True|configuration=Debug') 'exact configuration and backend requirements reach admission'
Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first|case:second|cli:gpu-info') 'each case once with before/after HIP checks'
$script:NativeFixtureCalls.Clear()
$script:NativeAdmissionReject = $true
Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli } 'fixture executable admission rejected'
Assert-NativeSelection ($script:NativeFixtureCalls.Count -eq 0) 'rejected admission cannot start CLI or runner'
$script:NativeAdmissionReject = $false
foreach ($mode in @('failure', 'wrong-name', 'wrong-count', 'no-summary')) {
    $script:NativeFixtureCalls.Clear()
    $script:NativeFixtureMode = $mode
    Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli } 'did not run exactly once and pass'
    Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first') "stop after first failed case: $mode"
}
$script:NativeFixtureMode = 'assertion-failure'
$script:NativeFixtureCalls.Clear()
Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli } 'did not run exactly once and pass'
Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first') 'default execution still stops on an ordinary assertion failure'
foreach ($mode in @('assertion-failure', 'mixed-failure')) {
    $script:NativeFixtureMode = $mode
    $script:NativeFixtureCalls.Clear()
    $expectedFailures = if ($mode -eq 'assertion-failure') { 'first, second' } else { 'first' }
    Assert-NativeSelectionRejected {
        Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -ContinueAfterAssertionFailure
    } "Native batch assertion failures: $expectedFailures"
    Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first|cli:gpu-info|case:second|cli:gpu-info') 'batch executes each case once and retains readiness after failures'
}
foreach ($mode in @('failure', 'wrong-name', 'wrong-count', 'no-summary', 'crash', 'conflicting-summary')) {
    $script:NativeFixtureMode = $mode
    $script:NativeFixtureCalls.Clear()
    Assert-NativeSelectionRejected {
        Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -ContinueAfterAssertionFailure
    } 'did not run exactly once and pass'
    Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first') "batch stops on process/registry failure: $mode"
}
$script:NativeFixtureMode = 'assertion-failure'
$script:NativeFixtureHipMode = 'lost'
$script:NativeFixtureCalls.Clear()
Assert-NativeSelectionRejected {
    Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -ContinueAfterAssertionFailure
} 'requires a compiled HIP backend'
Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first|cli:gpu-info') 'batch must stop if an assertion failure coincides with lost HIP readiness'
$script:NativeFixtureHipMode = 'ready'
$script:NativeFixtureMode = 'pass'
$script:NativeFixtureCalls.Clear()
$batchOutput = @(Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -ContinueAfterAssertionFailure)
Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first|case:second|cli:gpu-info') 'passing batch does not repeat cases or readiness checks'
Assert-NativeSelection (@($batchOutput | Where-Object { $_ -match '^Native component tests passed: 2 cases;' }).Count -eq 1) 'passing batch emits exactly one truthful summary'
$script:NativeFixtureMode = 'pass'
foreach ($mode in @('not-compiled', 'unavailable', 'lost')) {
    $script:NativeFixtureCalls.Clear()
    $script:NativeFixtureHipMode = $mode
    Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli } 'requires a compiled HIP backend'
    $expectedCalls = if ($mode -eq 'lost') { 'cli:gpu-info|case:first|case:second|cli:gpu-info' } else { 'cli:gpu-info' }
    Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq $expectedCalls) "actual HIP readiness rejection: $mode"
}
$script:NativeFixtureHipMode = 'ready'
Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -CpuOnlyValidation } 'CPU-only binary'
$script:NativeFixtureHipMode = 'cpu-only'
$script:NativeFixtureCalls.Clear()
$cpuOutput = @(Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -CpuOnlyValidation)
Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info|case:first|case:second|cli:gpu-info') 'explicit CPU validation retains exact cases and backend checks'
Assert-NativeSelection (@($cpuOutput | Where-Object { $_ -match 'GPU assertions are not qualified' }).Count -eq 1) 'CPU results must not imply GPU qualification'
foreach ($mode in @('cpu-success', 'cpu-error')) {
    $script:NativeFixtureHipMode = $mode
    $script:NativeFixtureCalls.Clear()
    Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli -CpuOnlyValidation } 'CPU-only binary'
    Assert-NativeSelection (($script:NativeFixtureCalls -join '|') -eq 'cli:gpu-info') "CPU info exit status must match the CLI unavailable contract: $mode"
}
$script:NativeFixtureHipMode = 'cpu-only'
Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $controlled -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli } 'requires a compiled HIP backend'
Assert-FlitzZipCpuValidationReceipt -Receipt ([pscustomobject]@{ recipe = @{ FLITZZIP_ENABLE_HIP = 'OFF' } })
Assert-NativeSelectionRejected { Assert-FlitzZipCpuValidationReceipt -Receipt ([pscustomobject]@{ recipe = @{ FLITZZIP_ENABLE_HIP = 'ON' } }) } 'HIP OFF'
$script:NativeFixtureHipMode = 'ready'
foreach ($cases in @(@(), @('first', 'first'))) {
    $invalid = [pscustomobject]@{ mode = 'component'; tests = $cases; requireHip = $true }
    $script:NativeFixtureCalls.Clear()
    Assert-NativeSelectionRejected { Invoke-FlitzZipNativeTestSelection -Selection $invalid -TestRunner Invoke-NativeFixtureCase -Cli Invoke-NativeFixtureCli } 'nonempty unique selection'
    Assert-NativeSelection ($script:NativeFixtureCalls.Count -eq 0) 'invalid plans must execute nothing'
}
# Purpose: Exercise the actual absence gate with independent status/field combinations and CLI acquisition failure.
# Inputs: One fixture row and the expected dependency-check command; caller preferences must remain unchanged.
# Outputs: Returns declared public capability fields or throws; never invokes a native workload.
function Invoke-NativeAbsenceFixtureCli {
    param([string]$Argument)
    Assert-NativeSelection ($Argument -ceq 'dependency-check') 'absence gate uses dependency admission'
    Assert-NativeSelection (-not $PSNativeCommandUseErrorActionPreference) 'expected absence codes are captured'
    if ($script:NativeAbsenceCase.ContainsKey('throw')) { throw 'independent CLI acquisition failure' }
    $global:LASTEXITCODE = $script:NativeAbsenceCase.exitCode
    if ($script:NativeAbsenceCase.ContainsKey('compiled')) { "hip_compiled=$($script:NativeAbsenceCase.compiled)" }
    if ($script:NativeAbsenceCase.ContainsKey('available')) { "available=$($script:NativeAbsenceCase.available)" }
}

$absenceCases = @(
    @{ exitCode = 11; compiled = 'true'; available = 'false'; accepted = $true },
    @{ exitCode = 12; compiled = 'true'; available = 'false'; accepted = $true },
    @{ exitCode = 0; compiled = 'true'; available = 'true'; accepted = $false },
    @{ exitCode = 13; compiled = 'true'; available = 'false'; accepted = $false },
    @{ exitCode = 1; compiled = 'true'; available = 'false'; accepted = $false },
    @{ exitCode = 10; compiled = 'false'; available = 'false'; accepted = $false },
    @{ exitCode = 11; compiled = 'false'; available = 'false'; accepted = $false },
    @{ exitCode = 12; compiled = 'true'; available = 'true'; accepted = $false },
    @{ exitCode = 11; available = 'false'; accepted = $false },
    @{ exitCode = 12; compiled = 'true'; accepted = $false }
)
$priorNativePreference = Get-Variable PSNativeCommandUseErrorActionPreference -ErrorAction SilentlyContinue
$priorNativePreferenceValue = if ($null -ne $priorNativePreference) { $priorNativePreference.Value } else { $null }
try {
    foreach ($parentPreference in @($false, $true)) {
        $PSNativeCommandUseErrorActionPreference = $parentPreference
        foreach ($case in $absenceCases) {
            $script:NativeAbsenceCase = $case
            if ($case.accepted) {
                Assert-FlitzZipNativeHipAbsence -Cli Invoke-NativeAbsenceFixtureCli | Out-Null
                Assert-NativeSelection ($LASTEXITCODE -eq 0) 'admitted absence normalizes its handled status'
            } else {
                Assert-NativeSelectionRejected {
                    Assert-FlitzZipNativeHipAbsence -Cli Invoke-NativeAbsenceFixtureCli
                } 'admitted runtime/device absence'
            }
            Assert-NativeSelection ($PSNativeCommandUseErrorActionPreference -eq $parentPreference) 'absence gate restores caller preferences'
        }
        $script:NativeAbsenceCase = @{ throw = $true }
        Assert-NativeSelectionRejected {
            Assert-FlitzZipNativeHipAbsence -Cli Invoke-NativeAbsenceFixtureCli
        } 'independent CLI acquisition failure'
        Assert-NativeSelection ($PSNativeCommandUseErrorActionPreference -eq $parentPreference) 'failed absence query restores caller preferences'
    }
} finally {
    if ($null -ne $priorNativePreference) {
        $PSNativeCommandUseErrorActionPreference = $priorNativePreferenceValue
    } else {
        Remove-Variable PSNativeCommandUseErrorActionPreference -ErrorAction SilentlyContinue
    }
}
# Record actual dispatch and fail safely if a restricted cohort reaches its
# measurement body. The sentinel performs no timed or benchmark work.
function Invoke-NativeRoleFixture {
    param([string]$Filter)
    $name = $Filter.Substring(1)
    $script:NativeRoleCalls.Add($name)
    if ($name -ceq 'measured' -and $script:NativeRoleMeasurementForbidden) {
        throw 'Restricted native execution reached the measurement sentinel.'
    }
    "[RUN ] $name"
    if ($name -ceq $script:NativeRoleFailure) {
        $global:LASTEXITCODE = 1
        "[FAIL] $name"
        '1 tests, 1 failed'
    } else {
        $global:LASTEXITCODE = 0
        "[PASS] $name"
        '1 tests, 0 failed'
    }
}

# A recording readiness boundary proves admission happens around actual work,
# while an invalid or entirely deferred selection must never query the backend.
function Invoke-NativeRoleFixtureCli {
    param([string]$Command)
    if ($Command -cne 'gpu-info') { throw 'Unexpected component readiness command.' }
    $script:NativeRoleCliCalls++
    $global:LASTEXITCODE = 0
    'hip_compiled=true'
    'available=true'
}

$script:NativeRoleCalls = [Collections.Generic.List[string]]::new()
$script:NativeRoleCliCalls = 0
$script:NativeRoleFailure = ''
$script:NativeRoleMeasurementForbidden = $true
$roleRecords = @(
    [pscustomobject]@{ name = 'early'; role = 'Correctness' },
    [pscustomobject]@{ name = 'measured'; role = 'Measurement' },
    [pscustomobject]@{ name = 'late'; role = 'Correctness' })
$restricted = [pscustomobject]@{ mode = 'component'; components = @('role-control')
    tests = @('early', 'measured', 'late'); requireHip = $true; roles = $roleRecords }
$restrictedOutput = @(Invoke-FlitzZipNativeTestSelection -Selection $restricted -TestRunner Invoke-NativeRoleFixture `
    -Cli Invoke-NativeRoleFixtureCli -CorrectnessOnly)
Assert-NativeSelection (($script:NativeRoleCalls -join '|') -ceq 'early|late') 'restricted dispatch excludes the real measurement sentinel and preserves order'
Assert-NativeSelection ($script:NativeRoleCliCalls -eq 2) 'restricted correctness preserves both required-HIP admission checks'
Assert-NativeSelection (@($restrictedOutput | Where-Object { $_ -ceq 'DEFERRED native measurement case: measured' }).Count -eq 1) 'measurement deferral is exact and visible'
Assert-NativeSelection (($restricted.tests -join '|') -ceq 'early|measured|late') 'restricted execution preserves caller selection'

$script:NativeRoleCalls.Clear()
$script:NativeRoleMeasurementForbidden = $false
$null = @(Invoke-FlitzZipNativeTestSelection -Selection $restricted -TestRunner Invoke-NativeRoleFixture -Cli Invoke-NativeRoleFixtureCli)
Assert-NativeSelection (($script:NativeRoleCalls -join '|') -ceq 'early|measured|late') 'default component execution retains every measurement case'
$script:NativeRoleMeasurementForbidden = $true

foreach ($invalid in @(
        @{ roles = @() }, @{ roles = @($null) },
        @{ roles = @($roleRecords[0], $roleRecords[1]) },
        @{ roles = @($roleRecords[0], $roleRecords[1], $roleRecords[0]) },
        @{ roles = @($roleRecords) + @([pscustomobject]@{ name = 'extra'; role = 'Measurement' }) },
        @{ roles = @($roleRecords[0], $roleRecords[1], [pscustomobject]@{ name = 'late'; role = 'Unknown' }) },
        @{ roles = @($roleRecords[0], $roleRecords[1], [pscustomobject]@{ name = 'LATE'; role = 'Correctness' }) })) {
    $restricted.roles = $invalid.roles
    $script:NativeRoleCalls.Clear()
    $script:NativeRoleCliCalls = 0
    Assert-NativeSelectionRejected {
        Invoke-FlitzZipNativeTestSelection -Selection $restricted -TestRunner Invoke-NativeRoleFixture `
            -Cli Invoke-NativeRoleFixtureCli -CorrectnessOnly
    } 'execution roles'
    Assert-NativeSelection ($script:NativeRoleCalls.Count -eq 0 -and $script:NativeRoleCliCalls -eq 0) 'invalid role metadata fails before test dispatch or backend access'
}
$restricted.roles = $roleRecords
$script:NativeRoleCalls.Clear()
$script:NativeRoleCliCalls = 0
$allMeasurements = [pscustomobject]@{ mode = 'component'; components = @('measurement-control')
    tests = @('measured'); requireHip = $true; roles = @($roleRecords[1]) }
$deferredOutput = @(Invoke-FlitzZipNativeTestSelection -Selection $allMeasurements -TestRunner Invoke-NativeRoleFixture `
    -Cli Invoke-NativeRoleFixtureCli -CorrectnessOnly)
Assert-NativeSelection ($script:NativeRoleCalls.Count -eq 0 -and $script:NativeRoleCliCalls -eq 0) 'an entirely deferred cohort launches no test or backend query'
Assert-NativeSelection (($deferredOutput -join '|') -match 'DEFERRED native component cohort' -and
    ($deferredOutput -join '|') -notmatch '(?i)passed') 'an entirely deferred cohort cannot report a passing test'

$script:NativeRoleCalls.Clear()
$script:NativeRoleFailure = 'early'
Assert-NativeSelectionRejected {
    Invoke-FlitzZipNativeTestSelection -Selection $restricted -TestRunner Invoke-NativeRoleFixture `
        -Cli Invoke-NativeRoleFixtureCli -CorrectnessOnly -ContinueAfterAssertionFailure
} 'Native batch assertion failures: early'
Assert-NativeSelection (($script:NativeRoleCalls -join '|') -ceq 'early|late') 'restricted batch mode retains failures and later correctness work without measuring'

# Execute the public adapter with a recording dependency, then omit the forwarding
# argument in an owned copy to prove the control detects that regression.
function Test-NativeCorrectnessWrapperForwarding {
    $fixture = Join-Path $root ('out/native-component-wrapper-' + [guid]::NewGuid().ToString('N'))
    $scripts = Join-Path $fixture 'tools'
    if ((Get-Item -LiteralPath (Join-Path $root 'out')).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw 'Refusing a redirected component wrapper fixture root.'
    }
    $wrapper = Join-Path $scripts 'native_component_tests.ps1'
    $created = $false
    try {
        New-Item -ItemType Directory -Path $fixture | Out-Null
        $created = $true
        New-Item -ItemType Directory -Path $scripts | Out-Null
        Copy-Item -LiteralPath (Join-Path $root 'tools/native_component_tests.ps1') -Destination $wrapper
        [IO.File]::WriteAllText((Join-Path $scripts 'native_test_selection.ps1'), @'
function ConvertFrom-FlitzZipNativeSelectionPath { param([string]$Base64) @('tests/cpp/test_fixture.cpp') }
function Get-FlitzZipNativeTestSelection { param($Paths, $Root) [pscustomobject]@{ mode = 'component'; requireHip = $true } }
function Invoke-FlitzZipNativeTestSelection {
    param($Selection, $TestRunner, $Cli, [switch]$CpuOnlyValidation, [switch]$CorrectnessOnly, $Configuration)
    if ($Configuration -cne 'Debug') { throw 'Component wrapper lost its explicit build configuration.' }
    "component_forward_correctness=$($CorrectnessOnly.IsPresent)"
}
'@)
        $encoded = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes('["tests/cpp/test_fixture.cpp"]'))
        foreach ($restrictedMode in @($false, $true)) {
            $output = @(& $wrapper -ChangedPathBase64 $encoded -CorrectnessOnly:$restrictedMode -Configuration Debug)
            $expected = "component_forward_correctness=$restrictedMode"
            Assert-NativeSelection (@($output | Where-Object { $_ -ceq $expected }).Count -eq 1) 'public component adapter forwards the explicit mode exactly once'
        }
        $source = [IO.File]::ReadAllText($wrapper)
        $argument = ' -CorrectnessOnly:$CorrectnessOnly'
        Assert-NativeSelection ([regex]::Matches($source, [regex]::Escape($argument)).Count -eq 1) 'wrapper forwarding mutation identifies one actual command argument'
        [IO.File]::WriteAllText($wrapper, $source.Replace($argument, ''))
        $mutated = @(& $wrapper -ChangedPathBase64 $encoded -CorrectnessOnly -Configuration Debug)
        Assert-NativeSelection (@($mutated | Where-Object { $_ -ceq 'component_forward_correctness=False' }).Count -eq 1) 'recording boundary detects omitted restricted-mode forwarding'
    } finally {
        if ($created -and (Test-Path -LiteralPath $fixture)) {
            $absolute = [IO.Path]::GetFullPath($fixture)
            $prefix = [IO.Path]::GetFullPath((Join-Path $root 'out')) + [IO.Path]::DirectorySeparatorChar
            $resolved = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $fixture).Path)
            if (-not $absolute.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase) -or
                -not $resolved.Equals($absolute, [StringComparison]::OrdinalIgnoreCase) -or
                ((Get-Item -LiteralPath $fixture).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                throw 'Refusing redirected component wrapper fixture cleanup.'
            }
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    }
}
Test-NativeCorrectnessWrapperForwarding
Set-Item -Path Function:Get-FlitzZipNativeExecutionAdmission -Value $nativeAdmissionOriginal
$global:LASTEXITCODE = 0
Write-Output 'Native selection registry, component, HIP, absence, exact execution and early-stop contracts passed.'
