# Known DevSkim calibration (manual development only)

The normal product security scanning workflow is unchanged. This manual public
workflow scans only three independently authored inert fixture roots (positive,
negative and mixed). No product source, credentials, real findings, suppression,
SARIF upload, new code-scanning category or released artifact is involved.
Success requires the complete known result counts 3 / 0 / 3, exact source
regions, driver/rule evidence and complete private custody. It is not a
repository coverage or security-clean claim. Unknown schema, package, SDK,
process, role, file or result shape is a visible HOLD rather than an alternate
actor or relaxed expectation.

The scanner development input is the exact official Microsoft DevSkim 1.0.100
NuGet package pinned by the existing production provenance. The source tag
revision is `ea92e6f3cc1a1482c39afbe2060aba7f77b74c48`. The two independent
package/source-role profiles are evidence and identities, not new supplier
grants. The synthetic descriptor/template JSON contains selected public
upstream rule metadata under the exact preserved [MIT notice](DevSkim-MIT.txt).
The upstream canonical language table is not committed here: the actual
independently verified embedded role is admitted only at its exact rendered
identity, and its sole known CRLF-to-LF projection must match the separately
pinned canonical upstream Git blob. The public profiles stay readable and are
not hidden from the normal scanner. No blanket review or policy exemption.

Primary evidence:

- [DevSkim exact source](https://github.com/microsoft/DevSkim/tree/ea92e6f3cc1a1482c39afbe2060aba7f77b74c48), including its [source license](https://github.com/microsoft/DevSkim/blob/ea92e6f3cc1a1482c39afbe2060aba7f77b74c48/LICENSE.txt) and [upstream third-party notice](https://github.com/microsoft/DevSkim/blob/ea92e6f3cc1a1482c39afbe2060aba7f77b74c48/NOTICE.txt).
- [.NET 10.0.16 and SDK 10.0.405 security release](https://github.com/dotnet/core/blob/main/release-notes/10.0/10.0.16/10.0.16.md), [official release metadata](https://dotnetcli.blob.core.windows.net/dotnet/release-metadata/10.0/releases.json), [official checksum inventory](https://builds.dotnet.microsoft.com/dotnet/checksums/10.0.16-sha.txt), [development licensing](https://dotnet.microsoft.com/en-us/platform/free) and [SDK MIT source notice](https://github.com/dotnet/sdk/blob/v10.0.405/LICENSE.TXT).
- [SDK v10.0.405 apphost template selection and generation](https://github.com/dotnet/sdk/tree/v10.0.405/src/Cli/dotnet/ShellShim) and [runtime v10.0.16 host writer](https://github.com/dotnet/runtime/tree/v10.0.16/src/installer/managed/Microsoft.NET.HostModel/AppHost). The verifier only computes the expected Linux apphost bytes in memory and compares the genuine SDK-generated shim; it never edits the executable.
- [SDK v10.0.405 tool package downloader and store](https://github.com/dotnet/sdk/tree/v10.0.405/src/Cli/dotnet/ToolPackage) and [official tool install](https://learn.microsoft.com/en-us/dotnet/core/tools/dotnet-tool-install). The private exact local feed has one package, no global install or alternative provider. Before tool installation the ordinary SDK [NuGet signature verification](https://learn.microsoft.com/en-us/dotnet/core/tools/dotnet-nuget-verify) must return true without warning/error; normal certificate-chain/revocation evaluation is not disabled. This can involve ordinary certificate-authority trust checks but no product/source/report data is supplied to that verification. The exact package hash remains the independent publisher identity; no separate signer fingerprint is claimed.

The SDK archive is separately verified by its exact publisher SHA-512 before
bounded extraction; no supplier archive or binary is redistributed. Preserve
its notices and the existing third-party terms. The actor records genuine
sampled file-backed mappings of the originally returned process and checks
its private process-group retirement; this is not a claim about all unseen
transient mappings, hostile process containment or product/runtime rights.
Original owner-owned copyrightable source is subject to the scoped
repository notice; derived/upstream data and independently granted rights
remain under their applicable terms.
