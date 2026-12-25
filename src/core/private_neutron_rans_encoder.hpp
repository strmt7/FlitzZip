#pragma once

#include "core/private_neutron_rans_trial.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitzzip::private_neutron {

// The private CPU writer and existing device writer share the same integer
// model and segment grammar. No archive kind, version, or default is assigned.
struct CpuRansCandidate {
    std::uint32_t precision;
    std::uint32_t context_bits;
    std::uint32_t segment_shift;
};

inline constexpr std::size_t kCpuRansMaxCandidates = 9U * 9U * 5U;
inline constexpr std::size_t kCpuRansMaxModelWords = 66048U;

struct CpuRansSearchResult {
    std::vector<std::byte> payload;
    std::size_t candidate_index;
};

struct CpuRansVerifiedSearchResult {
    std::vector<std::byte> payload;
    std::size_t candidate_index;
    VerifiedTrial verification;
};

struct CpuRansWorkspaceRequirements {
    std::size_t logical_host_bytes;
    std::size_t model_bytes;
    std::size_t offset_bytes;
    std::size_t retained_frame_bytes;
    std::size_t readback_bytes;
};

namespace cpu_rans_detail {
inline constexpr std::uint32_t kLower = 1U << 23U;
inline constexpr std::uint64_t kUpper = 1ULL << 31U;
inline constexpr std::size_t kMaxSegment = 1U << 12U;

using Counts = std::array<std::uint32_t, 256U>;
using Order = std::array<std::uint16_t, 256U>;

struct Residue {
    std::uint64_t remainder;
    std::uint16_t symbol;
};
using Residues = std::array<Residue, 256U>;

struct Model {
    Counts counts{};
    Counts frequencies{};
    std::array<std::uint32_t, 257U> prefix{};
    std::size_t alphabet = 0U;
};

inline void validate(CpuRansCandidate candidate) {
    if (candidate.precision < 8U || candidate.precision > 16U || candidate.context_bits > 8U ||
        candidate.segment_shift < 8U || candidate.segment_shift > 12U) {
        throw ArchiveError("private CPU rANS candidate options are invalid");
    }
}

[[nodiscard]] inline std::size_t ordinal(CpuRansCandidate candidate) noexcept {
    return static_cast<std::size_t>(candidate.precision - 8U) * 45U +
           static_cast<std::size_t>(candidate.context_bits) * 5U + candidate.segment_shift - 8U;
}

inline void observe(const std::function<void()>& checkpoint) {
    if (checkpoint) {
        checkpoint();
    }
}

[[nodiscard]] inline std::uint32_t octet(std::byte value) noexcept {
    return std::to_integer<std::uint32_t>(value);
}

[[nodiscard]] inline std::size_t context(std::span<const std::byte> source, std::size_t index, std::size_t begin,
                                         std::uint32_t bits) noexcept {
    return (index == begin ? 0U : octet(source[index - 1U])) >> (8U - bits);
}

// Same mathematical sorted-floor allocation and symbol-ordinal remainder tie
// as the current device contract. The CPU uses full-width counts, a sorted
// positive list and exact integer division, not a lane reduction or reciprocal.
inline void normalize(Model& model, std::uint32_t precision, std::size_t source_size) {
    Order order{};
    std::size_t positive = 0U;
    std::uint64_t remaining_count = 0U;
    for (std::size_t symbol = 0U; symbol < model.counts.size(); ++symbol) {
        const auto count = model.counts[symbol];
        remaining_count += count;
        if (count != 0U) {
            order[positive++] = static_cast<std::uint16_t>(symbol);
        }
    }
    if (remaining_count > source_size) {
        throw ArchiveError("private CPU rANS count mass is invalid");
    }
    model.alphabet = positive;
    if (positive == 0U) {
        return;
    }
    const auto target = 1U << precision;
    auto remaining_mass = target;
    std::sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(positive),
              [&model](std::uint16_t left, std::uint16_t right) {
                  return model.counts[left] != model.counts[right] ? model.counts[left] < model.counts[right]
                                                                   : left < right;
              });
    std::size_t fixed = 0U;
    for (; fixed < positive; ++fixed) {
        const auto symbol = order[fixed];
        const auto count = model.counts[symbol];
        if (std::uint64_t{count} * remaining_mass >= remaining_count) {
            break;
        }
        if (remaining_mass <= 1U || count >= remaining_count) {
            throw ArchiveError("private CPU rANS floor allocation is invalid");
        }
        model.frequencies[symbol] = 1U;
        remaining_count -= count;
        --remaining_mass;
    }
    Residues residues{};
    std::size_t eligible = 0U;
    std::uint32_t allocated = 0U;
    for (auto index = fixed; index < positive; ++index) {
        const auto symbol = order[index];
        const auto product = std::uint64_t{model.counts[symbol]} * remaining_mass;
        const auto quota = product / remaining_count;
        if (quota == 0U || quota > remaining_mass - allocated) {
            throw ArchiveError("private CPU rANS quota is invalid");
        }
        const auto frequency = static_cast<std::uint32_t>(quota);
        model.frequencies[symbol] = frequency;
        allocated += frequency;
        residues[eligible++] = {product % remaining_count, symbol};
    }
    const auto deficit = remaining_mass - allocated;
    if (eligible == 0U || deficit >= eligible) {
        throw ArchiveError("private CPU rANS remainder allocation is invalid");
    }
    std::sort(residues.begin(), residues.begin() + static_cast<std::ptrdiff_t>(eligible),
              [](const Residue& left, const Residue& right) {
                  return left.remainder != right.remainder ? left.remainder > right.remainder
                                                           : left.symbol < right.symbol;
              });
    for (std::size_t index = 0U; index < deficit; ++index) {
        ++model.frequencies[residues[index].symbol];
    }
    for (std::size_t symbol = 0U; symbol < model.frequencies.size(); ++symbol) {
        const auto frequency = model.frequencies[symbol];
        const auto previous = model.prefix[symbol];
        if ((model.counts[symbol] == 0U) != (frequency == 0U) || frequency > target - previous) {
            throw ArchiveError("private CPU rANS frequency mass is invalid");
        }
        model.prefix[symbol + 1U] = previous + frequency;
    }
    if (model.prefix.back() != target) {
        throw ArchiveError("private CPU rANS model mass differs");
    }
}
}  // namespace cpu_rans_detail

// Charge this logical plan before construction. It includes the full requested
// reusable model/offset storage, two simultaneous candidate frames during
// selection, object scratch and bounded normalizer/search arrays. Borrowed
// source, caller readback storage, allocator capacity/bookkeeping, callback
// captures, and machine stack/control overhead are charged separately. This
// is not a process RSS bound. No device or supplier codec is called.
[[nodiscard]] inline CpuRansWorkspaceRequirements cpu_rans_workspace_requirements(std::size_t source_bytes);

// One synchronous private CPU encoder borrows immutable source storage.
// Callbacks may throw but must not mutate or invalidate the source or caller
// readback storage, or reenter this owner. The bounded option slate is copied
// before any callback, so later changes to the caller's options cannot alter
// a search. Invalid options are rejected before work; cancellation never returns a
// partially encoded candidate. Winning storage survives later trials.
class CpuRansEncoder {
  public:
    explicit CpuRansEncoder(std::span<const std::byte> source, std::size_t admitted_host_bytes);
    CpuRansEncoder(const CpuRansEncoder&) = delete;
    CpuRansEncoder& operator=(const CpuRansEncoder&) = delete;
    CpuRansEncoder(CpuRansEncoder&&) = delete;
    CpuRansEncoder& operator=(CpuRansEncoder&&) = delete;

    [[nodiscard]] std::optional<std::vector<std::byte>> encode(CpuRansCandidate candidate, std::size_t exclusive_limit,
                                                               const std::function<void()>& checkpoint = {});

    [[nodiscard]] std::optional<CpuRansSearchResult> encode_best(std::span<const CpuRansCandidate> candidates,
                                                                 std::size_t exclusive_limit,
                                                                 const std::function<void()>& checkpoint = {});

    // A strict complete-frame improvement is cold verified into separately
    // admitted caller-owned decoded/model spans. A zero limit or empty slate
    // observes the checkpoint but does not touch either span. The caller still
    // owns CRC, framing, version admission and publication.
    [[nodiscard]] std::optional<CpuRansVerifiedSearchResult>
    encode_best_verified(std::span<const CpuRansCandidate> candidates, std::size_t incumbent_complete_bytes,
                         std::size_t candidate_envelope_bytes, std::span<std::byte> decoded,
                         std::span<std::uint32_t> model_workspace, const std::function<void()>& checkpoint = {});

  private:
    struct Active {
        bool& flag;
        explicit Active(bool& value) : flag(value) {
            if (flag) {
                throw ArchiveError("private CPU rANS encoder reentered");
            }
            flag = true;
        }
        ~Active() {
            flag = false;
        }
        Active(const Active&) = delete;
        Active& operator=(const Active&) = delete;
    };

    void validate_limit(std::size_t limit) const;
    [[nodiscard]] std::span<const CpuRansCandidate>
    snapshot_candidates(std::span<const CpuRansCandidate> candidates,
                        std::array<CpuRansCandidate, kCpuRansMaxCandidates>& snapshot) const;
    void prepare(CpuRansCandidate candidate, std::size_t segment_bytes, const std::function<void()>& checkpoint);
    [[nodiscard]] std::span<const std::byte> encode_segment(CpuRansCandidate candidate, std::size_t begin,
                                                            std::size_t end);
    [[nodiscard]] std::optional<std::vector<std::byte>> encode_impl(CpuRansCandidate candidate, std::size_t limit,
                                                                    const std::function<void()>& checkpoint);
    [[nodiscard]] std::optional<CpuRansSearchResult> search_impl(std::span<const CpuRansCandidate> candidates,
                                                                 std::size_t limit,
                                                                 const std::function<void()>& checkpoint);

    std::span<const std::byte> source_;
    std::vector<cpu_rans_detail::Model> models_;
    std::vector<std::uint32_t> offsets_;
    std::array<std::byte, 2U * cpu_rans_detail::kMaxSegment + 4U> segment_{};
    bool active_ = false;
};

inline CpuRansWorkspaceRequirements cpu_rans_workspace_requirements(std::size_t source_bytes) {
    if (source_bytes == 0U || source_bytes > kMaxArchiveBlockBytes) {
        throw ArchiveError("private CPU rANS source extent is invalid");
    }
    const auto segments = 1U + (source_bytes - 1U) / 256U;
    const auto model_bytes = 256U * sizeof(cpu_rans_detail::Model);
    const auto offset_bytes = (segments + 1U) * sizeof(std::uint32_t);
    const auto frame_bytes = 2U * source_bytes;
    const auto scratch = sizeof(cpu_rans_detail::Order) + sizeof(cpu_rans_detail::Residues) +
                         sizeof(cpu_rans_detail::Model) + sizeof(GpuRansBlockView) +
                         sizeof(std::array<bool, kCpuRansMaxCandidates>) +
                         sizeof(std::array<CpuRansCandidate, kCpuRansMaxCandidates>);
    return {sizeof(CpuRansEncoder) + model_bytes + offset_bytes + frame_bytes + scratch, model_bytes, offset_bytes,
            frame_bytes, source_bytes + kCpuRansMaxModelWords * sizeof(std::uint32_t)};
}

inline CpuRansEncoder::CpuRansEncoder(std::span<const std::byte> source, std::size_t admitted_host_bytes)
    : source_(source) {
    if (byte_regions_overlap(source, std::as_bytes(std::span(this, 1U)))) {
        throw ArchiveError("private CPU rANS source overlaps its owner");
    }
    if (admitted_host_bytes < cpu_rans_workspace_requirements(source.size()).logical_host_bytes) {
        throw ArchiveError("private CPU rANS workspace is not admitted");
    }
}

inline void CpuRansEncoder::validate_limit(std::size_t limit) const {
    if (limit > source_.size()) {
        throw ArchiveError("private CPU rANS exclusive limit is invalid");
    }
}

inline std::span<const CpuRansCandidate>
CpuRansEncoder::snapshot_candidates(std::span<const CpuRansCandidate> candidates,
                                    std::array<CpuRansCandidate, kCpuRansMaxCandidates>& snapshot) const {
    if (candidates.size() > kCpuRansMaxCandidates) {
        throw ArchiveError("private CPU rANS candidate count is invalid");
    }
    std::ranges::copy(candidates, snapshot.begin());
    const auto slate = std::span<const CpuRansCandidate>(snapshot).first(candidates.size());
    for (const auto candidate : slate) {
        cpu_rans_detail::validate(candidate);
    }
    return slate;
}

inline void CpuRansEncoder::prepare(CpuRansCandidate candidate, std::size_t segment_bytes,
                                    const std::function<void()>& checkpoint) {
    const auto contexts = std::size_t{1U} << candidate.context_bits;
    // Reserve the fixed maximum only once. Subsequent candidate sizes never
    // require overlapping old/new model or offset allocations.
    if (models_.capacity() < 256U) {
        models_.reserve(256U);
    }
    const auto max_segments = 1U + (source_.size() - 1U) / 256U;
    if (offsets_.capacity() < max_segments + 1U) {
        offsets_.reserve(max_segments + 1U);
    }
    models_.resize(contexts);
    std::ranges::fill(models_, cpu_rans_detail::Model{});
    std::size_t segment = 0U;
    for (std::size_t begin = 0U; begin < source_.size(); begin += segment_bytes, ++segment) {
        const auto end = std::min(source_.size(), begin + segment_bytes);
        for (auto index = begin; index < end; ++index) {
            auto& row = models_[cpu_rans_detail::context(source_, index, begin, candidate.context_bits)];
            ++row.counts[cpu_rans_detail::octet(source_[index])];
        }
        if ((segment + 1U) % 64U == 0U) {
            cpu_rans_detail::observe(checkpoint);
        }
    }
    for (std::size_t row = 0U; row < models_.size(); ++row) {
        cpu_rans_detail::normalize(models_[row], candidate.precision, source_.size());
        if ((row + 1U) % 32U == 0U) {
            cpu_rans_detail::observe(checkpoint);
        }
    }
    cpu_rans_detail::observe(checkpoint);
}

inline std::span<const std::byte> CpuRansEncoder::encode_segment(CpuRansCandidate candidate, std::size_t begin,
                                                                 std::size_t end) {
    using namespace cpu_rans_detail;
    if (begin >= end || end > source_.size() || end - begin > kMaxSegment) {
        throw ArchiveError("private CPU rANS segment extent is invalid");
    }
    const auto extent = end - begin;
    const auto slot_end = 2U * extent + 4U;
    auto cursor = slot_end;
    auto state = kLower;
    for (auto index = end; index > begin;) {
        --index;
        const auto& row = models_[context(source_, index, begin, candidate.context_bits)];
        const auto symbol = octet(source_[index]);
        const auto frequency = row.frequencies[symbol];
        if (frequency == 0U) {
            throw ArchiveError("private CPU rANS absent symbol");
        }
        const auto threshold = (std::uint64_t{kLower >> candidate.precision} << 8U) * frequency;
        unsigned emitted = 0U;
        while (state >= threshold) {
            if (emitted == 2U || cursor <= 4U) {
                throw ArchiveError("private CPU rANS renormalization exceeds its segment");
            }
            segment_[--cursor] = static_cast<std::byte>(state & 255U);
            state >>= 8U;
            ++emitted;
        }
        const auto next =
            (std::uint64_t{state / frequency} << candidate.precision) + state % frequency + row.prefix[symbol];
        if (next < kLower || next >= kUpper) {
            throw ArchiveError("private CPU rANS state is invalid");
        }
        state = static_cast<std::uint32_t>(next);
    }
    cursor -= 4U;
    for (unsigned index = 0U; index < 4U; ++index) {
        segment_[cursor + index] = static_cast<std::byte>((state >> (8U * index)) & 255U);
    }
    return std::span<const std::byte>(segment_).subspan(cursor, slot_end - cursor);
}

inline std::optional<std::vector<std::byte>> CpuRansEncoder::encode_impl(CpuRansCandidate candidate, std::size_t limit,
                                                                         const std::function<void()>& checkpoint) {
    const auto segment_bytes = std::size_t{1U} << candidate.segment_shift;
    const auto segments = 1U + (source_.size() - 1U) / segment_bytes;
    if (11U + 8U * segments >= limit) {
        return std::nullopt;
    }
    prepare(candidate, segment_bytes, checkpoint);
    std::size_t present = 0U;
    std::size_t model_bytes = 0U;
    for (const auto& row : models_) {
        if (row.alphabet != 0U) {
            ++present;
            model_bytes += row.alphabet == 1U ? 3U : 2U + 3U * row.alphabet;
        }
    }
    if (present == 0U || present > models_.size()) {
        throw ArchiveError("private CPU rANS row inventory is invalid");
    }
    const auto header = 4U + model_bytes + 4U * (segments + 1U);
    if (header + 4U * segments >= limit) {
        return std::nullopt;
    }
    offsets_.resize(segments + 1U);
    offsets_[0] = 0U;
    // First pass measures exact complete streams. Refuse when even the minimum
    // remaining states cannot beat the incumbent. No full-size trial is kept.
    for (std::size_t segment = 0U; segment < segments; ++segment) {
        const auto begin = segment * segment_bytes;
        const auto end = std::min(source_.size(), begin + segment_bytes);
        const auto body = encode_segment(candidate, begin, end);
        const auto next = static_cast<std::size_t>(offsets_[segment]) + body.size();
        if (header + next + 4U * (segments - segment - 1U) >= limit) {
            return std::nullopt;
        }
        offsets_[segment + 1U] = static_cast<std::uint32_t>(next);
        if ((segment + 1U) % 64U == 0U) {
            cpu_rans_detail::observe(checkpoint);
        }
    }
    if (header + offsets_.back() >= limit) {
        throw ArchiveError("private CPU rANS measured frame is not a strict improvement");
    }
    std::vector<std::byte> payload(header + offsets_.back());
    std::size_t cursor = 0U;
    const auto put = [&payload, &cursor](std::uint32_t value, unsigned width) {
        if (cursor > payload.size() || width > payload.size() - cursor) {
            throw ArchiveError("private CPU rANS header exceeds its frame");
        }
        for (unsigned index = 0U; index < width; ++index) {
            payload[cursor++] = static_cast<std::byte>((value >> (8U * index)) & 255U);
        }
    };
    put(candidate.precision, 1U);
    put(candidate.context_bits, 1U);
    put(candidate.segment_shift, 1U);
    put(static_cast<std::uint32_t>(present - 1U), 1U);
    for (std::size_t context = 0U; context < models_.size(); ++context) {
        const auto& row = models_[context];
        if (row.alphabet == 0U) {
            continue;
        }
        put(static_cast<std::uint32_t>(context), 1U);
        put(static_cast<std::uint32_t>(row.alphabet - 1U), 1U);
        for (std::size_t symbol = 0U; symbol < row.frequencies.size(); ++symbol) {
            const auto frequency = row.frequencies[symbol];
            if (frequency == 0U) {
                continue;
            }
            put(static_cast<std::uint32_t>(symbol), 1U);
            if (row.alphabet != 1U) {
                if (frequency > 65535U) {
                    throw ArchiveError("private CPU rANS sparse frequency is invalid");
                }
                put(frequency, 2U);
            }
        }
    }
    for (const auto offset : offsets_) {
        put(offset, 4U);
    }
    if (cursor != header) {
        throw ArchiveError("private CPU rANS header extent differs");
    }
    // Allocate the exact winning frame once and replay the deterministic
    // bounded segment encoder. No stream slot or partial frame escapes.
    for (std::size_t segment = 0U; segment < segments; ++segment) {
        const auto begin = segment * segment_bytes;
        const auto end = std::min(source_.size(), begin + segment_bytes);
        const auto body = encode_segment(candidate, begin, end);
        if (body.size() != offsets_[segment + 1U] - offsets_[segment]) {
            throw ArchiveError("private CPU rANS replay extent differs");
        }
        std::ranges::copy(body, payload.begin() + static_cast<std::ptrdiff_t>(header + offsets_[segment]));
        if ((segment + 1U) % 64U == 0U) {
            cpu_rans_detail::observe(checkpoint);
        }
    }
    (void)GpuRansBlockView(payload, static_cast<std::uint32_t>(source_.size()));
    return std::optional<std::vector<std::byte>>{std::move(payload)};
}

inline std::optional<CpuRansSearchResult> CpuRansEncoder::search_impl(std::span<const CpuRansCandidate> candidates,
                                                                      std::size_t limit,
                                                                      const std::function<void()>& checkpoint) {
    std::array<bool, kCpuRansMaxCandidates> seen{};
    std::optional<CpuRansSearchResult> best;
    for (std::size_t index = 0U; index < candidates.size(); ++index) {
        const auto candidate = candidates[index];
        auto& visited = seen[cpu_rans_detail::ordinal(candidate)];
        if (!visited) {
            visited = true;
            auto body = encode_impl(candidate, best ? best->payload.size() : limit, checkpoint);
            if (body) {
                best = CpuRansSearchResult{std::move(*body), index};
            }
        }
        cpu_rans_detail::observe(checkpoint);
    }
    return best;
}

inline std::optional<std::vector<std::byte>> CpuRansEncoder::encode(CpuRansCandidate candidate,
                                                                    std::size_t exclusive_limit,
                                                                    const std::function<void()>& checkpoint) {
    cpu_rans_detail::validate(candidate);
    validate_limit(exclusive_limit);
    const Active operation(active_);
    cpu_rans_detail::observe(checkpoint);
    auto body = encode_impl(candidate, exclusive_limit, checkpoint);
    cpu_rans_detail::observe(checkpoint);
    return body;
}

inline std::optional<CpuRansSearchResult> CpuRansEncoder::encode_best(std::span<const CpuRansCandidate> candidates,
                                                                      std::size_t exclusive_limit,
                                                                      const std::function<void()>& checkpoint) {
    validate_limit(exclusive_limit);
    std::array<CpuRansCandidate, kCpuRansMaxCandidates> snapshot{};
    const auto slate = snapshot_candidates(candidates, snapshot);
    const Active operation(active_);
    cpu_rans_detail::observe(checkpoint);
    if (exclusive_limit == 0U) {
        return std::nullopt;
    }
    return search_impl(slate, exclusive_limit, checkpoint);
}

inline std::optional<CpuRansVerifiedSearchResult>
CpuRansEncoder::encode_best_verified(std::span<const CpuRansCandidate> candidates, std::size_t incumbent_complete_bytes,
                                     std::size_t candidate_envelope_bytes, std::span<std::byte> decoded,
                                     std::span<std::uint32_t> model_workspace,
                                     const std::function<void()>& checkpoint) {
    std::array<CpuRansCandidate, kCpuRansMaxCandidates> snapshot{};
    const auto slate = snapshot_candidates(candidates, snapshot);
    const auto limit = exclusive_payload_limit(source_.size(), incumbent_complete_bytes, candidate_envelope_bytes);
    const Active operation(active_);
    if (limit != 0U && !slate.empty()) {
        if (decoded.size() != source_.size() || model_workspace.size() < kCpuRansMaxModelWords) {
            throw ArchiveError("private CPU rANS readback workspace is not admitted");
        }
        const auto owner_bytes = std::as_bytes(std::span(this, 1U));
        const auto model_bytes = std::as_bytes(model_workspace.first(kCpuRansMaxModelWords));
        if (byte_regions_overlap(source_, decoded) || byte_regions_overlap(source_, model_bytes) ||
            byte_regions_overlap(decoded, model_bytes) || byte_regions_overlap(owner_bytes, decoded) ||
            byte_regions_overlap(owner_bytes, model_bytes)) {
            throw ArchiveError("private CPU rANS readback workspace is not admitted");
        }
    }
    cpu_rans_detail::observe(checkpoint);
    if (limit == 0U || slate.empty()) {
        return std::nullopt;
    }
    auto best = search_impl(slate, limit, checkpoint);
    if (!best) {
        return std::nullopt;
    }
    cpu_rans_detail::observe(checkpoint);
    const auto verified = verify_trial(source_, best->payload, incumbent_complete_bytes, candidate_envelope_bytes,
                                       decoded, model_workspace);
    if (!verified) {
        throw ArchiveError("private CPU rANS strict winner failed readback admission");
    }
    cpu_rans_detail::observe(checkpoint);
    return CpuRansVerifiedSearchResult{std::move(best->payload), best->candidate_index, *verified};
}

}  // namespace flitzzip::private_neutron
