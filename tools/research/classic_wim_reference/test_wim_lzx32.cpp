#include "wim_lzx32_decode.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace lzx = flitz::research::wim::lzx32;
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using Lens = std::array<Byte, 496U>;
using SmallLens = std::array<Byte, 249U>;
using AlignLens = std::array<Byte, 8U>;

void need(bool valid, const char* reason) {
    if (!valid) {
        throw std::runtime_error(reason);
    }
}

Bytes text(std::string_view input) {
    Bytes out;
    for (const char v : input) {
        out.push_back(static_cast<Byte>(v));
    }
    return out;
}

// Independent fixture emitter. This encodes authored field values, not the
// candidate decoder's internal representation. Canonical codes are emitted
// from an ascending list of (length,symbol) pairs.
class Writer final {
  public:
    void put(unsigned value, unsigned width) {
        need(width <= 16U && value < (1U << width), "fixture field");
        for (unsigned left = width; left != 0U; --left) {
            word_ = word_ * 2U + ((value >> (left - 1U)) & 1U);
            ++filled_;
            if (filled_ == 16U) {
                bytes_.push_back(static_cast<Byte>(word_));
                bytes_.push_back(static_cast<Byte>(word_ >> 8U));
                filled_ = 0U;
                word_ = 0U;
            }
        }
    }

    void align(bool require_extra) {
        if (filled_ != 0U) {
            put(0U, 16U - filled_);
        } else if (require_extra) {
            put(0U, 16U);
        }
    }

    void dword(std::uint32_t value) {
        need(filled_ == 0U, "fixture byte boundary");
        for (unsigned i = 0U; i < 4U; ++i) {
            bytes_.push_back(static_cast<Byte>(value >> (8U * i)));
        }
    }

    void raw(std::span<const Byte> data) {
        need(filled_ == 0U, "fixture raw boundary");
        bytes_.insert(bytes_.end(), data.begin(), data.end());
        if (data.size() % 2U != 0U) {
            bytes_.push_back(0U);
        }
    }

    [[nodiscard]] unsigned pending() const {
        return filled_;
    }

    [[nodiscard]] Bytes finish() {
        align(false);
        return std::move(bytes_);
    }

  private:
    Bytes bytes_;
    unsigned word_{};
    unsigned filled_{};
};

void symbol(Writer& out, std::span<const Byte> lengths, unsigned wanted) {
    std::vector<std::pair<unsigned, unsigned>> ordered;
    for (std::size_t i = 0U; i < lengths.size(); ++i) {
        if (lengths[i] != 0U) {
            ordered.emplace_back(lengths[i], static_cast<unsigned>(i));
        }
    }
    std::sort(ordered.begin(), ordered.end());
    unsigned next{};
    unsigned previous{};
    for (const auto& [width, value] : ordered) {
        next <<= width - previous;
        if (value == wanted) {
            out.put(next, width);
            return;
        }
        ++next;
        previous = width;
    }
    throw std::runtime_error("unknown fixture symbol");
}

std::array<Byte, 20U> preamble(Writer& out) {
    std::array<Byte, 20U> table{};
    for (std::size_t i = 0U; i < table.size(); ++i) {
        table[i] = i < 12U ? 4U : 5U;
        out.put(table[i], 4U);
    }
    return table;
}

void tree(Writer& out, std::span<const Byte> before, std::span<const Byte> after) {
    need(before.size() == after.size(), "fixture tree extent");
    const auto pre = preamble(out);
    std::size_t i{};
    while (i < after.size()) {
        std::size_t count = 1U;
        while (count < after.size() - i && after[i + count] == after[i]) {
            ++count;
        }
        if (after[i] == 0U && count >= 20U) {
            const auto used = (std::min)(count, std::size_t{51U});
            symbol(out, pre, 18U);
            out.put(static_cast<unsigned>(used - 20U), 5U);
            i += used;
        } else if (after[i] == 0U && count >= 4U) {
            const auto used = (std::min)(count, std::size_t{19U});
            symbol(out, pre, 17U);
            out.put(static_cast<unsigned>(used - 4U), 4U);
            i += used;
        } else if (after[i] != 0U && count >= 4U) {
            const auto used = (std::min)(count, std::size_t{5U});
            symbol(out, pre, 19U);
            out.put(static_cast<unsigned>(used - 4U), 1U);
            const auto delta = static_cast<unsigned>(before[i]) + 17U - after[i];
            symbol(out, pre, delta % 17U);
            i += used;
        } else {
            const auto delta = static_cast<unsigned>(before[i]) + 17U - after[i];
            symbol(out, pre, delta % 17U);
            ++i;
        }
    }
}

void head(Writer& out, unsigned type, unsigned extent, bool full = false) {
    out.put(type, 3U);
    out.put(full ? 1U : 0U, 1U);
    if (!full) {
        out.put(extent, 16U);
    }
}

void raw_block(Writer& out, std::span<const Byte> bytes, std::array<std::uint32_t, 3U> recent = {1U, 1U, 1U},
               bool full = false) {
    head(out, 3U, static_cast<unsigned>(bytes.size()), full);
    out.align(true);
    for (const auto v : recent) {
        out.dword(v);
    }
    out.raw(bytes);
}

struct Trees {
    Lens main{};
    SmallLens length{};
};

void compressed_head(Writer& out, unsigned type, unsigned extent, Trees& previous, const Lens& main,
                     const SmallLens& length = {}, const AlignLens& aligned = {}, bool full = false) {
    head(out, type, extent, full);
    if (type == 2U) {
        for (const auto width : aligned) {
            out.put(width, 3U);
        }
    }
    const auto prior = std::span<const Byte>(previous.main);
    const auto next = std::span<const Byte>(main);
    tree(out, prior.first(256U), next.first(256U));
    tree(out, prior.subspan(256U), next.subspan(256U));
    tree(out, previous.length, length);
    previous.main = main;
    previous.length = length;
}

constexpr unsigned match_code(unsigned slot, unsigned length_class) {
    return 256U + slot * 8U + length_class;
}

void valid(std::span<const Byte> encoded, std::span<const Byte> expected) {
    Bytes output(expected.size() + 2U, 0x9dU);
    const auto target = std::span<Byte>(output).subspan(1U, expected.size());
    const auto result = lzx::decode_window(encoded, target);
    need(static_cast<bool>(result) && result.written == expected.size(), "valid result");
    need(std::equal(target.begin(), target.end(), expected.begin(), expected.end()), "valid payload");
    need(output.front() == 0x9dU && output.back() == 0x9dU, "valid canaries");
}

void rejected(std::span<const Byte> encoded, std::size_t extent, lzx::Err error = lzx::Err::none) {
    Bytes output(extent + 2U, 0x9dU);
    const auto target = std::span<Byte>(output).subspan(1U, extent);
    const auto result = lzx::decode_window(encoded, target);
    need(!static_cast<bool>(result) && result.written == 0U, "invalid accepted");
    need(error == lzx::Err::none || result.error == error, "invalid category");
    need(std::ranges::all_of(output, [](Byte b) { return b == 0x9dU; }), "invalid publication");
}

void test_raw() {
    Writer odd;
    raw_block(odd, text("abc"));
    const auto a = odd.finish();
    valid(a, text("abc"));
    auto damaged = a;
    damaged.back() = 1U;
    rejected(damaged, 3U, lzx::Err::padding);

    Writer both;
    raw_block(both, text("abc"));
    raw_block(both, text("defg"));
    valid(both.finish(), text("abcdefg"));

    Bytes largest(lzx::window_bytes);
    for (std::size_t i = 0U; i < largest.size(); ++i) {
        largest[i] = static_cast<Byte>('A' + i % 23U);
    }
    Writer full;
    raw_block(full, largest, {1U, 2U, 3U}, true);
    valid(full.finish(), largest);
}

Bytes full_verbatim() {
    Writer out;
    Trees prior;
    Lens main{};
    main['A'] = 1U;
    main[match_code(0U, 7U)] = 1U;
    SmallLens length{};
    length[0U] = 1U;
    length[248U] = 1U;
    compressed_head(out, 1U, 32768U, prior, main, length, {}, true);
    symbol(out, main, 'A');
    for (unsigned i = 0U; i < 127U; ++i) {
        symbol(out, main, match_code(0U, 7U));
        symbol(out, length, 248U);
    }
    for (unsigned i = 0U; i < 128U; ++i) {
        symbol(out, main, 'A');
    }
    return out.finish();
}

void test_full_and_truncation() {
    const auto encoded = full_verbatim();
    const Bytes exact(lzx::window_bytes, 'A');
    valid(encoded, exact);
    rejected(encoded, lzx::window_bytes - 1U, lzx::Err::extent);
    for (std::size_t cut = 0U; cut < encoded.size(); ++cut) {
        rejected(std::span<const Byte>(encoded).first(cut), exact.size());
    }
    auto trailer = encoded;
    trailer.push_back(0U);
    trailer.push_back(0U);
    rejected(trailer, exact.size(), lzx::Err::padding);
}

void test_recent() {
    Writer out;
    raw_block(out, text("abcde"), {1U, 2U, 3U});
    Lens main{};
    main['X'] = 2U;
    main[match_code(0U, 0U)] = 2U;
    main[match_code(1U, 0U)] = 2U;
    main[match_code(2U, 0U)] = 2U;
    Trees prior;
    compressed_head(out, 1U, 6U, prior, main);
    symbol(out, main, match_code(1U, 0U));
    symbol(out, main, match_code(2U, 0U));
    symbol(out, main, match_code(0U, 0U));
    valid(out.finish(), text("abcdedeedee"));
}

void test_verbatim_offset() {
    Writer out;
    raw_block(out, text("abcdefghijklmnop"));
    Lens main{};
    main['X'] = 1U;
    main[match_code(6U, 0U)] = 1U;
    Trees prior;
    compressed_head(out, 1U, 2U, prior, main);
    symbol(out, main, match_code(6U, 0U));
    out.put(3U, 2U);
    valid(out.finish(), text("abcdefghijklmnophi"));
}

void test_aligned_offset() {
    Writer out;
    raw_block(out, text("0123456789abcdefghijklmnopqrstuv"));
    Lens main{};
    main['X'] = 1U;
    main[match_code(8U, 0U)] = 1U;
    AlignLens aligned{};
    aligned[3U] = 1U;
    aligned[4U] = 1U;
    Trees prior;
    compressed_head(out, 2U, 2U, prior, main, {}, aligned);
    symbol(out, main, match_code(8U, 0U));
    symbol(out, aligned, 3U);
    valid(out.finish(), text("0123456789abcdefghijklmnopqrstuvfg"));
}

void test_tree_state_and_runs() {
    Writer out;
    Trees prior;
    Lens first{};
    first['A'] = 1U;
    first['B'] = 1U;
    compressed_head(out, 1U, 2U, prior, first);
    symbol(out, first, 'A');
    symbol(out, first, 'B');

    Lens second{};
    second['A'] = 1U;
    second['C'] = 1U;
    compressed_head(out, 1U, 2U, prior, second);
    symbol(out, second, 'C');
    symbol(out, second, 'A');

    // The four consecutive nonzero lengths exercise pretree token 19.
    Lens third{};
    for (unsigned i = 0U; i < 4U; ++i) {
        third['M' + i] = 2U;
    }
    compressed_head(out, 1U, 4U, prior, third);
    for (unsigned i = 0U; i < 4U; ++i) {
        symbol(out, third, 'M' + i);
    }
    valid(out.finish(), text("ABCAMNOP"));
}

void test_raw_boundary_after_compressed() {
    // At least one of these payload lengths makes the following raw header end
    // exactly at a word boundary. Exercise all 16 word phases with the same
    // independent expected outputs.
    for (unsigned count = 1U; count <= 16U; ++count) {
        Writer out;
        Trees prior;
        Lens main{};
        main['A'] = 1U;
        main['B'] = 1U;
        compressed_head(out, 1U, count, prior, main);
        for (unsigned i = 0U; i < count; ++i) {
            symbol(out, main, 'A');
        }
        raw_block(out, text("xyz"));
        Bytes expected(count, 'A');
        const auto suffix = text("xyz");
        expected.insert(expected.end(), suffix.begin(), suffix.end());
        valid(out.finish(), expected);
    }
}

void test_x86() {
    Bytes coded(32U, 'A');
    coded[2U] = 0xe8U;
    coded[3U] = 10U;
    std::fill_n(coded.begin() + 4, 3U, 0U);
    coded[8U] = 0xe8U;
    coded[9U] = 0xfdU;
    std::fill_n(coded.begin() + 10, 3U, 0xffU);
    coded[26U] = 0xe8U;
    coded[27U] = 5U;
    std::fill_n(coded.begin() + 28, 3U, 0U);
    Bytes expected = coded;
    expected[3U] = 8U;
    expected[9U] = 0xfdU;
    expected[10U] = 0x1aU;
    expected[11U] = 0xb7U;
    expected[12U] = 0U;
    Writer out;
    raw_block(out, coded);
    valid(out.finish(), expected);
}

void test_extent_and_recent_refusals() {
    Writer out;
    raw_block(out, text("abc"));
    const auto encoded = out.finish();
    rejected({}, 3U, lzx::Err::extent);
    rejected(encoded, 0U, lzx::Err::extent);
    rejected(encoded, lzx::window_bytes + 1U, lzx::Err::extent);
    rejected(Bytes(lzx::encoded_limit + 2U, 0U), 3U, lzx::Err::extent);
    rejected(encoded, 2U, lzx::Err::extent);

    Writer zero;
    head(zero, 1U, 0U);
    rejected(zero.finish(), 1U, lzx::Err::extent);
    Writer mode;
    head(mode, 4U, 1U);
    rejected(mode.finish(), 1U, lzx::Err::block);

    for (const auto offset : {0U, 65537U, 32769U}) {
        Writer bad;
        raw_block(bad, text("abc"), {offset, 1U, 1U});
        rejected(bad.finish(), 3U, lzx::Err::recent);
    }
}

void test_tree_refusals() {
    for (unsigned mode = 0U; mode < 3U; ++mode) {
        Writer out;
        Trees prior;
        Lens main{};
        if (mode != 0U) {
            main['A'] = 1U;
        }
        if (mode == 2U) {
            main['B'] = 1U;
            main['C'] = 1U;
        }
        compressed_head(out, 1U, 1U, prior, main);
        rejected(out.finish(), 1U, lzx::Err::tree);
    }

    Writer no_pre;
    head(no_pre, 1U, 1U);
    for (unsigned i = 0U; i < 20U; ++i) {
        no_pre.put(0U, 4U);
    }
    rejected(no_pre.finish(), 1U, lzx::Err::tree);

    Writer run_past;
    head(run_past, 1U, 1U);
    const auto pre = preamble(run_past);
    for (unsigned i = 0U; i < 5U; ++i) {
        symbol(run_past, pre, 18U);
        run_past.put(31U, 5U);
    }
    symbol(run_past, pre, 17U);
    run_past.put(0U, 4U);
    rejected(run_past.finish(), 1U, lzx::Err::tree);

    Writer invalid_delta;
    head(invalid_delta, 1U, 1U);
    const auto delta_pre = preamble(invalid_delta);
    symbol(invalid_delta, delta_pre, 19U);
    invalid_delta.put(0U, 1U);
    symbol(invalid_delta, delta_pre, 17U);
    rejected(invalid_delta.finish(), 1U, lzx::Err::tree);
}

void test_match_refusals() {
    Lens main{};
    main['A'] = 1U;
    main[match_code(0U, 0U)] = 1U;

    Writer history;
    Trees prior;
    compressed_head(history, 1U, 2U, prior, main);
    symbol(history, main, match_code(0U, 0U));
    rejected(history.finish(), 2U, lzx::Err::match);

    Writer crossing;
    Trees again;
    compressed_head(crossing, 1U, 2U, again, main);
    symbol(crossing, main, 'A');
    symbol(crossing, main, match_code(0U, 0U));
    rejected(crossing.finish(), 2U, lzx::Err::match);

    Lens longer{};
    longer['A'] = 1U;
    longer[match_code(0U, 7U)] = 1U;
    Writer no_length;
    Trees third;
    compressed_head(no_length, 1U, 12U, third, longer);
    symbol(no_length, longer, 'A');
    symbol(no_length, longer, match_code(0U, 7U));
    rejected(no_length.finish(), 12U, lzx::Err::tree);

    Writer no_aligned;
    raw_block(no_aligned, text("0123456789abcdefghijklmnopqrstuv"));
    Lens aligned_main{};
    aligned_main['A'] = 1U;
    aligned_main[match_code(8U, 0U)] = 1U;
    Trees fourth;
    compressed_head(no_aligned, 2U, 2U, fourth, aligned_main);
    symbol(no_aligned, aligned_main, match_code(8U, 0U));
    rejected(no_aligned.finish(), 34U, lzx::Err::tree);
}

void test_padding() {
    Writer invalid;
    head(invalid, 3U, 4U);
    invalid.put(1U, 12U);
    for (unsigned i = 0U; i < 3U; ++i) {
        invalid.dword(1U);
    }
    invalid.raw(text("abcd"));
    rejected(invalid.finish(), 4U, lzx::Err::padding);

    Writer out;
    Trees prior;
    Lens main{};
    main['A'] = 1U;
    main['B'] = 1U;
    compressed_head(out, 1U, 1U, prior, main);
    symbol(out, main, 'A');
    if (out.pending() == 0U) {
        // Use a different complete two-literal payload to guarantee a partial
        // final word; both forms remain independent of the decoder.
        Writer second;
        Trees state;
        compressed_head(second, 1U, 2U, state, main);
        symbol(second, main, 'A');
        symbol(second, main, 'A');
        need(second.pending() != 0U, "fixture terminal partial");
        auto bytes = second.finish();
        valid(bytes, text("AA"));
        bytes[bytes.size() - 2U] |= 1U;
        rejected(bytes, 2U, lzx::Err::padding);
    } else {
        auto bytes = out.finish();
        valid(bytes, text("A"));
        bytes[bytes.size() - 2U] |= 1U;
        rejected(bytes, 1U, lzx::Err::padding);
    }
}
}  // namespace

int main() {
    try {
        test_raw();
        test_full_and_truncation();
        test_recent();
        test_verbatim_offset();
        test_aligned_offset();
        test_tree_state_and_runs();
        test_raw_boundary_after_compressed();
        test_x86();
        test_extent_and_recent_refusals();
        test_tree_refusals();
        test_match_refusals();
        test_padding();
        std::cout << "FLITZ_WIM_LZX32_ORIGINAL tests=12 exact_output=YES canaries=YES "
                     "private_failure=YES publisher_comparator=NO wider_window=NO solid=NO production=NO\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FLITZ_WIM_LZX32_ORIGINAL HOLD " << e.what() << '\n';
        return 1;
    }
}
