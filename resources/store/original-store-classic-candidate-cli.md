# Command-line guide: original-classic private candidate

This Windows x64 CPU-only engineering candidate is not an installer or a
retail release. The historical engineering build and the WIM-disabled Store
baseline are separate profiles.

Select the built command-line executable in PowerShell:

```powershell
$FlitzZip = (Resolve-Path ".\bin\flitzzip_cli.exe").Path
& $FlitzZip --help
& $FlitzZip formats --operations
& $FlitzZip formats --json
& $FlitzZip help extract
```

The capability listing describes the build; it does not certify a particular
archive. Identification can recognize names or signatures without validating
all data. Use verification to check an admitted archive.

## Standalone classic WIM

These examples assume a private, independently owned ordinary classic
archive and an absent destination path. Quote paths containing spaces.

```powershell
& $FlitzZip identify -- "archive.wim"
& $FlitzZip inspect -- "archive.wim"
& $FlitzZip verify -- "archive.wim"
& $FlitzZip extract --output "restored" -- "archive.wim"
```

The WIM source length is limited to 32 MiB. The bounded reader accepts only
an admitted standalone .wim filename (ASCII case-insensitive), checked raw,
LZX and XPRESS resource geometry and the ordinary Unicode output profile.
Renaming another file does not bypass the content checks. Error or refusal
does not authorize a wimlib fallback. ESD, split SWM, WIM creation and WIM
individual-member extraction are unavailable. Arbitrary multi-image
restoration, integrity-table support, link streams and application of owner,
security descriptor, SID or ACL information are not supported by this
ordinary profile.

The CPU-only candidate does not qualify HIP or require-GPU operations.
For other formats consult the build's actual capability listing and help.
No command example constitutes compatibility with every resource geometry
or cross-format conversion. Preserve original archives and use a separate
destination for engineering tests.

No commercial title, complete loader closure, signing, Store approval or
customer distribution is inferred from this private source or fixture.
