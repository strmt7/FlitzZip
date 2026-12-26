// Original maintained standalone inbox Cabinet interoperability test. It
// links only documented stock Cabinet and CNG, not the current wimlib runtime.
// The compact fixture reconstructs exactly the earlier authored classic WIM
// observation: two independent compressed windows and one generated stored window.
#include "wim/wim_cabinet_codec.hpp"
#include "wim_cabinet_xpress_fixture.hpp"

#include "wim_ingress.hpp"
#include "wim_legacy_sha1.hpp"

#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <stdexcept>
#include <vector>

namespace {
namespace w = flitz::research::wim;
namespace c = flitzzip::wim_detail;
using Bytes = std::vector<w::Byte>;

// The previously authored exact fixture is shared with the separate
// streamed extraction candidate's native test, without changing this
// standalone stock decoder or its no-wimlib link graph.
namespace fixture = flitz::research::wim_cabinet_fixture;
using fixture::fixture_sha256;
using fixture::independent_archive;
using fixture::independent_expected;
using fixture::kLogicalStrong;
using fixture::need;

void verify_stock_xpress_resource(w::View archive, w::View expected) {
    w::Limits limits;
    limits.entries = 2U;
    limits.chunks = 3U;
    limits.total_chunks = 3U;
    limits.logical_resource = 65836U;
    limits.logical_total = 66186U;
    const auto summary = w::parse(archive, limits);
    need(summary.codec == w::Codec::xpress && summary.image_count == 1U && summary.logical_chunk == 32768U &&
             summary.entries.size() == 2U && summary.entries[0].resource == w::Resource{{33514U, 248U}, 248U, 2U} &&
             summary.entries[1].resource == w::Resource{{208U, 33306U}, 65836U, 4U},
         "fixed classic fixture lookup mismatch");
    need(w::legacy_sha1(w::extent(archive, summary.entries[0].resource)) == summary.entries[0].hash,
         "raw metadata legacy consistency");
    const auto chunks =
        w::chunk_plan(archive, summary.entries[1].resource, summary.codec, summary.logical_chunk, limits);
    need(chunks.size() == 3U && chunks[0].stored == w::Range{216U, 267U} && chunks[0].logical == 32768U &&
             chunks[0].compressed && chunks[1].stored == w::Range{483U, 32768U} && chunks[1].logical == 32768U &&
             !chunks[1].compressed && chunks[2].stored == w::Range{33251U, 263U} && chunks[2].logical == 300U &&
             chunks[2].compressed,
         "fixed classic chunk geometry mismatch");
    need(w::legacy_sha1(expected) == summary.entries[1].hash, "independent expected resource legacy consistency");
    Bytes actual;
    actual.reserve(expected.size());
    std::size_t compressed = 0U;
    std::size_t stored = 0U;
    for (const auto& chunk : chunks) {
        const auto packed =
            archive.subspan(static_cast<std::size_t>(chunk.stored.offset), static_cast<std::size_t>(chunk.stored.size));
        need(actual.size() <= expected.size() && chunk.logical <= expected.size() - actual.size(),
             "fixed logical resource extent");
        const auto wanted = expected.subspan(actual.size(), chunk.logical);
        if (chunk.compressed) {
            const auto result = c::decode_cabinet_xpress_chunk(packed, chunk.logical);
            need(result.native_success && result.native_status == ERROR_SUCCESS &&
                     result.reported_bytes == chunk.logical && result.exact_count_bytes.size() == chunk.logical &&
                     std::ranges::equal(result.exact_count_bytes, wanted),
                 "native XPRESS-HUFF exact chunk mismatch");
            actual.insert(actual.end(), result.exact_count_bytes.begin(), result.exact_count_bytes.end());
            ++compressed;
        } else {
            need(packed.size() == chunk.logical && std::ranges::equal(packed, wanted), "stored chunk exact mismatch");
            actual.insert(actual.end(), packed.begin(), packed.end());
            ++stored;
        }
    }
    need(compressed == 2U && stored == 1U && std::ranges::equal(actual, expected) &&
             w::legacy_sha1(actual) == summary.entries[1].hash && fixture_sha256(actual) == kLogicalStrong,
         "native complete resource mismatch");
}

void verify_stock_xpress_refusals(w::View expected) {
    const std::array<w::Byte, 256U> invalid{};
    // Windows may succeed for invalid bytes; do not infer integrity from rc.
    const auto bad = c::decode_cabinet_xpress_chunk(invalid, 300U);
    need(!(bad.native_success && bad.reported_bytes == 300U &&
           std::ranges::equal(bad.exact_count_bytes, expected.last(300U))),
         "invalid codebook matched independent output");
    if (!bad.native_success || bad.reported_bytes != 300U) {
        need(bad.exact_count_bytes.empty(), "failed or partial native output escaped");
    }
    const auto refuses = [](w::View packed, std::size_t logical) {
        need(!c::cabinet_xpress_geometry_allowed(packed.size(), logical), "invalid pure geometry admitted");
        bool held = false;
        try {
            (void)c::decode_cabinet_xpress_chunk(packed, logical);
        } catch (const flitzzip::ArchiveError&) {
            held = true;
        }
        need(held, "invalid geometry admitted");
    };
    refuses(invalid, 0U);
    refuses(invalid, 32769U);
    refuses(w::View(invalid).first(255U), 300U);
    refuses(invalid, invalid.size());
    refuses(invalid, invalid.size() - 1U);
}
}  // namespace

int main() {
    try {
        const auto expected = independent_expected();
        const auto archive = independent_archive(expected);
        verify_stock_xpress_resource(archive, expected);
        verify_stock_xpress_refusals(expected);
        // Known previously valid independent windows recover after the
        // bounded refusal; no decoder state is retained between calls.
        verify_stock_xpress_resource(archive, expected);
        std::puts("FLITZ_WIM_CABINET_STOCK_XPRESS_R1 resources=2 compressed=4 stored=2 logical=131672 "
                  "invalid=1 geometry_refusals=5 exact=YES payload_publication=NO wimlib_link=NO");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "WIM inbox Cabinet XPRESS qualification: %s\n", error.what());
        return 1;
    }
}
