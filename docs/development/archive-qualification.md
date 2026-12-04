# Archive qualification records

These records document source and archive identities, public restore behavior,
independent consumers, and the platform used for each result. The current
release assessment and remaining work live in the implementation plan. Use the
release procedure to reproduce the current supported package. [Implementation plan](https://github.com/strmt7/FlitzZip/blob/main/IMPLEMENTATION_PLAN.md#current-assessment) · [Release implementation plan](release-implementation-plan.md)

## Directory manifest collection and ZIP timestamps

For 4,608 small files and 97 directory entries on RAM-backed storage, median manifest collection fell from 5.72 to 3.02 seconds with optimized Win64 LLVM objects under Wine. Median process CPU time went from 1.85 to 1.08 seconds. Five retained alternating samples per implementation matched the independent archive names, counts, byte totals and output exclusions. The C++ specification defines `relative` in terms of two weak canonicalizations, and a directory iterator supplies each listed filename with its parent path. [Path comparison](https://github.com/strmt7/FlitzZip/commit/547f4942a2986ec1dc98c5bab6c6e2ea6229f05b) · [C++ relative operation](https://eel.is/c++draft/fs.op.relative) · [C++ directory iterator](https://eel.is/c++draft/fs.class.directory.iterator)

A clean Win64 CPU CLI build also passed all 16 selected native manifest and ZIP controls and nine independent ZIP, TAR and TAR.GZ repeated backups. A separate 1,024-file ZIP backup with write verification went from 3.06 to 2.22 seconds median on Win64 Debug builds under Wine. Each of the ten archives matched independent decoded files and directory entries. The old archives varied in generated ZIP directory timestamps. The current archives matched byte for byte, and both versions matched after masking only the DOS time and date fields on directory entries. Four alternating samples per version were retained for timing. Treat these as synthetic Win64 observations. Reproduce with Windows Release and representative backups before using a throughput claim. [ZIP writer changes](https://github.com/strmt7/FlitzZip/commit/9b3bff67cd99c6a0e75d77ba50bb9701689817fe) · [Benchmark method](../comparative-benchmark-methodology.md)

For the matched backup replay, build the two Win64 CLI revisions with the same Debug options. Use 32 source groups of 32 small files and include a Unicode subdirectory in each group. Reuse the same file contents and modification times, and write each ZIP outside the tree. Alternate `compress --format zip --verify-after-write` between revisions, use the first pair as warm-up, and retain the remaining four pairs. Compare entry names, directory markers and file bytes in an independent ZIP reader. Record both complete archive hashes and any field-level differences. [Comparison source](https://github.com/strmt7/FlitzZip/commit/e630d611a1b1ba07e1dcc64bdf9c93f98d57959f) · [Create and verify](../cli.md#commands-and-options)

The separate timestamp control kept source file and directory times fixed across two writes. ZIP, file-only ZIP, TAR, TAR.GZ, and TAR.BZ2 each produced identical output in the current build. The prior folder ZIP differed in the three generated directory timestamps. Moving the new ZIP destination inside the source tree reproduced a root timestamp difference when metadata was read after staging. Sampling it before staging gave the same bytes for in-tree and external output. [ZIP timing and publication contract](../compatibility-stream-contracts.md#zip-creation-progress)

The first time-preserving build stored a 1975 source date as 2103. A separate Win64 comparison showed that the CRT metadata read could substitute another epoch for valid file dates in 2106 and later under Wine. Reading the Win32 modification time directly preserves valid local dates through 2107. Out-of-range timestamps use the nearest DOS endpoint. The native control covers file and folder dates in 1965, 1975, 2107 and 2120. Python read back 1980-01-01 at 00:00:00 and 2107-12-31 at 23:59:58 from the corrected public CLI archives and recovered the original file bytes. From a fresh Win64 CPU CLI build, an independent comparison matched both header copies for 24 file and directory members across UTC, UTC−8 and UTC+9. 7-Zip 26.06 restored all 12 test files byte for byte. The file-only control still matches the previous Miniz output across all nine efforts. [Directory timestamps](https://github.com/strmt7/FlitzZip/commit/1f06adb82d0e6705d39f93b0b3650878ef2ce51e) · [DOS calendar fix](https://github.com/strmt7/FlitzZip/commit/9b3bff67cd99c6a0e75d77ba50bb9701689817fe) · [Windows DOS date fields](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-filetimetodosdatetime) · [Win32 FILETIME](https://learn.microsoft.com/en-us/windows/win32/api/minwinbase/ns-minwinbase-filetime)

An isolated Win64 call simulated a selected-root I/O error during archive name resolution and preserved the previous archive. Separate tests simulated three ordinary I/O results at the ZIP adapter boundary. When the folder timestamp lookup failed, the ZIP recorded the current time and independent readback recovered both files. When regular-file metadata was unavailable or the ZIP writer rejected a directory marker, the operation reported the exact failing entry, kept the previous destination bytes, and left the directory contents intact. [ZIP source and directory writing](https://github.com/strmt7/FlitzZip/blob/9b3bff67cd99c6a0e75d77ba50bb9701689817fe/src/zip/zip_adapter.cpp#L283)

### Restoring archived directory times

An independent ZIP with four explicit directory dates, empty directories, an implicit parent, and two files restored the two file timestamps and payloads in all 16 trials. The archive varied directory entry order and the destination varied between a new tree and a merge with an unrelated existing file. FlitzZip under Win64/Wine matched zero of 32 explicit directory timestamps across direct and staged restores. 7-Zip 26.06 matched 16 of 16, and Info-ZIP 6.00 matched 11 of 16 on the Linux host. Every merge preserved the unrelated file. This comparison measures data and metadata fidelity for the same fixture. [7-Zip release](https://github.com/ip7z/7zip/releases/tag/26.06) · [ZIP restore matrix](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tools/format_matrix_smoke.ps1)

The restore implementation applies valid explicit directory dates after publishing children. Without `--overwrite`, the filesystem maintains dates for existing directories as their children change. With `--overwrite`, existing explicit entries receive the archived date. An independent zero-DOS-date fixture preserved the existing directory's timestamp in both modes. Twenty-four Win64/Wine CLI restores matched 80 archived directory timestamps and 48 file timestamps and payloads. All eight merges without overwrite preserved the pre-existing empty directory's timestamp. All 28 focused ZIP tests passed. [Restore contract](../compatibility-stream-contracts.md#zip-decoded-output-windows) · [Native regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_zip_compat.cpp)

A matched Win64 Debug replay under Wine restored 128 explicit directories and 128 files. Median direct time went from 0.37 to 0.43 seconds, and staged time from 1.23 to 1.46 seconds. The candidate restored and independently verified directory dates. The flat 256-file control measured 0.46 to 0.47 seconds for direct restore and 1.43 to 1.48 seconds for staged restore. Each median uses three retained in-process samples per binary and mode. Repeat with MSVC Release and representative storage before using the results as throughput estimates. [Benchmark method](../comparative-benchmark-methodology.md)

1. Reproduce the expanded format matrix on the exact MSVC package in PowerShell 7 and in the Windows PowerShell Debug collector. Require both file and directory timestamp markers for direct and staged destinations of at least 320 UTF-16 units. [Matrix](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tools/format_matrix_smoke.ps1)
2. Recheck the Windows Release and Debug native regression after rebuilding. Preserve separate fixture evidence for a late directory marker, an empty folder, a merge without overwrite, a merge with overwrite and a missing DOS date. Verify output bytes and dates independently. [Native regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_zip_compat.cpp)
3. Retain coverage for the selected output path, the staged metadata transfer and the final write. Rehearse cancellation and retries on a disposable destination. Record any directory metadata failure after files have been published. [Coverage review](../code-coverage.md#review-a-candidate-range)

### UTC ZIP metadata follow-up

In an independent two-time-zone comparison, FlitzZip retained the DOS local modification date for all file and directory variants. 7-Zip 26.06 used UTC seconds from the Extended Timestamp field and retained 100-nanosecond precision from the NTFS field. Info-ZIP 6.00 used UTC seconds for files with Extended Timestamp metadata and retained DOS fallback for the NTFS-only file. All 32 recovered file payloads matched. [PKWARE APPNOTE](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT) · [7-Zip ZIP reader](https://github.com/ip7z/7zip/blob/26.06/CPP/7zip/Archive/Zip/ZipIn.cpp)

A second fixture tested mismatched timestamps between the central and local headers. 7-Zip used the central timestamp for both formats. libarchive 3.8.11 used the local timestamp when both were present and accepted the central timestamp when the local header lacked it. Info-ZIP selected the local Extended Timestamp field and used the DOS fallback for an NTFS-only entry. Both field orders of combined metadata produced the same observed results in each reader. [libarchive ZIP reader](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/archive_read_support_format_zip.c)

1. Prototype central-first resolution for each supported field type, with local fallback for absent metadata and NTFS precision when both time types are present. Document how disagreements are resolved. Validate signed and unsigned 32-bit timestamps against the DOS calendar before selecting the effective time. Preserve the current DOS fallback and the byte-verification result for archives with missing optional times.
2. Keep a single effective timestamp for file publication and for explicit directory metadata. Verify conversion at 100-nanosecond and two-second precision, time-zone changes, the DOS endpoints and dates beyond the signed 32-bit Unix time range. Compare two reference readers using the same fixtures.
3. Rehearse direct and staged restore, overwrite, cancellation and retry. Compare UTC dates and exact recovered bytes at extended Windows destinations. Retain current ZIP writer byte parity and measure any extra archive reads and processing time before adopting the reader change.

Use the existing ZIP central-extra accessor for the first lookup and measure the local fallback through the existing read window. Capture the effective time once per member. Apply a precise file modification time before its private output is committed and hand explicit directory times through the current publication context. Include a folder-dense DOS-only archive in the read-count comparison because its directory markers currently skip local-header reads.

The standalone reference selected the expected times for 66 file and directory records across three reader offsets. It also checked a 100-nanosecond timestamp in 2107 and the local fallback when the central optional record was incomplete.

A producer trial used 128 files and 129 explicit directories dated 2024 and 2042. 7-Zip wrote central NTFS times for all 257 members. Libarchive and Info-ZIP each emitted Extended Timestamp fields for all 257. Their 128 entries from 2042 require the unsigned interpretation to recover the intended seconds. All three reference readers restored those 128 dates from each archive correctly. A signed-only interpretation places the same 32-bit values before 1970. [Info-ZIP extended fields](https://libzip.org/specifications/extrafld.txt) · [Libarchive range discussion](https://github.com/libarchive/libarchive/issues/3550)

The 73-case C++ prototype keeps signed interpretation unless the unsigned value agrees with the DOS date within two days. The window accommodates the source and restore time-zone difference and the two-second DOS resolution. Its controls cover 2038, 2042, the last unsigned second in 2106, a signed date before 1970 and an unsupported unsigned interpretation when the DOS date gives no corroboration. Both GNU C++ and Win64 LLVM under Wine passed. The 129-directory controls have 3,870 to 7,998 bytes of fixed local headers and extra fields. The 7-Zip sample supplied central NTFS times for every directory. [Request and throughput methodology](../comparative-benchmark-methodology.md)

The Win64 Miniz read trial measured calls and bytes returned by the underlying archive callback after loading the central directory. Checksums matched for every decoded payload. A separate pass over directory markers increased requests from 162,486 to 311,142 bytes in the dense DOS-only fixture, even when file decode reused its fixed headers. Resolving in extraction order let files and directories use the same read window.

| ZIP control | Existing calls / bytes | Interleaved calls / bytes |
| --- | ---: | ---: |
| 256 flat DOS-only files | 61 / 67,750 | 61 / 67,750 |
| 512 DOS-only folders and 512 files | 146 / 162,486 | 117 / 160,072 |
| 128 DOS-only folders with 8,000-byte stored files | 256 / 1,027,840 | 384 / 1,031,680 |
| 7-Zip 26.06 | 18 / 20,883 | 18 / 20,883 |
| Libarchive 3.8.11 | 21 / 24,926 | 32 / 29,375 |
| Info-ZIP | 22 / 24,955 | 29 / 25,184 |

The reader resolves timestamps in extraction order. The existing read window captures the fixed header when Miniz decodes a nonempty member. Local fallback reuses that header and inspects only its declared optional bytes. The direct restore records which explicit directory targets existed before writing. The staged merge makes that decision before changing the final tree. Precise file timestamps use the verified publication handle, and explicit directories use the same 100-nanosecond representation after child publication. [ZIP restoration semantics](../compatibility-stream-contracts.md#zip-decoded-output-windows)

The Win64 CLI under Wine restored 4,758 exact modification times and 2,370 exact file payloads in 30 runs. The runs used direct and staged publication, three reader time zones, actual archives from all three producers, and independent fixtures with conflicting or missing fields. All 29 focused tests passed. The new native regression checks exact FILETIME ticks for stored and empty files and explicit directories, including late dates, signed seconds and DOS fallback. [Native regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_zip_compat.cpp)

Separate process traces include reads from archive initialization and the Windows CRT buffer. The dense DOS-only control went from 162 reads and 700,997 bytes to 101 reads and 451,141 bytes. The flat and 7-Zip controls were identical. The spaced DOS-only control read 4,096 additional bytes. Libarchive and Info-ZIP each requested more archive data, with increases of 45,056 and 20,480 bytes respectively. These are byte and call counts for the tested layouts under Wine. Native Windows throughput is a separate measurement.

The ZIPX matrix fixture writes ZIP records independently of the product. It covers local-only Extended Timestamp data past 2038 and central NTFS data with 100-nanosecond precision for both files and directories. The two publication modes each check four timestamps in previously absent destinations of at least 320 UTF-16 units. The portable harness rejected a one-tick change to both a file and directory. Win64 replay checked both fixtures with the extended path spelling on shorter destinations. Separate ZIPX controls exercised direct cancellation during payload decode, staged cancellation before and after file publication, exact overwrite retry and preservation of the existing empty directory's time without overwrite. [Format matrix](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tools/format_matrix_smoke.ps1)

1. Run Windows Release, Debug coverage and CPU package validation on the exact reader source. Include all existing format routes and the separate installed, portable and repaired restores.
2. Keep the 320-unit ZIPX fixture in later Windows format and package checks. The `fb31b20` package verified all eight UTC readbacks.
3. Measure native Windows throughput separately from archive read counts. Include folder-dense, flat, widely spaced and reordered controls, reporting elapsed time, archive layout and binary identity.

## TAR, 7z, WIM, CPIO, RPM and AR modification-time preservation

The Win64 CLI read all 20 test file payloads exactly. Across direct and staged TAR, TAR.GZ, TAR.BZ2, TAR.XZ and 7z restores, none of the 40 file or explicit directory timestamp checks matched. TAR, TAR.GZ and TAR.BZ2 creation encoded the Unix epoch for every input, and libarchive read back those epoch times. The independent fixture used an integral USTAR time, positive and negative fractional PAX times, and explicit directory records following their children. GNU tar matched all four TAR times, and 7-Zip 26.06 matched all four 7z times. Libarchive 3.8.11 matched the two TAR file times, shifted the negative fractional directory date by 246,913,400 ns, and kept a filesystem time on the late parent record in this fixture. [POSIX pax interchange format](https://pubs.opengroup.org/onlinepubs/9799919799/utilities/pax.html#tag_20_94_13_06) · [Libarchive 3.8.11 TAR reader](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/archive_read_support_format_tar.c) · [7-Zip 26.06 SDK](https://github.com/ip7z/7zip/blob/26.06/C/7z.h)

The pinned wimlib-imagex 1.14.5 captured and restored both file payloads and all four times, including the image root and an empty directory. FlitzZip restored both payloads in each mode and matched none of the eight timestamps. Treat image-root metadata as a separate destination policy during WIM work because the selected restore directory may already exist. [Wimlib modification metadata](https://wimlib.net/apidoc/structwimlib__dir__entry.html)

The standalone TAR decoder passed 815 cases generated using Python's integer and decimal arithmetic and its independent TAR field encoder. Both GNU C++ and Win64 LLVM under Wine passed. The cases include USTAR octal and GNU signed base-256, POSIX PAX fractions at seven digits of precision, timestamps before the epoch, absent fields and Windows file-time bounds. A zero Windows file time means leave the field unchanged. The earliest accepted time is one tick after the Windows epoch. [SetFileTime contract](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfiletime)

The TAR writer prototype measured three layouts over 396 authored source and tool files. Whole-second timestamps produced 2,448,384 plain TAR bytes. Local PAX times added 405,504 bytes at full precision. The Gzip and Zstandard overheads were 16,005 and 6,883 bytes respectively. Grouping identical consecutive times with global PAX records saved 200,704 plain TAR bytes relative to the local-field layout.

The independent reader check used four files with the same fractional time followed by two files with whole-second times. Local PAX records restored all six payloads and dates with GNU tar 1.35, libarchive 3.8.11 and 7-Zip 26.06. The global layout with an empty reset produced a nonzero exit in GNU tar. Libarchive rejected the global modification-time attribute and extracted zero files. 7-Zip recovered all six payloads and only the two whole-second dates. Use local PAX records for portable precise creation. Keep global modification-time handling in the reader for archives that already use it.

The TAR reader carries the selected time in its validated metadata and compares it during streamed extraction. Indexed and streamed payloads share the same verified file publication path. The file receives its time before commitment, and explicit directories receive their times after child publication or in the final staged merge. [TAR timestamp contract](../compatibility-stream-contracts.md#tar-modification-times)

The Win64 replay checked plain TAR, TAR.GZ, TAR.BZ2, TAR.XZ, TAR.ZST and TAR.LZ in both publication modes. The 12 fresh restores matched 48 times and all 24 file payloads. Twelve merges without overwrite retained the existing empty directory's time. The corresponding 12 overwrite retries recovered every archived date and payload. The native ZIP, TAR and wrapper test executable passed 110 of 111 cases under Wine. The one failure reported Windows error 234 during the pre-existing TAR long-name boundary test. An independently linked baseline executable failed the identical test with the same error. The new native case passed exact global and local PAX times, an empty override, malformed optional time, an explicit epoch, a negative fraction and late directory markers. [TAR regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_tar_compat.cpp)

Six interruption controls covered plain TAR and TAR.GZ during direct copying, before final staged publication and after file publication. They preserved the expected old or already-published payloads and dates, cleaned staging, and restored every archived byte and timestamp on retry.

Windows Release qualified the TAR reader at `493d75a` with all nine CTest suites and all 36 format routes. The matrix also repeated the 320-unit ZIP and ZIPX checks. [Windows Release job](https://github.com/strmt7/FlitzZip/actions/runs/47297562845/job/144920801905)

The exact TAR reader CPU package also passed. Its receipt verifies 136 payload files, the portable ZIP and MSI identities, and guide identities. The packaged matrix repeated all 36 routes and the eight ZIPX timestamp readbacks. The retained evidence ZIP has SHA-256 `350b1a32d1c5c4362411ea66ce841f8d239617c0c246197b1d2e49b5347f6273`. [CPU package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47297562838/artifacts/15824166682)

The writer captures source dates once before staging and uses them for both sizing and serialization. Windows regular files reuse the manifest's timestamp, which the source lock verifies before reading the payload. Only directories need another attribute query on Windows. TAR, TAR.GZ, TAR.BZ2 and TAR.ZST produced the same independently decoded TAR bytes. Python read the exact stored times, and GNU tar recovered both file payloads and all four fixture dates from each result. A second output created inside the source tree matched the outside archive byte for byte and retained the source directory's time from before staging. The Zstandard result matched standalone compression of the serialized TAR. The native parity test passed all nine compression efforts, including empty directories, block boundaries and Unicode paths. The combined native executable passed 111 of 112 cases under Wine, with the same baseline long-name failure. [TAR source-time regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_tar_compat.cpp) · [TAR.ZST parity regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_tar_zstd_compat.cpp)

The exact TAR writer build at `9eb0396` passed all nine Windows Release CTest suites and all 36 format routes. Its CPU package also passed 1,520 native cases and all eight packaged CTest suites. Both matrices repeated the eight ZIPX timestamp readbacks on native Windows. The retained package evidence ZIP has SHA-256 `06a369d71c79ad9e82266e39d715edae7ab00356e50663fa60c587707b12c620`. [Release job](https://github.com/strmt7/FlitzZip/actions/runs/47299538253/job/144927363667) · [Package job](https://github.com/strmt7/FlitzZip/actions/runs/47299538089/job/144927326512) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47299538089/artifacts/15824174985)

The 7z and WIM adapters now send the admitted modification time through verified file publication. They use the same direct or staged directory handoff as ZIP and TAR. 7z honors the SDK's per-entry bitmap. WIM keeps single-image roots and generated image prefixes under normal destination filesystem metadata and carries independent values for files in different images even when their payloads are shared. [7z and WIM time contract](../compatibility-stream-contracts.md#7z-and-wim-modification-times)

Independent Win64 replay checked both publication modes and both overwrite policies. The 7z corpus included solid storage and members without modification times, including a mixed bitmap. WIM replay retained a one-tick difference between two image entries. The broad Win64 executable passed 155 of 159 cases under Wine, including both new timestamp tests. All four failures also occurred in their unchanged baseline cohorts under the same runtime. [7z regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_sevenzip_compat.cpp) · [WIM regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_wim_compat.cpp)

The `70b9e34` Windows Release build passed nine CTest suites and all 36 format routes. The Debug test step also passed. Its package passed portable, installed and repaired restore. The receipt verifies 136 payload files, 13 desktop captures, successful installation, repair and removal, and the exact installed guide digests. The evidence ZIP has SHA-256 `a696508c3ee4c36a87f5e503e820dd6f26961e151155db7fed2a53ace467a191`. [Windows Release job](https://github.com/strmt7/FlitzZip/actions/runs/47301979641/job/144935542020) · [Windows Debug job](https://github.com/strmt7/FlitzZip/actions/runs/47301979641/job/144935541724) · [Windows package job](https://github.com/strmt7/FlitzZip/actions/runs/47301979827/job/144935508004) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47301979827/artifacts/15825977678)

The exact Debug coverage artifact retained 1,532 native cases and all 36 Windows PowerShell routes. It exercised 23,328 of 25,843 measured native lines and 86 of 88 measured changed lines. The two remaining locations are the invalid POSIX time guard at `src/core/file_publish.cpp:55` and the mismatched WIM publication context at `src/wim/wim_adapter.cpp:706`. Both new restore cases and the long ZIPX timestamp matrix passed. [Retained native CPU coverage](https://github.com/strmt7/FlitzZip/actions/runs/47301979641/artifacts/15828372358)

The CPIO and AR follow-up reproduced exact UTF-8 names and payloads, including Japanese and a supplementary character, in 14 Win64 restores and seven Libarchive 3.8.11 reference restores. The three FlitzZip writers produced the same names and bytes for Libarchive. In this corpus, FlitzZip ignored incoming times and its writers stored zero. Libarchive recovered all five CPIO dates, including `0xFFFFFFFF`, and the two nondeterministic AR reference dates. GNU and LLVM deterministic AR use zero as a placeholder. [Libarchive CPIO format](https://github.com/libarchive/libarchive/blob/v3.8.11/libarchive/cpio.5) · [LLVM AR deterministic mode](https://releases.llvm.org/23.1.0/docs/CommandGuide/llvm-ar.html#deterministic-archives)

The CPIO reader now carries unsigned modification seconds through indexed and streamed publication, including all five supported RPM payload routes. The two CPIO paths share payload copy, checksum and publication logic. Independent Win64 restores matched 90 timestamps and 54 payloads across 18 fresh CPIO and RPM restores. Eighteen no-overwrite merges preserved a pre-existing empty directory date. The corresponding overwrite retries restored every archived byte and time. The six AR restores checked GNU deterministic and nondeterministic output and BSD long-name output. Representable nonzero dates matched Libarchive and zero dates retained filesystem times. [Metadata contract](../compatibility-stream-contracts.md#cpio-rpm-and-ar-modification-times) · [AR regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_ar_compat.cpp)

CPIO and CPIO.GZ creation now use the same source-time snapshot as TAR. Independent raw CPIO decoding and Libarchive readback checked four archives created with both output locations and both transports. They recovered the late unsigned endpoint and both directory dates, with the documented epoch representation for pre-epoch and too-late sources. The plain output was 940 bytes and the Gzip output was 207 bytes on this fixture. The Win64 AR, CPIO and RPM suite passed all 92 cases under Wine, including all three new timestamp regressions. [CPIO regressions](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_cpio_compat.cpp)

The first hosted package build at `c12547e` stopped while compiling the test timestamp fixtures. Microsoft’s standard library exposes `file_clock` conversions through UTC and recommends `clock_cast`. Commit `29f7354` centralizes that conversion for MSVC and retains the standard system-clock conversion for the other tested libraries. All 92 Win64 LLVM cases passed again. The package replay passed MSVC compilation, 1,525 native cases, all 36 format routes, portable and installed restore, MSI repair and removal. Its verified receipt covers 136 payload files, the installed guide hashes and 13 desktop captures. The original evidence ZIP has SHA-256 `5eb6b61665c805fedc09051f7f54ec7fad9ff7ed65b9949719732c0079f91948`. [MSVC file clock](https://learn.microsoft.com/en-us/cpp/standard-library/file-clock-class?view=msvc-170) · [Package job](https://github.com/strmt7/FlitzZip/actions/runs/47311660436/job/144968308826) · [Package evidence](https://github.com/strmt7/FlitzZip/actions/runs/47311660436/artifacts/15829598897)

1. Qualify the shared 7z and WIM changes and the follow-up CPIO, RPM and AR changes with native Windows Release, Debug coverage and CPU package validation. Require the full format matrix, existing filename-boundary cases and the new timestamp tests. Retain package and coverage artifacts by source revision.
2. Measure source metadata collection on large real trees. Use identical input paths and dates for equivalent backups. Compare complete archive sizes on files already eligible for TAR PAX path metadata and confirm that the shared snapshot keeps direct TAR.ZST sizing exact.
3. Keep the independent readback for ISO, CAB, XAR, Gzip and LHA with their native tests. Include distinct UTC offsets, dates beyond 2038, omitted metadata, and merges into existing directories. Use the same evidence pattern for the remaining stored-file adapters.

## Additional compatibility restore dates

The baseline restored every fixture payload and kept filesystem times. The independent comparisons established three date contracts. Basic ISO 9660 supplies recording dates and signed 15-minute offsets. CAB specifies a local DOS calendar. Apple's XAR writer emits whole-second UTC `mtime` text. FlitzZip matched all 44 date observations and 36 payloads across 12 Win64 direct and staged restores in UTC and UTC−8. The four CAB dated observations in each zone differed by exactly eight hours. ISO and XAR also passed eight no-overwrite merges and eight overwrite retries. The Win64 ISO, CAB and XAR cohort passed all 77 native tests under Wine. [ECMA-119, section 10.1.6](https://ecma-international.org/wp-content/uploads/ECMA-119_5th_edition_december_2024.pdf#page=48) · [Microsoft FDI notification](https://learn.microsoft.com/en-us/windows/win32/api/fdi/ns-fdi-fdinotification) · [Apple XAR timestamps](https://github.com/apple-oss-distributions/xar/blob/main/xar/lib/stat.c)

The archive adapters now share the same selection and publication for explicit directory times. ZIP creation also reuses each manifest file's already verified timestamp. The 1,024-file control produced byte-identical verified ZIPs with 129 explicit directories. Source-file metadata syscalls fell from 15,360 to 13,312 under Win64 and Wine. Four wall-clock samples per build overlapped. [ZIP directory collection and timestamps](#directory-manifest-collection-and-zip-timestamps)

GNU gzip 1.13 restored the last nonzero date from a concatenated stream with `--name`. FlitzZip applies that rule after full readback and keeps its output-name policy. Ten independent Win64 restores and five writer range controls passed, including absent dates and the 2106 endpoint. The 72-case stream cohort passed under Wine, including undated writer parity at all nine compression levels. [RFC 1952 MTIME](https://www.rfc-editor.org/rfc/rfc1952.html#page-7) · [GNU gzip options](https://manpages.debian.org/trixie/gzip/gzip.1.en.html) · [Gzip regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_gzip_compat.cpp)

LHA uses the precise Windows extension when present and falls back to the Unix date decoded by Lhasa. Win64 restored all eight dated observations and four payloads across both publication modes. Libarchive 3.8.11 matched all four archived dates. 7-Zip 26.06 used the two coarser Unix dates where the fixture also included FILETIME metadata. The 26-case LHA suite passed its new native regression. The existing native read-failure case failed under Wine in both the current and previous adapter. [LHA header formats](https://github.com/jca02266/lha/blob/master/header.doc.md) · [LHA regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_lha_compat.cpp)

The MSVC Release and CPU package tests at `2322680` failed the fractional LHA expectation. The fixture supplied nanoseconds to the test clock conversion. The MSVC library evaluates the 1601 epoch offset at the input precision, where the offset alone exceeds signed 64-bit nanoseconds. Commit `57561f8` applies native 100 ns precision before conversion. An independent arithmetic check recovered the complete 2042 fractional instant using 139,166,894,471,234,567 FILETIME ticks. The current hosted run replays the original test in both publication modes. [Windows Release failure](https://github.com/strmt7/FlitzZip/actions/runs/47312533156/job/144971302079) · [CPU package failure](https://github.com/strmt7/FlitzZip/actions/runs/47312533149/job/144971244953) · [Corrected Windows run](https://github.com/strmt7/FlitzZip/actions/runs/47314280473) · [MSVC STL 17.14 clock conversion](https://github.com/microsoft/STL/blob/vs-2022-17.14/stl/inc/chrono#L2848-L2858)

Stored ARC and ARJ share the CAB local DOS conversion. FlitzZip matched both timestamps from the original ARC source files in direct and staged restores. ARC 5.21q reproduced the correct payloads, with timestamps offset by eight and sixteen hours in its Linux readback of the same fixture. Both FlitzZip ARJ modes matched 7-Zip 26.06 for four file and directory dates, including a date after 2038. All 24 focused ARC and ARJ native tests passed under Wine. [ARC format and original source](https://ftp.math.utah.edu/pub/mirrors/minnie.tuhs.org/Unix_Usenet/unix-pc.sources/1989-January/000364.html) · [ARJ reference reader](https://github.com/ip7z/7zip/blob/26.06/CPP/7zip/Archive/ArjHandler.cpp)

## LHA read-only verification

`verify` reuses the LHA extraction reader's initial validation pass. It checks every regular file's CRC and decoded length, validates member names and requires clean archive termination. Cancellation during a decoded window releases the source for immediate retry. Extraction reopens the pinned archive for verified file publication. [CLI verification](../cli.md#verify-an-archive-before-restoring-it) · [Native LHA tests](https://github.com/strmt7/FlitzZip/blob/main/tests/cpp/test_lha_compat.cpp)

The Win64 CLI under Wine verified 18 published Lhasa fixtures across both advertised filename extensions. They cover header levels 0 through 3 and stored, LH5, LH6 and LH7 members. 7-Zip 26.06 supplied member counts, and both 7-Zip and Libarchive 3.8.11 supplied independent payload bytes. Both FlitzZip restore modes reproduced the preceding build's path spelling and matched the external payloads. For the OS/2 level-3 archive, 7-Zip rejected the header. The paired level-1 archive contains the same 7,004 compressed bytes and CRC, and its independent readback matched the level-3 restore. [Lhasa fixture provenance](https://github.com/fragglet/lhasa/releases/tag/v0.6.0) · [7-Zip release](https://github.com/ip7z/7zip/releases/tag/26.06) · [Libarchive release](https://github.com/libarchive/libarchive/releases/tag/v3.8.11)

## Stored ARC, ARK and ARJ verification

The CLI checks SEA ARC unpacked methods 1 and 2 and ARJ stored method 0 using
the same bounded scan as restore. This checks stored lengths and file CRCs
without extracting member data. The ordinary ARC route also accepts the
`.ark` alias. [CLI verification](../cli.md#verify-an-archive-before-restoring-it)

1. Use ARC 5.21q with `arc as` to store two files, including one larger than
   three 64 KiB windows. Copy the file to the `.ark` extension. For ARJ,
   independently frame a main header, one directory, two method-0 files and
   the terminator. The handcrafted ARC test fixture also covers method 1.
   [ARC command reference](https://manpages.debian.org/trixie/arc/arc.1.en.html)
2. Compare `verify --json --expect-sha256 <digest>` with ARC and 7-Zip
   readback. Match the decoded byte totals and entry counts, including the
   ARJ directory. Restore each fixture using both publication modes and
   compare the complete output bytes and directory list.
3. Change one byte within the stored payload and compute the changed archive's
   SHA-256. The CLI must reject the file CRC when given that matching digest.
   Supplying the original digest must fail at source identity. In both cases,
   require an error and no completed JSON report. The Windows format matrix
   also verifies refusal while a writer holds the source.
   [7-Zip ARJ reader](https://github.com/ip7z/7zip/blob/26.06/CPP/7zip/Archive/ArjHandler.cpp)

The Win64 LLVM replay under Wine passed all 24 focused tests and the public
commands for both ARC extensions and ARJ. The independent readers agreed on the
valid and corrupted controls. Both publication modes restored each file byte
for byte and left the archives unchanged.

## Standalone WIM verification and restore

The verifier uses the same admitted image trees as preview and restore. It
checks the optional WIM integrity table and uses wimlib to decode and check
the stored resource hashes in place. The compatibility catalog reports
`can_inspect=true` and `can_verify=true` for standalone WIM. Member counts and
decoded bytes describe the logical files and directories across all images.
Storage can deduplicate identical files across images. [Wimlib verification](https://wimlib.net/man1/wimverify.html) · [Verification fields](../cli.md#verify-an-archive-before-restoring-it)

1. Use wimlib-imagex 1.14.5 to capture uncompressed, XPRESS, LZX and solid LZMS
   archives with `capture --check --no-acls`. Use `append` for the compressed
   two-image cases. Include a shared one-megabyte file, separate Unicode
   filenames or contents per image, an empty file and an empty directory.
   Record the original relative paths, file hashes, lengths and archive hash.
2. Compare `inspect --json`, `verify --json --expect-sha256 <digest>`,
   wimlib-imagex verification and an independent 7-Zip test. Match the declared
   and decoded byte totals and confirm that preview leaves payloads unchecked.
   Verify that an incorrect expected digest fails before readback. For direct
   and staged restore, match every output file byte for byte and use the
   original archive digest to confirm the read-only workflow.
3. Capture a second uncompressed archive with `--nocheck`. Identify one
   unique raw copy of the large file and change one byte in a copy of the WIM.
   Supply the changed archive's correct SHA-256. Preview still lists the
   paths. Verification must reject the resource data without emitting a
   completed JSON document. Repeat cancellation during resource verification
   and confirm the same source can be moved and successfully verified again.
4. On native Windows, run the focused WIM cases and the package format
   matrix. The matrix checks the independent exported multi-image fixture
   through public path preview, verification, source-lock refusal and both
   publication modes. The portable, installed and repaired package consumers
   also verify the standalone fixture using the DLL beside each CLI.
   [Native WIM cases](https://github.com/strmt7/FlitzZip/blob/main/tests/cpp/test_wim_compat.cpp) · [Format matrix](https://github.com/strmt7/FlitzZip/blob/main/tools/format_matrix_smoke.ps1)

Restore reuses the already open WIM after scanning its image trees. The
Win64 LLVM CLI under Wine restored the same uncompressed 4,196,262-byte
archive with 8,434,504 bytes read from the archive, down from 12,634,789
at `24334e4`. Both restores matched the source manifest. The comparison
counts successful archive reads for one integrity-table fixture. [Open and verify contract](https://wimlib.net/man1/wimverify.html)

## CAB restore preview

CAB now uses its existing file and folder metadata reader for CLI inspection and the desktop restore preview. Names retain their declared UTF-8 or legacy Windows encoding through restore, and the preview reports the corresponding UTF-8 paths, sizes and destination states. It leaves compressed payloads unchecked. The Win64 CAB, ISO and XAR cohort passed 77 cases. Two independently written stored and MSZIP cabinets matched Libarchive 3.8.11 on six file payloads, including Unicode, nested and empty files. The CLI confirmed two absent destinations, two occupied-file refusals and two explicit overwrite previews before staged restore. The package workflow at `57561f8` covers CAB on the public format matrix and separately through the portable, installed and repaired package consumers. [CAB CLI contract](../cli.md#check-readiness-and-inspect-archives) · [Native CAB regression](https://github.com/strmt7/FlitzZip/blob/57561f8863ac60220c5ed9491d05cc85491ee065/tests/cpp/test_cab_compat.cpp) · [Hosted package replay](https://github.com/strmt7/FlitzZip/actions/runs/47314280540)

The CAB reader tracks the filename position and the next data block offset from bytes it has already checked. This avoids repeated stream position queries while retaining the cabinet boundary and cancellation checks. Each measured cabinet contained 128 nested members across 32 KiB data blocks. The Win64 LLVM build under Wine restored all 128 payloads from each cabinet before and after the change. The updated build also passed all 77 native CAB, ISO and XAR cases.

The measurements count bytes returned by successful `read` and `pread64` calls for the cabinet file in a RAM-backed Wine run. They describe I/O volume. Windows wall-clock performance needs a separate measurement.

| Cabinet | Archive bytes | Preview bytes before → after | Digest preview bytes before → after | Staged restore bytes before → after |
|---|---:|---:|---:|---:|
| Stored | 8,395,692 | 13,156,445 → 1,622,109 | 21,552,137 → 10,017,801 | 30,007,523 → 18,473,187 |
| MSZIP | 4,209,196 | 13,152,406 → 1,618,070 | 17,361,602 → 5,827,266 | 21,630,492 → 10,096,156 |

`d09cbf2` exposes the same CAB decompression pass through the public
`verify` operation. The decoder must reach every admitted member before
verification completes. The Win64 CLI under Wine checked independent stored and
MSZIP cabinets with three files each, including a nested UTF-8 name and an
empty file. A wrong expected digest refused both cabinets. With a matching
digest for each damaged cabinet, the decoder still rejected the bad block
checksum. Libarchive reproduced all six original file payloads. The native
cohort passed 78 cases, including all-member verification and cancellation
followed by a successful retry. [CAB CLI contract](../cli.md#check-readiness-and-inspect-archives) · [Microsoft FDICopy](https://learn.microsoft.com/en-us/windows/win32/api/fdi/nf-fdi-fdicopy)

The follow-up uses an unbuffered stream for sparse data-block headers and
tracks offsets across the sequential file table. The staged restore decodes
once into the owned transaction. It retains all metadata and decoder checks
before the final merge. The native regression checks checksum failure and
cancellation after staging one complete member. Both leave the original
destination intact, remove staging and allow a successful retry.

| Cabinet | Preview before → after | Readback before → after | Staged restore before → after | 7-Zip list / test / direct restore |
|---|---:|---:|---:|---:|
| Stored | 1,622,109 → 55,412 | 10,047,648 → 8,480,951 | 18,473,187 → 8,480,951 | 33,792 / 8,424,448 / 8,424,448 |
| MSZIP | 1,618,070 → 55,412 | 5,857,113 → 4,294,455 | 10,096,156 → 4,294,455 | 33,792 / 4,237,952 / 4,237,952 |

These are successful archive-file read bytes under Wine, with 128 identical
members in each comparison. FlitzZip preview checks data block extents.
7-Zip's plain list returns its inventory. The 7-Zip restore writes directly
to its destination. Both tools produced the exact manifest. The test excluded
whole-archive hashing and elapsed time. [7-Zip 26.06](https://github.com/ip7z/7zip/releases/tag/26.06)
