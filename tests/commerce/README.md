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
