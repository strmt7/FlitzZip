#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace flitz::research::wim::lzx32 {

// Original, private classic WIM decoder research. Every window is independent.
// This is the 32 KiB WIM dialect, not a CAB or LZX DELTA stream. It accepts a
// bounded encoded window, checks exact terminal zero alignment, and does not
// copy any decoded bytes to the caller until the complete window is admitted.
inline constexpr std::size_t window_bytes = 32768U;
inline constexpr std::size_t encoded_limit = 65536U;

enum class Err {
    none,
    extent,
    input,
    block,
    tree,
    recent,
    match,
    padding,
};

struct Result {
    Err error{Err::none};
    std::size_t written{};
    [[nodiscard]] explicit operator bool() const noexcept {
        return error == Err::none;
    }
};

namespace detail {

using Byte = std::uint8_t;
using View = std::span<const Byte>;
using Mut = std::span<Byte>;

class Words final {
  public:
    explicit Words(View body) noexcept : body_(body) {}

    [[nodiscard]] bool take(unsigned width, unsigned& result) noexcept {
        result = 0U;
        if (width > 16U) {
            return false;
        }
        for (unsigned i = 0U; i < width; ++i) {
            if (left_ == 0U) {
                if (body_.size() - next_ < 2U) {
                    short_ = true;
                    return false;
                }
                word_ = static_cast<unsigned>(body_[next_]) | (static_cast<unsigned>(body_[next_ + 1U]) << 8U);
                next_ += 2U;
                left_ = 16U;
            }
            --left_;
            result = (result << 1U) | ((word_ >> left_) & 1U);
        }
        return true;
    }

    // An uncompressed block begins at the next word boundary, excluding the
    // current boundary itself. All alignment bits must be zero.
    [[nodiscard]] bool raw_boundary() noexcept {
        unsigned pad{};
        return take(left_ == 0U ? 16U : left_, pad) && pad == 0U;
    }

    [[nodiscard]] bool le32(std::uint32_t& result) noexcept {
        if (left_ != 0U || body_.size() - next_ < 4U) {
            short_ = true;
            return false;
        }
        result = 0U;
        for (unsigned i = 0U; i < 4U; ++i) {
            result |= static_cast<std::uint32_t>(body_[next_ + i]) << (8U * i);
        }
        next_ += 4U;
        return true;
    }

    [[nodiscard]] bool raw(Mut dest) noexcept {
        if (left_ != 0U || dest.size() > body_.size() - next_) {
            short_ = true;
            return false;
        }
        std::copy_n(body_.data() + next_, dest.size(), dest.data());
        next_ += dest.size();
        if (dest.size() % 2U != 0U) {
            if (next_ == body_.size()) {
                short_ = true;
                return false;
            }
            const auto pad = body_[next_];
            ++next_;
            if (pad != 0U) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] bool exhausted() const noexcept {
        const auto mask = (1U << left_) - 1U;
        return next_ == body_.size() && (word_ & mask) == 0U;
    }

    [[nodiscard]] Err input_or(Err problem) const noexcept {
        return short_ ? Err::input : problem;
    }

  private:
    View body_;
    std::size_t next_{};
    unsigned word_{};
    unsigned left_{};
    bool short_{};
};

// Canonical binary code lookup. Construct code ranges from length counts and
// place symbol ordinals in increasing length, then increasing numeric order.
// A malformed, overfull or incomplete nonempty alphabet is never decoded.
// Empty optional alphabets are admitted structurally but cannot yield a code.
class Alphabet final {
  public:
    [[nodiscard]] bool set(std::span<const Byte> lens, bool allow_empty) noexcept {
        count_.fill(0U);
        first_.fill(0U);
        start_.fill(0U);
        maximum_ = 0U;
        if (lens.size() > symbols_.size()) {
            return false;
        }
        for (const auto len : lens) {
            if (len > 16U) {
                return false;
            }
            if (len != 0U) {
                ++count_[len];
                maximum_ = (std::max)(maximum_, static_cast<unsigned>(len));
            }
        }
        if (maximum_ == 0U) {
            return allow_empty;
        }
        unsigned open = 1U;
        unsigned next_code = 0U;
        unsigned next_symbol = 0U;
        for (unsigned depth = 1U; depth <= 16U; ++depth) {
            open *= 2U;
            if (count_[depth] > open) {
                return false;
            }
            open -= count_[depth];
            next_code = (next_code + count_[depth - 1U]) * 2U;
            first_[depth] = next_code;
            start_[depth] = next_symbol;
            next_symbol += count_[depth];
        }
        if (open != 0U) {
            return false;
        }
        auto fill = start_;
        for (std::size_t symbol = 0U; symbol < lens.size(); ++symbol) {
            const auto depth = lens[symbol];
            if (depth != 0U) {
                symbols_[fill[depth]++] = static_cast<unsigned>(symbol);
            }
        }
        return true;
    }

    [[nodiscard]] bool next(Words& words, unsigned& symbol) const noexcept {
        unsigned code = 0U;
        for (unsigned depth = 1U; depth <= maximum_; ++depth) {
            unsigned bit{};
            if (!words.take(1U, bit)) {
                return false;
            }
            code = code * 2U + bit;
            if (code >= first_[depth]) {
                const auto ordinal = code - first_[depth];
                if (ordinal < count_[depth]) {
                    symbol = symbols_[start_[depth] + ordinal];
                    return true;
                }
            }
        }
        return false;
    }

  private:
    std::array<unsigned, 17U> count_{};
    std::array<unsigned, 17U> first_{};
    std::array<unsigned, 17U> start_{};
    std::array<unsigned, 496U> symbols_{};
    unsigned maximum_{};
};

[[nodiscard]] inline Byte subtract_length(Byte previous, unsigned delta) noexcept {
    return static_cast<Byte>((static_cast<unsigned>(previous) + 17U - delta) % 17U);
}

// Tree descriptions use a fresh 20-symbol pretree per part. The decoded
// length state persists across compressed blocks within this one window.
[[nodiscard]] inline bool lengths(Words& bits, std::span<Byte> target) noexcept {
    std::array<Byte, 20U> pre_lengths{};
    for (auto& length : pre_lengths) {
        unsigned value{};
        if (!bits.take(4U, value)) {
            return false;
        }
        length = static_cast<Byte>(value);
    }
    Alphabet pre;
    if (!pre.set(pre_lengths, false)) {
        return false;
    }
    std::size_t cursor = 0U;
    while (cursor < target.size()) {
        unsigned token{};
        if (!pre.next(bits, token)) {
            return false;
        }
        if (token <= 16U) {
            target[cursor] = subtract_length(target[cursor], token);
            ++cursor;
            continue;
        }
        unsigned extra{};
        const unsigned width = token == 17U ? 4U : token == 18U ? 5U : 1U;
        if (!bits.take(width, extra)) {
            return false;
        }
        const auto repetitions = static_cast<std::size_t>(extra + (token == 18U ? 20U : 4U));
        if (repetitions > target.size() - cursor) {
            return false;
        }
        Byte value{};
        if (token == 19U) {
            unsigned delta{};
            if (!pre.next(bits, delta) || delta > 16U) {
                return false;
            }
            value = subtract_length(target[cursor], delta);
        }
        std::fill_n(target.data() + cursor, repetitions, value);
        cursor += repetitions;
    }
    return true;
}

[[nodiscard]] inline unsigned slot_width(unsigned slot) noexcept {
    return slot < 4U ? 0U : slot / 2U - 1U;
}

[[nodiscard]] inline unsigned slot_start(unsigned slot) noexcept {
    unsigned base{};
    for (unsigned i = 0U; i < slot; ++i) {
        base += 1U << slot_width(i);
    }
    return base;
}

class Decoder final {
  public:
    Decoder(View body, Mut scratch) noexcept : bits_(body), scratch_(scratch) {}

    [[nodiscard]] Err run() noexcept {
        while (used_ < scratch_.size()) {
            unsigned type{}, full{}, extent{};
            if (!bits_.take(3U, type) || !bits_.take(1U, full)) {
                return Err::input;
            }
            if (type < 1U || type > 3U) {
                return Err::block;
            }
            if (full != 0U) {
                extent = static_cast<unsigned>(window_bytes);
            } else if (!bits_.take(16U, extent)) {
                return Err::input;
            }
            if (extent == 0U || extent > scratch_.size() - used_) {
                return Err::extent;
            }
            const std::size_t end = used_ + extent;
            const auto error = type == 3U ? uncompressed(end) : compressed(type, end);
            if (error != Err::none) {
                return error;
            }
            if (used_ != end) {
                return Err::block;
            }
        }
        return bits_.exhausted() ? Err::none : Err::padding;
    }

  private:
    [[nodiscard]] Err uncompressed(std::size_t end) noexcept {
        if (!bits_.raw_boundary()) {
            return bits_.input_or(Err::padding);
        }
        std::array<std::uint32_t, 3U> initial{};
        for (auto& offset : initial) {
            if (!bits_.le32(offset)) {
                return Err::input;
            }
            if (offset == 0U || offset > window_bytes) {
                return Err::recent;
            }
        }
        recent_ = initial;
        if (!bits_.raw(scratch_.subspan(used_, end - used_))) {
            return bits_.input_or(Err::padding);
        }
        used_ = end;
        return Err::none;
    }

    [[nodiscard]] Err compressed(unsigned type, std::size_t end) noexcept {
        Alphabet aligned;
        if (type == 2U) {
            std::array<Byte, 8U> codes{};
            for (auto& code : codes) {
                unsigned length{};
                if (!bits_.take(3U, length)) {
                    return Err::input;
                }
                code = static_cast<Byte>(length);
            }
            if (!aligned.set(codes, true)) {
                return Err::tree;
            }
        }
        auto main = std::span<Byte>(main_lengths_);
        if (!lengths(bits_, main.first(256U)) || !lengths(bits_, main.subspan(256U)) ||
            !lengths(bits_, length_lengths_)) {
            return bits_.input_or(Err::tree);
        }
        Alphabet main_codes;
        Alphabet length_codes;
        if (!main_codes.set(main, false) || !length_codes.set(length_lengths_, true)) {
            return Err::tree;
        }
        while (used_ < end) {
            unsigned symbol{};
            if (!main_codes.next(bits_, symbol)) {
                return bits_.input_or(Err::tree);
            }
            if (symbol < 256U) {
                scratch_[used_++] = static_cast<Byte>(symbol);
                continue;
            }
            const auto match_code = symbol - 256U;
            const auto slot = match_code / 8U;
            unsigned length = match_code % 8U + 2U;
            if (match_code % 8U == 7U) {
                unsigned longer{};
                if (!length_codes.next(bits_, longer)) {
                    return bits_.input_or(Err::tree);
                }
                length += longer;
            }
            unsigned offset{};
            if (slot < 3U) {
                offset = recent_[slot];
                std::swap(recent_[slot], recent_[0U]);
            } else {
                const auto width = slot_width(slot);
                unsigned low{};
                if (type == 2U && width >= 3U) {
                    unsigned high{};
                    if (!bits_.take(width - 3U, high) || !aligned.next(bits_, low)) {
                        return bits_.input_or(Err::tree);
                    }
                    low += high * 8U;
                } else if (!bits_.take(width, low)) {
                    return Err::input;
                }
                offset = slot_start(slot) - 2U + low;
                recent_[2U] = recent_[1U];
                recent_[1U] = recent_[0U];
                recent_[0U] = offset;
            }
            if (offset == 0U || offset > used_ || length > end - used_) {
                return Err::match;
            }
            for (unsigned i = 0U; i < length; ++i) {
                scratch_[used_] = scratch_[used_ - offset];
                ++used_;
            }
        }
        return Err::none;
    }

    Words bits_;
    Mut scratch_;
    std::size_t used_{};
    std::array<Byte, 496U> main_lengths_{};
    std::array<Byte, 249U> length_lengths_{};
    std::array<std::uint32_t, 3U> recent_{1U, 1U, 1U};
};

// WIM's independent-window x86 translation uses the fixed nominal file
// extent and window-relative positions. Do not interpret the last ten bytes.
inline void undo_x86(Mut window) noexcept {
    constexpr std::int64_t nominal = 12000000;
    if (window.size() <= 10U) {
        return;
    }
    std::size_t cursor{};
    while (cursor < window.size() - 10U) {
        if (window[cursor] != 0xe8U) {
            ++cursor;
            continue;
        }
        std::uint32_t encoded{};
        for (unsigned i = 0U; i < 4U; ++i) {
            encoded |= static_cast<std::uint32_t>(window[cursor + 1U + i]) << (8U * i);
        }
        const auto absolute = encoded <= 0x7fffffffU ? static_cast<std::int64_t>(encoded)
                                                     : static_cast<std::int64_t>(encoded) - 0x100000000LL;
        const auto position = static_cast<std::int64_t>(cursor);
        if (absolute >= -position && absolute < nominal) {
            const auto relative = absolute >= 0 ? absolute - position : absolute + nominal;
            const auto bits = static_cast<std::uint32_t>(relative);
            for (unsigned i = 0U; i < 4U; ++i) {
                window[cursor + 1U + i] = static_cast<Byte>(bits >> (8U * i));
            }
        }
        cursor += 5U;
    }
}

}  // namespace detail

[[nodiscard]] inline Result decode_window(std::span<const std::uint8_t> encoded,
                                          std::span<std::uint8_t> destination) noexcept {
    if (destination.empty() || destination.size() > window_bytes || encoded.empty() || encoded.size() > encoded_limit ||
        encoded.size() % 2U != 0U) {
        return {Err::extent, 0U};
    }
    std::array<std::uint8_t, window_bytes> private_window{};
    const auto out = std::span<std::uint8_t>(private_window).first(destination.size());
    detail::Decoder decoder(encoded, out);
    const auto status = decoder.run();
    if (status != Err::none) {
        return {status, 0U};
    }
    detail::undo_x86(out);
    std::copy(out.begin(), out.end(), destination.begin());
    return {Err::none, destination.size()};
}

}  // namespace flitz::research::wim::lzx32
