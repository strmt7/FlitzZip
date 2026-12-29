# Compressed RPM decoded scratch custody

A compressed RPM restore must not create directories in an absent requested
destination before the compressed wrapper and CPIO entry roster are admitted.
The local refinement reserves its private decoded payload at an existing
ordinary destination or its nearest existing ordinary ancestor. It retains
the existing decoded-size limit, cancellation checkpoints, and private payload
lifetime. Stored (uncompressed) RPM uses the existing direct CPIO route.

The new source includes directed regression cases covering gzip, bzip2, xz
and Zstd compressed failures, missing destination chains, existing sentinels,
valid reuse and the selected-output CPIO alias-pair refusal. Logical inventory
and significant single names remain unchanged.

## Dated portable scratch check

On 2026-12-29, a bounded invented POSIX fixture compared the exact prior
scratch source from `0042ed93f451ee03ff6aa4c34596d505c5362fd6` and the selected
scratch source. Fifteen staged input roles matched before and after each
ordinary and AddressSanitizer/UndefinedBehaviorSanitizer lane. Both selected
runs returned zero; both prior runs returned 78 under the new controls.
The selected runs kept the missing destination chain absent in three
directed controls, retained three retirements and one conflict refusal, and
refused both selected alias pairs. All compile, link and run stderr streams
were empty.

The 130-byte result was identical within each version:

- Prior SHA-256:
  `cc7b101bacfde80727083540ffb3375a3536274fc00dc0f683f3aa1e4797aa0a`.
- Selected SHA-256:
  `23344d3fb7b71c38f616d1034fac5cf252a491d39d0295d55089b0ea4bfbb910`.

This was a direct scratch-primitive test, without the RPM decoder or a
complete extraction pipeline. Leak detection was disabled. Native Windows
restore, filesystem races, arbitrary destination aliases, full product
verification and any security advisory or alert closure remain separate.

The selected product source identities (native Git blobs) are:

- `src/core/file_publish.hpp`: `c34dfe34ed4724375e7ec889943e4bc9a4a5dc56`.
- `src/core/file_publish.cpp`: `b6b4298664c777e20be872f5d5154a32b9bc6944`.
- `src/rpm/rpm_adapter.cpp`: `b9cc3b1804927d43baa56dc0d8734386fcf9f5ff`.
- `tests/cpp/test_rpm_compat.cpp`: `9c847f23457d095e262e4f54a539938ffa8f3e68`.
