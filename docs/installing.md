# Install FlitzZip

FlitzZip targets Windows 11 x64. Choose the portable ZIP to run from an extracted
folder or the MSI to install into Program Files. Both packages for a release
contain the same application binaries. Read the release notes before installing.
[GitHub Releases](https://github.com/strmt7/FlitzZip/releases)

If the release has no downloadable package, use the source-build instructions
for development. [Build FlitzZip](development/building.md)

**Prerelease software:** keep original files and verify archives before using
them as your only copy of important data.

## Check requirements

GPU operations require a supported AMD GPU and a compatible driver providing
the HIP runtime expected by the package. Consult the
[GPU targets](release.md#gpu-targets) and AMD's
[Windows compatibility information](https://rocm.docs.amd.com/en/docs-10.1.0/compatibility/compatibility-matrix.html).
The application reports whether the runtime, device and kernel module are usable.
CPU functions remain available when GPU prerequisites are missing; Neutron star
mode requires a compatible GPU.

The ROCm development SDK is needed to build FlitzZip, rather than to use an
already-built package. Runtime installation details are in
[portability and prerequisites](portability.md#runtime-prerequisites).

## Verify the downloaded package

1. Download the ZIP or MSI and the matching SHA-256 sidecar from the same release.
2. Calculate the package hash in PowerShell. Use the actual filename of the ZIP
   or MSI you downloaded.

   ```powershell
   Get-FileHash -Algorithm SHA256 -LiteralPath ".\FlitzZip-<version>-win64-portable.zip"
   ```

3. Compare the `Hash` value with the digest in the sidecar. If they differ, get
   a fresh copy from the release before opening the package.

A matching hash checks that the package bytes agree with the downloaded
sidecar. Obtain both from the intended release source.

## Portable ZIP

Extract the complete ZIP into a writable folder and start `bin\FlitzZip.exe`.
Keep the accompanying libraries and runtime manifest in their extracted locations.
Use `bin\flitzzip_cli.exe` for command-line operations.

## MSI installer

Run the verified MSI. The standard installation uses Program Files and can request
Windows administrator approval. Choose the Desktop or Start Menu shortcuts you
want during setup.

### Upgrade, repair or uninstall

- **Upgrade** by closing FlitzZip and running the newer MSI in the same install
  scope. You can skip intermediate releases. Setup rejects a downgrade.
- **Repair** by reopening the MSI that matches the installed version and choosing
  its repair action. This restores package-owned files.
- **Uninstall** through **Settings > Apps** in Windows.

Preferences and archives survive MSI repair, upgrade and uninstall. Preferences
are shared with the portable application under the current user's Local AppData
`FlitzZip` directory. A new profile generation preserves older profile files;
the application migrates supported older settings when its new profile is
absent. Removing a portable directory leaves those preferences intact.
For troubleshooting, retain the release version and any installer error before
retrying.

Continue with [creating and extracting archives](using-flitzzip.md).
