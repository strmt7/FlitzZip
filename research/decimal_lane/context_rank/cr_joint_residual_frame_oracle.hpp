#pragma once
// Original independent CR-JR complete successor reader/writer and Plan witness.
#include "cr_joint_residual_frame.hpp"
#include "cr_joint_residual_oracle.hpp"
#include "cr_joint_tail_frame_oracle.hpp"
#include <string_view>

namespace flitz::research::cr_joint_residual_frame::oracle {
namespace f = flitz::research::cr_joint_residual_frame;
namespace jo = flitz::research::cr_joint_residual::oracle;
namespace so = flitz::research::cr_joint_schedule::oracle;
namespace lo = flitz::research::cr_joint_literal_frame_oracle;
namespace to = flitz::research::cr_joint_tail_frame::oracle;
using f::Admission;
using f::Bytes;
using f::Fault;
using f::Hold;
using f::Variant;
using f::View;
namespace independent {
inline void check(bool v, Fault reason) {
    if (!v)
        throw Hold(reason);
}
inline void stopped(const std::atomic_bool* c) {
    if (c && c->load())
        throw Hold(Fault::cancelled);
}
inline std::uint32_t read(View v, std::size_t p) {
    check(p <= v.size() && v.size() - p >= 4U, Fault::partition);
    std::uint32_t x = 0U;
    for (unsigned j = 0U; j < 4U; ++j)
        x |= std::to_integer<std::uint32_t>(v[p + j]) << (8U * j);
    return x;
}
inline void put(Bytes& v, std::size_t x) {
    check(x <= 0xffffffffULL, Fault::geometry);
    for (unsigned j = 0U; j < 4U; ++j)
        v.push_back(static_cast<std::byte>((x >> (8U * j)) & 255U));
}
inline std::uint32_t crc(View v) {
    std::uint32_t x = 0xffffffffU;
    for (auto b : v) {
        x ^= std::to_integer<std::uint32_t>(b);
        for (unsigned j = 0U; j < 8U; ++j)
            x = (x >> 1U) ^ ((x & 1U) ? 0x82f63b78U : 0U);
    }
    return x ^ 0xffffffffU;
}
inline std::string_view magic(Variant v, bool next) {
    if (v == Variant::literal)
        return next ? "FZCRJR11" : "FZCRJL01";
    return next ? "FZCRJR21" : "FZCRJT01";
}
inline bool is_magic(View v, std::string_view m) {
    if (v.size() < m.size())
        return false;
    for (std::size_t i = 0U; i < m.size(); ++i)
        if (std::to_integer<unsigned>(v[i]) != static_cast<unsigned char>(m[i]))
            return false;
    return true;
}
struct Column {
    std::uint32_t count{}, size{}, bits{}, mode{};
    View bytes{};
};
struct Header {
    Variant kind{};
    std::size_t n{}, c{}, m{}, columns{}, fixed{};
    std::array<Column, 4U> row{};
};
inline Header header(View b, bool next, std::size_t budget, std::size_t output) {
    check(budget >= f::named && output <= f::maximum, Fault::budget);
    Header h{};
    if (is_magic(b, magic(Variant::tail, next)))
        h.kind = Variant::tail;
    else if (is_magic(b, magic(Variant::literal, next)))
        h.kind = Variant::literal;
    else
        throw Hold(Fault::magic);
    h.columns = h.kind == Variant::literal ? 4U : 3U;
    h.fixed = 28U + 16U * h.columns;
    check(b.size() >= h.fixed, Fault::magic);
    h.n = read(b, 8U);
    h.c = read(b, 12U);
    check(h.n >= 5U && h.n <= f::maximum && h.c >= 1U && h.c <= jr::max_count && h.c <= (h.n - 1U) / 4U &&
              b.size() < h.n && read(b, 16U) == h.columns && read(b, 20U) == 0U,
          Fault::geometry);
    check(h.n <= output, Fault::budget);
    const auto stop = b.size() - 4U;
    check(crc(b.first(stop)) == read(b, stop), Fault::crc);
    std::size_t off = h.fixed - 4U;
    for (std::size_t i = 0U; i < h.columns; ++i) {
        const auto p = 24U + 16U * i;
        Column r{read(b, p), read(b, p + 4U), read(b, p + 8U), read(b, p + 12U), {}};
        check(off <= stop && r.size <= stop - off, Fault::partition);
        const auto rounded = static_cast<std::uint64_t>(r.bits) + 7U;
        const bool has = r.bits >= 34U && r.size != 0U && r.size == rounded / 8U;
        bool valid = false;
        if (i == 0U) {
            const auto cap = next ? 448U * (2U * h.c - 1U) + 34U : 28U * h.n + 48U;
            valid = r.mode == (next ? 5U : 2U) && r.count == 2U * h.c + 1U && has && r.bits <= cap;
        } else if (i == h.columns - 1U) {
            valid = r.mode == 3U && r.count >= 1U && r.count <= h.n - 4U * h.c && r.size < r.count && has &&
                    r.bits <= 112U * static_cast<std::size_t>(r.count) + 34U;
            h.m = r.count;
        } else if (h.kind == Variant::tail)
            valid = r.mode == 4U && r.count == h.c && has && r.bits <= 308U * h.c + 34U;
        else {
            const bool logical = i == 1U ? r.count == h.c : r.count <= (15U * h.c + 7U) / 8U;
            const bool raw = r.mode == 0U && r.size == r.count && r.bits == 0U;
            const bool coded = r.mode == 1U && r.count != 0U && r.size < r.count && has &&
                               r.bits <= 112U * static_cast<std::size_t>(r.count) + 34U;
            valid = logical && (raw || coded);
        }
        check(valid, Fault::row);
        r.bytes = b.subspan(off, r.size);
        h.row[i] = r;
        off += r.size;
    }
    check(off == stop, Fault::partition);
    return h;
}
inline Bytes rebuild(const Header& h, View sched, std::uint32_t bits, bool next, std::size_t total) {
    check(total >= h.fixed && total < h.n && !sched.empty() && sched.size() <= total - h.fixed, Fault::price);
    auto left = total - h.fixed - sched.size();
    for (std::size_t i = 1U; i < h.columns; ++i) {
        check(h.row[i].size <= left, Fault::price);
        left -= h.row[i].size;
    }
    check(left == 0U, Fault::price);
    Bytes v;
    v.reserve(total);
    check(v.capacity() <= total, Fault::budget);
    for (char ch : magic(h.kind, next))
        v.push_back(static_cast<std::byte>(static_cast<unsigned char>(ch)));
    put(v, h.n);
    put(v, h.c);
    put(v, h.columns);
    put(v, 0U);
    put(v, 2U * h.c + 1U);
    put(v, sched.size());
    put(v, bits);
    put(v, next ? 5U : 2U);
    for (std::size_t i = 1U; i < h.columns; ++i) {
        const auto row = h.row[i];
        put(v, row.count);
        put(v, row.size);
        put(v, row.bits);
        put(v, row.mode);
    }
    for (auto b : sched)
        v.push_back(b);
    for (std::size_t i = 1U; i < h.columns; ++i)
        for (auto b : h.row[i].bytes)
            v.push_back(b);
    check(v.size() + 4U == total, Fault::canonical);
    put(v, crc(v));
    check(v.size() == total, Fault::canonical);
    return v;
}
inline Fault fault(js::Fault t) {
    switch (t) {
    case js::Fault::cancelled:
        return Fault::cancelled;
    case js::Fault::bits:
        return Fault::schedule_bits;
    case js::Fault::coverage:
        return Fault::schedule_coverage;
    case js::Fault::canonical:
        return Fault::schedule_canonical;
    case js::Fault::budget:
        return Fault::budget;
    default:
        return Fault::schedule_component;
    }
}
struct Old {
    Bytes bytes, distance;
    f::PriorWork work{};
    std::size_t probes{};
};
inline Old old_cold(Variant kind, View b, std::size_t budget, std::size_t out, const std::atomic_bool* c) {
    try {
        if (kind == Variant::literal) {
            auto x = lo::decode(b, budget, out, c);
            return {std::move(x.bytes), std::move(x.distance_plane), std::move(x.work), x.rank_resolution_probes};
        }
        auto x = to::decode(b, budget, out, c);
        return {std::move(x.bytes), std::move(x.distance_plane), std::move(x.work), x.rank_resolution_probes};
    } catch (const js::Refusal& e) {
        throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::prior_frame);
    } catch (const jt::Hold& e) {
        throw Hold(e.why() == jt::Fault::cancelled ? Fault::cancelled : Fault::prior_frame);
    } catch (const std::bad_alloc&) {
        throw;
    } catch (...) {
        throw Hold(c && c->load() ? Fault::cancelled : Fault::prior_frame);
    }
}
inline std::size_t take_run(View v, std::size_t& at) {
    std::size_t out = 0U, mul = 1U;
    for (unsigned k = 0U; k < 3U; ++k) {
        check(at < v.size(), Fault::plan);
        const auto x = std::to_integer<unsigned>(v[at++]);
        out += (x & 127U) * mul;
        if (x < 128U) {
            check((k == 0U || x != 0U) && out <= f::maximum, Fault::plan);
            return out;
        }
        mul *= 128U;
    }
    throw Hold(Fault::plan);
}
inline std::size_t plane(View v, std::size_t count, std::size_t i) {
    check(i < count && v.size() == 2U * count, Fault::plan);
    return std::to_integer<unsigned>(v[i]) + 256U * std::to_integer<unsigned>(v[count + i]);
}
inline void verify_plan(View source, const sp::Plan& plan, const Header& h, const js::Decoded& sc, View dist,
                        Admission a) {
    std::size_t pos = 0U, at = 0U, lit = 0U, checked = 0U;
    for (std::size_t i = 0U; i < h.c; ++i) {
        const auto& p = plan.phrases[i];
        const auto run = take_run(sc.control, at);
        check(pos <= source.size() && run <= source.size() - pos && lit <= h.m && run <= h.m - lit, Fault::plan);
        lit += run;
        pos += run;
        const auto d = plane(dist, h.c, i) + 1U, len = plane(sc.length, h.c, i) + 4U;
        check(pos == p.start && d == p.distance && len == p.length && d >= 1U && d <= pos && len >= 4U &&
                  len <= source.size() - pos && checked <= a.verify_bytes && len <= a.verify_bytes - checked,
              Fault::plan);
        for (std::size_t j = 0U; j < len; ++j)
            check(source[pos + j] == source[pos - d + j], Fault::plan);
        checked += len;
        pos += len;
    }
    const auto tail = take_run(sc.control, at);
    check(pos <= source.size() && tail == source.size() - pos && at == sc.control.size() && lit <= h.m &&
              tail == h.m - lit && sc.control.size() + h.m + 4U * h.c == plan.raw_lane_price,
          Fault::plan);
}
struct Proof {
    f::Restored result;
    Bytes old;
};
inline Proof prove(Variant expected, View b, std::size_t budget, std::size_t output, const std::atomic_bool* c) {
    stopped(c);
    check(budget >= f::named && output <= f::maximum, Fault::budget);
    check((expected == Variant::literal || expected == Variant::tail) && is_magic(b, magic(expected, true)),
          Fault::magic);
    const auto h = header(b, true, budget, output);
    check(h.kind == expected, Fault::magic);
    try {
        f::Work w{};
        w.variant = h.kind;
        Bytes old;
        {
            const auto row = h.row[0];
            jr::Decoded z;
            try {
                z = jo::decode({h.n, h.c, h.m}, row.bytes, row.bits, budget, c);
            } catch (const js::Refusal& e) {
                throw Hold(fault(e.why()));
            }
            w.residual = z.work;
            w.new_row = row.size;
            w.new_bits = row.bits;
            w.new_complete = b.size() + f::outer;
            const auto base = b.size() - row.size;
            check(base >= h.fixed && base < h.n, Fault::price);
            js::Encoded g;
            try {
                g = so::encode({h.n, h.c, h.m}, z.control, z.length, h.n - base - 1U, budget, c);
            } catch (const js::Refusal& e) {
                throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::old_schedule);
            }
            check(g.retained && g.payload.size() > row.size && g.payload.size() <= h.n - base - 1U &&
                      g.payload.capacity() <= h.n - base - 1U,
                  Fault::price);
            w.old_row = g.payload.size();
            w.old_bits = g.bits;
            w.old_schedule = g.work;
            w.old_complete = base + w.old_row + f::outer;
            old = rebuild(h, g.payload, g.bits, false, base + w.old_row);
        }
        stopped(c);
        auto x = old_cold(h.kind, old, budget, output, c);
        check(x.bytes.size() == h.n && x.bytes.capacity() <= h.n && x.distance.size() == 2U * h.c &&
                  x.distance.capacity() <= 2U * h.c,
              Fault::canonical);
        w.prior = std::move(x.work);
        stopped(c);
        return {{std::move(x.bytes), std::move(x.distance), std::move(w), x.probes}, std::move(old)};
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    }
}
}  // namespace independent
[[nodiscard]] inline f::Restored decode(Variant expected, View body, std::size_t budget, std::size_t output,
                                        const std::atomic_bool* c = nullptr) {
    auto p = independent::prove(expected, body, budget, output, c);
    return std::move(p.result);
}
[[nodiscard]] inline std::optional<f::Candidate> phrase(View source, const sp::Plan& plan, View old,
                                                        std::size_t incumbent, Admission a,
                                                        const std::atomic_bool* c = nullptr) {
    using namespace independent;
    stopped(c);
    check(source.size() >= 5U && source.size() <= f::maximum && plan.phrases.size() >= 1U &&
              plan.phrases.size() <= jr::max_count && old.size() < source.size() && old.size() <= f::maximum &&
              incumbent == old.size() + f::outer,
          Fault::geometry);
    check(a.named_bytes >= f::named && a.body_cap >= old.size() && a.body_cap <= f::maximum &&
              a.output_cap >= source.size() && a.output_cap <= f::maximum && a.verify_bytes >= source.size() &&
              a.verify_bytes <= f::maximum,
          Fault::budget);
    const auto h = header(old, false, a.named_bytes, a.output_cap);
    check(h.n == source.size() && h.c == plan.phrases.size(), Fault::plan);
    try {
        js::Decoded sc;
        try {
            sc = so::decode({h.n, h.c, h.m}, h.row[0].bytes, h.row[0].bits, a.named_bytes, c);
        } catch (const js::Refusal& e) {
            throw Hold(e.why() == js::Fault::cancelled ? Fault::cancelled : Fault::old_schedule);
        }
        std::size_t probes = 0U;
        f::PriorWork oldWork{};
        Bytes distance;
        {
            auto x = old_cold(h.kind, old, a.named_bytes, a.output_cap, c);
            check(std::ranges::equal(x.bytes, source), Fault::plan);
            verify_plan(source, plan, h, sc, x.distance, a);
            probes = x.probes;
            oldWork = std::move(x.work);
            distance = std::move(x.distance);
        }
        const auto row = h.row[0];
        stopped(c);
        if (row.size <= 1U)
            return std::nullopt;
        jr::Encoded s;
        try {
            s = jo::encode({h.n, h.c, h.m}, sc.control, sc.length, row.size - 1U, a.named_bytes, c);
        } catch (const js::Refusal& e) {
            throw Hold(fault(e.why()));
        }
        stopped(c);
        if (!s.retained)
            return std::nullopt;
        check(s.payload.size() > 0U && s.payload.size() < row.size && s.payload.capacity() <= row.size - 1U,
              Fault::price);
        auto b = rebuild(h, s.payload, s.bits, true, old.size() - row.size + s.payload.size());
        stopped(c);
        auto p = prove(h.kind, b, a.named_bytes, a.output_cap, c);
        const auto& w = p.result.work;
        check(std::ranges::equal(p.old, old) && std::ranges::equal(p.result.bytes, source) &&
                  p.result.distance_plane == distance && p.result.rank_resolution_probes == probes &&
                  w.prior == oldWork && w.old_schedule == sc.work && w.old_row == row.size && w.old_bits == row.bits &&
                  w.residual == s.work && w.old_complete == incumbent && w.new_complete == b.size() + f::outer &&
                  w.new_row == s.payload.size() && w.new_bits == s.bits,
              Fault::canonical);
        stopped(c);
        return f::Candidate{std::move(b), std::move(p.result.work), probes};
    } catch (const std::bad_alloc&) {
        throw Hold(Fault::budget);
    }
}
}  // namespace flitz::research::cr_joint_residual_frame::oracle
