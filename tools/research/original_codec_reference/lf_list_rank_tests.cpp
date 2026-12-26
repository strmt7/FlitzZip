// Original private parallel-shape inverse controls; no hardware claim.
#include "lf_list_rank.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <vector>

namespace {
namespace bs = flitzzip::research::cyclic_blocksort;
namespace lr = flitzzip::research::lf_list_rank;
using bs::Bytes;
void need(bool value) {
    if (!value) {
        throw std::runtime_error("parallel LF control");
    }
}
unsigned wanted_rounds(std::size_t n) {
    unsigned rounds = 0U;
    while (n > 1U) {
        n = n / 2U + n % 2U;
        ++rounds;
    }
    return rounds;
}
Bytes ternary(std::size_t n, std::size_t word) {
    Bytes out(n);
    for (auto& value : out) {
        value = bs::byte(static_cast<unsigned>(word % 3U) * 127U);
        word /= 3U;
    }
    return out;
}
void positive(const Bytes& data) {
    const auto t = bs::sort(data);
    const auto ordinary = bs::restore(t.column, t.primary);
    const auto candidate = lr::restore(t.column, t.primary);
    need(candidate.bytes == data && ordinary == data);
    need(candidate.rounds == wanted_rounds(data.size()) && candidate.node_bytes == 16U * (data.size() + 1U) &&
         candidate.updates == candidate.rounds * (data.size() + 1U));
}
}  // namespace

int main() {
    try {
        std::size_t positive_count = 0U, combinations = 1U;
        for (std::size_t n = 1U; n <= 8U; ++n) {
            combinations *= 3U;
            for (std::size_t word = 0U; word < combinations; ++word) {
                positive(ternary(n, word));
                ++positive_count;
            }
        }
        need(positive_count == 9840U);
        std::size_t accepted = 0U, refused = 0U;
        combinations = 1U;
        for (std::size_t n = 1U; n <= 5U; ++n) {
            combinations *= 3U;
            for (std::size_t word = 0U; word < combinations; ++word) {
                const auto arbitrary_column = ternary(n, word);
                for (std::size_t primary = 0U; primary <= n; ++primary) {
                    const auto baseline = [&]() -> std::optional<Bytes> {
                        try {
                            return bs::restore(arbitrary_column, primary);
                        } catch (const std::invalid_argument&) {
                            return std::nullopt;
                        }
                    }();
                    const auto candidate = [&]() -> std::optional<Bytes> {
                        try {
                            return lr::restore(arbitrary_column, primary).bytes;
                        } catch (const std::invalid_argument&) {
                            return std::nullopt;
                        }
                    }();
                    need(candidate == baseline);
                    if (candidate) {
                        ++accepted;
                    } else {
                        ++refused;
                    }
                }
            }
        }
        need(accepted == 363U && refused == 1641U);
        Bytes uniform(bs::kMax, std::byte{}), periodic(bs::kMax), random(bs::kMax);
        std::uint32_t state = 0x4abc193bU;
        for (std::size_t i = 0U; i < bs::kMax; ++i) {
            periodic[i] = bs::byte(static_cast<unsigned>((i / 9U + i % 7U) & 255U));
            state ^= state << 13U;
            state ^= state >> 17U;
            state ^= state << 5U;
            random[i] = bs::byte(state & 255U);
        }
        for (const auto* data : {&uniform, &periodic, &random}) {
            positive(*data);
        }
        for (const auto& [data, primary] :
             std::array<std::pair<Bytes, std::size_t>, 2U>{{{Bytes{}, 0U}, {Bytes{std::byte{1U}}, 2U}}}) {
            try {
                (void)lr::restore(data, primary);
                throw std::runtime_error("invalid list rank extent accepted");
            } catch (const std::invalid_argument&) {
                ++refused;
            }
        }
        need(refused == 1643U);
        std::cout << "FLITZ_LF_LIST_RANK_R0 PASS tiny=" << positive_count << " arbitrary_accept=" << accepted
                  << " refused=" << refused << " max_cases=3 max_rows=65537 rounds=16 node_bytes=1048592"
                  << " updates=1048592 device=NO product=NO\n";
        return 0;
    } catch (const std::exception&) {
        std::cerr << "FLITZ_LF_LIST_RANK_R0 HOLD\n";
        return 78;
    }
}
