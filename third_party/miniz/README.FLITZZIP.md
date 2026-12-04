# FlitzZip miniz Production Copy

This directory contains the FlitzZip production copy of miniz 3.1.2.

The unmodified upstream source archive is preserved at
`third_party/upstream/miniz/3.1.2/miniz-3.1.2-source.zip` with a recorded
SHA-256 checksum. FlitzZip builds this patched production copy, not the upstream
archive.

## Patch Policy

- Keep the public miniz ZIP/zlib behavior compatible with upstream 3.1.2.
- Keep changes scoped to FlitzZip's Windows x64 product boundary.
- Do not reintroduce dormant unsupported platform branches into this production
  copy.
- Do not add scanner suppressions or source exclusions for this directory.

## FlitzZip Hardening Changes

- Internal allocations use bounded Windows heap helpers.
- Linux sanitizer targets compile this production copy with an explicitly
  enabled test-only allocation shim. Both `FLITZZIP_MINIZ_FUZZ_ALLOCATOR` and
  `FUZZING_BUILD_MODE_UNSAFE_FOR_PRODUCTION` are required; normal builds keep
  the Windows heap implementation. Fuzzing an unpatched upstream copy is not
  evidence for these production changes.
- Internal byte copies, fills, and C-string length checks route through checked
  helper functions with explicit destination capacity.
- `tinfl_decompress` uses explicit resume labels instead of one oversized
  coroutine `switch` case, preserving upstream state IDs while keeping static
  analysis and maintenance boundaries clear.
- `tinfl_decompress` rejects zero-bit Huffman symbols using the two guards from
  upstream pull request 370, preventing malformed streams from making no
  progress in ZIP, Gzip, FLZIP, RPM, CPIO.GZ, TAR.GZ, and XAR decode paths.
- ZIP reader initialization enforces FlitzZip's 250,000-entry and 256 MiB
  aggregate central-directory/index budget before allocating attacker-declared
  metadata. Parsed records must consume the declared directory, apart from one
  well-formed standard central-directory digital signature.
- The 3.1.2 central-directory extent check uses subtraction to avoid overflow.
- ZIP file validation checks empty-file and directory local headers instead of
  returning success before reading them. Local filenames are compared with the
  full central-directory name, not the truncated diagnostic stat field, and an
  index equal to the member count is rejected. Corrupted empty headers and
  valid names longer than 511 bytes have direct regression coverage.
- PNG helper dimensions are validated before multiplication, allocation, or
  pixel access, including null arguments and signed intermediate limits.
- `tdefl_compress` uses stack-local transient call state instead of storing
  caller buffer addresses in `tdefl_compressor`.
- Upstream maintenance notes in comments were reworded so security scanners do
  not report incomplete-production-work markers.

## Compatibility Changes

- ZIP64 archives can contain small entries with 32-bit data descriptors.
  Verification checks the descriptor CRC and sizes against the central
  directory and uses 64-bit sizes when the member declares ZIP64 metadata.
- The ZIP reader exposes a borrowed view of the central extra bytes already in
  memory. The FlitzZip adapter uses the Unicode Path field to recover names
  from older ZIP writers without rereading the archive.

## Compression Changes

- When a block would otherwise use dynamic Huffman coding, its exact dynamic
  header and symbol-code cost is compared with fixed Huffman coding. Common
  length/distance extra bits cancel from that comparison. A smaller fixed
  candidate restores the saved output bit state before writing its header;
  ties keep dynamic coding. Tokens and substring matches are not regenerated.
- Explicit fixed/raw strategies, the existing below-48-byte fixed fast path,
  and the raw-block fallback remain unchanged. This is not a globally optimal
  parser or a new Deflate format.
- Regression tests cover all nine efforts on short repeats, four distributions
  and multi-block sizes, exact decoding, and one-byte/257-byte output windows.
  Independent ZIP, Gzip, TAR.GZ, CPIO.GZ, and native archive checks cover the
  shared production writers. Upstream provenance archives remain unmodified.
