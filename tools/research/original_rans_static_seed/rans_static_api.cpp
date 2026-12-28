// Original noninline static implementation over the exact prior original
// writer and independently authored structural inverse. No legacy linkage.
#include "rans_static_api.hpp"
#include "../original_codec_reference/original_rans_reference.hpp"
#include "../original_codec_reference/original_rans_decode.hpp"

#include <algorithm>
#include <functional>
#include <new>
#include <utility>
namespace flitzzip::research::rans_static {
namespace {
namespace writer = flitzzip::research::rans_reference;
namespace inverse = flitzzip::research::rans_decode_reference;
static_assert(max_logical == writer::kMaxSource && max_logical == inverse::max_logical);
[[nodiscard]] constexpr bool valid(Options o) noexcept {
    return o.precision >= 8U && o.precision <= 16U && o.context_bits <= 8U && o.segment_shift >= 8U &&
           o.segment_shift <= 12U;
}
[[nodiscard]] constexpr writer::Options writer_options(Options o) noexcept {
    return {o.precision, o.context_bits, o.segment_shift};
}
[[nodiscard]] constexpr bool same_options(Options a, inverse::Options b) noexcept {
    return a.precision == b.precision && a.context_bits == b.context_bits && a.segment_shift == b.segment_shift;
}
[[nodiscard]] bool overlap(View a, View b) noexcept {
    if (a.empty() || b.empty())
        return false;
    const std::less<const void*> before{};
    return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
}
}  // namespace
Encoded encode(View input, Options o, std::size_t cap, Policy policy) noexcept {
    if (input.empty() || input.size() > max_logical)
        return {Status::extent};
    if (!valid(o) || (policy != Policy::rans_only && policy != Policy::raw_on_nooffer))
        return {Status::options};
    if (cap == 0U || cap > max_logical)
        return {Status::payload_quota};
    try {
        // Original writer's limit is exclusive. With cap<N, cap+1 is
        // representable and <=N; otherwise query the full exact N.
        const auto exclusive = cap < input.size() ? cap + 1U : input.size();
        auto offered = writer::encode(input, writer_options(o), exclusive);
        if (offered) {
            if (offered->empty() || offered->size() >= input.size() || offered->size() > cap)
                return {Status::record};
            const auto checked = inverse::decode(*offered, input.size(), inverse::named_bytes);
            if (!same_options(o, checked.options) || !std::ranges::equal(checked.logical, input))
                return {Status::record};
            return {Status::stored_rans, Kind::rans, input.size(), o, std::move(*offered)};
        }
        // Only a known full-N no-offer may select RAW. A refusal/exception
        // never falls back, and limited RANS no-offer isn't claimed intrinsic.
        if (policy == Policy::rans_only)
            return {Status::no_offer};
        if (cap < input.size())
            return {Status::payload_quota};
        Bytes copied(input.begin(), input.end());
        if (copied.size() != input.size() || !std::ranges::equal(copied, input))
            return {Status::record};
        return {Status::stored_raw, Kind::raw, input.size(), o, std::move(copied)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation};
    } catch (...) {
        return {Status::record};
    }
}
Status restore(Kind kind, View body, Options o, std::size_t logical, Output output) noexcept {
    if (logical == 0U || logical > max_logical || output.size() != logical)
        return Status::extent;
    if (!valid(o) || (kind != Kind::raw && kind != Kind::rans))
        return Status::options;
    if (body.empty() || body.size() > max_logical)
        return Status::extent;
    if (overlap(body, View(output)))
        return Status::overlap;
    try {
        if (kind == Kind::raw) {
            if (body.size() != logical)
                return Status::extent;
            // Do not accept a forced RAW representation of a compressible
            // object as this selected canonical private representation.
            if (writer::encode(body, writer_options(o), logical))
                return Status::noncanonical;
            std::copy(body.begin(), body.end(), output.begin());
            return Status::restored;
        }
        if (body.size() >= logical || body.size() < 19U)
            return Status::malformed;
        const auto decoded = inverse::decode(body, logical, inverse::named_bytes);
        if (!same_options(o, decoded.options))
            return Status::options;
        if (decoded.logical.size() != logical)
            return Status::record;
        const auto canonical = writer::encode(decoded.logical, writer_options(o), logical);
        if (!canonical || !std::ranges::equal(*canonical, body))
            return Status::noncanonical;
        std::copy(decoded.logical.begin(), decoded.logical.end(), output.begin());
        return Status::restored;
    } catch (const inverse::Refusal&) {
        return Status::malformed;
    } catch (const std::bad_alloc&) {
        return Status::allocation;
    } catch (...) {
        return Status::record;
    }
}
}  // namespace flitzzip::research::rans_static
