#include "lexical_substitution_reference.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string_view>

namespace lex = flitzzip::research::lexical;
namespace atom = flitzzip::research::direct_atom;
using atom::Bytes;

namespace {
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("lexical test refusal");
}
template <class F> void reject(F action) {
    bool refused = false;
    try {
        action();
    } catch (const std::exception&) {
        refused = true;
    }
    require(refused);
}
Bytes text(std::string_view value) {
    if (value.empty())
        return {};
    const auto bytes = std::as_bytes(std::span{value.data(), value.size()});
    return Bytes(bytes.begin(), bytes.end());
}
Bytes repeated(std::string_view value, std::size_t count) {
    Bytes out;
    for (std::size_t i = 0; i < count; ++i)
        atom::append(out, text(value));
    return out;
}
void replace_crc(Bytes& wire) {
    lex::detail::set_frame_crc(wire);
}
}  // namespace

int main() {
    try {
        auto typed = repeated("alpha_token beta_token gamma_token alpha_token\n", 37U);
        auto embedded = typed;
        for (unsigned i = 0; i < 256U; ++i)
            embedded.push_back(static_cast<std::byte>(i));
        Bytes arbitrary;
        for (unsigned outer = 0; outer < 5U; ++outer)
            for (unsigned i = 0; i < 256U; ++i)
                arbitrary.push_back(static_cast<std::byte>(i));
        auto maximal = repeated("word_token ", lex::kMax / 11U);
        maximal.resize(lex::kMax, std::byte{0x20});
        const std::array<Bytes, 6U> cases{Bytes{}, text("single"), typed, embedded, arbitrary, maximal};
        std::size_t transform_count = 0U, measured = 0U, refused = 0U;
        for (const auto& data : cases) {
            for (const auto limit : lex::kLimits) {
                if (auto t = lex::transform(data, limit)) {
                    require(lex::restore(t->body, t->count, data.size()) == data);
                    require(lex::transform(data, limit)->body == t->body);
                    ++transform_count;
                }
            }
            std::size_t prior = lex::kFixed + data.size();
            for (const unsigned effort : {1U, 5U, 9U}) {
                // The maximum geometry transform is exercised above; cap
                // entropy work on this authored size-boundary control.
                if (data.size() == lex::kMax && effort != 1U)
                    continue;
                const auto result = lex::encode(data, effort);
                require(lex::decode(result.baseline) == data);
                require(lex::decode(result.chosen) == data);
                require(result.chosen.size() <= result.baseline.size() && result.chosen.size() <= prior);
                prior = result.chosen.size();
                ++measured;
            }
        }
        const auto candidate = lex::transform(typed, 4U);
        require(candidate.has_value());
        const auto malformed = [&](Bytes data, std::uint32_t count, std::size_t logical) {
            reject([&] { (void)lex::restore(data, count, logical); });
            ++refused;
        };
        malformed({}, 1U, 1U);
        malformed(candidate->body, 0U, typed.size());
        malformed(candidate->body, 129U, typed.size());
        malformed(candidate->body, candidate->count, typed.size() - 1U);
        auto escaped_tail = candidate->body;
        escaped_tail.push_back(escaped_tail[0]);
        malformed(escaped_tail, candidate->count, typed.size());
        const auto duplicate = Bytes{std::byte{0},   std::byte{1},   std::byte{4},  std::byte{'w'}, std::byte{'o'},
                                     std::byte{'r'}, std::byte{'d'}, std::byte{2},  std::byte{4},   std::byte{'w'},
                                     std::byte{'o'}, std::byte{'r'}, std::byte{'d'}};
        malformed(duplicate, 2U, 1U);
        const auto nonword = Bytes{std::byte{0},   std::byte{1},   std::byte{4},  std::byte{'w'},
                                   std::byte{' '}, std::byte{'r'}, std::byte{'d'}};
        malformed(nonword, 1U, 1U);
        const auto valid = lex::encode(typed, 9U).chosen;
        auto corrupt = valid;
        corrupt.back() ^= std::byte{1};
        reject([&] { (void)lex::decode(corrupt); });
        ++refused;
        corrupt = valid;
        corrupt[20] = std::byte{99};
        replace_crc(corrupt);
        reject([&] { (void)lex::decode(corrupt); });
        ++refused;
        corrupt = valid;
        corrupt.pop_back();
        reject([&] { (void)lex::decode(corrupt); });
        ++refused;
        reject([&] { (void)lex::encode(typed, 0U); });
        ++refused;
        reject([&] { (void)lex::transform(typed, 129U); });
        ++refused;
        const Bytes equal_body{std::byte{0},   std::byte{1},   std::byte{4}, std::byte{'w'}, std::byte{'o'},
                               std::byte{'r'}, std::byte{'d'}, std::byte{1}, std::byte{1},   std::byte{1},
                               std::byte{0},   std::byte{0},   std::byte{0}, std::byte{0}};
        auto equal_source = text("wordwordword");
        equal_source.insert(equal_source.end(), 2U, std::byte{0});
        require(equal_body.size() == equal_source.size() &&
                lex::restore(equal_body, 1U, equal_source.size()) == equal_source);
        const auto equal_wire = lex::detail::wire(equal_source, 2U, 1U, equal_body.size(), equal_body);
        reject([&] { (void)lex::decode(equal_wire); });
        ++refused;
        require(refused == 13U);
        std::printf(
            "FZLEX_ORIGINAL_REFERENCE cases=6 transforms=%zu frames=%zu refusals=%zu source=AUTHORED shipping=NO\n",
            transform_count, measured, refused);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
