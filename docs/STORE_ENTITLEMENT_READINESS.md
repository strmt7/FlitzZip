# Microsoft Store entitlement readiness

This is a shared engineering acceptance plan for FlitzZip, FlitzFS and FlitzRAM. It is not a Store listing, customer licence, release authorization, live product catalog or evidence that the Store has approved any application. A pure test, packaging check and Store-issued licence are three different things.

The intended distribution is a meaningful free app with optional premium functionality. A durable, non-expiring in-app add-on is the current **proposal**, not an activated product or a decision about price. The owner has reserved customer licence terms, product choice, catalogue creation, submission, publication and spending decisions. No third-party payment service, licensing server, account token or product identifier is created by this plan.

## Stage A — pre-publication engineering (currently permitted scope)

- Keep the ordinary free and premium-new-work decisions in the same shared policy and gate across the three products. A deterministic fixture provider can exercise successful and failed observations, wrong/duplicate/stale/foreign identifiers, invalidation, asynchronous cancellation and provider retirement without contacting Microsoft.
- Read/decode, verification, export and recovery of existing user data must remain available, including data created by a premium operation. Cancellation, safe drain, finish, abort, release, hydration needed for recovery and safe unmount must not require a live add-on check. Technology and resource admission remain separate. An unqualified feature is not unlocked by any entitlement.
- On a failed, unknown or stale licence observation, deny only the start of new premium work. Do not delete, re-encrypt, truncate, strand or prevent the safe retirement of existing data or work. Refresh on a relevant provider event before admitting further premium work; do not treat a stale request or purchase callback as an entitlement.
- Qualify the exact Windows SDK/C++/WinRT compilation and linkage, actual packaged executable ABI, package identity and ordinary medium-integrity UI/session behavior independently. The single-user UI owns the StoreContext and its window; bind the modal owner through the documented Win32 interop, keep provider and completion ownership finite, and handle cancellation and late callbacks safely. Packaging and local app tests are not a live Store licence.
- Test accessibility, keyboard/Narrator navigation, clear locked-feature messaging, ordinary free operation, error handling, recovery and uninstall behavior on synthetic data. Keep proprietary or third-party evidence and customer data out of public test logs.
- Do not use the legacy simulator as a purported substitute for Windows.Services.Store. A local fixture or unsigned/sideloaded package may test application logic, but cannot demonstrate Store-issued ownership or successful redemption. Test-only providers must be excluded from a future shipping executable.

**Stage-A evidence:** exact source/target/dependency graph, compile/link and controlled fixture receipts, package readback, policy test relation and local safety results for the evaluated build. Mark live Store identity, catalogue, licensing, purchase and redemption as unassessed. Mark each unperformed engineering check separately; successful fixture tests do not imply the package or API implementation was tested.

## Identifier and authority boundary

The following values are not interchangeable:

| Field | Origin and meaning | Required use |
| --- | --- | --- |
| App package identity and actual package family | Windows deployment identity for the owner-associated app | Verify the actual current package/session before accepting a Store observation. |
| App product Store ID | Microsoft-assigned catalogue product identifier | Bind the correct Store app. It is not a package family, custom offer token or SKU. |
| Durable add-on product Store ID | Microsoft-assigned catalogue identifier of the add-on | Use for the documented product lookup or product purchase request. Do not derive it from a guessed custom ID. |
| SKU Store ID | Microsoft-assigned SKU identifier, whose documented form includes a product identifier and a SKU component | Match the exact catalogue SKU and the key/schema of the current durable licence map; the StoreLicense SKU must also match. |
| Availability Store ID | Microsoft-assigned pricing/availability identifier for a particular SKU | Use only where the relevant SDK operation requires it; it does not prove a licence. |
| InAppOfferToken | Owner-chosen add-on product ID supplied in Partner Center and exposed by the SDK | May corroborate the separately approved offer mapping; it is not the Microsoft-assigned product or SKU ID, a redemption code or proof of ownership. |

Treat actual identifiers as exact bounded values from a future owner-approved catalogue binding. Fixtures deliberately use noncatalogue values; no guessed, borrowed or fabricated Microsoft identity is accepted as real. Do not hard-code an actual ID until the associated app, product, SKU, package and user scope have been verified. A string's matching shape alone does not establish authority.

A successful StoreContext.GetAppLicenseAsync result is the platform-provided app licence observation. Its StoreAppLicense.AddOnLicenses map contains the current durable licences and is keyed by add-on SKU Store ID, not by the product ID or the offer token. Match the exact separately approved SKU key and licence record, plus the active app licence and current product scope. Do not treat StoreLicense.IsActive alone as evidence; Microsoft documents that particular property as reserved and always true. A missing, conflicting or unknown map entry is not an entitlement.

When the device is offline, this API can return the licence cached by Windows. The application must not invent its own portable entitlement file or extend an expired/unknown observation. Re-observe the platform cache for the actual user and identity, invalidate on the documented licence-change event, and keep recovery available even if the Store has no current licence. Never log the user account, opaque licence payload, promotion token or personal data. A successful purchase request, redemption interaction or UI callback is not the licence: query the current authority again.

## Stage B — owner-controlled Store identity and no-charge entitlement test (not authorized now)

Microsoft documents a real Store licensing prerequisite for Windows.Services.Store: the associated app must have been published and installed and launched from the Store on the development device at least once. After initial licence provisioning, the owner can iterate associated local code without publishing every development build. An undiscoverable or restricted listing, package flight or test audience still involves owner-controlled Partner Center submission and publishing activities. Local installation from anywhere is not equivalent to obtaining this Store licence.

Only after the owner separately approves the exact submission/test scope:

1. Finish the app-specific technical, dependency rights, zero-required-fee, package, customer-licence and data-safety gates. The owner associates the exact package identity with its own Store product, approves an actual durable add-on and verifies the product/SKU/offer mapping.
2. The owner controls the restricted publication and verifies the app and add-on have actually completed the applicable publication process. Do not announce a release, generate codes or change discovery settings by default.
3. On an approved, disposable development/test user and device, acquire the free app through the Store, launch it once and close it. Verify the associated build's actual package identity/session and Store API observation. An unassociated app's documented Store error is a negative observation, not an ordinary free entitlement override.
4. Use a valid test account which does not own the proposed durable add-on to observe the locked new-work state and the free/recovery state. Do not make an actual purchase or trigger a charge. If the owner explicitly approves and the published add-on is eligible, the owner can generate a promotional code for no-charge redemption in the Store. A promotional code is a later restricted acquisition mechanism for an already published eligible product, not a way to simulate the Store before submission. The code, URL, account and customer details stay private.
5. On the approved account, after redemption and fresh licence observation, verify the expected exact SKU map entry and the unlocked new-work state. Test an unowned/foreign context, restart, the platform's cached offline licence, licence-change behavior where genuinely observable, and safe ordinary recovery under unknown/missing authority. Do not force artificial failure by disabling system or trust/security services. If any condition cannot be observed under the approved scope, record it unassessed.

**Stage-B evidence:** actual exact Store-issued licence observations for the known owner-associated product in the tested user/session, a separately observed no-charge acquisition/redemption when applicable, catalogue binding and data-safety receipts. The proposed test does not require charging a tester or relying on a refund; accounting treatment is not inferred. No actual paid checkout success may be claimed from a promotional redemption. No fake live SKU, promo code, account action, submission, purchase, or publication is authorized by this document.

## Stage C — owner-controlled retail readiness and release (not authorized now)

Before the owner elects retail activation, require a completed app-specific technical, source and binary rights/notice, dependencies, supported Windows/architecture, accessibility/privacy, package and applicable platform-audit acceptance. FlitzFS must separately prove the promised independent mounted local-drive behavior; a CFAPI projection or DOS alias does not establish that equivalence. System-wide RAM or GPU features require their own technical proof. No entitlement substitutes for engineering qualification.

The owner's source-licence terms are distinct from the eventual binary customer grant. Preserve earlier applicable AGPL and third-party rights; an owner's noncommercial source grant is not the customer licence for the intended free Store executable. Review actual component rights/attribution, customer usage rights under the Microsoft App Developer Agreement, the owner-approved ordinary commercial-use policy, no compulsory fees, and the final Store terms. No implied source or binary commercial grant is made here.

The owner separately decides listing, product/price, release version, customer terms, paid-flow verification if ever desired, actual submission and broader availability. This plan adopts neither paid checkout nor refund as an automatic qualification route. Certification and publication status are actual Partner Center outcomes, not local fixture claims or a local certification-kit report. Do not claim retail readiness until the exact build and actual outcome satisfy all authorized gates.

## Primary Microsoft references

- [StoreContext API, identifiers, testing prerequisites and Desktop Bridge owner-window requirements](https://learn.microsoft.com/en-us/windows/uwp/monetize/in-app-purchases-and-trials)
- [App licence and durable add-on SKU map](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storeapplicense.addonlicenses)
- [StoreContext.GetAppLicenseAsync and platform offline cache](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storecontext.getapplicenseasync)
- [StoreAppLicense.IsActive for the base app](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storeapplicense.isactive)
- [StoreLicense.IsActive and membership authority](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storelicense.isactive)
- [StoreContext.RequestPurchaseAsync, product Store ID and UI restrictions](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storecontext.requestpurchaseasync)
- [StoreLicense.SkuStoreId](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storelicense.skustoreid)
- [StoreLicense.InAppOfferToken](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storelicense.inappoffertoken)
- [Published product promotional codes and redemption](https://learn.microsoft.com/en-us/windows/apps/publish/generate-promotional-codes)
- [App Developer Agreement](https://learn.microsoft.com/en-us/legal/windows/agreements/app-developer-agreement)
- [Durable add-on options](https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/add-on/what-are-add-ons)

## Typed observation provenance and local certification evidence (engineering only)

A newly completed provider query is not itself proof of independently verified freshness. Microsoft documents that `GetAppLicenseAsync` can return the Windows-managed licence cache offline; the supported observation does not supply an independently verified freshness timestamp by itself. Keep callback identity, observation origin and freshness distinct. A current, exact applicable add-on SKU observation from an admitted Store query differs from an unknown origin, stale or foreign callback, and purchase completion. Never promote a purchase callback to an entitlement. The engineering gate uses a separately selected platform-cache policy; its unresolved setting does not decide the eventual retail offline policy. The explicit cache-policy branches and independently verified freshness label are synthetic fixture controls, not evidence that the actual provider supports independently verified freshness. Ordinary work, existing-data access and safe retirement remain available under unknown premium authority.

The shared source policy has isolated strict-warning and address/undefined-behavior sanitizer evidence for the two typed commerce controls, including the previous 14 policy states and eight additional typed authority states (1,441,792 enum pairs in total). These fixtures do not establish an actual Store licence, account, purchase, package identity, customer grant, external dependency rights, leak qualification, or commercial-release authority.

A historical read-only ZIP workflow observation on the hosted Windows 11 ARM64 image `20261213.244.1` (run 52058827465, job 160966847628, 27 December 2026) found a nonzero process session, an interactive-user flag and administrator-role membership. At the exact ordinary kit path the three selected WACK executable roles were absent. Two exact ARM64 SDK MakeAppx roles were present (SDK 22621 and 26100), with inert body/PE metadata only. This was an observation of stock availability, not installation, invocation, signing, a package build or certification. WACK eligibility was not established; active-session identity, effective access, executable signature/trust and runtime closure still need separate proof. No ARM64 or x64 certification is inferred.

For actual Windows App Certification Kit (WACK) testing, qualify the exact current kit and its runtime, the supported Windows client and active user session, the exact app package/identity and clean-machine prerequisites. Microsoft's command-line guidance requires an active user session and administrator context, including for a service-launched kit (not Session 0). The Windows SDK includes WACK, but an absent kit is not a reason to install it automatically or bypass the gate. Use the version-specific publisher release and trustworthy acquisition proof if later authorized; no download, installation, security-setting change, paid tool or submission is authorized by this source plan. When the owner resumes desktop use, a separate read-only x64 stock/session observation may qualify a later route. Full local WACK, Store certification and actual submission remain separate and unperformed.

- [Windows App Certification Kit prerequisites and active-session execution](https://learn.microsoft.com/en-us/windows/uwp/debug-test-perf/windows-app-certification-kit)
- [Official version-specific Windows SDK downloads and verification](https://learn.microsoft.com/en-us/windows/apps/windows-sdk/downloads)
- [Clean-device, accessibility and WACK pre-release testing](https://learn.microsoft.com/en-us/windows/apps/develop/test-before-you-ship)

## Store licence provider ownership and existing-data protection

Microsoft describes `StoreAppLicense.AddOnLicenses` as the map of currently
valid durable add-ons. The keys are add-on SKU Store IDs; compare the exact
applicable SKU and the value's `SkuStoreId`. A Partner Center
`InAppOfferToken`, product Store ID and add-on SKU Store ID are distinct
identifiers. The reserved `StoreLicense.IsActive` property is not an
independent validity or freshness test.

A future admitted provider binds the official app/user context, subscribes
to the licence-change event before its initial query, and serializes
invalidation with the owner's premium admission decision. An admitted,
completed current-app query may be an OS-authoritative snapshot supplied
from the Windows-managed offline cache. Do not equate connectivity,
completion or an application clock with verified server freshness. Use
the separately chosen platform-cache policy, not an app-created unlock file
or paid entitlement server. Requery cadence is not licence expiry.
The retail offline policy, IDs, price, packaging, capabilities and actual
provider remain undecided or unqualified.

Reserve callback ownership before requesting an asynchronous operation;
retain the exact operation, event token and context until their respective
retirement and callback-drain evidence is complete. A revocation request,
cancellation, timeout or return from a UI purchase operation does not prove
that already dispatched callbacks are retired. Unknown ownership blocks
another premium query; a stale, duplicate or wrong-context callback does
not authorize premium work. Purchase outcome and entitlement observation
are separate, even when a purchase reports success or already purchased.
A future desktop Store purchase UI must bind the actual product Store ID
and authoritative owner window on the appropriate UI thread, not infer
entitlement from that UI.

When the application is running, its own feature gate must keep ordinary
operations, recovery, restore, unmount and export of existing user data,
cancellation, and safe transaction completion available without premium
authority. Do not create a premium dependency for the user's existing
data. This is not a promise that Windows always allows application launch;
the product needs an independently usable recovery route. No restricted
licensing capability, customer account or purchase is requested by this
engineering control.

The private portable provider-owner fixture has separate strict-warning
and address/undefined-behavior sanitizer evidence with thread support:
10 suites, five controlled sequential synthetic worker deliveries, and
576 checks. It is not a native Store provider, production thread-race or
leak qualification, device exercise, package or release evidence.

- [StoreContext and its asynchronous purchase and licence APIs](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storecontext)
- [Durable add-on licence map](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storeapplicense.addonlicenses?view=winrt-28000)
- [Reserved StoreLicense.IsActive property](https://learn.microsoft.com/en-us/uwp/api/windows.services.store.storelicense.isactive?view=winrt-26100)
- [C++/WinRT event registration, revocation and callback lifetime](https://learn.microsoft.com/en-us/windows/apps/develop/cpp-winrt/handle-events)
- [Microsoft Store policies, including customer content and privacy](https://learn.microsoft.com/en-us/windows/apps/publish/store-policies)
