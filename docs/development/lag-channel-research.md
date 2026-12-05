# Independent CPU lag and channel-plane research

## Motivation and explicit limits

The [November 16, 2026 GPX preprint revision](https://arxiv.org/abs/2610.02236v5)
reports that interleaved 16-bit waveforms can defeat ordinary unit-lag
differencing and byte shuffling. Its GPU-specific conditional byte-bank
coder and CUDA lag screen are not adopted or qualified here. This is
a separate reversible CPU hypothesis using the already supported
compression framing and exact native selection. The existing decimal
transform already supports up to 16 interleaved columns, but the general
numeric byte- and bit-plane predictors use unit lag.

The [2026 AIT Data Compression Challenge](https://arxiv.org/abs/2606.17712)
and [published leaderboard](https://aitdcc.github.io/) reinforce the need
for bounded memory, hidden or independent test data and a Pareto view
of size and both encode/decode cost. No upstream model, algorithm code,
GPU path or leaderboard result is copied into FlitzZip.

## Fixed natural-byte cohort

The [BIDMC PPG and Respiration Dataset 1.0.0](https://doi.org/10.13026/C2208R)
(Pimentel, Johnson, Charlton and Clifton, 2018) provides 53 original
public waveform files with publisher SHA-256 receipts. The
[dataset and original research citation](https://physionet.org/content/bidmc/1.0.0/),
[ODC-BY 1.0 license](https://physionet.org/content/bidmc/view-license/1.0.0/)
and [PhysioNet repository citation](https://doi.org/10.1038/s44360-026-00096-z)
were read directly. See the
[restricted local benchmark scope](../benchmark-permissions.md#corpora-and-published-material).
Acquire only the public waveform `.dat` files and the checksum manifest;
no clinical or subject metadata. All source and intermediate payloads
remain in bounded RAM as inert bytes. Do not interpret signals,
reidentify participants or publish payloads.

Use all 53 files, preserving original bytes and names; fix files
01–08 as an exploratory set and 09–53 as the remaining evaluation set.
Record both sets and every adverse result, with no claim that a public
corpus is a truly hidden test. Compare against the earlier independent
numeric, general and opaque controls to avoid a waveform-only claim.
No source payload has been acquired for this study yet.

## Candidate contract and staged acceptance

1. Layout whole little-endian words of width two, four or eight into
   complete rows of a lag of 1–32 words. Keep a partial row and trailing
   bytes exactly unchanged. Predict each channel independently using
   modular unsigned subtraction plus zigzag, or bitwise XOR. Interleave
   no external type metadata: transpose the residual words to channel
   order and then to byte planes. The inverse reconstructs every word
   exactly without floating-point interpretation. Test all widths,
   modes, lag boundaries and partial rows before any compression trial.
2. Evaluate actual checksummed Zstd frames at the same effort and
   compare against existing unit-lag and native structured candidates.
   Include the candidate's complete explicit lag and subtype overhead.
   Use the exploratory set to compare a broad lag/mode sweep with
   a cheap, distributed residual-width screen. An initial screen
   uses five deterministic 512-word windows, requires a mean gain of
   at least 0.5 residual bits over unit lag and improvement greater
   than 0.25 bits in a majority of windows. Favor the shortest lag
   within 95% of the strongest measured screen gain. Freeze the
   screen before the remaining 45-file evaluation and keep all results.
3. Check exact independent inverse and full compressed-frame restoration
   for every admitted trial. On the fixed remaining sources, compare
   the complete selected native previous winner including metadata,
   not only sample entropy or transformed payload. Compare one-worker
   verified creation, checksum-only verification and full recovery on
   the ordinary controls as well as the new waveform cases.
4. Only advance if broad exact payload improvement survives the
   independent controls, bounded admission and practical time cost.
   Preserve earlier winners on ties; do not alter default mode, require
   a trained model or expand a previous payload. A new subtype needs
   explicit version-aware native readback, independent decoder,
   source-sized memory admission and exact previous-wire replay.
   Physical Windows CPU/GPU qualification remains deferred.

This study is intentionally separate from physiology or GPU research;
it evaluates lossless compression of original bytes only.
