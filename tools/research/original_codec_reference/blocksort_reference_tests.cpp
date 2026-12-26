#include "blocksort_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
namespace bs = flitzzip::research::cyclic_blocksort;
using bs::Bytes;
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}
template <typename F> void refuses(F&& call) {
    bool rejected = false;
    try {
        std::forward<F>(call)();
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "expected blocksort refusal");
}
// Deliberately simple independent oracle: compare every symbol of each
// rotation; no rank doubling or LF map is shared.
bs::Transform naive(const Bytes& source) {
    check(!source.empty() && source.size() <= 8U, "naive oracle bound");
    std::vector<unsigned> symbols;
    for (auto item : source) {
        symbols.push_back(std::to_integer<unsigned>(item) + 1U);
    }
    symbols.push_back(0U);
    std::vector<std::size_t> order(symbols.size());
    std::iota(order.begin(), order.end(), std::size_t{0U});
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        for (std::size_t j = 0; j < symbols.size(); ++j) {
            const auto ak = symbols[(a + j) % symbols.size()];
            const auto bk = symbols[(b + j) % symbols.size()];
            if (ak != bk) {
                return ak < bk;
            }
        }
        return a < b;
    });
    bs::Transform result{};
    for (std::size_t i = 0; i < order.size(); ++i) {
        const auto previous = (order[i] + symbols.size() - 1U) % symbols.size();
        if (symbols[previous] == 0U) {
            result.primary = i;
        } else {
            result.column.push_back(static_cast<std::byte>(symbols[previous] - 1U));
        }
    }
    return result;
}
void exhaustive() {
    const std::array<std::byte, 3U> alphabet{std::byte{0}, std::byte{1}, std::byte{255}};
    std::size_t cases = 0;
    for (std::size_t length = 1U, count = 3U; length <= 8U; ++length, count *= 3U) {
        for (std::size_t ordinal = 0; ordinal < count; ++ordinal) {
            auto cursor = ordinal;
            Bytes input(length);
            for (auto& item : input) {
                item = alphabet[cursor % alphabet.size()];
                cursor /= alphabet.size();
            }
            const auto expected = naive(input);
            const auto transformed = bs::sort(input);
            check(expected == transformed, "independent exact cyclic order");
            check(bs::restore(transformed.column, transformed.primary) == input, "exact independent inverse");
            const auto ranks = bs::recency(transformed.column);
            check(bs::inverse_recency(ranks) == transformed.column, "exact recency rank inverse");
            ++cases;
        }
    }
    check(cases == 9840U, "exhaustive exact coverage");
    std::cout << "ENUMERATED ternary_rows=" << cases << '\n';
}
void bounded_controls() {
    refuses([] { (void)bs::sort({}); });
    refuses([] { (void)bs::restore({}, 0U); });
    refuses([] { (void)bs::sort(Bytes(bs::kMax + 1U)); });
    refuses([] { (void)bs::restore(Bytes(bs::kMax + 1U), 0U); });
    refuses([] { (void)bs::restore(Bytes{std::byte{0}}, 2U); });
    refuses([] { (void)bs::restore(Bytes{std::byte{0}, std::byte{0}}, 0U); });
    refuses([] { (void)bs::recency(Bytes(bs::kMax + 1U)); });
    refuses([] { (void)bs::inverse_recency(Bytes(bs::kMax + 1U)); });
    check(bs::recency({}).empty() && bs::inverse_recency({}).empty(), "empty recency parity");
    const Bytes simple{std::byte{'A'}, std::byte{'A'}, std::byte{'B'}, std::byte{'A'}};
    const Bytes ranks{std::byte{'A'}, std::byte{0}, std::byte{'B'}, std::byte{1}};
    check(bs::recency(simple) == ranks && bs::inverse_recency(ranks) == simple, "independent recency control");
    std::vector<Bytes> maximum(3U, Bytes(bs::kMax));
    std::uint32_t state = 0x7d31ca91U;
    for (std::size_t i = 0; i < bs::kMax; ++i) {
        maximum[1][i] = static_cast<std::byte>(i % 7U);
        state ^= state << 13U;
        state ^= state >> 17U;
        state ^= state << 5U;
        maximum[2][i] = bs::byte(state);
    }
    for (const auto& source : maximum) {
        const auto encoded = bs::sort(source);
        check(encoded.column.size() == bs::kMax && encoded.primary <= bs::kMax, "actual max extent");
        check(bs::restore(encoded.column, encoded.primary) == source, "actual max exact inverse");
        check(bs::inverse_recency(bs::recency(encoded.column)) == encoded.column, "actual max recency inverse");
    }
    std::cout << "BOUND max_rows=3 max_bytes=65536 refusals=8\n";
}
}  // namespace

int main() {
    try {
        exhaustive();
        bounded_controls();
        std::cout << "FLITZ_CYCLIC_BLOCKSORT_R1 exact_oracle=YES inverse=YES ratio=UNASSESSED product=NO gpu=NO\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "CYCLIC_BLOCKSORT_HOLD " << error.what() << '\n';
        return 1;
    }
}
