/* Original private regression: compile the exact CVE backport helpers from the
 * generated decoder, never export them from the product DLL. Synthetic bytes
 * and pointers all belong to this isolated process. */
#include <stdlib.h>

static int padding_is_exact(const BYTE* bytes, size_t extent, size_t start)
{
    size_t i;
    for (i = 0; i < extent; ++i) {
        BYTE const expected = (BYTE)((i >= start && i - start < WILDCOPY_OVERLENGTH) ? 0 : 0xA5);
        if (bytes[i] != expected) return 0;
    }
    return 1;
}

static int continuity_case(ZSTD_DCtx* dctx, BYTE* bytes, size_t prefix, size_t external,
                           U64 decoded, size_t window, size_t dstSize, int frame, size_t expected)
{
    dctx->prefixStart = bytes + 160;
    dctx->virtualStart = bytes + 160 - external;
    dctx->previousDstEnd = bytes + 160 + prefix;
    dctx->dictEnd = bytes + 24;
    dctx->decodedSize = decoded;
    dctx->fParams.windowSize = window;
    dctx->isFrameDecompression = frame;
    flitzzip_probe_continuity(dctx, dctx->previousDstEnd, dstSize);
    return dctx->prefixStart == bytes + 160 &&
           dctx->virtualStart == bytes + 160 - expected &&
           dctx->previousDstEnd == bytes + 160 + prefix && dctx->dictEnd == bytes + 24;
}

/* Return the number of independently checked synthetic controls. A failing
 * condition cannot be counted; the C++ test requires the complete roster. */
unsigned flitzzip_zstd_cve_2026_124851_probe(void)
{
    unsigned passed = 0;
    BYTE output[96];
    BYTE arena[384] = {0};
    ZSTD_DCtx* const dctx = (ZSTD_DCtx*)calloc(1, sizeof(ZSTD_DCtx));
    if (!dctx) return 0;

    ZSTD_memset(dctx->litExtraBuffer, 0xA5, sizeof(dctx->litExtraBuffer));
    dctx->litBufferLocation = ZSTD_not_in_dst;
    dctx->litBuffer = dctx->litExtraBuffer;
    dctx->litBufferEnd = dctx->litExtraBuffer + 13;
    ZSTD_zeroLiteralsBufferPadding(dctx, 13);
    passed += (unsigned)padding_is_exact(dctx->litExtraBuffer, sizeof(dctx->litExtraBuffer), 13);

    ZSTD_memset(output, 0xA5, sizeof(output));
    dctx->litBufferLocation = ZSTD_in_dst;
    dctx->litBuffer = output + 8;
    dctx->litBufferEnd = output + 21;
    ZSTD_zeroLiteralsBufferPadding(dctx, 13);
    passed += (unsigned)padding_is_exact(output, sizeof(output), 21);

    ZSTD_memset(output, 0xA5, sizeof(output));
    ZSTD_memset(dctx->litExtraBuffer, 0xA5, sizeof(dctx->litExtraBuffer));
    dctx->litBufferLocation = ZSTD_split;
    dctx->litBuffer = output + 8;
    dctx->litBufferEnd = output + 25;
    ZSTD_zeroLiteralsBufferPadding(dctx, ZSTD_LITBUFFEREXTRASIZE + 17);
    passed += (unsigned)(padding_is_exact(output, sizeof(output), 25) &&
                         padding_is_exact(dctx->litExtraBuffer, sizeof(dctx->litExtraBuffer),
                                          ZSTD_LITBUFFEREXTRASIZE));

    ZSTD_memset(dctx->litExtraBuffer, 0xA5, sizeof(dctx->litExtraBuffer));
    dctx->litBufferLocation = ZSTD_not_in_dst;
    dctx->litBuffer = dctx->litExtraBuffer;
    dctx->litBufferEnd = dctx->litExtraBuffer;
    ZSTD_zeroLiteralsBufferPadding(dctx, 0);
    passed += (unsigned)padding_is_exact(dctx->litExtraBuffer, sizeof(dctx->litExtraBuffer), 0);

    passed += (unsigned)continuity_case(dctx, arena, 64, 96, 128, 128, 1, 1, 64);
    passed += (unsigned)continuity_case(dctx, arena, 128, 96, 128, 128, 1, 1, 0);
    passed += (unsigned)continuity_case(dctx, arena, 160, 96, 129, 128, 1, 1, 0);
    passed += (unsigned)continuity_case(dctx, arena, 64, 32, 128, 128, 1, 1, 32);
    passed += (unsigned)continuity_case(dctx, arena, 64, 96, 127, 128, 1, 1, 96);
    passed += (unsigned)continuity_case(dctx, arena, 64, 96, 0, 128, 1, 1, 96);
    passed += (unsigned)continuity_case(dctx, arena, 64, 96, 128, 128, 0, 1, 96);
    passed += (unsigned)continuity_case(dctx, arena, 64, 96, 128, 128, 1, 0, 96);

    dctx->prefixStart = arena + 32;
    dctx->previousDstEnd = arena + 128;
    dctx->virtualStart = arena + 16;
    dctx->dictEnd = arena + 8;
    dctx->decodedSize = 64;
    dctx->fParams.windowSize = 64;
    dctx->isFrameDecompression = 1;
    flitzzip_probe_continuity(dctx, arena + 256, 1);
    passed += (unsigned)(dctx->dictEnd == arena + 128 && dctx->prefixStart == arena + 256 &&
                         dctx->previousDstEnd == arena + 256 && dctx->virtualStart == arena + 192);
    free(dctx);
    return passed;
}
