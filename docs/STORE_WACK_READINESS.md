# Store WACK and clean-image readiness

This source-only preflight complements, but does not replace, the existing
ordinary Store source checks. It is not a packaging, installation, trust,
certification, account, purchase or submission procedure.

## Separate acceptance observations

| Observation | Evidence needed |
| --- | --- |
| Local WACK stock point | Fixed SDK layout roles, bounded held-byte repeats, architecture metadata and exact current custody. Presence is not first-party title, a valid signature or a runnable tool closure. |
| Local session point | Process session and interactive/admin-role observations are not proof of an active WTS user, effective elevation, UAC posture or display. Absent tools and a non-admin role are explicit holds. |
| Clean-image dependency closure | A separately authorized disposable Windows environment with the exact selected package, required dependencies, eligible active session, successful installation, launch and runtime checks. A fresh user account on a developer machine does not establish a clean machine. |
| WACK package report | Separately authorized exact package and qualified stock tool in an eligible active session; retain the individual test run/skip reasons and the resulting report. A launch or a local stock point alone cannot establish certification. |

## Source boundary

`tools/ci/flitz_store_wack_metadata.ps1` is an explicit, fixed, read-only x64
metadata-only observer. Without the explicit metadata-only request it must not
probe the host. The separately pure Python preflight validates a closed bounded
receipt shape; it does not authenticate a producer or grant execution authority.
No automatic WACK invocation, SDK acquisition, package deployment, signature or
trust change, security-policy modification or Store submission is enrolled here.
Missing or otherwise unassessed evidence stays unassessed.

The clean-image and WACK acceptance observations remain distinct. See Microsoft's
[clean-device guidance](https://learn.microsoft.com/en-us/windows/apps/develop/test-before-you-ship#1-run-the-app-on-a-clean-device)
and [Windows App Certification Kit tests](https://learn.microsoft.com/en-us/windows/uwp/debug-test-perf/windows-app-certification-kit-tests).
The current source preflight and its synthetic controls remain separate from any
future exact package test.

## Test-only package identity versus Store distribution

Windows 11 supports a special unsigned MSIX test route. Microsoft's
[unsigned-package guidance](https://learn.microsoft.com/en-us/windows/msix/package/unsigned-package)
was updated April 15, 2026. Its unsigned identity is distinct from a signed
identity and requires the designated publisher OID. An unsigned package
containing executable content requires administrator installation for all users;
the non-admin option is limited to packages without executable content. This
is a development-only test route, not a way to distribute Flitz applications
or establish their retail identity, signing, WACK, Smart App Control or Store
acceptance. No unsigned or signed test installation, OID-bearing manifest,
security setting, trust change or package is authorized by this source note.

The intended distribution remains the Microsoft Store MSIX route. Microsoft's
[current Store preparation guidance](https://learn.microsoft.com/en-us/windows/apps/publish/get-started)
describes Microsoft-provided MSIX hosting and signing. That program does not
establish a free signature for detached EXE/MSI installers or third-party
kernel drivers, commercial rights to their contents, or approval of a
particular application. Independently installed installer/driver signing and
any paid service remain excluded unless the owner later expressly changes that
requirement. Store commerce and signing are separate from exact product
authoring, dependency custody, rights, supported API, clean-device and WACK
evidence. The owner's separate approval remains mandatory for any eventual
test deployment, account action, submission or release.

## Current certification distinction (2026-12-29 UTC)

Microsoft's [current MSIX packaging guidance](https://learn.microsoft.com/en-us/windows/msix/package/packaging-uwp-apps#validate-your-app-package-locally)
identifies WACK as deprecated, still usable for optional local preliminary
checks. Official app certification is performed through Partner Center after
submission. The [local WACK instructions](https://learn.microsoft.com/en-us/windows/uwp/debug-test-perf/windows-app-certification-kit)
remain useful for controlled engineering validation; retain the kit and the
separate clean-device checks, without calling a local pass Store approval.
The packaging guidance also records that Visual Studio 2026 no longer offers
the earlier automatic Store submission feature. No local or remote package
test, submission, account action, driver installation or security change is
authorized by this update.
