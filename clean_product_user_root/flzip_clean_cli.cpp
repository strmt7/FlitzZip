#include "flzip_clean_cli.hpp"

#include <algorithm>
#include <limits>
#include <new>
#include <stdexcept>

namespace flitzzip::clean_cli {
namespace {
using snapshot::Life;
using snapshot::Outcome;
using snapshot::Token;
[[nodiscard]] bool overlap(const void* a, std::size_t an, const void* b, std::size_t bn) noexcept {
    if (an == 0U || bn == 0U)
        return false;
    if (a == nullptr || b == nullptr)
        return true;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < an : x - y < bn;
}
[[nodiscard]] bool contains(raw::View v, const void* object, std::size_t n) noexcept {
    if (v.empty() || v.data() == nullptr || object == nullptr || n == 0U)
        return false;
    const auto x = reinterpret_cast<std::uintptr_t>(v.data()), y = reinterpret_cast<std::uintptr_t>(object);
    return x <= y && y - x <= v.size() && n <= v.size() - static_cast<std::size_t>(y - x);
}
[[nodiscard]] bool ascii(std::u16string_view s) noexcept {
    if (s.size() > max_argument_units)
        return false;
    for (const auto c : s)
        if (c < 32U || c > 126U)
            return false;
    return true;
}
void copy(Text& to, std::u16string_view from) noexcept {
    to.length = from.size();
    for (std::size_t i = 0U; i < from.size(); ++i)
        to.bytes[i] = static_cast<char>(from[i]);
}
[[nodiscard]] bool leaf(std::string_view s) noexcept {
    return !s.empty() && s.size() <= raw::max_segment && s.find_first_of("\\/") == std::string_view::npos;
}
[[nodiscard]] constexpr char fold(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
[[nodiscard]] bool folded_equal(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0U; i < a.size(); ++i)
        if (fold(a[i]) != fold(b[i]))
            return false;
    return true;
}
// Separate private non-authoritative lexical data. No conversion to a
// CommandPlan field or real stage-name type exists. Its bounded view only
// lives through the pure make_plan below.
struct LexicalPlaceholder {
    std::array<char, 16U> bytes{};
    bool valid{};
    [[nodiscard]] std::string_view view() const& noexcept {
        return valid ? std::string_view(bytes.data(), bytes.size()) : std::string_view{};
    }
    std::string_view view() const&& = delete;
};
[[nodiscard]] LexicalPlaceholder choose_placeholder(std::string_view final, std::span<const std::string_view> members,
                                                    std::string_view previous = {}) noexcept {
    constexpr std::string_view prefix = "flitz-lexical-";
    static_assert(prefix.size() + 2U == 16U);
    for (std::size_t n = 0U; n < lexical_placeholders; ++n) {
        LexicalPlaceholder candidate{};
        std::copy(prefix.begin(), prefix.end(), candidate.bytes.begin());
        candidate.bytes[14U] = static_cast<char>(static_cast<unsigned>('0') + n / 10U);
        candidate.bytes[15U] = static_cast<char>(static_cast<unsigned>('0') + n % 10U);
        candidate.valid = true;
        const auto name = candidate.view();
        if (folded_equal(name, final) || folded_equal(name, previous))
            continue;
        bool excluded = false;
        for (const auto p : members) {
            if (folded_equal(name, p.substr(0U, p.find('/')))) {
                excluded = true;
                break;
            }
        }
        if (!excluded)
            return candidate;
    }
    return {};
}
[[nodiscard]] ParseStatus translated(snapshot::PlanStatus s) noexcept {
    switch (s) {
    case snapshot::PlanStatus::ok:
        return ParseStatus::ok;
    case snapshot::PlanStatus::count:
        return ParseStatus::count;
    case snapshot::PlanStatus::volume:
    case snapshot::PlanStatus::root_alias:
    case snapshot::PlanStatus::nested_root:
        return ParseStatus::root_alias;
    case snapshot::PlanStatus::destination_alias:
    case snapshot::PlanStatus::relative_alias:
    case snapshot::PlanStatus::file_directory:
    case snapshot::PlanStatus::duplicate:
        return ParseStatus::path_alias;
    case snapshot::PlanStatus::absolute:
    case snapshot::PlanStatus::leaf:
    case snapshot::PlanStatus::relative:
    case snapshot::PlanStatus::cap:
        return ParseStatus::path;
    case snapshot::PlanStatus::stopped:
        return ParseStatus::stopped;
    case snapshot::PlanStatus::overlap:
    case snapshot::PlanStatus::used:
        return ParseStatus::input;
    }
    return ParseStatus::input;
}
struct Proposed {
    Command command{Command::none};
    Text source{}, destination{}, archive{}, final{};
    std::array<Text, raw::max_members> members{};
    std::size_t count{};
};
[[nodiscard]] ParseStatus lexical(const Proposed& p, const std::atomic_bool& stop) noexcept {
    if (p.command == Command::help)
        return ParseStatus::ok;
    if (!leaf(p.archive.view()) || (p.command == Command::extract && !leaf(p.final.view())))
        return ParseStatus::path;
    std::array<std::string_view, raw::max_members> roster{};
    auto source = p.source.view();
    auto dest = p.destination.view();
    auto final = p.final.view();
    std::size_t count = p.count;
    if (p.command == Command::create || p.command == Command::create_basic) {
        final = p.archive.view();
        for (std::size_t i = 0U; i < count; ++i)
            roster[i] = p.members[i].view();
    } else {
        count = 1U;
        roster[0U] = p.archive.view();
    }
    const auto selected = std::span<const std::string_view>(roster).first(count);
    LexicalPlaceholder provisional_final{};
    if (p.command == Command::list || p.command == Command::verify) {
        dest = source;
        provisional_final = choose_placeholder({}, selected);
        if (!provisional_final.valid)
            return ParseStatus::input;
        final = provisional_final.view();
    }
    const auto provisional_stage = choose_placeholder(final, selected);
    if (!provisional_stage.valid)
        return ParseStatus::input;
    snapshot::Plan neutral;
    return translated(snapshot::make_plan({source, dest, final, provisional_stage.view(), selected}, neutral, stop));
}
[[nodiscard]] Result result(Reason why, Publication publication = Publication::not_published, std::size_t members = 0U,
                            std::size_t logical = 0U) noexcept {
    unsigned code = 78U;
    switch (why) {
    case Reason::help:
    case Reason::metadata_only:
    case Reason::verified:
    case Reason::committed:
        code = 0U;
        break;
    case Reason::usage:
    case Reason::path:
    case Reason::count:
    case Reason::path_alias:
    case Reason::root_alias:
        code = 2U;
        break;
    case Reason::unsupported_version:
        code = 3U;
        break;
    case Reason::wire_refused:
    case Reason::integrity:
        code = 4U;
        break;
    case Reason::known_abort:
        code = 5U;
        break;
    case Reason::stopped:
        code = 6U;
        break;
    case Reason::entitlement_unavailable:
        code = 7U;
        break;
    case Reason::resource_refused:
        code = 8U;
        break;
    case Reason::unknown:
    case Reason::publication_unknown:
    case Reason::published_close_unknown:
        code = 79U;
        break;
    case Reason::unused:
    case Reason::prerequisite_hold:
    case Reason::input:
        break;
    }
    return {code, why, publication, members, logical};
}
[[nodiscard]] Reason wire_reason(raw::Status s) noexcept {
    switch (s) {
    case raw::Status::version:
        return Reason::unsupported_version;
    case raw::Status::crc:
        return Reason::integrity;
    case raw::Status::allocation:
        return Reason::resource_refused;
    case raw::Status::ok:
        return Reason::verified;
    default:
        return Reason::wire_refused;
    }
}
}  // namespace

ParseStatus parse(std::span<const std::u16string_view> args, CommandPlan& out, const std::atomic_bool& stop) noexcept {
    if (overlap(&out, sizeof(out), &stop, sizeof(stop)))
        return ParseStatus::input;
    if (out.ready())
        return ParseStatus::used;
    if (args.size() >= max_argc)
        return ParseStatus::count;
    if (args.empty())
        return ParseStatus::usage;
    if (overlap(args.data(), args.size_bytes(), &out, sizeof(out)) ||
        overlap(args.data(), args.size_bytes(), &stop, sizeof(stop)))
        return ParseStatus::input;
    // Admit the outer descriptor span/count first, then all nested extents
    // and overlaps before reading any argument code unit or mutating output.
    for (const auto s : args) {
        if (s.size() > max_argument_units)
            return ParseStatus::path;
        const auto n = s.size() * sizeof(char16_t);
        if (overlap(s.data(), n, &out, sizeof(out)) || overlap(s.data(), n, &stop, sizeof(stop)))
            return ParseStatus::input;
    }
    if (stop.load(std::memory_order_relaxed))
        return ParseStatus::stopped;
    for (const auto s : args)
        if (!ascii(s))
            return ParseStatus::path;
    Proposed p{};
    if (args[0U] == u"--help") {
        if (args.size() != 1U)
            return ParseStatus::usage;
        p.command = Command::help;
    } else if (args[0U] == u"list" || args[0U] == u"verify") {
        if (args.size() != 5U || args[1U] != u"--archive-root" || args[3U] != u"--archive-leaf")
            return ParseStatus::usage;
        p.command = args[0U] == u"list" ? Command::list : Command::verify;
        copy(p.source, args[2U]);
        copy(p.archive, args[4U]);
    } else if (args[0U] == u"extract") {
        if (args.size() != 10U || args[1U] != u"--archive-root" || args[3U] != u"--archive-leaf" ||
            args[5U] != u"--destination-root" || args[7U] != u"--destination-leaf" || args[9U] != u"--all")
            return ParseStatus::usage;
        p.command = Command::extract;
        copy(p.source, args[2U]);
        copy(p.archive, args[4U]);
        copy(p.destination, args[6U]);
        copy(p.final, args[8U]);
    } else if (args[0U] == u"create" || args[0U] == u"create-basic") {
        if (args.size() < 7U || args[1U] != u"--source-root" || args[3U] != u"--destination-root" ||
            args[5U] != u"--archive-leaf" || (args.size() - 7U) % 2U != 0U)
            return ParseStatus::usage;
        p.count = (args.size() - 7U) / 2U;
        if (p.count == 0U || p.count > raw::max_members)
            return ParseStatus::count;
        for (std::size_t i = 0U; i < p.count; ++i)
            if (args[7U + 2U * i] != u"--member")
                return ParseStatus::usage;
        p.command = args[0U] == u"create" ? Command::create : Command::create_basic;
        copy(p.source, args[2U]);
        copy(p.destination, args[4U]);
        copy(p.archive, args[6U]);
        for (std::size_t i = 0U; i < p.count; ++i)
            copy(p.members[i], args[8U + 2U * i]);
    } else
        return ParseStatus::usage;
    const auto gate = lexical(p, stop);
    if (gate != ParseStatus::ok)
        return gate;
    if (stop.load(std::memory_order_relaxed))
        return ParseStatus::stopped;
    out.source_ = p.source;
    out.destination_ = p.destination;
    out.archive_ = p.archive;
    out.final_ = p.final;
    out.members_ = p.members;
    out.count_ = p.count;
    out.command_ = p.command;
    return ParseStatus::ok;
}
Result parse_refusal(ParseStatus s) noexcept {
    switch (s) {
    case ParseStatus::usage:
        return result(Reason::usage);
    case ParseStatus::path:
        return result(Reason::path);
    case ParseStatus::count:
        return result(Reason::count);
    case ParseStatus::path_alias:
        return result(Reason::path_alias);
    case ParseStatus::root_alias:
        return result(Reason::root_alias);
    case ParseStatus::stopped:
        return result(Reason::stopped);
    default:
        return result(Reason::input);
    }
}

class Controller final {
  public:
    Controller(const CommandPlan& p, Backend& b, State& s, const std::atomic_bool& stop) noexcept
        : p_(p), b_(b), s_(s), stop_(stop) {}
    [[nodiscard]] Result run() noexcept {
        if (stopped())
            return finish(result(Reason::stopped));
        if (p_.command() == Command::help)
            return finish(result(Reason::help));
        if (p_.command() == Command::create_basic) {
            // Explicit ordinary Raw creation is free, even when a provider
            // would deny or be unavailable. No provider query is made.
            const auto basic_receipt = b_.create(p_, stop_);
            return finish(transaction(basic_receipt, true));
        }
        if (p_.command() == Command::create) {
            // Only this independent prototype advanced new-work creation
            // route queries entitlement, after immutable pure parse/lexical
            // admission and before any archive/source/stage transaction.
            // No existing ordinary creation or recovery is gated.
            const auto admitted = b_.entitlement();
            if (admitted != Entitlement::admitted)
                return finish(result(Reason::entitlement_unavailable));
            if (stopped())
                return finish(result(Reason::stopped));
            const auto receipt = b_.create(p_, stop_);
            return finish(transaction(receipt, true));
        }
        if (p_.command() != Command::list && p_.command() != Command::verify && p_.command() != Command::extract)
            return finish(result(Reason::input));
        return read_archive();
    }

  private:
    const CommandPlan& p_;
    Backend& b_;
    State& s_;
    const std::atomic_bool& stop_;

    [[nodiscard]] bool stopped() const noexcept {
        return stop_.load(std::memory_order_relaxed);
    }
    [[nodiscard]] Result finish(Result value) noexcept {
        s_.result_ = value;
        return value;
    }
    [[nodiscard]] Result unknown(Publication publication = Publication::not_published) noexcept {
        s_.life_ = Life::unknown;
        return finish(result(publication == Publication::published ? Reason::published_close_unknown : Reason::unknown,
                             publication));
    }
    [[nodiscard]] Result close_finish(Result value) noexcept {
        if (s_.life_ != Life::held || s_.owner_ == 0U)
            return unknown(value.publication);
        if (b_.archive_close(s_.owner_) != Outcome::known_ok)
            return unknown(value.publication);
        s_.life_ = Life::closed;
        s_.owner_ = 0U;
        std::vector<raw::Byte>{}.swap(s_.arena_);
        s_.scratch_.fill(raw::Byte{});
        if (value.reason != Reason::metadata_only)
            s_.manifest_ = {};
        return finish(value);
    }
    [[nodiscard]] Result failed_observation(Outcome v) noexcept {
        if (v == Outcome::known_refused)
            return close_finish(result(Reason::known_abort));
        return unknown();
    }
    [[nodiscard]] static Result transaction(const TransactionReceipt& r, bool creating) noexcept {
        const auto known =
            r.all_known_retired && r.publication == Publication::not_published && !r.independent_source_mismatch;
        const auto invalid = []() noexcept { return result(Reason::unknown, Publication::unassessed); };
        switch (r.result) {
        case TransactionTerminal::committed:
            return r.all_known_retired && r.publication == Publication::published && !r.independent_source_mismatch
                       ? result(Reason::committed, Publication::published)
                       : invalid();
        case TransactionTerminal::known_abort:
            return known ? result(Reason::known_abort) : invalid();
        case TransactionTerminal::stopped:
            return known ? result(Reason::stopped) : invalid();
        case TransactionTerminal::resource_refused:
            return known ? result(Reason::resource_refused) : invalid();
        case TransactionTerminal::prerequisite_hold:
            return known ? result(Reason::prerequisite_hold) : invalid();
        case TransactionTerminal::integrity_refused:
            return creating && r.all_known_retired && r.publication == Publication::not_published &&
                           r.independent_source_mismatch
                       ? result(Reason::integrity)
                       : invalid();
        case TransactionTerminal::owner_unknown:
            return !r.all_known_retired && r.publication == Publication::not_published && !r.independent_source_mismatch
                       ? result(Reason::unknown)
                       : invalid();
        case TransactionTerminal::publication_unknown:
            return !r.all_known_retired && r.publication == Publication::unassessed && !r.independent_source_mismatch
                       ? result(Reason::publication_unknown, Publication::unassessed)
                       : invalid();
        case TransactionTerminal::published_close_unknown:
            return !r.all_known_retired && r.publication == Publication::published && !r.independent_source_mismatch
                       ? result(Reason::published_close_unknown, Publication::published)
                       : invalid();
        }
        return invalid();
    }
    [[nodiscard]] bool check_read(unsigned pass, std::size_t offset, raw::Output out, bool eof) noexcept {
        if (stopped()) {
            static_cast<void>(close_finish(result(Reason::stopped)));
            return false;
        }
        const auto value = b_.archive_read(s_.owner_, pass, offset, out);
        if (value.count > out.size() || (value.outcome != Outcome::known_ok && value.count != 0U)) {
            static_cast<void>(unknown());
            return false;
        }
        if (value.outcome != Outcome::known_ok) {
            static_cast<void>(failed_observation(value.outcome));
            return false;
        }
        if (value.count != (eof ? 0U : out.size())) {
            static_cast<void>(close_finish(result(Reason::known_abort)));
            return false;
        }
        return true;
    }
    [[nodiscard]] bool admitted_pass(unsigned pass) noexcept {
        if (stopped()) {
            static_cast<void>(close_finish(result(Reason::stopped)));
            return false;
        }
        const auto before = b_.archive_check(s_.owner_, s_.arena_.size());
        if (before != Outcome::known_ok) {
            static_cast<void>(failed_observation(before));
            return false;
        }
        if (stopped()) {
            static_cast<void>(close_finish(result(Reason::stopped)));
            return false;
        }
        const auto seek = b_.archive_seek(s_.owner_, pass);
        if (seek != Outcome::known_ok) {
            static_cast<void>(failed_observation(seek));
            return false;
        }
        for (std::size_t offset = 0U; offset < s_.arena_.size();) {
            const auto n = std::min(s_.scratch_.size(), s_.arena_.size() - offset);
            if (pass == 1U) {
                if (!check_read(pass, offset, raw::Output(s_.arena_).subspan(offset, n), false))
                    return false;
            } else {
                auto scratch = raw::Output(s_.scratch_).first(n);
                std::fill(scratch.begin(), scratch.end(), raw::Byte{});
                if (!check_read(pass, offset, scratch, false))
                    return false;
                const auto expected = raw::View(s_.arena_).subspan(offset, n);
                if (!std::equal(scratch.begin(), scratch.end(), expected.begin())) {
                    // Independent same-held second-read equality witness of
                    // the private exact admitted first-pass arena.
                    static_cast<void>(close_finish(result(Reason::integrity)));
                    return false;
                }
            }
            offset += n;
        }
        auto end = raw::Output(s_.scratch_).first(1U);
        end[0U] = raw::Byte{};
        if (!check_read(pass, s_.arena_.size(), end, true))
            return false;
        if (stopped()) {
            static_cast<void>(close_finish(result(Reason::stopped)));
            return false;
        }
        const auto after = b_.archive_check(s_.owner_, s_.arena_.size());
        if (after != Outcome::known_ok) {
            static_cast<void>(failed_observation(after));
            return false;
        }
        return true;
    }
    [[nodiscard]] Result read_archive() noexcept {
        if (stopped())
            return finish(result(Reason::stopped));
        s_.life_ = Life::reserved;
        const auto receipt = b_.open_archive(p_.source_root(), p_.archive_leaf());
        s_.owner_ = receipt.owner;
        if (receipt.result == Outcome::known_refused && receipt.owner == 0U && receipt.extent == 0U) {
            if (receipt.refusal != ArchiveRefusal::ordinary && receipt.refusal != ArchiveRefusal::resource)
                return unknown();
            s_.life_ = Life::empty;
            return finish(
                result(receipt.refusal == ArchiveRefusal::resource ? Reason::resource_refused : Reason::known_abort));
        }
        if (receipt.result != Outcome::known_ok || receipt.owner == 0U || receipt.refusal != ArchiveRefusal::ordinary)
            return unknown();
        s_.life_ = Life::held;
        if (receipt.extent > raw::max_complete)
            return close_finish(result(Reason::resource_refused));
        if (receipt.extent < minimum_archive)
            return close_finish(result(Reason::wire_refused));
        const auto extent = static_cast<std::size_t>(receipt.extent);
        try {
            std::vector<raw::Byte> exact(extent);
            if (exact.size() != extent || exact.capacity() != extent)
                return close_finish(result(Reason::resource_refused));
            s_.arena_.swap(exact);
        } catch (const std::bad_alloc&) {
            return close_finish(result(Reason::resource_refused));
        } catch (const std::length_error&) {
            return close_finish(result(Reason::resource_refused));
        }
        if (!admitted_pass(1U) || !admitted_pass(2U))
            return s_.result_;
        if (stopped())
            return close_finish(result(Reason::stopped));
        const auto metadata = raw::inspect_metadata(s_.arena_);
        if (metadata.status != raw::Status::ok)
            return close_finish(result(wire_reason(metadata.status)));
        const auto members = metadata.manifest.count, logical = metadata.manifest.logical;
        if (p_.command() == Command::list) {
            s_.manifest_ = metadata.manifest;
            return close_finish(result(Reason::metadata_only, Publication::not_published, members, logical));
        }
        if (stopped())
            return close_finish(result(Reason::stopped));
        const auto verified = raw::verify_all(s_.arena_);
        if (verified != raw::Status::ok)
            return close_finish(result(wire_reason(verified)));
        if (p_.command() == Command::verify)
            return close_finish(result(Reason::verified, Publication::not_published, members, logical));
        if (stopped())
            return close_finish(result(Reason::stopped));
        // No destination callback until the complete immutable arena has
        // passed the exact Raw full check. Backend receives the exact borrowed
        // manifest/arena only for this synchronous call, including unknown
        // returns, never a generated or user-supplied temporary stage name.
        const auto extract_receipt = transaction(b_.extract(p_, s_.arena_, metadata.manifest, stop_), false);
        if (extract_receipt.code == 79U)
            return finish(extract_receipt);  // no successor including known-held archive close
        const auto enriched = result(extract_receipt.reason, extract_receipt.publication,
                                     extract_receipt.reason == Reason::committed ? members : 0U,
                                     extract_receipt.reason == Reason::committed ? logical : 0U);
        return close_finish(enriched);
    }
};
Result dispatch(const CommandPlan& p, Backend& b, raw::View backend_storage, State& state,
                const std::atomic_bool& stop) noexcept {
    // Invalid overlapping representations are refused without writing any
    // potentially overlapped object. All ordinary disjoint inputs are one
    // use; a failed prerequisite is not permission for same-state retry.
    if (overlap(&p, sizeof(p), &state, sizeof(state)) || overlap(&p, sizeof(p), &stop, sizeof(stop)) ||
        overlap(&state, sizeof(state), &stop, sizeof(stop)) || overlap(&b, sizeof(b), &state, sizeof(state)) ||
        overlap(&b, sizeof(b), &p, sizeof(p)) || overlap(&b, sizeof(b), &stop, sizeof(stop)) ||
        overlap(&p, sizeof(p), backend_storage.data(), backend_storage.size()) ||
        overlap(&state, sizeof(state), backend_storage.data(), backend_storage.size()) ||
        overlap(&stop, sizeof(stop), backend_storage.data(), backend_storage.size()))
        return result(Reason::input);
    if (state.started_)
        return state.result_;
    state.started_ = true;
    if (!p.ready() || !contains(backend_storage, &b, sizeof(Backend))) {
        state.result_ = result(Reason::input);
        return state.result_;
    }
    return Controller(p, b, state, stop).run();
}

}  // namespace flitzzip::clean_cli
