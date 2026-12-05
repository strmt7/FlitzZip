# FLZIP versions 12 and 15: exact structured CPU blocks

This method is an explicit CPU creation option, not a new standard
compression default. Its reader is independent of the creation policy.
The [native format contract](native-flzip-format.md) defines the enclosing
index, block descriptor, file CRC and footer.

## Outer descriptor and admission

Kind 14, `CpuStructured`, first appears in version 12. Its 18-byte
descriptor is unchanged: fill byte zero, decoded extent 4 KiB–8 MiB,
dense payload offset and a stored extent strictly between two bytes and
the decoded extent. The payload starts with a one-byte subtype and one-byte
word width. There are no extra lengths for the outer block. All subsequent
multibyte wire integers and numeric words are little-endian.

| Subtype | Width (bytes) | Body |
| --- | --- | --- |
| 2 | 2, 4, 8 | Byte-plane permutation |
| 3 | 2, 4, 8 | Zigzag modular delta, then byte planes |
| 4 | 2, 4, 8 | Modular XOR predictor, then byte planes |
| 5 | 2, 4, 8 | Bit-plane permutation |
| 6 | 2, 4, 8 | Zigzag modular delta, then bit planes |
| 7 | 2, 4, 8 | XOR predictor, then bit planes |
| 8 | 4, 8 | Decimal integer representation and original exceptional IEEE words |
| 9 | 0 | Literal column streams, optional exact lexical integers |
| 10 | 2, 4, 8 | Exact palette token stream and original-order residual words |
| 11 | 0 | Byte marker skeleton and grouped digit codes |
| 12 | 2 | Channel-lag byte and complete modular delta/zigzag byte-plane frame (version 15) |

Subtypes 0 and 1 from the scratch research format are not valid here.
The native outer method never contains a nested FLZIP block. The encoder
emits complete independent Zstandard frames with content size and checksum;
each decoder consumes exactly the declared frame and produces the expected
intermediate or output extent. Empty streams have no frame. File CRC-32
covers the reconstructed original bytes in block order. There are no
external dictionaries, learned weights, inference on read, or lossy modes.

## Numeric coordinates (subtypes 2–7)

For decoded length N and width W, use R = floor(N/W) words for
byte planes, or R = 8 floor(N/(8W)) words for bit planes. The remainder
starts at R*W and is copied without prediction or permutation.
The body is one Zstandard frame decoding exactly N bytes.

Byte p from word i is placed at p*R+i. For bit planes, original
word bit p (least-significant bit first) at word i becomes bit
i mod 8 in byte p*(R/8)+floor(i/8). Prediction precedes the plane
permutation, with previous word initially zero. XOR uses the preceding
original word. Delta subtracts that word modulo 2^(8W) and zigzag
encodes the resulting signed two's-complement value at width W.
Inverse reconstruction adds the inverse-zigzag delta modulo the same
word size, or XORs the preceding reconstructed word.

## Decimal representation (subtype 8)

The sole frame yields an intermediate strictly smaller than N. Its
seven-byte header is scale (1), integer width I (1), channel lag L
(1), and exceptional word count (4). Scale is 0–6, I is 1, 2, 4
or 8, and L is 1–16. Let R = floor(N/W). The next R*I bytes
store signed integer codes. The complete rows of L integer codes
are grouped by channel; each channel applies width-modular zigzag
delta and byte planes. The incomplete channel row is stored in its
original integer-code order without prediction.

If the exception count is nonzero, a ceil(R/8)-byte bitmap
follows the integers, least-significant bit for the first word,
then the exceptional original W-byte IEEE words in position
order. Otherwise both exception fields are absent. The final N mod W
original tail bytes are unchanged. Recover ordinary codes as
the signed integer divided by 10^scale using binary64 arithmetic,
converted to the recorded binary32 or binary64 word width with
round-to-nearest. Restore each marked position from its exact bits,
so signed zero, nonfinite payloads and values not exactly recoverable
by this conversion can retain their original encodings. The writer
verifies the reconstruction before deciding that an ordinary code
is eligible; no approximate comparison is used.

## Literal columns (subtype 9)

A ten-byte layout is delimiter (1), field count F (1), total
row count R (4), regular row count Q (4). Delimiters are semicolon,
comma, horizontal tab and vertical bar. F is 2–32, R is at most
500,000, R*F at most 3,000,000, and Q is positive, at least
90% of R. Source rows and tokens use LF separation; CR bytes,
empty fields and irregular rows are not normalized.

Exactly F+2 streams follow: the regular-row bitmap, irregular
literal rows, then one stream for each column in its original order.
Every stream starts with kind (1), original literal extent (4),
intermediate extent (4), stored frame extent (4). Kind 0 means
ordinary bytes, with equal literal and intermediate extents.
Kinds 1 and 2 are fixed-scale and mixed-scale lexical columns;
they are allowed only for the F columns and require a smaller
positive intermediate. Decode each nonempty frame to the declared
intermediate, and require its reconstructed literal extent. Bitmap
is absent for R=Q, otherwise ceil(R/8) bytes with a set bit for
each regular row. An irregular row consumes the next irregular
token; a regular row consumes one token from each column and
inserts the original delimiter. Rejoin the R rows with LF.

A lexical intermediate starts with base scale S (1), signed code
width I (1) and exception count (4), followed by Q*I bytes of
width-modular zigzag delta byte planes, as for subtype 3.
Mixed-scale records then have Q original-scale bytes, each ≤S;
fixed-scale records use S for every code. If exceptions are
present, a ceil(Q/8)-byte bitmap and the LF-separated original
exception tokens follow. Exception positions consume literal
tokens. Otherwise divide the signed integer exactly by
10^(S-original_scale), then spell the signed decimal value with
the recorded original scale: no plus sign or redundant leading
integer zeros, a dot only when scale is nonzero, and exactly
the required number of fractional digits including zeros.
Any original spelling not reproduced exactly is a literal
exception. All streams must be consumed with the exact counts
and original extents.

## Palette words (subtype 10)

The eleven-byte header is palette count C (1), token layout (1),
residual transform (1), token frame extent (4), residual frame
extent (4). C is 1–16. Then follow C original W-byte palette
words, the token frame, optional residual frame, and N mod W
literal tail bytes. Token zero selects the next residual word;
tokens 1–C select palette entries in their serialized order.
For R=floor(N/W), layout 0 has R byte tokens. Layout 1 packs
bit_length(C) token bit planes of ceil(R/8) bytes each, using
the same least-significant-bit ordering as subtype 5 and
zero-padding incomplete groups. Count zero tokens to determine
the residual decoded extent. Residual transforms are numeric
mode 5 (delta bit planes) or 6 (XOR bit planes), corresponding
to outer subtypes 6 and 7. An empty residual has no frame.
Restore words in token order and append the literal tail.

## Marker digits (subtype 11)

The 39-byte header consists of grouping plan (1), run count (4),
decoded skeleton extent (4), decoded numeric extent (4),
stored skeleton frame extent (4), stored numeric frame extent (4),
and 18 distinct marker bytes in digit-width order.
Exactly two positive frames follow, first skeleton then numeric.
Each decoded stream is bounded by N. The run count is
32–2,000,000 and cannot exceed either decoded stream size.

Each marker byte at index d-1 replaces an exact d-digit ASCII
run, 1≤d≤18; markers are absent from the original source.
Original spelling retains leading zeroes and punctuation.
Integer storage width I is 1 for d≤2, 2 for d≤4, 4 for d≤9,
otherwise 8. The skeleton alone determines every numeric lane
and its order. Plans 0 and 1 use group d-1, plan 2 groups by
width 1, 2, 4, 8 in ascending order. For plans 0 and 1 hash
the last at most 12 bytes of the literal gap since the
previous marker. For plan 2 hash the last at most 12 bytes
of the complete skeleton prefix before this marker.
Bucket is zlib CRC-32 of those bytes AND 1023. Lane index is
group*1024+bucket. Concatenate lanes in ascending index;
within a lane preserve encounter order. Plan 0 uses
width-modular delta byte planes; plans 1 and 2 use
width-modular delta bit planes, with the same incomplete
group convention as subtypes 3 and 6. Each lane resets
prediction. Reconstruction walks the original skeleton,
replacing the markers by the next lane integer rendered
as exactly d decimal digits, zero-padded on the left.
The recomputed run count, numeric extent and reconstructed
original extent must match the metadata.

## Channel-lag integer words (subtype 12, version 15)

This native-only compact extension uses a one-byte lag L (2–32)
after the subtype and fixed width-two byte, followed by one
complete independent checksummed Zstandard frame. It requires
version 15; earlier subtypes 2–11 retain their version-12 floor.
The top-level method and descriptor are unchanged. Prefix
inspection needs only the original subtype/width bytes to determine
the version requirement; the decoder admits the lag before inversion.

For decoded extent N, let R = floor(N/(2L)) and M = R*L.
Interpret the first 2M bytes as complete rows of L little-endian
unsigned 16-bit words. For each channel independently, start
its previous word at zero, subtract the previous word modulo
2^16 and zigzag the resulting signed two's-complement difference.
The transformed word ordinal for row r, channel c is c*R+r.
Store the low byte plane of all M residuals, then the high byte
plane. Copy the remaining N-2M original bytes in place without
prediction. The frame decodes to exactly N intermediate bytes.
Invert the zigzag delta and add modulo 2^16 along each channel;
no floating interpretation, file-type hint or data inference
is needed during decoding.

The native writer first retains its actual ordinary/structured
winner. The lag complement runs only for Raw/Zstd or simple
numeric subtypes 2–7, never replacing an already selected
specialized decimal, literal, palette or marker family. Five
distributed samples of 512 words estimate relative modular
residual bit widths for lags 1–32. A non-unit candidate needs
a mean gain of at least 0.5 bits and a gain greater than 0.25
bits in at least three samples; choose the shortest lag within
95% of the strongest admitted gain.

Large sources additionally trial three complete row-aligned
samples of at most 32 KiB at the actual base effort. At least
two sample ratios must be at most 95% of the actual incumbent
ratio; the aggregate must be at most 115%, allowing one
atypical header window. A source no larger than those three
samples can take the bounded direct full trial. The complete
native payload must save at least 3% against the actual incumbent.
The native writer retains the earlier bytes otherwise. These
trials share the existing exact frame, transform and inverse
scratch owners. The standalone FZC1 research policy set is
unchanged. [Frozen research and matched controls](development/lag-channel-research.md).

## Product profiles and workspace

`--force-cpu --cpu-structured` uses the sampled adaptive
portfolio at the normal explicit base effort (default five).
`--force-cpu --cpu-structured --cpu-maximum` uses the exhaustive
structured portfolio and existing high ordinary levels 19/22
(default base effort nine). Both keep the actual previous native
ordinary winner on ties or losses, including all descriptor
and payload bytes. Fill, proven small sparse/exact motifs and
short Deflate tails do not run structured trials. Version 12
is emitted only when a new method wins; otherwise the existing
minimum version and exact bytes are retained.

Encoding admits ordinary CPU context/trial memory plus an extra
32 times the largest eligible block and 8 MiB fixed scratch
plus the pinned Zstandard one-shot encoder/decoder context
estimates. Candidates run serially. The multiplier accounts
for simultaneous transform and trial buffers, retained winner,
column streams, lexical codes, palette partitions, marker
lanes and vector allocation replacement. Structured decode
admits twelve times the possible structured decoded bytes
per window plus 8 MiB fixed scratch and the pinned one-shot
decoder context per active structured worker. Disjoint worker
ranges bound retained inverse scratch by the window, not
the entire archive. These are conservative admission estimates,
not guarantees against unrelated memory consumption. The normal
80% host RAM target and queue/worker limits remain in effect.

The product core owns the reusable implementation in
`src/core/structured`. Both optional research executables
link this owner and do not publish release artifacts. The
ordinary product test suite executes the shared exact
coordinate and subtype contracts; the standard-library
native interoperability fixture independently decodes a
real numeric method-14 archive. The optional
`tools.research.native_structured_readback` uses the independent
NumPy/Zstandard scratch subtype reader to check all observed
native subtype payloads against their original source.
