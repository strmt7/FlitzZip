# Beta Readiness

The configured candidate is FlitzZip 0.8.0 for Windows 11 x64, built with HIP.
A candidate build and its validation are separate from permission to publish.

Evaluate the concrete candidate against the
[release criteria](release.md#acceptance-criteria) and the
[implementation plan](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md#release-blockers). Readiness
requires current evidence for every applicable gate and review of residual risk.
Permission to publish remains a separate maintainer decision.

**The accumulated development changes are not yet a release-qualified candidate.**
The [current assessment and next round](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md#next-coherent-round)
identify the unmet source, product, distribution, lifecycle and hosted acceptance
milestones. Earlier successful builds and workflow runs do not qualify later edits.

## Product Evidence

The `9993dbb` CPU package passed 1,545 native tests, all 36 format routes,
portable and installed restore, MSI repair and uninstall, and the FLZIP
and CAB desktop restore workflows. The receipt is bound to that revision.
[Windows package job](https://github.com/strmt7/FlitzZip/actions/runs/47391988153/job/145247491178) · [CPU performance evidence](development/competitive-performance.md)

The retained native qualification covers the main test registry, seven CTest suites,
required-HIP and CPU readers across all seven block settings, binary benchmark
input and the frontend's Neutron capability/settings gates. Local reuse requires
the successful native receipt to match current inputs, configuration and outputs.
Hosted compilation covers the six release HIP targets; it does not prove runtime
behavior on every AMD device.

The PPMd decoder and its input callback share one allocator-owned lifetime.
Decoder readback, allocation-failure and cleanup tests exercise that boundary;
an independent ownership check rejects the preceding implementation. Sanitizer
qualification includes valid-access and deliberate-overflow instrumentation
controls. These checks establish their recorded scope, not universal memory safety.

Kernel registration lives in a separately admitted first-party DLL. Native
startup requires no accelerator registration before capability detection.
Missing and altered kernel payloads have independent integrity tests: CPU
operations remain usable, while required-HIP Neutron rejects the failed module.
Compatibility and kernel DLL hashes are produced from linked bytes and checked
in staged and installed packages, independently from GPU presence.
Capability admission checks the selected GPU against the exact compiled targets
before loading the kernel module, then resolves every registered device kernel
through HIP before advertising support or allocating codec buffers. A valid
driver and intact DLL alone do not establish support for this build's kernels.

Neutron is GPU-only and separate from efforts 1–9. The
[benchmark index](benchmarks/README.md) and [public-corpus protocol](neutron-public-corpus-benchmark.md)
retain full-file sizes, actual HIP work, byte-exact readback and measurement limits.
Broad size superiority and comparative GPU speed remain research targets.

The development crawler's [dependency remediation](security-reviews/dependency-risk-acceptance.md)
uses the official stable NLTK wheel and patched aiohttp and Pillow releases.
The current graph has Windows installed-consumer and real browser-extraction
qualification. Earlier Windows, macOS and Linux installation results cover their
own preceding dependency bytes; the newer graph's Linux and macOS resolution
checks do not establish fresh runtime acceptance. Exact dependency alerts and
workflow results must be checked on the candidate's pushed revision.

## Outstanding Acceptance Limits

- The previously reported system freeze has no confirmed cause. The original
  watchdog dumps are unavailable, and retained event logs no longer cover the
  incident. Later successful GPU tests cannot establish that it is resolved.
- Concurrent dictionary encoding previously produced a byte-corruption failure.
  Focused required-HIP checks, including equal and distinct inputs with staggered
  and synchronized starts, did not reproduce it. The maintainer has instructed
  closure as nonblocking when no reproducible defect is found. This is an accepted
  unresolved incident, not an established driver diagnosis or production repair.
  The original evidence and independent regressions remain retained; a new mismatch
  reopens the affected release gate. Current candidate qualification is still required.
- Current source-analysis reports also require review even when GitHub retains
  an earlier dismissed state. The audit checks those current instances and does
  not equate a dismissal or an empty open-alert list with a production repair.
  The maintainer authorizes only [individually proven false positives](security-reviews/current-source-findings.md)
  through the exact-source contract; unmatched findings remain blocking.
- Exact candidate ZIP/MSI, checksums and installer install/repair/uninstall
  qualification must pass on the candidate's pushed SHA before release approval.
- The [coverage acceptance policy](code-coverage.md#release-acceptance) requires
  effective tests for critical and changed behavior, valid measurements and
  review of residual gaps. Hosted CPU, local GUI/HIP host, tooling and device
  reports have distinct scopes. Unmeasured hardware, compiler mappings and
  remaining lower-priority test work stay explicit; universal 100% line coverage
  is not a release gate. An identified defect or missing critical behavior test
  remains blocking regardless of the measured percentage.
- The complete version-eleven Govdocs1 size/readback study is retained, but
  controlled paired timings remain outside the completed evidence.

Live OpenVAS qualification applies to a separately operated network service with
an authorized target and configured scanner. FlitzZip is a desktop application
and has no declared network-service release target. That optional infrastructure
integration is not a desktop release blocker; its offline integration contracts
and all product source, dependency and package security gates remain required.
A missing broker is never reported as a successful live network scan.

## Candidate Qualification

The maintainer accepts the exact CodeReview and CII Best Practices observations
in the [governance baseline](https://github.com/strmt7/FlitzZip/blob/main/.github/scanner-governance-baseline.json) as a
pass. They remain visible in audit output and do not block release readiness.
All other source, dependency and qualification requirements remain in force.

The manual [release workflow](release.md) defaults to `publish_release=false`.
It builds and tests HIP binaries, scans source, qualifies portable/MSI payloads,
and retains checksummed artifacts without creating a tag or release. Publication
uses a separate explicitly enabled job with write permission and validates the
same artifact checksums again.

This page records acceptance boundaries, not a declaration that all gates passed.
Exact runs and final status are retained in the local handoff and GitHub checks.
Completed chronological reports remain in Git history and local review artifacts.
