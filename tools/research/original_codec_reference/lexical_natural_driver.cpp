#include "lexical_substitution_reference.hpp"
#include <array>
#include <cstdio>
#include <iostream>
#include <span>
namespace lex = flitzzip::research::lexical;
int main() {
    try {
        std::array<char, lex::kMax + 1U> source{};
        std::cin.read(source.data(), static_cast<std::streamsize>(source.size()));
        const auto n = std::cin.gcount();
        if (std::cin.bad() || n < 0 || static_cast<std::size_t>(n) > lex::kMax)
            return 2;
        const auto raw = std::as_bytes(std::span{source.data(), static_cast<std::size_t>(n)});
        const auto selected = lex::encode(raw, 9U);
        if (lex::decode(selected.baseline) != lex::Bytes(raw.begin(), raw.end()) ||
            lex::decode(selected.chosen) != lex::Bytes(raw.begin(), raw.end()))
            return 3;
        std::printf("FZLEX_NATURAL input=%zu baseline=%zu chosen=%zu mode=%u entries=%u attempts=%zu\n", raw.size(),
                    selected.baseline.size(), selected.chosen.size(), lex::atom::get(selected.chosen, 20U, 4U),
                    lex::atom::get(selected.chosen, 24U, 4U), selected.tried);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
