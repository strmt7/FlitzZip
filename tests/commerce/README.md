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

## Optional original product-operation admission controls

The fifth isolated correctness target, `flitz_store_product_operation_policy_r0`,
is disabled by default. In a separate fresh standalone build directory, add
`-DFLITZ_ENABLE_STORE_PRODUCT_OPERATION_R0_TESTS=ON` to the configure command.
The existing four test targets and ordinary product features remain unchanged.

The policy distinguishes existing-data inspection, verification, decoding,
extraction, restoration, recovery and basic new work from prospective advanced
new work. Free operations and safe continuation of already-owned work cannot
be made contingent on premium entitlement. Advanced new work only has a
prospective opt-in admission relation through the existing injectable adapter;
the caller must independently bind the actual product, app, catalogue and
owner. This is not a feature lock, ownership grant or native Store interface.

Direct strict-warning and address/undefined-behavior sanitizer runs exercise
all 256 by 256 product/action values with four representative intent values
and the exact synthetic query-only adapter controls. The optional configured
build and CTest receipt are separate qualifications. No actual product use,
payment, Store purchase, offline retail entitlement, release or title is
established.
