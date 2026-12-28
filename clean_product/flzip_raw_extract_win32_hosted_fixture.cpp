// Original developer-only native own-tree fixture. No installer, legacy
// codec, retail CLI, arbitrary archive bytes or OS cleanup of published final.
// This executable is only for the separately authenticated fixed hosted actor.
#include "flzip_raw_extract_win32_hosted_parent.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace x = flitzzip::clean_raw_v1_extract;
namespace raw = x::raw;
namespace n = x::native_tree;
namespace w = n::win32;
namespace f = w::fixture;
using Bytes = std::vector<raw::Byte>;
struct Source {
    std::string path;
    Bytes data;
};
using Sources = std::vector<Source>;
struct Prepared {
    Sources sources;
    Bytes archive;
    std::vector<x::ExpectedMember> expected;
    std::size_t nodes{};
    std::size_t logical{};
    std::size_t controller{};
    x::Status expected_status{x::Status::unused};
};
struct Arena {
    f::ParentOwner parent;
    n::Binding binding{};
    n::Name final{};
    std::optional<w::Win32Transport> io;
    std::optional<n::OwnedBackend> backend;
    x::State state;
};

[[nodiscard]] Bytes bytes(std::initializer_list<unsigned> in) {
    Bytes out;
    out.reserve(in.size());
    for (unsigned v : in)
        out.push_back(static_cast<raw::Byte>(v));
    return out;
}
[[nodiscard]] Sources singleton() {
    return {{"fixture.bin", bytes({0x10U, 0x20U, 0x30U, 0x40U, 0x50U})}};
}
[[nodiscard]] Sources nested() {
    return {{"a/x.bin", bytes({1U, 2U, 3U})}, {"a/y.bin", {}}, {"z.bin", bytes({4U, 5U, 6U, 7U})}};
}
[[nodiscard]] Sources maximum() {
    Sources out;
    out.reserve(64U);
    for (unsigned i = 0U; i < 64U; ++i) {
        std::string name = "a";
        name += static_cast<char>('0' + i / 10U);
        name += static_cast<char>('0' + i % 10U);
        name += "/b/c/d/e/f/g/h.bin";
        out.push_back({std::move(name), bytes({i})});
    }
    return out;
}
[[nodiscard]] bool bind_case(unsigned ordinal, Prepared& p) {
    switch (ordinal) {
    case 1U:
        p.sources = singleton();
        p.nodes = 2U;
        p.logical = 5U;
        p.controller = 10U;
        p.expected_status = x::Status::committed;
        return true;
    case 2U:
        p.sources = nested();
        p.nodes = 5U;
        p.logical = 7U;
        p.controller = 21U;
        p.expected_status = x::Status::committed;
        return true;
    case 3U:
        p.sources = maximum();
        p.nodes = 513U;
        p.logical = 64U;
        p.controller = 1221U;
        p.expected_status = x::Status::committed;
        return true;
    case 4U:
    case 5U:
        p.sources = singleton();
        p.nodes = 2U;
        p.logical = 5U;
        p.controller = 1U;
        p.expected_status = x::Status::known_refused;
        return true;
    case 6U:
        // Independently valid whole v1 Raw wire, but folded sibling directory
        // spelling is an extraction alias. No backend call may be issued.
        p.sources = {{"A/y.bin", bytes({1U})}, {"a/x.bin", bytes({2U})}};
        p.nodes = 0U;
        p.logical = 2U;
        p.expected_status = x::Status::path_alias;
        return true;
    default:
        return false;
    }
}
[[nodiscard]] bool prepare(unsigned ordinal, Prepared& p) {
    if (!bind_case(ordinal, p))
        return false;
    std::vector<raw::InputMember> in;
    in.reserve(p.sources.size());
    p.expected.reserve(p.sources.size());
    std::size_t logical = 0U;
    for (const auto& source : p.sources) {
        in.push_back({source.path, source.data});
        p.expected.push_back({source.path, source.data.size()});
        logical += source.data.size();
    }
    if (logical != p.logical)
        return false;
    auto packed = raw::pack(in);
    if (packed.status != raw::Status::ok || raw::verify_all(packed.archive) != raw::Status::ok)
        return false;
    for (const auto& source : p.sources) {
        Bytes restored(source.data.size());
        if (raw::restore_member(packed.archive, source.path, source.data.size(), restored) != raw::Status::ok ||
            restored != source.data)
            return false;
    }
    p.archive = std::move(packed.archive);
    return true;
}
[[nodiscard]] bool literal(const wchar_t* actual, std::wstring_view expected) noexcept {
    if (actual == nullptr)
        return false;
    for (std::size_t i = 0U; i < expected.size(); ++i)
        if (actual[i] != expected[i] || actual[i] == L'\0')
            return false;
    return actual[expected.size()] == L'\0';
}
[[nodiscard]] bool hex64(const wchar_t* s, std::uint64_t& v) noexcept {
    if (s == nullptr)
        return false;
    v = 0U;
    for (unsigned i = 0U; i < 16U; ++i) {
        const auto c = s[i];
        unsigned digit = 0U;
        if (c >= L'0' && c <= L'9')
            digit = static_cast<unsigned>(c - L'0');
        else if (c >= L'a' && c <= L'f')
            digit = static_cast<unsigned>(c - L'a') + 10U;
        else
            return false;
        v = (v << 4U) | digit;
    }
    return s[16] == L'\0';
}
[[nodiscard]] bool ascii_path(const wchar_t* s, std::array<char, f::path_cap>& out, std::size_t& size) noexcept {
    if (s == nullptr)
        return false;
    size = 0U;
    while (size < out.size() && s[size] != L'\0') {
        if (s[size] < 0x21 || s[size] > 0x7e)
            return false;
        out[size] = static_cast<char>(s[size]);
        ++size;
    }
    return s[size] == L'\0';
}
[[nodiscard]] bool arguments(int argc, wchar_t** argv, std::array<char, f::path_cap>& path, f::Request& out) noexcept {
    // The final token is a closed transport grammar, not authentication.
    // The separately fixed hosted actor must bind all these values from its
    // own immutable case receipt before it starts this one process.
    if (argc != 10 || argv == nullptr || !literal(argv[1], L"--fixed-own-ntfs-case") ||
        !literal(argv[9], L"OUTER_FIXED_ADMISSION_V1") || argv[2] == nullptr || argv[2][0] < L'1' ||
        argv[2][0] > L'6' || argv[2][1] != L'\0')
        return false;
    std::size_t extent = 0U;
    out.ordinal = static_cast<unsigned>(argv[2][0] - L'0');
    if (!ascii_path(argv[3], path, extent) || !hex64(argv[4], out.expected.volume) ||
        !hex64(argv[5], out.expected.high) || !hex64(argv[6], out.expected.low) || !hex64(argv[7], out.sentinel.high) ||
        !hex64(argv[8], out.sentinel.low))
        return false;
    if (out.sentinel.high != 0U || out.sentinel.low != 0U)
        out.sentinel.volume = out.expected.volume;
    out.path = {path.data(), extent};
    out.independently_bound = true;
    out.ordinary_ancestor_chain = true;
    f::Path checked{};
    return f::path_for_case(out, checked);
}
[[nodiscard]] bool matching_child(const n::Listing& got, std::string_view leaf, x::Identity id, x::Kind kind) noexcept {
    n::Name name{};
    return n::make_name(leaf, name) && got.count == 1U && got.items[0] == n::Item{name, id, kind, true, true};
}
[[nodiscard]] bool bind_initial(Arena& a, const f::Request& r) noexcept {
    n::Listing initial{};
    if (!a.parent.listing(initial))
        return false;
    if (r.ordinal == 4U || r.ordinal == 5U) {
        const auto leaf = r.ordinal == 4U ? f::final_leaf : f::stage_leaf;
        if (!matching_child(initial, leaf, r.sentinel, x::Kind::file) || !a.parent.sentinel_exact())
            return false;
    } else if (initial.count != 0U) {
        return false;
    }
    a.binding.parent = {r.expected, static_cast<std::uint64_t>(r.ordinal), true, true, true};
    a.binding.borrowed = a.parent.borrowed();
    a.binding.initial = initial;
    return n::make_name(f::stage_leaf, a.binding.stage) && n::make_name(f::final_leaf, a.final);
}
[[nodiscard]] bool terminal(Arena& a, const f::Request& r, const Prepared& p, x::Status got) noexcept {
    if (got != p.expected_status || a.state.status() != got || !a.backend || !a.io || a.parent.poisoned() ||
        a.backend->poisoned() || a.io->poisoned() || a.backend->retained_handles() != 0U ||
        a.io->retained_records() != 0U || a.backend->transport_calls() > n::max_transport_calls ||
        a.io->primitive_calls() > w::max_primitive_calls || a.state.calls() != p.controller ||
        a.state.calls() > x::max_backend_calls || (r.ordinal == 3U && a.backend->transport_calls() != 8730U))
        return false;
    n::Listing observed{};
    if (!a.parent.listing(observed))
        return false;
    if (got == x::Status::committed) {
        return a.state.published() && a.backend->published() && a.backend->rename_succeeded() &&
               a.state.created() == p.nodes && a.state.plan().count == p.nodes &&
               a.state.plan().files == p.sources.size() && a.state.plan().logical == p.logical &&
               a.state.slots().size() == p.nodes &&
               matching_child(observed, f::final_leaf, a.state.slots()[0].original.identity, x::Kind::directory);
    }
    if (a.state.published() || a.backend->published() || a.backend->rename_succeeded() || a.state.created() != 0U)
        return false;
    if (got == x::Status::known_refused) {
        const auto leaf = r.ordinal == 4U ? f::final_leaf : f::stage_leaf;
        return (r.ordinal == 4U || r.ordinal == 5U) && a.state.plan().count == p.nodes &&
               a.backend->transport_calls() == 2U && matching_child(observed, leaf, r.sentinel, x::Kind::file) &&
               a.parent.sentinel_exact();
    }
    return got == x::Status::path_alias && r.ordinal == 6U && observed.count == 0U && a.state.calls() == 0U &&
           a.backend->transport_calls() == 0U && a.io->primitive_calls() == 0U;
}
void print_result(const Arena& a, const f::Request& r, const Prepared& p, x::Status result) {
    const bool committed = result == x::Status::committed;
    const bool sentinel = result == x::Status::known_refused;
    const auto kind = committed ? "commit" : sentinel ? "refused" : "alias";
    // Closed typed observation only; no paths, raw identity/ACL or native
    // errors. Exact-body is the actual R1a same-held before/after receipt.
    std::cout << "ZIP_CLEAN_RAW_WIN32_OWN_TREE PASS case=" << r.ordinal << " result=" << kind << " nodes=" << p.nodes
              << " files=" << p.sources.size() << " logical=" << p.logical << " created=" << a.state.created()
              << " controller=" << a.state.calls() << " transport=" << a.backend->transport_calls()
              << " primitive=" << a.io->primitive_calls() << " admission=" << a.parent.calls()
              << " admission_retired=" << a.parent.known_closes() << " exact_bodies=" << (committed ? 1 : 0)
              << " final_only=" << (committed ? 1 : 0) << " stage_absent=" << (r.ordinal == 5U ? 0 : 1)
              << " final_present=" << (committed || r.ordinal == 4U ? 1 : 0)
              << " sentinel_intact=" << (sentinel ? 1 : 0) << " rename=" << (committed ? 1 : 0)
              << " published=" << (committed ? 1 : 0) << " retained=0 native=1\n";
}
int hold(std::string_view phase) {
    // All phase strings are fixed at call sites. No native detail.
    std::cerr << "ZIP_CLEAN_RAW_WIN32_OWN_TREE HOLD phase=" << phase << '\n';
    return 78;
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    try {
        std::array<char, f::path_cap> path{};
        f::Request request{};
        if (!arguments(argc, argv, path, request))
            return hold("arguments");
        Prepared prepared{};
        if (!prepare(request.ordinal, prepared))
            return hold("prepare");
        // All fixture-owned source allocation, archive verification and the
        // owner arena precede raw acquisition. The unchanged controller may
        // allocate its bounded decode arena during preflight. Retain the
        // native owner record even on HOLD until process teardown, which is
        // not an independently known close and authorizes no successor.
        static std::unique_ptr<Arena> arena;
        if (arena)
            return hold("reuse-process");
        arena = std::make_unique<Arena>();
        if (!arena->parent.acquire(request))
            return hold("admission");
        if (!bind_initial(*arena, request))
            return hold("initial");
        const w::ParentEvidence proof{arena->binding.borrowed, arena->binding.parent.identity, true, true, true, true};
        arena->io.emplace(arena->binding, proof, arena->final);
        arena->backend.emplace(*arena->io, arena->binding);
        const auto result = x::extract(*arena->backend, arena->state, prepared.archive, prepared.expected,
                                       arena->binding.parent, f::final_leaf);
        if (!terminal(*arena, request, prepared, result))
            return hold("terminal");
        // A terminal State cannot issue another backend primitive.
        const auto before = arena->io->primitive_calls();
        if (x::extract(*arena->backend, arena->state, prepared.archive, prepared.expected, arena->binding.parent,
                       f::final_leaf) != result ||
            arena->io->primitive_calls() != before)
            return hold("reuse");
        if (!arena->parent.retire() || !arena->parent.all_retired() ||
            arena->parent.known_closes() != (result == x::Status::known_refused ? 7U : 5U))
            return hold("retire");
        print_result(*arena, request, prepared, result);
    } catch (...) {
        // No destructor performs filesystem cleanup or claims retirement.
        return hold("exception");
    }
    return 0;
}
