# Store entitlement state control

This original, provider-neutral component is an isolated source and
correctness control, not an installed application, Store license provider,
product SKU, purchase path or active premium feature. A product must separately
admit an official Store API provider and its exact assigned app/add-on SKU,
and define which new operations are premium. Existing-data access, integrity,
recovery, cancellation and safe transaction completion remain independent.

Use a qualified compiler and CMake in a fresh out-of-source build directory:

```text
cmake -S tests/commerce -B build/commerce-controls
cmake --build build/commerce-controls --config Release
ctest --test-dir build/commerce-controls -C Release --output-on-failure
```

The test uses synthetic IDs only. Its result qualifies the observed state
control, not Microsoft Store purchases, offline entitlement behavior,
release rights, signing or a product binary.

## Shared observation and provider-owner correctness controls

The entitlement and feature policy tests also exercise typed observation
origin, freshness and callback identity. The separate
`flitz_store_provider_owner_model` test exercises portable mock custody,
invalidation and controlled synthetic worker delivery. Its test-only
`Threads::Threads` dependency is resolved by the qualified CMake/compiler
environment. The three named correctness targets are independent of product
activation, package installation and Store APIs. Direct strict-warning and
address/undefined-behavior sanitizer runs qualify the observed source controls;
the standalone three-target configured build and CTest receipt are separate
qualification steps. No thread-race exhaustiveness, leak, native provider,
Store licence, offline retail policy or purchase is established.

## Original injectable entitlement transport relation

The fourth test-only target, `flitz_store_entitlement_adapter_r0`, preserves
the existing gate, feature policy and provider-owner model controls. It
adds closed logical Store query and user-consent/window relations through
an invented transport, not a second production licensing implementation.
Direct strict and address/undefined-behavior sanitizer evidence covers
the eight baseline groups and separate real C++ thread supplement. The
configured fourth-target build and CTest receipt remain separate claims.
No payment, StoreContext, real SKU, native provider or release is admitted.
A future native adapter must independently validate actual package, user,
catalogue, UI thread and owner/callback retirement.
