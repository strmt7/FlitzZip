#include "original_rans_reference.hpp"
#include "core/rans_block.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace rr = flitzzip::research::rans_reference;
using Bytes = rr::Bytes;
constexpr std::size_t F = 12, H = 8, C = 18, NFamily = 12, NEach = 24;
using Features = std::array<std::uint32_t, F>;
using Costs = std::array<std::size_t, C>;
using Order = std::array<std::size_t, C>;
constexpr std::array<rr::Options, C> options = [] {
    std::array<rr::Options, C> o{};
    std::size_t i = 0;
    for (unsigned p : {10U, 14U})
        for (unsigned c : {0U, 2U, 4U})
            for (unsigned s : {8U, 10U, 12U})
                o[i++] = {p, c, s};
    return o;
}();

void require(bool b, const char* msg) {
    if (!b)
        throw std::runtime_error(msg);
}
std::uint32_t val(std::byte b) {
    return std::to_integer<std::uint32_t>(b);
}
std::byte oct(std::uint32_t x) {
    return static_cast<std::byte>(x & 255U);
}
struct Rng {
    std::uint32_t s;
    std::uint32_t next() {
        s ^= s << 13U;
        s ^= s >> 17U;
        s ^= s << 5U;
        return s;
    }
    std::uint32_t mod(std::uint32_t k) {
        require(k != 0, "PRNG modulus");
        return next() % k;
    }
};
unsigned split(std::size_t family) {
    return family < 6 ? 0U : family < 8 ? 1U : 2U;
}
Bytes sample(std::size_t family, std::size_t member) {
    require(family < NFamily && member < NEach, "sample index");
    auto seed = 0x9E3779B9U ^ (static_cast<std::uint32_t>(family + 1U) * 0x85EBCA6BU) ^
                (static_cast<std::uint32_t>(member + 1U) * 0xC2B2AE35U);
    Rng r{seed == 0 ? 1U : seed};
    const std::size_t n = std::size_t{512} << (member / 6U);
    Bytes b(n);
    const auto base = r.mod(256U);
    const auto alt = base ^ 0xA7U;
    std::uint32_t state = base;
    std::array<std::uint32_t, 32> motif{};
    for (auto& x : motif)
        x = r.mod(256U);
    const auto motif_n = static_cast<std::size_t>(3U + r.mod(22U));
    const auto alphabet = 2U + r.mod(30U);
    std::size_t cursor = 0;
    std::uint32_t token = 0;
    for (std::size_t i = 0; i < n; ++i) {
        std::uint32_t x = 0;
        switch (family) {
        case 0:
            x = (r.mod(100U) < 94U) ? base : r.mod(256U);
            break;
        case 1:
            if (r.mod(13U) == 0U)
                state = (state == base) ? alt : base;
            x = state;
            break;
        case 2:
            x = motif[i % motif_n];
            if (r.mod(97U) == 0U)
                x = r.mod(256U);
            break;
        case 3:
            x = ((static_cast<std::uint32_t>(i) & 3U) << 6U) | (r.mod(5U) << 2U) | r.mod(4U);
            break;
        case 4:
            x = (base + r.mod(alphabet)) & 255U;
            break;
        case 5:
            state = (state + 256U + r.mod(7U) - 3U) & 255U;
            x = state;
            break;
        // Validation-only families have distinct generators.
        case 6:
            x = ((i / 48U) % 3U == 2U) ? r.mod(256U) : motif[(i / 11U) % motif_n];
            break;
        case 7:
            x = ((i & 1U) == 0U) ? ((static_cast<std::uint32_t>(i / 2U) + base) & 255U)
                                 : ((static_cast<std::uint32_t>(i / 2U) >> 8U) & 255U);
            break;
        // Locked test families, never fitted or used to select epoch.
        case 8:
            x = ((i / 23U) % 11U == 7U) ? r.mod(256U) : 0U;
            break;
        case 9: {
            const auto lane = static_cast<std::uint32_t>(i % 7U);
            const auto tick = static_cast<std::uint32_t>(i / 7U);
            x = (lane * 31U + tick * (lane + 1U) + base) & 255U;
            break;
        }
        case 10:
            if (cursor == 0) {
                token = r.mod(8U);
                cursor = static_cast<std::size_t>(2U + r.mod(17U));
            }
            x = motif[(static_cast<std::size_t>(token) * 3U + cursor) % motif.size()];
            --cursor;
            break;
        case 11:
            x = r.mod(256U);
            break;
        default:
            throw std::logic_error("family");
        }
        b[i] = oct(x);
    }
    return b;
}
std::uint32_t q(std::uint64_t numerator, std::uint64_t denom) {
    require(denom > 0U && numerator <= denom, "feature bounds");
    return static_cast<std::uint32_t>(numerator * 256U / denom);
}
Features features(std::span<const std::byte> b) {
    require(b.size() >= 2, "feature length");
    std::array<std::uint32_t, 256> count{};
    std::array<bool, 16> hi{}, lo{};
    std::array<std::uint64_t, 5> eq{};
    constexpr std::array<std::size_t, 5> lag{1, 2, 4, 8, 16};
    std::uint64_t hi_equal = 0, lo_equal = 0;
    for (std::size_t i = 0; i < b.size(); ++i) {
        auto x = val(b[i]);
        ++count[x];
        hi[x >> 4U] = true;
        lo[x & 15U] = true;
        for (std::size_t j = 0; j < lag.size(); ++j)
            if (i >= lag[j] && b[i] == b[i - lag[j]])
                ++eq[j];
        if (i > 0) {
            auto y = val(b[i - 1]);
            hi_equal += (x >> 4U) == (y >> 4U) ? 1U : 0U;
            lo_equal += (x & 15U) == (y & 15U) ? 1U : 0U;
        }
    }
    const auto distinct =
        static_cast<std::uint64_t>(std::count_if(count.begin(), count.end(), [](auto n) { return n != 0; }));
    const auto maxcount = *std::max_element(count.begin(), count.end());
    const auto high = static_cast<std::uint64_t>(std::count(hi.begin(), hi.end(), true));
    const auto low = static_cast<std::uint64_t>(std::count(lo.begin(), lo.end(), true));
    Features f{};
    f[0] = q(b.size(), 4096);
    f[1] = q(distinct, 256);
    f[2] = q(count[0], b.size());
    f[3] = q(maxcount, b.size());
    f[4] = q(high, 16);
    f[5] = q(low, 16);
    for (std::size_t j = 0; j < lag.size(); ++j)
        f[6 + j] = q(eq[j], b.size() - lag[j]);
    f[11] = q(hi_equal + lo_equal, 2U * (b.size() - 1U));
    return f;
}
// Independent complete-payload lower bound: serialized positive support does
// not depend on precision (normalization retains every nonzero row symbol).
std::size_t lower(std::span<const std::byte> b, rr::Options op) {
    constexpr std::size_t max_ctx = 16;
    require(op.context_bits <= 4, "profile context");
    std::array<std::array<bool, 256>, max_ctx> seen{};
    const auto seg = std::size_t{1} << op.segment_shift;
    const auto segments = 1U + (b.size() - 1U) / seg;
    for (std::size_t i = 0; i < b.size(); ++i) {
        const auto prev = (i % seg == 0U) ? 0U : val(b[i - 1]);
        seen[prev >> (8U - op.context_bits)][val(b[i])] = true;
    }
    std::size_t model = 0;
    for (const auto& row : seen) {
        const auto n = static_cast<std::size_t>(std::count(row.begin(), row.end(), true));
        if (n != 0)
            model += 2U + (n == 1U ? 1U : 3U * n);
    }
    return 4U + model + 4U * (segments + 1U) + 4U * segments;
}
void cold_payload(const Bytes& p, const Bytes& b, rr::Options op) {
    const flitzzip::GpuRansBlockView view(p, static_cast<std::uint32_t>(b.size()));
    require(view.precision() == op.precision && view.context_bits() == op.context_bits &&
                view.segment_shift() == op.segment_shift,
            "option parity");
    std::vector<std::uint32_t> ws(view.model_workspace_words() + 2U, 0xC0FFEEU);
    Bytes out(b.size() + 2U, std::byte{0x5A});
    view.decode(std::span(out).subspan(1, b.size()), std::span(ws).subspan(1, view.model_workspace_words()));
    require(ws.front() == 0xC0FFEEU && ws.back() == 0xC0FFEEU && out.front() == std::byte{0x5A} &&
                out.back() == std::byte{0x5A},
            "cold guards");
    require(std::equal(b.begin(), b.end(), out.begin() + 1), "cold restored bytes");
}
void u32(Bytes& dst, std::uint32_t v) {
    for (unsigned j = 0; j < 4; ++j)
        dst.push_back(oct(v >> (j * 8U)));
}
std::uint32_t read32(std::span<const std::byte> b, std::size_t pos) {
    require(pos <= b.size() && b.size() - pos >= 4, "frame extent");
    std::uint32_t x = 0;
    for (unsigned i = 0; i < 4; ++i)
        x |= val(b[pos + i]) << (i * 8U);
    return x;
}
struct Winner {
    std::size_t ordinal = C;
    Bytes data;
};
Bytes frame(const Bytes& source, const Winner& w) {
    const auto& body = w.ordinal == C ? source : w.data;
    require(body.size() <= source.size(), "frame size");
    Bytes out{std::byte{'F'}, std::byte{'Z'}, std::byte{'R'}, std::byte{'1'}, oct(w.ordinal == C ? 0U : 1U)};
    u32(out, static_cast<std::uint32_t>(source.size()));
    u32(out, static_cast<std::uint32_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}
void cold_frame(const Bytes& f, const Bytes& source, std::size_t ordinal) {
    require(f.size() >= 13 && f[0] == std::byte{'F'} && f[1] == std::byte{'Z'} && f[2] == std::byte{'R'} &&
                f[3] == std::byte{'1'},
            "frame magic");
    require(read32(f, 5) == source.size() && read32(f, 9) == f.size() - 13U, "frame lengths");
    Bytes body(f.begin() + 13, f.end());
    if (ordinal == C) {
        require(f[4] == oct(0) && body == source, "raw frame");
    } else {
        require(ordinal < C && f[4] == oct(1) && body.size() < source.size(), "entropy frame");
        cold_payload(body, source, options[ordinal]);
    }
}
std::pair<Costs, Winner> oracle(const Bytes& b) {
    Costs costs{};
    costs.fill(b.size());
    Winner w;
    for (std::size_t i = 0; i < C; ++i) {
        auto p = rr::encode(b, options[i], b.size());
        if (p) {
            require(p->size() >= lower(b, options[i]), "lower bound");
            cold_payload(*p, b, options[i]);
            costs[i] = p->size();
            if (w.ordinal == C || p->size() < w.data.size())
                w = {i, std::move(*p)};
        }
    }
    return {costs, std::move(w)};
}
struct Counts {
    std::uint64_t calls = 0, prunes = 0, refusals = 0, updates = 0;
};
Winner search(const Bytes& b, const Order& order, Counts& counts) {
    std::array<bool, C> seen{};
    Winner w;
    for (auto i : order) {
        require(i < C && !seen[i], "order permutation");
        seen[i] = true;
        std::size_t cap = b.size();
        if (w.ordinal != C) {
            cap = w.data.size() + (i < w.ordinal ? 1U : 0U);
            require(cap <= b.size(), "tie cap");
        }
        if (lower(b, options[i]) >= cap) {
            ++counts.prunes;
            continue;
        }
        ++counts.calls;
        auto p = rr::encode(b, options[i], cap);
        if (!p) {
            ++counts.refusals;
            continue;
        }
        if (w.ordinal == C || p->size() < w.data.size() || (p->size() == w.data.size() && i < w.ordinal)) {
            w = {i, std::move(*p)};
            ++counts.updates;
        } else
            throw std::logic_error("strict cap admitted worse");
    }
    return w;
}
struct Model {
    std::array<std::array<std::int32_t, F>, H> w1{};
    std::array<std::int32_t, H> b1{};
    std::array<std::array<std::int32_t, H>, C> w2{};
    std::array<std::int32_t, C> b2{};
};
constexpr std::size_t kMaxModelBytes = 4096U;
constexpr std::string_view kModelHeader = "FLITZ_RANKER_R1 12 8 18\n";

// Input is an already bounded text view. No dynamic token or locale parsing.
Model parse_model(std::string_view text) {
    require(!text.empty() && text.size() <= kMaxModelBytes, "model extent");
    require(text.starts_with(kModelHeader), "model header");
    text.remove_prefix(kModelHeader.size());
    std::size_t ordinal = 0U;
    constexpr std::size_t total = H * F + H + C * H + C;
    const auto get = [&](std::int32_t& v, bool weight) {
        ++ordinal;
        require(ordinal <= total, "model scalar count");
        const char separator = ordinal == total ? '\n' : ' ';
        const auto end = text.find(separator);
        require(end != std::string_view::npos && end > 0U && end <= 11U, "model token extent");
        const auto token = text.substr(0U, end);
        text.remove_prefix(end + 1U);
        const auto digits = token.front() == '-' ? token.substr(1U) : token;
        require(!digits.empty() && (digits.size() == 1U || digits.front() != '0') && token != "-0",
                "model canonical decimal");
        for (const char digit : digits) {
            require(digit >= '0' && digit <= '9', "model decimal digit");
        }
        std::int64_t x = 0;
        const auto result = std::from_chars(token.data(), token.data() + token.size(), x);
        require(result.ec == std::errc{} && result.ptr == token.data() + token.size(), "model decimal parse");
        require(x >= (weight ? -32767LL : -200000000LL) && x <= (weight ? 32767LL : 200000000LL), "model magnitude");
        v = static_cast<std::int32_t>(x);
    };
    Model m;
    for (auto& row : m.w1) {
        for (auto& v : row) {
            get(v, true);
        }
    }
    for (auto& v : m.b1) {
        get(v, false);
    }
    for (auto& row : m.w2) {
        for (auto& v : row) {
            get(v, true);
        }
    }
    for (auto& v : m.b2) {
        get(v, false);
    }
    require(ordinal == total && text.empty(), "model trailing data");
    return m;
}

// The private research runner separately binds the exact file identity/hash.
// These portable checks bound the parser; they do not prove native handle
// identity against a hostile concurrent path replacement.
Model read_model(const std::string& path) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    require(!ec && std::filesystem::is_regular_file(status), "model ordinary file");
    const auto size = std::filesystem::file_size(path, ec);
    require(!ec && size > 0U && size <= kMaxModelBytes, "model file extent");
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "model open");
    std::array<char, kMaxModelBytes + 1U> buffer{};
    in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    const auto received = in.gcount();
    require(in.eof() && !in.bad() && received > 0 && static_cast<std::uintmax_t>(received) == size,
            "model exact bounded read");
    return parse_model(std::string_view(buffer.data(), static_cast<std::size_t>(received)));
}
Order model_order(const Features& x, const Model& m) {
    std::array<std::int64_t, H> h{};
    for (std::size_t j = 0; j < H; ++j) {
        std::int64_t v = m.b1[j];
        for (std::size_t i = 0; i < F; ++i)
            v += static_cast<std::int64_t>(m.w1[j][i]) * x[i];
        h[j] = v <= 0 ? 0 : std::min<std::int64_t>((v + 128) / 256, 2048);
    }
    std::array<std::int64_t, C> s{};
    for (std::size_t j = 0; j < C; ++j) {
        s[j] = m.b2[j];
        for (std::size_t i = 0; i < H; ++i)
            s[j] += static_cast<std::int64_t>(m.w2[j][i]) * h[i];
    }
    Order order{};
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::sort(order.begin(), order.end(), [&](auto a, auto b) { return s[a] < s[b] || (s[a] == s[b] && a < b); });
    return order;
}
void model_controls() {
    constexpr std::size_t total = H * F + H + C * H + C;
    std::string valid(kModelHeader);
    for (std::size_t i = 0U; i < total; ++i) {
        valid += i + 1U == total ? "0\n" : "0 ";
    }
    const auto parsed = parse_model(valid);
    const auto order = model_order(Features{}, parsed);
    for (std::size_t i = 0U; i < C; ++i) {
        require(order[i] == i, "zero model tie order");
    }
    const auto first = kModelHeader.size();
    const auto bias = first + 2U * H * F;
    auto changed = [&](std::size_t pos, const std::string& replacement) {
        auto body = valid;
        body.replace(pos, 1U, replacement);
        return body;
    };
    std::vector<std::string> bad;
    bad.emplace_back();
    bad.emplace_back(kMaxModelBytes + 1U, '0');
    bad.push_back(changed(0U, "X"));
    bad.push_back(changed(first, "+0"));
    bad.push_back(changed(first, "00"));
    bad.push_back(changed(first, "-0"));
    bad.push_back(changed(first, "32768"));
    bad.push_back(changed(first, "123456789012"));
    bad.push_back(changed(first, "x"));
    bad.push_back(changed(bias, "200000001"));
    bad.push_back(changed(first, "0 "));
    bad.push_back(valid.substr(0U, valid.size() - 1U));
    bad.push_back(valid + "0");
    bad.push_back(changed(first, std::string(1U, static_cast<char>(0xFF))));
    for (const auto& body : bad) {
        bool rejected = false;
        try {
            (void)parse_model(body);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "malformed model accepted");
    }
    std::cout << "RANKER_MODEL_CONTROLS valid=1 rejected=" << bad.size() << " bounded=YES tie_order=YES\n";
}
void corpus() {
    std::cout << "family,member,split,n";
    for (std::size_t j = 0; j < F; ++j)
        std::cout << ",f" << j;
    for (std::size_t j = 0; j < C; ++j)
        std::cout << ",c" << j;
    std::cout << ",winner\n";
    for (std::size_t family = 0; family < 8U; ++family)
        for (std::size_t member = 0; member < NEach; ++member) {
            auto b = sample(family, member);
            auto x = features(b);
            auto [cost, w] = oracle(b);
            std::cout << family << ',' << member << ',' << split(family) << ',' << b.size();
            for (auto v : x)
                std::cout << ',' << v;
            for (auto v : cost)
                std::cout << ',' << v;
            std::cout << ',' << w.ordinal << '\n';
        }
}
struct Totals {
    std::uint64_t blocks = 0, raw = 0, framed = 0, compressed = 0, ties = 0, rank = 0, ranked = 0;
    Counts base{}, learn{};
    std::uint64_t base_ns = 0, learn_ns = 0;
};
void eval(const Model& m) {
    std::array<Totals, 3> all{};
    Order baseline{};
    std::iota(baseline.begin(), baseline.end(), std::size_t{0});
    for (std::size_t family = 0; family < NFamily; ++family)
        for (std::size_t member = 0; member < NEach; ++member) {
            auto b = sample(family, member);
            auto [cost, expected] = oracle(b);
            auto& t = all[split(family)];
            Winner w0, w1;
            Counts c0, c1;
            Order ordered{};
            auto timed_base = [&] {
                const auto a = std::chrono::steady_clock::now();
                w0 = search(b, baseline, c0);
                return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - a)
                    .count();
            };
            auto timed_learn = [&] {
                const auto a = std::chrono::steady_clock::now();
                ordered = model_order(features(b), m);
                w1 = search(b, ordered, c1);
                return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - a)
                    .count();
            };
            std::int64_t t0 = 0, t1 = 0;
            if ((family + member) % 2U == 0) {
                t0 = timed_base();
                t1 = timed_learn();
            } else {
                t1 = timed_learn();
                t0 = timed_base();
            }
            require(t0 >= 0 && t1 >= 0, "clock");
            auto f0 = frame(b, w0), f1 = frame(b, w1), fo = frame(b, expected);
            require(w0.ordinal == expected.ordinal && w1.ordinal == expected.ordinal && f0 == f1 && f0 == fo,
                    "lex exact frame parity");
            auto stock = rr::encode_best(b, options, b.size());
            require(bool(stock) == (expected.ordinal != C), "stock best raw");
            if (stock)
                require(stock->ordinal == expected.ordinal && stock->payload == expected.data, "stock best exact");
            cold_frame(f0, b, w0.ordinal);
            cold_frame(f1, b, w1.ordinal);
            require(c0.calls + c0.prunes == C && c1.calls + c1.prunes == C, "complete slate");
            ++t.blocks;
            t.raw += b.size() + 13U;
            t.framed += f0.size();
            t.compressed += expected.ordinal == C ? 0U : 1U;
            if (expected.ordinal != C) {
                t.ties += std::count(cost.begin(), cost.end(), expected.data.size()) > 1 ? 1U : 0U;
                auto i = std::find(ordered.begin(), ordered.end(), expected.ordinal);
                require(i != ordered.end(), "rank winner");
                t.rank += static_cast<std::uint64_t>(i - ordered.begin()) + 1U;
                ++t.ranked;
            }
            t.base.calls += c0.calls;
            t.base.prunes += c0.prunes;
            t.base.refusals += c0.refusals;
            t.base.updates += c0.updates;
            t.learn.calls += c1.calls;
            t.learn.prunes += c1.prunes;
            t.learn.refusals += c1.refusals;
            t.learn.updates += c1.updates;
            t.base_ns += static_cast<std::uint64_t>(t0);
            t.learn_ns += static_cast<std::uint64_t>(t1);
        }
    for (std::size_t i = 0; i < all.size(); ++i) {
        auto& t = all[i];
        std::cout << "split=" << i << " blocks=" << t.blocks << " raw_frame_bytes=" << t.raw
                  << " exact_frame_bytes=" << t.framed << " compressed=" << t.compressed << " ties=" << t.ties
                  << " winner_rank_sum=" << t.rank << " ranked=" << t.ranked << " baseline_calls=" << t.base.calls
                  << " model_calls=" << t.learn.calls << " baseline_prebound=" << t.base.prunes
                  << " model_prebound=" << t.learn.prunes << " baseline_refusals=" << t.base.refusals
                  << " model_refusals=" << t.learn.refusals << " baseline_updates=" << t.base.updates
                  << " model_updates=" << t.learn.updates << " baseline_ns=" << t.base_ns << " model_ns=" << t.learn_ns
                  << " frame_parity=YES cold=YES\n";
    }
}

// New transfer families are disjoint from the fit, validation and original test.
Bytes transfer_sample(std::size_t family, std::size_t member) {
    require(family >= 12U && family < 16U && member < NEach, "transfer index");
    auto seed = 0xD6B8C2E9U ^ (static_cast<std::uint32_t>(family + 1U) * 0x85EBCA6BU) ^
                (static_cast<std::uint32_t>(member + 1U) * 0xC2B2AE35U);
    Rng rng{seed == 0U ? 1U : seed};
    const auto n = std::size_t{512} << (member / 6U);
    Bytes b(n);
    const auto base = rng.mod(256U);
    std::array<std::uint32_t, 16> dictionaries{};
    for (auto& symbol : dictionaries) {
        symbol = rng.mod(256U);
    }
    const auto run_begin = (member * 37U) % (n - n / 3U);
    const auto run_end = run_begin + n / 3U;
    std::uint32_t state = rng.mod(65536U);
    for (std::size_t i = 0U; i < b.size(); ++i) {
        std::uint32_t x = 0U;
        switch (family) {
        case 12: {
            const auto tick = static_cast<std::uint32_t>(i / 9U);
            const auto gray = tick ^ (tick >> 1U);
            const auto high = ((i / 27U) % 7U == 5U) ? rng.mod(16U) : (base >> 4U);
            x = (high << 4U) | (gray & 15U);
            break;
        }
        case 13: {
            const auto lane = (i / 128U) % 2U;
            const auto transition = i % 128U < 16U ? rng.mod(2U) : static_cast<std::uint32_t>(lane);
            x = dictionaries[transition * 8U + rng.mod(8U)];
            break;
        }
        case 14:
            if ((i & 1U) == 0U) {
                if (rng.mod(47U) == 0U) {
                    state = rng.mod(65536U);
                } else {
                    state = (state + 65536U + rng.mod(21U) - 7U) & 65535U;
                }
            }
            x = ((i & 1U) == 0U) ? (state & 255U) : (state >> 8U);
            break;
        case 15:
            x = (i >= run_begin && i < run_end) ? base : rng.mod(256U);
            break;
        default:
            throw std::logic_error("transfer family");
        }
        b[i] = oct(x);
    }
    return b;
}

constexpr std::size_t kBoundGeometries = 9U;
constexpr std::size_t kTransferArms = 4U;
constexpr std::size_t kTransferRounds = 12U;

constexpr bool bound_geometry_is_exact() {
    for (std::size_t i = 0; i < C; ++i) {
        for (std::size_t j = 0; j < C; ++j) {
            const bool same = options[i].context_bits == options[j].context_bits &&
                              options[i].segment_shift == options[j].segment_shift;
            if (same != (i % kBoundGeometries == j % kBoundGeometries)) {
                return false;
            }
        }
    }
    return true;
}
static_assert(C == 2U * kBoundGeometries && bound_geometry_is_exact());

bool same_counts(const Counts& a, const Counts& b) {
    return a.calls == b.calls && a.prunes == b.prunes && a.refusals == b.refusals && a.updates == b.updates;
}

struct TransferCounts {
    Counts codec{};
    std::uint64_t lower_calls = 0U;
};

// Both arms use the same search/cap and differ only in exact lower reuse.
Winner search_transfer(const Bytes& b, const Order& order, bool cached, TransferCounts& stats) {
    std::array<std::optional<std::size_t>, kBoundGeometries> lower_by_geometry{};
    std::array<bool, C> seen{};
    Winner w;
    for (const auto i : order) {
        require(i < C && !seen[i], "transfer permutation");
        seen[i] = true;
        std::size_t cap = b.size();
        if (w.ordinal != C) {
            cap = w.data.size() + (i < w.ordinal ? 1U : 0U);
            require(cap <= b.size(), "transfer tie cap");
        }
        const auto key = i % kBoundGeometries;
        std::size_t bound = 0U;
        if (!cached || !lower_by_geometry[key]) {
            bound = lower(b, options[i]);
            ++stats.lower_calls;
            if (cached) {
                lower_by_geometry[key] = bound;
            }
        } else {
            bound = *lower_by_geometry[key];
        }
        if (bound >= cap) {
            ++stats.codec.prunes;
            continue;
        }
        ++stats.codec.calls;
        auto p = rr::encode(b, options[i], cap);
        if (!p) {
            ++stats.codec.refusals;
            continue;
        }
        if (w.ordinal == C || p->size() < w.data.size() || (p->size() == w.data.size() && i < w.ordinal)) {
            w = {i, std::move(*p)};
            ++stats.codec.updates;
        } else {
            throw std::logic_error("transfer strict cap admitted worse");
        }
    }
    require(stats.lower_calls == (cached ? kBoundGeometries : C), "exact lower executions");
    return w;
}

struct TransferTotals {
    std::uint64_t blocks = 0U;
    std::uint64_t raw = 0U;
    std::uint64_t framed = 0U;
    std::uint64_t compressed = 0U;
    std::array<TransferCounts, kTransferArms> total{};
    std::array<std::array<std::uint64_t, kTransferArms>, kTransferRounds> ns{};
};

void eval_transfer(const Model& model) {
    TransferTotals totals;
    Order baseline{};
    std::iota(baseline.begin(), baseline.end(), std::size_t{0});
    for (std::size_t family = 12U; family < 16U; ++family) {
        for (std::size_t member = 0U; member < NEach; ++member) {
            const auto b = transfer_sample(family, member);
            const auto [cost, expected] = oracle(b);
            (void)cost;
            const auto expected_frame = frame(b, expected);
            const auto stock = rr::encode_best(b, options, b.size());
            require(bool(stock) == (expected.ordinal != C), "transfer stock raw");
            if (stock) {
                require(stock->ordinal == expected.ordinal && stock->payload == expected.data, "transfer stock exact");
            }
            for (std::size_t i = 0U; i < kBoundGeometries; ++i) {
                require(lower(b, options[i]) == lower(b, options[i + kBoundGeometries]),
                        "transfer independent lower geometry");
            }
            const auto reference_order = model_order(features(b), model);
            Counts old_base{}, old_model{};
            const auto old0 = search(b, baseline, old_base);
            const auto old1 = search(b, reference_order, old_model);
            require(frame(b, old0) == expected_frame && frame(b, old1) == expected_frame &&
                        old0.ordinal == expected.ordinal && old1.ordinal == expected.ordinal,
                    "transfer old implementation exact");
            ++totals.blocks;
            totals.raw += b.size() + 13U;
            totals.framed += expected_frame.size();
            totals.compressed += expected.ordinal == C ? 0U : 1U;
            for (std::size_t round = 0U; round < kTransferRounds; ++round) {
                std::array<TransferCounts, kTransferArms> counts{};
                for (std::size_t step = 0U; step < kTransferArms; ++step) {
                    const auto arm = (family + member + round + step) % kTransferArms;
                    const auto begin = std::chrono::steady_clock::now();
                    const auto order = (arm & 1U) != 0U ? model_order(features(b), model) : baseline;
                    const auto winner = search_transfer(b, order, arm >= 2U, counts[arm]);
                    const auto elapsed =
                        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - begin)
                            .count();
                    require(elapsed >= 0, "transfer clock");
                    const auto elapsed_ns = static_cast<std::uint64_t>(elapsed);
                    require(elapsed_ns <= std::numeric_limits<std::uint64_t>::max() - totals.ns[round][arm],
                            "transfer timing sum overflow");
                    totals.ns[round][arm] += elapsed_ns;
                    const auto actual = frame(b, winner);
                    require(winner.ordinal == expected.ordinal && actual == expected_frame, "transfer exact frame");
                    cold_frame(actual, b, winner.ordinal);
                    require(same_counts(counts[arm].codec, (arm & 1U) != 0U ? old_model : old_base),
                            "transfer exact search counters");
                }
                require(same_counts(counts[0].codec, counts[2].codec) && same_counts(counts[1].codec, counts[3].codec),
                        "transfer cache changes no candidate decisions");
                if (round == 0U) {
                    for (std::size_t arm = 0U; arm < kTransferArms; ++arm) {
                        auto& target = totals.total[arm];
                        const auto& source = counts[arm];
                        target.codec.calls += source.codec.calls;
                        target.codec.prunes += source.codec.prunes;
                        target.codec.refusals += source.codec.refusals;
                        target.codec.updates += source.codec.updates;
                        target.lower_calls += source.lower_calls;
                    }
                }
            }
        }
    }
    std::cout << "TRANSFER blocks=" << totals.blocks << " raw_frame_bytes=" << totals.raw
              << " exact_frame_bytes=" << totals.framed << " compressed=" << totals.compressed
              << " rounds=" << kTransferRounds << " arms=" << kTransferArms << " frame_parity=YES cold=YES\n";
    for (std::size_t arm = 0U; arm < kTransferArms; ++arm) {
        const auto& t = totals.total[arm];
        std::cout << "arm=" << arm << " calls=" << t.codec.calls << " prebound=" << t.codec.prunes
                  << " refusals=" << t.codec.refusals << " updates=" << t.codec.updates
                  << " lower_calls=" << t.lower_calls << '\n';
    }
    for (std::size_t round = 0U; round < kTransferRounds; ++round) {
        std::cout << "round=" << round;
        for (std::size_t arm = 0U; arm < kTransferArms; ++arm) {
            std::cout << " arm" << arm << "_ns=" << totals.ns[round][arm];
        }
        std::cout << '\n';
    }
}

// Fixed, new unfit transfer families for literal stock comparison.
Bytes stock_sample(std::size_t family, std::size_t member) {
    require(family >= 16U && family < 20U && member < NEach, "stock transfer index");
    auto seed = 0xA12971DEU ^ (static_cast<std::uint32_t>(family + 1U) * 0x85EBCA6BU) ^
                (static_cast<std::uint32_t>(member + 1U) * 0xC2B2AE35U);
    Rng rng{seed == 0U ? 1U : seed};
    const auto n = std::size_t{512} << (member / 6U);
    Bytes b(n);
    std::array<std::uint32_t, 24U> motif{};
    for (auto& symbol : motif) {
        symbol = rng.mod(256U);
    }
    std::uint32_t state = rng.next();
    for (std::size_t i = 0U; i < b.size(); ++i) {
        std::uint32_t x = 0U;
        switch (family) {
        case 16:
            x = motif[(i % 48U) / 2U];
            if (rng.mod(37U) == 0U) {
                x ^= rng.mod(4U);
            }
            break;
        case 17:
            if (i % 4U == 0U) {
                if (rng.mod(53U) == 0U) {
                    state = rng.next();
                } else {
                    state += 1U + rng.mod(9U);
                }
            }
            x = (state >> (static_cast<unsigned>(i % 4U) * 8U)) & 255U;
            break;
        case 18:
            x = (motif[i % 4U] & 240U) | rng.mod(16U);
            if (i % 31U == 0U) {
                x = rng.mod(256U);
            }
            break;
        case 19:
            if (i % 64U < 16U) {
                x = (motif[i % 16U] + static_cast<std::uint32_t>(i / 64U)) & 255U;
            } else {
                x = (i / 64U) % 2U == 0U ? motif[i % motif.size()] : rng.mod(256U);
            }
            break;
        default:
            throw std::logic_error("stock transfer family");
        }
        b[i] = oct(x);
    }
    return b;
}

struct PreparedRows {
    const std::byte* source_data = nullptr;
    std::size_t source_size = 0U;
    unsigned context_bits = 0U;
    unsigned segment_shift = 0U;
    std::size_t segments = 0U;
    std::size_t present = 0U;
    std::size_t header = 0U;
    std::vector<rr::Row> counts;
};

PreparedRows prepare_rows(std::span<const std::byte> source, rr::Options option) {
    rr::validate_options(option);
    require(!source.empty() && source.size() <= rr::kMaxSource && option.context_bits <= 4U, "prepared fixed geometry");
    PreparedRows p;
    p.source_data = source.data();
    p.source_size = source.size();
    p.context_bits = option.context_bits;
    p.segment_shift = option.segment_shift;
    const auto segment_bytes = std::size_t{1U} << option.segment_shift;
    p.segments = 1U + (source.size() - 1U) / segment_bytes;
    const auto contexts = std::size_t{1U} << option.context_bits;
    p.counts.resize(contexts);
    for (std::size_t begin = 0U; begin < source.size(); begin += segment_bytes) {
        const auto end = std::min(source.size(), begin + segment_bytes);
        for (auto i = begin; i < end; ++i) {
            ++p.counts[rr::detail::context(source, i, begin, option)][rr::detail::sample(source[i])];
        }
    }
    std::size_t model_bytes = 0U;
    std::uint64_t total = 0U;
    for (const auto& row : p.counts) {
        const auto alphabet = static_cast<std::size_t>(
            std::count_if(row.begin(), row.end(), [](const auto count) { return count != 0U; }));
        total += std::accumulate(row.begin(), row.end(), std::uint64_t{0U});
        if (alphabet != 0U) {
            ++p.present;
            model_bytes += 2U + (alphabet == 1U ? 1U : 3U * alphabet);
        }
    }
    require(total == source.size() && p.present > 0U && p.present <= contexts, "prepared inventory");
    p.header = 4U + model_bytes + 4U * (p.segments + 1U);
    return p;
}

// The original scalar rANS arithmetic, normalize(), segment encoder and wire
// serialization are preserved. The sole difference is supplying immutable
// counts and an exact positive-support header before allocating model rows.
// This is a private fixed-slate comparator, not a shipping encoder.
std::optional<Bytes> encode_prepared(std::span<const std::byte> source, rr::Options option, std::size_t limit,
                                     const PreparedRows& p) {
    rr::validate_source(source, limit);
    rr::validate_options(option);
    const auto segment_bytes = std::size_t{1U} << option.segment_shift;
    const auto segments = 1U + (source.size() - 1U) / segment_bytes;
    const auto contexts = std::size_t{1U} << option.context_bits;
    require(source.data() == p.source_data && source.size() == p.source_size && option.context_bits == p.context_bits &&
                option.segment_shift == p.segment_shift && segments == p.segments && contexts == p.counts.size(),
            "prepared source and geometry identity");
    if (11U + 8U * segments >= limit || p.header + 4U * segments >= limit) {
        return std::nullopt;
    }
    std::vector<rr::detail::Model> models(contexts);
    std::size_t present = 0U;
    std::size_t model_bytes = 0U;
    for (std::size_t row = 0U; row < contexts; ++row) {
        auto& model = models[row];
        model.count = p.counts[row];
        model.frequency = rr::normalize(model.count, option.precision);
        for (std::size_t symbol = 0U; symbol < model.frequency.size(); ++symbol) {
            const auto frequency = model.frequency[symbol];
            require((frequency == 0U) == (model.count[symbol] == 0U), "prepared normalized support");
            model.alphabet += frequency != 0U ? 1U : 0U;
            model.prefix[symbol + 1U] = model.prefix[symbol] + frequency;
        }
        if (model.alphabet != 0U) {
            ++present;
            model_bytes += 2U + (model.alphabet == 1U ? 1U : 3U * model.alphabet);
        }
    }
    const auto header = 4U + model_bytes + 4U * (segments + 1U);
    require(present == p.present && header == p.header, "prepared exact support header");
    Bytes streams;
    std::vector<std::uint32_t> offsets;
    offsets.reserve(segments + 1U);
    offsets.push_back(0U);
    for (std::size_t begin = 0U; begin < source.size(); begin += segment_bytes) {
        const auto end = std::min(source.size(), begin + segment_bytes);
        const auto next = rr::detail::encode_segment(source, begin, end, models, option);
        const auto remaining = segments - offsets.size();
        if (header + streams.size() + next.size() + 4U * remaining >= limit) {
            return std::nullopt;
        }
        streams.insert(streams.end(), next.begin(), next.end());
        offsets.push_back(static_cast<std::uint32_t>(streams.size()));
    }
    require(offsets.size() == segments + 1U && header + streams.size() < limit, "prepared payload extent");
    Bytes payload;
    payload.reserve(header + streams.size());
    payload.insert(payload.end(),
                   {static_cast<std::byte>(option.precision), static_cast<std::byte>(option.context_bits),
                    static_cast<std::byte>(option.segment_shift), static_cast<std::byte>(present - 1U)});
    for (std::size_t row = 0U; row < models.size(); ++row) {
        const auto& model = models[row];
        if (model.alphabet == 0U) {
            continue;
        }
        payload.push_back(static_cast<std::byte>(row));
        payload.push_back(static_cast<std::byte>(model.alphabet - 1U));
        for (std::size_t symbol = 0U; symbol < model.frequency.size(); ++symbol) {
            const auto frequency = model.frequency[symbol];
            if (frequency != 0U) {
                payload.push_back(static_cast<std::byte>(symbol));
                if (model.alphabet != 1U) {
                    require(frequency <= 65535U, "prepared sparse frequency");
                    rr::detail::word(payload, frequency, 2U);
                }
            }
        }
    }
    for (const auto offset : offsets) {
        rr::detail::word(payload, offset, 4U);
    }
    require(payload.size() == header, "prepared header extent");
    payload.insert(payload.end(), streams.begin(), streams.end());
    return payload;
}

void validate_stock_slate(const Bytes& b) {
    rr::validate_source(b, b.size());
    require(options.size() <= rr::kMaxCandidates, "stock candidate count");
    for (const auto option : options) {
        rr::validate_options(option);
    }
}

struct PreparedStats {
    Counts codec{};
    std::uint64_t preparations = 0U;
    std::uint64_t maximum_rows = 0U;
};

void add_prepared_geometry(std::optional<PreparedRows>& place, const Bytes& source, rr::Options option,
                           PreparedStats& stats, std::uint64_t& held_rows) {
    require(!place, "prepared occupied cache role");
    place = prepare_rows(source, option);
    ++stats.preparations;
    held_rows += place->counts.size();
    stats.maximum_rows = std::max(stats.maximum_rows, held_rows);
}

void prepared_candidate(const Bytes& b, std::size_t i, const PreparedRows& rows, Winner& w, PreparedStats& stats) {
    require(i < C, "prepared candidate ordinal");
    const auto option = options[i];
    const auto segment_bytes = std::size_t{1U} << option.segment_shift;
    require(!b.empty() && b.data() == rows.source_data && b.size() == rows.source_size &&
                option.context_bits == rows.context_bits && option.segment_shift == rows.segment_shift &&
                rows.segments == 1U + (b.size() - 1U) / segment_bytes &&
                rows.counts.size() == (std::size_t{1U} << option.context_bits),
            "prepared prebound source and geometry identity");
    const auto cap = w.ordinal == C ? b.size() : w.data.size() + (i < w.ordinal ? 1U : 0U);
    require(cap <= b.size(), "prepared strict cap");
    if (rows.header + 4U * rows.segments >= cap) {
        ++stats.codec.prunes;
        return;
    }
    ++stats.codec.calls;
    auto payload = encode_prepared(b, options[i], cap, rows);
    if (!payload) {
        ++stats.codec.refusals;
        return;
    }
    require(w.ordinal == C || payload->size() < w.data.size() || (payload->size() == w.data.size() && i < w.ordinal),
            "prepared strict cap admitted worse");
    w = {i, std::move(*payload)};
    ++stats.codec.updates;
}

Winner search_prepared(const Bytes& b, bool paired, PreparedStats& stats) {
    validate_stock_slate(b);
    Winner winner;
    std::uint64_t held_rows = 0U;
    if (paired) {
        for (std::size_t key = 0U; key < kBoundGeometries; ++key) {
            std::optional<PreparedRows> one;
            add_prepared_geometry(one, b, options[key], stats, held_rows);
            prepared_candidate(b, key, *one, winner, stats);
            prepared_candidate(b, key + kBoundGeometries, *one, winner, stats);
            held_rows -= one->counts.size();
        }
        require(held_rows == 0U && stats.maximum_rows <= 16U, "prepared paired row bound");
    } else {
        std::array<std::optional<PreparedRows>, kBoundGeometries> table{};
        for (std::size_t i = 0U; i < C; ++i) {
            auto& row = table[i % kBoundGeometries];
            if (!row) {
                add_prepared_geometry(row, b, options[i], stats, held_rows);
            }
            prepared_candidate(b, i, *row, winner, stats);
        }
        require(held_rows == 63U && stats.maximum_rows == 63U, "prepared canonical row bound");
    }
    require(stats.preparations == kBoundGeometries && stats.codec.calls + stats.codec.prunes == C,
            "prepared complete search");
    return winner;
}

struct StockTotals {
    std::uint64_t blocks = 0U;
    std::uint64_t raw = 0U;
    std::uint64_t framed = 0U;
    std::uint64_t compressed = 0U;
    std::uint64_t tie_cases = 0U;
    std::uint64_t foreign_refusals = 0U;
    std::array<PreparedStats, 3U> extra{};
    std::array<std::array<std::uint64_t, kTransferArms>, kTransferRounds> ns{};
};

void eval_stock() {
    StockTotals totals;
    Order baseline{};
    std::iota(baseline.begin(), baseline.end(), std::size_t{0U});
    for (std::size_t family = 16U; family < 20U; ++family) {
        for (std::size_t member = 0U; member < NEach; ++member) {
            const auto b = stock_sample(family, member);
            const auto [costs, expected] = oracle(b);
            const auto expected_frame = frame(b, expected);
            const Bytes foreign(b);
            {
                const auto p = prepare_rows(b, options[0]);
                bool rejected = false;
                try {
                    (void)encode_prepared(foreign, options[0], foreign.size(), p);
                } catch (const std::runtime_error&) {
                    rejected = true;
                }
                require(rejected, "prepared foreign input admitted");
                // A one-byte incumbent guarantees the bound would prune if
                // source identity were checked too late. Reject before counters.
                Winner blocked{0U, Bytes(1U)};
                PreparedStats blocked_stats;
                rejected = false;
                try {
                    prepared_candidate(foreign, kBoundGeometries, p, blocked, blocked_stats);
                } catch (const std::runtime_error&) {
                    rejected = true;
                }
                require(rejected && blocked.ordinal == 0U && blocked.data == Bytes(1U) &&
                            same_counts(blocked_stats.codec, Counts{}),
                        "prepared foreign prebound admitted");
                totals.foreign_refusals += 2U;
            }
            for (std::size_t key = 0U; key < kBoundGeometries; ++key) {
                const auto p = prepare_rows(b, options[key]);
                require(p.header + 4U * p.segments == lower(b, options[key]) &&
                            p.header + 4U * p.segments == lower(b, options[key + kBoundGeometries]),
                        "stock independent support bound");
                for (const auto i : {key, key + kBoundGeometries}) {
                    auto a = encode_prepared(b, options[i], b.size(), p);
                    auto stock = rr::encode(b, options[i], b.size());
                    require(a == stock, "stock prepared exact candidate");
                    if (a) {
                        cold_payload(*a, b, options[i]);
                    }
                    const auto exact_cap = a ? a->size() : b.size();
                    require(encode_prepared(b, options[i], exact_cap, p) == rr::encode(b, options[i], exact_cap),
                            "stock prepared strict exact cap");
                    if (a && a->size() < b.size()) {
                        require(encode_prepared(b, options[i], exact_cap + 1U, p) == a,
                                "stock prepared earlier tie cap");
                    }
                }
            }
            ++totals.blocks;
            totals.raw += b.size() + 13U;
            totals.framed += expected_frame.size();
            totals.compressed += expected.ordinal == C ? 0U : 1U;
            if (expected.ordinal != C && std::count(costs.begin(), costs.end(), expected.data.size()) > 1) {
                ++totals.tie_cases;
            }
            for (std::size_t round = 0U; round < kTransferRounds; ++round) {
                std::array<PreparedStats, 3U> counts{};
                for (std::size_t step = 0U; step < kTransferArms; ++step) {
                    const auto arm = (family + member + round + step) % kTransferArms;
                    Winner winner;
                    const auto begin = std::chrono::steady_clock::now();
                    if (arm == 0U) {
                        auto selected = rr::encode_best(b, options, b.size());
                        if (selected) {
                            winner = {selected->ordinal, std::move(selected->payload)};
                        }
                    } else if (arm == 1U) {
                        validate_stock_slate(b);
                        TransferCounts s;
                        winner = search_transfer(b, baseline, true, s);
                        counts[0].codec = s.codec;
                        counts[0].preparations = s.lower_calls;
                    } else {
                        winner = search_prepared(b, arm == 3U, counts[arm - 1U]);
                    }
                    const auto elapsed =
                        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - begin)
                            .count();
                    require(elapsed >= 0, "stock clock");
                    const auto elapsed_ns = static_cast<std::uint64_t>(elapsed);
                    require(elapsed_ns <= std::numeric_limits<std::uint64_t>::max() - totals.ns[round][arm],
                            "stock timing sum overflow");
                    totals.ns[round][arm] += elapsed_ns;
                    const auto actual = frame(b, winner);
                    require(winner.ordinal == expected.ordinal && actual == expected_frame, "stock exact frame");
                    cold_frame(actual, b, winner.ordinal);
                }
                require(same_counts(counts[0].codec, counts[1].codec), "prepared canonical exact decisions");
                if (round == 0U) {
                    for (std::size_t i = 0U; i < counts.size(); ++i) {
                        const auto& from = counts[i];
                        auto& to = totals.extra[i];
                        to.codec.calls += from.codec.calls;
                        to.codec.prunes += from.codec.prunes;
                        to.codec.refusals += from.codec.refusals;
                        to.codec.updates += from.codec.updates;
                        to.preparations += from.preparations;
                        to.maximum_rows = std::max(to.maximum_rows, from.maximum_rows);
                    }
                }
            }
        }
    }
    std::cout << "STOCK blocks=" << totals.blocks << " raw_frame_bytes=" << totals.raw
              << " exact_frame_bytes=" << totals.framed << " compressed=" << totals.compressed
              << " tie_cases=" << totals.tie_cases << " foreign_refusals=" << totals.foreign_refusals
              << " rounds=" << kTransferRounds << " arms=" << kTransferArms
              << " literal_stock=YES frame_parity=YES cold=YES\n";
    for (std::size_t i = 0U; i < totals.extra.size(); ++i) {
        const auto& t = totals.extra[i];
        std::cout << "arm=" << i + 1U << " calls=" << t.codec.calls << " prebound=" << t.codec.prunes
                  << " refusals=" << t.codec.refusals << " updates=" << t.codec.updates
                  << " preparations=" << t.preparations << " max_count_rows=" << t.maximum_rows << '\n';
    }
    for (std::size_t round = 0U; round < kTransferRounds; ++round) {
        std::cout << "round=" << round;
        for (std::size_t arm = 0U; arm < kTransferArms; ++arm) {
            std::cout << " arm" << arm << "_ns=" << totals.ns[round][arm];
        }
        std::cout << '\n';
    }
}

}  // namespace
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "corpus") {
            corpus();
            return 0;
        }
        if (argc == 2 && std::string(argv[1]) == "model-controls") {
            model_controls();
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "eval") {
            eval(read_model(argv[2]));
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "transfer") {
            eval_transfer(read_model(argv[2]));
            return 0;
        }
        if (argc == 2 && std::string(argv[1]) == "stock") {
            eval_stock();
            return 0;
        }
        throw std::invalid_argument("usage");
    } catch (const std::exception& e) {
        std::cerr << "RANKER_HOLD " << e.what() << '\n';
        return 1;
    }
}
