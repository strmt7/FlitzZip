#pragma once

#include "wim_legacy_sha1_stream.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

// Original private, bounded classic resource consistency verifier and
// closed private metadata/data collectors. The digest-only route exposes no
// decoded bytes; either collector returns one complete digest-verified body. No file opens, metadata parsing, output
// path, fallback, wider classic WIM limits or source authentication.
namespace flitz::research::wim {
inline constexpr std::size_t kClassicStreamChunk = 32768U;
inline constexpr std::size_t kClassicStreamOffsetCount = Limits{}.chunks - 1U;
static_assert(kClassicStreamChunk == 32768U && kClassicStreamOffsetCount == 32767U);

struct ClassicResourceScratch {
    std::array<Byte, kLegacyStreamWindow> table{};
    // Exact 32-bit offset snapshot, fixed by the established classic limit.
    // 32767 * 4 bytes, no per-resource dynamic allocation. Each old table
    // word is compared exactly during a second read pass before any decoder.
    std::array<std::uint32_t, kClassicStreamOffsetCount> offsets{};
    std::array<Byte, kClassicStreamChunk> encoded{};
    std::array<Byte, kClassicStreamChunk> decoded{};
};

struct ClassicResourceReceipt {
    Hash digest{};
    std::uint64_t logical{};
    std::uint64_t stored{};
    std::uint64_t chunks{};
    std::uint64_t compressed_chunks{};
    std::uint64_t stored_chunks{};
    std::uint64_t raw_windows{};
    std::uint64_t table_windows_per_pass{};
    friend bool operator==(const ClassicResourceReceipt&, const ClassicResourceReceipt&) = default;
};

namespace classic_stream_detail {
struct Geometry {
    std::size_t count{};
    std::size_t table_bytes{};
    std::uint64_t data_bytes{};
};

inline Geometry geometry(Resource resource, Codec codec, std::uint32_t chunk_size, const Limits& limits) {
    require((codec == Codec::xpress || codec == Codec::lzx) && chunk_size == kClassicStreamChunk,
            "classic stream compression");
    require(resource.logical <= UINT32_MAX, "classic stream large chunk directory held");
    const auto count = UINT64_C(1) + (resource.logical - 1U) / chunk_size;
    require(count <= limits.chunks && count <= limits.total_chunks && count <= kClassicStreamOffsetCount + 1U,
            "classic stream chunk count");
    const auto table_bytes = (count - 1U) * 4U;
    require(table_bytes < resource.stored.size, "classic stream table extent");
    return {static_cast<std::size_t>(count), static_cast<std::size_t>(table_bytes), resource.stored.size - table_bytes};
}

template <class ExactRead, class Checkpoint>
void offset_pass(Resource resource, const Geometry& plan, ClassicResourceScratch& work, ExactRead& read,
                 Checkpoint& checkpoint, bool compare) {
    const auto entries = plan.count - 1U;
    for (std::size_t i = 0U; i < entries;) {
        const auto count = std::min(entries - i, work.table.size() / 4U);
        const auto window = std::span(work.table).first(4U * count);
        checkpoint();
        read(resource.stored.offset + 4U * static_cast<std::uint64_t>(i), window);
        for (std::size_t j = 0U; j < count; ++j) {
            const auto offset = static_cast<std::uint32_t>(get(View(window), 4U * j, 4U));
            if (compare)
                require(work.offsets[i + j] == offset, "classic stream table changed");
            else
                work.offsets[i + j] = offset;
        }
        i += count;
    }
}

template <class Operation>
void visit_geometry(Resource resource, const Geometry& plan, const ClassicResourceScratch& work,
                    Operation&& operation) {
    std::uint64_t prior = 0U;
    std::uint64_t remaining = resource.logical;
    for (std::size_t i = 0U; i < plan.count; ++i) {
        const auto next = i + 1U == plan.count ? plan.data_bytes : static_cast<std::uint64_t>(work.offsets[i]);
        const auto logical = std::min(remaining, static_cast<std::uint64_t>(kClassicStreamChunk));
        require(next > prior && next <= plan.data_bytes && next - prior <= logical,
                "classic stream invalid chunk extent");
        // Source extent was admitted before table reads. Everything added
        // here lies within its stored extent, even at UINT64_MAX boundaries.
        const Chunk chunk{{resource.stored.offset + plan.table_bytes + prior, next - prior},
                          static_cast<std::uint32_t>(logical),
                          next - prior < logical};
        std::invoke(operation, chunk);
        prior = next;
        remaining -= logical;
    }
    require(prior == plan.data_bytes && remaining == 0U, "classic stream chunk terminal");
}
}  // namespace classic_stream_detail

// Trusted synchronous seam: reader writes only the supplied live span and
// returns its exact count; decoder writes only the supplied disjoint complete
// output and returns true for exact success; checkpoint may cancel by throw;
// still_pinned must independently test the same held immutable source/extent.
// Callbacks must not re-enter this operation or mutate its caller scratch,
// source or other live inputs. The bool pin evidence is a caller contract,
// not proof of OS file identity in this private codec-independent function.
// Fixed private metadata collector, never an externally writable sink.
// The only public collector result is returned after complete legacy digest
// and exact ascending byte coverage. No authentication or output path.
inline constexpr std::uint64_t kClassicStreamMetadataMaximum = UINT64_C(16777216);
static_assert(kClassicStreamMetadataMaximum <=
              static_cast<std::uint64_t>((std::numeric_limits<std::ptrdiff_t>::max)()));
struct ClassicVerifiedMetadata {
    std::vector<Byte> body;
    ClassicResourceReceipt receipt;
};
inline constexpr std::uint64_t kClassicStreamDataMaximum = UINT64_C(16777216);
static_assert(kClassicStreamDataMaximum <= static_cast<std::uint64_t>((std::numeric_limits<std::ptrdiff_t>::max)()));
struct ClassicVerifiedData {
    std::vector<Byte> body;
    ClassicResourceReceipt receipt;
};

namespace classic_stream_detail {
class ResourceVerifier final {
  public:
    template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    [[nodiscard]] static ClassicResourceReceipt
    verify(std::uint64_t source_extent, Resource resource, Codec codec, std::uint32_t chunk_size, Hash expected,
           ClassicResourceScratch& work, Reader& reader, Decoder& decoder, Checkpoint& checkpoint,
           PinCheck& still_pinned, const Limits& limits) {
        return run(source_extent, resource, codec, chunk_size, expected, work, reader, decoder, checkpoint,
                   still_pinned, limits, std::nullopt)
            .receipt;
    }

    template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    [[nodiscard]] static ClassicVerifiedMetadata
    collect(std::uint64_t source_extent, Resource resource, Codec codec, std::uint32_t chunk_size, Hash expected,
            ClassicResourceScratch& work, Reader& reader, Decoder& decoder, Checkpoint& checkpoint,
            PinCheck& still_pinned, std::uint64_t metadata_cap, const Limits& limits) {
        auto result = run(source_extent, resource, codec, chunk_size, expected, work, reader, decoder, checkpoint,
                          still_pinned, limits, Capture{CaptureKind::metadata, metadata_cap});
        require(result.body.has_value(), "classic stream metadata complete");
        return {std::move(*result.body), result.receipt};
    }

    template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    [[nodiscard]] static ClassicVerifiedData
    collect_data(std::uint64_t source_extent, Resource resource, Codec codec, std::uint32_t chunk_size, Hash expected,
                 ClassicResourceScratch& work, Reader& reader, Decoder& decoder, Checkpoint& checkpoint,
                 PinCheck& still_pinned, std::uint64_t data_cap, const Limits& limits) {
        auto result = run(source_extent, resource, codec, chunk_size, expected, work, reader, decoder, checkpoint,
                          still_pinned, limits, Capture{CaptureKind::one_data_resource, data_cap});
        require(result.body.has_value(), "classic stream data complete");
        return {std::move(*result.body), result.receipt};
    }

  private:
    enum class CaptureKind : std::uint8_t { metadata, one_data_resource };
    struct Capture {
        CaptureKind kind;
        std::uint64_t cap;
    };
    struct Result {
        ClassicResourceReceipt receipt;
        std::optional<std::vector<Byte>> body;
    };

    template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    [[nodiscard]] static Result run(std::uint64_t source_extent, Resource resource, Codec codec,
                                    std::uint32_t chunk_size, Hash expected, ClassicResourceScratch& work,
                                    Reader& reader, Decoder& decoder, Checkpoint& checkpoint, PinCheck& still_pinned,
                                    const Limits& limits, std::optional<Capture> capture) {
        check_limits(limits);
        require((resource.flags & static_cast<Byte>(~6U)) == 0U, "classic stream resource flags");
        require(resource.logical != 0U && resource.stored.size != 0U && resource.logical <= limits.logical_resource,
                "classic stream resource logical");
        require(resource.stored.offset >= 208U && resource.stored.offset <= source_extent &&
                    resource.stored.size <= source_extent - resource.stored.offset,
                "classic stream source extent");
        require(std::any_of(expected.begin(), expected.end(), [](Byte b) { return b != 0U; }),
                "classic stream zero expected hash");
        const bool compressed = (resource.flags & 4U) != 0U;
        Geometry plan{};
        if (compressed)
            plan = geometry(resource, codec, chunk_size, limits);
        else
            require(resource.stored.size == resource.logical, "classic stream raw extent");
        if (capture.has_value()) {
            const auto admitted_size =
                resource.logical <= capture->cap &&
                resource.logical <= static_cast<std::uint64_t>((std::numeric_limits<std::size_t>::max)());
            if (capture->kind == CaptureKind::metadata) {
                require((resource.flags == 2U || resource.flags == 6U) &&
                            capture->cap <= kClassicStreamMetadataMaximum && admitted_size,
                        "classic stream metadata budget");
            } else {
                require(capture->kind == CaptureKind::one_data_resource &&
                            (resource.flags == 0U || resource.flags == 4U) &&
                            capture->cap <= kClassicStreamDataMaximum && admitted_size,
                        "classic stream data budget");
                // Raw data in a compressed archive still belongs to the exact
                // admitted archive codec/chunk pair, not a caller fallback.
                require((codec == Codec::none && chunk_size == 0U) ||
                            ((codec == Codec::xpress || codec == Codec::lzx) && chunk_size == kClassicStreamChunk),
                        "classic stream data codec and chunk");
            }
        }
        const auto pin = [&]() { require(std::invoke(still_pinned), "classic stream source continuity"); };
        const auto checked_checkpoint = [&]() {
            pin();
            std::invoke(checkpoint);
            pin();
        };
        const auto checked_read = [&](std::uint64_t offset, std::span<Byte> window) -> std::size_t {
            pin();
            const auto got = std::invoke(reader, offset, window);
            pin();
            return got;
        };
        const auto exact_read = [&](std::uint64_t offset, std::span<Byte> window) {
            require(checked_read(offset, window) == window.size(), "classic stream read count");
        };
        pin();
        // Disengaged on the existing digest-only path: no collector allocation
        // or callback. Captured bytes remain private until the complete digest.
        std::optional<std::vector<Byte>> body;
        std::size_t captured = 0U;
        if (capture.has_value())
            body.emplace(static_cast<std::size_t>(resource.logical));
        const bool data_capture = capture.has_value() && capture->kind == CaptureKind::one_data_resource;
        const auto window_error = data_capture ? "classic stream data window" : "classic stream metadata window";
        const auto complete_error = data_capture ? "classic stream data complete" : "classic stream metadata complete";
        const auto collect_window = [&](std::uint64_t at, View window) {
            if (!body.has_value())
                return;
            require(!window.empty() && at == captured && captured <= body->size() &&
                        window.size() <= body->size() - captured,
                    window_error);
            std::ranges::copy(window, body->begin() + static_cast<std::ptrdiff_t>(captured));
            captured += window.size();
        };
        ClassicResourceReceipt result{.digest = {},
                                      .logical = resource.logical,
                                      .stored = resource.stored.size,
                                      .chunks = 0U,
                                      .compressed_chunks = 0U,
                                      .stored_chunks = 0U,
                                      .raw_windows = 0U,
                                      .table_windows_per_pass = 0U};
        if (!compressed) {
            if (body.has_value()) {
                const auto capturing_read = [&](std::uint64_t offset, std::span<Byte> window) -> std::size_t {
                    const auto got = checked_read(offset, window);
                    if (got == window.size()) {
                        require(offset >= resource.stored.offset, window_error);
                        collect_window(offset - resource.stored.offset, View(window));
                    }
                    return got;
                };
                result.digest = legacy_sha1_read_at(source_extent, resource.stored.offset, resource.logical,
                                                    std::span(work.table), capturing_read, checked_checkpoint);
            } else {
                result.digest = legacy_sha1_read_at(source_extent, resource.stored.offset, resource.logical,
                                                    std::span(work.table), checked_read, checked_checkpoint);
            }
            result.raw_windows = UINT64_C(1) + (resource.logical - 1U) / work.table.size();
        } else {
            // First pass: read all directory words into the fixed snapshot, then
            // fully validate geometry before a decoder can be invoked. Second
            // pass: repeat every physical table word and compare exact values.
            offset_pass(resource, plan, work, exact_read, checked_checkpoint, false);
            visit_geometry(resource, plan, work, [&](Chunk chunk) {
                ++result.chunks;
                if (chunk.compressed)
                    ++result.compressed_chunks;
                else
                    ++result.stored_chunks;
            });
            pin();
            offset_pass(resource, plan, work, exact_read, checked_checkpoint, true);
            pin();
            result.table_windows_per_pass =
                plan.table_bytes == 0U ? 0U : UINT64_C(1) + (plan.table_bytes - 1U) / work.table.size();
            LegacySha1Stream digest(resource.logical);
            visit_geometry(resource, plan, work, [&](Chunk chunk) {
                const auto stored = static_cast<std::size_t>(chunk.stored.size);
                const auto logical = static_cast<std::size_t>(chunk.logical);
                const auto encoded = std::span(work.encoded).first(stored);
                checked_checkpoint();
                exact_read(chunk.stored.offset, encoded);
                const auto logical_offset = digest.consumed();
                if (!chunk.compressed) {
                    digest.append(View(encoded));
                    collect_window(logical_offset, View(encoded));
                } else {
                    const auto decoded = std::span(work.decoded).first(logical);
                    std::fill(decoded.begin(), decoded.end(), Byte{0U});
                    pin();
                    const auto accepted = std::invoke(decoder, codec, View(encoded), decoded);
                    pin();
                    require(accepted, "classic stream decoder refusal");
                    digest.append(View(decoded));
                    collect_window(logical_offset, View(decoded));
                }
            });
            checked_checkpoint();
            result.digest = digest.finish();
        }
        pin();
        require(result.digest == expected, "classic stream resource digest mismatch");
        if (body.has_value())
            require(captured == body->size() && result.logical == captured, complete_error);
        return {result, std::move(body)};
    }
};
}  // namespace classic_stream_detail

template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicResourceReceipt
verify_classic_resource_read_at(std::uint64_t source_extent, Resource resource, Codec codec, std::uint32_t chunk_size,
                                Hash expected, ClassicResourceScratch& work, Reader&& reader, Decoder&& decoder,
                                Checkpoint&& checkpoint, PinCheck&& still_pinned, Limits limits = {}) {
    return classic_stream_detail::ResourceVerifier::verify(source_extent, resource, codec, chunk_size, expected, work,
                                                           reader, decoder, checkpoint, still_pinned, limits);
}

template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicVerifiedMetadata
collect_classic_metadata_read_at(std::uint64_t source_extent, Resource resource, Codec codec, std::uint32_t chunk_size,
                                 Hash expected, ClassicResourceScratch& work, Reader&& reader, Decoder&& decoder,
                                 Checkpoint&& checkpoint, PinCheck&& still_pinned, std::uint64_t metadata_cap,
                                 Limits limits = {}) {
    return classic_stream_detail::ResourceVerifier::collect(source_extent, resource, codec, chunk_size, expected, work,
                                                            reader, decoder, checkpoint, still_pinned, metadata_cap,
                                                            limits);
}

// Closed one-data-resource collector for the separate explicit engineering
// extraction profile. A caller may only narrow its independent 16 MiB cap.
// No output or arbitrary consumer is invoked before the complete legacy digest.
template <class Reader, class Decoder, class Checkpoint, class PinCheck>
    requires std::same_as<std::invoke_result_t<Reader&, std::uint64_t, std::span<Byte>>, std::size_t> &&
             std::same_as<std::invoke_result_t<Decoder&, Codec, View, std::span<Byte>>, bool> &&
             std::same_as<std::invoke_result_t<Checkpoint&>, void> &&
             std::same_as<std::invoke_result_t<PinCheck&>, bool>
[[nodiscard]] ClassicVerifiedData
collect_classic_data_read_at(std::uint64_t source_extent, Resource resource, Codec codec, std::uint32_t chunk_size,
                             Hash expected, ClassicResourceScratch& work, Reader&& reader, Decoder&& decoder,
                             Checkpoint&& checkpoint, PinCheck&& still_pinned, std::uint64_t data_cap,
                             Limits limits = {}) {
    return classic_stream_detail::ResourceVerifier::collect_data(source_extent, resource, codec, chunk_size, expected,
                                                                 work, reader, decoder, checkpoint, still_pinned,
                                                                 data_cap, limits);
}
}  // namespace flitz::research::wim
