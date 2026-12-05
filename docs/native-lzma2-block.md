# FLZIP version 13: bounded raw LZMA2 blocks

The explicit maximum CPU portfolio adds a complementary ordinary
compression method to the previous structured/ordinary choices.
The default writer, CPU maximum alone and CPU structured alone or
combined with CPU maximum retain their existing policy and wire.

## Wire contract

Kind 15 (`CpuLzma2`) first appears in version 13. The existing
18-byte outer descriptor has a zero fill byte, decoded extent
4 KiB–8 MiB, a dense member-relative payload offset and an encoded
extent strictly between two bytes and the decoded extent. The first
payload byte is the standard raw LZMA2 dictionary property P,
followed by exactly one raw LZMA2 stream, including its end marker.
There is no .7z, XZ or LZMA-Alone container, no extra record lengths,
no external dictionary, no cross-block state and no nested FLZIP
method.

Property P is at most 22. Its dictionary bytes are

```text
(2 | (P & 1)) << (floor(P / 2) + 11)
```

and cannot exceed the smallest power of two covering the decoded
block. The fixed property is checked during native header admission.
The pinned SDK one-call LZMA2 decoder must consume every raw
stream byte, produce the exact descriptor output length and
finish with the end marker, using a separately bounded allocator.
File CRC-32 covers the complete reconstructed original bytes.
Python's standard-library raw LZMA2 decoder provides independent
fixture and corpus readback.

The existing [FLZIP index and footer](native-flzip-format.md)
require at least version 13 when this method is selected. An older
reader rejects that required version. When no LZMA2 candidate wins, the existing portfolio retains earlier
native bytes and minimum version. The separate
[density profile](native-ppmd-block.md) can additionally select PPMd.

## Explicit CPU portfolio

`--force-cpu --cpu-portfolio` includes the current combined
CPU maximum and CPU structured profile, at the requested base
effort (default nine), then trials three independent raw LZMA2
efforts on ordinary blocks of at least 4 KiB:

| Trial | SDK level | Fast bytes | Match cycles |
| --- | ---: | --- | --- |
| 1 | 6 | SDK default | SDK default |
| 2 | 9 | SDK default | SDK default |
| 3 | 9 | 273 | 512 |

The exact source length reduces the dictionary, whose upper
bound is the covering power of two, at most 8 MiB. All three
trials run single-threaded in an exclusive encoder handle,
with one solid LZMA2 stream within that independent block.
Full source-sized output trial capacity is retained: a tight
SDK destination can change its compressed-versus-literal
subblock policy, so it is not used as a ratio heuristic.

Only a complete property-prefixed payload strictly smaller
than the previous native winner replaces it. The previous
native ordinary and structured choices retain their original
tie ordering. Fill, cheap exact/sparse motifs and short
Deflate tails bypass the added candidate trials. The selected
block method, not the requested creation flag, determines
the minimum archive version and exact reader path.

This profile is intentionally high effort. It can be considerably
slower than a standard or practical structured archive. Use the
simpler profiles for latency-sensitive work. The additional
LZMA2 candidate complements structured data; it does not override
a smaller exact structured winner.

## Memory, cancellation and dependency ownership

The pinned SDK encoder uses a hard live-allocation ceiling of
24 times the admitted dictionary plus 8 MiB, through the existing
bounded SDK allocator. Before pipeline allocation the worker
estimate adds this ceiling, three source extents and 1 MiB
for simultaneous candidate buffers and bookkeeping to the
ordinary and structured workspace allowances. Decode adds
5 MiB per active CPU LZMA2 worker, including the 4 MiB hard
SDK allocation limit. The decoder uses the already admitted
output as its decoded dictionary rather than allocating
another full-size data buffer. The normal aggregate host-RAM
and worker/queue policy remains in effect.

The encoder initializes the pinned match-finder dispatch once
and owns its handle during the serial trial sequence. A borrowed
progress checkpoint runs between complete trials and at SDK
progress boundaries; callback exceptions are captured and
returned as the SDK progress status before rethrowing in C++.
No exception crosses the C interface and no incomplete frame
is published.

The build extracts only the explicitly enumerated encoder and
header members of the existing SHA-256-pinned LZMA SDK 26.06
source archive. It verifies each member's original bytes
before compiling the four original C encoder translation
units in single-threaded mode. The original SDK decoder
and CPU-architecture target remain the only definition
of their existing symbols. The C++ wrapper is the sole
new SDK owner; only the existing SDK license applies.
No command-line SDK tool, external runtime or DLL is introduced.

[Native candidate evidence and remaining gates](development/alternate-ordinary-codec-research.md)
