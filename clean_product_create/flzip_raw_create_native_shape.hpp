#pragma once

// Original native-shaped archive-create ownership composition. Only an
// injected synchronous transport is involved; there are no OS calls here.
#include "flzip_raw_create.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace flitzzip::clean_raw_v1_create::native_shape {
namespace raw = clean_raw_v1_multi;
inline constexpr std::size_t prefix_cap = raw::max_members * (raw::max_segments - 1U);
inline constexpr std::size_t source_slot_cap = raw::max_members * raw::max_segments;
inline constexpr std::size_t owner_slot_cap = source_slot_cap + 1U;
inline constexpr std::size_t chunk_bytes = 4096U;
inline constexpr std::size_t transport_cap = 8192U;
inline constexpr std::size_t staging_chunk_cap = (raw::max_complete + chunk_bytes - 1U) / chunk_bytes;
inline constexpr std::size_t body_cap = raw::max_complete + chunk_bytes;
static_assert(prefix_cap == 448U && owner_slot_cap == 513U && staging_chunk_cap == 261U);
static_assert(body_cap == 1071460U && max_named_body_bytes + body_cap == 4301512U);

enum class Kind { directory, regular };
enum class SlotLife { empty, uncertain, held, retired };
struct Evidence {
    Identity id{};
    Kind kind{Kind::directory};
    std::size_t extent{};
    std::uint32_t links{};
    bool ordinary{};
    bool no_reparse{};
    bool unnamed_stream{};
    bool operator==(const Evidence&) const = default;
};
struct Observed {
    Outcome outcome{Outcome::unknown};
    Evidence evidence{};
};
struct Named {
    Outcome outcome{Outcome::unknown};
    bool present{};
    Evidence evidence{};
};
struct Count {
    Outcome outcome{Outcome::unknown};
    std::size_t bytes{};
};
using Handle = std::uint64_t;

// Relative lookup is an independently admitted single exact leaf, not a
// combined path or a permission grant. Raw handle ownership is explicit.
// A known-refused acquisition has no effect and leaves its handle zero.
// Known no-effect rename leaves the original held leaf unchanged. The future
// native transport must independently prove name, identity, share, ACL and
// no-reparse contracts, including its private transient probe ownership.
// Unknown forbids any implicit retirement, retry or successor. No exceptions.
class Transport {
  public:
    virtual ~Transport() = default;
    [[nodiscard]] virtual bool stop_requested() noexcept = 0;
    [[nodiscard]] virtual Observed observe(Handle) noexcept = 0;
    [[nodiscard]] virtual Named probe(Handle, std::string_view) noexcept = 0;
    [[nodiscard]] virtual Outcome open(Handle, std::string_view, Kind, Handle&) noexcept = 0;
    [[nodiscard]] virtual Outcome create_new(Handle, std::string_view, Handle&) noexcept = 0;
    [[nodiscard]] virtual Count read_at(Handle, std::size_t, raw::Output) noexcept = 0;
    [[nodiscard]] virtual Count write_once(Handle, raw::View) noexcept = 0;
    [[nodiscard]] virtual Outcome flush(Handle) noexcept = 0;
    [[nodiscard]] virtual Outcome rename_no_replace(Handle, Handle, std::string_view, std::string_view) noexcept = 0;
    // Known erase marks this exact held staging object for deletion. The
    // only subsequent operation on it is one close; observe is not permitted.
    [[nodiscard]] virtual Outcome erase(Handle, Handle, std::string_view) noexcept = 0;
    [[nodiscard]] virtual Outcome close(Handle) noexcept = 0;
};

struct ExpectedPrefix {
    std::string_view path;
    Identity identity{};
};
enum class PlanStatus { unused, refused, ready };

template <std::size_t N> struct Text {
    std::array<char, N> data{};
    std::size_t size{};
    [[nodiscard]] bool assign(std::string_view s) noexcept {
        if (s.empty() || s.size() > N)
            return false;
        std::copy(s.begin(), s.end(), data.begin());
        size = s.size();
        return true;
    }
    [[nodiscard]] std::string_view view() const noexcept {
        return size <= N ? std::string_view(data.data(), size) : std::string_view{};
    }
};
struct Prefix {
    Text<raw::max_path> path{};
    Identity identity{};
};
struct File {
    Text<raw::max_path> path{};
    Identity identity{};
    std::size_t extent{};
    std::size_t offset{};
};

namespace detail {
[[nodiscard]] inline bool valid_id(const Identity& id) noexcept {
    return id.volume != 0U && (id.high != 0U || id.low != 0U);
}
[[nodiscard]] inline bool valid_parent(const Parent& p) noexcept {
    return valid_id(p.identity) && p.lease != 0U && p.ordinary_directory && p.no_reparse;
}
[[nodiscard]] inline bool same_parent(const Parent& a, const Parent& b) noexcept {
    return a.identity == b.identity && a.lease == b.lease && a.ordinary_directory == b.ordinary_directory &&
           a.no_reparse == b.no_reparse && a.private_staging == b.private_staging;
}
[[nodiscard]] inline char folded(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}
[[nodiscard]] inline bool fold_equal(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return folded(x) == folded(y); });
}
[[nodiscard]] inline bool one_leaf(std::string_view leaf) noexcept {
    if (leaf.size() > raw::max_segment || leaf.find('/') != std::string_view::npos ||
        leaf.find('\\') != std::string_view::npos)
        return false;
    const std::array<raw::InputMember, 1U> role{{{leaf, {}}}};
    return raw::pack(role).status == raw::Status::ok;
}
[[nodiscard]] inline std::uint64_t logical_token(std::size_t index) noexcept {
    return std::numeric_limits<std::uint64_t>::max() - static_cast<std::uint64_t>(index);
}
}  // namespace detail

class Plan {
  public:
    Plan() = default;
    Plan(const Plan&) = delete;
    Plan& operator=(const Plan&) = delete;
    [[nodiscard]] PlanStatus status() const noexcept {
        return status_;
    }
    [[nodiscard]] std::size_t file_count() const noexcept {
        return count_;
    }
    [[nodiscard]] std::size_t prefix_count() const noexcept {
        return prefixes_;
    }
    [[nodiscard]] const Parent& source() const noexcept {
        return source_;
    }
    [[nodiscard]] const Parent& destination() const noexcept {
        return destination_;
    }
    [[nodiscard]] std::string_view staging() const noexcept {
        return staging_.view();
    }
    [[nodiscard]] std::string_view final_name() const noexcept {
        return final_.view();
    }
    [[nodiscard]] const File* file(std::size_t i) const noexcept {
        return status_ == PlanStatus::ready && i < count_ ? &files_[i] : nullptr;
    }
    [[nodiscard]] const Prefix* prefix(std::string_view name) const noexcept {
        if (status_ != PlanStatus::ready)
            return nullptr;
        for (std::size_t i = 0U; i < prefixes_; ++i)
            if (dirs_[i].path.view() == name)
                return &dirs_[i];
        return nullptr;
    }
    [[nodiscard]] bool distinct_staging(const Identity& id) const noexcept {
        if (!detail::valid_id(id) || id.volume != destination_.identity.volume || id == source_.identity ||
            id == destination_.identity)
            return false;
        for (std::size_t i = 0U; i < count_; ++i)
            if (files_[i].identity == id)
                return false;
        for (std::size_t i = 0U; i < prefixes_; ++i)
            if (dirs_[i].identity == id)
                return false;
        return true;
    }

    // Only metadata and original empty-member shape are considered here.
    // Once refused or ready a plan is not rebound. Caller spans are copied.
    [[nodiscard]] bool admit(std::span<const ExpectedSource> files, std::span<const ExpectedPrefix> dirs,
                             const Parent& source, const Parent& destination, std::string_view staging,
                             std::string_view final_name) noexcept {
        if (status_ != PlanStatus::unused)
            return false;
        status_ = PlanStatus::refused;
        if (files.empty() || files.size() > raw::max_members || dirs.size() > prefix_cap ||
            !detail::valid_parent(source) || !detail::valid_parent(destination) || !destination.private_staging ||
            ((source.identity == destination.identity) != (source.lease == destination.lease)) ||
            !detail::one_leaf(staging) || !detail::one_leaf(final_name) || detail::fold_equal(staging, final_name))
            return false;
        for (std::size_t i = 0U; i <= raw::max_members; ++i)
            if (detail::logical_token(i) == source.lease || detail::logical_token(i) == destination.lease)
                return false;
        std::array<raw::InputMember, raw::max_members> empty{};
        std::size_t logical = 0U;
        for (std::size_t i = 0U; i < files.size(); ++i) {
            const auto& f = files[i];
            if (f.extent > raw::max_member || f.extent > raw::max_logical - logical || !detail::valid_id(f.identity) ||
                f.identity.volume != source.identity.volume || f.identity == source.identity ||
                f.identity == destination.identity || !files_[i].path.assign(f.path))
                return false;
            for (std::size_t j = 0U; j < i; ++j)
                if (files_[j].identity == f.identity)
                    return false;
            if (source.identity == destination.identity) {
                const auto top = f.path.substr(0U, f.path.find('/'));
                if (detail::fold_equal(top, staging) || detail::fold_equal(top, final_name))
                    return false;
            }
            files_[i].identity = f.identity;
            files_[i].extent = f.extent;
            empty[i].path = f.path;
            logical += f.extent;
        }
        if (raw::pack(std::span<const raw::InputMember>(empty).first(files.size())).status != raw::Status::ok)
            return false;
        count_ = files.size();
        std::sort(files_.begin(), files_.begin() + static_cast<std::ptrdiff_t>(count_),
                  [](const File& a, const File& b) { return a.path.view() < b.path.view(); });
        std::size_t cursor = 0U;
        for (std::size_t i = 0U; i < count_; ++i) {
            files_[i].offset = cursor;
            cursor += files_[i].extent;
            const auto name = files_[i].path.view();
            for (auto slash = name.find('/'); slash != std::string_view::npos; slash = name.find('/', slash + 1U)) {
                const auto p = name.substr(0U, slash);
                bool found = false;
                for (std::size_t j = 0U; j < prefixes_; ++j) {
                    const auto old = dirs_[j].path.view();
                    if (detail::fold_equal(old, p)) {
                        if (old != p)
                            return false;
                        found = true;
                    }
                }
                if (!found) {
                    if (prefixes_ >= prefix_cap || !dirs_[prefixes_].path.assign(p))
                        return false;
                    ++prefixes_;
                }
            }
        }
        if (dirs.size() != prefixes_ || cursor != logical)
            return false;
        for (const auto& d : dirs) {
            if (!detail::valid_id(d.identity) || d.identity.volume != source.identity.volume ||
                d.identity == source.identity || d.identity == destination.identity)
                return false;
            for (std::size_t i = 0U; i < count_; ++i)
                if (files_[i].identity == d.identity)
                    return false;
            Prefix* target = nullptr;
            for (std::size_t j = 0U; j < prefixes_; ++j) {
                if (dirs_[j].identity == d.identity)
                    return false;
                if (dirs_[j].path.view() == d.path)
                    target = &dirs_[j];
            }
            if (target == nullptr || detail::valid_id(target->identity))
                return false;
            target->identity = d.identity;
        }
        for (std::size_t i = 0U; i < prefixes_; ++i)
            if (!detail::valid_id(dirs_[i].identity))
                return false;
        if (!staging_.assign(staging) || !final_.assign(final_name))
            return false;
        source_ = source;
        destination_ = destination;
        status_ = PlanStatus::ready;
        return true;
    }

  private:
    PlanStatus status_{PlanStatus::unused};
    Parent source_{}, destination_{};
    Text<raw::max_segment> staging_{}, final_{};
    std::array<File, raw::max_members> files_{};
    std::array<Prefix, prefix_cap> dirs_{};
    std::size_t count_{};
    std::size_t prefixes_{};
};

struct NativeSlot {
    Handle raw{};
    Identity identity{};
    Kind kind{Kind::directory};
    SlotLife life{SlotLife::empty};
};
struct Chain {
    std::array<NativeSlot, raw::max_segments> slots{};
    std::size_t count{};
    bool read{};
    bool verified{};
};

class Backend final : public clean_raw_v1_create::Backend {
  public:
    Backend(Transport& t, const Plan& p) noexcept : t_(t), p_(p) {}
    Backend(const Backend&) = delete;
    Backend& operator=(const Backend&) = delete;
    // Intentionally no destructor cleanup; caller owns retained custody.
    [[nodiscard]] bool unknown() const noexcept {
        return unknown_;
    }
    [[nodiscard]] bool published() const noexcept {
        return published_;
    }
    [[nodiscard]] std::size_t calls() const noexcept {
        return calls_;
    }
    [[nodiscard]] std::size_t held_slots() const noexcept {
        std::size_t n = 0U;
        for (const auto& chain : chains_)
            for (const auto& s : chain.slots)
                if (s.life == SlotLife::held || s.life == SlotLife::uncertain)
                    ++n;
        if (stage_.life == SlotLife::held || stage_.life == SlotLife::uncertain)
            ++n;
        return n;
    }
    [[nodiscard]] bool stop_requested() noexcept override {
        return !admitted() || unknown_ || (erased_ && stage_.life == SlotLife::held) || t_.stop_requested();
    }

    [[nodiscard]] Outcome open_source(const Parent& parent, const SourceRecord& record,
                                      Owner& owner) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!admitted() || opening_ended_ || open_count_ >= p_.file_count() || owner != Owner{} ||
            !detail::same_parent(parent, p_.source()))
            return Outcome::known_refused;
        const auto i = open_count_;
        const auto* file = p_.file(i);
        if (file == nullptr)
            return poison();
        const auto& f = *file;
        if (record.name() != f.path.view() || record.identity != f.identity || record.extent != f.extent ||
            record.offset != f.offset)
            return Outcome::known_refused;
        auto& chain = chains_[i];
        if (!root(parent))
            return poison();
        auto parent_raw = parent.lease;
        auto parent_id = parent.identity;
        const auto name = f.path.view();
        std::size_t at = 0U;
        for (;;) {
            auto end = name.find('/', at);
            const bool last = end == std::string_view::npos;
            if (last)
                end = name.size();
            if (chain.count >= raw::max_segments)
                return poison();
            const auto component = name.substr(at, end - at);
            const auto* prefix = last ? nullptr : p_.prefix(name.substr(0U, end));
            if (!last && prefix == nullptr)
                return poison();
            const auto id = last ? f.identity : prefix->identity;
            const auto kind = last ? Kind::regular : Kind::directory;
            const auto extent = last ? f.extent : 0U;
            if (!exact_observe(parent_raw, parent_id, Kind::directory, 0U))
                return poison();
            auto& slot = chain.slots[chain.count];
            slot.identity = id;
            slot.kind = kind;
            slot.life = SlotLife::uncertain;
            ++chain.count;  // retained before the transport owns a new handle
            if (!start())
                return Outcome::unknown;
            const auto result = t_.open(parent_raw, component, kind, slot.raw);
            if (result == Outcome::known_refused && slot.raw == 0U) {
                slot.life = SlotLife::empty;
                --chain.count;
                opening_ended_ = true;
                return retire_chain(chain) ? Outcome::known_refused : Outcome::unknown;
            }
            if (result != Outcome::known_ok || !unique(slot))
                return poison();
            if (!exact_observe(slot.raw, id, kind, extent) || !name_is(parent_raw, component, id, kind, extent))
                return poison();
            slot.life = SlotLife::held;
            if (last)
                break;
            parent_raw = slot.raw;
            parent_id = id;
            at = end + 1U;
        }
        owner = {f.identity, detail::logical_token(i)};
        ++open_count_;
        ++live_sources_;
        return Outcome::known_ok;
    }

    [[nodiscard]] ReadReceipt read_source(const Owner& owner, raw::Output output) noexcept override {
        opening_ended_ = true;
        if (unknown_)
            return {Outcome::unknown, 0U, false};
        if (!admitted() || source_failed_ || open_count_ != p_.file_count() || read_count_ >= open_count_ ||
            live_sources_ != open_count_ || !source_owner(owner, read_count_))
            return {Outcome::known_refused, 0U, false};
        auto& chain = chains_[read_count_];
        auto& leaf = chain.slots[chain.count - 1U];
        const auto* file = p_.file(read_count_);
        if (file == nullptr)
            return {poison(), 0U, false};
        const auto n = file->extent;
        if (output.size() != n || chain.read)
            return {Outcome::known_refused, 0U, false};
        const auto r = read_pass(leaf, n, output, {}, true);
        if (r.outcome == Outcome::known_ok) {
            chain.read = true;
            ++read_count_;
        } else {
            source_failed_ = true;
        }
        return r;
    }
    [[nodiscard]] Outcome verify_source(const Owner& owner, raw::View expected) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!admitted() || source_failed_ || read_count_ != p_.file_count() || verify_count_ >= read_count_ ||
            live_sources_ != open_count_ || !source_owner(owner, verify_count_))
            return Outcome::known_refused;
        auto& chain = chains_[verify_count_];
        auto& leaf = chain.slots[chain.count - 1U];
        const auto* file = p_.file(verify_count_);
        if (file == nullptr)
            return poison();
        const auto n = file->extent;
        if (!chain.read || chain.verified || expected.size() != n)
            return Outcome::known_refused;
        const auto r = read_pass(leaf, n, {}, expected, false);
        if (r.outcome == Outcome::known_ok) {
            chain.verified = true;
            ++verify_count_;
        } else {
            source_failed_ = true;
        }
        return r.outcome;
    }
    [[nodiscard]] Outcome close_source(const Owner& owner) noexcept override {
        opening_ended_ = true;
        if (!admitted() || unknown_ || live_sources_ == 0U || !source_owner(owner, live_sources_ - 1U))
            return poison();
        auto& chain = chains_[live_sources_ - 1U];
        if (!retire_chain(chain))
            return Outcome::unknown;
        --live_sources_;
        return Outcome::known_ok;
    }

    [[nodiscard]] Outcome begin_staging(const Parent& parent, std::string_view final_name,
                                        Owner& owner) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!admitted() || source_failed_ || verify_count_ != p_.file_count() || live_sources_ != 0U ||
            stage_begin_attempted_ || stage_.life != SlotLife::empty || owner != Owner{} ||
            !destination(parent, final_name))
            return Outcome::known_refused;
        stage_begin_attempted_ = true;
        if (!root(parent))
            return poison();
        if (!absent(parent.lease, final_name) || !absent(parent.lease, p_.staging()))
            return unknown_ ? Outcome::unknown : Outcome::known_refused;
        stage_.kind = Kind::regular;
        stage_.life = SlotLife::uncertain;
        if (!start())
            return Outcome::unknown;
        const auto r = t_.create_new(parent.lease, p_.staging(), stage_.raw);
        if (r == Outcome::known_refused && stage_.raw == 0U) {
            stage_.life = SlotLife::empty;
            return Outcome::known_refused;
        }
        if (r != Outcome::known_ok || !unique(stage_))
            return poison();
        const auto got = observe(stage_.raw);
        if (got.outcome != Outcome::known_ok || !p_.distinct_staging(got.evidence.id) ||
            !matches(got.evidence, got.evidence.id, Kind::regular, 0U, true))
            return poison();
        stage_.identity = got.evidence.id;
        if (!name_is(parent.lease, p_.staging(), stage_.identity, Kind::regular, 0U) || !root(parent))
            return poison();
        stage_.life = SlotLife::held;
        owner = {stage_.identity, detail::logical_token(raw::max_members)};
        return Outcome::known_ok;
    }
    [[nodiscard]] WriteReceipt write_once(const Owner& owner, raw::View input) noexcept override {
        if (unknown_)
            return {Outcome::unknown, 0U};
        if (!stage_owner(owner) || write_started_ || input.empty() || input.size() > raw::max_complete)
            return {Outcome::known_refused, 0U};
        write_started_ = true;
        if (!exact_observe(stage_.raw, stage_.identity, Kind::regular, 0U))
            return {unknown_ ? Outcome::unknown : Outcome::known_refused, 0U};
        archive_size_ = input.size();
        std::copy(input.begin(), input.end(), archive_.begin());
        if (!start())
            return {Outcome::unknown, 0U};
        const auto r = t_.write_once(stage_.raw, input);
        if (!known(r.outcome) || r.bytes > input.size())
            return {poison(), 0U};
        written_ = r.bytes;
        if (!identity_observe(stage_) || !exact_observe(stage_.raw, stage_.identity, Kind::regular, written_))
            return {unknown_ ? Outcome::unknown : Outcome::known_refused, written_};
        whole_written_ = r.outcome == Outcome::known_ok && written_ == archive_size_;
        return {r.outcome, r.bytes};
    }
    [[nodiscard]] Outcome flush(const Owner& owner) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!stage_owner(owner) || !whole_written_ || flush_attempted_)
            return Outcome::known_refused;
        flush_attempted_ = true;
        if (!stage_extent() || !start())
            return unknown_ ? Outcome::unknown : Outcome::known_refused;
        const auto r = t_.flush(stage_.raw);
        if (!known(r))
            return poison();
        if (r != Outcome::known_ok)
            return r;
        if (!stage_extent())
            return unknown_ ? Outcome::unknown : Outcome::known_refused;
        flushed_ = true;
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome verify_staging(const Owner& owner, raw::View expected) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!stage_owner(owner) || !flushed_ || verify_stage_attempted_ || !same_archive(expected))
            return Outcome::known_refused;
        verify_stage_attempted_ = true;
        const auto r = archive_pass();
        if (r == Outcome::known_ok)
            staged_verified_ = true;
        return r;
    }
    [[nodiscard]] Outcome prepublish(const Parent& parent, const Owner& owner, std::string_view final_name,
                                     raw::View expected) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!stage_owner(owner) || !staged_verified_ || prepare_attempted_ || !destination(parent, final_name) ||
            !same_archive(expected))
            return Outcome::known_refused;
        prepare_attempted_ = true;
        if (!root(parent))
            return poison();
        if (!name_is(parent.lease, p_.staging(), stage_.identity, Kind::regular, archive_size_) ||
            !absent(parent.lease, final_name))
            return unknown_ ? Outcome::unknown : Outcome::known_refused;
        const auto r = archive_pass();
        if (r != Outcome::known_ok)
            return r;
        if (!root(parent))
            return poison();
        prepared_ = true;
        return Outcome::known_ok;
    }
    [[nodiscard]] PublishReceipt publish_no_replace(const Parent& parent, const Owner& owner,
                                                    std::string_view final_name) noexcept override {
        if (!stage_owner(owner) || !prepared_ || rename_attempted_ || !destination(parent, final_name))
            return {poison(), false, false, false};
        if (!root(parent))
            return {poison(), false, false, false};
        // This is the single publication authority, not the earlier absence.
        rename_attempted_ = true;
        if (!start())
            return {Outcome::unknown, false, false, false};
        const auto r = t_.rename_no_replace(parent.lease, stage_.raw, p_.staging(), final_name);
        if (r == Outcome::known_ok) {
            published_ = true;  // irreversible before any follow-up observation
            if (!root(parent) || !name_is(parent.lease, final_name, stage_.identity, Kind::regular, archive_size_) ||
                !absent(parent.lease, p_.staging()) || !root(parent))
                return {poison(), false, false, false};
            return {Outcome::known_ok, true, true, false};
        }
        if (r != Outcome::known_refused)
            return {poison(), false, false, false};
        if (!root(parent) || !name_is(parent.lease, p_.staging(), stage_.identity, Kind::regular, archive_size_) ||
            !final_not_ours(parent.lease, final_name) || archive_pass() != Outcome::known_ok || !root(parent))
            return {poison(), false, false, false};
        return {Outcome::known_refused, false, false, true};
    }
    [[nodiscard]] Outcome verify_published(const Parent& parent, const Owner& owner, std::string_view final_name,
                                           raw::View expected) noexcept override {
        if (!stage_owner(owner) || !published_ || final_verified_ || !destination(parent, final_name) ||
            !same_archive(expected))
            return poison();
        if (!root(parent) || !name_is(parent.lease, final_name, stage_.identity, Kind::regular, archive_size_) ||
            !absent(parent.lease, p_.staging()) || archive_pass() != Outcome::known_ok || !root(parent))
            return poison();
        final_verified_ = true;
        return Outcome::known_ok;
    }
    [[nodiscard]] Outcome erase_staging(const Parent& parent, const Owner& owner) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!stage_owner(owner) || published_ || erase_attempted_ || !detail::same_parent(parent, p_.destination()))
            return Outcome::known_refused;
        erase_attempted_ = true;
        if (!root(parent))
            return poison();
        const auto held = observe(stage_.raw);
        if (held.outcome != Outcome::known_ok || !matches(held.evidence, stage_.identity, Kind::regular, 0U, false))
            return poison();
        // An identity-bound probe is required even after a partial write.
        const auto n = probe(parent.lease, p_.staging());
        if (n.outcome != Outcome::known_ok || !n.present ||
            !matches(n.evidence, stage_.identity, Kind::regular, 0U, false))
            return poison();
        if (!start())
            return Outcome::unknown;
        const auto r = t_.erase(parent.lease, stage_.raw, p_.staging());
        if (!known(r))
            return poison();
        if (r == Outcome::known_ok)
            erased_ = true;
        return r;
    }
    [[nodiscard]] Outcome close_staging(const Owner& owner) noexcept override {
        if (!retained_stage_owner(owner) || (published_ ? !final_verified_ : !erased_))
            return poison();
        // A known delete mark consumes the premark identity/name evidence.
        // Never query or use the marked handle again before its one close.
        const bool closed = published_ ? retire(stage_) : close_retained(stage_);
        return closed ? Outcome::known_ok : Outcome::unknown;
    }
    [[nodiscard]] Outcome verify_absent(const Parent& parent, const Owner& owner) noexcept override {
        if (unknown_)
            return Outcome::unknown;
        if (!admitted() || !erased_ || published_ || absence_checked_ || stage_.life != SlotLife::retired ||
            owner.identity != stage_.identity || owner.token != detail::logical_token(raw::max_members) ||
            !detail::same_parent(parent, p_.destination()))
            return Outcome::known_refused;
        absence_checked_ = true;
        if (!root(parent))
            return poison();
        if (!absent(parent.lease, p_.staging()))
            return unknown_ ? Outcome::unknown : Outcome::known_refused;
        return root(parent) ? Outcome::known_ok : poison();
    }

  private:
    Transport& t_;
    const Plan& p_;
    std::array<Chain, raw::max_members> chains_{};
    NativeSlot stage_{};
    std::array<raw::Byte, raw::max_complete> archive_{};
    std::array<raw::Byte, chunk_bytes> scratch_{};
    std::size_t calls_{}, open_count_{}, live_sources_{}, read_count_{}, verify_count_{};
    std::size_t archive_size_{}, written_{};
    bool unknown_{}, opening_ended_{}, source_failed_{}, stage_begin_attempted_{}, write_started_{}, whole_written_{};
    bool flush_attempted_{}, flushed_{}, verify_stage_attempted_{}, staged_verified_{}, prepare_attempted_{};
    bool prepared_{}, rename_attempted_{}, published_{}, final_verified_{}, erase_attempted_{}, erased_{},
        absence_checked_{};

    [[nodiscard]] bool admitted() const noexcept {
        return p_.status() == PlanStatus::ready;
    }
    [[nodiscard]] static bool known(Outcome r) noexcept {
        return r == Outcome::known_ok || r == Outcome::known_refused;
    }
    [[nodiscard]] Outcome poison() noexcept {
        unknown_ = true;
        return Outcome::unknown;
    }
    [[nodiscard]] bool start() noexcept {
        if (!admitted() || unknown_ || calls_ >= transport_cap) {
            unknown_ = true;
            return false;
        }
        ++calls_;
        return true;
    }
    [[nodiscard]] bool unique(const NativeSlot& target) const noexcept {
        if (target.raw == 0U || target.raw == p_.source().lease || target.raw == p_.destination().lease)
            return false;
        for (const auto& chain : chains_)
            for (const auto& slot : chain.slots)
                if (&slot != &target && (slot.life == SlotLife::held || slot.life == SlotLife::uncertain) &&
                    slot.raw == target.raw)
                    return false;
        return &stage_ == &target || (stage_.life != SlotLife::held && stage_.life != SlotLife::uncertain) ||
               stage_.raw != target.raw;
    }
    [[nodiscard]] static bool matches(const Evidence& e, const Identity& id, Kind kind, std::size_t extent,
                                      bool check_extent) noexcept {
        if (!detail::valid_id(id) || e.id != id || e.kind != kind || !e.ordinary || !e.no_reparse ||
            !e.unnamed_stream || e.links == 0U)
            return false;
        return kind != Kind::regular || (e.links == 1U && (!check_extent || e.extent == extent));
    }
    [[nodiscard]] Observed observe(Handle h) noexcept {
        if (!start())
            return {};
        const auto r = t_.observe(h);
        if (!known(r.outcome)) {
            static_cast<void>(poison());
            return {};
        }
        if (r.outcome == Outcome::known_refused && r.evidence != Evidence{}) {
            static_cast<void>(poison());
            return {};
        }
        return r;
    }
    [[nodiscard]] Named probe(Handle h, std::string_view leaf) noexcept {
        if (!start())
            return {};
        const auto r = t_.probe(h, leaf);
        if (!known(r.outcome) || (!r.present && r.evidence != Evidence{}) ||
            (r.outcome == Outcome::known_refused && (r.present || r.evidence != Evidence{})) ||
            (r.present && !detail::valid_id(r.evidence.id))) {
            static_cast<void>(poison());
            return {};
        }
        return r;
    }
    [[nodiscard]] bool exact_observe(Handle h, const Identity& id, Kind kind, std::size_t extent) noexcept {
        const auto e = observe(h);
        return e.outcome == Outcome::known_ok && matches(e.evidence, id, kind, extent, true);
    }
    [[nodiscard]] bool identity_observe(const NativeSlot& s) noexcept {
        const auto e = observe(s.raw);
        if (e.outcome != Outcome::known_ok || e.evidence.id != s.identity || !detail::valid_id(e.evidence.id)) {
            static_cast<void>(poison());
            return false;
        }
        return true;
    }
    [[nodiscard]] bool root(const Parent& p) noexcept {
        return exact_observe(p.lease, p.identity, Kind::directory, 0U);
    }
    [[nodiscard]] bool destination(const Parent& p, std::string_view name) const noexcept {
        return detail::same_parent(p, p_.destination()) && name == p_.final_name();
    }
    [[nodiscard]] bool name_is(Handle parent, std::string_view leaf, const Identity& id, Kind kind,
                               std::size_t extent) noexcept {
        const auto e = probe(parent, leaf);
        return e.outcome == Outcome::known_ok && e.present && matches(e.evidence, id, kind, extent, true);
    }
    [[nodiscard]] bool absent(Handle parent, std::string_view leaf) noexcept {
        const auto e = probe(parent, leaf);
        return e.outcome == Outcome::known_ok && !e.present;
    }
    [[nodiscard]] bool final_not_ours(Handle parent, std::string_view leaf) noexcept {
        const auto e = probe(parent, leaf);
        return e.outcome == Outcome::known_ok && (!e.present || e.evidence.id != stage_.identity);
    }
    [[nodiscard]] bool source_owner(const Owner& o, std::size_t i) const noexcept {
        const auto* file = p_.file(i);
        return file != nullptr && o.identity == file->identity && o.token == detail::logical_token(i) &&
               chains_[i].count != 0U && chains_[i].slots[chains_[i].count - 1U].life == SlotLife::held;
    }
    [[nodiscard]] bool retained_stage_owner(const Owner& o) const noexcept {
        return admitted() && !unknown_ && stage_.life == SlotLife::held && o.identity == stage_.identity &&
               o.token == detail::logical_token(raw::max_members);
    }
    [[nodiscard]] bool stage_owner(const Owner& o) const noexcept {
        return !erased_ && retained_stage_owner(o);
    }
    [[nodiscard]] bool retire(NativeSlot& s) noexcept {
        if (unknown_ || s.life != SlotLife::held || !identity_observe(s)) {
            static_cast<void>(poison());
            return false;
        }
        return close_retained(s);
    }
    [[nodiscard]] bool close_retained(NativeSlot& s) noexcept {
        if (unknown_ || s.life != SlotLife::held) {
            static_cast<void>(poison());
            return false;
        }
        s.life = SlotLife::uncertain;  // retained before close, never retry unknown
        if (!start() || t_.close(s.raw) != Outcome::known_ok) {
            static_cast<void>(poison());
            return false;
        }
        s.life = SlotLife::retired;
        return true;
    }
    [[nodiscard]] bool retire_chain(Chain& chain) noexcept {
        for (std::size_t i = chain.count; i != 0U; --i)
            if (!retire(chain.slots[i - 1U]))
                return false;
        return true;
    }
    [[nodiscard]] ReadReceipt read_pass(NativeSlot& slot, std::size_t n, raw::Output out, raw::View compare,
                                        bool copy) noexcept {
        if (slot.life != SlotLife::held || n > raw::max_complete ||
            (copy ? (out.size() != n || !compare.empty()) : (!out.empty() || compare.size() != n)))
            return {Outcome::known_refused, 0U, false};
        if (!exact_observe(slot.raw, slot.identity, Kind::regular, n))
            return {unknown_ ? Outcome::unknown : Outcome::known_refused, 0U, false};
        for (std::size_t at = 0U; at < n;) {
            const auto amount = std::min(chunk_bytes, n - at);
            auto target = copy ? out.subspan(at, amount) : raw::Output(scratch_).first(amount);
            if (!start())
                return {Outcome::unknown, at, false};
            const auto got = t_.read_at(slot.raw, at, target);
            if (!known(got.outcome) || got.bytes > amount)
                return {poison(), at, false};
            if (got.outcome != Outcome::known_ok || got.bytes != amount)
                return {Outcome::known_refused, at + got.bytes, false};
            if (!copy && !std::equal(target.begin(), target.end(), compare.subspan(at, amount).begin()))
                return {Outcome::known_refused, at + amount, false};
            at += amount;
        }
        if (!start())
            return {Outcome::unknown, n, false};
        const auto eof = t_.read_at(slot.raw, n, raw::Output(scratch_).first(1U));
        if (!known(eof.outcome) || eof.bytes > 1U)
            return {poison(), n, false};
        if (eof.outcome != Outcome::known_ok || eof.bytes != 0U)
            return {Outcome::known_refused, n, false};
        if (!exact_observe(slot.raw, slot.identity, Kind::regular, n))
            return {unknown_ ? Outcome::unknown : Outcome::known_refused, n, false};
        return {Outcome::known_ok, n, true};
    }
    [[nodiscard]] raw::View archive() const noexcept {
        return raw::View(archive_).first(archive_size_);
    }
    [[nodiscard]] bool same_archive(raw::View a) const noexcept {
        return a.size() == archive_size_ && std::equal(a.begin(), a.end(), archive().begin());
    }
    [[nodiscard]] bool stage_extent() noexcept {
        return exact_observe(stage_.raw, stage_.identity, Kind::regular, archive_size_);
    }
    [[nodiscard]] Outcome archive_pass() noexcept {
        return read_pass(stage_, archive_size_, {}, archive(), false).outcome;
    }
};
}  // namespace flitzzip::clean_raw_v1_create::native_shape
