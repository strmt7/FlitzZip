#include "flzip_user_root_native_adapter_records.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string_view>

namespace snap = flitzzip::clean_user_root_snapshot;
namespace native = snap::native_adapter;
namespace {
using snap::Byte;
using snap::Digest;
using snap::Outcome;
using snap::View;

struct Vector {
    std::size_t extent, blocks;
    bool old_admitted;
    std::string_view digest;
};
constexpr std::array<Vector, 18U> vectors{{
    {0U, 1U, true, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {1U, 1U, true, "8de0b3c47f112c59745f717a626932264c422a7563954872e237b223af4ad643"},
    {55U, 1U, true, "986289ac93be08d3987772a06e2b4c6f743841ec7c221296a73bc2142b4d2a08"},
    {56U, 2U, true, "f51fd01062659ec144ee08f0e43eee5c4cf51cb52d49da748d34c5d8ea9338bf"},
    {63U, 2U, true, "a1490a7bb12de15d1b903b7da141372d42140a603c286510d3bc08c74d6592a6"},
    {64U, 2U, true, "06b995c6c1e87b5633612eac2db2b470bf39f6d379da93e9caa0cc03339c13ee"},
    {65U, 2U, true, "a308b81e08f73bc39e3c926e8dfc82897c634644d457a11ff24c1cc7879dbb6a"},
    {71U, 2U, true, "75a9fafa68ef517a7b4c94b484824d88868dd26b9f4162629417e6bb68d6dbe4"},
    {72U, 2U, true, "382c21af9b695f9fbdc6a9fe01a0c839510e40a0b2c0981b50c964e785f15150"},
    {4095U, 65U, true, "2cc64c4a45cbcae530d0cb5a94a4b8d61e72f733c69a704e9e3d30fbec497d47"},
    {4096U, 65U, true, "3aee2a913513ff12cd7e1aa48bc72269b8ee8b4cc86f2f92d60b22a2688ff7f0"},
    {4097U, 65U, true, "4cc00dc71da3c62d307e3ca4c648e315037c9d8851f4822505da16772a11b5d5"},
    {65535U, 1025U, true, "f6b03af91fbf793612257c1a8bb7a23b756619de99bb14d4d7781dc87f46e900"},
    {65536U, 1025U, true, "a7040fe50c09574798de6e916351fdc2cb09399cda6f9f7da4666327c7e97d9a"},
    {65537U, 1025U, false, "34c50d52d5395fe2272dc02828120bc7a9cea5046e319a9b7ee3846cc0a6c55b"},
    {1048576U, 16385U, false, "3288f8e3e80df0a103cfaf2d090f0671549a49c4fab4f072e9fd84e331ff31c5"},
    {1067363U, 16678U, false, "0b9c572144f685c56d89735823825da82c88ad350dbdb8aebe4d43836562e0c7"},
    {1067364U, 16678U, false, "a6cf8fea692839974a60d5c1e0489059d153314d0f1d303dea7bf2ba4a1116a2"},
}};
std::size_t checks = 0U;

void require(bool condition, const char* group) {
    ++checks;
    if (!condition) {
        std::fprintf(stderr, "complete archive hash fixture: %s\n", group);
        std::exit(1);
    }
}
bool exact_digest(const Digest& digest, std::string_view hex) noexcept {
    constexpr std::string_view alphabet = "0123456789abcdef";
    if (hex.size() != digest.size() * 2U)
        return false;
    for (std::size_t i = 0U; i < digest.size(); ++i) {
        const auto v = std::to_integer<unsigned>(digest[i]);
        if (hex[2U * i] != alphabet[v >> 4U] || hex[2U * i + 1U] != alphabet[v & 15U])
            return false;
    }
    return true;
}
Byte pattern(std::size_t i) noexcept {
    return static_cast<Byte>((37U * i + 19U * (i >> 8U) + 0x53U) & 255U);
}
void run(native::StreamHash& hash, const Vector& v, std::size_t chunk, bool archive) {
    std::array<Byte, snap::scratch_bytes> scratch{};
    require(archive ? hash.begin_complete_archive(v.extent) : hash.begin(v.extent), "begin");
    for (std::size_t offset = 0U; offset < v.extent;) {
        const auto n = std::min(chunk, v.extent - offset);
        for (std::size_t i = 0U; i < n; ++i)
            scratch[i] = pattern(offset + i);
        require(hash.update(View(scratch).first(n)), "update");
        offset += n;
    }
    const auto result = hash.finish(true);
    require(result.outcome == Outcome::known_ok && exact_digest(result.digest, v.digest) && hash.extent() == v.extent &&
                hash.blocks() == v.blocks && hash.life() == native::HashLife::finished,
            "digest and blocks");
    require(hash.retire() && hash.life() == native::HashLife::retired && hash.extent() == 0U && hash.blocks() == 0U,
            "retire");
}
void state_controls() {
    native::StreamHash h;
    std::array<Byte, snap::scratch_bytes + 1U> scratch{};
    scratch[0] = pattern(0U);
    require(!h.retire(), "empty retire");
    require(!h.begin_complete_archive(snap::raw::max_complete + 1U) && h.life() == native::HashLife::empty,
            "archive max plus one");
    bool middle_refused = true;
    if constexpr (std::numeric_limits<std::size_t>::digits >= 53)
        middle_refused = !h.begin_complete_archive(static_cast<std::size_t>(9007199254740991ULL));
    require(middle_refused && !h.begin_complete_archive(std::numeric_limits<std::size_t>::max()) &&
                h.life() == native::HashLife::empty,
            "large and size_t max");
    require(!h.begin(snap::raw::max_member + 1U) && h.life() == native::HashLife::empty, "old cap");
    require(h.begin_complete_archive(1U), "active begin");
    require(!h.begin_complete_archive(0U) && !h.begin(0U), "active reuse");
    require(!h.update({}) && h.extent() == 0U, "empty update");
    require(!h.update(View(scratch)) && h.extent() == 0U, "chunk over cap");
    require(!h.update(View(scratch).first(2U)) && h.extent() == 0U, "extent over cap");
    const auto self = std::as_bytes(std::span<const native::StreamHash>(&h, 1U));
    require(!h.update(self.first(1U)) && h.extent() == 0U, "overlap");
    require(h.finish(true).outcome == Outcome::known_refused && h.life() == native::HashLife::active, "early finish");
    require(h.update(View(scratch).first(1U)) && !h.update(View(scratch).first(1U)), "exact count");
    require(h.finish(false).outcome == Outcome::known_refused && h.life() == native::HashLife::active, "unknown eof");
    const auto digest = h.finish(true);
    require(digest.outcome == Outcome::known_ok && exact_digest(digest.digest, vectors[1].digest), "known eof");
    require(!h.begin_complete_archive(0U) && !h.begin(0U), "finished reuse");
    require(h.finish(true).outcome == Outcome::known_refused, "double finish");
    require(h.retire() && !h.retire() && h.life() == native::HashLife::retired, "double retire");
    require(h.begin(0U), "legacy after archive retire");
    const auto empty = h.finish(true);
    require(empty.outcome == Outcome::known_ok && exact_digest(empty.digest, vectors[0].digest) && h.blocks() == 1U &&
                h.retire(),
            "old after archive exact");
}
}  // namespace

int main() {
    native::StreamHash h;
    std::size_t old_runs = 0U, old_refusals = 0U;
    for (const auto& v : vectors) {
        run(h, v, snap::scratch_bytes, true);
        run(h, v, 257U, true);
        if (v.old_admitted) {
            run(h, v, snap::scratch_bytes, false);
            ++old_runs;
        } else {
            require(!h.begin(v.extent) && h.life() == native::HashLife::retired, "old cap retained");
            ++old_refusals;
        }
    }
    state_controls();
    std::printf("ZIP_COMPLETE_ARCHIVE_HASH_R0 vectors=%zu archive_runs=%zu old_runs=%zu old_cap_refusals=%zu "
                "state=19 checks=%zu native=NOT_RUN user=NOT_READ output=NOT_RUN\n",
                vectors.size(), 2U * vectors.size(), old_runs, old_refusals, checks);
    return 0;
}
