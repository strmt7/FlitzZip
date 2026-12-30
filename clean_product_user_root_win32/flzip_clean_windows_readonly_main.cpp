// Original independent Windows read-only FLZIP command entry point.
// This engineering executable has no legacy/default linkage, Store/provider,
// installer, driver, native output transaction or extraction fallback.
#if !defined(_WIN64) || !defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC) || defined(_M_IX86)
#error FLITZ_CLEAN_ARCHIVE_WINDOWS_AMD64_ONLY
#endif
#include "flzip_clean_cli.hpp"
#include "flzip_user_root_archive_reader.hpp"
#include "flzip_user_root_win32_archive_calls.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#include <new>
#include <span>
#include <string_view>
#include <type_traits>

namespace {
namespace cli = flitzzip::clean_cli;
namespace snap = flitzzip::clean_user_root_snapshot;
namespace native = snap::native_adapter;
static_assert(sizeof(wchar_t) == 2U && sizeof(char16_t) == 2U);
// Process-owned, nonmoving arena. Unknown native ownership remains retained
// through the terminal process; destruction performs no native close/retry.
// The separately owned transport scratch is never a caller State borrow.
struct ProcessArena {
    std::atomic_bool stop{false};
    native::Win32ArchiveCalls calls{};
    native::ArchiveReader reader{calls, std::as_bytes(std::span{&calls, 1U}), stop};
    cli::CommandPlan plan{};
    cli::State state{};
    std::array<std::array<char16_t, cli::max_argument_units>, cli::max_argc> argument_units{};
    std::array<std::u16string_view, cli::max_argc> arguments{};
    std::array<char, cli::max_list_output> output{};
    std::size_t count{}, output_size{};
};
static_assert(sizeof(ProcessArena) <= 196608U && std::is_nothrow_default_constructible_v<ProcessArena>);
[[nodiscard]] cli::ParseStatus copy_arguments(ProcessArena& arena, int argc, wchar_t** argv) noexcept {
    // Only CRT-owned, NUL-terminated argv[1..argc) is observed. No unbounded
    // strlen/wcslen or wchar_t/char16_t aliasing is used; argv[0] is not passed.
    if (argc < 1 || argv == nullptr)
        return cli::ParseStatus::input;
    const auto count = static_cast<std::size_t>(argc);
    if (count > cli::max_argc)
        return cli::ParseStatus::count;
    if (argv[count] != nullptr)
        return cli::ParseStatus::input;
    for (std::size_t i = 1U; i < count; ++i) {
        if (argv[i] == nullptr)
            return cli::ParseStatus::input;
        auto& storage = arena.argument_units[i - 1U];
        std::size_t n = 0U;
        while (n < storage.size() && argv[i][n] != L'\0') {
            storage[n] = static_cast<char16_t>(argv[i][n]);
            ++n;
        }
        if (argv[i][n] != L'\0')
            return cli::ParseStatus::path;
        arena.arguments[i - 1U] = {storage.data(), n};
    }
    arena.count = count - 1U;
    return cli::ParseStatus::ok;
}
[[nodiscard]] const char* reason_name(cli::Reason reason) noexcept {
    switch (reason) {
    case cli::Reason::unused:
        return "unused";
    case cli::Reason::help:
        return "help";
    case cli::Reason::metadata_only:
        return "metadata-only";
    case cli::Reason::verified:
        return "verified";
    case cli::Reason::committed:
        return "committed";
    case cli::Reason::usage:
        return "usage";
    case cli::Reason::path:
        return "path-not-admitted";
    case cli::Reason::count:
        return "count-not-admitted";
    case cli::Reason::path_alias:
        return "path-alias";
    case cli::Reason::root_alias:
        return "root-alias";
    case cli::Reason::entitlement_unavailable:
        return "entitlement-unavailable";
    case cli::Reason::unsupported_version:
        return "unsupported-version";
    case cli::Reason::wire_refused:
        return "wire-refused";
    case cli::Reason::integrity:
        return "integrity-refused";
    case cli::Reason::known_abort:
        return "known-abort";
    case cli::Reason::stopped:
        return "stopped";
    case cli::Reason::resource_refused:
        return "resource-refused";
    case cli::Reason::prerequisite_hold:
        return "not-implemented-in-this-read-only-profile";
    case cli::Reason::unknown:
        return "owner-unknown-stop";
    case cli::Reason::publication_unknown:
        return "publication-unknown-stop";
    case cli::Reason::published_close_unknown:
        return "published-close-unknown-stop";
    case cli::Reason::input:
        return "input-refused";
    }
    return "unrecognized-result-stop";
}
[[nodiscard]] int failure(unsigned code, cli::Reason why) noexcept {
    // Fixed typed diagnostic only. No raw owner, path, SID or archive bytes.
    static_cast<void>(std::fprintf(stderr, "FlitzZip clean read-only: %s (%u)\n", reason_name(why), code));
    return static_cast<int>(code);
}
[[nodiscard]] bool append(ProcessArena& arena, std::string_view text) noexcept {
    if (arena.output_size > arena.output.size() || text.size() > arena.output.size() - arena.output_size)
        return false;
    std::copy(text.begin(), text.end(), arena.output.begin() + static_cast<std::ptrdiff_t>(arena.output_size));
    arena.output_size += text.size();
    return true;
}
[[nodiscard]] bool decimal(ProcessArena& arena, std::size_t value) noexcept {
    std::array<char, 3U * sizeof(std::size_t)> reversed{};
    std::size_t n = 0U;
    do {
        if (n == reversed.size())
            return false;
        reversed[n++] = static_cast<char>('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (n != 0U) {
        --n;
        if (!append(arena, std::string_view(reversed.data() + n, 1U)))
            return false;
    }
    return true;
}
[[nodiscard]] bool prepare_stdout() noexcept {
    // Exact process-local CRT byte transport for redirected stdout; not a
    // system setting or an interactive-console rendering claim. Configure
    // before any app output or archive owner work, without fallback/retry.
    const auto fd = _fileno(stdout);
    if (fd < 0 || _setmode(fd, _O_BINARY) < 0)
        return false;
    return std::setvbuf(stdout, nullptr, _IONBF, 0U) == 0;
}
[[nodiscard]] bool output_once(const ProcessArena& arena) noexcept {
    if (arena.output_size == 0U || arena.output_size > arena.output.size())
        return false;
    // The requested console/report output is assembled completely before one
    // bounded write. A partial stdout failure is never retried or labeled success.
    return std::fwrite(arena.output.data(), 1U, arena.output_size, stdout) == arena.output_size &&
           std::fflush(stdout) == 0;
}
[[nodiscard]] bool help(ProcessArena& arena) noexcept {
    return append(arena, "FlitzZip original Raw FLZIP read-only engineering profile\n"
                         "Usage:\n"
                         "  flitzzip-clean-readonly --help\n"
                         "  flitzzip-clean-readonly list --archive-root ROOT --archive-leaf FILE\n"
                         "  flitzzip-clean-readonly verify --archive-root ROOT --archive-leaf FILE\n"
                         "list inspects metadata; verify checks all member CRCs (not authentication).\n"
                         "Local NTFS, exact ASCII root/leaf, at most 64 members and 1067364 archive bytes.\n"
                         "This bounded profile does not yet create/extract or read other archive formats.\n"
                         "No Store entitlement is required for help, list or verify.\n");
}
[[nodiscard]] bool safe_listing_name(std::string_view name) noexcept {
    if (name.empty() || name.size() > snap::raw::max_path)
        return false;
    for (const auto c : name)
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '/' || c == '.' ||
              c == '_' || c == '-'))
            return false;
    return true;
}
[[nodiscard]] bool render(ProcessArena& arena, const cli::Result& result) noexcept {
    const auto receipt = arena.reader.observation();
    if (result.publication != cli::Publication::not_published || receipt.sticky_unknown || receipt.live_raw != 0U ||
        receipt.uncertain_raw != 0U)
        return false;
    if (result.reason == cli::Reason::help)
        return receipt.phase == native::ArchivePhase::unused && receipt.normal_calls == 0U &&
               arena.state.archive_life() == snap::Life::empty && help(arena);
    if (receipt.phase != native::ArchivePhase::retired || arena.state.archive_life() != snap::Life::closed ||
        result.members > snap::raw::max_members || result.logical > snap::raw::max_logical)
        return false;
    if (result.reason == cli::Reason::metadata_only) {
        const auto entries = arena.state.listing();
        if (entries.size() != result.members || !append(arena, "Metadata only; member data CRCs not verified.\n"))
            return false;
        std::size_t logical = 0U;
        for (const auto& member : entries) {
            // Names are requested archive-member listing data, not diagnostic
            // source paths. Recheck the bounded display alphabet before output.
            if (member.path_size > member.path.size() || !safe_listing_name(member.name()) ||
                member.size > snap::raw::max_member || member.size > snap::raw::max_logical - logical ||
                !append(arena, member.name()) || !append(arena, "\t") || !decimal(arena, member.size) ||
                !append(arena, "\n"))
                return false;
            logical += member.size;
        }
        return logical == result.logical && append(arena, "Members: ") && decimal(arena, result.members) &&
               append(arena, ", logical bytes: ") && decimal(arena, result.logical) && append(arena, "\n");
    }
    return result.reason == cli::Reason::verified && append(arena, "Verified all member CRCs. Members: ") &&
           decimal(arena, result.members) && append(arena, ", logical bytes: ") && decimal(arena, result.logical) &&
           append(arena, "\n");
}
}  // namespace
int wmain(int argc, wchar_t** argv) {
    if (!prepare_stdout()) {
        // Human-text stderr is a best-effort typed refusal, not an exact
        // redirected output claim when the transport admission itself failed.
        static_cast<void>(std::fputs("FlitzZip clean read-only: stdout-transport-refused (78)\n", stderr));
        return 78;
    }
    // Use a single explicitly constructed process-lifetime object, not a
    // typed static with an automatic CRT-termination destructor. Retain the
    // logical archive arena and native scratch/raw slots even on unknown.
    // There is no explicit destructor, retry or forced process termination.
    // Natural CRT/OS terminal effects are not a known-close observation.
    alignas(ProcessArena) static std::byte arena_storage[sizeof(ProcessArena)]{};
    auto& arena = *::new (static_cast<void*>(arena_storage)) ProcessArena{};
    const auto copied = copy_arguments(arena, argc, argv);
    if (copied != cli::ParseStatus::ok) {
        const auto refused = cli::parse_refusal(copied);
        return failure(refused.code, refused.reason);
    }
    const auto parsed =
        cli::parse(std::span<const std::u16string_view>(arena.arguments).first(arena.count), arena.plan, arena.stop);
    if (parsed != cli::ParseStatus::ok) {
        const auto refused = cli::parse_refusal(parsed);
        return failure(refused.code, refused.reason);
    }
    // This first product milestone supports only actual free read-only work.
    // A validated but unavailable create/extract command stops before any
    // native source, output or entitlement provider callback. This is not a
    // commercial feature lock; ordinary basic/recovery remain future free work.
    const auto command = arena.plan.command();
    if (command != cli::Command::help && command != cli::Command::list && command != cli::Command::verify)
        return failure(78U, cli::Reason::prerequisite_hold);
    const auto owner_bytes = std::as_bytes(std::span{&arena.reader, 1U});
    const auto result = cli::dispatch(arena.plan, arena.reader, owner_bytes, arena.state, arena.stop);
    const auto observed = arena.reader.observation();
    // Any contradictory live/unknown owner dominates the user-visible result.
    // Neither console rendering nor a known-abort label may hide uncertainty.
    if (observed.sticky_unknown || observed.live_raw != 0U || observed.uncertain_raw != 0U ||
        arena.state.archive_life() == snap::Life::unknown)
        return failure(79U, cli::Reason::unknown);
    if (result.code != 0U)
        return failure(result.code, result.reason);
    if (!render(arena, result) || !output_once(arena))
        return failure(78U, cli::Reason::input);
    return 0;
}
