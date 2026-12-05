# FLZIP version 14: bounded PPMd7z context-model blocks

The explicit `--force-cpu --cpu-density` adds a complementary
probabilistic context-model candidate after the existing ordinary,
structured and LZMA2 selections. It preserves the preceding
`--cpu-portfolio` profile, ordinary CPU and practical structured
creation. Select density when smaller archives matter more than
fast verification and restoration.

## Exact independent block contract

Kind 16 (`CpuPpmd`) first appears in version 14. The existing
18-byte native block descriptor carries the decoded extent and
complete encoded payload size. The fill field is zero; the
decoded extent is 4 KiB through 8 MiB inclusive, and the encoded
size is at least six bytes and strictly smaller than the original.

The first payload byte is the recorded model order, one of
6, 8, 10 or 12. Every remaining byte belongs to exactly one
complete raw PPMd7z range stream (PPMdH with the 7z range coder)
from the pinned LZMA SDK 26.06. As specified by the official 7z
encoder, no end marker is emitted. The exact enclosing decoded
length determines its symbol count. The reader must consume the
complete input, produce exactly that count and finish with the
range decoder's code equal to zero.

| Decoded extent | Model memory |
| --- | ---: |
| 4 KiB through 512 KiB | 4 MiB |
| Above 512 KiB through 2 MiB | 16 MiB |
| Above 2 MiB through 8 MiB | 64 MiB |

The model tier is immutable wire semantics derived from the
decoded extent, not an additional stored property. Each frame
starts with a fresh model. Version 14 is required only when
kind 16 is selected; previous versions remain readable and
an archive retaining its earlier winner needs no version change.

## Selection and resource admission

The explicit density profile first retains the actual earlier
native payload winner. A fixed text-likeness test examines eight
distributed 1 KiB windows and admits the PPMd model only when at
least 85% of sampled bytes are ASCII printable or tab, carriage
return or newline. The test is based on bytes, not file names or
declared text formats. It deliberately skips opaque/binary and
some non-ASCII text; the existing methods continue to cover them.

The candidate trials use orders 6, 8, 10 and 12 with the model
tier above. Each exact range stream is written into a borrowed
space bounded by the current strictly smaller payload ceiling.
Since emitted range bytes cannot shrink, a trial exceeding that
ceiling stops at the next 64 KiB source checkpoint without
publishing a partial frame. A complete flushed smaller candidate
can replace the incumbent; ties retain the earlier result.

The existing bounded SDK allocator admits model memory plus
1 MiB fixed ownership overhead per worker. The encode estimate includes two source extents for the trial and
winning payload. LZMA2 and PPMd transient model owners execute
sequentially; only their maximum allowance is required beyond
the already-admitted incumbent payload. Across all eligible
extents the existing LZMA2 encode bound dominates. Decode
similarly charges the larger independent SDK model allowance
per active worker in addition to retained structured state. Runtime
allocation is exclusive to one model owner;
the global admitted host-memory target and worker limits remain
in effect. Cooperative encode checkpoints execute outside the
SDK's C interface.

## Readback and provenance

The native CPU checksum-only and full materialization paths share
the same PPMd decoder. Exact nearby equal compressed frames can
reuse completed CRCs or decoded output within the same worker
range under the existing bounded two-result policy. The enclosing
file CRC remains compatible with all earlier native versions.

The build imports the original `C/Ppmd7Enc.c` and the two
required original PPMd headers from the existing SHA-256-pinned
LZMA SDK 26.06 archive, verifying all selected members. The
existing production decoder supplies its model and inverse
symbols. The SDK is public domain, including Dmitry Shkarin's
PPMdH and Igor Pavlov's 7z range coder implementation. No new
runtime dependency, copied corpus bytes or sample executable is
added.

The standard-library interop fixture compares the complete
native payload to the exact independent pinned SDK frame and
independently assembles its outer wire. The optional
`tools.research.native_structured_readback` accepts an explicit
`--ppmd-library` path for a separate libarchive diagnostic
decoder: it wraps the original order and extent-derived model
in a valid one-file 7z container and independently restores
the original bytes. This is not an installed archive backend.

[Candidate evidence and remaining practical gates](development/alternate-ordinary-codec-research.md)
