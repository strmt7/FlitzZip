# FlitzZip Implementation Plan

## Current Milestone

Qualify a Windows 11 x64, HIP-enabled beta candidate, present its exact artifacts
and limitations for maintainer review, then wait for permission to publish.
Do not create a release or tag during development. The
[release criteria](docs/release.md#acceptance-criteria) and
[coverage acceptance policy](docs/code-coverage.md#release-acceptance) govern
acceptance; this plan does not replace or relax them.

During the temporary GPU host outage, continue CPU and archive correctness,
desktop verification, tooling and distribution work as available hosts permit.
The maintainer owns GPU implementation and real-device validation. Development
checkpoints can proceed before hardware qualification is complete.

Read [agent instructions](AGENTS.md) before execution. Keep one current ignored
continuation note with source identities, evidence paths and the next action.
Completed chronological reports belong in local artifacts and Git history.

## Current Assessment

**The repository is not yet release-qualified.** Component repairs and successful
published checks do not establish acceptance of accumulated unpublished changes
or of a final distribution.

The published development baseline is
[`11396b5123505a4a1959173e1db2d0858c10dd6d`](https://github.com/strmt7/FlitzZip/commit/11396b5123505a4a1959173e1db2d0858c10dd6d).
Eight of its nine push workflows succeeded, including Windows CI. Four valid
path cases failed in the executable-receipt tests. The receipt repair distinguishes
the selected checkout's spelling from links beneath it. The regression includes
both absolute spellings, relative requests and rejection of an artifact link.
Current Windows qualification remains pending. [Component-contracts run](https://github.com/strmt7/FlitzZip/actions/runs/43637762712)

| Area | Established evidence | Remaining acceptance limit |
| --- | --- | --- |
| Archive operations | Scoped independent readback, malformed-input, publication, Unicode, cancellation and recovery regressions | Review the accumulated patch and qualify current format consumers |
| Cancellation and completion | Registry [boundary inventory](docs/compatibility-stream-contracts.md#extraction-boundary-inventory), adapter-specific recovery and scoped Release correctness | Run current Windows consumers and qualify final packages |
| Test execution identity | Executable-bound HIP receipts, full/component driver acceptance and real-file PowerShell controls reject stale, missing, mismatched and unqualified executables | Preserve source/tool/output binding; historical results retain their original narrower artifact scope |
| HIP | Real-device correctness, cancellation, allocation/copy/dispatch cleanup and recovery controls for recorded inputs | Qualify affected current paths; compilation for six targets is not execution on every GPU |
| Coverage | Scoped CPU, HIP host, GUI, tooling and shared-header evidence | Review changed zero-hit behavior and unmeasured sources using matching identities; no whole-repository coverage claim |
| Distribution | Earlier ZIP/MSI parity and portable readback passed | Current production edits make those artifacts historical; rebuild once source settles |
| Installer | Authoring, version, location and recovery contracts have executable controls | Actual current install, repair, skipped-version upgrade, rollback and uninstall need a disposable Windows host |
| User experience | Earlier frontend Neutron admission/readback and reviewed captures passed | Final candidate journeys and affected pages require matching evidence |
| Analysis | Required gates and accepted governance observations remain defined | Security work is separately owned and deferred; retained publication admission is unresolved |
| Neutron | GPU-only behavior separate from efforts 1–9; private compact entropy components have independent controls | Public kind-14/version-12 emission remains inactive; integration and representative adoption evidence incomplete |
| Efficiency | Scoped ownership, bounded streaming and deterministic work-count improvements | No new comparative speed or broad compression superiority established |

The [compatibility contracts](docs/compatibility-stream-contracts.md) describe
qualified preparation, bounded payload, original-observer and publication
mechanisms across the repaired adapters. RPM now samples metadata, staging and
decoding while retaining decoder finish checks and CPIO publication. TAR/CPIO
emit the missing final entry notification. Current direct tests cover all five
RPM payload routes and the coupled TAR filters, CPIO, DEB, error and encoding
consumers. Historical runs remain bound to their own source and assertion scope.

The preceding native qualification passed 1,367 correctness cases and eight
selected CTest suites, explicitly deferring ten measurement cases and measured
corpus integration. Executable admission passed 54 provenance/receipt regressions
and focused live component/CTest checks. The subsequent transfer-stream repair
passed its complete 67-case affected cohort, including independent frames,
physical-byte counters, cancellation, cleanup and retry. Earlier broader results
retain their own source identities; later changes require their actual consumers.
These are scoped engineering results, not final candidate acceptance.

Retain distinct historical uncertainties: the original system freeze has no
confirmed cause; the unreproduced concurrent dictionary-corruption investigation
was closed as nonblocking by the maintainer with regressions retained. A new byte
mismatch or hang reopens the affected gate. Later success and a suspected driver
cause are not a diagnosis. An earlier PowerShell 5 analyzer crash also remains
unexplained despite passing isolated and PowerShell 7 controls.

## Release Blockers

Distance to release is measured by these unmet evidence milestones, not an
invented percentage, calendar estimate or universal absence-of-bugs claim.

1. **Review and freeze accumulated changes.** Complete Q01/U01, resolve demonstrated
   defects and classify remaining critical behavior gaps. Select commands for the
   complete intended range, including untracked files. Local evidence must match
   its actual source, tools and outputs.
2. **Complete current product qualification.** Run applicable correctness registry,
   CTest suites, independent interoperability and format matrix, real-HIP consumers,
   affected GUI journeys and required coverage review. Earlier full runs and current
   component runs qualify their own scopes only. Benchmark- or scanner-coupled
   commands remain deferred under current restrictions.
3. **Qualify exact distribution and lifecycle.** Build portable ZIP and MSI from one
   source, compare every declared payload and verify checksums, runtime admission,
   notices and corresponding source. Exercise installation, repair, supported
   direct/skipped-version upgrades, rollback, downgrade rejection and uninstall on
   a disposable Windows host. Do not install fixtures on the developer machine.
4. **Complete final admission and hosted acceptance.** Publish verified development
   increments through the authenticated official GitHub connector on `main` and
   verify contributor attribution and applicable hosted checks. Development
   publication is separate from release qualification. The candidate still needs
   separately owned security acceptance and the required exact-SHA post-push audit.
   Older green workflows do not satisfy this milestone.
5. **Present a qualified candidate for approval.** Supply artifact identities, source
   offering, supported scope, test/coverage limitations and residual risks. Request
   release green light only after all applicable criteria pass. Candidate
   qualification is not release-publication permission.

Full security scans, finding remediation, disposition renewal, Dependabot and
fuzzing remain separately owned. Retain the scoped publication preflight with
pinned tools and supported process-tree limits. A retained publication failure
was `Affected review has stale source or scanner context: 10227`. Its separate
owner must resolve it through existing policy for final candidate acceptance.
Record deferred checks separately from passing results.

Benchmarks, corpus/size campaigns and performance-timing calculations remain held.
Ordinary fixed correctness fixtures and product diagnostics may continue. A
required but prohibited check stays deferred, never passed. Preserve default
measurement consumers and required final gates. The two accepted CodeReview and
CII Best Practices observations remain a pass under the existing
[governance baseline](.github/scanner-governance-baseline.json).

## Execution Order

Publish coherent verified engineering increments during these stages; do not
withhold all development publication until release qualification is complete.
Use the maintainer-authorized scope, retain explicit deferrals and preserve the
standing safeguards. Final candidate acceptance covers the resulting exact SHA.

| Stage | Work | Exit evidence |
| --- | --- | --- |
| 1 | Finish coherent repairs and inspect siblings | Original failure, independent regression sensitivity, successful direct consumers and reviewed source diff |
| 2 | Q01/U01: accumulated behavior, coverage and documentation review | Critical inventory reconciled; defects repaired; remaining gaps and affected journeys explicit |
| 3 | Freeze inputs and prepare current engineering packages | Source/tool/output identities, exact ZIP/MSI parity and portable runtime/readback |
| 4 | Disposable-host lifecycle and separately owned admission | Actual lifecycle logs and required owner acceptance; no prohibited check relabelled |
| 5 | Publish admitted source and qualify final SHA | Natural contributor identity, required successful hosted checks and final audit |
| 6 | Assemble final candidate and ask for green light | Every applicable criterion satisfied; concrete artifacts and limitations ready for inspection |

Order dependencies by actual consumers. A source change invalidates affected
binary evidence; documentation-only edits do not automatically invalidate unchanged
codec execution. Final artifacts still need current docs and corresponding source.
Do not rebuild, recollect coverage or rerun unchanged suites merely because a
new development turn began.

Use the existing [verification planner](docs/targeted-verification.md), inspect
command roles and run admitted consumers through canonical bounded executors.
Offline contracts must not silently rebuild native targets. Default broad
commands can include measurements or scanners: inspect them before execution.
Retain explicit omissions instead of creating a parallel passing framework.

## Product priorities from the repository review

A Windows user should be able to make a second backup, open it from Explorer,
see what a restore would change and recover the files when the original GPU
is unavailable. Those operations cross the shell, desktop queue, CLI, archive
engine and installed package. Qualify the complete journey at the published
entry points before enlarging the format or codec portfolio.

Explorer already handles common archive formats. 7-Zip offers file management,
shell integration and a command line. Restic documents destination dry runs and
reading back repository data. For FlitzZip, the claim worth testing is whether
its native and compatibility workflows consistently preserve the previous
archive, explain their checks, and restore the selected data on supported Windows.
[File Explorer](https://support.microsoft.com/en-us/windows/zip-and-unzip-files-8d28fa72-f2f9-712f-67df-f80cf89fd4e5) · [7-Zip](https://www.7-zip.org/) · [Restic restore](https://restic.readthedocs.io/en/stable/050_restore.html#dry-runs) · [Restic verification](https://restic.readthedocs.io/en/stable/045_working_with_repos.html)

| Priority | User journey and implementation boundary | Evidence needed before candidate sign-off |
| --- | --- | --- |
| 1 | Run a backup twice to the same location. All directory writers use the creation manifest to exclude the previous output and its aliases. All writable formats support readback before replacement. | Compare member names, contents, input totals and the previous destination after interruption. Exercise repeated runs with a sibling file of the same name, an explicitly selected destination and an existing hard link. |
| 2 | Open archives or folders from Explorer and continue from the desktop queue. Inspect the declared contents and see the conflicts in a chosen restore folder. | Check native launch arguments, Unicode, multiple paths and duplicate selection. Use the shared inventory for browsing and destination preview. Cover keyboard navigation, empty folders, an unrelated file and an actual conflict on Windows. |
| 3 | Recover native data on another supported Windows machine using the CPU. Preserve progress and cancellation through metadata, writing, verification and restore. | Exercise the public CPU commands with a fixture written independently and a mixed-method archive. Compare source and restored bytes. Separately verify the supported Windows package on a host without an available GPU. |
| 4 | Automate choosing a format and checking an archive. The registry, detector, inspector, verifier and command help describe different stages. | Compare catalog and detection JSON, retain literal filename handling and verify the advertised operations with external format readers. Metadata-only inspection must report that payloads remain unchecked. |
| 5 | Install exactly the build that was tested. Preserve display-version spelling from configuration through the executable and package name. | Compare Python, CMake and PowerShell on prerelease identifiers and MSI's numeric bounds. Run the exact portable ZIP, MSI repair and upgrade on a disposable Windows machine. |
| 6 | Establish workload-specific native compression benefits. | After the maintainer's device work, record end-to-end size, latency, throughput and memory on comparable supported configurations. Publish the corpus, settings, hardware and observed trade-offs with any performance claim. |

The [archive workflow roadmap](docs/development/archive-workflow-roadmap.md)
contains the implementation sequence and format-specific controls. The
[release criteria](docs/release.md#acceptance-criteria) govern distribution.

## Next Coherent Round

The [archive workflow roadmap](docs/development/archive-workflow-roadmap.md)
ranks product work from public tool research and defines the verification for
each delivery. Its read-only inventory and destination planning work share the
existing archive admission and release gates below. Versioned inspection reports,
expected source SHA-256 for extraction, and explicit overwrite previews have
portable correctness evidence and Windows CLI scenarios. Exercise the native
CPU paths through the current Windows component build before depending on these
reports from desktop integrations or release tooling. Versioned verification
reports record completion of the format reader and the requested source checks
for automation consumers.

The next round follows the remaining critical path rather than restarting every
previous investigation. These are evidence milestones, not a release date or an
estimate of implementation completeness.

| Priority | Batch and dependency | Concrete completion condition |
| --- | --- | --- |
| 1 | Reconcile Q01/C02 against the format registry and accumulated patch | One inventory connects each affected operation's preparation, payload, finish, notification and publication boundaries to current regressions or an explicit gap; demonstrated defects receive grouped root-cause repairs |
| 2 | Qualify critical behavior and coverage using that inventory | Reuse the matching native/CTest results; complete remaining independent format consumers, real HIP and affected GUI journeys; investigate changed critical zero-hit behavior |
| 3 | Freeze one candidate and qualify its distribution | ZIP/MSI payload parity, checksums, runtime admission, notices and corresponding source match; a disposable Windows host passes install, repair, supported direct/skipped-version upgrade, rollback, downgrade rejection and uninstall |
| 4 | Complete separately owned final admission and hosted acceptance | Development increments are published on main with natural attribution; final candidate admission, required exact-SHA hosted checks and audit pass |
| 5 | Present the candidate for maintainer inspection | Artifact/source identities, supported scope, remaining limitations and every acceptance result are reconciled; ask for green light without creating a release or tag |

For native CPU checks, use the existing `-CpuOnlyValidation` Release build
and receipt-bound component driver. Include the format matrix with exact
FLZIP, ZIP and TAR.GZ restoration, expected-digest failures, and output
preservation. Continue compatibility and desktop work on that evidence while
the maintainer qualifies the required-HIP build and actual device.
[CPU component verification](docs/targeted-verification.md#native-component-selection)

N01's private extension work can proceed only after its prerequisites are met;
public kind-14/version-12 emission stays inactive. N02's representative size and
speed adoption evidence remains prohibited in the present round. Do not substitute
fixed correctness fixtures for that study, count it as complete, or make an
unmeasured compression claim. Active release behavior must qualify independently
of unfinished research.

The detailed implementation and acceptance criteria live together in the [work package guide](docs/development/work-package-criteria.md). Read each affected package before implementation.

## Q01 And U01 — Candidate Review And User Experience

Review changed archive, desktop, runtime and installation workflows. [Criteria](docs/development/work-package-criteria.md#q01-and-u01--candidate-review-and-user-experience)

## C01 — Complete-Size Effort Contracts

Compare complete archive sizes across numeric efforts. [Criteria](docs/development/work-package-criteria.md#c01--complete-size-effort-contracts)

## C02 — CPU Codec And Streaming Efficiency

Check CPU method selection, codec work and streaming archive operations. [Criteria](docs/development/work-package-criteria.md#c02--cpu-codec-and-streaming-efficiency)

## Approved Entropy Extension

The pending native entropy extension has separate correctness and adoption criteria. [Criteria](docs/development/work-package-criteria.md#approved-entropy-extension)

### N01 — Integrated Correctness Before Adoption

Require integrated correctness before adopting the proposed format extension. [Criteria](docs/development/work-package-criteria.md#n01--integrated-correctness-before-adoption)

### N02 — Representative Effectiveness And Research

Evaluate representative workloads before making size or speed claims. [Criteria](docs/development/work-package-criteria.md#n02--representative-effectiveness-and-research)

## B00, B01, B02 And B03 — Build And Observation Contracts

Qualify build behavior, observation modes and executable identity. [Criteria](docs/development/work-package-criteria.md#b00-b01-b02-and-b03--build-and-observation-contracts)

## D01, R01 And T01 — Dependencies, Analysis And Portable Tools

Maintain dependency, analysis and developer-tool contracts. [Criteria](docs/development/work-package-criteria.md#d01-r01-and-t01--dependencies-analysis-and-portable-tools)

## Batch Decisions And Resumption

Every coherent pass ends with one decision: retain a demonstrated repair or
improvement with matching evidence; reject a hypothesis with evidence; or name
its unmet prerequisite. Reopen only when source, consumer or external evidence
changes. Research resolves named decisions; avoid speculative rewrite loops and
repeated unchanged checks.

N01/N02 and remaining C01/C02 work retain their scope. Inactive research does not
make an existing representation defective, and release approval does not complete
the broader optimization goal. A demonstrated defect interrupts the affected
path; speculative opportunities do not reopen unrelated accepted contracts
indefinitely. Reconcile this plan with actual candidate evidence and every
applicable release criterion before final review.
