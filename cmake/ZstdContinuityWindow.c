/* CVE-2026-124851: upstream 0c9d297531a9f15a717ff24604afc0843b3b1427.
 * Copyright (c) Meta Platforms, Inc. and affiliates. BSD/GPLv2 dual license.
 * The enclosing generated source retains the upstream notice. */
ZSTD_ALLOW_POINTER_OVERFLOW_ATTR
void ZSTD_checkContinuity(ZSTD_DCtx* dctx, const void* dst, size_t dstSize)
{
    if (dst != dctx->previousDstEnd && dstSize > 0) {   /* not contiguous */
        dctx->dictEnd = dctx->previousDstEnd;
        dctx->virtualStart = (const char*)dst - ((const char*)(dctx->previousDstEnd) - (const char*)(dctx->prefixStart));
        dctx->prefixStart = dst;
        dctx->previousDstEnd = dst;
    }
    /* The external dictionary and current prefix share the frame window.
     * As the prefix grows after a wrap, retaining a full external window
     * could let corrupt offsets alias the destination and expose stale literals.
     * decodedSize > 0 ensures the frame header has initialized windowSize.
     * Only kicks in after decoding windowSize bytes because the entire dictionary is
     * valid as long as a single byte of the dictionary is in the window.
     */
    if (dstSize > 0 && dctx->isFrameDecompression && dctx->decodedSize > 0 && dctx->decodedSize >= dctx->fParams.windowSize) {
        size_t const prefixSize = (size_t)((const char*)dctx->previousDstEnd - (const char*)dctx->prefixStart);
        size_t const extDictSize = (size_t)((const char*)dctx->prefixStart - (const char*)dctx->virtualStart);
        U64 const maxExtDictSize = prefixSize < dctx->fParams.windowSize ? dctx->fParams.windowSize - prefixSize : 0;
        dctx->virtualStart = (const char*)dctx->prefixStart - (size_t)MIN((U64)extDictSize, maxExtDictSize);
    }
}
