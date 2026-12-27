# Original-classic Store candidate, private engineering profile

The original Store candidate baseline still disables WIM, ESD and SWM. This
separate build profile is an explicit opt-in route to qualify the existing,
independently authored classic WIM reader without the historical wimlib
runtime. It is not a default, installer, retail or format-parity claim.

## Build boundary

Use a fresh Windows x64 MSVC build directory. Configure all of these
settings explicitly:

- `FLITZZIP_BUILD_ORIGINAL_STORE_CANDIDATE=ON`
- `FLITZZIP_BUILD_ORIGINAL_STORE_CLASSIC_CANDIDATE=ON`
- `FLITZZIP_BUILD_CLASSIC_WIM_CANDIDATE=ON`
- `FLITZZIP_BUILD_LEGACY_WIMLIB_ENGINEERING=OFF`
- `FLITZZIP_ENABLE_HIP=OFF`
- `FLITZZIP_BUILD_GUI=ON`
- `FLITZZIP_BUILD_TESTS=ON`
- `FLITZZIP_BUILD_CPU_RESEARCH=OFF`
- `FLITZZIP_BUILD_FUZZERS=OFF`
- No HIP coverage manifest.

The graph identity is `original-store-classic-candidate`, distinct from the
existing original Store baseline and original-only engineering graph. The
ordinary GUI, CLI and core operations use the existing bounded
`wim_adapter.cpp` source in its legacy-disabled classic configuration.
The private candidate retains the same original Store notice catalog.
The CMake branches for wimlib header directories, package extraction,
runtime copying, runtime identity and install remain legacy-only. No
historical source, runtime or license text is deleted from the repository.
The candidate and classic install guards remain unconditional for this
profile, so it cannot produce an installable release through CMake.

This source graph excludes the historical wimlib runtime dependency by
design. A new exact native configuration, build, test and binary dependency
observation is required to verify that exclusion in the resulting binaries.
It still uses existing Windows APIs, including the inbox Cabinet XPRESS
route. No Microsoft SDK or runtime redistribution entitlement is inferred.

## Bounded feature truth

The ordinary candidate routes admit only a standalone path ending in
`.wim` (ASCII case-insensitive). File content, resource geometry and
identity are independently checked by the existing classic reader.
Inspection, verification and extraction use the bounded streamed Unicode
profile, with the existing 32 MiB source cap, checked classic raw, LZX and
XPRESS chunk geometry and ordinary output rules. WIM creation and individual
member extraction are not supported. The ordinary route does not promise
arbitrary multi-image restoration, solid ESD, split SWM, integrity tables,
security descriptor application, owner/SID/ACL restoration, link streams,
or full vendor-compatible WIM behavior. Existing separate verification-only
research profiles remain distinct. A refusal does not authorize an output
or a fallback to wimlib.

ESD and SWM names and other aliases of the WIM signature are rejected by this
candidate before its WIM operation, callback or output route. Magic-only
aliases also expose no extraction or creation capability in path-specific
format metadata. Renaming a file
to `.wim` does not bypass the strict classic content admission.

The selected standalone target is
`flitzzip_wim_store_classic_candidate_tests`. It reuses the existing five
first-party synthetic classic archives and their direct, generic and
explicit inspection, verification and restoration controls. Four existing
input-boundary refusals and three unavailable legacy calls remain in the
suite. The new profile additionally exercises an uppercase WIM suffix and
four synthetic unsupported aliases through seven routes each, with unchanged
source and existing destination sentinel, zero operation callbacks and
legacy module absence. These are prospective controls until an exact native
run succeeds; they are not actual stock ESD or SWM fixtures.

The current disabled Store baseline payload plan is unchanged; this profile
does not use it to imply a package, feature parity, certification, signing
or distribution rights. Existing historical AGPL and third-party rights,
notice and source-offer obligations remain applicable to their respective
source and artifact scope. Commercial title, patent scope and retail
eligibility remain separate unresolved checks. No Store submission is
authorized by this profile.
