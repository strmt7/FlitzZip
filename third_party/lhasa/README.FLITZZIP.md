# FlitzZip Lhasa Integration Notes

FlitzZip vendors Lhasa `0.6.0` for native extract-only LHA/LZH compatibility.

- Upstream: <https://github.com/fragglet/lhasa>
- Release tag: `v0.6.0`
- Release commit: `75ed83559f23e9538e0045c62f53f77ab03d03d6`
- Source archive SHA-256: `9840154367f73e9d9c3196f944a121ab4d398d84e921c8fe8fca8a931274aed7`
- License: ISC, preserved at `third_party/lhasa/COPYING.md`

The unmodified release archive is stored under
`third_party/upstream/lhasa/0.6.0/` for provenance. Production integration
changes belong only in `third_party/lhasa/`.

Local hardening changes in the production copy:

- Bounded progress arithmetic in `lib/lha_decoder.c` and its private decoder
  structure addresses CVE-2026-146834. The callback count ABI is unchanged;
  the internal 64-bit block width and quotient/remainder calculation handle
  the complete declared length domain without wrapping. The 128K limit
  includes partial final blocks. Reads use the remaining length instead of
  adding a request to the current position. This is a local fix, not a
  change to the pinned upstream release or source archive.
  The exact local patch commit, both decoder source preimages and postimages,
  and dated portable verification identity are recorded in
  [`local-security-provenance.json`](local-security-provenance.json). This
  provenance is not a scanner suppression, disposition, or new upstream version.
- Scanner-clean byte copy/set helpers in `lib/lhasa_compat.h`.
- Checked allocation and string-length helpers in `lib/lhasa_compat.h`.
- Include-only decoder templates renamed from `.c` to private template
  headers so static analysis treats them as templates included by the concrete
  decoder modules.
- Dead debug-output removal in `lib/tree_decode_template.h` and
  `lib/lh1_decoder.c`.
- Unsigned MS-DOS timestamp bit extraction in `lib/lha_file_header.c` to keep
  malformed high-bit timestamp fields defined under UBSan.
- Preservation of decoded `..` path components so FlitzZip's strict path
  validator rejects malicious archive paths instead of accepting rewritten
  names.
- The PM2 code-count guard previously backported from
  `765658909da866238055b8309034d2e3fe7f81b6` is included in upstream 0.6.0.
  The FlitzZip production copy also rejects a decoded zero code count before
  constructing a tree and retains that refusal through later decode calls.
  The history-copy decoder admits only its six variable-length table rows
  (copy codes 15 through 20). This is a separate local source hardening of
  the issue documented in upstream PR [#72](https://github.com/fragglet/lhasa/pull/72),
  not a new upstream version. The original source archive and ISC notice
  remain unchanged; the historical CVE-2026-146834 evidence remains separate.
  The dated local PM2 source and selected decoder checks are recorded in
  [`flitz-local-pm2-zero-count-provenance.json`](../upstream/lhasa/0.6.0/flitz-local-pm2-zero-count-provenance.json).
- The PM2 tree reader now stops decoding new symbols after a failed initial
  tree read or rebuild. A known invalid code count (zero or greater than 29)
  remains a hard refusal, even if the following minimum-length field is
  truncated. Other read failures preserve only bytes of an already validated
  in-flight history copy; they do not restart decoding from a stale tree.
  This is a new bounded local modification to the production ISC source,
  separate from the prior zero-count and progress arithmetic records. Neither
  the pinned upstream archive and version nor the original ISC notice changes.
- Unlike upstream 0.6.0, unnamed regular-file entries remain rejected.
  FlitzZip does not manufacture destination names for malformed metadata.
- LK7 offset codes are restricted to the 16-bit history domain and shifted as
  unsigned values, preventing attacker-controlled signed-overflow behavior.
- `lha_reader_check` finishes and validates an already-open decoder so the
  extraction publication pass verifies the exact streamed payload rather than
  attempting to reopen a decoder at end-of-input.
- Header/basic/public iteration returns `LHAReadResult` with a separate borrowed
  header output. Parse, read and skip errors remain sticky and cannot be mistaken
  for permitted termination. Both FlitzZip passes use that explicit result.
  Clean termination permits member-boundary EOF, a zero-only suffix, or a PMarc
  zero terminator with at most 127 CP/M `0x1A` padding bytes. Complete
  level-2 headers retain their 16-bit length semantics even with a zero low byte.
- Exact stream reads accumulate fragmented callback reads and preserve non-EOF
  errors. Skips consume buffered lead-in bytes first. FlitzZip uses checked read
  consumption for skipped extents, because seeking past EOF does not establish
  that compressed bytes exist.
- Each input stream owns a snapshot of its callback table. Caller table lifetime
  and subsequent changes cannot alter active read, skip or close behavior.
  The separate callback context remains explicitly caller-owned.
- Removal of Lhasa's unused filesystem extraction helpers and platform write
  abstraction from the production copy. FlitzZip retains only header parsing,
  decompression, and CRC validation.

FlitzZip does not call Lhasa's file extraction helper. Product extraction uses
Lhasa only for header/decode/CRC validation, then publishes approved files
through FlitzZip's own path-safety and verified temporary-file pipeline.

## Dated local PM2 tree-read regression verification

The new local modification was verified on 2026-12-29 against the exact
preimage from FlitzZip commit `c3f763610bedd5192d81083f0879f4c7f7405c9e`,
using five independently authored, bounded in-memory regressions in
[`tests/cpp/test_lha_compat.cpp`](../../tests/cpp/test_lha_compat.cpp).
The fixtures are invented PM2 field sequences, not upstream malformed files.

Exact source identity (raw SHA-256, with native Git blobs in parentheses):

- Old `lib/pm2_decoder.c`: 14,315 bytes;
  `355a55d9969bf9974627bd38cfe599953328a6aa8d4474a18d7a8d094a35468f`
  (`b32109faa1540201153eebf47d5e5c9728198997`).
- Selected `lib/pm2_decoder.c`: 14,941 bytes;
  `061338bbca8cc536d9f284749d49d5448b77c091050e2815a2111d5d66a6ad65`
  (`97d074f8eb374706832600a17860daa53fad16ab`).
- Selected regression file: 67,091 bytes;
  `f8226b4214685bed4feabba6d291906662026fad3fc2fdff9499ad7eabba76fe`
  (`2512eeb2df4e0cce3d129c62712a569b935dbd9e`).

A direct public-decoder probe was generated from the new regressions; it was
not the full product test binary. Each ordinary and
AddressSanitizer/UndefinedBehaviorSanitizer arm used exact held inputs and
compiled 13 C and one C++ translation units, with GCC and G++ 14.2.0. All four links completed. The old implementation passed two
of the five regressions and failed three (return code 78); the selected one
passed all five (return code 0). The 205-byte bounded result was identical
between ordinary and sanitized runs within each version:

- Old SHA-256:
  `bffd310bcf937a345c9c22c57b3d7bf566eea2dc95176001d93e8b7355303e00`.
- Selected SHA-256:
  `fbe336f1b8ed40c16721a5b3ed26f6659a4552c5f0884ab77ef12c89461512f6`.

All 27 staged input roles (166,354 bytes) matched before and after the observation.
The run stderr streams were empty; compilation had existing warnings.
Leak detection was disabled, so leak behavior was not assessed. The intact
copy-crossing behavior and earlier hard zero-count refusal remained valid.
This direct public-decoder result is not a full native Windows, product
extraction, fuzzing, commercial rights, security advisory or alert-closure
qualification. The two prior local provenance records remain unchanged.

## Dated local PM2 tree-geometry regression verification

On 2026-12-29, a separate local PM2-only correction was verified against
the exact preimage held from FlitzZip commit
`bed9965e49171fe033d89fc3626a999d583da85b`. The finite queue and child
allocation are checked before the existing tree builder. The generic tree
implementation and other decoders remain unchanged. Representable incomplete
trees and the existing special single-code paths are retained. A geometry
rebuild failure retains the already validated current copy, with no successor;
previous hard invalid-count behavior is unchanged.

Exact source identity (raw SHA-256, with native Git blobs in parentheses):

- Old `lib/pm2_decoder.c`: 14,941 bytes;
  `061338bbca8cc536d9f284749d49d5448b77c091050e2815a2111d5d66a6ad65`
  (`97d074f8eb374706832600a17860daa53fad16ab`).
- Selected `lib/pm2_decoder.c`: 16,433 bytes;
  `945f9e97d32b9094149e5121d6d298ab42f2053312025ff94337384bf0cb01e3`
  (`3429ea9f2f3b47e2fa23a64571b718dd42305100`).
- Selected regression file: 71,317 bytes;
  `2f157b0582540a763d924902aef7559b676a2e10b84ab9b0deb0286245b8788c`
  (`4689c94a3fdda81a9fffd880cbc9f5aa30f2f77d`).

A direct public-decoder probe was generated from the five retained and six
new regressions in
[`tests/cpp/test_lha_compat.cpp`](../../tests/cpp/test_lha_compat.cpp).
The controls are invented bounded in-memory field sequences, not upstream
malformed files. Each ordinary and AddressSanitizer/UndefinedBehaviorSanitizer
arm compiled 13 C and one C++ translation units. All 56 compilations and
four links completed. The old implementation passed six of eleven tests
(return code 78); the selected implementation passed all eleven (return
code 0). Exact bounded result hashes were identical between ordinary and
sanitized runs within each version:

- Old 194 bytes: `4986fcf4c7e9c3f0e217e64c653acba2215058a2a99f935c884f560be83505d1`.
- Selected 195 bytes: `4963b6d8b20c173df1c0e06ec7283219f3fb2ec4615451338040ad11e3dc0f59`.

All 29 staged input roles (316,524 bytes) matched before and after the
observation. Test and link stderr were empty; compilation retained the
existing common C helper warnings with only path-dependent diagnostic
differences. The selected rebuild retained exactly 1,200 previously validated
copy bytes rather than the old 1,400-byte output. This is a direct portable
source regression result, not a full native Windows, product extraction,
leak, CVE, security advisory or alert-closure qualification. Existing ISC
copyright and permission notices and prior advisory provenance are unchanged.

## Dated local LH-new tree-geometry and length regression verification

On 2026-12-29, a separate local correction to the shared LH-new decoder
template was verified against the exact preimage held from FlitzZip commit
`d52d1dd55d1316e997969cfbb0a74691a453b368`. The finite pending-node queue
and fixed child storage are checked before the existing tree builder for
the temporary, code and offset tables. Extended lengths that cannot fit in
the existing byte-sized length representation are rejected before narrowing.
Representable complete and incomplete trees, unused lengths and special
single-code paths retain their existing interpretation. This change is
limited to the LH-new template; the generic builder, PM2 and other
decoders are unchanged in this correction.

Exact source identity (raw SHA-256, with native Git blobs in parentheses):

- Old `lib/lh_new_decoder_template.h`: 13,089 bytes;
  `9070d44e1e6514c6887fb9aacc267fface427b370aabac8267e08fe3765c3f9b`
  (`9c6ef6f49d6c5a1a425e19361f6ee1ef72311314`).
- Selected `lib/lh_new_decoder_template.h`: 14,322 bytes;
  `95939ff8070144e03984d1eb1375642c2700080fc9ad45bd8d3fb52de6cd2d27`
  (`7d5b99b7f3753f0ddc4f86dd869c4cc4de9c30c0`).
- Selected regression file: 80,410 bytes;
  `953b473b002b93f9d34458c7cc6661fbb309c6a0226c4c29a50154572374c4f3`
  (`6dfa3ff9e718863dc26c4b712b13c5023befb397`).

A direct public-decoder probe was generated from the six newly authored
regressions in
[`tests/cpp/test_lha_compat.cpp`](../../tests/cpp/test_lha_compat.cpp),
not from upstream malformed files. This is not the full product test binary.
Nineteen invented field sequences per method were observed with two input
chunk sizes for each of the six public methods `-lh4-`, `-lh5-`, `-lh6-`,
`-lh7-`, `-lhx-` and `-lk7-`: 228 exact decoded-output observations per arm.
Each ordinary and AddressSanitizer/UndefinedBehaviorSanitizer arm compiled
13 C and one C++ translation units from its respective lane-specific held
source tree. All 56 compilations and four links completed. The old
implementation passed one of six tests (return code 78); the selected one
passed all six (return code 0). The complete bounded result hashes were
identical between ordinary and sanitized runs within each version:

- Old 3,838 bytes: `f3fb4a774aca298c3065bebe3e11d57a17a71a935cf1818506b588785cc9ef11`.
- Selected 3,478 bytes: `aed02af0dc705f34a0e372db558301d841b4b5c73e095188c67738f02ffb3c3f`.

All 54 staged input roles (553,554 bytes) matched before and after the
observation. Test and link stderr were empty; compilation retained the
same 41 inherited warnings per arm after normalizing only the lane path.
The later malformed block retains the prior successfully decoded literal,
without producing the malformed block's successor literal. This direct
portable regression evidence does not establish native Windows extraction,
leak behavior, a general memory-safety claim, a CVE fix, or alert closure.
The existing ISC copyright and permission block in the modified template
and the existing component license, notice inventory and separate advisory
provenance are unchanged.
