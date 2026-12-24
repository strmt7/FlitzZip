# Classic WIM structural reference

Research-only, independent of the existing WIM runtime and release targets. These standalone C++20 fixtures preserve distinct bounded stages: classic resource-directory ingress, legacy SHA-1 payload consistency, and strict raw metadata inventory. The currently shipped WIM implementation is unchanged.

The exact source bodies were exercised as isolated native-independent GCC 14 test programs with strict warnings and separately with address/undefined-behavior sanitizers (leak detection excluded). They use the existing pinned repository fixture `tests/fixtures/wim/basic.wim` and authored controls. This does not claim Windows interoperability, physical storage behavior, a production decompressor, cryptographic authentication, metadata restoration, full WIM compatibility or commercial distribution clearance.

Each fixture translation unit has its own `main`; compile it separately with C++20 and the adjacent headers, write the executable only into an owned out-of-tree test directory, and pass the pinned basic.wim path as its sole argument. The expected standalone markers are:

- Classic ingress: three real raw resources, two modeled chunk geometries, boot alias and 46 refusal controls.
- Legacy SHA-1: 28 digest vectors, three same-view raw resources and six refusal controls.
- Raw metadata: three real extractable entries, independently authored distinct-name/shared-content/empty-list controls and 46 refusals.

The initial raw inventory intentionally holds compressed resources, broad Unicode/security descriptors, alternate streams, reparse points, hardlinks, multiple images and unsupported profiles. The legacy hash is used only to compare bytes with the old container digest, not for new authentication. Preserve the existing reader and compatibility tests until a replacement is independently qualified.

No external source, runtime, installer, model, corpus or new dependency is required to exercise these structural fixtures. Technical format sources are documented in the headers. First-published owner-owned original expression is scoped only by the separate notice in [LICENSING.md](../../../LICENSING.md). Existing repository/application licenses, independent grants, production methods and release policy are unchanged.
