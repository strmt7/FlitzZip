# Original bounded archive transactions

This independent development graph integrates the existing original Raw/Fill
wire facade and private decoded roster with the existing clean archive-create
and extraction owner lifecycles. It is not the product's default graph and
does not link the mature application or retained third-party archive codecs.

The opt-in `create_fill` path reads the exact ordered source manifest through
held, identity-bound backend receipts. It admits the existing ordinary v1
Raw/Fill wire identifiers only, performs a cold complete restore and separate
member restores against the held source bytes, then stages and publishes
without replacement. The unchanged Raw wrapper remains independently linked.

The opt-in `extract_fill` path admits the existing bounded ordinary v1/v3
Raw/Fill subset. Its private roster distinguishes stored and logical offsets,
checks component alias admission separately from logical format parsing, and
requires the independent expected member list before restoring all CRCs and
logical bytes. No intermediate Raw archive is reconstructed. The unchanged
Raw wrapper does not admit Fill input.

Both controllers share the original private, closed compile-time lifecycle,
not runtime callback substitution. Backend identity, cancellation, retained
unknown owners, no-replace publication, and rollback contracts are unchanged.
The alternate codec stop is stable and disjoint from caller/source/state
spans. Backend stop requests govern the owner-sensitive phases.

## Exact isolated graph

This Linux x64 development graph requires an independently admitted external
build root, exact source custody, Ninja and GNU C++ 14.2.0 toolchain. Enable
`FLITZ_ENABLE_CLEAN_ARCHIVE_TRANSACTIONS_DEV` explicitly. The optional
`FLITZ_CLEAN_ARCHIVE_TRANSACTION_SANITIZERS` profile is separate from the
normal strict correctness profile. Named paths and exact source hashes do
not independently qualify toolchain binaries or physical root ownership.

The six static libraries and four correctness executables are closed over
the pinned original source roles. The old independent Raw creation and
extraction contracts remain in the graph, as do the typed decoded-roster
contract and the combined transaction contract. No native OS implementation,
installer, supplier package, legacy loader, external project or new wire
method is included. No root product CMake target changes its default linkage.

## Bounds and evidence

At most 64 members, 64 KiB per member and 1 MiB logical data are admitted.
The alternate named dynamic create-body peak is 4,316,204 bytes during
packing, and 3,248,840 bytes during retained verification. The direct
extraction body allowance is 1,067,364 bytes, excluding the caller archive.
These are named allocations, not RSS, allocator overhead, stack or backend
arena limits.

The authored fixtures include independent ordinary mixed archives, all-Raw
compatibility, exact empty and constant members, wrong roster, corrupt body,
mixed-case directory aliases, stop controls, foreign final names and
unknown owner retention. They are in-memory development tests, not a proof
of physical crash durability, native Windows custody, all archive variants,
authentication, commercial redistribution rights or Store readiness.

Actual compiler, sanitizer, CMake configuration, native integration and
performance receipts are separate from membership in this source graph.
